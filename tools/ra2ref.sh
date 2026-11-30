#!/usr/bin/env bash
set -euo pipefail

# Windows reference: runs the original game.exe (Alarmstufe Rot 2 1.006,
# German data) under Proton on a private Xvfb display, so it never covers
# the user's desktop, with its sound in a private PulseAudio null sink, and
# drives it with xdotool. The install tree (RA2_INSTALL_DIR) is never
# written to: the game runs from a copy made of real directories and
# symlinked files (cp -rs); the files the game writes (ra2.ini, saves,
# logs) are real files in RA2REF_DIR.
#
#   tools/ra2ref.sh start             set up (once) and launch the game
#   tools/ra2ref.sh shot [file.png]   screenshot of the private screen
#   tools/ra2ref.sh click X Y [btn]   click at screen coordinates (3 = right)
#   tools/ra2ref.sh move X Y          move the mouse
#   tools/ra2ref.sh key KEY...        xdotool key names (Escape, Return, F1)
#   tools/ra2ref.sh type TEXT         type text
#   tools/ra2ref.sh run SCRIPT        drive the running game from a script
#                                     (tests/autotest format, see cmd_run)
#   tools/ra2ref.sh record OUT.wav SECONDS   record the null sink (the game's sound)
#   tools/ra2ref.sh view              live read-only window for watching
#   tools/ra2ref.sh wine CMD...       run a program in the reference prefix
#   tools/ra2ref.sh status|log|stop|reset
#
# Variables: RA2REF_DIR (work dir), RA2REF_DISPLAY (default :80; JA2 uses
# :77, Mana :78, Siedler 4 :79), RA2REF_RES (screen size, default 800x600),
# RA2REF_GAME_RES (WxH written into the copy's ra2.ini [Video], default the
# screen size), RA2REF_EXE (game.exe, or gamemd.exe for Yuri's Revenge),
# RA2REF_AUDIO=1 to hear the game (default: null sink ra2ref_null; never
# audible on the desktop), RA2REF_DDRAW=wine|native (default wine: Wine's
# builtin ddraw), RA2REF_TRACE=ddraw,dsound,... counts Wine API calls per
# function into $RA2REF_DIR/trace-counts.txt (API inventory),
# RA2REF_SCEN_INDEX ([Skirmish] ScenIndex written at every start, default
# 0 as in the port's autotests: tools/autotest_ini.py).

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
. "$ROOT_DIR/tools/local-env.sh"
GAME_SRC="${RA2_INSTALL_DIR:?set RA2_INSTALL_DIR in local.env (see local.env.example)}"
PROTON="${PROTON_DIR:?set PROTON_DIR in local.env}/proton"
WORK="${RA2REF_DIR:?set RA2REF_DIR in local.env}"
DISP="${RA2REF_DISPLAY:-:80}"
RES="${RA2REF_RES:-800x600}"
GAME_RES="${RA2REF_GAME_RES:-$RES}"
EXE="${RA2REF_EXE:-game.exe}"
# game.exe exits unless the launcher's mutex exists (docs/findings.md,
# "Start"): start it through the launcher, which creates it.
LAUNCH=Ra2.exe
[[ "$EXE" == gamemd.exe ]] && LAUNCH=YURI.exe
DDRAW="${RA2REF_DDRAW:-wine}"
OUT_DIR="${RA2REF_OUT_DIR:-$ROOT_DIR/.ra2ref-out}"
GAME="$WORK/game"

export STEAM_COMPAT_DATA_PATH="$WORK/compatdata"
export STEAM_COMPAT_CLIENT_INSTALL_PATH="$WORK/steam"
export WINEPREFIX="$STEAM_COMPAT_DATA_PATH/pfx"
export WINEDEBUG="${WINEDEBUG:--all}"
# 2D DirectDraw game: Wine's OpenGL-based wined3d on Xvfb (Mesa llvmpipe).
export PROTON_USE_WINED3D=1 PROTON_NO_ESYNC=1 PROTON_NO_FSYNC=1 SteamGameId=ra2ref
# The repack's third-party wsock32.dll (UDP LAN wrapper) is not original:
# use Wine's builtin.
export WINEDLLOVERRIDES="wsock32=b;${WINEDLLOVERRIDES:-}"
[[ "$DDRAW" == native ]] && export WINEDLLOVERRIDES="ddraw=n,b;$WINEDLLOVERRIDES"

die() { echo "ra2ref: $*" >&2; exit 1; }
xd() { DISPLAY="$DISP" xdotool "$@"; }
xvfb_pid() { cat "$WORK/xvfb.pid" 2>/dev/null || true; }
running() { local p; p=$(xvfb_pid); [[ -n "$p" ]] && kill -0 "$p" 2>/dev/null; }
pwine() { DISPLAY="$DISP" "$PROTON" run "$@"; }
rwine() { DISPLAY="$DISP" "${PROTON_DIR}/files/bin/wine" "$@"; }

setup_game() {
    [[ -f "$GAME_SRC/$EXE" ]] || die "no $EXE in $GAME_SRC"
    if [[ ! -d "$GAME" ]]; then
        mkdir -p "$GAME"
        # Real directories, symlinked files: new files the game creates land
        # in the copy, never in the install tree.
        cp -rs "$GAME_SRC/." "$GAME/"
    fi
    # Files the game rewrites in place become real copies.
    local f
    for f in "$GAME"/*.ini "$GAME"/*.INI "$GAME"/*.sav "$GAME"/*.SAV; do
        [[ -L "$f" ]] && cp --remove-destination "$(readlink "$f")" "$f"
    done
    # Resolution and no intro by default (as the port's tests start).
    local w=${GAME_RES%x*} h=${GAME_RES#*x} ini="$GAME/ra2.ini"
    [[ "$EXE" == gamemd.exe ]] && ini="$GAME/ra2md.ini"
    [[ -f "$ini" ]] || printf '[Video]\r\n' >"$ini"
    sed -i -E -e "s/^ScreenWidth=.*/ScreenWidth=$w\r/" -e "s/^ScreenHeight=.*/ScreenHeight=$h\r/" "$ini"
    grep -q '^ScreenWidth=' "$ini" || sed -i "s/^\[Video\]\r\?$/[Video]\r\nScreenWidth=$w\r\nScreenHeight=$h\r/" "$ini"
    # The skirmish set-up the game saved in the last run goes back to the
    # port's autotests' (tools/autotest_ini.py: GameMode=1, ScenIndex=0,
    # so the map dialog's second row is MP06T2), or ScenIndex
    # RA2REF_SCEN_INDEX (tools/ra2ref_crc.sh: 1, MP06T2 as the default map).
    [[ "$EXE" == game.exe ]] && python3 -I "$ROOT_DIR/tools/autotest_ini.py" --src "$ini" \
        --scen-index "${RA2REF_SCEN_INDEX:-0}" "$ini.new" && mv "$ini.new" "$ini"
    return 0
}

setup_prefix() {
    mkdir -p "$STEAM_COMPAT_DATA_PATH" "$STEAM_COMPAT_CLIENT_INSTALL_PATH"
    if [[ ! -f "$WINEPREFIX/system.reg" ]]; then
        echo "ra2ref: creating Proton prefix $WINEPREFIX ($(basename "$(dirname "$PROTON")"))"
        pwine wineboot -u >"$WORK/wineboot.log" 2>&1 || true
        [[ -f "$WINEPREFIX/system.reg" ]] || die "prefix not created (see $WORK/wineboot.log)"
    fi
    # The keys Westwood's installer writes (32-bit view). The serial is a
    # placeholder: only Westwood Online used it.
    local key='HKLM\Software\Westwood\Red Alert 2' winpath
    winpath="Z:$(printf '%s' "$GAME" | sed 's|/|\\|g')"
    rwine reg add "$key" /reg:32 /v InstallPath /t REG_SZ /d "$winpath\\RA2.exe" /f >/dev/null 2>&1 || true
    rwine reg add "$key" /reg:32 /v Serial /t REG_SZ /d 000000000000000000000 /f >/dev/null 2>&1 || true
    rwine reg add "$key" /reg:32 /v SKU /t REG_DWORD /d 8448 /f >/dev/null 2>&1 || true
    rwine reg add "$key" /reg:32 /v Version /t REG_DWORD /d 65542 /f >/dev/null 2>&1 || true
    rwine reg add "$key" /reg:32 /v Name /t REG_SZ /d "Red Alert 2" /f >/dev/null 2>&1 || true
    key='HKLM\Software\Westwood\Yuri'"'"'s Revenge'
    rwine reg add "$key" /reg:32 /v InstallPath /t REG_SZ /d "$winpath\\RA2MD.exe" /f >/dev/null 2>&1 || true
    rwine reg add "$key" /reg:32 /v Serial /t REG_SZ /d 000000000000000000000 /f >/dev/null 2>&1 || true
}

set_audio() {
    # Never audible on the desktop unless RA2REF_AUDIO=1: the game's streams
    # go into the private null sink ra2ref_null ('record' captures it). The
    # streams carry their own application name; never move a stream with
    # pactl (that would be remembered for other applications).
    export PULSE_PROP="application.name='RA2 PPC Reference' application.id=ra2ref"
    if [[ "${RA2REF_AUDIO:-0}" != 1 ]]; then
        pactl list short sinks 2>/dev/null | grep -q '\bra2ref_null\b' ||
            pactl load-module module-null-sink sink_name=ra2ref_null \
                sink_properties=device.description=ra2ref_null >/dev/null ||
            die "could not create the PulseAudio null sink (pactl)"
        export PULSE_SINK=ra2ref_null
    fi
}

start_x() {
    running && return 0
    Xvfb "$DISP" -screen 0 "${RES}x24" -nolisten tcp +extension GLX >"$WORK/xvfb.log" 2>&1 &
    echo $! >"$WORK/xvfb.pid"
    for _ in $(seq 50); do xd getmouselocation >/dev/null 2>&1 && return 0; sleep 0.1; done
    die "Xvfb on $DISP did not come up (see $WORK/xvfb.log)"
}

# Only the reference's own process (its path is below RA2REF_DIR).
ref_pids() { pgrep -f -U "$UID" "$(basename "$WORK").game.(game|gamemd|Ra2|YURI)\.exe" || true; }
game_running() { [[ -n "$(ref_pids)" ]]; }

cmd_start() {
    mkdir -p "$WORK" "$OUT_DIR"
    # Two starts at once (parallel agents) both waited forever for the
    # window: the second one now gives up at once. Callers that share the
    # reference wrap their whole session in flock on a lock file.
    exec 9>"$WORK/.start.lock"
    if ! flock -n 9; then echo "ra2ref: another start is in progress" >&2; return 1; fi
    start_x
    setup_game
    setup_prefix
    set_audio
    if game_running; then echo "ra2ref: $EXE already running on $DISP"; return 0; fi
    if [[ -n "${RA2REF_TRACE:-}" ]]; then
        export WINEDEBUG="trace+${RA2REF_TRACE//,/,trace+}"
        (cd "$GAME" && DISPLAY="$DISP" setsid bash -c '"$0" run "$1" 2>&1 |
            grep --line-buffered -oE "trace:[a-z0-9_]+:[A-Za-z0-9_]+" |
            awk "{ c[\$0]++ } END { for (k in c) print c[k], k }" | sort -rn >"$2"' \
            "$PROTON" "$GAME/$LAUNCH" "$WORK/trace-counts.txt" &)
        echo "ra2ref: API trace ($RA2REF_TRACE) -> $WORK/trace-counts.txt after 'stop'"
    else
        (cd "$GAME" && DISPLAY="$DISP" setsid "$PROTON" run "$GAME/$LAUNCH" >"$WORK/proton.log" 2>&1 &)
    fi
    echo "ra2ref: started $EXE (through $LAUNCH) on $DISP ($RES, game $GAME_RES, ddraw $DDRAW, log $WORK/proton.log)."
}

cmd_record() {
    local out=${1:?output .wav} secs=${2:-10}
    pactl list short sinks 2>/dev/null | grep -q '\bra2ref_null\b' || die "no null sink (RA2REF_AUDIO=1?)"
    timeout "$secs" parec -d ra2ref_null.monitor --file-format=wav "$out" || true
    echo "$out"
}

cmd_shot() {
    running || die "not running"
    local file="${1:-$OUT_DIR/shot-$(date +%H%M%S).png}"
    mkdir -p "$(dirname "$file")"
    import -display "$DISP" -window root "$file"
    echo "$file"
}

cmd_view() {
    running || die "not running"
    setsid ffplay -loglevel error -window_title "Alarmstufe Rot 2 Windows-Referenz (nur Ansicht)" \
        -f x11grab -framerate 15 -video_size "$RES" -i "$DISP" >/dev/null 2>&1 &
    echo "ra2ref: viewer started (pid $!)"
}

cmd_run() {
    # Script lines (the subset of the Mac autotest format the reference
    # understands; '#' starts a comment):
    #   wait SECONDS | key KEY... | click X Y [BUTTON] | move X Y
    #   type TEXT | shot NAME.png (relative to RA2REF_OUT_DIR) | log TEXT
    # Coordinates are game screen coordinates; the game fills the screen.
    local script=$1 cmd rest
    running || die "not running"
    [[ -f "$script" ]] || die "no script $script"
    while IFS= read -r line || [[ -n "$line" ]]; do
        line=${line%%#*}
        read -r cmd rest <<<"$line"
        case "$cmd" in
            "") ;;
            wait) sleep "$rest" ;;
            key) xd key --delay 80 $rest ;;
            click) set -- $rest; xd mousemove --sync "$1" "$2" click "${3:-1}" ;;
            move) set -- $rest; xd mousemove --sync "$1" "$2" ;;
            down|up) set -- $rest; b=${3:-1}; [ "$b" = right ] && b=3
                     xd mousemove --sync "$1" "$2" "mouse$cmd" "$b" ;;
            type) xd type --delay 60 -- "$rest" ;;
            shot) cmd_shot "$OUT_DIR/$rest" >/dev/null; echo "ra2ref: shot $OUT_DIR/$rest" ;;
            log) echo "ra2ref: $rest" ;;
            *) die "unknown script command: $cmd" ;;
        esac
    done <"$script"
}

cmd_stop() {
    pkill -f "^ffplay .*-i $DISP\$" 2>/dev/null || true
    "${PROTON_DIR}/files/bin/wineserver" -k 2>/dev/null || true
    local p; p=$(xvfb_pid)
    [[ -n "$p" ]] && kill "$p" 2>/dev/null || true
    rm -f "$WORK/xvfb.pid"
    # Unload the null sink only when no stream plays into it any more:
    # unloading it under a live stream would move that stream to the
    # desktop's default output.
    local sink m
    sink=$(pactl list short sinks 2>/dev/null | awk '$2 == "ra2ref_null" { print $1 }')
    if [[ -n "$sink" ]] && ! pactl list short sink-inputs 2>/dev/null | awk -v s="$sink" '$2 == s' | grep -q .; then
        m=$(pactl list short modules 2>/dev/null | awk '/sink_name=ra2ref_null/ { print $1 }')
        [[ -n "$m" ]] && pactl unload-module "$m" 2>/dev/null || true
    fi
    echo "ra2ref: stopped"
}

case "${1:-}" in
    start) cmd_start ;;
    shot) shift; cmd_shot "$@" ;;
    click) running || die "not running"
           xd mousemove --sync "$2" "$3" click "${4:-1}" ;;
    move) running || die "not running"; xd mousemove --sync "$2" "$3" ;;
    down) running || die "not running"; xd mousemove --sync "$2" "$3" mousedown "${4:-1}" ;;
    up) running || die "not running"; xd mousemove --sync "$2" "$3" mouseup "${4:-1}" ;;
    key) running || die "not running"; shift; xd key --delay 80 "$@" ;;
    type) running || die "not running"; shift; xd type --delay 60 -- "$*" ;;
    record) shift; cmd_record "$@" ;;
    view) cmd_view ;;
    run) shift; cmd_run "$1" ;;
    wine) shift; start_x; setup_prefix; set_audio; pwine "$@" ;;
    log) tail -n "${2:-60}" "$WORK/proton.log" ;;
    status) if running; then echo "Xvfb $DISP up"; p=$(ref_pids); [[ -n "$p" ]] && echo "$EXE pid $p" || echo "game not running"; else echo "stopped"; fi ;;
    stop) cmd_stop ;;
    reset) cmd_stop; rm -rf "$GAME"; echo "ra2ref: game copy removed (prefix kept)" ;;
    *) sed -n '4,31p' "$0" | sed 's/^# \{0,1\}//'; exit 1 ;;
esac
