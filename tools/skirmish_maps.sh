#!/bin/bash
# RA2 PPC, GNU General Public License version 3 (LICENSE).
#
# Phase 7 m7.4: every skirmish map of the install against computer
# players (host build). Asks the game for its map list (Skirmish.cpp's
# test driver, RA2_SKIRMISH_MAP=list), then runs
# tests/autotest/phase7-map.txt once per map that a skirmish mode offers,
# with the map's most players (one human, the rest easy computer players
# unless RA2_SKIRMISH_AI says otherwise), without the frame wait, until
# frame RA2_MAP_FRAMES (default 6000, 100 s of game time at 60 fps), and
# prints one line per map:
#
#   <file> <players> <theater> <result> starts=<n> bases=<n> placed=<n>
#   units=<n> unported=<n> <first error>
#
# result: pass (frame limit reached), fail/timeout (the script's verdict)
# or crash (no verdict: the game died; the log's tail shows where).
# bases: computer players that planned their base (MCV deployed); placed:
# buildings the computer players placed; units: start units made.
#
#   tools/skirmish_maps.sh [OUTDIR] [MAP ...]
#
# OUTDIR (default: a new directory under $TMPDIR) keeps each map's log
# (<map>.log) and the summary (summary.txt); without maps every skirmish
# map runs. RA2_SKIRMISH_MODE, RA2_SKIRMISH_OPTIONS, RA2_SKIRMISH_AI,
# RA2_SKIRMISH_PLAYERS and RA2_SEED pass through to the game. Exit status
# 1 when a map did not pass.

ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$(mktemp -d "${TMPDIR:-/tmp}/ra2-maps.XXXXXX")}
shift || true
MAPS=("$@")
FRAMES=${RA2_MAP_FRAMES:-6000}
SCRIPT="$ROOT/tests/autotest/phase7-map.txt"
mkdir -p "$OUT"
# Its own build (RA2_HOST_BUILD), run with --run-only: the sources may
# change while the series runs.
export RA2_HOST_BUILD="$OUT/host"
"$ROOT/tools/host_run.sh" --build-only > "$OUT/build.log" 2>&1 || { echo "build failed: $OUT/build.log"; exit 1; }
if [ ${#MAPS[@]} -eq 0 ]; then
    (cd "$OUT" && RA2_SKIRMISH_MAP=list RA2_HOST_SCRIPT="$SCRIPT" RA2_HOST_SECONDS=60 timeout 120 \
        "$ROOT/tools/host_run.sh" --run-only > "$OUT/list.log" 2>&1)
    mapfile -t MAPS < <(grep -o "Skirmish map [0-9]*: [^ ]* .*skirmish modes \[[0-9,][0-9,]*\] present" \
        "$OUT/list.log" | awk '{print $4}')
fi
echo "${#MAPS[@]} maps, $FRAMES frames each; logs: $OUT"
status=0
: > "$OUT/summary.txt"
for map in "${MAPS[@]}"; do
    log="$OUT/$map.log"
    (cd "$OUT" && RA2_SKIRMISH_MAP="$map" RA2_MAX_FRAME="$FRAMES" RA2_HOST_SCRIPT="$SCRIPT" \
        RA2_HOST_SECONDS=1000 timeout 1100 "$ROOT/tools/host_run.sh" --run-only > "$log" 2>&1)
    result=$(grep -o "host script: result=[a-z]*" "$log" | tail -1 | sed 's/.*=//')
    [ -n "$result" ] || result=crash
    [ "$result" = pass ] || status=1
    players=$(grep -o "RA2_SKIRMISH_MAP: .*, [0-9]* players" "$log" | head -1 | grep -o "[0-9]* players" | cut -d' ' -f1)
    theater=$(grep -o "Map summary: [^,]*, theater [A-Z]*" "$log" | head -1 | awk '{print $NF}')
    starts=$(grep -c "Assigning Starting Points for house" "$log")
    bases=$(grep -c "Computer plans its base" "$log")
    placed=$(grep -c "AI Computer places" "$log")
    units=$(grep -o "Start units: .*budget [0-9]*" "$log" | head -1 | grep -o "[0-9]*$")
    unported=$(grep -o "unported: .*" "$log" | sort -u | wc -l)
    error=$(grep -m1 -E "host script: FAIL|[^H]FAIL[^:]|Error|error:|ASSERT|Segmentation|Aborted|core dumped" "$log" | sed 's/^ *[0-9]* //' | cut -c1-100)
    line="$map ${players:-?} ${theater:-?} $result starts=$starts bases=$bases placed=$placed budget=${units:-?} unported=$unported ${error}"
    echo "$line"
    echo "$line" >> "$OUT/summary.txt"
done
echo "summary: $OUT/summary.txt"
exit $status
