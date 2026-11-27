# CSF string tables

`ra2.csf` in `language.mix` (German install); YR adds `ra2md.csf` in
`langmd.mix`. All integers little-endian; strings are UTF-16LE with every
byte inverted (`~b`).

## game.exe

The string table code is not yet named in `functions.csv` (YRpp:
`StringTable::LoadFile`, `StringTable::LoadString`; reference, unverified).
The returned strings are `wchar_t` (2-byte UTF-16 on Windows); the port's
`wchar_t` must be 16-bit or the table is converted on load.

## Layout

Header (24 bytes):

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `" FSC"` |
| 4 | u32 | version (3) |
| 8 | u32 | label count |
| 12 | u32 | string count |
| 16 | u32 | unused (0) |
| 20 | u32 | language (0 US English, 1 UK English, 2 German, 3 French, …; reference for the other values) |

Each label:

| Size | Field |
|---|---|
| 4 | `" LBL"` |
| u32 | string count of this label (normally 1) |
| u32 | label name length (bytes) |
| n | label name (ASCII, not NUL-terminated) |

Each string of a label:

| Size | Field |
|---|---|
| 4 | `" RTS"` or `"WRTS"` |
| u32 | length in UTF-16 characters |
| 2 × length | text, each byte inverted |
| `WRTS` only: u32 + n | extra value length and ASCII extra value (sound file name) |

Labels are looked up case-insensitively by name (reference, unverified).

## Verified on the user's file (German `ra2.csf`, 518 358 bytes)

Version 3, 4479 labels, 4479 strings, unused 0, language 2 (German); every
label has exactly 1 string; 3275 ` RTS`, 1204 `WRTS`; parsing ends exactly
at the file end.
