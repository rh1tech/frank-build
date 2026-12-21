/*
 * frank-build — a word lettered as the Duke Nukem 3D logo is: condensed
 * heavy letters, a scuffed gold face lit along its top and left, extruded
 * down and to the left (steel and rust), a black outline.
 *
 * Its colours are the palette's last LOGO_COLORS entries (theme.h's
 * LOGO_BASE): dukelogo_palette() sets them in pal_master.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once

/* cw a glyph cell's width, h the letters' height, gap between letters,
 * depth the extrusion, ps the size of the face's pattern and its bevel
 * (1 for small letters, 2 for big ones) */
typedef struct {
    int cw, h, gap, depth, ps;
} dukelogo_size_t;

void dukelogo_palette(void);
/* the width of text at that size (the extrusion and outline not counted) */
int dukelogo_width(const char *text, const dukelogo_size_t *sz);
/* text with its face's top left at x, y, into the current target (gfx.h).
 * Letters: B U I L D K E N M A R F 3 */
void dukelogo_draw(int x, int y, const char *text, const dukelogo_size_t *sz);
