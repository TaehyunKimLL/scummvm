# P9: the hi-res text defaults file

Branch `ko/defaults-file` (worktree `~/work/scummvm-2026.4-korean-df`), from `ko-2026.4` at `a9b9b3b409c`. Owner decision
2026-12-05: "기본값 파일 만든다" (make a defaults file): the defaults of the hi-res text settings come from a file keyed by
platform, engine and optionally game, instead of values hard-coded in the backends (DOS `render_target=clut8`,
`hires_text_whole_kb=64`) or written per game into pack INIs by the harness builders. This document was written before the
code; section 6 on records what was built and measured.

## 1. What exists (ko-2026.4)

- `hires_options.{h,cpp}`: `HiResDefaultRule{platform, engine, game, key, value}`, built-in rows
  `{dos, -, -, render_target, clut8}`, `{dos, -, -, hires_text_whole_kb, 64}` and (owner 2026-12-08) `{dos, scumm, loomtwn, render_target, rgb555}`, the pure `hiResLookupDefault()` (game > engine > platform, a later row wins a tie, an
  empty field matches any), `hiResRegisterPlatformDefaults("dos")` registering the platform rows as ConfMan defaults from
  `OSystem_DOS::initBackend()`. `dos.cpp` also registers `hires_text_whole_kb=64` itself.
- Readers: the engines' `readHiResOptions()` (SCI `graphics/hirestext.cpp`, SCUMM `hires_text.cpp`, AGI `hirestext.cpp`),
  called after the game domain is active; the DOS screen-format cap `DOS::renderTargetCapFromConf()` (`dos-modes.h`), called
  by `DosGraphicsManager::getSupportedFormats()` when the engine asks, before its `initGraphics()` (after the game domain is
  active too). Nothing else reads the keys.
- ConfMan order (`common/config-manager.cpp:500-510`): transient > session > active game domain > application domain >
  registered default. PLAY copies a pack INI's `[scummvm]` into RUN.INI's application domain (`play-merge.h`), so a pack value
  beats any default.

## 2. The file

`dists/engine-data/hires_text/defaults.ini`, opened as `data:hires_text/defaults.ini` like the engine's fallback map: the
extrapaths (command line, game, application), then `DATA_PATH`, then SearchMan (`HiResDiskFiles::locate`). Installed by
`install-data` (`DIST_FILES_HIRES_TEXT`), staged for DOS by `build-dos.sh stage` (the whole `hires_text` folder) as
`DATA\HIRES_TE\DEFAULTS.INI`.

User override: the setting `hires_text_defaults=<file>` (command line, game section, `[scummvm]`) names another file that is
read **instead of** the shipped one: `data:NAME`, an absolute path, or a path relative to the game folder. An empty value
reads no file (the built-in table). A file of the same name earlier in an extrapath also shadows the shipped one.

Grammar (UTF-8 or ASCII; a UTF-8 BOM, CR LF and upper case are accepted):

```
; a comment line (';' or '#' first; also after a blank inside a line, as in the maps)
[dos]                 ; platform dos, any engine, any game
[dos:sci]             ; platform dos, engine sci
[dos:sci:kq1]         ; ... and game kq1 (the game id or the target name)
[*:scumm]             ; any platform, engine scumm ('*' or an empty field = any)
[*:*:lb2ko]           ; one target on every platform
render_target = clut8 ; key = value
```

- Section: one to three fields `platform[:engine[:game]]`, each trimmed and compared ignoring case. The game field matches the
  game id (`gameid`, e.g. `kq1sci`) or the target name (the ConfMan domain, e.g. `kq1ko`). Because of the second, a row without
  an engine field (`[*:*:kq1sci]`) also hits an unrelated target named `kq1sci` of another engine: give game rows their engine
  (`[dos:sci:kq1sci]`), as the shipped file's comments say. More than three fields, a field
  with a blank, `[` or `]` inside, or a missing `]` is a bad section: a warning, and its lines are skipped up to the next
  section.
- Platform ids (what `hiResPlatform()` says): `dos` (set by the DOS backend), else from the compiler: `windows`, `macos`,
  `ios`, `android`, `linux`, `unix` (another Unix), `other`. An unknown platform id warns (a typo like `[dso]`) and its rows
  are kept; they match nothing.
- Keys: `render_target`, `hires_text`, `hires_text_font`, `hires_text_map`, `hires_text_scale`, `hires_text_blend`,
  `hires_text_whole_kb`, `hires_text_log`, `hangul_break`: the keys `parseHiResOptions()` reads. Any other key warns and is
  dropped; a value those keys do not accept warns (the same check as a setting) and is dropped; a line without `=` or a key
  before the first section warns.
- Every warning names `file:line`, and a warning is given once per run (a game started again from the launcher does not repeat
  it).

Merge: every row of the file is a `{platform, engine, game, key, value}` row of the lookup that already exists, in file order:
for a key the matching row with the most specific scope wins (game 4 + engine 2 + platform 1), a later row wins a tie.

FM-TOWNS Loom (owner 2026-12-08): the per-game default `render_target=rgb555` of the Towns Loom pack lives here, as
`[dos:scumm:loomtwn]` (target name; the game id `loom` would also hit the DOS VGA Loom). The rule matcher compares only the
platform of this machine, the engine and a game id or target name, never the game's own platform (`fmtowns`), so a rule for
every Towns game is not possible; a Towns pack for another game adds its own target row (or gives the key in its INI). The
DOS backend reads it before `initGraphics()` through `hiResSetting()` (`DosGraphicsManager::getSupportedFormats()`), with
the game domain active, so a row keyed on the target name takes effect.

Fallbacks (never abort):

- no file found, or it cannot be read: the built-in table (the same rows as the shipped file) and a warning
  `hi-res text defaults: data:hires_text/defaults.ini not found; using the built-in defaults`;
- an invalid file (a NUL byte, larger than 64 KB, or lines that are all bad: at least one bad line and no good row): the
  built-in table and a warning;
- a file with some bad lines: its good rows, a warning per bad line;
- an empty file (or comments only): no defaults at all, as written (documented; the shipped file is never empty).

## 3. Precedence

```
transient (--set, command line) > game section > application [scummvm] (also PLAY's RUN.INI copy of a pack INI)
  > the defaults file (its most specific row) > a ConfMan registered default > the key's own default (HiResOptions())
```

So an explicit setting anywhere beats the file, as the registered default did. The file replaces the DOS registered defaults:
`dos.cpp` registers neither `render_target` nor `hires_text_whole_kb` any more.

## 4. Where the rows are applied (the seam)

The rows are not pushed into ConfMan; both readers ask the same function:

- `hiResSetting(key, value)` (new, `hires_options.cpp`): an explicit ConfMan value (`hasKey`), else the defaults table looked up
  for `(hiResPlatform(), ConfMan engineid, ConfMan gameid, active domain name)`, else a registered default.
- `readHiResOptions()` reads every key through it; `DOS::renderTargetCapFromConf()` reads `render_target` through it.
  `explicit` there is still `ConfMan.hasKey("render_target")`, so a file row is a default: it does not cancel SCI's
  `rgb_rendering`/`palette_mods` (decision 19), an explicit `render_target` does.
- The table (`hiResActiveDefaults()`) is loaded at the first call and loaded again when the active domain, the
  `hires_text_defaults` value, the game folder (`path`, where a relative override is read) or `extrapath` changed since, and after `hiResForgetDefaults()`, which `base/main.cpp runGame()`
  calls for every game started (one line, review fix 2026-12-05): without it, target A, back to the launcher, the file edited,
  A again kept the old table, because the launcher reads nothing and the state key was the same. So the file is read once
  per game start, and `getSupportedFormats()` and the engine see the same table during a game.
- SCI and AGI decide their text mode before `readHiResOptions()` from `hires_text`; they read it through
  `hiResTextEnabled()` (`hiResSetting()` too), so a file row `hires_text=false` turns the mode off there as well.

Why not register the resolved rows as ConfMan defaults at game launch (`base/main.cpp runGame` next to
`registerDefaultSettings`): ConfMan has no `unregisterDefault`, so the rows of one game would stay registered for the next
game started from the launcher (or need a reset path in upstream code). A lookup keyed by the active domain has no such state,
needs only the one forget call in `base/main.cpp`, nothing in `common/`, and is the same code on every platform (Linux,
Windows, DOS). The DOS backend only names its platform at init
(`hiResSetPlatform("dos")`, replacing `hiResRegisterPlatformDefaults`).

## 5. Shipped file and harness

The shipped file reproduces today exactly: `[dos] render_target=clut8`, `hires_text_whole_kb=64`, nothing else; commented
examples (a per-game memory-tight override, the opt-in RGB line). Non-DOS platforms get the same file; no row matches them,
so they keep `auto` and 256.

Harness and packs: the builders write `render_target` only as user presets (`PLAY --8bit` -> `render_target=clut8` in a
game's own INI section, the U/L presets) and no `hires_text_whole_kb`; those are choices, not defaults, and stay where they
are. Packs keep working unchanged: a pack INI value still beats the file. Nothing moves in this round.

## 6. Tests (planned before the code)

Host (`test/graphics/hires_text_hires_defaults.h`, `test/backends/dos_modes.h`): the parser (every section form, comments,
BOM, CRLF, case, unknown keys, bad values, bad lines with `file:line`, empty file, all-bad file, NUL, size limit), merge and
specificity with `*` and target names, the ConfMan path (file row vs transient vs game domain vs application domain vs
registered default), missing/invalid file fallback through the real loader, the shipped file equal to the built-in table, and
the DOS cap through the same resolution. Mutation checks; ASan+UBSan.

DOS on QEMU (full package of P7 round 18): no setting -> CLUT8 for KQ1, MI2, LSL1 AGI (dpmi_free within 20 KB of 4848,
2836, 7884); a game row in the file (`[dos:sci:kq1sci]`/target row `render_target=rgb565`) switches only that game, and an
INI/`--set` value still beats it; a broken file falls back with a warning. Native Linux: KQ1/MI1 unchanged with the shipped
file; `[*:sci] hires_text_font=bitmap` changes SCI.

## 7. What was built

- `graphics/hires_text/hires_defaults.{h,cpp}` (new): `hiResParseDefaults()` (pure, host-tested), `hiResLoadDefaults()` (through
  `HiResFiles`, built-in fallback), `hiResActiveDefaults()` (the cached table for ConfMan's state; warnings through `warning()`,
  each once per run), `hiResOverrideDefaults()` (tests), `hiResForgetDefaults()`.
- `hires_options.{h,cpp}`: `HiResDefaultRule` holds `Common::String`s (`HiResDefaultRules` = an array); `hiResBuiltinDefaults()`
  has the two DOS rows; `hiResLookupDefault()` takes the target name too; `hiResSetting()`; `hiResPlatform()` /
  `hiResSetPlatform()`; `hiResRegisterPlatformDefaults()` is gone. `readHiResOptions()` reads through `hiResSetting()`.
- DOS: `initBackend()` calls `hiResSetPlatform("dos")` and registers neither key; `renderTargetCapFromConf()` reads
  `render_target` through `hiResSetting()` (and reads nothing in the launcher).
- `dists/engine-data/hires_text/defaults.ini` (shipped; `DIST_FILES_HIRES_TEXT`), staged as `DATA\HIRES_TE\DEFAULTS.INI`.
- Tests: `test/graphics/hires_text_hires_defaults.h` (10 tests, fixtures `test/graphics/hires_defaults/*.ini`),
  `hires_text_hires_options.h` and `test/backends/dos_modes.h` moved to the new API (+2 DOS cap tests: a game row of the file
  reaches the cap and the engine alike; another platform reads no row).

## 8. Results (2026-12-05)

Host (`--disable-all-engines --enable-engine=sci,scumm,agi --enable-debug --disable-optimizations`): 1216 tests OK (1204
before). ASan+UBSan (`--enable-asan --enable-ubsan`, `-fno-sanitize=vptr`): 1216 OK, no report. Mutations (15, each run
against the three suites): every one killed: scope fields not cleared between sections, the game field ignoring the target
name, a file row read before an explicit setting, a registered default before the file, an invalid file not replaced by the
built-in rows, no BOM skip, the cache ignoring `hires_text_defaults`, the DOS cap reading ConfMan only, the built-in table
without `hires_text_whole_kb`, no value check, no inline comment, an all-bad file accepted, no NUL check, platform weighing
like engine in the rank, unknown keys accepted. The first parser had the first of these bugs (a `[dos]` after
`[dos:sci:kq1]` kept `sci`/`kq1`); the grammar test found it.

DOS executables (stripped, the stage of `build-dos.sh`; base = `ko-2026.4` `a9b9b3b409c` built the same way):

| EXE | base | this branch | growth |
|---|---|---|---|
| SCI.EXE | 5,456,384 | 5,471,232 | +14,848 |
| SCUMM.EXE | 5,898,752 | 5,913,088 | +14,336 |
| AGI.EXE | 4,222,464 | 4,235,776 | +13,312 |

(`hires_defaults.o`: 10.4 KB of text; `hires_options.o` +1.3 KB.)

QEMU, full package (round 18: stage + the 147 DATA files of `~/work/tmp/v3run-dos/stage/DATA`; packs
`~/work/tmp/maps-v3-run/<game>/v3.pack`; `-cpu pentium2`, 64 MB). First-frame `dpmi_free` KB:

| Run | stage | mode | dpmi_free | base | round 18 |
|---|---|---|---|---|---|
| KQ1, no setting | shipped file | 640x400 CLUT8 | 4840 | 4848 | 4848 |
| MI2, no setting | shipped file | 640x400 CLUT8 (`render target clut8`) | 2828 | 2840 | 2836 |
| LSL1 AGI, no setting | shipped file | 320x200 CLUT8 at start | 7864 | 7888 | 7884 |
| KQ1 | file + `[dos:sci:kq1sci] render_target=rgb565` | 640x480 RGB565 (line repeat) | 3724 | | |
| KQ1 `--set=render_target=clut8` | same file | 640x400 CLUT8 (explicit wins) | 4832 | | |
| MI2 | same file | 640x400 CLUT8 (only KQ1 switched) | 2828 | | |
| LSL1 AGI | same file | CLUT8 | 7860 | | |
| KQ1 | a broken file (every line bad) | 640x400 CLUT8 | 4840 | | |

The cost of the file: 8-24 KB of `dpmi_free` against the base build (the code above, the table and the read): KQ1 and MI2 are
within 20 KB of round 18; LSL1 AGI is 20 KB below round 18 with the shipped file (7864 vs 7884) and 24 KB below it with the
game-row file (7860). The broken file
logs one warning per bad line with `data:hires_text/defaults.ini:LINE:`, then `... is not valid; using the built-in defaults`,
and the game runs on the built-in rows. A KQ1 dialogue glyph box has 2 colours with the shipped file, the `--set` run and the
broken file, 4 with the game row (AA). Screenshots: `~/work/tmp/ko-screenshots/defaults-dos-*.png`.

Native Linux (Xvfb, `--datadir` = the tree's `dists/engine-data`, so the shipped file is found as `DATA_PATH/hires_text/
defaults.ini`; base = `a9b9b3b409c` built the same way): KQ1 title menu and first dialogue box pixel-identical to the base
(RGB565 AA, `Hi-res text: screen format RGB565@2 for render target rgb565`); MI1 `render target rgb565` and frame 1 identical.
With `hires_text_defaults=` a file adding `[*:sci] hires_text_font=bitmap`: KQ1 switches to the bitmap map (CLUT8, its
`[render] target`), MI1 is unchanged (frame 3 identical to the shipped-file run). No defaults warning in any native log.
Screenshots: `~/work/tmp/ko-screenshots/defaults-native-*.png`.

## 9. Review fixes (2026-12-05)

Opus review (approve with changes, all low):

1. Stale table on a second start of the same target: `base/main.cpp runGame()` now calls `hiResForgetDefaults()` (section 4).
   Test `test_forgetReadsAnEditedFile` writes the file, starts "A", returns to the launcher, rewrites it and shows the cached
   value without and the new value with the forget call. The runGame line itself is compiled (native, DOS) but not exercised
   by a test or a run.
2. Tests for six surviving mutants: the cache key without the active domain or without `extrapath`
   (`test_activeDefaultsFollowTheDomainAndItsPath`, `test_activeDefaultsFollowExtrapath`, fixtures
   `test/graphics/hires_defaults/e1|e2/hires_text/defaults.ini`), the game folder not passed to the loader (a relative
   `hires_text_defaults` through the real ConfMan `path`), game weight 3 (a game row without engine against a later
   `[dos:sci]` row), a bad section not counted (a file of `[dos:sci` alone is invalid), warnings not de-duplicated
   (`hiResDefaultsWarningCount()`, `test_warningsOncePerRun`).
3. `hires_text` for SCI's and AGI's text-mode decision goes through `hiResTextEnabled()` (`hiResSetting()`); SCUMM had no
   reader of its own. `test_hiresTextEnabledReadsTheFile`.
4. The target-name match of the game field is documented with the advice to give game rows their engine (shipped file,
   section 2, `hires-map-v3.md`).
5. `hiResPlatformTargetDefault()` removed (tests use the lookup on the built-in rows); section 8's memory sentence corrected.

Host: 1221 tests OK; ASan+UBSan 1221 OK, no report. Mutations: 22 (the 15 above plus the six of point 2 and
`hiResTextEnabled()` reading ConfMan only), every one killed.

Codex review (approve with changes, one P2): the cache key now holds the game folder (`path`) too, where a relative
`hires_text_defaults` is read; `test_activeDefaultsFollowTheDomainAndItsPath` changes only `path` of one domain, and
`test_activeDefaultsFollowTheDomainsExtrapath` keeps the active domain in the key needed (a command-line extrapath hides the
domains' own from `ConfMan.get()`, not from the folders searched). Host 1222 OK; ASan+UBSan 1222 OK, no report; mutations 23
(plus "the game folder left out of the key"), every one killed.
