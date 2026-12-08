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
Load/Save and size (from the vtables). `tools/save_walk.py FILE.sav`
parses the whole state in Put_All's order (`--blocks`: offset, size and
object count per block; `--objects`; `--class NAME`; `--state FILE.bin`
for a decompressed state) and reports "OK: every byte consumed" or the
first desync. It consumes ALL01T.sav, SOV01T.sav, SAVE0029.SAV and
SAVE4823.SAV (1.006, ra2ref) and the port's own saves to the last byte.

Sizes (Size_Of): Unit 0x7D0, Infantry 0x5D8, Building 0x5E0, Aircraft
0x5C0, House 0x15F90, Cell 0x148, Anim 0x1A8, Bullet 0x148, Terrain
0xC8, UnitType 0xC10, BuildingType 0x1418 (full table in
retro68/RA2/Persist.cpp).

### Block order (Put_All 0x006558B0 / Get_All 0x00656B80)

`vec N` is a u32 count followed by count items of N bytes; `objects` is
a u32 count followed by object records (OleSaveToStream). Addresses in
parentheses are the save/load functions; names in brackets are the
vector's address.

| # | Block | Content |
|---|---|---|
| 1 | Scenario (0x00660F60 / 0x006610C0) | 0x2460-byte image, then 3 × vec 4 (+0x2258, +0x2274, +0x2290). The elapsed timer is stopped first (total += now - start, start = -1) and restarted after |
| 2 | 0x004B5C70 | 0x44 raw bytes of 0x00855A90 |
| 3 | Rules (0x0064DE70 / 0x0064E6B0) | 0x14C0-byte image, 83 × vec 4. Image +0xD4 sizes a veinhole array (block 14) |
| 4 | AnimTypes [0x008661E0] | objects |
| 5 | Map (MouseClass 0x0059FC80 / 0x0059F530) | DisplayClass: 5 layers, each vec 4 (pointers). RadarClass: vec 8 (+0x125C), vec 4 (+0x1224), 16 raw bytes. u32 Scen +0x838 (theater). The 0x4F3C-byte map image; img[+0x68] × 4 bytes (cell pointer array); 12 × img[+0x48] × 2 bytes; vec 16 (+0x50); u32 N + N Cell objects (map iterator order); vec 4 (+0x115C: the cells with tags, list +0x1158, count +0x1168); vec 4 (+0xE0) |
| 6 | Tubes [0x008661C8] | objects |
| 7 | Globals (0x00657A60 / 0x00657C40) | u32 GasSystem [0x00A40D20], u32 PlayerPtr [0x00A35DB4], u32 Frame [0x00A40D2C]; vec 4 CurrentObjects [0x00A40C60]; 0x1B0 bytes [0x00850EA0]; ion storm (0x0051F3F0: 34 bytes, then 3 × vec 4 of anims); vec 4 LogicTriggers [0x00866160]; vec 4 MapTriggers [0x00866238]; raw 0x4C + 0x4C + 0x98 + 0x13 + 0x3C0 + 4 (crate tables, MissionControl, 0x00AB9174) |
| 8 | Logic (0x00534A10) | vec 4 (pointers) |
| 9 | Tactical | one object |
| 10 | Inline vectors | objects each: HouseTypes [A35D08], Houses [A32298], Units [866198], UnitTypes [A35D48], InfantryTypes [A40350], Infantry [A35E48], BuildingTypes [A35CD8], Buildings [A40AF8], AircraftTypes [A3D278], Aircraft [A40398], Anims [A40960], TaskForces [A40890], TeamTypes [A40C48], Teams [866178], ScriptTypes [866258], Scripts [839900], TagTypes [ABFEA0], Tags [ABFE48], TriggerTypes [866208], Triggers [A40AA0], AITriggerTypes [A3D260] |
| 11 | Helpers 0x006580C0.. (stride 0x80) | objects each: TActions [ABFD88], TEvents [AC0808], Factories [A35E90], VoxelAnimTypes [A40AE0], VoxelAnims [8399D0], WarheadTypes [839B00], WeaponTypes [839B90], ParticleTypes [A35E00], Particles [A35E28], ParticleSystemTypes [A35DD0], ParticleSystems [A32280], BulletTypes [A35CF0], Bullets [A40CE8], WaypointPaths [B25590], SmudgeTypes [A40BC8], OverlayTypes [A35DE8], LightSources [A6E818], BuildingLights [866220], Sides [8661B0], Tiberiums [AC0B30], EMPulses [855A28], SuperWeaponTypes [A40338], Supers [A35D28] |
| 12 | Super timers [0x00A35DB8] | vec 4 (pointers: the supers' swizzle IDs; the countdowns on screen, kept by the port) |
| 13 | Helpers (continued) | objects each: TerrainTypes [A40320], Terrains [A40940], FoggedObjects [865E90], AlphaShapes [83C648], Waves [A40BE8] |
| 14 | Veinholes (0x00712150) | u32 count; (MapHeight + 4) × MapWidth × 2 bytes (map image +0xF4/+0xF0); per monster: u32, 0xF0 image, the same surface size, Rules +0xD4 × 8 bytes, u32, vec 4 |
| 15 | Radar events (0x0063C310) | vec 0x40, u32 |
| 16 | Helpers (continued) | objects each: CaptureManagers [8505A0], Parasites [A76430], Temporals [AC02E0], SpawnManagers [ABD028] |
| 17 | Aircraft tracker [0x00839EA0] (0x00413590) | 400 × vec 4 |
| 18 | Kamikaze [0x00A6E428] (0x00531A40) | vec 8 |
| 19 | Bomb list [0x008322E0] (0x004367C0) | vec 4, vec 4 |
| 20 | Bombs [0x0084EB78] (0x006590C0) | objects |
| 21 | RadSites [0x00AB6620] (0x00659140) | objects |
| 22 | Session (0x00672830 / 0x00672880) | only when GameType is 5 (skirmish): u32 size (0xEC), then size bytes |
| 23 | Static sounds (0x00714A90) | vec 16 |
| 24 | VoxClass (0x00716790 / 0x007167D0) | u32 0x566F7853 "SxoV", u32 0x566F7845 "ExoV" |
| 25 | Theme [0x00A35D78] (0x006E8310 / 0x006E8340) | i32 +4 (score), i32 +8 (pending); the load plays the score |

### Class extras (after the image)

| Class | Extras |
|---|---|
| Unit, Infantry, Aircraft | Radio vec 4; Foot vec 4 (+0x488 / +0x47C), vec 4 (+0x4AC / +0x4A0); the locomotor object |
| Building | Radio vec 4; vec 4 (+0x54C); vec 4 (+0x564) |
| Locomotors | none; Drive, DropPod, Teleport, Ship and Walk add a byte flag (image +0x68, +0x2C, +0x48, +0x68, +0x38) and, if set, a nested locomotor object |
| UnitType, InfantryType, BuildingType, AircraftType | 18 × vec 4 (TechnoType) |
| InfantryType | then 3 × vec 4 and 0x260 raw bytes (the sequence) |
| BuildingType | then vec 12 (+0x1408) |
| Cell | vec 4 only when image +0x28 is non-zero |
| House | 0x78 raw (BaseClass), vec 16, vec 4, vec 4; 12 × vec 4 (+0x5420..+0x54D0); vec 4 (+0x1AC), vec 4 (+0x48), vec 8 (+0x5504), vec 8 (+0x551C), vec 4 at +0x60, +0x78, +0x90, +0xA8, +0xC0; u32 flag and, if set, an object (+0x56CC) |
| HouseType | 3 × vec 4 |
| Factory, Side, Tiberium, WarheadType, ParticleSystem, Wave | vec 4 |
| WeaponType | 2 × vec 4 |
| FoggedObject | vec 16 |
| ParticleType | vec 3 |
| SpawnManager | vec 0x18 |
| WaypointPath | vec 12 |
| all others | none |

Exercised by the four samples: everything except the Cell +0x28 list,
the House +0x56CC object, set piggyback flags, FoggedObject, Wave,
veinhole monsters, the kamikaze, bomb and RadSite lists, Temporal,
CaptureManager, VoxelAnim, AlphaShape, EMPulse, BuildingLight and Tube
(taken from the exe's Save functions only).

ALL01T.sav (1.006, ra2ref, 2026-12-01) per block: 512 AnimTypes, 6,336
cells, 22 HouseTypes, 8 Houses, 19 Units, 40 Infantry, 190 Buildings,
11 Aircraft, 35 Anims, 435 TActions, 132 TEvents, 18 LightSources, 344
Terrains, 4 Parasites, 7 SpawnManagers (`save_walk.py --blocks`).

### Map objects and effects (m7.2, agent J)

Images (offsets in the object; ObjectClass's part ends at +0x98) and the
Load functions' fix-ups. Pointers are swizzle IDs.

| Class (size) | Load / Save | Fields |
|---|---|---|
| TerrainClass (0xC8) | 0x006E4570 / 0x006E4700 | +0x98 stage, +0x9C timer (start, unused, left), +0xA8 rate, +0xAC step, +0xB0 type, +0xB4/+0xB5 bytes (+0xB5 falling frame), +0xC0/+0xC4 screen point. Load takes the object out of the unique ID table (0x00ABFF58) and puts it back with the saved ID; swizzles +0xB0 |
| AnimClass (0x1A8) | 0x00422C30 / 0x00422D50 | +0x98 stage, +0x9C/+0xA4 timer start/left, +0xA8 rate, +0xAC step, +0xB0 type, +0xB4 owner object, +0xB8 (-1), +0xBC palette (Load: from the ColorScheme list 0x00AB6EFC by the index +0xC0, which Save fills), +0xE4 brightness, +0xE8 ZAdjust, +0xEC YSortAdjust, +0x159, +0x15C bullet, +0x164 loop delay, +0x168 double, +0x170 draw flags, +0x175 iterations, +0x178, +0x17B..+0x17D flags, +0x180/+0x194 sound controllers. Swizzles +0xB0, +0xB4, +0x15C |
| BulletClass (0x148) | 0x004637B0 / 0x004638F0 | +0x98 type, +0x9C owner, +0xA0 inaccurate, +0xA4 BulletData (after YRpp: timers +0xA4/+0xB0, location +0xBC, distance +0xC8), +0xCC bright, +0xD0 velocity (3 doubles), +0xE8..+0xF0 course lock, +0xF4 target, +0xF8 speed, +0xFC colour, +0x110 warhead, +0x114/+0x115 anim frame/rate, +0x118 weapon, +0x11C source, +0x128 target coord, +0x134 last cell, +0x138 damage multiplier, +0x13C anim, +0x140 explode flag, +0x144 range. Swizzles +0x98, +0x9C, +0xF4, +0x110, +0x118, +0x13C; with +0x13C set the bullet rejoins the list 0x00AC0BF8 |
| ParticleClass (0x128) | 0x0060A5E0 / 0x0060A650 | +0x98 type, +0x9C colour (3 bytes), +0xA0 index, +0xA8 double, +0xB0 drift, +0xBC velocity (floats), +0xD4 speed, +0xD8 target, +0xE4 start, +0xF0 step, +0xFC direction, +0x108 position (floats), +0x114 system, +0x118/+0x11A counts, +0x11C/+0x11E/+0x11F state bytes, +0x120 (Save sets it to 1 after writing; unread), +0x121 done. Swizzles +0x98, +0x114 |
| ParticleSystemClass (0xE8) | 0x0060CD30 / 0x0060CEA0 | +0x98 type, +0x9C offset, +0xA8 particle vector (data +0xAC, count +0xB8, growth +0xBC), +0xC0 target coord, +0xCC owner, +0xD0 target, +0xD4 spawn frames (float), +0xD8 lifetime, +0xDC spark frames, +0xE0 spotlight radius, +0xE4. Swizzles +0x98, +0xCC, +0xD0; extras: the particle pointers |
| LightSourceClass (0x4C) | 0x00537BA0 / 0x00537BF0 | +0x24 intensity, +0x28 tint (3 ints), +0x34 detail level, +0x38 location, +0x44 visibility, +0x48 active. No pointers |
| ParasiteClass (0x58) | 0x00606540 / 0x00606640 | +0x24 owner, +0x28 victim, +0x2C and +0x38 timers, +0x44 grapple anim, +0x48 state, +0x4C frame, +0x50 delay, +0x54. Swizzles +0x24, +0x28, +0x44; with +0x44 set it rejoins 0x00AC0BF8 |

Map +0x1158 (the vector saved after the cells): CellStructs (X, Y as
little-endian shorts) of the cells that got a tag; the exe adds a cell
each time CellClass::ReplaceTag tags it (every entry twice in ALL01T and
SOV01T: 360 and 316 entries). The globals block's first u32 (GasSystem
0x00A40D20) is the gas particle system (the one ParticleSystemClass of
each sample save).

### Info streams and SummaryInformation (SaveGame 0x006554A0)

Plain streams: "Version" (i32 1), "Internal Version" (i32 0x288CC),
"GameType" (i32 Session.Type), "Campaign" (i32 Scen +0x224C, -1 in a
skirmish), "Scenario Number" (i32 Scen +0x834), "Scenario Description",
"Player Name", "Player Name2", "Player House" (PlayerPtr->Type's UI
name), "Executable Name" ("SUN.EXE"; UTF-16 strings with their
terminating zero), "Start Time", "Play Time", "Last Save Time"
(FILETIME; all three the save's time).

"\005SummaryInformation": byte order 0xFFFE, version 0, system version
0x00020206, zero CLSID, one section (FMTID F29F85E0-4FF9-1068-AB91-
08002B27B3D9) at 0x30; 14 properties in this order: 1 code page (VT_I2
1200), 0x66 game type, 0x64 scenario number (VT_I4), 4 author (empty),
0xA and 0xC times (VT_FILETIME), 9 version, 2 description, 3 player
house, 0x10 internal version, 0xD time, 0x12 executable, 8 last author
(empty), 0x65 campaign. VT_LPWSTR: u32 character count with the zero,
the UTF-16 characters, padded to 4 bytes. A port save's set equals a
Windows save's except for the times.

The port (retro68/RA2/Persist.h, Saveload.cpp) maps each class's image
field by field (PersistImage, explicit byte order) and re-creates the
types from the INI files, matching the save's types by ID. Blocks of
state the port does not keep are written zeroed or empty with the same
lengths (so save_walk.py parses port saves) and skipped on load; records
of classes it does not persist yet are skipped by their CLSID, Size_Of
and the extras above.

## Yuri's Revenge (gamemd.exe 1.001, m9.4)

Same container, streams and record format; "Internal Version" is
0x2B898 (the load dialog 0x00559C20 lists only these). The CLSIDs are
game.exe's; new classes AirstrikeClass (0x60 bytes, no extras), DiskLaserClass
(0x40, no extras) and SlaveManagerClass (0x64). Image sizes: `python3 -I
tools/save_classes.py --yr` (41 classes grew); locomotors Jumpjet 0x98,
Rocket 0x60, the others as above. `tools/save_walk.py` recognizes the
version (or `--yr`) and walks the YR order.

Put_All 0x0067D300 (differences to the table above):

| # | Block | Content |
|---|---|---|
| 1 | Scenario (0x00689310) | 0x3740-byte image, 3 × vec 4 |
| 3 | Rules (0x00674730) | 0x18C0-byte image, 28 inline and 78 helper lists (vec 4), then 16 × 3 bytes (0x006614F0); image +0xDC sizes the veinhole array |
| 5 | Map (MouseClass 0x005BE6D0) | as RA2; u32 Scen +0x1258 (theater); the 0x556C-byte image with img[+0x6C] × 4 bytes and 13 × img[+0x4C] × 2 bytes; vec 16 (+0x60/+0x54); the cells; vec 4 (+0x116C); vec 4 (+0xE4) |
| 7 | Globals (0x0067F7E0) | as RA2, the ion storm (0x00539890) with 4 more ints (50 bytes), the crate tables raw 0x4C + 0x4C + 0x98 + 0x13 + 0x400 + 4 |
| 10 | Inline vectors | the 21 of RA2, then TActions [B0E65C] and TEvents [B0F1A4] |
| 11 | Helpers | RA2's list without TActions/TEvents (21 vectors) |
| 12 | Super timers [0x00A83D54] | vec 4, then vec 4 [0x008B41E4] (new) |
| 14 | Veinholes (0x0074ED60) | map image +0xF8/+0xF4, monster image 0x108, Rules +0xDC × 8 |
| 15 | Radar events (0x006607D0) | as RA2 |
| 16 | Managers | objects each: CaptureManagers [89E0F0], DiskLasers [8A0208], Parasites [AC4910], Temporals [B0EC60], Airstrikes [889FB8], SpawnManagers [B0B880], SlaveManagers [B0B5F0] |
| 17-21 | Aircraft tracker (0x00413850), kamikaze (0x0054E750), bomb list (0x004391C0), bombs, RadSites | as RA2 |
| 22 | Session (0x0069B560) | only in a skirmish (GameType 5): u32 0x12C, then 0x12C bytes |
| 23-25 | Static sounds (0x00751620), Vox (0x007533B0), theme (0x00721010) | as RA2 |

Class extras that differ:

| Class | Extras |
|---|---|
| TechnoTypes | 20 × vec 4 (two more after DieSound: +0x4F4, +0x510) |
| InfantryType | then 3 × vec 4 and 0x5E8 raw bytes |
| House (0x00504080) | 0x78 raw (BaseClass, +0x5700), vec 16, vec 4, vec 4; 12 counters, each u32 total then vec 4 (CounterClass 0x0049FB70); vec 4 (+0x258), vec 4 (+0x3C), vec 8 (+0x5608), vec 8 (+0x5620); 11 × vec 4 (+0x54..+0x144), vec 8 (+0x170: pointer and two shorts); u32 flag and object (+0x57E0) |
| WarheadType (0x0075E2C0) | 3 × vec 4 (+0x108, +0x190, +0x1AC) |
| WeaponType (0x00772EB0) | 3 × vec 4 (+0xF8, +0xC0, +0xDC) |
| CaptureManager (0x004728E0 / 0x00472720) | u32 count, per node the original house (node +4) and the victim (node +0) |
| SlaveManager (0x006B1300 / 0x006B1170) | u32 count, per node 0x14 bytes: slave (swizzled), state, timer |

The port keeps game.exe's offsets in its Persist functions; under
RA2_YURI each image goes through the class's table in
retro68/RA2/PersistYR.cpp ({game.exe offset, size, gamemd.exe offset});
fields only gamemd.exe has are written through `PersistImage::Raw()`.
YR_SKIRMISH.SAV (gamemd.exe under Proton, a 60-second XMP29U2
skirmish): 7,799,301 bytes of state, 10,294 objects, every byte
consumed.
