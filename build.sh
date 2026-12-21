#!/usr/bin/env bash
# build.sh — build the firmware (frank-sdk) for one board.
#   ./build.sh [BOARD] [cmake options...]
#   BOARD: M1 M2 NA NB FZ FN Z0 OP TW AF OL PB (default M2)
#   e.g. ./build.sh M2 -DFRANK_VIDEO_OUT=vga -DFRANK_VGA_BACKEND=pio
#        ./build.sh M2 -DFRANK_VIDEO_OUT=composite
#        ./build.sh M2 -DFRANK_CONSOLE=uart        (the bench: the console on the probe)
#        ./build.sh M2 -DFRANK_BUILD_GAMES=duke3d  (development: one game)
# Output: build/<board>[-<option values>]/<board>_frank-build_<output>.uf2
# FRANK_SDK=<dir> builds against another frank-sdk checkout than ./frank-sdk.
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail
cd "$(dirname "$0")"
# The shell may export a stale PICO_SDK_PATH; use it only if it exists.
[ -d "${PICO_SDK_PATH:-}" ] || PICO_SDK_PATH="$HOME/pico/pico-sdk"
export PICO_SDK_PATH
BOARD=$(echo "${1:-M2}" | tr a-z A-Z)
[ $# -gt 0 ] && shift
b=$(echo "$BOARD" | tr A-Z a-z)
# a directory per variant: the board and the values of the options given
DIR=build/$b
for a in "$@"; do
    case "$a" in -D*=*) v=${a#*=}; DIR=$DIR-$(echo "$v" | tr A-Z a-z | tr ';' '+') ;; esac
done
mkdir -p $DIR
[ -f $DIR/build.ninja ] || \
    cmake -S . -B $DIR -G Ninja -DCMAKE_BUILD_TYPE=Release -DFRANK_BOARD=$BOARD \
        ${FRANK_SDK:+-DFRANK_SDK=$FRANK_SDK} "$@" > $DIR/configure.log 2>&1 || { tail -30 $DIR/configure.log; exit 1; }
# a failed build stops here, its errors shown
if ! cmake --build $DIR > $DIR/build.log 2>&1; then
    grep -E "error|FAILED|overflow|undefined|does not fit" $DIR/build.log | grep -v "^/opt\|^/Applications" | head -40
    echo "build failed: $DIR/build.log" >&2; exit 1
fi
grep -E "warning:" $DIR/build.log | grep -v "NO_ADLIB_DETECTION\|Wno-pointer-sign" | grep "frank-build/src" || true
# the image this configuration links (build.ninja names it)
elf=$DIR/$(grep -o "${b}_frank-build_[a-z0-9]*\.elf" $DIR/build.ninja | head -1)
test -f "$elf"
arm-none-eabi-size "$elf" | tail -1 | awk '{ printf "flash+data %d KB\n", ($1 + $2) / 1024 }'
echo "${elf%.elf}.uf2"
