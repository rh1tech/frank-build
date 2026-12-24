<a href="https://frank2350.com/"><img src="https://raw.githubusercontent.com/rh1tech/frank/master/.github/frank-banner.svg" alt="FRANK: small boards that run old computers and consoles. frank2350.com, rh1.tech, by Mikhail Matveev" width="100%"></a>

<p align="center"><a href="https://frank2350.com/"><b>frank2350.com</b></a> · <a href="https://frank2350.com/firmware">All firmware</a> · <a href="https://rh1.tech/">rh1.tech</a></p>

# frank-build

The Build engine games on one Raspberry Pi RP2350 with 8 MB of PSRAM:
**Duke Nukem 3D** (and **NAM**), **Shadow Warrior**, **Blood** and **Redneck
Rampage** in one firmware, each chosen by its data on the SD card. The
picture is 640×480@60 on HDMI (HSTX, or PIO on the boards whose HDMI pins
HSTX cannot reach), VGA or composite; the sound on HDMI, the board's I2S DAC
or codec, or PWM; a USB keyboard, mouse or gamepad (PS/2 and NES/SNES pads
where the board has them). The boards (frank-sdk board files, 504 MHz):

| Board | Image | Video | Sound | Input | Tested |
|---|---|---|---|---|---|
| FRANK M2 (Murmulator 2.0 pinout) | `m2_frank-build_hdmi_A_BB.uf2` | HDMI | I2S DAC, PWM, HDMI | USB, PS/2, NES/SNES | yes |
| | `m2_frank-build_vga_A_BB.uf2` | VGA (HSTX) | I2S DAC, PWM | USB, PS/2, NES/SNES | yes |
| | `m2_frank-build_vgapio_A_BB.uf2` | VGA (PIO) | I2S DAC, PWM | USB, PS/2, NES/SNES | yes |
| | `m2_frank-build_composite_A_BB.uf2` | PAL/NTSC composite | I2S DAC, PWM | USB, PS/2, NES/SNES | built, not run |
| FRANK M1 (Murmulator 1.x pinout) | `m1_frank-build_hdmi_A_BB.uf2`, `..._vgapio_...` | HDMI (PIO), VGA (PIO) | I2S DAC, PWM, HDMI | USB, PS/2 | built, not run |
| FRANK PGA rev B (2.00) | `pb_frank-build_hdmi_A_BB.uf2` | HDMI | I2S DAC, HDMI | USB, PS/2 | yes |
| | `pb_frank-build_cvbs_A_BB.uf2` | NTSC colour composite from one pin (GPIO30) | I2S DAC | USB, PS/2 | yes |
| FRANK Next rev A (the master) | `na_frank-build_hdmi_A_BB.uf2` | HDMI | TLV320 codec, HDMI | USB (its hub) | built, not run |
| FRANK Next rev B (the master) | `nb_frank-build_hdmi_A_BB.uf2` | HDMI | TLV320 codec, HDMI | USB (its hub) | built, not run |
| FRANK Z0 | `fz_frank-build_hdmi_A_BB.uf2` | HDMI | TLV320 codec, PCM5122 HAT, HDMI | USB (PIO-USB) | built, not run |
| FRANK Nano | `fn_frank-build_hdmi_A_BB.uf2` | HDMI | HDMI | USB (PIO-USB) | built, not run |
| Olimex PICO-PC (a Pico 2 with PSRAM) | `op_frank-build_hdmi_A_BB.uf2`, `..._vga_...`, `..._vgapio_...` | HDMI, VGA (HSTX or PIO) | PWM, HDMI | USB, PS/2, NES/SNES | built, not run |
| Olimex RP2350pc | `ol_frank-build_hdmi_A_BB.uf2` | HDMI | ES8311 codec, HDMI | USB (its hub) | built, not run |
| Adafruit Fruit Jam | `af_frank-build_hdmi_A_BB.uf2` | HDMI | TLV320 codec, HDMI | USB (PIO-USB) | built, not run |

The `hdmi` image is plain DVI, which every monitor shows, while the sound is
on the board's DAC, codec or PWM (the default); HDMI with its sound once
Settings > Sound > Output is HDMI. The composite images run at a fixed clock
(504 MHz; the one-pin `cvbs` 501 MHz), and the one-pin composite has no
640×480: the menus are halved onto its 320×240, each pixel the brightest of
its 2×2. The UKTailwind (TW) is left out, as by the single-game ports
(378 MHz is its top). The Waveshare RP2350-PiZero (Z0) builds
(`./build.sh Z0`) but has no release image.

![Welcome screen](screenshots/welcome.png)
![The games on the card](screenshots/list.png)
![Duke Nukem 3D](screenshots/duke3d.png)
![The menu over a game](screenshots/paused.png)
![NAM](screenshots/nam.png)
![Shadow Warrior](screenshots/sw.png)
![Blood](screenshots/blood.png)
![Redneck Rampage](screenshots/redneck.png)
![Settings](screenshots/settings.png)

From the board (the M2) through an HDMI capture card.

| | |
|---|---|
| CPU | RP2350B at 504 MHz, both cores (core 1: the scan-out and the game's sound mixer) |
| Memory | 520 KB SRAM, 8 MB PSRAM, 16 MB flash; PSRAM and flash at 126 MHz by default (Settings > System) |
| Video | 320×200 8-bit, each pixel doubled to 640×480@60; the menus at 640×480 |
| Sound | the game's effects and its OPL music (the Apogee AL_MIDI driver on emu8950) at 49716 Hz on the I2S DAC, codec or PWM, 44.1 kHz on HDMI; Redneck's CD music from WAV files |
| Input | USB keyboard, mouse and gamepads (several at once), PS/2 keyboard, NES/SNES pads |
| Data | each game's own files in its folder on a FAT32/exFAT SD card (*Installing*) |

Each game runs as in its own port: the same engine, the same frame rate, the
same memory. Measured on the M2 on HDMI at the defaults (504 / 126 / 126 MHz,
vsync on, so 60 fps at most), the games' own attract demos from start to end
(the averages the firmware prints as each demo ends):

| Game | Demo | fps | microSD waits |
|---|---|---|---|
| Duke Nukem 3D | demo1 (87.8 s) | 59.3 | 1.1 s |
| | demo2 (47.5 s) | 57.7 | 1.1 s |
| Blood | e1m1 (65.4 s) | 57.3 | 0.2 s |
| | e3m2 (62.3 s) | 53.8 | 1.0 s |
| | e2m1 (42.7 s) | 55.3 | 0.4 s |
| Redneck Rampage | demo1 (42.1 s) | 40.5 | 2.4 s |
| | demo2 (43.3 s) | 36.3 | 2.9 s |
| | demo3 (40.3 s) | 38.2 | 2.9 s |

Shadow Warrior and NAM have no attract demos: playing, Shadow Warrior's
first level ran at 57 to 60 fps, NAM's first (the base camp, in the open) at
28 to 30.

## Installing

1. Copy each game's data to its folder on the SD card (FAT32 or exFAT). The
   folders are the single-game ports', so a card made for them works as it
   is; `/build/<folder>` (for example `/build/duke3d`) is read too, for a card
   that keeps them together.

   | Game | Folder | What it needs |
   |---|---|---|
   | Duke Nukem 3D | `/duke3d` | `DUKE3D.GRP`: the Atomic Edition 1.4/1.5, the registered 1.3D or the shareware; `DUKE.RTS` optional |
   | NAM | `/nam` | `NAM.GRP` and `GAME.CON`; `NAM.RTS` optional |
   | Shadow Warrior | `/sw` | `SW.GRP`: the registered 1.2 or the shareware; `SW.RTS` optional |
   | Blood | `/blood` | Blood 1.21 or One Unit Whole Blood: `BLOOD.RFF`, `GUI.RFF`, `SOUNDS.RFF`, `BLOOD.INI`, `SURFACE.DAT`, `VOXEL.DAT`, `TILES000.ART` to `TILES017.ART` |
   | Redneck Rampage | `/redneck` | `REDNECK.GRP`; `REDNECK.RTS` and the CD music (`/redneck/MUSIC/Track02.wav` ...) optional |

   No game data is included: you need your own copy.
2. Flash your board's `<board>_frank-build_<output>_A_BB.uf2`: hold BOOTSEL,
   plug in, copy the UF2 to the drive.
3. The welcome screen, then the list of the games found on the card, each
   with its box cover, its facts and a description. A plays, BACK (or Tab)
   opens Settings.

**The menu over a game**: F12, or a gamepad's Select+Start: Resume,
Settings, Quit to the game list. Quit (there, or in the game's own menu)
goes back to the list without a restart.

**Settings** (in the list, or over a game):

- **Picture:** the FPS counter, VSync, the composite TV system; over a game,
  its own (brightness or gamma, the screen size, shadows, ...).
- **Sound:** the output (the board's DAC or codec, HDMI, PWM, a DAC HAT:
  what the board has), the volume, stereo; over a game, its effects, music
  and voice settings.
- **Controls:** the mouse's scale and Y axis; over a game, mouse look and the
  game's mouse speed.
- **Gamepad, Game:** over a game, its own settings (the pad's layout and dead
  zone, auto aim, always run, the crosshair, ...).
- **System:** the CPU, PSRAM and flash clocks, the welcome screen, a game
  started at boot, the clocks as they run, the version.

The board's settings are kept in `/frank-build.ini`, each game's own in its
config file (`duke3d.cfg`, ...), as in its port.

**Clocks.** Every image starts at the safe 252 / 66 / 66 MHz (CPU / PSRAM /
flash) and then takes the settings' clocks, 504 / 126 / 126 by default. The
PSRAM is tested at them, and a start that hangs comes back at the safe ones
by itself. **DEL held at power-on** restores the defaults: plain DVI, the
sound on the board's own output, 504 / 126 / 126, saved.

## Building

Needs the Pico SDK 2.x (`PICO_SDK_PATH`), the Arm GNU toolchain 14, CMake,
Ninja and Python 3 with Pillow.

```
git clone --recursive https://github.com/rh1tech/frank-build.git
cd frank-build
./build.sh M2                                  # build/m2/m2_frank-build_hdmi.uf2
./build.sh M2 -DFRANK_VIDEO_OUT=vga            # VGA through HSTX (M2, OP)
./build.sh M2 -DFRANK_VIDEO_OUT=vga -DFRANK_VGA_BACKEND=pio
./build.sh PB -DFRANK_VIDEO_OUT=cvbs           # the one-pin composite
./build.sh M2 -DFRANK_CONSOLE=uart             # the bench: the console on the debug probe's UART
./build.sh M2 -DFRANK_BUILD_GAMES=duke3d       # development: one game only
tools/build_matrix.sh                          # every release variant
./release.sh [A.BB]                            # all of them into release/
```

Boards: M1 M2 NA NB FZ FN Z0 OP AF OL PB. The board code is
[frank-sdk](https://github.com/rh1tech/frank-sdk) (the `frank-sdk`
submodule).

## How it works

Four Build engine games, each with its own copy of the engine, do not link
together as they are, and each fills the RP2350's 520 KB of SRAM by itself.
So:

- **Each game is a library of its own** (`games/<game>/`), its symbols
  renamed `<game>__...` after it is built (`tools/ns_lib.sh`). The firmware
  reaches it through one table, `<game>__GAME_API` (`src/game_api.h`).
- **The games share the memory** (`ld/memmap_build.ld.in`, made per build by
  `tools/gen_memmap.py` from each game's own lists in `games/<game>/ld/`,
  taken from its port's memory map). The SRAM after the firmware's own is
  the game block: the game's two frame buffers, its code that runs from SRAM,
  its hot data. Every game's is at the same address and is loaded from the
  flash when the game starts (`src/game_mem.c`). Its PSRAM data is laid out
  the same way, and its heap is the PSRAM after its own data
  (`src/game_heap.c`).
- **The menus use the game block too:** their 640×480 screen is the block.
  Over a running game the screen's part of the block is put aside in PSRAM,
  from the heap or borrowed from the game's tile cache, and brought back
  after.
- **Quit to the list** jumps out of the game; its files are closed, its heap
  dropped, the block the menus' again. What the board keeps across games
  (the sound output, its spin locks, the C library's open files) is the
  firmware's, so a game started after any number of others finds it as at
  boot.

`DEV.md` has the details for development.

## Development and testing

Run `tools/install-hooks.sh` once per clone: the hooks refuse a commit or
push whose message or identity credits an AI tool (co-author trailers,
"Generated with" lines, bot addresses: `tools/check-attribution.sh`), and
AI tools' files or game data in a commit; `.github/workflows/attribution.yml`
checks every push and pull request the same way.

The bench build (`-DFRANK_CONSOLE=uart`) has a console on the debug probe's
UART; `tools/bench.conf` names the probe and the capture card by their USB
serial numbers. `~BOOT~` on it reboots into BOOTSEL, so `tools/flash.sh`
reflashes the board with nobody at it.

```
tools/flash.sh build/m2-uart                 # ~BOOT~, then picotool load
tools/uart.py master send "~C fps~\r"        # a console command
tools/uart.py master capture --seconds 10    # the console's output
tools/cap_frame.sh out.png 640x480 60        # one frame from the HDMI capture card
tools/cap_audio.sh out.wav 5                 # the HDMI sound
tools/host_render.sh                         # the menus drawn on the Mac (SD= a copy of the card)
```

Console commands (`help` lists them all):

| | |
|---|---|
| `k NAME...` | pad buttons for the menus (`k down down a`, `k a:2000`) |
| `menu` | the menu over the game (F12) |
| `key CODE [down\|up\|tap]` | a Build scancode to the game |
| `fps`, `stat`, `mem`, `memlog` | frame rate, memory: the firmware's, every game's, the heap |
| `snd`, `audio`, `tone`, `mix` | sound counters, the output, a test tone, the mixer (bench) |
| `video`, `clk` | the scan-out's counters, the clocks |
| `cfg`, `ls`, `cat`, `mkdir`, `sdput`, `sdcrc`, `io` | the game's `frank.cfg` or `/frank-build.ini`, files on the card |
| `crc`, `ticks` | frame CRCs and a fixed game clock (to compare runs) |
| `reboot` | restart the board |

`/<game>/frank.cfg` holds the bench's options (`demomenu=0`, `ticks=4`,
`crc=1`, `vsync=0`, `args=...`): `src/main.c` lists them.

## Credits

The games
- **[3D Realms](https://3drealms.com)**: Duke Nukem 3D (1996, its source
  released under the GPL in 2003) and Shadow Warrior (1997, released in 2005)
- **TNT Team** and **GT Interactive**: NAM (1998)
- **[Monolith Productions](https://www.lith.com)**: Blood (1997)
- **Xatrix Entertainment** and **Interplay**: Redneck Rampage (1997)
- **Ken Silverman**: the [Build engine](http://advsys.net/ken/build.htm)

The game code
- **Jonathon Fowler**: [JFDuke3D](https://github.com/jonof/jfduke3d),
  [JFShadowWarrior](https://github.com/jonof/jfsw),
  [JFBuild](https://github.com/jonof/jfbuild),
  [JFAudioLib](https://github.com/jonof/jfaudiolib),
  [JFMACT](https://github.com/jonof/jfmact)
- **Szilárd "BSzili" Biró**: the Amiga ports of jfduke3d, jfsw, JFBuild and
  [NBlood](https://github.com/BSzili/NBlood-Amiga)
- **Nuke.YKT** and the NBlood contributors: [NBlood](https://github.com/NBlood/NBlood)
  and Rednukem; **the [EDuke32](https://www.eduke32.com) team**: the engine
  work they started from
- **James R. Dose / Apogee Software**: the Apogee Sound System and the
  AL_MIDI FM driver with its General MIDI timbre bank, by way of
  [Chocolate Blood](https://github.com/NBlood/chocolate-blood)
- **Greg Kennedy**: [libsmacker](https://github.com/greg-kennedy/libsmacker)

Libraries and drivers
- **Mitsutaka Okazaki**: [emu8950](https://github.com/digital-sound-antiques/emu8950),
  the OPL emulator; **Graham Sanderson**: its RP2040 version, from
  [rp2040-doom](https://github.com/kilograham/rp2040-doom)
- **Raspberry Pi Ltd**: the [Pico SDK](https://github.com/raspberrypi/pico-sdk)
- [frank-sdk](https://github.com/rh1tech/frank-sdk): the board code (clocks,
  PSRAM, the console, recovery, HDMI, VGA, composite and HDMI's sound, I2S,
  the codecs and PWM, the microSD, USB, PIO-USB and PS/2 input); its own
  credits are in its README

RP2350 port
- **Mikhail Matveev** ([rh1.tech](https://rh1.tech), xtreme@rh1.tech): the
  single-game ports ([frank-duke3d](https://github.com/rh1tech/frank-duke3d),
  [frank-shadowwarrior](https://github.com/rh1tech/frank-shadowwarrior),
  [frank-blood](https://github.com/rh1tech/frank-blood), frank-redneck), this
  firmware and its menus (from
  [frank-idtech1](https://github.com/rh1tech/frank-idtech1)).

Official page: **[frank2350.com](https://frank2350.com/)**, the hub for all
FRANK boards and firmware.

## Licenses

- frank-build is released under the **GNU General Public License, version 2**
  (`LICENSE`), as the games' sources are. The project's own code (`src/`,
  `tools/`, `ld/`, `cmake/`, the build files, the games' `glue/`) is
  Copyright (c) 2026 Mikhail Matveev, GPL-2.0-or-later.
- The Build engine is covered by Ken Silverman's licence
  (`games/duke3d/jfduke3d/jfbuild/buildlic.txt`), which allows
  non-commercial use only.
- The other parts keep the licences in their headers: GPL-2.0-or-later
  (JFAudioLib, JFMACT, AL_MIDI, NBlood, Rednukem), MIT (emu8950), LGPL-2.1
  (libsmacker). `frank-sdk` (the submodule) is MIT; its third-party code
  keeps its own licences, listed in its LICENSE.
- The games and their data, and the box covers in `assets/covers/` (shown in
  the game list), belong to their owners. No game data is included.
