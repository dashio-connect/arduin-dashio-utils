/*
 DashIO.cpp - Library for the DashIO comms protocol.
 Created by C. Tuffnell
 November 17, 2020
 
 MIT License

 Copyright (c) 2020 Craig Tuffnell, DashIO Connect Limited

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

#include "Dashio.h"
#include "DashioHash.h"
#include "DashioFloat.h"
#include "DashioTime.h"
#include <new>
#include "DashioJSON.h"

// Control type IDs
#define CONNECT_ID "CONNECT"
#define WHO_ID "WHO"
#define SECURITY_ID "SEC"
#define CTRL_ID "CTRL"
#define STATUS_ID "STATUS"
#define CONFIG_ID "CFG"
#define CONFIG_C64 "C64"
#define CLOCK_ID "CLK"
// \t deviceID \t CLK \t srv_clk \t 1695347388 \n

#define DEVICE_ID "DVCE"
#define DEVICE_VIEW_ID "DVVW"
#define LABEL_ID "LBL"
#define BUTTON_ID "BTTN"
#define MENU_ID "MENU"
#define BUTTON_GROUP_ID "BTGP"
#define EVENT_LOG_ID "LOG"
#define SLIDER_ID "SLDR"
#define BAR_ID "BAR"
#define KNOB_ID "KNOB"
#define KNOB_DIAL_ID "KBDL"
#define TEXT_BOX_ID "TEXT"
#define TEXT_CAPTION_ID "TXTC"
#define SELECTOR_ID "SLCTR"
#define CHART_ID "CHRT"
#define TIME_GRAPH_ID "TGRPH"
#define DIRECTION_ID "DIR"
#define DIAL_ID "DIAL"
#define MAP_ID "MAP"
#define COLOR_ID "CLR"
#define AV_ID "AVD"
#define TABLE_ID "TBL"
#define TABLE_XY_ID "TBLX"
#define BASIC_CONFIG_ID "BAS"

#define DEVICE_NAME_ID "NAME"
#define WIFI_SETUP_ID "WIFI"
#define TCP_SETUP_ID "TCP"
#define DASHIO_SETUP_ID "DASHIO"
#define MQTT_SETUP_ID "MQTT"
#define RESET_DEVICE_ID "RST"
#define PROVISIONING_ID "PROV"
#define DEBUG_LOG_ID "DASH_DBG"

// Connection type IDs
#define MQTT_CONNECTION_ID "MQTT"
#define BLE_CONNECTION_ID "BLE"
#define TCP_CONNECTION_ID "TCP"

// Alarm
#define ALARM_ID "ALM"

// Store Enable
#define STORE_ENABLE_ID "STE"
#define STORE_AND_FORWARD_ID "SAF"

// Comms Controls
#define INIT_MODULE_ID "INIT"

// Button control states
#define BUTTON_ON "ON"
#define BUTTON_OFF "OFF"

// Graph/Chart control line types
#define LINE_ID "LINE"
#define BAR_GRAPH_ID "BAR"
#define SEGMENTED_BAR_ID "SEGBAR"
#define PEAK_BAR_ID "PEAKBAR"
#define BOOL_ID "BOOL"

// Graph/Chart control Y axis select options
#define LEFT_ID "LEFT"
#define RIGHT_ID "RIGHT"

// MQTT topic tips
#define DATA_TOPIC_TIP     "data"
#define CONTROL_TOPIC_TIP  "control"
#define ALARM_TOPIC_TIP    "alarm"
#define ANNOUNCE_TOPIC_TIP "announce"
#define WILL_TOPIC_TIP     "data"

// MQTT basic messages
#define MQTT_ONLINE_MSSG  "\tONLINE\n"
#define MQTT_OFFLINE_MSSG "\tOFFLINE\n"

#define MAX_STRING_LEN 64
#define MAX_DEVICE_NAME_LEN 32
#define MAX_DEVICE_TYPE_LEN 32

// Server types
#define SERVER_CLK = "srv_clk"

char DASH_SERVER[] = "dash.dashio.io";

// 5 significant digits, no trailing zeros, the same on every board (DashioFloat.h)
void formatFloat(String& message, float value) {
    if (value == INVALID_FLOAT_VALUE) {
        message += "nan";
    } else if (abs(value) < SMALLEST_FLOAT_VALUE) {
        message += "0";
    } else {
        char buffer[DASHIO_FLOAT_BUFFER_LEN];
        dashioFormatFloat(value, buffer);
        message += buffer;
    }
}

String formatFloat(float value) { //??? OBSOLETE - remove
    String message;
    formatFloat(message, value);
    return message;
}

String formatInt(int value) { //??? OBSOLETE - remove
    if (value == INVALID_INT_VALUE) {
        return "nan";
    } else {
        return String(value);
    }
}

void formatInt(String& message, int value) {
    if (value == INVALID_INT_VALUE) {
        message += "nan";
    } else {
        message += String(value);
    }
}

ControlType dashioGetControlType(const String& controltypeStr) {
    if (controltypeStr == CONNECT_ID) {
        return connect;
    } else if (controltypeStr == WHO_ID) {
        return who;
    } else if (controltypeStr == CTRL_ID) {
        return ctrl;
    } else if (controltypeStr == STATUS_ID) {
        return status;
    } else if (controltypeStr == CLOCK_ID) {
        return dashClock;
    } else if (controltypeStr == STORE_AND_FORWARD_ID) { // e.g. SAF END from the dash server after the held ctrls
        return storeAndForward;
    } else if (controltypeStr == CONFIG_ID) {
        return config;
    } else if (controltypeStr == DEVICE_ID) {
        return device;
    } else if (controltypeStr == DEVICE_VIEW_ID) {
        return deviceView;
    } else if (controltypeStr == LABEL_ID) {
        return label;
    } else if (controltypeStr == BUTTON_ID) {
        return button;
    } else if (controltypeStr == MENU_ID) {
        return menu;
    } else if (controltypeStr == BUTTON_GROUP_ID) {
        return buttonGroup;
    } else if (controltypeStr == EVENT_LOG_ID) {
        return eventLog;
    } else if (controltypeStr == SLIDER_ID) {
        return slider;
    } else if (controltypeStr == KNOB_ID) {
        return knob;
    } else if (controltypeStr == DIAL_ID) {
        return dial;
    } else if (controltypeStr == DIRECTION_ID) {
        return direction;
    } else if (controltypeStr == TEXT_BOX_ID) {
        return textBox;
    } else if (controltypeStr == SELECTOR_ID) {
        return selector;
    } else if (controltypeStr == CHART_ID) {
       return chart;
    } else if (controltypeStr == TIME_GRAPH_ID) {
        return timeGraph;
    } else if (controltypeStr == MAP_ID) {
        return mapper;
    } else if (controltypeStr == COLOR_ID) {
        return colorPicker;
    } else if (controltypeStr == AV_ID) {
        return audioVisual;
    } else if (controltypeStr == TABLE_ID) {
        return tableDisplay;
    } else if (controltypeStr == DEVICE_NAME_ID) {
        return deviceName;
    } else if (controltypeStr == WIFI_SETUP_ID) {
        return wifiSetup;
    } else if (controltypeStr == TCP_SETUP_ID) {
        return tcpSetup;
    } else if (controltypeStr == DASHIO_SETUP_ID) {
        return dashioSetup;
    } else if (controltypeStr == MQTT_SETUP_ID) {
        return mqttSetup;
    } else if (controltypeStr == RESET_DEVICE_ID) {
        return resetDevice;
    } else if (controltypeStr == MQTT_CONNECTION_ID) {
        return mqttConn;
    } else if (controltypeStr == BLE_CONNECTION_ID) {
        return bleConn;
    } else if (controltypeStr == TCP_CONNECTION_ID) {
        return tcpConn;
    } else if (controltypeStr == ALARM_ID) {
        return alarmNotify;
    } else if (controltypeStr == INIT_MODULE_ID) {
        return initModule;
    }
    return unknown;
}

ControlType (*MessageData::controlHook)(const String& controlStr) = nullptr;
#ifdef DASH_DATA_FIELD_HOOK
void (*MessageData::dataFieldHook)(MessageData *message, int chr) = nullptr;
#endif
#ifdef ESP32
void (*MessageData::loadHook)(MessageData *message, const String& text, uint16_t connectionHandle) = nullptr;
#endif

MessageData::MessageData(ConnectionType connType, int _bufferLength) {
    bufferLength = _bufferLength;
    // Only with a length: MessageData has no destructor, so a zero-length new[] was left behind by every temporary
    // MessageData (about 20 bytes a time, e.g. each message decrypted from an ENC) (F38)
    buffer = (bufferLength > 0) ? new char [bufferLength] : nullptr;
    
    deviceID.reserve(MAX_STRING_LEN);
    idStr.reserve(MAX_STRING_LEN);
    payloadStr.reserve(MAX_STRING_LEN);
    
    connectionType = connType;
};

bool MessageData::setBufferSize(int _bufferLength) {
    if (_bufferLength == bufferLength) {
        return true;
    }
    char* newBuffer = new (std::nothrow) char [_bufferLength];
    if (newBuffer == nullptr) {
        return false; // Keep the existing buffer
    }
    delete [] buffer;
    buffer = newBuffer;
    bufferLength = _bufferLength;
    bufferWritePtr = 0;
    bufferReadPtr = 0;
    return true;
}

void MessageData::loadBuffer(const String& message, uint16_t _connectionHandle) {
    // The connection handle is stored in front of each message (line) in the buffer, because checkBuffer() reads one
    // message per call and takes the first bytes of each call as the handle. A part message at the end (one that
    // continues in the next load, e.g. a long BLE message split over several writes) gets one too.
    unsigned int prefixLen = sizeof(uint16_t);
    char connectionHandleChrs[prefixLen];
    memcpy(connectionHandleChrs, &_connectionHandle, prefixLen);

    unsigned int length = message.length();
    unsigned int numMessages = 0;
    for (unsigned int i = 0; i < length; i++) {
        if (message[i] == END_DELIM) {
            numMessages++;
        }
    }
    if ((length > 0) && (message[length - 1] != END_DELIM)) {
        numMessages++;
    }

    int messageLength = length + prefixLen * numMessages;
    int avail = 0;
    if (bufferLength > 0) {
        if (bufferWritePtr >= bufferReadPtr) {
            avail = bufferLength - (bufferWritePtr - bufferReadPtr);
        } else {
            avail = bufferReadPtr - bufferWritePtr;
        }
    }
    
    if (avail < messageLength) {
#ifdef ESP32
        ESP_LOGI(DTAG, "%s Buffer overflow - can't process message: : %s", getConnectionTypeStr(), message);
#else
        Serial.print(getConnectionTypeStr() + " ");
        Serial.print(F("Buffer overflow - can't process message: "));
        Serial.println(message);
#endif
    } else {
        bool messageStart = true;
        for (unsigned int i = 0; i < length; i++) {
            if (messageStart) {
                messageStart = false;
                for (unsigned int j = 0; j < prefixLen; j++) {
                    writeBufferChar(connectionHandleChrs[j]);
                }
            }
            writeBufferChar(message[i]);
            if (message[i] == END_DELIM) {
                messageStart = true;
            }
        }
    }
}

void MessageData::writeBufferChar(char chr) {
    buffer[bufferWritePtr] = chr;
    bufferWritePtr++;
    if (bufferWritePtr >= bufferLength) {
        bufferWritePtr = 0;
    }
}

void MessageData::checkBuffer() {
    if (!messageReceived) { // wait until last message processed
        if (bufferWritePtr != bufferReadPtr) {
            unsigned int prefixLen = sizeof(uint16_t);
            char prefixChrs[prefixLen];
            bool unloadedMessage = false;
            int count = 0;
            while (bufferReadPtr != bufferWritePtr) { // read pointer has caught up to write pointer, therefore, must be the end
                if (count++ > bufferLength) { // can't find valid message, so quit
                    unloadedMessage = false;
                    break;
                }

                char chr = buffer[bufferReadPtr];

                bufferReadPtr++;
                if (bufferReadPtr >= bufferLength) {
                    bufferReadPtr = 0;
                }

                if (count <= prefixLen) {
                    prefixChrs[count - 1] = chr; // Retrieve Connection Handle bytes
#ifdef DASH_DATA_FIELD_HOOK
                    if ((count == (int)prefixLen) && (dataFieldHook != nullptr)) {
                        memcpy(&connectionHandle, prefixChrs, prefixLen); // Before parsing, for the hook
                    }
#endif
                } else {
                    if (processChar(chr)) {
                        memcpy(&connectionHandle, prefixChrs, prefixLen);
                        unloadedMessage = true;
                        break;
                    }
                }
            }

            messageReceived = unloadedMessage;
        }
    }
}

void MessageData::processMessage(const String& message, uint16_t _connectionHandle) {
#ifdef ESP32
    if (loadHook != nullptr) {
        loadHook(this, message, _connectionHandle);
        return;
    }
#endif
    if (message.length() > 0) {
        if (bufferLength > 0) { // Storing to buffer allows for concatenated dash messages
            loadBuffer(message, _connectionHandle);
        } else {
            for (unsigned int i = 0; i < message.length(); i++) {
                char chr = message[i];
                if (processChar(chr)) {
                    connectionHandle = _connectionHandle;
                    messageReceived = true;
                }
            }
        }
    }
}

#ifdef ESP32
// Linked only into a sketch that sets loadHook to it
void MessageData::loadNow(MessageData *data, const String& text, uint16_t handle) {
    if ((data->bufferLength <= 0) || data->messageReceived || (data->bufferWritePtr != data->bufferReadPtr)) {
        data->loadBuffer(text, handle); // Behind what's waiting (MQTT and BLE, which set it, have a buffer)
        return;
    }
    data->connectionHandle = handle;
    for (unsigned int i = 0; i < text.length(); i++) {
        if (data->processChar(text[i])) {
            data->messageReceived = true;
            if ((i + 1) < text.length()) {
                data->loadBuffer(text.substring(i + 1), handle);
            }
            return;
        }
    }
}
#endif

bool MessageData::processChar(char chr) {
    bool messageEnd = false;
#ifdef DASH_DATA_FIELD_HOOK
    if (inDataField) { // Only with dataFieldHook set: each character to it, up to the newline
        if (chr != END_DELIM) {
            dataFieldHook(this, (uint8_t)chr);
            return false;
        }
        inDataField = false;
        dataFieldHook(this, DASH_DATA_FIELD_END);
        segmentCount = -1; // Wait for next start of message
        return true;
    }
#endif
    if ((chr == DELIM) || (chr == END_DELIM)) {
        if ((readStr.length() > 0) || (segmentCount == 1)) { // segmentCount == 1 allows for empty second field ??? maybe should be 2 for empty third field now that we've added deviceID at the front
            switch (segmentCount) {
            case 0:
                if (checkPrefix && readStr == BLE_CONNECTION_ID) {
                    connectionType = BLE_CONN;
                    segmentCount = -1;
                } else if (checkPrefix && readStr == TCP_CONNECTION_ID) {
                    connectionType = TCP_CONN;
                    segmentCount = -1;
                } else if (checkPrefix && readStr == MQTT_CONNECTION_ID) {
                    connectionType = MQTT_CONN;
                    segmentCount = -1;
                } else if (readStr == WHO_ID) {
                    deviceID = "---";
                    control = who;
                } else {
                    deviceID = readStr;
                    control = unknown;
                }
                      
                idStr = "";
                payloadStr = "";
                payloadStr2 = "";
                break;
            case 1:
                control = dashioGetControlType(readStr);
                if ((control == unknown) && (controlHook != nullptr)) {
                    control = controlHook(readStr);
                }
                if (control == unknown) {
                    segmentCount = -1;
                }
                break;
            case 2:
                idStr = readStr;
                break;
            case 3:
                payloadStr = readStr;
                break;
            case 4:
                payloadStr2 = readStr;
#ifdef DASH_DATA_FIELD_HOOK
                if ((chr == DELIM) && (control == dataTransfer) && (dataFieldHook != nullptr)) {
                    inDataField = true; // A data field follows
                    dataFieldHook(this, DASH_DATA_FIELD_START);
                }
#endif
                break;
            default:
                    segmentCount = 0;
            }

            if (segmentCount >= 0) {
                segmentCount++;
                if (chr == END_DELIM) { // End of message, so process message
                    messageEnd = true;
                    segmentCount = -1; // Wait for next start of message
                }
            }
        } else {
            segmentCount = 0; // Must have no data before DELIM or a DELIM + DELIM, so must be start of message
        }
        if (readStr.length() > 0) { // Zeroed, not just emptied: a field may be a password, which "" leaves in the buffer
            memset((void *)readStr.c_str(), 0, readStr.length());
        }
        readStr = "";
    } else {
        readStr += chr;
    }
    return messageEnd;
}

String MessageData::getMessageGeneric(const String& controlStr, bool connectionPrefix) {
    return buildMessage(controlStr, connectionPrefix, PasswordDisplay::shown);
}

String MessageData::buildMessage(const String& controlStr, bool connectionPrefix, PasswordDisplay passwords) {
    String message((char *)0);
    message.reserve(100);
    
    if (connectionPrefix) {
        message += String(DELIM);
        message += getConnectionTypeStr();
    }
    
    if (!(controlStr == String("WHO"))){
        message += String(DELIM);
        message += deviceID;
    }
    if (controlStr.length() > 0) {
        message += String(DELIM);
        message += controlStr;
    }
    if (idStr.length() > 0) {
        message += String(DELIM);
        message += idStr;
    }
    // WIFI: SSID, password. DASHIO and MQTT: username, password
    bool hidden = (passwords == PasswordDisplay::hidden);
    bool hidePayload = hidden && ((control == dashioSetup) || (control == mqttSetup));
    bool hidePayload2 = hidden && (control == wifiSetup);
    if (payloadStr.length() > 0) {
        message += String(DELIM);
        message += hidePayload ? String(F("****")) : payloadStr;
    }
    if (payloadStr2.length() > 0) {
        message += String(DELIM);
        message += hidePayload2 ? String(F("****")) : payloadStr2;
    }
    message += String(END_DELIM);

    return message;
}

String MessageData::getReceivedMessageForPrint(const String& controlStr) {
    String message((char *)0);
    message.reserve(100);

    message += F("**** ");
    message += getConnectionTypeStr();
    message += F(" Received ****\n");
    message += buildMessage(controlStr, false, PasswordDisplay::hidden); // Never print a password
    return message;
}

String MessageData::getTransmittedMessageForPrint(const String& controlStr) {
    String message((char *)0);
    message.reserve(100);

    message += F("**** ");
    message += getConnectionTypeStr();
    message += F(" Sent ****\n");
    message += getMessageGeneric(controlStr);
    return message;
}

String MessageData::getConnectionTypeStr() {
    switch (connectionType) {
        case BLE_CONN:
            return "BLE";
        case TCP_CONN:
            return "TCP";
        case MQTT_CONN:
            return "MQTT";
        case SERIAL_CONN:
            return "SERIAL";
        case ALL_CONN:
            return "ALL";
    }
    return "";
}

/* --------------- */
DashioDevice::DashioDevice(const String& _deviceType, const char *_configC64Str, unsigned int _cfgRevision) {
    type.reserve(MAX_DEVICE_TYPE_LEN);
    type = _deviceType;
    configC64Str = _configC64Str;
    cfgRevision = _cfgRevision;

    name.reserve(MAX_DEVICE_NAME_LEN);
    deviceID.reserve(MAX_STRING_LEN);
}

void DashioDevice::setup(const String& deviceIdentifier) {
    if (name == "") {
        name = F(DEFAULT_DEVICE_NAME);
    }
    deviceID = deviceIdentifier;
}

void DashioDevice::setup(const String& deviceIdentifier, const String& _deviceName) {
    name = _deviceName;
    deviceID = deviceIdentifier;
}

void DashioDevice::setup(uint8_t m_address[6], const String& _deviceName) {
    name = _deviceName;
    DashioDevice::setup(m_address);
}

void DashioDevice::setup(uint8_t m_address[6]) {
    char buffer[20];
    String macStr((char *)0);
    macStr.reserve(20);

    sprintf(buffer, "%x", m_address[0]);
    if (m_address[0] < 16) {
        macStr += "0";
    }
    macStr += buffer;
    sprintf(buffer, "%x", m_address[1]);
    if (m_address[1] < 16) {
        macStr += "0";
    }
    macStr += buffer;
    sprintf(buffer, "%x", m_address[2]);
    if (m_address[2] < 16) {
        macStr += "0";
    }
    macStr += buffer;
    sprintf(buffer, "%x", m_address[3]);
    if (m_address[3] < 16) {
        macStr += "0";
    }
    macStr += buffer;
    sprintf(buffer, "%x", m_address[4]);
    if (m_address[4] < 16) {
        macStr += "0";
    }
    macStr += buffer;
    sprintf(buffer, "%x", m_address[5]);
    if (m_address[5] < 16) {
        macStr += "0";
    }
    macStr += buffer;

    deviceID = macStr.c_str();
}

bool DashioDevice::securityWarnings = true;

void DashioDevice::setStatusCallback(void (*_statusCallback)(StatusCode statusCode)) {
    statusCallback = _statusCallback;
}

void DashioDevice::onStatusCallback(StatusCode statusCode) {
    if (statusCallback != nullptr) {
        statusCallback(statusCode);
    }
}

void DashioDevice::reportConnections(uint8_t &reported, uint8_t count, StatusCode up, StatusCode down) {
    while (reported < count) {
        reported++;
        onStatusCallback(up);
    }
    while (reported > count) {
        reported--;
        onStatusCallback(down);
    }
}

void DashioDevice::appendDelimitedStr(String *str, const String& addStr) {
    String message = *str;
    *str += String(DELIM);
    *str += addStr;
}

String DashioDevice::getOnlineMessage() {
    String message = String(DELIM);
    message += deviceID;
    message += MQTT_ONLINE_MSSG;
    return message;
}

String DashioDevice::getOfflineMessage() {
    String message = String(DELIM);
    message += deviceID;
    message += MQTT_OFFLINE_MSSG;
    return message;
}

// The protocol's PKG (esp-idf-dashio docs/protocol.md): a JSON array of strings, each a message without its
// "\t<deviceID>\t" and newline, escaped as JSON (a tab is \t). A message that would take a PKG over the limit
// starts the next one
static void appendJsonEscaped(String& out, const String& text, unsigned int start, unsigned int end) {
    for (unsigned int i = start; i < end; i++) {
        char c = text[i];
        switch (c) {
        case '"':  out += F("\\\""); break;
        case '\\': out += F("\\\\"); break;
        case '\t': out += F("\\t"); break;
        case '\r': out += F("\\r"); break;
        case '\b': out += F("\\b"); break;
        case '\f': out += F("\\f"); break;
        default:
            if ((uint8_t)c < 0x20) {
                const char hex[] = "0123456789abcdef";
                out += F("\\u00");
                out += hex[(uint8_t)c >> 4];
                out += hex[c & 0x0F];
            } else {
                out += c;
            }
        }
    }
}

String DashioDevice::getPackageMessages(const String& messages) {
    const unsigned int PKG_LIMIT = 1400; // The whole PKG message, escapes included: one 1500-byte modem publish
    String header((char *)0);
    header += DELIM;
    header += deviceID;
    header += F("\tPKG\tJAOS\t[");
    String out((char *)0);
    String package = header; // The PKG being built, without its "]\n"
    bool empty = true;
    bool any = false;
    unsigned int lineStart = 0;
    while (lineStart < messages.length()) {
        int lineEnd = messages.indexOf(END_DELIM, lineStart);
        if (lineEnd < 0) {
            lineEnd = messages.length();
        }
        bool blank = true;
        for (int i = lineStart; i < lineEnd; i++) {
            if ((messages[i] != ' ') && (messages[i] != '\t') && (messages[i] != '\r')) {
                blank = false;
                break;
            }
        }
        if (!blank) {
            int tab = messages.indexOf(DELIM, lineStart);                     // Before the device ID
            tab = ((tab >= 0) && (tab < lineEnd)) ? messages.indexOf(DELIM, tab + 1) : -1; // After it
            String item((char *)0);
            item += '"';
            if ((tab >= 0) && (tab < lineEnd)) {
                appendJsonEscaped(item, messages, tab + 1, lineEnd);
            }
            item += '"';
            if (!empty && ((package.length() + 1 + item.length() + 2) > PKG_LIMIT)) { // Send first, so none goes over
                package += F("]\n");
                out += package;
                package = header;
                empty = true;
            }
            if (!empty) {
                package += ',';
            }
            package += item;
            empty = false;
            any = true;
        }
        lineStart = lineEnd + 1;
    }
    if (!empty || !any) { // Nothing at all still gets a reply
        package += F("]\n");
        out += package;
    }
    return out;
}

String DashioDevice::getDataStoreEnableMessage(DashStore dashStore) {
    String message = getControlBaseMessage(STORE_ENABLE_ID, getControlTypeStr(dashStore.controlType));
    message += dashStore.controlID;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getWhoMessage() {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += WHO_ID;
    message += String(DELIM);
    message += type;
    message += String(DELIM);
    message += name;
    message += String(DELIM);
    message += getLayoutID();
    message += String(END_DELIM);
    return message;
}

// WHO identifies the layout by its hash (as esp-idf-dashio and zephyr-dashio do), so the app and the
// Dash server see a changed layout without the sketch raising cfgRevision. Worked out each time, not
// kept: DashioCommsESP copies a new layout into the same buffer, so a kept hash could be stale. WHO
// is rare: hashing a 1 KB layout is estimated at about 20 ms on a 16 MHz AVR, microseconds on an ESP32.
String DashioDevice::getLayoutID() {
    if ((configC64Str == nullptr) || (DASHIO_READ_BYTE(configC64Str) == '\0')) { // No layout, or an empty one
        return String(cfgRevision);
    }
    char hashHex[DASHIO_HASH_HEX_LEN];
    dashioHashToHex(dashioLayoutHash(configC64Str), hashHex);
    String layoutID = "#";
    layoutID += hashHex;
    return layoutID;
}

String DashioDevice::getConnectMessage() {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += CONNECT_ID;
    message += String(END_DELIM);
    return  message;
}

String DashioDevice::getWhoMessage(DashSecurityLevel securityLevel) {
    String message = getWhoMessage();
    message.remove(message.length() - 1); // Its END_DELIM
    message += String(DELIM);
    switch (securityLevel) {
    case DASH_SEC_ENCRYPT_AND_KEY: message += "S2"; break;
    case DASH_SEC_ENCRYPT_ONLY: message += "S1"; break;
    default: message += "S0"; break;
    }
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getConnectMessage(const char *nonce, const char *key) {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += CONNECT_ID;
    message += String(DELIM);
    message += nonce;
    message += String(DELIM);
    message += key;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getSecurityMessage(const String& idStr, const String& payload) {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += SECURITY_ID;
    message += String(DELIM);
    message += idStr;
    message += String(DELIM);
    message += payload;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getClockMessage() {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += CLOCK_ID;
    message += String(END_DELIM);
    return  message;
}

String DashioDevice::getDeviceNameMessage() {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += DEVICE_NAME_ID;
    message += String(DELIM);
    message += name;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getWifiUpdateAckMessage() {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += WIFI_SETUP_ID;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getTCPUpdateAckMessage() {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += TCP_SETUP_ID;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getDashioUpdateAckMessage() {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += DASHIO_SETUP_ID;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getMQTTUpdateAckMessage() {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += MQTT_SETUP_ID;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getResetDeviceMessage() {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += RESET_DEVICE_ID;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getAlarmMessage(const String& controlID, const String& title, const String& description) {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += ALARM_ID;
    message += String(DELIM);
    message += controlID;
    message += String(DELIM);
    message += title;
    message += String(DELIM);
    message += description;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getAlarmMessage(Notification alarm) {
    return getAlarmMessage(alarm.identifier, alarm.title, alarm.description);
}

String DashioDevice::getControlBaseMessage(const String& controlType, const String& controlID) {
    String message = "";
    addControlBaseMessage(message, controlType, controlID);
    return message;
}

void DashioDevice::addControlBaseMessage(String& message, const String& controlType, const String& controlID) {
    message += String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += controlType;
    message += String(DELIM);
    message += controlID;
    message += String(DELIM);
}

String DashioDevice::getButtonMessage(const String& controlID) {
    String message = getControlBaseMessage(BUTTON_ID, controlID);
    message += NOT_AVAILABLE;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getButtonMessage(const String& controlID, bool on, const String& iconName, const String& text) {
    String message = getControlBaseMessage(BUTTON_ID, controlID);
    if (on) {
        message += BUTTON_ON;
    } else {
        message += BUTTON_OFF;
    }
    if (text != "") {
        message += String(DELIM);
        message += iconName;
        message += String(DELIM);
        message += text;
    } else {
        if (iconName != "") {
            message += String(DELIM);
            message += iconName;
        }
    }
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getResetDeviceMessage(const String& resetID) {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += RESET_DEVICE_ID;
    if (resetID.length() > 0) {
        message += String(DELIM);
        message += resetID;
    }
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getProvisioningMessage(const String& settingID, const String& value) {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += PROVISIONING_ID;
    message += String(DELIM);
    message += settingID;
    if (value.length() > 0) {
        message += String(DELIM);
        message += value;
    }
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getDebugLogMessage(const String& text, const String& color) {
    String line = text;
    line.replace(String(DELIM), " "); // A tab would end the text, a newline the message
    line.replace(String(END_DELIM), " ");
    line.replace("\r", " ");
    return getTextBoxMessage(DEBUG_LOG_ID, line, color);
}

String DashioDevice::getTextBoxMessage(const String& controlID, const String& text, const String& color) {
    String message = getControlBaseMessage(TEXT_BOX_ID, controlID);
    message += text;
    if (color != "") {
        message += String(DELIM);
        message += color;
    }
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getTextBoxMessage(const String& controlID, float value, const String& color) {
    String message = getControlBaseMessage(TEXT_BOX_ID, controlID);
    formatFloat(message, value);
    if (color != "") {
        message += String(DELIM);
        message += color;
    }
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getTextBoxMessage(const String& controlID, int value, const String& color) {
    String message = getControlBaseMessage(TEXT_BOX_ID, controlID);
    formatInt(message, value);
    if (color != "") {
        message += String(DELIM);
        message += color;
    }
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getTextBoxCaptionMessage(const String& controlID, const String& text, const String& color) {
    String message = getControlBaseMessage(TEXT_CAPTION_ID, controlID);
    message += text;
    if (color != "") {
        message += String(DELIM);
        message += color;
    }
    message += String(END_DELIM);
    return message;
}

void DashioDevice::addTableClearMessage(String& message, const String& controlID) {
    message += String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += TABLE_ID;
    message += String(DELIM);
    message += controlID;
    message += String(END_DELIM);
}

void DashioDevice::addTableRowMessage(String& message, const String& controlID, int rowIndex) {
    addControlBaseMessage(message, TABLE_ID, controlID);
    message += String(rowIndex);
    message += String(END_DELIM);
}

void DashioDevice::addTableRowMessage(String& message, const String& controlID, int rowIndex, String rowData[], int dataLength) {
    addControlBaseMessage(message, TABLE_ID, controlID);
    message += String(rowIndex);
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        message += rowData[i];
    }
    message += String(END_DELIM);
}

void DashioDevice::addTableRowMessage(String& message, const String& controlID, int rowIndex, String rowData[], int dataLength, const String& label, const String& units) {
    addControlBaseMessage(message, TABLE_ID, controlID);
    message += String(rowIndex);
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        message += rowData[i];
    }

    if (label.length() > 0) {
        message += String(DELIM);
        message += label;
        if (units.length() > 0) {
            message += String(DELIM);
            message += units;
        }
    }
    message += String(END_DELIM);
}

void DashioDevice::addTableRowMessage(String& message, const String& controlID, int rowIndex, int rowData[], int dataLength) {
    addControlBaseMessage(message, TABLE_ID, controlID);
    message += String(rowIndex);
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        formatInt(message, rowData[i]);
    }
    message += String(END_DELIM);
}

void DashioDevice::addTableRowMessage(String& message, const String& controlID, int rowIndex, int rowData[], int dataLength, const String& label, const String& units) {
    addControlBaseMessage(message, TABLE_ID, controlID);
    message += String(rowIndex);
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        formatInt(message, rowData[i]);
    }

    if (label.length() > 0) {
        message += String(DELIM);
        message += label;
        if (units.length() > 0) {
            message += String(DELIM);
            message += units;
        }
    }
    message += String(END_DELIM);
}

void DashioDevice::addTableRowMessage(String& message, const String& controlID, int rowIndex, float rowData[], int dataLength) {
    addControlBaseMessage(message, TABLE_ID, controlID);
    message += String(rowIndex);
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        formatFloat(message, rowData[i]);
    }
    message += String(END_DELIM);
}

void DashioDevice::addTableRowMessage(String& message, const String& controlID, int rowIndex, float rowData[], int dataLength, const String& label, const String& units) {
    addControlBaseMessage(message, TABLE_ID, controlID);
    message += String(rowIndex);
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        formatFloat(message, rowData[i]);
    }

    if (label.length() > 0) {
        message += String(DELIM);
        message += label;
        if (units.length() > 0) {
            message += String(DELIM);
            message += units;
        }
    }
    message += String(END_DELIM);
}

// One cell of a table, rather than its whole row (TBLX), as esp-idf-dashio sends it
void DashioDevice::addTableRowColMessage(String& message, const String& controlID, int rowIndex, int colIndex, int value) {
    addControlBaseMessage(message, TABLE_XY_ID, controlID);
    message += String(rowIndex);
    message += String(DELIM);
    message += String(colIndex);
    message += String(DELIM);
    formatInt(message, value);
    message += String(END_DELIM);
}

void DashioDevice::addTableRowColMessage(String& message, const String& controlID, int rowIndex, int colIndex, float value) {
    addControlBaseMessage(message, TABLE_XY_ID, controlID);
    message += String(rowIndex);
    message += String(DELIM);
    message += String(colIndex);
    message += String(DELIM);
    formatFloat(message, value);
    message += String(END_DELIM);
}

String DashioDevice::getSelectorMessage(const String& controlID) {
    String message = getControlBaseMessage(SELECTOR_ID, controlID);
    message += NOT_AVAILABLE;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getSelectorMessage(const String& controlID, int index) {
    String message = getControlBaseMessage(SELECTOR_ID, controlID);
    message += String(index);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getSelectorMessage(const String& controlID, int index, String selectionItems[], int numItems) {
    String message = getControlBaseMessage(SELECTOR_ID, controlID);
    message += String(index);
    for (int i = 0; i < numItems; i++) {
        message += String(DELIM);
        message += selectionItems[i];
    }
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getSelectorMessage(const String& controlID, int index, const String& selectionStr) {
    String message = getControlBaseMessage(SELECTOR_ID, controlID);
    message += String(index);
    message += selectionStr;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getSliderMessage(const String& controlID, int value) {
    String message = getControlBaseMessage(SLIDER_ID, controlID);
    formatInt(message, value);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getSliderMessage(const String& controlID, float value) {
    String message = getControlBaseMessage(SLIDER_ID, controlID);
    formatFloat(message, value);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getSliderMessage(const String& controlID) {
    String message = getControlBaseMessage(SLIDER_ID, controlID);
    message += NOT_AVAILABLE;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getSingleBarMessage(const String& controlID, int value) {
    String message = getControlBaseMessage(BAR_ID, controlID);
    formatInt(message, value);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getSingleBarMessage(const String& controlID, float value) {
    String message = getControlBaseMessage(BAR_ID, controlID);
    formatFloat(message, value);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getSingleBarMessage(const String& controlID) {
    String message = getControlBaseMessage(BAR_ID, controlID);
    message += NOT_AVAILABLE;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getDoubleBarMessage(const String& controlID, int value1, int value2) {
    String message = getControlBaseMessage(BAR_ID, controlID);
    int barValues[2];
    barValues[0] = value1;
    barValues[1] = value2;
    addIntArray(message, barValues, 2);
    return message;
}

String DashioDevice::getDoubleBarMessage(const String& controlID, float value1, float value2) {
    String message = getControlBaseMessage(BAR_ID, controlID);
    float barValues[2];
    barValues[0] = value1;
    barValues[1] = value2;
    addFloatArray(message, barValues, 2);
    return message;
}

String DashioDevice::getDoubleBarMessage(const String& controlID) {
    String message = getControlBaseMessage(BAR_ID, controlID);
    message += NOT_AVAILABLE;
    message += String(DELIM);
    message += NOT_AVAILABLE;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getKnobMessage(const String& controlID, int value) {
    String message = getControlBaseMessage(KNOB_ID, controlID);
    formatInt(message, value);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getKnobMessage(const String& controlID, float value) {
    String message = getControlBaseMessage(KNOB_ID, controlID);
    formatFloat(message, value);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getKnobMessage(const String& controlID) {
    String message = getControlBaseMessage(KNOB_ID, controlID);
    message += NOT_AVAILABLE;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getKnobDialMessage(const String& controlID, int value) {
    String message = getControlBaseMessage(KNOB_DIAL_ID, controlID);
    formatInt(message, value);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getKnobDialMessage(const String& controlID, float value) {
    String message = getControlBaseMessage(KNOB_DIAL_ID, controlID);
    formatFloat(message, value);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getKnobDialMessage(const String& controlID) {
    String message = getControlBaseMessage(KNOB_DIAL_ID, controlID);
    message += NOT_AVAILABLE;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getDialMessage(const String& controlID, int value) {
    String message = getControlBaseMessage(DIAL_ID, controlID);
    formatInt(message, value);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getDialMessage(const String& controlID, float value) {
    String message = getControlBaseMessage(DIAL_ID, controlID);
    formatFloat(message, value);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getDialMessage(const String& controlID) {
    String message = getControlBaseMessage(DIAL_ID, controlID);
    message += NOT_AVAILABLE;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getDirectionMessage(const String& controlID, int direction, float speed) {
    String message = getControlBaseMessage(DIRECTION_ID, controlID);
    formatInt(message, direction);
    if (speed >= 0) {
        message += String(DELIM);
        formatFloat(message, speed);
    }
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getDirectionMessage(const String& controlID, float direction, float speed) {
    String message = getControlBaseMessage(DIRECTION_ID, controlID);
    formatFloat(message, direction);
    if (speed >= 0) {
        message += String(DELIM);
        formatFloat(message, speed);
    }
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getDirectionMessage(const String& controlID) {
    String message = getControlBaseMessage(DIRECTION_ID, controlID);
    message += NOT_AVAILABLE;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getMapWaypointMessage(const String& controlID, const String& trackID, const String& latitude, const String& longitude) {
    String message = getControlBaseMessage(MAP_ID, controlID);
    message += trackID;
    message += String(DELIM);
    message += latitude;
    message += ",";
    message += longitude;
    message += String(END_DELIM);
    return message;
}

// A latitude or longitude in decimal degrees, to 6 decimals (about 0.1 m). AVR's sprintf has no
// floating point (it wrote "?"), so dtostrf there.
static void addCoordinate(String& message, float degrees) {
    char buffer[16];
#ifdef __AVR__
    dtostrf(degrees, 1, 6, buffer);
#else
    snprintf(buffer, sizeof(buffer), "%f", degrees);
#endif
    message += buffer;
}

String DashioDevice::getMapWaypointMessage(const String& controlID, const String& trackID, float latitude, float longitude) {
    String message = getControlBaseMessage(MAP_ID, controlID);
    message += trackID;
    message += String(DELIM);
    addCoordinate(message, latitude);
    message += ",";
    addCoordinate(message, longitude);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getMapTrackMessage(const String& controlID, const String& trackID, const String& text, const String& colour, Waypoint waypoints[], int numWaypoints) {
    String message = getControlBaseMessage(MAP_ID, controlID);
    message += BROADCAST_DASHBOARD_ID;
    message += String(DELIM);
    message += trackID;
    message += String(DELIM);
    message += text;
    message += String(DELIM);
    message += colour;
    
    for (int i = 0; i < numWaypoints; i++) {
        message += String(DELIM);
        addWaypointJSON(message, waypoints[i]);
    }
    
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getColorMessage(const String& controlID, const String& color) {
    String message = getControlBaseMessage(COLOR_ID, controlID);
    message += color;
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getAudioVisualMessage(const String& controlID, const String& url) {
    String message = getControlBaseMessage(AV_ID, controlID);
    message += url;
    message += String(END_DELIM);
    return message;
}

void DashioDevice::addEventLogMessage(String& message, const String& controlID, const String& timeStr, const String& color, String text[], int numTextRows) {
    addControlBaseMessage(message, EVENT_LOG_ID, controlID);
    message += timeStr;
    message += String(DELIM);
    message += color;
    for (int i = 0; i < numTextRows; i++) {
        message += String(DELIM);
        message += text[i];
    }
    message += String(END_DELIM);
}

void DashioDevice::addEventLogMessage(String& message, const String& controlID, const String& color, String text[], int numTextRows) {
    return addEventLogMessage(message, controlID, "", color, text, numTextRows);
}

void DashioDevice::addEventLogMessage(String& message, const String& controlID, Event events[], int numEvents) {
    addControlBaseMessage(message, EVENT_LOG_ID, controlID);
    message += BROADCAST_DASHBOARD_ID;
    message += String(DELIM);

    for (int i = 0; i < numEvents; i++) {
        addEventJSON(message, events[i]);
        if (i < numEvents - 1) { // because getControlBaseMessage ends in a DELIM
            message += String(DELIM);
        }
    }
    message += String(END_DELIM);
}

String DashioDevice::getConfigNAmessage(const String& _dashboardID) {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += CONFIG_ID;
    message += String(DELIM);
    if (_dashboardID.length() > 0) {
        message += _dashboardID;
    } else {
        message += dashboardID;
    }
    message += String(DELIM);
    message += "NA";
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getC64ConfigBaseMessage(const String& _dashboardID) {
    String message = String(DELIM);
    message += deviceID;
    message += String(DELIM);
    message += CONFIG_ID;
    message += String(DELIM);
    if (_dashboardID.length() > 0) {
        message += _dashboardID;
    } else {
        message += dashboardID;
    }
    message += String(DELIM);
    message += CONFIG_C64;
    message += String(DELIM);
    return message;
}

String DashioDevice::getC64ConfigMessage(const String& _dashboardID) {
    String message = getC64ConfigBaseMessage(_dashboardID);
    message += configC64Str;
    message += String(END_DELIM);
    return message;
}

void DashioDevice::addChartLineInts(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect, int lineData[], int dataLength) {
    addControlBaseMessage(message, CHART_ID, controlID);
    message += lineID;
    message += String(DELIM);
    message += lineName;
    message += String(DELIM);
    addLineTypeStr(message, lineType);
    message += String(DELIM);
    message += color;
    message += String(DELIM);
    addYaxisSelectStr(message, yAxisSelect);
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        formatInt(message, lineData[i]);
    }
    message += String(END_DELIM);
}

void DashioDevice::addChartLineFloats(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect, float lineData[], int dataLength) {
    addControlBaseMessage(message, CHART_ID, controlID);
    message += lineID;
    message += String(DELIM);
    message += lineName;
    message += String(DELIM);
    addLineTypeStr(message, lineType);
    message += String(DELIM);
    message += color;
    message += String(DELIM);
    addYaxisSelectStr(message, yAxisSelect);
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        formatFloat(message, lineData[i]);
    }
    message += String(END_DELIM);
}

void DashioDevice::addTimeGraphLineBaseMessage(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect) {
    addControlBaseMessage(message, TIME_GRAPH_ID, controlID);
    message += BROADCAST_DASHBOARD_ID;
    message += String(DELIM);
    message += lineID;
    message += String(DELIM);
    message += lineName;
    message += String(DELIM);
    addLineTypeStr(message, lineType);
    message += String(DELIM);
    message += color;
    message += String(DELIM);
    addYaxisSelectStr(message, yAxisSelect);
}

String DashioDevice::getTimeGraphLine(const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect) {
    String message = "";
    addTimeGraphLineBaseMessage(message, controlID, lineID, lineName, lineType, color, yAxisSelect);
    message += String(END_DELIM);
    return message;
}

void DashioDevice::addTimeGraphLineFloats(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect, String times[], float lineData[], int dataLength) {
    addTimeGraphLineBaseMessage(message, controlID, lineID, lineName, lineType, color, yAxisSelect);
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        message += times[i];
        message += ",";
        formatFloat(message, lineData[i]);
    }
    message += String(END_DELIM);
}

void DashioDevice::addTimeGraphLineFloats(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect, time_t times[], float lineData[], int dataLength, bool breakLine) {
    addTimeGraphLineBaseMessage(message, controlID, lineID, lineName, lineType, color, yAxisSelect);
    char timeBuf[DASHIO_TIME_BUFFER_LEN]; // UTC (DashioTime.h)
    if (breakLine && (dataLength > 0)) {
        message += String(DELIM);
        time_t breakTime = times[0] - 1; // - 1 second for break point time
        dashioFormatUTCTime(breakTime, timeBuf);
        message += String(timeBuf);
        message += ",";
        message += "B";
    }
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        dashioFormatUTCTime(times[i], timeBuf);
        message += String(timeBuf);
        message += ",";
        formatFloat(message, lineData[i]);
    }
    message += String(END_DELIM);
}

void DashioDevice::addTimeGraphLineFloatsArr(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect, time_t times[], float **lineData, int dataLength, int arrSize) {
    addTimeGraphLineBaseMessage(message, controlID, lineID, lineName, lineType, color, yAxisSelect);
    char timeBuf[DASHIO_TIME_BUFFER_LEN]; // UTC (DashioTime.h)
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        dashioFormatUTCTime(times[i], timeBuf);
        message += String(timeBuf);
        message += ",";
        message += "[";
        for (int j = 0; j < arrSize; j++) {
            if (j > 0) {
                message += ",";
            }
            formatFloat(message, lineData[i][j]);
        }
        message += "]";
    }
    message += String(END_DELIM);
}

void DashioDevice::addTimeGraphLineBools(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, String times[], bool lineData[], int dataLength) {
    addTimeGraphLineBaseMessage(message, controlID, lineID, lineName, lineType, color, yLeft);
    for (int i = 0; i < dataLength; i++) {
        message += String(DELIM);
        message += times[i];
        message += ",";
        if (lineData[i]) {
            message += "T";
        } else {
            message += "F";
        }
    }
    message += String(END_DELIM);
}

String DashioDevice::getTimeGraphPoint(const String& controlID, const String& lineID, float value) {
    String message = getControlBaseMessage(TIME_GRAPH_ID, controlID);
    message += lineID;
    message += String(DELIM);
    formatFloat(message, value);
    message += String(END_DELIM);
    return message;
}

String DashioDevice::getTimeGraphPoint(const String& controlID, const String& lineID, String time, float value) {
    String message = getControlBaseMessage(TIME_GRAPH_ID, controlID);
    message += lineID;
    message += String(DELIM);
    message += time;
    message += ",";
    formatFloat(message, value);
    message += String(END_DELIM);
    return message;
}

void DashioDevice::addTimeGraphPointArr(String& message, const String& controlID, const String& lineID, float value[], int arrSize) {
    addControlBaseMessage(message, TIME_GRAPH_ID, controlID);
    message += lineID;
    message += String(DELIM);
    message += "[";
    for (int i = 0; i < arrSize; i++) {
        if (i > 0) {
            message += ",";
        }
        formatFloat(message, value[i]);
    }
    message += "]";
    message += String(END_DELIM);
}

void DashioDevice::addTimeGraphPointArr(String& message, const String& controlID, const String& lineID, String time, float value[], int arrSize) {
    addControlBaseMessage(message, TIME_GRAPH_ID, controlID);
    message += lineID;
    message += String(DELIM);
    message += time;
    message += ",";
    message += "[";
    for (int i = 0; i < arrSize; i++) {
        if (i != 0) {
            message += ",";
        }
        formatFloat(message, value[i]);
    }
    message += "]";
    message += String(END_DELIM);
}

String DashioDevice::getControlTypeStr(ControlType controltype) {
    switch (controltype) {
        case connect: return CONNECT_ID;
        case who: return WHO_ID;
        case ctrl: return CTRL_ID;
        case status: return STATUS_ID;
        case dashClock: return CLOCK_ID;
        case config: return CONFIG_ID;
        case storeAndForward: return STORE_AND_FORWARD_ID;
              
        case device: return DEVICE_ID;
        case deviceView: return DEVICE_VIEW_ID;
        case label: return LABEL_ID;
        case button: return BUTTON_ID;
        case menu: return MENU_ID;
        case buttonGroup: return BUTTON_GROUP_ID;
        case eventLog: return EVENT_LOG_ID;
        case slider: return SLIDER_ID;
        case knob: return KNOB_ID;
        case dial: return DIAL_ID;
        case direction: return DIRECTION_ID;
        case textBox: return TEXT_BOX_ID;
        case selector: return SELECTOR_ID;
        case chart: return CHART_ID;
        case timeGraph: return TIME_GRAPH_ID;
        case mapper: return MAP_ID;
        case colorPicker: return COLOR_ID;
        case audioVisual: return AV_ID;
        case tableDisplay: return TABLE_ID;

        case deviceName: return DEVICE_NAME_ID;
        case wifiSetup: return WIFI_SETUP_ID;
        case tcpSetup: return TCP_SETUP_ID;
        case dashioSetup: return DASHIO_SETUP_ID;
        case mqttSetup: return MQTT_SETUP_ID;
        case resetDevice: return RESET_DEVICE_ID;

        case mqttConn: return MQTT_CONNECTION_ID;
        case bleConn: return BLE_CONNECTION_ID;
        case tcpConn: return TCP_CONNECTION_ID;
              
        case alarmNotify: return ALARM_ID;

        case initModule: return INIT_MODULE_ID;

        case dashSecurity: return ""; // DashioGeneric names them itself
        case dashEncrypted: return "";

        case pushToken: return "";
        case unknown: return "";
    }
    return "";
}

ControlType DashioDevice::getControlType(const String& controltypeStr) {
    return dashioGetControlType(controltypeStr);
}

String DashioDevice::getMQTTSubscribeTopic(const String& userName) {
    mqttSubscrberTopic = getMQTTTopic(userName, control_topic);
    return mqttSubscrberTopic;
}

String DashioDevice::getMQTTTopic(const String& userName, MQTTTopicType topic) {
    String tip;
    switch (topic) {
        case data_topic:
            tip = DATA_TOPIC_TIP;
            break;
        case control_topic:
            tip = CONTROL_TOPIC_TIP;
            break;
        case alarm_topic:
            tip = ALARM_TOPIC_TIP;
            break;
        case announce_topic:
            tip = ANNOUNCE_TOPIC_TIP;
            break;
        case will_topic:
            tip = WILL_TOPIC_TIP;
            break;
    }
    return userName + "/" + deviceID + "/" + tip;
}

void DashioDevice::addLineTypeStr(String& message, LineType lineType) {
    switch (lineType) {
        case line:
            message += LINE_ID;
            break;
        case bar:
            message += BAR_GRAPH_ID;
            break;
        case segBar:
            message += SEGMENTED_BAR_ID;
            break;
        case peakBar:
            message +=  PEAK_BAR_ID;
            break;
        case bln:
            message +=  BOOL_ID;
            break;
        default:
            message +=  LINE_ID;
            break;
    }
}

void DashioDevice::addYaxisSelectStr(String& message, YAxisSelect yAxisSelect) {
    switch (yAxisSelect) {
        case yLeft:
            message +=  LEFT_ID;
            break;
        default:
            message +=  RIGHT_ID;
            break;
    }
}

void DashioDevice::addIntArray(String& message, int idata[], int dataLength) {
    for (int i = 0; i < dataLength; i++) {
        if (i > 0) {
            message += String(DELIM);
        }
        formatInt(message, idata[i]);
    }
    message += String(END_DELIM);
}

void DashioDevice::addFloatArray(String& message, float fdata[], int dataLength) {
    for (int i = 0; i < dataLength; i++) {
        if (i > 0) {
            message += String(DELIM);
        }
        formatFloat(message, fdata[i]);
    }
    message += String(END_DELIM);
}

void DashioDevice::addWaypointJSON(String& message, Waypoint waypoint) {
    DashJSON json;
    json.start();
    if (waypoint.time.length() > 0) {
        json.addKeyString(F("time"), waypoint.time);
    }
    if (waypoint.avgeSpeed.length() > 0) {
        json.addKeyString(F("avgeSpeed"), waypoint.avgeSpeed);
    }
    if (waypoint.peakSpeed.length() > 0) {
        json.addKeyString(F("peakSpeed"), waypoint.peakSpeed);
    }
    if (waypoint.course.length() > 0) {
        json.addKeyString(F("course"), waypoint.course);
    }
    if (waypoint.altitude.length() > 0) {
        json.addKeyString(F("altitude"), waypoint.altitude);
    }
    if (waypoint.distance.length() > 0) {
        json.addKeyString(F("distance"), waypoint.distance);
    }
    json.addKeyString(F("latitude"), waypoint.latitude);
    json.addKeyString(F("longitude"), waypoint.longitude, true);
    message += json.jsonStr;
}

void DashioDevice::addEventJSON(String& message, Event event) {
    DashJSON json;
    json.start();
    json.addKeyString(F("time"), event.time);
    json.addKeyString(F("color"), event.color);
    json.addKeyStringArray(F("lines"), event.lines, event.numLines, true);
    message += json.jsonStr;
}
