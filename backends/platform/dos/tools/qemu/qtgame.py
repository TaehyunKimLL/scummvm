#!/usr/bin/env python3
"""qtgame.py GAME PACKDIR PLAYID CPU "PLAY args" "STEPS" [extra qemu args...]

One game on the QEMU rig: share-GAME (staged engine package + the pack folder), boot to the D: prompt, PLAY --install PLAYID,
PLAY PLAYID <args>, then STEPS (comma separated): wN sleep N s | sNAME screenshot work/GAME-CPU-NAME.png (copied to
~/work/tmp/ko-screenshots/qemu-GAME-CPU-NAME.png) | kKEY monitor sendkey (ret, esc, f1, spc, a, ...) | tTEXT typed text
(\\n = Enter) | mDXxDY relative mouse move | b left click | cCMD DOS command at the prompt after quitting is NOT possible: the game owns the screen.
Last, SCUMMVM.LOG of the run is copied to work/GAME-CPU.log and QEMU is told to quit.
Environment: STAGE (package, default ~/work/tmp/qt-build/stage), BLASTER (default A220 I5 D1 H5 T6), OPL=0 (no adlib)."""
import os, shutil, subprocess, sys, time
base = os.environ.get('QBASE', os.path.expanduser('~/work/tmp/dos-test-qemu'))
here = os.path.dirname(os.path.abspath(__file__))
game, pack, pid, cpu, args, steps = sys.argv[1:7]
extra = sys.argv[7:]
if os.environ.get('OPL', '1') != '0':
    extra = ['-device', 'adlib,audiodev=a0'] + extra
env = dict(os.environ, STAGE=os.environ.get('STAGE', os.path.expanduser('~/work/tmp/qt-build/stage')))
share = subprocess.check_output([here + '/mkshare.sh', game, pack], env=env).decode().strip()
env['SHARE'] = os.path.basename(share)
tag = game + '-' + cpu
if subprocess.call([here + '/boot.sh', cpu, tag] + extra, env=env) != 0:
    sys.exit('boot failed')
sys.path.insert(0, base)
import shot as S
packname = os.path.basename(pack.rstrip('/'))
S.keys('set BLASTER=%s\n' % os.environ.get('BLASTER', 'A220 I5 D1 H5 T6'))
S.keys('cd \\%s\n' % packname)
S.keys('\\SCUMMVM\\PLAY --install %s > \\i.txt\n' % pid)
time.sleep(10)
S.keys('\\SCUMMVM\\PLAY %s -d1 %s > \\p.txt\n' % (pid, args))
shots = []
for st in steps.split(','):
    st = st.strip()
    if not st:
        continue
    k, v = st[0], st[1:]
    if k == 'w':
        time.sleep(float(v))
    elif k == 's':
        png = '%s/work/%s-%s.png' % (base, tag, v)
        S.shot(png)
        d = os.path.expanduser('~/work/tmp/ko-screenshots')
        os.makedirs(d, exist_ok=True)
        shutil.copy(png, '%s/qemu-%s-%s.png' % (d, tag, v))
        shots.append(png)
    elif k == 'k':
        S.mon('sendkey ' + v, 0.3)
    elif k == 'm':   # mDXxDY: relative mouse move (QEMU monitor mouse_move)
        S.mon('mouse_move ' + v.replace('x', ' '), 0.5)
    elif k == 'b':   # b: a left click
        S.mon('mouse_button 1', 0.3)
        S.mon('mouse_button 0', 0.3)
    elif k == 't':
        S.keys(v.replace('\\n', '\n'))
    else:
        sys.exit('bad step ' + st)
for f in ('scummvm.log', 'SCUMMVM.LOG'):
    p = share + '/SCUMMVM/' + f
    if os.path.exists(p):
        shutil.copy(p, '%s/work/%s.log' % (base, tag))
        break
S.mon('quit', 0.5)
print('\n'.join(shots))
