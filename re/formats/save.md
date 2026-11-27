# Save games (.sav)

A save game is an OLE structured-storage compound file (Microsoft
[MS-CFB]) written through `StgCreateDocfile`/`IStorage`/`IStream`; the
game objects are persisted as COM objects (imports `StgCreateDocfile`,
`StgOpenStorage`, `OleSaveToStream`, `OleLoadFromStream`,
`CoCreateInstance`) (`IPersistStream` on every
`AbstractClass` descendant, `CStreamClass` vtable `0x0079E6EC`
implementing `IStream`/`ILinkStream`, `SwizzleManagerClass` `0x007AC330`
for pointer fix-up after load, `LZOPipe`/`LZOStraw` for compression). The
port needs a minimal structured-storage implementation in `Platform/`
(AGENTS.md) and must stay byte-compatible with Windows saves.

Lister: `python3 -I tools/cfb_list.py FILE.sav [--head N]`.

## Container (MS-CFB, little-endian)

Header 512 bytes: signature `D0 CF 11 E0 A1 B1 1A E1`, minor/major version
at 0x18/0x1A, byte order `0xFFFE` at 0x1C, sector shift 0x1E, mini-sector
shift 0x20, directory sector count 0x28, FAT sector count 0x2C, first
directory sector 0x30, mini-stream cutoff 0x38, first mini-FAT 0x3C,
mini-FAT count 0x40, first DIFAT 0x44, DIFAT count 0x48, 109 DIFAT entries
at 0x4C. Directory entries 128 bytes: UTF-16 name (64 bytes) + length,
type (1 storage, 2 stream, 5 root), red-black colour, left/right/child,
CLSID, state, times, start sector, size.

## Streams of the user's sample `ALL01T.sav` (722 643 bytes)

Version 3.62 (minor 0x3E), 512-byte sectors, 64-byte mini
sectors, cutoff 4096; 12 FAT sectors, directory chain of 4 sectors, 1
mini-FAT sector, no DIFAT. Root storage without CLSID, no sub-storages,
15 streams (712 421 bytes in total), every sector chain matches its size:

| Stream | Size | Content (numbers only) |
|---|---|---|
| `Version` | 4 | u32 1 |
| `Internal Version` | 4 | u32 0x000288CC (meaning to check in game.exe) |
| `GameType` | 4 | u32 0 |
| `Campaign` | 4 | u32 1 |
| `Scenario Number` | 4 | u32 1 |
| `Scenario Description` | 60 | UTF-16 text |
| `Player Name`, `Player Name2` | 2 each | UTF-16, empty |
| `Player House` | 2 | u16 0 |
| `Executable Name` | 16 | UTF-16 file name (TS-era name) |
| `Start Time`, `Play Time`, `Last Save Time` | 8 each | Windows FILETIME (2013 in the sample) |
| `\x05SummaryInformation` | 404 | standard OLE property set (byte order `FFFE`) |
| `CONTENTS` | 711 891 | the game state, LZO-compressed |

`CONTENTS`: a chain of blocks `u32 compressed size, u32 uncompressed size
(65 536), LZO1X data`. Verified: 103 blocks; 102 decode to exactly 65 536
bytes; the last block also declares 65 536 but its LZO stream ends after
29 402 bytes (a short final block; 6 714 074 bytes in total). The block
layout differs from EA's RA1 `LZOPipe` (u16 sizes): in RA2 both sizes are
u32. The decompressed state starts with a u32 (0x80) followed by the
scenario file name; the object stream layout (class IDs, per-class
`Save`/`Load`) is still to be analysed in game.exe.
