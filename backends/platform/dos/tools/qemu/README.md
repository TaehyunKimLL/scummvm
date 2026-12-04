# QEMU test rig for the DOS port

Boots FreeDOS 1.4 (LiteUSB image, `FD14LITE.img`, SHA-256 `857dcd2e...338b`, from ibiblio's FreeDOS 1.4 distribution) in
`qemu-system-i386` with a chosen CPU, an SB16 (IRQ 5, DMA 1/5), optionally an OPL (`-device adlib`), VGA std (VBE), and the
package folder as a second IDE drive (`-drive file=fat:rw:share`). The scripts press the installer's keys by waiting for known
screens (`refs/*.png`), leave the installer to the DOS prompt and run a batch file from `D:`. Screenshots and the
files the DOS side writes (in `share/`) are the results.

Files expect the base directory `~/work/tmp/dos-test-qemu` (`fd14/FD14LITE.img` unzipped, `refs/`, `share/`, `work/`; copy the scripts
and `refs/` there). `QBASE=<dir>` runs a second, independent instance (own `work/`, own monitor socket and PID file: `run-qemu.sh`
writes `work/qemu.pid`, `boot.sh` stops only its own QEMU), so two runs can go in parallel.

- `run-qemu.sh CPU [qemu args]`, `drive.sh CPU TAG "DOS command" WAIT [qemu args]`, `shot.py`, `waitscr.py`
- `T1.BAT`: CPUID probe + MMXB (`MMXB.EXE`) with and without `SET 387=N` (software FPU)
- `T2.BAT` + `emtrap.c`: executes an MMX instruction with `_8087 == 0` (libemu)
- `T3.BAT`/`T4.BAT`: PLAY --install and a KQ1 Korean run (T4 with `BLASTER`)

Games (round 14, results in the doc):

- `mkshare.sh GAME PACKDIR`: `share-GAME` = a copy of the staged package (`$STAGE`) + the pack folder; `boot.sh CPU TAG` boots to the `D:`
  prompt (`SHARE=share-GAME`); `qtgame.py GAME PACKDIR ID CPU "PLAY args" "STEPS"` does the whole run: boot, `PLAY --install`,
  `PLAY ID -d1 args`, STEPS (`wN` wait, `sNAME` screenshot into `work/` and `~/work/tmp/ko-screenshots/qemu-GAME-CPU-NAME.png`, `kKEY`,
  `tTEXT`, `mDXxDY` mouse move, `b` click), then the `scummvm.log` copy `work/GAME-CPU.log`. `games.tsv` + `qtbatch.sh CPU STEPS [game...]` run
  them all; `qtlog.py LOG...` summarises logs (audio, OPL, mode, first-frame `dpmi_free`, warnings).
- DOSBox-X counterparts: `dbxgame.sh` (one frame), `dbxseries.sh` (a frame series), `dbxbatch.sh` (every game of `games.tsv`; the loop's stdin
  must be `/dev/null`: ffmpeg eats it).
- Font check: `mkfontmaps.py KODIR [CASE...]` writes version 3 maps (cases F1-F8, G1-G3, F6C-F8C) and copies their faces from
  svf-fonts-open; `fontbatch.sh` / `fontdbx.sh` run `CASE:render_target[:extra]` combinations on QEMU / DOSBox-X;
  `fontgallery.py` builds the four-panel comparison pictures. A vvfat share must not see a file rewritten by the guest: every run
  has its own share folder and short, fresh output names (`i.txt`, `p.txt`).

Results: `docs/korean/plans/P7-qemu-tests.md`. QEMU runs TCG at host speed: timings mean nothing; only behaviour does.
