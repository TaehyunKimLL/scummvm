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

#ifndef GRAPHICS_HIRES_TEXT_FONT_SET_H
#define GRAPHICS_HIRES_TEXT_FONT_SET_H

#include "common/array.h"
#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/noncopyable.h"
#include "common/rect.h"
#include "common/types.h"
#include "common/str.h"

#include "graphics/hires_text/font_map.h"
#include "graphics/hires_text/glyph_source.h"
#include "graphics/hires_text/id_plan.h"
#include "graphics/hires_text/text_layout.h"

namespace Graphics {

class HiResFiles;
class SvfChain;
class SvfFace;
class TextPlane;
class TtfFace;
class TtfLibrary;

/**
 * The game's own font: its metrics (advance=game) and glyphs (code points a map leaves to it, range.<spec>=original).
 * Hi-res pixels.
 */
class HiResOriginalFont {
public:
	virtual ~HiResOriginalFont() {}
	/** The game's advance of @p cp; negative when the game's font has no glyph for it (advance=game then takes the face's). */
	virtual int getAdvance(uint32 cp) const = 0;
	virtual void drawChar(uint32 cp, int x, int yBaseline) const {}
};

/** How an engine draws a font set (docs/korean/plans/P8-map-keys.md). */
struct HiResBuildParams {
	HiResBuildParams() : multiplier(1), fitLine(0), fitWidth(0), ttfDraws(true), hinting(kHiResHintNormal) {}
	/** Plane px per face px: 1 at scale=2, 2 at scale=1 (the face drawn pixel-doubled). */
	int multiplier;
	/**
	 * cell=glyph in a cell the engine cannot grow: a chain whose ascent is taller than this is scaled down until its line
	 * fits (HiResPlacement::needsFit(); 0: never).
	 */
	int fitLine;
	/** ... or whose widest cell is wider than this (0: no limit). */
	int fitWidth;
	/** hiResTtfDraws() of this screen: false leaves the TrueType faces out of every chain (a note per face, 3.5). */
	bool ttfDraws;
	HiResHinting hinting;	///< the hinting of a TrueType face its map gives no [ttf] hinting= (hires_text_ttf_hinting)
};

/**
 * Every face a game's map names, each opened once: whole or streamed as the
 * map's [load] says (auto: whole up to @p wholeLimit bytes).
 */
class HiResFaceCache : Common::NonCopyable {
public:
	explicit HiResFaceCache(HiResFiles &files, uint32 wholeLimit = 256 * 1024);
	~HiResFaceCache();

	/** The face @p ref names; nullptr, with one warning, when it cannot be opened. */
	SvfFace *get(const HiResFaceRef &ref, HiResLoadMode mode, Common::Array<Common::String> &warnings);
	/**
	 * The TrueType/OpenType face @p ref names (index 0), opened once, owned by this cache's TtfLibrary; nullptr, with one warning,
	 * when it cannot be opened, is an SVF face, or is not a font. nullptr without a warning in a build without FreeType (the caller
	 * notes it). @p mode whole reads the file into memory; auto and stream read on demand.
	 */
	TtfFace *getTtf(const HiResFaceRef &ref, HiResLoadMode mode, Common::Array<Common::String> &warnings);
	/** The FreeType library of this cache, made on first use. */
	TtfLibrary *getTtfLibrary();
	/** The warnings the sized faces gave since the last call (a glyph that failed): appended to @p out. No library is made for it. */
	void takeTtfWarnings(Common::Array<Common::String> &out);
	/** takeTtfWarnings() and warning() for each line (the engines call it where text is measured or drawn); the lines reported so far count. */
	void reportTtfWarnings();
	uint getTtfWarningsReported() const { return _ttfReported; }
	uint getCount() const { return _faces.size(); }
	/**
	 * The bits per pixel of the face @p ref names, read through a streamed open that is closed again: nothing is cached or
	 * read whole (a caller that only asks whether a face has coverage must not pay the face's memory). 0 when it cannot be opened.
	 */
	uint probeBpp(const HiResFaceRef &ref);
	/**
	 * Whether the face @p ref names draws anti-aliased coverage (bpp > 1), read the way probeBpp reads it: nothing is cached
	 * and no face is read whole. False when it cannot be opened.
	 */
	bool isCoverage(const HiResFaceRef &ref) { return probeBpp(ref) > 1; }
	/**
	 * Reads the glyphs of the characters the map's [preload] lists for @p ref's face name once (a streamed face only), so
	 * they sit in its block cache before the first line is drawn. A list that cannot be opened is one warning.
	 */
	void warm(SvfFace *face, const HiResFaceRef &ref, const HiResMap &map, Common::Array<Common::String> &warnings);

private:
	HiResFiles &_files;
	uint32 _wholeLimit;
	Common::HashMap<Common::String, SvfFace *> _faces; ///< by HiResFaceRef::key(); nullptr: failed
	Common::HashMap<Common::String, bool> _warmed;     ///< faces whose [preload] list was read
	uint _ttfReported;
	TtfLibrary *_ttf;                                  ///< made on first use; owns every TtfFace and sized face
	Common::HashMap<Common::String, TtfFace *> _ttfFaces; ///< by HiResFaceRef::key(); nullptr: failed
};

/**
 * One engine font id drawn in hi-res: the id plan's chains opened as
 * HiResSourceChains, and text drawn one code point at a time into a TextPlane.
 * Advances, pen and baseline are hi-res pixels.
 */
class HiResFontSet : Common::NonCopyable {
public:
	HiResFontSet();
	~HiResFontSet();

	/**
	 * Opens @p plan's chains through @p faces (replacing any chains the set held). The faces belong to @p faces, which
	 * must outlive the set. False when the id chain has no face that opens and is not original.
	 */
	bool build(const HiResIdPlan &plan, const HiResMap &map, HiResFaceCache &faces, Common::Array<Common::String> &warnings,
	           const HiResBuildParams &params = HiResBuildParams());
	/** What build() did that a user may want to know but that is not wrong (a chain fitted to the cell); once per set. */
	const Common::Array<Common::String> &getNotes() const { return _notes; }
	/**
	 * Adds a chain of SVF faces (tests, callers with faces of their own) as a chain of one SVF run; the set deletes @p chain
	 * with DisposeAfterUse::YES. A chain without faces becomes a chain without sources.
	 */
	void addChain(SvfChain *chain, bool original, DisposeAfterUse::Flag dispose);
	/** Adds a chain of sources; the set owns it. */
	void addChain(HiResSourceChain *chain, bool original);
	void setRules(const HiResIdPlan &plan) { _plan = plan; }
	const HiResIdPlan &getPlan() const { return _plan; }

	uint getChainCount() const { return _chains.size(); }
	const HiResSourceChain *getChain(uint i) const { return _chains[i]; }
	/** Any chain has an anti-aliased (bpp > 1) source. */
	bool hasCoverage() const;
	int getAscent() const;
	int getDescent() const;
	int getShift() const { return _plan.shift; }

	/** The chain that draws @p cp, or -1 when the game's own font does. */
	int route(uint32 cp) const;
	int getAdvance(uint32 cp, const HiResOriginalFont *original = nullptr) const;
	/** The pen's travel over @p len bytes of UTF-8. */
	int measure(const char *text, uint32 len, const HiResOriginalFont *original = nullptr) const;

	/** Draws @p cp in @p index with its baseline at @p yBaseline; returns the advance. */
	int drawChar(uint32 cp, int x, int yBaseline, TextPlane &plane, byte index, const Common::Rect *clip = nullptr,
	             const HiResOriginalFont *original = nullptr) const;
	/** Draws @p len bytes of UTF-8 from pen @p x; returns the pen after it. */
	int drawText(const char *text, uint32 len, int x, int yBaseline, TextPlane &plane, byte index,
	             const Common::Rect *clip = nullptr, const HiResOriginalFont *original = nullptr) const;

	enum { kSyllableCacheSlots = 64 };

private:
	void clearChains();
	uint32 substitute(uint32 cp, int chain) const;
	bool hasReplacement() const;

	HiResIdPlan _plan;
	Common::Array<HiResSourceChain *> _chains;
	Common::Array<bool> _original;
	Common::Array<Common::String> _notes;
};

/** TextLayout's metrics over a font set: advances in hi-res pixels. */
class HiResFontMetrics : public LayoutMetrics {
public:
	HiResFontMetrics(const HiResFontSet &set, const HiResOriginalFont *original = nullptr) : _set(set), _original(original) {}
	int advance(uint32 cp) override;

private:
	const HiResFontSet &_set;
	const HiResOriginalFont *_original;
};

/** One code point of UTF-8 at @p p (p < end): its bytes (>= 1); @p invalid for a bad sequence (one byte). */
int decodeUtf8(const char *p, const char *end, uint32 &cp, bool &invalid);

} // End of namespace Graphics

#endif
