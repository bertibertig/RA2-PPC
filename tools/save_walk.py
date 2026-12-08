#!/usr/bin/env python3
"""Structured parser of a Red Alert 2 save game (game.exe 1.006).

    python3 -I tools/save_walk.py FILE.sav [--blocks] [--objects] [--class NAME]
                                           [--state FILE.bin] [--gametype N] [--yr]

Follows Put_All 0x006558B0 block by block (re/formats/save.md): every
non-object block, every vector count and every object with its class's
extras (what the class's IPersistStream::Save writes after
AbstractClass::Save 0x004100C0). It must consume the decompressed CONTENTS
to the last byte; it stops with the stream position and the block it was
in when the data do not fit. This is the format oracle the port's
Put_All/Get_All (retro68/RA2/Saveload.cpp) are checked against.

Default output: one line per block (offset, size, count, name) and the
result. --objects lists every object (offset, class, old address, extras
size); --class NAME restricts --objects to one class. --state reads an
already decompressed state (tools/save_lzo.py) instead of a .sav;
--gametype gives the GameType stream's value then (5 = skirmish: the
session block is present). Numbers only; nothing is written.

--yr parses a Yuri's Revenge save (gamemd.exe 1.001, Put_All 0x0067D300;
re/formats/save.md "Yuri's Revenge"); it is chosen by itself when the
"Internal Version" stream says 0x2B898.

As a module: walk(state, gametype, yr) -> Walk (blocks, objects, end).
"""

import os
import struct
import sys
import uuid

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from save_classes import classes  # noqa: E402
from save_lzo import decompress_contents, read_save  # noqa: E402

# The locomotors' object sizes (vtable slot 9, `mov eax, imm32; ret`); they
# have no Size_Of. LocomotionClass::Save 0x0053D360 writes the u32 object
# address and these many bytes.
LOCO_SIZE = {
    "DriveLocomotionClass": 0x70, "DropPodLocomotionClass": 0x30,
    "FlyLocomotionClass": 0x60, "HoverLocomotionClass": 0x78,
    "JumpjetLocomotionClass": 0x90, "MechLocomotionClass": 0x34,
    "RocketLocomotionClass": 0x58, "ShipLocomotionClass": 0x70,
    "TeleportLocomotionClass": 0x4C, "TunnelLocomotionClass": 0x3C,
    "WalkLocomotionClass": 0x3C,
}
# Locomotors whose Save appends a 1-byte "has piggyback" flag and then the
# piggybacked locomotor (OleSaveToStream); the flag is the pointer at this
# offset being non-zero.
LOCO_PIGGY = {"DriveLocomotionClass": 0x68, "DropPodLocomotionClass": 0x2C,
              "TeleportLocomotionClass": 0x48, "ShipLocomotionClass": 0x68,
              "WalkLocomotionClass": 0x38}


class Desync(Exception):
    pass


class Reader:
    def __init__(self, data):
        self.d = data
        self.p = 0

    def need(self, n):
        if n < 0 or self.p + n > len(self.d):
            raise Desync("read of %d bytes at %d past the end (%d)" % (n, self.p, len(self.d)))

    def bytes(self, n):
        self.need(n)
        b = self.d[self.p:self.p + n]
        self.p += n
        return b

    def u32(self):
        self.need(4)
        v, = struct.unpack_from("<I", self.d, self.p)
        self.p += 4
        return v

    def i32(self):
        v = self.u32()
        return v - (1 << 32) if v & 0x80000000 else v

    def u8(self):
        return self.bytes(1)[0]

    def count(self, limit=2000000):
        at = self.p
        n = self.i32()
        if n < 0 or n > limit:
            raise Desync("implausible count %d at %d" % (n, at))
        return n

    def vec(self, size=4):
        """u32 count + count items of `size` bytes (the exe's
        DynamicVector/VectorClass save loops); returns the count."""
        n = self.count()
        self.bytes(n * size)
        return n


def u32at(img, off):
    return struct.unpack_from("<I", img, off)[0]


class Walk:
    def __init__(self, state, gametype=0):
        self.r = Reader(state)
        self.gametype = gametype
        self.blocks = []      # (name, start, end, count)
        self.objects = []     # (offset, class, old address, image size, extras size)
        self.rule_image = None
        self.map_image = None
        self.known = {}
        for row in classes():
            if row["clsid"] is not None and row["clsid"].bytes_le not in self.known:
                self.known[row["clsid"].bytes_le] = row

    # -- objects ------------------------------------------------------
    def obj(self):
        """One OleSaveToStream record; returns the class name (None for a
        null CLSID, which OleSaveToStream(NULL) writes)."""
        r = self.r
        at = r.p
        clsid = r.bytes(16)
        if clsid == b"\0" * 16:
            return None
        row = self.known.get(clsid)
        if row is None:
            raise Desync("unknown CLSID %s at %d" % (uuid.UUID(bytes_le=clsid), at))
        name = row["class"]
        old = r.u32()
        size = row["size"] if row["size"] else LOCO_SIZE.get(name)
        if size is None:
            raise Desync("%s at %d: no size" % (name, at))
        img = r.bytes(size)
        x0 = r.p
        self.extras(name, img)
        self.objects.append((at, name, old, size, r.p - x0))
        return name

    def extras(self, name, img):
        r = self.r
        # The class's Save after AbstractClass::Save (or the base Save it
        # chains to). Element sizes in bytes.
        if name in LOCO_SIZE:
            if name in LOCO_PIGGY:
                flag = r.u8()
                if flag:
                    self.obj()
            return
        if name in ("UnitClass", "InfantryClass", "AircraftClass"):
            r.vec(4)                 # RadioClass 0x00636D20: +0xD0/+0xCC
            r.vec(4)                 # FootClass 0x004C9FE0: +0x488/+0x47C
            r.vec(4)                 #   +0x4AC/+0x4A0
            self.obj()               #   the locomotor (+0x564)
            return
        if name == "BuildingClass":
            r.vec(4)                 # RadioClass
            r.vec(4)                 # 0x0044F2F0: +0x54C/+0x540
            r.vec(4)                 #   +0x564/+0x558
            return
        if name in ("UnitTypeClass", "AircraftTypeClass", "InfantryTypeClass", "BuildingTypeClass"):
            for _ in range(18):      # TechnoTypeClass 0x006DEC10
                r.vec(4)
            if name == "InfantryTypeClass":   # 0x0050AD80
                r.vec(4)             # +0xBEC/+0xBE0
                r.vec(4)             # +0xBB4/+0xBA8
                r.vec(4)             # +0xBD0/+0xBC4
                r.bytes(0x260)       # *(+0xB98): DoControls
            elif name == "BuildingTypeClass":  # 0x0045E020
                r.vec(12)            # +0x140C/+0x1408
            return
        if name == "CellClass":      # 0x00478ED0: only when +0x28 is set
            if u32at(img, 0x28):
                r.vec(4)
            return
        if name == "HouseClass":     # 0x004EE440
            r.bytes(0x78)            # BaseClass 0x0042C8E0 at +0x55F0
            r.vec(16)                #   nodes
            r.vec(4)
            r.vec(4)
            for _ in range(12):      # CounterClass 0x00491DB0 +0x5420..+0x54D0
                r.vec(4)
            r.vec(4)                 # +0x1AC
            r.vec(4)                 # +0x48
            r.vec(8)                 # +0x5504
            r.vec(8)                 # +0x551C
            for _ in range(5):       # +0x60 +0x78 +0x90 +0xA8 +0xC0
                r.vec(4)
            flag = r.u32()           # +0x56CC != 0
            if flag:
                self.obj()
            return
        if name == "HouseTypeClass":  # 0x004FA150
            r.vec(4)
            r.vec(4)
            r.vec(4)
            return
        if name in ("FactoryClass", "SideClass", "TiberiumClass", "WarheadTypeClass",
                    "ParticleSystemClass", "WaveClass"):
            r.vec(4)
            return
        if name == "WeaponTypeClass":  # 0x00733DF0
            r.vec(4)
            r.vec(4)
            return
        if name == "FoggedObjectClass":  # 0x004C1C10
            r.vec(16)
            return
        if name == "ParticleTypeClass":  # 0x00621CD0
            r.vec(3)
            return
        if name == "SpawnManagerClass":  # 0x0068A970
            r.vec(0x18)
            return
        if name == "WaypointPathClass":  # 0x00725170
            r.vec(12)
            return
        # Every other class writes nothing after the image.

    # -- blocks -------------------------------------------------------
    def block(self, name, func, *args):
        start = self.r.p
        try:
            count = func(*args)
        except Desync as e:
            raise Desync("%s (block %s from %d)" % (e, name, start))
        self.blocks.append((name, start, self.r.p, count))
        return count

    def vector(self, name):
        def f():
            n = self.r.count()
            for _ in range(n):
                self.obj()
            return n
        return self.block(name, f)

    def raw(self, name, size):
        return self.block(name, lambda: (self.r.bytes(size), None)[1])

    def scenario(self):
        # ScenarioClass::Save part 0x00660F60: the 0x2460-byte image, then
        # three vectors of 4-byte items (+0x2264/+0x2258, +0x2280/+0x2274,
        # +0x229C/+0x2290).
        self.r.bytes(0x2460)
        for _ in range(3):
            self.r.vec(4)

    def rule(self):
        # RulesClass save 0x0064DE70: 0x14C0-byte image and 83 type lists
        # (21 inline, 62 through the TypeList helpers 0x00652A20..).
        self.rule_image = self.r.bytes(0x14C0)
        for _ in range(83):
            self.r.vec(4)

    def map(self):
        r = self.r
        # MouseClass::vf1f 0x0059FC80 -> RadarClass 0x00632E10 ->
        # DisplayClass 0x0049E840: the five map layers.
        for _ in range(5):
            r.vec(4)
        r.vec(8)                     # Radar +0x1268/+0x125C
        r.vec(4)                     # Radar +0x1230/+0x1224
        r.bytes(16)                  # Radar +0x14AC, +0x14A8, +0x14B0, +0x14B4
        r.u32()                      # Scen +0x838
        img = self.map_image = r.bytes(0x4F3C)
        r.bytes(u32at(img, 0x68) * 4)          # the cell pointer array
        for _ in range(12):
            r.bytes(u32at(img, 0x48) * 2)      # 12 short arrays +0x18..+0x44
        r.vec(16)                    # +0x5C/+0x50
        n = r.count()                # the cells worth saving (0x005480B0)
        for _ in range(n):
            self.obj()
        r.vec(4)                     # +0x1168/+0x115C
        r.vec(4)                     # +0xE0/+0xD4
        return n

    def globals(self):
        r = self.r
        # 0x00657A60
        r.bytes(12)                  # 0x00A40D20, 0x00A35DB4, 0x00A40D2C
        r.vec(4)                     # 0x00A40C60
        r.bytes(0x1B0)               # 0x00850EA0
        # 0x0051F3F0
        r.bytes(1 + 4 + 4 + 4 + 1 + 4 + 4 + 4 + 4 + 4)
        r.vec(4)                     # 0x00A51908
        r.vec(4)                     # 0x00A51880
        r.vec(4)                     # 0x00A518C8
        # back in 0x00657A60
        r.vec(4)                     # 0x00866160
        r.vec(4)                     # 0x00866238
        r.bytes(0x4C + 0x4C + 0x98 + 0x13 + 0x3C0 + 4)

    def veinholes(self):
        r = self.r
        # 0x00712150
        n = r.count()
        cells = (u32at(self.map_image, 0xF4) + 4) * u32at(self.map_image, 0xF0) * 2
        r.bytes(cells)
        per = u32at(self.rule_image, 0xD4) * 8
        for _ in range(n):
            r.u32()
            r.bytes(0xF0)
            r.bytes(cells)
            r.bytes(per)
            r.u32()
            r.vec(4)
        return n

    def walk(self):
        b = self.block
        b("Scenario 0x00660F60", self.scenario)
        self.raw("0x00855A90 (0x004B5C70)", 0x44)
        b("Rule 0x0064DE70", self.rule)
        self.vector("AnimTypes 0x008661E0")
        b("Map 0x0059FC80", self.map)
        self.vector("Tubes 0x008661C8")
        b("globals 0x00657A60", self.globals)
        b("Logic 0x00534A10", lambda: self.r.vec(4))
        b("Tactical", lambda: (self.obj(), 1)[1])
        for name, addr in VECTORS_1:
            self.vector("%s 0x%08X" % (name, addr))
        for name, addr in VECTORS_2:
            self.vector("%s 0x%08X" % (name, addr))
        b("SuperTimers 0x00A35DB8", lambda: self.r.vec(4))
        for name, addr in VECTORS_3:
            self.vector("%s 0x%08X" % (name, addr))
        b("Veinholes 0x00712150", self.veinholes)
        b("0x0063C310", lambda: (self.r.vec(0x40), self.r.u32())[0])
        for name, addr in VECTORS_4:
            self.vector("%s 0x%08X" % (name, addr))
        b("0x00839EA0 (0x00413590)", lambda: sum(self.r.vec(4) for _ in range(400)))
        b("Kamikaze 0x00531A40", lambda: self.r.vec(8))
        b("Bombs 0x004367C0", lambda: self.r.vec(4) + self.r.vec(4))
        self.vector("0x0084EB78 (0x006590C0)")
        self.vector("0x00AB6620 (0x00659140)")
        if self.gametype == 5:
            b("Session 0x00672830", lambda: self.r.bytes(self.r.u32()) and None)
        b("0x00714A90", lambda: self.r.vec(16))
        b("VoxClass 0x00716790", lambda: self.r.bytes(8) and None)
        b("0x00A35D78 (0x006E8310)", lambda: self.r.bytes(8) and None)
        return self


# Put_All's inline vector loops (0x006559xx..0x006563B9), in order.
VECTORS_1 = [
    ("HouseTypes", 0x00A35D08), ("Houses", 0x00A32298), ("Units", 0x00866198),
    ("UnitTypes", 0x00A35D48), ("InfantryTypes", 0x00A40350), ("Infantry", 0x00A35E48),
    ("BuildingTypes", 0x00A35CD8), ("Buildings", 0x00A40AF8), ("AircraftTypes", 0x00A3D278),
    ("Aircraft", 0x00A40398), ("Anims", 0x00A40960), ("TaskForces", 0x00A40890),
    ("TeamTypes", 0x00A40C48), ("Teams", 0x00866178), ("ScriptTypes", 0x00866258),
    ("Scripts", 0x00839900), ("TagTypes", 0x00ABFEA0), ("Tags", 0x00ABFE48),
    ("TriggerTypes", 0x00866208), ("Triggers", 0x00A40AA0), ("AITriggerTypes", 0x00A3D260),
]
# The vector helpers 0x006580C0..0x00658BC0 (one per vector).
VECTORS_2 = [
    ("TActions", 0x00ABFD88), ("TEvents", 0x00AC0808), ("Factories", 0x00A35E90),
    ("VoxelAnimTypes", 0x00A40AE0), ("VoxelAnims", 0x008399D0), ("WarheadTypes", 0x00839B00),
    ("WeaponTypes", 0x00839B90), ("ParticleTypes", 0x00A35E00), ("Particles", 0x00A35E28),
    ("ParticleSystemTypes", 0x00A35DD0), ("ParticleSystems", 0x00A32280),
    ("BulletTypes", 0x00A35CF0), ("Bullets", 0x00A40CE8), ("WaypointPaths", 0x00B25590),
    ("SmudgeTypes", 0x00A40BC8), ("OverlayTypes", 0x00A35DE8), ("LightSources", 0x00A6E818),
    ("BuildingLights", 0x00866220), ("Sides", 0x008661B0), ("Tiberiums", 0x00AC0B30),
    ("EMPulses", 0x00855A28), ("SuperWeaponTypes", 0x00A40338), ("Supers", 0x00A35D28),
]
# 0x00658C40..0x00658E40
VECTORS_3 = [
    ("TerrainTypes", 0x00A40320), ("Terrains", 0x00A40940), ("FoggedObjects", 0x00865E90),
    ("AlphaShapes", 0x0083C648), ("Waves", 0x00A40BE8),
]
# 0x00658EC0..0x00659040
VECTORS_4 = [
    ("CaptureManagers", 0x008505A0), ("Parasites", 0x00A76430), ("Temporals", 0x00AC02E0),
    ("SpawnManagers", 0x00ABD028),
]


# --- Yuri's Revenge (gamemd.exe 1.001) ------------------------------------
# Locomotor sizes in gamemd.exe (vtable slot 9): Jumpjet and Rocket grew.
LOCO_SIZE_YR = dict(LOCO_SIZE, JumpjetLocomotionClass=0x98, RocketLocomotionClass=0x60)


class WalkYR(Walk):
    """Put_All 0x0067D300 of gamemd.exe. Same record format; other sizes,
    more vectors and a few more classes (Airstrike, DiskLaser,
    SlaveManager)."""

    def __init__(self, state, gametype=0):
        Walk.__init__(self, state, gametype)
        self.known = {}
        for row in classes("gamemd.exe"):
            if row["clsid"] is not None and row["size"] is not None or (
                    row["clsid"] is not None and row["class"] in LOCO_SIZE_YR):
                self.known.setdefault(row["clsid"].bytes_le, row)

    def obj(self):
        r = self.r
        at = r.p
        clsid = r.bytes(16)
        if clsid == b"\0" * 16:
            return None
        row = self.known.get(clsid)
        if row is None:
            raise Desync("unknown CLSID %s at %d" % (uuid.UUID(bytes_le=clsid), at))
        name = row["class"]
        old = r.u32()
        size = row["size"] if row["size"] else LOCO_SIZE_YR.get(name)
        if size is None:
            raise Desync("%s at %d: no size" % (name, at))
        img = r.bytes(size)
        x0 = r.p
        self.extras(name, img)
        self.objects.append((at, name, old, size, r.p - x0))
        return name

    def extras(self, name, img):
        r = self.r
        if name in ("UnitTypeClass", "AircraftTypeClass", "InfantryTypeClass", "BuildingTypeClass"):
            for _ in range(20):      # TechnoTypeClass 0x00716DC0: 9 inline, 11 helpers
                r.vec(4)
            if name == "InfantryTypeClass":   # 0x00524B60
                r.vec(4)
                r.vec(4)
                r.vec(4)
                r.bytes(0x5E8)       # *(+0xE3C): DoControls (more sequences)
            elif name == "BuildingTypeClass":  # 0x00465300
                r.vec(12)
            return
        if name == "HouseClass":     # 0x00504080
            r.bytes(0x78)            # BaseClass 0x0042F070 at +0x5700
            r.vec(16)
            r.vec(4)
            r.vec(4)
            for _ in range(12):      # CounterClass 0x0049FB70 +0x5500..+0x55DC:
                r.u32()              #   its +0x10 (the total), then the counts
                r.vec(4)
            r.vec(4)                 # +0x258
            r.vec(4)                 # +0x3C
            r.vec(8)                 # +0x5608
            r.vec(8)                 # +0x5620
            for _ in range(11):      # +0x54 .. +0x144 (0x18 apart)
                r.vec(4)
            r.vec(8)                 # +0x170: per item a pointer and two shorts
            flag = r.u32()           # +0x57E0 != 0
            if flag:
                self.obj()
            return
        if name in ("WarheadTypeClass", "WeaponTypeClass"):  # 0x0075E2C0 / 0x00772EB0
            for _ in range(3):
                r.vec(4)
            return
        if name == "CaptureManagerClass":  # 0x004728E0: {controlled, node} pairs
            r.vec(8)
            return
        if name == "SlaveManagerClass":    # 0x006B1300: 0x14-byte slave nodes
            r.vec(0x14)
            return
        if name in ("AirstrikeClass", "DiskLaserClass"):
            return
        Walk.extras(self, name, img)

    def scenario(self):
        # 0x00689310: the 0x3740-byte image, then three vectors.
        self.r.bytes(0x3740)
        for _ in range(3):
            self.r.vec(4)

    def rule(self):
        # 0x00674730: the 0x18C0-byte image, 28 inline and 78 helper type
        # lists, then 16 x 3 bytes (0x006614F0).
        self.rule_image = self.r.bytes(0x18C0)
        for _ in range(28 + 78):
            self.r.vec(4)
        self.r.bytes(16 * 3)

    def map(self):
        r = self.r
        # MouseClass 0x005BE6D0 (Radar 0x00656AC0, Display 0x004AE720).
        for _ in range(5):
            r.vec(4)
        r.vec(8)
        r.vec(4)
        r.bytes(16)
        r.u32()
        img = self.map_image = r.bytes(0x556C)
        r.bytes(u32at(img, 0x6C) * 4)
        for _ in range(13):
            r.bytes(u32at(img, 0x4C) * 2)
        r.vec(16)                    # +0x60/+0x54
        n = r.count()
        for _ in range(n):
            self.obj()
        r.vec(4)                     # +0x116C/+0x1160
        r.vec(4)                     # +0xE4/+0xD8
        return n

    def globals(self):
        r = self.r
        # 0x0067F7E0
        r.bytes(12)
        r.vec(4)
        r.bytes(0x1B0)
        r.bytes(1 + 4 + 4 + 4 + 1 + 4 + 4 + 4 + 4 + 4 + 4 * 4)   # 0x00539890: four more ints
        r.vec(4)
        r.vec(4)
        r.vec(4)
        r.vec(4)
        r.vec(4)
        r.bytes(0x4C + 0x4C + 0x98 + 0x13 + 0x400 + 4)

    def veinholes(self):
        r = self.r
        # 0x0074ED60
        n = r.count()
        cells = (u32at(self.map_image, 0xF8) + 4) * u32at(self.map_image, 0xF4) * 2
        r.bytes(cells)
        per = u32at(self.rule_image, 0xDC) * 8
        for _ in range(n):
            r.u32()
            r.bytes(0x108)
            r.bytes(cells)
            r.bytes(per)
            r.u32()
            r.vec(4)
        return n

    def walk(self):
        b = self.block
        b("Scenario 0x00689310", self.scenario)
        self.raw("0x004C6340", 0x44)
        b("Rule 0x00674730", self.rule)
        self.vector("AnimTypes 0x008B4154")
        b("Map 0x005BE6D0", self.map)
        self.vector("Tubes 0x008B413C")
        b("globals 0x0067F7E0", self.globals)
        b("Logic 0x00551B20", lambda: self.r.vec(4))
        b("Tactical", lambda: (self.obj(), 1)[1])
        for addr in YR_VECTORS_1 + YR_VECTORS_2:
            self.vector("0x%08X" % addr)
        b("SuperTimers 0x00A83D54", lambda: self.r.vec(4))
        b("0x008B41E4", lambda: self.r.vec(4))
        for addr in YR_VECTORS_3:
            self.vector("0x%08X" % addr)
        b("Veinholes 0x0074ED60", self.veinholes)
        b("0x006607D0", lambda: (self.r.vec(0x40), self.r.u32())[0])
        for addr in YR_VECTORS_4:
            self.vector("0x%08X" % addr)
        b("0x00413850", lambda: sum(self.r.vec(4) for _ in range(400)))
        b("Kamikaze 0x0054E750", lambda: self.r.vec(8))
        b("Bombs 0x004391C0", lambda: self.r.vec(4) + self.r.vec(4))
        for addr in YR_VECTORS_5:
            self.vector("0x%08X" % addr)
        if self.gametype == 5:
            b("Session 0x0069B560", lambda: self.r.bytes(self.r.u32()) and None)
        b("0x00751620", lambda: self.r.vec(16))
        b("VoxClass 0x007533B0", lambda: self.r.bytes(8) and None)
        b("0x00721010", lambda: self.r.bytes(8) and None)
        return self


# gamemd.exe Put_All's inline vector loops, in order (data addresses).
YR_VECTORS_1 = [0x00A83C9C, 0x00A8022C, 0x008B410C, 0x00A83CE4, 0x00A8E34C, 0x00A83DEC,
                0x00A83C6C, 0x00A8EB44, 0x00A8B21C, 0x00A8E394, 0x00A8E9AC, 0x00A8E8D4,
                0x00A8ECA4, 0x008B40EC, 0x008B41CC, 0x008872B4, 0x00B0E784, 0x00B0E724,
                0x008B417C, 0x00A8EAEC, 0x00A8B204, 0x00B0E65C, 0x00B0F1A4]
# The helpers 0x0067FDF0..0x006807F0 (vector passed in edx).
YR_VECTORS_2 = [0x00A83E30, 0x00A8EB28, 0x00887388, 0x008874C0, 0x00887568, 0x00A83D98,
                0x00A83DC8, 0x00A83D68, 0x00A80208, 0x00A83C80, 0x00A8ED40, 0x00B72608,
                0x00A8EC18, 0x00A83D80, 0x00ABCA10, 0x008B4190, 0x008B4120, 0x00B0F4E8,
                0x008A3870, 0x00A8E330, 0x00A83CB8]
YR_VECTORS_3 = [0x00A8E318, 0x00A8E988, 0x008B3D10, 0x0088A0F0, 0x00A8EC38]
YR_VECTORS_4 = [0x0089E0F0, 0x008A0208, 0x00AC4910, 0x00B0EC60, 0x00889FB8, 0x00B0B880,
                0x00B0B5F0]
YR_VECTORS_5 = [0x0089C668, 0x00B04BD0]


def walk(state, gametype=0, yr=False):
    return (WalkYR if yr else Walk)(state, gametype).walk()


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    gametype = 0
    yr = "--yr" in argv
    if "--state" in argv:
        state = open(argv[argv.index("--state") + 1], "rb").read()
        if "--gametype" in argv:
            gametype = int(argv[argv.index("--gametype") + 1], 0)
    else:
        streams = read_save(argv[0])
        state = decompress_contents(streams["CONTENTS"])
        if "GameType" in streams:
            gametype, = struct.unpack_from("<I", streams["GameType"])
        if "Internal Version" in streams and struct.unpack_from("<I", streams["Internal Version"])[0] == 0x2B898:
            yr = True
    only = argv[argv.index("--class") + 1] if "--class" in argv else None
    w = (WalkYR if yr else Walk)(state, gametype)
    error = None
    try:
        w.walk()
    except Desync as e:
        error = str(e)
    if "--objects" in argv:
        for at, name, old, size, extra in w.objects:
            if only is None or only == name:
                print("%08X %-26s old %08X image %5d extras %d" % (at, name, old, size, extra))
    if "--objects" not in argv or "--blocks" in argv:
        for name, start, end, count in w.blocks:
            print("%08X %9d %-40s %s" % (start, end - start, name, "" if count is None else count))
    print("%d bytes of state, %d objects, parsed to %d" % (len(state), len(w.objects), w.r.p))
    if error:
        print("DESYNC: " + error)
        return 1
    if w.r.p != len(state):
        print("DESYNC: %d bytes left after the last block" % (len(state) - w.r.p))
        return 1
    print("OK: every byte consumed")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
