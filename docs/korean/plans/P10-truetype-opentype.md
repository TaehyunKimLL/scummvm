# P10: TrueType / OpenType faces for the hi-res text (desktop, anti-aliased only)

Status: **plan; T0, T1, T2, T3a, T3b and T4 done; T5 next** (branch `ko-2026.4-ttf-impl`; T1 final code `718605054c4`, reviewed GO; T2 at `3ddb0382d19`, T3a at `26988f65cbc`, T3b at `4395c24fcaa` and T4 at `5caa269a1c3`, each after a two-lane review and its fixes), revision 9. Branch `ko-2026.4-ttf-plan` (worktree `~/work/scummvm-2026.4-ttf-plan`),
rebased onto `ko-2026.4` at **`c95649b761c`**. Revision 1 (2026-12-08) was cross-reviewed by two lanes (Claude Fable:
`~/work/tmp/p10-review/claude-fable.md`; agy: `~/work/scratch/review-lanes/p10-agy/out-r1.md`, section "Ranked Findings"); both said
approve-with-changes. Revision 2 (2026-12-09) addressed every finding (section 15 is the review log, with the rev 3 re-review
rows at its end). **The owner accepted every
proposal O-1..O-13 on 2026-12-15** (section 12 is the decided table). Revision 3 folds the decisions in and re-verifies every
citation against `c95649b761c`, which added the AGI RGB path (`engines/agi/rgb_screen.*`), `HiResFaceCache::probeBpp`,
`needsFit(..., align)` and the font-apply faces and maps (section 14 lists the changes). Every claim about the code cites
`file:line` at `c95649b761c`. Revision 4 (2026-12-15) addresses the rev 3 re-review (Claude Opus,
`~/work/tmp/p10-review/r3-opus.md`, verdict READY; section 16). Revision 5 folds in the second rev 3 lane (opencode,
verdict REVISE; section 17). Revision 6 folds in the T0 measurements and the T1 deviations and gate lessons
(`docs/korean/plans/P10-notes.md` on `ko-2026.4-ttf-impl`; review `~/work/tmp/p10-review/t1-opus.md`; section 18). Revision 7 records
T2 and the coordinator's decisions on its four open points (section 19; reviews `~/work/tmp/p10-review/t2-opus.md`,
`~/work/scratch/review-lanes/p10t2-ocd/out.md`). Revision 8 records T3a and the coordinator's decisions on its open points (section 20;
reviews `~/work/tmp/p10-review/t3a-opus.md`, `~/work/scratch/review-lanes/p10t3a-ocd/out.md`). Revision 9 records T3b and T4, the
coordinator's decisions on their open points, the measured memory and compose speed, and the Camelot outline finding (section 21;
reviews `~/work/tmp/p10-review/t3b-opus.md`, `t4-opus.md`, `~/work/scratch/review-lanes/p10t3b-ocd/out.md`, `p10t4-ocd/out.md`). Lines in `docs/korean/hires-map-v3.md` were cited at an earlier commit and some have moved
(`hiResFontKindBuilt` is now `hires_options.cpp:321-323`, not `:135`).

Owner scoping (2026-12-08): the TrueType/OpenType path is for the **non-DOS ports** (Windows, Linux, macOS, and the other
SDL/FreeType ports such as Android and iOS where it costs little), and it is **anti-aliased only**. DOS is out of scope: no DOS
FreeType build and no DOS memory work. DOS keeps its SVF and bitmap faces, and the same map files work there unchanged: TTF faces
are skipped, and the next face of the chain (or the next map) draws.

Owner rules this plan follows:

- A face derived from TrueType is **AA only**: it draws on the RGB targets (rgb565, rgb555, rgb888) **with blending on**. It never
  draws as a 1 bpp face: not on CLUT8, not thresholded on RGB (`blend=off`, O-13), and not on the 1 bpp text layers (FM-Towns 4-bit
  layer, `engines/scumm/hires_hooks.cpp:57-60`; AGI's CLUT8 cells, whose chain the AGI pick requires, `engines/agi/hirestext.cpp:83-86`).
  CLUT8 uses native 조합형/bitmap sources only. On desktop, 32-bit rgb888 is preferred where offered (`hires_options.cpp:403-409`
  already ranks rgb888 > rgb565 > rgb555).
- **No change to the shipped font assignments or presets.** P10 ships no new `defaults.ini` row and changes no pack map. The
  `hires_text_font=auto` order stays SVF -> BIT -> TTF (DESIGN decision 2, `docs/korean/DESIGN.md:582`).
- Font licences are not a selection criterion for the private packs, and game packs and data are private. The ScummVM tree itself
  still carries only OFL faces (`DESIGN.md:371-374`); the test font is self-made.
- Which game platform gets hi-res is decided per patch. P10 adds no routing.
- Native debugging must carry over to DOS: engines call the same `HiResFontSet` and pick API on every platform. There is **no
  `#ifdef USE_FREETYPE2` and no platform test in `engines/`**; the TTF code is compiled in or out inside `graphics/hires_text/`.
  T1 does change code that DOS runs (`font_set.cpp`, the pick, the three engine files). T1 therefore has a DOS gate (section 6,
  O-11: DJGPP build + one DOS smoke run), although P10 does no DOS TTF work.

## 1. What exists (ko-2026.4 at c95649b761c)

### 1.1 The hi-res text core reads SVF only

- `HiResFontKind` has `kHiResFontTtf` (`graphics/hires_text/hires_options.h:36`), and `hiResFontKindMap(kHiResFontTtf)` returns
  `HIRESTTF.MAP` (`hires_options.cpp:314-315`). But `hiResFontKindBuilt()` is true only for svf and bitmap (`:321-323`), so
  `hiResFontOrder()` drops ttf (`:325-335`) and `HIRESTTF.MAP` is never opened. `hires_text_font=ttf` only adds a note
  (`map_pick.cpp:101-102`). This is finding 4 of `hires-map-v3.md` (line 155).
- **There is no glyph-source interface.** DESIGN 5.2 item 5 (`DESIGN.md:356-358`) planned one; the built code uses the concrete
  classes:
  - `HiResFaceCache::get()` returns `SvfFace *`, keyed by `HiResFaceRef::key()` = the path (`font_set.h:80,96`,
    `font_set.cpp:46-78`, `font_map.h:62`). A non-SVF file warns `not an SVF v3 face` (`font_set.cpp:67`).
  - `HiResFaceCache::probeBpp(ref)` (new since rev 2, `font_set.h:82-86`, `font_set.cpp:80-89`) opens a face streamed, keeps
    nothing and returns its bpp, or 0 when the file is missing or **not an SVF** (`:86-87`). A TTF therefore probes as 0 today.
  - `HiResFontSet` holds `Common::Array<SvfChain *>` (`font_set.h:150`). `build()` makes one `SvfChain` per plan chain
    (`font_set.cpp:164-208`). The C `svf_chain` does the per-code-point fallback, scaling, missing advance and syllable cache
    (`svfchain.h:34-100`, `graphics/svf/svf.h:297-320`).
  - Drawing is one code point at a time: `drawChar()` encodes the code point to UTF-8 and calls `SvfChain::drawCoverage()` into
    `TextPlane::plot()` (`font_set.cpp:286-299`). Advances come from `SvfChain::getWidth()` of one code point (`:267-269`), so a
    code point no face has advances the chain's `missing_advance` (0 in every build; only tests set another value,
    `test/graphics/svf_test_util.h:49`, `svf_aa.h:81`).
  - Engines reach into the SVF objects: `set->getChain(c)->getFace(f)->getBpp()` (SCI `engines/sci/graphics/hirestext.cpp:167-171`,
    SCUMM `engines/scumm/hires_text.cpp:156-161`, AGI `engines/agi/hirestext.cpp:220-222`); `_faces->get(...)->getBpp()` in
    `anyCoverageFace()` (SCI `:144-150`, SCUMM `:133-139`); `_faces->probeBpp()` in AGI's `anyCoverageFace()` (`agi/hirestext.cpp:156-164`);
    `getChain(c)->has(cp)` (AGI `:276`, `:297`; SCUMM `:206`, `:270`).
  - Tests reach in as well: `test/graphics/hires_text_font_set.h:292, 320` (`getChain(i)->getScaleNum()/getScaleDen()`),
    `test/graphics/hires_text_shipped_maps.h:124-126` (`getChain(0)->getFace(0)->getStatus()`), `test/engines/sci/hirestext.h:113-119`
    and `test/engines/agi/hirestext.h:340-345` (both `chainBpps()`: `const SvfChain *c = set->getChain(...)`, `getFace(i)->getBpp()`).
- **The name `HiResFaceChain` is taken**: `struct HiResFaceChain` (the plan's chain of face refs) is at `id_plan.h:34-39`, and
  `font_set.h:34` includes `id_plan.h`. The new runtime chain is therefore called **`HiResSourceChain`**.
- **The target is resolved after the pick, against the map without target sections.**
  - SCI and SCUMM call `pickHiResMap` with no target qualifier (SCI `hirestext.cpp:69-71`, SCUMM `hires_text.cpp:74-76`). Then
    `resolveRenderTarget(options, &_pick.map, anyCoverageFace(), offered)` (SCI `:86`, SCUMM `:89`) and, in SCI,
    `resolveBlend(options, &_pick.map)` (`:89`) run on that untargeted map, and `loadTargetSections` reloads it with the target's
    sections (SCI `:91`, SCUMM `:92`). The backend can later give a less capable screen (`setScreenFormat`, SCI `:119-142`, SCUMM
    `:119-131`). `pickHiResMap` has no `offered` argument (`map_pick.cpp:69-71`).
  - `resolveRenderTarget` with `auto` already returns CLUT8 when the map has no coverage face **or the blend is off**
    (`hires_options.cpp:405-406`). So `blend=off` reaches an RGB target only with an explicit `render_target`/`[render] target`.
  - **AGI** (changed since rev 2) picks with `q.target = clut8` (`agi/hirestext.cpp:83-86`): a map whose CLUT8 chain is unusable is
    not taken. It then reads the map again **without** target sections (`loadUntargeted`), resolves the target (`:105-106`,
    `anyCoverageFace` with `probeBpp`, false when the backend offers no RGB, `:158-159`) and the blend (`:110`) on that map, as
    SCI does, and builds the RGB chain with `rebuildFor` (`:111-118`, `:166-181`), keeping the CLUT8 chain if that fails. Its
    `setScreenFormat` (`:232-249`) rebuilds for a less capable screen; a CLUT8 text never changes.
  - `hires-map-v3.md:49` states the blend rule: resolved against the map without target sections by SCI and AGI alike; a
    `[render:rgb] blend=` is not consulted.
  - SCUMM never resolves or stores a blend mode (no `_blend` or `resolveBlend` in `engines/scumm/hires_text.*`).

So "add a `TtfGlyphSource` behind the existing glyph-source interface" is not possible as stated. Phase T1 first builds the seam,
changing no pixel.

### 1.2 The plane and the blend are kind-neutral, except one fast path

- `TextPlane::plot(x, y, coverage, index)` keeps the larger coverage for the same index (`text_plane.cpp:44-52`); a FreeType 8-bit
  bitmap plots like an SVF cell.
- The RGB blend is linear in the stored sRGB values: `(dst * (255 - a) + src * a + 127) / 255` (`text_compose.h:57-58`,
  `text_compose.cpp:118-128`). The SVF path has no gamma step, and map v3 removed `gamma=` (`hires-map-v3.md:51`). CLUT8 stamps at
  coverage >= 128 (`text_compose.cpp:62-65`), and RGB with `blend=off` thresholds at 128 (`kThreshold`, `hires_options.cpp:425-429`).
- **The 16-bit fast path is tuned for 2 bpp.** `Blend16` (`text_compose.h:75-91`) has four slots chosen by `cov >> 6`, built for the
  85/170 levels of 2 bpp faces. Any other coverage rebuilds a slot (`text_compose.cpp:103-114`). 8-bit TTF edges (1..254) will
  miss nearly every pixel on rgb565/rgb555. The output is bit-identical to `blendPixel()` either way; only the speed is at risk
  (section 3.9).
- The SVF AA faces were baked by `mkfont.py` through Pillow's FreeType without gamma (svf-fonts-open `tools/mkfont.py:696-758` `render()`, at the pinned submodule commit `0a7f037`).
  Raw FreeType coverage through the same compose is therefore consistent with the SVF AA look, apart from hinting, quantisation
  and placement (section 8.2).

### 1.3 ScummVM's own FreeType code

- `graphics/fonts/ttf.cpp` (1161 lines, `#ifdef USE_FREETYPE2`): a private `TTFLibrary` singleton (`:100-160`; its `loadFont`
  already takes a `face_index`, `:133`), and `TTFFont` with an **unbounded** `HashMap<uint32, Glyph>` cache (`:200-207`). `TTFFont`
  eagerly rasterises all 256 Latin-1 glyphs at load (`:383-393`), uses the `ceil` of the hinted advance (`:830`), takes
  ascent/height from `size->metrics` (`:345-349`), sizes by points and DPI (`:305`), and offers render modes normal, light, mono
  and normal + mono grid (`ttf.h:45-67`, `ttf.cpp:318-339`). It supports stem darkening as an option (`:291-300`) and only the
  legacy `kern` table (`:577-605`). Its glyph images are private, and `loadTTFFont()` takes no face index (`ttf.h:107`). Its
  handling of a negative bitmap pitch (`ttf.cpp:875-879`: `src += (rows - 1) * srcPitch` with the negative pitch, then walk
  forward) starts `(rows - 1) * |pitch|` bytes **before** `buffer`. FreeType's own code takes `buffer` as the start of the memory
  in both flows, with the bottom row first when the pitch is negative, so the top row is at `buffer + (rows - 1) * |pitch|`
  (FreeType 2.13.3 `src/smooth/ftgrays.c:2018-2023`: `origin`, the bottom-left, is `buffer` for a negative pitch;
  `src/base/ftbitmap.c:96-119` copies the same way). FreeType's renderers produce a positive pitch, so the path is not reached in
  practice. Either way P10 writes its own pitch handling (3.2) and does not copy this one.
- `loadTTFFontFromArchive()` (`ttf.cpp:950-990`) looks for members in `fonts.dat`, then `fonts-cjk.dat`. When `fonts.dat` is
  missing it returns early, because `makeZipArchive(nullptr)` fails (`:961-964`), and never tries `fonts-cjk.dat`. It also checks
  only one extrapath. `dists/engine-data/fonts-cjk.dat` (38 MB) holds `NotoSansKR-Bold.otf` (2,334,176 bytes, CFF outlines).
- There is **no HarfBuzz** in the tree. FriBidi is optional and off in the native build (`~/work/tmp/nat-ko2026/config.mk:128`;
  `USE_FREETYPE2 = 1` at `:119`).
- The `jamo` branch had a `TtfGlyphSource` (`git show jamo:graphics/hires_text/glyph_source_ttf.h`). It is prior art to read, not
  code to port, because its interface (`row(cp, y)` with a fixed stride) no longer exists.

Conclusion: P10 does not reuse `TTFFont`. It writes a small FreeType face class in `graphics/hires_text/` and leaves
`graphics/fonts/ttf.*` untouched.

### 1.4 Where FreeType is built

| Port | FreeType | Source | Status for P10 |
|---|---|---|---|
| Linux (SDL) | system libfreetype, autodetected (`configure:187`, `:6828`) | native build `USE_FREETYPE2 = 1` | primary dev/test platform |
| Windows (SDL) | `vcpkg.json` lists `freetype`; the CI baseline pins vcpkg's port at 2.13.3 (T0, read from source; P10-notes 1) | not run | target; the run-time version is a **T5 item** |
| macOS | static `libfreetype.a` (`ports.mk:485-486`) | code | target, build if a host exists |
| Android, iOS/tvOS | dockerized-bb toolchains build `helpers_package(freetype)` from a Debian trixie source (2.13.3 inferred, P10-notes 1) | not run | best effort; the version is a **T5 item** |
| libretro | `USE_FREETYPE2` when its deps provide it (`backends/platform/libretro/dependencies.mk:429-435`) | code | best effort |
| DS (`configure:3872`), Atari (`configure:4350-4364`), other ports without FreeType | `_freetype2=no` | code | SVF only |
| DOS (DJGPP) | `--disable-freetype2` (`backends/platform/dos/build-dos.sh:179`) | code | **out of scope**: SVF/bitmap only |

### 1.5 The shipped HIRESTTF.MAP files (harness, private)

`~/work/scummvm/harness/dos/release/*/HIRESTTF.MAP` (harness `2c8ba56`): after the font-apply round, **only `lb1` and `camelot`**
have one. Rev 2 counted 9 (harness `9ee72a5`); the font-apply builders dropped the others, because their new faces have no TrueType
source in the ttf-ko1 pack (`build_sci_lsl2.py:57`, `build_sci_lsl1e.py:62`: `MAPS = ("HIRESVF.MAP", "HIRESBIT.MAP")   # no
hiresttf.map: its faces are not in the TTF pack (font-apply D12)`; `game_maps.py:378` prints `no TrueType source for every face; no
HIRESTTF.MAP`). AGI (`build_agi_lsl1.py:44`) and the S2/UTE packs ship no TTF map either.

- `lb1` and `camelot` use `[fonts] ko=data:hires_text/fonts/nanumgothic/NanumGothic-Bold.ttf`,
  `batang=data:hires_text/fonts/gowunbatang/GowunBatang-Bold.ttf` and `cjk=data:NotoSansKR-Bold.otf` (`lb1/HIRESTTF.MAP:19-23`). Their
  chains are `ko,cjk` or `batang,cjk`, with `size=18` on the message ids.
  - The bare `[font]` and `[font.0]` have **no `size=`**.
  - There is no `missing=`, and no `[load]` or `[preload]`.
  - They use `range.basic-latin=same` and `advance.basic-latin=font`.
  - LB1 has five ids (1, 4, 8, 40, 41) with `batang,cjk` at 18.
- They are generated by `game_maps.py ttf_map()` (`:242-`) from `TTF_FACES` (`:194-`), skipping the faces of `NO_TTF` (`:206-209`).
  The **ttf-ko1** pack (`build_font_pack.py`) copies svf-fonts-open `ttf/` (except `candidates`) to `hires_text/fonts/<family>/`.
- File sizes: nanumgothic 4.0 MB (Bold 2.07 MB), gowunbatang 7.9 MB (one 8.2 MB file), galmuri 11 MB, nanummyeongjo 3.0 MB,
  nanumpenscript 3.1 MB, blackhansans 1.0 MB. Two are variable fonts: ebgaramond 0.8 MB (`EBGaramond-VF.ttf`) and caveat 0.4 MB
  (`Caveat-VF.ttf`). Also coustard 0.1 MB and neodgm 0.6 MB.

Two problems P10 must handle **without changing the maps**:

1. `data:NotoSansKR-Bold.otf` is not a loose file. `HiResDiskFiles::locate()` searches the extrapaths, `DATA_PATH` and `SearchMan`
   (`hires_files.cpp:87-100`), and `fonts-cjk.dat` is a zip that is not in `SearchMan`. Today the `cjk` fallback is never found
   (section 3.6).
2. Wherever TTF cannot draw (CLUT8, `blend=off`, the Towns layer, a build without FreeType), every chain of the two ko/batang/cjk
   maps is TTF only. The pick must pass over such a map so that the next kind (svf) draws (section 3.5).

### 1.6 How the SVF AA faces relate to the TTF files

`tools/build/faces.tsv` in svf-fonts-open records the bake recipes, for example:

- `dos/NGOTB16.SVF` = `mkfont NanumGothic-Bold.ttf --size 16 --cell 16 --width 16 --bpp 2 --ascent 14 --clip-cell` (`faces.tsv:62`)
- `dos/GBATB17.SVF` = `GowunBatang-Bold --size 17 --cell 16 --bpp 2 --ascent 15 --clip-cell` (`:16`)

How `mkfont.py` bakes. The lines are those of svf-fonts-open **`0a7f037`**, the commit `dists/svf-fonts-open` is pinned to in this
tree (`git ls-tree HEAD dists/svf-fonts-open`); the font-apply faces were baked with it. It contains `15b4554` and `313e8a0`
(2026-12-06), which changed the ascent rule.

- It opens the font with Pillow `ImageFont.truetype(path, size, index=...)` (`mkfont.py:547`), which is a FreeType pixel size
  (em = size px).
- It rasterises with FreeType's default AA (mono only with `--mono-hint`, `MONO_HINT` `:528-531`, `fontmode "1"` `:738-739`).
- It places each glyph with a **horizontal nudge** `dx` (`render()`, `:696-758`; the `dx` code `:718-731`). The glyph shifts right
  by `-min(0, left)` and is pulled left when `right + dx > cell_w`. This applies even with `--clip-cell`; that option only switches
  off the vertical nudge (`:721`).
- It rounds advances with Python `round()` of `getlength()` (half to even, `font_advance()`, `:667`).
- Without `--ascent`, the ascent comes from `choose_ascent()` (`:508-517`) and `choose_ascent_from()` (`:445-482`):
  - Inputs: Pillow `getmetrics()` (ascent and descent **both positive**); the **Hangul box** of `PROBE_HANGUL = "한글뷁꽃흙읾"`
    (`:434`, `hangul_box()` `:502-505`); and the probe box of `PROBE_CJK = "한글AQg"` (`:431`). Both boxes come from
    `probe_box()` (`:486-500`): each character is drawn alone the way the bake draws it (`ink_box()`, `:761-783`, the AA renderer
    unless `--mono-hint` at 1 bpp), and a character whose image equals the `.notdef` image is **skipped**. When the face draws no
    Hangul, the probe box is Pillow's whole-string `getbbox("한글AQg")` (with `.notdef` counted), and a `--latin` bake uses
    `AQgjy` (`:432`) the same way.
  - Rule: if `ascent + descent <= cell`, the font's ascent. Else, for a Hangul set with a Hangul box: centre the union of the probe
    and Hangul boxes if it fits; else centre the Hangul box if it fits; else put the Hangul top at the cell top (clamped to
    `[1, cell]`). Without a Hangul box: centre the probe ink box if it fits; a Latin set puts the capital top at the cell top; else
    `cell - descent` (the old rule).
- Pillow here is 10.2.0 with FreeType 2.13.2 and raqm available. The system FreeType is libtool 26.1.20 (2.13.x).

The old rule (svf-fonts-open `ed5c41a`, whole-string box with `.notdef` counted, no Hangul box) and the current one differ for
fonts whose line is taller than the cell. Measured by the rev 3 review with Pillow 10.2.0 / FreeType 2.13.2
(`~/work/tmp/p10r3-review/asc.py`):

| font, px, cell | `getmetrics()` | old rule | rule at `0a7f037` |
|---|---|---|---|
| NanumGothic-Bold 16/16 | (14, 3) | 14 | 14 |
| NanumGothic-Bold 18/18 | (16, 3) | 15 | 16 |
| GowunBatang-Bold 17/16 | (20, 5) | 11 | 16 |
| GowunBatang-Bold 18/18 | (21, 6) | 16 | 16 |
| GowunBatang-Bold 18/16 | (21, 6) | 10 | 16 |

P10 ports the rule at `0a7f037`.

The test fixtures `NG16P` (2 bpp) and `NG16P8` (8 bpp, a few glyphs) in `test/graphics/svf_fixture_aa.h` were made from
`dists/svf-fonts-open/ttf/nanumgothic/NanumGothic-Bold.ttf` (`docs/korean/plans/AA-tests.md:21-50`) by the older mkfont
(`3d40de8d940`). At 16 px in a 16 px cell both rules give ascent 14 (the table above), so they stay valid goldens for the
current rule. They are the yardstick for
"the TTF path matches the SVF AA path" (section 8.2). `dists/svf-fonts-open/` is an empty submodule directory in a fresh worktree:
the golden test needs it checked out.

## 2. Goals and non-goals

### Goals

1. On FreeType builds, a map can name TrueType (`.ttf`), OpenType-CFF (`.otf`) and collection (`.ttc`/`.otc`) files as faces. They
   draw **8-bit anti-aliased coverage** into the same `TextPlane`, blended by the same compose on rgb565, rgb555 and rgb888.
2. One map syntax: `size=`, `cell=`, `align=`, `shift=`, `advance=`, `missing=`, `range.`, `advance.`, `same`, `original` and the
   qualifiers mean the same for TTF and SVF faces. A chain may mix them (`face=ko,ngotb16,neodg16a`).
3. `HIRESTTF.MAP` is read: `hires_text_font=ttf` puts it first, and `auto` keeps SVF -> BIT -> TTF.
4. The same map files work unchanged on DOS and on the other builds without FreeType. TTF faces are skipped (a debug note, no
   warning), the next face draws, and a map that would draw nothing is passed over in the pick. A mixed map still resolves to CLUT8
   there (TTF does not count as coverage).
5. TTF faces never draw on CLUT8, with `blend=off`, or on 1 bpp text layers.
6. OpenType support in P10: CFF outlines and collection index. Variable fonts (instances and axes) are designed here but built
   only in the optional phase T7 (O-10).
7. Bounded memory and time: lazy rasterisation, one shared raster cache per (face, size, hinting, height, ascent) under a global
   byte budget, advances cached apart from bitmaps, and no eager rasterisation of the 2,350 or 11,172 syllables.
8. Tests compile in every build. The FreeType tests skip at run time without FreeType, and a skip never counts as a pass in the
   gates. The tests are: host unit tests with a self-made test font, golden comparisons against the SVF AA fixtures, and native
   game runs with screenshots on Linux, plus a Windows run.

### Non-goals

- DOS and every port without FreeType get no FreeType build, no memory work and no bundled rasteriser (O-4).
- No run-time 1 bpp TTF (`--mono-hint` style); a 1 bpp face made from a TTF is an SVF baked offline, as today.
- No text shaping: no HarfBuzz, no GSUB/GPOS. Korean game text is precomposed syllables, and the input path emits NFC (DESIGN 6,
  `DESIGN.md:402-405`). Conjoining jamo are drawn one code point at a time from the cmap, as the SVF path does
  (`font_set.cpp:267-269, 293-296`). No pair kerning: `HiResFontSet` is per code point, and SVF has no kerning either. Unkerned
  Latin pairs from a Korean TTF ("To", "AV") will look loose in screenshots; that is expected.
- No LCD rendering, colour fonts or synthetic bold/italic.
- No larger plane than 2x for desktop DPI (O-9).
- No new default fonts, presets, `defaults.ini` rows or pack map changes.
- The GUI fonts are not touched (`TTFFont` stays).

## 3. Architecture

### 3.1 The seam: `HiResGlyphSource` and `HiResSourceChain`

New header `graphics/hires_text/glyph_source.h`:

```cpp
class HiResGlyphSource {              // one face at one size: an SVF run or one TTF face
public:
	virtual ~HiResGlyphSource() {}
	virtual bool has(uint32 cp) const = 0;
	virtual int getAscent() const = 0;           // plane px, after scaling
	virtual int getDescent() const = 0;
	virtual int getCellHeight() const = 0;
	virtual int getMaxCellWidth() const = 0;
	virtual int getAdvance(uint32 cp) const = 0; // advance=font (0 for a combining mark); ANY cp: one this source
	                                             // lacks advances getMissingAdvance()
	virtual int getMissingAdvance() const = 0;   // what a cp no source has advances when this source is last
	virtual bool isCoverage() const = 0;         // AA (bpp > 1); TTF: always
	virtual void drawCoverage(uint32 cp, int x, int yBaseline, int w, int h,   // a cp this source lacks draws nothing
	                          SvfChain::PlotFunc plot, void *ctx, const Common::Rect *clip) const = 0;
	virtual uint getFaceCount() const = 0;       // inspection (T1): pure virtual, every source answers for itself
	virtual uint getFaceBpp(uint face) const = 0;
	virtual int getFaceStatus(uint face) const = 0;
	virtual const SvfChain *getSvfRun() const { return nullptr; }  // the SvfChain of an SVF run, else nullptr
};
```

As built in T1 (`graphics/hires_text/glyph_source.h:38-69` on `ko-2026.4-ttf-impl`): the class and `SvfRunSource` are
`Common::NonCopyable`, and `SvfRunSource` is declared in `glyph_source.h` (not only in `source_chain.cpp`), because the font set and
the tests need it. The inspection accessors are pure virtual, so no TrueType answer is baked into the base class (T1 review M3).

- **`SvfRunSource`** wraps an `SvfChain` of **consecutive** SVF faces of one plan chain. A run stays one `svf_chain`, so missing
  advance, syllable cache, jamo composition and scale are exactly today's. A pure-SVF chain is one run, so its pixels and advances
  are byte-identical. `getAdvance`/`getMissingAdvance` delegate to `SvfChain::getWidth()` of the code point, as now. An empty run
  is never added, so `getFaceCount() > 0` keeps its meaning.
- **`TtfGlyphSource`** is one FreeType face at one pixel size. It is a thin view on a shared `TtfSizedFace` owned by the face cache
  (3.3). It has no `#ifdef` in the header; without FreeType it cannot be created. **Its missing advance is 0**, like the SVF faces'
  (`missing_advance` is 0 in every build, 1.1); the build wiring passes no other value (decided in rev 7). A code point no source of
  a chain has therefore advances 0, whatever kind the last source is.
- **`HiResSourceChain`** holds `Common::Array<HiResGlyphSource *>`:
  - `has(cp)` = any source has it.
  - `sourceFor(cp)` = the first source that has it (the `svf_chain` rule).
  - `getAdvance(cp)` = `sourceFor(cp)->getAdvance(cp)` if found, else `last->getMissingAdvance()`.
  - **One-source fast path** (T1, `source_chain.cpp:120-125`, `:164-168`): a chain of exactly one source asks that source directly,
    with **no `has()` pass**, for `getAdvance` and `drawCoverage`. This is what keeps a pure-SVF chain at the base DOS timing (the
    first T1 commit, with two extra `has()` passes per drawn character, cost +0.3-0.6 %; P10-notes "DOS text timing"). The
    **contract** that follows, for every source: `getAdvance(cp)` answers **any** code point, returning `getMissingAdvance()` for
    one the source does not have; `drawCoverage(cp)` draws **nothing** for such a code point. `HiResFontSet::route()` still calls
    `has()` (to decide between the chain and the game font), so the fast path changes only the per-chain passes.
  - Ascent, descent and maximum width = the maximum over the sources. `isCoverage()` = any source.
  - Test and engine inspection accessors: `getSourceCount()`, `getSource(i)`, `getFaceCount()` (SVF faces + TTF sources),
    `getSvfRun(i)` (the `SvfChain` of a run, or null), and `getFaceBpp(f)`/`getFaceStatus(f)`, each answered by the sources'
    own pure-virtual accessors (a TTF source reports one face, bpp 8, status 0).
- `HiResFontSet::_chains` becomes `Common::Array<HiResSourceChain *>`. `route`, `substitute`, `getAdvance` and `drawChar` keep their
  logic (`font_set.cpp:226-299`). `addChain(SvfChain*)` stays as a wrapper that makes a one-run chain. New:
  `HiResFontSet::hasCoverage()`.
- `missing=` is unchanged: it substitutes when **any** source of the chain has the replacement (`font_set.cpp:245-250`).
- **Invalid code points** (surrogates U+D800-U+DFFF, values above U+10FFFF): `HiResFontSet::substitute()` maps them to U+FFFD when
  the chain has it (T1, `font_set.cpp:258-267` on `ko-2026.4-ttf-impl`). This keeps the old behaviour, where `encodeUtf8` made
  such a value the byte 0xFF and the SVF walker drew U+FFFD (`svffont.cpp:150-153`, `svf_draw.c:174-178`); pinned by tests over one
  and two sources. No engine decoder produces such values today.
  `.notdef` is never drawn: `FT_Get_Char_Index() == 0` means `has() == false`.
- Combining marks: a TTF source returns advance 0 for `Unicode::isCombining(cp)`, matching the SVF renderer, which does not
  advance the pen for a mark (`svf_draw.c:198-204`). It draws at the pen with FreeType's own `bitmap_left`, so a negative bearing
  lands over the previous glyph.
- Cost: with the one-source fast path, a pure-SVF chain makes no extra `has()` pass (rev 5 said "one"; the first T1 commit
  actually made two per `drawChar`). The added cost is one virtual call per draw and advance; the final T1 build measured the base
  DOS text time (QEMU `-icount`: 1991-1993 ms vs base 1993-1996 ms).

### 3.2 `TtfFace`: one opened face, and the FreeType rules

`graphics/hires_text/ttfface.{h,cpp}` (the `.cpp` body under `#ifdef USE_FREETYPE2`, with `FORBIDDEN_SYMBOL_ALLOW_ALL` as in
`ttf.cpp:20-24`):

- **Library.** One private `FT_Library` per `HiResFaceCache` (O-1). After `FT_Init_FreeType`, the properties are pinned with
  `FT_Property_Set`: `truetype:interpreter-version=40` and `cff:no-stem-darkening=1`. This stops a user's `FREETYPE_PROPERTIES`
  from changing pixels. Stem darkening has been off by default for CFF since FreeType 2.6.2; the per-face parameter exists since
  2.9 (`ttf.cpp:292`). If `FT_Property_Set` fails (for example `interpreter-version=40` in a FreeType built without that
  interpreter), the library default stays, with one debug note naming the property and the FreeType version; loading continues.
- **Minimum version (O-1: 2.9.0).** Enforced in `graphics/hires_text`, not in `configure`: `hiResTtfBuilt()` is false when
  `USE_FREETYPE2` is set but `FREETYPE_MAJOR/MINOR` (from `ft2build.h`/`freetype.h`) is below 2.9, so such a build behaves as a
  build without FreeType (TTF faces skipped, one debug note). No `configure` change and no PATCHES row are needed.
- **Open.**
  - Use `FT_Open_Face` over an `FT_Stream` on the `SeekableReadStream`, with a zero-initialised `FT_Open_Args` and `FT_StreamRec`.
    If the seek fails and `count > 0`, the read callback returns 0 without reading. Do not copy `ttf.cpp:154-160` as it is.
  - Files stream by default: FreeType reads on demand, so an 8 MB GowunBatang is not read whole. `[load] name=whole` uses
    `FT_New_Memory_Face`, capped at `SvfFace::kMaxWholeSize` (16 MB, `svfface.h:56`).
  - After the open: `FT_Select_Charmap(face, FT_ENCODING_UNICODE)`; without a Unicode cmap, warn `no Unicode cmap` and fail.
    `!FT_IS_SCALABLE(face)` is refused (a bitmap-only font).
  - A bad collection index fails with `face index N: the file has M faces` (`num_faces` from an `FT_Open_Face` with index -1).
- **Kind.** The kind is detected by its magic bytes:
  - `0x00010000`, `true`, `OTTO` (CFF) and `ttcf` (collection) mean TTF.
  - `SVFN` means SVF.
  - Anything else gives `not an SVF v3 face or a TrueType/OpenType font`.
  - The checks that must not open files use the extension instead (`.ttf .otf .ttc .otc`, case-insensitive): the availability
    check (`map_pick.cpp:31-36`), `isCoverage` and `probeBpp` (3.5).
  - **Extension and magic must agree.** `build()` asks the same extension rule as the pick for "is this a TTF" (`ttfDraws` applies
    to refs with a font extension). When the opened file's magic disagrees with its extension (a TrueType file named `foo` or
    `foo.svf`, an SVF file named `.ttf`), the face is refused with one warning `face x: the file is TrueType/OpenType but its name
    has no font extension` (or the reverse) and does not draw. The pick and the build therefore never disagree about a face.
- **Sizes.** One `FT_Face` serves several pixel sizes through `FT_New_Size`. **`FT_Activate_Size(size)` is called before every**
  `FT_Load_Glyph`, `FT_Render_Glyph` and metrics read. A face is never used from two threads; the engines draw on the main thread.
- **Lifetime.** Every `FT_Size` is done before its `FT_Face`, and every face before the `FT_Library`, all in
  `~HiResFaceCache`. Sets die before the cache (already the contract, `font_set.h:111-112`); SCI's retired sets are deleted with
  the text object before its face cache.
- **Glyph errors.** If `FT_Load_Glyph` or `FT_Render_Glyph` fails for a code point the cmap maps (read error, bad glyph, out of
  memory), or its outline box or bitmap is larger than `4 x px + 64` on a side (checked before FreeType allocates the bitmap; T2
  review), the glyph is **failed**: it draws nothing and **advances the source's missing advance** (decision of rev 7, consistent
  with the source contract of 3.1: `getAdvance` answers any code point, and a glyph that cannot be drawn is answered like one the
  face lacks; rev 6 said "advances 0"; with decision (d) below the missing advance of a TrueType face is 0, so shipped maps see no
  difference). The code point is remembered as failed and not retried, and one warning is given per face. A glyph with an empty bitmap (space) is a valid cached entry. A pixel mode other than `FT_PIXEL_MODE_GRAY` is a failed
  glyph. Negative pitch is handled as FreeType's own code does: `buffer` is the start of the memory in both flows; with a negative
  pitch the bottom row comes first, so the top row is at `buffer + (rows - 1) * |pitch|` and each next row down is `pitch` (signed,
  here negative) bytes further (`ftgrays.c:2018-2023`, `ftimage.h`: "the pitch is an offset to add to a bitmap pointer in order to
  go down one row"). A unit test feeds a hand-made bottom-up bitmap. Plot coordinates are clipped to `int16` before `PlotFunc`.
- **Variable fonts** (T7 only; O-10):
  - `FT_Get_MM_Var`; it fails when the library was built without GX support, which is one warning, and the default instance is used.
  - The base coordinates are the named instance's (`mmvar->namedstyle[instance - 1].coords`) or the axis defaults. Axis keys
    override single axes, then `FT_Set_Var_Design_Coordinates` sets all axes at once.
  - This happens before any `FT_Size` is created. Free with `FT_Done_MM_Var(library, mmvar)` (FreeType >= 2.9.0), never `free()`.
  - `NAME.instance` is limited to 0..32767: `(instance << 16) | index` must stay positive in a 32-bit `FT_Long` (Windows LLP64).
    Values above `face->style_flags >> 16` are refused.
  - `FT_Set_Var_Design_Coordinates` exists since 2.1.5; the 2.9.0 gate is for `FT_Done_MM_Var`.

### 3.3 Sizes, hinting, metrics, and the shared raster cache

**Pixel size.** `FT_Set_Pixel_Sizes(face, 0, P)` with P in **plane pixels** (em = P px), the same as `mkfont --size P`. DPI does not
apply; `TTFFont`'s point and DPI path is not used. Section 3.4 gives how P is derived.

**Hinting:**

| mode | load flags | render | use |
|---|---|---|---|
| `normal` | `FT_LOAD_DEFAULT \| FT_LOAD_NO_BITMAP` | `FT_RENDER_MODE_NORMAL` | Pillow's flags (T0: Pillow 10.2.0 loads with `FT_LOAD_DEFAULT`, `FT_LOAD_RENDER` to draw, strikes not disabled; 2445/2445 bitmaps identical to `FT_LOAD_DEFAULT\|FT_LOAD_RENDER`, and `NO_BITMAP` changes 0 glyphs of the fonts measured, none of which has strikes); the golden-equality mode |
| `light` | `FT_LOAD_TARGET_LIGHT \| FT_LOAD_NO_BITMAP` | `FT_RENDER_MODE_LIGHT` | vertical-only snapping (`TTFFont`'s default) |
| `none` | `FT_LOAD_NO_HINTING \| FT_LOAD_NO_BITMAP` | `FT_RENDER_MODE_NORMAL` | unhinted, for large sizes |

- There is no `mono` mode, because of the AA-only rule. The default is `normal` (O-2).
- `FT_LOAD_NO_BITMAP` means embedded strikes are never used, so pixel-grid TTFs (Galmuri, neodgm) are drawn blurred from their
  outlines; they belong in SVF faces. Pillow does use strikes where a font has them, which differs for such fonts (the T0 list).

**Gamma.** None. FreeType's linear 8-bit coverage goes to `TextPlane::plot`, the same as an 8 bpp SVF cell (O-3).

**Metrics** (the same meaning as SVF, so one map syntax works). A sized face has P, height h, ascent a:

- `h` is the cell height: `NAME.height` scaled (3.4), else P.
- **Ranges** (rev 7, as built in T2): the **pixel size** P of a sized face is 4..255; the **cell height** h is 1..1024. The map keys
  `NAME.px` and `NAME.height` take 4..255 (3.4 item 2); after the size rule's scaling P is clamped to 4..255 and h to 1..1024, so a
  scaled cell may be taller than 255 while the rasterised size never is.
- `a` is the ascent:
  - `NAME.ascent` scaled and clamped to `[1, h]`, else `chooseAscent(P, h)`.
  - `chooseAscent` is a port of `choose_ascent()`/`choose_ascent_from()` of mkfont at **`0a7f037`** (1.6, `mkfont.py:445-517`),
    with mkfont's inputs:
    - ascent = `PIXEL(size->metrics.ascender)` and descent = `-PIXEL(size->metrics.descender)`, both positive, as Pillow's
      `getmetrics()` gives them, with `PIXEL(x) = ((x + 32) & -64) >> 6` (round half up; T0, `_imagingft.c`, equal for all four
      fonts measured).
    - The **Hangul box**: the union of the ink boxes of `한글뷁꽃흙읾`, each character rendered alone with the face's load flags
      (the same AA rasterisation the face draws with). A character the cmap does not map is **skipped** (mkfont skips a
      character whose image equals `.notdef`'s; for the engine "not in the cmap" is the same test, `FT_Get_Char_Index() == 0`).
    - The **probe box**: the same per-character union over `한글AQg`, when the Hangul box exists. Without a Hangul box (a face with
      none of those syllables), the box of the string `한글AQg` laid out with pen advances, missing characters drawn as glyph 0,
      as Pillow's `getbbox()` does. T0: raqm vs basic layout changes only the right edge of that box (+-1 px), never the top or
      bottom the rule uses (12 font/size cases).
    - **A face with no Hangul box uses mkfont's `--latin` rule** (decided in rev 7; this replaces the "string box of `한글AQg`"
      reading of the bullet above for that case): the box of `AQgjy` (Pillow's `getbbox()` of that string: the outlines' control
      boxes in whole pixels, the baseline inside) with `latin = true`, so when the ink is taller than the cell the capital top goes
      to the cell top (`ttf_ascent`, pinned by 18 rows dumped from mkfont `0a7f037` `choose_ascent(font, cell, latin=True)`).
      mkfont without `--latin` would take the `한글AQg` string box with `.notdef` boxes; that reading is not implemented.
    - **Recorded deviation from mkfont:** a face that has a Hangul box (some of `뷁꽃흙읾`) but whose `한글AQg` probe has no ink at all
      (none of 한, 글, A, Q, g) keeps the Latin box; mkfont would take the string box with `.notdef`. No real font is like that; not
      tested on purpose.
  - The result is clamped to `[1, h]`. End-to-end tests compare against values dumped from mkfont `0a7f037`'s `choose_ascent()`
    (task 11).
- The descent is `h - a`.
- The maximum cell width is `max(P, advance of U+AC00 if the face has it)`. It is **not** `size->metrics.max_advance`, which is
  2-3x P in CJK fonts with wide dashes. That would wreck `advance=cell` (`font_set.cpp:263`) and the AGI width fit
  (`placement.cpp:63-72`).
- **The advance (`advance=font`) follows mkfont, i.e. the linear advance** (decided in rev 6 from the T0 measurement). mkfont's
  `int(round(font.getlength(ch)))` (`mkfont.py:667`) uses Pillow's default raqm layout, whose length is the unhinted (linear)
  advance: T0 found `round(raqm) == round(linear)` for 2445/2445 code points in every font measured, while `round(raqm) ==
  round(hinted horiAdvance)` fails for 35 Latin glyphs of GowunBatang-Bold 17 px (1 px each). The baked SVF faces are the reference
  for the goldens, so the TTF source ports mkfont's rule: advance = `linearHoriAdvance` (16.16 px) rounded to an integer **half to
  even** (Python's `round()`), independent of the hinting mode. The pixels still come from the hinted outline, as in mkfont.
  `glyph->advance.x` (hinted) is not used for advances. Equality with mkfont's advances is tested for every NG16P code point and for
  GowunBatang-Bold 17 (8.2).
- Ink goes at `pen.x + bitmap_left`, `baseline - bitmap_top`, **not clipped to the cell** (8.2 and the risk in section 9).

**Shared sized faces and the raster cache.**

- `HiResFaceCache` owns `TtfFace`s keyed by `(path, index[, instance/axes])` (3.4 item 6). It also owns `TtfSizedFace`s keyed by
  `(face key, P, hinting, h, a)`.
- A `TtfSizedFace` holds its `FT_Size`, an advance map and a raster LRU. Every `HiResFontSet` that needs the same key shares it:
  LB1's five `batang` ids at 18 use one, and SCI's retired sets keep only references.
- **One global byte budget** covers the raster caches of a `HiResFaceCache`, counting the bookkeeping per entry, not only the
  pixels. The default is 4 MB (2 MB `#if defined(ANDROID) || defined(IPHONE)`, inside `graphics/hires_text`).
  - Eviction is global LRU.
  - A glyph larger than the budget is drawn from a scratch bitmap and not cached.
  - At 16-24 px an entry is about 272-576 bytes of coverage plus about 48 bytes of entry and list overhead. 4 MB is then about
    6,000-12,000 glyphs.
- The advance maps fill when measuring (`FT_Load_Glyph` without render), so line breaking never rasterises. A `HashMap` entry costs
  about 32 bytes, about 64 KB per sized face at 2,000 code points.
- Nothing is preloaded. `[preload]` lists are ignored for TTF faces, with one debug note.
- **The text plane unpacks.** The coverage `BandedPlane` of a `TextPlane` is packable: it keeps 4 bits a pixel while every value is a
  multiple of 17 (1 and 2 bpp coverage), and the first other value (any 8-bit TTF edge, also an 8 bpp SVF face) turns it into a
  byte a pixel for the rest of its life (`banded_plane.h:39-43`, `banded_plane.cpp:66-94`, `text_plane.cpp:34`). That doubles the
  live band memory of that plane: at the 640x400 2x plane, at most +128 KB per plane (256 KB unpacked instead of 128 KB packed when
  every band is held; SCUMM has two planes, foreground and shadow). Only bands that hold text exist, so the usual cost is a few
  10 KB bands. P10 accepts it (desktop) and counts it below.
- **Sized faces are never freed** (decided in rev 8): a `TtfSizedFace` lives as long as its face cache. Per TTF of a plan chain the
  build makes the final sized face plus the fit box's (step 3.4 item 3, steps 2/4) and one per guard step. Each holds an `FT_Size`
  and an advance map; their rasters stay under the global budget. T4 measured the RSS (next bullet).
- Memory, **measured in T4** (P10-notes "T4"; component runs of the test runner under a null OSystem, `heavy`, VmRSS; tool
  `test/graphics/hires_text_measure.h`, inert without a `hires-measure/` folder; it is not the game process):
  - LB2 (one map, NotoSansKR-Bold from `fonts-cjk.dat`): **+8.2 MB after build**, +8.4 MB after drawing the map's glyphs, and
    **+13.4 MB with the raster cache full** at its 4 MB budget (every Hangul syllable and CJK ideograph drawn in all sets; VmHWM
    23.8 MB from a 10.4 MB start; the fit box 24.3 from 10.9). The `fonts-cjk.dat` member (2,334,176 bytes) dominates: it is held
    twice while it is read (the inflate stream's buffer and the array handed to FreeType), +4.8 MB RSS while both are alive; the
    FreeType face and the sized faces make up the rest.
  - LB1 and Camelot: 5-6 font sets built in 7 ms, **+3.6 MB after build, +4.3 MB** after drawing every glyph of the map (raster
    cache 1.4 MB without fit, 0.6 MB with it), VmHWM 14.9 MB.
  - Accepted on desktop (rev 9). Idea only, not done: reading the member straight into the final array would save one copy (about
    2.3 MB).
- Cold-glyph time, measured in T0 (FreeType 2.13.2, host): load + render 3.6-18 µs per glyph (NotoSansKR fastest, GowunBatang
  slowest); 2P costs 20-35 % more render time than P (O-12); a cold fill of the 2,350 syllables is 8-45 ms.

### 3.4 Map v3 additions (version stays 3) and the size rule

All additions are additive. An engine from before P10 warns `unknown section [ttf]` once and keeps loading (`font_map.cpp:521-536`).
Shipped maps do not use `[ttf]`.

1. **Face values**: `[fonts] name=data:path.ttf|.otf|.ttc|.otc`, unchanged.
2. **New section `[ttf]`**, qualifiable like `[load]`, with the same merge order (`hires-map-v3.md` section 2). The pick reads
   `[ttf]` and `[ttf:engine]` only; `[ttf:rgb]` is applied after the target is known. Keys are `<face name>.<option>`:

   | Key | Values | Default | Meaning |
   |---|---|---|---|
   | `NAME.index` | 0..65535 | 0 | face in a collection |
   | `NAME.hinting` | `normal light none` | setting `hires_text_ttf_hinting`, else `normal` | 3.3 |
   | `NAME.px` | 4..255 | see the rule | the face's own pixel size (used when `size=0`) |
   | `NAME.height` | 4..255 | `px` | cell height at `px` |
   | `NAME.ascent` | 1..255 | `chooseAscent` | baseline row at `px`; above `height` -> warning, clamped |
   | `NAME.instance` (T7) | 0..32767 | 0 | named instance (1-based; 0 = default) |
   | `NAME.wght`, `.wdth`, `.opsz`, `.slnt`, `.ital`, `NAME.axis.TAG` (T7) | signed decimal | the instance's | axis design coordinate |

   - The names `px` and `height` avoid clashing with `[font] size=` and `cell=game|glyph`.
   - Keys are lower-cased by the reader (`font_map.cpp:198`), so axis tags are matched to `FT_Var_Axis::tag` case-insensitively. A
     tag that is not 4 ASCII characters warns. A font with two tags equal ignoring case (`grad`/`GRAD`) warns and uses the first.
   - An instance and axis keys combine: instance coordinates first, then the axis keys.
   - Unknown keys warn `unknown key`. A name that `[fonts]` lacks warns `[ttf] names 'x', which [fonts] does not` (as `[load]`,
     `font_map.cpp:611-631`). A name that is an SVF face warns `[ttf] names 'x', which is not a TrueType or OpenType face` and is
     ignored. **Exception** (decided in rev 8): a name that the base `[fonts]` has as a font file but a target section
     (`[fonts:clut8]`, ...) replaces with an SVF face is **silent**, and its options are not stored for the SVF face; it still warns
     when the name is an SVF face in the base too.
   - The parser messages as built (T3a, tested exactly): `'ko.px' value '3' is not 4..255` (the same for `height`; `ascent` 1..255,
     `index` 0..65535), `hinting 'x' is not normal, light or none`, `'ko.ascent' 20 is above the cell height 16; clamped` (at parse
     time, when `px` or `height` is given). When the clamp can only be known at build time, the build warns once per set
     `font N: face NAME: ascent A is above the cell height H; clamped` (decided in rev 8).
   - Builds without FreeType parse and validate the section the same way, then ignore it.
   - Before T7, the T7 keys warn `'NAME.instance': variable fonts are not supported yet` and are ignored.
   - **Inline faces** (`face=foo.ttf`, `font_map.cpp:251-252`) have a path as their name. `[ttf]` cannot address them, because
     names are `[A-Za-z0-9_-]`, `:595-600`. They always use the defaults.
3. **The size rule** for a plan chain, at build time. Inputs: `S` = `size=` (0 or 4..255); `m` = `HiResBuildParams::multiplier`
   (1, or 2 at SCI `scale=1`); SVF faces with cells `c_i`; TTF faces `j`.
   1. Own size of each TTF: `P0_j` = `NAME.px`, else the tallest SVF cell of the chain, else **16** (O-5). `h0_j` = `NAME.height`,
      else `P0_j`. `a0_j` = `NAME.ascent` if given, else unset.
   2. `T` = max over all `c_i` and `h0_j`. These are the same `FaceBox`es `build()` collects now (`font_set.cpp:173-181`), with TTF
      boxes `(a0_j or chooseAscent(P0_j, h0_j), h0_j, max width at P0_j)`.
   3. Factor `r`:
      - If `S = 0`: `r = m/1`.
      - Else, if the chain has SVF faces: `chainFactor(S, T, m)` (`placement.cpp:35-49`). On failure it warns as today
        (`font_set.cpp:184-186`) and gives `m/1`, and the TTFs use the same `m/1`, so the chain stays consistent.
      - Else (TTF only): exactly `S x m / T`, with no 1..16 cap, because the rasteriser can draw any integer size.
   4. If `cell=glyph` and the engine's cell cannot grow (`fitLine > 0`), `needsFit(boxes, num, den, fitLine, fitWidth, align)` and
      `fitFactor` run as today on the boxes and may replace `r` (`font_set.cpp:188-200`). `needsFit` takes the map's `align` since
      rev 2 (`placement.cpp:63-72`): with `align=cell` only the ascent must fit, with `align=game`/`font` the whole line.
   5. Each TTF: `P_j = clamp(round(P0_j x r), 4, 255)`, `h_j = clamp(round(h0_j x r), 1, 1024)`. `a_j = clamp(round(a0_j x r), 1, h_j)` when `NAME.ascent`
      is given, else `chooseAscent(P_j, h_j)` measured at the final size, as a bake at that size would be. `round` here is
      **half up** in integer arithmetic (`(2 x v x num + den) / (2 x den)`), for P, h and a alike; a tie such as 17 x 3/2 = 25.5
      gives 26, and the tests use the same rule.
   6. **Fit check** (the rounding guard): if `cell=glyph` **and** `fitLine > 0` (the condition of step 4; `cell=game` never fits, so
      a guard there would shrink faces the SVF path leaves alone), and the TTF's final box fails the **same `needsFit` rule** (with
      `align=cell`, `a_j > fitLine`; with `align=game`/`font`, `h_j > fitLine`; or the width check), then `P_j` goes down by 1 px and
      **h and a follow P, not the chain factor**: `h_j = round(h0_j x P_j / P0_j)`, `a_j = round(a0_j x P_j / P0_j)` (or
      `chooseAscent(P_j, h_j)` when no ascent is given), half up as in step 5. At most 8 steps; a face that took K > 0 steps leaves one note
      `font N: face NAME is P px, K below its rounded size, to fit the engine's L px cell`, with `; it still overruns` appended
      after the eighth (decided in rev 8; tested with `==`). This covers the case where the TTF's rounded metrics overrun the cell by a
      pixel (SCUMM `hires_text.cpp:151`, AGI `agi/hirestext.cpp:205-206`).
      - **When it can trigger** (T3a, measured): under `align=cell` on the ascent (px 8, size 13, fit 11 -> 12 px, 1 step; size 21,
        fit 18 -> 19 px, 2 steps). Under `align=game`/`font` it **cannot** trigger on the height or line: `fitFactor` already fits
        the whole line with ceiling rounding, and the final `h = round(h0 r)` is never above that ceiling. It **can** trigger on the
        width, for a face whose 가 advance is above 1 em (fixture `HRWIDE.ttf`, 가 = 1.1 em: `wd.px=10`, size 20, fitWidth 16 ->
        P 15 -> 14, under either align). No reachable input took more than 2 steps in the T3a review's 7.65 M-case model, so the
        8-step cap and the "still overruns" suffix are not reachable with the fixtures.
      - **Known limitation (mixed chains, `align=game`/`font`):** the guard checks only the TTF's own box, not the chain's line, so a
        chain mixing a TTF and an SVF face can end 1 px taller than the cell. Example: `ko.px=13 ko.height=17` on `face=ko,ngotb16`,
        `cell=glyph`, `align=game`, fitLine 16: the fit takes 7/8; the SVF face is ascent 12 over a 14-row cell, the TTF P 11, h 15,
        a 10 (5 below the baseline), so the line is 12 + 5 = 17. The review found this in 0.7 % of its mixed fit cases; never under
        `align=cell` (the ascent is a maximum). No shipped map has a mixed TrueType chain. Documented, pinned by
        `test_knownLimitationMixedChainLineUnderAlignGame`; change that test if step 6 ever checks the chain's box.
      - **The fit box costs one extra sized face per TTF:** the TTF's box for steps 2 and 4 is `(a, h, maxCellWidth)` of a sized face
        at `P0/h0/a0`, which is created (and cached) in addition to the final one; each guard step adds one more (decision 6 below).
   7. The SVF runs use `r` as `setScale(num, den)`, as now.

   Worked cases (SVF face `ngotb16`: cell 16, ascent 14; TTF `ko` with no `[ttf]` keys unless stated; `m` = 1 unless stated):

   | Case | Chain | size | T | r | TTF P / h | SVF scale | Note |
   |---|---|---|---|---|---|---|---|
   | A | `ko,cjk` (shipped `[font.0]`) | 0 | 16 | 1 | 16 / 16 | - | own size 16 (no SVF) |
   | B | `batang,cjk` (shipped `[font.1]`) | 18 | 16 | 18/16 | 18 / 18 | - | TTF only: exact |
   | C | `ko,cjk`, SCI `scale=1` (m = 2) | 18 | 16 | 36/16 | 36 / 36 | - | rasterised at 2P (O-12) |
   | D | `ko,ngotb16` | 0 | 16 | 1 | 16 / 16 | 1/1 | own size = SVF cell |
   | E | `ko,ngotb16` | 18 | 16 | 9/8 | 18 / 18 | 9/8 | |
   | F | `ko,ngotb16` | 24 | 16 | 3/2 | 24 / 24 | 3/2 | |
   | G | `ko(px=20),ngotb16` | 0 | 20 | 1 | 20 / 20 | 1/1 | each at its own size |
   | H | `ko,ngotb16` | 17 | 16 | fail -> 1 | 16 / 16 | 1/1 + warning | consistent with the SVF |
   | I | `ko` only | 17 | 16 | 17/16 | 17 / 17 | - | no 1..16 cap for TTF only |
   | J | `ko(px=16, ascent=14)` | 24 | 16 | 3/2 | 24 / 24, a = 21 | - | ascent scaled |
   | K | `ko`, SCUMM charset 8 px (fitLine 16), cell=glyph, align=cell | 24 | 16 | 3/2, fit -> **1/1** | 16 / 16, then step-down if a > 16 | - | fit + guard (ascent rule) |
   | L | as K, align=game | 24 | 16 | 3/2, fit -> **1/1** | 16 / 16, no step (the guard cannot trigger on the line under align=game) | - | fit; guard takes no step |

   In K and L `needsFit` decides **whether** to fit (with `align=cell` by the ascent, `placement.cpp:70`), but `fitFactor` always
   searches for the largest `p/q <= num/den` whose **whole line** fits (`placement.cpp:74-96`, `:77`, `:86`). For a 16 px line in
   a 16 px cell that is 1/1, not 2/3 (2/3 is only the ratio to the requested 3/2). The step-6 guard then checks the TTF's final box
   by the `needsFit` rule of the map's `align`. K and L are TTF-only chains. The same request on the mixed chain `ko,ngotb16`
   (align=game) fits at **15/16**, not 1/1: the TTF's chosen ascent 15 over the SVF ascent 14 makes the 1/1 line 17 rows
   (`test_mixedChainFitsTogether`).

4. **Fallback chains with SVF faces** and per-range faces (`range.hangul-syllables=ko,...`) need nothing new
   (`id_plan.cpp:109-129`).
5. **Qualifiers** decide per target (`[font:rgb] face=ko,neo`, `[font:clut8] face=neo1bpp`). A TTF face left in a chain that is used
   where TTF cannot draw is skipped (3.5).
6. **Face identity (keying).** `HiResFaceRef` gains a `variant` string, the canonical signature of the face's `[ttf]` options that
   change the face: `index`, and from T7 `instance` and the axes. `key()` includes it (`data:x.ttc#1`). As built (rev 8): the
   variant is the **decimal** collection index and is set **only for index > 0**; `index=0` is the same face as no option.
   - The loader parses `[ttf]` right after `[fonts]` and before the `[font*]` scopes, so the copies of refs in chains
     (`font_map.cpp:250`) carry the variant.
   - The face cache, `sameChain` (`id_plan.cpp:61-68`) and the duplicate warning (`:128-136`) therefore see two options of one
     file as two faces. Two names with the same file and the same options are still one face.
   - `hinting`, `px`, `height` and `ascent` do not change the face. They are part of the sized-face key, not of `variant`.
   - **Chains:** `sameChain` (`id_plan.cpp:61-68`) compares `key()` only, so two names for one file that differ only in these
     sized options would be merged into one chain (`addChain`, `:70`), and the second name's `px`/`height`/`ascent`/`hinting` would
     be ignored silently. For TTF refs `sameChain` therefore compares `(key(), name)`. The duplicate warning (`:128-136`) keeps
     comparing `key()`, because for `has()` the two names are one face.

### 3.5 Where TTF cannot draw: one rule, applied in the pick and in the build

The rule `hiResTtfDraws(target, blend, textLayer)`, a new function in `hires_options.cpp`, holds when the build has FreeType (via
`hiResTtfBuilt()`: always false without `USE_FREETYPE2`; on a FreeType build true unless the run-time test override forces it to
false, the only value the override can force), `target != clut8`, `blend != off` (O-13) and `!textLayer`. It is the only
place this decision is made. The map pick, SCI, SCUMM and AGI all call it. `textLayer` is true only for the SCUMM FM-Towns layer;
AGI's 1 bpp case is its CLUT8 target, which the rule already covers.

**The pick resolves the target per candidate map** (instead of the engines doing it after the pick), with **today's rule**: the
target and the blend come from the candidate map read **without** target sections (SCI `hirestext.cpp:86,89`, AGI `:105,110`,
SCUMM `:89`; `hires-map-v3.md:49`), and only then is the map reloaded with the target's sections.

- `pickHiResMap` gains a `HiResPickContext { uint32 offered; bool textLayer; HiResFaceCache *faces; }`. When the query already
  carries a target (AGI's `q.target = clut8`, `agi/hirestext.cpp:86`), the pick uses that target for every candidate and steps 2-3
  are skipped. Otherwise, for each candidate map, steps 1-6 run. The candidates are the maps of each kind in order **and** the one
  map of the explicit branch (`hires_text_map`, `map_pick.cpp:76-99`). Every engine also falls back to its default map through
  that explicit branch (`fallback.mapSet = true`: SCI `hirestext.cpp:71-81`, SCUMM `hires_text.cpp:76-85`, AGI `:87-95`), so the
  default map gets the same steps:
  1. Load without target sections (as now).
  2. `anyCoverage` = any `[fonts]` face for which `HiResFaceCache::isCoverage(ref)` holds (below).
  3. `target = resolveRenderTarget(options, &map, anyCoverage, offered)` and `blend = resolveBlend(options, &map)` on that
     untargeted map. This uses the map's own `[render] target` (`hires_options.cpp:399`) and `blend` (`:392`), the auto rule (no coverage or
     blend off -> CLUT8, `:405-406`) and the "not offered -> next" rule (`:412-422`). A `[render:rgb] blend=` is not consulted, as
     today.
  4. Reload with `q.target = target`, so `[font:clut8]` and `[fonts:clut8]` sections take part (agy finding 3a).
  5. `mapAvailable` with the predicate "a face is usable if it is located and (it is not a TTF, or `hiResTtfDraws(target, blend,
     textLayer)`)". **Behaviour change for every map kind:** SCI and SCUMM check availability today on the untargeted map; after
     P10 it is checked on the targeted map. A missing face only in `[font:rgb]` then refuses a map taken today, and a missing face
     in a base chain that the target sections replace no longer refuses it. This is the same check AGI already makes on its
     CLUT8-merged map. The risk table (section 9) and the T3b test "every shipped pack's pick and target unchanged" cover it.
     **Accepted in rev 9** (T3b, `60c41b28692`): a face named only in a `[font.N:clut8]` section that is missing (LSL1 EGA/VGA
     `ghan,san` when the `data` root lacks `SANGAM16.SVF`) now refuses the map on CLUT8, where base accepted it; only a broken
     install is affected, and with the shipped data folder in the roots nothing differs (T3b pick dump below). Known and older
     than T3b (Opus M2, not changed): a map whose faces are all in target sections (only `[font:rgb] face=ko`) passes the check
     vacuously on CLUT8, as base did.
  6. If the map is accepted, `out.target` and `out.blend` are set. Else the note is
     `ttf map HIRESTTF.MAP: face ko is TrueType, which this screen cannot draw (target clut8)` (or `... this build has no FreeType`),
     and the next kind is tried. On the explicit branch the note is `hires_text_map HIRESTTF.MAP: face ko is TrueType, ...` and
     `pickHiResMap` returns false, as it does today for a missing face (`map_pick.cpp:94-98`). The engine then falls back to its
     default map (an SVF map) instead of building an empty set. So `hires_text_map=HIRESTTF.MAP` on a CLUT8 screen, with
     `blend=off`, or in a build without FreeType draws the engine's map, with the note in the log.
- SCI and SCUMM then take `_pick.target` and `_pick.blend` instead of calling `resolveRenderTarget` themselves.
  `loadTargetSections` is no longer needed after the pick (the pick's last load already has them). SCUMM gains a stored `_blend`.
  Its compose behaviour is unchanged: SCUMM blends AA SVF faces regardless of `blend` today, and P10 does not change that. It only
  uses `blend` for the TTF rule.
- **AGI keeps its own order** (3.8): the pick with `q.target = clut8` (so the predicate rejects TTF faces: a map whose CLUT8 chain is
  TTF-only is never taken by AGI), then its own untargeted target/blend resolution (`:105-110`) and `rebuildFor(target)` with
  `params.ttfDraws = hiResTtfDraws(_target, _blend, false)`. When the RGB chain cannot be built, the CLUT8 chain stays (`:111-115`).
- **`HiResFaceCache::isCoverage(ref)`** and **`probeBpp(ref)`** follow one rule. SVF: as today (bpp > 1; `probeBpp` returns the bpp).
  TTF (by extension, 3.2): `hiResTtfBuilt() && located` -> coverage, and `probeBpp` returns 8; otherwise not coverage and
  `probeBpp` returns 0, as it does today for any non-SVF file (`font_set.cpp:86-87`). On DOS or without the file, a TTF is **not**
  coverage. A mixed map `face=ko,neodg16a` therefore resolves to CLUT8 there, as today, where the TTF failed to open and counted as
  not coverage (`font_set.cpp:67`). SCI and SCUMM's `anyCoverageFace()` move into the pick; AGI's (`agi/hirestext.cpp:156-164`)
  gets the TTF rule through `probeBpp` with no engine change.
- **Screen changes**: on `setScreenFormat` from RGB to CLUT8 (or to any target where `hiResTtfDraws` turns false), SCI and SCUMM
  **re-run the pick** with `offered` = the screen's mask, through the same path as at setup (kind order or `hires_text_map`, then
  the default-map fallback). The old sets are retired as now (`sci/hirestext.cpp:131-136`). If the new
  pick is another map (HIRESTTF -> HIRESVF), everything is rebuilt from it. Without this, the two shipped TTF maps (LB1, Camelot)
  would fall to the game font, which has no Hangul. AGI needs no re-pick: its CLUT8 chain was required by its pick, and its
  `setScreenFormat` already rebuilds for the screen it got (`:232-249`), with `ttfDraws` from the new target.
  **As built (T3b, rev 9 decision):** the re-pick uses `options.target = got`, `offered = 1u << got`. A re-pick that finds no map
  keeps the old map with a note and a `warning()` (`engines/sci/graphics/hirestext.cpp:144-145`, `engines/scumm/hires_text.cpp:139-140`
  on `ko-2026.4-ttf-impl`); its TrueType faces are not drawn there, because the build-time safety net (next bullet) stays. SCI
  resolves `_textScale` again from the new map after a re-pick (`hirestext.cpp:93`; it kept the old map's scale before the review
  fix). AGI keeps a CLUT8-only pick and never probes coverage: a TTF-only chain falls back to the default map, and a chain with a
  1 bpp alternative builds without the TTF face.
- **Build**: `HiResBuildParams::ttfDraws` (from the same rule) makes `build()` leave TTF faces out, with one note per face per set
  (debug level 1, not `warning()`): `font N: face ko is TrueType (anti-aliased only); not used on this screen` /
  `...; this build has no FreeType`. This is a safety net: after the per-candidate pick, a chain only loses TTF faces when the map
  has a usable alternative in the same chain.
- **`[preload]` of a TrueType face** is ignored with one note in the set's notes (`font_set.cpp:305` on `ko-2026.4-ttf-impl`):
  `font N: [preload] of face NAME is ignored: TrueType faces are not preloaded` (rev 9: a set note, visible in the log like the
  other build notes, rather than a debug line).
- **TrueType library warnings** (a glyph that failed to load or render) arise while text is measured or drawn, after any build.
  `HiResFaceCache::reportTtfWarnings()` (`font_set.cpp:67`) passes them to `warning()` and is called from SCI/SCUMM `getFontSet()`
  and AGI `glyph()`; the build-time drain stays.
- `hiResFontKindBuilt(kHiResFontTtf)` = `hiResTtfBuilt()`. The note at `map_pick.cpp:101-102` remains for builds without FreeType,
  worded `hires_text_font=ttf: this build has no FreeType; TrueType maps are not read`.
- The AA-on-CLUT8 warning (`sci/graphics/hirestext.cpp:166-176`) never fires for TTF faces.

### 3.6 Where fonts live

1. `data:hires_text/fonts/<family>/<file>` from the **ttf-ko1** pack (game folder, next to the executable, or an extrapath), through
   the existing `data:` rule (`hires_files.cpp:87-100`). Unchanged.
2. **New: members of ScummVM's font archives** (O-7). This applies only to a `data:` path with a font extension
   (`.ttf .otf .ttc .otc`) that disk and `SearchMan` do not have.
   - `HiResDiskFiles` then looks for the member in `fonts.dat` and, **independently**, in `fonts-cjk.dat`.
   - Each archive file is searched for in the same roots (extrapaths, `DATA_PATH`) and then `SearchMan`.
   - The archives are opened **lazily** on the first such miss, kept, and deleted in `~HiResDiskFiles`. The temporary
     `HiResDiskFiles` of `hires_defaults.cpp:280` therefore never opens a zip.
   - The member name passes `isSafeDataPath` (`hires_files.cpp:57-66`).
   - Located paths look like `archive:fonts-cjk.dat/NotoSansKR-Bold.otf` (an internal prefix, like `kSearchManPrefix`).
   - A zip member stream is decompressed in memory (2.3 MB for NotoSansKR-Bold, held twice while it is read: 3.3), which is fine on
     desktop.
   - **As built (T3b `780aef96e9b`; rules accepted in rev 9):** font extensions only, only when `hiResTtfBuilt()`, `fonts.dat` and
     `fonts-cjk.dat` opened lazily and independently (roots first, then `SearchMan`), located path `archive:<archive>/<member>`
     (`kArchivePrefix`, `hires_files.cpp:37,142` on `ko-2026.4-ttf-impl`), archives deleted in `~HiResDiskFiles`. `test/module.mk`
     links `libcompression.a` after the engine libraries; the archive tests use a stored-zip fixture and are guarded by `USE_ZLIB`.
     A missing archive is probed again on each miss (mutant A5, unobservable from the outputs; left as is).
   - The archive lookup runs only when `hiResTtfBuilt()`: without FreeType the face could not draw anyway, and a build without zlib
     could not inflate a member. DOS therefore makes no extra lookups for any name, `.otf` included (the shipped
     `cjk=data:NotoSansKR-Bold.otf`).
   - **Side effect** under `hires_text_font=auto`: a pack whose SVF and bitmap maps are unavailable now gets `HIRESTTF.MAP` drawn in
     Noto Sans KR from `fonts-cjk.dat`, instead of the engine's default map. That is a visible change without any setting; the
     owner accepted it (O-7). With today's packs it can only happen for LB1 and Camelot, the two packs that ship `HIRESTTF.MAP`.
3. **System fonts (`sys:`)**: not in P10 (O-6); the optional T6 is not scheduled. The design, for later, is a fixed per-OS list,
   without fontconfig:
   - Windows: `%WINDIR%\Fonts\malgunbd.ttf` / `malgun.ttf`.
   - macOS: `/System/Library/Fonts/AppleSDGothicNeo.ttc`, index by family/style name.
   - Linux: `/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc` and the Fedora/Arch paths, with the KR face picked by family
     `Noto Sans CJK KR`.
   - Android: `/system/fonts/NotoSansCJK-Regular.ttc`.
   - iOS: unverified.
4. Size limits: `[load] whole` is capped at 16 MB. Streamed TTF files have no limit, and `hires_text_whole_kb` does not apply to TTF
   faces (documented).

### 3.7 Settings and log lines

- `hires_text_font=ttf`: `HIRESTTF.MAP` first on FreeType builds. `auto` is unchanged.
- New `hires_text_ttf_hinting = auto|normal|light|none` (auto = `normal`, overridden per face by `[ttf] NAME.hinting`). It is parsed
  by `parseHiResOptions`, accepted in `defaults.ini` rows (`hires_defaults.cpp` key list) and added to `kLoggedKeys`
  (`hires_options.cpp:144-145`). The resolved-settings log prints `Hi-res text: hires_text_ttf_hinting=... (origin)`. The key
  comment of `defaults.ini` (`dists/engine-data/hires_text/defaults.ini:12-13`) is left as it is (no edit to that file); the key is
  documented in `hires-map-v3.md`, which also says that the `defaults.ini` key comment does not list it yet (it is updated with the
  owner's all-at-once font change, O-8). **Built in T3b** (`e217e718a8f`): option, defaults key, logged key and
  `HiResBuildParams::hinting`, which the three engines fill from `_options.ttfHinting`; a face's `[ttf] NAME.hinting=` still wins.
  The default stays `normal`; whether serif faces get `light` (O-2) is still open for the owner after the T4 gallery.
- `render_target` is unchanged. Desktop `auto` with an AA map picks rgb888 where offered. The SDL surface mode does not offer it
  (`hires-map-v3.md:127`). T0: `gfx_mode=opengl` offered a 4-byte format (`ABGR8888`, classified as rgb888 by SCI) under Xvfb with
  llvmpipe only; real GPU drivers are not verified (a T4/T5 check on a real desktop).
- One debug line **per sized face** (not per set) when it is created:
  `Hi-res text: face ko = NanumGothic-Bold.ttf #0 18 px (normal hinting, ascent 15, height 18, FreeType 2.13.2)`.
  Built in T3b as `debug()`; the library also keeps these lines for `takeLogLines()`, but only after `setKeepLogLines(true)`
  (`ttfface.cpp:762`), which only tests call (rev 9: the store is for tests, off in the games).
- No `defaults.ini` change. A `[windows]`/`[macos] hires_text_font=ttf` row is not part of P10 (O-8); it belongs to the owner's
  all-at-once font change. The current rows (`[dos] render_target=clut8`, `hires_text_whole_kb=64`; `[dos:scumm:loomtwn]
  render_target=rgb555`) are untouched.

### 3.8 Engines (no `#ifdef`)

- **SCI and SCUMM create their face cache before the pick.** Today `_faces` is made after it (SCI `hirestext.cpp:83`, SCUMM
  `hires_text.cpp:87`); `HiResPickContext.faces` needs it at the pick (SCI `:71`, SCUMM `:76`), so the `new HiResFaceCache(*_files,
  options.wholeKb * 1024)` line moves above it, unchanged. AGI already makes its cache after the pick (`:97`) and its pick needs no
  cache (fixed CLUT8 target, extension rule only), so AGI stays as it is.
- **SCI and SCUMM keep what the re-pick needs.** `setScreenFormat` (SCI `:119-142`, SCUMM `:119-131`) re-runs the pick (3.5), but
  today neither engine keeps the pick's inputs (no `_options`, `_gameDir` or `_langFolder` in `engines/sci/graphics/hirestext.h` or
  `engines/scumm/hires_text.h`; AGI keeps `_options`, `agi/hirestext.h:147`). Both engines store the `HiResOptions`, the game
  directory, the language folder and the qualifiers given to `setup()`, so that the re-pick runs the same path (kind order or
  `hires_text_map`, then the default-map fallback) with only `offered` changed.
- **SCI** `hirestext.cpp`: the pick context (`offered`, `textLayer=false`, `_faces`) is passed in (`:71`). `:86-91` take
  `_pick.target` and `_pick.blend`; `loadTargetSections` (`:91`, `:138`) goes. `:144-150` `anyCoverageFace` moves into the pick.
  `:167-171` -> `set->hasCoverage()`. `params.ttfDraws` is set, and `setScreenFormat` (`:119-142`) re-runs the pick when the rule
  turns false.
- **SCUMM** `hires_text.cpp`: the same (`:76`, `:89-92`, `:119-131`, `:133-139`, `:156-161`), with `textLayer` from `setTextLayer`
  (`hires_hooks.cpp:57-60`) and a stored `_blend`. `:206`, `:270` keep `getChain(c)->has(cp)` on `HiResSourceChain`.
- **AGI** `hirestext.cpp`: the pick keeps `q.target = clut8` (`:86`) and passes a context with `textLayer=false`
  and no face cache (a fixed target needs no coverage probe; the TTF test is the extension rule); `:105-110` stay (untargeted resolution; `anyCoverageFace` via the TTF-aware `probeBpp`); `buildSet` (`:199-207`) sets
  `params.ttfDraws` from `_target`/`_blend`; `:220-222` -> `set->hasCoverage()`; `:276`, `:297` unchanged.
- `SvfFont` (`graphics/fonts/svffont.*`) is untouched.

**Does AGI need TrueType? No.** AGI draws one fixed 16x16 cell per character at one size (`kCell`, `engines/agi/hirestext.h:59`,
`:205-206`), so a run-time rasteriser buys nothing a baked face does not. Its RGB look is already served by SVF AA faces (the LSL1 AGI
pair `[font:rgb] face=spoq16aq,spoqb16j,fb` / `[font:clut8] face=diygb16q,diygb16j,fb`, `docs/korean/agi-rgb.md:15`), no AGI pack ships
`HIRESTTF.MAP` (`build_agi_lsl1.py:44`), and AGI's pick requires a usable CLUT8 chain (`:83-86`), so a TTF-only map could never be
its map. P10 therefore does **no AGI-specific TTF work**. Because the rule is generic, a TTF face in an AGI `[font:rgb]` chain would
still work at no extra code: the 16x16 `_cell` plane exports 8-bit coverage to the 256-byte RGB cells (`glyph(cp, rows, coverage)`, `:283`,
`:301-306`), and the cell clip (`:294`) bounds any overhang. Only the AGI changes the seam forces (accessors, `ttfDraws`,
`hasCoverage`) are in P10; an AGI TTF test is not.

### 3.9 Compose speed with 8-bit coverage

`Blend16` misses on almost every 8-bit edge pixel (1.2). T0 measured it (a standalone model of `text_compose.cpp`, `g++ -O2`, host;
P10-notes 6): per partial-coverage pixel at rgb565, a 2 bpp row costs 3.4 ns with the table and 4.1 ns direct; an 8-bit row where
every edge pixel misses costs 12.8-13.6 ns with the table against 4.1 ns direct, i.e. the table is **about 3x slower** in the worst
case (the "about 40x" in the agy review was never confirmed and is withdrawn). A real TTF row repeats coverage values, so the true
penalty lies between. The direct path was therefore planned for T4, and **T4 built it** (`b7363c154da`, then `269c028ba84` after
the review):

- No new flag: the plane already knows. `TextPlane` exposes `hasFineCoverage()` = `!_coverage.packed()` (`banded_plane.h:62`;
  the plane unpacks on the first value that is not a multiple of 17, 3.3). This also covers 8 bpp SVF faces (`NG16P8`), which miss
  `Blend16` in the same way, which a flag set only by TTF sources would not.
- One routine decides and composes: `TextCompose::composeRows(plane, rect, dst, pitch, originX, originY, fmt, palette, mode)`
  with `blendsDirectly()` = kBlend, 2-byte format, fine coverage and no MMX (`text_compose.cpp:374-386` on `ko-2026.4-ttf-impl`).
  `compositeRect()` (`:411`) **and the SCI driver** (`UpscaledGfxDriver::compositeText`, `engines/sci/graphics/drivers/upscaled.cpp:199-202`)
  call it. SCUMM already blended with `blendPixel()`; AGI keeps its own `convertSpan` table (last bullet).
- Measured (rgb565, 1920x20 px of NanumGothic-Bold coverage, host): the SCI driver path **34.2 -> 6.5 ns/px** with 8-bit coverage
  (`compositeRect` 29.3 -> 6.3); a 2 bpp plane keeps the table and is unchanged (2.45 vs 2.71 ns/px, noise and the clip). A test
  compares every pixel of `composeRows` with a per-channel formula written in the test, over rgb565, rgb555, argb4444, xrgb8888
  and argb8888, packed and fine planes, kBlend and kThreshold; the mutants are in P10-notes "T4".
- **Lesson (rev 9):** the first T4 implementation put the direct path in `compositeRect()`, which no game calls for SCI (the
  driver had its own table loop), so the measured gain reached no game until the review found it. Any optimisation task names the
  production call path of each engine it targets and measures and tests on that path.
- A DOS plane stays packed unless an 8 bpp face draws (no shipped DOS map has one), and the MMX paths (`g_mmxMode`,
  `composeBlend16Runs/MMX`) are untouched (`!useMMX()`). A **non-MMX DOS machine with an 8 bpp face** now blends directly: about
  3 divides a pixel against about 128 per table refill, so probably no slower, but **not measured on real hardware** (a T5
  real-hardware item). DJGPP sizes after the change: sci 7,978,700, agi 6,211,431, scumm 8,577,773 bytes.
- AGI's RGB path composes through its own `RgbBackBuffer`, which also uses `Blend16` for 2-byte formats
  (`engines/agi/rgb_screen.cpp:48-49`). Since AGI needs no TTF (3.8), P10 leaves it as it is; should a map ever name a TTF face for
  AGI, the same measurement and flag would apply there.

## 4. Per-platform availability (after P10)

| Platform | TTF faces | Fonts | AA target | Tested in P10 |
|---|---|---|---|---|
| Linux (SDL) | yes | ttf-ko1, fonts-cjk.dat | rgb888 if offered, else rgb565 | **required** (O-11): unit, golden, game runs |
| Windows (SDL) | yes | same (no `sys:`, O-6) | same | **required** (O-11): build + one game run (native; Wine only as a smoke run) |
| macOS | yes | same | same | build if a host exists, else listed untested |
| Android, iOS, libretro | yes when built with FreeType | pack in the game folder / extrapath | rgb565 typical; 2 MB raster budget on mobile | not tested |
| DOS and ports without FreeType | **no**: TTF faces skipped, TTF-only maps passed over, mixed maps resolve as today | SVF/bitmap | CLUT8 / rgb565 (DOS VBE; AGI RGB is opt-in on DOS, `docs/korean/agi-rgb.md`) | T1 DOS gate (O-11: DJGPP build + one DOS smoke run); host tests with the run-time "no FreeType" override |

## 5. File-by-file change list

New files:

| File | Content |
|---|---|
| `graphics/hires_text/glyph_source.h` | (T1, done) `HiResGlyphSource` with the pure-virtual inspection accessors, `SvfRunSource`, `HiResSourceChain` (decl) |
| `graphics/hires_text/source_chain.cpp` | (T1, done) `HiResSourceChain` with the one-source fast path, `SvfRunSource` |
| `test/graphics/hires_text_dump.h` | (T1, done) the text-level dump, the byte-identity gate for every later rendering change; does nothing without a `hires-dump` folder |
| `graphics/hires_text/face_kind.{h,cpp}` | extension and magic detection; pure, all builds |
| `graphics/hires_text/ttf_ascent.{h,cpp}` | pure `chooseAscentFrom()` port (all builds) |
| `graphics/hires_text/ttfface.{h,cpp}` | `TtfFace`, `TtfSizedFace` (library, stream, sizes, cache budget); the FreeType body under `USE_FREETYPE2`, and **failing stubs** in the `#else` branch (every open returns false with `this build has no FreeType`, every query returns 0), so that the suites link in a `--disable-freetype2` build |
| `graphics/hires_text/ttf_glyph_source.{h,cpp}` | `TtfGlyphSource` (view on a sized face; metrics, advance, draw); stub without FreeType |
| `tools/korean/mk_test_ttf.py` | fontTools FontBuilder: `HRTEST.ttf` (glyf, unitsPerEm 1600 so that at 16 px one pixel is 100 units), `HRTEST.otf` (CFF), `HRTEST.ttc` (2 faces with **different** outlines), `HRTESTVF.ttf` (T7: `wght` 100-900, 2 named instances). Glyphs: U+0020 (empty), `A Q g j y` (probes), a glyph with a **negative left bearing**, `가 한 글 뷁`, U+25A1, U+0301 (mark, advance 0), and **grid-aligned rectangles** (`I`, `ㅣ`) for exact tests; `head.created/modified` pinned; `--check` regenerates and compares |
| `test/graphics/hires_ttf_fixture.h` | generated bytes + sha256 |
| `test/graphics/hires_text_source_chain.h` | seam tests (fake source; one-run chain = bare `SvfChain`) |
| `test/graphics/hires_text_ttf.h` | FreeType tests; **compiled and linked in every build** (against the stubs above), each test starts with `if (!Graphics::hiResTtfBuilt()) TS_SKIP("no FreeType")` (CxxTest `TS_SKIP`, `test/cxxtest/cxxtest/TestSuite.h:441-443`). A suite that switches the `hiResTtfBuilt()` override restores it in `tearDown()`, so no later TTF test skips in the FreeType build |
| `test/graphics/hires_text_ttf_golden.h` | 8.2 comparisons; skips when FreeType or the submodule TTF is absent; **a skip is reported and fails the T4 gate** |

Modified files:

| File | Change |
|---|---|
| `graphics/module.mk` | new objects, listed literally (`create_project` reads `MODULE_OBJS` literally, `graphics/module.mk:101`); the FreeType `.cpp` bodies are guarded inside the files |
| `graphics/hires_text/font_set.{h,cpp}` | cache holds SVF faces + `TtfFace` + `TtfSizedFace` (keys of 3.3/3.4), `isCoverage(ref)`, `probeBpp` TTF rule (`font_set.cpp:80-89`, 3.5), global raster budget; `build()` groups SVF runs, applies the size rule (3.4 item 3), skips TTF per `ttfDraws`; `_chains` -> `HiResSourceChain*`; `hasCoverage()`; `[preload]` for SVF only |
| `graphics/hires_text/placement.{h,cpp}` | TTF box helper; the step-down fit guard using `needsFit(..., align)` (`placement.cpp:63-72`) |
| `graphics/hires_text/font_map.{h,cpp}` | `[ttf]` section parsed after `[fonts]`, `HiResTtfOptions`, `HiResFaceRef::variant` in `key()`, messages |
| `graphics/hires_text/id_plan.cpp` | nothing beyond `key()` (it already compares `key()`, `:61-68`, `:128-136`) and the TTF `(key(), name)` rule in `sameChain` (3.4 item 6); tests added for two options of one file and for two names of one file with different `px` |
| `graphics/hires_text/map_pick.{h,cpp}` | `HiResPickContext`, per-candidate target/blend, reload with target sections, usable predicate, `out.target`/`out.blend`, notes |
| `graphics/hires_text/hires_options.{h,cpp}` | `hiResTtfBuilt()` (+ test override), `hiResTtfDraws()`, `hiResFontKindBuilt(ttf)`, `hires_text_ttf_hinting` + `kLoggedKeys` |
| `graphics/hires_text/hires_defaults.cpp` | new key accepted |
| `graphics/hires_text/hires_files.{h,cpp}` | lazy `fonts.dat`/`fonts-cjk.dat` member lookup (font extensions only), `archive:` paths, archive cleanup |
| `graphics/hires_text/text_plane.h`, `text_compose.cpp` | `hasFineCoverage()` (= coverage plane not packed) and the direct path (T0 measured the table about 3x slower on missing 8-bit rows; T4 confirms on `composeSpan` and enables it, 3.9) |
| `engines/sci/graphics/hirestext.{h,cpp}` | 3.8 (pick context, `_pick.target`/`_pick.blend`, re-pick on screen change, `hasCoverage`) |
| `engines/scumm/hires_text.{h,cpp}`, `hires_hooks.cpp` | 3.8 (`_blend`, pick context, re-pick) |
| `engines/agi/hirestext.{h,cpp}` | 3.8 (pick context with the fixed CLUT8 target, `params.ttfDraws` in `buildSet`, `hasCoverage`); no TTF-specific code |
| `test/graphics/hires_text_font_set.h` | `:292`, `:320` -> `getSvfRun(i)->getScaleNum/Den` (accessor lines only) |
| `test/graphics/hires_text_shipped_maps.h` | `:124-126` -> `getFaceCount()`/`getFaceStatus(0)` |
| `test/engines/sci/hirestext.h` | `:113-119` `chainBpps()` -> `getFaceBpp()` |
| `test/engines/agi/hirestext.h` | `:340-345` `chainBpps()` -> `getFaceBpp()` |
| `test/graphics/hires_text_hires_options.h` | `:137-144` `hiResFontOrder(ttf)`: without FreeType ttf is never in the order; on a FreeType build it is, and with the override forcing false it is not (that two-state case under `#ifdef USE_FREETYPE2`, else `TS_SKIP`) |
| `test/graphics/hires_text_map_pick.h` | per-candidate target cases (B2) |
| `docs/korean/hires-map-v3.md`, `docs/korean/DESIGN.md` 5.2, `docs/korean/plans/P10-notes.md` | docs, results |

Not changed: `graphics/fonts/ttf.*`, `graphics/svf/*`, `backends/platform/dos/*`, `engines/agi/rgb_screen.*` (3.9),
`dists/engine-data/hires_text/defaults.ini`, every pack map, the harness builders. The harness `mapcheck` is rebuilt against the new
parser. `test/module.mk` needs no change: the new suites are named `hires_text_*.h` and match its glob (`test/module.mk:19`); the
generated fixture is named `hires_ttf_fixture.h` on purpose so that the glob does not take it as a suite.

**`docs/korean/PATCHES.md`.** Its rule (`PATCHES.md:3`): "New files never conflict and are not listed"; a row names the topic, the
**upstream** file, the change and why. The SCI, SCUMM and AGI hi-res files (`engines/sci/graphics/hirestext.*`,
`engines/scumm/hires_text.*`, `hires_hooks.cpp`, `engines/agi/hirestext.*`) and all of `graphics/hires_text/` are Korean-topic files,
not upstream files, so they get no row. P10 adds **one** row, in the style of the P8/P9 rows (`PATCHES.md:108`, `:112`):

| Topic | Upstream file | Change | Why |
|---|---|---|---|
| `ko/01-core` | `graphics/module.mk` | (P10) `hires_text/source_chain.o`, `hires_text/face_kind.o`, `hires_text/ttf_ascent.o`, `hires_text/ttfface.o`, `hires_text/ttf_glyph_source.o` (the form of `graphics/module.mk:28-43`) | TrueType/OpenType faces for the hi-res text (`docs/korean/plans/P10-truetype-opentype.md`) |

T1 added this row with `hires_text/source_chain.o` only (`docs/korean/PATCHES.md:16` on `ko-2026.4-ttf-impl`); T2 extends the same row
with the four other objects (not T5 task 21).

If T0 finds that a port needs a build change for FreeType (none is expected: `USE_FREETYPE2` exists, `configure:187`), that upstream
file gets its own row then.

## 6. Phases, sizes, review gates

Every phase ends with:

- `make test` on the native FreeType build, with no skipped TTF test;
- `make test` on a `--disable-freetype2` host build, where the TTF tests skip and everything else passes;
- for every phase that touches a rendering path (`font_set`, `source_chain`, `placement`, `build()`, compose, the engines' text
  code): the **text-level dump** re-run against base `c95649b761c` (`test/graphics/hires_text_dump.h`, runs only with a `hires-dump`
  folder in the working directory; T1 evidence in `~/work/tmp/p10-impl-t0/dump-evidence/`). Every shipped SVF/bitmap
  configuration must stay byte-identical; only TTF configurations may change. **From T3b on** the reference for the whole dump of
  the TrueType-aware tree is md5 `f7d0844e220eb233b3a7b1f8166cb18b`: the 360 `hiresttf.map` lines (LB1, Camelot, LB2) now build,
  because the `cjk` face resolves from `fonts-cjk.dat` (TOTAL built 8910 -> 9270, nobuild 450 -> 90); without those lines and the
  TOTAL line both base `c95649b761c` and the new tree hash to `23500b1a347f112e3c10c3c9a622b91e`, which stays the check against base. **Frame diffs alone are not evidence**: native runs
  are not frame-synchronised and animation differs between any two runs (T1 lesson), so frames are a look check, not a gate;
- an **independent review** by two lanes that did not implement it (an in-session Claude reviewer; agy over ACP; the codex lane
  when it is back). The reviewers get the diff and this plan, not the implementer's conclusions. Findings go back to the
  implementer by resume, and the next phase starts after the gate.

| Phase | Content | Days | Gate |
|---|---|---|---|
| T0 | Spike, no engine commit. Checks: FreeType per build (Linux, Windows; macOS/Android/iOS where cheap); whether OpenGL offers rgb888 to SCI; Pillow 10.2.0 load flags, `PIXEL` rounding, raqm effect on the probe box, strikes; system vs Pillow FreeType build options (`ftoption.h`); a measured version pair for the golden tolerance; cold-glyph time at P and 2P (O-12); `Blend16` vs direct blend on 8-bit rows; test count before T1 | 1 | facts in P10-notes; tolerance numbers fixed (the owner decisions O-1..O-13 are already in, section 12) |
| T1 | Seam (`HiResSourceChain`, `SvfRunSource`, accessors), `HiResFontSet` and the SCI, SCUMM and AGI engines moved, `hasCoverage`; no TTF | 3-4 | test sources change **only at the listed accessor lines** (four files, section 5); goldens and expected strings unchanged; the **text-level dump** (`test/graphics/hires_text_dump.h`) byte-identical between base `c95649b761c` and the new tree; native frames as a supporting check only; **DJGPP build compiles and links**, one QEMU smoke run of a Korean pack (O-11), DOS text timing under QEMU `-icount` at the base value. **Done** (`718605054c4`, review GO): dump md5 equal over 9360 configurations / 43.8 M draws, 1344 tests in both host builds, DJGPP exit 0, timing 1991-1993 ms vs base 1993-1996 ms |
| T2 (**done**, `3ddb0382d19`) | `face_kind`, `ttf_ascent` (mkfont `0a7f037` rule), `TtfFace`/`TtfSizedFace`/`TtfGlyphSource` (with the source contract of 3.1 and the linear advance of 3.3) and their no-FreeType stubs, error paths, shared cache, the face-cache/build wiring (task 9b), the four other `PATCHES.md` objects, test font + fixture, unit tests | 3.5-4.5 | units green; ASan clean; the no-FreeType build links and skips; the text-level dump still byte-identical to base for every shipped SVF/bitmap map (task 9b touches `build()`) |
| T3a (**done**, `26988f65cbc`) | Map: `[ttf]` keys and rules, `variant` keying, size rule (3.4 item 3) with the worked-case table as tests, the fit guard with both `align` rules, mixed chains | 2 | parser tests (each message exact); every worked case A-L a test; mapcheck over the 2 shipped HIRESTTF.MAP files (LB1, Camelot) and every other shipped map with no new warning |
| T3b (**done**, `4395c24fcaa`) | Pick: context, per-candidate target/blend from the untargeted map, reload with target sections, usable predicate, AGI's fixed CLUT8 target, the `hires_text_map` branch and the default-map fallback, `ttfDraws`, `isCoverage`/`probeBpp`, re-pick on screen change, archive lookup, hinting setting + log | 3-3.5 | pick tests: TTF-only map passed over on CLUT8 / `blend=off` / Towns layer / no FreeType; `hires_text_map=HIRESTTF.MAP` on CLUT8 / `blend=off` / no FreeType refused, the engine falls back to its default map and draws (no empty set); the default-map path sets `out.target`/`out.blend`; the re-pick on a screen change takes the same path; mixed map on no-FreeType resolves to CLUT8; `[font:clut8]` alternative accepted; map `[render] target=clut8` passed over; `[render:rgb] blend=off` not consulted; unoffered rgb -> clut8 passed over; RGB -> CLUT8 screen change re-picks; AGI never picks a map whose CLUT8 chain is TTF-only; every shipped pack's pick and target unchanged |
| T4 (**done**, `5caa269a1c3`) | Golden comparisons (8.2), compose speed fix if T0 asked for it, native runs, screenshots, RSS, timing | 2-3 | owner views screenshots beside the SVF AA runs; goldens ran: on the FreeType host `./test/runner > log 2>&1; rc=$?; test $rc = 0 && ! grep -q GOLDEN-SKIPPED log`, or with a `hires-test-fonts-required` file in the working directory so that a missing font or FreeType fails the test itself (the real fonts in `hires-test-fonts/`); measurements in P10-notes |
| T5 (next) | Windows build + run (required, O-11); the FreeType versions and a FreeType check of the Windows (vcpkg), Android and iOS builds recorded (T0 could read them only from source); OpenGL rgb888 on a real GPU; macOS build if a host exists; the real-hardware items (non-MMX DOS with an 8 bpp face, 3.9); docs deferred by T3b/T4: `hires-map-v3.md`, the `defaults.ini` key comment (with the owner's font change, O-8), the `PATCHES.md` rows; the O-2 decision (owner) | 2-2.5 | Windows run passed; versions recorded in P10-notes; docs review; O-2 answered |
| T6 (not scheduled, O-6) | `sys:` system fonts | 1.5-2 | only if the owner asks later |
| T7 (optional, O-10) | variable fonts: `instance`, axes, `HRTESTVF` tests | 1.5-2 | starts when the owner calls it; same gates |

Total T0-T5: **16.5-20.5 days** (rev 8: 16-20, rev 3: 15-19; rev 2 stated 13-18, though its rows summed to 14-18). Against rev 2, one day is the
AGI side of T1 (its RGB path and its tests arrived after rev 2) and the AGI and `probeBpp` cases of T3b; rev 4 adds half a day to
T2 (stubs, wiring task 9b) and half a day to T3b (the explicit and default-map branch); rev 9 adds half a day to T5 (the docs, the
port FreeType checks and the real-hardware items that T3b/T4 deferred). T0-T4 are done; **T5 remains (2-2.5 days)**. With T7:
18-22.5 days.

## 7. Ordered task list (for sonnet implementers)

Each task is TDD: write the test, see it fail, implement, see it pass, then commit with the trailer `Assisted-by: Claude Code`. Do not
change shipped maps, presets or `defaults.ini`. Scratch space goes under `~/work/tmp/scummvm-ttf-*`. Each task is checked on both
host builds (with and without FreeType).

**T1: seam**

1. `glyph_source.h` (`HiResGlyphSource`, `HiResSourceChain`); `test/graphics/hires_text_source_chain.h` with a fake source: `has` /
   `sourceFor` order, missing advance from the last source, max metrics, `isCoverage`.
2. `SvfRunSource` + `HiResSourceChain` (`source_chain.cpp`). Test: a one-run chain equals the bare `SvfChain` (width, ascent, descent,
   drawn coverage, missing advance) for the `svf_aa.h` ChainPJ/ChainLPJ strings and the golden line of
   `test_perCodePointIsTheGoldenLine` (`hires_text_font_set.h:94-99`, non-zero missing advance).
3. `HiResFontSet` on `HiResSourceChain` + accessors; change the four test files at the listed lines only (section 5:
   `hires_text_font_set.h`, `hires_text_shipped_maps.h`, `test/engines/sci/hirestext.h`, `test/engines/agi/hirestext.h`); all
   suites unchanged, including the AGI `rgb_screen.h` suite.
4. `hasCoverage()`, `HiResFaceCache::isCoverage(ref)`; move SCI (`:167-171`), SCUMM (`:156-161`) and AGI (`:220-222`) off
   `getFace()->getBpp()`. Text-level dump vs base; DJGPP build + QEMU smoke + `-icount` timing (O-11).

T1 is **done** (`2510b5091f9`, `0f1b50e5ea8`, `61a48c12f64`, `dd47b4983ef`, `718605054c4`; notes `b9fd831a871`). Deviations
from the tasks above, all accepted (P10-notes "Deviations"):

- `isCoverage(ref)` exists and AGI uses it, but SCI and SCUMM `anyCoverageFace` keep `_faces->get()->getBpp()` until their
  coverage test moves into the pick in **T3b** (task 15); a second file open now would cost more than it saves.
- The interface gained `getFaceCount`/`getFaceBpp`/`getFaceStatus` (pure virtual) and `getSvfRun()` (default nullptr);
  `SvfRunSource` is declared in `glyph_source.h`; both classes are NonCopyable (3.1).
- Invalid code points map to U+FFFD in `HiResFontSet::substitute()` (3.1), with tests.
- The one-source fast path and its source contract (3.1).
- The engine changes went into the same commit as the font-set change (the build breaks in between).
- DOS timing is measured under QEMU `-icount` (deterministic, not a 486); the plain-QEMU "within noise" was meaningless.
- The old P8 golden dump no longer exists; `test/graphics/hires_text_dump.h` replaces it as the byte-identity gate.
- The `PATCHES.md` row for `hires_text/source_chain.o` landed in T1 (the four other objects follow in T2).
- Tests and code of each commit were committed together (the only red state was a compile failure).

**T2: TTF faces**

5. `mk_test_ttf.py` + fixture + `--check`.
6. `face_kind`: each magic, SVF, garbage, empty; extensions.
7. `ttf_ascent`: the pure port of `choose_ascent_from()` at svf-fonts-open `0a7f037` (`mkfont.py:445-482`), as a table test
   against values of that Python function (every branch: line fits; union fits; Hangul box fits; Hangul taller than the cell; no
   Hangul box with ink fitting, Latin, and the `cell - descent` fallback).
8. `TtfFace`: library with pinned properties; stream and whole open; collection index (distinct outlines); bad index message;
   no-Unicode-cmap and non-scalable refusal; read-error stream; lifetime under ASan.
9. `TtfSizedFace` + shared global LRU: shared between two users; eviction at a tiny budget; oversize glyph not cached; failed glyph
   remembered; space cached empty; advance map without rasterising.
9b. **Wiring:** `HiResFaceCache` opens a ref with a font extension as a `TtfFace` (by the same kind rule, with the
   extension/magic mismatch refusal of 3.2), and `build()` makes a `TtfGlyphSource` for it between SVF runs. Test: a chain
   `face=ttf,ng16p` builds two sources in order; a misnamed file is refused with its warning; without FreeType the TTF ref yields
   no source and one note.
10. `TtfGlyphSource`: metrics (3.3), `chooseAscent` with mkfont's inputs, max width not from `max_advance`, mark advance 0,
    **advance = `linearHoriAdvance` rounded half to even** (3.3; test against mkfont's advances for NG16P and for the 35 GowunBatang
    17 px Latin glyphs where hinted and linear differ), placement with negative bearing; **the source contract of 3.1**: for a code
    point whose glyph index is 0 (`.notdef`, not in the cmap) `getAdvance` returns `getMissingAdvance()` and `drawCoverage` draws
    nothing and never loads or renders glyph 0 (test: a one-source TTF chain, which skips `has()`, asked for U+10FFF0 and for a
    missing Hangul syllable, gives the missing advance and an untouched plane); **exact** coverage tests on the grid-aligned rectangles with `hinting=none` (version
    independent); `가` at 16 px exact only if the FreeType version equals the one recorded, else ink box and coverage sum within
    the T0 tolerance.
11. End-to-end `chooseAscent` against values dumped by mkfont **`0a7f037`**'s `choose_ascent()` (a T0 script importing that
    file, as `~/work/tmp/p10r3-review/asc.py` does; the table is checked in with the commit named) for NanumGothic-Bold 16/16 and
    18/18, GowunBatang-Bold 17/16, 18/18 and 18/16, NotoSansKR-Bold 16, and BM JUA 17/16 (a font-apply face baked without
    `--ascent`). Written in T2; executed with the fonts present in T4 (they skip when the fonts are absent, and the T4 gate
    requires that they ran).

T2 is **done** (`c3d63d5f316` .. `3fd01aac72f`, review fixes `f4bcf9b645d`, `25aa00ab294`, `29004d67dfc`, notes `3ddb0382d19`).
Gates (P10-notes "T2"): host `make test` OK on the FreeType and `--disable-freetype2` builds (0 `GOLDEN-SKIPPED` with the fonts
present; the 3 expected `... no FreeType` lines without FreeType); the text-level dump byte-identical to base `c95649b761c` (md5
`706162fe9674796a24996ac003816680`, after the review fixes too); ASan 0 lines on the TTF, wiring, font-set and real-font suites; DJGPP
sci/agi/scumm link without FreeType; `chooseAscent` equal to mkfont `0a7f037` on 8 real-font rows and the test fonts; NG16P and
GowunBatang 17 advances equal the linear rule (replacing it by the hinted advance fails 70 assertions); the mutation table of the
review (every mutant caught or shown equivalent/unobservable). Recorded T2 deviations, all accepted: skipping tests `return` after
`TS_SKIP` (no exceptions); `.notdef` = glyph index 0; probe ink measured with the face's own flags; ascent measured only when the line
does not fit; ranges 4..255 / 1..1024; missing advance 0; `hiResTtfBuilt()` = compile-time for now (the override comes in T3b); the
extension rule applies to the ref's file name, and `get()` reads 4 magic bytes to refuse a TrueType file as SVF; the
`SvfRunSource` exception for non-scalar values (0 where the run lacks U+FFFD, kept for byte-identity); provisional sizing in
`build()` until T3a; `probeBpp`/`isCoverage` for TTF refs, surfacing `TtfLibrary::takeWarnings()` and `[preload]` move to T3b.

**T2 must not reach a release without T3b**: until `ttfDraws` (T3b) exists, a TrueType map picked on an 8-bit (CLUT8) target builds
TrueType chains there, which the AA-only rule forbids. Merging T2 into a release branch waits for T3b.

**Review lesson (T2):** the first ascent code called the rule with the Latin flag false for a face without Hangul; the 68-row
table test of the pure function passed, because the bug was in the caller's flag, not in the function (28 of 47 rows wrong on
DejaVuSans). From T3a on, **mutation testing is the standard**: each task's report lists the mutants tried against its own code
(flipped flags, dropped calls, off-by-one ranges, a skipped cache touch) and shows each caught, or argues why it is equivalent or
unobservable, as the T2 review table does.

**T3a: map**

11b. **Failed glyph advances the missing advance** (decision of rev 7, 3.2). T2 code returns 0: `TtfSizedFace::getAdvance`
    (`graphics/hires_text/ttfface.cpp:426-441` on `ko-2026.4-ttf-impl`) answers 0 for a failed glyph and `TtfGlyphSource::getAdvance`
    (`ttf_glyph_source.cpp:52-58`) passes it on. Change: `TtfGlyphSource::getAdvance` returns `_missing` when the sized face reports
    the glyph failed (a small accessor `TtfSizedFace::isFailed(cp)`, or a negative return mapped by the source; a few lines, not
    one). Rule for consistency: an advance once answered for a glyph does not change, so a render failure found after the advance
    was answered draws nothing but keeps that advance (measure and draw must agree within a line; today the failed check comes
    before the advance cache, `ttfface.cpp:428`, so the order is swapped). Test: a source with a non-zero
    missing advance (set in the test) and a glyph made to fail at load (bad glyph in a fixture) and at render (over the size cap)
    advances the missing advance and draws nothing; the dump stays byte-identical (no shipped map has a TrueType source).
12. `[ttf]` parse: keys, ranges, clamp warnings, tags, T7 keys reserved, inline faces untouched; `variant` in `key()`; two options
    of one `.ttc` are two faces in cache, `sameChain` and the duplicate warning.
13. Size rule in `build()`: every worked case A-L of 3.4 as a test (fixture TTF + NG16 SVF fixtures); `scale=1` (`m = 2`,
    rasterised at 2P, O-12); `chainFactor` failure; the fit guard under `align=cell` and `align=game`.

T3a is **done**: `4afa46ee925` .. `32d35683afa` (red test commits first, each shown failing), review round `7217f2ab644`,
`cf522398932`, notes `a10f9ba01b4`, `26988f65cbc`. Gates (P10-notes "T3a"): host runner exit 0 on both builds (0 `GOLDEN-SKIPPED` on
the FreeType build, the 3 expected lines without FreeType); ASan 0 lines on the sizing, TTF, wiring, font-map, id-plan and font-set
suites; AGI golden 18 OK; mapcheck over the 57 maps of the dump set 0 warnings; DJGPP sci/agi/scumm link without FreeType; the
text-level dump byte-identical to base `c95649b761c` (md5 `706162fe9674796a24996ac003816680`, after the review fixes too); the
Opus review checked the code against an independent Python model on **7,652,664 cases with 0 differences**. Mutants: M01-M36 of the
implementer and X02-X22, M3/M4, M32 of the review; every one caught, or shown equivalent (M12: `sizedFace` clamps the ascent itself)
or unobservable (X02 guard cap 8 -> 7, X08 floor 4 -> 5: no reachable input needs more than 2 steps or a fit below 5 px). Task 11b
is in (`isFailed`, `advanceFailed`, the advance cache before the failed set).

**T3b: pick and build rules**

14. `hiResTtfBuilt()` with its run-time override, `hiResTtfDraws()` (including `blend=off` on RGB, O-13), `hiResFontKindBuilt(ttf)`;
    `hires_text_hires_options.h` order tests (both states on the FreeType build, the override forcing false; false only without
    FreeType, where the override has no "true"); `probeBpp`/`isCoverage` TTF rule (8 when built and located, else 0) in both
    states on the FreeType build.
15. `pickHiResMap` context: per-candidate target/blend from the untargeted map, reload with target sections, usable predicate, a
    query that already carries a target (AGI), the explicit `hires_text_map` branch and the default-map fallback, notes; the T3b gate
    cases; every shipped pack's pick and target unchanged.
16. Engines: SCI/SCUMM `_pick.target/_pick.blend`, SCUMM `_blend`, re-pick on `setScreenFormat`; AGI `params.ttfDraws` in
    `buildSet` from `_target`/`_blend`; engine suite cases for the re-pick (SCI, SCUMM) and for an AGI map whose CLUT8 chain is
    TTF-only (not picked).
17. Archive lookup in `hires_files` (font extensions only, only when `hiResTtfBuilt()`, lazy, independent archives, cleanup,
    `isSafeDataPath`) with a tiny zip fixture; `fonts-cjk.dat` without `fonts.dat`; no lookup with the override off.
18. `hires_text_ttf_hinting` + defaults key + log line; per-sized-face debug line.

T3b is **done**: `86ca0e186be` .. `4395c24fcaa` (each pair red tests, then the implementation: options `8d1b033ea9a`, pick
`60c41b28692`, SCI `cdbdbf1ac4b`, SCUMM `ae60ae46c9a`, AGI `40128b21c44`, archive `780aef96e9b`, hinting and log line `e217e718a8f`,
`[preload]` `a8932e0c86e`; review fixes up to `7330622e771`). Gates (P10-notes "T3b"): the text-level dump md5 `f7d0844e...`, with only
the 360 `hiresttf.map` lines changed against base (section 6; the earlier T3b value `706162fe...` was stale, from a binary built before
`hires_files.o` was rebuilt); the pick dump (24 game folders + 57 explicit maps x sci/scumm/agi x clut8/rgb565 x `hires_text_font`
auto/ttf = 972 lines, scratch `~/work/tmp/p10-impl-ttf/t3b/`) differs from base only in TrueType configurations; DJGPP sci/agi/scumm
link without FreeType; no-FreeType tests print `TEST-SKIPPED-NOFT` instead of returning silently. Mutants: two rounds, every one
caught except A5 (an archive not negatively cached; unobservable). Decisions recorded in rev 9 (section 21): 3.5, 3.6, 3.7.

**T4: verification**

19. `hires_text_ttf_golden.h` (8.2); compose speed (3.9) if T0 asked for it; results in P10-notes.
20. Native runs and screenshots (8.3); RSS and timing.

T4 is **done**: `c62d892940f` .. `5caa269a1c3`. Results (P10-notes "T4"):
- Goldens (`hires_text_ttf_golden.h`, `c62d892940f`, asserting since `aeb83124a07`): NG16P8 17/17 exact; NG16P via `quantize2` 190
  compared, 178 exact, 11 equal inside the cell (cut by the cell), 1 moved (`{U+005C}`). The classes are asserted on FreeType 2.13.x
  and only reported on other versions; the version is printed. Gate: no `GOLDEN-SKIPPED` with the `hires-test-fonts-required` marker.
- ChainPJ composite at rgb565/555/888 (`0eb0f1c22ba`): all 9 glyphs differ by intensity only (8-bit AA against 2 bpp); 0 shift,
  width, stray dot or topology.
- 3.9 direct blend through `composeRows` (`269c028ba84`), numbers and lesson in 3.9; memory in 3.3.
- `cell=glyph` overhang: `test_ttfOverhangLeavesNoGhostPixelsAfterTheBoxIsCleared` (`8f823bfae7a`) passes; no clip was needed.
- Native runs (8.3, Linux/Xvfb, 26 logs): LB1 at rgb565/555 (surfacesdl) and rgb888 (opengl) draws the TrueType faces with complete
  text and the SVF baseline (Latin punctuation looser, one line wraps one word earlier); CLUT8 and `blend=off` pass over with the
  note and draw HIRESVF; without ttf-ko1 the `cjk` face from `fonts-cjk.dat` draws, without it too HIRESTTF is passed over; the
  no-FreeType build gives frames equal to svf; Loom's v3 `HIRESTTF.MAP` draws; a scratch `face=ht,neodg16a` chain draws its third
  source. Not reachable natively (covered by T3b tests): the forced RGB -> CLUT8 screen change and the no-map warning.
- The shipped Camelot `HIRESTTF.MAP` hid the intro text (section 10).

**T5: ports and docs**

21. Windows build + run (required, O-11); macOS build if a host exists; `hires-map-v3.md` (finding 4 at `:155` rewritten, the
    `[ttf]` section, the `hires_text_ttf_hinting` key, the `hires_text_font` row at `:102`, the archive lookup and its
    `archive:` paths, the `[preload]` rule, the note that the `defaults.ini` key comment does not list the hinting key yet) and
    DESIGN 5.2; the `PATCHES.md` rows of section 5. Deferred to T5 by T3b/T4 (rev 9):
    - the FreeType check of the Windows (vcpkg), Android and iOS builds (version and that the TrueType tests run there);
    - the real-hardware items: OpenGL rgb888 on a real GPU, and a non-MMX DOS machine with an 8 bpp face (3.9);
    - the `defaults.ini` key comment, only together with the owner's all-at-once font change (O-8);
    - the O-2 decision (`light` hinting for serif faces), the owner's, after the T4 gallery.

**T7 (optional, O-10): variable fonts**

22. `NAME.instance` and the axis keys (3.2, 3.4 item 2) with `HRTESTVF.ttf`: named instance, axis override, the 32767 limit, GX
    missing -> default instance with one warning, `FT_Done_MM_Var`; `variant` keying of two instances of one file.

## 8. Testing

### 8.1 Host unit tests (`make test`)

- All test headers compile in every build. FreeType-only tests use `TS_SKIP` at run time. Code paths that depend on "FreeType or
  not" (the pick predicate, kind order, `isCoverage`) are tested in **both** states in the FreeType build through the run-time
  override of `hiResTtfBuilt()`, like `hiResSetPlatform` (`hires_options.h:98`). The override can only force **false**: without
  `USE_FREETYPE2`, `hiResTtfBuilt()` is false unconditionally (a forced true would claim TTF while no face can be made). The
  no-FreeType build therefore tests the false state only, and the two-state cases are guarded to the FreeType build.
- The no-FreeType host build is part of every gate and stands in for DOS on the host. The DJGPP build and the QEMU smoke run are
  the T1 DOS gate. It links the TTF suites against the `ttfface.cpp` stubs.
- The run-time override of `hiResTtfBuilt()` is restored in every `tearDown()` that changed it; the FreeType gate counts skipped TTF
  tests and fails on any, which would catch a leaked override.
- ASan build of the suite: 0 sanitizer lines.
- The test count before T1 is recorded in T0.

### 8.2 Golden comparisons against the SVF AA path

Pixel equality with `NG16P8` (8 bpp) and `NG16P` (2 bpp, via mkfont's `quantize2`) is asserted **only** for glyphs where all of the
following hold:

- mkfont's horizontal nudge was 0, i.e. ink `left >= 0` and `right <= cell_w` at the pen (`mkfont.py:718-731` at `0a7f037`). Other glyphs are
  compared after aligning ink boxes, and the shift is reported as its own class.
- The ink lies inside the cell vertically (`--clip-cell` cuts the rest).
- The ascent is the same: NG16P/NG16P8 have none given; `NGOTB16` comparisons set `[ttf] NAME.ascent=14`.
- The same load flags as Pillow (T0) and the same FreeType version and build options as Pillow's bundled 2.13.2. The test prints
  `FT_Library_Version` and the recorded bake version.

Otherwise the test asserts the **tolerance fixed in T0 from a measured version pair**: T0 measured FreeType 2.13.2 against 2.13.3
over 2445 glyphs of NanumGothic-Bold 16/32, GowunBatang-Bold 17 and NotoSansKR-Bold 16/36, `normal` and `light`: **0 glyphs differ**
in any pixel, advance or bearing, so the tolerance for that pair is 0. Other version pairs (2.12, 2.14) are unmeasured; for them the
test reports mean |Δ|, max |Δ| and the ink box ±1 without failing, and any slack is an owner choice. A golden
that did not run (FreeType or submodule absent) is reported as **skipped and fails the T4 gate**. Version-independent exactness is
covered by the grid-aligned rectangles of the test font (task 10).

Also: advances of every NG16P code point and of GowunBatang-Bold 17 vs `getAdvance` in `normal` (exact, the linear rule of 3.3). And one line composite (ChainPJ string with `[P]` vs
`[ttf]`) at rgb565, rgb555 and rgb888, with the differences classified by kind (topology, stray dot, width, shift) in P10-notes, not as
a raw pixel count.

### 8.3 Game runs (native Linux, then Windows)

- LB1 and Camelot (the two packs with `HIRESTTF.MAP`) with `hires_text_font=ttf` at rgb888 (OpenGL if offered), rgb565 and rgb555, side by side with
  `hires_text_font=svf`. Screenshots go to `~/work/tmp/ko-screenshots/ttf-*.png` and are shared as soon as they exist.
  `hires_text_log=true` in these runs (characters no face has draw nothing).
- `render_target=clut8` and `hires_text_blend=off` with `hires_text_font=ttf`: the log shows the pass-over note, and HIRESVF draws.
- A forced screen change from RGB to CLUT8 (the backend refusing RGB): the pick re-runs, and HIRESVF draws.
- Without the ttf-ko1 pack: the `cjk` face from `fonts-cjk.dat` draws. Without the pack and without `fonts-cjk.dat`: HIRESTTF is
  passed over.
- A scratch map (not shipped) with `face=ko,ngotb16,neodg16a` and a character only NEODG16A has.
- SCI message boxes with `cell=glyph`: check that the TTF overhang (negative bearings, tall accents) leaves no ghost pixels after the
  box is cleared (risk in section 9).
- A no-FreeType native build running LB1 with `hires_text_font=ttf` must give the same frames as `svf`.
- Resolved-settings and per-face debug lines in every log.

## 9. Risks

| Risk | Effect | Mitigation |
|---|---|---|
| T1 changes SVF pixels, advances or speed | regression everywhere, DOS included | one run per pure-SVF chain; byte-identical gate; DJGPP build + QEMU smoke + timing in T1 |
| The pick change (per-candidate target) changes which map or target a game gets today | different look without a setting | the target and blend stay resolved from the untargeted map, as today. Not only TTF decisions are new: SCI/SCUMM map availability moves from the untargeted to the targeted map for every kind (3.5 step 5), so a face missing only in `[font:rgb]` now refuses a map, and one missing only in a replaced base chain no longer does. T3b tests: every shipped pack's pick and target on clut8/rgb565/rgb888 unchanged, AGI's CLUT8-targeted pick unchanged; native frame diffs |
| FreeType versions differ per platform | TTF pixels differ between builds | version in the log; tolerance goldens; owner judges screenshots; SVF stays the reproducible path |
| Pillow flags or metrics ≠ assumptions | "equal to SVF" fails | T0 measures before T2; the end-to-end `chooseAscent` table |
| `size=0` default (16) wrong for some ids | wrong size in `[font]`/`[font.0]` of the 2 TTF packs (LB1, Camelot) | O-5; `[ttf] NAME.px` lets the owner fix it in the later font round |
| TTF line box ≠ the SVF it replaces | SCI boxes grow (`cell=glyph`) | mkfont's ascent rule; `NAME.ascent`/`NAME.height`; goldens check the box |
| Unclipped TTF overhang in SCI `cell=glyph` (`sci/hirestext.cpp:252`, clip `nullptr`) | ghost pixels outside the cleared box | T4 checked (test, rev 9): the ink stays inside the text rect plus one low-res pixel of border, and clearing it leaves no ghost; no clip needed |
| `Blend16` misses on 8-bit coverage | slow 16-bit compose on desktop SDL surface and mobile | T0 measurement; direct path when the plane is unpacked (3.9), DOS untouched |
| CFF faces slower and heavier | first-draw stutter | lazy shared cache, advance cache; measured in T4 |
| Raster caches multiply per id | RAM | shared sized faces, one global budget |
| `fonts-cjk.dat` member decompressed whole | +2.3 MB RSS, +4.8 MB while read (held twice); LB2 +13.4 MB at the peak (3.3) | accepted on desktop; reading straight into the final array would save one copy (idea only) |
| Windows: 32-bit `FT_Long`, DLL CRT (`FT_Done_MM_Var`), path encodings | wrong face, crash on free | instance ≤ 32767; FreeType's own free functions; T5 Windows run |
| Embedded bitmaps ignored | pixel fonts blurred | deliberate (AA-only); such fonts are SVF faces |
| Upstream merge conflicts | low | `graphics/fonts/ttf.*` untouched |
| A shipped TTF map loses an effect the SVF map draws (Camelot's outline, section 10) | text hidden or garbled with `hires_text_font=ttf` | native runs of every pack with a `HIRESTTF.MAP`; generator rule (section 10); LB1/LB2 still to check at run time |

## 10. Interplay with the font-apply result

The harness font-apply round (`~/work/scummvm/harness/dos/release/FONT-APPLY-PLAN.md`, faces in `fontapply/FACES.tsv`) gave each
pack new SVF faces, baked offline from TrueType where the role is AA. It says the packs have no TrueType path
(`FONT-APPLY-PLAN.md:315`), and its builders write `HIRESTTF.MAP` only where every face has a TTF in ttf-ko1
(`FONT-APPLY-PLAN.md:325`; "font-apply D12" in `build_sci_lsl2.py:57`). P10 **changes none of it** and **ships nothing by
default** (O-8): no pack map, preset or `defaults.ini` row changes, and `auto` keeps SVF -> BIT -> TTF, so every font-apply pack
draws exactly as it does now.

What P10 makes possible later, map by map (a later font round decides; none of this is P10 work):

| Games (font-apply choice) | Today | What a later `HIRESTTF.MAP` could name | Needs |
|---|---|---|---|
| LB1, Camelot (keep) | `HIRESTTF.MAP` ships: `ko`/`batang`/`cjk` (1.5) | as shipped (Camelot: regenerated on harness branch `camelot-ttf-outline`, below, waiting for the owner) | nothing: live with `hires_text_font=ttf` on FreeType builds; `cjk` found in `fonts-cjk.dat` (O-7). `auto` still takes HIRESVF first |
| KQ1, LSL1 EGA/VGA, LSL2, PQ2, QFG1, QFG1 EGA, QFG2, SQ4 (t1); KQ4 (dos-lean) | SVF only; the AA roles are Spoqa Han Sans Neo Bold 16 (`SPOQ16AQ`), Pretendard Medium 17/22 (`PRET17AQ`, `PRET22AQ`), MaruBuri SemiBold 20/17 (`MARU20AQ`, `MARU17AQ`) | `[font.N:rgb] face=spoq,...` with the same TTF and the bake's numbers, e.g. `[ttf] spoq.px=16 spoq.height=16 spoq.ascent=14`, `pret.px=17 pret.height=18 pret.ascent=14`, `maru.px=20 maru.height=24 maru.ascent=18` (`FACES.tsv` size, cell and ascent) | the four TTF families in a pack (an extended ttf-ko1 or a new pack: today svf-fonts-open `ttf/` has none of them) and `game_maps.py` `TTF_FACES` (`:194`) entries for them |
| MI1, MI2, Indy4, DOTT, Loom (S2, jua) | SVF only (`JUAnnAQ`, `JUAnnJA`) | `BMJUA.ttf` with the bake's size, which is the cell + 1 or + 2 px: `[ttf] jua.px=17 jua.height=16 jua.ascent=13` for the 16 px role (`JUA16AQ`) | BM JUA in a pack; the S2 fit (`scumm/hires_text.cpp:151`) and the 3.4 guard apply |
| LSL1 AGI (iyagi; RGB pair with Spoqa, `agi-rgb.md:15`) | SVF only | nothing: AGI needs no TTF (3.8) | - |

**Camelot outline finding (T4 native runs, rev 9).** The game draws each intro line twice at the same position, colour 0 and
then colour 15, through font 104. `HIRESVF.MAP` maps 104 to the outline face `GBATB17O.SVF` (a hollow rim), but the shipped
`HIRESTTF.MAP` mapped it to the plain `batang` face, so the white pass covered the black one and the intro text was nearly invisible
on the light sky with `hires_text_font=ttf`. Not an engine fault; P10 has no outline feature.

- Fixed on the harness branch `camelot-ttf-outline` (`bd5cfaf`, `382e075`, `bdb0e38`): the generator (`game_maps.py`) keeps an outline
  face and its companion face (here 103 body, 104 outline) as SVF, alone in their chain, in the TrueType map, and leaves the bare
  `[font]` section without `size=16` next to such a pair (an inherited bare `size=` would scale the 20 px outline; `size=0` in a
  section does not override it). Ids 0, 1 and 4 stay TrueType. The intro then reads as in SVF. `HIRESTTF.MAP` is now covered by
  `test_camelot_maps.py`.
- Rejected first attempt: TrueType 103 with the SVF outline 104. The game lays the two fonts out separately and the TrueType
  advances differ from the outline face's, so the rim drifts off the text after a few characters.
- **Rule:** a font pair that the game draws twice for an outline or shadow effect stays in **one face kind** (both SVF, or later
  both from one TrueType design with matching advances); a map never splits such a pair across kinds.
- Changes to a shipped map (this one included) need the owner's review before they are merged; P10 itself still ships no map
  change.
- Open: LB1 and LB2 have no outline (`O.SVF`) faces and no paired ids in their SVF maps, but a colour 0 / colour 15 double draw
  through one id has not been checked at run time for them (LB1's `HIRESTTF.MAP` replaces its decorative faces with `batang` 18 px
  for ids 1, 4, 8, 40, 41). The generator's bare-size rule drops only `size=16`; a pack whose bare size is another value would
  still scale such a pair.

Notes for that later round:

- Some mkfont options have no `[ttf]` counterpart and would make the TTF face differ from the shipped SVF: `--space-advance 7`
  (`SPOQ16AQ`), `--width` (a fixed cell width) and `--clip-cell` (ink cut to the cell). A TTF face draws the font's own space advance
  and unclipped ink (3.3). If any of these matters on screen, the later round either keeps the SVF face for that role or asks for a
  new `[ttf]` key then (not designed in P10).
- The `*AQ` faces are subsets baked from these TTFs at known sizes; they are the natural yardstick for golden tests of such a map
  (8.2), in the same way as `NG16P`/`NG16P8` are for NanumGothic now.
- The fallback jamo faces (`SPOQB16J`, `PRETM17J`, `MARUS20J`, `JUAnnJA`) are SVF composition sets. A TTF face covers all 11,172
  syllables itself, so a TTF chain would not need them; a mixed chain (`face=spoq,spoqb16j,fb`) still works (3.1).
- CLUT8 keeps the native 1 bpp faces through `[font.N:clut8]` sections in every case; a TTF face never reaches CLUT8.

## 11. Notes

- Pixel-grid TTFs (neodgm, Galmuri) are native sources only where a bitmap original exists. Maps should use their SVF faces.
- The old `jamo` TTF source's `gamma=` curve and line-fit search are not carried over (O-3: no gamma in P10).

## 12. Decided (owner, 2026-12-15)

The owner accepted every proposal of revision 2 as written. The body above already follows them.

| # | Question | Decision | Where it applies |
|---|---|---|---|
| O-1 | FreeType library and minimum version | one private `FT_Library` per face cache with pinned properties (interpreter 40, CFF no stem darkening); minimum 2.9.0, enforced by `hiResTtfBuilt()` (false below 2.9, no `configure` change); variable-font code under a GX-support check | 3.2 |
| O-2 | Default hinting | `normal` (the only mode the SVF comparison can validate); revisit `light` for serif faces after the T4 screenshots. Rev 9: T4 is done and the gallery exists; the `light` question stays open for the owner (T5) | 3.3, 3.7 |
| O-3 | Gamma on TTF coverage | none in P10 (it would break SVF equivalence); revisit only with screenshots | 3.3, 11 |
| O-4 | Bundled rasteriser for builds without FreeType | no | 2 |
| O-5 | `size=0` with a TTF face | `NAME.px`, else the tallest SVF cell of the chain, else 16 | 3.4 item 3 |
| O-6 | System fonts (`sys:`) | not in P10; T6 not scheduled | 3.6, 6 |
| O-7 | `fonts.dat`/`fonts-cjk.dat` members through `data:` | yes, lazy, font extensions only, **including** the `auto` side effect (a pack without usable SVF/bitmap maps draws HIRESTTF in Noto Sans KR instead of the engine map) | 3.6 |
| O-8 | When to make TTF a default somewhere (`[windows]`/`[macos]` rows) | not in P10; part of the owner's all-at-once font change | 3.7, 10 |
| O-9 | Desktop DPI: 2x plane or 3x/4x later | keep 2x | 2 |
| O-10 | Collections and variable fonts | `.ttc` index now (with the keying of 3.4 item 6); variable-font instances and axes in the optional T7 | 3.2, 3.4, 6, 7 |
| O-11 | Platforms required before merge | Linux + Windows required; DJGPP build + one DOS smoke run in T1; macOS/Android/iOS build only if a host exists, listed untested | 4, 6 |
| O-12 | SCI `scale=1` with a TTF | rasterise at 2P (sharp, larger), not the P raster pixel-doubled | 3.4 case C |
| O-13 | `blend=off` on an RGB target | skips TTF faces, like CLUT8 (thresholded AA would be a 1 bpp TTF) | 3.5 |

## 13. Changes from revision 1

The changes are: the rename to `HiResSourceChain`; the per-candidate target in the pick and the re-pick on screen change; the
`isCoverage` rule; the size algorithm and its worked cases; tests compiled in every build with run-time skip; face `variant` keying;
one shared raster cache under a global budget; the `ttfDraws` rule including `blend=off`; the T1 accessor-line and DOS gate; the
golden exactness conditions and the version-independent test; `chooseAscent` inputs; `max_advance` dropped; FreeType error and
lifetime rules; the `[ttf]` key rules (`px`/`height`, tags, precedence); the archive lookup scope; pinned FreeType properties; the
compose-speed check; citation fixes; test font coverage; new risks; O-10 narrowed; O-12/O-13 added; estimate 13-18 days with T3
split.

## 14. Changes in revision 3

- **Decisions.** Section 11 "Open decisions" became section 12 "Decided (owner, 2026-12-15)"; the body no longer says proposal or
  open: T0 no longer waits for owner answers, T6 is not scheduled, T7 is optional, Linux and Windows are required, the DOS gate is a
  DJGPP build plus one smoke run, O-12/O-13 are cited where they apply.
- **Rebased onto `c95649b761c`** and every citation of sections 1, 3 and 5 re-checked: `font_set.cpp` lines moved by +11 after the new
  `probeBpp` (`:80-89`) and `font_set.h` by +5 (`:82-86`); `placement.cpp:63-72` `needsFit` now takes `align`; AGI `hirestext.cpp` was
  rewritten (pick `:83-86`, untargeted target/blend `:105-110`, `anyCoverageFace` with `probeBpp` `:156-164`, `buildSet` `:199-207`,
  aa loop `:220-222`, `setScreenFormat` `:232-249`, `has` at `:276`, `:297`); test reach-ins moved (`test/engines/sci/hirestext.h:113-119`)
  or are new (`test/engines/agi/hirestext.h:340-345`). SCI, SCUMM, `map_pick`, `hires_options`, `hires_files`, `font_map`,
  `id_plan`, `text_compose`, `graphics/fonts`, `defaults.ini`, `configure` and `build-dos.sh` did not change, so their citations
  stand.
- **Target and blend rule (3.5).** The per-candidate pick now states today's rule explicitly: target and blend from the map without
  target sections (SCI, SCUMM, AGI), then reload with the target's sections; `resolveRenderTarget`'s auto rule already turns
  `blend=off` into CLUT8. AGI keeps its CLUT8-targeted pick, so the pick context accepts a query with a fixed target; AGI's
  `textLayer` is false (rev 2 said true), its 1 bpp case being its CLUT8 target.
- **`probeBpp`.** One TTF rule for `isCoverage` and `probeBpp` (8 when built and located, else 0), which gives AGI's target rule TTF
  awareness with no engine change.
- **Fit guard** uses the `needsFit` `align` rule (ascent for `align=cell`, whole line for `game`/`font`); new worked case L.
- **AGI and TTF (3.8):** AGI needs no TTF; the generic rule lets a TTF face work in an AGI RGB chain without AGI-specific code;
  `RgbBackBuffer`'s `Blend16` (`rgb_screen.cpp:48-49`) noted in 3.9 and left alone.
- **Shipped maps (1.5):** only LB1 and Camelot still ship `HIRESTTF.MAP` (harness `2c8ba56`); rev 2's nine became two (font-apply
  D12). Test runs, the mapcheck gate and the risk table follow.
- **New section 10** "Interplay with the font-apply result".
- **Section 5:** the AGI engine and test files; `test/module.mk` unchanged (glob); the `PATCHES.md` rule and the one new row
  (`graphics/module.mk`); `rgb_screen.*` listed as not changed; `defaults.ini` (including its key comment) not edited.
- **Estimate:** 15-19 days for T0-T5 (T1 3-4, T3b 2.5-3); T7 task 22 added.

Citations that could not be verified from this host: FreeType presence and version in the Windows, Android and iOS dependency sets
(left to T0, as in rev 2); Pillow 10.2.0's `_imagingft.c` load flags and `PIXEL` rounding (T0); whether `gfx_mode=opengl` offers a
32-bit format (T0).

## 15. Review log

Lanes: **F** = Claude Fable (`~/work/tmp/p10-review/claude-fable.md`), **A** = agy (`out-r1.md`, "Ranked Findings"). Every
finding was checked against the code at `b6f61152d46` before deciding (the line numbers in this table are at that commit; section 14 lists what moved). Codex: unavailable (401).

| Finding | Lane | Checked against | Decision |
|---|---|---|---|
| B1 / A-1 name collision `HiResFaceChain` | F, A | `id_plan.h:34-39`, `font_set.h:34` | accepted: new class `HiResSourceChain` (3.1) |
| B2 / A-3 pick cannot know the target (rev 3 re-review: **partly**, explicit/default-map branch missing; fixed in rev 4, see R3-S2) | F, A | `sci/hirestext.cpp:69-71,86,119-142`; `scumm/hires_text.cpp:74-76`; `map_pick.cpp:69-71`; `hires_options.cpp:399-422` | accepted: per-candidate target + reload with target sections + re-pick on screen change (3.5); tests in T3b |
| B3 mixed-chain size rule circular | F | `placement.cpp:35-49`, `font_set.cpp:171-191` | accepted: algorithm + worked cases A-K (3.4 item 3), each a test |
| A-2 test glob breaks no-FreeType builds (rev 4: plus R3-M7, link stubs and override restore) | A | `test/module.mk:19`, `:26-31` | accepted with the coordinator's approach: tests compile in every build, `TS_SKIP` + run-time override; renaming outside the glob (agy's alternative) not needed |
| S1 / A-5 cache and dedup keys lack `[ttf]` options; inline faces (rev 4: plus R3-M2, sized options in `sameChain`) | F, A | `font_set.cpp:47`, `font_map.h:62`, `id_plan.cpp:60-66,126-137`, `font_map.cpp:250-252,595-600` | accepted: `HiResFaceRef::variant` in `key()`, `[ttf]` parsed before scopes; inline faces use defaults (3.4 item 6) |
| S2 / A-4 `isCoverage` true for unusable TTF | F, A | `sci/hirestext.cpp:144-150`, `hires_options.cpp:405-409`, `font_set.cpp:67` | accepted: TTF is coverage only if built and located (3.5); no-FreeType mixed-map test |
| S3 / A-14 `blend=off` thresholds TTF; SCUMM has no `_blend` | F, A | `hires_options.cpp:425-429`; grep of `engines/scumm/hires_text.*` | accepted: one rule `hiResTtfDraws(target, blend, textLayer)`; SCUMM stores `_blend` (3.5, 3.8); O-13 |
| S4 / A-6 T1 gate; tests reach into chains; missing advance | F, A | `test/graphics/hires_text_font_set.h:94-99,291-292,320`, `hires_text_shipped_maps.h:121-126`, `test/engines/sci/hirestext.h:90-96`, `hires_text_hires_options.h:137-144`, `svfchain.cpp:67` | accepted: accessors, listed test lines, gate wording, `getMissingAdvance` from the last source, no empty runs |
| S5 / A-15 golden exactness (dx nudge, flags, skip, tolerance) | F, A | `mkfont.py:633-647,583` | accepted: conditions in 8.2, skip fails gate, tolerance fixed in T0, grid-aligned exact test |
| S6 / A-11 `choose_ascent` inputs | F, A | `mkfont.py:429-458` (at `ed5c41a`) | accepted in rev 2 with the old rule; **superseded** (rev 3 re-review R3-S1): rev 4 ports the rule of the pinned `0a7f037` (Hangul box, per-character probes, `.notdef` skipped) |
| S7 / A-8 per-source caches multiply | F, A | `lb1/HIRESTTF.MAP`; `sci/hirestext.cpp:131-136,153-183` | accepted: shared `TtfSizedFace`, one global budget, bookkeeping counted; arithmetic corrected (N3) |
| S8 / A-10 FreeType error paths, lifetime, `FT_Activate_Size`, charmap, `FT_Done_MM_Var`, `FT_Long`, stream, pitch (rev 5: pitch rule re-checked against FreeType 2.13.3 source after R3-OC-M1, kept) | F, A | `ttf.cpp:154-160,872-880` | accepted (3.2); negative-pitch handling in `ttf.cpp` not copied |
| S9 fit overrun by rounding | F | `placement.cpp:51-93`, `scumm/hires_text.cpp:151` | accepted: step-down guard (3.4 step 6) |
| A-9 `max_advance` breaks `advance=cell` / fit | A | `font_set.cpp:252`, `placement.cpp:68` | accepted: `max(P, advance(U+AC00))` |
| S10 DOS reached by T1 | F | `font_set.cpp` in the DOS binary | accepted: DJGPP compile/link + QEMU smoke + timing in the T1 gate |
| S11 / A-12 `[ttf]` key rules | F, A | `font_map.cpp:198` | accepted: `px`/`height`, case-insensitive tags, signed decimals, instance then axes, ascent clamp, scaling with P; `[ttf:rgb]` not applied in the pick |
| A-12 (part) TTF-only chains not through the 1..16 cap | A | `placement.cpp:44` | accepted (3.4 step 3); mixed chains follow the SVF result for consistency |
| S12 / A-13 archive lookup scope, eager open, `fonts.dat` bug | F, A | `ttf.cpp:950-990,961-964`, `hires_defaults.cpp:280` | accepted: font extensions only, lazy, independent archives, all roots, cleanup; `auto` side effect in O-7 |
| A-7 `Blend16` with 8-bit coverage | A | `text_compose.h:75-91`, `text_compose.cpp:103-114` | accepted as a measurement in T0 + bit-identical direct path behind a plane flag (3.9). The "about 40x" figure is unmeasured and is not used as a fact (rev 6: T0 measured about 3x in the worst case; 3.9) |
| N1 pin FreeType properties | F | - | accepted (3.2) |
| N2 `scale=1` look | F | `sci/hirestext.cpp:91-95` | accepted as owner decision O-12 |
| N3 cache arithmetic | F | - | accepted, corrected (3.3) |
| N4 debug line per sized face | F | - | accepted (3.7) |
| N5 missing characters silent | F | - | accepted: `hires_text_log=true` in T4 runs |
| N6 unkerned Latin | F | - | accepted: stated in non-goals |
| N7 estimates; split T3 | F | - | accepted: 13-18 days in rev 2, T3a/T3b; now 16-20 days (rev 3: 15-19; section 6) |
| A-16 citations (`configure:4364` is Atari; Latin-1 loop `:383-393`; `debug_cmd` `:26-31`) | A | `configure:4350-4364`, `ttf.cpp:383-393`, `test/module.mk:26-31` | accepted, fixed |
| F citations (`map_pick.cpp:31-36`; `TTFLibrary::loadFont` takes `face_index`; stem darkening since 2.6.2; "DOS code is not touched") | F | `map_pick.cpp:31-36`, `ttf.cpp:133,292` | accepted, fixed (1.3, 3.2, owner-rules paragraph) |
| A-17 test font reproducibility and coverage | A, F | `svf_draw.c:198-204` | accepted (section 5, `mk_test_ttf.py` row; mark advance 0 in 3.1) |
| A-18 extra risks (ghost pixels, `Blend16`, caches, Windows, `create_project`) | A | `sci/hirestext.cpp:252`, `graphics/module.mk:101` | accepted (section 9, section 5) |
| O-1..O-11 recommendations | F, A | - | adopted as the proposals (now decided, section 12); O-10 narrowed to `.ttc` index now, variable fonts in optional T7 |
| Rejected | - | - | none rejected outright. Partly not adopted: A-2's rename/`filter-out` alternative (the run-time skip covers it); A-7's slowdown figure (kept as "to measure") |

Rev 3 re-review (lane **O** = Claude Opus, `~/work/tmp/p10-review/r3-opus.md`, verdict READY). Every finding was checked against
`c95649b761c` and svf-fonts-open `0a7f037` before deciding.

| Finding | Lane | Checked against | Decision |
|---|---|---|---|
| R3-S1 `chooseAscent` ports the superseded mkfont rule | O | `git ls-tree HEAD dists/svf-fonts-open` (`0a7f037`); `mkfont.py:431-517` at `0a7f037`; commits `15b4554`, `313e8a0`; the `asc.py` table | accepted: the rule of `0a7f037` is ported (1.6, 3.3), commit named, mkfont lines re-cited, NG16P stays valid (14 under both rules), tasks 7 and 11 use `0a7f037` |
| R3-S2 the `hires_text_map` branch and the default-map fallback skip the per-candidate steps | O | `map_pick.cpp:76-99`; SCI `hirestext.cpp:71-81`, SCUMM `hires_text.cpp:76-85`, AGI `:87-95` | accepted: steps 1-6 on that branch too; a refusal falls back to the engine map; the re-pick takes the same path; T3b cases (3.5, 6, task 15) |
| R3-M1 cases K/L `r` | O | `placement.cpp:70,74-96` | accepted: r = 1/1, whole-line search explained (3.4) |
| R3-M2 `sameChain` merges names that differ in sized options | O | `id_plan.cpp:61-70,128-136` | accepted: `(key(), name)` for TTF refs (3.4 item 6) |
| R3-M3 `_faces` made after the pick | O | SCI `:83`, SCUMM `:87`, AGI `:97` | accepted: moves before the pick in SCI/SCUMM; AGI needs no cache at the pick (3.8) |
| R3-M4 availability on the targeted map changes every kind | O | `map_pick.cpp:94-98`; SCI/SCUMM setup | accepted: stated in 3.5 step 5 and the risk row |
| R3-M5 plane unpack cost; reuse `packed()` | O | `banded_plane.h:39-43,62`, `banded_plane.cpp:66-94`, `text_plane.cpp:34` | accepted: cost in the 3.3 worst case; 3.9 uses `!packed()` instead of a new flag |
| R3-M6 extension vs magic | O | - | accepted: build uses the extension rule; a mismatch is refused with a warning (3.2) |
| R3-M7 no-FreeType link; override restore | O | - | accepted: failing stubs in `ttfface.cpp`; `tearDown()` restores (5, 8.1) |
| R3-M8 rounding in the size rule | O | - | accepted: half up for P, h and a (3.4 step 5) |
| R3-M9 no task wires the cache to TTF | O | - | accepted: task 9b |
| R3-M10 `FT_Property_Set` failure; 2.9 minimum not enforced | O | - | accepted: debug note and continue; `hiResTtfBuilt()` false below 2.9 (3.2, section 12 O-1) |
| R3-M11 archive lookup without FreeType | O | - | accepted: only when `hiResTtfBuilt()` (3.6, task 17) |
| R3-M12 citation nits | O | `agi/hirestext.h:59`; `agi/hirestext.cpp:249`; `hires_options.cpp:392`; `id_plan.cpp:61-68`; `defaults.ini:12-13` | accepted, fixed in the body (the rev 2 rows above keep their `b6f61152d46` lines) |
| Stale review-log rows (B2, S6/A-11, S1/A-5, A-2, N7) | O | section 15 | accepted: those rows updated |


Rev 3 review, second lane (lane **OC** = opencode, `~/work/scratch/review-lanes/p10r3-ocd/out.md`, verdict REVISE). Checked against
`c95649b761c` and the FreeType 2.13.3 source (`~/opt/src/freetype-2.13.3`).

| Finding | Lane | Checked against | Decision |
|---|---|---|---|
| R3-OC-S1 cases K/L fit factor 2/3 -> 1/1 | OC | `placement.cpp:74-96`; `test/graphics/hires_text_font_set.h:313-320` | already fixed in rev 4 (R3-M1) |
| R3-OC-S2 `hires_text_map` and default-map path lack target/blend | OC | `map_pick.cpp:76-99` | already fixed in rev 4 (R3-S2) |
| R3-OC-M1 negative pitch: plan's formula a sign error, `ttf.cpp` correct | OC | `ftimage.h` `pitch`; FreeType 2.13.3 `src/smooth/ftgrays.c:2018-2023`, `src/base/ftbitmap.c:96-119`; `ttf.cpp:875-879` | **not accepted as stated.** FreeType's own code treats `buffer` as the start of the memory with the bottom row first for a negative pitch, so the top row is at `buffer + (rows - 1) * abs(pitch)` and `ttf.cpp` steps before `buffer`. The plan keeps its rule; 1.3 and 3.2 now cite the FreeType source, spell out the signed step and add a bottom-up unit test |
| R3-OC-M2 `hiResTtfBuilt()` override in the no-FreeType build | OC | `test/graphics/hires_text_hires_options.h:137-144`; `test/module.mk:19` | accepted: false unconditionally without `USE_FREETYPE2`; the override forces only false; the two-state tests are guarded to the FreeType build (3.5, 5, 8.1, task 14) |
| R3-OC-M3 face cache before the pick; state for the re-pick | OC | SCI `:71`/`:83`, SCUMM `:76`/`:87`; `sci/graphics/hirestext.h`, `scumm/hires_text.h`, `agi/hirestext.h:147` | cache part already in rev 4 (R3-M3); retained-state part added in rev 5 (3.8): SCI and SCUMM store options, game directory, language folder and qualifiers |
| R3-OC-M4 task 11 phase wording | OC | section 7 | accepted: "written in T2, executed with fonts present in T4" |
| R3-OC-M5 PATCHES row object prefixes | OC | `graphics/module.mk:28-43` | accepted: all five with `hires_text/` |

## 16. Changes in revision 4

- **Ascent rule (S1):** 1.6 and 3.3 port mkfont's rule at the pinned svf-fonts-open `0a7f037` (the Hangul box over `한글뷁꽃흙읾`,
  per-character probe boxes with `.notdef` skipped, measured with the bake's renderer) instead of the old whole-string rule. The
  mkfont lines are re-cited at that commit, the review's old/new table is included, NG16P/NG16P8 stay valid (14 under both rules at
  16/16), and tasks 7 and 11 test against `0a7f037`.
- **Explicit and default maps (S2):** the per-candidate steps cover the `hires_text_map` branch and every engine's default-map
  fallback; `hires_text_map=HIRESTTF.MAP` where TTF cannot draw is refused and the engine map draws; the re-pick takes the same
  path; T3b gate and task 15 extended.
- **Minors:** K/L r = 1/1 and the whole-line `fitFactor`; `(key(), name)` in `sameChain` for TTF refs; SCI/SCUMM face cache before
  the pick; availability on the targeted map stated as a change for every kind (3.5, risk row); plane unpack cost counted, and 3.9
  reuses `packed()`; extension/magic mismatch refused; `ttfface.cpp` stubs and override restore; half-up rounding; task 9b
  (wiring); `FT_Property_Set` fallback and the 2.9 minimum in `hiResTtfBuilt()`; no archive lookup without FreeType; citation fixes.
- **Estimate:** 16-20 days for T0-T5 (T2 3.5-4.5, T3b 3-3.5); with T7 17.5-22.

## 17. Changes in revision 5

- The opencode lane's rev 3 review is folded in (rows R3-OC-* in section 15). S1 and S2 had already been fixed by rev 4.
- 3.8: SCI and SCUMM keep the pick's inputs (options, game directory, language folder, qualifiers) for the re-pick on a screen
  change.
- `hiResTtfBuilt()` is false unconditionally without FreeType, and the override can only force false; the tests that need both
  states run on the FreeType build only (3.5, 5, 8.1, task 14).
- Task 11 is written in T2 and executed with the fonts present in T4; the `PATCHES.md` row lists all five objects with their
  `hires_text/` prefix.
- Negative pitch: the plan's rule is kept after checking the FreeType 2.13.3 source; 1.3 and 3.2 now cite it, and a bottom-up
  bitmap unit test is added (the review's M1 is recorded as not accepted, with the reason).

## 18. Changes in revision 6 (after T0 and T1)

- **T1 done** (`718605054c4`, review GO): status line, T1 phase row and the T1 task list record the result and the nine deviations
  (P10-notes "Deviations"). SCI/SCUMM `isCoverage` moves to T3b; the PATCHES row started in T1 and T2 extends it.
- **3.1:** the interface as built (pure-virtual inspection accessors, `getSvfRun`, NonCopyable, `SvfRunSource` in the header); the
  one-source fast path and the source contract (any code point to `getAdvance`, nothing drawn for a missing one; `route()` still calls
  `has()`); invalid code points to U+FFFD in `substitute()`; the cost line corrected.
- **Gates:** the text-level dump (`hires_text_dump.h`) replaces the lost P8 dump and is re-run against `c95649b761c` by every phase that
  touches a rendering path; frame diffs are a look check only; DOS timing under QEMU `-icount`.
- **T2:** task 10 tests the source contract for glyph index 0 and the linear advance; the T2 gate re-runs the dump.
- **T0 findings:** Pillow's flags and `PIXEL` rounding (3.3); the advance rule decided as mkfont's linear advance rounded half to even
  (3.3, 8.2); tolerance 0 for FreeType 2.13.2 vs 2.13.3 (8.2); cold-glyph times (3.3); `Blend16` about 3x slower on missing 8-bit rows,
  the "about 40x" withdrawn (3.9); OpenGL 4-byte format seen under llvmpipe only (3.7); Windows, Android and iOS FreeType versions
  are T5 items (1.4, T5 row).

## 19. Changes in revision 7 (after T2)

- **T2 done** (`3ddb0382d19`): status line, T2 phase row and a T2 block in section 7 with commits, gates and the recorded deviations.
- **Decisions on the four T2 open points** (coordinator as plan owner; the owner may overrule):
  - (a) a face without a Hangul box uses mkfont `--latin` (`AQgjy` box, `latin = true`); a face with a Hangul box whose `한글AQg`
    probe has no ink keeps the Latin box, a recorded deviation from mkfont (3.3).
  - (b) pixel size 4..255, cell height 1..1024; the map keys stay 4..255 (3.3, 3.4 step 5).
  - (c) a failed glyph (load or render error, or over the `4 x px + 64` cap) advances the missing advance and draws nothing (3.2);
    T2 code advances 0, so T3a task 11b changes it, with a test.
  - (d) a TrueType face's missing advance is 0, like SVF; the wiring passes none (3.1).
- **T2 review lessons:** mutation testing is the standard for T3a onwards; the T4 gate greps for `GOLDEN-SKIPPED` or uses the
  `hires-test-fonts-required` marker file; T2 must not reach a release without T3b (8-bit targets would build TrueType maps).

## 20. Changes in revision 8 (after T3a)

- **T3a done** (`26988f65cbc`): status line, T3a phase row and a T3a block in section 7 (commits, gates, the 7.65 M-case model, the
  mutant results, the byte-identical dump).
- **Decisions** (coordinator as plan owner; the owner may overrule), all in 3.3/3.4:
  1. Step 6 runs only with `cell=glyph` and `fitLine > 0`; a step lowers P by 1 and h and a follow `P/P0`, not the chain factor.
  2. Under `align=game`/`font` the guard cannot trigger on the height/line, only on the width (a 가 above 1 em); case L shows "no
     step".
  3. The mixed-chain 1 px overrun under `align=game`/`font` is a documented known limitation; K/L are TTF-only, and the mixed chain
     `ko,ngotb16` fits at 15/16.
  4. The note texts: the guard note and the build-time ascent clamp warning.
  5. A `[ttf]` option on a name that a target section makes SVF is silent and ignored; an SVF name in the base still warns.
  6. Sized faces are never freed (the fit box and each guard step add one); T4 measures the RSS.
  7. `variant` is the decimal index, only for index > 0.
- The fit box costs one extra cached sized face per TTF (3.4 step 6).

## 21. Changes in revision 9 (after T3b and T4)

- **Status:** T3b done (`86ca0e186be` .. `4395c24fcaa`) and T4 done (`c62d892940f` .. `5caa269a1c3`): status line, phase rows, a T3b
  and a T4 block in section 7. The dump reference for the TrueType-aware tree moves to md5 `f7d0844e...` (section 6): only the 360
  `hiresttf.map` configurations change, because they now build a `cjk`-only chain from `fonts-cjk.dat`; the pick dump shows that only
  TrueType configurations change. T4: goldens, the direct blend, memory, native runs.
- **Decisions** (coordinator as plan owner; the owner may overrule):
  1. Targeted-map availability accepted (3.5 step 5): a face present only in a `[font.N:clut8]` section now refuses the map when it
     is missing; only a broken install is affected.
  2. The archive lookup rules as built (3.6).
  3. The hinting option as built (3.7); O-2 (`light`) stays open for the owner (section 12, T5).
  4. `[preload]` of a TrueType face is ignored with one set note (3.5).
  5. A re-pick that finds no map keeps the old map with a note and a `warning()`; the build-time safety net stays (3.5).
  6. AGI keeps a CLUT8-only pick (3.5).
  7. The TtfLibrary log-line store is for tests only (3.7).
- **3.9** rewritten as built: `composeRows`/`blendsDirectly`, used by `compositeRect` and the SCI driver; SCI driver 34.2 -> 6.5 ns/px
  for 8-bit coverage, 2 bpp unchanged, MMX untouched, non-MMX DOS with an 8 bpp face now direct and unmeasured on hardware; the
  production-call-path lesson.
- **3.3 memory:** "under about 8 MB" replaced by the measurements (LB2 +8.2 MB after build, +13.4 MB with the raster cache full;
  LB1/Camelot +3.6 to +4.3 MB), the double copy of the `fonts-cjk.dat` member and the one-copy idea; risk table updated.
- **Section 10:** the Camelot outline finding, its harness fix (`bdb0e38`, waiting for the owner), the rejected mixed attempt, the
  one-face-kind rule for outline pairs, owner review of shipped map changes, and the open LB1/LB2 run-time check; a risk row.
- **T5** row and task 21 carry what T3b/T4 deferred: the docs (`hires-map-v3.md`, the `defaults.ini` comment with O-8, the
  `PATCHES.md` rows), the Windows/Android/iOS FreeType checks, the real-hardware items, the O-2 decision. T5 grows to 2-2.5 days;
  the total T0-T5 to 16.5-20.5 days, of which T5 remains.
