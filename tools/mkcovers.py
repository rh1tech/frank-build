#!/usr/bin/env python3
"""frank-build — the games' box covers for the launcher, as C.

  tools/mkcovers.py COVERS_DIR OUT.c

Each COVERS_DIR/<id>.png|.jpg (the games' ids: games.c) is scaled to fill
COVER_W x COVER_H (what is over cut off evenly), reduced to ART_COLORS colours (median cut, dithered) and
written as a cover_t (src/covers.h): its size, its palette, its pixels.

Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
SPDX-License-Identifier: GPL-2.0-or-later
"""
import os
import sys

from PIL import Image

COVER_W, COVER_H = 144, 200   # the browser's cover box (browser_view.h BV_COVER_W/H)
COLORS = 88                   # the picture's palette entries (theme.h ART_COLORS)


def main():
    src, out = sys.argv[1:3]
    ids = sorted(os.path.splitext(f)[0] for f in os.listdir(src) if f.lower().endswith((".png", ".jpg")))
    lines = ["/* frank-build: the box covers (tools/mkcovers.py from assets/covers): do not edit */",
             '#include "covers.h"', ""]
    entries = []
    for i in ids:
        f = next(os.path.join(src, n) for n in os.listdir(src) if os.path.splitext(n)[0] == i)
        im = Image.open(f).convert("RGB")
        k = max(COVER_W / im.width, COVER_H / im.height)
        sw, sh = max(COVER_W, round(im.width * k)), max(COVER_H, round(im.height * k))
        im = im.resize((sw, sh), Image.LANCZOS)
        x0, y0 = (sw - COVER_W) // 2, (sh - COVER_H) // 2
        im = im.crop((x0, y0, x0 + COVER_W, y0 + COVER_H))
        w, h = COVER_W, COVER_H
        q = im.quantize(colors=COLORS, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.FLOYDSTEINBERG)
        pal = q.getpalette()[:COLORS * 3]
        px = q.tobytes()
        n = max(px) + 1
        c = i.replace("-", "_")
        lines.append("static const uint32_t pal_%s[%d] = {%s};" % (
            c, n, ", ".join("0x%06X" % (pal[j * 3] << 16 | pal[j * 3 + 1] << 8 | pal[j * 3 + 2]) for j in range(n))))
        lines.append("static const uint8_t px_%s[%d] = {" % (c, len(px)))
        for k in range(0, len(px), 24):
            lines.append("    " + ", ".join(str(b) for b in px[k:k + 24]) + ",")
        lines.append("};")
        entries.append('    {"%s", %d, %d, %d, pal_%s, px_%s},' % (i, w, h, n, c, c))
    lines += ["", "const cover_t covers[] = {"] + entries + ["    {NULL, 0, 0, 0, NULL, NULL},", "};", ""]
    tmp = out + ".tmp"
    open(tmp, "w").write("\n".join(lines))
    os.replace(tmp, out)


main()
