#!/usr/bin/env python3
"""mkfontmaps.py KODIR [CASE ...]: the font-check maps (version 3) and their faces in KODIR (a pack's GAMES\\ID\\ko).

Each case writes <case>.MAP and copies the faces it names from svf-fonts-open (dists/svf-fonts-open/svf/dos), plain names,
so the maps find them beside themselves. Select one with --set=hires_text_map=ko/<case>.MAP (the engine's other keys:
render_target, hires_text_whole_kb, hires_text_log).  A case: faces, a chain for [font] (and [font:rgb]/[font:clut8] when
the chain differs by target), sizes of the ids that use a bigger face.  Face kinds: see the table the QEMU doc prints.

SCUMM (S2): `mkfontmaps.py --scumm GAMEDIR KODIR [CASE ...]` reads the cell sizes of the game's KOREANnn.FNT (one per charset
id) and writes, per case, a [font.N] block per charset id with the face of a family whose size fits the id's 2x box (16, 18, 20
or 24 px; a taller box takes the 24 px face scaled with size=), 1 bpp for CLUT8 and the family's anti-aliased face for RGB.
Cases: see SCUMM_CASES; an L case also routes Basic Latin to the face (range.basic-latin=same, the game's '^' and '_' kept)."""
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
# SCUMM cases: family -> ({size: 1 bpp face}, {size: AA face}); None: the same face on both screens
SCUMM_FAMILIES = {
 'NEODG': ({16: FALL}, None),
 'NSQRB': ({s: 'NSQRB%d.SVF' % s for s in (16, 18, 20, 24)}, {s: 'NSQRB%dA.SVF' % s for s in (16, 18, 20, 24)}),
 'NSQRR': ({s: 'NSQRR%d.SVF' % s for s in (16, 18, 20, 24)}, {s: 'NSQRR%dA.SVF' % s for s in (18, 20, 24)} | {16: 'NSQRR16A.SVF'}),
 'GOTHA': ({s: 'GOTHA%d.SVF' % s for s in (16, 18, 20, 24)}, {s: 'GOTHA%dA.SVF' % s for s in (16, 18, 20, 24)}),
 'SGDAY': ({s: 'SGDAY%d.SVF' % s for s in (16, 18, 20, 24)}, {s: 'SGDAY%dA.SVF' % s for s in (16, 18, 20, 24)}),
}
SCUMM_SHORT = {'NEODG': 'SNE', 'NSQRB': 'SNB', 'NSQRR': 'SNR', 'GOTHA': 'SGO', 'SGDAY': 'SSG'}
SCUMM_CASES = {SCUMM_SHORT[f] + ('L' if latin else ''): (f, latin) for f in SCUMM_FAMILIES for latin in (False, True)}
def scumm_cells(gamedir):
    """{charset id: (w, h)} of the game's KOREANnn.FNT (byte 2 width, byte 3 height)."""
    cells = {}
    for n in sorted(os.listdir(gamedir)):
        if n.upper().startswith('KOREAN') and n.upper().endswith('.FNT') and n[6:8].isdigit():
            b = open(os.path.join(gamedir, n), 'rb').read(4)
            cells[int(n[6:8])] = (b[2], b[3])
    return cells
def scumm_size(w, h, sizes):
    """The face size for a 1x korean.fnt cell w x h: the largest size that fits the 2x box (24 for a taller box)."""
    fit = [s for s in sizes if s <= 2 * h and s <= 2 * w + 2]
    return max(fit) if fit else min(sizes)
def write_scumm(gamedir, kodir, case):
    fam, latin = SCUMM_CASES[case]
    one, aa = SCUMM_FAMILIES[fam]
    cells = scumm_cells(gamedir)
    names, faces = {}, []
    def name(f):
        if f not in names:
            names[f] = f[:-4].lower()
            faces.append(f)
        return names[f]
    out = ['; SCUMM font check %s: %s family, one [font.N] per charset id (cells %s)' % (case, fam, cells),
           '[map]', 'version=3', '', '[render]', 'blend=auto', '']
    blocks = []
    def block(head, face, h2, tall):
        blocks.append('[%s]' % head)
        blocks.append('face=%s,%s' % (name(face), name(FALL)) if face != FALL else 'face=' + name(FALL))
        if tall and h2 > 24:
            blocks.append('size=%d' % h2)
        blocks.append('missing=u+25a1')
        if latin:
            blocks.extend(['range.basic-latin=same', 'range.U+005E=original', 'range.U+005F=original'])
        blocks.append('')
    block('font', FALL, 16, False)
    for i, (w, h) in sorted(cells.items()):
        s1 = scumm_size(w, h, sorted(one))
        if aa is None:
            block('font.%d' % i, one[s1], 2 * h, s1 == max(one) and len(one) > 1)
            continue
        sa = scumm_size(w, h, sorted(aa))
        block('font.%d:clut8' % i, one[s1], 2 * h, s1 == max(one))
        block('font.%d:rgb' % i, aa[sa], 2 * h, sa == max(aa))
    out.append('[fonts]')
    out += ['%s=%s' % (names[f], 'data:hires_text/NEODG16A.SVF' if f == FALL else f) for f in faces]
    out.append('')
    for f in faces:
        if f != FALL:
            shutil.copy([os.path.join(d, f) for d in LIBS if os.path.exists(os.path.join(d, f))][0], kodir)
    open(os.path.join(kodir, case + '.MAP'), 'w').write('\n'.join(out + blocks))
    return faces
if __name__ == '__main__' and len(sys.argv) > 1 and sys.argv[1] == '--scumm':
    gamedir, kodir = sys.argv[2], sys.argv[3]
    os.makedirs(kodir, exist_ok=True)
    for c in (sys.argv[4:] or sorted(SCUMM_CASES)):
        print(c, write_scumm(gamedir, kodir, c))
elif __name__ == '__main__':
    kodir = sys.argv[1]
    for c in (sys.argv[2:] or sorted(CASES)):
        print(c, write(kodir, c))
