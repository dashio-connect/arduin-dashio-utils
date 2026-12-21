#!/bin/bash
# Builds and runs the host tests with the computer's own C++ compiler: the layout hash and number
# formatting, and time formatting.
# The C64 layout check uses DashioESP's Toggle_LED example layout, hashed independently in Python.
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
EXAMPLE="$HERE/../../../DashioESP/examples/DashIO_ESP32_Toggle_LED/DashIO_ESP32_Toggle_LED.ino"
OUT="${TMPDIR:-/tmp}/dashio_host_test"
mkdir -p "$OUT"

# The layout as the sketch's string literals join it, and its hash computed in Python
read -r C64 HASH < <(python3 - "$EXAMPLE" <<'EOF'
import re, sys
src = open(sys.argv[1]).read()
block = re.search(r'configC64Str\[\]\s*PROGMEM\s*=(.*?);', src, re.S).group(1)
c64 = "".join(re.findall(r'"([^"]*)"', block))
h = 0xcbf29ce484222325
for b in c64.encode():
    h = ((h ^ b) * 0x100000001b3) & 0xFFFFFFFFFFFFFFFF
print(c64, format(h, "016x"))
EOF
)

c++ -std=c++11 -Wall -Wextra -Werror -DLAYOUT_C64="\"$C64\"" -DLAYOUT_C64_HASH="\"$HASH\"" \
    "$HERE/test_layout_hash.cpp" -o "$OUT/test_layout_hash"
"$OUT/test_layout_hash"

c++ -std=c++11 -Wall -Wextra -Werror "$HERE/test_float.cpp" -o "$OUT/test_float"
"$OUT/test_float"

c++ -std=c++11 -Wall -Wextra -Werror "$HERE/test_time.cpp" -o "$OUT/test_time"
"$OUT/test_time"
