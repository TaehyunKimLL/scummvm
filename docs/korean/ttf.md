# TrueType and OpenType faces in the hi-res text (P10): design note

Branch `ko-2026.4-ttf-impl`, from `ko-2026.4` at `c95649b761c`. The plan is `docs/korean/plans/P10-truetype-opentype.md`; measurements,
review rounds and every decision made where the plan was silent are in `docs/korean/plans/P10-notes.md`. The map syntax, the settings and the
size rule are in `docs/korean/hires-map-v3.md` (`[ttf]`, sections 4 and 5); this note says how the pieces fit, what is guaranteed and what is not.
Each statement names the code or the test that holds it. Tests are in `test/graphics/hires_text_*.h` unless a path is given.

## What it is

A face named in a map's `[fonts]` may be a `.ttf .otf .ttc .otc` file. It draws through the same chain as an SVF face: the chain asks each
source for a character in order, the first one that has it wins (`graphics/hires_text/glyph_source.h`, `source_chain.cpp`,
`test/graphics/hires_text_source_chain.h`). Nothing is enabled by default (owner decision O-8): `hires_text_font=auto` keeps SVF -> BIT -> TTF, no
defaults.ini row, preset or built-in default turns TrueType on (the shipped LB1 and Camelot `HIRESTTF.MAP` files name TrueType faces but are read only as below) (`hires_text_hires_defaults.h` `test_shippedFileIsTheBuiltinTable`). The two shipped
`HIRESTTF.MAP` files (Laura Bow 1, Camelot) become live only with `hires_text_font=ttf`, or when a pack has no usable SVF or bitmap map.

## Where it draws, where it does not

One rule, `hiResTtfDraws(target, blend, textLayer)` (`hires_options.cpp`, `test_ttfDrawsRule`): FreeType 2.9 or newer in the build, a target that is
not `clut8`, blend not `off`, not the SCUMM FM-Towns text layer. Anywhere else a TrueType face is skipped, never thresholded (a thresholded
anti-aliased face would be a 1 bpp face; those are SVF faces). The pick applies the rule to each candidate map with that map's own target and
blend (`map_pick.cpp` `tryCandidate`); the build applies it again as a safety net (`font_set.cpp`). SCI and SCUMM re-run the pick when the screen
format changes (`test_screenChangeToClut8RepicksTheEngineMap`, `test/engines/sci/hirestext.h`, `test/engines/scumm/hires_s2.h`); AGI keeps a
CLUT8 chain: its pick is fixed to CLUT8, so a TrueType-only map is never AGI's, but a TrueType face in a chain with an SVF alternative draws on an RGB AGI screen and is left out on CLUT8 (`test_ttfFaceInAChainIsUsedOnRgbAndLeftOutOnClut8`, `test/engines/agi/hirestext.h`). No shipped AGI pack uses one.

DOS and any build without FreeType (or with FreeType older than 2.9, a compile-time test in `ttfface.cpp`) compile the same classes as failing
stubs: no face opens, `hiResTtfBuilt()` is false, TrueType maps are passed over with a note, mixed maps resolve as before. The tests run in both
states through the run-time override `hiResForceNoTtf` (`test_ttfBuiltAndTheOverride`, `test_noFreeTypeLeavesTtfOutOfTheOrderWithANote`) and
print `TEST-SKIPPED-NOFT` where a no-FreeType build cannot run a test. DJGPP builds of the three engines link without FreeType.

## Files

| File | Role |
|---|---|
| `face_kind.{h,cpp}` | the file kind by magic bytes and by extension |
| `glyph_source.h`, `source_chain.cpp` | the seam: a source gives coverage, advance and metrics; a chain picks the first source with the character |
| `ttfface.{h,cpp}` | `TtfLibrary` (one private `FT_Library` per face cache: interpreter 40, CFF stem darkening off, the raster budget), `TtfFace` (one opened file or collection member), `TtfSizedFace` (a face at one size, hinting, height and ascent; advance map; raster LRU) |
| `ttf_ascent.{h,cpp}` | `chooseAscent`, a port of mkfont's `choose_ascent` (`test_everyRowIsMkfonts` pins 68 rows dumped from mkfont `0a7f037` (5 font rows plus 9 per branch x 7 branches); `tools/korean/dump_ttf_ascent.py`, `gen_ttf_ascent_table.py`) |
| `ttf_glyph_source.{h,cpp}` | adapts a sized face to a source |
| `font_set.cpp`, `font_map.cpp`, `map_pick.cpp`, `hires_options.cpp`, `hires_files.cpp` | the `[ttf]` section and the size rule, the pick, the setting, the `fonts.dat`/`fonts-cjk.dat` member lookup |
| `text_compose.cpp`, `text_plane.h` | `hasFineCoverage`, `blendsDirectly`, `composeRows`: direct blend for 8-bit coverage |
| `tools/korean/mk_test_ttf.py` | builds the test fonts (`HRTEST.ttf`, `HRWIDE.ttf` ...) reproducibly from code; `hires_ttf_fixture.h` writes them at test time |

## What was checked against the SVF faces, and what differs

- The FreeType rules follow mkfont: the pixel size is the em in plane pixels, the advance is the linear advance rounded half to even
  (so a TrueType face and the SVF face baked from it advance alike), the ascent is `chooseAscent`. Coverage is FreeType's, no gamma (O-3).
- Goldens (`hires_text_ttf_golden.h`; FreeType 2.13.x asserts, other versions only report and print the version): NanumGothic at 16 px
  against the baked `NG16P8`: 17 of 17 glyphs equal; against `NG16P` through `quantize2`: 190 compared, 178 equal and asserted, 11 equal inside the
  cell (mkfont cut the ink to the cell, the TrueType face does not clip), 1 moved (U+005C). Line composites of the nine glyphs both faces have differ
  by intensity only (the 8-bit against the 2 bpp coverage), at rgb565, rgb555 and rgb888 (P10-notes, T4 review M4).
- Same FreeType, two versions: 2.13.2 and 2.13.3 gave 0 differing glyphs on 2,445 code points of four fonts (P10-notes 4). Other versions are not measured.
- Unclipped ink: SCI `cell=glyph` repaints the box it grew, so an overhang leaves no ghost after the box is cleared
  (`test/engines/sci/hirestext.h` `test_ttfOverhangLeavesNoGhostPixelsAfterTheBoxIsCleared`). SCUMM and AGI **cut** the ink at the glyph's box: SCUMM draws each glyph into a plane clipped to its box (`engines/scumm/hires_text.cpp`, `pclip`), AGI into its 16x16 cell (`engines/agi/hirestext.cpp`, `clip`). An overhang such as a large Latin side bearing is cut there, not ghosted. Read from the code; no test pins the cut.
- No kerning, no ligatures, no shaping: one code point, one glyph, the advance of each added (non-goal of the plan).

## Cost

- Raster cache: one global LRU budget of 4 MB for all sized faces of a face cache (`TtfLibrary::kDefaultBudget`; one value on every platform,
  the plan's 2 MB for Android and iOS was not built). Advance maps fill while measuring, without rasterising.
- Planes: the first 8-bit coverage value unpacks a plane (4 -> 8 bits a pixel, at most +128 KB per 2x plane).
- RSS, measured as a component (test runner, null OSystem; P10-notes T4): Laura Bow 1 and Camelot +3.6 MB after build, +4.3 MB after drawing every
  glyph of the map; Laura Bow 2 (a scratch `hiresttf.map` using Noto Sans KR from `fonts-cjk.dat`; the harness ships no LB2 TrueType map, so this is a stress case, not a shipped map) +8.2 MB after build and **+13.4 MB with the cache full**, of which the
  2.33 MB archive member is read twice while it is opened (4.8 MB). Build of all sets 7-22 ms. Cold glyph 3.6-18 us (P10-notes 5).
- Compose: for 8-bit coverage on 2-byte targets the table `Blend16` misses on almost every edge pixel; `composeRows` blends directly. rgb565,
  1920 x 20 px, SCI driver: 34.2 -> 6.5 ns/px; a 2 bpp plane is unchanged (2.5-2.7 ns/px), MMX paths are untouched
  (`test_composeRowsEqualsAnIndependentReference` compares every pixel with an independent formula; mutants in P10-notes).

## Known limitations (documented, not bugs to fix in P10)

1. A mixed TrueType + SVF chain under `align=game`/`font` can end 1 px taller than a fixed cell (`test_knownLimitationMixedChainLineUnderAlignGame`).
2. Embedded bitmap strikes are never used; pixel-grid fonts (Galmuri, neodgm) belong in SVF faces.
3. Outline pairs: a game that draws a text twice, once through an outline font (Camelot fonts 103/104), lays the two out separately, so both must
   have the same advances. Keep such a pair on SVF faces in the TrueType map. The harness fix is on its own branch (`camelot-ttf-outline`, not merged).
4. The SVF options `--space-advance`, `--width`, `--clip-cell` have no `[ttf]` counterpart (plan section 10).
5. Variable fonts: the keys are reserved and warn (`test_ttfT7KeysReserved`); a `.ttc` index works.
6. `hires_text_whole_kb` and `[preload]` do not apply to TrueType faces (streamed unless `[load] face=whole`, at most 16 MB).
7. System fonts (`sys:`) are not built (O-6).
8. A face member of `fonts-cjk.dat` is inflated whole, and while it opens it is held twice; reading it straight into the final array would save about 2.3 MB (idea only).

## Platforms

FreeType versions of the other builds, read from source (nothing below was built here):

| Build | Where FreeType comes from | Version | Evidence |
|---|---|---|---|
| Linux (this host) | system | 2.13.2 | run: every test and native run in this branch |
| Windows (MSVC, `--vcpkg`) | vcpkg port `freetype`, `vcpkg.json` lists it, `devtools/create_project/msvc.cpp` links `freetype.lib`/`freetyped.lib` | **2.13.3** | `.github/workflows/ci.yml` pins vcpkg commit `ef7dbf94b9198bc58f45951adcf1f041fcbc5ea0`; the port's `vcpkg.json` at that commit reads `"version": "2.13.3"` (fetched 2026-12-15) |
| Android, iOS/tvOS, macOS release dependency sets | dockerized-bb toolchains (outside this repo) build `helpers_package(freetype)` | 2.13.3 inferred (Debian trixie source) | P10-notes 1; the toolchain files were read, the image was not pulled |
| iOS/tvOS/macOS Xcode project from `create_project` | a local static library or xcframework named `freetype` (`xcode.cpp`: `DEF_LOCALLIB_STATIC`, `DEF_LOCALXCFRAMEWORK`), macOS also searches `/usr/local`, `/opt/homebrew`, `/opt/local` | whatever the builder installs | `xcode.cpp:483-485,631,748,871,1416-1418` |
| Emscripten | `-s USE_FREETYPE=1` (`configure:3432`) | the Emscripten port's | not checked |

All of them are at or above the 2.9.0 minimum. The build files need nothing for the new sources: `create_project` reads `MODULE_OBJS` of
`graphics/module.mk` literally (`ProjectProvider::createModuleList`, `create_project.cpp`), so the five objects listed there reach the MSVC, Xcode, Code::Blocks and CMake
projects; no generator lists `hires_text` files by name, no `configure` change is made, and no engine `module.mk` changed.

Only a real Windows, Android, iOS or macOS build can show: that it compiles and links with that platform's FreeType and zlib (the
`makeZipArchive` reader in `hires_files.cpp`), that `FT_Property_Set` accepts the two properties there (a refusal is logged at debug level 1, and
`hiResTtfBuilt()` stays true), the 32-bit `FT_Long` of Windows (the T7 instance limit does not apply: variable fonts are not built), path
encodings of `data:` and archive paths on Windows, that the golden suite runs and passes or reports on that FreeType version, OpenGL rgb888 on a real GPU
(only llvmpipe under Xvfb was seen: ABGR8888 classified as rgb888), and a non-MMX DOS machine drawing an 8 bpp face (the direct blend replaces about 128
divides per table refill by about 3 per pixel; not measured on hardware).
