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

#include "graphics/hires_text/placement.h"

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
	if (!modeOk || !HiResS2::eligible(_game.version, _game.platform, _koreanUtf8, true)) {
		// Say why, once: a Korean target that stays at 1x is otherwise silent.
		debug(1, "Hi-res text: off (%s)", !_koreanUtf8 ? "not a Korean UTF-8 target" :
		      (_game.version < 3 || _game.version > 6) ? "SCUMM v3-v6 only" :
		      !modeOk ? "CGA, EGA or Hercules render mode" : "platform not routed (v4-v6 DOS, v3 FM-Towns)");
		return;
	}
	ScummHiResText *h = new ScummHiResText();
	Common::Array<Common::String> notes;
	// The text layer of the FM-Towns screen has 16 colours: 1 bpp faces, whatever the backend offers.
	const bool layer = HiResS2::usesTextLayer(_game.version, _game.platform);
	h->setTextLayer(layer);
	const uint32 offered = layer ? (1u << Graphics::kHiResTargetClut8) : Graphics::hiResTargetsOffered(_system->getSupportedFormats());
	if (h->setup(ConfMan.getPath("path"), Common::getLanguageFolderCode(_language), offered, notes)) {
		_hiResText = h;
		_textSurfaceMultiplier = 2;
	} else {
		delete h;
	}
	for (uint i = 0; i < notes.size(); ++i)
		debug(1, "Hi-res text: %s", notes[i].c_str());
	debug(1, "Hi-res text: %s", _hiResText ? (layer ? "on, 2x, in the text layer" : "on, 2x") : "off (hires_text=false or no map and no face: korean.fnt at 1x)");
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
	if (!_hiResText || _hiResText->isTextLayer())
		return; // the text layer: the screen is the engine's own (16 bit on FM-Towns), nothing composites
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
	if (!_hiResText || _hiResText->isTextLayer() || _textSurfaceMultiplier != 2)
		return false;
	// Screen transitions (scrollEffect(), dissolveEffect()) send a 1x rect to another place: the same composite, the text
	// surface of the destination. The rect is cut to the screen's logical width (a padded pitch is not read).
	if (!HiResS2::clipCopy(srcX, srcTop, dstX, dstY, width, height, vs->w, vs->h, _textSurface.w / 2, _textSurface.h / 2))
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
	s.vsH = hiResBufferRows(vs);
	s.text = (const byte *)_textSurface.getPixels();
	// An original GUI is up: the text saved before it shows where the GUI has not drawn (upstream stamps it at 1x).
	const VirtScreen &main = _virtscr[kMainVirtScreen];
	const bool merge = _hiResText->guiMerge() && _tempTextSurface && _tempMainSurface && main.h;
	if (merge) {
		Common::Array<byte> &m = _hiResText->getMergeBuffer();
		const uint32 bytes = _textSurface.pitch * _textSurface.h;
		if (m.size() != bytes) {
			m.resize(bytes);
			memcpy(m.begin(), _textSurface.getPixels(), bytes);
			HiResS2::mergeSavedText(m.begin(), _textSurface.pitch, Common::Rect(_textSurface.w, _textSurface.h), _tempTextSurface,
			                        _textSurface.pitch, (const byte *)main.getBasePtr(main.xstart, 0), main.pitch, _tempMainSurface,
			                        main.w, (main.topline - _screenTop) * 2, main.h);
		}
		// the rows of this rect, and of the cells that may reach into it
		Common::Rect rows(0, MAX(0, dstY * 2 - 64), _textSurface.w, MIN<int>(_textSurface.h, (dstY + height) * 2 + 64));
		for (int r = rows.top; r < rows.bottom; ++r)
			memcpy(m.begin() + r * _textSurface.pitch, _textSurface.getBasePtr(0, r), _textSurface.w);
		HiResS2::mergeSavedText(m.begin(), _textSurface.pitch, rows, _tempTextSurface, _textSurface.pitch,
		                        (const byte *)main.getBasePtr(main.xstart, 0), main.pitch, _tempMainSurface, main.w,
		                        (main.topline - _screenTop) * 2, main.h);
		s.text = m.begin();
	}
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

int ScummEngine::hiResBufferRows(const VirtScreen *vs) const {
	// initVirtScreen(): a scrolling screen (the main one of v4-v6) has four more rows for xstart (one linear buffer)
	return vs->h + ((vs->number == kMainVirtScreen && _game.version < 7) ? 4 : 0);
}

bool ScummEngine::hiResSaveGUI(bool overMain) {
	if (!_hiResText || _hiResText->isTextLayer())
		return false;
	_hiResText->saveForGui(overMain);
	return true;
}

void ScummEngine::hiResRestoreGUI() {
	if (_hiResText && _hiResText->restoreAfterGui())
		for (int v = kMainVirtScreen; v <= kVerbVirtScreen; ++v)
			if (_virtscr[v].h)
				markRectAsDirty((VirtScreenNumber)v, 0, _virtscr[v].w, 0, _virtscr[v].h);
}

void ScummEngine::hiResForgetCells(bool all) {
	// all: load and restart replace the screens' buffers (initScreens()); a kept cell could match new pixels by chance
	if (_hiResText)
		_hiResText->forgetCells(all, kVerbVirtScreen);
}

bool ScummEngine::hiResSetPalette(const byte *colors, int first, int num) {
	if (!_hiResText || _hiResText->isTextLayer())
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
	if (!_hiResText || _hiResText->isTextLayer())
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
		HiResS2::scaleCursor(cursor, width, height, s, big.begin());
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

int CharsetRendererClassic::hiResGameBaseline() {
	// align=game: the charset's baseline (its H I E X Z 0, glyph y offsets included) below the line top, hi-res; once per id.
	ScummHiResText *h = _vm->_hiResText;
	const Graphics::HiResFontSet *set = h->getFontSet(_curId);
	if (!set || set->getPlan().align != Graphics::kHiResAlignGame)
		return -1;
	int b = h->getGameBaseline(_curId);
	if (b != -2)
		return b;
	int bottoms[8];
	const int n = strlen(Graphics::HiResPlacement::kBaselineProbes);
	for (int i = 0; i < n; ++i) {
		const int chr = (byte)Graphics::HiResPlacement::kBaselineProbes[i];
		bottoms[i] = -1;
		const uint32 offs = (_fontPtr && chr < _numChars) ? READ_LE_UINT32(_fontPtr + chr * 4 + 4) : 0;
		if (!offs || offs >= 0x14000)
			continue;
		const byte *g = _fontPtr + offs;
		const int ink = HiResS2::charsetInkBottom(g + 4, _bitsPerPixel, g[0], g[1]);
		if (ink > 0)
			bottoms[i] = (signed char)g[3] + ink;
	}
	b = Graphics::HiResPlacement::gameBaseline(bottoms, n);
	b = b < 0 ? -1 : b * HiResS2::kScale;
	if (b < 0)
		debug(1, "Hi-res text, charset %d: align=game, but the charset has no baseline (no ink in %s): centred", _curId,
		      Graphics::HiResPlacement::kBaselineProbes);
	h->setGameBaseline(_curId, b);
	return b;
}

bool CharsetRendererV3::drawHiResCharV3(int chr, bool is2byte, const byte *charPtr, int origWidth, int origHeight,
                                        VirtScreen *vs, Graphics::Surface &dest, int x2, int y2, int topOffset) {
	ScummHiResText *h = _vm->_hiResText;
	if (!h || !h->isTextLayer() || _vm->_textSurfaceMultiplier != 2 || !_vm->isScummvmKorTarget())
		return false;
	const uint32 cp = (uint32)chr;
	byte *tp = (byte *)dest.getPixels();
	const int lineH = MAX<int>(_vm->_2byteHeight, origHeight);
	h->setCellHeight(_curId, _vm->_2byteHeight * HiResS2::kScale);
	if (h->drawsWithFace(_curId, cp, is2byte)) {
		const Common::Rect place(x2, y2, x2 + origWidth * HiResS2::kScale, y2 + lineH * HiResS2::kScale);
		// the decoration (shadow, outline) reaches past the cell's right and bottom edge, like printChar()'s width and height
		const int extra = _shadowType == kNormalShadowType ? 1 : (_shadowType == kOutlineShadowType ? 2 : 0);
		Common::Rect clip(x2, y2, place.right + extra * HiResS2::kScale, place.bottom + extra * HiResS2::kScale);
		clip.clip(Common::Rect(dest.w, dest.h));
		HiResS2::GlyphLayer layer;
		if (clip.isEmpty())
			return true;
		// the decoration is the Towns shadow colour of the text layer (CharsetRendererTownsV3::setShadowMode())
		if (h->renderGlyph(_curId, cp, place, clip, _color, _shadowType != kNoShadowType ? 0x88 : -1, _vm->_2byteShadow, layer, -1)) {
			h->count(ScummHiResText::kDestText);
			layer.stamp(tp + clip.top * dest.pitch + clip.left, dest.pitch, clip.width(), clip.height(), 0, 0);
			// the face's box may reach past the 1x rect printChar() marked (a Latin character's line box is _2byteHeight rows)
			const Common::Rect dirty = HiResS2::dirtyRect1x(clip, topOffset);
			_vm->markRectAsDirty(vs->number, dirty.left, dirty.right, dirty.top, dirty.bottom);
			return true;
		}
	}
	// the game's glyph, doubled
	h->count(ScummHiResText::kDestGameFont);
	HiResS2::drawBits1Doubled(tp, dest.pitch, dest.w, dest.h, x2, y2, charPtr, origWidth, origHeight, _color);
	return true;
}

bool CharsetRendererClassic::drawHiResChar(int chr, bool is2byte, VirtScreen *vs, bool ignoreCharsetMask) {
	ScummHiResText *h = _vm->_hiResText;
	if (!h || _vm->_textSurfaceMultiplier != 2)
		return false;
	const uint32 cp = (uint32)chr;
	h->setCellHeight(_curId, _vm->_2byteHeight * HiResS2::kScale); // cell=glyph fits a face line to it
	const bool face = h->drawsWithFace(_curId, cp, is2byte);
	const int gameBaseline = face ? hiResGameBaseline() : -1;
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
		if (clip.isEmpty())
			return true;
		if (!h->renderGlyph(_curId, cp, place, clip, _color, _shadowColor, shadowKind, layer, gameBaseline)) {
			// no face set or no memory: the game's glyph, doubled (renderGlyph() said why)
			if (is2byte)
				HiResS2::drawBits1Doubled(tp, ts.pitch, ts.w, ts.h, x2, y2, _charPtr, _origWidth, _origHeight, _color);
			else
				HiResS2::drawBitsNDoubled(tp, ts.pitch, ts.w, ts.h, x2, y2, _charPtr, _bitsPerPixel, _origWidth, _origHeight,
				                          _vm->_charsetColorMap);
			return true;
		}
		layer.stamp(tp + clip.top * ts.pitch + clip.left, ts.pitch, clip.width(), clip.height(), 0, 0);
		if (h->rgb())
			h->getCells().addTextCell(layer, tp, ts.pitch, ts.w, ts.h);
		// the face's box may reach past the 1x rect printChar() marked (a one-byte character's line box)
		const int scr = _vm->_screenTop - vs->topline;
		_vm->markRectAsDirty(vs->number, clip.left / 2, (clip.right + 1) / 2, clip.top / 2 + scr, (clip.bottom + 1) / 2 + scr);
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
	Common::Rect box(bx, MAX(0, MIN(by, lineTop)), bx + _width, MIN<int>(vs->h, MAX(by + _height, lineTop + lineH + (_height - _origHeight))));
	// A scrolled room: x = _left + xstart may pass the pitch, the buffer is linear (HiResS2::fitsBuffer()).
	const int rows = _vm->hiResBufferRows(vs);
	if (!HiResS2::fitsBuffer(box, vs->pitch, rows))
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
	if (h->renderGlyph(_curId, cp, place, HiResS2::scaleRect(box), _color, _shadowColor, shadowKind, layer, gameBaseline))
		h->getCells().addScreenCell(vs->number, box, before.begin(), after.begin(), layer, pix, vs->pitch, vs->pitch, rows,
		                            _blitAlso && vs->hasTwoBuffers);
	// the face's box may reach past the 1x rect printChar() marked (a one-byte character's line box)
	_vm->markRectAsDirty(vs->number, box.left - vs->xstart, box.right - vs->xstart, box.top, box.bottom);
	return true;
}

} // End of namespace Scumm
