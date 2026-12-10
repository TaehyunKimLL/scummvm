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

## Second deep run (2026-12-06, `ko/native-deep2`, engine `929985d76db`)

Build `~/work/tmp/nat-deep2` (debug, `--enable-debug-cmd`; `nat-deep4` the same with `--enable-text-console`, used for stdin debugger runs). Drivers: `native-verify/ddrive2.sh` (own Xvfb on :90-:99, retries the start,
`burst N PREFIX` = N shots in one write, `stdin TEXT` for the debugger prompt) and `ia.sh` (interactive: commands appended to a file). Pictures: `~/work/tmp/ko-screenshots/native2-*.png`, every one opened with the viewer.
No engine defect was found, so no code change; host `make test` was not re-run (no source change on this branch).

| Item | Result | Evidence |
|---|---|---|
| 1 DOTT newspaper (`_blitAlso`) | **Reached; the cause was found later (see "DOTT newspaper, root cause" below).** Room 68 holds global script **147** (the whole newspaper: `loadRoom(68)`, `drawObject(726, local0)`, the seven headlines as `printText` strings with `color(35)` in charsets 7/4, then the spinning-paper actor and `delaySeconds(7)`). Started through the SCUMM debugger (`script 147 run 1`, local0 = 1; a local patch for the arguments, not committed). The opcode trace shows the six `printText` calls executed (45 glyphs to the back buffer), but no headline was visible at the end, with hi-res on and with `hires_text=false`. The first explanation (two-byte glyph drawn into the screen surface and erased by the imprint copy) was only part of it; the broken `색`/`물체` syllables seen here were an artifact of the debugger-started run, see below. | `native2-dott-news-script147-frames.png`, `-final.png`, `-final-hiresoff-3x.png` |
| 2 MI2 room 33 colour cycling + text | **Pass**, both render targets. `--boot-param=33` runs the room's own cutscene (the lottery wheel cycles): Korean lines (`...말리 시장님이 개최하시는 마디 그라 파티 초대장도 있고...`, `당첨되셨군요, 손님!`) stay crisp over the cycling background in RGB565 AA and in CLUT8 1 bpp (text pixels do not cycle). **Observation (CLUT8 only):** the `...` (code 0x5E, `range.u+005e=original` in the v3 map) is drawn as `^` in the 1 bpp preset and as three dots in the AA preset; the map comment says the old map remapped 0x5E to U+2026, the v3 conversion kept `original` (harness data, not engine). | `native2-mi2-r33-textstrips-rgb.png`, `-textstrips-clut8.png`, `-ellipsis-clut8-3x.png`, `-ellipsis-rgb-3x.png` |
| 3 Loom distaff + dialogue | **Dialogue pass, distaff not reached.** After the level menu the opening plays: the Bobbin dialogue (`당신의 열일곱번째 해가 밝아오고 있어요.`, `지팡이 끝에 ...`, `마을로 내려가 봐야지.`) is legible, centred, the English `Press F8 to toggle text on screen ON/OFF` banner is the game's own. The distaff is drawn only after the hero gets it (several minutes of play); not reached. | `native2-loom-dialogue-g12.png`, `-g14.png` |
| 4 Transitions with text (fade/iris/dissolve), S1 and S2 | **Not captured.** MI1 intro (credits over scene cuts), MM (S1) and DOTT lobby were captured with `burst` (about one shot per engine poll, 200 shots in 5 s): every change was a single-frame cut, no intermediate effect frame was seen (the effect loops either do not poll or were not hit). Needs a scripted play to a real room change with a line up. | - |
| 5 Scrolled room, text | **Pass (one short line).** DOTT hotel lobby (a 488 px room): the camera scrolled right as the hero walked; the line `음…` drawn at the actor in the scrolled view in the right place; verbs and the sentence line fine. | `native2-dott-scrolled-text.png`, `-scrolled-walk.png` |
| 6 SCI parser through the OS-IME path | **KQ1 pass**: `주위를 둘러봐` -> room description, `성을 봐`, `단검을 가져` -> `그렇게 할 수 없다`, unknown word echoed `"바보같은말"에 대해 또다른 단어를 찾도록 시도해 보세요`; **LSL2 pass** (`주위를 둘러봐`, `나를 봐`, `문을 열어` -> `주머니를 뒤지니...`, unknown word answered; `소지품` -> `Your leisure suit is empty!` and the status line `Score: 0 of 500 Rank: Novice` are **English** script strings, by design of the pack as for SQ4); **PQ2 pass** (copy-protection room passes with Return; `차에서 내려` -> `알았다.` -> room 1; `주위를 둘러봐`, `소지품` -> `가진 것... 머니 클립.`; `소지품 봐` is **not** inventory, as k16said already listed: nomatch); **QFG2 pass** (new hero by clicks, Korean name `용사용감` typed with `ime`; `둘러봐`, `술을 봐`, `샤민에게 말을 걸어` -> dialogue `샤민: ...`, unknown words answered); **QFG1 EGA pass** (menu `소개 / 새 영웅 시작 / 모험 계속`; `둘러봐`, `보안관에게 말해` -> sheriff dialogue, unknown word; `바바 야가에 대해 물어봐` -> `모험에 행운을 빌지, 용감한용사바바 야가에 대해 물어봐.`: the hero name and the typed text are glued without a space, a translation-template issue to review, not an input-path fault). **QFG1 VGA**: reached only the class-selection statues (the statue clicks did not select reliably in the scripted run), parser not reached. **LB1**: not reached (the opening clue-sheet puzzle needs the answer from engine state, see `runs/walk/lbtoilet.py`). **SQ4, LB2**: icon-driven, no typed parser. | `native2-kq1-parser*.png`, `native2-lsl2-parser*.png`, `native2-pq2-*.png`, `native2-qfg2-*.png`, `native2-qfg1ega-*.png` |

Other findings:

- **Start-up race (harness, upstream):** with `--gfx-mode=surfacesdl` given on the command line the process sometimes dies at start with `SDL_BlitSurface failed: Parameter 'src' is invalid!` (gdb: `SurfaceSdlGraphicsManager::internUpdateScreen` <- `endGFXTransaction` <- `scummvm_main` `main.cpp:604`). `_cursorNeedsRedraw` is set by a pointer event from the X server before the first `_screen` exists; the error dialog (a forked `scummvm`) then hangs the run. Seen about 1 in 3 runs, in old and new builds, any game: not a Korean/debug_cmd change; `ddrive2.sh` probes with `echo` and restarts.
- KQ1 box text: the full stop `.` is drawn as a small dot about 2 px above the baseline in the 1 bpp face (`native2-kq1-period-4x.png`); face data, not engine.
- MI2 sentence line shows `챗바퀴` (probably `쳇바퀴`) for the wheel object (`native2-mi2-r33-rgb-0.png`): translation data.
- Leftover processes of earlier rounds (about 70 `nat-deep/scummvm` instances from 2026-12-05, parked in an error dialog) are still on the host; not touched.

### DOTT newspaper, root cause (2026-12-06)

Script 147 started from the debugger runs its first slice outside the main loop; the headlines (`printText`, `a == 1`, so `_blitAlso`) are drawn with every character as a two-byte glyph. **Cause (ours, shared with
upstream's CJK path):** `CharsetRendererClassic::printCharIntern` with `_blitAlso` draws a two-byte glyph with `drawBits1()` into the SCREEN surface it was given (`dstSurface = *vs`), then copies the back buffer
over the screen rectangle to "imprint" it, which erases the glyph again (one-byte glyphs use `drawBitsN(..., dstPtr = back)` and survive). Measured with a pixel count of the headline box after the print: 0 differing
pixels in back and front without the fix, 4,704 with it, in the original path (`hires_text=false`) and with hi-res on (the hi-res hook compares the screen before and after `printCharIntern`, so it saw no change either).
Fix: draw the glyph into the back buffer, and copy its stroke margin (2 left/right, 1 above, 2 below) as well. Pictures: `native2-dott-newspaper-fix-vs-bug.png` (hi-res on fixed / unfixed / original path fixed),
`native2-dott-newspaper-padded-on-off.png`. Not covered: in the debugger-started run the room's entry script (`setScreen`) ran after the text in the same frame and a full redraw wiped it again, so the headline is only
seen with a temporary local switch that suppressed that redraw; the real game's order (script slot of the caller) was not reproduced. Remaining oddities in the headline pictures: a few syllables are partly drawn
(`색` as `ㅅ,`, `물체` as `솔ㅣ`) in both render modes, and with hi-res on some glyphs are the bold game glyph, others the face: not investigated (font data or cell matching).

Follow-up: the dirty rect of a two-byte `_blitAlso` glyph now includes the stroke margin.

**Verified outcome (supersedes the earlier "partial syllables, not investigated" note).** The partly drawn `색` (as `ㅅ,`) and `물체` (as `솔ㅣ`) were **not** a font, code-mapping or `drawBits1Kor` defect
(`KOREAN07.FNT` holds complete glyphs) and not "partial syllables" in the glyph data: they were an artifact of the debugger-started run, in which the spinning-paper actor's page strips are redrawn from the room
image after the print and erased the imprint strip by strip. The real bug was in our `HiResCellStore`: for `_blitAlso` text (imprinted into the room's back buffer) the hi-res cell of a glyph was **dropped when
something covered it**, so when the cover went away the glyph was gone or half there. Fixed by two commits:

- `20a9c8d140a` "SCUMM: Keep the hi-res cell of an imprinted (_blitAlso) glyph while it is covered": the imprint cell is kept dormant instead of being dropped;
- `948d50642cf` "SCUMM: An imprint cell wakes only when all of its ink is back": a dormant cell wakes only when all of its ink pixels are back, not on one coincident pixel.

Unit tests pin both: `test_imprintedScreenCellSurvivesBeingCovered` and `test_erasedImprintCellIsNotWokenByOneCoincidentPixel`.

Still **unverified**: the real newspaper flow (script 147 started by its game caller, text printed after the draw frame and after the room's entry script, on the real game path rather than from the debugger), and the
same behaviour on the CLUT8 (1 bpp) render target; the checks so far are the unit tests and the debugger-started run.

## Towns Loom native verification (2026-12-08/09)

**Route.** FM-Towns Loom is SCUMM v3. Without a hi-res map the game takes the plain v3 path: the 9x9 `korean00.fnt` glyphs on a 320x240 screen. With a `HIRESBIT.MAP` (or `data:` default) the engine takes the
hi-res **text layer** route instead: faces rendered at 2x into the Towns 640x480 text layer, graphics scaled 2x underneath, no composite. Design, keys and backend requirements:
`docs/korean/towns-text-layer.md`.

**Music.** The Towns music is `Track*.fla` CD audio, played identically whichever `music_driver` is selected (the choice changes nothing audible for this game). A **0-byte `CDDA.SOU`** in the game folder silences it
(the file is the CD-audio index; an empty one means no tracks), which is the way to run the game without music.

**QEMU results (DOS engine, FreeDOS under QEMU, one instance at a time).** The Towns Loom 18px pack (`loomtwn-18px`) starts and shows the opening Korean text in the 18px face at 640x480 (the dialogue
`성역에서 최고의회가 너의 출두를 기다리고 있다.` and the cliff scene); the DOS engine built from `ko-2026.4` `b6f61152d46` (final build) repeated this, together with the VGA Loom pack (Korean level menu after the
CD-audio notice) and the KQ1 SCI pack (Korean title menu). Pictures: `~/work/tmp/ko-screenshots/dosfinal-*.png`, `townsloom-dos-18px-*.png`.

**Not checked:** the distaff (shown only after the hero takes it, several minutes of play), the verbs, the sentence line, and scrolled rooms with text; these use the same `CharsetRendererV3::printChar()` seam but
were not reached in any run.

## AGI RGB / AA path native verification (2026-12-09, E2-A4)

Engine `ko-2026.4-font-apply` (E2 A0-A3 + A4), pack = harness `font-apply` tip 1d01b54 (`~/work/tmp/font-apply-packs/new6`, LSL1 AGI with a `[font:rgb]` 2 bpp chain `spoq16aq,spoqb16j,fb` and a
`[font:clut8]` 1 bpp chain `diygb16q,diygb16j,fb`). Design, memory and guard: `docs/korean/agi-rgb.md`.

**Native (Xvfb, SDL surface, scale 1), `tools/korean/agi_golden.py gallery`**, targets clut8, auto, rgb565, rgb555 (all ran; run.log carries `AGI screen format` and `render target`) and rgb888 (the SDL
backend offers no 888 screen: the engine logs `for render target rgb565` and runs RGB565). Frames: status, menu, menu highlight, About, inventory, typed Hangul input line, reply box. Gallery sheets
`~/work/tmp/ko-screenshots/agirgb-*` (top 1 bpp clut8, bottom AA rgb565; `captions.txt`, served on :8766). Visual comparison: the AA face is bolder with grey edges on the diagonal and round strokes; the
layout (cells, menu, boxes, the highlight inversion) is identical; rgb555 equals rgb565 within 5-bit rounding (0 bytes differ by more than 8 in the menu frame); `auto` (render_target unset) first resolved to CLUT8 and showed the 1 bpp chain, which was a bug (G7 B1: the pick's `[render:clut8] blend=off` leaked into the target resolution, so the AA face was never the default); fixed, and the rerun `auto` frames (`agirgb-*-auto.png`) now run `AGI screen format RGB565@2 for render target rgb565` with the AA chain, matching the rgb565 AA goldens exactly (`check --aa --target auto`: PASS, both sets on attempt 1).
Title: not captured (the intro runs on the game's own clock; the title frames are marked `nondeterministic` in the guard).

**Guard**: `check --aa --target rgb565` passes (screens and typing, attempt 1 of 3) against 12 natively recorded AA goldens; the render_Block and drawDisplayRect hook-removal mutants fail it.
Greyed menu item: not reachable without playing; unit-tested only.

**DOS (QEMU 8.2.2 pentium2, FreeDOS, 16 MB, AGI.EXE built from the tip)**: the new pack runs on default CLUT8 (`DOS: mode 640x400 CLUT8`) and with `render_target=rgb565` in USER.INI
(on QEMU's std-vga `DOS: mode 640x480 RGB565@2 (line repeat from 640x400)`, `AGI screen format RGB565@2 ... RGB back buffer 500 KB, text cells 259 KB`); the old pack runs on CLUT8 (QEMU `-m 64`, 14.5 MB visible to the DPMI host, not 16 MB). Free memory (KB, `dpmi_free`) at AGI init:
old pack 7,008, new pack 7,052, new pack rgb565 5,868. Pictures `agirgb-dos-qemu-*-menu.png`.

**Not verified**: real hardware (QEMU TCG is no speed reference; the time to draw a menu or a text screen was not measured); an 8 MB machine; the pool's lazy page commit on another DPMI host;
`render_target=rgb888` on DOS (needs the backend's XRGB8888 opt-in) and on native SDL (not offered); a greyed menu item on screen; the real game's text screens other than the inventory.
