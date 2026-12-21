/*
 * frank-build — the screen: a game's 320x200 8-bit frames, or the menus'
 * 640x480, on frank-sdk's video (frank/video.h: 320x240 shown 2x2 at
 * 640x480, HDMI with its sound).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * The game's two frame buffers are the start of the game block in SRAM
 * (ld/memmap_build.ld.in), so the output's row callback (core 1's line
 * interrupt) returns their rows as they are: 200 rows in the middle of the
 * 240, black above and below. The swap is done in the vsync callback.
 *
 * The menus' screen is the game block too, from its start: while it is up
 * (display_ui) the rows are its, at 640x480 (frank-idtech1's).
 *
 * frank_video_set_palette() waits while a palette it was given is not yet
 * shown (it is taken at the next vertical blank). The game sets one nearly
 * every frame in a fade, and the benchmarks run without vsync: a palette is
 * handed on only once the last one is out (the output's frame count moved),
 * else it is kept and handed on by the next call or the next present.
 */
#include "display.h"

#include <string.h>

#include "pico/stdlib.h"
#include "hardware/sync.h"

#include "frank/platform.h"
#include "frank/video.h"

#define TOP ((FRANK_VIDEO_H - DISPLAY_H) / 2)
#define UI_W 640
#define UI_H 480

/* the linker script's */
extern uint8_t __game_fb__[], __game_block_start__[], __game_block_limit__[];
#define FB(i) (__game_fb__ + (i) * (DISPLAY_W * DISPLAY_H))

/* The one-pin composite has no 640x480: the menus are halved onto its
 * 320x240 there, each pixel the brightest of its 2x2 by the menus'
 * palette, so thin light text stays (frank-idtech1's) */
#if FRANK_VIDEO_OUT_CVBS
#define UI_HALF 1
static volatile bool ui_half;
static uint8_t ui_lum[256];
static uint8_t half_row[2][DISPLAY_W] __attribute__((aligned(4)));
#else
#define UI_HALF 0
#endif

static volatile uint8_t front;       /* buffer on screen */
static volatile int8_t pending = -1; /* buffer to show from the next frame */
static volatile bool ui_on;          /* the menus' 640x480 */

static const uint8_t *__not_in_flash_func(row_fn)(uint32_t row) {
#if UI_HALF
    if (ui_on && ui_half) {
        if (row >= UI_H / 2) return NULL;
        const uint8_t *a = __game_block_start__ + 2 * row * UI_W, *b = a + UI_W;
        uint8_t *d = half_row[row & 1];
        for (int x = 0; x < DISPLAY_W; x++, a += 2, b += 2) {
            uint8_t p = a[0], q = a[1], r = b[0], t = b[1];
            if (ui_lum[q] > ui_lum[p]) p = q;
            if (ui_lum[t] > ui_lum[r]) r = t;
            d[x] = ui_lum[r] > ui_lum[p] ? r : p;
        }
        return d;
    }
#endif
    if (ui_on) return row < UI_H ? __game_block_start__ + row * UI_W : NULL;
    if (row < TOP || row >= TOP + DISPLAY_H) return NULL;   /* black */
    return FB(front) + (row - TOP) * DISPLAY_W;
}

static void (*volatile vsync_hook)(void);
/* frank-duke: work done once a frame on core 1 but outside the scanout's
 * interrupt (which must be done within a line, 32 us) */
static void (*volatile frame_task)(void);
static volatile uint32_t frame_count;

static void __not_in_flash_func(vsync_fn)(void) {
    if (pending >= 0) {
        front = (uint8_t)pending;
        pending = -1;
    }
    void (*hook)(void) = vsync_hook;
    if (hook) hook();
    frame_count++;   /* frank-duke: for the frame task (core 1's loop) */
}

/* core 1's idle work: the game's (its mixer), or none while no game is in
 * the game block; the loops it went through, to know it left the last one */
static bool (*volatile core1_idle)(void);
static volatile uint32_t core1_loops;

/* Core 1 between the output's interrupts: the frame task once a frame, then
 * the idle work (the sound mixer) */
static void __not_in_flash_func(core1_loop)(void) {
    static uint32_t task_done;
    void (*task)(void) = frame_task;
    const uint32_t n = frame_count;
    if (task && n != task_done) {
        task_done = n;
        task();
    }
    bool (*idle)(void) = core1_idle;
    if (idle) idle();
    core1_loops++;
}

static void core1_main(void) {
    frank_video_run(core1_loop);   /* the output's interrupt on this core */
}

/* The palette: staged here, handed to the output when it is free */
static uint8_t pal_rgb[256 * 3];
static bool pal_staged;
static uint32_t pal_frame;   /* frame_count when the output was given one */
static bool pal_given;

static void pal_flush(void) {
    if (!pal_staged || ui_on) return;
    if (pal_given && frame_count == pal_frame) return;   /* the last one not shown yet */
    pal_staged = false;
    pal_given = true;
    pal_frame = frame_count;
    frank_video_set_palette(pal_rgb, 3);
}

bool display_init(void) {
    for (int i = 0; i < 256; i++) pal_rgb[i * 3] = pal_rgb[i * 3 + 1] = pal_rgb[i * 3 + 2] = (uint8_t)i;
    frank_video_init();
    frank_video_set_row_callback(row_fn);
    frank_video_set_vsync_callback(vsync_fn);
    frank_video_set_palette(pal_rgb, 3);
    frank_launch_core1(core1_main);
    return true;
}

void display_set_idle(bool (*idle1)(void)) {
    core1_idle = idle1;
    /* once core 1 has been round its loop, it is out of the last one */
    const uint32_t n = core1_loops;
    const uint64_t until = time_us_64() + 200000;
    while (core1_loops == n && time_us_64() < until) tight_loop_contents();
}

void display_clear(void) {
    pending = -1;
    front = 0;
    memset(__game_fb__, 0, 2 * DISPLAY_W * DISPLAY_H);
}

uint8_t *display_backbuffer(void) {
    /* While a swap is pending the back buffer is the pending one: drawing
     * into it again just updates the frame about to be shown. */
    return FB(pending >= 0 ? pending : front ^ 1);
}

void display_present(bool wait) {
    pal_flush();
    pending = (int8_t)(front ^ 1);
    if (wait)
        while (pending >= 0) tight_loop_contents();
}

uint8_t *display_front(void) {
    return FB(front);
}

void display_set_vsync_hook(void (*hook)(void)) {
    vsync_hook = hook;
}

void display_set_frame_task(void (*task)(void)) {
    frame_task = task;
}

uint8_t *display_flip(void) {
    pal_flush();
    pending = -1;
    front ^= 1;
    return FB(front ^ 1);
}

void display_set_palette(const uint8_t *rgb, int first, int count) {
    for (int i = 0; i < count && first + i < 256; i++, rgb += 3)
        memcpy(pal_rgb + (first + i) * 3, rgb, 3);
    pal_staged = true;
    pal_flush();
}

const uint8_t *display_palette(void) {
    return pal_rgb;
}

void display_palette_sync(void) {
    while (pal_staged && !ui_on) {
        pal_flush();
        tight_loop_contents();
    }
}

uint32_t display_frames(void) {
    return frame_count;
}

bool display_wait_vsync(void) {
    const uint32_t f = frame_count;
    const uint64_t until = time_us_64() + 50000;
    while (frame_count == f)
        if (time_us_64() > until) return false;
    return true;
}

/* ---- the menus' 640x480 (frank-idtech1's graphics_set_ui) ---- */

bool display_ui(bool on) {
    if (on == ui_on) return true;
    /* black over the change: its frame shows the other mode's rows */
    static const uint8_t black[256 * 3];
    frank_video_set_palette(black, 3);
    display_wait_vsync();
    bool half = false;
    if (!frank_video_set_mode(on ? UI_W : FRANK_VIDEO_W, on ? UI_H : FRANK_VIDEO_H)) {
        /* no 640x480: halved on the 320x240 the output has (cvbs) */
        if (!on || !UI_HALF || !frank_video_set_mode(FRANK_VIDEO_W, FRANK_VIDEO_H)) return false;
        half = true;
    }
#if UI_HALF
    ui_half = half;
#else
    (void)half;
#endif
    ui_on = on;
    display_wait_vsync();
    display_wait_vsync();   /* PIO HDMI takes the mode at a frame's start: done with its tables */
    /* off: the screen stays black; display_game_palette() once the game's
     * frames are back where they belong (they are the menus' screen) */
    return true;
}

void display_game_palette(void) {
    pal_staged = true;
    pal_given = false;
    pal_flush();
}

bool display_ui_on(void) { return ui_on; }

uint8_t *display_ui_screen(void) { return __game_block_start__; }

void display_ui_palette(const uint8_t *rgb) {
#if UI_HALF
    for (int i = 0; i < 256; i++) {
        const uint8_t *c = rgb + i * 3;
        ui_lum[i] = (uint8_t)((c[0] * 77 + c[1] * 150 + c[2] * 29) >> 8);
    }
#endif
    if (ui_on) frank_video_set_palette(rgb, 3);
}

#if FRANK_VIDEO_OUT_VGA && FRANK_VIDEO_VGA_SCAN
/* VGA on PIO (frank-sdk's vga_scan): its colour tables (17 KB) and four line
 * templates (4 x 1108 bytes), for good, in the SRAM. Its default takes them
 * from frank-sdk's SRAM heap, which this firmware has none of (the game
 * block takes the SRAM: ld/memmap_build.ld.in): it panicked at boot ("VGA
 * cannot make 640x480@60 here"). Asked more (its PWM colour), it falls back
 * to the dither. */
#define VGA_MEM (17408 + 4 * 1108)
void *frank_video_vga_alloc(uint32_t size) {
    static uint32_t mem[(VGA_MEM + 3) / 4];
    static bool given;
    if (given || size > sizeof mem) return NULL;
    given = true;
    return mem;
}
#endif

/* PIO HDMI's 640x480 tables: the game block past the menus' screen, only
 * while the menus are shown (they are set up anew each time the mode comes on) */
void *frank_video_hires_memory(size_t n) {
    uint8_t *p = __game_block_start__ + UI_W * UI_H;
    return p + n <= __game_block_limit__ ? p : NULL;
}
