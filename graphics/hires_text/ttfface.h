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

#ifndef GRAPHICS_HIRES_TEXT_TTFFACE_H
#define GRAPHICS_HIRES_TEXT_TTFFACE_H

#include "common/array.h"
#include "common/noncopyable.h"
#include "common/rect.h"
#include "common/stream.h"
#include "common/str.h"
#include "common/types.h"

namespace Graphics {

/**
 * TrueType/OpenType faces for the hi-res text (docs/korean/plans/P10-truetype-opentype.md, 3.2 and 3.3): one FreeType library per
 * HiResFaceCache, the faces it opened, and the sized faces (a face at one pixel size) every HiResFontSet shares. No FreeType type
 * appears here. Without FreeType (USE_FREETYPE2 unset, or a FreeType older than 2.9) the same classes link and fail: no face
 * opens, no sized face exists, every query answers 0.
 */

/** How a face's outlines are hinted (3.3). */
enum HiResHinting { kHiResHintNormal = 0, kHiResHintLight, kHiResHintNone };

/**
 * The advance FreeType's linear advance @p linear (16.16 px) gives, as mkfont rounds it (Python round(): half to even), independent
 * of hinting (3.3). Pure; every build.
 */
int hiResTtfRoundAdvance(int32 linear);

/**
 * Copies the @p rows x @p width bytes of an 8-bit bitmap of FreeType's @p pitch (signed: negative when the bottom row comes first,
 * @p buffer then being the start of the memory) into @p out, top row first. Pure; every build.
 */
void hiResTtfCopyRows(const byte *buffer, int rows, int width, int pitch, byte *out);

class TtfSizedFace;

/** One opened face of a file (a collection holds several). Owned by its TtfLibrary. */
class TtfFace : Common::NonCopyable {
public:
	~TtfFace();

	const Common::String &getName() const { return _name; }
	/** The file the face came from (a base name, for the log); empty: not told. */
	const Common::String &getFileName() const { return _file; }
	void setFileName(const Common::String &file) { _file = file; }
	/** The glyph the face has for @p cp: 0 for none. 0 is .notdef, which is never drawn. */
	uint32 glyphIndex(uint32 cp) const;
	/** Faces in the file (1 unless it is a collection). */
	int getFaceCount() const { return _faceCount; }

private:
	friend class TtfLibrary;
	friend class TtfSizedFace;
	struct Impl;
	TtfFace(const Common::String &name);

	Common::String _name, _file;
	int _faceCount;
	Impl *_impl;
};

/**
 * A face at one pixel size, hinting and cell: its metrics, advances and a bounded cache of rasterised glyphs. Owned by its
 * TtfLibrary; every font set that needs the same (face, size, hinting, height, ascent) gets the same object.
 */
class TtfSizedFace : Common::NonCopyable {
public:
	~TtfSizedFace();

	int getPixelSize() const { return _px; }
	/** The cell height and the baseline row in it (the descent is the difference). */
	int getCellHeight() const { return _height; }
	int getAscent() const { return _ascent; }
	HiResHinting getHinting() const;
	int getDescent() const { return _height - _ascent; }
	/** max(pixel size, advance of U+AC00 where the face has it): not FreeType's max_advance. */
	int getMaxCellWidth() const { return _maxWidth; }

	bool has(uint32 cp) const;
	/** The linear advance of @p cp in px, rounded half to even (hiResTtfRoundAdvance()); 0 where the face has no glyph or the load failed. */
	int getAdvance(uint32 cp);
	/** True once the glyph of @p cp failed to load or render (counted in getFailedCount()); false for a code point the face lacks. */
	bool isFailed(uint32 cp) const;
	/** True when the glyph failed before its advance was answered: the source then advances its missing advance (an answered advance never changes). */
	bool advanceFailed(uint32 cp) const;
	/**
	 * Draws the glyph of @p cp with its pen at (@p x, @p yBaseline), ink at the pen plus the glyph's own bearings (not clipped
	 * to the cell), through @p plot on a @p w x @p h area clipped to @p clip. Draws nothing, and returns false, for a code point
	 * the face has no glyph for (.notdef is never loaded) and for a glyph that failed.
	 */
	bool draw(uint32 cp, int x, int yBaseline, int w, int h, void (*plot)(void *ctx, int16 x, int16 y, uint8 coverage), void *ctx,
	          const Common::Rect *clip);

	/** Glyphs rasterised so far (a cache hit is not one), glyph loads for an advance, and glyphs that failed. */
	uint32 getRenderCount() const { return _renders; }
	uint32 getAdvanceLoads() const { return _advanceLoads; }
	uint32 getFailedCount() const { return _failed; }
	/** Bytes this face's cached glyphs hold against the library's budget. */
	uint32 getCachedBytes() const;

private:
	friend class TtfLibrary;
	struct Impl;
	TtfSizedFace(int px, int height);
	/** Remembers glyph @p glyph as failed (FreeType error @p err): counted, not retried, one warning per face. */
	void fail(uint32 glyph, int err);

	int _px, _height, _ascent, _maxWidth;
	uint32 _renders, _advanceLoads, _failed;
	Impl *_impl;
};

/** The FreeType library of a face cache, with the faces and sized faces it made, and the raster budget they share. */
class TtfLibrary : Common::NonCopyable {
public:
	enum { kDefaultBudget = 4 * 1024 * 1024 };

	/** FreeType is compiled in and is 2.9.0 or newer: a library can exist and faces can open. */
	static bool isBuilt();

	explicit TtfLibrary(uint32 rasterBudget = kDefaultBudget);
	/** Deletes the sized faces, then the faces, then the library (3.2 "Lifetime"). */
	~TtfLibrary();

	/** The library started (always false without FreeType). */
	bool isReady() const;
	/** FreeType's version, "2.13.2"; empty without FreeType. */
	Common::String getVersion() const;
	/** The module properties the library pinned (3.2): the TrueType interpreter version (40) and CFF stem darkening off (1); -1 when not set. */
	int getInterpreterVersion() const;
	int getNoStemDarkening() const;

	/**
	 * Opens face @p index of the font @p stream holds (the library takes the stream; @p whole reads it into memory, at most 16 MB).
	 * nullptr with @p error set on failure: a read error, not a font, a bad index (`face index N: the file has M faces`), no
	 * Unicode cmap (`no Unicode cmap`), a font that is not scalable. The face is owned by the library.
	 */
	TtfFace *openFace(Common::SeekableReadStream *stream, const Common::String &name, int index, bool whole, Common::String &error);

	/**
	 * The face at @p px pixels (4..255 and not more than 1024), hinted by @p hinting, in a cell @p height rows tall whose baseline is row
	 * @p ascent (clamped to 1..height); @p ascent 0 chooses it the way mkfont does (ttf_ascent.h). @p height 0 is @p px. The same
	 * arguments give the same object. nullptr when the face cannot be sized.
	 */
	TtfSizedFace *sizedFace(TtfFace *face, int px, HiResHinting hinting, int height = 0, int ascent = 0);

	/** The budget and what the cached glyphs of every sized face hold now (3.3). */
	uint32 getBudget() const;
	uint32 getRasterBytes() const;
	/** The sized faces made so far (they are never freed while the library lives); measured in T4. */
	uint getSizedFaceCount() const;
	void setBudget(uint32 bytes);
	/** The warnings sized faces gave (one per face for a failed glyph) since the last call. */
	void takeWarnings(Common::Array<Common::String> &out);
	/**
	 * The lines the library logged since the last call, one per sized face when it is created (also given to debug()):
	 * "Hi-res text: face ko = NanumGothic-Bold.ttf #0 18 px (normal hinting, ascent 15, height 18, FreeType 2.13.2)".
	 */
	void takeLogLines(Common::Array<Common::String> &out);
	/** Whether the library keeps the sized-face log lines for takeLogLines() (tests only; off: they go to debug() and are not stored). */
	void setKeepLogLines(bool keep);

private:
	friend class TtfSizedFace;
	struct Impl;
	Impl *_impl;
};

} // End of namespace Graphics

#endif
