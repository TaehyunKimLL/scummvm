# Hi-res text map, version 3: the reference

Checked on 2026-12-05 against `ko-2026.4` at `4c2016f2e2f`, then updated for branch `ko/map-keys` (P8,
`docs/korean/plans/P8-map-keys.md`: `cell=`, `align=`, `scale=`/`hires_text_scale`, `advance=game` implemented; findings 1-3 and 5-7 fixed;
lines re-cited against that branch; P8 runs: `~/work/tmp/ko-screenshots/mapkeys-*.png`) (native Linux build, `--enable-engine=sci,scumm,agi`, USE_FREETYPE2 on,
Xvfb, SDL surface). Every statement cites the code (`file:line`) and says how it was checked: **code** (read), **mapcheck** (the host
program over the engine's own `HiResFontMap::load`, `harness/dos/release/mapcheck`, in the harness repo), **run** (the real engine with a
purpose-built map; screenshots `~/work/tmp/ko-screenshots/spec-*.png`). Section 7 lists what the code does not do that the spec
(DESIGN 5.2 item 6, P1) says: those are findings, not features.

Files: `graphics/hires_text/font_map.{h,cpp}` (parser), `id_plan.cpp` (per font id), `unicode_ranges.cpp` (`range.`/`advance.` spans),
`font_set.cpp` (faces, size, shift, missing, advance), `hires_options.cpp` (settings), `map_pick.cpp` (which map), `hires_files.cpp` (where a face is).

## 1. File format

- INI, UTF-8 (a BOM on line 1 is skipped, `font_map.cpp:146`), LF or CRLF. A line that starts with `;` or `#` is a comment; `;`/`#` after a space or tab ends a
  value (`stripComment`, `:98-106`). A `[section` line without `]`, or a `key=value` line before the first section or without `=`, **refuses the whole map**
  (`:154-160`, mapcheck: `a section line must end with ']'`). Keys are case-insensitive, values are trimmed; sections names are lower-cased.
- `[map] version=3` is mandatory (`:500-516`): version 2 -> `map version 2 is not read: set [map] version=3 and delete pixel=, gamma=, origin=, mirror=, [text], [shadow] and [glyphs]`;
  anything else -> `no [map] version=3: not a hi-res text map of this ScummVM`; both refuse the map. Other keys of `[map]` -> `unknown key`. (mapcheck, run: `Lbadver.MAP` -> default map used.)
- A warning never stops a map except the above; the key or section is ignored. Warnings read `NAME:line: message` (`Loader::warn`, `:66`).

## 2. Sections, qualifiers, merge order

Sections: `[map] [render] [layout] [fonts] [load] [preload] [font] [font.N]`. Any other name -> `unknown section [x]`; `[text] [shadow] [shadow.N] [glyphs] [glyphs.N]` ->
`[x] was removed in map version 3; delete it` (`:521-538`, mapcheck). `[font.N]`: N is digits only, 0..65535, else `[font.x]: the font id must be 0..65535`;
`[font.01]` is read as `[font.1]` and merges with it (`:117-128, :176-186`, mapcheck).

Qualifiers: `[S:q1:q2]`, at most one engine (`sci scumm agi`) and one target (`clut8 rgb`), in any order; a second of a kind or an unknown word ->
`unknown qualifier 'x' (sci, scumm, agi, clut8, rgb); section ignored` (`:162-176`, mapcheck: `[font:sci:agi]`, `[font:clut8:rgb]`, `[font:bogus]` ignored). `rgb` covers rgb565, rgb555 and rgb888;
`clut8` is the 8-bit screen (`targetQualifier`, `:373-387`).

Merge order of the sections that apply to one load (`select`, `:207-228`), least specific first, later keys replace earlier ones:

1. `[S]`  2. `[S:target]`  3. `[S:engine]`  4. `[S:engine:target]`

The engine qualifier is the caller's (`q.engine = "sci"`, `engines/sci/graphics/hirestext.cpp:70`; `scumm`: `engines/scumm/hires_text.cpp`; `agi`: resolved like SCI's since E2 (A1): `render_target` and the map's `[render] target` are honoured, `auto` is CLUT8 unless the map has an AA face and the backend offers RGB; the shipped AGI default on DOS is `clut8`; see `agi-rgb.md`).
`[map]` is selected with no qualifiers (`:500`), so `[map:sci]` is not read. The target qualifier comes from the **resolved** render target; a map is parsed twice: once without target
sections to pick the target, once with them (`loadTargetSections`, `sci/graphics/hirestext.cpp:105-117`). Runs: `Gq.MAP` (`[font:clut8] face=ter`, `[font:rgb] face=plb,neo`): `render_target=clut8` drew HTERM, rgb565/rgb555 drew Paperlogy;
`Kq.MAP` (`[font:sci]`/`[font:scumm]`/`[font:agi]`): SCI used the `sci` face, AGI the `agi` one; `Ag2.MAP` (`[font:agi]` and `[font:agi:clut8]`): the more specific won (`spec-lb1-Rclut8.png`, `spec-lsl1agi-Ag2.png`).

## 3. Keys

### `[render]` (`:539-566`)

| Key | Values | Default | Effect |
|---|---|---|---|
| `target` | `auto clut8 rgb565 rgb555 rgb888` | auto | the screen format wanted; the setting `render_target` beats it (`resolveRenderTarget`, `hires_options.cpp:395`) |
| `blend` | `auto on off` | auto | resolved against the map **without target sections** by SCI and AGI alike (`[render:rgb] blend=` is not consulted; `resolveBlend`, `:389`); `off`: AA coverage is thresholded (`composeMode`, `:425`) and `auto` target picks CLUT8 (`:405`); `hires_text_blend` beats it (`resolveBlend`, `:203`) |
| `scale` | `auto 1 2` | auto | text pixels per game pixel; the setting `hires_text_scale` beats it (`resolveScale`, `hires_options.cpp:431`; auto: 2 up to 320x240). SCI: 1 draws each face pixel as a game pixel (the chain factor doubled, `sci/graphics/hirestext.cpp:93`; run `Kscale1`: 2x glyphs, wider boxes); AGI and SCUMM draw at 2 only: `scale=1` warns once (`agi/hirestext.cpp:92`, `scumm/hires_text.cpp:94`; runs `Ascale1`, `Mscale1` = default) |
| `gamma`, `pixel` | - | - | removed: `'gamma' was removed in map version 3; delete it` |

### `[layout]` (`:569-587`)

`hangul=word|any` (the setting `hangul_break` beats it), `kinsoku=on|off|true|false`, `thai=...`; anything else `unknown key or value 'k=v'`. Used by SCI line breaking (`sci/graphics/text16.cpp:858`,
`hirestext.cpp` `_breakRules`) and by AGI (`_hangulAny`, `agi/hirestext.cpp:126-128`). Test `Rbreak` (`hangul_break=any`) gave no visible change on LB1's static screen (its lines fit).

### `[fonts]` (`:589-609`)

`name=value`: name is letters, digits, `_`, `-` and not `same`, `original`, `data`; value non-empty; else `'x' is not a face name (letters, digits, _ and -; not same, original, data)` (mapcheck).
A value is `data:<path>` (a data root, see 5), an absolute path (`/`, `\`, `X:`), or a path relative to the map's folder (`resolveFace`, `:408-420`). Names are case-insensitive. A name repeated in **one**
section warns `'x' repeats a face name of this section; the later line wins` (`:602-604`); a qualified section (`[fonts:clut8]`) replacing a name is silent, that is its purpose (P8, test `test_repeatedFaceName`).

### `[font]` and `[font.N]` (`parseScope`, `:262-367`; per id `compileIdPlan`, `id_plan.cpp:80-140`)

| Key | Values | Default | Effect (checked) |
|---|---|---|---|
| `face` | chain: names of `[fonts]` or file values, `,`-separated; `same`, `original` | none | faces tried in order per character; `original` = the game's own glyph, nothing after it is read (`entries after 'original' are ignored`); `same` = the enclosing chain (`[font]`'s) at that place, once (`'same' twice`); unknown name -> `unknown face name 'x'` (`:232-258`). `[font.N] face` is added **after** `[font]`'s only through `same`; otherwise it replaces it (`id_plan.cpp:102-106`). No face at all for an id: `font N: no face= names a face` (run `Lnoface`). A face twice in an id's chain (written so, through `same`, or two names of one file) warns `font N: face x is in the chain twice; the second is never used` (`a range chain` for a range's chain; `id_plan.cpp:126-136`) |
| `size` | 4..255 | 0 (face's own) | text px of the chain's tallest cell: the chain is scaled by `size x m / tallest cell` (m = 2 at `scale=1` in SCI, else 1), a fraction with numerator and denominator 1..16 (`chainFactor`, `placement.cpp`; `font_set.cpp:171-175`); else `font N: size=S cannot scale T px cells (num and den 1..16)`; outside 4..255 -> `size 'x' is not 4..255`. Run `A8 A16 A24 A32` on a 16 px face: half, same, 1.5x, 2x; `A7` (7/16) works, 7 on a 24 px face warns (`spec-lb1-A*.png`, `spec-kq1-Tsize7`) |
| `shift` | -32..32 | 0 | hi-res px added to the baseline after `align=` (`font_set.cpp:285`; `sci/graphics/hirestext.cpp:246`). Run `Cshp`/`Cshm`: down/up; `40` -> `shift '40' is not -32..32`, ignored |
| `cell` | `game glyph` | **glyph** (P8; what every engine drew before) | which box wins when the face's line and the engine's cell differ. `glyph`: the glyph is kept whole: SCI grows the line to `max(game, ceil(line / 2))` (with `align=game` also the game baseline plus the descent; `sci/graphics/hirestext.cpp:206-214`); AGI (16x16) and SCUMM S2 (2 x the charset's korean.fnt height) cannot grow their cell: a chain whose **ascent** is taller than the cell (or, AGI, whose widest cell is wider than 16) is scaled down to the largest fraction whose line fits; with `align=game` or `align=font` the test is on the **whole line** (ascent + descent) instead, because the baseline is pinned and `keepInside` cannot move a line taller than the cell (E1: MI1 charset 4 with `align=game` no longer cuts the Hangul bottom; `align=cell` keeps the ascent rule) (`needsFit`/`fitFactor`, `placement.cpp`; `font_set.cpp:176-191`; debug note `font N: a WxH px face line is scaled by p/q to fit the engine's 16x16 cell (cell=glyph)` (SCUMM: `... N px cell`)); with `align=cell` a chain that only overhangs with its descent keeps its size (the shipped SCUMM maps: unchanged). `game`: the engine's cell is kept and the face is cut to it (SCI: the game font's line height, ink cut to its rows; AGI/SCUMM: as before P8). Runs: `A24` (MARUS24A in AGI: fitted, whole) vs `A24game` (cut, the old fragments); `M24`/`M24game` the same in MI1; `K32` (SCI box grows) vs `Kcellgame` (12-row pitch, cut) (`mapkeys-agi-status.png`, `mapkeys-scumm-credits.png`, `mapkeys-Kcellgame-new-1.png`) |
| `align` | `game cell font` | **cell** (P8; what every engine drew before) | where the face's baseline goes in the cell (`baseline`, `placement.cpp`), then `shift`: `cell` the face's line centred (C division; SCUMM keeps its clamp at the box top); `font` the line top on the cell top; `game` the game font's baseline: the row under the ink of `H I E X Z 0` (most common), x 2 (SCI `GfxFont::getInkBottom`, AGI's 8x8 font `setGameFont`, SCUMM the charset's glyphs with their y offsets); unknown: centred. With `cell=glyph` the glyph stays inside the cell (SCI: a baseline above the ascent moves down to it; AGI/SCUMM `keepInside`). Runs `A12font`/`A12game`, `M12font`/`M12game`, `Kalignfont`/`Kaligngame` (`mapkeys-agi-status.png`, `mapkeys-sci-status.png`). Shipped maps with `align=game`: the `[font:clut8]` sections of the SCI packs (LB2, QFG1/QFG1EGA, QFG2, PQ2, LSL2, SQ4, Camelot, LSL1 font 19) and the bare `[font]` of their `hiresbit.map`: on CLUT8 their faces now sit on the game font's baseline (the RGB defaults are unchanged) |
| `missing` | `u+XXXX`, `0xXXXX`, `off` | off | a character no face of the chain has is drawn as this code point **when a face of the chain has it** (`font_set.cpp:234-239`); else nothing, and its advance is 0. Run `Fmiss` (MUNJO24 has U+25A1): boxes; `Fnomiss`/`Fnone`: the characters vanish (also spaces); `u+110000` -> `missing 'x' is not a code point or off` |
| `advance` | `font game cell` | font | `font` the face's, `cell` the chain's widest cell, `game` the game font's own advance of the character where the game font has a glyph for it, else the face's (`font_set.cpp:241-259`; `HiResOriginalFont::getAdvance` -1 = no glyph). SCI: the pen's travel (layout and line breaking follow; `SciGameFontMetrics`, `sci/graphics/hirestext.cpp:185-188`, `:234`; run `Kadvgame`: `0 of 158` in the game font's widths, `mapkeys-sci-status.png`). AGI and SCUMM keep the game's pen (fixed grid, upstream layout): the key sets the width the glyph is centred in, `game` = the whole cell, i.e. the glyph at the pen (runs `A12adv`, `M12adv`). Run `Dadvcell`: wide gaps |
| `range.<spec>` | `original`, `same`, or a face chain | - | a different chain for a span of code points (below) |
| `advance.<spec>` | `font game cell` | - | advance mode for a span |
| `pixel`, `mirror`, `origin`, `origin.x` | - | - | removed -> `'k' was removed in map version 3; delete it`; `colour`, anything else -> `unknown key 'k'` |

Scalars: `[font.N]` first, else `[font]` (`HIRES_PICK`, `id_plan.cpp:87-98`). Range and advance rules: spec grammar `basic-latin` (a block name of the table below), `wide` (the East Asian wide
characters), `u+XXXX`, `u+XXXX-u+YYYY` or `u+XXXX-YYYY` (`unicode_ranges.cpp:99-175`; `unknown range 'x'`, `malformed range 'x'`). A repeated span in one section: `'range.s' repeats a range of this section; the later line wins`;
a more specific section replaces the same span silently. Lookup per character: in `[font.N]` the narrowest span covering it, else in `[font]`, else the id's own chain (`id_plan.cpp:109-129`, `unicode_ranges.cpp:225-290`).
Block table (`:41-62`; note `basic-latin` is **U+0020-U+007E**: the control codes 1-31 and 0x7F are in no block, SCUMM maps name them with `range.u+0001-u+001f=original`): `latin-1 A0-FF`, `latin-ext-a 100-17F`,
`latin-ext-b 180-24F`, `thai 0E00-0E7F`, `hangul-jamo 1100-11FF`, `general-punctuation 2000-206F`, `letterlike 2100-214F`, `arrows 2190-21FF`, `geometric-shapes 25A0-25FF`, `cjk-symbols 3000-303F`, `hiragana`, `katakana`,
`hangul-compat-jamo 3130-318F`, `cjk-unified 4E00-9FFF`, `hangul-syllables AC00-D7A3`, `pua E000-F8FF`, `fullwidth-forms FF00-FFEF`, `box-drawing 2500-257F`, `misc-symbols 2600-26FF`.
Runs: `Eorig` (`range.basic-latin=original`): punctuation in the game's tiny glyphs; `Esame` = default (Latin from the id chain); `Echain` (`range.basic-latin=ter`): punctuation from HTERM (`spec-lb1-E*.png`).

`range.<spec>=` value forms: `original` (the game's glyph); `same` (the id chain); a chain, optionally ending in `original`; `same` inside a chain expands in place (`expand`, `id_plan.cpp:38-58`).

### `[load]` and `[preload]` (`:611-642`)

`[load] face=auto|whole|stream`: how the file is held (`font_set.cpp:58-65`); `lazy` -> `load 'lazy' is not auto, whole or stream`; a name `[fonts]` lacks -> `[load] names 'x', which [fonts] does not`. Without a rule: whole if the file is at most
`hires_text_whole_kb` KB (default 256; DOS registers 64, `backends/platform/dos/dos.cpp:238`), else streamed (1 KB blocks, 64 slots, `svfface.h:56-58`). No visible difference between whole and stream in runs `Jload Jstream Rwhole`.
`[preload] face=file.hot`: for a **streamed** face, the characters of the list (one UTF-8 text, lines starting `#` are comments, at most 64 KB and 64 glyphs, BOM ok) are read once when the face loads (`font_set.cpp:80-129`);
a missing list -> `preload NAME (path): not found` (run `Jpre`, shown as `Hi-res text, font 0: ...`).

## 4. Settings (`hires_options.cpp:49-110`, read once per engine start; `HiResOptions` defaults `:28`)

| Setting | Values | Default | Effect |
|---|---|---|---|
| `hires_text` | true/false/on/off | true | false: no hi-res text, `Hi-res text: off (hires_text=false ...)` |
| `hires_text_map` | a file name | unset | an explicit map (relative = the game folder, `ko/` first; `data:...`, absolute): it **replaces** the pick; not found -> `hires_text_map X: not found`, does not load -> `... does not load` + the warnings, a font value with no face on disk -> `hires_text_map X: face Y is missing` (`map_pick.cpp:93-99`, the same check as the pick); then the engine's map; empty -> no map |
| `hires_text_font` | `auto svf bitmap ttf` | auto | order of maps: the named kind first, then svf, bitmap (`hiResFontOrder`, `:139-149`); `HIRESVF.MAP`, `HIRESBIT.MAP`; `ttf` -> note `hires_text_font=ttf: this build draws no TrueType hi-res text` (**`HIRESTTF.MAP` is never read**, section 7); a bad value -> `hires_text_font 'x' is not auto, svf, bitmap or ttf; ignoring it` |
| `hires_text_scale` | auto 1 2 | auto | beats `[render] scale` (see there); bad value warns |
| `hires_text_blend` | auto on off | auto | beats `[render] blend` |
| `render_target` | auto clut8 rgb565 rgb555 rgb888 | auto (**DOS: clut8**) | beats `[render] target`; see below and "Platform defaults" |
| `hangul_break` | word any | word | beats `[layout] hangul` |
| `hires_text_log` | bool | false | AGI and SCUMM log each character a chain lacks once (`agi/hirestext.cpp:174`); SCI ignores it |
| `hires_text_whole_kb` | 0..16384 | 256 (DOS 64) | whole-or-stream limit; 0 streams everything |
| `hires_text_defaults` | file | `data:hires_text/defaults.ini` | the defaults file read instead of the shipped one; empty: none (the built-in rows); see "Platform defaults" |

Platform defaults (owner 2026-12-05): "DOS default is CLUT8; Windows and other platforms default to RGB565 or 32-bit with AA." They come from the **defaults file** (owner 2026-12-05, "기본값 파일 만든다"; `docs/korean/plans/P9-defaults-file.md`): `dists/engine-data/hires_text/defaults.ini`, read as `data:hires_text/defaults.ini` (extrapaths, then `DATA_PATH`, then SearchMan; DOS `DATA\HIRES_TE\DEFAULTS.INI`), sections `[platform]`, `[platform:engine]`, `[platform:engine:game]` (`*` or empty = any; game = game id or target name, so give a game row its engine: `[*:*:kq1sci]` would also hit a SCUMM target named `kq1sci`), keys = the settings of this table (others warn). The shipped file says `[dos] render_target=clut8` and `hires_text_whole_kb=64` and nothing else; when no file can be read (or it is invalid) the same two rows are built in (`hiResBuiltinDefaults`, with a warning). `hires_text_defaults=<file>` (a setting) reads another file instead. Platform ids: `dos` (set by the DOS backend), else `windows`, `macos`, `ios`, `android`, `linux`, `unix`, `other`. With **no `render_target` set anywhere** a DOS build draws on a 640x400 CLUT8 screen and the engine loads the map's `[font:clut8]` sections (the shipped packs carry them in HIRESVF.MAP, so no `anti-aliased face on a CLUT8 screen` warning). No row matches any other platform: `auto` (rgb888 > rgb565 > rgb555 with the AA faces). A row `[dos:sci:kq1sci] render_target=rgb565` switches one game; `[*:sci] hires_text_font=bitmap` every SCI game on every platform.

Precedence: `--set`/command line > game section > `[scummvm]` > **the defaults file** (its most specific row) > a ConfMan registered default > the key's own default. Engines (`readHiResOptions`) and the DOS screen-format cap (`DOS::renderTargetCapFromConf`) both read through `hiResSetting()`, looked up for the active domain's `engineid`/`gameid`/name, so they always agree. "Set anywhere" is literal: PLAY copies the pack INI's `[scummvm]` section into RUN.INI's application domain, which beats the file. A pack INI with `render_target=auto` in `[scummvm]` therefore **undoes** the DOS default (every SCUMM pack of the first v3 round had one; the builders no longer write it and `pack_ini.py` / `convert_packs_v3.py` drop it from built packs). A pack opts into RGB, or a user does, by setting `render_target=rgb565` (or `auto`, which picks rgb565 on DOS) in a game's own INI section, in USER.INI, in `[scummvm]` of SCUMMVM.INI, per run with `PLAY --set=render_target=rgb565 ID`, or for all users of an install in `DEFAULTS.INI`. Only `render_target` brings the AA look back; `hires_text_font=` and `hires_text_map=` choose which map or faces are read and do not change the screen (on the CLUT8 default an AA-only map named by `hires_text_map=` is stamped at coverage >= 128, with the warning). A file row is a setting default, so it also beats a map's `[render] target`.

SCI's own `rgb_rendering` and `palette_mods` (read by `SciGfxDriver::create`, `drivers/init.cpp`) ask for an RGB screen; the default clut8 must not cancel them: while `render_target` itself is unset, the DOS backend's screen-format cap (`DOS::renderTargetCapFromConf`, `dos-modes.h`) is open (RGB offered) when either option is true. An explicitly set `render_target=clut8` still wins. The hi-res text then stays on its CLUT8 1 bpp faces (`render_target` resolves clut8) drawn on the RGB screen.

The lookup `hiResLookupDefault(rules, platform, engine, game, target, key)` is pure (rows `{platform, engine, game, key, value}`, empty = any, most specific wins: game 4 + engine 2 + platform 1, a later row wins a tie); the file parser `hiResParseDefaults` (`hires_defaults.cpp`) feeds it.

Bad values of any setting: `key 'v' is not <allowed>; ignoring it` (run `Rbad`: all four warned, defaults kept, `spec-lb1-Rbad.png` = default).

Map pick (`pickHiResMap`, `map_pick.cpp:69-130`): hires_text off -> none; `hires_text_map` set -> that map only; else for each kind in order: the map in the language folder (`ko/`) first, then the game folder (`findGameMapFile`, `hires_files.cpp:115-126`);
missing -> `svf map HIRESVF.MAP: not in the game folder`; does not load -> `... does not load: NAME:1: ...`; **all faces of `[font]` or one `[font.N]` value missing** -> `... face X is missing` and the next kind (a value is available if any of its faces exists, an `original`/`same`-only value always);
none works -> the engine map `data:hires_text/maps/korean-default.map` (one 16 px NEODG16A face, `missing=u+25a1`; `Hi-res text: using data:hires_text/maps/korean-default.map`; the same constant in SCI, SCUMM, AGI).
If a map loads but **some** faces of a chain are missing, the map is kept and each missing face warns `Hi-res text, font N: face x (data:F.SVF): not found` once, the chain continues with the rest (run: KQ1 with two faces renamed).

Render target (`resolveRenderTarget`, `hires_options.cpp:395-423`): wanted = the setting, else `[render] target`. `auto`: CLUT8 if no face of the map has coverage (2 bpp or 8 bpp) or blend is `off`; else the first the backend offers of
**rgb888, rgb565, rgb555**. An explicit target the backend does not offer -> `render_target X is not offered by this backend; using Y` (native SDL surface: rgb888 -> rgb565, run `Rrgb888`; rgb555 is `ARGB1555`, run `Rrgb555` = rgb565 pixels). On an RGB target a map still
works with 1 bpp faces (drawn hard); on CLUT8 an AA face is stamped at coverage >= 128 and the engine warns once **per font id** (SCI) / charset (SCUMM) `Hi-res text, font N: an anti-aliased face on a CLUT8 screen is stamped ...; give the map a [font:clut8] section with a 1 bpp face` (`sci/graphics/hirestext.cpp:166-176`, `scumm/hires_text.cpp:156-166`; AGI has one font: once, and only on a CLUT8 screen: on an RGB screen AGI keeps the coverage, see below) (run `Hblendoff`, `Rblend`).
The text follows a less capable screen (`setScreenFormat`), a CLUT8 text stays CLUT8 on an RGB screen.

## 5. Faces and where they are

- `data:X` is looked up in `extrapath` (transient, active domain, application), then `DATA_PATH`, then SearchMan, i.e. also in the game folders (`HiResDiskFiles::locate`, `hires_files.cpp:87-100`). `..`, drive letters, backslash components and absolute paths after `data:` are refused (`isSafeDataPath`, `:57`). A plain value is relative to the map's folder.
- A face is an SVF **v3** file. Open outcomes (`font_set.cpp:46-78`): `face N (key): not found`; `not an SVF v3 face (error E)` (a v2 file gives this); `status 0x.., some glyphs may not draw`. SVF v2 is not read anywhere; `tools/svf2to3.py` converts.
- Face kinds, all run on SCI: jamo set 1 bpp (`neo` NEODG16A), AA jamo set (`plb` PAPLB16A), precomposed 1 bpp (`neo16` NEODG16, streamed above the limit), precomposed AA (`ngot` NGOTB16) (`spec-lb1-D0/Iprec/Iaaprec`): all draw, no warnings.
- The engine's own face: `data:hires_text/NEODG16A.SVF` (OFL, `dists/engine-data/hires_text`); DOS stages it as `DATA\HIRES_TE\NEODG16A.SVF`.

## 6. What each engine does with a plan

- **SCI** (`engines/sci/graphics/hirestext.cpp`): the plane is 2x the game (`kScale = 2`); a character is the game's own glyph if the chain routes to `original`/no face or it is below U+0020 (`isOriginal`, `:226`); the advance is `ceil(advance / 2)`
  of the `advance=` rule (`:234`); the line height is the game font's with `cell=game`, else `max(game height, ceil(face line / 2))` (with `align=game` the game baseline plus the descent; `:206-214`), so a bigger `size` makes bigger boxes and line gaps (run `A32`:
  lines overlap the picture when the game's rectangle is fixed); the baseline per `align=` (`:246`), `cell=game` cuts the ink to the line's rows (`:248-252`). A debug line (`--debugflags=Korean -d1`) gives each font's line, face line and baseline.
- **AGI**: one 16x16 cell per character on a fixed grid; the face centred horizontally in the `advance=` width (`(16 - advance)/2`, `agi/hirestext.cpp:166`), placed vertically by `align=` and clipped to the cell (`:167-171`); with `cell=glyph` (default) a chain whose ascent or widest cell is over 16 px was scaled down at setup (`:100`; run `A24`: MARUS24A whole; `cell=game` gives the old fragments, `A24game`, as runs `Ag2`, `Ag3` did before P8); an AA face on a CLUT8 screen is cut at coverage 128 with the warning above; on an RGB screen (E2) AGI keeps the **uncut** coverage in 16x16 cells and composes it over the picture, so an AA face is anti-aliased there with no 128 cut (`agi-rgb.md`: the cells, what invalidates them, the memory cost).
- **SCUMM** (S2, v4-v6 DOS only): `Hi-res text: on, 2x` / `off (SCUMM v4-v6 only)` / `off (platform not routed (v4-v6 DOS, v3 FM-Towns))` (`engines/scumm/hires_hooks.cpp:66`); `[font.N]` is the charset id; one-byte characters are the game's own glyphs unless a range rule routes them to a face
  (`p6b` doc). The layout (pen, line) is upstream's; the face is placed in the 2x box of the 1x cell (`placeGlyph` and `align=`, `hires_text.cpp:235-245`); `cell=glyph` fits a chain whose ascent is over 2 x the charset's korean.fnt height (`setCellHeight`, `hires_hooks.cpp:290`). Native runs need `platform=pc`.

## 7. Findings: the code does not do what the spec says

Checked by grep of every consumer and by a run (pixel difference of a map with the key against the same map without it, noise floor about 1,700-2,200 px from the animated cursor; effects are 8,000-17,000 px).
Findings 1-3 and 5-7 were **fixed by P8** (branch `ko/map-keys`, `docs/korean/plans/P8-map-keys.md`); the text before the fix is in git history (`b61c5c31979`).

1. *(fixed)* `cell=` and `align=` had no effect. Now read by all three engines (section 3, section 6); defaults `glyph`/`cell`, which is what the engines drew before.
2. *(fixed)* `[render] scale=` and `hires_text_scale` had no effect. `resolveScale()` is called by SCI (honoured), AGI and SCUMM (2 only, `scale=1` warns once).
3. *(fixed)* `advance=game` fell back to the face's advance. The engines pass their game font's metrics (`SciGameFontMetrics`; AGI the 16 px cell; SCUMM the box width); the face's advance is taken only where the game font has no glyph.
4. **TrueType maps are never used.** `hiResFontKindBuilt` is true only for svf and bitmap (`hires_options.cpp:321`); `hires_text_font=ttf` only adds the note; `HIRESTTF.MAP` is never opened, although this build has `USE_FREETYPE2` and DESIGN 5.2 plans `SVF -> BIT -> TTF`. No `TtfGlyphSource` exists in `graphics/hires_text/`. So no TTF path could be exercised. (Since P8 an explicit `hires_text_map=HIRESTTF.MAP` whose TTF faces are not on disk falls back to the engine's map, finding 5.)
5. *(fixed)* An explicit `hires_text_map` skipped the "face is missing" check; it is now refused like a picked map (`map_pick.cpp:93-99`) and the engine uses its own map.
6. *(fixed)* Silent duplicates: a `[fonts]` name repeated in one section and a face repeated in a chain now warn (section 3).
7. *(fixed)* The 8-bit AA warning was a one-shot per engine; it now names each font id (SCI) / charset (SCUMM) once.
8. SCUMM one-byte glyph rule: MI1 credits (the `...` before a line, run `MIA` with `range.u+005e=original`, `MIB` without) are identical, so the rule's effect could not be shown on a frame; Indy 4 colons/`shift=` were not reached natively (only the title frames), see the DOS run of round 16.
   `align=game` (P8) is the map-side tool for punctuation from a face sitting on the charset's baseline; not run on Indy 4 natively either.

## 8. Table: feature -> checked how -> result

| Feature | Checked | Result |
|---|---|---|
| version gate, removed keys/sections, unknown keys/sections/qualifiers, ids, BOM, CRLF, bad lines | code + mapcheck (45 warnings from one test map) + `Lbadver` run | as written; messages exact |
| value ranges: size 4..255, shift -32..32, scale 1..2/auto, hangul, kinsoku, load, whole_kb 0..16384 | mapcheck + `Rbad`, `Cshbad` | as written |
| merge order S, S:t, S:e, S:e:t | code + `Gq`, `Kq`, `Ag2` runs | as written |
| size arithmetic | run A7/A8/A16/A24/A32, KQ1 `Tsize*` | 7/16 ok; 7/24 warns; scaled advances and heights |
| shift | run | moves the face; out of range ignored with warning |
| cell, align | P8 units (`hires_text_placement.h`, engine suites) + runs `K32 Kcellgame Kalignfont Kaligngame A24 A24game A12font A12game M24 M24game M12font M12game` | as written (section 3); defaults unchanged (P8 golden dump and frame diffs) |
| scale (map and setting) | P8 units + runs `Kscale1 Ascale1 Mscale1` | SCI 2x glyphs; AGI/SCUMM warn, unchanged |
| advance font / cell / game | run; P8 `Kadvgame A12adv M12adv` | works; `game`: the game font's widths (SCI layout follows) |
| range original / same / chain, Latin and punctuation | run `Eorig Esame Echain` | as written |
| missing | run `Fmiss Fnomiss Fnone` | as written (needs a face with U+25A1) |
| `[font:clut8]` / `[font:rgb]`, render targets | run `Gq Rclut8 Rrgb565 Rrgb555 Rrgb888` | as written; rgb888 not offered by SDL surface |
| auto target order, blend off -> CLUT8, AA on CLUT8 warning | code + run `Rblend Hblendoff` | as written |
| 1 bpp vs AA faces, jamo-set vs precomposed vs streamed/whole | run `D0 Iprec Iaaprec Jload Jstream` | all draw |
| `[load]`, `[preload]` | run + code | no visible change; missing list warns |
| engine qualifiers sci / agi / scumm | run `Kq` (SCI), `Ag1 Ag2 Ag3` (AGI); SCUMM by code and the MI1 runs | as written |
| `hires_text_font` svf/bitmap/ttf/bogus, face missing, map missing/invalid, default map | run KQ1 variants + `Lbadver`, `Lnoface` | as written; ttf **not built** (finding 4) |
| whole_kb | run `Rwhole`, DOS README | no visible change; memory effect on DOS only |
| SCUMM one-byte glyph rule, Indy 4 shift needs | run MI1 `MIA/MIB/MIC` | no distinguishing frame (finding 8) |
| cell/glyph clipping of 18-24 px faces | run SCI KQ1 `Tsize*` (boxes grow, no clipping), AGI `Ag2/Ag3`; P8 `A24`, `M24` | SCI not clipped (`cell=glyph`); AGI/SCUMM fitted with `cell=glyph`, clipped with `cell=game` |
| all 22 packs natively | run, 3-4 shots each | Korean text reached by every pack except SQ4/LSL2 (English UI frames: their packs translate message resources; SQ4 has no `sci-ko.dat`); no map warning in any log |
