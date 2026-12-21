#!/usr/bin/env python3
# frank-build — one game port's memory map (memmap_<game>.ld of frank-duke3d,
# frank-shadowwarrior, frank-blood, frank-redneck) into the fragments
# tools/gen_memmap.py puts together: what of the game runs from SRAM, what
# stays there, what goes back to flash. Run once per port when its lists
# change; the fragments are kept in games/<game>/ld/.
#
#   tools/split_memmap.py OLD.ld OLDLIB OUTDIR
#
# OLDLIB is the port's library archive (libduke.a). Patterns naming no
# archive (*engine.c.o) were the port's and its opl library's: they are
# written @LIB@: here, the game's library in frank-build. The SDK's own
# (sdio_rp2350.cpp.o, sd_sdio.c.o, libc, libgcc) are left out: the common
# script has them.
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-2.0-or-later
import os
import re
import sys

COMMON = ("libgcc.a", "libc.a", "libg.a", "libm.a", "sdio_rp2350.cpp.o", "sd_sdio.c.o", "cmse_nonsecure_call")


def is_common(pat):
    return any(c in pat for c in COMMON)


def scope(pat, oldlib):
    """*libduke.a:x.c.o -> *@LIB@:x.c.o; *x.c.o -> *@LIB@:x.c.o"""
    pat = pat.replace("*%s:" % oldlib, "*@LIB@:")
    if pat.startswith("*@LIB@:"):
        return pat
    if re.match(r"\*[A-Za-z_0-9-]+\.c(pp)?\.o", pat):
        return "*@LIB@:" + pat[1:]
    return pat


def block(text, start_re, open_ch="{"):
    """the body of the first section whose header matches start_re"""
    m = re.search(start_re, text)
    if not m:
        return ""
    i = text.index(open_ch, m.end() - 1)
    depth = 0
    for j in range(i, len(text)):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
            if depth == 0:
                return text[i + 1:j]
    raise SystemExit("unbalanced " + start_re)


def strip_comments(s):
    return re.sub(r"/\*.*?\*/", "", s, flags=re.S)


def statements(body):
    """input section statements: '*pat(...)' with their parentheses"""
    body = strip_comments(body)
    out = []
    i = 0
    while i < len(body):
        if body[i] == "*" or body.startswith("KEEP", i):
            j = body.find("(", i)
            if j < 0:
                break
            nl = body.find("\n", i)
            if 0 <= nl < j:   # a file without section names: one line
                out.append(" ".join(body[i:nl].split()))
                i = nl
                continue
            depth = 0
            for k in range(j, len(body)):
                if body[k] == "(":
                    depth += 1
                elif body[k] == ")":
                    depth -= 1
                    if depth == 0:
                        out.append(" ".join(body[i:k + 1].split()))
                        i = k + 1
                        break
            else:
                break
        else:
            i += 1
    return out


def main():
    old, oldlib, outdir = sys.argv[1:4]
    text = strip_comments(open(old).read())
    os.makedirs(outdir, exist_ok=True)

    # .text: the cold functions of hot files back to flash, and the hot files
    text_body = block(text, r"\n\s*\.text\s*:")
    cold, hot = [], []
    for st in statements(text_body):
        m = re.match(r"\*\(EXCLUDE_FILE\((.*?)\)\s*\.text\*\)", st)
        if m:
            hot += [scope(p, oldlib) for p in m.group(1).split() if not is_common(p)]
            continue
        pat = st.split("(", 1)[0]
        if re.match(r"\*[A-Za-z_0-9-]+\.c(pp)?\.o$", pat) and not is_common(pat):
            cold.append(scope(pat, oldlib) + "(" + st.split("(", 1)[1])

    # .rodata: what of the game's stays in SRAM
    ro_body = block(text, r"\n\s*\.rodata\s*:")
    ro_hot = []
    for st in statements(ro_body):
        m = re.match(r"\*\(EXCLUDE_FILE\((.*?)\)\s*\.rodata\*\)", st)
        if m:
            ro_hot += [scope(p, oldlib) for p in m.group(1).split() if not is_common(p) and "lib_a" not in p]

    # .data: the game's small initialised globals kept in SRAM (or all of it)
    data_body = block(text, r"\n\s*\.data\s*:")
    sdata = []
    all_data = True
    for st in statements(data_body):
        if ("*%s:" % oldlib) in st and "EXCLUDE_FILE" not in st:
            sdata.append(scope(st.split("(", 1)[0], oldlib) + "(" + st.split("(", 1)[1])
        if "EXCLUDE_FILE(*%s:)" % oldlib in st:
            all_data = False
    psram_data = re.search(r"\.psram_data\s*:", text) and ("*%s:*(.data" % oldlib) in text

    # .sram_hot: the game's zero-initialised data kept in SRAM
    hot_bss = [scope(st.split("(", 1)[0], oldlib) + "(" + st.split("(", 1)[1]
               for st in statements(block(text, r"\n\s*\.sram_hot\s*\(NOLOAD\)\s*:"))]

    stack = re.search(r"STACK_RAM\(rw\)\s*:\s*ORIGIN\s*=\s*\w+,\s*LENGTH\s*=\s*(\d+)k", text)

    def write(name, lines):
        with open(os.path.join(outdir, name), "w") as f:
            f.write("/* from %s by tools/split_memmap.py */\n" % os.path.basename(old))
            for l in lines:
                f.write("        " + l + "\n")

    write("flash_cold.ld", cold)
    write("sram_data.ld", ["*@LIB@:*(.data .data.* .sdata .sdata.*)"] if all_data else sdata)
    write("sram_bss.ld", hot_bss)
    with open(os.path.join(outdir, "files.txt"), "w") as f:
        f.write("# from %s by tools/split_memmap.py\n" % os.path.basename(old))
        f.write("hot_text: %s\n" % " ".join(hot))
        f.write("hot_rodata: %s\n" % " ".join(ro_hot))
        f.write("data_in_sram: %s\n" % ("all" if all_data else "listed"))
        f.write("stack_kb: %s\n" % (stack.group(1) if stack else "20"))
    print("%s: %d cold, %d hot files, %d rodata, %d data, %d bss statements, data %s, stack %s KB" % (
        outdir, len(cold), len(hot), len(ro_hot), len(sdata), len(hot_bss),
        "all in SRAM" if all_data else "listed", stack.group(1) if stack else "?"))


main()
