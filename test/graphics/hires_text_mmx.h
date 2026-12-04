#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include <cxxtest/TestSuite.h>

#include "common/endian.h"
#include "graphics/hires_text/text_compose.h"
#include "graphics/hires_text/text_plane.h"
#include "graphics/surface.h"

#include <stdio.h>
#include <string.h>

// The MMX composite against its own reference: blendPixel() (a division per channel, no table, no shared code with the MMX
// arithmetic) with coverage 0 = untouched and 255 = RGBToColor().
// Where it runs: TEXT_COMPOSE_HAVE_MMX (text_compose.h) is defined for DOS i386, for -DHIRES_TEXT_MMX x86 builds, and for
// every x86-64 host build (configure's HAVE_AMD64), so the default `make test` on an x86-64 host runs it for real: there
// the __m64 intrinsics compile to SSE2, which checks the arithmetic but not real MMX registers or EMMS. Real MMX is run by
// test/graphics/hires_text_mmx_m32.sh (gcc -m32 -mno-sse). When MMX is not compiled in (other CPUs) the tests pass without
// checking anything and say so; when it is compiled in but unavailable they fail.
class HiResTextMMXTestSuite : public CxxTest::TestSuite {
	typedef Graphics::PixelFormat PF;
	static const PF *formats(uint &n) {
		static const PF f[] = {
			PF(2, 5, 6, 5, 0, 11, 5, 0, 0),  // RGB565
			PF(2, 5, 5, 5, 0, 10, 5, 0, 0),  // RGB555
			PF(2, 5, 5, 5, 1, 10, 5, 0, 15), // ARGB1555
			PF(2, 5, 5, 5, 1, 11, 6, 1, 0),  // RGBA5551
			PF(2, 5, 6, 5, 0, 0, 5, 11, 0)   // BGR565
		};
		n = ARRAYSIZE(f);
		return f;
	}

	static uint32 refPixel(const PF &f, uint32 d, const byte *pal, byte idx, byte cov) {
		const byte *c = pal + idx * 3;
		if (!cov)
			return d;
		if (cov == 255)
			return f.RGBToColor(c[0], c[1], c[2]);
		return Graphics::TextCompose::blendPixel(f, d, c[0], c[1], c[2], cov);
	}

	// A palette whose every channel takes all 256 values over the 256 entries (the channels at different strides).
	static void makePalette(byte *pal) {
		for (int k = 0; k < 256; ++k) {
			pal[k * 3] = (byte)k;
			pal[k * 3 + 1] = (byte)(k * 7 + 3);
			pal[k * 3 + 2] = (byte)(k * 13 + 101);
		}
	}

	static void warnCount(const char *what, unsigned long long n) {
		char buf[96];
		snprintf(buf, sizeof buf, "[%s: %llu pixels] ", what, n);
		TS_WARN(buf);
	}

	bool enable(int mode) {
		Graphics::TextCompose::setMMXGate(nullptr);
		Graphics::TextCompose::setMMXMode(mode);
		const bool on = Graphics::TextCompose::setUseMMX(true);
#ifdef TEXT_COMPOSE_HAVE_MMX
		TS_ASSERT(on); // compiled in: a CPU without MMX or a refusing gate must not pass silently
#endif
		if (!on)
			TS_WARN("[hires_text_mmx: MMX not compiled in, nothing checked]");
		return on;
	}

	struct Off {
		~Off() {
			Graphics::TextCompose::setUseMMX(false);
			Graphics::TextCompose::setMMXGate(nullptr);
			Graphics::TextCompose::setMMXMode(1);
		}
	};

	// One row through composeSpan() with MMX on, against the reference; counts mismatching pixels.
	static uint32 checkRow(const PF &f, const uint16 *dst0, const byte *idx, const byte *cov, int n, const byte *pal) {
		uint16 dst[1024];
		for (int i = 0; i < n; ++i)
			dst[i] = dst0[i];
		Graphics::TextCompose::composeSpan((byte *)dst, f, idx, cov, n, pal, Graphics::TextCompose::kBlend);
		uint32 bad = 0;
		for (int i = 0; i < n; ++i)
			if (dst[i] != (uint16)refPixel(f, dst0[i], pal, idx[i], cov[i]))
				++bad;
		return bad;
	}

	// (dst, coverage) exhaustive: every 16-bit pixel at every coverage 0..255, the colour rotating over the palette.
	void run_everyPixelEveryCoverage(int mode) {
		Off off;
		if (!enable(mode))
			return;
		uint nf;
		const PF *f = formats(nf);
		byte pal[768];
		makePalette(pal);
		uint32 bad = 0;
		uint64 checked = 0;
		for (uint i = 0; i < nf; ++i)
			for (uint cov = 0; cov < 256; ++cov)
				for (uint32 d = 0; d < 65536; d += 64) {
					uint16 dst[64];
					byte idx[64], cv[64];
					for (int k = 0; k < 64; ++k) {
						dst[k] = (uint16)(d + k);
						idx[k] = (byte)(d / 64 + k * 5 + cov);
						cv[k] = (byte)cov;
					}
					bad += checkRow(f[i], dst, idx, cv, 64, pal);
					checked += 64;
				}
		warnCount("mmx exhaustive A", checked);
		TS_ASSERT_EQUALS(bad, 0u);
	}

	// (colour, coverage) exhaustive against 256 spread backgrounds, and (colour, dst) against every coverage.
	void run_everyColourEveryCoverage(int mode) {
		Off off;
		if (!enable(mode))
			return;
		uint nf;
		const PF *f = formats(nf);
		byte pal[768];
		makePalette(pal);
		uint32 bad = 0;
		uint64 checked = 0;
		for (uint i = 0; i < nf; ++i)
			for (uint cov = 0; cov < 256; ++cov)
				for (uint ci = 0; ci < 256; ++ci)
					for (uint j = 0; j < 256; j += 64) {
						uint16 dst[64];
						byte idx[64], cv[64];
						for (int k = 0; k < 64; ++k) {
							dst[k] = (uint16)((j + k) * 257 + ci * 31);
							idx[k] = (byte)ci;
							cv[k] = (byte)cov;
						}
						bad += checkRow(f[i], dst, idx, cv, 64, pal);
						checked += 64;
					}
		warnCount("mmx exhaustive B", checked);
		TS_ASSERT_EQUALS(bad, 0u);
	}

	// Per channel exhaustive: every (background channel value, colour channel value, coverage) with the three channels at
	// different colour offsets (so each channel meets each pairing), in every format.
	void run_everyChannelTriple(int mode) {
		Off off;
		if (!enable(mode))
			return;
		uint nf;
		const PF *f = formats(nf);
		uint32 bad = 0;
		uint64 checked = 0;
		for (uint i = 0; i < nf; ++i)
			for (uint cov = 0; cov < 256; ++cov)
				for (uint fv = 0; fv < 256; ++fv) {
					byte pal[768];
					for (int k = 0; k < 256; ++k) {
						pal[k * 3] = (byte)fv;
						pal[k * 3 + 1] = (byte)(fv + 85);
						pal[k * 3 + 2] = (byte)(fv + 170);
					}
					for (uint v0 = 0; v0 < 256; v0 += 64) {
						uint16 dst[64];
						byte idx[64], cv[64];
						for (int k = 0; k < 64; ++k) {
							const uint v = v0 + k;
							dst[k] = (uint16)f[i].RGBToColor((byte)v, (byte)(v + 85), (byte)(v + 170));
							idx[k] = (byte)k;
							cv[k] = (byte)cov;
						}
						bad += checkRow(f[i], dst, idx, cv, 64, pal);
						checked += 64;
					}
				}
		warnCount("mmx channel triples", checked);
		TS_ASSERT_EQUALS(bad, 0u);
	}

	// Random rows: random lengths 0..1023 (tails, short rows), blocks of 0, 255 and mixed coverage, random palettes.
	void run_randomRows(int mode) {
		Off off;
		if (!enable(mode))
			return;
		uint nf;
		const PF *f = formats(nf);
		uint32 s = 99;
		uint32 bad = 0;
		uint64 checked = 0;
		for (uint i = 0; i < nf; ++i)
			for (int row = 0; row < 40000; ++row) {
				byte pal[768];
				uint16 dst[1024];
				byte idx[1024], cv[1024];
				for (int k = 0; k < 768; ++k) {
					s = s * 1103515245 + 12345;
					pal[k] = (byte)(s >> 16);
				}
				s = s * 1103515245 + 12345;
				const int n = (s >> 16) % 1024;
				int blk = 0;
				for (int k = 0; k < n; ++k) {
					s = s * 1103515245 + 12345;
					if (k % 4 == 0)
						blk = (s >> 20) % 4;
					dst[k] = (uint16)(s >> 8);
					idx[k] = (byte)(s >> 5);
					cv[k] = blk == 0 ? 0 : blk == 1 ? 255 : (byte)(s >> 12);
					if (blk == 3 && (s & 0x100))
						cv[k] = (byte)(s & 1 ? 255 : 0);
				}
				bad += checkRow(f[i], dst, idx, cv, n, pal);
				checked += n;
			}
		warnCount("mmx random", checked);
		TS_ASSERT_EQUALS(bad, 0u);
	}

	// x87 sanity after a call: with MMX state left live (no EMMS) the x87 tag word reads "all full", and the next long double
	// load overflows the stack and yields NaN. Only a real MMX build (-m32) can fail this; the host x86-64 SSE2 one cannot.
	static bool fpuOk() {
		volatile long double x = 1.5L;
		volatile long double y = x * 2.0L + 0.25L;
		volatile long double z = y / 3.25L;
		return y == 3.25L && z == 1.0L;
	}

	// Past the end of the row nothing is written, and the x87 is usable after every call (EMMS), whatever the blocks:
	// all coverage 0, all 255, partial, mixed, 1 pixel ... 12 pixels and more.
	void run_noOverrunAndEmms(int mode) {
		Off off;
		if (!enable(mode))
			return;
		const PF f(2, 5, 6, 5, 0, 11, 5, 0, 0);
		byte pal[768];
		makePalette(pal);
		TS_ASSERT(fpuOk());
		for (int kind = 0; kind < 5; ++kind)
			for (int n = 0; n < 40; ++n) {
				uint16 dst[48];
				byte idx[48], cv[48];
				for (int k = 0; k < 48; ++k) {
					dst[k] = 0xA5A5;
					idx[k] = (byte)k;
					cv[k] = kind == 0 ? 0 : kind == 1 ? 255 : kind == 2 ? (byte)(k * 11 + 1) : kind == 3 ? (k / 4 % 3 == 0 ? 0 : k / 4 % 3 == 1 ? 255 : 90) : (byte)(k % 5 == 0 ? 0 : k % 5 == 1 ? 255 : 128);
				}
				Graphics::TextCompose::composeSpan((byte *)dst, f, idx, cv, n, pal, Graphics::TextCompose::kBlend);
				for (int k = 0; k < 48; ++k) {
					const uint16 want = k < n ? (uint16)refPixel(f, 0xA5A5, pal, idx[k], cv[k]) : 0xA5A5;
					TS_ASSERT_EQUALS(dst[k], want);
				}
				TS_ASSERT(fpuOk());
			}
	}

	// One span at every 2-byte-aligned offset (0..3 pixels: all phases against 8 bytes) in a guarded buffer, compared with the
	// reference; the pixels around the span must stay.
	void run_oddOffsets(int mode) {
		Off off;
		if (!enable(mode))
			return;
		// The five formats, ARGB4444 (4-bit alpha, Blend16 takes it) and one Blend16 refuses (7-bit red: loss 1).
		static const PF f[7] = { PF(2, 5, 6, 5, 0, 11, 5, 0, 0), PF(2, 5, 5, 5, 0, 10, 5, 0, 0), PF(2, 5, 5, 5, 1, 10, 5, 0, 15),
		                         PF(2, 5, 5, 5, 1, 11, 6, 1, 0), PF(2, 5, 6, 5, 0, 0, 5, 11, 0), PF(2, 4, 4, 4, 4, 8, 4, 0, 12),
		                         PF(2, 7, 5, 4, 0, 9, 4, 0, 0) };
		const uint nf = 7;
		uint32 s = 7;
		uint64 checked = 0;
		uint32 bad = 0;
		for (uint i = 0; i < nf; ++i)
			for (int rep = 0; rep < 6000; ++rep) {
				byte pal[768];
				for (int k = 0; k < 768; ++k) {
					s = s * 1103515245 + 12345;
					pal[k] = (byte)(s >> 16);
				}
				const int phase = rep % 4;
				s = s * 1103515245 + 12345;
				const int n = (s >> 16) % 70;
				uint16 buf[8 + 70 + 8], orig[8 + 70 + 8];
				byte idx[70], cv[70];
				int m = 0;
				for (int k = 0; k < n; ++k) {
					s = s * 1103515245 + 12345;
					if (k % 4 == 0)
						m = (s >> 20) % 4;
					idx[k] = (byte)(s >> 5);
					cv[k] = m == 0 ? 0 : m == 1 ? 255 : (byte)(s >> 12);
				}
				for (int k = 0; k < 86; ++k) {
					s = s * 1103515245 + 12345;
					buf[k] = orig[k] = (uint16)(s >> 8);
				}
				Graphics::TextCompose::composeSpan((byte *)(buf + 4 + phase), f[i], idx, cv, n, pal, Graphics::TextCompose::kBlend);
				for (int k = 0; k < 86; ++k) {
					const int j = k - 4 - phase;
					const uint16 want = j >= 0 && j < n ? (uint16)refPixel(f[i], orig[k], pal, idx[j], cv[j]) : orig[k];
					if (buf[k] != want)
						++bad;
				}
				checked += n;
			}
		warnCount("mmx odd offsets", checked);
		TS_ASSERT_EQUALS(bad, 0u);
	}

	// One Blend16 kept across many rows (colours and coverages changing from row to row, as a rectangle does), with the MMX
	// path on, against the same rows done with MMX off and the reference.
	void run_tableReuse(int mode) {
		Off off;
		if (!enable(mode))
			return;
		uint nf;
		const PF *f = formats(nf);
		uint32 s = 31;
		uint32 bad = 0;
		uint64 checked = 0;
		for (uint i = 0; i < nf; ++i) {
			Graphics::TextCompose::Blend16 table(f[i]);
			Graphics::TextCompose::Blend16 table2(f[i]);
			byte pal[768];
			for (int k = 0; k < 768; ++k) {
				s = s * 1103515245 + 12345;
				pal[k] = (byte)(s >> 16);
			}
			for (int row = 0; row < 3000; ++row) {
				uint16 a[300], b[300], d0[300];
				byte idx[300], cv[300];
				memset(d0, 0, sizeof d0);
				s = s * 1103515245 + 12345;
				const int n = 1 + (s >> 16) % 299;
				const int sets = 1 + (s >> 8) % 4; // few distinct colours/coverages: the slots are hit, then replaced
				for (int k = 0; k < n; ++k) {
					s = s * 1103515245 + 12345;
					d0[k] = (uint16)(s >> 8);
					idx[k] = (byte)((s >> 4) % sets + row % 7);
					const uint32 r = (s >> 13) % 6;
					cv[k] = r == 0 ? 0 : r == 1 ? 255 : r == 2 ? 85 : r == 3 ? 170 : (byte)(s >> 3);
				}
				memcpy(a, d0, sizeof a);
				memcpy(b, d0, sizeof b);
				Graphics::TextCompose::composeSpan((byte *)a, f[i], idx, cv, n, pal, Graphics::TextCompose::kBlend, &table);
				Graphics::TextCompose::setUseMMX(false);
				Graphics::TextCompose::composeSpan((byte *)b, f[i], idx, cv, n, pal, Graphics::TextCompose::kBlend, &table2);
				Graphics::TextCompose::setUseMMX(true);
				for (int k = 0; k < n; ++k)
					if (a[k] != b[k] || a[k] != (uint16)refPixel(f[i], d0[k], pal, idx[k], cv[k]))
						++bad;
				checked += n;
			}
		}
		warnCount("mmx table reuse", checked);
		TS_ASSERT_EQUALS(bad, 0u);
	}

	// compositeRect() over a real TextPlane into a surface with padded pitch: odd rects, scale 1 and 2, spans wider than the
	// 256-pixel chunk, RGB565 and RGB555; everything outside the rect must stay.
	void run_compositeRect(int mode) {
		Off off;
		if (!enable(mode))
			return;
		const PF fm[2] = { PF(2, 5, 6, 5, 0, 11, 5, 0, 0), PF(2, 5, 5, 5, 0, 10, 5, 0, 0) };
		uint32 s = 5;
		uint32 bad = 0;
		uint64 checked = 0;
		byte pal[768];
		makePalette(pal);
		for (int scale = 1; scale <= 2; ++scale)
			for (int fi = 0; fi < 2; ++fi)
				for (int rep = 0; rep < 12; ++rep) {
					const int lowW = 150 + rep * 13, lowH = 12 + rep % 5; // up to 600 wide at scale 2 (> 2 chunks)
					Graphics::TextPlane plane;
					TS_ASSERT(plane.create(lowW, lowH, scale));
					const int W = plane.getWidth(), H = plane.getHeight();
					for (int y = 0; y < H; ++y) {
						if (y % 3 == 2)
							continue;
						for (int x = 0; x < W; ++x) {
							s = s * 1103515245 + 12345;
							const uint32 r = (s >> 12) % 8;
							if (r < 3)
								continue;
							plot(plane, x, y, r == 3 ? 255 : r == 4 ? 85 : r == 5 ? 170 : (byte)((s >> 3) | 1), (byte)((x / 7 + y) % 5 + 1));
						}
					}
					const int pitchPx = W + 3 + rep % 4; // padded pitch, odd pixel counts too
					const int surfH = H + 2;
					uint16 *px = new uint16[pitchPx * surfH], *orig = new uint16[pitchPx * surfH];
					for (int k = 0; k < pitchPx * surfH; ++k) {
						s = s * 1103515245 + 12345;
						px[k] = orig[k] = (uint16)(s >> 8);
					}
					Graphics::Surface surf;
					surf.init(W, surfH, pitchPx * 2, px, fm[fi]);
					Common::Rect r(1 + rep % 3, 1 + rep % 2, W - 1 - rep % 5, H - rep % 3); // odd edges
					TS_ASSERT(Graphics::TextCompose::compositeRect(plane, r, surf, pal, Graphics::TextCompose::kBlend));
					Common::Rect clip(r);
					clip.clip(Common::Rect(W, H));
					for (int y = 0; y < surfH; ++y)
						for (int x = 0; x < pitchPx; ++x) {
							const uint16 o = orig[y * pitchPx + x];
							uint16 want = o;
							if (x < W && clip.contains(x, y)) {
								want = (uint16)refPixel(fm[fi], o, pal, plane.getIndex(x, y), plane.getCoverage(x, y));
								++checked;
							}
							if (px[y * pitchPx + x] != want)
								++bad;
						}
					delete[] px;
					delete[] orig;
				}
		warnCount("mmx compositeRect", checked);
		TS_ASSERT_EQUALS(bad, 0u);
	}

	static void plot(Graphics::TextPlane &plane, int x, int y, byte cov, byte index) {
		plane.plot(x, y, cov, index);
	}

	// 4-byte formats (both kBlend and kThreshold) and the 2-byte kThreshold with MMX on: MMX only takes the 2-byte kBlend,
	// everything else must be untouched by it; compared with the reference and with MMX off.
	void run_otherPaths(int mode) {
		Off off;
		if (!enable(mode))
			return;
		const PF fm[3] = { PF(4, 8, 8, 8, 0, 16, 8, 0, 0), PF(4, 8, 8, 8, 8, 24, 16, 8, 0), PF(2, 5, 6, 5, 0, 11, 5, 0, 0) };
		uint32 s = 77;
		uint32 bad = 0;
		uint64 checked = 0;
		for (int fi = 0; fi < 3; ++fi)
			for (int m = 0; m < 2; ++m) {
				const Graphics::TextCompose::Mode cm = m ? Graphics::TextCompose::kBlend : Graphics::TextCompose::kThreshold;
				if (fi == 2 && m)
					continue; // 2-byte kBlend is the other tests'
				const int bpp = fm[fi].bytesPerPixel;
				for (int rep = 0; rep < 4000; ++rep) {
					byte pal[768], idx[80], cv[80];
					byte a[80 * 4], b[80 * 4], d0[80 * 4];
					for (int k = 0; k < 768; ++k) {
						s = s * 1103515245 + 12345;
						pal[k] = (byte)(s >> 16);
					}
					s = s * 1103515245 + 12345;
					const int n = (s >> 16) % 80;
					int blk = 0;
					for (int k = 0; k < 80; ++k) {
						s = s * 1103515245 + 12345;
						if (k % 4 == 0)
							blk = (s >> 20) % 4;
						idx[k] = (byte)(s >> 5);
						cv[k] = blk == 0 ? 0 : blk == 1 ? 255 : blk == 2 ? (byte)(s >> 12) : (byte)((s >> 12) | 127);
						if (bpp == 2)
							WRITE_UINT16(d0 + 2 * k, (uint16)(s >> 8));
						else
							WRITE_UINT32(d0 + 4 * k, s * 2654435761u);
					}
					memcpy(a, d0, sizeof a);
					memcpy(b, d0, sizeof b);
					Graphics::TextCompose::composeSpan(a, fm[fi], idx, cv, n, pal, cm);
					Graphics::TextCompose::setUseMMX(false);
					Graphics::TextCompose::composeSpan(b, fm[fi], idx, cv, n, pal, cm);
					Graphics::TextCompose::setUseMMX(true);
					for (int k = 0; k < 80; ++k) {
						uint32 want = bpp == 2 ? READ_UINT16(d0 + 2 * k) : READ_UINT32(d0 + 4 * k);
						const uint32 got = bpp == 2 ? READ_UINT16(a + 2 * k) : READ_UINT32(a + 4 * k);
						const uint32 plain = bpp == 2 ? READ_UINT16(b + 2 * k) : READ_UINT32(b + 4 * k);
						if (k < n && cv[k]) {
							const byte *c = pal + idx[k] * 3;
							if (cm == Graphics::TextCompose::kThreshold)
								want = cv[k] >= 128 ? fm[fi].RGBToColor(c[0], c[1], c[2]) : want;
							else
								want = cv[k] == 255 ? fm[fi].RGBToColor(c[0], c[1], c[2])
								                    : Graphics::TextCompose::blendPixel(fm[fi], want, c[0], c[1], c[2], cv[k]);
						}
						if (got != want || plain != want)
							++bad;
					}
					checked += n;
				}
			}
		warnCount("mmx other paths", checked);
		TS_ASSERT_EQUALS(bad, 0u);
	}

	// The gate: a refusing gate keeps MMX off (setUseMMX returns false, useMMX() false, output still the scalar one) and a
	// gate installed while MMX is on switches it off at once; an allowing gate or none lets it on.
	void run_gate() {
		Off off;
		using namespace Graphics::TextCompose;
		if (!enable(1))
			return;
		TS_ASSERT(useMMX());
		setMMXGate(refuse);
		TS_ASSERT(!useMMX()); // installed while on: off at once
		TS_ASSERT(!setUseMMX(true));
		TS_ASSERT(!useMMX());
		const PF f(2, 5, 6, 5, 0, 11, 5, 0, 0);
		byte pal[768], idx[40], cv[40];
		uint16 d[40], e[40];
		makePalette(pal);
		for (int k = 0; k < 40; ++k) {
			d[k] = e[k] = (uint16)(k * 1237);
			idx[k] = (byte)k;
			cv[k] = (byte)(k % 3 ? k * 6 + 1 : 255);
		}
		composeSpan((byte *)d, f, idx, cv, 40, pal, kBlend);
		for (int k = 0; k < 40; ++k)
			TS_ASSERT_EQUALS(d[k], (uint16)refPixel(f, e[k], pal, idx[k], cv[k]));
		setMMXGate(allow);
		TS_ASSERT(useMMX()); // the request (setUseMMX(true)) was kept: an allowing gate brings it back
		TS_ASSERT(setUseMMX(true));
		setMMXGate(nullptr);
		TS_ASSERT(useMMX());
		TS_ASSERT(!setUseMMX(false));
		setMMXGate(refuse);
		setMMXGate(nullptr);
		TS_ASSERT(!useMMX()); // not requested: stays off
	}
	static bool refuse() { return false; }
	static bool allow() { return true; }

public:
	// First in the suite (cxxtest runs in declaration order): nothing has turned MMX on yet.
	void test_defaultOff() {
		TS_ASSERT(!Graphics::TextCompose::useMMX());
	}

	void test_everyPixelEveryCoverage() {
		run_everyPixelEveryCoverage(0);
		run_everyPixelEveryCoverage(1);
	}

	void test_everyColourEveryCoverage() {
		run_everyColourEveryCoverage(0);
		run_everyColourEveryCoverage(1);
	}

	void test_everyChannelTriple() {
		run_everyChannelTriple(0);
		run_everyChannelTriple(1);
	}

	void test_randomRows() {
		run_randomRows(0);
		run_randomRows(1);
	}

	void test_noOverrunAndEmms() {
		run_noOverrunAndEmms(0);
		run_noOverrunAndEmms(1);
	}

	void test_oddOffsets() {
		run_oddOffsets(0);
		run_oddOffsets(1);
	}

	void test_tableReuse() {
		run_tableReuse(0);
		run_tableReuse(1);
	}

	void test_compositeRect() {
		run_compositeRect(0);
		run_compositeRect(1);
	}

	void test_otherPaths() {
		run_otherPaths(0);
		run_otherPaths(1);
	}

	void test_gate() {
		run_gate();
	}
};
