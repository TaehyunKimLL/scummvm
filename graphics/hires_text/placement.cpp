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

#include "graphics/hires_text/placement.h"

#include "common/algorithm.h"
#include "common/util.h"

#include "graphics/hires_text/svfchain.h"

namespace Graphics {

namespace HiResPlacement {

const char *const kBaselineProbes = "HIEXZ0";

bool chainFactor(int size, int tallest, int multiplier, uint &num, uint &den) {
	const int m = MAX(1, multiplier);
	num = m;
	den = 1;
	if (tallest <= 0)
		return true;
	const int want = (size > 0 ? size : tallest) * m;
	const int g = Common::gcd(want, tallest);
	const int n = want / g, d = tallest / g;
	if (n < 1 || n > 16 || d < 1 || d > 16)
		return false;
	num = n;
	den = d;
	return true;
}

void scaledBox(const Common::Array<FaceBox> &faces, uint num, uint den, int &line, int &width) {
	int ascent = 0, descent = 0;
	width = 0;
	for (uint i = 0; i < faces.size(); ++i) {
		const int a = SvfChain::scaleLength(faces[i].ascent, num, den);
		ascent = MAX(ascent, a);
		descent = MAX(descent, SvfChain::scaleDimension(faces[i].height, num, den) - a);
		width = MAX(width, SvfChain::scaleDimension(faces[i].width, num, den));
	}
	line = ascent + descent;
}

bool needsFit(const Common::Array<FaceBox> &faces, uint num, uint den, int maxLine, int maxWidth, HiResAlign align) {
	int line, width, ascent = 0;
	scaledBox(faces, num, den, line, width);
	for (uint i = 0; i < faces.size(); ++i)
		ascent = MAX(ascent, SvfChain::scaleLength(faces[i].ascent, num, den));
	// align=game / align=font pin the baseline: keepInside() cannot move a line that is taller than the cell, so the whole
	// line must fit. align=cell centres the line and the engines always cut its descent: the ascent rule.
	const int body = align == kHiResAlignCell ? ascent : line;
	return body > maxLine || (maxWidth > 0 && width > maxWidth);
}

bool fitFactor(const Common::Array<FaceBox> &faces, int maxLine, int maxWidth, uint &num, uint &den) {
	int line, width;
	scaledBox(faces, num, den, line, width);
	if (line <= maxLine && (maxWidth <= 0 || width <= maxWidth))
		return false;
	uint bestNum = 1, bestDen = 16;
	for (uint q = 1; q <= 16; ++q) {
		for (uint p = 1; p <= 16; ++p) {
			// p/q not above num/den, and above the best so far
			if (p * den > num * q || p * bestDen <= bestNum * q)
				continue;
			scaledBox(faces, p, q, line, width);
			if (line <= maxLine && (maxWidth <= 0 || width <= maxWidth)) {
				bestNum = p;
				bestDen = q;
			}
		}
	}
	const uint g = Common::gcd(bestNum, bestDen);
	num = bestNum / g;
	den = bestDen / g;
	return true;
}

int baseline(HiResAlign align, int top, int cellHeight, int ascent, int descent, int gameBaseline) {
	if (align == kHiResAlignFont)
		return top + ascent;
	if (align == kHiResAlignGame && gameBaseline >= 0)
		return top + gameBaseline;
	return top + (cellHeight - (ascent + descent)) / 2 + ascent;
}

int keepInside(int baseline, int top, int cellHeight, int ascent, int descent) {
	if (ascent + descent > cellHeight)
		return baseline;
	return CLIP(baseline, top + ascent, top + cellHeight - descent);
}

int gameBaseline(const int *inkBottoms, int count) {
	int best = -1, bestCount = 0;
	for (int i = 0; i < count; ++i) {
		if (inkBottoms[i] <= 0)
			continue;
		int n = 0;
		for (int j = 0; j < count; ++j)
			n += inkBottoms[j] == inkBottoms[i];
		if (n > bestCount || (n == bestCount && inkBottoms[i] < best)) {
			best = inkBottoms[i];
			bestCount = n;
		}
	}
	return best;
}

int bitmapInkBottom(const byte *rows, int width, int height, int pitch) {
	for (int y = height - 1; y >= 0; --y)
		for (int x = 0; x < width; ++x)
			if (rows[y * pitch + x / 8] & (0x80 >> (x & 7)))
				return y + 1;
	return -1;
}

} // End of namespace HiResPlacement

} // End of namespace Graphics
