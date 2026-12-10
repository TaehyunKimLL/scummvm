# Inputs of the AA goldens (reproducible, not scratch dirs)

The goldens were recorded by `agi_golden.py record --aa` from the engine under test: they pin REGRESSIONS (what the code drew when they were
recorded), they do not prove the anti-aliased text is correct. Correctness of the blend and the cells rests on the unit tests
(`test/engines/agi/rgb_screen.h`); the AA goldens were compared once against the independently recorded CLUT8 goldens (differences only
inside Hangul glyph cells of text rows, no picture pixel, no stale cell).

`MANIFEST.tsv` (`#input` rows) holds the sha256 of every input; `check --aa` refuses to compare when one differs ("INPUT CHANGED").
Where they come from:

- Game pack (`--game .../GAMES/LSL1AGI`): the LSL1 AGI pack built by harness `dos/release` at commit `1d01b54` ("T18: LSL1 AGI map pair"),
  `python3 build_agi_lsl1.py --work WORK --suffix dry` (needs the AGI game files and the Korean translation of the harness); the files that
  matter: `ko/hiresvf.map` (43721922c544..., the `[font:rgb]` chain `spoq16aq,spoqb16j,fb`), `ko/hiresbit.map` (93a0f53a557d..., `[font:clut8]`
  `diygb16q,diygb16j,fb`), `ko/SPOQ16AQ.SVF` (a06a17c562f0...), `ko/DIYGB16Q.SVF` (c7a1c8adeb2f...), `ko/agi-ko.dat`, `ko/agi-ko.str`, `VOL.*`.
- Data folder (`--data`): the shared faces named with `data:` by those chains, from the bitmap font pack KO2 of the same round
  (`scummvm-fonts-bitmap-ko2-*-dry`: `SPOQB16J.SVF` e8d405dd57f1..., `DIYGB16J.SVF` 2d15ddcf3a3e...) and the engine data
  `hires_text/NEODG16A.SVF` (ed5771be5ca5..., `dists/engine-data/hires_text/` of this tree), plus `ENCODING.DAT`.
  Put them in one folder with those names (and `hires_text/` as in `dists/engine-data/`).
- Full hashes: the `#input` rows of `MANIFEST.tsv`.
