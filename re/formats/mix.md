# MIX archives (TS/RA2)

Reader: `tools/ra2_mix.py` (list, extract, verify, nested `outer.mix::inner.mix`).
All integers little-endian. Verified on the user's install (2026-11-27):
110 archives (70 top level, 40 nested), all structurally consistent, all 96
SHA-1 digests match.

## game.exe

- `MixFileClass` (`MixFile.cpp`, vtable `0x007A6470`, a `GenericNode`; `vf0`
  at `0x00595C60`), list `PAVMixFileClass::List` of the registered archives.
- Decryption pipeline as in Westwood's Straw/Pipe library: `PKStraw` (RSA
  key block) → `BlowStraw` (Blowfish) → `FileStraw`; `SHAStraw`/`SHAPipe`
  for the digest; `CCFileClass`/`CDFileClass`/`BufferIOFileClass`/
  `RawFileClass` for the file access, `RAMFileClass` for cached archives
  (vtables: PKStraw `0x007A81B8`, BlowStraw `0x007A6460`, SHAStraw
  `0x007A6478`).
- `Blowfish.dll` in the install folder is a COM server; game.exe's BlowStraw
  creates it through COM for the MIX index. The port runs the same
  algorithm in-process (WWLib/Blowfish.cpp); the result is identical
  (tests/wwlib).
- game.exe (`MixFileClass`, WWLib/Mixfile.cpp): `Offset(name)` upper-cases
  the name **in place** before hashing; `DataStart` is the absolute offset
  of the body in the physical file (a nested archive adds its window
  start); `Cache()` reads the body into memory and frees it again when the
  read is short, even if the buffer was the caller's. Nested archives
  (local, conquer, cameo, ...) are opened through `CCFileClass`, which
  finds them inside the registered archives.
- `ra2.mix` contains `key.ini` (151 bytes) with the same `[PublicKey]` value
  as below.

## Header

| Offset | Size | Field |
|---|---|---|
| 0 | u32 | flags, only when its low 16 bits are 0 ("extended" header) |
| | | `0x00010000` SHA-1 digest of the body appended after it |
| | | `0x00020000` encrypted index |

Old (unflagged) header, also the layout after decryption:

| Offset | Size | Field |
|---|---|---|
| 0 | u16 | file count |
| 2 | u32 | body size (bytes) |
| 6 | 12 × count | index entries |

Index entry: `u32 id`, `u32 offset` (relative to body start), `u32 size`.
The index is sorted by **signed** id (verified for every archive: sorted
signed, not unsigned); the game's lookup is a binary search over that order
(reference: EA `MIXFILE.CPP`, unverified in game.exe).

Body start:

- old header: `6 + 12·count`
- flags without encryption: `4 + 6 + 12·count`
- encrypted: `4 + 80 + pad8(6 + 12·count)` (index padded to whole 8-byte
  Blowfish blocks; observed padding 2 or 6 bytes)

With the checksum flag the 20-byte SHA-1 of the body (exactly `body size`
bytes from body start) follows the body. Bytes after body: 20 with checksum
flag, 0 without, in every archive. Entries end at most 15 bytes before the
end of the body (body padding, observed in all archives).

## Encrypted index

1. Bytes 4..83: key source, two 40-byte blocks.
2. Each block is a little-endian integer `c`; `m = c^65537 mod n`, written
   back little-endian, first 39 bytes kept (Westwood `PKey::Decrypt`:
   `Plain_Block_Size = (BitPrecision-1)/8 = 39`, `Crypt_Block_Size = 40`,
   `BitPrecision = bitcount(n) - 1`).
3. The first 56 of the 78 bytes are the Blowfish key (`MAX_KEY_LENGTH` 56).
4. Public modulus `n`: base64 `AihRvNoIbTn85FZRYNZRcT+i6KpU+maCsEqr3Q5q+LDB5tH7Tz2qQ38V`,
   a DER INTEGER (tag 2, length 40, big-endian), also in EA's GPL-3
   `CONST.CPP` and in `key.ini`. Exponent 65537 (the "fast" key).
5. Blowfish ECB, standard algorithm: each 8-byte block is two **big-endian**
   32-bit halves (EA `BlowfishEngine::Process_Block`); verified — the
   little-endian variant gives garbage counts. P/S boxes are the standard
   pi digits (the reader computes them).
6. Decrypt the first block to get count and body size, then the whole
   padded index.

## File IDs

TS/RA2 ID: upper-case the name; if `len % 4 != 0`, append one byte
`len % 4` and then `3 - len % 4` copies of the byte at
`len - len % 4`; ID = CRC-32 (zlib polynomial, `binascii.crc32`).
`local mix database.dat` → `0x366E051F`. The old TD/RA1 rotate-add ID is not
used: even the unflagged `theme.mix`, `thememd.mix` and the `audio*.mix`
archives use the CRC ID (all their names resolve with it).

## XCC local mix database

Not a Westwood structure; present only in `ecache44.mix` (an add-on cache,
47 names). Layout: 32-byte signature `"XCC by Olaf van der Spek\x1a\x04\x17\x27\x10\x19\x80\x00"`,
`u32 size, type, version, game, count`, then `count` NUL-terminated names
(verified on that file: 48 of 48 entries resolve).

## Names

The retail archives carry no name lists. `ra2_mix.py harvest` builds a
candidate list (scratch only, derived from game data) from the literal file
names in game.exe/gamemd.exe, the tokens of the INI files, and
`<theater tileset><nn>[a-h].<ext>` for the theater INIs; it resolves 9664
distinct names. Unresolved: `isogen.mix`, `generic.mix`, `genermd.mix`,
`isogenmd.mix` (0 named), most of `multi.mix` (26 of 97), part of the
`isourb`/`isoubn`/`isolun` tiles. Names are only needed for tools; the game
looks files up by name → ID.

## Verified contents

`ra2.mix` (flags `0x00030000`, 281 888 480 bytes, 21 entries, body at 348):
20 nested archives + `key.ini`:

| Nested | Flags | Files | Body bytes |
|---|---|---|---|
| cache.mix | 0x00030000 | 42 | 196 016 |
| conquer.mix | 0x00030000 | 289 | 16 280 432 |
| generic.mix | 0x00010000 | 139 | 15 808 688 |
| isogen.mix | 0x00010000 | 24 | 11 991 728 |
| isosnow.mix | 0x00010000 | 1013 | 28 746 512 |
| isotemp.mix | 0x00010000 | 1035 | 29 158 960 |
| isourb.mix | 0x00010000 | 1257 | 31 796 288 |
| load.mix | 0x00030000 | 83 | 25 477 072 |
| local.mix | 0x00030000 | 607 | 34 786 384 |
| neutral.mix | 0x00030000 | 69 | 45 570 656 |
| sidec01.mix / sidec02.mix | 0x00020000 | 51 / 51 | 2 098 704 / 2 101 856 |
| sidenc01.mix / sidenc02.mix | 0x00020000 | 85 / 77 | 6 934 048 / 6 973 120 |
| snow.mix / temperat.mix / urban.mix | 0x00010000 | 377 / 237 / 237 | 18 416 720 / 2 725 392 / 2 723 344 |
| sno.mix / tem.mix / urb.mix | 0x00010000 | 3 each | ~10.8 KB each |

`local.mix` holds 27 INI files, 116 VXL + 116 HVA, 130 PCX, 14 SHP, 5 AUD,
4 PAL, 2 FNT, 1 VPL (190 entries unnamed).

`language.mix` (flags `0x00030000`, 54 083 800 bytes, 6 entries, body at 164):
`audio.mix` (old header, 461 files: `audio.bag`, `audio.idx`, 459 WAV;
38 386 256 bytes), `ra2.csf` (518 358 bytes), `cameo.mix` (0x00030000, 203
files, 605 568 bytes), two Bink videos (7 184 840 and 7 185 012 bytes, one
is `ra2ts_l.bik`) and one SHP(TS) (195 432 bytes, unnamed).

Other top-level archives:

| Archive | Flags | Files | Notes |
|---|---|---|---|
| multi.mix | 0x00020000 | 97 | 96 multiplayer maps (INI text) + 1 other |
| maps01.mix / maps02.mix | 0x00020000 | 18 / 18 | campaign `.map` + 1 INI each |
| theme.mix | old | 16 | IMA ADPCM WAVs, 76 862 464 body bytes |
| movies01.mix / movies02.mix | 0x00030000 | 44 / 41 | 42 / 39 Bink + 1 INI (+1 unnamed) |
| ra2md.mix | 0x00030000 | 25 | 16 nested archives (Yuri's Revenge) |
| wdt.mix | 0x00030000 | 126 | |
| `*.mmx` (37), `*.yro` (13) | 0x00030000 | 2 each | `<map>.map` + `<map>.pkt` |
| langmd.mix | 0x00010000 | 10 | YR language data |
| ecache44.mix | 0x00020000 | 48 | has an XCC local mix database |

Inside archives, the nested-archive flags differ from the top level: theater
tile archives are checksum-only (`0x00010000`), the sidebar archives
encrypted without checksum (`0x00020000`).
