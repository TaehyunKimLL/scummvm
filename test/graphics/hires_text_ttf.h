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

#include "common/algorithm.h"
#include "common/memstream.h"

#include "graphics/hires_text/font_set.h"
#include "graphics/hires_text/glyph_source.h"
#include "graphics/hires_text/ttf_glyph_source.h"
#include "graphics/hires_text/ttfface.h"

#include "test/graphics/hires_support.h"
#include "test/graphics/hires_ttf_fixture.h"

// A test that needs FreeType is skipped without it. TS_SKIP only throws when exceptions are enabled, so return as well.
#define NEEDS_FREETYPE()                                  \
	do {                                                  \
		if (!Graphics::TtfLibrary::isBuilt()) {           \
			TS_SKIP("no FreeType");                       \
			return;                                       \
		}                                                 \
	} while (0)

namespace {

// What a source or a sized face plotted.
struct Dot {
	int x, y, c;
};

struct Plots {
	Common::Array<Dot> dots;
	static void plot(void *ctx, int16 x, int16 y, uint8 c) {
		Dot d = { x, y, c };
		((Plots *)ctx)->dots.push_back(d);
	}
	int at(int x, int y) const {
		for (uint i = 0; i < dots.size(); ++i)
			if (dots[i].x == x && dots[i].y == y)
				return dots[i].c;
		return 0;
	}
	// Every pixel of the rectangle [x0, x1) x [y0, y1) is @p c, and nothing else was plotted.
	bool isExactly(int x0, int y0, int x1, int y1, int c) const {
		if ((int)dots.size() != (x1 - x0) * (y1 - y0))
			return false;
		for (int y = y0; y < y1; ++y)
			for (int x = x0; x < x1; ++x)
				if (at(x, y) != c)
					return false;
		return true;
	}
};

// A memory stream whose reads can be switched off (a disk that fails after the face is open).
class FailingStream : public Common::MemoryReadStream {
public:
	FailingStream(const byte *data, uint32 size, bool failNow) : Common::MemoryReadStream(data, size), fail(failNow) {}
	uint32 read(void *buf, uint32 n) override {
		if (fail)
			return 0;
		return Common::MemoryReadStream::read(buf, n);
	}
	bool fail;
};

Common::SeekableReadStream *ttfStream() {
	return new Common::MemoryReadStream(kHrTestTTF, sizeof(kHrTestTTF));
}

uint16 be16(const Common::Array<byte> &b, uint32 at) {
	return (uint16)(b[at] << 8 | b[at + 1]);
}

uint32 be32(const Common::Array<byte> &b, uint32 at) {
	return (uint32)be16(b, at) << 16 | be16(b, at + 2);
}

// The offset of the table @p tag of an sfnt in @p b (0: none).
uint32 tableOffset(const Common::Array<byte> &b, const char *tag) {
	const uint n = be16(b, 4);
	for (uint i = 0; i < n; ++i)
		if (!memcmp(&b[12 + 16 * i], tag, 4))
			return be32(b, 12 + 16 * i + 8);
	return 0;
}

} // End of anonymous namespace

class HiResTextTtfTestSuite : public CxxTest::TestSuite {
	struct Lib {
		Graphics::TtfLibrary lib;
		Graphics::TtfFace *face;
		Common::String error;
		explicit Lib(uint32 budget = Graphics::TtfLibrary::kDefaultBudget) : lib(budget), face(nullptr) {}
		bool open(const byte *data, uint32 size, int index = 0, bool whole = false) {
			face = lib.openFace(new Common::MemoryReadStream(data, size), "hrtest", index, whole, error);
			return face != nullptr;
		}
	};

	Graphics::TtfSizedFace *sized(Lib &l, int px, Graphics::HiResHinting h = Graphics::kHiResHintNone, int height = 0, int ascent = 0) {
		return l.lib.sizedFace(l.face, px, h, height, ascent);
	}

public:
	// --- pure helpers ---

	void test_advanceRoundsHalfToEven() {
		// 16.16 px: 6.5 -> 6, 7.5 -> 8, 8.5 -> 8, 0.5 -> 0, 1.5 -> 2, and the neighbours of a tie round to the nearest.
		TS_ASSERT_EQUALS(Graphics::hiResTtfRoundAdvance(0x68000), 6);
		TS_ASSERT_EQUALS(Graphics::hiResTtfRoundAdvance(0x78000), 8);
		TS_ASSERT_EQUALS(Graphics::hiResTtfRoundAdvance(0x88000), 8);
		TS_ASSERT_EQUALS(Graphics::hiResTtfRoundAdvance(0x08000), 0);
		TS_ASSERT_EQUALS(Graphics::hiResTtfRoundAdvance(0x18000), 2);
		TS_ASSERT_EQUALS(Graphics::hiResTtfRoundAdvance(0x68001), 7);
		TS_ASSERT_EQUALS(Graphics::hiResTtfRoundAdvance(0x67fff), 6);
		TS_ASSERT_EQUALS(Graphics::hiResTtfRoundAdvance(0x60000), 6);
		TS_ASSERT_EQUALS(Graphics::hiResTtfRoundAdvance(0), 0);
		TS_ASSERT_EQUALS(Graphics::hiResTtfRoundAdvance(0x100000), 16);
	}

	void test_copyRowsTopDown() {
		// 3 rows of width 2, pitch 4 (two bytes of padding): the rows come out packed.
		const byte src[] = { 1, 2, 9, 9, 3, 4, 9, 9, 5, 6, 9, 9 };
		byte out[6] = { 0 };
		Graphics::hiResTtfCopyRows(src, 3, 2, 4, out);
		const byte want[] = { 1, 2, 3, 4, 5, 6 };
		TS_ASSERT_EQUALS(memcmp(out, want, 6), 0);
	}

	void test_copyRowsBottomUp() {
		// A negative pitch: the memory starts with the bottom row, so the top row is the last in memory. A hand-made bitmap.
		const byte src[] = { 5, 6, 9, 9, 3, 4, 9, 9, 1, 2, 9, 9 };
		byte out[6] = { 0 };
		Graphics::hiResTtfCopyRows(src, 3, 2, -4, out);
		const byte want[] = { 1, 2, 3, 4, 5, 6 };
		TS_ASSERT_EQUALS(memcmp(out, want, 6), 0);
	}

	// --- library and face ---

	void test_libraryStartsAndPinsItsProperties() {
		NEEDS_FREETYPE();
		Graphics::TtfLibrary lib;
		TS_ASSERT(lib.isReady());
		TS_ASSERT(!lib.getVersion().empty());
		TS_ASSERT_EQUALS(lib.getInterpreterVersion(), 40);
		TS_ASSERT_EQUALS(lib.getNoStemDarkening(), 1);
	}

	void test_withoutFreeTypeNothingOpens() {
		if (Graphics::TtfLibrary::isBuilt()) {
			TS_SKIP("FreeType is built");
			return;
		}
		Lib l;
		TS_ASSERT(!l.lib.isReady());
		TS_ASSERT(!l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		TS_ASSERT(!l.error.empty());
		TS_ASSERT(l.error.contains("no FreeType"));
		TS_ASSERT(l.lib.sizedFace(nullptr, 16, Graphics::kHiResHintNone) == nullptr);
		TS_ASSERT_EQUALS(l.lib.getRasterBytes(), 0u);
	}

	void test_opensTrueTypeAndCffFromAStream() {
		NEEDS_FREETYPE();
		Lib a;
		TS_ASSERT(a.open(kHrTestTTF, sizeof(kHrTestTTF)));
		TS_ASSERT_EQUALS(a.face->getFaceCount(), 1);
		Lib b;
		TS_ASSERT(b.open(kHrTestOTF, sizeof(kHrTestOTF)));
	}

	void test_wholeOpenReadsTheFileIntoMemory() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF), 0, true));
		Graphics::TtfSizedFace *s = sized(l, 16);
		TS_ASSERT(s != nullptr);
		TS_ASSERT_EQUALS(s->getAdvance('A'), 8);
	}

	void test_notAFontFailsWithAMessage() {
		NEEDS_FREETYPE();
		const byte junk[64] = { 'n', 'o', 't', ' ', 'a', ' ', 'f', 'o', 'n', 't' };
		Lib l;
		TS_ASSERT(!l.open(junk, sizeof(junk)));
		TS_ASSERT(!l.error.empty());
	}

	void test_collectionIndexSelectsTheFace() {
		NEEDS_FREETYPE();
		Lib l0, l1;
		TS_ASSERT(l0.open(kHrTestTTC, sizeof(kHrTestTTC), 0));
		TS_ASSERT(l1.open(kHrTestTTC, sizeof(kHrTestTTC), 1));
		TS_ASSERT_EQUALS(l0.face->getFaceCount(), 2);
		// 'A' is 6 px wide in face 0 and 2 px in face 1 (the outlines differ, not the advance).
		Plots p0, p1;
		sized(l0, 16)->draw('A', 10, 30, 64, 64, Plots::plot, &p0, nullptr);
		sized(l1, 16)->draw('A', 10, 30, 64, 64, Plots::plot, &p1, nullptr);
		TS_ASSERT_EQUALS(p0.dots.size(), 72u);
		TS_ASSERT_EQUALS(p1.dots.size(), 24u);
	}

	void test_badCollectionIndexNamesTheCount() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(!l.open(kHrTestTTC, sizeof(kHrTestTTC), 5));
		TS_ASSERT_EQUALS(l.error, "face index 5: the file has 2 faces");
		Lib m;
		TS_ASSERT(!m.open(kHrTestTTF, sizeof(kHrTestTTF), 1));
		TS_ASSERT_EQUALS(m.error, "face index 1: the file has 1 faces");
	}

	void test_aFontWithoutAUnicodeCmapIsRefused() {
		NEEDS_FREETYPE();
		// The cmap records say Macintosh Roman (platform 1, encoding 0) instead of Unicode; the font has no glyph names to
		// synthesise a Unicode charmap from (post format 3).
		Common::Array<byte> b(kHrTestTTF, sizeof(kHrTestTTF));
		const uint32 cmap = tableOffset(b, "cmap");
		TS_ASSERT(cmap != 0);
		const uint n = be16(b, cmap + 2);
		for (uint i = 0; i < n; ++i) {
			const uint32 rec = cmap + 4 + 8 * i;
			b[rec] = 0;
			b[rec + 1] = 1;	// platform 1
			b[rec + 2] = 0;
			b[rec + 3] = 0;	// encoding 0
		}
		Lib l;
		TS_ASSERT(!l.open(b.data(), b.size()));
		TS_ASSERT_EQUALS(l.error, "no Unicode cmap");
	}

	void test_aBitmapOnlyFontIsRefused() {
		NEEDS_FREETYPE();
		static const char bdf[] =
			"STARTFONT 2.1\nFONT -test-test-medium-r-normal--8-80-75-75-c-80-iso10646-1\nSIZE 8 75 75\nFONTBOUNDINGBOX 8 8 0 0\n"
			"STARTPROPERTIES 4\nFONT_ASCENT 8\nFONT_DESCENT 0\nCHARSET_REGISTRY \"ISO10646\"\nCHARSET_ENCODING \"1\"\nENDPROPERTIES\n"
			"CHARS 1\nSTARTCHAR A\nENCODING 65\nSWIDTH 1000 0\nDWIDTH 8 0\nBBX 8 8 0 0\nBITMAP\nFF\n81\n81\nFF\n81\n81\n81\n00\nENDCHAR\nENDFONT\n";
		Lib l;
		if (!l.open((const byte *)bdf, sizeof(bdf) - 1)) {
			if (l.error == "not a scalable font")
				return;
			TS_SKIP("this FreeType has no BDF driver");
			return;
		}
		TS_FAIL("a bitmap font opened");
	}

	void test_aStreamThatFailsToReadDoesNotOpen() {
		NEEDS_FREETYPE();
		Graphics::TtfLibrary lib;
		Common::String error;
		TS_ASSERT(lib.openFace(new FailingStream(kHrTestTTF, sizeof(kHrTestTTF), true), "bad", 0, false, error) == nullptr);
		TS_ASSERT(!error.empty());
	}

	void test_aGlyphReadErrorDrawsNothingAndIsRemembered() {
		NEEDS_FREETYPE();
		Graphics::TtfLibrary lib;
		Common::String error;
		FailingStream *stream = new FailingStream(kHrTestTTF, sizeof(kHrTestTTF), false);
		Graphics::TtfFace *face = lib.openFace(stream, "disk", 0, false, error);
		TS_ASSERT(face != nullptr);
		if (!face)
			return;
		Graphics::TtfSizedFace *s = lib.sizedFace(face, 16, Graphics::kHiResHintNone);
		TS_ASSERT(s != nullptr);
		if (!s)
			return;
		stream->fail = true;	// the disk goes away after the open
		Plots p;
		// Reads are cached by FreeType's stream layer only per frame: the glyph table is read when the glyph loads.
		TS_ASSERT(!s->draw('A', 10, 30, 64, 64, Plots::plot, &p, nullptr));
		TS_ASSERT(p.dots.empty());
		TS_ASSERT_EQUALS(s->getFailedCount(), 1u);
		TS_ASSERT_EQUALS(s->getAdvance('A'), 0);
		// Remembered: another try does not load again, and the warning is given once per face.
		const uint32 loads = s->getAdvanceLoads();
		TS_ASSERT(!s->draw('A', 10, 30, 64, 64, Plots::plot, &p, nullptr));
		TS_ASSERT_EQUALS(s->getFailedCount(), 1u);
		TS_ASSERT_EQUALS(s->getAdvanceLoads(), loads);
		s->draw('Q', 10, 30, 64, 64, Plots::plot, &p, nullptr);
		Common::Array<Common::String> w;
		lib.takeWarnings(w);
		TS_ASSERT_EQUALS(w.size(), 1u);
		if (w.size())
			TS_ASSERT(w[0].contains("disk"));
		lib.takeWarnings(w);
		TS_ASSERT_EQUALS(w.size(), 1u);	// nothing new
	}

	void test_aBrokenGlyphIsAFailedGlyphOnly() {
		NEEDS_FREETYPE();
		// Glyph 3 ('A') gets an impossible contour count; the others still draw.
		Common::Array<byte> b(kHrTestTTF, sizeof(kHrTestTTF));
		const uint32 head = tableOffset(b, "head"), loca = tableOffset(b, "loca"), glyf = tableOffset(b, "glyf");
		TS_ASSERT(head && loca && glyf);
		const bool longLoca = be16(b, head + 50) != 0;
		const uint32 off = longLoca ? be32(b, loca + 4 * 3) : (uint32)be16(b, loca + 2 * 3) * 2;
		b[glyf + off] = 0x7f;
		b[glyf + off + 1] = 0xff;
		Lib l;
		TS_ASSERT(l.open(b.data(), b.size()));
		Graphics::TtfSizedFace *s = sized(l, 16);
		TS_ASSERT(s != nullptr);
		Plots a, i;
		TS_ASSERT(!s->draw('A', 10, 30, 64, 64, Plots::plot, &a, nullptr));
		TS_ASSERT(a.dots.empty());
		TS_ASSERT_EQUALS(s->getAdvance('A'), 0);
		TS_ASSERT(s->draw('I', 10, 30, 64, 64, Plots::plot, &i, nullptr));
		TS_ASSERT_EQUALS(i.dots.size(), 24u);
		TS_ASSERT_EQUALS(s->getFailedCount(), 1u);
	}

	// One log line per sized face when it is created (P10 3.7); asking again for the same sized face logs nothing.
	void test_aSizedFaceIsLoggedOnceWhenCreated() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		l.face->setFileName("HRTEST.ttf");
		l.lib.setKeepLogLines(true);
		Common::Array<Common::String> lines;
		l.lib.takeLogLines(lines);
		TS_ASSERT(lines.empty());	// opening a face is not a sized face
		Graphics::TtfSizedFace *s = sized(l, 16, Graphics::kHiResHintLight, 18, 15);
		TS_ASSERT(s != nullptr);
		l.lib.takeLogLines(lines);
		TS_ASSERT_EQUALS(lines.size(), 1u);
		if (lines.size()) {
			const Common::String want = "Hi-res text: face hrtest = HRTEST.ttf #0 16 px (light hinting, ascent 15, height 18, FreeType " +
			                            l.lib.getVersion() + ")";
			TS_ASSERT_EQUALS(lines[0], want);
		}
		TS_ASSERT(sized(l, 16, Graphics::kHiResHintLight, 18, 15) == s);
		lines.clear();
		l.lib.takeLogLines(lines);
		TS_ASSERT(lines.empty());
		sized(l, 16, Graphics::kHiResHintNone, 18, 15);	// another hinting: another sized face
		l.lib.takeLogLines(lines);
		TS_ASSERT_EQUALS(lines.size(), 1u);
	}

	// Production keeps no log lines: they only go to debug().
	void test_theLogLinesAreNotKeptUnlessAskedFor() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		TS_ASSERT(sized(l, 16) != nullptr);
		Common::Array<Common::String> lines;
		l.lib.takeLogLines(lines);
		TS_ASSERT(lines.empty());
	}

	// The library warns about a glyph that fails at draw time, after any build; HiResFaceCache::takeTtfWarnings hands the line out
	// once (the engines report it from getFontSet()/glyph(), not only from a build).
	void test_aGlyphFailureWarningIsTakenThroughTheFaceCacheOnce() {
		NEEDS_FREETYPE();
		const Common::Array<byte> b = HiResTest::brokenATtf();
		HiResTest::MemoryFiles files;
		files.addBytes("data/fx/BAD.ttf", b.data(), b.size());
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFaceRef ref;
		ref.name = "bad";
		ref.data = true;
		ref.path = Common::Path("fx/BAD.ttf", '/');
		Common::Array<Common::String> w, out;
		Graphics::TtfFace *face = cache.getTtf(ref, Graphics::kHiResLoadAuto, w);
		TS_ASSERT(face != nullptr);
		if (!face)
			return;
		cache.takeTtfWarnings(out);
		TS_ASSERT(out.empty());	// nothing before a glyph fails
		Graphics::TtfSizedFace *s = cache.getTtfLibrary()->sizedFace(face, 16, Graphics::kHiResHintNone);
		Plots p;
		TS_ASSERT(!s->draw('A', 10, 30, 64, 64, Plots::plot, &p, nullptr));
		cache.takeTtfWarnings(out);
		TS_ASSERT_EQUALS(out.size(), 1u);
		if (out.size())
			TS_ASSERT(out[0].contains("glyph") && out[0].contains("draws nothing"));
		out.clear();
		cache.takeTtfWarnings(out);
		TS_ASSERT(out.empty());	// handed out once
	}

	// A failed glyph advances the source's missing advance, like a glyph the face lacks (rev 7); a face's own answer stays 0.
	void test_aFailedGlyphAdvancesTheMissingAdvance() {
		NEEDS_FREETYPE();
		Common::Array<byte> b(kHrTestTTF, sizeof(kHrTestTTF));
		const uint32 head = tableOffset(b, "head"), loca = tableOffset(b, "loca"), glyf = tableOffset(b, "glyf");
		const bool longLoca = be16(b, head + 50) != 0;
		const uint32 off = longLoca ? be32(b, loca + 4 * 3) : (uint32)be16(b, loca + 2 * 3) * 2;
		b[glyf + off] = 0x7f;
		b[glyf + off + 1] = 0xff;
		Lib l;
		TS_ASSERT(l.open(b.data(), b.size()));
		Graphics::TtfSizedFace *s = sized(l, 16);
		Graphics::TtfGlyphSource src(s, 7);
		TS_ASSERT_EQUALS(src.getAdvance('A'), 7);	// the first ask finds the failure
		TS_ASSERT_EQUALS(src.getAdvance('A'), 7);	// and so does every later one
		TS_ASSERT_EQUALS(s->getAdvance('A'), 0);
		TS_ASSERT(s->isFailed('A'));
		TS_ASSERT(!s->isFailed('I'));
		TS_ASSERT_EQUALS(src.getAdvance('I'), s->getAdvance('I'));
		Graphics::TtfGlyphSource zero(s);
		TS_ASSERT_EQUALS(zero.getAdvance('A'), 0);	// a TrueType source's own missing advance is 0
	}

	// --- sized faces ---

	void test_theSameArgumentsGiveTheSameSizedFace() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *a = sized(l, 16), *b = sized(l, 16), *c = sized(l, 18);
		TS_ASSERT(a != nullptr);
		TS_ASSERT(a == b);
		TS_ASSERT(a != c);
		TS_ASSERT(a != sized(l, 16, Graphics::kHiResHintNormal));
		TS_ASSERT(a != sized(l, 16, Graphics::kHiResHintNone, 20));
		TS_ASSERT(a != sized(l, 16, Graphics::kHiResHintNone, 16, 12));
		TS_ASSERT_EQUALS(a->getPixelSize(), 16);
	}

	void test_aSizedFaceRefusesASizeItCannotDraw() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		TS_ASSERT(sized(l, 0) == nullptr);
		TS_ASSERT(sized(l, 3) == nullptr);
		TS_ASSERT(sized(l, 5000) == nullptr);
		TS_ASSERT(sized(l, 4) != nullptr);
	}

	void test_maxCellWidthIsNotFreeTypesMaxAdvance() {
		NEEDS_FREETYPE();
		// The font has an em dash twice the em wide, so max_advance is 32 px at 16: the cell is still 16 (and 20 at 20).
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		TS_ASSERT_EQUALS(sized(l, 16)->getMaxCellWidth(), 16);
		TS_ASSERT_EQUALS(sized(l, 20)->getMaxCellWidth(), 20);
		TS_ASSERT_EQUALS(sized(l, 12)->getMaxCellWidth(), 12);
	}

	void test_cellHeightAndAscentOverrides() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16, Graphics::kHiResHintNone, 20, 12);
		TS_ASSERT_EQUALS(s->getCellHeight(), 20);
		TS_ASSERT_EQUALS(s->getAscent(), 12);
		TS_ASSERT_EQUALS(s->getDescent(), 8);
		TS_ASSERT_EQUALS(sized(l, 16, Graphics::kHiResHintNone, 16, 99)->getAscent(), 16);	// clamped to the cell
		TS_ASSERT_EQUALS(sized(l, 16)->getCellHeight(), 16);	// height 0 is the pixel size
	}

	void test_chosenAscentIsMkfontsOnTheTestFont() {
		NEEDS_FREETYPE();
		// choose_ascent() of svf-fonts-open 0a7f037 on HRTEST.ttf/.otf, Pillow 10.2.0 (tools/korean/dump_ttf_ascent.py; Pillow's
		// getmetrics here: 16 px (14, 5), 18 (16, 6), 12 (11, 4), 24 (21, 8), 32 (28, 10), 10 (9, 4), 20 (18, 7)): the line is
		// taller than the cell, so the Hangul box (the tall U+BDC1, the deep U+D759) decides. The CFF face hints differently.
		struct Row { int px, cell, ttf, otf; };
		const Row rows[] = {
			{ 16, 16, 15, 15 }, { 16, 14, 14, 14 }, { 16, 24, 14, 14 }, { 18, 18, 17, 17 }, { 12, 12, 11, 12 },
			{ 24, 24, 22, 23 }, { 32, 32, 30, 30 }, { 10, 10, 9, 10 }, { 20, 16, 16, 16 },
		};
		Lib t, o;
		TS_ASSERT(t.open(kHrTestTTF, sizeof(kHrTestTTF)));
		TS_ASSERT(o.open(kHrTestOTF, sizeof(kHrTestOTF)));
		for (uint i = 0; i < ARRAYSIZE(rows); ++i) {
			const Common::String what = Common::String::format("%d px, cell %d", rows[i].px, rows[i].cell);
			Graphics::TtfSizedFace *a = t.lib.sizedFace(t.face, rows[i].px, Graphics::kHiResHintNormal, rows[i].cell);
			Graphics::TtfSizedFace *b = o.lib.sizedFace(o.face, rows[i].px, Graphics::kHiResHintNormal, rows[i].cell);
			TSM_ASSERT_EQUALS(("ttf " + what).c_str(), a->getAscent(), rows[i].ttf);
			TSM_ASSERT_EQUALS(("otf " + what).c_str(), b->getAscent(), rows[i].otf);
			TSM_ASSERT_EQUALS(("descent " + what).c_str(), a->getDescent(), rows[i].cell - rows[i].ttf);
		}
	}

	void test_advanceIsTheLinearAdvanceRoundedHalfToEven() {
		NEEDS_FREETYPE();
		// e 6.5 px -> 6, f 7.5 -> 8, h 8.5 -> 8; hinted advances would be 7, 8, 9 (round half up). Whatever the hinting.
		Lib t, o;
		TS_ASSERT(t.open(kHrTestTTF, sizeof(kHrTestTTF)));
		TS_ASSERT(o.open(kHrTestOTF, sizeof(kHrTestOTF)));
		const Graphics::HiResHinting hints[] = { Graphics::kHiResHintNormal, Graphics::kHiResHintLight, Graphics::kHiResHintNone };
		for (int h = 0; h < 3; ++h) {
			Graphics::TtfSizedFace *s = sized(t, 16, hints[h]), *c = sized(o, 16, hints[h]);
			TS_ASSERT_EQUALS(s->getAdvance('e'), 6);
			TS_ASSERT_EQUALS(s->getAdvance('f'), 8);
			TS_ASSERT_EQUALS(s->getAdvance('h'), 8);
			TS_ASSERT_EQUALS(s->getAdvance('A'), 8);
			TS_ASSERT_EQUALS(s->getAdvance('I'), 6);
			TS_ASSERT_EQUALS(s->getAdvance(0xAC00), 16);
			TS_ASSERT_EQUALS(s->getAdvance(0x2014), 32);
			TS_ASSERT_EQUALS(c->getAdvance('e'), 6);
			TS_ASSERT_EQUALS(c->getAdvance('f'), 8);
			TS_ASSERT_EQUALS(c->getAdvance('h'), 8);
		}
	}

	void test_advancesFillWithoutRasterising() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		const uint32 cps[] = { 'A', 'Q', 'g', 'j', 'y', 'e', 'f', 'h', 0xAC00, 0xD55C };
		for (uint pass = 0; pass < 2; ++pass)
			for (uint i = 0; i < ARRAYSIZE(cps); ++i)
				s->getAdvance(cps[i]);
		TS_ASSERT_EQUALS(s->getRenderCount(), 0u);
		TS_ASSERT_EQUALS(s->getAdvanceLoads(), (uint32)ARRAYSIZE(cps));	// the second pass came from the map
		TS_ASSERT_EQUALS(s->getCachedBytes(), 0u);
	}

	void test_aCodePointTheFaceLacksHasNoGlyphAndNoAdvance() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		TS_ASSERT(s->has('A'));
		TS_ASSERT(s->has(0x20));
		TS_ASSERT(!s->has(0x10FFF0));
		TS_ASSERT(!s->has(0xAC01));
		TS_ASSERT(!s->has(0xD800));
		TS_ASSERT(!s->has(0x110000));
		TS_ASSERT_EQUALS(s->getAdvance(0xAC01), 0);
		Plots p;
		TS_ASSERT(!s->draw(0xAC01, 10, 30, 64, 64, Plots::plot, &p, nullptr));
		TS_ASSERT(!s->draw(0x10FFF0, 10, 30, 64, 64, Plots::plot, &p, nullptr));
		TS_ASSERT(p.dots.empty());
		// .notdef is not loaded: not for an advance, not for a draw.
		TS_ASSERT_EQUALS(s->getRenderCount(), 0u);
		TS_ASSERT_EQUALS(s->getAdvanceLoads(), 0u);
		TS_ASSERT_EQUALS(l.face->glyphIndex(0xAC01), 0u);
		TS_ASSERT(l.face->glyphIndex('A') != 0u);
	}

	// --- pixels (the test font is rectangles on a 100 unit grid: exact with hinting none) ---

	void test_aGridRectangleDrawsExactly() {
		NEEDS_FREETYPE();
		// 'I': x 200..400, y 0..1200 units = columns 2-3, 12 rows above the baseline, at 16 px.
		Lib t, o;
		TS_ASSERT(t.open(kHrTestTTF, sizeof(kHrTestTTF)));
		TS_ASSERT(o.open(kHrTestOTF, sizeof(kHrTestOTF)));
		Graphics::TtfFace *faces[] = { t.face, o.face };
		Graphics::TtfLibrary *libs[] = { &t.lib, &o.lib };
		for (int k = 0; k < 2; ++k) {
			Graphics::TtfSizedFace *s = libs[k]->sizedFace(faces[k], 16, Graphics::kHiResHintNone);
			Plots p;
			TS_ASSERT(s->draw('I', 10, 30, 64, 64, Plots::plot, &p, nullptr));
			TSM_ASSERT(k ? "otf" : "ttf", p.isExactly(12, 18, 14, 30, 255));
			// 2P: the same rectangle on a 32 px em: columns 4-7, 24 rows.
			Graphics::TtfSizedFace *s2 = libs[k]->sizedFace(faces[k], 32, Graphics::kHiResHintNone);
			Plots q;
			TS_ASSERT(s2->draw('I', 10, 40, 64, 64, Plots::plot, &q, nullptr));
			TSM_ASSERT(k ? "otf 2P" : "ttf 2P", q.isExactly(14, 16, 18, 40, 255));
		}
	}

	void test_aGridRectangleIsExactUnderNormalHintingToo() {
		NEEDS_FREETYPE();
		// The TrueType glyphs carry no instructions: the interpreter moves nothing that is on the grid.
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Plots p, q;
		sized(l, 16, Graphics::kHiResHintNormal)->draw(0x3163, 10, 30, 64, 64, Plots::plot, &p, nullptr);
		TS_ASSERT(p.isExactly(17, 17, 19, 30, 255));	// x 700..900: columns 7-8; y 0..1300: 13 rows
		sized(l, 16, Graphics::kHiResHintLight)->draw(0x3163, 10, 30, 64, 64, Plots::plot, &q, nullptr);
		TS_ASSERT_EQUALS(q.dots.size(), 26u);
	}

	void test_inkIsPlacedByTheGlyphsOwnBearings() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		// 'J' has a negative left bearing: x -200..400 is the columns pen-2 .. pen+3, over the previous glyph.
		Plots j;
		s->draw('J', 10, 30, 64, 64, Plots::plot, &j, nullptr);
		TS_ASSERT(j.isExactly(8, 18, 14, 30, 255));
		// The combining mark (x -300..200, y 1300..1500): columns pen-3 .. pen+1, rows 13 and 14 above the baseline.
		Plots m;
		s->draw(0x301, 10, 30, 64, 64, Plots::plot, &m, nullptr);
		TS_ASSERT(m.isExactly(7, 15, 12, 17, 255));
	}

	void test_inkIsNotClippedToTheCellButToTheAreaAndTheClip() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16, Graphics::kHiResHintNone, 8, 6);	// a cell 8 rows tall: the 12 row glyph is not cut
		Plots p;
		s->draw('I', 10, 30, 64, 64, Plots::plot, &p, nullptr);
		TS_ASSERT_EQUALS(p.dots.size(), 24u);
		// The area: x 12 is outside an area 12 wide, so one column is left.
		Plots narrow;
		s->draw('I', 10, 30, 13, 64, Plots::plot, &narrow, nullptr);
		TS_ASSERT_EQUALS(narrow.dots.size(), 12u);
		// The clip rectangle (right and bottom exclusive).
		Plots clipped;
		const Common::Rect clip(13, 20, 40, 25);
		s->draw('I', 10, 30, 64, 64, Plots::plot, &clipped, &clip);
		TS_ASSERT(clipped.isExactly(13, 20, 14, 25, 255));
		// Above and left of the area: nothing plotted outside it, no wrap.
		Plots off;
		s->draw('I', -20, 5, 64, 64, Plots::plot, &off, nullptr);
		TS_ASSERT(off.dots.empty());
	}

	// --- the raster cache ---

	void test_aSpaceIsCachedEmpty() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		Plots p;
		TS_ASSERT(s->draw(' ', 10, 30, 64, 64, Plots::plot, &p, nullptr));
		TS_ASSERT(s->draw(' ', 10, 30, 64, 64, Plots::plot, &p, nullptr));
		TS_ASSERT(p.dots.empty());
		TS_ASSERT_EQUALS(s->getRenderCount(), 1u);
		TS_ASSERT(s->getCachedBytes() > 0u);	// the entry's bookkeeping counts
	}

	void test_aCachedGlyphIsNotRenderedAgain() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		Plots a, b;
		s->draw('A', 10, 30, 64, 64, Plots::plot, &a, nullptr);
		s->draw('A', 20, 40, 64, 64, Plots::plot, &b, nullptr);
		TS_ASSERT_EQUALS(s->getRenderCount(), 1u);
		TS_ASSERT_EQUALS(a.dots.size(), b.dots.size());
		TS_ASSERT_EQUALS(l.lib.getRasterBytes(), s->getCachedBytes());
	}

	void test_theBudgetEvictsTheLeastRecentlyUsed() {
		NEEDS_FREETYPE();
		Lib l(400);
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		const uint32 cps[] = { 'A', 'Q', 'g', 'j', 'y', 'e', 'f', 'h' };
		for (uint i = 0; i < ARRAYSIZE(cps); ++i) {
			Plots p;
			TS_ASSERT(s->draw(cps[i], 10, 30, 64, 64, Plots::plot, &p, nullptr));
			TS_ASSERT(!p.dots.empty());
			TS_ASSERT(l.lib.getRasterBytes() <= 400u);
		}
		TS_ASSERT_EQUALS(s->getRenderCount(), (uint32)ARRAYSIZE(cps));
		Plots again;
		s->draw('A', 10, 30, 64, 64, Plots::plot, &again, nullptr);	// the oldest is gone: rendered again, same pixels
		TS_ASSERT_EQUALS(s->getRenderCount(), (uint32)ARRAYSIZE(cps) + 1);
		TS_ASSERT_EQUALS(again.dots.size(), 72u);
		// The last one drawn is still there.
		Plots recent;
		s->draw('A', 10, 30, 64, 64, Plots::plot, &recent, nullptr);
		TS_ASSERT_EQUALS(s->getRenderCount(), (uint32)ARRAYSIZE(cps) + 1);
	}

	void test_aGlyphBiggerThanTheBudgetIsDrawnButNotCached() {
		NEEDS_FREETYPE();
		Lib l(100);
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		Plots p;
		TS_ASSERT(s->draw(0xAC00, 10, 30, 64, 64, Plots::plot, &p, nullptr));	// 12 x 14 = 168 bytes of coverage
		TS_ASSERT_EQUALS(p.dots.size(), 168u);
		TS_ASSERT_EQUALS(l.lib.getRasterBytes(), 0u);
		Plots q;
		s->draw(0xAC00, 10, 30, 64, 64, Plots::plot, &q, nullptr);
		TS_ASSERT_EQUALS(s->getRenderCount(), 2u);
		TS_ASSERT_EQUALS(q.dots.size(), 168u);
	}

	void test_oneBudgetCoversEverySizedFaceOfALibrary() {
		NEEDS_FREETYPE();
		Lib l(700);
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *a = sized(l, 16), *b = sized(l, 18);
		const uint32 cps[] = { 'A', 'Q', 'g', 'j' };
		for (uint i = 0; i < ARRAYSIZE(cps); ++i) {
			Plots p;
			a->draw(cps[i], 10, 30, 64, 64, Plots::plot, &p, nullptr);
		}
		TS_ASSERT_EQUALS(a->getRenderCount(), 4u);
		for (uint i = 0; i < ARRAYSIZE(cps); ++i) {
			Plots p;
			b->draw(cps[i], 10, 30, 64, 64, Plots::plot, &p, nullptr);
		}
		TS_ASSERT(l.lib.getRasterBytes() <= 700u);
		TS_ASSERT_EQUALS(l.lib.getRasterBytes(), a->getCachedBytes() + b->getCachedBytes());
		// The second face's glyphs pushed the first's out: drawing them again renders again.
		Plots p;
		a->draw('A', 10, 30, 64, 64, Plots::plot, &p, nullptr);
		TS_ASSERT(a->getRenderCount() > 4u);
	}

	void test_aSmallerBudgetTrimsTheCache() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		const uint32 cps[] = { 'A', 'Q', 'g', 'j', 'y' };
		for (uint i = 0; i < ARRAYSIZE(cps); ++i) {
			Plots p;
			s->draw(cps[i], 10, 30, 64, 64, Plots::plot, &p, nullptr);
		}
		TS_ASSERT(l.lib.getRasterBytes() > 300u);
		l.lib.setBudget(300);
		TS_ASSERT_EQUALS(l.lib.getBudget(), 300u);
		TS_ASSERT(l.lib.getRasterBytes() <= 300u);
	}

	void test_libraryDiesWithItsFacesInOrder() {
		NEEDS_FREETYPE();
		// Sized faces, then faces, then the library: ASan sees a use after free here, if any.
		Graphics::TtfLibrary *lib = new Graphics::TtfLibrary();
		Common::String error;
		Graphics::TtfFace *a = lib->openFace(ttfStream(), "a", 0, false, error);
		Graphics::TtfFace *b = lib->openFace(new Common::MemoryReadStream(kHrTestTTC, sizeof(kHrTestTTC)), "b", 1, true, error);
		TS_ASSERT(a && b);
		for (int px = 8; px <= 24; px += 4) {
			Plots p;
			lib->sizedFace(a, px, Graphics::kHiResHintNone)->draw('A', 10, 30, 64, 64, Plots::plot, &p, nullptr);
			lib->sizedFace(b, px, Graphics::kHiResHintLight)->draw('A', 10, 30, 64, 64, Plots::plot, &p, nullptr);
		}
		delete lib;
	}


	// --- review round (T2 review, Opus and opencode): the rules the first suite could not tell apart ---

	// Pillow's metrics at sizes where the line is not a whole number of pixels (1400 * 13 / 1600 = 11.375): choose_ascent() of
	// mkfont 0a7f037 on HRTEST.ttf/.otf (tools/korean/dump_ttf_ascent.py ascent).
	void test_chosenAscentAtSizesWithAFractionalLine() {
		NEEDS_FREETYPE();
		struct Row { int px, cell, ttf, otf; };
		const Row rows[] = { { 13, 13, 12, 13 }, { 13, 15, 12, 13 }, { 15, 13, 13, 13 }, { 15, 15, 14, 15 } };
		Lib t, o;
		TS_ASSERT(t.open(kHrTestTTF, sizeof(kHrTestTTF)));
		TS_ASSERT(o.open(kHrTestOTF, sizeof(kHrTestOTF)));
		for (uint i = 0; i < ARRAYSIZE(rows); ++i) {
			const Common::String what = Common::String::format("%d px, cell %d", rows[i].px, rows[i].cell);
			TSM_ASSERT_EQUALS(("ttf " + what).c_str(), t.lib.sizedFace(t.face, rows[i].px, Graphics::kHiResHintNormal, rows[i].cell)->getAscent(), rows[i].ttf);
			TSM_ASSERT_EQUALS(("otf " + what).c_str(), o.lib.sizedFace(o.face, rows[i].px, Graphics::kHiResHintNormal, rows[i].cell)->getAscent(), rows[i].otf);
		}
	}

	// A face with none of the Hangul probes is a Latin face: mkfont --latin, choose_ascent(font, cell, latin=True): when the ink
	// of AQgjy is taller than the cell the capital top goes to the cell top (and the cell is not cut at the font's descent).
	void test_aFaceWithoutHangulUsesTheLatinRule() {
		NEEDS_FREETYPE();
		struct Row { int px, cell, want; };
		const Row rows[] = {
			{ 12, 8, 8 }, { 12, 12, 9 }, { 12, 14, 10 }, { 12, 16, 11 }, { 12, 18, 11 }, { 12, 24, 11 },
			{ 16, 8, 8 }, { 16, 12, 12 }, { 16, 14, 12 }, { 16, 16, 12 }, { 16, 18, 13 }, { 16, 24, 14 },
			{ 20, 8, 8 }, { 20, 12, 12 }, { 20, 14, 14 }, { 20, 16, 15 }, { 20, 18, 15 }, { 20, 24, 17 },
		};
		Lib l;
		TS_ASSERT(l.open(kHrLatinTTF, sizeof(kHrLatinTTF)));
		for (uint i = 0; i < ARRAYSIZE(rows); ++i) {
			const Common::String what = Common::String::format("%d px, cell %d", rows[i].px, rows[i].cell);
			TSM_ASSERT_EQUALS(what.c_str(), l.lib.sizedFace(l.face, rows[i].px, Graphics::kHiResHintNormal, rows[i].cell)->getAscent(), rows[i].want);
		}
	}

	// HRPART lacks two probe syllables and has a .notdef taller and deeper than every glyph: a probe that drew glyph 0 for them
	// would count it. Its 'Q' is taller than any syllable and its line is 26 px, so the CJK probe's ink is not the Hangul box (rows 16/20 and up). (mkfont 0a7f037,
	// choose_ascent(font, cell), non-latin: the font has a Hangul box.)
	void test_theProbesSkipNotdefAndMeasureTheCjkInk() {
		NEEDS_FREETYPE();
		struct Row { int px, cell, want; };
		const Row rows[] = {
			{ 16, 12, 12 }, { 16, 14, 14 }, { 16, 16, 15 }, { 16, 18, 15 }, { 16, 20, 17 }, { 16, 22, 18 }, { 16, 24, 19 },
			{ 20, 14, 14 }, { 20, 20, 19 }, { 20, 26, 22 }, { 20, 28, 23 }, { 20, 32, 25 },
		};
		Lib l;
		TS_ASSERT(l.open(kHrPartTTF, sizeof(kHrPartTTF)));
		for (uint i = 0; i < ARRAYSIZE(rows); ++i) {
			const Common::String what = Common::String::format("%d px, cell %d", rows[i].px, rows[i].cell);
			TSM_ASSERT_EQUALS(what.c_str(), l.lib.sizedFace(l.face, rows[i].px, Graphics::kHiResHintNormal, rows[i].cell)->getAscent(), rows[i].want);
		}
	}

	// FT_Activate_Size before every load (3.2): another size of the same face was used last.
	void test_aSizedFaceDrawsAtItsOwnSizeAfterAnotherWasUsed() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *a = sized(l, 16), *b = sized(l, 32);	// b is the active size now
		Plots big, small;
		TS_ASSERT(b->draw('A', 10, 60, 128, 128, Plots::plot, &big, nullptr));
		TS_ASSERT(a->draw('A', 10, 30, 64, 64, Plots::plot, &small, nullptr));
		TS_ASSERT(small.isExactly(11, 18, 17, 30, 255));	// x 100..700 units at 16 px: columns 1-6, 12 rows
		TS_ASSERT_EQUALS(big.dots.size(), 24u * 12u);
		// and the other way round, with a glyph not drawn yet
		Plots again;
		TS_ASSERT(b->draw('I', 10, 60, 128, 128, Plots::plot, &again, nullptr));
		Plots smallI;
		TS_ASSERT(a->draw('I', 10, 30, 64, 64, Plots::plot, &smallI, nullptr));
		TS_ASSERT(smallI.isExactly(12, 18, 14, 30, 255));
		TS_ASSERT_EQUALS(again.dots.size(), 4u * 24u);
	}

	void test_anAdvanceIsAskedAtTheFacesOwnSizeAfterAnotherWasUsed() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *a = sized(l, 16), *b = sized(l, 32);
		TS_ASSERT_EQUALS(b->getAdvance('f'), 15);	// 7.5 px at 16: 15 px at 32
		TS_ASSERT_EQUALS(a->getAdvance('f'), 8);
		TS_ASSERT_EQUALS(b->getAdvance('h'), 17);
		TS_ASSERT_EQUALS(a->getAdvance('h'), 8);
		TS_ASSERT_EQUALS(a->getAdvance('A'), 8);
		TS_ASSERT_EQUALS(b->getAdvance('A'), 16);
	}

	// A cache hit makes the glyph the most recently used: the budget then drops the one nobody asked for.
	void test_aCacheHitIsTheMostRecentlyUsed() {
		NEEDS_FREETYPE();
		Lib l(400);
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		Plots p;
		s->draw('A', 10, 30, 64, 64, Plots::plot, &p, nullptr);	// 120 bytes
		s->draw('Q', 10, 30, 64, 64, Plots::plot, &p, nullptr);	// 132
		s->draw('g', 10, 30, 64, 64, Plots::plot, &p, nullptr);	// 103: 355 in all
		TS_ASSERT_EQUALS(s->getRenderCount(), 3u);
		s->draw('A', 10, 30, 64, 64, Plots::plot, &p, nullptr);	// a hit: A is the newest, Q the oldest
		TS_ASSERT_EQUALS(s->getRenderCount(), 3u);
		s->draw('j', 10, 30, 64, 64, Plots::plot, &p, nullptr);	// 78 more: one glyph has to go
		TS_ASSERT_EQUALS(s->getRenderCount(), 4u);
		s->draw('A', 10, 30, 64, 64, Plots::plot, &p, nullptr);
		TS_ASSERT_EQUALS(s->getRenderCount(), 4u);	// A stayed
		s->draw('Q', 10, 30, 64, 64, Plots::plot, &p, nullptr);
		TS_ASSERT_EQUALS(s->getRenderCount(), 5u);	// Q went
	}

	// `light` is FT_LOAD_TARGET_LIGHT, not the default: 'k' has stem edges off the pixel grid (x 130..370 units, y 0..1250 at 16 px)
	// that the light hinter moves and normal hinting does not (or not the same way).
	void test_lightHintingLoadsDifferentlyFromNormal() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Plots n, li;
		sized(l, 16, Graphics::kHiResHintNormal)->draw('k', 10, 30, 64, 64, Plots::plot, &n, nullptr);
		sized(l, 16, Graphics::kHiResHintLight)->draw('k', 10, 30, 64, 64, Plots::plot, &li, nullptr);
		bool same = n.dots.size() == li.dots.size();
		for (uint i = 0; same && i < n.dots.size(); ++i)
			same = n.dots[i].x == li.dots[i].x && n.dots[i].y == li.dots[i].y && n.dots[i].c == li.dots[i].c;
		TS_ASSERT(!same);
	}

	// A hostile outline (a 320 px square at 16 px) is a failed glyph, not an allocation of its size.
	void test_aGlyphBitmapBeyondTheCapIsAFailedGlyph() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		Plots p;
		TS_ASSERT(!s->draw('Z', 10, 30, 64, 64, Plots::plot, &p, nullptr));
		TS_ASSERT(p.dots.empty());
		TS_ASSERT_EQUALS(s->getFailedCount(), 1u);
		TS_ASSERT_EQUALS(s->getRenderCount(), 1u);
		TS_ASSERT_EQUALS(l.lib.getRasterBytes(), 0u);
		Common::Array<Common::String> w;
		l.lib.takeWarnings(w);
		TS_ASSERT_EQUALS(w.size(), 1u);
		TS_ASSERT(s->draw('I', 10, 30, 64, 64, Plots::plot, &p, nullptr));
	}

	// Failure at render (rev 7, task 11b): an advance once answered does not change, so a glyph measured before it failed at
	// render keeps its advance and draws nothing; one that fails before its advance was asked advances the missing advance.
	void test_aRenderFailureKeepsAnAnsweredAdvance() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		Graphics::TtfGlyphSource src(s, 7);
		const int measured = src.getAdvance('Z');
		TS_ASSERT(measured != 7 && measured > 0);
		Plots p;
		TS_ASSERT(!s->draw('Z', 10, 30, 64, 64, Plots::plot, &p, nullptr));
		TS_ASSERT(p.dots.empty());
		TS_ASSERT(s->isFailed('Z'));
		TS_ASSERT_EQUALS(src.getAdvance('Z'), measured);
		TS_ASSERT_EQUALS(s->getAdvance('Z'), measured);
		// Failing at render before any advance was asked: the missing advance, and it stays.
		Lib l2;
		TS_ASSERT(l2.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s2 = sized(l2, 16);
		Graphics::TtfGlyphSource src2(s2, 7);
		TS_ASSERT(!s2->draw('Z', 10, 30, 64, 64, Plots::plot, &p, nullptr));
		TS_ASSERT_EQUALS(src2.getAdvance('Z'), 7);
		TS_ASSERT_EQUALS(src2.getAdvance('Z'), 7);
	}

	// --- TtfGlyphSource: the source contract ---

	void test_sourceMetricsAreTheSizedFaces() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfGlyphSource src(sized(l, 16, Graphics::kHiResHintNormal, 16));
		TS_ASSERT_EQUALS(src.getAscent(), 15);
		TS_ASSERT_EQUALS(src.getDescent(), 1);
		TS_ASSERT_EQUALS(src.getCellHeight(), 16);
		TS_ASSERT_EQUALS(src.getMaxCellWidth(), 16);
		TS_ASSERT(src.isCoverage());
		TS_ASSERT_EQUALS(src.getFaceCount(), 1u);
		TS_ASSERT_EQUALS(src.getFaceBpp(0), 8u);
		TS_ASSERT_EQUALS(src.getFaceStatus(0), 0);
		TS_ASSERT(src.getSvfRun() == nullptr);
		TS_ASSERT_EQUALS(src.getMissingAdvance(), 0);
	}

	void test_sourceAdvanceAndMarks() {
		NEEDS_FREETYPE();
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfGlyphSource src(sized(l, 16, Graphics::kHiResHintNormal), 5);
		TS_ASSERT_EQUALS(src.getAdvance('A'), 8);
		TS_ASSERT_EQUALS(src.getAdvance('e'), 6);
		TS_ASSERT_EQUALS(src.getAdvance(0xAC00), 16);
		TS_ASSERT_EQUALS(src.getAdvance(0x301), 0);	// a combining mark does not advance the pen
		TS_ASSERT_EQUALS(src.getMissingAdvance(), 5);
	}

	void test_aOneSourceChainAnswersAnyCodePoint() {
		NEEDS_FREETYPE();
		// The one-source fast path asks the source without has(): U+10FFF0 (nobody's) and a Hangul syllable the face lacks
		// advance the missing advance and leave the plane alone; .notdef is neither loaded nor drawn.
		Lib l;
		TS_ASSERT(l.open(kHrTestTTF, sizeof(kHrTestTTF)));
		Graphics::TtfSizedFace *s = sized(l, 16);
		Graphics::HiResSourceChain chain;
		chain.addSource(new Graphics::TtfGlyphSource(s, 5), DisposeAfterUse::YES);
		TS_ASSERT_EQUALS(chain.getAdvance(0x10FFF0), 5);
		TS_ASSERT_EQUALS(chain.getAdvance(0xAC01), 5);
		TS_ASSERT_EQUALS(chain.getAdvance(0xD800), 5);
		TS_ASSERT_EQUALS(chain.getAdvance(0x110000), 5);
		TS_ASSERT_EQUALS(chain.getAdvance('A'), 8);
		Plots p;
		chain.drawCoverage(0x10FFF0, 10, 30, 64, 64, Plots::plot, &p);
		chain.drawCoverage(0xAC01, 10, 30, 64, 64, Plots::plot, &p);
		chain.drawCoverage(0x110000, 10, 30, 64, 64, Plots::plot, &p);
		TS_ASSERT(p.dots.empty());
		TS_ASSERT_EQUALS(s->getRenderCount(), 0u);
		TS_ASSERT_EQUALS(s->getAdvanceLoads(), 1u);	// 'A' only
		chain.drawCoverage('I', 10, 30, 64, 64, Plots::plot, &p);
		TS_ASSERT_EQUALS(p.dots.size(), 24u);
	}

	void test_aTwoSourceChainFallsToTheNextSource() {
		NEEDS_FREETYPE();
		Lib a, b;
		TS_ASSERT(a.open(kHrTestTTF, sizeof(kHrTestTTF)));
		TS_ASSERT(b.open(kHrTestTTC, sizeof(kHrTestTTC), 1));
		Graphics::HiResSourceChain chain;
		chain.addSource(new Graphics::TtfGlyphSource(sized(a, 16)), DisposeAfterUse::YES);
		chain.addSource(new Graphics::TtfGlyphSource(sized(b, 16), 3), DisposeAfterUse::YES);
		TS_ASSERT(chain.sourceFor('A') == chain.getSource(0));	// the first that has it
		TS_ASSERT_EQUALS(chain.getAdvance(0x10FFF0), 3);	// nobody has it: the last source's missing advance
		TS_ASSERT_EQUALS(chain.getFaceCount(), 2u);
		TS_ASSERT_EQUALS(chain.getFaceBpp(1), 8u);
	}
};
