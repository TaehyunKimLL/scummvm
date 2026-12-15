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

#include "graphics/surface.h"

#include "graphics/hires_text/glyph_source.h"
#include "graphics/hires_text/svfchain.h"
#include "graphics/hires_text/svfface.h"
#include "graphics/hires_text/text_compose.h"
#include "graphics/hires_text/text_plane.h"
#include "graphics/hires_text/ttf_glyph_source.h"
#include "graphics/hires_text/ttfface.h"

#include "test/graphics/svf_fixture_aa.h"
#include "test/system/null_osystem.h"

// P10 8.2: pixel goldens of the TrueType source against the SVF AA faces baked from the same font (NG16P8 at 8 bpp, NG16P at 2 bpp through
// mkfont's quantize2) with the same ascent (14) and cell (16). Pixel equality is asserted only where mkfont did not move the glyph
// (ink inside the cell: left >= 0, right <= 16 at the pen, top and bottom inside the cell). The others are compared after aligning
// the ink boxes and reported as their own classes. Needs hires-test-fonts/NanumGothic-Bold.ttf (the T4 gate rules of
// hires_text_ttf_fonts.h: a test that does not run prints GOLDEN-SKIPPED, hires-test-fonts-required makes that a failure).
class HiResTextTtfGoldenTestSuite : public CxxTest::TestSuite {
	enum { kBuf = 48, kPenX = 8, kBase = 8 + 14 };

	struct Image {
		byte v[kBuf * kBuf];
		int x0, y0, x1, y1;	// the ink box; x1/y1 exclusive; empty: x0 > x1
		Image() : x0(kBuf), y0(kBuf), x1(0), y1(0) { memset(v, 0, sizeof(v)); }
		static void plot(void *ctx, int16 x, int16 y, uint8 c) {
			Image *i = static_cast<Image *>(ctx);
			if (x < 0 || y < 0 || x >= kBuf || y >= kBuf || !c)
				return;
			i->v[y * kBuf + x] = MAX<byte>(i->v[y * kBuf + x], c);
		}
		void box() {
			x0 = y0 = kBuf;
			x1 = y1 = 0;
			for (int y = 0; y < kBuf; ++y)
				for (int x = 0; x < kBuf; ++x)
					if (v[y * kBuf + x]) {
						x0 = MIN(x0, x);
						y0 = MIN(y0, y);
						x1 = MAX(x1, x + 1);
						y1 = MAX(y1, y + 1);
					}
		}
		bool empty() const { return x0 >= x1; }
	};

	Common::Array<Common::String> _said;

	void skipped(const char *test, const char *why, bool required) {
		const Common::String line = Common::String::format("GOLDEN-SKIPPED: %s: %s", test, why);
		for (uint i = 0; i < _said.size(); ++i)
			if (_said[i] == line)
				return;
		_said.push_back(line);
		if (required)
			TS_FAIL(line.c_str());
		else
			TS_WARN(line.c_str());
	}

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

	static Graphics::SvfRunSource *svfSource(const byte *data, uint32 size) {
		Graphics::SvfChain *chain = new Graphics::SvfChain();
		Graphics::SvfFace *f = new Graphics::SvfFace();
		TS_ASSERT(f->loadFromMemory(data, size, "golden"));
		TS_ASSERT(chain->addFace(f, DisposeAfterUse::YES));
		return new Graphics::SvfRunSource(chain, DisposeAfterUse::YES);
	}

	// One golden run: every code point both sources have. @p quantize compares the 2 bpp face through quantize2 (levels 0..3).
	void run(const char *test, const byte *svfData, uint32 svfSize, bool quantize) {
		Graphics::TtfLibrary lib;
		Graphics::TtfFace *face = open(lib, "NanumGothic-Bold.ttf", test);
		if (!face)
			return;
		Graphics::TtfSizedFace *s = lib.sizedFace(face, 16, Graphics::kHiResHintNormal, 16, 14);
		TS_ASSERT(s != nullptr);
		if (!s)
			return;
		Common::ScopedPtr<Graphics::SvfRunSource> svf(svfSource(svfData, svfSize));
		Graphics::TtfGlyphSource ttf(s);
		// Plan 8.2: pixel equality is asserted on FreeType 2.13.x (the version the SVF faces were baked with); on any other
		// version the run only reports.
		const Common::String ver = lib.getVersion();
		const bool strict = ver.hasPrefix("2.13.");
		uint compared = 0, exactAsserted = 0, exactDiffer = 0, cutEqual = 0, cutDiffer = 0, movedEqual = 0, movedDiffer = 0;
		Common::String movedList;
		for (uint32 cp = 0x21; cp < 0xD7A4; ++cp) {
			if (!svf->has(cp) || !ttf.has(cp))
				continue;
			Image a, b;
			svf->drawCoverage(cp, kPenX, kBase, kBuf, kBuf, Image::plot, &a, nullptr);
			ttf.drawCoverage(cp, kPenX, kBase, kBuf, kBuf, Image::plot, &b, nullptr);
			if (quantize) {	// the 2 bpp face holds levels 0..3 (expanded x85 by the SVF reader); mkfont's quantize2 gives the TrueType side's
				for (int i = 0; i < kBuf * kBuf; ++i) {
					a.v[i] = (a.v[i] + 42) / 85;
					b.v[i] = (b.v[i] * 3 + 127) / 255;
				}
			}
			a.box();
			b.box();
			++compared;
			if (a.empty() && b.empty())
				continue;
			// mkfont leaves a glyph alone (nudge 0, nothing cut by --clip-cell) when its ink lies inside the cell at the pen.
			const int cx0 = kPenX, cx1 = kPenX + 16, cy0 = kBase - 14, cy1 = kBase - 14 + 16;
			const bool aIn = !a.empty() && a.x0 >= cx0 && a.x1 <= cx1 && a.y0 >= cy0 && a.y1 <= cy1;
			const bool bIn = !b.empty() && b.x0 >= cx0 && b.x1 <= cx1 && b.y0 >= cy0 && b.y1 <= cy1;
			const Common::String what = Common::String::format("U+%04X", cp);
			if (aIn && bIn && a.x0 == b.x0 && a.x1 == b.x1 && a.y0 == b.y0 && a.y1 == b.y1) {
				bool equal = true;
				for (int i = 0; i < kBuf * kBuf && equal; ++i)
					equal = a.v[i] == b.v[i];
				++exactAsserted;
				if (!equal)
					++exactDiffer;
				if (strict)
					TSM_ASSERT(what.c_str(), equal);
			} else if (aIn && !bIn) {
				// The TrueType ink leaves the cell and mkfont cut it (--clip-cell): the pixels inside the cell are compared.
				bool equal = true;
				for (int y = cy0; y < cy1 && equal; ++y)
					for (int x = cx0; x < cx1 && equal; ++x)
						equal = a.v[y * kBuf + x] == b.v[y * kBuf + x];
				if (equal)
					++cutEqual;
				else
					++cutDiffer;
			} else {
				// Moved by mkfont's nudge or otherwise different: the ink boxes aligned, reported as their own class.
				bool same = !a.empty() && !b.empty() && a.x1 - a.x0 == b.x1 - b.x0 && a.y1 - a.y0 == b.y1 - b.y0;
				for (int y = 0; same && y < a.y1 - a.y0; ++y)
					for (int x = 0; same && x < a.x1 - a.x0; ++x)
						same = a.v[(a.y0 + y) * kBuf + a.x0 + x] == b.v[(b.y0 + y) * kBuf + b.x0 + x];
				if (same)
					++movedEqual;
				else
					++movedDiffer;
				movedList += " " + what;
			}
		}
		TS_ASSERT(compared > (quantize ? 150u : 10u));	// NG16P: ASCII and 103 syllables; NG16P8: a few glyphs
		if (strict) {
			// The classes are pinned: 178 exact (17 for NG16P8), every cut glyph equal inside the cell, the only moved glyph U+005C.
			TS_ASSERT_EQUALS(exactDiffer, 0u);
			TS_ASSERT_EQUALS(cutDiffer, 0u);
			TS_ASSERT_EQUALS(movedDiffer, 0u);
			TS_ASSERT(exactAsserted >= (quantize ? 178u : 17u));
			TS_ASSERT_EQUALS(movedList, quantize ? Common::String(" U+005C") : Common::String());
		}
		TS_WARN(Common::String::format("GOLDEN-INFO %s (FreeType %s, %s): compared %u, exact-asserted %u (%u differ); cut by the cell: %u equal inside the cell, %u differ; moved or different: %u equal after aligning the ink boxes, %u differ:%s",
		                               test, ver.c_str(), strict ? "asserted" : "report only", compared, exactAsserted, exactDiffer, cutEqual, cutDiffer, movedEqual, movedDiffer, movedList.c_str()).c_str());
	}

public:
	void setUp() override { Common::install_null_g_system(); }
	void tearDown() override { Common::uninstall_null_g_system(); }

	void test_ttfCoverageEqualsNg16p8WhereMkfontDidNotMoveTheGlyph() {
		run("ttfCoverageEqualsNg16p8", kSvfAaNG16P8, sizeof(kSvfAaNG16P8), false);
	}

	void test_ttfCoverageThroughQuantize2EqualsNg16p() {
		run("ttfCoverageThroughQuantize2EqualsNg16p", kSvfAaNG16P, sizeof(kSvfAaNG16P), true);
	}

	// Plan 8.2, the one-line composite: the ChainPJ glyphs ("가한글 똑쏙뷁 Ab9,.!") drawn as the 2 bpp NG16P face and as the
	// TrueType source, each composed over a background at rgb565, rgb555 and rgb888 (composeRows, the text colour from a
	// palette), and the differing pixels classified by the kind of difference of the glyph's ink (not a raw count):
	// levels (the same ink pixels, other intensities: the 8-bit AA against the 2 bpp one), shift (same shape, moved), width
	// (other ink width or height), stray (one to three pixels of ink on one side only), topology (the rest).
	void test_lineCompositeClassified() {
		Graphics::TtfLibrary lib;
		Graphics::TtfFace *face = open(lib, "NanumGothic-Bold.ttf", "lineCompositeClassified");
		if (!face)
			return;
		Graphics::TtfSizedFace *sz = lib.sizedFace(face, 16, Graphics::kHiResHintNormal, 16, 14);
		TS_ASSERT(sz != nullptr);
		if (!sz)
			return;
		Common::ScopedPtr<Graphics::SvfRunSource> svf(svfSource(kSvfAaNG16P, sizeof(kSvfAaNG16P)));
		Graphics::TtfGlyphSource ttf(sz);
		const uint32 text[] = { 0xAC00, 0xD55C, 0xAE00, 0xB620, 0xC3CD, 0xBDC1, 'A', 'b', '9', ',', '.', '!' };
		const Graphics::PixelFormat formats[3] = { Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0), Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0),
		                                           Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0) };
		const char *const fmtName[3] = { "rgb565", "rgb555", "rgb888" };
		const byte pal[6] = { 0, 0, 0, 240, 224, 64 };	// index 1 = the text colour
		uint pixels[3][5] = {};	// per format: differing screen pixels by class (levels, shift, width, stray, topology)
		uint glyphs[5] = {};
		for (uint t = 0; t < ARRAYSIZE(text); ++t) {
			if (!svf->has(text[t]) || !ttf.has(text[t]))
				continue;
			Image a, b;
			svf->drawCoverage(text[t], kPenX, kBase, kBuf, kBuf, Image::plot, &a, nullptr);
			ttf.drawCoverage(text[t], kPenX, kBase, kBuf, kBuf, Image::plot, &b, nullptr);
			// The ink of the TrueType side is what the 2 bpp face would keep (mkfont's quantize2): faint pixels below that level are
			// not a difference of kind, only of intensity.
			Image q = b;
			for (int i = 0; i < kBuf * kBuf; ++i)
				q.v[i] = (byte)(((b.v[i] * 3 + 127) / 255) ? 1 : 0);
			a.box();
			b.box();
			q.box();
			uint onlyA = 0, onlyB = 0;
			for (int i = 0; i < kBuf * kBuf; ++i) {
				onlyA += a.v[i] && !q.v[i];
				onlyB += !a.v[i] && q.v[i];
			}
			bool sameShape = !a.empty() && !q.empty() && a.x1 - a.x0 == q.x1 - q.x0 && a.y1 - a.y0 == q.y1 - q.y0;
			for (int y = 0; sameShape && y < a.y1 - a.y0; ++y)
				for (int x = 0; sameShape && x < a.x1 - a.x0; ++x)
					sameShape = (a.v[(a.y0 + y) * kBuf + a.x0 + x] != 0) == (q.v[(q.y0 + y) * kBuf + q.x0 + x] != 0);
			int cls;
			if (!onlyA && !onlyB)
				cls = 0;	// levels
			else if (sameShape)
				cls = 1;	// shift
			else if (a.empty() || q.empty() || a.x1 - a.x0 != q.x1 - q.x0 || a.y1 - a.y0 != q.y1 - q.y0)
				cls = 2;	// width
			else if (onlyA + onlyB <= 3)
				cls = 3;	// stray
			else
				cls = 4;	// topology
			++glyphs[cls];
			for (int f = 0; f < 3; ++f) {
				Graphics::TextPlane pa, pb;
				pa.create(kBuf, kBuf, 1);
				pb.create(kBuf, kBuf, 1);
				for (int y = 0; y < kBuf; ++y)
					for (int x = 0; x < kBuf; ++x) {
						pa.plot(x, y, a.v[y * kBuf + x], 1);
						pb.plot(x, y, b.v[y * kBuf + x], 1);
					}
				Graphics::Surface sa, sb;
				sa.create(kBuf, kBuf, formats[f]);
				sb.create(kBuf, kBuf, formats[f]);
				sa.fillRect(Common::Rect(kBuf, kBuf), formats[f].RGBToColor(pal[0], pal[1], pal[2]));
				sb.fillRect(Common::Rect(kBuf, kBuf), formats[f].RGBToColor(pal[0], pal[1], pal[2]));
				Graphics::TextCompose::composeRows(pa, Common::Rect(kBuf, kBuf), (byte *)sa.getPixels(), sa.pitch, 0, 0, formats[f], pal, Graphics::TextCompose::kBlend);
				Graphics::TextCompose::composeRows(pb, Common::Rect(kBuf, kBuf), (byte *)sb.getPixels(), sb.pitch, 0, 0, formats[f], pal, Graphics::TextCompose::kBlend);
				uint covDiff = 0, screenDiff = 0;
				for (int y = 0; y < kBuf; ++y)
					for (int x = 0; x < kBuf; ++x) {
						covDiff += a.v[y * kBuf + x] != b.v[y * kBuf + x];
						const bool d = f == 2 ? *(const uint32 *)sa.getBasePtr(x, y) != *(const uint32 *)sb.getBasePtr(x, y)
						                      : *(const uint16 *)sa.getBasePtr(x, y) != *(const uint16 *)sb.getBasePtr(x, y);
						screenDiff += d;
					}
				// The text colour has a different value from the background in every format, so a screen pixel differs only where
				// the coverage does; formats that keep fewer bits can merge two coverages into one colour, never the reverse.
				TSM_ASSERT_LESS_THAN_EQUALS(Common::String::format("U+%04X %s", text[t], fmtName[f]).c_str(), screenDiff, covDiff);
				pixels[f][cls] += screenDiff;
				sa.free();
				sb.free();
			}
		}
		if (lib.getVersion().hasPrefix("2.13.")) {
			TS_ASSERT_EQUALS(glyphs[0], 9u);	// the 9 glyphs both faces have differ in intensity only
			TS_ASSERT_EQUALS(glyphs[1] + glyphs[2] + glyphs[3] + glyphs[4], 0u);
		}
		const char *const clsName[5] = { "levels", "shift", "width", "stray", "topology" };
		Common::String rep;
		for (int c = 0; c < 5; ++c)
			rep += Common::String::format(" %s: %u glyphs", clsName[c], glyphs[c]);
		for (int f = 0; f < 3; ++f) {
			rep += Common::String::format("; %s differing pixels", fmtName[f]);
			for (int c = 0; c < 5; ++c)
				rep += Common::String::format(" %s %u", clsName[c], pixels[f][c]);
		}
		TS_WARN(("GOLDEN-INFO lineComposite (FreeType " + lib.getVersion() + "): glyphs by kind:" + rep).c_str());
	}
};
