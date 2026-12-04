# P7 review fixes

Reports: `reviews/P7-opus.md`, `reviews/P7-agy-{shared,dos,sdl3}.md`. Status words: VERIFIED-HOST (host test/ASan/model),
VERIFIED-EMULATOR (DOSBox-X/Staging run), FIXED-BY-READING-ONLY (hardware: fixed to datasheet semantics, stays on the
UNVERIFIED-ON-HARDWARE list), REJECTED (evidence). ScummVM commits are on `ko/p7-dos`, SDL3 on `dos-p7-1362030`
(patch files `backends/platform/dos/sdl3/0015`, `0016`).

| # | Finding | Status | Commit | Evidence |
|---|---|---|---|---|
| 1 | Opus M1, agy dos 2: 8.3 save collisions, rename/copy data loss | VERIFIED-HOST | c4aa3e11b1a | mapped names are first 4 chars + 4 base-36 digits of the FNV-1a hash of the lower-cased base (`kq1-WXYZ`), distinct per target; copy/rename of equal names no-op true, of colliding names false; multi-dot bases mapped with `_`; wildcard bases left alone. Real `DefaultSaveFileManager` over a folder: 33 random targets (shared prefixes, dots, case) x 3 slots with Hangul bytes, new-session listing/loading isolated, rename/copy cases; injectivity model over 300 targets x 28 slots (the plain cut: 5,208 collisions). Mutation (plain cut) red |
| 2 | agy shared 1: `hires_text_whole_kb` DOS default dead | VERIFIED-HOST | 26045413bb2 | `confManGet` used `hasKey()`; red test (read 256), green with `hasDefault()`; a set value still wins |
| 3 | agy shared 2: Blend16 guards | VERIFIED-HOST | 2e384c449f8 | `supports()`, constructor assert, `filled` flag instead of key 0 sentinel, driver builds the table only for supported 16-bit screens; every coverage 0..255 on fresh tables at black/white, `supports` cases, 32-bit table argument ignored; key mutation (green dropped) red: 13,141 mismatches. The exhaustive suite: **5 x 6 x 254 x 65,536 = 499,384,320** checks (the earlier notes' 499,404,800 was a miscount, 5 x 6 x 255), 0 mismatches. DOS KQ1 rgb565: status line and both boxes equal the Linux AA frame (md5 bda24c37 / 1306e9e5 / c7bfb6a1 = Linux), 0 differing pixels |
| 4 | agy shared 3: default-saves.o in TEST_LIBS with USE_CLOUD | FIXED-BY-READING-ONLY | 2f33d8c8f68 | linked and the manager cases compiled only without USE_CLOUD (no libcurl here to run the cloud branch) |
| 5 | agy dos 1 + Opus: mutex unlock popfl | FIXED-BY-READING-ONLY | 7d1c106fdd8 | `sti` when saved IF set; hardware/DPMI hosts with IOPL < CPL not available; DOSBox-X runs unchanged |
| 6 | agy shared 4: `--set` keys | VERIFIED-HOST (partly REJECTED) | 3bad97d02fb | control keys refused, key normalised; fuzz 20,000 texts vs a model. REJECTED part: "session-domain keys lose to the game domain": `--set` keys go to the transient domain (processSettings stores unknown keys there; already normalised there) |
| 7 | Opus rec., agy dos 5: extrapath shadowing | VERIFIED-EMULATOR | 64d70b37021 | `--datadir=DATA` (DATA_PATH is the last root); KQ1 two-zip run finds the default map, AA frame hash equals Linux. The notes' claim about ee7f90931dc is corrected here: it forced DATA first |
| 8 | Opus M5: signal/Ctrl-C leaves devices sounding | FIXED-BY-READING-ONLY | 53837778946 | `silenceAll()` plus Sound Blaster DSP reset/DMA mask from BLASTER (A/D/H range-checked); built, irqcheck clean; no real card |
| 9 | agy dos 3: palette-only frame | REJECTED | - | SDL3 `DOSVESA_UpdateWindowFramebuffer` programs the DAC before the `numrects <= 0` return ("useful for pure palette animations", src/video/dos/SDL_dosframebuffer.c:499-509) and `SDL_UpdateWindowSurfaceRects` only checks the window; not reproduced in DOSBox (the KQ1 title's fade ends at the right palette in every run) |
| 10 | agy dos 4: heap header reads | VERIFIED-BY-READING (partly REJECTED) | 0c146484276 | REJECTED: the read before the pointer is inside the pointer's page (offset test 0x20), so it cannot fault. FIXED-BY-READING: header must carry its own linear address/size; DPMI allocate/free are no longer made inside the IRQ0 handler (alloc falls back to sbrk, free queued) |
| 11 | agy dos 6: unlocked timer installed | FIXED-BY-READING-ONLY | f4d76e30d36 | `lockIrqCode` returns bool; install refuses. NOT CHANGED: fnsave/frstor under cli on FPU-emulated machines: the handler does not run procs there (`kProcsOnMainThread`), the main-thread fnsave runs the x87 emulator correctly; no fault evidence |
| 12 | agy dos 7: stage-data.py | VERIFIED-HOST | 62076899fd0 | names validated before the cut, CLOCK$, missing/non-folder root exit 1, symlinks refused, `#` comments; 15 tests incl. 20,000 random names vs a model |
| 13 | agy shared 5: [preload] bounds | VERIFIED-HOST | a4f8695589f | 64 KB chunk, BOM, # lines, glyph cap = block-cache slots, stop on SVF_E_IO with the face name; tests: BOM list and 300,000-byte newline-less list. The BOM test does not turn red without the BOM skip (U+FEFF is ignored by `has()` anyway): the skip is harmless hardening |
| 14a | agy shared 6: OPL3 reset order | FIXED-BY-READING-ONLY | ef2d80e147b | NEW set first, cleared after both banks are silent; per bank release, attenuation, key-off, rhythm |
| 14b | agy shared 7: MPU callback / sysEx log | FIXED-BY-READING-ONLY | bc3cec2a349 | replacement honoured; log skipped for length >= 32766 |
| 14c | agy shared 8: size() clears EOF | FIXED-BY-READING-ONLY | 8ef11a38843 | flag re-set after the seek pair; the stdio trick checked on the host (EOF 1 -> 0 -> 1) |
| 15 | Opus: usage() branch, Blend16 key mutation, miscount | VERIFIED-HOST | 3bad97d02fb, 2e384c449f8 | usage message DOS-only; key mutation test; count corrected (see 3) |
| 16 | Opus M6: LFN needs 8.3 engine data names | recorded, no code | this file | README (Memory and file names) and notes: an LFN-capable DOS does not truncate; the real fix is 8.3 names for `hires_text/` and `kDefaultMap` (ko/03-sci work item) |
| 17 | SB16 close 0xDA | FIXED-BY-READING-ONLY | SDL3 35cda1007 | 0xD5/0xD9; probe-failure/open-failure clears the SB Pro stereo bit; emulators (SB16/SBPro/SB2) open and close cleanly |
| 18 | BLASTER ranges | VERIFIED-EMULATOR | 35cda1007 | A/I/D/H validated; high-DMA mask uses `4 | (ch & 3)`. The old `4 | ch` for 5-7 already selected the right channel (not a bug) |
| 19 | time constant rounding/rates | VERIFIED-HOST + EMULATOR | 35cda1007 | model: 1,152,000 (DSP, channels, rate) cases, 0 bad (no tc < 6, no high speed below DSP 2.01, within one step of brute-force nearest); SB Pro now opens at 21,739 Hz (real rate reported), SB2 22,222 Hz |
| 20 | DelayPrecise units | VERIFIED-BY-READING | 35cda1007 | `SDL_DelayPrecise` takes nanoseconds (SDL_timer.h); the 300 ms wait was ~0.3 ms and the reset pulse 3 ns; real deadlines, pulse 20 us. Emulators unchanged |
| 21 | DMA probe | FIXED-BY-READING-ONLY | 35cda1007 | count register checked first (no probe when it moves), writes under cli; remaining risk documented in the code |
| 22 | clobbers, volatile, Uint32 cursors, stats | VERIFIED-HOST | b82beef6c, 35cda1007 | cursors model: 4,000,000 checks across the 2^32 wrap, 0 bad (ASan+UBSan, `sdl3/model-test.c`); stats read into locals under cli |
| 23 | DMA 64 KB, lock coverage, IRQ checks | VERIFIED-HOST (parts REJECTED) | b82beef6c, 35cda1007 | DMA region: 177,078,272 (segment, length) cases, 0 crossing, 0 avoidable refusals; ring unlocked in FreeState; MPU-only SB16 interrupts ignored (conservative: only when mixer 0x82 shows MPU and no DSP bit). REJECTED: RingCopyOut/ISR_GetDMAHalf are `DOS_IRQ_CODE` (already in the locked range); IRQ 9 cascade is already unmasked by `DOS_HookInterrupt` (SDL_dos.c) |

## Deviations from the review brief

- The SDL3 fixes are two commits (core, audio) rather than one per item: the audio items edit one file and interleave.
- Item 2 of C (palette) and some hardware items could not be reproduced; see the table.
- UBSan: the host test runner was rebuilt with `-fsanitize=address,undefined` (`$B/ubsan`).

# Second round (reviews/P7-opus-r2.md, P7-agy-{shared,dos,sdl3}-r2.md)

Memory: not a regression (Opus): 4,720 KB is the EXE started directly, 4,400-4,412 KB is the same run under PLAY.EXE (resident, ~290 KB); the first-round fixes
changed free memory by +8..+12 KB. The README has both.

| # | Finding | Status | Commit | Evidence |
|---|---|---|---|---|
| N1 | wildcard listings lost the hashed saves (SCI file search, QFG1 -> QFG2 import) | VERIFIED-HOST + EMULATOR | 632e52d32e8 | index `SAVEIDX.TXT` (dosname TAB enginename); a listing matches the pattern against engine names; entry valid only if file exists and `dosPattern(engine) == dos name`; torn/corrupt/stale lines dropped; lost index: exact names and concrete long patterns still work (wildcard listings lose engine names: documented limit). Real manager, new session: `*`, `*.sav`, `kq1-ko-*.sav`, `qfg1-*`, `?` patterns, Hangul bytes, deleted/corrupt index, stale entry. DOSBox-X: save under target `kq1-rgb565` writes `KQ1-U6F4.001` + `SAVEIDX.TXT` (`kq1-u6f4.001<TAB>kq1-rgb565.001`), a new session's F7 lists 한글 (`r2-restore.png`). NOT run in an emulator: a real SCI wildcard FindFirst (QFG1/KQ4 packs not driven to that point) |
| N2 | non-ASCII bytes in the first 4 characters of a mapped name | VERIFIED-HOST | 632e52d32e8 | every non-DOS character becomes `_` before the full-base hash; test: Hangul-led name maps to 12 ASCII characters |
| N6 | rename/copy of a missing file onto the same name returned true | VERIFIED-HOST | 632e52d32e8 | `exists(old)`; test |
| 2 | CWSDPMI lock bit per page: unlocking the ring could unlock a shared page | FIXED-BY-READING-ONLY | SDL3 a50037b96 | ring on 4 KB pages (`SDL_aligned_alloc`), whole pages locked/unlocked; other lock pairs: statics locked forever, DMA buffers are conventional memory, ScummVM heap blocks are page aligned and whole-page. Emulators: SB16/open/close unchanged (smoke x4) |
| 3a | handler left the SB16 mixer index at 0x82 | FIXED-BY-READING-ONLY | a50037b96 | index saved and restored around the status read |
| 3b | EOI sent while the vector is chained | DEFERRED | - | the normal path already sends the same single EOI and chains to the previous handler (the BIOS IRET stub for an unused line); making it one-EOI-exact needs `_go32_dpmi_allocate_iret_wrapper` instead of chaining in `DOS_HookInterrupt`, shared by the keyboard and timer hooks; no TSR-chained setup to test |
| 4 | BLASTER I2 ignored | FIXED-BY-READING-ONLY | a50037b96 | taken as IRQ 9 (DOS_HookInterrupt unmasks slave and cascade); documented in the code |
| 5 | MPU timer callback stores unguarded; test hygiene | VERIFIED-HOST | 72ce4b07d93, e73d9bb6468 | stores under the mutex; registered-default test guarded and its default put back |
| 6 | lockText result | FIXED-BY-READING-ONLY | 46a5d2523f6 | real result returned |
| R1 | standalone configure with Tremor lacks VORBIS_REFILL_SAMPLES | VERIFIED-HOST (reading) | 68fd1f8bb81 | defined in the msdosdjgpp block |
| R2 | agi edition codec check; DOS_MARCH in config_current | FIXED-BY-READING-ONLY | fdbc9903e51 | |
| R3 | `hires_text_whole_kb` blanks | VERIFIED-HOST | 07460554461 | `" 64 "` test |
| R4 | DOS_SBGetStats unconditional sti; counters reset at open | FIXED-BY-READING-ONLY | a50037b96 | IF restored; `isr_irq_count` reset |

Triage of the rest of the recommended list (not done this round, with reasons):
- PLAY.EXE argument/path/profile bugs (drive-absolute `--path=D:\...`, `--language` ordering, relative argv[0], `ensureProfile` timing, remove-before-rename): DEFERRED, not reproduced or fixed; each needs a launcher test (host suites `dos_play_*` exist) and a DOS run.
- `build-deps.sh` unquoted paths / hardcoded env.sh, unguarded `rm -rf` in the scripts: only the rm of `$out/DATA` in `build-dos.sh` stage exists and is guarded by the outside-source check; the rest DEFERRED.
- dos_mpu401 sysEx holding cli over the polling loop; `supportedFormats()` ignoring `dos_force_fallback`; palette bounds checks; `KBD_SCRL`; `startsGame()` option values; `g_lastError` under DISABLE_GUI; `fillStats()` interruptsOn(); MPU `portPresent()`/`queryVramWindow()`; `audio/rate.cpp` assert vs error; dead defines: DEFERRED (hardware-flavoured or cosmetic; none reproduced).
- STDIOSTREAM_NO_ATOMIC_SUPPORT in-place writes on DOS: accepted risk (8.3 FAT cannot create NAME.EXT.tmp; a power loss during a write can truncate SCUMMVM.INI or a save).
- SDL3 leftovers: `SDL_dosevents.c` volatile/static parser state, probed DMA channel not persisted, `handlers[]` coverage of `RingCopyOut`/`ISR_GetDMAHalf` (both are `DOS_IRQ_CODE`: inside the linker range by construction; `irqcheck` sb range grew 356 -> 468 bytes and reports 0 indirect exits), canary globals/C++ linkage, `CPU_haveCPUID` red zone, `DOS_LockIRQCodeRange`/LTO, non-atomic 16-bit DMA count read (error at most 256 words, harmless against the half-buffer threshold except at the boundary), SB Pro stereo phase: DEFERRED.
- Opus N4: `--set` beats session-domain keys, and the same key given through `--set` and its own option is hash-order dependent: DOCUMENTED here (use one). N5: an IRQ0 timer proc that grows the sbrk heap reaches DPMI (the sbrk path): KNOWN LIMIT. M6: 8.3 engine data names: RELEASE BLOCKER for LFN-capable DOS, record only (ko/03-sci work item).

# Third round (agy set aside by the user: items 4 and 5 stay OPEN)

| # | Item | Status | Evidence |
|---|---|---|---|
| 1 | patches 0017 missing in `sdl3/` | FIXED | the 0017 file had been written into the SDL3 tree by a relative path, and `git add -A` there had committed copies of 0015/0016 into two SDL3 commits; SDL3 `14371af34` removes them (0018 exported). Verified: `git am` of 0001..0018 on the pinned base `1362030` gives a tree identical to `14371af34` (`git diff` empty) |
| 2 | `listSavefiles("short.save1")` listed `short.sav` too | VERIFIED-HOST | the concrete-pattern fallback skips names the index maps validly; test with >3-char extensions; mutation (fallback unguarded) red |
| 3 | hash-collision guard | VERIFIED-HOST | a real collision (two names of one prefix with one DOS name, found by search) is refused by `openForSaving` in the same and in a new session, the owner can still save, A still loads; mutation (guard off) red |
| 4 | `DOS_MARCH=i486` for C files / toggling not detected | OPEN | not done (agy-only) |
| 5 | SB16 invalid H must keep the 8-bit D fallback; keyboard ISR state volatile/reset | OPEN | not done (agy-only) |

# Follow-up on `ko/p7-agy-followup` (agy r2 findings; agy is a gating lane again)

| Finding | Status | Evidence |
|---|---|---|
| agy dos #3: `DOS_MARCH=i486` omits CFLAGS | REJECTED (partly) | the svf C objects take `$(CXXFLAGS)` minus C++-only flags (`graphics/module.mk:110`); a `DOS_MARCH=i486` build's `make -n` for `svf_face.o` shows `-march=i486` |
| agy dos #3: i486 -> Pentium toggle not detected | FIXED-BY-READING | `config_current()` also refuses a directory whose SAVED_CXXFLAGS has `-march=i486` when no march is asked (not run: a toggle run was blocked by the sandbox) |
| agy sdl3 r1 #3: SB16 with missing/invalid H fails to open | FIXED-BY-READING | DSP 4.x with no `H` plays 8-bit on `D` (SDL3 c9a0e91ee); smoke x4 and KQ1 (SB16 with H) still open `DMA 5` |
| agy sdl3 r1 #10: keyboard ISR ring/parser state | VERIFIED-EMULATOR | volatile ring and cursors, parser state at file scope and reset in `DOSVESA_InitKeyboard` (SDL3 8ba0dec5a); irqcheck kbd range 36 -> 52 bytes, 0 indirect exits; DOSBox-X: F9 (mapped Han/Yeong) toggles twice and the typed `qhk` frame hashes equal the Linux AA frame |
| agy sdl3 #2 (r1): bare reset on open, probed DMA channel not kept, stats stale | FIXED-BY-READING | open uses `CheckForSoundBlaster()` (waits 0xAA); probed channel stored; counters cleared on close (SDL3 c9a0e91ee) |
| agy sdl3 new: patch files committed in SDL3 | ALREADY FIXED | SDL3 14371af34 removed them; `git am` of `sdl3/0001..0020` reproduces SDL3 `c9a0e91ee` exactly (tree diff empty) |
| agy dos #3 (r2): `inIrqHandler` misses AfterCall/IF=0; `g_pendingFree` waits for a large call | FIXED-BY-READING | any timer-proc context or IF=0 counts; pending blocks are returned on the next malloc/free outside such contexts |
| agy dos #2 (r2): `getenv`/`strtoul` in the signal handler | FIXED-BY-READING | BLASTER parsed once in `installExitSignals()`; the handler does port I/O only. NOT done: using SDL's probed DMA channel (the handler cannot see SDL's statics) |
| agy dos #9: stale 8.3 comments | FIXED | README names the hashed save file; test comment says 4 characters |
| agy sdl3: double EOI on a chained vector, DMA probe reading the 8237 DREQ bits, `handlers[]`/lock short-circuit, canary globals and `extern "C"`, CPUID red zone, LTO pointer arithmetic, SB Pro stereo phase, 16-bit DMA count tearing | DEFERRED | needs a non-chaining hook or hardware to check; see round-2 triage |
| agy dos: PLAY.EXE path/argument bugs, `supportedFormats()` vs `dos_force_fallback` | DEFERRED | not reproduced here; each needs its own host test |
| agy shared: `--set` vs the 14 `sessionSettings` keys, "engine" control key, `$_pkgconfig` in configure, `default-saves.o` gating on POSIX/WIN32 | DEFERRED | none simple to verify on this host |

# agy round 3 (same branch; SDL3 patches 0021, 0022)

| Finding | Status | Evidence |
|---|---|---|
| dos #1: the ring (4 KB memalign, in the sbrk heap) unlocked under `DOS::lockAll()` | FIXED-BY-READING + EMULATOR | the ring is now a DPMI page block of its own (`DOS_AllocatePageBlock`, SDL3 974c17702), locked by its allocation and freed on close: no heap page is ever unlocked. SB16/SB Pro/SB2 open (`first interrupt seen`), KQ1 RGB565 frame hashes equal Linux, smoke x4 |
| dos #3: plain 8.3 save overwritten by a hashed long name | VERIFIED-HOST | existing unindexed file of the DOS name refuses the save; real-manager test; guard-off mutation red |
| dos #2: PLAY backslash paths | VERIFIED-HOST | `absolutePath` slashes (existing test that wanted the backslash form updated) |
| dos #2: relative argv[0] home | FIXED-BY-READING | home made absolute before any chdir |
| dos #2: `--language` order | FIXED-BY-READING | `GAMES\ID` cleared before the check; folders looked up in the `--path` the engine will get. Not run (needs launching the game) |
| dos #2: bad ID creating GAMES\BADID | VERIFIED-EMULATOR | DOSBox-X: `PLAY BADID x` leaves only `GAMES\KQ1KO` |
| dos #2: `supportedFormats()` vs `dos_force_fallback` | VERIFIED-HOST | flag passed through; list tests (DOSBox-X-like and 640x400-only) |
| shared: sdl3-build.txt garbled lines | FIXED | |
| shared: duplicate BLASTER parser in dos-exit.cpp | FIXED-BY-READING | shared `parseBlaster()`, `g_blasterOpen`, `g_blasterPort` honoured |
| E: build-deps.sh i586 hardcoded | FIXED-BY-READING | `DOS_MARCH=i486` -> `-march=i486` for FLAC/ogg/Tremor (not run: the codec build downloads sources) |
| F: double EOI on the SB IRQ | FIXED-BY-READING + EMULATOR | `DOS_HookInterruptNoChain` (iret wrapper, previous handler not chained; kbd/timer unchanged); SB16/Pro/SB2 interrupts arrive. Consequence: an MPU-401 driver sharing the SB16 IRQ no longer sees its interrupt (ScummVM polls the MPU) |
| F: `handlers[]` coverage, lock short-circuit, `extern "C"`, `DOS_SBGetStats` NULL checks | FIXED-BY-READING | irqcheck sb range 468 -> 724 bytes, 0 indirect exits |
| F: DMA probe DREQ bits, 0xAA stale byte drain, CPUID red zone, LTO pointer arithmetic, SB Pro stereo phase, 8237 count tearing | DEFERRED | hardware-only or no way to check here |

# Round 5 (SDL3 patch 0023)

| Finding | Status | Evidence |
|---|---|---|
| `DOS_HookInterrupt` left `no_chain` uninitialised | FIXED | both hook functions clear the hook first (SDL3 2f020137c); they are the only init paths (kbd, timer, SB all use them); smoke x4, SB16/SB Pro open, KQ1 frame hashes equal Linux |
| `.\PLAY.EXE` from the home folder | VERIFIED-HOST | `.`/`..` segments normalised in `absolutePath`/`samePath`; model test: 5,000 random paths (inserting `Z/..` changes nothing, idempotent) |
| `--language` without --path/GAMES\ID | VERIFIED-HOST | `languageSearchPath()` falls back to the target's `path=` of the pack INI |
| `DOS_AllocatePageBlock` nearptr failure | FIXED-BY-READING | unlock, free, NULL |

# Round 6

| Finding | Status | Evidence |
|---|---|---|
| D1: collision guard refused own saves with the index lost | VERIFIED-HOST + EMULATOR | `#end` marker; guards only while the index is complete (marker read, or folder empty at first look, which starts the empty index with the first save); an incomplete index is rewritten without the marker. Tests: index deleted / cut to 10 bytes / torn before the marker: 5 of 5 own saves reload, resave, remove; 3000-operation random model over a real colliding pair, a plain short save and other names: 0 wrong loads, lost saves, overwrites or refusals. Mutations (guards off, completeness always true, marker ignored) red. DOSBox-X: `kq1-rgb565` save writes `SAVEIDX.TXT` ending `#end`, new session lists 한글 |
| P1: ownership only enforced in save | VERIFIED-HOST | load, raw open, exists, remove, rename, copy refuse a colliding name, also against an unindexed plain 8.3 save; test with a real pair; mutation red |
| D2: INI path= resolved against the pack | FIXED-HOST | resolved against the home (the engine runs there); test |
| D3: signal handler masked default channel 1 | VERIFIED-HOST | `BlasterConfig.dmaSet`; the handler masks only with a D token |
| D4: i486 codecs overwrote the shipped folder | FIXED-BY-READING + run | `codecs-dos-i486` folder, `MARCH.TXT` stamp, scumm edition refuses codecs of another march (run: a 486 scumm build with no 486 codecs stops with the message; the Pentium build still builds) |

# Round 7 (evidence-based save-name rules)

The complete-index heuristic is gone. Refuse only on positive evidence (an entry for the DOS name naming another engine name whose file exists); plain short saves are indexed as dos=dos; files without an entry are open to any name mapping onto them and healed by the next save; stale entries are replaced; one index write per change; `#end` is read, not written. Model: 24 seeds x 3000 ops: 0 lockouts, 0 wrong results, 3975 refusals, 649 allowed takeovers of unknown (copied-in or lost-entry) files; mutations (old plain-owner rule, plain saves not recorded, never refuse) red (13,013 / 1,489 / 15,550 wrong). Residual risk, stated as measured: a file with no index entry (copied in, OR whose entry was lost to a deleted, cut or torn index or a lost rewrite) is open to any name that maps to it, and it can be overwritten, removed (a remove, or a rename away, by a mapping name deletes it) or have its data moved (copy or rename under another name). The mapping names involved are: a long name onto a plain 8.3 save, a plain name onto a long save, the colliding pair, and long-extension siblings (`short.save1`/`short.save2`). No indexed save was ever lost to a different name (0 in every variant). One two-fault lockout remains and is inherent: an index entry that names the partner name for a DOS name (left over from the partner's earlier save) together with a file of that DOS name that is this name's own, unindexed one (copied in or its entry lost). The file exists, so the entry reads as a live owner and this name is refused; only the evidence a file carries on disk (its content does not name its owner) could tell the two apart, and it does not. It needs both faults at once and clears when the entry is removed (the partner removes its save, or the index is deleted).

# Round 10 (agy neon first review of the follow-up, tip 673c642cc01; SDL3 patch 0024)

Each finding was checked against the tip before any change.

| Finding | Verdict | Commit / evidence |
|---|---|---|
| #1 SB16 8-bit fallback (DSP >= 4, no H): stereo bit in mixer 0x0E, stereo U8, `isr_mixer_base` only for 16-bit | REAL | SDL3 a82d48797 (patch 0024). The 0x0E stereo bit is written and cleared for DSP 3.x only; the fallback plays U8 mono; `isr_mixer_base` is set for every DSP >= 4. DOSBox-X and DOSBox Staging: SB16 without H opens `(U8,1,22222)`, SB16 with H `(S16LE,2,22050)`, SB Pro `(U8,2,21739)`, SB2 `(U8,1,22222)`. Mutation (`>= 3` back) gives `(U8,2,21739)` on the SB16 fallback. Not changed: `0x90` high speed stays for DSP >= 3 (documented on the SB16; hardware-unverified) |
| #2 save index not reloaded when the save path changes | REAL | 0f82d5f8: `loadIndex()` remembers its directory and reloads. Test `test_oneManagerTwoSavePaths` (one manager, two save dirs, each index holds only its own entries). Mutation (directory ignored) red, 2 assertions |
| #3 | ALREADY FIXED | round 7 |
| #4 sbrk tail unlocked | REAL (first dismissed wrongly: the tail is never LOCKED, not never unlocked) | see round 11 R10-1 |
| #4 `lockAll` fallback accounting; free of a locked large block | REAL | 785220de: `failedBytes` set when no page locked; `largeFree`/`releasePending` unlock before `__dpmi_free_memory`. Not run: needs a DPMI host that refuses locks |
| #5 BLASTER IRQ 0/1/4/6/8/13 accepted; IRQ line vs vector in selftests | REAL | SDL3 a82d48797 rejects them (`I2` still 9); ScummVM de9fe876 maps line to vector (2 -> 9, 8-15 -> 0x70+). DOSBox-X: `I4` logs "ignoring BLASTER I4" and the SB is not used; the mutation accepts it |
| #6 stale objects when DOS_MARCH changes; PLAY ignores it; libSDL3 march | REAL | d3ccc49d: `MARCH.STAMP` in the build directory (objects deleted on a change; a pre-stamp directory is read from config.mk), `build-play.sh` honours `DOS_MARCH`, `sdl3-build.txt` says libSDL3 needs `-march=i486` for a 486 build. Run on scratch directories: change deletes `.o`/`.a`/`scummvm.exe`, same march keeps them |
| #7 `normalizePath("")`, drive roots | REAL | be681f19: returns `.`, `C:\` is not `C:`. Test `test_dot_and_root_edge_cases`. Mutation: `.` and `A/..` and `D:.` assertions red (the first branch alone is redundant with the `prefix` branch, so both were mutated) |
| #8 BLASTER values out of range | REAL | de9fe876: A 0x200-0x2F0 step 16, I <= 15, D in 0/1/3, H 5-7, duplicates ignored. Test `test_range_checks_and_duplicates`. Mutation red, 2 assertions |
| #9 `short.save1` extension lost without an index | REAL | 0f82d5f8: `engineName()` returns the pattern when it maps to the listed DOS name. Mutation red |

Hardware-only, still unverified: `0x90` on an SB16 with DSP 4.x, real SB16 8-bit fallback, a card on a non-standard IRQ, DPMI lock refusals.

# Round 11 (Opus review of round 10; SDL3 patch 0025)

| Finding | Verdict | Commit / evidence |
|---|---|---|
| R10-1 `lockAll()` locked blocks only up to the break; memory carved later from the rest of a block stayed pageable (agy #4 was right; crt0's `brk_nochange` makes no DPMI call and `lock_memory` runs only for a NEW block) | REAL | 77859aa4: each block is locked through address + size (`DOS::lockBlockList()`, lock-ranges.h), the no-list fallback through the page of the break. Host test `dos_lockranges.h` (4 tests, a model over 3000 random block lists: 396,827 pages checked, 47,010 above the break, each locked exactly once); mutation (last page of a block dropped) red, 5,994 assertion failures. DOSBox-X with `SCUMMVM_DOS_LOCKTEST=all`: lockAll runs under CWSDPMI 7.0, no "could not lock" warning. Not run: a host that refuses a lock at a block end, the first real carve above the break (needs a heap that grows inside a block while timer procs run) |
| R10-2 SB16 8-bit fallback took an MPU-401-only interrupt for a DSP interrupt (status check gated on `isr_is_16bit`) | REAL | SDL3 28546617 (patch 0025): gated on `isr_mixer_base` alone (an 8-bit DSP interrupt sets bit 0). DOSBox-X and Staging: SB16 with and without H open and see their first interrupt (DMA 5 / DMA 1), SB Pro and SB2 too; KQ1 frame hashes equal Linux; smoke x4; irqcheck passed. Not run: an MPU-401 interrupt sharing the IRQ (DOSBox raises none without MIDI output on the SB IRQ) |
| R10-3 `freeBlockOf()` unlocked only while `g_lockLarge` was set | REAL | d542fd4c: `LargeHeader.locked`, set by `lockLarge`, decides the unlock (header 48 bytes). Not run: needs a DPMI host refusing a lock after some blocks locked |

# Round 12

| Finding | Verdict | Commit / evidence |
|---|---|---|
| 1 `parseBlaster` took IRQs SDL3 rejects (I0, I1, I4, I6, I8, I13) and kept the default for a bad I; the selftests chained onto the timer, keyboard or COM1 vector | REAL | 3c63e6d6: `blasterIrqAllowed()` mirrors SDL3; `irqSet`/`portSet` and `sdlWouldOpen()` (valid A, I and a D or H, as SDL3 needs); both selftests hook nothing unless SDL3 opens the card. Test: SDL3's rule rewritten from SDL_dosaudio_sb.c over irq -1..17, ten rejected strings (including `I5 I0 D1`), ten accepted lines whose vector is never 8, 9 (but I2), 0x0C, 0x0E, 0x70, 0x75; mutations (reserved IRQs allowed, `sdlWouldOpen` always true) red (26 and 15 failures). DOSBox-X mixer selftest: `I1` and `I4` give "no audio device" and hook nothing; `I5 I0 D1` uses IRQ 5. Not run: the pagefault selftest with those strings (same predicate) |
| 2 `parseHex`/`parseDec` wrapped on more than 32 bits (`A100000220`, `H4294967301`) | REAL | 3c63e6d6: overflow rejected. Test with the two strings and a 64-bit model, 20,000 random numbers for each base; mutation (checks off) red, 30,978 failures |
| 3 `lockAll` no-block-list fallback reported success when the host took some pages and refused the rest | REAL | d5739c9a: `lockRangeByPages()` counts every refused page. Test: refused pages 3 and 7 of 10 give 8 locked, 2 failed (0 before); mutation red. Not run on a real host |
