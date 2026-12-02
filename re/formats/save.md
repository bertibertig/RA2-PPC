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
`Save`/`Load`) is below.

Decompress: `python3 -I tools/save_lzo.py FILE.sav OUT.bin` (OUT.bin
outside the repository).

## Object stream (Phase 7)

Writer: ScenarioClass::SaveGame 0x006554A0 → Put_All 0x006558B0 into a
CStreamClass (CLSID data 0x007A1AB0, CoCreateInstance; it packs the LZO
blocks into CONTENTS). Reader: LoadGame 0x00656890 → Get_All 0x00656B80;
SwizzleManagerClass 0x00ABD868 (Reset 0x0069FB10 before and after).

Every object goes through OleSaveToStream: 16-byte CLSID, then the
class's IPersistStream::Save. AbstractClass's part (Save 0x004100C0,
Load 0x00410120) writes the object's address (u32, the swizzle ID the
loader announces with Here_I_Am 0x0069FBA0) and then `Size_Of()` bytes
(vtable +0x30) of the object: its raw x86 memory image, with pointers
as they were in memory (the loader requests a fix-up for each pointer
field with Swizzle 0x0069FB20). Classes append data after the image (a
cell's fogged objects 0x00478ED0, a foot's locomotor, ...). Lists are
`u32 count` followed by the objects.

`tools/save_classes.py` lists every persisted class with its CLSID,
Load/Save and size (from the vtables); `tools/save_walk.py FILE.sav`
finds the objects of a save by their CLSIDs (summary per class, the
bytes between objects as "gaps").

Sizes (Size_Of): Unit 0x7D0, Infantry 0x5D8, Building 0x5E0, Aircraft
0x5C0, House 0x15F90, Cell 0x148, Anim 0x1A8, Bullet 0x148, Terrain
0xC8, UnitType 0xC10, BuildingType 0x1418 (full table in
retro68/RA2/Persist.cpp).

ALL01T.sav (6,714,074 bytes of state) in Put_All order (counts):
Scenario (0x2460-byte image + its vectors), a 0x44-byte block
(0x004B5C70), 0x0064DE70's block, 512 AnimTypes, the map (MouseClass
0x0059FC80; 6,336 cells), 0x00657A60's globals, the layers, the
Tactical, 22 HouseTypes, 8 Houses, 19 Units (+ locomotors), 59
UnitTypes, 45 InfantryTypes, 40 Infantry, 310 BuildingTypes, 190
Buildings, 9 AircraftTypes, 11 Aircraft, 35 Anims, 110 TaskForces, 152
TeamTypes, 90 ScriptTypes, 128 TagTypes, 115 Tags, 130 TriggerTypes, 117
Triggers, 113 AITriggerTypes, 435 TActions, 132 TEvents, 10
VoxelAnimTypes, 83 WarheadTypes, 137 WeaponTypes, 16 ParticleTypes, 13
ParticleSystemTypes, 1 ParticleSystem, 40 BulletTypes, 12 WaypointPaths,
46 SmudgeTypes, 243 OverlayTypes, 18 LightSources, 4 Sides, 4
Tiberiums, 7 SuperWeaponTypes, 56 Supers, 72 TerrainTypes, 344 Terrains,
4 Parasites, 7 SpawnManagers, then the tail (0x00712150 ..
0x006E8310). The scenario name field near the start reads "GDI2A.map" in
ALL01T.sav (a development save; fresh saves from ra2ref are the test
material).

The port (retro68/RA2/Persist.h, Saveload.cpp) maps each class's image
field by field (PersistImage, explicit byte order) and re-creates the
types from the INI files, matching the save's types by ID.
