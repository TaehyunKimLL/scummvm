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

#ifndef GRAPHICS_HIRES_TEXT_TTF_ASCENT_H
#define GRAPHICS_HIRES_TEXT_TTF_ASCENT_H

#include "common/types.h"

namespace Graphics {

/**
 * The distance from the top of a cell to the baseline, chosen the way mkfont.py chooses it without --ascent: a port of
 * choose_ascent_from() of svf-fonts-open 0a7f037 (tools/mkfont.py:445-482), so that a TrueType face drawn at the size an SVF
 * face was baked at stands on the same baseline. Pure; every build.
 *
 * @param ascent,descent  the font's line above and below the baseline in px, both positive (Pillow's getmetrics())
 * @param inkTop,inkBottom the ink box of the probe string from the baseline, top negative, bottom one past the last row
 * @param cellH           the cell height in px
 * @param latin           a Latin-only set: the Hangul rule is not used and the capital top goes to the cell top
 * @param hasHangulBox    the Hangul box exists (the face draws PROBE_HANGUL); @p hangulTop/@p hangulBottom are only read then,
 *                        and only an box with hangulBottom > hangulTop counts, as in mkfont
 * @return the ascent, 1..cellH except when the font's own line fits the cell (then the font's ascent)
 */
int hiResChooseAscentFrom(int ascent, int descent, int inkTop, int inkBottom, int cellH, bool latin, bool hasHangulBox,
                          int hangulTop, int hangulBottom);

} // End of namespace Graphics

#endif
