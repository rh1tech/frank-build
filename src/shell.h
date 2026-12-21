/*
 * frank-build — the game's loading screen (see shell.c).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef FRANK_SHELL_H
#define FRANK_SHELL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* True while the loading screen is up (the game's palette is held back). */
extern bool shell_active;
extern bool shell_art;

/* The loading screen for `title`, in the game's frame buffer */
void shell_loading(const char *title);
/* The game's first frame: drop it, show `game_rgb` (may be NULL). */
void shell_release(const uint8_t *game_rgb);
/* A line onto it (and the console) */
void shell_printf(const char *fmt, ...);
/* The game's own boot messages, into its log only. */
void shell_puts_quiet(const char *s);

/* frank-blood's welcome in the game's art (none here) */
int shell_art_lines(const char **lines, int max);
void shell_game_art(void (*redraw)(void));
void shell_game_art_end(void);

#ifdef __cplusplus
}
#endif

#endif
