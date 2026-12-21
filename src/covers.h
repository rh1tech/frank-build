/*
 * frank-build — the games' box covers for the launcher (tools/mkcovers.py
 * makes covers_data.c from assets/covers at build time).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef struct {
    const char *id;          /* the game's (games.h) */
    int w, h, ncolors;
    const uint32_t *pal;     /* 0xRRGGBB */
    const uint8_t *px;       /* w x h colour numbers */
} cover_t;

/* ended by a NULL id */
extern const cover_t covers[];
