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
	return _face->has(cp);
}

int TtfGlyphSource::getAscent() const {
	return _face->getAscent();
}

int TtfGlyphSource::getDescent() const {
	return _face->getDescent();
}

int TtfGlyphSource::getCellHeight() const {
	return _face->getCellHeight();
}

int TtfGlyphSource::getMaxCellWidth() const {
	return _face->getMaxCellWidth();
}

int TtfGlyphSource::getAdvance(uint32 cp) const {
	if (Unicode::isCombining(cp))
		return 0;	// a mark does not advance the pen, as the SVF renderer's
	if (!_face->has(cp))
		return _missing;	// glyph 0 (.notdef) and a code point outside the cmap: never loaded
	const int adv = _face->getAdvance(cp);
	// A glyph that failed to load advances like one the face lacks (rev 7): the failure shows on the first ask.
	return _face->advanceFailed(cp) ? _missing : adv;
}

void TtfGlyphSource::drawCoverage(uint32 cp, int x, int yBaseline, int w, int h, SvfChain::PlotFunc plot, void *ctx,
                                  const Common::Rect *clip) const {
	_face->draw(cp, x, yBaseline, w, h, plot, ctx, clip);
}

} // End of namespace Graphics
