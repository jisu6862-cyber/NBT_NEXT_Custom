# SPDX-License-Identifier: GPL-3.0-only
# run the health checks inside the qnx-open-host image
set -eu
module=/src/apps/boost-sport/screens/health
cd /src/build/boost-sport/health
export TMPDIR="$PWD"

cc -std=c99 -O2 -Wall -Wextra -Werror -I/src "$module/test_logic.c" "$module/health.c" "$module/reading.c" -o test_logic
./test_logic
cc -std=c99 -O2 -Wall -Wextra -Werror -I/src -I. -isystem zlib-headers \
    "$module/test_draw.c" "$module/health.c" "$module/reading.c" "$module/draw.c" "$module/track.c" \
    art.S -l:libz.so.1 -o test_draw
./test_draw
python3 -B "$module/check_png.py"
