/*
 * frank-build — a game's picture for the launcher, its box cover (src/covers.h,
 * made at build time), and the colour reduction the paused game's picture
 * goes through (frank-idtech1's idt_reduce).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "titles.h"

#include <stdio.h>
#include <string.h>

#include "covers.h"
#include "ui/ui_hal.h"

/* ---- the colours (frank-idtech1's median cut) ---- */

void bld_reduce(const uint8_t *px, int npx, const uint8_t (*pal)[3], int maxc, uint8_t map[256], uint32_t *out,
                int *n) {
    static uint32_t count[256] UI_PSRAM_BSS;
    static uint8_t idx[256] UI_PSRAM_BSS;
    memset(count, 0, sizeof count);
    for (int i = 0; i < npx; i++) count[px[i]]++;
    int used = 0;
    for (int i = 0; i < 256; i++)
        if (count[i]) idx[used++] = (uint8_t)i;
    /* boxes are runs of idx[]: split the one with the widest channel at its
     * weighted median until there are maxc */
    typedef struct { int start, end; } box_t;
    static box_t box[256] UI_PSRAM_BSS;
    int nb = used ? 1 : 0;
    box[0] = (box_t){0, used};
    while (nb < maxc) {
        int best = -1, best_range = 0, best_ch = 0;
        for (int b = 0; b < nb; b++) {
            if (box[b].end - box[b].start < 2) continue;
            for (int ch = 0; ch < 3; ch++) {
                int lo = 255, hi = 0;
                for (int k = box[b].start; k < box[b].end; k++) {
                    const int v = pal[idx[k]][ch];
                    if (v < lo) lo = v;
                    if (v > hi) hi = v;
                }
                const int r = (hi - lo) * (ch == 1 ? 3 : 2);   /* green counts most to the eye */
                if (r > best_range) best_range = r, best = b, best_ch = ch;
            }
        }
        if (best < 0) break;
        box_t *bx = &box[best];
        /* by the channel (insertion sort: a box has at most 256 entries) */
        for (int k = bx->start + 1; k < bx->end; k++) {
            const uint8_t e = idx[k];
            int j = k - 1;
            while (j >= bx->start && pal[idx[j]][best_ch] > pal[e][best_ch]) idx[j + 1] = idx[j], j--;
            idx[j + 1] = e;
        }
        uint64_t total = 0, acc = 0;
        for (int k = bx->start; k < bx->end; k++) total += count[idx[k]];
        int cut = bx->start + 1;
        for (int k = bx->start; k < bx->end - 1; k++) {
            acc += count[idx[k]];
            cut = k + 1;
            if (acc * 2 >= total) break;
        }
        box[nb++] = (box_t){cut, bx->end};
        bx->end = cut;
    }
    memset(map, 0, 256);
    for (int b = 0; b < nb; b++) {
        uint64_t s[3] = {0, 0, 0}, w = 0;
        for (int k = box[b].start; k < box[b].end; k++) {
            const uint32_t c = count[idx[k]];
            for (int ch = 0; ch < 3; ch++) s[ch] += (uint64_t)pal[idx[k]][ch] * c;
            w += c;
            map[idx[k]] = (uint8_t)b;
        }
        if (!w) w = 1;
        out[b] = (uint32_t)(s[0] / w) << 16 | (uint32_t)(s[1] / w) << 8 | (uint32_t)(s[2] / w);
    }
    *n = nb;
}

/* ---- the box covers ---- */

bool bld_title_art(const bld_title_t *t, art_t *art, int maxc) {
    for (const cover_t *c = covers; c->id; c++) {
        if (strcmp(c->id, t->id) || c->w > ART_MAX_W || c->h > ART_MAX_H || c->ncolors > maxc) continue;
        art->w = c->w;
        art->h = c->h;
        art->ncolors = c->ncolors;
        memcpy(art->pal, c->pal, sizeof(uint32_t) * (size_t)c->ncolors);
        memcpy(art->px, c->px, (size_t)c->w * c->h);
        return true;
    }
    return false;
}
