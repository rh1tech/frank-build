/*
 * frank-build — a game's box cover for the launcher (see titles.c), and the
 * colour reduction the menus' pictures go through.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "games.h"
#include "ui/art.h"

/* The title's box cover, in at most maxc colours; false: none */
bool bld_title_art(const bld_title_t *t, art_t *art, int maxc);

/* A picture of 256-colour indices to at most maxc colours (median cut over
 * the colours used, weighted by how much): map[i] is index i's new one,
 * out[0..*n-1] the new colours (0xRRGGBB) */
void bld_reduce(const uint8_t *px, int npx, const uint8_t (*pal)[3], int maxc, uint8_t map[256], uint32_t *out,
                int *n);
