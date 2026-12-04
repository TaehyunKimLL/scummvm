#!/usr/bin/env python3
"""qtlog.py LOG...: one line per scummvm.log of a QEMU/DOSBox run: engine, audio, OPL, mode, first-frame memory, load time,
and the warnings that are not the known noise (HardwareInput, gui-icons, theme, fingerprint headers)."""
import re, sys
NOISE = ('HardwareInput', "gui-icons.dat", "theme 'scummremastered'", 'No hardware input', 'CPU extensions', 'SSE2(',
         'has no fingerprint header', "header line is", 'sci-ko.')
for p in sys.argv[1:]:
    t = open(p, errors='replace').read().splitlines()
    def find(pat, grp=1, last=False):
        r = [re.search(pat, l) for l in t]
        r = [m for m in r if m]
        return (r[-1] if last else r[0]).group(grp) if r else '-'
    eng = find(r'^DOS: (\w+)\.EXE')
    aud = find(r'^DOS: audio (.*?);', 1)
    opl = 'OPL' if any('OPL3 at' in l or 'OPL2 at' in l or re.search(r'OPL.* at 0x', l) for l in t) else ('noOPL' if any('No hardware OPL' in l for l in t) else '?')
    mode = find(r'^DOS: mode (\S+ \S+)')
    mem0 = find(r'^DOS: memory engine dpmi_free=(\d+)')
    mem1 = find(r'^DOS: memory first-frame dpmi_free=(\d+)')
    ms = find(r'game frame (\d+) ms after main')
    warn = [l for l in t if ('WARNING' in l or 'ERROR' in l or 'rror' in l) and not any(n in l for n in NOISE)]
    print('%s: %s | audio %s | %s | mode %s | dpmi_free %s -> first-frame %s KB | first frame %s ms | %d warnings' % (p, eng, aud, opl, mode, mem0, mem1, ms, len(warn)))
    for w in warn[:6]:
        print('    ', w[:200])
