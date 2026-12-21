/*
 * frank-build — the clocks the settings choose (frank-idtech1's fui_cfg.c):
 * the image starts at the safe ones, FRANK_CPU_MHZ (252; composite 504) /
 * 66 / 66 MHz; the settings' (504 / 126 / 126 by default) are put to work
 * here, before the picture and the sound start, and the PSRAM is tested at
 * them. A clock that does not work must not lock the board out: while a
 * start with them is on trial, watchdog scratch 3 says so and the watchdog
 * is short; the menus coming up end the trial. A start that hangs or crashes
 * before then comes back with the mark set, and the settings go to the safe
 * clocks, as after a failed PSRAM test.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "clocks.h"

#include <stdio.h>
#include <stdlib.h>

#include "frank/clocks.h"
#include "frank/platform.h"
#include "frank/psram.h"
#include "hardware/clocks.h"
#include "hardware/vreg.h"
#include "hardware/watchdog.h"
#include "hardware/xip_cache.h"
#include "pico/stdlib.h"
#include "settings.h"

#ifndef BUILD_CPU_FIXED
#define BUILD_CPU_FIXED 0
#endif

bool clocks_reverted;
static bool guard_armed;

/* The clocks the picture can take: 640x480 wants a multiple of 126 MHz,
 * PIO HDMI a multiple of 252 (a 378 there is 504, or 252 on a board whose
 * top is lower) */
int clocks_fit_cpu(int mhz) {
    if (BUILD_CPU_FIXED) return FRANK_CPU_MHZ;
    if (mhz != 252 && mhz != 378 && mhz != 504) return CLOCKS_CPU_DEFAULT;
#if (FRANK_VIDEO_HDMI_BACKEND_PIO || FRANK_VIDEO_USE_PIO) && !FRANK_VIDEO_OUT_VGA && !FRANK_VIDEO_OUT_COMPOSITE
    if (mhz == 378) return FRANK_BOARD_CPU_MHZ >= 504 ? 504 : 252;
#endif
    return mhz;
}

/* the memories' tops: the board file's (its tuned speeds), 133 / 66 without */
int clocks_psram_top(void) {
#ifdef FRANK_BOARD_PSRAM_MHZ
    return FRANK_BOARD_PSRAM_MHZ;
#else
    return 133;
#endif
}

int clocks_flash_top(void) {
#ifdef FRANK_BOARD_FLASH_MHZ
    return FRANK_BOARD_FLASH_MHZ;
#else
    return 66;
#endif
}

void clocks_defaults(settings_t *s) {
    s->cpu_mhz = clocks_fit_cpu(CLOCKS_CPU_DEFAULT);
    s->psram_mhz = CLOCKS_MEM_DEFAULT;
    s->flash_mhz = CLOCKS_MEM_DEFAULT;
}

static void safe(settings_t *s) {
    s->cpu_mhz = FRANK_CPU_MHZ;
    s->psram_mhz = s->flash_mhz = CLOCKS_MEM_SAFE;
}

static bool is_safe(const settings_t *s) {
    return s->cpu_mhz == FRANK_CPU_MHZ && s->psram_mhz == CLOCKS_MEM_SAFE && s->flash_mhz == CLOCKS_MEM_SAFE;
}

/* frank-sdk sets voltage, flash timing and the clock in a safe order; the
 * board file's flash read delay at its own clock and flash speed, the rule's
 * at any other */
static void set_clocks(int cpu, int psram, int flash) {
    const unsigned v = cpu >= 500   ? VREG_VOLTAGE_1_65   /* 504, the one-pin composite's 501 */
                       : cpu >= 378 ? VREG_VOLTAGE_1_50
                       : cpu > 252  ? VREG_VOLTAGE_1_30
                                    : VREG_VOLTAGE_1_10;
    int rx = -1;
#if defined(FRANK_BOARD_FLASH_RXDELAY) && defined(FRANK_BOARD_FLASH_MHZ) && defined(FRANK_BOARD_CPU_MHZ)
    if (cpu == FRANK_BOARD_CPU_MHZ && flash >= FRANK_BOARD_FLASH_MHZ) rx = FRANK_BOARD_FLASH_RXDELAY;
#endif
    xip_cache_clean_all();   /* nothing written back to the PSRAM at the new timing but new data */
    if (!frank_clocks_apply((unsigned)cpu, v, (unsigned)flash, rx)) printf("clocks: %d MHz cannot be made\n", cpu);
    frank_psram_retime((unsigned)psram);
    frank_console_reclock();
}

/* a pattern and its inverse over a block of the PSRAM, past the cache */
#define TEST_BYTES (256u * 1024u)

static bool psram_test(void) {
    uint32_t *buf = malloc(TEST_BYTES);
    if (!buf) return true;   /* nothing to test with */
    volatile uint32_t *u = (volatile uint32_t *)((uintptr_t)buf - FRANK_PSRAM_BASE + FRANK_PSRAM_NOCACHE);
    bool ok = true;
    for (uint32_t inv = 0; inv < 2 && ok; inv++) {
        for (unsigned i = 0; i < TEST_BYTES / 4; i++) u[i] = (i * 0x9E3779B9u + 0x5A5A0F0Fu) ^ -inv;
        for (unsigned i = 0; i < TEST_BYTES / 4 && ok; i++) ok = u[i] == ((i * 0x9E3779B9u + 0x5A5A0F0Fu) ^ -inv);
    }
    xip_cache_invalidate_range((uintptr_t)buf - XIP_BASE, TEST_BYTES);
    free(buf);
    return ok;
}

/* watchdog scratch 3 (frank-sdk keeps 0, 5 and 6): a start on trial */
#define SCRATCH 3
#define TRYING 0x42440001u   /* "BD" */

/* the bench: "~C hang~" restarts as a start that hung at the chosen clocks */
static void cmd_hang(const char *a) {
    (void)a;
    printf("hang: restarting with the trial mark set\n");
    watchdog_hw->scratch[SCRATCH] = TRYING;
    frank_reboot_clean(false);
}

bool clocks_boot(void) {
    const uint32_t mark = watchdog_hw->scratch[SCRATCH];
    watchdog_hw->scratch[SCRATCH] = 0;
    frank_console_add("hang", cmd_hang, "restart as a start that hung at the chosen clocks (the bench)");
    settings_t *s = settings_board();
    s->cpu_mhz = clocks_fit_cpu(s->cpu_mhz);
    if (s->psram_mhz > clocks_psram_top()) s->psram_mhz = clocks_psram_top();
    if (s->flash_mhz > clocks_flash_top()) s->flash_mhz = clocks_flash_top();
    if (is_safe(s)) return false;
    if (mark == TRYING) {
        printf("clocks: the last start at %d / %d / %d MHz did not finish: back to %d / %d / %d\n", s->cpu_mhz,
               s->psram_mhz, s->flash_mhz, FRANK_CPU_MHZ, CLOCKS_MEM_SAFE, CLOCKS_MEM_SAFE);
        safe(s);
        clocks_reverted = true;
        settings_save();
        return false;
    }
    watchdog_hw->scratch[SCRATCH] = TRYING;   /* a hang from here: the safe clocks next time */
    frank_watchdog_start(8000);
    guard_armed = true;
    set_clocks(s->cpu_mhz, s->psram_mhz, s->flash_mhz);
    if (!psram_test()) {
        printf("clocks: the PSRAM failed its test at %d MHz: back to %d / %d / %d\n", s->psram_mhz, FRANK_CPU_MHZ,
               CLOCKS_MEM_SAFE, CLOCKS_MEM_SAFE);
        set_clocks(FRANK_CPU_MHZ, CLOCKS_MEM_SAFE, CLOCKS_MEM_SAFE);
        safe(s);
        clocks_reverted = true;
        settings_save();
    }
    printf("clocks: %lu / %d / %d MHz (CPU / PSRAM / flash at most)\n", (unsigned long)(clock_get_hz(clk_sys) / 1000000),
           s->psram_mhz, s->flash_mhz);
    return true;   /* the SD card's SPI clock moved: mount it again */
}

void clocks_boot_ok(void) {
    frank_boot_ok();   /* frank-sdk's boot guard: this boot counts as good */
    if (!guard_armed) return;
    guard_armed = false;
    watchdog_hw->scratch[SCRATCH] = 0;   /* the clocks work */
    frank_watchdog_start(16000);         /* the platform's period again */
}
