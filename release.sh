#!/bin/bash
#
# frank-build — the Build engine games for RP2350
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# https://github.com/rh1tech/frank-build
# SPDX-License-Identifier: GPL-2.0-or-later
#
# release.sh — build the release firmware.
#
# Usage: ./release.sh [VERSION] [--publish]
#   VERSION    e.g. "1.00"; asked for when omitted (default: the next minor)
#   CHANGES="..." (environment): the release's changes, a Markdown list for its notes
#   --publish  also tag vVERSION, push the tag and create a GitHub release
#              with the UF2s (gh CLI); without it the files stay in release/
#
# Output: release/<board>_frank-build_<output>_A_BB.uf2, every variant of
# tools/release_matrix.sh (HDMI on every board, plain DVI while the sound is
# not on HDMI; VGA on M1/M2/OP; composite on M2; the one-pin composite on
# PB). All on frank-sdk, the USB port a keyboard/mouse/gamepad host. The M2
# and PB builds run on hardware; the others are built, not run.
# No game data is included: the player copies each game's data to its
# folder on the SD card (README.md).
#

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
CYAN='\033[0;36m'
NC='\033[0m'

# Build matrix: tools/release_matrix.sh
source "$SCRIPT_DIR/tools/release_matrix.sh"

PUBLISH=0
ARGS=()
for a in "$@"; do
    case "$a" in
        --publish) PUBLISH=1 ;;
        *) ARGS+=("$a") ;;
    esac
done

if [ -z "$PICO_SDK_PATH" ] || [ ! -f "$PICO_SDK_PATH/pico_sdk_init.cmake" ]; then
    export PICO_SDK_PATH="$HOME/pico/pico-sdk"
fi

VERSION_FILE="version.txt"
if [[ -f "$VERSION_FILE" ]]; then
    read -r LAST_MAJOR LAST_MINOR < "$VERSION_FILE"
else
    LAST_MAJOR=1
    LAST_MINOR=0
fi
NEXT_MINOR=$((LAST_MINOR + 1))
NEXT_MAJOR=$LAST_MAJOR
if [[ $NEXT_MINOR -ge 100 ]]; then
    NEXT_MAJOR=$((NEXT_MAJOR + 1))
    NEXT_MINOR=0
fi

echo ""
echo -e "${CYAN}frank-build release builder${NC}"
echo -e "Last version: ${YELLOW}${LAST_MAJOR}.$(printf '%02d' $LAST_MINOR)${NC}"
echo -e "Variants:     ${CYAN}${#BUILD_CONFIGS[@]}${NC} (tools/release_matrix.sh)"
echo ""

DEFAULT_VERSION="${NEXT_MAJOR}.$(printf '%02d' $NEXT_MINOR)"
if [[ ${#ARGS[@]} -gt 0 ]]; then
    INPUT_VERSION="${ARGS[0]}"
    echo -e "Version (from command line): ${CYAN}${INPUT_VERSION}${NC}"
else
    read -p "Enter version [default: $DEFAULT_VERSION]: " INPUT_VERSION
    INPUT_VERSION=${INPUT_VERSION:-$DEFAULT_VERSION}
fi

if [[ "$INPUT_VERSION" == *"."* ]]; then
    MAJOR="${INPUT_VERSION%%.*}"
    MINOR="${INPUT_VERSION##*.}"
else
    read -r MAJOR MINOR <<< "$INPUT_VERSION"
fi
MINOR=$((10#$MINOR))
MAJOR=$((10#$MAJOR))
if [[ $MAJOR -lt 0 || $MINOR -lt 0 || $MINOR -ge 100 ]]; then
    echo -e "${RED}Error: bad version ${INPUT_VERSION}${NC}"
    exit 1
fi

VERSION="${MAJOR}_$(printf '%02d' $MINOR)"
VERSION_DOT="${MAJOR}.$(printf '%02d' $MINOR)"
echo -e "${GREEN}Building release version: ${VERSION_DOT}${NC}"
echo "$MAJOR $MINOR" > "$VERSION_FILE"

RELEASE_DIR="$SCRIPT_DIR/release"
rm -rf "$RELEASE_DIR"
mkdir -p "$RELEASE_DIR"

SUCCEEDED=()
FAILED=()
for CONFIG in "${BUILD_CONFIGS[@]}"; do
    read -r BOARD OUT BE <<< "$CONFIG"
    ARGS=(-DFRANK_VIDEO_OUT="$OUT")
    [[ -n "$BE" ]] && ARGS+=(-DFRANK_VGA_BACKEND="$BE")
    echo ""
    echo -e "${CYAN}Building: $CONFIG${NC}"
    # build.sh: a fresh configure in its own directory per variant
    R=$(./build.sh "$BOARD" "${ARGS[@]}" 2>&1 | tail -1)
    UF2=$R
    if [[ "$R" == *.uf2 && -f "$UF2" ]]; then
        OUTPUT_NAME="$(basename "${UF2%.uf2}")_${VERSION}.uf2"
        cp "$UF2" "$RELEASE_DIR/$OUTPUT_NAME"
        echo -e "  ${GREEN}ok${NC} -> release/$OUTPUT_NAME"
        SUCCEEDED+=("$OUTPUT_NAME")
    else
        echo -e "  ${RED}failed${NC}: $R"
        FAILED+=("$CONFIG")
    fi
done

echo ""
for FNAME in "${SUCCEEDED[@]}"; do
    ls -la "$RELEASE_DIR/$FNAME" | awk '{printf "  %-60s (%s bytes)\n", $9, $5}'
done
echo -e "Version: ${CYAN}${VERSION_DOT}${NC}"
if [[ ${#FAILED[@]} -gt 0 ]]; then
    echo -e "${RED}${#FAILED[@]} variant(s) failed${NC}"
    exit 1
fi

if [[ $PUBLISH -eq 1 ]]; then
    TAG="v${VERSION_DOT}"
    NOTES="$RELEASE_DIR/notes_${VERSION}.md"
    cat > "$NOTES" <<NOTES_EOF
The Build engine games on one RP2350 with 8 MB of PSRAM: Duke Nukem 3D (and NAM), Shadow Warrior, Blood and Redneck Rampage in one firmware, chosen on the card at boot; 640x480 menus (a welcome screen, the game list with box covers, Settings, a menu over the paused game). Built on [frank-sdk](https://github.com/rh1tech/frank-sdk).

${CHANGES:+
**Changes**

${CHANGES}
}
**Firmware**

\`<board>_frank-build_<output>_${VERSION}.uf2\`: the output is \`hdmi\` (plain DVI while the sound is on the board's DAC), \`vga\` (HSTX), \`vgapio\` (VGA on PIO), \`composite\` or \`cvbs\` (one-pin composite, PB). The clocks are set in Settings > System (504 / 126 / 126 MHz by default).

| Board | |
|---|---|
| \`m2\` | Murmulator 2.0 / FRANK M2 (HDMI, VGA, composite) |
| \`m1\` | Murmulator 1.x + Pico 2 (HDMI, VGA) |
| \`na\`, \`nb\` | FRANK Next rev A, rev B |
| \`fz\` | FRANK Z0 |
| \`fn\` | FRANK Nano |
| \`op\` | Olimex PICO-PC + Pico 2 with PSRAM (HDMI, VGA) |
| \`af\` | Adafruit Fruit Jam |
| \`ol\` | Olimex RP2350pc |
| \`pb\` | FRANK PGA rev B (HDMI, one-pin composite) |

Every board needs 8 MB of PSRAM. The M2 and PGA rev B builds are tested on hardware; the others are built, not run yet.

**Install**

1. Hold BOOTSEL, plug the board in and copy the firmware for your board and output to the RP2350 drive (or \`picotool load -f FILE.uf2\`).
2. Copy each game's data to its folder on the SD card (FAT32 or exFAT): \`/duke3d\` (DUKE3D.GRP), \`/nam\` (NAM.GRP, GAME.CON), \`/sw\` (SW.GRP), \`/blood\` (BLOOD.RFF and the rest of Blood 1.21), \`/redneck\` (REDNECK.GRP).
3. Start the board and choose the game. F12 (or a gamepad's Select+Start) opens the menu over it.

No game data is included.
NOTES_EOF
    git add "$VERSION_FILE"
    git commit -m "Release ${VERSION_DOT}" -- "$VERSION_FILE" || true
    git tag -a "$TAG" -m "frank-build ${VERSION_DOT}"
    git push origin HEAD "$TAG"
    gh release create "$TAG" "${SUCCEEDED[@]/#/$RELEASE_DIR/}" --title "frank-build ${VERSION_DOT}" --notes-file "$NOTES"
    echo -e "${GREEN}Published ${TAG}${NC}"
fi
