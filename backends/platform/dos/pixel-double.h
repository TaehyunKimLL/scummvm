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

#ifndef BACKENDS_PLATFORM_DOS_PIXEL_DOUBLE_H
#define BACKENDS_PLATFORM_DOS_PIXEL_DOUBLE_H

#include "common/rect.h"
#include "common/scummsys.h"

namespace DOS {

/**
 * Pixel-double fallback: a w x h picture shown on a 2w x 2h mode with every
 * pixel written as a 2x2 block (320x240 on 640x480). A logical rect maps to
 * the physical rect with all four edges doubled.
 */
inline Common::Rect doubleRect(const Common::Rect &r) {
	return Common::Rect(r.left * 2, r.top * 2, r.right * 2, r.bottom * 2);
}

/**
 * One source row of @p count pixels of @p bpp bytes (1, 2 or 4) written
 * doubled to @p dst (2 * count pixels). Little-endian, whole words per
 * step: 4 source bytes at 1 bpp, 2 pixels at 2 bpp, 1 pixel at 4 bpp.
 * memcpy() of a word is a plain mov; no alignment is assumed.
 */
inline void doubleRowPixels(byte *dst, const byte *src, int count, int bpp) {
	switch (bpp) {
	case 1: {
		int x = 0;
		for (; x + 4 <= count; x += 4) {
			uint32 v;
			memcpy(&v, src + x, 4);
			const uint32 a = v & 0xFF, b = (v >> 8) & 0xFF, c = (v >> 16) & 0xFF, d = v >> 24;
			const uint32 lo = a | (a << 8) | (b << 16) | (b << 24);
			const uint32 hi = c | (c << 8) | (d << 16) | (d << 24);
			memcpy(dst + x * 2, &lo, 4);
			memcpy(dst + x * 2 + 4, &hi, 4);
		}
		for (; x < count; ++x) {
			dst[x * 2] = src[x];
			dst[x * 2 + 1] = src[x];
		}
		break;
	}
	case 2:
		for (int x = 0; x < count; ++x) {
			uint16 p;
			memcpy(&p, src + x * 2, 2);
			const uint32 v = (uint32)p | ((uint32)p << 16);
			memcpy(dst + x * 4, &v, 4);
		}
		break;
	default:
		for (int x = 0; x < count; ++x) {
			uint32 p;
			memcpy(&p, src + x * 4, 4);
			memcpy(dst + x * 8, &p, 4);
			memcpy(dst + x * 8 + 4, &p, 4);
		}
		break;
	}
}

/**
 * Write the pixels of @p r (logical coordinates) of a @p srcPitch frame to
 * the 2x2 blocks of @p dst, a @p dstPitch surface of 2w x 2h. @p src points
 * at the frame pixel that lands at the top left of @p r (so a shake can
 * offset it). Each source row is doubled across once and the result copied
 * to the row below.
 */
inline void copyDoubled(byte *dst, int dstPitch, const byte *src, int srcPitch, int bpp, const Common::Rect &r) {
	const int width = r.width();
	const int bytes = width * bpp * 2;
	for (int y = 0; y < r.height(); ++y) {
		byte *d = dst + (r.top + y) * 2 * dstPitch + r.left * 2 * bpp;
		doubleRowPixels(d, src + y * srcPitch, width, bpp);
		memcpy(d + dstPitch, d, bytes);
	}
}

/** The pixels of a w x h image of @p bpp bytes doubled into @p dst (2w x 2h, tightly packed). */
inline void doubleImage(byte *dst, const byte *src, int w, int h, int bpp) {
	copyDoubled(dst, w * 2 * bpp, src, w * bpp, bpp, Common::Rect(w, h));
}

} // End of namespace DOS

#endif
