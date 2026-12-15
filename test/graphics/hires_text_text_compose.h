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

#include "graphics/hires_text/text_compose.h"
#include "graphics/hires_text/text_plane.h"
#include "graphics/surface.h"

namespace {

// Index 0 navy, 1 yellow, 2 white.
const byte kComposePalette[256 * 3] = { 0, 0, 128, 255, 255, 0, 255, 255, 255 };

const Graphics::PixelFormat kComposeRgb565(2, 5, 6, 5, 0, 11, 5, 0, 0);
const Graphics::PixelFormat kComposeXrgb8888(4, 8, 8, 8, 0, 16, 8, 0, 0);

} // End of anonymous namespace

class HiResTextTextComposeTestSuite : public CxxTest::TestSuite {
public:
	void test_blend() {
		TS_ASSERT_EQUALS(Graphics::TextCompose::blend(0, 255, 170), 170);
		TS_ASSERT_EQUALS(Graphics::TextCompose::blend(128, 0, 170), 43);
		TS_ASSERT_EQUALS(Graphics::TextCompose::blend(10, 200, 0), 10);
		TS_ASSERT_EQUALS(Graphics::TextCompose::blend(10, 200, 255), 200);
	}

	void test_stamp() {
		byte dst[4] = { 9, 9, 9, 9 };
		const byte idx[4] = { 1, 2, 3, 4 };
		const byte cov[4] = { 0, 127, 128, 255 };
		Graphics::TextCompose::stampSpan(dst, idx, cov, 4);
		TS_ASSERT_EQUALS(dst[0], 9);
		TS_ASSERT_EQUALS(dst[1], 9);
		TS_ASSERT_EQUALS(dst[2], 3);
		TS_ASSERT_EQUALS(dst[3], 4);
	}

	// Yellow at 2 bpp levels over navy, read back from the screen.
	void test_composeRgb565() {
		uint16 dst[4];
		for (int i = 0; i < 4; ++i)
			dst[i] = (uint16)kComposeRgb565.RGBToColor(0, 0, 128);
		const byte idx[4] = { 1, 1, 1, 1 };
		const byte cov[4] = { 0, 85, 170, 255 };
		Graphics::TextCompose::composeSpan((byte *)dst, kComposeRgb565, idx, cov, 4, kComposePalette, Graphics::TextCompose::kBlend);
		TS_ASSERT_EQUALS(dst[0], 0x0010);
		TS_ASSERT_EQUALS(dst[1], 0x52AB);
		TS_ASSERT_EQUALS(dst[2], 0xAD45);
		TS_ASSERT_EQUALS(dst[3], 0xFFE0);
		Graphics::TextCompose::composeSpan((byte *)dst, kComposeRgb565, idx, cov, 4, kComposePalette, Graphics::TextCompose::kThreshold);
		TS_ASSERT_EQUALS(dst[1], 0x52AB);	// 85 < 128: untouched
		TS_ASSERT_EQUALS(dst[2], 0xFFE0);
	}

	// From the frame's own indices: the under colour is exact (navy is 128, not 132 read back from RGB565).
	void test_convertXrgb8888() {
		uint32 dst[4];
		const byte frame[4] = { 0, 0, 0, 2 };
		const byte idx[4] = { 1, 1, 1, 1 };
		const byte cov[4] = { 0, 85, 170, 255 };
		Graphics::TextCompose::convertSpan((byte *)dst, kComposeXrgb8888, frame, idx, cov, 4, kComposePalette, Graphics::TextCompose::kBlend);
		TS_ASSERT_EQUALS(dst[0], 0x000080u);
		TS_ASSERT_EQUALS(dst[1], 0x555555u);
		TS_ASSERT_EQUALS(dst[2], 0xAAAA2Bu);
		TS_ASSERT_EQUALS(dst[3], 0xFFFF00u);
		Graphics::TextCompose::convertSpan((byte *)dst, kComposeXrgb8888, frame, nullptr, nullptr, 4, kComposePalette, Graphics::TextCompose::kBlend);
		TS_ASSERT_EQUALS(dst[3], 0xFFFFFFu);
	}

	void test_compositeRectChecksPairing() {
		Graphics::TextPlane plane;
		plane.create(4, 2, 2);
		plane.plot(1, 1, 255, 1);
		Graphics::Surface s;
		s.create(8, 4, Graphics::PixelFormat::createFormatCLUT8());
		s.fillRect(Common::Rect(8, 4), 0);
		TS_ASSERT(!Graphics::TextCompose::compositeRect(plane, Common::Rect(8, 4), s, kComposePalette, Graphics::TextCompose::kBlend));
		TS_ASSERT(Graphics::TextCompose::compositeRect(plane, Common::Rect(8, 4), s, nullptr, Graphics::TextCompose::kStamp));
		TS_ASSERT_EQUALS(*(const byte *)s.getBasePtr(1, 1), 1);
		TS_ASSERT_EQUALS(*(const byte *)s.getBasePtr(2, 1), 0);
		s.free();
	}

	// T4 3.9 (rev: review S1/S2). composeRows() is what compositeRect() and the SCI driver's compositeText() both call; it
	// blends rows of 8-bit coverage directly and leaves packed 2 bpp planes (and MMX, and 4-byte formats) to the table.
	void test_hasFineCoverage() {
		Graphics::TextPlane plane;
		plane.create(8, 4, 1);
		TS_ASSERT(!plane.hasFineCoverage());
		plane.plot(1, 1, 170, 1);
		TS_ASSERT(!plane.hasFineCoverage());
		plane.plot(2, 1, 101, 1);
		TS_ASSERT(plane.hasFineCoverage());
	}

	void test_blendsDirectlyOnlyFor2ByteBlendOnFinePlanes() {
		Graphics::TextPlane packed, fine;
		packed.create(8, 2, 1);
		packed.plot(0, 0, 85, 1);
		fine.create(8, 2, 1);
		fine.plot(0, 0, 101, 1);
		TS_ASSERT(!packed.hasFineCoverage());
		TS_ASSERT(fine.hasFineCoverage());
		const bool mmx = Graphics::TextCompose::useMMX();
		TS_ASSERT_EQUALS(Graphics::TextCompose::blendsDirectly(fine, kComposeRgb565, Graphics::TextCompose::kBlend), !mmx);
		TS_ASSERT(!Graphics::TextCompose::blendsDirectly(packed, kComposeRgb565, Graphics::TextCompose::kBlend));
		TS_ASSERT(!Graphics::TextCompose::blendsDirectly(fine, kComposeRgb565, Graphics::TextCompose::kThreshold));
		TS_ASSERT(!Graphics::TextCompose::blendsDirectly(fine, kComposeXrgb8888, Graphics::TextCompose::kBlend));
	}

	// Every pixel of composeRows() against a per-channel formula written here (not blendPixel()), on 2-byte and 4-byte
	// formats, both plane kinds (packed: only 0/85/170/255, and the test asserts the plane really is packed), coverage 0 and
	// 255 between partial values, kBlend and kThreshold, a rectangle that is clipped to the plane, rows past the 256-pixel
	// chunk, and pixels outside the rectangle (untouched).
	void test_composeRowsEqualsAnIndependentReference() {
		const Graphics::PixelFormat formats[5] = { kComposeRgb565, Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0),
		                                           Graphics::PixelFormat(2, 4, 4, 4, 4, 8, 4, 0, 12), kComposeXrgb8888,
		                                           Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24) };
		const byte packedLevels[4] = { 0, 85, 170, 255 };
		const byte fineLevels[8] = { 1, 7, 127, 128, 200, 254, 255, 0 };
		const int W = 300, H = 4;
		byte pal[256 * 3];
		for (int i = 0; i < 256; ++i) {
			pal[i * 3] = (byte)(i * 37 + 11);
			pal[i * 3 + 1] = (byte)(i * 91 + 5);
			pal[i * 3 + 2] = (byte)(i * 53 + 201);
		}
		for (int f = 0; f < 5; ++f) {
			for (int fine = 0; fine < 2; ++fine) {
				for (int m = 0; m < 2; ++m) {
					const Graphics::TextCompose::Mode mode = m ? Graphics::TextCompose::kThreshold : Graphics::TextCompose::kBlend;
					Graphics::TextPlane plane;
					plane.create(W, H, 1);
					for (int y = 0; y < H; ++y)
						for (int x = 0; x < W; ++x) {
							const byte cov = fine ? (byte)(fineLevels[(x + y * 3) % 8] + (x % 5 == 0 ? 0 : (x * 11 + y) % 97)) : packedLevels[(x * 7 + y) % 4];
							if (cov)
								plane.plot(x, y, cov, (byte)((x * 5 + y) % 251));
						}
					TS_ASSERT_EQUALS(plane.hasFineCoverage(), fine == 1);
					Graphics::Surface s;
					s.create(W, H, formats[f]);
					const int bpp = formats[f].bytesPerPixel;
					for (int y = 0; y < H; ++y)
						for (int x = 0; x < W; ++x) {
							const uint32 bg = (uint32)(x * 2111 + y * 977 + x * y * 31);
							if (bpp == 2)
								*(uint16 *)s.getBasePtr(x, y) = (uint16)bg;
							else
								*(uint32 *)s.getBasePtr(x, y) = bg * 2654435761u;
						}
					Common::Array<uint32> before(W * H);
					for (int y = 0; y < H; ++y)
						for (int x = 0; x < W; ++x)
							before[y * W + x] = bpp == 2 ? *(uint16 *)s.getBasePtr(x, y) : *(uint32 *)s.getBasePtr(x, y);
					const Common::Rect rect(-6, 1, W + 50, H + 9);	// clipped to the plane: rows 1..3, all columns
					Graphics::TextCompose::composeRows(plane, rect, (byte *)s.getBasePtr(0, 0), s.pitch, 0, 0, formats[f],
					                                   pal, mode);
					const Graphics::PixelFormat &fm = formats[f];
					const byte loss[3] = { fm.rLoss, fm.gLoss, fm.bLoss }, shift[3] = { fm.rShift, fm.gShift, fm.bShift };
					const uint32 alpha = fm.aLoss < 8 ? (((1u << (8 - fm.aLoss)) - 1) << fm.aShift) : 0;
					for (int y = 0; y < H; ++y)
						for (int x = 0; x < W; ++x) {
							const uint32 bg = before[y * W + x];
							const byte cov = plane.getCoverage(x, y);
							const byte *fg = pal + 3 * ((x * 5 + y) % 251);
							uint32 want = bg;
							if (y >= 1 && cov) {
								uint32 solid = alpha;
								for (int c = 0; c < 3; ++c)
									solid |= (uint32)(fg[c] >> loss[c]) << shift[c];
								if (mode == Graphics::TextCompose::kThreshold)
									want = cov >= 128 ? solid : bg;
								else if (cov == 255)
									want = solid;
								else {
									want = alpha;
									for (int c = 0; c < 3; ++c) {
										const uint32 mask = (1u << (8 - loss[c])) - 1;
										const uint32 b0 = (bg >> shift[c]) & mask, f0 = fg[c] >> loss[c];
										const uint32 num = b0 * (255 - cov) + f0 * cov;
										want |= ((num + 127) / 255) << shift[c];
									}
								}
							}
							const uint32 got = bpp == 2 ? *(uint16 *)s.getBasePtr(x, y) : *(uint32 *)s.getBasePtr(x, y);
							if (got != (bpp == 2 ? (want & 0xFFFF) : want)) {
								TS_ASSERT_EQUALS(got, want);
								y = H;
								break;
							}
						}
					s.free();
				}
			}
		}
	}
};
