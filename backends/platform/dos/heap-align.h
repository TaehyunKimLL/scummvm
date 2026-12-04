#ifndef BACKENDS_PLATFORM_DOS_HEAP_ALIGN_H
#define BACKENDS_PLATFORM_DOS_HEAP_ALIGN_H

// A large block (dos-heap.cpp) is a page-aligned DPMI block with a header in front, and the pointer handed out is
// `headerSize` bytes into the first page. It satisfies an alignment A only if A divides both the page size (the block's
// own alignment) and headerSize (the pointer's offset in it). With the 48-byte header that is 1, 2, 4, 8 and 16; a
// request for more (32, 64, ...) goes to the sbrk heap's memalign. The header is not grown to 64 bytes: every large
// block would cost 16 bytes more for alignments nothing asks for at that size.
namespace DOS {

inline bool largeBlockSatisfies(unsigned long alignment, unsigned long headerSize, unsigned long page) {
	return alignment != 0 && page % alignment == 0 && headerSize % alignment == 0;
}

} // End of namespace DOS

#endif
