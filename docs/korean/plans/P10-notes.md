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
