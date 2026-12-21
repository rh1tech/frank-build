/*
 * frank-build — Shadow Warrior's own settings for the menus' Settings
 * (src/game_api.h): frank-shadowwarrior's F12 window's (frmenu.c), item for
 * item, the board's left to the firmware. Saved to sw.cfg (CONFIG_WriteSetup).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "build.h"
#include "names2.h"
#include "panel.h"
#include "game.h"
#include "control.h"
#include "menus.h"
#include "pal.h"
#include "function.h"
#include "gamedefs.h"
#include "config.h"
#include "demo.h"
#include "fx_man.h"

#include "game_api.h"

/* the game's (frank-shadowwarrior's frmenu.c) */
extern BOOL MenuButtonAutoRun, MenuButtonAutoAim;
extern BOOL InMenuLevel;
extern char LevelSong[];
extern BYTE RedBookSong[];
extern int PanelScale;
BOOL PlaySong(char *song_file_name, int cdaudio_track, BOOL loop, BOOL restart);

/* ---- the settings themselves (as menus.c sets them) ---- */

static PLAYERp me(void) { return &Player[myconnectindex]; }

/* sound */
static int get_sound(void) { return gs.FxOn; }
static void set_sound(int v) {
    gs.FxOn = v;
    if (!v) StopFX();
}
static int get_fxvol(void) { return gs.SoundVolume / 16; }   /* the menu's 16 steps */
static void set_fxvol(int v) {
    gs.SoundVolume = v * 16;
    FX_SetVolume(gs.SoundVolume);
}
static int get_music(void) { return gs.MusicOn; }
static void set_music(int v) {
    gs.MusicOn = v;
    const BOOL bak = DemoMode;
    if (v) PlaySong(LevelSong, RedBookSong[Level], TRUE, TRUE);
    else StopSong();
    DemoMode = bak;
}
static int get_musvol(void) { return gs.MusicVolume / 16; }
static void set_musvol(int v) {
    gs.MusicVolume = v * 16;
    SetSongVolume(gs.MusicVolume);
}
static int get_talk(void) { return gs.Talking; }
static void set_talk(int v) { gs.Talking = v; }
static int get_ambience(void) { return gs.Ambient; }
static void set_ambience(int v) {
    gs.Ambient = v;
    if (!InMenuLevel) {
        if (v) StartAmbientSound();
        else StopAmbientSound();
    }
}
static int get_flip(void) { return gs.FlipStereo; }
static void set_flip(int v) {
    if (gs.FlipStereo != v) FlipStereo();
    gs.FlipStereo = v;
}

/* mouse: the look as the game's "Mouse Aiming", toggled on, all the time */
static int get_look(void) { return gs.MouseAimingType == 0 && TEST(me()->Flags, PF_MOUSE_AIMING_ON); }
static void set_look(int v) {
    gs.MouseAimingType = 0;
    gs.MouseAimingOn = v;
    if (v) SET(me()->Flags, PF_MOUSE_AIMING_ON);
    else RESET(me()->Flags, PF_MOUSE_AIMING_ON);
}
static int get_minvert(void) { return gs.MouseInvert; }
static void set_minvert(int v) { gs.MouseInvert = v; }
static int get_sens(void) { return gs.MouseSpeed / (MOUSE_SENS_MAX_VALUE / SLDR_MOUSESENSEMAX); }
static void set_sens(int v) {
    gs.MouseSpeed = v * (MOUSE_SENS_MAX_VALUE / SLDR_MOUSESENSEMAX);
    CONTROL_SetMouseSensitivity(gs.MouseSpeed);
}

/* the gamepad (frlayer.c gives it to jfmact as SDL's game controller) */
static int get_pad(void) { return UseJoystick; }
static void set_pad(int v) {
    UseJoystick = v;
    CONTROL_JoystickEnabled = v && CONTROL_JoyPresent;
}
/* the game's two layouts (its Input menu's "Apply ... Defaults"): told
 * apart by what A does */
static int get_layout(void) { return JoystickButtons[0] == gamefunc_Jump; }
static void set_layout(int v) { CONFIG_SetJoystickDefaults(v ? CONFIG_DEFAULTS_MODERN : CONFIG_DEFAULTS_CLASSIC); }
static int get_dead(void) { return (JoystickAnalogDead[0] * 20 + 16383) / 32767; }
static void set_dead(int v) {
    for (int i = 0; i < 4; i++) {   /* the sticks */
        JoystickAnalogDead[i] = v * 32767 / 20;
        CONTROL_SetJoyAxisDead(i, JoystickAnalogDead[i]);
    }
}

/* the game: auto run and auto aim as its menu does them, through the next
 * input (game.c getinput) */
static int get_autoaim(void) { return gs.AutoAim; }
static void set_autoaim(int v) { if (gs.AutoAim != v) MenuButtonAutoAim = TRUE; gs.AutoAim = v; }
static int get_run(void) { return gs.AutoRun; }
static void set_run(int v) { if (gs.AutoRun != v) MenuButtonAutoRun = TRUE; gs.AutoRun = v; }
static int get_crosshair(void) { return gs.Crosshair; }
static void set_crosshair(int v) { gs.Crosshair = v; }
static int get_messages(void) { return gs.Messages; }
static void set_messages(int v) { gs.Messages = v; }
static int get_stats(void) { return gs.Stats; }
static void set_stats(int v) { gs.Stats = v; }
static int get_shadows(void) { return gs.Shadows; }
static void set_shadows(int v) { gs.Shadows = v; }

/* the display */
static int get_bright(void) { return gs.Brightness; }
static void set_bright(int v) {   /* the picture around the window shows it */
    gs.Brightness = v;
    COVERsetbrightness(gs.Brightness, &palette_data[0][0]);
}
/* the game's Screen Size: 13 is the whole screen, 0 the smallest view */
static int get_size(void) { return (SLDR_SCRSIZEMAX - 1) - gs.BorderNum; }
static void set_size(int v) {
    gs.BorderNum = (SLDR_SCRSIZEMAX - 1) - v;
    SetBorder(me(), gs.BorderNum);
}
static int get_panel(void) { return gs.PanelScale; }
static void set_panel(int v) {
    gs.PanelScale = v;
    PanelScale = gs.PanelScale << 13;
}

static const char *const layout_opts[] = { "Classic", "Modern" };

const frank_game_setting_t frank_game_settings[] = {
    { "Brightness", GS_INT, GS_PAGE_PICTURE, 0, SLDR_BRIGHTNESSMAX - 1, .get = get_bright, .set = set_bright,
      .help = "The game's brightness, as its Screen menu." },
    { "Screen size", GS_INT, GS_PAGE_PICTURE, 0, SLDR_SCRSIZEMAX - 1, .get = get_size, .set = set_size,
      .help = "The view: 13 is the whole screen, 12 with the status bar, smaller below." },
    { "Panel scale", GS_INT, GS_PAGE_PICTURE, 1, SLDR_PANELSCALEMAX, .get = get_panel, .set = set_panel,
      .help = "The size of the weapons in hand." },
    { "Shadows", GS_BOOL, GS_PAGE_PICTURE, .get = get_shadows, .set = set_shadows,
      .help = "Sprites' shadows on the floor." },
    { "Sound effects", GS_BOOL, GS_PAGE_SOUND, .get = get_sound, .set = set_sound,
      .help = "The game's sound effects." },
    { "Effects volume", GS_INT, GS_PAGE_SOUND, 0, SLDR_SNDFXVOLMAX - 1, .get = get_fxvol, .set = set_fxvol,
      .help = "The sound effects' volume." },
    { "Music", GS_BOOL, GS_PAGE_SOUND, .get = get_music, .set = set_music,
      .help = "The OPL music." },
    { "Music volume", GS_INT, GS_PAGE_SOUND, 0, SLDR_MUSICVOLMAX - 1, .get = get_musvol, .set = set_musvol,
      .help = "The music's volume." },
    { "Talking", GS_BOOL, GS_PAGE_SOUND, .get = get_talk, .set = set_talk,
      .help = "Lo Wang's one-liners." },
    { "Ambience", GS_BOOL, GS_PAGE_SOUND, .get = get_ambience, .set = set_ambience,
      .help = "The levels' ambient sounds." },
    { "Flip stereo", GS_BOOL, GS_PAGE_SOUND, .get = get_flip, .set = set_flip,
      .help = "The game's own left and right swapped." },
    { "Mouse look", GS_BOOL, GS_PAGE_CONTROLS, .get = get_look, .set = set_look,
      .help = "On: the mouse looks up and down, all the time. Off: it moves forward and back." },
    { "Invert look", GS_BOOL, GS_PAGE_CONTROLS, .get = get_minvert, .set = set_minvert,
      .help = "Push the mouse forward to look down." },
    { "Mouse speed", GS_INT, GS_PAGE_CONTROLS, 0, SLDR_MOUSESENSEMAX - 1, .get = get_sens, .set = set_sens,
      .help = "The game's mouse sensitivity." },
    { "Gamepad", GS_BOOL, GS_PAGE_PAD, .get = get_pad, .set = set_pad,
      .help = "A USB gamepad plays the game. Select+Start opens the menu over it always." },
    { "Layout", GS_RADIO, GS_PAGE_PAD, 0, 1, layout_opts, .get = get_layout, .set = set_layout,
      .help = "Classic: A fires, B strafes, X runs, Y opens, the D-pad moves. Modern: the sticks move "
              "and look, RB fires, A jumps, B crouches, X opens. The game's Input menu changes each button." },
    { "Dead zone", GS_INT, GS_PAGE_PAD, 0, 10, .get = get_dead, .set = set_dead,
      .help = "How far a stick moves before it counts, in 5% steps." },
    { "Auto aim", GS_BOOL, GS_PAGE_GAME, .get = get_autoaim, .set = set_autoaim,
      .help = "Shots find a target above or below." },
    { "Always run", GS_BOOL, GS_PAGE_GAME, .get = get_run, .set = set_run,
      .help = "Run all the time; the run key then walks." },
    { "Crosshair", GS_BOOL, GS_PAGE_GAME, .get = get_crosshair, .set = set_crosshair,
      .help = "The crosshair in the middle of the view." },
    { "Messages", GS_BOOL, GS_PAGE_GAME, .get = get_messages, .set = set_messages,
      .help = "Pickup and other messages at the top." },
    { "Level stats", GS_BOOL, GS_PAGE_GAME, .get = get_stats, .set = set_stats,
      .help = "Time, kills and secrets on the screen." },
    { NULL },
};

void frank_game_settings_save(void) { CONFIG_WriteSetup(); }
