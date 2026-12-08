#!/usr/bin/env bash
set -euo pipefail

# Functional smoke tests of a RA2 PPC build in a Mac OS 9 emulator. The build
# is copied with hfsutils into the boot volume's Startup Items folder of a
# private working copy of the OS image, so the game starts by itself after
# boot. After the run, debug log and profiler CSV are copied back out.
# Emulator results never replace the real-hardware test (mac-hw-test skill).
#
#   tools/os9-emu.sh [prepare|data|deploy|run|collect|all|reset|install|gui|play]
#
# play boots the working copy in a window for a person to play (the
# playtest, tools/playtest.sh); EMU_KEEP_SAVES=1 keeps the guest's Save
# folder on deploy and collect copies it and RA2INPUT.txt out. deploy
# writes a fresh ra2.ini every time (tools/autotest_ini.py: the install's
# with the autotests' skirmish set-up, from EMU_RA2_INI if set);
# EMU_KEEP_INI=1 keeps the guest's.
# RA2_YURI=1: Yuri's Revenge (Phase 9): build dir build-yuri-debug, its own
# working copy in $EMU_WORK_DIR/ra2-yuri, the YR archives and map packs
# (*.yro) beside Red Alert 2's, and RA2MD.INI (the ra2.ini set-up at
# 800x600, EMU_YURI_RES) beside ra2.ini.
#
# Engines (EMU_ENGINE):
#   qemu    QEMU mac99 (New World), Mac OS 9.2.2, mirrors the PowerBook G3
#   dingus  DingusPPC Power Mac 7600/120 (Old World, 604), Mac OS 8.6: the
#           low-end target and the only emulator that boots 8.x
# Both write guest-only screenshots (EMU_SCREENSHOTS): QEMU via its monitor,
# DingusPPC by capturing its own XWayland window, never the host desktop.

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
# Machine-specific paths come from the git-ignored local.env.
. "$ROOT_DIR/tools/local-env.sh"
ENGINE="${EMU_ENGINE:-qemu}"
YURI="${RA2_YURI:-0}"
LANGUAGE="${RA2_LANGUAGE:-german}"
if [[ "$YURI" == 1 ]]; then
    BUILD_DIR="${RA2_BUILD_DIR:-$ROOT_DIR/retro68/build-yuri-debug}"
    [[ "$LANGUAGE" == english ]] && BUILD_DIR="${RA2_BUILD_DIR:-$ROOT_DIR/retro68/build-yuri-english-debug}"
else
    BUILD_DIR="${RA2_BUILD_DIR:-$ROOT_DIR/retro68/build-$LANGUAGE-debug}"
fi
WORK_DIR="${EMU_WORK_DIR:?set EMU_WORK_DIR in local.env (see local.env.example)}"
OUT_DIR="${EMU_OUT_DIR:-$ROOT_DIR/.emu-out}"
TIMEOUT="${EMU_TIMEOUT:-240}"
HFS_BIN="${HFS_BIN:-${RETRO68_TOOLCHAIN:?set RETRO68_TOOLCHAIN in local.env}/bin}"
DINGUS_ROOT="${DINGUS_ROOT:-}"
DINGUS_BIN="${DINGUS_BIN:-$DINGUS_ROOT/build/bin/dingusppc}"
DINGUS_BASE_DIR="${DINGUS_BASE_DIR:-$WORK_DIR/base86}"
DINGUS_BOOTROM="${DINGUS_BOOTROM:-$DINGUS_BASE_DIR/pm7600.rom}"
# Low-end target: Power Mac 7600/120 (604 at 120 MHz), 64 MB, onboard
# "control" video with 2 MB VRAM (the smallest DingusPPC emulates; AGENTS.md
# asks for 1 MB) at 800x600 thousands (set in the guest's Monitors panel and
# kept in PRAM). DingusPPC interprets instructions, so timing means nothing.
# The pm8500 is avoided: its extra AV video card opens a second window.
# RAM: 64 MB by default (DINGUS_RAM="--rambank1_size 64"); the game's
# minimum partition is 96 MB since Phase 8 (Platform/ra2_mac.r), so the
# 8.6 check gives the 7600 256 MB (DINGUS_RAM="--rambank1_size 128
# --rambank2_size 128"), as a real 7600 can have.
read -r -a DINGUS_RAM_ARGS <<< "${DINGUS_RAM:---rambank1_size 64}"
DINGUS_MACHINE=(-m pm7600 --cpu 604 "${DINGUS_RAM_ARGS[@]}" --mon_id VGA-SVGA
    --gfxmem_size 2)
QEMU_BIN="${QEMU_BIN:-qemu-system-ppc}"
EMU_SCREENSHOTS="${EMU_SCREENSHOTS:-20}"
# Top-level entries of the game bundle beside the app: the MIX archives of
# the Windows install (docs/findings.md, "Data on the Mac"). ra2.mix alone is
# 282 MB; smoke tests of the menu can drop movies*.mix with EMU_DATA_ITEMS.
RA2_DATA_ITEMS="${EMU_DATA_ITEMS:-ra2.mix language.mix ecache44.mix multi.mix theme.mix maps01.mix maps02.mix movies01.mix movies02.mix ra2.ini ALL01T.sav}"
# Yuri's Revenge's own archives (as RA2_YURI_DATA_ITEMS in
# retro68/CMakeLists.txt), 748 MB with its map packs.
[[ "$YURI" == 1 && -z "${EMU_DATA_ITEMS:-}" ]] &&
    RA2_DATA_ITEMS="$RA2_DATA_ITEMS ra2md.mix langmd.mix expandmd01.mix mapsmd03.mix movmd03.mix multimd.mix thememd.mix"
MAP_PACK_RE='\.mmx$'
[[ "$YURI" == 1 ]] && MAP_PACK_RE='\.(mmx|yro)$'
# The port's own files from the build (fonts, exe tables), small and rebuilt
# often: copied on every deploy.
RA2_PORT_FILES="${RA2_PORT_FILES:-RA2Fonts.dat RA2Cursors.dat RA2Resources.dat RA2Voxel.dat}"
INSTALL_CD="${EMU_INSTALL_CD:-}"
# Mirror the PowerBook G3 Lombard test machine as far as mac99 allows:
# G3 (750, no AltiVec), PMU, 384 MB, 1024x768 at 16-bit (the LCD panel).
# Not reproducible: 333 MHz clock, ATI Rage LT Pro (QEMU VGA instead),
# internal ADB keyboard/trackpad (USB devices instead; Lombard has USB too).
# The RTC runs in the host's local time: Mac OS keeps local time, and
# hfsutils stamps the deployed files (saves from EMU_EXTRA_FILES) with the
# host's local time; with QEMU's default UTC clock the guest's "now" was an
# hour behind them, so the save dialog's "[LEERER SLOT]" (dated now) sorted
# below saves deployed minutes before.
QEMU_MACHINE=(-M mac99,via=pmu -cpu 750 -m 384 -g 1024x768x16
    -device usb-kbd -device usb-mouse -rtc base=localtime)

case "$ENGINE" in
    dingus) BASE_IMAGE="${EMU_BASE_IMAGE:-$DINGUS_BASE_DIR/macos86.img}" ;;
    qemu) BASE_IMAGE="${EMU_BASE_IMAGE:-$WORK_DIR/base/macos922.img}" ;;
    *) printf 'error: EMU_ENGINE must be dingus or qemu\n' >&2; exit 1 ;;
esac
# The OS base images under EMU_WORK_DIR are shared read-only with other
# ports (e.g. JA2 PPC); this port's working copies live in EMU_RUN_DIR.
# The English build (RA2_LANGUAGE=english, its data from another install,
# Phase 9) gets its own working copies: ra2-en, ra2-yuri-en.
SUFFIX=
[[ "$LANGUAGE" == english ]] && SUFFIX=-en
if [[ "$YURI" == 1 ]]; then
    RUN_DIR="${EMU_RUN_DIR:-$WORK_DIR/ra2-yuri$SUFFIX}"
else
    RUN_DIR="${EMU_RUN_DIR:-$WORK_DIR/ra2$SUFFIX}"
fi
mkdir -p "$RUN_DIR"
WORK_IMAGE="$RUN_DIR/$ENGINE-work.img"
DATA_STAMP="$RUN_DIR/$ENGINE-data.stamp"
# DingusPPC keeps PRAM/NVRAM (screen resolution, startup disk) in its
# working directory; test runs use a copy of the base image's state.
DINGUS_STATE="$RUN_DIR/dingus-state"
# hfsutils keeps its "current volume" state here; keep it out of $HOME.
export HOME_HFS_STATE="$RUN_DIR/.hfs"

die() {
    printf 'error: %s\n' "$*" >&2
    exit 1
}

hfs() {
    local tool=$1
    shift
    HOME="$HOME_HFS_STATE" "$HFS_BIN/$tool" "$@"
}

mount_work() {
    mkdir -p "$HOME_HFS_STATE"
    hfs hmount "$WORK_IMAGE" >/dev/null
}

unmount_work() {
    hfs humount >/dev/null 2>&1 || true
}

# The Startup Items folder is localized ("Startobjekte" on German systems).
startup_folder() {
    local system name
    for system in "System Folder" "Systemordner"; do
        for name in "Startup Items" "Startobjekte"; do
            # hls exits 0 even for a missing path; it prints the path only
            # when it exists.
            if [[ -n "$(hfs hls -d ":$system:$name" 2>/dev/null)" ]]; then
                printf ':%s:%s' "$system" "$name"
                return
            fi
        done
    done
    die "no Startup Items folder found on $WORK_IMAGE"
}

prepare() {
    [[ -f "$BASE_IMAGE" ]] || die "base OS image not found: $BASE_IMAGE"
    mkdir -p "$WORK_DIR"
    if [[ ! -f "$WORK_IMAGE" ]]; then
        printf 'copying %s -> %s\n' "$BASE_IMAGE" "$WORK_IMAGE"
        cp --sparse=always "$BASE_IMAGE" "$WORK_IMAGE"
        rm -f "$DATA_STAMP"
        if [[ "$ENGINE" == dingus ]]; then
            rm -rf "$DINGUS_STATE"
            mkdir -p "$DINGUS_STATE"
            cp "$(dirname "$BASE_IMAGE")"/{nvram,pram}.bin "$DINGUS_STATE"/ 2>/dev/null || true
        fi
    fi
}

copy_tree() {
    local source=$1 target=$2 entry name
    hfs hmkdir "$target" 2>/dev/null || true
    for entry in "$source"/*; do
        # An empty directory (e.g. Data/Temp after a host run) leaves the
        # unexpanded pattern.
        [[ -e "$entry" ]] || continue
        name=$(basename -- "$entry")
        # HFS names have at most 31 characters: longer ones get the short
        # name the platform layer looks for (tools/hfs_name.py).
        if (( ${#name} > 31 )); then
            name=$(python3 -I "$ROOT_DIR/tools/hfs_name.py" "$name")
        fi
        if [[ -d "$entry" ]]; then
            copy_tree "$entry" "$target:$name"
        else
            hfs hcopy -r "$entry" "$target:$name"
        fi
    done
}

# Screenshots written by an autotest script (<name>.bmp beside the app).
guest_shots() {
    hfs hls -1 "$1" 2>/dev/null | grep -i '\.bmp$' || true
}

# The multiplayer map packs (*.mmx) of a folder, copied with the data.
map_packs() {
    [[ -d "$1" ]] || return 0
    (cd "$1" && ls -1 | grep -i -E "$MAP_PACK_RE") || true
}

# Copies the game data (RA2_DATA_ITEMS) from a folder into the Startup
# Items folder of the mounted working copy, hidden so the Finder does not open
# them at boot, and stamps the copy.
copy_data() {
    local source=$1 folder=$2 file
    printf 'copying the game data into the image (once per data change)\n'
    for file in $RA2_DATA_ITEMS $(map_packs "$source"); do
        # Playtests keep the player's saves across new data.
        if [[ "$file" == Save && "${EMU_KEEP_SAVES:-0}" == 1 &&
              -n "$(hfs hls -d "$folder:Save" 2>/dev/null)" ]]; then
            continue
        fi
        hfs hdel -r "$folder:$file" 2>/dev/null || true
        # Installs that spell an item in capitals (Steam: MULTI.MIX).
        if [[ ! -e "$source/$file" ]]; then
            local real
            real=$(cd "$source" && ls -1 | grep -i -x -F -- "$file" | head -n 1 || true)
            [[ -n "$real" ]] && { hfs hdel -r "$folder:$real" 2>/dev/null || true; file=$real; }
        fi
        if [[ -d "$source/$file" ]]; then
            copy_tree "$source/$file" "$folder:$file"
        elif [[ -f "$source/$file" ]]; then
            hfs hcopy -r "$source/$file" "$folder:$file"
        fi
        hfs hattrib +i "$folder:$file" 2>/dev/null || true
    done
    touch "$DATA_STAMP"
}

# Before the first build: the data straight from the Windows install
# (RA2_INSTALL_DIR), so the instance is ready when the first app arrives.
data() {
    local folder
    [[ -f "$WORK_IMAGE" ]] || die "run '$0 prepare' first"
    [[ -n "${RA2_INSTALL_DIR:-}" ]] || die "set RA2_INSTALL_DIR in local.env"
    mount_work
    trap unmount_work EXIT
    folder=$(startup_folder)
    copy_data "$RA2_INSTALL_DIR" "$folder"
    hfs hls -la "$folder"
    unmount_work
    trap - EXIT
}

deploy() {
    local bundle="$BUILD_DIR/RA2PPC Bundle" folder options script file
    [[ -f "$WORK_IMAGE" ]] || die "run '$0 prepare' first"
    [[ -f "$BUILD_DIR/RA2PPC.bin" ]] || die "missing $BUILD_DIR/RA2PPC.bin; build first"
    [[ -f "$bundle/ra2.mix" ]] || die "missing $bundle/ra2.mix; configure with RA2_INSTALL_DIR"
    mount_work
    trap unmount_work EXIT
    folder=$(startup_folder)
    # stdout.txt/stderr.txt: the Retro68 console files of the last run
    # (the SDL fork writes to stderr); the Finder would open them at boot.
    hfs hdel "$folder:RA2PPC" "$folder:RA2PPC-Debug.log" "$folder:RA2PROF.csv" "$folder:RA2TRACE.txt" \
        "$folder:RA2AUTOTEST.log" "$folder:RA2INPUT.txt" "$folder:options.cfg" "$folder:stdout.txt" \
        "$folder:stderr.txt" 2>/dev/null || true
    for file in $(guest_shots "$folder"); do
        hfs hdel "$folder:$file" 2>/dev/null || true
    done
    # Save games of earlier runs (the Finder would open them at boot), and
    # the hidden EMU_EXTRA_FILES saves of earlier runs (hls needs -a to list
    # invisible files; without it they stayed and filled the save dialogs);
    # the data items' saves (ALL01T.sav) stay.
    for file in $(hfs hls -1a "$folder" 2>/dev/null | grep -iE '\.sav$' || true); do
        case " ${RA2_DATA_ITEMS,,} " in *" ${file,,} "*) continue ;; esac
        hfs hdel "$folder:$file" 2>/dev/null || true
    done
    hfs hcopy -m "$BUILD_DIR/RA2PPC.bin" "$folder:RA2PPC"
    options="${EMU_OPTIONS:-$bundle/options.cfg}"
    if [[ -n "${EMU_AUTOTEST:-}" ]]; then
        # Same scripts as tools/machw.py autotest on the PowerBook.
        script=$(basename -- "$EMU_AUTOTEST")
        hfs hdel "$folder:$script" 2>/dev/null || true
        hfs hcopy -r "$EMU_AUTOTEST" "$folder:$script"
        mkdir -p "$RUN_DIR/tmp"
        { grep -v '^autotest=' "$options"; printf 'autotest=%s\n' "$script"; } \
            >"$RUN_DIR/tmp/options.cfg"
        options="$RUN_DIR/tmp/options.cfg"
    fi
    hfs hcopy -r "$options" "$folder:options.cfg"
    if [[ ! -f "$DATA_STAMP" || "$bundle/.bundle-complete" -nt "$DATA_STAMP" ]]; then
        copy_data "$bundle" "$folder"
    fi
    for file in $RA2_PORT_FILES; do
        hfs hdel "$folder:$file" 2>/dev/null || true
        hfs hcopy -r "$bundle/$file" "$folder:$file"
    done
    # ra2.ini, which the game rewrites (the skirmish's map and players):
    # every deploy puts back the install's with the autotests' fixed
    # skirmish set-up (tools/autotest_ini.py; the map dialog's second row
    # is MP06T2), or EMU_RA2_INI (e.g. 800x600 to compare with ra2ref)
    # with the same set-up. EMU_KEEP_INI=1 keeps the guest's (playtests).
    if [[ "${EMU_KEEP_INI:-0}" != 1 ]]; then
        mkdir -p "$RUN_DIR/tmp"
        python3 -I "$ROOT_DIR/tools/autotest_ini.py" ${EMU_RA2_INI:+--src "$EMU_RA2_INI"} "$RUN_DIR/tmp/ra2.ini"
        hfs hdel "$folder:ra2.ini" 2>/dev/null || true
        hfs hcopy -r "$RUN_DIR/tmp/ra2.ini" "$folder:ra2.ini"
        if [[ "$YURI" == 1 ]]; then
            local res="${EMU_YURI_RES:-800x600}"
            sed -E -e "s/^ScreenWidth=[0-9]+/ScreenWidth=${res%x*}/" -e "s/^ScreenHeight=[0-9]+/ScreenHeight=${res#*x}/" \
                "$RUN_DIR/tmp/ra2.ini" > "$RUN_DIR/tmp/ra2md.ini"
            hfs hdel "$folder:ra2md.ini" 2>/dev/null || true
            hfs hcopy -r "$RUN_DIR/tmp/ra2md.ini" "$folder:ra2md.ini"
        fi
    fi
    # EMU_EXTRA_FILES: more files for the game folder, e.g. a Windows
    # save to load (copied raw under their own names; never commit them).
    extra_names=""
    for path in ${EMU_EXTRA_FILES:-}; do
        name=$(basename -- "$path")
        hfs hdel "$folder:$name" 2>/dev/null || true
        hfs hcopy -r "$path" "$folder:$name"
        extra_names="$extra_names $name"
    done
    # The Finder opens every visible item in Startup Items at boot (text
    # files in SimpleText, folders as windows); only the app may stay visible.
    for file in options.cfg $RA2_DATA_ITEMS $(map_packs "$bundle") $RA2_PORT_FILES ${script:+"$script"} $extra_names; do
        hfs hattrib +i "$folder:$file" 2>/dev/null || true
    done
    unmount_work
    trap - EXIT
    printf 'deployed %s into %s%s\n' "$BUILD_DIR/RA2PPC.bin" "$WORK_IMAGE" "$folder"
}

run_dingus() {
    local pid shot interval window
    [[ -x "$DINGUS_BIN" ]] || die "DingusPPC not found: $DINGUS_BIN (set DINGUS_ROOT in local.env)"
    [[ -f "$DINGUS_BOOTROM" ]] || die "BootROM not found: $DINGUS_BOOTROM"
    mkdir -p "$DINGUS_STATE"
    # Sound never reaches the user's speakers: DingusPPC's sound server
    # goes into a private null sink (AGENTS.md "Testing"; EMU_PULSE_SINK).
    local sink="${EMU_PULSE_SINK:-ra2null}"
    if command -v pactl >/dev/null && ! pactl list short sinks | grep -q "[[:space:]]$sink[[:space:]]"; then
        pactl load-module module-null-sink sink_name="$sink" \
            sink_properties=device.description="$sink" >/dev/null || true
    fi
    # X11 (XWayland, or a private Xvfb through DISPLAY) so the window can be
    # captured on its own.
    PULSE_SINK="$sink" SDL_VIDEODRIVER=x11 "$DINGUS_BIN" -r -b "$DINGUS_BOOTROM" "${DINGUS_MACHINE[@]}" \
        --workingdir "$DINGUS_STATE" --hdd_img "$WORK_IMAGE" \
        --log-to-stderr --log-no-uptime >"$OUT_DIR/emulator.log" 2>&1 &
    pid=$!
    interval=$(( TIMEOUT / (EMU_SCREENSHOTS > 0 ? EMU_SCREENSHOTS : 1) ))
    for (( shot = 1; shot <= EMU_SCREENSHOTS; ++shot )); do
        sleep "$interval"
        kill -0 "$pid" 2>/dev/null || break
        window=$(xdotool search --pid "$pid" --name "DingusPPC Display" 2>/dev/null | head -1) || true
        [[ -n "$window" ]] && import -window "$window" \
            "$(printf '%s/screen-%02d.png' "$OUT_DIR" "$shot")" 2>/dev/null || true
    done
    (( EMU_SCREENSHOTS > 0 )) || sleep "$TIMEOUT"
    kill -INT "$pid" 2>/dev/null || true
    sleep 5
    kill -9 "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
}

run_qemu() {
    local monitor="$RUN_DIR/qemu-monitor.sock" pid shot interval
    command -v "$QEMU_BIN" >/dev/null || die "$QEMU_BIN not installed (pacman -S qemu-system-ppc)"
    rm -f "$monitor"
    "$QEMU_BIN" "${QEMU_MACHINE[@]}" -boot c \
        -drive "file=$WORK_IMAGE,format=raw,media=disk" \
        -display "${QEMU_DISPLAY:-none}" -monitor "unix:$monitor,server,nowait" \
        >"$OUT_DIR/emulator.log" 2>&1 &
    pid=$!
    interval=$(( TIMEOUT / (EMU_SCREENSHOTS > 0 ? EMU_SCREENSHOTS : 1) ))
    for (( shot = 1; shot <= EMU_SCREENSHOTS; ++shot )); do
        sleep "$interval"
        kill -0 "$pid" 2>/dev/null || break
        printf 'screendump %s/screen-%02d.ppm\n' "$OUT_DIR" "$shot" | \
            python3 -I -c 'import socket,sys; s=socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); s.sendall(sys.stdin.buffer.read()); s.settimeout(2)
try: s.recv(4096)
except OSError: pass' "$monitor" || true
    done
    (( EMU_SCREENSHOTS > 0 )) || sleep "$TIMEOUT"
    kill -INT "$pid" 2>/dev/null || true
    wait "$pid" 2>/dev/null || true
    if command -v ffmpeg >/dev/null; then
        for shot in "$OUT_DIR"/screen-*.ppm; do
            [[ -f "$shot" ]] || continue
            ffmpeg -loglevel error -y -i "$shot" "${shot%.ppm}.png" && rm -f "$shot"
        done
    fi
}

run() {
    [[ -f "$WORK_IMAGE" ]] || die "run '$0 prepare' and '$0 deploy' first"
    rm -rf "$OUT_DIR"
    mkdir -p "$OUT_DIR"
    printf 'booting %s for %ss (game starts from Startup Items)\n' "$ENGINE" "$TIMEOUT"
    case "$ENGINE" in
        dingus) run_dingus ;;
        qemu) run_qemu ;;
    esac
}

# Interactive: boot the Mac OS install CD with the QEMU base image attached so
# the user can initialize it (Mac OS Standard/HFS, which hfsutils can write)
# and install Mac OS. Creates an empty 4 GB base image if none exists.
# The base images are shared with the other ports (Siedler 4 PPC, JA2 PPC,
# Mana PPC), whose emulators may be running right now: never write them by
# accident. RA2's own state lives only in RUN_DIR (working image, monitor
# socket, hfsutils state); its QEMU has no network and no display.
base_write_guard() {
    [[ "${EMU_WRITE_BASE:-0}" == 1 ]] ||
        die "this writes the shared base image $BASE_IMAGE (used by other ports too); rerun with EMU_WRITE_BASE=1 when no other emulator uses it"
    if pgrep -af "qemu-system-ppc|dingusppc" | grep -qF "$BASE_IMAGE"; then
        die "an emulator is running on $BASE_IMAGE"
    fi
}

install_os() {
    base_write_guard
    [[ -f "$INSTALL_CD" ]] || die "install CD not found; set EMU_INSTALL_CD in local.env"
    mkdir -p "$(dirname "$BASE_IMAGE")"
    [[ -f "$BASE_IMAGE" ]] || truncate -s 4G "$BASE_IMAGE"
    run_qemu_gui -boot d \
        -drive "file=$INSTALL_CD,format=raw,media=cdrom,readonly=on"
}

# Interactive boot of the base image (no CD), for one-off guest settings.
# Delete the working copy afterwards ('reset') so tests pick the change up.
gui() {
    [[ -f "$BASE_IMAGE" ]] || die "base OS image not found: $BASE_IMAGE"
    base_write_guard
    if [[ "$ENGINE" == dingus ]]; then
        # Native SDL driver: it locks the pointer (Ctrl+G) under Wayland.
        "$DINGUS_BIN" -r -b "$DINGUS_BOOTROM" "${DINGUS_MACHINE[@]}" \
            --workingdir "$(dirname "$BASE_IMAGE")" --hdd_img "$BASE_IMAGE"
    else
        run_qemu_gui -boot c
    fi
}

# Interactive play of the deployed working copy (tools/playtest.sh): the
# window stays until the guest shuts down or the window is closed; the
# monitor socket takes screendumps (tools/playtest.sh shot).
play() {
    local monitor="$RUN_DIR/qemu-monitor.sock" display=gtk,grab-on-hover=on
    [[ -f "$WORK_IMAGE" ]] || die "run '$0 prepare' and '$0 deploy' first"
    if [[ "$ENGINE" == dingus ]]; then
        [[ -x "$DINGUS_BIN" ]] || die "DingusPPC not found: $DINGUS_BIN (set DINGUS_ROOT in local.env)"
        mkdir -p "$DINGUS_STATE"
        "$DINGUS_BIN" -r -b "$DINGUS_BOOTROM" "${DINGUS_MACHINE[@]}" \
            --workingdir "$DINGUS_STATE" --hdd_img "$WORK_IMAGE"
        return
    fi
    command -v "$QEMU_BIN" >/dev/null || die "$QEMU_BIN not installed (pacman -S qemu-system-ppc)"
    [[ -f /usr/lib/qemu/ui-sdl.so ]] && display=sdl
    rm -f "$monitor"
    "$QEMU_BIN" "${QEMU_MACHINE[@]}" -boot c \
        -drive "file=$WORK_IMAGE,format=raw,media=disk" \
        -display "${QEMU_DISPLAY:-$display}" -name "RA2 PPC playtest" \
        -monitor "unix:$monitor,server,nowait"
    rm -f "$monitor"
}

# The guest only has a relative USB mouse, so QEMU must lock the pointer.
# Under KDE Wayland the GTK UI loses the pointer (natively and via XWayland);
# the SDL UI (qemu-ui-sdl) locks it properly, so prefer it when installed.
run_qemu_gui() {
    local display=gtk,grab-on-hover=on
    [[ "$ENGINE" == qemu ]] || die "install needs EMU_ENGINE=qemu"
    command -v "$QEMU_BIN" >/dev/null || die "$QEMU_BIN not installed (pacman -S qemu-system-ppc)"
    [[ -f /usr/lib/qemu/ui-sdl.so ]] && display=sdl
    "$QEMU_BIN" "${QEMU_MACHINE[@]}" "$@" \
        -drive "file=$BASE_IMAGE,format=raw,media=disk" \
        -display "${QEMU_DISPLAY:-$display}" \
        -monitor "unix:$WORK_DIR/qemu-install.sock,server,nowait"
}

collect() {
    local folder file
    mkdir -p "$OUT_DIR"
    mount_work
    trap unmount_work EXIT
    folder=$(startup_folder)
    for file in RA2PPC-Debug.log RA2PROF.csv RA2AUTOTEST.log RA2TRACE.txt RA2INPUT.txt; do
        if hfs hcopy -r "$folder:$file" "$OUT_DIR/$file" 2>/dev/null; then
            printf 'collected %s\n' "$OUT_DIR/$file"
        fi
    done
    for file in $(guest_shots "$folder"); do
        hfs hcopy -r "$folder:$file" "$OUT_DIR/$file" &&
            ffmpeg -loglevel error -y -i "$OUT_DIR/$file" "$OUT_DIR/${file%.*}.png" &&
            rm -f "$OUT_DIR/$file" && printf 'collected %s\n' "$OUT_DIR/${file%.*}.png"
    done
    if [[ "${EMU_KEEP_SAVES:-0}" == 1 ]]; then
        mkdir -p "$OUT_DIR/Save"
        for file in $(hfs hls -1 "$folder:Save" 2>/dev/null); do
            hfs hcopy -r "$folder:Save:$file" "$OUT_DIR/Save/$file" 2>/dev/null || true
        done
    fi
    unmount_work
    trap - EXIT
    [[ -f "$OUT_DIR/RA2PPC-Debug.log" ]] || \
        printf 'no RA2PPC-Debug.log: the game did not start or did not get that far\n'
    if [[ -f "$OUT_DIR/RA2AUTOTEST.log" ]]; then
        tr '\r' '\n' <"$OUT_DIR/RA2AUTOTEST.log" | tail -n 1
    fi
}

case "${1:-all}" in
    prepare) prepare ;;
    data) data ;;
    deploy) deploy ;;
    run) run ;;
    collect) collect ;;
    all) prepare; deploy; run; collect ;;
    reset) rm -f "$WORK_IMAGE" "$DATA_STAMP"; rm -rf "$DINGUS_STATE"; prepare ;;
    install) install_os ;;
    gui) gui ;;
    play) play ;;
    *) die "usage: $0 [prepare|data|deploy|run|collect|all|reset|install|gui|play]" ;;
esac
