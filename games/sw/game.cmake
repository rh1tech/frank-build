# frank-build — Shadow Warrior: jfsw (amiga branch) on frank-blood's jfbuild,
# jfmact and jfaudiolib, with frank-shadowwarrior's board glue (glue/).
# frank-shadowwarrior's sw.cmake.
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
set(S ${CMAKE_CURRENT_LIST_DIR}/jfsw)
set(G ${CMAKE_CURRENT_LIST_DIR}/glue)

set(_engine a-c.c asmprot.c baselayer.c cache1d.c compat.c crc32.c
    defs.c engine.c kplib.c mmulti_null.c osd.c pragmas.c scriptfile.c
    textfont.c smalltextfont.c talltextfont.c)
list(TRANSFORM _engine PREPEND ${S}/jfbuild/src/)
set(_game actor ai anim border break bunny cache cheats colormap config
    console coolg coolie copysect demo draw eel game girlninj goro grpscan
    hornet interp interpsh inv jplayer jsector jweapon lava light mclip menus
    miscactr morph net ninja panel player predict quake ripper ripper2 rooms
    rotator rts save scrip2 sector serp setup skel skull slidor sounds spike
    sprite sumo swconfig sync text track vator vis wallmove warp weapon zilla
    zombie saveable frank_sw)
list(TRANSFORM _game PREPEND ${S}/src/)
list(TRANSFORM _game APPEND .c)
set(_mact util_lib.c file_lib.c control.c keyboard.c mouse.c mathutil.c
    scriplib.c animlib.c)
list(TRANSFORM _mact PREPEND ${S}/jfmact/)
set(_audio drivers.c fx_man.c cd.c multivoc.c mix.c mixst.c pitch.c
    music.c midi.c driver_nosound.c asssys.c)
list(TRANSFORM _audio PREPEND ${S}/jfaudiolib/src/)

frank_build_game(sw
    SOURCES ${_engine} ${_game} ${_mact} ${_audio}
        ${G}/frlayer.c ${G}/settings_game.c ${G}/driver_frank.c ${G}/version.c ${G}/sound_arena.c
    INCLUDES ${S}/jfbuild/include ${S}/jfmact ${S}/jfaudiolib/include
        ${S}/src ${S}/jfbuild/src ${S}/jfaudiolib/src
    DEFINES NB_SMALL NETCODE_DISABLE NO_GCC_BUILTINS
        USE_POLYMOST=0 USE_OPENGL=0 USE_ASM=0 FRANK_BOARD=1 HAVE_FRANK=1
        FRANK_CACHE_BYTES=4194304    # the engine cache: tiles and sounds
    OPTIONS -O2 -fno-strict-aliasing -funsigned-char
        -U__INT32_TYPE__ "-D__INT32_TYPE__=int" -U__UINT32_TYPE__ "-D__UINT32_TYPE__=unsigned int"
        -U__INT_LEAST32_TYPE__ "-D__INT_LEAST32_TYPE__=int" -U__UINT_LEAST32_TYPE__ "-D__UINT_LEAST32_TYPE__=unsigned int"
        -Wno-char-subscripts -Wno-unused -Wno-sign-compare -Wno-implicit-fallthrough
        -Wno-pointer-sign -Wno-parentheses -Wno-missing-braces
    SRAM_FILES sound_arena.c.o    # was the board's
    OPL_INCLUDES ${S}/jfaudiolib/src)
