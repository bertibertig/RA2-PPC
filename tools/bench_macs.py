#!/usr/bin/env python3
"""Phase 8 benchmark driver: runs the profile build with autotest scripts on one Mac.

    python3 -I tools/bench_macs.py MAC JOBFILE [--out DIR]

MAC: pb (the project's PowerBook folder), g4, ibook (their macdbg
project_playtest folders, which hold a full data copy). JOBFILE lines:
"script label key=value ...", e.g.
    phase5-combat-800.txt combat-800 res=800x600 render_dirty=1
res= writes [Video] ScreenWidth/Height into the uploaded ra2.ini (from
the install's, tools/autotest_ini.py); the other pairs go into
options.cfg. Results: DIR/<mac>-<label>/ (default .hw-out/bench) with
RA2PROF.csv; summarise with tools/ra2prof_report.py. Run one process per
Mac to measure them at once (docs/requirements.md "Measurements after
Phase 8").
"""
import argparse
import json
import os
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
sys.path.insert(0, os.path.expanduser("~/Coding/macppc-debug-interface"))
from macdbg import config, ops, ops_autotest, ops_playtest  # noqa: E402
import autotest_ini  # noqa: E402

MACS = {"pb": "powerbook-g3-ra2", "g4": "powermacG4", "ibook": "iBookG3"}
BINARY = os.path.join(ROOT, "retro68/build-profile/RA2PPC.bin")


def install_ini():
    env = {}
    for line in open(os.path.join(ROOT, "local.env"), encoding="utf-8"):
        if "=" in line and not line.lstrip().startswith("#"):
            key, value = line.strip().split("=", 1)
            env[key] = value.strip().strip('"')
    return os.path.join(os.path.expanduser(env["RA2_INSTALL_DIR"]), "ra2.ini")


def run(mac, script, label, opts, out_root):
    p = dict(config.project("ra2"))
    t = config.target(MACS[mac])
    if t["id"] != p["target"]:
        p["mac_dir"] = ops_playtest.playtest_dir(p, t)
    out = os.path.join(out_root, f"{mac}-{label}")
    os.makedirs(out, exist_ok=True)
    width, height = opts.pop("res", "640x480").split("x")
    # make() writes the baseline [Video] (640x480), so the resolution goes in afterwards.
    ini = autotest_ini.make(os.path.join(out, "ra2.ini.autotest"), install_ini())
    data = autotest_ini.set_entries(open(ini, "rb").read(), "Video",
                                    {"ScreenWidth": int(width), "ScreenHeight": int(height)})
    open(ini, "wb").write(data)
    ops.OPS["put"].func(target=t["id"], local=ini, remote=p["mac_dir"].rstrip("/") + "/ra2.ini", raw=True)
    overrides = [("profile_label", f"{mac}-{label}"), ("profile_frames", "0")] + list(opts.items())
    started = time.time()
    result = ops_autotest.run_autotest(t, p, os.path.join(ROOT, "tests/autotest", script), BINARY, overrides,
                                       out, 1200.0, progress=lambda s: print(f"  {s}", flush=True))
    summary = {k: result.get(k) for k in ("result", "end", "seconds", "run", "crash")}
    summary.update(mac=mac, label=label, wall=round(time.time() - started))
    json.dump(summary, open(os.path.join(out, "bench.json"), "w"), indent=1, default=str)
    return summary


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("mac", choices=sorted(MACS))
    parser.add_argument("jobs")
    parser.add_argument("--out", default=os.path.join(ROOT, ".hw-out", "bench"))
    args = parser.parse_args()
    for line in open(args.jobs, encoding="utf-8"):
        words = line.split()
        if not words or words[0].startswith("#"):
            continue
        script, label = words[:2]
        opts = dict(w.split("=", 1) for w in words[2:])
        print(f"== {args.mac} {label} ({script}) {opts}", flush=True)
        s = run(args.mac, script, label, opts, args.out)
        print(f"== done {args.mac} {label}: {s['result']} {s['end']} {s['wall']} s", flush=True)


if __name__ == "__main__":
    main()
