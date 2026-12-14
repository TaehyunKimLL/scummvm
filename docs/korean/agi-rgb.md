# AGI on an RGB screen: anti-aliased Korean text (FONT-APPLY-PLAN section 7, E2)

Status 2026-12-09: A0-A4 done on `ko-2026.4-font-apply`. What is **not** verified is at the end.

## 1. What it does

AGI draws on one 640x400 CLUT8 display (`GfxMgr::_displayScreen`). With hi-res text each glyph is a 16x16 cell on a fixed grid. Until E2 an anti-aliased (AA, 2 bpp) face
was cut at coverage 128 on that CLUT8 display (one warning), so AGI never showed AA. Now AGI honours `render_target` like SCI does:

- `render_target=clut8` (or `auto` when the map has no AA face or the backend offers no RGB): the screen is CLUT8, the text is the map's `[font:clut8]` 1 bpp
  chain, nothing else changes (golden-guarded, byte-identical).
- `render_target=rgb565|rgb555|rgb888` (as far as the backend offers the format): the screen is RGB, the text is the map's `[font:rgb]` chain, drawn **without** the 128 cut.
- DOS default: `render_target=clut8` (`data:hires_text/defaults.ini [dos]`), so the RGB cost below is paid only on opt-in.

Map pair (LSL1 AGI, harness `font-apply` round): `[font:rgb] face=spoq16aq,spoqb16j,fb` (2 bpp) and `[font:clut8] face=diygb16q,diygb16j,fb` (1 bpp). The pick is made with
clut8 first (a map whose clut8 chain is unusable is refused, as before E2). The **target** is resolved against the map read WITHOUT target sections, as SCI does, so the clut8 section's `[render:clut8] blend=off` does not turn `auto` into CLUT8 (G7 B1; `test_autoResolvesRgbDespiteClut8BlendOffInTheMap`, and `check --aa --target auto` in the guard). A face of the untargeted map is **probed** (`HiResFaceCache::probeBpp`: it reads the index tables and allocates a transient 64 x 1,032 B block cache; nothing is kept) and only when the backend offers RGB: on DOS with the default `clut8` cap never, with `render_target=auto` or an RGB opt-in once per face.
`blend` is resolved once, against the map read WITHOUT target sections, the same map SCI uses (a `[render:rgb] blend=off` is consulted by neither engine; tests `test_blendIsResolvedAgainstTheUntargetedMapLikeSci` and its SCI twin). `blend=off` (the setting or the map's `[render]`) thresholds the coverage at 128 on an RGB screen, as SCI's `composeMode` (`AgiHiResText::composeMode()`, `RgbPresenter::setComposeMode`). The user's `hangul_break` survives a rebuild for another screen format.

## 2. Design

| Piece | File | Role |
|---|---|---|
| `RgbBackBuffer` | `engines/agi/rgb_screen.{h,cpp}` | the RGB image of the display (640x400x2 = 500 KB at 565/555), palette applied; owns the `Blend16` table |
| `CoverageCells` | same | a fixed pool of 16x16 cells on the 16 grid; a cell is 256 coverage bytes + fg/bg palette **indices** (so a palette switch recolours it) |
| `RgbPresenter` | same | `glyphDrawn()` stores or invalidates, `pixelWritten()` covers `putPixelOnDisplay`, `present()` composes the cells over the back buffer and copies to the screen |
| `GfxMgr::glyphToScreen` | `engines/agi/graphics.cpp` | the single funnel of both glyph paths |
| `GfxMgr::presentDisplayRect` | same | every copy of the display to the screen (CLUT8: the unchanged `copyRectToScreen`) |

Rules (each one has a unit test in `test/engines/agi/rgb_screen.h`, 31 tests):

- The CLUT8 display keeps the 1 bpp **stencil** of every glyph, exactly as before; the cell is an overlay that is composed when its rectangle is presented.
- Invert (the menu highlight, XOR) stores coverage `255 - c`; the greyed pattern (OR) stores 255. `effective()` folds both; `stencilPixel()` is the one stencil rule.
- **Invalidation**: every display writer drops the cells it overwrites (`clearDisplay`, `render_Block`, `drawDisplayRect`, `putPixelOnDisplay`, AGI's own 8x8 font). Overlap by one
  pixel drops the whole cell, and the display's own pixels then show. A glyph off the 16 grid (a SystemUI string) is not kept: its stencil shows.
- `setPalette` on RGB presents the whole display (removing that would need a 256 KB CLUT8 shadow).
- The pool is allocated once at `create()` (no malloc per glyph: DOS allocates nothing under `cli` and does not fragment). A used-up pool makes `store()` return false (the stencil
  shows) and is counted in `poolMisses()`. `create(w, h, fmt, poolCells)`: 0 means one cell per grid position (1000 for 640x400); a smaller number is the budget option (there is no
  INI key for it yet, see section 4).
- If the RGB back buffer or the cell pool cannot be allocated (a small DOS machine that opted into RGB), `initVideo()` no longer stops with an error: it warns, asks for a CLUT8 screen again (`initGraphics()`), tells the text (`setScreenFormat`, which rebuilds the 1 bpp chain; `test_textFallsBackToClut8WhenTheRgbBufferCannotBeHad`) and runs on CLUT8. `RgbPresenter::create()` leaves nothing half-created on failure (`test_aFailedCreateLeavesNothingActive`). The re-`initGraphics()` itself, on a real small DOS machine, is **not tested** (manual only).
- `auto` looks at every face the map DECLARES in `[fonts]` (`anyCoverageFace`), not only the faces of the chain that will be used: a map that declares an AA face but uses only 1 bpp faces still gets an RGB screen (about 0.76 MB, no visible gain). SCI and SCUMM behave the same.
- A failed `rebuildFor` (screen-format change) keeps the old target and says so.

## 3. Memory (measured)

Native: 500 KB back buffer + pool of 1000 cells x (258 + 4) B = 256 KB + grid 4 KB: about 0.76 MB (the engine logs `RGB back buffer 500 KB, text cells 259 KB`).

DOS, QEMU 8.2.2 pentium2 with `-m 64` (the DPMI host sees `phys_total=14848` KB, 14.5 MB), FreeDOS, CWSDPMI, AGI.EXE built from the engine tip, GUI compiled in, the pack started through PLAY.
All values `dpmi_free` in KB from the backend's `DOS: memory` lines; "AGI init" is read around `GfxMgr::initVideo` by a **temporary, uncommitted** `DOS::logMemInfo` pair (the committed engine has no
such call):

| Run | engine start | first frame (320x200 loading screen) | AGI init, before RGB create | after RGB create |
|---|---:|---:|---:|---:|
| old pack (1 bpp NEODG16), default CLUT8 | 9,700 | 7,908 | 7,008 | 7,008 |
| new pack (paired map, 2 AA faces declared), default CLUT8 | 9,700 | 7,944 | 7,052 | 7,052 |
| new pack, `render_target=rgb565` (opt-in) | 9,700 | 7,880 | 6,380 | 5,868 |

- The two AA faces declared in the new pack cost nothing on the default CLUT8 run: `test_clut8RunNeverOpensDeclaredAaFaces` shows the pick succeeds with the AA files absent. (The new pack shows
  44 KB more free than the old one at AGI init, but 36 KB of that is already there at the first frame, before AGI starts; it is not explained by the 1 bpp chain and is not claimed as a saving.)
- `probeBpp` reads the face's index tables (cmap, metrics, jamo and glyph-offset tables) and allocates a transient 64 x 1,032 B block cache; nothing is kept (`test_probeBppKeepsNothing`: 3,156 of
  12,248 bytes read on the fixture face). It is not "header only".
- RGB565 opt-in versus the CLUT8 default, **within the same run pair**: 1,500 KB (RGB: 7,880 -> 6,380 before create) against 892 KB (CLUT8: 7,944 -> 7,052) = **608 KB more for the video mode** (a 614,400 B
  window plus the 512,000 B `_screen`, the backend's `locked 614400 + 512000` line, against 250 + 250 KB on CLUT8), and then **512 KB at `create()`**: 1,120 KB in all. (The 1,184 KB difference of the
  "AGI init" columns also contains 64 KB that differ at the first frame, before AGI.)
- What `create()` allocates on DOS (`dos-heap.cpp`): the back buffer `calloc(640*400, 2)` = 512,000 B, above `kLargeBlock` (262,144 B), so its own DPMI block, fully written and charged; a 1.6 KB blend
  table; the grid (4,000 B) and the free list (4,000 B, written at once); and the pool, `malloc(1000 x 258)` = **258,000 B, which is below `kLargeBlock` and so lives in the sbrk heap and is not written at
  `create()`**. That is why only about 514 KB is charged. Whether CWSDPMI really commits untouched sbrk pages lazily, or the pool is carved from sbrk space that was already committed, is **not proven**; and
  once a cell is used its page stays charged for the process's life (the sbrk heap never shrinks). The placement is fragile: one more byte a cell (263 B) or a bigger pool crosses 262,144 B and makes the
  pool a charged DPMI block, so `static_assert` in `rgb_screen.cpp` pins it at build time; `test_defaultPoolStaysUnderTheDpmiLargeBlockThreshold` only checks the size the pool reports (it cannot fail on its own: the `static_assert` fires first). Worst case, whole pool touched: 5,868 - 259 = 5,609 KB free after init,
  against the port's gate of 2,048 KB.
- The reference machine of the DOS README is 16 MB (`a 16 MB machine ran every measured game without swap`), the rig measured here is `-m 64` (14.5 MB visible). A QEMU `-m 16` on this image gives the DPMI host
  `phys_total=2560` KB and `dpmi_free=0`, so a small QEMU machine was not a usable stand-in for 8 MB: the 8 MB statement is arithmetic. On an 8 MB PC (about 6.5 MB for the DPMI host) the engine start would
  leave about 1.5 MB, below the 2.7 MB AGI CLUT8 itself uses between engine start and AGI init above, so the limit there is the engine, not the RGB path.
- The 640x480 line-repeat mode is what QEMU's std-vga offered (`DOS: mode 640x480 RGB565@2 (line repeat from 640x400)`). `chooseMode` (`dos-modes.h`) prefers an exact 640x400 mode, so a VBE BIOS with 640x400x16
  gets a different (smaller) video cost: the 608 KB figure is for the line-repeat case only.
- DOS CLUT8 face cache: AGI's face cache budget is now `hires_text_whole_kb` (DOS default 64 KB) instead of the cache default of 256 KB, as SCI and SCUMM have it. A face file of 64-256 KB, such as the old
  packs' `NEODG16.SVF` (133,720 B), is therefore **streamed** (its tables plus a 65 KB block cache, per the DOS README's face table) instead of loaded whole. Estimated effect on AGI CLUT8: about 130 KB less
  resident minus the tables and cache, i.e. roughly 50-60 KB less memory, paid with per-glyph file reads the first time a glyph is drawn (not measured; the old-pack run above already used this engine). When
  comparing with the shipped engine (E1), which loaded it whole, keep this in mind.

Speed: QEMU's TCG pentium2 is not a speed reference. What exists: the loading screen's game frame came 3,628 / 3,521 / 4,151 ms after main (old CLUT8 / new CLUT8 / new RGB565 opt-in);
the menu and the status line appeared in the screenshot taken 6-8 s after the key, so no slowdown was visible, but **the time to draw a menu or a text screen was not measured**.

## 4. The cell pool on DOS (proposal, not implemented)

0.76 MB is not too much for the 16 MB reference (above), and it is paid only on RGB opt-in (DOS default is CLUT8); the pool part (259 KB) is probably not charged until cells are used (unproven, above). The demand is far below the pool: the inventory screen holds 48 cells of ink,
a message box or the About box a few dozen; only a full-screen text page approaches 1000. So:

- The engine now warns once when the pool runs out (`poolMisses()`), so a too-small pool is visible.
- Keep `poolCells = 0` (one per grid position, 1000) as the default everywhere. Overflow is graceful (the stencil shows), but a mixed AA / 1 bpp look on the overflowing cells is a
  visible change, which is why the full pool is the default.
- If a real-PC measurement shows eager page commit (another DPMI host), add `hires_text_cells` (uint, `0` = auto = 1000, clamp 64-1000) as a `hires_text_*` key read by AGI, with
  `[dos]` default 512 (about 130 KB saved) and a once-only log line when `poolMisses()` is non-zero. It needs the key row in `hires_options.cpp`, the defaults tests in
  `test/graphics/hires_text_hires_options.h` / `hires_text_hires_defaults.h` and the table in `hires-map-v3.md` (section 6). Not done: the evidence above does not call for it.

## 5. The golden guard (`tools/korean/agi_golden.py`) and its limits

```
python3 -I tools/korean/agi_golden.py check  --bin BUILD/scummvm [--target clut8|auto|rgb565]     # 1 bpp pack, CLUT8 goldens
python3 -I tools/korean/agi_golden.py check  --aa --bin BUILD/scummvm --game NEW_PACK/GAMES/LSL1AGI --data EXTRA   # the AA map, natively recorded rgb565 goldens
python3 -I tools/korean/agi_golden.py check  --aa --target auto ...                                 # render_target unset: must resolve to RGB565 and match the same goldens
python3 -I tools/korean/agi_golden.py record --aa ...                                              # re-record the AA goldens (3 runs per set)
python3 -I tools/korean/agi_golden.py gallery --bin ... --target rgb555 --out DIR                  # frames of any target for looking at
python3 -I tools/korean/test_agi_golden.py                                                         # the comparison code and the goldens' consistency (18 tests)
```

- Native Xvfb + xdotool + ScummVM's Alt+S screenshot, synchronised on the engine's "Running AGI script" line, then Returns until Lefty's anchor shows. Two sets (SCREENS, TYPING),
  each from its own start; a set passes when **one run** matches **all** its frames; 3 attempts at most per set (more is FAIL); every run's `run.log` must carry the
  `AGI screen format` line of the target asked for.
- The CLUT8 goldens (`testdata/agi-golden/`) are compared exactly, on rgb565 against the golden expanded to 565. The AA goldens (`testdata/agi-golden-aa/`, 12 frames) are **not**
  derivable from the CLUT8 ones; they are recorded on rgb565 from the new pack and compared exactly. They hold the menu highlight (`menu`, `menu-down`, `menu-up`: the XOR path), the
  status line, About box and its restore, the inventory text screen, the typed Hangul input line, its erasure, and the reply box over the picture.
- The AA goldens are recorded from the code under test: they pin regressions, **not correctness** (the blend and the cells are proven by the unit tests; once they were compared against the
  independently recorded CLUT8 goldens, with differences only inside Hangul glyph cells of text rows). Their inputs (pack, shared faces) are hashed in `MANIFEST.tsv` and described in
  `testdata/agi-golden-aa/INPUTS.md`.
- It kills the hook-removal mutants: with the AA goldens, `render_Block` hook removed fails `inventory`, `input-hangul`, `reply-box`; `drawDisplayRect` removed fails `about` and
  `about-closed`.
- Limits, stated plainly: the title and thank-you frames are `nondeterministic` (the intro runs on the game's clock); the first 5 input-line cells (x < 96) are not pinned (control-key echo
  glyphs); the typing set flakes under host load (each failed run in the recording was a different single frame; the final check passed on the first attempt); the inventory did not open
  in some runs (`open_inventory` retries; one of the first AA recording runs and one gallery run missed it, which collapsed the mask to 6% of the screen until the record was repeated); the neon sign and a
  passing cat are outside the pinned places; no debug socket and no event recorder in the build, so key timing is not deterministic.
- **Not covered: a greyed menu item.** No LSL1 menu item is greyed in the places the script can reach without playing (the `menu`, `menu-down`, `menu-up` frames show the highlight only);
  the greyed OR-path (coverage 255) is covered by the unit tests only (`test/engines/agi/rgb_screen.h`).
- `rgb888`: the native SDL surface does not offer it, the engine falls back to RGB565 and logs the target actually used (`for render target rgb565`); `gallery --target rgb888` therefore
  produces RGB565 frames. `rgb555` is an `ARGB1555` surface and was run (identical to rgb565 within 5-bit rounding).
- F2 of the review (the funnel's `glyphDrawn` call removed) survives as an equivalent mutant: no cell is stored, so the output equals the pre-A2 stencil.

## 6. PATCHES.md rows

`ko/04-agi` (`rgb_screen.*`, `graphics.*`, `hirestext.*`, `agi.cpp`) and `ko/01-core` (`agi_golden.py`, `testdata/agi-golden*`): see `PATCHES.md`.
