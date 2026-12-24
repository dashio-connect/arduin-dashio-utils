/*
 DashioServerUpload.h - The layout to the Dash server in acknowledged pieces (DATA CFG SVR_UPD).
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

#ifndef DashioServerUpload_h
#define DashioServerUpload_h

#include "Dashio.h"

// When the Dash server asks a store and forward device for its layout (CFG DASH <columns>), the layout goes to it in
// pieces of CHUNK_SIZE characters, each acknowledged (dashio-connect/dash#52), so a layout of any size reaches it:
//   device: \t<id>\tDATA\tCFG\tSVR_UPD\t{"layoutID","columnNo","chunkNum","numChunks","hash"}\t<chunk>\n (announce)
//   server: \t<id>\tDATA\tCFG\tSVR_ACK|SVR_NACK\t{"chunkNum":n}\n
// The next piece goes on SVR_ACK; a piece is sent again on SVR_NACK or after REPLY_TIMEOUT_MS with no reply, at most
// MAX_RETRIES times, then the upload stops (the server asks again at the next connect). hash is the piece's 64-bit
// FNV-1a as 16 hex digits; layoutID is WHO's. As esp-idf-dashio's DashDataUpdater::startServerUpload.
// No network calls: each call returns the message to send on the announce topic ("" for none), so any library's MQTT
// can use it. Not for sketches.
class DashServerUpload {
public:
    static const uint16_t CHUNK_SIZE = 1000;
    static const uint32_t REPLY_TIMEOUT_MS = 4000; // Over a modem the ACK came about 2.2 s after the piece was queued
    static const uint8_t MAX_RETRIES = 3;

    // CFG DASH from the server: starts again from the first piece, and returns it
    String start(DashioDevice *device, const String& columns, uint32_t nowMs);
    // DATA CFG SVR_ACK or SVR_NACK: the next piece, the same one again, or "" (done, stopped, or not for this upload)
    String reply(const MessageData *message, uint32_t nowMs);
    // Called often: the same piece again after REPLY_TIMEOUT_MS without a reply, else ""
    String tick(uint32_t nowMs);
    bool busy() const { return numChunks > 0; }

private:
    DashioDevice *device = nullptr;
    int columnNo = 1;
    uint16_t numChunks = 0; // 0: no upload
    uint16_t chunkNum = 0;
    uint8_t retries = 0;
    uint32_t sentMs = 0;

    String chunkMessage(uint32_t nowMs);
    String retry(const char *reason, uint32_t nowMs);
    void stop() { numChunks = 0; }
};

#endif
