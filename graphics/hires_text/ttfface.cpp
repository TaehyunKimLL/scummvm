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

// FreeType's headers include forbidden symbols (as graphics/fonts/ttf.cpp).
#define FORBIDDEN_SYMBOL_ALLOW_ALL

#include "common/scummsys.h"

#include "common/debug.h"
#include "common/hashmap.h"

#include "graphics/hires_text/ttf_ascent.h"
#include "graphics/hires_text/ttfface.h"

#ifdef USE_FREETYPE2
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MODULE_H
#include FT_OUTLINE_H
#include FT_SIZES_H
#if (FREETYPE_MAJOR > 2 || (FREETYPE_MAJOR == 2 && FREETYPE_MINOR >= 9))
#define HIRES_TTF_HAVE_FT 1
#endif
#endif

namespace Graphics {

// --- pure helpers (every build) ---

int hiResTtfRoundAdvance(int32 linear) {
	const int32 whole = linear >> 16;	// floor: the shift is arithmetic
	const uint32 frac = (uint32)linear & 0xFFFF;
	if (frac > 0x8000 || (frac == 0x8000 && (whole & 1)))
		return whole + 1;
	return whole;
}

void hiResTtfCopyRows(const byte *buffer, int rows, int width, int pitch, byte *out) {
	const ptrdiff_t stride = pitch < 0 ? -pitch : pitch;
	for (int row = 0; row < rows; ++row) {
		// A negative pitch: the memory starts with the bottom row, so the top row is the last in memory.
		const byte *src = buffer + (ptrdiff_t)(pitch < 0 ? rows - 1 - row : row) * stride;
		memcpy(out + (ptrdiff_t)row * width, src, width);
	}
}

#ifdef HIRES_TTF_HAVE_FT

namespace {

// The bookkeeping one cached glyph costs besides its coverage (entry, list links, hash node).
const uint32 kEntryOverhead = 48;
const int kMinPixelSize = 4;
const int kMaxPixelSize = 255;
const int kMaxCellHeight = 1024;
const int64 kMaxWholeSize = 16 * 1024 * 1024;	// SvfFace::kMaxWholeSize

bool validCodePoint(uint32 cp) {
	return cp <= 0x10FFFF && !(cp >= 0xD800 && cp <= 0xDFFF);
}

// Pillow's PIXEL(): round half up.
int pixelOf(FT_Pos v) {
	return (int)(((v + 32) & -64) >> 6);
}

const uint32 kHangulProbe[] = { 0xD55C, 0xAE00, 0xBDC1, 0xAF43, 0xD759, 0xC77E };	// 한글뷁꽃흙읾
const uint32 kCjkProbe[] = { 0xD55C, 0xAE00, 'A', 'Q', 'g' };	// 한글AQg
const uint32 kLatinProbe[] = { 'A', 'Q', 'g', 'j', 'y' };	// AQgjy

} // End of anonymous namespace

struct TtfSizedData;
struct Entry;

struct TtfLibData {
	FT_Library ft;
	bool ready;
	Common::String version;
	int interpreter, noStemDarkening;
	uint32 budget, bytes;
	Common::Array<TtfFace *> faces;
	Common::Array<TtfSizedFace *> sizedFaces;
	Common::Array<Common::String> warnings;
	Common::Array<Common::String> logLines;
	bool keepLog;	// tests only: production does not store the lines
	Entry *mru, *lru;

	explicit TtfLibData(uint32 b) : ft(nullptr), ready(false), interpreter(-1), noStemDarkening(-1), budget(b), bytes(0), keepLog(false), mru(nullptr), lru(nullptr) {}
	inline void unlink(Entry *e);
	inline void pushFront(Entry *e);
	inline void touch(Entry *e);
	inline void drop(Entry *e);
	void trim();
};

struct TtfFaceData {
	TtfLibData *lib;
	FT_Face face;
	FT_StreamRec rec;
	Common::SeekableReadStream *stream;	// owned
	Common::Array<byte> memory;	// a whole open
	bool warned;

	TtfFaceData() : lib(nullptr), face(nullptr), stream(nullptr), warned(false) { memset(&rec, 0, sizeof(rec)); }
	~TtfFaceData() {
		if (face)
			FT_Done_Face(face);
		delete stream;
	}

	static unsigned long ioFunc(FT_Stream s, unsigned long offset, unsigned char *buffer, unsigned long count) {
		Common::SeekableReadStream *rs = (Common::SeekableReadStream *)s->descriptor.pointer;
		if (!rs->seek((int64)offset, SEEK_SET))
			return count ? 0 : 1;	// a failed seek reads nothing; a seek request (count 0) answers nonzero for an error
		if (count == 0)
			return 0;
		return (unsigned long)rs->read(buffer, (uint32)count);
	}

	void initStream() {
		memset(&rec, 0, sizeof(rec));
		rec.size = (unsigned long)stream->size();
		rec.descriptor.pointer = stream;
		rec.read = ioFunc;
		rec.close = nullptr;
	}
};

// One cached glyph: coverage rows top first. A node of the library's LRU list.
struct Entry {
	TtfSizedData *owner;
	uint32 glyph;
	int left, top, w, h;
	uint32 cost;
	Common::Array<byte> cov;
	Entry *prev, *next;
	Entry() : owner(nullptr), glyph(0), left(0), top(0), w(0), h(0), cost(0), prev(nullptr), next(nullptr) {}
};

struct TtfRaster {
	int left, top, w, h;
	Common::Array<byte> cov;
	TtfRaster() : left(0), top(0), w(0), h(0) {}
};

struct TtfSizedData {
	TtfLibData *lib;
	TtfFace *face;
	FT_Face ft;
	TtfFaceData *faceData;
	FT_Size size;
	HiResHinting hinting;
	int px;
	int reqHeight, reqAscent;	// the key, as asked
	Common::HashMap<uint32, int> advances;
	Common::HashMap<uint32, Entry *> cache;
	Common::HashMap<uint32, bool> failed;
	uint32 bytes;

	TtfSizedData() : lib(nullptr), face(nullptr), ft(nullptr), faceData(nullptr), size(nullptr), hinting(kHiResHintNormal), px(0), reqHeight(0), reqAscent(0), bytes(0) {}
};

void TtfLibData::unlink(Entry *e) {
	if (e->prev)
		e->prev->next = e->next;
	else
		mru = e->next;
	if (e->next)
		e->next->prev = e->prev;
	else
		lru = e->prev;
	e->prev = e->next = nullptr;
}

void TtfLibData::pushFront(Entry *e) {
	e->prev = nullptr;
	e->next = mru;
	if (mru)
		mru->prev = e;
	mru = e;
	if (!lru)
		lru = e;
}

void TtfLibData::touch(Entry *e) {
	if (mru != e) {
		unlink(e);
		pushFront(e);
	}
}

void TtfLibData::drop(Entry *e) {
	unlink(e);
	e->owner->cache.erase(e->glyph);
	e->owner->bytes -= e->cost;
	bytes -= e->cost;
	delete e;
}

void TtfLibData::trim() {
	while (bytes > budget && lru)
		drop(lru);
}

struct TtfFace::Impl : TtfFaceData {};
struct TtfSizedFace::Impl : TtfSizedData {};
struct TtfLibrary::Impl : TtfLibData {
	explicit Impl(uint32 b) : TtfLibData(b) {}
};

namespace {

FT_Int32 loadFlags(HiResHinting h) {
	switch (h) {
	case kHiResHintLight:
		return FT_LOAD_TARGET_LIGHT | FT_LOAD_NO_BITMAP;
	case kHiResHintNone:
		return FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP;
	default:
		return FT_LOAD_DEFAULT | FT_LOAD_NO_BITMAP;
	}
}

FT_Render_Mode renderMode(HiResHinting h) {
	return h == kHiResHintLight ? FT_RENDER_MODE_LIGHT : FT_RENDER_MODE_NORMAL;
}

// Loads and renders glyph @p gi of a sized face. Nothing is counted or cached here. false with @p err on failure.
bool renderRaw(TtfSizedData *d, uint32 gi, TtfRaster &r, int &err) {
	err = FT_Activate_Size(d->size);
	if (err)
		return false;
	err = FT_Load_Glyph(d->ft, gi, loadFlags(d->hinting));
	if (err)
		return false;
	FT_GlyphSlot slot = d->ft->glyph;
	const int cap = 4 * d->px + 64;	// no real glyph is wider or taller than four em and a margin
	if (slot->format == FT_GLYPH_FORMAT_OUTLINE) {
		// Before FreeType allocates the bitmap: a hostile outline could ask for gigabytes.
		FT_BBox box;
		FT_Outline_Get_CBox(&slot->outline, &box);
		const int64 bw = (int64)((box.xMax + 63) >> 6) - (int64)(box.xMin >> 6), bh = (int64)((box.yMax + 63) >> 6) - (int64)(box.yMin >> 6);
		if (bw > cap || bh > cap) {
			err = -2;
			return false;
		}
	}
	if (slot->format != FT_GLYPH_FORMAT_BITMAP) {
		err = FT_Render_Glyph(slot, renderMode(d->hinting));
		if (err)
			return false;
	}
	const FT_Bitmap &b = slot->bitmap;
	r.left = slot->bitmap_left;
	r.top = slot->bitmap_top;
	if (b.width > (unsigned)cap || b.rows > (unsigned)cap) {
		err = -2;
		return false;
	}
	r.w = (int)b.width;
	r.h = (int)b.rows;
	if (r.w == 0 || r.h == 0) {
		r.w = r.h = 0;
		r.cov.clear();
		return true;
	}
	if (b.pixel_mode != FT_PIXEL_MODE_GRAY) {
		err = -1;
		return false;
	}
	r.cov.resize((uint)(r.w * r.h));
	hiResTtfCopyRows(b.buffer, r.h, r.w, b.pitch, r.cov.data());
	return true;
}

// The unhinted linear advance of glyph @p gi, rounded half to even.
bool loadAdvance(TtfSizedData *d, uint32 gi, int &adv, int &err) {
	err = FT_Activate_Size(d->size);
	if (err)
		return false;
	err = FT_Load_Glyph(d->ft, gi, FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP);
	if (err)
		return false;
	adv = hiResTtfRoundAdvance((int32)d->ft->glyph->linearHoriAdvance);
	return true;
}

// The rows of the ink of @p r from the baseline (top negative, bottom one past the last row); false when it has none.
bool inkRows(const TtfRaster &r, int &top, int &bottom) {
	int first = -1, last = -1;
	for (int y = 0; y < r.h; ++y) {
		for (int x = 0; x < r.w; ++x) {
			if (r.cov[(uint)(y * r.w + x)]) {
				if (first < 0)
					first = y;
				last = y;
				break;
			}
		}
	}
	if (first < 0)
		return false;
	top = -r.top + first;
	bottom = -r.top + last + 1;
	return true;
}

// probe_box() of mkfont: the union of the ink boxes of the characters, each rendered alone; a character the face does not map
// (glyph 0, .notdef) is skipped.
bool probeBox(TtfSizedData *d, const uint32 *cps, uint n, int &top, int &bottom) {
	bool any = false;
	for (uint i = 0; i < n; ++i) {
		const uint32 gi = d->face->glyphIndex(cps[i]);
		if (!gi)
			continue;
		TtfRaster r;
		int err;
		int t, b;
		if (!renderRaw(d, gi, r, err) || !inkRows(r, t, b))
			continue;
		top = any ? MIN(top, t) : t;
		bottom = any ? MAX(bottom, b) : b;
		any = true;
	}
	return any;
}

// The box of the Latin probe string by the outlines' control boxes in whole pixels, with the baseline in it (Pillow's getbbox()).
void latinBox(TtfSizedData *d, int &top, int &bottom) {
	top = bottom = 0;
	if (FT_Activate_Size(d->size))
		return;
	for (uint i = 0; i < ARRAYSIZE(kLatinProbe); ++i) {
		const uint32 gi = d->face->glyphIndex(kLatinProbe[i]);
		if (!gi || FT_Load_Glyph(d->ft, gi, loadFlags(d->hinting)) || d->ft->glyph->format != FT_GLYPH_FORMAT_OUTLINE)
			continue;
		FT_BBox box;
		FT_Outline_Get_CBox(&d->ft->glyph->outline, &box);
		top = MIN(top, -(int)((box.yMax + 63) >> 6));
		bottom = MAX(bottom, -(int)(box.yMin >> 6));
	}
}

int chooseAscent(TtfSizedData *d, int ascent, int descent, int cellH) {
	if (ascent + descent <= cellH)
		return ascent;
	int hTop = 0, hBottom = 0, inkTop = 0, inkBottom = 0;
	const bool hasBox = probeBox(d, kHangulProbe, ARRAYSIZE(kHangulProbe), hTop, hBottom);
	if (!hasBox || !probeBox(d, kCjkProbe, ARRAYSIZE(kCjkProbe), inkTop, inkBottom))
		latinBox(d, inkTop, inkBottom);
	// A face with none of the Hangul probes is a Latin face: mkfont --latin, so that the capital top goes to the cell top when the ink
	// is taller than the cell (the plan's Latin variant, 3.3). A face with a Hangul box whose CJK probe has no ink at all (it maps
	// none of 한 글 A Q g) uses the Latin box too, where mkfont would take the box of the string; no real font is like that.
	return hiResChooseAscentFrom(ascent, descent, inkTop, inkBottom, cellH, !hasBox, hasBox, hTop, hBottom);
}

Common::String ftErrorText(int err) {
	return Common::String::format("FreeType error %d", err);
}

} // End of anonymous namespace

// --- TtfFace ---

TtfFace::TtfFace(const Common::String &name) : _name(name), _faceCount(0), _impl(new Impl()) {}

TtfFace::~TtfFace() {
	delete _impl;
}

uint32 TtfFace::glyphIndex(uint32 cp) const {
	if (!_impl->face || !validCodePoint(cp))
		return 0;
	return (uint32)FT_Get_Char_Index(_impl->face, cp);
}

// --- TtfSizedFace ---

TtfSizedFace::TtfSizedFace(int px, int height) : _px(px), _height(height), _ascent(1), _maxWidth(px), _renders(0), _advanceLoads(0), _failed(0), _impl(new Impl()) {}

TtfSizedFace::~TtfSizedFace() {
	TtfSizedData *d = _impl;
	for (Common::HashMap<uint32, Entry *>::iterator it = d->cache.begin(); it != d->cache.end(); ++it) {
		Entry *e = it->_value;
		d->lib->unlink(e);
		d->lib->bytes -= e->cost;
		delete e;
	}
	if (d->size)
		FT_Done_Size(d->size);
	delete _impl;
}

bool TtfSizedFace::has(uint32 cp) const {
	return _impl->face->glyphIndex(cp) != 0;
}

void TtfSizedFace::fail(uint32 glyph, int err) {
	_impl->failed.setVal(glyph, true);
	++_failed;
	TtfFaceData *f = _impl->faceData;
	if (!f->warned) {
		f->warned = true;
		_impl->lib->warnings.push_back(Common::String::format("face %s: glyph %u failed (%s); it draws nothing", _impl->face->getName().c_str(),
		                                                      glyph, ftErrorText(err).c_str()));
	}
}

int TtfSizedFace::getAdvance(uint32 cp) {
	const uint32 gi = _impl->face->glyphIndex(cp);
	if (!gi)
		return 0;
	// An advance once answered does not change: the cache comes before the failed set, so a render failure found later keeps it.
	int adv = 0;
	if (_impl->advances.tryGetVal(gi, adv))
		return adv;
	if (_impl->failed.contains(gi))
		return 0;
	int err = 0;
	++_advanceLoads;
	if (!loadAdvance(_impl, gi, adv, err)) {
		fail(gi, err);
		return 0;
	}
	_impl->advances.setVal(gi, adv);
	return adv;
}

bool TtfSizedFace::isFailed(uint32 cp) const {
	const uint32 gi = _impl->face->glyphIndex(cp);
	return gi && _impl->failed.contains(gi);
}

bool TtfSizedFace::advanceFailed(uint32 cp) const {
	const uint32 gi = _impl->face->glyphIndex(cp);
	return gi && _impl->failed.contains(gi) && !_impl->advances.contains(gi);
}

bool TtfSizedFace::draw(uint32 cp, int x, int yBaseline, int w, int h, void (*plot)(void *ctx, int16 x, int16 y, uint8 coverage), void *ctx,
                        const Common::Rect *clip) {
	TtfSizedData *d = _impl;
	const uint32 gi = d->face->glyphIndex(cp);
	if (!gi || d->failed.contains(gi))
		return false;

	TtfRaster scratch;
	Entry *e = nullptr;
	const TtfRaster *r = nullptr;
	Entry *cached = nullptr;
	if (d->cache.tryGetVal(gi, cached)) {
		d->lib->touch(cached);
		e = cached;
	} else {
		int err = 0;
		++_renders;
		if (!renderRaw(d, gi, scratch, err)) {
			fail(gi, err);
			return false;
		}
		r = &scratch;
		const uint32 cost = (uint32)scratch.cov.size() + kEntryOverhead;
		if (cost <= d->lib->budget) {
			e = new Entry();
			e->owner = d;
			e->glyph = gi;
			e->left = scratch.left;
			e->top = scratch.top;
			e->w = scratch.w;
			e->h = scratch.h;
			e->cost = cost;
			e->cov = scratch.cov;
			d->lib->bytes += cost;
			d->bytes += cost;
			d->cache.setVal(gi, e);
			d->lib->pushFront(e);
			d->lib->trim();	// the new entry is the most recent: only older ones go (cost <= budget)
		}
	}
	const int left = e ? e->left : r->left, top = e ? e->top : r->top, gw = e ? e->w : r->w, gh = e ? e->h : r->h;
	const byte *cov = e ? e->cov.data() : r->cov.data();

	int minX = 0, minY = 0, maxX = MIN(w, 32767), maxY = MIN(h, 32767);
	if (clip) {
		minX = MAX<int>(minX, clip->left);
		minY = MAX<int>(minY, clip->top);
		maxX = MIN<int>(maxX, clip->right);
		maxY = MIN<int>(maxY, clip->bottom);
	}
	for (int row = 0; row < gh; ++row) {
		const int py = yBaseline - top + row;
		if (py < minY || py >= maxY)
			continue;
		for (int col = 0; col < gw; ++col) {
			const int px = x + left + col;
			if (px < minX || px >= maxX)
				continue;
			const byte c = cov[row * gw + col];
			if (c)
				plot(ctx, (int16)px, (int16)py, c);
		}
	}
	return true;
}

uint32 TtfSizedFace::getCachedBytes() const {
	return _impl->bytes;
}

// --- TtfLibrary ---

bool TtfLibrary::isBuilt() {
	return true;
}

TtfLibrary::TtfLibrary(uint32 rasterBudget) : _impl(new Impl(rasterBudget)) {
	TtfLibData *d = _impl;
	if (FT_Init_FreeType(&d->ft)) {
		d->ft = nullptr;
		return;
	}
	d->ready = true;
	FT_Int major = 0, minor = 0, patch = 0;
	FT_Library_Version(d->ft, &major, &minor, &patch);
	d->version = Common::String::format("%d.%d.%d", (int)major, (int)minor, (int)patch);

	// Pin what changes pixels, so a user's FREETYPE_PROPERTIES cannot (3.2). A failure keeps the library default.
	FT_UInt interpreter = 40;
	FT_Bool noDarkening = 1;
	if (FT_Property_Set(d->ft, "truetype", "interpreter-version", &interpreter))
		debug(1, "hires text: FreeType %s: truetype:interpreter-version=40 not set", d->version.c_str());
	if (FT_Property_Set(d->ft, "cff", "no-stem-darkening", &noDarkening))
		debug(1, "hires text: FreeType %s: cff:no-stem-darkening=1 not set", d->version.c_str());
	FT_UInt iv = 0;
	FT_Bool nd = 0;
	if (!FT_Property_Get(d->ft, "truetype", "interpreter-version", &iv))
		d->interpreter = (int)iv;
	if (!FT_Property_Get(d->ft, "cff", "no-stem-darkening", &nd))
		d->noStemDarkening = nd ? 1 : 0;
}

TtfLibrary::~TtfLibrary() {
	TtfLibData *d = _impl;
	for (uint i = 0; i < d->sizedFaces.size(); ++i)
		delete d->sizedFaces[i];
	d->sizedFaces.clear();
	for (uint i = 0; i < d->faces.size(); ++i)
		delete d->faces[i];
	d->faces.clear();
	if (d->ft)
		FT_Done_FreeType(d->ft);
	delete _impl;
}

bool TtfLibrary::isReady() const {
	return _impl->ready;
}

Common::String TtfLibrary::getVersion() const {
	return _impl->version;
}

int TtfLibrary::getInterpreterVersion() const {
	return _impl->interpreter;
}

int TtfLibrary::getNoStemDarkening() const {
	return _impl->noStemDarkening;
}

TtfFace *TtfLibrary::openFace(Common::SeekableReadStream *stream, const Common::String &name, int index, bool whole, Common::String &error) {
	TtfLibData *ld = _impl;
	error.clear();
	if (!ld->ready) {
		delete stream;
		error = "FreeType did not start";
		return nullptr;
	}
	if (!stream) {
		error = "no stream";
		return nullptr;
	}
	if (index < 0) {
		delete stream;
		error = Common::String::format("face index %d: not a face number", index);
		return nullptr;
	}
	TtfFace *f = new TtfFace(name);
	TtfFaceData *d = f->_impl;
	d->lib = ld;
	d->stream = stream;

	FT_Open_Args args;
	memset(&args, 0, sizeof(args));
	const int64 size = stream->size();
	if (size <= 0) {
		error = "the file is empty or cannot be read";
		delete f;
		return nullptr;
	}
	if (whole) {
		if (size > kMaxWholeSize) {
			error = Common::String::format("the file is too big to load whole (%d bytes, at most %d)", (int)size, (int)kMaxWholeSize);
			delete f;
			return nullptr;
		}
		d->memory.resize((uint)size);
		if (!stream->seek(0, SEEK_SET) || stream->read(d->memory.data(), (uint32)size) != (uint32)size) {
			error = "read error";
			delete f;
			return nullptr;
		}
		delete d->stream;
		d->stream = nullptr;
		args.flags = FT_OPEN_MEMORY;
		args.memory_base = d->memory.data();
		args.memory_size = (FT_Long)size;
	} else {
		d->initStream();
		args.flags = FT_OPEN_STREAM;
		args.stream = &d->rec;
	}

	int err = FT_Open_Face(ld->ft, &args, index, &d->face);
	if (err) {
		d->face = nullptr;
		error = err == FT_Err_Unknown_File_Format ? Common::String("not a TrueType/OpenType font") : ftErrorText(err);
		if (index > 0) {
			// A bad collection index: name how many faces the file has.
			if (!whole)
				d->initStream();
			FT_Face probe = nullptr;
			if (!FT_Open_Face(ld->ft, &args, -1, &probe) && probe) {
				error = Common::String::format("face index %d: the file has %d faces", index, (int)probe->num_faces);
				FT_Done_Face(probe);
			}
		}
		delete f;
		return nullptr;
	}
	FT_Face face = d->face;
	if ((index & 0xFFFF) >= face->num_faces) {
		error = Common::String::format("face index %d: the file has %d faces", index, (int)face->num_faces);
		delete f;
		return nullptr;
	}
	if (!FT_IS_SCALABLE(face)) {
		error = "not a scalable font";
		delete f;
		return nullptr;
	}
	if (FT_Select_Charmap(face, FT_ENCODING_UNICODE)) {
		error = "no Unicode cmap";
		delete f;
		return nullptr;
	}
	f->_faceCount = (int)face->num_faces;
	ld->faces.push_back(f);
	return f;
}

HiResHinting TtfSizedFace::getHinting() const { return _impl->hinting; }

TtfSizedFace *TtfLibrary::sizedFace(TtfFace *face, int px, HiResHinting hinting, int height, int ascent) {
	TtfLibData *ld = _impl;
	if (!ld->ready || !face || face->_impl->lib != ld)
		return nullptr;
	if (height == 0)
		height = px;
	if (px < kMinPixelSize || px > kMaxPixelSize || height < 1 || height > kMaxCellHeight || ascent < 0)
		return nullptr;
	for (uint i = 0; i < ld->sizedFaces.size(); ++i) {
		const TtfSizedFace *s = ld->sizedFaces[i];
		const TtfSizedData *sd = s->_impl;
		if (sd->face == face && s->_px == px && sd->hinting == hinting && sd->reqHeight == height && sd->reqAscent == ascent)
			return ld->sizedFaces[i];
	}

	TtfSizedFace *s = new TtfSizedFace(px, height);
	TtfSizedData *d = s->_impl;
	d->lib = ld;
	d->face = face;
	d->faceData = face->_impl;
	d->ft = face->_impl->face;
	d->hinting = hinting;
	d->px = px;
	d->reqHeight = height;
	d->reqAscent = ascent;
	if (FT_New_Size(d->ft, &d->size) || FT_Activate_Size(d->size) || FT_Set_Pixel_Sizes(d->ft, 0, (FT_UInt)px)) {
		delete s;
		return nullptr;
	}

	const FT_Size_Metrics &m = d->size->metrics;
	const int lineAscent = pixelOf(m.ascender), lineDescent = -pixelOf(m.descender);

	// The cell width: the pixel size or the width of a syllable, not max_advance (3.3). Not an advance load of the map.
	uint32 gi = face->glyphIndex(0xAC00);
	int adv = 0, err = 0;
	s->_maxWidth = px;
	if (gi && loadAdvance(d, gi, adv, err))
		s->_maxWidth = MAX(px, adv);

	int a = ascent > 0 ? ascent : chooseAscent(d, lineAscent, lineDescent, height);
	s->_ascent = CLIP(a, 1, height);
	ld->sizedFaces.push_back(s);
	{
		static const char *const kHintNames[] = { "normal", "light", "none" };
		const Common::String line = Common::String::format("Hi-res text: face %s = %s #%d %d px (%s hinting, ascent %d, height %d, FreeType %s)",
		                                                   face->getName().c_str(),
		                                                   (face->getFileName().empty() ? face->getName() : face->getFileName()).c_str(),
		                                                   (int)(ld->ft ? d->ft->face_index & 0xFFFF : 0), px, kHintNames[hinting],
		                                                   (int)s->_ascent, height, ld->version.c_str());
		debug(1, "%s", line.c_str());
		if (ld->keepLog && ld->logLines.size() < 256)	// only the tests ask for them
			ld->logLines.push_back(line);
	}
	return s;
}

uint32 TtfLibrary::getBudget() const {
	return _impl->budget;
}

uint TtfLibrary::getSizedFaceCount() const {
	return _impl->sizedFaces.size();
}

uint32 TtfLibrary::getRasterBytes() const {
	return _impl->bytes;
}

void TtfLibrary::setBudget(uint32 bytes) {
	_impl->budget = bytes;
	_impl->trim();
}

void TtfLibrary::takeWarnings(Common::Array<Common::String> &out) {
	for (uint i = 0; i < _impl->warnings.size(); ++i)
		out.push_back(_impl->warnings[i]);
	_impl->warnings.clear();
}

void TtfLibrary::setKeepLogLines(bool keep) {
	_impl->keepLog = keep;
}

void TtfLibrary::takeLogLines(Common::Array<Common::String> &out) {
	for (uint i = 0; i < _impl->logLines.size(); ++i)
		out.push_back(_impl->logLines[i]);
	_impl->logLines.clear();
}

#else // !HIRES_TTF_HAVE_FT

// A build without FreeType 2.9 or newer: the same classes, failing. No face opens, no sized face exists, every query answers 0.

struct TtfFace::Impl {};
struct TtfSizedFace::Impl {};
struct TtfLibrary::Impl {};

TtfFace::TtfFace(const Common::String &name) : _name(name), _faceCount(0), _impl(nullptr) {}
TtfFace::~TtfFace() {}
uint32 TtfFace::glyphIndex(uint32 cp) const { return 0; }

TtfSizedFace::TtfSizedFace(int px, int height) : _px(px), _height(height), _ascent(1), _maxWidth(px), _renders(0), _advanceLoads(0), _failed(0), _impl(nullptr) {}
TtfSizedFace::~TtfSizedFace() {}
bool TtfSizedFace::has(uint32 cp) const { return false; }
void TtfSizedFace::fail(uint32 glyph, int err) {}
int TtfSizedFace::getAdvance(uint32 cp) { return 0; }
bool TtfSizedFace::isFailed(uint32 cp) const { return false; }
bool TtfSizedFace::advanceFailed(uint32 cp) const { return false; }
bool TtfSizedFace::draw(uint32 cp, int x, int yBaseline, int w, int h, void (*plot)(void *ctx, int16 x, int16 y, uint8 coverage), void *ctx,
                        const Common::Rect *clip) {
	return false;
}
uint32 TtfSizedFace::getCachedBytes() const { return 0; }
HiResHinting TtfSizedFace::getHinting() const { return kHiResHintNormal; }

bool TtfLibrary::isBuilt() { return false; }
TtfLibrary::TtfLibrary(uint32 rasterBudget) : _impl(nullptr) {}
TtfLibrary::~TtfLibrary() {}
bool TtfLibrary::isReady() const { return false; }
Common::String TtfLibrary::getVersion() const { return Common::String(); }
int TtfLibrary::getInterpreterVersion() const { return -1; }
int TtfLibrary::getNoStemDarkening() const { return -1; }
TtfFace *TtfLibrary::openFace(Common::SeekableReadStream *stream, const Common::String &name, int index, bool whole, Common::String &error) {
	delete stream;
	error = "no FreeType 2.9 or newer in this build";
	return nullptr;
}
TtfSizedFace *TtfLibrary::sizedFace(TtfFace *face, int px, HiResHinting hinting, int height, int ascent) { return nullptr; }
uint32 TtfLibrary::getBudget() const { return 0; }
uint32 TtfLibrary::getRasterBytes() const { return 0; }
uint TtfLibrary::getSizedFaceCount() const { return 0; }
void TtfLibrary::setBudget(uint32 bytes) {}
void TtfLibrary::takeWarnings(Common::Array<Common::String> &out) {}
void TtfLibrary::takeLogLines(Common::Array<Common::String> &out) {}
void TtfLibrary::setKeepLogLines(bool keep) {}

#endif // HIRES_TTF_HAVE_FT

} // End of namespace Graphics
