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

#include "graphics/hires_text/face_kind.h"

#include "common/util.h"

namespace Graphics {

HiResFaceKind hiResFaceKindOfMagic(const byte *data, uint32 size) {
	if (!data || size < 4)
		return kHiResFaceUnknown;
	if (data[0] == 'S' && data[1] == 'V' && data[2] == 'F' && data[3] == 'N')
		return kHiResFaceSvf;
	if (data[0] == 0 && data[1] == 1 && data[2] == 0 && data[3] == 0)	// 0x00010000: TrueType outlines
		return kHiResFaceTtf;
	if (!memcmp(data, "true", 4) || !memcmp(data, "OTTO", 4) || !memcmp(data, "ttcf", 4))
		return kHiResFaceTtf;
	return kHiResFaceUnknown;
}

bool hiResHasFontExtension(const Common::String &name) {
	const char *const exts[] = { ".ttf", ".otf", ".ttc", ".otc" };
	for (uint i = 0; i < ARRAYSIZE(exts); ++i)
		if (name.hasSuffixIgnoreCase(exts[i]) && name.size() > 4)
			return true;
	return false;
}

} // End of namespace Graphics
