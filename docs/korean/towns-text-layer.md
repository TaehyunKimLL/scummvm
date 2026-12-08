# Hi-res Korean text on FM-Towns v3 (Loom): the text-layer route

Branch `ko-2026.4-towns-text` (from `ko-2026.4` `50fd3eb369b`). Status: prototype, native-verified on Loom FM-Towns (Korean), 2026-12-08.

## What it does

`HiResS2::eligible()` accepts SCUMM v3 FM-Towns (`usesTextLayer()`). `ScummEngine::setupHiResText()` then loads the same hires_text map/face machinery as the DOS v4-v6 route
(`hires_text_*` keys, `HIRESVF.MAP`/`HIRESBIT.MAP`, engine qualifier `scumm`, `[font.N]` = SCUMM charset id), restricted to **1 bpp (clut8) faces**, sets
`_textSurfaceMultiplier = 2` and stays in "text-layer mode" (`ScummHiResText::isTextLayer()`):

- the engine's own FM-Towns dual layer does the composition (the Japanese text works the same way): `TownsScreen` layer 0 = graphics scaled 2x, layer 1 = the 640x480
  16-colour text layer = `_textSurface`; no composite, no glyph cells, no RGB screen switch (`hiResDrawStrip`, `hiResCopyRect`, `hiResScreenReady`, `hiResSetPalette`,
  `hiResUpdateCursor`, `hiResSaveGUI` return at once in this mode);
- `CharsetRendererV3::printChar()` (the Towns Korean branch) asks `drawHiResCharV3()`: a face's glyph is rendered by `ScummHiResText::renderGlyph()` at 2x into the text
  layer (foreground = the charset colour, shadow = 0x88 like the Japanese text); characters no face draws (map `range.* = original`, Latin left to the game) are the game's own 1x
  glyph doubled (`drawBits1Doubled`). Advance and line layout stay the game's 1x metrics; the glyph box is the game's cell x 2.
- the engine asks for a **640x480 16 bit** screen (`Setting 640 x 480` in the log); this is what a DOS backend must provide for this game (the Japanese Towns text asks for the same).
- No map/face found (`hires_text=false`, no `HIRES*.MAP`, no `data:` default): `_hiResText` stays null, `_textSurfaceMultiplier` 1, the 9x9 `korean00.fnt` path as before
  (320x240 screen).

## Keys and files the DOS pack must use

Same as every other SCUMM pack (`harness/dos/release/maps-v3.md`): `[map] version=3`, `[render] scale=2`, `[fonts]` faces, `[font.N]` per charset. Loom Towns uses charsets 0 and 6
(the original hi-res fonts were `hr00.fnt`, `hr06.fnt`). A map for the clut8 route (prototype, face from `dists/svf-fonts-open/svf/dos`, not a shipped assignment):

```
[map]
version=3
[render]
scale=2
blend=off
[fonts]
f16=NEODG16.SVF
[font]
missing=u+25a1
range.basic-latin=same
advance.basic-latin=font
range.u+0001-u+001f=original
[font.0]
face=f16
[font.6]
face=f16
```

Name it `HIRESBIT.MAP` beside the game (or point `hires_text_map=` at it); the face may be a `data:` path. The old `HIRESTXT.MAP` (version 2, 18x18 `hr*.fnt`) is not read. In a pack
whose map carries `:rgb` sections, the engine forces the `clut8` target here (`offeredTargets` = clut8 only), so the map needs `[font.N:clut8]` sections or 1 bpp faces.

## Not done (see the report)

- v5 FM-Towns (`CharsetRendererTownsClassic`: MI1/MI2/Indy 4 Towns) is not routed; it draws into the same `_textSurface` and would use the Classic seam with the same text-layer flag.
- `align=game` (needs the charset baseline: `hiResGameBaseline()` is Classic-only) is treated as centred; `cell=`/`advance=` keys work as in S2.
- The distaff/draft area, verbs and the sentence line were not reached in the native run (the game shows them only after the distaff is taken); they use the same `printChar()` seam.
- Other v3 platforms (DOS EGA/VGA, Mac, Amiga, Atari ST, PC-Engine): `CharsetRendererV3` has no composite seam; `eligible()` keeps them false (unit tests pin that).
