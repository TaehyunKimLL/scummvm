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

#include "common/array.h"
#include "common/memstream.h"

#include "graphics/fonts/svffont.h"
#include "graphics/hires_text/font_set.h"
#include "graphics/hires_text/glyph_source.h"
#include "graphics/hires_text/svfchain.h"
#include "graphics/hires_text/text_plane.h"

#include "test/graphics/hires_support.h"
#include "test/graphics/svf_fixture_aa.h"
#include "test/graphics/svf_golden_aa_data.h"
#include "test/graphics/svf_golden_data.h"
#include "test/graphics/svf_test_util.h"

namespace {

int gFakeAlive = 0;

// A source that has a set of code points, advances 3 for each, and records what it is asked to draw.
class FakeSource : public Graphics::HiResGlyphSource {
public:
	FakeSource(const char *name, uint32 first, uint32 last, int ascent, int descent, int maxWidth, int missing, bool cov)
		: _name(name), _first(first), _last(last), _ascent(ascent), _descent(descent), _maxWidth(maxWidth), _missing(missing),
		  _coverage(cov) {
		++gFakeAlive;
	}
	~FakeSource() override { --gFakeAlive; }

	bool has(uint32 cp) const override {
		++hasCalls;
		return cp >= _first && cp <= _last;
	}
	int getAscent() const override { return _ascent; }
	int getDescent() const override { return _descent; }
	int getCellHeight() const override { return _ascent + _descent; }
	int getMaxCellWidth() const override { return _maxWidth; }
	int getAdvance(uint32 cp) const override { return cp >= _first && cp <= _last ? (int)(cp - _first) + 3 : _missing; }
	int getMissingAdvance() const override { return _missing; }
	bool isCoverage() const override { return _coverage; }
	uint getFaceCount() const override { return 1; }
	uint getFaceBpp(uint face) const override { return _coverage ? 8 : 1; }
	int getFaceStatus(uint face) const override { return 0; }
	void drawCoverage(uint32 cp, int x, int yBaseline, int w, int h, Graphics::SvfChain::PlotFunc plot, void *ctx,
	                  const Common::Rect *clip) const override {
		drawn += Common::String::format("%s:%u@%d,%d ", _name, (unsigned)cp, x, yBaseline);
		plot(ctx, (int16_t)x, (int16_t)yBaseline, 77);
	}

	mutable Common::String drawn;
	mutable int hasCalls = 0;

private:
	const char *_name;
	uint32 _first, _last;
	int _ascent, _descent, _maxWidth, _missing;
	bool _coverage;
};

// The coverage plotted by a source or a chain, as "x,y=c;" in call order.
struct PlotLog {
	Common::String text;
	static void plot(void *ctx, int16_t x, int16_t y, uint8_t c) {
		((PlotLog *)ctx)->text += Common::String::format("%d,%d=%u;", x, y, (unsigned)c);
	}
};

struct AaBlob {
	const byte *data;
	uint32 size;
};

} // End of anonymous namespace

class HiResTextSourceChainTestSuite : public CxxTest::TestSuite {
	enum { kP, kL, kJA, kP8 };

	static AaBlob aaBlob(int face) {
		static const AaBlob table[] = {
			{ kSvfAaNG16P, sizeof(kSvfAaNG16P) }, { kSvfAaNG16L, sizeof(kSvfAaNG16L) }, { kSvfAaNG16JA, sizeof(kSvfAaNG16JA) },
			{ kSvfAaNG16P8, sizeof(kSvfAaNG16P8) }
		};
		return table[face];
	}

	// The same SvfChain every call (mapped faces), as svf_aa.h makes it.
	static Graphics::SvfChain *aaChain(const int *faces, int count, uint num, uint den, uint8 missing) {
		Graphics::SvfChain *chain = new Graphics::SvfChain();
		for (int i = 0; i < count; ++i) {
			Graphics::SvfFace *f = new Graphics::SvfFace();
			const AaBlob b = aaBlob(faces[i]);
			TS_ASSERT(f->loadFromMemory(b.data, b.size, "f"));
			TS_ASSERT(chain->addFace(f, DisposeAfterUse::YES));
		}
		chain->setScale(num, den);
		chain->setMissingAdvance(missing);
		chain->setSyllableCache(Graphics::HiResFontSet::kSyllableCacheSlots);
		return chain;
	}

	// A one-run source chain over a chain equal to @p bare, checked code point by code point against @p bare.
	void checkEqualsBare(const Graphics::SvfChain &bare, Graphics::SvfChain *twin, const char *text, int surface) {
		Graphics::HiResSourceChain chain;
		chain.addSource(new Graphics::SvfRunSource(twin, DisposeAfterUse::YES), DisposeAfterUse::YES);
		TS_ASSERT_EQUALS(chain.getSourceCount(), 1u);
		TS_ASSERT_EQUALS(chain.getFaceCount(), bare.getFaceCount());
		TS_ASSERT_EQUALS(chain.getAscent(), bare.getAscent());
		TS_ASSERT_EQUALS(chain.getDescent(), bare.getDescent());
		TS_ASSERT_EQUALS(chain.getCellHeight(), bare.getCellHeight());
		TS_ASSERT_EQUALS(chain.getMaxCellWidth(), bare.getMaxCellWidth());
		TS_ASSERT(chain.getSvfRun(0) == twin);

		Common::Array<uint32> cps;
		const char *end = text + strlen(text);
		for (const char *p = text; p < end;) {
			uint32 cp;
			bool invalid;
			p += Graphics::decodeUtf8(p, end, cp, invalid);
			cps.push_back(cp);
		}
		// code points no face of the chain has: the missing advance, drawing nothing
		cps.push_back(0x4E00);
		cps.push_back(0x1F600);
		cps.push_back(0x0300 + surface);
		for (uint i = 0; i < cps.size(); ++i) {
			char utf8[4];
			const uint n = Graphics::SvfFont::encodeUtf8(cps[i], utf8);
			TS_ASSERT_EQUALS(chain.has(cps[i]), bare.has(cps[i]));
			TS_ASSERT_EQUALS(chain.getAdvance(cps[i]), bare.getWidth(utf8, n));
			PlotLog a, b;
			bare.drawCoverage(utf8, n, 5, 14, 48, 24, PlotLog::plot, &a);
			chain.drawCoverage(cps[i], 5, 14, 48, 24, PlotLog::plot, &b, nullptr);
			TS_ASSERT_EQUALS(a.text, b.text);
			// clipped
			const Common::Rect clip(6, 4, 14, 20);
			PlotLog ca, cb;
			bare.drawCoverage(utf8, n, 5, 14, 48, 24, PlotLog::plot, &ca, &clip);
			chain.drawCoverage(cps[i], 5, 14, 48, 24, PlotLog::plot, &cb, &clip);
			TS_ASSERT_EQUALS(ca.text, cb.text);
		}
	}

public:
	void test_emptyChain() {
		Graphics::HiResSourceChain chain;
		TS_ASSERT_EQUALS(chain.getSourceCount(), 0u);
		TS_ASSERT_EQUALS(chain.getFaceCount(), 0u);
		TS_ASSERT(!chain.has('a'));
		TS_ASSERT(chain.sourceFor('a') == nullptr);
		TS_ASSERT_EQUALS(chain.getAdvance('a'), 0);
		TS_ASSERT_EQUALS(chain.getAscent(), 0);
		TS_ASSERT_EQUALS(chain.getDescent(), 0);
		TS_ASSERT_EQUALS(chain.getCellHeight(), 0);
		TS_ASSERT_EQUALS(chain.getMaxCellWidth(), 0);
		TS_ASSERT(!chain.isCoverage());
		PlotLog log;
		chain.drawCoverage('a', 0, 0, 8, 8, PlotLog::plot, &log, nullptr);
		TS_ASSERT_EQUALS(log.text, "");
	}

	// A chain of one source asks it directly: no has() pass (the source answers any code point itself).
	void test_oneSourceChainAsksTheSourceDirectly() {
		FakeSource *a = new FakeSource("a", 'a', 'm', 10, 2, 9, 4, false);
		Graphics::HiResSourceChain chain;
		chain.addSource(a, DisposeAfterUse::YES);
		TS_ASSERT_EQUALS(chain.getAdvance('c'), 2 + 3);
		TS_ASSERT_EQUALS(chain.getAdvance('Z'), 4);	// the source's own missing advance
		PlotLog log;
		chain.drawCoverage('z', 5, 9, 20, 20, PlotLog::plot, &log);
		TS_ASSERT_EQUALS(a->drawn, "a:122@5,9 ");	// handed to the source, which decides what it does with it
		TS_ASSERT_EQUALS(a->hasCalls, 0);
		// Two sources do the search.
		chain.addSource(new FakeSource("b", 'h', 'z', 8, 1, 7, 6, false), DisposeAfterUse::YES);
		chain.getAdvance('c');
		TS_ASSERT(a->hasCalls > 0);
	}

	void test_sourceForTakesTheFirstSourceThatHasTheCodePoint() {
		Graphics::HiResSourceChain chain;
		FakeSource *a = new FakeSource("a", 'a', 'm', 10, 2, 9, 1, false);
		FakeSource *b = new FakeSource("b", 'h', 'z', 12, 4, 11, 6, false);
		chain.addSource(a, DisposeAfterUse::YES);
		chain.addSource(b, DisposeAfterUse::YES);
		TS_ASSERT_EQUALS(chain.getSourceCount(), 2u);
		TS_ASSERT(chain.getSource(1) == b);
		TS_ASSERT(chain.sourceFor('c') == a);
		TS_ASSERT(chain.sourceFor('h') == a); // both have it: the first wins
		TS_ASSERT(chain.sourceFor('n') == b);
		TS_ASSERT(chain.sourceFor('A') == nullptr);
		TS_ASSERT(chain.has('n'));
		TS_ASSERT(!chain.has('A'));
		TS_ASSERT(!chain.has('{'));
	}

	void test_advanceFromTheFoundSourceElseTheLastSourcesMissingAdvance() {
		Graphics::HiResSourceChain chain;
		chain.addSource(new FakeSource("a", 'a', 'm', 10, 2, 9, 1, false), DisposeAfterUse::YES);
		chain.addSource(new FakeSource("b", 'h', 'z', 12, 4, 11, 6, false), DisposeAfterUse::YES);
		TS_ASSERT_EQUALS(chain.getAdvance('c'), 2 + 3);	// a: cp - 'a' + 3
		TS_ASSERT_EQUALS(chain.getAdvance('h'), 7 + 3);	// a again, not b's 3
		TS_ASSERT_EQUALS(chain.getAdvance('n'), 13 - 7 + 3 + 0); // b: 'n' - 'h' + 3
		TS_ASSERT_EQUALS(chain.getAdvance('A'), 6);	// no source has it: the last one's missing advance
		TS_ASSERT_EQUALS(chain.getAdvance(0x4E00), 6);
	}

	void test_metricsAreTheMaximumOverTheSources() {
		Graphics::HiResSourceChain chain;
		chain.addSource(new FakeSource("a", 'a', 'm', 10, 5, 9, 1, false), DisposeAfterUse::YES);
		chain.addSource(new FakeSource("b", 'h', 'z', 12, 4, 11, 6, false), DisposeAfterUse::YES);
		TS_ASSERT_EQUALS(chain.getAscent(), 12);
		TS_ASSERT_EQUALS(chain.getDescent(), 5);
		TS_ASSERT_EQUALS(chain.getCellHeight(), 16);
		TS_ASSERT_EQUALS(chain.getMaxCellWidth(), 11);
	}

	void test_isCoverageWhenAnySourceIs() {
		Graphics::HiResSourceChain chain;
		chain.addSource(new FakeSource("a", 'a', 'm', 10, 2, 9, 1, false), DisposeAfterUse::YES);
		TS_ASSERT(!chain.isCoverage());
		chain.addSource(new FakeSource("b", 'h', 'z', 12, 4, 11, 6, true), DisposeAfterUse::YES);
		TS_ASSERT(chain.isCoverage());
	}

	void test_drawGoesToTheFirstSourceThatHasTheCodePoint() {
		Graphics::HiResSourceChain chain;
		FakeSource *a = new FakeSource("a", 'a', 'm', 10, 2, 9, 1, false);
		FakeSource *b = new FakeSource("b", 'h', 'z', 12, 4, 11, 6, false);
		chain.addSource(a, DisposeAfterUse::YES);
		chain.addSource(b, DisposeAfterUse::YES);
		PlotLog log;
		chain.drawCoverage('h', 3, 9, 20, 20, PlotLog::plot, &log, nullptr);
		chain.drawCoverage('q', 4, 9, 20, 20, PlotLog::plot, &log, nullptr);
		chain.drawCoverage('A', 5, 9, 20, 20, PlotLog::plot, &log, nullptr);	// nobody has it: nothing is drawn
		TS_ASSERT_EQUALS(a->drawn, "a:104@3,9 ");
		TS_ASSERT_EQUALS(b->drawn, "b:113@4,9 ");
		TS_ASSERT_EQUALS(log.text, "3,9=77;4,9=77;");
	}

	void test_faceAccessorsRunAcrossTheSources() {
		const int faces1[] = { kP, kJA };
		Graphics::SvfChain *svf = aaChain(faces1, 2, 1, 1, 0);
		Graphics::HiResSourceChain chain;
		chain.addSource(new Graphics::SvfRunSource(svf, DisposeAfterUse::YES), DisposeAfterUse::YES);
		chain.addSource(new FakeSource("a", 'a', 'm', 10, 2, 9, 1, true), DisposeAfterUse::YES);
		TS_ASSERT_EQUALS(chain.getFaceCount(), 3u);
		TS_ASSERT(chain.getSvfRun(0) == svf);
		TS_ASSERT(chain.getSvfRun(1) == nullptr);
		TS_ASSERT_EQUALS(chain.getFaceBpp(0), svf->getFace(0)->getBpp());
		TS_ASSERT_EQUALS(chain.getFaceBpp(1), svf->getFace(1)->getBpp());
		TS_ASSERT_EQUALS(chain.getFaceBpp(2), 8u);	// a source that is not an SVF face: 8-bit coverage
		TS_ASSERT_EQUALS(chain.getFaceStatus(0), svf->getFace(0)->getStatus());
		TS_ASSERT_EQUALS(chain.getFaceStatus(2), 0);
	}

	void test_chainOwnsItsSourcesOnlyWhenAsked() {
		const int before = gFakeAlive;
		{
			Graphics::HiResSourceChain chain;
			chain.addSource(new FakeSource("a", 'a', 'm', 10, 2, 9, 1, false), DisposeAfterUse::YES);
			TS_ASSERT_EQUALS(gFakeAlive, before + 1);
		}
		TS_ASSERT_EQUALS(gFakeAlive, before);
		FakeSource kept("k", 'a', 'm', 10, 2, 9, 1, false);
		{
			Graphics::HiResSourceChain chain;
			chain.addSource(&kept, DisposeAfterUse::NO);
		}
		TS_ASSERT_EQUALS(gFakeAlive, before + 1);
	}

	// A chain of one SVF run is the bare SvfChain: widths, ascent, descent, drawn coverage, missing advance.
	void test_oneRunIsTheBareChain_PJ() {
		const int faces[] = { kP, kJA };
		for (int scale = 0; scale < 2; ++scale)
			for (int missing = 0; missing <= 6; missing += 6) {
				const uint num = scale ? 3 : 1, den = scale ? 2 : 1;
				Graphics::SvfChain *bare = aaChain(faces, 2, num, den, missing);
				checkEqualsBare(*bare, aaChain(faces, 2, num, den, missing), kSvfAaGoldenChainPJText, scale * 2 + missing / 6);
				delete bare;
			}
	}

	void test_oneRunIsTheBareChain_LPJ() {
		const int faces[] = { kL, kP, kJA };
		for (int scale = 0; scale < 2; ++scale)
			for (int missing = 0; missing <= 6; missing += 6) {
				const uint num = scale ? 3 : 1, den = scale ? 2 : 1;
				Graphics::SvfChain *bare = aaChain(faces, 3, num, den, missing);
				checkEqualsBare(*bare, aaChain(faces, 3, num, den, missing), kSvfAaGoldenChainLPJText, scale * 2 + missing / 6);
				delete bare;
			}
	}

	void test_oneRunIsTheBareChain_mixedBpp() {
		const int faces[] = { kP8, kL };
		Graphics::SvfChain *bare = aaChain(faces, 2, 1, 1, 4);
		checkEqualsBare(*bare, aaChain(faces, 2, 1, 1, 4), kSvfAaGoldenChainPJText, 0);
		delete bare;
	}

	// ... and the golden line of test_perCodePointIsTheGoldenLine, whose missing advance is not zero.
	void test_oneRunIsTheBareChain_goldenLine() {
		Graphics::SvfChain *bare = SvfTest::makeChain(1, 1, kSvfGoldenLine1xMissing);
		TS_ASSERT_DIFFERS(kSvfGoldenLine1xMissing, 0);
		checkEqualsBare(*bare, SvfTest::makeChain(1, 1, kSvfGoldenLine1xMissing), kSvfGoldenLine1xText, 0);
		delete bare;
		bare = SvfTest::makeChain(3, 2, kSvfGoldenLine1xMissing);
		checkEqualsBare(*bare, SvfTest::makeChain(3, 2, kSvfGoldenLine1xMissing), kSvfGoldenLine1xText, 1);
		delete bare;
	}

	void test_svfRunSourceMissingAdvanceIsTheScaledOne() {
		Graphics::SvfChain *svf = SvfTest::makeChain(3, 2, 5);
		Graphics::SvfRunSource run(svf, DisposeAfterUse::YES);
		TS_ASSERT_EQUALS(run.getMissingAdvance(), Graphics::SvfChain::scaleLength(5, 3, 2));
		TS_ASSERT_EQUALS(run.getMissingAdvance(), svf->getWidth("\xe4\xb8\x80", 3));	// U+4E00: no face has it
		TS_ASSERT(!run.isCoverage());	// the fixture faces are 1 bpp
		TS_ASSERT_EQUALS(run.getFaceCount(), 2u);
		TS_ASSERT_EQUALS(run.getFaceBpp(0), 1u);
	}

	void test_svfRunSourceIsCoverageWhenAFaceIs() {
		Graphics::SvfChain *svf = SvfTest::makeChain();	// two 1 bpp fixture faces
		Graphics::SvfFace *aa = new Graphics::SvfFace();
		TS_ASSERT(aa->loadFromMemory(kSvfAaNG16P, sizeof(kSvfAaNG16P), "aa"));
		TS_ASSERT(svf->addFace(aa, DisposeAfterUse::YES));
		Graphics::SvfRunSource run(svf, DisposeAfterUse::YES);
		TS_ASSERT(run.isCoverage());
		TS_ASSERT_EQUALS(run.getFaceBpp(1), 1u);
		TS_ASSERT_EQUALS(run.getFaceBpp(2), 2u);
	}
};
