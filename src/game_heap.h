/*
 * frank-build — the running game's heap: the PSRAM after its own data
 * (see game_heap.c).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>

/* Every allocation from here on comes from base to the end of the PSRAM
 * (once; frank-sdk's heap must have nothing in use). false: it stays
 * frank-sdk's. */
bool game_heap_start(void *base);
/* Everything in it dropped (a game quit to the list: the menus' from here) */
void game_heap_reset(void);
void game_heap_report(void);
/* What it has free (frank-sdk's before a game) */
size_t game_heap_free(void);
