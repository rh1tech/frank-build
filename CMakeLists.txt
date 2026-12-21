# frank-build — the Build engine games on one RP2350, on frank-sdk: Duke
# Nukem 3D (and NAM), Shadow Warrior, Blood and Redneck Rampage in one
# firmware, the game chosen by its data on the card.
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
#
# ./build.sh [BOARD] [cmake options]
#
# The boards and outputs are the single-game ports': every frank-sdk board
# with a picture and 8 MB of PSRAM, HDMI on each, VGA on M1, M2 and OP
# (-DFRANK_VIDEO_OUT=vga; -DFRANK_VGA_BACKEND=hstx|pio), composite on M2
# (-DFRANK_VIDEO_OUT=composite), the one-pin composite on PB (cvbs); the
# clocks chosen in the settings (src/clocks.c).
# -DFRANK_BUILD_GAMES="duke3d;sw": only these games (development).
cmake_minimum_required(VERSION 3.19)

set(BUILD_BOARDS M1 M2 NA NB FZ FN Z0 OP TW AF OL PB)
set(FRANK_BOARD "M2" CACHE STRING "Board: ${BUILD_BOARDS}")
string(TOUPPER "${FRANK_BOARD}" FRANK_BOARD)
if(FRANK_BOARD STREQUAL "NX")   # FRANK Next rev A, before rev B came
    set(FRANK_BOARD NA CACHE STRING "Board: ${BUILD_BOARDS}" FORCE)
elseif(FRANK_BOARD STREQUAL "PC")   # Olimex PICO-PC, OP in frank-sdk since the PGA boards came
    set(FRANK_BOARD OP CACHE STRING "Board: ${BUILD_BOARDS}" FORCE)
endif()
if(NOT FRANK_BOARD IN_LIST BUILD_BOARDS)
    message(FATAL_ERROR "frank-build: FRANK_BOARD must be one of ${BUILD_BOARDS}")
endif()
set(FRANK_BUILD_GAMES "duke3d;sw;blood;redneck" CACHE STRING "The games built in")

# The USB ports (frank-idtech1's). Where the native port is the only USB host
# (M1, M2, OP, PB, NA, NB, TW, OL) it stays the keyboard/mouse/gamepad host:
# no console on M1/M2/OP/PB (their UART0 pins are the PS/2 mouse's), the UART
# on NA/NB (GPIO46, transmit only), TW (UART1, its CH340C) and OL. A bench
# build takes -DFRANK_CONSOLE=uart (the probe: no PS/2 mouse then) or usb (no
# USB input). Z0, FN, FZ, AF keep frank-sdk's choice: the console on the
# native port, the host on PIO-USB.
if(NOT DEFINED FRANK_CONSOLE)
    if(FRANK_BOARD MATCHES "^(M1|M2|OP|PB)$")
        set(FRANK_CONSOLE none CACHE STRING "Console: usb, uart or none")
    elseif(FRANK_BOARD MATCHES "^(NA|NB|TW|OL)$")
        set(FRANK_CONSOLE uart CACHE STRING "Console: usb, uart or none")
    endif()
endif()
if(NOT DEFINED FRANK_USB_HOST AND FRANK_BOARD MATCHES "^(M1|M2|OP|PB|NA|NB|TW|OL)$")
    if(FRANK_CONSOLE STREQUAL "usb")
        set(FRANK_USB_HOST none CACHE STRING "USB host: native, pio or none")
    else()
        set(FRANK_USB_HOST native CACHE STRING "USB host: native, pio or none")
    endif()
endif()
if(NOT FRANK_SDK)
    set(FRANK_SDK ${CMAKE_CURRENT_LIST_DIR}/frank-sdk)
endif()
include(${FRANK_SDK}/cmake/board.cmake)

# The video output (frank-sdk FRANK_VIDEO_OUT): HDMI everywhere, VGA on M1, M2,
# OP and PB, composite on M2, the one-pin colour composite (cvbs, NTSC on
# GPIO30) on PB: the menus are halved onto its 320x240 (src/display.c).
set(FRANK_VIDEO_OUT "hdmi" CACHE STRING "Video output: hdmi, vga, composite or cvbs")
if(FRANK_VIDEO_OUT STREQUAL "cvbs" AND NOT FRANK_BOARD STREQUAL "PB")
    message(FATAL_ERROR "frank-build: the one-pin composite (cvbs) is on PB")
endif()
if(FRANK_VIDEO_OUT STREQUAL "vga" AND NOT FRANK_BOARD MATCHES "^(M1|M2|OP|PB)$")
    message(FATAL_ERROR "frank-build: VGA is on M1, M2, OP and PB")
endif()
if(FRANK_VIDEO_OUT STREQUAL "composite" AND NOT FRANK_BOARD STREQUAL "M2")
    message(FATAL_ERROR "frank-build: composite is on M2")
endif()
# the menus are 640x480: murm (plain DVI over PIO) has none; the HDMI image
# is plain DVI already while the sound is not on HDMI
if(FRANK_HDMI_BACKEND STREQUAL "murm")
    message(FATAL_ERROR "frank-build: no murm images: its DVI has no 640x480 for the menus")
endif()

# Clocks (frank-idtech1's): the image starts at the safe 252 / 66 / 66 MHz
# (CPU / PSRAM / flash); the settings' clocks (504 / 126 / 126 by default,
# src/clocks.c) are put to work at boot, and a start that hangs with them, or
# whose PSRAM fails a test, comes back at the safe ones. Composite runs at
# 504 only (frank-sdk docs/gotchas/composite-504-only), the one-pin
# composite at a multiple of its sample rate (501 by default): fixed.
# Every 640x480 output needs clk_sys a multiple of 126 MHz.
if(FRANK_VIDEO_OUT STREQUAL "composite")
    set(BUILD_CPU_MHZ 504)
    set(BUILD_CPU_FIXED 1)
elseif(FRANK_VIDEO_OUT STREQUAL "cvbs")
    # 315 exact; 444 and 501 within 1.1 kHz on the subcarrier (frank-sdk cvbs.c)
    set(BUILD_CVBS_MHZ 501 CACHE STRING "The one-pin composite's clock: 315, 444 or 501")
    set(BUILD_CPU_MHZ ${BUILD_CVBS_MHZ})
    set(FRANK_CPU_MHZ ${BUILD_CPU_MHZ})   # frank-sdk's, which takes 315 unless told
    set(BUILD_CPU_FIXED 1)
else()
    set(BUILD_CPU_MHZ 252)
    set(BUILD_CPU_FIXED 0)
endif()
set(BUILD_MHZ "" CACHE STRING "Bench: this clock to start at instead of the safe one")
if(BUILD_MHZ)
    set(BUILD_CPU_MHZ ${BUILD_MHZ})
endif()
if(BUILD_CPU_MHZ GREATER_EQUAL 500)
    set(BUILD_VREG VREG_VOLTAGE_1_65)
elseif(BUILD_CPU_MHZ GREATER_EQUAL 378)
    set(BUILD_VREG VREG_VOLTAGE_1_50)
elseif(BUILD_CPU_MHZ GREATER 252)
    set(BUILD_VREG VREG_VOLTAGE_1_30)
else()
    set(BUILD_VREG VREG_VOLTAGE_1_10)
endif()
# the image's name: <board>_frank-build_<output>.uf2 (vgapio: VGA on PIO)
set(BUILD_OUT_NAME ${FRANK_VIDEO_OUT})
if(FRANK_VIDEO_OUT STREQUAL "vga" AND FRANK_VGA_BACKEND STREQUAL "pio")
    set(BUILD_OUT_NAME vgapio)
endif()
set(BUILD_IMAGE frank-build_${BUILD_OUT_NAME})
message(STATUS "frank-build: ${FRANK_BOARD}, ${FRANK_VIDEO_OUT}, ${BUILD_CPU_MHZ} MHz, console ${FRANK_CONSOLE}, games ${FRANK_BUILD_GAMES}")
include(${FRANK_SDK_DIR}/pico_sdk_import.cmake)

project(frank-build C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

add_subdirectory(${FRANK_SDK_DIR} frank-sdk)

# version.txt holds "MAJOR MINOR" (release.sh writes it): "1 1" is 1.01
file(READ ${CMAKE_CURRENT_LIST_DIR}/version.txt FRANK_VERSION_RAW)
string(STRIP "${FRANK_VERSION_RAW}" FRANK_VERSION_RAW)
string(REGEX REPLACE "[ \t]+" ";" FRANK_VERSION_PARTS "${FRANK_VERSION_RAW}")
list(GET FRANK_VERSION_PARTS 0 FRANK_VERSION_MAJOR)
list(GET FRANK_VERSION_PARTS 1 FRANK_VERSION_MINOR)
math(EXPR FRANK_VERSION_MINOR "${FRANK_VERSION_MINOR}")
if(FRANK_VERSION_MINOR LESS 10)
    set(FRANK_VERSION "${FRANK_VERSION_MAJOR}.0${FRANK_VERSION_MINOR}")
else()
    set(FRANK_VERSION "${FRANK_VERSION_MAJOR}.${FRANK_VERSION_MINOR}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/version.txt)

# what the games and the board code share
set(FRANK_DEFINITIONS
    PICO_MALLOC_PANIC=0    # the games' resource caches purge when malloc fails
    FRANK_SRAM_SMALL=0     # every allocation in PSRAM: the SRAM is the renderer's
    FRANK_CPU_MHZ=${BUILD_CPU_MHZ} FRANK_VREG=${BUILD_VREG} BUILD_CPU_FIXED=${BUILD_CPU_FIXED}
    FRANK_PSRAM_MHZ=66 FRANK_FLASH_MHZ=66)   # the safe start (src/clocks.c)

# the games
include(${CMAKE_CURRENT_LIST_DIR}/cmake/game.cmake)
set(_games_h "/* frank-build: the games in this build (CMakeLists.txt) */\n")
foreach(_g ${FRANK_BUILD_GAMES})
    include(${CMAKE_CURRENT_LIST_DIR}/games/${_g}/game.cmake)
    string(TOUPPER ${_g} _G)
    string(APPEND _games_h "#define FRANK_HAS_${_G} 1\n")
endforeach()
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/gen/games_enabled.h.tmp "${_games_h}")
file(COPY_FILE ${CMAKE_CURRENT_BINARY_DIR}/gen/games_enabled.h.tmp ${CMAKE_CURRENT_BINARY_DIR}/gen/games_enabled.h ONLY_IF_DIFFERENT)
get_property(_game_libs GLOBAL PROPERTY FRANK_BUILD_GAME_LIBS)
get_property(_game_ld GLOBAL PROPERTY FRANK_BUILD_GAMES)

# The sound ring (frank-sdk, frames, a power of two): 82 ms at 49.7 kHz. The
# Next's SDIO driver runs from SRAM, the Fruit Jam's too, and PIO-USB, VGA
# and composite take SRAM of their own: half there, 41 ms (core 1 mixes all
# the time, so it stays full).
if(FRANK_BOARD MATCHES "^(NA|NB|AF)$" OR NOT FRANK_VIDEO_OUT STREQUAL "hdmi" OR FRANK_USB_HOST STREQUAL "pio")
    set(BUILD_AUDIO_RING 2048)
else()
    set(BUILD_AUDIO_RING 4096)
endif()

file(GLOB UI_SOURCES ${CMAKE_CURRENT_LIST_DIR}/src/ui/*.c)
# the games' box covers (tools/mkcovers.py from assets/covers)
file(GLOB _covers ${CMAKE_CURRENT_LIST_DIR}/assets/covers/*)
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/gen/covers_data.c
    COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/tools/mkcovers.py ${CMAKE_CURRENT_LIST_DIR}/assets/covers ${CMAKE_CURRENT_BINARY_DIR}/gen/covers_data.c
    DEPENDS ${CMAKE_CURRENT_LIST_DIR}/tools/mkcovers.py ${_covers}
    COMMENT "The box covers")
add_executable(frank-build
    src/main.c
    src/console.c
    src/display.c
    src/shell.c
    src/settings.c
    src/font6x8.c
    src/sys_fatfs.c
    src/game_mem.c
    src/game_heap.c
    src/clocks.c
    src/games.c
    src/titles.c
    ${CMAKE_CURRENT_BINARY_DIR}/gen/covers_data.c
    src/bld_ui.c
    src/ui_hal_pico.c
    ${UI_SOURCES})
target_include_directories(frank-build PRIVATE src src/ui src/ui/fonts src/sysinc ${CMAKE_CURRENT_BINARY_DIR}/gen)
target_compile_definitions(frank-build PRIVATE ${FRANK_DEFINITIONS}
    FRANK_BUILD_VERSION="${FRANK_VERSION}" FRANK_BOARD_NAME="${FRANK_BOARD_NAME}" FRANK_BOARD_ID="${FRANK_BOARD}"
    PICO_ON_DEVICE=1
    PICO_HEAP_SIZE=0       # no 2 KB .heap reserved in SRAM (the heap is PSRAM's)
    # the microSD over SPI: clk_peri 126 MHz / 4 = 31.5 MHz, as the games' own
    # driver ran it (frank-sdk's default, 30, gives 21 MHz)
    SDCARD_CLK_FAST_MHZ=40
    # sound: MultiVoc mixes on core 1 a division at a time into one ring
    # (I2S or HDMI, the same memory)
    FRANK_AUDIO_RING=${BUILD_AUDIO_RING}
    FRANK_HDMI_AUDIO_RING=${BUILD_AUDIO_RING}
    # core 1: the video interrupt, the mixer (MultiVoc, the MIDI sequencer,
    # AL_MIDI, emu8950): 748 bytes used at most (frank-sdk's "~C core1~")
    FRANK_CORE1_STACK=3072
    # frank-sdk's console line ("~C ...~"), twice: 1 KB each by default
    FRANK_CONSOLE_LINE=256)
target_compile_options(frank-build PRIVATE -O2 -Wall -Wno-unused-parameter -Wno-unused-function)
# the menus' drawing at -O2 too (frank-idtech1 builds them -Ofast)
target_link_libraries(frank-build ${_game_libs}
    pico_stdlib pico_multicore hardware_dma hardware_pio hardware_sync hardware_clocks
    frank_video frank_audio frank_storage frank_input)
target_link_options(frank-build PRIVATE -Wl,--gc-sections
    # the running game's heap (src/game_heap.c)
    -Wl,--wrap=_malloc_r -Wl,--wrap=_free_r -Wl,--wrap=_realloc_r -Wl,--wrap=_calloc_r
    -Wl,--wrap=_memalign_r -Wl,--wrap=_malloc_usable_size_r
    # a game quits to the list: no atexit handlers (src/main.c)
    -Wl,--wrap=exit -Wl,--wrap=__cxa_atexit)
frank_firmware(frank-build NAME ${BUILD_IMAGE})

# The memory map: ld/memmap_build.ld.in with every game's lists
# (tools/gen_memmap.py), the games' libraries in overlays
set(BUILD_LD ${CMAKE_CURRENT_BINARY_DIR}/memmap_build.ld)
file(GLOB _ld_frags ${CMAKE_CURRENT_LIST_DIR}/games/*/ld/*)
# the Fruit Jam: PIO-USB, the USB console and SDIO together leave no SRAM
# for the SDIO driver's code, which runs from flash there
set(_ld_opts)
if(FRANK_BOARD STREQUAL "AF")
    set(_ld_opts --sdio-in-flash)
endif()
add_custom_command(OUTPUT ${BUILD_LD}
    COMMAND python3 ${CMAKE_CURRENT_LIST_DIR}/tools/gen_memmap.py ${_ld_opts} ${CMAKE_CURRENT_LIST_DIR}/ld/memmap_build.ld.in ${BUILD_LD} ${_game_ld}
    DEPENDS ${CMAKE_CURRENT_LIST_DIR}/ld/memmap_build.ld.in ${CMAKE_CURRENT_LIST_DIR}/tools/gen_memmap.py ${_ld_frags}
    COMMENT "The memory map")
add_custom_target(frank_build_ld DEPENDS ${BUILD_LD})
add_dependencies(frank-build frank_build_ld)
pico_set_linker_script(frank-build ${BUILD_LD})
set_property(TARGET frank-build APPEND PROPERTY LINK_DEPENDS ${BUILD_LD})
