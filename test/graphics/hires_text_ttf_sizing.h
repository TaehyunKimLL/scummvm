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

#include "common/memstream.h"

#include "graphics/hires_text/font_set.h"
#include "graphics/hires_text/id_plan.h"
#include "graphics/hires_text/ttf_glyph_source.h"
#include "graphics/hires_text/ttfface.h"

#include "test/graphics/hires_support.h"
#include "test/graphics/hires_ttf_fixture.h"
#include "test/graphics/svf_fixture_aa.h"

// Task 13 of the P10 plan (3.4 item 3): the size rule of a plan chain, every worked case A-L, and the fit guard.
// `ko` is HRTEST.ttf, `cjk` HRTEST.otf, `ngotb16` NG16P (cell 16, ascent 14).
class HiResTextTtfSizingTestSuite : public CxxTest::TestSuite {
	struct Rig {
		HiResTest::MemoryFiles files;
		Graphics::HiResMap map;
		Graphics::HiResFaceCache *cache;
		Common::Array<Common::String> warnings;
		Common::Array<Common::String> planWarnings;

		explicit Rig(const Common::String &body) : cache(nullptr) {
			files.addBytes("data/fx/HRTEST.ttf", kHrTestTTF, sizeof(kHrTestTTF));
			files.addBytes("data/fx/HRTEST.otf", kHrTestOTF, sizeof(kHrTestOTF));
			files.addBytes("data/fx/NG16P.SVF", kSvfAaNG16P, sizeof(kSvfAaNG16P));
			const Common::String text = "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\ncjk=data:fx/HRTEST.otf\n"
			                            "ngotb16=data:fx/NG16P.SVF\n" + body;
			Common::MemoryReadStream s((const byte *)text.c_str(), text.size());
			TS_ASSERT(Graphics::HiResFontMap::load(s, "SIZE.MAP", Common::Path("game"), Graphics::HiResMapQualifiers(), map));
			TS_ASSERT(map.warnings.empty());
			cache = new Graphics::HiResFaceCache(files);
		}
		~Rig() { delete cache; }

		bool build(int id, Graphics::HiResFontSet &set, int multiplier = 1, int fitLine = 0, int fitWidth = 0) {
			const Graphics::HiResIdPlan plan = Graphics::compileIdPlan(map, id, planWarnings);
			Graphics::HiResBuildParams params;
			params.multiplier = multiplier;
			params.fitLine = fitLine;
			params.fitWidth = fitWidth;
			return set.build(plan, map, *cache, warnings, params);
		}
	};

	static const Graphics::TtfSizedFace *ttf(const Graphics::HiResFontSet &set, uint source) {
		const Graphics::HiResGlyphSource *s = set.getChain(0)->getSource(source);
		TS_ASSERT(s && !s->getSvfRun());
		return s && !s->getSvfRun() ? static_cast<const Graphics::TtfGlyphSource *>(s)->getSizedFace() : nullptr;
	}

	static void checkTtf(const Graphics::HiResFontSet &set, uint source, int px, int height) {
		const Graphics::TtfSizedFace *f = ttf(set, source);
		if (!f)
			return;
		TS_ASSERT_EQUALS(f->getPixelSize(), px);
		TS_ASSERT_EQUALS(f->getCellHeight(), height);
	}

	static void checkScale(const Graphics::HiResFontSet &set, uint source, uint num, uint den) {
		const Graphics::SvfChain *run = set.getChain(0)->getSource(source)->getSvfRun();
		TS_ASSERT(run != nullptr);
		if (run) {
			TS_ASSERT_EQUALS(run->getScaleNum(), num);
			TS_ASSERT_EQUALS(run->getScaleDen(), den);
		}
	}

	static bool has(const Common::Array<Common::String> &w, const char *what) {
		for (uint i = 0; i < w.size(); ++i)
			if (w[i].contains(what))
				return true;
		return false;
	}

#define NEEDS_FT() do { if (!Graphics::TtfLibrary::isBuilt()) { TS_SKIP("no FreeType"); return; } } while (0)

public:
	// A: the shipped [font.0] shape, no size: own size 16, no SVF.
	void test_caseA_ownSizeWithoutSvf() {
		NEEDS_FT();
		Rig r("[font]\nface=ko,cjk\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		checkTtf(set, 0, 16, 16);
		checkTtf(set, 1, 16, 16);
		TS_ASSERT(r.warnings.empty());
	}

	// B: TTF only, size 18: exact 18/16.
	void test_caseB_ttfOnlyIsExact() {
		NEEDS_FT();
		Rig r("[font]\nface=ko,cjk\nsize=18\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		checkTtf(set, 0, 18, 18);
		checkTtf(set, 1, 18, 18);
	}

	// C: SCI scale=1 (m = 2): 36/16, rasterised at 2P.
	void test_caseC_multiplierTwo() {
		NEEDS_FT();
		Rig r("[font]\nface=ko,cjk\nsize=18\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set, 2));
		checkTtf(set, 0, 36, 36);
		checkTtf(set, 1, 36, 36);
	}

	void test_caseC2_multiplierTwoWithoutSize() {
		NEEDS_FT();
		Rig r("[font]\nface=ko\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set, 2));
		checkTtf(set, 0, 32, 32);
	}

	// D: ko,ngotb16 with no size: own size = SVF cell.
	void test_caseD_ownSizeIsTheSvfCell() {
		NEEDS_FT();
		Rig r("[font]\nface=ko,ngotb16\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		checkTtf(set, 0, 16, 16);
		checkScale(set, 1, 1, 1);
		TS_ASSERT(r.warnings.empty());
	}

	// E: size 18: 9/8 for both.
	void test_caseE_nineEighths() {
		NEEDS_FT();
		Rig r("[font]\nface=ko,ngotb16\nsize=18\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		checkTtf(set, 0, 18, 18);
		checkScale(set, 1, 9, 8);
	}

	// F: size 24: 3/2.
	void test_caseF_threeHalves() {
		NEEDS_FT();
		Rig r("[font]\nface=ko,ngotb16\nsize=24\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		checkTtf(set, 0, 24, 24);
		checkScale(set, 1, 3, 2);
	}

	// G: ko px=20 makes T = 20: each face at its own size, r = 1.
	void test_caseG_ownPxIsTheTallest() {
		NEEDS_FT();
		Rig r("[ttf]\nko.px=20\n[font]\nface=ko,ngotb16\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		checkTtf(set, 0, 20, 20);
		checkScale(set, 1, 1, 1);
	}

	// H: size 17 on a 16 px SVF cell: chainFactor fails (17/16), warns, the TTF follows the 1/1 of the SVF.
	void test_caseH_chainFactorFailureKeepsTheChainConsistent() {
		NEEDS_FT();
		Rig r("[font]\nface=ko,ngotb16\nsize=17\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		checkTtf(set, 0, 16, 16);
		checkScale(set, 1, 1, 1);
		TS_ASSERT_EQUALS(r.warnings.size(), 1u);
		TS_ASSERT(has(r.warnings, "font 0: size=17 cannot scale 16 px cells (num and den 1..16)"));
	}

	// I: TTF only, 17: exact, no 1..16 cap.
	void test_caseI_noCapForTtfOnly() {
		NEEDS_FT();
		Rig r("[font]\nface=ko\nsize=17\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		checkTtf(set, 0, 17, 17);
		Rig big("[font]\nface=ko\nsize=255\n");
		Graphics::HiResFontSet b;
		TS_ASSERT(big.build(0, b));
		checkTtf(b, 0, 255, 255);	// 255/16 is not a ratio of 1..16 numbers
	}

	// J: px=16 ascent=14 at size 24: P 24, h 24, a = round(14 x 3/2) = 21.
	void test_caseJ_explicitAscentScales() {
		NEEDS_FT();
		Rig r("[ttf]\nko.px=16\nko.ascent=14\n[font]\nface=ko\nsize=24\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		checkTtf(set, 0, 24, 24);
		TS_ASSERT_EQUALS(ttf(set, 0)->getAscent(), 21);
	}

	// J2: an odd tie rounds half up: 17 x 3/2 = 25.5 -> 26 (P and h), 11 x 3/2 = 16.5 -> 17 (a).
	void test_caseJ2_halfUp() {
		NEEDS_FT();
		Rig r("[ttf]\nko.px=17\nko.height=16\nko.ascent=11\n[font]\nface=ko\nsize=24\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		checkTtf(set, 0, 26, 24);	// T = 16, r = 3/2: P 25.5 -> 26, h 24, a 16.5 -> 17
		TS_ASSERT_EQUALS(ttf(set, 0)->getAscent(), 17);
	}

	// K: SCUMM charset (fitLine 16), cell=glyph, align=cell, size 24: 3/2 fits to 1/1, so 16/16.
	void test_caseK_fitUnderAlignCell() {
		NEEDS_FT();
		Rig r("[font]\nface=ko\nsize=24\ncell=glyph\nalign=cell\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set, 1, 16));
		checkTtf(set, 0, 16, 16);
		TS_ASSERT(ttf(set, 0)->getAscent() <= 16);
	}

	// L: the same under align=game: the whole line must fit.
	void test_caseL_fitUnderAlignGame() {
		NEEDS_FT();
		Rig r("[font]\nface=ko\nsize=24\ncell=glyph\nalign=game\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set, 1, 16));
		checkTtf(set, 0, 16, 16);
		TS_ASSERT(ttf(set, 0)->getCellHeight() <= 16);
	}

	// Without cell=glyph the fit is not applied: size 24 stays 24 in a 16 px engine cell.
	void test_fitOnlyForCellGlyph() {
		NEEDS_FT();
		Rig r("[font]\nface=ko\nsize=24\ncell=game\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set, 1, 16));
		checkTtf(set, 0, 24, 24);
	}

	// A mixed chain fits as one: the SVF face and the TTF take the same factor.
	void test_mixedChainFitsTogether() {
		NEEDS_FT();
		Rig r("[font]\nface=ko,ngotb16\nsize=24\ncell=glyph\nalign=game\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set, 1, 16));
		// The SVF ascent 14 under the TTF's 15 makes the 1/1 line 15 + 2 = 17 rows: fitFactor takes 15/16 for both.
		checkTtf(set, 0, 15, 15);
		checkScale(set, 1, 15, 16);
	}

	// Per-face options: two names of one file are two faces with their own size.
	void test_hintingAndOwnSizeReachTheSizedFace() {
		NEEDS_FT();
		Rig r("[ttf]\nko.hinting=none\ncjk.px=20\ncjk.height=22\n[font]\nface=ko,cjk\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		checkTtf(set, 1, 20, 22);
		// T = 22: r = 1 (size 0), each at its own size
		checkTtf(set, 0, 16, 16);
	}

	// The collection index opens the face asked for: two options of one .ttc are two faces; a bad index warns and the face is skipped.
	void test_collectionIndexOpensThatFace() {
		NEEDS_FT();
		Rig r("[fonts]\nc0=data:fx/HRTEST.ttc\nc1=data:fx/HRTEST.ttc\nc9=data:fx/HRTEST.ttc\n[ttf]\nc1.index=1\nc9.index=9\n"
		      "[font]\nface=c0,c1\n[font.1]\nface=c9,ko\n");
		r.files.addBytes("data/fx/HRTEST.ttc", kHrTestTTC, sizeof(kHrTestTTC));
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		TS_ASSERT_EQUALS(set.getChain(0)->getSourceCount(), 2u);
		TS_ASSERT(ttf(set, 0) != ttf(set, 1));
		TS_ASSERT(r.warnings.empty());
		Graphics::HiResFontSet bad;
		TS_ASSERT(r.build(1, bad));
		TS_ASSERT_EQUALS(r.warnings.size(), 1u);
		TS_ASSERT(has(r.warnings, "face index 9"));
	}

	static bool note(const Graphics::HiResFontSet &set, const char *what) {
		return has(set.getNotes(), what);
	}

	// The fit guard (step 6) under align=cell: the factor 13/8 -> fit 1/1 leaves P = 13 whose chosen ascent overruns the 11 px
	// cell, so P steps down once: the final ascent fits and the note says so.
	void test_guardStepsDownUnderAlignCell() {
		NEEDS_FT();
		Rig r("[ttf]\nko.px=8\n[font]\nface=ko\nsize=13\ncell=glyph\nalign=cell\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set, 1, 11));
		checkTtf(set, 0, 12, 12);
		TS_ASSERT(ttf(set, 0)->getAscent() <= 11);
		TS_ASSERT(note(set, "font 0: face ko is 12 px, 1 below its rounded size, to fit the engine's 11 px cell"));
		Rig two("[ttf]\nko.px=8\n[font]\nface=ko\nsize=21\ncell=glyph\nalign=cell\n");
		Graphics::HiResFontSet b;
		TS_ASSERT(two.build(0, b, 1, 18));
		checkTtf(b, 0, 19, 19);	// two steps
		TS_ASSERT(ttf(b, 0)->getAscent() <= 18);
		TS_ASSERT(note(b, "font 0: face ko is 19 px, 2 below its rounded size, to fit the engine's 18 px cell"));
	}

	// Under align=game the whole line is the rule, and the ceiling of the fit already covers it: no step is taken.
	void test_guardUnderAlignGameTakesNoStep() {
		NEEDS_FT();
		Rig r("[ttf]\nko.px=8\n[font]\nface=ko\nsize=13\ncell=glyph\nalign=game\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set, 1, 11));
		TS_ASSERT(ttf(set, 0)->getCellHeight() <= 11);
		TS_ASSERT(!note(set, "below its rounded size"));
	}

	// A guard step keeps the explicit ascent in proportion: h and a follow P/P0.
	void test_guardKeepsAnExplicitAscentProportional() {
		NEEDS_FT();
		Rig r("[ttf]\nko.px=8\nko.ascent=7\n[font]\nface=ko\nsize=13\ncell=glyph\nalign=cell\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set, 1, 11));
		const Graphics::TtfSizedFace *f = ttf(set, 0);
		TS_ASSERT(f && f->getAscent() <= 11);
		TS_ASSERT(f && f->getPixelSize() <= 13);
	}

	// [ttf] hinting= reaches the sized face: a name with hinting=none is a different sized face of the same file.
	void test_hintingOptionSelectsTheSizedFace() {
		NEEDS_FT();
		Rig r("[fonts]\nkon=data:fx/HRTEST.ttf\nkol=data:fx/HRTEST.ttf\n[ttf]\nkon.hinting=none\nkol.hinting=light\n"
		      "[font]\nface=ko\n[font.1]\nface=kon\n[font.2]\nface=kol\n");
		Graphics::HiResFontSet a, n, l;
		TS_ASSERT(r.build(0, a));
		TS_ASSERT(r.build(1, n));
		TS_ASSERT(r.build(2, l));
		TS_ASSERT(ttf(a, 0) != ttf(n, 0));
		TS_ASSERT(ttf(a, 0) != ttf(l, 0));
		TS_ASSERT(ttf(n, 0) != ttf(l, 0));
		Graphics::TtfFace *face = r.cache->getTtf(r.map.faces["ko"], Graphics::kHiResLoadAuto, r.warnings);
		TS_ASSERT(face != nullptr);
		TS_ASSERT(ttf(a, 0) == r.cache->getTtfLibrary()->sizedFace(face, 16, Graphics::kHiResHintNormal, 16, 0));
		TS_ASSERT(ttf(n, 0) == r.cache->getTtfLibrary()->sizedFace(face, 16, Graphics::kHiResHintNone, 16, 0));
		TS_ASSERT(ttf(l, 0) == r.cache->getTtfLibrary()->sizedFace(face, 16, Graphics::kHiResHintLight, 16, 0));
		// and still after a guard step (the stepped face keeps its hinting)
		Rig g("[fonts]\nkon=data:fx/HRTEST.ttf\n[ttf]\nkon.px=8\nkon.hinting=none\n[font]\nface=kon\nsize=13\ncell=glyph\nalign=cell\n");
		Graphics::HiResFontSet gs;
		TS_ASSERT(g.build(0, gs, 1, 11));
		Graphics::TtfFace *gf = g.cache->getTtf(g.map.faces["kon"], Graphics::kHiResLoadAuto, g.warnings);
		const Graphics::TtfSizedFace *gt = ttf(gs, 0);
		TS_ASSERT(gt && gt == g.cache->getTtfLibrary()->sizedFace(gf, gt->getPixelSize(), Graphics::kHiResHintNone, gt->getCellHeight(), 0));
		TS_ASSERT(gt && gt->getPixelSize() < 13);	// the guard stepped
	}

	// An ascent above the cell height (px and height unset at parse time) is clamped to h when the size is known.
	void test_ascentAboveTheCellIsClampedAtBuild() {
		NEEDS_FT();
		Rig r("[ttf]\nko.ascent=20\n[font]\nface=ko\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set));
		TS_ASSERT_EQUALS(ttf(set, 0)->getCellHeight(), 16);
		TS_ASSERT_EQUALS(ttf(set, 0)->getAscent(), 16);
	}

	// The width of a TrueType box counts in the fit: a 16 px face (16 wide) at 28 does not fit a 16 wide cell (more steps than the guard takes).
	void test_widthOfTheTtfBoxIsFitted() {
		NEEDS_FT();
		Rig r("[font]\nface=ko\nsize=28\ncell=glyph\nalign=cell\n");
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(0, set, 1, 40, 16));
		checkTtf(set, 0, 16, 16);
		TS_ASSERT(ttf(set, 0)->getMaxCellWidth() <= 16);
	}
};
