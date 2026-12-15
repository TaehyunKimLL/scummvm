#include <cxxtest/TestSuite.h>

#include "test/graphics/hires_support.h"
#include "test/graphics/svf_fixture_aa.h"
#include "test/graphics/hires_ttf_fixture.h"

#include "graphics/hires_text/ttf_glyph_source.h"
#include "graphics/hires_text/ttfface.h"
#include "test/system/null_osystem.h"

#include "sci/graphics/hirestext.h"

class SciHiResTextTestSuite : public CxxTest::TestSuite {
	// The game's own font: 4 px wide, 8 high; records what it draws.
	class FakeFont : public Sci::GfxFont {
	public:
		Common::String *drawn;
		explicit FakeFont(Common::String *d) : drawn(d) {}
		byte getHeight() override { return 8; }
		byte getCharWidth(uint32 chr) override { return 4; }
		void draw(uint32 chr, int16 top, int16 left, byte color, bool greyedOutput) override {
			*drawn += Common::String::format("%c@%d,%d ", (char)chr, left, top);
		}
	};

	static const char *gameMap() {
		return "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n"
		       "[font]\nface=jamo\nrange.basic-latin=original\n"
		       "[font.300:clut8]\nshift=2\n";
	}

	static uint32 allTargets() {
		return (1 << Graphics::kHiResTargetClut8) | (1 << Graphics::kHiResTargetRgb565) | (1 << Graphics::kHiResTargetRgb888);
	}

public:
	void setUp() override {
		Common::install_null_g_system();
	}
	void tearDown() override {
		Common::uninstall_null_g_system();
	}

	void test_picksTheGameMap() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESVF.MAP", gameMap());
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT(t.isActive());
		TS_ASSERT_EQUALS(t.getPick().path.toString('/'), "game/ko/HIRESVF.MAP");
		// 1 bpp face: CLUT8 (the stamp) even where RGB is offered.
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT(!t.wantsRgb());
		TS_ASSERT(t.getFontSet(0));
		TS_ASSERT_EQUALS(t.getFontSet(300)->getShift(), 2); // the :clut8 section was merged
	}

	void test_screenFormatFollowsTheTarget() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESVF.MAP", gameMap());
		const Graphics::HiResRenderTarget targets[] = { Graphics::kHiResTargetRgb565, Graphics::kHiResTargetRgb555, Graphics::kHiResTargetRgb888 };
		for (uint i = 0; i < ARRAYSIZE(targets); ++i) {
			Sci::SciHiResText t;
			Common::Array<Common::String> notes;
			Graphics::HiResOptions o;
			o.target = targets[i];
			TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", allTargets() | (1 << Graphics::kHiResTargetRgb555), notes));
			TS_ASSERT_EQUALS(t.getTarget(), targets[i]);
			TS_ASSERT(t.wantsRgb());
			TS_ASSERT_EQUALS(Graphics::hiResTargetOf(t.getScreenFormat()), targets[i]);
			TS_ASSERT_EQUALS(Graphics::HiResFontMap::targetQualifier(t.getTarget()), Common::String("rgb"));
		}
		Sci::SciHiResText c;
		Common::Array<Common::String> notes;
		TS_ASSERT(c.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT(c.getScreenFormat().isCLUT8());
	}

	// G7 re-review M2: blend comes from the map WITHOUT target sections (AGI does the same, test/engines/agi/hirestext.h)
	void test_blendIsResolvedAgainstTheUntargetedMap() {
		static const char *const kFaces = "[fonts]\nng=data:aa/NG16P.SVF\nneo=data:fixture/JAMO.SVF\n[font]\nface=neo\nsize=16\n[font:rgb]\nface=ng,neo\n[font:clut8]\nface=neo\n";
		const struct { const char *render; Graphics::TextCompose::Mode want; } rows[] = {
			{ "", Graphics::TextCompose::kBlend },
			{ "[render:rgb]\nblend=off\n", Graphics::TextCompose::kBlend },
			{ "[render]\nblend=off\n[render:rgb]\nblend=on\n", Graphics::TextCompose::kThreshold },
		};
		for (uint i = 0; i < ARRAYSIZE(rows); ++i) {
			HiResTest::MemoryFiles files;
			files.addBytes("data/aa/NG16P.SVF", kSvfAaNG16P, sizeof(kSvfAaNG16P));
			const Common::String text = Common::String("[map]\nversion=3\n") + rows[i].render + kFaces; // MemoryFiles keeps the pointer
			files.addText("game/ko/HIRESVF.MAP", text.c_str());
			Sci::SciHiResText t;
			Graphics::HiResOptions o;
			o.target = Graphics::kHiResTargetRgb565;
			Common::Array<Common::String> notes;
			TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", allTargets(), notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb565);
			TS_ASSERT_EQUALS(t.getComposeMode(), rows[i].want);
		}
	}

	// AA faces for RGB, a 1 bpp face for CLUT8 (DESIGN 5.1: AA is for the RGB targets): [font:rgb] over [font:clut8].
	static const char *pairedMap() {
		return "[map]\nversion=3\n[fonts]\nng=data:aa/NG16P.SVF\nja=data:aa/NG16JA.SVF\nneo=data:fixture/JAMO.SVF\n"
		       "[font]\nface=neo\nsize=16\n"
		       "[font:rgb]\nface=ng,ja,neo\n"
		       "[font:clut8]\nface=neo\n";
	}

	static void addAaFaces(HiResTest::MemoryFiles &files) {
		files.addBytes("data/aa/NG16P.SVF", kSvfAaNG16P, sizeof(kSvfAaNG16P));
		files.addBytes("data/aa/NG16JA.SVF", kSvfAaNG16JA, sizeof(kSvfAaNG16JA));
	}

	// The bpp of the faces of the chain that draws Hangul in the set of font @p id, "2 2 1".
	static Common::String chainBpps(const Graphics::HiResFontSet *set) {
		const Graphics::HiResSourceChain *c = set->getChain(set->route(0xAC00));
		Common::String out;
		for (uint i = 0; i < c->getFaceCount(); ++i)
			out += Common::String::format(i ? " %u" : "%u", c->getFaceBpp(i));
		return out;
	}

	// The coverage levels the set draws "가똠" with, as a bit set of 0: 85, 1: 170, 2: 255, 3: anything else.
	static uint levelsOf(const Graphics::HiResFontSet *set) {
		Graphics::TextPlane plane;
		plane.create(64, 24, 1);
		set->drawText("\xea\xb0\x80\xeb\x98\xa0", 6, 2, 16, plane, 1);
		uint bits = 0;
		for (int y = 0; y < 24; ++y)
			for (int x = 0; x < 64; ++x) {
				const byte c = plane.getCoverage(x, y);
				if (c == 85)
					bits |= 1;
				else if (c == 170)
					bits |= 2;
				else if (c == 255)
					bits |= 4;
				else if (c)
					bits |= 8;
			}
		return bits;
	}

	void test_aaForRgbAndOneBppForClut8() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESVF.MAP", pairedMap());
		addAaFaces(files);
		const uint32 all = allTargets() | (1 << Graphics::kHiResTargetRgb555);
		// auto: a face has coverage, so RGB (32-bit where offered), and the [font:rgb] chain is the AA one
		{
			Sci::SciHiResText t;
			Common::Array<Common::String> notes;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", all, notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb888);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "2 2 1");
			TS_ASSERT_EQUALS(levelsOf(t.getFontSet(0)), 7u);	// 85, 170, 255 and nothing else
		}
		const Graphics::HiResRenderTarget rgb[] = { Graphics::kHiResTargetRgb565, Graphics::kHiResTargetRgb555, Graphics::kHiResTargetRgb888 };
		for (uint i = 0; i < ARRAYSIZE(rgb); ++i) {
			Sci::SciHiResText t;
			Common::Array<Common::String> notes;
			Graphics::HiResOptions o;
			o.target = rgb[i];
			TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", all, notes));
			TS_ASSERT_EQUALS(t.getTarget(), rgb[i]);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "2 2 1");
		}
		// CLUT8 asked for: the [font:clut8] chain, the 1 bpp face alone, whole coverage only
		{
			Sci::SciHiResText t;
			Common::Array<Common::String> notes;
			Graphics::HiResOptions o;
			o.target = Graphics::kHiResTargetClut8;
			TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", all, notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
			TS_ASSERT(!t.wantsRgb());
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "1");
			TS_ASSERT_EQUALS(levelsOf(t.getFontSet(0)), 4u);	// only 255
			TS_ASSERT_EQUALS(t.coverageOnClut8Warnings(), 0u);
		}
	}

	// auto with an AA map follows what the backend offers: 888 where offered, else 565, else 555 (never the 1 bpp CLUT8 here).
	void test_autoPicksByWhatIsOffered() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESVF.MAP", pairedMap());
		addAaFaces(files);
		const uint32 clut = 1 << Graphics::kHiResTargetClut8, r565 = 1 << Graphics::kHiResTargetRgb565, r555 = 1 << Graphics::kHiResTargetRgb555,
		             r888 = 1 << Graphics::kHiResTargetRgb888;
		const struct { uint32 offered; Graphics::HiResRenderTarget want; } c[] = {
			{ clut | r565 | r555 | r888, Graphics::kHiResTargetRgb888 }, { clut | r565 | r555, Graphics::kHiResTargetRgb565 },
			{ clut | r555, Graphics::kHiResTargetRgb555 }, { clut, Graphics::kHiResTargetClut8 },
		};
		for (uint i = 0; i < ARRAYSIZE(c); ++i) {
			Sci::SciHiResText t;
			Common::Array<Common::String> notes;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", c[i].offered, notes));
			TS_ASSERT_EQUALS(t.getTarget(), c[i].want);
			TS_ASSERT_EQUALS(Graphics::hiResTargetOf(t.getScreenFormat()), c[i].want);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), c[i].want == Graphics::kHiResTargetClut8 ? "1" : "2 2 1");
		}
	}

	// A font built over a set (the SCI font cache keeps them) outlives a screen switch: the old sets are kept, so the font stays
	// usable (an ASan build reports the use after free of a deleted set), and the generation says the fonts are stale.
	void test_fontsOutliveTheScreenSwitch() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESVF.MAP", pairedMap());
		addAaFaces(files);
		const uint32 all = allTargets() | (1 << Graphics::kHiResTargetRgb555);
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", all, notes));
		TS_ASSERT(t.createPlane(320, 200));
		Common::String drawn;
		Sci::GfxFontHiRes font(new FakeFont(&drawn), *t.getFontSet(0), t.getPlane());
		const Graphics::HiResFontSet *before = t.getFontSet(0);
		const uint generation = t.getGeneration();
		Common::Array<Common::String> n;
		t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), n);
		TS_ASSERT(t.getGeneration() != generation);
		TS_ASSERT(t.getFontSet(0) != before);	// a new set for the new target
		// the old font draws through its old set
		TS_ASSERT(font.getCharWidth(0xAC00) > 0);
		font.draw(0xAC00, 10, 20, 15, false);
		TS_ASSERT(!t.getPlane().isEmpty());
		// the font cache's side: it asks takeStale() with the generation it built its fonts at (GfxCache::getFont), once per change
		uint seen = generation;
		TS_ASSERT(t.takeStale(seen));
		TS_ASSERT_EQUALS(seen, t.getGeneration());
		TS_ASSERT(!t.takeStale(seen));
		// the same text on the same screen again changes nothing
		const uint g2 = t.getGeneration();
		t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), n);
		TS_ASSERT_EQUALS(t.getGeneration(), g2);
	}

	// The backend gave another screen than the text resolved: the text follows it (map sections, font sets, the warning).
	void test_textFollowsTheScreenItGot() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESVF.MAP", pairedMap());
		addAaFaces(files);
		const uint32 all = allTargets() | (1 << Graphics::kHiResTargetRgb555);
		Common::Array<Common::String> notes;
		// 888 resolved, 565 given: still an RGB chain, a note
		{
			Sci::SciHiResText t;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", all, notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb888);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "2 2 1");
			Common::Array<Common::String> n;
			t.setScreenFormat(Graphics::hiResTargetFormat(Graphics::kHiResTargetRgb565), n);
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb565);
			TS_ASSERT_EQUALS(n.size(), 1u);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "2 2 1");
			n.clear();
			t.setScreenFormat(Graphics::hiResTargetFormat(Graphics::kHiResTargetRgb565), n);	// the same: nothing
			TS_ASSERT(n.empty());
		}
		// an RGB request that ended as a CLUT8 screen: the [font:clut8] chain, the 1 bpp face alone
		{
			Sci::SciHiResText t;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", all, notes));
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "2 2 1");
			TS_ASSERT_EQUALS(t.getComposeMode(), Graphics::TextCompose::kBlend);
			Common::Array<Common::String> n;
			t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), n);
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
			TS_ASSERT(!t.wantsRgb());
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "1");
			TS_ASSERT_EQUALS(t.coverageOnClut8Warnings(), 0u);
			// the compose mode the driver is handed again after initScreen: the stamp now, the blend before
			TS_ASSERT_EQUALS(t.getComposeMode(), Graphics::TextCompose::kStamp);
		}
		// a map without [font:clut8]: the AA chain stays, and now the warning is given (once)
		{
			HiResTest::MemoryFiles f2;
			f2.addText("game/ko/HIRESVF.MAP", "[map]\nversion=3\n[fonts]\nng=data:aa/NG16P.SVF\nja=data:aa/NG16JA.SVF\n[font]\nface=ng,ja\nsize=16\n");
			addAaFaces(f2);
			Sci::SciHiResText t;
			TS_ASSERT(t.setup(&f2, Graphics::HiResOptions(), Common::Path("game"), "ko", all, notes));
			Common::Array<Common::String> n;
			t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), n);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "2 2");
			TS_ASSERT_EQUALS(t.coverageOnClut8Warnings(), 1u);
		}
		// an explicit render_target=clut8 wins over an RGB screen (the user's rgb_rendering): a paired map keeps its 1 bpp [font:clut8]
		// chain, the target and the generation do not change
		{
			Sci::SciHiResText t;
			Graphics::HiResOptions o;
			o.target = Graphics::kHiResTargetClut8;
			TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", all, notes));
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "1");
			Common::Array<Common::String> n;
			t.setScreenFormat(Graphics::hiResTargetFormat(Graphics::kHiResTargetRgb565), n);
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
			TS_ASSERT(n.empty());
			TS_ASSERT_EQUALS(t.getGeneration(), 0u);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "1");
			TS_ASSERT_EQUALS(t.getComposeMode(), Graphics::TextCompose::kStamp);
		}
		// an AA-only map on clut8 on an RGB screen: the stamp (the driver thresholds it there) and the one-time warning stay
		{
			HiResTest::MemoryFiles f3;
			f3.addText("game/ko/HIRESVF.MAP", "[map]\nversion=3\n[fonts]\nng=data:aa/NG16P.SVF\nja=data:aa/NG16JA.SVF\n[font]\nface=ng,ja\nsize=16\n");
			addAaFaces(f3);
			Sci::SciHiResText t;
			Graphics::HiResOptions o;
			o.target = Graphics::kHiResTargetClut8;
			TS_ASSERT(t.setup(&f3, o, Common::Path("game"), "ko", all, notes));
			Common::Array<Common::String> n;
			t.setScreenFormat(Graphics::hiResTargetFormat(Graphics::kHiResTargetRgb565), n);
			TS_ASSERT(!t.wantsRgb());
			TS_ASSERT_EQUALS(t.getComposeMode(), Graphics::TextCompose::kStamp);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "2 2");
			TS_ASSERT_EQUALS(t.coverageOnClut8Warnings(), 1u);
		}
		// an unknown screen format (RGBA4444) changes nothing
		{
			Sci::SciHiResText t;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", all, notes));
			Common::Array<Common::String> n;
			t.setScreenFormat(Graphics::PixelFormat(2, 4, 4, 4, 4, 12, 8, 4, 0), n);
			TS_ASSERT(n.empty());
			TS_ASSERT_EQUALS(t.getGeneration(), 0u);
		}
	}

	// A map that names an AA face for CLUT8 anyway (no [font:clut8]): the plane keeps the coverage and the sink stamps it at
	// 128 (the defined fallback); the engine says so once per font id.
	void test_aaFaceOnClut8IsStampedAndWarnedOnce() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESVF.MAP", "[map]\nversion=3\n[fonts]\nng=data:aa/NG16P.SVF\nja=data:aa/NG16JA.SVF\n[font]\nface=ng,ja\nsize=16\n");
		addAaFaces(files);
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		Graphics::HiResOptions o;
		o.target = Graphics::kHiResTargetClut8;
		TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(t.coverageOnClut8Warnings(), 0u);
		TS_ASSERT_EQUALS(chainBpps(t.getFontSet(0)), "2 2");
		TS_ASSERT_EQUALS(t.coverageOnClut8Warnings(), 1u);
		// once per font id (gap 7: each id names itself): the same id again gives no second warning, other ids one each
		TS_ASSERT(t.getFontSet(0));
		TS_ASSERT_EQUALS(t.coverageOnClut8Warnings(), 1u);
		TS_ASSERT(t.getFontSet(300));
		TS_ASSERT(t.getFontSet(4));
		TS_ASSERT_EQUALS(t.coverageOnClut8Warnings(), 3u);
		TS_ASSERT(t.getFontSet(300));
		TS_ASSERT_EQUALS(t.coverageOnClut8Warnings(), 3u);
		TS_ASSERT_EQUALS(levelsOf(t.getFontSet(0)), 7u);	// the plane has the levels; TextCompose::kStamp cuts them at 128
		TS_ASSERT_EQUALS(t.getComposeMode(), Graphics::TextCompose::kStamp);
	}

	void test_fallsBackToTheEngineMap() {
		HiResTest::MemoryFiles files;
		files.addText("data/hires_text/maps/korean-default.map",
		              "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\n");
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT_EQUALS(notes.back(), Common::String("using ") + Sci::SciHiResText::kDefaultMap);
	}

	void test_offWhenTheKeySaysSo() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESVF.MAP", gameMap());
		Graphics::HiResOptions o;
		o.enabled = false;
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(!t.setup(&files, o, Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT(!t.getFontSet(0));
	}

	void test_fontDrawsHangulIntoThePlane() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESVF.MAP", gameMap());
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT(t.createPlane(320, 200));
		Common::String drawn;
		Sci::GfxFontHiRes font(new FakeFont(&drawn), *t.getFontSet(0), t.getPlane());
		TS_ASSERT(font.getHeight() >= 8);
		TS_ASSERT_EQUALS(font.getCharWidth('A'), 4);          // the game's font
		const byte w = font.getCharWidth(0xAC00);              // 가: the face, low-res
		TS_ASSERT(w >= 4 && w <= 16);
		font.draw('A', 10, 20, 15, false);
		TS_ASSERT_EQUALS(drawn, "A@20,10 ");
		font.draw(0x18, 10, 30, 15, false);                    // a SCI symbol below U+0020: the game's
		TS_ASSERT_EQUALS(drawn, "A@20,10 \x18@30,10 ");
		TS_ASSERT(t.getPlane().isEmpty());
		font.draw(0xAC00, 10, 20, 15, false);
		TS_ASSERT(!t.getPlane().isEmpty());
		// Ink only inside the character's hi-res box, in colour 15.
		int ink = 0;
		for (int y = 0; y < t.getPlane().getHeight(); ++y)
			for (int x = 0; x < t.getPlane().getWidth(); ++x)
				if (t.getPlane().getCoverage(x, y)) {
					++ink;
					TS_ASSERT(x >= 40 && x < 40 + 2 * w && y >= 20 && y < 20 + 2 * font.getHeight());
					TS_ASSERT_EQUALS(t.getPlane().getIndex(x, y), 15);
				}
		TS_ASSERT(ink > 10);
		// A low-res fill over the character clears it (what GfxScreen does).
		t.getPlane().clearLowresRect(Common::Rect(20, 10, 20 + w, 10 + font.getHeight()));
		TS_ASSERT(t.getPlane().isEmpty());
	}

	// agy 5: shift= is applied once (it was added to the baseline and again inside drawChar()).
	void test_shiftMovesTheGlyphOnce() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESVF.MAP", gameMap());
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT(t.createPlane(320, 200));
		Common::String drawn;
		int topRow[2] = { -1, -1 };
		const int fonts[2] = { 0, 300 }; // shift 0 and shift 2
		for (int f = 0; f < 2; ++f) {
			t.getPlane().clearLowresRect(Common::Rect(0, 0, 320, 200));
			Sci::GfxFontHiRes font(new FakeFont(&drawn), *t.getFontSet(fonts[f]), t.getPlane());
			font.draw(0xAC00, 10, 20, 15, false);
			for (int y = 0; y < t.getPlane().getHeight() && topRow[f] < 0; ++y)
				for (int x = 0; x < t.getPlane().getWidth(); ++x)
					if (t.getPlane().getCoverage(x, y)) {
						topRow[f] = y;
						break;
					}
		}
		TS_ASSERT(topRow[0] >= 0 && topRow[1] >= 0);
		TS_ASSERT_EQUALS(topRow[1] - topRow[0], 2);
	}

	// --- P8: cell=, align=, advance=game and scale= (docs/korean/plans/P8-map-keys.md) ---

	// A game font with Latin only (an SCI font has no Hangul): 6 px wide, 8 high, the capitals' ink ending on row 7.
	class LatinFont : public Sci::GfxFont {
	public:
		byte getHeight() override { return 8; }
		byte getCharWidth(uint32 chr) override { return chr < 0x80 ? 6 : 0; }
		int getInkBottom(uint32 chr) override { return chr < 0x80 ? 7 : -1; }
		void draw(uint32 chr, int16 top, int16 left, byte color, bool greyedOutput) override {}
	};

	static const char *keysMap() {
		return "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\nmarks=data:fixture/MARKS.SVF\n"
		       "[font]\nface=jamo\nrange.basic-latin=original\n"
		       "[font.10]\ncell=game\nsize=32\n"
		       "[font.11]\nsize=32\n"
		       "[font.12]\nalign=font\n"
		       "[font.13]\nalign=game\n"
		       "[font.16]\nalign=game\nsize=12\n"
		       "[font.17]\nalign=game\ncell=game\nsize=32\n"
		       "[font.14]\nface=marks,jamo\nrange.basic-latin=same\nadvance=game\n"
		       "[font.15]\nface=marks,jamo\nrange.basic-latin=same\n";
	}

	// The plane's coverage after @p font drew U+AC00 at low-res (20, 10); @p rows gets the first and last ink row (-1: none).
	static Common::Array<byte> drawGa(Sci::SciHiResText &t, Sci::GfxFontHiRes &font, int &first, int &last) {
		t.getPlane().clearLowresRect(Common::Rect(0, 0, 320, 200));
		font.draw(0xAC00, 10, 20, 15, false);
		first = last = -1;
		for (int y = 0; y < t.getPlane().getHeight(); ++y)
			for (int x = 0; x < t.getPlane().getWidth(); ++x)
				if (t.getPlane().getCoverage(x, y)) {
					if (first < 0)
						first = y;
					last = y;
				}
		return HiResTest::coverageOf(t.getPlane());
	}

	// What the set draws with its baseline at @p baseline (hi-res) and the pen at hi-res x 40: the model of each align.
	static Common::Array<byte> expectGa(const Graphics::HiResFontSet &set, int baseline) {
		Graphics::TextPlane p;
		p.create(320, 200, 2);
		set.drawChar(0xAC00, 40, baseline, p, 15);
		return HiResTest::coverageOf(p);
	}

	bool setupKeys(Sci::SciHiResText &t, HiResTest::MemoryFiles &files, const Graphics::HiResOptions &o = Graphics::HiResOptions()) {
		files.addText("game/ko/HIRESVF.MAP", keysMap());
		Common::Array<Common::String> notes;
		return t.setup(&files, o, Common::Path("game"), "ko", allTargets(), notes) && t.createPlane(320, 200);
	}

	void test_cellGlyphGrowsTheLineCellGameCutsTheFace() {
		HiResTest::MemoryFiles files;
		Sci::SciHiResText t;
		TS_ASSERT(setupKeys(t, files));
		const Graphics::HiResFontSet &s0 = *t.getFontSet(0), &s10 = *t.getFontSet(10), &s11 = *t.getFontSet(11);
		Sci::GfxFontHiRes f0(new LatinFont(), s0, t.getPlane()), f10(new LatinFont(), s10, t.getPlane()),
			f11(new LatinFont(), s11, t.getPlane());
		const int line0 = s0.getAscent() + s0.getDescent(), line32 = s11.getAscent() + s11.getDescent();
		TS_ASSERT_LESS_THAN(16, line32);
		TS_ASSERT_EQUALS(f0.getHeight(), MAX(8, (line0 + 1) / 2));      // the default: as before
		TS_ASSERT_EQUALS(f11.getHeight(), (line32 + 1) / 2);            // cell=glyph: grown to the 32 px face
		TS_ASSERT_EQUALS(f10.getHeight(), 8);                           // cell=game: the game's 8 rows
		TS_ASSERT_EQUALS(f10.getCharWidth(0xAC00), f11.getCharWidth(0xAC00)); // the pen is advance='s business
		int first, last;
		const Common::Array<byte> cut = drawGa(t, f10, first, last);
		TS_ASSERT(first >= 20 && last < 36);                            // inside the line's 16 hi-res rows
		const Common::Array<byte> whole = drawGa(t, f11, first, last);
		TS_ASSERT(first >= 20 && last < 20 + 2 * f11.getHeight());
		// cell=game: the same placement as glyph would give in an 8-row line (centred), cut to it
		const int b = 20 + (16 - line32) / 2 + s10.getAscent();
		Common::Array<byte> want = expectGa(s10, b);
		for (int y = 0; y < 200 * 2; ++y)
			for (int x = 0; x < 640; ++x)
				if (y < 20 || y >= 36)
					want[y * 640 + x] = 0;
		TS_ASSERT(cut == want);
		TS_ASSERT(cut != whole);
	}

	void test_alignPlacesTheBaseline() {
		HiResTest::MemoryFiles files;
		Sci::SciHiResText t;
		TS_ASSERT(setupKeys(t, files));
		const Graphics::HiResFontSet &s0 = *t.getFontSet(0), &s12 = *t.getFontSet(12), &s13 = *t.getFontSet(13);
		Sci::GfxFontHiRes f0(new LatinFont(), s0, t.getPlane()), f12(new LatinFont(), s12, t.getPlane()),
			f13(new LatinFont(), s13, t.getPlane());
		const int a = s0.getAscent(), d = s0.getDescent();
		int first, last;
		// cell (default): centred in the line, as before
		TS_ASSERT(drawGa(t, f0, first, last) == expectGa(s0, 20 + (2 * f0.getHeight() - (a + d)) / 2 + a));
		// font: the face's line top on the line's top
		TS_ASSERT_EQUALS(f12.getHeight(), f0.getHeight());
		TS_ASSERT(drawGa(t, f12, first, last) == expectGa(s12, 20 + a));
		// game: the baseline on the game font's (ink of H I E X Z 0 ends on row 7: 14 hi-res rows below the top); the line
		// grows to hold the descent under it
		const int g = MAX(14, a); // the glyph whole: not above the line top
		TS_ASSERT_EQUALS(f13.getHeight(), MAX(MAX(8, (a + d + 1) / 2), (g + d + 1) / 2));
		TS_ASSERT(drawGa(t, f13, first, last) == expectGa(s13, 20 + g));
		// a smaller face: its baseline exactly on the game's row 14
		const Graphics::HiResFontSet &s16 = *t.getFontSet(16);
		Sci::GfxFontHiRes f16(new LatinFont(), s16, t.getPlane());
		TS_ASSERT_LESS_THAN(s16.getAscent(), 14);
		TS_ASSERT(drawGa(t, f16, first, last) == expectGa(s16, 20 + 14));
		// cell=game: the baseline stays on row 14 however tall the face, and the face is cut to the 16-row line
		const Graphics::HiResFontSet &s17 = *t.getFontSet(17);
		Sci::GfxFontHiRes f17(new LatinFont(), s17, t.getPlane());
		TS_ASSERT_LESS_THAN(14, s17.getAscent());
		TS_ASSERT_EQUALS(f17.getHeight(), 8);
		Common::Array<byte> want = expectGa(s17, 20 + 14);
		for (int y = 0; y < 400; ++y)
			for (int x = 0; x < 640; ++x)
				if (y < 20 || y >= 36)
					want[y * 640 + x] = 0;
		TS_ASSERT(drawGa(t, f17, first, last) == want);
		// a game font without the probes' ink: centred
		Common::String drawn;
		Sci::GfxFontHiRes blind(new FakeFont(&drawn), s13, t.getPlane());
		TS_ASSERT(drawGa(t, blind, first, last) == expectGa(s13, 20 + (2 * blind.getHeight() - (a + d)) / 2 + a));
	}

	void test_advanceGameIsTheGameFontsWidth() {
		HiResTest::MemoryFiles files;
		Sci::SciHiResText t;
		TS_ASSERT(setupKeys(t, files));
		Sci::GfxFontHiRes game(new LatinFont(), *t.getFontSet(14), t.getPlane()), font(new LatinFont(), *t.getFontSet(15), t.getPlane());
		TS_ASSERT_EQUALS(game.getCharWidth('i'), 6);                          // the game font's 6 px
		TS_ASSERT_EQUALS(font.getCharWidth('i'), (t.getFontSet(15)->getAdvance('i') + 1) / 2); // the face's
		TS_ASSERT_DIFFERS(font.getCharWidth('i'), 6);
		TS_ASSERT_EQUALS(game.getCharWidth(0xAC00), font.getCharWidth(0xAC00)); // no game glyph: the face's
	}

	void test_scaleOneDrawsFacePixelsAsGamePixels() {
		HiResTest::MemoryFiles f1, f2, f3;
		Sci::SciHiResText one, two, mapOne;
		Graphics::HiResOptions o;
		o.scale = 1;
		TS_ASSERT(setupKeys(one, f1, o));
		TS_ASSERT(setupKeys(two, f2));
		TS_ASSERT_EQUALS(one.getTextScale(), 1);
		TS_ASSERT_EQUALS(two.getTextScale(), 2);
		Sci::GfxFontHiRes a(new LatinFont(), *one.getFontSet(0), one.getPlane()), b(new LatinFont(), *two.getFontSet(0), two.getPlane());
		TS_ASSERT_EQUALS(a.getCharWidth(0xAC00), 2 * b.getCharWidth(0xAC00));
		const Graphics::HiResFontSet &s1 = *one.getFontSet(0), &s2 = *two.getFontSet(0);
		TS_ASSERT_EQUALS(s1.getAscent() + s1.getDescent(), 2 * (s2.getAscent() + s2.getDescent()));
		TS_ASSERT_EQUALS(a.getHeight(), MAX(8, (s1.getAscent() + s1.getDescent() + 1) / 2));
		// every face pixel is a 2x2 block: the plane at scale 1 is the scale 2 plane doubled
		int first, last;
		const Common::Array<byte> big = drawGa(one, a, first, last), small = drawGa(two, b, first, last);
		int ink = 0;
		for (int y = 0; y + 1 < 400; y += 2)
			for (int x = 0; x + 1 < 640; x += 2) {
				const byte c = big[y * 640 + x];
				TS_ASSERT(big[y * 640 + x + 1] == c && big[(y + 1) * 640 + x] == c && big[(y + 1) * 640 + x + 1] == c);
				ink += c != 0;
			}
		int smallInk = 0;
		for (uint i = 0; i < small.size(); ++i)
			smallInk += small[i] != 0;
		TS_ASSERT_EQUALS(ink, smallInk);
		// the map's [render] scale=1, and the setting beats it
		f3.addText("game/ko/HIRESVF.MAP", "[map]\nversion=3\n[render]\nscale=1\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\n");
		Common::Array<Common::String> notes;
		TS_ASSERT(mapOne.setup(&f3, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT_EQUALS(mapOne.getTextScale(), 1);
		Sci::SciHiResText mapOverridden;
		Graphics::HiResOptions o2;
		o2.scale = 2;
		TS_ASSERT(mapOverridden.setup(&f3, o2, Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT_EQUALS(mapOverridden.getTextScale(), 2);
	}

	void test_gameFontInkBottomOfTheResourceFormat() {
		TS_ASSERT_EQUALS(Sci::GfxFont().getInkBottom('H'), -1); // the base class has no glyphs
	}

	// --- P10 T3b: TrueType maps, the per-candidate pick and the re-pick on a screen change ---

	static const char *ttfMap() {
		return "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\n[font]\nface=ko\n";
	}

	static void addTtfFace(HiResTest::MemoryFiles &files) {
		files.addBytes("data/fx/HRTEST.ttf", kHrTestTTF, sizeof(kHrTestTTF));
	}

	static bool firstSourceIsTtf(const Graphics::HiResFontSet *set) {
		return set && set->getChain(0)->getSourceCount() && !set->getChain(0)->getSource(0)->getSvfRun();
	}

	void test_ttfMapIsPickedAndBuildsATtfSource() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESTTF.MAP", ttfMap());
		addTtfFace(files);
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");	// the map is refused without FreeType and the engine map is not in this fixture
			return;
		}
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT_EQUALS(t.getPick().kind, Graphics::kHiResFontTtf);
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb888);
		TS_ASSERT(firstSourceIsTtf(t.getFontSet(0)));
	}

	// LB1 and Camelot (HIRESTTF.MAP only): where TrueType cannot draw the engine's map is used, with the reason in the notes.
	void test_ttfMapOnAClut8ScreenFallsBackToTheEngineMap() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESTTF.MAP", ttfMap());
		addTtfFace(files);
		files.addText("data/hires_text/maps/korean-default.map", "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\n");
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		Graphics::HiResOptions o;
		o.target = Graphics::kHiResTargetClut8;
		TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT_EQUALS(t.getPick().path.toString('/'), "data/hires_text/maps/korean-default.map");
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(notes.back(), Common::String("using ") + Sci::SciHiResText::kDefaultMap);
		TS_ASSERT(t.getFontSet(0) && !firstSourceIsTtf(t.getFontSet(0)));
	}

	void test_explicitTtfMapWithBlendOffUsesTheEngineMap() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESTTF.MAP", ttfMap());
		addTtfFace(files);
		files.addText("data/hires_text/maps/korean-default.map", "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\n");
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		Graphics::HiResOptions o;
		o.mapSet = true;
		o.map = "HIRESTTF.MAP";
		o.blend = Graphics::kHiResBlendOff;
		TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT_EQUALS(t.getPick().path.toString('/'), "data/hires_text/maps/korean-default.map");
	}

	// RGB -> CLUT8 screen: the pick runs again, the TrueType map gives way to the engine's map (no Hangul-less game font).
	void test_screenChangeToClut8RepicksTheEngineMap() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESTTF.MAP", ttfMap());
		addTtfFace(files);
		files.addText("data/hires_text/maps/korean-default.map", "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\n");
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT_EQUALS(t.getPick().kind, Graphics::kHiResFontTtf);
		TS_ASSERT(firstSourceIsTtf(t.getFontSet(0)));
		const uint gen = t.getGeneration();
		Common::Array<Common::String> n;
		t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), n);
		TS_ASSERT_EQUALS(t.getPick().path.toString('/'), "data/hires_text/maps/korean-default.map");
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT(t.getGeneration() != gen);
		TS_ASSERT(t.getFontSet(0) && !firstSourceIsTtf(t.getFontSet(0)));
		TS_ASSERT_EQUALS(t.getComposeMode(), Graphics::TextCompose::kStamp);
	}

	// RGB -> another RGB screen keeps the TrueType map (it draws there), with the new target's sections.
	void test_screenChangeToAnotherRgbKeepsTheTtfMap() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESTTF.MAP", ttfMap());
		addTtfFace(files);
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		Common::Array<Common::String> n;
		t.setScreenFormat(Graphics::hiResTargetFormat(Graphics::kHiResTargetRgb565), n);
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb565);
		TS_ASSERT_EQUALS(t.getPick().kind, Graphics::kHiResFontTtf);
		TS_ASSERT(firstSourceIsTtf(t.getFontSet(0)));
	}

	// A chain with a 1 bpp alternative on a CLUT8 screen: the TrueType face is left out of the build (params.ttfDraws).
	void test_ttfFaceInAChainIsLeftOutOnClut8() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		addTtfFace(files);
		files.addText("game/ko/HIRESTTF.MAP", "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\nneo=data:fixture/JAMO.SVF\n[font]\nface=ko,neo\n");
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1u << Graphics::kHiResTargetClut8, notes));
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(t.getFontSet(0)->getChain(0)->getSourceCount(), 1u);
		TS_ASSERT(t.getFontSet(0)->getChain(0)->getSource(0)->getSvfRun() != nullptr);
	}

	// A glyph that fails to load shows up while text is measured or drawn, after the set was built: the next getFontSet() reports it.
	void test_aTtfGlyphFailureIsReportedAfterTheBuild() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		const Common::Array<byte> bad = HiResTest::brokenATtf();
		files.addBytes("data/fx/HRTEST.ttf", bad.data(), bad.size());
		files.addText("game/ko/HIRESTTF.MAP", ttfMap());
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		const Graphics::HiResFontSet *set = t.getFontSet(0);
		TS_ASSERT(set != nullptr);
		TS_ASSERT_EQUALS(t.getTtfWarningsReported(), 0u);
		if (set)
			set->getAdvance('A', nullptr);	// the glyph fails
		t.getFontSet(0);
		TS_ASSERT_EQUALS(t.getTtfWarningsReported(), 1u);
		t.getFontSet(0);
		TS_ASSERT_EQUALS(t.getTtfWarningsReported(), 1u);	// once
	}

	void test_hintingSettingReachesTheTtfFace() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		addTtfFace(files);
		files.addText("game/ko/HIRESTTF.MAP", ttfMap());
		Graphics::HiResOptions options;
		options.ttfHinting = Graphics::kHiResHintNone;
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, options, Common::Path("game"), "ko", allTargets(), notes));
		const Graphics::HiResFontSet *set = t.getFontSet(0);
		TS_ASSERT(set && firstSourceIsTtf(set));
		if (set && firstSourceIsTtf(set))
			TS_ASSERT_EQUALS(static_cast<const Graphics::TtfGlyphSource *>(set->getChain(0)->getSource(0))->getSizedFace()->getHinting(),
			                 Graphics::kHiResHintNone);
	}

	// The text scale belongs to the picked map: a re-pick that switches maps resolves it again.
	void test_rePickResolvesTheTextScaleOfTheNewMap() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		addTtfFace(files);
		files.addText("game/ko/HIRESTTF.MAP", "[map]\nversion=3\n[render]\nscale=1\n[fonts]\nko=data:fx/HRTEST.ttf\n[font]\nface=ko\n");
		files.addText("data/hires_text/maps/korean-default.map", "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\n");
		Sci::SciHiResText t;
		Common::Array<Common::String> notes, n;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT_EQUALS(t.getTextScale(), 1);
		t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), n);
		TS_ASSERT_EQUALS(t.getPick().path.toString('/'), "data/hires_text/maps/korean-default.map");
		TS_ASSERT_EQUALS(t.getTextScale(), (int)Sci::SciHiResText::kScale);
	}

	// No map for the new screen: the old TrueType map stays, and nothing TrueType is built for the CLUT8 screen.
	void test_noMapForTheNewScreenDrawsNoTtf() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		addTtfFace(files);
		files.addText("game/ko/HIRESTTF.MAP", ttfMap());	// no engine map in these files
		Sci::SciHiResText t;
		Common::Array<Common::String> notes, n;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), n);
		TS_ASSERT_EQUALS(t.getPick().kind, Graphics::kHiResFontTtf);	// the old map stays
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		const Graphics::HiResFontSet *set = t.getFontSet(0);
		TS_ASSERT(set == nullptr || !firstSourceIsTtf(set));
	}

	// P10 8.3 / risk 9: a TrueType glyph overhangs its pen (negative left bearing: 'J' of the test font reaches 2 hi-res px left
	// of it). With cell=glyph the box a game clears is the text rect plus the box's border of one low-res pixel, so the ink must
	// stay inside that, and clearing it must leave no ghost pixel in the plane. A busy background is the game's: the plane holds
	// only text, so "no ghost" is: nothing left in the plane, and no ink outside the cleared rect.
	void test_ttfOverhangLeavesNoGhostPixelsAfterTheBoxIsCleared() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		addTtfFace(files);
		files.addText("game/ko/HIRESTTF.MAP", "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\n[font]\nface=ko\ncell=glyph\n");
		Sci::SciHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", allTargets(), notes));
		TS_ASSERT(t.createPlane(320, 200));
		Common::String drawn;
		Sci::GfxFontHiRes font(new FakeFont(&drawn), *t.getFontSet(0), t.getPlane());
		const int left = 10, top = 12;
		int pen = left;
		const uint32 text[] = { 'J', 'J', 0xAC00, 'J' };
		for (uint i = 0; i < ARRAYSIZE(text); ++i) {
			font.draw(text[i], top, pen, 15, false);
			pen += font.getCharWidth(text[i]);
		}
		TS_ASSERT(!t.getPlane().isEmpty());
		int minX = 1 << 20, maxX = -1, minY = 1 << 20, maxY = -1;
		for (int y = 0; y < t.getPlane().getHeight(); ++y)
			for (int x = 0; x < t.getPlane().getWidth(); ++x)
				if (t.getPlane().getCoverage(x, y)) {
					minX = MIN(minX, x);
					maxX = MAX(maxX, x);
					minY = MIN(minY, y);
					maxY = MAX(maxY, y);
				}
		// the text rect in hi-res pixels, one low-res pixel of border on every side
		const Common::Rect box((left - 1) * 2, (top - 1) * 2, (pen + 1) * 2, (top + font.getHeight() + 1) * 2);
		TS_ASSERT(minX >= box.left && maxX < box.right && minY >= box.top && maxY < box.bottom);
		TS_ASSERT(minX < left * 2);	// the overhang is real: ink left of the first pen (else this test proves nothing)
		t.getPlane().clearLowresRect(Common::Rect(left - 1, top - 1, pen + 1, top + font.getHeight() + 1));
		TS_ASSERT(t.getPlane().isEmpty());
	}
};
