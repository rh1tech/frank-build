# Developing frank-build

frank-build puts the single-game ports (frank-duke3d, frank-shadowwarrior,
frank-blood, frank-redneck) into one firmware, with frank-idtech1's menus.
Their `DEV.md` files and frank-sdk's `docs/gotchas` have each game's details
and the bench's pitfalls; this file covers what the combination adds.

## Layout

| Where | What |
|---|---|
| `games/<id>/` | a game: its sources as its port has them (`jfduke3d/`, `jfsw/`, `nblood-amiga/`, `rednukem/`), its board glue (`glue/`: the port's `src/game/`), `game.cmake`, its memory lists (`ld/`) |
| `games/<id>/glue/game_api.c` | `GAME_API`, the game's table for the firmware (`src/game_api.h`) |
| `games/<id>/glue/settings_game.c*` | the game's own settings for the menus (its port's F12 window's items) |
| `src/` | the firmware: `main.c` (the console, the boot, a game's run), `display.c`, `settings.c`, `clocks.c`, `game_mem.c`, `game_heap.c`, `games.c` (the titles on the card), `bld_ui.c` (the menus in the flow), `ui_hal_pico.c` |
| `src/ui/` | frank-idtech1's menus: the welcome screen (`welcome.c`), the list (`browser.c`), Settings (`settings_ui.c`), the menu over a game (`ingame.c`), the Duke-lettered logo (`dukelogo.c`) |
| `ld/memmap_build.ld.in` | the memory map's template (`tools/gen_memmap.py` writes the build's) |
| `assets/covers/` | the box covers (`tools/mkcovers.py`: C at build time) |

## A game's library

`cmake/game.cmake`'s `frank_build_game()` builds the game with the SDK's and
frank-sdk's headers but none of their code, then renames every symbol it
defines to `<id>__<name>` (`tools/ns_lib.sh`, `objcopy --redefine-syms`): the
four engines are copies of each other. Anything a game takes from the
firmware it leaves undefined, so it links to the firmware's (display_*,
settings_*, frank_service, newlib's system calls in `src/sys_fatfs.c`).
Anything the firmware takes from a game goes through `<id>__GAME_API`.

The OPL music (Apogee AL_MIDI on emu8950) is built per game, apart (its
headers clash with jfaudiolib's), into the same library.

## Memory

- **SRAM:** the firmware's own (~70 KB: frank-sdk, the video's lines, the
  sound ring), then the game block to the stack (0x2007B000). The block
  starts with the game's two 320x200 frames, then the game's SRAM code,
  rodata, data (`.<id>_ram`, loaded from flash) and hot .bss (`.<id>_bss`),
  every game's at the same address. The lists are each port's
  (`tools/split_memmap.py` took them from its `memmap_<game>.ld` into
  `games/<id>/ld/`). Blood's stack is 32 KB: its block leaves 12 KB free
  below the 20 KB stack region (asserted by the linker).
- **PSRAM:** the firmware's data (the menus' included: `UI_FILES` in
  `tools/gen_memmap.py`), then every game's data and .bss at the same
  address, then the heap. frank-sdk's heap starts after the largest game;
  once a game is loaded, `src/game_heap.c` (newlib's allocator wrapped) gives
  it a heap from the end of its own data, as in its port.
- **The menus over a game** take the block's first 640x480 + 28 KB (PIO
  HDMI's tables): that part is put aside in PSRAM, with the two 640x480
  layers the menus draw in: 928 KB, from the heap or borrowed from the
  game's tile cache (`frank_cache_borrow` in each `cache1d.c`). Core 1's
  idle work (the game's mixer, Redneck's spans) is stopped meanwhile
  (`display_set_idle`): its code is in the block.
- **Quit to the list:** `frank_game_quit()` longjmps out of the game; its
  files are closed, its heap dropped, the block the menus' again. `exit()`
  and `__cxa_atexit` are wrapped: no atexit handler of a game that is gone
  ever runs.

## The bench

`./build.sh M2 -DFRANK_CONSOLE=uart` (the console on the debug probe's
UART, `tools/bench.conf`); `tools/flash.sh build/m2-uart` sends `~BOOT~` and
loads with picotool. The console's `k NAME...` presses pad buttons (`~C k a
down~`), `menu` opens the menu over the game, `mem` shows every game's
memory and the heap, `key`, `fps`, `snd`, `cfg` as in the ports.
`tools/cap_frame.sh` grabs the HDMI capture. `tools/host_render.sh` draws the
menus on the Mac (`SD=` a copy of the card).

## Adding a game

A Build game on JFBuild with its port's board glue: `games/<id>/` with
`game.cmake` calling `frank_build_game()`, `glue/game_api.c` and
`glue/settings_game.c`, `ld/` from its memory map (`tools/split_memmap.py`),
its title in `src/games.c`, `FRANK_BUILD_GAMES` in `CMakeLists.txt`, its
engine in `src/game_mem.c`, its cover in `assets/covers/<id>.jpg`.
