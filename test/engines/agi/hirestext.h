#include <cxxtest/TestSuite.h>

#include "test/graphics/hires_support.h"
#include "test/graphics/svf_fixture_aa.h"
#include "test/system/null_osystem.h"

#include "graphics/hires_text/svfchain.h"
#include "graphics/hires_text/ttfface.h"
#include "test/graphics/hires_ttf_fixture.h"
#include "graphics/hires_text/svfface.h"

#include "agi/hirestext.h"

#include "common/ptr.h"

// AgiHiResText: a 16x16 1 bpp stencil per character for AGI's 640x400 display.
class AgiHiResTextTestSuite : public CxxTest::TestSuite {
	static const char *gameMap() {
		return "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\nmissing=u+25a1\n";
	}

	struct Gray {
		byte px[16 * 16];
	};
	static void plot(void *ctx, int16_t x, int16_t y, uint8_t coverage) {
		Gray *g = (Gray *)ctx;
		if (x >= 0 && y >= 0 && x < 16 && y < 16)
			g->px[y * 16 + x] = MAX<byte>(g->px[y * 16 + x], coverage);
	}

public:
	void setUp() override {
		Common::install_null_g_system();
	}
	void tearDown() override {
		Common::uninstall_null_g_system();
	}

	void test_basicLatinIsAgisOwnFont() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", gameMap());
		Agi::AgiHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", notes));
		uint16 rows[16];
		for (uint32 cp = 0; cp < 0x80; cp++)
			TS_ASSERT(!t.glyph(cp, rows));
		TS_ASSERT(t.glyph(0xAC00, rows));
	}

	// koverlay's "missing glyphs": glyph() draws the missing box for a character
	// no face has and still answers true, so the check needs hasGlyph().
	void test_hasGlyphSaysWhatTheFaceHas() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", gameMap());
		Agi::AgiHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", notes));
		for (uint32 cp = 0; cp < 0x80; cp++)
			TS_ASSERT(!t.hasGlyph(cp)); // AGI's own font draws those
		for (uint32 cp = 0xAC00; cp <= 0xD7A3; cp++)
			TS_ASSERT(t.hasGlyph(cp));
		TS_ASSERT(!t.hasGlyph(0x4E00)); // a hanja the fixture lacks: drawn as the box
		uint16 rows[16];
		TS_ASSERT(t.glyph(0x4E00, rows)); // and glyph() still answers true for it
	}

	// Every Hangul syllable: the stencil is the face drawn straight through
	// the chain at the cell's pen position and cut at coverage 128 (the glue:
	// centring, baseline, clip, bit order), and has ink.
	void test_everySyllableIsTheFaceInItsCell() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", gameMap());
		Agi::AgiHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", notes));
		// the reference chain: the same fixture face, opened on its own
		Graphics::SvfFace face;
		TS_ASSERT(face.loadFromMemory(kSvfFixtureJamo, sizeof(kSvfFixtureJamo), "JAMO.SVF"));
		Graphics::SvfChain chain;
		TS_ASSERT(chain.addFace(&face));
		const int line = chain.getAscent() + chain.getDescent();
		uint bad = 0, empty = 0;
		for (uint32 cp = 0xAC00; cp <= 0xD7A3; cp++) {
			uint16 rows[16];
			if (!t.glyph(cp, rows)) {
				bad++;
				continue;
			}
			char utf8[4];
			utf8[0] = (char)(0xE0 | (cp >> 12));
			utf8[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
			utf8[2] = (char)(0x80 | (cp & 0x3F));
			const int advance = CLIP<int>(chain.getWidth(utf8, 3), 0, 16);
			Gray g;
			memset(g.px, 0, sizeof(g.px));
			chain.drawCoverage(utf8, 3, (16 - advance) / 2, (16 - line) / 2 + chain.getAscent(), 16, 16, plot, &g);
			uint ink = 0;
			for (int y = 0; y < 16; y++) {
				uint16 want = 0;
				for (int x = 0; x < 16; x++)
					if (g.px[y * 16 + x] >= 128)
						want |= (uint16)(0x8000 >> x);
				if (want != rows[y])
					bad++;
				for (int x = 0; x < 16; x++)
					ink += (rows[y] >> x) & 1;
			}
			if (!ink)
				empty++;
		}
		TS_ASSERT_EQUALS(bad, 0u);
		TS_ASSERT_EQUALS(empty, 0u);
	}

	void test_offWithoutAMapWhenHiresTextIsOff() {
		HiResTest::MemoryFiles files;
		Graphics::HiResOptions off;
		off.enabled = false;
		Agi::AgiHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(!t.setup(&files, off, Common::Path("game"), "ko", notes));
		TS_ASSERT(!t.isActive());
		uint16 rows[16];
		TS_ASSERT(!t.glyph(0xAC00, rows));
	}

	// --- P8: cell=, align=, advance=, scale= in AGI's fixed 16x16 cell (docs/korean/plans/P8-map-keys.md) ---

	// The stencil of @p cp from @p chain with the pen at @p x and the baseline at @p baseline, cut at the cell, threshold 128.
	static void stencil(const Graphics::SvfChain &chain, uint32 cp, int x, int baseline, uint16 out[16], uint *uncut = nullptr) {
		char utf8[4];
		utf8[0] = (char)(0xE0 | (cp >> 12));
		utf8[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
		utf8[2] = (char)(0x80 | (cp & 0x3F));
		Gray g;
		memset(g.px, 0, sizeof(g.px));
		chain.drawCoverage(utf8, 3, x, baseline, 16, 16, plot, &g);
		for (int y = 0; y < 16; y++) {
			out[y] = 0;
			for (int px = 0; px < 16; px++)
				if (g.px[y * 16 + px] >= 128)
					out[y] |= (uint16)(0x8000 >> px);
		}
		if (uncut) { // the ink of the whole glyph, on a plane large enough
			Graphics::TextPlane big;
			big.create(96, 96, 1);
			struct P {
				static void f(void *ctx, int16_t px, int16_t py, uint8_t c) { ((Graphics::TextPlane *)ctx)->plot(px, py, c, 1); }
			};
			chain.drawCoverage(utf8, 3, x + 40, baseline + 40, 96, 96, P::f, &big);
			*uncut = 0;
			for (int yy = 0; yy < 96; ++yy)
				for (int xx = 0; xx < 96; ++xx)
					*uncut += big.getCoverage(xx, yy) >= 128;
		}
	}
	static uint inkOf(const uint16 rows[16]) {
		uint n = 0;
		for (int y = 0; y < 16; y++)
			for (int x = 0; x < 16; x++)
				n += (rows[y] >> x) & 1;
		return n;
	}

	bool setupMap(Agi::AgiHiResText &t, HiResTest::MemoryFiles &files, const char *fontKeys, Common::Array<Common::String> &notes,
	              const Graphics::HiResOptions &o = Graphics::HiResOptions()) {
		// MemoryFiles keeps the pointer: the text must outlive the test
		static Common::String texts[16];
		static uint next = 0;
		Common::String &text = texts[next++ % 16];
		text = Common::String("[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\n") + fontKeys;
		files.addText("game/ko/HIRESBIT.MAP", text.c_str());
		return t.setup(&files, o, Common::Path("game"), "ko", notes);
	}
	static bool noted(const Common::Array<Common::String> &notes, const char *part) {
		for (uint i = 0; i < notes.size(); ++i)
			if (notes[i].contains(part))
				return true;
		return false;
	}

	// cell=glyph (the default): a 24 px chain is scaled down to the largest fraction that fits the cell, nothing is cut;
	// cell=game keeps 24 px and cuts it.
	void test_aFaceLargerThanTheCellIsFittedOrCut() {
		Graphics::SvfFace face;
		TS_ASSERT(face.loadFromMemory(kSvfFixtureJamo, sizeof(kSvfFixtureJamo), "JAMO.SVF"));
		// the model's fraction: the largest p/q <= 24/h (h: the face's cell) whose line and widest cell fit 16
		Graphics::SvfChain fitted, big;
		TS_ASSERT(fitted.addFace(&face));
		TS_ASSERT(big.addFace(&face));
		const uint h = face.getCellHeight();
		uint bp = 0, bq = 1;
		for (uint q = 1; q <= 16; q++)
			for (uint p = 1; p <= 16; p++) {
				if (p * h > 24 * q || p * bq <= bp * q)
					continue;
				fitted.setScale(p, q);
				if (fitted.getAscent() + fitted.getDescent() <= 16 && fitted.getMaxCellWidth() <= 16) {
					bp = p;
					bq = q;
				}
			}
		TS_ASSERT(bp > 0);
		fitted.setScale(bp, bq);
		const uint g = Common::gcd<uint>(24, h);
		big.setScale(24 / g, h / g);
		TS_ASSERT_LESS_THAN(16, big.getAscent() + big.getDescent());

		HiResTest::MemoryFiles f1, f2;
		Agi::AgiHiResText glyph, game;
		Common::Array<Common::String> n1, n2;
		TS_ASSERT(setupMap(glyph, f1, "size=24\n", n1));
		TS_ASSERT(setupMap(game, f2, "size=24\ncell=game\n", n2));
		TS_ASSERT(noted(n1, "to fit the engine's 16x16 cell (cell=glyph)"));
		TS_ASSERT(!noted(n2, "to fit"));
		uint bad = 0, cutFitted = 0, cutBig = 0;
		for (uint32 cp = 0xAC00; cp <= 0xD7A3; cp += 97) {
			uint16 rows[16], want[16];
			uint uncut;
			TS_ASSERT(glyph.glyph(cp, rows));
			const char u[3] = { (char)(0xE0 | (cp >> 12)), (char)(0x80 | ((cp >> 6) & 0x3F)), (char)(0x80 | (cp & 0x3F)) };
			int adv = CLIP<int>(fitted.getWidth(u, 3), 0, 16);
			stencil(fitted, cp, (16 - adv) / 2, (16 - (fitted.getAscent() + fitted.getDescent())) / 2 + fitted.getAscent(), want, &uncut);
			bad += memcmp(rows, want, sizeof(rows)) != 0;
			cutFitted += inkOf(rows) != uncut;
			TS_ASSERT(game.glyph(cp, rows));
			adv = CLIP<int>(big.getWidth(u, 3), 0, 16);
			stencil(big, cp, (16 - adv) / 2, (16 - (big.getAscent() + big.getDescent())) / 2 + big.getAscent(), want, &uncut);
			bad += memcmp(rows, want, sizeof(rows)) != 0;
			cutBig += inkOf(rows) != uncut;
		}
		TS_ASSERT_EQUALS(bad, 0u);
		TS_ASSERT_EQUALS(cutFitted, 0u);   // cell=glyph: every glyph whole
		TS_ASSERT_LESS_THAN(10u, cutBig);  // cell=game: cut
	}

	// align=: centred (default), the line top on the cell top (font), the baseline on AGI's font's (game); shift= after it.
	void test_alignInTheCell() {
		Graphics::SvfFace face;
		TS_ASSERT(face.loadFromMemory(kSvfFixtureJamo, sizeof(kSvfFixtureJamo), "JAMO.SVF"));
		Graphics::SvfChain chain;
		TS_ASSERT(chain.addFace(&face));
		const int a = chain.getAscent(), line = chain.getAscent() + chain.getDescent();
		// AGI's font: 'H' 'I' 'E' 'X' 'Z' '0' with ink on rows 0..5: the baseline is row 6, 12 in the cell
		byte font[256 * 8];
		memset(font, 0, sizeof(font));
		for (const char *c = "HIEXZ0"; *c; c++)
			for (int y = 0; y < 6; y++)
				font[(byte)*c * 8 + y] = 0x66;
		const char *keys[] = { "", "align=font\n", "align=game\n", "align=game\nshift=-2\n" };
		const int baselines[] = { (16 - line) / 2 + a, a, 12, 10 };
		for (int k = 0; k < 4; k++) {
			HiResTest::MemoryFiles files;
			Agi::AgiHiResText t;
			Common::Array<Common::String> notes;
			TS_ASSERT(setupMap(t, files, keys[k], notes));
			t.setGameFont(font);
			TS_ASSERT_EQUALS(t.getGameBaseline(), 12);
			uint bad = 0;
			for (uint32 cp = 0xAC00; cp <= 0xD7A3; cp += 211) {
				uint16 rows[16], want[16];
				TS_ASSERT(t.glyph(cp, rows));
				const char u[3] = { (char)(0xE0 | (cp >> 12)), (char)(0x80 | ((cp >> 6) & 0x3F)), (char)(0x80 | (cp & 0x3F)) };
				const int adv = CLIP<int>(chain.getWidth(u, 3), 0, 16);
				stencil(chain, cp, (16 - adv) / 2, baselines[k], want);
				bad += memcmp(rows, want, sizeof(rows)) != 0;
			}
			TS_ASSERT_EQUALS(bad, 0u);
		}
		// no font, or a font without ink in the probes: align=game centres
		HiResTest::MemoryFiles files;
		Agi::AgiHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(setupMap(t, files, "align=game\n", notes));
		TS_ASSERT_EQUALS(t.getGameBaseline(), -1);
		memset(font, 0, sizeof(font));
		t.setGameFont(font);
		TS_ASSERT_EQUALS(t.getGameBaseline(), -1);
	}

	// advance=: the width the glyph is centred in; game: the whole cell (the glyph at the pen, x 0).
	void test_advanceGameStartsTheGlyphAtThePen() {
		Graphics::SvfFace face;
		TS_ASSERT(face.loadFromMemory(kSvfFixtureJamo, sizeof(kSvfFixtureJamo), "JAMO.SVF"));
		Graphics::SvfChain chain;
		TS_ASSERT(chain.addFace(&face));
		HiResTest::MemoryFiles f1, f2;
		Agi::AgiHiResText font, game;
		Common::Array<Common::String> notes;
		TS_ASSERT(setupMap(font, f1, "size=12\n", notes));          // 12 px: narrower than the cell
		TS_ASSERT(setupMap(game, f2, "size=12\nadvance=game\n", notes));
		const uint g = Common::gcd<uint>(12, face.getCellHeight());
		chain.setScale(12 / g, face.getCellHeight() / g);
		const int a = chain.getAscent(), line = chain.getAscent() + chain.getDescent();
		uint bad = 0, moved = 0;
		for (uint32 cp = 0xAC00; cp <= 0xD7A3; cp += 307) {
			uint16 r1[16], r2[16], w1[16], w2[16];
			TS_ASSERT(font.glyph(cp, r1));
			TS_ASSERT(game.glyph(cp, r2));
			const char u[3] = { (char)(0xE0 | (cp >> 12)), (char)(0x80 | ((cp >> 6) & 0x3F)), (char)(0x80 | (cp & 0x3F)) };
			const int adv = CLIP<int>(chain.getWidth(u, 3), 0, 16);
			stencil(chain, cp, (16 - adv) / 2, (16 - line) / 2 + a, w1);
			stencil(chain, cp, 0, (16 - line) / 2 + a, w2);
			bad += memcmp(r1, w1, sizeof(r1)) != 0;
			bad += memcmp(r2, w2, sizeof(r2)) != 0;
			moved += memcmp(r1, r2, sizeof(r1)) != 0;
		}
		TS_ASSERT_EQUALS(bad, 0u);
		TS_ASSERT_LESS_THAN(0u, moved);
	}

	// scale=1 is not honoured by AGI: one warning, the same stencils as scale 2.
	void test_scaleOneIsWarnedAndIgnored() {
		HiResTest::MemoryFiles f1, f2;
		Agi::AgiHiResText one, two;
		Common::Array<Common::String> notes;
		Graphics::HiResOptions o;
		o.scale = 1;
		TS_ASSERT(setupMap(one, f1, "", notes, o));
		TS_ASSERT(setupMap(two, f2, "", notes));
		TS_ASSERT_EQUALS(one.scaleWarnings(), 1u);
		TS_ASSERT_EQUALS(two.scaleWarnings(), 0u);
		uint16 r1[16], r2[16];
		TS_ASSERT(one.glyph(0xD55C, r1) && two.glyph(0xD55C, r2));
		TS_ASSERT_EQUALS(memcmp(r1, r2, sizeof(r1)), 0);
	}

	// --- E2 phase A1 (FONT-APPLY-PLAN section 7): AGI resolves render_target like SCI instead of forcing clut8 ---

	// AA faces for RGB, a 1 bpp face for CLUT8: [font:rgb] over [font:clut8] (the map T18 gives AGI under Q5).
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
	static Common::String chainBpps(const Graphics::HiResFontSet *set) {
		const Graphics::HiResSourceChain *c = set->getChain(set->route(0xAC00));
		Common::String out;
		for (uint i = 0; i < c->getFaceCount(); ++i)
			out += Common::String::format(i ? " %u" : "%u", c->getFaceBpp(i));
		return out;
	}
	static uint32 bit(Graphics::HiResRenderTarget t) { return 1u << t; }
	static const uint32 kAllRgb = (1u << Graphics::kHiResTargetRgb565) | (1u << Graphics::kHiResTargetRgb555) | (1u << Graphics::kHiResTargetRgb888);

	// the old setup() (no offered targets) and a backend that offers only CLUT8: the screen stays CLUT8, whatever the map
	void test_clut8WhenNoRgbIsOffered() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", pairedMap());
		Common::Array<Common::String> notes;
		{
			Agi::AgiHiResText t;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
			TS_ASSERT(!t.wantsRgb());
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), "1");
		}
		{
			Agi::AgiHiResText t;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", bit(Graphics::kHiResTargetClut8), notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), "1");
		}
	}

	// the shipped kind of map (one 1 bpp face, blend=off) on a backend that offers RGB: still CLUT8 (auto needs a coverage face)
	void test_onebppMapStaysClut8EvenWhereRgbIsOffered() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", gameMap());
		Common::Array<Common::String> notes;
		Agi::AgiHiResText t;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", kAllRgb, notes));
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(t.coverageWarnings(), 0u);
	}

	// B1 (G7): the shipped paired map carries [render:clut8] blend=off; the pick is made with the clut8 sections, but the target is
	// resolved against the map WITHOUT target sections, so `auto` still reaches RGB where it is offered
	static const char *shippedPairedMap() {
		return "[map]\nversion=3\n[render]\nblend=auto\n[render:clut8]\nblend=off\n"
		       "[fonts]\nng=data:aa/NG16P.SVF\nja=data:aa/NG16JA.SVF\nneo=data:fixture/JAMO.SVF\n"
		       "[font]\nface=neo\nsize=16\n"
		       "[font:rgb]\nface=ng,ja,neo\n"
		       "[font:clut8]\nface=neo\n";
	}
	void test_autoResolvesRgbDespiteClut8BlendOffInTheMap() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", shippedPairedMap());
		Common::Array<Common::String> notes;
		{
			Agi::AgiHiResText t;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", bit(Graphics::kHiResTargetRgb565), notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb565);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), "2 2 1");
		}
		{ // only CLUT8 offered: CLUT8, the 1 bpp chain
			Agi::AgiHiResText t;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", bit(Graphics::kHiResTargetClut8), notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), "1");
		}
		{ // the user's hires_text_blend=off still wins over the map
			Agi::AgiHiResText t;
			Graphics::HiResOptions o;
			o.blend = Graphics::kHiResBlendOff;
			TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", bit(Graphics::kHiResTargetRgb565), notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		}
		{ // the map's own [render] blend=off (no per-target section) keeps auto on CLUT8
			HiResTest::MemoryFiles f2;
			addAaFaces(f2);
			f2.addText("game/ko/HIRESBIT.MAP", "[map]\nversion=3\n[render]\nblend=off\n[fonts]\nng=data:aa/NG16P.SVF\nneo=data:fixture/JAMO.SVF\n"
			                                   "[font]\nface=neo\n[font:rgb]\nface=ng,neo\n[font:clut8]\nface=neo\n");
			Agi::AgiHiResText t;
			TS_ASSERT(t.setup(&f2, Graphics::HiResOptions(), Common::Path("game"), "ko", bit(Graphics::kHiResTargetRgb565), notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		}
		{ // every [font:clut8] face missing: the map is refused (G5 semantics) and the engine's 1 bpp map takes over, RGB offered or not
			HiResTest::MemoryFiles f3;
			addAaFaces(f3);
			f3.addText("game/ko/HIRESBIT.MAP", "[map]\nversion=3\n[fonts]\nng=data:aa/NG16P.SVF\ngone=data:nowhere/GONE.SVF\n"
			                                   "[font]\nface=ng\n[font:clut8]\nface=gone\n");
			f3.addText("data/hires_text/maps/korean-default.map", "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\n");
			Agi::AgiHiResText t;
			Common::Array<Common::String> n;
			TS_ASSERT(t.setup(&f3, Graphics::HiResOptions(), Common::Path("game"), "ko", bit(Graphics::kHiResTargetRgb565), n));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
			TS_ASSERT_EQUALS(n.back(), Common::String("using ") + Agi::AgiHiResText::kDefaultMap);
		}
	}

	// M1 (G7): blend=off (the setting or the map's [render]) thresholds the coverage on an RGB screen, as SCI does
	void test_blendOffGivesTheThresholdComposeMode() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", shippedPairedMap());
		Common::Array<Common::String> notes;
		{
			Agi::AgiHiResText t;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", kAllRgb, notes));
			TS_ASSERT_EQUALS(t.composeMode(), Graphics::TextCompose::kBlend);
		}
		{
			Agi::AgiHiResText t;
			Graphics::HiResOptions o;
			o.target = Graphics::kHiResTargetRgb565;
			o.blend = Graphics::kHiResBlendOff;
			TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", kAllRgb, notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb565);
			TS_ASSERT_EQUALS(t.composeMode(), Graphics::TextCompose::kThreshold);
		}
		{ // the map's [render] blend=off with an explicit RGB target
			HiResTest::MemoryFiles f2;
			addAaFaces(f2);
			f2.addText("game/ko/HIRESBIT.MAP", "[map]\nversion=3\n[render]\nblend=off\n[fonts]\nng=data:aa/NG16P.SVF\nneo=data:fixture/JAMO.SVF\n"
			                                   "[font]\nface=neo\n[font:rgb]\nface=ng,neo\n[font:clut8]\nface=neo\n");
			Agi::AgiHiResText t;
			Graphics::HiResOptions o;
			o.target = Graphics::kHiResTargetRgb565;
			TS_ASSERT(t.setup(&f2, o, Common::Path("game"), "ko", kAllRgb, notes));
			TS_ASSERT_EQUALS(t.composeMode(), Graphics::TextCompose::kThreshold);
		}
		{
			Agi::AgiHiResText t;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", bit(Graphics::kHiResTargetClut8), notes));
			TS_ASSERT_EQUALS(t.composeMode(), Graphics::TextCompose::kStamp);
		}
	}

	// G7 re-review M2: blend is resolved against the map WITHOUT target sections, the same map SCI uses: [render:rgb] blend=off is ignored
	// by both engines, a plain [render] blend=off is honoured by both (the same row is in test/engines/sci/hirestext.h)
	void test_blendIsResolvedAgainstTheUntargetedMapLikeSci() {
		static const char *const kFaces = "[fonts]\nng=data:aa/NG16P.SVF\nneo=data:fixture/JAMO.SVF\n[font]\nface=neo\nsize=16\n[font:rgb]\nface=ng,neo\n[font:clut8]\nface=neo\n";
		const struct { const char *render; Graphics::TextCompose::Mode want; } rows[] = {
			{ "", Graphics::TextCompose::kBlend },
			{ "[render:rgb]\nblend=off\n", Graphics::TextCompose::kBlend },
			{ "[render]\nblend=off\n[render:rgb]\nblend=on\n", Graphics::TextCompose::kThreshold },
		};
		for (uint i = 0; i < ARRAYSIZE(rows); ++i) {
			HiResTest::MemoryFiles files;
			addAaFaces(files);
			const Common::String text = Common::String("[map]\nversion=3\n") + rows[i].render + kFaces; // MemoryFiles keeps the pointer
			files.addText("game/ko/HIRESBIT.MAP", text.c_str());
			Agi::AgiHiResText t;
			Graphics::HiResOptions o;
			o.target = Graphics::kHiResTargetRgb565;
			Common::Array<Common::String> notes;
			TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", kAllRgb, notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb565);
			TS_ASSERT_EQUALS(t.composeMode(), rows[i].want);
		}
	}

	// G7 re-review M1: when the RGB back buffer cannot be had, GfxMgr::initVideo() asks for a CLUT8 screen again and tells the text, which
	// rebuilds its 1 bpp chain (the manual part: the re-initGraphics() itself, on a small DOS machine)
	void test_textFallsBackToClut8WhenTheRgbBufferCannotBeHad() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", pairedMap());
		Agi::AgiHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", kAllRgb, notes));
		TS_ASSERT(t.wantsRgb());
		t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), notes);
		TS_ASSERT(!t.wantsRgb());
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), "1");
		TS_ASSERT_EQUALS(t.composeMode(), Graphics::TextCompose::kStamp);
	}

	// M2 (G7): the user's hangul_break survives a rebuild for the screen the backend gave
	void test_setScreenFormatKeepsTheUsersHangulBreak() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", pairedMap());
		Common::Array<Common::String> notes;
		Agi::AgiHiResText t;
		Graphics::HiResOptions o;
		o.target = Graphics::kHiResTargetRgb565;
		o.hangulBreak = Graphics::kHangulBreakAny;
		o.hangulBreakSet = true;
		TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", kAllRgb, notes));
		TS_ASSERT(t.hangulAny());
		t.setScreenFormat(Graphics::hiResTargetFormat(Graphics::kHiResTargetRgb555), notes); // the backend gave 555: a rebuild
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb555);
		TS_ASSERT(t.hangulAny());
	}

	// a map with an AA face where RGB is offered: the best RGB target (888, then 565, then 555), the [font:rgb] chain
	void test_aaMapResolvesRgbLikeSci() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", pairedMap());
		Common::Array<Common::String> notes;
		const struct { uint32 offered; Graphics::HiResRenderTarget want; } rows[] = {
			{ kAllRgb, Graphics::kHiResTargetRgb888 },
			{ bit(Graphics::kHiResTargetRgb565) | bit(Graphics::kHiResTargetRgb555), Graphics::kHiResTargetRgb565 },
			{ bit(Graphics::kHiResTargetRgb555), Graphics::kHiResTargetRgb555 },
			{ 0, Graphics::kHiResTargetClut8 },
		};
		for (uint i = 0; i < ARRAYSIZE(rows); ++i) {
			Agi::AgiHiResText t;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", rows[i].offered, notes));
			TS_ASSERT_EQUALS(t.getTarget(), rows[i].want);
			const bool rgb = rows[i].want != Graphics::kHiResTargetClut8;
			TS_ASSERT_EQUALS(t.wantsRgb(), rgb);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), rgb ? Common::String("2 2 1") : Common::String("1"));
		}
	}

	// render_target=: an explicit RGB target is honoured when offered; one the backend lacks falls back with a note; clut8 wins
	void test_explicitRenderTarget() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", pairedMap());
		Common::Array<Common::String> notes;
		{
			Agi::AgiHiResText t;
			Graphics::HiResOptions o;
			o.target = Graphics::kHiResTargetRgb565;
			TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", kAllRgb, notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb565);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), "2 2 1");
		}
		{
			HiResTest::MemoryFiles f1;
			f1.addText("game/ko/HIRESBIT.MAP", gameMap()); // a 1 bpp map: an explicit target still makes the screen RGB
			Agi::AgiHiResText t;
			Graphics::HiResOptions o;
			o.target = Graphics::kHiResTargetRgb565;
			Common::Array<Common::String> n;
			TS_ASSERT(t.setup(&f1, o, Common::Path("game"), "ko", kAllRgb, n));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb565);
		}
		{
			Agi::AgiHiResText t;
			Graphics::HiResOptions o;
			o.target = Graphics::kHiResTargetRgb565;
			Common::Array<Common::String> n;
			TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", bit(Graphics::kHiResTargetRgb888), n));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb888); // the backend's RGB, not the wanted one
			bool noted = false;
			for (uint i = 0; i < n.size(); ++i)
				noted = noted || n[i].contains("not offered");
			TS_ASSERT(noted);
		}
		{
			Agi::AgiHiResText t;
			Graphics::HiResOptions o;
			o.target = Graphics::kHiResTargetClut8;
			TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", kAllRgb, notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
			TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), "1");
		}
	}

	// the CLUT8 path is the path of before: with the target clut8 the stencils are the old ones whatever was offered
	void test_clut8StencilsDoNotDependOnWhatTheBackendOffers() {
		HiResTest::MemoryFiles f1;
		f1.addText("game/ko/HIRESBIT.MAP", gameMap());
		Agi::AgiHiResText a, b;
		Common::Array<Common::String> notes;
		TS_ASSERT(a.setup(&f1, Graphics::HiResOptions(), Common::Path("game"), "ko", notes));
		HiResTest::MemoryFiles f3;
		f3.addText("game/ko/HIRESBIT.MAP", gameMap());
		TS_ASSERT(b.setup(&f3, Graphics::HiResOptions(), Common::Path("game"), "ko", kAllRgb, notes));
		TS_ASSERT_EQUALS(b.getTarget(), Graphics::kHiResTargetClut8);
		for (uint32 cp = 0xAC00; cp <= 0xD7A3; cp += 7) {
			uint16 r1[16], r2[16];
			TS_ASSERT(a.glyph(cp, r1) && b.glyph(cp, r2));
			TS_ASSERT_EQUALS(memcmp(r1, r2, sizeof(r1)), 0);
		}
	}

	// the screen the backend gave decides: an RGB target but a CLUT8 screen, or another RGB format, and the text follows
	void test_textFollowsTheScreenItGot() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", pairedMap());
		Common::Array<Common::String> notes;
		Agi::AgiHiResText t;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", kAllRgb, notes));
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb888);
		Common::Array<Common::String> n;
		t.setScreenFormat(Graphics::hiResTargetFormat(Graphics::kHiResTargetRgb565), n);
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb565);
		TS_ASSERT(!n.empty());
		TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), "2 2 1");
		n.clear();
		t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), n); // RGB wanted, CLUT8 screen: the 1 bpp chain
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), "1");
		TS_ASSERT(!t.wantsRgb());
		// the same format again, and an unknown one, change nothing
		n.clear();
		t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), n);
		t.setScreenFormat(Graphics::PixelFormat(2, 4, 4, 4, 4, 12, 8, 4, 0), n);
		TS_ASSERT(n.empty());
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
	}

	// an explicit clut8 stays clut8 on an RGB screen (the user's rgb_rendering)
	void test_explicitClut8IgnoresTheScreen() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", pairedMap());
		Common::Array<Common::String> notes;
		Agi::AgiHiResText t;
		Graphics::HiResOptions o;
		o.target = Graphics::kHiResTargetClut8;
		TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", kAllRgb, notes));
		Common::Array<Common::String> n;
		t.setScreenFormat(Graphics::hiResTargetFormat(Graphics::kHiResTargetRgb565), n);
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT(n.empty());
	}

	// the AA warning belongs to the CLUT8 screen: on RGB the face is not cut by that rule (A2 draws coverage), so none
	void test_coverageWarningOnlyOnClut8() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", "[map]\nversion=3\n[fonts]\nng=data:aa/NG16P.SVF\nja=data:aa/NG16JA.SVF\n[font]\nface=ng,ja\nsize=16\n");
		Common::Array<Common::String> notes;
		Agi::AgiHiResText c8, rgb;
		TS_ASSERT(c8.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", bit(Graphics::kHiResTargetClut8), notes));
		TS_ASSERT_EQUALS(c8.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(c8.coverageWarnings(), 1u);
		TS_ASSERT(rgb.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", kAllRgb, notes));
		TS_ASSERT(rgb.wantsRgb());
		TS_ASSERT_EQUALS(rgb.coverageWarnings(), 0u);
	}

	// --- G5 follow-up: map pick with the target's sections, no whole load of RGB-only faces, a failed rebuild is said ---

	// (a) the base [font] face is missing but [font:clut8] has one: the map is used, as before A1 (the pick merged :clut8 first)
	void test_baseFaceMissingButClut8ChainUsable() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", "[map]\nversion=3\n[fonts]\ngone=data:nowhere/GONE.SVF\nneo=data:fixture/JAMO.SVF\n"
		                                      "[font]\nface=gone\n[font:clut8]\nface=neo\n");
		Agi::AgiHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", notes));
		TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), "1");
		for (uint i = 0; i < notes.size(); ++i)
			TS_ASSERT(!notes[i].contains("using "));
	}

	// (b) every [font:clut8] face is missing: the map is refused and the engine's map is used, as before A1
	void test_clut8FacesMissingFallsBackToTheEngineMap() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", "[map]\nversion=3\n[fonts]\ngone=data:nowhere/GONE.SVF\nneo=data:fixture/JAMO.SVF\n"
		                                      "[font]\nface=neo\n[font:clut8]\nface=gone\n");
		files.addText("data/hires_text/maps/korean-default.map", "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\n");
		Agi::AgiHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", notes));
		TS_ASSERT_EQUALS(notes.back(), Common::String("using ") + Agi::AgiHiResText::kDefaultMap);
	}

	// an RGB target whose [font:rgb] face is missing: the CLUT8 chain stays, with a note (no refusal of the whole map)
	void test_rgbChainMissingStaysClut8() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", "[map]\nversion=3\n[fonts]\nng=data:aa/NG16P.SVF\ngone=data:nowhere/GONE.SVF\nneo=data:fixture/JAMO.SVF\n"
		                                      "[font]\nface=neo\n[font:rgb]\nface=gone\n[font:clut8]\nface=neo\n");
		Agi::AgiHiResText t;
		Graphics::HiResOptions o;
		o.target = Graphics::kHiResTargetRgb565;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", kAllRgb, notes));
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(chainBpps(t.getFontSet()), "1");
	}

	// RGB-only AA faces are not loaded on a CLUT8 run (a DOS CLUT8 run would keep them in the cache for nothing)
	void test_clut8RunDoesNotLoadRgbOnlyFaces() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", pairedMap());
		Common::Array<Common::String> notes;
		Agi::AgiHiResText c8, rgb;
		TS_ASSERT(c8.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", bit(Graphics::kHiResTargetClut8), notes));
		TS_ASSERT_EQUALS(c8.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(c8.getFaceCacheCount(), 1u); // JAMO only
		TS_ASSERT(rgb.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", kAllRgb, notes));
		TS_ASSERT_EQUALS(rgb.getFaceCacheCount(), 3u);
	}

	// the probe reads a face's bpp without keeping it
	void test_probeBppKeepsNothing() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFaceRef ref;
		ref.name = "ng";
		ref.data = true;
		ref.path = Common::Path("aa/NG16P.SVF");
		TS_ASSERT_EQUALS(cache.probeBpp(ref), 2u);
		TS_ASSERT_EQUALS(cache.getCount(), 0u);
		// the index tables only (cmap, metrics, glyph offsets) and a transient block cache: the probe must not pull the glyph data of a 2 bpp face
		TS_ASSERT(files.bytesRead > 0);
		TS_ASSERT(files.bytesRead < sizeof(kSvfAaNG16P));
		TS_WARN(Common::String::format("probeBpp read %u of %u bytes", (unsigned)files.bytesRead, (unsigned)sizeof(kSvfAaNG16P)).c_str());
		ref.path = Common::Path("aa/NOPE.SVF");
		TS_ASSERT_EQUALS(cache.probeBpp(ref), 0u);
	}

	// a CLUT8 run with the AA faces declared never touches them: the AA files are absent and the pick still succeeds without a note about them
	void test_clut8RunNeverOpensDeclaredAaFaces() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", pairedMap());
		Common::Array<Common::String> notes;
		Agi::AgiHiResText c8;
		TS_ASSERT(c8.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", bit(Graphics::kHiResTargetClut8), notes));
		TS_ASSERT_EQUALS(c8.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(c8.getFaceCacheCount(), 1u);
		for (uint i = 0; i < notes.size(); ++i)
			TS_ASSERT(!notes[i].contains("NG16"));
	}

	// a failed rebuild in setScreenFormat() is a warning, and the old target and chain stay usable
	void test_failedRebuildKeepsTheOldTargetAndSaysSo() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", pairedMap());
		Common::Array<Common::String> notes;
		Agi::AgiHiResText t;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", kAllRgb, notes));
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb888);
		files.removeFile("game/ko/HIRESBIT.MAP"); // the map can no longer be read: the rebuild for the new screen fails
		Common::Array<Common::String> n;
		t.setScreenFormat(Graphics::hiResTargetFormat(Graphics::kHiResTargetRgb565), n);
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb888);
		TS_ASSERT(t.getFontSet() != nullptr);
		TS_ASSERT_EQUALS(t.rebuildWarnings(), 1u);
	}

	// --- E2 phase A2: the coverage of a glyph, without the 128 cut ---

	// glyph() gives the cut stencil as before and, when asked, the coverage the stencil was cut from
	void test_glyphGivesItsCoverage() {
		HiResTest::MemoryFiles files;
		addAaFaces(files);
		files.addText("game/ko/HIRESBIT.MAP", pairedMap());
		Common::Array<Common::String> notes;
		Agi::AgiHiResText t;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", kAllRgb, notes));
		TS_ASSERT(t.wantsRgb());
		bool soft = false;
		for (uint32 cp = 0xAC00; cp <= 0xAC00 + 2000; cp += 13) {
			uint16 rows[16], rows2[16];
			byte cov[256];
			TS_ASSERT(t.glyph(cp, rows, cov));
			TS_ASSERT(t.glyph(cp, rows2));
			TS_ASSERT_EQUALS(memcmp(rows, rows2, sizeof(rows)), 0);
			for (int y = 0; y < 16; ++y)
				for (int x = 0; x < 16; ++x) {
					TS_ASSERT_EQUALS((rows[y] & (0x8000 >> x)) != 0, cov[y * 16 + x] >= 128);
					soft = soft || (cov[y * 16 + x] > 0 && cov[y * 16 + x] < 255);
				}
		}
		TS_ASSERT(soft); // the 2 bpp face really has intermediate coverage
		uint16 rows[16];
		byte cov[256];
		TS_ASSERT(!t.glyph('A', rows, cov)); // AGI's own font: no face glyph
	}

	// a 1 bpp chain has only 0 and 255
	void test_oneBitGlyphCoverageIsHard() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", gameMap());
		Common::Array<Common::String> notes;
		Agi::AgiHiResText t;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", notes));
		for (uint32 cp = 0xAC00; cp <= 0xAC00 + 600; cp += 7) {
			uint16 rows[16];
			byte cov[256];
			TS_ASSERT(t.glyph(cp, rows, cov));
			for (int i = 0; i < 256; ++i)
				TS_ASSERT(cov[i] == 0 || cov[i] == 255);
		}
	}

	// --- P10 T3b: TrueType in AGI maps (AGI needs none; the rules still hold) ---

	static void addTtfFace(HiResTest::MemoryFiles &files) {
		files.addBytes("data/fx/HRTEST.ttf", kHrTestTTF, sizeof(kHrTestTTF));
		files.addText("data/hires_text/maps/korean-default.map", "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\n");
	}

	// AGI's pick carries target clut8: a map whose CLUT8 chain is TrueType-only is never taken; the engine's map is.
	void test_mapWithATtfOnlyClut8ChainIsNotPicked() {
		HiResTest::MemoryFiles files;
		addTtfFace(files);
		files.addText("game/ko/HIRESTTF.MAP", "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\n[font]\nface=ko\n");
		Agi::AgiHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", kAllRgb, notes));
		TS_ASSERT_EQUALS(t.getPick().path.toString('/'), "data/hires_text/maps/korean-default.map");
		TS_ASSERT_EQUALS(notes.back(), Common::String("using ") + Agi::AgiHiResText::kDefaultMap);
		bool said = !Graphics::TtfLibrary::isBuilt();	// without FreeType the TrueType kind is not tried at all
		for (uint i = 0; i < notes.size(); ++i)
			said = said || notes[i] == "ttf map HIRESTTF.MAP: face ko is TrueType, which this screen cannot draw (target clut8)";
		TS_ASSERT(said);
	}

	// A TrueType face in a chain that has a usable alternative: used on an RGB build, left out (with its note) on CLUT8.
	void test_ttfFaceInAChainIsUsedOnRgbAndLeftOutOnClut8() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		addTtfFace(files);
		files.addText("game/ko/HIRESTTF.MAP", "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\nneo=data:fixture/JAMO.SVF\n[font]\nface=ko,neo\n");
		{
			Agi::AgiHiResText t;
			Common::Array<Common::String> notes;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", kAllRgb, notes));
			TS_ASSERT_EQUALS(t.getPick().kind, Graphics::kHiResFontTtf);
			TS_ASSERT(t.getTarget() != Graphics::kHiResTargetClut8);
			TS_ASSERT_EQUALS(t.getFontSet()->getChain(0)->getSourceCount(), 2u);
			TS_ASSERT(!t.getFontSet()->getChain(0)->getSource(0)->getSvfRun());
		}
		{
			Agi::AgiHiResText t;
			Common::Array<Common::String> notes;
			TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", bit(Graphics::kHiResTargetClut8), notes));
			TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
			TS_ASSERT_EQUALS(t.getFontSet()->getChain(0)->getSourceCount(), 1u);	// the 1 bpp face alone
			TS_ASSERT(t.getFontSet()->getChain(0)->getSource(0)->getSvfRun() != nullptr);
		}
	}
};
