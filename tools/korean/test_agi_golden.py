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

    def test_rgb565_of_an_ega_colour_survives_the_reduction(self):
        # ScummVM saves an RGB565 pixel expanded by bit replication; reducing both sides to 565 makes the CLUT8 golden
        # and the RGB screen comparable. 170 = 0xAA -> 5 bit 21 -> 0xAD (replicated); 85 = 0x55 -> 10 -> 0x52.
        gold = put(frame(), 0, 0, (170, 85, 255))
        expanded = put(frame(), 0, 0, (0xAD, 0x56, 0xFF))
        all1 = bytes([1]) * (g.W * g.H)
        self.assertIsNone(g.compare_frame(gold, expanded, "rgb565", all1))
        # but a different EGA colour is a difference on RGB565 too
        other = put(frame(), 0, 0, (170, 85, 170))
        self.assertIsNotNone(g.compare_frame(gold, other, "rgb565", all1))
        # and the same pixels are NOT equal as CLUT8 (the target decides the rule)
        self.assertIsNotNone(g.compare_frame(gold, expanded, "clut8", all1))

    def test_unknown_target_is_refused(self):
        with self.assertRaises(ValueError):
            g.compare_frame(frame(), frame(), "rgb888", bytes([1]) * (g.W * g.H))

    def test_every_ega_entry_maps_to_a_distinct_565_colour(self):
        reduced = set(g.to_565(bytes(c)) for c in g.EGA)
        self.assertEqual(len(reduced), 16)


@unittest.skipUnless(os.path.exists(g.MANIFEST), "no goldens recorded yet")
class GoldenFilesTest(unittest.TestCase):
    def test_goldens_agree_with_the_manifest(self):
        frames, inputs = g.read_manifest()
        self.assertEqual(sorted(frames), sorted(n for n, _, _, _ in g.STEPS))
        self.assertTrue(inputs)
        for name, (digest, count) in frames.items():
            mask = g.read_mask(os.path.join(g.GOLDEN_DIR, name + ".mask.png"))
            rgb = g.read_png_rgb(os.path.join(g.GOLDEN_DIR, name + ".png"))
            self.assertEqual(sum(mask), count, name)
            self.assertGreaterEqual(count, g.MIN_PINNED, name)
            self.assertEqual(g.sha(g.masked(rgb, mask)), digest, name)

    def test_goldens_are_ega_frames(self):
        # ScummVM's screenshot of a CLUT8 screen goes through a 5/6/5 bit surface (170 -> 0xAD, 85 -> 0x52 in red and blue),
        # so a golden's colours are the EGA entries cut to 565; nothing else may appear (no cursor colour, no wrong palette).
        ega = set(g.to_565(bytes(c)) for c in g.EGA)
        for name, _, _, _ in g.STEPS:
            rgb = g.read_png_rgb(os.path.join(g.GOLDEN_DIR, name + ".png"))
            colors = set(g.to_565(rgb[i:i + 3]) for i in range(0, len(rgb), 3))
            self.assertTrue(colors <= ega, "%s has non-EGA colours %s" % (name, sorted(colors - ega)))


if __name__ == "__main__":
    unittest.main()
