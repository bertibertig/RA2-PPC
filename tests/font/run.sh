#!/usr/bin/env bash
set -euo pipefail

# Host test of the reconstructed BitFont and text print functions (32-bit
# Linux build, no Mac needed): font_test loads GAME.FNT through the MIX
# archives of the user's install and prints into 16-bit surfaces;
# compare.py checks the header fields, string widths and every pixel
# against an independent Python renderer of the same font file, and the
# title screen's text against the Windows screenshot
# (.ra2ref-out/ref-title.png, text mask only) when it exists.
# Build output and pictures go to $FONT_TEST_OUT (default: a temp dir),
# never into the repository.
#
#   tests/font/run.sh

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
. "$ROOT/tools/local-env.sh"
OUT="${FONT_TEST_OUT:-${TMPDIR:-/tmp}/ra2-font-test}"
mkdir -p "$OUT/obj"
P="$ROOT/retro68"
T="$ROOT/tests/font"
# The stub directory comes last: Xsurface.cpp finds the real Blitter.h next
# to itself once it exists.
INC=(-iquote "$P" -iquote "$P/WWLib" -iquote "$P/RA2" -iquote "$P/Platform"
     -idirafter "$P/Platform/win32-include" -iquote "$T/stub")
CXXFLAGS=(-m32 -g -O1 -std=gnu++98 -fshort-wchar -finput-charset=ISO-8859-1 -Wall -Wno-unused-parameter -Wno-stringop-truncation)
CFLAGS=(-m32 -g -O1 -std=gnu99 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -Wall -Wno-unused-parameter)

SOURCES=$(sed -n '/^set(RA2_WWLIB_SOURCES/,/^)/p' "$P/WWLib/WWLib.cmake" | sed '/^set(/d;/^)/d;s/^ *//;/^$/d')
# The drawing files need DirectDraw and the game's globals (tests/shape
# covers them).
SOURCES=$(printf '%s\n' $SOURCES | grep -v -e '^WWLib/Dsurface.cpp$' -e '^WWLib/Video.cpp$' -e '^WWLib/Convert.cpp$' -e '^WWLib/Shape.cpp$' | tr '\n' ' ')
# Not (yet) in WWLib.cmake: the font, the surfaces it draws into, and the
# text print functions of the game.
for extra in WWLib/Bitfont.cpp WWLib/Xsurface.cpp RA2/Dialog.cpp; do
    case " $SOURCES " in *" $extra "*) ;; *) SOURCES="$SOURCES $extra" ;; esac
done
OBJS=()
for src in $SOURCES; do
    obj="$OUT/obj/$(basename "$src" .cpp).o"
    g++ "${CXXFLAGS[@]}" "${INC[@]}" -c "$P/$src" -o "$obj"
    OBJS+=("$obj")
done
gcc "${CFLAGS[@]}" -iquote "$P/Platform" -c "$P/Platform/win32_file.c" -o "$OUT/obj/win32_file.o"
gcc "${CFLAGS[@]}" -iquote "$P/Platform" -c "$ROOT/tests/wwlib/host_stubs.c" -o "$OUT/obj/host_stubs.o"

# font_test.cpp holds UTF-8 literals (L"ÄÖÜäöüß").
g++ "${CXXFLAGS[@]}" -finput-charset=UTF-8 "${INC[@]}" "$T/font_test.cpp" "${OBJS[@]}" \
    "$OUT/obj/win32_file.o" "$OUT/obj/host_stubs.o" -o "$OUT/font_test"
python3 -I "$T/compare.py" "$OUT/font_test" "$RA2_INSTALL_DIR" "$OUT" "$ROOT/.ra2ref-out/ref-title.png"
