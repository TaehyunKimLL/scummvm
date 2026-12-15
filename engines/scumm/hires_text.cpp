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

#include "scumm/hires_text.h"

namespace Scumm {

const char *const ScummHiResText::kDefaultMap = "data:hires_text/maps/korean-default.map";

ScummHiResText::ScummHiResText() : _active(false), _textLayer(false), _files(nullptr), _ownFiles(false), _faces(nullptr),
	_target(Graphics::kHiResTargetClut8), _blend(Graphics::kHiResBlendAuto), _format(Graphics::PixelFormat::createFormatCLUT8()), _coverageWarnings(0), _scaleWarnings(0), _log(false), _guiActive(false), _guiMerge(false), _planeLimit(0) {
	memset(_palette, 0, sizeof(_palette));
	memset(_counts, 0, sizeof(_counts));
}

ScummHiResText::~ScummHiResText() {
	dropSets();
	delete _faces;
	if (_ownFiles)
		delete _files;
}

void ScummHiResText::dropSets() {
	for (Common::HashMap<int, Graphics::HiResFontSet *>::iterator it = _sets.begin(); it != _sets.end(); ++it)
		delete it->_value;
	_sets.clear();
	_plans.clear();
}

bool ScummHiResText::setup(const Common::Path &gameDir, const Common::String &langFolder, uint32 offeredTargets,
                           Common::Array<Common::String> &notes) {
	Common::Array<Common::String> warnings;
	const Graphics::HiResOptions options = Graphics::readHiResOptions(warnings);
	notes.push_back(warnings);
	Graphics::HiResFiles *files = new Graphics::HiResDiskFiles();
	const bool ok = setup(files, options, gameDir, langFolder, offeredTargets, notes);
	_ownFiles = true; // setup() kept @p files in _files, whatever it returned
	return ok;
}

bool ScummHiResText::setup(Graphics::HiResFiles *files, const Graphics::HiResOptions &options, const Common::Path &gameDir,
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
	// scale=: S2 is 2x by construction (_textSurfaceMultiplier); the game's own 1x Korean text is hires_text=false.
	if (Graphics::resolveScale(options, &_pick.map, 320, 200) != HiResS2::kScale) {
		++_scaleWarnings;
		warning("Hi-res text: SCUMM draws hi-res text at scale 2 only; scale=1 is ignored (hires_text=false draws the game's "
		        "own 1x Korean font)");
	}
	_log = options.log;
	_active = true;
	notes.push_back(Common::String("render target ") + Graphics::HiResFontMap::targetName(_target));
	return true;
}

bool ScummHiResText::pickMap(const Graphics::HiResOptions &options, uint32 offered, Graphics::HiResPick &out,
                             Common::Array<Common::String> &notes) {
	Graphics::HiResMapQualifiers q;
	q.engine = "scumm";
	Graphics::HiResPickContext context;
	context.offered = offered;
	context.textLayer = _textLayer;
	context.faces = _faces;
	if (!Graphics::pickHiResMap(options, _gameDir, _langFolder, q, context, *_files, out, notes)) {
		if (!options.enabled || (options.mapSet && options.map.empty()))
			return false;
		// No map of the game's own: the engine's (the last face of every chain is NEODG16A).
		Graphics::HiResOptions fallback = options;
		fallback.mapSet = true;
		fallback.map = kDefaultMap;
		if (!Graphics::pickHiResMap(fallback, _gameDir, _langFolder, q, context, *_files, out, notes))
			return false;
		notes.push_back(Common::String("using ") + kDefaultMap);
	}
	return true;
}

void ScummHiResText::setScreenFormat(const Graphics::PixelFormat &format, Common::Array<Common::String> &notes) {
	if (!_active)
		return;
	_format = format;
	const Graphics::HiResRenderTarget got = Graphics::hiResTargetOf(format);
	if (got == Graphics::kHiResTargetAuto || got == _target || _target == Graphics::kHiResTargetClut8)
		return;
	notes.push_back(Common::String("the backend gave a ") + Graphics::HiResFontMap::targetName(got) + " screen, not " +
	                Graphics::HiResFontMap::targetName(_target) + ": the text follows the screen");
	// The pick runs again for the screen the driver got (P10 3.5), through the same path as at setup, with that screen as the one
	// offered target; a TrueType map gives way where it cannot draw there.
	Graphics::HiResOptions again = _options;
	again.target = got;
	Graphics::HiResPick next;
	if (pickMap(again, 1u << got, next, notes)) {
		_pick = next;
		_blend = next.blend;
		for (uint i = 0; i < _pick.map.warnings.size(); ++i)
			notes.push_back(_pick.map.warnings[i]);
	} else {
		notes.push_back("no map for the new screen; the old map stays");
		warning("Hi-res text: no map for the %s screen; the old map stays and its TrueType faces are not drawn there",
		        Graphics::HiResFontMap::targetName(got));
	}
	_target = got;
	dropSets();
}

const Graphics::HiResFontSet *ScummHiResText::getFontSet(int id) {
	if (!_active)
		return nullptr;
	_faces->reportTtfWarnings();	// a glyph that failed since the last call (they arise while text is measured or drawn)
	if (_sets.contains(id))
		return _sets[id];
	Common::Array<Common::String> warnings;
	Graphics::HiResFontSet *set = new Graphics::HiResFontSet();
	_plans[id] = Graphics::compileIdPlan(_pick.map, id, warnings);
	Graphics::HiResBuildParams params;
	params.fitLine = _cellHeights.contains(id) ? _cellHeights[id] : 0; // cell=glyph: upstream's cell cannot grow
	params.ttfDraws = Graphics::hiResTtfDraws(_target, _blend, _textLayer);
	params.hinting = _options.ttfHinting;
	if (!set->build(_plans[id], _pick.map, *_faces, warnings, params)) {
		delete set;
		set = nullptr;
	}
	// A face with coverage on a CLUT8 screen is stamped at coverage >= 128 (its edges are cut): said once per charset.
	const bool aa = set && !rgb() && set->hasCoverage();
	if (aa && !_coverageWarned.contains(id)) {
		_coverageWarned[id] = true;
		++_coverageWarnings;
		warning("Hi-res text, charset %d: an anti-aliased face on a CLUT8 screen is stamped at coverage >= 128; "
		        "give the map a [font:clut8] section with a 1 bpp face", id);
	}
	_faces->takeTtfWarnings(warnings);	// a glyph that failed to load or render, one line per face
	for (uint i = 0; i < warnings.size(); ++i)
		warning("Hi-res text, charset %d: %s", id, warnings[i].c_str());
	for (uint i = 0; set && i < set->getNotes().size(); ++i)
		debug(1, "Hi-res text: %s", set->getNotes()[i].c_str());
	debug(1, "Hi-res text: font set for charset %d: %s", id, set ? "faces" : "the game's font");
	_sets[id] = set;
	return set;
}

void ScummHiResText::setCellHeight(int id, int height) {
	if (!_cellHeights.contains(id))
		_cellHeights[id] = height;
}

namespace {

// advance=game: upstream's own advance of the character is the box's width.
class BoxMetrics : public Graphics::HiResOriginalFont {
public:
	explicit BoxMetrics(int w) : _w(w) {}
	int getAdvance(uint32 cp) const override { return _w; }

private:
	int _w;
};

} // End of anonymous namespace

bool ScummHiResText::drawsWithFace(int id, uint32 cp, bool twoByte) {
	const Graphics::HiResFontSet *set = getFontSet(id);
	if (!set)
		return false;
	const int c = set->route(cp);
	if (c < 0)
		return false;
	if (twoByte)
		return true;
	// One byte: Basic Latin only (0x80-0xFF are glyphs of the game's charset), routed by a range rule, and only what a
	// face really has.
	return cp >= 0x20 && cp < 0x7F && _plans[id].faceRules.lookup(cp) >= 0 && set->getChain(c)->has(cp);
}

bool ScummHiResText::renderGlyph(int id, uint32 cp, const Common::Rect &place, const Common::Rect &clip, byte fgIndex,
                                 int shadowIndex, int shadowKind, HiResS2::GlyphLayer &out, int gameBaseline) {
	const Graphics::HiResFontSet *set = getFontSet(id);
	const int w = clip.width(), h = clip.height();
	if (!set || w <= 0 || h <= 0)
		return false;
	if (!_fgPlane.exists() || _fgPlane.getWidth() < w || _fgPlane.getHeight() < h) {
		const int pw = MAX(w, 128), ph = MAX(h, 128);
		_fgPlane.free();
		_shadowPlane.free();
		const bool fgFails = _planeLimit > 0 && pw * ph > _planeLimit; // tests: no memory for the first plane
		const bool shadowFails = _planeLimit < 0;                       // tests: the first allocated, the second not
		if (fgFails || !_fgPlane.create(pw, ph, 1) || shadowFails || !_shadowPlane.create(pw, ph, 1)) {
			// both or none: a later call must not find one plane big enough and the other missing
			_fgPlane.free();
			_shadowPlane.free();
			warning("Hi-res text: no memory for a %dx%d glyph: drawn by the game's font", pw, ph);
			return false;
		}
	}
	out.reset(clip);
	out.fgIndex = fgIndex;
	// advance=: the width the glyph is centred in (font: the face's advance, game: the box, cell: the widest cell); align=:
	// the faces' line centred in the box (the default), its top on the box's, or its baseline on the charset's.
	const BoxMetrics box(place.width());
	int x, baseline;
	HiResS2::placeGlyph(place, set->getAdvance(cp, &box), set->getAscent(), set->getDescent(), x, baseline);
	const Graphics::HiResAlign align = set->getPlan().align;
	if (align != Graphics::kHiResAlignCell) {
		baseline = Graphics::HiResPlacement::baseline(align, place.top, place.height(), set->getAscent(), set->getDescent(),
		                                              gameBaseline);
		// cell=glyph: the glyph whole, so a baseline that would put it past the box is moved into it
		if (set->getPlan().cell == Graphics::kHiResCellGlyph)
			baseline = Graphics::HiResPlacement::keepInside(baseline, place.top, place.height(), set->getAscent(),
			                                                set->getDescent());
	}
	x -= clip.left;
	baseline -= clip.top;
	const Common::Rect pclip(0, 0, w, h);

	Common::Point offs[HiResS2::kMaxDecoration];
	const uint n = shadowIndex >= 0 ? HiResS2::decorationOffsets(shadowKind, offs) : 0;
	if (n) {
		out.hasShadow = true;
		out.shadowIndex = (byte)shadowIndex;
		out.shadow.resize(w * h);
		for (uint i = 0; i < n; ++i)
			set->drawChar(cp, x + offs[i].x, baseline + offs[i].y, _shadowPlane, 1, &pclip);
		for (int y = 0; y < h; ++y)
			for (int px = 0; px < w; ++px)
				out.shadow[y * w + px] = _shadowPlane.getCoverage(px, y);
		_shadowPlane.clearRect(pclip);
	}
	set->drawChar(cp, x, baseline, _fgPlane, 1, &pclip);
	for (int y = 0; y < h; ++y)
		for (int px = 0; px < w; ++px)
			out.fg[y * w + px] = _fgPlane.getCoverage(px, y);
	_fgPlane.clearRect(pclip);

	// hires_text_log: each character no face has (drawn as the missing box) once, for the harness's coverage diff
	const int c = set->route(cp);
	if (_log && c >= 0 && !set->getChain(c)->has(cp) && !_missLogged.contains(cp)) {
		_missLogged[cp] = true;
		warning("Hi-res text: no face has U+%04X", cp);
	}
	return true;
}

void ScummHiResText::setPalette(const byte *rgb, int first, int num) {
	for (int i = first; i < first + num && i < 256; ++i, rgb += 3)
		memcpy(_palette + i * 3, rgb, 3);
}

HiResS2::HiResOutput ScummHiResText::getOutput() const {
	HiResS2::HiResOutput out;
	out.format = _format;
	out.paletteRGB = _palette;
	return out;
}

void ScummHiResText::saveForGui(bool merge) {
	_guiCells = _cells;
	_guiActive = true;
	_guiMerge = merge;
}

bool ScummHiResText::restoreAfterGui() {
	if (!_guiActive)
		return false;
	_cells = _guiCells;
	_guiCells.clear();
	_guiActive = _guiMerge = false;
	_merge.clear();
	return true;
}

void ScummHiResText::forgetCells(bool all, int keepScreen) {
	_cells.clearExcept(all ? -1 : keepScreen);
	_guiCells.clear();
	_guiActive = _guiMerge = false;
	_merge.clear();
}

byte *ScummHiResText::getStripBuffer(uint32 bytes) {
	if (_strip.size() < bytes)
		_strip.resize(bytes);
	return _strip.begin();
}

} // End of namespace Scumm
