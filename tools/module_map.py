#!/usr/bin/env python3
"""Module map of game.exe / gamemd.exe: the original source file of every
function, and the seed of re/symbols/functions.csv.

    python3 -I tools/module_map.py game.exe [--write] [--stats]

Inputs (all rebuildable): the Ghidra function export
re/ghidra/export/<module>.jsonl (re/scripts/ExportFunctions.java, run after
CreateFunctions/ScanPointers/ApplyRtti), re/symbols/classes.csv, the
module itself (assert strings) and EA's Red Alert 1 source in
$RA2_REFS_DIR/CnC_Remastered_Collection/REDALERT (which class is defined
in which file; Red Alert 2 kept Westwood's file layout).

Evidence per function, strongest first (column "notes"):
  path     references an assert string D:\\Ra2\\<File>.cpp
  rtti     named <Class>::vfN by ApplyRtti; the class's file comes from the
           RA1 source (ra1) or from the class name (guess: FooClass -> Foo.cpp)
  crt      inside the statically linked MSVC 6 runtime (the tail of .text
           that starts with the CRT's own functions, see crt_start())
  calls    all callers are in one file and the function lies in or next
           to that file's code range
  order    between two functions of the same file in code order (MSVC 6
           links each object file's functions contiguously)
  near     nearest assigned neighbour in code order (weak; to be confirmed)
A function keeps the strongest evidence it has. Names already set in
functions.csv (status named/reconstructed/verified) are never overwritten
by --write; their source_file is only filled when empty.
"""

import argparse
import bisect
import collections
import csv
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PATH_RE = re.compile(r"^[A-Za-z]:\\(?:Ra2|ra2mdpost)\\([^\\]+\.(?:cpp|h))$", re.I)

# Imports only the MSVC runtime calls (the game itself never does).
CRT_IMPORTS = {
    "GetStartupInfoA", "GetCommandLineA", "GetEnvironmentStrings", "GetEnvironmentStringsW",
    "FreeEnvironmentStringsA", "FreeEnvironmentStringsW", "HeapCreate", "HeapDestroy",
    "TlsAlloc", "TlsFree", "TlsSetValue", "TlsGetValue", "SetHandleCount", "GetStdHandle",
    "GetFileType", "GetCPInfo", "GetACP", "GetOEMCP", "LCMapStringA", "LCMapStringW",
    "GetStringTypeA", "GetStringTypeW", "RtlUnwind", "UnhandledExceptionFilter", "FatalAppExitA",
    "SetStdHandle", "IsValidCodePage", "IsValidLocale", "EnumSystemLocalesA",
    "GetUserDefaultLCID", "GetLocaleInfoW", "CompareStringW", "SetConsoleCtrlHandler",
}


def env(name):
    if os.environ.get(name):
        return os.environ[name]
    return subprocess.run(["bash", "-c", f'. tools/local-env.sh; printf %s "${name}"'],
                          cwd=ROOT, capture_output=True, text=True).stdout


def load_functions(module):
    funcs = {}
    with open(os.path.join(ROOT, "re/ghidra/export", module + ".jsonl")) as f:
        for line in f:
            d = json.loads(line)
            funcs[int(d["entry"], 16)] = d
    return funcs


def assert_strings(module):
    """address -> file name of every D:\\Ra2\\X.cpp string in the module."""
    import pefile
    pe = pefile.PE(os.path.join(env("RA2_INSTALL_DIR"), module), fast_load=True)
    base = pe.OPTIONAL_HEADER.ImageBase
    out = {}
    for s in pe.sections:
        if not s.Name.startswith((b".rdata", b".data")):
            continue
        data = s.get_data()
        for m in re.finditer(rb"[A-Za-z]:\\(?:Ra2|ra2mdpost)\\[^\\\0]+\.(?:cpp|h)\0", data, re.I):
            out[base + s.VirtualAddress + m.start()] = m.group()[:-1].decode("latin-1").split("\\")[-1]
    return out


def ra1_class_files():
    """class name -> RA1 source file name (EA's GPL release)."""
    src = os.path.join(env("RA2_REFS_DIR"), "CnC_Remastered_Collection", "REDALERT")
    out = {}
    if not os.path.isdir(src):
        return out
    pat = re.compile(r"^[A-Za-z_][\w\s\*&<>,]*?\b([A-Z]\w*Class)::~?\w+\s*\(", re.M)
    best = {}
    for fn in sorted(os.listdir(src)):
        # IOOBJ/IOMAP hold the save/load code of every class: not a home file.
        if not fn.upper().endswith(".CPP") or fn.upper() in ("IOOBJ.CPP", "IOMAP.CPP"):
            continue
        with open(os.path.join(src, fn), encoding="latin-1") as f:
            text = f.read()
        for cls, n in collections.Counter(pat.findall(text)).items():
            if n >= 2 and n > best.get(cls, (0, ""))[0]:
                best[cls] = (n, fn)
    out = {cls: fn for cls, (n, fn) in best.items()}
    return out


def nice_file(name, known):
    """RA1 'TECHNO.CPP' -> the spelling Red Alert 2's asserts use if known."""
    low = name.lower()
    for k in known:
        if k.lower() == low:
            return k
    stem, ext = os.path.splitext(name)
    return stem.capitalize() + ext.lower()


def crt_start(funcs, ordered):
    """Start of the library tail of .text. MSVC 6 puts the import thunks
    (6-byte "jmp [IAT]" stubs named after the import) right after the last
    object file of the game; the static runtime follows them. The start is
    the first thunk of the contiguous thunk block in the upper half."""
    thunks = [a for a in ordered[len(ordered) // 2:]
              if funcs[a]["size"] == 6 and not funcs[a]["name"].startswith(("FUN_", "thunk_"))
              and "::" not in funcs[a]["name"]
              and (funcs[a].get("thunk") or not funcs[a].get("ns"))]
    if not thunks:
        return None
    # the largest run of thunks that follow each other at 6-byte steps
    runs, cur = [], [thunks[0]]
    for a in thunks[1:]:
        if a - cur[-1] <= 8:
            cur.append(a)
        else:
            runs.append(cur)
            cur = [a]
    runs.append(cur)
    return max(runs, key=len)[0]


def build(module):
    funcs = load_functions(module)
    ordered = sorted(funcs)
    strings = assert_strings(module)
    known_files = sorted(set(strings.values()))
    ra1 = ra1_class_files()
    ev = {}  # addr -> (rank, file, note)
    rank = {"path": 0, "rtti": 1, "crt": 2, "calls": 3, "order": 4, "near": 5}

    def give(a, file, note):
        if a not in ev or rank[note.split(":")[0]] < rank[ev[a][2].split(":")[0]]:
            ev[a] = (rank[note.split(":")[0]], file, note)

    # path: functions referencing an assert string
    for a, d in funcs.items():
        hits = {strings[int(x)] for x in d.get("data", []) if int(x) in strings}
        if len(hits) == 1:
            give(a, hits.pop(), "path")
    # rtti: Class::vfN slot names straight from classes.csv and the exe
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    from vtable_targets import slot_names
    slots = slot_names(module)
    for a in funcs:
        if a not in slots:
            continue
        cls = slots[a].rsplit("::vf", 1)[0].split("::")[-1]
        # container/factory templates are instantiated in the file that uses
        # them: no evidence for a file of their own
        if cls.startswith("_") or re.search(r"Vector|List|Node|TClassFactory|TypeList|HashObject|Cursor", slots[a]):
            continue
        if cls in ra1:
            give(a, nice_file(ra1[cls], known_files), "rtti:ra1")
        elif cls.endswith("Class") and len(cls) > 5:
            give(a, cls[:-5] + ".cpp", "rtti:guess")
    # crt tail
    start = crt_start(funcs, ordered)
    if start is not None:
        # never cut through game evidence
        game_after = [a for a in ordered if a >= start and a in ev and ev[a][2] in ("path",)]
        if game_after:
            start = ordered[bisect.bisect_right(ordered, max(game_after))]
        for a in ordered[bisect.bisect_left(ordered, start):]:
            if a not in ev or ev[a][2].startswith("rtti"):
                ev[a] = (rank["crt"], "CRT (MSVC 6 libcmt)", "crt")
    # calls: a function whose known callers all lie in one file, inside
    # that file's code range (helpers are linked into their caller's object
    # file); repeated until nothing changes
    for _ in range(8):
        changed = 0
        span = collections.defaultdict(lambda: [1 << 32, 0])
        for b, (_, fl, _) in ev.items():
            span[fl][0] = min(span[fl][0], b)
            span[fl][1] = max(span[fl][1], b)
        for a in ordered:
            if a in ev:
                continue
            callers = [int(c, 16) for c in funcs[a]["callers"]]
            fl = {ev[c][1] for c in callers if c in ev}
            if len(fl) == 1 and all(c in ev for c in callers):
                f1 = fl.pop()
                lo, hi = span[f1]
                if lo - 0x4000 <= a <= hi + 0x4000:
                    ev[a] = (rank["calls"], f1, "calls")
                    changed += 1
        if not changed:
            break
    # order and near
    assigned = [a for a in ordered if a in ev]
    for i, a in enumerate(ordered):
        if a in ev and ev[a][2] not in ("order", "near"):
            continue
        j = bisect.bisect_left(assigned, a)
        prev = assigned[j - 1] if j > 0 else None
        nxt = assigned[j] if j < len(assigned) and assigned[j] != a else (
            assigned[j + 1] if j + 1 < len(assigned) else None)
        pf = ev[prev][1] if prev is not None else None
        nf = ev[nxt][1] if nxt is not None else None
        if pf and pf == nf:
            ev[a] = (rank["order"], pf, "order")
        else:
            best = prev if (prev is not None and (nxt is None or a - prev <= nxt - a)) else nxt
            if best is not None:
                ev[a] = (rank["near"], ev[best][1], "near")
    return funcs, ordered, ev, start, slots


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("module")
    ap.add_argument("--write", action="store_true", help="merge into re/symbols/functions.csv")
    ap.add_argument("--stats", action="store_true")
    args = ap.parse_args()
    funcs, ordered, ev, start, slots = build(args.module)

    if args.stats or not args.write:
        notes = collections.Counter(ev[a][2] for a in ordered if a in ev)
        files = collections.Counter(ev[a][1] for a in ordered if a in ev and ev[a][2] != "crt")
        size = collections.Counter()
        for a in ordered:
            if a in ev:
                size[ev[a][2]] += funcs[a]["size"]
        print(f"{args.module}: {len(ordered)} functions, CRT from 0x{start:08x}" if start else
              f"{args.module}: {len(ordered)} functions, no CRT found")
        for k, v in sorted(notes.items()):
            print(f"  {k:12s} {v:6d} functions {size[k]:9d} bytes")
        print(f"  unassigned   {sum(1 for a in ordered if a not in ev):6d}")
        print(f"  source files {len(files)} (top: " +
              ", ".join(f"{f} {n}" for f, n in files.most_common(8)) + ")")

    if args.write:
        path = os.path.join(ROOT, "re/symbols/functions.csv")
        rows = {}
        if os.path.exists(path):
            with open(path) as f:
                for r in csv.DictReader(f):
                    rows[(r["module"], r["address"])] = r
        for a in ordered:
            key = (args.module, f"0x{a:08x}")
            d = funcs[a]
            full = f'{d["ns"]}::{d["name"]}' if d.get("ns") else d["name"]
            own = "" if d["name"].startswith(("FUN_", "thunk_FUN_")) or "::vf" in full else full
            name = own or slots.get(a, "")
            file, note = (ev[a][1], ev[a][2]) if a in ev else ("", "")
            status = "library" if note == "crt" else ("named" if name else "unknown")
            old = rows.get(key)
            if old and old["status"] in ("named", "reconstructed", "verified") and old["name"]:
                if not old["source_file"]:
                    old["source_file"] = file
                continue
            rows[key] = {"module": args.module, "address": key[1], "name": name,
                         "source_file": file, "status": status, "notes": note}
        with open(path, "w", newline="") as f:
            w = csv.DictWriter(f, ["module", "address", "name", "source_file", "status", "notes"],
                               lineterminator="\n")
            w.writeheader()
            for key in sorted(rows):
                w.writerow(rows[key])
        print(f"wrote {path}")


if __name__ == "__main__":
    main()
