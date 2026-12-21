/*
 * frank-build — Blood's own settings for the menus' Settings
 * (src/game_api.h): frank-blood's F12 window's (frmenu.cpp), item for item,
 * the board's left to the firmware. Saved to its config (CONFIG_WriteSetup).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "build.h"
#include "compat.h"
#include "common_game.h"
#include "blood.h"
#include "config.h"
#include "control.h"
#include "demo.h"
#include "gamemenu.h"
#include "globals.h"
#include "messages.h"
#include "mmulti.h"
#include "network.h"
#include "player.h"
#include "qav.h"
#include "screen.h"
#include "sound.h"
#include "view.h"

#include "game_api.h"

extern int32_t gMouseAim;   /* config.cpp: mouse look (in "toggle" aiming) */

/* sound */
static int get_fxvol(void) { return FXVolume >> 4; }
static void set_fxvol(int v) { sndSetFXVolume(v << 4); }
static int get_musvol(void) { return MusicVolume >> 4; }
static void set_musvol(int v) { sndSetMusicVolume(v << 4); }
static int get_3d(void) { return gStereo; }
static void set_3d(int v) { gStereo = v; }

/* mouse: the look as the game's "mouse aiming" in its toggle mode, on */
static int get_look(void) { return !gMouseAiming && gMouseAim; }
static void set_look(int v) {
    gMouseAiming = 0;
    gMouseAim = v;
}
static int get_flip(void) { return gMouseAimingFlipped; }
static void set_flip(int v) { gMouseAimingFlipped = v; }
static int get_sens(void) { return gMouseSensitivity >> 12; }   /* the game's slider: 0..0x20000, 0x1000 a step */
static void set_sens(int v) {
    gMouseSensitivity = v << 12;
    CONTROL_SetMouseSensitivity(gMouseSensitivity);
}

/* the gamepad (frlayer.c gives it to jfmact as SDL's game controller) */
static int get_pad(void) { return gSetup.usejoystick; }
static void set_pad(int v) {
    gSetup.usejoystick = v;
    CONTROL_JoystickEnabled = v && CONTROL_JoyPresent;
}
/* the game's two button layouts: told apart by what A does */
static int get_layout(void) { return JoystickFunctions[0][0] == gamefunc_Jump; }
static void set_layout(int v) { CONFIG_SetJoystickDefaults(v); }
static int get_dead(void) { return (JoystickAnalogueDead[0] * 20 + 16383) / 32767; }
static void set_dead(int v) {
    for (int i = 0; i < 4; i++) {   /* the sticks */
        JoystickAnalogueDead[i] = v * 32767 / 20;
        CONTROL_SetJoyAxisDead(i, JoystickAnalogueDead[i]);
    }
}

/* the game */
static int get_autoaim(void) { return gAutoAim; }
static void set_autoaim(int v) {   /* as the game's SetAutoAim */
    gAutoAim = v;
    if (!gDemo.at0 && !gDemo.at1) {
        gProfile[myconnectindex].nAutoAim = gAutoAim;
        netBroadcastPlayerInfo(myconnectindex);
    }
}
static int get_run(void) { return gAutoRun; }
static void set_run(int v) { gAutoRun = v; }
/* the game's SetWeaponSwitch: never, if new (bits 1 and 2), by rating (bit 1) */
static int get_wswitch(void) { return (gWeaponSwitch & 2) ? 1 : (gWeaponSwitch & 1) ? 2 : 0; }
static void set_wswitch(int v) {
    gWeaponSwitch &= ~(1 | 2);
    if (v == 1) gWeaponSwitch |= 2 | 1;
    else if (v == 2) gWeaponSwitch |= 1;
}
static int get_crosshair(void) { return gAimReticle; }
static void set_crosshair(int v) { gAimReticle = v; }
static int get_messages(void) { return gMessageState; }
static void set_messages(int v) {
    gMessageState = v;
    gGameMessageMgr.SetState(gMessageState);
}
static int get_stats(void) { return gLevelStats; }
static void set_stats(int v) { gLevelStats = v; }
static int get_showweap(void) { return gShowWeapon; }
static void set_showweap(int v) { gShowWeapon = v; }

/* the picture */
static int get_gamma(void) { return gGamma; }
static void set_gamma(int v) {   /* as the game's SetGamma */
    gGamma = v;
    scrSetGamma(gGamma);
    gSetDacRange(0, 256, baseDAC);
}
static int get_size(void) { return 7 - gViewSize; }   /* the game's view sizes: 0 the largest */
static void set_size(int v) { viewResizeView(7 - v); }
static int get_detail(void) { return gDetail; }
static void set_detail(int v) { gDetail = v; }
static int get_tilt(void) { return gSlopeTilting; }
static void set_tilt(int v) { gSlopeTilting = v; }
static int get_bob(void) { return gViewVBobbing; }
static void set_bob(int v) { gViewVBobbing = v; }
static int get_sway(void) { return gViewHBobbing; }
static void set_sway(int v) { gViewHBobbing = v; }

static const char *const layout_opts[] = { "Classic", "Modern" };
static const char *const autoaim_opts[] = { "Never", "Always", "Hitscan" };
static const char *const wswitch_opts[] = { "Never", "If new", "By rating" };
static const char *const showweap_opts[] = { "Off", "Sprite", "Voxel" };

#define S(label, kind, page, lo, hi, opts, get, set, help) \
    { label, kind, page, lo, hi, opts, help, get, set }

extern "C" const frank_game_setting_t frank_game_settings[] = {
    S("Gamma", GS_INT, GS_PAGE_PICTURE, 0, 15, NULL, get_gamma, set_gamma, "The game's gamma: brighter to the right."),
    S("Screen size", GS_INT, GS_PAGE_PICTURE, 0, 7, NULL, get_size, set_size, "The view: 7 is the whole screen, smaller below."),
    S("Detail", GS_INT, GS_PAGE_PICTURE, 0, 4, NULL, get_detail, set_detail, "The game's detail level."),
    S("Slope tilting", GS_BOOL, GS_PAGE_PICTURE, 0, 1, NULL, get_tilt, set_tilt, "The view tilts on slopes."),
    S("View bobbing", GS_BOOL, GS_PAGE_PICTURE, 0, 1, NULL, get_bob, set_bob, "The view bobs up and down as Caleb walks."),
    S("View swaying", GS_BOOL, GS_PAGE_PICTURE, 0, 1, NULL, get_sway, set_sway, "The view sways from side to side."),
    S("Effects volume", GS_INT, GS_PAGE_SOUND, 0, 15, NULL, get_fxvol, set_fxvol, "The sound effects' volume."),
    S("Music volume", GS_INT, GS_PAGE_SOUND, 0, 15, NULL, get_musvol, set_musvol, "The OPL music's volume."),
    S("3D audio", GS_BOOL, GS_PAGE_SOUND, 0, 1, NULL, get_3d, set_3d, "Sounds placed left and right as their sources are."),
    S("Mouse look", GS_BOOL, GS_PAGE_CONTROLS, 0, 1, NULL, get_look, set_look,
      "On: the mouse looks up and down, all the time. Off: it moves forward and back."),
    S("Invert look", GS_BOOL, GS_PAGE_CONTROLS, 0, 1, NULL, get_flip, set_flip, "Push the mouse forward to look down."),
    S("Mouse speed", GS_INT, GS_PAGE_CONTROLS, 0, 32, NULL, get_sens, set_sens, "The game's mouse sensitivity."),
    S("Gamepad", GS_BOOL, GS_PAGE_PAD, 0, 1, NULL, get_pad, set_pad,
      "A USB gamepad plays the game. Select+Start opens the menu over it always."),
    S("Layout", GS_RADIO, GS_PAGE_PAD, 0, 1, layout_opts, get_layout, set_layout,
      "The game's two button layouts. Modern: the sticks move and look, A jumps. The game's controls menu "
      "changes each button."),
    S("Dead zone", GS_INT, GS_PAGE_PAD, 0, 10, NULL, get_dead, set_dead, "How far a stick moves before it counts, in 5% steps."),
    S("Auto aim", GS_RADIO, GS_PAGE_GAME, 0, 2, autoaim_opts, get_autoaim, set_autoaim,
      "Shots find a target above or below: never, always, or for hitscan weapons only."),
    S("Always run", GS_BOOL, GS_PAGE_GAME, 0, 1, NULL, get_run, set_run, "Run all the time; the run key then walks."),
    S("Weapon switch", GS_RADIO, GS_PAGE_GAME, 0, 2, wswitch_opts, get_wswitch, set_wswitch,
      "Take a weapon up when it is picked up: never, if it is new, or by its rating."),
    S("Crosshair", GS_BOOL, GS_PAGE_GAME, 0, 1, NULL, get_crosshair, set_crosshair, "The crosshair in the middle of the view."),
    S("Messages", GS_BOOL, GS_PAGE_GAME, 0, 1, NULL, get_messages, set_messages, "Pickup and other messages at the top."),
    S("Level stats", GS_BOOL, GS_PAGE_GAME, 0, 1, NULL, get_stats, set_stats, "Time, kills and secrets on the screen."),
    S("Show weapons", GS_RADIO, GS_PAGE_GAME, 0, 2, showweap_opts, get_showweap, set_showweap,
      "Other players' weapons: off, as sprites, as voxels."),
    { NULL },
};

extern "C" void frank_game_settings_save(void) { CONFIG_WriteSetup(0); }
