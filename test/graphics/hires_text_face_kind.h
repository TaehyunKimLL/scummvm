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

#include "graphics/hires_text/face_kind.h"

class HiResTextFaceKindTestSuite : public CxxTest::TestSuite {
	static Graphics::HiResFaceKind kindOf(const char *four, uint32 size = 4) {
		byte b[16] = { 0 };
		for (int i = 0; i < 4 && four[i]; ++i)
			b[i] = (byte)four[i];
		return Graphics::hiResFaceKindOfMagic(b, size);
	}

public:
	void test_trueTypeMagics() {
		const byte v1[4] = { 0x00, 0x01, 0x00, 0x00 };
		TS_ASSERT_EQUALS(Graphics::hiResFaceKindOfMagic(v1, 4), Graphics::kHiResFaceTtf);	// glyf outlines
		TS_ASSERT_EQUALS(kindOf("true"), Graphics::kHiResFaceTtf);	// Apple
		TS_ASSERT_EQUALS(kindOf("OTTO"), Graphics::kHiResFaceTtf);	// CFF outlines
		TS_ASSERT_EQUALS(kindOf("ttcf"), Graphics::kHiResFaceTtf);	// a collection
	}

	void test_svfMagic() {
		TS_ASSERT_EQUALS(kindOf("SVFN"), Graphics::kHiResFaceSvf);
		TS_ASSERT_EQUALS(kindOf("SVFM"), Graphics::kHiResFaceUnknown);
		TS_ASSERT_EQUALS(kindOf("svfn"), Graphics::kHiResFaceUnknown);	// the magic is case sensitive
	}

	void test_garbageAndShortFiles() {
		TS_ASSERT_EQUALS(kindOf("PK\x03\x04"), Graphics::kHiResFaceUnknown);
		TS_ASSERT_EQUALS(kindOf("OTT", 3), Graphics::kHiResFaceUnknown);	// shorter than the magic
		TS_ASSERT_EQUALS(kindOf("SVFN", 0), Graphics::kHiResFaceUnknown);
		TS_ASSERT_EQUALS(Graphics::hiResFaceKindOfMagic(nullptr, 0), Graphics::kHiResFaceUnknown);
		const byte zeros[4] = { 0, 0, 0, 0 };
		TS_ASSERT_EQUALS(Graphics::hiResFaceKindOfMagic(zeros, 4), Graphics::kHiResFaceUnknown);
		const byte v1x[4] = { 0x00, 0x01, 0x00, 0x01 };	// not the sfnt version
		TS_ASSERT_EQUALS(Graphics::hiResFaceKindOfMagic(v1x, 4), Graphics::kHiResFaceUnknown);
	}

	void test_fontExtensions() {
		TS_ASSERT(Graphics::hiResHasFontExtension("a.ttf"));
		TS_ASSERT(Graphics::hiResHasFontExtension("A.TTF"));
		TS_ASSERT(Graphics::hiResHasFontExtension("x/y.OtF"));
		TS_ASSERT(Graphics::hiResHasFontExtension("data:hires_text/fonts/n.ttc"));
		TS_ASSERT(Graphics::hiResHasFontExtension("b.otc"));
		TS_ASSERT(!Graphics::hiResHasFontExtension("a.svf"));
		TS_ASSERT(!Graphics::hiResHasFontExtension("ttf"));	// no dot
		TS_ASSERT(!Graphics::hiResHasFontExtension("a.ttf.svf"));
		TS_ASSERT(!Graphics::hiResHasFontExtension("a.ttfx"));
		TS_ASSERT(!Graphics::hiResHasFontExtension("a.tt"));
		TS_ASSERT(!Graphics::hiResHasFontExtension(""));
		TS_ASSERT(!Graphics::hiResHasFontExtension(".ttf.old"));
	}

	void test_kindOfName() {
		TS_ASSERT_EQUALS(Graphics::hiResFaceKindOfName("ko.ttf"), Graphics::kHiResFaceTtf);
		TS_ASSERT_EQUALS(Graphics::hiResFaceKindOfName("ko.SVF"), Graphics::kHiResFaceSvf);
		TS_ASSERT_EQUALS(Graphics::hiResFaceKindOfName("noext"), Graphics::kHiResFaceSvf);
	}
};
