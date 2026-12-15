#!/usr/bin/env python3
# ScummVM - Graphic Adventure Engine
#
# ScummVM is the legal property of its developers, whose names
# are too numerous to list here. Please refer to the COPYRIGHT
# file distributed with this source distribution.
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <http://www.gnu.org/licenses/>.
"""mk_test_ttf.py: the test fonts of the hi-res TrueType/OpenType source (docs/korean/plans/P10-truetype-opentype.md, T2 task 5).

    python3 tools/korean/mk_test_ttf.py --out DIR          # write HRTEST.ttf/.otf/.ttc, HRLATIN.ttf, HRPART.ttf
    python3 tools/korean/mk_test_ttf.py --header FILE      # write test/graphics/hires_ttf_fixture.h (the bytes of the three files)
    python3 tools/korean/mk_test_ttf.py --check FILE       # regenerate and compare with an existing header (exit 1 when it differs)

The fonts are made of rectangles only, with unitsPerEm 1600, so that at 16 px one pixel is 100 font units and a test can say
exactly which pixels a glyph covers (hinting none; the TrueType glyphs carry no instructions, so `normal` hinting does not move
a rectangle that is on the grid either). The line is taller than a 16 px cell (ascender 1400, descender -500, 19 px), so that the
ascent rule has something to decide. Needs fontTools; the build is deterministic (head.created and modified are pinned, no
timestamps, a fixed glyph order). Run it without -I: fontTools lives in the user site-packages; the bytes depend on the fontTools version (4.66.1 here, recorded in the header).

Glyphs (name: code point; advance in units; ink as x0 y0 x1 y1 in units, y up from the baseline):
  .notdef       gid 0   advance 800   100 0 700 1200   (a visible box: a test must never see it drawn)
  space  U+0020         advance 600   -
  I      U+0049         advance 600   200 0 400 1200   (grid: columns 2-3, rows 12 up)
  A      U+0041         advance 800   100 0 700 1200
  Q      U+0051         advance 800   100 -200 700 1200
  g      U+0067         advance 700   100 -300 600 800
  j      U+006A         advance 500   100 -300 300 1200
  y      U+0079         advance 700   100 -300 600 800
  J      U+004A         advance 600   -200 0 400 1200 (negative left bearing)
  e      U+0065         advance 650   100 0 500 800    (6.5 px: linear rounds half to even to 6, hinted to 7)
  f      U+0066         advance 750   100 0 600 1200   (7.5 px: linear 8)
  h      U+0068         advance 850   100 0 700 1200   (8.5 px: linear 8)
  ㅣ     U+3163         advance 1600  700 0 900 1300   (grid)
  가     U+AC00         advance 1600  100 -100 1300 1300
  한     U+D55C         advance 1600  100 -100 1300 1300
  글     U+AE00         advance 1600  100 -100 1300 1300
  뷁     U+BDC1         advance 1600  100 -100 1300 1500   (the tallest of PROBE_HANGUL)
  꽃     U+AF43         advance 1600  100 -100 1300 1400
  흙     U+D759         advance 1600  100 -300 1300 1300   (the deepest)
  읾     U+C77E         advance 1600  100 -300 1300 1300
  □      U+25A1         advance 1600  100 0 1500 1400
  ◌́      U+0301         advance 0     -300 1300 200 1500   (a combining mark)
  U+FFFD                advance 1600  100 0 1500 1400
  —      U+2014         advance 3200  0 500 3200 700    (twice the em: max_advance must not be the cell width)
  k      U+006B         advance 800   130 0 370 1250   (stem edges off the pixel grid at 16 px: `light` hinting moves them, `normal` does not)
  Z      U+005A         advance 800   -16000 -16000 16000 16000   (a 320 px square at 16 px: a failed glyph, never drawn)
HRTEST.ttc holds two faces whose 'A' differs (face 1: x 100..300), so that a face index can be told apart.
HRWIDE.ttf is HRTEST.ttf with 가 (U+AC00) advancing 1760 units, 1.1 em (the cell width is above the pixel size).
HRLATIN.ttf is HRTEST.ttf without the Hangul glyphs (the Latin ascent rule), and HRPART.ttf lacks 꽃 and 읾 of the Hangul probe, has a
tall and deep .notdef (a probe must skip it), a 'Q' taller than any probe syllable (the CJK probe ink differs from the
Hangul box) and a line of 20 + 6 px.
"""
import argparse
import hashlib
import io
import os
import sys

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.t2CharStringPen import T2CharStringPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTCollection

UPM = 1600
ASCENDER, DESCENDER = 1400, -500
CREATED = 3851280000   # 2026-01-15 00:00:00 UTC in seconds since 1904, pinned

# name, code point, advance, ink rectangles (x0, y0, x1, y1)
GLYPHS = [
    (".notdef", None, 800, [(100, 0, 700, 1200)]),
    ("space", 0x20, 600, []),
    ("I", 0x49, 600, [(200, 0, 400, 1200)]),
    ("A", 0x41, 800, [(100, 0, 700, 1200)]),
    ("Q", 0x51, 800, [(100, -200, 700, 1200)]),
    ("g", 0x67, 700, [(100, -300, 600, 800)]),
    ("j", 0x6A, 500, [(100, -300, 300, 1200)]),
    ("y", 0x79, 700, [(100, -300, 600, 800)]),
    ("J", 0x4A, 600, [(-200, 0, 400, 1200)]),
    ("e", 0x65, 650, [(100, 0, 500, 800)]),
    ("f", 0x66, 750, [(100, 0, 600, 1200)]),
    ("h", 0x68, 850, [(100, 0, 700, 1200)]),
    ("uni3163", 0x3163, 1600, [(700, 0, 900, 1300)]),
    ("uniAC00", 0xAC00, 1600, [(100, -100, 1300, 1300)]),
    ("uniD55C", 0xD55C, 1600, [(100, -100, 1300, 1300)]),
    ("uniAE00", 0xAE00, 1600, [(100, -100, 1300, 1300)]),
    ("uniBDC1", 0xBDC1, 1600, [(100, -100, 1300, 1500)]),
    ("uniAF43", 0xAF43, 1600, [(100, -100, 1300, 1400)]),
    ("uniD759", 0xD759, 1600, [(100, -300, 1300, 1300)]),
    ("uniC77E", 0xC77E, 1600, [(100, -300, 1300, 1300)]),
    ("uni25A1", 0x25A1, 1600, [(100, 0, 1500, 1400)]),
    ("uni0301", 0x0301, 0, [(-300, 1300, 200, 1500)]),
    ("uniFFFD", 0xFFFD, 1600, [(100, 0, 1500, 1400)]),
    ("uni2014", 0x2014, 3200, [(0, 500, 3200, 700)]),
    ("k", 0x6B, 800, [(130, 0, 370, 1250)]),
    ("Z", 0x5A, 800, [(-16000, -16000, 16000, 16000)]),
]

HANGUL_PROBES = {0xD55C, 0xAE00, 0xBDC1, 0xAF43, 0xD759, 0xC77E, 0xAC00}


def rect_contour(pen, r):
    x0, y0, x1, y1 = r
    # TrueType outer contours run clockwise; CFF the other way. Both fill the same rectangle under the non-zero rule.
    pen.moveTo((x0, y0))
    pen.lineTo((x0, y1))
    pen.lineTo((x1, y1))
    pen.lineTo((x1, y0))
    pen.closePath()


def build(kind, variant=0):
    ascender, descender = (2000, -600) if variant == 3 else (ASCENDER, DESCENDER)
    glyphs = [list(g) for g in GLYPHS]
    if variant == 1:   # the second face of the collection: a narrower 'A'
        for g in glyphs:
            if g[0] == "A":
                g[3] = [(100, 0, 300, 1200)]
    if variant == 2:   # no Hangul at all
        glyphs = [g for g in glyphs if g[1] not in HANGUL_PROBES]
    if variant == 3:   # lacks 꽃 and 읾; a tall, deep .notdef; a deep 'g'
        glyphs = [g for g in glyphs if g[1] not in (0xAF43, 0xC77E)]
        for g in glyphs:
            if g[0] == ".notdef":
                g[3] = [(100, -400, 700, 1600)]
            if g[0] == "Q":
                g[3] = [(100, -200, 700, 1700)]   # taller than every syllable: the CJK probe ink is not the Hangul box
    if variant == 4:   # 가 advances 1.1 em (1760 units): the widest cell of the face is above its pixel size
        for g in glyphs:
            if g[0] == "uniAC00":
                g[2] = 1760
    order = [g[0] for g in glyphs]
    cmap = {g[1]: g[0] for g in glyphs if g[1] is not None}
    fb = FontBuilder(UPM, isTTF=(kind == "ttf"))
    fb.font.recalcTimestamp = False
    fb.setupGlyphOrder(order)
    fb.setupCharacterMap(cmap)
    metrics = {}
    if kind == "ttf":
        pens = {}
        for name, _cp, adv, rects in glyphs:
            pen = TTGlyphPen(None)
            for r in rects:
                rect_contour(pen, r)
            pens[name] = pen.glyph()
            xmin = min([r[0] for r in rects]) if rects else 0
            metrics[name] = (adv, xmin)
        fb.setupGlyf(pens)
    else:
        charstrings = {}
        for name, _cp, adv, rects in glyphs:
            pen = T2CharStringPen(adv, None)
            for r in rects:
                rect_contour(pen, r)
            charstrings[name] = pen.getCharString()
            xmin = min([r[0] for r in rects]) if rects else 0
            metrics[name] = (adv, xmin)
        fb.setupCFF("HRTest-Regular", {"FullName": "HR Test"}, charstrings, {})
    fb.setupHorizontalMetrics(metrics)
    fb.setupHorizontalHeader(ascent=ascender, descent=descender)
    fb.setupNameTable({"familyName": "HR Test", "styleName": "Regular" if variant != 1 else "Second"})
    fb.setupOS2(sTypoAscender=ascender, sTypoDescender=descender, sTypoLineGap=0, usWinAscent=ascender, usWinDescent=-descender)
    fb.setupPost(keepGlyphNames=False)   # format 3: no glyph names, so FreeType cannot synthesise a Unicode charmap from them
    fb.setupHead(unitsPerEm=UPM, created=CREATED, modified=CREATED)
    fb.font["head"].created = CREATED
    fb.font["head"].modified = CREATED
    return fb.font


def to_bytes(font):
    buf = io.BytesIO()
    font.save(buf)
    return buf.getvalue()


def make_all():
    ttf = to_bytes(build("ttf"))
    otf = to_bytes(build("otf"))
    coll = TTCollection()
    coll.fonts = [build("ttf", 0), build("ttf", 1)]
    buf = io.BytesIO()
    coll.save(buf)
    return {"HRTEST.ttf": ttf, "HRTEST.otf": otf, "HRTEST.ttc": buf.getvalue(), "HRLATIN.ttf": to_bytes(build("ttf", 2)),
            "HRPART.ttf": to_bytes(build("ttf", 3)), "HRWIDE.ttf": to_bytes(build("ttf", 4))}


def header_text(files):
    out = ['/* ScummVM - Graphic Adventure Engine',
           ' *',
           ' * ScummVM is the legal property of its developers, whose names',
           ' * are too numerous to list here. Please refer to the COPYRIGHT',
           ' * file distributed with this source distribution.',
           ' *',
           ' * This program is free software: you can redistribute it and/or modify',
           ' * it under the terms of the GNU General Public License as published by',
           ' * the Free Software Foundation, either version 3 of the License, or',
           ' * (at your option) any later version.',
           ' *',
           ' * This program is distributed in the hope that it will be useful,',
           ' * but WITHOUT ANY WARRANTY; without even the implied warranty of',
           ' * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the',
           ' * GNU General Public License for more details.',
           ' *',
           ' * You should have received a copy of the GNU General Public License',
           ' * along with this program.  If not, see <http://www.gnu.org/licenses/>.',
           ' *',
           ' */',
           '',
           "// Generated by tools/korean/mk_test_ttf.py: do not edit (python3 tools/korean/mk_test_ttf.py --header FILE).",
           "// The test fonts of graphics/hires_text/ttfface.cpp: rectangles on a 1600 unit em (100 units a pixel at 16 px).",
           "// Named hires_ttf_fixture.h (not hires_text_*.h) so that test/module.mk's glob does not take it for a suite.",
           "#ifndef TEST_GRAPHICS_HIRES_TTF_FIXTURE_H", "#define TEST_GRAPHICS_HIRES_TTF_FIXTURE_H", ""]
    for name, data in files.items():
        stem, ext = name.split(".")
        ident = "kHr" + stem[2:].capitalize() + ext.upper()   # kHrTestTTF, kHrLatinTTF, kHrPartTTF
        out.append("// %s: %d bytes, sha256 %s" % (name, len(data), hashlib.sha256(data).hexdigest()))
        out.append("static const unsigned char %s[] = {" % ident)
        for i in range(0, len(data), 16):
            out.append("\t" + ", ".join("0x%02x" % b for b in data[i:i + 16]) + ",")
        out.append("};")
        out.append("")
    out.append("#endif")
    return "\n".join(out) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", help="directory for HRTEST.ttf, HRTEST.otf, HRTEST.ttc")
    ap.add_argument("--header", help="write the C header")
    ap.add_argument("--check", help="compare with an existing header")
    a = ap.parse_args()
    files = make_all()
    if a.out:
        os.makedirs(a.out, exist_ok=True)
        for name, data in files.items():
            with open(os.path.join(a.out, name), "wb") as f:
                f.write(data)
    if a.header:
        with open(a.header, "w") as f:
            f.write(header_text(files))
    if a.check:
        with open(a.check) as f:
            have = f.read()
        if have != header_text(files):
            print("mk_test_ttf: %s differs from the regenerated fonts" % a.check, file=sys.stderr)
            return 1
        print("mk_test_ttf: %s matches" % a.check)
    if not (a.out or a.header or a.check):
        ap.error("one of --out, --header, --check")
    return 0


if __name__ == "__main__":
    sys.exit(main())
