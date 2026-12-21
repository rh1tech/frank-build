#!/usr/bin/env python3
# frank-build — the build's linker script: ld/memmap_build.ld.in with every
# game's lists (games/<game>/ld/, tools/split_memmap.py's) put in, each
# game's library in its own overlay of the game block (SRAM) and of the
# games' PSRAM.
#
#   tools/gen_memmap.py TEMPLATE OUT GAME:LIBFILE:LDDIR:SRAMFILES [...]
#
# GAME names the sections and symbols (__duke3d_ram_start__ ...), LIBFILE
# is the game's library as the linker sees it (libgame_duke3d_ns.a), LDDIR
# its fragments, SRAMFILES the files (comma-separated, .c.o names) whose
# .data and .bss stay in SRAM: what the port had outside its game library
# (the OPL music on core 1, the sound arena's bookkeeping).
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
import os
import sys


# the menus' files: nothing of the scanout reads their data, which goes to PSRAM
UI_FILES = ["*src/ui/*.c.o", "*bld_ui.c.o", "*titles.c.o", "*shell.c.o"]


def frag(path, lib):
    lines = [l for l in open(path).read().splitlines() if l.strip() and not l.strip().startswith("/*")]
    return "\n".join(l.replace("@LIB@", lib) for l in lines)


def main():
    args = sys.argv[1:]
    # --sdio-in-flash: the microSD's SDIO driver runs from flash (the Fruit
    # Jam: PIO-USB, the USB console and SDIO leave no SRAM for it)
    sdio_in_flash = "--sdio-in-flash" in args
    args = [a for a in args if a != "--sdio-in-flash"]
    template, out = args[:2]
    games = [a.split(":") for a in args[2:]]
    cold, hot_text, hot_ro, libs, init, sram, psram, ends, pends, asserts = ([] for _ in range(10))
    for name, lib, lddir, sramfiles in games:
        files = dict(l.split(":", 1) for l in open(os.path.join(lddir, "files.txt")).read().splitlines()
                     if l and not l.startswith("#"))
        ht = [p.replace("@LIB@", lib) for p in files["hot_text"].split()]
        hr = [p.replace("@LIB@", lib) for p in files["hot_rodata"].split()]
        data_all = files["data_in_sram"].strip() == "all"
        stack_kb = int(files["stack_kb"])
        sf = ["*%s:%s" % (lib, f) for f in sramfiles.split(",") if f]
        L = "*%s:" % lib
        libs.append(L)
        cold.append(frag(os.path.join(lddir, "flash_cold.ld"), lib))
        hot_text += ht
        hot_ro += hr
        init.append("""    .{n}_init : {{
        . = ALIGN(4);
        __{n}_preinit_start__ = .;
        KEEP({L}*(SORT(.preinit_array.*)))
        KEEP({L}*(.preinit_array))
        __{n}_preinit_end__ = .;
        __{n}_init_start__ = .;
        KEEP({L}*(SORT(.init_array.*)))
        KEEP({L}*(.init_array))
        __{n}_init_end__ = .;
    }} > FLASH""".format(n=name, L=L))
        data_lines = ("        %s*(.data .data.* .sdata .sdata.*)" % L) if data_all else frag(
            os.path.join(lddir, "sram_data.ld"), lib)
        sf_data = "\n".join("        %s(.data .data.* .sdata .sdata.*)" % f for f in sf)
        sf_bss = "\n".join("        %s(.bss .bss.* COMMON)" % f for f in sf)
        sram.append("""    /* {n}: its SRAM code and data, loaded from the flash when it starts */
    .{n}_ram __game_area__ : {{
        __{n}_ram_start__ = .;
        {L}*(.time_critical*)
{ht}
        . = ALIGN(4);
{hr}
        . = ALIGN(4);
{data}
{sfd}
        . = ALIGN(8);
        __{n}_ram_end__ = .;
    }} AT> FLASH
    __{n}_ram_load__ = LOADADDR(.{n}_ram);
    .{n}_bss ADDR(.{n}_ram) + SIZEOF(.{n}_ram) (NOLOAD) : {{
        __{n}_bss_start__ = .;
{bss}
{sfb}
        {L}*(.sram_bss*)
        . = ALIGN(8);
        __{n}_bss_end__ = .;
    }}""".format(n=name, L=L, ht="\n".join("        %s(.text*)" % p for p in ht),
                 hr="\n".join("        %s(.rodata*)" % p for p in hr), data=data_lines, sfd=sf_data,
                 bss=frag(os.path.join(lddir, "sram_bss.ld"), lib), sfb=sf_bss))
        pdata = "" if data_all else "        %s*(.data .data.* .sdata .sdata.*)\n" % L
        psram.append("""    /* {n}: its data in PSRAM (loaded from the flash) and .bss */
    .{n}_pdata __psram_game_start__ : {{
        __{n}_pdata_start__ = .;
{pd}        {L}*(.psram_data*)
        . = ALIGN(8);
        __{n}_pdata_end__ = .;
    }} AT> FLASH
    __{n}_pdata_load__ = LOADADDR(.{n}_pdata);
    .{n}_pbss ADDR(.{n}_pdata) + SIZEOF(.{n}_pdata) (NOLOAD) : {{
        __{n}_pbss_start__ = .;
        {L}*(.bss .bss.* COMMON)
        {L}*(.psram_bss*)
        . = ALIGN(8);
        __{n}_pbss_end__ = .;
    }}""".format(n=name, L=L, pd=pdata))
        ends.append("__%s_bss_end__" % name)
        pends.append("__%s_pbss_end__" % name)
        asserts.append('    ASSERT(__{n}_bss_end__ + {x} * 1024 <= ORIGIN(STACK_RAM), "frank-build: {n} does not fit in the SRAM (with its stack)")'
                       .format(n=name, x=max(0, stack_kb - 20)))

    def maxof(names):
        e = names[0]
        for n in names[1:]:
            e = "MAX(%s, %s)" % (e, n)
        return e

    s = open(template).read()
    for k, v in {
        "@FLASH_COLD@": "\n".join(cold),
        "@HOT_TEXT@": " ".join(hot_text),
        "@HOT_RODATA@": " ".join(hot_ro),
        "@GAME_LIBS@": " ".join(libs),
        "@GAME_INIT@": "\n".join(init),
        "@GAME_SRAM@": "\n\n".join(sram),
        "@GAME_SRAM_END@": maxof(ends),
        "@GAME_PSRAM@": "\n\n".join(psram),
        "@GAME_PSRAM_END@": maxof(pends),
        "@GAME_ASSERTS@": "\n".join(asserts),
        # the menus' files: their data in PSRAM
        "@UI_FILES@": " ".join(UI_FILES),
        "@UI_PSRAM_DATA@": "\n".join("        %s(.data .data.* .sdata .sdata.*)" % f for f in UI_FILES),
        "@UI_PSRAM_BSS@": "\n".join("        %s(.bss .bss.* COMMON .sbss*)" % f for f in UI_FILES),
    }.items():
        s = s.replace(k, v)
    if sdio_in_flash:
        s = s.replace(" *sdio_rp2350.cpp.o *sd_sdio.c.o @", " @").replace(" *sdio_rp2350.cpp.o *sd_sdio.c.o ", " ")
    tmp = out + ".tmp"
    open(tmp, "w").write(s)
    os.replace(tmp, out)


main()
