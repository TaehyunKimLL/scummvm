#include <cxxtest/TestSuite.h>

#include "test/graphics/hires_support.h"
#include "test/system/null_osystem.h"

#include "graphics/hires_text/svfchain.h"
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
};
