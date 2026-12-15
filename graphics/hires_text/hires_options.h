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

#ifndef GRAPHICS_HIRES_TEXT_HIRES_OPTIONS_H
#define GRAPHICS_HIRES_TEXT_HIRES_OPTIONS_H

#include "common/array.h"
#include "common/list.h"
#include "common/str.h"

#include "graphics/hires_text/font_map.h"
#include "graphics/hires_text/text_compose.h"
#include "graphics/pixelformat.h"

namespace Graphics {

/** hires_text_font: which of a game's maps is used. */
enum HiResFontKind { kHiResFontAuto = 0, kHiResFontSvf, kHiResFontBitmap, kHiResFontTtf };

/**
 * The configuration keys of hi-res text read from P1 on (DESIGN section 7):
 * hires_text, hires_text_font, hires_text_map, hires_text_scale,
 * hires_text_blend, render_target, hangul_break, hires_text_log, hires_text_whole_kb.
 */
struct HiResOptions {
	HiResOptions();

	bool enabled;                  ///< hires_text (true)
	HiResFontKind font;            ///< hires_text_font (auto)
	Common::String map;            ///< hires_text_map; set and empty: no map
	bool mapSet;
	int scale;                     ///< hires_text_scale: 0 auto, 1, 2
	HiResBlend blend;              ///< hires_text_blend (auto)
	HiResRenderTarget target;      ///< render_target (auto)
	HangulBreak hangulBreak;       ///< hangul_break (word)
	bool hangulBreakSet;
	bool log;                      ///< hires_text_log (false)
	HiResHinting ttfHinting;       ///< hires_text_ttf_hinting (auto = normal): the hinting of a TrueType face with no [ttf] hinting=
	int wholeKb;                   ///< hires_text_whole_kb (256): a face file of at most this many KB is read whole, a larger one streamed
};

/**
 * One default of a hi-res text setting (owner 2026-12-05): a row of the defaults file (hires_defaults.h) or of the built-in
 * table. An empty platform, engine or game matches any; platform is an hiResPlatform() id ("dos", "linux", ...), engine an
 * engine id ("sci", "scumm", "agi"), game a game id or a target name.
 */
struct HiResDefaultRule {
	Common::String platform;
	Common::String engine;
	Common::String game;
	Common::String key;
	Common::String value;
	Common::String section;	///< where the row is from, for the log: "data:hires_text/defaults.ini [dos:scumm:loomtwn]" or "built-in [dos]" (not part of the match)
};
typedef Common::Array<HiResDefaultRule> HiResDefaultRules;

/**
 * The built-in rows, what the shipped defaults file says (dists/engine-data/hires_text/defaults.ini): {dos, render_target,
 * clut8} and {dos, hires_text_whole_kb, 64}. Used when that file cannot be read. No row for any other platform.
 */
const HiResDefaultRules &hiResBuiltinDefaults();
/**
 * Pure lookup of the default of @p key for (@p platform, @p engine, @p game) among @p rules: the matching row with the most
 * specific scope wins (game over engine over platform; a later row wins a tie). A row's game matches @p game or @p target
 * (the target name, the ConfMan domain). False with @p value untouched when no row matches (the key's own default stands).
 * Explicit user settings are not consulted here: hiResSetting() puts them above.
 */
bool hiResLookupDefault(const HiResDefaultRules &rules, const Common::String &platform, const Common::String &engine,
                        const Common::String &game, const Common::String &target, const char *key, Common::String &value);

/** hiResLookupDefault() that also says which row matched: @p row is its index in @p rules (-1 when none). */
bool hiResLookupDefaultRow(const HiResDefaultRules &rules, const Common::String &platform, const Common::String &engine,
                           const Common::String &game, const Common::String &target, const char *key, Common::String &value,
                           int &row);

/**
 * The platform id the defaults are looked up for: what hiResSetPlatform() set (the DOS backend sets "dos" in initBackend()),
 * else from the compiler: "dos", "windows", "macos", "ios", "android", "linux", "unix" or "other".
 */
const Common::String &hiResPlatform();
void hiResSetPlatform(const Common::String &platform);

/**
 * The value of a hi-res text setting: an explicit ConfMan value (transient, session, active game and application domains),
 * else the defaults table (hiResActiveDefaults(), looked up for hiResPlatform() and the active domain's engineid, gameid and
 * name), else a registered ConfMan default. False when none has it. @p isExplicit (optional): the value is an explicit one.
 */
bool hiResSetting(const char *key, Common::String &value, bool *isExplicit = nullptr);
/**
 * hiResSetting() that also says where the value is from in @p origin: "command line/--set", "session", "game section [NAME]",
 * "[scummvm]" (the application domain), "<file> [section]" or "built-in [section]" of the defaults row, or "registered
 * default". Empty when the key is not set (false is returned: the code's own default stands).
 */
bool hiResSettingOrigin(const char *key, Common::String &value, Common::String &origin);
/**
 * Logs, with debug() (the normal level, in SCUMMVM.LOG), every hi-res setting with its value and origin: "Hi-res text:
 * render_target=rgb555 (data:hires_text/defaults.ini [dos:scumm:loomtwn])". Once per game start: the same text is not
 * logged again until hiResForgetDefaults() (base/main.cpp runGame()) or a changed setting. Called by readHiResOptions() and
 * by the DOS backend's getSupportedFormats(), so it is there before the screen mode is chosen.
 */
void hiResLogSettings();
/** Makes the next hiResLogSettings() log again (hiResForgetDefaults() does it). */
void hiResForgetLog();
/** The lines hiResLogSettings() would log now (tests). */
Common::Array<Common::String> hiResSettingsReport();
/**
 * hires_text through hiResSetting() (explicit, defaults file, registered default): true unless it says false. What SCI and
 * AGI decide their text mode by before readHiResOptions() runs; a value that is not a boolean counts as true (the
 * readHiResOptions() warning names it).
 */
bool hiResTextEnabled();

/** One key lookup: true with @p value when @p key is set. */
typedef bool (*HiResConfigGetFn)(const char *key, Common::String &value, void *ctx);

/** Reads every key through @p get; a bad value is a warning in @p warnings and keeps the default. */
HiResOptions parseHiResOptions(HiResConfigGetFn get, void *ctx, Common::Array<Common::String> &warnings);
/** parseHiResOptions() over hiResSetting(): explicit settings, then the defaults file, then registered defaults. */
HiResOptions readHiResOptions(Common::Array<Common::String> &warnings);

const char *hiResFontKindName(HiResFontKind kind);
/** HIRESVF.MAP, HIRESBIT.MAP, HIRESTTF.MAP. */
const char *hiResFontKindMap(HiResFontKind kind);
/** Whether this build draws @p kind's faces (TrueType: hiResTtfBuilt()). */
bool hiResFontKindBuilt(HiResFontKind kind);
/**
 * Whether this build can draw TrueType/OpenType faces: false without USE_FREETYPE2; with it, true unless hiResForceNoTtf() forced it
 * false. The override can only force false (a forced true would claim TrueType where no face can be made).
 */
bool hiResTtfBuilt();
/** Test override of hiResTtfBuilt(): true makes it false; false gives the build's own answer back. Restore it in tearDown(). */
void hiResForceNoTtf(bool force);
/**
 * The one rule for where TrueType (8-bit coverage, anti-aliased only) can draw: the build has FreeType, the target is not clut8, the
 * blend is not off (O-13) and the text is not on the FM-Towns text layer (@p textLayer). The pick, SCI, SCUMM and AGI all call it.
 */
bool hiResTtfDraws(HiResRenderTarget target, HiResBlend blend, bool textLayer);
/** @p preferred first (unless auto), then SVF, bitmap, TrueType; kinds the build cannot draw left out. */
Common::Array<HiResFontKind> hiResFontOrder(HiResFontKind preferred);

/** Bit (1 << target) for clut8, rgb565, rgb555 and rgb888 when some format of @p formats is that target. */
uint32 hiResTargetsOffered(const Common::List<PixelFormat> &formats);
/** clut8 for CLUT8, rgb565 for 2 bytes 5-6-5, rgb555 for 2 bytes 5-5-5 (with or without the alpha bit), rgb888 for 4 bytes
 *  8-8-8; auto for anything else. */
HiResRenderTarget hiResTargetOf(const PixelFormat &format);

/**
 * The screen format the SCI driver asks initGraphics() for, from the backend's @p supported list: the first supported
 * format (in the backend's order) of @p target; when the backend has none, the first of the other RGB targets in the order
 * rgb888, rgb565, rgb555. False (and the driver asks for no format: CLUT8) for clut8/auto or when no RGB format is supported.
 * The driver hands initGraphics exactly this one format: initGraphics() takes the first BACKEND format its list has, so a
 * list with several targets would give the backend's favourite, not the wanted target.
 */
bool hiResPickScreenFormat(HiResRenderTarget target, const Common::List<PixelFormat> &supported, PixelFormat &out);

/** The pixel format a screen of @p target has: CLUT8, RGB565, RGB555 (no alpha bit), XRGB8888; CLUT8 for auto. */
PixelFormat hiResTargetFormat(HiResRenderTarget target);

/**
 * The screen hi-res text draws on: render_target unless auto, else the map's
 * target unless auto, else rgb (rgb888, then rgb565, then rgb555) when a face has
 * coverage, blending is not off and the backend offers it, else clut8. 15 and
 * 16 bit are required to work and are chosen where 32 bit is not offered (DOS
 * VBE, backends without it); they are not preferred over 32 bit, because they
 * halve the levels of the whole VGA picture. A wanted target the backend does
 * not offer falls back the same way, ending in clut8, with a note.
 * @p offered: hiResTargetsOffered() bits.
 */
HiResRenderTarget resolveRenderTarget(const HiResOptions &options, const HiResMap *map, bool anyCoverage, uint32 offered,
                                      Common::String &note);
/** hires_text_blend unless auto, else the map's blend. */
HiResBlend resolveBlend(const HiResOptions &options, const HiResMap *map);
/** kStamp on clut8; kThreshold with blend off; kBlend otherwise. */
TextCompose::Mode composeMode(HiResRenderTarget target, HiResBlend blend);
/** hires_text_scale unless auto, else the map's scale unless auto, else 2 up to 320x240 and 1 above. */
int resolveScale(const HiResOptions &options, const HiResMap *map, int gameWidth, int gameHeight);

} // End of namespace Graphics

#endif
