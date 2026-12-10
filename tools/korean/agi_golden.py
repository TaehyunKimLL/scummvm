#!/usr/bin/env python3
"""agi_golden.py: the AGI golden guard (FONT-APPLY-PLAN section 7, E2 phase A0).

Pins what a Korean LSL1 AGI run puts on the 640x400 screen, so that every later phase of the AGI RGB / AA work
(A1 target + RGB back buffer, A2 coverage cells, A3 invalidation) proves it changed nothing on the CLUT8 path.

    python3 -I tools/korean/agi_golden.py record --bin BUILD/scummvm   # write the goldens (once, from a known-good build)
    python3 -I tools/korean/agi_golden.py check  --bin BUILD/scummvm   # CLUT8 default: every pinned pixel byte-identical
    python3 -I tools/korean/agi_golden.py check  --bin BUILD/scummvm --target auto
                                                  # the native default (render_target unset): must resolve to a CLUT8 screen
    python3 -I tools/korean/agi_golden.py check  --bin BUILD/scummvm --target rgb565
                                                  # an RGB screen: run.log must say RGB565 and a 500 KB back buffer, and every
                                                  # pinned pixel must EQUAL the CLUT8 golden expanded to RGB565 (nothing reduced)
    python3 -I tools/korean/agi_golden.py record|check --aa --bin BUILD/scummvm --game NEW_PACK/GAMES/LSL1AGI --data EXTRA
                                                  # the AA map (T18 pack: [font:rgb] chain of 2 bpp faces): goldens recorded NATIVELY on
                                                  # rgb565 (testdata/agi-golden-aa), compared exactly; --game/--data = that pack
    python3 -I tools/korean/agi_golden.py gallery --bin ... --target rgb555 --out DIR
                                                  # one run per set on any target, frames kept for looking at (nothing compared)
    python3 -I tools/korean/test_agi_golden.py                         # the comparison code and the goldens' consistency

The run is native (Xvfb, SDL surface, scale 1, ScummVM's own Alt+S screenshot, which writes the screen exactly), driven by
xdotool: the engine of this tree has no debug socket and ENABLE_EVENTRECORDER is off in this build (a recorder build would need
a second full configure and build; not done), so the driving is NOT deterministic in time. What keeps the guard honest:
every frame of a check comes from ONE run (a run passes only when all its frames match; frames of different runs are never
mixed), and a failed run is repeated whole, up to --attempts times, because a scripted native run is now and then a step ahead
or behind (a lost key, Larry walking). A regression changes the pinned pixels in every run; a desync does not. The screens are
the ones that stop the game and need no walking: the title, the thank-you box, the status line and prompt, the menu bar with its
pull-down and the highlight moving, the About box, the inventory, a Hangul input line (typed, committed with a space) and the
game's reply box. The steps are played in two sets (SCREENS, TYPING), each from its own start: the typing sets's input line flakes under host load
and must not drag the screens down. A3 coverage: every frame is also an invalidation case on an RGB screen (a stale text cell shows as a
difference from the CLUT8 golden): the menu bar over the status text and its restore (menu, about-closed), the inventory text screen
over the picture (clearDisplay), the input line typed, erased and retyped, the reply box over the picture and its close. A binary with
the invalidation hooks removed fails this guard in every run. Lefty's neon sign, the cursor, a passing cat and the title's sprite animate on their own clock, so each
frame is recorded RECORD_RUNS times and only the pixels identical in all runs inside the frame's places are pinned
(<frame>.mask.png). `record` fails when a deterministic frame keeps fewer than MIN_PINNED pixels; a frame that cannot be
made reliable is marked `nondeterministic` in MANIFEST.tsv (column 4) and is not compared. The input is the converted v3 pack
of LSL1 AGI (`--game`, `--data`); its files are hashed into the manifest, so a changed pack is reported as such and not as an
engine regression. Every run's run.log is checked for the screen format the engine says it opened (the "AGI screen format"
line, -d1 --debugflags=Text): without it an RGB run could silently be a CLUT8 screen and pass.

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
AA_GOLDEN_DIR = os.path.join(HERE, "testdata", "agi-golden-aa")  # --aa: goldens of the AA map, recorded natively on rgb565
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
STRAY = "input-line cells 1-5 (x < 96) not pinned: control-key echo glyphs (the CP437 control codes of Escape/Tab/Return) land there, how many depends on key timing"
BOTTOM = (96, 368, 640, 400)  # the input line and the line under it, without its first 5 cells (STRAY)
INPUT = (16, 368, 640, 400)   # the same with the typed text (the prompt's first cell excepted)
# The steps are played in two SETS, each from its own start of the game (a run is one frame set; a failed run is repeated whole):
# the screens (no typing: they flake rarely) and the typing (key timing under load makes the input line flake; it must not drag the
# screens down with it). A set passes when one run matches all of its frames.
SCREENS = [
    # (frame, keys, settle seconds, pinned places)
    ("status", [], 4, [TOP, BOTTOM]),             # Lefty's, Larry standing (reached by wait_for_lefty(): Return until the anchor shows)
    ("menu", ["Escape"], 3, [BOTTOM, (0, 0, 208, 124)]),  # the menu bar and its first pull-down (the cycle waits)
    ("menu-down", ["Down"], 2, [BOTTOM, (0, 0, 208, 124)]),   # the highlight moves (a redraw of two menu lines)
    ("menu-up", ["Up"], 2, [BOTTOM, (0, 0, 208, 124)]),       # and back
    ("about", ["Return"], 3, [TOP, BOTTOM, (128, 72, 496, 250)]),     # the About box without its play-time line (the minute changes)
    ("about-closed", ["Return"], 3, [TOP, BOTTOM]),
    ("inventory", ["inventory!"], 3, [TOP, BOTTOM, (0, 16, 640, 368)]),   # the inventory screen (a text screen that waits for a key)
    ("inventory-closed", ["Return"], 3, [TOP, BOTTOM]),
]
TYPING = [
    # 2-set keys composed to Hangul on the input line and committed with a space: the typed text is pinned (INPUT)
    ("input-hangul", ["type:dufthl "], 5, [TOP, INPUT]),
    # A3 (stale text): erasing redraws cells that held text; no ghost of the erased syllables may stay
    ("input-erased", ["BackSpace", "sleep:0.5"] * 8, 4, [TOP, BOTTOM]),   # the whole line (however the composer counts jamo): empty
    # the reply box over the picture (the text of the answer is the game's, and here the same every run): the box and the rows
    # outside the picture are pinned, not the picture around it (the cat wanders there)
    ("reply-box", ["type:dufthl ", "sleep:2", "Return"], 4, [TOP, (192, 168, 330, 204), BOTTOM]),   # the box (rows 168-204: above them the neon sign changes phase) 's left part ("그게 뭔데:"): what is echoed after it, and so the box's width, varies with the composer
    ("reply-closed", ["Return"], 3, [TOP, BOTTOM]),
]
STEPS = SCREENS + TYPING
SETS = [("screens", SCREENS), ("typing", TYPING)]
# Frames the script cannot make reliable, said so in MANIFEST.tsv (never compared): the title sequence runs on the game's own
# clock, which a loaded host stretches, and the scene it shows when the first key comes (logo, thank-you box over the polygons,
# the demo alley) varies with it. What is checked from the first stable frame on is reached by wait_for_lefty().
# Frames taken with the input line free (no box, no menu open): the keys that led there leave control-key echo glyphs on it (their number
# depends on key timing), so the line is erased (BackSpace) after the keys and before the frame, EVERY time, not once at the start.
CLEAN_BEFORE = ("status", "about-closed", "inventory-closed", "reply-closed")
NONDETERMINISTIC = {
    "title": "the intro's timeline depends on host load: logo, thank-you box and polygon scene change places run to run",
    "thanks": "which intro scene the first Return interrupts depends on the same timeline",
}
ANCHOR = os.path.join(GOLDEN_DIR, "anchor-lefty.png")  # Lefty's with Larry standing: where the intro's Returns end
# NEVER send an arrow key outside an open menu: it walks Larry, and the opening of the game then plays on its own clock.

# A frame's pinned pixels: those inside its places that were identical in every one of the RECORD_RUNS recording runs.
RECORD_RUNS = 3
ANCHOR_SIMILARITY = 0.85  # of the picture area, within 12 per channel (the neon sign, a cat and Larry's feet are the rest)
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


def expand_565(rgb):
    """RGB888 bytes as an RGB565 screen shows them: each channel cut to 5/6/5 bits and expanded back by bit replication (what
    ScummVM writes into a screenshot of an RGB565 screen). 170 -> 0xAD, 85 -> 0x52; idempotent."""
    out = bytearray(len(rgb))
    for i in range(0, len(rgb), 3):
        r, g, b = rgb[i] >> 3, rgb[i + 1] >> 2, rgb[i + 2] >> 3
        out[i] = (r << 3) | (r >> 2)
        out[i + 1] = (g << 2) | (g >> 4)
        out[i + 2] = (b << 3) | (b >> 2)
    return bytes(out)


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


RGB_TARGETS = ("rgb565", "rgb555", "rgb888")


def compare_frame(golden_rgb, actual_rgb, target, mask, exact=False):
    """None when the frame matches on the pinned pixels, else a one-line reason. clut8 and auto (the native default, a CLUT8
    screen): byte-identical RGB. rgb565: the actual frame, as it is, equals the golden expanded to RGB565 (the golden is the
    CLUT8 frame, whose colours are EGA entries; an RGB screen of the same indices must show exactly their 565 colours)."""
    if exact:
        pass  # a golden recorded natively on this target (the AA map): byte-identical, nothing expanded
    elif target == "rgb565":
        golden_rgb = expand_565(golden_rgb)
    elif target not in ("clut8", "auto"):
        raise ValueError("target %s: only rgb565 compares against the CLUT8 golden, others need --exact goldens" % target)
    n, box = diff_stats(golden_rgb, actual_rgb, mask)
    return None if not n else "%d pinned pixels differ, box %s" % (n, box)


FORMAT_LINE = "Hi-res text: AGI screen format "


def check_format_line(log_path, target, aa=False):
    """None when run.log says the screen the target needs was opened, else the reason. clut8 and auto: a CLUT8 screen and no
    back buffer (auto resolves to CLUT8 for this pack: its map has no anti-aliased face); rgb565: an RGB565 screen, the
    rgb565 target and the 500 KB back buffer (640x400x2)."""
    line = None
    with open(log_path, errors="replace") as f:
        for l in f:
            if FORMAT_LINE in l:
                line = l.strip()
    if line is None:
        return "run.log has no '%s...' line: the engine did not open the hi-res text screen (or it is not this build)" % FORMAT_LINE
    rest = line[line.index(FORMAT_LINE) + len(FORMAT_LINE):]
    if target == "auto" and aa:
        # the AA pack with render_target unset: the native default must resolve to RGB565 (G7 B1), not to the 1 bpp CLUT8 chain
        ok = rest.startswith("RGB565") and "for render target rgb565" in rest and "RGB back buffer 500 KB" in rest
    elif target == "rgb565":
        ok = rest.startswith("RGB565") and "for render target rgb565" in rest and "RGB back buffer 500 KB" in rest
    elif target in RGB_TARGETS:
        # SDL names the 15-bit format ARGB1555; an rgb888 request on a backend that offers no 888 screen runs as the format it got
        names = {"rgb555": ("RGB555", "ARGB1555"), "rgb888": ("RGB888", "ARGB8888", "XRGB8888")}.get(target, (target.upper(),))
        ok = rest.upper().startswith(names) and ("for render target %s" % target) in rest and "RGB back buffer 0 KB" not in rest
    else:
        ok = rest.startswith("CLUT8 ") and "for render target clut8" in rest and "RGB back buffer 0 KB" in rest
    return None if ok else "run.log screen format is not the one %s needs: %s" % (target, line)


def write_mask(path, mask):
    from PIL import Image
    Image.frombytes("L", (W, H), bytes(255 if v else 0 for v in mask)).convert("1").save(path)


def read_mask(path):
    from PIL import Image
    return bytes(1 if v else 0 for v in Image.open(path).convert("L").tobytes())


def read_manifest(path=None):
    """{frame: (sha256 of the pinned pixels, pinned pixel count, status)} and {input file: sha256}. status is "pinned" or
    "nondeterministic: <why>" (such a frame is not compared)."""
    frames, inputs = {}, {}
    with open(path or MANIFEST, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            if line.startswith("#input\t"):
                _, k, h = line.split("\t")
                inputs[k] = h
            elif line and not line.startswith("#"):
                c = line.split("\t")
                frames[c[0]] = (c[1], int(c[2]), c[3].split(";")[0].strip())  # after ";": a note (what is not pinned, and why)
    return frames, inputs


# ---- the run ---------------------------------------------------------------------------------------------------------------

AA_DATA_FACES = ("SPOQB16J.SVF", "DIYGB16J.SVF", "NEODG16A.SVF")  # the shared faces the AA pack's chains name with data:


def input_hashes(game, data, aa=False):
    """sha256 of every file the goldens depend on. aa: also the shared data: faces of the AA map's chains (the AA goldens' own
    manifest pins them; testdata/agi-golden-aa/INPUTS.md says where they come from)."""
    h = {}
    for root, rel in ((game, "game"), (data, "data")):
        for dp, _, fs in os.walk(root):
            for fn in sorted(fs):
                p = os.path.join(dp, fn)
                if fn.upper().startswith("VOL.") or "/ko/" in p or fn.upper() == "NEODG16.SVF" or (aa and rel == "data" and fn.upper() in AA_DATA_FACES):
                    h["%s/%s" % (rel, os.path.relpath(p, root))] = sha(open(p, "rb").read())
    return h


class Session:
    def __init__(self, binary, game, data, out, target):
        self.out = out
        os.makedirs(out)
        self.shots = os.path.join(out, "shots")
        os.makedirs(self.shots)
        ini = ["[scummvm]", "autosave_period=0", "screenshotpath=" + self.shots, "", "[lsl1agi]", "engineid=agi", "gameid=lsl1",
               "path=" + game, "extrapath=" + data, "savepath=" + out, "language=ko", "platform=pc"] + (["render_target=" + target] if target != "auto" else [])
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

    def wait_game_start(self, extra):
        """Waits for the engine's own 'Running AGI script' line in run.log (the game's clock starts there, not at the window), then
        @p extra seconds. The title sequence (logo, then the thank-you box that waits for a key, about 20 s after the script
        starts) runs on that clock: a key sent before the box is up skips the whole intro to a different scene."""
        for _ in range(600):
            with open(self.log.name, errors="replace") as f:
                if "Running AGI script" in f.read():
                    time.sleep(extra)
                    return
            if self.proc.poll() is not None:
                break
            time.sleep(0.2)
        raise RuntimeError("the game did not start: see %s" % self.log.name)

    def grab(self):
        """The game window straight from the X server (not ScummVM's screenshot: this is for finding where the game is)."""
        from PIL import ImageGrab
        geo = subprocess.run(["xdotool", "getwindowgeometry", self.win], env=self.env, capture_output=True, text=True).stdout
        pos = [l for l in geo.splitlines() if "Position" in l][0].split(":")[1].split("(")[0].strip().split(",")
        x, y = int(pos[0]), int(pos[1])
        return ImageGrab.grab(xdisplay=self.disp, bbox=(x, y, x + W, y + H)).convert("RGB")

    def wait_for_lefty(self, tries=40):
        """Presses Return (it interrupts whatever intro scene runs) until the screen is Lefty's with Larry standing, the place the
        timed intro ends in, whatever the host's speed made the intro do. The anchor is the picture area of ANCHOR."""
        from PIL import Image
        ref = Image.open(ANCHOR).convert("RGB").crop((0, 16, W, 352)).tobytes()
        for _ in range(tries):
            cur = self.grab().crop((0, 16, W, 352)).tobytes()
            same = sum(1 for i in range(0, len(ref), 3)
                       if abs(cur[i] - ref[i]) < 12 and abs(cur[i + 1] - ref[i + 1]) < 12 and abs(cur[i + 2] - ref[i + 2]) < 12)
            if same / (len(ref) / 3.0) >= ANCHOR_SIMILARITY:
                return
            self.key("Return")
            time.sleep(2.5)
        raise RuntimeError("Lefty's not reached after %d Returns" % tries)

    def open_inventory(self, tries=3):
        """Tab, and wait for the (white) inventory text screen; only when it has not come within 8 s is Tab sent again (a Tab sent
        while the game is busy is lost, in about a third of the runs on a loaded host; a second Tab on an open inventory would close it)."""
        for _ in range(tries):
            self.key("Tab")
            for _ in range(16):
                time.sleep(0.5)
                px = self.grab().crop((0, 40, W, 360)).tobytes()
                if sum(1 for i in range(0, len(px), 3) if px[i] > 240 and px[i + 1] > 240 and px[i + 2] > 240) > 0.9 * len(px) / 3:
                    return
        raise RuntimeError("the inventory did not open")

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


def run_frames(binary, game, data, out, target, steps=None):
    """Play @p steps (default STEPS) in one run; returns {name: rgb bytes}."""
    steps = steps or STEPS
    s = Session(binary, game, data, out, target)
    frames = {}
    try:
        s.wait_game_start(0)
        s.wait_for_lefty()
        # the Returns that brought us here may have left stray control glyphs on the input line (how many depends on the timing):
        # erase it, so every run starts from the same empty line
        for _ in range(8):
            s.key("BackSpace")
            time.sleep(0.3)
        for name, keys, settle, _ in steps:
            for k in keys:
                if k.startswith("type:"):
                    s.type(k[5:])
                elif k.startswith("console:"):
                    s.console(k[8:].split(";"))
                elif k == "inventory!":
                    s.open_inventory()
                elif k.startswith("sleep:"):
                    time.sleep(float(k[6:]))
                else:
                    s.key(k)
            if name in CLEAN_BEFORE:
                time.sleep(1.0)
                for _ in range(6):
                    s.key("BackSpace")
                    time.sleep(0.3)
            time.sleep(settle)
            frames[name] = read_png_rgb(s.shot(name))
    finally:
        s.close()
    return frames


def cmd_record(a):
    out = tempfile.mkdtemp(prefix="agigolden-", dir=a.tmp)
    runs = {}  # frame name -> [rgb of each recording run]
    for setname, steps in SETS:
        for i in range(RECORD_RUNS):
            d = os.path.join(out, "%s%d" % (setname, i))
            frames = run_frames(a.bin, a.game, a.data, d, a.target if a.aa else "clut8", steps)
            for name, rgb in frames.items():
                runs.setdefault(name, []).append(rgb)
            why = None if a.no_format_check else check_format_line(os.path.join(d, "run.log"), a.target if a.aa else "clut8")
            if why:
                print("FAIL: " + why)
                return 1
    os.makedirs(GOLDEN_DIR, exist_ok=True)
    ih = input_hashes(a.game, a.data, a.aa)
    short = []
    with open(MANIFEST, "w", encoding="utf-8") as f:
        f.write("# frame\tsha256(pinned pixels)\tpinned pixels (of %d)\tstatus (pinned | nondeterministic: why)\n" % (W * H))
        for name, _, _, places in STEPS:
            frames = runs[name]
            mask = stable_mask(frames, places)
            n = sum(mask)
            write_png_rgb(os.path.join(GOLDEN_DIR, name + ".png"), frames[0])
            write_mask(os.path.join(GOLDEN_DIR, name + ".mask.png"), mask)
            if n < MIN_PINNED:
                # not reliable: say so in the manifest instead of pinning a handful of pixels
                f.write("%s\t-\t%d\tnondeterministic: %d pixels identical in %d runs (< %d)\n" % (name, n, n, RECORD_RUNS, MIN_PINNED))
                short.append(name)
            else:
                f.write("%s\t%s\t%d\tpinned%s\n" % (name, sha(masked(frames[0], mask)), n, "" if name == "input-hangul" else "; " + STRAY))
            print("%-18s pinned %6d px (%.1f%%)%s" % (name, n, 100.0 * n / (W * H), "  NONDETERMINISTIC" if n < MIN_PINNED else ""))
        for name in sorted(NONDETERMINISTIC):
            f.write("%s\t-\t0\tnondeterministic: %s\n" % (name, NONDETERMINISTIC[name]))
        for k in sorted(ih):
            f.write("#input\t%s\t%s\n" % (k, ih[k]))
    print("recorded %d frames in %s (runs: %s)" % (len(STEPS), GOLDEN_DIR, out))
    if short:
        print("NOTE: marked nondeterministic in MANIFEST.tsv, not compared: %s" % short)
    return 0


def cmd_gallery(a):
    """One run of every set on --target: the frames (and run.log) are kept in --out for looking at, nothing is compared."""
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    rc = 0
    for setname, steps in SETS:
        d = os.path.join(out, "%s-%s" % (a.target, setname))
        shutil.rmtree(d, ignore_errors=True)
        try:
            frames = run_frames(a.bin, a.game, a.data, d, a.target, steps)
        except (RuntimeError, subprocess.SubprocessError) as e:
            print("%s %s: no frame set (%s)" % (a.target, setname, e))
            rc = 1
            continue
        for name, rgb in frames.items():
            write_png_rgb(os.path.join(out, "%s-%s.png" % (a.target, name)), rgb)
        print("%s %s: %d frames; format: %s" % (a.target, setname, len(frames), check_format_line(os.path.join(d, "run.log"), a.target, a.aa) or "ok"))
    return rc


def cmd_check(a):
    gold, want = read_manifest()
    got = input_hashes(a.game, a.data, a.aa)
    if want != got:
        print("INPUT CHANGED: the pack is not the one the goldens were recorded from (not an engine result):")
        for k in sorted(set(want) | set(got)):
            if want.get(k) != got.get(k):
                print("  ", k)
        return 2
    out = tempfile.mkdtemp(prefix="agigolden-", dir=a.tmp)
    for n in sorted(gold):
        if gold[n][2] != "pinned":
            print("skip  %-18s %s" % (n, gold[n][2]))
    # One run = one frame set. A run passes when EVERY frame of its set matches its golden and run.log shows the right screen; a
    # failed run is thrown away whole and played again (up to --attempts runs): a scripted native run is now and then a step ahead
    # or behind, a regression changes the pinned pixels in every run. Frames of different runs are never combined. The sets
    # (SETS) are played apart, each from its own start of the game.
    rc = 0
    for setname, steps in SETS:
        if check_set(a, gold, setname, steps, out):
            rc = 1
    print("agi_golden %s: %s" % (a.target, "PASS" if not rc else "FAIL"))
    return rc


def check_set(a, gold, setname, steps, out):
    """0 when one run of @p steps matched every pinned frame, else 1."""
    todo = [n for n, _, _, _ in steps if gold[n][2] == "pinned"]
    if not todo:
        raise SystemExit("agi_golden: no pinned frame in set %s (MANIFEST.tsv unreadable?)" % setname)
    last = None
    for attempt in range(1, a.attempts + 1):
        d = os.path.join(out, "%s-run%d" % (setname, attempt))
        try:
            frames = run_frames(a.bin, a.game, a.data, d, a.target, steps)
        except (RuntimeError, subprocess.SubprocessError) as e:
            print("%s run %d: no frame set (%s)" % (setname, attempt, e))
            last = [("(run)", str(e))]
            continue
        fails = []
        why = check_format_line(os.path.join(d, "run.log"), a.target, a.aa)
        if why:
            fails.append(("(screen format)", why))
        for name in todo:
            mask = read_mask(os.path.join(GOLDEN_DIR, name + ".mask.png"))
            g = read_png_rgb(os.path.join(GOLDEN_DIR, name + ".png"))
            why = compare_frame(g, frames[name], a.target, mask, exact=a.aa)
            if sum(mask) != gold[name][1] or sha(masked(g, mask)) != gold[name][0]:
                why = "the golden itself does not match MANIFEST.tsv (%s)" % (why or "pixels equal")
            if why:
                write_png_rgb(os.path.join(d, "actual-%s.png" % name), frames[name])
                fails.append((name, why))
        print("%s run %d: %s" % (setname, attempt, "all %d frames match" % len(todo) if not fails else "%d failure(s)" % len(fails)))
        last = fails
        for name, why in fails:
            print("   FAIL  %-18s %s" % (name, why))
        if not fails:
            print("set %s: PASS (attempts used %d of %s, %d frames, %s)" % (setname, attempt, a.attempts, len(todo), out))
            return 0
        if any(n == "(screen format)" for n, _ in fails):
            break  # the wrong screen is not a desync: another run says the same
    print("set %s: FAIL (attempts used %d of %s, last: %s; runs in %s)" % (setname, attempt, a.attempts, [n for n, _ in last], out))
    return 1


def main(argv):
    p = argparse.ArgumentParser()
    p.add_argument("mode", choices=["record", "check", "gallery"])
    p.add_argument("--bin", default=os.path.expanduser("~/work/tmp/font-apply-engine-build/scummvm"))
    p.add_argument("--game", default=os.path.expanduser("~/work/tmp/maps-v3-run/lsl1agi/v3.pack/LSL1AGI/GAMES/LSL1AGI"))
    p.add_argument("--data", default=os.path.expanduser("~/work/tmp/maps-v3-run/data"))
    p.add_argument("--target", choices=["clut8", "auto", "rgb565", "rgb555", "rgb888"], default="clut8")
    p.add_argument("--attempts", type=int, default=3, help="whole runs a set may use (check); a set that needs more FAILS: flakes as big as a defect are not a pass")
    p.add_argument("--no-format-check", action="store_true",
                   help="record from a build older than E2 A1 (the E1 binary), which does not log its screen format")
    p.add_argument("--out", default=os.path.expanduser("~/work/tmp/font-apply-verify/agirgb"), help="gallery mode: where the frames go")
    p.add_argument("--tmp", default=os.path.expanduser("~/work/tmp/font-apply-agi-golden"))
    p.add_argument("--aa", action="store_true",
                   help="the AA map: goldens in testdata/agi-golden-aa recorded natively on --target (default for this mode rgb565) "
                        "and compared exactly; --game/--data must be the pack with the [font:rgb] chain")
    a = p.parse_args(argv)
    if a.aa:
        global GOLDEN_DIR, MANIFEST
        GOLDEN_DIR = AA_GOLDEN_DIR
        MANIFEST = os.path.join(GOLDEN_DIR, "MANIFEST.tsv")
        if a.target in ("clut8", "auto"):
            a.target = "rgb565"
    os.makedirs(a.tmp, exist_ok=True)
    if a.mode == "gallery":
        return cmd_gallery(a)
    return cmd_record(a) if a.mode == "record" else cmd_check(a)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
