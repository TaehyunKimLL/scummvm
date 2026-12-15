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


#include "common/ptr.h"
#include "common/stream.h"
#include "common/textconsole.h"

#include "graphics/hires_text/font_map.h"
#include "graphics/hires_text/id_plan.h"
#include "graphics/hires_text/placement.h"
#include "graphics/hires_text/svfchain.h"
#include "graphics/hires_text/svfface.h"

#include "agi/hirestext.h"

namespace Agi {

const char *const AgiHiResText::kDefaultMap = "data:hires_text/maps/korean-default.map";

AgiHiResText::AgiHiResText() : _files(nullptr), _ownFiles(false), _faces(nullptr), _target(Graphics::kHiResTargetClut8),
	_set(nullptr), _hangulAny(false), _blend(Graphics::kHiResBlendAuto),
	_coverageWarnings(0), _scaleWarnings(0), _rebuildWarnings(0), _gameBaseline(-1), _log(false) {
}

AgiHiResText::~AgiHiResText() {
	clear();
}

void AgiHiResText::clear() {
	delete _set;
	_set = nullptr;
	delete _faces;
	_faces = nullptr;
	if (_ownFiles)
		delete _files;
	_files = nullptr;
	_ownFiles = false;
	_cell.free();
}

bool AgiHiResText::setup(const Common::Path &gameDir, const Common::String &langFolder, uint32 offeredTargets,
                         Common::Array<Common::String> &notes) {
	Common::Array<Common::String> warnings;
	const Graphics::HiResOptions options = Graphics::readHiResOptions(warnings);
	notes.push_back(warnings);
	Graphics::HiResFiles *files = new Graphics::HiResDiskFiles();
	const bool ok = setup(files, options, gameDir, langFolder, offeredTargets, notes);
	_ownFiles = true; // setup() kept @p files in _files, whatever it returned
	return ok;
}

bool AgiHiResText::setup(Graphics::HiResFiles *files, const Graphics::HiResOptions &options, const Common::Path &gameDir,
                         const Common::String &langFolder, Common::Array<Common::String> &notes) {
	return setup(files, options, gameDir, langFolder, 1u << Graphics::kHiResTargetClut8, notes);
}

bool AgiHiResText::setup(Graphics::HiResFiles *files, const Graphics::HiResOptions &options, const Common::Path &gameDir,
                         const Common::String &langFolder, uint32 offeredTargets, Common::Array<Common::String> &notes) {
	clear();
	_files = files;
	_options = options;
	Graphics::HiResMapQualifiers q;
	q.engine = "agi";
	// The map is picked as before A1: with its [font:clut8] sections merged, so a map whose base chain is unusable but whose
	// CLUT8 chain is fine is still used, and one whose CLUT8 chain is missing is not (the engine's map takes over).
	q.target = Graphics::kHiResTargetClut8;
	if (!Graphics::pickHiResMap(options, gameDir, langFolder, q, Graphics::HiResPickContext(), *_files, _pick, notes)) {
		if (!options.enabled || (options.mapSet && options.map.empty()))
			return false;
		Graphics::HiResOptions fallback = options;
		fallback.mapSet = true;
		fallback.map = kDefaultMap;
		if (!Graphics::pickHiResMap(fallback, gameDir, langFolder, q, Graphics::HiResPickContext(), *_files, _pick, notes))
			return false;
		notes.push_back(Common::String("using ") + kDefaultMap);
	}
	// the cache budget is hires_text_whole_kb (DOS: 64 KB); a face file above it is streamed
	_faces = new Graphics::HiResFaceCache(*_files, (uint32)options.wholeKb * 1024);

	// The screen target (E2 phase A1): render_target, else the map's, else RGB when a face has coverage and the backend offers it,
	// else CLUT8 (Graphics::resolveRenderTarget, the rule of SCI and SCUMM S2). It is resolved against the map read with NO target's
	// sections, as SCI does: the pick above merged [font:clut8] ([render:clut8] blend=off among it), which must not decide the target.
	Graphics::HiResMap untargeted;
	const bool haveUntargeted = loadUntargeted(untargeted);
	Common::String note;
	_target = Graphics::resolveRenderTarget(options, haveUntargeted ? &untargeted : &_pick.map,
	                                        haveUntargeted && anyCoverageFace(untargeted, offeredTargets), offeredTargets, note);
	if (!note.empty())
		notes.push_back(note);
	// blend: from the same map as the target (SCI does the same): a [render:rgb] section is not consulted
	_blend = Graphics::resolveBlend(options, haveUntargeted ? &untargeted : &_pick.map);
	if (_target != Graphics::kHiResTargetClut8) {
		// the RGB chain; when it cannot be built the CLUT8 chain of the pick stays (the paths of before A1)
		if (!rebuildFor(_target, notes)) {
			notes.push_back("the RGB chain of the map could not be built: the CLUT8 text stays");
			_target = Graphics::kHiResTargetClut8;
		}
	}
	if (_target == Graphics::kHiResTargetClut8 && !rebuildFor(Graphics::kHiResTargetClut8, notes))
		return false;
	if (!_pick.map.fontIds.empty())
		notes.push_back("AGI has one font: the map's [font.N] sections are not used");

	// scale=: AGI's text grid is fixed (40x25 cells of 16x16 on the 640x400 display): text at scale 1 would be an 8 px face.
	if (Graphics::resolveScale(options, &_pick.map, 320, 200) != 2) {
		++_scaleWarnings;
		warning("Hi-res text: AGI draws hi-res text at scale 2 only (16x16 cells on its 640x400 screen); scale=1 is ignored");
	}
	if (!_cell.create(kCell, kCell, 1)) {
		delete _set;
		_set = nullptr;
		return false;
	}
	_log = options.log;
	applyHangulBreak();
	return true;
}

void AgiHiResText::applyHangulBreak() {
	// the map's [layout] hangul=, then the user's hangul_break over it (also after a rebuild for another screen)
	_hangulAny = _pick.map.layout.hangulSet && _pick.map.layout.hangul == Graphics::kHangulBreakAny;
	if (_options.hangulBreakSet)
		_hangulAny = _options.hangulBreak == Graphics::kHangulBreakAny;
}

Graphics::TextCompose::Mode AgiHiResText::composeMode() const {
	return Graphics::composeMode(_target, _blend);
}

bool AgiHiResText::loadUntargeted(Graphics::HiResMap &map) {
	Graphics::HiResMapQualifiers q;
	q.engine = "agi"; // no target: the base sections
	Common::ScopedPtr<Common::SeekableReadStream> s(_files->open(_pick.path));
	return s && Graphics::HiResFontMap::load(*s, _pick.path.baseName(), _pick.path.getParent(), q, map);
}

bool AgiHiResText::anyCoverageFace(const Graphics::HiResMap &map, uint32 offeredTargets) {
	// A backend with no RGB screen never needs to know: the RGB-only faces are not even opened.
	if (!(offeredTargets & ~(1u << Graphics::kHiResTargetClut8)))
		return false;
	for (Graphics::HiResFaceNames::const_iterator it = map.faces.begin(); it != map.faces.end(); ++it)
		if (_faces->isCoverage(it->_value))
			return true;
	return false;
}

bool AgiHiResText::rebuildFor(Graphics::HiResRenderTarget target, Common::Array<Common::String> &notes) {
	const Graphics::HiResRenderTarget oldTarget = _target;
	const Graphics::HiResPick oldPick = _pick;
	Graphics::HiResFontSet *oldSet = _set;
	_set = nullptr; // buildSet() would delete it
	_target = target;
	if (loadTargetSections(notes)) {
		delete oldSet;
		return true;
	}
	delete _set;
	_set = oldSet;
	_pick = oldPick;
	_target = oldTarget;
	return false;
}

bool AgiHiResText::loadTargetSections(Common::Array<Common::String> &notes) {
	Graphics::HiResMapQualifiers q;
	q.engine = "agi";
	q.target = _target;
	Common::ScopedPtr<Common::SeekableReadStream> s(_files->open(_pick.path));
	Graphics::HiResMap map;
	if (!s || !Graphics::HiResFontMap::load(*s, _pick.path.baseName(), _pick.path.getParent(), q, map)) {
		notes.push_back("the map did not load again with the target's sections");
		return false;
	}
	_pick.map = map;
	for (uint i = 0; i < _pick.map.warnings.size(); ++i)
		notes.push_back(_pick.map.warnings[i]);
	return buildSet(notes);
}

bool AgiHiResText::buildSet(Common::Array<Common::String> &notes) {
	delete _set;
	_set = nullptr;
	Common::Array<Common::String> warnings;
	Graphics::HiResFontSet *set = new Graphics::HiResFontSet();
	Graphics::HiResBuildParams params;
	params.fitLine = kCell;  // cell=glyph: the grid cannot grow, a larger face is scaled to fit
	params.fitWidth = kCell;
	params.ttfDraws = Graphics::hiResTtfDraws(_target, _blend, false);
	params.hinting = _options.ttfHinting;
	if (!set->build(Graphics::compileIdPlan(_pick.map, 0, warnings), _pick.map, *_faces, warnings, params) || !set->getChainCount()) {
		delete set;
		set = nullptr;
	}
	_faces->takeTtfWarnings(warnings);
	notes.push_back(warnings);
	if (set)
		notes.push_back(set->getNotes());
	if (!set) {
		notes.push_back("no face of the map could be opened");
		return false;
	}
	// A face with coverage on AGI's CLUT8 screen is cut at coverage 128 (one warning). On an RGB screen the coverage cells keep it.
	const bool aa = set->hasCoverage();
	if (aa && _target == Graphics::kHiResTargetClut8 && !_coverageWarnings) {
		++_coverageWarnings;
		warning("Hi-res text: an anti-aliased face on AGI's CLUT8 screen is cut at coverage 128; "
		        "give the map a [font:clut8] section with a 1 bpp face");
	}
	_set = set;
	return true;
}

void AgiHiResText::setScreenFormat(const Graphics::PixelFormat &format, Common::Array<Common::String> &notes) {
	if (!_set)
		return;
	const Graphics::HiResRenderTarget got = Graphics::hiResTargetOf(format);
	// The text follows the screen only when it is LESS capable than the text asked for (an RGB target but a CLUT8 screen, or another
	// RGB format). A CLUT8 text stays CLUT8 on an RGB screen (an explicit render_target=clut8 wins, a paired map keeps its 1 bpp chain).
	if (got == Graphics::kHiResTargetAuto || got == _target || _target == Graphics::kHiResTargetClut8)
		return;
	notes.push_back(Common::String("the backend gave a ") + Graphics::HiResFontMap::targetName(got) + " screen, not " +
	                Graphics::HiResFontMap::targetName(_target) + ": the text follows the screen");
	if (!rebuildFor(got, notes)) {
		++_rebuildWarnings;
		warning("Hi-res text: the text could not be rebuilt for the %s screen the backend gave; it stays built for %s",
		        Graphics::HiResFontMap::targetName(got), Graphics::HiResFontMap::targetName(_target));
		return;
	}
	applyHangulBreak();
}

void AgiHiResText::setGameFont(const byte *font8x8) {
	_gameBaseline = -1;
	if (!font8x8)
		return;
	int bottoms[8];
	const int n = strlen(Graphics::HiResPlacement::kBaselineProbes);
	for (int i = 0; i < n; ++i) {
		bottoms[i] = Graphics::HiResPlacement::bitmapInkBottom(font8x8 + (byte)Graphics::HiResPlacement::kBaselineProbes[i] * 8,
		                                                       8, 8, 1);
	}
	const int b = Graphics::HiResPlacement::gameBaseline(bottoms, n);
	_gameBaseline = b < 0 ? -1 : b * 2; // AGI's 8x8 font is drawn doubled in the 16x16 cell
}

namespace {

// advance=game: AGI's own advance is the whole cell, for every character.
class AgiCellMetrics : public Graphics::HiResOriginalFont {
public:
	int getAdvance(uint32 cp) const override { return AgiHiResText::kCell; }
};

} // End of anonymous namespace

bool AgiHiResText::hasGlyph(uint32 cp) const {
	return _set && cp >= 0x80 && _set->route(cp) >= 0 && _set->getChain(_set->route(cp))->has(cp);
}

bool AgiHiResText::glyph(uint32 cp, uint16 rows[16]) {
	return glyph(cp, rows, nullptr);
}

bool AgiHiResText::glyph(uint32 cp, uint16 rows[16], byte *coverage) {
	if (!_set || cp < 0x80 || _set->route(cp) < 0)
		return false;
	_cell.clear();
	const AgiCellMetrics cellMetrics;
	const int advance = CLIP<int>(_set->getAdvance(cp, &cellMetrics), 0, kCell);
	const int x = (kCell - advance) / 2;
	int baseline = Graphics::HiResPlacement::baseline(_set->getPlan().align, 0, kCell, _set->getAscent(), _set->getDescent(),
	                                                   _gameBaseline); // drawChar() adds shift=
	if (_set->getPlan().cell == Graphics::kHiResCellGlyph) // the glyph whole: align=game/font moved into the cell
		baseline = Graphics::HiResPlacement::keepInside(baseline, 0, kCell, _set->getAscent(), _set->getDescent());
	const Common::Rect clip(0, 0, kCell, kCell);
	_set->drawChar(cp, x, baseline, _cell, 1, &clip, &cellMetrics);
	_faces->reportTtfWarnings();	// a glyph that failed while measuring or drawing
	// hires_text_log: each character no face has (drawn as the missing box) once, for the harness's coverage diff
	if (_log && !_set->getChain(_set->route(cp))->has(cp) && !_missLogged.contains(cp)) {
		_missLogged[cp] = true;
		warning("Hi-res text: no face has U+%04X", cp);
	}
	for (int y = 0; y < kCell; ++y) {
		uint16 bits = 0;
		for (int px = 0; px < kCell; ++px) {
			const byte c = _cell.getCoverage(px, y);
			if (coverage)
				coverage[y * kCell + px] = c;
			if (c >= 128)
				bits |= (uint16)(0x8000 >> px);
		}
		rows[y] = bits;
	}
	return true;
}

} // End of namespace Agi
