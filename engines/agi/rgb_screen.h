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

	bool create(int width, int height, const Graphics::PixelFormat &format) { _palette = nullptr; return _buffer.create(width, height, format); }
	void free() { _buffer.free(); _palette = nullptr; }
	bool isActive() const { return _buffer.isActive(); }
	const RgbBackBuffer &buffer() const { return _buffer; }
	uint32 byteSize() const { return _buffer.byteSize(); }

	/**
	 * The palette AGI set (256 x 3 bytes, kept by the caller and read again on every call). An RGB screen has no palette to change
	 * under its pixels, so the whole display is converted again and handed to @p sink. This also presents what AGI drew into the
	 * display and had not copied out yet (on a CLUT8 screen only the colours change): the callers set the palette before they draw.
	 */
	void setPalette(const byte *paletteRGB, const byte *frame, int frameWidth, Sink &sink);
	/** The rectangle (clipped to the buffer) of @p frame converted through the palette in force and handed to @p sink. */
	void present(const byte *frame, int frameWidth, int x, int y, int w, int h, Sink &sink);

private:
	RgbBackBuffer _buffer;
	const byte *_palette;
};

} // End of namespace Agi

#endif
