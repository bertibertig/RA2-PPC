# RA2 PPC, GNU General Public License version 3 (LICENSE).
"""Compare the shape host test (shape_test) with an independent renderer.

    python3 -I tests/shape/compare.py SHAPE_TEST INSTALL_DIR OUTDIR

The script below is run through shape_test (the reconstructed
ConvertClass/blitters/CC_Draw_Shape) and rendered here from the archives
read by tools/ra2_mix.py with a separate SHP (TS) decoder
(re/formats/shp.md) and the palette rule 6-bit << 2 -> RGB565. Every scene
must match pixel for pixel. Images (game content) go to OUTDIR only; this
script prints counts and coordinates, never pixel data.
"""

import os
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import ra2_mix  # noqa: E402

W, H = 800, 600
SHADOW_MASK = 0x7BEF  # RGB565 "halve" mask (DSurface_ColorMask7F in shape_test.cpp)

FULL = "0 0 800 600"
SCRIPT = """
scene title
pal GLS.PAL
draw GLSL.SHP 0 0 0 %(full)s 0
save

scene menu
pal SHELL.PAL
draw MNSCRNL.SHP 0 84 16 %(full)s 0x400
draw MNBTTN.SHP 0 600 100 %(full)s 0x400
draw MNBTTN.SHP 1 600 130 %(full)s 0x400
draw MNBTTN.SHP 2 690 160 %(full)s 0x400
draw SDBTNANM.SHP 3 640 300 %(full)s 0x400
save

scene clip
pal GLS.PAL
draw GLSL.SHP 0 0 0 %(full)s 0
pal ANIM.PAL
draw BEACON.SHP 0 100 100 %(full)s 0
draw BEACON.SHP 1 -10 -7 %(full)s 0
draw BEACON.SHP 2 785 590 %(full)s 0
draw BEACON.SHP 3 20 20 150 120 100 80 0
draw BEACON.SHP 4 -12 -9 150 120 100 80 0
draw BEACON.SHP 4 90 70 150 120 100 80 0
draw BEACON.SHP 1 -40 30 150 120 100 80 0
draw BEACON.SHP 0 300 300 %(full)s 0x200
draw BEACON.SHP 0 340 300 %(full)s 1
draw BEACON.SHP 0 340 340 %(full)s 0x20
draw BEACON.SHP 5 400 100 %(full)s 0
draw BEACON.SHP 7 10 10 %(full)s 0
draw BEACON.SHP 99 10 10 %(full)s 0
draw BEACON.SHP 0 450 450 %(full)s 2
pal MOUSEPAL.PAL
draw MOUSE.SHP 2 500 400 %(full)s 0
draw MOUSE.SHP 3 -5 300 %(full)s 0
draw MOUSE.SHP 10 520 400 %(full)s 0x20
draw MOUSE.SHP 11 560 400 %(full)s 1
draw MOUSE.SHP 12 600 400 %(full)s 0x200
draw MOUSE.SHP 13 795 595 %(full)s 0
save

scene copy
pal GLS.PAL
draw GLSL.SHP 0 0 0 %(full)s 0
pal ANIM.PAL
draw BEACON.SHP 0 310 50 %(full)s 0
copy 100 100 200 150 150 130 0
copy 400 300 100 80 380 290 0
copy 0 0 120 90 600 450 1
copy 300 50 60 40 310 50 1
copy 300 50 60 40 290 50 0
copy 700 550 200 100 650 520 0
copy 0 10 800 50 0 5 0
copy 0 205 800 50 0 210 0
save
""" % {"full": FULL}

ARCHIVES = ["language.mix", "ra2.mix", "ra2.mix::local.mix", "ra2.mix::cache.mix",
            "ra2.mix::neutral.mix", "ra2.mix::conquer.mix"]


def find_file(directory, name):
    for entry in os.listdir(directory):
        if entry.lower() == name.lower():
            return os.path.join(directory, entry)
    raise SystemExit("%s not in %s" % (name, directory))


class Files:
    def __init__(self, install):
        self.mixes = []
        for spec in ARCHIVES:
            parts = spec.split("::")
            path = find_file(install, parts[0])
            self.mixes.append(ra2_mix.open_archive("::".join([path] + parts[1:])))

    def read(self, name):
        for mix in self.mixes:
            e = mix.find(name)
            if e is not None:
                return mix.read(e)
        raise SystemExit("%s not found" % name)


def palette565(data):
    out = []
    for i in range(256):
        r, g, b = ((data[3 * i + k] << 2) & 0xFF for k in range(3))
        out.append(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3))
    return out


class Shp:
    """SHP (TS) decoder: frames as rows of (index or None for transparent)."""

    def __init__(self, data):
        self.data = data
        _, self.width, self.height, self.count = struct.unpack_from("<4H", data, 0)

    def frame(self, n):
        if not 0 <= n < self.count:
            return None
        x, y, w, h, flags, _, _, off = struct.unpack_from("<4hIIII", self.data, 8 + 24 * n)
        if off == 0 or w <= 0 or h <= 0:
            return None
        comp = flags & 0xFF
        rows = []
        if comp & 2:  # RLE rows
            pos = off
            for _ in range(h):
                (length,) = struct.unpack_from("<H", self.data, pos)
                row, p, end = [], pos + 2, pos + length
                while p < end and len(row) < w:
                    v = self.data[p]
                    if v == 0:
                        row.extend([None] * self.data[p + 1])
                        p += 2
                    else:
                        row.append(v)
                        p += 1
                row = (row + [None] * w)[:w]
                rows.append(row)
                pos = end
        else:
            for r in range(h):
                rows.append(list(self.data[off + r * w: off + (r + 1) * w]))
        return x, y, w, h, comp, rows


def draw(img, shp, n, px, py, window, flags, pal):
    f = shp.frame(n)
    if f is None:
        return
    fx, fy, w, h, comp, rows = f
    rle = bool(comp & 2)
    if flags & 0x200:
        px -= int(shp.width / 2)
        py -= int(shp.height / 2)
    x0, y0 = px + fx, py + fy
    wx, wy, ww, wh = window
    sel = flags & 0x3F
    if sel & 6:
        return  # translucent blitters not reconstructed: nothing drawn
    darken = bool(sel & 1)
    plain = bool(sel & 0x20) and not rle and not darken
    for r in range(h):
        dy = y0 + r
        if not 0 <= dy < wh:
            continue
        for c in range(w):
            dx = x0 + c
            if not 0 <= dx < ww:
                continue
            v = rows[r][c]
            if v is None or (v == 0 and not plain):
                continue
            o = (wy + dy) * W + wx + dx
            img[o] = (img[o] >> 1) & SHADOW_MASK if darken else pal[v]


def blit_clip(d, dwin, s, swin):
    """Blit_Clip (0x00775190), same-size rectangles [x, y, w, h]."""
    if d[0] < 0:
        s[0] -= d[0]; s[2] += d[0]; d[2] += d[0]; d[0] = 0
    if d[1] < 0:
        s[1] -= d[1]; s[3] += d[1]; d[3] += d[1]; d[1] = 0
    over = d[0] - dwin[2] + d[2]
    if over > 0:
        s[2] -= over; d[2] -= over
    over = d[3] - dwin[3] + d[1]
    if over > 0:
        s[3] -= over; d[3] -= over
    if s[0] < 0:
        d[0] -= s[0]; s[2] += s[0]; d[2] += s[0]; s[0] = 0
    if s[1] < 0:
        d[1] -= s[1]; s[3] += s[1]; d[3] += s[1]; s[1] = 0
    over = s[2] - swin[2] + s[0]
    if over > 0:
        s[2] -= over; d[2] -= over
    over = s[1] - swin[3] + s[3]
    if over > 0:
        s[3] -= over; d[3] -= over
    return d[2] >= 1 and d[3] >= 1 and s[2] >= 1 and s[3] >= 1


def copy(img, sx, sy, w, h, dx, dy, trans):
    """XSurface::Copy_From within one surface: Blit_Clip, then Bit_Blit with
    the exe's row order and element order (overlap quirks included)."""
    full = [0, 0, W, H]
    d, s = [dx, dy, w, h], [sx, sy, w, h]
    if not blit_clip(d, full, s, full) or not blit_clip(d, full, s, full):
        return
    backwards = (s[0] < d[0] + d[2] and s[1] < d[1] + d[3] and d[0] < s[0] + s[2]
                 and d[1] < s[1] + s[3] and (s[1] < d[1] or (s[1] == d[1] and s[0] < d[0])))

    def span(dst, src, n, move):
        if move and not trans:  # BlitPlain::Blit_Move = memmove
            img[dst:dst + n] = img[src:src + n]
            return
        for i in range(n):  # forward, in place
            v = img[src + i]
            if v != 0 or not trans:
                img[dst + i] = v

    if 2 * d[2] == 2 * W:  # contiguous rows, same pitch
        span(d[1] * W + d[0], s[1] * W + s[0], min(s[2] * s[3], d[2] * d[3]), backwards)
        return
    rows = min(s[3], d[3])
    order = range(rows - 1, -1, -1) if backwards else range(rows)
    for r in order:
        span((d[1] + r) * W + d[0], (s[1] + r) * W + s[0], s[2], backwards)


def render(files):
    scenes = {}
    img, pal, name = None, None, None
    shapes = {}
    for line in SCRIPT.splitlines():
        f = line.split()
        if not f:
            continue
        if f[0] == "scene":
            name, img = f[1], [0] * (W * H)
        elif f[0] == "pal":
            pal = palette565(files.read(f[1]))
        elif f[0] == "draw":
            shp = shapes.get(f[1]) or shapes.setdefault(f[1], Shp(files.read(f[1])))
            n, px, py, wx, wy, ww, wh = (int(v) for v in f[2:9])
            draw(img, shp, n, px, py, (wx, wy, ww, wh), int(f[9], 0), pal)
        elif f[0] == "copy":
            copy(img, *(int(v) for v in f[1:8]))
        elif f[0] == "save":
            scenes[name] = img
    return scenes


def main():
    exe, install, outdir = sys.argv[1], sys.argv[2], sys.argv[3]
    os.makedirs(outdir, exist_ok=True)
    env = dict(os.environ, RA2_ROOT=install)
    out = subprocess.run([exe, os.path.join(install, "game.exe"), outdir], input=SCRIPT, env=env,
                         capture_output=True, text=True, timeout=600)
    for line in out.stderr.splitlines():
        if line.startswith("LOG "):
            print(line)
    if out.returncode != 0:
        print("shape_test failed (%d): %s" % (out.returncode, out.stdout.strip()[:300]))
        return 1
    files = Files(install)
    expected = render(files)
    failures = 0
    for scene, ref in expected.items():
        path = os.path.join(outdir, scene + ".raw")
        with open(path, "rb") as fh:
            got = list(struct.unpack("<%dH" % (W * H), fh.read()))
        diff = [i for i in range(W * H) if got[i] != ref[i]]
        drawn = sum(1 for v in ref if v != 0)
        if diff:
            failures += 1
            first = diff[0]
            print("FAIL %s: %d of %d pixels differ, first at %d,%d" % (scene, len(diff), W * H,
                                                                       first % W, first // W))
        else:
            print("ok   %s: pixel-exact (%d non-zero pixels)" % (scene, drawn))
        try:
            from PIL import Image
            data = bytearray()
            for p in ref:
                data += bytes((((p >> 11) & 31) * 255 // 31, ((p >> 5) & 63) * 255 // 63,
                               (p & 31) * 255 // 31))
            Image.frombytes("RGB", (W, H), bytes(data)).save(os.path.join(outdir, scene + "-ref.png"))
        except ImportError:
            pass
    print("%d scenes, %d failed; images in %s" % (len(expected), failures, outdir))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
