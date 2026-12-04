# QEMU test rig for the DOS port

Boots FreeDOS 1.4 (LiteUSB image, `FD14LITE.img`, SHA-256 `857dcd2e...338b`, from ibiblio's FreeDOS 1.4 distribution) in
`qemu-system-i386` with a chosen CPU, an SB16 (IRQ 5, DMA 1/5), optionally an OPL (`-device adlib`), VGA std (VBE), and the
package folder as a second IDE drive (`-drive file=fat:rw:share`). The scripts press the installer's keys by waiting for known
screens (`refs/*.png`), leave the installer to the DOS prompt and run a batch file from `D:`. Screenshots and the
files the DOS side writes (in `share/`) are the results.

Files expect the base directory `~/work/tmp/dos-test-qemu` (`fd14/FD14LITE.img` unzipped, `share/`, `work/`).

- `run-qemu.sh CPU [qemu args]`, `drive.sh CPU TAG "DOS command" WAIT [qemu args]`, `shot.py`, `waitscr.py`
- `T1.BAT`: CPUID probe + MMXB (`MMXB.EXE`) with and without `SET 387=N` (software FPU)
- `T2.BAT` + `emtrap.c`: executes an MMX instruction with `_8087 == 0` (libemu)
- `T3.BAT`/`T4.BAT`: PLAY --install and a KQ1 Korean run (T4 with `BLASTER`)

Results: `docs/korean/plans/P7-qemu-tests.md`. QEMU runs TCG at host speed: timings mean nothing; only behaviour does.
