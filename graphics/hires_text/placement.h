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

#ifndef GRAPHICS_HIRES_TEXT_PLACEMENT_H
#define GRAPHICS_HIRES_TEXT_PLACEMENT_H

#include "common/array.h"
#include "common/types.h"

#include "graphics/hires_text/font_map.h"

namespace Graphics {

/**
 * The arithmetic of the map keys cell=, align=, size= and scale= (docs/korean/plans/P8-map-keys.md), pure: what a face
 * chain is scaled by and where its baseline goes in an engine's cell. Pixels are plane (hi-res) pixels unless said.
 */
namespace HiResPlacement {

/** One face's box before scaling: ascent, cell height and cell width in its own pixels. */
struct FaceBox {
	FaceBox() : ascent(0), height(0), width(0) {}
	FaceBox(int a, int h, int w) : ascent(a), height(h), width(w) {}
	int ascent;
	int height;
	int width;
};

/**
 * The chain factor num/den (each 1..16, reduced) for size= @p size (text px of the tallest cell; 0: the tallest cell's
 * own) at @p multiplier plane px per text px (scale=: 1 at scale 2, 2 at scale 1). False when the exact factor does not
 * reduce to 1..16 (num/den is then 1/1 times the multiplier, or 1/1).
 */
bool chainFactor(int size, int tallest, int multiplier, uint &num, uint &den);

/** The line (ascent + descent) and the widest cell of @p faces at num/den, as SvfChain measures them. */
void scaledBox(const Common::Array<FaceBox> &faces, uint num, uint den, int &line, int &width);

/**
 * cell=glyph where the engine's cell cannot grow: whether the chain at num/den must be fitted. With align=cell: its ascent (the
 * body of the glyphs, all of a Hangul syllable) is taller than @p maxLine, or (when @p maxWidth > 0) its widest cell is wider
 * than @p maxWidth; a chain that only overhangs the cell with its descent keeps its size: the engines always drew it so (the
 * shipped SCUMM maps have faces one or two rows taller than the charset's cell), and only descender rows are lost. With
 * align=game and align=font (the baseline is pinned, keepInside() cannot move a line taller than the cell): the whole line
 * (ascent + descent) is taller than @p maxLine, or too wide.
 */
bool needsFit(const Common::Array<FaceBox> &faces, uint num, uint den, int maxLine, int maxWidth, HiResAlign align);

/**
 * cell=glyph where the engine's cell cannot grow: the largest factor p/q (1..16) not above @p num/@p den with which the
 * chain's line fits @p maxLine and (when @p maxWidth > 0) its widest cell fits @p maxWidth. False, and num/den unchanged,
 * when the chain fits already; when no factor fits, the smallest (1/16).
 */
bool fitFactor(const Common::Array<FaceBox> &faces, int maxLine, int maxWidth, uint &num, uint &den);

/**
 * align=: the baseline row of a face line (@p ascent, @p descent) in a cell of @p cellHeight rows starting at @p top.
 * cell: centred, (cellHeight - line) / 2 rounded toward zero, + ascent; font: top + ascent; game: top + @p gameBaseline
 * (the game font's baseline below the cell top), or as cell when it is unknown (negative). shift= is not included.
 */
int baseline(HiResAlign align, int top, int cellHeight, int ascent, int descent, int gameBaseline);

/**
 * cell=glyph where the cell cannot grow (AGI, SCUMM): @p baseline moved, as little as possible, so that the face line
 * (@p ascent, @p descent) lies inside the cell of @p cellHeight rows from @p top; a line taller than the cell is left
 * where it is (it was fitted already, or cell=game cuts it).
 */
int keepInside(int baseline, int top, int cellHeight, int ascent, int descent);

/**
 * The game font's baseline in its own pixels: the row under the lowest ink of the probe characters (H I E X Z 0), the
 * most common such row (the smaller on a tie); @p inkBottoms holds one value per probe, <= 0 for no glyph or no ink.
 * -1 when none has ink.
 */
int gameBaseline(const int *inkBottoms, int count);
/**
 * The row under the lowest ink of a 1 bpp glyph of @p width x @p height, rows of @p pitch bytes, most significant bit
 * leftmost (SCI font resources, AGI's 8x8 font); bits past the width are not ink. -1 without ink.
 */
int bitmapInkBottom(const byte *rows, int width, int height, int pitch);
/** The probe characters of gameBaseline(), NUL-terminated. */
extern const char *const kBaselineProbes;

} // End of namespace HiResPlacement

} // End of namespace Graphics

#endif
