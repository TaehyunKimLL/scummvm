#!/usr/bin/env python3
"""Tests of agi_golden.py's comparison code (run: python3 -I tools/korean/test_agi_golden.py).

The run itself needs the game and a binary: `agi_golden.py check` does that. These tests pin what the guard counts as a
regression, so a guard that cannot fail is caught: a changed pixel in a pinned place fails, a changed pixel in an animated
place does not, an RGB565 screen is the CLUT8 golden converted, and the committed goldens agree with MANIFEST.tsv.
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import agi_golden as g  # noqa: E402


def frame(color=(0, 0, 0)):
    return bytes(color) * (g.W * g.H)


def put(rgb, x, y, color):
    b = bytearray(rgb)
    o = (y * g.W + x) * 3
    b[o:o + 3] = bytes(color)
    return bytes(b)


class CompareTest(unittest.TestCase):
    def test_identical_frames_match(self):
        a = put(frame(), 5, 5, (170, 0, 0))
        self.assertIsNone(g.compare_frame(a, a, "clut8", bytes([1]) * (g.W * g.H)))

    def test_one_pinned_pixel_fails(self):
        a = frame()
        b = put(a, 17, 3, (255, 255, 255))
        why = g.compare_frame(a, b, "clut8", bytes([1]) * (g.W * g.H))
        self.assertIn("1 pinned pixels differ", why)
        self.assertIn("(17, 3, 17, 3)", why)

    def test_unpinned_pixel_is_ignored(self):
        a = frame()
        b = put(a, 17, 3, (255, 255, 255))
        mask = bytearray([1]) * (g.W * g.H)
        mask[3 * g.W + 17] = 0
        self.assertIsNone(g.compare_frame(a, b, "clut8", bytes(mask)))

    def test_stable_mask_is_the_intersection_of_the_runs(self):
        a = frame()
        b = put(a, 1, 1, (85, 85, 85))
        c = put(a, 2, 2, (85, 85, 85))
        m = g.stable_mask([a, b, c])
        self.assertEqual(sum(m), g.W * g.H - 2)
        self.assertEqual(m[1 * g.W + 1], 0)
        self.assertEqual(m[2 * g.W + 2], 0)
        self.assertEqual(g.masked(a, m), bytes(3 * (g.W * g.H - 2)))

    def test_places_limit_the_mask(self):
        a = frame()
        b = put(a, 100, 100, (255, 255, 255))
        m = g.stable_mask([a, b], [(0, 0, 64, 16)])      # the change is outside the place: still all of it pinned
        self.assertEqual(sum(m), 64 * 16)
        m2 = g.stable_mask([a, b], [(90, 90, 110, 110)])   # inside: that pixel drops out
        self.assertEqual(sum(m2), 20 * 20 - 1)
        self.assertEqual(sum(g.stable_mask([a, a], None)), g.W * g.H)
        self.assertEqual(sum(g.places_mask([(600, 380, 700, 500)])), 40 * 20)   # clipped to the screen

    def test_rgb565_is_compared_exactly_against_the_expanded_golden(self):
        # ScummVM saves an RGB565 pixel expanded by bit replication: 170 = 0xAA -> 5 bit 21 -> 0xAD, 85 = 0x55 -> 10 -> 0x52.
        # The golden is expanded the same way and the ACTUAL frame is compared as it is (not reduced): a 565 screen's pixel
        # off by one least significant bit is a difference.
        gold = put(frame(), 0, 0, (170, 85, 255))
        shown = put(frame(), 0, 0, (g.expand_565(bytes((170, 85, 255)))[0], g.expand_565(bytes((170, 85, 255)))[1], 0xFF))
        all1 = bytes([1]) * (g.W * g.H)
        self.assertIsNone(g.compare_frame(gold, shown, "rgb565", all1))
        # one LSB off in the shown frame fails (the old rule reduced both sides and passed this)
        off = put(frame(), 0, 0, (shown[0] ^ 1, shown[1], shown[2]))
        self.assertIsNotNone(g.compare_frame(gold, off, "rgb565", all1))
        # a different EGA colour is a difference too
        other = put(frame(), 0, 0, (170, 85, 170))
        self.assertIsNotNone(g.compare_frame(gold, other, "rgb565", all1))
        # the CLUT8 rule is byte equality, and the native default (auto) uses it
        self.assertIsNotNone(g.compare_frame(gold, shown, "clut8", all1))
        self.assertIsNotNone(g.compare_frame(gold, shown, "auto", all1))
        self.assertIsNone(g.compare_frame(gold, gold, "auto", all1))

    def test_expand_565_is_idempotent_and_replicates_bits(self):
        v = bytes((170, 85, 255, 0, 1, 2))
        e = g.expand_565(v)
        self.assertEqual(g.expand_565(e), e)
        self.assertEqual(e[0], 0xAD)      # 170 >> 3 = 21 -> (21 << 3) | (21 >> 2)
        self.assertEqual(e[2], 0xFF)

    def test_unknown_target_is_refused(self):
        with self.assertRaises(ValueError):
            g.compare_frame(frame(), frame(), "rgb888", bytes([1]) * (g.W * g.H))

    def _log(self, line):
        import tempfile
        f = tempfile.NamedTemporaryFile("w", suffix=".log", delete=False)
        f.write("noise\n" + (g.FORMAT_LINE + line + "\n" if line else ""))
        f.close()
        self.addCleanup(os.unlink, f.name)
        return f.name

    def test_format_line_must_show_the_screen_the_target_needs(self):
        rgb = "RGB565@2 for render target rgb565, RGB back buffer 500 KB"
        c8 = "CLUT8 for render target clut8, RGB back buffer 0 KB"
        self.assertIsNone(g.check_format_line(self._log(rgb), "rgb565"))
        self.assertIsNone(g.check_format_line(self._log(c8), "clut8"))
        self.assertIsNone(g.check_format_line(self._log(c8), "auto"))
        # an RGB run that silently got a CLUT8 screen, an auto run that went RGB, and a build without the line all fail
        self.assertIn("not the one rgb565 needs", g.check_format_line(self._log(c8), "rgb565"))
        self.assertIn("not the one auto needs", g.check_format_line(self._log(rgb), "auto"))
        self.assertIn("not the one rgb565 needs", g.check_format_line(self._log("RGB565@2 for render target clut8, RGB back buffer 0 KB"), "rgb565"))
        self.assertIn("no 'Hi-res text", g.check_format_line(self._log(None), "clut8"))

    def test_every_ega_entry_maps_to_a_distinct_565_colour(self):
        reduced = set(g.to_565(bytes(c)) for c in g.EGA)
        self.assertEqual(len(reduced), 16)


@unittest.skipUnless(os.path.exists(g.MANIFEST), "no goldens recorded yet")
class GoldenFilesTest(unittest.TestCase):
    def test_goldens_agree_with_the_manifest(self):
        frames, inputs = g.read_manifest()
        self.assertEqual(sorted(frames), sorted([n for n, _, _, _ in g.STEPS] + list(g.NONDETERMINISTIC)))
        self.assertTrue(inputs)
        for name, (digest, count, status) in frames.items():
            if name in g.NONDETERMINISTIC:
                self.assertTrue(status.startswith("nondeterministic: "), name)  # said so, not silently unpinned
                continue
            self.assertEqual(status, "pinned", name)
            mask = g.read_mask(os.path.join(g.GOLDEN_DIR, name + ".mask.png"))
            rgb = g.read_png_rgb(os.path.join(g.GOLDEN_DIR, name + ".png"))
            self.assertEqual(sum(mask), count, name)
            self.assertGreaterEqual(count, g.MIN_PINNED, name)
            self.assertEqual(g.sha(g.masked(rgb, mask)), digest, name)

    def test_the_text_frames_pin_different_pixels(self):
        # input-hangul, reply-box and reply-closed once shared one hash (they pinned the same status-line strip): each must pin
        # what makes it that frame. Frames that legitimately show the same screen (the menu back up, a closed box) are listed.
        frames, _ = g.read_manifest()
        same = [{"menu", "menu-up"}, {"status", "about-closed", "inventory-closed", "input-erased", "reply-closed"}]  # the empty input line: erased / closed frames equal status
        by = {}
        for n, (digest, _, status) in frames.items():
            if status == "pinned":
                by.setdefault(digest, set()).add(n)
        for names in by.values():
            self.assertIn(names, same + [{n} for n in names if len(names) == 1])
        for n in ("input-hangul", "reply-box"):
            self.assertEqual(len(by[frames[n][0]]), 1, n)

    def test_the_anchor_is_leftys(self):
        anchor = g.read_png_rgb(g.ANCHOR)
        status = g.read_png_rgb(os.path.join(g.GOLDEN_DIR, "status.png"))
        same = sum(1 for p in range(g.W * g.H) if anchor[p * 3:p * 3 + 3] == status[p * 3:p * 3 + 3])
        self.assertGreater(same / float(g.W * g.H), g.ANCHOR_SIMILARITY)

    def test_goldens_are_ega_frames(self):
        # ScummVM's screenshot of a CLUT8 screen goes through a 5/6/5 bit surface (170 -> 0xAD, 85 -> 0x52 in red and blue),
        # so a golden's colours are the EGA entries cut to 565; nothing else may appear (no cursor colour, no wrong palette).
        ega = set(g.to_565(bytes(c)) for c in g.EGA)
        for name, _, _, _ in g.STEPS:
            rgb = g.read_png_rgb(os.path.join(g.GOLDEN_DIR, name + ".png"))
            colors = set(g.to_565(rgb[i:i + 3]) for i in range(0, len(rgb), 3))
            self.assertTrue(colors <= ega, "%s has non-EGA colours %s" % (name, sorted(colors - ega)))


@unittest.skipUnless(os.path.exists(os.path.join(g.AA_GOLDEN_DIR, "MANIFEST.tsv")), "no AA goldens recorded yet")
class AaGoldenFilesTest(unittest.TestCase):
    """The goldens of the AA map (recorded natively on rgb565, compared exactly)."""

    def test_aa_goldens_agree_with_the_manifest(self):
        frames, inputs = g.read_manifest(os.path.join(g.AA_GOLDEN_DIR, "MANIFEST.tsv"))
        self.assertEqual(sorted(frames), sorted([n for n, _, _, _ in g.STEPS] + list(g.NONDETERMINISTIC)))
        self.assertTrue(any("SPOQ16AQ" in k.upper() for k in inputs), "the AA pack's face is not among the hashed inputs")
        for name, (digest, count, status) in frames.items():
            if name in g.NONDETERMINISTIC:
                continue
            mask = g.read_mask(os.path.join(g.AA_GOLDEN_DIR, name + ".mask.png"))
            rgb = g.read_png_rgb(os.path.join(g.AA_GOLDEN_DIR, name + ".png"))
            self.assertEqual(status, "pinned", name)
            self.assertEqual(sum(mask), count, name)
            self.assertEqual(g.sha(g.masked(rgb, mask)), digest, name)

    def test_aa_status_line_is_not_the_1bpp_one(self):
        # the point of the AA goldens: the status row is drawn from coverage (the 1 bpp chain gives the CLUT8 golden's row)
        aa = g.read_png_rgb(os.path.join(g.AA_GOLDEN_DIR, "status.png"))[:640 * 16 * 3]
        one = g.expand_565(g.read_png_rgb(os.path.join(g.GOLDEN_DIR, "status.png"))[:640 * 16 * 3])
        self.assertNotEqual(aa, one)
        diff = sum(1 for i in range(0, len(aa), 3) if aa[i:i + 3] != one[i:i + 3])
        self.assertGreater(diff, 200, "only %d pixels of the status row differ from the 1 bpp golden" % diff)

    def test_auto_with_the_aa_pack_must_be_rgb565(self):
        import tempfile
        for fmt, target, want in (("RGB565@2", "rgb565", True), ("CLUT8", "clut8", False)):
            with tempfile.NamedTemporaryFile("w", suffix=".log", delete=False) as f:
                f.write("Hi-res text: AGI screen format %s for render target %s, RGB back buffer %d KB\n" % (fmt, target, 500 if want else 0))
            try:
                self.assertEqual(g.check_format_line(f.name, "auto", True) is None, want)
                self.assertIsNone(g.check_format_line(f.name, "auto", False)) if not want else None
            finally:
                os.unlink(f.name)

    def test_format_line_names_for_the_other_rgb_targets(self):
        import tempfile
        for target, fmt in (("rgb555", "ARGB1555@2"), ("rgb565", "RGB565@2")):
            with tempfile.NamedTemporaryFile("w", suffix=".log", delete=False) as f:
                f.write("Hi-res text: AGI screen format %s for render target %s, RGB back buffer 500 KB\n" % (fmt, target))
            try:
                self.assertIsNone(g.check_format_line(f.name, target), target)
                self.assertIsNotNone(g.check_format_line(f.name, "clut8"))
            finally:
                os.unlink(f.name)


if __name__ == "__main__":
    unittest.main()
