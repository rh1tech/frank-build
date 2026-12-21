/*
 * frank-build — a word lettered as the Duke Nukem 3D logo is (see
 * dukelogo.h): tall condensed letters with slot counters, a gold face
 * scuffed with rust and scratches and lit along its top and left, the
 * letters extruded down and to the left (steel on their left sides, rust
 * under them), a black outline.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "dukelogo.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#include "gfx.h"
#include "palette.h"
#include "theme.h"

/* the colours: LOGO_BASE + */
enum { L_GOLD = 0, N_GOLD = 10, L_RUST = 10, L_STEEL = 14, L_HI = 18, L_SCRATCH = 19, L_SPECK = 20, L_DIRT = 21,
       L_OUTLINE = 22 };

static void ramp_n(int base, int n, const uint32_t *stops, int nstops) {
    for (int i = 0; i < n; i++) {
        const int pos = n > 1 ? i * (nstops - 1) * 256 / (n - 1) : 0, k = pos >> 8, f = pos & 255;
        pal_set(base + i, pal_mix(stops[k], stops[k + 1 < nstops ? k + 1 : k], f));
    }
}

void dukelogo_palette(void) {
    /* the face: pale yellow at the top to a deep orange gold */
    static const uint32_t gold[] = {0xFFF0A0, 0xF8D048, 0xE8A820, 0xC07A10, 0x8C5208};
    ramp_n(LOGO_BASE + L_GOLD, N_GOLD, gold, 5);
    static const uint32_t rust[] = {0x8A4418, 0x6A3010, 0x48200A, 0x2A1206};
    ramp_n(LOGO_BASE + L_RUST, 4, rust, 4);
    static const uint32_t steel[] = {0xA8B4C8, 0x7A8698, 0x525C6E, 0x323846};
    ramp_n(LOGO_BASE + L_STEEL, 4, steel, 4);
    pal_set(LOGO_BASE + L_HI, 0xFFFCE4);
    pal_set(LOGO_BASE + L_SCRATCH, 0x3C2E28);
    pal_set(LOGO_BASE + L_SPECK, 0x6E3E1A);
    pal_set(LOGO_BASE + L_DIRT, 0x9A6620);
    pal_set(LOGO_BASE + L_OUTLINE, 0x080604);
}

/* ---- the letters ---- */

/* Each glyph on a grid of cells, 10 rows: '#' full, '.' empty, and half
 * cells cut on a diagonal, named by the corner they keep: '1' bottom left,
 * '2' bottom right, '3' top left, '4' top right. Duke's: square, heavy, the
 * counters narrow slots. */
typedef struct {
    char ch;
    uint8_t w;
    const char *rows[10];
} dglyph_t;

static const dglyph_t dglyphs[] = {
    {'B', 5, {"####1", "##.##", "##.##", "##.##", "####3", "####1", "##.##", "##.##", "##.##", "####3"}},
    {'U', 5, {"##.##", "##.##", "##.##", "##.##", "##.##", "##.##", "##.##", "##.##", "##.##", "4###3"}},
    {'I', 2, {"##", "##", "##", "##", "##", "##", "##", "##", "##", "##"}},
    {'L', 4, {"##..", "##..", "##..", "##..", "##..", "##..", "##..", "##..", "####", "####"}},
    {'D', 5, {"####1", "##.##", "##.##", "##.##", "##.##", "##.##", "##.##", "##.##", "##.##", "####3"}},
    {'K', 5, {"##.##", "##.##", "##2#3", "####.", "###..", "###..", "####.", "##4#1", "##.##", "##.##"}},
    {'E', 4, {"####", "##..", "##..", "##..", "###.", "###.", "##..", "##..", "##..", "####"}},
    {'N', 5, {"##1##", "#####", "#####", "#####", "##4##", "##.##", "##.##", "##.##", "##.##", "##.##"}},
    {'M', 7, {"##1.2##", "###2###", "#######", "##4#3##", "##...##", "##...##", "##...##", "##...##", "##...##",
              "##...##"}},
    {'A', 5, {"2###1", "##.##", "##.##", "##.##", "#####", "#####", "##.##", "##.##", "##.##", "##.##"}},
    {'R', 5, {"####1", "##.##", "##.##", "##.##", "####3", "####.", "##4#1", "##.##", "##.##", "##.##"}},
    {'F', 4, {"####", "##..", "##..", "##..", "###.", "###.", "##..", "##..", "##..", "##.."}},
    {'3', 5, {"####1", "...##", "...##", "...##", ".###3", ".###1", "...##", "...##", "...##", "####3"}},
    {' ', 2, {"..", "..", "..", "..", "..", "..", "..", "..", "..", ".."}},
};

static const dglyph_t *dglyph(char ch) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    for (unsigned i = 0; i < sizeof dglyphs / sizeof dglyphs[0]; i++)
        if (dglyphs[i].ch == ch) return &dglyphs[i];
    return &dglyphs[sizeof dglyphs / sizeof dglyphs[0] - 1];
}

int dukelogo_width(const char *text, const dukelogo_size_t *sz) {
    int w = 0;
    for (const char *p = text; *p; p++) w += dglyph(*p)->w * sz->cw + (p[1] ? sz->gap : 0);
    return w;
}

/* the state of one drawing */
static const char *t_text;
static const dukelogo_size_t *t_sz;
static int t_w;

static bool in_glyph(int x, int y) {
    if (x < 0 || x >= t_w || y < 0 || y >= t_sz->h) return false;
    int lx = x;
    const dglyph_t *g = NULL;
    for (const char *p = t_text; *p; p++) {
        g = dglyph(*p);
        const int gw = g->w * t_sz->cw;
        if (lx < gw) break;
        lx -= gw + t_sz->gap;
        if (lx < 0) return false;   /* in a gap */
    }
    if (!g) return false;
    const int cw = t_sz->cw;
    const int col = lx / cw, u = (lx % cw) * 256 / cw + 128 / cw;
    const int pos = y * 10 * 256 / t_sz->h, row = pos >> 8, v = pos & 255;
    if (col >= g->w || row >= 10) return false;
    switch (g->rows[row][col]) {
    case '#': return true;
    case '1': return v >= u;
    case '2': return v >= 255 - u;
    case '3': return v <= 255 - u;
    case '4': return v <= u;
    default: return false;
    }
}

/* the letters rasterised once per drawing: in() reads them */
static uint8_t *mask;
static int mask_w;

static inline bool in(int x, int y) {
    if (x < 0 || x >= t_w || y < 0 || y >= t_sz->h) return false;
    return mask ? mask[y * mask_w + x] : in_glyph(x, y);
}

/* ---- the face ---- */

static uint32_t hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 0x8DA6B343u ^ (uint32_t)y * 0xD8163841u;
    h ^= h >> 13;
    h *= 0x85EBCA6Bu;
    return h ^ (h >> 16);
}

static int vnoise(int x, int y, int shift) {   /* 0..255, cells of 1 << shift px */
    const int cx = x >> shift, cy = y >> shift, m = (1 << shift) - 1;
    const int fx = (x & m) * 256 >> shift, fy = (y & m) * 256 >> shift;
    const int a = (int)(hash2(cx, cy) & 255), b = (int)(hash2(cx + 1, cy) & 255);
    const int c = (int)(hash2(cx, cy + 1) & 255), d = (int)(hash2(cx + 1, cy + 1) & 255);
    const int top = a + (b - a) * fx / 256, bot = c + (d - c) * fx / 256;
    return top + (bot - top) * fy / 256;
}

/* scratches: short strokes, each on its own cell of 12x12 pattern units */
static bool scratch(int px, int py) {
    const int cx = px / 12, cy = py / 12;
    const uint32_t h = hash2(cx * 7 + 3, cy * 13 + 1);
    if (h % 3) return false;
    const int ox = (int)(h >> 4 & 7), oy = (int)(h >> 8 & 7), len = 3 + (int)(h >> 12 & 7);
    const int dir = (int)(h >> 16 & 3);   /* the stroke's slope */
    const int lx = px - cx * 12 - ox, ly = py - cy * 12 - oy;
    if (lx < 0 || lx >= len) return false;
    const int want = dir == 0 ? lx : dir == 1 ? -lx / 2 : dir == 2 ? lx / 2 : 0;
    return ly == want || (dir == 3 && ly == 0);
}

static uint8_t face(int x, int y) {
    const int ps = t_sz->ps, px = x / ps, py = y / ps;
    /* bright at the top, deep gold below, the noise of a cast surface */
    int s = y * (N_GOLD - 2) / t_sz->h + (vnoise(px * 3, py * 3, 3) - 128) / 70;
    if (s < 0) s = 0;
    if (s > N_GOLD - 1) s = N_GOLD - 1;
    if (scratch(px, py)) return LOGO_BASE + L_SCRATCH;
    const int rust = vnoise(px * 2 + 500, py * 2, 2) + (int)(hash2(px, py) & 31);
    if (rust > 262) return LOGO_BASE + L_SPECK;
    if (rust > 248) return LOGO_BASE + L_DIRT;
    return (uint8_t)(LOGO_BASE + L_GOLD + s);
}

void dukelogo_draw(int x0, int y0, const char *text, const dukelogo_size_t *sz) {
    t_text = text;
    t_sz = sz;
    t_w = dukelogo_width(text, sz);
    mask = NULL;
    uint8_t *m = malloc((size_t)t_w * sz->h);
    if (m) {
        for (int y = 0; y < sz->h; y++)
            for (int x = 0; x < t_w; x++) m[y * t_w + x] = in_glyph(x, y);
        mask = m;
        mask_w = t_w;
    }
    uint8_t *fb = gfx_target_buf();
    const int r = sz->ps, dep = sz->depth;
    for (int y = -2 * r; y < sz->h + dep + 2 * r; y++) {
        const int fy = y0 + y;
        if ((unsigned)fy >= GFX_H) continue;
        for (int x = -dep - 2 * r; x < t_w + 2 * r; x++) {
            const int fx = x0 + x;
            if ((unsigned)fx >= GFX_W) continue;
            int col = -1;
            if (in(x, y)) {
                if (!in(x, y - r) || !in(x - r, y)) col = LOGO_BASE + L_HI;   /* the lit bevel */
                else if (!in(x, y - 2 * r) || !in(x - 2 * r, y)) col = LOGO_BASE + L_GOLD + 1;
                else if (!in(x + r, y) || !in(x, y + r)) col = LOGO_BASE + L_GOLD + N_GOLD - 1;
                else col = face(x, y);
            } else {
                /* the extrusion: the face pixel that projects here, down
                 * and to the left; steel off a left edge, rust off a bottom one */
                for (int k = 1; k <= dep && col < 0; k++) {
                    if (!in(x + k, y - k)) continue;
                    const int shade = (k - 1) * 4 / dep;
                    const bool bottom = !in(x + k, y - k + 1);
                    col = LOGO_BASE + (bottom ? L_RUST : L_STEEL) + shade;
                    /* the edge between the two sides, and the far rims, darker */
                    if (k == dep) col = LOGO_BASE + L_RUST + 3;
                }
                if (col < 0)
                    for (int dy = -r; dy <= r && col < 0; dy++)
                        for (int dx = -r; dx <= r && col < 0; dx++)
                            for (int k = 0; k <= dep && col < 0; k++)
                                if (in(x + dx + k, y + dy - k)) col = LOGO_BASE + L_OUTLINE;
            }
            if (col >= 0) fb[fy * GFX_W + fx] = (uint8_t)col;
        }
    }
    mask = NULL;
    free(m);
}
