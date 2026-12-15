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

#include "graphics/hires_text/font_set.h"

#include "common/algorithm.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "common/util.h"

#include "graphics/hires_text/face_kind.h"
#include "graphics/hires_text/hires_files.h"
#include "graphics/hires_text/hires_options.h"
#include "graphics/hires_text/placement.h"
#include "graphics/hires_text/svfchain.h"
#include "graphics/hires_text/text_plane.h"
#include "graphics/hires_text/ttf_glyph_source.h"
#include "graphics/hires_text/ttfface.h"
#include "graphics/hires_text/unicode_props.h"

namespace Graphics {

HiResFaceCache::HiResFaceCache(HiResFiles &files, uint32 wholeLimit) : _files(files), _wholeLimit(wholeLimit), _ttfReported(0), _ttf(nullptr) {
}

HiResFaceCache::~HiResFaceCache() {
	for (Common::HashMap<Common::String, SvfFace *>::iterator it = _faces.begin(); it != _faces.end(); ++it)
		delete it->_value;
	delete _ttf;	// its sized faces, faces and library, in that order; the font sets are gone already
}

namespace {

// The kind of the file @p stream holds by its first bytes; the stream is back at its start.
HiResFaceKind peekKind(Common::SeekableReadStream *stream) {
	byte magic[4] = { 0, 0, 0, 0 };
	const uint32 n = stream->read(magic, 4);
	stream->seek(0, SEEK_SET);
	return hiResFaceKindOfMagic(magic, n);
}

} // End of anonymous namespace

void HiResFaceCache::takeTtfWarnings(Common::Array<Common::String> &out) {
	if (_ttf)
		_ttf->takeWarnings(out);
}

void HiResFaceCache::reportTtfWarnings() {
	if (!_ttf)
		return;
	Common::Array<Common::String> lines;
	_ttf->takeWarnings(lines);
	for (uint i = 0; i < lines.size(); ++i) {
		warning("Hi-res text: %s", lines[i].c_str());
		++_ttfReported;
	}
}

TtfLibrary *HiResFaceCache::getTtfLibrary() {
	if (!_ttf)
		_ttf = new TtfLibrary();
	return _ttf;
}

TtfFace *HiResFaceCache::getTtf(const HiResFaceRef &ref, HiResLoadMode mode, Common::Array<Common::String> &warnings) {
	if (!TtfLibrary::isBuilt())
		return nullptr;
	const Common::String key = ref.key();
	if (_ttfFaces.contains(key))
		return _ttfFaces[key];
	TtfFace *face = nullptr;
	const Common::Path path = _files.locate(ref);
	Common::SeekableReadStream *stream = path.empty() ? nullptr : _files.open(path);
	if (!stream) {
		warnings.push_back(Common::String::format("face %s (%s): not found", ref.name.c_str(), key.c_str()));
	} else {
		const HiResFaceKind kind = peekKind(stream);
		if (kind == kHiResFaceSvf) {
			delete stream;
			warnings.push_back(Common::String::format("face %s (%s): the file is an SVF face but its name has a font extension",
			                                          ref.name.c_str(), key.c_str()));
		} else if (kind == kHiResFaceUnknown) {
			// Only 0x00010000, "true", "OTTO" and "ttcf" are TrueType/OpenType: not WOFF, not Type 1 (FreeType opens it), not junk.
			delete stream;
			warnings.push_back(Common::String::format("face %s (%s): not an SVF v3 face or a TrueType/OpenType font", ref.name.c_str(),
			                                          key.c_str()));
		} else {
			Common::String error;
			face = getTtfLibrary()->openFace(stream, ref.name, ref.index, mode == kHiResLoadWhole, error);
			if (face)
				face->setFileName(ref.path.baseName());
			else
				warnings.push_back(Common::String::format("face %s (%s): %s", ref.name.c_str(), key.c_str(), error.c_str()));
		}
	}
	_ttfFaces[key] = face;
	return face;
}

SvfFace *HiResFaceCache::get(const HiResFaceRef &ref, HiResLoadMode mode, Common::Array<Common::String> &warnings) {
	const Common::String key = ref.key();
	if (_faces.contains(key))
		return _faces[key];
	SvfFace *face = nullptr;
	const Common::Path path = _files.locate(ref);
	Common::SeekableReadStream *stream = path.empty() ? nullptr : _files.open(path);
	if (!stream) {
		warnings.push_back(Common::String::format("face %s (%s): not found", ref.name.c_str(), key.c_str()));
	} else if (peekKind(stream) == kHiResFaceTtf) {
		delete stream;
		warnings.push_back(Common::String::format("face %s (%s): the file is TrueType/OpenType but its name has no font extension",
		                                          ref.name.c_str(), key.c_str()));
	} else {
		face = new SvfFace();
		bool ok;
		if (mode == kHiResLoadWhole) {
			ok = face->loadWhole(*stream, ref.name);
			delete stream;
		} else if (mode == kHiResLoadStream) {
			ok = face->loadStreamed(stream, DisposeAfterUse::YES, ref.name);
		} else {
			ok = face->load(stream, DisposeAfterUse::YES, ref.name, _wholeLimit);
		}
		if (!ok) {
			warnings.push_back(Common::String::format("face %s (%s): not an SVF v3 face (error %d)", ref.name.c_str(),
			                                          key.c_str(), (int)face->getError()));
			delete face;
			face = nullptr;
		} else if (face->getStatus()) {
			warnings.push_back(Common::String::format("face %s (%s): status 0x%x, some glyphs may not draw", ref.name.c_str(),
			                                          key.c_str(), face->getStatus()));
		}
	}
	_faces[key] = face;
	return face;
}

uint HiResFaceCache::probeBpp(const HiResFaceRef &ref) {
	const Common::Path path = _files.locate(ref);
	if (hiResHasFontExtension(ref.path.baseName()))
		return hiResTtfBuilt() && !path.empty() ? 8 : 0;	// TrueType (3.2): coverage where FreeType draws and the file is there
	Common::SeekableReadStream *stream = path.empty() ? nullptr : _files.open(path);
	if (!stream)
		return 0;
	SvfFace face;
	if (!face.loadStreamed(stream, DisposeAfterUse::YES, ref.name))
		return 0;
	return face.getBpp();
}

void HiResFaceCache::warm(SvfFace *face, const HiResFaceRef &ref, const HiResMap &map, Common::Array<Common::String> &warnings) {
	// [preload] lists the characters a game draws with a streamed face: reading their glyphs once at load fills the block
	// cache, so the first dialogue line does not seek the font file glyph by glyph (DESIGN 5.2, 8).
	if (!face || !face->isStreamed() || _warmed.contains(ref.key()) || !map.preloads.contains(ref.name))
		return;
	_warmed[ref.key()] = true;
	const HiResFaceRef &list = map.preloads[ref.name];
	const Common::Path path = _files.locate(list);
	Common::ScopedPtr<Common::SeekableReadStream> s(path.empty() ? nullptr : _files.open(path));
	if (!s) {
		warnings.push_back(Common::String::format("preload %s (%s): not found", list.name.c_str(), list.key().c_str()));
		return;
	}
	Common::Array<byte> cell(face->getCellBytes() * 2);	// a composed syllable of a streamed face reads pieces into the second half
	// Bounded: a list is a few KB of text; a newline-less or huge file must not be read whole into a string, and more
	// distinct characters than the block cache has slots would evict the first ones listed (the likeliest to be needed).
	enum { kMaxListBytes = 64 * 1024, kMaxWarmGlyphs = SvfFace::kDefaultSlots };
	Common::Array<byte> text(kMaxListBytes);
	const uint32 got = s->read(text.data(), kMaxListBytes);
	Common::Array<uint32> seen;
	uint32 i = 0;
	if (got >= 3 && text[0] == 0xEF && text[1] == 0xBB && text[2] == 0xBF)
		i = 3;	// a UTF-8 BOM
	bool comment = false, lineStart = true;
	for (const char *base = (const char *)text.data(); i < got && seen.size() < kMaxWarmGlyphs;) {
		const char c = base[i];
		if (c == '\n' || c == '\r') {
			comment = false;
			lineStart = true;
			++i;
			continue;
		}
		if (lineStart && c == '#')
			comment = true;
		lineStart = false;
		uint32 cp;
		bool invalid;
		const int len = decodeUtf8(base + i, base + got, cp, invalid);
		i += len;
		if (comment || invalid || Common::find(seen.begin(), seen.end(), cp) != seen.end() || !face->has(cp))
			continue;
		seen.push_back(cp);
		const svf_err err = svf_glyph(face->raw(), cp, cell.data(), cell.size());
		if (err == SVF_E_IO) {
			warnings.push_back(Common::String::format("preload %s: read error on face %s, warm-up stopped", list.name.c_str(),
			                                          ref.name.c_str()));
			return;
		}
	}
}

namespace {

/** round(v x num / den), half up, in integer arithmetic (3.4 item 3, step 5). */
int roundScaled(int v, uint num, uint den) {
	return (int)((2 * (uint)v * num + den) / (2 * den));
}

int clampSize(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

} // End of anonymous namespace

HiResFontSet::HiResFontSet() {
}

HiResFontSet::~HiResFontSet() {
	clearChains();
}

void HiResFontSet::clearChains() {
	for (uint i = 0; i < _chains.size(); ++i)
		delete _chains[i];
	_chains.clear();
	_original.clear();
}

void HiResFontSet::addChain(SvfChain *chain, bool original, DisposeAfterUse::Flag dispose) {
	HiResSourceChain *sources = new HiResSourceChain();
	// An empty run is never a source: getFaceCount() > 0 keeps meaning "this chain can draw".
	if (chain->getFaceCount())
		sources->addSource(new SvfRunSource(chain, dispose), DisposeAfterUse::YES);
	else if (dispose == DisposeAfterUse::YES)
		delete chain;
	addChain(sources, original);
}

void HiResFontSet::addChain(HiResSourceChain *chain, bool original) {
	_chains.push_back(chain);
	_original.push_back(original);
}

bool HiResFontSet::hasCoverage() const {
	for (uint i = 0; i < _chains.size(); ++i)
		if (_chains[i]->isCoverage())
			return true;
	return false;
}

bool HiResFontSet::build(const HiResIdPlan &plan, const HiResMap &map, HiResFaceCache &faces,
                         Common::Array<Common::String> &warnings, const HiResBuildParams &params) {
	clearChains();
	_notes.clear();
	_plan = plan;
	for (uint c = 0; c < plan.chains.size(); ++c) {
		// The faces in order: consecutive SVF faces are one run (one SvfChain), each TrueType face is a source of its own.
		struct Segment {
			Segment() : run(nullptr), ttf(nullptr), px0(0), h0(0), a0(0), hinting(kHiResHintNormal) {}
			SvfChain *run;
			TtfFace *ttf;
			Common::String name;	// the chain's name for the TrueType face (two names may share one file)
			int px0, h0, a0;	// [ttf] px/height/ascent resolved at the face's own size (3.4 item 3, steps 1-2)
			HiResHinting hinting;
		};
		Common::Array<Segment> segments;
		Common::Array<HiResPlacement::FaceBox> boxes;
		int tallest = 0;	// the tallest SVF cell
		for (uint f = 0; f < plan.chains[c].faces.size(); ++f) {
			const HiResFaceRef &ref = plan.chains[c].faces[f];
			if (hiResHasFontExtension(ref.path.baseName())) {
				if (!hiResTtfBuilt() || !params.ttfDraws) {
					// The safety net of 3.5: after the per-candidate pick a chain only loses TrueType faces when the map has a usable
					// alternative in the same chain.
					const Common::String note = hiResTtfBuilt() ?
						Common::String::format("font %d: face %s is TrueType (anti-aliased only); not used on this screen",
						                       plan.id, ref.name.c_str()) :
						Common::String::format("font %d: face %s is TrueType; this build has no FreeType", plan.id, ref.name.c_str());
					if (Common::find(_notes.begin(), _notes.end(), note) == _notes.end())
						_notes.push_back(note);
					continue;
				}
				TtfFace *ttf = faces.getTtf(ref, map.loadModeFor(ref), warnings);
				if (ttf) {
					if (map.preloads.contains(ref.name)) {	// 3.5: nothing is preloaded for a TrueType face
						const Common::String note = Common::String::format("font %d: [preload] of face %s is ignored: TrueType faces are not preloaded",
						                                                   plan.id, ref.name.c_str());
						if (Common::find(_notes.begin(), _notes.end(), note) == _notes.end())
							_notes.push_back(note);
					}
					Segment s;
					s.ttf = ttf;
					s.hinting = params.hinting;
					s.name = ref.name;
					if (map.ttf.contains(ref.name)) {
						const HiResTtfOptions &o = map.ttf[ref.name];
						s.px0 = o.px;
						s.h0 = o.height;
						s.a0 = o.ascent;
						if (o.hintingSet)
							s.hinting = o.hinting;
					}
					segments.push_back(s);
				}
				continue;
			}
			SvfFace *face = faces.get(ref, map.loadModeFor(ref), warnings);
			faces.warm(face, ref, map, warnings);
			if (segments.empty() || !segments.back().run) {
				Segment s;
				s.run = new SvfChain();
				segments.push_back(s);
			}
			if (face && segments.back().run->addFace(face)) {
				tallest = MAX<int>(tallest, face->getCellHeight());
				boxes.push_back(HiResPlacement::FaceBox(face->getAscent(), face->getCellHeight(), face->getCellWidth()));
			}
		}

		// 3.4 item 3, steps 1-2: each TrueType face's own size P0 (px=, else the tallest SVF cell, else 16) and cell height h0
		// (height=, else P0); T is the tallest of every SVF cell and every h0. A TrueType box is measured at P0.
		int T = tallest;
		bool haveTtf = false;
		for (uint i = 0; i < segments.size(); ++i) {
			Segment &sg = segments[i];
			if (!sg.ttf)
				continue;
			if (!sg.px0)
				sg.px0 = tallest ? tallest : 16;
			if (!sg.h0)
				sg.h0 = sg.px0;
			haveTtf = true;
			T = MAX(T, sg.h0);
			if (sg.a0 > sg.h0) {	// parse time could not judge it (neither px nor height set); sizedFace clamps it
				const Common::String w = Common::String::format("font %d: face %s: ascent %d is above the cell height %d; clamped",
				                                                plan.id, sg.name.c_str(), sg.a0, sg.h0);
				if (Common::find(warnings.begin(), warnings.end(), w) == warnings.end())
					warnings.push_back(w);
			}
			const TtfSizedFace *own = faces.getTtfLibrary()->sizedFace(sg.ttf, sg.px0, sg.hinting, sg.h0, sg.a0);
			if (own)
				boxes.push_back(HiResPlacement::FaceBox(own->getAscent(), own->getCellHeight(), own->getMaxCellWidth()));
		}

		// Step 3: the factor r = num/den. size=0 is m/1; a chain with SVF faces uses chainFactor (failure: m/1, for the TrueType
		// faces too, so the chain stays consistent); TrueType only is exactly size x m / T.
		const int m = MAX(1, params.multiplier);
		uint num = m, den = 1;
		if (plan.size > 0 && tallest) {
			if (!HiResPlacement::chainFactor(plan.size, T, params.multiplier, num, den))
				warnings.push_back(Common::String::format("font %d: size=%d cannot scale %d px cells (num and den 1..16)",
				                                          plan.id, plan.size, T));
		} else if (plan.size > 0 && haveTtf) {
			const int want = plan.size * m;
			const int g = Common::gcd(want, T);
			num = want / g;
			den = T / g;
		}

		// Step 4: cell=glyph in a cell the engine cannot grow.
		const uint wantNum = num, wantDen = den;
		const bool fitting = params.fitLine > 0 && plan.cell == kHiResCellGlyph;
		if (!boxes.empty() && fitting &&
		    HiResPlacement::needsFit(boxes, num, den, params.fitLine, params.fitWidth, plan.align) &&
		    HiResPlacement::fitFactor(boxes, params.fitLine, params.fitWidth, num, den)) {
			int line, width;
			HiResPlacement::scaledBox(boxes, wantNum, wantDen, line, width);
			const Common::String cell = params.fitWidth > 0 ? Common::String::format("%dx%d", params.fitWidth, params.fitLine) :
			                            Common::String::format("%d px", params.fitLine);
			const Common::String note = Common::String::format("font %d: a %dx%d px face line is scaled by %u/%u to fit the "
			                                                   "engine's %s cell (cell=glyph)", plan.id, width, line, num,
			                                                   den, cell.c_str());
			if (Common::find(_notes.begin(), _notes.end(), note) == _notes.end())
				_notes.push_back(note);
		}

		HiResSourceChain *sources = new HiResSourceChain();
		for (uint i = 0; i < segments.size(); ++i) {
			if (segments[i].run) {
				SvfChain *run = segments[i].run;
				if (!run->getFaceCount()) {
					delete run;	// an empty run is never a source
					continue;
				}
				if (tallest && num != den)
					run->setScale(num, den);
				run->setSyllableCache(kSyllableCacheSlots);
				sources->addSource(new SvfRunSource(run, DisposeAfterUse::YES), DisposeAfterUse::YES);
			} else {
				const Segment &sg = segments[i];
				// Step 5: P = round(P0 r), h = round(h0 r) (half up, at least 4 and 1), a = round(a0 r) when given. Step 6: if the
				// final box still overruns the engine's cell by the needsFit rule of the map's align, P steps down by 1 px
				// (h and a follow P), at most 8 steps.
				int P = clampSize(roundScaled(sg.px0, num, den), 4, 255);
				uint rn = num, rd = den;	// the factor h and a follow: r, then P/P0 after a step down
				TtfSizedFace *sized = nullptr;
				int steps = 0;
				for (;;) {
					const int h = clampSize(roundScaled(sg.h0, rn, rd), 1, 1024);
					const int a = sg.a0 ? clampSize(roundScaled(sg.a0, rn, rd), 1, h) : 0;
					sized = faces.getTtfLibrary()->sizedFace(sg.ttf, P, sg.hinting, h, a);
					if (!sized || !fitting || steps == 8 || P <= 4)
						break;
					Common::Array<HiResPlacement::FaceBox> one;
					one.push_back(HiResPlacement::FaceBox(sized->getAscent(), sized->getCellHeight(), sized->getMaxCellWidth()));
					if (!HiResPlacement::needsFit(one, 1, 1, params.fitLine, params.fitWidth, plan.align))
						break;
					--P;
					++steps;
					rn = P;
					rd = sg.px0;
				}
				if (!sized) {
					warnings.push_back(Common::String::format("font %d: face %s cannot be sized at %d px", plan.id,
					                                          sg.name.c_str(), P));
					continue;
				}
				if (steps) {
					Common::Array<HiResPlacement::FaceBox> one;
					one.push_back(HiResPlacement::FaceBox(sized->getAscent(), sized->getCellHeight(), sized->getMaxCellWidth()));
					const bool still = HiResPlacement::needsFit(one, 1, 1, params.fitLine, params.fitWidth, plan.align);
					const Common::String note = Common::String::format("font %d: face %s is %d px, %d below its rounded size, to fit "
					                                                   "the engine's %d px cell%s", plan.id, sg.name.c_str(),
					                                                   P, steps, params.fitLine, still ? "; it still overruns" : "");
					if (Common::find(_notes.begin(), _notes.end(), note) == _notes.end())
						_notes.push_back(note);
				}
				sources->addSource(new TtfGlyphSource(sized), DisposeAfterUse::YES);
			}
		}
		addChain(sources, plan.chains[c].original);
	}
	return !_chains.empty() && (_chains[0]->getFaceCount() || _original[0]);
}

int HiResFontSet::getAscent() const {
	int a = 0;
	for (uint i = 0; i < _chains.size(); ++i)
		if (_chains[i]->getFaceCount())
			a = MAX(a, _chains[i]->getAscent());
	return a;
}

int HiResFontSet::getDescent() const {
	int d = 0;
	for (uint i = 0; i < _chains.size(); ++i)
		if (_chains[i]->getFaceCount())
			d = MAX(d, _chains[i]->getDescent());
	return d;
}

int HiResFontSet::route(uint32 cp) const {
	if (_chains.empty())
		return -1;
	uint c = _plan.chainFor(cp);
	if (c >= _chains.size())
		c = 0;
	const HiResSourceChain *chain = _chains[c];
	if (chain->getFaceCount() && chain->has(cp))
		return (int)c;
	if (_original[c])
		return -1;
	return chain->getFaceCount() ? (int)c : -1;
}

bool HiResFontSet::hasReplacement() const {
	const int c = route(0xFFFD);
	return c >= 0 && _chains[c]->has(0xFFFD);
}

uint32 HiResFontSet::substitute(uint32 cp, int chain) const {
	const HiResSourceChain *c = _chains[chain];
	if (!c->has(cp) && _plan.missing && c->has(_plan.missing))
		return _plan.missing;
	// What is not a Unicode scalar value (a surrogate, above U+10FFFF) draws U+FFFD where the chain has it, as the SVF walker
	// did for the invalid UTF-8 the old path encoded it to.
	if ((cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF)
		return c->has(0xFFFD) ? 0xFFFD : cp;
	return cp;
}

int HiResFontSet::getAdvance(uint32 cp, const HiResOriginalFont *original) const {
	const int c = route(cp);
	if (c < 0)
		return original ? MAX(0, original->getAdvance(cp)) : 0;
	switch (_plan.advanceFor(cp)) {
	case kHiResAdvanceGame:
		// The game font's advance where it has a glyph for cp (an SCI font has no Hangul): else the face's.
		if (original && original->getAdvance(cp) >= 0)
			return original->getAdvance(cp);
		break;
	case kHiResAdvanceCell:
		return Unicode::isCombining(cp) ? 0 : _chains[c]->getMaxCellWidth();
	default:
		break;
	}
	return _chains[c]->getAdvance(substitute(cp, c));
}

namespace {

struct PlotTarget {
	TextPlane *plane;
	byte index;
};

void plotToPlane(void *ctx, int16_t x, int16_t y, uint8_t coverage) {
	PlotTarget *t = (PlotTarget *)ctx;
	t->plane->plot(x, y, coverage, t->index);
}

} // End of anonymous namespace

int HiResFontSet::drawChar(uint32 cp, int x, int yBaseline, TextPlane &plane, byte index, const Common::Rect *clip,
                           const HiResOriginalFont *original) const {
	const int c = route(cp);
	if (c < 0) {
		if (original)
			original->drawChar(cp, x, yBaseline);
	} else {
		PlotTarget t = { &plane, index };
		_chains[c]->drawCoverage(substitute(cp, c), x, yBaseline + _plan.shift, plane.getWidth(), plane.getHeight(), plotToPlane,
		                         &t, clip);
	}
	return getAdvance(cp, original);
}

int decodeUtf8(const char *text, const char *end, uint32 &cp, bool &invalid) {
	const byte *p = (const byte *)text;
	const byte b = p[0];
	invalid = false;
	int n;
	uint32 min;
	if (b < 0x80) {
		cp = b;
		return 1;
	} else if (b >= 0xC2 && b <= 0xDF) {
		n = 2;
		cp = b & 0x1F;
		min = 0x80;
	} else if (b >= 0xE0 && b <= 0xEF) {
		n = 3;
		cp = b & 0x0F;
		min = 0x800;
	} else if (b >= 0xF0 && b <= 0xF4) {
		n = 4;
		cp = b & 0x07;
		min = 0x10000;
	} else {
		n = 0;
		min = 0;
	}
	if (n == 0 || end - text < n) {
		invalid = true;
		cp = 0xFFFD;
		return 1;
	}
	for (int i = 1; i < n; ++i) {
		if ((p[i] & 0xC0) != 0x80) {
			invalid = true;
			cp = 0xFFFD;
			return 1;
		}
		cp = (cp << 6) | (p[i] & 0x3F);
	}
	if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
		invalid = true;
		cp = 0xFFFD;
		return 1;
	}
	return n;
}

int HiResFontSet::measure(const char *text, uint32 len, const HiResOriginalFont *original) const {
	int w = 0;
	const char *end = text + len;
	while (text < end) {
		uint32 cp;
		bool invalid;
		text += decodeUtf8(text, end, cp, invalid);
		if (invalid && !hasReplacement())
			continue;
		w += getAdvance(cp, original);
	}
	return w;
}

int HiResFontSet::drawText(const char *text, uint32 len, int x, int yBaseline, TextPlane &plane, byte index,
                           const Common::Rect *clip, const HiResOriginalFont *original) const {
	const char *end = text + len;
	while (text < end) {
		uint32 cp;
		bool invalid;
		text += decodeUtf8(text, end, cp, invalid);
		// The renderer's rule: a bad sequence is U+FFFD where a face has it, else nothing.
		if (invalid && !hasReplacement())
			continue;
		x += drawChar(cp, x, yBaseline, plane, index, clip, original);
	}
	return x;
}

int HiResFontMetrics::advance(uint32 cp) {
	if (cp == kControlUnit || cp == '\n')
		return 0;
	return _set.getAdvance(cp, _original);
}

} // End of namespace Graphics
