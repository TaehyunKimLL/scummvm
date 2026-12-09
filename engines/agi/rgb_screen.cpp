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

RgbBackBuffer::RgbBackBuffer() : _data(nullptr), _w(0), _h(0), _pitch(0) {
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
	return true;
}

void RgbBackBuffer::free() {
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
	sink.copyRect(_buffer.pixelPtr(x0, y0), _buffer.pitch(), x0, y0, x1 - x0, y1 - y0);
}

} // End of namespace Agi
