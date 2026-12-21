# frank-build — Duke Nukem 3D (and NAM): BSzili's jfduke3d (amiga branch) on
# frank-blood's jfbuild (classic renderer), jfmact and jfaudiolib, with
# frank-duke3d's board glue (glue/). frank-duke3d's duke.cmake.
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
set(D ${CMAKE_CURRENT_LIST_DIR}/jfduke3d)
set(G ${CMAKE_CURRENT_LIST_DIR}/glue)

set(_engine a-c.c asmprot.c baselayer.c cache1d.c compat.c crc32.c
    defs.c engine.c kplib.c mmulti_null.c osd.c pragmas.c scriptfile.c
    textfont.c smalltextfont.c talltextfont.c)
list(TRANSFORM _engine PREPEND ${D}/jfbuild/src/)
# the game: jfduke3d's Makefile GAMEOBJS (single player)
set(_game game actors gamedef global menues player premap sector rts
    config osdfuncs osdcmds grpscan sounds frank_duke)
list(TRANSFORM _game PREPEND ${D}/src/)
list(TRANSFORM _game APPEND .c)
set(_mact util_lib.c file_lib.c control.c keyboard.c mouse.c mathutil.c
    scriplib.c animlib.c)
list(TRANSFORM _mact PREPEND ${D}/jfmact/)
set(_audio drivers.c fx_man.c cd.c multivoc.c mix.c mixst.c pitch.c
    music.c midi.c driver_nosound.c asssys.c)
list(TRANSFORM _audio PREPEND ${D}/jfaudiolib/src/)

frank_build_game(duke3d
    SOURCES ${_engine} ${_game} ${_mact} ${_audio}
        ${G}/frlayer.c ${G}/settings_game.c ${G}/driver_frank.c ${G}/version.c
    INCLUDES ${D}/jfbuild/include ${D}/jfmact ${D}/jfaudiolib/include
        ${D}/src ${D}/jfbuild/src ${D}/jfaudiolib/src
    DEFINES NB_SMALL NETCODE_DISABLE NO_GCC_BUILTINS
        USE_POLYMOST=0 USE_OPENGL=0 USE_ASM=0 FRANK_BOARD=1 HAVE_FRANK=1
        FRANK_CACHE_BYTES=4194304    # the engine cache: tiles and sounds
    # The game passes int32_t* where it wants int* (int32_t is long on
    # arm-none-eabi, int on the hosts it was written on): same size, so make it int.
    OPTIONS -O2 -fno-strict-aliasing -funsigned-char
        -U__INT32_TYPE__ "-D__INT32_TYPE__=int" -U__UINT32_TYPE__ "-D__UINT32_TYPE__=unsigned int"
        -U__INT_LEAST32_TYPE__ "-D__INT_LEAST32_TYPE__=int" -U__UINT_LEAST32_TYPE__ "-D__UINT_LEAST32_TYPE__=unsigned int"
        -Wno-char-subscripts -Wno-unused -Wno-sign-compare -Wno-implicit-fallthrough
        -Wno-pointer-sign -Wno-parentheses -Wno-missing-braces
    OPL_INCLUDES ${D}/jfaudiolib/src)
# the renderer's span loops (a-c.c) unrolled: they are 40% of a frame
set_source_files_properties(${D}/jfbuild/src/a-c.c PROPERTIES COMPILE_OPTIONS "-O3;-funroll-loops")
