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

#ifndef GRAPHICS_HIRES_TEXT_TTF_GLYPH_SOURCE_H
#define GRAPHICS_HIRES_TEXT_TTF_GLYPH_SOURCE_H

#include "graphics/hires_text/glyph_source.h"

namespace Graphics {

class TtfSizedFace;

/**
 * One TrueType/OpenType face at one size as a source of the hi-res text (docs/korean/plans/P10-truetype-opentype.md, 3.1):
 * a thin view on a TtfSizedFace the face cache owns (and outlives it).
 *
 * The source contract of glyph_source.h holds for every code point: getAdvance() answers any code point and returns
 * getMissingAdvance() for one the face has no glyph for (glyph index 0, .notdef, or not in the cmap); drawCoverage() draws nothing
 * for it and never loads or renders glyph 0. A combining mark advances 0 (what the SVF renderer does). The advance is the linear
 * advance rounded half to even (3.3), the same whatever the hinting. All coverage is 8 bit.
 */
class TtfGlyphSource : public HiResGlyphSource {
public:
	/** @p missingAdvance is what a code point the face lacks advances (0 in every shipped build, as an SVF face's). */
	explicit TtfGlyphSource(TtfSizedFace *face, int missingAdvance = 0);

	bool has(uint32 cp) const override;
	int getAscent() const override;
	int getDescent() const override;
	int getCellHeight() const override;
	int getMaxCellWidth() const override;
	int getAdvance(uint32 cp) const override;
	int getMissingAdvance() const override { return _missing; }
	bool isCoverage() const override { return true; }
	void drawCoverage(uint32 cp, int x, int yBaseline, int w, int h, SvfChain::PlotFunc plot, void *ctx,
	                  const Common::Rect *clip) const override;
	uint getFaceCount() const override { return 1; }
	uint getFaceBpp(uint face) const override { return 8; }
	int getFaceStatus(uint face) const override { return 0; }

	TtfSizedFace *getSizedFace() const { return _face; }

private:
	TtfSizedFace *_face;
	int _missing;
};

} // End of namespace Graphics

#endif
