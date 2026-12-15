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

#include "graphics/hires_text/ttfface.h"

namespace Graphics {

// SKELETON: the stubs of a build without FreeType, which claim to be built so that the tests that need FreeType run and fail.
int hiResTtfRoundAdvance(int32 linear) {
	return 0;
}

void hiResTtfCopyRows(const byte *buffer, int rows, int width, int pitch, byte *out) {
}

struct TtfFace::Impl {};
struct TtfSizedFace::Impl {};
struct TtfLibrary::Impl {};

TtfFace::TtfFace(const Common::String &name) : _name(name), _faceCount(0), _impl(nullptr) {}
TtfFace::~TtfFace() {}
uint32 TtfFace::glyphIndex(uint32 cp) const { return 0; }

TtfSizedFace::TtfSizedFace(int px, int height) : _px(px), _height(height), _ascent(0), _maxWidth(0), _renders(0), _advanceLoads(0), _failed(0), _impl(nullptr) {}
TtfSizedFace::~TtfSizedFace() {}
bool TtfSizedFace::has(uint32 cp) const { return false; }
int TtfSizedFace::getAdvance(uint32 cp) { return 0; }
bool TtfSizedFace::draw(uint32 cp, int x, int yBaseline, int w, int h, void (*plot)(void *ctx, int16 x, int16 y, uint8 coverage), void *ctx, const Common::Rect *clip) { return false; }
uint32 TtfSizedFace::getCachedBytes() const { return 0; }

bool TtfLibrary::isBuilt() { return true; }
TtfLibrary::TtfLibrary(uint32 rasterBudget) : _impl(nullptr) {}
TtfLibrary::~TtfLibrary() {}
bool TtfLibrary::isReady() const { return false; }
Common::String TtfLibrary::getVersion() const { return Common::String(); }
int TtfLibrary::getInterpreterVersion() const { return -1; }
int TtfLibrary::getNoStemDarkening() const { return -1; }
TtfFace *TtfLibrary::openFace(Common::SeekableReadStream *stream, const Common::String &name, int index, bool whole, Common::String &error) { delete stream; error = "skeleton"; return nullptr; }
TtfSizedFace *TtfLibrary::sizedFace(TtfFace *face, int px, HiResHinting hinting, int height, int ascent) { return nullptr; }
uint32 TtfLibrary::getBudget() const { return 0; }
uint32 TtfLibrary::getRasterBytes() const { return 0; }
void TtfLibrary::setBudget(uint32 bytes) {}
void TtfLibrary::takeWarnings(Common::Array<Common::String> &out) {}

} // End of namespace Graphics
