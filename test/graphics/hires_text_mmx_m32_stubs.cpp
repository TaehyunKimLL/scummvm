// The few symbols the 32-bit MMX test runner (hires_text_mmx_m32.sh) needs besides text_compose, text_plane and
// banded_plane: the text console and the part of Graphics::Surface the tests touch. Not part of any ScummVM build.
#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include "common/textconsole.h"
#include "graphics/surface.h"

#include <stdio.h>
#include <stdlib.h>

void warning(const char *s, ...) {
	fprintf(stderr, "warning: %s\n", s);
}

void NORETURN_PRE error(const char *s, ...) {
	fprintf(stderr, "error: %s\n", s);
	abort();
}

namespace Graphics {

void Surface::init(int16 width, int16 height, int16 newPitch, void *newPixels, const PixelFormat &f) {
	w = width;
	h = height;
	pitch = newPitch;
	pixels = newPixels;
	format = f;
}

void Surface::create(int16 width, int16 height, const PixelFormat &f) {
	init(width, height, width * f.bytesPerPixel, calloc(width * height, f.bytesPerPixel), f);
}

void Surface::free() {
	::free(pixels);
	pixels = nullptr;
}

} // End of namespace Graphics
