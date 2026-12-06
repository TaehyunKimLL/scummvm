# Native (Linux) verification of the Korean hi-res text, 2026-12-05

Engine: `ko-2026.4` at `a9b9b3b409c` (native, out of tree `~/work/tmp/nat-build-new`, `--enable-engine=sci,scumm,agi`, FreeType on) and, for before/after,
`49931e01cdf` (`~/work/tmp/nat-build-base`). Packs: the converted v3 packs of `~/work/tmp/maps-v3` over `~/work/tmp/qt-packs`
(`~/work/tmp/maps-v3-run/<game>/v3.pack`). Xvfb 1600x1000, SDL surface, scale 1, `platform=pc`, `language=ko`, `--debugflags=Korean`.
Runner: `docs/korean/plans/native-verify/nrun.sh NEW|BASE GAME TAG "steps" [key=value]` (+ `run2.sh`, `sess.sh` with `rclick:`). Screenshots: `~/work/tmp/ko-screenshots/native-<game>-<NEW|BASE><tag>-N.png`.
Every picture cited here was opened with the image viewer. Mouse clicks sent by xdotool did not reach the SCI dialogs in this setup (keys do); drives use keys.

## 1. SQ4 and LSL2: why they looked English

- **SQ4** (`native-sq4-NEWc-4.png`): the pack translates only the MESSAGE resources (`sci-ko.str`: "No script strings are translated"; no `sci-ko.dat`: SQ4 is an icon game, no parser). The title screen's "Would you like to skip the introduction"
  dialog is a script string, English by design. With the keys Return (the title), Return (Skip), Return (the "Space Quest XII" gag screen) the game reaches its first narrator message, a long Korean paragraph in a grey box (`그런데 내가 도대체 어디에 있는 건가? ...`), legible, fits. Target id `sq4`, `language=ko` are right.
  The earlier "English only" frames were timing: three Returns are needed.
- **LSL2** (`native-lsl2-NEWa-1.png`): Korean from the first frame (the photo copy-protection screen: `설명서의 수첩에서 이 여성의 사진을 찾아 전화번호를 입력하세요.`), then the street scene; the parser prompt answers Korean input
  (`native-lsl2-NEWpark-5.png`: typing the 2-set keys `qhek` = `보다` gave the room description in Korean). The earlier frames showed the street scene after the Return presses, i.e. after that screen.

## 2. Results: game x feature (native, new build)

`+` seen and right, `-` not reached, `!` see section 4. Figures are the images named in the last column.

| Game | First text | Dialogue / box | Parser / GUI | Save / GMM | Evidence |
|---|---|---|---|---|---|
| Camelot | title menu | `카멜롯 게임 선택` box | - | - | `spec-all-camelot-3` |
| KQ1 | title buttons | prologue boxes | parser not reached (title only in 3 Returns) | - | `spec-all-kq1-*` |
| KQ4 | quiz | narration box over the room (`오래전에 잃어버린 아들 알렉산더가 ...`) | Korean prompt `입력하세요`; `보다` -> `이 게임은 "ㄴ 보다"(을)를 알아듣지 못한다` (the word unknown to KQ4; a stray `ㄴ` was typed before it) | GMM (Ctrl+F5) opens over the line; **save refused**: `This game cannot be saved at this time` while the box is up (SCI rule) | `native-kq4-NEWpark-5`, `-NEWsl2-5` |
| LB1 | clue sheet | `이제 막이 오르려 합니다` | - | - | `spec-all-lb1-*` |
| LB2 | menu | boxes (Laura) | - | - | `spec-all-lb2-*` |
| LSL1 EGA/VGA | age quiz box | - | quiz not passed | - | `spec-all-lsl1ega-3` |
| LSL2 | copy-protection | `이브와 행복한 미래를 ...` | `보다` works | - | `native-lsl2-NEWpark-5` |
| PQ2 | character sheet | message window | - | - | `native-pq2-*-rgb-1` |
| QFG1 VGA/EGA/QFG2 | intro boxes | boxes | menu / character choice reached, parser not | - | `native-qfg*-NEWpark-5` |
| SQ4 | gag screen | narrator paragraph | icon game | - | `native-sq4-NEWc-4` |
| LSL1 AGI | quiz box | status line `점수` | - | - | `spec-all-lsl1agi-*` |
| MI1 (S2) | credits | Lookout dialogue lines (AA, game outline) | SCUMM F5 screen (Save/Load/Play/Quit) | Ctrl+F5 GMM over the scene (English GMM) | `native-mi1-NEWsv-2,4,5` |
| MI2, DOTT, Loom, Indy 4 (S2) | MI2 choice menu, DOTT subtitles, Loom level menu after the CD pop-up, Indy 4 credits | as DOS | - | - | `spec-all-*` |
| Indy 3, MM, Zak | 1x game text, `Hi-res text: off (SCUMM v4-v6 only)` (the S1 path) | - | - | - | `spec-all-indy3-4` |

- **Indy 4 credits colon** (`native-indy4-credits-colon.png`, 3x crop): `목소리 제작 & 감독 :` the colon sits on the middle of the line, not low; no `shift=` need was seen at this size.
- **Pause / GMM with a line up**: GMM opens on SCI and SCUMM with the Korean line kept under it (`native-kq4-NEWsl-5.png`, `native-mi1-NEWsv-5.png`).
- **Language switch**: not run (`language=en` needs a second target and the DOS INIs cover it).

## 3. Not reached natively, and why

- A save then load round trip: `autosave_period` produced no save file for MI1 or KQ4 in 25 s; SCI refuses a save under a message box; GMM Save by keys only reached the About dialog (GMM focus by keys not scripted); mouse clicks do not reach it.
  Text after load: not seen.
- Parser typing in English: the Hangul composer is on by default and the F12 toggle did not take in the scripted run (`native-kq4-NEWpark-6`: the prompt shows the Korean `입력하세요`, the typed Latin was not accepted). Korean input works (LSL2).
- KQ1, LSL1 EGA/VGA, QFG1, QFG2, LB1/LB2, PQ2 parser prompts: the games are not past their menu/quiz/intro in the time scripted; no tool played them through.
- DOTT newspaper headlines (`_blitAlso`), MI2 room 33 palette cycling, scroll/dissolve on screen, a scrolled room with `drawString` text, Loom distaff, verbs/inventory of MI1/MI2/DOTT, MM/Zak/Indy 3 deeper than the title: not reached (need long scripted play).

## 4. Map keys (`cell`, `align`, `scale`, `advance=game`) in real games: before/after

Base `49931e01cdf`, now `a9b9b3b409c`, same converted packs, same step scripts, native.

- **RGB565 (the shipped default) is unchanged**: first and second frames of QFG1, QFG1 EGA, QFG2, PQ2: **0 differing pixels** (threshold 8/255); LB2 frame 1: 36 px (cursor). Scenes that animate (KQ1 prologue) cannot be compared.
- **CLUT8 (`render_target=clut8`, the 1 bpp `:clut8` sections with `align=game`)**: text moves up by **3 screen pixels** (1.5 game pixels) in **QFG1 EGA and QFG2** (best vertical alignment 3 px; the residual after shifting 913-924 px against about 7,000 unshifted), by **1 px in QFG1 VGA**
  (1,320 vs 3,520), by about **1 px (inconclusive: 1,594 vs 1,226 residual)** in LSL2 (`native-compare-clut8-lsl2-base-over-new.png`), and by **0** in LB2, PQ2, LSL1 EGA/VGA, KQ1 (PQ2 frame 1 differs 1,856 px, cursor only), KQ4. Camelot, SQ4: their frames differ in content (animation timing), no text-only comparison possible.
  Images (base on top, new below, 3x crops): `native-compare-clut8-qfg2-base-over-new.png`, `native-compare-clut8-qfg1ega-base-over-new.png`, `native-compare-clut8-lsl2-base-over-new.png`; whole frames `native-<game>-BASEc8-N.png` / `native-<game>-NEWc8-N.png`.
  New placement: the face baseline is on the game font's baseline (`align=game`), so the lines sit higher in QFG; the owner's call whether that is the right baseline.

## 5. Render formats and settings (LB1 static screen, LSL1 AGI, MI1; `native-lb1-NEWf-*`, `native-mi1-NEWf-*`)

| Setting | SCI (LB1) | AGI (LSL1) | SCUMM S2 (MI1) |
|---|---|---|---|
| auto | RGB565 AA | CLUT8 1 bpp (`PC-BIOS font` line is AGI's own) | `640x400 RGB565@2` |
| `render_target=rgb888` | `not offered by this backend; using rgb565` (SDL surface offers 565/1555/CLUT8) | CLUT8 (the key is ignored, no log) | the same note, rgb565 |
| rgb565 / rgb555 | `RGB565@2` / `ARGB1555@2`, identical pixels | CLUT8 | `RGB565@2` / `ARGB1555@2` |
| clut8 | 1 bpp `[font:clut8]` faces | CLUT8 | `640x400 CLUT8`, game-font census 0 |
| `hires_text_font=bitmap` | `HIRESBIT.MAP`: CLUT8 + 1 bpp | - | CLUT8 |
| `hires_text_font=svf` | as auto | - | - |
| `hires_text_blend=off` | CLUT8 (blend off picks CLUT8) | - | CLUT8 |
| `hires_text_scale=2` | as default | as default | as default |
| `hires_text_scale=1` | **faces drawn at their size in game pixels: twice as big** (log `text scale 1: faces drawn 2 times`; `native-lb1-NEWf-scale1-1.png`, lines overflow) | `WARNING: AGI draws hi-res text at scale 2 only ...; scale=1 is ignored` | `WARNING: SCUMM draws hi-res text at scale 2 only; scale=1 is ignored` |

## 6. TTF

TTF is **not built**: `hires_text_font=ttf` logs `this build draws no TrueType hi-res text` and `HIRESTTF.MAP` is never read, with FreeType on (decision 2: TTF last). No TTF run was possible.

## 7. Bugs

None new found in the engine. Observations: AGI silently ignores a non-CLUT8 `render_target`; a Korean-typed first character can leave a stray jamo (`ㄴ`) in the KQ4 prompt; scripted mouse clicks never reach SCI dialogs under xdotool (test harness, not engine).

# Deep run through `debug_cmd` (2026-12-05, `ko/native-deep`)

The debug socket of the DESIGN is not in `ko-2026.4` (see `docs/korean/debug-cmd.md`); a 300-line FIFO channel, `configure --enable-debug-cmd`, `debug_cmd=<fifo>`, replaces what the verification needs:
key and mouse events injected into the event queue, OS-IME syllables (`ime`), the Han/Yeong toggle (`custom 1`), `save`/`load` through the engine, and a PNG of the backend screen. Build `~/work/tmp/nat-deep`
(`ko-2026.4` at `807824c9788` + the channel), driver `native-verify/ddrive.sh`. Pictures: `~/work/tmp/ko-screenshots/deep-<game>-*.png`, each opened with the viewer.

| Item | Result | Evidence |
|---|---|---|
| Channel works: keys, shot | KQ4: quiz screen, Return passes it, title | `deep-kq4-a.png`, `deep-kq4-b.png` |
| **Save + load, Korean up before and after, SCUMM S2** | **MI1**: saved with the line `제 이름은 가이브러시 스립우드...` up; 14 s later another line; `load` -> back in the saved scene, the lines are drawn again in AA (`그렇게 등 뒤에서 살금살금 ...`). **DOTT**: save, Laverne moves, load -> the saved room. **MI2**: saved at the intro (monkeys), later line `어서 썩 나가지 못해!`, load -> the saved frame | `deep-mi1-sl-pre/mid/post.png`, `deep-dott-sl-*.png`, `deep-mi2-sl-*.png` |
| Save + load, AGI | LSL1 AGI: `save 1` ok; a second process with `--save-slot=1` shows the same street scene and the Korean status line `점수: 0 / 222 소리: 켜짐` | `deep-lsl1agi-sv-0.png` -> `deep-lsl1agi-ld-1.png`, `-ld-2.png` |
| Save + load, SCI | **not reachable by the channel**: `canSaveGameStateCurrently` is false (`SciEngine`: `canSaveFromGMM()`, false for SCI0/early SCI1 games, and not while a box is up): KQ4, LB2, QFG2, LSL2 answered `refused`. The games' own save dialog (F5/F7 or the ESC menu) was not reached: F5 is also ScummVM's global save key and did nothing visible in KQ4 | `deep-kq4-f5-*.png` (no dialog) |
| Parser, Korean input (IME path) | KQ4: `ime 보`, `ime 다`, Return -> the room description in Korean (`동쪽에서 흘러온 강이 눈앞의 푸른 바다로 흘러든다 ...`); LSL2: `보` -> the Korean look text | `deep-kq4-sl-text.png`, `deep-lsl2-pr-ko1.png` |
| Parser, English input (composer off with `custom 1`) | KQ4 and LSL2: `look` typed and accepted, the Korean room text answers | `deep-kq4-pr-en0/en1.png`, `deep-lsl2-pr-en0/en1.png` |
| Parser after toggling back to Korean | KQ4: the prompt shows `다다`-like text and the game answers `무슨 말인지 분명하지 않다`; LSL2 keeps `보`. The first or second syllable after a toggle may be lost; not investigated further (a candidate bug: composer state after `custom 1` twice) | `deep-kq4-pr-ko0/ko1.png`, `deep-lsl2-pr-ko0/ko1.png` |
| Parser prompts of KQ1, LSL1 EGA/VGA, QFG1/QFG2, LB1/LB2, PQ2 | **not reached**: no script was written to get them past their menus/quizzes (LSL1's age quiz, KQ1's prologue, the QFG character screens); only KQ4 and LSL2 were taken to the prompt | - |
| S2 verbs and sentence line | **MI1**: after the intro the Korean verb grid (`열기 닫기 밀기 당기기 / 걸어가기 가지기 대화하기 주기 / 사용하기 관찰하기 켜기 끄기`) and the sentence line `걸어가기` in the lower third; **MI2** (`--boot-param=33`): verbs `주기 가지기 사용하기 열기 관찰하기 밀기 닫기 대화하기 당기기`, a Korean dialogue line at the top, four frames | `deep-mi1-verbs-a/b.png`, `deep-mi2-r33-a..d.png` |
| MI2 room 33 palette cycling | room 33 (via `--boot-param=33`) drew correctly with verbs and dialogue; no palette cycling was distinguishable in four frames three seconds apart (the room's water/animation is static in those frames) | `deep-mi2-r33-*.png` |
| Loom | CD-audio pop-up, Return, level menu (`표준레벨 연습레벨 전문가레벨`), click on `표준레벨` (backend coordinates 320,142) -> the LucasArts logo, the LOOM title, the first landscape. The distaff and dialogue were not reached in the 60 s scripted | `deep-loom-a..e.png` |
| MM, Zak, Indy 3 (S2 off, S1 path) | Korean lines at 1x in the game font on the 320-wide frames (Zak `50년 전 ...`, Indy 3 dialogue) | `deep-mm-*`, `deep-zak-*`, `deep-indy3-*` |
| DOTT newspaper headlines (`_blitAlso`), scroll and dissolve transitions with text, a scrolled room with `drawString` text, saving with a line up (SCI), language switch | **not reached**: no known room number or script for the first (a `--boot-param` guess was not made), no scripted play long enough for the others; `language=en` needs a second target | - |

New findings: SCI `save` through the engine is refused in every SCI game tried (design of `canSaveFromGMM`); coordinates for injected mouse events must be backend pixels (a click at game coordinates in MI2 and Loom did nothing).
`--enable-text-console` blocks the game on stdin when a restore fails (`Restoring gamestate failed!` -> `debug>`): do not combine it with scripted loads.

## Follow-up (2026-12-06)

**The composer bug (found, fixed `ebf8fd53f1a`).** `ime 보다` (both syllables injected in one poll) typed `다다` in the KQ4 prompt, `ime 보` + one second + `ime 다` typed `보다`. Cause: not the channel but the SCI edit control: it read one
global "last OS-IME syllable" (`EventManager::lastOsImeKey`, set when a surrogate key was dequeued) when it adopted the prompt's first key; with a second syllable already dequeued the first key got the second
syllable. Any real OS input method that commits a word (several syllables at once) triggers it. Also, a real `x` typed after an IME syllable could be replaced by the stale syllable (the surrogate key is `x`).
Fix: a queue of the syllables of the surrogate keys taken, consumed in order by `adopt` and `key` (`OsImeQueue`, `adoptWantsKey`; a real `x` pushes 0). Tests: `SciKoreanInputTestSuite` +3 (two syllables together, a real x, queue limit).
After the fix `ime 보다` types `보다` (`deep-kq4-ime-fast-0.png`; slow: `deep-kq4-ime-slow-0.png`). The toggle itself (`custom 1`) was never at fault.

| Item | Result | Evidence |
|---|---|---|
| **SCI save + load with the game's own dialogs** | **KQ4**: ESC opens the SCI menu bar (`파일 동작 속도 소리`; `파일`: `저장 F5`, `불러오기 F7`, `재시작 F9`, `종료`; `deep-kq4-menu-*`, `deep-kq4-rt-menu.png`); Return on `저장` opens **ScummVM's own save grid dialog on the overlay** (that is why F5, which ScummVM binds to its own save, showed nothing and why plain screen dumps missed it). `shot` now writes the overlay. A click on the `New Save` tile opens `Enter a description`; the Korean name `시험` typed with `ime`; `kq4.001` is written. Rosella walked left, then 파일/불러오기 and a click on the saved tile restored her to the saved place (frame difference to the saved frame 376 px, to the moved frame 2,344 px); Korean parser text before and after (`보다` -> the room description) | `deep-kq4-rt-pre/moved/load1/load2/post.png`, `deep-kq4-gs-1..3.png` |
| SCI save with a line up | refused by design (message box up, `canSaveFromGMM`); the SCI save is the same dialog, not tried with a box up | - |
| **Parser Korean and English, KQ1** | click on `게임시작` starts the game (Return on the title menu did not); `ime 보다` -> `에드워드 왕의 성 바깥에 서 있다. 성은 큰 뱀으로 가득찬 해자로 둘러쌓여 있다.`; `custom 1`, `text look` -> the same description | `deep-kq1-st-ko.png`, `deep-kq1-st-en.png` |
| Parser, KQ4, LSL2 | as before; KQ4 `보다` now works with the fast IME path (the earlier `무슨 말인지 분명하지 않다` was the bug above) | `deep-kq4-ime-fast-0.png` |
| LB2 | point-and-click: Returns pass the ACT 1 card and the Colonel's/Laura's talking-head scenes; no parser | `deep-lb2-pp-*.png` |
| PQ2 | the intro narration box in Korean appears; typed text goes to the game's intro, parser prompt not reached | `deep-pq2-pp-ko.png` |
| QFG1, QFG1 EGA, QFG2, LB1 | Returns stay in the menu/intro (`Introduction` plays the volcano intro in QFG2); the hero creation and the character screens were not scripted | `deep-qfg2-pp-*.png` |
| LSL1 EGA / VGA | the scripted run stalled after the age-quiz screens (the game stopped polling the FIFO and the driver hung; the VGA run shows the intro animation at 14 s) | `deep-lsl1vga-q.png` |
| Language switch | KQ4 with `language=en`: the original English quiz and title dialog, original font; `language=ko` as before | `deep-kq4-lang-en0/en1.png` |
| `shot` of the GUI overlay | done (`ok overlay`) | `deep-kq4-gs-*.png` |
| Not attempted / not reached | DOTT newspaper headlines (`_blitAlso`: no known room), scroll and dissolve transitions with text, a scrolled room with `drawString`, Loom distaff and dialogue, the k16said-style judging of several commands per game | - |

## Review fixes and the DOTT room scan (2026-12-06)

Fixes after the review (`71600cea279`, `ae3d66083f2`): the SCI edit control now reads the NEWEST OS-IME syllables (the key that opened the prompt and the key it was handed), drops older ones (keys the script took in a message box,
a cutscene, a press-a-key screen) and `flushEvents` clears the queue; `KoreanEditLine::process` is the control's one call and the tests drive it with the same `keyTaken` calls as `EventManager` (scenarios S1-S8, and the mutants
"`text != _last` removed" and "a real x is not pushed" are killed; 23 tests in `SciKoreanInputTestSuite`). Real KQ4, native: a syllable typed while a message box is up (`ime 가`), a real `x` that closed the box (`key x`), three syllables
(`ime 가나라`), then `ime 보` + `ime 다` all give `보다` (`deep-kq4-s4/s5/s6.png`). debug_cmd hardening, configure and `make test` fixes: `docs/korean/debug-cmd.md`; host `make test` passes with and without `--enable-debug-cmd` and
under ASan+UBSan (`-fsanitize=address,undefined -fno-sanitize=vptr`); in the default build `debug-cmd.o` has no symbols. (`USE_CLOUD` + debug_cmd was fixed by reading only: no libcurl here.)

DOTT: `--boot-param=N` starts room N; the 81 rooms that exist between 1 and 90 were dumped (`deep-dott-rooms-1-41.png`, `deep-dott-rooms-42-90.png`, script `native-verify/scan.sh`). **Room 68 is the newspaper (`THE SUNDRY TIMES`)**; started
directly it shows the empty front page and stays so for 32 s (`deep-dott-news-1..8.png`): the headline text is printed by the caller's script with `printString(1)` (`a == 1`, v6, `no_talk_anim` false: `_blitAlso`, `string.cpp:1525-1545`), so it needs the variables of
the cutscene that calls the room. `descumm` from scummvm-tools was built (`~/work/tmp/svtools/descumm`) but it reads one script resource, not the `.001` bundle, so the calling script was not extracted. The same `a == 1` path draws the large intro
titles of DOTT (`정복을!!!` in the DOS S2 run `v3run-dott-pentium2-d.png` of round 16), so the code path is seen in S2; the newspaper itself is **not reached**. MI2 room 33, Loom distaff and the transitions were not continued after the review fixes.
