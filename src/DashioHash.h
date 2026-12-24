/*
 DashioHash.h - The layout hash for the DashIO comms protocol's WHO message.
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

// The layout hash WHO sends: "#" and the 64-bit FNV-1a of the C64 layout, exactly as Get Layout
// serves it, in 16 lower-case hex digits. The same as esp-idf-dashio and zephyr-dashio, so the app
// and the Dash server see a changed layout without the sketch raising its revision.
// No Arduino dependency beyond pgm_read_byte (where there is one), so extras/host_test can build it
// on a computer.

#ifndef DashioHash_h
#define DashioHash_h

#include <stdint.h>

#if defined(ARDUINO)
    #include "Arduino.h"
#endif
// The layout may be in PROGMEM (AVR, ESP8266), so it's read with pgm_read_byte, as the libraries
// do when they send it. A name of our own, so pgm_read_byte isn't defined for anyone else.
#ifdef pgm_read_byte
    #define DASHIO_READ_BYTE(addr) pgm_read_byte(addr)
#else
    #define DASHIO_READ_BYTE(addr) (*(const unsigned char *)(addr))
#endif

#define DASHIO_HASH_HEX_LEN 17 // 16 hex digits and the terminator

inline uint64_t dashioLayoutHash(const char *c64) {
    uint64_t hash = 0xcbf29ce484222325ULL;
    for (;;) {
        uint8_t c = DASHIO_READ_BYTE(c64++);
        if (c == 0) {
            break;
        }
        hash ^= c;
        hash *= 0x100000001b3ULL;
    }
    return hash;
}

// The same hash over len bytes (a piece of a layout, for the DATA transfer protocol)
inline uint64_t dashioHashBytes(const char *data, size_t len) {
    uint64_t hash = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < len; i++) {
        hash ^= (uint8_t)DASHIO_READ_BYTE(data + i);
        hash *= 0x100000001b3ULL;
    }
    return hash;
}

// Written out digit by digit: AVR's printf has no %llx. No table of digits, which AVR and the
// ESP8266 would keep in RAM.
inline void dashioHashToHex(uint64_t hash, char hex[DASHIO_HASH_HEX_LEN]) {
    for (int i = 15; i >= 0; i--) {
        uint8_t nibble = hash & 0x0F;
        hex[i] = (nibble < 10) ? ('0' + nibble) : ('a' + nibble - 10);
        hash >>= 4;
    }
    hex[16] = '\0';
}

#endif
