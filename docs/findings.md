# Findings

Facts about the original, with where they come from. Strings and code read
from the binaries are analysis data; nothing here is copied game content
beyond short identifiers.

## Install tree and binaries (2026-11-27)

`game_files/Command and Conquer Red Alert II/` holds Red Alert 2 and
Yuri's Revenge in German (`LiesMich.txt`, `Alarmstufe Rot 2.pdf`, German
`00000407.*` WOL files), 1.9 GB. It is a repacked tree (EA's "First
Decade" launchers from 2005, an uninstaller, a UDP LAN wrapper, internet
shortcuts in `Support/`), not an unmodified retail or EA app install. The
port's reference is a legally owned copy (retail CDs patched to 1.006/1.001,
or EA's "The Ultimate Collection"); the hashes below are those of this
tree and must be compared against such a copy in Phase 0.

| File | Linked | Version resource | Role |
|---|---|---|---|
| `game.exe` | 2001-06-06, MSVC 6 | 1.08 ("Main executable for Red Alert 2") | the game, patch 1.006 (to be confirmed in-game); SHA-256 `48c34df90fbce54916291700a39d1bbefd0b4042f0715c6a5d27d0e7596eb0bd` |
| `gamemd.exe` | 2001-10-31, MSVC 6 | 1.11 ("Main executable for Yuri's Revenge") | Yuri's Revenge 1.001; SHA-256 `7b8a068535d6af06845edf95ae829b113d00c02909330e16f197426cd7db94b6` |
| `Ra2.exe`, `YURI.exe` | 2005-10, MSVC 7.1 | — | "First Decade" launchers (`Ra2.lcf`: `RUN = . game.exe`); `ORIGINAL FILES/Ra2.exe` is identical. The port starts the game directly. |
| `RA2MD.exe` | 2001-08-23 | — | YR autorun/launcher (packed section `Px777`) |
| `BINKW32.DLL` | 2000-07-11 | — | RAD Bink; replaced at its API |
| `Blowfish.dll` + `Blowfish.tlb` | 1999-07-12 | — | Westwood COM server (ATL); role to be checked (WOL or MIX keys) |
| `wsock32.dll` | 2008-05-24 | — | third-party "TS/RA2 LAN patch" (IPX over UDP, `wsock32.txt`); not original |
| `drvmgt.dll`, `secdrv.sys` | 2001 | — | SafeDisc runtime; `game.exe` has no SafeDisc sections |
| `sip_core.dll`, `PATCHW32.DLL`, `Cbnacw32.dll`, `Register.exe` | 1997–2000 | — | Westwood patch/registration tools; not needed |
| `GDFBinary_*.dll` | 2012/2013 | — | Windows Game Explorer resources; not needed |

Ghidra 12.2 auto-analysis (2026-11-27, `tools/ghidra_headless.sh import`,
76 s + 83 s): `game.exe` 8,076 functions / 2,388,085 bytes of `.text`
0x3985cd (3,769,805 bytes); `gamemd.exe` 8,582 functions / 2,590,404 bytes
of 4,060,045. Of the 6,351 addresses `game.exe`'s 1,196 vtables point to,
4,501 were not functions after auto-analysis (`gamemd.exe`: 4,751 of 6,692):
they are created from the vtables (`tools/vtable_targets.py` +
`re/scripts/CreateFunctions.java`, then re-analysis). After that pass:
**`game.exe` 12,597 functions / 3,008,094 bytes (80 % of `.text`)**,
`gamemd.exe` 13,364 / 3,263,874 (80 %). The rest is jump tables, data in
`.text`, padding and functions reached only through function pointers
(next pass: pointer scan of `.data`/`.rdata`). Function ID recognises only
32 library functions: the statically linked MSVC 6 CRT is not identified
yet (Phase 0).

Save games: `ALL01T.sav` starts with `D0 CF 11 E0 A1 B1 1A E1`, an OLE
compound file (structured storage), as the `StgCreateDocfile` import
suggests.

REA (2026-11-27): the PE inspectors work (`inspect_pe_imports`,
`inspect_pe_resources`); the deep providers do not: REA accepts only
Ghidra 12.1.x (installed: 12.2), Hopper and IDA are not installed.

## Source layout (assert strings)

73 paths `D:\Ra2\<File>.cpp` in `game.exe`, 74 `D:\ra2mdpost\<File>.cpp`
in `gamemd.exe` (the Yuri's Revenge branch of the same tree). Files named:
AbsType, Beacon, CampScor, CD, Connect, Conquer, coopcamp, Display,
Dropship, Egos, Event, GameDlg, GDlgSupp, GOptions, House, Infantry, Ini,
Init, Ion, LdPrgMgr, LoadDlg, MainLoop, MainOpt, MapGen, MapSel, ModemGst,
ModemHst, MPCoop, MPLayer, MPObserver, MPScore, MPSiege, MPSiegeTeam,
MSChoice, Multiplayer, NetDlg, netdlg2, netshare, NullDlg, NullMgr,
Options, ownrdraw, PhoneEd, PlanMgr, Power, Queue, Radar, Restate,
Scenario, Score, SendFile, SerialEd, Session, Sidebar, Skirmish, Startup,
stlscore, Super, Tactical, TAction, Techno, ToolTip, UICmnds, Unit,
WDTGameOptions (+ `wdtgameoptions.h`), WDTProps, WDTSel, WDTTerr,
WOLPersonaInformation, wonline, WorldDom, wwmous. (`WDT*`/`WorldDom`:
the "World Domination Tour" online mode; `wdt.mix`.)

## Classes (MSVC RTTI)

`tools/pe_inventory.py classes` → `re/symbols/classes.csv`: 1,229 type
descriptors in `game.exe` (1,196 with a vtable), 1,309 in `gamemd.exe`.
The hierarchy is Westwood's C&C one (`AbstractClass`, `AbstractTypeClass`,
`ObjectClass`, `TechnoClass`, `FootClass`, `UnitClass`, `InfantryClass`,
`AircraftClass`, `BuildingClass`, `HouseClass`, `CellClass`,
`DisplayClass::TacticalClass`, `GScreenClass`, ...). Notable groups:

- **Rendering:** `DSurface`/`BSurface`, `Blitter`, ~150 blitter
  templates (`BlitTrans`, `BlitTransLucent25/50/75`, `BlitTransDarken`,
  `RLEBlitTrans*`, with `ZRead`/`ZReadWrite`/`Alpha`/`Warp` variants in 8-
  and 16-bit instantiations), `ConvertClass`, `AlphaShapeClass`,
  `VoxelAnimClass`, `BitFont`, `MSFont`.
- **Streams/compression:** `Straw`/`Pipe` pairs for `LCW`, `LZO`, `PK`,
  `Blow` (Blowfish), `Base64`, `Buffer`, `File`, `Cache`, `Random`;
  `MixFileClass`, `CCFileClass`, `CDFileClass`, `BufferIOFileClass`,
  `INIClass`, `CCINIClass`.
- **COM:** `ILocomotion` with `TClassFactory<...LocomotionClass>` for
  Drive, Hover, Tunnel, Walk, DropPod, Fly, Teleport, Mech, Ship, Jumpjet,
  Rocket; `IPersistStream`, `IStream`, `CStreamClass`, ATL objects for
  the WOL event sinks (`WOL::IChatEvent`, ...), `IConnectionPoint`.
- **Video/UI:** `BinkMovieHandle`, `VQMovieHandle`, `MSBinkAnim`,
  `MSShapeAnim`, `GadgetClass`/`ControlClass`/`EditClass`/`GaugeClass`,
  `CCToolTip`, `GraphicMenu*`.
- **Network:** `IPXManagerClass`, `IPXConnClass`, `UDPInterfaceClass`,
  `CommBufferClass`, `ConnManClass`, `MultiplayerGameMode` initializers
  (FreeForAll, Cooperative, Siege, ManBattle, UnholyAlliance).

## Import surface of game.exe (what Platform/ must provide)

`re/symbols/imports.txt` (names only). CRT is statically linked (no
MSVCRT import: `HeapAlloc`, TLS, console, locale functions come from the
CRT inside the exe).

- KERNEL32 (160): files and find, `CreateFileMapping`-less
  `MapViewOfFileEx`/`UnmapViewOfFile`, threads (`CreateThread`,
  `SetThreadPriority`, critical sections, events, mutexes,
  `WaitForMultipleObjects`), `QueryPerformanceCounter`, serial port
  (`SetCommState`, `ClearCommError`, ...), `GetDriveTypeA`/
  `GetVolumeInformationA`/`GetLogicalDriveStringsA` (CD search),
  `GlobalMemoryStatus`, `GetDiskFreeSpaceA`, `CreateProcessA`,
  `LoadLibraryA`/`GetProcAddress`, resources (`FindResourceA`, ...).
- USER32 (96): window, message loop, **dialogs** (`CreateDialogParamA`,
  `CreateDialogIndirectParamA`, `DialogBoxParamA`,
  `DialogBoxIndirectParamA`, `SendDlgItemMessageA`, `IsDialogMessageA`,
  `GetNextDlgTabItem`, `CheckDlgButton`, ...), cursor, capture, timers,
  `GetAsyncKeyState`/`GetKeyState`/`ToAscii`/`MapVirtualKeyA`/
  `GetKeyNameTextA`, `RegisterHotKey`, `WinHelpA`.
- GDI32 (22): fonts and text (`CreateFontIndirectA`, `TextOutA`,
  `GetTextMetricsA`), `CreateDIBSection`, DC state, `ModifyWorldTransform`.
- ADVAPI32 (9): registry read/write/enumerate.
- ole32 (15): `CoCreateInstance`, `CoRegisterClassObject`,
  `CoRevokeClassObject`, `OleInitialize`, `StgCreateDocfile`,
  `StgOpenStorage`, `OleSaveToStream`, `OleLoadFromStream`,
  `CLSIDFromString`/`StringFromCLSID`/`StringFromGUID2`, `OleRun`.
  OLEAUT32 (11, by ordinal: `SysAllocString`-family, variants).
- WINMM (5): `timeSetEvent`/`timeKillEvent`, `timeGetTime`,
  `timeBegin/EndPeriod`.
- DDRAW: `DirectDrawCreate`; DSOUND: ordinal 1 (`DirectSoundCreate`).
- binkw32 (13): `BinkOpen`, `BinkClose`, `BinkDoFrame`, `BinkNextFrame`,
  `BinkCopyToBuffer`, `BinkWait`, `BinkGoto`, `BinkPause`,
  `BinkSetVolume`, `BinkSetSoundSystem`, `BinkOpenDirectSound`,
  `BinkDDSurfaceType`, `BinkGetError`.
- WSOCK32 (19, by ordinal), COMCTL32 (7, `ImageList_*Drag*`), IMM32 (5),
  VERSION (3), SHELL32 `FindExecutableA`.

## Resources (REA `inspect_pe_resources`)

`game.exe`: 97 `DIALOG` templates (type 5), 5 icons in 4 icon groups,
1 cursor, 1 menu, the version block; language 1033 (the German text comes from the CSF string table, not from the
resources). The front end is built from these dialog templates with
owner-drawn controls (`ownrdraw.cpp`): the platform needs a Win32 dialog
manager subset (docs/plan.md).

## Data

MIX headers (first 8 bytes): `ra2.mix`, `language.mix`, `movies01/02.mix`,
`ra2md.mix`, the `.mmx` maps: flags `0x00030000` (encrypted index +
SHA-1 checksum, the TS/RA2 MIX format); `multi.mix`, `maps01.mix`:
`0x00020000` (encrypted); `theme.mix`: old unflagged header (16 files).
Sizes: docs/requirements.md ("Disk").

`ra2.ini`: `[Video] ScreenWidth=640 ScreenHeight=480`, `[Intro] Play=no`,
audio volumes, skirmish/LAN slot settings, `[Options] GameSpeed=1`.
`ALL01T.sav` (723 KB): a save game in the install folder (OLE compound
file, see above). 80 multiplayer taunt WAVs in `Taunts/`.
