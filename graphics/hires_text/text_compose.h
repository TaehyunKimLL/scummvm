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

#ifndef GRAPHICS_HIRES_TEXT_TEXT_COMPOSE_H
#define GRAPHICS_HIRES_TEXT_TEXT_COMPOSE_H

#include "common/rect.h"
#include "common/scummsys.h"

#include "graphics/pixelformat.h"

// The MMX composite is compiled in for: DOS i386; any x86 build given -DHIRES_TEXT_MMX; and x86-64 GNU-compatible host builds
// (configure's HAVE_AMD64), so that the default host `make test` exercises it. It stays off at run time until setUseMMX().
// Supported compilers: GCC (DJGPP's included) and clang, which both have <cpuid.h>, <mmintrin.h> and __attribute__((target)). The
// Intel compiler defines __GNUC__ but is not supported (configure does not treat it as GCC either), nor is any non-GNU one.
#if defined(__GNUC__) && !defined(__INTEL_COMPILER) && \
    ((defined(__DJGPP__) && defined(__i386__)) || (defined(HIRES_TEXT_MMX) && (defined(__i386__) || defined(__x86_64__))) || \
     (defined(HAVE_AMD64) && defined(__x86_64__)))
#define TEXT_COMPOSE_HAVE_MMX 1
#endif

namespace Graphics {

struct Surface;
class TextPlane;

/**
 * The sinks of hi-res text: a TextPlane's {index, coverage} pixels put on a
 * hi-res screen. Palettes are 256 entries of 8-bit R, G, B.
 */
namespace TextCompose {

enum Mode {
	kStamp,     ///< CLUT8 screen: the index where coverage >= 128
	kThreshold, ///< RGB screen: the palette colour where coverage >= 128
	kBlend      ///< RGB screen: the palette colour blended by coverage
};

/** (dst * (255 - a) + src * a + 127) / 255, the renderer's blend. */
inline byte blend(byte dst, byte src, byte a) {
	return (byte)(((uint32)dst * (255 - a) + (uint32)src * a + 127) / 255);
}

/**
 * The pixel @p dst of @p fmt with the colour (@p r, @p g, @p b) blended in by @p cov, in the channel widths of the format:
 * per channel (bg * (255 - cov) + fg * cov + 127) / 255 with bg the pixel's own channel value and fg the colour cut to the
 * channel (as PixelFormat::RGBToColor does). This is the arithmetic of the C renderer's RGB565/RGB555 targets
 * (graphics/svf/svf_draw.c blend565, blend555) and, at 8 bits a channel, the old 8-bit blend, so a 15/16-bit composite
 * equals the C targets exactly over one background colour. An alpha field is set opaque (all ones, as RGBToColor does).
 */
uint32 blendPixel(const PixelFormat &fmt, uint32 dst, byte r, byte g, byte b, byte cov);

/**
 * blendPixel() on a 2-byte format by table. For one text colour and coverage the blended value of every channel value is
 * computed once (at most 32 + 64 + 32 entries) and then looked up: three lookups and an OR a pixel instead of three
 * multiply-divides, which an emulated 486DX2-66 runs at 8.8 us a covered pixel (P7 plan, section 0.3). The result is
 * blendPixel()'s, bit for bit. Four slots, chosen by coverage >> 6, keep the pairs a line of a 2 bpp face alternates
 * between (85 and 170); any other coverage only costs a rebuild. Keep one object across the rows of a rectangle.
 */
class Blend16 {
public:
	/** Whether @p fmt is one Blend16 can tabulate: 2 bytes a pixel, channels of at most 6 bits (loss >= 2) that fit the 16 bits. */
	static bool supports(const PixelFormat &fmt);
	/** @p fmt must satisfy supports() (asserted). */
	explicit Blend16(const PixelFormat &fmt);
	/** blendPixel(fmt, dst, r, g, b, cov), any @p cov (callers use it for 1..254: 0 is nothing and 255 the colour). */
	uint16 blend(uint16 dst, byte r, byte g, byte b, byte cov) {
		Slot &s = _slot[cov >> 6];
		const uint32 key = (uint32)r << 24 | (uint32)g << 16 | (uint32)b << 8 | cov;
		if (!s.filled || s.key != key)
			fill(s, key, r, g, b, cov);
		return (uint16)(s.r[dst >> _rShift & _rMask] | s.g[dst >> _gShift & _gMask] | s.b[dst >> _bShift & _bMask] | _alpha);
	}

private:
	struct Slot {
		uint32 key;	// r << 24 | g << 16 | b << 8 | cov
		bool filled;	// false until the first fill: no key value can stand for an empty slot
		uint16 r[64], g[64], b[64];
	};
	void fill(Slot &s, uint32 key, byte r, byte g, byte b, byte cov);

	byte _rShift, _gShift, _bShift, _rLoss, _gLoss, _bLoss;
	uint16 _rMask, _gMask, _bMask, _alpha;
	Slot _slot[4];
};

/**
 * The MMX composite of the 2-byte kBlend (text_compose.cpp): byte-identical to the table and blendPixel() paths
 * (test/graphics/hires_text_mmx.h). Compiled in when TEXT_COMPOSE_HAVE_MMX is defined (above).
 * mmxSupported(): compiled in and CPUID reports MMX. setUseMMX(true) enables it only if mmxSupported() and the gate
 * (setMMXGate) allows it (returns the resulting state). A refused request is remembered: if a later setMMXGate() allows MMX, it
 * comes on without another setUseMMX(true). The default is off, the scalar table path being the reference. Not
 * thread safe: set it at start-up.
 */
bool mmxSupported();
bool setUseMMX(bool on);
bool useMMX();
/**
 * A hook that says whether MMX instructions may run at all: it must return false when the FPU is emulated (CR0.EM set, MMX
 * instructions then fault with #UD). The DOS backend installs DOS::fpuEmulated() negated; graphics/ knows nothing of backends/.
 * No gate (nullptr, the default) allows MMX. Installing a gate re-evaluates the state: a refusal switches MMX off at once.
 */
typedef bool (*MMXGate)();
void setMMXGate(MMXGate gate);
/**
 * 1 (default): the faster one in the DOSBox-X Pentium MMX measurements (mmx notes): blocks of four 0 are skipped, any other block goes pixel by pixel (255 stored
 * from the palette, the rest through the table). This mode executes no MMX instruction and never touches MMX state.
 * 0: vector arithmetic on partial blocks too (the only MMX code, in one function, emms on exit). Both exact.
 */
void setMMXMode(int mode);

/** CLUT8: @p dst[i] = @p index[i] where @p coverage[i] >= @p threshold. */
void stampSpan(byte *dst, const byte *index, const byte *coverage, int n, byte threshold = 128);

/**
 * RGB, over the pixels already in @p dst (2 or 4 bytes a pixel in @p fmt):
 * kThreshold writes the text colour at coverage >= 128, kBlend blends it in
 * by coverage. A pixel without coverage is not touched. On a 2-byte format kBlend goes through @p table when given
 * (else one made for this call). @p direct (2-byte kBlend, no @p table): blendPixel() per pixel, no table made; it is
 * the faster way for rows of 8-bit coverage (measured, T4 3.9) and gives the same pixels.
 */
void composeSpan(byte *dst, const PixelFormat &fmt, const byte *index, const byte *coverage, int n,
                 const byte *paletteRGB, Mode mode, Blend16 *table = nullptr, bool direct = false);

/**
 * RGB from a CLUT8 hi-res frame row: every pixel of @p dst becomes
 * @p frame's palette colour cut to the screen format's channels (as
 * PixelFormat::RGBToColor does) with the text blended over it in those channel widths (blendPixel()). @p index / @p coverage may be null:
 * no text on the row.
 */
void convertSpan(byte *dst, const PixelFormat &fmt, const byte *frame, const byte *index, const byte *coverage, int n,
                 const byte *paletteRGB, Mode mode, Blend16 *table = nullptr);

/**
 * Whether composeRows()/compositeRect() blend this plane's rows pixel by pixel with blendPixel() instead of through the
 * 2-byte table: 2-byte format, kBlend, 8-bit (not packed) coverage, and no MMX (T4 3.9: 4.7 vs 29 ns/px on 8-bit coverage).
 */
bool blendsDirectly(const TextPlane &plane, const PixelFormat &fmt, Mode mode);

/**
 * The rows of @p plane inside @p rect (clipped to the plane) over RGB pixels at @p dst, which is where plane pixel
 * (@p originX, @p originY) lives, @p pitch bytes a row. One routine for compositeRect() and for the SCI driver, so that the
 * direct/table choice cannot differ between them.
 */
void composeRows(const TextPlane &plane, const Common::Rect &rect, byte *dst, int pitch, int originX, int originY,
                 const PixelFormat &fmt, const byte *paletteRGB, Mode mode);

/**
 * @p plane over @p dst inside @p rect (hi-res, clipped to both): kStamp on a
 * CLUT8 @p dst, kThreshold or kBlend on a 2 or 4 byte one. false (nothing
 * drawn) for any other pairing.
 */
bool compositeRect(const TextPlane &plane, const Common::Rect &rect, Surface &dst, const byte *paletteRGB, Mode mode);

/**
 * @p frame (CLUT8, the size of @p plane) and @p plane into @p dst (2 or 4
 * bytes a pixel, the same size) inside @p rect, through convertSpan().
 */
bool presentRect(const TextPlane &plane, const Surface &frame, const Common::Rect &rect, Surface &dst,
                 const byte *paletteRGB, Mode mode);

} // End of namespace TextCompose
} // End of namespace Graphics

#endif
