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

#include "graphics/hires_text/glyph_source.h"

#include "common/util.h"

#include "graphics/fonts/svffont.h"

namespace Graphics {

SvfRunSource::SvfRunSource(SvfChain *chain, DisposeAfterUse::Flag dispose) : _chain(chain), _dispose(dispose) {
}

SvfRunSource::~SvfRunSource() {
	if (_dispose == DisposeAfterUse::YES)
		delete _chain;
}

bool SvfRunSource::has(uint32 cp) const {
	return _chain->has(cp);
}

int SvfRunSource::getAscent() const {
	return _chain->getAscent();
}

int SvfRunSource::getDescent() const {
	return _chain->getDescent();
}

int SvfRunSource::getCellHeight() const {
	return _chain->getCellHeight();
}

int SvfRunSource::getMaxCellWidth() const {
	return _chain->getMaxCellWidth();
}

int SvfRunSource::getAdvance(uint32 cp) const {
	char utf8[4];
	const uint n = SvfFont::encodeUtf8(cp, utf8);
	return _chain->getWidth(utf8, n);
}

int SvfRunSource::getMissingAdvance() const {
	// What svf_measure_utf8 adds for a code point no face has (svf_draw.c pen_add of missing_advance).
	return SvfChain::scaleLength(_chain->raw()->missing_advance, _chain->getScaleNum(), _chain->getScaleDen());
}

bool SvfRunSource::isCoverage() const {
	for (uint i = 0; i < _chain->getFaceCount(); ++i)
		if (_chain->getFace(i)->getBpp() > 1)
			return true;
	return false;
}

void SvfRunSource::drawCoverage(uint32 cp, int x, int yBaseline, int w, int h, SvfChain::PlotFunc plot, void *ctx,
                                const Common::Rect *clip) const {
	char utf8[4];
	const uint n = SvfFont::encodeUtf8(cp, utf8);
	_chain->drawCoverage(utf8, n, x, yBaseline, w, h, plot, ctx, clip);
}

uint SvfRunSource::getFaceCount() const {
	return _chain->getFaceCount();
}

uint SvfRunSource::getFaceBpp(uint face) const {
	return _chain->getFace(face)->getBpp();
}

int SvfRunSource::getFaceStatus(uint face) const {
	return _chain->getFace(face)->getStatus();
}

HiResSourceChain::HiResSourceChain() {
}

HiResSourceChain::~HiResSourceChain() {
	for (uint i = 0; i < _sources.size(); ++i)
		if (_dispose[i] == DisposeAfterUse::YES)
			delete _sources[i];
}

void HiResSourceChain::addSource(HiResGlyphSource *source, DisposeAfterUse::Flag dispose) {
	_sources.push_back(source);
	_dispose.push_back(dispose);
}

const HiResGlyphSource *HiResSourceChain::sourceFor(uint32 cp) const {
	for (uint i = 0; i < _sources.size(); ++i)
		if (_sources[i]->has(cp))
			return _sources[i];
	return nullptr;
}

bool HiResSourceChain::has(uint32 cp) const {
	return sourceFor(cp) != nullptr;
}

int HiResSourceChain::getAdvance(uint32 cp) const {
	if (_sources.empty())
		return 0;
	if (_sources.size() == 1)	// no other source to try: no has() pass
		return _sources[0]->getAdvance(cp);
	const HiResGlyphSource *s = sourceFor(cp);
	return s ? s->getAdvance(cp) : _sources.back()->getMissingAdvance();
}

int HiResSourceChain::getAscent() const {
	int v = 0;
	for (uint i = 0; i < _sources.size(); ++i)
		v = MAX(v, _sources[i]->getAscent());
	return v;
}

int HiResSourceChain::getDescent() const {
	int v = 0;
	for (uint i = 0; i < _sources.size(); ++i)
		v = MAX(v, _sources[i]->getDescent());
	return v;
}

int HiResSourceChain::getCellHeight() const {
	int v = 0;
	for (uint i = 0; i < _sources.size(); ++i)
		v = MAX(v, _sources[i]->getCellHeight());
	return v;
}

int HiResSourceChain::getMaxCellWidth() const {
	int v = 0;
	for (uint i = 0; i < _sources.size(); ++i)
		v = MAX(v, _sources[i]->getMaxCellWidth());
	return v;
}

bool HiResSourceChain::isCoverage() const {
	for (uint i = 0; i < _sources.size(); ++i)
		if (_sources[i]->isCoverage())
			return true;
	return false;
}

void HiResSourceChain::drawCoverage(uint32 cp, int x, int yBaseline, int w, int h, SvfChain::PlotFunc plot, void *ctx,
                                    const Common::Rect *clip) const {
	if (_sources.size() == 1) {
		_sources[0]->drawCoverage(cp, x, yBaseline, w, h, plot, ctx, clip);
		return;
	}
	const HiResGlyphSource *s = sourceFor(cp);
	if (s)
		s->drawCoverage(cp, x, yBaseline, w, h, plot, ctx, clip);
}

uint HiResSourceChain::getFaceCount() const {
	uint n = 0;
	for (uint i = 0; i < _sources.size(); ++i)
		n += _sources[i]->getFaceCount();
	return n;
}

uint HiResSourceChain::getFaceBpp(uint face) const {
	for (uint i = 0; i < _sources.size(); ++i) {
		const uint n = _sources[i]->getFaceCount();
		if (face < n)
			return _sources[i]->getFaceBpp(face);
		face -= n;
	}
	return 0;
}

int HiResSourceChain::getFaceStatus(uint face) const {
	for (uint i = 0; i < _sources.size(); ++i) {
		const uint n = _sources[i]->getFaceCount();
		if (face < n)
			return _sources[i]->getFaceStatus(face);
		face -= n;
	}
	return 0;
}

} // End of namespace Graphics
