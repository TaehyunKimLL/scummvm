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

#include "graphics/hires_text/ttf_ascent.h"

class HiResTextTtfAscentTestSuite : public CxxTest::TestSuite {
	struct Row {
		int ascent, descent, inkTop, inkBottom, cell;
		bool latin, hasHangul;
		int hangulTop, hangulBottom;
		int expected;
	};

	// Values of choose_ascent_from() of svf-fonts-open 0a7f037 (tools/mkfont.py:445-482), run by
	// tools/korean/gen_ttf_ascent_table.py: the first five rows are the five measured fonts' line
	// shapes, then 9 inputs of each of the branches (line fits, union, Hangul box, Hangul taller than the cell, ink centred,
	// Latin capital top, cell - descent), drawn with a fixed seed.
	static const Row kRows[];
	static const uint kRowCount;

public:
	void test_everyRowIsMkfonts() {
		for (uint i = 0; i < kRowCount; ++i) {
			const Row &r = kRows[i];
			const int got = Graphics::hiResChooseAscentFrom(r.ascent, r.descent, r.inkTop, r.inkBottom, r.cell, r.latin, r.hasHangul,
			                                                r.hangulTop, r.hangulBottom);
			TSM_ASSERT_EQUALS(Common::String::format("row %u", i).c_str(), got, r.expected);
		}
	}

	void test_theLineThatFitsKeepsTheFontsAscent() {
		TS_ASSERT_EQUALS(Graphics::hiResChooseAscentFrom(14, 2, -14, 2, 16, false, true, -14, 2), 14);
		TS_ASSERT_EQUALS(Graphics::hiResChooseAscentFrom(12, 4, -30, 30, 16, true, false, 0, 0), 12);
	}

	void test_aHangulBoxMustHaveInk() {
		// hangulBottom <= hangulTop is "no Hangul box": the probe ink rule runs (centre the 12 rows in a 16 cell: 12 + 2).
		TS_ASSERT_EQUALS(Graphics::hiResChooseAscentFrom(20, 5, -12, 0, 16, false, true, -3, -3), 14);
		TS_ASSERT_EQUALS(Graphics::hiResChooseAscentFrom(20, 5, -12, 0, 16, false, false, -3, 5), 14);
	}

	void test_theResultIsClampedToTheCell() {
		// Hangul taller than the cell: its top goes to the cell top, clamped to 1..cell.
		TS_ASSERT_EQUALS(Graphics::hiResChooseAscentFrom(30, 8, -30, 6, 16, false, true, -30, 6), 16);
		TS_ASSERT_EQUALS(Graphics::hiResChooseAscentFrom(30, 8, -30, 6, 16, false, true, 0, 40), 1);
	}
};

const HiResTextTtfAscentTestSuite::Row HiResTextTtfAscentTestSuite::kRows[] = {
	{ 14, 3, -14, 2, 16, false, true, -14, 2, 14 },
	{ 16, 3, -16, 3, 18, false, true, -16, 3, 16 },
	{ 20, 5, -19, 4, 16, false, true, -19, 4, 16 },
	{ 21, 6, -20, 4, 18, false, true, -20, 4, 18 },
	{ 21, 6, -20, 4, 16, false, true, -20, 4, 16 },
	{ 13, 6, -10, 7, 18, false, true, -17, -1, 18 },
	{ 12, 6, -7, 2, 12, true, true, -12, -2, 8 },
	{ 17, 6, -20, 16, 32, true, true, -33, 2, 17 },
	{ 25, 2, -10, -10, 17, true, true, -11, -11, 15 },
	{ 23, 8, -11, 11, 16, false, true, -17, 5, 16 },
	{ 10, 4, -19, 6, 16, false, false, 0, 0, 10 },
	{ 7, 8, -8, 6, 12, false, false, 0, 0, 4 },
	{ 18, 8, -11, 4, 12, false, false, 0, 0, 4 },
	{ 31, 7, -18, 0, 32, true, true, -24, 13, 25 },
	{ 22, 4, -19, -1, 17, false, false, 0, 0, 13 },
	{ 14, 1, -21, 5, 18, false, true, -13, 0, 14 },
	{ 13, 2, -28, 3, 22, false, true, -15, 11, 13 },
	{ 21, 3, -24, 12, 18, true, true, -12, 8, 18 },
	{ 17, 0, -12, 10, 17, true, true, -17, 7, 17 },
	{ 36, 0, -37, 16, 32, false, false, 0, 0, 32 },
	{ 22, 1, -24, 1, 20, false, true, -13, -1, 17 },
	{ 17, 1, -18, 5, 32, true, true, -19, 9, 17 },
	{ 15, 5, -14, 6, 14, false, true, -8, 5, 8 },
	{ 8, 1, -13, 10, 12, false, false, 0, 0, 8 },
	{ 7, 8, -14, 0, 8, false, true, -4, 6, 4 },
	{ 24, 5, -18, 9, 17, false, true, -11, 6, 11 },
	{ 15, 6, -8, -1, 16, false, true, -16, 5, 16 },
	{ 19, 3, -25, 11, 22, false, false, 0, 0, 19 },
	{ 20, 1, -9, 6, 18, true, true, -12, 3, 10 },
	{ 11, 1, -15, 6, 18, false, false, 0, 0, 11 },
	{ 20, 1, -22, 6, 20, false, false, 0, 0, 19 },
	{ 17, 2, -18, 9, 12, true, true, -8, 7, 12 },
	{ 31, 5, -36, 2, 32, true, true, -16, -2, 32 },
	{ 20, 3, -10, 8, 14, false, true, -11, 1, 12 },
	{ 25, 2, -26, 12, 24, true, false, 0, 0, 24 },
	{ 30, 1, -28, -1, 22, false, true, -26, 10, 22 },
	{ 29, 7, -20, 5, 24, false, true, -28, 12, 24 },
	{ 20, 1, -10, 9, 14, false, true, -17, 1, 14 },
	{ 20, 2, -8, 6, 12, false, true, -11, 0, 11 },
	{ 12, 7, -14, 5, 12, true, true, -9, 0, 12 },
	{ 19, 5, -19, -1, 16, true, true, -13, 6, 16 },
	{ 31, 4, -20, -20, 24, false, true, -19, -19, 20 },
	{ 15, 2, -17, 3, 14, false, false, 0, 0, 12 },
	{ 28, 7, -25, 1, 24, false, true, -13, 10, 13 },
	{ 14, 1, -5, -5, 8, false, true, -7, -1, 8 },
	{ 25, 4, -20, 0, 24, false, true, -19, -1, 22 },
	{ 17, 8, -19, -19, 17, false, true, -16, 8, 16 },
	{ 25, 8, -17, 4, 20, false, true, -18, 2, 18 },
	{ 19, 5, -7, 0, 14, false, false, 0, 0, 10 },
	{ 21, 2, -17, 8, 17, true, true, -14, 6, 17 },
	{ 8, 3, -12, 2, 8, false, true, -10, -1, 8 },
	{ 5, 4, -8, -8, 8, false, true, -4, -4, 4 },
	{ 36, 2, -32, 12, 32, true, false, 0, 0, 32 },
	{ 13, 4, -8, 4, 12, false, true, -16, -16, 8 },
	{ 22, 7, -10, -10, 17, false, true, -16, 1, 16 },
	{ 15, 5, -15, 3, 14, true, false, 0, 0, 14 },
	{ 22, 0, -11, -1, 18, false, true, -17, 6, 17 },
	{ 22, 6, -25, 3, 20, false, true, -14, 3, 15 },
	{ 13, 8, -15, 0, 18, false, false, 0, 0, 16 },
	{ 29, 7, -14, 2, 22, true, true, -25, 5, 17 },
	{ 23, 8, -8, -1, 16, true, true, -14, 9, 12 },
	{ 20, 4, -10, 3, 18, false, false, 0, 0, 12 },
	{ 15, 8, -9, -9, 17, false, true, -9, 8, 9 },
	{ 23, 8, -11, -11, 20, false, true, -17, 1, 18 },
	{ 17, 0, -10, 1, 14, false, true, -8, -2, 11 },
	{ 28, 2, -16, 1, 20, false, true, -11, -1, 17 },
	{ 18, 3, -7, 7, 14, false, true, -7, 2, 7 },
	{ 21, 8, -10, -10, 14, false, true, -9, 2, 11 },
};
const uint HiResTextTtfAscentTestSuite::kRowCount = sizeof(HiResTextTtfAscentTestSuite::kRows) / sizeof(HiResTextTtfAscentTestSuite::kRows[0]);
