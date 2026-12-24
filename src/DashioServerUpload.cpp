/*
 DashioServerUpload.cpp - The layout to the Dash server in acknowledged pieces (DATA CFG SVR_UPD).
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

#include "DashioServerUpload.h"
#include "DashioHash.h"

// The layout may be in PROGMEM (AVR, ESP8266), so it's read as the layout hash reads it
static size_t layoutLength(const char *c64) {
    size_t length = 0;
    while (DASHIO_READ_BYTE(c64 + length) != 0) {
        length++;
    }
    return length;
}

String DashServerUpload::start(DashioDevice *_device, const String& columns, uint32_t nowMs) {
    device = _device;
    numChunks = 0;
    if ((device == nullptr) || (device->configC64Str == nullptr)) {
        return "";
    }
    size_t length = layoutLength(device->configC64Str);
    if (length == 0) {
        return "";
    }
    columnNo = columns.toInt();
    if (columnNo < 1) {
        columnNo = 1;
    }
    numChunks = (length + CHUNK_SIZE - 1) / CHUNK_SIZE;
    chunkNum = 1;
    retries = 0;
    return chunkMessage(nowMs);
}

// "\t<id>\tDATA\tCFG\tSVR_ACK|SVR_NACK\t{"chunkNum":n}\n"
String DashServerUpload::reply(const MessageData *message, uint32_t nowMs) {
    if (!busy() || (message->idStr != "CFG")) {
        return "";
    }
    bool ack = (message->payloadStr == "SVR_ACK");
    if (!ack && (message->payloadStr != "SVR_NACK")) {
        return "";
    }
    int key = message->payloadStr2.indexOf("\"chunkNum\"");
    int colon = (key < 0) ? -1 : message->payloadStr2.indexOf(':', key);
    if ((colon < 0) || (message->payloadStr2.substring(colon + 1).toInt() != chunkNum)) {
        return ""; // Late, or for another piece
    }
    if (!ack) {
        return retry("NACK", nowMs);
    }
    if (chunkNum >= numChunks) {
        Serial.println(F("Layout sent to the Dash server"));
        stop();
        return "";
    }
    chunkNum++;
    retries = 0;
    return chunkMessage(nowMs);
}

String DashServerUpload::tick(uint32_t nowMs) {
    if (busy() && ((nowMs - sentMs) > REPLY_TIMEOUT_MS)) {
        return retry("no reply", nowMs);
    }
    return "";
}

String DashServerUpload::retry(const char *reason, uint32_t nowMs) {
    if (retries >= MAX_RETRIES) {
        Serial.print(F("Layout upload to the Dash server stopped at piece "));
        Serial.print(chunkNum);
        Serial.print(F(" ("));
        Serial.print(reason);
        Serial.println(F("): the server asks again at the next connect"));
        stop();
        return "";
    }
    retries++;
    return chunkMessage(nowMs);
}

// "\t<id>\tDATA\tCFG\tSVR_UPD\t{"layoutID","columnNo","chunkNum","numChunks","hash"}\t<chunk>\n"
String DashServerUpload::chunkMessage(uint32_t nowMs) {
    size_t length = layoutLength(device->configC64Str);
    size_t start = (size_t)(chunkNum - 1) * CHUNK_SIZE;
    size_t len = ((length - start) < CHUNK_SIZE) ? (length - start) : CHUNK_SIZE;
    const char *chunk = device->configC64Str + start;
    char hashHex[DASHIO_HASH_HEX_LEN];
    dashioHashToHex(dashioHashBytes(chunk, len), hashHex);

    String message((char *)0);
    message.reserve(len + device->deviceID.length() + 160);
    message += DELIM;
    message += device->deviceID;
    message += F("\tDATA\tCFG\tSVR_UPD\t{\"layoutID\":\"");
    message += device->getLayoutID();
    message += F("\",\"columnNo\":");
    message += columnNo;
    message += F(",\"chunkNum\":");
    message += chunkNum;
    message += F(",\"numChunks\":");
    message += numChunks;
    message += F(",\"hash\":\"");
    message += hashHex;
    message += F("\"}");
    message += DELIM;
    for (size_t i = 0; i < len; i++) {
        message += (char)DASHIO_READ_BYTE(chunk + i);
    }
    message += END_DELIM;
    sentMs = nowMs;
    return message;
}
