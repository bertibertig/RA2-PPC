#!/usr/bin/env bash
set -euo pipefail

# Ghidra headless wrapper for the Red Alert 2 project in re/ghidra/
# (git-ignored: the database contains the disassembled game). One Ghidra
# project "RA2" holds the Westwood modules: game.exe (Red Alert 2 1.006) and
# gamemd.exe (Yuri's Revenge 1.001, Phase 9). Third-party code (MSVC
# runtime, binkw32, Blowfish.dll, WOLAPI, SafeDisc remnants, the launchers)
# is not imported: the port replaces it at its API.
#
#   tools/ghidra_headless.sh import [MODULE...]   (re)import + auto-analysis
#                                                 (default: all modules)
#   tools/ghidra_headless.sh run MODULE Script.java [args]
#                                                 run a re/scripts post-script
#   tools/ghidra_headless.sh modules              list the module names
#
# MODULE is the file name, e.g. game.exe. Scripts in re/scripts/ only read
# the program or apply names/types that are also recorded in re/symbols/
# (tracked), so the database can be rebuilt any time.

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT_DIR/tools/local-env.sh"
GH="${GHIDRA_HOME:-/opt/ghidra}/support/analyzeHeadless"
EXE_DIR="${RA2_INSTALL_DIR:?set RA2_INSTALL_DIR in local.env}"
PROJ="$ROOT_DIR/re/ghidra"
MODULES=(game.exe gamemd.exe)
mkdir -p "$PROJ"
# One headless run at a time: the project is locked while Ghidra has it
# open, so parallel agents queue here instead of failing.
exec 9>"$PROJ/.headless.flock"
flock 9

case "${1:-}" in
    import)
        shift
        (( $# )) || set -- "${MODULES[@]}"
        for m in "$@"; do
            [[ -f "$EXE_DIR/$m" ]] || { echo "no $EXE_DIR/$m" >&2; exit 1; }
            "$GH" "$PROJ" RA2 -import "$EXE_DIR/$m" -overwrite \
                -max-cpu "${GHIDRA_CPUS:-8}" \
                -scriptPath "$ROOT_DIR/re/scripts" -postScript CountFunctions.java
        done ;;
    run)
        shift; m=$1 script=$2; shift 2
        "$GH" "$PROJ" RA2 -process "$m" -noanalysis \
            -scriptPath "$ROOT_DIR/re/scripts" -postScript "$script" "$@" ;;
    modules) printf '%s\n' "${MODULES[@]}" ;;
    *) sed -n '4,19p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac
