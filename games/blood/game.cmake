# frank-build — Blood: nblood-amiga (NBlood for the Amiga) with its jfbuild,
# jfmact, jfaudiolib and libsmacker, and frank-blood's board glue (glue/).
# frank-blood's blood.cmake.
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
set(NB ${CMAKE_CURRENT_LIST_DIR}/nblood-amiga)
set(G ${CMAKE_CURRENT_LIST_DIR}/glue)

set(_engine a-c.c asmprot.c baselayer.c cache1d.c compat.c crc32.c
    defs.c engine.c kplib.c mmulti_null.c osd.c pragmas.c scriptfile.c
    textfont.c smalltextfont.c talltextfont.c)
list(TRANSFORM _engine PREPEND ${NB}/jfbuild/src/)
set(_game actor ai aibat aibeast aiboneel aiburn aicaleb aicerber
    aicult aigarg aighost aigilbst aihand aihound aiinnoc aipod airat aispid
    aitchern aizomba aizombf asound blood callback choke common compat config
    controls credits db demo dude endgame eventq fire fx gamemenu gameutil
    getopt gfx gib globals gui inifile iob levels loadsave map2d menu messages
    mirrors misc network osdcmd palette player qav qheap replace resource
    screen sectorfx seq sfx sound tile trig triggers view warp weapon)
list(TRANSFORM _game PREPEND ${NB}/src/)
list(TRANSFORM _game APPEND .cpp)
set(_mact control.c file_lib.c keyboard.c mouse.c scriplib.c util_lib.c)
list(TRANSFORM _mact PREPEND ${NB}/jfmact/)
set(_audio drivers.c fx_man.c cd.c multivoc.c mix.c mixst.c pitch.c
    music.c midi.c driver_nosound.c asssys.c)
list(TRANSFORM _audio PREPEND ${NB}/jfaudiolib/src/)

frank_build_game(blood
    SOURCES ${_engine} ${_game} ${_mact} ${_audio} ${NB}/libsmacker/smacker.c
        ${G}/frlayer.c ${G}/settings_game.cpp ${G}/driver_frank.c ${G}/version.c
        ${G}/sound_arena.c ${G}/sram_pool.c
    INCLUDES ${NB}/jfbuild/include ${NB}/jfmact ${NB}/jfaudiolib/include ${NB}/libsmacker
        ${NB}/src ${NB}/jfbuild/src ${NB}/jfaudiolib/src
    DEFINES NB_SMALL NETCODE_DISABLE ENGINE_19960925 ASS_REVERSESTEREO NO_GCC_BUILTINS
        USE_POLYMOST=0 USE_OPENGL=0 USE_ASM=0 FRANK_BOARD=1 HAVE_FRANK=1
    OPTIONS -O2 -fno-strict-aliasing -funsigned-char
        -U__INT32_TYPE__ "-D__INT32_TYPE__=int" -U__UINT32_TYPE__ "-D__UINT32_TYPE__=unsigned int"
        -U__INT_LEAST32_TYPE__ "-D__INT_LEAST32_TYPE__=int" -U__UINT_LEAST32_TYPE__ "-D__UINT_LEAST32_TYPE__=unsigned int"
        $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++14>
        -Wno-write-strings -Wno-char-subscripts -Wno-unused -Wno-sign-compare
        -Wno-implicit-fallthrough
        $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti -Wno-narrowing>
    SRAM_FILES sound_arena.c.o sram_pool.c.o    # were the board's
    OPL_INCLUDES ${NB}/jfaudiolib/src)
