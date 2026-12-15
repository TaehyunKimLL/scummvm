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

#include "graphics/hires_text/ttf_ascent.h"

#include "common/util.h"

namespace Graphics {

int hiResChooseAscentFrom(int ascent, int descent, int inkTop, int inkBottom, int cellH, bool latin, bool hasHangulBox,
                          int hangulTop, int hangulBottom) {
	// mkfont.py:466-482, line by line. All the operands of the divisions are non-negative, so C's truncation is Python's floor.
	if (ascent + descent <= cellH)
		return ascent;
	if (!latin && hasHangulBox && hangulBottom > hangulTop) {
		const int top = MIN(inkTop, hangulTop), bottom = MAX(inkBottom, hangulBottom);
		if (bottom - top <= cellH)
			return -top + (cellH - (bottom - top)) / 2;
		const int hangulH = hangulBottom - hangulTop;
		if (hangulH <= cellH)
			return -hangulTop + (cellH - hangulH) / 2;
		return MAX(1, MIN(cellH, -hangulTop));
	}
	const int inkH = inkBottom - inkTop;
	if (inkH > 0 && inkH <= cellH)
		return -inkTop + (cellH - inkH) / 2;
	if (latin && inkH > 0)
		return MAX(1, MIN(cellH, -inkTop));
	return MAX(1, cellH - descent);
}

} // End of namespace Graphics
