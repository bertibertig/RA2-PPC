"""Modify_Damage of game.exe 1.006 against the port's formula (m5.3).

    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_modify_damage.py [CASES]

0x0047E1C0: __fastcall (ECX damage, EDX warhead; armor, distance on the
stack, `ret 8`). The warhead's CellSpread and PercentAtMax are read as
floats (+0x124, +0x12C), Verses[] as doubles from +0xA0, MaxDamage from
Rules (+0x1330 of the object at [0x00839848]); a set bit 0x20 in the byte
at [0x00A3D290] returns 0 (not used by the port: always clear here).
The model below is retro68/RA2/Combat.cpp's Modify_Damage line by line
in IEEE double rounded toward zero (the game's x87 control word 0x0E7F,
which the exe's ftol 0x0077F110 loads from 0x007D8964 and keeps: 53-bit
precision, chop; the port sets FE_TOWARDZERO for the combat frame).
"""

import math
import os
import random
import struct
import sys
from fractions import Fraction

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle import Oracle  # noqa: E402

MODIFY_DAMAGE = 0x0047E1C0
RULES_PTR = 0x00839848
FLAGS_PTR = 0x00A3D290


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


# The game runs its x87 with the control word 0x0E7F once the first ftol
# (0x0077F110) has loaded it from 0x007D8964: 53-bit precision, rounding
# toward zero. The port does its combat math under fesetround(FE_TOWARDZERO)
# (Combat_Chop, Combat.h). These helpers round exact results toward zero.
def chop(q):
    """Fraction -> the double next to it toward zero."""
    d = float(q)
    if abs(Fraction(d)) > abs(q):
        d = math.nextafter(d, 0.0)
    return d


def chop32(q):
    d = chop(q)
    f = f32(d)
    if abs(Fraction(f)) > abs(Fraction(d)):
        f = struct.unpack("<f", struct.pack("<I", struct.unpack("<I", struct.pack("<f", f))[0] - 1))[0]
    return f


def mul(a, b):
    return chop(Fraction(a) * Fraction(b))


def sub(a, b):
    return chop(Fraction(a) - Fraction(b))


def div(a, b):
    return chop(Fraction(a) / Fraction(b))


def add(a, b):
    return chop(Fraction(a) + Fraction(b))


def ftol(x):
    return int(x)  # truncation toward zero, like 0x0077F110


def port(damage, spread_f, pam_f, verses, armor, distance, maxdamage):
    """Combat.cpp Modify_Damage (warhead fields as the port reads them)."""
    if damage == 0:
        return 0
    if damage < 0:
        return damage if distance < 8 else 0
    fdamage = chop32(Fraction(damage))
    atmax = chop32(Fraction(fdamage) * Fraction(f32(pam_f)))
    spread = ftol(mul(f32(spread_f), 256.0))
    if atmax != fdamage and spread != 0:
        damage = ftol(add(div(mul(sub(fdamage, atmax), spread - distance), spread), atmax))
    d = damage if damage > 0 else 0
    r = ftol(mul(d, verses[armor]))
    return maxdamage if r >= maxdamage else r


def main():
    cases = int(sys.argv[1]) if len(sys.argv) > 1 else 20000
    o = Oracle()
    rules = o.alloc(0x2000)
    o.write_u32(RULES_PTR, rules)
    flags = o.alloc(16)
    o.write(flags, b"\0" * 16)
    o.write_u32(FLAGS_PTR, flags)
    wh = o.alloc(0x200)
    rng = random.Random(0x47E1C0)
    bad = 0
    # The 1.006 warheads' values first (CellSpread, PercentAtMax pairs as
    # rules.ini gives them), then random ones.
    typical = [(0.3, 0.5), (0.5, 1.0), (1.0, 0.5), (0.0, 1.0), (2.0, 0.25), (1.5, 0.1),
               (0.75, 0.5), (3.0, 0.3)]
    for i in range(cases):
        if i < len(typical) * 50:
            spread_f, pam_f = typical[i % len(typical)]
        else:
            spread_f = rng.choice([0.0, rng.uniform(0.0, 4.0)])
            pam_f = rng.choice([1.0, rng.uniform(0.0, 1.0)])
        verses = [rng.choice([0.0, 0.25, 0.5, 0.6, 0.65, 0.75, 0.8, 1.0, 1.2, rng.uniform(0, 2)])
                  for _ in range(11)]
        armor = rng.randrange(11)
        damage = rng.choice([rng.randint(1, 200), rng.randint(1, 2000), rng.randint(-200, -1)])
        spread = ftol(f32(spread_f) * 256.0)
        distance = rng.randint(0, max(spread, 8) + 16)
        maxdamage = rng.choice([10000, 500])
        o.write_u32(rules + 0x1330, maxdamage)
        o.write(wh + 0x124, struct.pack("<f", spread_f))
        o.write(wh + 0x12C, struct.pack("<f", pam_f))
        o.write(wh + 0xA0, struct.pack("<11d", *verses))
        got, _ = o.call(MODIFY_DAMAGE, ecx=damage & 0xFFFFFFFF, edx=wh, stack=[armor, distance], fpcw=0x0E7F)
        got = got - (1 << 32) if got & 0x80000000 else got
        want = port(damage, spread_f, pam_f, verses, armor, distance, maxdamage)
        if got != want:
            bad += 1
            if bad <= 10:
                print(f"DIFF damage {damage} spread {spread_f:.4f} pam {pam_f:.4f} armor {armor} "
                      f"verses {verses[armor]:.4f} distance {distance}: exe {got}, port {want}")
    print(f"Modify_Damage {MODIFY_DAMAGE:#010x}: {cases - bad} of {cases} cases equal")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
