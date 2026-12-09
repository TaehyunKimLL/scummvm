#include <cxxtest/TestSuite.h>

#include "common/list.h"
#include "graphics/pixelformat.h"
#include "graphics/hires_text/hires_options.h"

#include "graphics/hires_text/text_compose.h"
#include "agi/rgb_screen.h"

// Agi::RgbBackBuffer (FONT-APPLY-PLAN E2 phase A1): the RGB copy of AGI's CLUT8 640x400 display. Every pixel it holds is the
// palette colour of the display index cut to the screen format's channels (PixelFormat::RGBToColor, what the backend does
// for a CLUT8 screen with a palette), so an RGB screen shows the same picture as the CLUT8 one.
class AgiRgbScreenTestSuite : public CxxTest::TestSuite {
	enum { W = 64, H = 40 };

	static void paletteOf(byte pal[256 * 3]) {
		for (int i = 0; i < 256; ++i) {
			pal[i * 3 + 0] = (byte)(i * 7);
			pal[i * 3 + 1] = (byte)(i * 13 + 5);
			pal[i * 3 + 2] = (byte)(255 - i);
		}
	}
	static void frameOf(byte *f) {
		for (int y = 0; y < H; ++y)
			for (int x = 0; x < W; ++x)
				f[y * W + x] = (byte)(x * 5 + y * 3);
	}
	static uint32 pixelAt(const Agi::RgbBackBuffer &b, int x, int y) {
		const byte *p = b.data() + y * b.pitch() + x * b.format().bytesPerPixel;
		return b.format().bytesPerPixel == 2 ? (uint32)(p[0] | (p[1] << 8)) : (uint32)(p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32)p[3] << 24));
	}
	static Graphics::PixelFormat formats(int i) {
		return Graphics::hiResTargetFormat(i == 0 ? Graphics::kHiResTargetRgb565 : i == 1 ? Graphics::kHiResTargetRgb555
		                                                                              : Graphics::kHiResTargetRgb888);
	}

public:
	void test_createRefusesClut8AndBadSizes() {
		Agi::RgbBackBuffer b;
		TS_ASSERT(!b.isActive());
		TS_ASSERT(!b.create(W, H, Graphics::PixelFormat::createFormatCLUT8()));
		TS_ASSERT(!b.isActive());
		TS_ASSERT(!b.create(0, H, formats(0)));
		TS_ASSERT(!b.create(W, 0, formats(0)));
		TS_ASSERT(!b.create(W, H, Graphics::PixelFormat(3, 8, 8, 8, 0, 16, 8, 0, 0))); // 24 bit: no backend path
		TS_ASSERT(!b.isActive());
		TS_ASSERT(b.create(W, H, formats(0)));
		TS_ASSERT(b.isActive());
		TS_ASSERT_EQUALS(b.byteSize(), (uint32)(W * H * 2));
		TS_ASSERT_EQUALS(b.pitch(), W * 2);
		b.free();
		TS_ASSERT(!b.isActive());
		TS_ASSERT_EQUALS(b.byteSize(), 0u);
	}

	// every pixel of the frame, three formats: the colour the backend would show for that index
	void test_wholeFrameIsThePaletteColour() {
		byte pal[256 * 3], frame[W * H];
		paletteOf(pal);
		frameOf(frame);
		for (int f = 0; f < 3; ++f) {
			Agi::RgbBackBuffer b;
			const Graphics::PixelFormat fmt = formats(f);
			TS_ASSERT(b.create(W, H, fmt));
			b.convertRect(frame, W, 0, 0, W, H, pal);
			uint bad = 0;
			for (int y = 0; y < H; ++y)
				for (int x = 0; x < W; ++x) {
					const byte *c = pal + frame[y * W + x] * 3;
					if (pixelAt(b, x, y) != fmt.RGBToColor(c[0], c[1], c[2]))
						++bad;
				}
			TS_ASSERT_EQUALS(bad, 0u);
		}
	}

	// only the rectangle is written (what AGI's copyDisplayRectToScreen asks for); the rest keeps what it had
	void test_aRectOnlyTouchesItself() {
		byte pal[256 * 3], frame[W * H];
		paletteOf(pal);
		frameOf(frame);
		Agi::RgbBackBuffer b;
		const Graphics::PixelFormat fmt = formats(0);
		TS_ASSERT(b.create(W, H, fmt));
		b.convertRect(frame, W, 10, 6, 20, 9, pal);
		for (int y = 0; y < H; ++y)
			for (int x = 0; x < W; ++x) {
				const bool in = x >= 10 && x < 30 && y >= 6 && y < 15;
				const byte *c = pal + frame[y * W + x] * 3;
				const uint32 want = in ? fmt.RGBToColor(c[0], c[1], c[2]) : 0;
				TS_ASSERT_EQUALS(pixelAt(b, x, y), want);
			}
		// a second rectangle with another frame leaves the first alone
		byte frame2[W * H];
		memset(frame2, 200, sizeof(frame2));
		b.convertRect(frame2, W, 40, 20, 8, 8, pal);
		const byte *c = pal + 200 * 3;
		TS_ASSERT_EQUALS(pixelAt(b, 41, 21), fmt.RGBToColor(c[0], c[1], c[2]));
		const byte *d = pal + frame[8 * W + 12] * 3;
		TS_ASSERT_EQUALS(pixelAt(b, 12, 8), fmt.RGBToColor(d[0], d[1], d[2]));
	}

	// a rectangle that sticks out is clipped, one that is empty or outside writes nothing, and nothing writes past the buffer
	void test_clippingAndEmptyRects() {
		byte pal[256 * 3], frame[W * H];
		paletteOf(pal);
		frameOf(frame);
		Agi::RgbBackBuffer b;
		const Graphics::PixelFormat fmt = formats(2);
		TS_ASSERT(b.create(W, H, fmt));
		b.convertRect(frame, W, W - 3, H - 2, 50, 50, pal);
		const byte *c = pal + frame[(H - 1) * W + (W - 1)] * 3;
		TS_ASSERT_EQUALS(pixelAt(b, W - 1, H - 1), fmt.RGBToColor(c[0], c[1], c[2]));
		TS_ASSERT_EQUALS(pixelAt(b, W - 4, H - 1), 0u);
		b.convertRect(frame, W, -5, -5, 7, 7, pal); // left/top edges clip too
		const byte *e = pal + frame[0] * 3;
		TS_ASSERT_EQUALS(pixelAt(b, 0, 0), fmt.RGBToColor(e[0], e[1], e[2]));
		TS_ASSERT_EQUALS(pixelAt(b, 2, 0), 0u);
		Agi::RgbBackBuffer z;
		TS_ASSERT(z.create(W, H, fmt));
		z.convertRect(frame, W, 5, 5, 0, 4, pal);
		z.convertRect(frame, W, 5, 5, 4, -1, pal);
		z.convertRect(frame, W, W + 10, 0, 4, 4, pal);
		z.convertRect(frame, W, 0, H + 3, 4, 4, pal);
		for (int y = 0; y < H; ++y)
			for (int x = 0; x < W; ++x)
				TS_ASSERT_EQUALS(pixelAt(z, x, y), 0u);
		// an inactive buffer ignores the call
		Agi::RgbBackBuffer off;
		off.convertRect(frame, W, 0, 0, W, H, pal);
		TS_ASSERT(!off.isActive());
	}

	// a palette change shows only after the screen is converted again: the old pixels stay what they were
	void test_aNewPaletteNeedsAConvert() {
		byte pal[256 * 3], frame[W * H];
		paletteOf(pal);
		frameOf(frame);
		Agi::RgbBackBuffer b;
		const Graphics::PixelFormat fmt = formats(0);
		TS_ASSERT(b.create(W, H, fmt));
		b.convertRect(frame, W, 0, 0, W, H, pal);
		const uint32 before = pixelAt(b, 3, 3);
		pal[frame[3 * W + 3] * 3] ^= 0x80;
		TS_ASSERT_EQUALS(pixelAt(b, 3, 3), before);
		b.convertRect(frame, W, 0, 0, W, H, pal);
		TS_ASSERT_DIFFERS(pixelAt(b, 3, 3), before);
	}

	// AGI's real size: 640x400 at 2 bytes is the 500 KB the plan counts
	void test_memoryOfTheRealScreen() {
		Agi::RgbBackBuffer b;
		TS_ASSERT(b.create(640, 400, formats(0)));
		TS_ASSERT_EQUALS(b.byteSize(), 640u * 400u * 2u);
		TS_ASSERT(b.create(640, 400, formats(2)));
		TS_ASSERT_EQUALS(b.byteSize(), 640u * 400u * 4u);
	}

	// --- RgbPresenter: what GfxMgr's presentDisplayRect() / setPalette() / initVideo() do on an RGB screen ---

	struct Call {
		int x, y, w, h, pitch;
		uint32 first; ///< the first pixel handed over
	};
	struct Recorder : public Agi::RgbPresenter::Sink {
		Common::Array<Call> calls;
		void copyRect(const byte *pixels, int pitch, int x, int y, int w, int h) override {
			Call c = { x, y, w, h, pitch, 0 };
			c.first = pixels[0] | (pixels[1] << 8);
			calls.push_back(c);
		}
	};
	static void palette2(byte pal[256 * 3], int shift) {
		for (int i = 0; i < 256; ++i) {
			pal[i * 3 + 0] = (byte)(i * 7 + shift);
			pal[i * 3 + 1] = (byte)(i * 13 + 5 + shift * 3);
			pal[i * 3 + 2] = (byte)(255 - i - shift);
		}
	}
	static uint32 colorOf(const byte *pal, byte idx) {
		return formats(0).RGBToColor(pal[idx * 3], pal[idx * 3 + 1], pal[idx * 3 + 2]);
	}

public:
	// initVideo(): the backend is asked for the one format of the target, else nothing (CLUT8)
	void test_formatRequestIsTheTargetsOwnFormat() {
		Common::List<Graphics::PixelFormat> supported;
		supported.push_back(formats(2));
		supported.push_back(formats(0));
		supported.push_back(Graphics::PixelFormat::createFormatCLUT8());
		Common::List<Graphics::PixelFormat> out;
		TS_ASSERT(Agi::RgbPresenter::formatRequest(Graphics::kHiResTargetRgb565, supported, out));
		TS_ASSERT_EQUALS(out.size(), 1u);
		TS_ASSERT(out.front() == formats(0));
		TS_ASSERT(Agi::RgbPresenter::formatRequest(Graphics::kHiResTargetRgb888, supported, out));
		TS_ASSERT_EQUALS(out.size(), 1u);
		TS_ASSERT(out.front() == formats(2));
		// the target is not offered: another RGB one of the backend (888, 565, 555 order)
		Common::List<Graphics::PixelFormat> only555;
		only555.push_back(formats(1));
		TS_ASSERT(Agi::RgbPresenter::formatRequest(Graphics::kHiResTargetRgb565, only555, out));
		TS_ASSERT(out.front() == formats(1));
		// CLUT8 text, or a backend with no RGB format: no request (CLUT8 screen)
		TS_ASSERT(!Agi::RgbPresenter::formatRequest(Graphics::kHiResTargetClut8, supported, out));
		TS_ASSERT(out.empty());
		Common::List<Graphics::PixelFormat> none;
		none.push_back(Graphics::PixelFormat::createFormatCLUT8());
		TS_ASSERT(!Agi::RgbPresenter::formatRequest(Graphics::kHiResTargetRgb565, none, out));
		TS_ASSERT(out.empty());
	}

	// presentDisplayRect(): the rectangle is converted through the palette, clipped, and handed over from the back buffer
	void test_presentConvertsClipsAndHandsOver() {
		byte pal[256 * 3], frame[W * H];
		palette2(pal, 0);
		frameOf(frame);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, formats(0)));
		Recorder r;
		p.setPalette(pal, frame, W, r);
		r.calls.clear();
		p.present(frame, W, 10, 6, 20, 9, r);
		TS_ASSERT_EQUALS(r.calls.size(), 1u);
		TS_ASSERT_EQUALS(r.calls[0].x, 10);
		TS_ASSERT_EQUALS(r.calls[0].w, 20);
		TS_ASSERT_EQUALS(r.calls[0].pitch, W * 2);
		TS_ASSERT_EQUALS(r.calls[0].first, colorOf(pal, frame[6 * W + 10]));
		r.calls.clear();
		p.present(frame, W, W - 3, H - 2, 50, 50, r); // sticks out: clipped
		TS_ASSERT_EQUALS(r.calls.size(), 1u);
		TS_ASSERT_EQUALS(r.calls[0].w, 3);
		TS_ASSERT_EQUALS(r.calls[0].h, 2);
		r.calls.clear();
		p.present(frame, W, 5, 5, 0, 4, r); // empty or outside: nothing handed over
		p.present(frame, W, W + 4, 0, 4, 4, r);
		TS_ASSERT_EQUALS(r.calls.size(), 0u);
	}

	// setPalette() on RGB: the whole display is converted again and handed over (an RGB screen has no palette to change)
	void test_aPaletteChangeConvertsAndPresentsTheWholeDisplay() {
		byte gfx[256 * 3], text[256 * 3], frame[W * H];
		palette2(gfx, 0);
		palette2(text, 9);
		frameOf(frame);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, formats(0)));
		Recorder r;
		p.setPalette(gfx, frame, W, r);
		p.present(frame, W, 0, 0, W, H, r);
		const uint32 before = pixelAt(p.buffer(), 3, 3);
		r.calls.clear();
		p.setPalette(text, frame, W, r); // a text-mode palette switch
		TS_ASSERT_EQUALS(r.calls.size(), 1u);
		TS_ASSERT_EQUALS(r.calls[0].w, W);
		TS_ASSERT_EQUALS(r.calls[0].h, H);
		TS_ASSERT_DIFFERS(pixelAt(p.buffer(), 3, 3), before);
		TS_ASSERT_EQUALS(pixelAt(p.buffer(), 3, 3), colorOf(text, frame[3 * W + 3]));
		TS_ASSERT_EQUALS(r.calls[0].first, colorOf(text, frame[0]));
	}

	// ... and the palette stays the new one for later rectangles (no stale pointer to the old palette)
	void test_laterRectsUseTheLastPalette() {
		byte gfx[256 * 3], text[256 * 3], frame[W * H];
		palette2(gfx, 0);
		palette2(text, 9);
		frameOf(frame);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, formats(0)));
		Recorder r;
		p.setPalette(gfx, frame, W, r);
		p.setPalette(text, frame, W, r);
		r.calls.clear();
		p.present(frame, W, 8, 8, 4, 4, r);
		TS_ASSERT_EQUALS(r.calls[0].first, colorOf(text, frame[8 * W + 8]));
		p.setPalette(gfx, frame, W, r); // and back
		r.calls.clear();
		p.present(frame, W, 8, 8, 4, 4, r);
		TS_ASSERT_EQUALS(r.calls[0].first, colorOf(gfx, frame[8 * W + 8]));
		// the palette array itself edited in place (AGIPAL rewrites _paletteGfxMode): the next setPalette() sees the new values
		gfx[frame[8 * W + 8] * 3] ^= 0x80;
		p.setPalette(gfx, frame, W, r);
		r.calls.clear();
		p.present(frame, W, 8, 8, 4, 4, r);
		TS_ASSERT_EQUALS(r.calls[0].first, colorOf(gfx, frame[8 * W + 8]));
	}

	// inactive (a CLUT8 screen) or no palette yet: nothing is handed over
	void test_inactiveAndPaletteLessDoNothing() {
		byte pal[256 * 3], frame[W * H];
		palette2(pal, 0);
		frameOf(frame);
		Recorder r;
		Agi::RgbPresenter off;
		off.setPalette(pal, frame, W, r);
		off.present(frame, W, 0, 0, W, H, r);
		TS_ASSERT_EQUALS(r.calls.size(), 0u);
		TS_ASSERT(!off.isActive());
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, formats(0)));
		p.present(frame, W, 0, 0, W, H, r); // before the first palette
		TS_ASSERT_EQUALS(r.calls.size(), 0u);
	}

	// --- E2 phase A2/A3: coverage cells (anti-aliased text on an RGB screen) and their invalidation ---

	static void coverageOf(byte *cov, int mode) {
		for (int i = 0; i < 256; ++i)
			cov[i] = mode == 0 ? 0 : mode == 1 ? 255 : (byte)((i * 37 + 11) & 0xFF);
	}
	static uint32 expectedBlend(const byte *pal, byte fg, byte bg, byte cov) {
		const Graphics::PixelFormat f = formats(0);
		return Graphics::TextCompose::blendPixel(f, colorOf(pal, bg), pal[fg * 3], pal[fg * 3 + 1], pal[fg * 3 + 2], cov);
	}

public:
	// a stored cell composes as blend(fg over bg) by coverage at present time, in the screen format
	void test_aCellIsBlendedAtPresent() {
		byte pal[256 * 3], frame[W * H], cov[256];
		palette2(pal, 0);
		frameOf(frame);
		coverageOf(cov, 2);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, formats(0)));
		Recorder r;
		p.setPalette(pal, frame, W, r);
		TS_ASSERT(p.storeCell(16, 16, cov, 200, 50));
		p.present(frame, W, 0, 0, W, H, r);
		for (int cy = 0; cy < 16; ++cy)
			for (int cx = 0; cx < 16; ++cx)
				TS_ASSERT_EQUALS(pixelAt(p.buffer(), 16 + cx, 16 + cy), expectedBlend(pal, 200, 50, cov[cy * 16 + cx]));
		// outside the cell: the plain display
		TS_ASSERT_EQUALS(pixelAt(p.buffer(), 15, 16), colorOf(pal, frame[16 * W + 15]));
		TS_ASSERT_EQUALS(pixelAt(p.buffer(), 32, 31), colorOf(pal, frame[31 * W + 32]));
	}

	// coverage 0 is the background colour, 255 the text colour, exactly: a 1 bpp face looks the same as the CLUT8 stencil converted
	void test_hardCoverageEqualsTheStencilConverted() {
		byte pal[256 * 3], frame[W * H], cov[256], stencil[W * H];
		palette2(pal, 0);
		frameOf(frame);
		for (int i = 0; i < 256; ++i)
			cov[i] = ((i * 5 + (i >> 4)) & 3) ? 255 : 0;
		memcpy(stencil, frame, sizeof(frame));
		for (int cy = 0; cy < 16; ++cy)
			for (int cx = 0; cx < 16; ++cx)
				stencil[(16 + cy) * W + 32 + cx] = cov[cy * 16 + cx] ? 200 : 50;
		Agi::RgbPresenter withCells, plain;
		TS_ASSERT(withCells.create(W, H, formats(0)));
		TS_ASSERT(plain.create(W, H, formats(0)));
		Recorder r;
		withCells.setPalette(pal, frame, W, r);
		plain.setPalette(pal, stencil, W, r);
		TS_ASSERT(withCells.storeCell(32, 16, cov, 200, 50));
		withCells.present(stencil, W, 0, 0, W, H, r); // the display holds the stencil, the cell recomposes over it
		plain.present(stencil, W, 0, 0, W, H, r);
		TS_ASSERT_EQUALS(memcmp(withCells.buffer().data(), plain.buffer().data(), W * H * 2), 0);
	}

	// only the part of a cell inside the presented rectangle is composed; the rest of the buffer is not touched
	void test_aPartialRectComposesItsPartOfTheCell() {
		byte pal[256 * 3], frame[W * H], cov[256];
		palette2(pal, 0);
		frameOf(frame);
		coverageOf(cov, 2);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, formats(0)));
		Recorder r;
		p.setPalette(pal, frame, W, r);
		TS_ASSERT(p.storeCell(0, 0, cov, 7, 9));
		p.present(frame, W, 4, 3, 6, 5, r);
		TS_ASSERT_EQUALS(pixelAt(p.buffer(), 5, 4), expectedBlend(pal, 7, 9, cov[4 * 16 + 5]));
		TS_ASSERT_EQUALS(pixelAt(p.buffer(), 9, 7), expectedBlend(pal, 7, 9, cov[7 * 16 + 9]));
		TS_ASSERT_EQUALS(pixelAt(p.buffer(), 10, 4), colorOf(pal, frame[4 * W + 10])); // outside the rectangle: not composed
		TS_ASSERT_EQUALS(pixelAt(p.buffer(), 3, 4), colorOf(pal, frame[4 * W + 3]));
	}

	// an invalidated cell is gone: the display shows (A3), neighbours stay; a rect that only touches the cell's edge leaves it
	void test_invalidateDropsExactlyTheCellsItTouches() {
		byte pal[256 * 3], frame[W * H], cov[256];
		palette2(pal, 0);
		frameOf(frame);
		coverageOf(cov, 2);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, formats(0)));
		Recorder r;
		p.setPalette(pal, frame, W, r);
		TS_ASSERT(p.storeCell(0, 0, cov, 7, 9));
		TS_ASSERT(p.storeCell(16, 0, cov, 7, 9));
		TS_ASSERT(p.storeCell(0, 16, cov, 7, 9));
		TS_ASSERT_EQUALS(p.cellCount(), 3u);
		p.invalidate(16, 0, 0, 5);   // empty: nothing
		p.invalidate(32, 0, 8, 8);   // right of both
		p.invalidate(0, 16, 16, 0);  // empty
		TS_ASSERT_EQUALS(p.cellCount(), 3u);
		p.invalidate(15, 15, 2, 2);  // the corner pixels of four cells (the 4th is not stored)
		TS_ASSERT_EQUALS(p.cellCount(), 0u);
		TS_ASSERT(p.storeCell(0, 0, cov, 7, 9));
		TS_ASSERT(p.storeCell(16, 0, cov, 7, 9));
		p.invalidate(16, 0, 1, 1);
		TS_ASSERT_EQUALS(p.cellCount(), 1u);
		p.present(frame, W, 0, 0, 32, 16, r);
		TS_ASSERT_EQUALS(pixelAt(p.buffer(), 20, 5), colorOf(pal, frame[5 * W + 20])); // the display, not the cell
		TS_ASSERT_EQUALS(pixelAt(p.buffer(), 4, 5), expectedBlend(pal, 7, 9, cov[5 * 16 + 4]));
		p.invalidate(0, 0, 1, 1);
		TS_ASSERT_EQUALS(p.cellCount(), 0u);
	}

	// a rect that ends exactly on a cell boundary does not touch the next cell (right or below)
	void test_invalidateAtTheCellBoundary() {
		byte cov[256];
		coverageOf(cov, 1);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, formats(0)));
		for (int y = 0; y < 32; y += 16)
			for (int x = 0; x < 32; x += 16)
				TS_ASSERT(p.storeCell(x, y, cov, 1, 2));
		p.invalidate(0, 0, 16, 16);
		TS_ASSERT_EQUALS(p.cellCount(), 3u);
		TS_ASSERT(p.storeCell(0, 0, cov, 1, 2));
		p.invalidate(16, 16, 16, 16);
		TS_ASSERT_EQUALS(p.cellCount(), 3u);
		p.invalidate(0, 0, 32, 16); // the top row only
		TS_ASSERT_EQUALS(p.cellCount(), 1u);
	}

	void test_invalidateAllAndClip() {
		byte cov[256];
		coverageOf(cov, 1);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, formats(0)));
		for (int x = 0; x < W; x += 16)
			TS_ASSERT(p.storeCell(x, 0, cov, 1, 2));
		TS_ASSERT_EQUALS(p.cellCount(), 4u);
		p.invalidate(-50, -50, 40, 40); // outside, left of the screen: nothing
		p.invalidate(W + 3, 0, 20, 20);
		TS_ASSERT_EQUALS(p.cellCount(), 4u);
		p.invalidate(-3, -3, 10, 10);   // reaches into the first cell
		TS_ASSERT_EQUALS(p.cellCount(), 3u);
		p.invalidateAll();
		TS_ASSERT_EQUALS(p.cellCount(), 0u);
	}

	// a cell not on the 16 grid (a SystemUI string) is not kept (the stencil shows) and drops the cells it overlaps; so does one off screen
	void test_unalignedCellsAreRefusedAndInvalidate() {
		byte cov[256];
		coverageOf(cov, 1);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, formats(0)));
		TS_ASSERT(p.storeCell(16, 16, cov, 1, 2));
		TS_ASSERT(!p.storeCell(20, 16, cov, 1, 2));
		TS_ASSERT_EQUALS(p.cellCount(), 0u); // the overlapped cell went
		TS_ASSERT(p.storeCell(0, 0, cov, 1, 2));
		TS_ASSERT(!p.storeCell(0, 4, cov, 1, 2));
		TS_ASSERT_EQUALS(p.cellCount(), 0u);
		TS_ASSERT(!p.storeCell(W, 0, cov, 1, 2));
		TS_ASSERT(!p.storeCell(-16, 0, cov, 1, 2));
		TS_ASSERT_EQUALS(p.cellCount(), 0u);
		// storing over a cell replaces it
		TS_ASSERT(p.storeCell(0, 0, cov, 1, 2));
		TS_ASSERT(p.storeCell(0, 0, cov, 3, 4));
		TS_ASSERT_EQUALS(p.cellCount(), 1u);
	}

	// the cell keeps palette INDICES: a palette switch recolours it with the display (text screen / AGIPAL)
	void test_cellsFollowThePalette() {
		byte gfx[256 * 3], text[256 * 3], frame[W * H], cov[256];
		palette2(gfx, 0);
		palette2(text, 9);
		frameOf(frame);
		coverageOf(cov, 2);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, formats(0)));
		Recorder r;
		p.setPalette(gfx, frame, W, r);
		TS_ASSERT(p.storeCell(16, 16, cov, 200, 50));
		p.present(frame, W, 0, 0, W, H, r);
		p.setPalette(text, frame, W, r);
		TS_ASSERT_EQUALS(pixelAt(p.buffer(), 20, 20), expectedBlend(text, 200, 50, cov[4 * 16 + 4]));
	}

	void test_cellsOn32BitScreen() {
		byte pal[256 * 3], frame[W * H], cov[256];
		palette2(pal, 0);
		frameOf(frame);
		coverageOf(cov, 2);
		const Graphics::PixelFormat f = formats(2);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(W, H, f));
		Recorder r; // reads 2 bytes: only a call count is used
		p.setPalette(pal, frame, W, r);
		TS_ASSERT(p.storeCell(0, 0, cov, 200, 50));
		p.present(frame, W, 0, 0, W, H, r);
		const uint32 bg = f.RGBToColor(pal[50 * 3], pal[50 * 3 + 1], pal[50 * 3 + 2]);
		TS_ASSERT_EQUALS(pixelAt(p.buffer(), 3, 2),
		                 Graphics::TextCompose::blendPixel(f, bg, pal[200 * 3], pal[200 * 3 + 1], pal[200 * 3 + 2], cov[2 * 16 + 3]));
	}

	// the cell store is lazy: nothing is paid until a glyph is stored (RGB-only memory, 256 bytes a cell)
	void test_cellStoreMemoryIsPerStoredCell() {
		byte cov[256];
		coverageOf(cov, 2);
		Agi::RgbPresenter p;
		TS_ASSERT(p.create(640, 400, formats(0)));
		const uint32 empty = p.cellBytes();
		TS_ASSERT(empty < 8 * 1024); // the grid of pointers only
		for (int i = 0; i < 40; ++i)
			TS_ASSERT(p.storeCell(i * 16, 0, cov, 1, 2));
		TS_ASSERT(p.cellBytes() >= empty + 40 * 256);
		TS_ASSERT(p.cellBytes() <= empty + 40 * 300);
		p.invalidateAll();
		TS_ASSERT_EQUALS(p.cellCount(), 0u);
		TS_ASSERT_EQUALS(p.cellBytes(), empty); // dropped cells are freed (a full text screen is 1000 of them)
	}

	// invert (XOR) swaps fg and bg = coverage 255 - c; the greyed menu forces the pattern pixels to the text colour; the stencil is c' >= 128
	void test_effectiveCoverageRules() {
		byte cov[256], eff[256];
		coverageOf(cov, 2);
		Agi::CoverageCells::effective(cov, 0, 0, eff);
		TS_ASSERT_EQUALS(memcmp(cov, eff, 256), 0);
		Agi::CoverageCells::effective(cov, 0xFF, 0, eff);
		for (int i = 0; i < 256; ++i)
			TS_ASSERT_EQUALS(eff[i], (byte)(255 - cov[i]));
		for (int to = 0; to < 2; ++to) {
			const byte transformOR = to ? 0x55 : 0xAA;
			Agi::CoverageCells::effective(cov, 0, transformOR, eff);
			for (int cy = 0; cy < 16; ++cy) {
				const byte pattern = ((cy >> 1) & 1) ? (byte)(transformOR ^ 0xFF) : transformOR;
				for (int cx = 0; cx < 16; ++cx) {
					const bool forced = (pattern & (0x80 >> ((cx >> 1) & 7))) != 0;
					TS_ASSERT_EQUALS(eff[cy * 16 + cx], forced ? 255 : cov[cy * 16 + cx]);
				}
			}
		}
		// both: XOR first, then OR (the order the stencil path has)
		Agi::CoverageCells::effective(cov, 0xFF, 0x55, eff);
		TS_ASSERT_EQUALS(eff[0], (byte)(0x80 & 0x55 /* column 0 */ ? 255 : 255 - cov[0]));
	}

	// the stencil written into the CLUT8 display is the old rule: on = (coverage >= 128), inverted, or forced by the grey pattern
	void test_stencilFromEffectiveCoverageIsTheOldRule() {
		byte cov[256], eff[256];
		coverageOf(cov, 2);
		const byte xors[2] = { 0, 0xFF };
		const byte ors[3] = { 0, 0x55, 0xAA };
		for (int xi = 0; xi < 2; ++xi)
			for (int oi = 0; oi < 3; ++oi) {
				Agi::CoverageCells::effective(cov, xors[xi], ors[oi], eff);
				for (int cy = 0; cy < 16; ++cy) {
					const byte orPattern = ors[oi] ? (((cy >> 1) & 1) ? (byte)(ors[oi] ^ 0xFF) : ors[oi]) : 0;
					for (int cx = 0; cx < 16; ++cx) {
						bool on = cov[cy * 16 + cx] >= 128;
						if (xors[xi])
							on = !on;
						if (orPattern & (0x80 >> ((cx >> 1) & 7)))
							on = true;
						TS_ASSERT_EQUALS(eff[cy * 16 + cx] >= 128, on);
					}
				}
			}
	}
};
