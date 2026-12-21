// Host test for the layout hash WHO sends (src/DashioHash.h): the 64-bit FNV-1a of the C64 layout,
// as esp-idf-dashio and zephyr-dashio send it. Run with extras/host_test/run.sh.
#include <stdio.h>
#include <string.h>

#include "../../src/DashioHash.h"

static int failures = 0;

static void check(const char *name, const char *got, const char *want) {
    if (strcmp(got, want) != 0) {
        printf("FAIL %s: got %s, want %s\n", name, got, want);
        failures++;
    }
}

static void checkHash(const char *input, const char *want) {
    char hex[17];
    dashioHashToHex(dashioLayoutHash(input), hex);
    check(input, hex, want);
}

int main() {
    // Standard FNV-1a 64-bit test vectors
    checkHash("", "cbf29ce484222325");
    checkHash("a", "af63dc4c8601ec8c");
    checkHash("foobar", "85944171f73967e8");

    // A C64 layout, checked against zephyr-dashio's fnv1a() (tests/protocol/pytest)
    checkHash(LAYOUT_C64, LAYOUT_C64_HASH);

    // Every hex digit, and leading zeros kept
    char hex[17];
    dashioHashToHex(0x0123456789abcdefULL, hex);
    check("hex digits", hex, "0123456789abcdef");
    dashioHashToHex(0, hex);
    check("zero", hex, "0000000000000000");

    printf("%s: %d failure(s)\n", failures ? "FAILED" : "passed", failures);
    return failures ? 1 : 0;
}
