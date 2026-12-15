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
"""gen_ttf_ascent_table.py: the rows of test/graphics/hires_text_ttf_ascent.h.

    python3 tools/korean/gen_ttf_ascent_table.py [MKFONT.py] > rows.txt

Runs choose_ascent_from() of svf-fonts-open's tools/mkfont.py (default: dists/svf-fonts-open, which must be at 0a7f037, the commit
the font-apply faces were baked with) over hand inputs and a seeded sweep, keeping the first five hand rows and 9 rows of each
branch. The same module's choose_ascent() is what the end-to-end values of hires_text_ttf_face.h were dumped with
(tools/korean/dump_ttf_ascent.py)."""
import sys, importlib.util, random, collections
import os
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
mk = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "dists", "svf-fonts-open", "tools", "mkfont.py")
sys.path.insert(0, os.path.dirname(mk))
spec = importlib.util.spec_from_file_location("mkfont", mk)
m = importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
random.seed(7)
rows = []; branch = collections.Counter()
def which(ascent, descent, it, ib, cell, latin, ht, hb):
    if ascent + descent <= cell: return "line"
    if not latin and ht is not None and hb is not None and hb > ht:
        top, bottom = min(it, ht), max(ib, hb)
        if bottom - top <= cell: return "union"
        if hb - ht <= cell: return "hangul"
        return "hangultop"
    ih = ib - it
    if 0 < ih <= cell: return "inkcentre"
    if latin and ih > 0: return "latintop"
    return "fallback"
def add(a, d, it, ib, cell, latin, ht, hb):
    exp = m.choose_ascent_from(a, d, it, ib, cell, latin, ht, hb)
    rows.append((a, d, it, ib, cell, latin, ht, hb, exp)); branch[which(a, d, it, ib, cell, latin, ht, hb)] += 1
# hand cases: the measured fonts (cell, line, Hangul and probe box)
add(14,3,-14,2,16,False,-14,2); add(16,3,-16,3,18,False,-16,3); add(20,5,-19,4,16,False,-19,4)
add(21,6,-20,4,18,False,-20,4); add(21,6,-20,4,16,False,-20,4)
# every branch, several shapes each; then a deterministic sweep
for _ in range(400):
    cell = random.choice([8,12,14,16,17,18,20,22,24,32])
    a = random.randint(cell//2, cell+8); d = random.randint(0, 8)
    latin = random.random() < 0.3
    hb_present = random.random() < 0.7
    ht = -random.randint(cell//2, cell+4) if hb_present else None
    hb = random.randint(-2, cell//3+4) if hb_present else None
    if hb_present and random.random() < 0.15: hb = ht  # an empty box
    it = -random.randint(cell//2, cell+6); ib = random.randint(-1, cell//3+6)
    if random.random() < 0.1: ib = it
    add(a, d, it, ib, cell, latin, ht, hb)
need = {"line","union","hangul","hangultop","inkcentre","latintop","fallback"}
assert need <= set(branch), branch
# keep the hand cases plus a sample of each branch (at most 8) in file order
keep = rows[:5]; per = collections.Counter()
for r in rows[5:]:
    b = which(*r[:8])
    if per[b] < 9:
        per[b] += 1; keep.append(r)
print("// branches covered:", dict(per), file=sys.stderr)
for r in keep:
    a,d,it,ib,cell,latin,ht,hb,exp = r
    print("\t{ %d, %d, %d, %d, %d, %s, %s, %d, %d, %d }," % (a,d,it,ib,cell,"true" if latin else "false","true" if ht is not None and hb is not None else "false", ht if ht is not None else 0, hb if hb is not None else 0, exp))
