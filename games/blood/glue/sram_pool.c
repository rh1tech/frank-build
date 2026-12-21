/*
 * frank-build — Blood's SRAM pool for its hot tables (frank-blood's main.c):
 * screen.cpp's NORMAL shade table (64 x 256), read for every pixel. Its
 * .bss stays in SRAM, in Blood's part of the game block (game.cmake's
 * SRAM_FILES).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdint.h>
#include <stddef.h>

#define SRAM_POOL_BYTES (16u * 1024u)
static uint8_t sram_pool[SRAM_POOL_BYTES] __attribute__((aligned(8)));
static uint32_t sram_pool_used;

void *frank_sram_alloc(uint32_t bytes) {
    bytes = (bytes + 7u) & ~7u;
    if (sram_pool_used + bytes > SRAM_POOL_BYTES) return NULL;
    void *p = sram_pool + sram_pool_used;
    sram_pool_used += bytes;
    return p;
}
