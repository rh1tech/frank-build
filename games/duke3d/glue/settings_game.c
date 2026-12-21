/*
 * frank-build — Duke Nukem 3D's own settings for the menus' Settings
 * (src/game_api.h): frank-duke3d's F12 window's (frmenu.c), item for item,
 * the board's left to the firmware. Saved to duke3d.cfg (CONFIG_WriteSetup).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "duke3d.h"

#include "game_api.h"

/* sound */
static int get_sound(void) { return SoundToggle; }
static void set_sound(int v) {
    SoundToggle = v;
    if (!v) {
        FX_StopAllSounds();
        clearsoundlocks();
    }
}
static int get_fxvol(void) { return FXVolume >> 4; }
static void set_fxvol(int v) {
    FXVolume = v << 4;
    FX_SetVolume((short)FXVolume);
}
static int get_music(void) { return MusicToggle; }
static void set_music(int v) {   /* as the game's sound menu */
    MusicToggle = v;
    if (!v) {
        MusicPause(1);
    } else {
        if (ud.recstat != 2 && ps[myconnectindex].gm & MODE_GAME) playmusic(&music_fn[0][music_select][0]);
        else playmusic(&env_music_fn[0][0]);
        MusicPause(0);
    }
}
static int get_musvol(void) { return MusicVolume >> 4; }
static void set_musvol(int v) {
    MusicVolume = v << 4;
    MusicSetVolume((short)MusicVolume);
}
static int get_talk(void) { return VoiceToggle; }
static void set_talk(int v) { VoiceToggle = v; }
static int get_ambience(void) { return AmbienceToggle; }
static void set_ambience(int v) { AmbienceToggle = v; }

/* mouse: the look as the game's "Mouse aiming" with "Toggle" aiming, on */
static int get_look(void) { return !ud.mouseaiming && myaimmode; }
static void set_look(int v) {
    ud.mouseaiming = 0;
    ps[myconnectindex].aim_mode = 0;
    myaimmode = v;
}
static int get_flip(void) { return ud.mouseflip; }
static void set_flip(int v) { ud.mouseflip = v; }
static int get_sens(void) { return CONTROL_GetMouseSensitivity() >> 12; }
static void set_sens(int v) { CONTROL_SetMouseSensitivity(v << 12); }

/* the gamepad (frlayer.c gives it to jfmact as SDL's game controller) */
static int get_pad(void) { return UseJoystick; }
static void set_pad(int v) {
    UseJoystick = v;
    CONTROL_JoystickEnabled = v && CONTROL_JoyPresent;
}
/* the game's two button layouts: told apart by what A does */
static int get_layout(void) { return JoystickFunctions[0][0] == gamefunc_Jump; }
static void set_layout(int v) { CONFIG_SetJoystickDefaults(v ? CONFIG_DEFAULTS_MODERN : CONFIG_DEFAULTS_CLASSIC); }
static int get_dead(void) { return (JoystickAnalogueDead[0] * 20 + 16383) / 32767; }
static void set_dead(int v) {
    for (int i = 0; i < 4; i++) {   /* the sticks */
        JoystickAnalogueDead[i] = v * 32767 / 20;
        CONTROL_SetJoyAxisDead(i, JoystickAnalogueDead[i]);
    }
}

/* the game */
static int get_autoaim(void) { return AutoAim; }
static void set_autoaim(int v) { AutoAim = v; ps[myconnectindex].auto_aim = v; }
static int get_run(void) { return ud.auto_run; }
static void set_run(int v) { ud.auto_run = v; RunMode = v; }
static int get_wswitch(void) { return ud.weaponswitch; }
static void set_wswitch(int v) { ud.weaponswitch = v; }
static int get_crosshair(void) { return ud.crosshair; }
static void set_crosshair(int v) { ud.crosshair = v; }
static int get_messages(void) { return ud.fta_on; }
static void set_messages(int v) { ud.fta_on = v; }
static int get_stats(void) { return ud.levelstats; }
static void set_stats(int v) { ud.levelstats = v; }

/* the picture */
static int get_bright(void) { return ud.brightness >> 2; }
static void set_bright(int v) {   /* as F11 */
    ud.brightness = v << 2;
    setbrightness(ud.brightness >> 2, &ps[myconnectindex].palette[0], 0);
}
static int get_size(void) { return 16 - ud.screen_size / 4; }
static void set_size(int v) {
    ud.screen_size = (16 - v) * 4;
    vscrn();
}
static int get_shadows(void) { return ud.shadows; }
static void set_shadows(int v) { ud.shadows = v; }
static int get_tilt(void) { return ud.screen_tilting; }
static void set_tilt(int v) { ud.screen_tilting = v; }

static const char *const layout_opts[] = { "Classic", "Modern" };
static const char *const wswitch_opts[] = { "Off", "New one", "Empty one", "Both" };

const frank_game_setting_t frank_game_settings[] = {
    { "Brightness", GS_INT, GS_PAGE_PICTURE, 0, 7, .get = get_bright, .set = set_bright,
      .help = "The game's brightness, as F11." },
    { "Screen size", GS_INT, GS_PAGE_PICTURE, 0, 16, .get = get_size, .set = set_size,
      .help = "The view: 16 is the whole screen, 12 with the status bar, smaller below." },
    { "Shadows", GS_BOOL, GS_PAGE_PICTURE, .get = get_shadows, .set = set_shadows,
      .help = "Sprites' shadows on the floor." },
    { "Screen tilt", GS_BOOL, GS_PAGE_PICTURE, .get = get_tilt, .set = set_tilt,
      .help = "The view tilts when Duke dies." },
    { "Sound effects", GS_BOOL, GS_PAGE_SOUND, .get = get_sound, .set = set_sound,
      .help = "The game's sound effects." },
    { "Effects volume", GS_INT, GS_PAGE_SOUND, 0, 15, .get = get_fxvol, .set = set_fxvol,
      .help = "The sound effects' volume." },
    { "Music", GS_BOOL, GS_PAGE_SOUND, .get = get_music, .set = set_music,
      .help = "The OPL music." },
    { "Music volume", GS_INT, GS_PAGE_SOUND, 0, 15, .get = get_musvol, .set = set_musvol,
      .help = "The music's volume." },
    { "Duke talk", GS_BOOL, GS_PAGE_SOUND, .get = get_talk, .set = set_talk,
      .help = "Duke's one-liners." },
    { "Ambience", GS_BOOL, GS_PAGE_SOUND, .get = get_ambience, .set = set_ambience,
      .help = "The levels' ambient sounds." },
    { "Mouse look", GS_BOOL, GS_PAGE_CONTROLS, .get = get_look, .set = set_look,
      .help = "On: the mouse looks up and down, all the time. Off: it moves forward and back." },
    { "Invert look", GS_BOOL, GS_PAGE_CONTROLS, .get = get_flip, .set = set_flip,
      .help = "Push the mouse forward to look down." },
    { "Mouse speed", GS_INT, GS_PAGE_CONTROLS, 0, 15, .get = get_sens, .set = set_sens,
      .help = "The game's mouse sensitivity." },
    { "Gamepad", GS_BOOL, GS_PAGE_PAD, .get = get_pad, .set = set_pad,
      .help = "A USB gamepad plays the game. Select+Start opens the menu over it always." },
    { "Layout", GS_RADIO, GS_PAGE_PAD, 0, 1, layout_opts, .get = get_layout, .set = set_layout,
      .help = "Classic: A fires, B strafes, X runs, Y opens, the D-pad moves. Modern: the sticks move "
              "and look, RB fires, A jumps, B crouches, X opens. The game's joystick menu changes each button." },
    { "Dead zone", GS_INT, GS_PAGE_PAD, 0, 10, .get = get_dead, .set = set_dead,
      .help = "How far a stick moves before it counts, in 5% steps." },
    { "Auto aim", GS_BOOL, GS_PAGE_GAME, .get = get_autoaim, .set = set_autoaim,
      .help = "Shots find a target above or below." },
    { "Always run", GS_BOOL, GS_PAGE_GAME, .get = get_run, .set = set_run,
      .help = "Run all the time; the run key then walks (Caps Lock)." },
    { "Weapon switch", GS_RADIO, GS_PAGE_GAME, 0, 3, wswitch_opts, .get = get_wswitch, .set = set_wswitch,
      .help = "Take a weapon up when a new one is picked up, when the one in hand is empty, or both." },
    { "Crosshair", GS_BOOL, GS_PAGE_GAME, .get = get_crosshair, .set = set_crosshair,
      .help = "The crosshair in the middle of the view." },
    { "Messages", GS_BOOL, GS_PAGE_GAME, .get = get_messages, .set = set_messages,
      .help = "Pickup and other messages at the top." },
    { "Level stats", GS_BOOL, GS_PAGE_GAME, .get = get_stats, .set = set_stats,
      .help = "Time, kills and secrets on the screen." },
    { NULL },
};

void frank_game_settings_save(void) { CONFIG_WriteSetup(); }
