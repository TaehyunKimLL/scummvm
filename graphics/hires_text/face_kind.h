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

#ifndef GRAPHICS_HIRES_TEXT_FACE_KIND_H
#define GRAPHICS_HIRES_TEXT_FACE_KIND_H

#include "common/str.h"
#include "common/types.h"

namespace Graphics {

/** What a face file is, by its first bytes (docs/korean/plans/P10-truetype-opentype.md, 3.2). Pure; every build. */
enum HiResFaceKind { kHiResFaceUnknown = 0, kHiResFaceSvf, kHiResFaceTtf };

/**
 * The kind of the file whose first @p size bytes are @p data: TrueType/OpenType by 0x00010000, "true", "OTTO" or "ttcf"
 * (a collection); SVF by "SVFN"; anything else, also a file shorter than 4 bytes, unknown.
 */
HiResFaceKind hiResFaceKindOfMagic(const byte *data, uint32 size);

/**
 * Whether @p name has a font extension (.ttf .otf .ttc .otc, any case). This is the test that must not open files (the
 * availability check, isCoverage); a name without one is taken for an SVF face.
 */
bool hiResHasFontExtension(const Common::String &name);

/** The kind a name claims: TrueType for a font extension, else SVF. */
inline HiResFaceKind hiResFaceKindOfName(const Common::String &name) {
	return hiResHasFontExtension(name) ? kHiResFaceTtf : kHiResFaceSvf;
}

} // End of namespace Graphics

#endif
