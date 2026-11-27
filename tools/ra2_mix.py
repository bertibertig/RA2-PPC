#!/usr/bin/env python3
"""Reader for the Westwood MIX archives of Tiberian Sun / Red Alert 2.

    python3 -I tools/ra2_mix.py info    ARCHIVE [--names FILE]...
    python3 -I tools/ra2_mix.py list    ARCHIVE [--names FILE]... [--sort offset|id]
    python3 -I tools/ra2_mix.py extract ARCHIVE NAME|0xID|--all OUTDIR [--names FILE]...
    python3 -I tools/ra2_mix.py verify  ARCHIVE            # header, index, SHA-1
    python3 -I tools/ra2_mix.py id      NAME...            # print the file IDs
    python3 -I tools/ra2_mix.py harvest ARCHIVE|@FILE... --out FILE [--names FILE]...

ARCHIVE is a path, optionally followed by "::inner.mix" (repeatable) for an
archive inside an archive, e.g. "ra2.mix::local.mix". An inner archive is
read in place (byte range of the outer file), nothing is unpacked.

Format (re/formats/mix.md):
  - old header: u16 count, u32 body size, count x {u32 id, u32 offset,
    u32 size}; body follows the index.
  - new header: u32 flags (low u16 == 0); 0x00010000 = SHA-1 of the body
    appended after it, 0x00020000 = encrypted index. Encrypted: 80 bytes of
    key source, two 40-byte RSA blocks (little-endian integers) raised to
    65537 mod Westwood's public modulus, 39 bytes each, the first 56 of the
    78 bytes are the Blowfish key; then the index (6-byte header + 12 per
    entry, padded to 8) in Blowfish-ECB (32-bit halves big-endian).
  - IDs: CRC-32 (zlib polynomial) of the upper-cased name, padded TS/RA2
    style when the length is not a multiple of 4.

Known names: from "local mix database.dat" (XCC) inside an archive, from
--names files (one name per line, '#' comments) and from a small built-in
list of the standard top-level names. "harvest" writes a candidate names
list built from the INI files it can find in the archives and from the
literal file names in plain files given as @FILE (e.g. @game.exe), for use
with --names; write it outside the repository (it is derived from game
data).

Extracted files are game data: OUTDIR must lie outside the repository.

Blowfish: written from the published algorithm (Schneier 1993); the P and
S boxes are the hexadecimal digits of pi, computed here instead of being
stored. The public key value is Westwood's, as also found in EA's GPL-3
Red Alert source (CONST.CPP).
"""

import base64
import binascii
import hashlib
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

FLAG_CHECKSUM = 0x00010000
FLAG_ENCRYPTED = 0x00020000

# Westwood's public key (DER INTEGER, base64), exponent 65537.
WESTWOOD_PUBLIC_KEY = "AihRvNoIbTn85FZRYNZRcT+i6KpU+maCsEqr3Q5q+LDB5tH7Tz2qQ38V"
PUBLIC_EXPONENT = 0x10001

LMD_NAME = "local mix database.dat"
THEATER_INIS = ("temperat", "snow", "urban", "desert", "lunar", "urbann",
                "temperatmd", "snowmd", "urbanmd", "desertmd", "lunarmd", "urbannmd")
XCC_SIGNATURE = b"XCC by Olaf van der Spek\x1a\x04\x17\x27\x10\x19\x80\x00"

# Standard names (facts about the retail layout, no content).
BUILTIN_NAMES = """
local.mix cache.mix conquer.mix generic.mix isogen.mix isotemp.mix isosnow.mix
isourb.mix isodes.mix isolun.mix isoubn.mix temperat.mix snow.mix urban.mix
desert.mix lunar.mix urbann.mix tem.mix sno.mix urb.mix des.mix lun.mix ubn.mix
sidec01.mix sidec02.mix sidenc01.mix sidenc02.mix audio.mix speech01.mix
speech02.mix sounds.mix load.mix neutral.mix allied.mix soviet.mix shell.mix
cameo.mix cameocd.mix mousepal.mix
audio.bag audio.idx
rules.ini art.ini sound.ini eva.ini theme.ini ai.ini battle.ini mapsel.ini
missions.ini mpmodes.ini mpbattle.ini multi.ini menu.ini keyboard.ini
coop.ini dialog.ini tutorial.ini wdt.ini
ra2.csf
temperat.ini snow.ini urban.ini desert.ini lunar.ini urbann.ini
temperat.pal snow.pal urban.pal desert.pal lunar.pal urbann.pal
isotem.pal isosno.pal isourb.pal isodes.pal isolun.pal isoubn.pal
unittem.pal unitsno.pal uniturb.pal unitdes.pal unitlun.pal unitubn.pal
anim.pal palette.pal mousepal.pal cameo.pal shell.pal sidebar.pal
voxels.vpl mouse.sha mouse.shp
""".split() + [LMD_NAME]


# ---------------------------------------------------------------- IDs

def ra2_id(name):
    """TS/RA2 file ID: CRC-32 of the upper-cased, padded name."""
    data = name.upper().encode("latin-1")
    length = len(data)
    rest = length & 3
    if rest:
        whole = length - rest
        data += bytes([rest]) + bytes([data[whole]]) * (3 - rest)
    return binascii.crc32(data) & 0xFFFFFFFF


def td_id(name):
    """Old TD/RA1 ID (rotate-left-1 + add over little-endian dwords)."""
    data = name.upper().encode("latin-1")
    data += b"\0" * (-len(data) & 3)
    value = 0
    for (word,) in struct.iter_unpack("<I", data):
        value = (((value << 1) | (value >> 31)) + word) & 0xFFFFFFFF
    return value


# ---------------------------------------------------------------- Blowfish

def _pi_hex_words(count):
    """The first `count` 32-bit words of the fractional hex digits of pi."""
    bits = count * 32 + 64
    one = 1 << bits

    def arctan_inv(x):
        total = term = one // x
        x2 = x * x
        k = 1
        sign = -1
        while term:
            term //= x2
            total += sign * (term // (2 * k + 1))
            sign = -sign
            k += 1
        return total

    pi = 4 * (4 * arctan_inv(5) - arctan_inv(239))   # Machin
    frac = (pi - (3 << bits)) >> 64
    return [(frac >> (32 * (count - 1 - i))) & 0xFFFFFFFF for i in range(count)]


_PI_WORDS = None


def _pi_words():
    global _PI_WORDS
    if _PI_WORDS is None:
        _PI_WORDS = _pi_hex_words(18 + 4 * 256)
        assert _PI_WORDS[0] == 0x243F6A88 and _PI_WORDS[18] == 0xD1310BA6
    return _PI_WORDS


class Blowfish:
    def __init__(self, key):
        words = _pi_words()
        self.p = list(words[:18])
        self.s = [list(words[18 + 256 * i:18 + 256 * (i + 1)]) for i in range(4)]
        j = 0
        for i in range(18):
            data = 0
            for _ in range(4):
                data = (data << 8) | key[j % len(key)]
                j += 1
            self.p[i] ^= data
        left = right = 0
        for i in range(0, 18, 2):
            left, right = self._encrypt(left, right)
            self.p[i], self.p[i + 1] = left, right
        for box in self.s:
            for i in range(0, 256, 2):
                left, right = self._encrypt(left, right)
                box[i], box[i + 1] = left, right

    def _f(self, x):
        s = self.s
        return ((((s[0][x >> 24] + s[1][(x >> 16) & 0xFF]) & 0xFFFFFFFF)
                 ^ s[2][(x >> 8) & 0xFF]) + s[3][x & 0xFF]) & 0xFFFFFFFF

    def _encrypt(self, left, right):
        p = self.p
        for i in range(16):
            left ^= p[i]
            right ^= self._f(left)
            left, right = right, left
        left, right = right, left
        right ^= p[16]
        left ^= p[17]
        return left, right

    def _decrypt(self, left, right):
        p = self.p
        for i in range(17, 1, -1):
            left ^= p[i]
            right ^= self._f(left)
            left, right = right, left
        left, right = right, left
        right ^= p[1]
        left ^= p[0]
        return left, right

    def decrypt_ecb(self, data, word_order=">"):
        """Decrypt whole 8-byte blocks. Each 32-bit half is loaded
        big-endian (textbook Blowfish, EA's BlowfishEngine::Process_Block);
        verified on the user's MIX indexes. '<' is kept for experiments."""
        out = bytearray()
        fmt = word_order + "II"
        for off in range(0, len(data) - 7, 8):
            left, right = struct.unpack_from(fmt, data, off)
            out += struct.pack(fmt, *self._decrypt(left, right))
        return bytes(out)


# ---------------------------------------------------------------- RSA key

def _der_integer(blob):
    if blob[0] != 0x02:
        raise ValueError("not a DER INTEGER")
    length = blob[1]
    pos = 2
    if length & 0x80:
        n = length & 0x7F
        length = int.from_bytes(blob[2:2 + n], "big")
        pos += n
    return int.from_bytes(blob[pos:pos + length], "big")


def westwood_modulus():
    return _der_integer(base64.b64decode(WESTWOOD_PUBLIC_KEY))


def blowfish_key_from_source(key_source):
    """80-byte key source -> 56-byte Blowfish key (PKey::Decrypt)."""
    n = westwood_modulus()
    bit_precision = n.bit_length() - 1
    plain = (bit_precision - 1) // 8
    crypt = plain + 1
    out = b""
    for off in range(0, len(key_source) - crypt + 1, crypt):
        c = int.from_bytes(key_source[off:off + crypt], "little")
        m = pow(c, PUBLIC_EXPONENT, n)
        out += m.to_bytes(crypt, "little")[:plain]
    return out[:56], plain, crypt


# ---------------------------------------------------------------- archives

class Range:
    """A byte range of a file on disk."""

    def __init__(self, path, base=0, length=None):
        self.path = path
        self.base = base
        self.length = os.path.getsize(path) - base if length is None else length

    def read(self, offset, size):
        if offset < 0 or offset + size > self.length:
            raise ValueError("read past end of %s" % self.path)
        with open(self.path, "rb") as f:
            f.seek(self.base + offset)
            return f.read(size)

    def iter_chunks(self, offset, size, chunk=1 << 22):
        with open(self.path, "rb") as f:
            f.seek(self.base + offset)
            while size > 0:
                data = f.read(min(chunk, size))
                if not data:
                    raise ValueError("short read")
                size -= len(data)
                yield data

    def sub(self, offset, size):
        return Range(self.path, self.base + offset, size)


class Entry:
    __slots__ = ("id", "offset", "size", "name")

    def __init__(self, id_, offset, size):
        self.id, self.offset, self.size, self.name = id_, offset, size, None


class MixFile:
    def __init__(self, source, label):
        self.src = source
        self.label = label
        self.flags = None
        self.key = None
        self.key_block = None
        head = source.read(0, 4)
        (first,) = struct.unpack("<I", head)
        if first & 0xFFFF == 0:
            self.flags = first
            if first & FLAG_ENCRYPTED:
                key_source = source.read(4, 80)
                self.key, plain, crypt = blowfish_key_from_source(key_source)
                self.key_block = (plain, crypt)
                bf = Blowfish(self.key)
                first_block = bf.decrypt_ecb(source.read(84, 8))
                count, body = struct.unpack_from("<HI", first_block)
                index_len = 6 + 12 * count
                padded = (index_len + 7) & ~7
                index = bf.decrypt_ecb(source.read(84, padded))
                self.data_start = 84 + padded
                self.index_padding = padded - index_len
            else:
                index = source.read(4, 6)
                count, body = struct.unpack("<HI", index)
                index += source.read(10, 12 * count)
                self.data_start = 10 + 12 * count
                self.index_padding = 0
        else:
            count, body = struct.unpack("<HI", source.read(0, 6))
            index = source.read(0, 6 + 12 * count)
            self.data_start = 6 + 12 * count
            self.index_padding = 0
        self.count, self.body_size = count, body
        self.entries = [Entry(*struct.unpack_from("<III", index, 6 + 12 * i))
                        for i in range(count)]
        self.by_id = {e.id: e for e in self.entries}

    @property
    def has_checksum(self):
        return bool(self.flags and self.flags & FLAG_CHECKSUM)

    @property
    def encrypted(self):
        return bool(self.flags and self.flags & FLAG_ENCRYPTED)

    def find(self, name):
        if name.lower().startswith("0x"):
            return self.by_id.get(int(name, 16))
        return self.by_id.get(ra2_id(name)) or self.by_id.get(td_id(name))

    def read(self, entry):
        return self.src.read(self.data_start + entry.offset, entry.size)

    def sub(self, entry):
        return self.src.sub(self.data_start + entry.offset, entry.size)

    def check(self):
        """Structural checks; returns a list of (ok, text)."""
        out = []
        end = 0
        overlaps = 0
        last = None
        for e in sorted(self.entries, key=lambda e: e.offset):
            if last is not None and e.offset < last.offset + last.size:
                overlaps += 1
            end = max(end, e.offset + e.size)
            last = e
        out.append((end <= self.body_size,
                    "entries end at %d, body size %d" % (end, self.body_size)))
        out.append((overlaps == 0, "%d overlapping entries" % overlaps))
        ids = [e.id for e in self.entries]
        signed = [i - (1 << 32) if i & 0x80000000 else i for i in ids]
        out.append((True, "index sorted by signed id: %s, by unsigned id: %s"
                    % (signed == sorted(signed), ids == sorted(ids))))
        out.append((len(set(ids)) == len(ids), "%d duplicate ids" % (len(ids) - len(set(ids)))))
        tail = self.src.length - self.data_start - self.body_size
        out.append((True, "bytes after body: %d" % tail))
        if self.has_checksum:
            if tail < 20:
                out.append((False, "checksum flag set but no 20-byte digest"))
            else:
                sha = hashlib.sha1()
                for chunk in self.src.iter_chunks(self.data_start, self.body_size):
                    sha.update(chunk)
                stored = self.src.read(self.data_start + self.body_size, 20)
                out.append((sha.digest() == stored, "SHA-1 of body %s stored digest"
                            % ("matches" if sha.digest() == stored else "DOES NOT match")))
        return out


def parse_lmd(data):
    """Names from an XCC 'local mix database.dat'."""
    if not data.startswith(XCC_SIGNATURE):
        return []
    # XCC header: signature[32], size, type, version; then (lmd) game, count.
    size, kind, version, game, count = struct.unpack_from("<5I", data, 32)
    pos = 52
    names = []
    for _ in range(count):
        end = data.find(b"\0", pos)
        if end < 0:
            break
        names.append(data[pos:end].decode("latin-1"))
        pos = end + 1
    return names


def load_names(files):
    names = list(BUILTIN_NAMES)
    for path in files or ():
        with open(path, encoding="latin-1") as f:
            for line in f:
                line = line.split("#", 1)[0].strip()
                if line:
                    names.append(line)
    return names


def open_archive(spec, names=None):
    """Open "outer.mix::inner.mix::..." and resolve names."""
    parts = spec.split("::")
    mix = MixFile(Range(parts[0]), os.path.basename(parts[0]))
    name_list = load_names(names)
    resolve(mix, name_list)
    for inner in parts[1:]:
        entry = mix.find(inner)
        if entry is None:
            raise SystemExit("%s: no entry %s in %s" % (spec, inner, mix.label))
        mix = MixFile(mix.sub(entry), inner)
        resolve(mix, name_list)
    return mix


_TABLES = {}


def _tables(names):
    """(ra2 id -> name, td id -> name) for a names list, cached."""
    key = id(names)
    if key not in _TABLES:
        ra2, td = {}, {}
        for name in names:
            ra2.setdefault(ra2_id(name), name)
        _TABLES[key] = (names, ra2, td)
    return _TABLES[key]


def resolve(mix, names):
    _, table, td = _tables(names)
    lmd = mix.find(LMD_NAME)
    extra = parse_lmd(mix.read(lmd)) if lmd else []
    mix.lmd_names = len(extra)
    local = {ra2_id(n): n for n in extra}
    old = mix.flags is None
    if old and not td:
        for name in names:
            td.setdefault(td_id(name), name)
    for e in mix.entries:
        e.name = local.get(e.id) or table.get(e.id)
        if e.name is None and old and e.id in td:
            # Old-header archives may use the TD/RA1 ID.
            e.name = td[e.id] + " (td-id)"


# ---------------------------------------------------------------- commands

def describe(mix):
    lines = ["archive   %s" % mix.label,
             "header    %s" % ("old (unflagged)" if mix.flags is None
                               else "new, flags 0x%08X" % mix.flags),
             "files     %d" % mix.count,
             "body      %d bytes at %d (index padding %d)" % (mix.body_size, mix.data_start,
                                                          mix.index_padding),
             "length    %d" % mix.src.length]
    if mix.encrypted:
        lines.append("rsa       %d-byte blocks -> %d bytes, key %d bytes"
                     % (mix.key_block[1], mix.key_block[0], len(mix.key)))
    known = sum(1 for e in mix.entries if e.name)
    lines.append("names     %d of %d resolved (%d from local mix database)"
                 % (known, mix.count, mix.lmd_names))
    return lines


def cmd_list(args):
    names, sort = [], "offset"
    spec = args[0]
    rest = args[1:]
    while rest:
        if rest[0] == "--names":
            names.append(rest[1]); rest = rest[2:]
        elif rest[0] == "--sort":
            sort = rest[1]; rest = rest[2:]
        else:
            raise SystemExit("unknown option %s" % rest[0])
    mix = open_archive(spec, names)
    for line in describe(mix):
        print("# " + line)
    key = (lambda e: e.offset) if sort == "offset" else (lambda e: e.id)
    for e in sorted(mix.entries, key=key):
        print("%08X %10d %10d %s" % (e.id, e.offset, e.size, e.name or ""))


def inside_repo(path):
    real = os.path.realpath(path)
    return real == ROOT or real.startswith(ROOT + os.sep)


def cmd_extract(args):
    names = []
    while "--names" in args:
        i = args.index("--names")
        names.append(args[i + 1])
        del args[i:i + 2]
    spec, what, outdir = args
    if inside_repo(outdir):
        raise SystemExit("refusing to extract game data into the repository: %s" % outdir)
    mix = open_archive(spec, names)
    os.makedirs(outdir, exist_ok=True)
    if what == "--all":
        targets = mix.entries
    else:
        entry = mix.find(what)
        if entry is None:
            raise SystemExit("%s not found in %s" % (what, spec))
        if entry.name is None and not what.lower().startswith("0x"):
            entry.name = what
        targets = [entry]
    for e in targets:
        fname = (e.name.replace(" (td-id)", "") if e.name else "%08X.bin" % e.id)
        fname = os.path.basename(fname.replace("\\", "/"))
        with open(os.path.join(outdir, fname), "wb") as f:
            for chunk in mix.src.iter_chunks(mix.data_start + e.offset, e.size):
                f.write(chunk)
        print("%s %d" % (fname, e.size))


def cmd_verify(args):
    mix = open_archive(args[0], [])
    for line in describe(mix):
        print(line)
    bad = 0
    for ok, text in mix.check():
        print("%s %s" % ("ok  " if ok else "FAIL", text))
        bad += not ok
    return 1 if bad else 0


def cmd_id(args):
    for name in args:
        print("%08X %08X %s" % (ra2_id(name), td_id(name), name))


def cmd_harvest(args):
    """Candidate names from INI files found in the given archives."""
    import re
    out = None
    names = []
    specs = []
    while args:
        if args[0] == "--out":
            out = args[1]; args = args[2:]
        elif args[0] == "--names":
            names.append(args[1]); args = args[2:]
        else:
            specs.append(args[0]); args = args[1:]
    if out is None or inside_repo(out):
        raise SystemExit("--out must be given and lie outside the repository")
    tokens = set()
    tile_tokens = set()
    literal = set()
    word = re.compile(rb"[A-Za-z0-9_\-]{2,24}")
    fname = re.compile(rb"[A-Za-z0-9_\- ]{1,40}\.[A-Za-z0-9]{3}(?![A-Za-z0-9])")
    for spec in specs:
        if spec.startswith("@"):
            # A plain file (e.g. game.exe): take literal file names from it.
            with open(spec[1:], "rb") as f:
                literal.update(m.decode("latin-1").strip().lower()
                               for m in fname.findall(f.read()))
            continue
        mix = open_archive(spec, names)
        for e in mix.entries:
            if e.name and e.name.lower().endswith(".ini"):
                data = mix.read(e)
                found = set(t.decode("latin-1").lower() for t in word.findall(data))
                tokens.update(found)
                if e.name.lower()[:-4] in THEATER_INIS:
                    tile_tokens.update(t for t in found if len(t) <= 8)
                literal.update(m.decode("latin-1").strip().lower()
                               for m in fname.findall(data))
    exts = (".shp", ".vxl", ".hva", ".pal", ".ini", ".mix", ".wav", ".aud", ".tmp",
            ".tem", ".sno", ".urb", ".des", ".lun", ".ubn", ".map", ".mpr", ".bik",
            ".csf", ".pcx", ".fnt", ".str", ".mmx", ".pkt", ".ubn", ".mrf")
    cands = set(BUILTIN_NAMES) | literal
    for t in tokens:
        for ext in exts:
            cands.add(t + ext)
        for suffix in ("icon", "uico", "anim", "make", "barl", "tur", "bib"):
            cands.add(t + suffix + ".shp")
        for suffix in ("tur", "barl", "wo"):
            cands.add(t + suffix + ".vxl")
            cands.add(t + suffix + ".hva")
    # Isometric tiles: <FileName from the theater INI><nn>[a-z].<theater ext>
    tile_exts = (".tem", ".sno", ".urb", ".des", ".lun", ".ubn")
    for t in tile_tokens:
        for n in range(1, 100):
            for v in ("",) + tuple("abcdefgh"):
                for ext in tile_exts:
                    cands.add("%s%02d%s%s" % (t, n, v, ext))
    with open(out, "w", encoding="latin-1") as f:
        for c in sorted(cands):
            f.write(c + "\n")
    print("%d tokens, %d candidate names -> %s" % (len(tokens), len(cands), out))


def main(argv):
    if len(argv) < 2 or argv[0] in ("-h", "--help"):
        print(__doc__)
        return 0
    cmd, args = argv[0], argv[1:]
    if cmd == "list":
        cmd_list(args)
    elif cmd == "info":
        names = [args[i + 1] for i, a in enumerate(args) if a == "--names"]
        for line in describe(open_archive(args[0], names)):
            print(line)
    elif cmd == "extract":
        cmd_extract(list(args))
    elif cmd == "verify":
        return cmd_verify(args)
    elif cmd == "id":
        cmd_id(args)
    elif cmd == "harvest":
        cmd_harvest(list(args))
    else:
        raise SystemExit("unknown command %s" % cmd)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
