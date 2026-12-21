// Host test for number formatting (src/DashioFloat.h): the AVR version, built from dtostre() and
// dtostrf(), must give exactly what snprintf("%.5g") gives, which every other board uses.
// Run with extras/host_test/run.sh.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Stand-ins for the two avr-libc functions, as avr-libc documents them. They're declared before the
// header, which calls them; like the real ones they're given no buffer size, and the header's
// buffers are DASHIO_FLOAT_BUFFER_LEN (16), which every value fits.
static const size_t STAND_IN_BUFFER_LEN = 16;
static char *dtostre(double val, char *s, unsigned char prec, unsigned char) {
    snprintf(s, STAND_IN_BUFFER_LEN, "%.*e", prec, val);
    return s;
}
static char *dtostrf(double val, signed char width, unsigned char prec, char *s) {
    snprintf(s, STAND_IN_BUFFER_LEN, "%*.*f", width, prec, val);
    return s;
}

#define DASHIO_FLOAT_AVR_TEST
#include "../../src/DashioFloat.h"
static_assert(STAND_IN_BUFFER_LEN == DASHIO_FLOAT_BUFFER_LEN, "the stand-ins must use the header's buffer size");

static int failures = 0;
static int checked = 0;

static void check(float value) {
    char want[32];
    char got[DASHIO_FLOAT_BUFFER_LEN];
    snprintf(want, sizeof(want), "%.5g", (double)value);
    dashioFormatFloat(value, got);
    checked++;
    if (strcmp(got, want) != 0) {
        if (failures < 20) {
            printf("FAIL %.9g: got %s, want %s\n", (double)value, got, want);
        }
        failures++;
    }
}

int main() {
    // Rounding edges around each switch between fixed and e-style, and the examples in the header
    const float edges[] = {0.0001f, 0.00009999949f, 0.000099999f, 0.001234f, 0.123456f, 0.5f, 1.0f,
                           3.14159f, 9.99995f, 12.345f, 21.0f, 99999.0f, 99999.5f, 99994.0f, 100000.0f,
                           123456.0f, 1013.25f, 1e30f, 1.5e-12f, 7.0f, 10.0f, 100.0f};
    for (float v : edges) {
        check(v);
        check(-v);
    }
    // Every decade from 1e-12 to 1e30, with mantissas across 1..10
    srand(1);
    for (int decade = -12; decade <= 30; decade++) {
        for (int i = 0; i < 200; i++) {
            float mantissa = 1.0f + 9.0f * (float)rand() / (float)RAND_MAX;
            float v = mantissa * powf(10.0f, (float)decade);
            check(v);
            check(-v);
        }
    }
    printf("%s: %d of %d values differ\n", failures ? "FAILED" : "passed", failures, checked);
    return failures ? 1 : 0;
}
