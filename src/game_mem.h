/*
 * frank-build — the games' memory (ld/memmap_build.ld.in): one game's at a
 * time in the game block (SRAM) and in the games' PSRAM.
 *
 * game_mem_load() makes a game ready to run: its SRAM code and data and its
 * PSRAM data loaded from the flash, its .bss zero, its constructors run.
 * Before that the block is the menus' (the launcher's screens).
 *
 * Over a running game the menus take the block too: game_mem_out() puts it
 * aside in PSRAM and game_mem_in() brings it back. Nothing of the game may
 * run between the two (its SRAM code is in the block): core 1's idle work
 * is stopped first (display_set_idle).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef FRANK_GAME_MEM_H
#define FRANK_GAME_MEM_H

#include <stdbool.h>
#include <stddef.h>

#include "game_api.h"

#ifdef __cplusplus
extern "C" {
#endif

/* the game libraries in this firmware (GAME_ENGINE_*, src/games.h) */
typedef struct {
    const char *id;                  /* "duke3d" */
    const frank_game_api_t *api;
    unsigned sram_bytes, psram_bytes; /* its parts of the block and of PSRAM */
} game_engine_t;

int game_engine_count(void);
const game_engine_t *game_engine(int i);
const game_engine_t *game_engine_find(const char *id);

/* Load it (once, before it runs); false: no such engine */
bool game_mem_load(const game_engine_t *e);
const game_engine_t *game_mem_loaded(void);
/* The game gone (it quit to the list): the block the menus' again */
void game_mem_unload(void);

/* What of the block the menus take, to be put aside over a game */
size_t game_mem_out_bytes(void);
/* That much of it to `aside` (PSRAM) and back, over a running game */
void game_mem_out(void *aside);
void game_mem_in(void);
bool game_mem_is_out(void);

/* The block's size (the menus' screen and what is after it) */
size_t game_mem_block_bytes(void);

#ifdef __cplusplus
}
#endif

#endif
