/*
 DashioDataReceiver.h - Receiving an asset in hash-checked chunks (the DATA transfer protocol), e.g. firmware.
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

#ifndef DashioDataReceiver_h
#define DashioDataReceiver_h

#include "Dashio.h"

// The receiving half of the DATA transfer protocol, as esp-idf-dashio's DashDataUpdater (docs/protocol.md there):
//   app:    \t<id>\tDATA\t<asset>\tREQUEST\t{"devType","size","numChunks","action"}\n   action UPDATE, DASH or INFO
//   device: \t<id>\tDATA\t<asset>\tREQUEST\t{"action","manuID","modelID","fwVersion","chunkSize"}\n
// UPDATE (the app pushes): the app sends chunk 1, and the device asks for each next one:
//   app:    \t<id>\tDATA\t<asset>\tUPDATE\t{"chunkNum","hash"}\t<base64>\n
//   device: \t<id>\tDATA\t<asset>\tUPDATE\t{"chunkNum":n}\n
// DASH (the device pulls from the Dash server, on the announce topic): SVR_INFO, then SVR_UPD for each chunk, and
// progress to the app as STATUS <percent>. The end is STATUS SUCCESS; a failure is ERR <code>. CANCEL from the app
// stops it. A transfer is locked to the connection (type and handle) and asset that started it: a DATA message from
// another gets ERR 16. hash is the 64-bit FNV-1a of the chunk's bytes as hex. Chunks come base64 on the wire.
// One receiver, for one asset, in a sketch. No network calls: each call fills a DashDataOutput with the messages to
// send, so any library can use it. Not for sketches.

enum DashDataResult {
    DASH_DATA_CONTINUE = 0,
    DASH_DATA_FINISHED = 1,

    DASH_DATA_MESSAGE_ERR = 10,
    DASH_DATA_INVALID_DEVICE_TYPE_ERR = 11,
    DASH_DATA_REVISION_ERR = 12,
    DASH_DATA_NO_CHUNKS_ERR = 13,
    DASH_DATA_INCORRECT_CHUNK = 14,
    DASH_DATA_MEM_OVERFLOW = 15,
    DASH_DATA_NOT_RECEIVING = 16,
    DASH_DATA_CHUNK_HASH_ERR = 17,
    DASH_DATA_CHUNK_TIMEOUT_ERR = 18,
    DASH_DATA_NOT_SUPPORTED = 20,

    DASH_JSON_DECODE_ERR = 101,

    DASH_OTA_BEGIN_ERR = 201,
    DASH_OTA_WRITE_ERR = 202,
    DASH_OTA_END_ERR = 203,
    DASH_OTA_PARTITION_ERR = 204,
    DASH_OTA_IMAGE_TOO_BIG = 205
};

struct DashDataAsset {
    const char *id;     // The DATA asset ID, e.g. "OTA"
    uint16_t chunkSize; // Bytes in a chunk, decoded
    bool serverPull;    // REQUEST with action DASH is allowed
    // Each chunk, checked against its hash, in order from 1. totalSize is the REQUEST's or the server's size (0 if not
    // given). Returns DASH_DATA_CONTINUE, DASH_DATA_FINISHED after the last chunk, or an error code
    int (*store)(const uint8_t *data, size_t len, uint16_t chunkNum, uint16_t numChunks, uint32_t totalSize);
    void (*abort)();    // A transfer ended before its last chunk was stored (cancel, timeout, an error)
};

struct DashDataOutput {
    String toOwner;        // To the connection that started the transfer: ownerType(), ownerHandle()
    String toServer;       // To the Dash server, on the announce topic
    String toSender;       // To the connection the handled message came from (a refusal, INFO)
    bool finished = false; // The last chunk was stored (STATUS SUCCESS is in toOwner)
};

class DashDataReceiver {
public:
    void begin(DashioDevice *device, const DashDataAsset *asset, const char *manuID, const char *modelID, const char *fwVersion);
    // A received message: false if it isn't a DATA message for this asset (the caller passes it on)
    bool handle(const MessageData *message, uint32_t nowMs, DashDataOutput &out);
    // Called often: asks again for a chunk that hasn't come, and ends a transfer that's gone silent
    void tick(uint32_t nowMs, DashDataOutput &out);
    bool busy() const { return state != IDLE; }
    ConnectionType ownerType() const { return owner; }
    uint16_t ownerHandle() const { return ownerHandleValue; }
    // MessageData::dataFieldHook: decodes a chunk into the buffer as it arrives, only from the transfer's own sender
    static void dataField(MessageData *message, int chr);

private:
    enum State { IDLE, WAITING_INFO, RECEIVING };

    static DashDataReceiver *active; // For dataField: one receiver in a sketch

    DashioDevice *device = nullptr;
    const DashDataAsset *asset = nullptr;
    const char *manuID = "";
    const char *modelID = "";
    const char *fwVersion = "";

    State state = IDLE;
    bool pull = false;                 // From the Dash server
    ConnectionType owner = BLE_CONN;
    uint16_t ownerHandleValue = 0;
    uint16_t chunkNum = 0;             // The chunk expected next
    uint16_t numChunks = 0;
    uint32_t totalSize = 0;
    uint8_t hashRetries = 0;
    uint8_t timeoutRetries = 0;
    uint32_t requestMs = 0;            // When the last chunk (or SVR_INFO) was asked for
    int lastPercent = -1;
    String requestedVersion;           // A pull: the version the app asked for, empty for the latest
    String serverVersion;              // A pull: the version on the server

    // The chunk buffer, written by dataField (on the connection's task: BLE and MQTT parse there) and read by handle()
    // (the loop): only one at a time, through chunkReady. Allocated at the first transfer and kept, so dataField never
    // writes to freed memory
    uint8_t *buffer = nullptr;
    size_t dataLength = 0;             // Bytes in the buffer (chunkReady says when handle() may read them)
    volatile bool chunkReady = false;  // A whole chunk is in the buffer, for handle()
    volatile bool accepting = false;   // The data field being parsed is for the buffer
    volatile bool decodeError = false;
    volatile uint32_t lastDataMs = 0;  // Bytes arriving count as activity, so a big chunk on a slow link isn't asked for again
    char quad[4];
    uint8_t quadLength = 0;
    bool padded = false;

    void field(MessageData *message, int chr);
    void decodeQuad();
    int start(const MessageData *message, uint32_t nowMs, DashDataOutput &out);
    int serverInfo(const MessageData *message, uint32_t nowMs, DashDataOutput &out);
    int chunk(const MessageData *message, uint32_t nowMs, DashDataOutput &out);
    void requestChunk(uint32_t nowMs, DashDataOutput &out);
    void requestServer(const char *verb, uint32_t nowMs, DashDataOutput &out);
    void progress(DashDataOutput &out);
    void stop(bool aborted);
    void release() { chunkReady = false; }
    String build(const char *verb, const String& payload); // \t<id>\tDATA\t<asset>\t<verb>\t<payload>\n
    String infoMessage(const char *action);
};

#endif
