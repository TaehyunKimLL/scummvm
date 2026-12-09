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

#include "common/noncopyable.h"
#include "common/scummsys.h"
#include "graphics/pixelformat.h"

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
};

} // End of namespace Agi

#endif
