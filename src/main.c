/*
 * frank-build — the Build engine games on one RP2350: Duke Nukem 3D (and
 * NAM), Shadow Warrior, Blood and Redneck Rampage, chosen on the card at
 * boot (src/bld_ui.c's menus).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Core 0 runs the menus, then the game; core 1 the scanout and the game's
 * sound mixer. The board is frank-sdk's (clocks, PSRAM, heap, console,
 * reboot and hang recovery, video, sound, the microSD, USB input). The
 * console (the UART, or the USB port in a -DFRANK_CONSOLE=usb build) takes
 * commands while the game runs: type `help`.
 *
 * The four games are four libraries (games/<id>/), each its own engine,
 * renamed apart (tools/ns_lib.sh), in overlays of the SRAM and the PSRAM
 * (ld/memmap_build.ld.in): one is loaded when its data is chosen
 * (src/game_mem.c), and runs until it quits back to the list (its memory
 * and its heap dropped where they are: nothing of it runs again).
 */
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <setjmp.h>
#include <string.h>

#include "pico/stdlib.h"
#include "pico/stdio/driver.h"
#include "hardware/sync.h"
#include "hardware/regs/sysinfo.h"
#include "hardware/regs/addressmap.h"

#include "frank/platform.h"
#include "frank/audio.h"
#include "frank/input.h"
#include "frank/storage.h"
#include "frank/video.h"

#include "bld_ui.h"
#include "clocks.h"
#include "console.h"
#include "display.h"
#include "ff.h"
#include "game_heap.h"
#include "game_mem.h"
#include "games.h"
#include "settings.h"
#include "shell.h"

/* the firmware's own data in PSRAM (frank-sdk's symbols) */
extern char __psram_bss_start__[], __psram_bss_end__[];

/* the game running (NULL in the menus before it) */
static const frank_game_api_t *G;
static const bld_title_t *title;

static bool sd_mounted;

/* frank-sdk mounts the card at "" (it retries a card caught mid-transfer by
 * a reset); again after a swap */
static bool sd_mount(void) {
    if (sd_mounted) f_unmount("");
    const FRESULT r = frank_sd_mount();
    sd_mounted = r == FR_OK;
    if (!sd_mounted) printf("sd: no microSD (%d)\n", r);
    return sd_mounted;
}

/* ---- Frame statistics and checks ---- */
static volatile uint32_t frames_shown;
static bool crc_on;

static uint32_t crc32_buf(const uint8_t *p, uint32_t n) {
    static uint32_t table[256] __attribute__((section(".psram_bss")));   /* frame CRCs (debug only): PSRAM */
    if (!table[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & -(c & 1u));
            table[i] = c;
        }
    uint32_t crc = 0xffffffffu;
    while (n--) crc = table[(crc ^ *p++) & 0xff] ^ (crc >> 8);
    return ~crc;
}

/* dumpframe=N in frank.cfg: frame N's pixels as hex, a row a line (to
 * compare with the host's FRANK_DUMP of the same frame) */
static int dump_frame = -1;

void frank_frame_shown(const uint8_t *frame) {
    if ((int)frames_shown == dump_frame) {
        static const char hx[] = "0123456789abcdef";
        char line[2 * DISPLAY_W + 8];
        for (int y = 0; y < DISPLAY_H; y++) {
            int n = snprintf(line, sizeof(line), "R%03d ", y);
            for (int x = 0; x < DISPLAY_W; x++) {
                const uint8_t v = frame[y * DISPLAY_W + x];
                line[n++] = hx[v >> 4]; line[n++] = hx[v & 15];
            }
            line[n++] = '\n'; line[n] = 0;
            fputs(line, stdout);
        }
    }
    if (crc_on)
        printf("frame %lu crc %08lx\n", (unsigned long)frames_shown,
               (unsigned long)crc32_buf(frame, DISPLAY_W * DISPLAY_H));
    if (!frames_shown) frank_boot_ok();   /* the game is up: this boot counts as good */
    frames_shown++;
    if (*G->fixed_ticks > 0) G->timer_advance(*G->fixed_ticks);
}

/* /<game>/frank.cfg: the bench's options, `key=value` lines (the board's
 * settings are /frank-build.ini's, settings.c).
 *   demomenu=0   attract-mode demos without the main menu over them (benchmarks)
 *   ticks=4      deterministic: the game clock advances 4/120 s per shown frame,
 *                so every run renders the same frames (benchmarks, CRC checks)
 *   mix=3        audio mixing: bit 0 effects, bit 1 music (benchmarks)
 *   crc=1        print every shown frame's CRC-32 from boot (compare with the host)
 *   vsync=0|1    a frame is shown from the start of the next HDMI frame (60 fps,
 *                no tearing); the default, but off with ticks= (benchmarks)
 *   args=...     more command-line words for the game, e.g. a benchmark demo:
 *                args=-dbench1.dmo */
int frank_demo_menu = 1;
int frank_vsync = 1;
static bool memlog_on;
static char cfg_args[96];

static const char *cfg_path(void) {
    static char p[48];
    snprintf(p, sizeof(p), "%s/frank.cfg", title ? bld_title_dir(title) : "");
    return p;
}

static void load_frank_cfg(void) {
    FIL f;
    char line[64];
    int vsync_cfg = -1;
    if (f_open(&f, cfg_path(), FA_READ) == FR_OK) {
        while (f_gets(line, sizeof(line), &f)) {
            int v;
            if (sscanf(line, "demomenu=%d", &v) == 1) frank_demo_menu = v;
            if (sscanf(line, "ticks=%d", &v) == 1) *G->fixed_ticks = v;
            if (sscanf(line, "crc=%d", &v) == 1) crc_on = v != 0;
            if (sscanf(line, "dumpframe=%d", &v) == 1) dump_frame = v;
            if (sscanf(line, "vsync=%d", &v) == 1) vsync_cfg = v;
            if (sscanf(line, "memlog=%d", &v) == 1) memlog_on = v != 0;
            if (!strncmp(line, "args=", 5)) {
                strncpy(cfg_args, line + 5, sizeof(cfg_args) - 1);
                cfg_args[strcspn(cfg_args, "\r\n")] = 0;
            }
            if (sscanf(line, "mix=%d", &v) == 1) *G->mix_mask = (uint32_t)v;
        }
        f_close(&f);
    }
    if (vsync_cfg >= 0) frank_vsync = vsync_cfg != 0;
    else if (*G->fixed_ticks > 0) frank_vsync = 0;   /* the benchmarks */
    printf("frank.cfg: demomenu=%d ticks=%d vsync=%d\n", frank_demo_menu, *G->fixed_ticks, frank_vsync);
}

/* Demo benchmark: average fps of each demo as it ends (the games mark them). */
static uint32_t demo_frames0, demo_io0;
static uint64_t demo_t0;
extern volatile uint32_t frank_io_us;

void frank_demo_mark(int start, const char *level) {
    const uint64_t now = time_us_64();
    if (start) {
        demo_frames0 = frames_shown;
        demo_t0 = now;
        demo_io0 = frank_io_us;
        printf("demo %s: start\n", level);
        return;
    }
    const uint32_t n = frames_shown - demo_frames0;
    const uint64_t us = now - demo_t0;
    printf("demo %s: %lu frames in %lu.%01lu s = %lu.%01lu fps (microSD %lu ms)\n", level, (unsigned long)n,
           (unsigned long)(us / 1000000u), (unsigned long)(us / 100000u % 10u),
           (unsigned long)(us ? (uint64_t)n * 1000000u / us : 0),
           (unsigned long)(us ? (uint64_t)n * 10000000u / us % 10u : 0),
           (unsigned long)((frank_io_us - demo_io0) / 1000u));
}

/* ---- Console ---- */
static struct { int code; uint64_t up_at; } tapped[8];

static bool no_game(const char *cmd) {
    if (G && !game_mem_is_out()) return false;
    printf("ERR %s: no game running\n", cmd);
    return true;
}

static void cmd_key(int argc, char **argv) {
    if (argc < 2) { printf("key <scancode hex> [down|up|tap]\n"); return; }
    if (no_game("key")) return;
    const int code = (int)strtol(argv[1], NULL, 16);
    const char *how = argc > 2 ? argv[2] : "tap";
    if (!strcmp(how, "down")) G->key_event(code, 1);
    else if (!strcmp(how, "up")) G->key_event(code, 0);
    else {
        G->key_event(code, 1);
        for (int i = 0; i < 8; i++)
            if (!tapped[i].code) { tapped[i].code = code; tapped[i].up_at = time_us_64() + 100000; break; }
    }
}

/* The largest block malloc can give now (binary search, 4 KB steps). */
static uint32_t heap_largest(void) {
    uint32_t lo = 0, hi = 8u << 20;
    while (hi - lo > 4096) {
        const uint32_t mid = (lo + hi) / 2;
        void *p = malloc(mid);
        if (p) { free(p); lo = mid; } else hi = mid;
    }
    return lo;
}

/* For the games (Blood's PreloadCache: it stops preloading sounds before
 * the heap runs low): what malloc can still give, in 64 KB steps. */
unsigned int frank_heap_free(void) {
    uint32_t lo = 0, hi = 8u << 20;
    while (hi - lo > 65536) {
        const uint32_t mid = (lo + hi) / 2;
        void *p = malloc(mid);
        if (p) { free(p); lo = mid; } else hi = mid;
    }
    return lo;
}

/* memlog: every 10 s, how the PSRAM heap and the game's resource cache
 * stand (hunting slow out-of-memory). */
static void memlog_report(void) {
    int locked = 0, purgeable = 0;
    if (G && !game_mem_is_out()) G->resource_totals(&locked, &purgeable);
    printf("memlog t=%lu s: largest free block %lu KB | res locked %d KB purgeable %d KB\n",
           (unsigned long)(time_us_64() / 1000000u), (unsigned long)(heap_largest() >> 10),
           locked >> 10, purgeable >> 10);
    frank_heap_report();
    game_heap_report();
}

static void cmd_memlog(int argc, char **argv) {
    memlog_on = !(argc > 1 && !strcmp(argv[1], "off"));
    memlog_report();
}

/* Rates over the last 2 s, updated by frank_service(). */
static uint32_t game_fps_x10, hdmi_fps;
static bool stat_on;

uint32_t frank_game_fps_x10(void) { return game_fps_x10; }

static void cmd_fps(int argc, char **argv) {
    printf("fps: game %lu.%lu, hdmi %lu\n", (unsigned long)(game_fps_x10 / 10),
           (unsigned long)(game_fps_x10 % 10), (unsigned long)hdmi_fps);
}

static void cmd_stat(int argc, char **argv) {
    stat_on = !(argc > 1 && !strcmp(argv[1], "off"));
}

static void cmd_crc(int argc, char **argv) {
    crc_on = !(argc > 1 && !strcmp(argv[1], "off"));
}

static void cmd_ticks(int argc, char **argv) {
    if (no_game("ticks")) return;
    *G->fixed_ticks = argc > 1 ? atoi(argv[1]) : 0;
    printf("timer: %s\n", *G->fixed_ticks ? "fixed ticks per frame" : "real time");
}

static void cmd_mem(int argc, char **argv) {
    printf("psram: the firmware's %lu KB; game block %u KB of SRAM\n",
           (unsigned long)((__psram_bss_end__ - __psram_bss_start__) >> 10), (unsigned)(game_mem_block_bytes() >> 10));
    for (int i = 0; i < game_engine_count(); i++) {
        const game_engine_t *e = game_engine(i);
        printf("  %-8s SRAM %u KB, PSRAM %u KB%s\n", e->id, e->sram_bytes >> 10, e->psram_bytes >> 10,
               e == game_mem_loaded() ? " (loaded)" : "");
    }
    frank_heap_report();
    game_heap_report();
}

static void cmd_ls(int argc, char **argv) {
    if (!sd_mounted && !sd_mount()) return;
    FFDIR dir;
    FILINFO fi;
    const char *path = argc > 1 ? argv[1] : ".";
    if (f_opendir(&dir, path) != FR_OK) { printf("ls: cannot open %s\n", path); return; }
    while (f_readdir(&dir, &fi) == FR_OK && fi.fname[0])
        printf("%10lu %s%s\n", (unsigned long)fi.fsize, fi.fname, (fi.fattrib & AM_DIR) ? "/" : "");
    f_closedir(&dir);
}

/* sdput <bytes> <path>: save what tools/sd_put.sh staged over SWD in
 * frank_sd_stage (its address from the ELF; read uncached: the debugger
 * wrote around the cache). */
#define SD_STAGE_MAX (64u * 1024u)
uint8_t frank_sd_stage[SD_STAGE_MAX] __attribute__((section(".psram_bss"), used));
#define SD_STAGE ((const uint8_t *)((uintptr_t)frank_sd_stage - FRANK_PSRAM_BASE + FRANK_PSRAM_NOCACHE))

static void cmd_sdput(int argc, char **argv) {
    if (argc < 3) { printf("sdput <bytes> <path>\n"); return; }
    const uint32_t n = (uint32_t)strtoul(argv[1], NULL, 0);
    if (n > SD_STAGE_MAX) { printf("ERR sdput: at most %u bytes\n", SD_STAGE_MAX); return; }
    FIL f;
    UINT put = 0;
    if (f_open(&f, argv[2], FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) { printf("ERR sdput: cannot create %s\n", argv[2]); return; }
    const FRESULT r = f_write(&f, SD_STAGE, n, &put);
    f_close(&f);
    printf("sdput: %s %lu bytes crc %08lx%s\n", argv[2], (unsigned long)put,
           (unsigned long)crc32_buf(SD_STAGE, n), (r == FR_OK && put == n) ? "" : " WRITE FAILED");
}

static void cmd_snd(int argc, char **argv) {
    if (G && !game_mem_is_out()) G->report_sound();
    printf("sound: %s, %lu frames played, %u free in the ring\n", frank_audio_name(),
           (unsigned long)frank_audio_consumed(), frank_audio_free());
    printf("scanout: %s, %lu frames\n", frank_video_backend(), (unsigned long)display_frames());
}

static void cmd_mix(int argc, char **argv) {
    if (no_game("mix")) return;
    if (argc > 1) *G->mix_mask = (uint32_t)atoi(argv[1]);
    printf("mix: effects %s, music %s\n", (*G->mix_mask & 1) ? "on" : "off", (*G->mix_mask & 2) ? "on" : "off");
}

/* sdcrc <path>: read a whole file, print its CRC-32 and the speed. */
static void cmd_sdcrc(int argc, char **argv) {
    if (argc < 2) { printf("sdcrc <path>\n"); return; }
    FIL f;
    if (f_open(&f, argv[1], FA_READ) != FR_OK) { printf("ERR sdcrc: cannot open %s\n", argv[1]); return; }
    static uint32_t table[256] __attribute__((section(".psram_bss")));   /* console only: PSRAM */
    if (!table[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & -(c & 1u));
            table[i] = c;
        }
    static uint8_t buf[8192] __attribute__((section(".psram_bss")));
    uint32_t crc = 0xffffffffu, total = 0;
    UINT got;
    const uint64_t t0 = time_us_64();
    while (f_read(&f, buf, sizeof(buf), &got) == FR_OK && got) {
        for (UINT i = 0; i < got; i++) crc = table[(crc ^ buf[i]) & 0xff] ^ (crc >> 8);
        total += got;
    }
    const uint64_t us = time_us_64() - t0;
    f_close(&f);
    printf("sdcrc: %s %lu bytes crc %08lx, %lu KB/s\n", argv[1], (unsigned long)total,
           (unsigned long)~crc, (unsigned long)(us ? (uint64_t)total * 1000u / us : 0));
}

/* flashcrc <bytes>: CRC-32 of the firmware as read through XIP (checks the
 * flash clock: compare with the .bin's CRC). */
static void cmd_flashcrc(int argc, char **argv) {
    const uint32_t n = argc > 1 ? (uint32_t)strtoul(argv[1], NULL, 0) : 0;
    const uint8_t *p = (const uint8_t *)0x10000000u;
    const uint32_t t0 = time_us_32();
    printf("flashcrc: %lu bytes crc %08lx (%lu us)\n", (unsigned long)n,
           (unsigned long)crc32_buf(p, n), (unsigned long)(time_us_32() - t0));
}

static void cmd_io(int argc, char **argv) {
    extern void frank_io_report(void);
    frank_io_report();
}

static void cmd_tone(int argc, char **argv) {
    if (no_game("tone")) return;
    const uint32_t hz = argc > 1 ? (uint32_t)atoi(argv[1]) : 1000u;
    const uint32_t ms = argc > 2 ? (uint32_t)atoi(argv[2]) * 1000u : 3000u;
    G->audio_tone(hz, ms);
    printf("tone %lu Hz for %lu ms (replaces the game's sound)\n", (unsigned long)hz, (unsigned long)ms);
}

static void cmd_usb(int argc, char **argv) {
    frank_input_report();
}

/* Every software restart goes through frank-sdk's: core 1 stopped, the
 * PSRAM out of QPI mode and the clocks back first, or the boot ROM cannot
 * read the flash after the warm reset */
static void __attribute__((noreturn)) frank_reboot_board(void) {
    printf("rebooting\n");
    busy_wait_ms(50);   /* not sleep_ms: no timer interrupt needed (as frank-carmageddon) */
    frank_reboot_clean(false);
}

static void cmd_reboot(int argc, char **argv) {
    frank_reboot_board();
}

/* puthex <bytes> <path>: the file's bytes follow as hex on the console (the
 * development build's CDC console: tools/sd_upload.py), written to the
 * microSD; its CRC-32 printed to check */
static void cmd_puthex(int argc, char **argv) {
#if FRANK_CONSOLE_USB
    if (argc < 3) { printf("puthex <bytes> <path>\n"); return; }
    const uint32_t n = (uint32_t)strtoul(argv[1], NULL, 10);
    FIL f;
    if (f_open(&f, argv[2], FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) { printf("ERR puthex: cannot write %s\n", argv[2]); return; }
    printf("READY\n");
    static uint8_t buf[4096] __attribute__((section(".psram_bss")));   /* 4 KB writes (a 141 MB GRP), in PSRAM */
    uint32_t got = 0, crc = 0xffffffffu, fill = 0;
    int hi = -1;
    uint64_t idle = time_us_64() + 5000000;
    while (got < n && time_us_64() < idle) {
        const int c = getchar_timeout_us(1000);
        if (c == PICO_ERROR_TIMEOUT) continue;
        idle = time_us_64() + 5000000;
        const int v = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
        if (v < 0) continue;
        if (hi < 0) { hi = v; continue; }
        buf[fill++] = (uint8_t)(hi << 4 | v);
        hi = -1;
        got++;
        if (fill == sizeof(buf) || got == n) {
            UINT put;
            f_write(&f, buf, fill, &put);
            for (uint32_t i = 0; i < fill; i++) {
                crc ^= buf[i];
                for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
            }
            fill = 0;
        }
    }
    f_close(&f);
    printf("puthex: %s %lu of %lu bytes, crc %08lx\n", argv[2], (unsigned long)got, (unsigned long)n, (unsigned long)~crc);
#else
    (void)argc; (void)argv;
    printf("ERR puthex: the development build only\n");
#endif
}

/* cat <path>: a text file on the microSD (duke3d.cfg, frank.cfg) */
static void cmd_cat(int argc, char **argv) {
    if (argc < 2) { printf("cat <path>\n"); return; }
    FIL f;
    if (f_open(&f, argv[1], FA_READ) != FR_OK) { printf("ERR cat: cannot open %s\n", argv[1]); return; }
    char line[128];
    while (f_gets(line, sizeof(line), &f)) fputs(line, stdout);
    f_close(&f);
}

/* mkdir <path>: a directory on the microSD (/duke3d for an upload) */
static void cmd_mkdir(int argc, char **argv) {
    if (argc < 2) { printf("mkdir <path>\n"); return; }
    const FRESULT r = f_mkdir(argv[1]);
    if (r != FR_OK && r != FR_EXIST) printf("ERR mkdir: %s (%d)\n", argv[1], (int)r);
}

static void cmd_audio(int argc, char **argv) {
    if (argc > 1) {
        static const struct { const char *name; int out; } outs[] = {
            { "hdmi", FRANK_AUDIO_HDMI }, { "i2s", FRANK_AUDIO_I2S }, { "pwm", FRANK_AUDIO_PWM },
            { "hp", FRANK_AUDIO_HEADPHONES }, { "spk", FRANK_AUDIO_SPEAKER }, { "auto", FRANK_AUDIO_AUTO },
        };
        int out = -2;
        for (unsigned i = 0; i < sizeof(outs) / sizeof(outs[0]); i++)
            if (!strcmp(argv[1], outs[i].name)) out = outs[i].out;
        if (out == -2) { printf("ERR audio: hdmi, i2s, pwm, hp, spk or auto\n"); return; }
        if (no_game("audio")) return;
        if (G->audio_open(out, -1) < 0) printf("ERR audio: %s is not on this board\n", argv[1]);
    }
    printf("audio: %s\n", frank_audio_name());
}

static void cmd_menu(int argc, char **argv) {
    (void)argc; (void)argv;
    settings_request();
}

static void cmd_clk(int argc, char **argv) {
    (void)argc; (void)argv;
    frank_clocks_report();
    printf("psram: %u KB at most %u MHz\n", (unsigned)(frank_psram_size() >> 10), frank_psram_mhz_cap());
}

/* `path` with the lines starting with one of `keys` replaced by `lines`
 * (the settings saving), everything else kept */
void frank_cfg_update(const char *path, const char *const *keys, int nkeys, const char *lines) {
    static char keep[1024] __attribute__((section(".psram_bss")));
    FIL f;
    size_t n = 0;
    keep[0] = 0;
    if (f_open(&f, path, FA_READ) == FR_OK) {
        char line[100];
        while (f_gets(line, sizeof(line), &f)) {
            bool ours = false;
            for (int i = 0; i < nkeys; i++)
                if (!strncmp(line, keys[i], strlen(keys[i]))) ours = true;
            const size_t l = strlen(line);
            if (!ours && n + l + 1 < sizeof(keep)) { memcpy(keep + n, line, l + 1); n += l; }
        }
        f_close(&f);
    }
    if (n && keep[n - 1] != '\n' && n + 1 < sizeof(keep)) { keep[n++] = '\n'; keep[n] = 0; }
    if (f_open(&f, path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) { printf("settings: cannot write %s\n", path); return; }
    UINT put;
    f_write(&f, keep, (UINT)n, &put);
    f_write(&f, lines, (UINT)strlen(lines), &put);
    f_close(&f);
    printf("settings: saved to %s\n", path);
}

void frank_restart(void) { frank_reboot_board(); }

/* cfg [show] | cfg set <line>|<line>... | cfg rm [ini]: the game's frank.cfg
 * (the bench's options) or /frank-build.ini (the board's settings) */
static void cmd_cfg(int argc, char **argv) {
    FIL f;
    const bool ini = argc > 1 && !strcmp(argv[argc - 1], "ini");
    if (ini) argc--;
    const char *path = ini ? SETTINGS_INI : cfg_path();
    if (argc >= 3 && !strcmp(argv[1], "set")) {
        if (f_open(&f, path, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) { printf("ERR cfg: cannot write %s\n", path); return; }
        for (int i = 2; i < argc; i++) {
            for (const char *c = argv[i]; *c; c++) f_putc(*c == '|' ? '\n' : *c, &f);
            f_putc(i + 1 < argc ? ' ' : '\n', &f);
        }
        f_close(&f);
    } else if (argc >= 2 && !strcmp(argv[1], "rm")) {
        f_unlink(path);
        return;
    }
    if (f_open(&f, path, FA_READ) != FR_OK) { printf("(no %s)\n", path); return; }
    char line[96];
    while (f_gets(line, sizeof(line), &f)) printf("  %s", line);
    f_close(&f);
}

static const console_cmd_t cmds[] = {
    { "key",    cmd_key,    "key <scancode hex> [down|up|tap]: Build scancode (c8 up, 1d ctrl, 39 space, 1c enter, 01 esc)" },
    { "fps",    cmd_fps,    "game and HDMI frames per second (last 2 s)" },
    { "stat",   cmd_stat,   "stat [off]: print fps and memory every 2 s" },
    { "crc",    cmd_crc,    "crc [off]: print each shown frame's CRC-32" },
    { "ticks",  cmd_ticks,  "ticks <n>: timer advances n/120 s per frame (0 = real time)" },
    { "memlog", cmd_memlog, "memlog [off]: heap and resource cache every 10 s" },
    { "mem",    cmd_mem,    "memory use: the firmware's, every game's" },
    { "ls",     cmd_ls,     "ls [path]: list a directory on the microSD" },
    { "usb",    cmd_usb,    "what the input sees: keyboards, mice, pads" },
    { "snd",    cmd_snd,    "music and audio counters" },
    { "audio",  cmd_audio,  "audio [hdmi|i2s|hp|spk|auto]: the sound output now (frank-sdk's switch)" },
    { "mix",    cmd_mix,    "mix <0-3>: bench, bit 0 effects, bit 1 music" },
    { "sdcrc",  cmd_sdcrc,  "sdcrc <path>: CRC-32 and read speed of a file on the microSD" },
    { "flashcrc", cmd_flashcrc, "flashcrc <bytes>: CRC-32 of the firmware read back from flash" },
    { "io",     cmd_io,     "microSD reads by file since boot" },
    { "tone",   cmd_tone,   "tone [Hz] [s]: a test sine on the sound output (default 1000 Hz, 3 s)" },
    { "sdput",  cmd_sdput,  "sdput <bytes> <path>: save the file tools/sd_put.sh staged (64 KB max)" },
    { "cfg",    cmd_cfg,    "cfg [show] | cfg set <line>|<line>... | cfg rm [ini]: the game's frank.cfg, or /frank-build.ini" },
    { "puthex", cmd_puthex, "puthex <bytes> <path>: receive a file as hex on the USB console (tools/sd_upload.py)" },
    { "mkdir",  cmd_mkdir,  "mkdir <path>: make a directory on the microSD" },
    { "cat",    cmd_cat,    "cat <path>: print a text file from the microSD" },
    { "menu",   cmd_menu,   "open the menu over the game (F12)" },
    { "clk",    cmd_clk,    "clocks, the flash and PSRAM timing (and the flash timing found at boot)" },
    { "reboot", cmd_reboot, "restart the board" },
    { NULL, NULL, NULL },
};

/* the console's commands: the firmware's, then the game's own */
static void console_run(void) {
    console_set_commands(cmds);
    console_service();
}

/* A game's spin locks (0 its mixer, 1 its MIDI, 2 Redneck's span queue):
 * claimed once and kept here. A game's own pointer to one is in its data,
 * NULL again at each start: each start claimed new ones, never given back,
 * and the fourth or fifth game panicked ("No spinlocks are available"). */
spin_lock_t *frank_game_spin_lock(int id) {
    static spin_lock_t *locks[3];
    if (id < 0 || id >= (int)(sizeof locks / sizeof locks[0])) panic("frank_game_spin_lock(%d)", id);
    if (!locks[id]) locks[id] = spin_lock_init(spin_lock_claim_unused(true));
    return locks[id];
}

/* Called by the game from handleevents(): console commands and key taps. */
void frank_service(void) {
    frank_watchdog_feed();
    frank_crumb_tick();
    console_run();
    bld_inject_service();
    if (G->service) G->service();
    const uint64_t now = time_us_64();
    static uint64_t last;
    static uint32_t last_frames, last_hdmi;
    if (now - last >= 2000000) {
        const uint32_t f = frames_shown, h = display_frames();
        game_fps_x10 = (uint32_t)((uint64_t)(f - last_frames) * 10000000u / (now - last));
        hdmi_fps = (uint32_t)((uint64_t)(h - last_hdmi) * 1000000u / (now - last));
        last = now;
        last_frames = f;
        last_hdmi = h;
        if (stat_on) {
            printf("stat: ");
            cmd_fps(0, NULL);
        }
    }
    static uint64_t memlog_last;
    if (memlog_on && now - memlog_last >= 10000000) {
        memlog_last = now;
        memlog_report();
    }
    for (int i = 0; i < 8; i++)
        if (tapped[i].code && now >= tapped[i].up_at) {
            G->key_event(tapped[i].code, 0);
            tapped[i].code = 0;
        }
}

/* the menus' loops: the console too (bld_ui.c) */
void frank_menu_service(void) {
    console_run();
}

/* ---- Errors ---- */

/* frank-sw: the console's last output, kept for the stop screen: the
 * release has no USB console and its UART is not always read, so the reason
 * for an exit (the SDK's panic(), the game's message boxes and errors) is
 * shown with it. In PSRAM: SRAM is short. */
#define TAIL_BYTES 1024u
static char tail_buf[TAIL_BYTES] __attribute__((section(".psram_bss")));
static uint32_t tail_pos;   /* bytes written, ever */

static void tail_out_chars(const char *buf, int len) {
    for (int i = 0; i < len; i++) tail_buf[tail_pos++ & (TAIL_BYTES - 1u)] = buf[i];
}
static stdio_driver_t tail_driver = { .out_chars = tail_out_chars };

/* The last `lines` lines of it */
static const char *tail_lines(int lines) {
    const uint32_t end = tail_pos, avail = end < TAIL_BYTES ? end : TAIL_BYTES;
    uint32_t start = end;
    int seen = 0;
    while (start > end - avail) {
        const char c = tail_buf[(start - 1u) & (TAIL_BYTES - 1u)];
        if (c == '\n' && start != end && ++seen > lines) break;
        start--;
    }
    static char out[TAIL_BYTES + 1] __attribute__((section(".psram_bss")));   /* the stop screen only: PSRAM */
    uint32_t n = 0;
    for (uint32_t i = start; i < end && n < TAIL_BYTES; i++) {
        const char c = tail_buf[i & (TAIL_BYTES - 1u)];
        if (c != '\r') out[n++] = c;
    }
    out[n] = 0;
    return out;
}

/* A fatal game error (ThrowError): its message on the error screen until a
 * key, then a restart. The game is over: the menus take its memory. */
void frank_fatal(const char *msg) {
    printf("game error: %s\n", msg);
    display_set_idle(NULL);
    bld_ui_stop("GAME ERROR", msg, NULL);
}

/* The game's way back to the list: from its own Quit (exit), from the
 * menus over it (bld_ui.c), from its main returning */
static jmp_buf to_list;
static volatile bool playing;

void frank_game_quit(void) {
    if (playing) longjmp(to_list, 1);
    frank_reboot_board();
}

/* exit(): the game's Quit (to the list), or a panic (a screen, a restart).
 * The handlers atexit() took are not run: they may be another game's,
 * whose memory is gone (and C++ destructors are not registered at all) */
void __attribute__((noreturn)) _exit(int status) {
    if (status != 0) {
        display_set_idle(NULL);
        bld_ui_stop("SYSTEM ERROR", "The firmware stopped. The console's last lines:", tail_lines(6));
    }
    frank_game_quit();
}

void __attribute__((noreturn)) __wrap_exit(int status) { _exit(status); }
int __wrap___cxa_atexit(void (*fn)(void *), void *arg, void *dso) {
    (void)fn, (void)arg, (void)dso;
    return 0;
}

/* frank-duke: the game reads some memory it allocated before writing it,
 * so a cold start (PSRAM random) played a demo differently from a restart
 * (PSRAM as the last run left it) and from the host (fresh pages are zero):
 * the free heap is cleared once, before the game allocates */
static void heap_clear(void) {
    const uint32_t n = heap_largest();
    void *p = n ? malloc(n) : NULL;
    if (!p) return;
    memset(p, 0, n);
    free(p);
}

/* ---- The game ---- */

extern void (*frank_io_service)(void);   /* sys_fatfs.c: while it reads */
void frank_files_close_all(void);

/* the game gone, back to the list: what it had of the board given back */
static void after_game(void) {
    playing = false;
    display_set_idle(NULL);   /* its mixer */
    display_ui(false);        /* the menus come up from scratch, as at boot */
    frank_io_service = NULL;
    frank_files_close_all();
    game_mem_unload();
    game_heap_reset();        /* its allocations: the menus' heap now */
    settings_audio_closed();  /* the next game's driver opens the sound */
    settings_menu_reset();    /* it may have left from the menu over it */
    shell_active = false;
    G = NULL;
    title = NULL;
    cfg_args[0] = 0;
    f_chdir("/");
}

static void play(const bld_title_t *t) {
    const game_engine_t *e = game_engine_find(t->engine);
    char missing[200];
    if (!e) bld_ui_stop("NO SUCH GAME", t->label, "This firmware has no engine for it.");
    if (bld_title_missing(t, missing, sizeof missing))
        bld_ui_stop("GAME DATA MISSING", t->label, missing);
    title = t;
    G = e->api;
    /* the menus go: the game's memory, its loading screen, its sound */
    display_ui(false);
    if (!game_mem_load(e)) bld_ui_stop("GAME ERROR", t->label, "It could not be loaded.");
    heap_clear();
    shell_loading(t->label);
    shell_printf("%s: %s\n", t->label, bld_title_dir(t));
    display_set_idle(G->core1_idle);
    frank_io_service = G->service;
    f_chdir(bld_title_dir(t));
    load_frank_cfg();
    settings_apply();   /* the sound output opens here, on core 0 */

    /* the game's command line: the title's, then frank.cfg's args= words */
    static const char *argv[16];
    int argc = 0;
    argv[argc++] = t->argv0;
    for (const char *const *a = t->args; a && *a && argc < 8; a++) argv[argc++] = *a;
    for (char *w = strtok(cfg_args, " \t"); w && argc < 15; w = strtok(NULL, " \t")) argv[argc++] = w;
    argv[argc] = NULL;
    if (cfg_args[0]) printf("game arguments from frank.cfg: %s\n", cfg_args);
    if (setjmp(to_list)) {
        printf("%s: back to the list\n", t->label);
        after_game();
        return;
    }
    playing = true;
    const int r = G->main(argc, argv);
    printf("game exited (%d)\n", r);
    after_game();
}

int main(void) {
    frank_init("frank-build", FRANK_BUILD_VERSION);
    stdio_set_driver_enabled(&tail_driver, true);   /* for the stop screen */
    console_init();
    frank_watchdog_start(16000);   /* fed by the menus, the game's event loop and its file reads */
    printf("\n\nfrank-build " FRANK_BUILD_VERSION " on " FRANK_BOARD_NAME " (%s %s), RP2350%s\n", __DATE__, __TIME__,
           (*(io_ro_32 *)(SYSINFO_BASE + SYSINFO_PACKAGE_SEL_OFFSET) & 1) ? "A" : "B");

    /* the board's settings, and the clocks they choose, before the picture
     * and the sound start (composite: PAL or NTSC too) */
    if (sd_mount()) settings_load();   /* else the defaults: 504 / 126 / 126 */
    if (clocks_boot() && sd_mounted) sd_mount();   /* the card's clock moved */
#if FRANK_VIDEO_OUT_COMPOSITE
    frank_video_set_composite_pal(settings_board()->tvpal != 0);
#endif
    display_init();
    /* HDMI from the start when the sound goes there (DEL at power-on keeps
     * DVI): the games open it later without the picture switching from
     * plain DVI to HDMI, which made the monitor find its signal again */
    extern void frank_video_set_dvi(bool dvi);
    if (settings_sound_on_hdmi()) frank_video_set_dvi(false);
    frank_input_init();
    bld_ui_init();
    if (!frank_psram_size()) bld_ui_stop("NO PSRAM", "The games need 8 MB of PSRAM.", "No PSRAM answered on this board.");
    while (!sd_mounted && !sd_mount()) bld_ui_wait("NO SD CARD", "Insert a FAT32 or exFAT microSD card with the games' data.");
    settings_load();
    for (bool first = true;; first = false) play(bld_ui_launcher(first));
}
