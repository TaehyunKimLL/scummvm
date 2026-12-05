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

#ifndef GRAPHICS_HIRES_TEXT_HIRES_DEFAULTS_H
#define GRAPHICS_HIRES_TEXT_HIRES_DEFAULTS_H

#include "common/array.h"
#include "common/path.h"
#include "common/str.h"

#include "graphics/hires_text/hires_options.h"

namespace Graphics {

class HiResFiles;

/** The shipped defaults file (dists/engine-data/hires_text/defaults.ini; DOS: DATA\HIRES_TE\DEFAULTS.INI). */
extern const char *const kHiResDefaultsFile;
/** The largest defaults file read (a larger one is invalid). */
enum { kHiResDefaultsMaxSize = 65536 };

/** Whether @p key is a setting a defaults file may give (the keys parseHiResOptions() reads), ignoring case. */
bool hiResIsDefaultsKey(const Common::String &key);
/** Whether @p id is a platform id hiResPlatform() can say. */
bool hiResIsPlatformId(const Common::String &id);

/**
 * Parses a defaults file (docs/korean/plans/P9-defaults-file.md section 2) of @p size bytes into @p rows, in file order:
 * sections [platform], [platform:engine], [platform:engine:game] ('*' or empty = any), lines key = value. Bad lines are
 * warnings "NAME:LINE: ..." in @p warnings and are left out. False (and @p rows empty) when the file is invalid: larger
 * than kHiResDefaultsMaxSize, a NUL byte, or bad lines and not one good row. An empty file is valid and has no rows.
 */
bool hiResParseDefaults(const char *data, uint32 size, const Common::String &name, HiResDefaultRules &rows,
                        Common::Array<Common::String> &warnings);

/**
 * Reads the defaults file @p ref (data:NAME, an absolute path, or a path relative to @p gameDir) through @p files. False when
 * it is missing, cannot be read or is invalid: @p rows is then the built-in table, and a warning says so. An empty @p ref
 * reads no file: the built-in table, no warning, true.
 */
bool hiResLoadDefaults(HiResFiles &files, const Common::String &ref, const Common::Path &gameDir, HiResDefaultRules &rows,
                       Common::Array<Common::String> &warnings);

/**
 * The defaults table for ConfMan's current state: hires_text_defaults (else kHiResDefaultsFile) read with HiResDiskFiles,
 * again whenever the active domain, hires_text_defaults, the game folder (path) or extrapath changed since the last call, or after
 * hiResForgetDefaults() (base/main.cpp runGame() calls it for every game started, so an edited file is read when the same
 * target starts again). Its warnings go to warning(), each once per run.
 */
const HiResDefaultRules &hiResActiveDefaults();
/** How many warnings hiResActiveDefaults() has given so far (tests: a warning is given once per run). */
uint hiResDefaultsWarningCount();
/** Tests: use @p rules instead of any file (nullptr: back to reading the file). */
void hiResOverrideDefaults(const HiResDefaultRules *rules);
/** Drops the cached table: the next hiResActiveDefaults() reads the file again. */
void hiResForgetDefaults();

} // End of namespace Graphics

#endif
