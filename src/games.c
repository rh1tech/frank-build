/*
 * frank-build — the games the firmware knows (see games.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "games.h"

#include <stdio.h>
#include <string.h>

#include "ff.h"
#include "game_mem.h"

/* NAM: its GRP has the scripts it includes, the main one (GAME.CON) is a
 * file of its own (frank-duke3d) */
static const char *const nam_need[] = {"GAME.CON", NULL};
static const char *const nosetup[] = {"-nosetup", NULL};
static const char *const nam_args[] = {"-nosetup", "-nam", "-xGAME.CON", NULL};
/* Blood 1.21 / One Unit Whole Blood (NBlood's list, frank-blood) */
static const char *const blood_need[] = {
    "BLOOD.INI", "GUI.RFF", "SOUNDS.RFF", "SURFACE.DAT", "VOXEL.DAT", "TILES000.ART", "TILES001.ART",
    "TILES002.ART", "TILES003.ART", "TILES004.ART", "TILES005.ART", "TILES006.ART", "TILES007.ART",
    "TILES008.ART", "TILES009.ART", "TILES010.ART", "TILES011.ART", "TILES012.ART", "TILES013.ART",
    "TILES014.ART", "TILES015.ART", "TILES016.ART", "TILES017.ART", NULL};

static const bld_title_t titles[] = {
    {"duke3d", "duke3d", "Duke Nukem 3D", "/duke3d", "DUKE3D.GRP", NULL, "duke3d", nosetup, "1996", "3D Realms",
     "Alien invaders have taken over Los Angeles, and Duke is the one to send them packing: city streets, "
     "strip clubs, a moon base, with pipe bombs, shrinkers and one-liners. The Atomic Edition, the "
     "registered 1.3D or the shareware episode."},
    {"nam", "duke3d", "NAM", "/nam", "NAM.GRP", nam_need, "duke3d", nam_args, "1998", "TNT Team",
     "Vietnam, 1968: a squad of marines in the jungle, the rice paddies and the villages, on the Duke "
     "Nukem 3D engine. A total conversion by the TNT Team, published by GT Interactive."},
    {"sw", "sw", "Shadow Warrior", "/sw", "SW.GRP", NULL, "sw", nosetup, "1997", "3D Realms",
     "Lo Wang, the ninja for hire, against his old boss Zilla and his monsters: Japanese temples, "
     "gardens and towers, with katana, shuriken and the heart of a dead enemy. The registered 1.2 or "
     "the shareware episode."},
    {"blood", "blood", "Blood", "/blood", "BLOOD.RFF", blood_need, "blood", NULL, "1997", "Monolith",
     "Caleb, gunslinger and undead, comes back for revenge on Tchernobog and his Cabal: a gothic horror "
     "of zombies, gargoyles and cultists, with pitchfork, flare gun, tommy gun and voodoo doll. "
     "Blood 1.21 or One Unit Whole Blood."},
    {"redneck", "redneck", "Redneck Rampage", "/redneck", "REDNECK.GRP", NULL, "rednukem", nosetup, "1997", "Xatrix",
     "Leonard and Bubba against the aliens who took their prize pig Bessie: Hickston, Arkansas, its "
     "trailer parks, chicken plant and brothel, with a crowbar, a shotgun, moonshine and pork rinds. "
     "The CD music from /redneck/MUSIC."},
};
#define N_TITLES ((int)(sizeof titles / sizeof titles[0]))

static uint32_t sizes[N_TITLES];
/* where each one's data is: its folder at the card's root, or the same
 * folder under /build (all the games under one folder) */
static char dirs[N_TITLES][24];
#define BUILD_DIR "/build"

static bool file_ok(const char *dir, const char *name, uint32_t *size) {
    char path[64];
    FILINFO fi;
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (f_stat(path, &fi) != FR_OK || !fi.fsize) return false;
    if (size) *size = (uint32_t)fi.fsize;
    return true;
}

int bld_titles_scan(const bld_title_t **out, int max) {
    int n = 0;
    for (int i = 0; i < N_TITLES && n < max; i++) {
        if (!game_engine_find(titles[i].engine)) continue;   /* not in this firmware */
        snprintf(dirs[i], sizeof dirs[i], "%s", titles[i].dir);
        if (!file_ok(dirs[i], titles[i].file, &sizes[i])) {
            snprintf(dirs[i], sizeof dirs[i], BUILD_DIR "%s", titles[i].dir);
            if (!file_ok(dirs[i], titles[i].file, &sizes[i])) {
                snprintf(dirs[i], sizeof dirs[i], "%s", titles[i].dir);
                continue;
            }
        }
        out[n++] = &titles[i];
    }
    return n;
}

const char *bld_title_dir(const bld_title_t *t) {
    const char *d = dirs[t - titles];
    return d[0] ? d : t->dir;
}

const bld_title_t *bld_title_find(const char *id) {
    for (int i = 0; i < N_TITLES; i++)
        if (!strcmp(titles[i].id, id)) return &titles[i];
    return NULL;
}

int bld_title_missing(const bld_title_t *t, char *out, int n) {
    int missing = 0, len = 0;
    if (out && n) out[0] = 0;
    const char *dir = bld_title_dir(t);
    if (!file_ok(dir, t->file, NULL)) {
        missing++;
        if (out) len += snprintf(out + len, (size_t)(n - len), "%s ", t->file);
    }
    for (const char *const *f = t->need; f && *f; f++) {
        if (file_ok(dir, *f, NULL)) continue;
        missing++;
        if (out && len < n - 16) len += snprintf(out + len, (size_t)(n - len), "%s ", *f);
    }
    return missing;
}

uint32_t bld_title_size(const bld_title_t *t) { return sizes[t - titles]; }
