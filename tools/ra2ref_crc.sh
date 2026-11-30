#!/usr/bin/env bash
# RA2 PPC, GNU General Public License version 3 (LICENSE).
#
# The reference's per-frame sync hash of one scripted skirmish, from a
# fresh start of ra2ref (hidden Xvfb, sound in the null sink):
#
#   tools/ra2ref_crc.sh OUT.txt [FRAMES [DETAIL_FRAME [SCRIPT]]]
#
# Starts game.exe at 640x480, attaches tools/ra2ref-peek/ra2crc.exe (a
# Win32 debugger run in the reference's prefix: a breakpoint at
# 0x00540676, just before MainLoop's Frame++; one line per frame with the
# hash of ComputeFrameCRC's sum without its draws and the scenario
# generator's state, see ra2crc.c), drives the menus with SCRIPT (default
# tests/autotest/ref-crc-skirmish.txt), waits for FRAMES frames (default
# 600) and stops the reference. The seed it played with is the "# seed"
# line of OUT.txt: run the port with RA2_SEED=<it> RA2_AI_COUNTRY=Africans
# RA2_CRC_LOG=1 (tests/autotest/phase5-crc.txt) and compare with
# tools/compare_crc.py OUT.txt <port log>.
#
# ra2ref is shared: the session holds the lock directory RA2REF_LOCK
# (default .ra2ref-lock in the main checkout) and gives up when another
# session holds it.
set -euo pipefail

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT/tools/local-env.sh"
REF="$ROOT/tools/ra2ref.sh"
[[ $# -ge 1 ]] || { sed -n 4,21p "$0" | sed 's/^# \{0,1\}//'; exit 1; }
out=$(realpath -m "$1")
frames=${2:-600}
detail=${3:--1}
script=${4:-$ROOT/tests/autotest/ref-crc-skirmish.txt}
MAIN=$(dirname "$(git -C "$ROOT" rev-parse --path-format=absolute --git-common-dir)")
LOCK=${RA2REF_LOCK:-$MAIN/.ra2ref-lock}
WORK="${RA2REF_DIR:?set RA2REF_DIR in local.env}"

mkdir "$LOCK" 2>/dev/null || { echo "ra2ref_crc: $LOCK is held by another session" >&2; exit 1; }
trap '"$REF" stop >/dev/null 2>&1 || true; rmdir "$LOCK" 2>/dev/null || true' EXIT

exe="$WORK/ra2crc.exe"
src="$ROOT/tools/ra2ref-peek/ra2crc.c"
if [[ ! -f "$exe" || "$src" -nt "$exe" ]]; then
    i686-w64-mingw32-gcc -O2 "$src" -o "$exe"
fi

"$REF" stop >/dev/null 2>&1 || true
sleep 2
# The game saves the chosen map and players in ra2.ini: put back the
# phase 4 comparison's skirmish (ScenIndex=1 is MP06T2, written by
# ra2ref.sh start; Slot01=6,5,4 the computer player Africans) so that
# every run plays the same game. The "# seed ... scenario" line of OUT.txt
# names the map that was played.
ini="$WORK/game/ra2.ini"
if [[ -f "$ini" ]]; then
    sed -i -E -e "s/^Slot01=.*/Slot01=6,5,4\r/" "$ini"
fi
RA2REF_SCEN_INDEX=${RA2REF_SCEN_INDEX:-1} RA2REF_RES=640x480 "$REF" start >/dev/null 2>&1 </dev/null
# The first start after a while takes ~40 s to the main menu.
sleep "${RA2REF_MENU_WAIT:-50}"
: >"$out"
# Proton's wine directly (the Proton wrapper waits for steam.exe).
WINEPREFIX="$WORK/compatdata/pfx" DISPLAY="${RA2REF_DISPLAY:-:80}" \
    "$PROTON_DIR/files/bin/wine" "Z:${exe//\//\\}" "Z:${out//\//\\}" "$frames" "$detail" \
    </dev/null >"$WORK/ra2crc.log" 2>&1 &
crc=$!
sleep 4
"$REF" run "$script" >/dev/null
# 600 frames at the skirmish's speed and the breakpoint's cost: give it
# up to 10 minutes.
# (m5.8: RA2REF_CRC_TIMEOUT seconds for longer runs; RA2REF_CRC_WAIT as before.)
for _ in $(seq "${RA2REF_CRC_TIMEOUT:-${RA2REF_CRC_WAIT:-600}}"); do
    kill -0 "$crc" 2>/dev/null || break
    sleep 1
done
kill "$crc" 2>/dev/null || true
grep -c '^CRC frame' "$out" | sed 's/^/ra2ref_crc: frames written: /'
head -n 2 "$out"
