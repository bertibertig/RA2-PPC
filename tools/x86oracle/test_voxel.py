"""The voxel library of game.exe 1.006 against the port's host build.

    tools/host_run.sh --build-only
    RA2_VOXEL_TEST=1 RA2_VOXEL_OUT=DIR tools/host_run.sh
    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_voxel.py DIR

The host test (retro68/RA2/Voxtest.cpp) renders each model of the list
(default MCV, GTNK, GTNKTUR, HTNK) at facings 0..31 of 32 (frame = facing)
and the shadow of section 0, and dumps the colour buffer, the depth buffer
and the image rectangle after each. This script runs game.exe's own
functions in the same order on the same files: voxels.vpl (0x00716F40),
the static camera angles (0x00717D50, 0x00717D70), the light (0x00717FB0),
the view and rasterizer tables (0x00718060), the loaders (VoxLib 0x00719080,
MotLib 0x0059EB70, Scale 0x0059ED30), then per facing the steps of the
Techno draw 0x006D24E0 (light 0x007170D0, clear 0x007171D0, Multiply
0x00591180, section 0x007174C0, finish 0x007178E0) and of the shadow draw
0x006D2810 (0x00717360). The files come from ra2.mix::local.mix through
a fake FileClass. Prints the byte match per dump; exit status 1 on any
difference. Nothing is written.
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from oracle import Oracle, exe_dir  # noqa: E402
import ra2_mix  # noqa: E402

NEW, DELETE = 0x00782017, 0x00781D3B
LOAD_VPL = 0x00716F40
CAMERA_ANGLE_X, CAMERA_ANGLE_Z = 0x00717D70, 0x00717D50
SET_LIGHT, INIT_TABLES = 0x00717FB0, 0x00718060
IDENTITY, ROTATE_Z, MULTIPLY = 0x00590060, 0x005909A0, 0x00591180
VOXLIB_CTOR, VOXLIB_TAILER = 0x00719080, 0x00719860
MOTLIB_CTOR, MOTLIB_SCALE = 0x0059EB70, 0x0059ED30
SETUP_LIGHT, CLEAR, ADD_SECTION, ADD_SHADOW, FINISH = (
    0x007170D0, 0x007171D0, 0x007174C0, 0x00717360, 0x007178E0)
VIEW, LIGHT, SHADOW_OFFSET, CAMERA = 0x00839A70, 0x00839AB0, 0x00839A60, 0x00AF77A8
BUFFER, DEPTH = 0x00AE3408, 0x00AD0A70


def f32(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def f32_bits(value):
    return struct.unpack("<I", struct.pack("<f", value))[0]


class FakeFile:
    """A FileClass whose vtable entries are Python stubs (one file open at
    a time, as the loaders use them)."""

    SLOTS = {0x1C: ("open", 4), 0x24: ("read", 8), 0x28: ("seek", 8), 0x34: ("close", 0)}

    def __init__(self, o):
        self.o = o
        self.data = b""
        self.pos = 0
        vtable = o.alloc(0x100)
        self.obj = o.alloc(0x100)
        o.write_u32(self.obj, vtable)
        for slot in range(0, 0x100, 4):
            code = o.alloc(16, b"\xCC")
            o.write_u32(vtable + slot, code)
            name, pop = self.SLOTS.get(slot, (None, 0))
            o.stub(code, self._handler(slot, name), pop)

    def _handler(self, slot, name):
        def handler(o, args):
            if name is None:
                raise RuntimeError(f"FileClass vtable +{slot:#x} called")
            return getattr(self, name)(args)
        return handler

    def load(self, data):
        self.data = data
        self.pos = 0

    def open(self, args):
        self.pos = 0
        return 1

    def read(self, args):
        buf, size = args[0], args[1]
        chunk = self.data[self.pos:self.pos + size]
        self.o.write(buf, chunk)
        self.pos += len(chunk)
        return len(chunk)

    def seek(self, args):
        offset = struct.unpack("<i", struct.pack("<I", args[0]))[0]
        base = {0: 0, 1: self.pos, 2: len(self.data)}[args[1]]
        self.pos = max(0, min(len(self.data), base + offset))
        return self.pos

    def close(self, args):
        return 0


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = sys.argv[1]
    models = os.environ.get("RA2_VOXEL_TEST", "1")
    models = "MCV,GTNK,GTNKTUR,HTNK" if models in ("", "1") else models
    mixes = [ra2_mix.open_archive(os.path.join(exe_dir(), "ra2.mix") + "::" + inner)
             for inner in ("cache.mix", "local.mix")]

    def game_file(name):
        for mix in mixes:
            entry = mix.find(name)
            if entry is not None:
                return mix.read(entry)
        raise SystemExit(f"{name}: not in ra2.mix::cache.mix/local.mix")

    o = Oracle()
    o.stub(NEW, lambda o, a: o.alloc(max(a[0], 1)))
    o.stub(DELETE, lambda o, a: 0)
    file = FakeFile(o)

    # Init_Game's voxel part.
    file.load(game_file("VOXELS.VPL"))
    o.call(LOAD_VPL, ecx=file.obj)
    o.call(CAMERA_ANGLE_Z)
    o.call(CAMERA_ANGLE_X)
    o.call(IDENTITY, ecx=VIEW)
    angle = struct.unpack("<I", o.read(0x0079ACF0, 4))[0]
    o.call(SET_LIGHT, stack=[angle])
    o.write_u32(0x00AF6614, 1)
    o.write_u32(0x00AF6610, 0)
    o.call(INIT_TABLES)

    m = o.alloc(0x30)
    cur = o.alloc(0x30)
    full = o.alloc(0x30)
    ident = o.alloc(0x30)
    view2 = o.alloc(0x30)
    rect = o.alloc(0x18)
    total = same = 0
    failed = []
    for model in models.split(","):
        file.load(game_file(model + ".VXL"))
        vxl = o.alloc(0x1C)
        o.call(VOXLIB_CTOR, ecx=vxl, stack=[file.obj, 0])
        file.load(game_file(model + ".HVA"))
        hva = o.alloc(0x10)
        o.call(MOTLIB_CTOR, ecx=hva, stack=[file.obj])
        if o.read(vxl, 1)[0] or o.read(hva, 1)[0]:
            raise SystemExit(f"{model}: the exe's loaders failed")
        tailer, _ = o.call(VOXLIB_TAILER, ecx=vxl, stack=[0, 0])
        o.call(MOTLIB_SCALE, ecx=hva, stack=[o.read_u32(tailer + 0xC)])
        sections = o.read_u32(vxl + 4)
        hva_sections, frames, matrices = o.read_u32(hva + 4, 3)
        model_total = model_same = 0
        for facing in range(32):
            o.write(m, o.read(CAMERA, 0x30))
            o.call(ROTATE_Z, ecx=m, stack=[f32_bits(f32(f32(facing) * f32(6.283185307179586 / 32)))])
            # 0x006D24E0
            o.call(SETUP_LIGHT, ecx=vxl, edx=0, stack=[0, m, VIEW, LIGHT, f32_bits(3.0)])
            o.call(CLEAR)
            for i in range(sections):
                o.write(cur, o.read(m, 0x30))
                if i < hva_sections:
                    entry = matrices + 0x30 * ((facing % frames) * hva_sections + i)
                    o.call(MULTIPLY, ecx=cur, edx=m, stack=[entry])
                o.call(MULTIPLY, ecx=full, edx=VIEW, stack=[cur])
                o.call(ADD_SECTION, ecx=vxl, edx=i, stack=[0, full])
            o.call(FINISH, ecx=rect)
            dumps = [(f"{model}_{facing}", o.read(BUFFER, 65536) + o.read(DEPTH, 65536) + o.read(rect, 24))]
            # 0x006D2810, section 0, no mask
            o.call(MULTIPLY, ecx=cur, edx=m, stack=[matrices])
            o.call(IDENTITY, ecx=ident)
            o.call(CLEAR)
            o.call(MULTIPLY, ecx=view2, edx=VIEW, stack=[ident])
            o.call(ADD_SHADOW, ecx=vxl, edx=0, stack=[0, view2, cur, SHADOW_OFFSET, 0, 0, 0])
            o.call(FINISH, ecx=rect)
            dumps.append((f"{model}_{facing}s", o.read(BUFFER, 65536) + o.read(DEPTH, 65536) + o.read(rect, 24)))
            for name, want in dumps:
                with open(os.path.join(out, name + ".bin"), "rb") as f:
                    got = f.read()
                n = sum(1 for a, b in zip(want, got) if a == b)
                model_total += len(want)
                model_same += n
                if n != len(want) or len(got) != len(want):
                    first = next(k for k, (a, b) in enumerate(zip(want, got)) if a != b) \
                        if n != min(len(want), len(got)) else min(len(want), len(got))
                    failed.append(name)
                    ex = struct.unpack("<6i", want[-24:])
                    gr = struct.unpack("<6i", got[-24:])
                    print(f"  {name}: {n}/{len(want)} bytes, first difference at {first:#x}; "
                          f"rect exe {ex} port {gr}")
        print(f"{model}: {sections} section(s), {frames} frame(s): 64 dumps, "
              f"{model_same}/{model_total} bytes match ({100.0 * model_same / model_total:.4f} %)")
        total += model_total
        same += model_same
    print(f"all: {same}/{total} bytes match ({100.0 * same / total:.4f} %), "
          f"{len(failed)} dump(s) differ")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
