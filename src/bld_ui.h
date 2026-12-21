/*
 * frank-build — the menus in the firmware's flow (frank-idtech1's idt_ui):
 * the welcome screen and the list of the games on the card before a game,
 * the menu over a paused game (F12, the pad's Back), Settings from both, and
 * the error screens.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "games.h"

#ifdef __cplusplus
extern "C" {
#endif

/* After display_init and frank_input_init */
void bld_ui_init(void);

/* The welcome screen (at boot), then the list until a game is chosen (or
 * the one set to start at boot); the menus' memory given back on the way out */
const bld_title_t *bld_ui_launcher(bool welcome);

/* main.c: the game left for the list (its memory dropped where it is) */
void __attribute__((noreturn)) frank_game_quit(void);

/* Over the running game (settings.c's settings_run, from the game's event
 * loop): Resume, Settings, Quit. The game's memory is put aside meanwhile. */
void bld_ui_ingame(void (*poll)(void));

/* An error screen until a button, then a restart */
void __attribute__((noreturn)) bld_ui_stop(const char *title, const char *line1, const char *line2);
/* An error screen for a second (a loop waiting for the card) */
void bld_ui_wait(const char *title, const char *line);

/* The launcher's memory, given back before a game */
void *bld_ui_take(size_t n);

/* ui_hal_pico.c: the console's pad presses (~C k NAME~) */
void bld_inject_init(void);
/* while a game runs (frank_service): the presses go by in their time, as
 * in the menus, instead of waiting for the next menu (where a "b" sent to
 * the game closed it at once) */
void bld_inject_service(void);

#ifdef __cplusplus
}
#endif
