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
    p = config.project(PROJECT)
    return p, config.target(args.machine or p["target"])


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
    args = parser.parse_args()
    if args.command == "call":
        run_call(args)
        return 0
    return run_autotest(args)


if __name__ == "__main__":
    sys.exit(main())
