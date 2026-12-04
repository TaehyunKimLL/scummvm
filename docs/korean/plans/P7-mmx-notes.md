# P7-mmx notes: an MMX text composite for the DOS port

Branch `ko/mmx` (from `ko-2026.4` @ `d3da2f58225`), worktree `scummvm-2026.4-korean-mmx`. Scratch: `~/work/tmp/mmx-impl`.

## What was done

- `graphics/hires_text/text_compose.cpp`: two functions for the 2-byte kBlend, called from `composeSpan()` when `g_useMMX`:
  mode 1 (default) `composeBlend16Runs()`, plain code for the build's `-march`: no MMX instruction, no MMX state, so its calls into
  `Blend16::blend()/fill()` are ordinary; mode 0 `composeBlend16MMX()` (`__attribute__((target("mmx")))`, noinline), the only
  function holding MMX instructions (objdump of the DJGPP object: all 71 `%mm` references are in it, and `hires_text_mmx_m32.sh` fails if any appears elsewhere, if there is no `emms` or any `%xmm`; it ends in `emms` on both
  exits, 2 `emms`), which calls nothing while MMX state is live (at -O0 it may call out-of-line integer-only helpers, `PixelFormat::RGBToColor` and `memcpy`: no table, no x87).
- Gate: `mmxSupported()` = compiled in (`TEXT_COMPOSE_HAVE_MMX`, text_compose.h: GCC or clang only, not the Intel compiler (which defines `__GNUC__`), and DJGPP i386; `-DHIRES_TEXT_MMX` with `__i386__` or
  `__x86_64__`; or an x86-64 host build with configure's `HAVE_AMD64`, so the default host `make test` runs the suite) and
  CPUID leaf 1 EDX bit 23 (`__get_cpuid` returns 0 on a CPU without CPUID). `setUseMMX(true)` is a no-op unless supported **and**
  the hook set by `setMMXGate()` (if any) allows it; the DOS backend (`OSystem_DOS::initBackend`) and MMXB.EXE install a gate
  that refuses when crt0 reports no x87 (`DOS::fpuEmulated()`, i.e. `_8087 == 0`; with an emulated FPU CR0.EM is set and MMX
  faults). graphics/ names no backend; a refused `setUseMMX(true)` is remembered and takes effect if a later gate allows it. Installing a refusing gate switches MMX off at once; the request is remembered. **Default
  off**; nothing in the engine turns it on yet (an owner decision, see open items).
- Two exact modes (`setMMXMode`): 1 (default) = runs: a block of 4 coverages all 0 is skipped, any other block goes pixel by pixel
  (255 stored from the palette, the rest through the `Blend16` table; a separate all-255 block store was tried and was slower, 26.3 against 23.1 ms); 0 = vector arithmetic on partial blocks too. Note that mode 1
  is plain scalar code: its gain over the table path comes from the block skip/store, not from MMX instructions; MMX is only
  executed in mode 0.
- Vector arithmetic (mode 0): per channel `y = v*(255-a) + f*a + 127`, `q = (y + 1 + (y >> 8)) >> 8` equals `y / 255` for all
  y < 65535 (checked in Python for 0..65534; here y <= 63*255+127), 16-bit lanes (`pmullw`), coverage-0 lanes keep the old pixel.

## Design choice and why

An exact *table* does not vectorise (MMX has no gather), so the choices were vector arithmetic or run skip/store with the table
for partial coverage. Measured in DOSBox-X (`cputype=pentium_mmx`, `core=normal`, `cycles=fixed 60000`, 400x128 box, 70 % empty,
8 % at 85, 7 % at 170, 15 % at 255, `MMXB.EXE`, 10 repetitions), from the build of commit `35bc13a8a40` (see Verification):
scalar 27.75 ms, vector arithmetic 26.27 ms, runs 23.06 ms (RGB565; RGB555 27.91 / 26.26 / 23.24). Runs mode is the fastest and
the simplest, so it is the default. Gain about 17 % (runs) and 5 % (vector) in the emulator. The numbers of the first version
(28.25 / 26.92 / 24.68 ms) came from uncommitted source (the committed mmxbench.cpp did not compile) and are superseded.

## Verification (all run on the committed source)

- Differential test `test/graphics/hires_text_mmx.h` against `blendPixel()` (no shared arithmetic), both modes, 5 formats
  (RGB565, RGB555, ARGB1555, RGBA5551, BGR565): per mode 83,886,080 px (every 16-bit pixel x every coverage 0..255, palette
  rotating) + 83,886,080 (every colour index x coverage x spread backgrounds) + 83,886,080 (every background channel x colour
  channel x coverage x format) + 102,252,659 random rows (lengths 0..1023, blocks of 0/255/mixed) = 353,911,558, 0 mismatches.
  Added in this round, per mode: odd 2-byte-aligned dst offsets 0..3 pixels in a guarded buffer (1,035,001 px), one `Blend16`
  kept across 3000 rows per format against MMX off + reference (2,247,444 px), `compositeRect()` over a real `TextPlane` (scale 1
  and 2, odd rects, padded pitch, up to 600 px wide = three chunks, RGB565/RGB555, outside-rect pixels checked; 321,222 px), 4-byte
  (XRGB8888, RGBA8888) and 2-byte kThreshold + 4-byte kBlend spans with MMX on against MMX off + reference (789,645 px), the
  gate (refuse/allow/none, installed while on, request kept), and the EMMS check (x87 `volatile long double` arithmetic after
  every call, coverage-0, coverage-255, partial and mixed blocks, lengths 0..39, tail bytes untouched).
- Host `make test` (build with no `-DHIRES_TEXT_MMX`: the default config `--disable-all-engines --enable-engine=sci,scumm,agi
  --enable-debug --disable-optimizations`): **1081 tests OK** (no `-Wshadow` warning from the suite), 16 MMX count lines, no "nothing checked" warning. ASan + UBSan
  (`--enable-asan`, `-fsanitize=undefined -fno-sanitize=vptr -fno-sanitize-recover=undefined`, vptr off: no RTTI): 1081 OK, 0 reports.
- **Test count 1075 vs 1011**: 1075 was this configuration before the new cases (1070 older + the 5 MMX tests); it builds the
  `agi` engine too. The P7 merged tree was measured with `--enable-engine=sci,scumm` (no agi); `test/engines/agi` holds 59 tests, and
  1075 - 5 - 59 = 1011. (The 1014 is not re-derived; I did not rebuild an sci,scumm-only tree.) With the 5 tests added now the
  same config gives 1080, 1081 with the default-off test added in round 3.
- **Real MMX**: `test/graphics/hires_text_mmx_m32.sh BUILD_DIR WORK_DIR` builds the suite with `g++ -m32 -march=i586 -mno-sse
  -mno-sse2 -mno-mmx -O2` (text_compose, text_plane, banded_plane + stubs only) and runs it: 11 tests OK (both modes, all counts
  above). The object has 14 MMX instruction lines (pmullw, paddw, psrlw, ..., emms), 2 `emms`, 0 `%xmm`. On x86-64 the same
  intrinsics compile to SSE2 and prove only the arithmetic, not MMX registers or EMMS.
- Mutation checks (each turned the suite red, source restored): rounding 127 -> 126; drop the zero-coverage keep mask; wrong
  stored colour in runs mode; zero-block skip on 3 bytes only; gate ignored (gate test); `Blend16` slot key without the red
  channel (table reuse); remove `_mm_empty()` (only the -m32 run fails: `fpuOk()` assertions). Run under -m32 (and "keep mask" also
  in the default host runner: 4+ of the suite's tests fail).
- DOS: clean detached checkout of `6748afbb3fa`, `build-dos.sh sci` then `build-dos.sh mmxbench`: `MMXB.EXE` md5
  bdba9d761df3078531c30d7e43b4802a. It now links `-Wl,-u,__npxsetup -lemu` (as scummvm.exe does), checks the gate path itself
  (`gate_ok=1`: a request for MMX is granted exactly when MMX is present and allowed) and rejects repetitions outside 1..100000.
  DOSBox-X, private conf, `core=normal`, `cycles=fixed 60000`: `pentium_mmx` (10 reps): mmx_cpuid=1, 4000 random rows per format x 2
  modes + the box: diffs=0, gate_ok=1 (rgb565 scalar 27.75 / vector 26.27 / runs 23.06 ms, rgb555 27.91 / 26.26 / 23.24).
  `pentium`: mmx_cpuid=0, scalar only, gate_ok=1, equal=1 (27.75 / 27.87 ms; the rgb555 covered count differs by a few pixels
  because the random stream is also consumed by the MMX checks on the other CPU). **Refusing gate**: `pentium_mmx` with
  `SET 387=N` (software x87, `_8087 == 0`, libemu): mmx_cpuid=1, mmx_used=0, gate_ok=1, scalar 27.75 / 27.87 ms: MMX is present
  but refused, MMXB runs. DOSBox-X's own `fpu = false` is **not** a valid emulated-FPU test: a minimal -lemu program computes 1.5*2 as 1 there (independent check), and MMXB leaves an empty output file; `SET 387=N` is the valid one.

## UNVERIFIED-ON-HARDWARE

- Real Pentium MMX / K6 / 486 timing: DOSBox-X counts instructions, so the 17 % is not a hardware number; MMX load/store and
  `pmullw` latencies, unaligned 8-byte accesses (dst is only 2-byte aligned) and cache effects are not modelled.
- EMMS cost and the FPU/MMX mode switch with a real FPU user in between: only exercised by the -m32 x87 check on a host CPU.
- The gate with a CR0.EM-trapped FPU: covered by the fake-hook unit test and by the `SET 387=N` DOSBox-X run (gate refuses, MMXB
  completes with libemu). A DOSBox-X `fpu = false` run is not a valid test (the emulator miscomputes there, see Verification); `SET 387=N` is.
- A CPU that reports the MMX bit but traps (an emulator with a broken CR0.EM): not tested.
- The engine does not enable MMX; whether to call `setUseMMX(true)` at start-up on DOS is open until a hardware measurement.
