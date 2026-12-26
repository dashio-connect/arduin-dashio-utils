/*
 Dashio.h - Library for the DashIO comms protocol.
 Created by C. Tuffnell, Dashio Connect Limited
 
 The Dashio library provides the common functionality for other Dash libraries.
 There are two important classes:
 1) MessageData - processing incoming messages and storing the message data
    for each connection.
 2) DashioDevice - contains informtion about the device and functions for
    creating messages from the device information.
 
 For more information, visit: https://dashio.io/documents/
 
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

// Notes on String usage: https://www.forward.com.au/pfod/ArduinoProgramming/ArduinoStrings/index.html

#ifndef Dashio_h
#define Dashio_h

#include "Arduino.h"
#include <limits.h>
#include <time.h>

// MessageData::dataFieldHook (a DATA message's data field, character by character): on the ESP32 (DashioESP's firmware
// updates and device certificates), on the Philhower core (DashioGeneric's device certificates) and on the Nano RP2040
// Connect with the Arduino Mbed core when the sketch includes ArduinoBearSSL (its device certificates, decision 84).
// Elsewhere a data field is dropped, as before
#if defined(ESP32) || (defined(ARDUINO_ARCH_RP2040) && !defined(ARDUINO_ARCH_MBED)) ||                                \
    (defined(ARDUINO_NANO_RP2040_CONNECT) && __has_include(<ArduinoBearSSL.h>))
#define DASH_DATA_FIELD_HOOK 1
#endif

class DashioDevice;
typedef DashioDevice DashDevice;

class DashioWiFi;
typedef DashioWiFi DashWiFi;

class DashioBLE;
typedef DashioBLE DashBLE;

class DashioTCP;
typedef DashioTCP DashTCP;

class DashioMQTT;
typedef DashioMQTT DashMQTT;

class DashioProvision;
typedef DashioProvision DashProvision;

class DashioBluefruit_BLE;
typedef DashioBluefruit_BLE DashBluefruit_BLE;

class DashioBluno;
typedef DashioBluno DashBluno;

class DashioSoftAP;
typedef DashioSoftAP DashSoftAP;

class DashioLTE;
typedef DashioLTE DashLTE;

extern char DASH_SERVER[];
#define DASH_PORT 8883
#define DEFAULT_TCP_PORT 5650

#define SMALLEST_FLOAT_VALUE 0.1e-10
#define INVALID_FLOAT_VALUE 0xFFFFFFFF
#define INVALID_INT_VALUE INT_MAX

#define DEFAULT_DEVICE_NAME "DashIO Device"
#define BROADCAST_DASHBOARD_ID "BRDCST"
// idStr of the storeAndForward message the dash server sends after a device's held (Store and Forward) messages
#define SAF_END_ID "END"
// The ID the dash server uses in place of a dashboard ID when it asks a device for its layout (dashio-connect/dash#52).
// The reply goes on the announce topic, and it's never a dashboard ID.
#define DASH_SERVER_ID "DASH"

const char END_DELIM = '\n';
const char DELIM = '\t';
const char NOT_AVAILABLE[] = "NA";
const char DTAG[] = "DASHIO";

enum ConnectionType {
    TCP_CONN,
    BLE_CONN,
    MQTT_CONN,
    SERIAL_CONN,
    ALL_CONN
};

enum ControlType {
    who,
    ctrl,
    connect,
    dashClock,
    status,
    config,
    pushToken,
    storeAndForward,

    mqttConn,
    bleConn,
    tcpConn,
    alarmNotify,

    device,
    deviceView,
    label,
    button,
    menu,
    buttonGroup,
    eventLog,
    slider,
    knob,
    dial,
    direction,
    textBox,
    selector,
    chart,
    timeGraph,
    mapper,
    colorPicker,
    audioVisual,
    tableDisplay,

    deviceName,
    wifiSetup,
    tcpSetup,
    dashioSetup,
    mqttSetup,
    initModule,
    resetDevice,

    dashSecurity,  // SEC and ENC: parsed only when a library sets MessageData::controlHook (DashioGeneric)
    dashEncrypted,
    dataTransfer,  // DATA: parsed only when a library sets MessageData::controlHook to dashLibraryControl (DashioControls.h)
    // New in 1.3.0. PROV: the app opened its provisioning menu, or set one of its settings. Parsed only through
    // MessageData::controlHook, as DATA is
    provisionDevice,

    unknown
};

// Session security level (esp-idf-dashio's DashSecurityLevel): S0, S1, S2. WHO reports it only from
// getWhoMessage(level), which libraries with session security call; getWhoMessage() is unchanged
enum DashSecurityLevel {
    DASH_SEC_NONE,
    DASH_SEC_ENCRYPT_ONLY,
    DASH_SEC_ENCRYPT_AND_KEY
};

enum LineType {
    line,
    bar,
    segBar,
    peakBar,
    bln
};

enum YAxisSelect {
    yLeft,
    yRight
};

enum ButtonMultiState {
    off,
    on
};

enum MQTTTopicType {
    data_topic,
    control_topic,
    alarm_topic,
    announce_topic,
    will_topic
};

enum StatusCode {
    noError,
    wifiConnected,
    wifiDisconnected,
    mqttConnected,
    mqttDisconnected,
    firmwareUpdated,      // New in 1.3.0 (ESP32): new firmware is written, and the device restarts in about 2 s
    safEnded,             // New in 1.3.0 (ESP32): store and forward's held messages are done (enableStoreAndForward())
    bleConnected,         // New in 1.3.0 (ESP32, DashioGeneric): a phone connected over BLE
    bleDisconnected,      // New in 1.3.0 (ESP32, DashioGeneric): it disconnected
    tcpConnected,         // New in 1.3.0 (ESP32, DashioGeneric): an app connected over TCP
    tcpDisconnected,      // New in 1.3.0 (ESP32, DashioGeneric): it disconnected
    mqttLoginRefused,     // New in 1.3.0 (ESP32, DashioGeneric): the MQTT server refused the login (the username, password or certificate)
    clockSet,             // New in 1.3.0 (ESP32, DashioGeneric): the clock was set from the Dash server (enableServerClock())
    certificateInstalled, // New in 1.3.0 (ESP32): a device certificate from the Dash server was installed (enableCertificates())
    certificateRefused    // New in 1.3.0 (ESP32): the Dash server wouldn't sign the device's certificate request
};

#define DASH_DATA_FIELD_START -1 // MessageData::dataFieldHook: a data field starts...
#define DASH_DATA_FIELD_END -2   // ...and ends (the message's newline)

struct Rect {
    float  xPositionRatio;        // Position of the left side of the control as a ratio of the screen width (0 to 1)
    float  yPositionRatio;        // Position of the top side of the control as a ratio of the screen height (0 to 1)
    float  widthRatio;            // Width of the control as a ratio of the screen width (0 to 1)
    float  heightRatio;           // Height of the control as a ratio of the screen height (0 to 1)
};

struct Notification {
    String identifier;            // Identifier of the notification.
    String title;                 // Displayed in the notification title.
    String description;           // Displayed in the notification body.
};

struct Waypoint {
    String time;                  // yyyy-MM-dd’T’HH:mm:ssZ (refer to ISO 8601)
    String latitude;              // Latitude in decimal degrees
    String longitude;             // Longitude in decimal degrees
    String avgeSpeed;             // Average speed since the last message in meters/second
    String peakSpeed;             // Maximum speed since the last message in meters/second
    String course;                // Course direction in decimal degrees. A negative value indicates an unknown heading
    String altitude;              // Altitude in meters
    String distance;              // Accumulated distance since the last message in meters
};

struct Event {
    String time;                  // yyyy-MM-dd’T’HH:mm:ssZ (refer to ISO 8601)
    String color;                 // Color name from colors in IoT Dashboard e.g. "blue" or index
    String *lines;                // Lines of text
    int numLines;                 // Number of lines of text
};

struct DashStore {
    ControlType controlType;
    String      controlID;
};

class MessageData {
public:
    ConnectionType connectionType;
    bool messageReceived = false;
    String deviceID = ((char *)0);
    
    bool checkPrefix = false;
    // A library's own controls, for a control the parser doesn't know (DashioGeneric: SEC and ENC). nullptr (the
    // default): such a message is dropped, as before. Static, so libraries that don't set it carry only the pointer
    static ControlType (*controlHook)(const String& controlStr);
#ifdef DASH_DATA_FIELD_HOOK
    // A DATA message's sixth field is a chunk of data (\t<id>\tDATA\t<asset>\t<verb>\t<json>\t<data>\n). With this
    // hook set (by a feature that receives chunks, e.g. firmware updates), the parser hands it each character of that
    // field instead of keeping it: DASH_DATA_FIELD_START first, then the characters, then DASH_DATA_FIELD_END at the
    // newline. connectionHandle is already the sender's. nullptr (the default): nothing changes. Not for sketches.
    static void (*dataFieldHook)(MessageData *message, int chr);
#endif
#ifdef ESP32 // Only firmware updates (DashioESP) use them for now
    // Set to MessageData::loadNow with dataFieldHook: processMessage() goes to it. Not for sketches.
    static void (*loadHook)(MessageData *message, const String& text, uint16_t connectionHandle);
    // With nothing waiting in the buffer, parses straight away, up to the end of the first message, and buffers the
    // rest: a data chunk (about 4 KB in one MQTT message) is decoded as it comes, so it needn't fit the buffer
    static void loadNow(MessageData *message, const String& text, uint16_t connectionHandle);
#endif
    ControlType control = unknown;
    String idStr = ((char *)0);
    String payloadStr = ((char *)0);
    String payloadStr2 = ((char *)0);
    uint16_t connectionHandle = 0;
    /*
     String payloadStr3 = ((char *)0);
     String payloadStr4 = ((char *)0);
     */
    
    MessageData(ConnectionType connType, int _bufferLength = 0);
    void processMessage(const String& message, uint16_t _connectionHandle = 0);
    bool processChar(char chr);
    String getMessageGeneric(const String& controlStr, bool connectionPrefix = false);
    String getReceivedMessageForPrint(const String& controlStr);
    String getTransmittedMessageForPrint(const String& controlStr);
    String getConnectionTypeStr();
    
    void checkBuffer();
    bool setBufferSize(int _bufferLength); // Reallocates the incoming buffer, discarding anything buffered. False if allocation fails
    
private:
    enum class PasswordDisplay { shown, hidden }; // hidden: **** for the password in WIFI, DASHIO and MQTT setup messages
    String buildMessage(const String& controlStr, bool connectionPrefix, PasswordDisplay passwords);

    char* buffer = nullptr;
    int bufferWritePtr = 0;
    int bufferReadPtr = 0;
    int bufferLength = 0;
    int segmentCount = -1;
#ifdef DASH_DATA_FIELD_HOOK
    bool inDataField = false; // In a DATA message's data field, which goes to dataFieldHook
#endif
    String readStr;
    
    void loadBuffer(const String& message, uint16_t _connectionHandle);
    void writeBufferChar(char chr);
};

class DashioDevice {
public:
    String mqttSubscrberTopic;
    String deviceID = ((char *)0);
    String type = ((char *)0);
    String name = ((char *)0);
    String dashboardID = BROADCAST_DASHBOARD_ID; //??? Obsolete, remove in due course once all Arduino libraries are checked
    const char *configC64Str = nullptr;
    unsigned int cfgRevision = 0;        // Sent in WHO only when there's no layout (configC64Str is nullptr)
    
    DashioDevice(const String& _deviceType, const char *_configC64Str = nullptr, unsigned int cfgRevision = 0);
    void setup(const String& deviceIdentifier);
    void setup(const String& deviceIdentifier, const String& _deviceName);
    void setup(uint8_t m_address[6]);
    void setup(uint8_t m_address[6], const String& _deviceName);
    
    void appendDelimitedStr(String *str, const String& addStr);

    void setStatusCallback(void (*_statusCallback)(StatusCode statusCode));
    void (*statusCallback)(StatusCode statusCode) = nullptr; // Used by DashioESP on the ESP32 and by DashioGeneric
    void onStatusCallback(StatusCode statusCode);
    // For the board libraries: up once for each connection that opened since the last call, down for each that closed.
    // reported keeps the count last reported
    void reportConnections(uint8_t &reported, uint8_t count, StatusCode up, StatusCode down);

    // Security warnings: a library prints one when a connection starts without a security feature it offers (e.g.
    // DashioESP's MQTT without mqtt.enableCertCheck()). setSecurityWarnings(false) silences them, for a sketch that
    // has chosen to run without. Static, so a sketch whose libraries never check it carries no flag.
    static bool securityWarnings;
    static void setSecurityWarnings(bool on) { securityWarnings = on; }

    String getWhoMessage();
    String getLayoutID();                // As WHO sends it: "#" and the layout's hash, or cfgRevision when there's no layout
    String getConnectMessage();
    String getClockMessage();

    // Session security (DashioGeneric). WHO with the security level as its last field (S0, S1, S2); a secure CONNECT
    // reply with the device's nonce and public key; a SEC reply, e.g. SEC TAG SUCCESS
    String getWhoMessage(DashSecurityLevel securityLevel);
    String getConnectMessage(const char *nonce, const char *key);
    String getSecurityMessage(const String& idStr, const String& payload);

    String getDeviceNameMessage();
    String getWifiUpdateAckMessage();
    String getTCPUpdateAckMessage();
    String getDashioUpdateAckMessage();
    String getMQTTUpdateAckMessage();
    String getResetDeviceMessage();
    // New in 1.3.0. The reply to a factory reset: \t<deviceID>\tRST\tFRST\n (getResetDeviceMessage("FRST")); ""
    // gives RST's
    String getResetDeviceMessage(const String& resetID);
    // New in 1.3.0. A provisioning menu setting: \t<deviceID>\tPROV\t<settingID>[\t<value>]\n. With a value, the
    // setting's value when the menu opens; without, the reply that it was set
    String getProvisioningMessage(const String& settingID, const String& value = "");
    // New in 1.3.0. A line for the Dash app's debug log (device menu, Developer, View Log): a Text Box message to
    // DASH_DBG, which needn't be in the layout. Tabs and newlines in the text become spaces. Send it as any message
    String getDebugLogMessage(const String& text, const String& color = "");

    String getAlarmMessage(const String& alarmID, const String& title, const String& description);
    String getAlarmMessage(Notification alarm);

    String getButtonMessage(const String& controlID);
    String getButtonMessage(const String& controlID, bool on, const String& iconName = "", const String& text = "");

    String getTextBoxMessage(const String& controlID, const String& text, const String& color = "");
    String getTextBoxMessage(const String& controlID, float value, const String& color = "");
    String getTextBoxMessage(const String& controlID, int value, const String& color = "");
    String getTextBoxCaptionMessage(const String& controlID, const String& text, const String& color = "");

    String getSelectorMessage(const String& controlID);
    String getSelectorMessage(const String& controlID, int index);
    String getSelectorMessage(const String& controlID, int index, String selectionItems[], int numItems);
    String getSelectorMessage(const String& controlID, int index, const String& selectionStr);

    String getSliderMessage(const String& controlID, int value);
    String getSliderMessage(const String& controlID, float value);
    String getSliderMessage(const String& controlID);
    String getSingleBarMessage(const String& controlID, int value);
    String getSingleBarMessage(const String& controlID, float value);
    String getSingleBarMessage(const String& controlID);
    String getDoubleBarMessage(const String& controlID, int value1, int value2);
    String getDoubleBarMessage(const String& controlID, float value1, float value2);
    String getDoubleBarMessage(const String& controlID);

    String getKnobMessage(const String& controlID, int value);
    String getKnobMessage(const String& controlID, float value);
    String getKnobMessage(const String& controlID);
    String getKnobDialMessage(const String& controlID, int value);
    String getKnobDialMessage(const String& controlID, float value);
    String getKnobDialMessage(const String& controlID);

    String getDialMessage(const String& controlID, int value);
    String getDialMessage(const String& controlID, float value);
    String getDialMessage(const String& controlID);

    String getDirectionMessage(const String& controlID, int direction, float speed = -1);
    String getDirectionMessage(const String& controlID, float direction, float speed = -1);
    String getDirectionMessage(const String& controlID);

    String getMapWaypointMessage(const String& controlID, const String& trackID, const String& latitude, const String& longitude);
    String getMapWaypointMessage(const String& controlID, const String& trackID, float latitude, float longitude);
    String getMapTrackMessage(const String& controlID, const String& trackID, const String& text, const String& colour, Waypoint waypoints[] = {}, int numWaypoints = 0);

    void addEventLogMessage(String& message, const String& controlID, const String& color, String text[], int numTextRows);
    void addEventLogMessage(String& message, const String& controlID, const String& timeStr, const String& color, String text[], int numTextRows);
    void addEventLogMessage(String& message, const String& controlID, Event events[], int numEvents);

    String getColorMessage(const String& controlID, const String& color);

    String getAudioVisualMessage(const String& controlID, const String& url = "");

    void addChartLineInts(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect, int lineData[], int dataLength);
    void addChartLineFloats(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect, float lineData[], int dataLength);

    String getTimeGraphLine(const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect);
    void addTimeGraphLineFloats(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect, String times[], float lineData[], int dataLength);
    void addTimeGraphLineFloats(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect, time_t times[], float lineData[], int dataLength, bool breakLine = false);
    void addTimeGraphLineFloatsArr(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect, time_t times[], float **lineData, int dataLength, int arrSize);
    void addTimeGraphLineBools(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, String times[], bool lineData[], int dataLength);

    String getTimeGraphPoint(const String& controlID, const String& lineID, float value);
    String getTimeGraphPoint(const String& controlID, const String& lineID, String time, float value);
    void addTimeGraphPointArr(String& message, const String& controlID, const String& lineID, float value[], int arrSize);
    void addTimeGraphPointArr(String& message, const String& controlID, const String& lineID, String time, float value[], int arrSize);

    void addTableClearMessage(String& message, const String& controlID);
    void addTableRowMessage(String& message, const String& controlID, int rowIndex);
    void addTableRowMessage(String& message, const String& controlID, int rowIndex, String rowData[], int dataLength);
    void addTableRowMessage(String& message, const String& controlID, int rowIndex, String rowData[], int dataLength, const String& label, const String& units = "");
    void addTableRowMessage(String& message, const String& controlID, int rowIndex, int rowData[], int dataLength);
    void addTableRowMessage(String& message, const String& controlID, int rowIndex, int rowData[], int dataLength, const String& label, const String& units = "");
    void addTableRowMessage(String& message, const String& controlID, int rowIndex, float rowData[], int dataLength);
    void addTableRowMessage(String& message, const String& controlID, int rowIndex, float rowData[], int dataLength, const String& label, const String& units = "");
    void addTableRowColMessage(String& message, const String& controlID, int rowIndex, int colIndex, int value);   // One cell (TBLX)
    void addTableRowColMessage(String& message, const String& controlID, int rowIndex, int colIndex, float value);

    //  Config messages
    String getConfigNAmessage(const String& _dashboardID = "");
    String getC64ConfigBaseMessage(const String& _dashboardID = "");
    String getC64ConfigMessage(const String& _dashboardID = ""); //??? Obsolete - remove in due course

    String getOnlineMessage();
    String getOfflineMessage();
    
    String getDataStoreEnableMessage(DashStore dashStore);
    // New in 1.3.0. Packs messages (e.g. a STATUS reply: each control's message, one after another) into PKG
    // messages: \t<deviceID>\tPKG\tJAOS\t["TEXT\tT01\t23.45",...]\n, each at most 1400 characters, so a reply of
    // many controls goes in a few messages (one MQTT publish each) instead of many. Returns one or more PKG
    // messages, ready to send; for no messages, one empty PKG
    String getPackageMessages(const String& messages);

    String getControlTypeStr(ControlType controltype);
    ControlType getControlType(const String& controltypeStr);

    String getMQTTSubscribeTopic(const String& userName);
    String getMQTTTopic(const String& userName, MQTTTopicType topic);
    
private:
    String getControlBaseMessage(const String& messageType, const String& controlID);
    void addControlBaseMessage(String& message, const String& messageType, const String& controlID);
    void addLineTypeStr(String& message, LineType lineType);
    void addYaxisSelectStr(String& message, YAxisSelect yAxisSelect);
    void addTimeGraphLineBaseMessage(String& message, const String& controlID, const String& lineID, const String& lineName, LineType lineType, const String& color, YAxisSelect yAxisSelect);
    void addIntArray(String& message, int idata[], int dataLength);
    void addFloatArray(String& message, float fdata[], int dataLength);

    void addWaypointJSON(String& message, Waypoint waypoint);
    void addEventJSON(String& message, Event event);
};

#endif

