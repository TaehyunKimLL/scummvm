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

	// The production path of one parser prompt, as EventManager::getSciEvent (keyTaken, one call per surrogate key the script
	// takes) and GfxControls16::texteditChangeUtf8 (KoreanEditLine::process) drive it.
	struct Script {
		L line;
		Sci::OsImeQueue ime;
		Common::String text;
		uint cursor;
		bool hangul;
		Script() : cursor(0), hangul(false) {}
		// The script takes a key outside any edit control (a message box, a cutscene, a press-a-key screen).
		void take(uint32 syllable) { ime.eventTaken(true, 'x', syllable); }
		// A prompt opened by the key whose syllable is @p syllable (0: a real x); @p keys: the keys it takes afterwards
		// (a syllable, or 0 for a real x), each handed to the control; @p slow: the control runs before each of them.
		void prompt(uint32 opener, const uint32 *keys, uint n, bool slow) {
			take(opener);
			text = "x";
			cursor = 1;
			control(false, 0);
			for (uint i = 0; i < n; ++i) {
				take(keys[i]);
				if (slow || i + 1 == n)
					control(true, 'x');
			}
		}
		// texteditChangeUtf8: process, and the control remembers the text it wrote back.
		void control(bool keyEvent, uint16 key) {
			if (line.process(text, cursor, hangul, 40, ime, keyEvent, key, false, false))
				line.remember(text);
		}
		// A real key (not the surrogate): the script took it, the control gets it.
		void type(char k) {
			ime.eventTaken(true, (uint16)k, 0);
			control(true, (uint16)k);
		}
	};
	static Common::String ko(const char *s) { return Common::String(s); }
	enum { BO = 0xBCF4, DA = 0xB2E4, GA = 0xAC00, NA = 0xB098, RA = 0xB77C };

	void test_S1_twoSyllablesTogether() {
		Script s;
		const uint32 k[] = { DA };
		s.prompt(BO, k, 1, false);
		TS_ASSERT_EQUALS(s.text, ko("\xEB\xB3\xB4\xEB\x8B\xA4"));	// 보다, not 다다
	}

	void test_S2_slow() {
		Script s;
		const uint32 k[] = { DA };
		s.prompt(BO, k, 1, true);
		TS_ASSERT_EQUALS(s.text, ko("\xEB\xB3\xB4\xEB\x8B\xA4"));
	}

	void test_S3_syllableThenRealX() {
		Script s;
		const uint32 k[] = { 0 };
		s.prompt(BO, k, 1, false);
		TS_ASSERT_EQUALS(s.text, ko("\xEB\xB3\xB4x"));	// kills "a real x is not pushed"
	}

	void test_S3b_realXThenSyllable() {
		Script s;
		const uint32 k[] = { BO };
		s.prompt(0, k, 1, false);
		TS_ASSERT_EQUALS(s.text, ko("x\xEB\xB3\xB4"));
	}

	void test_S4_staleSyllableFromAMessageBox() {
		Script s;
		s.take(GA);	// 가 dismissed a message box
		const uint32 k[] = { DA };
		s.prompt(BO, k, 1, true);
		TS_ASSERT_EQUALS(s.text, ko("\xEB\xB3\xB4\xEB\x8B\xA4"));
		// the next prompt is not shifted either
		Script t;
		t.take(NA);
		t.take(RA);
		t.take(GA);	// stale
		const uint32 k2[] = { RA };
		t.prompt(NA, k2, 1, true);
		TS_ASSERT_EQUALS(t.text, ko("\xEB\x82\x98\xEB\x9D\xBC"));	// 나라
	}

	void test_S5_realXClosedABox() {
		Script s;
		s.take(0);
		const uint32 k[] = { DA };
		s.prompt(BO, k, 1, false);
		TS_ASSERT_EQUALS(s.text, ko("\xEB\xB3\xB4\xEB\x8B\xA4"));
	}

	void test_S6_threeSyllablesDuringACutscene() {
		Script s;
		s.take(GA);
		s.take(NA);
		s.take(RA);
		const uint32 k[] = { DA };
		s.prompt(BO, k, 1, false);
		TS_ASSERT_EQUALS(s.text, ko("\xEB\xB3\xB4\xEB\x8B\xA4"));
	}

	void test_S7_realXOpenedAPromptThatWasCancelled() {
		Script s;
		s.take(0);
		s.text = "x";
		s.cursor = 1;
		s.control(false, 0);	// the first prompt, opened by a real x, then Escape: no more calls
		const uint32 k[] = { DA };
		s.prompt(BO, k, 1, false);	// the same line object, a new prompt, text "x" again
		TS_ASSERT_EQUALS(s.text, ko("\xEB\xB3\xB4\xEB\x8B\xA4"));
	}

	void test_S8_twoPromptsInARow() {
		Script s;
		const uint32 k[] = { DA };
		s.prompt(BO, k, 1, false);
		s.prompt(NA, k, 1, false);
		TS_ASSERT_EQUALS(s.text, ko("\xEB\x82\x98\xEB\x8B\xA4"));	// 나다
		TS_ASSERT_EQUALS(s.ime.size(), 0u);
	}

	// An unchanged line "x" (the user backed up to it) must not adopt or use up a stale syllable: kills the removal of
	// `text != _last` from adoptWantsKey.
	// A real x opening the prompt in composer mode is the jamo ㅌ: x k f -> 탈 (kills skipping the jamo branch).
	void test_S9_realXOpensThePromptInComposerMode() {
		Script s;
		s.hangul = true;
		s.take(0);
		s.text = "x";
		s.cursor = 1;
		s.control(false, 0);
		s.type('k');
		s.type('f');
		TS_ASSERT_EQUALS(s.text, ko("\xED\x83\x88"));
	}

	void test_S10_realXAndKInOnePollInComposerMode() {
		Script s;
		s.hangul = true;
		s.take(0);
		s.text = "x";
		s.cursor = 1;
		s.ime.eventTaken(true, 'k', 0);
		s.control(true, 'k');
		TS_ASSERT_EQUALS(s.text, ko("\xED\x83\x80"));	// 타
	}

	void test_realXOpensThePromptWithoutTheComposer() {
		Script s;
		s.take(0);
		s.text = "x";
		s.cursor = 1;
		s.control(false, 0);
		s.type('k');
		TS_ASSERT_EQUALS(s.text, ko("xk"));
	}

	void test_S7_inComposerModeAfterACancelledPrompt() {
		Script s;
		s.hangul = true;
		s.take(0);
		s.text = "x";
		s.cursor = 1;
		s.control(false, 0);	// composed as ㅌ, then Escape
		const uint32 k[] = { DA };
		s.prompt(BO, k, 1, false);
		TS_ASSERT_EQUALS(s.text, ko("\xEB\xB3\xB4\xEB\x8B\xA4"));
	}

	void test_eventTakenWiring() {
		Sci::OsImeQueue q;
		q.eventTaken(false, 'x', BO);	// Korean typing off: nothing
		q.eventTaken(true, 'a', 0);	// another key: nothing
		TS_ASSERT_EQUALS(q.size(), 0u);
		q.eventTaken(true, 'x', BO);
		q.eventTaken(true, 'x', 0);	// a real x leaves its 0
		TS_ASSERT_EQUALS(q.size(), 2u);
	}

	void test_unchangedXLineKeepsItsLetterAndTheQueue() {
		Script s;
		s.text = "x";
		s.cursor = 1;
		s.line.remember(s.text);
		s.take(BO);
		s.control(false, 0);
		TS_ASSERT_EQUALS(s.text, ko("x"));
		TS_ASSERT_EQUALS(s.ime.size(), 1u);
	}

	void test_otherKeysLeaveNoEntry() {
		Sci::OsImeQueue q;
		q.keyTaken(false, 0);
		q.keyTaken(false, BO);
		TS_ASSERT_EQUALS(q.size(), 0u);
		q.keyTaken(true, 0);	// a real x
		TS_ASSERT_EQUALS(q.size(), 1u);
	}

	// Ctrl+x or Alt+x is not the surrogate key: it must leave the queue alone (kills "wantKey ignores ctrl/alt").
	void test_ctrlOrAltXDoesNotUseUpASyllable() {
		for (int mod = 0; mod < 2; ++mod) {
			Sci::OsImeQueue q;
			q.keyTaken(true, BO);
			L line;
			Common::String text("ab");
			uint cursor = 2;
			line.process(text, cursor, false, 40, q, true, 'x', mod == 0, mod == 1);
			TS_ASSERT_EQUALS(q.size(), 1u);
			TS_ASSERT_EQUALS(text, ko("ab"));
		}
	}

	void test_queueTakeFor() {
		Sci::OsImeQueue q;
		for (uint i = 0; i < 20; ++i)
			q.keyTaken(true, 0x1000 + i);
		TS_ASSERT_EQUALS(q.size(), 16u);	// bounded
		uint32 a, k;
		q.takeFor(true, true, a, k);
		TS_ASSERT_EQUALS(k, 0x1013u);
		TS_ASSERT_EQUALS(a, 0x1012u);
		TS_ASSERT_EQUALS(q.size(), 0u);
		q.keyTaken(true, 5);
		q.takeFor(false, false, a, k);	// nothing wanted: nothing used up
		TS_ASSERT_EQUALS(q.size(), 1u);
		q.takeFor(true, false, a, k);
		TS_ASSERT_EQUALS(a, 5u);
		TS_ASSERT_EQUALS(k, 0u);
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
