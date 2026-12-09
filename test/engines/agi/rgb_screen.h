#include <cxxtest/TestSuite.h>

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
};
