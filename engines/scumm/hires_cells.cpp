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

#include "common/endian.h"

#include "graphics/hires_text/text_compose.h"

#include "scumm/hires_cells.h"

namespace Scumm {
namespace HiResS2 {

bool eligible(int version, Common::Platform platform, bool koreanUtf8, bool enabled) {
	if (!enabled || !koreanUtf8)
		return false;
	// v4-v6 DOS games draw with CharsetRendererClassic (v7/v8 keep the CP949 path). An unknown platform is DOS for
	// upstream (the Korean DOTT CD entry of scumm-md5.h has none).
	if (version >= 4 && version <= 6)
		return platform == Common::kPlatformDOS || platform == Common::kPlatformUnknown;
	// v3 FM-Towns (Loom): CharsetRendererTownsV3 draws into the text layer of the dual-layer screen, like the Japanese text.
	return usesTextLayer(version, platform);
}

Common::Rect dirtyRect1x(const Common::Rect &box2x, int topOffset) {
	return Common::Rect(box2x.left / kScale, box2x.top / kScale - topOffset, (box2x.right + kScale - 1) / kScale,
	                    (box2x.bottom + kScale - 1) / kScale - topOffset);
}

bool usesTextLayer(int version, Common::Platform platform) {
	return version == 3 && platform == Common::kPlatformFMTowns;
}

bool fitsBuffer(const Common::Rect &box, int pitch, int rows) {
	// A scrolling screen is one linear buffer: pixel (x, y) is at y * pitch + x, x up to several pitches (xstart).
	return !box.isEmpty() && box.left >= 0 && box.top >= 0 && pitch > 0 &&
	       (int64)(box.bottom - 1) * pitch + box.right <= (int64)pitch * rows;
}

bool clipCopy(int srcX, int srcTop, int dstX, int dstY, int &width, int &height, int vsW, int vsH, int screenW, int screenH) {
	if (srcX < 0 || srcTop < 0 || dstX < 0 || dstY < 0 || width <= 0 || height <= 0)
		return false;
	width = MIN(width, MIN(vsW - srcX, screenW - dstX));
	height = MIN(height, MIN(vsH - srcTop, screenH - dstY));
	return width > 0 && height > 0;
}

void mergeSavedText(byte *text, int textPitch, const Common::Rect &rows, const byte *saved, int savedPitch,
                    const byte *screenNow, int nowPitch, const byte *screenSaved, int savedScreenPitch, int screenTop2x,
                    int screenRows) {
	for (int y = rows.top; y < rows.bottom; ++y) {
		if (y < screenTop2x)
			continue;
		const int sy = (y - screenTop2x) / kScale;
		if (sy >= screenRows)
			continue;
		byte *t = text + y * textPitch;
		const byte *sv = saved + y * savedPitch;
		const byte *now = screenNow + sy * nowPitch;
		const byte *was = screenSaved + sy * savedScreenPitch;
		for (int x = rows.left; x < rows.right; ++x)
			if (t[x] == kTransparent && sv[x] != kTransparent && now[x / kScale] == was[x / kScale])
				t[x] = sv[x];
	}
}

void scaleCursor(const byte *src, int w, int h, int scale, byte *dst) {
	for (int y = 0; y < h * scale; ++y)
		for (int x = 0; x < w * scale; ++x)
			dst[y * w * scale + x] = src[(y / scale) * w + x / scale];
}

void placeGlyph(const Common::Rect &box, int advance, int ascent, int descent, int &x, int &baseline) {
	x = box.left + MAX(0, (box.width() - advance) / 2);
	baseline = box.top + MAX(0, (box.height() - (ascent + descent)) / 2) + ascent;
}

uint decorationOffsets(int shadowKind, Common::Point *out) {
	uint n = 0;
	switch (shadowKind) {
	case 1: // none
		return 0;
	case 2: // drop to the south-east (1x: one pixel)
		out[n++] = Common::Point(1, 1);
		out[n++] = Common::Point(2, 1);
		out[n++] = Common::Point(1, 2);
		out[n++] = Common::Point(2, 2);
		return n;
	default:
		break;
	}
	// an outline: the eight neighbours
	for (int dy = -1; dy <= 1; ++dy)
		for (int dx = -1; dx <= 1; ++dx)
			if (dx || dy)
				out[n++] = Common::Point(dx, dy);
	if (shadowKind == 3) { // and a drop to the south-west (MI2, Indy4)
		out[n++] = Common::Point(-2, 1);
		out[n++] = Common::Point(-2, 2);
		out[n++] = Common::Point(-1, 2);
		out[n++] = Common::Point(0, 2);
	}
	return n;
}

static inline void put2x2(byte *dst, int pitch, int dstW, int dstH, int x, int y, byte color) {
	for (int dy = 0; dy < kScale; ++dy) {
		const int yy = y + dy;
		if (yy < 0 || yy >= dstH)
			continue;
		for (int dx = 0; dx < kScale; ++dx) {
			const int xx = x + dx;
			if (xx >= 0 && xx < dstW)
				dst[yy * pitch + xx] = color;
		}
	}
}

void drawBits1Doubled(byte *dst, int pitch, int dstW, int dstH, int x2, int y2, const byte *src, int w, int h, byte color) {
	const int rowBytes = (w + 7) / 8;
	for (int y = 0; y < h; ++y) {
		const byte *row = src + y * rowBytes;
		for (int x = 0; x < w; ++x)
			if (row[x / 8] & (0x80 >> (x % 8)))
				put2x2(dst, pitch, dstW, dstH, x2 + x * kScale, y2 + y * kScale, color);
	}
}

void drawBitsNDoubled(byte *dst, int pitch, int dstW, int dstH, int x2, int y2, const byte *src, int bpp, int w, int h,
                      const byte *cmap) {
	// The bit stream of CharsetRendererClassic::drawBitsN(): rows are not byte aligned.
	byte bits = *src++;
	int numbits = 8;
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const int color = (bits >> (8 - bpp)) & 0xFF;
			if (color)
				put2x2(dst, pitch, dstW, dstH, x2 + x * kScale, y2 + y * kScale, cmap[color]);
			bits <<= bpp;
			numbits -= bpp;
			if (numbits == 0) {
				bits = *src++;
				numbits = 8;
			}
		}
	}
}

int charsetInkBottom(const byte *src, int bpp, int w, int h) {
	if (bpp != 1 && bpp != 2 && bpp != 4 && bpp != 8)
		return -1;
	int bottom = -1;
	for (int i = 0; i < w * h; ++i) {
		const int bit = i * bpp;
		if ((src[bit >> 3] >> (8 - bpp - (bit & 7))) & ((1 << bpp) - 1))
			bottom = i / w + 1;
	}
	return bottom;
}

void GlyphLayer::reset(const Common::Rect &a) {
	area = a;
	const uint n = (uint)MAX<int>(0, a.width()) * (uint)MAX<int>(0, a.height());
	fg.resize(n);
	if (n)
		memset(fg.begin(), 0, n);
	shadow.clear();
	hasShadow = false;
}

void GlyphLayer::stamp(byte *dst, int pitch, int dstW, int dstH, int ox, int oy) const {
	for (int y = area.top; y < area.bottom; ++y) {
		const int sy = oy + y - area.top;
		if (sy < 0 || sy >= dstH)
			continue;
		for (int x = area.left; x < area.right; ++x) {
			const int sx = ox + x - area.left;
			if (sx < 0 || sx >= dstW)
				continue;
			if (fgAt(x, y) >= 128)
				dst[sy * pitch + sx] = fgIndex;
			else if (shadowAt(x, y) >= 128)
				dst[sy * pitch + sx] = shadowIndex;
		}
	}
}

uint32 HiResCellStore::Cell::bytes() const {
	return expected.size() + before.size() + after.size() + layer.fg.size() + layer.shadow.size() + sizeof(Cell);
}

void HiResCellStore::drop(uint i) {
	_bytes -= _cells[i].bytes();
	_cells.remove_at(i);
}

bool HiResCellStore::ink(const Cell &c, int x, int y) {
	const int i = (y - c.box.top) * c.box.width() + x - c.box.left;
	return c.text ? c.expected[i] != kTransparent : c.after[i] != c.before[i];
}

bool HiResCellStore::damaged(const Cell &c, const HiResStrip &s, int x, int y) {
	const int i = (y - c.box.top) * c.box.width() + x - c.box.left;
	if (c.text)
		return s.text[y * s.textPitch + x] != c.expected[i];
	const byte now = s.vsPixels[y * s.vsPitch + x];
	return now != (c.after[i] != c.before[i] ? c.after[i] : c.before[i]);
}

bool HiResCellStore::holds(uint i, const HiResStrip &s) const {
	return i < _cells.size() && holds(_cells[i], s);
}

bool HiResCellStore::holds(const Cell &c, const HiResStrip &s) const {
	const Common::Rect &b = c.box;
	if (c.text ? (!s.text || b.right > s.textW || b.bottom > s.textH) : (!s.vsPixels || !fitsBuffer(b, s.vsPitch, s.vsH)))
		return false;
	for (int y = b.top; y < b.bottom; ++y)
		for (int x = b.left; x < b.right; ++x)
			if (ink(c, x, y) && !damaged(c, s, x, y))
				return true;
	return false;
}

bool HiResCellStore::allInkUndamaged(const Cell &c, const HiResStrip &s) const {
	const Common::Rect &b = c.box;
	if (!s.vsPixels || !fitsBuffer(b, s.vsPitch, s.vsH))
		return false;
	for (int y = b.top; y < b.bottom; ++y)
		for (int x = b.left; x < b.right; ++x)
			if (ink(c, x, y) && damaged(c, s, x, y))
				return false;
	return true;
}

void HiResCellStore::addTextCell(const GlyphLayer &layer, const byte *text, int textPitch, int textW, int textH) {
	const Common::Rect &box = layer.area;
	if (box.isEmpty() || box.left < 0 || box.top < 0 || box.right > textW || box.bottom > textH)
		return;
	HiResStrip now;
	now.text = text;
	now.textPitch = textPitch;
	now.textW = textW;
	now.textH = textH;
	for (uint i = 0; i < _cells.size();) {
		const Cell &o = _cells[i];
		if (o.text && o.box.intersects(box) && (o.box == box || !holds(o, now)))
			drop(i);
		else
			++i;
	}
	while (_cells.size() >= kMaxCells)
		drop(0);
	Cell c;
	c.text = true;
	c.box = box;
	c.expected.resize(box.width() * box.height());
	for (int y = 0; y < box.height(); ++y)
		memcpy(c.expected.begin() + y * box.width(), text + (box.top + y) * textPitch + box.left, box.width());
	c.layer = layer;
	_bytes += c.bytes();
	_cells.push_back(c);
}

void HiResCellStore::addScreenCell(int screen, const Common::Rect &box, const byte *before, const byte *after,
                                   const GlyphLayer &layer, const byte *vs, int vsPitch, int vsW, int vsH, bool imprint) {
	if (box.isEmpty() || !fitsBuffer(box, vsPitch, vsH))
		return;
	const uint n = box.width() * box.height();
	if (!memcmp(before, after, n))
		return; // no ink: nothing would tell when it is gone
	HiResStrip now;
	now.vsPixels = vs;
	now.vsPitch = vsPitch;
	now.vsW = vsW;
	now.vsH = vsH;
	for (uint i = 0; i < _cells.size();) {
		const Cell &o = _cells[i];
		bool gone = false;
		if (!o.text && o.screen == screen && o.box.intersects(box)) {
			gone = o.box == box || (!o.imprint && !holds(o, now));
			// Upstream changed its ink under the new box before the new glyph came (erased, or drawn over): it is gone.
			Common::Rect r = o.box.findIntersectingRect(box);
			for (int y = r.top; y < r.bottom && !gone; ++y)
				for (int x = r.left; x < r.right && !gone; ++x) {
					const int oi = (y - o.box.top) * o.box.width() + x - o.box.left;
					gone = o.after[oi] != o.before[oi] && before[(y - box.top) * box.width() + x - box.left] != o.after[oi];
				}
		}
		if (gone)
			drop(i);
		else
			++i;
	}
	while (_cells.size() >= kMaxCells)
		drop(0);
	Cell c;
	c.screen = screen;
	c.imprint = imprint;
	c.box = box;
	c.before.resize(n);
	c.after.resize(n);
	memcpy(c.before.begin(), before, n);
	memcpy(c.after.begin(), after, n);
	c.layer = layer;
	_bytes += c.bytes();
	_cells.push_back(c);
}

void HiResCellStore::clear() {
	_cells.clear();
	_bytes = 0;
}

void HiResCellStore::clearExcept(int keepScreen) {
	for (uint i = 0; i < _cells.size();) {
		if (!_cells[i].text && _cells[i].screen == keepScreen)
			++i;
		else
			drop(i);
	}
}

uint HiResCellStore::textCells() const {
	uint n = 0;
	for (uint i = 0; i < _cells.size(); ++i)
		n += _cells[i].text ? 1 : 0;
	return n;
}

uint HiResCellStore::screenCells(int screen) const {
	uint n = 0;
	for (uint i = 0; i < _cells.size(); ++i)
		n += (!_cells[i].text && _cells[i].screen == screen) ? 1 : 0;
	return n;
}

namespace {

inline uint32 readOut(const byte *p, int bpp) {
	return bpp == 1 ? *p : (bpp == 2 ? READ_UINT16(p) : READ_UINT32(p));
}

inline void writeOut(byte *p, int bpp, uint32 v) {
	if (bpp == 1)
		*p = (byte)v;
	else if (bpp == 2)
		WRITE_UINT16(p, v);
	else
		WRITE_UINT32(p, v);
}

} // End of anonymous namespace

void HiResCellStore::composite(const HiResStrip &s, const HiResOutput &out, byte *dst, int dstPitch) {
	const int bpp = out.format.bytesPerPixel;
	const int W = s.w * kScale, H = s.h * kScale;
	uint32 own[256];
	const uint32 *colors = out.colors;
	if (!colors) {
		for (int i = 0; i < 256; ++i) {
			if (out.rgb()) {
				const byte *c = out.paletteRGB + i * 3;
				own[i] = out.format.RGBToColor(c[0], c[1], c[2]);
			} else {
				own[i] = i;
			}
		}
		colors = own;
	}

	// The 1x pixels doubled, the text surface over them.
	for (int r = 0; r < H; ++r) {
		const byte *src = s.src + (r / kScale) * s.srcPitch;
		const byte *t = s.text + (s.ty + r) * s.textPitch + s.tx;
		byte *d = dst + r * dstPitch;
		if (bpp == 1) {
			for (int c = 0; c < W; ++c) {
				const byte ti = t[c];
				d[c] = ti == kTransparent ? src[c / kScale] : ti;
			}
		} else {
			for (int c = 0; c < W; ++c) {
				const byte ti = t[c];
				writeOut(d + c * bpp, bpp, colors[ti == kTransparent ? src[c / kScale] : ti]);
			}
		}
	}
	if (_cells.empty())
		return;

	// The strip in the cells' coordinates.
	const Common::Rect strip1x(s.bx, s.by, s.bx + s.w, s.by + s.h);             // screen cells: 1x buffer pixels
	const Common::Rect strip2x(s.tx, s.ty, s.tx + W, s.ty + H);                  // text cells: text-surface pixels
	Common::Array<uint> live;
	for (uint i = 0; i < _cells.size();) {
		Cell &c = _cells[i];
		const bool touches = c.text ? (out.rgb() && c.box.intersects(strip2x)) : (c.screen == s.screen && c.box.intersects(strip1x));
		if (!touches) {
			++i;
			continue;
		}
		if (c.imprint && c.dormant && !allInkUndamaged(c, s)) {
			++i; // covered or erased: nothing is drawn until all of its ink is back
			continue;
		}
		if (!holds(c, s)) {
			if (c.imprint) {
				c.dormant = true; // covered for now (an actor over the headline): the background buffer may still hold the glyph
				++i;
				continue;
			}
			drop(i);
			continue;
		}
		if (c.imprint)
			c.dormant = false;
		live.push_back(i);
		++i;
	}

	// Pass 1: the background under each live cell's undamaged ink.
	for (uint k = 0; k < live.size(); ++k) {
		const Cell &c = _cells[live[k]];
		if (c.text) {
			// The stamp is taken off where the glyph has coverage: the game's pixel under it (the glyph comes back blended).
			Common::Rect r = c.box;
			r.clip(strip2x);
			for (int y = r.top; y < r.bottom; ++y) {
				const byte *src = s.src + ((y - s.ty) / kScale) * s.srcPitch;
				byte *d = dst + (y - s.ty) * dstPitch;
				for (int x = r.left; x < r.right; ++x)
					if (ink(c, x, y) && !damaged(c, s, x, y) && (c.layer.fgAt(x, y) || c.layer.shadowAt(x, y)))
						writeOut(d + (x - s.tx) * bpp, bpp, colors[src[(x - s.tx) / kScale]]);
			}
		} else {
			Common::Rect r = c.box;
			r.clip(strip1x);
			for (int y = r.top; y < r.bottom; ++y) {
				for (int x = r.left; x < r.right; ++x) {
					if (!ink(c, x, y) || damaged(c, s, x, y))
						continue; // background as upstream has it, or upstream's own pixel
					const byte bg = c.before[(y - c.box.top) * c.box.width() + x - c.box.left];
					for (int dy = 0; dy < kScale; ++dy) {
						const int oy = (y - s.by) * kScale + dy;
						const byte *t = s.text + (s.ty + oy) * s.textPitch + s.tx;
						byte *d = dst + oy * dstPitch;
						for (int dx = 0; dx < kScale; ++dx) {
							const int ox = (x - s.bx) * kScale + dx;
							if (t[ox] == kTransparent)
								writeOut(d + ox * bpp, bpp, colors[bg]);
						}
					}
				}
			}
		}
	}

	// Pass 2: the glyphs, where nothing damaged them.
	for (uint k = 0; k < live.size(); ++k) {
		const Cell &c = _cells[live[k]];
		const GlyphLayer &l = c.layer;
		const int offX = c.text ? s.tx : s.bx * kScale;
		const int offY = c.text ? s.ty : s.by * kScale;
		Common::Rect r = l.area;
		r.clip(Common::Rect(offX, offY, offX + W, offY + H));
		const byte *fgRGB = out.rgb() ? out.paletteRGB + l.fgIndex * 3 : nullptr;
		const byte *shRGB = out.rgb() ? out.paletteRGB + l.shadowIndex * 3 : nullptr;
		for (int y = r.top; y < r.bottom; ++y) {
			const int oy = y - offY;
			const byte *t = s.text + (s.ty + oy) * s.textPitch + s.tx;
			byte *d = dst + oy * dstPitch;
			for (int x = r.left; x < r.right; ++x) {
				const int ox = x - offX;
				const byte fc = l.fgAt(x, y), sc = l.shadowAt(x, y);
				if (!fc && !sc)
					continue;
				if (c.text) {
					if (!c.box.contains(x, y) || damaged(c, s, x, y))
						continue;
				} else {
					// A screen cell lies under the text surface; its 1x pixel must be as the cell left it.
					const int px = x / kScale, py = y / kScale;
					if (t[ox] != kTransparent || !c.box.contains(px, py) || damaged(c, s, px, py))
						continue;
				}
				byte *p = d + ox * bpp;
				if (!out.rgb()) {
					if (fc >= 128)
						*p = l.fgIndex;
					else if (sc >= 128)
						*p = l.shadowIndex;
					continue;
				}
				uint32 v = readOut(p, bpp);
				if (sc)
					v = sc == 255 ? colors[l.shadowIndex] : Graphics::TextCompose::blendPixel(out.format, v, shRGB[0], shRGB[1], shRGB[2], sc);
				if (fc)
					v = fc == 255 ? colors[l.fgIndex] : Graphics::TextCompose::blendPixel(out.format, v, fgRGB[0], fgRGB[1], fgRGB[2], fc);
				writeOut(p, bpp, v);
			}
		}
	}
}

} // End of namespace HiResS2
} // End of namespace Scumm
