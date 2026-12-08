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

## Execution platforms (backends): what the Towns text-layer route needs

Needs: `initGraphics(640, 480, tryModes)` with at least one **2-byte format without alpha** in `getSupportedFormats()` (`scumm.cpp` ~1500: otherwise `kUnsupportedColorMode`; this is the
upstream Towns requirement, the same with or without hi-res text, at 320x240 too), and a backend that shows a 640x480 screen unscaled or scaled by itself. The hi-res faces are 1 bpp
whatever the screen's format is, so `render_target` does not matter to the text.

| Backend | Offers 16 bit w/o alpha | 640x480 | Status |
|---|---|---|---|
| Linux SDL, `surfacesdl` (also Windows/macOS/Emscripten SDL builds) | yes: hardware format plus RGB565, RGB555, XRGB1555 (`detectSupportedFormats`) | yes | **run here**: works (RGB555 given), also with `--aspect-ratio` (aspect correction does not touch 480-line screens) |
| Linux SDL, `opengl` (also Android, iOS, macOS GL) | RGB565/BGR565 (the RGBA5551/4444 have alpha and are filtered out; the engine takes RGB565, `calc16BitColor` follows the format) | yes | **run here** (software GL under Xvfb): works, colours and text right, screen 640x480 bpp 16 |
| DOS (`DosGraphicsManager`) | only if the mode table has the format at the asked size and `render_target` is not clut8: `DOS::supportedFormats()` returns **CLUT8 alone for `render_target=clut8`, and the DOS platform default is `clut8`** (`hires_options.cpp:50`) | needs an exact 640x480 RGB565/XRGB1555 VESA mode (the 6/5 line-repeat fallback is for 400-line modes) | **would fail** with `kUnsupportedColorMode` unless the pack's INI sets `render_target=rgb565` (or rgb555) for this game; not run (dos240 agent's) |
| libretro | RGBA8888, RGB565, RGB555 | yes | by source: should work; not run |
| 3DS, Wii, Dreamcast | RGB565 offered | their screens are smaller than 640x480; the port scales | by source only; not run |
| Nintendo DS | ABGR1555 (alpha bit) and CLUT8 only | no | cannot run Towns games (no alpha-free 16 bit): unchanged |
| PSP, N64, others | `getSupportedPixelFormats()` / not read in detail | | not examined |

No engine or backend change was needed for the Linux/OpenGL/SDL backends. Open points not tested: the mouse cursor at 640x480 (`hiResUpdateCursor` stays out of the way in this mode, upstream's Towns cursor is used),
the GUI overlay with a 640x480 game on small screens, the ScummVM screenshot key.
