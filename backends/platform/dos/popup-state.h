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

#ifndef BACKENDS_PLATFORM_DOS_POPUP_STATE_H
#define BACKENDS_PLATFORM_DOS_POPUP_STATE_H

#include "common/scummsys.h"
#include "common/str.h"
#include "common/str-array.h"

namespace DOS {

/**
 * The loading screen's halt (the bar stopped, a reason shown) and the
 * pop-up of a dialog over it. A pop-up uses the halted state itself (the
 * bar stops, keys are for it) but is not a halt: a halt that was there when
 * it opened (an engine that failed before its first frame, then its error
 * dialog) is still there when it closes, with its reason.
 */
struct HaltState {
	enum { kReasonSize = 80 };
	volatile bool halted;
	bool popup;
	char reason[kReasonSize];
	bool savedHalted;
	char savedReason[kReasonSize];
	Common::String text;	///< the open pop-up's text
	Common::StringArray labels;	///< and its buttons

	HaltState() { reset(); }

	void reset() {
		halted = popup = savedHalted = false;
		reason[0] = savedReason[0] = '\0';
		text.clear();
		labels.clear();
	}

	/** Stops with @p text as the reason; false (nothing changed) when already stopped. */
	bool halt(const char *text) {
		if (halted)
			return false;
		Common::strlcpy(reason, text, kReasonSize);
		halted = true;
		return true;
	}

	/**
	 * A pop-up opens: the halt (if any) is kept aside, the screen is halted.
	 * False, with nothing changed (not the text, not the saved halt), when one is open already.
	 */
	bool popupBegin(const Common::String &t, const Common::StringArray &l) {
		if (popup)
			return false;
		savedHalted = halted;
		Common::strlcpy(savedReason, reason, kReasonSize);
		text = t;
		labels = l;
		popup = true;
		halted = true;
		return true;
	}

	/** The pop-up closes: the halt as it was before comes back. False when none was open. */
	bool popupEnd() {
		if (!popup)
			return false;
		popup = false;
		Common::strlcpy(reason, savedReason, kReasonSize);
		halted = savedHalted;
		savedHalted = false;
		text.clear();
		labels.clear();
		return true;
	}
};

} // End of namespace DOS

#endif
