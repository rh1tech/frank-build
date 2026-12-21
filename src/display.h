/*
 * frank-build — the screen: a game's 320x200 8-bit frames (frank-sdk's
 * video), or the menus' 640x480.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Two 320x200 frame buffers at the start of the game block (SRAM): the game
 * draws into the back buffer and display_present() swaps them at the start
 * of the next output frame, so the scanout never shows a half-drawn picture
 * and nothing is copied. The image is frank-sdk's 640x480p60: every pixel
 * doubled both ways, 200 rows letterboxed in 240.
 */
#ifndef FRANK_DISPLAY_H
#define FRANK_DISPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DISPLAY_W 320
#define DISPLAY_H 200

/* Start the output; its interrupts run on core 1. */
bool display_init(void);
/* What core 1 runs in a loop between them (the game's mixer); NULL for
 * nothing. Returns once core 1 is out of the last one. */
void display_set_idle(bool (*idle1)(void));
/* Both frame buffers black, the first on screen (a game's start) */
void display_clear(void);
/* The buffer to draw the next frame into. */
uint8_t *display_backbuffer(void);
/* Show the back buffer from the next frame on. With `wait`, return only once
 * it is on screen (the old front buffer is then free to draw into). */
void display_present(bool wait);
/* Show the back buffer from the next row on (no waiting; a frame may show a
 * tear) and return the new back buffer, which held the previous picture. */
uint8_t *display_flip(void);
/* Palette entries as 8-bit R, G, B triplets; takes effect at the next frame
 * once the last palette given is shown (else from a later present). */
void display_set_palette(const uint8_t *rgb, int first, int count);
/* The game's palette as last set (256 R, G, B triplets) */
const uint8_t *display_palette(void);
/* Wait until the palette set last is handed to the output (screens drawn
 * without a present). */
void display_palette_sync(void);
/* The buffer on screen now. */
uint8_t *display_front(void);
/* Called on core 1 at the start of every output frame (interrupt context,
 * must live in RAM), NULL for none. */
void display_set_vsync_hook(void (*hook)(void));
/* frank-duke: `task` runs once a frame on core 1, outside the interrupt
 * (anything longer than a few microseconds); NULL stops it */
void display_set_frame_task(void (*task)(void));
/* Frames sent to the output so far. */
uint32_t display_frames(void);
/* Until the next frame starts (false: no frames, 50 ms) */
bool display_wait_vsync(void);

/* The menus: 640x480 from the game block's start (display_ui_screen), in
 * their own palette; false: the output has no 640x480. Nothing of a game may
 * be in the block meanwhile (src/game_mem.h). */
bool display_ui(bool on);
/* Back from the menus (display_ui(false) leaves the screen black): the
 * game's palette again, its frames in place */
void display_game_palette(void);
bool display_ui_on(void);
uint8_t *display_ui_screen(void);
void display_ui_palette(const uint8_t *rgb);

#ifdef __cplusplus
}
#endif

#endif
