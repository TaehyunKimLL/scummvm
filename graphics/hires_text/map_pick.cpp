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

#include "graphics/hires_text/map_pick.h"

#include "common/ptr.h"
#include "common/stream.h"

#include "graphics/hires_text/face_kind.h"
#include "graphics/hires_text/font_set.h"
#include "graphics/hires_text/hires_files.h"

namespace Graphics {

bool hiResValueAvailable(const HiResFontValue &value, HiResFiles &files) {
	for (uint i = 0; i < value.faces.size(); ++i)
		if (!files.locate(value.faces[i]).empty())
			return true;
	return value.faces.empty();
}

namespace {

/** Why a font value has no usable face: nothing located (kMissing) or only a TrueType face this screen cannot draw. */
struct Refusal {
	Refusal() : ttf(false) {}
	Common::String face;
	bool ttf;
};

/**
 * A face is usable if it is located and (it is not a TrueType face, or TrueType draws here: hiResTtfDraws() of the screen,
 * @p ttfDraws). A value with no faces (only original) is usable.
 */
bool valueUsable(const HiResFontValue &value, HiResFiles &files, bool ttfDraws, Refusal &why) {
	if (value.faces.empty())
		return true;
	why.face = value.faces[0].name;
	why.ttf = false;
	for (uint i = 0; i < value.faces.size(); ++i) {
		if (files.locate(value.faces[i]).empty())
			continue;
		if (!hiResHasFontExtension(value.faces[i].path.baseName()) || ttfDraws)
			return true;
		if (!why.ttf) {	// the first located TrueType face this screen cannot draw is the one named
			why.ttf = true;
			why.face = value.faces[i].name;
		}
	}
	return false;
}

bool scopeAvailable(const HiResFontScope &s, HiResFiles &files, bool ttfDraws, Refusal &why) {
	if (s.faceSet && !valueUsable(s.face, files, ttfDraws, why))
		return false;
	for (uint i = 0; i < s.rangeValues.size(); ++i)
		if (!valueUsable(s.rangeValues[i], files, ttfDraws, why))
			return false;
	return true;
}

bool mapAvailable(const HiResMap &map, HiResFiles &files, bool ttfDraws, Refusal &why) {
	bool ok = scopeAvailable(map.font, files, ttfDraws, why);
	for (Common::HashMap<int, HiResFontScope>::const_iterator it = map.fontIds.begin(); ok && it != map.fontIds.end(); ++it)
		ok = scopeAvailable(it->_value, files, ttfDraws, why);
	return ok;
}

bool loadPath(HiResFiles &files, const Common::Path &path, const Common::String &name, const HiResMapQualifiers &q,
              HiResMap &map) {
	Common::ScopedPtr<Common::SeekableReadStream> s(files.open(path));
	return s && HiResFontMap::load(*s, name, path.getParent(), q, map);
}

/** "which this screen cannot draw (target clut8)", "... (target rgb565, blend off)", or the no-FreeType form. */
Common::String ttfCannotDraw(HiResRenderTarget target, HiResBlend blend, bool textLayer) {
	if (!hiResTtfBuilt())
		return "which this build cannot draw (no FreeType)";
	return Common::String::format("which this screen cannot draw (target %s%s%s)", HiResFontMap::targetName(target),
	                              target != kHiResTargetClut8 && blend == kHiResBlendOff ? ", blend off" : "",
	                              target != kHiResTargetClut8 && textLayer ? ", text layer" : "");
}

enum Verdict { kAccepted, kDoesNotLoad, kRefused };

/**
 * P10 3.5 steps 1-6 for one candidate map: load it without target sections, resolve its target and blend from that map (the
 * query's own target when it carries one), reload with the target's sections, and check that every font value has a usable face.
 * @p what names the candidate in a note ("svf map HIRESVF.MAP", "hires_text_map X"); @p why is the note of a refusal.
 */
Verdict tryCandidate(const HiResOptions &options, const HiResMapQualifiers &qualifiers, const HiResPickContext &context,
                     HiResFiles &files, const Common::Path &path, const Common::String &name, const Common::String &what,
                     HiResMap &map, HiResRenderTarget &target, HiResBlend &blend, Common::Array<Common::String> &notes,
                     Common::String &why, Common::String &targetNote) {
	HiResMapQualifiers plain = qualifiers;
	plain.target = kHiResTargetAuto;
	HiResMap untargeted;
	if (!loadPath(files, path, name, plain, untargeted)) {
		why = untargeted.warnings.empty() ? "does not load" : "does not load: " + untargeted.warnings[0];
		map.warnings = untargeted.warnings;
		return kDoesNotLoad;
	}
	blend = resolveBlend(options, &untargeted);
	targetNote.clear();
	if (qualifiers.target != kHiResTargetAuto) {
		target = qualifiers.target;	// AGI: one fixed target for every candidate
	} else {
		bool anyCoverage = false;
		for (HiResFaceNames::const_iterator it = untargeted.faces.begin(); context.faces && it != untargeted.faces.end(); ++it)
			anyCoverage = anyCoverage || context.faces->isCoverage(it->_value);
		target = resolveRenderTarget(options, &untargeted, anyCoverage, context.offered, targetNote);
	}
	HiResMapQualifiers targeted = qualifiers;
	targeted.target = target;
	if (!loadPath(files, path, name, targeted, map)) {
		why = map.warnings.empty() ? "does not load" : "does not load: " + map.warnings[0];
		return kDoesNotLoad;
	}
	const bool ttfDraws = hiResTtfDraws(target, blend, context.textLayer);
	Refusal refusal;
	if (!mapAvailable(map, files, ttfDraws, refusal)) {
		why = refusal.ttf ? Common::String::format("face %s is TrueType, %s", refusal.face.c_str(),
		                                           ttfCannotDraw(target, blend, context.textLayer).c_str()) :
		                    "face " + refusal.face + " is missing";
		return kRefused;
	}
	return kAccepted;
}

} // End of anonymous namespace

bool pickHiResMap(const HiResOptions &options, const Common::Path &gameDir, const Common::String &langFolder,
                  const HiResMapQualifiers &qualifiers, const HiResPickContext &context, HiResFiles &files, HiResPick &out,
                  Common::Array<Common::String> &notes) {
	if (!options.enabled) {
		notes.push_back("hires_text is off");
		return false;
	}
	if (options.mapSet) {
		if (options.map.empty()) {
			notes.push_back("hires_text_map is empty: no map");
			return false;
		}
		out.path = findGameMapFile(files, gameDir, langFolder, options.map);
		out.kind = kHiResFontAuto;
		if (out.path.empty()) {
			notes.push_back("hires_text_map " + options.map + ": not found");
			return false;
		}
		// The same steps as an auto-picked map, the engine's default map included (the engines fall back through here): a font
		// value with no usable face refuses the map, and the engine falls back to its own map instead of drawing nothing of that id.
		Common::String why, targetNote;
		HiResMap map;
		HiResRenderTarget target = kHiResTargetAuto;
		HiResBlend blend = kHiResBlendAuto;
		const Verdict v = tryCandidate(options, qualifiers, context, files, out.path, options.map, "hires_text_map " + options.map, map,
		                               target, blend, notes, why, targetNote);
		if (v == kDoesNotLoad) {
			notes.push_back("hires_text_map " + options.map + ": does not load");
			notes.push_back(map.warnings);
			return false;
		}
		if (v == kRefused) {
			notes.push_back("hires_text_map " + options.map + ": " + why);
			return false;
		}
		out.map = map;
		out.target = target;
		out.blend = blend;
		if (!targetNote.empty())
			notes.push_back(targetNote);
		return true;
	}
	if (options.font == kHiResFontTtf && !hiResTtfBuilt())
		notes.push_back("hires_text_font=ttf: this build has no FreeType; TrueType maps are not read");
	const Common::Array<HiResFontKind> order = hiResFontOrder(options.font);
	for (uint i = 0; i < order.size(); ++i) {
		const char *name = hiResFontKindMap(order[i]);
		const Common::Path path = findGameMapFile(files, gameDir, langFolder, name);
		if (path.empty()) {
			notes.push_back(Common::String::format("%s map %s: not in the game folder", hiResFontKindName(order[i]), name));
			continue;
		}
		Common::String why, targetNote;
		HiResMap map;
		HiResRenderTarget target = kHiResTargetAuto;
		HiResBlend blend = kHiResBlendAuto;
		const Verdict v = tryCandidate(options, qualifiers, context, files, path, name, name, map, target, blend, notes, why,
		                               targetNote);
		if (v != kAccepted) {
			notes.push_back(Common::String::format("%s map %s: %s", hiResFontKindName(order[i]), name, why.c_str()));
			continue;
		}
		out.path = path;
		out.kind = order[i];
		out.map = map;
		out.target = target;
		out.blend = blend;
		if (!targetNote.empty())
			notes.push_back(targetNote);
		return true;
	}
	return false;
}

} // End of namespace Graphics
