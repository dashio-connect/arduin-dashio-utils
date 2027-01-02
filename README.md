# DashIO

So, what is **DashIO**? It is a quick effortless way to connect your IoT device to your phone, tablet or iPad using the free **Dash IoT** app. It allows easy setup of controls such as Dials, Text Boxes, Charts, Graphs, Notifications..., from your IoT device. You can define the look and layout of the controls on your phone from your IoT device. There are three methods to connect to your phone; Bluetooth Low Energy (BLE), TCP or MQTT.

What is **dash** then? **dash** is an IoT platform based on an MQTT server with extra bits added in to allow you to store data, manage your devices, send notifications, share your devices, and save your **Dash** app setup.


## Discord Community

[![](https://img.shields.io/discord/1313341785430429747?color=5865F2&logo=Discord&style=flat-square)](https://discord.gg/fqvhNV3GQB)

Be a part of the DashIO community by joining our [Discord Server](https://discord.gg/fqvhNV3GQB)

## Documentation

For the big picture on **DashIO**, take a look at our website: <a href="https://dashio.io">dashio.io</a>

For all documentation and software guides: <a href="https://dashio.io/documents">dashio.io/documents</a>

## Dash IoT Application

The **Dash** app is free and available for both Apple and Android devices. Use it to create beautiful and powerful user interfaces to your IoT devices.


<img src="https://dashio.io/wp-content/uploads/2020/11/IMG_4154.jpeg" width="200" />

<img src="https://dashio.io/wp-content/uploads/2020/12/IMG_4203.jpeg" width="600" />

## Release Notes

For previous releases, please refer to <a href="https://github.com/dashio-connect/arduino-dashio">github.com/dashio-connect/arduino-dashio</a>, which is now obsolete.

### 1.3.0 (unreleased)

- *WHO* now identifies the layout by its hash (*#* and the 64-bit FNV-1a of the C64 layout, as esp-idf-dashio and zephyr-dashio send it), so the Dash app and the **dash** server see a changed layout without the sketch raising its revision. The revision (*cfgRevision*) is still sent when there's no layout, or an empty one. Added *DashioDevice::getLayoutID()*. About 200–440 bytes of flash; no RAM on most boards.
- Numbers are sent with 5 significant digits and no trailing zeros, the same on every board and as esp-idf-dashio sends them: *0.001234*, *0.12346*, *21*, *12.345*, *1013.2*, *1.2346e+05*. Before, values were rounded to two decimals (on AVR boards a value under 0.005 was sent as *0.00*) or sent as *1.23e-01* below 1, and differed between AVR and other boards. Values of 1000 and above now have fewer decimals (1013.25 is sent as 1013.2). A little smaller on most boards; about 700 bytes of flash on AVR boards that send numbers.
- Fix map waypoints given as *float* on AVR boards: their latitude and longitude were sent as *?*.
- Fix time graph points: they're now in UTC, as their *Z* says. They were formatted with *localtime()*, so a sketch that set a time zone sent local time labelled as UTC; sketches that don't set one send exactly what they did. Sketches with time graphs are also smaller (about 3.8 KB on AVR, 14 KB on an ESP32-S3), and DashioNano33BLE now links on Arduino's Zephyr core.
- Added *DashioDevice::addTableRowColMessage()*, for *int* and *float* values: updates one cell of a table (*TBLX*) instead of its whole row, as esp-idf-dashio does. Its row and column count from 1, where *addTableRowMessage()* counts rows from 0: see the library reference.
- Added *DashioDevice::setSecurityWarnings()*. A board library prints a security warning when a connection starts without a security feature it offers (the first is DashioESP 1.5.0's MQTT without *enableCertCheck()*). Warnings are on unless a sketch calls *setSecurityWarnings(false)*.
- Passwords are no longer printed: with *printMessages* on, the app's WiFi, Dash and MQTT setup messages show \*\*\*\* for the password. The messages *MessageData::getMessageGeneric()* builds for sending are unchanged.
- The shared part of DashIO's session security (*src/sec/*, from esp-idf-dashio) is now in this library, for the board libraries that add it (DashioESP first). Its cryptography comes from the board library. Built only for the ESP32, and for the Pico 2 W and Pico W when the sketch uses DashioGeneric (in development): nothing changes for existing sketches.
- For board libraries with session security (DashioGeneric first): the control types *dashSecurity* and *dashEncrypted* (*SEC*, *ENC*), parsed only when a library sets *MessageData::controlHook*; *DashSecurityLevel*; *DashioDevice::getWhoMessage(level)* (WHO with the security level last), *getConnectMessage(nonce, key)* and *getSecurityMessage()*. *getWhoMessage()* and everything an existing sketch sends are unchanged; the hook costs about 32 bytes of flash on 32-bit boards, nothing on AVR.
- For board libraries: the control type *dataTransfer* (*DATA*, the DashIO data transfer protocol), parsed only when a library sets *MessageData::controlHook*; *dashLibraryControl()* (*DashioControls.h*), the one hook function every feature sets, so session security (*SEC*, *ENC*) and *DATA* can be on together; *DashServerUpload* (*DashioServerUpload.h*), which sends the layout to the **dash** server in acknowledged pieces (DashioESP 1.5.0's *enableLayoutUpload()*); *dashioHashBytes()*. Nothing changes for existing sketches.
- For board libraries: *DashDataReceiver* (*DashioDataReceiver.h*), the receiving half of the DATA protocol (REQUEST, UPDATE, the pull from the **dash** server with SVR_INFO and SVR_UPD, CANCEL, retries and timeouts, the lock to one connection), with no network calls, for DashioESP 1.5.0's firmware updates; ESP32: *MessageData::dataFieldHook* and *loadHook*, so a chunk is decoded as it arrives; the status code *firmwareUpdated*. Nothing changes for existing sketches.
- The shared part of the device certificate store (*src/cert/*, from esp-idf-dashio, as *src/sec/*) is now in this library: DashioESP 1.5.0's and DashioGeneric's device certificates use it, each with its own cryptography. Built only for the ESP32, for the Pico 2 W and Pico W when the sketch uses DashioGeneric, and for the Nano RP2040 Connect when the sketch uses DashioGeneric and includes ArduinoBearSSL; a sketch that doesn't turn certificates on carries none of it. *MessageData::dataFieldHook* is built on the Pico SDK core too (the Pico's certificates take the server's certificate through it), and on the Nano RP2040 Connect with the Arduino Mbed core when the sketch includes ArduinoBearSSL: a few bytes in those sketches, nothing elsewhere.
- New: *DashioDevice::getPackageMessages(messages)*: one or more *PKG JAOS* messages of at most 1400 characters from a string of messages (a *STATUS* reply), as the protocol's reference code builds them. The status code *safEnded*, and *DashStoreAndForward* (*DashioStoreAndForward.h*), store and forward's timing and messages with no network calls, for *enableStoreAndForward()* in DashioESP 1.5.0, DashioMKR1500 1.2.2 and DashioSAMD_NINA 1.3.1.
- New: *getDebugLogMessage(text, color)*, a line for the Dash app's debug log (a Text Box message to *DASH_DBG*); *getProvisioningMessage(settingID, value)* and *getResetDeviceMessage("FRST")*; the control type *provisionDevice* (*PROV*, parsed only by *dashLibraryControl*, as *DATA*). For DashioESP 1.5.0's provisioning menu, BLE Button Enable and factory reset.
- New *StatusCode* values for the status callback, added at the end so existing sketches are unchanged: *bleConnected*, *bleDisconnected*, *tcpConnected*, *tcpDisconnected*, *mqttLoginRefused*, *clockSet*, *certificateInstalled*, *certificateRefused* (raised by DashioESP 1.5.0 on the ESP32; all but the two certificate codes by DashioGeneric 1.0.0). For board libraries, *DashioDevice::reportConnections()* raises the connected and disconnected codes from a count of open connections.
- Fix a heap leak with session security: every message decrypted from an *ENC* left about 20 bytes behind (a *MessageData* made with no buffer still allocated an empty one, which was never freed), so a board with the Dash app connected at S1 slowly ran out of heap. Affects DashioESP 1.5.0 and DashioGeneric over BLE and TCP.
- The library guide (*docs/DashIO_Arduino_Library.md*) lists every *StatusCode* and the boards that report it, and has sections on *getPackageMessages()* and the debug log, and alarms held while MQTT is down.

### 1.2.6 (11 November 2026)

- Added *DASH_SERVER_ID*, for the **dash** server's layout requests.
- Recognise the **dash** server's *SAF END* message (control type *storeAndForward*, ID *SAF_END_ID*), so a sleeping device knows when it has all its Store and Forward messages.
- Fix incoming messages being misread when several arrive together in one MQTT or BLE payload.

### 1.2.5 (30 October 2026)

- Added *MessageData::setBufferSize()* to change the size of a connection's incoming message buffer after construction. Used by DashioESP for *DashioMQTT::incomingBufferSize*.
- Added *DashioDevice::getConfigNAmessage()*
- Fix compile error on AVR boards (*uint*)

### 1.2.4 (9 July 2025)

- Better handling of dashboardID in config messages

### 1.2.3 (8 March 2025)

- Code optimisation
- Update const naming to avoid conflicts

### 1.2.2 (16 October 2024)

- New TextBox message helper functions for Int and Float
- Support for Table Control that will soon be released
- Minor efficiency improvements

### 1.2.1 (1 October 2024)

- Updated library properties

### 1.2.0 (30 September 2024)

- Release to Arduino library




