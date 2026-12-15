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

#include "common/fs.h"
#include "common/ptr.h"
#include "common/stream.h"

#include "graphics/hires_text/glyph_source.h"
#include "graphics/hires_text/svfchain.h"
#include "graphics/hires_text/svfface.h"
#include "graphics/hires_text/ttf_glyph_source.h"
#include "graphics/hires_text/ttfface.h"

#include "test/graphics/svf_fixture_aa.h"
#include "test/system/null_osystem.h"

// Task 11 of the P10 plan: the TrueType source against the real fonts the SVF faces were baked from, with the values mkfont
// (dists/svf-fonts-open, 0a7f037) gives (tools/korean/dump_ttf_ascent.py; Pillow 10.2.0, FreeType 2.13.2, raqm). The fonts are
// not in the repository: a folder hires-test-fonts/ in the working directory holds NanumGothic-Bold.ttf, GowunBatang-Bold.ttf,
// NotoSansKR-Bold.otf and BMJUA_ttf.ttf. A test whose font is absent warns and returns (the T4 gate requires that they ran).
class HiResTextTtfFontsTestSuite : public CxxTest::TestSuite {
	Common::Array<Common::String> _said;

	// The font @p name of hires-test-fonts/ opened into @p lib; nullptr when FreeType or the font is absent. A test that does not
	// run says so with one line "GOLDEN-SKIPPED: <test>: <why>" (TS_WARN), which a gate greps for (docs/korean/plans/P10-notes.md,
	// "T4 gate"); with a file or folder hires-test-fonts-required in the working directory a missing font or FreeType fails the test instead
	// (a build has no getenv in its tests).
	Graphics::TtfFace *open(Graphics::TtfLibrary &lib, const char *name, const char *test) {
		const bool required = Common::FSNode(Common::Path("hires-test-fonts-required")).exists();
		if (!Graphics::TtfLibrary::isBuilt()) {
			skipped(test, "no FreeType", required);
			return nullptr;
		}
		const Common::FSNode file = Common::FSNode(Common::Path("hires-test-fonts")).getChild(name);
		Common::SeekableReadStream *stream = file.isReadable() ? file.createReadStream() : nullptr;
		if (!stream) {
			skipped(test, (Common::String("hires-test-fonts/") + name + " is not in the working directory").c_str(), required);
			return nullptr;
		}
		Common::String error;
		Graphics::TtfFace *face = lib.openFace(stream, name, 0, false, error);
		TSM_ASSERT(error.c_str(), face != nullptr);
		return face;
	}

	void skipped(const char *test, const char *why, bool required) {
		const Common::String line = Common::String::format("GOLDEN-SKIPPED: %s: %s", test, why);
		for (uint i = 0; i < _said.size(); ++i)
			if (_said[i] == line)
				return;	// once per test and reason
		_said.push_back(line);
		if (required)
			TS_FAIL(line.c_str());
		else
			TS_WARN(line.c_str());
	}

public:
	void setUp() override {
		Common::install_null_g_system();
	}
	void tearDown() override {
		Common::uninstall_null_g_system();
	}

	// choose_ascent() of mkfont 0a7f037 on the same font, size and cell (Pillow's getmetrics in the comment).
	void test_chosenAscentIsMkfontsOnRealFonts() {
		struct Row { const char *font; int px, cell, want; };
		const Row rows[] = {
			{ "NanumGothic-Bold.ttf", 16, 16, 14 },	// getmetrics (14, 3)
			{ "NanumGothic-Bold.ttf", 18, 18, 16 },	// (16, 3)
			{ "GowunBatang-Bold.ttf", 17, 16, 16 },	// (20, 5)
			{ "GowunBatang-Bold.ttf", 18, 18, 16 },	// (21, 6)
			{ "GowunBatang-Bold.ttf", 18, 16, 16 },	// (21, 6)
			{ "NotoSansKR-Bold.otf", 16, 16, 14 },	// (19, 6)
			{ "BMJUA_ttf.ttf", 17, 16, 13 },	// (14, 4): a font-apply face baked without --ascent
			{ "BMJUA_ttf.ttf", 16, 16, 13 },	// (13, 4)
		};
		for (uint i = 0; i < ARRAYSIZE(rows); ++i) {
			Graphics::TtfLibrary lib;
			Graphics::TtfFace *face = open(lib, rows[i].font, "chosenAscentIsMkfontsOnRealFonts");
			if (!face)
				continue;
			Graphics::TtfSizedFace *s = lib.sizedFace(face, rows[i].px, Graphics::kHiResHintNormal, rows[i].cell);
			TS_ASSERT(s != nullptr);
			if (!s)
				continue;
			const Common::String what = Common::String::format("%s %d px, cell %d", rows[i].font, rows[i].px, rows[i].cell);
			TSM_ASSERT_EQUALS(what.c_str(), s->getAscent(), rows[i].want);
			TSM_ASSERT_EQUALS(what.c_str(), s->getCellHeight(), rows[i].cell);
		}
	}

	// Every code point of NG16P (baked from NanumGothic-Bold at 16 px by mkfont) advances the same in the TrueType source.
	void test_nanumAdvancesEqualNg16p() {
		Graphics::TtfLibrary lib;
		Graphics::TtfFace *face = open(lib, "NanumGothic-Bold.ttf", "nanumAdvancesEqualNg16p");
		if (!face)
			return;
		Graphics::TtfSizedFace *s = lib.sizedFace(face, 16, Graphics::kHiResHintNormal, 16);
		TS_ASSERT(s != nullptr);
		if (!s)
			return;
		Graphics::SvfChain *chain = new Graphics::SvfChain();
		Graphics::SvfFace *f = new Graphics::SvfFace();
		TS_ASSERT(f->loadFromMemory(kSvfAaNG16P, sizeof(kSvfAaNG16P), "ng16p"));
		TS_ASSERT(chain->addFace(f, DisposeAfterUse::YES));
		Graphics::SvfRunSource svf(chain, DisposeAfterUse::YES);
		Graphics::TtfGlyphSource ttf(s);
		uint compared = 0, differing = 0;
		for (uint32 cp = 0x20; cp < 0x10000; ++cp) {
			if (!svf.has(cp) || !ttf.has(cp))
				continue;
			++compared;
			if (svf.getAdvance(cp) != ttf.getAdvance(cp)) {
				if (++differing <= 5)
					TS_FAIL(Common::String::format("U+%04X: SVF %d, TrueType %d", cp, svf.getAdvance(cp), ttf.getAdvance(cp)).c_str());
			}
		}
		TS_ASSERT(compared > 150u);	// ASCII and 103 syllables
		TS_ASSERT_EQUALS(differing, 0u);
	}

	// GowunBatang-Bold at 17 px: int(round(getlength(c))) of mkfont for U+0020..U+007E; 35 of these differ from the hinted advance.
	void test_gowunAsciiAdvancesAt17AreMkfonts() {
		static const int want[] = { 5, 5, 6, 11, 10, 15, 15, 4, 7, 7, 9, 11, 5, 8, 5, 8, 10, 8, 10, 10, 10, 10, 10, 10, 10, 10, 5, 5, 11, 11, 11, 9, 15, 12, 10, 12, 12, 10, 9, 13, 13, 6, 6, 11, 10, 15, 12, 14, 10, 14, 11, 9, 11, 12, 12, 16, 11, 11, 10, 7, 8, 7, 8, 11, 10, 8, 10, 8, 10, 8, 6, 9, 10, 5, 5, 9, 5, 15, 10, 9, 10, 10, 7, 7, 6, 10, 9, 13, 8, 9, 7, 7, 7, 7, 11 };
		Graphics::TtfLibrary lib;
		Graphics::TtfFace *face = open(lib, "GowunBatang-Bold.ttf", "gowunAsciiAdvancesAt17AreMkfonts");
		if (!face)
			return;
		Graphics::TtfSizedFace *s = lib.sizedFace(face, 17, Graphics::kHiResHintNormal, 16);
		TS_ASSERT(s != nullptr);
		if (!s)
			return;
		TS_ASSERT_EQUALS(ARRAYSIZE(want), 95u);
		for (uint i = 0; i < ARRAYSIZE(want); ++i)
			TSM_ASSERT_EQUALS(Common::String::format("U+%04X", 0x20 + i).c_str(), s->getAdvance(0x20 + i), want[i]);
	}
};
