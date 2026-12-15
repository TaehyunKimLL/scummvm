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

#include <cxxtest/TestSuite.h>

#include "common/config-manager.h"
#include "common/file.h"
#include "common/fs.h"

#include "graphics/hires_text/hires_defaults.h"
#include "graphics/hires_text/hires_files.h"
#include "graphics/hires_text/hires_options.h"

#include "test/graphics/hires_support.h"
#include "test/system/null_osystem.h"

// The hi-res text defaults file (docs/korean/plans/P9-defaults-file.md): parser, loader, and the ConfMan path.
class HiResTextHiResDefaultsTestSuite : public CxxTest::TestSuite {
	// test/graphics/<this file> -> the source tree
	static Common::Path tree() {
		return Common::Path(__FILE__, '/').getParent().getParent().getParent();
	}

	static bool parse(const Common::String &text, Graphics::HiResDefaultRules &rows, Common::Array<Common::String> &w) {
		return Graphics::hiResParseDefaults(text.c_str(), text.size(), "T.INI", rows, w);
	}

	static Common::String rowText(const Graphics::HiResDefaultRule &r) {
		return r.platform + "|" + r.engine + "|" + r.game + "|" + r.key + "|" + r.value;
	}

	static bool sameRows(const Graphics::HiResDefaultRules &a, const Graphics::HiResDefaultRules &b) {
		if (a.size() != b.size())
			return false;
		for (uint i = 0; i < a.size(); ++i)
			if (rowText(a[i]) != rowText(b[i]))
				return false;
		return true;
	}

	// The active-table state of one test: platform, table and the keys it sets are put back at its end.
	struct Scope {
		Common::String saved;
		Scope() : saved(Graphics::hiResPlatform()) {
			Common::install_null_g_system();
			Graphics::hiResForgetDefaults();
		}
		~Scope() {
			static const char *const keys[] = { "hires_text_defaults", "extrapath", "engineid", "gameid", "render_target",
			                                    "hires_text_font", "hires_text_whole_kb", "path" };
			for (uint i = 0; i < ARRAYSIZE(keys); ++i) {
				ConfMan.removeKey(keys[i], Common::ConfigManager::kTransientDomain);
				ConfMan.removeKey(keys[i], Common::ConfigManager::kApplicationDomain);
			}
			ConfMan.setActiveDomain("");
			static const char *const domains[] = { "dftest", "dfg1", "dfg2", "dfa" };
			for (uint i = 0; i < ARRAYSIZE(domains); ++i)
				if (ConfMan.hasGameDomain(domains[i]))
					ConfMan.removeGameDomain(domains[i]);
			Graphics::hiResSetPlatform(saved);
			Graphics::hiResOverrideDefaults(nullptr);
			Common::uninstall_null_g_system();
		}
	};

public:
	// Every section form; '*' and empty fields; case of sections and keys; values kept as written (trimmed).
	void test_parseGrammarForms() {
		Graphics::HiResDefaultRules rows;
		Common::Array<Common::String> w;
		TS_ASSERT(parse("[dos]\nrender_target=clut8\n"
		                "[DOS:SCI]\nHIRES_TEXT_FONT = Bitmap \n"
		                "[dos:sci:KQ1KO]\nrender_target = rgb565\n"
		                "[*:scumm]\nhangul_break=any\n"
		                "[*:*:lb2ko]\nhires_text_whole_kb=0\n"
		                "[]\nhires_text_log=true\n"
		                "[ : agi ]\nhires_text_scale=1\n"
		                "[*]\nhires_text_map=\n", rows, w));
		TS_ASSERT(w.empty());
		TS_ASSERT_EQUALS(rows.size(), 8u);
		if (rows.size() == 8) {
			TS_ASSERT_EQUALS(rowText(rows[0]), "dos|||render_target|clut8");
			TS_ASSERT_EQUALS(rowText(rows[1]), "dos|sci||hires_text_font|Bitmap");
			TS_ASSERT_EQUALS(rowText(rows[2]), "dos|sci|kq1ko|render_target|rgb565");
			TS_ASSERT_EQUALS(rowText(rows[3]), "|scumm||hangul_break|any");
			TS_ASSERT_EQUALS(rowText(rows[4]), "||lb2ko|hires_text_whole_kb|0");
			TS_ASSERT_EQUALS(rowText(rows[5]), "|||hires_text_log|true");
			TS_ASSERT_EQUALS(rowText(rows[6]), "|agi||hires_text_scale|1");
			TS_ASSERT_EQUALS(rowText(rows[7]), "|||hires_text_map|");	// set and empty: no map
		}
	}

	// Comment lines, comments after a blank, a ';' inside a value, a UTF-8 BOM and CR LF lines.
	void test_parseCommentsBomCrlf() {
		Graphics::HiResDefaultRules rows;
		Common::Array<Common::String> w;
		TS_ASSERT(parse("\xEF\xBB\xBF; first line\r\n# another\r\n[dos] ; the platform\r\n"
		                "render_target = clut8 ; why\r\n  ;indented comment\r\nhires_text_map = a;b.map\r\n\r\n", rows, w));
		TS_ASSERT(w.empty());
		TS_ASSERT_EQUALS(rows.size(), 2u);
		if (rows.size() == 2) {
			TS_ASSERT_EQUALS(rowText(rows[0]), "dos|||render_target|clut8");
			TS_ASSERT_EQUALS(rowText(rows[1]), "dos|||hires_text_map|a;b.map");
		}
		// A BOM alone, an empty file, comments only: valid, no rows, no warning.
		const char *const empties[] = { "", "\xEF\xBB\xBF", "; nothing\n\n# here\r\n" };
		for (uint i = 0; i < ARRAYSIZE(empties); ++i) {
			w.clear();
			TS_ASSERT(parse(empties[i], rows, w));
			TS_ASSERT(rows.empty());
			TS_ASSERT(w.empty());
		}
	}

	// Each kind of bad line is one warning naming file:line; the good rows stay.
	void test_parseBadLinesWarnWithFileAndLine() {
		Graphics::HiResDefaultRules rows;
		Common::Array<Common::String> w;
		TS_ASSERT(parse("render_target=rgb565\n"            // 1: before the first section
		                "[dos]\n"                           // 2
		                "render_target=clut8\n"             // 3: good
		                "colour=blue\n"                     // 4: unknown key
		                "render_target=truecolour\n"        // 5: bad value
		                "hires_text_whole_kb=99999\n"       // 6: bad value
		                "just words\n"                      // 7: no '='
		                "[dos:sci:kq1:extra]\n"             // 8: four fields
		                "render_target=rgb565\n"            // 9: skipped with its section
		                "[dos:sci\n"                        // 10: no ']'
		                "[dos:s ci]\n"                      // 11: a blank in a field
		                "[dso]\n"                           // 12: unknown platform: kept, warned
		                "render_target=rgb565\n"            // 13: good (matches nothing)
		                "[*:sci]\n"                         // 14
		                "=clut8\n", rows, w));              // 15: empty key
		TS_ASSERT_EQUALS(rows.size(), 2u);
		if (rows.size() == 2) {
			TS_ASSERT_EQUALS(rowText(rows[0]), "dos|||render_target|clut8");
			TS_ASSERT_EQUALS(rowText(rows[1]), "dso|||render_target|rgb565");
		}
		const char *const want[] = { "T.INI:1: ", "T.INI:4: unknown key 'colour'", "T.INI:5: render_target 'truecolour' is not",
		                             "T.INI:6: hires_text_whole_kb '99999' is not", "T.INI:7: ", "T.INI:8: bad section",
		                             "T.INI:10: bad section", "T.INI:11: bad section", "T.INI:12: unknown platform 'dso'",
		                             "T.INI:15: unknown key ''" };
		TS_ASSERT_EQUALS(w.size(), ARRAYSIZE(want));
		for (uint i = 0; i < w.size() && i < ARRAYSIZE(want); ++i)
			TS_ASSERT(w[i].hasPrefix(want[i]));
	}

	// Invalid files: every line bad, a NUL byte, too large. Nothing is returned for them.
	void test_parseInvalidFiles() {
		Graphics::HiResDefaultRules rows;
		Common::Array<Common::String> w;
		TS_ASSERT(!parse("render_target=rgb565\n[dos]\ncolour=blue\n", rows, w));
		TS_ASSERT(rows.empty());
		TS_ASSERT_EQUALS(w.size(), 3u);
		TS_ASSERT(w.back().contains("no valid line"));
		w.clear();
		TS_ASSERT(!parse("[dos:sci\n", rows, w));		// a bad section is a bad line: alone, the file is invalid
		TS_ASSERT(!parse("[dos:sci\nrender_target=clut8\n", rows, w));	// ... and its lines are not rows
		TS_ASSERT(rows.empty());
		w.clear();
		const char nul[] = "[dos]\nrender_target=clut8\n\0\n";
		TS_ASSERT(!Graphics::hiResParseDefaults(nul, sizeof(nul) - 1, "T.INI", rows, w));
		TS_ASSERT(rows.empty());
		TS_ASSERT_EQUALS(w.size(), 1u);
		w.clear();
		Common::String big("[dos]\nrender_target=clut8\n");
		while (big.size() <= Graphics::kHiResDefaultsMaxSize)
			big += "; padding padding padding padding padding padding padding padding\n";
		TS_ASSERT(!parse(big, rows, w));
		TS_ASSERT(rows.empty());
		TS_ASSERT_EQUALS(w.size(), 1u);
		// Exactly at the limit is still read.
		Common::String edge("[dos]\nrender_target=clut8\n");
		while (edge.size() < Graphics::kHiResDefaultsMaxSize)
			edge += ";";
		w.clear();
		TS_ASSERT(parse(edge, rows, w));
		TS_ASSERT_EQUALS(rows.size(), 1u);
	}

	// The keys a file may give are exactly the settings parseHiResOptions() reads.
	void test_allowedKeys() {
		const char *const keys[] = { "render_target", "hires_text", "hires_text_font", "hires_text_map", "hires_text_scale",
		                             "hires_text_blend", "hires_text_whole_kb", "hires_text_log", "HANGUL_BREAK", "hires_text_ttf_hinting" };
		for (uint i = 0; i < ARRAYSIZE(keys); ++i)
			TS_ASSERT(Graphics::hiResIsDefaultsKey(keys[i]));
		TS_ASSERT(!Graphics::hiResIsDefaultsKey("hires_text_defaults"));
		TS_ASSERT(!Graphics::hiResIsDefaultsKey("extrapath"));
		TS_ASSERT(!Graphics::hiResIsDefaultsKey(""));
		TS_ASSERT(Graphics::hiResIsPlatformId("DOS"));
		TS_ASSERT(Graphics::hiResIsPlatformId("linux"));
		TS_ASSERT(!Graphics::hiResIsPlatformId("sdl"));
		// The compiled platform id is one of them (a host build is never "dos" unless told).
		TS_ASSERT(Graphics::hiResIsPlatformId(Graphics::hiResPlatform()));
	}

	// The loader: found and valid -> its rows; missing, unopenable or invalid -> the built-in table and a warning;
	// no file named -> the built-in table, silently; a relative name is in the game folder.
	void test_loaderFallbacks() {
		HiResTest::MemoryFiles files;
		files.addText("data/hires_text/defaults.ini", "[*:sci]\nhires_text_font=bitmap\n");
		files.addText("data/hires_text/bad.ini", "colour=blue\n");
		files.addText("game/mine.ini", "[dos:agi]\nhires_text_whole_kb=0\n");
		Graphics::HiResDefaultRules rows;
		Common::Array<Common::String> w;
		TS_ASSERT(Graphics::hiResLoadDefaults(files, Graphics::kHiResDefaultsFile, Common::Path("game"), rows, w));
		TS_ASSERT(w.empty());
		TS_ASSERT_EQUALS(rows.size(), 1u);
		TS_ASSERT(Graphics::hiResLoadDefaults(files, "mine.ini", Common::Path("game"), rows, w));
		TS_ASSERT_EQUALS(rows.size(), 1u);
		TS_ASSERT(rows.size() == 1 && rowText(rows[0]) == "dos|agi||hires_text_whole_kb|0");

		TS_ASSERT(!Graphics::hiResLoadDefaults(files, "data:hires_text/gone.ini", Common::Path("game"), rows, w));
		TS_ASSERT(sameRows(rows, Graphics::hiResBuiltinDefaults()));
		TS_ASSERT_EQUALS(w.size(), 1u);
		TS_ASSERT(w.size() == 1 && w[0].contains("not found; using the built-in defaults"));

		w.clear();
		TS_ASSERT(!Graphics::hiResLoadDefaults(files, "data:hires_text/bad.ini", Common::Path("game"), rows, w));
		TS_ASSERT(sameRows(rows, Graphics::hiResBuiltinDefaults()));
		TS_ASSERT(!w.empty() && w.back().contains("is not valid; using the built-in defaults"));
		TS_ASSERT(!w.empty() && w[0].hasPrefix("data:hires_text/bad.ini:1: "));

		w.clear();
		TS_ASSERT(Graphics::hiResLoadDefaults(files, "", Common::Path("game"), rows, w));
		TS_ASSERT(sameRows(rows, Graphics::hiResBuiltinDefaults()));
		TS_ASSERT(w.empty());
	}

	// The shipped file says exactly what the built-in table says (today's behaviour), and loads without a warning.
	void test_shippedFileIsTheBuiltinTable() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		Graphics::HiResDiskFiles files;
		files.addDataRoot(tree().join("dists/engine-data"));
		Graphics::HiResDefaultRules rows;
		Common::Array<Common::String> w;
		TS_ASSERT(Graphics::hiResLoadDefaults(files, Graphics::kHiResDefaultsFile, Common::Path(), rows, w));
		TS_ASSERT(w.empty());
		TS_ASSERT(sameRows(rows, Graphics::hiResBuiltinDefaults()));
#endif
	}

	// The FM-TOWNS Loom pack (target loomtwn, game id loom) gets rgb555 from the shipped file; the DOS VGA Loom (target loom,
	// same game id) and every other SCUMM target stay on clut8.
	void test_shippedFileTownsLoomRgb555() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		Graphics::HiResDiskFiles files;
		files.addDataRoot(tree().join("dists/engine-data"));
		Graphics::HiResDefaultRules rows;
		Common::Array<Common::String> w;
		TS_ASSERT(Graphics::hiResLoadDefaults(files, Graphics::kHiResDefaultsFile, Common::Path(), rows, w));
		TS_ASSERT(w.empty());
		Common::String v;
		TS_ASSERT(Graphics::hiResLookupDefault(rows, "dos", "scumm", "loom", "loomtwn", "render_target", v));
		TS_ASSERT_EQUALS(v, "rgb555");
		TS_ASSERT(Graphics::hiResLookupDefault(rows, "dos", "scumm", "loom", "loom", "render_target", v));
		TS_ASSERT_EQUALS(v, "clut8");
		TS_ASSERT(Graphics::hiResLookupDefault(rows, "dos", "scumm", "monkey2", "mi2ko", "render_target", v));
		TS_ASSERT_EQUALS(v, "clut8");
		TS_ASSERT(Graphics::hiResLookupDefault(rows, "dos", "sci", "kq1sci", "kq1ko", "render_target", v));
		TS_ASSERT_EQUALS(v, "clut8");
		// Another platform, or another engine of that target name: no rgb555.
		TS_ASSERT(!Graphics::hiResLookupDefault(rows, "linux", "scumm", "loom", "loomtwn", "render_target", v));
		TS_ASSERT(Graphics::hiResLookupDefault(rows, "dos", "sci", "loom", "loomtwn", "render_target", v));
		TS_ASSERT_EQUALS(v, "clut8");
#endif
	}

	// The origin of each value: command line/--set, session, game section, [scummvm], the file's section, a built-in row, a
	// registered default; and the report lines. The report is logged once per game start.
	void test_settingOrigins() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		Graphics::HiResDiskFiles files;
		files.addDataRoot(tree().join("dists/engine-data"));
		Graphics::hiResSetPlatform("dos");
		ConfMan.set("extrapath", tree().join("dists/engine-data").toString(), Common::ConfigManager::kTransientDomain);
		ConfMan.addGameDomain("dftest");
		ConfMan.setActiveDomain("dftest");
		ConfMan.set("engineid", "scumm", Common::ConfigManager::kTransientDomain);
		ConfMan.set("gameid", "loom", Common::ConfigManager::kTransientDomain);
		Common::String v, o;

		// The shipped file's section (target dftest: the DOS section), then a Towns Loom target.
		TS_ASSERT(Graphics::hiResSettingOrigin("render_target", v, o));
		TS_ASSERT_EQUALS(v, "clut8");
		TS_ASSERT_EQUALS(o, "data:hires_text/defaults.ini [dos]");
		ConfMan.addGameDomain("loomtwn");
		ConfMan.setActiveDomain("loomtwn");
		TS_ASSERT(Graphics::hiResSettingOrigin("render_target", v, o));
		TS_ASSERT_EQUALS(v, "rgb555");
		TS_ASSERT_EQUALS(o, "data:hires_text/defaults.ini [dos:scumm:loomtwn]");
		ConfMan.removeGameDomain("loomtwn");
		ConfMan.setActiveDomain("dftest");

		// Not set anywhere, and a registered default.
		TS_ASSERT(!Graphics::hiResSettingOrigin("hires_text_font", v, o));
		TS_ASSERT(o.empty());
		ConfMan.registerDefault("hires_text_scale", "2");
		TS_ASSERT(Graphics::hiResSettingOrigin("hires_text_scale", v, o));
		TS_ASSERT_EQUALS(v, "2");
		TS_ASSERT_EQUALS(o, "registered default");
		ConfMan.registerDefault("hires_text_scale", "auto");	// registerDefault cannot be undone

		// Explicit values, most specific domain first: [scummvm], game section, command line.
		ConfMan.set("render_target", "rgb565", Common::ConfigManager::kApplicationDomain);
		TS_ASSERT(Graphics::hiResSettingOrigin("render_target", v, o));
		TS_ASSERT_EQUALS(v, "rgb565");
		TS_ASSERT_EQUALS(o, "[scummvm]");
		ConfMan.set("render_target", "rgb555", "dftest");
		TS_ASSERT(Graphics::hiResSettingOrigin("render_target", v, o));
		TS_ASSERT_EQUALS(v, "rgb555");
		TS_ASSERT_EQUALS(o, "game section [dftest]");
		ConfMan.set("render_target", "rgb888", Common::ConfigManager::kTransientDomain);
		TS_ASSERT(Graphics::hiResSettingOrigin("render_target", v, o));
		TS_ASSERT_EQUALS(v, "rgb888");
		TS_ASSERT_EQUALS(o, "command line/--set");
		bool isExplicit = false;
		TS_ASSERT(Graphics::hiResSetting("render_target", v, &isExplicit) && isExplicit);
		ConfMan.removeKey("render_target", Common::ConfigManager::kTransientDomain);

		// The built-in rows (the file cannot be read): their section says so.
		ConfMan.set("hires_text_defaults", "data:hires_text/nothere.ini", Common::ConfigManager::kTransientDomain);
		ConfMan.removeKey("render_target", "dftest");
		ConfMan.removeKey("render_target", Common::ConfigManager::kApplicationDomain);
		TS_ASSERT(Graphics::hiResSettingOrigin("render_target", v, o));
		TS_ASSERT_EQUALS(o, "built-in [dos]");
		ConfMan.setActiveDomain("");
		ConfMan.removeKey("hires_text_defaults", Common::ConfigManager::kTransientDomain);
		Graphics::hiResForgetDefaults();

		// The report names every key once, with value and origin, or "not set".
		ConfMan.setActiveDomain("dftest");
		Common::Array<Common::String> rep = Graphics::hiResSettingsReport();
		TS_ASSERT_EQUALS(rep.size(), 9u);
		bool found = false, unset = false;
		for (uint i = 0; i < rep.size(); ++i) {
			found = found || rep[i] == "Hi-res text: render_target=clut8 (data:hires_text/defaults.ini [dos])";
			unset = unset || rep[i] == "Hi-res text: hires_text_font not set (code default)";
		}
		TS_ASSERT(found);
		TS_ASSERT(unset);
		Graphics::hiResLogSettings();	// logs; a second call with the same settings logs nothing (not asserted: debug())
		Graphics::hiResLogSettings();
#endif
	}

	// The real path: the active table read from the file through ConfMan (extrapath, hires_text_defaults, engineid,
	// gameid), and explicit settings above it in every domain.
	void test_activeDefaultsThroughConfMan() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		Common::Array<Common::String> w;
		Graphics::hiResSetPlatform("dos");
		ConfMan.set("extrapath", tree().join("dists/engine-data").toString(), Common::ConfigManager::kTransientDomain);
		TS_ASSERT(sameRows(Graphics::hiResActiveDefaults(), Graphics::hiResBuiltinDefaults()));	// the shipped file
		Graphics::HiResOptions o = Graphics::readHiResOptions(w);
		TS_ASSERT_EQUALS(o.target, Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(o.wholeKb, 64);
		TS_ASSERT_EQUALS(o.font, Graphics::kHiResFontAuto);

		// Another file, named by hires_text_defaults: a game row and an engine row.
		ConfMan.set("hires_text_defaults", tree().join("test/graphics/hires_defaults/gamerow.ini").toString(),
		            Common::ConfigManager::kApplicationDomain);
		ConfMan.set("engineid", "sci", Common::ConfigManager::kTransientDomain);
		ConfMan.set("gameid", "kq1sci", Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(Graphics::hiResActiveDefaults().size(), 4u);	// read again: hires_text_defaults changed
		o = Graphics::readHiResOptions(w);
		TS_ASSERT_EQUALS(o.target, Graphics::kHiResTargetRgb565);
		TS_ASSERT_EQUALS(o.font, Graphics::kHiResFontBitmap);
		TS_ASSERT_EQUALS(o.wholeKb, 64);
		ConfMan.set("gameid", "lsl1sci", Common::ConfigManager::kTransientDomain);
		o = Graphics::readHiResOptions(w);
		TS_ASSERT_EQUALS(o.target, Graphics::kHiResTargetClut8);		// only that game
		TS_ASSERT_EQUALS(o.font, Graphics::kHiResFontBitmap);		// every SCI game
		Graphics::hiResSetPlatform("linux");
		o = Graphics::readHiResOptions(w);
		TS_ASSERT_EQUALS(o.target, Graphics::kHiResTargetAuto);		// [dos] rows do not hold on Linux
		TS_ASSERT_EQUALS(o.wholeKb, 256);
		TS_ASSERT_EQUALS(o.font, Graphics::kHiResFontBitmap);		// [*:sci] does
		Graphics::hiResSetPlatform("dos");
		ConfMan.set("gameid", "kq1sci", Common::ConfigManager::kTransientDomain);

		// Precedence through the real ConfMan: registered default < file < application < game domain < transient.
		ConfMan.registerDefault("hires_text_scale", "2");
		ConfMan.registerDefault("render_target", "rgb555");
		o = Graphics::readHiResOptions(w);
		TS_ASSERT_EQUALS(o.scale, 2);								// registered, no row: read
		TS_ASSERT_EQUALS(o.target, Graphics::kHiResTargetRgb565);	// the file row beats the registered default
		ConfMan.set("render_target", "auto", Common::ConfigManager::kApplicationDomain);
		TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).target, Graphics::kHiResTargetAuto);
		ConfMan.addGameDomain("dftest");
		ConfMan.setActiveDomain("dftest");
		ConfMan.set("render_target", "rgb888", "dftest");
		TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).target, Graphics::kHiResTargetRgb888);
		ConfMan.set("render_target", "clut8", Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).target, Graphics::kHiResTargetClut8);
		bool isExplicit = false;
		Common::String v;
		TS_ASSERT(Graphics::hiResSetting("render_target", v, &isExplicit));
		TS_ASSERT(isExplicit);
		ConfMan.removeKey("render_target", Common::ConfigManager::kTransientDomain);
		ConfMan.removeKey("render_target", "dftest");
		ConfMan.removeKey("render_target", Common::ConfigManager::kApplicationDomain);
		TS_ASSERT(Graphics::hiResSetting("render_target", v, &isExplicit));
		TS_ASSERT(!isExplicit);
		TS_ASSERT_EQUALS(v, "rgb565");
		// The game row also matches the target name (the active domain) with no game id.
		ConfMan.removeKey("gameid", Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).target, Graphics::kHiResTargetClut8);
		ConfMan.removeGameDomain("dftest");
		ConfMan.addGameDomain("kq1sci");
		ConfMan.setActiveDomain("kq1sci");
		TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).target, Graphics::kHiResTargetRgb565);
		ConfMan.setActiveDomain("");
		ConfMan.removeGameDomain("kq1sci");
		TS_ASSERT(w.empty());
		ConfMan.registerDefault("hires_text_scale", "auto");	// registerDefault cannot be undone
		ConfMan.registerDefault("render_target", "auto");
#endif
	}

	// A missing or broken file never stops anything: the built-in table holds (DOS: clut8, 64 KB).
	void test_activeDefaultsFallBack() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		Common::Array<Common::String> w;
		Graphics::hiResSetPlatform("dos");
		const char *const refs[] = { "/nonexistent-hires-defaults/x.ini", "data:hires_text/none.ini" };
		for (uint i = 0; i < ARRAYSIZE(refs); ++i) {
			ConfMan.set("hires_text_defaults", refs[i], Common::ConfigManager::kTransientDomain);
			TS_ASSERT(sameRows(Graphics::hiResActiveDefaults(), Graphics::hiResBuiltinDefaults()));
			const Graphics::HiResOptions o = Graphics::readHiResOptions(w);
			TS_ASSERT_EQUALS(o.target, Graphics::kHiResTargetClut8);
			TS_ASSERT_EQUALS(o.wholeKb, 64);
		}
		ConfMan.set("hires_text_defaults", tree().join("test/graphics/hires_defaults/broken.ini").toString(),
		            Common::ConfigManager::kTransientDomain);
		TS_ASSERT(sameRows(Graphics::hiResActiveDefaults(), Graphics::hiResBuiltinDefaults()));
		TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).target, Graphics::kHiResTargetClut8);
		// hires_text_defaults set and empty: no file, the built-in table.
		ConfMan.set("hires_text_defaults", "", Common::ConfigManager::kTransientDomain);
		TS_ASSERT(sameRows(Graphics::hiResActiveDefaults(), Graphics::hiResBuiltinDefaults()));
		TS_ASSERT(w.empty());
#endif
	}

	// The table is read once per state: the same domain and settings give the same table without reading again.
	void test_activeDefaultsCached() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		ConfMan.set("extrapath", tree().join("dists/engine-data").toString(), Common::ConfigManager::kTransientDomain);
		const Graphics::HiResDefaultRules *a = &Graphics::hiResActiveDefaults();
		const Graphics::HiResDefaultRules *b = &Graphics::hiResActiveDefaults();
		TS_ASSERT_EQUALS(a, b);
		TS_ASSERT(sameRows(*a, Graphics::hiResBuiltinDefaults()));
		ConfMan.set("hires_text_defaults", tree().join("test/graphics/hires_defaults/gamerow.ini").toString(),
		            Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(Graphics::hiResActiveDefaults().size(), 4u);
		ConfMan.removeKey("hires_text_defaults", Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(Graphics::hiResActiveDefaults().size(), 3u);
		// A test table wins over any file until it is taken away.
		const Graphics::HiResDefaultRules none;
		Graphics::hiResOverrideDefaults(&none);
		TS_ASSERT(Graphics::hiResActiveDefaults().empty());
		Graphics::hiResOverrideDefaults(nullptr);
		TS_ASSERT_EQUALS(Graphics::hiResActiveDefaults().size(), 3u);
#endif
	}
	static Graphics::HiResFontKind fontNow() {
		Common::Array<Common::String> w;
		const Graphics::HiResOptions o = Graphics::readHiResOptions(w);
		TS_ASSERT(w.empty());
		return o.font;
	}

	// The table follows extrapath: two data folders with different defaults files (same domain).
	void test_activeDefaultsFollowExtrapath() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		ConfMan.set("engineid", "sci", Common::ConfigManager::kTransientDomain);
		const Common::Path dir = tree().join("test/graphics/hires_defaults");
		ConfMan.set("extrapath", dir.join("e1").toString(), Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(fontNow(), Graphics::kHiResFontBitmap);
		ConfMan.set("extrapath", dir.join("e2").toString(), Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(fontNow(), Graphics::kHiResFontTtf);
		ConfMan.set("extrapath", dir.join("e1").toString(), Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(fontNow(), Graphics::kHiResFontBitmap);
#endif
	}

	// The table follows the active domain when only the domains' own extrapaths differ (a command-line extrapath hides them
	// from ConfMan.get(), not from the data folders searched).
	void test_activeDefaultsFollowTheDomainsExtrapath() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		const Common::Path dir = tree().join("test/graphics/hires_defaults");
		ConfMan.set("extrapath", dir.toString(), Common::ConfigManager::kTransientDomain);	// no hires_text/ there
		ConfMan.addGameDomain("dfg1");
		ConfMan.set("engineid", "sci", "dfg1");
		ConfMan.set("extrapath", dir.join("e1").toString(), "dfg1");
		ConfMan.addGameDomain("dfg2");
		ConfMan.set("engineid", "sci", "dfg2");
		ConfMan.set("extrapath", dir.join("e2").toString(), "dfg2");
		ConfMan.setActiveDomain("dfg1");
		TS_ASSERT_EQUALS(fontNow(), Graphics::kHiResFontBitmap);
		ConfMan.setActiveDomain("dfg2");
		TS_ASSERT_EQUALS(fontNow(), Graphics::kHiResFontTtf);
#endif
	}

	// The table follows the active domain: one relative hires_text_defaults in [scummvm], each game's own folder ("path")
	// holding a different file.
	void test_activeDefaultsFollowTheDomainAndItsPath() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		const Common::Path dir = tree().join("test/graphics/hires_defaults");
		ConfMan.set("hires_text_defaults", "hires_text/defaults.ini", Common::ConfigManager::kApplicationDomain);
		ConfMan.addGameDomain("dfg1");
		ConfMan.set("engineid", "sci", "dfg1");
		ConfMan.set("path", dir.join("e1").toString(), "dfg1");
		ConfMan.addGameDomain("dfg2");
		ConfMan.set("engineid", "sci", "dfg2");
		ConfMan.set("path", dir.join("e2").toString(), "dfg2");
		ConfMan.setActiveDomain("dfg1");
		TS_ASSERT_EQUALS(fontNow(), Graphics::kHiResFontBitmap);
		ConfMan.setActiveDomain("dfg2");
		TS_ASSERT_EQUALS(fontNow(), Graphics::kHiResFontTtf);
		ConfMan.setActiveDomain("dfg1");
		TS_ASSERT_EQUALS(fontNow(), Graphics::kHiResFontBitmap);
		// Only the game folder of the same domain changes: the relative file is read from the new folder.
		ConfMan.set("path", dir.join("e2").toString(), "dfg1");
		TS_ASSERT_EQUALS(fontNow(), Graphics::kHiResFontTtf);
#endif
	}

	// Start target A, back to the launcher, the file edited, A again: the same state, so only hiResForgetDefaults() (what
	// base/main.cpp runGame() calls for every game started) reads the edited file.
	void test_forgetReadsAnEditedFile() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		const Common::Path file("test/hires-defaults-edit.ini", '/');
		Graphics::hiResSetPlatform("dos");
		ConfMan.set("hires_text_defaults", file.toString('/'), Common::ConfigManager::kApplicationDomain);
		ConfMan.addGameDomain("dfa");
		ConfMan.set("engineid", "sci", "dfa");
		Common::Array<Common::String> w;
		const char *const values[] = { "rgb555", "rgb565" };
		for (uint i = 0; i < 2; ++i) {
			Common::DumpFile out;
			TS_ASSERT(out.open(file, true));
			out.writeString(Common::String::format("[dos:sci]\nrender_target = %s\n", values[i]));
			out.finalize();
			out.close();
			if (i) {
				ConfMan.setActiveDomain("dfa");
				TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).target, Graphics::kHiResTargetRgb555);	// cached: same state
				Graphics::hiResForgetDefaults();	// a game starts
			}
			ConfMan.setActiveDomain("dfa");
			TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).target, i ? Graphics::kHiResTargetRgb565 : Graphics::kHiResTargetRgb555);
			ConfMan.setActiveDomain("");	// back to the launcher
		}
		TS_ASSERT(w.empty());
#endif
	}

	// A warning of the file is given once per run: reading the same file again (another game start) repeats none.
	void test_warningsOncePerRun() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		Graphics::hiResSetPlatform("dos");
		ConfMan.set("hires_text_defaults", tree().join("test/graphics/hires_defaults/warnonce.ini").toString(),
		            Common::ConfigManager::kTransientDomain);
		const uint before = Graphics::hiResDefaultsWarningCount();
		TS_ASSERT_EQUALS(Graphics::hiResActiveDefaults().size(), 1u);
		const uint once = Graphics::hiResDefaultsWarningCount();
		TS_ASSERT(once == before + 1 || once == before);	// 0 when an earlier run of this test in the process gave it
		Graphics::hiResForgetDefaults();
		TS_ASSERT_EQUALS(Graphics::hiResActiveDefaults().size(), 1u);
		TS_ASSERT_EQUALS(Graphics::hiResDefaultsWarningCount(), once);
		ConfMan.removeKey("hires_text_defaults", Common::ConfigManager::kTransientDomain);
		ConfMan.set("hires_text_defaults", "/nonexistent-hires-defaults/once.ini", Common::ConfigManager::kTransientDomain);
		Graphics::hiResActiveDefaults();
		const uint missing = Graphics::hiResDefaultsWarningCount();
		TS_ASSERT_EQUALS(missing, once + 1);	// a new message is given
		Graphics::hiResForgetDefaults();
		Graphics::hiResActiveDefaults();
		TS_ASSERT_EQUALS(Graphics::hiResDefaultsWarningCount(), missing);
#endif
	}

	// hires_text, which SCI and AGI decide their text mode by, is read through the same resolution.
	void test_hiresTextEnabledReadsTheFile() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Scope scope;
		Graphics::hiResSetPlatform("dos");
		Graphics::HiResDefaultRules rules;
		Graphics::HiResDefaultRule r;
		r.platform = "dos";
		r.engine = "agi";
		r.key = "hires_text";
		r.value = "false";
		rules.push_back(r);
		Graphics::hiResOverrideDefaults(&rules);
		TS_ASSERT(Graphics::hiResTextEnabled());		// no engine: no row
		ConfMan.set("engineid", "agi", Common::ConfigManager::kTransientDomain);
		TS_ASSERT(!Graphics::hiResTextEnabled());		// the file row
		ConfMan.set("hires_text", "true", Common::ConfigManager::kApplicationDomain);
		TS_ASSERT(Graphics::hiResTextEnabled());		// explicit wins
		ConfMan.set("hires_text", "maybe", Common::ConfigManager::kApplicationDomain);
		TS_ASSERT(Graphics::hiResTextEnabled());		// junk: on (readHiResOptions() warns)
		ConfMan.set("hires_text", "no", Common::ConfigManager::kApplicationDomain);
		TS_ASSERT(!Graphics::hiResTextEnabled());
		ConfMan.removeKey("hires_text", Common::ConfigManager::kApplicationDomain);
#endif
	}
};
