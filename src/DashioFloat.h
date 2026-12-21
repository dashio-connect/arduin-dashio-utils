/*
 DashioFloat.h - Number formatting for the DashIO comms protocol.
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

// Numbers are sent with 5 significant digits and no trailing zeros (C's "%.5g"), as esp-idf-dashio
// sends them: 0.001234, 0.12346, 21, 12.345, 1013.2, 1.2346e+05.
// AVR's printf has no floating point, so there it's built from dtostre() and dtostrf() following
// C's %g rule. extras/host_test checks that version against snprintf("%.5g") on a computer, with
// DASHIO_FLOAT_AVR_TEST defined and stand-ins for the two avr-libc functions.

#ifndef DashioFloat_h
#define DashioFloat_h

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DASHIO_FLOAT_BUFFER_LEN 16 // "-1.2346e+38" or "-0.00012346", and the terminator

#if defined(__AVR__) || defined(DASHIO_FLOAT_AVR_TEST)

// Drops trailing zeros after a decimal point, and the point if nothing is left after it.
inline void dashioTrimZeros(char *str) {
    if (strchr(str, '.') == nullptr) {
        return;
    }
    size_t len = strlen(str);
    while ((len > 0) && (str[len - 1] == '0')) {
        str[--len] = '\0';
    }
    if ((len > 0) && (str[len - 1] == '.')) {
        str[--len] = '\0';
    }
}

inline void dashioFormatFloat(float value, char buffer[DASHIO_FLOAT_BUFFER_LEN]) {
    // %g's rule: X is the exponent the e-style form would have after rounding to 5 digits.
    // Fixed with 4 - X decimals when -4 <= X < 5, otherwise the e-style form.
    char eStyle[DASHIO_FLOAT_BUFFER_LEN];
    dtostre(value, eStyle, 4, 0);
    char *e = strchr(eStyle, 'e');
    if (e == nullptr) { // nan or inf
        strcpy(buffer, eStyle);
        return;
    }
    // Parsed by hand, and the e-style form written by hand below: atoi and snprintf would pull
    // about 1.5 KB of avr-libc's printf into the sketch
    const char *p = e + 1;
    bool negative = (*p == '-');
    if ((*p == '-') || (*p == '+')) {
        p++;
    }
    int exponent = 0;
    while ((*p >= '0') && (*p <= '9')) {
        exponent = exponent * 10 + (*p++ - '0');
    }
    if (negative) {
        exponent = -exponent;
    }
    if ((exponent >= -4) && (exponent < 5)) {
        dtostrf(value, 1, 4 - exponent, buffer);
        dashioTrimZeros(buffer);
    } else {
        *e = '\0';
        dashioTrimZeros(eStyle);
        // The exponent as C writes it: a sign and two digits (a float's is under 100), whatever
        // dtostre wrote
        size_t len = strlen(eStyle);
        memcpy(buffer, eStyle, len);
        int absExponent = negative ? -exponent : exponent;
        buffer[len++] = 'e';
        buffer[len++] = negative ? '-' : '+';
        buffer[len++] = '0' + absExponent / 10;
        buffer[len++] = '0' + absExponent % 10;
        buffer[len] = '\0';
    }
}

#else

inline void dashioFormatFloat(float value, char buffer[DASHIO_FLOAT_BUFFER_LEN]) {
    snprintf(buffer, DASHIO_FLOAT_BUFFER_LEN, "%.5g", (double)value);
}

#endif

#endif
