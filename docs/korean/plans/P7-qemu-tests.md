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
- Not covered: 86Box (chipset-level DMA/IRQ behaviour, SB Pro/SB2), real hardware (see the UNVERIFIED-ON-HARDWARE list), the
  rounds 11 to 13 builds (SDL3 patches 0023 to 0025): re-run T3/T4 with a rebuilt package.
