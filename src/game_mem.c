/*
 * frank-build — the games' memory (see game_mem.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "game_mem.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_heap.h"
#include "games_enabled.h"   /* the build's: FRANK_HAS_<ID> */

typedef void (*init_fn_t)(void);

typedef struct {
    game_engine_t pub;
    uint8_t *ram, *ram_end;          /* its SRAM code and data, from ... */
    const uint8_t *ram_load;         /* ... the flash */
    uint8_t *bss, *bss_end;
    uint8_t *pdata, *pdata_end;      /* PSRAM */
    const uint8_t *pdata_load;
    uint8_t *pbss, *pbss_end;
    init_fn_t *preinit, *preinit_end, *init, *init_end;
} engine_t;

#define ENGINE_SYMS(n)                                                                                     \
    extern const frank_game_api_t n##__GAME_API;                                                           \
    extern uint8_t __##n##_ram_start__[], __##n##_ram_end__[], __##n##_bss_start__[], __##n##_bss_end__[]; \
    extern const uint8_t __##n##_ram_load__[], __##n##_pdata_load__[];                                     \
    extern uint8_t __##n##_pdata_start__[], __##n##_pdata_end__[], __##n##_pbss_start__[],                 \
        __##n##_pbss_end__[];                                                                              \
    extern init_fn_t __##n##_preinit_start__[], __##n##_preinit_end__[], __##n##_init_start__[],           \
        __##n##_init_end__[];
#define ENGINE(n)                                                                                          \
    {{#n, &n##__GAME_API, 0, 0},                                                                           \
     __##n##_ram_start__, __##n##_ram_end__, __##n##_ram_load__, __##n##_bss_start__, __##n##_bss_end__, \
     __##n##_pdata_start__, __##n##_pdata_end__, __##n##_pdata_load__, __##n##_pbss_start__,              \
     __##n##_pbss_end__, __##n##_preinit_start__, __##n##_preinit_end__, __##n##_init_start__,            \
     __##n##_init_end__},

#if FRANK_HAS_DUKE3D
ENGINE_SYMS(duke3d)
#endif
#if FRANK_HAS_SW
ENGINE_SYMS(sw)
#endif
#if FRANK_HAS_BLOOD
ENGINE_SYMS(blood)
#endif
#if FRANK_HAS_REDNECK
ENGINE_SYMS(redneck)
#endif

static engine_t engines[] = {
#if FRANK_HAS_DUKE3D
    ENGINE(duke3d)
#endif
#if FRANK_HAS_SW
    ENGINE(sw)
#endif
#if FRANK_HAS_BLOOD
    ENGINE(blood)
#endif
#if FRANK_HAS_REDNECK
    ENGINE(redneck)
#endif
};
#define N_ENGINES ((int)(sizeof(engines) / sizeof(engines[0])))

/* the linker script's */
extern uint8_t __game_block_start__[], __game_block_limit__[], __game_area__[], __psram_game_start__[];

static engine_t *loaded;
static bool is_out;
static uint8_t *aside;   /* the block, over a game, in PSRAM (the menus') */

int game_engine_count(void) { return N_ENGINES; }

const game_engine_t *game_engine(int i) {
    if (i < 0 || i >= N_ENGINES) return NULL;
    engine_t *e = &engines[i];
    e->pub.sram_bytes = (unsigned)(e->bss_end - __game_block_start__);
    e->pub.psram_bytes = (unsigned)(e->pbss_end - __psram_game_start__);
    return &e->pub;
}

const game_engine_t *game_engine_find(const char *id) {
    for (int i = 0; i < N_ENGINES; i++)
        if (!strcmp(engines[i].pub.id, id)) return game_engine(i);
    return NULL;
}

size_t game_mem_block_bytes(void) { return (size_t)(__game_block_limit__ - __game_block_start__); }

bool game_mem_load(const game_engine_t *pub) {
    engine_t *e = NULL;
    for (int i = 0; i < N_ENGINES; i++)
        if (&engines[i].pub == pub) e = &engines[i];
    if (!e) return false;
    /* the whole block: the frames black, nothing of the menus' left */
    memset(__game_block_start__, 0, (size_t)(__game_area__ - __game_block_start__));
    memcpy(e->ram, e->ram_load, (size_t)(e->ram_end - e->ram));
    memset(e->bss, 0, (size_t)(e->bss_end - e->bss));
    memcpy(e->pdata, e->pdata_load, (size_t)(e->pdata_end - e->pdata));
    memset(e->pbss, 0, (size_t)(e->pbss_end - e->pbss));
    loaded = e;
    is_out = false;
    /* its heap: the PSRAM after its data, as in its own port */
    if (!game_heap_start(e->pbss_end)) printf("game %s: on frank-sdk's heap\n", e->pub.id);
    printf("game %s: SRAM %u KB (code and data %u KB), PSRAM %u KB\n", e->pub.id,
           (unsigned)((e->bss_end - __game_block_start__) >> 10), (unsigned)((e->ram_end - e->ram) >> 10),
           (unsigned)((e->pbss_end - __psram_game_start__) >> 10));
    /* its C++ constructors (Blood, Redneck), its memory in place */
    for (init_fn_t *f = e->preinit; f < e->preinit_end; f++) (*f)();
    for (init_fn_t *f = e->init; f < e->init_end; f++) (*f)();
    return true;
}

const game_engine_t *game_mem_loaded(void) { return loaded ? &loaded->pub : NULL; }

void game_mem_unload(void) {
    loaded = NULL;
    is_out = false;
    aside = NULL;
}

/* what of the block the menus take: their 640x480 screen, and PIO HDMI's
 * tables for it after it (display.c's frank_video_hires_memory) */
#define MENUS_TAKE (640 * 480 + 28 * 1024)

size_t game_mem_out_bytes(void) {
    const size_t n = game_mem_block_bytes();
    return n < MENUS_TAKE ? n : MENUS_TAKE;
}

void game_mem_out(void *to) {
    if (is_out) return;
    aside = to;
    memcpy(aside, __game_block_start__, game_mem_out_bytes());
    is_out = true;
}

void game_mem_in(void) {
    if (!is_out) return;
    memcpy(__game_block_start__, aside, game_mem_out_bytes());
    is_out = false;
}

bool game_mem_is_out(void) { return is_out; }
