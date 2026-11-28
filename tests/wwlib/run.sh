#!/usr/bin/env bash
set -euo pipefail

# Host test of the reconstructed WWLib (32-bit Linux build, no Mac needed):
#   1. MIX/CCFile/INI against tools/ra2_mix.py on the user's install
#      (wwlib_test.cpp + compare.py; prints counts, IDs, sizes, SHA-1s and
#      [General] numbers only);
#   2. LCW, CRC, the index qsort and strtrim against the original x86 code
#      in the Unicorn oracle (vectors.cpp + oracle_compare.py).
# Build output goes to $WWLIB_TEST_OUT (default: a temp dir), never into
# the repository.
#
#   tests/wwlib/run.sh [--mix-only|--oracle-only]

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
. "$ROOT/tools/local-env.sh"
MODE=${1:-all}
OUT="${WWLIB_TEST_OUT:-${TMPDIR:-/tmp}/ra2-wwlib-test}"
mkdir -p "$OUT/obj"
P="$ROOT/retro68"
T="$ROOT/tests/wwlib"
INC=(-iquote "$P" -iquote "$P/WWLib" -iquote "$P/Platform" -idirafter "$P/Platform/win32-include")
CXXFLAGS=(-m32 -g -O1 -std=gnu++98 -fshort-wchar -finput-charset=ISO-8859-1 -Wall -Wno-unused-parameter -Wno-stringop-truncation)
CFLAGS=(-m32 -g -O1 -std=gnu99 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -Wall -Wno-unused-parameter)

SOURCES=$(sed -n '/^set(RA2_WWLIB_SOURCES/,/^)/p' "$P/WWLib/WWLib.cmake" | sed '/^set(/d;/^)/d;s/^ *//;/^$/d')
# The drawing files need DirectDraw and the game's globals (tests/shape
# covers them).
SOURCES=$(printf '%s\n' $SOURCES | grep -v -e '^WWLib/Dsurface.cpp$' -e '^WWLib/Video.cpp$' -e '^WWLib/Convert.cpp$' -e '^WWLib/Shape.cpp$' | tr '\n' ' ')
OBJS=()
for src in $SOURCES; do
    obj="$OUT/obj/$(basename "$src" .cpp).o"
    g++ "${CXXFLAGS[@]}" "${INC[@]}" -c "$P/$src" -o "$obj"
    OBJS+=("$obj")
done
gcc "${CFLAGS[@]}" -iquote "$P/Platform" -c "$P/Platform/win32_file.c" -o "$OUT/obj/win32_file.o"
gcc "${CFLAGS[@]}" -iquote "$P/Platform" -c "$T/host_stubs.c" -o "$OUT/obj/host_stubs.o"
PLAT=("$OUT/obj/win32_file.o" "$OUT/obj/host_stubs.o")

status=0
if [ "$MODE" != "--oracle-only" ]; then
    g++ "${CXXFLAGS[@]}" "${INC[@]}" "$T/wwlib_test.cpp" "${OBJS[@]}" "${PLAT[@]}" -o "$OUT/wwlib_test"
    python3 -I "$T/compare.py" "$OUT/wwlib_test" "$RA2_INSTALL_DIR" || status=1
fi
if [ "$MODE" != "--mix-only" ]; then
    g++ "${CXXFLAGS[@]}" "${INC[@]}" "$T/vectors.cpp" "${OBJS[@]}" "${PLAT[@]}" -o "$OUT/vectors"
    (cd "$ROOT" && uv run -q --with unicorn==2.1.1 --with pefile python -I "$T/oracle_compare.py" "$OUT/vectors") || status=1
fi
exit $status
