#include <cxxtest/TestSuite.h>

#include "common/endian.h"

#include "graphics/hires_text/svfchain.h"
#include "graphics/hires_text/text_compose.h"

#include "test/graphics/hires_support.h"
#include "test/graphics/svf_fixture_aa.h"
#include "test/graphics/hires_ttf_fixture.h"
#include "graphics/hires_text/ttf_glyph_source.h"
#include "graphics/hires_text/ttfface.h"
#include "test/system/null_osystem.h"

#include "engines/scumm/hires_cells.h"
#include "engines/scumm/hires_text.h"

using namespace Scumm::HiResS2;

// SCUMM S2 (docs/korean/plans/P6b-scumm-s2.md): the pure units of 2x hi-res text and ScummHiResText over memory files.
class ScummHiResS2TestSuite : public CxxTest::TestSuite {
	enum { W = 8, H = 4 }; // a 1x screen of 8x4 pixels, its text surface 16x8

	struct Screen {
		byte vs[W * H];
		byte text[W * 2 * H * 2];
		Screen(byte bg) {
			memset(vs, bg, sizeof(vs));
			memset(text, kTransparent, sizeof(text));
		}
		HiResStrip strip(int screen = 0) const {
			HiResStrip s;
			s.screen = screen;
			s.src = vs;
			s.srcPitch = W;
			s.vsPixels = vs;
			s.vsPitch = W;
			s.vsW = W;
			s.vsH = H;
			s.text = text;
			s.textPitch = W * 2;
			s.textW = W * 2;
			s.textH = H * 2;
			s.w = W;
			s.h = H;
			return s;
		}
	};

	static HiResOutput clut8() {
		HiResOutput o;
		o.format = Graphics::PixelFormat::createFormatCLUT8();
		return o;
	}

	// A glyph layer over the hi-res box of 1x @p box: coverage @p cov at each hi-res pixel listed (x, y pairs, -1 ends).
	static GlyphLayer layerOf(const Common::Rect &box1x, byte fg, byte cov, const int *xy) {
		GlyphLayer l;
		l.reset(scaleRect(box1x));
		l.fgIndex = fg;
		for (; *xy >= 0; xy += 2)
			l.fg[(xy[1] - l.area.top) * l.area.width() + xy[0] - l.area.left] = cov;
		return l;
	}

	// The CLUT8 composite of @p sc with @p cells (16x8 bytes).
	static Common::Array<byte> compose(HiResCellStore &cells, const Screen &sc, int screen = 0) {
		Common::Array<byte> out(W * 2 * H * 2);
		cells.composite(sc.strip(screen), clut8(), out.begin(), W * 2);
		return out;
	}

	// @p vs doubled, the text surface over it (what the composite gives without cells).
	static Common::Array<byte> doubled(const Screen &sc) {
		Common::Array<byte> out(W * 2 * H * 2);
		for (int y = 0; y < H * 2; ++y)
			for (int x = 0; x < W * 2; ++x) {
				const byte t = sc.text[y * W * 2 + x];
				out[y * W * 2 + x] = t == kTransparent ? sc.vs[(y / 2) * W + x / 2] : t;
			}
		return out;
	}

	// A screen cell for a one-pixel signature of colour @p ink at 1x (@p x, @p y) in a 2x2 box at (@p bx, @p by),
	// drawn into @p sc as upstream would, and a hi-res glyph of colour @p ink at the hi-res pixels @p xy.
	static void addCell(HiResCellStore &cells, Screen &sc, int bx, int by, int x, int y, byte ink, const int *xy, int screen = 0) {
		const Common::Rect box(bx, by, bx + 2, by + 2);
		byte before[4], after[4];
		for (int i = 0; i < 4; ++i)
			before[i] = sc.vs[(by + i / 2) * W + bx + i % 2];
		sc.vs[y * W + x] = ink;
		for (int i = 0; i < 4; ++i)
			after[i] = sc.vs[(by + i / 2) * W + bx + i % 2];
		cells.addScreenCell(screen, box, before, after, layerOf(box, ink, 255, xy), sc.vs, W, W, H);
	}

	static const char *scummMap() {
		return "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n"
		       "[font]\nface=jamo\nmissing=u+25a1\n"
		       "[font.2]\nface=jamo\nrange.basic-latin=same\nrange.U+005E=original\n";
	}

public:
	void setUp() override {
		Common::install_null_g_system();
	}
	void tearDown() override {
		Common::uninstall_null_g_system();
	}

	void test_eligibleForKoreanUtf8V4ToV6DosAndV3Towns() {
		TS_ASSERT(eligible(4, Common::kPlatformDOS, true, true));
		TS_ASSERT(eligible(5, Common::kPlatformDOS, true, true));
		TS_ASSERT(eligible(6, Common::kPlatformDOS, true, true));
		TS_ASSERT(!eligible(3, Common::kPlatformDOS, true, true));  // v3 DOS: CharsetRendererV3 has no composite seam yet
		TS_ASSERT(!eligible(3, Common::kPlatformMacintosh, true, true));
		TS_ASSERT(!eligible(3, Common::kPlatformPCEngine, true, true));
		TS_ASSERT(!eligible(3, Common::kPlatformAmiga, true, true));
		TS_ASSERT(!eligible(3, Common::kPlatformAtariST, true, true));
		TS_ASSERT(eligible(3, Common::kPlatformFMTowns, true, true)); // Loom FM-Towns: the text layer (usesTextLayer)
		TS_ASSERT(!eligible(3, Common::kPlatformFMTowns, false, true));
		TS_ASSERT(!eligible(3, Common::kPlatformFMTowns, true, false));
		TS_ASSERT(!eligible(7, Common::kPlatformDOS, true, true));  // v7/v8: upstream's CP949 path
		TS_ASSERT(!eligible(5, Common::kPlatformFMTowns, true, true)); // v5 Towns: CharsetRendererTownsClassic, not routed yet
		TS_ASSERT(!eligible(4, Common::kPlatformFMTowns, true, true));
		TS_ASSERT(!eligible(5, Common::kPlatformMacintosh, true, true));
		TS_ASSERT(!eligible(5, Common::kPlatformDOS, false, true)); // not a Korean UTF-8 target (English)
		TS_ASSERT(!eligible(5, Common::kPlatformDOS, true, false)); // hires_text=false
		TS_ASSERT(eligible(6, Common::kPlatformUnknown, true, true)); // upstream reads unknown as DOS (Korean DOTT CD)
	}

	void test_dirtyRect1xCoversTheWholeHiResBox() {
		// a 9 row Latin box at 2x (18 rows) starting on an odd row reaches one more 1x row; rows are made relative to the virtual screen
		const Common::Rect r = dirtyRect1x(Common::Rect(21, 41, 40, 59), 0);
		TS_ASSERT_EQUALS(r, Common::Rect(10, 20, 20, 30));
		const Common::Rect t = dirtyRect1x(Common::Rect(0, 200, 18, 218), 100);
		TS_ASSERT_EQUALS(t, Common::Rect(0, 0, 9, 9));
	}

	void test_textLayerRouteOnlyForV3Towns() {
		TS_ASSERT(usesTextLayer(3, Common::kPlatformFMTowns));
		TS_ASSERT(!usesTextLayer(3, Common::kPlatformDOS));
		TS_ASSERT(!usesTextLayer(5, Common::kPlatformFMTowns));
		TS_ASSERT(!usesTextLayer(5, Common::kPlatformDOS));
		Scumm::ScummHiResText h;
		TS_ASSERT(!h.isTextLayer()); // the DOS route composites; the flag is the engine's choice
		h.setTextLayer(true);
		TS_ASSERT(h.isTextLayer());
	}

	// A scrolling screen is one linear buffer: x passes the pitch, the rows hold the four extra rows of xstart.
	void test_fitsBufferIsLinear() {
		TS_ASSERT(fitsBuffer(Common::Rect(330, 10, 340, 22), 320, 144 + 4));  // a glyph of a scrolled room, x >= pitch
		TS_ASSERT(fitsBuffer(Common::Rect(315, 0, 325, 12), 320, 148));       // straddling the pitch
		TS_ASSERT(fitsBuffer(Common::Rect(0, 144, 1280, 145), 320, 148));      // up to the buffer's last byte
		TS_ASSERT(!fitsBuffer(Common::Rect(0, 144, 1281, 145), 320, 148));     // one past
		TS_ASSERT(!fitsBuffer(Common::Rect(-1, 0, 5, 5), 320, 148));
		TS_ASSERT(!fitsBuffer(Common::Rect(0, 0, 0, 5), 320, 148));
	}

	// A screen cell drawn at buffer x >= pitch (a scrolled room) is composited from that strip like any other.
	void test_screenCellPastThePitch() {
		enum { P = 4, R = 4 }; // a 4 pixel wide screen whose strip starts at buffer x 4 (xstart = pitch)
		byte vs[P * (R + 2)];
		memset(vs, 3, sizeof(vs));
		byte text[8 * 4];
		memset(text, kTransparent, sizeof(text));
		const Common::Rect box(5, 0, 7, 2); // buffer x 5..6 = screen x 1..2 of row 0, linear offset 5..6 (row 1, x 1..2)
		byte before[4], after[4];
		memset(before, 3, 4);
		vs[5] = 9;
		for (int i = 0; i < 4; ++i)
			after[i] = vs[(i / 2) * P + 5 + i % 2];
		const int xy[] = { 10, 0, -1 };
		HiResCellStore cells;
		cells.addScreenCell(0, box, before, after, layerOf(box, 9, 255, xy), vs, P, P, R + 2);
		TS_ASSERT_EQUALS(cells.size(), 1u);
		HiResStrip st;
		st.src = vs + 4; // getPixels(0, 0) with xstart 4
		st.srcPitch = P;
		st.bx = 4;
		st.by = 0;
		st.vsPixels = vs;
		st.vsPitch = P;
		st.vsW = P;
		st.vsH = R + 2;
		st.text = text;
		st.textPitch = 8;
		st.textW = 8;
		st.textH = 4;
		st.w = 4;
		st.h = 2;
		byte out[8 * 4];
		cells.composite(st, clut8(), out, 8);
		// the ink at buffer x 5 (screen x 1) is replaced by the background, the hi-res pixel (10, 0) -> output x 2 drawn
		TS_ASSERT_EQUALS(out[2], 9);
		TS_ASSERT_EQUALS(out[3], 3);
		TS_ASSERT_EQUALS(out[8 + 2], 3);
		TS_ASSERT_EQUALS(cells.size(), 1u);
	}

	// Transitions: the source rect is cut to the screen's logical width (a padded pitch is never read) and the screen.
	void test_clipCopy() {
		int w = 8, h = 8;
		TS_ASSERT(clipCopy(316, 0, 316, 0, w, h, 320, 144, 320, 200));
		TS_ASSERT_EQUALS(w, 4); // 316 + 8 would read 4 bytes of padding past the logical width
		TS_ASSERT_EQUALS(h, 8);
		w = 8, h = 8;
		TS_ASSERT(clipCopy(0, 140, 0, 196, w, h, 320, 144, 320, 200));
		TS_ASSERT_EQUALS(h, 4);
		w = 8, h = 8;
		TS_ASSERT(!clipCopy(320, 0, 0, 0, w, h, 320, 144, 320, 200));
		w = 8, h = 8;
		TS_ASSERT(!clipCopy(-1, 0, 0, 0, w, h, 320, 144, 320, 200));
		w = 0, h = 8;
		TS_ASSERT(!clipCopy(0, 0, 0, 0, w, h, 320, 144, 320, 200));
	}

	// An original GUI over a line of text: the saved text shows where the GUI has not drawn, nowhere else.
	void test_mergeSavedText() {
		byte text[8 * 4], saved[8 * 4];
		memset(text, kTransparent, sizeof(text));
		memset(saved, kTransparent, sizeof(saved));
		saved[0 * 8 + 1] = 7; // over screen pixel (0, 0): untouched by the GUI
		saved[2 * 8 + 5] = 7; // over screen pixel (2, 1): the GUI drew there
		saved[3 * 8 + 0] = 7; // a row above the screen's top (screenTop2x 0 here: none)
		text[3 * 8 + 0] = 4;  // text drawn during the GUI stays
		byte now[4 * 2] = { 1, 1, 1, 1, 1, 1, 6, 1 }, was[4 * 2] = { 1, 1, 1, 1, 1, 1, 1, 1 };
		mergeSavedText(text, 8, Common::Rect(0, 0, 8, 4), saved, 8, now, 4, was, 4, 0, 2);
		TS_ASSERT_EQUALS(text[0 * 8 + 1], 7);
		TS_ASSERT_EQUALS(text[2 * 8 + 5], kTransparent);
		TS_ASSERT_EQUALS(text[3 * 8 + 0], 4);
		// rows above the screen's top are not merged
		byte t2[8 * 4];
		memset(t2, kTransparent, sizeof(t2));
		mergeSavedText(t2, 8, Common::Rect(0, 0, 8, 4), saved, 8, now, 4, was, 4, 2, 1);
		TS_ASSERT_EQUALS(t2[0 * 8 + 1], kTransparent);
	}

	void test_scaleCursor() {
		const byte c[2 * 1] = { 1, 2 };
		byte d[4 * 2];
		scaleCursor(c, 2, 1, 2, d);
		const byte want[8] = { 1, 1, 2, 2, 1, 1, 2, 2 };
		TS_ASSERT_SAME_DATA(d, want, 8);
	}

	// Room change keeps the verb screen's cells (they check themselves); load and restart drop all.
	void test_clearExceptKeepsOneScreen() {
		Screen sc(3);
		HiResCellStore cells;
		const int xy[] = { 4, 2, -1 };
		const int xy2[] = { 8, 2, -1 };
		addCell(cells, sc, 2, 1, 2, 1, 9, xy, 0);
		addCell(cells, sc, 4, 1, 4, 1, 9, xy2, 2);
		GlyphLayer l;
		l.reset(Common::Rect(12, 0, 14, 2));
		l.fg[0] = 255;
		l.stamp(sc.text + 12, 16, 2, 2, 0, 0);
		cells.addTextCell(l, sc.text, 16, 16, 8);
		TS_ASSERT_EQUALS(cells.size(), 3u);
		cells.clearExcept(2);
		TS_ASSERT_EQUALS(cells.size(), 1u);
		TS_ASSERT_EQUALS(cells.screenCells(2), 1u);
		cells.clearExcept(-1);
		TS_ASSERT_EQUALS(cells.size(), 0u);
		TS_ASSERT_EQUALS(cells.bytesHeld(), 0u);
	}

	void test_placeGlyphCentresInTheBox() {
		int x, baseline;
		placeGlyph(Common::Rect(10, 20, 30, 44), 16, 13, 3, x, baseline); // 20x24 box, 16 px line
		TS_ASSERT_EQUALS(x, 12);
		TS_ASSERT_EQUALS(baseline, 20 + 4 + 13);
		placeGlyph(Common::Rect(0, 0, 20, 24), 24, 20, 4, x, baseline); // wider and as tall: from the box's left and top
		TS_ASSERT_EQUALS(x, 0);
		TS_ASSERT_EQUALS(baseline, 20);
	}

	void test_decorationFollowsTheKoreanShadowByte() {
		Common::Point p[kMaxDecoration];
		TS_ASSERT_EQUALS(decorationOffsets(1, p), 0u);   // none
		TS_ASSERT_EQUALS(decorationOffsets(2, p), 4u);   // drop to the south-east
		for (int i = 0; i < 4; ++i)
			TS_ASSERT(p[i].x > 0 && p[i].y > 0);
		TS_ASSERT_EQUALS(decorationOffsets(0, p), 8u);   // outline
		TS_ASSERT_EQUALS(decorationOffsets(3, p), 12u);  // outline and a drop to the south-west
		TS_ASSERT(p[8].x < 0 && p[8].y > 0);
	}

	void test_bits1Doubled() {
		const byte glyph[] = { 0xA0, 0x40 }; // 3x2: X.X / .X.
		byte dst[6 * 4];
		memset(dst, 0, sizeof(dst));
		drawBits1Doubled(dst, 6, 6, 4, 0, 0, glyph, 3, 2, 7);
		const byte want[6 * 4] = {
			7, 7, 0, 0, 7, 7,
			7, 7, 0, 0, 7, 7,
			0, 0, 7, 7, 0, 0,
			0, 0, 7, 7, 0, 0 };
		TS_ASSERT_SAME_DATA(dst, want, sizeof(want));
		// clipped at the right and the bottom, nothing written outside
		memset(dst, 0, sizeof(dst));
		drawBits1Doubled(dst, 6, 5, 3, 2, 2, glyph, 3, 2, 7);
		const byte want2[6 * 4] = {
			0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0,
			0, 0, 7, 7, 0, 0,
			0, 0, 0, 0, 0, 0 };
		TS_ASSERT_SAME_DATA(dst, want2, sizeof(want2));
	}

	void test_bitsNDoubledReadsTheUnalignedStream() {
		// 2 bpp, 3x2 pixels = 12 bits: rows are not byte aligned (CharsetRendererClassic::drawBitsN()).
		// pixels 1 2 0 / 3 0 1 -> 01 10 00 11 | 00 01 xxxx
		const byte glyph[] = { 0x63, 0x10 };
		const byte cmap[4] = { 0, 11, 12, 13 };
		byte dst[6 * 4];
		memset(dst, 0, sizeof(dst));
		drawBitsNDoubled(dst, 6, 6, 4, 0, 0, glyph, 2, 3, 2, cmap);
		const byte want[6 * 4] = {
			11, 11, 12, 12, 0, 0,
			11, 11, 12, 12, 0, 0,
			13, 13, 0, 0, 11, 11,
			13, 13, 0, 0, 11, 11 };
		TS_ASSERT_SAME_DATA(dst, want, sizeof(want));
	}

	void test_layerStampsGlyphOverDecorationAtThreshold() {
		GlyphLayer l;
		l.reset(Common::Rect(0, 0, 4, 1));
		l.fgIndex = 5;
		l.hasShadow = true;
		l.shadowIndex = 6;
		l.shadow.resize(4);
		const byte fg[4] = { 255, 127, 0, 128 }, sh[4] = { 255, 255, 127, 0 };
		memcpy(l.fg.begin(), fg, 4);
		memcpy(l.shadow.begin(), sh, 4);
		byte dst[4] = { 1, 1, 1, 1 };
		l.stamp(dst, 4, 4, 1, 0, 0);
		const byte want[4] = { 5, 6, 1, 5 };
		TS_ASSERT_SAME_DATA(dst, want, 4);
	}

	// A screen cell puts its background back under the 1x ink and draws the hi-res glyph instead.
	void test_screenCellReplacesTheOneXGlyph() {
		Screen sc(3);
		HiResCellStore cells;
		const int xy[] = { 4, 2, 5, 3, -1 };
		addCell(cells, sc, 2, 1, 2, 1, 9, xy);
		TS_ASSERT_EQUALS(cells.size(), 1u);
		const Common::Array<byte> out = compose(cells, sc);
		Screen plain(3);
		Common::Array<byte> want = doubled(plain); // the 1x ink is gone
		want[2 * 16 + 4] = 9;
		want[3 * 16 + 5] = 9;
		TS_ASSERT_SAME_DATA(out.begin(), want.begin(), want.size());
		TS_ASSERT_EQUALS(cells.size(), 1u);
	}

	// Erased (upstream fills the box): the cell goes and the screen shows what upstream has.
	void test_erasedScreenCellIsDropped() {
		Screen sc(3);
		HiResCellStore cells;
		const int xy[] = { 4, 2, -1 };
		addCell(cells, sc, 2, 1, 2, 1, 9, xy);
		sc.vs[1 * W + 2] = 3;
		const Common::Array<byte> out = compose(cells, sc);
		const Common::Array<byte> want = doubled(sc);
		TS_ASSERT_SAME_DATA(out.begin(), want.begin(), want.size());
		TS_ASSERT_EQUALS(cells.size(), 0u);
	}

	// An imprinted (_blitAlso) glyph: an actor covers all of its ink for a while, then upstream restores the screen from
	// the background buffer. The cell is not dropped while covered, and draws its hi-res glyph again afterwards. A plain
	// cell covered the same way is dropped (the headline's glyphs fell back to the 1x ones for good).
	void test_imprintedScreenCellSurvivesBeingCovered() {
		const int xy[] = { 4, 2, -1 };
		for (int imprint = 0; imprint < 2; ++imprint) {
			Screen sc(3);
			HiResCellStore cells;
			const Common::Rect box(2, 1, 4, 3);
			byte before[4], after[4];
			for (int i = 0; i < 4; ++i)
				before[i] = sc.vs[(1 + i / 2) * W + 2 + i % 2];
			sc.vs[1 * W + 2] = 9;
			for (int i = 0; i < 4; ++i)
				after[i] = sc.vs[(1 + i / 2) * W + 2 + i % 2];
			cells.addScreenCell(0, box, before, after, layerOf(box, 9, 255, xy), sc.vs, W, W, H, imprint != 0);
			sc.vs[1 * W + 2] = 7; // the actor's pixel over the ink
			Common::Array<byte> out = compose(cells, sc);
			Common::Array<byte> want = doubled(sc);
			TS_ASSERT_SAME_DATA(out.begin(), want.begin(), want.size());
			TS_ASSERT_EQUALS(cells.size(), imprint ? 1u : 0u);
			sc.vs[1 * W + 2] = 9; // restored from the background buffer
			out = compose(cells, sc);
			Screen plain(3);
			want = doubled(plain);
			if (imprint)
				want[2 * 16 + 4] = 9; // the hi-res glyph is back
			else
				want = doubled(sc); // the 1x glyph doubled
			TS_ASSERT_SAME_DATA(out.begin(), want.begin(), want.size());
		}
	}

	// An imprinted glyph that upstream really erased (back buffer redrawn) stays gone: one pixel that happens to
	// get the ink colour again (an actor's) does not bring the hi-res glyph back.
	void test_erasedImprintCellIsNotWokenByOneCoincidentPixel() {
		Screen sc(3);
		HiResCellStore cells;
		const Common::Rect box(2, 1, 4, 3);
		byte before[4], after[4];
		for (int i = 0; i < 4; ++i)
			before[i] = sc.vs[(1 + i / 2) * W + 2 + i % 2];
		sc.vs[1 * W + 2] = 9;
		sc.vs[1 * W + 3] = 9;
		for (int i = 0; i < 4; ++i)
			after[i] = sc.vs[(1 + i / 2) * W + 2 + i % 2];
		const int xy[] = { 4, 2, 6, 2, -1 };
		cells.addScreenCell(0, box, before, after, layerOf(box, 9, 255, xy), sc.vs, W, W, H, true);
		sc.vs[1 * W + 2] = 3;
		sc.vs[1 * W + 3] = 3; // erased
		Common::Array<byte> out = compose(cells, sc);
		TS_ASSERT_EQUALS(cells.size(), 1u);
		sc.vs[1 * W + 2] = 9; // an actor pixel of the ink colour
		out = compose(cells, sc);
		Common::Array<byte> want = doubled(sc);
		TS_ASSERT_SAME_DATA(out.begin(), want.begin(), want.size());
		sc.vs[1 * W + 3] = 9; // all of it back: awake
		out = compose(cells, sc);
		Screen plain(3);
		want = doubled(plain);
		want[2 * 16 + 4] = 9;
		want[2 * 16 + 6] = 9;
		TS_ASSERT_SAME_DATA(out.begin(), want.begin(), want.size());
	}

	// Redrawn in another colour (verb highlight): dropped, the new cell draws.
	void test_recolouredScreenCellIsReplaced() {
		Screen sc(3);
		HiResCellStore cells;
		const int xy[] = { 4, 2, -1 };
		addCell(cells, sc, 2, 1, 2, 1, 9, xy);
		sc.vs[1 * W + 2] = 3;                  // restoreVerbBG
		addCell(cells, sc, 2, 1, 2, 1, 10, xy); // drawn again in colour 10
		TS_ASSERT_EQUALS(cells.size(), 1u);
		const Common::Array<byte> out = compose(cells, sc);
		Screen plain(3);
		Common::Array<byte> want = doubled(plain);
		want[2 * 16 + 4] = 10;
		TS_ASSERT_SAME_DATA(out.begin(), want.begin(), want.size());
	}

	// Cut by upstream (an inventory frame drawn over part of a verb): the damaged 1x pixel shows upstream's pixel, the
	// rest of the hi-res glyph stays.
	void test_partlyCoveredScreenCellIsCutAtTheSamePixels() {
		Screen sc(3);
		HiResCellStore cells;
		const Common::Rect box(2, 1, 4, 3);
		byte before[4], after[4];
		memset(before, 3, 4);
		sc.vs[1 * W + 2] = 9;
		sc.vs[2 * W + 3] = 9;
		for (int i = 0; i < 4; ++i)
			after[i] = sc.vs[(1 + i / 2) * W + 2 + i % 2];
		const int xy[] = { 4, 2, 7, 5, -1 };
		cells.addScreenCell(0, box, before, after, layerOf(box, 9, 255, xy), sc.vs, W, W, H);
		sc.vs[2 * W + 3] = 5; // the frame
		const Common::Array<byte> out = compose(cells, sc);
		Screen plain(3);
		Common::Array<byte> want = doubled(plain);
		want[2 * 16 + 4] = 9;               // the hi-res pixel over the intact ink
		for (int dy = 0; dy < 2; ++dy)
			for (int dx = 0; dx < 2; ++dx)
				want[(4 + dy) * 16 + 6 + dx] = 5; // upstream's pixel, doubled; no hi-res pixel over it
		TS_ASSERT_SAME_DATA(out.begin(), want.begin(), want.size());
		TS_ASSERT_EQUALS(cells.size(), 1u);
	}

	// Text drawn later into the text surface stays over a screen cell; other screens' cells are not touched.
	void test_textSurfaceStaysOverScreenCells() {
		Screen sc(3);
		HiResCellStore cells;
		const int xy[] = { 4, 2, 5, 2, -1 };
		addCell(cells, sc, 2, 1, 2, 1, 9, xy);
		sc.text[2 * 16 + 4] = 1;
		const Common::Array<byte> out = compose(cells, sc);
		Screen plain(3);
		Common::Array<byte> want = doubled(plain);
		want[2 * 16 + 4] = 1;
		want[2 * 16 + 5] = 9;
		TS_ASSERT_SAME_DATA(out.begin(), want.begin(), want.size());
		// screen 2's strip: the cell of screen 0 is not drawn, the 1x ink shows doubled
		const Common::Array<byte> other = compose(cells, sc, 2);
		const Common::Array<byte> plainOther = doubled(sc);
		TS_ASSERT_SAME_DATA(other.begin(), plainOther.begin(), plainOther.size());
	}

	// A new glyph over a cell whose ink upstream changed before it (dialogue choices scrolled): the old cell goes.
	void test_overdrawnCellIsDroppedWhenTheNewOneComes() {
		Screen sc(3);
		HiResCellStore cells;
		const int xy[] = { 4, 2, -1 };
		addCell(cells, sc, 2, 1, 2, 1, 9, xy);
		sc.vs[1 * W + 2] = 4;                   // overwritten (not erased to the old background)
		addCell(cells, sc, 2, 1, 3, 2, 9, xy);  // the next glyph, other ink, same box
		TS_ASSERT_EQUALS(cells.size(), 1u);
		// a glyph without ink (a space) is not kept
		HiResCellStore none;
		byte same[4] = { 3, 3, 3, 3 };
		none.addScreenCell(0, Common::Rect(0, 0, 2, 2), same, same, layerOf(Common::Rect(0, 0, 2, 2), 9, 255, xy), sc.vs, W, W, H);
		TS_ASSERT_EQUALS(none.size(), 0u);
	}

	// CLUT8: a text cell changes nothing (the stamp in the text surface is the glyph) and is kept.
	void test_textCellIsTheStampOnClut8() {
		Screen sc(3);
		GlyphLayer l;
		l.reset(Common::Rect(4, 2, 8, 4));
		l.fgIndex = 9;
		l.fg[0] = 255;
		l.fg[1] = 85;
		l.stamp(sc.text + 2 * 16 + 4, 16, 4, 2, 0, 0);
		HiResCellStore cells;
		cells.addTextCell(l, sc.text, 16, 16, 8);
		const Common::Array<byte> out = compose(cells, sc);
		const Common::Array<byte> want = doubled(sc);
		TS_ASSERT_SAME_DATA(out.begin(), want.begin(), want.size());
		TS_ASSERT_EQUALS(out[2 * 16 + 4], 9);
		TS_ASSERT_EQUALS(out[2 * 16 + 5], 3);
		TS_ASSERT_EQUALS(cells.size(), 1u);
	}

	// RGB565: a text cell blends its edges over the game pixel, leaves a pixel upstream drew over as upstream has it, and
	// goes when the line is erased.
	void test_textCellEdgesAndDamage() {
		Screen sc(3);
		byte pal[256 * 3];
		memset(pal, 0, sizeof(pal));
		pal[3 * 3 + 2] = 255;
		memset(pal + 9 * 3, 255, 3);
		pal[5 * 3 + 0] = 255;
		HiResOutput rgb;
		rgb.format = Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
		rgb.paletteRGB = pal;
		GlyphLayer l;
		l.reset(Common::Rect(4, 2, 8, 4));
		l.fgIndex = 9;
		l.fg[0] = 255;
		l.fg[1] = 85;
		l.fg[4] = 170;
		l.stamp(sc.text + 2 * 16 + 4, 16, 4, 2, 0, 0);
		HiResCellStore cells;
		cells.addTextCell(l, sc.text, 16, 16, 8);
		const uint16 blue = rgb.format.RGBToColor(0, 0, 255), white = rgb.format.RGBToColor(255, 255, 255);
		uint16 out[16 * 8];
		cells.composite(sc.strip(), rgb, (byte *)out, 32);
		TS_ASSERT_EQUALS(out[2 * 16 + 4], white);
		TS_ASSERT_EQUALS(out[2 * 16 + 5], (uint16)Graphics::TextCompose::blendPixel(rgb.format, blue, 255, 255, 255, 85));
		TS_ASSERT_EQUALS(out[3 * 16 + 4], (uint16)Graphics::TextCompose::blendPixel(rgb.format, blue, 255, 255, 255, 170));
		TS_ASSERT_EQUALS(out[0], blue);
		// upstream draws a red pixel into the text surface over the edge: it stays as it is
		sc.text[2 * 16 + 5] = 5;
		cells.composite(sc.strip(), rgb, (byte *)out, 32);
		TS_ASSERT_EQUALS(out[2 * 16 + 5], rgb.format.RGBToColor(255, 0, 0));
		TS_ASSERT_EQUALS(out[2 * 16 + 4], white);
		TS_ASSERT_EQUALS(cells.size(), 1u);
		// the line is erased (the text surface cleared): the cell goes
		memset(sc.text, kTransparent, sizeof(sc.text));
		cells.composite(sc.strip(), rgb, (byte *)out, 32);
		TS_ASSERT_EQUALS(cells.size(), 0u);
		TS_ASSERT_EQUALS(out[2 * 16 + 4], blue);
		TS_ASSERT_EQUALS(out[3 * 16 + 4], blue);
	}

	void test_setupPicksTheScummSectionsAndTarget() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", scummMap());
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		const uint32 offered = (1 << Graphics::kHiResTargetClut8) | (1 << Graphics::kHiResTargetRgb565);
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", offered, notes));
		TS_ASSERT(t.isActive());
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8); // a 1 bpp map: auto is CLUT8
		TS_ASSERT(!t.wantsRgb());
		TS_ASSERT(t.getFontSet(0));
		TS_ASSERT(t.getFontSet(2));
		// hires_text=false: no text object
		Scumm::ScummHiResText off;
		Graphics::HiResOptions o;
		o.enabled = false;
		Common::Array<Common::String> notes2;
		TS_ASSERT(!off.setup(&files, o, Common::Path("game"), "ko", offered, notes2));
		// render_target=rgb565 asked for
		Scumm::ScummHiResText r;
		Graphics::HiResOptions o3;
		o3.target = Graphics::kHiResTargetRgb565;
		Common::Array<Common::String> notes3;
		TS_ASSERT(r.setup(&files, o3, Common::Path("game"), "ko", offered, notes3));
		TS_ASSERT(r.wantsRgb());
		// the backend gives CLUT8 only: the text follows the screen
		r.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), notes3);
		TS_ASSERT_EQUALS(r.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT(!r.rgb());
	}

	void test_oneByteCharactersAreTheGamesUnlessTheMapRoutesThem() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", scummMap());
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		TS_ASSERT(t.drawsWithFace(0, 0xAC00, true));
		TS_ASSERT(t.drawsWithFace(0, 0x4E00, true));   // no face has it: the missing box, still a face
		TS_ASSERT(!t.drawsWithFace(0, 'A', false));    // [font]: no range rule, the game's glyph
		TS_ASSERT(t.drawsWithFace(2, 'A', false));     // [font.2] range.basic-latin=same
		TS_ASSERT(!t.drawsWithFace(2, '^', false));    // range.U+005E=original: DOTT's glyph
		TS_ASSERT(!t.drawsWithFace(2, 0xFA, false));   // a charset glyph byte (MI1's separator)
	}

	// The two glyph planes are allocated together or not at all; a failure is no glyph (the caller draws the game's).
	// A load replaces the verb buffer: a kept cell whose ink colour the new pixels happen to have would still hold (the
	// composite would put the old background and the old glyph into the loaded screen), so a load forgets every cell.
	void test_loadForgetsCellsThatWouldMatchTheNewBuffer() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", scummMap());
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		Screen sc(3);
		const int xy[] = { 4, 2, -1 };
		addCell(t.getCells(), sc, 2, 1, 2, 1, 9, xy, 2); // a verb glyph: ink 9 at (2, 1) over 3
		// the load: a new verb buffer with other content, whose pixels at the cell happen to be 9 and 3 again
		Screen loaded(5);
		loaded.vs[1 * W + 2] = 9;
		loaded.vs[1 * W + 3] = 3;
		loaded.vs[2 * W + 2] = 3;
		loaded.vs[2 * W + 3] = 3;
		TS_ASSERT(t.getCells().holds(0, loaded.strip(2))); // the hazard: the old cell would be drawn into the loaded screen
		t.forgetCells(true, 2);                              // what loadState() does
		TS_ASSERT_EQUALS(t.getCells().size(), 0u);
		const Common::Array<byte> out = compose(t.getCells(), loaded, 2);
		const Common::Array<byte> want = doubled(loaded);
		TS_ASSERT_SAME_DATA(out.begin(), want.begin(), want.size());
		// a room change keeps it (the verb buffer is the same one)
		sc.vs[1 * W + 2] = 3;
		addCell(t.getCells(), sc, 2, 1, 2, 1, 9, xy, 2);
		t.forgetCells(false, 2);
		TS_ASSERT_EQUALS(t.getCells().size(), 1u);
	}

	void test_planeAllocationIsAllOrNothing() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", scummMap());
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		const Common::Rect box(0, 0, 22, 26);
		GlyphLayer l;
		t.setPlaneLimitForTests(-1); // the first plane allocates, the second does not
		TS_ASSERT(!t.renderGlyph(0, 0xAC00, box, box, 15, 0, 0, l));
		TS_ASSERT(!t.hasPlanes());   // not one plane left behind
		TS_ASSERT(!t.renderGlyph(0, 0xAC00, box, box, 15, 0, 0, l)); // and again: no half state to fall into
		TS_ASSERT(!t.hasPlanes());
		t.setPlaneLimitForTests(16);  // too small for the first
		TS_ASSERT(!t.renderGlyph(0, 0xAC00, box, box, 15, 0, 0, l));
		TS_ASSERT(!t.hasPlanes());
		t.setPlaneLimitForTests(0);
		TS_ASSERT(t.renderGlyph(0, 0xAC00, box, box, 15, 0, 0, l));
		TS_ASSERT(t.hasPlanes());
		TS_ASSERT(l.hasShadow);
	}

	// An original GUI: the cells are kept and come back with the restored surfaces (AA edges again on RGB).
	void test_guiKeepsTheCells() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", scummMap());
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		Screen sc(3);
		GlyphLayer l;
		l.reset(Common::Rect(4, 2, 8, 4));
		l.fg[0] = 255;
		l.fg[1] = 85;
		l.stamp(sc.text + 2 * 16 + 4, 16, 4, 2, 0, 0);
		t.getCells().addTextCell(l, sc.text, 16, 16, 8);
		t.saveForGui(true);
		TS_ASSERT(t.guiMerge());
		byte saved[16 * 8];
		memcpy(saved, sc.text, sizeof(saved));
		memset(sc.text, kTransparent, sizeof(sc.text)); // restoreCharsetBg() during the pause
		HiResOutput rgb;
		byte pal[256 * 3];
		memset(pal, 255, sizeof(pal));
		rgb.format = Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
		rgb.paletteRGB = pal;
		uint16 out[16 * 8];
		t.getCells().composite(sc.strip(), rgb, (byte *)out, 32);
		TS_ASSERT_EQUALS(t.getCells().size(), 0u); // the live store lost it
		memcpy(sc.text, saved, sizeof(saved));       // restoreSurfacesPostGUI()
		TS_ASSERT(t.restoreAfterGui());
		TS_ASSERT(!t.guiMerge());
		TS_ASSERT_EQUALS(t.getCells().size(), 1u);
		TS_ASSERT(t.getCells().holds(0, sc.strip()));
		TS_ASSERT(!t.restoreAfterGui()); // once
		// a load during the GUI: everything from before it is forgotten
		t.saveForGui(true);
		t.forgetCells(false, 2);
		TS_ASSERT(!t.restoreAfterGui());
		TS_ASSERT_EQUALS(t.getCells().size(), 0u);
	}

	void test_renderGlyphPlacesDecoratesAndClips() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", scummMap());
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		// a 10x12 1x cell with its shadow margin: place 20x24, area 22x26
		const Common::Rect place(100, 40, 120, 64), area(100, 40, 122, 66);
		GlyphLayer plain, outlined;
		TS_ASSERT(t.renderGlyph(0, 0xAC00, place, area, 15, -1, 0, plain));
		TS_ASSERT(t.renderGlyph(0, 0xAC00, place, area, 15, 0, 0, outlined));
		TS_ASSERT(plain.area == area);
		TS_ASSERT(!plain.hasShadow);
		TS_ASSERT(outlined.hasShadow);
		TS_ASSERT_EQUALS(outlined.shadowIndex, 0);
		uint ink = 0, ring = 0;
		for (uint i = 0; i < plain.fg.size(); ++i) {
			ink += plain.fg[i] ? 1 : 0;
			ring += outlined.shadow[i] && !outlined.fg[i] ? 1 : 0;
			TS_ASSERT_EQUALS(plain.fg[i], outlined.fg[i]); // the glyph itself is the same
		}
		TS_ASSERT(ink > 20);
		TS_ASSERT(ring > ink / 2);
		// the glyph is the chain's glyph at the placed pen (centred in the box)
		const Graphics::HiResFontSet *set = t.getFontSet(0);
		int x, baseline;
		placeGlyph(place, set->getAdvance(0xAC00), set->getAscent(), set->getDescent(), x, baseline);
		Graphics::TextPlane ref;
		ref.create(area.width(), area.height(), 1);
		set->drawChar(0xAC00, x - area.left, baseline - area.top, ref, 1);
		for (int y = 0; y < area.height(); ++y)
			for (int px = 0; px < area.width(); ++px)
				TS_ASSERT_EQUALS(plain.fg[y * area.width() + px], ref.getCoverage(px, y));
		// a box smaller than the glyph: clipped, nothing outside the area
		GlyphLayer small;
		TS_ASSERT(t.renderGlyph(0, 0xAC00, Common::Rect(0, 0, 6, 6), Common::Rect(0, 0, 6, 6), 15, -1, 0, small));
		TS_ASSERT_EQUALS(small.fg.size(), 36u);
	}

	// --- P8: the map keys in S2 (docs/korean/plans/P8-map-keys.md) ---

	void test_charsetInkBottomReadsTheUnalignedStream() {
		// 3x4 at 1 bpp: rows 0 and 2 inked, row 3 empty: 0b101 000 010 000 -> 0xA1 0x00 (12 bits)
		const byte one[] = { 0xA1, 0x00 };
		TS_ASSERT_EQUALS(charsetInkBottom(one, 1, 3, 4), 3);
		// 3x2 at 2 bpp, the only ink the last pixel: 00 00 00 / 00 00 11 (bits 10-11) -> 0x00 0x30
		const byte two[] = { 0x00, 0x30 };
		TS_ASSERT_EQUALS(charsetInkBottom(two, 2, 3, 2), 2);
		const byte none[] = { 0x00, 0x00 };
		TS_ASSERT_EQUALS(charsetInkBottom(none, 1, 4, 4), -1);
		TS_ASSERT_EQUALS(charsetInkBottom(one, 3, 3, 4), -1); // not a charset depth
		// every 1 bpp glyph of 5x5 with one pixel: its row + 1
		for (int p = 0; p < 25; ++p) {
			byte g[4] = { 0, 0, 0, 0 };
			g[p >> 3] = (byte)(0x80 >> (p & 7));
			TS_ASSERT_EQUALS(charsetInkBottom(g, 1, 5, 5), p / 5 + 1);
		}
	}

	static const char *keysMap() {
		return "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n"
		       "[font]\nface=jamo\n"
		       "[font.2]\nalign=font\n"
		       "[font.3]\nalign=game\n"
		       "[font.4]\nsize=12\nadvance=game\n"
		       "[font.5]\nsize=32\n"
		       "[font.6]\nsize=32\ncell=game\n"
		       "[font.7]\nsize=12\n"
		       "[font.8]\nalign=game\n"
		       "[font.9]\nalign=font\n"
		       "[font.10]\nalign=cell\n";
	}

	// The glyph of @p set at pen @p x, baseline @p baseline in @p area: the model of each key.
	static bool layerIs(const GlyphLayer &l, const Graphics::HiResFontSet &set, const Common::Rect &area, int x, int baseline) {
		Graphics::TextPlane ref;
		ref.create(area.width(), area.height(), 1);
		set.drawChar(0xAC00, x - area.left, baseline - area.top, ref, 1);
		for (int y = 0; y < area.height(); ++y)
			for (int px = 0; px < area.width(); ++px)
				if (l.fg[y * area.width() + px] != ref.getCoverage(px, y))
					return false;
		return true;
	}

	void test_alignAndAdvanceInTheBox() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", keysMap());
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		const Common::Rect place(100, 40, 124, 64), area(100, 40, 126, 66);
		const Graphics::HiResFontSet &s0 = *t.getFontSet(0);
		const int a = s0.getAscent(), d = s0.getDescent();
		const int x = 100 + (24 - s0.getAdvance(0xAC00)) / 2;
		GlyphLayer l;
		TS_ASSERT(t.renderGlyph(0, 0xAC00, place, area, 15, -1, 0, l));
		TS_ASSERT(layerIs(l, s0, area, x, 40 + (24 - (a + d)) / 2 + a)); // cell (default): centred
		TS_ASSERT(t.renderGlyph(2, 0xAC00, place, area, 15, -1, 0, l));
		TS_ASSERT(layerIs(l, *t.getFontSet(2), area, x, 40 + a));          // font: its top on the box's
		TS_ASSERT(t.renderGlyph(3, 0xAC00, place, area, 15, -1, 0, l, 20));
		TS_ASSERT(layerIs(l, *t.getFontSet(3), area, x, 40 + 20));         // game: on the charset's baseline
		TS_ASSERT(t.renderGlyph(3, 0xAC00, place, area, 15, -1, 0, l, 30));
		TS_ASSERT(layerIs(l, *t.getFontSet(3), area, x, 64 - d));         // past the box: moved up into it (cell=glyph)
		TS_ASSERT(t.renderGlyph(3, 0xAC00, place, area, 15, -1, 0, l, -1));
		TS_ASSERT(layerIs(l, *t.getFontSet(3), area, x, 40 + (24 - (a + d)) / 2 + a)); // no baseline: centred
		// advance=game: the box's width, the glyph at the pen; font: centred by the face's (12 px) advance
		const Graphics::HiResFontSet &s4 = *t.getFontSet(4), &s7 = *t.getFontSet(7);
		const int a4 = s4.getAscent(), l4 = s4.getAscent() + s4.getDescent();
		TS_ASSERT(t.renderGlyph(4, 0xAC00, place, area, 15, -1, 0, l));
		TS_ASSERT(layerIs(l, s4, area, 100, 40 + (24 - l4) / 2 + a4));
		TS_ASSERT(t.renderGlyph(7, 0xAC00, place, area, 15, -1, 0, l));
		TS_ASSERT(layerIs(l, s7, area, 100 + (24 - s7.getAdvance(0xAC00)) / 2, 40 + (24 - l4) / 2 + a4));
		TS_ASSERT_LESS_THAN(0, (24 - s7.getAdvance(0xAC00)) / 2);
	}

	// cell=glyph: a chain taller than the charset's cell (setCellHeight, before the set is built) is scaled down; cell=game
	// keeps it (and the box cuts it).
	void test_cellGlyphFitsTheCharsetCell() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", keysMap());
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		t.setCellHeight(5, 16);
		t.setCellHeight(5, 40); // kept from the first call
		t.setCellHeight(6, 16);
		const Graphics::HiResFontSet &s5 = *t.getFontSet(5), &s6 = *t.getFontSet(6);
		TS_ASSERT_LESS_THAN_EQUALS(s5.getAscent() + s5.getDescent(), 16);
		TS_ASSERT_EQUALS(s5.getNotes().size(), 1u);
		TS_ASSERT_LESS_THAN(16, s6.getAscent() + s6.getDescent());
		TS_ASSERT(s6.getNotes().empty());
		// no cell told: as before (nothing fitted)
		TS_ASSERT(t.getFontSet(7)->getNotes().empty());
	}

	// E1: with align=game / align=font the whole line must fit the charset's cell, else keepInside() cannot clamp it and the
	// rows below the cell are cut (MI1 charset 4). align=cell keeps the ascent rule (a chain that overhangs only with its
	// descent keeps its size).
	void test_alignGameAndFontFitTheWholeLineToTheCell() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", keysMap());
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		const Graphics::HiResFontSet &s0 = *t.getFontSet(0);
		const int a = s0.getAscent(), line = a + s0.getDescent();
		TS_ASSERT_LESS_THAN(a, line); // the fixture face has a descent: the cell below holds the ascent only
		const int cell = line - 1;
		t.setCellHeight(8, cell);
		t.setCellHeight(9, cell);
		t.setCellHeight(10, cell);
		const Graphics::HiResFontSet &game = *t.getFontSet(8), &font = *t.getFontSet(9), &keep = *t.getFontSet(10);
		TS_ASSERT_LESS_THAN_EQUALS(game.getAscent() + game.getDescent(), cell);
		TS_ASSERT_LESS_THAN_EQUALS(font.getAscent() + font.getDescent(), cell);
		TS_ASSERT_EQUALS(game.getNotes().size(), 1u);
		TS_ASSERT_EQUALS(font.getNotes().size(), 1u);
		TS_ASSERT_EQUALS(keep.getAscent() + keep.getDescent(), line); // align=cell: as before
		TS_ASSERT(keep.getNotes().empty());
		// the glyph drawn in the charset's cell: no row below it, on the charset's baseline
		const Common::Rect place(100, 40, 124, 40 + cell), area(100, 40, 126, 40 + cell + 8);
		GlyphLayer l;
		TS_ASSERT(t.renderGlyph(8, 0xAC00, place, area, 15, -1, 0, l, a));
		uint ink = 0;
		for (int y = 0; y < area.height(); ++y)
			for (int x = 0; x < area.width(); ++x)
				if (l.fg[y * area.width() + x]) {
					++ink;
					TS_ASSERT_LESS_THAN(y + area.top, place.bottom);
				}
		TS_ASSERT(ink > 10);
	}

	// The MI1 case of plan E1: charset 4 with `[font.4] align=game` and `cell=glyph` (the map a credits fix would ship), the
	// charset's cell one row short of the face's line. The Hangul is whole and on the cell; with no game baseline known
	// (-1) the placement is the centred one and is inside the cell too.
	void test_mi1CharsetFourAlignGameIsWholeInTheCell() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n"
		                                      "[font]\nface=jamo\n[font.4]\nalign=game\ncell=glyph\n");
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		const int line = t.getFontSet(0)->getAscent() + t.getFontSet(0)->getDescent();
		const int cell = line - 1;
		t.setCellHeight(4, cell);
		const Graphics::HiResFontSet &set = *t.getFontSet(4);
		TS_ASSERT_LESS_THAN_EQUALS(set.getAscent() + set.getDescent(), cell);
		TS_ASSERT_EQUALS(set.getNotes().size(), 1u);
		const Common::Rect place(100, 40, 124, 40 + cell), area(100, 40, 126, 40 + cell + 8);
		const int baselines[] = { set.getAscent(), -1 };
		for (int k = 0; k < 2; ++k) {
			GlyphLayer l;
			TS_ASSERT(t.renderGlyph(4, 0xAC00, place, area, 15, -1, 0, l, baselines[k]));
			uint ink = 0;
			for (int y = 0; y < area.height(); ++y)
				for (int x = 0; x < area.width(); ++x)
					if (l.fg[y * area.width() + x]) {
						++ink;
						TS_ASSERT(y + area.top >= place.top && y + area.top < place.bottom);
					}
			TS_ASSERT(ink > 10);
		}
	}

	void test_scaleOneIsWarnedAndIgnored() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", keysMap());
		Scumm::ScummHiResText t, u;
		Common::Array<Common::String> notes;
		Graphics::HiResOptions o;
		o.scale = 1;
		TS_ASSERT(t.setup(&files, o, Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		TS_ASSERT_EQUALS(t.scaleWarnings(), 1u);
		TS_ASSERT(u.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		TS_ASSERT_EQUALS(u.scaleWarnings(), 0u);
		TS_ASSERT_EQUALS(t.getFontSet(0)->getAscent(), u.getFontSet(0)->getAscent());
	}

	// gap 7: the anti-aliased-face warning names each charset once.
	void test_aaOnClut8IsWarnedPerCharset() {
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESBIT.MAP", "[map]\nversion=3\n[render]\ntarget=clut8\n[fonts]\nng=data:aa/NG16P.SVF\n[font]\nface=ng\n");
		files.addBytes("data/aa/NG16P.SVF", kSvfAaNG16P, sizeof(kSvfAaNG16P));
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", 1 << Graphics::kHiResTargetClut8, notes));
		TS_ASSERT(t.getFontSet(0) && t.getFontSet(1) && t.getFontSet(0));
		TS_ASSERT_EQUALS(t.coverageWarnings(), 2u);
	}

	// --- P10 T3b: TrueType maps, the text layer, the stored blend and the re-pick on a screen change ---

	static void addTtfPack(HiResTest::MemoryFiles &files) {
		files.addText("game/ko/HIRESTTF.MAP", "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\n[font]\nface=ko\n");
		files.addBytes("data/fx/HRTEST.ttf", kHrTestTTF, sizeof(kHrTestTTF));
		files.addText("data/hires_text/maps/korean-default.map", "[map]\nversion=3\n[fonts]\njamo=data:fixture/JAMO.SVF\n[font]\nface=jamo\n");
	}

	static bool firstSourceIsTtf(const Graphics::HiResFontSet *set) {
		return set && set->getChain(0)->getSourceCount() && !set->getChain(0)->getSource(0)->getSvfRun();
	}

	void test_ttfMapIsPickedAndKeepsItsBlend() {
		HiResTest::MemoryFiles files;
		addTtfPack(files);
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		const uint32 offered = (1 << Graphics::kHiResTargetClut8) | (1 << Graphics::kHiResTargetRgb565);
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", offered, notes));
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_ASSERT_EQUALS(t.getPick().path.toString('/'), "data/hires_text/maps/korean-default.map");
			return;
		}
		TS_ASSERT_EQUALS(t.getPick().kind, Graphics::kHiResFontTtf);
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetRgb565);
		TS_ASSERT_EQUALS(t.getBlend(), Graphics::kHiResBlendAuto);
		TS_ASSERT(firstSourceIsTtf(t.getFontSet(0)));
	}

	// The FM-Towns text layer has 16 colours: its target is clut8 and TrueType does not draw there.
	void test_textLayerLeavesTtfOut() {
		HiResTest::MemoryFiles files;
		addTtfPack(files);
		Scumm::ScummHiResText t;
		t.setTextLayer(true);
		Common::Array<Common::String> notes;
		// The engine offers clut8 only for the layer; the rule is tested with rgb offered too, so that only the layer refuses it.
		const uint32 offered = (1 << Graphics::kHiResTargetClut8) | (1 << Graphics::kHiResTargetRgb565);
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", offered, notes));
		TS_ASSERT_EQUALS(t.getPick().path.toString('/'), "data/hires_text/maps/korean-default.map");
		TS_ASSERT(t.getFontSet(0) && !firstSourceIsTtf(t.getFontSet(0)));
	}

	void test_screenChangeToClut8RepicksTheEngineMap() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		addTtfPack(files);
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		const uint32 offered = (1 << Graphics::kHiResTargetClut8) | (1 << Graphics::kHiResTargetRgb565);
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", offered, notes));
		TS_ASSERT(firstSourceIsTtf(t.getFontSet(0)));
		t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), notes);
		TS_ASSERT_EQUALS(t.getPick().path.toString('/'), "data/hires_text/maps/korean-default.map");
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		TS_ASSERT(t.getFontSet(0) && !firstSourceIsTtf(t.getFontSet(0)));
	}

	// The text layer with a chain that has a 1 bpp alternative: the TrueType face is left out of the build (params.ttfDraws).
	void test_textLayerChainLeavesTheTtfFaceOut() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		files.addBytes("data/fx/HRTEST.ttf", kHrTestTTF, sizeof(kHrTestTTF));
		files.addText("game/ko/HIRESTTF.MAP", "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\nneo=data:fixture/JAMO.SVF\n[font]\nface=ko,neo\n");
		Scumm::ScummHiResText t;
		t.setTextLayer(true);
		Common::Array<Common::String> notes;
		const uint32 offered = (1 << Graphics::kHiResTargetClut8) | (1 << Graphics::kHiResTargetRgb565);
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", offered, notes));
		TS_ASSERT_EQUALS(t.getFontSet(0)->getChain(0)->getSourceCount(), 1u);
		TS_ASSERT(t.getFontSet(0)->getChain(0)->getSource(0)->getSvfRun() != nullptr);
	}

	// No map for the new screen: the old TrueType map stays, and nothing TrueType is built for the CLUT8 screen.
	void test_noMapForTheNewScreenDrawsNoTtf() {
		if (!Graphics::TtfLibrary::isBuilt()) {
			TS_WARN("TEST-SKIPPED-NOFT");
			return;
		}
		HiResTest::MemoryFiles files;
		files.addText("game/ko/HIRESTTF.MAP", "[map]\nversion=3\n[fonts]\nko=data:fx/HRTEST.ttf\n[font]\nface=ko\n");
		files.addBytes("data/fx/HRTEST.ttf", kHrTestTTF, sizeof(kHrTestTTF));	// no engine map
		Scumm::ScummHiResText t;
		Common::Array<Common::String> notes;
		const uint32 offered = (1 << Graphics::kHiResTargetClut8) | (1 << Graphics::kHiResTargetRgb565);
		TS_ASSERT(t.setup(&files, Graphics::HiResOptions(), Common::Path("game"), "ko", offered, notes));
		t.setScreenFormat(Graphics::PixelFormat::createFormatCLUT8(), notes);
		TS_ASSERT_EQUALS(t.getPick().kind, Graphics::kHiResFontTtf);
		TS_ASSERT_EQUALS(t.getTarget(), Graphics::kHiResTargetClut8);
		const Graphics::HiResFontSet *set = t.getFontSet(0);
		TS_ASSERT(set == nullptr || !firstSourceIsTtf(set));
	}
};
