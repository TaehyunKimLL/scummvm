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
 */


#include <cxxtest/TestSuite.h>
#include "backends/platform/dos/popup-state.h"
#include "backends/platform/dos/popup-text.h"

// The pop-up of a GUI dialog before the game's mode: wrapping, button list, keys.
class DosPopupTestSuite : public CxxTest::TestSuite {
	static Common::StringArray btns(const char *a = nullptr, const char *b = nullptr, const char *c = nullptr, const char *d = nullptr) {
		Common::StringArray r;
		if (a) r.push_back(a);
		if (b) r.push_back(b);
		if (c) r.push_back(c);
		if (d) r.push_back(d);
		return r;
	}
	static int key(const Common::StringArray &l, Common::KeyCode k, int ascii = 0) {
		return DOS::popupKeyChoice(l, k, ascii);
	}

	static Common::StringArray none() { return Common::StringArray(); }

public:
	void test_wrap_fits_the_columns() {
		const DOS::PopupLines l = DOS::popupWrap("the quick brown fox jumps over the lazy dog", 16);
		TS_ASSERT_EQUALS(l.size(), 3u);
		TS_ASSERT_EQUALS(l[0], "the quick brown");
		TS_ASSERT_EQUALS(l[1], "fox jumps over");
		TS_ASSERT_EQUALS(l[2], "the lazy dog");
		for (uint i = 0; i < l.size(); ++i)
			TS_ASSERT(l[i].size() <= 16u);
	}

	void test_wrap_exact_width_stays_on_one_line() {
		const DOS::PopupLines l = DOS::popupWrap("abcd efgh", 9);
		TS_ASSERT_EQUALS(l.size(), 1u);
		TS_ASSERT_EQUALS(l[0], "abcd efgh");
		TS_ASSERT_EQUALS(DOS::popupWrap("abcd efgh", 8).size(), 2u);
	}

	void test_wrap_40_and_80_columns() {
		const Common::String t = "This game has audio tracks on its CD. These\ntracks need to be ripped from the CD using\nan appropriate CD audio extracting tool in\norder to listen to the game's music.\nSee the documentation (CD audio) for details.";
		const uint cols[2] = { 40, 80 };
		for (int k = 0; k < 2; ++k) {
			const DOS::PopupLines l = DOS::popupWrap(t, cols[k]);
			TS_ASSERT(l.size() >= 5u);
			for (uint i = 0; i < l.size(); ++i)
				TS_ASSERT(l[i].size() <= cols[k]);
		}
		// At 80 columns each source line is one line; at 40 the 42-character first line wraps.
		TS_ASSERT_EQUALS(DOS::popupWrap(t, 80).size(), 5u);
		TS_ASSERT(DOS::popupWrap(t, 40).size() > 5u);
		TS_ASSERT_EQUALS(DOS::popupWrap(t, 80)[0], "This game has audio tracks on its CD. These");
	}

	void test_wrap_keeps_every_word_when_joined() {
		const Common::String t = "one two three four five six seven eight nine ten";
		const DOS::PopupLines l = DOS::popupWrap(t, 11);
		Common::String j;
		for (uint i = 0; i < l.size(); ++i)
			j += (i ? " " : "") + l[i];
		TS_ASSERT_EQUALS(j, t);
	}

	void test_wrap_non_ascii_is_a_question_mark_per_character() {
		// "Korean" in Hangul: 3 characters of 3 UTF-8 bytes each; e-acute: 2 bytes.
		const DOS::PopupLines l = DOS::popupWrap("a\xED\x95\x9C\xEA\xB5\xAD\xEC\x96\xB4 caf\xC3\xA9", 40);
		TS_ASSERT_EQUALS(l.size(), 1u);
		TS_ASSERT_EQUALS(l[0], "a??? caf?");
		// A lone 8-bit byte too (a Latin-1 text).
		TS_ASSERT_EQUALS(DOS::popupWrap("caf\xE9", 40)[0], "caf?");
	}

	void test_wrap_long_word_is_cut() {
		const DOS::PopupLines l = DOS::popupWrap("ab abcdefghijklmnopqrstuvwxyz cd", 10);
		TS_ASSERT_EQUALS(l.size(), 4u);
		TS_ASSERT_EQUALS(l[0], "ab");
		TS_ASSERT_EQUALS(l[1], "abcdefghij");
		TS_ASSERT_EQUALS(l[2], "klmnopqrst");
		TS_ASSERT_EQUALS(l[3], "uvwxyz cd");
	}

	void test_wrap_empty_and_degenerate() {
		TS_ASSERT_EQUALS(DOS::popupWrap("", 40).size(), 0u);
		TS_ASSERT_EQUALS(DOS::popupWrap("   ", 40).size(), 0u);
		TS_ASSERT_EQUALS(DOS::popupWrap("\n\n", 40).size(), 0u);
		TS_ASSERT_EQUALS(DOS::popupWrap("abc", 0).size(), 0u);
		const DOS::PopupLines one = DOS::popupWrap("abc", 1);
		TS_ASSERT_EQUALS(one.size(), 3u);
	}

	void test_wrap_line_feeds_and_blank_lines() {
		const DOS::PopupLines l = DOS::popupWrap("a\n\nb\r\nc\td\x01", 40);
		TS_ASSERT_EQUALS(l.size(), 4u);
		TS_ASSERT_EQUALS(l[0], "a");
		TS_ASSERT_EQUALS(l[1], "");
		TS_ASSERT_EQUALS(l[2], "b");
		TS_ASSERT_EQUALS(l[3], "c d");
	}

	void test_reflow_joins_hard_wrapped_prose_and_keeps_lists() {
		const Common::String prose = "This game has audio tracks on its CD. These\ntracks need to be ripped from the CD using\nan appropriate tool.";
		TS_ASSERT_EQUALS(DOS::popupReflow(prose), "This game has audio tracks on its CD. These tracks need to be ripped from the CD using an appropriate tool.");
		TS_ASSERT_EQUALS(DOS::popupReflow("Failed:\nDisk full\n\nRetry?"), "Failed:\nDisk full\n\nRetry?");
		TS_ASSERT_EQUALS(DOS::popupReflow("a line that is long enough to count\n\nnext"), "a line that is long enough to count\n\nnext");
		TS_ASSERT_EQUALS(DOS::popupReflow("a line that is long enough to count\n"), "a line that is long enough to count\n");
		// The Loom text fits 10 rows on a 36-column screen once it is reflowed.
		const DOS::PopupLines l = DOS::popupLines("This game has audio tracks on its CD. These\ntracks need to be ripped from the CD using\nan appropriate CD audio extracting tool in\norder to listen to the game's music.\nSee the documentation (CD audio) for details.", btns("OK"), 36, 10);
		TS_ASSERT(l.size() <= 10u);
		TS_ASSERT_EQUALS(l[l.size() - 1], "Press Enter to continue.");
		for (uint i = 0; i < l.size(); ++i)
			TS_ASSERT(!l[i].hasSuffix("..."));
	}

	void test_lines_ok_only_says_enter() {
		const DOS::PopupLines l = DOS::popupLines("Hello", btns("OK"), 40, 20);
		TS_ASSERT_EQUALS(l.size(), 3u);
		TS_ASSERT_EQUALS(l[0], "Hello");
		TS_ASSERT_EQUALS(l[1], "");
		TS_ASSERT_EQUALS(l[2], "Press Enter to continue.");
		TS_ASSERT_EQUALS(DOS::popupLines("Hello", btns(), 40, 20)[2], "Press Enter to continue.");
	}

	void test_lines_list_the_buttons_with_their_keys() {
		const DOS::PopupLines l = DOS::popupLines("Sure?", btns("Yes", "No"), 40, 20);
		TS_ASSERT_EQUALS(l.size(), 4u);
		TS_ASSERT_EQUALS(l[2], "[Enter/Y] Yes");
		TS_ASSERT_EQUALS(l[3], "[Esc/N] No");
	}

	void test_lines_many_buttons() {
		const DOS::PopupLines l = DOS::popupLines("Pick", btns("Save", "Discard", "Dump", "Cancel"), 40, 20);
		TS_ASSERT_EQUALS(l.size(), 2u + 4u);
		TS_ASSERT_EQUALS(l[2], "[Enter/S] Save");
		// D is not unique (Discard, Dump): those two get their numbers.
		TS_ASSERT_EQUALS(l[3], "[2] Discard");
		TS_ASSERT_EQUALS(l[4], "[3] Dump");
		TS_ASSERT_EQUALS(l[5], "[Esc/C] Cancel");
	}

	void test_lines_cut_a_long_message_to_the_rows() {
		const DOS::PopupLines l = DOS::popupLines("a\nb\nc\nd\ne\nf\ng\nh", btns("OK"), 40, 6);
		TS_ASSERT_EQUALS(l.size(), 6u);
		TS_ASSERT_EQUALS(l[3], "d...");
		TS_ASSERT_EQUALS(l[5], "Press Enter to continue.");
		// No room at all: just the choice.
		TS_ASSERT_EQUALS(DOS::popupLines("a b c", btns("OK"), 40, 2).size(), 2u);
	}

	void test_lines_cut_a_long_last_line_with_the_dots_inside_the_columns() {
		const DOS::PopupLines l = DOS::popupLines("x\nabcdefghij\nz", btns("OK"), 10, 4);
		TS_ASSERT_EQUALS(l.size(), 4u);
		TS_ASSERT_EQUALS(l[1], "abcdefg...");
	}

	void test_non_ascii_button_text_shows_only_the_key() {
		// A Korean OK: nothing to read as ASCII.
		const DOS::PopupLines l = DOS::popupLines("x", btns("\xED\x99\x95\xEC\x9D\xB8", "\xEC\xB7\xA8\xEC\x86\x8C"), 40, 20);
		TS_ASSERT_EQUALS(l[2], "[Enter]");
		TS_ASSERT_EQUALS(l[3], "[Esc]");
	}

	void test_keys_ok_only() {
		const Common::StringArray l = btns("OK");
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_RETURN), 0);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_KP_ENTER), 0);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_ESCAPE), 0);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_SPACE, ' '), 0);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_a, 'a'), -1);
		TS_ASSERT_EQUALS(key(btns(), Common::KEYCODE_RETURN), 0);
	}

	void test_keys_yes_no() {
		const Common::StringArray l = btns("Yes", "No");
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_RETURN), 0);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_ESCAPE), 1);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_y, 'y'), 0);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_y, 'Y'), 0);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_n, 'n'), 1);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_x, 'x'), -1);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_SPACE, ' '), -1);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_2, '2'), 1);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_3, '3'), -1);
	}

	void test_keys_ambiguous_letter_is_ignored_and_number_works() {
		const Common::StringArray l = btns("Save", "Discard", "Dump", "Cancel");
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_d, 'd'), -1);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_3, '3'), 2);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_c, 'c'), 3);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_ESCAPE), 3);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_s, 'S'), 0);
	}

	void test_keys_many_buttons_numbers_stop_at_nine() {
		Common::StringArray l;
		for (int i = 0; i < 12; ++i)
			l.push_back(Common::String::format("%c%c", 'A' + i, 'a'));
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_9, '9'), 8);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_0, '0'), -1);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_ESCAPE), 11);
		TS_ASSERT_EQUALS(DOS::popupKeyHint(l, 11), "Esc/L");
		TS_ASSERT_EQUALS(DOS::popupKeyHint(l, 0), "Enter/A");
	}

	void test_keys_non_ascii_labels_use_numbers_and_enter_esc() {
		Common::StringArray l;
		l.push_back("\xED\x99\x95");
		l.push_back("\xEC\xB7\xA8");
		l.push_back("\xEC\x95\x84");
		TS_ASSERT_EQUALS(DOS::popupKeyHint(l, 1), "2");
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_2, '2'), 1);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_k, 'k'), -1);
		TS_ASSERT_EQUALS(key(l, Common::KEYCODE_ESCAPE), 2);
	}

	void test_label_marker_and_non_ascii() {
		TS_ASSERT_EQUALS(DOS::popupLabel("~O~K"), "OK");
		TS_ASSERT_EQUALS(DOS::popupLabel("\xEC\x95\x88"), "");
		TS_ASSERT_EQUALS(DOS::popupLabel("OK \xEC\x95\x88"), "OK ?");
	}

	void test_lone_cr_is_a_blank() {
		const DOS::PopupLines l = DOS::popupWrap("a\rb", 40);
		TS_ASSERT_EQUALS(l.size(), 1u);
		TS_ASSERT_EQUALS(l[0], "a b");
		TS_ASSERT_EQUALS(DOS::popupWrap("a\r\nb", 40).size(), 2u);
	}

	void test_popup_without_a_halt_leaves_none() {
		DOS::HaltState h;
		h.popupBegin("t", none());
		TS_ASSERT(h.halted && h.popup);
		TS_ASSERT(h.popupEnd());
		TS_ASSERT(!h.halted && !h.popup);
		TS_ASSERT(!h.popupEnd());
	}

	void test_popup_over_a_halt_gives_the_halt_back() {
		// The engine failed before its first frame (halted, with a reason), then its error dialog.
		DOS::HaltState h;
		TS_ASSERT(h.halt("Stopped: no game data"));
		h.popupBegin("t", none());
		TS_ASSERT(h.halted && h.popup);
		TS_ASSERT(!h.halt("Stopped: other"));	// a halt during the pop-up changes nothing
		TS_ASSERT_EQUALS(Common::String(h.reason), "Stopped: no game data");
		TS_ASSERT(h.popupEnd());
		TS_ASSERT(h.halted);
		TS_ASSERT(!h.popup);
		TS_ASSERT_EQUALS(Common::String(h.reason), "Stopped: no game data");
		TS_ASSERT(!h.halt("Stopped: again"));	// and it is still a halt
	}

	void test_halt_then_reset() {
		DOS::HaltState h;
		h.halt("x");
		h.popupBegin("t", none());
		h.reset();
		TS_ASSERT(!h.halted && !h.popup && !h.savedHalted);
		TS_ASSERT(h.halt("y"));
	}

	void test_nested_begin_keeps_the_first_save() {
		DOS::HaltState h;
		h.halt("r");
		h.popupBegin("t", none());
		h.popupBegin("t", none());
		h.popupEnd();
		TS_ASSERT(h.halted);
		TS_ASSERT_EQUALS(Common::String(h.reason), "r");
		// Without a halt: the second begin must not take the pop-up's own halted flag for a halt.
		DOS::HaltState g;
		g.popupBegin("t", none());
		g.popupBegin("t", none());
		g.popupEnd();
		TS_ASSERT(!g.halted);
	}

	void test_nested_begin_is_refused_and_keeps_the_open_popup() {
		DOS::HaltState h;
		Common::StringArray first = btns("OK"), second = btns("Yes", "No");
		TS_ASSERT(h.popupBegin("outer", first));
		TS_ASSERT(!h.popupBegin("inner", second));
		TS_ASSERT_EQUALS(h.text, "outer");
		TS_ASSERT_EQUALS(h.labels.size(), 1u);
		TS_ASSERT_EQUALS(h.labels[0], "OK");
		TS_ASSERT(h.popup && h.halted);
		// The outer one closes it for good: the state is clean.
		TS_ASSERT(h.popupEnd());
		TS_ASSERT(!h.popup && !h.halted);
		TS_ASSERT(h.text.empty() && h.labels.empty());
		TS_ASSERT(!h.popupEnd());
		// And it can open again.
		TS_ASSERT(h.popupBegin("next", second));
		TS_ASSERT_EQUALS(h.labels.size(), 2u);
	}
};
