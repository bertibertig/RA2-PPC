#!/usr/bin/env bash
set -euo pipefail

# Host test of ConvertClass, the blitters, Bit_Blit/RLE_Blit and
# CC_Draw_Shape (32-bit Linux build, no Mac needed): shape_test.cpp draws
# a scene script (the title screen GLSL.SHP/GLS.PAL, the main menu
# background MNSCRNL.SHP/SHELL.PAL, RLE and raw frames clipped at the
# window edges, shadow and opaque flags, overlapping surface copies) into
# an 800x600 RGB565 BSurface; compare.py renders the same script with an
# independent SHP/PAL decoder (tools/ra2_mix.py) and compares pixel by
# pixel. oracle_compare.py checks the shade tables and the span blitters
# against the original x86 code in the Unicorn oracle (vectors.cpp).
# Build output and images go to $SHAPE_TEST_OUT (default: a temp dir),
# never into the repository.
#
#   tests/shape/run.sh

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
. "$ROOT/tools/local-env.sh"
OUT="${SHAPE_TEST_OUT:-${TMPDIR:-/tmp}/ra2-shape-test}"
mkdir -p "$OUT/obj" "$OUT/images"
P="$ROOT/retro68"
T="$ROOT/tests/shape"
INC=(-iquote "$P" -iquote "$P/WWLib" -iquote "$P/Platform" -idirafter "$P/Platform/win32-include")
CXXFLAGS=(-m32 -g -O1 -std=gnu++98 -fshort-wchar -finput-charset=ISO-8859-1 -Wall -Wno-unused-parameter -Wno-stringop-truncation)
CFLAGS=(-m32 -g -O1 -std=gnu99 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -Wall -Wno-unused-parameter)

# The WWLib of WWLib.cmake plus the drawing files (until they are listed
# there; duplicates are skipped).
SOURCES=$(sed -n '/^set(RA2_WWLIB_SOURCES/,/^)/p' "$P/WWLib/WWLib.cmake" | sed '/^set(/d;/^)/d;s/^ *//;/^$/d')
for extra in WWLib/Xsurface.cpp WWLib/Convert.cpp WWLib/Blitters.cpp WWLib/Shape.cpp; do
    case " $(echo $SOURCES) " in
        *" $extra "*) ;;
        *) SOURCES="$SOURCES $extra" ;;
    esac
done
OBJS=()
for src in $SOURCES; do
    case "$src" in WWLib/Dsurface.cpp|WWLib/Video.cpp) continue ;; esac  # need DirectDraw
    obj="$OUT/obj/$(basename "$src" .cpp).o"
    g++ "${CXXFLAGS[@]}" "${INC[@]}" -c "$P/$src" -o "$obj"
    OBJS+=("$obj")
done
gcc "${CFLAGS[@]}" -iquote "$P/Platform" -c "$P/Platform/win32_file.c" -o "$OUT/obj/win32_file.o"
gcc "${CFLAGS[@]}" -iquote "$P/Platform" -c "$T/host_stubs.c" -o "$OUT/obj/host_stubs.o"
g++ "${CXXFLAGS[@]}" "${INC[@]}" "$T/shape_test.cpp" "${OBJS[@]}" "$OUT/obj/win32_file.o" \
    "$OUT/obj/host_stubs.o" -o "$OUT/shape_test"

g++ "${CXXFLAGS[@]}" "${INC[@]}" "$T/vectors.cpp" "${OBJS[@]}" "$OUT/obj/win32_file.o" \
    "$OUT/obj/host_stubs.o" -o "$OUT/shape_vectors"

status=0
python3 -I "$T/compare.py" "$OUT/shape_test" "$RA2_INSTALL_DIR" "$OUT/images" || status=1
(cd "$ROOT" && uv run -q --with unicorn==2.1.1 --with pefile python -I "$T/oracle_compare.py" "$OUT/shape_vectors") || status=1
exit $status
