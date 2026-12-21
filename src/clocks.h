/*
 * frank-build — the clocks the settings choose, put to work at boot, on
 * trial until the menus come up (see clocks.c).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>

#include "settings.h"

#define CLOCKS_CPU_DEFAULT 504
#define CLOCKS_MEM_DEFAULT 126
#define CLOCKS_MEM_SAFE 66

/* the last start at the chosen clocks failed: they are the safe ones again */
extern bool clocks_reverted;

/* The settings' clocks to work (after settings_load); true: the SD card's
 * clock moved, mount it again */
bool clocks_boot(void);
/* the menus are up: the clocks work */
void clocks_boot_ok(void);
/* 504 / 126 / 126 (what the picture takes of them) */
void clocks_defaults(settings_t *s);
/* a CPU clock this picture takes; the memories' tops */
int clocks_fit_cpu(int mhz);
int clocks_psram_top(void);
int clocks_flash_top(void);
