#!/usr/bin/env python3
"""Carries function names from YRpp (Yuri's Revenge headers of Phobos) to
game.exe through the gamemd.exe -> game.exe function match.

    python3 -I tools/yrpp_names.py [--write]

YRpp has no license file (docs/licenses.md): only facts are taken, i.e. a
class name, a member name and the gamemd.exe address of every
`{ JMP_*(0x...); }` stub. No header text is copied. Names land in
re/symbols/functions.csv for game.exe functions that have no name or only
an RTTI slot name (<Class>::vfN), with notes "yrpp" and status "named".
Reads $RA2_REFS_DIR/YRpp and re/symbols/match_gamemd_game.csv
(tools/match_functions.py).
"""

import csv
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
JMP = re.compile(r"JMP_(?:THIS|STD|STATIC|CDECL|FAST)?\(\s*(0x[0-9A-Fa-f]+)\s*\)")
CLASS = re.compile(r"^\s*(?:class|struct)\s+(?:NOVTABLE\s+|alignas\(\d+\)\s+)*(\w+)\b(?!\s*;)")
DECL = re.compile(r"(~?\w+|operator\s*\S+)\s*\([^()]*(?:\([^()]*\)[^()]*)*\)\s*(?:const)?\s*(?:override)?\s*$")


def refs_dir():
    if os.environ.get("RA2_REFS_DIR"):
        return os.environ["RA2_REFS_DIR"]
    return subprocess.run(["bash", "-c", '. tools/local-env.sh; printf %s "$RA2_REFS_DIR"'],
                          cwd=ROOT, capture_output=True, text=True).stdout


def yrpp_facts():
    out = {}
    base = os.path.join(refs_dir(), "YRpp")
    for dirpath, _, files in os.walk(base):
        for fn in files:
            if not fn.endswith(".h"):
                continue
            cls = None
            prev = ""
            with open(os.path.join(dirpath, fn), encoding="latin-1") as f:
                for line in f:
                    m = CLASS.match(line)
                    if m:
                        cls = m.group(1)
                    j = JMP.search(line)
                    if j:
                        text = line[:j.start()].split("{")[0].strip() or prev
                        d = DECL.search(text.split("//")[0].strip())
                        if d:
                            name = re.sub(r"\s+", "", d.group(1))
                            addr = int(j.group(1), 16)
                            full = f"{cls}::{name}" if cls else name
                            out.setdefault(addr, full)
                    if line.strip():
                        prev = line.strip()
    return out


def main():
    facts = yrpp_facts()
    match = {}
    with open(os.path.join(ROOT, "re/symbols/match_gamemd_game.csv")) as f:
        for r in csv.DictReader(f):
            match[int(r["gamemd"], 16)] = int(r["game"], 16)
    hits = {match[a]: n for a, n in facts.items() if a in match}
    print(f"YRpp: {len(facts)} named gamemd.exe addresses; {len(hits)} matched to game.exe")
    if "--write" not in sys.argv:
        return
    path = os.path.join(ROOT, "re/symbols/functions.csv")
    with open(path) as f:
        rows = list(csv.DictReader(f))
    n = 0
    for r in rows:
        if r["module"] != "game.exe":
            continue
        a = int(r["address"], 16)
        if a in hits and (not r["name"] or re.match(r"^\w+(::\w+)*::vf[0-9a-f]+$", r["name"])):
            if r["status"] in ("reconstructed", "verified"):
                continue
            r["name"] = hits[a]
            r["status"] = "named"
            r["notes"] = (r["notes"] + " yrpp").strip()
            n += 1
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, ["module", "address", "name", "source_file", "status", "notes"],
                           lineterminator="\n")
        w.writeheader()
        w.writerows(rows)
    print(f"named {n} game.exe functions in {path}")


if __name__ == "__main__":
    main()
