#include <cxxtest/TestSuite.h>
#include "backends/platform/dos/dos-modes.h"
#include "graphics/hires_text/hires_defaults.h"
#include "graphics/hires_text/hires_options.h"
#include "test/system/null_osystem.h"

namespace {

// The DOS platform with the built-in rows (what the shipped defaults file says) for one test; put back at its end.
struct DosDefaults {
	Common::String saved;
	DosDefaults() : saved(Graphics::hiResPlatform()) {
		Graphics::hiResSetPlatform("dos");
		Graphics::hiResOverrideDefaults(&Graphics::hiResBuiltinDefaults());
	}
	~DosDefaults() {
		Graphics::hiResSetPlatform(saved);
		Graphics::hiResOverrideDefaults(nullptr);
	}
};

} // End of anonymous namespace

class DosModesTestSuite : public CxxTest::TestSuite {
	static Common::Array<DOS::VideoMode> staging() {
		// DOSBox Staging 0.83 svga_s3, measured 2026-11-23 (P7 plan 0.1): 640x400 only 8888 and 8 bpp.
		Common::Array<DOS::VideoMode> m;
		const DOS::VideoMode l[] = { { 640, 400, DOS::xrgb8888() }, { 640, 400, Graphics::PixelFormat::createFormatCLUT8() },
			{ 640, 480, DOS::xrgb8888() }, { 640, 480, DOS::rgb565() }, { 640, 480, DOS::xrgb1555() },
			{ 640, 480, Graphics::PixelFormat::createFormatCLUT8() }, { 320, 200, Graphics::PixelFormat::createFormatCLUT8() } };
		for (uint i = 0; i < ARRAYSIZE(l); ++i)
			m.push_back(l[i]);
		return m;
	}
	static Common::Array<DOS::VideoMode> dosboxX() {
		Common::Array<DOS::VideoMode> m = staging();
		const DOS::VideoMode e = { 640, 400, DOS::rgb565() }, f = { 640, 400, DOS::xrgb1555() };
		m.push_back(e);
		m.push_back(f);
		return m;
	}
	static bool sameList(const Common::List<Graphics::PixelFormat> &got, const Graphics::PixelFormat *want, uint n) {
		if (got.size() != n)
			return false;
		uint i = 0;
		for (Common::List<Graphics::PixelFormat>::const_iterator it = got.begin(); it != got.end(); ++it, ++i)
			if (!(*it == want[i]))
				return false;
		return true;
	}

public:
	void test_exact_mode_found() {
		TS_ASSERT_EQUALS(DOS::findExactMode(staging(), 320, 200, Graphics::PixelFormat::createFormatCLUT8()), 6);
	}

	void test_exact_mode_missing_format() {
		TS_ASSERT_EQUALS(DOS::findExactMode(staging(), 640, 400, DOS::rgb565()), -1);
	}

	void test_auto_offers_16_then_15_bit_then_clut8() {
		const Graphics::PixelFormat want[] = { DOS::rgb565(), DOS::xrgb1555(), Graphics::PixelFormat::createFormatCLUT8() };
		TS_ASSERT(sameList(DOS::supportedFormats(dosboxX(), 640, 400), want, 3));
		TS_ASSERT(sameList(DOS::supportedFormats(staging(), 640, 400), want, 3));	// both through the 640x480 line repeat
	}

	void test_rgb888_only_when_asked() {
		const Graphics::PixelFormat want[] = { DOS::xrgb8888(), DOS::rgb565(), DOS::xrgb1555(),
			Graphics::PixelFormat::createFormatCLUT8() };
		TS_ASSERT(sameList(DOS::supportedFormats(dosboxX(), 640, 400, Graphics::kHiResTargetRgb888), want, 4));
	}

	void test_clut8_alone() {
		const Graphics::PixelFormat want[] = { Graphics::PixelFormat::createFormatCLUT8() };
		TS_ASSERT(sameList(DOS::supportedFormats(dosboxX(), 640, 400, Graphics::kHiResTargetClut8), want, 1));
	}

	void test_engine_auto_picks_565_on_dos() {
		// The engine's choice over the DOS list (an AA map, nothing configured): 5-6-5, not 8888.
		const uint32 offered = Graphics::hiResTargetsOffered(DOS::supportedFormats(dosboxX(), 640, 400));
		Common::String note;
		TS_ASSERT_EQUALS(Graphics::resolveRenderTarget(Graphics::HiResOptions(), nullptr, true, offered, note),
		                 Graphics::kHiResTargetRgb565);
		Graphics::PixelFormat f;
		TS_ASSERT(Graphics::hiResPickScreenFormat(Graphics::kHiResTargetRgb555, DOS::supportedFormats(dosboxX(), 640, 400), f));
		TS_ASSERT(f == DOS::xrgb1555());
	}

	void test_clut8_even_without_a_mode() {
		Common::List<Graphics::PixelFormat> got = DOS::supportedFormats(staging(), 800, 600);
		TS_ASSERT_EQUALS(got.size(), 1u);
		TS_ASSERT(got.front() == Graphics::PixelFormat::createFormatCLUT8());
	}

	void test_choose_mode_exact_match() {
		DOS::ModeChoice c = DOS::chooseMode(staging(), 640, 400, DOS::xrgb8888(), false);
		TS_ASSERT_EQUALS(c.index, 0);
		TS_ASSERT_EQUALS(c.lineRepeat, false);
	}

	void test_choose_mode_falls_back_to_640x480() {
		// No 640x400 RGB565 mode, but 640x480 RGB565 exists (index 3).
		DOS::ModeChoice c = DOS::chooseMode(staging(), 640, 400, DOS::rgb565(), false);
		TS_ASSERT_EQUALS(c.index, 3);
		TS_ASSERT_EQUALS(c.lineRepeat, true);
	}

	void test_choose_mode_force_fallback_skips_exact_match() {
		// XRGB8888 has an exact 640x400 match, but forceFallback skips it
		// and picks the 640x480 XRGB8888 mode instead.
		Common::Array<DOS::VideoMode> modes = staging();
		DOS::ModeChoice c = DOS::chooseMode(modes, 640, 400, DOS::xrgb8888(), true);
		TS_ASSERT_EQUALS(c.index, 2);
		TS_ASSERT_EQUALS(c.lineRepeat, true);
	}

	void test_choose_mode_no_fallback_when_height_not_multiple_of_5() {
		// 399 % 5 != 0, so no fallback height is even considered, and
		// there is no exact 640x399 mode either.
		DOS::ModeChoice c = DOS::chooseMode(staging(), 640, 399, DOS::rgb565(), false);
		TS_ASSERT_EQUALS(c.index, -1);
		TS_ASSERT_EQUALS(c.lineRepeat, false);
	}

	void test_choose_mode_missing_entirely() {
		DOS::ModeChoice c = DOS::chooseMode(staging(), 800, 600, DOS::xrgb8888(), false);
		TS_ASSERT_EQUALS(c.index, -1);
		TS_ASSERT_EQUALS(c.lineRepeat, false);
	}

	void test_formats_size_is_640x400_until_something_larger() {
		TS_ASSERT_EQUALS(DOS::formatsSize(0, 0).w, 640u);
		TS_ASSERT_EQUALS(DOS::formatsSize(0, 0).h, 400u);
		TS_ASSERT_EQUALS(DOS::formatsSize(320, 200).w, 640u);	// the launcher's setupGraphics()
		TS_ASSERT_EQUALS(DOS::formatsSize(320, 200).h, 400u);
		TS_ASSERT_EQUALS(DOS::formatsSize(640, 400).h, 400u);
		TS_ASSERT_EQUALS(DOS::formatsSize(800, 600).w, 800u);
		TS_ASSERT_EQUALS(DOS::formatsSize(800, 600).h, 600u);
		TS_ASSERT_EQUALS(DOS::formatsSize(640, 480).h, 480u);
	}

	void test_true_color_advertised_after_320x200_with_only_a_640x480_mode() {
		// No 320x200/320x240 or 640x400 true-colour mode, only 640x480
		// RGB565: SCI asks after the launcher's 320x200 initSize() and
		// must still see RGB565 (for 640x400 by line repeat).
		Common::Array<DOS::VideoMode> m;
		DOS::VideoMode a = { 640, 480, DOS::rgb565() };
		DOS::VideoMode b = { 320, 200, Graphics::PixelFormat::createFormatCLUT8() };
		m.push_back(a); m.push_back(b);
		const DOS::FormatsSize s = DOS::formatsSize(320, 200);
		Common::List<Graphics::PixelFormat> got = DOS::supportedFormats(m, s.w, s.h, Graphics::kHiResTargetAuto);
		TS_ASSERT_EQUALS(got.size(), 2u);
		TS_ASSERT(got.front() == DOS::rgb565());
		// What asking for the launcher's size itself would have said.
		TS_ASSERT_EQUALS(DOS::supportedFormats(m, 320, 200, Graphics::kHiResTargetAuto).size(), 1u);
	}

	// The DOS default's value (render_target=clut8) fed straight into renderTargetCap() offers CLUT8 alone; the ConfMan path
	// that getSupportedFormats() runs is test_cap_from_conf_*.
	void test_dos_default_target_offers_clut8_alone() {
		bool invalid = false;
		Common::String dosDefault = "none", other = "none";
		TS_ASSERT(Graphics::hiResLookupDefault(Graphics::hiResBuiltinDefaults(), "dos", "sci", "kq1sci", "kq1", "render_target", dosDefault));
		TS_ASSERT(!Graphics::hiResLookupDefault(Graphics::hiResBuiltinDefaults(), "linux", "sci", "kq1sci", "kq1", "render_target", other));
		const Graphics::HiResRenderTarget cap = DOS::renderTargetCap(true, dosDefault, invalid);
		TS_ASSERT(!invalid);
		TS_ASSERT_EQUALS(cap, Graphics::kHiResTargetClut8);
		const Graphics::PixelFormat want[] = { Graphics::PixelFormat::createFormatCLUT8() };
		TS_ASSERT(sameList(DOS::supportedFormats(dosboxX(), 640, 400, cap), want, 1));
		// Elsewhere (and on DOS with render_target=auto) the caps stay open.
		TS_ASSERT_EQUALS(DOS::renderTargetCap(true, "auto", invalid), Graphics::kHiResTargetAuto);
	}

	// The real path (renderTargetCapFromConf, what getSupportedFormats() calls): the registered DOS default, an explicit
	// setting, and SCI's rgb_rendering / palette_mods, which the default must not cancel.
	void test_cap_from_conf_default_and_explicit() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
		DosDefaults dosDefaults;
		bool invalid = false;
		Common::String v;
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetClut8);	// nothing set
		TS_ASSERT_EQUALS(v, "clut8");
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(false, invalid, v), Graphics::kHiResTargetAuto);	// the launcher
		ConfMan.set("render_target", "rgb565", Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetRgb565);
		ConfMan.removeKey("render_target", Common::ConfigManager::kTransientDomain);
		ConfMan.set("render_target", "clut8", Common::ConfigManager::kApplicationDomain);	// explicit clut8
		ConfMan.set("rgb_rendering", "true", Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetClut8);	// explicit wins
		ConfMan.removeKey("rgb_rendering", Common::ConfigManager::kTransientDomain);
		ConfMan.removeKey("render_target", Common::ConfigManager::kApplicationDomain);
		TS_ASSERT(!invalid);
		Common::uninstall_null_g_system();
#endif
	}

	void test_cap_from_conf_rgb_requests_beat_the_default() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
		DosDefaults dosDefaults;
		bool invalid = false;
		Common::String v;
		const char *keys[] = { "rgb_rendering", "palette_mods" };
		for (int i = 0; i < 2; ++i) {
			ConfMan.set(keys[i], "true", Common::ConfigManager::kTransientDomain);
			TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetAuto);	// RGB offered
			ConfMan.set(keys[i], "false", Common::ConfigManager::kTransientDomain);
			TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetClut8);	// set but false
			ConfMan.removeKey(keys[i], Common::ConfigManager::kTransientDomain);
		}
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetClut8);
		TS_ASSERT(DOS::renderTargetCap(true, "clut8", invalid, false, true) == Graphics::kHiResTargetAuto);
		TS_ASSERT(DOS::renderTargetCap(true, "clut8", invalid, true, true) == Graphics::kHiResTargetClut8);
		Common::uninstall_null_g_system();
#endif
	}

	// A game row of the defaults file reaches the cap through the same resolution as the engine's readHiResOptions(): only
	// that game (by game id or target name) gets RGB offered; an explicit setting still beats the row; another game keeps
	// the platform row; the launcher reads nothing.
	void test_cap_from_conf_follows_a_game_row_of_the_defaults_file() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
		const Common::String saved = Graphics::hiResPlatform();
		Graphics::hiResSetPlatform("dos");
		Graphics::HiResDefaultRules rules = Graphics::hiResBuiltinDefaults();
		Graphics::HiResDefaultRule r;
		r.platform = "dos";
		r.engine = "sci";
		r.game = "kq1sci";
		r.key = "render_target";
		r.value = "rgb565";
		rules.push_back(r);
		Graphics::hiResOverrideDefaults(&rules);
		bool invalid = false;
		Common::String v;
		Common::Array<Common::String> w;
		ConfMan.set("engineid", "sci", Common::ConfigManager::kTransientDomain);
		ConfMan.set("gameid", "kq1sci", Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetRgb565);
		TS_ASSERT_EQUALS(v, "rgb565");
		TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).target, Graphics::kHiResTargetRgb565);	// the engine sees the same
		TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).wholeKb, 64);	// the platform row of the other key still holds
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(false, invalid, v), Graphics::kHiResTargetAuto);	// the launcher
		ConfMan.set("render_target", "clut8", Common::ConfigManager::kApplicationDomain);	// a pack INI's [scummvm]
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).target, Graphics::kHiResTargetClut8);
		ConfMan.removeKey("render_target", Common::ConfigManager::kApplicationDomain);
		ConfMan.set("gameid", "lsl1sci", Common::ConfigManager::kTransientDomain);	// another SCI game
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(Graphics::readHiResOptions(w).target, Graphics::kHiResTargetClut8);
		ConfMan.set("engineid", "scumm", Common::ConfigManager::kTransientDomain);	// same game id, other engine: no match
		ConfMan.set("gameid", "kq1sci", Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetClut8);
		ConfMan.removeKey("engineid", Common::ConfigManager::kTransientDomain);
		ConfMan.removeKey("gameid", Common::ConfigManager::kTransientDomain);
		TS_ASSERT(!invalid);
		TS_ASSERT(w.empty());
		Graphics::hiResSetPlatform(saved);
		Graphics::hiResOverrideDefaults(nullptr);
		Common::uninstall_null_g_system();
#endif
	}

	// On another platform no row matches: the cap stays open; a bad explicit value still sets invalid.
	void test_cap_from_conf_reads_nothing_on_another_platform() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
		const Common::String saved = Graphics::hiResPlatform();
		Graphics::hiResSetPlatform("linux");
		Graphics::hiResOverrideDefaults(&Graphics::hiResBuiltinDefaults());
		bool invalid = false;
		Common::String v = "stale";
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetAuto);	// no row: open
		TS_ASSERT(v.empty() || v == "auto");	// "auto" when another test left a registered default
		ConfMan.set("render_target", "truecolor", Common::ConfigManager::kTransientDomain);
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetAuto);
		TS_ASSERT(invalid);
		ConfMan.removeKey("render_target", Common::ConfigManager::kTransientDomain);
		Graphics::hiResSetPlatform(saved);
		Graphics::hiResOverrideDefaults(nullptr);
		Common::uninstall_null_g_system();
#endif
	}

	// A junk value of rgb_rendering / palette_mods must not abort (ConfMan.getBool() would), in the launcher or in a game.
	void test_cap_from_conf_junk_bool_values() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
		DosDefaults dosDefaults;
		bool invalid = false;
		Common::String v;
		const char *keys[] = { "rgb_rendering", "palette_mods" };
		for (int i = 0; i < 2; ++i) {
			ConfMan.set(keys[i], "maybe", Common::ConfigManager::kApplicationDomain);
			TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(false, invalid, v), Graphics::kHiResTargetAuto);	// launcher
			TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetClut8);	// junk = not asked
			ConfMan.set("render_target", "rgb565", Common::ConfigManager::kTransientDomain);
			TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetRgb565);	// explicit: key unread
			ConfMan.removeKey("render_target", Common::ConfigManager::kTransientDomain);
			ConfMan.removeKey(keys[i], Common::ConfigManager::kApplicationDomain);
		}
		ConfMan.set("rgb_rendering", "yes", Common::ConfigManager::kApplicationDomain);	// a spelling parseBool accepts
		TS_ASSERT_EQUALS(DOS::renderTargetCapFromConf(true, invalid, v), Graphics::kHiResTargetAuto);
		ConfMan.removeKey("rgb_rendering", Common::ConfigManager::kApplicationDomain);
		Common::uninstall_null_g_system();
#endif
	}

	void test_render_target_cap_only_while_a_game_runs() {
		bool invalid = false;
		TS_ASSERT_EQUALS(DOS::renderTargetCap(false, "clut8", invalid), Graphics::kHiResTargetAuto);	// launcher
		TS_ASSERT_EQUALS(DOS::renderTargetCap(true, "clut8", invalid), Graphics::kHiResTargetClut8);
		TS_ASSERT_EQUALS(DOS::renderTargetCap(true, "RGB888", invalid), Graphics::kHiResTargetRgb888);
		TS_ASSERT_EQUALS(DOS::renderTargetCap(true, "rgb555", invalid), Graphics::kHiResTargetRgb555);
		TS_ASSERT_EQUALS(DOS::renderTargetCap(true, "auto", invalid), Graphics::kHiResTargetAuto);
		TS_ASSERT_EQUALS(DOS::renderTargetCap(true, "", invalid), Graphics::kHiResTargetAuto);
		TS_ASSERT(!invalid);
		TS_ASSERT_EQUALS(DOS::renderTargetCap(true, "truecolor", invalid), Graphics::kHiResTargetAuto);
		TS_ASSERT(invalid);
		// The launcher never looks at the value, so it never calls it invalid.
		invalid = false;
		TS_ASSERT_EQUALS(DOS::renderTargetCap(false, "truecolor", invalid), Graphics::kHiResTargetAuto);
		TS_ASSERT(!invalid);
	}

	void test_force_fallback_offers_only_what_line_repeat_has() {
		// 640x400 RGB565 exists and would be exact, but dos_force_fallback=true uses 640x480: DOSBox-X has both, a card
		// with only the 640x400 mode (and CLUT8) gets CLUT8 alone.
		const Graphics::PixelFormat clut8 = Graphics::PixelFormat::createFormatCLUT8();
		const Graphics::PixelFormat both[] = { DOS::rgb565(), DOS::xrgb1555(), clut8 };
		TS_ASSERT(sameList(DOS::supportedFormats(dosboxX(), 640, 400, Graphics::kHiResTargetAuto, true), both, 3));
		Common::Array<DOS::VideoMode> only400;
		const DOS::VideoMode a = { 640, 400, DOS::rgb565() }, b = { 640, 400, clut8 };
		only400.push_back(a);
		only400.push_back(b);
		const Graphics::PixelFormat one565[] = { DOS::rgb565(), clut8 };
		TS_ASSERT(sameList(DOS::supportedFormats(only400, 640, 400), one565, 2));
		const Graphics::PixelFormat onlyClut[] = { clut8 };
		TS_ASSERT(sameList(DOS::supportedFormats(only400, 640, 400, Graphics::kHiResTargetAuto, true), onlyClut, 1));
	}

	void test_320x240_uses_the_doubled_640x480_when_nothing_else_fits() {
		// No 320x240 and no h * 6 / 5 = 288: only 2w x 2h can show it.
		DOS::ModeChoice c = DOS::chooseMode(staging(), 320, 240, DOS::rgb565(), false);
		TS_ASSERT(c.index >= 0);
		TS_ASSERT(c.scale2x);
		TS_ASSERT(!c.lineRepeat);
		TS_ASSERT_EQUALS(staging()[c.index].w, 640);
		TS_ASSERT_EQUALS(staging()[c.index].h, 480);
		TS_ASSERT_EQUALS(DOS::chooseMode(staging(), 320, 240, Graphics::PixelFormat::createFormatCLUT8(), false).scale2x, true);
	}

	void test_exact_and_line_repeat_win_over_doubling() {
		Common::Array<DOS::VideoMode> m = staging();
		const DOS::VideoMode e = { 320, 240, DOS::rgb565() };
		m.push_back(e);
		DOS::ModeChoice c = DOS::chooseMode(m, 320, 240, DOS::rgb565(), false);
		TS_ASSERT(!c.scale2x && !c.lineRepeat);
		// 640x400 stays the line-repeat 640x480, never a doubling.
		c = DOS::chooseMode(staging(), 640, 400, DOS::rgb565(), false);
		TS_ASSERT(c.lineRepeat && !c.scale2x);
		// 320x200 has an exact mode in CLUT8 only: in 565 it is doubled to 640x400 if that mode exists, else not at all.
		TS_ASSERT(!DOS::chooseMode(staging(), 320, 200, Graphics::PixelFormat::createFormatCLUT8(), false).scale2x);
	}

	void test_320x240_is_offered_true_colour_formats() {
		Common::List<Graphics::PixelFormat> f = DOS::supportedFormats(staging(), 320, 240);
		TS_ASSERT_EQUALS(f.size(), 3u);	// 565, 555, CLUT8
	}
};
