#include <stdio.h>
#include <cpuid.h>
#include <mmintrin.h>
#include <stdlib.h>
/* Runs one MMX instruction while the FPU is emulated (387=N + libemu => CR0.EM set).
   Prints what happens: if the CPU raises an exception the program dies with a DJGPP exception dump
   (the gate in text_compose exists to prevent exactly this). */
extern char _8087;
__attribute__((target("mmx"), noinline))
static unsigned probe(void) {
	__m64 a = _mm_set1_pi8(1), b = _mm_set1_pi8((char)0xFF);
	unsigned lo = (unsigned)_mm_cvtsi64_si32(_mm_add_pi8(a, b));
	_mm_empty();
	return lo;
}
int main(int argc, char **argv) {
	unsigned a, b, c, d;
	__cpuid(1, a, b, c, d);
	printf("_8087=%d mmx_cpuid=%u\n", (int)_8087, (d >> 23) & 1);
	fflush(stdout);
	if (argc > 1) { printf("executing MMX now...\n"); fflush(stdout); printf("paddb=%08x\n", probe()); }
	return 0;
}
