#include <cxxtest/TestSuite.h>

#include "common/file.h"
#include "common/util.h"
#include "common/fs.h"
#include "common/path.h"
#include "common/str.h"

#include "test/system/null_osystem.h"

// SCUMM S2 hook census (docs/korean/plans/P6b-scumm-s2.md): what upstream SCUMM files do with the text surface and the
// screen, counted from the source tree. 2x hi-res text relies on every write of the text surface being scaled by
// _textSurfaceMultiplier and on every 1x screen copy going through drawStripToScreen() or a hiRes* hook. A rebase that
// adds, moves or drops such a site changes a count here: check the site against the S2 notes, then update the table.
class ScummHiResCensusTestSuite : public CxxTest::TestSuite {
	static Common::Path sourceDir() {
		return Common::Path(__FILE__, '/').getParent().getParent().getParent().getParent(); // test/engines/scumm/x.h
	}

	// Lines of engines/scumm/@p file naming @p needle (-1: the file is not readable).
	static int count(const char *file, const char *needle) {
		Common::FSNode node(sourceDir().join("engines/scumm").join(file));
		Common::File f;
		if (!f.open(node))
			return -1;
		int n = 0;
		while (!f.eos()) {
			const Common::String line = f.readLine();
			// a needle ending in a name is not followed by a letter, digit or '_' (_textSurface, not _textSurfaceMultiplier)
			for (const char *p = strstr(line.c_str(), needle); p; p = strstr(p + 1, needle)) {
				const char last = needle[strlen(needle) - 1], c = p[strlen(needle)];
				if (!(Common::isAlnum(last) || last == '_') || (!Common::isAlnum(c) && c != '_')) {
					++n;
					break;
				}
			}
		}
		return n;
	}

public:
	void setUp() override {
		Common::install_null_g_system();
	}
	void tearDown() override {
		Common::uninstall_null_g_system();
	}

	void test_textSurfaceSites() {
		// every one of them scales by _textSurfaceMultiplier (or is FM-Towns only); a new one must too
		TS_ASSERT_EQUALS(count("gfx.cpp", "_textSurface"), 27);
		TS_ASSERT_EQUALS(count("gfx_gui.cpp", "_textSurface"), 8);
		TS_ASSERT_EQUALS(count("charset.cpp", "_textSurface"), 18);
		TS_ASSERT_EQUALS(count("scumm.cpp", "_textSurface"), 3);
		TS_ASSERT_EQUALS(count("script_v5.cpp", "_textSurface"), 1);
		TS_ASSERT_EQUALS(count("gfx_towns.cpp", "_textSurface"), 4);
		TS_ASSERT_EQUALS(count("string.cpp", "_textSurface"), 0);
		TS_ASSERT_EQUALS(count("verbs.cpp", "_textSurface"), 0);
	}

	void test_screenCopiesAndHooks() {
		// gfx.cpp: drawStripToScreen's own copy, the NES strip, dissolveEffect's unaligned copy, four in scrollEffect;
		// the last five ask hiResCopyRect() first, drawStripToScreen asks hiResDrawStrip()
		TS_ASSERT_EQUALS(count("gfx.cpp", "copyRectToScreen"), 7);
		TS_ASSERT_EQUALS(count("gfx.cpp", "hiResCopyRect("), 5);
		TS_ASSERT_EQUALS(count("gfx.cpp", "hiResDrawStrip("), 1);
		TS_ASSERT_EQUALS(count("charset.cpp", "drawHiResChar("), 1);
		TS_ASSERT_EQUALS(count("charset.cpp", "drawHiResCharV3("), 2); // the banner and the text layer of CharsetRendererV3::printChar()
		TS_ASSERT_EQUALS(count("charset.cpp", "setupHiResText()"), 1);
		TS_ASSERT_EQUALS(count("charset.cpp", "printCharIntern("), 2);
		TS_ASSERT_EQUALS(count("scumm.cpp", "hiResInitGraphics("), 1);
		TS_ASSERT_EQUALS(count("scumm.cpp", "hiResScreenReady()"), 1);
		TS_ASSERT_EQUALS(count("palette.cpp", "hiResSetPalette("), 1);
		TS_ASSERT_EQUALS(count("cursor.cpp", "hiResUpdateCursor("), 1);
		// other ways to put pixels on the screen: none outside FM-Towns, NES, Mac and the v7+ players
		TS_ASSERT_EQUALS(count("string.cpp", "copyRectToScreen"), 0);
		TS_ASSERT_EQUALS(count("verbs.cpp", "copyRectToScreen"), 0);
		TS_ASSERT_EQUALS(count("gfx_gui.cpp", "copyRectToScreen"), 0);
		TS_ASSERT_EQUALS(count("cursor.cpp", "copyRectToScreen"), 0);
		// the GUI and the restore points (P6b-scumm-s2.md section 8)
		TS_ASSERT_EQUALS(count("gfx_gui.cpp", "hiResSaveGUI("), 1);
		TS_ASSERT_EQUALS(count("gfx_gui.cpp", "hiResRestoreGUI()"), 1);
		TS_ASSERT_EQUALS(count("room.cpp", "hiResForgetCells("), 1);
		TS_ASSERT_EQUALS(count("saveload.cpp", "hiResForgetCells(true)"), 1);
		TS_ASSERT_EQUALS(count("room.cpp", "hiResForgetCells(false)"), 1);
		TS_ASSERT_EQUALS(count("scumm.cpp", "hiResForgetCells("), 1);
	}

	// Every line that scales by the text multiplier, assumes m == 2 or reads the saved text surface: each is listed and
	// judged for a 2x DOS screen in P6b-scumm-s2.md section 8 (FM-Towns only, scaled correctly, or fixed there). A new one
	// must be judged the same way before the count changes. These are the sites the first census could not see (the banner's
	// drawPixel scale, the 1x stamp of the saved text, the banner text offset).
	void test_multiplierSites() {
		TS_ASSERT_EQUALS(count("gfx.cpp", "_textSurfaceMultiplier"), 26);
		TS_ASSERT_EQUALS(count("gfx_gui.cpp", "_textSurfaceMultiplier"), 20);
		TS_ASSERT_EQUALS(count("charset.cpp", "_textSurfaceMultiplier"), 13);
		TS_ASSERT_EQUALS(count("scumm.cpp", "_textSurfaceMultiplier"), 9);
		TS_ASSERT_EQUALS(count("gfx_towns.cpp", "_textSurfaceMultiplier"), 5);
		TS_ASSERT_EQUALS(count("cursor.cpp", "_textSurfaceMultiplier"), 2);
		TS_ASSERT_EQUALS(count("script_v5.cpp", "_textSurfaceMultiplier"), 1);
		TS_ASSERT_EQUALS(count("input.cpp", "_textSurfaceMultiplier"), 1);
		TS_ASSERT_EQUALS(count("saveload.cpp", "_textSurfaceMultiplier"), 1);
		TS_ASSERT_EQUALS(count("string.cpp", "_textSurfaceMultiplier"), 0);
		TS_ASSERT_EQUALS(count("verbs.cpp", "_textSurfaceMultiplier"), 0);
		TS_ASSERT_EQUALS(count("gfx_gui.cpp", "_tempTextSurface"), 11);
		TS_ASSERT_EQUALS(count("gfx.cpp", "kBannerVirtScreen"), 9);
		TS_ASSERT_EQUALS(count("gfx_gui.cpp", "kBannerVirtScreen"), 11);
		TS_ASSERT_EQUALS(count("charset.cpp", "kBannerVirtScreen"), 2);
		// the banner's horizontal scale and its text offset follow the banner's own width (FM-Towns), not m
		TS_ASSERT_EQUALS(count("gfx.cpp", "vs->w >= _screenWidth * 2"), 1);
		TS_ASSERT_EQUALS(count("gfx_gui.cpp", "_virtscr[kBannerVirtScreen].w >= _screenWidth * 2"), 1);
		TS_ASSERT_EQUALS(count("gfx_gui.cpp", "2 / _textSurfaceMultiplier"), 0);
	}
};
