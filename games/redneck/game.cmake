# frank-build — Redneck Rampage: Rednukem (NBlood's source/rr, EDuke32-based)
# on JFBuild through frank-redneck's compat layer, with frank-redneck's board
# glue (glue/). frank-redneck's rr.cmake.
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
set(RR ${CMAKE_CURRENT_LIST_DIR}/rednukem)
set(G ${CMAKE_CURRENT_LIST_DIR}/glue)

set(_engine a-c.c asmprot.c baselayer.c cache1d.c compat.c crc32.c
    defs.c engine.c kplib.c mmulti_null.c osd.c pragmas.c scriptfile.c
    textfont.c smalltextfont.c talltextfont.c)
list(TRANSFORM _engine PREPEND ${RR}/jfbuild/src/)
file(GLOB _game ${RR}/src/*.cpp)
list(REMOVE_ITEM _game ${RR}/src/osdcmds.cpp)
set(_mact util_lib.c file_lib.c control.c keyboard.c mouse.c mathutil.c
    scriplib.c animlib.c)
list(TRANSFORM _mact PREPEND ${RR}/jfmact/)
set(_audio drivers.c fx_man.c cd.c multivoc.c mix.c mixst.c pitch.c
    music.c midi.c driver_nosound.c asssys.c)
list(TRANSFORM _audio PREPEND ${RR}/jfaudiolib/src/)

frank_build_game(redneck
    SOURCES ${_engine} ${_game} ${_mact} ${_audio}
        ${G}/frlayer.c ${G}/driver_frank.c ${G}/cd_music.c ${G}/settings_game.cpp ${G}/version.c
    INCLUDES ${RR}/jfbuild/include ${RR}/jfmact ${RR}/jfaudiolib/include
        ${RR}/jfbuild/src ${RR}/jfaudiolib/src
    DEFINES NB_SMALL NETCODE_DISABLE NO_GCC_BUILTINS
        USE_POLYMOST=0 USE_OPENGL=0 USE_ASM=0 FRANK_BOARD=1 HAVE_FRANK=1
        FRANK_REDNECK ENGINE_EDUKE32_V7 FRANK_HLINE_CHECK
        FRANK_RSPLIT                 # core 1 draws the spans (a-c.c)
        FRANK_CACHE_BYTES=4456448    # the engine cache: tiles and sounds (4.25 MB)
    OPTIONS -O2 -fno-strict-aliasing -funsigned-char
        -U__INT32_TYPE__ "-D__INT32_TYPE__=int" -U__UINT32_TYPE__ "-D__UINT32_TYPE__=unsigned int"
        -U__INT_LEAST32_TYPE__ "-D__INT_LEAST32_TYPE__=int" -U__UINT_LEAST32_TYPE__ "-D__UINT_LEAST32_TYPE__=unsigned int"
        -Wno-char-subscripts -Wno-unused -Wno-sign-compare -Wno-implicit-fallthrough
        -Wno-parentheses -Wno-missing-braces
        $<$<COMPILE_LANGUAGE:C>:-Wno-pointer-sign>)
set_source_files_properties(${_game} ${G}/settings_game.cpp PROPERTIES COMPILE_OPTIONS
    "-std=gnu++14;-fno-exceptions;-fno-rtti;-fno-threadsafe-statics;-include;compat.h;-iquote;${RR}/src/stubs;-I${RR}/src;-w")
set_source_files_properties(${RR}/jfbuild/src/a-c.c PROPERTIES COMPILE_OPTIONS "-O3;-funroll-loops")
set_source_files_properties(${RR}/jfbuild/src/engine.c PROPERTIES COMPILE_OPTIONS "-O3")
