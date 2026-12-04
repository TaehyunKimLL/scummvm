# P6b: SCUMM S2, 2x hi-res Korean text (plan as executed, gate, results)

Branch `ko/p6b-scumm-hires` (worktree `~/work/scummvm-2026.4-korean-p6b`), base `a5b1c7837c1` (ko-2026.4 after P6a and P7's QEMU
rig). Owner request 2026-12-04: "S2 진행해". Before this branch SCUMM had no hi-res text (P7-qemu-tests.md section 6): the
`hires_text_*` and `render_target` keys changed nothing for SCUMM games. Builds: `~/work/tmp/p6b-build` (Linux, sci+scumm+agi,
debug, no optimisation), `~/work/tmp/p6b-asan` (ASan + UBSan), `~/work/tmp/p6b-dos/scumm` (DOS SCUMM.EXE). Scratch:
`~/work/tmp/p6b` (`bin/`, `maps/`, `runs/`), packs with font maps `~/work/tmp/p6b-packs`, QEMU instances `~/work/tmp/p6b-qemu{,2}`.

## 1. Gate verdict: GO

The design bet held: hi-res glyph pixels go into upstream's own `_textSurface` at `_textSurfaceMultiplier = 2` and every
upstream fill of the text surface erases them; layout stays upstream's (1x `korean.fnt` cells). The census confirmed what the
plan feared, that text drawn into a **1x virtual screen** is everywhere (verbs, inventory, sentence line, dialogue choices,
v5/v6 strings, the pause banner, the original save menu), but it needed **no erasure hook**: one mechanism (screen cells,
section 3) covers all of it from the one glyph seam in `printChar`, and the back-buffer case (`_blitAlso`) never occurred in
the runs (0 of 2,600+ characters drawn in the runs below).

| | Criterion (P6-scumm.md b6) | Result |
|---|---|---|
| G1 | <= 300 upstream lines in <= 5 upstream files, no new erasure hook on CLUT8 | **51 upstream lines in 8 engine files** (`charset.cpp` 4, `charset.h` 2, `cursor.cpp` 2, `gfx.cpp` 21, `module.mk` 3, `palette.cpp` 2, `scumm.cpp` 5, `scumm.h` 10) + `test/module.mk` 2. Line budget held (all of S2, RGB included, under the 300 of S2-min); the file count is over 5 (headers, build file, cursor and palette hooks for RGB). No new erasure hook; one existing erasure fixed: `restoreBackground()` scaled the size but not the position of its text-mask fill (an upstream bug at m = 2 outside FM-Towns) |
| G2 | no stale, missing or misplaced glyph in the scenarios | none seen in the frames viewed (section 5); a glyph upstream cuts (MI2 and DOTT `사용하기`, whose last syllable overruns the verb box) is cut at the same 1x pixels |
| G3 | `vs`/`back` destinations fixable with at most one hook | one: the glyph seam; screen cells check themselves at composite time |
| G4 | palette cycling correct on CLUT8 | free (indices in the text surface and in the cells); RGB: a palette change recomposites every screen; MI2 dock water cycles under unchanged verbs (frames differ in the room only, 0 verb pixels) |
| G5 | English and `hires_text=false` unchanged | English MI1 (CD): frame identical to the S1 binary (`s2-en-mi1-*`); Korean MI2 with `hires_text=false`: verbs/sentence identical to S1, only animated water and cursor differ |
| G6 | speed | not measured with `perf` (section 7) |
| G7 | DOTT in Single Day AA | (a) dialogue AA with the game's outline, RGB565/555/888; (b) verbs, sentence line, inventory in Single Day; (c) `.` and digits: game glyphs by default, Latin from the face with the `L` maps (`range.basic-latin=same`, `range.U+005E=original` keeps DOTT's `^`); (d) CLUT8 1 bpp SGDAY; (e) fades: MI1/Indy4 intro fades and room changes with text, DOTT palette fade at its intro; (f) English DOTT: no English DOTT data on the host, English MI1 instead |

## 2. What was built (commits)

| Commit | What |
|---|---|
| `67dbc7373bc` | `engines/scumm/hires_cells.{h,cpp}` (pure: eligibility, placement, decoration, doubling, glyph layers, the cell store and the composite), `hires_text.{h,cpp}` (`ScummHiResText`: map pick with engine qualifier `scumm`, `[font.N]` = charset id, render target, font sets, glyph rendering), `hires_hooks.cpp` (the engine side and `CharsetRendererClassic::drawHiResChar`), the hooks, `test/engines/scumm/hires_s2.h` (17 tests) |
| `0a253aa7dd1` | screen transitions (`scrollEffect`, unaligned `dissolveEffect`) through the composite; `mkfontmaps.py --scumm` |
| `a8e395f9b39` | `test/engines/scumm/hires_census.h` (2 tests): the SCUMM sites S2 depends on, counted from the source tree |
| (this commit) | this document, P6-scumm.md and DESIGN status lines, PATCHES.md |

Settings: the engines' keys (`graphics/hires_text/hires_options`): `hires_text` (default on), `hires_text_map`, `hires_text_font`,
`render_target`, `hires_text_blend`, `hires_text_whole_kb`, `hires_text_log`; the same map files (`HIRESVF.MAP`, `HIRESBIT.MAP`,
`HIRESTTF.MAP` in the game folder or `ko/`, else `data:hires_text/maps/korean-default.map`), version 3 only.
`[font.N]` sections are SCUMM charset ids; `[font.N:clut8]` / `[font.N:rgb]` per target; `size=` scales a chain (DOTT id 0 and
7 boxes). Eligible: Korean UTF-8 target (P6a), v4-v6, DOS platform, classic charset renderer, not a CGA/EGA/Hercules render
mode. v1-v3 (MM, Zak, Indy3; Loom EGA) keep S1.

## 3. How it works

- `loadKorFont()` -> `setupHiResText()`: on success `_textSurfaceMultiplier = 2`; the screen opens at 640x400; an RGB target
  asks the backend for that one format (`hiResPickScreenFormat`), and the engine's `_outputPixelFormat` stays CLUT8 (only the
  composite knows the screen's format, so upstream's 16-bit paths are never taken).
- The seam (`printChar` -> `drawHiResChar`), per character, layout unchanged:
  - **text surface** (dialogue): the face's glyph is placed in the 2x box of the 1x cell (centred; the line of the faces
    centred in the cell height), with the decoration of the font's `korean.fnt` shadow byte (0 outline, 1 none, 2 drop SE,
    3 outline + drop SW) in the shadow colour, stamped at coverage 128 into `_textSurface`. On RGB a **text cell** keeps the
    coverage; it checks the text surface pixel by pixel.
  - **1x virtual screen** (everything drawn with `ignoreCharsetMask`, or into a screen without two buffers): upstream draws
    its own 1x glyph (without the stroke: it would spill into neighbours) as the **signature**; a **screen cell** keeps the
    1x pixels before and after it and the hi-res glyph. At each composite a 1x pixel of the cell is *damaged* when it is ink
    and no longer the signature's colour, or background and no longer what it was. Damaged pixels show upstream's pixel
    (doubled); the rest shows the background from "before" under the ink plus the hi-res glyph. A cell without undamaged ink
    is dropped. So erasing, recolouring (verb highlight), overdrawing (scrolled dialogue choices) or covering (a frame drawn
    over a verb) need no hook.
  - **one-byte characters** are the game's glyphs (doubled) unless a map's range rule routes them to a face that has them:
    the games use bytes of Basic Latin for glyphs of their own (DOTT `^`, Indy4 `©`). Code points `korean.fnt` lacks are
    drawn by the faces (`nextCJKChar` no longer refuses them with hi-res on).
- `drawStripToScreen` -> `hiResDrawStrip` -> `hiResCopyRect`: the 1x strip doubled, the text surface over it (CLUT8 keyed,
  RGB through the palette), then the cells; bands of 16 rows through a small buffer. Transitions copy through the same path.
- RGB: `updatePalette` gives the palette to the text object and marks every screen dirty; cursors are converted (v6 cursors
  are doubled on CLUT8 too, v4/v5 built-in cursors are already drawn at m).

## 4. Census (characters drawn per destination; `Hi-res text census` at engine exit, `-d1`)

| Run | text surface | 1x screen | back buffer | game font (one byte) |
|---|---|---|---|---|
| MI1 intro, Esc, lookout dialogue (SNR rgb565) | 216 | 75 | 0 | 141 |
| MI2 dialogue choices + reply (SNR rgb555, ASan) | 64 | 241 | 0 | 129 |
| MI2 verbs/inventory, original save menu | 0 | 30-58 | 0 | 17 |
| Indy4 intro credits (SNR rgb565) | 93 | 12 | 0 | 292 |
| DOTT lobby verbs + look at (SSGL rgb565) | 10 | 223 | 0 | 0 |
| DOTT intro (default map) | 79 | 0 | 0 | 0 |
| Loom CD save 1 (SNB rgb565) | 0 | 279 | 0 | 0 |

Cells held at exit: 0-107, 0-47 KB.

## 5. Runs and screenshots (all in `~/work/tmp/ko-screenshots/`, viewed)

Linux (Xvfb, `surfacesdl`, scale 1 for S2, 2 for S1), maps from `mkfontmaps.py --scumm` (`SNE` Neo Dunggeunmo, `SNB`/`SNR`
Nanum Square Round Bold/Regular, `SGO` Gothic A, `SSG` Single Day; 1 bpp on CLUT8, the family's AA face on RGB; `L` = Latin
from the face). `def` = no map key (the packs' version 2 maps are refused, the engine's default map is used).

| Game | Configurations run | Screenshots | What they show |
|---|---|---|---|
| DOTT (save 1, lobby) | S1; def clut8; SSG clut8; SSGL rgb565/rgb555/rgb888; SNB rgb565; SGO clut8; Single Day hand map (`sd565`) | `s2-dott-*` | verbs, inventory, sentence line, Bernard's line `괴기러운 장식인데.` in Single Day AA with outline; pause banner on and off |
| DOTT intro | def clut8 | `s2-dott-intro`-runs in `runs/` | intro scenes, titles drawn to the text surface |
| MI2 (save 2, dock) | S1; def clut8; SNB clut8/rgb565; `hires_text=false` | `s2-mi2-*`, `s2-g5-*` | verbs, inventory, `사용하기` cut where S1 cuts it, original save menu, GMM over the RGB screen and back |
| MI2 (save 6, dialogue choices) | S1; def clut8; SNB rgb565; SNR rgb555 | `s2-mi2c-*`, `s2-mi2-s6-def-*` | 4 choices, the hovered one highlighted, the chosen line spoken at the top, the cutscene after it (no leftover) |
| MI1 (new game) | S1; SNR rgb565; SNRL rgb888 | `s2-mi1-*` | credits over the title, title subtitle (1x screen), Esc to the lookout, three dialogue lines replacing each other |
| Indy4 (new game) | SNR rgb565; SGO clut8; def | `s2-indy4-*` | credit pages (`©` game glyph), Esc to the library |
| Loom CD (save 1) | S1; SNB rgb565 | `s2-loom-*` | the CD-audio notice (Return), a dark scene; no dialogue reached |
| English MI1 | S1 and S2 binaries | `s2-en-mi1-*` | identical frames |

DOS (QEMU 8.2 Pentium II, 64 MB, CWSDPMI, `P7-qemu-tests.md` rig; stage `~/work/tmp/p6b-stage` = round-14 stage with this
branch's SCUMM.EXE at `67dbc7373bc`; S1 = the round-14 stage), screenshots `s2-qemu-<game>-<case>-<target>-pentium2-{b,c}.png`:

| Game | Case | Mode | first-frame `dpmi_free` | vs S1 |
|---|---|---|---|---|
| MI1 | S1 | 320x200 CLUT8 | 5864 KB | |
| MI1 | def (NEODG16A) | 640x400 CLUT8 | 5076 KB | -788 |
| MI1 | SNB (1 bpp NSQRB 16/18/24) | 640x400 CLUT8 | 4544 KB | -1320 |
| MI1 | SNB (AA NSQRB) | 640x480 RGB565 (line repeat) | 3916 KB | -1948 |
| MI1 | SSG (AA Single Day) | 640x480 RGB555 | 4180 KB | -1684 |
| DOTT | S1 | 320x200 CLUT8 | 5460 KB | |
| DOTT | def | 640x400 CLUT8 | 4664 KB | -796 |
| DOTT | SSG (1 bpp Single Day) | 640x400 CLUT8 | 4376 KB | -1084 |
| DOTT | SSG (AA) | RGB565 | 3768 KB | -1692 |
| DOTT | SSG (AA) | RGB555 | 3768 KB | -1692 |

About 0.8 MB is the 2x screen itself (text surface 256 KB instead of 64, `_compositeBuf` 256 KB instead of 64 and unused by the
hi-res path, the backend's 640x400 surfaces); faces cost 0.3-0.5 MB (several sizes loaded whole); RGB costs 0.6 MB more
(the 16-bit screen). Every case starts and shows the Korean screen it should (MI1 credits, DOTT dialogue).

## 6. Tests

- `make test` (Linux, sci+scumm+agi, debug): **1129 tests, OK** (base 1110 + `hires_s2.h` 17 + `hires_census.h` 2).
- Mutation checks (`~/work/tmp/p6b/bin/mutate.sh`, each applied, `make test`, reverted): 8 of 9 killed (no damage check,
  no centring, byte-aligned glyph rows, no background under the ink, v7 eligible, Latin always from the face, no blending
  of text-cell edges, no south-west drop). The survivor (an add-time drop of a cell that no longer holds) is an equivalent
  mutant: the overdrawn check right after it and the composite drop the same cell.
- ASan + UBSan game runs (`~/work/tmp/p6b-asan/scummvm`, `detect_leaks=0`): MI2 verbs + save menu (rgb565, clut8), MI2 dialogue
  choices (rgb555), DOTT lobby, dialogue and pause banner (rgb565, clut8): no report. The ASan + UBSan **test runner does not
  link** (`typeinfo for Agi::AgiBase` from `engines/agi/words.o` with the AGI test stubs under `-fsanitize=vptr`): the AGI test
  set-up, not this branch.

## 7. Open items

- G6 speed: no `perf` sample. The composite is scalar per pixel; on RGB every palette change (fades, cycling) recomposites
  every screen; on the emulated 486 class this will be slow (the SCI path has the Blend16 table and MMX, not used here yet).
- `_compositeBuf` (256 KB at m = 2) is not used by the hi-res path: freeing it would give back 192 KB on DOS.
- Not reached in the runs: `_blitAlso` text (DOTT newspaper headlines), MI2 room 33 itself (cycling checked on the dock),
  Loom dialogue and distaff, save/restore with a line up (saves were loaded with verbs and choices up), language switch
  during play, the scroll transitions (the code path is covered by the census, not by a frame).
- The packs' maps are version 2 (P7 finding); SCUMM maps per pack (H8/H10 of P6-scumm.md) remain harness work; the
  `mkfontmaps.py --scumm` maps are test maps.
- The DOS SCUMM.EXE measured predates `0a253aa7dd1` (transitions); memory is unaffected by that commit.
- Loom CD (v4) is in S2's scope; its notice dialog (P7 section 5) still stops the DOS build at load.
- Owner review of the looks (decoration per shadow byte, face sizes per charset box) and sign-off before merging.

## 8. Review round (Opus, Codex: approve with changes) and fixes

Each finding was reproduced with this branch's scripts (`~/work/tmp/p6b/bin`, runs in `~/work/tmp/p6b/runs`), fixed in
`240313292bf` (code and unit tests) and `62205e9bf10` (census), and run again. Screenshots `~/work/tmp/ko-screenshots/s2r-*.png`.

| # | Finding | Verdict, fix, evidence |
|---|---|---|
| 1 | `drawPixel` doubled x on the banner whenever m = 2 (FM-Towns' 640-wide banner); the DOS banner is 320x12: border writes past the buffer, double borders, banner text 1 px up | **reproduced**: the review's ASan build, MI1, Esc, F8: `heap-buffer-overflow ... drawPixel <- drawLine` (`runs/mi1-f8-oldasan`). **Fixed**: the scale follows the banner's own width (`vs->w >= _screenWidth * 2`), the text offset too (`gfx_gui.cpp`). ASan+UBSan build, same steps plus pause and F5, clut8 and rgb565: 0 reports; single borders, `Are you sure` whole (`s2r-mi1-SNR-rgb565-*`). Loom v4 pause and restart banners in Korean, 0 reports (`s2r-loom-*`) |
| 2 | `saveSurfacesPreGUI` stamped the 2x text surface into the 1x main screen as 1x rows (stretched Hangul under a pause banner or a menu); after it, RGB text cells were gone | **reproduced** (the review's `mi1-pause-sheet.png`, kept as `s2r-opus-mi1-pause-before-fix.png`). **Fixed**: with hi-res text the stamp is skipped (`hiResSaveGUI()`), the composite shows the saved text where the 1x main screen is still what it was before the GUI (`HiResS2::mergeSavedText`), and `restoreSurfacesPostGUI` brings the cells of before the GUI back (`hiResRestoreGUI()`). Runs: MI1 pause and F5 menu, MI2 pause and the original menu with a line up, DOTT pause with a line up, S1 / clut8 / rgb565 (`s2r-mi2c-*`, `s2r-dott-*`): the line shows beside the banner or menu as in S1, no garbage, the line continues after; unit test `test_guiKeepsTheCells`. A save with a line up was not made (the menu's save list needs a typed name) |
| 3 | platform `unk` (the Korean DOTT CD entry) left hi-res silently off | **reproduced** (review's `dott-unk`). **Fixed**: Unknown is DOS as upstream reads it; DOTT `platform=unk`: `Hi-res text: on, 2x`, 640x400 RGB565 (`s2r-dott-unk-0`); every 1x case logs `Hi-res text: off (<why>)` (EGA render mode: `off (CGA, EGA or Hercules render mode)`) |
| 4 | screen cells clipped to the pitch; in a scrolled room `_left + xstart` passes it | **code fixed, not shown on screen**: the buffer is linear (`initVirtScreen` gives the main screen four more rows for xstart), cells use `fitsBuffer()` (offsets, not x < pitch); unit tests `test_fitsBufferIsLinear`, `test_screenCellPastThePitch`. No run reached a wide room with `drawString` text |
| 5 | `hiResCopyRect` did not bound `srcX + width` | **fixed**: `clipCopy()` cuts the source to the logical width and the screen; `test_clipCopy` (padded pitch) |
| 6 | one glyph plane could stay allocated without the other | **fixed**: all or nothing, a warning, and the character falls back to the game's glyph doubled; `test_planeAllocationIsAllOrNothing` simulates the second allocation failing |
| 7 | a cell lives while any ink pixel holds: stale output possible after a screen is replaced | **fixed by clearing**: `startScene` drops every cell but the verb screen's (the same buffer; those check themselves and the verbs are often not redrawn), `loadState` and `restart` drop all (round 2, below); `test_clearExceptKeepsOneScreen`. The partial-damage rule stays (it is what cuts a glyph where upstream cuts it); its residual risk is a cell whose ink is partly overdrawn in the same colours within one room |
| 8 | the census could not see these sites | **fixed**: `test_multiplierSites` counts every line naming `_textSurfaceMultiplier`, `_tempTextSurface` and `kBannerVirtScreen` (list below) and the new hooks |
| 9 | a face-drawn one-byte character may draw outside the 1x rect `printChar` marks dirty | **fixed**: `drawHiResChar` marks the area it drew (text and screen destinations) |

Sites of `_textSurfaceMultiplier` / `_tempTextSurface` / an m = 2 assumption, judged for a 2x DOS screen:

- FM-Towns only (not reached on DOS): `gfx.cpp` 372-373 (banner init), 618, 1254-1255, 1597-1608 (inside the Towns layer
  block), 2354 (`_townsPaletteFlags`), 356 and `scumm.cpp` 4288 (`_townsScreen`), `gfx_gui.cpp` 242-256, 561, 580, 625-635,
  1563-1575, 1626-1634, `charset.cpp` 1023-1030 (v3 renderer), 1549 (TownsV3), 2310-2315 (TownsClassic), `scumm.cpp` 2072-2073,
  `gfx_towns.cpp` all.
- Scaled correctly at m = 2: `gfx.cpp` 674 and 4817 (`m`), 1259-1260 (fixed in S2), 1267-1274, 1539-1540, 1617-1618, 4464,
  5004 (shake), `charset.cpp` 1319, `script_v5.cpp` 2501, `scumm.cpp` 1493-1494, 1737, 1829, `cursor.cpp` 1286-1287 (built-in
  cursor drawn at m), `input.cpp` 249 and `saveload.cpp` 1731 (mouse at m = 2), `charset.cpp` 59/86/148 and `scumm.cpp`
  1294/1444 (assignments).
- Fixed in this round: `gfx.cpp` drawPixel (banner width), `gfx_gui.cpp` 528 (banner text offset), the stamp of
  `_tempTextSurface` in `saveSurfacesPreGUI` (skipped with hi-res text); the other `_tempTextSurface` lines are byte copies of
  the whole surface (correct at any m) and frees.

After the fixes: `make test` **1138 tests OK** (1129 + 9 new). Mutation checks of the new code (`mutate2.sh`): **8 of 8
killed** (banner scale by m, no merge mask, 2-D buffer bounds, no width clip, half-allocated planes, nothing forgotten on
room change, Unknown not DOS, GUI cells not restored). ASan+UBSan game runs after the fixes (MI1 F8 + pause + F5, MI2 dialogue
+ original menu, DOTT dialogue + pause, Loom pause + restart banner; clut8 and rgb565/rgb555): 0 reports.

Not run: a scrolled room with `drawString` text, the scroll and dissolve transitions on screen, a language switch (a SCUMM
target's language is fixed; the Korean text path has no switch during play), a save made with a line up.

DOS after the fixes (SCUMM.EXE of `62205e9bf10`, 5,877,760 bytes stripped, +4.6 KB; QEMU Pentium II as in section 5): MI1 def
clut8 first-frame `dpmi_free` **5068 KB** (5076 before), SNB rgb565 **3904 KB** (3916 before); credits and the lookout
dialogue drawn (`s2r-qemu-mi1r-*-pentium2-{b,c}.png`). During an original GUI the merged text surface costs one more 256 KB
buffer (allocated only while the GUI is up).

### Round 2 (Opus approve; Codex: one finding)

`loadState` kept the verb screen's cells, but `initScreens()` in the load replaces the verb buffer: a kept cell whose ink
colours the new pixels happen to have would hold and draw the old background and glyph into the loaded screen. **Fixed**:
`loadState` calls `hiResForgetCells(true)` (every cell), as `restart` does; only `startScene` keeps the verb screen's cells.
Unit test `test_loadForgetsCellsThatWouldMatchTheNewBuffer` models it (a new buffer with the signature's colours at the cell:
`holds()` is true before the forget, the composite equals the plain doubled screen after it); census pins
`hiResForgetCells(true)` in `saveload.cpp` and `(false)` in `room.cpp`. Mutations: load keeping the verb cells, and "all"
keeping a screen: **2 of 2 killed**. `make test`: **1139 tests OK**.

Verbs after a load mid-play (ASan+UBSan build, 0 reports): MI2 from save 6 (dialogue choices) loading save 2 (verbs and
inventory) with Ctrl+2, and DOTT saving slot 2 with Alt+2, starting a line, loading slot 2 with Ctrl+2; each compared with a
fresh start of the same save (`s2r2-ld-*` against `s2r2-fr-*`, clut8 and rgb565, viewed). Verbs and inventory are drawn in
hi-res after the load (upstream redraws them into the new buffer). Verb-area pixels differing from the fresh start: MI2
rgb565 0; MI2 clut8 224, DOTT clut8 647, DOTT rgb565 508, all inside the sentence line's rows (the sentence names what the
cursor hovers, which differs between the runs); no stale fragment, and the line that was up before the DOTT load is gone.
