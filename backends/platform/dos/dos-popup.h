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

#ifndef BACKENDS_PLATFORM_DOS_DOS_POPUP_H
#define BACKENDS_PLATFORM_DOS_DOS_POPUP_H

#include "common/str.h"
#include "common/str-array.h"

namespace DOS {

/**
 * A GUI dialog's own text, shown on the loading screen while the game's
 * mode (and with it the GUI overlay) is not up yet, and the key the user
 * presses: Enter is the first button, Esc the last, see popup-text.h.
 * Returns the index of the button chosen (0 for a dialog with none), or -1
 * when there is no loading screen to show it on: the caller then runs the
 * dialog as usual. An OK-only text already shown in this run returns 0
 * without being shown again.
 */
int popupModal(const Common::String &text, const Common::StringArray &buttons);

} // End of namespace DOS

#endif
