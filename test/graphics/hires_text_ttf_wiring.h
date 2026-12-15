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

// Task 9b of the P10 plan: HiResFaceCache opens TrueType faces and HiResFontSet::build() makes sources of them.
namespace {

const char kWiringMap[] =
	"[map]\nversion=3\n"
	"[fonts]\nttf=data:fx/HRTEST.ttf\nng16p=data:fx/NG16P.SVF\nnoext=data:fx/HRFONT\nfake=data:fx/FAKE.ttf\njunk=data:fx/JUNK.ttf\n"
	"gone=data:fx/GONE.ttf\nwoff=data:fx/WOFF.ttf\npfa=data:fx/TYPE1.ttf\n"
	"[font]\nface=ttf,ng16p\n"
	"[font.2]\nface=ttf\n"
	"[font.3]\nface=ttf\nsize=24\n"
	"[font.4]\nface=ng16p,ttf\nsize=32\n"
	"[font.5]\nface=noext\n"
	"[font.6]\nface=fake\n"
	"[font.7]\nface=junk,ttf\n"
	"[font.8]\nface=gone\n"
	"[font.9]\nface=ng16p\n"
	"[font.10]\nface=woff\n"
	"[font.11]\nface=pfa,ttf\n";

}

class HiResTextTtfWiringTestSuite : public CxxTest::TestSuite {
	struct Rig {
		HiResTest::MemoryFiles files;
		Graphics::HiResMap map;
		Graphics::HiResFaceCache *cache;
		Common::Array<Common::String> warnings;
		Rig() : cache(nullptr) {
			files.addBytes("data/fx/HRTEST.ttf", kHrTestTTF, sizeof(kHrTestTTF));
			files.addBytes("data/fx/NG16P.SVF", kSvfAaNG16P, sizeof(kSvfAaNG16P));
			files.addBytes("data/fx/HRFONT", kHrTestTTF, sizeof(kHrTestTTF));	// a TrueType file with no font extension
			files.addBytes("data/fx/FAKE.ttf", kSvfAaNG16P, sizeof(kSvfAaNG16P));	// an SVF file named .ttf
			files.addText("data/fx/JUNK.ttf", "this is not a font at all");
			files.addText("data/fx/WOFF.ttf", "wOFF\0\1\0\0 a web font, not an sfnt");
			files.addText("data/fx/TYPE1.ttf", "%!PS-AdobeFont-1.0: Test 1.0\n a Type 1 font, which FreeType would open");
			Common::MemoryReadStream s((const byte *)kWiringMap, strlen(kWiringMap));
			TS_ASSERT(Graphics::HiResFontMap::load(s, "WIRING.MAP", Common::Path("game"), Graphics::HiResMapQualifiers(), map));
			cache = new Graphics::HiResFaceCache(files);
		}
		~Rig() { delete cache; }
		bool build(int id, Graphics::HiResFontSet &set, int multiplier = 1, bool ttfDraws = true) {
			Common::Array<Common::String> w;
			const Graphics::HiResIdPlan plan = Graphics::compileIdPlan(map, id, w);
			Graphics::HiResBuildParams params;
			params.multiplier = multiplier;
			params.ttfDraws = ttfDraws;
			const bool ok = set.build(plan, map, *cache, warnings, params);
			return ok;
		}
		bool warned(const char *what) const {
			for (uint i = 0; i < warnings.size(); ++i)
				if (warnings[i].contains(what))
					return true;
			return false;
		}
	};

	static const Graphics::TtfGlyphSource *ttfSource(const Graphics::HiResFontSet &set, uint chain, uint source) {
		const Graphics::HiResGlyphSource *s = set.getChain(chain)->getSource(source);
		return s->getSvfRun() ? nullptr : static_cast<const Graphics::TtfGlyphSource *>(s);
	}

public:
	void test_aChainOfATtfAndAnSvfFaceBuildsTwoSourcesInOrder() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_SKIP("no FreeType");
			return;
		}
		Rig r;
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(1, set));
		TS_ASSERT(r.warnings.empty());
		const Graphics::HiResSourceChain *c = set.getChain(0);
		TS_ASSERT_EQUALS(c->getSourceCount(), 2u);
		TS_ASSERT(c->getSource(0)->getSvfRun() == nullptr);
		TS_ASSERT(c->getSource(0)->isCoverage());
		TS_ASSERT(c->getSource(1)->getSvfRun() != nullptr);
		TS_ASSERT_EQUALS(c->getFaceCount(), 2u);	// the TrueType face and the one SVF face
		TS_ASSERT(set.hasCoverage());
		// 'A' is in both faces: the first source draws it. A syllable the test font lacks falls to the SVF face.
		TS_ASSERT(c->sourceFor('A') == c->getSource(0));
		TS_ASSERT(c->sourceFor(0xAC01) == c->getSource(1));
		// The TrueType face is sized to the chain's tallest SVF cell (no size=).
		TS_ASSERT_EQUALS(ttfSource(set, 0, 0)->getSizedFace()->getPixelSize(), c->getSource(1)->getCellHeight());
	}

	void test_theTtfFaceFollowsTheChainsTextSizeAndTheMultiplier() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_SKIP("no FreeType");
			return;
		}
		Rig r;
		Graphics::HiResFontSet plain, sized, svfFirst, doubled;
		TS_ASSERT(r.build(2, plain));	// a TrueType-only chain, no size=: 16
		TS_ASSERT_EQUALS(ttfSource(plain, 0, 0)->getSizedFace()->getPixelSize(), 16);
		TS_ASSERT(r.build(3, sized));	// size=24: 24 px, no 1..16 cap on the factor
		TS_ASSERT_EQUALS(ttfSource(sized, 0, 0)->getSizedFace()->getPixelSize(), 24);
		TS_ASSERT_EQUALS(ttfSource(sized, 0, 0)->getCellHeight(), 24);
		TS_ASSERT(r.build(4, svfFirst));	// size=32 on a 16 px SVF face: the TrueType face is 32 px too
		TS_ASSERT_EQUALS(svfFirst.getChain(0)->getSourceCount(), 2u);
		TS_ASSERT(svfFirst.getChain(0)->getSource(0)->getSvfRun() != nullptr);
		TS_ASSERT_EQUALS(ttfSource(svfFirst, 0, 1)->getSizedFace()->getPixelSize(), 32);
		TS_ASSERT(r.build(2, doubled, 2));	// scale=1 draws the face doubled: multiplier 2
		TS_ASSERT_EQUALS(ttfSource(doubled, 0, 0)->getSizedFace()->getPixelSize(), 32);
		TS_ASSERT(r.warnings.empty());
	}

	void test_twoSetsShareOneFaceAndOneSizedFace() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_SKIP("no FreeType");
			return;
		}
		Rig r;
		Graphics::HiResFontSet a, b;
		TS_ASSERT(r.build(2, a));
		TS_ASSERT(r.build(2, b));
		TS_ASSERT(ttfSource(a, 0, 0)->getSizedFace() == ttfSource(b, 0, 0)->getSizedFace());
		TS_ASSERT_EQUALS(r.files.opens, 1);	// the file was opened once
	}

	void test_aTrueTypeFileWithoutAFontExtensionIsRefused() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_SKIP("no FreeType");
			return;
		}
		Rig r;
		Graphics::HiResFontSet set;
		TS_ASSERT(!r.build(5, set));
		TS_ASSERT_EQUALS(r.warnings.size(), 1u);
		TS_ASSERT(r.warned("the file is TrueType/OpenType but its name has no font extension"));
		TS_ASSERT_EQUALS(set.getChain(0)->getSourceCount(), 0u);
		// Asked again, the refusal is remembered: no second warning.
		Graphics::HiResFontSet again;
		r.build(5, again);
		TS_ASSERT_EQUALS(r.warnings.size(), 1u);
	}

	void test_anSvfFileNamedTtfIsRefused() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_SKIP("no FreeType");
			return;
		}
		Rig r;
		Graphics::HiResFontSet set;
		TS_ASSERT(!r.build(6, set));
		TS_ASSERT_EQUALS(r.warnings.size(), 1u);
		TS_ASSERT(r.warned("the file is an SVF face but its name has a font extension"));
		TS_ASSERT_EQUALS(set.getChain(0)->getSourceCount(), 0u);
	}

	void test_aBrokenAndAMissingFontWarnAndTheRestOfTheChainDraws() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_SKIP("no FreeType");
			return;
		}
		Rig r;
		Graphics::HiResFontSet set, gone;
		TS_ASSERT(r.build(7, set));	// junk.ttf is refused, ttf draws
		TS_ASSERT_EQUALS(r.warnings.size(), 1u);
		TS_ASSERT(r.warned("junk"));
		TS_ASSERT(r.warned("not an SVF v3 face or a TrueType/OpenType font"));
		TS_ASSERT_EQUALS(set.getChain(0)->getSourceCount(), 1u);
		TS_ASSERT_EQUALS(set.getAdvance('A'), 8);
		TS_ASSERT(!r.build(8, gone));
		TS_ASSERT(r.warned("gone"));
		TS_ASSERT(r.warned("not found"));
	}

	// Only 0x00010000, "true", "OTTO" and "ttcf" are TrueType/OpenType (3.2): a WOFF or a Type 1 font named .ttf is refused with the
	// plan's message, not handed to FreeType (which opens Type 1 and makes a Unicode cmap of its glyph names).
	void test_aWoffOrType1FileNamedTtfIsRefused() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_SKIP("no FreeType");
			return;
		}
		Rig r;
		Graphics::HiResFontSet woff, pfa;
		TS_ASSERT(!r.build(10, woff));
		TS_ASSERT_EQUALS(r.warnings.size(), 1u);
		TS_ASSERT(r.warned("woff"));
		TS_ASSERT(r.warned("not an SVF v3 face or a TrueType/OpenType font"));
		TS_ASSERT_EQUALS(woff.getChain(0)->getSourceCount(), 0u);
		TS_ASSERT(r.build(11, pfa));	// the Type 1 face is refused, the TrueType face after it draws
		TS_ASSERT_EQUALS(r.warnings.size(), 2u);
		TS_ASSERT_EQUALS(pfa.getChain(0)->getSourceCount(), 1u);
	}

	void test_withoutFreeTypeATtfFaceIsOneNoteAndNoSource() {
		if (Graphics::TtfLibrary::isBuilt()) {
			TS_SKIP("FreeType is built");
			return;
		}
		Rig r;
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(1, set));	// the SVF face still draws
		TS_ASSERT(r.warnings.empty());
		TS_ASSERT_EQUALS(set.getChain(0)->getSourceCount(), 1u);
		TS_ASSERT(set.getChain(0)->getSource(0)->getSvfRun() != nullptr);
		TS_ASSERT_EQUALS(set.getNotes().size(), 1u);
		TS_ASSERT_EQUALS(set.getNotes()[0], "font 1: face ttf is TrueType; this build has no FreeType");
		Graphics::HiResFontSet only;
		TS_ASSERT(!r.build(2, only));
		TS_ASSERT_EQUALS(only.getChain(0)->getSourceCount(), 0u);
		TS_ASSERT_EQUALS(only.getNotes().size(), 1u);
		TS_ASSERT_EQUALS(r.files.opens, 1);	// the TrueType file was never opened
	}

	void test_aPureSvfChainHasNoTtfLibrary() {
		Rig r;
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(9, set));
		TS_ASSERT_EQUALS(set.getChain(0)->getSourceCount(), 1u);
		TS_ASSERT(set.getChain(0)->getSource(0)->getSvfRun() != nullptr);
		TS_ASSERT(r.warnings.empty());
		TS_ASSERT(set.getNotes().empty());
	}

	// P10 3.5 safety net: a screen that cannot draw TrueType (params.ttfDraws false) builds the chain without its TrueType faces,
	// with one note per face and chain; the exact texts are part of the engine log.
	void test_ttfDrawsFalseLeavesTheTtfFaceOutWithANote() {
		Rig r;
		Graphics::HiResFontSet set;
		TS_ASSERT(r.build(1, set, 1, false));	// face=ttf,ng16p
		TS_ASSERT_EQUALS(set.getChain(0)->getSourceCount(), 1u);
		TS_ASSERT(set.getChain(0)->getSource(0)->getSvfRun() != nullptr);
		TS_ASSERT_EQUALS(set.getNotes().size(), 1u);
		if (set.getNotes().size() == 1) {
			const char *const want = Graphics::TtfLibrary::isBuilt() ? "font 1: face ttf is TrueType (anti-aliased only); not used on this screen" :
			                                                           "font 1: face ttf is TrueType; this build has no FreeType";
			TS_ASSERT_EQUALS(set.getNotes()[0], want);
		}
		// The same note is not given twice for the same face.
		Graphics::HiResFontSet again;
		TS_ASSERT(r.build(1, again, 2, false));
		TS_ASSERT_EQUALS(again.getNotes().size(), 1u);
	}

	void test_aTtfOnlyChainWithoutDrawsBuildsNothing() {
		Rig r;
		Graphics::HiResFontSet set;
		TS_ASSERT(!r.build(2, set, 1, false) || set.getChainCount() == 0);	// face=ttf only
		TS_ASSERT_EQUALS(set.getNotes().size(), 1u);
	}

	void test_takeTtfWarningsOnACacheThatNeverUsedTtfIsEmpty() {
		Rig r;
		Common::Array<Common::String> out;
		r.cache->takeTtfWarnings(out);
		TS_ASSERT(out.empty());
	}

	// hires_text_ttf_hinting reaches the build through params.hinting; a face's own [ttf] hinting= wins.
	void test_paramsHintingIsTheDefaultAndTheMapsHintingWins() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		Rig r;
		const char *const text = "[map]\nversion=3\n[fonts]\nplain=data:fx/HRTEST.ttf\nown=data:fx/HRTEST.ttf\n[ttf]\nown.hinting=light\n"
		                         "[font]\nface=plain\n[font.2]\nface=own\n";
		Common::MemoryReadStream in((const byte *)text, strlen(text));
		r.map = Graphics::HiResMap();
		TS_ASSERT(Graphics::HiResFontMap::load(in, "H.MAP", Common::Path("game"), Graphics::HiResMapQualifiers(), r.map));
		const Graphics::HiResHinting hs[] = { Graphics::kHiResHintNormal, Graphics::kHiResHintNone };
		for (uint i = 0; i < 2; ++i) {
			Graphics::HiResFontSet a, b;
			Common::Array<Common::String> w;
			Graphics::HiResBuildParams params;
			params.hinting = hs[i];
			TS_ASSERT(a.build(Graphics::compileIdPlan(r.map, 0, w), r.map, *r.cache, w, params));
			TS_ASSERT(b.build(Graphics::compileIdPlan(r.map, 2, w), r.map, *r.cache, w, params));
			TS_ASSERT_EQUALS(ttfSource(a, 0, 0)->getSizedFace()->getHinting(), hs[i]);
			TS_ASSERT_EQUALS(ttfSource(b, 0, 0)->getSizedFace()->getHinting(), Graphics::kHiResHintLight);
		}
	}

	// [preload] is for streamed SVF faces; a TrueType face is never preloaded, and the set says so once.
	void test_preloadOfATtfFaceIsIgnoredWithOneNote() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		Rig r;
		r.files.addText("data/fx/WARM.TXT", "AI");
		const char *const text = "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\n[preload]\nko=data:fx/WARM.TXT\n[font]\nface=ko\n[font.2]\nface=ko\n";
		Common::MemoryReadStream in((const byte *)text, strlen(text));
		r.map = Graphics::HiResMap();
		TS_ASSERT(Graphics::HiResFontMap::load(in, "P.MAP", Common::Path("game"), Graphics::HiResMapQualifiers(), r.map));
		Graphics::HiResFontSet a, b;
		TS_ASSERT(r.build(0, a));
		TS_ASSERT(r.warnings.empty());
		TS_ASSERT_EQUALS(a.getNotes().size(), 1u);
		if (a.getNotes().size())
			TS_ASSERT_EQUALS(a.getNotes()[0], "font 0: [preload] of face ko is ignored: TrueType faces are not preloaded");
		TS_ASSERT_EQUALS(a.getChain(0)->getSourceCount(), 1u);	// the face still draws
		TS_ASSERT(r.build(2, b));
		TS_ASSERT_EQUALS(b.getNotes().size(), 1u);
	}
};
