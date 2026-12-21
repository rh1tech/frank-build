/*
 * frank-build — Redneck Rampage's table for the firmware (src/game_api.h).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>

#include "pico/stdlib.h"

#include "cd_music.h"
#include "driver_frank.h"
#include "frank_game.h"
#include "game_api.h"

extern volatile uint32_t frank_mix_mask;
extern volatile uint32_t frank_pcm_wait_us, frank_pcm_locks;
extern volatile int frank_rq_enable, frank_rq_on;
extern volatile unsigned frank_rq_waits;
extern void frank_resource_totals(int *locked, int *purgeable);
extern const frank_game_setting_t frank_game_settings[];
extern void frank_game_settings_save(void);
extern void *frank_cache_borrow(size_t n);   /* cache1d.c */
extern void frank_cache_return(void);
bool frank_rq_service(void);

/* Core 1 between its video interrupts: the engine's spans (a-c.c, the
 * renderer's pixels), then a step of the sound mixer (frank-redneck's) */
static bool __not_in_flash_func(core1_idle)(void) {
    const bool drew = frank_rq_service();
    return driver_frank_service() || drew;
}

static void report_sound(void) {
    printf("mixer lock: %lu locks by the game, %lu us waiting\n", (unsigned long)frank_pcm_locks,
           (unsigned long)frank_pcm_wait_us);
    printf("music: CD track %s\n", frank_cd_active() ? "playing" : "stopped");
    printf("rsplit: core 1 draws the spans %s (now %s), ring full %lu times\n", frank_rq_enable ? "on" : "off",
           frank_rq_on ? "on" : "off", (unsigned long)frank_rq_waits);
}

const frank_game_api_t GAME_API = {
    .main = frank_game_main,
    .key_event = frank_key_event,
    .timer_advance = frank_timer_advance,
    .fixed_ticks = &frank_fixed_ticks,
    .core1_idle = core1_idle,
    .service = frank_cd_service,   /* the CD music read ahead */
    .audio_open = driver_frank_open,
    .audio_volume = driver_frank_set_volume,
    .audio_stereo = driver_frank_set_stereo,
    .audio_tone = driver_frank_tone,
    .mix_mask = &frank_mix_mask,
    .report_sound = report_sound,
    .resource_totals = frank_resource_totals,
    .cache_borrow = frank_cache_borrow,
    .cache_return = frank_cache_return,
    .settings = frank_game_settings,
    .settings_save = frank_game_settings_save,
};
