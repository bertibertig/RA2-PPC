#!/usr/bin/env python3
"""Drive the PowerBook through macdbg (MacDbgAgent) from the shell.

    machw.py call TOOL '{"json": "args"}' [TOOL ARGS ...]   # raw macdbg tool calls
    machw.py autotest tests/autotest/smoke.txt              # scripted run

`autotest` is macdbg's `project_autotest` for the project `ra2`: it
uploads the script and an options.cfg naming it into the project's Mac folder,
deletes old logs/screenshots there, uploads and launches the build through the
agent (optionally recording the Cam Link at the same time), waits until the
app quits, then downloads RA2PPC-Debug.log, RA2AUTOTEST.log, RA2PROF.csv, RA2TRACE.txt and every screenshot the script took (as PNG)
into --out, and restores the bundle's normal options.cfg. Before the start
it uploads a fresh ra2.ini (tools/autotest_ini.py: the install's with the
autotests' skirmish set-up; --keep-ini keeps the Mac's, --ini FILE starts
from another file). Exit code 0 means
the script reported result=pass. A run record goes to .macdbg/runs/.

Target, Mac folder, logs: `python3 -m macdbg projects` (config
~/.config/macdbg/targets.json, outside the repo). macdbg lives in
$MACDBG_HOME (default ~/Coding/macppc-debug-interface).
"""

import argparse
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MACDBG_HOME = os.path.expanduser(os.environ.get("MACDBG_HOME", "~/Coding/macppc-debug-interface"))
sys.path.insert(0, MACDBG_HOME)
try:
    from macdbg import config, ops  # noqa: E402
    from macdbg import ops_autotest  # noqa: E402
except ImportError:
    sys.exit(f"macdbg not found in {MACDBG_HOME} (set MACDBG_HOME)")

sys.path.insert(0, os.path.join(ROOT, "tools"))
import autotest_ini  # noqa: E402

PROJECT = "ra2"
APP = "RA2PPC"


def run_call(args):
    pairs = args.calls
    for index in range(0, len(pairs), 2):
        arguments = json.loads(pairs[index + 1]) if index + 1 < len(pairs) else {}
        spec = ops.OPS.get(pairs[index])
        if spec is None:
            print(f"unknown macdbg tool {pairs[index]} (python3 -m macdbg --help)")
            continue
        if "project" in spec.params:
            arguments.setdefault("project", PROJECT)
        elif "target" in spec.params and args.machine:
            arguments.setdefault("target", args.machine)
        try:
            print(json.dumps(spec.func(**arguments), indent=1, default=str))
        except Exception as error:  # noqa: BLE001 - report and go on, like the MCP would
            print(f"error: {type(error).__name__}: {error}")


def project_and_target(args):
    p = config.project(getattr(args, "project", None) or PROJECT)
    return p, config.target(args.machine or p["target"])


SAVED_MODE = "RA2Display.saved"
DESKTOP = (1024, 768)  # the PowerBook's own mode (owner, 2026-12-02)


def screen_width(t):
    """Width of the Mac's screen now (agent screenshot), None if unknown."""
    import tempfile
    path = os.path.join(tempfile.mkdtemp(), "screen.png")
    try:
        ops.OPS["screenshot"].func(target=t["id"], local=path)
        from PIL import Image
        return Image.open(path).size[0]
    except Exception:
        return None


def restore_display(t, p, binary):
    """A run that did not put the desktop's display mode back (crash, forced
    quit, hang) leaves RA2Display.saved (sdl.c), or the screen is not at
    DESKTOP's width: start the app once more with restore_display=WxH, which
    restores the saved mode (or switches to WxH without the file) and quits."""
    from macdbg.ops import agent  # noqa: E402
    from macdbg.ops_projects import launch_project  # noqa: E402

    def saved_mode_left():
        with agent(t) as a:
            a.root = ""
            return any(e.name == SAVED_MODE for e in a.list(p["mac_dir"]))

    try:
        procs = ops.OPS["ps"].func(target=t["id"])
        if APP in json.dumps(procs, default=str):
            print(f"display check skipped: {APP} is running (another run?)")
            return
        if not saved_mode_left() and screen_width(t) in (None, DESKTOP[0]):
            return
    except Exception as error:  # the agent may be gone after a freeze
        print(f"display check skipped: {error}")
        return
    print("the run left the game's display mode on: restoring the desktop's")
    base = ops_autotest.options_base(p, binary)
    base_text = open(base, encoding="latin-1").read() if base else ""
    options = ops_autotest.build_options(base_text, [("restore_display", f"{DESKTOP[0]}x{DESKTOP[1]}")])
    remote = p["mac_dir"].rstrip("/") + "/options.cfg"
    try:
        with agent(t) as a:
            a.root = ""
            a.put(options.encode("latin-1"), remote)
        _, psn = launch_project(t, p, binary, "agent", keep_logs=True)
        ops_autotest.wait_for_app(t, psn, None, 60.0)
    finally:
        with agent(t) as a:
            a.root = ""
            if base:
                a.put(base_text.encode("latin-1"), remote)
            else:
                a.delete(remote)
    print("display restore FAILED: RA2Display.saved still there" if saved_mode_left()
          else "display restored")


def run_autotest(args):
    build_dir = os.path.abspath(args.build)
    binary = os.path.join(build_dir, APP + ".bin")
    if not os.path.isfile(binary):
        sys.exit(f"missing {binary}; build first")
    overrides = ops_autotest.parse_overrides(args.set)
    if args.video_device:
        os.environ["MACDBG_VIDEO_DEVICE"] = args.video_device
    p, t = project_and_target(args)
    if not os.path.isfile(os.path.join(build_dir, APP + " Bundle", "options.cfg")):
        p.setdefault("options", "retro68/options.cfg")
    print(ops.OPS["agent_update"].func(target=t["id"]))
    # ra2.ini first (the game saves the skirmish's map and players in it,
    # so that a run would depend on the previous one): the install's with
    # the autotests' fixed skirmish set-up (tools/autotest_ini.py), unless
    # --keep-ini or a --put names ra2.ini itself.
    puts = list(args.put)
    if not args.keep_ini and not any(
            (item.partition("=")[2] or os.path.basename(item)).lower() == "ra2.ini" for item in puts):
        ini = os.path.join(os.path.abspath(args.out), "ra2.ini.autotest")
        os.makedirs(os.path.dirname(ini), exist_ok=True)
        autotest_ini.make(ini, args.ini)
        puts.insert(0, ini + "=ra2.ini")
        # Yuri's Revenge reads RA2MD.INI (retro68/RA2/FileNames.h): the
        # same set-up at 800x600 (gamemd.exe does not set 640x480; as
        # tools/host_run.sh and tools/os9-emu.sh).
        if "yuri" in os.path.basename(build_dir):
            with open(ini, "rb") as handle:
                data = handle.read()
            data = autotest_ini.set_entries(data, "Video", {"ScreenWidth": 800, "ScreenHeight": 600})
            md = ini + ".md"
            with open(md, "wb") as handle:
                handle.write(data)
            puts.insert(1, md + "=ra2md.ini")
    # The scripted player a campaign script names (env RA2_PLAY X.play).
    with open(args.script, encoding="latin-1") as handle:
        for line in handle:
            words = line.split()
            if len(words) >= 3 and words[0] == "env" and words[1] == "RA2_PLAY":
                play = os.path.join(os.path.dirname(os.path.abspath(args.script)), words[2])
                if os.path.isfile(play) and not any(
                        os.path.basename(item.partition("=")[0]) == words[2] for item in puts):
                    puts.append(play)
    # --put: files into the project's Mac folder before the start.
    for item in puts:
        local, _, name = item.partition("=")
        local = os.path.abspath(local)
        if not os.path.isfile(local):
            sys.exit(f"--put: missing {local}")
        remote = p["mac_dir"].rstrip("/") + "/" + (name or os.path.basename(local))
        print(json.dumps(ops.OPS["put"].func(target=t["id"], local=local, remote=remote, raw=True),
                         default=str))
    result = ops_autotest.run_autotest(t, p, os.path.abspath(args.script), binary, overrides,
                                       args.out, args.max_wait, args.capture,
                                       progress=lambda text: print(text, flush=True))
    restore_display(t, p, binary)
    print(result.get("log_tail", ""), end="")
    print(f"result: {result['result']} ({result.get('end')}, {result.get('seconds')} s)")
    if result.get("crash"):
        print("crash:", json.dumps(result["crash"], indent=1))
    print(f"outputs in {result['out']} (run {result['run']})")
    if result["ok"]:
        return 0
    return 2 if result["result"].startswith(("no ", "freeze")) else 1


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--machine", "--target", dest="machine", default=None,
                        help="macdbg target (default: the project's)")
    parser.add_argument("--project", default=PROJECT,
                        help="macdbg project (default ra2; Phase 9: ra2-yuri with "
                             "--build retro68/build-yuri-debug, ra2-en with build-english-debug)")
    commands = parser.add_subparsers(dest="command", required=True)
    call = commands.add_parser("call", help="raw macdbg tool calls")
    call.add_argument("calls", nargs="+", help="TOOL JSON [TOOL JSON ...]")
    autotest = commands.add_parser("autotest", help="run a script on the Mac")
    autotest.add_argument("script")
    autotest.add_argument("--build", default=os.path.join(ROOT, "retro68", "build-german-debug"))
    autotest.add_argument("--out", default=os.path.join(ROOT, ".hw-out"))
    autotest.add_argument("--set", action="append", default=[], metavar="KEY=VALUE",
                          help="extra options.cfg entries, e.g. skip_intros=1")
    autotest.add_argument("--put", action="append", default=[], metavar="LOCAL[=NAME]",
                          help="upload a file into the Mac folder first (raw bytes; NAME default "
                               "its own name)")
    autotest.add_argument("--keep-ini", action="store_true",
                          help="keep the Mac's ra2.ini (default: the install's with the "
                               "autotests' skirmish set-up, tools/autotest_ini.py)")
    autotest.add_argument("--ini", metavar="FILE",
                          help="start the generated ra2.ini from FILE instead of the install's "
                               "(e.g. one with [Video] 800x600)")
    autotest.add_argument("--capture", type=int, default=0, metavar="SECONDS",
                          help="record the Cam Link in parallel")
    autotest.add_argument("--video-device", default="/dev/video0")
    autotest.add_argument("--max-wait", type=int, default=900, metavar="SECONDS",
                          help="how long the app may run before it counts as hung")
    restore = commands.add_parser("restore-display",
                                  help="put the PowerBook's desktop mode back after a crashed run")
    restore.add_argument("--build", default=os.path.join(ROOT, "retro68", "build-german-debug"))
    args = parser.parse_args()
    if args.command == "restore-display":
        p, t = project_and_target(args)
        restore_display(t, p, os.path.join(os.path.abspath(args.build), APP + ".bin"))
        return 0
    if args.command == "call":
        run_call(args)
        return 0
    return run_autotest(args)


if __name__ == "__main__":
    sys.exit(main())
