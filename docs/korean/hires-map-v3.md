# Hi-res text map, version 3: the reference

Checked on 2026-12-05 against `ko-2026.4` at `4c2016f2e2f` (native Linux build, `--enable-engine=sci,scumm,agi`, USE_FREETYPE2 on,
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

The engine qualifier is the caller's (`q.engine = "sci"`, `engines/sci/graphics/hirestext.cpp:66`; `scumm`: `engines/scumm/hires_text.cpp`; `agi`: AGI sets target to clut8 always, `engines/agi/hirestext.cpp:74`).
`[map]` is selected with no qualifiers (`:500`), so `[map:sci]` is not read. The target qualifier comes from the **resolved** render target; a map is parsed twice: once without target
sections to pick the target, once with them (`loadTargetSections`, `sci/graphics/hirestext.cpp:93-104`). Runs: `Gq.MAP` (`[font:clut8] face=ter`, `[font:rgb] face=plb,neo`): `render_target=clut8` drew HTERM, rgb565/rgb555 drew Paperlogy;
`Kq.MAP` (`[font:sci]`/`[font:scumm]`/`[font:agi]`): SCI used the `sci` face, AGI the `agi` one; `Ag2.MAP` (`[font:agi]` and `[font:agi:clut8]`): the more specific won (`spec-lb1-Rclut8.png`, `spec-lsl1agi-Ag2.png`).

## 3. Keys

### `[render]` (`:539-566`)

| Key | Values | Default | Effect |
|---|---|---|---|
| `target` | `auto clut8 rgb565 rgb555 rgb888` | auto | the screen format wanted; the setting `render_target` beats it (`resolveRenderTarget`, `hires_options.cpp:209`) |
| `blend` | `auto on off` | auto | `off`: AA coverage is thresholded (`composeMode`, `:243`) and `auto` target picks CLUT8 (`:216`); `hires_text_blend` beats it (`resolveBlend`, `:203`) |
| `scale` | `auto 1 2` | auto | **parsed, has no effect** (section 7) |
| `gamma`, `pixel` | - | - | removed: `'gamma' was removed in map version 3; delete it` |

### `[layout]` (`:569-587`)

`hangul=word|any` (the setting `hangul_break` beats it), `kinsoku=on|off|true|false`, `thai=...`; anything else `unknown key or value 'k=v'`. Used by SCI line breaking (`sci/graphics/text16.cpp:858`,
`hirestext.cpp` `_breakRules`) and by AGI (`hangulBreak`, `agi/hirestext.cpp:116`). Test `Rbreak` (`hangul_break=any`) gave no visible change on LB1's static screen (its lines fit).

### `[fonts]` (`:589-604`)

`name=value`: name is letters, digits, `_`, `-` and not `same`, `original`, `data`; value non-empty; else `'x' is not a face name (letters, digits, _ and -; not same, original, data)` (mapcheck).
A value is `data:<path>` (a data root, see 5), an absolute path (`/`, `\`, `X:`), or a path relative to the map's folder (`resolveFace`, `:408-420`). Names are case-insensitive. **A repeated name silently
replaces the earlier one** (mapcheck: no warning).

### `[font]` and `[font.N]` (`parseScope`, `:262-367`; per id `compileIdPlan`, `id_plan.cpp:80-132`)

| Key | Values | Default | Effect (checked) |
|---|---|---|---|
| `face` | chain: names of `[fonts]` or file values, `,`-separated; `same`, `original` | none | faces tried in order per character; `original` = the game's own glyph, nothing after it is read (`entries after 'original' are ignored`); `same` = the enclosing chain (`[font]`'s) at that place, once (`'same' twice`); unknown name -> `unknown face name 'x'` (`:232-258`). `[font.N] face` is added **after** `[font]`'s only through `same`; otherwise it replaces it (`id_plan.cpp:102-106`). No face at all for an id: `font N: no face= names a face` (run `Lnoface`) |
| `size` | 4..255 | 0 (face's own) | the chain is scaled by `size / tallest cell`, a fraction with numerator and denominator 1..16 (`font_set.cpp:160-170`); else `font N: size=S cannot scale T px cells (num and den 1..16)`; outside 4..255 -> `size 'x' is not 4..255`. Run `A8 A16 A24 A32` on a 16 px face: half, same, 1.5x, 2x; `A7` (7/16) works, 7 on a 24 px face warns (`spec-lb1-A*.png`, `spec-kq1-Tsize7`) |
| `shift` | -32..32 | 0 | hi-res px added to the baseline (`font_set.cpp:264`); the SCI line centres the face's line first, `shift` moves it (`sci/graphics/hirestext.cpp:200-203`). Run `Cshp`/`Cshm`: down/up; `40` -> `shift '40' is not -32..32`, ignored |
| `cell` | `game glyph` | game | **parsed and merged, never read** (section 7) |
| `align` | `game cell font` | game | **parsed and merged, never read** (section 7) |
| `missing` | `u+XXXX`, `0xXXXX`, `off` | off | a character no face of the chain has is drawn as this code point **when a face of the chain has it** (`font_set.cpp:214-218`); else nothing, and its advance is 0. Run `Fmiss` (MUNJO24 has U+25A1): boxes; `Fnomiss`/`Fnone`: the characters vanish (also spaces); `u+110000` -> `missing 'x' is not a code point or off` |
| `advance` | `font game cell` | font | width of a character: `font` the face's, `cell` the chain's widest cell, `game`: **see section 7** (`font_set.cpp:222-235`). Run `Dadvcell`: wide gaps; `Dadvgame` = default |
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

### `[load]` and `[preload]` (`:606-637`)

`[load] face=auto|whole|stream`: how the file is held (`font_set.cpp:56-66`); `lazy` -> `load 'lazy' is not auto, whole or stream`; a name `[fonts]` lacks -> `[load] names 'x', which [fonts] does not`. Without a rule: whole if the file is at most
`hires_text_whole_kb` KB (default 256; DOS registers 64, `backends/platform/dos/dos.cpp:238`), else streamed (1 KB blocks, 64 slots, `svfface.h:56-58`). No visible difference between whole and stream in runs `Jload Jstream Rwhole`.
`[preload] face=file.hot`: for a **streamed** face, the characters of the list (one UTF-8 text, lines starting `#` are comments, at most 64 KB and 64 glyphs, BOM ok) are read once when the face loads (`font_set.cpp:79-130`);
a missing list -> `preload NAME (path): not found` (run `Jpre`, shown as `Hi-res text, font 0: ...`).

## 4. Settings (`hires_options.cpp:49-110`, read once per engine start; `HiResOptions` defaults `:28`)

| Setting | Values | Default | Effect |
|---|---|---|---|
| `hires_text` | true/false/on/off | true | false: no hi-res text, `Hi-res text: off (hires_text=false ...)` |
| `hires_text_map` | a file name | unset | an explicit map (relative = the game folder, `ko/` first; `data:...`, absolute): it **replaces** the pick; not found -> `hires_text_map X: not found`, does not load -> `... does not load` + the warnings; empty -> no map. Its faces are **not** checked for existence (next) |
| `hires_text_font` | `auto svf bitmap ttf` | auto | order of maps: the named kind first, then svf, bitmap (`hiResFontOrder`, `:139-149`); `HIRESVF.MAP`, `HIRESBIT.MAP`; `ttf` -> note `hires_text_font=ttf: this build draws no TrueType hi-res text` (**`HIRESTTF.MAP` is never read**, section 7); a bad value -> `hires_text_font 'x' is not auto, svf, bitmap or ttf; ignoring it` |
| `hires_text_scale` | auto 1 2 | auto | **no effect** (section 7); bad value warns |
| `hires_text_blend` | auto on off | auto | beats `[render] blend` |
| `render_target` | auto clut8 rgb565 rgb555 rgb888 | auto | beats `[render] target`; see below |
| `hangul_break` | word any | word | beats `[layout] hangul` |
| `hires_text_log` | bool | false | AGI and SCUMM log each character a chain lacks once (`agi/hirestext.cpp:135`); SCI ignores it |
| `hires_text_whole_kb` | 0..16384 | 256 (DOS 64) | whole-or-stream limit; 0 streams everything |

Bad values of any setting: `key 'v' is not <allowed>; ignoring it` (run `Rbad`: all four warned, defaults kept, `spec-lb1-Rbad.png` = default).

Map pick (`pickHiResMap`, `map_pick.cpp:60-120`): hires_text off -> none; `hires_text_map` set -> that map only; else for each kind in order: the map in the language folder (`ko/`) first, then the game folder (`findGameMapFile`, `hires_files.cpp:115-126`);
missing -> `svf map HIRESVF.MAP: not in the game folder`; does not load -> `... does not load: NAME:1: ...`; **all faces of `[font]` or one `[font.N]` value missing** -> `... face X is missing` and the next kind (a value is available if any of its faces exists, an `original`/`same`-only value always);
none works -> the engine map `data:hires_text/maps/korean-default.map` (one 16 px NEODG16A face, `missing=u+25a1`; `Hi-res text: using data:hires_text/maps/korean-default.map`; the same constant in SCI, SCUMM, AGI).
If a map loads but **some** faces of a chain are missing, the map is kept and each missing face warns `Hi-res text, font N: face x (data:F.SVF): not found` once, the chain continues with the rest (run: KQ1 with two faces renamed).

Render target (`resolveRenderTarget`, `hires_options.cpp:209-240`): wanted = the setting, else `[render] target`. `auto`: CLUT8 if no face of the map has coverage (2 bpp or 8 bpp) or blend is `off`; else the first the backend offers of
**rgb888, rgb565, rgb555**. An explicit target the backend does not offer -> `render_target X is not offered by this backend; using Y` (native SDL surface: rgb888 -> rgb565, run `Rrgb888`; rgb555 is `ARGB1555`, run `Rrgb555` = rgb565 pixels). On an RGB target a map still
works with 1 bpp faces (drawn hard); on CLUT8 an AA face is stamped at coverage >= 128 and the engine warns once `an anti-aliased face on a CLUT8 screen is stamped ...; give the map a [font:clut8] section with a 1 bpp face` (run `Hblendoff`, `Rblend`).
The text follows a less capable screen (`setScreenFormat`), a CLUT8 text stays CLUT8 on an RGB screen.

## 5. Faces and where they are

- `data:X` is looked up in `extrapath` (transient, active domain, application), then `DATA_PATH`, then SearchMan, i.e. also in the game folders (`HiResDiskFiles::locate`, `hires_files.cpp:87-100`). `..`, drive letters, backslash components and absolute paths after `data:` are refused (`isSafeDataPath`, `:57`). A plain value is relative to the map's folder.
- A face is an SVF **v3** file. Open outcomes (`font_set.cpp:48-75`): `face N (key): not found`; `not an SVF v3 face (error E)` (a v2 file gives this); `status 0x.., some glyphs may not draw`. SVF v2 is not read anywhere; `tools/svf2to3.py` converts.
- Face kinds, all run on SCI: jamo set 1 bpp (`neo` NEODG16A), AA jamo set (`plb` PAPLB16A), precomposed 1 bpp (`neo16` NEODG16, streamed above the limit), precomposed AA (`ngot` NGOTB16) (`spec-lb1-D0/Iprec/Iaaprec`): all draw, no warnings.
- The engine's own face: `data:hires_text/NEODG16A.SVF` (OFL, `dists/engine-data/hires_text`); DOS stages it as `DATA\HIRES_TE\NEODG16A.SVF`.

## 6. What each engine does with a plan

- **SCI** (`engines/sci/graphics/hirestext.cpp`): the plane is 2x the game (`kScale = 2`); a character is the game's own glyph if the chain routes to `original`/no face or it is below U+0020 (`isOriginal`, `:186`); the advance is `ceil(face advance / 2)`; the line height is
  `max(game height, ceil((ascent + descent) / 2))` (`:179-183`), so a bigger `size` makes bigger boxes and line gaps (run `A32`: lines overlap the picture when the game's rectangle is fixed).
- **AGI**: one 16x16 cell per character, the face centred horizontally (`(16 - advance)/2`) and vertically, clipped to the cell (`agi/hirestext.cpp:126-142`): a face taller than 16 px (`size=24`, MARUS24A) is cut (runs `Ag2`, `Ag3`: fragments), an AA face is cut at coverage 128 with the warning above. Use 16 px faces.
- **SCUMM** (S2, v4-v6 DOS only): `Hi-res text: on, 2x` / `off (SCUMM v4-v6 only)` / `off (not a DOS game)` (`engines/scumm/hires_hooks.cpp:50`); `[font.N]` is the charset id; one-byte characters are the game's own glyphs unless a range rule routes them to a face
  (`p6b` doc). Native runs need `platform=pc`.

## 7. Findings: the code does not do what the spec says

Each was checked by grep of every consumer and by a run (pixel difference of a map with the key against the same map without it, noise floor about 1,700-2,200 px from the animated cursor; effects are 8,000-17,000 px).

1. **`cell=` and `align=` have no effect.** They are parsed (`font_map.cpp:282-299`) and copied into `HiResIdPlan` (`id_plan.cpp:96-97`); no engine or `font_set.cpp` reads `plan.cell` or `plan.align` (`grep -rn "\.align\|\.cell\b"` finds only the definitions; `font_map.h:46` documents them). Runs `Bcell` (`cell=glyph align=cell`), `Balign` (`align=font`) = `B0`
   within noise (1,900 / 1,684 px against a noise of 1,700). Shipped maps carry `cell=glyph align=cell shift=0` on most SCI ids: harmless, but the clipping/centring of 18-24 px faces in a 16 px cell that the keys were designed for is done by the engines (SCI: the plane and `_height`; AGI: the 16x16 clip), not by the map.
2. **`[render] scale=` and `hires_text_scale` have no effect.** `resolveScale()` (`hires_options.cpp:249`) is only called by its test (`test/graphics/hires_text_hires_options.h:344`); SCI and SCUMM use the constants `SciHiResText::kScale = 2`, `HiResS2::kScale = 2`, AGI 1. Run `Rscale` (`hires_text_scale=1`) = default within noise.
3. **`advance=game` and `advance.<span>=game` fall back to the face's advance.** `HiResFontSet::getAdvance(cp, original)` honours `game` only when an `original` font object is passed (`font_set.cpp:226-229`); SCI (`hirestext.cpp:192`), SCUMM (`hires_text.cpp:199`) and AGI (`hirestext.cpp:129`) call it without one, and `HiResFontMetrics`, the class that passes it, has no user. Run `Dadvgame` = default within noise. Several shipped maps say `advance.basic-latin=game`.
4. **TrueType maps are never used.** `hiResFontKindBuilt` is true only for svf and bitmap (`hires_options.cpp:135`); `hires_text_font=ttf` only adds the note; `HIRESTTF.MAP` is never opened, although this build has `USE_FREETYPE2` and DESIGN 5.2 plans `SVF -> BIT -> TTF`. No `TtfGlyphSource` exists in `graphics/hires_text/`. So no TTF path could be exercised.
5. **An explicit `hires_text_map` skips the "face is missing" check** (`map_pick.cpp:42-58` returns after loading; the check is only in the auto branch `:104-113`): a map whose every face is missing loads and draws nothing of its own faces (the id then has no chain: `font N: no face= names a face` or the original font) instead of falling back to the next kind (code reading only: not run).
6. **Silent duplicates**: a repeated `[fonts]` name, and repeated faces in a chain, give no warning (mapcheck).
7. **The 8-bit AA warning is a one-shot per engine** (`_coverageWarnings`), so a map with several AA ids names only the first.
8. SCUMM one-byte glyph rule: MI1 credits (the `...` before a line, run `MIA` with `range.u+005e=original`, `MIB` without) are identical, so the rule's effect could not be shown on a frame; Indy 4 colons/`shift=` were not reached natively (only the title frames), see the DOS run of round 16.

## 8. Table: feature -> checked how -> result

| Feature | Checked | Result |
|---|---|---|
| version gate, removed keys/sections, unknown keys/sections/qualifiers, ids, BOM, CRLF, bad lines | code + mapcheck (45 warnings from one test map) + `Lbadver` run | as written; messages exact |
| value ranges: size 4..255, shift -32..32, scale 1..2/auto, hangul, kinsoku, load, whole_kb 0..16384 | mapcheck + `Rbad`, `Cshbad` | as written |
| merge order S, S:t, S:e, S:e:t | code + `Gq`, `Kq`, `Ag2` runs | as written |
| size arithmetic | run A7/A8/A16/A24/A32, KQ1 `Tsize*` | 7/16 ok; 7/24 warns; scaled advances and heights |
| shift | run | moves the face; out of range ignored with warning |
| cell, align | run | **no effect** (finding 1) |
| scale (map and setting) | run | **no effect** (finding 2) |
| advance font / cell | run | works; `game`: **falls back** (finding 3) |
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
| cell/glyph clipping of 18-24 px faces | run SCI KQ1 `Tsize*` (boxes grow, no clipping), AGI `Ag2/Ag3` | SCI not clipped; AGI clipped to its 16x16 stencil |
| all 22 packs natively | run, 3-4 shots each | Korean text reached by every pack except SQ4/LSL2 (English UI frames: their packs translate message resources; SQ4 has no `sci-ko.dat`); no map warning in any log |
