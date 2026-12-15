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

#ifndef GRAPHICS_HIRES_TEXT_MAP_PICK_H
#define GRAPHICS_HIRES_TEXT_MAP_PICK_H

#include "common/array.h"
#include "common/path.h"
#include "common/str.h"

#include "graphics/hires_text/font_map.h"
#include "graphics/hires_text/hires_options.h"

namespace Graphics {

class HiResFiles;

class HiResFaceCache;

/** The map a game draws hi-res text with. */
struct HiResPick {
	HiResPick() : kind(kHiResFontAuto), target(kHiResTargetAuto), blend(kHiResBlendAuto) {}
	Common::Path path;
	HiResFontKind kind;  ///< auto: named by hires_text_map
	HiResMap map;        ///< loaded with the target's sections (the query's target, or the one resolved for this map)
	HiResRenderTarget target; ///< the screen this map draws on (P10 3.5), resolved from the map read without target sections
	HiResBlend blend;         ///< hires_text_blend, else the untargeted map's blend
};

/**
 * What the pick needs to know about the screen (P10 3.5): the targets the backend offers, whether the text goes to the FM-Towns text
 * layer, and the face cache that probes a face's coverage (null: no probe; the query must then carry its target, as AGI's does).
 */
struct HiResPickContext {
	HiResPickContext() : offered(0), textLayer(false), faces(nullptr) {}
	uint32 offered;
	bool textLayer;
	HiResFaceCache *faces;
};

/**
 * Picks the map (P10 3.5): hires_text_map when set (an empty value: no map), else the first kind of hiResFontOrder(hires_text_font)
 * whose map is in the game's language folder or game folder. For each candidate the map is loaded without target sections, its
 * target (the query's own when it carries one, else from @p context's offered targets and the face coverage) and blend are resolved,
 * and it is loaded again with that target's sections; it is taken when every font value of that map names a face that locate()
 * finds, and, for a TrueType face, @p out's screen can draw it (hiResTtfDraws). @p out gets path, kind, map, target and blend.
 * Each candidate passed over leaves a line in @p notes. False when no map is left (or hires_text is off).
 */
bool pickHiResMap(const HiResOptions &options, const Common::Path &gameDir, const Common::String &langFolder,
                  const HiResMapQualifiers &qualifiers, const HiResPickContext &context, HiResFiles &files, HiResPick &out,
                  Common::Array<Common::String> &notes);

/** Whether a value names no file (only original) or one @p files locates. */
bool hiResValueAvailable(const HiResFontValue &value, HiResFiles &files);

} // End of namespace Graphics

#endif
