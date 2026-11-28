#!/usr/bin/env bash
set -euo pipefail

# Host test of the reconstructed CSF string table (retro68/RA2/Stringtable.cpp;
# 32-bit Linux build like tests/wwlib, no Mac needed): mounts LANGUAGE.MIX,
# loads RA2.CSF through StringTable::LoadFile and compares counts, digests
# and a few looked-up strings with an independent Python parse of the
# user's file (compare.py), and which entry every lookup finds with the
# exe's own qsort/bsearch in the Unicorn oracle (oracle_compare.py). Build output goes to $CSF_TEST_OUT (default: a
# temp dir), never into the repository.
#
#   tests/csf/run.sh [LABEL...]

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
. "$ROOT/tools/local-env.sh"
OUT="${CSF_TEST_OUT:-${TMPDIR:-/tmp}/ra2-csf-test}"
mkdir -p "$OUT/obj"
P="$ROOT/retro68"
T="$ROOT/tests/csf"
INC=(-iquote "$P" -iquote "$P/RA2" -iquote "$P/WWLib" -iquote "$P/Platform" -idirafter "$P/Platform/win32-include")
CXXFLAGS=(-m32 -g -O1 -std=gnu++98 -fshort-wchar -finput-charset=ISO-8859-1 -Wall -Wno-unused-parameter -Wno-stringop-truncation)
CFLAGS=(-m32 -g -O1 -std=gnu99 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -Wall -Wno-unused-parameter)

SOURCES=$(sed -n '/^set(RA2_WWLIB_SOURCES/,/^)/p' "$P/WWLib/WWLib.cmake" | sed '/^set(/d;/^)/d;s/^ *//;/^$/d')
# The drawing files need DirectDraw and the game's globals (tests/shape
# covers them).
SOURCES=$(printf '%s\n' $SOURCES | grep -v -e '^WWLib/Dsurface.cpp$' -e '^WWLib/Video.cpp$' -e '^WWLib/Convert.cpp$' -e '^WWLib/Shape.cpp$' | tr '\n' ' ')
OBJS=()
for src in $SOURCES RA2/Stringtable.cpp; do
    obj="$OUT/obj/$(basename "$src" .cpp).o"
    g++ "${CXXFLAGS[@]}" "${INC[@]}" -c "$P/$src" -o "$obj"
    OBJS+=("$obj")
done
gcc "${CFLAGS[@]}" -iquote "$P/Platform" -c "$P/Platform/win32_file.c" -o "$OUT/obj/win32_file.o"
gcc "${CFLAGS[@]}" -iquote "$P/Platform" -c "$T/csf_stubs.c" -o "$OUT/obj/csf_stubs.o"
g++ "${CXXFLAGS[@]}" "${INC[@]}" "$T/csf_test.cpp" "${OBJS[@]}" "$OUT/obj/win32_file.o" "$OUT/obj/csf_stubs.o" -o "$OUT/csf_test"

# Default labels: the title screen (Init.CPP 0x00516560), WinMain's error
# box labels and a label that does not exist.
if [ $# -eq 0 ]; then
    set -- TXT_COPYRIGHT GUI:WWBrand GUI:LoadingEx TXT_SHORT_TITLE TXT_PREPARECOM_FAILED \
        txt_copyright NO_SUCH_LABEL_TEST
fi
status=0
python3 -I "$T/compare.py" "$OUT/csf_test" "$RA2_INSTALL_DIR" "$@" | tee "$OUT/compare.txt" || status=1

# The label each lookup finds, from the exe's own qsort/bsearch (Unicorn).
want=$(cd "$ROOT" && uv run -q --with unicorn==2.1.1 --with pefile python -I "$T/oracle_compare.py" "$RA2_INSTALL_DIR")
got=$(grep '^MAP ' "$OUT/compare.txt" || true)
if [ -n "$got" ] && [ "$got" = "$want" ]; then
    echo "ok   lookups match the exe's qsort/bsearch ($want)"
else
    echo "FAIL lookups: oracle $want, port ${got:-none}"
    status=1
fi
exit $status
