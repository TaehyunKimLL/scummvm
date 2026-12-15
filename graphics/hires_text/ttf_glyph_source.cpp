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

#include "graphics/hires_text/ttf_glyph_source.h"

#include "graphics/hires_text/ttfface.h"
#include "graphics/hires_text/unicode_props.h"

namespace Graphics {

TtfGlyphSource::TtfGlyphSource(TtfSizedFace *face, int missingAdvance) : _face(face), _missing(missingAdvance) {
}

bool TtfGlyphSource::has(uint32 cp) const {
	return false;
}

int TtfGlyphSource::getAscent() const {
	return 0;
}

int TtfGlyphSource::getDescent() const {
	return 0;
}

int TtfGlyphSource::getCellHeight() const {
	return 0;
}

int TtfGlyphSource::getMaxCellWidth() const {
	return 0;
}

int TtfGlyphSource::getAdvance(uint32 cp) const {
	return 0;
}

void TtfGlyphSource::drawCoverage(uint32 cp, int x, int yBaseline, int w, int h, SvfChain::PlotFunc plot, void *ctx,
                                  const Common::Rect *clip) const {
}

} // End of namespace Graphics
