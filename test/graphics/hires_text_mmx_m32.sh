#!/bin/bash
# The MMX text composite on real MMX: test/graphics/hires_text_mmx.h built with gcc -m32 -mno-sse -mno-sse2 and run.
# On an x86-64 host the __m64 intrinsics of the normal test build compile to SSE2 and never touch MMX registers or EMMS;
# here they are MMX instructions (checked in the object with objdump), and the x87 check after every call can fail.
# Usage: hires_text_mmx_m32.sh BUILD_DIR WORK_DIR [extra g++ flags, e.g. -O0 -fsanitize=undefined]
#   BUILD_DIR: any configured host build (its config.h is copied with HAVE_AMD64 removed). WORK_DIR: scratch, created.
# Needs a 32-bit libstdc++/libc (g++-multilib). Exit 0 when every test passed.
set -e
src="$(cd "$(dirname "$0")/../.." && pwd)"
build="$(realpath "$1")"
work="$(realpath -m "$2")"
shift 2
mkdir -p "$work/cfg"
sed 's/^#define HAVE_AMD64$/#undef HAVE_AMD64/' "$build/config.h" > "$work/cfg/config.h"
flags="-m32 -march=i586 -mno-sse -mno-sse2 -mno-mmx -O2 -g -DHAVE_CONFIG_H -DHIRES_TEXT_MMX -I$work/cfg -I$src -I$src/test/cxxtest -std=c++11 -fno-operator-names $*"
"$src/test/cxxtest/bin/cxxtestgen" --runner=StdioPrinter --no-std --no-eh -o "$work/runner.cpp" "$src/test/graphics/hires_text_mmx.h"
g++ $flags -o "$work/runner32" "$work/runner.cpp" "$src/graphics/hires_text/text_compose.cpp" \
	"$src/graphics/hires_text/text_plane.cpp" "$src/graphics/hires_text/banded_plane.cpp" \
	"$src/test/graphics/hires_text_mmx_m32_stubs.cpp"
g++ $flags -c -o "$work/text_compose.o" "$src/graphics/hires_text/text_compose.cpp"
# The codegen is part of the test: MMX instructions only in composeBlend16MMX, an emms in it, nothing in xmm registers.
dis="$work/text_compose.dis"
objdump -d "$work/text_compose.o" > "$dis"
mmxn="$(grep -cE '%mm[0-7]|\bemms\b' "$dis" || true)"
emms="$(grep -c '\bemms\b' "$dis" || true)"
xmm="$(grep -c '%xmm' "$dis" || true)"
outside="$(awk '/^[0-9a-f]+ <.*>:/{f=$2} /%mm[0-7]|\<emms\>/{if (f !~ /composeBlend16MMX/) n++} END{print n+0}' "$dis")"
echo "m32: MMX instruction lines: $mmxn, emms: $emms, xmm uses: $xmm, MMX lines outside composeBlend16MMX: $outside"
if [ "$xmm" -ne 0 ] || [ "$emms" -eq 0 ] || [ "$mmxn" -eq 0 ] || [ "$outside" -ne 0 ]; then
	echo "m32: codegen check FAILED" >&2
	exit 1
fi
"$work/runner32"
