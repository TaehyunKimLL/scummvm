#include <cxxtest/TestSuite.h>

#include "sci/korean_input.h"

// U+BB38 문 = EB AC B8, U+C744 을 = EC 9D 84, U+C5F4 열 = EC 97 B4, U+3141 ㅁ = E3 85 81
class SciKoreanInputTestSuite : public CxxTest::TestSuite {
	typedef Sci::KoreanEditLine L;

	static void type(L &line, const char *keys, Common::String &text, uint &cursor, uint max = 40) {
		for (const char *k = keys; *k; ++k)
			line.key((byte)*k, false, true, 0, text, cursor, max);
	}

public:
	void test_composesSyllablesInPlace() {
		L line;
		Common::String text;
		uint cursor = 0;
		line.key('a', false, true, 0, text, cursor, 40);
		TS_ASSERT_EQUALS(text, "\xE3\x85\x81");     // pre-edit ㅁ is in the text
		TS_ASSERT(line.isComposing());
		type(line, "ns", text, cursor);
		TS_ASSERT_EQUALS(text, "\xEB\xAC\xB8");     // 문
		type(line, "dmf", text, cursor);
		TS_ASSERT_EQUALS(text, "\xEB\xAC\xB8\xEC\x9D\x84"); // 문을
		TS_ASSERT_EQUALS(cursor, text.size());
		line.key(' ', false, true, 0, text, cursor, 40);
		TS_ASSERT(!line.isComposing());
		type(line, "duf", text, cursor);
		TS_ASSERT_EQUALS(text, "\xEB\xAC\xB8\xEC\x9D\x84 \xEC\x97\xB4"); // 문을 열
	}

	void test_backspaceTakesJamoThenSyllables() {
		L line;
		Common::String text;
		uint cursor = 0;
		type(line, "ans", text, cursor);
		line.key(L::kKeyBackspace, false, true, 0, text, cursor, 40);
		TS_ASSERT_EQUALS(text, "\xEB\xAC\xB4");     // 무
		line.key(L::kKeyBackspace, false, true, 0, text, cursor, 40);
		line.key(L::kKeyBackspace, false, true, 0, text, cursor, 40);
		TS_ASSERT(text.empty());
		TS_ASSERT(!line.isComposing());
		text = "ab\xEB\xAC\xB8";
		cursor = text.size();
		line.key(L::kKeyBackspace, false, true, 0, text, cursor, 40);
		TS_ASSERT_EQUALS(text, "ab");               // a whole code point
		TS_ASSERT_EQUALS(cursor, 2u);
	}

	void test_cursorStepsByCodePoint() {
		L line;
		Common::String text("\xEB\xAC\xB8x");
		uint cursor = text.size();
		line.key(L::kKeyLeft, false, false, 0, text, cursor, 40);
		TS_ASSERT_EQUALS(cursor, 3u);
		line.key(L::kKeyLeft, false, false, 0, text, cursor, 40);
		TS_ASSERT_EQUALS(cursor, 0u);
		line.key(L::kKeyDelete, false, false, 0, text, cursor, 40);
		TS_ASSERT_EQUALS(text, "x");
	}

	void test_englishModeAndOverflow() {
		L line;
		Common::String text;
		uint cursor = 0;
		TS_ASSERT_EQUALS(line.key('a', false, false, 0, text, cursor, 2), L::kChanged);
		TS_ASSERT_EQUALS(text, "a");
		TS_ASSERT_EQUALS(line.key('a', false, true, 0, text, cursor, 2), L::kRefused); // 3 bytes do not fit
		TS_ASSERT_EQUALS(text, "a");
		TS_ASSERT(!line.isComposing());
	}

	void test_osImeSyllable() {
		L line;
		Common::String text("x");
		uint cursor = 1;
		// The script opened the prompt with the surrogate 'x' in it.
		TS_ASSERT(line.adopt(text, cursor, false, 0xBB38, 40));
		TS_ASSERT_EQUALS(text, "\xEB\xAC\xB8");
		line.remember(text);
		TS_ASSERT_EQUALS(line.key('x', false, false, 0xC744, text, cursor, 40), L::kChanged);
		TS_ASSERT_EQUALS(text, "\xEB\xAC\xB8\xEC\x9D\x84");
	}

	// Two syllables that reach the script together (an IME commit of a word, `ime 보다`): each key gets its own.
	void test_twoSyllablesQueuedTogether() {
		Sci::OsImeQueue q;
		q.push(0xBCF4);	// 보
		q.push(0xB2E4);	// 다
		L line;
		Common::String text("x");
		uint cursor = 1;
		TS_ASSERT(line.adoptWantsKey(text, cursor));
		TS_ASSERT(line.adopt(text, cursor, false, q.take(), 40));
		line.remember(text);
		TS_ASSERT(!line.adoptWantsKey(text, cursor));
		TS_ASSERT_EQUALS(line.key('x', false, false, q.take(), text, cursor, 40), L::kChanged);
		TS_ASSERT_EQUALS(text, "\xEB\xB3\xB4\xEB\x8B\xA4");	// 보다, not 다다
		TS_ASSERT_EQUALS(q.size(), 0u);
	}

	// A real 'x' (pushed as 0) is not replaced by an older syllable.
	void test_realXKeepsItsLetter() {
		Sci::OsImeQueue q;
		q.push(0);
		L line;
		Common::String text("x");
		uint cursor = 1;
		TS_ASSERT(!line.adopt(text, cursor, false, q.take(), 40));
		TS_ASSERT_EQUALS(text, "x");
		TS_ASSERT_EQUALS(q.take(), 0u);
	}

	void test_osImeQueueOrderAndLimit() {
		Sci::OsImeQueue q;
		for (uint i = 0; i < 40; ++i)
			q.push(0x1000 + i);
		TS_ASSERT_EQUALS(q.size(), 32u);
		TS_ASSERT_EQUALS(q.take(), 0x1008u);	// the oldest 8 were dropped
		q.clear();
		TS_ASSERT_EQUALS(q.take(), 0u);
	}

	void test_firstKeyOfANewPromptIsComposed() {
		L line;
		Common::String text("a");
		uint cursor = 1;
		TS_ASSERT(line.adopt(text, cursor, true, 0, 40));
		TS_ASSERT_EQUALS(text, "\xE3\x85\x81");
		line.remember(text);
		TS_ASSERT(!line.adopt(text, cursor, true, 0, 40));
		type(line, "ns", text, cursor);
		TS_ASSERT_EQUALS(text, "\xEB\xAC\xB8");
	}

	void test_undo() {
		L line;
		Common::String text;
		uint cursor = 0;
		type(line, "an", text, cursor);
		line.key('s', false, true, 0, text, cursor, 40);
		line.undo(text, cursor);
		TS_ASSERT_EQUALS(text, "\xEB\xAC\xB4");     // 무 again
		line.key('s', false, true, 0, text, cursor, 40);
		TS_ASSERT_EQUALS(text, "\xEB\xAC\xB8");
	}

	// agy 8: the OS-IME syllable belongs to the key-down it came with.
	void test_osImeCodeOf() {
		TS_ASSERT_EQUALS(Sci::KoreanEditLine::osImeCodeOf(true, 0xBB38), 0xBB38u);  // 문 with no key code
		TS_ASSERT_EQUALS(Sci::KoreanEditLine::osImeCodeOf(false, 0xBB38), 0u);      // a real key
		TS_ASSERT_EQUALS(Sci::KoreanEditLine::osImeCodeOf(true, ' '), 0u);          // Space below Latin-1
		TS_ASSERT_EQUALS(Sci::KoreanEditLine::osImeCodeOf(true, 0xFF), 0u);
	}

	// Alt+S is ScummVM's screenshot: an Alt-modified key is not text, in either input mode.
	void test_altKeyIsIgnored() {
		Sci::KoreanEditLine line;
		Common::String text;
		uint cursor = 0;
		TS_ASSERT_EQUALS(line.key('s', false, true, 0, text, cursor, 20, true), Sci::KoreanEditLine::kIgnored);
		TS_ASSERT_EQUALS(text, "");
		TS_ASSERT_EQUALS(line.key('s', false, false, 0, text, cursor, 20, true), Sci::KoreanEditLine::kIgnored);
		TS_ASSERT_EQUALS(text, "");
		TS_ASSERT_EQUALS(line.key('s', false, true, 0, text, cursor, 20, false), Sci::KoreanEditLine::kChanged);
		TS_ASSERT_EQUALS(text, "\xE3\x84\xB4"); // ㄴ without Alt
	}

	// agy 9(b): a first key that does not fit changes nothing, and a prompt that opens with the
	// same letter the last line ended as is still taken over.
	void test_adoptRefusedKeepsTheText() {
		Sci::KoreanEditLine line;
		Common::String text = "a";
		uint cursor = 1;
		TS_ASSERT(!line.adopt(text, cursor, true, 0, 2)); // ㅁ needs 3 bytes
		TS_ASSERT_EQUALS(text, "a");
		TS_ASSERT_EQUALS(cursor, 1u);
		// the next jamo composes from a clean state, not on a half-built run
		Common::String t2;
		uint c2 = 0;
		TS_ASSERT_EQUALS(line.key('a', false, true, 0, t2, c2, 20), Sci::KoreanEditLine::kChanged);
		TS_ASSERT_EQUALS(t2, "\xE3\x85\x81"); // ㅁ
	}

	void test_adoptAfterTheSameLetterLine() {
		Sci::KoreanEditLine line;
		Common::String text = "a";
		uint cursor = 1;
		TS_ASSERT(!line.adopt(text, cursor, false, 0, 20)); // typed in English mode: stays "a"
		line.remember(text);
		// the script draws the next prompt empty, then its first key opens it with "a" again, in Hangul mode
		Common::String empty;
		uint c0 = 0;
		TS_ASSERT(!line.adopt(empty, c0, true, 0, 20));
		Common::String again = "a";
		uint c1 = 1;
		TS_ASSERT(line.adopt(again, c1, true, 0, 20));
		TS_ASSERT_EQUALS(again, "\xE3\x85\x81");
	}
};
