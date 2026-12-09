#!/usr/bin/env python3
"""agi_golden.py: the AGI golden guard (FONT-APPLY-PLAN section 7, E2 phase A0).

Pins what a Korean LSL1 AGI run puts on the 640x400 screen, so that every later phase of the AGI RGB / AA work
(A1 target + RGB back buffer, A2 coverage cells, A3 invalidation) proves it changed nothing on the CLUT8 path.

    python3 -I tools/korean/agi_golden.py record --bin BUILD/scummvm   # write the goldens (once, from a known-good build)
    python3 -I tools/korean/agi_golden.py check  --bin BUILD/scummvm   # CLUT8 default: every pinned pixel byte-identical
    python3 -I tools/korean/agi_golden.py check  --bin BUILD/scummvm --target rgb565
                                                  # an RGB screen: every pinned pixel equals the CLUT8 golden converted
                                                  # through the EGA palette to RGB565 (A1: RGB screen right, text a stencil)
    python3 -I tools/korean/test_agi_golden.py                         # the comparison code and the goldens' consistency

The run is native (Xvfb, SDL surface, scale 1, ScummVM's own Alt+S screenshot, which writes the screen exactly), driven by
xdotool: the engine of this tree has no debug socket. The screens are the ones that stop the game and need no walking: the
title, the thank-you box, the status line and prompt, the menu bar with its pull-down and the highlight moving, the About box,
a Hangul input line and the game's reply box. NOT covered, because the script cannot make them reliable: the inventory screen
(whether Tab opens it in time varies), the text typed on the input line (the composer's state at the shot varies) and the
reply's text (a random insult); they need the socket build of the harness (jamo branch). Lefty's neon sign, the cursor, a passing cat and the title's
sprite animate on their own clock, so each frame is recorded RECORD_RUNS times and only the pixels identical in all runs are
pinned (<frame>.mask.png); `record` fails when a frame keeps fewer than MIN_PINNED pixels. The input is the converted v3 pack
of LSL1 AGI (`--game`, `--data`); its files are hashed into the manifest, so a changed pack is reported as such and not as an
engine regression. Run it with nothing else heavy going on (a slow host shifts the animation, never the pinned text).

Goldens: tools/korean/testdata/agi-golden/<frame>.png (the 640x400 screen as ScummVM saves it), <frame>.mask.png (the pinned
pixels) and MANIFEST.tsv (frame, sha256 of the pinned pixels, their count, and the input files' hashes).
"""

import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
GOLDEN_DIR = os.path.join(HERE, "testdata", "agi-golden")
MANIFEST = os.path.join(GOLDEN_DIR, "MANIFEST.tsv")
W, H = 640, 400

# The 16 EGA entries AGI's palette holds (engines/agi/graphics.cpp PALETTE_EGA, 6 bit entries scaled to 8 bit).
EGA = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170),
       (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]

# The scripted run. Each frame is (name, keys, settle seconds) where keys are xdotool key names, "type:TEXT" (xdotool type)
# or "sleep:N"; the frame is taken after the keys and the settle time. Frames are pinned only where the game cycle waits.
# Pinned places (x0, y0, x1, y1): the text rows AGI draws outside the picture, and the overlay a frame is about (found in the
# recorded frames: the red border runs of the boxes). Everything else is picture or sporadic animation (a passing cat, the neon
# sign's phase) that five recordings do not exhaust, so it is not pinned. None: every pixel that is stable in all recording runs.

TOP = (0, 0, 640, 16)        # the status line, or the menu bar
BOTTOM = (64, 368, 640, 400)  # the input line and the line under it, without the first 4 cells (the cursor / stray key glyph varies there)
BOTTOM_R = (256, 368, 640, 400)  # the same without the first 16 cells: after typing, what the composer shows there varies run to run
STEPS = [
    # (frame, keys, settle seconds, pinned places)
    ("title", [], 14, [(0, 0, 480, 176), BOTTOM]),                              # the logo, waiting for a key (Larry's sprite animates: masked out)
    ("thanks", ["Return"], 9, [TOP, BOTTOM, (64, 136, 560, 216)]),        # "Programmed by" runs on a timer, then the thank-you box
    ("status", ["Return"], 6, [TOP, BOTTOM]),             # Lefty's, Larry standing
    ("menu", ["Escape"], 3, [BOTTOM, (0, 0, 208, 136)]),  # the menu bar and its first pull-down (the cycle waits)
    ("menu-down", ["Down"], 2, [BOTTOM, (0, 0, 208, 136)]),   # the highlight moves (a redraw of two menu lines)
    ("menu-up", ["Up"], 2, [BOTTOM, (0, 0, 208, 136)]),       # and back
    ("about", ["Return"], 3, [TOP, BOTTOM, (128, 72, 496, 250)]),     # the About box without its play-time line (the minute changes)
    ("about-closed", ["Return"], 3, [TOP, BOTTOM]),
    ("input-hangul", ["type:dufthl"], 3, [TOP, BOTTOM_R]),    # 2-set keys composed to Hangul on the input line (the typed text itself is
                                                          # not pinned: the composer's state at the shot varies)
    ("reply-box", ["Return"], 4, [TOP, BOTTOM_R]),   # the answer is a random insult: its length moves the box, so only the rows are pinned
    ("reply-closed", ["Return"], 3, [TOP, BOTTOM_R]),
]
# NEVER send an arrow key outside an open menu: it walks Larry, and the opening of the game then plays on its own clock.

# A frame's pinned pixels: those inside its places that were identical in every one of the RECORD_RUNS recording runs.
RECORD_RUNS = 3
MIN_PINNED = 3000


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read_png_rgb(path):
    """The RGB bytes (W*H*3) of a PNG, whatever its colour type."""
    from PIL import Image
    im = Image.open(path).convert("RGB")
    if im.size != (W, H):
        raise ValueError("%s: %dx%d, not %dx%d" % (path, im.size[0], im.size[1], W, H))
    return im.tobytes()


def write_png_rgb(path, rgb):
    from PIL import Image
    Image.frombytes("RGB", (W, H), rgb).save(path, optimize=True)


def to_565(rgb):
    """RGB888 bytes reduced to the top 5/6/5 bits of each channel (what an RGB565 screen can tell apart), as 888 bytes
    with the low bits zero. ScummVM expands a 565 pixel back by bit replication: the reduction undoes that."""
    out = bytearray(len(rgb))
    for i in range(0, len(rgb), 3):
        out[i] = rgb[i] & 0xF8
        out[i + 1] = rgb[i + 1] & 0xFC
        out[i + 2] = rgb[i + 2] & 0xF8
    return bytes(out)


def places_mask(places):
    """Bytes W*H, 1 inside any of the rectangles (x0, y0, x1, y1) of @p places; all 1 for None."""
    if places is None:
        return bytes([1]) * (W * H)
    m = bytearray(W * H)
    for x0, y0, x1, y1 in places:
        for y in range(max(y0, 0), min(y1, H)):
            m[y * W + max(x0, 0):y * W + min(x1, W)] = bytes([1]) * (min(x1, W) - max(x0, 0))
    return bytes(m)


def stable_mask(runs, places=None):
    """Bytes W*H, 1 where the pixel is inside @p places and identical in every one of @p runs (RGB frames of the same step)."""
    first = runs[0]
    m = bytearray(places_mask(places))
    for p in range(W * H):
        if m[p]:
            px = first[p * 3:p * 3 + 3]
            if not all(r[p * 3:p * 3 + 3] == px for r in runs[1:]):
                m[p] = 0
    return bytes(m)


def masked(rgb, mask):
    """The pinned pixels of @p rgb, in order (what the manifest hashes and what a comparison looks at)."""
    return b"".join(rgb[p * 3:p * 3 + 3] for p in range(W * H) if mask[p])


def diff_stats(a, b, mask):
    """(count of differing pinned pixels, bounding box (x0, y0, x1, y1) or None) of two RGB frames."""
    n = 0
    x0 = y0 = 1 << 30
    x1 = y1 = -1
    for p in range(W * H):
        if mask[p] and a[p * 3:p * 3 + 3] != b[p * 3:p * 3 + 3]:
            n += 1
            x, y = p % W, p // W
            x0, y0, x1, y1 = min(x0, x), min(y0, y), max(x1, x), max(y1, y)
    return n, ((x0, y0, x1, y1) if n else None)


def compare_frame(golden_rgb, actual_rgb, target, mask):
    """None when the frame matches on the pinned pixels, else a one-line reason. clut8: byte-identical RGB. rgb565: equal
    after reducing both to RGB565 (the golden is the CLUT8 frame; its colours are EGA entries, so the reduction is the
    conversion an RGB screen of the same indices must show)."""
    if target == "rgb565":
        golden_rgb, actual_rgb = to_565(golden_rgb), to_565(actual_rgb)
    elif target != "clut8":
        raise ValueError("target %s" % target)
    n, box = diff_stats(golden_rgb, actual_rgb, mask)
    return None if not n else "%d pinned pixels differ, box %s" % (n, box)


def write_mask(path, mask):
    from PIL import Image
    Image.frombytes("L", (W, H), bytes(255 if v else 0 for v in mask)).convert("1").save(path)


def read_mask(path):
    from PIL import Image
    return bytes(1 if v else 0 for v in Image.open(path).convert("L").tobytes())


def read_manifest(path=MANIFEST):
    """{frame: (sha256 of the pinned pixels, pinned pixel count)} and {input file: sha256}."""
    frames, inputs = {}, {}
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if line.startswith("#input\t"):
                _, k, h = line.split("\t")
                inputs[k] = h
            elif line and not line.startswith("#"):
                c = line.split("\t")
                frames[c[0]] = (c[1], int(c[2]))
    return frames, inputs


# ---- the run ---------------------------------------------------------------------------------------------------------------

def input_hashes(game, data):
    h = {}
    for root, rel in ((game, "game"), (data, "data")):
        for dp, _, fs in os.walk(root):
            for fn in sorted(fs):
                p = os.path.join(dp, fn)
                if fn.upper().startswith("VOL.") or "/ko/" in p or fn.upper() == "NEODG16.SVF":
                    h["%s/%s" % (rel, os.path.relpath(p, root))] = sha(open(p, "rb").read())
    return h


class Session:
    def __init__(self, binary, game, data, out, target):
        self.out = out
        os.makedirs(out)
        self.shots = os.path.join(out, "shots")
        os.makedirs(self.shots)
        ini = ["[scummvm]", "autosave_period=0", "screenshotpath=" + self.shots, "", "[lsl1agi]", "engineid=agi", "gameid=lsl1",
               "path=" + game, "extrapath=" + data, "savepath=" + out, "language=ko", "platform=pc", "render_target=" + target]
        with open(os.path.join(out, "run.ini"), "w") as f:
            f.write("\n".join(ini) + "\n")
        self.disp = ":%d" % (400 + os.getpid() % 300)
        self.xvfb = subprocess.Popen(["Xvfb", self.disp, "-screen", "0", "1600x1000x24"], stdout=subprocess.DEVNULL,
                                     stderr=subprocess.DEVNULL, start_new_session=True)
        time.sleep(3)
        self.env = dict(os.environ, DISPLAY=self.disp, SDL_AUDIODRIVER="dummy")
        self.log = open(os.path.join(out, "run.log"), "w")
        self.proc = None
        self.win = None
        try:
            # ScummVM's start sometimes stalls in its forked graphics probe (a 387x100 window that never becomes the game):
            # such a start is killed and made again, as the earlier native runs did.
            for attempt in range(4):
                self.proc = subprocess.Popen([binary, "-c", os.path.join(out, "run.ini"), "--gfx-mode=surfacesdl",
                                              "--scale-factor=1", "--no-aspect-ratio", "-d1", "--debugflags=Text", "lsl1agi"], env=self.env,
                                             stdin=subprocess.PIPE, stdout=self.log, stderr=subprocess.STDOUT,
                                             start_new_session=True)
                for _ in range(40):
                    # the display is ours alone: the game's window is the one of class scummvm, 640x400
                    r = subprocess.run(["xdotool", "search", "--class", "scummvm"], env=self.env, capture_output=True, text=True)
                    for w in r.stdout.split():
                        g = subprocess.run(["xdotool", "getwindowgeometry", w], env=self.env, capture_output=True, text=True)
                        if "%dx%d" % (W, H) in g.stdout:
                            self.win = w
                    if self.win or self.proc.poll() is not None:
                        break
                    time.sleep(0.5)
                if self.win:
                    break
                self._kill(self.proc)
            if not self.win:
                raise RuntimeError("no game window after 4 starts: see %s" % self.log.name)
            subprocess.run(["xdotool", "windowfocus", self.win], env=self.env, capture_output=True)
            subprocess.run(["xdotool", "mousemove", "--window", self.win, "300", "200"], env=self.env, capture_output=True)
        except BaseException:
            self.close()
            raise

    @staticmethod
    def _kill(proc):
        """Stop a process we started and the processes it forked (its own session)."""
        if proc is None:
            return
        try:
            os.killpg(proc.pid, 15)
        except ProcessLookupError:
            pass
        try:
            proc.wait(10)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(proc.pid, 9)
            except ProcessLookupError:
                pass

    def key(self, name):
        subprocess.run(["xdotool", "key", "--delay", "100", name], env=self.env, check=True, timeout=30)

    def console(self, lines, settle=1.5):
        """Opens ScummVM's debugger (Ctrl+Alt+D; it reads its commands from stdin) and runs @p lines, the last one `cont`."""
        subprocess.run(["xdotool", "key", "ctrl+alt+d"], env=self.env, check=True, timeout=30)
        time.sleep(settle)
        for l in lines:
            self.proc.stdin.write((l + "\n").encode())
            self.proc.stdin.flush()
            time.sleep(0.5)

    def type(self, text):
        subprocess.run(["xdotool", "type", "--delay", "150", text], env=self.env, check=True, timeout=60)

    def shot(self, tag):
        n = len(os.listdir(self.shots))
        for _ in range(8):
            subprocess.run(["xdotool", "key", "alt+s"], env=self.env, check=True, timeout=30)
            time.sleep(2.5)
            files = sorted(os.listdir(self.shots))
            if len(files) > n:
                return os.path.join(self.shots, files[-1])
        raise RuntimeError("no screenshot for " + tag)

    def close(self):
        self._kill(self.proc)
        self._kill(self.xvfb)
        self.log.close()


def run_frames(binary, game, data, out, target, only=None):
    """Play STEPS; returns {name: rgb bytes}."""
    s = Session(binary, game, data, out, target)
    frames = {}
    try:
        for name, keys, settle, _ in STEPS:
            for k in keys:
                if k.startswith("type:"):
                    s.type(k[5:])
                elif k.startswith("console:"):
                    s.console(k[8:].split(";"))
                elif k.startswith("sleep:"):
                    time.sleep(float(k[6:]))
                else:
                    s.key(k)
            time.sleep(settle)
            frames[name] = read_png_rgb(s.shot(name))
    finally:
        s.close()
    return frames


def cmd_record(a):
    out = tempfile.mkdtemp(prefix="agigolden-", dir=a.tmp)
    runs = [run_frames(a.bin, a.game, a.data, os.path.join(out, "run%d" % i), "clut8") for i in range(RECORD_RUNS)]
    os.makedirs(GOLDEN_DIR, exist_ok=True)
    ih = input_hashes(a.game, a.data)
    short = []
    with open(MANIFEST, "w", encoding="utf-8") as f:
        f.write("# frame\tsha256(pinned pixels)\tpinned pixels (of %d)\n" % (W * H))
        for name, _, _, places in STEPS:
            frames = [r[name] for r in runs]
            mask = stable_mask(frames, places)
            n = sum(mask)
            write_png_rgb(os.path.join(GOLDEN_DIR, name + ".png"), frames[0])
            write_mask(os.path.join(GOLDEN_DIR, name + ".mask.png"), mask)
            f.write("%s\t%s\t%d\n" % (name, sha(masked(frames[0], mask)), n))
            print("%-18s pinned %6d px (%.1f%%)" % (name, n, 100.0 * n / (W * H)))
            if n < MIN_PINNED:
                short.append(name)
        for k in sorted(ih):
            f.write("#input\t%s\t%s\n" % (k, ih[k]))
    print("recorded %d frames in %s (runs: %s)" % (len(STEPS), GOLDEN_DIR, out))
    if short:
        print("FAIL: fewer than %d pinned pixels: %s (the script did not reach that screen reliably)" % (MIN_PINNED, short))
        return 1
    return 0


def cmd_check(a):
    gold, want = read_manifest()
    got = input_hashes(a.game, a.data)
    if want != got:
        print("INPUT CHANGED: the pack is not the one the goldens were recorded from (not an engine result):")
        for k in sorted(set(want) | set(got)):
            if want.get(k) != got.get(k):
                print("  ", k)
        return 2
    out = tempfile.mkdtemp(prefix="agigolden-", dir=a.tmp)
    # A scripted native run is not exact: now and then the game is a step ahead (the menu key lost, Larry in the next room). A frame
    # that differs is therefore tried again in up to ATTEMPTS whole runs and passes when any run matches; a real change in what
    # AGI draws differs in every run.
    pending = [n for n, _, _, _ in STEPS]
    result = {}
    for attempt in range(1, a.attempts + 1):
        frames = run_frames(a.bin, a.game, a.data, os.path.join(out, "run%d" % attempt), a.target)
        for name in list(pending):
            mask = read_mask(os.path.join(GOLDEN_DIR, name + ".mask.png"))
            g = read_png_rgb(os.path.join(GOLDEN_DIR, name + ".png"))
            why = compare_frame(g, frames[name], a.target, mask)
            if sum(mask) != gold[name][1] or sha(masked(g, mask)) != gold[name][0]:
                why = "the golden itself does not match MANIFEST.tsv (%s)" % (why or "pixels equal")
            if why:
                write_png_rgb(os.path.join(out, "actual%d-%s.png" % (attempt, name)), frames[name])
                result[name] = (why, attempt)
            else:
                result[name] = (None, attempt)
                pending.remove(name)
        if not pending:
            break
    for name, _, _, _ in STEPS:
        why, attempt = result[name]
        if why:
            print("FAIL  %-18s %s (all %d runs; actual%d-%s.png in %s)" % (name, why, a.attempts, attempt, name, out))
        else:
            print("ok    %-18s %6d pinned px (run %d)" % (name, gold[name][1], attempt))
    print("agi_golden %s: %s (runs: %s)" % (a.target, "PASS" if not pending else "FAIL %d frame(s)" % len(pending), out))
    return 1 if pending else 0


def main(argv):
    p = argparse.ArgumentParser()
    p.add_argument("mode", choices=["record", "check"])
    p.add_argument("--bin", default=os.path.expanduser("~/work/tmp/font-apply-engine-build/scummvm"))
    p.add_argument("--game", default=os.path.expanduser("~/work/tmp/maps-v3-run/lsl1agi/v3.pack/LSL1AGI/GAMES/LSL1AGI"))
    p.add_argument("--data", default=os.path.expanduser("~/work/tmp/maps-v3-run/data"))
    p.add_argument("--target", choices=["clut8", "rgb565"], default="clut8")
    p.add_argument("--attempts", type=int, default=5, help="whole runs a differing frame may be retried in (check)")
    p.add_argument("--tmp", default=os.path.expanduser("~/work/tmp/font-apply-agi-golden"))
    a = p.parse_args(argv)
    os.makedirs(a.tmp, exist_ok=True)
    return cmd_record(a) if a.mode == "record" else cmd_check(a)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
