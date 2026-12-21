/*
 * frank-build — the menus in the firmware's flow (see bld_ui.h), and the
 * settings they show: the board's (settings.c) and, over a game, the game's
 * own (its frank_game_setting_t list, src/game_api.h). frank-idtech1's
 * idt_ui.c.
 *
 * Over a game the menus' screen is the game's memory (src/game_mem.h): it is
 * put aside first, and nothing of the game may run until it is back. So the
 * game's settings are copied out before, changed as copies, and written back
 * (and put to work) after; the board's change at once, the sound's put to
 * work after (its driver is the game's).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "bld_ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "display.h"
#include "frank/audio.h"
#include "frank/input.h"
#include "frank/platform.h"
#include "frank/video.h"
#include "clocks.h"
#include "game_mem.h"
#include "hardware/clocks.h"
#include "hardware/structs/qmi.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "ui/browser.h"
#include "ui/browser_view.h"
#include "ui/ingame.h"
#include "ui/settings_ui.h"
#include "ui/ui_core.h"
#include "ui/welcome.h"

#ifndef FRANK_BUILD_VERSION
#define FRANK_BUILD_VERSION "?"
#endif
#define BOARD FRANK_BOARD_ID
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

extern int frank_vsync;   /* main.c */

static bool in_game;        /* the settings over a game, not the launcher's */
static bool changed;        /* the board's settings to save on the way out */
static bool restart_asked;  /* new clocks: from a fresh start */
static const bld_title_t *playing;

/* ---- the game's settings, as copies while the menus are shown ---- */

#define GS_MAX 48
static const frank_game_api_t *gapi;
static int gs_n;
static int gs_val[GS_MAX], gs_was[GS_MAX];

/* before the game's memory goes */
static void gs_snapshot(void) {
    const game_engine_t *e = game_mem_loaded();
    gapi = e ? e->api : NULL;
    gs_n = 0;
    if (!gapi || !gapi->settings) return;
    for (const frank_game_setting_t *s = gapi->settings; s->label && gs_n < GS_MAX; s++, gs_n++)
        gs_val[gs_n] = gs_was[gs_n] = s->get();
}

/* after it is back: the changed ones set (and put to work), the game's
 * config file written */
static void gs_apply(void) {
    bool any = false;
    for (int i = 0; i < gs_n; i++)
        if (gs_val[i] != gs_was[i]) {
            gapi->settings[i].set(gs_val[i]);
            any = true;
        }
    if (any && gapi->settings_save) gapi->settings_save();
}

/* ---- the board's settings ---- */

static settings_t *B;

static bool g_game(void) { return in_game; }
static bool launcher_only(void) { return !in_game; }

static int get_out(void) { return B->audio; }
static void set_out(int v) { B->audio = v, changed = true; }
static bool out_ok(int v) { return settings_out_ok(v); }
static const char *out_names[8];
static int get_volume(void) { return B->volume; }
static void set_volume(int v) { B->volume = v, changed = true; }
static int get_stereo(void) { return B->stereo; }
static void set_stereo(int v) { B->stereo = v, changed = true; }
static int get_scale(void) { return B->mouse; }
static void set_scale(int v) { B->mouse = v, changed = true; }
static int get_invert(void) { return B->invert; }
static void set_invert(int v) { B->invert = v, changed = true; }
static int get_fps(void) { return B->showfps; }
static void set_fps(int v) { B->showfps = v, changed = true; }
static int get_vsync(void) { return frank_vsync; }
static void set_vsync(int v) { frank_vsync = v, changed = true; }
static bool is_composite(void) { return !strcmp(frank_video_backend(), "composite"); }
static int get_tv(void) { return B->tvpal; }
static void set_tv(int v) { B->tvpal = v, changed = true; }
static int get_welcome(void) { return B->welcome; }
static void set_welcome(int v) { B->welcome = v, changed = true; }

/* start at boot: over a game, this one or not; in the launcher, any found */
static const bld_title_t *found[16];
static int nfound;
static const char *boot_names[17];
static int get_autostart(void) {
    if (in_game) return playing && !strcmp(B->autostart, playing->id);
    for (int i = 0; i < nfound; i++)
        if (!strcmp(B->autostart, found[i]->id)) return i + 1;
    return 0;
}
static void set_autostart(int v) {
    const char *id = in_game ? (v && playing ? playing->id : "") : v ? found[v - 1]->id : "";
    snprintf(B->autostart, sizeof B->autostart, "%s", id);
    changed = true;
}

static const char *version_text(void) {
    static char buf[48];
    snprintf(buf, sizeof buf, "v%s  \xC2\xB7  %s", FRANK_BUILD_VERSION, BOARD);
    return buf;
}
static const char *clocks_text(void) {
    static char buf[48];
    const unsigned sys = (unsigned)(clock_get_hz(clk_sys) / 1000000);
    const unsigned m1 = (qmi_hw->m[1].timing & QMI_M1_TIMING_CLKDIV_BITS) >> QMI_M1_TIMING_CLKDIV_LSB;
    const unsigned m0 = (qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB;
    snprintf(buf, sizeof buf, "%u / %u / %u MHz", sys, m1 ? sys / m1 : 0, m0 ? sys / m0 : 0);
    return buf;
}

/* the clocks: the safe ones first (the image's, 66, 66); the PSRAM's and
 * flash's tops the board's; a CPU clock its picture cannot take is not
 * offered (frank-idtech1's) */
static const int cpu_mhz[] = {252, 378, 504};
static const int mem_mhz[] = {66, 84, 100, 126, 168};
static int index_of(const int *a, int n, int v) {
    for (int i = 0; i < n; i++)
        if (a[i] == v) return i;
    return n - 1;
}
static int get_cpu(void) { return index_of(cpu_mhz, 3, B->cpu_mhz); }
static void set_cpu(int v) { B->cpu_mhz = cpu_mhz[v], changed = true; }
static bool cpu_ok(int v) { return clocks_fit_cpu(cpu_mhz[v]) == cpu_mhz[v]; }
static int get_psram(void) { return index_of(mem_mhz, 5, B->psram_mhz); }
static void set_psram(int v) { B->psram_mhz = mem_mhz[v], changed = true; }
static bool psram_ok(int v) { return mem_mhz[v] <= clocks_psram_top(); }
static int get_flash(void) { return index_of(mem_mhz, 5, B->flash_mhz); }
static void set_flash(int v) { B->flash_mhz = mem_mhz[v], changed = true; }
static bool flash_ok(int v) { return mem_mhz[v] <= clocks_flash_top(); }
static bool cpu_changeable(void) { return clocks_fit_cpu(252) == 252; }
static void reset_clocks(void) { clocks_defaults(B), changed = true; }

static const char *const stereo_opts[] = {"Stereo", "Swapped", "Mono"};
static const char *const cpu_opts[] = {"252 MHz", "378 MHz", "504 MHz"};
static const char *const mem_opts[] = {"66 MHz", "84 MHz", "100 MHz", "126 MHz", "168 MHz"};
#define CLOCK_HELP " From the next start (the board restarts on leaving Settings). A start that hangs comes back at 252 / 66 / 66."
static const char *const tv_opts[] = {"NTSC", "PAL"};

static const si_item_t board_picture[] = {
    {"FPS counter", SI_BOOL, .get = get_fps, .set = set_fps, .help = "Frames a second, top right."},
    {"VSync", SI_BOOL, .get = get_vsync, .set = set_vsync,
     .help = "On: each frame waits for the TV's next one (60 fps, no tearing). Off: as fast as the game draws."},
    {"TV system", SI_RADIO, 0, 1, tv_opts, is_composite, .get = get_tv, .set = set_tv,
     .help = "Composite: the TV's colour system. From the next start."},
};
static const si_item_t board_sound[] = {
    {"Output", SI_RADIO, 0, 5, out_names, NULL, out_ok, .get = get_out, .set = set_out,
     .help = "Where the sound goes: the TV (HDMI; the picture then HDMI, not plain DVI), the board's DAC or "
             "codec, PWM, a DAC HAT; what this board has. DEL held at power-on: back to the board's."},
    {"Volume", SI_INT, 0, 10, .get = get_volume, .set = set_volume, .help = "Everything the board plays, 10 is full."},
    {"Stereo", SI_RADIO, 0, 2, stereo_opts, .get = get_stereo, .set = set_stereo,
     .help = "Swapped: left and right change places. Mono: both the same."},
};
static const si_item_t board_controls[] = {
    {"Mouse scale", SI_INT, 1, 30, .get = get_scale, .set = set_scale,
     .help = "The mouse's counts times this, in tenths: for a mouse too fast or too slow at any speed."},
    {"Invert mouse Y", SI_BOOL, .get = get_invert, .set = set_invert,
     .help = "The mouse's forward and back reversed, for moving and for looking."},
};
static si_item_t board_system[] = {
    {"CPU clock", SI_RADIO, 0, 2, cpu_opts, cpu_changeable, cpu_ok, .get = get_cpu, .set = set_cpu,
     .help = "The processor's speed (504 by default)." CLOCK_HELP},
    {"PSRAM clock", SI_RADIO, 0, 4, mem_opts, NULL, psram_ok, .get = get_psram, .set = set_psram,
     .help = "At most: the games' memory (126 by default)." CLOCK_HELP},
    {"Flash clock", SI_RADIO, 0, 4, mem_opts, NULL, flash_ok, .get = get_flash, .set = set_flash,
     .help = "At most: the firmware's memory (126 by default)." CLOCK_HELP},
    {"Default clocks", SI_ACTION, .run = reset_clocks, .help = "504 / 126 / 126 MHz from the next start."},
    {"Welcome screen", SI_BOOL, .get = get_welcome, .set = set_welcome, .help = "The title screen when the board starts."},
    {"Start at boot", SI_BOOL, .visible = g_game, .get = get_autostart, .set = set_autostart,
     .help = "This game starts by itself at boot; a button in its first 3 seconds shows the list."},
    {"Start at boot", SI_RADIO, 0, 0, boot_names, launcher_only, .get = get_autostart, .set = set_autostart,
     .help = "A game that starts by itself at boot; a button in its first 3 seconds shows the list."},
    {"Clocks now", SI_INFO, .text = clocks_text, .help = "CPU, PSRAM and flash, as they run."},
    {"Version", SI_INFO, .text = version_text,
     .help = "frank-build: Duke Nukem 3D, Shadow Warrior, Blood and Redneck Rampage for the FRANK boards. rh1.tech"},
};

/* the pages: the board's items, then the game's of that page */
#define PAGE_MAX 32
static si_item_t page[GS_PAGE_COUNT][PAGE_MAX] UI_PSRAM_BSS;
static int page_n[GS_PAGE_COUNT];

static void page_add(int p, const si_item_t *items, int n) {
    for (int i = 0; i < n && page_n[p] < PAGE_MAX; i++) page[p][page_n[p]++] = items[i];
}

static void pages_build(void) {
    memset(page_n, 0, sizeof page_n);
    page_add(GS_PAGE_PICTURE, board_picture, COUNT(board_picture));
    page_add(GS_PAGE_SOUND, board_sound, COUNT(board_sound));
    page_add(GS_PAGE_CONTROLS, board_controls, COUNT(board_controls));
    for (int i = 0; in_game && i < gs_n; i++) {
        const frank_game_setting_t *s = &gapi->settings[i];
        const si_item_t it = {
            .label = s->label,
            .kind = s->kind == GS_BOOL ? SI_BOOL : s->kind == GS_RADIO ? SI_RADIO : SI_INT,
            .lo = s->lo, .hi = s->hi, .opts = s->opts,
            .var = &gs_val[i],
            .help = s->help,
        };
        if (s->page < GS_PAGE_COUNT) page_add(s->page, &it, 1);
    }
}

static bool has_pad(void) { return page_n[GS_PAGE_PAD] > 0; }
static bool has_game(void) { return page_n[GS_PAGE_GAME] > 0; }

static si_cat_t cats[] = {
    {"Picture", NULL, 0, NULL},
    {"Sound", NULL, 0, NULL},
    {"Controls", NULL, 0, NULL},
    {"Gamepad", NULL, 0, has_pad},
    {"Game", NULL, 0, has_game},
    {"System", board_system, COUNT(board_system), NULL},
};

static const char *key_name(int key) {
    static char buf[8];
    snprintf(buf, sizeof buf, "#%d", key);
    return buf;
}
static int key_from_hid(int hid) { return hid; }
static void bind(const si_item_t *it, int key) { (void)it, (void)key; }

static void run_settings(void) {
    B = settings_board();
    for (int i = 0; i < settings_out_count() && i < COUNT(out_names); i++) out_names[i] = settings_out_name(i);
    for (int i = 0; i < COUNT(board_system); i++)   /* the launcher's choice of games */
        if (board_system[i].opts == boot_names) board_system[i].hi = nfound;
    boot_names[0] = "Off";
    for (int i = 0; i < nfound; i++) boot_names[i + 1] = found[i]->label;
    pages_build();
    for (int p = 0; p < GS_PAGE_COUNT; p++) cats[p].items = page[p], cats[p].n = page_n[p];
    static const settings_ui_ctx_t ctx = {
        .board = BOARD, .version = FRANK_BUILD_VERSION, .cats = cats, .ncats = COUNT(cats),
        .key_name = key_name, .key_from_hid = key_from_hid, .bind = bind,
    };
    const int cpu = B->cpu_mhz, psram = B->psram_mhz, flash = B->flash_mhz, tv = B->tvpal;
    settings_ui_run(&ctx);
    if (B->cpu_mhz != cpu || B->psram_mhz != psram || B->flash_mhz != flash || B->tvpal != tv) restart_asked = true;
    if (changed && !in_game) {   /* over a game: once its memory is back */
        settings_save();
        changed = false;
    }
    if (restart_asked && !in_game) {
        printf("settings: new clocks, restarting\n");
        frank_reboot_clean(false);
    }
}

/* ---- the launcher ---- */

/* what the menus took of the heap before a game: given back to it */
static void *taken[16];
static int ntaken;

void *bld_ui_take(size_t n) {
    if (ntaken == COUNT(taken)) return NULL;
    void *p = malloc(n);
    if (p) taken[ntaken++] = p;
    return p;
}

void bld_ui_init(void) {
    B = settings_board();
    bld_inject_init();
}

/* the launcher's layers, from the heap while it is up */
static void layers_take(void) {
    if (!ui_bg) ui_set_buffers(bld_ui_take(GFX_W * GFX_H), bld_ui_take(GFX_W * GFX_H));
    ui_init();
}

static bool screen_on(void) {
    if (display_ui(true)) return true;
    printf("menus: no 640x480 on this output\n");
    return false;
}

static void error_page(const char *title, const char *line1, const char *line2, const char *hint) {
    printf("%s: %s %s\n", title, line1 ? line1 : "", line2 ? line2 : "");
    if (!game_mem_loaded()) layers_take();
    if (!ui_bg || !screen_on()) return;
    theme_load_palette();
    gfx_target(ui_back);
    bv_draw_page(BOARD, FRANK_BUILD_VERSION);
    static const uint8_t accent_rows[PIX_H] = {RAMP_ACCENT + 15, RAMP_ACCENT + 15, RAMP_ACCENT + 15,
                                               RAMP_ACCENT + 14, RAMP_ACCENT + 13, RAMP_ACCENT + 12,
                                               RAMP_ACCENT + 11};
    pix_draw_center(GFX_W / 2, 150, title, 4, 0, accent_rows, C_BLACK);
    if (line1) text_draw_center(&font_body, GFX_W / 2, 230, line1, RAMP_TEXT);
    /* the second line may be several (the console's last lines) */
    int y = 256;
    for (const char *s = line2; s && *s && y < UI_FOOTER_Y - 10; y += 22) {
        const char *e = strchr(s, '\n');
        char buf[100];
        const size_t n = e ? (size_t)(e - s) : strlen(s);
        snprintf(buf, sizeof buf, "%.*s", (int)(n < sizeof buf - 1 ? n : sizeof buf - 1), s);
        if (n) text_draw_center(&font_small, GFX_W / 2, y, buf, RAMP_TEXT);
        s += n + (e ? 1 : 0);
    }
    if (hint) text_draw_center(&font_small, GFX_W / 2, UI_FOOTER_Y + 30, hint, RAMP_CHROME);
    gfx_target(NULL);
    ui_show(0);
    ui_present();
    ui_fade_in(12);
}

void bld_ui_wait(const char *title, const char *line) {
    static bool shown;
    if (!shown) error_page(title, line, NULL, "Waiting...");
    shown = true;
    const uint64_t until = time_us_64() + 1000000;
    while (time_us_64() < until) ui_hal_wait_vblank();
}

void bld_ui_stop(const char *title, const char *line1, const char *line2) {
    /* over a game, its memory is the menus' now: it does not go on. The
     * page is drawn on the screen itself (no memory to ask for) */
    if (game_mem_loaded() && !game_mem_is_out()) {
        display_set_idle(NULL);
        ui_set_buffers(display_ui_screen(), display_ui_screen());
    }
    error_page(title, line1, line2, "Press a button to restart");
    ui_input_flush();
    for (;;) {
        if (ui_input(NULL)) break;
        ui_hal_wait_vblank();
    }
    frank_reboot_clean(false);
}

const bld_title_t *bld_ui_launcher(bool welcome) {
    in_game = false;
    B = settings_board();
    layers_take();
    nfound = bld_titles_scan(found, COUNT(found));
    if (!screen_on()) {   /* no menus on this output: the first game, or the one set */
        if (!nfound) bld_ui_stop("NO GAME FOUND", "", NULL);
        for (int i = 0; i < nfound; i++)
            if (!strcmp(B->autostart, found[i]->id)) return found[i];
        return found[0];
    }
    while (!nfound) {
        bld_ui_wait("NO GAME FOUND", "Put a game's data in its folder on the card: /duke3d, /nam, /sw, /blood, /redneck (or under /build).");
        nfound = bld_titles_scan(found, COUNT(found));
    }
    clocks_boot_ok();   /* the menus are up: the clocks work */
    if (welcome && B->welcome) welcome_run(BOARD, FRANK_BUILD_VERSION, clocks_text());
    static int last = -1;   /* back from a game: it is the one chosen */
    int sel = last >= 0 && last < nfound ? last : get_autostart() - 1;
    bool autostart = welcome && sel >= 0;
    if (sel < 0) sel = 0;
    for (;;) {
        const browser_result_t r = browser_run(found, nfound, &sel, autostart, NULL, BOARD, FRANK_BUILD_VERSION);
        autostart = false;
        if (r == BROWSER_PLAY) break;
        run_settings();
    }
    /* the menus' memory back to the heap: the game's from here */
    ui_set_buffers(NULL, NULL);
    browser_release();
    for (int i = 0; i < ntaken; i++) free(taken[i]);
    ntaken = 0;
    last = sel;
    playing = found[sel];
    return found[sel];
}

/* ---- over a game ---- */

void bld_ui_ingame(void (*poll)(void)) {
    (void)poll;   /* the game's: nothing of it runs while the menus are up */
    const game_engine_t *e = game_mem_loaded();
    if (!e) return;
    in_game = true;
    nfound = 0;
    gs_snapshot();
    B = settings_board();
    /* the paused picture (letterboxed in 320x240) and its colours, before the
     * menus take the screen */
    static uint8_t shot[SHOT_W * SHOT_H] UI_PSRAM_BSS;
    static uint8_t rgb[256][3] UI_PSRAM_BSS;
    memset(shot, 0, sizeof shot);
    memcpy(shot + (SHOT_H - DISPLAY_H) / 2 * SHOT_W, display_front(), DISPLAY_W * DISPLAY_H);
    memcpy(rgb, display_palette(), sizeof rgb);
    const settings_t was = *B;
    const int vsync_was = frank_vsync;
    /* the menus' memory: their screen's part of the block put aside, and
     * their two layers; from the heap, or borrowed from the game's cache
     * (what is unlocked there is dropped, the game loads it again) */
    const size_t layer = GFX_W * GFX_H, need = 2 * layer + game_mem_out_bytes();
    bool borrowed = false;
    uint8_t *mem = malloc(need);
    if (!mem && e->api->cache_borrow) {
        mem = e->api->cache_borrow(need);
        borrowed = mem != NULL;
    }
    if (!mem) {
        printf("menus: no PSRAM for them (%u KB)\n", (unsigned)(need >> 10));
        return;
    }
    printf("menus: %u KB %s\n", (unsigned)(need >> 10), borrowed ? "of the game's cache" : "of the heap");
    uint8_t *bg = mem, *back = mem + layer;
    display_set_idle(NULL);   /* the mixer stops: its code is in the block */
    game_mem_out(mem + 2 * layer);
    ui_set_buffers(bg, back);
    bool quit = false;
    if (screen_on()) {
        const ingame_ctx_t ic = {.shot = shot, .rgb = (const uint8_t (*)[3])rgb,
                                 .title = playing ? playing->label : e->id};
        for (;;) {
            const ig_result_t r = ingame_menu(&ic);
            if (r != IG_SETTINGS) {
                quit = r == IG_QUIT;
                break;
            }
            run_settings();
        }
    }
    if (quit) {   /* to the list: the game is dropped where it is */
        if (changed || restart_asked) settings_save();
        changed = false;
        in_game = false;
        ui_set_buffers(NULL, NULL);
        if (restart_asked) frank_reboot_clean(false);
        frank_game_quit();
    }
    /* the game's picture mode first, the screen black (PIO HDMI's 640x480
     * tables are in the block, read while that mode is on), then the
     * game's memory back over them, then its colours */
    display_ui(false);
    game_mem_in();
    display_game_palette();
    ui_set_buffers(NULL, NULL);
    if (borrowed) e->api->cache_return();
    else free(mem);
    display_set_idle(e->api->core1_idle);
    in_game = false;
    /* its settings, and the board's sound, put to work */
    gs_apply();
    if (changed || memcmp(&was, B, sizeof was) || frank_vsync != vsync_was) settings_save();
    changed = false;
    settings_apply();
    if (restart_asked) {
        printf("settings: new clocks, restarting\n");
        frank_reboot_clean(false);
    }
}
