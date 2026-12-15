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

#include "common/algorithm.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "common/util.h"

#include "graphics/hires_text/hires_files.h"
#include "graphics/hires_text/font_set.h"
#include "graphics/hires_text/id_plan.h"
#include "graphics/hires_text/text_plane.h"

#include "test/system/null_osystem.h"

/**
 * Developer aid, no effect unless a directory hires-dump is in the working directory: a text-level dump of what a font set
 * measures and draws, to compare two builds of the hi-res core (P10 T1 gate: the dump of the tree before and after must be equal).
 *
 * hires-dump/maps.txt   one map file per line (absolute paths; faces are found beside it or through roots.txt)
 * hires-dump/roots.txt  one data root per line (what "data:" resolves against)
 * hires-dump/cps.txt    code points in hex, whitespace separated
 * hires-dump/out.txt    written: one line per (map, engine, target, font id, build params) with a 64-bit hash
 *
 * Per configuration the set is built as the engines do (compileIdPlan + HiResFontSet::build, params as SCI, SCUMM and AGI pass
 * them) and, for every code point, route, advance with no / two stub original fonts, and drawChar into a plane (clipped and not,
 * at fixed pen and baseline) are hashed; so are ascent, descent, shift and measure() of a mixed line.
 */
class HiResTextDumpTestSuite : public CxxTest::TestSuite {
	struct Hash {
		uint64 h;
		Hash() : h(1469598103934665603ULL) {}
		void add(uint32 v) {
			for (int i = 0; i < 4; ++i) {
				h ^= (v >> (8 * i)) & 0xff;
				h *= 1099511628211ULL;
			}
		}
	};

	struct StubOriginal : public Graphics::HiResOriginalFont {
		int mode;
		explicit StubOriginal(int m) : mode(m) {}
		int getAdvance(uint32 cp) const override {
			if (mode == 0)
				return cp < 0x80 ? 6 + (int)(cp & 3) : -1;
			return 8;
		}
	};

	static Common::Array<Common::String> readLines(const Common::String &path) {
		Common::Array<Common::String> lines;
		Common::FSNode n{Common::Path(path)};
		Common::ScopedPtr<Common::SeekableReadStream> s(n.createReadStream());
		if (!s)
			return lines;
		while (!s->eos()) {
			Common::String l = s->readLine();
			while (l.size() && (l.lastChar() == '\r' || l.lastChar() == ' '))
				l.deleteLastChar();
			if (l.size())
				lines.push_back(l);
		}
		return lines;
	}

	static void hashPlane(Hash &h, const Graphics::TextPlane &plane) {
		if (plane.isEmpty()) {
			h.add(0xE0E0E0E0u);
			return;
		}
		const int w = plane.getWidth();
		byte *is = new byte[w], *cs = new byte[w];
		for (int y = 0; y < plane.getHeight(); ++y) {
			const byte *ip, *cp;
			if (!plane.getRow(y, 0, w, is, cs, ip, cp))
				continue;
			h.add(y);
			for (int x = 0; x < w; ++x) {
				if (ip[x] | cp[x]) {	// the pixels that hold text, with their place
					h.add(x);
					h.add(ip[x] | cp[x] << 8);
				}
			}
		}
		delete[] is;
		delete[] cs;
	}

public:
	void setUp() override {
		Common::install_null_g_system();
	}
	void tearDown() override {
		Common::uninstall_null_g_system();
	}

	void test_dumpWhenGiven() {
		if (!Common::FSNode(Common::Path("hires-dump")).isDirectory())
			return;
		const Common::Array<Common::String> maps = readLines("hires-dump/maps.txt");
		const Common::Array<Common::String> roots = readLines("hires-dump/roots.txt");
		Common::Array<uint32> cps;
		{
			const Common::Array<Common::String> l = readLines("hires-dump/cps.txt");
			for (uint i = 0; i < l.size(); ++i) {
				const char *p = l[i].c_str();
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
		}
		struct P { int mult, fitLine, fitWidth; };
		const P params[] = { {1, 0, 0}, {2, 0, 0}, {1, 16, 0}, {1, 24, 0}, {1, 16, 16} };
		const char *engines[] = { "sci", "scumm", "agi" };
		const Graphics::HiResRenderTarget targets[] = { Graphics::kHiResTargetClut8, Graphics::kHiResTargetRgb565 };
		const char *targetNames[] = { "clut8", "rgb565" };
		const StubOriginal stubA(0), stubB(1);
		const StubOriginal *stubs[] = { nullptr, &stubA, &stubB };

		Common::String out;
		uint configs = 0, built = 0, notBuilt = 0, glyphs = 0, nonEmpty = 0, maploaded = 0, mapfailed = 0;
		for (uint m = 0; m < maps.size(); ++m) {
			Common::FSNode mapNode{Common::Path(maps[m])};
			const Common::String mapName = mapNode.getPath().toString('/');
			Graphics::HiResDiskFiles files;
			for (uint r = 0; r < roots.size(); ++r)
				files.addDataRoot(Common::Path(roots[r]));
			for (int e = 0; e < 3; ++e) {
				for (int t = 0; t < 2; ++t) {
					Graphics::HiResMapQualifiers q;
					q.engine = engines[e];
					q.target = targets[t];
					Graphics::HiResMap map;
					Common::ScopedPtr<Common::SeekableReadStream> s(mapNode.createReadStream());
					if (!s || !Graphics::HiResFontMap::load(*s, mapNode.getName(), mapNode.getParent().getPath(), q, map)) {
						++mapfailed;
						out += Common::String::format("%s %s %s MAPFAIL\n", mapNode.getName().c_str(), engines[e], targetNames[t]);
						continue;
					}
					++maploaded;
					Common::Array<int> ids;
					ids.push_back(0);
					for (Common::HashMap<int, Graphics::HiResFontScope>::const_iterator it = map.fontIds.begin(); it != map.fontIds.end(); ++it)
						if (it->_key != 0)
							ids.push_back(it->_key);
					Common::sort(ids.begin(), ids.end());
					Graphics::HiResFaceCache cache(files);
					for (uint i = 0; i < ids.size(); ++i) {
						for (uint pi = 0; pi < ARRAYSIZE(params); ++pi) {
							++configs;
							Common::Array<Common::String> w;
							Graphics::HiResFontSet set;
							Graphics::HiResBuildParams bp;
							bp.multiplier = params[pi].mult;
							bp.fitLine = params[pi].fitLine;
							bp.fitWidth = params[pi].fitWidth;
							const Common::String label = Common::String::format("%s %s %s id=%d mult=%d fit=%d/%d", mapNode.getName().c_str(),
							                                                    engines[e], targetNames[t], ids[i], bp.multiplier, bp.fitLine, bp.fitWidth);
							if (!set.build(Graphics::compileIdPlan(map, ids[i], w), map, cache, w, bp)) {
								++notBuilt;
								out += label + " NOBUILD\n";
								continue;
							}
							++built;
							Hash h;
							h.add(set.getChainCount());
							h.add(set.getAscent());
							h.add(set.getDescent());
							h.add(set.getShift());
							for (uint c = 0; c < set.getNotes().size(); ++c)
								for (uint k = 0; k < set.getNotes()[c].size(); ++k)
									h.add((byte)set.getNotes()[c][k]);
							const char mixed[] = "A\xed\x95\x9c\xea\xb8\x80 b\xef\xbf\xbd\xcc\x81z";
							Graphics::TextPlane plane;
							plane.create(100, 50, 2);
							const Common::Rect clip(30, 30, 110, 100);
							uint drawn = 0;
							for (uint ci = 0; ci < cps.size(); ++ci) {
								const uint32 cp = cps[ci];
								h.add(cp);
								h.add(set.route(cp));
								for (int si = 0; si < 3; ++si)
									h.add(set.getAdvance(cp, stubs[si]));
								for (int clipped = 0; clipped < 2; ++clipped) {
									plane.clear();
									const int adv = set.drawChar(cp, 10, 70, plane, 7, clipped ? &clip : nullptr, stubs[clipped ? 1 : 0]);
									h.add(adv);
									hashPlane(h, plane);
									if (!plane.isEmpty())
										++nonEmpty;
									++drawn;
								}
							}
							glyphs += drawn;
							for (int si = 0; si < 3; ++si)
								h.add(set.measure(mixed, sizeof(mixed) - 1, stubs[si]));
							out += Common::String::format("%s chains=%u asc=%d desc=%d hash=%016llx\n", label.c_str(), set.getChainCount(),
							                              set.getAscent(), set.getDescent(), (unsigned long long)h.h);
						}
					}
				}
			}
		}
		out += Common::String::format("TOTAL maps=%u maploads=%u mapfail=%u configs=%u built=%u nobuild=%u cps=%u draws=%u nonempty=%u\n", maps.size(),
		                              maploaded, mapfailed, configs, built, notBuilt, cps.size(), glyphs, nonEmpty);
		Common::DumpFile f;
		TS_ASSERT(f.open(Common::Path("hires-dump/out.txt")));
		f.write(out.c_str(), out.size());
		f.close();
	}
};
