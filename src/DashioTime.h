/*
 DashioTime.h - Time formatting for the DashIO comms protocol.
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

// Times are sent as "YYYY-MM-DDTHH:MM:SSZ" in UTC, as the Z says: gmtime_r, not localtime, which
// gave local time labelled as UTC when a sketch set a time zone.
// The digits are written by hand: strftime pulls in newlib's time zone code, whose strtol clashes
// with the Arduino Zephyr core's (the link fails), and printf would add about 1.5 KB on AVR.
// No Arduino dependency, so extras/host_test can build it on a computer.

#ifndef DashioTime_h
#define DashioTime_h

#include <time.h>

#define DASHIO_TIME_BUFFER_LEN 21 // "2026-12-21T09:30:00Z" and the terminator

inline char *dashioPutDigits(char *p, int value, int digits) {
    for (int i = digits - 1; i >= 0; i--) {
        p[i] = '0' + (value % 10);
        value /= 10;
    }
    return p + digits;
}

inline void dashioFormatUTCTime(time_t t, char buffer[DASHIO_TIME_BUFFER_LEN]) {
    struct tm utc;
    gmtime_r(&t, &utc);
    char *p = buffer;
    p = dashioPutDigits(p, utc.tm_year + 1900, 4);
    *p++ = '-';
    p = dashioPutDigits(p, utc.tm_mon + 1, 2);
    *p++ = '-';
    p = dashioPutDigits(p, utc.tm_mday, 2);
    *p++ = 'T';
    p = dashioPutDigits(p, utc.tm_hour, 2);
    *p++ = ':';
    p = dashioPutDigits(p, utc.tm_min, 2);
    *p++ = ':';
    p = dashioPutDigits(p, utc.tm_sec, 2);
    *p++ = 'Z';
    *p = '\0';
}

#endif
