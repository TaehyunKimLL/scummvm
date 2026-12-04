#include <cxxtest/TestSuite.h>
#include "backends/platform/dos/heap-align.h"

class DosHeapAlignTestSuite : public CxxTest::TestSuite {
public:
	// A large block's pointer is page start + header: it is aligned to A exactly when A divides both. Model: look at the
	// address itself, for every alignment 1..4096 and many page-aligned block addresses.
	void test_largeBlockPointerHonoursAlignment() {
		const unsigned long header = 48, page = 4096;
		unsigned long satisfied = 0;
		for (unsigned long a = 1; a <= 4096; ++a) {
			bool every = true;
			for (unsigned long blockNo = 1; blockNo <= 64; ++blockNo) {
				const unsigned long ptr = blockNo * page * 37 + header;	// any page-aligned block + the header
				if (ptr % a != 0)
					every = false;
			}
			// The predicate may say yes only where the model's pointer is aligned in every block, and (for powers of two,
			// the only alignments memalign takes) no only where it is not.
			const bool says = DOS::largeBlockSatisfies(a, header, page);
			if (says)
				TS_ASSERT(every);
			if ((a & (a - 1)) == 0)
				TS_ASSERT_EQUALS(says, every);
			satisfied += says;
		}
		TS_ASSERT_EQUALS(satisfied, 5ul);	// 1, 2, 4, 8, 16
		TS_ASSERT(!DOS::largeBlockSatisfies(32, header, page));
		TS_ASSERT(!DOS::largeBlockSatisfies(64, header, page));
		TS_ASSERT(!DOS::largeBlockSatisfies(0, header, page));
		TS_ASSERT(DOS::largeBlockSatisfies(16, header, page));
	}
};
