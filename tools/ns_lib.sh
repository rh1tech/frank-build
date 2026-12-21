#!/bin/sh
# frank-build — a game's library with every symbol it defines renamed
# PREFIX<name>, so that four games built from the same engine (each its own
# copy of jfbuild, jfaudiolib, jfmact, the OPL music and the board glue) link
# into one firmware. What a game takes from the firmware (frank-sdk, the
# display, the settings, libc) it does not define, so it stays as it is.
# The firmware reaches a game through its PREFIXGAME_API (src/game_api.h).
#
#   tools/ns_lib.sh OBJCOPY NM PREFIX IN.a OUT.a
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
OBJCOPY=$1 NM=$2 PREFIX=$3 IN=$4 OUT=$5
"$NM" -g --defined-only "$IN" | awk -v p="$PREFIX" 'NF == 3 { print $3 " " p $3 }' | sort -u > "$OUT.syms"
rm -f "$OUT"
"$OBJCOPY" --redefine-syms="$OUT.syms" "$IN" "$OUT"
