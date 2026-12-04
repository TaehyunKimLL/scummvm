#ifndef BACKENDS_PLATFORM_DOS_LOCK_RANGES_H
#define BACKENDS_PLATFORM_DOS_LOCK_RANGES_H

// The ranges DOS::lockAll() locks out of DJGPP's block list (__djgpp_memory_handle_list / _size). crt0 locks a whole DPMI
// block when it allocates one, and its sbrk() moves the break inside a block without any DPMI call: memory carved
// from the part of a block above the current break after lockAll() is never locked by anyone but lockAll(). So each
// block is locked through its end (address + size), not only up to the break. A block wholly below imageStart is
// skipped; one that starts below it is cut at imageStart.
namespace DOS {

// Calls lock(begin, bytes) -> bool for every block; counts the blocks and the bytes locked and failed.
template<class Entry, class Size, class Lock>
void lockBlockList(const Entry *list, const Size *size, unsigned count, unsigned long imageStart,
                   Lock &&lock, unsigned long &lockedBytes, unsigned long &failedBytes, unsigned &blocks) {
	lockedBytes = failedBytes = 0;
	blocks = 0;
	for (unsigned i = 0; i < count; ++i) {
		const unsigned long a = (unsigned long)list[i].address;
		const unsigned long s = (unsigned long)size[i];
		if ((i > 1 && !a) || !s)
			continue;
		const unsigned long b = a > imageStart ? a : imageStart, e = a + s;
		if (b >= e)
			continue;
		blocks++;
		if (lock(b, e - b))
			lockedBytes += e - b;
		else
			failedBytes += e - b;
	}
}

// The fallback without a block list: the break rounded up to the page that holds it (a block ends on a page).
inline unsigned long lockFallbackEnd(unsigned long top, unsigned long page) {
	return (top + page - 1) & ~(page - 1);
}

} // End of namespace DOS

#endif
