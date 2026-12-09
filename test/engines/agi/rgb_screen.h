#include <cxxtest/TestSuite.h>

#include "common/list.h"
#include "graphics/pixelformat.h"
#include "graphics/hires_text/hires_options.h"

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
};
