/*
 * frank-build — the game's loading screen: from the launcher's choice to the
 * game's first frame, its name and its own boot messages (the shell of the
 * single-game ports, without their welcome: the menus have it now).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "shell.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "display.h"
#include "font6x8.h"

bool shell_active;
bool shell_art;   /* frank-blood's welcome in the game's art: not here */

#define W DISPLAY_W
#define H DISPLAY_H
#define LOG_Y 40
#define LOG_ROWS 18
#define C_BG 0
#define C_TITLE 1
#define C_TEXT 2
#define C_DIM 3

static char log_lines[LOG_ROWS][W / 6 + 1];
static int log_n;
static const char *title_text;

static void text(uint8_t *fb, int x, int y, const char *s, uint8_t c) {
    for (; *s && *s != '\n'; s++, x += 6) {
        const unsigned u = (unsigned char)*s;
        const uint8_t *g = font6x8[(u >= 32 && u < 127) ? u - 32 : '?' - 32];
        for (int r = 0; r < 8; r++)
            for (int k = 0; k < 6; k++)
                if ((g[r] & (0x80 >> k)) && (unsigned)(x + k) < W && (unsigned)(y + r) < H) fb[(y + r) * W + x + k] = c;
    }
}

static void redraw(void) {
    uint8_t *fb = display_front();
    memset(fb, C_BG, W * H);
    if (title_text) {
        char t[64];
        snprintf(t, sizeof t, "Starting %s...", title_text);
        text(fb, (W - (int)strlen(t) * 6) / 2, 16, t, C_TITLE);
    }
    for (int i = 0; i < log_n; i++) text(fb, 8, LOG_Y + i * 9, log_lines[i], C_DIM);
}

void shell_loading(const char *title) {
    static const uint8_t pal[4 * 3] = {0, 0, 0, 0xFF, 0xB0, 0x40, 0xE0, 0xE0, 0xE0, 0x80, 0x80, 0x88};
    title_text = title;
    log_n = 0;
    display_set_palette(pal, 0, 4);
    display_palette_sync();
    shell_active = true;
    redraw();
}

static void log_add(const char *s) {
    while (*s) {
        const char *e = strchr(s, '\n');
        const size_t n = e ? (size_t)(e - s) : strlen(s);
        if (n) {
            if (log_n == LOG_ROWS) {
                memmove(log_lines[0], log_lines[1], sizeof log_lines[0] * (LOG_ROWS - 1));
                log_n--;
            }
            const size_t k = n < sizeof log_lines[0] - 1 ? n : sizeof log_lines[0] - 1;
            memcpy(log_lines[log_n], s, k);
            log_lines[log_n][k] = 0;
            log_n++;
        }
        s += n + (e ? 1 : 0);
    }
}

void shell_puts_quiet(const char *s) {
    if (!shell_active) return;
    log_add(s);
    redraw();
}

void shell_printf(const char *fmt, ...) {
    char buf[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    fputs(buf, stdout);
    shell_puts_quiet(buf);
}

void shell_release(const uint8_t *game_rgb) {
    shell_active = false;
    if (game_rgb) display_set_palette(game_rgb, 0, 256);
}

/* frank-blood's welcome in the game's art: none here */
int shell_art_lines(const char **lines, int max) {
    (void)lines, (void)max;
    return 0;
}
void shell_game_art(void (*redraw_fn)(void)) { (void)redraw_fn; }
void shell_game_art_end(void) {}
