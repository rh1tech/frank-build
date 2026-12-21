/*
 * frank-build — the welcome screen (see welcome.h): Shrapnel City by night,
 * as Duke Nukem 3D shows Los Angeles: dark towers to the top of the screen,
 * lit windows by the thousand, red beacons on their roofs, an overcast sky;
 * BUILD lettered as the game's logo is.
 *
 * The city is made once into ui_bg (three rows of towers, the far ones
 * smaller and dimmer), its windows blurred into a soft glow, out of focus
 * behind the text that goes over it. It lives on: the clouds drift on the
 * screen itself, a quarter of the sky's rows a frame, only where ui_bg is
 * bare sky (never over the text); the beacons blink in the palette.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "welcome.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dukelogo.h"
#include "ui_core.h"

/* the picture's colours, in the art entries */
#define C_CLOUD (ART_BASE + 0)     /* 16: the overcast sky, dark to lit by the city */
#define N_CLOUD 16
#define C_GLOW (ART_BASE + 16)     /* 24: the towers, dark to the glow of their windows */
#define N_GLOW 24
#define C_BEACON (ART_BASE + 40)   /* 2: the red lights, two sets blinking in turn */
#define N_SCENE 42                 /* the city's colours */

#define LOGO_Y 80                  /* the letters' top */
#define FRANK_Y 40                 /* FRANK above them */
#define SUB_Y 196
#define SKY_H 300                  /* the clouds are above this */
#define FOOT1_Y 436                /* frank-nes's: the version, the board, its clocks */
#define FOOT2_Y 456                /* and the author */
#define FRAMES 420

static const dukelogo_size_t big = {11, 84, 5, 5, 1};

static uint32_t hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 0x8DA6B343u ^ (uint32_t)y * 0xD8163841u;
    h ^= h >> 13;
    h *= 0x85EBCA6Bu;
    return h ^ (h >> 16);
}

/* 0..255, bilinear on a lattice of cw x ch cells */
static int vn2(int x, int y, int cw, int ch) {
    const int cx = x / cw, cy = y / ch, fx = (x % cw) * 256 / cw, fy = (y % ch) * 256 / ch;
    const int a = (int)(hash2(cx, cy) & 255), b = (int)(hash2(cx + 1, cy) & 255);
    const int c = (int)(hash2(cx, cy + 1) & 255), d = (int)(hash2(cx + 1, cy + 1) & 255);
    const int top = a + (b - a) * fx / 256, bot = c + (d - c) * fx / 256;
    return top + (bot - top) * fy / 256;
}

static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

static int clampi(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }

/* ---- the city ---- */

/* a row of towers (0 near, 1 mid, 2 far): their sizes, their windows */
typedef struct {
    int top_min, top_max;   /* their roofs' heights */
    int w_min, w_max;       /* their widths */
    int cell_w, cell_h;     /* a window's cell, */
    int win_w, win_h;       /* the window in it */
    int lit;                /* windows lit, of 256 */
} row_t;

static const row_t rows_of[3] = {   /* all below the title's text */
    {330, 400, 60, 130, 7, 9, 4, 4, 56},
    {280, 350, 40, 90, 5, 7, 3, 3, 72},
    {240, 300, 26, 60, 4, 5, 2, 2, 90},
};

#define MAX_TOWERS 24
typedef struct {
    int x0, x1, top;
    uint32_t seed;
} tower_t;

static tower_t towers[3][MAX_TOWERS];
static int ntowers[3];

static void towers_make(void) {
    for (int r = 0; r < 3; r++) {
        const row_t *R = &rows_of[r];
        ntowers[r] = 0;
        int x = -(int)(hash2(r, 3) % 40);
        for (int i = 0; x < GFX_W && ntowers[r] < MAX_TOWERS; i++) {
            const uint32_t h = hash2(i * 7 + r, 77 + r);
            tower_t *t = &towers[r][ntowers[r]++];
            t->x0 = x;
            t->x1 = x + R->w_min + (int)(h % (unsigned)(R->w_max - R->w_min));
            t->top = R->top_min + (int)((h >> 8) % (unsigned)(R->top_max - R->top_min));
            t->seed = h;
            /* the near and mid towers leave gaps for the ones behind */
            x = t->x1 + (r < 2 ? (int)((h >> 16) % 50) : 0);
        }
    }
}

/* tower t of row r at (x, y): its windows' light there, 0..255 (the far
 * ones dimmer); a beacon: -1 or -2 */
static int tower_light(int r, const tower_t *t, int x, int y) {
    static const int bright[3] = {255, 190, 130};
    const row_t *R = &rows_of[r];
    const int lx = x - t->x0 - 2, ly = y - t->top - 3;
    if (y - t->top < 2 && r < 2 && (x - t->x0 < 2 || t->x1 - x <= 2) && (t->seed >> 3 & 1))
        return -1 - (int)(t->seed >> 4 & 1);
    if (lx < 0 || ly < 0 || x >= t->x1 - 2) return 0;
    const int cx = lx / R->cell_w, cy = ly / R->cell_h;
    if (lx % R->cell_w >= R->win_w || ly % R->cell_h >= R->win_h) return 0;
    const uint32_t h = hash2(cx * 31 + (int)(t->seed & 1023), cy * 17 + (int)(t->seed >> 10 & 1023));
    /* whole floors lit or dark, here and there */
    const uint32_t floor = hash2(cy + (int)t->seed, 5) & 255;
    int lit = R->lit;
    if (floor < 30) lit = 230;
    else if (floor > 200) lit = 10;
    if ((int)(h & 255) >= lit) return 0;
    return bright[r] * (160 + (int)(h >> 16 & 63) * 3 / 2) / 256;   /* some brighter than others */
}

/* the overcast sky at (x, y), drifted by `drift` px: streaks of cloud */
static uint8_t sky_px(int x, int y, int drift) {
    const int n = (vn2(x + drift + 4000, y + 4000, 90, 14) * 2 + vn2(x + drift * 2 + 4000, y + 9000, 33, 6)) / 3;
    const int v = n * (N_CLOUD - 1) * 16 / 255 * (60 + y * 120 / SKY_H) / 256 + bayer[y & 3][x & 3] - 8;
    return (uint8_t)(C_CLOUD + clampi(v / 16, N_CLOUD));
}

/* a box blur of radius 2 across a row (or down a column: step GFX_W) */
static void blur_line(uint8_t *p, int n, int step, uint8_t *tmp) {
    for (int i = 0; i < n; i++) tmp[i] = p[i * step];
    int sum = tmp[0] * 3 + tmp[1] + tmp[2];
    for (int i = 0; i < n; i++) {
        p[i * step] = (uint8_t)(sum / 5);
        sum += tmp[i + 3 < n ? i + 3 : n - 1] - tmp[i - 2 >= 0 ? i - 2 : 0];
    }
}

static void city(uint8_t *px) {
    towers_make();
    /* the windows' light, the beacons, and the sky, then the light blurred
     * (three times each way: close to a gaussian) */
    uint8_t *light = ui_back;   /* scratch: the screen is composed later */
    static uint8_t tmp[GFX_W] UI_PSRAM_BSS;
    for (int x = 0; x < GFX_W; x++)
        for (int y = 0; y < GFX_H; y++) {
            int v = -3;   /* the sky */
            for (int r = 0; r < 3 && v == -3; r++)
                for (int i = 0; i < ntowers[r] && v == -3; i++) {
                    const tower_t *t = &towers[r][i];
                    if (x >= t->x0 && x < t->x1 && y >= t->top) v = tower_light(r, t, x, y);
                }
            const int p = y * GFX_W + x;
            light[p] = (uint8_t)(v > 0 ? v : 0);
            px[p] = (uint8_t)(v == -3 ? sky_px(x, y, 0) : v < 0 ? C_BEACON - 1 - v : C_GLOW);
        }
    for (int k = 0; k < 3; k++) {
        for (int y = 0; y < GFX_H; y++) blur_line(light + y * GFX_W, GFX_W, 1, tmp);
        for (int x = 0; x < GFX_W; x++) blur_line(light + x, GFX_H, GFX_W, tmp);
    }
    /* the towers' outline blurred too: their roofs fade into the haze */
    uint8_t *cover = malloc(GFX_W * GFX_H);
    if (cover) {
        for (int p = 0; p < GFX_W * GFX_H; p++) cover[p] = px[p] >= C_GLOW ? 255 : 0;
        for (int k = 0; k < 4; k++) {
            for (int y = 0; y < GFX_H; y++) blur_line(cover + y * GFX_W, GFX_W, 1, tmp);
            for (int x = 0; x < GFX_W; x++) blur_line(cover + x, GFX_H, GFX_W, tmp);
        }
    }
    /* the towers in their glow, dithered into the sky at their edges (the
     * beacons stay where they are whole) */
    for (int p = 0; p < GFX_W * GFX_H; p++) {
        const int x = p % GFX_W, y = p / GFX_W, b = bayer[y & 3][x & 3];
        const int c = cover ? cover[p] : (px[p] >= C_GLOW ? 255 : 0);
        if (c * 16 / 256 <= b) {   /* the sky, or the haze at a roof */
            if (px[p] >= C_GLOW) px[p] = sky_px(x, y, 0);
            continue;
        }
        if (px[p] >= C_BEACON && c == 255) continue;
        px[p] = (uint8_t)(C_GLOW + clampi((light[p] * (N_GLOW - 1) * 16 / 100 + b - 8) / 16, N_GLOW));
    }
    free(cover);
}

static void palette(void) {
    theme_load_palette();
    for (int i = 0; i < N_CLOUD; i++) pal_set(C_CLOUD + i, pal_mix(0x0C0C12, 0x5C5658, i * 256 / (N_CLOUD - 1)));
    /* the towers: black, through a dull amber, to the windows' warm light */
    for (int i = 0; i < N_GLOW; i++) {
        const int k = i * 256 / (N_GLOW - 1);
        pal_set(C_GLOW + i, k < 128 ? pal_mix(0x0A0A0C, 0x5A4A24, k * 256 / 128)
                                    : pal_mix(0x5A4A24, 0xE8D088, (k - 128) * 256 / 128));
    }
}

/* the beacons at frame f */
static void lights_palette(int f) {
    const bool a = (f / 40) & 1;
    pal_set(C_BEACON, a ? 0xB01810 : 0x2A0604);
    pal_set(C_BEACON + 1, a ? 0x2A0604 : 0xB01810);
}

/* ---- the clouds ---- */

/* bare sky at p (not a tower, not the text) */
static bool sky_at(int p) {
    const int c = ui_bg[p] - C_CLOUD;
    return c >= 0 && c < N_CLOUD;
}

/* a quarter of the sky's rows (phase), drifted by `drift` pixels */
static void clouds_step(uint8_t *fb, int phase, int drift) {
    for (int y = phase; y < SKY_H; y += 4)
        for (int x = 0; x < GFX_W; x++) {
            const int p = y * GFX_W + x;
            if (sky_at(p)) fb[p] = sky_px(x, y, drift);
        }
}

/* ---- text over the city: outlined ---- */

static void outlined_center(const font_t *f, int y, const char *s, uint8_t ramp) {
    const int w = text_width(f, s, -1), x = GFX_W / 2 - w / 2;
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++)
            if (dx * dx + dy * dy <= 5 && (dx || dy)) text_draw(f, x + dx, y + dy, s, RAMP_SHADOW);
    text_draw(f, x, y, s, ramp);
}

void welcome_run(const char *board, const char *version, const char *clocks) {
    palette();
    city(ui_bg);
    gfx_target(ui_bg);
    const int lw = dukelogo_width("BUILD", &big);
    dukelogo_draw(GFX_W / 2 - lw / 2 + big.depth / 2, LOGO_Y, "BUILD", &big);
    static const uint8_t grey_rows[PIX_H] = {RAMP_CHROME + 15, RAMP_CHROME + 15, RAMP_CHROME + 14,
                                             RAMP_CHROME + 13, RAMP_CHROME + 12, RAMP_CHROME + 11,
                                             RAMP_CHROME + 10};
    pix_draw_center(GFX_W / 2, FRANK_Y, "FRANK", 4, 0, grey_rows, C_BLACK);
    if (ui_hal_text_crisp()) {   /* composite: two lines, inside what a TV shows */
        outlined_center(&font_bold, SUB_Y - 8, "DUKE NUKEM 3D  \xC2\xB7  SHADOW WARRIOR", RAMP_TEXT);
        outlined_center(&font_bold, SUB_Y + 14, "BLOOD  \xC2\xB7  REDNECK RAMPAGE", RAMP_TEXT);
    } else {
        outlined_center(&font_bold, SUB_Y, "DUKE NUKEM 3D  \xC2\xB7  SHADOW WARRIOR  \xC2\xB7  BLOOD  \xC2\xB7  REDNECK RAMPAGE",
                        RAMP_TEXT);
        outlined_center(&font_small, SUB_Y + 22, "The Build engine games for the RP2350 boards", RAMP_TEXT);
    }
    /* the version, the board and its clocks, and the author, at the foot (frank-nes's) */
    char foot[96];
    snprintf(foot, sizeof foot, "v%s  \xC2\xB7  %s  \xC2\xB7  %s", version, board, clocks);
    outlined_center(&font_small, FOOT1_Y, foot, RAMP_TEXT);
    outlined_center(&font_small, FOOT2_Y, "\xC2\xA9 2024-2026 Mikhail Matveev, https://rh1.tech", RAMP_TEXT);
    gfx_target(NULL);
    memcpy(ui_back, ui_bg, GFX_W * GFX_H);
    int drift = 0;
    lights_palette(0);
    ui_show(0);
    ui_present();
    ui_input_flush();
    uint8_t *fb = ui_hal_fb();
    bool done = false;
    for (int f = 0; f < FRAMES && !done; f++) {
        if (ui_input(NULL)) done = true;
        ui_show(f < 16 ? ui_ease_io(f + 1, 16) : 256);
        ui_hal_wait_vblank();
        lights_palette(f);
        if (!(f & 3)) drift++;
        clouds_step(fb, f & 3, drift);
    }
    ui_fade_out(16);
}
