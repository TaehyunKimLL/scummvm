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

// P10 T4 measurements (compose speed on real TrueType rows, RSS and timing of whole font sets). Not a test: it does nothing
// unless the working directory holds hires-measure/ . To reproduce (on a host that may take load: use ~/.local/bin/heavy):
//   mkdir run && cd run && mkdir hires-measure && ln -s <hires-test-fonts> .
//   roots.txt   one data root per line (the dir holding fonts-cjk.dat, hires_text/fonts/...)
//   cps.txt     hex code points, blank separated (the characters to draw)
//   zmaps.txt   one HIRESTTF.MAP path per line (one map per run gives clean RSS numbers)
//   zfit.txt    optional "0" or "1": only the no-fit or only the fit-box pass
//   fill.txt    optional: also draw every Hangul syllable and CJK ideograph until the raster cache budget is reached
//   ./runner HiResTextMeasureTestSuite       results in hires-measure/out.txt
#include <cxxtest/TestSuite.h>

#include "common/fs.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/file.h"

#include "graphics/hires_text/font_set.h"
#include "graphics/hires_text/hires_files.h"
#include "graphics/hires_text/id_plan.h"
#include "graphics/hires_text/text_compose.h"
#include "graphics/hires_text/text_plane.h"
#include "graphics/hires_text/ttf_glyph_source.h"
#include "graphics/hires_text/ttfface.h"
#include "graphics/pixelformat.h"

#include "test/system/null_osystem.h"

class HiResTextMeasureTestSuite : public CxxTest::TestSuite {
	static Common::Array<Common::String> lines(const char *path) {
		Common::Array<Common::String> out;
		Common::ScopedPtr<Common::SeekableReadStream> f(Common::FSNode(Common::Path(path, '/')).createReadStream());
		if (!f)
			return out;
		while (!f->eos()) {
			Common::String l = f->readLine();
			l.trim();
			if (!l.empty())
				out.push_back(l);
		}
		return out;
	}

	static uint rssKb(const char *key) {
		Common::ScopedPtr<Common::SeekableReadStream> f(Common::FSNode(Common::Path("/proc/self/status")).createReadStream());
		if (!f)
			return 0;
		while (!f->eos()) {
			Common::String l = f->readLine();
			if (l.hasPrefix(key))
				return (uint)atoi(l.c_str() + strlen(key));
		}
		return 0;
	}

	static void plotTo(void *ctx, int16 x, int16 y, uint8 c) {
		struct Img { byte *v; int w, h; } *i = static_cast<Img *>(ctx);
		if (x < 0 || y < 0 || x >= i->w || y >= i->h || !c)
			return;
		i->v[y * i->w + x] = MAX<byte>(i->v[y * i->w + x], c);
	}

	uint32 ms() { return g_system->getMillis(true); }

	Common::String out;
	void say(const Common::String &s) {
		out += s + "\n";
	}

public:
	void setUp() override { Common::install_null_g_system(); }
	void tearDown() override { Common::uninstall_null_g_system(); }

	void test_measure() {
		if (!Common::FSNode(Common::Path("hires-measure")).isDirectory())
			return;
		const Common::Array<Common::String> roots = lines("hires-measure/roots.txt");
		const Common::Array<Common::String> mapsToUse = lines("hires-measure/zmaps.txt");
		const Common::Array<Common::String> cpsL = lines("hires-measure/cps.txt");
		Common::Array<uint32> cps;
		for (uint i = 0; i < cpsL.size(); ++i) {
			const char *p = cpsL[i].c_str();
			while (*p) {
				while (*p == ' ' || *p == '\t')
					++p;
				if (!*p)
					break;
				char *e;
				cps.push_back((uint32)strtoul(p, &e, 16));
				p = e;
			}
		}
		say(Common::String::format("rss baseline: VmRSS %u kB VmHWM %u kB; %u code points", rssKb("VmRSS:"), rssKb("VmHWM:"), cps.size()));

		// ---- A: compose speed on real TrueType rows ----
		{
			Graphics::TtfLibrary lib;
			Common::String err;
			Common::SeekableReadStream *st = Common::FSNode(Common::Path("hires-test-fonts/NanumGothic-Bold.ttf")).createReadStream();
			Graphics::TtfFace *face = st ? lib.openFace(st, "ng", 0, false, err) : nullptr;
			if (face) {
				Graphics::TtfSizedFace *sf = lib.sizedFace(face, 16, Graphics::kHiResHintNormal, 16, 14);
				Graphics::TtfGlyphSource ttf(sf);
				const int W = 1920, H = 20;
				Common::Array<byte> cov(W * H), cov2(W * H), idx(W * H, 1);
				struct Img { byte *v; int w, h; } img = { cov.data(), W, H };
				int x = 0;
				for (uint i = 0; i < cps.size() && x + 16 < W; ++i)
					if (cps[i] >= 0xAC00 && cps[i] < 0xD7A4 && ttf.has(cps[i])) {
						ttf.drawCoverage(cps[i], x, 15, W, H, plotTo, &img, nullptr);
						x += 16;
					}
				uint partial = 0, ink = 0;
				bool seen[256] = {};
				uint distinct = 0;
				for (int i = 0; i < W * H; ++i) {
					cov2[i] = cov[i] ? (byte)(((cov[i] * 3 + 127) / 255) * 85) : 0;	// the same row as a 2 bpp face holds it
					if (cov[i])
						++ink;
					if (cov[i] && cov[i] < 255)
						++partial;
					if (!seen[cov[i]]) {
						seen[cov[i]] = true;
						++distinct;
					}
				}
				say(Common::String::format("compose rows: %d x %d px, ink %u, partial-coverage %u, distinct coverage values %u", W, H, ink, partial, distinct));
				const Graphics::PixelFormat fmt(2, 5, 6, 5, 0, 11, 5, 0, 0);
				byte pal[3 * 256];
				for (int i = 0; i < 256; ++i) {
					pal[i * 3] = 255;
					pal[i * 3 + 1] = 240;
					pal[i * 3 + 2] = (byte)i;
				}
				Common::Array<byte> dst(W * 2 * H);
				for (uint i = 0; i < dst.size(); ++i)
					dst[i] = (byte)(i * 7 + 3);
				Graphics::TextCompose::Blend16 table(fmt);
				const Common::Array<byte> *covs[2] = { &cov, &cov2 };
				const char *names[2] = { "8-bit TrueType coverage", "same row quantised to 2 bpp (0/85/170/255)" };
				for (int c = 0; c < 2; ++c) {
					uint32 reps = 0;
					uint32 t0 = ms();
					while (ms() - t0 < 600) {
						for (int y = 0; y < H; ++y)
							Graphics::TextCompose::composeSpan(&dst[y * W * 2], fmt, &idx[y * W], &(*covs[c])[y * W], W, pal, Graphics::TextCompose::kBlend, &table);
						++reps;
					}
					const uint32 tTable = ms() - t0;
					uint32 reps2 = 0;
					t0 = ms();
					while (ms() - t0 < 600) {
						for (int y = 0; y < H; ++y) {
							byte *d = &dst[y * W * 2];
							const byte *cv = &(*covs[c])[y * W];
							for (int i = 0; i < W; ++i, d += 2) {
								if (!cv[i])
									continue;
								const byte *p = pal + idx[y * W + i] * 3;
								if (cv[i] == 255)
									WRITE_UINT16(d, (uint16)fmt.RGBToColor(p[0], p[1], p[2]));
								else
									WRITE_UINT16(d, (uint16)Graphics::TextCompose::blendPixel(fmt, READ_UINT16(d), p[0], p[1], p[2], cv[i]));
							}
						}
						++reps2;
					}
					const uint32 tDirect = ms() - t0;
					const double px = (double)W * H;
					say(Common::String::format("compose rgb565 %s: table composeSpan %.2f ns/px, direct blendPixel %.2f ns/px (ratio %.2f)", names[c],
					                           tTable * 1e6 / (reps * px), tDirect * 1e6 / (reps2 * px), (tTable * 1.0 / reps) / (tDirect * 1.0 / reps2)));
				}
				// The path the games use: composeRows() (compositeRect() and the SCI driver's compositeText() both call it), on a plane
				// of 8-bit coverage (direct) and of 2 bpp coverage (table), against the table always (what the SCI driver did before).
				for (int c = 0; c < 2; ++c) {
					Graphics::TextPlane plane;
					plane.create(W, H, 1);
					for (int y = 0; y < H; ++y)
						for (int x = 0; x < W; ++x)
							if ((*covs[c])[y * W + x])
								plane.plot(x, y, (*covs[c])[y * W + x], idx[y * W + x]);
					Common::Array<byte> scr(W * 2 * H);
					uint32 reps = 0, reps2 = 0;
					uint32 t0 = ms();
					while (ms() - t0 < 600) {
						Graphics::TextCompose::composeRows(plane, Common::Rect(W, H), scr.data(), W * 2, 0, 0, fmt, pal, Graphics::TextCompose::kBlend);
						++reps;
					}
					const uint32 tRows = ms() - t0;
					t0 = ms();
					while (ms() - t0 < 600) {	// the old driver loop: one table for the rectangle, composeSpan per row
						Graphics::TextCompose::Blend16 tb(fmt);
						byte ir[W], cr[W];
						for (int y = 0; y < H; ++y) {
							const byte *index, *coverage;
							if (plane.getRow(y, 0, W, ir, cr, index, coverage))
								Graphics::TextCompose::composeSpan(&scr[y * W * 2], fmt, index, coverage, W, pal, Graphics::TextCompose::kBlend, &tb);
						}
						++reps2;
					}
					const double px = (double)W * H;
					say(Common::String::format("driver path rgb565 %s (fine=%d, direct=%d): composeRows %.2f ns/px, table loop (old driver) %.2f ns/px", names[c],
					                           plane.hasFineCoverage() ? 1 : 0, Graphics::TextCompose::blendsDirectly(plane, fmt, Graphics::TextCompose::kBlend) ? 1 : 0,
					                           tRows * 1e6 / (reps * px), (ms() - t0) * 1e6 / (reps2 * px)));
				}
				// The real entry point: compositeRect() on a plane of 8-bit coverage (direct path) and of 2 bpp coverage (table).
				for (int c = 0; c < 2; ++c) {
					Graphics::TextPlane plane;
					plane.create(W, H, 1);
					for (int y = 0; y < H; ++y)
						for (int x = 0; x < W; ++x)
							if ((*covs[c])[y * W + x])
								plane.plot(x, y, (*covs[c])[y * W + x], idx[y * W + x]);
					Graphics::Surface surf;
					surf.create(W, H, fmt);
					uint32 reps = 0;
					const uint32 t0 = ms();
					while (ms() - t0 < 600) {
						Graphics::TextCompose::compositeRect(plane, Common::Rect(W, H), surf, pal, Graphics::TextCompose::kBlend);
						++reps;
					}
					say(Common::String::format("compositeRect rgb565 %s (fine=%d): %.2f ns/px", names[c], plane.hasFineCoverage() ? 1 : 0,
					                           (ms() - t0) * 1e6 / (reps * (double)W * H)));
					surf.free();
				}
			} else {
				say("compose: NanumGothic-Bold.ttf missing");
			}
		}

		// ---- A2: the archive member alone ----
		{
			Graphics::HiResDiskFiles files;
			for (uint r = 0; r < roots.size(); ++r)
				files.addDataRoot(Common::Path(roots[r]));
			Graphics::HiResFaceRef ref;
			ref.data = true;
			ref.path = Common::Path("NotoSansKR-Bold.otf");
			const uint r0 = rssKb("VmRSS:");
			const uint32 t0 = ms();
			const Common::Path p = files.locate(ref);
			Common::ScopedPtr<Common::SeekableReadStream> st(p.empty() ? nullptr : files.open(p));
			uint32 size = 0;
			if (st) {
				Common::Array<byte> all(st->size());
				size = st->read(all.data(), all.size());
				say(Common::String::format("fonts-cjk.dat member %s: %u bytes read in %u ms, RSS %u -> %u kB (+%d) while the buffer is alive", p.toString('/').c_str(),
				                           size, ms() - t0, r0, rssKb("VmRSS:"), (int)rssKb("VmRSS:") - (int)r0));
			} else {
				say("fonts-cjk.dat member not found");
			}
		}

		// ---- B: memory and time of whole font sets ----
		for (uint m = 0; m < mapsToUse.size(); ++m) {
			Graphics::HiResDiskFiles files;
			for (uint r = 0; r < roots.size(); ++r)
				files.addDataRoot(Common::Path(roots[r]));
			Common::FSNode mapNode{Common::Path(mapsToUse[m])};
			Graphics::HiResMapQualifiers q;
			q.engine = "sci";
			q.target = Graphics::kHiResTargetRgb565;
			Graphics::HiResMap map;
			Common::ScopedPtr<Common::SeekableReadStream> s(mapNode.createReadStream());
			if (!s || !Graphics::HiResFontMap::load(*s, mapNode.getName(), mapNode.getParent().getPath(), q, map)) {
				say("map does not load: " + mapsToUse[m]);
				continue;
			}
			say("== " + mapsToUse[m]);
			Common::Array<int> ids;
			ids.push_back(0);
			for (Common::HashMap<int, Graphics::HiResFontScope>::const_iterator it = map.fontIds.begin(); it != map.fontIds.end(); ++it)
				if (it->_key != 0)
					ids.push_back(it->_key);
			const Common::Array<Common::String> only = lines("hires-measure/zfit.txt");
			for (int fitMode = 0; fitMode < 2; ++fitMode) {
				if (!only.empty() && atoi(only[0].c_str()) != fitMode)
					continue;
				const uint rss0 = rssKb("VmRSS:");
				Common::ScopedPtr<Graphics::HiResFaceCache> cache(new Graphics::HiResFaceCache(files));
				Common::Array<Graphics::HiResFontSet *> sets;
				uint32 t0 = ms();
				for (uint i = 0; i < ids.size(); ++i) {
					Common::Array<Common::String> w;
					Graphics::HiResFontSet *set = new Graphics::HiResFontSet();
					Graphics::HiResBuildParams bp;
					bp.multiplier = 1;
					if (fitMode) {	// AGI/SCUMM-like: a fit box
						bp.fitLine = 16;
						bp.fitWidth = 16;
					}
					if (set->build(Graphics::compileIdPlan(map, ids[i], w), map, *cache, w, bp))
						sets.push_back(set);
					else
						delete set;
				}
				const uint32 tBuild = ms() - t0;
				const uint rss1 = rssKb("VmRSS:");
				Graphics::TtfLibrary *lib = cache->getTtfLibrary();
				const uint sizedBuilt = lib->getSizedFaceCount();
				t0 = ms();
				Graphics::TextPlane plane;
				plane.create(100, 50, 2);
				const Common::Rect clip(0, 0, 200, 100);
				uint drawn = 0;
				for (uint si = 0; si < sets.size(); ++si)
					for (uint ci = 0; ci < cps.size(); ++ci) {
						plane.clear();
						sets[si]->drawChar(cps[ci], 10, 70, plane, 7, &clip, nullptr);
						++drawn;
					}
				const uint32 tCold = ms() - t0;
				const uint rss2 = rssKb("VmRSS:");
				const uint32 raster = lib->getRasterBytes();
				t0 = ms();
				for (uint si = 0; si < sets.size(); ++si)
					for (uint ci = 0; ci < cps.size(); ++ci) {
						plane.clear();
						sets[si]->drawChar(cps[ci], 10, 70, plane, 7, &clip, nullptr);
					}
				const uint32 tWarm = ms() - t0;
				uint rssFull = 0, rasterFull = 0, filled = 0;
				if (Common::FSNode(Common::Path("hires-measure/fill.txt")).exists()) {
					// every Hangul syllable and the CJK ideographs, in every set, until the raster cache is at its budget
					for (uint32 cp = 0xAC00; cp < 0xD7A4 + 0x5200 && lib->getRasterBytes() < lib->getBudget(); ++cp) {
						const uint32 c = cp < 0xD7A4 ? cp : cp - 0xD7A4 + 0x4E00;
						for (uint si = 0; si < sets.size(); ++si) {
							plane.clear();
							sets[si]->drawChar(c, 10, 70, plane, 7, &clip, nullptr);
						}
						++filled;
					}
					rasterFull = lib->getRasterBytes();
					rssFull = rssKb("VmRSS:");
				}
				say(Common::String::format("%s: %u sets built in %u ms; sized faces %u; RSS %u -> %u kB after build (+%d); draw of %u glyphs cold %u ms (%.2f us each), RSS %u kB (+%d from start), raster cache %u KB (budget %u KB); warm %u ms; VmHWM %u kB",
				                           fitMode ? "fit 16x16 (AGI/SCUMM-like)" : "no fit (SCI-like)", (uint)sets.size(), tBuild, sizedBuilt, rss0, rss1, (int)rss1 - (int)rss0, drawn, tCold,
				                           tCold * 1000.0 / drawn, rss2, (int)rss2 - (int)rss0, raster / 1024, lib->getBudget() / 1024, tWarm, rssKb("VmHWM:")));
				if (rssFull)
					say(Common::String::format("  cache filled with %u more code points: raster cache %u KB of %u KB, RSS %u kB (+%d from start), VmHWM %u kB", filled,
					                           rasterFull / 1024, lib->getBudget() / 1024, rssFull, (int)rssFull - (int)rss0, rssKb("VmHWM:")));
				for (uint si = 0; si < sets.size(); ++si)
					delete sets[si];
			}
		}
		Common::DumpFile f;
		f.open(Common::Path("hires-measure/measure-out.txt"), true);
		f.writeString(out);
		f.finalize();
		f.close();
	}
};
