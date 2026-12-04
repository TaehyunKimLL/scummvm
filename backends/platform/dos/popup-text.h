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


#ifndef BACKENDS_PLATFORM_DOS_POPUP_TEXT_H
#define BACKENDS_PLATFORM_DOS_POPUP_TEXT_H

#include "common/array.h"
#include "common/keyboard.h"
#include "common/scummsys.h"
#include "common/str-array.h"
#include "common/str.h"

namespace DOS {

/*
 * The text and keys of the pop-up the loading screen shows for a GUI
 * dialog requested before the game's mode is up (the overlay cannot be
 * drawn then). No DJGPP and no SDL here: the wrapping, the button list and
 * the key mapping are plain code, tested on the host (test/backends/dos_popup.h).
 */

/** One printable ASCII line of a pop-up. */
typedef Common::Array<Common::String> PopupLines;

/**
 * @p text as ASCII, word-wrapped to @p cols characters. Line feeds start a
 * new line (a blank line stays), a UTF-8 (or other 8-bit) character becomes
 * one '?', other control characters become spaces, a word longer than a line
 * is cut at the line's end. Trailing spaces are dropped. Empty text gives no lines.
 */
inline PopupLines popupWrap(const Common::String &text, uint cols) {
	PopupLines out;
	if (cols == 0)
		return out;
	// Sanitised first: one byte per output character, '\n' kept.
	Common::String s;
	for (uint i = 0; i < text.size(); ++i) {
		const byte c = (byte)text[i];
		if (c >= 0x80 && c < 0xC0 && i > 0 && (byte)text[i - 1] >= 0x80)
			continue;	// a UTF-8 continuation byte: its character is one '?'
		if (c == '\r')
			continue;
		s += c >= 0x80 ? '?' : (c == '\n') ? '\n' : (c < 0x20 || c == 0x7F) ? ' ' : (char)c;
	}
	uint start = 0;
	while (start <= s.size()) {
		uint end = start;
		while (end < s.size() && s[end] != '\n')
			++end;
		// One paragraph, s[start, end).
		Common::String line;
		uint i = start;
		while (i < end) {
			while (i < end && s[i] == ' ')
				++i;
			uint j = i;
			while (j < end && s[j] != ' ')
				++j;
			if (j == i)
				break;
			Common::String word(s.c_str() + i, j - i);
			i = j;
			while (word.size() > cols) {	// a word longer than a line
				if (!line.empty()) {
					out.push_back(line);
					line.clear();
				}
				out.push_back(Common::String(word.c_str(), cols));
				word = Common::String(word.c_str() + cols);
			}
			if (line.empty())
				line = word;
			else if (line.size() + 1 + word.size() <= cols)
				line += " " + word;
			else {
				out.push_back(line);
				line = word;
			}
		}
		out.push_back(line);
		if (end >= s.size())
			break;
		start = end + 1;
	}
	// A final line feed does not add a blank line; blank lines at the end go.
	while (!out.empty() && out.back().empty())
		out.pop_back();
	return out;
}

/**
 * @p text with the line feeds of hard-wrapped prose taken out: a single line
 * feed after a line of at least @p longLine characters (one that was cut to
 * the width of a GUI dialog, not a short line of a list) becomes a space, so
 * the text wraps to this screen's width instead. Blank lines stay.
 */
inline Common::String popupReflow(const Common::String &text, uint longLine = 30) {
	Common::String out;
	uint lineStart = 0;
	for (uint i = 0; i < text.size(); ++i) {
		const char c = text[i];
		if (c == '\n') {
			const bool prose = i - lineStart >= longLine && i + 1 < text.size() && text[i + 1] != '\n' && text[i + 1] != '\r';
			out += prose ? ' ' : '\n';
			lineStart = i + 1;
		} else {
			out += c;
		}
	}
	return out;
}

/** The ASCII letters and digits of @p label (the rest, including every non-ASCII character, dropped by the screen as '?'). */
inline Common::String popupLabel(const Common::String &label) {
	Common::String out;
	bool alnum = false;
	for (uint i = 0; i < label.size(); ++i) {
		const byte c = (byte)label[i];
		if (c == '~')
			continue;	// the GUI's shortcut marker
		if (c >= 0x80 && c < 0xC0 && i > 0 && (byte)label[i - 1] >= 0x80)
			continue;
		if (c >= 0x80 || c < 0x20 || c == 0x7F) {
			out += '?';
			continue;
		}
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
			alnum = true;
		out += (char)c;
	}
	return alnum ? out : Common::String();	// "???" says nothing: the key alone does
}

/** The upper-case first letter of the button's label, or 0 when it has none (not ASCII) or another button starts with the same. */
inline char popupLetter(const Common::StringArray &labels, uint i) {
	const Common::String l = popupLabel(labels[i]);
	if (l.empty() || !((l[0] >= 'A' && l[0] <= 'Z') || (l[0] >= 'a' && l[0] <= 'z')))
		return 0;
	const char c = (l[0] >= 'a' && l[0] <= 'z') ? (char)(l[0] - 'a' + 'A') : l[0];
	for (uint k = 0; k < labels.size(); ++k) {
		if (k == i)
			continue;
		const Common::String o = popupLabel(labels[k]);
		if (!o.empty() && ((o[0] >= 'a' && o[0] <= 'z') ? (char)(o[0] - 'a' + 'A') : o[0]) == c)
			return 0;
	}
	return c;
}

/**
 * The keys that choose button @p i, for the list: "Enter" for the first
 * (the default), "Esc" for the last of several (the cancel), its first
 * letter when no other button starts with it, and its number when it has
 * no other key but the first nine buttons' numbers always work.
 */
inline Common::String popupKeyHint(const Common::StringArray &labels, uint i) {
	Common::String h;
	const uint n = labels.size();
	if (i == 0)
		h = "Enter";
	else if (i == n - 1)
		h = "Esc";
	const char letter = popupLetter(labels, i);
	if (letter)
		h += Common::String(h.empty() ? "" : "/") + Common::String(1, letter);
	if (h.empty() && i < 9)
		h = Common::String(1, (char)('1' + i));
	return h;
}

/**
 * The button chosen by key @p code / @p ascii of a pop-up with @p labels, or -1
 * for a key that chooses none. With no button or one, Enter, Esc and Space
 * choose index 0 (the dialog's default result). With several: Enter is the
 * first, Esc the last, a letter the one button that starts with it, 1 to 9
 * the nth.
 */
inline int popupKeyChoice(const Common::StringArray &labels, Common::KeyCode code, int ascii) {
	const uint n = labels.size();
	const bool enter = code == Common::KEYCODE_RETURN || code == Common::KEYCODE_KP_ENTER;
	if (n <= 1)
		return (enter || code == Common::KEYCODE_ESCAPE || code == Common::KEYCODE_SPACE) ? 0 : -1;
	if (enter)
		return 0;
	if (code == Common::KEYCODE_ESCAPE)
		return (int)n - 1;
	if (ascii >= '1' && ascii <= '9' && (uint)(ascii - '1') < n)
		return ascii - '1';
	if ((ascii >= 'a' && ascii <= 'z') || (ascii >= 'A' && ascii <= 'Z')) {
		const char up = (ascii >= 'a') ? (char)(ascii - 'a' + 'A') : (char)ascii;
		for (uint i = 0; i < n; ++i)
			if (popupLetter(labels, i) == up)
				return (int)i;
	}
	return -1;
}

/**
 * The lines of the pop-up: the message wrapped to @p cols (cut to leave
 * room within @p maxRows, ending in "..."), a blank line, then the choice:
 * "Press Enter to continue." for no button or one, else one "[keys] label"
 * line per button (the label cut to the line).
 */
inline PopupLines popupLines(const Common::String &text, const Common::StringArray &labels, uint cols, uint maxRows) {
	PopupLines tail;
	if (labels.size() <= 1) {
		tail.push_back("Press Enter to continue.");
	} else {
		for (uint i = 0; i < labels.size(); ++i) {
			Common::String l = "[" + popupKeyHint(labels, i) + "]";
			const Common::String name = popupLabel(labels[i]);
			if (!name.empty())
				l += " " + name;
			if (l.size() > cols)
				l = Common::String(l.c_str(), cols);
			tail.push_back(l);
		}
	}
	PopupLines msg = popupWrap(popupReflow(text), cols);
	const uint room = maxRows > tail.size() + 1 ? maxRows - tail.size() - 1 : 0;
	if (msg.size() > room) {
		msg.resize(room);
		if (room) {
			Common::String &last = msg[room - 1];
			if (last.size() + 3 > cols)
				last = Common::String(last.c_str(), cols > 3 ? cols - 3 : 0);
			last += "...";
		}
	}
	PopupLines out = msg;
	out.push_back(Common::String());
	for (uint i = 0; i < tail.size(); ++i)
		out.push_back(tail[i]);
	return out;
}

} // End of namespace DOS

#endif
