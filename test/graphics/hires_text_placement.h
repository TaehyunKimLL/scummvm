/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include <cxxtest/TestSuite.h>

#include "graphics/hires_text/placement.h"

// The arithmetic of cell=, align=, size= and scale= (docs/korean/plans/P8-map-keys.md) against a model of its own: exact
// rationals by cross-multiplication, rounding written as floor/ceil of a / b, every case enumerated.
class HiResTextPlacementTestSuite : public CxxTest::TestSuite {
	typedef Graphics::HiResPlacement::FaceBox Box;

	// Model: floor and ceil of a / b for a >= 0, b > 0.
	static int floorDiv(int a, int b) { return a / b; }
	static int ceilDiv(int a, int b) { return (a + b - 1) / b; }
	// round half up: SvfChain::scaleLength's rule (half a pixel goes up)
	static int roundDiv(int a, int b) { return floorDiv(2 * a + b, 2 * b); }

	static void modelBox(const Common::Array<Box> &faces, int p, int q, int &line, int &width) {
		int a = 0, d = 0;
		width = 0;
		for (uint i = 0; i < faces.size(); ++i) {
			const int fa = roundDiv(faces[i].ascent * p, q);
			const int fh = ceilDiv(faces[i].height * p, q);
			a = MAX(a, fa);
			d = MAX(d, fh - fa);
			width = MAX(width, ceilDiv(faces[i].width * p, q));
		}
		line = a + d;
	}

	// LCG: the same faces every run.
	static uint32 next(uint32 &s) {
		s = s * 1103515245u + 12345u;
		return (s >> 16) & 0x7FFF;
	}

public:
	void test_chainFactorIsSizeTimesMultiplierOverTheTallestCell() {
		int checked = 0;
		for (int m = 1; m <= 2; ++m)
			for (int tallest = 1; tallest <= 48; ++tallest)
				for (int size = 0; size <= 64; ++size) {
					uint num, den;
					const bool ok = Graphics::HiResPlacement::chainFactor(size, tallest, m, num, den);
					const int want = (size ? size : tallest) * m;
					// the model: the smallest p/q equal to want/tallest, found by search
					int p = 0, q = 0;
					for (int d = 1; d <= tallest && !q; ++d)
						if ((want * d) % tallest == 0) {
							p = want * d / tallest;
							q = d;
						}
					const bool fits = p >= 1 && p <= 16 && q <= 16;
					TS_ASSERT_EQUALS(ok, fits);
					if (fits) {
						TS_ASSERT_EQUALS((int)num, p);
						TS_ASSERT_EQUALS((int)den, q);
					} else {
						TS_ASSERT_EQUALS((int)num, m); // only the multiplier is kept
						TS_ASSERT_EQUALS((int)den, 1);
					}
					++checked;
				}
		TS_ASSERT_EQUALS(checked, 2 * 48 * 65);
		// the cases of the spec: 16 px face, size 24 at scale 1: 3/1; size 7 on 24 at scale 2: no
		uint num, den;
		TS_ASSERT(Graphics::HiResPlacement::chainFactor(24, 16, 2, num, den));
		TS_ASSERT_EQUALS(num * 10 + den, 31u);
		TS_ASSERT(!Graphics::HiResPlacement::chainFactor(7, 24, 1, num, den));
		TS_ASSERT(Graphics::HiResPlacement::chainFactor(0, 0, 2, num, den)); // no face: the multiplier
		TS_ASSERT_EQUALS(num * 10 + den, 21u);
	}

	void test_scaledBoxIsSvfChainsRounding() {
		uint32 seed = 7;
		for (int n = 0; n < 2000; ++n) {
			Common::Array<Box> faces;
			const int count = 1 + next(seed) % 3;
			for (int i = 0; i < count; ++i) {
				const int h = 8 + next(seed) % 40;
				faces.push_back(Box(next(seed) % (h + 1), h, 4 + next(seed) % 44));
			}
			const int p = 1 + next(seed) % 16, q = 1 + next(seed) % 16;
			int line, width, mline, mwidth;
			Graphics::HiResPlacement::scaledBox(faces, p, q, line, width);
			modelBox(faces, p, q, mline, mwidth);
			TS_ASSERT_EQUALS(line, mline);
			TS_ASSERT_EQUALS(width, mwidth);
		}
	}

	void test_fitFactorIsTheLargestFittingFractionNotAboveTheWanted() {
		uint32 seed = 11;
		int fitted = 0, untouched = 0;
		for (int n = 0; n < 1500; ++n) {
			Common::Array<Box> faces;
			const int count = 1 + next(seed) % 2;
			for (int i = 0; i < count; ++i) {
				const int h = 10 + next(seed) % 30;
				faces.push_back(Box(h - 1 - next(seed) % 5, h, h - next(seed) % 4));
			}
			const uint wantNum = 1 + next(seed) % 3, wantDen = 1 + next(seed) % 2;
			const int maxLine = 8 + next(seed) % 20;
			const int maxWidth = (n % 2) ? 8 + next(seed) % 20 : 0;
			uint num = wantNum, den = wantDen;
			const bool changed = Graphics::HiResPlacement::fitFactor(faces, maxLine, maxWidth, num, den);
			// model: every p/q, 1..16, not above want, that fits; the largest (cross-multiplied), else 1/16
			int bestP = 0, bestQ = 1, line, width;
			modelBox(faces, wantNum, wantDen, line, width);
			const bool fitsAlready = line <= maxLine && (maxWidth <= 0 || width <= maxWidth);
			for (int q = 1; q <= 16; ++q)
				for (int p = 1; p <= 16; ++p) {
					if (p * (int)wantDen > (int)wantNum * q)
						continue;
					modelBox(faces, p, q, line, width);
					if (line <= maxLine && (maxWidth <= 0 || width <= maxWidth) && p * bestQ > bestP * q) {
						bestP = p;
						bestQ = q;
					}
				}
			TS_ASSERT_EQUALS(changed, !fitsAlready);
			if (fitsAlready) {
				TS_ASSERT_EQUALS(num, wantNum);
				TS_ASSERT_EQUALS(den, wantDen);
				++untouched;
				continue;
			}
			++fitted;
			if (!bestP) {
				bestP = 1;
				bestQ = 16;
			}
			TS_ASSERT_EQUALS((int)num * bestQ, bestP * (int)den); // the same value
			TS_ASSERT(Common::gcd(num, den) == 1u);
		}
		TS_ASSERT(fitted > 300);
		TS_ASSERT(untouched > 100);
	}

	void test_fitOfA24PxFaceIntoAgisCell() {
		Common::Array<Box> faces;
		faces.push_back(Box(20, 24, 24));
		uint num = 1, den = 1;
		TS_ASSERT(Graphics::HiResPlacement::fitFactor(faces, 16, 16, num, den));
		TS_ASSERT_EQUALS(num, 2u);
		TS_ASSERT_EQUALS(den, 3u);
		int line, width;
		Graphics::HiResPlacement::scaledBox(faces, num, den, line, width);
		TS_ASSERT_EQUALS(line, 16);
		TS_ASSERT_EQUALS(width, 16);
		// 23 px: 16/23 is not a fraction of 1..16; the largest below it
		faces[0] = Box(19, 23, 23);
		num = den = 1;
		TS_ASSERT(Graphics::HiResPlacement::fitFactor(faces, 16, 16, num, den));
		TS_ASSERT_EQUALS(num * 100 + den, 913u); // 9/13 = 0.6923 < 16/23 = 0.6957
	}

	void test_baselinePerAlign() {
		using namespace Graphics;
		for (int top = -3; top <= 40; top += 43)
			for (int cell = 0; cell <= 40; ++cell)
				for (int a = 0; a <= 24; ++a)
					for (int d = 0; d <= 8; ++d)
						for (int g = -1; g <= 30; g += (g < 1 ? 1 : 7)) {
							// cell: centred, the offset rounded toward zero (C division), also when the line is taller
							const int off = cell - (a + d) >= 0 ? floorDiv(cell - (a + d), 2) : -floorDiv((a + d) - cell, 2);
							TS_ASSERT_EQUALS(HiResPlacement::baseline(kHiResAlignCell, top, cell, a, d, g), top + off + a);
							TS_ASSERT_EQUALS(HiResPlacement::baseline(kHiResAlignFont, top, cell, a, d, g), top + a);
							TS_ASSERT_EQUALS(HiResPlacement::baseline(kHiResAlignGame, top, cell, a, d, g),
							                 g >= 0 ? top + g : top + off + a);
						}
	}

	void test_gameBaselineIsTheMostCommonInkBottom() {
		const int caps[6] = { 7, 7, 7, 7, 7, 8 };     // '0' dips a row: the capitals' row wins
		TS_ASSERT_EQUALS(Graphics::HiResPlacement::gameBaseline(caps, 6), 7);
		const int tie[6] = { 9, 9, 8, 8, -1, 0 };     // a tie: the smaller; no glyph / no ink are not counted
		TS_ASSERT_EQUALS(Graphics::HiResPlacement::gameBaseline(tie, 6), 8);
		const int none[6] = { -1, -1, 0, 0, -1, -1 };
		TS_ASSERT_EQUALS(Graphics::HiResPlacement::gameBaseline(none, 6), -1);
		const int one[6] = { -1, -1, -1, -1, -1, 12 };
		TS_ASSERT_EQUALS(Graphics::HiResPlacement::gameBaseline(one, 6), 12);
		// every pattern of four values over six probes against a count-based model
		const int vals[4] = { -1, 5, 6, 7 };
		for (int code = 0; code < 4096; ++code) {
			int b[6], c = code;
			for (int i = 0; i < 6; ++i, c /= 4)
				b[i] = vals[c % 4];
			int best = -1, bestN = 0;
			for (int v = 5; v <= 7; ++v) {
				int n = 0;
				for (int i = 0; i < 6; ++i)
					n += b[i] == v;
				if (n > bestN) { // ascending v: a tie keeps the smaller
					best = v;
					bestN = n;
				}
			}
			TS_ASSERT_EQUALS(Graphics::HiResPlacement::gameBaseline(b, 6), best);
		}
		TS_ASSERT_EQUALS(Common::String(Graphics::HiResPlacement::kBaselineProbes), "HIEXZ0");
	}

	void test_bitmapInkBottom() {
		// every one-pixel glyph of 11 x 5 (2 bytes a row): its row + 1; bits past the width are not ink
		for (int y = 0; y < 5; ++y)
			for (int x = 0; x < 16; ++x) {
				byte rows[10];
				memset(rows, 0, sizeof(rows));
				rows[y * 2 + x / 8] = (byte)(0x80 >> (x & 7));
				TS_ASSERT_EQUALS(Graphics::HiResPlacement::bitmapInkBottom(rows, 11, 5, 2), x < 11 ? y + 1 : -1);
			}
		const byte none[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
		TS_ASSERT_EQUALS(Graphics::HiResPlacement::bitmapInkBottom(none, 8, 8, 1), -1);
		const byte h[8] = { 0x66, 0x66, 0x7E, 0x66, 0x66, 0x66, 0x00, 0x00 }; // an 8x8 'H': ink ends on row 5
		TS_ASSERT_EQUALS(Graphics::HiResPlacement::bitmapInkBottom(h, 8, 8, 1), 6);
	}

	void test_keepInside() {
		for (int top = 0; top <= 10; top += 10)
			for (int cell = 4; cell <= 24; ++cell)
				for (int a = 0; a <= 20; ++a)
					for (int d = 0; d <= 6; ++d)
						for (int b = -10; b <= 40; ++b) {
							const int got = Graphics::HiResPlacement::keepInside(top + b, top, cell, a, d);
							if (a + d > cell) {
								TS_ASSERT_EQUALS(got, top + b);
								continue;
							}
							// inside, and the nearest such baseline
							TS_ASSERT(got - a >= top && got + d <= top + cell);
							const int nearest = b < a ? top + a : (b + d > cell ? top + cell - d : top + b);
							TS_ASSERT_EQUALS(got, nearest);
						}
	}

	void test_needsFitIsTheAscentOrTheWidth() {
		uint32 seed = 5;
		int yes = 0, no = 0;
		for (int n = 0; n < 3000; ++n) {
			Common::Array<Box> faces;
			const int h = 10 + next(seed) % 30;
			faces.push_back(Box(h - 2 - next(seed) % 6, h, h - next(seed) % 4));
			const uint p = 1 + next(seed) % 16, q = 1 + next(seed) % 16;
			const int maxLine = 8 + next(seed) % 30, maxWidth = (n % 3) ? 8 + next(seed) % 30 : 0;
			int line, width;
			modelBox(faces, p, q, line, width);
			const bool want = roundDiv(faces[0].ascent * p, q) > maxLine || (maxWidth > 0 && width > maxWidth);
			TS_ASSERT_EQUALS(Graphics::HiResPlacement::needsFit(faces, p, q, maxLine, maxWidth, Graphics::kHiResAlignCell), want);
			(want ? yes : no)++;
		}
		TS_ASSERT(yes > 300 && no > 300);
		// MI1's charset 2: a 20 px line (ascent 16) in an 18 px cell keeps its size; MARUS24A (ascent 20) in it is fitted
		Common::Array<Box> mi1;
		mi1.push_back(Box(16, 20, 18));
		TS_ASSERT(!Graphics::HiResPlacement::needsFit(mi1, 1, 1, 18, 0, Graphics::kHiResAlignCell));
		mi1[0] = Box(20, 24, 24);
		TS_ASSERT(Graphics::HiResPlacement::needsFit(mi1, 1, 1, 18, 0, Graphics::kHiResAlignCell));
	}

	// E1 (docs/korean/hires-map-v3.md, `cell`): align=cell keeps the ascent rule above; align=game and align=font, which pin the
	// baseline, fit the whole line (ascent + descent) to the cell so that keepInside() can clamp it.
	void test_needsFitPerAlignment() {
		const Graphics::HiResAlign aligns[] = { Graphics::kHiResAlignCell, Graphics::kHiResAlignGame, Graphics::kHiResAlignFont };
		for (int k = 0; k < 3; ++k) {
			uint32 seed = 11 + k;
			int yes = 0, no = 0, differs = 0;
			for (int n = 0; n < 3000; ++n) {
				Common::Array<Box> faces;
				const int h = 10 + next(seed) % 30;
				faces.push_back(Box(h - 2 - next(seed) % 6, h, h - next(seed) % 4));
				if (n % 4 == 0) { // a second face: the chain's line is the tallest ascent plus the deepest descent
					const int h2 = 10 + next(seed) % 30;
					faces.push_back(Box(h2 - 2 - next(seed) % 6, h2, h2 - next(seed) % 4));
				}
				const uint p = 1 + next(seed) % 16, q = 1 + next(seed) % 16;
				const int maxLine = 8 + next(seed) % 30, maxWidth = (n % 3) ? 8 + next(seed) % 30 : 0;
				int line, width, ascent = 0;
				modelBox(faces, p, q, line, width);
				for (uint i = 0; i < faces.size(); ++i)
					ascent = MAX(ascent, roundDiv(faces[i].ascent * p, q));
				const int body = aligns[k] == Graphics::kHiResAlignCell ? ascent : line;
				const bool want = body > maxLine || (maxWidth > 0 && width > maxWidth);
				TS_ASSERT_EQUALS(Graphics::HiResPlacement::needsFit(faces, p, q, maxLine, maxWidth, aligns[k]), want);
				(want ? yes : no)++;
				differs += (ascent > maxLine || (maxWidth > 0 && width > maxWidth)) != want;
			}
			TS_ASSERT(yes > 300 && no > 300);
			TS_ASSERT_EQUALS(differs == 0, k == 0); // the alignments differ from the ascent rule, align=cell does not
		}
		// MI1 charset 4: a 20 px line (ascent 16) in an 18 px cell: kept for align=cell, fitted for align=game and align=font
		Common::Array<Box> mi1;
		mi1.push_back(Box(16, 20, 18));
		TS_ASSERT(!Graphics::HiResPlacement::needsFit(mi1, 1, 1, 18, 0, Graphics::kHiResAlignCell));
		TS_ASSERT(Graphics::HiResPlacement::needsFit(mi1, 1, 1, 18, 0, Graphics::kHiResAlignGame));
		TS_ASSERT(Graphics::HiResPlacement::needsFit(mi1, 1, 1, 18, 0, Graphics::kHiResAlignFont));
		// width only: the line fits, the widest cell does not: fitted for every alignment
		Common::Array<Box> wide;
		wide.push_back(Box(10, 14, 20));
		for (int k = 0; k < 3; ++k) {
			TS_ASSERT(Graphics::HiResPlacement::needsFit(wide, 1, 1, 16, 16, aligns[k]));
			TS_ASSERT(!Graphics::HiResPlacement::needsFit(wide, 1, 1, 16, 0, aligns[k]));
		}
		// ... and the factor fitFactor() then picks puts the whole line in the cell
		uint num = 1, den = 1;
		TS_ASSERT(Graphics::HiResPlacement::fitFactor(mi1, 18, 0, num, den));
		int line, width;
		Graphics::HiResPlacement::scaledBox(mi1, num, den, line, width);
		TS_ASSERT_LESS_THAN_EQUALS(line, 18);
	}
};
