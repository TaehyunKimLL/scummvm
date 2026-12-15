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

#ifndef SCUMM_HIRES_TEXT_H
#define SCUMM_HIRES_TEXT_H

#include "common/array.h"
#include "common/hashmap.h"
#include "common/noncopyable.h"
#include "common/path.h"
#include "common/str.h"

#include "graphics/hires_text/font_set.h"
#include "graphics/hires_text/hires_files.h"
#include "graphics/hires_text/hires_options.h"
#include "graphics/hires_text/id_plan.h"
#include "graphics/hires_text/map_pick.h"
#include "graphics/hires_text/text_plane.h"
#include "graphics/pixelformat.h"

#include "scumm/hires_cells.h"

namespace Scumm {

/**
 * The 2x hi-res text of a Korean SCUMM v4-v6 DOS game (S2, docs/korean/plans/P6b-scumm-s2.md): the map the hires_text_*
 * keys pick (engine qualifier "scumm", [font.N] = the SCUMM charset id), its faces, one Graphics::HiResFontSet per
 * charset id, the render target, the palette an RGB screen composites through and the glyph cells on screen
 * (HiResS2::HiResCellStore). The layout stays upstream's: only the pixels of each character change.
 */
class ScummHiResText : Common::NonCopyable {
public:
	/** The map the engine falls back to when the game has none (the shipped OFL face). */
	static const char *const kDefaultMap;

	ScummHiResText();
	~ScummHiResText();

	/** The keys, the disk; false (inactive) when hires_text=false or no map opens. Each step leaves a line in @p notes. */
	bool setup(const Common::Path &gameDir, const Common::String &langFolder, uint32 offeredTargets,
	           Common::Array<Common::String> &notes);
	/** setup() with files of the caller's own (tests). */
	bool setup(Graphics::HiResFiles *files, const Graphics::HiResOptions &options, const Common::Path &gameDir,
	           const Common::String &langFolder, uint32 offeredTargets, Common::Array<Common::String> &notes);

	bool isActive() const { return _active; }
	/** The text goes to the engine's text layer (HiResS2::usesTextLayer()): the composite hooks stay off. */
	bool isTextLayer() const { return _textLayer; }
	void setTextLayer(bool on) { _textLayer = on; }
	Graphics::HiResRenderTarget getTarget() const { return _target; }
	/** hires_text_blend, else the untargeted map's blend (the pick's); used for the TrueType rule only: SCUMM blends AA faces whatever it says. */
	Graphics::HiResBlend getBlend() const { return _blend; }
	bool wantsRgb() const { return _active && _target != Graphics::kHiResTargetClut8; }
	/**
	 * The screen the backend gave: the text follows it when it is less than the text asked for (an RGB target on a
	 * CLUT8 screen, another RGB format); the map's target sections are read again and the font sets rebuilt.
	 */
	void setScreenFormat(const Graphics::PixelFormat &format, Common::Array<Common::String> &notes);
	/** The format of the screen (CLUT8 until setScreenFormat()). */
	const Graphics::PixelFormat &getScreenFormat() const { return _format; }
	bool rgb() const { return _format.bytesPerPixel > 1; }
	const Graphics::HiResPick &getPick() const { return _pick; }

	/** The font set of charset @p id, built on first use; nullptr when the map leaves the id to the game. */
	const Graphics::HiResFontSet *getFontSet(int id);
	/**
	 * Whether a face draws @p cp of charset @p id. A two-byte character always is (a code point no face has draws the
	 * missing box) unless the map leaves it to the game; a one-byte one (Basic Latin) only when a range rule of the map
	 * routes it to a face that has it (range.basic-latin=same, ...): by default it is the game's glyph, doubled, as the
	 * games use some of those bytes for glyphs of their own (DOTT's and MI1's '^').
	 */
	bool drawsWithFace(int id, uint32 cp, bool twoByte);
	/**
	 * @p cp of charset @p id placed in @p place (hi-res, HiResS2::placeGlyph()) into @p out, whose area is @p clip: the
	 * decoration of korean.fnt shadow kind @p shadowKind in @p shadowIndex (negative: none) under the glyph in @p fgIndex.
	 * False when no face set draws the id.
	 */
	bool renderGlyph(int id, uint32 cp, const Common::Rect &place, const Common::Rect &clip, byte fgIndex, int shadowIndex,
	                 int shadowKind, HiResS2::GlyphLayer &out, int gameBaseline = -1);
	/**
	 * The map's keys in S2 (docs/korean/plans/P8-map-keys.md): the layout is upstream's, so cell=glyph fits a chain whose
	 * line is taller than @p height (the hi-res height of the charset's two-byte cell, 2 x korean.fnt's) by scaling it
	 * down; tell it before the id's font set is built (the first drawsWithFace()). Kept from the first call.
	 */
	void setCellHeight(int id, int height);
	/** align=game: the hi-res baseline of charset @p id below its line top, computed by the caller once (-1: none); -2 unknown yet. */
	int getGameBaseline(int id) const { return _gameBaselines.contains(id) ? _gameBaselines[id] : -2; }
	void setGameBaseline(int id, int baseline) { _gameBaselines[id] = baseline; }
	/** How many times the warning that scale=1 is not honoured was given (0 or 1). */
	uint scaleWarnings() const { return _scaleWarnings; }
	uint coverageWarnings() const { return _coverageWarnings; }

	/** Tests: glyph planes larger than @p pixels fail to allocate; negative: the second plane fails; 0: no limit. */
	void setPlaneLimitForTests(int pixels) { _planeLimit = pixels; }
	bool hasPlanes() const { return _fgPlane.exists() && _shadowPlane.exists(); }

	void setPalette(const byte *rgb, int first, int num);
	const byte *getPaletteRGB() const { return _palette; }
	HiResS2::HiResOutput getOutput() const;
	HiResS2::HiResCellStore &getCells() { return _cells; }
	/**
	 * An original GUI comes up (saveSurfacesPreGUI()): the cells are kept for restoreAfterGui(); with @p merge the saved
	 * text shows through the composite where the GUI has not drawn (getMergeBuffer()).
	 */
	void saveForGui(bool merge);
	/** The GUI went: the cells from before it; false when none were kept. */
	bool restoreAfterGui();
	bool guiMerge() const { return _guiActive && _guiMerge; }
	/** The text surface the composite reads while the GUI is up (sized by the caller). */
	Common::Array<byte> &getMergeBuffer() { return _merge; }
	/**
	 * Room change (@p all false: the verb screen's cells stay, its buffer is the same and they check themselves); load and
	 * restart (@p all: the screens' buffers are new, an old cell's signature may match the new pixels by chance).
	 */
	void forgetCells(bool all, int keepScreen);
	/** A scratch buffer of at least @p bytes for the composite (kept). */
	byte *getStripBuffer(uint32 bytes);

	/** Census: characters drawn per destination (text surface, a 1x screen, also the back buffer) and by the game font. */
	enum Destination { kDestText = 0, kDestScreen, kDestBack, kDestGameFont, kDestCount };
	void count(Destination d) { ++_counts[d]; }
	uint32 getCount(Destination d) const { return _counts[d]; }

private:
	/** The pick (kind order or hires_text_map, then the engine's map) for the screen @p offered: setup() and a screen change run it alike. */
	bool pickMap(const Graphics::HiResOptions &options, uint32 offered, Graphics::HiResPick &out, Common::Array<Common::String> &notes);
	void dropSets();

	Graphics::HiResOptions _options;  ///< what setup() was given, for the re-pick on a screen change
	Common::Path _gameDir;
	Common::String _langFolder;

	bool _active;
	bool _textLayer;
	Graphics::HiResFiles *_files;
	bool _ownFiles;
	Graphics::HiResFaceCache *_faces;
	Graphics::HiResPick _pick;
	Graphics::HiResRenderTarget _target;
	Graphics::HiResBlend _blend;
	Graphics::PixelFormat _format;
	Common::HashMap<int, Graphics::HiResFontSet *> _sets; ///< nullptr: the id is the game's font
	Common::HashMap<int, Graphics::HiResIdPlan> _plans;
	uint _coverageWarnings;
	Common::HashMap<int, bool> _coverageWarned; ///< charset ids the anti-aliased-face warning named
	uint _scaleWarnings;
	Common::HashMap<int, int> _cellHeights;     ///< setCellHeight()
	Common::HashMap<int, int> _gameBaselines;   ///< setGameBaseline()
	bool _log;
	Common::HashMap<uint32, bool> _missLogged;

	Graphics::TextPlane _fgPlane, _shadowPlane; ///< scratch: one glyph at scale 1
	byte _palette[256 * 3];
	HiResS2::HiResCellStore _cells;
	HiResS2::HiResCellStore _guiCells;
	bool _guiActive, _guiMerge;
	int _planeLimit;
	Common::Array<byte> _merge;
	Common::Array<byte> _strip;
	uint32 _counts[kDestCount];
};

} // End of namespace Scumm

#endif
