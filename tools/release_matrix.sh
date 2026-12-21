# release_matrix.sh — the release variants (the single-game ports'):
# "BOARD OUTPUT [VGA back-end]". HDMI on every board (plain DVI while the
# sound is not on HDMI); VGA on M2 and OP (HSTX's DispHSTX and PIO) and M1
# (PIO); composite on M2; FRANK PGA rev B (PB) on HDMI and on the one-pin
# composite (cvbs). The clocks are the settings' (504 by default; the
# composites' are fixed: 504, cvbs 501).
# The UKTailwind (TW) is left out, as by the ports: 378 MHz is its top; the
# Waveshare RP2350-PiZero (Z0) too: it builds (./build.sh Z0), no release.
# Sourced by release.sh and tools/build_matrix.sh.
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
BUILD_CONFIGS=()
for b in M1 M2 NA NB FZ FN OP AF OL PB; do BUILD_CONFIGS+=("$b hdmi"); done
BUILD_CONFIGS+=("M2 vga hstx" "M2 vga pio" "OP vga hstx" "OP vga pio" "M1 vga pio" "M2 composite" "PB cvbs")
