# RA2 PPC, GNU General Public License version 3 (LICENSE).
"""Check the font host test (font_test) against an independent renderer.

    python3 -I tests/font/compare.py FONT_TEST INSTALL_DIR OUTDIR [REF_TITLE_PNG]

Reads GAME.FNT (ra2.mix::local.mix) and ra2.csf (language.mix) from the
user's install with tools/ra2_mix.py, renders the same strings in Python
(re/formats/fnt.md) and compares header fields, string widths, positions
and every pixel of font_test's pictures. With REF_TITLE_PNG (the Windows
title screen, 800x600) the white text pixels inside the three text boxes
are compared with the port's title texts. Prints numbers only, never
game text.
"""

import os
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import ra2_mix  # noqa: E402

TITLE_LABELS = ("TXT_COPYRIGHT", "GUI:WWBrand", "GUI:LoadingEx")
SCREEN_W, SCREEN_H = 800, 600
WHITE = 0xFFFF


def find_file(directory, name):
    for entry in os.listdir(directory):
        if entry.lower() == name.lower():
            return os.path.join(directory, entry)
    raise SystemExit("%s not found in the install" % name)


class Font:
    """GAME.FNT, read independently of the C++ code (re/formats/fnt.md)."""

    def __init__(self, data):
        magic = data[:4]
        if magic != b"fonT":
            raise SystemExit("unexpected font magic %r" % magic)
        (self.font_width, self.stride, self.height, self.line_height, self.count,
         self.glyph_size) = struct.unpack_from("<6I", data, 4)
        table = struct.unpack_from("<65536H", data, 0x1C)
        self.table = table
        self.valid = sum(1 for v in table if v)
        self.glyphs = data[0x1C + 0x20000:]
        if len(self.glyphs) != self.count * self.glyph_size:
            raise SystemExit("font size mismatch")
        x = self.glyph(ord("X"))
        # Codes without a glyph draw 'X' inverted, in colour ^ 0x5555.
        self.default = bytes([x[0]]) + bytes((~b) & 0xFF for b in x[1:]) if x else None

    def glyph(self, code):
        index = self.table[code & 0xFFFF]
        if not index:
            return None
        start = (index - 1) * self.glyph_size
        return self.glyphs[start:start + self.glyph_size]

    def advance(self, code):
        g = self.glyph(code) or self.default
        return None if g is None else g[0] + 1

    def width(self, text, maxwidth=0):
        """Widest line and height; wraps as described in fnt.md."""
        x = count = maxx = 0
        h = self.line_height
        after_space = None
        max_at_space = 0
        prev = 0
        i = 0
        while i < len(text):
            c = text[i]
            i += 1
            if c == 9:
                x += 64
                x -= x % 64
            elif c in (10, 13):
                if prev != 13:
                    x = count = 0
                    h += self.line_height
            else:
                if c == 0x20:
                    after_space, max_at_space = i, maxx
                adv = self.advance(c)
                if adv is not None:
                    count += 1
                    x += adv
                    if maxwidth == 0 or x <= maxwidth:
                        maxx = max(maxx, x)
                    else:
                        if after_space is not None:
                            if count > 1:
                                i, maxx = after_space, max_at_space
                        else:
                            if count > 1:
                                x -= adv
                                i -= 1
                            maxx = max(maxx, x)
                        x = count = 0
                        h += self.line_height
                        after_space = None
            prev = c
        return maxx, h

    def draw(self, pixels, text, x, y, colour, clip):
        left, top, right, bottom = clip
        origin = x
        for c in text:
            if c in (10, 13):
                continue
            if c == 9:
                nxt = x + 64
                x = nxt - int(__import__("math").fmod(nxt - origin, 64))
                continue
            g = self.glyph(c)
            pen = colour
            if g is None:
                g, pen = self.default, colour ^ 0x5555
            w = g[0]
            for row in range(self.height):
                py = y + row
                if py < top or py > bottom:
                    continue
                bits = g[1 + row * self.stride:1 + (row + 1) * self.stride]
                for col in range(w):
                    px = x + col
                    if left <= px <= right and bits[col >> 3] & (0x80 >> (col & 7)):
                        pixels[py * SCREEN_W + px] = pen
            x += w + 1
        return x


def csf_strings(data, wanted):
    if data[:4] != b" FSC":
        raise SystemExit("unexpected CSF magic")
    labels = struct.unpack_from("<I", data, 8)[0]
    pos = 24
    found = {}
    keys = {w.lower(): w for w in wanted}
    for _ in range(labels):
        assert data[pos:pos + 4] == b" LBL"
        count, namelen = struct.unpack_from("<II", data, pos + 4)
        name = data[pos + 12:pos + 12 + namelen].decode("ascii")
        pos += 12 + namelen
        for n in range(count):
            kind = data[pos:pos + 4]
            length = struct.unpack_from("<I", data, pos + 4)[0]
            raw = bytes((~b) & 0xFF for b in data[pos + 8:pos + 8 + 2 * length])
            pos += 8 + 2 * length
            if kind == b"WRTS":
                extra = struct.unpack_from("<I", data, pos)[0]
                pos += 4 + extra
            if n == 0 and name.lower() in keys:
                found[keys[name.lower()]] = list(struct.unpack("<%dH" % length, raw))
    return [found[w] for w in wanted]


def read_ppm(path):
    with open(path, "rb") as f:
        data = f.read()
    parts = data.split(b"\n", 3)
    w, h = map(int, parts[1].split())
    body = parts[3]
    out = []
    for i in range(w * h):
        r, g, b = body[3 * i], body[3 * i + 1], body[3 * i + 2]
        out.append(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3))
    return out


def report(ok, text):
    print("%s %s" % ("ok  " if ok else "FAIL", text))
    return 0 if ok else 1


def main():
    exe, install, outdir = sys.argv[1], sys.argv[2], sys.argv[3]
    refpng = sys.argv[4] if len(sys.argv) > 4 else None
    ra2 = find_file(install, "ra2.mix")
    language = find_file(install, "language.mix")
    local = ra2_mix.open_archive(ra2 + "::local.mix")
    entry = local.find("GAME.FNT")
    font = Font(local.read(entry))
    lang = ra2_mix.open_archive(language)
    title = csf_strings(lang.read(lang.find("ra2.csf")), TITLE_LABELS)

    hexes = ["".join("%04X" % u for u in s) for s in title]
    out = subprocess.run([exe, os.path.join(install, "game.exe"), outdir] + hexes,
                         env=dict(os.environ, RA2_ROOT=install),
                         capture_output=True, text=True, timeout=600)
    if out.returncode != 0:
        print("font_test failed (%d): %s %s" % (out.returncode, out.stdout.strip()[-300:],
                                               out.stderr.strip()[:300]))
        return 1
    lines = {}
    for line in out.stdout.splitlines():
        f = line.split()
        lines.setdefault(f[0], []).append(f[1:])

    fails = 0
    got = tuple(int(v) for v in lines["FONT"][0])
    exp = (font.font_width, font.stride, font.height, font.line_height, font.count,
           font.glyph_size, font.valid)
    fails += report(got == exp, "GAME.FNT header: width %d stride %d height %d line %d glyphs %d "
                    "glyph size %d mapped codes %d" % got)

    strings = {
        "s1": [ord(c) for c in "Wird geladen..."],
        "s2": [ord(c) for c in "0123456789 ÄÖÜäöüß"],
        "s3": [ord(c) for c in "Tab\tstop, line\r\nbreak and a long line that wraps at sixty pixels"],
        "s4": [ord(c) for c in "Missing "] + [1, 0xFFFF] + [ord(c) for c in " glyphs"],
    }
    for label, maxw, okflag, w, h, w2 in lines["DIM"]:
        ew, eh = font.width(strings[label], int(maxw))
        ok = (int(okflag), int(w), int(h), int(w2)) == (1, ew, eh, ew)
        fails += report(ok, "dimension %s maxwidth %s: %s x %s (width call %s), Python %d x %d"
                        % (label, maxw, w, h, w2, ew, eh))

    # The test picture.
    clip = (0, 0, SCREEN_W - 1, SCREEN_H - 1)
    pix = [0] * (SCREEN_W * SCREEN_H)
    fmt = [ord(c) for c in "Wird 42%"]
    wfmt = font.width(fmt)[0]
    placements = [
        ("s1", strings["s1"], 10, 10),
        ("s2", strings["s2"], 10, 40),
        ("s2r", strings["s2"], 790 - font.width(strings["s2"])[0], 80),
        ("s1c", strings["s1"], -20, 590),
        ("fmt", fmt, 400 - int(wfmt / 2), 120),
    ]
    at = {a[0]: (int(a[1]), int(a[2])) for a in lines["AT"]}
    for label, text, x, y in placements:
        fails += report(at.get(label) == (x, y), "position %s: %s, Python %d,%d" % (label, at.get(label), x, y))
        font.draw(pix, text, x, y, WHITE, clip)
    got = read_ppm(os.path.join(outdir, "font_test.ppm"))
    diff = sum(1 for a, b in zip(got, pix) if a != b)
    lit = sum(1 for v in pix if v)
    fails += report(diff == 0, "test picture: %d of %d pixels differ (%d text pixels)"
                    % (diff, len(pix), lit))

    # The title screen.
    tpix = [0] * (SCREEN_W * SCREEN_H)
    w0 = font.width(title[0])[0]
    w1 = font.width(title[1])[0]
    boxes = []
    y0 = SCREEN_H - 60
    for label, text, x, y in (("copyright", title[0], SCREEN_W - w0 - 50, y0),
                              ("brand", title[1], SCREEN_W - w1 - 50, y0 + font.line_height + 3),
                              ("loading", title[2], 10, 10)):
        got_at = next((tuple(map(int, a[1:])) for a in lines["TITLE"] if a[0] == label), None)
        fails += report(got_at == (x, y), "title %s at %s, Python %d,%d" % (label, got_at, x, y))
        font.draw(tpix, text, x, y, WHITE, clip)
        boxes.append((x, y, font.width(text)[0], font.height))
    got = read_ppm(os.path.join(outdir, "font_title.ppm"))
    diff = sum(1 for a, b in zip(got, tpix) if a != b)
    fails += report(diff == 0, "title picture: %d pixels differ" % diff)

    if refpng and os.path.exists(refpng):
        try:
            from PIL import Image
        except ImportError:
            print("skip reference screenshot (no PIL)")
            return 1 if fails else 0
        ref = Image.open(refpng).convert("RGB")
        if ref.size != (SCREEN_W, SCREEN_H):
            print("skip reference screenshot (size %dx%d)" % ref.size)
        else:
            rp = ref.load()
            for (x, y, w, h), label in zip(boxes, ("copyright", "brand", "loading")):
                # Text pixels are pure white (0xFFFF); compare the mask in
                # the box (one pixel margin).
                ours = refs = both = 0
                for py in range(y - 1, y + h + 1):
                    for px in range(x - 1, x + w + 1):
                        a = tpix[py * SCREEN_W + px] == WHITE
                        b = rp[px, py] == (255, 255, 255)
                        ours += a
                        refs += b
                        both += a and b
                ok = ours == refs == both
                fails += report(ok, "Windows screenshot, %s box %dx%d at %d,%d: port %d, Windows %d, "
                                "common %d white pixels" % (label, w, h, x, y, ours, refs, both))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
