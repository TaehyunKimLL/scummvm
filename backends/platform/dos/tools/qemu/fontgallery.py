#!/usr/bin/env python3
"""fontgallery.py GAME TAG... : for each font case TAG (e.g. F3-rgb565) of GAME (kq1 or lsl1agi) one picture
~/work/tmp/ko-screenshots/qemu-font-GAME-TAG.png: QEMU title crop | QEMU dialogue crop | DOSBox-X title crop | DOSBox-X dialogue crop
(the QEMU frames work/GAME-TAG-pentium2-{a..d}.png of fontbatch.sh, the DOSBox-X frames qt-dbx-ft/GAME-TAG/s*.png of fontdbx.sh).
RGB targets are 640x480 (the 400 lines repeated): crops are taken in that frame's own coordinates, never resampled.
Prints, for the CLUT8 cases, how many pixels of the title crop differ by more than 8 levels between the emulators."""
import glob, os, sys
from PIL import Image
Q = os.path.expanduser('~/work/tmp/dos-test-qemu/work/'); D = os.path.expanduser('~/work/tmp/qt-dbx-ft/')
OUT = os.path.expanduser('~/work/tmp/ko-screenshots/')
REGIONS = {'kq1': ((100, 300, 520, 385), (20, 40, 270, 125)), 'lsl1agi': ((80, 0, 560, 14), (80, 140, 545, 210))}
def crop(im, r):
    k = im.size[1] / 400.0
    return im.crop((r[0], int(r[1] * k), r[2], int(r[3] * k)))
def score(im, game):
    if game == 'kq1':
        t = crop(im, REGIONS['kq1'][0]); b = crop(im, (0, 30, 330, 140))
        blue = sum(1 for p in t.getdata() if p[0] < 24 and p[1] < 24 and 150 <= p[2] <= 185)   # RGB565 and the DACs quantize
        cy = sum(1 for p in b.getdata() if 70 <= p[0] <= 100 and p[1] >= 240 and p[2] >= 240)
        return blue, cy
    w = sum(1 for p in crop(im, REGIONS['lsl1agi'][1]).getdata() if min(p) >= 240)
    return 0, w
game = sys.argv[1]
for tag in sys.argv[2:]:
    q = [Image.open(p).convert('RGB') for p in sorted(glob.glob(Q + '%s-%s-pentium2-?.png' % (game, tag)))]
    d = [Image.open(p).convert('RGB') for p in sorted(glob.glob(D + '%s-%s/s*.png' % (game, tag)))]
    if not q or not d:
        print(tag, 'missing frames'); continue
    tq = max(q, key=lambda i: score(i, game)[0]); bq = max(q, key=lambda i: score(i, game)[1])
    td = max(d, key=lambda i: score(i, game)[0]); bd = max(d, key=lambda i: score(i, game)[1])
    tr, br = REGIONS[game]
    parts = [crop(tq, tr), crop(bq, br), crop(td, tr), crop(bd, br)]
    if game == 'lsl1agi':   # one panel each: the message box
        parts = [parts[1], parts[3]]
    sc = 2
    parts = [p.resize((p.size[0] * sc, p.size[1] * sc), Image.NEAREST) for p in parts]
    if len(parts) == 2:
        W = Image.new('RGB', (parts[0].size[0], parts[0].size[1] + parts[1].size[1] + 10))
        W.paste(parts[0], (0, 0)); W.paste(parts[1], (0, parts[0].size[1] + 10))
    else:
        w0 = max(parts[0].size[0], parts[2].size[0]); h0 = max(parts[0].size[1], parts[1].size[1]); h1 = max(parts[2].size[1], parts[3].size[1])
        W = Image.new('RGB', (w0 + 10 + max(parts[1].size[0], parts[3].size[0]), h0 + 10 + h1))
        W.paste(parts[0], (0, 0)); W.paste(parts[1], (w0 + 10, 0))
        W.paste(parts[2], (0, h0 + 10)); W.paste(parts[3], (w0 + 10, h0 + 10))
    os.makedirs(OUT, exist_ok=True)
    W.save(OUT + 'qemu-font-%s-%s.png' % (game, tag))
    msg = ''
    if game == 'kq1' and 'clut8' in tag:
        a, b = crop(tq, tr), crop(td, tr)
        n = sum(1 for x, y in zip(a.getdata(), b.getdata()) if max(abs(x[i] - y[i]) for i in range(3)) > 8)
        msg = '  title crop: %d of %d px differ >8 levels QEMU vs DOSBox-X' % (n, a.size[0] * a.size[1])
    print(tag, 'ok' + msg)
