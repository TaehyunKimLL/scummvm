#!/bin/bash
# Configure and build one DOS executable out of tree.
# Usage: backends/platform/dos/build-dos.sh [sci|scumm|agi|bench|mmxbench|play|stage] BUILD_DIR [extra configure args]
#   sci:   engines/sci (not sci32)                                   -> BUILD_DIR/scummvm.exe (SCI.EXE)
#   scumm: engines/scumm (not scumm_7_8, he), FLAC + Tremor          -> BUILD_DIR/scummvm.exe (SCUMM.EXE)
#   agi:   engines/agi                                               -> BUILD_DIR/scummvm.exe (AGI.EXE)
#   bench: BUILD_DIR/BLEND.EXE, tools/blendbench.cpp linked with BUILD_DIR's text_compose.o (BUILD_DIR must hold a
#          sci build); the program that times the hi-res text composite on a real PC.
#   play:  BUILD_DIR/PLAY.EXE, the launcher (launcher/build-play.sh; plain DJGPP, no SDL3).
#   stage: DIST_DIR (the argument): the engine package from the builds under $DOS_BUILD (sci/ scumm/ agi/ play/, each made
#          by this script): SCI.EXE SCUMM.EXE AGI.EXE PLAY.EXE CWSDPMI.EXE FLAC.TXT VORBIS.TXT and DATA\ (the engine data under
#          its DOS names, ENCODING.DAT). The EXEs are stripped. DIST_DIR must be outside the source tree.
# BUILD_DIR must be outside the source tree. A build directory configured with other flags or another SDL3
# is configured again (see config_current below). Environment: SDL3_DOS_MIN (the trimmed SDL3 prefix of
# sdl3-build.txt, default ~/opt/sdl3-dos-min-kbd), DOS_CODECS (SCUMM, default ~/opt/codecs-dos), DOS_MARCH
# (empty: DJGPP's default -march=pentium; i486 builds -march=i486 -mtune=pentium: not the shipped build).
set -e
edition=sci
case "$1" in
	sci|scumm|agi|bench|mmxbench|play|stage) edition="$1"; shift ;;
esac
source ~/opt/dos-dev/env.sh
src="$(cd "$(dirname "$0")/../../.." && pwd)"
if [ -z "$1" ]; then
	echo "build-dos.sh: usage: build-dos.sh [sci|scumm|agi] BUILD_DIR [configure args]" >&2
	exit 1
fi
out="$(realpath -m "$1")"
shift
case "$out/" in
	"$src"/*) echo "build-dos.sh: build outside the source tree" >&2; exit 1 ;;
esac
if [ "$edition" = stage ]; then
	: "${DOS_BUILD:?build-dos.sh stage: set DOS_BUILD to the folder with the sci, scumm, agi and play builds}"
	# The codecs are built for one march (build-deps.sh). The 486 ones live in their own folder, and a stamp file (MARCH.TXT;
# a folder without one is the Pentium build) is checked, so a 486 SCUMM.EXE never links Pentium codecs or the other way.
codec_march="${DOS_MARCH:-i586}"
codecs="${DOS_CODECS:-$HOME/opt/codecs-dos${DOS_MARCH:+-$DOS_MARCH}}"
	for f in sci/scummvm.exe scumm/scummvm.exe agi/scummvm.exe play/PLAY.EXE; do
		[ -f "$DOS_BUILD/$f" ] || { echo "build-dos.sh: stage: no $DOS_BUILD/$f (build it first)" >&2; exit 1; }
	done
	[ -f "$CWSDPMI_EXE" ] || { echo "build-dos.sh: stage: no CWSDPMI.EXE at $CWSDPMI_EXE" >&2; exit 1; }
	strip="$DJGPP_PREFIX/bin/i586-pc-msdosdjgpp-strip"
	# Only what this step writes is replaced, never the rest of the folder.
	mkdir -p "$out"
	rm -rf "$out/DATA"
	rm -f "$out"/{SCI.EXE,SCUMM.EXE,AGI.EXE,PLAY.EXE,CWSDPMI.EXE,FLAC.TXT,VORBIS.TXT}
	"$strip" -o "$out/SCI.EXE" "$DOS_BUILD/sci/scummvm.exe"
	"$strip" -o "$out/SCUMM.EXE" "$DOS_BUILD/scumm/scummvm.exe"
	"$strip" -o "$out/AGI.EXE" "$DOS_BUILD/agi/scummvm.exe"
	cp "$DOS_BUILD/play/PLAY.EXE" "$out/PLAY.EXE"
	cp "$CWSDPMI_EXE" "$out/CWSDPMI.EXE"
	# The codecs' BSD licences ask for their notices next to the program that links them.
	cp "$codecs/share/licenses/FLAC.TXT" "$out/FLAC.TXT"
	cat "$codecs/share/licenses/OGG.TXT" "$codecs/share/licenses/TREMOR.TXT" > "$out/VORBIS.TXT"
	python3 -I "$src/backends/platform/dos/stage-data.py" "$src/dists/engine-data/hires_text=hires_text" "$out/DATA" \
		--maps "$src"/dists/engine-data/hires_text/maps/*.map
	cp "$src/dists/engine-data/encoding.dat" "$out/DATA/ENCODING.DAT"
	(cd "$out" && find . -type f | sort | while read -r f; do printf '%10d  %s\n' "$(wc -c < "$f")" "$f"; done)
	exit 0
fi
if [ "$edition" = play ]; then
	mkdir -p "$out"
	"$src/backends/platform/dos/launcher/build-play.sh" "$out/PLAY.EXE"
	exit 0
fi
if [ "$edition" = mmxbench ]; then
	if [ ! -f "$out/config.mk" ] || [ ! -f "$out/graphics/hires_text/text_compose.o" ]; then
		echo "build-dos.sh: mmxbench needs a built sci edition in $out (build-dos.sh sci $out first)" >&2
		exit 1
	fi
	cd "$out"
	cat > mmxbench.mk <<MK
include config.mk
MMXB.EXE: $src/backends/platform/dos/tools/mmxbench.cpp graphics/hires_text/text_compose.o
	\$(CXX) -DHAVE_CONFIG_H \$(DEFINES) -I$src -I. \$(INCLUDES) \$(CPPFLAGS) \$(CXXFLAGS) -O2 -o \$@ \$^ -Wl,-u,__npxsetup -lemu
MK
	# Bring the object up to date with the main Makefile (its dependency files know text_compose.cpp and its headers).
	make graphics/hires_text/text_compose.o
	make -f mmxbench.mk MMXB.EXE
	echo "build-dos.sh: $out/MMXB.EXE built."
	exit 0
fi
if [ "$edition" = bench ]; then
	if [ ! -f "$out/config.mk" ] || [ ! -f "$out/graphics/hires_text/text_compose.o" ]; then
		echo "build-dos.sh: bench needs a built sci edition in $out (build-dos.sh sci $out first)" >&2
		exit 1
	fi
	cd "$out"
	cat > bench.mk <<MK
include config.mk
BLEND.EXE: $src/backends/platform/dos/tools/blendbench.cpp graphics/hires_text/text_compose.o
	\$(CXX) -DHAVE_CONFIG_H \$(DEFINES) -I$src -I. \$(INCLUDES) \$(CPPFLAGS) \$(CXXFLAGS) -O2 -o \$@ \$^
MK
	# Bring the object up to date with the main Makefile (its dependency files know text_compose.cpp and its headers).
	make graphics/hires_text/text_compose.o
	make -f bench.mk BLEND.EXE
	echo "build-dos.sh: $out/BLEND.EXE built."
	exit 0
fi
# The faces staged into DATA come from the svf-fonts-open submodule: stop before the long build.
if [ ! -f "$src/dists/svf-fonts-open/svf/dos/NEODG16A.SVF" ]; then
	echo "build-dos.sh: the svf-fonts-open submodule (dists/svf-fonts-open) is missing." >&2
	echo "  Run 'git submodule update --init' in $src, then try again." >&2
	exit 1
fi
# The trimmed SDL3 build (sdl3-build.txt): SDL3_DOS_MIN overrides where it is.
export SDL3_DOS="${SDL3_DOS_MIN:-$HOME/opt/sdl3-dos-min-kbd}"
export PKG_CONFIG_LIBDIR="$SDL3_DOS/lib/pkgconfig"
sdl_lib="$SDL3_DOS/lib/libSDL3.a"
if [ ! -f "$sdl_lib" ]; then
	echo "build-dos.sh: no SDL3 for DOS at $sdl_lib (set SDL3_DOS_MIN)." >&2
	echo "  Build SDL3 as backends/platform/dos/sdl3-build.txt says." >&2
	exit 1
fi
# SDL 3.5.0 with the patch series of sdl3/ (the DOS port exists only there, sdl3-build.txt).
if ! strings "$sdl_lib" | grep -q "SDL-3\.5\.0-"; then
	echo "build-dos.sh: $sdl_lib is not SDL 3.5.0 (sdl3-build.txt)" >&2
	exit 1
fi
# Each patch leaves a mark the link checks (a missing one would fail late): refuse an SDL3 without any of them.
#   DOS_IRQCodeChecked     irq-code: the Sound Blaster handler's code is locked
#   DOS_CPUIDChecked       cpuid: SDL_Init() does not run CPUID on a 486 without it
#   DOS_SBShutdownChecked  sb-shutdown: closing a card that sends no interrupts does not hang the exit
#   DOS_SBOpenFailChecked  sb-open-fail: a card that cannot be opened leaves the program without sound
#   DOS_SBProbeChecked     sb-probe: the DMA channel is probed (BLASTER's D may be wrong)
#   DOS_SBStatsChecked     sb-stats: the mixer reads underruns and ring fill (DOS_SBGetStats)
#   DOS_SBRingChunks       sb-ring: five device buffers, not four
#   DOS_KbdHangulChecked   kbd-hangul: Han/Yeong and Hanja (bytes 0xF2/0xF1) reach the engine as LANG1/LANG2
syms="$("$DJGPP_PREFIX/bin/i586-pc-msdosdjgpp-nm" "$sdl_lib" 2>/dev/null)"
for m in DOS_IRQCodeChecked DOS_CPUIDChecked DOS_SBShutdownChecked DOS_SBOpenFailChecked DOS_SBProbeChecked \
         DOS_SBStatsChecked DOS_SBRingChunks DOS_KbdHangulChecked; do
	if ! printf '%s\n' "$syms" | grep -q " [TDR] _$m\$"; then
		echo "build-dos.sh: $sdl_lib lacks $m." >&2
		echo "  Rebuild SDL3 as backends/platform/dos/sdl3-build.txt says (git am of sdl3/*.patch)." >&2
		exit 1
	fi
done
# SCUMM.EXE plays compressed speech and CD tracks (the Ultimate Talkie
# editions: FLAC MONKEY.SOF, Vorbis MONKEY2.SOG, FLAC tracks) with the
# libraries build-deps.sh builds; SCI.EXE links none.
# The codecs are built for one march (build-deps.sh): the 486 ones live in their own folder, and a stamp file (MARCH.TXT; a
# folder without one is the Pentium build) is checked so that a 486 SCUMM.EXE never links Pentium codecs or the other way.
codec_march="${DOS_MARCH:-i586}"
codecs="${DOS_CODECS:-$HOME/opt/codecs-dos${DOS_MARCH:+-$DOS_MARCH}}"
if [ "$edition" = scumm ]; then
	engine_args=(--enable-engine=scumm --disable-engine=scumm_7_8,he)
	exe=SCUMM.EXE
	[ -d "$codecs" ] || { echo "build-dos.sh: no codecs at $codecs: run build-deps.sh codecs with the same DOS_MARCH (or set DOS_CODECS)." >&2; exit 1; }
	have_march="$(cat "$codecs/MARCH.TXT" 2>/dev/null || echo i586)"
	if [ "$have_march" != "$codec_march" ]; then
		echo "build-dos.sh: the codecs in $codecs are built for $have_march, this build is $codec_march (DOS_MARCH, DOS_CODECS)." >&2
		exit 1
	fi
	for l in libFLAC.a libogg.a libvorbisidec.a; do
		if [ ! -f "$codecs/lib/$l" ]; then
			echo "build-dos.sh: no $codecs/lib/$l (set DOS_CODECS)." >&2
			echo "  Run backends/platform/dos/build-deps.sh codecs." >&2
			exit 1
		fi
	done
	codec_args=(--disable-vorbis --with-tremor-prefix="$codecs" --with-ogg-prefix="$codecs"
		--with-flac-prefix="$codecs" --disable-mad)
elif [ "$edition" = agi ]; then
	engine_args=(--enable-engine=agi)
	exe=AGI.EXE
	codec_args=(--disable-vorbis --disable-tremor --disable-flac --disable-mad)
else
	engine_args=(--enable-engine=sci --disable-engine=sci32)
	exe=SCI.EXE
	codec_args=(--disable-vorbis --disable-tremor --disable-flac --disable-mad)
fi
conf_args=(--host=i586-pc-msdosdjgpp
	--disable-all-engines "${engine_args[@]}"
	--disable-mt32emu --disable-fluidsynth --disable-timidity
	--disable-zlib --disable-png --disable-jpeg --disable-gif
	"${codec_args[@]}"
	--disable-theoradec --disable-mpeg2 --disable-faad --disable-a52
	--disable-freetype2 --disable-fribidi --disable-lua
	--disable-detection-full --disable-translation --enable-release
	--datadir=DATA)
# --datadir=DATA: DATA_PATH, the last place a data: face or map is looked for (hires_files.cpp), is the DATA folder of the home
# the engine runs from (PLAY's rule), so a user's own extrapath comes first and nothing is forced on it.
# The debug socket's UART transport comes with ko/07-debugsocket: until configure knows the option it is not asked for.
if "$src/configure" --help | grep -q -- '--disable-debug-socket'; then
	conf_args+=(--disable-debug-socket)
fi
# (C files need no CFLAGS of their own: the svf C objects take $(CXXFLAGS) minus the C++-only flags, graphics/module.mk.)
# DOS_MARCH=i486: a 486 build for machines without Pentium instructions (D-4: not the shipped one).
march_flags=
case "$DOS_MARCH" in
	"") ;;
	i486) march_flags="-march=i486 -mtune=pentium" ;;
	*) echo "build-dos.sh: DOS_MARCH is empty or i486" >&2; exit 1 ;;
esac
mkdir -p "$out"
cd "$out"
# make does not see a changed -march: objects and the executable of the other march would be linked as they are.
# MARCH.STAMP remembers what this directory was built for; another march deletes every object first.
if [ ! -f MARCH.STAMP ] && [ -f config.mk ]; then	# a directory from before the stamp: its configuration says
	if grep -q '^SAVED_CXXFLAGS.*-march=i486' config.mk; then echo i486 > MARCH.STAMP; else echo i586 > MARCH.STAMP; fi
fi
if [ -f MARCH.STAMP ] && [ "$(cat MARCH.STAMP)" != "${DOS_MARCH:-i586}" ]; then
	echo "build-dos.sh: $out was built for $(cat MARCH.STAMP), this build is ${DOS_MARCH:-i586}; deleting its objects." >&2
	find . -name '*.o' -o -name '*.a' -o -name 'scummvm.exe' -o -name 'PLAY.EXE' | xargs -r rm -f
fi
echo "${DOS_MARCH:-i586}" > MARCH.STAMP
# audio/decoders/vorbis.h: VorbisStream refills 4096 samples everywhere else;
# here 1024, so that one refill stays short. Every object gets the define
# (vorbis.cpp and the Nancy subclass both lay VorbisStream out from it).
dos_cppflags="-DVORBIS_REFILL_SAMPLES=1024"
# Configure again when there is no config.mk, when extra arguments are
# given, or when the one there was made with other flags or another SDL3
# (its SAVED_CONFIGFLAGS must start with conf_args - extra arguments of an
# earlier run may follow - and SAVED_PKG_CONFIG_LIBDIR must be this SDL3's).
# Otherwise make's own configure.stamp rule would rerun configure with the
# stale flags and SDL3 of the old config.mk after a change to configure.
config_current() {
	[ -f config.mk ] || return 1
	local saved pkg cpp
	saved="$(sed -n 's/^SAVED_CONFIGFLAGS *:= *//p' config.mk)"
	pkg="$(sed -n 's/^SAVED_PKG_CONFIG_LIBDIR *:= *//p' config.mk)"
	cpp="$(sed -n 's/^SAVED_CPPFLAGS *:= *//p' config.mk)"
	case "$saved" in
		"${conf_args[*]}"|"${conf_args[*]} "*) ;;
		*) echo "build-dos.sh: $out/config.mk has other configure flags; configuring again." >&2; return 1 ;;
	esac
	if [ "$pkg" != "$PKG_CONFIG_LIBDIR" ]; then
		echo "build-dos.sh: $out/config.mk uses another SDL3 ($pkg); configuring again." >&2
		return 1
	fi
	if [ -n "$march_flags" ] && ! grep -q "^SAVED_CXXFLAGS.*$march_flags" config.mk; then
		echo "build-dos.sh: $out/config.mk lacks $march_flags; configuring again." >&2
		return 1
	fi
	# And the other way: a directory configured for the 486 is not reused for the (default) Pentium build.
	if [ -z "$march_flags" ] && grep -q '^SAVED_CXXFLAGS.*-march=i486' config.mk; then
		echo "build-dos.sh: $out/config.mk was configured with DOS_MARCH=i486; configuring again." >&2
		return 1
	fi
	case " $cpp " in
		*" $dos_cppflags "*) ;;
		*) echo "build-dos.sh: $out/config.mk lacks $dos_cppflags; configuring again." >&2; return 1 ;;
	esac
}
if [ -n "$*" ] || ! config_current; then
	CXXFLAGS="${CXXFLAGS:+$CXXFLAGS }$march_flags" CPPFLAGS="${CPPFLAGS:+$CPPFLAGS }$dos_cppflags" \
		"$src/configure" "${conf_args[@]}" "$@"
fi
if ! config_current || ! grep -q '^BACKEND := dos$' config.mk; then
	echo "build-dos.sh: $out/config.mk is not the DOS configuration after configure; not building." >&2
	exit 1
fi
if [ "$edition" = scumm ] && ! { grep -q '^#define USE_FLAC$' config.h && grep -q '^#define USE_TREMOR$' config.h; }; then
	echo "build-dos.sh: configure did not take libFLAC and Tremor from $codecs; not building." >&2
	exit 1
fi
if [ "$edition" != scumm ] && grep -qE '^#define USE_(FLAC|TREMOR|VORBIS|MAD)$' config.h; then
	echo "build-dos.sh: the $edition edition must link no codec; not building." >&2
	exit 1
fi
if [ "$edition" = scumm ]; then
	# Recompile this object on every invocation: a previous build may have
	# used another prefix (or no private header) without changing its mtime.
	setup_flags=
	[ ! -f "$src/backends/platform/dos/check-tremor-cache.sh" ] || bash "$src/backends/platform/dos/check-tremor-cache.sh" "$codecs"
	if [ -f "$codecs/include/tremor/codec_internal.h" ]; then
		setup_flags="-DVORBIS_SETUP_INTERNALS -I$codecs/include/tremor"
	fi
	# Force this object only: -B would also rebuild config.mk and rerun
	# configure on every invocation. A prior prefix may have used other flags.
	rm -f audio/decoders/vorbis.o
	make audio/decoders/vorbis.o DOS_VORBIS_SETUP_CPPFLAGS="$setup_flags"
	make -j"$(nproc)" DOS_VORBIS_SETUP_CPPFLAGS="$setup_flags"
else
	make -j"$(nproc)"
fi
# Interrupt handler code may reach nothing outside its locked range.
if ! python3 "$src/backends/platform/dos/irqcheck.py" scummvm.exe; then
	echo "build-dos.sh: scummvm.exe failed the interrupt code check (irqcheck.py); not staged." >&2
	exit 1
fi
echo "build-dos.sh: $out/scummvm.exe ($edition) built and checked."
