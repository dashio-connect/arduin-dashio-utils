// Host test for time formatting (src/DashioTime.h): must match strftime("%Y-%m-%dT%H:%M:%SZ") of
// gmtime for any time, and stay UTC when a time zone is set. Run with extras/host_test/run.sh.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/DashioTime.h"

static int failures = 0;
static int checked = 0;

static void check(time_t t) {
    char want[32];
    char got[DASHIO_TIME_BUFFER_LEN];
    struct tm utc;
    gmtime_r(&t, &utc);
    strftime(want, sizeof(want), "%Y-%m-%dT%H:%M:%SZ", &utc);
    dashioFormatUTCTime(t, got);
    checked++;
    if (strcmp(got, want) != 0) {
        if (failures < 20) {
            printf("FAIL %lld: got %s, want %s\n", (long long)t, got, want);
        }
        failures++;
    }
}

int main() {
    setenv("TZ", "NZST-12NZDT,M9.5.0,M4.1.0/3", 1); // a time zone must make no difference
    tzset();
    const time_t fixed[] = {0, 946684799, 946684800, 1766309400, 1782864000, 2147483647, 951782400};
    for (time_t t : fixed) {
        check(t);
    }
    for (time_t t = 0; t < 4102444800; t += 86399 * 7 + 3601) { // to 2100, many times of day
        check(t);
    }
    char got[DASHIO_TIME_BUFFER_LEN];
    dashioFormatUTCTime(1766309400, got);
    if (strcmp(got, "2025-12-21T09:30:00Z") != 0) {
        printf("FAIL known time: got %s\n", got);
        failures++;
    }
    printf("%s: %d of %d times differ\n", failures ? "FAILED" : "passed", failures, checked);
    return failures ? 1 : 0;
}
