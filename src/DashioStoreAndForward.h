/*
 DashioStoreAndForward.h - Store and forward's device side (STE SAF, SAF END), for any library's MQTT.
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

#ifndef DashioStoreAndForward_h
#define DashioStoreAndForward_h

#include "Dashio.h"

// Store and forward, as zephyr-dashio's DASHIO_APP_EVT_SAF_ENDED: at each login the device asks the Dash server to
// hold the app's commands while it's away (\t<id>\tSTE\tSAF\n on the announce topic, after WHO: the server remembers
// it, so it takes effect from the next login), and the server sends the held commands, then SAF END. The library
// tells the sketch (status safEnded) once they've all been to its callback, or when none came in SAF_END_TIMEOUT_MS
// (the first login, SaF switched off for the device, an older server). While the layout is being uploaded
// (DashServerUpload, which the server may ask for first) safEnded waits for it, so a sketch that disconnects on it
// doesn't cut the upload off. No network calls, so any library's MQTT can use it. Not for sketches.
enum DashSafEvent {
    DASH_SAF_NONE,
    DASH_SAF_ENDED,    // SAF END came, and any layout upload has finished
    DASH_SAF_TIMED_OUT // No SAF END in SAF_END_TIMEOUT_MS
};

class DashStoreAndForward {
public:
    static const uint32_t SAF_END_TIMEOUT_MS = 5000;

    // Each received message. SAF END is the server's; it still goes on to the sketch's callback, as before
    DashSafEvent received(const MessageData *message, bool uploadBusy);
    // Called often, before the session's messages are handled. loggedIn: connected to the server and subscribed.
    // At each login, steMessage is set to the STE SAF message, for the announce topic
    DashSafEvent tick(DashioDevice *device, bool loggedIn, bool uploadBusy, uint32_t nowMs, String &steMessage);
    // Prints what happened and sends safEnded to the sketch's status callback
    static void report(DashioDevice *device, DashSafEvent event);

private:
    bool wasLoggedIn = false;
    bool waiting = false; // For SAF END
    bool endHeld = false; // SAF END came during the layout upload
    uint32_t loginMs = 0;

    DashSafEvent end(DashSafEvent event);
};

#endif
