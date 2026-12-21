/*
 * frank-build — Blood's table for the firmware (src/game_api.h).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>

#include "game_api.h"
#include "frank_game.h"
#include "driver_frank.h"

extern volatile uint32_t frank_mix_mask;
extern volatile uint32_t opl_frank_ticks, opl_frank_writes, opl_frank_frames;
extern volatile uint32_t frank_pcm_wait_us, frank_pcm_locks;
extern void frank_resource_totals(int *locked, int *purgeable);
extern const frank_game_setting_t frank_game_settings[];
extern void frank_game_settings_save(void);
extern void *frank_cache_borrow(size_t n);   /* cache1d.c */
extern void frank_cache_return(void);

/* blood.cpp's welcome in the game's art (frank-blood's frwelcome.cpp): the
 * launcher's is the welcome here */
void frank_welcome_game(void) {}
void frank_welcome_hold(void) {}

static void report_sound(void) {
    printf("mixer lock: %lu locks by the game, %lu us waiting\n", (unsigned long)frank_pcm_locks,
           (unsigned long)frank_pcm_wait_us);
    printf("music: %lu ticks, %lu OPL writes, %lu frames\n", (unsigned long)opl_frank_ticks,
           (unsigned long)opl_frank_writes, (unsigned long)opl_frank_frames);
}

const frank_game_api_t GAME_API = {
    .main = frank_game_main,
    .key_event = frank_key_event,
    .timer_advance = frank_timer_advance,
    .fixed_ticks = &frank_fixed_ticks,
    .core1_idle = driver_frank_service,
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
