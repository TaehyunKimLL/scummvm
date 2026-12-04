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

#ifndef BACKENDS_PLATFORM_DOS_SAVEFILE_H
#define BACKENDS_PLATFORM_DOS_SAVEFILE_H

#include "backends/platform/dos/dos-savenames.h"
#include "backends/saves/default/default-saves.h"
#include "common/fs.h"
#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/savefile.h"
#include "common/stream.h"
#include "common/system.h"

namespace DOS {

/**
 * A save written by the main thread holds it for as long as it takes to
 * serialize and write, and SDL3's audio thread (the Sound Blaster driver's
 * refill) runs only when the main thread yields: the driver's ring holds
 * about 465 ms, a 100 KB save on a Pentium 75 is 600-800 ms of work, and the
 * ring ran dry at every autosave. This stream yields (delayMillis(0) runs
 * the other threads once) whenever kYieldMs have passed since the last
 * yield. Everything else is forwarded unchanged.
 */
class YieldingWriteStream : public Common::SeekableWriteStream {
public:
	// A yield refills one 93 ms chunk, so one per 30 ms of work outpaces the
	// ring's drain; each costs a mixer pass.
	enum { kYieldMs = 30 };

	YieldingWriteStream(Common::WriteStream *w) : _wrapped(w),
		_seekable(dynamic_cast<Common::SeekableWriteStream *>(w)), _last(g_system->getMillis()) {}
	~YieldingWriteStream() override { delete _wrapped; }

	bool err() const override { return _wrapped->err(); }
	void clearErr() override { _wrapped->clearErr(); }
	bool flush() override { return _wrapped->flush(); }
	void finalize() override { _wrapped->finalize(); }
	int64 pos() const override { return _wrapped->pos(); }

	bool seek(int64 offset, int whence) override {
		if (_seekable)
			return _seekable->seek(offset, whence);
		warning("Seeking isn't supported for compressed save files");
		return false;
	}

	int64 size() const override {
		if (_seekable)
			return _seekable->size();
		warning("Size isn't supported for compressed save files");
		return -1;
	}

	uint32 write(const void *dataPtr, uint32 dataSize) override {
		const uint32 n = _wrapped->write(dataPtr, dataSize);
		maybeYield();
		return n;
	}

	void maybeYield() {
		const uint32 now = g_system->getMillis();
		if (now - _last >= kYieldMs) {
			g_system->delayMillis(0);
			_last = g_system->getMillis();
		}
	}

private:
	Common::WriteStream *_wrapped;
	Common::SeekableWriteStream *_seekable;
	uint32 _last;
};

/**
 * Saves on an 8.3 disk. The default manager keeps its cache under the names the directory lists and finds a file only by
 * exactly such a name, while an engine asks by the name it made from the target (kq1-rgb565.001). Every single-file
 * operation goes to the default manager under the name DOS gives it (dosPattern(): a long base becomes 4 characters and a
 * hash, see dos-savenames.h), so targets never share a file.
 *
 * SAVEIDX.TXT in the save folder ("dosname<TAB>enginename" lines; a plain short save is entered as dosname<TAB>dosname) is
 * the one place that remembers who a DOS file belongs to: a wildcard listing needs the engine names (SCI's file search,
 * the QFG1 -> QFG2 import), and two names that hash onto one file must not touch each other's save. The rules rest on
 * evidence only:
 *   - an operation is refused when the index has an entry for that DOS name naming a DIFFERENT engine name AND that
 *     owner's file exists (positive evidence of another owner);
 *   - everything else is allowed: a file with no entry came from outside (copied in) or lost its index write, and any name
 *     that maps to it may use it; the next save by a name enters it in the index (the owner heals it, a different name takes
 *     it over). Residual risk: a file with no entry (copied in, or its entry lost to a deleted/cut/torn index or a lost rewrite) can
 *     be overwritten, removed or moved by any name that maps to it (a long name onto a plain save, a plain name onto a long
 *     one, the colliding pair, long-extension siblings); an indexed save is never lost to a different name;
 *   - an entry whose file is gone is stale and is replaced by the next save of that DOS name;
 *   - one index write per change (the entry and the rest of the index together), and entries are validated on reading
 *     (dosPattern(engine) must be the DOS name): a torn or corrupt line is dropped, a missing index is just empty, and old
 *     indexes with a "#end" line still read.
 * The index is written in place on DOS (no rename over an existing file on 8.3 FAT) and atomically where the host has it.
 */
class SaveFileManager : public DefaultSaveFileManager {
public:
	SaveFileManager(const Common::Path &dir) : DefaultSaveFileManager(dir), _indexLoaded(false) {}

	Common::OutSaveFile *openForSaving(const Common::String &filename, bool compress = true) override {
		// The lookups and the file's creation (FAT: ~30 ms on a P75) are
		// work of their own: yield on either side of them.
		g_system->delayMillis(0);
		const Common::String dos = dosPattern(filename);
		// A hash collision (or a plain 8.3 save of a short target on that name): not this name's file, refuse instead of
		// overwriting it (positive evidence only, see ownedByAnother()).
		if (ownedByAnother(dos, filename)) {
			warning("DOS: save name %s would overwrite another target's save (same DOS name %s): not saved", filename.c_str(),
			        dos.c_str());
			return nullptr;
		}
		Common::OutSaveFile *const sf = DefaultSaveFileManager::openForSaving(dos, compress);
		g_system->delayMillis(0);
		if (!sf)
			return nullptr;
		noteMapping(dos, filename);
		return new Common::OutSaveFile(new YieldingWriteStream(sf));
	}

	Common::InSaveFile *openForLoading(const Common::String &filename) override {
		const Common::String dos = dosPattern(filename);
		if (ownedByAnother(dos, filename))
			return nullptr;
		return DefaultSaveFileManager::openForLoading(dos);
	}

	Common::InSaveFile *openRawFile(const Common::String &filename) override {
		const Common::String dos = dosPattern(filename);
		if (ownedByAnother(dos, filename))
			return nullptr;
		return DefaultSaveFileManager::openRawFile(dos);
	}

	bool removeSavefile(const Common::String &filename) override {
		const Common::String dos = dosPattern(filename);
		if (ownedByAnother(dos, filename))
			return false;
		const bool ok = DefaultSaveFileManager::removeSavefile(dos);
		if (ok)
			forgetMapping(dos);
		return ok;
	}

	bool exists(const Common::String &filename) override {
		const Common::String dos = dosPattern(filename);
		if (ownedByAnother(dos, filename))
			return false;
		return DefaultSaveFileManager::exists(dos);
	}

	// Two engine names that DOS keeps as one file must never be copied or renamed onto each other: the copy would
	// truncate the file it reads, and the rename would then remove it. The same name (any case) is a no-op that
	// succeeds when the save exists; names that merely collide are refused.
	bool renameSavefile(const Common::String &oldName, const Common::String &newName, bool compress = true) override {
		if (oldName.equalsIgnoreCase(newName))
			return exists(oldName);
		if (dosPattern(oldName).equalsIgnoreCase(dosPattern(newName)))
			return false;
		if (ownedByAnother(dosPattern(oldName), oldName) || ownedByAnother(dosPattern(newName), newName))
			return false;
		return DefaultSaveFileManager::renameSavefile(oldName, newName, compress);
	}

	bool copySavefile(const Common::String &oldName, const Common::String &newName, bool compress = true) override {
		if (oldName.equalsIgnoreCase(newName))
			return exists(oldName);
		if (dosPattern(oldName).equalsIgnoreCase(dosPattern(newName)))
			return false;
		if (ownedByAnother(dosPattern(oldName), oldName) || ownedByAnother(dosPattern(newName), newName))
			return false;
		return DefaultSaveFileManager::copySavefile(oldName, newName, compress);
	}

	Common::StringArray listSavefiles(const Common::String &pattern) override {
		loadIndex();
		Common::StringArray out;
		// Every save by its engine name where the index knows it, else as the directory lists it, matched against the
		// pattern as the engine wrote it.
		const Common::StringArray all = DefaultSaveFileManager::listSavefiles("*");
		for (uint i = 0; i < all.size(); ++i) {
			if (all[i].equalsIgnoreCase(indexName()))
				continue;
			Common::String engine = all[i];
			IndexMap::const_iterator it = _index.find(all[i]);
			if (it != _index.end() && dosPattern(it->_value).equalsIgnoreCase(all[i]))
				engine = it->_value;
			if (engine.matchString(pattern, true))
				pushUnique(out, engine);
		}
		// A save whose index entry is lost is still found by a pattern with a concrete long base, as before.
		const Common::String dos = dosPattern(pattern);
		if (dos != pattern) {
			const Common::StringArray byName = DefaultSaveFileManager::listSavefiles(dos);
			for (uint i = 0; i < byName.size(); ++i)
				if (!byName[i].equalsIgnoreCase(indexName()) && !indexMapsValidly(byName[i]))	// those are listed above
					pushUnique(out, engineName(pattern, byName[i]));
		}
		return out;
	}

private:
	typedef Common::HashMap<Common::String, Common::String, Common::IgnoreCase_Hash, Common::IgnoreCase_EqualTo> IndexMap;
	static const char *indexName() { return "saveidx.txt"; }

	// Whether the index gives @p dos an engine name whose DOS name it really is.
	bool indexMapsValidly(const Common::String &dos) const {
		IndexMap::const_iterator it = _index.find(dos);
		return it != _index.end() && dosPattern(it->_value).equalsIgnoreCase(dos);
	}

	static void pushUnique(Common::StringArray &a, const Common::String &s) {
		for (uint i = 0; i < a.size(); ++i)
			if (a[i].equalsIgnoreCase(s))
				return;
		a.push_back(s);
	}

	// Positive evidence that the file of DOS name @p dos belongs to an engine name other than @p engine: the index names a
	// different (valid) owner and that owner's file exists. Without it the name may use the file (see the class comment).
	bool ownedByAnother(const Common::String &dos, const Common::String &engine) {
		loadIndex();
		if (dos.equalsIgnoreCase(indexName()))
			return false;
		IndexMap::const_iterator it = _index.find(dos);
		if (it == _index.end() || !dosPattern(it->_value).equalsIgnoreCase(dos))
			return false;
		return !it->_value.equalsIgnoreCase(engine) && DefaultSaveFileManager::exists(dos);
	}

	void loadIndex() {
		// The save path changes between games (per-game savepath, the options dialog) while this one manager lives on: the index
		// belongs to the folder it was read from, and is read again for another (else a save in the new folder would write the
		// old folder's entries into its SAVEIDX.TXT).
		const Common::Path here = getSavePath();
		if (_indexLoaded && here == _indexDir)
			return;
		_indexLoaded = true;
		_indexDir = here;
		_index.clear();
		Common::InSaveFile *in = DefaultSaveFileManager::openRawFile(indexName());
		if (!in)
			return;
		// The writer ends every line with '\n': a file that does not end with one was cut (a power loss during the rewrite) and
		// its last line is dropped, whatever it looks like (a cut inside a long extension still names a valid owner).
		Common::String text;
		const int64 size = in->size();
		if (size > 0 && size < 1024 * 1024) {
			Common::Array<char> buf((uint)size + 1);
			const uint32 got = in->read(buf.data(), (uint32)size);
			buf[got] = 0;
			text = Common::String(buf.data(), got);
		}
		const size_t end = text.findLastOf('\n');
		text = end == Common::String::npos ? Common::String() : Common::String(text.c_str(), end + 1);
		for (size_t pos = 0; pos < text.size();) {
			size_t nl = pos;
			while (text[nl] != '\n')
				++nl;
			Common::String line(text.c_str() + pos, nl - pos);
			pos = nl + 1;
			// A CRLF index (DOS EDIT, a text-mode copy): the '\r' is no part of the name (dosPattern would cut a 3-character
			// extension past it and validate a wrong owner).
			while (!line.empty() && (line[line.size() - 1] == '\r'))
				line.deleteLastChar();
			if (line.empty() || line[0] == '#')
				continue;	// "#end" of older indexes
			const size_t tab = line.findFirstOf('\t');
			if (tab == Common::String::npos || tab == 0 || tab + 1 >= line.size())
				continue;	// a corrupt line is dropped
			const Common::String dos(line.c_str(), tab), engine(line.c_str() + tab + 1);
			bool clean = true;	// no control character in a name
			for (uint k = 0; clean && k < line.size(); ++k)
				clean = (byte)line[k] >= 0x20 || line[k] == '\t';
			if (clean && dosPattern(engine).equalsIgnoreCase(dos))
				_index[dos] = engine;
		}
		delete in;
	}

	void saveIndex() {
		const Common::Path path = getSavePath().appendComponent(indexName());
		Common::WriteStream *w = Common::FSNode(path).createWriteStream(true);
		if (!w)
			return;
		Common::String text;
		for (IndexMap::const_iterator it = _index.begin(); it != _index.end(); ++it)
			text += it->_key + "\t" + it->_value + "\n";
		w->writeString(text);
		w->finalize();
		delete w;
		updateSavefilesList(_noLocked);	// the folder changed under the default manager's cache
	}

	// Enter (or replace: a stale entry, an unknown file adopted) the owner of DOS file @p dos; one index write.
	void noteMapping(const Common::String &dos, const Common::String &engine) {
		if (dos.equalsIgnoreCase(indexName()))
			return;
		loadIndex();
		IndexMap::const_iterator it = _index.find(dos);
		if (it != _index.end() && it->_value == engine)
			return;
		_index[dos] = engine;
		saveIndex();
	}

	void forgetMapping(const Common::String &dos) {
		loadIndex();
		IndexMap::iterator it = _index.find(dos);
		if (it == _index.end())
			return;
		_index.erase(it);
		saveIndex();
	}

	IndexMap _index;
	bool _indexLoaded;
	Common::Path _indexDir;
	Common::StringArray _noLocked;
};

} // End of namespace DOS

#endif
