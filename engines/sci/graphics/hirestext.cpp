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

#include "common/debug.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "common/textconsole.h"

#include "graphics/hires_text/font_map.h"
#include "graphics/hires_text/id_plan.h"
#include "graphics/hires_text/placement.h"
#include "graphics/hires_text/svfchain.h"
#include "graphics/hires_text/svfface.h"

#include "sci/sci.h"
#include "sci/graphics/hirestext.h"

namespace Sci {

const char *const SciHiResText::kDefaultMap = "data:hires_text/maps/korean-default.map";

SciHiResText::SciHiResText() : _coverageWarnings(0), _textScale(kScale), _generation(0), _hangulBreakSet(false), _hangulBreak(Graphics::kHangulBreakWord), _active(false), _files(nullptr), _ownFiles(false), _faces(nullptr),
	_target(Graphics::kHiResTargetClut8), _blend(Graphics::kHiResBlendAuto) {
}

SciHiResText::~SciHiResText() {
	for (uint i = 0; i < _retiredSets.size(); ++i)
		delete _retiredSets[i];
	for (Common::HashMap<int, Graphics::HiResFontSet *>::iterator it = _sets.begin(); it != _sets.end(); ++it)
		delete it->_value;
	delete _faces;
	if (_ownFiles)
		delete _files;
}

bool SciHiResText::setup(const Common::Path &gameDir, const Common::String &langFolder, uint32 offeredTargets,
                         Common::Array<Common::String> &notes) {
	Common::Array<Common::String> warnings;
	const Graphics::HiResOptions options = Graphics::readHiResOptions(warnings);
	notes.push_back(warnings);
	Graphics::HiResFiles *files = new Graphics::HiResDiskFiles();
	const bool ok = setup(files, options, gameDir, langFolder, offeredTargets, notes);
	_ownFiles = true;
	return ok;
}

bool SciHiResText::setup(Graphics::HiResFiles *files, const Graphics::HiResOptions &options, const Common::Path &gameDir,
                         const Common::String &langFolder, uint32 offeredTargets, Common::Array<Common::String> &notes) {
	_files = files;
	_ownFiles = false;
	_options = options;
	_gameDir = gameDir;
	_langFolder = langFolder;
	// The face cache comes first: the pick probes the faces' coverage through it (P10 3.8).
	_faces = new Graphics::HiResFaceCache(*_files, (uint32)options.wholeKb * 1024);
	if (!pickMap(options, offeredTargets, _pick, notes))
		return false;
	_target = _pick.target;
	_blend = _pick.blend;
	for (uint i = 0; i < _pick.map.warnings.size(); ++i)
		notes.push_back(_pick.map.warnings[i]);

	resolveTextScale(options, notes);
	_breakRules = _pick.map.layout.apply(Graphics::BreakRules());
	_hangulBreakSet = options.hangulBreakSet;
	_hangulBreak = options.hangulBreak;
	if (_hangulBreakSet)
		_breakRules.hangul = _hangulBreak;
	_active = true;
	return true;
}

void SciHiResText::resolveTextScale(const Graphics::HiResOptions &options, Common::Array<Common::String> &notes) {
	// scale=: the plane is kScale times the game (the upscaled driver); a text scale of 1 draws each face pixel as a game pixel.
	_textScale = CLIP<int>(Graphics::resolveScale(options, &_pick.map, 320, 200), 1, (int)kScale);
	if (_textScale != kScale)
		notes.push_back(Common::String::format("text scale %d: faces drawn %d times", _textScale, (int)kScale / _textScale));
}

bool SciHiResText::pickMap(const Graphics::HiResOptions &options, uint32 offered, Graphics::HiResPick &out,
                           Common::Array<Common::String> &notes) {
	Graphics::HiResMapQualifiers q;
	q.engine = "sci";
	Graphics::HiResPickContext context;
	context.offered = offered;
	context.faces = _faces;
	if (!Graphics::pickHiResMap(options, _gameDir, _langFolder, q, context, *_files, out, notes)) {
		if (!options.enabled || (options.mapSet && options.map.empty()))
			return false;
		// No map of the game's own: the engine's (DESIGN.md section 5.2, the
		// last face of every chain is NEODG16A).
		Graphics::HiResOptions fallback = options;
		fallback.mapSet = true;
		fallback.map = kDefaultMap;
		if (!Graphics::pickHiResMap(fallback, _gameDir, _langFolder, q, context, *_files, out, notes))
			return false;
		notes.push_back(Common::String("using ") + kDefaultMap);
	}
	return true;
}

void SciHiResText::setScreenFormat(const Graphics::PixelFormat &format, Common::Array<Common::String> &notes) {
	if (!_active)
		return;
	const Graphics::HiResRenderTarget got = Graphics::hiResTargetOf(format);
	// The text follows the screen only when it is LESS capable than the text asked for (an RGB target but a CLUT8 screen, or another
	// RGB format). A CLUT8 text stays CLUT8 on an RGB screen (the user's rgb_rendering or palette_mods): an explicit
	// render_target=clut8 wins, a paired map keeps its 1 bpp [font:clut8] chain and an AA-only map is stamped, with the warning.
	if (got == Graphics::kHiResTargetAuto || got == _target || _target == Graphics::kHiResTargetClut8)
		return;
	notes.push_back(Common::String("the backend gave a ") + Graphics::HiResFontMap::targetName(got) + " screen, not " +
	                Graphics::HiResFontMap::targetName(_target) + ": the text follows the screen");
	// The pick runs again for the screen the driver got (P10 3.5): the same path as at setup (kind order or hires_text_map, then the
	// engine's map), with the screen as the one offered target. A TrueType map gives way where it cannot draw there. The target is
	// the screen's (an explicit render_target of the screen's own format), so the target sections of the old map are merged as before.
	Graphics::HiResOptions again = _options;
	again.target = got;
	Graphics::HiResPick next;
	if (pickMap(again, 1u << got, next, notes)) {
		_pick = next;
		_blend = next.blend;
		for (uint i = 0; i < _pick.map.warnings.size(); ++i)
			notes.push_back(_pick.map.warnings[i]);
		resolveTextScale(again, notes);	// the scale belongs to the map
	} else {
		notes.push_back("no map for the new screen; the old map stays");
		warning("Hi-res text: no map for the %s screen; the old map stays and its TrueType faces are not drawn there",
		        Graphics::HiResFontMap::targetName(got));
	}
	_target = got;
	// The old sets are kept: GfxFontHiRes objects of the font cache hold references to them. They are deleted with the object;
	// the generation tells the cache that its fonts are stale.
	for (Common::HashMap<int, Graphics::HiResFontSet *>::iterator it = _sets.begin(); it != _sets.end(); ++it)
		if (it->_value)
			_retiredSets.push_back(it->_value);
	_sets.clear();
	++_generation;
	_breakRules = _pick.map.layout.apply(Graphics::BreakRules());
	if (_hangulBreakSet)
		_breakRules.hangul = _hangulBreak;
}

const Graphics::HiResFontSet *SciHiResText::getFontSet(int fontId) {
	if (!_active)
		return nullptr;
	_faces->reportTtfWarnings();	// a glyph that failed since the last call (they arise while text is measured or drawn)
	if (_sets.contains(fontId))
		return _sets[fontId];
	Common::Array<Common::String> warnings;
	Graphics::HiResFontSet *set = new Graphics::HiResFontSet();
	Graphics::HiResBuildParams params;
	params.multiplier = (int)kScale / _textScale; // SCI's line grows with the face (cell=glyph): no fit
	params.ttfDraws = Graphics::hiResTtfDraws(_target, _blend, false);
	params.hinting = _options.ttfHinting;
	if (!set->build(Graphics::compileIdPlan(_pick.map, fontId, warnings), _pick.map, *_faces, warnings, params)) {
		delete set;
		set = nullptr;
	}
	// A face with coverage on a CLUT8 screen is stamped at coverage >= 128 (its edges are cut): said once per font id.
	const bool aa = set && _target == Graphics::kHiResTargetClut8 && set->hasCoverage();
	if (aa && !_coverageWarned.contains(fontId)) {
		_coverageWarned[fontId] = true;
		++_coverageWarnings;
		warning("Hi-res text, font %d: an anti-aliased face on a CLUT8 screen is stamped at coverage >= 128; "
		        "give the map a [font:clut8] section with a 1 bpp face", fontId);
	}
	_faces->takeTtfWarnings(warnings);	// a glyph that failed to load or render, one line per face
	for (uint i = 0; i < warnings.size(); ++i)
		warning("Hi-res text, font %d: %s", fontId, warnings[i].c_str());
	for (uint i = 0; set && i < set->getNotes().size(); ++i)
		debug(1, "Hi-res text: %s", set->getNotes()[i].c_str());
	_sets[fontId] = set;
	return set;
}

int SciGameFontMetrics::getAdvance(uint32 cp) const {
	const int w = _font->getCharWidth(cp);
	return w > 0 ? w * SciHiResText::kScale : -1;
}

GfxFontHiRes::GfxFontHiRes(GfxFont *original, const Graphics::HiResFontSet &set, Graphics::TextPlane &plane) :
	_original(original), _metrics(original), _set(set), _plane(plane), _gameBaseline(-1) {
	const int s = SciHiResText::kScale;
	const Graphics::HiResIdPlan &plan = _set.getPlan();
	_lineHeight = _set.getAscent() + _set.getDescent();
	if (plan.align == Graphics::kHiResAlignGame) {
		int bottoms[8];
		const int n = strlen(Graphics::HiResPlacement::kBaselineProbes);
		for (int i = 0; i < n; ++i)
			bottoms[i] = _original->getInkBottom((byte)Graphics::HiResPlacement::kBaselineProbes[i]);
		const int b = Graphics::HiResPlacement::gameBaseline(bottoms, n);
		_gameBaseline = b < 0 ? -1 : b * s;
		if (_gameBaseline < 0)
			debug(1, "Hi-res text, font %d: align=game, but the game font has no baseline (no ink in %s): centred",
			      plan.id, Graphics::HiResPlacement::kBaselineProbes);
	}
	// cell=game: the game font's line; cell=glyph: grown to hold the face's line where it goes (align=), and the glyph kept
	// whole: a game baseline above the face's ascent is moved down to it (the line cannot grow upwards).
	int need = _lineHeight;
	if (_gameBaseline >= 0 && plan.cell == Graphics::kHiResCellGlyph) {
		_gameBaseline = MAX(_gameBaseline, _set.getAscent());
		need = MAX(need, _gameBaseline + _set.getDescent());
	}
	_height = plan.cell == Graphics::kHiResCellGame ? _original->getHeight() :
	          (byte)MIN<int>(255, MAX<int>(_original->getHeight(), (need + s - 1) / s));
	debugC(1, kDebugLevelKorean, "Hi-res font %d: line %d (game %d), faces %d+%d, game baseline %d, cell=%s align=%d",
	       plan.id, _height, _original->getHeight(), _set.getAscent(), _set.getDescent(), _gameBaseline,
	       plan.cell == Graphics::kHiResCellGame ? "game" : "glyph", (int)plan.align);
}

GfxFontHiRes::~GfxFontHiRes() {
	delete _original;
}

// SCI fonts keep symbols (the list arrows of the file dialogs) below U+0020:
// never text, always the game's glyph.
bool GfxFontHiRes::isOriginal(uint32 chr) const {
	return chr < 0x20 || _set.route(chr) < 0;
}

byte GfxFontHiRes::getCharWidth(uint32 chr) {
	if (isOriginal(chr))
		return _original->getCharWidth(chr);
	const int s = SciHiResText::kScale;
	return (byte)MIN<int>(255, (_set.getAdvance(chr, &_metrics) + s - 1) / s);
}

void GfxFontHiRes::draw(uint32 chr, int16 top, int16 left, byte color, bool greyedOutput) {
	if (isOriginal(chr)) {
		_original->draw(chr, top, left, color, greyedOutput);
		return;
	}
	// align=: the faces' line centred in the SCI line (the default), its top on the line's top, or its baseline on the
	// game font's; shift= moves it down (drawChar() adds it). cell=game cuts the face to the line's rows.
	const int s = SciHiResText::kScale;
	const Graphics::HiResIdPlan &plan = _set.getPlan();
	const int baseline = Graphics::HiResPlacement::baseline(plan.align, top * s, _height * s, _set.getAscent(),
	                                                         _set.getDescent(), _gameBaseline);
	if (plan.cell == Graphics::kHiResCellGame) {
		const Common::Rect line(0, top * s, _plane.getWidth(), (top + _height) * s);
		_set.drawChar(chr, left * s, baseline, _plane, color, &line, &_metrics);
	} else {
		_set.drawChar(chr, left * s, baseline, _plane, color, nullptr, &_metrics);
	}
}

} // End of namespace Sci
