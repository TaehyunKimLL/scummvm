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

#include "graphics/hires_text/font_set.h"
#include "graphics/hires_text/id_plan.h"
#include "graphics/hires_text/svfchain.h"
#include "graphics/hires_text/text_plane.h"

#include "test/graphics/hires_support.h"
#include "test/graphics/svf_fixture_aa.h"
#include "test/graphics/svf_golden_data.h"
#include "test/graphics/svf_test_util.h"

namespace {

const char kFixtureMap[] =
	"[map]\nversion=3\n"
	"[fonts]\nmarks=data:fixture/MARKS.SVF\njamo=data:fixture/JAMO.SVF\n"
	"[font]\nface=marks,jamo\n"
	"[font.2]\nsize=32\n"
	"[font.3]\nsize=24\n"
	"[font.4]\nface=jamo\nrange.basic-latin=original\n"
	"[font.5]\nface=jamo\nmissing=u+25a1\nadvance=cell\nadvance.basic-latin=game\n"
	"[font.6]\nsize=24\ncell=game\n"
	"[font.7]\nface=marks,jamo\nadvance=game\n";

// A game font that has glyphs below U+0080 only (an SCI font): -1 for the rest.
class LatinOriginal : public Graphics::HiResOriginalFont {
public:
	int getAdvance(uint32 cp) const override { return cp < 0x80 ? 6 : -1; }
};

// Records what the game's own font is asked to draw.
class FakeOriginal : public Graphics::HiResOriginalFont {
public:
	int getAdvance(uint32 cp) const override { return 5; }
	void drawChar(uint32 cp, int x, int yBaseline) const override {
		drawn += Common::String::format("%c@%d,%d ", (char)cp, x, yBaseline);
	}
	mutable Common::String drawn;
};

} // End of anonymous namespace

class HiResTextFontSetTestSuite : public CxxTest::TestSuite {
	// A chain of the one 2 bpp (anti-aliased) fixture face.
	static Graphics::SvfChain *aaChainP() {
		Graphics::SvfChain *chain = new Graphics::SvfChain();
		Graphics::SvfFace *f = new Graphics::SvfFace();
		TS_ASSERT(f->loadFromMemory(kSvfAaNG16P, sizeof(kSvfAaNG16P), "ng16p"));
		TS_ASSERT(chain->addFace(f, DisposeAfterUse::YES));
		return chain;
	}

	// A plane of the golden line's size at scale 1, drawn through @p set.
	bool drawsGolden(const Graphics::HiResFontSet &set, const char *text, int x, int y, int w, int h, const char *const *rows) {
		Graphics::TextPlane plane;
		plane.create(w, h, 1);
		set.drawText(text, strlen(text), x, y, plane, 7);
		const Common::Array<byte> want = SvfTest::goldenBytes(rows, w, h);
		const Common::Array<byte> got = HiResTest::coverageOf(plane);
		for (int i = 0; i < w * h; ++i) {
			if (got[i] != want[i])
				return false;
			if (got[i] && plane.getIndex(i % w, i / w) != 7)
				return false;
		}
		return true;
	}

	bool loadSet(HiResTest::MemoryFiles &files, Graphics::HiResFaceCache &cache, int id, Graphics::HiResFontSet &set,
	             const Graphics::HiResBuildParams &params = Graphics::HiResBuildParams()) {
		Common::MemoryReadStream s((const byte *)kFixtureMap, strlen(kFixtureMap));
		Graphics::HiResMap map;
		if (!Graphics::HiResFontMap::load(s, "FIXTURE.MAP", Common::Path("game"), Graphics::HiResMapQualifiers(), map))
			return false;
		Common::Array<Common::String> w;
		const Graphics::HiResIdPlan plan = Graphics::compileIdPlan(map, id, w);
		return set.build(plan, map, cache, w, params) && w.empty();
	}

public:
	// What is not a Unicode scalar value (a surrogate, above U+10FFFF) is what the SVF walker made of the invalid UTF-8 the
	// old path encoded it to: U+FFFD where a face has it, nothing (0) where none does.
	void test_invalidCodePointsDrawTheReplacementLikeTheWalker() {
		const uint32 bad[] = { 0xD800, 0xDBFF, 0xDFFF, 0x110000, 0x7FFFFFFF };
		{
			Graphics::HiResFontSet set;
			set.addChain(SvfTest::makeChain(1, 1, 6), false, DisposeAfterUse::YES);
			Graphics::SvfChain *twin = SvfTest::makeChain(1, 1, 6);
			TS_ASSERT(twin->has(0xFFFD));
			const int repl = set.getAdvance(0xFFFD);
			TS_ASSERT(repl > 0);
			Graphics::TextPlane want;
			want.create(60, 30, 1);
			set.drawChar(0xFFFD, 4, 20, want, 7);
			TS_ASSERT(!want.isEmpty());
			for (uint i = 0; i < ARRAYSIZE(bad); ++i) {
				TS_ASSERT_EQUALS(set.getAdvance(bad[i]), repl);
				TS_ASSERT_EQUALS(set.getAdvance(bad[i]), twin->getWidth("\xff", 1));
				Graphics::TextPlane got;
				got.create(60, 30, 1);
				TS_ASSERT_EQUALS(set.drawChar(bad[i], 4, 20, got, 7), repl);
				TS_ASSERT(HiResTest::coverageOf(got) == HiResTest::coverageOf(want));
			}
			delete twin;
		}
		{
			// The AA faces have no U+FFFD: the walker skipped the byte, the set advances 0 and draws nothing.
			Graphics::HiResFontSet set;
			set.addChain(aaChainP(), false, DisposeAfterUse::YES);
			Graphics::SvfChain *twin = aaChainP();
			TS_ASSERT(!twin->has(0xFFFD));
			for (uint i = 0; i < ARRAYSIZE(bad); ++i) {
				TS_ASSERT_EQUALS(set.getAdvance(bad[i]), twin->getWidth("\xff", 1));
				Graphics::TextPlane got;
				got.create(60, 30, 1);
				set.drawChar(bad[i], 4, 20, got, 7);
				TS_ASSERT(got.isEmpty());
			}
			delete twin;
		}
	}

	// The same over two sources (no single source to ask directly): the substitution to U+FFFD is the set's.
	void test_invalidCodePointsAreTheReplacementOverTwoSources() {
		Graphics::HiResSourceChain *chain = new Graphics::HiResSourceChain();
		chain->addSource(new Graphics::SvfRunSource(aaChainP(), DisposeAfterUse::YES), DisposeAfterUse::YES);
		chain->addSource(new Graphics::SvfRunSource(SvfTest::makeChain(1, 1, 6), DisposeAfterUse::YES), DisposeAfterUse::YES);
		Graphics::HiResFontSet set;
		set.addChain(chain, false);
		const int repl = set.getAdvance(0xFFFD);
		TS_ASSERT(repl > 0 && repl != 6);
		TS_ASSERT_EQUALS(set.getAdvance(0xD800), repl);
		TS_ASSERT_EQUALS(set.getAdvance(0x110000), repl);
	}

	// Drawn one code point at a time, the line is byte for byte the renderer's line (marks, U+FFFD rule, missing advance).
	void test_perCodePointIsTheGoldenLine() {
		Graphics::HiResFontSet set;
		set.addChain(SvfTest::makeChain(1, 1, kSvfGoldenLine1xMissing), false, DisposeAfterUse::YES);
		TS_ASSERT(drawsGolden(set, kSvfGoldenLine1xText, kSvfGoldenLine1xX, kSvfGoldenLine1xY, kSvfGoldenLine1xW,
		                      kSvfGoldenLine1xH, kSvfGoldenLine1xRows));
		TS_ASSERT_EQUALS(set.measure(kSvfGoldenLine1xText, strlen(kSvfGoldenLine1xText)), kSvfGoldenLine1xWidth);
	}

	void test_mapPipelineDrawsTheGoldenLine() {
		HiResTest::MemoryFiles files;
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFontSet set;
		TS_ASSERT(loadSet(files, cache, 0, set));
		TS_ASSERT(drawsGolden(set, kSvfGoldenFont1xText, kSvfGoldenFont1xX, kSvfGoldenFont1xY, kSvfGoldenFont1xW,
		                      kSvfGoldenFont1xH, kSvfGoldenFont1xRows));
		TS_ASSERT_EQUALS(set.getAscent(), kSvfGoldenFont1xAscent);
	}

	// size=32 on 16 px cells is 2/1, size=24 is 3/2: the scaled golden lines.
	void test_sizeScales() {
		HiResTest::MemoryFiles files;
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFontSet two, threeHalves;
		TS_ASSERT(loadSet(files, cache, 2, two));
		TS_ASSERT(loadSet(files, cache, 3, threeHalves));
		TS_ASSERT_EQUALS(cache.getCount(), 2u);
		TS_ASSERT_EQUALS(files.opens, 2);
		TS_ASSERT(drawsGolden(two, kSvfGoldenLine2xText, kSvfGoldenLine2xX, kSvfGoldenLine2xY, kSvfGoldenLine2xW,
		                      kSvfGoldenLine2xH, kSvfGoldenLine2xRows));
		TS_ASSERT(drawsGolden(threeHalves, kSvfGoldenLine3by2Text, kSvfGoldenLine3by2X, kSvfGoldenLine3by2Y,
		                      kSvfGoldenLine3by2W, kSvfGoldenLine3by2H, kSvfGoldenLine3by2Rows));
	}

	void test_originalRange() {
		HiResTest::MemoryFiles files;
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFontSet set;
		TS_ASSERT(loadSet(files, cache, 4, set));
		TS_ASSERT_EQUALS(set.route('a'), -1);
		TS_ASSERT_EQUALS(set.route(0xD55C), 0);
		FakeOriginal orig;
		Graphics::TextPlane plane;
		plane.create(64, 20, 1);
		const int end = set.drawText("a\xed\x95\x9c" "b", 5, 2, 14, plane, 1, nullptr, &orig);
		TS_ASSERT_EQUALS(orig.drawn, "a@2,14 b@23,14 ");
		TS_ASSERT_EQUALS(end, 28);
	}

	// missing= draws the box for a code point no face has; advance= picks the cell or the game's advance.
	void test_missingAndAdvance() {
		HiResTest::MemoryFiles files;
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFontSet plain, set;
		TS_ASSERT(loadSet(files, cache, 0, plain));
		TS_ASSERT(loadSet(files, cache, 5, set));
		const char snowman[] = "\xe2\x98\x83";
		const char box[] = "\xe2\x96\xa1";
		Graphics::TextPlane a, b;
		a.create(32, 20, 1);
		b.create(32, 20, 1);
		TS_ASSERT_EQUALS(plain.drawText(snowman, 3, 0, 14, a, 1), 0);
		TS_ASSERT(a.isEmpty());
		set.drawText(snowman, 3, 0, 14, a, 1);
		plain.drawText(box, 3, 0, 14, b, 1);
		TS_ASSERT(!a.isEmpty());
		TS_ASSERT(HiResTest::coverageOf(a) == HiResTest::coverageOf(b));
		FakeOriginal orig;
		TS_ASSERT_EQUALS(set.getAdvance(0xD55C, &orig), 16);
		TS_ASSERT_EQUALS(plain.getAdvance('i', &orig), 8);
		TS_ASSERT_EQUALS(set.getAdvance('i', &orig), 5);
		TS_ASSERT_EQUALS(set.getAdvance('i'), 8);
		TS_ASSERT_EQUALS(set.getAdvance(0x0301, &orig), 0);
	}

	// TextLayout breaks Hangul at spaces (hangul=word) with the set's advances.
	void test_layout() {
		HiResTest::MemoryFiles files;
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFontSet set;
		TS_ASSERT(loadSet(files, cache, 0, set));
		const char text[] = "\xed\x95\x9c\xea\xb8\x80 \xed\x95\x9c\xea\xb8\x80 ab";	// 한글 한글 ab
		Graphics::TextRun run;
		run.decode((const byte *)text, strlen(text), Graphics::Utf8TextDecoder());
		Graphics::HiResFontMetrics metrics(set);
		Common::Array<Graphics::LineSpan> lines;
		Graphics::TextLayout::breakLines(run, 72, metrics, Graphics::BreakRules(), lines);
		TS_ASSERT_EQUALS(lines.size(), 2u);
		TS_ASSERT_EQUALS(lines[0].byteEnd, 13u);
		TS_ASSERT_EQUALS(lines[0].width, 72);
		TS_ASSERT_EQUALS(lines[1].byteStart, 14u);
		TS_ASSERT_EQUALS(lines[1].width, 16);
	}

	// [preload] lists the characters a game draws with a streamed face: build() reads their glyphs once, so drawing them
	// afterwards seeks nothing (the block cache holds them).
	static const char *preloadMap(bool withPreload) {
		return withPreload ? "[map]\nversion=3\n"
		                     "[fonts]\nmarks=data:fixture/MARKS.SVF\njamo=data:fixture/JAMO.SVF\n"
		                     "[font]\nface=marks,jamo\n"
		                     "[load]\njamo=stream\n"
		                     "[preload]\njamo=data:fixture/JAMO.HOT\n"
		                   : "[map]\nversion=3\n"
		                     "[fonts]\nmarks=data:fixture/MARKS.SVF\njamo=data:fixture/JAMO.SVF\n"
		                     "[font]\nface=marks,jamo\n"
		                     "[load]\njamo=stream\n";
	}
	// Builds font 0 of @p text over @p files; returns the jamo face's stream reads after the build.
	uint32 readsAfterBuild(const char *text, HiResTest::MemoryFiles &files, Graphics::HiResFaceCache &cache,
	                       Graphics::HiResFontSet &set, Common::Array<Common::String> &w) {
		Common::MemoryReadStream s((const byte *)text, strlen(text));
		Graphics::HiResMap map;
		TS_ASSERT(Graphics::HiResFontMap::load(s, "FIXTURE.MAP", Common::Path("game"), Graphics::HiResMapQualifiers(), map));
		const Graphics::HiResIdPlan plan = Graphics::compileIdPlan(map, 0, w);
		TS_ASSERT(set.build(plan, map, cache, w));
		Graphics::SvfFace *face = cache.get(map.faces["jamo"], Graphics::kHiResLoadStream, w);
		TS_ASSERT(face && face->isStreamed());
		return face ? face->getStreamReads() : 0;
	}
	uint32 readsNow(Graphics::HiResFaceCache &cache, Common::Array<Common::String> &w) {
		Graphics::HiResFaceRef ref;
		ref.data = true;
		ref.path = Common::Path("fixture/JAMO.SVF");
		return cache.get(ref, Graphics::kHiResLoadStream, w)->getStreamReads();
	}

public:
	void test_preloadWarmsAStreamedFace() {
		const char hot[] = "# the characters of the game's first scenes\n\xed\x95\x9c\xea\xb8\x80 \xea\xb0\x80\xea\xb0\x81\n";
		const char text[] = "\xed\x95\x9c\xea\xb8\x80 \xea\xb0\x80\xea\xb0\x81";
		Common::Array<Common::String> w;

		HiResTest::MemoryFiles coldFiles;
		Graphics::HiResFaceCache coldCache(coldFiles);
		Graphics::HiResFontSet cold;
		const uint32 coldBuild = readsAfterBuild(preloadMap(false), coldFiles, coldCache, cold, w);

		HiResTest::MemoryFiles files;
		files.addText("data/fixture/JAMO.HOT", hot);
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFontSet set;
		const uint32 warmBuild = readsAfterBuild(preloadMap(true), files, cache, set, w);
		TS_ASSERT(w.empty());
		TS_ASSERT_LESS_THAN(coldBuild, warmBuild);

		Graphics::TextPlane plane;
		plane.create(200, 40, 1);
		set.drawText(text, strlen(text), 0, 14, plane, 1);
		TS_ASSERT_EQUALS(readsNow(cache, w), warmBuild);	// the glyphs were all in the block cache

		cold.drawText(text, strlen(text), 0, 14, plane, 1);
		TS_ASSERT_LESS_THAN(coldBuild, readsNow(coldCache, w));	// without the list the first line seeks
	}

	void test_preloadFileMissingIsAWarning() {
		HiResTest::MemoryFiles files;	// no JAMO.HOT
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFontSet set;
		Common::Array<Common::String> w;
		readsAfterBuild(preloadMap(true), files, cache, set, w);
		TS_ASSERT_EQUALS(w.size(), 1u);
		TS_ASSERT(w.size() && w[0].contains("preload"));
	}

	// A UTF-8 BOM before the first line does not hide its first character; a huge newline-less list is read bounded.
	void test_preloadBomAndBoundedList() {
		const char text[] = "\xed\x95\x9c\xea\xb8\x80";
		Common::Array<Common::String> w;
		HiResTest::MemoryFiles plainFiles;
		plainFiles.addText("data/fixture/JAMO.HOT", text);
		Graphics::HiResFaceCache plainCache(plainFiles);
		Graphics::HiResFontSet plainSet;
		const uint32 plain = readsAfterBuild(preloadMap(true), plainFiles, plainCache, plainSet, w);

		const char bom[] = "\xef\xbb\xbf\xed\x95\x9c\xea\xb8\x80";
		HiResTest::MemoryFiles bomFiles;
		bomFiles.addText("data/fixture/JAMO.HOT", bom);
		Graphics::HiResFaceCache bomCache(bomFiles);
		Graphics::HiResFontSet bomSet;
		TS_ASSERT_EQUALS(readsAfterBuild(preloadMap(true), bomFiles, bomCache, bomSet, w), plain);

		// 300,000 bytes, no newline, over the 64 KB bound: builds, warns nothing, reads no more than the cap allows
		Common::String big;
		for (int k = 0; k < 100000; ++k)
			big += "\xed\x95\x9c";
		static Common::Array<byte> keep;
		keep.resize(big.size());
		memcpy(keep.data(), big.c_str(), big.size());
		HiResTest::MemoryFiles bigFiles;
		bigFiles.addBytes("data/fixture/JAMO.HOT", keep.data(), keep.size());
		Graphics::HiResFaceCache bigCache(bigFiles);
		Graphics::HiResFontSet bigSet;
		TS_ASSERT_EQUALS(readsAfterBuild(preloadMap(true), bigFiles, bigCache, bigSet, w), plain);
		TS_ASSERT(w.empty());
	}

	static Common::String factor(const Graphics::HiResFontSet &set) {
		Common::String s;
		for (uint i = 0; i < set.getChainCount(); ++i)
			s += Common::String::format("%u/%u ", set.getChain(i)->getSvfRun(0)->getScaleNum(), set.getChain(i)->getSvfRun(0)->getScaleDen());
		return s;
	}

	// P8 scale=: the face multiplier multiplies size= (scale=1: a 16 px face is drawn 2/1); fit only where asked and with
	// cell=glyph.
	void test_multiplierAndFit() {
		HiResTest::MemoryFiles files;
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResBuildParams two;
		two.multiplier = 2;
		Graphics::HiResFontSet a, b, c, d, e, f;
		TS_ASSERT(loadSet(files, cache, 0, a));
		TS_ASSERT(loadSet(files, cache, 0, b, two));
		TS_ASSERT_EQUALS(factor(a), "1/1 ");
		TS_ASSERT_EQUALS(factor(b), "2/1 ");
		TS_ASSERT_EQUALS(b.getAscent(), 2 * a.getAscent());
		TS_ASSERT_EQUALS(b.getAdvance(0xD55C), 2 * a.getAdvance(0xD55C));
		TS_ASSERT(loadSet(files, cache, 3, c, two)); // size=24 on 16 px: 3/2, times 2
		TS_ASSERT_EQUALS(factor(c), "3/1 ");
		TS_ASSERT(a.getNotes().empty() && b.getNotes().empty() && c.getNotes().empty());
		// cell=glyph in a 16 px cell that cannot grow: size=24 comes back to the face's own 16
		Graphics::HiResBuildParams fit;
		fit.fitLine = 16;
		fit.fitWidth = 16;
		TS_ASSERT(loadSet(files, cache, 3, d, fit));
		const int ascent0 = a.getAscent(), line0 = a.getAscent() + a.getDescent();
		TS_ASSERT_LESS_THAN_EQUALS(d.getAscent() + d.getDescent(), 16);
		TS_ASSERT_LESS_THAN(d.getChain(0)->getSvfRun(0)->getScaleNum() * 2, d.getChain(0)->getSvfRun(0)->getScaleDen() * 3); // below the wanted 3/2
		TS_ASSERT_EQUALS(d.getNotes().size(), 1u);
		TS_ASSERT(d.getNotes()[0].hasPrefix("font 3: a "));
		TS_ASSERT(d.getNotes()[0].contains("to fit the engine's 16x16 cell (cell=glyph)"));
		TS_ASSERT_LESS_THAN(16, line0 * 3 / 2); // the fixture chain at 3/2 is taller than 16 (the test means something)
		TS_ASSERT(ascent0 > 0);
		// cell=game: kept at 24 (the engine cuts it)
		TS_ASSERT(loadSet(files, cache, 6, e, fit));
		TS_ASSERT_EQUALS(factor(e), "3/2 ");
		TS_ASSERT(e.getNotes().empty());
		// a cell large enough: nothing to fit
		fit.fitLine = fit.fitWidth = 64;
		TS_ASSERT(loadSet(files, cache, 3, f, fit));
		TS_ASSERT_EQUALS(factor(f), "3/2 ");
		TS_ASSERT(f.getNotes().empty());
	}

	// P8 advance=game: the game font's advance where it has a glyph (-1: it has none), else the face's.
	void test_advanceGameFallsBackToTheFace() {
		HiResTest::MemoryFiles files;
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFontSet set, plain;
		TS_ASSERT(loadSet(files, cache, 7, set));
		TS_ASSERT(loadSet(files, cache, 0, plain));
		const LatinOriginal latin;
		TS_ASSERT_EQUALS(set.getAdvance('i', &latin), 6);
		TS_ASSERT_EQUALS(set.getAdvance(0xD55C, &latin), plain.getAdvance(0xD55C));
		TS_ASSERT_EQUALS(set.getAdvance('i'), plain.getAdvance('i')); // no game font: the face's
		TS_ASSERT_EQUALS(set.measure("i\xed\x95\x9c", 4, &latin), 6 + plain.getAdvance(0xD55C));
		Graphics::HiResFontMetrics metrics(set, &latin);
		TS_ASSERT_EQUALS(metrics.advance('i'), 6);
		TS_ASSERT_EQUALS(metrics.advance('\n'), 0);
	}

	// HiResFontSet over the seam
	void test_fontSetChainsAreSourceChains() {
		Graphics::HiResFontSet set;
		set.addChain(SvfTest::makeChain(1, 1, 0), false, DisposeAfterUse::YES);
		TS_ASSERT_EQUALS(set.getChainCount(), 1u);
		const Graphics::HiResSourceChain *c = set.getChain(0);
		TS_ASSERT_EQUALS(c->getSourceCount(), 1u);
		TS_ASSERT(c->getSvfRun(0) != nullptr);
		TS_ASSERT_EQUALS(c->getFaceCount(), 2u);
		TS_ASSERT_EQUALS(c->getSvfRun(0)->getScaleNum(), 1u);
		TS_ASSERT(!set.hasCoverage());
	}

	// build() makes one run per plan chain: the SvfChain the renderer drew with before, scale and all
	void test_buildMakesOneSvfRunPerChain() {
		HiResTest::MemoryFiles files;
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFontSet set;
		TS_ASSERT(loadSet(files, cache, 3, set));	// size=24 on the 16 px fixture: 3/2
		for (uint i = 0; i < set.getChainCount(); ++i) {
			TS_ASSERT_EQUALS(set.getChain(i)->getSourceCount(), 1u);
			TS_ASSERT_EQUALS(set.getChain(i)->getFaceCount(), 2u);
			TS_ASSERT_EQUALS(set.getChain(i)->getSvfRun(0)->getFaceCount(), 2u);
			TS_ASSERT_EQUALS(set.getChain(i)->getSvfRun(0)->getScaleNum(), 3u);
			TS_ASSERT_EQUALS(set.getChain(i)->getSvfRun(0)->getScaleDen(), 2u);
		}
		TS_ASSERT(!set.hasCoverage());
	}

	void test_fontSetAddChainWithoutFacesHasNoSource() {
		Graphics::HiResFontSet set;
		set.addChain(new Graphics::SvfChain(), false, DisposeAfterUse::YES);
		TS_ASSERT_EQUALS(set.getChain(0)->getSourceCount(), 0u);
		TS_ASSERT_EQUALS(set.getChain(0)->getFaceCount(), 0u);
		TS_ASSERT(!set.hasCoverage());
		TS_ASSERT_EQUALS(set.route('a'), -1);	// no face to draw it
	}

	void test_fontSetHasCoverageWhenAnAaFaceIsInAChain() {
		Graphics::HiResFontSet set;
		set.addChain(aaChainP(), false, DisposeAfterUse::YES);
		TS_ASSERT(set.hasCoverage());
		Graphics::HiResFontSet flat;
		flat.addChain(SvfTest::makeChain(), false, DisposeAfterUse::YES);	// 1 bpp fixture faces
		flat.addChain(SvfTest::makeChain(3, 2), false, DisposeAfterUse::YES);
		TS_ASSERT(!flat.hasCoverage());
	}

	void test_fontSetAddChainKeepsAnUndisposedChain() {
		Graphics::SvfChain *svf = SvfTest::makeChain();
		{
			Graphics::HiResFontSet set;
			set.addChain(svf, false, DisposeAfterUse::NO);
			TS_ASSERT(set.getChain(0)->getSvfRun(0) == svf);
		}
		TS_ASSERT_EQUALS(svf->getFaceCount(), 2u);	// still alive after the set is gone
		delete svf;
	}

	// HiResFaceCache::isCoverage: the rule probeBpp already gives AGI
	void test_faceCacheIsCoverage() {
		HiResTest::MemoryFiles files;
		files.addBytes("data/aa/NG16P.SVF", kSvfAaNG16P, sizeof(kSvfAaNG16P));
		Graphics::HiResFaceCache cache(files);
		Graphics::HiResFaceRef ref;
		ref.name = "ng";
		ref.data = true;
		ref.path = Common::Path("aa/NG16P.SVF");
		TS_ASSERT(cache.isCoverage(ref));		// 2 bpp
		TS_ASSERT_EQUALS(cache.getCount(), 0u);	// nothing kept
		ref.path = Common::Path("aa/NOPE.SVF");
		TS_ASSERT(!cache.isCoverage(ref));		// missing
		ref.path = Common::Path("fixture/MARKS.SVF");
		TS_ASSERT(!cache.isCoverage(ref));		// 1 bpp fixture
	}
};
