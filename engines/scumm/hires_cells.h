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

#ifndef SCUMM_HIRES_CELLS_H
#define SCUMM_HIRES_CELLS_H

#include "common/array.h"
#include "common/platform.h"
#include "common/rect.h"
#include "common/scummsys.h"

#include "graphics/pixelformat.h"

namespace Scumm {

/**
 * The pure part of SCUMM's 2x hi-res text (docs/korean/plans/P6b-scumm-s2.md): no engine, no file, no font. The engine
 * keeps upstream's layout (the 1x korean.fnt cells); a hi-res glyph is drawn inside the 2x box of the 1x cell.
 *
 * Where upstream draws a character decides what keeps it on screen:
 *
 * - into the text surface (dialogue: CHARSET_1 over a screen with two buffers). The text surface is 2x
 *   (_textSurfaceMultiplier = 2, the FM-Towns mechanism), so the glyph's palette indices go into it and every fill
 *   upstream already scales erases them. On an RGB screen a text cell keeps the coverage for the anti-aliased edges;
 *   it counts while the text surface still holds what was stamped in its box.
 * - into a 1x virtual screen (verbs, inventory, sentence line, dialogue choices, v6 strings: drawString() with
 *   ignoreCharsetMask, or a screen without two buffers). Upstream draws its own 1x glyph there (the signature,
 *   without the shadow) and a screen cell keeps the hi-res glyph with the 1x pixels before and after that glyph.
 *   While the screen still holds the "after" pixels the box is composited from "before" (doubled) plus the hi-res
 *   glyph; any change of the box (erased, redrawn, covered) drops the cell and upstream's 1x pixels show.
 */
namespace HiResS2 {

enum {
	kScale = 2,
	kMaxDecoration = 12,
	kMaxCells = 2048
};
/** CHARSET_MASK_TRANSPARENCY: no text in a text-surface pixel. */
static const byte kTransparent = 0xFD;

/** Whether a game takes 2x hi-res text: a Korean target whose text is UTF-8, SCUMM v4-v6, DOS, the option on. */
bool eligible(int version, Common::Platform platform, bool koreanUtf8, bool enabled);
/**
 * The text goes to the engine's own text layer (the 2x _textSurface the FM-Towns dual-layer screen composes over the
 * graphics layer, as for the Japanese text): no composite of ours, no cells, the screen stays the one the engine chose,
 * and the faces must be 1 bpp (the layer has 16 colours).
 */
bool usesTextLayer(int version, Common::Platform platform);
/** The 1x screen rect (rows relative to the virtual screen, @p topOffset = its topline when @p box2x is in text-surface rows) a hi-res box touches. */
Common::Rect dirtyRect1x(const Common::Rect &box2x, int topOffset);

/**
 * Whether @p box (1x buffer pixels) lies inside a screen buffer of @p rows rows of @p pitch bytes. The buffer of a scrolling
 * screen is linear (VirtScreen::getPixels() adds xstart, up to four pitches): x may pass the pitch.
 */
bool fitsBuffer(const Common::Rect &box, int pitch, int rows);

/**
 * The rect a transition copies (scrollEffect(), dissolveEffect()) cut to the screen's @p vsW x @p vsH logical pixels at
 * the source and the @p screenW x @p screenH screen at the destination (1x); false when nothing is left.
 */
bool clipCopy(int srcX, int srcTop, int dstX, int dstY, int &width, int &height, int vsW, int vsH, int screenW, int screenH);

/**
 * While an original GUI is up (saveSurfacesPreGUI()), the text saved before it shows where the GUI has not drawn: in
 * hi-res rows @p rows of @p text (the 2x text surface), a transparent pixel takes @p saved's pixel when the 1x screen pixel
 * under it (@p screenNow, @p screenRows rows; text row y is screen row (y - @p screenTop2x) / 2) is still @p screenSaved's. This replaces upstream's 1x stamp of the
 * text surface into the main screen, which is wrong at 2x.
 */
void mergeSavedText(byte *text, int textPitch, const Common::Rect &rows, const byte *saved, int savedPitch,
                    const byte *screenNow, int nowPitch, const byte *screenSaved, int savedScreenPitch, int screenTop2x,
                    int screenRows);

/** A @p w x @p h CLUT8 cursor @p scale times (@p dst: w * scale x h * scale bytes). */
void scaleCursor(const byte *src, int w, int h, int scale, byte *dst);

/** @p r at kScale. */
inline Common::Rect scaleRect(const Common::Rect &r) {
	return Common::Rect(r.left * kScale, r.top * kScale, r.right * kScale, r.bottom * kScale);
}

/**
 * Pen x and baseline of a glyph of @p advance in @p box (hi-res): centred across; the line (@p ascent + @p descent)
 * centred down (a line taller than the box starts at its top). shift= is added by the font set.
 */
void placeGlyph(const Common::Rect &box, int advance, int ascent, int descent, int &x, int &baseline);

/**
 * The decoration of a korean.fnt shadow kind (byte 1 of the file, drawBits1Kor()) in hi-res offsets: 1 none, 2 a
 * drop shadow to the south-east, 3 an outline and a drop to the south-west, anything else an outline. Returns how
 * many offsets (at most kMaxDecoration) were written.
 */
uint decorationOffsets(int shadowKind, Common::Point *out);

/**
 * The row under the lowest ink of a SCUMM charset glyph of @p bpp bits a pixel, @p w x @p h, in the bit stream of
 * drawBitsN() (rows not byte aligned); -1 without ink. Reads no byte past the glyph's bits.
 */
int charsetInkBottom(const byte *src, int bpp, int w, int h);

/** 1 bpp rows (most significant bit leftmost, (w + 7) / 8 bytes a row) drawn doubled in @p color, clipped. */
void drawBits1Doubled(byte *dst, int pitch, int dstW, int dstH, int x2, int y2, const byte *src, int w, int h, byte color);
/** A SCUMM charset glyph of @p bpp (1, 2, 4, 8) bits a pixel drawn doubled through @p cmap; 0 is transparent; clipped. */
void drawBitsNDoubled(byte *dst, int pitch, int dstW, int dstH, int x2, int y2, const byte *src, int bpp, int w, int h,
                      const byte *cmap);

/** A hi-res glyph: two coverage layers over @p area, the decoration under the glyph. */
struct GlyphLayer {
	GlyphLayer() : fgIndex(0), shadowIndex(0), hasShadow(false) {}
	Common::Rect area;           ///< hi-res; text cells: text-surface pixels, screen cells: the screen's buffer pixels at 2x
	Common::Array<byte> fg;      ///< coverage of the glyph, area.width() * area.height()
	Common::Array<byte> shadow;  ///< coverage of the decoration (empty without one)
	byte fgIndex;
	byte shadowIndex;
	bool hasShadow;

	void reset(const Common::Rect &a);
	byte fgAt(int x, int y) const { return fg[(y - area.top) * area.width() + x - area.left]; }
	byte shadowAt(int x, int y) const { return hasShadow ? shadow[(y - area.top) * area.width() + x - area.left] : 0; }
	/**
	 * The glyph stamped into a CLUT8 surface (text surface or a hi-res buffer) at threshold 128: the decoration, then
	 * the glyph. @p ox, @p oy: the surface pixel of area's top left.
	 */
	void stamp(byte *dst, int pitch, int dstW, int dstH, int ox, int oy) const;
};

/** Where the composite goes: CLUT8 (bytesPerPixel 1) or RGB through @p paletteRGB (256 x R, G, B). */
struct HiResOutput {
	HiResOutput() : paletteRGB(nullptr), colors(nullptr) {}
	Graphics::PixelFormat format;
	const byte *paletteRGB;
	const uint32 *colors;    ///< optional: the 256 palette colours in format (else computed per call)
	bool rgb() const { return format.bytesPerPixel > 1; }
};

/** One strip upstream sends to the screen (drawStripToScreen()), as the composite needs it. */
struct HiResStrip {
	HiResStrip() : screen(0), src(nullptr), srcPitch(0), bx(0), by(0), vsPixels(nullptr), vsPitch(0), vsW(0), vsH(0),
		text(nullptr), textPitch(0), textW(0), textH(0), tx(0), ty(0), w(0), h(0) {}
	int screen;              ///< the virtual screen number
	const byte *src;         ///< the strip's 1x pixels (top left)
	int srcPitch;
	int bx, by;              ///< the screen buffer position of src
	const byte *vsPixels;    ///< the whole screen buffer, for the screen cells' checks
	int vsPitch, vsW, vsH;   ///< vsH: rows of the buffer (a scrolling screen has more than it shows)
	const byte *text;        ///< the whole 2x text surface
	int textPitch, textW, textH;
	int tx, ty;              ///< the text-surface pixel at the strip's top left (2x)
	int w, h;                ///< 1x
};

/**
 * The hi-res glyphs on screen. Each cell checks itself pixel by pixel against what upstream holds now:
 *
 * - a screen cell's 1x pixel is damaged when it is ink (the signature changed it) and no longer the signature's colour,
 *   or background and no longer the colour it had before;
 * - a text cell's hi-res pixel is damaged when the text surface no longer holds what the stamp left there.
 *
 * A damaged pixel shows what upstream has there (its own pixels, doubled); the rest shows the hi-res glyph. A cell with
 * no undamaged ink left (erased, redrawn in another colour) is dropped. So a glyph partly covered or cut by upstream is
 * covered or cut at the same pixels, at 1x resolution.
 */
class HiResCellStore {
public:
	HiResCellStore() : _bytes(0) {}

	/**
	 * A glyph stamped into the text surface; its layer's area (hi-res, inside the surface) is the cell's box, and the
	 * surface's pixels there after the stamp (@p text, the whole surface) what it checks. Text cells it overlaps that
	 * have no undamaged ink left, or have the same box, are dropped.
	 */
	void addTextCell(const GlyphLayer &layer, const byte *text, int textPitch, int textW, int textH);
	/**
	 * A glyph whose 1x signature upstream drew into screen @p screen inside @p box (1x buffer pixels; the layer's area
	 * is its hi-res box): @p before and @p after are box.width() x box.height() pixels; @p vs (@p vsH rows of @p vsPitch,
	 * fitsBuffer()) the whole buffer now. A signature without ink is not kept. Cells of the screen it overlaps that
	 * were changed under it before it was drawn, have the same box or have no undamaged ink left are dropped.
	 * @p imprint: upstream also drew the glyph into the background buffer (_blitAlso), so it comes back whenever the
	 * screen is restored from there (an actor that passed over it): the cell is then kept, unused, once all its ink is
	 * damaged, and wakes only when ALL its ink is the signature's again (a real erase leaves it dormant for good, a
	 * coincident pixel does not bring the glyph back).
	 */
	void addScreenCell(int screen, const Common::Rect &box, const byte *before, const byte *after, const GlyphLayer &layer,
	                   const byte *vs, int vsPitch, int vsW, int vsH, bool imprint = false);
	void clear();
	/** Drops every cell but the screen cells of @p keepScreen (-1: every cell). */
	void clearExcept(int keepScreen);

	uint size() const { return _cells.size(); }
	/** Bytes the cells hold (pixels and coverage). */
	uint32 bytesHeld() const { return _bytes; }
	uint textCells() const;
	uint screenCells(int screen) const;

	/**
	 * Strip @p s into @p dst (hi-res, 2 * s.w x 2 * s.h pixels of @p out's format): the 1x pixels doubled, the text
	 * surface over them (CLUT8: keyed; RGB: the palette colour), then the cells it touches that still have ink (one
	 * that has none is dropped): screen cells put back their background under the ink and draw their glyph under the
	 * text surface, text cells (RGB only) blend their glyph's edges; damaged pixels are left as upstream has them.
	 */
	void composite(const HiResStrip &s, const HiResOutput &out, byte *dst, int dstPitch);

	/** Whether cell @p i still has undamaged ink against @p s (tests). */
	bool holds(uint i, const HiResStrip &s) const;

private:
	struct Cell {
		Cell() : text(false), imprint(false), dormant(false), screen(0) {}
		bool text;
		bool imprint;                  ///< screen: also drawn into the background buffer (kept while covered)
		bool dormant;                  ///< imprint: all ink was damaged once; wakes only when all of it is back
		int screen;
		Common::Rect box;              ///< text: hi-res text-surface pixels; screen: 1x buffer pixels
		Common::Array<byte> expected;  ///< text: the surface in the box after the stamp
		Common::Array<byte> before;    ///< screen: the box before the signature
		Common::Array<byte> after;     ///< screen: the box after it
		GlyphLayer layer;
		uint32 bytes() const;
	};
	void drop(uint i);
	bool holds(const Cell &c, const HiResStrip &s) const;
	bool allInkUndamaged(const Cell &c, const HiResStrip &s) const;
	/** Whether pixel (@p x, @p y) of @p c (its own coordinates: 1x buffer or hi-res text) is damaged in @p s. */
	static bool damaged(const Cell &c, const HiResStrip &s, int x, int y);
	static bool ink(const Cell &c, int x, int y);

	Common::Array<Cell> _cells;
	uint32 _bytes;
};

} // End of namespace HiResS2

} // End of namespace Scumm

#endif
