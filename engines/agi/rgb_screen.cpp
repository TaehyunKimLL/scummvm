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

#include "agi/rgb_screen.h"

#include "common/algorithm.h"

#include "graphics/hires_text/text_compose.h"

namespace Agi {

RgbBackBuffer::RgbBackBuffer() : _data(nullptr), _w(0), _h(0), _pitch(0), _mode(Graphics::TextCompose::kBlend), _blend(nullptr) {
}

RgbBackBuffer::~RgbBackBuffer() {
	free();
}

bool RgbBackBuffer::create(int width, int height, const Graphics::PixelFormat &format) {
	free();
	if (width <= 0 || height <= 0 || (format.bytesPerPixel != 2 && format.bytesPerPixel != 4))
		return false;
	_data = (byte *)calloc((size_t)width * (size_t)height, format.bytesPerPixel);
	if (!_data)
		return false;
	_w = width;
	_h = height;
	_pitch = width * format.bytesPerPixel;
	_format = format;
	if (Graphics::TextCompose::Blend16::supports(format))
		_blend = new Graphics::TextCompose::Blend16(format); // (a failure leaves null: putText() then falls back to blendPixel() per pixel)
	return true;
}

void RgbBackBuffer::free() {
	delete _blend;
	_blend = nullptr;
	::free(_data);
	_data = nullptr;
	_w = _h = _pitch = 0;
}

void RgbBackBuffer::convertRect(const byte *frame, int width, int x, int y, int w, int h, const byte *paletteRGB) {
	if (!_data || !frame || !paletteRGB)
		return;
	const int x0 = MAX(x, 0), y0 = MAX(y, 0);
	const int x1 = MIN(x + w, _w), y1 = MIN(y + h, _h);
	if (x1 <= x0 || y1 <= y0)
		return;
	for (int row = y0; row < y1; ++row)
		Graphics::TextCompose::convertSpan(_data + row * _pitch + x0 * _format.bytesPerPixel, _format, frame + row * width + x0,
		                                   nullptr, nullptr, x1 - x0, paletteRGB, Graphics::TextCompose::kStamp);
}

void RgbBackBuffer::composeCells(const CoverageCells &cells, int x, int y, int w, int h, const byte *paletteRGB) {
	if (!_data || !cells.isActive() || !cells.count() || !paletteRGB)
		return;
	const int x0 = MAX(x, 0), y0 = MAX(y, 0);
	const int x1 = MIN(x + w, _w), y1 = MIN(y + h, _h);
	if (x1 <= x0 || y1 <= y0)
		return;
	const int k = CoverageCells::kCell;
	for (int cy = y0 / k; cy <= (y1 - 1) / k; ++cy) {
		for (int cx = x0 / k; cx <= (x1 - 1) / k; ++cx) {
			const CoverageCells::Cell *cell = cells.cellAt(cx, cy);
			if (!cell)
				continue;
			const int px0 = MAX(x0, cx * k), px1 = MIN(x1, cx * k + k);
			const int n = px1 - px0;
			byte background[k], text[k];
			memset(background, cell->bg, k);
			memset(text, cell->fg, k);
			for (int row = MAX(y0, cy * k); row < MIN(y1, cy * k + k); ++row)
				Graphics::TextCompose::convertSpan(_data + row * _pitch + px0 * _format.bytesPerPixel, _format, background, text,
				                                   cell->cov + (row - cy * k) * k + (px0 - cx * k), n, paletteRGB,
				                                   _mode, _mode == Graphics::TextCompose::kBlend ? _blend : nullptr);
		}
	}
}

// The default pool must stay under the DOS heap's large-block threshold (backends/platform/dos/dos-heap.cpp, 262,144 B): it
// is then carved from the heap and its pages are committed when a cell is first used, not at create(). One byte more a cell
// would move it into a DPMI block of its own (docs/korean/agi-rgb.md section 3).
static_assert(sizeof(CoverageCells::Cell) * (640 / 16) * (400 / 16) < 262144, "the default cell pool crosses the DOS large-block threshold");

CoverageCells::CoverageCells() : _grid(nullptr), _pool(nullptr), _free(nullptr), _poolSize(0), _freeTop(0), _misses(0), _w(0), _h(0),
	_cols(0), _rows(0), _count(0) {
}

CoverageCells::~CoverageCells() {
	free();
}

bool CoverageCells::create(int width, int height, uint poolCells) {
	free();
	if (width <= 0 || height <= 0)
		return false;
	const int cols = (width + kCell - 1) / kCell, rows = (height + kCell - 1) / kCell;
	const uint pool = poolCells ? poolCells : (uint)(cols * rows);
	_grid = (Cell **)calloc((size_t)cols * (size_t)rows, sizeof(Cell *));
	_pool = (Cell *)malloc((size_t)pool * sizeof(Cell));
	_free = (uint *)malloc((size_t)pool * sizeof(uint));
	if (!_grid || !_pool || !_free) {
		::free(_grid);
		::free(_pool);
		::free(_free);
		_grid = nullptr;
		_pool = nullptr;
		_free = nullptr;
		return false;
	}
	_cols = cols;
	_rows = rows;
	_w = width;
	_h = height;
	_poolSize = pool;
	_freeTop = pool;
	for (uint i = 0; i < pool; ++i)
		_free[i] = pool - 1 - i;
	_misses = 0;
	return true;
}

void CoverageCells::free() {
	::free(_grid);
	::free(_pool);
	::free(_free);
	_grid = nullptr;
	_pool = nullptr;
	_free = nullptr;
	_w = _h = _cols = _rows = 0;
	_poolSize = _freeTop = _misses = 0;
	_count = 0;
}

CoverageCells::Cell *CoverageCells::takeCell() {
	if (!_freeTop) {
		++_misses;
		return nullptr;
	}
	return &_pool[_free[--_freeTop]];
}

bool CoverageCells::store(int x, int y, const byte *cov, byte fg, byte bg) {
	if (!_grid)
		return false;
	if (x < 0 || y < 0 || x % kCell || y % kCell || x >= _w || y >= _h) {
		invalidate(x, y, kCell, kCell); // the glyph writes pixels of other cells' territory: drop what it overwrote
		return false;
	}
	Cell *&slot = _grid[(y / kCell) * _cols + x / kCell];
	if (!slot) {
		slot = takeCell();
		if (!slot)
			return false; // pool used up: the stencil shows
		++_count;
	}
	memcpy(slot->cov, cov, sizeof(slot->cov));
	slot->fg = fg;
	slot->bg = bg;
	return true;
}

void CoverageCells::invalidate(int x, int y, int w, int h) {
	if (!_grid || !_count || w <= 0 || h <= 0)
		return;
	const int x0 = MAX(x, 0), y0 = MAX(y, 0);
	const int x1 = MIN(x + w, _w), y1 = MIN(y + h, _h);
	if (x1 <= x0 || y1 <= y0)
		return;
	for (int cy = y0 / kCell; cy <= (y1 - 1) / kCell; ++cy)
		for (int cx = x0 / kCell; cx <= (x1 - 1) / kCell; ++cx) {
			Cell *&slot = _grid[cy * _cols + cx];
			if (slot) {
				_free[_freeTop++] = (uint)(slot - _pool);
				slot = nullptr;
				--_count;
			}
		}
}

void CoverageCells::invalidateAll() {
	if (!_grid || !_count)
		return;
	for (int i = 0; i < _cols * _rows; ++i)
		if (_grid[i]) {
			_free[_freeTop++] = (uint)(_grid[i] - _pool);
			_grid[i] = nullptr;
		}
	_count = 0;
}

const CoverageCells::Cell *CoverageCells::cellAt(int cx, int cy) const {
	return (_grid && cx >= 0 && cy >= 0 && cx < _cols && cy < _rows) ? _grid[cy * _cols + cx] : nullptr;
}

bool CoverageCells::stencilPixel(uint16 row, int cx, int cy, byte transformXOR, byte transformOR) {
	const byte orPattern = transformOR ? (((cy >> 1) & 1) ? (byte)(transformOR ^ 0xFF) : transformOR) : 0;
	bool on = (row & (0x8000 >> cx)) != 0;
	if (transformXOR)
		on = !on;
	if (orPattern & (0x80 >> ((cx >> 1) & 7)))
		on = true;
	return on;
}

void CoverageCells::effective(const byte *cov, byte transformXOR, byte transformOR, byte *out) {
	for (int cy = 0; cy < kCell; ++cy) {
		const byte orPattern = transformOR ? (((cy >> 1) & 1) ? (byte)(transformOR ^ 0xFF) : transformOR) : 0;
		for (int cx = 0; cx < kCell; ++cx) {
			byte c = cov[cy * kCell + cx];
			if (transformXOR)
				c = (byte)(255 - c);
			if (orPattern & (0x80 >> ((cx >> 1) & 7)))
				c = 255;
			out[cy * kCell + cx] = c;
		}
	}
}

bool RgbPresenter::formatRequest(Graphics::HiResRenderTarget target, const Common::List<Graphics::PixelFormat> &supported,
                                 Common::List<Graphics::PixelFormat> &out) {
	out.clear();
	Graphics::PixelFormat wanted;
	if (target == Graphics::kHiResTargetClut8 || target == Graphics::kHiResTargetAuto ||
	    !Graphics::hiResPickScreenFormat(target, supported, wanted))
		return false;
	out.push_back(wanted);
	return true;
}

void RgbPresenter::setPalette(const byte *paletteRGB, const byte *frame, int frameWidth, Sink &sink) {
	_palette = paletteRGB;
	if (_buffer.isActive())
		present(frame, frameWidth, 0, 0, _buffer.width(), _buffer.height(), sink);
}

void RgbPresenter::present(const byte *frame, int frameWidth, int x, int y, int w, int h, Sink &sink) {
	if (!_buffer.isActive() || !_palette)
		return;
	const int x0 = MAX(x, 0), y0 = MAX(y, 0);
	const int x1 = MIN(x + w, _buffer.width()), y1 = MIN(y + h, _buffer.height());
	if (x1 <= x0 || y1 <= y0)
		return;
	_buffer.convertRect(frame, frameWidth, x0, y0, x1 - x0, y1 - y0, _palette);
	_buffer.composeCells(_cells, x0, y0, x1 - x0, y1 - y0, _palette);
	sink.copyRect(_buffer.pixelPtr(x0, y0), _buffer.pitch(), x0, y0, x1 - x0, y1 - y0);
}

} // End of namespace Agi
