/*
 * frank-build — what the firmware reaches of a game. Every game's library
 * has its symbols renamed <id>__ (tools/ns_lib.sh), so this table, its
 * <id>__GAME_API (games/<id>/glue/game_api.c), is the only way in.
 *
 * A game's memory (its SRAM code and data, its PSRAM data) is only there
 * while it is loaded (src/game_mem.h): nothing here may be called before
 * game_mem_load(), nor while the menus over a paused game have its SRAM.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef FRANK_GAME_API_H
#define FRANK_GAME_API_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A setting of the game's own (its config file), shown on a page of the
 * menus' Settings. get and set run with the game's memory in place: the
 * menus take a copy before, and set what changed after. */
enum { GS_INT, GS_BOOL, GS_RADIO };
enum { GS_PAGE_PICTURE, GS_PAGE_SOUND, GS_PAGE_CONTROLS, GS_PAGE_PAD, GS_PAGE_GAME, GS_PAGE_COUNT };

typedef struct {
    const char *label;
    uint8_t kind, page;              /* GS_*, GS_PAGE_* */
    int16_t lo, hi;                  /* GS_INT, GS_RADIO */
    const char *const *opts;         /* GS_RADIO: a name for each value lo..hi */
    const char *help;
    int (*get)(void);
    void (*set)(int v);
} frank_game_setting_t;

typedef struct {
    /* the game's main (its command line); returns when it quits */
    int (*main)(int argc, const char **argv);
    /* a Build scancode pressed (1) or released (0), from the console */
    void (*key_event)(int code, int down);
    /* deterministic runs: the 120 Hz timer advanced by n per shown frame */
    void (*timer_advance)(int n);
    int *fixed_ticks;
    /* core 1 between its video interrupts: the mixer (and Redneck's spans);
     * true when it did something */
    bool (*core1_idle)(void);
    /* from the game's event loop (frank_service), or NULL: Redneck's CD
     * music read ahead */
    void (*service)(void);
    /* the console's own commands of this game (console.h's), or NULL */
    const void *console_cmds;

    /* the sound (glue/driver_frank.c): an output (frank/audio.h) opened on
     * core 0, or the fallback; the volume (256 = unity); stereo, swapped or
     * mono; a test tone */
    int (*audio_open)(int out, int fallback);
    void (*audio_volume)(uint32_t v256);
    void (*audio_stereo)(int mode);
    void (*audio_tone)(uint32_t hz, uint32_t ms);
    volatile uint32_t *mix_mask;     /* bit 0 effects, bit 1 music (bench) */

    /* the console's reports: the sound's counters, the resource cache */
    void (*report_sound)(void);
    void (*resource_totals)(int *locked, int *purgeable);

    /* n bytes of its engine cache for the menus over it, NULL: none free
     * (what is unlocked there is dropped); given back by cache_return */
    void *(*cache_borrow)(size_t n);
    void (*cache_return)(void);

    /* the game's settings (ended by a NULL label), and its config file written */
    const frank_game_setting_t *settings;
    void (*settings_save)(void);
} frank_game_api_t;

#ifdef __cplusplus
}
#endif

#endif
