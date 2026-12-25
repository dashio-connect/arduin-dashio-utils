/*
 DashioStoreAndForward.cpp - Store and forward's device side (STE SAF, SAF END), for any library's MQTT.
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

#include "DashioStoreAndForward.h"

DashSafEvent DashStoreAndForward::end(DashSafEvent event) {
    waiting = false;
    endHeld = false;
    return event;
}

DashSafEvent DashStoreAndForward::received(const MessageData *message, bool uploadBusy) {
    if ((message->control == storeAndForward) && (message->idStr == SAF_END_ID) && waiting && !endHeld) {
        if (uploadBusy) {
            endHeld = true;
            return DASH_SAF_NONE;
        }
        return end(DASH_SAF_ENDED);
    }
    return DASH_SAF_NONE;
}

DashSafEvent DashStoreAndForward::tick(DashioDevice *device, bool loggedIn, bool uploadBusy, uint32_t nowMs, String &steMessage) {
    if (loggedIn && !wasLoggedIn) { // Logged in: WHO has gone
        steMessage = String(DELIM);
        steMessage += device->deviceID;
        steMessage += F("\tSTE\tSAF\n");
        waiting = true;
        endHeld = false;
        loginMs = nowMs;
    } else if (!loggedIn) {
        waiting = false; // The connection dropped: the next login starts again
        endHeld = false;
    }
    wasLoggedIn = loggedIn;
    if (endHeld && !uploadBusy) {
        return end(DASH_SAF_ENDED);
    }
    if (waiting && !endHeld && ((nowMs - loginMs) > SAF_END_TIMEOUT_MS)) {
        return end(DASH_SAF_TIMED_OUT);
    }
    return DASH_SAF_NONE;
}

void DashStoreAndForward::report(DashioDevice *device, DashSafEvent event) {
    if (event == DASH_SAF_NONE) {
        return;
    }
    Serial.println((event == DASH_SAF_TIMED_OUT) ? F("Store and forward: no SAF END from the Dash server") : F("Store and forward: held messages done"));
    device->onStatusCallback(safEnded);
}
