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

#ifndef BACKENDS_EVENTS_DEFAULT_DEBUG_CMD_H
#define BACKENDS_EVENTS_DEFAULT_DEBUG_CMD_H

#include "common/array.h"
#include "common/events.h"
#include "common/str.h"

namespace Common {

/**
 * An optional command channel for scripted runs and tests (configure --enable-debug-cmd; the
 * setting debug_cmd=<fifo>). Lines written to the FIFO are read once per event poll, in the
 * engine's thread; each is answered with one line appended to <fifo>.out. Commands:
 *
 *   key NAME            a key press and release; NAME: a-z 0-9 return escape tab space backspace up down left right
 *                       f1..f12 home end pageup pagedown, with ctrl+ alt+ shift+ in front
 *   text STRING         the characters of STRING as key presses (the rest of the line, ASCII)
 *   ime STRING          each UTF-8 character as an OS input method would deliver it (keycode INVALID, ascii = code point)
 *   click X Y [r|m]     mouse move + button press and release at X Y (game screen coordinates)
 *   move X Y            mouse move
 *   custom N            engine action N (EVENT_CUSTOM_ENGINE_ACTION_START)
 *   save N [DESC]       Engine::saveGameState;   load N   Engine::loadGameState
 *   shot PATH           the backend screen as a PNG
 *   state               engine, target, screen size and format, mouse, paused
 *   debugger            attach the engine's debugger (with --enable-text-console it reads its commands from stdin)
 *   echo TEXT           reply TEXT (a marker for scripts)
 *   sync                replies when every event of the lines before it was taken by the engine (lines run in order, see poll)
 *   wait N              skip N polls (N 0..100000)
 *
 * `ok` means the events were queued, not handled. Injected keys are events of the engine, not keymapper input: F5, Ctrl+F5, Alt+S
 * and the other keymapper shortcuts do not fire. Never enable this in a release build (configure --enable-debug-cmd).
 */
/**
 * The text read from the FIFO, cut into lines. NUL bytes become spaces (they would end a C string and lose the rest), a line longer
 * than kMaxLine is dropped whole (next() reports it once) and the bytes up to its end are discarded.
 */
class LineBuffer {
public:
	/** A line is at most kMaxLine bytes; the bytes waiting to be run are bounded by the caller through pending() (see DebugCmd::poll). */
	enum { kMaxLine = 64 * 1024 };
	enum { kDropMarker = 1 };	///< the line that stands for a dropped one
	LineBuffer() : _partialStart(0), _discarding(false) {}
	void add(const char *data, uint n);
	/** The next complete line; @p tooLong: a line over kMaxLine was dropped (@p line is then empty; one report per dropped line). False when none. */
	bool next(String &line, bool &tooLong);
	/** Bytes held, complete lines and the partial one. */
	uint pending() const { return _buf.size(); }

private:
	String _buf;
	uint _partialStart;	///< where the current (unfinished) line starts in _buf
	bool _discarding;	///< the rest of an over-long line is being thrown away
};

/** An integer argument: the whole text is a decimal number in lo..hi. */
bool parseIntArg(const String &text, long lo, long hi, int &out);

class DebugCmd {
public:
	DebugCmd();
	~DebugCmd();

	/** Opens the FIFO (created if missing, and it must be a FIFO, not a symlink or another file). */
	bool open(const String &path);
	bool isOpen() const { return _fd >= 0; }
	/** Whether an errno of open()/mkfifo() means trying again cannot help (a symlink, no permission, not a folder) or may (ENOENT, EMFILE, EINTR). */
	static bool openErrorIsPermanent(int err);
	/** After a failed open(): why, and whether trying again cannot help (a path of the wrong type, no permission). */
	const String &lastError() const { return _error; }
	bool lastErrorIsPermanent() const { return _permanent; }
	/**
	 * Reads the pending lines and runs them: events go to @p out. A line runs only when @p queueEmpty (every event of the earlier
	 * lines was taken by the engine) and no `wait` is pending, so `text abc` then `shot` in one write shoots after the text.
	 */
	void poll(Array<Event> &out, bool queueEmpty);

	/** The commands that only make events (key text ime click move custom echo): true if @p cmd is one; the reply in @p reply. */
	static bool runInput(const String &cmd, const String &rest, Array<Event> &out, String &reply);

	/** One line. Returns the reply. */
	String run(const String &line, Array<Event> &out);

	/** "ctrl+alt+f5" -> keycode and flags; false for an unknown name. */
	static bool parseKey(const String &name, KeyState &key);
	/** The press and release events of @p key. */
	static void keyEvents(const KeyState &key, Array<Event> &out);
	/** UTF-8 text as IME syllable events (keycode INVALID, ascii = code point). */
	static void imeEvents(const String &utf8, Array<Event> &out);

private:
	void reply(const String &line);
	int _fd, _outFd;
	String _path, _error;
	bool _permanent;
	LineBuffer _lines;
	uint _outBytes;
	int _waitPolls;
};

} // End of namespace Common

#endif
