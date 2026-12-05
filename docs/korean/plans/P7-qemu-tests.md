# P7 DOS port under QEMU (2026-12-04)

Rig: `backends/platform/dos/tools/qemu/` (README there). QEMU 8.2.2 `qemu-system-i386`, FreeDOS 1.4 LiteUSB image, CWSDPMI 7.0,
64 MB, `-vga std`, `-device sb16,iobase=0x220,irq=5,dma=1`, `-device adlib` where noted. The package was `stage-test` of the
round-10 build (before rounds 11 to 13); MMXB.EXE was built from the committed `ko/mmx` tip (round 3).

## MMX gate and composite (`MMXB.EXE`, 400x128 box, RGB565 and RGB555)

| `-cpu` | CPUID MMX | `SET 387=N` | mmx used | rows checked | diffs |
|---|---|---|---|---|---|
| pentium2 | 1 | no | 1 | 4000 per format | 0 |
| pentium2 | 1 | yes (`_8087 == 0`) | 0 (gate refuses) | n/a (scalar only) | 0 |
| pentium2,-mmx | 0 | no / yes | 0 | n/a | 0 |
| pentium | 1 (QEMU's model reports MMX) | no | 1 | 4000 per format | 0 |
| pentium | 1 | yes | 0 | n/a | 0 |
| 486 | 0 | no / yes | 0 | n/a | 0 |

The CPUID probe (`CPUID.EXE`) executes `paddb`/`paddusb` on the MMX CPUs and gets the right results. Timings are not meaningful.

**CR0.EM:** `EMTRAP.EXE` (linked with libemu, `387=N`, `_8087 == 0`) executes `paddb` and it runs (`paddb=00000000`, no
exception): in QEMU 8.2 under CWSDPMI 7.0 MMX is not trapped when libemu emulates the FPU. So the gate (`_8087 == 0` refuses MMX)
is conservative here; whether real hardware traps MMX with CR0.EM set is still not shown by any emulator we have
(DOSBox-X does not model it either). The gate stays.

## KQ1 (Korean pack, SCI) with `PLAY.EXE` / `SCI.EXE`, Pentium II, VGA std

- `PLAY --install KQ1KO` creates `GAMES\KQ1KO`; `PLAY KQ1KO` starts the game: 640x480 RGB565 (line repeat from 640x400), Korean
  title screen and menu (`qemu-freedos-kq1-pentium2.png` in the gallery).
- Without `BLASTER`: `no audio: No BLASTER environment variable`, and no OPL found when no OPL device is present (expected).
- With `BLASTER=A220 I5 D1 H5 T6` and an OPL device: SB16 DSP 4.5, 44100 Hz stereo 16-bit, DMA 5, first interrupt seen, `OPL3 at
  0x388`.
- CWSDPMI 7.0: interrupt memory locked; the timer procs ran from IRQ0, as real-mode returns and 0 from the event loop; max IRQ0
  stall 120 us under TCG.

## Notes

- The `vvfat` drive (`-drive file=fat:rw:`) aborts QEMU (`commit_one_file` assertion) when the guest rewrites a file: give each
  run unique output file names and clear old ones.
- Defining `-audiodev` removes the default audio backend, so the SB16 needs `audiodev=a0` as well.
- Not covered by the first runs (done in round 14 below, except 86Box and real hardware): 86Box (chipset-level DMA/IRQ behaviour, SB Pro/SB2), real hardware (see the UNVERIFIED-ON-HARDWARE list), the
  rounds 11 to 13 builds (SDL3 patches 0023 to 0025): re-run T3/T4 with a rebuilt package.

# Round 14 (2026-12-04): every game, 486, font settings

Branch `ko/qemu-tests` (worktree `~/work/scummvm-2026.4-korean-qt`), from `ko-2026.4` at `a8000e5ee80` (with the SDL3 patches 0001 to 0025).

## 1. The package

- SDL3: `~/opt/src/SDL3` branch `dos-p7-followup` at `285466170` (all 25 patches; the series applied to SDL `1362030` reproduces the tree),
  built as the trimmed library (`sdl3-build.txt`) into the scratch prefix `~/work/tmp/p7/sdl3-r10/min` (not `~/opt/sdl3-dos`).
  The three executables report `SDL-3.5.0-285466170`.
- `build-dos.sh sci|scumm|agi|play` with `SDL3_DOS_MIN` set, all irqcheck-clean, `build-dos.sh stage` -> `~/work/tmp/qt-build/stage` (SCI.EXE
  5,435,904 bytes, SCUMM.EXE 5,706,752, AGI.EXE 4,201,984, PLAY.EXE 280,576, `DATA\` = ENCODING.DAT + HIRES_TE\NEODG16A.SVF + the default map).
- **`DOS_MARCH=i486` makes no difference to the binaries**: a 486 build of SCI, AGI and PLAY (libSDL3 rebuilt with `-march=i486 -mtune=pentium`)
  is byte-identical to the default build (`md5` of SCI.EXE `46ca5e43...`, AGI.EXE `8bae9486...`), so the `-cpu 486` runs use the one package.
  SCUMM was not rebuilt for the 486 (it needs the 486 codecs, which are not built here).
- Game packs: the harness test zips `~/work/scummvm/dist/scummvm-game-*-0ab70f653d3-test.zip` (17 October builds, one folder per pack:
  `<PACK>\GAMES\<ID>\`, `<PACK>.INI`, `<PACK>.BAT`), unzipped to `~/work/tmp/qt-packs/<game>/`. They are the newest packs there are
  (every `harness/dos/release/<game>/` file is dated 17 October or earlier).
- **Every pack's maps are `[map] version=3`-less (version 2)**, and the engine refuses them: with the pack's own maps
  `-d --debugflags=Korean` prints `Hi-res text: svf map HIRESVF.MAP: does not load: HIRESVF.MAP:1: map version 2 is not read ...`,
  the same for `HIRESBIT.MAP`, then `Hi-res text: using data:hires_text/maps/korean-default.map`. So **every game below was run on the
  engine's default face (Neo Dunggeunmo 16, NEODG16A.SVF, 1 bpp jamo set)**, not on the pack's intended faces; re-pairing the maps to
  version 3 is P4 item H2 (not done). The SCUMM games use the DUMB patch's own `KOREAN*.FNT` fonts instead (section 6).

## 2. The rig, extended

`backends/platform/dos/tools/qemu/` (README there): `mkshare.sh`, `boot.sh`, `qtgame.py`, `games.tsv` + `qtbatch.sh`, `qtlog.py`,
`dbxgame.sh` / `dbxseries.sh` / `dbxbatch.sh` (DOSBox-X), `mkfontmaps.py`, `fontbatch.sh` / `fontdbx.sh`, `fontgallery.py`; `QBASE=<dir>`
runs a second instance, `run-qemu.sh` writes `work/qemu.pid` and `boot.sh` stops only that one (the old `pkill` of every QEMU is gone).
One game run = about 4 minutes on QEMU (boot 26 s, install, a 55 s wait for the title). Everything below ran with `-cpu pentium2` (CWSDPMI 7.0,
64 MB, SB16 `A220 I5 D1 H5 T6`, `-device adlib`) and, for the 486 column, `-cpu 486`. Screenshots: `~/work/tmp/ko-screenshots/qemu-<game>-<cpu>-<a|b|c>.png`
(a = first look, b = after Enter, c = 25 s later), DOSBox-X: `qemu-xref-dosboxx-<game>.png`, contact sheets `qemu-all-games-pentium2-b.png` and
`qemu-xref-dosboxx-all-games.png`. Logs: `~/work/tmp/dos-test-qemu/work/<game>-<cpu>.log` (`qtlog.py`).

## 3. Inventory

Games with data on this host, DOS-runnable with SCI.EXE / SCUMM.EXE / AGI.EXE and a Korean pack (original data in `~/work/scummvm/gamedata/`,
pack built by `harness/dos/release/build_*.py`, zip in `~/work/scummvm/dist/`). All 22 were run.

| Game | Engine | PLAY id / target | Pack folder (`~/work/tmp/qt-packs/`) | Korean | Original data |
|---|---|---|---|---|---|
| Conquests of Camelot | SCI | CAMELOT / camelot | camelot/CAMELOT | yes | gamedata/ConquestsOfCamelot_DOS_KR_BETA5 (fan patch on the game) |
| King's Quest I (SCI remake) | SCI | KQ1 / kq1 | kq1/KQ1 | yes | gamedata/King's Quest 1 ... (DOS 1991 Remake), kq1ega.zip |
| King's Quest IV (SCI) | SCI | KQ4 / kq4 | kq4/KQ4 | yes | gamedata/King's Quest 4 ... (Floppy DOS, SCI).zip |
| Laura Bow 1 | SCI | LB1 / lb1 | lb1/LB1 | yes | gamedata/Laura Bow 1 ... zip |
| Laura Bow 2 | SCI | LB2 / lb2 | lb2/LB2 | yes | gamedata/Laura Bow 2 ... zip |
| Leisure Suit Larry 1 (EGA remake) | SCI | LSL1EGA / lsl1ega | lsl1ega/LSL1EGA | yes | gamedata/Leisure Suit Larry in the Land of the Lounge Lizards (Floppy DOS EGA Remake).zip |
| Leisure Suit Larry 1 (VGA remake) | SCI | LSL1VGA / lsl1vga | lsl1vga/LSL1VGA | yes | gamedata/... (Multi-Platform).zip |
| Leisure Suit Larry 2 | SCI | LSL2 / lsl2 | lsl2/LSL2 | yes | gamedata/Leisure Suit Larry 2 ... zip, LSL2.zip |
| Police Quest 2 | SCI | PQ2 / pq2 | pq2/PQ2 | yes | gamedata/Police Quest 2 ... zip |
| Quest for Glory 1 (EGA) | SCI | QFG1EGA / qfg1ega | qfg1ega/QFG1EGA | yes | gamedata/Quest for Glory 1 ... zip |
| Quest for Glory 1 (VGA) | SCI | QFG1 / qfg1 | qfg1/QFG1 | yes | same zip (VGA remake data) |
| Quest for Glory 2 | SCI | QFG2 / qfg2 | qfg2/QFG2 | yes | gamedata/Quest for Glory 2 ... zip |
| Space Quest 4 | SCI | SQ4 / sq4 | sq4/SQ4 | yes | gamedata/Space Quest 4 ... zip |
| Leisure Suit Larry 1 (AGI, 1987) | AGI | LSL1AGI / lsl1agi | lsl1agi/LSL1AGI | yes | gamedata/agi (Sierra AGI files) |
| The Secret of Monkey Island (VGA floppy) | SCUMM v5 | MI1KO / mi1ko | mi1/MI1 | yes (DUMB patch) | gamedata/mi1kor, mi1flop, mi1en |
| Monkey Island 2 | SCUMM v5 | MI2 / mi2ko | mi2/MI2 | yes | gamedata/mi2kor, Monkey Island 2 ... |
| Maniac Mansion (V2 Korean) | SCUMM v2 | MMKO / mmko | mm/MM | yes | gamedata/mmkor |
| Zak McKracken | SCUMM v2 | ZAKKO / zakko | zak/ZAK | yes | gamedata/zakkor |
| Indiana Jones and the Last Crusade | SCUMM v3 | INDY3 / i3ko | indy3/INDY3 | yes | gamedata/indy3kor |
| Indiana Jones and the Fate of Atlantis | SCUMM v5 | INDY4 / i4ko | indy4/INDY4 | yes | gamedata/indy4kor |
| Loom (VGA talkie) | SCUMM v3 | LOOMKO / loomko | loom/LOOM | yes | gamedata/loomkor |
| Day of the Tentacle | SCUMM v6 | DOTTKO / dottko | dott/DOTT | yes | gamedata/dott, dott-kor-hr |

Not run, and why:

- **The Dig, Full Throttle** (packs exist, 484 MB / 264 MB): SCUMM v7/v8; the DOS build is `scumm` without `scumm_7_8` (decision 11).
- **Monkey Island 1/2 Ultimate Talkie (UTE) packs** (`scummvm-game-mi1ute-dos/win`, `mi2ute-*`, 6 to 8 KB / 0.5 to 1 MB): script-only packs
  (`MKUTE.PY`) that build the game folder from the CD data; the CD originals are `gamedata/mi1en`, `mi1ute-kor`, `mi2ute-kor` but the builder was not run here.
- **English originals with no Korean pack**: Space Quest 1 and 0, Police Quest 1, 3 and 4, Leisure Suit Larry 3, 5 and 6, Quest for Glory 3 and 4,
  Castle of Dr. Brain (DOS CD and PC-98), Laura Bow (rar), King's Quest 5 (FM Towns, PC-98: not PC DOS) and 4 (AGI), the AGI fan games in
  `gamedata/agifan`; the SCUMM variants for other platforms (Mac, FM Towns, Sega CD, PC Engine: `mi1towns`, `loomtg16`, ...). They would run
  as English games only; not run.
- Originals missing: none of the games above is missing its data; the Japanese, Chinese and German variants in `gamedata/` are not used by a Korean pack.

## 4. Results: every game

`first frame` = `DOS: memory first-frame dpmi_free` (KB) and `loading screen: game frame ... ms after main`; QEMU/TCG timings mean little.
All 22 runs: SB16 DSP 4.5 at 44100 Hz stereo 16 bit, DMA 5, `first interrupt seen`, `interrupt memory locked`, no crash. `OPL3 at 0x388` is found by 18 of them; lsl1agi, mm, zak
and loom log no OPL line (the v2 SCUMM games and AGI do not use the OPL; Loom stops before its music starts, see section 5).

| Game | Korean text screen reached (QEMU, Pentium II) | Pentium II first frame | 486 first frame | DOSBox-X first frame | Warnings other than noise |
|---|---|---|---|---|---|
| camelot | menu `카멜롯 게임 선택` (a), castle intro text (c) | 5268 KB / 4404 ms | 5268 / 5456 | 5324 / 4669 | none |
| kq1 | title menu (a), in-game box `그래햄: "감사합니다."` (b) | 5448 / 5225 | 5448 / 3945 | 5496 / 4739 | kFormat: Korean result 48 bytes longer than the English 44 (known) |
| kq4 | copy-protection quiz `소유권을 확인하기 위해...` (a) | 5524 / 6011 | 5524 / 4932 | 5564 / 4001 | kFormat 280 > 262 bytes (known) |
| lb1 | protection screen, `이제 막이 오르려 합니다` box | 5412 / 5809 | 5412 / 5292 | 5460 / 4851 | none |
| lb2 | title menu `프롤로그 / 처음부터 / 계속하기 / 나가기`, portrait dialogues | 3708 / 16536 | 3708 / 15897 | 3756 / 9025 | none (lowest memory of the SCI games) |
| lsl1ega | `철감상어 보건총감의 경고` box, age quiz | 5668 / 5156 | 5672 / 5714 | 5720 / 3538 | `invalid/unused file handle 65535`, `read character from non-raw data` x3 (game scripts) |
| lsl1vga | the same warning and quiz | 5672 / 6712 | 5672 / 4361 | 5724 / 3548 | `invalid/unused file handle 65535` |
| lsl2 | protection prompt `설명서의 수집에서 이 여성의 사진을...` | 5532 / 4636 | 5532 / 3694 | 5576 / 3099 | none |
| pq2 | protection card (`본즈 형사`), status line `점수: 0 / 300  폴리스 퀘스트 II` | 5472 / 6549 | 5472 / 4535 | 5512 / 4550 | `Uninitialized read for parameter 2 from method Motion::init (room 200, script 992)` x2 (game script) |
| qfg1 | Korean intro pages (a-c); title screen is the game's English | 5384 / 8947 | 5384 / 7600 | 5432 / 3625 | none |
| qfg1ega | Korean intro pages; menu is the game's English | 5384 / 4999 | 5384 / 4364 | 5436 / 4591 | none |
| qfg2 | Korean intro pages | 5084 / 5589 | 5084 / 5101 | 5128 / 5261 | `invalid/unused file handle 65535` |
| sq4 | skip-intro dialog is English (the game's), then a Korean narration box | 5048 / 12227 | 5048 / 10115 | 5100 / 4695 | none |
| lsl1agi | message box `감사합니다 ...`, status `점수: 0/222` | 8056 / 3751 | 8056 / 2191 | 8112 / 2683 | `Detection entry for 'agi:ddp' contains only blacklisted names` (detection) |
| mi1 | Korean credits (title), dialogue lines | 5892 / 4930 | 5892 / 4675 | 5940 / 5963 | `#0 .. #4, size ..., height =..!` (DUMB font loader, see 6) |
| mi2 | `선택하세요` choice screen, subtitles | 4848 / 2270 | 4848 / 1936 | 4896 / 3120 | the same, 21 lines |
| mm | the title offers a character; **no text until a click**: with the mouse (`mouse_move` + `mouse_button` in the monitor) `다른 두명의 사람을 선택하세요.` (`qemu-mm-click-pentium2-b..e.png`) | 5996 / 1863 | 5992 / 1653 | 6040 / 2885 | 1 (font loader) |
| zak | intro text `타블로이드 신문 기자가 ...` | 5700 / 1757 | 5700 / 1488 | 5760 / 3032 | 1 (font loader) |
| indy3 | Korean verbs and dialogue | 5676 / 2475 | 5676 / 1943 | 5720 / 3354 | 2 (font loader) |
| indy4 | Korean subtitles (a line at the top of the screen) | 4004 / 2468 | 4004 / 2542 | 4044 / 6831 | `CP949 translation bundle: 5 characters could not be read and show as '?'`, `startTalkSound: SFX file not found` x2 |
| loom | **halts at load** (below); after Enter the Korean level menu `표준레벨 / 연습레벨 / 전문가레벨` | 6156 / 55235 (my Enter) | 6156 / 60522 | 6204 / 52472 | `GUI overlay is not shown before M4` |
| dott | Korean speech lines over the scenes | 5484 / 2197 | 5484 / 2120 | 5528 / 2981 | 8 (font loader) |

- QEMU and DOSBox-X reach the same screens in all 22 games (contact sheet `qemu-xref-dosboxx-all-games.png` against `qemu-all-games-pentium2-b.png`); the
  first-frame memory differs by 40 to 56 KB (DOSBox-X's DOS environment), the Pentium II and 486 runs agree to the KB (the 486 runs:
  14 SCI and AGI games and 8 SCUMM games, all start).
- On `-cpu 486` the log has no `DOS: TSC ... per IRQ0 tick` line (the Pentium II logs have it); the games start and run the same.
- QEMU/TCG only: `DOS: no TSC catch-up: TSC per tick 3149176 then 2958670!` in lsl1ega, lsl1vga, lsl2, qfg1 (the host's timing noise; none under DOSBox-X).

## 5. Finding: Loom stops at load (not a regression; cause found; fixed in round 15, see below)

LOOMKO (QEMU Pentium II and 486, DOSBox-X) shows the DOS loading screen with a red `Stopped: #2, size 42300, height =9!` and `See SCUMMVM.LOG. Enter
continues.`; the first frame comes only after Enter. Cause (temporary diagnostic that logged every `GUI::MessageDialog` text, not committed):
upstream's `Engine::warnMissingExtractedCDAudio()` (`scumm.cpp:1707`) opens `This game has audio tracks on its CD. These tracks need to be ripped
...`; the pack has no ripped tracks (`Could not open compressed AudioFile track1` ... follow). Before the game's mode (M4) the DOS backend cannot show a
GUI overlay, so `DosGraphicsManager::showOverlay()` calls `DOS::Loading::halt(nullptr)`, which has no text of its own and prints the **last warning**
(here the DUMB font loader's unrelated `#2, size 42300, height =9!`). Not the map (a valid v3 map changes nothing). Suggested fixes, none made: the halt
text should carry the dialog's own text (a hook in `GUI::MessageDialog`), or the Loom pack should ship its CD audio tracks, or the CD-audio notice should
be suppressed on DOS. The same notice would stop every CD game of the other engines.

## 6. SCUMM: no SVF hi-res text in this tree

`engines/scumm` of `ko-2026.4` has no hi-res text/map code (`git diff v2026.4.0 HEAD -- engines/scumm` is only the Korean text path of P6: `korean.cpp`
reads the DUMB patch's `KOREAN0n.FNT`; `Loading Korean Multi Font System`, `5 fonts are loaded`, the `#n, size ..., height =..!` lines are that loader's
normal output, printed as warnings). The font settings (`hires_text_map`, `render_target`, `hires_text_font`) therefore change nothing for SCUMM:
MI1KO with the maps F1 (1 bpp precomposed, CLUT8), F2, F3 and F4 (AA, `render_target=rgb565`) shows the DUMB patch's glyphs in every case (zoomed crops of the
credits are indistinguishable; the frames differ only in the scrolling text's timing; frames are 640x400 CLUT8 also for `rgb565`; the `-d --debugflags=Korean`
run `mi1log` prints no `Hi-res text` line). No SCUMM face matrix exists to run; SCUMM font work is P6b.

## 7. Font check

Faces: svf-fonts-open `3d40de8d940` (`dists/svf-fonts-open/svf/dos`, `jamo-extra`), 116 faces; kinds read from the header (bpp at byte 8, flag bit 1 = jamo set).
`mkfontmaps.py` writes version 3 maps next to the game (plain face names are relative to the map; the engine's own `data:hires_text/NEODG16A.SVF` is the
last face of every chain); selected with `--set=hires_text_map=ko/<case>.MAP --set=render_target=<t>`. Evidence that the map and target are the ones in
effect: the logs say `mode 640x480 RGB565@2` / `RGB555@2` / `640x400 CLUT8`, `Hi-res text: screen format RGB565@2 for render target rgb565`,
`Hi-res font set for font 0` and no `does not load` line, and the pictures differ per case. KQ1 text drawn: title buttons (font 4 / 999, 16 px), message
box (font 300). Each picture below is four panels: QEMU title crop and dialogue crop above, DOSBox-X below
(`~/work/tmp/ko-screenshots/qemu-font-kq1-<case>.png`; AGI: `qemu-font-lsl1agi-<case>.png`, the message box on QEMU above and DOSBox-X below). Raw frames:
`qemu-kq1-F*-pentium2-{a,b,c,d}.png`. I looked at every picture.

**KQ1 (SCI, 640x400 CLUT8 or 640x480 RGB with the 400 lines repeated):**

| Case | Face(s), kind | `render_target` | Result | `dpmi_free` at first frame | Picture |
|---|---|---|---|---|---|
| F1 | NEODG16 (1 bpp **precomposed**, 16x16, 133 KB, streamed) + NEODG16A | clut8 | pass: crisp, legible, fits the buttons and the box | 5320 KB | `qemu-font-kq1-F1-clut8.png` |
| F1 | the same | rgb565 | pass: the same look as CLUT8 (1 bpp is drawn alike) | 4200 KB | `qemu-font-kq1-F1-rgb565.png` |
| F2 | NEODG16A (1 bpp **jamo set**, 16 KB) | clut8 | pass: same look as F1 | 5448 KB | `qemu-font-kq1-F2-clut8.png` |
| F3 | PAPLB16A (**AA 2 bpp** jamo set, Paperlogy Bold 16) + NEODG16A | rgb565 | pass: bold, smooth, legible | 4216 KB | `qemu-font-kq1-F3-rgb565.png` |
| F3 | the same | rgb555 | pass: as rgb565 | 4216 KB | `qemu-font-kq1-F3-rgb555.png` |
| F3 | the same | clut8 | pass: the `[font:clut8]` chain (1 bpp NEODG16A) is used; AA is not drawn on CLUT8 | 5328 KB | `qemu-font-kq1-F3-clut8.png` |
| F3 | the same | auto | pass: picks `640x480 RGB565@2` (AA map, RGB) | 4216 KB | `qemu-font-kq1-F3-auto.png` |
| F4 | NGOTB16 (**AA precomposed** 16x16, 219 KB, streamed) + PAPLB16A + NEODG16A | rgb565 | pass: heavier strokes, legible | 4092 KB | `qemu-font-kq1-F4-rgb565.png` |
| F5 | NSQRR16A (AA jamo, Nanum Square Round Regular 16) for ids; **MARUB24A (AA jamo 24 px)** for font 300 (`[font.300] size=24 cell=glyph`) | rgb565 | pass: light 16 px buttons; the message box text is 24 px, fits the (enlarged) box | 4100 KB | `qemu-font-kq1-F5-rgb565.png` |
| F6 | GOTHB18 (1 bpp jamo **18 px**) base, GOTHB24 (1 bpp jamo 24 px) for font 300 | clut8 | legible; the 18 px glyphs are cut by the engine's 16 px layout cell (`cell=game`: the bottom and right pixels of tall glyphs go) | 5220 KB | `qemu-font-kq1-F6-clut8.png` |
| F6C | the same with `cell=glyph` on the 18 px block | clut8 | legible, slightly different baseline; not clearly better | 5216 KB | `qemu-font-kq1-F6C-clut8.png` |
| F7 | PAPLB20A (AA jamo **20 px**), `hires_text_whole_kb=1024` (mapped whole) | rgb565 | legible, bold; larger than the 16 px cell (clipped below) | 4240 KB | `qemu-font-kq1-F7-rgb565.png` |
| F7C | the same with `cell=glyph` | rgb565 | legible | 4216 KB | `qemu-font-kq1-F7C-rgb565.png` |
| F8 | GBATB18 (AA precomposed **18 px**, Gowun Batang) | rgb555 | legible, thin serif; the 18 px glyphs are cut by the 16 px cell (`햄` loses a pixel row) | 4236 KB | `qemu-font-kq1-F8-rgb555.png` |
| F8C | the same with `cell=glyph` | rgb555 | legible | 4236 KB | `qemu-font-kq1-F8C-rgb555.png` |

- DOSBox-X: the same cases give the same faces; for the four CLUT8 cases the title-button crop is **identical** between QEMU and DOSBox-X (0 of 35,700 pixels
  differ by more than 8 levels; the DACs scale 6 to 8 bit differently, 168 against 170). The RGB frames are not compared per pixel: DOSBox-X shows the
  640x480 mode as 640x400, QEMU as 640x480.
- **Memory**: an RGB target costs about **1.1 MB** of DOS memory at the first frame (CLUT8 5.2 to 5.4 MB free, RGB565/555 4.1 to 4.2 MB free): the 640x480
  16-bit screen. The face costs little: NGOTB16 (219 KB precomposed AA, streamed) 4092 against 4216 KB for the 70 KB jamo set; the 133 KB NEODG16 1 bpp
  precomposed face 5320 against 5448 KB for the 16 KB jamo set. First-frame times 3.7 to 6.4 s under TCG, no trend with the face.
- **No tofu**: every Hangul syllable of the title and the box is drawn in every case (the chains end in NEODG16A, which has all 11,172).
- **A mistake of mine to note**: scaling a 480-line RGB frame to 400 lines with nearest-neighbour drops real glyph rows (it made F1/rgb565 look
  garbled: `게임시지`, `상사잡니다`); the raw frame is fine. The crops in `fontgallery.py` use the frame's own coordinates.

**LSL1 AGI (640x400 CLUT8 only; AGI draws 16x16 stencils from one 1 bpp face):**

| Case | Face | Result | `dpmi_free` | Picture |
|---|---|---|---|---|
| F1 | NEODG16 (1 bpp precomposed) | pass, thin | 7916 KB | `qemu-font-lsl1agi-F1-clut8.png` |
| F2 | NEODG16A (1 bpp jamo set) | pass; **pixel-identical to F1** (QEMU frames `F1` and `F2` compare equal) | 8052 KB | `...-F2-clut8.png` |
| G1 | NSQRB16 (1 bpp jamo set, Nanum Square Round Bold) | pass: heavier | 7996 KB | `...-G1-clut8.png` |
| G2 | GOTHA16 (1 bpp jamo set, gothic) | pass: lighter, different shapes | 7992 KB | `...-G2-clut8.png` |
| G3 | NDGPR16 (1 bpp jamo set, Neo Dunggeunmo Pro) | pass | 8024 KB | `...-G3-clut8.png` |
| F3 with `render_target=rgb565` | PAPLB16A AA | pass by fallback: AGI stays `320x200 CLUT8` -> `640x400 CLUT8` with the `[font:clut8]` chain; no warning, no crash | 8052 KB | `...-F3-rgb565.png` |

The 13 distinct faces seen working: six 1 bpp jamo sets (NEODG16A, NSQRB16, GOTHA16, NDGPR16, GOTHB18, GOTHB24), one 1 bpp precomposed (NEODG16), four AA jamo
sets at 16, 20 and 24 px (PAPLB16A, NSQRR16A, PAPLB20A, MARUB24A), two AA precomposed (NGOTB16, GBATB18); streamed (NEODG16, NGOTB16; the default is
streaming above `hires_text_whole_kb` 64) and mapped whole (PAPLB20A with `hires_text_whole_kb=1024`); RGB565, RGB555 and CLUT8, and `auto`.

## 8. Bugs

Found: the Loom halt (section 5, cause known, not fixed), the packs' version 2 maps (section 1, P4 H2). Nothing in the engine or the port
rendered a face wrongly in any combination tried. Not fixed here: no engine change was needed for the font matrix.

## 9. Not driven, and how to resume

- Dialogue in KQ1 is reached by timing (Enter at the title, then the prologue's box); there is no scripted game play, so deeper screens
  (parser prompts of KQ1/LSL1/QFG, SCI menus, saves) were not reached; the parser prompt was not typed into (the Korean parser has its own k16said/lbtoilet tools).
- Hardware (real 486, Sound Blaster Pro/2.0 under 86Box, MPU-401 sharing the SB IRQ): unchanged, see the UNVERIFIED-ON-HARDWARE list.
- The 486 SCUMM runs used the default SCUMM.EXE with the Pentium-built codecs; a `DOS_MARCH=i486` SCUMM would need `build-deps.sh codecs`.
- SCUMM font maps, version 3 pack maps for the 22 packs, and Loom's halt message are the open items.
- Resume: `export STAGE=~/work/tmp/qt-build/stage`; copy the scripts and `refs/` to `~/work/tmp/dos-test-qemu`;
  `./qtbatch.sh pentium2 "w55,sa,kret,w25,sb,kret,w25,sc" [game...]`; font cases: `python3 mkfontmaps.py <pack>/GAMES/KQ1/ko F1 ... G3` then
  `./fontbatch.sh kq1 <pack> KQ1 kq1 --language=ko "w55,sa,kret,w16,sb,w7,sc,w7,sd" F3:rgb565 ...` and `./fontdbx.sh ... 23 F3:rgb565 ...`, then
  `python3 fontgallery.py kq1 F3-rgb565 ...`. DOS command lines are limited to 127 characters: keep the PLAY arguments short.

# Round 15 (2026-12-04): a dialog before the game's mode (Loom finding: fixed)

Branch `ko/dos-popup` (worktree `~/work/scummvm-2026.4-korean-popup`), from `ko-2026.4` at `a5b1c7837c1`.

## What changed

- `GUI::MessageDialog::runModal()` (new override, `gui/message.cpp`; the body is under `#ifdef DOS_DJGPP`) hands its text, extra
  message and button labels to `DOS::popupModal()` (`backends/platform/dos/dos-popup.h`, in `dos.cpp`). While a loading screen is up
  (text or graphics stage) the pop-up replaces the halt lines: a box with **the dialog's own text** (single line feeds after long lines are
  reflowed, word-wrapped to the screen, ASCII, every non-ASCII character `?`) and the choice. The loop reads raw events from the backend
  (the keymapper is not in the way): OK-only dialogs: `Press Enter to continue.` (Enter, Esc, Space); several buttons: one `[keys] label`
  line per button, Enter = first (default), Esc = last (cancel), a letter that starts exactly one label (`Y`/`N`), `1`..`9`. The button
  chosen becomes the dialog's result (`kMessageOK` for the default button, `kMessageAlt + k` for alternate k), so the engine goes on as
  if the button had been clicked. A quit or return-to-launcher event is pushed back for the event manager and counts as Esc.
- The wrapping, the key hints and the key mapping are `backends/platform/dos/popup-text.h` (no DJGPP), tested in `test/backends/dos_popup.h`.
- `Loading::halt(nullptr)` without a dialog (an engine that stops before its first frame, any other `Dialog` that is not a `MessageDialog`) is unchanged: it still shows
  the last warning. `GUIErrorMessage()` names the window `Error` (a halt with the last warning) and then runs a `MessageDialog`: its pop-up shows the error text.
- DOS-only guard: an OK-only text that was shown once in this run is not shown again (returns the default result at once).
- Not done: other dialog classes (a `Dialog` that is not a `MessageDialog`: the launcher, the options, the save/load chooser) still go
  through `showOverlay()` and the halt screen; there is no keyboard-driven general overlay before M4.

## Results

- LOOMKO, QEMU `-cpu pentium2`: `qemu-popup-loom-pentium2-a.png` is the pop-up with the CD-audio text (7 text lines in the 320x200 mode's box and
  `Press Enter to continue.`), `-b.png` (after Enter) the Korean level menu `표준레벨 / 연습레벨 / 전문가레벨`, `-c.png` 25 s later. DOSBox-X: the same
  (`qemu-popup-dbx-loom-a.png`, `-b.png`). The log has one `DOS: dialog before the game's mode ...` line; the font-loader warning is no longer on screen.
- KQ1 (no pop-up), same steps: reaches the title with the Korean menu (`qemu-popup-kq1-pentium2-c.png`). First-frame `dpmi_free`: 5440 KB (round 14:
  5448 KB), at start 8596 KB (8608 KB): 8 KB less at the first frame, 12 KB at start (the executable grew by 17 KB: SCI.EXE 5,452,288 bytes
  against 5,435,904). Loom: 6148 KB against 6156 KB.
- `irqcheck` of SCI, SCUMM and AGI: clean, same sizes as before (timer 1316 bytes, 2 indirect exits).
- Not driven: the text-stage pop-up (a dialog before the first mode; Loom's comes in the graphics stage) and a pop-up with several
  buttons on DOS; both are covered by the host tests of the shared text and key code only.
- Host tests: `make test` (sci, scumm, agi; `--enable-debug --disable-optimizations`) 1136 tests OK (after the review fixes below), 26 of them the new `DosPopupTestSuite`
  (wrap at 40/80 columns, `?` per non-ASCII character, long words, empty text, reflow, many buttons, key mapping); the same 1136 OK with
  `--enable-asan --enable-ubsan` (`-fno-sanitize=vptr`: the engines build without RTTI), no sanitizer report. Mutations that turn
  the suite red: `<=` to `<` in the wrap, `'?'` to `'_'`, the continuation-byte skip off, Esc not the last button, a long word not cut (hangs the loop).

## Review fixes (same round)

- A pop-up over a halt gives the halt back: `popup-state.h` (`HaltState`, host-tested) keeps the halted flag and reason aside in `popupBegin()`
  and restores them in `popupEnd()`. An engine that fails before its first frame, then shows its error dialog, stays halted (and `deferring()`
  stays true) after Enter.
- `TimedMessageDialog` and `CountdownMessageDialog` keep the normal path (they override `runModal()` back to `Dialog::runModal()`): they
  close by themselves and a pop-up that waits for a key would stop their timeout.
- A dialog with a URL does what `handleCommand()` does for its link button (`openUrl()` when the backend has it, result `kMessageOK`).
- The once-per-run list of OK-only texts is `Loading::popupSeenBefore()`, cleared when the loading screen finishes.
- A lone CR is a blank (`a\rb` -> `a b`).
- Test hook, DOS-only, off by default: `--set=dos_popup_selftest=N` shows a pop-up with N (1-4) buttons Yes/No/Cancel/Dump before the first mode
  (text stage); N+10 in the graphics stage; the choice is logged (`DOS: popup selftest (N buttons): choice K`). QEMU pentium2, KQ1:
  `=3` text stage, `qemu-popup-text3-pentium2-a.png` (blue box, `[Enter/Y] Yes`, `[N] No`, `[Esc/C] Cancel`), key `n` -> `choice 1`, then KQ1 runs (`-b.png`);
  `=14` graphics stage, `qemu-popup-gfx4-pentium2-a.png` (`[Enter/Y] Yes`, `[N] No`, `[C] Cancel`, `[Esc/D] Dump`), Esc -> `choice 3`.
  Re-check after the fixes: Loom `qemu-popup-loom2-pentium2-a/b/c.png` (pop-up, then the Korean level menu), KQ1 `qemu-popup-kq1-2-pentium2-a/b/c.png`
  (title menu); first-frame `dpmi_free` KQ1 5440 KB (start 8596), Loom 6144 KB; irqcheck clean (timer 1316 bytes, 2 indirect exits).
- Mutations of the new tests (all red): popupEnd not restoring the halt, the nested-begin guard removed, CR dropped again.
- Nested pop-ups: `HaltState::popupBegin(text, labels)` refuses a second begin and changes nothing (text, labels, saved halt);
  `Loading::popupBegin()` and `OSystem_DOS::popupModal()` then return false/-1 and the caller takes the old path; the self-test hook does not
  fire while a pop-up is open. QEMU pentium2 LOOMKO with `--set=dos_popup_selftest=11`: the CD-audio pop-up first
  (`qemu-popup-loom3-st11-pentium2-a.png`), Enter, then the self-test pop-up (`-b.png`, log `popup selftest (1 buttons): choice 0`), Enter, the
  Korean level menu (`-c.png`); without the option `qemu-popup-loom3-pentium2-a/b/c.png` as before.

# Round 16 (2026-12-05): every game on the converted version 3 packs, rebuilt package (`ko/v3-runs`, from `ko-2026.4` at `66cd7b4e097`)

Package: `build-dos.sh sci|scumm|agi|play` (SDL3 prefix `~/work/tmp/p7/sdl3-r10/min`, all four irqcheck-clean), `build-dos.sh stage` -> `~/work/tmp/v3run-dos/stage`
(SCI.EXE 5,453,824, SCUMM.EXE 5,894,144: the DOS pre-mode pop-up and the SCUMM S2 2x hi-res text are in), `DATA\` + the 128 SVF v3 faces, the 13 engine maps (v3)
and `HIRESVF/BIT/TTF.MAP` of the packs converted by the harness (`~/work/scummvm-maps-v3`, branch `maps-v3`: `maps_v3.py`, `convert_packs_v3.py`, `maps-v3.md`).
Packs: `~/work/tmp/maps-v3/` over `~/work/tmp/qt-packs/`. QEMU: 8 isolated bases `~/work/tmp/v3run-q1..8` (`v3run-job.sh`, `v3run-job2.sh`), `-cpu pentium2`
(all 22) and `-cpu 486` (the 13 SCI, LSL1 AGI, MI1, DOTT), SB16 `BLASTER=A220 I5 D1 H5 T6`, 64 MB, VGA std. Screenshots: `~/work/tmp/ko-screenshots/v3run-<game>-<cpu>-<a..h>.png`
(variants: `v3run-<game>-<clut8|nohires|whole0|bitmap|try>-<a..>.png`). I looked at a contact sheet of every pentium2 run and the 486 ones of MI1, DOTT, KQ1, and at zoomed crops (Indy 4, KQ1 title).
The engine logs only failures of a map (a map that loads prints nothing): "which map" is read from the render mode, the `Hi-res text: on, 2x` lines of SCUMM and the pictures.

## Results (pentium2; 486 gave the same modes, memory and pictures)

| Game | Engine | Mode | First-frame `dpmi_free` KB (round 14 default face -> now) | Korean text reached | Face drawn |
|---|---|---|---|---|---|
| Camelot | SCI | 640x480 RGB565 | - -> 3540 | title buttons | AA, pack faces |
| KQ1 | SCI | 640x480 RGB565 | 5448 -> 3744 | title, message boxes (24 px) | MaruBuri 24 / Paperlogy 16 |
| KQ4 | SCI | RGB565 | 5524 -> 3812 | ownership quiz, dialogs | AA |
| LB1 | SCI | RGB565 | - -> **2836** | clue-sheet screen, "curtain" box | AA |
| LB2 | SCI | RGB565 | 3708 -> **2312** | menu, Act 1, dialogue boxes | AA NGOTB16 |
| LSL1 EGA / VGA | SCI | RGB565 | - -> 3736 / 3732 | warning box | AA |
| LSL2 | SCI | RGB565 | - -> 4004 | title | game text + AA |
| PQ2 | SCI | RGB565 | - -> 3456 | message window | AA |
| QFG1 VGA / EGA | SCI | RGB565 | - -> 3476 / 3868 | intro boxes / prompt | AA |
| QFG2 | SCI | RGB565 | 5084 -> 3552 | intro boxes | AA |
| SQ4 | SCI | RGB565 | - -> 3652 | skip dialog (English), no Korean frame reached | - |
| LSL1 AGI | AGI | 320x200 -> 640x400 CLUT8 | 8056 -> 7888 | quiz box, status line | NEODG16 (= default look) |
| MI1 | SCUMM v5 S2 | 640x480 RGB565 (`Hi-res text: on, 2x`) | 5892 (S1) -> **3580** | credits, dialogue | AA NGOTB / MaruBuri |
| MI2 | SCUMM v6 S2 | RGB565 | - -> **2240** | choice menu, dialogue | AA |
| DOTT | SCUMM v6 S2 | RGB565 | 5484 (S1) -> 3160 | subtitles | AA with the game's outline |
| Indy 4 | SCUMM v5 S2 | RGB565 | - -> **2120** | dialogue after Esc, click | AA; `...` is the game's own glyph (heavy dots) |
| Loom (VGA) | SCUMM v4 S2 | RGB565 | 6144 (round 15) -> 4636 | pop-up (CD audio), Enter, level menu | AA |
| Indy 3 | SCUMM v3 | 320x200 CLUT8, `Hi-res text: off (SCUMM v4-v6 only)` | -> 5424 | dialogue at 1x | DUMB patch font |
| MM, Zak | SCUMM v2 | 320x200 CLUT8, `off (SCUMM v4-v6 only)` | -> 5700 / 5456 | Korean at 1x | DUMB patch font: S2 does not apply |

Round 14's SCUMM runs (5.3-5.9 MB, 320x200, S1) are the "before": S2 on a 640x480 RGB565 screen costs 1.7 to 3.7 MB. 486 vs Pentium II: identical modes, memory, pictures;
QEMU TCG does not model the CPU, so the first-frame times (KQ1 4.7 s, LB2 14.7 s, MI1 6.3 s, DOTT 3.2 s) are the same within 5 % and say nothing about a real 486.

## Memory

- **Below about 3 MB free at the first frame: LB1 2836, LB2 2312, MI2 2240, Indy 4 2120 KB** (DOTT 3160 is just above). No `out of memory`, no halt, no warning in any log, and the
  games reached text: the first-frame figure is before the game's own allocations (LB2 shows its dialogue boxes, MI2 and Indy 4 their dialogue at 2.1-2.3 MB free).
  Not driven: deep game play, so a later room that needs more memory is untested.
- `render_target=clut8` (a 640x400 8-bit screen, 1 bpp faces from the new `:clut8` sections, see below): LB2 2312 -> **3424**, LB1 2836 -> 3948, MI2 2240 -> 2840, Indy 4 2120 -> 2728, MI1 3580 -> 4180,
  DOTT 3160 -> 3788, KQ1 3744 -> 4852: **about +1.1 MB (SCI) / +0.6 MB (SCUMM)**; that is the RGB screen, not the faces.
- Hi-res text off (`hires_text=false`): LB2 3684 (CLUT8 640x400, game font), MI2 4592, Indy 4 3708, KQ1 (320x200 game text). So S2 on RGB565 costs LB2 1.4 MB, MI2 2.4 MB, Indy 4 1.6 MB.
- `hires_text_whole_kb=0` (stream every face): LB2 unchanged 2312 (already streamed), Indy 4 2120 -> 2064: no gain, not recommended. Cheapest lever: CLUT8 with the 1 bpp faces
  (INI `render_target=clut8` or a `[...l]` target), or the 1 bpp `hires_text_font=bitmap` (KQ1: 640x400 CLUT8, 5296 KB free).
- No code change for memory was made.

## (c) HIRESBIT vs HIRESVF

`--set=hires_text_font=bitmap` on KQ1 picks `HIRESBIT.MAP` (1 bpp HTERM16/IYAGI16/MUNJO24/HWPHG24): the target becomes `640x400 CLUT8` by itself, text legible, boxes fit (`v3run-kq1-bitmap-*.png`).
With `auto` (svf first) the same 1 bpp look now comes from the `:clut8` sections of `HIRESVF.MAP` when the screen is CLUT8 (next item).

## (d) The CLUT8 warning (map without `[font:clut8]`): fixed in the harness

Before (round 16 start, converted maps without `:clut8` sections): QEMU KQ1 `render_target=clut8` logged `Hi-res text, font 0: an anti-aliased face on a CLUT8 screen is stamped at coverage >= 128; give the map a
[font:clut8] section with a 1 bpp face!` and drew the AA faces hard-edged. Cause: `game_maps.vf_map` removed the `:clut8` sections and the per-game SCI sources never had them. Fix (harness `maps-v3`, `a72dc52`):
`maps_v3.with_clut8(vf, bit)` appends `[render:clut8]`, `[font:clut8]`, `[font.N:clut8]` taken from `HIRESBIT.MAP` (face names that differ get a `_b` name), `game_maps` keeps the engine map's
`:clut8` sections in `HIRESVF.MAP`, the 9 tracked SCI sources got them, `convert_packs_v3.py` adds them. After: KQ1 `render_target=clut8`, QEMU: 640x400 CLUT8, 4852 KB free, **no warning in the log**
(`grep` of the log), the 1 bpp look (Linux crop `v3run-kq1-linux-clut8auto-1.png` equals the `HIRESBIT.MAP` frame); MI1/DOTT/Indy 4/MI2 `clut8` runs show hi-res text on CLUT8 (`v3run-mi1-clut8-d.png` ...).

## Findings

- No engine bug found. Real findings: the CLUT8 warning (fixed above); the packs' maps are version 3 now; `PLAY` rejects `target` words after the language switch when extra `--set=` come after the target
  (put them before it; `PLAY: one target only` is its message).
- SCUMM S2: MI1, MI2, DOTT, Indy 4, Loom draw AA hi-res text on DOS; the `^`-for-ellipsis approximation shows as the game's own bold three dots in Indy 4 (acceptable, not the face's `...`), no colon/period sitting low was seen in the
  Indy 4 dialogue frames (the credits were not reached: no `shift=` need observed). Indy 3 (v3) and MM/Zak (v2) run with S2 off: 1x game text, 5.4-5.7 MB free.
- Loom: the CD-audio pop-up appears first (Enter), then the Korean level menu (`v3run-loom-pentium2-a..f.png`), as in round 15.
- Not driven: any deep game play; Indy 4 credits; SQ4 and LSL2 reached only English frames (their Korean text starts later); the 486 runs of the five SCUMM games not listed (MI2, Indy 3/4, Loom, MM, Zak); real hardware speed.

# Round 17 (DOSBox-X, 2026-12-05): paused before the runs

Written so far: `backends/platform/dos/tools/qemu/dbxv3.sh TAG GAME START INTERVAL COUNT [at:SEC:KEY|at:SEC:type=TEXT|at:SEC:click=X,Y ...]`: one game of
`games.tsv` on DOSBox-X with the converted v3 pack (`~/work/tmp/maps-v3-run/<game>/v3.pack/<PACK>`) and the stage `~/work/tmp/v3run-dos/stage`, a private
conf passed with `-conf` only (machine svga_s3, memsize 32, cputype pentium, cycles fixed, sbtype sb16, `BLASTER` set), window frames into
`~/work/tmp/dbx-v3/<TAG>/s001.png ...` plus `scummvm.log` and `emu.log`. Env: `CYCLES`, `CPUTYPE`, `MEMSIZE`, `EXTRA` (PLAY switches), `ARGS_OVERRIDE`, `DISP`.
Checked once with KQ1: it reaches the title at 640x400 RGB565 (`dpmi_free` 20272 KB at 32 MB: not comparable with QEMU's 64 MB / 14848 KB phys_total; compare
the cost `engine dpmi_free - first-frame dpmi_free` instead). Resume: run `dbxv3.sh` per game (8 in parallel, unique `DISP`), then the cycle (25000/60000), RGB565/CLUT8,
SQ4/LSL2 target-id and language-folder question, save/load and deep-room items of the round 17 request. Nothing else was run.

# Round 18 (2026-12-05): DOS defaults to CLUT8 (`ko/dos-clut8-default`)

Owner decision: DOS renders on an 8-bit screen with the 1 bpp faces unless told otherwise; other platforms keep `auto`. The DOS backend registers `render_target=clut8`
(`hiResRegisterPlatformDefaults("dos")`); the packs' HIRESVF.MAP carries the `[font:clut8]` sections.

**What was wrong in the first run of this round (withdrawn).** The staged package (`build-dos.sh stage`) had only the engine's own DATA (`HIRES_TE`, `ENCODING.DAT`), not the
128 v3 faces and 13 engine maps of the round 16 stage, so the SCUMM runs logged `hires_text_map data:M2KO.MAP: not found` and drew the default one-face map (CLUT8 whatever `auto`
said), and the SCI runs could not load the packs' faces. Its memory table and "RGB565 shows AA" screenshots were not evidence. Also, every shipped SCUMM pack INI had
`render_target=auto` in `[scummvm]`; PLAY copies that into the application domain, which beats the registered default, so those packs stayed on RGB565 (builders and the
converted packs are fixed in the harness, `maps-v3` `pack_ini.py`).

**Second run.** Stage = `build-dos.sh stage` of this tree + `~/work/tmp/v3run-dos/stage/DATA` (the 147 files: v3 faces, engine maps; same bytes as `~/work/tmp/maps-v3/DATA`), packs
`~/work/tmp/maps-v3-run/<game>/v3.pack` with the `render_target=auto` lines dropped (`pack_ini.py`), QEMU `-cpu pentium2`, 64 MB, irqcheck clean (`~/work/tmp/d8-job.sh`).
No `render_target`/`hires_text_font` setting vs `--set=render_target=rgb565`; first-frame `dpmi_free` KB. The logs have no `not found` / `does not load` / CLUT8 coverage warning
(only the SFX-file warnings of the SCUMM games); `Hi-res text: render target clut8|rgb565` (SCUMM) and the mode line confirm the target. The map and faces are told apart by the pictures:
default one-face glyphs (round 15 look) against the packs' faces; a glyph box has 2 colours on CLUT8 and 4 on RGB565 (KQ1, LB2).

| Game | no setting | mode | `render_target=rgb565` | mode | saved |
|---|---|---|---|---|---|
| KQ1 | 4848 | 640x400 CLUT8 | 3728 | 640x480 RGB565 | 1120 |
| LB2 | 3416 | 640x400 CLUT8 | 2304 | 640x480 RGB565 | 1112 |
| MI2 | 2836 | 640x400 CLUT8 | 2224 | 640x480 RGB565 | 612 |
| Indy 4 | 2720 | 640x400 CLUT8 | 2112 | 640x480 RGB565 | 608 |
| MI1 | 4180 | 640x400 CLUT8 | 3568 | 640x480 RGB565 | 612 |
| DOTT | 3760 | 640x400 CLUT8 | 3152 | 640x480 RGB565 | 608 |
| LSL1 AGI | 7884 | 320x200 CLUT8 at start | 7888 | same | 0 (AGI is CLUT8 either way) |

The RGB565 column agrees with round 16 (LB2 2312, MI2 2240, Indy4 2120). SCUMM games save about 0.6 MB (their S2 text plane stays), SCI about 1.1 MB.
`--set=rgb_rendering=true` (SCI, KQ1) gives 640x480 RGB565 (the default does not cancel it); with `--set=render_target=clut8` too it is CLUT8 (explicit wins; the engine warns
"RGB rendering not available"). Screenshots: `~/work/tmp/ko-screenshots/dos-clut8b-<game>-*.png`, `dos-rgb565b-<game>-*.png`.
