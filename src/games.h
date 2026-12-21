/*
 * frank-build — the games the firmware knows: the data each needs on the
 * card (the single-game ports' folders: /duke3d, /nam, /sw, /blood,
 * /redneck, at the root or all under /build), the game library that runs
 * it, and what the launcher says of it.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef FRANK_GAMES_H
#define FRANK_GAMES_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const char *id;          /* "duke3d", "nam": the setting's name */
    const char *engine;      /* the game library (src/game_mem.h) */
    const char *label;       /* "Duke Nukem 3D" */
    const char *dir;         /* "/duke3d": its data, and its frank.cfg (or /build/duke3d) */
    const char *file;        /* "DUKE3D.GRP": what is looked for there */
    const char *const *need; /* the other files it cannot run without (NULL-ended), or NULL */
    const char *argv0;       /* its command line: the name, */
    const char *const *args; /* then these (NULL-ended), or NULL */
    const char *year, *studio, *desc;
} bld_title_t;

/* The titles whose data is on the card, in the table's order; their count */
int bld_titles_scan(const bld_title_t **out, int max);
/* Its folder on the card, as the last scan found it: "/duke3d", or
 * "/build/duke3d" when it is only there */
const char *bld_title_dir(const bld_title_t *t);
/* The table's entry by id, NULL: none */
const bld_title_t *bld_title_find(const char *id);
/* The files of it missing on the card, listed into out (space-separated) */
int bld_title_missing(const bld_title_t *t, char *out, int n);
/* Its main file's size, as the last scan found it */
uint32_t bld_title_size(const bld_title_t *t);

#endif
