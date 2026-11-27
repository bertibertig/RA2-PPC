#!/usr/bin/env python3
"""Which functions use the x87 FPU? (determinism risk list, docs/findings.md)

    python3 -I tools/float_scan.py [MODULE]   (default game.exe)

Disassembles the module's .text with objdump, attributes each instruction to
the function that contains it (re/ghidra/export/<module>.jsonl: entry and
size), counts x87 instructions (f*) per function and sums them per source
file / class from re/symbols/functions.csv. Prints the totals per file,
most float-heavy first; library code is listed separately.
"""

import bisect
import csv
import json
import os
import re
import subprocess
import sys
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MOD = sys.argv[1] if len(sys.argv) > 1 else "game.exe"
EXE = os.path.join(os.environ.get("RA2_INSTALL_DIR") or subprocess.run(
    ["bash", "-c", '. tools/local-env.sh; printf %s "$RA2_INSTALL_DIR"'], cwd=ROOT,
    capture_output=True, text=True).stdout, MOD)

funcs = sorted((int(f["entry"], 16), f["size"]) for f in
               map(json.loads, open(os.path.join(ROOT, "re/ghidra/export", MOD + ".jsonl"))))
starts = [a for a, _ in funcs]
rows = {}
with open(os.path.join(ROOT, "re/symbols/functions.csv"), newline="") as h:
    for r in csv.DictReader(h):
        if r["module"] == MOD:
            rows[int(r["address"], 16)] = r

per_func = Counter()
line = re.compile(r"^\s*([0-9a-f]+):\t[0-9a-f ]+\t(f[a-z0-9]+)\s")
proc = subprocess.Popen(["objdump", "-d", "-w", "-M", "intel", "-j", ".text", EXE],
                        stdout=subprocess.PIPE, text=True)
for l in proc.stdout:
    m = line.match(l)
    if not m or m.group(2) in ("fs", "fwait"):
        continue
    addr = int(m.group(1), 16)
    i = bisect.bisect_right(starts, addr) - 1
    if i >= 0 and addr < funcs[i][0] + max(funcs[i][1], 1) * 4:
        per_func[funcs[i][0]] += 1

by_key, nfunc = Counter(), Counter()
for addr, n in per_func.items():
    r = rows.get(addr, {})
    if r.get("status") == "library":
        key = "LIB " + r.get("notes", "").split()[0]
    else:
        cls = re.search(r"class=(\S+)", r.get("notes", ""))
        key = r.get("source_file") or (cls.group(1) if cls else "?")
    by_key[key] += n
    nfunc[key] += 1
print(f"{MOD}: {len(per_func)} functions with x87 code, {sum(per_func.values())} x87 instructions")
for key, n in by_key.most_common(60):
    print(f"{n:6d} {nfunc[key]:4d}  {key}")
