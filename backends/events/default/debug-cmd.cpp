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

#include "common/system.h"
#include "common/textconsole.h"
#include "common/file.h"
#include "common/config-manager.h"
#include "common/util.h"
#include "common/events.h"
#include "engines/engine.h"
#include "engines/metaengine.h"
#include "graphics/paletteman.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"
#include "gui/debugger.h"
#include "image/png.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Common {

namespace {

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

DebugCmd::DebugCmd() : _fd(-1), _outFd(-1), _outBytes(0), _waitPolls(0) {
	_permanent = false;
}

DebugCmd::~DebugCmd() {
	if (_fd >= 0)
		close(_fd);
	if (_outFd >= 0)
		close(_outFd);
}

bool DebugCmd::open(const String &path) {
	_path = path;
	_permanent = false;
	_error.clear();
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
	if (mkfifo(path.c_str(), 0600) != 0 && errno != EEXIST) {
		_error = String::format("cannot create the FIFO %s: %s", path.c_str(), strerror(errno));
		_permanent = openErrorIsPermanent(errno);	// a missing parent folder may appear
		return false;
	}
	_fd = ::open(path.c_str(), O_RDONLY | O_NONBLOCK | O_NOFOLLOW);
	if (_fd < 0) {
		const int err = errno;
		_error = String::format("cannot open %s: %s", path.c_str(), strerror(err));
		_permanent = openErrorIsPermanent(err);
		return false;
	}
	struct stat st;
	if (fstat(_fd, &st) != 0) {	// not the file's fault: try again
		_error = String::format("cannot stat %s: %s", path.c_str(), strerror(errno));
		_permanent = false;
		close(_fd);
		_fd = -1;
		return false;
	}
	if (!S_ISFIFO(st.st_mode)) {
		_error = String::format("%s is not a FIFO (symlinks and plain files are refused)", path.c_str());
		_permanent = true;
		close(_fd);
		_fd = -1;
		return false;
	}
	_outFd = ::open((path + ".out").c_str(), O_WRONLY | O_APPEND | O_CREAT | O_NOFOLLOW, 0600);
	if (_outFd < 0) {
		_error = String::format("cannot open %s.out: %s", path.c_str(), strerror(errno));
		_permanent = openErrorIsPermanent(errno);
		close(_fd);
		_fd = -1;
		return false;
	}
	warning("debug_cmd: reading commands from %s (a test channel: events, saves and screen dumps on request; never for a release build)",
	        path.c_str());
	return true;
}

void DebugCmd::reply(const String &line) {
	enum { kMaxOut = 4 * 1024 * 1024 };
	if (_outFd < 0 || _outBytes > (uint)kMaxOut)
		return;
	String s = line + "\n";
	if (_outBytes + s.size() > (uint)kMaxOut)
		s = "log full: no more replies\n";
	if (write(_outFd, s.c_str(), s.size()) > 0)
		_outBytes += s.size();
}

void DebugCmd::poll(Array<Event> &out, bool queueEmpty) {
	if (_fd < 0)
		return;
	char buf[1024];
	ssize_t n;
	// Backpressure: while a backlog of lines waits (the engine takes one line per empty event queue) the FIFO is not read, so a writer
	// sees a full pipe instead of lines being lost.
	while (_lines.pending() < 256 * 1024 && (n = read(_fd, buf, sizeof(buf))) > 0)
		_lines.add(buf, (uint)n);
	if (_waitPolls > 0) {
		--_waitPolls;
		return;
	}
	String line;
	bool tooLong;
	while (queueEmpty && out.empty() && _lines.next(line, tooLong)) {
		if (tooLong) {
			reply(String::format("error: a line over %d bytes was dropped", (int)LineBuffer::kMaxLine));
			continue;
		}
		line.trim();
		if (line.empty())
			continue;
		const String r = run(line, out);
		if (r != "\1sync")
			reply(r);
		else
			reply("ok sync");
		if (!out.empty() || _waitPolls > 0)
			break;	// the events go out first; the next line runs when the engine has taken them
	}
}

String DebugCmd::run(const String &line, Array<Event> &out) {
	uint pos = 0;
	String cmd;
	nextWord(line, pos, cmd);
	String rest(line.c_str() + MIN<uint>(pos, line.size()));
	rest.trim();
	String reply;
	if (runInput(cmd, rest, out, reply))
		return reply;
	if (cmd == "save" || cmd == "load") {
		if (!g_engine)
			return "error no engine";
		uint p = 0;
		String slot;
		nextWord(rest, p, slot);
		String desc(rest.c_str() + MIN<uint>(p, rest.size()));
		desc.trim();
		int n;
		if (!parseIntArg(slot, 0, 999, n))
			return "error: the slot must be an integer 0..999";
		U32String why;
		if (!(cmd == "save" ? g_engine->canSaveGameStateCurrently(&why) : g_engine->canLoadGameStateCurrently(&why)))
			return "refused: the engine cannot " + cmd + " now " + why.encode();
		const Error err = cmd == "save" ? g_engine->saveGameState(n, desc.empty() ? String("debug") : desc, false) : g_engine->loadGameState(n);
		return err.getCode() == kNoError ? String("ok") : String::format("error %d %s", (int)err.getCode(), err.getDesc().c_str());
	}
	if (cmd == "shot") {
		if (g_system->isOverlayVisible()) {
			// The GUI (a game's save dialog, the Global Main Menu) is on the overlay: write that, not the game screen.
			// Its transparent parts come out black; the game screen is not part of it (a "shot" without the dialog follows).
			Graphics::Surface ov;
			ov.create(g_system->getOverlayWidth(), g_system->getOverlayHeight(), g_system->getOverlayFormat());
			g_system->grabOverlay(ov);
			Graphics::Surface *c = ov.convertTo(Graphics::PixelFormat::createFormatRGB24());
			DumpFile f;
			bool ok = f.open(Path(rest.c_str(), '/')) && Image::writePNG(f, *c);
			c->free();
			delete c;
			ov.free();
			return ok ? "ok overlay" : "error cannot write " + rest;
		}
		Graphics::Surface *s = g_system->lockScreen();
		if (!s)
			return "error no screen";
		bool ok = false;
		Graphics::Surface conv;
		byte pal[256 * 3];
		const byte *palp = nullptr;
		if (s->format.isCLUT8()) {
			g_system->getPaletteManager()->grabPalette(pal, 0, 256);
			palp = pal;
		}
		DumpFile f;
		if (f.open(Path(rest.c_str(), '/'))) {
			if (palp)
				ok = Image::writePNG(f, *s, palp);
			else {
				Graphics::Surface *c = s->convertTo(Graphics::PixelFormat::createFormatRGB24());
				ok = Image::writePNG(f, *c);
				c->free();
				delete c;
			}
		}
		g_system->unlockScreen();
		return ok ? "ok" : "error cannot write " + rest;
	}
	if (cmd == "state") {
		String r = String::format("engine %s", g_engine ? g_engine->getMetaEngine() ? g_engine->getMetaEngine()->getName() : "?" : "none");
		if (g_engine)
			r += String::format(" target %s paused %d", ConfMan.getActiveDomainName().c_str(), (int)g_engine->isPaused());
		Graphics::Surface *s = g_system->lockScreen();
		if (s) {
			r += String::format(" screen %dx%d bpp %d", s->w, s->h, (int)s->format.bytesPerPixel * 8);
			g_system->unlockScreen();
		}
		const Point m = g_system->getEventManager()->getMousePos();
		return r + String::format(" mouse %d,%d", m.x, m.y);
	}
	if (cmd == "sync")
		return "\1sync";
	if (cmd == "wait") {
		int n;
		if (!parseIntArg(rest, 0, 100000, n))
			return "error: wait N must be an integer 0..100000";
		_waitPolls = n;
		return "ok";
	}
	if (cmd == "debugger") {
		if (!g_engine || !g_engine->getDebugger())
			return "error no debugger";
		g_engine->getDebugger()->attach();
		return "ok";
	}
	return "error unknown command " + cmd;
}

} // End of namespace Common

#endif // USE_DEBUG_CMD
