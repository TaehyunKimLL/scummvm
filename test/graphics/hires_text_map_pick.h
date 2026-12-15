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

#include "graphics/hires_text/font_set.h"
#include "graphics/hires_text/map_pick.h"
#include "graphics/hires_text/ttfface.h"

#include "test/graphics/hires_support.h"
#include "test/graphics/hires_ttf_fixture.h"
#include "test/graphics/svf_fixture_aa.h"

namespace {

const char kSvfMap[] = "[map]\nversion=3\n[fonts]\nko=data:fixture/JAMO.SVF\n[font]\nface=ko\n";
const char kBitMap[] = "[map]\nversion=3\n[fonts]\nko=data:fixture/MARKS.SVF\n[font]\nface=ko\n";
const char kGoneMap[] = "[map]\nversion=3\n[fonts]\nko=data:fonts/GONE.SVF\n[font]\nface=ko\n";
const char kOldMap[] = "[map]\nversion=2\n";
// P10 T3b: TrueType maps. `ko` is HRTEST.ttf (data:fx/), `neo` the 1 bpp JAMO fixture, `ng` a 2 bpp SVF face.
const char kTtfMap[] = "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\n[font]\nface=ko\n";
const char kMixedMap[] = "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\nneo=data:fixture/JAMO.SVF\n[font]\nface=ko,neo\n";
const char kAltMap[] = "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\nneo=data:fixture/JAMO.SVF\n[font]\nface=ko\n[font:clut8]\nface=neo\n";
const uint32 kClut8 = 1u << Graphics::kHiResTargetClut8;
const uint32 kRgb565 = 1u << Graphics::kHiResTargetRgb565;
const uint32 kRgb888 = 1u << Graphics::kHiResTargetRgb888;

} // End of anonymous namespace

class HiResTextMapPickTestSuite : public CxxTest::TestSuite {
	bool pick(HiResTest::MemoryFiles &files, const Graphics::HiResOptions &o, Graphics::HiResPick &out,
	          Common::Array<Common::String> &notes) {
		return Graphics::pickHiResMap(o, Common::Path("game"), "ko", Graphics::HiResMapQualifiers(), Graphics::HiResPickContext(), files, out, notes);
	}

	void addTtf(HiResTest::MemoryFiles &files) {
		files.addBytes("data/fx/HRTEST.ttf", kHrTestTTF, sizeof(kHrTestTTF));
		files.addBytes("data/fx/NG16P.SVF", kSvfAaNG16P, sizeof(kSvfAaNG16P));
	}

	// The pick as SCI and SCUMM run it: a face cache for the coverage probe, the screen's offered targets.
	bool pickOn(HiResTest::MemoryFiles &files, const Graphics::HiResOptions &o, uint32 offered, Graphics::HiResPick &out,
	            Common::Array<Common::String> &notes, bool textLayer = false, Graphics::HiResRenderTarget queryTarget = Graphics::kHiResTargetAuto,
	            bool withFaces = true) {
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResPickContext ctx;
		ctx.offered = offered;
		ctx.textLayer = textLayer;
		ctx.faces = withFaces ? &cache : nullptr;
		Graphics::HiResMapQualifiers q;
		q.target = queryTarget;
		return Graphics::pickHiResMap(o, Common::Path("game"), "ko", q, ctx, files, out, notes);
	}

public:
	void tearDown() override {
		Graphics::hiResForceNoTtf(false);
	}

	void test_order() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", kBitMap);
		files.addText("game/HiResVF.map", kSvfMap);
		Graphics::HiResOptions o;
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		TS_ASSERT(pick(files, o, p, notes));
		TS_ASSERT_EQUALS(p.kind, Graphics::kHiResFontSvf);
		TS_ASSERT_EQUALS(p.path.toString('/'), "game/HiResVF.map");
		o.font = Graphics::kHiResFontBitmap;
		TS_ASSERT(pick(files, o, p, notes));
		TS_ASSERT_EQUALS(p.kind, Graphics::kHiResFontBitmap);
		TS_ASSERT_EQUALS(p.path.toString('/'), "game/ko/HIRESBIT.MAP");
	}

	void test_languageFolderFirst() {
		HiResTest::MemoryFiles files;
		files.addText("game/HIRESVF.MAP", kOldMap);
		files.addText("game/KO/HIRESVF.MAP", kSvfMap);
		Graphics::HiResOptions o;
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		TS_ASSERT(pick(files, o, p, notes));
		TS_ASSERT_EQUALS(p.path.toString('/'), "game/KO/HIRESVF.MAP");
	}

	void test_skips() {
		HiResTest::MemoryFiles files;
		files.addText("game/HIRESVF.MAP", kGoneMap);
		files.addText("game/HIRESBIT.MAP", kOldMap);
		Graphics::HiResOptions o;
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		TS_ASSERT(!pick(files, o, p, notes));
		TS_ASSERT_EQUALS(notes.size(), Graphics::TtfLibrary::isBuilt() ? 3u : 2u);	// the TrueType kind is tried last
		TS_ASSERT_EQUALS(notes[0], "svf map HIRESVF.MAP: face ko is missing");
		TS_ASSERT(notes[1].hasPrefix("bitmap map HIRESBIT.MAP: does not load: HIRESBIT.MAP:1: map version 2 is not read"));
	}

	void test_namedMap() {
		HiResTest::MemoryFiles files;
		files.addText("game/HIRESVF.MAP", kSvfMap);
		files.addText("game/ko/MINE.MAP", kBitMap);
		Graphics::HiResOptions o;
		o.mapSet = true;
		o.map = "mine.map";
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		TS_ASSERT(pick(files, o, p, notes));
		TS_ASSERT_EQUALS(p.path.toString('/'), "game/ko/MINE.MAP");
		TS_ASSERT_EQUALS(p.kind, Graphics::kHiResFontAuto);
		o.map.clear();
		TS_ASSERT(!pick(files, o, p, notes));
		o = Graphics::HiResOptions();
		o.enabled = false;
		TS_ASSERT(!pick(files, o, p, notes));
	}

	// Gap 5: an explicit hires_text_map is checked for missing faces like a picked one; the engine then uses its own map.
	void test_namedMapWithAMissingFace() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/GONE.MAP", kGoneMap);
		files.addText("game/ko/MINE.MAP", kBitMap);
		Graphics::HiResOptions o;
		o.mapSet = true;
		o.map = "gone.map";
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		TS_ASSERT(!pick(files, o, p, notes));
		TS_ASSERT_EQUALS(notes.back(), "hires_text_map gone.map: face ko is missing");
		// a [font.N] value with no face on disk too; one face of a chain on disk is enough
		files.addText("game/ko/IDS.MAP", "[map]\nversion=3\n[fonts]\nko=data:fixture/JAMO.SVF\ngone=data:fonts/GONE.SVF\n"
		                                  "[font]\nface=ko\n[font.3]\nface=gone\n");
		o.map = "ids.map";
		TS_ASSERT(!pick(files, o, p, notes));
		TS_ASSERT_EQUALS(notes.back(), "hires_text_map ids.map: face gone is missing");
		files.addText("game/ko/HALF.MAP", "[map]\nversion=3\n[fonts]\nko=data:fixture/JAMO.SVF\ngone=data:fonts/GONE.SVF\n"
		                                   "[font]\nface=gone,ko\n");
		o.map = "half.map";
		TS_ASSERT(pick(files, o, p, notes));
		o.map = "mine.map";
		TS_ASSERT(pick(files, o, p, notes));
	}

	// --- P10 3.5: where TrueType cannot draw ---

	void test_ttfMapIsPickedWhereItDraws() {
		HiResTest::MemoryFiles files;
		addTtf(files);
		files.addText("game/ko/HIRESTTF.MAP", kTtfMap);
		Graphics::HiResOptions o;
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		const bool ft = Graphics::TtfLibrary::isBuilt();
		TS_ASSERT_EQUALS(pickOn(files, o, kClut8 | kRgb565, p, notes), ft);	// without FreeType the kind is not in the order
		if (!ft)
			return;
		TS_ASSERT_EQUALS(p.kind, Graphics::kHiResFontTtf);
		TS_ASSERT_EQUALS(p.target, Graphics::kHiResTargetRgb565);	// a TrueType face is coverage: rgb where offered
		TS_ASSERT_EQUALS(p.blend, Graphics::kHiResBlendAuto);
		TS_ASSERT_EQUALS(notes.size(), 2u);	// the svf and bitmap maps are not in the game folder
	}

	void test_ttfMapPassedOverWhereItCannotDraw() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		addTtf(files);
		files.addText("game/ko/HIRESTTF.MAP", kTtfMap);
		const char *cannot = "ttf map HIRESTTF.MAP: face ko is TrueType, which this screen cannot draw";
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		// render_target=clut8
		Graphics::HiResOptions o;
		o.target = Graphics::kHiResTargetClut8;
		TS_ASSERT(!pickOn(files, o, kClut8 | kRgb565, p, notes));
		TS_ASSERT_EQUALS(notes.back(), Common::String(cannot) + " (target clut8)");
		// the backend offers no rgb: auto resolves to clut8
		notes.clear();
		TS_ASSERT(!pickOn(files, Graphics::HiResOptions(), kClut8, p, notes));
		TS_ASSERT_EQUALS(notes.back(), Common::String(cannot) + " (target clut8)");
		// hires_text_blend=off: auto resolves to clut8; and with an explicit rgb target the blend is named
		notes.clear();
		o = Graphics::HiResOptions();
		o.blend = Graphics::kHiResBlendOff;
		TS_ASSERT(!pickOn(files, o, kClut8 | kRgb565, p, notes));
		TS_ASSERT_EQUALS(notes.back(), Common::String(cannot) + " (target clut8)");
		notes.clear();
		o.target = Graphics::kHiResTargetRgb565;
		TS_ASSERT(!pickOn(files, o, kClut8 | kRgb565, p, notes));
		TS_ASSERT_EQUALS(notes.back(), Common::String(cannot) + " (target rgb565, blend off)");
		// the FM-Towns text layer
		notes.clear();
		TS_ASSERT(!pickOn(files, Graphics::HiResOptions(), kClut8 | kRgb565, p, notes, true));
		TS_ASSERT_EQUALS(notes.back(), Common::String(cannot) + " (target rgb565, text layer)");
		// the map's own [render] target=clut8
		files.addText("game/ko/HIRESTTF.MAP", "[map]\nversion=3\n[render]\ntarget=clut8\n[fonts]\nko=data:fx/HRTEST.ttf\n[font]\nface=ko\n");
		notes.clear();
		TS_ASSERT(!pickOn(files, Graphics::HiResOptions(), kClut8 | kRgb565, p, notes));
		TS_ASSERT_EQUALS(notes.back(), Common::String(cannot) + " (target clut8)");
		// [render:rgb] blend=off is not consulted (the blend comes from the map read without target sections)
		files.addText("game/ko/HIRESTTF.MAP", "[map]\nversion=3\n[render:rgb]\nblend=off\n[fonts]\nko=data:fx/HRTEST.ttf\n[font]\nface=ko\n");
		notes.clear();
		TS_ASSERT(pickOn(files, Graphics::HiResOptions(), kClut8 | kRgb565, p, notes));
		TS_ASSERT_EQUALS(p.target, Graphics::kHiResTargetRgb565);
		TS_ASSERT_EQUALS(p.blend, Graphics::kHiResBlendAuto);
	}

	void test_noFreeTypeLeavesTtfOutOfTheOrderWithANote() {
		HiResTest::MemoryFiles files;
		addTtf(files);
		files.addText("game/ko/HIRESTTF.MAP", kTtfMap);
		Graphics::hiResForceNoTtf(true);
		Graphics::HiResOptions o;
		o.font = Graphics::kHiResFontTtf;
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		TS_ASSERT(!pickOn(files, o, kClut8 | kRgb565, p, notes));
		TS_ASSERT_EQUALS(notes.size(), 3u);	// plus the svf and bitmap maps, which are not in the game folder
		TS_ASSERT_EQUALS(notes[0], "hires_text_font=ttf: this build has no FreeType; TrueType maps are not read");
	}

	void test_explicitTtfMapIsRefusedWhereItCannotDraw() {
		HiResTest::MemoryFiles files;
		addTtf(files);
		files.addText("game/ko/HIRESTTF.MAP", kTtfMap);
		Graphics::HiResOptions o;
		o.mapSet = true;
		o.map = "HIRESTTF.MAP";
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		if (Graphics::TtfLibrary::isBuilt()) {
			TS_ASSERT(pickOn(files, o, kClut8 | kRgb888, p, notes));
			TS_ASSERT_EQUALS(p.target, Graphics::kHiResTargetRgb888);
			notes.clear();
			Graphics::HiResOptions c = o;
			c.target = Graphics::kHiResTargetClut8;
			TS_ASSERT(!pickOn(files, c, kClut8 | kRgb888, p, notes));
			TS_ASSERT_EQUALS(notes.back(), "hires_text_map HIRESTTF.MAP: face ko is TrueType, which this screen cannot draw (target clut8)");
			notes.clear();
			Graphics::HiResOptions b = o;
			b.blend = Graphics::kHiResBlendOff;
			TS_ASSERT(!pickOn(files, b, kClut8 | kRgb888, p, notes));
			TS_ASSERT_EQUALS(notes.back(), "hires_text_map HIRESTTF.MAP: face ko is TrueType, which this screen cannot draw (target clut8)");
			notes.clear();
		}
		Graphics::hiResForceNoTtf(true);
		TS_ASSERT(!pickOn(files, o, kClut8 | kRgb888, p, notes));
		TS_ASSERT_EQUALS(notes.back(), "hires_text_map HIRESTTF.MAP: face ko is TrueType, which this build cannot draw (no FreeType)");
	}

	// A mixed map: the TrueType face is coverage where FreeType draws, so rgb; where it cannot it counts as no coverage: clut8, as before P10.
	void test_mixedMapTargetFollowsTheTtfCoverageRule() {
		HiResTest::MemoryFiles files;
		addTtf(files);
		files.addText("game/ko/MIX.MAP", kMixedMap);
		Graphics::HiResOptions o;
		o.mapSet = true;
		o.map = "MIX.MAP";
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		if (Graphics::TtfLibrary::isBuilt()) {
			TS_ASSERT(pickOn(files, o, kClut8 | kRgb565, p, notes));
			TS_ASSERT_EQUALS(p.target, Graphics::kHiResTargetRgb565);
		}
		Graphics::hiResForceNoTtf(true);
		TS_ASSERT(pickOn(files, o, kClut8 | kRgb565, p, notes));	// the SVF face of the chain is enough
		TS_ASSERT_EQUALS(p.target, Graphics::kHiResTargetClut8);
	}

	// A [font:clut8] alternative makes the map usable on clut8: the target sections are merged before the check.
	void test_clut8AlternativeIsAccepted() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		addTtf(files);
		files.addText("game/ko/ALT.MAP", kAltMap);
		Graphics::HiResOptions o;
		o.mapSet = true;
		o.map = "ALT.MAP";
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		o.target = Graphics::kHiResTargetClut8;
		TS_ASSERT(pickOn(files, o, kClut8 | kRgb565, p, notes));
		TS_ASSERT_EQUALS(p.target, Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(p.map.font.face.faces[0].name, Common::String("neo"));	// the clut8 chain, loaded with the target's sections
		o.target = Graphics::kHiResTargetRgb565;
		TS_ASSERT(pickOn(files, o, kClut8 | kRgb565, p, notes));
		TS_ASSERT_EQUALS(p.map.font.face.faces[0].name, Common::String("ko"));
	}

	// AGI's query carries its target (clut8): no cache, no coverage probe; a map whose CLUT8 chain is TrueType-only is not taken.
	void test_queryTargetIsUsedForEveryCandidate() {
		HiResTest::MemoryFiles files;
		addTtf(files);
		files.addText("game/ko/HIRESTTF.MAP", kTtfMap);
		files.addText("game/ko/ALT.MAP", kAltMap);
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		Graphics::HiResOptions o;
		o.mapSet = true;
		o.map = "HIRESTTF.MAP";
		TS_ASSERT(!pickOn(files, o, kClut8, p, notes, false, Graphics::kHiResTargetClut8, false));
		o.map = "ALT.MAP";
		notes.clear();
		const bool ft = Graphics::TtfLibrary::isBuilt();
		TS_ASSERT(pickOn(files, o, kClut8, p, notes, false, Graphics::kHiResTargetClut8, false));
		TS_ASSERT_EQUALS(p.target, Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(p.map.font.face.faces[0].name, Common::String("neo"));
		// an rgb query on a map that draws TrueType there
		o.map = "HIRESTTF.MAP";
		notes.clear();
		TS_ASSERT_EQUALS(pickOn(files, o, kClut8 | kRgb565, p, notes, false, Graphics::kHiResTargetRgb565, false), ft);
	}

	// Behaviour change for every kind (3.5 step 5): availability is checked on the TARGETED map.
	void test_availabilityIsCheckedOnTheTargetedMap() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/ONLYRGB.MAP", "[map]\nversion=3\n[fonts]\na=data:fixture/JAMO.SVF\nb=data:fonts/GONE.SVF\n"
		                                      "[font]\nface=a\n[font:rgb]\nface=b\n");
		files.addText("game/ko/REPLACED.MAP", "[map]\nversion=3\n[fonts]\na=data:fixture/JAMO.SVF\nb=data:fonts/GONE.SVF\n"
		                                       "[font]\nface=b\n[font:clut8]\nface=a\n");
		Graphics::HiResOptions o;
		o.mapSet = true;
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		o.map = "ONLYRGB.MAP";
		o.target = Graphics::kHiResTargetRgb565;
		TS_ASSERT(!pickOn(files, o, kClut8 | kRgb565, p, notes));	// the rgb chain has no face on disk
		TS_ASSERT_EQUALS(notes.back(), "hires_text_map ONLYRGB.MAP: face b is missing");
		o.target = Graphics::kHiResTargetClut8;
		TS_ASSERT(pickOn(files, o, kClut8 | kRgb565, p, notes));
		o.map = "REPLACED.MAP";
		TS_ASSERT(pickOn(files, o, kClut8 | kRgb565, p, notes));	// the base chain is replaced on clut8
		o.target = Graphics::kHiResTargetRgb565;
		TS_ASSERT(!pickOn(files, o, kClut8 | kRgb565, p, notes));
	}

	// An SVF map: target and blend are set on the pick (the default-map branch too: SCI/SCUMM take them from the pick).
	void test_pickSetsTargetAndBlend() {
		HiResTest::MemoryFiles files;
		addTtf(files);
		files.addText("game/ko/AA.MAP", "[map]\nversion=3\n[fonts]\nng=data:fx/NG16P.SVF\n[font]\nface=ng\n");
		files.addText("game/ko/AAOFF.MAP", "[map]\nversion=3\n[render]\nblend=off\n[fonts]\nng=data:fx/NG16P.SVF\n[font]\nface=ng\n");
		files.addText("game/ko/BIT.MAP", kBitMap);
		Graphics::HiResOptions o;
		o.mapSet = true;
		Graphics::HiResPick p;
		Common::Array<Common::String> notes;
		o.map = "AA.MAP";
		TS_ASSERT(pickOn(files, o, kClut8 | kRgb565 | kRgb888, p, notes));
		TS_ASSERT_EQUALS(p.target, Graphics::kHiResTargetRgb888);
		TS_ASSERT_EQUALS(p.blend, Graphics::kHiResBlendAuto);
		o.map = "AAOFF.MAP";
		TS_ASSERT(pickOn(files, o, kClut8 | kRgb565 | kRgb888, p, notes));
		TS_ASSERT_EQUALS(p.target, Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(p.blend, Graphics::kHiResBlendOff);
		o.map = "BIT.MAP";
		TS_ASSERT(pickOn(files, o, kClut8 | kRgb565 | kRgb888, p, notes));
		TS_ASSERT_EQUALS(p.target, Graphics::kHiResTargetClut8);
		o.map = "AA.MAP";
		o.target = Graphics::kHiResTargetRgb565;
		TS_ASSERT(pickOn(files, o, kClut8, p, notes));	// not offered: the next, clut8 (resolveRenderTarget's rule)
		TS_ASSERT_EQUALS(p.target, Graphics::kHiResTargetClut8);
	}

	// probeBpp / isCoverage: a TrueType face is coverage (8) where FreeType draws and the file is there, else 0.
	void test_probeBppOfATtfRef() {
		HiResTest::MemoryFiles files;
		addTtf(files);
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFaceRef ttf, gone, svf;
		ttf.name = "ko";
		ttf.data = true;
		ttf.path = Common::Path("fx/HRTEST.ttf");
		gone = ttf;
		gone.path = Common::Path("fx/GONE.ttf");
		svf.name = "ng";
		svf.data = true;
		svf.path = Common::Path("fx/NG16P.SVF");
		const bool ft = Graphics::TtfLibrary::isBuilt();
		TS_ASSERT_EQUALS(cache.probeBpp(ttf), ft ? 8u : 0u);
		TS_ASSERT_EQUALS(cache.isCoverage(ttf), ft);
		TS_ASSERT_EQUALS(cache.probeBpp(gone), 0u);
		TS_ASSERT(!cache.isCoverage(gone));
		TS_ASSERT_EQUALS(cache.probeBpp(svf), 2u);
		Graphics::hiResForceNoTtf(true);
		TS_ASSERT_EQUALS(cache.probeBpp(ttf), 0u);
		TS_ASSERT(!cache.isCoverage(ttf));
		TS_ASSERT_EQUALS(cache.probeBpp(svf), 2u);
	}
};
