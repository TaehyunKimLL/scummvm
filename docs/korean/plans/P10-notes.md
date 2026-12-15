# P10 notes (T0 measurements and T1 evidence)

Branch ko-2026.4-ttf-impl. Written by the T0/T1 implementer; the scratch copy with raw outputs is ~/work/tmp/p10-impl-t0/.

Legend: MEASURED = run here; SOURCE = read from source/CI files; INFERRED = deduced, not run; NOT VERIFIED = could not be checked.

## 1. FreeType per build
- Linux host: MEASURED. System libfreetype 2.13.2; `--disable-freetype2` also builds (test count identical, see 8).
- Windows (SOURCE): `vcpkg.json` lists `freetype`; `devtools/create_project/msvc.cpp:71` carries the library entries; the CI baseline
  (ef7dbf94) pins vcpkg's freetype port at 2.13.3. No Windows build was run. NOT VERIFIED at run time.
- Android / iOS / macOS (SOURCE + INFERRED): the dockerized-bb toolchains build `helpers_package(freetype)`
  (`toolchains/m4/android/packages_list.m4:42`, `apple/xos.m4:139`, `apple/macosx.m4:148`) from a Debian trixie source fetch
  (2.13.3+dfsg per sources.debian.org). Docker image not pulled: the version is inferred. A local Android arm64 dep set
  (`~/opt/android-deps/arm64-v8a`, libtool 26.2.20 = 2.13.3) exists but is not the official set.
- DOS: no FreeType (DJGPP build links without it; see T1 evidence below).

## 2. Pillow 10.2.0 (Ubuntu python3-pil 10.2.0-1ubuntu1.5)
- MEASURED: it links the same system FreeType 2.13.2 (plus raqm 0.10.1). So Pillow and a system ScummVM build share one FreeType here.
- SOURCE (`_imagingft.c`): `FT_Request_Size` NOMINAL, size*64 both axes (= `FT_Set_Pixel_Sizes(0,P)`); load flags `FT_LOAD_DEFAULT`
  (embedded strikes NOT disabled) + `FT_LOAD_RENDER` for drawing (+ `TARGET_MONO` in mode "1"); with a stroke `NO_BITMAP`.
  `PIXEL(x)=((x+32)&-64)>>6` (round half up).
- MEASURED, 2445 code points (all KS X 1001 Hangul + ASCII) x NanumGothic-Bold 16/18, GowunBatang-Bold 17, NotoSansKR-Bold.otf 16:
  - Pillow `getmask2` (BASIC layout) bitmap and origin == FreeType `FT_LOAD_DEFAULT|FT_LOAD_RENDER`: 2445/2445 identical in every case.
  - `FT_LOAD_DEFAULT` vs `|NO_BITMAP`: 0 glyphs differ (these fonts have no bitmap strikes).
  - `getmetrics()` == (PIXEL(ascender), -PIXEL(descender)) of the scaled size metrics: Nanum16 (14,3), Nanum18 (16,3), Gowun17 (20,5), Noto16 (19,6).
  - Advance: BASIC `getlength` == hinted `horiAdvance/64` for all glyphs. The default engine is RAQM: `getlength` is fractional
    (unhinted-like, e.g. 10.203125) and equals the linear advance within 1/64 only for some fonts; `round(raqm) == round(hinted)` for
    2445/2445 (Nanum, Noto), 2410/2445 (Gowun, 35 Latin glyphs differ by 1) while `round(raqm) == round(linear)` is 2445/2445.
    So mkfont's `int(round(font.getlength(ch)))` follows the linear advance, NOT the hinted advance, on Gowun-type fonts.
    Plan consequence: "advance = font" must say which one; a FreeType-side source using `horiAdvance` (hinted) differs from the bake by 1 px on some Latin glyphs.
- Raqm effect on the probe box: MEASURED. Whole-string `getbbox("한글AQg", anchor="ls")` raqm vs BASIC differs only in the right edge (+-1 px);
  top and bottom (the rows the bake uses) were identical in every one of 12 font/size combinations tried.
- Embedded strikes: NanumGothic-Bold, GowunBatang-Bold, NotoSansKR-Bold have no EBDT/EBLC/CBDT/sbix (fontTools). So the
  "strikes not disabled" behaviour could not be exercised with a real strike font. NOT VERIFIED on a bitmap-strike font.

## 3. `ftoption.h` system vs Pillow
Same libfreetype.so in this environment, hence identical by construction (MEASURED: `ldd`). The vcpkg, Debian trixie and bundled-wheel
builds were not compared. NOT VERIFIED.

## 4. Version pair for the golden tolerance
FreeType 2.13.2 (system) vs 2.13.3 (built from `~/opt/src/freetype-2.13.3` into scratch, static), same load flags, 2445 glyphs, modes
`pillow` and `light`: NanumGothic-Bold 16 and 32, GowunBatang-Bold 17, NotoSansKR-Bold.otf 16 and 36:
**0 glyphs differ in any pixel, advance or bearing** (max pixel diff 0). Measured tolerance for this pair: 0. Other version pairs
(2.12.x, 2.14) NOT MEASURED. Suggest the plan fixes the tolerance as 0 for 2.13.2 vs 2.13.3 and keeps any slack only as an owner choice.

## 5. Cold-glyph time (FreeType 2.13.2, single thread, load without render / load+render, per glyph, 2445 glyphs)
| font | px | load only (cold) | load+render | second load |
|---|---|---|---|---|
| NanumGothic-Bold | 16 / 32 | 3.7 / 3.4 us | 5.6 / 7.0 us | 3.5 / 3.4 us |
| NanumGothic-Bold | 18 / 36 | 3.4 / 3.5 us | 5.7 / 7.7 us | |
| NanumGothic-Bold | 24 / 48 | 3.9 / 3.4 us | 6.0 / 7.5 us | |
| GowunBatang-Bold | 16 / 32 | 9.4 / 9.1 us | 13.4 / 15.9 us | 8.9 / 8.9 us |
| GowunBatang-Bold | 24 / 48 | 9.9 / 9.4 us | 14.7 / 18.0 us | |
| NotoSansKR-Bold.otf | 16 / 32 | 2.6 / 2.2 us | 3.6 / 4.5 us | 2.2 us |
| NotoSansKR-Bold.otf | 24 / 48 | 2.1 / 2.2 us | 4.0 / 5.5 us | |
P (16..24) vs 2P (32..48): render cost grows 20-35 %, load cost does not. A 2350-syllable cold fill costs 8-45 ms on this host.
(`ftm.c`: the load+render figure is the total for a freshly loaded glyph, not an increment.) A DOS/486 figure is NOT MEASURED (FreeType is not built for DOS).

## 6. `Blend16` vs direct blend, rgb565 (standalone model of text_compose.cpp, g++ -O2, host)
Per partial-coverage pixel: 2-bpp row: table 3.4 ns, direct 4.1 ns. 8-bit row with random edge values (every edge pixel a table miss,
142000 fills): table 12.8-13.6 ns, direct 4.1 ns, i.e. the table is about 3.1x SLOWER than the direct loop in the worst case.
A real TTF row repeats coverage values, so the true penalty lies between. This is a model, not `composeSpan` itself. The plan's "about 40x"
figure stays unconfirmed. Result supports the plan's 3.9 direct path (bit-identical, gated on `!packed()`).

## 7. OpenGL
MEASURED under Xvfb (llvmpipe), `--gfx-mode=opengl`, SCI KQ1: log "Hi-res text: screen format ABGR8888@4 for render target rgb888".
So OpenGL offers a 4-byte format and SCI classifies it as the rgb888 target. Real GPU drivers NOT VERIFIED.

## 8. Test count before T1
1320 (host, FreeType and `--disable-freetype2`, exit 0 both). After T1: 1340 both, exit 0 both.

## T1 gate evidence (after the review of 61a48c12f64; final code 718605054c4)

### Text-level dump: byte-identical (the P8 dump, redone)
Tool: `test/graphics/hires_text_dump.h` (developer aid; does nothing unless a `hires-dump` folder is in the working directory). Run on
base c95649b761c and on 718605054c4, both host builds without `--enable-debug` (`-O2`), FreeType build, same inputs:
- 57 map files (every `*.map` of the 25 shipped game zips, the DOS engine-fonts zip's DATA maps and the repo's `dists/engine-data/hires_text/maps`;
  `RESOURCE.MAP` and `message.map` left out). Faces: the maps' own folders plus the font packs and the engine's NEODG16A as `data:` roots.
- Per map: engine section sci, scumm, agi x target clut8, rgb565 = 342 map loads (0 refused); every font id of the map (and id 0);
  5 build-parameter sets (multiplier 1/0/0, 2/0/0, 1 with fitLine 16, 1 with fitLine 24, 1 with fitLine 16 and fitWidth 16) = 9360 configurations;
  8910 built, 450 did not build in both trees (the 360 `hiresttf.map` and 90 bitmap/vf configurations whose TTF or face files are not in the zips).
- Per built configuration: chain count, ascent, descent, shift, the notes, and for 2457 code points (ASCII, the 2350 KS X 1001 syllables, U+FFFD, U+10FFF0 (nobody
  has it), U+0301 (combining), U+E000, U+3131, U+D7A3, U+25A1, U+00A0, 0, 0x7F, and the invalid U+D800 and U+110000): `route`, `getAdvance` with no original
  font and with two stub original fonts, and `drawChar` (return value and the whole coverage plane, index and coverage, at a fixed pen, unclipped and clipped), plus
  `measure()` of a mixed line.
- Result: 43,783,740 draws (27,426,486 non-empty), 9361 lines each; the two dumps are byte-for-byte equal (`diff` exit 0, md5 706162fe9674796a24996ac003816680
  both). 414 distinct hashes, so the dump does tell configurations apart. Files: `~/work/tmp/p10-impl-t0/dump-evidence/`.
- The first review round measured the old and new path differing for U+D800, U+DFFF and U+110000 (10 vs 0); with M1/M2 below they are equal (these
  code points are in the dump above). The dump was not run on 61a48c12f64 itself.
- Not covered: what only a TTF source can do (T2 and later); a chain of several SVF runs is covered only by unit tests (the engines build one run per chain).

### Native frame diffs: what they establish
KQ1, LB1, MI1, LSL1 AGI, clut8 and rgb565, three frames each, base run twice. The runs are not frame-synchronised: animated pixels (walking Larry,
KQ1 sparkles, MI1 title) differ between any two runs, so new-vs-base boxes can reach past the base-vs-base boxes (lsl1agi-rgb565 frame c, lsl1agi-clut8 c,
kq1-clut8 c, mi1-rgb565 c do). The earlier wording "every difference lies inside the region that also differs between the two base runs" was false and is withdrawn.
What is established: in the frames that carry text (KQ1 b, LB1 b and c, MI1 clut8 a-c, the LSL1 AGI status line in a) the new frame equals one of the base frames pixel for pixel;
KQ1 clut8 frames a and c carry no text (empty menu buttons) and say nothing about text. Every difference seen was looked at in the sheets and is animation. This is a
thin check (a few dozen glyphs, one size per game); the byte-identity claim rests on the dump above and on the unit tests (one-run chain == bare `SvfChain`).

### Tests, builds
- Host `make test` (final code): FreeType build 1344 tests exit 0; `--disable-freetype2` build 1344 tests exit 0 (1320 before T1; the 24 added are in
  hires_text_source_chain.h, hires_text_font_set.h and the dump suite, which is one test that returns at once without a `hires-dump` folder).
- `python3 -I tools/korean/test_agi_golden.py`: 18 tests OK, exit 0. Native `agi_golden.py check`: not run.
- DJGPP (sci, agi, scumm) rebuilt on 718605054c4 with `build-dos.sh`, exit 0, irqcheck included. scummvm.exe sci 7,943,632 B (base 7,933,094).
- QEMU smoke (own rig copy, Pentium, KQ1 Korean pack): the title menu draws Korean text.

### DOS text timing (QEMU `-icount shift=4,sleep=off`, KQ1 loading screen "text" phase; deterministic, not a 486)
| build | text phase |
|---|---|
| base c95649b761c | 1994, 1996, 1993 ms |
| 61a48c12f64 (first T1) | 2001, 2008 ms |
| 718605054c4 (one-source fast path) | 1991, 1993 ms |
The first T1 commit cost +5 to +12 ms over a 2-3 ms spread (+0.3 to +0.6 %): not noise. Cause (found by the reviewer): two extra `has()` passes per drawn
character, in `HiResSourceChain::drawCoverage` and `getAdvance` (source_chain.cpp:123, 164 of that commit). The one-source fast path removes them; the final build
is at the base value. The plan's "one extra has() pass" (3.1) was already an undercount (two per `drawChar`) and, with the fast path, is zero for a pure-SVF chain.

## Deviations from the plan (T1)
1. `isCoverage(ref)` is in task 4 but SCI and SCUMM `anyCoverageFace` still use `_faces->get()->getBpp()`; the plan moves them into the pick in T3b and a
   second file open now would cost more than it saves. AGI uses `isCoverage()`.
2. `HiResGlyphSource` gained `getFaceCount`, `getFaceBpp`, `getFaceStatus` (pure virtual after the review: no TrueType answer baked into the base class) and
   `getSvfRun()` (default nullptr); `SvfRunSource` is declared in `glyph_source.h`, not in `source_chain.cpp`, because the font set and the tests need it. Both
   classes are NonCopyable.
3. Invalid code points (surrogates, above U+10FFFF): the first T1 commit advanced the missing advance and drew nothing (old path: U+FFFD where a face has it, else 0).
   Fixed: `HiResFontSet::substitute()` maps them to U+FFFD where the chain has it, and a chain of one source is asked directly (restores the walker's handling); pinned by
   tests over one and over two sources. No engine reaches this (all decoders reject such values).
4. The engine changes could not be a commit of their own: the build breaks between the font-set change and the engine loops.
5. "DOS text-draw timing within noise" needs deterministic timing; QEMU without `-icount` means nothing; the figures above are from `-icount`, not a real 486.
6. The old P8 golden dump is not preserved; `hires_text_dump.h` replaces it (section above).
7. The PATCHES row for `source_chain.o` is in T1 (plan: T5 task 21).
8. Pillow's default layout engine is raqm; "advance = font equals mkfont round(getlength)" must say which advance (see section 2: the rounded linear advance, which
   differs from the hinted `horiAdvance` by 1 px on some Latin glyphs of GowunBatang).
9. TDD: the tests and the code of each T1 commit were committed together; the tests use the new types, so the only red state was a compile failure and was not run separately.

## T2: TtfLibrary, TtfFace, TtfSizedFace, TtfGlyphSource and the wiring (tasks 5-11)

### What was built
- `tools/korean/mk_test_ttf.py` makes `HRTEST.ttf/.otf/.ttc` (rectangles on a 1600 unit em; header `test/graphics/hires_ttf_fixture.h`, `--check` verifies it). The font has
  an em dash 2 em wide (so `max_advance` is not the cell width) and post format 3 (FreeType cannot make a Unicode charmap out of glyph names).
- `face_kind.{h,cpp}`, `ttf_ascent.{h,cpp}` (68-row table, `tools/korean/gen_ttf_ascent_table.py`), `ttfface.{h,cpp}` (the FreeType code under
  `#ifdef USE_FREETYPE2` with FreeType >= 2.9 by the headers, else the same classes as failing stubs), `ttf_glyph_source.{h,cpp}`.
- `HiResFaceCache::getTtf()/getTtfLibrary()`; `HiResFontSet::build()` keeps the plan's faces in order: consecutive SVF faces are one `SvfChain` run (a pure SVF chain is
  built as before), each TrueType face is one `TtfGlyphSource`.
- Tests: `hires_text_ttf.h` (38), `hires_text_ttf_wiring.h` (8), `hires_text_ttf_fonts.h` (3, needs `hires-test-fonts/` in the working directory: NanumGothic-Bold.ttf,
  GowunBatang-Bold.ttf, NotoSansKR-Bold.otf, BMJUA_ttf.ttf; a missing font warns and returns), `hires_text_ttf_ascent.h`, `hires_text_face_kind.h`.

### Measured / checked
- `chooseAscent` equals mkfont `0a7f037`'s `choose_ascent()` (Pillow 10.2.0, FreeType 2.13.2) on HRTEST ttf and otf (9 size/cell rows) and on NanumGothic-Bold 16/16 -> 14 and
  18/18 -> 16, GowunBatang-Bold 17/16 -> 16, 18/18 -> 16, 18/16 -> 16, NotoSansKR-Bold 16/16 -> 14, BM JUA 17/16 -> 13 and 16/16 -> 13. `tools/korean/dump_ttf_ascent.py` dumps them.
- The 95 ASCII advances of GowunBatang-Bold 17 px and every NG16P code point (NanumGothic-Bold 16 px) equal the linear advance rounded half to even. Replacing it by the hinted
  `advance.x` makes 70 assertions fail, so the tests do separate the two (`~/work/tmp/p10-impl-ttf/fonts-mutation.log`). Real fonts never hit an exact `.5`, so
  half-to-even against half-up is pinned only by the test font (6.5 -> 6, 7.5 -> 8, 8.5 -> 8) and by the pure rounding test.
- Text-level dump (`hires_text_dump.h`, `-O2` host build of 3fd01aac72f, the same 57 maps, roots and code points as T1, 660 s): 9361 lines, md5 706162fe9674796a24996ac003816680,
  `diff` against the base c95649b761c dump exit 0: byte-identical, hiresttf.map configurations included (their TrueType refs find no font file in the data folders, so no
  TrueType source was built there). Evidence: `~/work/tmp/p10-impl-t0/dump-evidence/new-t2-3fd01aac72f.txt`.
- ASan (`--enable-asan`, debug, host): the three TTF suites and the font-set suite 0 sanitizer lines; the whole runner OK with `ASAN_OPTIONS=allocator_may_return_null=1`
  (a pre-existing AGI test, `test_aFailedCreateLeavesNothingActive`, asks for 0x80ffffffef bytes on purpose and ASan aborts on it otherwise).
- Host `make test`: FreeType build and `--disable-freetype2` build both OK (the TTF suites skip or run as they should). DJGPP sci/agi/scumm link without FreeType
  (`USE_FREETYPE2` undefined): scummvm.exe sci 7,956,776 B (T1 7,943,632; base 7,933,094), agi 6,189,624 B, scumm 8,557,733 B.

### Deviations and ambiguities (T2)
1. TS_SKIP only throws with exceptions enabled: every skipping test has `return` after it (`NEEDS_FREETYPE()` in the TTF suite).
2. No Hangul box: the plan says both "the box of the string `한글AQg` laid out with pen advances, glyph 0 drawn for a missing character" (3.3, Metrics, second
   bullet) and "the Latin variant (`AQgjy`, capital top at the cell top) when the face maps none of PROBE_HANGUL" (third bullet). The first T2 code took the box of
   `AQgjy` but still called the rule with `latin=false`, which is neither reading (the review found it, measured 28 of 47 rows wrong on DejaVuSans). Now: the box of `AQgjy`
   by the outlines' control boxes in whole pixels with the baseline in it (Pillow's `getbbox()` of that string) **and** `latin=true` (`hiResChooseAscentFrom(..., !hasBox, ...)`),
   i.e. mkfont `--latin`: when the ink is taller than the cell the capital top goes to the cell top. The first reading (mkfont without `--latin`, the `한글AQg` string box with
   `.notdef` for 한 and 글) is not implemented. **Decision wanted from the owner / plan author**: keep the Latin variant (what the plan's 3.3 third bullet and 3.2's "Latin-only
   faces are baked with --latin" say), or port the string box. Pinned by `test_aFaceWithoutHangulUsesTheLatinRule` (18 rows at T2; the whole table of `test_everyRowIsMkfonts` later grew to 68 rows; dumped from mkfont `0a7f037`
   `choose_ascent(font, cell, latin=True)` on HRLATIN.ttf).
3. mkfont skips a character whose image equals `.notdef`'s; the engine skips glyph index 0 (`FT_Get_Char_Index() == 0`), as the plan says. A font that maps a real glyph that
   looks like its `.notdef` would differ; none of the faces measured does.
4. The ink of the probe characters is measured with the face's own load flags and render mode (hinting normal/light/none, no strikes), as the plan says "the same AA
   rasterisation the face draws with"; Pillow uses `FT_LOAD_DEFAULT` with strikes. Equal for `normal` on fonts without strikes (none of the eight measured has any).
5. The ascent is measured only when the font's line does not fit the cell (`ascent + descent > h`): otherwise `choose_ascent_from` returns the font's ascent without looking at
   any ink, so no glyph is rendered at creation. `getRenderCount()` stays 0 after `sizedFace()`.
6. "4..255 and not more than 1024" (3.3): implemented as pixel size 4..255 and cell height 1..1024.
7. The TrueType missing advance is 0 (the wiring passes no value); the plan does not say what a TrueType face's missing advance is. A one-source chain therefore advances 0 for
   a code point the face lacks, as an SVF face does.
8. `hiResTtfBuilt()` is `TtfLibrary::isBuilt()` for now (compile-time: USE_FREETYPE2 and FreeType >= 2.9 by the headers); T3b adds the override the plan names.
9. `ttfDraws` (CLUT8 refuses TrueType) is T3b, so in T2 a TrueType map would build a TrueType chain on an 8-bit target.
10. The extension rule of `build()` is applied to the file name of the ref (`ref.path.baseName()`), not to the `[fonts]` alias in `ref.name`. A mismatch is refused with
    `face NAME (KEY): the file is TrueType/OpenType but its name has no font extension` (or `... is an SVF face but its name has a font extension`). `get()` (the SVF path) now
    reads the first 4 bytes of every face it opens to refuse a TrueType file; this is one more 4-byte read per SVF face and no change in what loads.
11. The source contract of `glyph_source.h` now says what holds: any code point may be asked, a code point without a glyph advances the missing advance, with the one
    deliberate exception of SvfRunSource for a value that is not a Unicode scalar (0 where the run has no U+FFFD; byte-identity with base needs it). Pinned by the T1 tests.
12. The provisional sizing in `build()` (T3a replaces it): P0 is the chain's tallest SVF cell, else 16; a TrueType-only chain is `(size or 16) * multiplier` px; a chain with SVF faces
    is the tallest SVF cell times the SVF scale. Hinting is always `normal`. `[ttf]` keys, `ascent=` and `height=` are T3a.
13. TDD: the TTF suite (a769a4287d6) and the wiring suite (the commit before 70bb43e5e6e) were committed red, with their logs; the real-font tests (cda4d6904dc) passed at once,
    because the code existed, and are shown to bite by the mutation above.
14. Not done in T2 (belong to T3b): TTF refs in `probeBpp()`/`isCoverage()` (still 0 / false for a TrueType ref), surfacing `TtfLibrary::takeWarnings()` (a failed glyph's
    warning) to the engines, `[preload]` for TrueType faces.

### T2 review round (Opus and opencode: REVISE)
Commits: f4bcf9b645d (red tests), 25aa00ab294 (code), 29004d67dfc (HRPART rows).
- Fixed: the Latin ascent rule (above); a glyph whose outline box or bitmap is wider or taller than `4 px + 64` is a failed glyph, checked before FreeType allocates the
  bitmap (`renderRaw`); `getTtf()` refuses a file whose magic is not TrueType/OpenType (WOFF, Type 1, junk) with `not an SVF v3 face or a TrueType/OpenType font`
  (an SVF file keeps its own message).
- Mutation results (the T2 suites: `HiResTextTtfTestSuite`, `...TtfWiringTestSuite`, `...TtfFontsTestSuite`; "before" is the Opus run on 17df2a67801, "after" is mine on 29004d67dfc):

  | mutant | before | after |
  |---|---|---|
  | M7 probe does not skip glyph 0 (.notdef) | survives | caught (22 assertion lines) |
  | M8 Latin flag false for a face without Hangul | survives | caught (18) |
  | M9 no `FT_Activate_Size` in `renderRaw` | survives | caught (2) |
  | M10 no `FT_Activate_Size` in `loadAdvance` | survives | caught (3) |
  | M11 `pixelOf` floors instead of rounding half up | survives | **survives, equivalent** (see below) |
  | M17 CJK probe ink replaced by the Hangul box | survives | caught (12) |
  | M23 a cache hit does not `touch` (LRU becomes FIFO) | survives | caught (2) |
  | M24 `light` loads with `FT_LOAD_DEFAULT` | survives | caught (1) |
  | M26c bitmap size cap removed (both checks) | no test | caught (5) |
  | M26d only the pre-render outline-box check removed | no test | survives, not observable (see below) |
  | M27 unknown magic not refused | no test | caught (2) |
  M5, M6, M12-M16, M18-M22, M25 were killed before and are untouched.
- M11 is an equivalent mutant: FreeType returns `size->metrics.ascender` and `descender` already rounded to whole pixels (multiples of 64: `FT_PIX_CEIL`/`FT_PIX_ROUND` in
  `FT_Request_Metrics` and `tt_size_reset`), so `pixelOf` has nothing to round. Rows at 13 and 15 px (line 11.375 and 4.6875 px) were added all the same
  (`test_chosenAscentAtSizesWithAFractionalLine`); they pin FreeType's ceil/round against mkfont's numbers, not `pixelOf`.
- M26d: the pre-render check exists so that FreeType never allocates a hostile glyph's bitmap; the post-render check alone gives the same observable result for the 320 px
  test square, and a test cannot observe an allocation that did not happen. Not worth a test.
- Not tested, on purpose: a Hangul box whose CJK probe has no ink at all (the face maps some of 뷁꽃흙읾 but none of 한 글 A Q g): the engine takes the Latin box, mkfont would
  take the box of the string `한글AQg` (notdef boxes). No real font is like that; recorded in `chooseAscent`.
- Notes for the plan author: (a) the Latin-variant ambiguity above; (b) the plan's "4..255 and not more than 1024" (size and height as implemented); (c) a failed glyph
  advances 0, not the missing advance (3.2 "advances 0"), which `glyph_source.h` now says in the contract only for "no glyph"; (d) whether a TrueType face's missing advance is 0.
- T4 gate for the real-font tests (`test/graphics/hires_text_ttf_fonts.h`): they read `hires-test-fonts/` in the working directory (NanumGothic-Bold.ttf, GowunBatang-Bold.ttf,
  NotoSansKR-Bold.otf, BMJUA_ttf.ttf). A test that cannot run prints one line `GOLDEN-SKIPPED: <test>: <why>`. The gate on a FreeType host:
  `./test/runner > log 2>&1; rc=$?; test $rc = 0 && ! grep -q GOLDEN-SKIPPED log` (a skipped golden fails the gate); or `touch hires-test-fonts-required` in the working
  directory before the run: then a missing font or FreeType fails the test itself. On a host without FreeType the three `GOLDEN-SKIPPED: ...: no FreeType` lines are the
  expected output. With the fonts present all three tests ran here: 8 ascent rows, every NG16P code point (more than 150 compared, 0 differing) and the 95 ASCII advances
  of GowunBatang-Bold 17 px, with no `GOLDEN-SKIPPED` line (and none in the whole-runner log).
- After the review fixes: dump on the `-O2` host build of 29004d67dfc (the code of daca5e6350c; the later commit only changes this file): 9361 lines, md5 706162fe9674796a24996ac003816680, `diff` against base
  c95649b761c exit 0 (`~/work/tmp/p10-impl-t0/dump-evidence/new-t2r-29004d67dfc.txt`). Host runner exit 0 on the FreeType build (0 `GOLDEN-SKIPPED`) and on `--disable-freetype2`
  (3 expected `GOLDEN-SKIPPED ... no FreeType`); ASan on the TTF, wiring, font-set and real-font suites 0 sanitizer lines; AGI golden 18 OK; DJGPP sci 7,957,288 B, agi 6,189,624 B,
  scumm 8,557,733 B, all linked without FreeType.

## T3a (map): `[ttf]`, keying, the size rule, failed-glyph advance

Commits on `ko-2026.4-ttf-impl` after 3ddb0382d19 (red test commits first, each shown failing before the fix):
4afa46ee925 (types + parser/keying tests, red), d1ab3d09ae8 (parser, `variant` in `key()`, `sameChain`, `getTtf` index), 724df24787d (failed-glyph test, red),
51131bce991 (failed glyph advances `_missing`), 9b2908a4e72 (size rule tests A-L, red), 870103aa4b6 (size rule + guard), dbcf0b79b07 and daabd547ece (tests for
surviving mutants), bac2554f7e5 (answered advance survives a render failure, red), 32d35683afa (rev 7 refinement: advance cache before the failed set).
Red logs: `~/work/tmp/p10-impl-ttf/t3a/red-*.log`.

### Decisions where the plan is silent (listed, not silently fixed)
1. Parser messages (tested exactly): `'ko.px' value '3' is not 4..255` (same for `height`; `ascent` 1..255, `index` 0..65535), `hinting 'x' is not normal, light or none`,
   `[ttf] names 'x', which [fonts] does not`, `[ttf] names 'x', which is not a TrueType or OpenType face` (an SVF-named face: warned and ignored; the plan says nothing),
   `unknown key 'ko.size'`, `'ko.instance': variable fonts are not supported yet` (T7 keys, also `wght wdth opsz slnt ital axis.*`),
   `'ko.ascent' 20 is above the cell height 16; clamped` (reported at the line of the `ascent` key; only when `px` or `height` is set at parse time, otherwise `a` is clamped to `h` by `sizedFace`).
2. `variant` is the decimal collection index and only for index > 0 (`data:x.ttc#1`); `index=0` is the same face as no option.
3. Step 6 "step 5 repeats": I take `P` down by 1 and recompute `h = round(h0 P/P0)`, `a = round(a0 P/P0)` (ratio P/P0, not the chain factor). The guard runs only with `cell=glyph`
   and `fitLine > 0` (the plan's wording is "if fitLine > 0"; cell=game never fits, so a guard there would shrink faces the SVF path leaves alone). The note text:
   `font N: face NAME is P px, K below its rounded size, to fit the engine's L px cell`, plus `; it still overruns` after 8 steps.
4. TrueType box for the fit = `(a, h, maxCellWidth)` of the sized face at P0/h0/a0 (a = chosen ascent when unset). This opens one extra sized face per TTF (cached).
5. (Corrected after the review, see "T3a review round" below: the HEIGHT/LINE part of the guard cannot trigger under `align=game`/`font`, the WIDTH part can.) The guard under `align=game`/`font` cannot trigger on the height with this fixture or by argument: `fitFactor` already fits the whole line with ceiling rounding, and the final `h = round(h0 r)` is never above that
   ceiling; a scan of px 8..20, fit 8..30, size 8..40, fitWidth 8..40 found no case. Tested as "takes no step" (test_guardUnderAlignGameTakesNoStep). Only `align=cell` (ascent rule) triggers it:
   px=8, size=13, fit=11 -> 12 px (1 step); size=21, fit=18 -> 19 px (2 steps). The 8-step cap and the "still overruns" note are not reachable with HRTEST (max 2 steps seen).
6. Worked case K/L in a mixed chain (`ko,ngotb16`, align=game) gives 15/16, not 1/1: the TTF ascent 15 over the SVF ascent 14 makes the 1/1 line 17 rows (test_mixedChainFitsTogether). Not a plan error; case K/L are TTF only.
7. A `[ttf]` option of a name used by an inline face is impossible (names are `[A-Za-z0-9_-]`), as planned; inline faces untouched (test).
8. Task 11b as refined: `isFailed(cp)` is pure; the source uses `advanceFailed(cp)` = failed and no advance answered, so a glyph measured before it failed at render keeps its advance.

### Mutants (T3a logic; "caught by" = the suite that failed). M1-M31 first run, M32-M36 later; the three survivors were closed or are equivalent
| # | Mutant | Result |
|---|---|---|
| M01 | round half up -> floor | caught (sizing) |
| M02 | T ignores h0 | caught (sizing, wiring: crash) |
| M03 | default own size 16 -> 18 | caught (sizing, wiring) |
| M04 | no exact TTF-only branch | caught (sizing, wiring) |
| M05 | multiplier m = 1 | caught (sizing, wiring) |
| M06 | fit not gated on cell=glyph | caught (sizing) |
| M07 | no guard | caught (sizing) |
| M08 | guard cap 8 -> 1 | caught (sizing) |
| M09 | guard keeps r instead of P/P0 | caught (sizing) |
| M10 | `hinting=` option dropped | survived, then caught by test_hintingOptionSelectsTheSizedFace |
| M11 | guard ignores align | caught (sizing) |
| M12 | explicit ascent clamp to 1024 | survives: equivalent, `sizedFace` clamps the ascent to the height itself |
| M13 | TTF box width 0 in the fit | survived (the guard rescued 24 -> 16 in 8 steps), then caught with size 28 |
| M14-M16 | `px`/`ascent`/`height` options dropped | caught (sizing) |
| M17 | chainFactor failure keeps no m/1 | caught (sizing, wiring) |
| M18 | SVF run scale skipped | caught (sizing) |
| M19 | sized face ignores hinting | survived, then caught (hinting test) |
| M20 | TTF boxes not in the fit | caught (sizing) |
| M21 | `variant` not in `key()` | caught (font_map, id_plan, sizing) |
| M22 | `sameChain` without names | caught (id_plan) |
| M23 | parser ascent clamp off by one | survived, then caught (boundary test 17 > 16) |
| M24 | `px` lower bound 3 | caught (font_map) |
| M25, M26 | index / variant not set on the face | caught |
| M27 | `ttf` an unknown section | caught |
| M28 | source ignores failed glyph | caught (ttf) |
| M29 | `getTtf` opens index 0 | caught (sizing) |
| M30 | T7 keys not reserved | caught (font_map) |
| M31 | non-font face name not checked | caught (font_map) |
| M32 | guard box width 0 | survives: at the final P the width is P (<= the ceiling the fit used); unreachable with HRTEST |
| M33 | failed set before advance cache | caught (ttf) |
| M34 | `advanceFailed` ignores answered advance | caught (ttf) |
| M35 | source uses `isFailed` | caught (ttf) |
| M36 | load failure not remembered | caught (ttf) |
Logs: `~/work/tmp/p10-impl-ttf/t3a/mutants*.log`.

### Gates (HEAD 32d35683afa)
- Host runner, FreeType build: exit 0, 0 `GOLDEN-SKIPPED`; `--disable-freetype2` build: exit 0, 3 expected `GOLDEN-SKIPPED ... no FreeType`.
- ASan (debug host, `allocator_may_return_null=1`): sizing, TTF, wiring, font-map, id-plan, font-set suites exit 0, 0 sanitizer lines.
- AGI golden `python3 -I tools/korean/test_agi_golden.py`: 18 OK. mapcheck over the 57 maps of the dump set (incl. LB1, Camelot, LB2 `hiresttf.map`): 0 warnings, 0 load failures.
- DJGPP (no FreeType) sci 7,967,097 B, agi 6,203,148 B, scumm 8,568,054 B: exit 0, irqcheck passed.
- Text-level dump on the `-O2` host build of 32d35683afa (same 57 maps, roots, code points): md5 706162fe9674796a24996ac003816680, `diff` against base c95649b761c exit 0: byte-identical
  (`~/work/tmp/p10-impl-dump/run-t3a/hires-dump/out.txt`).

### T3a review round (Opus REVISE: tests only; opencode GO)
Opus checked the code against an independent Python model on 7,652,664 cases with 0 differences; the revise was for tests that let reachable mutants through.
Commits: 7217f2ab644 (HRWIDE.ttf fixture + the new tests; M3/M4 tests red), then the code commit for M3/M4 and this section.
Red log: `~/work/tmp/p10-impl-ttf/t3a/red-review.log` (only the two tests for the new behaviour fail; the others test existing behaviour and are proven by mutants).
- Fixture: `HRWIDE.ttf` (`mk_test_ttf.py` variant 4: 가 advances 1760 units = 1.1 em; the other fixtures are byte-unchanged, `--check` matches, two runs identical).
- Tests added (sizing suite, 32 tests now): X04 (`ko.height=24` on `ko,ngotb16`, size 18: TTF 12/18, SVF 3/4), X09 (px 16 ascent 10 size 24 fitLine 16 align=cell: P 24, a 15, no note),
  X07 (size 255, m=2: 255/510), X06 (`ko.px=4`, size 8 on `ko,ngotb16`: P 4, h 2), X22 (ascent 1 at size 4: a 1), X15 (guard notes compared with `==`),
  the width guard (HRWIDE `wd.px=10`, size 20, fitWidth 16: P 15 -> 14, width 15, under align=cell AND align=game), M1 pinned as a known limitation, M4.
- M3 (judged, small fix): a `[ttf]` name that the base `[fonts]` has as a font file is no warning when a target section makes it SVF; it still warns when it is an SVF face in the base too.
  The options of such a name are not stored (the SVF face is untouched).
- M4 (judged, small fix): at build time, an explicit ascent above the cell height (when parse time could not know it) gives the warning
  `font N: face NAME: ascent A is above the cell height H; clamped`, once per set of warnings. The build messages now use the chain's name for the face (the review's nit 6c).
- M1 (plan gap, no code change): under `align=game`/`font` the guard checks the TrueType face's own box, so a MIXED chain can end 1 px taller than the cell. Example: `ko.px=13 ko.height=17`,
  `face=ko,ngotb16`, `cell=glyph`, `align=game`, fitLine 16: the fit takes 7/8; the SVF face is ascent 12 over a 14 row cell, the TrueType face P 11, h 15, a 10 (5 below):
  the chain is 12 + 5 = 17 > 16. Known limitation; pinned by `test_knownLimitationMixedChainLineUnderAlignGame` (change that test if step 6 ever checks the chain box).
  Never under `align=cell` (the ascent is a max). Opus found it in 0.7 % of its mixed fit cases; no shipped map has a mixed TrueType chain in SCUMM or AGI.
- Item 5 above is corrected: the guard CANNOT trigger on the height/line under align=game/font, but it CAN on the width (a face whose 가 advance is above 1 em): see the width-guard test; M32 and X17 are not equivalent in general.
- Not closed, with the reason: X02 (guard cap 8 -> 7) and X08 (floor `P <= 4` -> `P <= 5`) are unobservable: no reachable input needs more than 2 steps (grid of 7.65 M cases, my scans), and the floor needs a fit below 5 px.
  The `; it still overruns` suffix is only tested for its absence (exact notes); producing it needs 9+ steps. M12 (ascent clamp upper bound) stays equivalent (`sizedFace` clips to the height).
  M5 (sized faces are never freed) and nits 6a/6b are left for T4's RSS measurement; DOS is unaffected (no FreeType, `build()` skips TrueType refs before `getTtf`).

| Mutant | Before | After |
|---|---|---|
| X04 T ignores h0 when SVF faces are present | survived | caught (sizing) |
| X09 fit box ignores the explicit ascent | survived | caught (sizing) |
| X07 h clamp 1024 -> 255 | survived | caught (sizing) |
| X15 "still overruns" suffix inverted | survived | caught (exact notes) |
| X06 P floor 4 -> 1 | survived | caught (sizing) |
| X22 a floor 1 -> 0 | survived | caught (sizing) |
| X17 own box width = P0 | survived (fixture) | caught (HRWIDE) |
| M32 guard box width 0 | survived (fixture) | caught (HRWIDE, both aligns) |
| M3 always warn on a name made SVF | new | caught (font_map) |
| M4 no build-time ascent warning | new | caught (sizing) |
| X02, X08 guard cap / floor | survived | unobservable, left |
- Review round gates (code of the M3/M4 commit): host runner FreeType rc=0 (0 GOLDEN-SKIPPED), `--disable-freetype2` rc=0 (3 expected); ASan on sizing, font-map, ttf, wiring, id-plan 0 sanitizer lines;
  `-O2` dump md5 706162fe9674796a24996ac003816680, diff against base c95649b761c exit 0; AGI golden 18 OK; mapcheck 57 maps 0 warnings; `mk_test_ttf.py --check` matches;
  DJGPP sci 7,968,818 B, agi 6,204,357 B, scumm 8,569,775 B, rc=0.

## T3b: TrueType in the pick, the engines' re-pick

Commits (ko-2026.4-ttf-impl, after 26988f65cbc): options 86ca0e186be/8d1b033ea9a, pick 8c453c73454/60c41b28692, SCI d070e5babe9/cdbdbf1ac4b,
SCUMM b08c4e8a78b/ae60ae46c9a, AGI 1eb687b98d7/40128b21c44; each pair is tests (red) then implementation.

Decisions:
- `hiResTtfDraws(target, blend, textLayer)` = built && target != clut8 && blend != off && !textLayer; `hiResForceNoTtf()` can only force false.
- The pick resolves target and blend on the untargeted map, reloads with the target's sections, then checks every font value has a usable
  face; a TrueType-only value is refused with a "which this screen cannot draw (...)" note. AGI's query target (clut8) skips the probe.
- `build()` still drops TrueType faces with a note when `params.ttfDraws` is false (safety net; covers chains with a 1 bpp alternative).
- `setScreenFormat` re-picks with `options.target = got`, `offered = 1u << got`; if nothing is found the old map stays with a note.

Accepted by the coordinator (T3b review): the refusal-note wording, the re-pick (`options.target = got`, `offered = 1u << got`), keeping the old
map with a note when the re-pick finds none, the target note pushed for accepted maps only, and AGI never probing coverage (a TTF-only chain
falls back to the default map; a chain with a 1 bpp alternative builds without the TTF face: "AGI needs no TTF").

T3b part 2 (tasks 17, 18, `[preload]`, pick dump, review follow-ups):
- Archive lookup (`hires_files`): font extensions only, only when `hiResTtfBuilt()`, `fonts.dat` and `fonts-cjk.dat` opened lazily and
  independently (roots first, then SearchMan), path `archive:<archive>/<member>`, deleted in `~HiResDiskFiles`. `test/module.mk` links
  `libcompression.a` after the engine libraries (the graphics library now needs `makeZipArchive`). Tests: `hires_text_archive_files.h` with
  a tiny stored-zip fixture written to `test/hrfiles-*/`; guarded by `USE_ZLIB`.
- `hires_text_ttf_hinting = auto|normal|light|none` (auto = normal): option, defaults key, logged key, `HiResBuildParams::hinting`
  (a face's `[ttf] hinting=` still wins), the three engines pass `_options.ttfHinting`. Per sized face one log line
  (`Hi-res text: face ko = X.ttf #0 16 px (normal hinting, ascent 15, height 16, FreeType 2.13.2)`, also `debug()`), kept in the library for
  `takeLogLines()` (tests); `TtfFace::setFileName()` is set by the cache.
- `[preload]` of a TrueType face: ignored, one set note `font N: [preload] of face NAME is ignored: TrueType faces are not preloaded`.
- TTF library warnings (a glyph that failed) arise while text is measured or drawn, i.e. after any build, so draining them only in `build()`
  never surfaced them. New `HiResFaceCache::reportTtfWarnings()` (warning() per line, counted by `getTtfWarningsReported()`) is called by
  SCI/SCUMM `getFontSet()` and by AGI `glyph()`; the build-time drain stays. Tested through SCI (the report arrives at the next call).
- No-FreeType tests print `TEST-SKIPPED-NOFT` (TS_WARN, with file:line) instead of returning silently; the T4 gate can grep for it.
- Pick dump (scratch, not committed: `~/work/tmp/p10-impl-pickdump/hires_text_zpick_dump.h`): 24 game folders + 57 explicit maps x sci/scumm/agi x
  clut8/rgb565 x `hires_text_font` auto/ttf = 972 lines, base c95649b761c vs new. Only TrueType configurations differ (LB1, Camelot, LB2).
  Result files in `~/work/tmp/p10-impl-ttf/t3b/pick-base.txt`, `pick-new.txt`, `pickdiff.txt`.

New ambiguities (T3b part 2):
- 3.5 checks every font value of the **targeted** map, so a face that is missing only in a `[font.N:clut8]` section (LSL1EGA/VGA `ghan,san`
  when the `data` root lacks `SANGAM16.SVF`) now refuses the whole map and the engine map is used; base checked the untargeted map and
  accepted it. With the shipped data folder in the roots nothing differs.
- 3.5 says "nothing is preloaded" and a debug note; I put the note in the set's notes (visible in the log like the other build notes).
- The archive path prefix and `TtfFace::getFileName()` are internal; `hires-map-v3.md` and `defaults.ini` were not edited (plan: documented later).
- Mutant A5 (an archive that is missing is probed again on every miss) cannot be seen from the outputs; left as is.

Mutants, round 1 (T3b pick/options/engines; first run 14 of 17 caught): D1 draws ignores clut8, D2 ignores blend off, D3 ignores text layer, D4 ignores
`built`, D5 override ignored, P1 context textLayer ignored, P2 query target ignored, P3 blend not from the untargeted map, P4 no coverage probe,
P5 availability always allows TTF, B1 probeBpp rule, B2 build() safety net, E1 AGI ttfDraws, E3 SCUMM context textLayer: all caught. E2 (SCI
params.ttfDraws) and E4 (SCUMM params textLayer) survived until the chain-with-alternative tests; caught after. E5 (AGI takeTtfWarnings at build)
survives: the library's warnings arise while text is drawn, not at build; they are now reported from `getFontSet()`/`glyph()` (above).
Mutants, round 2 (`~/work/tmp/p10-impl-ttf/t3b/mutants3.log`): A1-A4, A6 archive lookup, H1-H5 hinting, L1-L2 log line, R1 preload note, R2-R3
warning report: all caught; A5 (archive not negatively cached) survives, unobservable.

### T3b review follow-ups

Text-level dump (-O2 host build, 9361 lines, the 57 maps x sci/scumm/agi x clut8/rgb565): md5 f7d0844e220eb233b3a7b1f8166cb18b after T3b. Against base
c95649b761c exactly the 360 `hiresttf.map` lines (LB1, Camelot, LB2) change from NOBUILD to built (270 built, 90 still NOBUILD), because the `cjk`
face now resolves from `fonts-cjk.dat` in `dists/engine-data` (3.6, O-7); the TOTAL line goes from built=8910 nobuild=450 to built=9270 nobuild=90. Every other
line is identical: the md5 of the dump without the `hiresttf.map` and TOTAL lines is 23500b1a347f112e3c10c3c9a622b91e on both sides. The earlier
`t3b/dump-md5.txt` (706162fe...) is STALE: that dump ran from a binary built before `hires_files.o` was rebuilt, so it did not yet see the archive lookup.
The T4 reference for the TTF-aware tree is f7d0844e...; the base file stays `p10-impl-t0/dump-evidence/base-c95649b761c.txt`.

DJGPP sizes (final T3b code, `build-dos.sh`, no FreeType): sci 7,977,680 B, agi 6,211,111 B, scumm 8,577,453 B, all exit 0.

Skip markers on the no-FreeType host build: `TEST-SKIPPED-NOFT` appears in 17 places of the tests (one is a helper called by 4 archive tests) and prints 20 lines
in the run; `GOLDEN-SKIPPED` prints 3 lines (the real-font goldens). The FreeType build prints neither.

Review fixes: the dead `what`/`notes` parameters of `tryCandidate` are gone and the `pickHiResMap` comment describes the T3b pick; a re-pick that finds no map
now also calls `warning()` and a test shows nothing TrueType is built for the CLUT8 screen (SCI, SCUMM); SCI resolves `_textScale` from the new map after a
re-pick (it kept the old map's scale: a real defect, test added); the archive tests remove their `test/hrfiles-*` folders; the TTF log-line store is off unless
`setKeepLogLines(true)` (tests).

Known, older than T3b (Opus M2): a targeted map whose `[font]` and ids carry no face for the target (for example only `[font:rgb] face=ko`) passes the
availability check vacuously, so on CLUT8 SCI and SCUMM get null sets and AGI's setup fails. Base checked vacuously in the same way. Not changed here.

## T4 (first part): goldens, 3.9 direct blend, memory

- T3b dump: `f7d0844e220eb233b3a7b1f8166cb18b`. Only the 360 `hiresttf.map` lines go from NOBUILD to built (fonts-cjk.dat now
  resolves; TOTAL built 8910 -> 9270, nobuild 450 -> 90); without those lines both sides hash to `23500b1a347f112e3c10c3c9a622b91e`.
  The earlier `dump-md5.txt` value 706162fe is stale (built before hires_files.o was rebuilt). Markers: 14 TEST-SKIPPED-NOFT
  sites + 3 GOLDEN-SKIPPED = 17 lines in a no-FreeType run. Opus M2 (vacuous availability for a map whose only faces are
  target-section faces) is known and left as is.
- Goldens (`test/graphics/hires_text_ttf_golden.h`), run with `hires-test-fonts/` and the `hires-test-fonts-required` marker: no
  GOLDEN-SKIPPED. NG16P8: 17 compared, 17 exact. NG16P via quantize2: 190 compared, 178 exact-asserted, 11 equal inside the cell
  (cut by the cell), 1 moved. Without the marker in a no-FreeType build the suite prints GOLDEN-SKIPPED; with the marker it fails
  (intended).
- 3.9: `compositeRect` composes rows of 8-bit coverage (`TextPlane::hasFineCoverage()`) with `blendPixel()` directly; planes of 2 bpp
  coverage keep the table, MMX (DOS) untouched. Measured (rgb565, 1920x20 px of NanumGothic-Bold coverage, 600 ms loops,
  `compositeRect`): 29.3 -> 6.3 ns/px; 2 bpp plane 2.7 ns/px unchanged. `composeSpan` alone: table 28.8, direct 4.8 (8-bit); table
  1.6, direct 3.5 (2 bpp). Output bit-identical (test over rgb565/rgb555/rgb444 and both plane kinds); mutants (hasFineCoverage
  always true; direct path as kThreshold) killed.
- Memory (isolated runs, `heavy`, VmRSS from the first measurement, scratch suite not committed): LB1 and Camelot: 5-6 font sets
  built in 7 ms, +3.6 MB after build, +4.3 MB after drawing every glyph of the map (raster cache 1.4 MB no-fit, 0.6 MB fit), VmHWM
  14.9 MB. LB2 (one map using NotoSansKR-Bold from fonts-cjk.dat): +8.3 MB after build, +8.6 MB after drawing, VmHWM 22.3 MB,
  22 ms build. Reading that archive member alone (2,334,176 bytes) costs +4.8 MB RSS while the buffer is alive (inflate stream plus
  the copy), so LB2 sits just above the plan's "about 8 MB": the archive member dominates, FreeType face and sized faces the rest.
  Sized faces are never freed (2 for no-fit, 1-2 for fit).
- Not done in this pass: native runs and screenshots (T4 item 20).

### T4 follow-ups (coordinator answers) and native runs (8.3)

- noft `EncodingTestSuite` (test_korean, test_chinese, test_japanese): fails the same way on the base c95649b761c built noft in a
  scratch tree (`~/work/tmp/p10-impl-build/base-noft`, same configure flags): pre-existing, not from P10 (no change under `common/`).
- LB2 +8.3-8.6 MB accepted (plan wording to follow: measured 8.3-8.6 MB, dominated by the 2.33 MB fonts-cjk.dat member, 4.8 MB RSS
  while it is alive). Idea only, nothing done: the member is held twice while it is read (stream buffer plus the array handed to
  FreeType); reading it straight into the final array would save about one copy (2.3 MB).
- Native runs on Linux/Xvfb (surfacesdl; opengl for rgb888, which surfacesdl does not offer: `render target rgb888 is not offered
  by this backend; using rgb565` is the pass-over note), game data local only; gallery `ko-screenshots/p10-ttf-*` with captions.
  LB1: hires_text_font=ttf at rgb565/rgb555/rgb888 draws NanumGothic/GowunBatang (log: `face ko = NanumGothic-Bold.ttf #0 16 px
  (normal hinting, ascent 14 ... FreeType 2.13.2)`), text complete, no clipping, baseline equal to SVF; Latin punctuation looser than
  SVF and one line wraps one word earlier (wider advances). CLUT8 and `hires_text_blend=off`: note `face ko is TrueType, which this
  screen cannot draw`, HIRESVF draws, frames equal the svf runs except the mouse cursor. Default (auto) = SVF, unchanged. Without
  the ttf-ko1 pack: `face ko ... not found` warnings, Noto Sans KR from fonts-cjk.dat draws; without it too: `face ko is missing`,
  HIRESTTF passed over, HIRESVF draws. No-FreeType native build with ttf: note `this build has no FreeType`, frames equal svf.
  Scratch map with a TTF+SVF chain loads without warning. Loom (SCUMM, its shipped v3 HIRESTTF.MAP) draws AA TTF text; Hangul spacing
  is wider than the SVF face.
- FINDING (shipped Camelot HIRESTTF.MAP, not engine code): the game draws each intro line twice at the same position, colour 0 then
  colour 15 through font 104; HIRESVF maps font 104 to the outline face GBATB17O.SVF (a hollow outline), HIRESTTF.MAP maps it to the
  plain `batang` face, so the white pass covers the black text and the intro text is nearly invisible on the light sky. Needs a map
  decision (draw 104 as an outline, or leave 104 off the TTF map so `auto`/svf draws it); P10 has no outline feature.
- Not reachable natively: the forced RGB -> CLUT8 screen change (no game here changes format) and the no-map warning; both are covered by
  the SCI/SCUMM tests of T3b.

### T4 review follow-ups (Opus REVISE: S1, S2, M1, M2, M4, M3)

- Correction to the first T4 notes: the noft `EncodingTestSuite` failures depend on the working directory of the run (a directory
  that is not the build dir); from the build dir both host runners (ft, noft) exit 0, and the base noft shows the same cwd artefact.
  The 3.9 bit-identity note above was wrong (the test never took the table path); the test is rewritten (S2).
- S1: the direct blend reached no game (SCI composes in `UpscaledGfxDriver::compositeText`, which always built a table). Now one
  routine, `TextCompose::composeRows(plane, rect, dst, pitch, originX, originY, fmt, palette, mode)`, decides (`blendsDirectly()`:
  2-byte kBlend, 8-bit coverage, no MMX) and is called by `compositeRect()` and by the SCI driver; SCUMM already blended with
  `blendPixel()`, AGI keeps its own `convertSpan` table (left out by the plan). Driver path, rgb565, 1920x20 px of NanumGothic-Bold
  coverage (tool: `test/graphics/hires_text_measure.h`): old driver loop (table) 34.2 ns/px -> composeRows 6.5 ns/px; a 2 bpp plane
  2.45 (old) vs 2.71 ns/px (new, same table path; the difference is measurement noise plus the clip). A non-MMX DOS machine (486)
  with an 8 bpp face now also blends directly: about 3 divides a pixel against about 128 for every table refill, so it is probably
  no slower, but this is NOT measured on real hardware. The MMX paths are untouched (`!useMMX()`).
- S2: `test_composeRowsEqualsAnIndependentReference` compares every pixel of `composeRows` with a per-channel formula written in the
  test (not `blendPixel`), on rgb565, rgb555, argb4444, xrgb8888 and argb8888, packed planes (only 0/85/170/255, asserted packed)
  and fine planes (asserted fine), coverage 0 and 255 between partial values, kBlend and kThreshold, a rectangle clipped to the
  plane, a row past the 256 px chunk, a varied 251-colour palette, pixels outside the rectangle untouched. Mutants (suite fails
  = killed): blendPixel +128 rounding killed; blendPixel `254 - cov` killed; direct path as kThreshold killed; `blendsDirectly`
  ignoring packed killed; table-path solid 255 wrong killed; Blend16 green `254 - cov` killed. Survivors, all equivalent: `+128`
  rounding in `Blend16::fill` and `254 - cov` / `cov + 1` on its red and blue channels. The table path only ever sees 0/85/170/255
  in this test, and for those coverages `(num + 127) / 255` equals `(num + 128) / 255`, and a 5-bit channel cannot cross a rounding
  step; the 8-bit path (where rounding differs) is the direct one, covered by the first mutants. Opus' 10e9-pixel brute force
  covers the table path with all coverages.
- M1: the goldens assert on FreeType 2.13.x: 0 differences in the exact, cut and moved classes, `exactAsserted >= 178` (17 for NG16P8)
  and the moved set `{U+005C}`; other versions only report. The FreeType version is printed (2.13.2 here). Mutants: the quantize2
  rounding on the TrueType side (exact class fails), the cut compare (cut class fails).
- M2: LB2 memory re-measured with the raster cache filled to its 4 MB budget (every Hangul syllable and CJK ideograph drawn in all
  sets; tool `hires_text_measure.h`, run files in `~/work/tmp/p10-impl-ttf/t4/measure/`): +8.2 MB after build, +8.4 MB after drawing
  the map's glyphs (cache 0.6 MB), and **+13.4 MB with the cache full** (VmHWM 23.8 MB from 10.4 MB start, same for the fit box: 24.3
  from 10.9). The plan's budget statement becomes "about 13 MB at the peak for LB2 (fonts-cjk.dat NotoSansKR member read twice
  4.8 MB, FreeType face and sized faces, full 4 MB raster cache)", not 8. This is a component measurement (test runner under a null
  OSystem), not the game process.
- M4: (1) ChainPJ glyphs (the 9 both faces have) as NG16P and as TrueType at rgb565, rgb555 and rgb888: all 9 differ by intensity
  only ("levels": the 8-bit AA against the 2 bpp one), 0 shift, 0 width, 0 stray dot, 0 topology; differing screen pixels 361
  (rgb565), 347 (rgb555), 389 (rgb888); a screen pixel never differs where the coverage does not (asserted). (2) `cell=glyph`
  ghost check: `test_ttfOverhangLeavesNoGhostPixelsAfterTheBoxIsCleared`: the test font's 'J' reaches 2 hi-res px left of its pen;
  the ink stays inside the text rect plus one low-res pixel of border and clearing that rect leaves the plane empty; clearing the
  bare text rect leaves ink (mutant killed). (3) NEODG16A: scratch map `face=ht,neodg16a` (HRTEST.ttf, which has only 4 syllables,
  then NEODG16A.SVF): the LB1 message boxes draw in NEODG16A's pixel Hangul (gallery `p10-ttf-lb1-scratch2-*`), so the third source
  of a TTF+SVF chain draws. (4) Resolved-settings and screen lines (`Hi-res text: hires_text_font=... (game section [lb1])`,
  `render target ...`, `screen format ...`) are in every native log (26 runs, `~/work/tmp/p10-impl-native/run-*/run.log`),
  per-face lines in the TrueType ones. (5) DJGPP sizes after 3.9 (b7363c154da): sci 7,977,748, agi 6,211,178, scumm 8,577,520;
  after S1 (composeRows, SCI driver): sci 7,978,700 (+952), agi 6,211,431 (+253), scumm 8,577,773 (+253).
- O-2 (`light` hinting for serif faces) stays open for the owner; it waits for the owner's view of the gallery.
- M3 (Camelot, harness repo branch `camelot-ttf-outline`): see the harness commits; summary: the shipped HIRESTTF.MAP mapped the outline
  font 104 to the plain face and the white pass hid the black one. A TrueType 103 with the SVF outline 104 does not frame either:
  the game lays the two fonts out separately, the TrueType advances differ from the outline's, so the rim drifts off the text
  after a few characters (gallery `p10-ttf-cam2-ttf-sizebug-intro-4`). An inherited bare `size=16` also scaled the 20 px outline
  (`size=0` in a section does not override an inherited size). Chosen: the pair (103 body, 104 outline) stays on the SVF faces
  in the TrueType map, no `size=` on the bare section or the pair, ids 0, 1, 4 are TrueType (`gowun.ascent=15`, size 17 for 1 and
  4). The intro then reads as in SVF (white text, black rim, same lines).
  LB1 and LB2 (list only): their SVF maps have no outline (`O.SVF`) faces and no paired ids; LB1's HIRESVF uses per-id decorative
  faces (marus24a, munjo, nsqrr36a/nsqrb36a at 36 px, dkbhg40) that HIRESTTF.MAP replaces with batang at size 18 for ids 1, 4, 8,
  40, 41; a colour 0 / colour 15 double draw was not checked at run time for them.

## T5: docs, port checks, O-2 facts, whole-branch check

### What was done here, what is left

- Docs: `docs/korean/hires-map-v3.md` (header, sections 2, 3 `[fonts]`/`[font] size`/new `[ttf]`, 4 `hires_text_font` and `hires_text_ttf_hinting` rows and the
  per-candidate pick, 5 the TrueType kind and the `fonts.dat`/`fonts-cjk.dat` lookup, finding 4 rewritten, the section 8 row), the new design note
  `docs/korean/ttf.md`, `docs/korean/DESIGN.md` (5.2 status, the order sentence at the top, the key table), `docs/korean/PATCHES.md` (two rows),
  `dists/engine-data/hires_text/defaults.ini` (comment only). The user-facing description of the `hires_text_*` options is `hires-map-v3.md` section 4 plus the
  DESIGN key table; `backends/platform/dos/README.md` is DOS-only and DOS has no TrueType, so it is unchanged (plan section 5: not changed).
- Every new statement in `hires-map-v3.md` names the function and the test that pins it. Statements that no test can hold (FreeType flags, the 4 MB budget,
  streaming of TrueType files) cite the code line instead: `ttfface.cpp` `loadFlags`/`renderMode`, `TtfLibrary::kDefaultBudget`, `openFace(..., whole, ...)`.
- Decisions taken where the instruction and the plan differ (listed for the coordinator):
  1. `defaults.ini`: plan rev 9 says the key comment waits for the owner's all-at-once font change (O-8); the T5 instruction says to update it with the O-8 note. Done as
     a comment-only change (key list, a paragraph "nothing in this file turns TrueType on", one commented example row for `[windows] hires_text_font = ttf`). No row is
     active; `test_shippedFileIsTheBuiltinTable` still holds. Revert the example row if the owner prefers to wait.
  2. `PATCHES.md`: the plan says one row; the branch changes three upstream files, so there are three rows: `graphics/module.mk` (T1/T2), plus new `test/module.mk`
     (`TEST_LIBS += common/compression/libcompression.a common/libcommon.a`; the plan said "unchanged (glob)", which was true for the glob only) and
     `engines/sci/graphics/drivers/upscaled.cpp` (`composeRows`). Checked against `git cat-file -e upstream/master:FILE`: `hirestext.*`, `hires_text.*`, `agi/hirestext.*`
     and the test headers are not upstream files, so they get no row, as the file's own rule says.
  3. The plan's 2 MB raster budget for Android and iOS (3.3, section 4) was never built: one 4 MB budget on every platform. The docs say so.
- Not possible on this host (listed in `ttf.md`): Windows build and run (O-11 required), macOS, Android, iOS builds; OpenGL rgb888 on a real GPU; a non-MMX DOS
  machine with an 8 bpp face. No Windows host or Wine is available here; the required Windows run therefore is NOT DONE and blocks the T5 gate as written.

### Port checks from source

- **vcpkg** (Windows `--vcpkg` build): `vcpkg.json` lists `freetype`; `.github/workflows/ci.yml:74` pins `GIT_VCPKG_COMMIT ef7dbf94b9198bc58f45951adcf1f041fcbc5ea0`. Fetched
  `ports/freetype/vcpkg.json` at exactly that commit from raw.githubusercontent.com: `"version": "2.13.3"`, default features brotli, bzip2, png, zlib. `.github/vcpkg-ports/` holds only
  an overlay for `libmpeg2`, so freetype is the stock port. The T0 value is confirmed (it was read from source before; now verified against the port file).
- **Android**: the repo has no FreeType version pin (`dists/android` is gradle only; the libraries come from the dockerized-bb toolchain, outside this repo). `configure` finds FreeType
  by `freetype-config`/`pkg-config` (`--with-freetype2-prefix`). Version: 2.13.3 inferred from the toolchain (T0); nothing to read here.
- **iOS/tvOS/macOS Xcode projects**: `devtools/create_project/xcode.cpp:483-485,631,748,871` link a local static `libfreetype` or an `xcframework`; the version is whatever the
  builder installed. macOS header search also covers `/usr/local`, `/opt/homebrew`, `/opt/local` (`:1416-1418`).
- **Emscripten**: `configure:3432` uses `-s USE_FREETYPE=1` (the Emscripten port's FreeType, version not checked).
- All of these are 2.9.0 or newer by what could be read; the engine's compile-time test (`ttfface.cpp:39`, `FREETYPE_MAJOR/MINOR`) would otherwise build the failing stubs.
- **MSVC / create_project**: `ProjectProvider::createModuleList` (`create_project.cpp:2225`) parses `MODULE_OBJS` of each `module.mk` literally (including `\` continuations), so
  the five new `graphics/hires_text/*.o` entries in `graphics/module.mk` are the only registration; the MSVC, Xcode, Code::Blocks and CMake generators all consume that list.
  No generator names `hires_text` or `svf` files (grep over `devtools/create_project`: only the `SVF_*` defines of the older `ko/00-svf-lib` row). The engines' `module.mk`
  files are unchanged (no new engine files), and `test/` is not part of the IDE projects. So nothing beyond `module.mk` needs adding.
- Only a real build can show (list copied into `ttf.md`): compile and link with that platform's FreeType and zlib (`makeZipArchive` in `hires_files.cpp`), `FT_Property_Set`
  acceptance (a refusal is a debug-level note only), Windows path encodings of `data:` and `archive:` paths, whether the golden suite passes or only reports on that FreeType
  version, OpenGL rgb888 on a real GPU (only llvmpipe, ABGR8888, was seen), a non-MMX DOS machine with an 8 bpp face.

### O-2: `light` hinting, the facts (owner decides)

Native LB1 runs, NanumGothic-Bold (and GowunBatang-Bold 17 as the one serif face), `hires_text_font=ttf render_target=rgb565`, scratch maps in the private game folder
(`ko/hint-*.map`: one face, `[font] size=N`, `[ttf] ko.hinting=normal|light`), Xvfb, FreeType 2.13.2. Gallery: `p10-ttf-hint-{normal,light}-{16,17,18}-{1,2,3}`,
`p10-ttf-hint-serif-{normal,light}-17-*`, and side-by-side sheets `p10-ttf-hint-cmp-*` (http://100.78.108.85:8766/g/p10?sub=ttf). I looked at all of the sheets.
(Shot 1 of the light 17 px run is missing: the harness's first-shot quirk.)

- Layout is identical: same advances (they are the linear advance in both modes), same line breaks, same text boxes. Differing screen pixels, normal vs light, message box: 2,048 (16 px),
  1,700 (17), 1,790 (18); the question box 2,451 / 2,816 / 2,976.
- NanumGothic: `light` has 3-7 % less ink (sum of luminance above the background) and 11-32 % more partially covered pixels (not full white) than `normal`:
  message box 16 px 222,392 vs 230,466 ink and 1,200 vs 923 partial pixels; 17 px 242,620 vs 262,354 and 1,323 vs 939; 18 px 257,936 vs 275,620 and 1,259 vs 1,020; question box 16/17/18 px:
  286,034 vs 293,634, 323,077 vs 349,504, 341,278 vs 368,637 ink (partials 1,703 vs 1,354; 1,824 vs 1,314; 1,699 vs 1,438).
- Look: `normal` draws vertical stems on whole pixels (crisper, higher contrast); `light` keeps the horizontal strokes aligned but lets vertical stems straddle pixels (softer, slightly greyer, stems
  look thinner). Both are readable at 16-18 px; I prefer `normal` for this sans face at these sizes.
- GowunBatang-Bold 17 px (serif): ink 179,719 vs 178,805 (message box) and 237,172 vs 235,582 (question box), i.e. nearly equal; partial pixels 1,049 vs 1,130 and 1,466 vs 1,622 (+8-11 %).
  `light` is a little softer; the thin serifs do not look better. The T4 plan's reason to revisit `light` ("serif faces") is not supported by these frames at 17 px, but 17 px is one size
  and one font; larger sizes and the `none` mode were not looked at.
- Not measured: `light` at 2P (`scale=1`), `none` at any size, other fonts (Noto Sans KR from `fonts-cjk.dat`), a Windows FreeType build (FreeType documents `light` as vertical-only snapping; which hinter ran for these fonts was not checked, and it may differ by FreeType version; the golden tests assert only `normal`).
- Decision for the owner (nothing changed): keep `normal` as the default (O-2 as decided), or put `hires_text_ttf_hinting=light` / `[ttf] NAME.hinting=light` in the font round's maps.

(The hint frames were taken with the native binary built at `01cbe88139f`, before S1. After the S1 rebuild at HEAD the 16 px pair was run again: the question-box frames
are identical pixel for pixel in both modes and the message-box region is identical (0 differing pixels); only the animated first frame and the mouse cursor differ. That is an end-to-end
check in a real SCI game at rgb565 that the direct blend of `composeRows` equals the old table path.)

### Whole-branch check (HEAD at the time of the gates: `bf208c8309d`)

- `git diff --stat ko-2026.4..HEAD`: 67 files, 9,299 insertions, 237 deletions, 83 commits at `bf208c8309d` (`git rev-list --count ko-2026.4..bf208c8309d`; no merges).
- Trailers: `git log ko-2026.4..HEAD --format=%B | grep -c Co-Authored-By` = 0; every commit ends `Assisted-by: Claude Code`.
- Leftover debug code and TODOs: none (grep of the added lines outside `docs/` and `test/` for TODO, FIXME, XXX, HACK, printf, `std::cerr`, `NOCOMMIT`; the same over `test/` and `tools/`). The only
  program output in tests is the deliberate `TEST-SKIPPED-NOFT`/`GOLDEN-SKIPPED` lines and the measurement tool's report (a no-op without `hires-measure/`).
- Licence headers: the 11 new files in `graphics/hires_text/` and the new test suites already had the ScummVM GPL block; five files lacked it (`test/graphics/hires_text_measure.h`,
  `test/graphics/hires_ttf_fixture.h`, `tools/korean/dump_ttf_ascent.py`, `gen_ttf_ascent_table.py`, `mk_test_ttf.py`): added in `c954d481a07` (the fixture header is generated, so
  `mk_test_ttf.py header_text()` now writes the block; `--check` matches and the font bytes are unchanged).
- Inventory against plan section 5. Every file the plan lists as new or modified is in the diff. Files in the diff that section 5 does not list, with why: `engines/sci/graphics/drivers/upscaled.cpp`
  (T4 review S1: `composeRows`); `test/graphics/hires_text_measure.h` (T4 review M2: the measurement tool); `test/graphics/hires_support.h` (a test helper); the T2-T4 suite files
  `hires_text_archive_files.h`, `hires_text_face_kind.h`, `hires_text_ttf_ascent.h`, `hires_text_ttf_fonts.h`, `hires_text_ttf_sizing.h`, `hires_text_ttf_wiring.h` and
  `test/engines/scumm/hires_s2.h` (the plan named `hires_text_ttf.h`; the tests were split by subject); `tools/korean/dump_ttf_ascent.py`, `gen_ttf_ascent_table.py` (the mkfont reference dumps);
  `docs/korean/ttf.md`; `dists/engine-data/hires_text/defaults.ini` (comment only, decision 1 above); `test/module.mk` (decision 2). The plan's "not changed" list is untouched
  except that `defaults.ini` line: `graphics/fonts/ttf.*`, `graphics/svf/*`, `backends/platform/dos/*`, `engines/agi/rgb_screen.*`, every pack map and the harness builders have no diff.

### Final gates (code at `bf208c8309d`; the only commit after it is these notes)

| Gate | Command (all through `heavy`) | Result |
|---|---|---|
| ft host runner, from the build dir | `cd ~/work/tmp/p10-impl-build/ft && ./test/runner` | exit 0, 1508 tests, 0 SKIPPED lines (`hires-test-fonts/` present, goldens ran) |
| noft host runner, from the build dir | `cd .../noft && ./test/runner` | exit 0, 1508 tests, 27 skip lines (21 `TEST-SKIPPED-NOFT` + 6 `GOLDEN-SKIPPED`), the same 27 as at the T4 review |
| ASan (`.../asan`), 13 suites: TextCompose, TtfGolden, MMX, SciHiResText, FontSet, Measure, Ttf, TtfWiring, MapPick, ArchiveFiles, HiResOptions, AgiHiResText, ScummHiResS2 | `./test/runner SUITE` | all exit 0, 0 `AddressSanitizer`/`runtime error` lines |
| text-level dump (`new-o2`, 57 maps, 9,360 configurations) | `~/work/tmp/p10-impl-ttf/t5-dump.sh` | md5 **f7d0844e220eb233b3a7b1f8166cb18b**, exit 0 (693 s) = the expected value |
| pick dump (24 game folders + 57 maps x sci/scumm/agi x clut8/rgb565 x font auto/ttf = 972 lines) | scratch suite `hires_text_zpick_dump.h` (not committed, removed again) | byte-identical to the T3b `pick-new.txt`; 18 lines differ from the base `pick-base.txt`, the same 18 as T3b (TrueType configurations only) |
| mapcheck over the 57 maps | harness `mapcheck.cpp` over the engine's `font_map.cpp` | exit 0, 0 non-clean lines, output identical to the T3b output |
| AGI golden unit tests | `python3 -I tools/korean/test_agi_golden.py` | exit 0, 18 tests OK |
| native AGI golden check | `python3 -I tools/korean/agi_golden.py check --bin .../nat-new/scummvm` (the script starts its own Xvfb) on the binary rebuilt at HEAD | exit 0: screens 8/8 frames, typing 4/4 frames, `agi_golden clut8: PASS`, attempt 1 of 3 each |
| DJGPP sci / agi / scumm (`backends/platform/dos/build-dos.sh`) | | all exit 0; `scummvm.exe` 7,978,700 / 6,211,431 / 8,577,773 bytes (identical to the sizes at the T4 review) |

Logs: `~/work/tmp/p10-impl-ttf/t5-*.log`, `t5/`. Mutants: none (T5 changed no logic: docs, a comment in `defaults.ini`, licence headers, and the generator's header text).

### Still unverified after T5

Windows build and run (O-11: required before merge; no Windows or Wine host here), macOS, Android and iOS builds (versions read from source only; the Android/iOS toolchain image was never pulled), OpenGL rgb888 on a
real GPU, a non-MMX DOS machine drawing an 8 bpp face, FreeType versions other than 2.13.2/2.13.3 (golden tolerance is 0 for that pair only; other versions report only), the `light` mode beyond the cases
above, the LB1/LB2 colour 0 / colour 15 double draw (not checked at run time), Emscripten's FreeType.

### Final review round (M5): DOS on the final code (HEAD `3c47f6f600a`, DJGPP rebuilt at `27f0ff9b1df`)

- DJGPP sci / agi / scumm rebuilt with `build-dos.sh`: exit 0, 7,978,700 / 6,211,431 / 8,577,773 bytes (the same as at the T4 review; the M1 change is in `ttfface.cpp`, a stub on DOS).
- QEMU smoke (own rig `~/work/tmp/p10-impl-qemu`, Pentium, KQ1 Korean pack, new SCI.EXE): the title menu draws Korean text and matches `refs/ref-welcome.png` at the CLUT8 default
  and with `--set=render_target=rgb565` (log: `render_target=rgb565 (command line/--set)`; gallery `p10-ttf-dos-final-clut8`, `p10-ttf-dos-final-rgb565`).
- KQ1 loading-screen "text" phase, `-icount shift=4,sleep=off`: final 1890, 1883, 1881 ms; base `c95649b761c` rerun in the same session 1998 ms (T1 base values 1994, 1996, 1993). The final
  build is not slower than base (about 5 % faster here; the cause was not investigated). Still a QEMU figure, not a 486.
- Host runners from the build dirs after the doc and M1 edits: ft exit 0 (0 skips), noft exit 0 (27 skips).
- M8: the SCUMM and AGI ink cut is documented (read from the code) but not pinned by a test; a test would need a face whose ink overhangs a 16x16 cell or a SCUMM box, which the fixtures do not have.
