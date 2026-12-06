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

#define FORBIDDEN_SYMBOL_ALLOW_ALL
#include "common/scummsys.h"

#ifdef USE_DEBUG_CMD

#include "backends/events/default/debug-cmd.h"

#include "common/util.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

namespace Common {

namespace {

struct NamedKey {
	const char *name;
	KeyCode code;
	uint16 ascii;
};

const NamedKey kKeys[] = {
	{ "return", KEYCODE_RETURN, 13 }, { "enter", KEYCODE_RETURN, 13 }, { "escape", KEYCODE_ESCAPE, 27 }, { "esc", KEYCODE_ESCAPE, 27 },
	{ "tab", KEYCODE_TAB, 9 }, { "space", KEYCODE_SPACE, ' ' }, { "backspace", KEYCODE_BACKSPACE, 8 },
	{ "up", KEYCODE_UP, 0 }, { "down", KEYCODE_DOWN, 0 }, { "left", KEYCODE_LEFT, 0 }, { "right", KEYCODE_RIGHT, 0 },
	{ "home", KEYCODE_HOME, 0 }, { "end", KEYCODE_END, 0 }, { "pageup", KEYCODE_PAGEUP, 0 }, { "pagedown", KEYCODE_PAGEDOWN, 0 },
	{ "f1", KEYCODE_F1, 0 }, { "f2", KEYCODE_F2, 0 }, { "f3", KEYCODE_F3, 0 }, { "f4", KEYCODE_F4, 0 }, { "f5", KEYCODE_F5, 0 },
	{ "f6", KEYCODE_F6, 0 }, { "f7", KEYCODE_F7, 0 }, { "f8", KEYCODE_F8, 0 }, { "f9", KEYCODE_F9, 0 }, { "f10", KEYCODE_F10, 0 },
	{ "f11", KEYCODE_F11, 0 }, { "f12", KEYCODE_F12, 0 }
};

Event keyEvent(EventType type, const KeyState &key) {
	Event e;
	e.type = type;
	e.kbd = key;
	return e;
}

bool nextWord(const String &s, uint &pos, String &word) {
	while (pos < s.size() && s[pos] == ' ')
		++pos;
	if (pos >= s.size())
		return false;
	uint b = pos;
	while (pos < s.size() && s[pos] != ' ')
		++pos;
	word = String(s.c_str() + b, pos - b);
	return true;
}

} // End of anonymous namespace

bool DebugCmd::parseKey(const String &name, KeyState &key) {
	key = KeyState();
	String n = name;
	n.toLowercase();
	for (;;) {
		if (n.hasPrefix("ctrl+")) {
			key.flags |= KBD_CTRL;
			n = String(n.c_str() + 5);
		} else if (n.hasPrefix("alt+")) {
			key.flags |= KBD_ALT;
			n = String(n.c_str() + 4);
		} else if (n.hasPrefix("shift+")) {
			key.flags |= KBD_SHIFT;
			n = String(n.c_str() + 6);
		} else
			break;
	}
	for (uint i = 0; i < ARRAYSIZE(kKeys); ++i) {
		if (n == kKeys[i].name) {
			key.keycode = kKeys[i].code;
			key.ascii = kKeys[i].ascii;
			return true;
		}
	}
	if (n.size() == 1 && ((n[0] >= 'a' && n[0] <= 'z') || (n[0] >= '0' && n[0] <= '9'))) {
		key.keycode = (KeyCode)(n[0] >= 'a' ? KEYCODE_a + (n[0] - 'a') : KEYCODE_0 + (n[0] - '0'));
		key.ascii = (key.flags & KBD_SHIFT) && n[0] >= 'a' ? n[0] - 32 : n[0];
		return true;
	}
	return false;
}

void DebugCmd::keyEvents(const KeyState &key, Array<Event> &out) {
	out.push_back(keyEvent(EVENT_KEYDOWN, key));
	out.push_back(keyEvent(EVENT_KEYUP, key));
}

void DebugCmd::imeEvents(const String &utf8, Array<Event> &out) {
	U32String u = utf8.decode();
	for (uint i = 0; i < u.size(); ++i) {
		KeyState k;
		k.keycode = KEYCODE_INVALID;
		k.ascii = u[i] > 0xFFFF ? 0xFFFD : (uint16)u[i];
		keyEvents(k, out);
	}
}

void LineBuffer::add(const char *data, uint n) {
	for (uint i = 0; i < n; ++i) {
		// NUL would end a C string and \1 is the marker of a dropped line: both become spaces.
		const char c = (data[i] && data[i] != kDropMarker) ? data[i] : ' ';
		if (_discarding) {
			if (c == '\n')
				_discarding = false;
			continue;
		}
		_buf += c;
		if (c == '\n') {
			_partialStart = _buf.size();
		} else if (_buf.size() - _partialStart > (uint)kMaxLine) {
			// Only the line being read counts, not the lines waiting before it: drop it whole and leave a marker line in its place,
			// so next() reports it after the lines before it and before the lines after it.
			_buf = String(_buf.c_str(), _partialStart);
			_buf += kDropMarker;
			_buf += '\n';
			_partialStart = _buf.size();
			_discarding = true;
		}
	}
}

bool LineBuffer::next(String &line, bool &tooLong) {
	tooLong = false;
	const char *nl = strchr(_buf.c_str(), '\n');
	if (!nl)
		return false;
	const uint len = nl - _buf.c_str();
	line = String(_buf.c_str(), len);
	_buf = String(nl + 1);
	_partialStart = _partialStart > len + 1 ? _partialStart - len - 1 : 0;
	if (len == 1 && line[0] == kDropMarker) {
		tooLong = true;
		line.clear();
	}
	return true;
}

bool DebugCmd::openErrorIsPermanent(int err) {
	switch (err) {
	case ELOOP:	// a symlink
	case ENXIO:
	case EACCES:
	case EPERM:
	case ENOTDIR:
	case EISDIR:
	case EROFS:
		return true;
	default:	// ENOENT (the folder may appear), EMFILE, ENFILE, EINTR, EAGAIN, ...: try again later
		return false;
	}
}

bool parseIntArg(const String &text, long lo, long hi, int &out) {
	if (text.empty())
		return false;
	char *end = nullptr;
	const long v = strtol(text.c_str(), &end, 10);
	if (*end || v < lo || v > hi)
		return false;
	out = (int)v;
	return true;
}

bool DebugCmd::runInput(const String &cmd, const String &rest, Array<Event> &out, String &reply) {
	if (cmd == "key") {
		KeyState k;
		if (!parseKey(rest, k))
			{ reply = "error unknown key " + rest; return true; }
		keyEvents(k, out);
		{ reply = "ok"; return true; }
	}
	if (cmd == "text") {
		for (uint i = 0; i < rest.size(); ++i) {
			KeyState k;
			const char c = rest[i];
			if (c == ' ')
				parseKey("space", k);
			else if (!parseKey(String(1, c), k) && !(c >= 'A' && c <= 'Z' && parseKey(String(1, c + 32), k))) {
				k = KeyState();
				k.keycode = KEYCODE_INVALID;	// punctuation: ascii only
				k.ascii = (byte)c;
			}
			if (c >= 'A' && c <= 'Z') {
				k.ascii = c;
				k.flags |= KBD_SHIFT;
			}
			keyEvents(k, out);
		}
		{ reply = "ok"; return true; }
	}
	if (cmd == "ime") {
		imeEvents(rest, out);
		{ reply = "ok"; return true; }
	}
	if (cmd == "click" || cmd == "move") {
		String a, b, c;
		uint p = 0;
		if (!nextWord(rest, p, a) || !nextWord(rest, p, b))
			{ reply = "error usage: " + cmd + " X Y"; return true; }
		nextWord(rest, p, c);
		Event e;
		e.type = EVENT_MOUSEMOVE;
		int x, y;
		if (!parseIntArg(a, -32768, 32767, x) || !parseIntArg(b, -32768, 32767, y)) {
			reply = "error: " + cmd + " X Y must be integers -32768..32767";
			return true;
		}
		e.mouse = Point(x, y);
		out.push_back(e);
		if (cmd == "click") {
			const bool r = c == "r", m = c == "m";
			e.type = r ? EVENT_RBUTTONDOWN : m ? EVENT_MBUTTONDOWN : EVENT_LBUTTONDOWN;
			out.push_back(e);
			e.type = r ? EVENT_RBUTTONUP : m ? EVENT_MBUTTONUP : EVENT_LBUTTONUP;
			out.push_back(e);
		}
		{ reply = "ok"; return true; }
	}
	if (cmd == "custom") {
		Event e;
		e.type = EVENT_CUSTOM_ENGINE_ACTION_START;
		int n;
		if (!parseIntArg(rest, 0, 65535, n)) {
			reply = "error: custom N must be an integer 0..65535";
			return true;
		}
		e.customType = n;
		out.push_back(e);
		{ reply = "ok"; return true; }
	}
	if (cmd == "echo") {
		reply = rest;
		return true;
	}
	return false;
}

} // End of namespace Common

#endif // USE_DEBUG_CMD
