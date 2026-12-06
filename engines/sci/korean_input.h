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

#ifndef SCI_KOREAN_INPUT_H
#define SCI_KOREAN_INPUT_H

#include "common/hangul.h"
#include "common/array.h"
#include "common/str.h"

namespace Sci {

/**
 * The OS-IME syllables of the surrogate keys ('x', see KoreanEditLine) a script has taken from the event queue, newest
 * last. Only the edit control uses them, and it reads the NEWEST ones: when it runs, the key that opened the prompt (if
 * the line still has to adopt it) and the key it was handed are the last entries; anything older is a key the script took
 * somewhere else (a message box, a cutscene, a press-a-key screen) and is dropped. A real 'x' key pushes 0 so it
 * is never replaced by a syllable. One slot per key keeps two syllables that arrive together apart (an IME commit of a word).
 */
class OsImeQueue {
public:
	/**
	 * A key-down the script took: @p surrogate when it is the surrogate key 'x' (an OS-IME syllable @p syllable, or a real 'x'
	 * with 0). Other keys leave no entry.
	 */
	void keyTaken(bool surrogate, uint32 syllable) {
		if (!surrogate)
			return;
		if (_q.size() >= 16)
			_q.remove_at(0);
		_q.push_back(syllable);
	}
	/** What EventManager does for each key-down it hands to a script: @p hangulInput is the game's Korean typing, @p character the SCI key. */
	void eventTaken(bool hangulInput, uint16 character, uint32 osImeChar);
	/**
	 * The syllables for one edit control call: @p forAdopt for the key that opened the prompt (when @p wantAdopt), @p forKey
	 * for the key handed to the control (when @p wantKey); 0 where there is none. Clears the queue when it is used.
	 */
	void takeFor(bool wantAdopt, bool wantKey, uint32 &forAdopt, uint32 &forKey) {
		forAdopt = forKey = 0;
		if (!wantAdopt && !wantKey)
			return;
		const uint n = _q.size();
		if (wantKey && n)
			forKey = _q[n - 1];
		if (wantAdopt && n > (wantKey ? 1u : 0u))
			forAdopt = _q[n - 1 - (wantKey ? 1 : 0)];
		_q.clear();
	}
	void clear() { _q.clear(); }
	uint size() const { return _q.size(); }

private:
	Common::Array<uint32> _q;
};


/**
 * The text of a SCI edit control (the parser prompt) while a Korean
 * (TextMode::kUtf8) game runs: UTF-8 bytes, a cursor that is a byte offset
 * on a code point boundary, Hangul composed by the built-in two-set
 * composer (DESIGN.md section 6) and finished syllables of an OS input
 * method. Knows nothing of the engine: GfxControls16 hands it the keys.
 *
 * The syllable being composed is written into the text as it grows (the
 * pre-edit is drawn as text), from runStart() to the cursor.
 */
class KoreanEditLine {
public:
	/** SCI key codes the line handles (engines/sci/event.h kSciKey*). */
	enum {
		kKeyBackspace = 8,
		kKeyEtx = 3,
		kKeyHome = 0x4700,
		kKeyUp = 0x4800,
		kKeyLeft = 0x4B00,
		kKeyRight = 0x4D00,
		kKeyEnd = 0x4F00,
		kKeyDelete = 0x5300
	};
	/** The key the event manager gives a script for an OS-IME syllable (SCI0 opens the prompt only on ASCII). */
	enum { kOsImeSurrogateKey = 'x' };

	/**
	 * The OS-IME syllable a key-down carries: the backend gives one as a
	 * key with no key code and a character above Latin-1; 0 for any other key.
	 */
	static uint32 osImeCodeOf(bool noKeyCode, uint32 ascii) { return noKeyCode && ascii >= 0x100 ? ascii : 0; }

	enum Result {
		kIgnored, ///< not a key of the line
		kChanged, ///< text or cursor changed
		kRefused  ///< the key would overflow the field: nothing changed
	};

	KoreanEditLine() : _runStart(0), _composing(false) {}

	/**
	 * Before a key: a text the line did not write last (another control,
	 * the script changed it) drops the composition. A prompt the script just
	 * opened with its first key in it is taken over: the surrogate 'x' of an
	 * OS-IME syllable @p osImeCp becomes that syllable, and in Hangul mode a
	 * jamo key becomes the first jamo. True when @p text changed.
	 */
	bool adopt(Common::String &text, uint &cursor, bool hangulMode, uint32 osImeCp, uint maxBytes);

	/**
	 * Whether adopt() would use the key behind the surrogate: a text the line did not write last that is the surrogate
	 * key alone. The control asks the OsImeQueue for the syllable only then, so a key is never taken without being used.
	 */
	bool adoptWantsKey(const Common::String &text, uint cursor) const {
		return text != _last && text.size() == 1 && cursor == 1 && text[0] == kOsImeSurrogateKey;
	}

	/**
	 * One key. @p ctrl: Control held. @p osImeCp: the syllable behind a
	 * surrogate key (0 for none). @p maxBytes: the field's room. @p alt:
	 * Alt held: the key is the game's or ScummVM's shortcut (Alt+S is the
	 * screenshot), not text, and is ignored.
	 */
	Result key(uint16 key, bool ctrl, bool hangulMode, uint32 osImeCp, Common::String &text, uint &cursor, uint maxBytes,
	           bool alt = false);

	/**
	 * One call of the edit control: adopt() for a prompt just opened with its first key, then key() for the key event
	 * @p keyEvent (when the control was handed a key-down: @p key, @p ctrl, @p alt). The OS-IME syllables come from
	 * @p ime, the keys the script took, and only when this call uses them. True when @p text changed.
	 */
	bool process(Common::String &text, uint &cursor, bool hangulMode, uint maxBytes, OsImeQueue &ime, bool keyEvent,
	             uint16 keyCode, bool ctrl, bool alt);

	/** Undoes the last key that returned kChanged (the field could not show it). */
	void undo(Common::String &text, uint &cursor);

	/** Ends the composition; the syllable stays in the text. */
	void commit() { _composing = false; _hangul.reset(); }
	/** After the control wrote @p text back. */
	void remember(const Common::String &text) { _last = text; }

	bool isComposing() const { return _composing; }
	uint runStart() const { return _runStart; }

	static uint prevBoundary(const Common::String &text, uint pos);
	static uint nextBoundary(const Common::String &text, uint pos);
	static Common::String encode(uint32 cp);

private:
	/** The composer's text in place of [runStart, cursor). */
	bool writeRun(Common::String &text, uint &cursor, uint maxBytes);
	void snapshot(const Common::String &text, uint cursor);

	Common::HangulComposer _hangul;
	uint _runStart;
	bool _composing;
	Common::String _last;

	Common::HangulComposer _undoHangul;
	uint _undoRunStart;
	bool _undoComposing;
	Common::String _undoText;
	uint _undoCursor;
};

inline void OsImeQueue::eventTaken(bool hangulInput, uint16 character, uint32 osImeChar) {
	if (hangulInput)
		keyTaken(character == KoreanEditLine::kOsImeSurrogateKey, osImeChar);
}

} // End of namespace Sci

#endif
