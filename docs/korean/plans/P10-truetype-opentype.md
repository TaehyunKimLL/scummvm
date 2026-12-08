# P10: TrueType / OpenType faces for the hi-res text (desktop, anti-aliased only)

Status: **plan only** (no engine code yet). Branch `ko-2026.4-ttf-plan` (worktree `~/work/scummvm-2026.4-ttf-plan`), from
`ko-2026.4` at `b6f61152d46`. Written 2026-12-08 for sonnet implementers and independent reviewers. Every claim about the current
code cites `file:line` at `b6f61152d46`; lines in `docs/korean/hires-map-v3.md` were cited at an earlier commit and some have
moved (for example `hiResFontKindBuilt` is now `hires_options.cpp:321-323`, not `:135`).

Owner scoping (2026-12-08, via the coordinator): the TrueType/OpenType path is for the **non-DOS ports** (Windows, Linux, macOS,
and the other SDL/FreeType ports such as Android and iOS where it costs little), and it is **anti-aliased only**. DOS is out of
scope: no DOS FreeType build and no DOS memory work. DOS keeps its SVF and bitmap faces, and the same map files work there
unchanged because TTF faces are skipped and the next face of the chain draws.

Owner rules this plan follows (from earlier decisions):

- A face derived from TrueType is **AA only**. It is used on the RGB targets (rgb565, rgb555, rgb888) and **never** as a 1 bpp
  face on CLUT8. CLUT8 uses native 조합형/bitmap sources only. On a desktop OS, 32-bit rgb888 is preferred for AA where the
  backend offers it (`hires_options.cpp:402-409` already ranks rgb888 > rgb565 > rgb555).
- Text layers that take only 1 bpp faces (the FM-Towns 4-bit text layer, `engines/scumm/hires_hooks.cpp:57-60`; AGI's EGA display,
  `engines/agi/hirestext.cpp:75`) never draw a TTF face.
- **No change to the shipped font assignments or presets.** The owner changes the default fonts all at once later. P10 ships
  no new `defaults.ini` rows, changes no pack map, and keeps the `hires_text_font=auto` order SVF -> BIT -> TTF (DESIGN decision 2,
  `docs/korean/DESIGN.md:582`).
- Font licences are not a selection criterion for the private packs. Game packs and data are private. The ScummVM tree itself
  still carries only OFL faces (DESIGN 5.2, `DESIGN.md:371-374`); the test font is self-made.
- Which game platform gets hi-res is decided per patch. P10 adds no routing.
- Native debugging must carry over to DOS: the engines call the same `HiResFontSet` API on every platform. **No
  `#ifdef USE_FREETYPE2` and no platform test in `engines/`**; the TTF code is compiled in or out inside `graphics/hires_text/`.

## 1. What exists (ko-2026.4 at b6f61152d46)

### 1.1 The hi-res text core reads SVF only

- `HiResFontKind` has `kHiResFontTtf` (`graphics/hires_text/hires_options.h:36`), and `hiResFontKindMap(kHiResFontTtf)` names
  `HIRESTTF.MAP` (`hires_options.cpp:314-315`). However, `hiResFontKindBuilt()` returns true only for svf and bitmap
  (`hires_options.cpp:321-323`), so `hiResFontOrder()` drops ttf (`:325-335`) and `HIRESTTF.MAP` is never opened.
  `hires_text_font=ttf` only adds the note `this build draws no TrueType hi-res text` (`map_pick.cpp:101-102`). This is finding 4
  of `hires-map-v3.md` (line 155).
- **There is no glyph-source interface.** DESIGN 5.2 item 5 (`DESIGN.md:356-358`) planned `HiResGlyphSource` with
  `SvfGlyphSource` and `TtfGlyphSource`. The code that was built uses the concrete classes instead:
  - `HiResFaceCache::get()` returns an `SvfFace *` and always opens the file as SVF (`font_set.h:80`, `font_set.cpp:46-78`; a
    non-SVF file warns `not an SVF v3 face`, `:67`).
  - `HiResFontSet` holds `Common::Array<SvfChain *>` (`font_set.h:145`). `build()` creates one `SvfChain` per plan chain and adds
    the faces to it (`font_set.cpp:153-197`). The C `svf_chain` does the per-code-point fallback, scaling and the syllable cache
    (`svfchain.h:34-100`, `graphics/svf/svf.h:297-320`).
  - Drawing goes one code point at a time: `drawChar()` encodes the code point to UTF-8 and calls
    `SvfChain::drawCoverage()` with a plot callback into `TextPlane::plot()` (`font_set.cpp:275-288`). Advances come from
    `SvfChain::getWidth()` of one code point (`:256-258`).
  - The engines reach through the set to the SVF objects:
    `set->getChain(c)->getFace(f)->getBpp()` (SCI `engines/sci/graphics/hirestext.cpp:167-171`, SCUMM
    `engines/scumm/hires_text.cpp:156-161`, AGI `engines/agi/hirestext.cpp:112-116`), `_faces->get(...)->getBpp()` in
    `anyCoverageFace()` (SCI `hirestext.cpp:144-150`, SCUMM `hires_text.cpp:133-139`), and `getChain(c)->has(cp)` (AGI
    `hirestext.cpp:157`, `:174`; SCUMM `hires_text.cpp:206`, `:270`).
- `placement.cpp:55-67` scales face boxes with `SvfChain::scaleLength/scaleDimension`, which is fine for any face kind.

So "add a `TtfGlyphSource` behind the existing glyph-source interface" is **not possible as stated**: P10 first has to create the
seam (phase T1). That refactor changes no pixel and is reviewed separately.

### 1.2 The plane and the blend are already kind-neutral

- `TextPlane::plot(x, y, coverage, index)` keeps the larger coverage for the same index (`text_plane.cpp:44-52`). A FreeType
  8-bit coverage bitmap can be plotted exactly like an SVF cell.
- The RGB blend is linear in the stored sRGB values: `(dst * (255 - a) + src * a + 127) / 255` (`text_compose.h:57-58`,
  `text_compose.cpp:118-128`). There is no gamma step on the SVF path, and the map v3 removed `gamma=` (`hires-map-v3.md:51`).
  CLUT8 stamps at coverage >= 128 (`text_compose.cpp:62-65`, `:128`).
- The SVF AA faces were baked from TrueType by `mkfont.py` through Pillow's FreeType with no gamma (svf-fonts-open
  `tools/mkfont.py:612-675`; `bpp 2` quantises with `quantize2`, `:667-670`). Raw FreeType coverage blended by the same
  `composeSpan` is therefore consistent with the SVF AA look, apart from hinting and quantisation.

### 1.3 ScummVM's own FreeType code

- `graphics/fonts/ttf.cpp` (1161 lines, `#ifdef USE_FREETYPE2`): a private `TTFLibrary` singleton (`:100-160`), `TTFFont` with
  an **unbounded** `HashMap<uint32, Glyph>` cache (`:200-207`) that eagerly rasterises all 256 Latin-1 glyphs at load
  (`:377-404`), advances `ceil` of the hinted advance (`:830`), ascent/height from `size->metrics` (`:345-349`), render modes
  normal/light/mono/normal+mono-grid (`ttf.h:45-67`, `ttf.cpp:318-339`), `FT_Set_Char_Size` with point size and DPI
  (`:305`), stem darkening as an option (`:291-300`), legacy `kern` table only (`FT_Get_Kerning`, `:577-605`). The glyph images
  are private (no coverage accessor); `loadTTFFont()` takes no face index or variation (`ttf.h:107`).
- `loadTTFFontFromArchive()` looks up members in `fonts.dat` and then `fonts-cjk.dat` (`ttf.cpp:950-990`).
  `dists/engine-data/fonts-cjk.dat` (38 MB) holds `NotoSansKR-Bold.otf` and `-Regular.otf` (CFF outlines).
- `graphics/fonts/freetype.h` wraps a few FreeType calls (`Init_FreeType`, `Load_Glyph`, `New_Memory_Face`, ...).
- There is **no HarfBuzz** anywhere in the tree (`configure` has no harfbuzz option). FriBidi is optional and off in the native
  build (`~/work/tmp/nat-ko2026/config.mk:128` `# USE_FRIBIDI = 1`; `USE_FREETYPE2 = 1` at `:119`).
- The `jamo` branch had a `TtfGlyphSource` (`git show jamo:graphics/hires_text/glyph_source_ttf.h`, 356 + 824 lines) over the old
  `UnicodeGlyphSource`, with a `gamma=` curve, `lineFit`, `chooseFitSize` and `pixelGridSize`. That is prior art to read, not code to
  port: its interface (fixed row stride, `row(cp, y)`) does not exist any more.

Conclusion: `TTFFont` cannot be reused as it is (no coverage access, unbounded cache, eager Latin-1 pre-rasterisation, point/DPI
sizing, no face index or axes). P10 writes a small FreeType face class inside `graphics/hires_text/` that follows `ttf.cpp`'s
conventions (`FORBIDDEN_SYMBOL_ALLOW_ALL`, an `FT_Stream` over a `SeekableReadStream`, `ttf.cpp:133-160`) and leaves
`graphics/fonts/ttf.*` untouched (a smaller upstream diff).

### 1.4 Where FreeType is built

| Port | FreeType in ScummVM builds | Source of the claim | Status for P10 |
|---|---|---|---|
| Linux (SDL) | system libfreetype, `configure` autodetect (`configure:187`, `:6828`) | native build `USE_FREETYPE2 = 1` | primary dev/test platform |
| Windows (SDL, MinGW/MSVC) | FreeType is part of the release dependency set (the GUI needs it for `fonts.dat` / `fonts-cjk.dat`) | release builds ship `fonts-cjk.dat` | target; check the cross build has `USE_FREETYPE2` (T0) |
| macOS | static `libfreetype.a` (`ports.mk:485-486`) | code | target |
| Android | built with FreeType in the official deps | to verify (T0) | best effort |
| iOS / tvOS (ios7) | the ios7 libs bundle FreeType | to verify (T0) | best effort |
| libretro | `USE_FREETYPE2` when its deps provide it (`backends/platform/libretro/dependencies.mk:429-435`) | code | best effort, no special work |
| DS, Wii/GameCube, PSP, ... | several force `_freetype2=no` (for example DS, `configure:3872`; `configure:4364`) | code | SVF only (same as DOS) |
| DOS (DJGPP) | `--disable-freetype2` (`backends/platform/dos/build-dos.sh:179`) | code | **out of scope**: SVF/bitmap only |

### 1.5 The shipped HIRESTTF.MAP files (harness, private)

Measured in `~/work/scummvm/harness/dos/release/*/HIRESTTF.MAP` (harness `9ee72a5`): 9 packs have one.

- `kq1`, `kq4`: the same SVF faces as `HIRESVF.MAP` ("KQ1 no longer has a TrueType preset", `kq1/HIRESTTF.MAP:3-6`).
- `lb1`, `camelot`, `lsl1e`, `lsl2`, `pq2`, `qfg1e`, `qfg2`: `[fonts]`
  `ko=data:hires_text/fonts/nanumgothic/NanumGothic-Bold.ttf`, `batang=data:hires_text/fonts/gowunbatang/GowunBatang-Bold.ttf`,
  `cjk=data:NotoSansKR-Bold.otf` (the comment says: from ScummVM's own `fonts-cjk.dat`). Chains are `ko,cjk` or `batang,cjk`.
  Message-box ids carry `size=18`. **The bare `[font]` and `[font.0]` have no `size=`**, so the map's "size 0 = the face's own" rule
  (`hires-map-v3.md:69`) must be given a meaning for a face that has no own size (section 3.4). Other details: no `missing=`,
  `range.basic-latin=same`, `advance.basic-latin=font`, no `[load]`/`[preload]` (`game_maps.py:212` drops them).
- They are generated by `game_maps.py ttf_map()` (`:206-`) from `TTF_FACES` (`:161-167`: NanumGothic-Bold, GowunBatang-Bold,
  BlackHanSans-Regular, Coustard-Black) and `ttf_spec()` (`:181-203`, the SVF -> (TTF, px) bake specs).
- The **ttf-ko1** pack (`build_font_pack.py:77-79`, `:535-540`) copies svf-fonts-open `ttf/` (except `candidates`) to
  `hires_text/fonts/<family>/`. Sizes in svf-fonts-open `ttf/`: nanumgothic 4.0 MB (Bold 2.07 MB), gowunbatang 7.9 MB (one 8.2 MB
  file), galmuri 11 MB, nanummyeongjo 3.0 MB, nanumpenscript 3.1 MB, blackhansans 1.0 MB, ebgaramond 0.8 MB (variable font
  `EBGaramond-VF.ttf`), caveat 0.4 MB (`Caveat-VF.ttf`, variable), coustard 0.1 MB, neodgm 0.6 MB.

Two problems with the shipped maps that P10 must handle **without changing them**:

1. `data:NotoSansKR-Bold.otf` is not a loose file. `HiResDiskFiles::locate()` looks in extrapaths, `DATA_PATH` and `SearchMan`
   (`hires_files.cpp:87-100`), and `fonts-cjk.dat` is a zip that is not in `SearchMan`. So today the `cjk` fallback is never found.
   P10 adds a lookup of `data:` members inside `fonts.dat` / `fonts-cjk.dat` (section 3.6).
2. On a CLUT8 target, every chain of these maps has only TTF faces. Because TTF is never CLUT8, the map would draw nothing. The
   pick must therefore pass over the map, and the next kind (svf) draws (section 3.5).

### 1.6 How the SVF AA faces relate to the TTF files

`tools/build/faces.tsv` in svf-fonts-open records the recipes, for example `dos/NGOTB16.SVF` = `mkfont NanumGothic-Bold.ttf --size 16
--cell 16 --width 16 --bpp 2 --ascent 14 --clip-cell` (`faces.tsv:62`) and `dos/GBATB17.SVF` = `GowunBatang-Bold --size 17 --cell 16
--bpp 2 --ascent 15 --clip-cell` (`:16`). `mkfont.py` opens the font with Pillow `ImageFont.truetype(path, size)`, which is a FreeType
**pixel size** (em = size px), rasterises with FreeType's default AA (Pillow `fontmode "L"`; mono only with `--mono-hint`,
`mkfont.py:461-466`, `:653-655`), and rounds advances (`font_advance`, `:581-588`). When no `--ascent` is given, the ascent comes from
`choose_ascent_from()` (`:429-451`): the font's ascent if ascent + descent fit the cell, else the probe ink box (`한글AQg`) centred in
the cell. Pillow here is 10.2.0 with FreeType 2.13.2; the system FreeType is libtool 26.1.20 (2.13.x).

The test fixtures `NG16P` (2 bpp) and `NG16P8` (8 bpp, a few glyphs) in `test/graphics/svf_fixture_aa.h` were made exactly this way
from `dists/svf-fonts-open/ttf/nanumgothic/NanumGothic-Bold.ttf` (`docs/korean/plans/AA-tests.md:21-50`). They are the natural
yardstick for "the TTF path matches the SVF AA path" (section 8.2).

## 2. Goals and non-goals

### Goals

1. On FreeType builds (Windows, Linux, macOS; Android, iOS and libretro when their builds have FreeType), a map can name
   TrueType (`.ttf`), OpenType-CFF (`.otf`), and collection (`.ttc`/`.otc`) files as faces. Those faces draw **8-bit
   anti-aliased coverage** into the same `TextPlane`, blended by the same `composeSpan` on rgb565, rgb555 and rgb888.
2. One map syntax for all faces: `size=`, `cell=`, `align=`, `shift=`, `advance=`, `missing=`, `range.`, `advance.`, `same`,
   `original` and the qualifiers mean the same for a TTF face as for an SVF face. A chain may mix them
   (`face=ko,ngotb16,neodg16a`).
3. `HIRESTTF.MAP` is read: `hires_text_font=ttf` puts it first, and `auto` keeps SVF -> BIT -> TTF.
4. The same map files work unchanged on DOS and on other non-FreeType builds: a TTF face is skipped (one debug note per face, not
   a warning in every log), the next face of the chain draws, and a map whose values would draw nothing is passed over, as with a
   missing face.
5. TTF faces never draw on CLUT8 targets or on 1 bpp text layers (Towns, AGI). They are left out of the chain there.
6. Optional OpenType features that matter for Korean game text: collections (face index), variable fonts (named instance or axis
   values such as `wght`), and CFF outlines.
7. A bounded memory and time cost: a lazy per-glyph raster cache with a byte cap, advances cached apart from bitmaps, and no
   eager rasterisation of 2,350 or 11,172 syllables.
8. Tests: host unit tests with a tiny self-made test font (TrueType, CFF, collection and variable variants), golden comparisons
   against the SVF AA fixtures that were baked from the same TTF, and native game runs with screenshots on Linux (plus a Windows
   run).

### Non-goals

- DOS and every other port without FreeType: no FreeType build, no memory work, no bundled rasteriser (stb_truetype or similar)
  in P10 (open decision O-4 if the owner ever wants it).
- 1 bpp TTF on CLUT8 (`--mono-hint` style run-time mono rendering). This is forbidden by the AA-only rule. A 1 bpp face made from
  a TTF is an SVF baked offline, as today.
- Text shaping: no HarfBuzz, no GSUB/GPOS. Korean game text is precomposed syllables (U+AC00-U+D7A3), and the input path emits NFC
  (DESIGN 6, `DESIGN.md:402-405`). Conjoining jamo (U+1100-U+11FF sequences, Old Hangul) are drawn one code point at a time from
  the cmap, which is what the SVF path does for them too. No `ccmp`/`ljmo`/`vjmo`/`tjmo`. Pair kerning (GPOS `kern` or legacy
  `kern`) is not applied: `HiResFontSet` measures and draws per code point (`font_set.cpp:241-259`, `:336-363`) and the SVF path has
  no kerning either.
- Sub-pixel (LCD) rendering, colour fonts (COLR/CPAL, CBDT, sbix), synthetic bold/italic.
- A larger hi-res plane than 2x for desktop DPI (3x/4x). The plane resolution is the engine's (`kScale = 2` in SCI); the backend
  scales the composed screen. This is a separate engine-wide change (open decision O-9).
- New default fonts, new presets, new `defaults.ini` rows, or changes to pack maps.
- GUI fonts (the launcher keeps `TTFFont`).

## 3. Architecture

### 3.1 The seam: `HiResGlyphSource` and `HiResFaceChain`

New header `graphics/hires_text/glyph_source.h`:

```cpp
class HiResGlyphSource {            // one face at one size (an SVF run or one TTF face)
public:
	virtual ~HiResGlyphSource() {}
	virtual bool has(uint32 cp) const = 0;
	virtual int getAscent() const = 0;          // hi-res px, after scaling
	virtual int getDescent() const = 0;
	virtual int getCellHeight() const = 0;
	virtual int getMaxCellWidth() const = 0;
	virtual int getAdvance(uint32 cp) const = 0; // advance=font; 0 when !has(cp)
	virtual bool isCoverage() const = 0;         // AA (bpp > 1); a TTF source is always true
	virtual void drawCoverage(uint32 cp, int x, int yBaseline, int w, int h,
	                          SvfChain::PlotFunc plot, void *ctx, const Common::Rect *clip) const = 0;
};
```

- `SvfRunSource` wraps an `SvfChain` that holds **consecutive** SVF faces of a plan chain. A run of SVF faces stays one
  `svf_chain`, so `missing_advance`, the composed-syllable cache, jamo composition and the scale num/den are exactly what they are
  today. A pure-SVF chain is a single run, and its pixels and advances are byte-identical to today's.
- `TtfGlyphSource` (only under `USE_FREETYPE2`): one FreeType face at one pixel size with a raster cache (section 3.3).
- `HiResFaceChain` holds `Common::Array<HiResGlyphSource *>`. `has(cp)` is true if any source has `cp`. `sourceFor(cp)` returns the first
  source that has `cp`, like `svf_chain`'s rule. `getAscent()/getDescent()` take the maximum over the sources, `getMaxCellWidth()`
  likewise, and `isCoverage()` is true if any source is AA. It also keeps `getFaceCount()` for the "no face" tests
  (`font_set.cpp:196`, `:202`, `:222`).
- `HiResFontSet::_chains` becomes `Common::Array<HiResFaceChain *>`; `route()`, `substitute()`, `getAdvance()`, `drawChar()` keep
  their logic (`font_set.cpp:215-288`) and call the chain. `addChain(SvfChain*)` (tests) stays as an overload that wraps the chain in
  a one-run `HiResFaceChain`.
- New `HiResFontSet::hasCoverage()` and `HiResFaceChain::has(cp)` replace the engines' `getChain(c)->getFace(f)->getBpp() > 1`
  loops. `HiResFaceCache::isCoverage(ref)` replaces `_faces->get(...)->getBpp() > 1` in `anyCoverageFace()`. For TTF it answers
  from the file kind and does not open the face.
- Missing glyphs: today a code point that no face has draws nothing and advances `missing_advance` (0) inside `svf_chain`. The new
  rule is the same: the chain's last source decides (an SVF run: its `svf_chain` rule; a TTF: 0). `missing=` is unchanged: it
  substitutes the replacement when **any** source of the chain has it (`font_set.cpp:234-239`). `.notdef` is never drawn:
  `FT_Get_Char_Index() == 0` means `has() == false`.

### 3.2 `TtfFace`: one opened file

`graphics/hires_text/ttfface.{h,cpp}` (whole file under `#ifdef USE_FREETYPE2`, with `#define FORBIDDEN_SYMBOL_ALLOW_ALL` as in
`ttf.cpp:20-24`):

- It owns one `FT_Library` per `HiResFaceCache` (FreeType libraries are cheap, and this avoids touching the private `TTFLibrary` in
  `ttf.cpp`). Open decision O-1 covers sharing it instead.
- It opens with `FT_Open_Face` over an `FT_Stream` whose read callback reads the `SeekableReadStream` (`ttf.cpp:133-160` is the
  model). FreeType reads tables and glyph data on demand, so an 8 MB GowunBatang is **not** read whole. `[load] name=whole` reads it
  into memory with `FT_New_Memory_Face` (capped by `SvfFace::kMaxWholeSize`, 16 MB, `svfface.h:56`).
- **One `FT_Face` per (file, face index, instance/axes) and one `FT_Size` per pixel size** (`FT_New_Size` / `FT_Activate_Size`),
  so `[font.1] size=18` and `[font.0] size=16` of the same file share the face.
- Face index: `FT_Open_Face(..., index)`. For a named instance of a variable font use `(instance << 16) | index`. Axis values use
  `FT_Get_MM_Var` + `FT_Set_Var_Design_Coordinates` (tags `wght`, `wdth`, `opsz`, ...). A value that is not on an axis warns and is
  ignored. **No synthetic bold.**
- The kind is decided by sniffing, not by name: `0x00010000`, `true`, `OTTO` (CFF), `ttcf` (collection) -> TTF; `SVFN` -> SVF; else
  `not an SVF v3 face or a TrueType/OpenType font`. For the availability check, which must not open files
  (`map_pick.cpp:30-35`), the extension `.ttf .otf .ttc .otc` (case-insensitive) is enough.

### 3.3 `TtfGlyphSource`: size, hinting, metrics, raster cache

**Size.** The face is set with `FT_Set_Pixel_Sizes(face, 0, P)`, where P is in **plane pixels**, so em = P px. This is the same as
`mkfont --size P` (Pillow pixel size). P comes from the map (section 3.4). DPI does not apply: the plane is in pixels, and
`TTFFont`'s point/DPI path (`ttf.cpp:305`) is not used.

**Hinting.** These modes map to FreeType load flags:

| mode | load flags | render | use |
|---|---|---|---|
| `normal` | `FT_LOAD_DEFAULT` (TrueType bytecode with the v40 interpreter, or CFF hinting, or the auto-hinter when the font has no hints) | `FT_RENDER_MODE_NORMAL` | what Pillow, and therefore mkfont, did: the golden-equality mode |
| `light` | `FT_LOAD_TARGET_LIGHT` | `FT_RENDER_MODE_LIGHT` | vertical-only snapping, `TTFFont`'s default (`ttf.h:107`) |
| `none` | `FT_LOAD_NO_HINTING` | `FT_RENDER_MODE_NORMAL` | unhinted outlines, the most faithful shapes at 24 px and up |

`mono` is **not** offered (AA-only rule). The proposed default is `normal`, because it reproduces the SVF faces that were baked from
the same TTF (open decision O-2). `FT_LOAD_NO_BITMAP` is always set, so embedded bitmap strikes are not used: they are 1 bpp in most
CJK fonts and would break the AA-only rule. Galmuri and neodgm, which are pixel-grid TTFs, are therefore drawn from their outlines.
They should be SVF faces in maps (a note in section 10). Stem darkening stays off, which is the FreeType default for CFF since
2.9.1, so `NotoSansKR-Bold.otf` (CFF) is drawn without it.

**Gamma.** None: coverage is FreeType's linear 8-bit value and goes straight to `TextPlane::plot`, the same as an 8 bpp SVF cell.
Then the existing blend `(d*(255-a)+s*a+127)/255` applies on every RGB target. This keeps "an SVF face baked from font X at P px"
and "font X at P px through FreeType" visually equal. Open decision O-3 covers an optional gamma.

**Metrics** (identical meaning to SVF so one map syntax works):

- cell height = `cell` (default P, as `mkfont --cell` defaults to `--size`),
- ascent = the map's per-face `ascent` if given (section 3.4), else `choose_ascent_from()` **ported exactly** from
  `mkfont.py:429-451` (font ascender/descender at P from `size->metrics`; probe ink box of `한글AQg`, or `AQgjy` for a face without
  Hangul, measured with the same load flags). This gives a 16 px NanumGothic the same line box as an SVF baked without `--ascent`.
- descent = cell height - ascent; max cell width = max(P, hinted `max_advance`) (only `advance=cell` and AGI-style fitting use it),
- advance (`advance=font`) = `round(advance.x / 64)` of the loaded glyph (hinted advance in `normal`/`light`, linear in `none`),
  the same rounding as `mkfont`'s `round(font.getlength(ch))` (`mkfont.py:583`). Not `TTFFont`'s `ceil` (`ttf.cpp:830`).
- Ink is placed at `pen.x + bitmap_left`, `baseline - bitmap_top`. It is **not** clipped to the cell: `cell=glyph`/`cell=game`
  and the engines' clipping work as for an SVF glyph. An SVF face baked with `--clip-cell` has its ink cut; a TTF does not. This
  is the one expected visible difference (section 8.2).

**Scale.** `HiResBuildParams::multiplier` (2 at `scale=1` in SCI, `font_set.h:57-68`) and the `cell=glyph` fit factor
(`placement.cpp`) multiply P: a TTF source is **rasterised** at `P x num / den` (rounded, minimum 4) instead of pixel-copying a
smaller raster. The result is sharper than a scaled SVF and has the same box (within one rounding pixel). The fit loop
(`font_set.cpp:177-189`) keeps working on `FaceBox`es; for a TTF the box is (ascent, cell, max width) at P.

**Raster cache.** Glyphs are rasterised lazily, the first time `drawCoverage(cp)` needs them. The cache is an LRU of
`{cp -> left, top, w, h, coverage bytes}` bounded in bytes. The default is 1 MB per source, about 2,000 glyphs at 16-24 px (a 16 px
Hangul glyph is about 16x17 = 272 bytes plus a 16-byte header). Advances are kept in a separate `HashMap<uint32, int16>` that is
filled by measuring (`FT_Load_Glyph` without render). Line breaking and `measure()` therefore never rasterise. There is no preload of
the 2,350 or 11,172 set. Desktop cost of a cold glyph at 16-24 px is about 10-50 µs (to be measured in T2), so a 40-syllable line is at
most about 2 ms on first draw, and later frames are cache hits. `[preload]` lists are ignored for TTF faces, with one debug note. The
harness drops them from TTF maps anyway (`game_maps.py:212`).

**Memory per face, desktop.** The `FT_Face` over a stream is a few hundred KB for TrueType and more for CFF (Private/Subrs
dictionaries). Each size adds a small `FT_Size`. The raster cache is capped at 1 MB per source, and advances use about 4 bytes per
code point used. A game with three TTF ids at two sizes stays under about 5 MB. This must be measured in T5 (RSS before and after a
scripted LB1 run).

### 3.4 Map v3 additions (version stays 3)

All additions are **additive**. `[map] version=3` stays. An engine built before P10 warns `unknown section [ttf]` once and ignores
it (`font_map.cpp:521-536`), so a map that uses the new section still loads there.

1. **Face values.** `[fonts] name=data:path.ttf|.otf|.ttc|.otc` (as today). No new value syntax: options go in a section.
2. **New section `[ttf]`**, qualifiable like `[load]` (`[ttf:rgb]`, `[ttf:sci]`, merge order as `hires-map-v3.md` section 2). Keys
   are `<face name>.<option>`:

   | Key | Values | Default | Meaning |
   |---|---|---|---|
   | `NAME.index` | 0..65535 | 0 | face in a collection |
   | `NAME.instance` | 0..65535 | 0 (default instance) | named instance of a variable font (1-based as FreeType counts) |
   | `NAME.wght`, `NAME.wdth`, `NAME.opsz`, `NAME.axis.TAG` | number | the font's default | axis design coordinate; `wght=700` |
   | `NAME.hinting` | `normal light none` | the setting `hires_text_ttf_hinting`, else `normal` | section 3.3 |
   | `NAME.size` | 4..255 | - | the face's "own size" for `size=0` chains (see below) |
   | `NAME.cell` | 4..255 | P | cell height in px at the face's size |
   | `NAME.ascent` | 1..255 | `choose_ascent_from` | baseline row in the cell (like `mkfont --ascent`) |

   Unknown keys warn `unknown key`. A key for a name that `[fonts]` lacks warns `[ttf] names 'x', which [fonts] does not` (same as
   `[load]`, `font_map.cpp:611-631`). On a non-FreeType build the section is parsed and validated the same way, and ignored.
3. **`size=` for a chain with TTF faces.** The SVF rule is: the chain is scaled so its tallest cell is `size` text px
   (`hires-map-v3.md:69`). For a mixed chain, the SVF runs keep that rule with `tallest` taken over **SVF and TTF** cells, and each
   TTF source is rasterised at `P = size x m x (its cell / tallest)`. For a TTF-only chain this is simply `P = size x m` when
   `cell` = P. **`size=0`** (the shipped `[font]`/`[font.0]` of the 7 TTF packs): a TTF face's own size is `NAME.size` if given, else
   the tallest SVF cell of the same chain, else **16 px** (the engine face NEODG16A's size and the `NGOTB16` bake size). This is open
   decision O-5. It keeps the shipped maps working as they are.
4. **Fallback chains with SVF faces** need nothing new: `face=ko,ngotb16,neodg16a` works because each face is a source of the
   `HiResFaceChain`. Per-range faces (`range.hangul-syllables=ko,...`, `range.basic-latin=...`) work unchanged
   (`id_plan.cpp:109-129`).
5. **Qualifiers** decide per target: a map can have `[font:rgb] face=ko,neo` and `[font:clut8] face=neo1bpp`. When a TTF face sits in
   a chain that is used on CLUT8 anyway, it is skipped (3.5).

### 3.5 CLUT8, text layers, non-FreeType builds: skipping a TTF face

`HiResBuildParams` gains `bool coverageAllowed` (false when the resolved target is CLUT8, which already covers the Towns layer that
offers CLUT8 only, `hires_hooks.cpp:60`, and AGI, `agi/hirestext.cpp:75`) and the build knows `USE_FREETYPE2`. In
`HiResFontSet::build()` a TTF face is **not added** when `!coverageAllowed` or the build has no FreeType. One note per face per set
goes to `getNotes()` (debug level 1, not `warning()`): `font N: face ko is a TrueType face (anti-aliased only); not used on a CLUT8
screen` / `...; this build has no FreeType`. Then:

- `map_pick`: `hiResValueAvailable()` (`map_pick.cpp:30-35`) gets a `HiResFaceUsable` predicate. A face that is a TTF file counts
  as missing when TTF is unusable (no FreeType, or the caller knows the target is CLUT8: `options.target == clut8`,
  `blend=off`, or `offered == clut8 only`). A `HIRESTTF.MAP` whose values are all TTF is passed over with
  `ttf map HIRESTTF.MAP: face ko is TrueType, which this screen/build cannot draw`, and the next kind loads. This is how DOS
  behaves with `hires_text_font=ttf` set: HIRESVF.MAP draws.
- `hiResFontKindBuilt(kHiResFontTtf)` returns `true` only `#ifdef USE_FREETYPE2` (`hires_options.cpp:321-323`). The note at
  `map_pick.cpp:101-102` stays only for builds without FreeType, reworded `hires_text_font=ttf: this build has no FreeType; TrueType
  maps are not read`.
- A render target that **changes** after setup (`SciHiResText::setScreenFormat`, `sci/graphics/hirestext.cpp:119-142`; SCUMM
  `hires_text.cpp:119-131`): RGB -> CLUT8 rebuilds the sets, and the rebuild skips the TTF faces. If the map then has an id with no
  usable face, `build()` fails for that id and the engine draws it with the game font (today's "no face" behaviour). A note says so.
- The AA-on-CLUT8 warning (`sci/graphics/hirestext.cpp:166-176`) never fires for TTF faces, because they are not in a CLUT8 set.

### 3.6 Where fonts live

1. `data:hires_text/fonts/<family>/<file>` from the **ttf-ko1** pack, unzipped into the game folder, next to the executable, or
   into an extrapath (the existing `data:` rule, `hires_files.cpp:87-100`). No change.
2. **New: members of ScummVM's own font archives.** If a `data:` path is not found on disk or in `SearchMan`, `HiResDiskFiles`
   looks it up as a member of `fonts.dat` and then `fonts-cjk.dat` (found like `loadTTFFontFromArchive`, `ttf.cpp:950-990`:
   extrapath, then `SearchMan`). The archives are opened once and kept by `HiResDiskFiles`. The located path is
   `archive:fonts-cjk.dat/NotoSansKR-Bold.otf` (an internal prefix like `kSearchManPrefix`). This makes the shipped
   `cjk=data:NotoSansKR-Bold.otf` work. A zip member stream is decompressed in memory (about 2.3 MB for NotoSansKR-Bold), which is
   acceptable on desktop. On DOS no archive exists, so there is no lookup cost.
3. **System fonts: optional (open decision O-6, phase T6).** Proposed syntax `sys:<candidate>|<candidate>...`, resolved from a
   fixed per-OS list without fontconfig (ScummVM does not link it):
   Windows `%WINDIR%\Fonts\malgunbd.ttf` / `malgun.ttf` (Malgun Gothic); macOS `/System/Library/Fonts/AppleSDGothicNeo.ttc` (index by
   family/style name); Linux `/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc` and the Fedora/Arch paths (KR face index chosen by
   family name `Noto Sans CJK KR`); Android `/system/fonts/NotoSansCJK-Regular.ttc`. iOS sandbox access is unverified.
   Recommendation: **ship the ttf-ko1 pack + `fonts-cjk.dat` and do not use system fonts in v1**. System fonts differ per machine and
   version, which defeats golden comparisons and per-game tuning. Licence is not a criterion here; reproducibility is.
4. Size limits: no new limit beyond `SvfFace::kMaxWholeSize` (16 MB) for `[load] whole`. Streamed TTF files have no size limit.
   `hires_text_whole_kb` does **not** apply to TTF faces: they stream by default because FreeType reads on demand. This is documented.

### 3.7 Settings and log lines

- `hires_text_font=ttf`: `HIRESTTF.MAP` first on FreeType builds. `auto` is unchanged (SVF -> BIT -> TTF).
- New `hires_text_ttf_hinting = auto|normal|light|none` (auto = `normal`; per face overridden by `[ttf] NAME.hinting`). It is read
  by `parseHiResOptions` and allowed in `defaults.ini` rows (`hires_defaults.cpp` key list), and added to `kLoggedKeys`
  (`hires_options.cpp:144-145`), so the resolved-settings log prints `Hi-res text: hires_text_ttf_hinting=... (origin)`.
- `render_target`: unchanged. On desktop `auto` with an AA map picks rgb888 where offered (`hires_options.cpp:402-409`). The SDL
  surface mode does not offer rgb888 (`hires-map-v3.md:127`: rgb888 -> rgb565). Whether `gfx_mode=opengl` offers a 32-bit format to
  SCI's `hiResPickScreenFormat` is checked in T0. If not, desktop AA runs at rgb565, which is still within the rules.
- A new debug line at set build: `Hi-res text: font N: ko = NanumGothic-Bold.ttf #0 18 px (normal hinting, ascent 15, cell 18, FreeType
  2.13.2)`, which makes native runs comparable across machines.
- **No `defaults.ini` change.** For example, a `[windows] hires_text_font=ttf` row is **not** shipped. It is listed for the owner in O-8.

### 3.8 Engines

The engines only switch from the SVF objects to the new set and chain API. Their logic does not change, and there is no `#ifdef`:

- SCI `hirestext.cpp:144-150` (`anyCoverageFace` -> `_faces->isCoverage(ref)`), `:167-171` (-> `set->hasCoverage()`), plus
  `params.coverageAllowed = _target != clut8`.
- SCUMM `hires_text.cpp:133-139`, `:156-161`, `:206`, `:270` (`getChain(c)->has(cp)` keeps working on `HiResFaceChain`). Set
  `coverageAllowed` from `_target` and the text layer.
- AGI `hirestext.cpp:112-116`, `:157`, `:174`: `coverageAllowed = false` always, because AGI is CLUT8.
- `SvfFont` (`graphics/fonts/svffont.*`, the GUI/simple-engine adapter) is untouched.

## 4. Per-platform availability (after P10)

| Platform | TTF faces | Fonts | Target for AA | Tested in P10 |
|---|---|---|---|---|
| Linux (SDL, native) | yes | ttf-ko1 pack, fonts-cjk.dat | rgb888 if offered, else rgb565 | yes: unit, golden, game runs |
| Windows (SDL) | yes | same; `sys:` Malgun Gothic only if O-6 | same | yes: one cross build + game run (native Windows, or Wine as a smoke run, T5) |
| macOS (SDL) | yes | same; `sys:` Apple SD Gothic Neo only if O-6 | same | build only, if a mac build host exists; else listed as untested |
| Android | yes if the build has FreeType (verify T0) | pack in the game folder / extrapath | rgb565 typical | not tested (note) |
| iOS / tvOS | yes if FreeType (verify T0) | same | same | not tested |
| libretro | yes when `USE_FREETYPE2` | same | frontend's format | not tested |
| DOS, DS, Wii, PSP, ... | **no**: TTF faces skipped, TTF maps passed over | SVF/bitmap | CLUT8 / rgb565 (DOS VBE) | DOS: host `make test` of a no-FreeType build + existing DOS suites unchanged |

## 5. File-by-file change list

New files:

| File | Content |
|---|---|
| `graphics/hires_text/glyph_source.h` | `HiResGlyphSource`, `HiResFaceChain` (class decl) |
| `graphics/hires_text/face_chain.cpp` | `HiResFaceChain` (has, sourceFor, metrics, draw, advance) and `SvfRunSource` |
| `graphics/hires_text/face_kind.{h,cpp}` | `hiResFaceKindOf(path)` by extension, `sniffFaceKind(stream)` by magic; pure, all builds |
| `graphics/hires_text/ttfface.{h,cpp}` | `TtfFace` (FT_Library, FT_Face over FT_Stream, sizes, index, instance, axes). The `.cpp` is all `#ifdef USE_FREETYPE2` |
| `graphics/hires_text/ttf_glyph_source.{h,cpp}` | `TtfGlyphSource` (pixel size, hinting, ascent rule, advance cache, LRU raster cache) |
| `graphics/hires_text/ttf_ascent.{h,cpp}` | the pure port of `choose_ascent_from()` (all builds; unit-tested against the Python values) |
| `tools/korean/mk_test_ttf.py` | fontTools FontBuilder: `HRTEST.ttf` (glyf), `HRTEST.otf` (CFF), `HRTEST.ttc` (2 faces), `HRTESTVF.ttf` (`wght` 100-900, two named instances); about 10 glyphs: `A g . 가 한 글 뷁 □(U+25A1) ́(U+0301)` + `.notdef`; writes `test/graphics/hires_ttf_fixture.h` with the bytes as C arrays and sha256 |
| `test/graphics/hires_ttf_fixture.h` | generated, self-made font (no licence issue) |
| `test/graphics/hires_text_face_chain.h` | seam tests (all builds): pure-SVF chain identical to today (advances, ascent, a drawn line vs the existing goldens), mixed chain with a fake source |
| `test/graphics/hires_text_ttf.h` | FreeType tests (listed in `test/module.mk` only `ifdef USE_FREETYPE2`, as `debug_cmd.h` is, `test/module.mk:23-27`) |
| `test/graphics/hires_text_ttf_golden.h` | NG16P8 / NG16P vs TtfGlyphSource on `dists/svf-fonts-open/ttf/nanumgothic/NanumGothic-Bold.ttf` (skips when the submodule file is absent) |

Modified files:

| File | Change |
|---|---|
| `graphics/module.mk` | add the new objects (TTF ones compile to nothing without FreeType) |
| `graphics/hires_text/font_set.{h,cpp}` | `HiResFaceCache` holds SVF faces **and** `TtfFace`s (`getSvf/getTtf`, `isCoverage(ref)`, kind by sniff); `build()` groups consecutive SVF faces into `SvfRunSource`s, adds `TtfGlyphSource`s at the computed P, skips TTF per 3.5 with notes; `_chains` -> `HiResFaceChain*`; `hasCoverage()`; `HiResBuildParams::coverageAllowed`; `[preload]` warm only for SVF |
| `graphics/hires_text/placement.{h,cpp}` | `FaceBox` unchanged; helper to compute a TTF source's P from (size, m, num/den, cell) with rounding rules in one place |
| `graphics/hires_text/font_map.{h,cpp}` | `[ttf]` section (known section list `:521-536`), `HiResTtfOptions` per face name, validation messages, qualifier merge like `[load]` |
| `graphics/hires_text/map_pick.{h,cpp}` | usable-face predicate in `hiResValueAvailable`/`mapAvailable`; the ttf note reworded; the pass-over note |
| `graphics/hires_text/hires_options.{h,cpp}` | `hiResFontKindBuilt(ttf)` = `USE_FREETYPE2`; `hires_text_ttf_hinting` parse + `kLoggedKeys`; `HiResOptions::ttfHinting` |
| `graphics/hires_text/hires_defaults.cpp` | accept the new key in rows |
| `graphics/hires_text/hires_files.{h,cpp}` | `fonts.dat`/`fonts-cjk.dat` member lookup for `data:` (`archive:` prefix in `locate/open`); `sys:` only in T6 |
| `engines/sci/graphics/hirestext.cpp` | 3.8 (about 15 lines) |
| `engines/scumm/hires_text.cpp` | 3.8 (about 15 lines) |
| `engines/agi/hirestext.cpp` | 3.8 (about 8 lines) |
| `test/module.mk` | new headers; `ifdef USE_FREETYPE2` block |
| `docs/korean/hires-map-v3.md` | `[ttf]`, finding 4 closed, the `size=0` rule, skip rules, archive lookup |
| `docs/korean/DESIGN.md` | 5.2 item 5 updated to what was built; section 4 matrix |
| `docs/korean/plans/P10-notes.md` | results and measurements (written during T5) |

Not changed: `graphics/fonts/ttf.*`, `graphics/svf/*` (vendored), `backends/platform/dos/*`, `dists/engine-data/hires_text/defaults.ini`,
every pack map, `game_maps.py`/`build_font_pack.py` (harness). `mapcheck` in the harness is rebuilt against the new parser, which
needs no source change.

## 6. Phases, sizes, review gates

Each phase ends with `make test` on the native FreeType build **and** on a `--disable-freetype2` host build (it stands in for DOS),
plus an **independent review** by a lane that did not implement it: an in-session Claude reviewer and the `litellm-codex` read-only
lane, given the diff and this plan, not the implementer's conclusions. Findings go back to the phase's own implementer by resume. The
next phase starts only after the review gate is closed.

| Phase | Content | Days | Gate |
|---|---|---|---|
| T0 | Spike, no commit to the engine: FreeType version per build (Linux system; Windows/macOS/Android/iOS dependency sets), whether OpenGL mode offers rgb888 to SCI, Pillow 10.2.0 load flags (`_imagingft.c`) to confirm `normal` = `FT_LOAD_DEFAULT \| NO_BITMAP`, cold-glyph timing at 16/24 px | 0.5-1 | facts recorded in P10-notes; owner answers O-1..O-9 |
| T1 | Seam: `glyph_source.h`, `HiResFaceChain`, `SvfRunSource`, `HiResFontSet` and engines moved to it, `hasCoverage`, `coverageAllowed` plumbed (no TTF yet) | 2-3 | **zero pixel change**: all existing goldens, the P8 golden dump, the SCI/SCUMM/AGI suites, and a native frame diff of 3 packs (KQ1, LB1, MI1) byte-identical |
| T2 | `face_kind`, `ttf_ascent`, `TtfFace`, `TtfGlyphSource`, test font generator and fixture, unit tests | 3-4 | unit tests green on FreeType build; no-FreeType build compiles and skips; ASan run clean |
| T3 | `[ttf]` section, size/P rule incl. `size=0`, mixed chains, skip rules, map pick predicate, `hiResFontKindBuilt`, `fonts-cjk.dat` lookup, `hires_text_ttf_hinting` + log | 2-3 | map parser tests (each message exact), pick tests (DOS-like build passes HIRESTTF over; CLUT8 passes it over), mapcheck over all 9 shipped HIRESTTF.MAP files with no warning |
| T4 | Golden comparisons (8.2), engine runs natively: LB1, Camelot, QFG2 with `hires_text_font=ttf` at rgb888 (OpenGL if offered), rgb565, rgb555, and `render_target=clut8` (must fall to HIRESVF); screenshots; RSS and first-draw timing | 2-3 | owner looks at the screenshots side by side with the SVF AA runs; measurements in P10-notes |
| T5 | Windows build and one game run (native Windows, or Wine for a smoke run), macOS build if a host exists; docs (hires-map-v3, DESIGN 5.2) | 1.5-2 | docs review |
| T6 (optional, O-6) | `sys:` system font lookup | 1.5-2 | per-OS path tests; owner decision first |

Total without T6: **11-16 days**.

## 7. Ordered task list (for sonnet implementers)

Each task is TDD: write the test, see it fail, implement, see it pass, then commit with trailer `Assisted-by: Claude Code`. Do not
change shipped maps, presets or `defaults.ini`. Scratch space goes under `~/work/tmp/scummvm-ttf-*`.

**T1 seam**

1. Add `glyph_source.h` with `HiResGlyphSource` and `HiResFaceChain` (decl only); add `test/graphics/hires_text_face_chain.h`
   with a fake source (fixed advances, a 2x2 coverage block) testing `has/sourceFor` order, max ascent/descent, `isCoverage`.
2. Implement `SvfRunSource` over an `SvfChain` (delegating 1:1) and `HiResFaceChain` in `face_chain.cpp`; test: a one-run chain
   gives the same `getWidth`, ascent, descent and drawn coverage as the bare `SvfChain` for the strings of `svf_aa.h` ChainPJ/ChainLPJ.
3. Switch `HiResFontSet` to `HiResFaceChain` (`_chains`, `build`, `route`, `substitute`, `getAdvance`, `drawChar`,
   `getAscent/Descent`), keep `addChain(SvfChain*)` as a wrapper; add `hasCoverage()`; run every `hires_text_*` suite: no change.
4. Add `HiResBuildParams::coverageAllowed` (default true) and `HiResFaceCache::isCoverage(ref)`; move SCI, SCUMM, AGI off
   `getChain()->getFace()->getBpp()` (3.8). Run the engine suites and the native frame diff (KQ1, LB1, MI1 at clut8 and rgb565).

**T2 TTF source**

5. `tools/korean/mk_test_ttf.py` + generated `hires_ttf_fixture.h`; a `--check` mode that regenerates and compares, like
   `mkgolden.py --check`.
6. `face_kind.{h,cpp}`: extension and magic sniff; tests for each magic, an SVF, garbage, and an empty stream.
7. `ttf_ascent.{h,cpp}`: port `choose_ascent_from()`; table test with values computed by the Python function (include the
   Hangul and Latin branches and the `ink_h > cell_h` branch).
8. `TtfFace`: open over a stream, whole, index (ttc), instance and axes (VF); errors for a bad index or axis; test each fixture
   variant; `FT_Done_*` on every path (ASan).
9. `TtfGlyphSource`: pixel size, hinting modes, metrics (3.3), `has` via `FT_Get_Char_Index`, advance cache, lazy LRU raster cache with
   a byte cap (test eviction at a tiny cap), `drawCoverage` placement (`bitmap_left/top`), no ink for `.notdef`; test the
   coverage of `가` at 16 px against a checked-in expected dump **only when** the FreeType version equals the one recorded, else
   compare the ink box and coverage sum within tolerance.

**T3 map and pick**

10. `font_map`: `[ttf]` section, keys of 3.4, messages; parser tests (each message string exact; qualifier merge; name not in
    `[fonts]`).
11. `HiResFontSet::build`: TTF sources with P from the size rule (incl. `size=0` -> `NAME.size` / tallest SVF / 16), mixed chains,
    skip rules with notes; tests with fixture TTF + the NG16 SVF fixtures (mixed `[ttf, P]`, `[P, ttf]`, CLUT8 skip, `scale=1`
    multiplier, `cell=glyph` fit).
12. `map_pick`: usable predicate, pass-over note; `hiResFontKindBuilt`; tests for FreeType and no-FreeType builds (the latter via
    a compile-time constant exposed for tests).
13. `hires_files`: `fonts.dat`/`fonts-cjk.dat` member lookup (`archive:` paths), tests with a tiny zip fixture.
14. `hires_text_ttf_hinting` setting + defaults key + `kLoggedKeys`; the per-face debug line.

**T4 verification**

15. `hires_text_ttf_golden.h` (8.2); record results.
16. Native runs and screenshots (8.3); RSS and timing; `P10-notes.md`.

**T5 ports and docs**

17. Windows build + run; macOS build if possible; update `hires-map-v3.md` and DESIGN 5.2.

## 8. Testing

### 8.1 Host unit tests (CxxTest, `make test`)

- All builds: seam tests (T1), `face_kind`, `ttf_ascent`, `[ttf]` parsing, pick rules with the no-FreeType predicate.
- FreeType builds only: `TtfFace`/`TtfGlyphSource` on the four fixture fonts; mixed chains; CLUT8 skip; cache eviction; archive
  lookup.
- An ASan build of the suite (as AA-tests did, `AA-tests.md:10-12`) with 0 sanitizer lines.
- Counts are recorded before and after. Today `make test` SCI build = 727 at the AA round; the current count is taken in T0.

### 8.2 Golden comparisons against the SVF AA path ("where applicable")

These are skeptical by design. Exact equality is expected only when all of the following hold:

- the same FreeType version as the bake (Pillow 10.2.0 bundles FreeType 2.13.2; the test prints both `FT_Library_Version` and the
  recorded bake version),
- the same load flags (`normal` = what Pillow used, confirmed in T0),
- the glyph's ink lies inside the SVF cell (the SVF faces were baked with `--clip-cell`, so ink outside the cell is cut there and
  kept here),
- the same ascent (NG16P/NG16P8 were baked without `--ascent`, so `choose_ascent_from` gives it; `NGOTB16` used `--ascent 14`, so
  its comparison sets `[ttf] NAME.ascent=14`).

Comparisons:

1. **8 bpp**: `NG16P8` glyphs vs `TtfGlyphSource(NanumGothic-Bold, 16, normal)`: per glyph, inside the cell: exact if the
   versions match; otherwise report max |Δ| and mean |Δ|, and fail above a tolerance fixed in T0 from a measured version pair
   (proposed: mean ≤ 2, max ≤ 64, ink box equal ±1).
2. **2 bpp**: `NG16P` vs the TTF coverage quantised with mkfont's `quantize2` -> levels: the same rule.
3. **Advances**: every code point of NG16P vs `getAdvance` (exact, hinted advance rounded).
4. **Line composite**: draw the `svf_aa.h` ChainPJ string through `HiResFontSet` once with `[P]` and once with `[ttf]`, compose
   with `composeSpan` at rgb565 / rgb555 / rgb888, and report the pixel difference classes (topology, stray dot, width, shift, per
   the owner's loss-not-pixel-count rule) as a table in P10-notes rather than as a raw count.

### 8.3 Game runs (native Linux, then Windows)

- LB1, Camelot, QFG2 (`HIRESTTF.MAP` with ko/batang/cjk): `hires_text_font=ttf` at rgb888 (OpenGL, if offered), rgb565, rgb555;
  the same frames with `hires_text_font=svf` (the SVF AA faces baked from the same TTF) for side-by-side review by the owner
  (screenshots under `~/work/tmp/ko-screenshots/ttf-*.png`, shared as soon as they exist).
- `render_target=clut8` + `hires_text_font=ttf`: log shows the pass-over note, HIRESVF draws.
- Without the ttf-ko1 pack: the `cjk` face from `fonts-cjk.dat` draws (Noto Sans KR Bold CFF).
- Without the pack and without `fonts-cjk.dat`: HIRESTTF passed over (`face ko is missing`), HIRESVF draws.
- A pack map with a mixed chain (scratch copy only, not shipped): `face=ko,ngotb16,neodg16a` with a character only NEODG16A has.
- The resolved-settings log lines and the per-face debug line are in every run log.
- A no-FreeType native build (`--disable-freetype2`) running LB1 with `hires_text_font=ttf`: the same frames as `svf`. This is the
  "map unchanged on DOS" check without DOS. The DOS QEMU rig is **not** used: DOS code is not touched, and the DOS build's
  existing tests run unchanged in T1 as a regression check of the shared core.

## 9. Risks

| Risk | Effect | Mitigation |
|---|---|---|
| The T1 refactor changes SVF pixels or advances (for example `missing_advance` at a run boundary) | regression on every platform including DOS | pure-SVF chains are one run; byte-identical gate on goldens and frame diffs; review focused on it |
| FreeType versions differ per platform | TTF pixels differ between Linux, Windows and macOS builds | log the version; tolerance-based goldens; owner judges by screenshots; SVF stays the reproducible path |
| Pillow's hinting ≠ `FT_LOAD_DEFAULT` assumption | the "equal to SVF" claim fails | T0 reads Pillow 10.2.0 source and measures before T2 |
| `size=0` default (16 px) looks wrong for some packs | wrong glyph size in `[font]`/`[font.0]` of 7 packs | O-5; per-face `NAME.size` lets the owner fix it in his later font round without engine change |
| Line box of TTF differs from the SVF it replaces (ascender/descender vs `--ascent`) | SCI boxes grow (`cell=glyph`) | `choose_ascent_from` port; `NAME.ascent`/`NAME.cell` keys; golden 8.2 checks the box |
| CFF faces (NotoSansKR) slower / heavier | first-draw stutter | lazy cache + advance cache; measure in T4; streaming |
| Zip member of `fonts-cjk.dat` decompressed whole | +2.3 MB RSS | acceptable on desktop; documented |
| An archive-member path escapes (`../`) | security | reuse `isSafeDataPath` (`hires_files.cpp:57-66`) for the member name |
| Mixed AA + 1 bpp chain on RGB looks uneven | style | the owner's maps decide; no engine change |
| Embedded bitmaps (Galmuri, neodgm TTF) ignored | pixel fonts drawn blurry from outlines | `FT_LOAD_NO_BITMAP` is deliberate (AA-only); such fonts belong in SVF faces; a debug note when a face has strikes at P |
| Upstream merge conflicts | low | no change to `graphics/fonts/ttf.*` |

## 10. Notes

- Pixel-grid TTFs (neodgm, Galmuri) are "native" sources only when a bitmap original exists (owner, native-font inventory). With
  `FT_LOAD_NO_BITMAP` and AA they are blurred at non-native sizes. Maps should use their SVF faces, and P10 does not special-case
  them.
- The old `jamo` TTF source had a `gamma=` curve and a line-fit search. Neither is carried over unless O-3 asks for them.

## 11. Open decisions for the owner

| # | Question | Proposal |
|---|---|---|
| O-1 | FreeType library: one `FT_Library` per hi-res face cache, or share ScummVM's private `TTFLibrary` (needs an accessor in `graphics/fonts/ttf.cpp`, an upstream-visible change)? Which minimum FreeType version (variable fonts need ≥ 2.8, `FT_Set_Var_Design_Coordinates`; named instances ≥ 2.6)? | own library per cache; minimum 2.9 (stem-darkening default off for CFF); VF features compiled only `#if` the version allows |
| O-2 | Default hinting: `normal` (matches the SVF bakes), `light` (`TTFFont`'s default, softer), or `none`? | `normal`; `hires_text_ttf_hinting` and `[ttf] NAME.hinting` to change it |
| O-3 | Gamma on TTF coverage (8-bit LUT, for example 1.2-1.8 to darken thin strokes on dark backgrounds)? It would make TTF differ from the SVF AA faces. | none (linear, like SVF); revisit after the screenshots |
| O-4 | A bundled rasteriser (stb_truetype) for builds without FreeType? | no: those builds use SVF faces |
| O-5 | `size=0` with a TTF face (the shipped `[font]`/`[font.0]` of 7 TTF maps): 16 px, or the size of the SVF face that `HIRESVF.MAP` uses for that id? | `NAME.size`, else tallest SVF cell of the chain, else 16 |
| O-6 | System fonts (`sys:` Malgun Gothic / Apple SD Gothic Neo / Noto Sans CJK KR) in addition to the ttf-ko1 pack and `fonts-cjk.dat`? | not in v1 (T6 later if wanted) |
| O-7 | Should `fonts-cjk.dat` members be reachable through `data:` at all (makes the shipped `cjk=` entries work), or should the pack carry its own Noto/Nanum fallback? | yes, archive lookup (no pack change needed) |
| O-8 | When to make TTF a default somewhere (for example a `[windows]` or `[macos]` row `hires_text_font=ttf`)? | not in P10; part of the owner's all-at-once font change |
| O-9 | Desktop DPI: keep the 2x plane (backend scales the screen), or plan a 3x/4x plane later where TTF would gain most? | keep 2x; separate plan if wanted |
| O-10 | Variable fonts / collections in maps: allow `[ttf] NAME.wght=` etc. now (no shipped map uses them; EBGaramond-VF and Caveat-VF are in `ttf/`), or defer? | implement (small), no shipped use |
| O-11 | Platforms to test: Linux + Windows required; is a macOS build required before merge, and is Android/iOS needed at all? | Linux + Windows required; macOS/Android/iOS "builds if a host exists" |
