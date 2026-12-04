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

#include "common/config-manager.h"
#include "common/debug.h"
#include "common/language.h"
#include "common/system.h"

#include "engines/util.h"

#include "graphics/cursorman.h"

#include "scumm/charset.h"
#include "scumm/hires_text.h"
#include "scumm/scumm.h"

namespace Scumm {

// ---------------------------------------------------------------------------------------------------------------------
// The engine's side: called from one line each in upstream files (docs/korean/PATCHES.md).

void ScummEngine::setupHiResText() {
	delete _hiResText;
	_hiResText = nullptr;
	const bool modeOk = _renderMode != Common::kRenderCGA && _renderMode != Common::kRenderCGA_BW &&
	                    _renderMode != Common::kRenderHercA && _renderMode != Common::kRenderHercG &&
	                    _renderMode != Common::kRenderEGA;
	if (!modeOk || !HiResS2::eligible(_game.version, _game.platform, _koreanUtf8, true))
		return;
	ScummHiResText *h = new ScummHiResText();
	Common::Array<Common::String> notes;
	const uint32 offered = Graphics::hiResTargetsOffered(_system->getSupportedFormats());
	if (h->setup(ConfMan.getPath("path"), Common::getLanguageFolderCode(_language), offered, notes)) {
		_hiResText = h;
		_textSurfaceMultiplier = 2;
	} else {
		delete h;
	}
	for (uint i = 0; i < notes.size(); ++i)
		debug(1, "Hi-res text: %s", notes[i].c_str());
	debug(1, "Hi-res text: %s", _hiResText ? "on, 2x" : "off (korean.fnt at 1x)");
}

bool ScummEngine::hiResInitGraphics(int width, int height) {
	if (!_hiResText || !_hiResText->wantsRgb())
		return false;
	Graphics::PixelFormat wanted;
	if (!Graphics::hiResPickScreenFormat(_hiResText->getTarget(), _system->getSupportedFormats(), wanted))
		return false;
	initGraphics(width, height, &wanted);
	return true;
}

void ScummEngine::hiResScreenReady() {
	if (!_hiResText)
		return;
	Common::Array<Common::String> notes;
	_hiResText->setScreenFormat(_system->getScreenFormat(), notes);
	for (uint i = 0; i < notes.size(); ++i)
		debug(1, "Hi-res text: %s", notes[i].c_str());
	debug(1, "Hi-res text: screen %dx%d %s", _system->getWidth(), _system->getHeight(),
	      _hiResText->getScreenFormat().toString().c_str());
	// The engine keeps drawing 8-bit indices: only the composite knows the screen's format.
	_outputPixelFormat = Graphics::PixelFormat::createFormatCLUT8();
}

bool ScummEngine::hiResDrawStrip(VirtScreen *vs, int x, int y, int top, int width, int height) {
	return hiResCopyRect(vs, x, top, x, y, width, height);
}

bool ScummEngine::hiResCopyRect(VirtScreen *vs, int srcX, int srcTop, int dstX, int dstY, int width, int height) {
	if (!_hiResText || _textSurfaceMultiplier != 2)
		return false;
	// Screen transitions (scrollEffect(), dissolveEffect()) send a 1x rect to another place: the same composite, the text
	// surface of the destination.
	if (width <= 0 || height <= 0 || srcX < 0 || srcTop < 0 || srcTop + height > vs->h || dstX < 0 || dstY < 0 ||
	    (dstX + width) * 2 > _textSurface.w || (dstY + height) * 2 > _textSurface.h)
		return true;
	const int x = dstX, y = dstY, top = srcTop;
	const HiResS2::HiResOutput out = _hiResText->getOutput();
	const int bpp = out.format.bytesPerPixel;
	enum { kBand = 16 };
	byte *buf = _hiResText->getStripBuffer(width * 2 * kBand * 2 * bpp);
	HiResS2::HiResStrip s;
	s.screen = vs->number;
	s.srcPitch = vs->pitch;
	s.vsPixels = (const byte *)vs->getBasePtr(0, 0);
	s.vsPitch = vs->pitch;
	s.vsW = vs->pitch;
	s.vsH = vs->h;
	s.text = (const byte *)_textSurface.getPixels();
	s.textPitch = _textSurface.pitch;
	s.textW = _textSurface.w;
	s.textH = _textSurface.h;
	s.w = width;
	for (int k = 0; k < height; k += kBand) {
		s.h = MIN<int>(kBand, height - k);
		s.src = vs->getPixels(srcX, top + k);
		s.bx = srcX + vs->xstart;
		s.by = top + k;
		s.tx = x * 2;
		s.ty = (y + k) * 2;
		_hiResText->getCells().composite(s, out, buf, width * 2 * bpp);
		_system->copyRectToScreen(buf, width * 2 * bpp, x * 2, (y + k) * 2, width * 2, s.h * 2);
	}
	return true;
}

bool ScummEngine::hiResSetPalette(const byte *colors, int first, int num) {
	if (!_hiResText)
		return false;
	_hiResText->setPalette(colors, first, num);
	if (!_hiResText->rgb())
		return false;
	// The composite bakes colours: a palette change composites every screen again.
	for (int v = kMainVirtScreen; v <= kVerbVirtScreen; ++v)
		if (_virtscr[v].h)
			markRectAsDirty((VirtScreenNumber)v, 0, _virtscr[v].w, 0, _virtscr[v].h);
	updateCursor();
	return true;
}

bool ScummEngine::hiResUpdateCursor(const byte *cursor, int width, int height, int hotspotX, int hotspotY, int transColor) {
	if (!_hiResText)
		return false;
	// v4/v5 built-in cursors are already drawn at _textSurfaceMultiplier; v6 cursors come from the game's images at 1x.
	const int s = (_game.version >= 6) ? 2 : 1;
	if (!_hiResText->rgb() && s == 1)
		return false;
	if (width <= 0 || height <= 0)
		return _hiResText->rgb(); // no cursor yet (an 8-bit empty cursor in an RGB format would not do)
	const int w = width * s, h = height * s;
	if (!_hiResText->rgb()) {
		Common::Array<byte> big(w * h);
		for (int y = 0; y < h; ++y)
			for (int x = 0; x < w; ++x)
				big[y * w + x] = cursor[(y / s) * width + x / s];
		const Graphics::PixelFormat clut8 = Graphics::PixelFormat::createFormatCLUT8();
		CursorMan.replaceCursor(big.begin(), w, h, hotspotX * s, hotspotY * s, transColor, &clut8);
		return true;
	}
	const Graphics::PixelFormat &f = _hiResText->getScreenFormat();
	const byte *pal = _hiResText->getPaletteRGB();
	// A key no pixel of the cursor has.
	uint32 key = f.RGBToColor(255, 0, 255);
	for (int tries = 0; tries < 64; ++tries) {
		bool used = false;
		for (int i = 0; i < width * height && !used; ++i)
			if (cursor[i] != transColor && f.RGBToColor(pal[cursor[i] * 3], pal[cursor[i] * 3 + 1], pal[cursor[i] * 3 + 2]) == key)
				used = true;
		if (!used)
			break;
		key = f.RGBToColor(255, tries * 4, 255 - tries);
	}
	const int bpp = f.bytesPerPixel;
	Common::Array<byte> rgbCursor(w * h * bpp);
	for (int y = 0; y < h; ++y)
		for (int x = 0; x < w; ++x) {
			const byte i8 = cursor[(y / s) * width + x / s];
			const uint32 c = (i8 == transColor) ? key : f.RGBToColor(pal[i8 * 3], pal[i8 * 3 + 1], pal[i8 * 3 + 2]);
			byte *p = rgbCursor.begin() + (y * w + x) * bpp;
			if (bpp == 2)
				WRITE_UINT16(p, c);
			else
				WRITE_UINT32(p, c);
		}
	CursorMan.replaceCursor(rgbCursor.begin(), w, h, hotspotX * s, hotspotY * s, key, &f);
	return true;
}

void ScummEngine::freeHiResText() {
	if (!_hiResText)
		return;
	debug(1, "Hi-res text census: text surface %u, 1x screen %u (back buffer too %u), game font %u; cells %u (%u bytes)",
	      _hiResText->getCount(ScummHiResText::kDestText), _hiResText->getCount(ScummHiResText::kDestScreen),
	      _hiResText->getCount(ScummHiResText::kDestBack), _hiResText->getCount(ScummHiResText::kDestGameFont),
	      _hiResText->getCells().size(), _hiResText->getCells().bytesHeld());
	delete _hiResText;
	_hiResText = nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------
// The glyph seam (CharsetRendererClassic::printChar()).

bool CharsetRendererClassic::drawHiResChar(int chr, bool is2byte, VirtScreen *vs, bool ignoreCharsetMask) {
	ScummHiResText *h = _vm->_hiResText;
	if (!h || _vm->_textSurfaceMultiplier != 2)
		return false;
	const uint32 cp = (uint32)chr;
	const bool face = h->drawsWithFace(_curId, cp, is2byte);
	const bool toText = !ignoreCharsetMask && vs->hasTwoBuffers;
	const int lineH = MAX<int>(_vm->_2byteHeight, _origHeight);
	const int shadowKind = _vm->_2byteShadow;

	if (toText) {
		if (_blitAlso)
			return false; // upstream stops there (printCharIntern)
		Graphics::Surface &ts = _vm->_textSurface;
		byte *tp = (byte *)ts.getPixels();
		const int x2 = _left * HiResS2::kScale;
		const int y2 = (_top - _vm->_screenTop) * HiResS2::kScale;
		if (!face) {
			h->count(ScummHiResText::kDestGameFont);
			if (is2byte)
				HiResS2::drawBits1Doubled(tp, ts.pitch, ts.w, ts.h, x2, y2, _charPtr, _origWidth, _origHeight, _color);
			else
				HiResS2::drawBitsNDoubled(tp, ts.pitch, ts.w, ts.h, x2, y2, _charPtr, _bitsPerPixel, _origWidth, _origHeight,
				                          _vm->_charsetColorMap);
			return true;
		}
		h->count(ScummHiResText::kDestText);
		const int lineTop2 = (_top - _offsY - _vm->_screenTop) * HiResS2::kScale;
		const Common::Rect place(x2, lineTop2, x2 + _origWidth * HiResS2::kScale, lineTop2 + lineH * HiResS2::kScale);
		Common::Rect clip(x2, lineTop2, x2 + _width * HiResS2::kScale, lineTop2 + (lineH + (_height - _origHeight)) * HiResS2::kScale);
		clip.clip(Common::Rect(ts.w, ts.h));
		HiResS2::GlyphLayer layer;
		if (clip.isEmpty() || !h->renderGlyph(_curId, cp, place, clip, _color, _shadowColor, shadowKind, layer))
			return true;
		layer.stamp(tp + clip.top * ts.pitch + clip.left, ts.pitch, clip.width(), clip.height(), 0, 0);
		if (h->rgb())
			h->getCells().addTextCell(layer, tp, ts.pitch, ts.w, ts.h);
		return true;
	}

	if (!face) {
		h->count(ScummHiResText::kDestGameFont);
		return false; // upstream's 1x glyph in the screen, doubled by the composite
	}
	h->count((_blitAlso && vs->hasTwoBuffers) ? ScummHiResText::kDestBack : ScummHiResText::kDestScreen);

	// The 1x signature: upstream's glyph without its shadow, in the screen's buffer pixels.
	const int bx = _left + vs->xstart;
	const int by = _top - vs->topline;
	const int lineTop = by - _offsY;
	Common::Rect box(bx, MIN(by, lineTop), bx + _width, MAX(by + _height, lineTop + lineH + (_height - _origHeight)));
	box.clip(Common::Rect(vs->pitch, vs->h));
	if (box.isEmpty())
		return false;
	const int bw = box.width(), bh = box.height();
	Common::Array<byte> before(bw * bh), after(bw * bh);
	const byte *pix = (const byte *)vs->getBasePtr(0, 0);
	for (int y = 0; y < bh; ++y)
		memcpy(before.begin() + y * bw, pix + (box.top + y) * vs->pitch + box.left, bw);
	const int savedShadow = _vm->_2byteShadow;
	if (is2byte)
		_vm->_2byteShadow = 1; // no stroke: it would reach into the neighbours' boxes
	printCharIntern(is2byte, _charPtr, _origWidth, _origHeight, _width, _height, vs, ignoreCharsetMask);
	_vm->_2byteShadow = savedShadow;
	for (int y = 0; y < bh; ++y)
		memcpy(after.begin() + y * bw, pix + (box.top + y) * vs->pitch + box.left, bw);

	const Common::Rect place(bx * HiResS2::kScale, lineTop * HiResS2::kScale, (bx + _origWidth) * HiResS2::kScale,
	                         (lineTop + lineH) * HiResS2::kScale);
	HiResS2::GlyphLayer layer;
	debug(6, "Hi-res text: U+%04X charset %d screen %d box %d,%d %dx%d left %d right %d", cp, _curId, vs->number, box.left, box.top,
	      box.width(), box.height(), _left, _right);
	if (h->renderGlyph(_curId, cp, place, HiResS2::scaleRect(box), _color, _shadowColor, shadowKind, layer))
		h->getCells().addScreenCell(vs->number, box, before.begin(), after.begin(), layer, pix, vs->pitch, vs->pitch, vs->h);
	return true;
}

} // End of namespace Scumm
