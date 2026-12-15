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

#include "graphics/hires_text/hires_defaults.h"

#include "common/config-manager.h"
#include "common/stream.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "graphics/hires_text/hires_files.h"

namespace Graphics {

const char *const kHiResDefaultsFile = "data:hires_text/defaults.ini";

namespace {

const char *const kKeys[] = { "render_target", "hires_text", "hires_text_font", "hires_text_map", "hires_text_scale",
                              "hires_text_blend", "hires_text_whole_kb", "hires_text_log", "hangul_break", "hires_text_ttf_hinting" };
const char *const kPlatforms[] = { "dos", "windows", "macos", "ios", "android", "linux", "unix", "other" };

// A ';' or '#' after a space or a tab starts a comment (as in the maps).
Common::String stripComment(const Common::String &line) {
	for (uint i = 1; i < line.size(); ++i)
		if ((line[i] == ';' || line[i] == '#') && (line[i - 1] == ' ' || line[i - 1] == '\t'))
			return Common::String(line.c_str(), i);
	return line;
}

// "dos:sci:kq1" -> up to three fields, '*' = any (empty). False for more than three, or a field with a blank or a bracket.
bool parseScope(const Common::String &inner, Common::String fields[3]) {
	for (uint i = 0; i < 3; ++i)
		fields[i].clear();	// [dos] after [dos:sci:kq1] is any engine, any game
	uint n = 0;
	Common::String cur;
	for (uint i = 0; i <= inner.size(); ++i) {
		if (i == inner.size() || inner[i] == ':') {
			if (n == 3)
				return false;
			cur.trim();
			cur.toLowercase();
			for (uint j = 0; j < cur.size(); ++j)
				if (cur[j] == ' ' || cur[j] == '\t' || cur[j] == '[' || cur[j] == ']')
					return false;
			fields[n++] = cur == "*" ? Common::String() : cur;
			cur.clear();
		} else {
			cur += inner[i];
		}
	}
	return true;
}

struct OneKey {
	const char *key;
	const Common::String *value;
};

bool getOneKey(const char *key, Common::String &value, void *ctx) {
	const OneKey &one = *(const OneKey *)ctx;
	if (scumm_stricmp(key, one.key))
		return false;
	value = *one.value;
	return true;
}

Common::String allowedKeys() {
	Common::String s;
	for (uint i = 0; i < ARRAYSIZE(kKeys); ++i)
		s += Common::String(i ? ", " : "") + kKeys[i];
	return s;
}

} // End of anonymous namespace

bool hiResIsDefaultsKey(const Common::String &key) {
	for (uint i = 0; i < ARRAYSIZE(kKeys); ++i)
		if (key.equalsIgnoreCase(kKeys[i]))
			return true;
	return false;
}

bool hiResIsPlatformId(const Common::String &id) {
	for (uint i = 0; i < ARRAYSIZE(kPlatforms); ++i)
		if (id.equalsIgnoreCase(kPlatforms[i]))
			return true;
	return false;
}

bool hiResParseDefaults(const char *data, uint32 size, const Common::String &name, HiResDefaultRules &rows,
                        Common::Array<Common::String> &warnings) {
	rows.clear();
	if (size > kHiResDefaultsMaxSize) {
		warnings.push_back(Common::String::format("%s: larger than %d bytes", name.c_str(), (int)kHiResDefaultsMaxSize));
		return false;
	}
	if (size && memchr(data, 0, size)) {
		warnings.push_back(Common::String::format("%s: not a text file (a NUL byte)", name.c_str()));
		return false;
	}
	uint32 pos = 0;
	if (size >= 3 && (byte)data[0] == 0xEF && (byte)data[1] == 0xBB && (byte)data[2] == 0xBF)
		pos = 3;
	Common::String scope[3];
	bool inSection = false, sectionOk = false;
	Common::String sectionHeader;
	int bad = 0;
	for (int lineNo = 1; pos < size; ++lineNo) {
		uint32 end = pos;
		while (end < size && data[end] != '\n')
			++end;
		Common::String line = stripComment(Common::String(data + pos, end - pos));
		pos = end + 1;
		line.trim();	// also the CR of a CR LF line
		if (line.empty() || line[0] == ';' || line[0] == '#')
			continue;
		if (line[0] == '[') {
			inSection = true;
			sectionHeader = line;
			sectionOk = line.lastChar() == ']' && parseScope(Common::String(line.c_str() + 1, line.size() - 2), scope);
			if (!sectionOk) {
				warnings.push_back(Common::String::format("%s:%d: bad section %s (want [platform], [platform:engine] or "
				                                          "[platform:engine:game]); its lines are skipped",
				                                          name.c_str(), lineNo, line.c_str()));
				++bad;
			} else if (!scope[0].empty() && !hiResIsPlatformId(scope[0])) {
				warnings.push_back(Common::String::format("%s:%d: unknown platform '%s' (dos, windows, macos, ios, android, "
				                                          "linux, unix, other or *); its lines match nothing",
				                                          name.c_str(), lineNo, scope[0].c_str()));
			}
			continue;
		}
		if (!inSection) {
			warnings.push_back(Common::String::format("%s:%d: '%s' before the first section", name.c_str(), lineNo, line.c_str()));
			++bad;
			continue;
		}
		if (!sectionOk)
			continue;
		const size_t eq = line.findFirstOf('=');
		if (eq == Common::String::npos) {
			warnings.push_back(Common::String::format("%s:%d: '%s' is not key = value", name.c_str(), lineNo, line.c_str()));
			++bad;
			continue;
		}
		Common::String key(line.c_str(), eq), value(line.c_str() + eq + 1);
		key.trim();
		key.toLowercase();
		value.trim();
		if (!hiResIsDefaultsKey(key)) {
			warnings.push_back(Common::String::format("%s:%d: unknown key '%s' (allowed: %s)", name.c_str(), lineNo, key.c_str(),
			                                          allowedKeys().c_str()));
			++bad;
			continue;
		}
		// The value check of the setting itself: a value the setting would ignore is left out here.
		OneKey one = { key.c_str(), &value };
		Common::Array<Common::String> valueWarnings;
		parseHiResOptions(getOneKey, &one, valueWarnings);
		if (!valueWarnings.empty()) {
			warnings.push_back(Common::String::format("%s:%d: %s", name.c_str(), lineNo, valueWarnings[0].c_str()));
			++bad;
			continue;
		}
		HiResDefaultRule r;
		r.platform = scope[0];
		r.engine = scope[1];
		r.game = scope[2];
		r.key = key;
		r.value = value;
		r.section = name + " " + sectionHeader;
		rows.push_back(r);
	}
	if (bad && rows.empty()) {
		warnings.push_back(Common::String::format("%s: no valid line", name.c_str()));
		return false;
	}
	return true;
}

bool hiResLoadDefaults(HiResFiles &files, const Common::String &ref, const Common::Path &gameDir, HiResDefaultRules &rows,
                       Common::Array<Common::String> &warnings) {
	rows = hiResBuiltinDefaults();
	if (ref.empty())
		return true;
	const Common::Path path = files.locate(HiResFontMap::resolveFace(ref, gameDir));
	if (path.empty()) {
		warnings.push_back(Common::String::format("hi-res text defaults: %s not found; using the built-in defaults", ref.c_str()));
		return false;
	}
	Common::SeekableReadStream *s = files.open(path);
	const int64 size = s ? s->size() : -1;
	bool ok = false;
	if (size >= 0 && size <= kHiResDefaultsMaxSize) {
		Common::Array<char> buf;
		buf.resize((uint)size + 1);
		if (s->read(buf.data(), (uint32)size) == (uint32)size && !s->err()) {
			HiResDefaultRules parsed;
			if (hiResParseDefaults(buf.data(), (uint32)size, ref, parsed, warnings)) {
				rows = parsed;
				ok = true;
			} else {
				warnings.push_back(Common::String::format("hi-res text defaults: %s is not valid; using the built-in defaults",
				                                          ref.c_str()));
			}
		} else {
			warnings.push_back(Common::String::format("hi-res text defaults: %s cannot be read; using the built-in defaults",
			                                          ref.c_str()));
		}
	} else if (size > kHiResDefaultsMaxSize) {
		warnings.push_back(Common::String::format("hi-res text defaults: %s is larger than %d bytes; using the built-in defaults",
		                                          ref.c_str(), (int)kHiResDefaultsMaxSize));
	} else {
		warnings.push_back(Common::String::format("hi-res text defaults: %s cannot be read; using the built-in defaults",
		                                          ref.c_str()));
	}
	delete s;
	return ok;
}

namespace {

const HiResDefaultRules *g_override = nullptr;
HiResDefaultRules *g_rows = nullptr;
Common::String *g_loadedFor = nullptr;
Common::Array<Common::String> *g_warned = nullptr;
uint g_warningCount = 0;

} // End of anonymous namespace

void hiResOverrideDefaults(const HiResDefaultRules *rules) {
	g_override = rules;
	hiResForgetDefaults();
}

uint hiResDefaultsWarningCount() {
	return g_warningCount;
}

void hiResForgetDefaults() {
	hiResForgetLog();
	delete g_loadedFor;
	g_loadedFor = nullptr;
}

const HiResDefaultRules &hiResActiveDefaults() {
	if (g_override)
		return *g_override;
	const Common::String ref = ConfMan.hasKey("hires_text_defaults") ? ConfMan.get("hires_text_defaults")
	                                                                  : Common::String(kHiResDefaultsFile);
	const Common::Path gameDir = ConfMan.getPath("path");	// a relative hires_text_defaults is in the game folder
	const Common::String state = ConfMan.getActiveDomainName() + '\n' + ref + '\n' + gameDir.toString('/') + '\n' +
	                             ConfMan.get("extrapath") + '\n' +
	                             ConfMan.get("extrapath", Common::ConfigManager::kApplicationDomain);
	if (g_loadedFor && g_rows && *g_loadedFor == state)
		return *g_rows;
	if (!g_rows)
		g_rows = new HiResDefaultRules();
	if (!g_warned)
		g_warned = new Common::Array<Common::String>();
	HiResDiskFiles files;
	Common::Array<Common::String> warnings;
	hiResLoadDefaults(files, ref, gameDir, *g_rows, warnings);
	for (uint i = 0; i < warnings.size(); ++i) {
		bool seen = false;
		for (uint j = 0; j < g_warned->size() && !seen; ++j)
			seen = (*g_warned)[j] == warnings[i];
		if (!seen) {
			g_warned->push_back(warnings[i]);
			warning("%s", warnings[i].c_str());
			++g_warningCount;
		}
	}
	delete g_loadedFor;
	g_loadedFor = new Common::String(state);
	return *g_rows;
}

} // End of namespace Graphics
