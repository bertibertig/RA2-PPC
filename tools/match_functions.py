#!/usr/bin/env python3
"""Matches the functions of gamemd.exe (Yuri's Revenge 1.001) to game.exe
(Red Alert 2 1.006): the same Westwood source one branch later, so most
functions exist in both. Lets names and knowledge about gamemd.exe (YRpp
facts, later our own work on Yuri's Revenge) carry over to game.exe and
back.

    uv run --with capstone --with pefile python -I tools/match_functions.py \
        [--out re/symbols/match_gamemd_game.csv] [--stats]

Inputs: re/ghidra/export/{game,gamemd}.exe.jsonl (ExportFunctions.java) and
both executables. Method:
  1. exact: each function's instructions, normalised (mnemonics and
     operand kinds; immediates and displacements that point into the image,
     call/jump targets and relative offsets masked), hashed; hashes that
     occur exactly once in both modules are matches.
  2. graph: for every matched pair, the n-th call of one is matched with
     the n-th call of the other when both lists have the same length and
     the two callees have the same normalised size class; repeated.
  3. rtti: functions in the same vtable slot of classes with the same name
     and a similar size (slots move where Yuri's Revenge added virtuals).
Output columns: gamemd,game,method,size_gamemd,size_game. Only addresses,
no code.
"""

import argparse
import collections
import csv
import hashlib
import json
import os
import subprocess

import pefile
from capstone import CS_ARCH_X86, CS_MODE_32, Cs
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def install_dir():
    if os.environ.get("RA2_INSTALL_DIR"):
        return os.environ["RA2_INSTALL_DIR"]
    return subprocess.run(["bash", "-c", '. tools/local-env.sh; printf %s "$RA2_INSTALL_DIR"'],
                          cwd=ROOT, capture_output=True, text=True).stdout


class Module:
    def __init__(self, name):
        self.name = name
        self.pe = pefile.PE(os.path.join(install_dir(), name))
        self.base = self.pe.OPTIONAL_HEADER.ImageBase
        self.mem = self.pe.get_memory_mapped_image()
        self.lo = self.base
        self.hi = self.base + len(self.mem)
        self.funcs = {}
        with open(os.path.join(ROOT, "re/ghidra/export", name + ".jsonl")) as f:
            for line in f:
                d = json.loads(line)
                self.funcs[int(d["entry"], 16)] = d
        self.md = Cs(CS_ARCH_X86, CS_MODE_32)
        self.md.detail = True

    def tokens(self, a):
        size = min(self.funcs[a]["size"], 0x4000)
        code = self.mem[a - self.base:a - self.base + size]
        out = []
        for ins in self.md.disasm(code, a):
            t = [ins.mnemonic]
            for op in ins.operands:
                if op.type == X86_OP_REG:
                    t.append(ins.reg_name(op.reg))
                elif op.type == X86_OP_IMM:
                    v = op.imm & 0xffffffff
                    if ins.group(1) or ins.group(2) or self.lo <= v < self.hi:  # jump/call/address
                        t.append("A")
                    else:
                        t.append(str(op.imm))
                elif op.type == X86_OP_MEM:
                    m = op.mem
                    d = m.disp & 0xffffffff
                    disp = "A" if self.lo <= d < self.hi else str(m.disp)
                    t.append(f"[{ins.reg_name(m.base) if m.base else ''}+"
                             f"{ins.reg_name(m.index) if m.index else ''}*{m.scale}+{disp}]")
            out.append(" ".join(t))
        return out

    def digest(self, a):
        return hashlib.sha1("\n".join(self.tokens(a)).encode()).hexdigest()

    def calls(self, a):
        """Call targets in code order (from the disassembly, not the export's set)."""
        size = min(self.funcs[a]["size"], 0x4000)
        code = self.mem[a - self.base:a - self.base + size]
        out = []
        for ins in self.md.disasm(code, a):
            if ins.mnemonic == "call" and ins.operands and ins.operands[0].type == X86_OP_IMM:
                out.append(ins.operands[0].imm & 0xffffffff)
        return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join(ROOT, "re/symbols/match_gamemd_game.csv"))
    ap.add_argument("--stats", action="store_true")
    args = ap.parse_args()
    md = Module("gamemd.exe")
    ra = Module("game.exe")

    match = {}  # gamemd -> (game, method)

    def add(x, y, how):
        if x in match or y in used or x not in md.funcs or y not in ra.funcs:
            return False
        match[x] = (y, how)
        used.add(y)
        return True

    used = set()
    hm = collections.defaultdict(list)
    hr = collections.defaultdict(list)
    for a in md.funcs:
        if md.funcs[a]["size"] >= 8:
            hm[md.digest(a)].append(a)
    for a in ra.funcs:
        if ra.funcs[a]["size"] >= 8:
            hr[ra.digest(a)].append(a)
    for h, xs in hm.items():
        ys = hr.get(h)
        if len(xs) == 1 and ys and len(ys) == 1:
            add(xs[0], ys[0], "exact")

    # rtti: same class, same slot
    import sys
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    from vtable_targets import slot_names
    sm = {n: a for a, n in slot_names("gamemd.exe").items()}
    sr = {n: a for a, n in slot_names("game.exe").items()}
    for n, x in sm.items():
        if n in sr and x in md.funcs and sr[n] in ra.funcs:
            a, b = md.funcs[x]["size"], ra.funcs[sr[n]]["size"]
            # a slot can move when Yuri's Revenge added virtuals: sizes must agree
            if abs(a - b) <= max(16, 0.25 * max(a, b)):
                add(x, sr[n], "rtti")

    # graph propagation
    for _ in range(10):
        new = 0
        for x, (y, _) in list(match.items()):
            cx, cy = md.calls(x), ra.calls(y)
            if len(cx) != len(cy) or not cx:
                continue
            for a, b in zip(cx, cy):
                if a in md.funcs and b in ra.funcs:
                    sa, sb = md.funcs[a]["size"], ra.funcs[b]["size"]
                    if abs(sa - sb) <= max(16, 0.25 * max(sa, sb)):
                        new += add(a, b, "graph")
        if not new:
            break

    with open(args.out, "w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(["gamemd", "game", "method", "size_gamemd", "size_game"])
        for x in sorted(match):
            y, how = match[x]
            w.writerow([f"0x{x:08x}", f"0x{y:08x}", how, md.funcs[x]["size"], ra.funcs[y]["size"]])
    c = collections.Counter(h for _, h in match.values())
    print(f"gamemd.exe {len(md.funcs)} functions, game.exe {len(ra.funcs)}; matched {len(match)} "
          f"({', '.join(f'{k} {v}' for k, v in sorted(c.items()))}); "
          f"game.exe bytes covered {sum(ra.funcs[y]['size'] for y, _ in match.values())}")
    print(f"wrote {args.out}")


if __name__ == "__main__":
    main()
