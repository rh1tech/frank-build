# frank-build — a game's library (games/<id>/game.cmake calls this).
#
#   frank_build_game(<id> SOURCES ... [INCLUDES ...] [DEFINES ...]
#                    [OPTIONS ...] [SRAM_FILES x.c.o ...] [OPL_INCLUDES ...])
#
# The library is built with the SDK's and frank-sdk's headers and
# definitions but none of their code (the firmware has that once), then
# every symbol it defines is renamed <id>__<name> (tools/ns_lib.sh): the
# games' engines are copies of each other's. The firmware links the renamed
# library (game_<id>_ns) and reaches the game through <id>__GAME_API.
# Its memory map is games/<id>/ld/ (tools/gen_memmap.py); SRAM_FILES are the
# files whose data stays in SRAM (what the game's port had outside its game
# library: the OPL music on core 1, ...). OPL_INCLUDES: the game has OPL
# music (games/<id>/glue/opl_frank.c on the Apogee AL_MIDI and emu8950),
# built apart (its headers clash with jfaudiolib's) into the same library.
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later

function(frank_build_game id)
    cmake_parse_arguments(G "" "" "SOURCES;INCLUDES;DEFINES;OPTIONS;SRAM_FILES;OPL_INCLUDES" ${ARGN})
    set(lib game_${id})
    set(_opl)
    if(G_OPL_INCLUDES)
        add_library(opl_${id} OBJECT ${FRANK_OPL_SOURCES} ${CMAKE_SOURCE_DIR}/games/${id}/glue/opl_frank.c)
        target_include_directories(opl_${id} PRIVATE
            ${CMAKE_SOURCE_DIR}/third_party/apogee_opl ${CMAKE_SOURCE_DIR}/third_party/emu8950
            ${G_OPL_INCLUDES} ${CMAKE_SOURCE_DIR}/games/${id}/glue
            $<TARGET_PROPERTY:pico_stdlib,INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(opl_${id} PRIVATE ${FRANK_OPL_DEFINES}
            $<TARGET_PROPERTY:pico_stdlib,INTERFACE_COMPILE_DEFINITIONS>)
        target_compile_options(opl_${id} PRIVATE -O2 -ffunction-sections -fdata-sections -Wno-unused -Wno-sign-compare)
        set(_opl $<TARGET_OBJECTS:opl_${id}>)
        list(APPEND G_SRAM_FILES ${FRANK_OPL_SRAM_FILES})
    endif()
    add_library(${lib} STATIC ${G_SOURCES} ${_opl} ${CMAKE_SOURCE_DIR}/games/${id}/glue/game_api.c)
    target_include_directories(${lib} PRIVATE ${G_INCLUDES}
        ${CMAKE_SOURCE_DIR}/games/${id}/glue ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/sysinc)
    foreach(_l pico_stdlib pico_multicore hardware_dma hardware_pio hardware_sync
               frank_platform frank_audio frank_video frank_input frank_storage)
        target_include_directories(${lib} PRIVATE $<TARGET_PROPERTY:${_l},INTERFACE_INCLUDE_DIRECTORIES>)
        target_compile_definitions(${lib} PRIVATE $<TARGET_PROPERTY:${_l},INTERFACE_COMPILE_DEFINITIONS>)
    endforeach()
    target_compile_definitions(${lib} PRIVATE ${G_DEFINES} ${FRANK_DEFINITIONS}
        FRANK_GAME_ID="${id}" FRANK_BOARD_ID="${FRANK_BOARD}" FRANK_BOARD_NAME="${FRANK_BOARD_NAME}")
    target_compile_options(${lib} PRIVATE -ffunction-sections -fdata-sections ${G_OPTIONS})

    set(ns ${CMAKE_CURRENT_BINARY_DIR}/libgame_${id}_ns.a)
    add_custom_command(OUTPUT ${ns}
        COMMAND sh ${CMAKE_SOURCE_DIR}/tools/ns_lib.sh ${CMAKE_OBJCOPY} ${CMAKE_NM} ${id}__ $<TARGET_FILE:${lib}> ${ns}
        DEPENDS ${lib} ${CMAKE_SOURCE_DIR}/tools/ns_lib.sh
        COMMENT "Renaming the symbols of ${id}")
    add_custom_target(${lib}_ns_file DEPENDS ${ns})
    add_library(${lib}_ns STATIC IMPORTED GLOBAL)
    set_target_properties(${lib}_ns PROPERTIES IMPORTED_LOCATION ${ns})
    add_dependencies(${lib}_ns ${lib}_ns_file)

    string(REPLACE ";" "," _sram "${G_SRAM_FILES}")
    set_property(GLOBAL APPEND PROPERTY FRANK_BUILD_GAMES
        "${id}:libgame_${id}_ns.a:${CMAKE_SOURCE_DIR}/games/${id}/ld:${_sram}")
    set_property(GLOBAL APPEND PROPERTY FRANK_BUILD_GAME_LIBS ${lib}_ns)
    set_property(GLOBAL APPEND PROPERTY FRANK_BUILD_GAME_IDS ${id})
endfunction()

# The OPL music of the Apogee games (Duke, SW, Blood): AL_MIDI and its GM
# timbre bank on emu8950, from each game's opl_frank.c
set(FRANK_OPL_SOURCES
    ${CMAKE_SOURCE_DIR}/third_party/apogee_opl/al_midi.c
    ${CMAKE_SOURCE_DIR}/third_party/apogee_opl/ll_man.c
    ${CMAKE_SOURCE_DIR}/third_party/apogee_opl/gmtimbre.c
    ${CMAKE_SOURCE_DIR}/third_party/emu8950/emu8950.c)
set(FRANK_OPL_SRAM_FILES al_midi.c.o ll_man.c.o gmtimbre.c.o emu8950.c.o opl_frank.c.o)
set(FRANK_OPL_DEFINES USE_EMU8950_OPL=1 EMU8950_STATIC_INSTANCE=1 EMU8950_NO_TIMER=1 EMU8950_NO_RATECONV=1
    EMU8950_SLOT_RENDER=0)
# FRANK Z0 and the Fruit Jam (PIO-USB, the USB console, PIO HDMI or SDIO): no
# SRAM for emu8950's 8 KB wave table map; the waves from its log-sine table
if(FRANK_BOARD MATCHES "^(AF|FZ)$")
    list(APPEND FRANK_OPL_DEFINES EMU8950_NO_WAVE_TABLE_MAP=1)
endif()
