#include <cxxtest/TestSuite.h>
#include <set>
#include <vector>
#include "backends/platform/dos/lock-ranges.h"

class DosLockRangesTestSuite : public CxxTest::TestSuite {
	struct Rng {
		unsigned long long s;
		Rng() : s(0x9E3779B97F4A7C15ull) {}
		unsigned getRandomNumber(unsigned maxInclusive) {
			s ^= s << 13; s ^= s >> 7; s ^= s << 17;
			return (unsigned)((s >> 11) % ((unsigned long long)maxInclusive + 1));
		}
	};
	struct Entry { unsigned long address, handle; };

	struct Recorder {
		std::vector<std::pair<unsigned long, unsigned long> > calls;
		unsigned long failAt;
		explicit Recorder(unsigned long fail = ~0ul) : failAt(fail) {}
		bool operator()(unsigned long b, unsigned long n) {
			calls.push_back(std::make_pair(b, n));
			return b != failAt;
		}
	};

public:
	// The part of a block above the break is locked: lockAll() runs before sbrk() carves more out of it.
	void test_lockThroughBlockEndNotBreak() {
		const Entry list[3] = { { 0x1000, 0 }, { 0x400000, 1 }, { 0x500000, 2 } };
		const unsigned long size[3] = { 0, 0x80000, 0x40000 };	// entry 0 unused (size 0)
		Recorder r;
		unsigned long ok, bad;
		unsigned blocks;
		DOS::lockBlockList(list, size, 3, 0x1000, r, ok, bad, blocks);
		TS_ASSERT_EQUALS(blocks, 2u);
		TS_ASSERT_EQUALS(r.calls.size(), 2u);
		TS_ASSERT_EQUALS(r.calls[0].first, 0x400000ul);
		TS_ASSERT_EQUALS(r.calls[0].second, 0x80000ul);	// the whole block, whatever the break is
		TS_ASSERT_EQUALS(r.calls[1].second, 0x40000ul);
		TS_ASSERT_EQUALS(ok, 0xC0000ul);
		TS_ASSERT_EQUALS(bad, 0ul);
	}

	void test_imageStartAndEmptySlotsAndFailure() {
		const Entry list[4] = { { 0x800, 0 }, { 0x2000, 1 }, { 0, 2 }, { 0x30000, 3 } };	// slot 2 is free (i > 1, no address)
		const unsigned long size[4] = { 0x3000, 0x1000, 0x1000, 0x2000 };
		Recorder r(0x30000);
		unsigned long ok, bad;
		unsigned blocks;
		DOS::lockBlockList(list, size, 4, 0x1000, r, ok, bad, blocks);
		TS_ASSERT_EQUALS(blocks, 3u);
		TS_ASSERT_EQUALS(r.calls[0].first, 0x1000ul);	// cut at the image start
		TS_ASSERT_EQUALS(r.calls[0].second, 0x2800ul);	// 0x800 + 0x3000 - 0x1000
		TS_ASSERT_EQUALS(ok, 0x2800ul + 0x1000ul);
		TS_ASSERT_EQUALS(bad, 0x2000ul);
		// A block that ends below the image start is no one's.
		const Entry low[1] = { { 0x100, 0 } };
		const unsigned long lows[1] = { 0x200 };
		Recorder r2;
		DOS::lockBlockList(low, lows, 1, 0x1000, r2, ok, bad, blocks);
		TS_ASSERT_EQUALS(blocks, 0u);
		TS_ASSERT_EQUALS(r2.calls.size(), 0u);
	}

	// The no-list fallback: pages the host refuses count as failed, also when it took some.
	void test_fallbackCountsEveryRefusedPage() {
		const unsigned long page = 4096, begin = 0x1000, end = begin + 10 * page;
		unsigned long ok, bad;
		// all taken in one lock
		DOS::lockRangeByPages(begin, end, page, [](unsigned long, unsigned long) { return true; }, ok, bad);
		TS_ASSERT_EQUALS(ok, 10 * page);
		TS_ASSERT_EQUALS(bad, 0ul);
		// the host refuses a range lock and the pages at index 3 and 7
		auto some = [&](unsigned long b, unsigned long n) {
			if (n != page)
				return false;
			const unsigned long idx = (b - begin) / page;
			return idx != 3 && idx != 7;
		};
		DOS::lockRangeByPages(begin, end, page, some, ok, bad);
		TS_ASSERT_EQUALS(ok, 8 * page);
		TS_ASSERT_EQUALS(bad, 2 * page);	// was 0 before: g_lockedAllComplete said true
		// not one page
		DOS::lockRangeByPages(begin, end, page, [](unsigned long, unsigned long) { return false; }, ok, bad);
		TS_ASSERT_EQUALS(ok, 0ul);
		TS_ASSERT_EQUALS(bad, 10 * page);
		// a range that is not a whole number of pages: the last piece is the remainder
		DOS::lockRangeByPages(begin, begin + 2 * page + 100, page, [](unsigned long, unsigned long n) { return n == page; }, ok, bad);
		TS_ASSERT_EQUALS(ok, 2 * page);
		TS_ASSERT_EQUALS(bad, 100ul);
		// empty range
		DOS::lockRangeByPages(begin, begin, page, [](unsigned long, unsigned long) { return false; }, ok, bad);
		TS_ASSERT_EQUALS(ok + bad, 0ul);
	}

	void test_fallbackEndIsPageOfBreak() {
		TS_ASSERT_EQUALS(DOS::lockFallbackEnd(0x10000, 4096), 0x10000ul);
		TS_ASSERT_EQUALS(DOS::lockFallbackEnd(0x10001, 4096), 0x11000ul);
		TS_ASSERT_EQUALS(DOS::lockFallbackEnd(0x10FFF, 4096), 0x11000ul);
	}

	// Model: a page-level coverage set of what the heap's blocks hold; every page of every block above the image start must be
	// locked exactly once, including the pages above a random break.
	void test_randomBlockListsLockEveryPage() {
		Rng rnd;
		unsigned long pagesChecked = 0, tailPages = 0;
		for (int round = 0; round < 3000; ++round) {
			const unsigned n = 1 + rnd.getRandomNumber(7);
			std::vector<Entry> list(n);
			std::vector<unsigned long> size(n);
			unsigned long next = 0x1000 * (1 + rnd.getRandomNumber(3)), imageStart = 0x1000;
			std::set<unsigned long> want;
			unsigned long top = 0;
			for (unsigned i = 0; i < n; ++i) {
				const unsigned long pages = 1 + rnd.getRandomNumber(64);
				list[i].address = (i > 1 && rnd.getRandomNumber(5) == 0) ? 0 : next;
				size[i] = (list[i].address || i <= 1) ? pages * 4096 : pages * 4096;
				if (list[i].address) {
					for (unsigned long a = list[i].address; a < list[i].address + size[i]; a += 4096)
						if (a >= imageStart)
							want.insert(a);
					// the break lies somewhere inside the last live block
					top = list[i].address + (rnd.getRandomNumber((unsigned)size[i]));
				}
				next += size[i] + 4096 * rnd.getRandomNumber(3);
			}
			Recorder r;
			unsigned long ok, bad;
			unsigned blocks;
			DOS::lockBlockList(list.data(), size.data(), n, imageStart, r, ok, bad, blocks);
			std::set<unsigned long> got;
			for (size_t k = 0; k < r.calls.size(); ++k)
				for (unsigned long a = r.calls[k].first; a < r.calls[k].first + r.calls[k].second; a += 4096) {
					TS_ASSERT(got.insert(a).second);	// no page twice
				}
			TS_ASSERT(got == want);
			pagesChecked += got.size();
			for (std::set<unsigned long>::const_iterator it = want.begin(); it != want.end(); ++it)
				if (*it >= (top & ~4095ul) + 4096)
					tailPages++;
			TS_ASSERT_EQUALS(ok, (unsigned long)want.size() * 4096ul);
		}
		TS_WARN((Common::String::format("lockranges model: 3000 lists, %lu pages checked, %lu of them above the break", pagesChecked, tailPages)).c_str());
	}
};
