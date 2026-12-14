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

#ifndef AGI_RGB_SCREEN_H
#define AGI_RGB_SCREEN_H

#include "common/list.h"
#include "common/noncopyable.h"
#include "common/scummsys.h"
#include "graphics/pixelformat.h"
#include "graphics/hires_text/hires_options.h"
#include "graphics/hires_text/text_compose.h"

namespace Agi {

/**
 * The RGB copy of AGI's CLUT8 display (FONT-APPLY-PLAN E2 phase A1), the back buffer of a Korean AGI game whose screen is RGB.
 * AGI keeps drawing into its CLUT8 display buffer (EGA or other palette indices); the rectangles it hands to the backend are
 * converted here, through the palette AGI set, into pixels of the screen format, and that buffer is what the backend gets. The
 * pixel is what the backend would show for the index on a CLUT8 screen with that palette (PixelFormat::RGBToColor), so the RGB
 * screen and the CLUT8 screen show the same picture. Paid only on an RGB screen: 640x400x2 = 500 KB (x4 on a 32 bit screen).
 */
class RgbBackBuffer : Common::NonCopyable {
public:
	RgbBackBuffer();
	~RgbBackBuffer();

	/** A zeroed buffer of @p width x @p height pixels of @p format (2 or 4 bytes a pixel); false (and inactive) otherwise. */
	bool create(int width, int height, const Graphics::PixelFormat &format);
	void free();
	bool isActive() const { return _data != nullptr; }

	/**
	 * Converts the rectangle (x, y, w, h) of @p frame (CLUT8, the buffer's size, so the pitch is its width) with @p paletteRGB
	 * (256 entries of 3 bytes, 8 bit each). The rectangle is clipped to the buffer; nothing else is written. No-op when inactive.
	 */
	void convertRect(const byte *frame, int width, int x, int y, int w, int h, const byte *paletteRGB);

	/**
	 * The valid @p cells inside the rectangle (clipped) composed over what convertRect() wrote there: blend(text colour over background
	 * colour by the cell's coverage), in the screen format's channels. Call after convertRect() of the same rectangle.
	 */
	void composeCells(const class CoverageCells &cells, int x, int y, int w, int h, const byte *paletteRGB);
	/** kBlend (default): coverage blends the text colour in; kThreshold (blend=off): the text colour at coverage >= 128. */
	void setComposeMode(Graphics::TextCompose::Mode mode) { _mode = mode; }

	/** Whether the compose table was made (2 byte formats). */
	bool hasBlendTable() const { return _blend != nullptr; }

	const byte *data() const { return _data; }
	/** The first byte of pixel (x, y), the pointer copyRectToScreen() takes with pitch(). */
	const byte *pixelPtr(int x, int y) const { return _data + y * _pitch + x * _format.bytesPerPixel; }
	int pitch() const { return _pitch; }
	int width() const { return _w; }
	int height() const { return _h; }
	const Graphics::PixelFormat &format() const { return _format; }
	uint32 byteSize() const { return _data ? (uint32)_pitch * (uint32)_h : 0; }

private:
	byte *_data;
	int _w, _h, _pitch;
	Graphics::PixelFormat _format;
	Graphics::TextCompose::Mode _mode;
	Graphics::TextCompose::Blend16 *_blend; ///< made at create() for the 2 byte formats: the compose reuses it, nothing is allocated per present
};

/**
 * The coverage of the 16x16 text cells on the 16 pixel grid of the display (E2 phase A2): per cell the 256 coverage values of
 * the glyph (anti-aliased, no cut at 128) and the text and background palette INDICES. AGI's CLUT8 display keeps the 1 bpp
 * stencil of every glyph as before; on an RGB screen a cell that is still valid is composed over it when its rectangle is
 * presented: blend(text colour over background colour, coverage). Invert (XOR) swaps the two colours (coverage 255 - c), the
 * greyed menu (OR) forces the pattern pixels to the text colour (coverage 255): effective() folds both into the stored values.
 *
 * A3: anything else that writes display pixels of a cell must call invalidate() (GfxMgr's writers do), which drops the cell; the
 * display's own pixels then show. A glyph at a position off the grid (a SystemUI string) is not kept: its stencil shows.
 * The cells come from ONE pool allocated at create() (default: one per grid position, 1000 for the 40x25 text screen, ~252 KB,
 * the grid 4 KB, 8 KB on a 64 bit host): no malloc or free per glyph (DOS: no allocation under cli, no heap fragmentation), a
 * deterministic cost, and an explicit failure: create() returns false when the pool cannot be had, and a store with the pool used
 * up returns false (the stencil shows) and is counted (poolMisses()). A smaller pool is an option for a smaller budget.
 */
class CoverageCells : Common::NonCopyable {
public:
	enum { kCell = 16 };
	struct Cell {
		byte cov[kCell * kCell];
		byte fg, bg;
	};

	CoverageCells();
	~CoverageCells();

	/**
	 * A grid for a @p width x @p height display (rounded up to whole cells) and a pool of @p poolCells cells (0: one per grid
	 * position); false when either cannot be allocated.
	 */
	bool create(int width, int height, uint poolCells = 0);
	void free();
	bool isActive() const { return _grid != nullptr; }

	/**
	 * Keeps the cell at display position (@p x, @p y) with the effective coverage @p cov (256 values, row by row). True when kept;
	 * false when (x, y) is off the 16 grid or off the display: then the cells it overlaps are dropped (their pixels are written)
	 * and the caller's stencil is what shows.
	 */
	bool store(int x, int y, const byte *cov, byte fg, byte bg);
	/** Drops every cell that has a pixel in the rectangle (clipped to the display; empty or outside: nothing). */
	void invalidate(int x, int y, int w, int h);
	void invalidateAll();
	/** The cell with its origin at grid position (@p cx, @p cy), null when none is valid. */
	const Cell *cellAt(int cx, int cy) const;
	uint count() const { return _count; }
	/** How many stores found the pool used up (the glyph then shows its stencil). */
	uint poolMisses() const { return _misses; }
	int cols() const { return _cols; }
	int rows() const { return _rows; }
	/** The bytes held: the grid and the cells in it. */
	uint32 byteSize() const { return _grid ? (uint32)(_cols * _rows * sizeof(Cell *)) + _poolSize * (uint32)(sizeof(Cell) + sizeof(uint)) : 0; }

	/**
	 * The effective coverage of a stencil draw: @p cov with invert (@p transformXOR nonzero: 255 - c) and the greyed look
	 * (@p transformOR: 0x55 or 0xAA per 8x8 font row, which is 2 display rows; the pattern pixels become 255), the order of
	 * AGI's stencil path. @p out may be @p cov.
	 */
	static void effective(const byte *cov, byte transformXOR, byte transformOR, byte *out);
	/**
	 * Whether the 1 bpp stencil of AGI's draw has the text colour at (@p cx, @p cy) of the cell: the glyph's cut @p row (bit 15 the
	 * leftmost pixel), inverted by @p transformXOR, forced by the greyed pattern @p transformOR. The one rule GfxMgr paints the CLUT8
	 * display with (so effective() >= 128 and the stencil cannot drift apart: a test compares them).
	 */
	static bool stencilPixel(uint16 row, int cx, int cy, byte transformXOR, byte transformOR);

private:
	Cell *takeCell();
	Cell **_grid;
	Cell *_pool;
	uint *_free;       ///< indices of the pool's free cells (a stack)
	uint _poolSize, _freeTop, _misses;
	int _w, _h, _cols, _rows;
	uint _count;
};

/**
 * What GfxMgr does on an RGB screen, without the engine around it (so the host tests can run it): the screen format to ask the
 * backend for, the back buffer, the palette in force, and the two operations AGI's drawing reaches the screen through. The
 * display stays CLUT8 in GfxMgr; the presenter converts a rectangle of it and hands the converted pixels to a Sink (the
 * backend's copyRectToScreen).
 */
class RgbPresenter : Common::NonCopyable {
public:
	class Sink {
	public:
		virtual ~Sink() {}
		virtual void copyRect(const byte *pixels, int pitch, int x, int y, int w, int h) = 0;
	};

	/**
	 * The list to hand initGraphics() for @p target: the backend's own format of that target (else of another RGB target,
	 * Graphics::hiResPickScreenFormat), one entry because initGraphics() takes the first format the BACKEND likes from a list.
	 * False (and an empty list: a CLUT8 screen) for a CLUT8 target or a backend with no RGB format.
	 */
	static bool formatRequest(Graphics::HiResRenderTarget target, const Common::List<Graphics::PixelFormat> &supported,
	                          Common::List<Graphics::PixelFormat> &out);

	/** @p poolCells: CoverageCells::create()'s pool size (0: one cell per grid position). False when the buffer or the pool cannot be had. */
	bool create(int width, int height, const Graphics::PixelFormat &format, uint poolCells = 0) {
		_palette = nullptr;
		_cells.free();
		if (_buffer.create(width, height, format) && _cells.create(width, height, poolCells))
			return true;
		free(); // nothing half-created: the caller may fall back to a CLUT8 screen
		return false;
	}
	void free() { _buffer.free(); _cells.free(); _palette = nullptr; }
	bool isActive() const { return _buffer.isActive(); }
	const RgbBackBuffer &buffer() const { return _buffer; }
	/** The back buffer's bytes (the cells, one pool allocated at create(), are counted by cellBytes()). */
	uint32 byteSize() const { return _buffer.byteSize(); }
	uint32 cellBytes() const { return _cells.byteSize(); }
	uint cellCount() const { return _cells.count(); }
	uint cellPoolMisses() const { return _cells.poolMisses(); }

	/** CoverageCells::store(): a glyph's cell (effective coverage, text and background index); false: the stencil shows. */
	bool storeCell(int x, int y, const byte *coverage, byte fg, byte bg) { return _cells.store(x, y, coverage, fg, bg); }
	/**
	 * A glyph was drawn into the 16x16 (@p w x @p h) cell at display (x, y). With the effective @p coverage it is kept (storeCell());
	 * without (AGI's own font: Latin, a space, a code point no face has) the display holds its pixels and the cells under it are
	 * dropped, with no clear needed first. Returns whether a cell is kept.
	 */
	bool glyphDrawn(int x, int y, int w, int h, const byte *coverage, byte fg, byte bg) {
		if (coverage)
			return _cells.store(x, y, coverage, fg, bg);
		_cells.invalidate(x, y, w, h);
		return false;
	}
	/** A pixel (2x2 when the display is upscaled) of the display was written outside a glyph (putPixelOnDisplay). */
	void pixelWritten(int x, int y, bool upscaled) { _cells.invalidate(x, y, upscaled ? 2 : 1, upscaled ? 2 : 1); }
	/** A3: something else wrote the display's pixels in the rectangle: the cells it touches are dropped. */
	void invalidate(int x, int y, int w, int h) { _cells.invalidate(x, y, w, h); }
	void invalidateAll() { _cells.invalidateAll(); }
	/** blend=off: composeMode(); applies to every present from now on. */
	void setComposeMode(Graphics::TextCompose::Mode mode) { _buffer.setComposeMode(mode); }

	/**
	 * The palette AGI set (256 x 3 bytes, kept by the caller and read again on every call). An RGB screen has no palette to change
	 * under its pixels, so the whole display is converted again (the valid cells composed over it, by index: they follow the new
	 * palette) and handed to @p sink. This also presents what AGI drew into the display and had not copied out yet (on a CLUT8
	 * screen only the colours change). A3 does not remove that: the back buffer holds no indices, so the unpresented part cannot be
	 * told from the rest without a second CLUT8 copy (256 KB); the callers (picture show, text screen, redraw, AGIPAL) set the palette
	 * before they draw, which is why it does not show.
	 */
	void setPalette(const byte *paletteRGB, const byte *frame, int frameWidth, Sink &sink);
	/** The rectangle (clipped to the buffer) of @p frame converted through the palette in force and handed to @p sink. */
	void present(const byte *frame, int frameWidth, int x, int y, int w, int h, Sink &sink);

private:
	RgbBackBuffer _buffer;
	CoverageCells _cells;
	const byte *_palette;
};

} // End of namespace Agi

#endif
