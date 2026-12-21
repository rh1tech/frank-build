/*
 * frank-build — Redneck Rampage's own settings for the menus' Settings
 * (src/game_api.h): frank-redneck's F12 window's (frmenu.cpp), item for item,
 * the board's left to the firmware. Saved to rednukem.cfg (CONFIG_WriteSetup).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "duke3d.h"

#include "game_api.h"

static int get_sound(void) { return ud.config.SoundToggle; }
static void set_sound(int v) {
    ud.config.SoundToggle = v;
    if (!v) {
        FX_StopAllSounds();
        S_ClearSoundLocks();
    }
}
static int get_fxvol(void) { return ud.config.FXVolume >> 4; }
static void set_fxvol(int v) {
    ud.config.FXVolume = v << 4;
    FX_SetVolume(ud.config.FXVolume);
}
static int get_music(void) { return ud.config.MusicToggle; }
static void set_music(int v) {   /* the CD music: stopped, or the track again */
    ud.config.MusicToggle = v;
    if (!v) S_StopMusic();
    else if (g_player[myconnectindex].ps->gm & MODE_GAME) S_PlayRRMusic(g_cdTrack >= 2 ? g_cdTrack : -1);
}
static int get_musvol(void) { return ud.config.MusicVolume >> 4; }
static void set_musvol(int v) {
    ud.config.MusicVolume = v << 4;
    S_MusicVolume(ud.config.MusicVolume);
}
static int get_talk(void) { return ud.config.VoiceToggle & 1; }
static void set_talk(int v) { ud.config.VoiceToggle = (ud.config.VoiceToggle & ~1) | (v ? 1 : 0); }
static int get_ambience(void) { return ud.config.AmbienceToggle; }
static void set_ambience(int v) { ud.config.AmbienceToggle = v; }

/* mouse: the look as the game's "Mouse aiming" with "Toggle" aiming, on */
static int get_look(void) { return !ud.mouseaiming && g_myAimMode; }
static void set_look(int v) {
    ud.mouseaiming = 0;
    g_player[myconnectindex].ps->aim_mode = 0;
    g_myAimMode = v;
}
static int get_flip(void) { return ud.mouseflip; }
static void set_flip(int v) { ud.mouseflip = v; }
static int get_sens(void) { return (int)(CONTROL_MouseSensitivity / 4.f + .5f); }
static void set_sens(int v) { CONTROL_MouseSensitivity = (float)(v * 4); }

/* the gamepad (frlayer.c gives it to jfmact as SDL's game controller) */
static int get_pad(void) { return ud.setup.usejoystick; }
static void set_pad(int v) {
    ud.setup.usejoystick = v;
    CONTROL_JoystickEnabled = v && CONTROL_JoyPresent;
}
static int get_dead(void) { return (ud.config.JoystickAnalogueDead[0] * 20 + 16383) / 32767; }
static void set_dead(int v) {
    for (int i = 0; i < 4; i++) {   /* the sticks */
        ud.config.JoystickAnalogueDead[i] = v * 32767 / 20;
        CONTROL_SetJoyAxisDead(i, ud.config.JoystickAnalogueDead[i]);
    }
}

/* the game */
static int get_autoaim(void) { return ud.config.AutoAim; }
static void set_autoaim(int v) { ud.config.AutoAim = v; g_player[myconnectindex].ps->auto_aim = v; }
static int get_run(void) { return ud.auto_run; }
static void set_run(int v) { ud.auto_run = v; }
static int get_wswitch(void) { return ud.weaponswitch; }
static void set_wswitch(int v) { ud.weaponswitch = v; }
static int get_crosshair(void) { return ud.crosshair; }
static void set_crosshair(int v) { ud.crosshair = v; }
static int get_messages(void) { return ud.fta_on; }
static void set_messages(int v) { ud.fta_on = v; }
static int get_stats(void) { return ud.levelstats; }
static void set_stats(int v) { ud.levelstats = v; }

/* the display */
static int get_bright(void) { return ud.brightness >> 2; }
static void set_bright(int v) {   /* as F11: the picture around the window shows it */
    ud.brightness = v << 2;
    videoSetPalette(ud.brightness >> 2, g_player[myconnectindex].ps->palette, 0);
}
static int get_size(void) { return 16 - ud.screen_size / 4; }
static void set_size(int v) {
    ud.screen_size = (16 - v) * 4;
    G_UpdateScreenArea();
}
static int get_shadows(void) { return ud.shadows; }
static void set_shadows(int v) { ud.shadows = v; }
static int get_tilt(void) { return ud.screen_tilting; }
static void set_tilt(int v) { ud.screen_tilting = v; }

static const char *const wswitch_opts[] = { "Off", "New one", "Empty one", "Both" };

#define S(label, kind, page, lo, hi, opts, get, set, help) \
    { label, kind, page, lo, hi, opts, help, get, set }

extern "C" const frank_game_setting_t frank_game_settings[] = {
    S("Brightness", GS_INT, GS_PAGE_PICTURE, 0, 7, NULL, get_bright, set_bright, "The game's brightness, as F11."),
    S("Screen size", GS_INT, GS_PAGE_PICTURE, 0, 16, NULL, get_size, set_size,
      "The view: 16 is the whole screen, 12 with the status bar, smaller below."),
    S("Shadows", GS_BOOL, GS_PAGE_PICTURE, 0, 1, NULL, get_shadows, set_shadows, "Sprites' shadows on the floor."),
    S("Screen tilt", GS_BOOL, GS_PAGE_PICTURE, 0, 1, NULL, get_tilt, set_tilt, "The view tilts when Leonard dies."),
    S("Sound effects", GS_BOOL, GS_PAGE_SOUND, 0, 1, NULL, get_sound, set_sound, "The game's sound effects."),
    S("Effects volume", GS_INT, GS_PAGE_SOUND, 0, 15, NULL, get_fxvol, set_fxvol, "The sound effects' volume."),
    S("Music", GS_BOOL, GS_PAGE_SOUND, 0, 1, NULL, get_music, set_music, "The CD music (/redneck/MUSIC)."),
    S("Music volume", GS_INT, GS_PAGE_SOUND, 0, 15, NULL, get_musvol, set_musvol, "The music's volume."),
    S("Leonard talk", GS_BOOL, GS_PAGE_SOUND, 0, 1, NULL, get_talk, set_talk, "Leonard's one-liners."),
    S("Ambience", GS_BOOL, GS_PAGE_SOUND, 0, 1, NULL, get_ambience, set_ambience, "The levels' ambient sounds."),
    S("Mouse look", GS_BOOL, GS_PAGE_CONTROLS, 0, 1, NULL, get_look, set_look,
      "On: the mouse looks up and down, all the time. Off: it moves forward and back."),
    S("Invert look", GS_BOOL, GS_PAGE_CONTROLS, 0, 1, NULL, get_flip, set_flip, "Push the mouse forward to look down."),
    S("Mouse speed", GS_INT, GS_PAGE_CONTROLS, 0, 15, NULL, get_sens, set_sens, "The game's mouse sensitivity."),
    S("Gamepad", GS_BOOL, GS_PAGE_PAD, 0, 1, NULL, get_pad, set_pad,
      "A USB gamepad plays the game. Select+Start opens the menu over it always."),
    S("Dead zone", GS_INT, GS_PAGE_PAD, 0, 10, NULL, get_dead, set_dead, "How far a stick moves before it counts, in 5% steps."),
    S("Auto aim", GS_BOOL, GS_PAGE_GAME, 0, 1, NULL, get_autoaim, set_autoaim, "Shots find a target above or below."),
    S("Always run", GS_BOOL, GS_PAGE_GAME, 0, 1, NULL, get_run, set_run, "Run all the time; the run key then walks."),
    S("Weapon switch", GS_RADIO, GS_PAGE_GAME, 0, 3, wswitch_opts, get_wswitch, set_wswitch,
      "Take a weapon up when a new one is picked up, when the one in hand is empty, or both."),
    S("Crosshair", GS_BOOL, GS_PAGE_GAME, 0, 1, NULL, get_crosshair, set_crosshair, "The crosshair in the middle of the view."),
    S("Messages", GS_BOOL, GS_PAGE_GAME, 0, 1, NULL, get_messages, set_messages, "Pickup and other messages at the top."),
    S("Level stats", GS_BOOL, GS_PAGE_GAME, 0, 1, NULL, get_stats, set_stats, "Time, kills and secrets on the screen."),
    { NULL },
};

extern "C" void frank_game_settings_save(void) { CONFIG_WriteSetup(0); }
