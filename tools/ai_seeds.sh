#!/bin/bash
# RA2 PPC, GNU General Public License version 3 (LICENSE).
#
# The skirmish AI over a fixed set of seeds (host build): runs
# tests/autotest/phase5-ai-game.txt (a whole game against a passive
# player) once per seed with RA2_AI_LOG=1 and prints one summary per seed:
# the result, the first unload, the unloads per harvester, the AI's build order, the defenses the
# chooser picked, the teams in the order they were made, the first attack,
# the frame the player was defeated and the logic time. Decisions made by
# random draws (team choice, defense pick, placement, targets) thus show
# up as a distribution over the seeds instead of one expected outcome.
#
#   tools/ai_seeds.sh [OUTDIR] [SEED ...]
#
# The games run without the frame wait and stop at frame RA2_AI_FRAMES
# (default 70700, 20 minutes of game time).
# OUTDIR (default: a new directory under $TMPDIR) keeps each seed's log
# (<seed>.log); without seeds the fixed set below runs. Exit status 1
# when a seed's game did not pass.

ROOT=$(cd "$(dirname "$0")/.." && pwd)
OUT=${1:-$(mktemp -d "${TMPDIR:-/tmp}/ra2-ai-seeds.XXXXXX")}
shift || true
SEEDS=("$@")
[ ${#SEEDS[@]} -eq 0 ] && SEEDS=(0x0017F21C 0x017E9022 0x01D1B1A1 0x00347ACE 0x02A5C3E7)
mkdir -p "$OUT"
# 20 minutes of game time at 60 frames a second (the game speed's rate):
# the logic runs without the frame wait (RA2_FAST) and a game that has not
# ended by then fails (RA2_MAX_FRAME, the script's fail_log).
FRAMES=${RA2_AI_FRAMES:-70700}
status=0
for seed in "${SEEDS[@]}"; do
    script="$OUT/$seed.txt"
    sed -e "s/^env RA2_SEED .*/env RA2_SEED $seed/" \
        -e "s/^env RA2_AI_COUNTRY .*/&\nenv RA2_AI_LOG 1\nenv RA2_FAST 1\nenv RA2_MAX_FRAME $FRAMES\nfail_log Frame limit $FRAMES reached/" \
        "$ROOT/tests/autotest/phase5-ai-game.txt" > "$script"
    log="$OUT/$seed.log"
    (cd "$OUT" && RA2_HOST_SCRIPT="$script" RA2_HOST_SECONDS=1600 timeout 1700 "$ROOT/tools/host_run.sh" > "$log" 2>&1)
    result=$(grep -o "result=[a-z]*" "$log" | tail -1)
    [ "$result" = "result=pass" ] || status=1
    echo "== seed $seed ${result:-result=none}"
    grep -m1 "gathers its units" "$log" | sed 's/^ *[0-9]* /   /'
    echo "   build: $(grep -o "AI Computer places [A-Z0-9]* at [0-9,]* (frame [0-9]*)" "$log" \
        | sed 's/AI Computer places \([A-Z0-9]*\) at [0-9,]* (frame \([0-9]*\))/\1@\2/' | tr '\n' ' ')"
    echo "   defenses: $(grep -o "AIDEF frame [0-9]* .* [A-Z0-9]* at [0-9,]*" "$log" \
        | awk '{print $(NF-2)}' | sort | uniq -c | awk '{printf "%s x%s ", $2, $1}')"
    echo "   first unload: $(grep -m1 -o "unloads .* at frame [0-9]*" "$log" | grep -o "frame [0-9]*")"
    echo "   unloads: $(grep -o "HARV [0-9]* unloads" "$log" | sort | uniq -c | awk '{printf "%s x%s ", $3, $1}')"
    echo "   teams: $(grep -o "Creating a new team named '[^']*'" "$log" | sed "s/Creating a new team named //" \
        | awk '{a[$0]++; if (a[$0]==1) o[++n]=$0} END {for (i=1;i<=n;i++) printf "%s x%d ", o[i], a[o[i]]}')"
    echo "   first attack: $(grep -m1 -o "(Computer) attacks .*" "$log")"
    echo "   defeated: $(grep -m1 -o "<human player> is defeated at frame [0-9]*" "$log" | grep -o "[0-9]*$")"
    grep "Logic:" "$log" | tail -2 | sed 's/^ *[0-9]* /   /'
done
echo "logs: $OUT"
exit $status
