/*
 * Session security helpers for the Arduino libraries' connections (DashioGeneric, DashioESP): the SEC and ENC
 * controls, wiping secrets, and parsing a decrypted ENC. Header only, so nothing is compiled for a sketch that doesn't
 * include it. Not for sketches.
 */
#pragma once

#include "Dashio.h"
#include <string>
#include "sec/dashio_sec_crypto.hpp"

static constexpr char SEC_CONTROL[] = "SEC"; // The session security controls, which Dashio's parser leaves to
static constexpr char ENC_CONTROL[] = "ENC"; // MessageData::controlHook
static constexpr char SEC_TAG_ID[] = "TAG";  // SEC's IDs: SEC TAG, SEC ENC (FAIL) and SEC KEY
static constexpr char SEC_ENC_ID[] = "ENC";
static constexpr char SEC_KEY_ID[] = "KEY";
static constexpr char SEC_SUCCESS[] = "SUCCESS";
static constexpr char SEC_FAIL[] = "FAIL";

// The parser's hook for the controls it doesn't know (MessageData::controlHook)
inline ControlType securityControl(const String& controlStr) {
    if (controlStr == SEC_CONTROL) {
        return dashSecurity;
    }
    if (controlStr == ENC_CONTROL) {
        return dashEncrypted;
    }
    return unknown;
}

// A control's name, for the security rules (dashSecTcpIncoming) and the log
inline String controlName(DashioDevice *device, ControlType control) {
    switch (control) {
    case dashSecurity: return SEC_CONTROL;
    case dashEncrypted: return ENC_CONTROL;
    default: return device->getControlTypeStr(control);
    }
}

inline void wipe(std::string &str) {
    if (!str.empty()) {
        dashSecZero(&str[0], str.size());
    }
    str.clear();
}

inline void wipe(String &str) {
    if (str.length() > 0) {
        dashSecZero(const_cast<char *>(str.c_str()), str.length());
    }
    str = "";
}

// A message decrypted from an ENC may hold a password: its fields are wiped once it has been handled
inline void wipeFields(MessageData &message) {
    wipe(message.idStr);
    wipe(message.payloadStr);
    wipe(message.payloadStr2);
}

// Plaintext decrypted from an ENC, parsed as if it had come in plain text. True if it held a whole message
inline bool parseDecrypted(const std::string &plain, MessageData &message) {
    bool received = false;
    for (char c : plain) {
        if (message.processChar(c)) {
            received = true;
        }
    }
    return received;
}

// The whole layout as one message (TCP and BLE: with security each message is encrypted whole)
inline String layoutMessage(DashioDevice *device, const String &dashboardID) {
    String message = device->getC64ConfigBaseMessage(dashboardID);
    message.reserve(message.length() + strlen(device->configC64Str) + 1);
    message += device->configC64Str;
    message += String(END_DELIM);
    return message;
}
