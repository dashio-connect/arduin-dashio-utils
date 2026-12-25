/*
 DashioDataReceiver.cpp - Receiving an asset in hash-checked chunks (the DATA transfer protocol), e.g. firmware.
 Created by C. Tuffnell, Dashio Connect Limited

 For more information, visit: https://dashio.io/documents/

 MIT License

 Copyright (c) 2026 Craig Tuffnell, DashIO Connect Limited

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
*/

#include "DashioDataReceiver.h"
#include "DashioHash.h"
#include <new>

namespace {

const uint8_t MAX_HASH_RETRIES = 3;

// Asked again after these silences, then ERR 18 at the limit (as esp-idf-dashio). Over MQTT a modem's publish can
// take 7 s, and the server may have to wait for an intermittent connection
const uint32_t LOCAL_RETRY_MS[2] = {5000, 7500};
const uint32_t LOCAL_LIMIT_MS = 10000;
const uint32_t MQTT_RETRY_MS[2] = {10000, 20000};
const uint32_t MQTT_LIMIT_MS = 30000;
const uint32_t INFO_RETRY_MS[2] = {20000, 40000};
const uint32_t INFO_LIMIT_MS = 60000;

// The JSON here is flat and written by the app or the server: a key's value is found by its name
int valueStart(const String& json, const char *key) {
    String quoted((char *)0);
    quoted.reserve(strlen(key) + 2);
    quoted += '"';
    quoted += key;
    quoted += '"';
    int at = json.indexOf(quoted);
    if (at < 0) {
        return -1;
    }
    at = json.indexOf(':', at + quoted.length());
    if (at < 0) {
        return -1;
    }
    at++;
    while ((at < (int)json.length()) && (json[at] == ' ')) {
        at++;
    }
    return at;
}

bool jsonNumber(const String& json, const char *key, uint32_t &value) {
    int at = valueStart(json, key);
    if ((at < 0) || (at >= (int)json.length()) || (json[at] < '0') || (json[at] > '9')) {
        return false;
    }
    value = 0;
    while ((at < (int)json.length()) && (json[at] >= '0') && (json[at] <= '9')) {
        value = value * 10 + (json[at] - '0');
        at++;
    }
    return true;
}

bool jsonString(const String& json, const char *key, String &value) {
    int at = valueStart(json, key);
    if ((at < 0) || (at >= (int)json.length()) || (json[at] != '"')) {
        return false;
    }
    int end = json.indexOf('"', at + 1);
    if (end < 0) {
        return false;
    }
    value = json.substring(at + 1, end);
    return true;
}

// The apps write the hash padded to 16 digits; DashIO firmware once dropped leading zeros, so any length up to 16
bool parseHash(const String& hex, uint64_t &hash) {
    if ((hex.length() == 0) || (hex.length() > 16)) {
        return false;
    }
    hash = 0;
    for (unsigned int i = 0; i < hex.length(); i++) {
        char c = hex[i];
        uint8_t nibble;
        if ((c >= '0') && (c <= '9')) {
            nibble = c - '0';
        } else if ((c >= 'a') && (c <= 'f')) {
            nibble = c - 'a' + 10;
        } else if ((c >= 'A') && (c <= 'F')) {
            nibble = c - 'A' + 10;
        } else {
            return false;
        }
        hash = (hash << 4) | nibble;
    }
    return true;
}

int base64Value(char c) {
    if ((c >= 'A') && (c <= 'Z')) {
        return c - 'A';
    }
    if ((c >= 'a') && (c <= 'z')) {
        return c - 'a' + 26;
    }
    if ((c >= '0') && (c <= '9')) {
        return c - '0' + 52;
    }
    if (c == '+') {
        return 62;
    }
    if (c == '/') {
        return 63;
    }
    return -1;
}

uint64_t hashBytes(const uint8_t *data, size_t len) { // RAM, unlike dashioHashBytes (which reads PROGMEM on AVR)
    uint64_t hash = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < len; i++) {
        hash ^= data[i];
        hash *= 0x100000001b3ULL;
    }
    return hash;
}

} // namespace

DashDataReceiver *DashDataReceiver::active = nullptr;

void DashDataReceiver::begin(DashioDevice *_device, const DashDataAsset *_asset, const char *_manuID, const char *_modelID, const char *_fwVersion) {
    device = _device;
    asset = _asset;
    manuID = (_manuID != nullptr) ? _manuID : "";
    modelID = (_modelID != nullptr) ? _modelID : "";
    fwVersion = (_fwVersion != nullptr) ? _fwVersion : "";
    active = this;
}

void DashDataReceiver::dataField(MessageData *message, int chr) {
    if (active != nullptr) {
        active->field(message, chr);
    }
}

// On the connection's task. Only a chunk the transfer is waiting for, from its own sender, goes in the buffer, and
// only when handle() has finished with the last one: a copy that comes while a chunk is being stored (after a retry)
// is dropped, and then ignored or asked for again
void DashDataReceiver::field(MessageData *message, int chr) {
    if (chr == DASH_DATA_FIELD_START) {
        bool fromSender = pull ? (message->connectionType == MQTT_CONN)
                               : ((message->connectionType == owner) && (message->connectionHandle == ownerHandleValue));
        accepting = (state == RECEIVING) && !chunkReady && (buffer != nullptr) && fromSender &&
                    (message->idStr == asset->id) && (message->payloadStr == (pull ? "SVR_UPD" : "UPDATE"));
        dataLength = 0;
        quadLength = 0;
        padded = false;
        decodeError = false;
        return;
    }
    if (!accepting) {
        return;
    }
    if (chr == DASH_DATA_FIELD_END) {
        accepting = false;
        chunkReady = !decodeError && (quadLength == 0) && (dataLength > 0);
        return;
    }
    if (decodeError) {
        return;
    }
    if (padded) { // Nothing after the padding
        decodeError = true;
        return;
    }
    quad[quadLength++] = (char)chr;
    if (quadLength == 4) {
        decodeQuad();
        quadLength = 0;
        if ((dataLength % 768) < 3) { // About every 1 KB of base64
            lastDataMs = millis();
        }
    }
}

void DashDataReceiver::decodeQuad() {
    int v[4];
    int bytes = 3;
    for (int i = 0; i < 4; i++) {
        if ((quad[i] == '=') && (i >= 2)) {
            v[i] = 0;
            if (i == 2) {
                if (quad[3] != '=') {
                    decodeError = true;
                    return;
                }
                bytes = 1;
                break;
            }
            bytes = 2;
        } else {
            v[i] = base64Value(quad[i]);
            if (v[i] < 0) {
                decodeError = true;
                return;
            }
        }
    }
    if (bytes < 3) {
        padded = true;
        if (bytes == 1) {
            v[2] = 0;
            v[3] = 0;
        }
    }
    if ((dataLength + bytes) > asset->chunkSize) {
        decodeError = true;
        return;
    }
    uint32_t triple = ((uint32_t)v[0] << 18) | ((uint32_t)v[1] << 12) | ((uint32_t)v[2] << 6) | (uint32_t)v[3];
    buffer[dataLength++] = (triple >> 16) & 0xFF;
    if (bytes > 1) {
        buffer[dataLength++] = (triple >> 8) & 0xFF;
    }
    if (bytes > 2) {
        buffer[dataLength++] = triple & 0xFF;
    }
}

bool DashDataReceiver::handle(const MessageData *message, uint32_t nowMs, DashDataOutput &out) {
    if ((asset == nullptr) || (message->control != dataTransfer) || (message->idStr != asset->id)) {
        return false;
    }
    const String& verb = message->payloadStr;
    if ((verb == "SVR_ACK") || (verb == "SVR_NACK")) {
        return false; // An upload's (not this)
    }

    if (busy()) { // Locked to the connection that started it, and the server during a pull
        bool fromOwner = (message->connectionType == owner) && (message->connectionHandle == ownerHandleValue);
        bool fromServer = pull && (message->connectionType == MQTT_CONN) && ((verb == "SVR_INFO") || (verb == "SVR_UPD"));
        if (!fromOwner && !fromServer) {
            Serial.print(F("DATA "));
            Serial.print(verb);
            Serial.println(F(" refused: a transfer is running on another connection"));
            out.toSender = build("ERR", String(DASH_DATA_NOT_RECEIVING));
            return true;
        }
    }

    int result = DASH_DATA_CONTINUE;
    if (verb == "CANCEL") {
        if (busy()) {
            Serial.println(F("DATA transfer cancelled"));
            stop(true);
        }
        return true;
    } else if (verb == "REQUEST") {
        result = start(message, nowMs, out);
    } else if (verb == "SVR_INFO") {
        if ((state != WAITING_INFO) || !pull) {
            return true; // Late, or a reply to a resend
        }
        result = serverInfo(message, nowMs, out);
    } else if ((verb == "UPDATE") || (verb == "SVR_UPD")) {
        if ((verb == "SVR_UPD") != pull) {
            return true; // Not this kind of transfer: a late copy
        }
        result = chunk(message, nowMs, out);
    } else {
        return false; // Not a verb this receiver handles (e.g. GET, MSG): the caller passes it on
    }

    if (result > DASH_DATA_FINISHED) {
        Serial.print(F("DATA transfer error: "));
        Serial.println(result);
        String error = build("ERR", String(result));
        if (busy()) { // To the transfer's owner (a pull's errors come from the server)
            out.toOwner = error;
            stop(true);
        } else {
            out.toSender = error;
        }
    }
    return true;
}

// REQUEST from the app
int DashDataReceiver::start(const MessageData *message, uint32_t nowMs, DashDataOutput &out) {
    const String& json = message->payloadStr2;
    String devType, action;
    if (!jsonString(json, "devType", devType) || !jsonString(json, "action", action)) {
        return DASH_JSON_DECODE_ERR;
    }
    if (devType != device->type) {
        return DASH_DATA_INVALID_DEVICE_TYPE_ERR;
    }
    if (action == "INFO") {
        out.toSender = infoMessage("INFO");
        return DASH_DATA_CONTINUE;
    }
    bool fromServer = (action == "DASH");
    if (!fromServer && (action != "UPDATE")) {
        return DASH_DATA_NOT_SUPPORTED;
    }
    if (fromServer && !asset->serverPull) {
        return DASH_DATA_NOT_SUPPORTED;
    }

    if (busy()) { // The owner starting again
        stop(true);
    }
    uint32_t size = 0;
    uint32_t chunks = 0;
    jsonNumber(json, "size", size);
    jsonNumber(json, "numChunks", chunks);
    if (!fromServer) {
        if ((chunks == 0) && (size > 0)) {
            chunks = (size + asset->chunkSize - 1) / asset->chunkSize;
        }
        if ((chunks == 0) || (chunks > 0xFFFF)) {
            return DASH_DATA_NO_CHUNKS_ERR;
        }
    }
    if (buffer == nullptr) {
        buffer = new (std::nothrow) uint8_t[asset->chunkSize];
        if (buffer == nullptr) {
            return DASH_DATA_MEM_OVERFLOW;
        }
    }

    owner = message->connectionType;
    ownerHandleValue = message->connectionHandle;
    pull = fromServer;
    release();
    hashRetries = 0;
    timeoutRetries = 0;
    requestMs = nowMs;
    lastDataMs = nowMs;
    lastPercent = -1;
    out.toOwner = infoMessage(action.c_str());
    if (fromServer) {
        requestedVersion = "";
        jsonString(json, "fwVersion", requestedVersion);
        numChunks = 0;
        chunkNum = 0;
        totalSize = 0;
        state = WAITING_INFO;
        requestServer("SVR_INFO", nowMs, out);
        Serial.println(F("DATA: asking the Dash server for its firmware"));
    } else {
        numChunks = chunks;
        totalSize = size;
        chunkNum = 1;
        state = RECEIVING; // The app sends chunk 1 on the reply
        Serial.print(F("DATA: receiving "));
        Serial.print(numChunks);
        Serial.println(F(" chunks"));
    }
    return DASH_DATA_CONTINUE;
}

// The server's reply to SVR_INFO: the latest firmware for this manuID and modelID
int DashDataReceiver::serverInfo(const MessageData *message, uint32_t nowMs, DashDataOutput &out) {
    const String& json = message->payloadStr2;
    String manu, model, version;
    uint32_t size = 0;
    uint32_t chunks = 0;
    jsonString(json, "manuID", manu);
    jsonString(json, "modelID", model);
    jsonString(json, "fwVersion", version);
    jsonNumber(json, "size", size);
    jsonNumber(json, "numChunks", chunks);
    Serial.print(F("DATA: the Dash server has version "));
    Serial.print(version);
    Serial.print(F(", "));
    Serial.print(size);
    Serial.print(F(" bytes in "));
    Serial.print(chunks);
    Serial.println(F(" chunks"));
    if ((version.length() == 0) || (size == 0)) {
        return DASH_JSON_DECODE_ERR;
    }
    if ((manu != manuID) || (model != modelID)) {
        return DASH_DATA_INVALID_DEVICE_TYPE_ERR;
    }
    if (((requestedVersion.length() > 0) && (version != requestedVersion)) || (version == fwVersion)) {
        return DASH_DATA_REVISION_ERR; // Not the version asked for (only the latest can be pulled), or already running
    }
    if ((chunks == 0) || (chunks > 0xFFFF)) {
        return DASH_DATA_NO_CHUNKS_ERR;
    }
    if (((size + chunks - 1) / chunks) > asset->chunkSize) {
        return DASH_DATA_MEM_OVERFLOW; // Uploaded with bigger chunks than this device takes
    }
    serverVersion = version;
    totalSize = size;
    numChunks = chunks;
    chunkNum = 1;
    hashRetries = 0;
    release();
    state = RECEIVING;
    requestServer("SVR_UPD", nowMs, out);
    progress(out);
    return DASH_DATA_CONTINUE;
}

// UPDATE from the app, or SVR_UPD from the server: {"chunkNum","hash"} and the chunk, decoded into the buffer
int DashDataReceiver::chunk(const MessageData *message, uint32_t nowMs, DashDataOutput &out) {
    uint32_t number = 0;
    jsonNumber(message->payloadStr2, "chunkNum", number);
    if (state != RECEIVING) {
        if ((number > 0) && (number < chunkNum)) {
            return DASH_DATA_CONTINUE; // An old copy after the transfer ended
        }
        return DASH_DATA_NOT_RECEIVING;
    }
    if ((number > 0) && (number < chunkNum)) { // An old copy, e.g. a late reply to a retry
        if (chunkReady) {
            release();
        }
        return DASH_DATA_CONTINUE;
    }
    if ((number != chunkNum) || (hashRetries >= MAX_HASH_RETRIES)) {
        return DASH_DATA_CHUNK_HASH_ERR;
    }

    String hashHex;
    uint64_t hash = 0;
    bool good = chunkReady && jsonString(message->payloadStr2, "hash", hashHex) && parseHash(hashHex, hash) &&
                (hashBytes(buffer, dataLength) == hash);
    int result = DASH_DATA_CONTINUE;
    if (good) {
        result = asset->store(buffer, dataLength, chunkNum, numChunks, totalSize);
        if (result > DASH_DATA_FINISHED) {
            release();
            return result;
        }
        chunkNum++;
        hashRetries = 0;
    } else {
        hashRetries++;
        Serial.print(F("DATA chunk "));
        Serial.print(chunkNum);
        Serial.println(chunkReady ? F(": hash doesn't match, asking again") : F(": data missing, asking again"));
    }
    // Released before asking for the next chunk (or the same one again): BLE and MQTT decode on their own tasks, so
    // the reply can come in before this returns
    release();

    if (result == DASH_DATA_FINISHED) {
        Serial.println(F("DATA transfer finished"));
        out.toOwner = build("STATUS", "SUCCESS");
        out.finished = true;
        stop(false);
        return DASH_DATA_FINISHED;
    }
    if (good && (chunkNum > numChunks)) {
        return DASH_DATA_INCORRECT_CHUNK; // The store didn't finish on the last chunk
    }
    timeoutRetries = 0;
    if (pull) {
        requestServer("SVR_UPD", nowMs, out);
        progress(out);
    } else {
        requestChunk(nowMs, out);
    }
    return DASH_DATA_CONTINUE;
}

void DashDataReceiver::tick(uint32_t nowMs, DashDataOutput &out) {
    if (!busy()) {
        return;
    }
    uint32_t silence = nowMs - requestMs;
    uint32_t sinceData = nowMs - lastDataMs;
    if (sinceData < silence) {
        silence = sinceData;
    }
    const uint32_t *retryMs = LOCAL_RETRY_MS;
    uint32_t limitMs = LOCAL_LIMIT_MS;
    if (state == WAITING_INFO) {
        retryMs = INFO_RETRY_MS;
        limitMs = INFO_LIMIT_MS;
    } else if (pull || (owner == MQTT_CONN)) {
        retryMs = MQTT_RETRY_MS;
        limitMs = MQTT_LIMIT_MS;
    }

    if (silence > limitMs) {
        Serial.println(F("DATA transfer timed out"));
        out.toOwner = build("ERR", String(DASH_DATA_CHUNK_TIMEOUT_ERR));
        stop(true);
        return;
    }
    if ((timeoutRetries < 2) && (silence > retryMs[timeoutRetries])) {
        timeoutRetries++;
        uint32_t keep = requestMs; // A retry doesn't restart the silence
        if (chunkReady) { // A chunk handle() never got (its message was dropped): ask for it again
            release();
        }
        if (state == WAITING_INFO) {
            requestServer("SVR_INFO", nowMs, out);
        } else if (pull) {
            requestServer("SVR_UPD", nowMs, out);
        } else {
            requestChunk(nowMs, out);
        }
        requestMs = keep;
    }
}

void DashDataReceiver::requestChunk(uint32_t nowMs, DashDataOutput &out) {
    String payload = F("{\"chunkNum\":");
    payload += chunkNum;
    payload += '}';
    out.toOwner = build("UPDATE", payload);
    requestMs = nowMs;
}

// To the server on the announce topic: SVR_INFO {"devType","manuID","modelID"}, SVR_UPD with "fwVersion" and "chunkNum"
void DashDataReceiver::requestServer(const char *verb, uint32_t nowMs, DashDataOutput &out) {
    String payload = F("{\"devType\":\"");
    payload += device->type;
    payload += F("\",\"manuID\":\"");
    payload += manuID;
    payload += F("\",\"modelID\":\"");
    payload += modelID;
    payload += '"';
    if (strcmp(verb, "SVR_UPD") == 0) {
        payload += F(",\"fwVersion\":\"");
        payload += serverVersion;
        payload += F("\",\"chunkNum\":");
        payload += chunkNum;
    }
    payload += '}';
    out.toServer = build(verb, payload);
    requestMs = nowMs;
}

// A pull's progress to the app, when the percentage changes
void DashDataReceiver::progress(DashDataOutput &out) {
    int percent = (numChunks > 0) ? (int)(((uint32_t)(chunkNum - 1) * 100) / numChunks) : 0;
    if (percent != lastPercent) {
        lastPercent = percent;
        out.toOwner = build("STATUS", String(percent));
    }
}

void DashDataReceiver::stop(bool aborted) {
    state = IDLE;
    accepting = false;
    release();
    if (aborted && (asset->abort != nullptr)) {
        asset->abort();
    }
}

String DashDataReceiver::build(const char *verb, const String& payload) {
    String text((char *)0);
    text.reserve(device->deviceID.length() + strlen(asset->id) + strlen(verb) + payload.length() + 12);
    text += DELIM;
    text += device->deviceID;
    text += F("\tDATA\t");
    text += asset->id;
    text += DELIM;
    text += verb;
    text += DELIM;
    text += payload;
    text += END_DELIM;
    return text;
}

// The reply to REQUEST: accepted, with the firmware's identity (left out without one) and the chunk size
String DashDataReceiver::infoMessage(const char *action) {
    String payload = F("{\"action\":\"");
    payload += action;
    payload += '"';
    if (manuID[0] != '\0') {
        payload += F(",\"manuID\":\"");
        payload += manuID;
        payload += '"';
    }
    if (modelID[0] != '\0') {
        payload += F(",\"modelID\":\"");
        payload += modelID;
        payload += '"';
    }
    if (fwVersion[0] != '\0') {
        payload += F(",\"fwVersion\":\"");
        payload += fwVersion;
        payload += '"';
    }
    payload += F(",\"chunkSize\":");
    payload += asset->chunkSize;
    payload += '}';
    return build("REQUEST", payload);
}
