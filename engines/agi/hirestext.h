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


#ifndef AGI_HIRESTEXT_H
#define AGI_HIRESTEXT_H

#include "common/array.h"
#include "common/hashmap.h"
#include "common/noncopyable.h"
#include "common/path.h"
#include "common/str.h"

#include "graphics/pixelformat.h"

#include "graphics/hires_text/font_set.h"
#include "graphics/hires_text/hires_files.h"
#include "graphics/hires_text/hires_options.h"
#include "graphics/hires_text/map_pick.h"
#include "graphics/hires_text/text_plane.h"

namespace Agi {

/**
 * The hi-res text of a Korean AGI game (DESIGN.md section 5.1, AGI row): no
 * text plane on screen. AGI already draws text in its own 640x400 display
 * buffer (GfxMgr DISPLAY_UPSCALED_640x400, CLUT8, EGA indices), one 16x16
 * cell per character, and paints every cell's background. So a face glyph
 * is a 1 bpp stencil the display paints in the cell's foreground over its
 * background, with AGI's invert and greyed-menu transforms. The screen is
 * CLUT8: the map is read with its [font:clut8] sections, a 1 bpp face draws
 * as it is, an anti-aliased face is cut at coverage 128 (with one warning).
 *
 * Basic Latin (below U+0080) is always AGI's own font, doubled, as the
 * English game draws it, so an untranslated line looks exactly as upstream.
 */
class AgiHiResText : Common::NonCopyable {
public:
	/** The engine's map when the game has none (the shipped OFL face). */
	static const char *const kDefaultMap;
	enum { kCell = 16 };

	AgiHiResText();
	~AgiHiResText();

	/**
	 * ConfMan's keys, the disk; false (and inactive) when hires_text=false or no map and no face opens. @p offeredTargets: the
	 * backend's screen targets (Graphics::hiResTargetsOffered()), what render_target resolves against like SCI's text does.
	 */
	bool setup(const Common::Path &gameDir, const Common::String &langFolder, uint32 offeredTargets, Common::Array<Common::String> &notes);
	/** setup() with files of the caller's own (tests). */
	bool setup(Graphics::HiResFiles *files, const Graphics::HiResOptions &options, const Common::Path &gameDir,
	           const Common::String &langFolder, uint32 offeredTargets, Common::Array<Common::String> &notes);
	/** The same for a backend that offers CLUT8 only: the screen target is CLUT8 (the path before E2 phase A1). */
	bool setup(Graphics::HiResFiles *files, const Graphics::HiResOptions &options, const Common::Path &gameDir,
	           const Common::String &langFolder, Common::Array<Common::String> &notes);

	bool isActive() const { return _set != nullptr; }
	/** [layout] hangul=any (or hangul_break=any): a Hangul word may break between syllables. */
	bool hangulAny() const { return _hangulAny; }
	const Graphics::HiResPick &getPick() const { return _pick; }
	/** The screen the text is for (E2 phase A1): render_target, else the map's, else RGB when a face has coverage and the backend offers it. */
	Graphics::HiResRenderTarget getTarget() const { return _target; }
	/** How coverage is composed: kStamp on CLUT8, kThreshold with blend=off (hires_text_blend or the map's [render] blend), else kBlend. */
	Graphics::TextCompose::Mode composeMode() const;
	bool wantsRgb() const { return _target != Graphics::kHiResTargetClut8 && _target != Graphics::kHiResTargetAuto; }
	/**
	 * The screen the backend really gave (after initGraphics()): the text follows it when it is LESS capable than the target
	 * (an RGB target but a CLUT8 screen, or another RGB format), as SCI's does; an explicit or resolved CLUT8 text stays CLUT8
	 * on an RGB screen. The map is read again with the new target's sections and the faces built again.
	 */
	void setScreenFormat(const Graphics::PixelFormat &format, Common::Array<Common::String> &notes);
	/** The faces' set of the text (tests): null when inactive. */
	const Graphics::HiResFontSet *getFontSet() const { return _set; }

	/**
	 * The 16x16 stencil of @p cp, bit 15 of rows[y] the leftmost pixel; false
	 * when AGI's own font draws it: below U+0080, or the map leaves it to the
	 * game (range=original, no face has it and the chain ends in original).
	 * The map's keys (docs/korean/plans/P8-map-keys.md): the glyph is centred in the width advance= gives (font: the face's
	 * advance, game: the whole cell, cell: the chain's widest cell); align= puts the faces' line in the cell (cell: centred,
	 * font: its top on the cell's, game: its baseline on AGI's font's); shift= moves it down; cell=glyph scaled a chain
	 * larger than the cell down to fit it at setup, cell=game cuts it at the cell.
	 */
	bool glyph(uint32 cp, uint16 rows[16]);
	/** glyph() that also gives the coverage the stencil was cut from (256 values, row by row; null: not wanted), E2 phase A2. */
	bool glyph(uint32 cp, uint16 rows[16], byte *coverage);
	/** Whether a face has @p cp (glyph() answers true for a character no face has: it draws the missing box). */
	bool hasGlyph(uint32 cp) const;

	/** How many times the anti-aliased-face warning was given (0 or 1). */
	uint coverageWarnings() const { return _coverageWarnings; }
	/**
	 * AGI's own 8x8 font (256 glyphs, 8 bytes each): its baseline is where align=game puts the faces' baseline. Without it
	 * align=game centres the faces (align=cell).
	 */
	void setGameFont(const byte *font8x8);
	/** The game font's baseline in the 16x16 cell, -1 when unknown. */
	int getGameBaseline() const { return _gameBaseline; }
	/** How many times the warning that scale=1 is not honoured was given (0 or 1). */
	uint scaleWarnings() const { return _scaleWarnings; }
	/** How many faces the cache holds (tests): the RGB-only faces of a CLUT8 run are not among them. */
	uint getFaceCacheCount() const { return _faces ? _faces->getCount() : 0; }
	uint getTtfWarningsReported() const { return _faces ? _faces->getTtfWarningsReported() : 0; }
	/** How many times a rebuild for the screen the backend gave failed and the old target stayed (setScreenFormat()). */
	uint rebuildWarnings() const { return _rebuildWarnings; }

private:
	void clear();
	/** Whether a face of the map (read with no target's sections) has coverage: probed streamed, nothing is kept or read whole. */
	bool anyCoverageFace(const Graphics::HiResMap &untargeted, uint32 offeredTargets);
	/** The map of the pick read with no target's sections (the base of what render_target=auto resolves against). */
	bool loadUntargeted(Graphics::HiResMap &map);
	void applyHangulBreak();
	/** loadTargetSections() for @p target; when it fails the old target, map and chain stay (the caller says so). */
	bool rebuildFor(Graphics::HiResRenderTarget target, Common::Array<Common::String> &notes);
	/** Reads the map again with the sections of _target ([font:clut8] / [font:rgb]) and builds _set from it. */
	bool loadTargetSections(Common::Array<Common::String> &notes);
	bool buildSet(Common::Array<Common::String> &notes);

	Graphics::HiResFiles *_files;
	bool _ownFiles;
	Graphics::HiResFaceCache *_faces;
	Graphics::HiResPick _pick;
	Graphics::HiResRenderTarget _target;
	Graphics::HiResFontSet *_set;
	Graphics::TextPlane _cell; ///< one 16x16 cell, scale 1: the stencil is read from it
	bool _hangulAny;
	Graphics::HiResBlend _blend; ///< resolved once against the map without target sections, like SCI's
	Graphics::HiResOptions _options; ///< what setup() was given: the user's blend and hangul_break outlive a rebuild
	uint _coverageWarnings;
	uint _scaleWarnings;
	uint _rebuildWarnings;
	int _gameBaseline;
	bool _log;                               ///< hires_text_log
	Common::HashMap<uint32, bool> _missLogged;
};

} // End of namespace Agi

#endif
