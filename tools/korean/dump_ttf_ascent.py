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
"""dump_ttf_ascent.py: the expected values of the end-to-end tests of graphics/hires_text/ttf_glyph_source.cpp.

    python3 tools/korean/dump_ttf_ascent.py ascent FONT PX CELL...   # choose_ascent() of svf-fonts-open's mkfont.py for each CELL
    python3 tools/korean/dump_ttf_ascent.py ascentlatin FONT PX CELL...   # the same with choose_ascent(..., latin=True), the rule for a face without Hangul
    python3 tools/korean/dump_ttf_ascent.py advances FONT PX         # int(round(getlength(ch))) for U+0020..U+007E, as mkfont's font_advance()

mkfont.py is the one of dists/svf-fonts-open (0a7f037, the commit the font-apply faces were baked with); the measurements are
Pillow's (10.2.0 here, FreeType 2.13.2, raqm), exactly what the bake used. The output is pasted into test/graphics/hires_text_ttf.h
and test/graphics/hires_text_ttf_fonts.h, with the commit named."""
import importlib.util
import os
import sys

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
mk = os.path.join(root, "dists", "svf-fonts-open", "tools", "mkfont.py")
sys.path.insert(0, os.path.dirname(mk))
spec = importlib.util.spec_from_file_location("mkfont", mk)
m = importlib.util.module_from_spec(spec)
spec.loader.exec_module(m)
from PIL import ImageFont, features

what, path, px = sys.argv[1], sys.argv[2], int(sys.argv[3])
font = ImageFont.truetype(path, px)
print("// Pillow %s, FreeType %s, mkfont tools/mkfont.py of dists/svf-fonts-open" % (__import__("PIL").__version__, features.version("freetype2")))
if what == "ascent":
    for cell in sys.argv[4:]:
        print("{ %d, %s, %d },  // getmetrics %s" % (px, cell, m.choose_ascent(font, int(cell)), font.getmetrics()))
elif what == "ascentlatin":
    for cell in sys.argv[4:]:
        print("{ %d, %s, %d },  // getmetrics %s" % (px, cell, m.choose_ascent(font, int(cell), latin=True), font.getmetrics()))
elif what == "advances":
    print(", ".join(str(int(round(font.getlength(chr(c))))) for c in range(0x20, 0x7F)))
