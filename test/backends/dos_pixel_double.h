#include <cxxtest/TestSuite.h>
#include "common/array.h"
#include "backends/platform/dos/pixel-double.h"

class DosPixelDoubleTestSuite : public CxxTest::TestSuite {
	static void reference(byte *dst, int dstPitch, const byte *src, int srcPitch, int bpp, int w, int h) {
		for (int y = 0; y < h * 2; ++y)
			for (int x = 0; x < w * 2; ++x)
				memcpy(dst + y * dstPitch + x * bpp, src + (y / 2) * srcPitch + (x / 2) * bpp, bpp);
	}

	void checkImage(int bpp, int w, int h) {
		Common::Array<byte> src(w * h * bpp), got(w * h * 4 * bpp), want(w * h * 4 * bpp);
		for (uint i = 0; i < src.size(); ++i)
			src[i] = (byte)(i * 7 + 3);
		DOS::doubleImage(&got[0], &src[0], w, h, bpp);
		reference(&want[0], w * 2 * bpp, &src[0], w * bpp, bpp, w, h);
		for (uint i = 0; i < got.size(); ++i)
			TS_ASSERT_EQUALS(got[i], want[i]);
	}

public:
	void test_every_depth_and_odd_widths() {
		for (int bpp = 1; bpp <= 4; bpp *= 2)
			for (int w = 1; w <= 11; ++w)
				checkImage(bpp, w, 3);
		checkImage(1, 320, 4);
		checkImage(2, 320, 4);
	}

	void test_sub_rect_into_larger_surface_touches_only_its_blocks() {
		// 8x6 frame at 2 bpp -> 16x12 window; rect (2,1)-(5,4) only.
		const int bpp = 2, W = 8, H = 6;
		Common::Array<byte> src(W * H * bpp), dst(W * H * 4 * bpp, 0xEE);
		for (uint i = 0; i < src.size(); ++i)
			src[i] = (byte)(i + 1);
		const Common::Rect r(2, 1, 5, 4);
		DOS::copyDoubled(&dst[0], W * 2 * bpp, &src[2 * bpp + 1 * W * bpp], W * bpp, bpp, r);
		for (int y = 0; y < H * 2; ++y)
			for (int x = 0; x < W * 2; ++x) {
				const bool inside = DOS::doubleRect(r).contains(x, y);
				const byte *d = &dst[y * W * 2 * bpp + x * bpp];
				if (inside) {
					TS_ASSERT_EQUALS(0, memcmp(d, &src[(y / 2) * W * bpp + (x / 2) * bpp], bpp));
				} else {
					TS_ASSERT_EQUALS(d[0], 0xEE);
				}
			}
	}

	void test_double_rect() {
		TS_ASSERT_EQUALS(DOS::doubleRect(Common::Rect(1, 2, 5, 9)), Common::Rect(2, 4, 10, 18));
	}
};
