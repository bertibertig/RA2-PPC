#!/usr/bin/env bash
set -euo pipefail

# Builds the port (the same sources as retro68/CMakeLists.txt) as a 32-bit
# headless Linux program with Platform/host.c instead of the SDL shell, and
# runs it against a host bundle: the install's data items and map packs
# (symlinks; ra2.ini, which the game writes, a fresh copy for every run,
# tools/autotest_ini.py) plus RA2Fonts.dat and
# RA2Cursors.dat, RA2Resources.dat and RA2Voxel.dat.
# A debugging aid (gdb, fast turnaround); the Mac stays the reference. See
# Platform/host.c for the RA2_HOST_* variables. Taken over from Siedler 4 PPC.
# --asan builds with AddressSanitizer (own object dir, .host-out-asan).
#
#   tools/host_run.sh [--gdb] [--asan] [--build-only] [--run-only]
# --run-only runs the last build without compiling (e.g. a test series
# while the sources change; tools/skirmish_maps.sh).
# RA2_YURI=1 builds and runs Yuri's Revenge (gamemd.exe, Phase 9) in
# .host-out-yuri: -DRA2_YURI=1, its port data from gamemd.exe, the YR
# archives and map packs (*.yro) in the bundle.

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT/tools/local-env.sh"
GDB=0
ASAN=0
BUILD_ONLY=0
RUN_ONLY=0
for arg in "$@"; do
    case "$arg" in
        --gdb) GDB=1 ;;
        --asan) ASAN=1 ;;
        --build-only) BUILD_ONLY=1 ;;
        --run-only) RUN_ONLY=1 ;;
        *) sed -n '4,14p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
    esac
done
YURI="${RA2_YURI:-0}"
SUFFIX=
[ "$YURI" = 1 ] && SUFFIX=-yuri
if [ "$ASAN" = 1 ]; then
    OUT="${RA2_HOST_BUILD:-$ROOT/.host-out-asan$SUFFIX}"
else
    OUT="${RA2_HOST_BUILD:-$ROOT/.host-out$SUFFIX}"
fi
EXE=game.exe
[ "$YURI" = 1 ] && EXE=gamemd.exe
P="$ROOT/retro68"
mkdir -p "$OUT/obj"

INC=(-iquote "$P" -iquote "$P/RA2" -iquote "$P/WWLib" -iquote "$P/Platform"
     -idirafter "$P/Platform/win32-include")
LANGUAGE_UPPER=$(printf '%s' "${RA2_LANGUAGE:-german}" | tr '[:lower:]' '[:upper:]')
DEFS=(-DRA2_LANGUAGE_"$LANGUAGE_UPPER"=1 -DRA2_DEBUG_BUILD=1)
[ "$YURI" = 1 ] && DEFS+=(-DRA2_YURI=1)
CFLAGS=(-m32 -g -O0 -std=gnu99 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -Wall -Wextra -Wno-unused-parameter)
CXXFLAGS=(-m32 -g -O0 -std=gnu++98 -fshort-wchar -finput-charset=ISO-8859-1 -Wall -Wno-unused-parameter)
SAN=()
if [ "$ASAN" = 1 ]; then
    SAN=(-fsanitize=address -fno-omit-frame-pointer)
    CFLAGS+=("${SAN[@]}")
    CXXFLAGS+=("${SAN[@]}")
fi

# Source lists from CMakeLists.txt and, once it exists, WWLib/WWLib.cmake
# (one path per line between "set(<LIST>" and ")"; # lines are comments).
sources() { # list-name file
    [ -f "$2" ] || return 0
    sed -n "/^set($1\$/,/^)/p;/^set($1 /,/^)/p" "$2" | sed '/^set(/d;/^)/d;/^ *#/d;s/^ *//;s/ *#.*//;/^$/d'
}
mapfile -t PLATFORM < <(sources RA2_PLATFORM_SOURCES "$P/CMakeLists.txt")
mapfile -t GAME < <(sources RA2_GAME_SOURCES "$P/CMakeLists.txt")
mapfile -t WWLIB < <(sources RA2_WWLIB_SOURCES "$P/WWLib/WWLib.cmake")
mapfile -t BINK < <(sources RA2_BINK_SOURCES "$P/CMakeLists.txt")

if [ "$RUN_ONLY" != 1 ]; then
OBJS=()
compile() { # compiler source flags...
    local cc=$1 src=$2 obj="$OUT/obj/$(echo "$2" | tr '/' '_').o"
    shift 2
    if [ ! -f "$obj" ] || [ "$P/$src" -nt "$obj" ] ||
       [ -n "$(find "$P/RA2" "$P/WWLib" "$P/Platform" -name '*.h' -newer "$obj" -print -quit 2>/dev/null)" ]; then
        "$cc" "$@" "${DEFS[@]}" "${INC[@]}" -c "$P/$src" -o "$obj"
    fi
    OBJS+=("$obj")
}
# The Bink decoder (FFmpeg's files, LGPL): no warnings, as in CMakeLists.txt.
for f in "${BINK[@]}"; do
    compile gcc "$f" -m32 -g -O2 -std=gnu99 -w -I"$P/third_party/bink/compat" -I"$P/third_party/bink"
done
for f in "${PLATFORM[@]}" Platform/host.c; do
    case "$f" in
        *.cpp) compile g++ "$f" "${CXXFLAGS[@]}" -Wextra -iquote "$P/third_party/bink" ;;
        *) compile gcc "$f" "${CFLAGS[@]}" ;;
    esac
done
for f in "${WWLIB[@]}" "${GAME[@]}"; do
    case "$f" in
        *.c) compile gcc "$f" "${CFLAGS[@]}" ;;
        # x87 results as game.exe's (Matrix3d.h): SSE2 math, no contraction.
        RA2/Matrix3d.cpp|RA2/Motlib.cpp|RA2/Voxdraw.cpp|RA2/Voxel.cpp|RA2/Voxlib.cpp)
            compile g++ "$f" "${CXXFLAGS[@]}" -msse2 -mfpmath=sse -ffp-contract=off ;;
        # m5.3 combat: doubles as on the PPC, rounding toward zero at run
        # time (Combat.h Combat_Chop).
        RA2/Combat.cpp|RA2/Anim.cpp|RA2/Bullet.cpp|RA2/Techno.cpp|RA2/Object.cpp|RA2/Unit.cpp|RA2/Infantry.cpp|RA2/Building.cpp|\
        RA2/Foot.cpp|RA2/FootPath.cpp|RA2/AStar.cpp|RA2/Locomotion.cpp|RA2/DriveLocomotion.cpp|RA2/WalkLocomotion.cpp|RA2/MapZones.cpp|\
        RA2/Factory.cpp|RA2/Production.cpp|RA2/House.cpp|RA2/Tiberium.cpp|\
        RA2/ShipLocomotion.cpp|RA2/FlyLocomotion.cpp|RA2/Aircraft.cpp|\
        RA2/JumpjetLocomotion.cpp|RA2/MapNearby.cpp|\
        RA2/RocketLocomotion.cpp|RA2/SpawnManager.cpp|RA2/RocketTest.cpp|RA2/CaptureManager.cpp|RA2/SlaveManager.cpp|\
        RA2/HoverLocomotion.cpp|RA2/TeleportLocomotion.cpp|RA2/SpawnTest.cpp|\
        RA2/FootCargo.cpp)
            compile g++ "$f" "${CXXFLAGS[@]}" -msse2 -mfpmath=sse -ffp-contract=off -frounding-math ;;
        # m5.5: the skirmish AI (the same rounding).
        RA2/HouseAI.cpp|RA2/Base.cpp)
            compile g++ "$f" "${CXXFLAGS[@]}" -msse2 -mfpmath=sse -ffp-contract=off -frounding-math ;;
        # Phase 5 finishing (skirmish-start): the crate timers (the same rounding).
        RA2/Crate.cpp)
            compile g++ "$f" "${CXXFLAGS[@]}" -msse2 -mfpmath=sse -ffp-contract=off -frounding-math ;;
        *) compile g++ "$f" "${CXXFLAGS[@]}" ;;
    esac
done
g++ -m32 -g -rdynamic "${SAN[@]}" -o "$OUT/ra2host" "${OBJS[@]}" -lm
fi
[ "$BUILD_ONLY" = 1 ] && exit 0

# The game root as on the Mac: the data items os9-emu.sh deploys and the
# multiplayer map packs (*.mmx), as symlinks into the install, checked on
# every run (a bundle made before an item was added gets it too).
BUNDLE="$OUT/bundle"
ITEMS="${RA2_DATA_ITEMS:-ra2.mix language.mix ecache44.mix multi.mix theme.mix maps01.mix maps02.mix movies01.mix movies02.mix ALL01T.sav}"
PACK_RE='\.mmx$'
if [ "$YURI" = 1 ]; then
    # As RA2_YURI_DATA_ITEMS in retro68/CMakeLists.txt.
    ITEMS="$ITEMS ra2md.mix langmd.mix expandmd01.mix mapsmd03.mix movmd03.mix multimd.mix thememd.mix"
    PACK_RE='\.(mmx|yro)$'
fi
mkdir -p "$BUNDLE"
PACKS=$(cd "${RA2_INSTALL_DIR:?set RA2_INSTALL_DIR in local.env}" && ls -1 | grep -i -E "$PACK_RE" || true)
for item in $ITEMS $PACKS; do
    src="$RA2_INSTALL_DIR/$item"
    # The Steam install spells some items in capitals (MULTI.MIX,
    # MOVIES01.MIX, RA2.INI): look them up regardless of case, as HFS does.
    if [ ! -e "$src" ]; then
        real=$(cd "$RA2_INSTALL_DIR" && ls -1 | grep -i -x -F -- "$item" | head -n 1 || true)
        [ -n "$real" ] && src="$RA2_INSTALL_DIR/$real"
    fi
    [ -e "$src" ] || continue
    [ "$(readlink "$BUNDLE/$item" 2>/dev/null)" = "$src" ] || ln -sfn "$src" "$BUNDLE/$item"
done
# ra2.ini, which the game rewrites (the skirmish's map and players): every
# run starts from the install's with the fixed skirmish set-up of the
# autotests (tools/autotest_ini.py; the map dialog's second row is
# MP06T2). RA2_HOST_KEEP_INI=1 keeps what the last run saved.
if [ "${RA2_HOST_KEEP_INI:-0}" != 1 ] || [ ! -f "$BUNDLE/ra2.ini" ]; then
    python3 -I "$ROOT/tools/autotest_ini.py" "$BUNDLE/ra2.ini"
fi
# Yuri's Revenge reads RA2MD.INI (retro68/RA2/FileNames.h); the install
# has none, so it starts from the same set-up.
if [ "$YURI" = 1 ] && { [ "${RA2_HOST_KEEP_INI:-0}" != 1 ] || [ ! -f "$BUNDLE/ra2md.ini" ]; }; then
    # 800x600: gamemd.exe does not set 640x480 (ra2ref: "Grafikmodus
    # konnte nicht eingestellt werden"); RA2_HOST_YURI_RES overrides.
    res="${RA2_HOST_YURI_RES:-800x600}"
    sed -E -e "s/^ScreenWidth=[0-9]+/ScreenWidth=${res%x*}/" -e "s/^ScreenHeight=[0-9]+/ScreenHeight=${res#*x}/" \
        "$BUNDLE/ra2.ini" > "$BUNDLE/ra2md.ini"
fi

# GDI text (Platform/gdi_text.c).
if [ ! -f "$BUNDLE/RA2Fonts.dat" ] || [ "$ROOT/tools/make_fonts.py" -nt "$BUNDLE/RA2Fonts.dat" ]; then
    python3 -I "$ROOT/tools/make_fonts.py" "$BUNDLE/RA2Fonts.dat" >/dev/null
fi

# The Windows mouse pointer from the user's game.exe (Platform/cursor.c).
if [ ! -f "$BUNDLE/RA2Resources.dat" ] || [ "$ROOT/tools/make_resources.py" -nt "$BUNDLE/RA2Resources.dat" ]; then
    python3 -I "$ROOT/tools/make_resources.py" "$RA2_INSTALL_DIR/$EXE" "$BUNDLE/RA2Resources.dat" >/dev/null
fi
if [ ! -f "$BUNDLE/RA2Cursors.dat" ] || [ "$ROOT/tools/make_cursors.py" -nt "$BUNDLE/RA2Cursors.dat" ]; then
    python3 -I "$ROOT/tools/make_cursors.py" "$RA2_INSTALL_DIR/$EXE" "$BUNDLE/RA2Cursors.dat" >/dev/null
fi

# The voxel normal tables from the user's game.exe (RA2/Voxdraw.cpp).
if [ ! -f "$BUNDLE/RA2Voxel.dat" ] || [ "$ROOT/tools/make_voxeldata.py" -nt "$BUNDLE/RA2Voxel.dat" ]; then
    python3 -I "$ROOT/tools/make_voxeldata.py" "$RA2_INSTALL_DIR/$EXE" "$BUNDLE/RA2Voxel.dat" >/dev/null
fi

# Autotest shots (relative paths in the scripts) land in .host-out/, never
# in the checkout: they are pictures of the game.
for var in RA2_HOST_SCRIPT RA2_HOST_SHOT; do
    val="${!var:-}"
    if [ -n "$val" ] && [ "${val#/}" = "$val" ]; then
        export "$var=$PWD/$val"
    fi
done
cd "$OUT"
if [ "$GDB" = 1 ]; then
    exec env RA2_ROOT="$BUNDLE" gdb -batch -ex run -ex bt --args "$OUT/ra2host"
fi
exec env RA2_ROOT="$BUNDLE" "$OUT/ra2host"
