#!/bin/bash
# build_matrix.sh — every release variant (tools/release_matrix.sh), three at
# a time, each in its own build directory: the image, or why it failed.
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
cd "$(dirname "$0")/.."
source tools/release_matrix.sh
one() {
    read -r BOARD OUT BE <<< "$1"
    ARGS=(-DFRANK_VIDEO_OUT="$OUT")
    [[ -n "$BE" ]] && ARGS+=(-DFRANK_VGA_BACKEND="$BE")
    if R=$(./build.sh "$BOARD" "${ARGS[@]}" 2>&1); then
        echo "ok     $1: $(echo "$R" | tail -1)"
    else
        echo "FAILED $1: $(echo "$R" | grep -m4 -E "error|overflow|fit|FAILED" | tr '\n' ' ' | cut -c1-400)"
    fi
}
export -f one
printf '%s\n' "${BUILD_CONFIGS[@]}" | xargs -P 3 -I{} bash -c 'one "{}"'
