#!/usr/bin/env python3
"""Reconstruction rate of game.exe from re/symbols/functions.csv.

A function's size is the distance to the next known function start (an
upper bound: alignment padding and data in .text count too); gaps over
200 KB are treated as 0. Status 'library' (CRT) is excluded from the total.

  python3 -I tools/recon_rate.py [--csv re/symbols/functions.csv] [--module game.exe]
  python3 -I tools/recon_rate.py --history   # the rate at every commit that changed the csv
"""
import argparse
import collections
import csv
import io
import os
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DONE = ("reconstructed", "partial", "stub", "done")


def rate(rows, module):
    rows = [x for x in rows if x["module"] == module]
    rows.sort(key=lambda x: int(x["address"], 16))
    total = collections.Counter()
    count = collections.Counter()
    for here, after in zip(rows, rows[1:] + [None]):
        size = int(after["address"], 16) - int(here["address"], 16) if after else 0
        if size > 200000:
            size = 0
        total[here["status"]] += size
        count[here["status"]] += 1
    code = sum(v for k, v in total.items() if k != "library")
    done = sum(total[k] for k in DONE)
    return total, count, code, done


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--csv", default=os.path.join(ROOT, "re/symbols/functions.csv"))
    parser.add_argument("--module", default="game.exe")
    parser.add_argument("--history", action="store_true")
    args = parser.parse_args()
    if args.history:
        log = subprocess.run(["git", "-C", ROOT, "log", "--reverse", "--format=%H %ad", "--date=format:%Y-%m-%d %H:%M",
                              "--", "re/symbols/functions.csv"], capture_output=True, text=True, check=True).stdout
        for line in log.splitlines():
            commit, when = line.split(" ", 1)
            text = subprocess.run(["git", "-C", ROOT, "show", commit + ":re/symbols/functions.csv"],
                                  capture_output=True, text=True).stdout
            if not text:
                continue
            total, count, code, done = rate(list(csv.DictReader(io.StringIO(text))), args.module)
            fns = sum(count[k] for k in DONE)
            print(f"{when}  {commit[:7]}  {fns:5} fns  {done / 1024:7.1f} KB  {100 * done / max(code, 1):5.2f} %")
        return
    total, count, code, done = rate(list(csv.DictReader(open(args.csv))), args.module)
    for status in sorted(total, key=lambda k: -total[k]):
        print(f"{status:14} {count[status]:6} fns {total[status] / 1024:9.1f} KB")
    fns = sum(count[k] for k in DONE)
    print(f"{args.module} code without library: {code / 1024:.0f} KB; reconstructed+partial+stub: "
          f"{fns} fns, {done / 1024:.0f} KB = {100 * done / code:.1f} %")


if __name__ == "__main__":
    main()
