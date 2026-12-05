# P8: `cell=`, `align=`, `scale=`/`hires_text_scale` and `advance=game`, implemented

Branch `ko/map-keys` (worktree `~/work/scummvm-2026.4-korean-mapkeys`), from `ko-2026.4` at `49931e01cdf`. Owner decision
2026-12-05: "cell=, align=, scale=/hires_text_scale and advance=game must be implemented properly". Before this branch the four
keys were parsed and ignored (`hires-map-v3.md` section 7, findings 1-3). This document fixes their meaning per engine (written
before the code, amended where the engine runs showed a rule was wrong: the fit rule and the clamps of section 3), then records
what was built and measured (section 6 on). Scratch: `~/work/tmp/mapkeys` (builds, golden dump, maps, runs, mutation scripts).

## 1. Terms

- **Plane factor P**: hi-res pixels per game pixel of the surface the text is drawn on. Structural in all three engines: SCI
  `SciHiResText::kScale = 2` (the upscaled driver), SCUMM S2 `_textSurfaceMultiplier = 2`, AGI the 640x400 display of a
  320x200 text grid. P = 2 everywhere.
- **Text scale S** (`[render] scale=`, setting `hires_text_scale`, which wins): text pixels per game pixel. `auto` = 2 for a game
  of at most 320x240 (every SCI, SCUMM and AGI game here), else 1 (`resolveScale`).
- **Face multiplier m = P / S**: plane pixels per face pixel. S = 2: m = 1 (a face pixel is a hi-res pixel, as before);
  S = 1: m = 2 (a face pixel is a game pixel: the face is drawn pixel-doubled, the look of a 1x Korean font).
- **Chain factor**: `size=` (text px of the chain's tallest cell, default that cell) times m over the tallest cell:
  `num/den = size * m / tallest`, reduced, each 1..16 (an exact `size=` that cannot be kept warns, as before).
- **Game cell**: the box the engine's own layout gives a character. SCI: the line, `game font height * P` rows, the
  character's width at the pen. AGI: the 16x16 cell of the text grid. SCUMM S2: upstream's 1x cell times 2 (width: the
  glyph's own 1x width; height: `max(korean.fnt height, glyph height)`).
- **Face line F** = ascent + descent of the id's chains after the chain factor.
- **Game baseline B**: the row under the ink of the game font's `H I E X Z 0` (the most common such row; jamo's
  `bitmapFontBaseline`), times P, below the cell top. SCI: the font resource (`GfxFontFromResource::getInkBottom`, new);
  AGI: its 8x8 font; SCUMM: the charset of the id (its glyph y offset included). Unknown (no such glyph has ink) -> -1.

## 2. Defaults (keys absent): today's frames

Today every engine draws the face's line **centred** in the cell and **keeps it whole where its layout can grow** (SCI: line
height `max(game, ceil(F / P))`); the parser's documented defaults (`cell=game`, `align=game`) were never what the code did.
So the defaults become **`cell=glyph`** and **`align=cell`** (with `advance=font`, `scale=auto` as before). With these defaults
every engine computes exactly what it computed before (proved by the golden dump and frame diffs of section 7). The shipped maps
already say `cell=glyph align=cell` on most SCI ids.

## 3. Semantics per key

### `cell=glyph|game`: which box wins when the face's line and the game cell differ

| | `glyph` (default): the glyph is kept whole | `game`: the game cell is kept |
|---|---|---|
| SCI | the line grows: height `max(game, ceil(F / P))` (and `ceil((B + descent) / P)` with `align=game`) | height = the game font's; the face's ink is cut to the line's rows |
| AGI | the grid cannot grow: a chain whose **ascent** or widest cell is over 16 px is **scaled down** to the largest fraction num/den (each <= 16) with which its line and widest cell fit 16, one note per id | the face keeps its size, cut at the 16x16 cell (the old AGI behaviour: a 24 px face loses rows) |
| SCUMM | upstream's layout cannot grow: a chain whose **ascent** is over the box height (2 x korean.fnt height) is scaled down until its line fits, one note | the face keeps its size, cut at the box (and its shadow margin), as before |

Why the ascent and not the line (changed after the first engine runs, section 7): the shipped MI1 map has faces whose line is one or
two rows taller than their charset cell (`PAPLB18A` 20 in 18, the credits face 25 in 24). The engine always drew them at full size,
top-aligned, losing at most a descender row; fitting the line scaled them by 10/11 and 15/16, a visible change of a shipped pack.
A chain whose body (ascent: all of a Hangul syllable) fits keeps its size; only one whose body does not fit (a 24 px face in AGI's
16 or MI1's 16-18 px cells: fragments before) is fitted.

In every engine the ink is cut to the cell rows (SCI: the line; AGI: the stencil; SCUMM: the box): with `glyph` and `align=cell`
the face lies inside them, so the cut changes nothing.

### `align=cell|font|game`: where the face's baseline goes in the cell (then `shift=` is added)

- `cell` (default): the face's line centred: `baseline = top + (H - F) / 2 + ascent` (C division, as SCI and AGI did; SCUMM keeps
  its clamp of a negative offset to 0).
- `font`: the face's own line top on the cell top: `baseline = top + ascent`.
- `game`: the face's baseline on the game font's: `baseline = top + B`. B unknown: `cell`, one note.
- With `cell=glyph` the glyph stays whole: SCI moves a game baseline above the face's ascent down to it (the line grows only
  downwards); AGI and SCUMM move the baseline into the cell (`keepInside`: MI1's credits charset has its baseline at the bottom
  of the korean.fnt cell, and a 12 px face on it lost its descent rows to the box in the first run).

### `scale=1|2|auto` and `hires_text_scale`

- SCI: honoured. S = 1 multiplies the chain factor by 2: a 16 px face is 16 game px tall (32 hi-res), pixel-doubled; widths and
  line heights follow the face as always (`ceil(advance / P)`), so boxes double. S = 2: as before.
- AGI: only 2. AGI's text grid is 8x8 game px; 1x text would be an 8 px face. `scale=1` warns once (`AGI draws hi-res text at
  scale 2 only (16x16 cells)`) and draws at 2.
- SCUMM S2: only 2 (`_textSurfaceMultiplier = 2` is S2 itself; the 1x Korean text is upstream's `korean.fnt`, `hires_text=false`).
  `scale=1` warns once and draws at 2.

### `advance=font|game|cell` (and `advance.<spec>=`)

- SCI: the pen's travel, so the layout and the line breaking follow it (`GfxFontHiRes::getCharWidth` is what `GfxText16` and
  `TextLayout` measure): `font` the face's advance, `game` the game font's width of that character when the game font has a
  glyph for it (width > 0; SCI fonts have no Hangul, so a Hangul syllable keeps the face's), `cell` the chain's widest cell; in
  low-res px `ceil(hi-res / P)`.
- AGI and SCUMM: the pen is the game's (AGI's fixed grid; SCUMM's upstream layout, S2 changes only the pixels): the key decides
  the width the glyph is **centred in** inside the cell: `font` the face's advance (as before), `game` the game cell's own width
  (the glyph starts at the pen, where the game's glyph starts), `cell` the chain's widest cell.
- The original-font metrics reach `HiResFontSet::getAdvance(cp, original)` through `HiResOriginalFont` objects: SCI an adapter
  over the game's `GfxFont` (widths times P), AGI the 16 px cell, SCUMM the charset's 1x width of the character times 2.
  `HiResOriginalFont::getAdvance` returns -1 for a character the game font has no glyph for.

### `size=` and `shift=` (unchanged)

`size=` is in text px: at S = 2 a hi-res px, at S = 1 a game px. `shift=` is hi-res px down, after `align=`.

## 4. Small spec gaps fixed with this branch

5. An explicit `hires_text_map` whose `[font]` or a `[font.N]` face value has no face on disk is refused like an auto-picked
   one (`hires_text_map X: face Y is missing`); the engine falls back to its default map.
6. A `[fonts]` name repeated in one section warns (`'x' repeats a face name of this section; the later line wins`); a qualified
   section that replaces a name (`[fonts:clut8]`) does not. A face that appears twice in an id's chain after `same` is expanded
   warns (`font N: face x is in the chain twice; the second is never used`).
7. The AA-on-CLUT8 warning is given once per font id (each id names itself), not once per engine run.

## 5. What does not change

Line breaking, box sizes and every frame of a map that does not set the four keys; DOS memory (no new per-glyph buffer; the
fit and baseline are computed once per id).

## 6. What was built (commits on `ko/map-keys`)

| Commit | What |
|---|---|
| `78a49e3d384` | `graphics/hires_text/placement.{h,cpp}` (pure arithmetic), `HiResBuildParams`, `HiResOriginalFont::getAdvance` -1, defaults `cell=glyph align=cell`, gaps 5 and 6, core tests |
| `f90507709fc` | SCI: `GfxFontHiRes` reads cell/align/advance, `SciGameFontMetrics`, `GfxFont::getInkBottom`, scale, per-id AA warning (gap 7) |
| `239e38d3485` | AGI: fit, align (`setGameFont`), advance, scale warning |
| `8598e1c2eb2` | SCUMM: fit (`setCellHeight`), align (charset baseline), advance, scale warning, per-charset AA warning |
| `ea870d82dc6` | after the engine runs: `needsFit` (ascent), `keepInside`, SCI baseline clamp, SCI debug line |
| `18fc7c5726a` | the fit note names a height-only cell as `N px` |

Upstream files touched: `graphics/module.mk`, `engines/sci/graphics/scifont.{h,cpp}`, `engines/agi/agi.cpp`, `engines/scumm/charset.h`
(rows in `docs/korean/PATCHES.md`).

## 7. Evidence

**Defaults unchanged, at the text level (golden dump).** A local test (not committed: `~/work/tmp/mapkeys/golden/`) renders, with the
engines' own classes over the disk files, every shipped pack map (13 SCI games x their `hires*.map` + the harness `DATA\*.MAP`; LSL1 AGI;
MI1, MI2, DOTT, Indy 4, Loom x `HIRES*.MAP` + harness maps), every target (clut8, rgb565, rgb888), every font id / charset, a 60-character
sample (Hangul, Latin, digits, punctuation, U+2026, U+00B7, a hanja), hashing every plane pixel (SCI `GfxFontHiRes` widths, heights and
plane; AGI 16x16 stencils; SCUMM glyph layers with and without the outline) - built once from `49931e01cdf` and once from this branch:

- AGI: 2 of 2 lines identical. SCUMM: identical except the explicit `HIRESTTF.MAP` runs (156 lines: their TTF faces are not on disk; gap 5
  now gives the engine's map instead of no faces). A second pass with `setCellHeight` (the fit) on every charset of the 5 games: no fit
  note, every hash identical.
- SCI: every **RGB** line (506) identical. CLUT8 lines differ only for maps whose clut8 sections say `align=game` (LB2, QFG1, QFG1EGA,
  QFG2, PQ2, LSL2, SQ4, Camelot, LSL1 font 19: the faces move onto the game font's baseline, the key taking effect) and for the explicit
  `hiresttf.map` runs (gap 5). Maps without those keys (KQ1, KQ4, LB1 and every RGB preset): identical.

**Defaults unchanged, real engine (Linux native, Xvfb).** The shipped packs with no extra keys (KQ1, LB2, LB2 `render_target=clut8`,
LSL1 AGI, MI1, DOTT), 3 shots each, base binary three times, branch twice (`mapkeys-def-*`). The frames are timing-dependent (animation,
palette fades; base against base: 0 to 248,000 px), so the proof is the text: KQ1 title buttons and status line, LSL1 status line: 0 px
differ; MI1 credits frame: 0 px against `base3`; DOTT frame 1: 0 px against `base1` and `base2`; LB2 frame 1 and LB2 clut8 frame 2: 0 px.

**The keys, real engine** (purpose-built maps, `~/work/tmp/mapkeys/maps`, base binary vs branch, montages viewed):
`mapkeys-agi-status.png` (LSL1 status line: `A24` fragments -> whole, `A24game` = the old cut, `A12font` up, `A12game` on the digits'
baseline, `A12adv` at the pen, `Ascale1` = default), `mapkeys-scumm-credits.png` (MI1 credits: `M24` mangled -> whole, `M24game` cut,
`M12font`, `M12game` whole on the charset baseline, `M12adv`, `Mscale1` = default), `mapkeys-sci-box.png`, `mapkeys-sci-align.png`,
`mapkeys-sci-status.png`, `mapkeys-K32-new-1.png` / `mapkeys-Kcellgame-new-1.png` (KQ1: box grows with `cell=glyph`; 12-row pitch and cut
glyphs with `cell=game`; `Kadvgame`: `0 of 158` in the game font's widths, the line laid out again; `Kaligngame` status line on the
game baseline; `Kscale1`: 2x glyphs, the box widens).

**Bugs found by the runs and fixed:** MI1 fit of shipped faces (`needsFit`), `align=game` past the SCUMM box (`keepInside`), SCI
`align=game` with a baseline above the face's ascent (KQ1 font 300: B 16 < ascent 20; the glyph tops went above the line).

**Tests.** Host `make test` (sci, scumm, agi, debug): 1196 tests (1166 before), 0 failures. New: `test/graphics/hires_text_placement.h`
(independent model: exact rationals by search, floor/ceil rounding, enumerations of 6,000+ cases), font_map/id_plan/map_pick/font_set
cases, SCI (cell, align incl. the clamp, advance=game, scale=1 pixel doubling), AGI (fit against an independent chain search, cut with
cell=game, align x 4, advance, scale), SCUMM (charset ink, align, advance, fit, scale, per-charset warning). Mutation check: 25
mutants of the new code (placement, font_set, SCI, AGI, SCUMM, id_plan, font_map, map_pick), 24 killed, 1 survivor equivalent
(`fitFactor`'s `p/q <= num/den` against `<`: num/den itself is only tried when it already fits, which returns earlier).

**ASan + UBSan** (`~/work/tmp/mapkeys/asan`, `--enable-asan --enable-ubsan`, `-fno-sanitize=vptr` appended as in P5 for the AGI test
link): the whole runner OK, 0 `runtime error`, 0 AddressSanitizer/LeakSanitizer reports (one leak of a new SCI test was found and
fixed in the test).

**DOS (QEMU, `-cpu pentium2`, 64 MB, the round 16 rig; stages built from `49931e01cdf` and from this branch with
`build-dos.sh` and the SDL3 prefix `~/work/tmp/p7/sdl3-r10/min`; the shipped v3 packs, default keys):**

| Game | Mode | first-frame `dpmi_free` KB base -> branch | Frames (base vs branch, `qemu-mapkeys-<game>-<base/new>-pentium2-*.png`) |
|---|---|---|---|
| KQ1 | 640x400 CLUT8 | 5440 -> 5432 | e: 0 px; a-d: only the walking Graham and the logo sparkle differ; the prologue box text identical |
| LSL1 AGI | 320x200 -> 640x400 CLUT8 | 8052 -> 8044 | all 5 frames 0 px (status line, the quiz box) |
| MI1 | 640x400 CLUT8 (S2) | 5096 -> 5056 | 5 of 6 frames 0 px (credits, lookout dialogue `안녕!`); b: the scrolling sky only |

The EXEs grow by 14.5 KB (SCI, SCUMM) and 11.5 KB (AGI); the engine-start `dpmi_free` drops by 8 (SCI, AGI) and 20 KB (SCUMM), the
first frame by 8 and 40 KB. No new warning in any log.

## 8. Not done

- No `cell=<w>x<h>` form: the spec's `game|glyph` is kept (a size in pixels would duplicate `size=`).
- `scale=1` is honoured by SCI only. AGI (fixed 8x8 game cell: 1x text would be an 8 px face) and SCUMM S2 (2x by construction;
  1x Korean is upstream's `korean.fnt` with `hires_text=false`) warn once and draw at 2.
- `advance=` cannot change the pen in AGI or SCUMM (fixed grid, upstream layout); there it only places the glyph in its cell.
- `align=game` for SCUMM was run on MI1's credits charset only; Indy 4's colons (finding 8) were not reached natively.
- The frame-level proof is per text region: whole frames of the native runs differ by animation and palette timing (base against
  base too); the text-level proof is the golden dump (not committed; it reads the packs from `~/work/tmp`).
- The CLUT8 presets of the SCI packs with `align=game` change on purpose (section 7); whether those maps should say `align=cell`
  instead is a harness/map decision for the owner (their RGB presets and every frame without the key are unchanged).
- DOSBox-X and 486 runs were not repeated; the native runs used the SDL surface backend only.
