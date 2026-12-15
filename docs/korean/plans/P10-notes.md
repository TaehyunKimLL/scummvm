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

## T1 gate evidence
- Host `make test`: FreeType build 1340 tests exit 0; `--disable-freetype2` build 1340 tests exit 0. `python3 -I tools/korean/test_agi_golden.py`: 18 tests OK.
- DJGPP: new-sci, new-agi, new-scumm and (baseline) base-sci link; irqcheck exit 0 for all. scummvm.exe sci: base 7,933,094 B, new 7,943,632 B (+10,538).
- QEMU smoke (own rig copy `~/work/tmp/p10-impl-qemu`, Pentium CPU, KQ1 Korean pack, new SCI.EXE): title menu draws Korean text correctly.
- DOS text timing: QEMU `-icount shift=4,sleep=off` (deterministic): loading-screen "text" phase base 1994, 1996 ms vs new 2001 ms (run-to-run 2 ms; +0.3 %).
  Not a real 486 measurement.
- Native frame diffs (`~/work/tmp/p10-impl-frames`): KQ1, LB1, MI1 and LSL1 AGI, clut8 and rgb565, 3 frames each, base run twice for the noise floor.
  Every difference between new and a base run lies inside the region that also differs between the two base runs (animated scene pixels);
  text regions are identical. This is weaker than byte identity of a text-level dump (the old P8 dump program is not preserved). The byte-level
  claim rests on the `HiResSourceChain` one-run == bare `SvfChain` tests (ChainPJ, ChainLPJ, golden line, scaled/unscaled, missing advance 0/6).
