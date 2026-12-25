/*
 DashioControls.h - The controls the Arduino libraries parse through MessageData::controlHook (SEC, ENC, DATA).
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

#ifndef DashioControls_h
#define DashioControls_h

#include "Dashio.h"

// The parser leaves controls it doesn't know to MessageData::controlHook, a single function. Every feature that needs
// one (session security: SEC and ENC; the DATA transfer protocol; the provisioning menu: PROV) sets this one, so
// turning on a second feature doesn't take the first one's controls away. A sketch that turns none on carries none
// of it. Not for sketches.
inline ControlType dashLibraryControl(const String& controlStr) {
    if (controlStr == "SEC") {
        return dashSecurity;
    }
    if (controlStr == "ENC") {
        return dashEncrypted;
    }
    if (controlStr == "DATA") {
        return dataTransfer;
    }
    if (controlStr == "PROV") {
        return provisionDevice;
    }
    return unknown;
}

#endif
