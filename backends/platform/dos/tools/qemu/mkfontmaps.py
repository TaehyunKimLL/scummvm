#!/usr/bin/env python3
"""mkfontmaps.py KODIR [CASE ...]: the font-check maps (version 3) and their faces in KODIR (a pack's GAMES\\ID\\ko).

Each case writes <case>.MAP and copies the faces it names from svf-fonts-open (dists/svf-fonts-open/svf/dos), plain names,
so the maps find them beside themselves. Select one with --set=hires_text_map=ko/<case>.MAP (the engine's other keys:
render_target, hires_text_whole_kb, hires_text_log).  A case: faces, a chain for [font] (and [font:rgb]/[font:clut8] when
the chain differs by target), sizes of the ids that use a bigger face.  Face kinds: see the table the QEMU doc prints."""
import os, shutil, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../../..'))   # the source tree of this script
LIBS = [os.path.join(os.environ.get('SVF_FONTS', os.path.join(ROOT, 'dists/svf-fonts-open')), 'svf', d) for d in ('dos', 'jamo-extra')]
FALL = 'NEODG16A.SVF'     # the engine's own fallback jamo set (1 bpp)
# case -> (description, {section: (chain, size)}) ; sections: '' = [font], 'rgb', 'clut8', or 'N' = [font.N] (cell=glyph)
CASES = {
 'F1': ('1bpp precomposed 16 (NEODG16, streamed)', {'': (['NEODG16.SVF', FALL], 16)}),
 'F2': ('1bpp jamo set 16 (NEODG16A)', {'': ([FALL], 16)}),
 'F3': ('AA jamo set 16 (PAPLB16A) on RGB, 1bpp jamo on CLUT8', {'rgb': (['PAPLB16A.SVF', FALL], 16), 'clut8': ([FALL], 16), '': ([FALL], 16)}),
 'F4': ('AA precomposed 16 (NGOTB16, streamed) + AA jamo set + fallback', {'rgb': (['NGOTB16.SVF', 'PAPLB16A.SVF', FALL], 16), 'clut8': ([FALL], 16), '': ([FALL], 16)}),
 'F5': ('AA jamo set 16 (NSQRR16A), 24 px AA jamo (MARUB24A) for font 300', {'rgb': (['NSQRR16A.SVF', FALL], 16), 'clut8': ([FALL], 16), '': ([FALL], 16), '300': (['MARUB24A.SVF', 'NSQRR16A.SVF', FALL], 24)}),
 'F6': ('1bpp jamo set 24 (GOTHB24) for font 300, 1bpp jamo 18 (GOTHB18) for the rest', {'': (['GOTHB18.SVF', FALL], 18), '300': (['GOTHB24.SVF', FALL], 24)}),
 'F7': ('AA jamo set 20 (PAPLB20A), mapped whole', {'rgb': (['PAPLB20A.SVF', FALL], 20), 'clut8': ([FALL], 16), '': ([FALL], 16)}),
 'G1': ('1bpp jamo set 16 (NSQRB16)', {'': (['NSQRB16.SVF', FALL], 16)}),
 'G2': ('1bpp jamo set 16 (GOTHA16)', {'': (['GOTHA16.SVF', FALL], 16)}),
 'G3': ('1bpp jamo set 16 (NDGPR16, Neo Dunggeunmo Pro)', {'': (['NDGPR16.SVF', FALL], 16)}),
 'F8': ('AA precomposed 18 (GBATB18, Gowun Batang) + 1bpp jamo set', {'rgb': (['GBATB18.SVF', FALL], 18), 'clut8': ([FALL], 16), '': ([FALL], 16)}),
}
# <case>C: the same chains with cell=glyph on every block whose size is not 16 (the layout cell is the face's own size; without
# it a bigger face is clipped to the engine's cell, as the F6/F7/F8 runs show).
for _k in ('F6', 'F7', 'F8'):
    CASES[_k + 'C'] = (CASES[_k][0] + ', cell=glyph', dict(CASES[_k][1]))
def write(kodir, case):
    desc, sec = CASES[case]
    glyph_all = case.endswith('C')
    faces = []
    for chain, size in sec.values():
        for f in chain:
            if f not in faces:
                faces.append(f)
    for f in faces:
        if f != FALL:
            shutil.copy([os.path.join(d, f) for d in LIBS if os.path.exists(os.path.join(d, f))][0], kodir)
    out = ['; font check %s: %s' % (case, desc), '[map]', 'version=3', '', '[render]', 'scale=2', 'blend=auto', '', '[fonts]']
    names = {}
    for f in faces:
        n = f[:-4].lower()
        names[f] = n
        out.append('%s=%s' % (n, 'data:hires_text/NEODG16A.SVF' if f == FALL else f))
    out.append('')
    def block(head, chain, size, glyph):
        glyph = glyph or (glyph_all and size != 16)
        out.append('[%s]' % head)
        out.append('face=' + ','.join(names[f] for f in chain))
        out.append('size=%d' % size)
        if glyph:
            out.append('cell=glyph')
        out.append('align=cell')
        out.append('missing=u+25a1')
        out.append('range.basic-latin=original')
        out.append('advance.basic-latin=game')
        out.append('')
    for head in ('', 'rgb', 'clut8'):
        if head in sec:
            block('font' + (':' + head if head else ''), sec[head][0], sec[head][1], False)
    for head, (chain, size) in sec.items():
        if head.isdigit():
            block('font.' + head, chain, size, True)
    open(os.path.join(kodir, case + '.MAP'), 'w').write('\n'.join(out))
    return faces
if __name__ == '__main__':
    kodir = sys.argv[1]
    for c in (sys.argv[2:] or sorted(CASES)):
        print(c, write(kodir, c))
