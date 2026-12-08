#!/bin/bash
# Run a list of host autotests in parallel against the last host build
# (tools/host_run.sh --run-only, no compile). Build first with
# tools/host_run.sh (RA2_YURI=1 / RA2_LANGUAGE=english as needed).
#
#   tools/host_suite.sh german  JOBS [LIST]   # .host-out, German data
#   tools/host_suite.sh english JOBS [LIST]   # .host-out-en, RA2_EN_INSTALL_DIR
#   tools/host_suite.sh yuri    JOBS [LIST]   # .host-out-yuri, RA2_YURI=1
#
# LIST: lines "name script.txt [VAR=val ...]" or just "script.txt"
# (default tests/suites/german.txt, for yuri tests/suites/yr.txt).
# Results: .host-out-suite-<variant>/results.txt, logs in <name>/run.log.

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT/tools/local-env.sh"
V=${1:?variant german|english|yuri}; J=${2:-4}
case $V in
  german)  BIN=$ROOT/.host-out/ra2host; LIST=${3:-$ROOT/tests/suites/german.txt}
           ENVS="RA2_LANGUAGE=german" ;;
  english) BIN=$ROOT/.host-out-en/ra2host; LIST=${3:-$ROOT/tests/suites/german.txt}
           export RA2_INSTALL_DIR="${RA2_EN_INSTALL_DIR:?set RA2_EN_INSTALL_DIR in local.env}"
           ENVS="RA2_LANGUAGE=english" ;;
  yuri)    BIN=$ROOT/.host-out-yuri/ra2host; LIST=${3:-$ROOT/tests/suites/yr.txt}
           ENVS="RA2_YURI=1" ;;
  *) echo "unknown variant $V" >&2; exit 2 ;;
esac
BASE=$ROOT/.host-out-suite-$V; mkdir -p "$BASE"; : > "$BASE/results.txt"

one() {
  set -- $1
  if [ $# -eq 1 ]; then n=${1%.txt}; s=$1; shift; else n=$1; s=$2; shift 2; fi
  d=$BASE/$n; mkdir -p "$d"; ln -sfn "$BIN" "$d/ra2host"
  t=$(grep -m1 '^timeout' "$ROOT/tests/autotest/$s" | awk '{print $2}'); t=${t:-600}
  cd "$d" || return; start=$(date +%s)
  env $ENVS "$@" RA2_HOST_BUILD="$d" RA2_HOST_SCRIPT="$ROOT/tests/autotest/$s" \
    timeout $((t+120)) "$ROOT/tools/host_run.sh" --run-only > run.log 2>&1
  rc=$?
  res=$(grep -a 'host script: result' run.log | tail -1 | sed 's/.*result=//')
  [ -z "$res" ] && grep -aq expect_exit "$ROOT/tests/autotest/$s" && res="exit-as-expected?"
  echo "$n rc=$rc result=${res:-none} $(( $(date +%s)-start ))s" >> "$BASE/results.txt"
}
export -f one; export ROOT BASE BIN ENVS
grep -v -e '^#' -e '^$' "$LIST" | tr '\n' '\0' | xargs -0 -P "$J" -I{} bash -c 'one "{}"'
echo DONE >> "$BASE/results.txt"
