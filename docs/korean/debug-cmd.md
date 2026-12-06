# debug_cmd: a small command channel for scripted native runs

**Status of the old debug socket:** the DESIGN's "debug socket" (`gui/debugsocket*`, 1,843 lines, plus about 1,700 lines of SCI and SCUMM extensions, branch `jamo`,
`git log -S debugsocket` in `~/work/scummvm-korean`) is **not in `ko-2026.4`** (`git ls-files | grep -i debugsocket` is empty; `backends/platform/dos/dos.cpp` still has an
`#ifdef USE_DEBUG_SOCKET` include of `gui/debugsocket-dosuart.h` that nothing defines; `ko/07-debugsocket` was never merged). Porting it is 3,500 lines. This is the cheap
version: about 300 lines, built only with `configure --enable-debug-cmd` (`USE_DEBUG_CMD`, POSIX hosts), off by default.

## Use

`scummvm ... debug_cmd=/path/fifo` (a setting; a FIFO is created if missing, opened non-blocking when the first event poll runs). One command per line written to the FIFO
(`echo "key return" > /path/fifo`); each is run in the engine's thread inside `DefaultEventManager::pollEvent`, and one reply line is appended to `/path/fifo.out`.
Events are injected into the event queue, so the engines see them exactly as from a keyboard or mouse. **Mouse coordinates are backend screen coordinates**
(640x400 for the hi-res SCI/SCUMM screens), not the game's 320x200.

| Command | Effect |
|---|---|
| `key NAME` | press and release; NAME is `a-z 0-9 return escape tab space backspace up down left right home end pageup pagedown f1..f12`, with `ctrl+ alt+ shift+` prefixes |
| `text STRING` | each ASCII character as a key press (goes through the engine's Hangul composer when it is on) |
| `ime STRING` | each UTF-8 character as an OS input method delivers a syllable (`KEYCODE_INVALID`, `ascii` = code point): Korean input without the composer |
| `click X Y [r\|m]`, `move X Y` | mouse move, button press and release |
| `custom N` | `EVENT_CUSTOM_ENGINE_ACTION_START` N; SCI: `1` = Han/Yeong, the composer on/off (`kSciActionHangulToggle`) |
| `save N [DESC]`, `load N` | `Engine::saveGameState` / `loadGameState`, after `canSaveGameStateCurrently` / `canLoadGameStateCurrently`; refused answers `refused: the engine cannot save now` |
| `shot PATH` | the backend screen (with the hi-res text) as a PNG; when the GUI overlay is up (a game's ScummVM save/load dialog, the GMM) the overlay is written instead (transparent parts black), reply `ok overlay` |
| `state` | engine id, target, paused, screen size and bpp, mouse |
| `debugger` | attach the engine's debugger (with `--enable-text-console` it then reads its commands from stdin; any error entering it blocks the game on stdin) |
| `echo TEXT` | replies TEXT: a marker for scripts |

Driver: `docs/korean/plans/native-verify/ddrive.sh GAME TAG SCRIPT` (lines `sleep N` and commands).
Tests: `test/backends/debug_cmd.h` (key names, down/up events, IME syllables, the input commands; the engine commands need an engine and were run by hand).
Limits: no engine state beyond `state` (the old socket's `room`, `said`, `parse` are not here), SCI0 games refuse `save` (their `canSaveFromGMM` is false): use the game's own menu (`key escape`, `key right`, `key return` = 저장) which opens **ScummVM's own save/restore dialog on the overlay**; operate it with `click` (overlay pixels = backend pixels), `text`/`ime` and `key return`.
A FIFO write blocks when the engine is gone: a script must not keep writing after a crash.

## Ordering, limits, safety (review fixes)

- **`ok` means queued, not handled.** A line runs only when every event of the earlier lines was taken by the engine, so `text abc` then `shot` in one write shoots after the text;
  `sync` replies when that point is reached and `wait N` skips N polls (N 0..100000; use it to let a frame draw).
- **Injected keys are engine events, not keymapper input:** F5, Ctrl+F5, Alt+S and the other keymapper shortcuts do not fire (that is why an injected F5 did nothing); use the game's menu.
- **Lookup:** the setting `debug_cmd` is looked up again every 64 polls until it is found (a game's own section is only visible once the game starts); a refused open warns once.
- **Safety:** the FIFO must be a FIFO (`fstat`, no symlink, `mkfifo` errors reported); `<fifo>.out` is opened append, no-follow, and stops after 4 MB with one `log full` reply;
  NUL bytes in the input become spaces; a line over 64 KB is dropped with an `error:` reply; numeric arguments are checked (`click`/`move` -32768..32767, `custom` 0..65535, slots 0..999) and answer `error:` on junk.
- **Build:** `--enable-debug-cmd` is refused on DOS, Windows (mingw) and other non-POSIX hosts, prints a warning that it is for tests only, writes `USE_DEBUG_CMD = 1` to `config.mk`
  (the test list adds `test/backends/debug_cmd.h` and its object only then); the channel warns once at runtime when it opens.
