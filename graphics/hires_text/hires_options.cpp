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

#include "graphics/hires_text/hires_options.h"
#include "graphics/hires_text/hires_defaults.h"
#include "graphics/hires_text/ttfface.h"

#include "common/config-manager.h"
#include "common/textconsole.h"
#include "common/util.h"

namespace Graphics {

HiResOptions::HiResOptions()
	: enabled(true), font(kHiResFontAuto), mapSet(false), scale(0), blend(kHiResBlendAuto), target(kHiResTargetAuto),
	  hangulBreak(kHangulBreakWord), hangulBreakSet(false), log(false), ttfHinting(kHiResHintNormal), wholeKb(256) {
}

namespace {

void bad(Common::Array<Common::String> &warnings, const char *key, const Common::String &value, const char *allowed) {
	warnings.push_back(Common::String::format("%s '%s' is not %s; ignoring it", key, value.c_str(), allowed));
}

bool confManGet(const char *key, Common::String &value, void *) {
	return hiResSetting(key, value);
}

} // End of anonymous namespace

const HiResDefaultRules &hiResBuiltinDefaults() {
	// What dists/engine-data/hires_text/defaults.ini says; the rows when that file cannot be read.
	static const char *const kRows[][5] = {
		{ "dos", "", "", "render_target", "clut8" },
		{ "dos", "", "", "hires_text_whole_kb", "64" },
		{ "dos", "scumm", "loomtwn", "render_target", "rgb555" },
	};
	static HiResDefaultRules *rows = nullptr;
	if (!rows) {
		rows = new HiResDefaultRules();
		for (uint i = 0; i < ARRAYSIZE(kRows); ++i) {
			HiResDefaultRule r;
			r.platform = kRows[i][0];
			r.engine = kRows[i][1];
			r.game = kRows[i][2];
			r.key = kRows[i][3];
			r.value = kRows[i][4];
			r.section = "built-in [" + r.platform + (r.engine.empty() && r.game.empty() ? "" : ":" + r.engine) +
			            (r.game.empty() ? "" : ":" + r.game) + "]";
			rows->push_back(r);
		}
	}
	return *rows;
}

bool hiResLookupDefault(const HiResDefaultRules &rules, const Common::String &platform, const Common::String &engine,
                        const Common::String &game, const Common::String &target, const char *key, Common::String &value) {
	int row;
	return hiResLookupDefaultRow(rules, platform, engine, game, target, key, value, row);
}

bool hiResLookupDefaultRow(const HiResDefaultRules &rules, const Common::String &platform, const Common::String &engine,
                           const Common::String &game, const Common::String &target, const char *key, Common::String &value,
                           int &row) {
	row = -1;
	int best = -1, bestRank = -1;
	for (uint i = 0; i < rules.size(); ++i) {
		const HiResDefaultRule &r = rules[i];
		if (r.key.empty() || !r.key.equalsIgnoreCase(key))
			continue;
		const bool hp = !r.platform.empty(), he = !r.engine.empty(), hg = !r.game.empty();
		if ((hp && !platform.equalsIgnoreCase(r.platform)) || (he && !engine.equalsIgnoreCase(r.engine)) ||
		    (hg && !game.equalsIgnoreCase(r.game) && !target.equalsIgnoreCase(r.game)))
			continue;
		const int rank = (hg ? 4 : 0) + (he ? 2 : 0) + (hp ? 1 : 0);
		if (rank >= bestRank) {
			best = i;
			bestRank = rank;
		}
	}
	if (best < 0)
		return false;
	value = rules[best].value;
	row = best;
	return true;
}

namespace {

Common::String *g_platform = nullptr;

const char *compiledPlatform() {
#if defined(DOS_DJGPP) || defined(__DJGPP__)
	return "dos";
#elif defined(WIN32) || defined(_WIN32)
	return "windows";
#elif defined(IPHONE)
	return "ios";
#elif defined(MACOSX) || defined(__APPLE__)
	return "macos";
#elif defined(ANDROID) || defined(__ANDROID__)
	return "android";
#elif defined(__linux__)
	return "linux";
#elif defined(__unix__) || defined(POSIX)
	return "unix";
#else
	return "other";
#endif
}

} // End of anonymous namespace

const Common::String &hiResPlatform() {
	if (!g_platform)
		g_platform = new Common::String(compiledPlatform());
	return *g_platform;
}

void hiResSetPlatform(const Common::String &platform) {
	hiResPlatform();
	*g_platform = platform;	// the lookup ignores case
}

namespace {

const char *const kLoggedKeys[] = { "hires_text", "hires_text_font", "hires_text_map", "hires_text_scale", "hires_text_blend",
                                    "render_target", "hangul_break", "hires_text_whole_kb", "hires_text_ttf_hinting" };
Common::Array<Common::String> *g_logged = nullptr;	// what hiResLogSettings() logged last

} // End of anonymous namespace

bool hiResSettingOrigin(const char *key, Common::String &value, Common::String &origin) {
	origin.clear();
	if (ConfMan.hasKey(key)) {
		value = ConfMan.get(key);
		const Common::String &active = ConfMan.getActiveDomainName();
		if (ConfMan.hasKey(key, Common::ConfigManager::kTransientDomain))
			origin = "command line/--set";
		else if (ConfMan.hasKey(key, Common::ConfigManager::kSessionDomain))
			origin = "session";
		else if (!active.empty() && ConfMan.hasKey(key, active))
			origin = "game section [" + active + "]";
		else if (ConfMan.hasKey(key, Common::ConfigManager::kApplicationDomain))
			origin = "[scummvm]";
		else
			origin = "settings";
		return true;
	}
	int row;
	if (hiResLookupDefaultRow(hiResActiveDefaults(), hiResPlatform(), ConfMan.get("engineid"), ConfMan.get("gameid"),
	                          ConfMan.getActiveDomainName(), key, value, row)) {
		const HiResDefaultRules &rules = hiResActiveDefaults();
		origin = (row >= 0 && row < (int)rules.size() && !rules[row].section.empty()) ? rules[row].section
		                                                                                : Common::String("defaults row");
		return true;
	}
	// hasKey() ignores the defaults domain: a value a platform or engine registered is read here.
	if (ConfMan.hasDefault(key)) {
		value = ConfMan.get(key);
		origin = "registered default";
		return true;
	}
	return false;
}

bool hiResSetting(const char *key, Common::String &value, bool *isExplicit) {
	if (isExplicit)
		*isExplicit = false;
	if (ConfMan.hasKey(key)) {
		value = ConfMan.get(key);
		if (isExplicit)
			*isExplicit = true;
		return true;
	}
	Common::String origin;
	return hiResSettingOrigin(key, value, origin);
}

Common::Array<Common::String> hiResSettingsReport() {
	Common::Array<Common::String> lines;
	for (uint i = 0; i < ARRAYSIZE(kLoggedKeys); ++i) {
		Common::String v, origin;
		if (hiResSettingOrigin(kLoggedKeys[i], v, origin))
			lines.push_back(Common::String::format("Hi-res text: %s=%s (%s)", kLoggedKeys[i], v.c_str(), origin.c_str()));
		else
			lines.push_back(Common::String::format("Hi-res text: %s not set (code default)", kLoggedKeys[i]));
	}
	return lines;
}

void hiResLogSettings() {
	const Common::Array<Common::String> lines = hiResSettingsReport();
	Common::String state = ConfMan.getActiveDomainName();
	for (uint i = 0; i < lines.size(); ++i)
		state += "\n" + lines[i];
	if (!g_logged)
		g_logged = new Common::Array<Common::String>();
	if (g_logged->size() == 1 && (*g_logged)[0] == state)
		return;
	g_logged->clear();
	g_logged->push_back(state);
	for (uint i = 0; i < lines.size(); ++i)
		debug("%s", lines[i].c_str());
}

void hiResForgetLog() {
	if (g_logged)
		g_logged->clear();
}

bool hiResTextEnabled() {
	Common::String v;
	bool b = true;
	return !hiResSetting("hires_text", v) || !HiResFontMap::parseBool(v, b) || b;
}

HiResOptions parseHiResOptions(HiResConfigGetFn get, void *ctx, Common::Array<Common::String> &warnings) {
	HiResOptions o;
	Common::String v;
	bool b;
	if (get("hires_text", v, ctx)) {
		if (HiResFontMap::parseBool(v, b))
			o.enabled = b;
		else
			bad(warnings, "hires_text", v, "true or false");
	}
	if (get("hires_text_font", v, ctx)) {
		static const char *const names[] = { "auto", "svf", "bitmap", "ttf" };
		bool found = false;
		for (int i = 0; i < 4 && !found; ++i)
			if (v.equalsIgnoreCase(names[i])) {
				o.font = (HiResFontKind)i;
				found = true;
			}
		if (!found)
			bad(warnings, "hires_text_font", v, "auto, svf, bitmap or ttf");
	}
	if (get("hires_text_map", v, ctx)) {
		o.map = v;
		o.mapSet = true;
	}
	if (get("hires_text_scale", v, ctx)) {
		v.trim();
		if (v.equalsIgnoreCase("auto"))
			o.scale = 0;
		else if (v == "1" || v == "2")
			o.scale = v[0] - '0';
		else
			bad(warnings, "hires_text_scale", v, "auto, 1 or 2");
	}
	if (get("hires_text_blend", v, ctx) && !HiResFontMap::parseBlend(v, o.blend))
		bad(warnings, "hires_text_blend", v, "auto, on or off");
	if (get("render_target", v, ctx) && !HiResFontMap::parseRenderTarget(v, o.target))
		bad(warnings, "render_target", v, "auto, clut8, rgb565, rgb555 or rgb888");
	if (get("hangul_break", v, ctx)) {
		if (v.equalsIgnoreCase("word") || v.equalsIgnoreCase("any")) {
			o.hangulBreak = v.equalsIgnoreCase("any") ? kHangulBreakAny : kHangulBreakWord;
			o.hangulBreakSet = true;
		} else
			bad(warnings, "hangul_break", v, "word or any");
	}
	if (get("hires_text_log", v, ctx)) {
		if (HiResFontMap::parseBool(v, b))
			o.log = b;
		else
			bad(warnings, "hires_text_log", v, "true or false");
	}
	if (get("hires_text_ttf_hinting", v, ctx)) {
		static const char *const names[] = { "auto", "normal", "light", "none" };
		static const HiResHinting values[] = { kHiResHintNormal, kHiResHintNormal, kHiResHintLight, kHiResHintNone };
		bool found = false;
		for (uint i = 0; i < 4 && !found; ++i)
			if (v.equalsIgnoreCase(names[i])) {
				o.ttfHinting = values[i];
				found = true;
			}
		if (!found)
			bad(warnings, "hires_text_ttf_hinting", v, "auto, normal, light or none");
	}
	if (get("hires_text_whole_kb", v, ctx)) {
		v.trim();
		char *end = nullptr;
		const long kb = strtol(v.c_str(), &end, 10);
		if (!v.empty() && end && !*end && kb >= 0 && kb <= 16384)	// SvfFace::kMaxWholeSize is 16 MB
			o.wholeKb = (int)kb;
		else
			bad(warnings, "hires_text_whole_kb", v, "a number of KB from 0 to 16384");
	}
	return o;
}

HiResOptions readHiResOptions(Common::Array<Common::String> &warnings) {
	hiResLogSettings();
	return parseHiResOptions(confManGet, nullptr, warnings);
}

const char *hiResFontKindName(HiResFontKind kind) {
	static const char *const names[] = { "auto", "svf", "bitmap", "ttf" };
	return names[kind];
}

const char *hiResFontKindMap(HiResFontKind kind) {
	switch (kind) {
	case kHiResFontSvf:
		return "HIRESVF.MAP";
	case kHiResFontBitmap:
		return "HIRESBIT.MAP";
	case kHiResFontTtf:
		return "HIRESTTF.MAP";
	default:
		return "";
	}
}

bool hiResFontKindBuilt(HiResFontKind kind) {
	return kind == kHiResFontSvf || kind == kHiResFontBitmap || (kind == kHiResFontTtf && hiResTtfBuilt());
}

static bool g_forceNoTtf = false;

bool hiResTtfBuilt() {
	return TtfLibrary::isBuilt() && !g_forceNoTtf;
}

void hiResForceNoTtf(bool force) {
	g_forceNoTtf = force;
}

bool hiResTtfDraws(HiResRenderTarget target, HiResBlend blend, bool textLayer) {
	return hiResTtfBuilt() && target != kHiResTargetClut8 && blend != kHiResBlendOff && !textLayer;
}

Common::Array<HiResFontKind> hiResFontOrder(HiResFontKind preferred) {
	Common::Array<HiResFontKind> order;
	const HiResFontKind all[] = { preferred, kHiResFontSvf, kHiResFontBitmap, kHiResFontTtf };
	for (int i = 0; i < 4; ++i) {
		bool seen = false;
		for (uint j = 0; j < order.size(); ++j)
			seen = seen || order[j] == all[i];
		if (all[i] != kHiResFontAuto && !seen && hiResFontKindBuilt(all[i]))
			order.push_back(all[i]);
	}
	return order;
}

HiResRenderTarget hiResTargetOf(const PixelFormat &f) {
	if (f.isCLUT8())
		return kHiResTargetClut8;
	if (f.bytesPerPixel == 2 && f.rBits() == 5 && f.gBits() == 6 && f.bBits() == 5)
		return kHiResTargetRgb565;
	if (f.bytesPerPixel == 2 && f.rBits() == 5 && f.gBits() == 5 && f.bBits() == 5)
		return kHiResTargetRgb555;	// RGB555, XRGB1555, RGBA5551: the sinks set an alpha bit opaque (bit 15 of XRGB1555, bit 0 of RGBA5551)
	if (f.bytesPerPixel == 4 && f.rBits() == 8 && f.gBits() == 8 && f.bBits() == 8)
		return kHiResTargetRgb888;
	return kHiResTargetAuto;
}

PixelFormat hiResTargetFormat(HiResRenderTarget target) {
	switch (target) {
	case kHiResTargetRgb565:
		return PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
	case kHiResTargetRgb555:
		return PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	case kHiResTargetRgb888:
		return PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0);
	default:
		return PixelFormat::createFormatCLUT8();
	}
}

bool hiResPickScreenFormat(HiResRenderTarget target, const Common::List<PixelFormat> &supported, PixelFormat &out) {
	if (target == kHiResTargetClut8 || target == kHiResTargetAuto)
		return false;
	const HiResRenderTarget order[] = { target, kHiResTargetRgb888, kHiResTargetRgb565, kHiResTargetRgb555 };
	for (uint i = 0; i < ARRAYSIZE(order); ++i) {
		if (i && order[i] == target)
			continue;
		for (Common::List<PixelFormat>::const_iterator it = supported.begin(); it != supported.end(); ++it)
			if (hiResTargetOf(*it) == order[i]) {
				out = *it;
				return true;
			}
	}
	return false;
}

uint32 hiResTargetsOffered(const Common::List<PixelFormat> &formats) {
	uint32 bits = 0;
	for (Common::List<PixelFormat>::const_iterator it = formats.begin(); it != formats.end(); ++it) {
		const HiResRenderTarget t = hiResTargetOf(*it);
		if (t != kHiResTargetAuto)
			bits |= 1u << t;
	}
	return bits;
}

HiResBlend resolveBlend(const HiResOptions &options, const HiResMap *map) {
	if (options.blend != kHiResBlendAuto)
		return options.blend;
	return map && map->blendSet ? map->blend : kHiResBlendAuto;
}

HiResRenderTarget resolveRenderTarget(const HiResOptions &options, const HiResMap *map, bool anyCoverage, uint32 offered,
                                      Common::String &note) {
	note.clear();
	HiResRenderTarget want = options.target;
	if (want == kHiResTargetAuto && map && map->targetSet)
		want = map->target;
	offered |= 1u << kHiResTargetClut8;
	// 32 bit first where offered (it keeps the VGA picture's palette exact); 16 and 15 bit are what DOS VBE offers.
	static const HiResRenderTarget kPreference[] = { kHiResTargetRgb888, kHiResTargetRgb565, kHiResTargetRgb555 };
	if (want == kHiResTargetAuto) {
		if (!anyCoverage || resolveBlend(options, map) == kHiResBlendOff)
			return kHiResTargetClut8;
		for (uint i = 0; i < ARRAYSIZE(kPreference); ++i)
			if (offered & (1u << kPreference[i]))
				return kPreference[i];
		return kHiResTargetClut8;
	}
	if (offered & (1u << want))
		return want;
	HiResRenderTarget got = kHiResTargetClut8;
	for (uint i = 0; i < ARRAYSIZE(kPreference); ++i)
		if (offered & (1u << kPreference[i])) {
			got = kPreference[i];
			break;
		}
	note = Common::String::format("render_target %s is not offered by this backend; using %s", HiResFontMap::targetName(want),
	                              HiResFontMap::targetName(got));
	return got;
}

TextCompose::Mode composeMode(HiResRenderTarget target, HiResBlend blend) {
	if (target == kHiResTargetClut8)
		return TextCompose::kStamp;
	return blend == kHiResBlendOff ? TextCompose::kThreshold : TextCompose::kBlend;
}

int resolveScale(const HiResOptions &options, const HiResMap *map, int gameWidth, int gameHeight) {
	if (options.scale)
		return options.scale;
	if (map && map->scaleSet && map->scale)
		return map->scale;
	return (gameWidth <= 320 && gameHeight <= 240) ? 2 : 1;
}

} // End of namespace Graphics
