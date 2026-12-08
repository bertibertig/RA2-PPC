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

Second pass (2026-11-27): `re/scripts/ScanPointers.java` creates
functions at `.text` addresses stored in `.rdata`/`.data` (callbacks,
tables: 4,440 created for game.exe), `ApplyRtti.java` labels the 1,196
vtables and names 6,351 virtual functions `<Class>::vfN`. **game.exe:
17,128 functions, 3,278,514 bytes (87 % of `.text`).** gamemd.exe: 17,034
functions, but its covered bytes *fell* from 3.26 MB to 2.87 MB in this
pass: `ListNoReturn.java` showed `operator new` (`0x007C8E17`, 1,277
callers) and two other heavily called functions marked non-returning, so
Ghidra had cut 3,199 callers short after the call. `FixNoReturn.java`
cleared the flags and repaired 6,030 call sites: **gamemd.exe 17,388
functions, 3,042,407 bytes (75 %)**. In game.exe the same script repaired
`NearByLocation` (`0x005502E0`, 51 callers). The pointer pass can also
create a few functions from constants that happen to look like code
addresses; a function without callers or vtable slot is a candidate for
that.

REA (2026-11-27): the PE inspectors work (`inspect_pe_imports`,
`inspect_pe_resources`). REA 6.10.1 accepts Ghidra 12.2 (6.5.0 accepted only
12.1.x). Cross-check of the function entries against REA's own Ghidra
analysis (default analyzers, no vtable or pointer pass; procedure lists in
the git-ignored `re/ghidra/rea/`):

- game.exe: REA 8,076 functions, all but 2 also in our database. The 2
  (`0x004939A0`, `0x00493AD0`, 279 and 429 bytes) were missing in ours, with
  two fragments without callers inside their bodies (`0x004939EA`,
  `0x00493C76`). Fixed: `RemoveFunctions.java re/symbols/game.exe.remove`,
  `CreateFunctions.java re/symbols/game.exe.entries`. REA's list is a
  subset of ours otherwise; our 9,050 extra functions are the vtable and
  pointer targets.
- gamemd.exe: REA 8,582 functions, 647 of them missing in ours (all but
  3 in uncovered gaps, consistent with the no-return damage). Created from
  `re/symbols/gamemd.exe.entries`: gamemd.exe now 18,038 functions,
  3,180,185 bytes (78 % of `.text`, was 75 %); the gamemd↔game match rose
  from 8,552 to 8,830 and the YRpp names in game.exe from 830 to 865.
  (Those gamemd numbers were partly hollow: see the no-return note below.)

pcrecomp catalog (2026-11-27, owner's OK): `disasm32.py` of
sp00nznet/pcrecomp (MIT, commit 7c07a0b) with its RTTI seeds on our
game.exe: 29,000 entries (18,802 function starts, 10,198 aliases = second
entries into a function), 92.1 % of the code range; output in the
git-ignored `re/ghidra/pcrecomp/`. Against our 17,126: 16,313 shared;
pcrecomp-only starts 811 in our gaps and 1,692 inside our functions; 813
of ours unknown to pcrecomp. Taken over only where MSVC's layout confirms
it (16-byte aligned, padding before, the previous instruction a `ret`/`jmp`
by real instruction boundaries): 483 in gaps and 121 inside our functions
(two functions merged into one), all in `re/symbols/game.exe.entries`. The
other ~1,900 differences stay open (docs/todo.md).

**Ghidra re-marks functions non-returning on every re-analysis.** Each
`analyzeChanges` (CreateFunctions, FixNoReturn) runs the "Non-Returning
Functions - Discovered" analyzer again, which flagged `operator new`,
`delete` and `NearByLocation` (game.exe) and `operator new`/`delete`
(`0x007C8E17`, `0x007C8B3D`, gamemd.exe) again and cut ~3,000 callers
short each time; the re-analysis also dropped 222 (game.exe) and 227
(gamemd.exe) vtable functions. Fixed in the scripts: both switch that
analyzer off before `analyzeChanges`, and FixNoReturn clears the flags a
second time after it. After `FixNoReturn`, the vtable targets again and
`ApplyRtti`/`ApplyNames`: **game.exe 17,707 functions, 3,394,811 bytes
(90 % of `.text`); gamemd.exe 17,460 functions, 3,334,134 bytes (82 %)**;
gamemd↔game match 9,443. Check `ListNoReturn.java` after every script that
analyses (only `__exit` and `_CxxThrowException` may stay).

## Start (WinMain, launcher)

- Entry `0x00785AA0` (MSVC 6 `mainCRTStartup`) → `WinMain` `0x0068E280`
  (`Startup.CPP`).
- `game.exe` creates the mutex `48BC11BD-C4D7-466b-8A31-C6ABBAD47B3E`
  (call at `0x0049190E`) and exits silently unless it already existed,
  i.e. unless a launcher (`Ra2.exe`) holds it. Found with a Wine relay
  trace; the port's `WinMain` skips this check (the Mac app is its own
  launcher).
- Before that it scans drives `a:`–`z:` with `GetDriveTypeA` (the CD
  search of `CD.CPP`); the repack needs no disc.
- `WinMain` loads a list of DLLs and calls their `DllRegisterServer`,
  `blowfish.dll` among them: the Blowfish COM server registers itself at
  every start. The game's own MIX decryption uses the in-exe `BlowStraw`
  classes; the COM server is for the Westwood Online components (to be
  confirmed when WOL is stubbed in Phase 1).
- The front end renders at the game resolution of `ra2.ini`: 640x480 and
  800x600 were seen in the reference (2026-11-27), so the minimum display
  is 640x480.

## Windows reference (ra2ref)

`tools/ra2ref.sh` (2026-11-27): GE-Proton11-11, private Xvfb `:80`,
PulseAudio null sink `ra2ref_null`. Reached: German main menu ("Version
1.006"), single player menu, skirmish setup and a running skirmish with
sound in the null sink (5 s recording: mean −30 dB, max −19 dB). Script:
`tests/autotest/ref-skirmish.txt`.

## Module map (tools/module_map.py, 2026-11-27)

Every game.exe function has a source file in `re/symbols/functions.csv`,
with the evidence in `notes`:

| Evidence | Functions | Bytes |
|---|---|---|
| `path` (assert string) | 438 | 316,306 |
| `rtti:ra1` (class → file from EA's RA1 source) | 1,611 | 466,071 |
| `rtti:guess` (class name → file) | 976 | 110,249 |
| `calls` (all callers in one file) | 816 | 316,055 |
| `order` (between two functions of one file) | 3,434 | 752,721 |
| `near` (nearest neighbour, weak) | 9,236 | 1,230,763 |
| `crt` (library tail from the import thunks at `0x00781B66`) | 615 | 87,381 |

271 source files (17,126 functions). The `near` assignments are only a starting point: they
are confirmed or corrected when a file is reconstructed.

Names (6,931 functions): RTTI slot names `<Class>::vfN`, 865 names carried from YRpp through the
gamemd.exe match (`tools/yrpp_names.py`, facts only), and the functions
identified by hand (`WinMain`, `LCW_Uncompress` `0x00534B50`, `LCW_Comp`
`0x00534D40`, `CRC32_Update` `0x00494190`). `re/scripts/ApplyNames.java`
writes them into the Ghidra database. `functions.csv` is the source of
truth: rows with a name are never overwritten by the tools.

## gamemd.exe → game.exe (tools/match_functions.py)

8,830 of game.exe's 17,126 functions matched to Yuri's Revenge (3,602
identical after normalisation, 4,307 same RTTI slot and similar size, 921
through the call graph; 1.49 MB of code; after the REA fix of gamemd.exe,
2026-11-27). Result in
`re/symbols/match_gamemd_game.csv`.

## redalert2-recomp (reference, 2026-11-27)

sp00nznet/redalert2-recomp (MIT for its own host, tools and docs; the
lifted C is a derivative of the exe and not covered; checkout in
`RA2_REFS_DIR`, commit c973ad7) is a static recompilation of game.exe 1.006
and gamemd.exe 1.001 to C (pcrecomp toolchain), running Westwood's code on
Windows, Linux and macOS. Facts from its docs (docs/RECON.md, bringup.md,
host.md, testing.md), used as a reference only:

- **Same build as ours.** Its Steam/EA game.exe and gamemd.exe have the
  same PE timestamps (2001-06-06, 2001-10-31), entry points and section
  addresses as the repack; only `.rsrc` and the signature differ. Its
  addresses apply to our files unchanged.
- Function count of its catalog (`disasm32` with RTTI seeds and padding
  fixes): game.exe **23,192**, gamemd.exe 22,682 (89 % of the code range).
  Ours: 17,126 and 18,038. Target for the coverage item in docs/todo.md.
- Catalog pitfalls it hit, which apply to Ghidra too: entries 2 bytes
  into `nop` padding before a 16-byte-aligned function (66 in gamemd.exe),
  and MASM `align 16` fillers ending in `mov edi, edi` before the
  **hand-written assembly voxel rasterizers** (called through a table; in
  gamemd.exe at `0x007DF9C0`). The voxel inner loops are assembly, so the
  port rewrites them (Phase 4), there is no C++ original behind them.
- game.exe: launcher check `0x004918F0` and launcher notify `0x00491930`
  (our mutex call `0x0049190E` lies in the first), debug printf
  `0x004068F0` (a bare `ret` in retail), game frame counter `0x00A40D2C`,
  options object `0x00A40B18` (width/height at +0x20), sidebar code
  `0x0067B000`–`0x00683000`.
- Locomotors are COM objects (`TClassFactory<T>`, created by CLSID through
  `CoCreateInstance`); WinMain registers the class objects with
  `CoRegisterClassObject` (78 in gamemd.exe). `Blowfish.dll` is served
  through `CoCreateInstance`.
- The game asks for exclusive fullscreen and draws by blitting into the
  primary surface (16-bit RGB565); a blit into the primary is a frame.
- Red Alert 2's skirmish screen starts at the fastest game speed, which
  has no frame cap; scripted tests must lower it one notch. With nobody
  playing, the AI wins a skirmish in about 4.5 minutes on the original.

## x86 oracle (tools/x86oracle, 2026-11-27)

Unicorn harness from Siedler 4 PPC, loading game.exe. Verified:
`LCW_Uncompress` (300 constructed streams and 100 round trips through the
game's own `LCW_Comp`, identical) and `CRC32_Update` (110 buffers equal to
zlib's crc32). All three are `__fastcall` with one stack argument (`ret
4`). Quirks the reconstruction must keep: the LCW 0xFE fill stores two
words at a time (up to 4 bytes past the run), and `LCW_Comp` mis-encodes
inputs of 0–1 bytes. Details: `tools/x86oracle/README.md`.

## Floating point (tools/float_scan.py)

3,423 functions with x87 code (26,351 instructions). The heaviest files are
simulation code: Techno (2,629 instructions), MapGen, Building, Bullet,
the locomotors (Mech, Rocket, Walk, Drive, Fly, Hover, Ship, Jumpjet),
House, Unit, Aircraft, Team, Foot, Infantry. Unlike Siedler 4, Red Alert 2's
lockstep simulation computes with floats, so x87 precision (64-bit
mantissa, the control word the game sets) and evaluation order must be
reproduced in these files; PPC doubles differ. Phase 5 decides between
exact double emulation of the x87 results and careful use of `fmadd`-free
double code, measured by the per-frame CRC against the reference.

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

Formats are documented in `re/formats/` (index: `re/formats/README.md`),
verified on the install with `tools/ra2_mix.py` (MIX reader: encrypted
index, SHA-1, nested archives; all 110 archives of the install consistent,
96 SHA-1 digests correct) and `tools/cfb_list.py` (save games). Highlights:

- `ra2.mix`: 20 nested archives (cache, conquer, generic, isogen, the
  theaters, load, local, neutral, sidebars) + `key.ini`; `local.mix` holds
  the INIs (rules.ini: 1,191 sections), 116 voxels with HVA, PCX, SHP, PAL.
- `language.mix`: `audio.mix` (audio.bag/idx + 459 WAVs), `ra2.csf`
  (version 3, 4,479 strings, language 2 = German), `cameo.mix`, 2 Bink.
- Sound: `audio.idx` 1,153 entries, all 22,050 Hz; theme and speech WAVs are
  IMA ADPCM. Bink: 85 videos, all 15 fps, 640x480 or 140x110 (cameo/
  sidebar animations).
- Maps: IsoMapPack5 LZO1X, overlay LCW (114 maps decoded).
- Save games: OLE compound file, 15 streams; `CONTENTS` is LZO1X blocks
  with 32-bit size headers (RA1's `LZOPipe` used 16-bit).
- HFS names: the only names over 31 characters are the install folder
  itself ("Command and Conquer Red Alert II", 32) and one manual PDF; the
  Mac bundle uses its own folder name. Every name the game writes is short.

MIX headers (first 8 bytes): `ra2.mix`, `language.mix`, `movies01/02.mix`,
`ra2md.mix`, the `.mmx` maps: flags `0x00030000` (encrypted index +
SHA-1 checksum, the TS/RA2 MIX format); `multi.mix`, `maps01.mix`:
`0x00020000` (encrypted); `theme.mix`: old unflagged header (16 files).
Sizes: docs/requirements.md ("Disk").

`ra2.ini`: `[Video] ScreenWidth=640 ScreenHeight=480`, `[Intro] Play=no`,
audio volumes, skirmish/LAN slot settings, `[Options] GameSpeed=1`.
`ALL01T.sav` (723 KB): a save game in the install folder (OLE compound
file, see above). 80 multiplayer taunt WAVs in `Taunts/`.

## WWLib reconstruction (Phase 1)

`retro68/WWLib/` reconstructs the file, MIX, Straw/Pipe, INI, LCW, CRC,
SHA-1, Blowfish and RSA parts of the Westwood library in game.exe
(functions.csv rows "reconstructed", WWLib/...). Differences to RA1/EA
found on the way: INI lookups are case-sensitive and keep duplicates
(re/formats/ini.md); `Put_String` moves keys to the end; the loader drops
a last line without newline; `Get_Double` parses single precision;
`RawFileClass::Is_Available(true)` reports a file whose forced open
failed as available; `Open` no longer retries; `CDFileClass::
Refresh_Search_Drives` appends to `RawPath` instead of replacing it (an
RA2 bug, kept); `CCINIClass::Load` has a withdigest flag and returns 2 for
a bad digest; the Blowfish of the MIX index comes from the COM
Blowfish.dll. Checked by `tests/wwlib/run.sh` (host): language.mix,
ra2.mix and ra2.mix::local.mix index lists and 25 sample files (sizes and
SHA-1, on disk and with LOCAL.MIX cached) equal `tools/ra2_mix.py`;
rules.ini loads with 1,165 sections; LCW (incl. the fill overrun of up to
4 bytes and LCW_Comp on 0/1-byte input), CRC32, CRCEngine, the index
qsort, strtrim and Read_Line equal the original x86 code in the oracle.


## Start-up order (game.exe 1.006, Phase 1, 2026-11-28)

- WinMain 0x0068E280: launcher check (0x004918F0), mutexes, working
  directory = program directory, Parse_Command_Line 0x00515110, RA2.INI
  `[Video]` (VideoBackBuffer, AllowModeToggle, ScreenWidth/Height) and
  `[Network]`, OLE and ~70 CoRegisterClassObject calls, then "Init
  Encryption Keys": a RAMFileClass over a `[PublicKey]` INI text in the
  exe, `INIClass::Get_PKey(true)` copied into FastKey 0x00839010 (0x81
  dwords); LANGUAGE.MIX; StringTable (RA2.CSF) 0x006F8E30, whose failure
  is the "Red Alert 2" MessageBox; then Main_Game 0x00481BF0.
- Init_Game 0x005116A0 returns 0 when ready, -1 on failure. Order:
  Scenario and Rules objects, Init_Bootstrap_Mixfiles 0x00515C90
  (EXPAND99..00 via RawFileClass, RA2.MIX, CACHE.MIX cached, LOCAL.MIX),
  palettes, shell art, the audio (Audio_Init 0x00406AD0), Init_Expansion_Mixfiles 0x00515AF0
  (ECACHE*.MIX cached, ELOCAL*.MIX; attribute mask 0x116 skips hidden,
  system, directories and temporary files), mouse, CD-ROM, Init_Secondary_Mixfiles
  0x00515E70 (CONQUER, CAMEO, MAPS%02d and MOVIES%02d with the CD index
  0x0046E4C0 + 1, MULTI, THEME optional; a build-server branch reads
  `u:\mixfiles\`), Init_Campaigns, settings, anim system, TacticalMap,
  SOUND/EVA/THEME.INI, Init_Bulk_Data 0x00516900, Init_Rules 0x005129C0
  (RULE*.INI next to the exe, RULES.INI, ART.INI, Rules->Process
  0x00647E60, LANGRULE.INI, AI.INI), intro movies.
- CONQUER.MIX, CAMEO.MIX and LOCAL.MIX live inside RA2.MIX; the repack
  install has ecache44.mix beside the main archives (mounted and cached at
  start).

## Title screen and rendering core (Phase 2, m2.1, 2026-11-28)

- Video start in WinMain after the string table: Create_Main_Window
  0x00737BD0 (class "Red Alert 2", WS_POPUP|WS_VISIBLE, topmost and screen
  size when full screen), Prep_Direct_Draw 0x00495970
  (SetCooperativeLevel(MainWindow, 0x11 full screen / 8 windowed)),
  Set_Video_Mode 0x00495C90 (falls back to 640x480), DSurface::
  Create_Primary 0x004AA660, a message pump 0x005B5EE0 until GameInFocus
  0x00A40D28, Primary Fill(0), Allocate_Surfaces 0x00519500 (hidden =
  ScreenRect 0x00839640, composite/tile = width − 168, sidebar 168 wide),
  DoBlit, WWMouse 0x00771A20, Main_Game.
- The window procedure 0x007375A0 ignores WM_ACTIVATEAPP for any window
  but MainWindow 0x00B263D8; the platform therefore activates on the first
  ShowWindow, after CreateWindowEx has returned.
- Surface vtable (RA2 = YR layout): 0x04/0x08/0x0C Copy_From, 0x10/0x14
  Fill_Rect, 0x18 Fill, 0x1C translucent fill, 0x24/0x28 pixel, 0x2C/0x30
  line, 0x54/0x58 rect, 0x5C Lock, 0x60 Unlock, 0x64 Can_Lock, 0x68
  Can_Blit, 0x6C Is_Locked, 0x70 bytes per pixel, 0x74 pitch, 0x78
  Get_Rect, 0x7C width, 0x80 height, 0x84 Is_Direct_Draw. Globals:
  Primary 0x00839950, Hidden 0x00839954, Alternate 0x00839958, Temp
  0x0083995C (= Hidden), Composite 0x00839964, Tile 0x00839944, Sidebar
  0x00839948.
- Title 0x00516560 (called by Init_Game right after the bootstrap archives
  and `BitText::Instance = new BitText` (GAME.FNT), after palettes
  0x005EAC10, shell art 0x006F1B60 and Audio_Init 0x00406AD0 (earlier
  taken for the colour schemes; it is the audio start-up)): GLS.PAL
  (6-bit, <<2) into `new ConvertClass(pal, 0x00837E10, Primary, 1, 0)`;
  GLSS.SHP at 640 wide, else GLSL.SHP (800x600), centred in the client
  rect, drawn into Hidden with flags 0, brightness 1000; then TXT_COPYRIGHT
  at (w − width − 50, h − 60), GUI:WWBrand one line height + 3 below, both
  right-aligned by hand, GUI:LoadingEx at 10,10, all
  Fancy_Text_Print(…, 0xFFFF, 0, 0x16); DoBlit(mouse, Hidden); the title
  stays until AudioGetTime + 5000 ms (0x00A41668).
- One font for everything: GAME.FNT (re/formats/fnt.md), BitFont::Instance
  0x0084E9E8; the TPF_ point size, shadow and colour bits do nothing in
  RA2; 0x100 centre, 0x200 right, 0x400 black box, 0x8000 translucent box.
- ConvertClass 0x00483650 (0x188 bytes) builds 16-bit shade tables
  0x004ABA00 and a blitter table (50 plain, 39 RLE) chosen by the shape
  flags (Convert.h); CC_Draw_Shape 0x0049EEA0 reads SHP frames field by
  field, RLE when bit 1 of the frame's compression byte is set.
- Host result at 800x600: every pixel within 1/255 of the ra2ref title
  (the difference is the 16-to-24-bit expansion of the screenshots).

## Mouse cursor (m2.3)

- Two pointers. In the game, WWMouseClass (wwmous.cpp 0x007717E0..
  0x00773710, vtable 0x007AFBEC, 0x98 bytes, instance WWMouse 0x00839C68)
  draws MOUSE.SHP itself while the mouse is captured. In the shell's menus
  the mouse is not captured, and Windows shows the main window's class
  cursor. Create_Main_Window 0x00737BD0 loads that cursor with
  LoadCursorA(instance, 104): game.exe's RT_GROUP_CURSOR 104 is a 32x32
  monochrome arrow (black outline, white fill, hot spot 1,0). Under
  Proton, XFixes on the ra2ref display returns exactly that image
  (0 pixels differ).
  - ra2ref timeline: the X default pointer until about 12 s, the arrow at
    12–17 s, hidden during the title and loading (17–32 s), the arrow
    again in the main menu.
  - Capture_Mouse is called only from in-game code: 0x00481850,
    0x005FF5D0, Queue, Session, WinModem 0x00736E70 and Focus_Restore
    0x00737400.
- Vtable order, offset and address:
  - 0x00 dtor 0x00771BC0 (deleting 0x00773710)
  - 0x04 Set_Cursor(hotspot, shape, frame) 0x00771CF0
  - 0x08 Is_Hidden 0x00773690
  - 0x0C Hide 0x00772CA0
  - 0x10 Show 0x00772AC0
  - 0x14 Release 0x00772FA0
  - 0x18 Capture 0x00772DD0
  - 0x1C Is_Captured 0x007736A0
  - 0x20/0x24 Conditional_Hide/Show 0x007730E0/0x007730F0
  - 0x28 Get_Mouse_State 0x00771CE0 (the hide count)
  - 0x2C..0x38 Get_Mouse_X/Y/XY and Set_Mouse_XY 0x007736B0..0x007736F0
  - 0x3C Draw_Mouse(surface, sidebar) 0x00772410
  - 0x40 Erase_Mouse 0x00772620
  - 0x44 Convert_Coordinate 0x00773100
- Non-virtual members:
  - constructor 0x00771A20(surface, hwnd)
  - Calc_Confining_Rect 0x00771C50
  - Validate_Buffers 0x00771F50
  - Get_Cursor_Rect 0x00772170
  - Save/Restore_Background 0x00772250/0x00772390
  - Draw_Image 0x00772740
  - Process_Mouse 0x00773400
  - the lock 0x00773630
- Fields (all inferred names):
  - +0x04 shape, +0x08 frame, +0x0C hide count (starts at −1), +0x10
    captured
  - +0x14 drawn position, +0x1C last position, +0x24 primary surface,
    +0x28 HWND
  - +0x2C client rect on the screen, +0x3C hot spot (starts at the client
    centre)
  - +0x44/+0x48 screen save buffer and rect, +0x58/+0x5C and +0x6C/+0x70
    the Draw_Mouse save buffers (sidebar false/true)
  - +0x80 an unused rect, +0x90 = −1, +0x94 = 0
- Show and Hide drive the Windows cursor: when the count reaches 0 while
  the mouse is not captured, Show runs `while (ShowCursor(TRUE) < 0)`.
  When the mouse is captured, they save and draw the shape, or restore
  what it covered.
- Draw_Image draws through 0x0049F3A0 (port: Blit_With_Convert,
  Shape.cpp) with MouseDrawer 0x008323C8. MouseDrawer is
  `new ConvertClass(MOUSEPAL.PAL <<2, 0x00837E10, Primary, 1, false)`;
  Init_Game builds it after the title.
  - 0x0049F3A0 is fastcall (ECX surface, EDX convert). It stores the remap
    at convert+0x17C and, without a blitter, takes the plain one: flag
    0x10 with a remap, else 0, which is BlitTransXlat.
- "Init Mouse" in Init_Game:
  - MOUSE.SHP goes to 0x00ABD488 (allocated flag 0x00ABD48C), then Hide
    and Set_Cursor({0,0}, MOUSE.SHP, 0).
  - Then MouseClass::Set_Default_Mouse 0x0059F060 on the map 0x008324E0
    → 0x0059F250. MouseClass's own MOUSE.SHP pointer 0x00A70F64 is loaded
    only by One_Time 0x0059F4F0, from Init_Bulk_Data 0x00516950, so here
    it is NULL and is ignored.
  - MouseControl table 0x007E2AF8, 0x18 bytes per entry {start, count,
    rate, small, xhot, yhot}; hot spot code 12345 = centre, 54321 = right
    or bottom edge; entry 0 (MOUSE_NORMAL) = {0, 1, 0, 1, 0, 0}.
- WinMain:
  - The thread start 0x007717E0 runs right after LANGUAGE.MIX.
  - After Allocate_Surfaces, DoBlit and the logic/anim surfaces:
    `WWMouse = new WWMouseClass(Primary, MainWindow)`, then Hide.
  - At the end: Hide, 0x00691320 (Release, delete) and 0x006909E0
    (stop the thread).
- DoBlit: with mouse set, it calls Draw_Mouse(surface, 0) before the
  primary blit, then Sleep(50) (import 0x0079A1E4) and Erase_Mouse. WM_PAINT
  passes WWMouse->Is_Captured().
- Window procedure:
  - WM_MOVE: Calc_Confining_Rect when windowed.
  - WM_ACTIVATEAPP, focus lost: "Focus_Loss()", then 0x00B263E8 =
    Is_Captured() and Release.
  - Focus gained: Focus_Restore 0x00737400 captures again when the mouse
    was captured before and 0x00A40D13 is clear.
- The pointer comes back in the main menu through
  OwnerDraw::DrawCampaignMenuTransition 0x005E5150 (loop 0x005E5EC2..
  0x005E5EE9): `while (WWMouse->Get_Mouse_State() != 0) Show_Mouse();`.
- Port deviation, the mouse thread. The exe runs Process_Mouse every 16 ms
  on a THREAD_PRIORITY_TIME_CRITICAL thread, under mutex 0x00B2AF60 with
  instance 0x00B2AF5C. The port has no preemptive threads, so the thread
  body runs from the message pump instead (RA2SetBackgroundTask, at least
  every 16 ms on PeekMessage/GetMessage), and there is no mutex. During
  long stretches without messages the captured cursor stands still.
- Port, the Windows pointer: Platform/cursor.c (taken over from Siedler 4)
  draws the class cursor into each picture it presents and puts the
  pixels back afterwards. The images come from the user's game.exe through
  tools/make_cursors.py into RA2Cursors.dat ("R2CU").
- Host result at 800x600, main-menu background, pointer at 300,200: the
  composite equals resource 104 / the XFixes image drawn over the
  background (32x32 square, 0 differing pixels).

### Shell borders above 800x600 (m2.5, 2026-11-28)

- 0x006F34D0 (inferred name Fill_Shell_Borders, __fastcall: ECX surface,
  EDX window rect) does nothing below VideoWidth (0x008523E0) 1024. From
  1024 on it makes eight Fill_Rect(area, window, 0) calls (surface vtable
  0x10) with offx/offy = MainScreenRect (0x00AC11C0) X/Y, R = SideTopRect
  (0x00AC11C4) X + Width, B = LowerScreenRect (0x00AC11D0) Y + Height:
  (0,0,offx,offy), (offx,0,800,offy), (R,0,offx,offy), (R,offy,offx,600),
  (R,B,offx,600), (offx,B,800,offy), (0,B,offx,offy), (0,offy,offx,600).
  The heights 600 and widths 800 overshoot; the surface clips them.
- ra2ref at 1024x768: the shell at (112, 84), x 112–911, y 84–683, black
  elsewhere; the port matches on host and PowerBook (docs/milestones/m2.5).

## Movies in the front end (m2.4 analysis, 2026-11-28)

### BINKW32.DLL imports (IAT, all `__stdcall`)

| IAT | Function | Use in game.exe |
|---|---|---|
| 0x0079A584 | `BinkSetSoundSystem@8` | `(BinkOpenDirectSound, IDirectSound*)` before every open, only when the audio object 0x00831438 exists; the DirectSound object is 0x008315AC (0x0040A6C0) |
| 0x0079A588 | `BinkOpenDirectSound@4` | never called, only passed as the function pointer above |
| 0x0079A58C | `BinkGetError@0` | the string for `"Bink Error: %s\n"` (debug log 0x004068F0) |
| 0x0079A590 | `BinkOpen@8` | `(name, 0)` for a loose file; `(HANDLE, 0x800000 BINKFILEHANDLE)` for a MIX entry |
| 0x0079A594 | `BinkSetVolume@8` | `(bink, (int)(Options.VoiceVolume × 32768.0))`; re-sent whenever the float 0x00A40B48 changes (copy in 0x0084E9A8) |
| 0x0079A598 | `BinkClose@4` | |
| 0x0079A59C | `BinkDDSurfaceType@4` | `(IDirectDrawSurface* of the Primary, DSurface+0x1C)`, result kept as the copy flags |
| 0x0079A5A0 | `BinkGoto@12` | `(bink, frame, 1)` (1 = BINKGOTOQUICK in the SDK); loop restart with frame 1 |
| 0x0079A5A4 | `BinkPause@8` | `(bink, 1/0)` on focus loss/gain and from the menu control |
| 0x0079A5A8 | `BinkNextFrame@4` | after each copy |
| 0x0079A5AC | `BinkCopyToBuffer@28` | `(bink, locked bits, surface pitch (vt 0x74), surface height (vt 0x80), x, y, surftype [| 0x80000000 BINKCOPYALL])` |
| 0x0079A5B0 | `BinkDoFrame@4` | |
| 0x0079A5B4 | `BinkWait@4` | non-zero = not yet time for the next frame |

BINK fields read directly: +0x00 Width, +0x04 Height, +0x08 Frames,
+0x0C FrameNum (current, 1-based; finished when Frames <= FrameNum),
+0x14 FrameRate, +0x18 FrameRateDiv. Nothing else. Import thunks
0x00781C3E..0x00781C86 are unused; every call goes through the IAT.
COPYALL is set for redraws (0x00430820, resume 0x004309B0) and on frames
that changed a subtitle.

### The Bink player (game.exe 0x0042FE50..0x00430D1F, 0x30 bytes, no RTTI; inferred name BinkMovie)

Fields: +0x00 bool no-escape, +0x04 HBINK, +0x08 Bink surface type,
+0x0C target Surface*, +0x10..+0x1C clipped rect {x, y, w, h} on the
target, +0x20 subtitle object, +0x24 subtitle ticks per frame
(60 / (FrameRate/FrameRateDiv) = 4 at 15 fps), +0x28 Win32 HANDLE
(−1 = none), +0x2C bool playing (not paused), +0x2D bool frame due.

- 0x0042FE70 ctor(name): target NULL; 0x0042FEA0 ctor(name, surface).
  Both call Open. 0x0042FEE0 / 0x00430230 Close (subtitles, BinkClose,
  CloseHandle). 0x0042FE50 zeroes the static rect 0x0084E9B0.
- 0x0042FF30 Open(name): close, `BinkSetSoundSystem`, then
  `RawFileClass(name).Is_Available()` → `BinkOpen(name, 0)` (loose file);
  else `MixFileClass::Offset` 0x00595AA0 (name → MixFileClass*, offset)
  → `CreateFileA(mix->Filename (+0x0C), GENERIC_READ, FILE_SHARE_READ |
  FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN |
  FILE_ATTRIBUTE_NORMAL)`, `SetFilePointer(h, offset, NULL, FILE_BEGIN)`,
  `BinkOpen(h, 0x800000)`. Failure: log, return false. Then volume, the
  subtitle ticks, subtitles 0x0069B190 (searches `subtitle.txt` for the
  movie's base name; the German data has no subtitle.txt), target choice
  when none was given: subtitles present → Hidden, else Primary; position
  centred: Primary → in the main window's client rect
  ((client w − Width)/2, (client h − Height)/2), Hidden → in its size.
  The rect is clipped against the target's Get_Rect. Surface type =
  `BinkDDSurfaceType(Primary+0x1C)`.
- 0x00430280 Set_Position(x, y): recompute the clipped rect.
  0x004303A0 Goto(frame). 0x004303C0 ms per frame (1000 / fps).
  0x004303E0 subtitle helper (0x0069B4F0). 0x00430400 Pause(bool).
  0x00430420 Is_Finished. 0x00430BA0 current time in 1/60 s
  (FrameNum × +0x24). 0x00430BB0 Check_Focus (pause/resume only).
- 0x00430430 Play (blocking): log on no HBINK; WWKeyboard Clear 0x005329F0;
  +0x2C = 1, +0x2D = 0; while FrameNum < Frames: ++0x00A52298; if a
  message is waiting (0x00522ED0, the game's PeekMessage wrapper,
  PM_NOREMOVE) take it (0x00522E90; WM_QUIT ends) and Translate/Dispatch;
  else: Sleep(33) while paused; target == Primary → Draw_Frame(Primary,
  x + client left, y + client top) (GetClientRect + ClientToScreen); else
  if Draw_Frame(target, x, y) drew, `Primary->Copy_From(rect + client
  origin, target, rect, false, true)`. Then keyboard Check 0x005322D0;
  unless +0x00, a key from Get 0x00532320 equal to 0x081B (Escape) ends
  the movie. Keyboard Clear at the end.
- 0x00430600 Draw_Frame(surface, x, y) → bool drew: volume changes →
  BinkSetVolume; GameInFocus 0x00A40D28 clear → BinkPause(1) once (log
  "Pause bink movie"); regained → BinkPause(0), full redraw 0x004309B0.
  If +0x2D is clear and BinkWait says wait → return false. Otherwise
  loop: BinkDoFrame; +0x2D = 0; subtitles changed this frame (0x0069B420)
  → clear subtitle area 0x00430AF0 and COPYALL; Lock(0,0) → BinkCopyToBuffer
  → Unlock; draw subtitle 0x00430A30; BinkNextFrame; repeat while BinkWait
  returns 0 (late frames are decoded and copied, not skipped); return true.
- 0x004307E0 Pre_Wait: BinkWait == 0 → +0x2D = 1. 0x00430800
  Advance = Draw_Frame(+0x0C, +0x10, +0x14). 0x00430820 Redraw (current
  frame, COPYALL; client origin added for the Primary). 0x004309B0
  Copy_Frame(surface, x, y, bool all).

### Movie handles (MPCoop.cpp area)

- MovieHandle vtable 0x007A6654; BinkMovieHandle 0x007A6684 (0x14 bytes:
  +0 vtable, +4 bool, +8 width, +0x0C height, +0x10 BinkMovie*);
  VQMovieHandle 0x007A6624 (0x18 bytes, VQA player).
- BinkMovieHandle slots: 0x00 dtor 0x005A1F80 (non-deleting 0x005A1B70);
  0x04 Advance 0x005A1AF0 → 0x00430800; 0x08 Pre_Wait 0x005A1B00 →
  0x004307E0; 0x0C Pause 0x005A1AB0 → 0x00430400; 0x10 Play 0x005A1AC0
  (0x00A710B0 = this, 0x00430430, 0x00A710B0 = 0); 0x14 Is_Finished
  0x005A1AE0; 0x18 Set_Position 0x005A1B10; 0x1C Goto 0x005A1B40; 0x20
  subtitles 0x005A1B30; 0x24 ms per frame 0x005A1B50; 0x28 Redraw
  0x005A1B60 → 0x00430820.
- Resolve_Movie_Name 0x005A1BB0 (__fastcall name, out buffer): cut the
  extension, 0x005DA3F0, append ".BIK"; if CCFileClass can't find it,
  ".VQA"; false if neither exists.
- Create_Movie_Handle 0x005A1D30 (YRpp `OwnerDraw::InitMovieHandle`,
  __fastcall name, surface; stack rect): ".bik" → `new BinkMovie(name,
  surface)` (0x0042FEA0) wrapped in a BinkMovieHandle with Width/Height
  from the BINK; else a VQMovieHandle.
- Game::IsMoviePlaying 0x005A1ED0 (0x00A710AC or 0x00A710B0 set),
  Game::BlitMovie 0x005A1EF0 (slot 0x28 of 0x00A710B0): the main window's
  WM_PAINT (0x00737711) redraws a playing movie instead of DoBlit.
- Play_Movie 0x005A02D0 (__fastcall name, EDX theme (VQA path only);
  stack clear_after, stretch (VQA only, needs StretchMovies 0x00A40B40
  and AllowStretchBlits 0x00852FD6), clear_before, no_escape; ret 0x10).
  Nothing in a multiplayer session (0x00A3D298 != 0). Bink path: keyboard
  Clear; WWMouse Hide; clear_before → Hidden Fill(0) + DoBlit; BinkMovie
  on the stack (0x0042FE70: target chosen and centred by Open); +0 =
  no_escape; first time (0x00A7101C): suspend the EVA speech stream
  0x00716980 (VoxClass; not the score), hold and pause all streams
  0x00408120/0x00408190, fade the faders
  0x00831468/0x00831460 to 0x2000; 0x00406DE0; DirectSound primary
  buffer to 44100 Hz 16-bit stereo 0x0040A6E0; Play; format back
  0x0040A770; 0x00406E00; resume (unhold 0x00408150, resume 0x00408210,
  stream volumes to 0x4000 0x004082F0, faders 0x4000, speech 0x007169F0); clear_after → Hidden Fill(0) + DoBlit;
  keyboard Clear; WWMouse Show; Map RedrawSidebar(2); close. No scaling
  for Bink. 0x005A02B0 = Play_Movie with no_escape = 1; 0x005A07F0 plays
  entry N of the movie list 0x00A71054 (count 0x00A71060).
- MSBinkAnim (vtable 0x007A6DDC, ctor 0x005AD8E0) wraps the same player
  for the INI-driven menu animations (0x004DE380) and WDTSel.cpp
  (0x00729510); not used by the start-up or the main menu.

### Start-up (Init_Game 0x005116A0, end)

- Init_Game busy-waits (no message pump, no Sleep) at 0x0051263C until
  Audio_Get_Time 0x004092D0 (64-bit) >= the title end 0x00A41668/
  0x00A4166C (title shown + 5000 ms).
- Flags 0x00A40920: bit 2 "first-time intro". Set by an obfuscated
  command-line switch (hash 0xD95C68A2 from 0x005D8390, in
  Parse_Command_Line 0x00515272); else, when a CD index is known
  (0x0046E4C0(0x3C) > −1), bit 2 = RA2.INI `[Intro] Play` (default
  true). Bit 3 set when the registry DWORD `HKLM\SOFTWARE\Westwood\WOLAPI\
  Options` (0x004FF200) has bits 0, 1 and 2 all set (missing key = clear).
  With bit 2 set, RA2.INI gets `[Intro] Play=no` (only when a CD index is
  known) before the movies.
- Movies (EDX = −1, no theme):
  - bit 2 and bit 3: "Playing first time intro sequence." →
    Play_Movie("WESTLOGO", 1, 1, 1, escape allowed) then
    Play_Movie("A00_F00E", 0, 1, 1, escape allowed).
  - bit 2 only: both with no_escape (0x005A02B0): WESTLOGO (1, 1, 1),
    A00_F00E (0, 1, 1).
  - otherwise: "Playing startup movie." → Play_Movie("WESTLOGO", 1, 1, 1,
    escape allowed).
  - Then Draw_Shell_Background(Hidden, blit) 0x005159B0 and the rest of
    Init_Game.
- No "-NOLOGO": the Westwood logo always plays (if WESTLOGO.BIK/.VQA is
  found and the session is not multiplayer).
- Select_Game 0x005135F0: "Videos" plays list entries (0x005A07F0 at
  0x00513AC6) or EMPRTRLR.BIK (0x00513AE4); the movie dialog 0x129
  (0x005EAB60) plays the chosen name (0x00513B3B).

### Main-menu TV (Ra2ts_l / Ra2ts_s)

- The main menu 0x00516F00 (dialog 0xE2, procedure 0x005171D0) and
  0x005115F0 (from 0x005EABAC) take control 1818 (0x71A) of the dialog,
  `SetWindowPos(ctrl, 0, shell x, shell y, −1, −1, 0x0D)` (x = (W − 800)/2
  when W > 800 else 0; y = (H − 600)/2 when H > 600 else 0; W/H =
  0x008523E0/0x008523E4), `SendMessage(ctrl, 0x4E3, 1, 0)` (loop on),
  `SendMessage(ctrl, 0x4E4, 0, ScreenWidth == 640 ? "Ra2ts_s" : "Ra2ts_l")`.
- Owner-draw Static procedure 0x005F2B50 (installed by 0x005ED598; record
  +0x58 movie handle, +0x5C loop flag, +0x60 aux):
  - 0x4E4 (lParam name) / 0x4DF (wParam index into 0x00A71054): delete the
    old handle, KillTimer(ctrl, 0x65), GetDisplayRect 0x00735690 →
    Create_Movie_Handle(name, Alternate 0x00839958, NULL); then
    Set_Position(rect.x, rect.y), MoveWindow(ctrl, x, y, Width, Height,
    FALSE), SetTimer(ctrl, 0x65, 34 ms).
  - WM_TIMER 0x65: Advance (Draw_Frame into Alternate at the control's
    position) → if a frame was drawn, InvalidateRect(ctrl, NULL, FALSE);
    if finished: loop → Goto(1) ("Looping movie") else delete and
    KillTimer.
  - 0x4E0/0x4E1 Pause(1/0), 0x4E2 stop, 0x4E3 loop flag = wParam, 0x4F0
    Redraw (the menu dialog's WM_PAINT 0x00517345 sends it).
  - WM_PAINT with a movie: only ValidateRect.
- To the screen: every owner-drawn control is subclassed with the common
  procedure 0x005EE460 (SetWindowLongA GWL_WNDPROC at 0x005ED6D9; the
  class procedure is called from it). On WM_PAINT while GameInFocus it
  takes GetUpdateRect, counts the nesting 0x00A76400, runs the class
  procedure, and when the outermost paint ends copies the update rect
  from Alternate to Primary (0x005EFEE2/0x005F003A). Out of focus the
  paint is validated and queued (0x00602040). So the movie frame goes
  Bink → Alternate → (WM_PAINT) → Primary.
- MNSCRNL.SHP 632x568 / MNSCRNS.SHP 472x448 (ra2.mix::neutral.mix) are
  drawn by the shell background under the control; the movies (632x570,
  472x450) cover them completely once the first frame is in. The shape
  is what shows before that or when the movie is missing.
- The top-right warning screen is SDWRNTMP.SHP with the SHP animation
  SDWRNANM.SHP, not Bink. The 140x110 Bink files are the in-game radar/
  sidebar movies (0x005A0920/0x005A09E0 from TAction, Scenario and
  SidebarClass), not the front end.

### Files

| File | Archive | Size | Frames | Size px | Audio |
|---|---|---|---|---|---|
| WESTLOGO.BIK | movies01.mix, movies02.mix | 1,490,588 | 129 (8.6 s) | 640x480 | 44100 Hz stereo 16-bit |
| A00_F00E.BIK | movies01.mix, movies02.mix | 59,543,252 | 3,580 (238.7 s) | 640x480 | 44100 Hz stereo 16-bit |
| EMPRTRLR.BIK | movies01.mix, movies02.mix | 10,404,940 | 664 (44.3 s) | 640x480 | 44100 Hz stereo 16-bit |
| RA2TS_L.BIK | language.mix | 7,184,840 | 431 (28.7 s) | 632x570 | none |
| RA2TS_S.BIK | language.mix | 7,185,012 | 431 | 472x450 | none |

All revision `i`, 15/1 fps, video flags 0. Loose files in the install
folder take precedence (RawFileClass check); there are none.

### Reference (ra2ref 800x600, `[Intro] Play=no`)

Title about 5 s, then the logo starts at once, 640x480 centred at
(80, 60) on black, and ends black; the menu appears about 8.5 s after the
logo started. In the menu, shots 1.5 s apart differ in the TV picture
(changes inside x 49..590, y 33..392: the animated upper part of the
picture) and in the warning screen top right (SDWRNANM).

### In the port (m2.4)

- Decoder: FFmpeg 4.4's Bink video decoder decodes all 991 pictures of
  WESTLOGO/RA2TS_L/RA2TS_S byte-identically to FFmpeg
  (`tests/bink/run.sh`); the audio flags 0xE000 of WESTLOGO are 16-bit
  stereo RDFT (0x1000 would be DCT), the port's RDFT audio decoder is at
  108 dB SNR against FFmpeg.
- Colours: RAD's YUV to RGB conversion on Windows is BT.601 limited range
  ((Y−16)·1.164, V·1.596, U·−0.391/V·−0.813, U·2.018), nearest chroma;
  the port's table conversion gives 86–94 % of the pixels equal in RGB555
  and the rest one 5-bit step off (TV frame 254, logo frames 19–78 against
  the ra2ref shots). The exact rounding of RAD's converter is not known.
- Placement: the TV movie covers MNSCRNL at the shell origin (0, 0) at
  800x600 (frame match against ra2ref, mean error 2/255 at 0,0); the logo
  at (80, 60).
- PowerBook G3 333 MHz (debug build, -O3 decoder): 640x480 decode
  19.1 ms + conversion 19.3 ms per frame, 632x570 20.9 + 22.5 ms, 472x450
  15.7 + 13.5 ms; 15 fps holds with room to spare.
- The exe's Play loop ends when FrameNum reaches Frames, so the last
  frame of a blocking movie is decoded only if it was late; the TV's
  Is_Finished (Frames <= FrameNum) restarts it with Goto(1) before the
  last frame as well.

## Front-end dialogs (Phase 3 analysis, 2026-11-28)


### Templates
- 97 RT_DIALOG resources in game.exe, ALL lang 1033 (V). No language-specific
  templates; control texts are CSF labels ("GUI:SinglePlayer"), translated at
  registration via StringTable::LoadString 0x006F9EC0 (V).
- DIALOGEX, font MS Sans Serif 8, style 0x40000040 (WS_CHILD|DS_SETFONT).
- Class counts: STATIC 738, BUTTON 428, COMBOBOX 150, msctls_trackbar32 57,
  EDIT 55, LISTBOX 42, msctls_hotkey32 1, SysListView32 1, msctls_progress32 1.
- 0xE2 (226) main menu 426x295 DLU:
  1006 ExitGame, 1667 SinglePlayer, 1668 WWOnline, 1372 Options, 1400 Network,
  1670 MoviesAndCredits (BUTTON 0x5000000B = BS_OWNERDRAW), 1684 STATIC
  GUI:MainMenu (title), 1685 STATIC GUI:Blank (status/tooltip line, 0x695),
  1818 STATIC TV (0x71A), 1820 STATIC SS_BLACKFRAME ex 0x20 (0x71C warning box),
  1821 STATIC GUI:Blank (0x71D version line).
- 0x100 (256) single player: 1684 title, 1672 NewCampaign, 1673 LoadSavedGame,
  1401 Skirmish, 1670 MainMenu, 1685, 1820, 1818.
- 0x101 (257) movies/credits; 0x129 (297) movie list; 0xC6 (198) reference
  dialog 200x100 DLU for ScaleControls.

### Creation / loop
- UI::BeginDialog 0x005FF610 __fastcall(ECX=id, EDX=dlgproc, [esp+4]=param):
  GetResource 0x004954E0 (FindResource(0x00851CA8, id, RT_DIALOG)/Load/Lock),
  CreateDialogIndirectParamA(0x00B26180, tmpl, MainWindow 0x00B263D8, proc,
  &{u16 id, u32 param}) -> modeless. Stack 0x00B25BB8 {hwnd,id}[n],
  n 0x00B25DE0, top 0x00B25DD4/0x00B25DD8. 0x005B6000 adds hwnd to the
  IsDialogMessage list 0x00A71904 (count 0x00A71910). (V)
- UI::EndDialog 0x005FF6E0: WWKeyboard Clear, exit transition 0x005E5FC0,
  DestroyWindow, pop stack, SetForegroundWindow/SetFocus to new top or main. (V)
- UI::FocusOnWindow 0x005FF7C0: ShowWindow 1, SetForegroundWindow, kbd clear. (V)
- Game::CenterWindowIn 0x00737080(hwnd, parent) / UI::CenterWindow 0x00737060. (V)
- Process_Windows_Messages 0x005B5EE0: PeekMessage loop (0x00522ED0/0x00522E90
  wrappers), DispatchLauncherMessage, ToolTipManager, IsDialogMessageA over
  list, TranslateAccelerator list, hook 0x00A719A4, Translate/Dispatch. (V)
- UI::Updated 0x006000D0: Process_Windows_Messages; in front end
  (Session.Type 0x00A3D298 == 0/5 ...) Game::CallBack 0x00481FB0; else
  0x0053F460 / Game::MainLoop. (V)
- Main menu 0x00516F00: CD check, BeginDialog(0xE2, 0x005171D0, 0),
  SetWindowLong(dlg, DWL_USER=8, &result=0x12), CenterWindowIn, FocusOnWindow,
  SetFocus(main), TV setup on 0x71A, loop until result != 0x12: Updated;
  FocusChanged 0x008523DC -> Draw_Shell_Background + DoBlit; keyboard cheat
  strings (table 0x007DB500, "PENGO"...). EndDialog; returns result. (V)
- Main menu proc 0x005171D0: StandardWndProc 0x005FFB00 first (nonzero ->
  return it). WM_PAINT: SendMessage(0x71A, 0x4F0). WM_COMMAND: 0x683->1,
  0x684->2, 0x578->3, 0x686->4, 0x55C->5, 0x3EE->6. 0x497: version text into
  0x71D via 0x4B2 (Version_Name + string Init.cpp line 0x165B, "%s %s"). (V)
- Select_Game 0x005135F0 result switch (V): 1 SP -> [0x00A72C68]=0,
  0x005EAB60(0x100, 0x00513290, esi(=1, I)); 2 WOL -> Session 4; 3 LAN ->
  Session 3; 4 movies -> 0x005EAB60(0x101, 0x005133E0, ..); 5 options
  0x00542460; 6 exit -> confirm box 0x005B46B0 (3 strings) -> 7 quit.
- 0x005EAB60 generic submenu runner (V): BeginDialog(ECX id, EDX proc, 0),
  DWL_USER=&result(0), ShowWindow, SetForegroundWindow, kbd clear, if arg
  -> 0x005115F0 (TV on 0x71A), loop {Process_Windows_Messages; CallBack} until
  result != 0; EndDialog.
- SP proc 0x00513290: 0x688->8 (new campaign), 0x579->0xB (skirmish),
  0x686->0x12 (back), 0x689->9 (load), 0x68A->10; 0x497: Enable(0x689) if
  saves exist (LoadOptionsClass 0x0053C5C0). (V)

### StandardWndProc 0x005FFB00 __fastcall(hwnd, msg, wParam, lParam) (V)
- WM_INITDIALOG with lParam!=0: RegisterComboDropAndNewEditClasses 0x005EAC30;
  [0x00A763CC]=dlg; Enum(SetNeedsControlImage 0x005ECF40, 1) + self;
  Enum(ReplaceEditWithListboxProc 0x005ECB00); Enum(RegisterChildControlProc
  0x005ED180) + self; Enum(SetNeedsControlImage, 0) + self; ScaleControls
  0x00735BA0; SetDialogID 0x005EAAA0 (data+0x6C = id); if !Session[0x3080]
  0x005EA960 (dialog shapes/colors per id); UpdateTopPanel/Button/MainScreen
  AnimationFlag 0x005EA550/0x005EA390/0x005EA720, UpdateFlagD8 0x005EA810;
  Enum(0x005E8720) (child flags by dialog id); TrySetDialogLayoutBand1
  0x005E9FA0 (shell dialogs incl 0xE2: style=1, transition flag) ->
  UpdateControlPosition 0x005E9F00 ({640,480} from 0x007ADD68/0x007ADD74):
  MoveWindow(dlg,0,0,W,H), Enum(0x005E9BB0) re-centres/re-lays children; else
  Band2 0x005EA230 (popup style 2). Enum(0x005E7EB0) button art style;
  Enum(0x005E8130) static text effect; CenterWindow; SetFocus(dlg).
  lParam==0 path: PrepareDialogChildControls 0x005ECC90 + same.
  WM_INITDIALOG also ++0x00A40D34.
- WM_DESTROY: RemoveModelessDialog 0x005B6060, --0x00A40D34, SetFocus(main).
- WM_PAINT: if data+0xBC (paint suppressed) ValidateRect,return 1; else
  OwnerDraw::Paint 0x005FEE70; if data+0xBE (close transition pending):
  0x71A <- 0x4E2 (stop movie), DrawCampaignMenuTransition(dlg, 0), clear.
- WM_ERASEBKGND -> 1. WM_DRAWITEM -> OwnerDraw::DrawItem 0x005FE380 -> 1.
- WM_NCHITTEST (0x84) with a 0x695 child: tooltip text into 0x695.
- WM_CTLCOLOR* 0x132..0x138 -> GetStockObject(4).
- 0x497 -> SendMessage(dlg, 0x4A9, dlg, 1). 0x4EC -> Enum(SendTransition
  CompleteToCustomTextChildProc 0x005E86D0).

### Control registry (V)
- RegisterChildControlProc 0x005ED180 (EnumChildWindows callback, also on the
  dialog): GetClassNameA (or GWL_USERDATA[0] class override), style;
  class -> (type, class paint proc):
  ScrollBar 8 0x005F9FB0; ListBox 4 0x005F6690; ComboBox 3 0x005F4BA0;
  msctls_trackbar32 7 0x005FB270; msctls_progress32 6 0x005FAFF0;
  NewEdit 1 0x005F22A0; Edit 1 0x005F1900; Static 2 0x005F2B50;
  SysTabControl32 10 0x005F0F40; Button 0 by style low bits:
  &7==7 groupbox 0x005FC020, &0xB==0xB ownerdraw 0x005F0320,
  &3==3 auto-checkbox 0x005F3CF0, &9==9 radio 0x005F42D0, else none;
  msctls_hotkey32 9 0x005FC330; other (dialog #32770 etc) 0xB 0x005F0210.
  SetWindowLongA(GWL_WNDPROC, 0x005EE460). Tables (hash by HWND):
  0x00A73400 hwnd->class paint proc; 0x00A73688 hwnd->original wndproc;
  0x00A73640 hwnd->record (0x208 bytes: hwnd, 0x200 data, next at +0x204;
  constructed 0x006002F0, init from 0x200-byte template 0x006005C0; default
  font +0x64 = BitFont 0x0084E9E8; type +0x68). Text: WM_GETTEXT through the
  original proc -> LoadString -> 0x00600510 (data+0x28 wide). Then
  SendMessage(ctrl, 0x497). Also sets default colours (0x00A737EC... globals)
  once and RegisterHwnd 0x00522B20.
- Record data offsets (relative to record+4): +0x10 BSurface copy of the
  Alternate background under the control; +0x14/+0x18 image (0x49C/0x4AA);
  +0x20 no-paint (SetNeedsControlImage); +0x28 wide text (0x4B2 set wide,
  0x4B4 set ANSI, 0x4B3/0x4B5 get); +0x58 movie; +0x64 font; +0x68 type;
  +0x6C dialog id; +0x70 static effect (0 plain,1 typewriter,2 image,3/4 SHP
  anim); +0x74 shape; +0xB0 art style (dialog: 1 shell, 2 popup; button:
  0 PCX, 1 SDBTNANM, 2 in-game, 3 MNBTTN); +0xBC paint suppressed during
  transition (0x005E4780); +0xBD transition enabled; +0xBE close transition
  pending; +0xC1 flash phase; +0xC4 flash timer; +0xD5..+0xD8 per-dialog
  flags; +0xE8 DRAWITEMSTRUCT.itemState; +0x1E8..+0x1F4 saved DC;
  +0x1FC paint state (1 first paint, 2 painted, 3 opened with transition).

### Common subclass 0x005EE460 (V, partly I)
- WM_SETCURSOR -> 1. IME service. Message reentrancy guard (hash 0x00A73398).
- Modal-ish capture stack 0x00A73918/0x00A73920 (0x4A9 pushes, filters mouse
  /keys to windows below top).
- WM_PAINT: if !GameInFocus 0x00A40D28: ValidateRect + queue (0x00602040).
  Else nesting 0x00A76400++, GetUpdateRect -> union 0x007E8D44..0x00A76408;
  calls the class paint proc (CallWindowProc(classproc,...)); after own
  paint invalidates+UpdateWindow children (ComboDrop 0x005EAD20 last); on
  outermost end: first paint of a dialog -> 0x005E61B0 (opening transition,
  DrawCampaignMenuTransition(dlg,1)) then Primary->Blit(Alternate, window
  rect) (Lock 0x5C/Unlock 0x60, Blit vtable+8) and 0x4AF to all children;
  later paints: Blit union rect Alternate->Primary (0x005EFEE2/0x005F003A).
- Private: 0x49A,0x49C,0x49D..0x4A0,0x4A5,0x4AA,0x4B2..0x4B5,0x4CE,0x4D1,
  0x4EB. WM_MOUSEMOVE: tooltip via 0x4E8 (query label)/0x4E9 into 0x695.
  WM_SETFOCUS on ownerdraw button/listbox: SetFocus(wParam) (no focus).
  WM_NCDESTROY: free record, surfaces, GWL_USERDATA, UnregisterHwnd.
  LB_/CB_ messages pass to the original proc.

### Owner-draw button 0x005F0320 (V; state mapping I)
- Original button proc does behaviour (capture, BN_CLICKED -> WM_COMMAND,
  WM_DRAWITEM to parent -> DrawItem stores itemState in data+0xE8).
- Paint: first time copies the Alternate background into data+0x10; style
  0: restore bg, draws b%c%c_li%d.pcx / _mi / _ri (u/d, width class 'e'?
  arg 0x65, height) via PCX::GetSurface, mid tiled 0x0068CCE0; style 1:
  SDBTNANM.SHP (0x00AC10B8) with GetSmallButtonAnimConvert 0x006F34C0,
  frame 2 normal, 3 flash (+0xC1), 4 pressed; style 2: 0x00AC0FF8 with
  0x006F45F0, frames 0/2/1; style 3: MNBTTN.SHP 0x00AC10C0 with 0x006F2250,
  frame 1. CC_Draw_Shape 0x0049EEA0 into Alternate. Text: DrawWideText
  0x005FE020 (BitFont, flags 5) in colour from Rules/scheme, disabled
  (WS_DISABLED) grey via 0x005FEB60. Press sound: Rules+0x62C on the u->d
  edge (0x005F09D9). 0x4DC wParam/lParam 1: flash with SetTimer(1000).
- Static 0x005F2B50: background copy, optional fill, text DrawWideText with
  SS_CENTER 0x11 / SS_RIGHT 0x12 / left 0x10, typewriter (KillTimer when
  done, sound if +0x90 != -1), PCX image (0x4D4..), SHP anim (frame advance,
  0x4D8 notify), movie messages 0x4DF..0x4E4, 0x4EE, 0x4F0.
- Dialog default 0x005F0210: WM_CTLCOLOREDIT text colour 0x00A733E4.
- OwnerDraw::Paint 0x005FEE70 (dialog background): style 1 (shell):
  0x006F3460 shell ready -> 0x006F3650(!+0xD4) frame, 0x006F3930(shape +0x74,
  +0xE0, +0xE4) main screen, 0x006F3AC0 (+0xD5), 0x006F3A60 (+0xD6),
  0x006F3B20 (+0xD7); in-game 0x006F4620. Style 2: PUDLGBGN/A/S.SHP
  (0x00AC1218/121C/1220). Else DBAK6440.PCX centred. Then to Alternate.

### Layout
- ScaleControls 0x00735BA0 / 0x00735BC0: reference dialog 0xC6 client size
  (created once by CreateDialogParamA, cached 0x00B25DE4/0x00B25DE8) -> scale
  every control to 300x163 px per reference (0x007FD048/0x007FD04C), MoveWindow.
  ComboBox rect via CB_GETDROPPEDCONTROLRECT 0x152.
- 0x005E9BB0: per child: shell positions for column buttons (0x005E6860 list,
  0xE2: 0x683,0x684,0x578,0x55C,0x686 -> 0x005E8C50/0x005E8E20), bottom
  button (0x005E72C0, 0xE2: 0x3EE -> 0x005E8FA0/0x005E9070), status 0x695
  (0x005E91A0), 0xE2's 0x71D (0x005E9260), then MoveWindow by
  ((W-640)/2, (H-480)/2); 0x005E9410 helper.

### Transition 0x005E5150 __fastcall(ECX dlg, DL dir) (V)
- dir 1 from 0x005E61B0 (first paint, opening), dir 0 from WM_PAINT with
  +0xBE (EndDialog -> 0x005E5FC0 sets +0xBE, pumps <= 5 s) and 0x005E5F20.
- Counts visible column buttons (0x005E7D00 -> 0x00A737E4) and bottom button
  (0x005E7DD0 -> 0x00A763B4); per-button stagger list; steps = N+9 (m3.2);
  per step draws SDBTNANM frames for every slot (frame bases 5/11/1/0 vs
  10/16/6/5, step +1 / -1), SDTP (0x00AC10E8), SDMPBTN (0x00AC0FEC),
  SDWRNTMP (0x00AC10B4)/MNSCRN at layout rects 0x00AC11B4..0x00AC11CC,
  Blit Alternate->Primary (column rect, + extra rect), 0x00406EA0, Sleep(30).
  End: dir 0 -> 0x4ED; dir 1 -> sound Rules+0x670, `while
  (WWMouse->Get_Mouse_State()) Show_Mouse()` (0x00839C68 is WWMouse, not a
  queue), 0x4EC (start typewriter texts). (V, m3.2; corrects "drain mouse
  queue")
- Sounds: open Rules+0x198 (0x005E61B0), close Rules+0x194 (0x005E5FC0).

### Menu navigation (m3.2, 2026-11-28)
- Transition 0x005E5150 in detail (V, asm): N = visible column buttons
  (0x00AC102C); stagger list [1..N, 0, N+3, 0], steps N+9. Per step: map
  button SDMPBTN and top panel SDTP (or SDWRNTMP with +0xD5) with
  ShellConvert; column buttons SDBTNANM with SmallButtonAnimConvert: before
  their start frame dir?10:1, animation base dir?10:5 step dir?-1:+1,
  after dir?1:10; empty slots before dir?10:0, base dir?16:11, after
  dir?0:10; the bottom button at SideBottomRect.Y-H uses list[N-1]. Column
  rect: with the top panel WarningRect x/y/w and h = H*N+Y, else
  ButtonAnimRect x/y/w and H*N; Lock Primary and Alternate, Copy_From,
  MainScreenRect too with +0xD7, Unlock; 0x00406EA0; Sleep(30). With
  VideoWidth >= 800 (0x007ADD6C) the main-screen shapes 0x00AC10F0 /
  0x00AC110C are drawn 0x50 further.
- 0x005E61B0 (opening): only outside the game, transition enabled, art
  style 1, visible; sound Rules+0x198; remembers IsWindowEnabled, disables
  the dialog, Enum(0x005E4780, 1), transition, Enum(.., 0), restores, then
  InvalidateRect(dlg, 0, 0). 0x005E5FC0 (closing, from EndDialog): same
  test, sound Rules+0x194, disable, Enum(1), +0xBE = 1, InvalidateRect,
  pumps Process_Windows_Messages + CallBack until +0xBE clears or 5000 ms,
  Enum(0), re-enable. 0x005E5F20: with +0xBE: 0x4E2 to the TV, transition
  dir 0, clear. (V)
- 0x005E4780 sets +0xBC on the title, status 0x695, warning box, 0x468,
  0x6EC, 0x5A8, the dialog's column and bottom buttons (owner-drawn) and
  the 103/108 list controls of the dialogs that hide them. (V)
- Tool tips: WM_MOUSEMOVE in 0x005EE460 (parent has a 0x695) and
  WM_NCHITTEST in StandardWndProc (ChildWindowFromPointEx,
  CWP_SKIPINVISIBLE): r = SendMessage(ctrl, 0x4E8, 0, lParam); 0x4E9 to the
  dialog with {ctrl, r, wide text[0x100]}; empty -> again with r = -1;
  still empty -> 0x005E22B0 label -> LoadString (ownrdraw.cpp line
  0x76E); always 0x4B2 to 0x695 (empty clears). Labels 0xE2: 0x683
  STT:MainButtonSinglePlayer, 0x684 STT:MainButtonWWOnline, 0x578
  STT:MainButtonNetwork, 0x686 STT:MainButtonMovies, 0x55C
  STT:MainButtonOptions, 0x3EE STT:MainButtonExitGame; 0x100: 0x688
  STT:SingleButtonNewCampaign, 0x689 STT:SingleButtonLoadSavedGame, 0x579
  STT:SingleButtonSkirmish, 0x686 STT:SingleButtonBack. (V)
- Button press (0x005F0320 WM_LBUTTONDOWN/DBLCLK, not while +0xBC): sound
  Rules+0x180; Rules+0x62C belongs to the PCX (style 0) paint. 0x4DC
  (flash) is not on the click path (sent from 0x005C26C5.., 0x0074CA8A,
  0x0075C9C1). (V)
- Capture stack filter in 0x005EE460: a message passes if GWL_ID < 1, the
  window has no parent or its ancestor is the top; blocked are 0x200-0x209,
  0xA0-0xA9 and 0x100-0x108 except 0x104/0x105/0x106/0x112. WM_DESTROY
  removes the window from the stack. (V)
- 0x005EAB60 is __fastcall(ECX id, EDX proc, [esp+4] tv). Main_Menu
  0x00516F00 receives ECX 0xE10 from Select_Game but overwrites it at once.
  0x005E9410 also moves dialog 0x100's title 0x694 (y+7, h+1). (V)
- Neither the SP proc 0x00513290 nor StandardWndProc handles Escape or
  IDCANCEL: Escape in the single-player menu does nothing. (V; Windows
  reference agrees)
- WWMessageBox::Process 0x005B46B0 (MSChoice.cpp, __thiscall, ret 0x14:
  text, button1, button2, button3, x): dialog 0xCE (one button), 0x120 (two:
  text 0x5B0, OK 0x5AE, Cancel id 2), 0x121 (three, also 0x5AF); proc
  0x005B48C0; returns the button index (0 = first). The exit question
  (Init.CPP lines 0x96B..0x96D): GUI:ExitAreYouSure, GUI:Ok, GUI:Cancel,
  caption " " (0x007D64F4); 0 -> choice 7 and 0x005D91B0, otherwise
  Draw_Shell_Background and back to the main menu (0x12). On Windows a
  style-2 popup (~440x330, centred, soldier picture, owner-drawn
  buttons). (V)

### GDI
- Front end draws all text with BitFont (GAME.FNT) into Alternate, no GDI.
  TextOutA only in 0x0059E9D0 (debug text window, dialog 0xF8 via
  DialogBoxIndirectParamA 0x0059DB30, CreateFontIndirectA 0x0059DBE7).
- GDI touched in 0x005EE460 0x49F/0x49E (Select/BkMode/BkColor/TextColor
  save/restore) and WM_CTLCOLOR* (native edits).
- Other dialog calls: DialogBoxParamA 0x93 (0x005129C0), 0xF7 (0x004B7CF0);
  CreateDialogIndirectParamA also 0x00735700.

### Main menu 0xE2 in the port (m3.1 step B, 2026-11-28)
- Warning box 0x71C (static, effect 4): SDWRNANM.SHP (name at 0x007E8D50
  via the pointer 0x007E8D3C) with Shell2Convert 0x006F34A0 (returns
  0x00AC1190). Its frame count is also its timer interval in ms (+0x94).
  Shell getters: 0x006F3460 shell loaded, 0x006F3470 -> 0x00AC1184,
  0x006F3480 ShellConvert, 0x006F3490 -> 0x00AC118C, 0x006F34A0
  Shell2Convert, 0x006F34B0 -> 0x00AC1194, 0x006F34C0 button anim convert,
  0x006F2250 MNBTTN convert. (V)
- 0x006F3AC0 draws SDTP frame 1 at the side-top rect, 0x006F3A60 SDMPBTN
  frame 0 at the map-button rect (both ShellConvert, __fastcall surface,
  clip); 0x006F3B20 draws 0x00AC10F0 with convert 0x00AC1164. (V)
- SDBTNANM.SHP: 17 frames, 156x42. (V)
- data+0xD4 is set only by 0x005E6390 and cleared by 0x005E63F0, both
  called from 0x0074xxxx code, never for 0xE2: Paint passes "no buttons"
  (!+0xD4) = true, so empty column slots show only SDBTNBKGD, as in the
  Windows shots after the opening transition. (V)
- 0x005E9410 for 0xE2 changes only control 0x694 (y+7, h+1); the other
  0xE2 controls take the early return without a move. (V, asm)
- 0x4E4 (start movie in a static): the MoveWindow x comes from a stack slot
  whose source is unclear; the port uses the GetRectangle left/top (the
  same while the dialog sits at the origin). (I)
- Print-in-rect 0x00432490 draws maxchars-1 characters; the typewriter's
  fading characters blend toward the colour at 0x00AB6849, which
  0x0063CBA0 sets to 255,255,255 (white). (V)
- Init_Game 0x00511774..0x0051178D pumps messages until GameInFocus, then
  clears FocusChanged 0x008523DC. Select_Game (0x00513C81) and the main
  menu (0x00517149, after its loop) clear it too; while set, the menu loop
  redraws the shell background (Hidden -> Primary). Without the Init_Game
  clear the first loop iteration overdraws the freshly painted buttons. (V)
- Port result (host build, compare_screens.py): 800x600 and 1024x768 match
  the Windows references (m2.4, m2.5) 100% outside the TV picture and the
  warning-box animation; 640x480 has no reference (visual check only). (V)

## Sound in the front end (m3.3, 2026-11-28)

V = verified (disassembly, data, host dump), I = inferred.

- 0x00401000..0x0040AD00 is Westwood's audio library (driver table
  "Direct Sound Driver V2.0"), no assert path: levels/attributes,
  audio.idx/bag (AudioIDXData), device and channels, events, streams,
  WAV reader, clock, the DirectSound driver. The port's file names
  (RA2/Audio*.cpp) are inferred; functions.csv carries them. (V/I)
- Start-up (Init_Game 0x005116A0): Audio_Init 0x00406AD0 at 0x00511803
  (ECX = 0x007F4CC8, cleared by "-noaudio"; formerly mislabelled "colour
  schemes"); Init_Secondary_Mixfiles sets 0x00A40C18 = 1 (music allowed)
  unconditionally after the THEME.MIX mount and scans the themes; Options
  load 0x005D8B00 at 0x00512325 (RA2.INI through the INI 0x00839740);
  SOUND.INI 0x00714860/0x00714540; EVA.INI 0x00716590/0x007163F0;
  THEME.INI 0x006E7A70/0x006E7890/0x006E7AF0. Rules::Process looks the
  [AudioVisual] sound names up with VocClass::FindIndex 0x00714940 (V).
- Audio_Init: 22050 Hz 16-bit stereo device, exactly 16 channels or no
  audio, AUDIO.MIX (inside LANGUAGE.MIX) and audio.idx/bag, then the
  streams (thread 1000 ms), the events and the speech and taunt streams
  (3000 ms). The mixer thread (0x004094D0) runs every 0x21 ms. (V)
- DirectSound use: one looping secondary buffer per channel, 4 frames;
  frame = ((bytes/s × 3/100) × 8 + 0x3FF) & ~0x3FF (22050 mono 11264,
  stereo 21504 bytes; 44100 stereo movies use Bink's own buffer). The
  mixer refills the frames the play cursor passed and stops the buffer
  once nothing decoded is left; the next pass calls the channel's stop
  callback. Volume: table 0x007CCE48 = round(1000 · log2(i/100)), i =
  0..100 (−10000 at 0), index = volume × 25 >> 12; pan index =
  (pan × 25 >> 11) − 100; frequency = pitch × rate / 100. The port
  computes the table and checked all 101 entries. IMA ADPCM is the
  standard MS IMA (tables 0x007CCFE0/0x007CD020). (V)
- Volumes: Options [Audio] SoundVolume/VoiceVolume/ScoreVolume (defaults
  0.7/1.0/0.5, clamped to 1.0) set the faders 0x00831458/0x00831450/
  0x00831454 to ftol(v × 16384); the score also sets Theme.Volume =
  ftol(v × 255). Event volume = type volume (SOUND.INI Volume × 0.01,
  clamped, × 16384) × PlayGlobal's volume >> 14. With the bundle's
  ra2.ini (ScoreVolume 0.3) GRINDER plays at index 29 = −1786 (×0.128):
  host dump gain 0.1275, the original under Proton 0.123. (V)
- SOUND.INI [Defaults] (exe defaults: Volume 80, MinVolume 20, Priority
  NORMAL, Type SCREEN 0x20, Limit 5, Range 10) apply to each section's
  missing keys; Control/Type tokens reset the default (Type to 0x20)
  before or-ing. Token values from .data. (V)
- Front-end sounds (all VocClass::PlayGlobal, pan 0x2000, volume 1.0):
  owner-drawn button press Rules+0x180 GUIMainButtonSound = MenuClick
  (umenucl1), opening transition +0x198 GUIMoveInSound = MenuSlideIn
  (uslide1), closing +0x194 GUIMoveOutSound = MenuSlideOut (uslide2),
  transition end +0x670 ShellButtonSlideSound (empty in the German
  rules.ini: no sound). PlayGlobal only creates the event; it starts on
  the next service pass (Game::CallBack 0x00481FB0 → 0x00406EA0). (V)
- Music: Select_Game 0x005135F0 starts with Theme.Play(FindIndex("INTRO"))
  (THEME.INI [INTRO] Sound=Grinder, Repeat=yes → GRINDER.WAV from
  theme.mix, IMA stereo). Play needs music allowed, audio, not quiet,
  Volume > 0 and the CD index (0x0046E4C0) ≥ 0 (port: 0). Quit path
  0x0051431F: Theme.Stop(fade), wait while the theme and an EVA line
  play (0x00715E20), Theme.Stop. (V)
- Randomizer: the RANDOM sample choice and the theme shuffle draw from
  0x00839218 (Westwood R250, seeded by 0x00638790), not the scenario's
  RNG; the port uses a stand-in (Audio_Random_Ranged) until the
  Randomizer is reconstructed (I: non-sync, to be confirmed in-game).
- Play_Movie: 0x00716980/0x007169F0 suspend/resume the EVA speech stream
  (0x00AD095C, counter 0x00AD08C8 read by the speech AI 0x00715BA0), not
  the score. 0x00408120/0x00408150 hold/unhold the streams (held streams
  survive 0x004080C0 stop-all), 0x00408190/0x00408210 pause/resume them,
  0x004082F0 ramps their volumes to 0x4000. (V)
- Port deviations (documented in the code): the mixer and stream threads
  are cooperative background tasks (win32.h RA2AddBackgroundTask, up to
  8, run from GetMessage/PeekMessage and from Sleep, never re-entered,
  never at interrupt time); the stream ring is a plain byte ring handing
  whole IMA blocks to the channel; Platform/dsound.cpp plays a looping
  buffer as 4 segments (bufferCmd + callBackCmd each, re-queued from the
  callback), so GetCurrentPosition follows real playback without a gap
  at the wrap; on the host a software mixer writes the mix to
  RA2_HOST_AUDIO_DUMP (WAV) and nothing is played. Channel limit 24
  (16 game channels + streams + Bink). (V for the host; Mac untested)
- Host test (phase3-menu.txt, 640x480): the dump holds the Westwood logo
  movie audio (5.1..13.5 s), GRINDER from 13.53 s sample-exact (corr 1.0
  against the decoded WAV, residual < 20 RMS between the effects, so no
  gaps at the ring wraps), and the effects at the script's clicks:
  MenuClick 19.5 s, MenuSlideOut 19.85 s, MenuSlideIn 20.3 s, click +
  slide out 26.35 s and 29.4 s, slide in 26.9 s. The original under
  Proton starts GRINDER 0.3 s after the logo movie ends, as the port. (V)

### Mac OS findings from the PowerBook (2026-11-29)

- **Retro68's `open()` ignores the access mode** and always asks the File
  Manager for `fsRdWrPerm` (libretro/syscalls.c computes `permission` and
  never uses it). The File Manager grants write permission to one path of
  a file only, so the second simultaneous open of the same file fails
  with `opWrErr`. RA2 reads audio.idx and audio.bag at the same time,
  both from AUDIO.MIX inside LANGUAGE.MIX; the failed open sent
  RawFileClass::Size into Open → Size recursion that never returned (no
  WaitNextEvent, so MacDbgAgent looked frozen too). `win32_file.c` now
  opens every read-only file itself with `HOpenDF(..., fsRdPerm)` and
  wraps the refNum with `fdopen(refNum + 10)` (Retro68's fd mapping).
- **Virtual memory is on on the PowerBook** (`vm=on`, 384 MB real, 393 MB
  logical). Code that runs at interrupt time (the Sound Manager callback)
  must not page-fault, so dsound.cpp holds the application's code and
  globals (`_text`..`_etext`, `_data`..`_end` of Retro68's linker script:
  1.6 MB and 290 KB), every SoundBuffer object, SampleData and sample
  buffer, and the SndChannel records, which it now allocates itself.
- The "freezes" at 800x600 (also with `-noaudio`) were an endless loop
  in the Bink layer: Draw_Frame (0x0042FF50 path, `do … while
  (BinkWait() == 0)`) catches up while behind; at the last frame
  BinkNextFrame wrapped to 1 without restarting the clock, every frame
  of the next round was overdue, and the loop never returned (no
  WaitNextEvent, so MacDbgAgent looked dead). The 632x570 menu TV at
  800x600 falls behind at its end on the G3 now and then; 472x450 at
  640 and QEMU never do. binkw32.cpp: BinkWait answers "wait" at the
  last frame (RA2's loops test Is_Finished after Draw_Frame and Goto(1)
  or end the movie), and a wrap restarts the clock.
- QEMU (also VM on) plays the Sound Manager ring at about a quarter of
  the real rate; it is no reference for audio timing.
- Long PowerBook autotests: the shell yields the CPU every 600 ticks
  (`yield_ticks`), and with the G3 busy at 800x600 macdbg's freeze
  detection (10 failed polls in a row) can fire in a run that passes;
  use `--set yield_ticks=120` for long scripts. Loads yield by
  themselves since 2026-11-29 ("Load time on the G3 (Phase 4)").

### Owner-drawn controls (m3.4, 2026-11-28)
- RegisterChildControlProc 0x005ED180 picks the control proc by class
  name and style: Button &7 == 7 group box 0x005FC020, &0xB == 0xB
  owner-draw button 0x005F0320, &3 == 3 check box 0x005F3CF0; ScrollBar
  0x005F9FB0, ListBox 0x005F6690, ComboBox 0x005F4BA0, msctls_trackbar32
  0x005FB270, NewEdit 0x005F22A0. Radio buttons, progress bars, Edit,
  tab and hotkey controls are not owner drawn by this path in the port
  yet (logged). (V)
- ReplaceEditWithListboxProc 0x005ECB00 replaces every Edit of a dialog
  template by a ListBox window whose class override is "NewEdit" (data
  Type 1); the NewEdit class (0x005EAD00, DefWindowProc) and ComboDropWin
  (0x005EAD20, CS_HREDRAW|CS_VREDRAW) are registered once by 0x005EAC30. (V)
- List and combo items: records {Next, User, Text (wide), IsWide} in a
  list at data+0x34; the native control holds an ANSI copy with the
  record as its item data. Combo colours at +0x110 (0x33 entries, -1
  none, 0x498). (V)
- The open combo list is a real ComboDropWin child of the dialog (not a
  subclass). It holds the capture (a 20 ms timer renews it), adds a
  scroll bar when the items do not fit, sounds Rules+0x1A0 on a click and
  posts CBN_SELCHANGE; it copies itself to the primary 1 px larger for
  its frame and is painted after the dialog's other children. (V)
- Trackbar 0x005FB270: W = client.right - value box - 13, thumb x =
  1 + W * pos / range; state at +0xE8..+0x108, sound Rules+0x62C,
  WM_HSCROLL TB_THUMBTRACK to the parent. The port's thumb sits 1 px left
  of the reference; the cause is open. (V formula, I offset)
- Frames: Draw_Frame 0x005FDB20 draws outside the rect (left x-1, right
  x+w at thickness 1). Measured on ra2ref: combo and list frames use the
  area rect directly; the group box text is indented 10, its line gap is
  1 px before and 2 px after the text, the right and bottom lines sit at
  area.right/area.bottom. (V measurement)
- Set_Child_Margin 0x005E8720, second half: only for the popup ids
  (PopupDialogs, 0x10D ... 0x126) every control gets +0xB0 = 2 and +0xC8
  = 0xC0 when its class is "Edit" or "NewEdit", "ListBox" with Type 1,
  or "ComboBox" with (style & 3) != 3; everything else 0. Options 0xD5 and
  network 0xD7 are not popups, so +0xC8 is 0 there; the darker combo and
  edit backgrounds in the 0xD7 reference (ratio about 0.87) come from
  somewhere else (open). (V)
- Preload_Dialog_Background 0x005FC8A0 loads 132 dialog PCX through
  PCX::ForceLoadFile 0x0068C600 (mode 2, no remap; dlgsysi/dlgsysa mode 1
  after bar_ur.pcx). Missing in the repack: sb_psh_u/d, sb_rel_u/d,
  bst_*, ccd_i, cud_i (10 files). (V)
- PCX: Read_PCX_File 0x0060D110 (128-byte header, RLE through a 0x800
  buffer, 3-plane 24-bit to 16-bit, 256-colour palette at the end);
  PCX::GetSurface 0x0068CA40 looks names up case-insensitively in 64
  buckets; 0x0068CCE0 tiles a PCX into a rect. (V)
- Port result (host, compare_screens.py against ra2ref 640x480): options
  0xD5 97.96 %, network 0xD7 97.38 %; the rest is the labels the stand-in
  procedure does not fill, the TV, the 0xD7 background dimming and the
  1 px trackbar thumb. (V)

### Options and network procedures (m3.4, 2026-11-29)
- OptionsClass 0x00A40B18, 0xAC bytes: +0x00 GameSpeed, +0x04
  Difficulty, +0x08 ScrollMethod, +0x0C ScrollRate, +0x10 AutoScroll,
  +0x14 DetailLevel, +0x18..+0x1B SidebarOnRight, SidebarCameoText,
  UnitActionLines, ShowHidden (bytes), +0x1C ToolTips, +0x20/+0x24
  ScreenWidth/Height, +0x28..+0x2A StretchMovies, AllowHiResModes,
  AllowVRAMSidebar, +0x2C/+0x30/+0x34 Sound/Voice/ScoreVolume (float),
  +0x38..+0x3A IsScoreRepeat, InGameMusic, IsScoreShuffle, +0x3C
  SoundLatency (short), +0x3E Socket, +0x40/+0x44 NetID numbers, +0x48
  NetCard, +0x4C DestNet[0x40], +0x8C..+0xA8 key pairs. Constructor
  0x005D8840: GameSpeed 3, Difficulty 1, ScrollRate 3, Detail 2, screen
  -1 x -1 (Load_Settings turns that into 640x480), volumes 0.7/1.0/0.5,
  latency 9, Socket 0xFFFF. (V)
- RA2.INI is one CCINIClass at 0x00839740: WinMain loads it,
  Load_Settings 0x005D8B00 reads it (with log lines and clamps),
  Save_Settings 0x005D91B0 writes every field back and saves through
  CCINIClass::Save 0x004698F0 (no digest). The intro flag and the
  multiplayer settings use the same database. (V)
- Unicode INI values (0x0050ECF0 write, 0x0050EDF0 read): each wide char
  as lowercase hex followed by ",". The NetID is "%d %d" of the two
  numbers plus one, each char stored inverted (~c, so 0 becomes 0xFFFF). (V)
- Mode list 0x004962A0: EnumDisplayModes with callback 0x004961F0
  (filter by size and depth), qsort 0x00496260 by width then height, a
  (0,0) pair ends it. The 0xD5 combo shows "%d x %d x 16"; without
  AllowHiResModes only widths 640, 800 and 1024. A new selection runs
  0x00543A70: 0x005434E0 switches the mode, then the question 0xD9
  (procedure 0x00542160, 600-tick timeout posts 0x6CA) keeps it or
  switches back. (V)
- Procedure 0x00542590: slider labels detail TXT_LOW/TXT_HIGH (pos ? 2 :
  0) into 0x673, difficulty TXT_EASY/NORMAL/HARD into 0x670, scroll
  TXT_SLOWEST..TXT_FASTEST (pos = 6 - ScrollRate) into 0x672; volume
  sliders 0x52F score, 0x532 sound, 0x536 voice with pos = ftol(vol * 10
  + 0.5) and vol = pos * 0.1 (float). Apply 0x00542280 copies the dialog
  state into Options; a muted score stops the theme. The runner 0x00542460
  keeps a copy of Options (0x00A6EC38), 0x5CD opens network 0xD7 after
  reading [MultiPlayer] (0x0066F3A0), 0x5CE the keyboard dialog 0xA3,
  and saves at the end. (V)
- Network 0x00542D60: socket and destination net edits, port override
  and send delay; private message 0x4DB tabs to the next control
  (GetNextDlgTabItem + SetFocus, inline 0x005DEF80, lparam = the edit).
  Errors go through a WWMessageBox. Without IPX the card list shows
  TXT_NO_BOUND_NET_CARD. (V)
- Port result (host and QEMU, compare_screens.py against ra2ref
  640x480, TV masked): options 98.61 %, network 97.96 %; the rest are
  owner-drawn control details (combo shading, edit frame brightness,
  slider grips). (V)

### Single-player choices (m3.5, 2026-11-29)
- Campaigns: CampaignClass (Campaign.cpp, 0x3A0 bytes, vtable
  0x0079D6A0) in the vector 0x00A35D60 (items +4, count 0x00A35D70).
  Init_Campaigns 0x005127F0 reads every BATTLE*.INI of the game folder
  (FindFirstFile, short name if any) and then BATTLE.INI from the MIX
  files unless one of the files was BATTLE.INI; Read_Campaigns 0x004656F0
  makes one campaign per [Battles] entry (Find_Index 0x00465580,
  case-insensitive on the ID) and reads its section (0x004655C0: Name,
  UIName, CD, FinalMovie as a movie index 0x0046AC10, Scenario upper
  case, Description a CSF label loaded from Ini.CPP line 0x723;
  DebugOnly=yes keeps the label with " - for debug/testing"). Called from
  Init_Game and before the load dialog (with 0x00A40774 counted up). (V)
- Faction choice: Select_Game case 8 (0x00513B0E): Init_Campaigns if the
  list is empty (none: back), Load_Faction_Art 0x006F2C40 (FSASM,
  FSBCSM, FSSSM, FSBKGDSM at 640 wide, else the LG shapes; FSSCRN.PAL
  convert 0x00AC117C), AudioController 0x00A411E8 init, dialog 0x94
  with Campaign_Procedure 0x005147A0 and DWL_USER = {int result, bool
  done}, centred in the main window; the loop plays a pending voice when
  Audio_Get_Time passes 0x00A41680 and redraws the shell after a focus
  change. Afterwards up to 3000 ticks for the voice, Free_Faction_Art
  0x006F2D00, Scenario+0x224C = result; with a campaign the difficulty
  pair Scenario+0x610/+0x60C = {2,0} {2,1} {1,1} {0,1} {0,2} for
  Options.Difficulty 0..4, Session.Type 0x00A3D298 = 0, then the game
  starts. (V)
- Campaign_Procedure: WM_NCHITTEST (nothing pressed): over an emblem
  (0x6EA Allied, 0x6EC Soviet, 0x6EB boot camp) start its animation
  (0x4D3) and queue its voice (AlliedCampaignSelect 0x007DB550,
  SovietCampaignSelect 0x007DB54C, BootCampSelect 0x007DB554) for
  Audio_Get_Time + 500; leaving resets it (0x4D5 frame 0, 0x4D4 stop).
  Button down on an emblem captures; button up on the same emblem picks
  the campaign of "all1"/"sov1"/"tut1" (table 0x007DB540), stores the
  slider's position in Options.Difficulty and plays the voice at once.
  WM_HSCROLL of the slider 0x50F writes TXT_EASY/NORMAL/HARD (table
  0x007D8404) into 0x670. 0x497: the slider gets 0x4AC, range 0..2 and
  the position Options.Difficulty; the list 0x455 and its button 0x40E
  are hidden unless the debug flag 0x00A4168D. (V)
- Owner-draw parts of 0x94: Set_Dialog_Art 0x005EA960 gives it
  FSBKGD (both sizes) with the FSSCRN convert; Static_Animation_Shape
  0x005E1A80 returns the emblem shapes; Set_Static_Effect makes them
  effect-4 animations that wait for 0x4D3 (timer 100 ms, 0x005E8130);
  from 800x600 on Custom_Control_Rect 0x005E6450 places 0x6EA
  (30,26 570x135), 0x6EB (82,187 468x108), 0x6EC (98,298 444x149), 0x50F
  (177,509 272x21), 0x71E (177,476 141x20), 0x670 (309,476 141x20) in
  the 800x600 design, and Move_To_Custom_Rect 0x005E8BA0 adds half the
  extra size of a larger screen (x, y, width, height; not in a game). (V)
- Save games are OLE compound files. The load list reads only the
  "\005SummaryInformation" property set (FMTID_SummaryInformation,
  0x007AFD60): PID 2 description (VT_LPWSTR), 3 player house, 9 version,
  0x10 internal version (0x288CC = 0x007F1B18; others are hidden),
  0xC/0xD/0xA start, last save and play time, 0x12 executable
  ("SUN.EXE"), 4 player name, 0x64 scenario number, 0x65 campaign, 0x66
  game type. SavegameInformation 0x00659240 (0x3F4 bytes), ReadFromFile
  0x00657FA0 (StgOpenStorage, Read 0x00659A90: one IPropertySetStorage::
  Open + ReadMultiple per property). The port reads the stream itself
  (Platform/win32_storage.c). (V)
- LoadOptionsClass (ctor 0x0053B0E0: mode +4, extension "SAV" +8,
  callback +0x14, state +0x18, file vector +0x20; dtor 0x0053B130):
  LoadDialog 0x0053B190 sets mode 1 and runs 0x0053B770: dialog 0xB7
  (procedure 0x0053B3D0), title GUI:LoadMissionMenu (0x0053C970,
  LoadDlg.CPP 0x4C0) into 0x694, 0x40C hidden outside a game, the list
  0x525 filled by 0x0053C040, then a loop until the state leaves -1 (2
  back, 0x40F load). Load: the selected entry, CD check, ShowWindow off,
  vtable +4 loads; failure shows a message box and the dialog stays. (V)
- 0x0053C040: FindFirstFile "*.SAV", GetFileEntry 0x0053C7F0 per file
  (not SAVEGAME.NET; description, file name, write time), qsort newest
  first (0x0053C650), each entry of the right version added with 0x4CD,
  a "*" cell at 200 for GameType != 0, the date (GetDateFormat short) at
  0xFF and the time (GetTimeFormat) at 0x13B; mode 1 selects the first
  valid entry. The procedure's 0x497 makes the columns (width, X):
  (0xF9, 2), (0x38, 0xFF), (0, 0x13B). Has_Saved_Games 0x0053C5C0 is the
  same scan without reading the files; the single-player menu enables
  "Einsatz laden" with it. (V)
- List box 0x005F6690 paint: the client rect shrunk by the border
  0x00A73928 (1) on each side gets the dimmed background and Draw_Frame
  around it (so the frame lies on the window's edge); item rects are
  offset from that rect's corner; the selection fills the item rect;
  texts go through PrintTextFixedLength 0x005FE1B0 without alignment
  (top left; 1 = centre, 2 = left of x, 3 = right-aligned to x, 4 =
  right edge; the same codes vertically). Columns (0x4A6 width, X; a
  vector of 0x14-byte entries at the data +0xF8, kept in X order) hold
  0x18-byte cells per row (0x4A8 wparam row << 16 | X, lparam {type,
  string}: 1 text, 4 the item's own text (the first column's default),
  2 an image, 3 a gradient); a cell is drawn at X + item.left, clipped
  to its width (0: 0xFFFF, clipped to the list). (V)
- Port result (host, compare_screens.py against ra2ref 640x480, warning
  box 496,36,616,106 masked): faction choice 100.00 %, with the
  difficulty on "Schwer" 100.00 % (arrows and status line masked:
  30,30,450,100 and 0,452,470,480); load dialog with ALL01T.sav 100.00 %
  (the reference's copy of the file, same write time). QEMU 9.2.2, same
  masks: faction choice 100.00 %, "Schwer" 100.00 %, load dialog
  99.96 % (only the date/time cell: the deploy gives the file a new
  write time). (V)
- Skirmish setup 0x102 (Skirmish.cpp): Select_Game case 0xB sets
  Session.Type 5, reads the session settings 0x0066F3A0, then
  Skirmish_Dialog 0x00683BF0 (BeginDialog 0x102 with 0x00683D10, the
  result word at DWL_USER, loop until 0x617 "Spiel starten" or 0x5C0
  "Zurück"); afterwards 0x00670380 writes the session to RA2.INI and
  "Zurück" redraws the shell background. (V)
- Rows: player 0 is the human (name edit 0x6A0, EM_LIMITTEXT 0x13,
  0x4D1 ANSI only), players 1..7 the computer slots; AI combos 0x50B,
  0x50E, 0x516, 0x51A, 0x51B, 0x51C, 0x51D; country combos (0x004D1350)
  0x6A1, 0x510, 0x513, 0x51E, 0x514, 0x51F, 0x520, 0x521; colour combos
  (0x004D1CB0) 0x6A2, 0x522..0x528; flags (0x004D0EE0) 0x6DA..0x6E1. The
  AI combo items: GUI:None -1, GUI:AIEasy 2, GUI:AINormal 1, GUI:AIHard 0
  (Skirmish.cpp lines 0x9C..0xA5); RA2.INI slot types 1 none, 4 hard,
  5 normal, 6 easy. A slot without AI gets random country/colour (-2)
  and both combos disabled. 0x4E9 names the AI choice: STT:PlayerNone,
  PlayerDumbAI, PlayerSmartAI, PlayerGeniusAI (lines 0x85..0x8B). (V)
- Sliders: speed 0x529 range 0..6, position 6 - GameSpeed; credits
  0x511 Rules MinMoney..MaxMoney (+0x10E8/+0x10F0), step 0x4AB
  MoneyIncrement (+0x10F4); units 0x50C MinUnitCount..MaxUnitCount
  (+0x10F8/+0x1100). Check boxes 0x54E ShortGame, 0x69A SuperWeapons,
  0x69D BuildOffAlly, 0x693 MCVRepacks, 0x696 Crates. "Spiel starten"
  with fewer than two players: TXT_NEED_AT_LEAST_TWO_PLAYERS (line
  0x33C); more players than the map has: TXT_SCENARIO_TOO_SMALL (0x334).
  Both buttons take the settings into the session and [Skirmish]. (V)
- RA2.INI [Skirmish] (Read_Game_Prefs 0x0066F1F0, Write_Game_Prefs
  0x00670270; 0x00A3D3D4 = Session +0x13C): GameMode, ScenIndex,
  GameSpeed, Credits, UnitCount, ShortGame, SuperWeaponsAllowed,
  BuildOffAlly, MCVRepacks, CratesAppear, Slot01..07 "type,country,colour"
  (0x0046C880/0x0046C950); defaults from Rules [MultiplayerDialogSettings]
  (0x0064B690: GameSpeed +0x1108, Money +0x10EC, UnitCount +0x10FC,
  ShortGame +0x111E, SuperWeaponsAllowed +0x1121, BuildOffAlly +0x1122,
  MCVRedeploys +0x1120, Crates +0x1119), slot 1 type 6, the others 1
  ([LAN] and [WonlinePref] 2/2). [MultiPlayer] Handle is a unicode INI
  value, default TXT_NONAME (Session.CPP 0x4B2), kept as ANSI at
  0x00A3D3A0. (V)
- Port result (host and QEMU 9.2.2 identical; phase3-skirmish passes):
  96.64 % against ra2ref 640x480 with the unported parts masked (warning
  box 496,36,616,106; countries/colours/flags 210,14,452,70; rows 2..7,
  which the reference hides for its 2-player map, 40,70,452,226;
  preview and mode/map labels 480,36,632,215; status line
  0,452,470,480). The rest: the edit and combo backgrounds are 1-2
  colour steps darker in the reference (the open 0xD7 dimming above),
  the combo fields are 1 px taller in the port (Platform
  RA2_COMBO_BORDER 6: 26 px against the reference's 25), and the
  check box art and slider grips sit 1 px further right than in the
  reference while their texts and frames match (cause open). (V)

### Message box and Videos & Team (m3.6, 2026-11-29)

- WWMessageBox::Process 0x005B46B0 (MSChoice.cpp): Draw_Shell_Background
  (NULL, true), then dialog 0xCE (one button), 0x120 (two) or 0x121
  (three); the text goes to static 0x5B0 and the button labels to 0x5AE,
  2 and 0x5AF with message 0x4B2. Procedure 0x005B48C0: StandardWndProc
  first; BN_CLICKED 0x5AE answers 0, IDOK/IDCANCEL (1, 2) 1, 0x5AF 2,
  written through DWL_USER. The loop runs UI::Updated until an answer and
  redraws the shell after a focus change (0x00517370) only while
  0x00A40958 (FrontEndMenus, set by Select_Game on every pass) is clear.
  The mouse is shown while the box is up and hidden back afterwards. (V)
- The popup art: style 2 of OwnerDraw::Paint is PUDLGBGN.SHP through the
  dialog convert 0x006F2230; the buttons of the popup ids get MNBTTN
  (list 0x005E79A0). The exit question is dialog 0x120: OK at 468,341,
  Abbrechen at 468,373 at 640x480; Abbrechen redraws the shell and
  returns to the main menu. (V)
- While dialogs are open (0x00A40D34 != 0) DoBlit copies with the blit
  flag, i.e. through DirectDraw Blt with the clipper; Windows leaves the
  visible child windows out, so the network dialog 0xD7 stays visible
  behind a warning box (port: Platform/ddraw.cpp clips around children). (V)
- Videos & Team: Select_Game case 4 runs Run_Shell_Menu(0x101,
  0x005133E0, TV on). 0x005133E0: 0x68D Kurzvorschau -> 0xD, 0x68E
  Videos abspielen -> 0xE, 0x68F Team ansehen -> 0xF, 0x686 Hauptmenü ->
  0x12; WM_PAINT sends 0x4F0 to the TV 0x71A. Buttons at x=560, y=220,
  262, 304 and 430 (640x480). (V)
- Case 0xD: Play_Movie("EMPRTRLR.BIK", -1, clear after, stretch, clear
  before, escape allowed), Draw_Shell_Background, back to case 4. A
  second path (byte 0x00A40D10, never written by the code) would play
  Rules [Movies] entries through 0x005A07F0. (V)
- Case 0xE: Run_Shell_Menu(0x129, 0x005134C0) answers a movie entry or
  -1/0 (back to case 4); with an entry a CD check (CD object vtable
  0x0079D868 slot 0 = 0x0046E4F0 with the entry's CD) and, if the CD is
  there, Play_Movie(name, -1, 1, 1, 1, 0) and the shell; the list opens
  again (case 0xE stays). 0x005134C0: 0x497 fills list box 0x744 with
  0x005DA470 and selects 0x007DB558 (starts as -1: LB_SETCURSEL fails
  and line 0 is selected); 0x745 or list notification 0 answers
  LB_GETITEMDATA of LB_GETCURSEL; 0x686 answers -1. (V)
- Movie list 0x005DA470 (Options.CPP): static 12-byte entries {movie,
  CSF label, CD} at 0x007E8248 (A00_F00E, Name:IntroMovie, -1), Allied
  0x007E8258 (A01_F00e..A12_F00e, Name:All01..12, CD 0) and Soviet
  0x007E82F8 (S01..S12, Name:Sov01..12, CD 1). The Soviet list shows
  entries 0..Options+0x40, the Allied 0..Options+0x44: the two numbers
  of [Network] NetID are the campaign progress, not a network id. Lines
  are added with 0x4CD (wide text) and LB_SETITEMDATA = the entry. (V)
- Case 0xF: credits 0x004B37C0, then Theme.Queue(INTRO) and the shell.
  The credits (Egos.CPP, descendant of RA1 Show_Who_Was_Responsible):
  CREDITS.TXT; columns count spaces, a tab goes to the next multiple of
  8, CR ends a line (16 px), LF is ignored; a run ends at tab/CR/LF/double
  space; the run at the very end of the file is dropped; {Label} becomes
  the CSF string ({Missing Label}, {Bad Label} from 32 chars). Start
  column 4..7 centres the line (flag 0x100), above 8 right-aligns
  (0x200). Lines start at Hidden height + 2. Then the theme stops, a
  credit surface of the screen size is made, CREDITS is queued (score
  volume 0.4 if it was 0) and each frame (2 ticks of timeGetTime >> 4):
  all lines up 2 px, the first one above -20 deleted; the top and bottom
  0x22 rows of the credit surface cleared; lines near the bottom or top
  (all after a focus change) printed with 0x005FE1B0 (COLORREF 0x80FFFF,
  rect x (W-520)/2, 520 wide); the top and bottom 32 rows darkened (row r
  keeps (255 - min(256 - 8r, 255))/256 of each channel); the primary gets
  the top band, its own middle moved up 2 px (Blt {0,0x22} to {0,0x20})
  and the bottom band. Escape (key 0x1B) or the end of the list stops; a
  tail of frames up to counter 0xBB follows; the score volume is
  restored. (V)
- 0x005FE1B0 (inferred PrintTextFixedLength): __fastcall colour, font;
  rect, text, length, halign (1 centre, 2 centred on x, 3 left of x,
  4 right), valign, surface (NULL: Alternate), fade; GetTextDimension
  with the rect width, clip to the rect, BitText::Print. Nothing while
  the game is out of focus. (V)
- WWKeyboardClass (0x00832468; Check 0x005322D0, Get 0x00532320,
  Put_Element 0x00532490, Put_Key_Message 0x005324D0, Clear 0x005329F0,
  Message_Handler 0x00532A60) is RA1's design: a ring of 256 u16 at
  +0x114, head +0x314, tail +0x318; a key is the VK code plus 0x100
  shift, 0x200 ctrl, 0x400 alt, 0x800 release (GetKeyState through
  0x005233D0 unless recording). The main window procedure passes every
  message its switch leaves to Message_Handler (0x00737967): WM_KEYDOWN
  and WM_SYSKEYDOWN (no repeats, not Scroll Lock) and the releases go
  into the queue, the mouse buttons with their position. Movies end on
  the Escape release (0x081B), the credits on the press (0x1B).
  UI::EndDialog and UI::FocusOnWindow clear the queue. (V)
- Disabled button text (0x005F070F): outside a game session
  (Session+0x3080 clear) the colour struct 0x00AC109C = RGB 0x48,0,0
  (static init 0x006F1A20) through the pixel format; in a session
  0x00AC1008 or 0x00AC1100. (V)
- Network choices without a network: Netzwerk (case 3) sets Session 3,
  0x00523950, then case 0x10 creates the IPX manager and calls 0x005BC460;
  it fails (0x005251C0, no network found) and the exe returns to the
  main menu without a message, under Proton as in the port. Internet
  (case 2, Session 4, 0x0073A300) opens the Westwood Online menu (stats,
  icon legend, Schnelles Spiel, Lobby, Liste der Buddys, Weltherrschaft,
  Eigene Daten, Hauptmenü); its online choices end in a message box that
  the WOL support library is missing. Not ported. (V in ra2ref)
- Port result (host, compare_screens.py against ra2ref 640x480):
  exit question 100 %, network warnings 99.45 %; Videos & Team menu
  100 % (TV and warning box masked), Kurzvorschau frame at 4 s 100 %,
  the menu after Escape 100 %, movie list 99.34 % with the selected line
  masked (the port draws the selection bar on line 0, the reference
  none; the list frame is 1 px off), credits text 100 % at a vertical
  offset (rows 40..440; about 64 px/s in both), single-player menu with
  "Einsatz laden" disabled 100 %. (V)

### Skirmish setup, map choice (m3.5, 2026-11-29)
- Session globals: Type 0x00A3D298, mode pointer 0x00A3D29C, mode ID
  0x00A3D2B0, scenario index 0x00A3D2B4, AI count 0x00A3D2D4, AI
  types/countries/colours 0x00A3D2DC/0x00A3D2FC/0x00A3D31C (index
  slot + 1); 0x00672810 (ECX 0x00A3D2B0) clears count, countries and
  colours. Color/ColorEx/Side/SideEx at 0x00A3D3C4.., their copies at
  0x00A3D3B4... Side is written as the house type's name (0x0046AAB0)
  and read through 0x0046AA00 (Find_Index, a new type when missing). (V)
- Map list 0x00670C50: [MultiMaps] of MISSIONS.PKT, then every *.PKT,
  then every *.MMX in the game folder (mounted as MixFileClass with the
  fast key, <name>.PKT read from it, the description gets " (n)" or
  " (n-m)" players, TXT_NO_NAME when longer than 0x2B). Each map
  (MultiMission 0x00671670):
  Description (CSF label or DescriptionText), MinPlayers, MaxPlayers,
  GameMode list (empty = "standard"), the SHA digest from the map's
  last 100 bytes. MISSIONS.PKT also lists the campaign maps C1M1A ..;
  the missing ones log "Unable to locate scenario ... No digest info".
  The German install has 177 maps (40 *.MMX). (V)
- mpmodes.ini 0x005B8BD0: sections Battle, ManBattle, Siege, Unholy,
  FreeForAll, Cooperative (UIName, ToolTip, ID, RulesFile, Filter,
  RandomMapsAllowed, WOLTournament), inserted sorted by ID. Vtable:
  +0x2C random maps, +0x30 skirmish allowed (Battle and FreeForAll
  only), +0x34 first valid map, +0x3C fill the map list (0x4CD adds the
  wide text, LB_SETITEMDATA the map pointer), +0x80 max players (-1).
  0x005B7470: a map allows a mode when its GameMode list names the
  mode's Filter. (V)
- Colour table 0x008660D8: 9 entries {name, COLORREF, owner}; names
  GUI:GoldAbbrev .. GUI:GrayAbbrev, COLORREFs from 0x007E6D94
  (0x0DE2DD, 0x1919FF, 0xE2742A, 0x2ED13E, 0x19A0FF, 0xE6D732,
  0xBD2895, 0xEB9AFF, 0x606060). A colour combo (0x4DD swatch mode,
  0x4DE 9 items) offers "???" (GUI:RandomAsSymbols, -2) and the colours
  free or owned by its row. The combo field paints the swatch at the
  field less the arrow, inset 2 px, and then the item text in the
  swatch's colour (0x005F5424), so the abbreviation is invisible; the
  drop-down list does the same per item (0x005EB661). Country combos:
  GUI:RandomEx (-2) and the Multiplay house types; the flag static
  (0x6DA + player) shows the country's flag PCX (static effect 2,
  PCX::BlitToSurface 0x0068CE80, magenta key, centred). (V)
- Preview 0x0061DED0: [Preview] Size=x,y,w,h, [PreviewPack] lines
  joined, Base64, then LZO1X blocks (LZOStraw, block size 0x2000) to
  24-bit RGB, converted into a DSurface in the primary's format; Draw
  0x0061D460 fills control 0x468 black and stretches the picture into
  it. (V)
- Map choice 0x005C6960: dialog 0x6B on the WinModem dialog stack
  (0x00735700 create, 0x007357E0 end, 0x00735940 find, 0x007359E0 loop),
  set up by UI::RegisterWindow 0x005FF7E0 (the dialog procedure does
  not call StandardWndProc); 0x6C5 "Karte verwenden" (asks
  GUI:EjectAIPlayers when computer players sit beyond the new map's
  room, 0x00682930), 0x5C0 cancel, 0x583 "Karte erstellen" (random
  maps), LBN_SELCHANGE on the mode list refills the map list. Result 1
  use, 2 cancel. (V)
- Port result (host and QEMU 9.2.2 identical, phase3-skirmish passes,
  status line masked): setup 96.48 %, map dialog 99.42 %, map picked
  99.39 %, setup with "Sturm in der Vorstadt" 96.43 % against ra2ref
  640x480. The rest: the edit/combo/list backgrounds are about half as
  bright in the reference, the 1 px check box/grip offset, the name
  edit 1 px lower, the blinking edit caret and the scroll bar's arrow
  frame in the map list. The combo fields now match (RA2_COMBO_BORDER
  5: 26 px outer frame as in the reference; options 0xD5 98.54 % ->
  98.63 %). (V)

### Message pump on the G3: a queue that never empties (2026-11-29)

On the PowerBook, "Karte wählen" sometimes left the skirmish screen stuck in its closing transition. Three of five runs with tool tips on hung there. The game kept running but drew nothing new, and later clicks were lost; it only went on when the test quit. QEMU and the host never showed this.

A debug count in `Process_Windows_Messages` (0x005B5EE0) found the cause. One call dispatched hundreds of `WM_TIMER`/`WM_PAINT` pairs for the statics 0x6EC, 0x5A8 and the status line 0x695 of dialog 0x102. These typed-text statics have 30 ms timers and invalidate themselves on every tick. On the G3, one round of timer and paint messages takes longer than 30 ms, so a timer is due again before the queue is empty. The exe's pump loops until the queue is empty, so it never returned. `Close_Transition` (0x005E5FC0) checks its 5 s limit only between pump calls, so the limit never took effect either. With tool tips off the status line does not type, and the load was just low enough.

Port fix: `Process_Windows_Messages` ends after 100 ms even if messages remain. Every caller calls it in a loop: Close_Transition, Run_Shell_Menu, UI::Updated, the keyboard queue, Startup. Since then all of these pass on the PowerBook with tool tips on: 4 of 4 skirmish runs (map dialog 99.42 %), the menu and the credits.

The lost credits click of m3.6 was probably the same hang, not only a slow slide-in.

### Load time on the G3 (Phase 4, 2026-11-29)

PowerBook G3 333 MHz, profile build (RA2_DEBUG_BUILD + RA2_PROFILE),
640x480, phase4-terrain/phase4-load, skirmish on "Insel des Krieges (2)"
(MP02T2.MAP, TEMPERATE). Times from RA2PPC-Debug.log; "before" is main
c0e8e7d (operator new already pooled).

| Step | before | after |
|---|---|---|
| Start-up to the main menu (incl. logo and intro movie) | 17.3 s | 16.2 s |
| Init_Rules at start-up (RULES, ART, AI.INI) | 0.94 s | 0.58 s |
| "Spiel starten" to Select_Game returned (whole load) | 109.8 s | 6.9 s |
| Init_Theater (GENERIC/TEMPERAT/TEM.MIX cached and SHA-checked) | 3.8 s | 2.4 s |
| Rule.Initialize (type classes, art, voxels) | 36.2 s | 1.8 s |
| Init_Side_Art .. Read_INI up to the tile set | 1.1 s | 0.5 s |
| IsometricTileType_Init (TEMPERAT.INI, 838 tiles) | 22.5 s | 0.17 s |
| IsoMapPack5 (UU block, LZO, 19,900 cells) | 1.2 s | 0.32 s |
| IsometricTileType_Load_Used_Tiles (403 TMP files, 2.3 MB) | 42.5 s | 0.73 s |
| Map.Render, game screen (terrain + sidebar), full redraw / unchanged | 75-79 / 18 ms | 76-81 / 18 ms |

(The earlier estimate "Init_Rules ~25 s" was Rule.Initialize inside the
load; Init_Rules at start-up was never slow.)

Causes and fixes (port infrastructure only; the game code and every
order and result are unchanged: the host log of the load is identical,
the start screen matches the old one to 99.99 %):

- **Memory Manager.** Retro68's C malloc is one NewPtr per block, and
  the Memory Manager walks the heap from its bottom for every
  non-relocatable block. INIClass keeps every key and value as a
  `strdup` (RULES.INI + ART.INI: ~120,000 blocks), so each later NewPtr
  (file buffers, CreateFileA's handles, TMP images, voxel buffers, the
  debug log's fopen) walked them all: 20 ms per log line, seconds per
  type class batch. `Platform/mac_alloc.cpp` now also defines malloc,
  calloc, realloc, free, their `_r` variants and memalign (which keeps
  libretro's malloc.o out of the link): blocks up to 1 KB from per-size
  free lists in 256 KB chunks, larger ones one NewPtr each behind an
  8-byte tagged header (a pointer without the tag goes to DisposePtr).
  This alone took the load from 110 s to 14 s.
- **File probes.** The exe's file classes test for a file far more often
  than they read one: every CCFileClass name is first looked for as a
  plain file (CDFileClass::Set_Name, in each search path), an archive
  member opens its archive by name twice, a tile type looks for
  `<name>.tem` and `<name>.<marble suffix>`, Win32 CreateFileA opened
  every file twice (existence test, then the open). On Mac OS 9 each
  HOpenDF is a catalog lookup: ~0.4 ms for a missing name, ~1.8 ms for a
  present one; the load made ~6,000. `win32_file.c` now (a) opens a
  read-only OPEN_EXISTING file once, (b) answers "missing" from a
  listing of the folder (read once with indexed PBGetCatInfo, ASCII
  names compared case-insensitively, other names looked up), (c)
  remembers paths found missing, and (d) parks the last 8 read-only
  files CloseHandle closed and hands them to the next open of the same
  path. Every write, create, delete, move, copy, folder change and INI
  write through the platform layer (RA2IniInvalidate) empties all of
  it. Opens in the load: 2.0 s → 0.09 s.
- **SHA-1.** MixFileClass::Cache hashes digest archives as the exe does
  (GENERIC.MIX 15.8 MB, TEMPERAT.MIX 2.7 MB at a theater change); the
  hash ran at ~11 MB/s next to ~13 MB/s disk. Sha.cpp's block function
  is now fully unrolled with a 16-word schedule (same digest, checked
  against sha1sum): Init_Theater 3.5 s → 2.4 s.
- What is left in the load is disk time (the 18 MB of theater archives,
  403 seeks into ISOTEM.MIX) and Rule.Initialize's ~1.1 s of CPU (plus 0.7 s of reads).

**Yielding during loads.** Nothing in the start-up or the scenario load
calls the message pump, so on Mac OS 9 no other process ran (macdbg's
agent reported "freeze (agent unreachable)" after 110 s in a test that
passed). `RA2LoadYield()` (ra2_platform.h, sdl.c) calls `WaitNextEvent`
with an empty event mask and sleep 0 when `load_yield_ticks` (options.cfg,
default 12 ticks = 200 ms) passed since the last pump or yield; the
empty mask takes no event, so mouse and keys stay queued for the game as
on Windows. CreateFileA and ReadFile call it, which covers every long
stretch of the load (each step reads files). The pump resets the clock,
so the game loop does not yield more than `yield_ticks` says. With it a
phase4-terrain run without `yield_ticks=120` passes with the agent
answering through the load.

## Voxels (Phase 4)

The voxel library of game.exe 1.006, reconstructed for m4.5
(2026-11-29; port `retro68/RA2/Voxlib.cpp`, `Motlib.cpp`,
`Matrix3d.cpp`, `Voxdraw.cpp`, interface `Voxel.h`; format
`re/formats/vxl.md`). (V) = verified in the x86 oracle.

**Where.** The library lies at 0x00716F40..0x0071BCE0 (the module map
puts it "near" VeinholeMonster.cpp/WalkLocomotion.cpp; it has no assert
strings, so the file names are inferred). The rasterizers are
hand-written assembly at 0x00798A00..0x00799160 (the module map had them
as CRT). Callers: ObjectTypeClass::LoadVoxel 0x005D6730 (loading), the
Techno draw 0x006D24E0 (body; the cached wrapper 0x006D1D00), 0x006D2810
(shadow), BulletClass 0x00463A31 and VoxelAnimClass 0x0070D14A..0x0070D234
(the diffuse light 0x00717050 and the finish variant 0x007176C0).

**Init** (Init_Game 0x005116A0, from 0x00511A18): voxels.vpl into the
palette 0x00AE3008 and the shade table 0x00AF4608 (0x00716F40); the
"view" 0x00839A70 = identity; the light 0x00717FB0 with the angle at
0x0079ACF0 (0.785375, pi/4 as float): light 0x00839AB0 = RotateY(angle)
applied to (-0.70710677, -0.70710677, 0); the shadow offset 0x00839A60 =
(light.x x -6, 0, 0). 0x00AF6614 = 1 (rasterizer bit 2), 0x00AF6610 = 0
(the Z-buffer modes; never set). Camera 0x00AF77A8 = identity,
RotateX(-(float)(60 deg)), RotateZ(-(float)(45 deg)) (the angles come
from the static initializers 0x00717D70/0x00717D50). A unit's matrix is
camera x locomotor matrix (the callers' job).

**Numerics.** The exe runs the x87 at 53-bit precision. The port uses
doubles, SSE2 math on the host (`-msse2 -mfpmath=sse`) and
`-ffp-contract=off` on both, which gives the same bits (V). __ftol
truncates. Matrix3D (row-major 3x4): Multiply 0x00591180 computes each
element as (a[i][2] b[2][j] + a[i][1] b[1][j]) + a[i][0] b[0][j]
(+ a[i][3]); the rotations 0x00590760/0x00590880/0x005909A0 multiply on
the right. Sine/cosine 0x004BA480/0x004BA4D0 come from an 8192-step
table (0x00801DC4, 0x2800 floats): n = (int)(angle x 2607.594482421875),
index = (n / 2) mod 8192, plus one when n is odd (cosine: +0x800). The
table is sin(i x 2 pi / 8192) truncated (not rounded) to float, except
entries 0x1000 and 0x2000, which hold the x87's tiny residues of sin(pi)
and sin(2 pi) (bits 0x250D3000, 0xA58D3000). Fast_Sqrt 0x004BA410 uses a
16384-entry mantissa table (0x00817DFC: the mantissa of sqrt over
[1, 4), truncated) plus the halved exponent; |x| for x < 0. The port
computes both tables; they match the exe's bytes exactly.

**Lighting.** 0x007170D0 brings the light and the view direction
(0, 0, 1) into the model's space (the inverses of the model matrix and
the view, Inverse_Orthogonal 0x00591420) and builds the shade table
0x00AF8E10 for the section's normals mode (0x0071BAA0): h =
normalize(l + v) (Fast_Sqrt); per normal n: d = max(n.l, 0), s = n.h,
spec = max(s / ((k - s k) + s), 0) with k = 3.0, shade = (int)((d +
spec) x 16); entries 253..255 = 16. 0x0071BA20 is the diffuse-only
variant (debris, bullets). The normal tables (modes 1..4: 16, 36, 64 and
245 unit vectors) are data. The port reads them from RA2Voxel.dat, which
`tools/make_voxeldata.py` copies from the user's game.exe at build time.

**Records.** 0x007171D0 clears. The first call clears the whole 64 KB
colour and depth buffers (0x00AE3408, 0x00AD0A70). Later calls clear only
the last image's rectangle (rows y..y+h, w+1 bytes), or the whole buffer
when the rectangle is not inside 0..255. 0x007174C0 adds a section record
(0x88 bytes, 64 slots at 0x00AE0DE8): the 8 bounding-box corners through
the full matrix (View x matrix x HVA), y negated; per-record and global
min/max; the "near" corner is the one with the smallest z (strict
compare). 0x00717360 adds a shadow record (0x48 bytes at 0x00AF3408):
corners 0..3 through the section matrix, z set to 0, then through the
second matrix (View, halved for types with byte +0xB46), plus the shadow
offset, y negated; only x/y feed the bounds.

**Finish** 0x007178E0: centre = (min + max) / 2. The shadows are drawn
first (0x00719C10), then the sections in an exchange sort by far z
(ascending; the Z modes would draw in reverse). w = (int)(max.x - min.x),
h likewise; the rectangle is x = 128 - w/2 - 4, y = 128 - h/2 - 4, size
(w + 8, h + 8). It is returned as {(int)centre.x - W/2, (int)centre.y -
H/2, x, y, W, H}; the first pair is the image's offset from the object's
screen point.

**Rasterizer.** 0x00719940 builds the walk from the near corner (table
0x007F9E60: origin corner, the corners along x, y and z, which end the
walk starts at, column steps). Position and the per-x/y/z steps are
8.8 fixed point, x in the low and y in the high 16 bits of one 32-bit
word, so a step is one 32-bit add (carries from x into y included; the
port keeps them). Mode = walk direction | Z bit | bit 2 | (normals mode
0 ? 8), dispatched through 0x007F9DE0. Only 4 (columns bottom up from
their start offset) and 5 (top down from their end offset) occur; 12/13
serve normals mode 0, which no file uses. The Z modes 2/3/6/7 and 0/1 are
never selected and not reconstructed. Per voxel: buffer[(y >> 8) x 256 +
(x >> 8)] = table[shade[normal] x 256 + colour]; one pixel, no depth
test, painter's order. Skips add a precomputed k x z-step (0x00AF8A10).
The shadow plotter 0x00719C10 writes 1 into two adjacent pixels per
non-empty column (0 where the optional mask surface is non-zero).

**Shadow.** 0x006D2810 always uses HVA frame 0 (it divides 0 by the frame
count), one section per call, then blits through the shadow convert
0x008323C4.

**Cache.** 0x006D1D00 keeps rendered images per type: a sorted index of
(key, image) (binary search 0x006D9850), the images in an arena
(0x0069A1D0, bump allocation, cleared when full) as a 12-byte header
(x, y, w, h shorts, data pointer) plus RLE rows (0x0063D1B0: u16 length,
zero runs as 00 n), drawn by 0x006D29D0 with the RLE blitter. Not
ported yet.

**Verification.** `tools/x86oracle/test_voxel.py` runs the exe's loaders
and the whole draw path (light, clear, Multiply, section, finish, shadow)
in Unicorn on the real files from local.mix. It compares the colour
buffer, depth buffer and rectangle with the host build's dumps
(`RA2_VOXEL_TEST`, `retro68/RA2/Voxtest.cpp`). Models: MCV, GTNK,
GTNKTUR, HTNK, SHAD (3 sections, 2 frames, the only multi-section model),
DRED, SREF, V3, HARV, ZEP and CARRIER, at 32 facings each (frame =
facing), body and section-0 shadow: 704 dumps, 100 % identical (V). Not
covered: the mask path of the shadow plotter, turrets on a body (the
callers' matrices), and the PPC build (it builds but has not run; there
is no caller in the game yet).

**Performance (estimate, not measured).** Per voxel the inner loop does
two table reads, one store and a 32-bit add; per column one span-table
read. Only the last image's area of the 256x256 buffer is cleared.
Floating point stays outside the pixel loops (8 corner transforms and a
few divides per section). The exe caches the images per facing; the port
will need that cache on the G3.

## Rules and type classes (Phase 4)

Analysis 2026-11-29, game.exe 1.006 (decompiler and the exe's own tables;
port `RA2/Rules.cpp`, `Type.h` and one file per type class).

- **Who reads the rules when.** Init_Rules 0x005129C0 loads RULES.INI
  and ART.INI and reads only [Colors] (0x00647E60), the movies,
  [AudioVisual] (0x00643E10) and [MultiplayerDialogSettings]
  (0x0064B690). It then copies 18 session defaults from the rules object
  (+0x10EC..+0x1122). It runs Process (0x006437F0) only on LANGRULE.INI.
  The full read is RulesClass::Initialize 0x006433A0, called from
  Read_Scenario (0x0065EB40) and 0x0057AE00. Initialize deletes the
  colour schemes and every type heap, reads [Maximums] Players
  (+0x1138), then runs Process(RULES), Process(LANGRULE) when the file
  exists (a digest error ends it), and for a multiplayer session
  (0x00A3D298 and 0x00A3D29C set) the mode's rules (0x005B7840). (V)
- **Process order (0x006437F0):**
  1. Read_Colors.
  2. [Countries] (HouseTypeClass Find_Or_Make 0x004FA350).
  3. Read_Sides 0x0064BC10.
  4. The type lists [OverlayTypes], [SuperWeaponTypes], [Warheads],
     [SmudgeTypes], [TerrainTypes], [BuildingTypes], [VehicleTypes],
     [AircraftTypes], [InfantryTypes], [Animations], [VoxelAnims],
     [Particles], [ParticleSystems]. Each value goes through the class's
     Find_Or_Make with a 32-character buffer.
  5. [JumpjetControls], [MultiplayerDialogSettings], [AI], [Powerups],
     [LandCharacteristics], [IQ], [General].
  6. LoadTypesFromINI 0x00652270.
  7. [Easy]/[Normal]/[Difficult], [CrateRules], [CombatDamage],
     [Radiation], [ElevationModel], [WallModel], [AudioVisual],
     [SpecialWeapons], [Tiberiums], AdvancedCommandBar. (V)
- **LoadTypesFromINI order.** Each heap's Read_INI (vtable +0x64), in
  this order: houses, superweapons, anims (with ART.INI, 0x008397F0),
  buildings, aircraft, units, infantry, weapons, bullets, warheads.
  Then WeaponTypeClass::CalculateSpeed for each weapon and 0x0045EAA0
  for each building (values from the first weapon's electric bolt flags
  +0x274/+0x275). Then terrain, smudges, overlays, particles, particle
  systems, voxel anims, and the missions' MissionControlClass::
  LoadFromINI. Each loop reads the heap's count again on every pass, so
  types made by an earlier Read_INI are read in the same pass. (V)
- **Heap order.** Every reference to another type goes through that
  class's Find_Or_Make, which makes an unknown name. So a heap's order is
  its [*Types] list, followed by the names the readers meet, in reading
  order. Weapons and bullets have no list; their indices come only from
  the lookup order. The port keeps every lookup of the readers above in
  the exe's order: [General], the [AI] building lists, [CrateRules],
  [CombatDamage] (scorch smudge lists, SplashList, the warheads,
  DeathWeapon, the ten Default*System particle systems), [Radiation]
  RadSiteWarhead, all anims, unit and lists of [AudioVisual], and
  [SpecialWeapons] (HSBuilding, the nuke and EMP warheads and bullets).
  Types made after LoadTypesFromINI are never read in the exe either
  (example: an anim named only in [AudioVisual]). [Powerups] only looks
  anims up (0x00420CD0, no make). (V)
- **Find_Or_Make per class:**
  - Building 0x0045E0E0, Unit 0x0070B540, Infantry 0x0050AED0,
    Aircraft 0x0041C250.
  - Anim 0x004264A0, Overlay 0x005DCF70, Terrain 0x006E5A20, Smudge
    0x006883D0.
  - Weapon 0x00733EA0, Warhead 0x00720F30, Bullet 0x004650A0.
  - Particle 0x00621D50, ParticleSystem 0x00620DF0, VoxelAnim
    0x0070ED80, SuperWeapon 0x0069F820, HouseType 0x004FA350.

  "<none>" and "none" give 0. (V)
- **RTTI names.** 0x007CD978 lists name/RTTI pairs from "<none>" to
  "RadSite"; 64 is "NavyType", and Temporal (70) comes before RadSite
  (69). Factory= is read through 0x0046A4B0/0x0040DB90; an unknown name
  gives 0. (V)
- **Colours.** 0x00647E60 reads each [Colors] entry as H,S,V and makes
  two colour schemes per name (shades 1 and 0x35). 0x00469F50 reads a
  colour name, with the default scheme's name as its default, and
  returns the first scheme with that name whose shade count is not 1.
  The port keeps the [Colors] index (19 entries in RULES.INI) until the
  colour schemes are ported. (V)
- **[AudioVisual] anims** (0x00643E10). The first unnamed key strings
  are "Wake" (0x007EF900) and "Dig" (0x007EF52C). Smoke= is read twice
  into two fields. FirestormActiveAnim..DropZoneAnim go through
  0x00653DF0, and EMPulseSparkles/OreTwinkle through 0x00653E40, both
  ReadString + anim Find_Or_Make. (V)
- **Port check** (`RA2_RULES_CHECK=exit`, host, temperate theater,
  CONQUER.MIX and CAMEO.MIX cached, German 1.006 data). Initialize takes
  46-49 ms. Counts:
  - colours 19, houses 13, sides 4, superweapons 7;
  - overlays 243, smudges 46, terrain 72;
  - buildings 310 (300 unique names in the list), units 59 (55),
    aircraft 9, infantry 45;
  - anims 511 (496), voxel anims 10, particles 16, particle systems 13
    (12);
  - weapons 137, warheads 83 (72), bullets 40.

  Fields spot-checked against RULES.INI all match: GAPOWR, NAWEAP,
  GTGCAN, MTNK, E2, ORCA (Strength, Armor, Cost, TechLevel, Sight,
  Power/Drain, the Owner bits, the prerequisite count, Factory=, Speed in
  leptons, Primary). The houses' Side and Color match [Sides] and the
  houses' Color=. Of the images, 44 of 45 infantry and every cameo
  checked are found. The building, terrain, smudge and theater-specific
  images stay missing until the theater mixes are loaded (another
  agent's part), and the voxel units until the voxel library is linked.
  Not checked against the exe's own heap counts, because the reference
  was not run for this.

## Map loading (m4.1)

Start of a skirmish, read from game.exe 1.006 (decompiled and checked
against the disassembly; formats in re/formats/map.md, tmp.md,
theater.md). (V) = verified in the port on the host build.

- Select_Game case 0xB, after "Spiel starten" (0x005142F1): for a
  non-campaign game it calls `Start_Scenario(Scen.FileName, true, -1)`
  (0x0065BC70); the skirmish set-up has put the map's name there.
  Start_Scenario stores the index (Scen +0x224C), logs
  "----- Starting scnenario: %s -----" (sic) and the player count,
  upper-cases the name into Scen.FileName, does the CD checks, plays the
  theme "LOADING" and calls Read_Scenario. After a successful read: the
  starting dropships, 0x006F30F0, OptionsClass::Set (0x005D95E0), a black
  fill and blit of the hidden surface, ElapsedTimeStart, then the map's
  theme queued or the music stopped. (V: up to the music)
- Read_Scenario (0x0065C7D0): ProgressScreenClass (one object 0x00A769E8)
  set up for 100 % with one bar (campaign and skirmish; the player count
  in network games), LoadProgressMgr (0x00A6E7C4) created, the player's
  side (HouseType +0xBC of the country) into Scen.IsAllied and the
  manager, LOAD.MIX and MPLS.PAL (MPLSOBS.PAL for observers), the bar
  shape PROGBARM.SHP (SPLDBR.SHP with its own convert in the campaign),
  then Read_Scenario_INI (0x0065E760, CCINIClass load) and 0x0065EB40,
  which reads the map in the order in map.md. (V)
- The loading screen (0x00535BF0, skirmish half): a screen-sized surface
  filled with the colour at 0x00AB6841, `ls640<country>.shp`
  (`ls800…` at 800x600; `ls640obs.shp`) through the MPLS palette at the
  layout origin; the country's name right-aligned at (0x181, 0x1B4), the
  unit title upper-cased at (0x10, 0x48) in the fill colour (black), the
  briefing in its box and "Wird geladen..." (GUI:LoadingEx), each over a
  shade (Shade_Rect, alpha 0x9F, rect inflated by 4); text colour
  [Colors] AlliedLoad or SovietLoad by side, LightGrey for observers.
  The bar row (0x0061FC20): bar at (layout + 12, 256) at 640x480, width
  0x146; the row shade is (x, y, width, max(flag h, bar h + 6, line h)
  + 4); the bar's outline is the bar rectangle inflated by 3, in the
  player's colour scheme's base colour (scheme +0x308, HSV → RGB
  0x004FF050); the bar is drawn with the scheme's LightConvert (+0x30C)
  over the width `ftol(fraction · frame width)`; then the flag
  (Flag_Of) at bar + 0x15 and the player's name at flag + 10. (V)
- Player colours: the session colour (combo index) maps to a colour
  scheme (0x006715D0, table {3,11,21,29,13,25,17,15,5}); the base colours
  match the multiplayer [Colors] entries Gold, DarkRed, DarkBlue,
  DarkGreen, Orange, DarkSky, Purple, Magenta in combo order (blue =
  DarkBlue = 153,214,212 → RGB 34,105,212, the ref's outline pixel 33,105,214).
- The loading progress goes through SessionClass 0x00672160: halved for
  random maps, and only forward; ProgressScreenClass::Set_Percent
  (0x006201C0) redraws when the value changed and copies the manager's
  screen back onto the hidden surface (manager vf0, message 0x11AE).
- Init_Theater is called only from 0x0065EB40; DisplayClass::Read_INI
  calls GScreenClass vf6 (0x004E0960) at vtable +0x18, which is not
  Init_Theater. Tile sets: re-built only when the theater changes
  (LastTheater), else only the usage counts are reset.
- The map iterator (0x0055A550/0x0055A490) has no end test of its own:
  it walks the diagonals and stops at the first missing cell. That works
  because the scenario clear (0x0065D370) deletes every cell first
  (MapClass vf17 0x005483D0, inferred name Free_Cells); without it a
  smaller map read after a bigger one walks into the old cells (seen in
  the port: 12 772 instead of 5 459 cells, fixed). (V: MP02T2 then
  MP06T2 5 459, MP11T2 120×70 16 730 = (2w−1)·h)
- ScenarioClass defaults (0x0065B830) and [Lighting] scaling: map.md.
  The lighting reads use the normal values as the Ion* defaults; Ground
  and Level are ×1000 (a summary from earlier analysis had ×100). (V)

Port (host build, MP02T2.MAP "Insel des Krieges (2)", TEMPERATE):
TEMPERAT.INI 82 tile sets, 838 tiles + 226 variants, IsoMapPack5 19 900
cells (all of the 100×100 diamond), 18 322 with a tile, 403 TMP images
loaded (2362 KB), 407 overlays, start waypoints 0 (135,80) and 1
(71,118), land types clear 3808 / road 698 / water 12986 / rock 562 /
beach 403 / rough 1443 (LandType numbering of Cell.h). The loading screen
compared with ra2ref 640x480 (tools/compare_screens.py): 99.89 % match,
100.00 % with the bar's fill (20,267)-(100,273) left out; the bar shows
its unremapped colours because the colour schemes are not ported.

Port-only: on Windows the blit to the primary surface shows at once and
the audio and mouse threads keep running during the load; the port
presents its picture and runs its background tasks from the message
pump, which the load never calls. `RA2PumpWithoutDispatch`
(Platform/win32_msg.c) does one pump pass without taking a message after
every bar draw, so the loading screen shows, the music keeps playing and
input stays queued as on Windows. Long stretches without a progress step
(Init_Theater's MIX mounting, the tile list) still starve the audio; to
be measured on the PowerBook.

## Sidebar, tab, power and radar (m4.3)

The sidebar and command bar of the skirmish start screen, read from
game.exe 1.006 (decompiled and checked against the disassembly). (V) =
verified on the host build against ra2ref (RA2_SIDEBAR_TEST).

- The display chain's vtable (MouseClass 0x0079A954): slot 5 One_Time,
  6 Init (Init_Clear, Init_IO), 7 Init_Clear, 8 Init_IO, 10 AI, 11
  Is_Button_In_List, 12 Add_A_Button, 13 Remove_A_Button, 14
  Flag_To_Redraw, 15 Render, 16 Draw_It, 34 (0x88) Reposition_Buttons
  (DisplayClass 0x0049E7D0 only closes a debug window; Radar, Power and
  Sidebar move their buttons), 50 Free_Side_Art, 53 Init_For_House, 54
  Activate (SidebarClass). MapClass vf18 (0x00548490, the cells) is not
  slot 7; the port renamed it Init_Cells.
- **ScenarioClass +0x2239 is non-zero for an Allied player** (the port's
  Scen.IsAllied). Every side-dependent layout in Radar/Power/Sidebar
  tests `== 0` for the Soviet values; with the sides swapped the
  buttons sit 2-7 pixels off (V: 93.7 % vs 99.98 %).
- Init_Side_Art (0x0051A330, from Read_Scenario_Data with side 0 Allied
  / 1 Soviet): SIDEC%02d.MIX (cached) and SIDENC%02d.MIX (side + 1), the
  UI art (0x006F44D0: 16 shapes, SIDEBAR.PAL and UIBKGD.PAL, layout for
  ScreenRect), the text colour (Allied 164,210,255, Soviet 255,255,0),
  UI.INI [AdvancedCommandBar] (Multiplayer... outside sessions 0/5),
  then Map's Init_For_House chain: Radar DIPLOBTN/OPTBTN and positions
  from TopY (so One_Time must have run), Power POWERP.SHP, Sidebar the
  SidebarDrawer convert (SIDEBAR.PAL on the primary, 0x008323CC),
  GCLOCK2, SELL, REPAIR, TAB00..03, R-DN, R-UP, SIDE1..3, ADDON, Tab
  Button00..24.SHP.
- Order in the exe: Map.One_Time at program start (Buttons = 0, radar
  geometry, DARKEN.SHP); Init_Clear with the scenario clear; Init_Side_Art
  during the load; Set_Display_Mode (0x005434E0): Allocate_Surfaces
  (composite = tactical width x screen height, sidebar 168 x height),
  Set_View_Dimensions (tactical {0, 0, W-168, H-32}, calls slot 34), Tab
  Init_IO, Activate(1), slot 34, Flag_To_Redraw(2).
- Surfaces: the credits tab, radar, power bar and sidebar draw into
  SidebarSurface (0x00839948, own coordinates; the buttons keep screen
  positions and DrawX = -SidebarRect.X) through SidebarDrawer; the
  command bar draws into TempSurface (Render sets it to the composite).
  Blit_Sidebar copies the sidebar surface to the primary at x = tactical
  width when 0x00ABCD84 (anything drawn) or the full flag is set.
- Layout (800x600, Allied): SidebarRect {632, 0x9E, 168, 442}; credits
  tab 0..16, TOP.SHP at y 0x10, RADAR.SHP at 0x30 (frame 0 the logo,
  1..31 the switch animation, 4 ticks of 16 ms per frame), SIDE1 at
  0x9E, repair (0x21, 0xA6), sell +0x40, tabs from (0x1A, 0xC5) step
  0x1D, cameo rows from 0xE3 step 0x32 ((height - 0x1A - 0xE3 - 7 + 0x9E)
  / 0x32 = 6 at 600, 4 at 480; Soviet 0x12), strip height rows*0x32,
  power bar at x 5 (Soviet 0), y 0x9E + 0x45, segments of 3 lines
  (POWERP.SHP 12x2, frames 0 empty, 1..3 coloured, 4 blink), scroll
  buttons at (0x27, height + 0xEA), step 0x2E.
- The full sidebar art (SIDE1/2/3/ADDON) is drawn only with +0x4EE3
  (0x008373C3), which Activate(1) sets; the strip of an empty factory
  draws nothing (V).
- The credits: TabDataClass at Map+0x4EEC; AI (0x00494650, from Tab's
  AI every frame) counts the shown value towards the house's money by
  |diff| >> 3 clamped to 1..0x8F (0 → 10000 in 110 frames); the draw
  (0x00494530, forced by every Tab::Draw_It) prints "%ld" centred at
  (84, 2) with flags 0x4108 in the side's text colour (V).
- Command bar: LSPACER over the bar's width, the left end cap (the open
  or closed thumb), UIButtonSlotCount BTTNBKGD slots right-aligned
  against RENDCAP, the buttons in UI.INI order (type → slot, ID 0xD6 +
  type; PlanningMode reflects its state, Team01..03 take right clicks).
  The bar is redrawn when forced, a button drew itself, or the target
  surface is not among the last four it was drawn into (the mouse-over
  redraw is not ported) (V).
- Not ported: the mini map, the power values (PowerClass::AI 0x0061CC30
  and the float segment split 0x0061C700 need the house's power), the
  cameos and factories, tool tips, the layers' input (AI), sounds.
- Test (V): RA2_SIDEBAR_TEST host shot vs ra2ref skirmish start (Allied,
  tactical view and cursor masked): 800x600 99.98 %, 640x480 99.98 %
  (the remaining 0.02 % not analysed).
## Tactical view and terrain (m4.2)

Reconstructed from game.exe 1.006 (2026-11-29); port in RA2/Tactical.cpp,
RA2/LightConvert.cpp, RA2/Scroll.cpp, WWLib/Zbuffer.cpp and the tile parts
of RA2/Cell.cpp and RA2/IsometricTileType.cpp. (V) = verified against
ra2ref or the x86 oracle.

Coordinates (TacticalClass, map object 0x00A8B230's TacticalMap):
- 256 leptons per cell, 104 per height level (0x00850C40, (V) oracle).
- Coords_To_Screen 0x006A27A0: sx = (X·60/2 + (−Y·60)/2)/256,
  sy = (X·30/2 + Y·30/2)/256 − Adjust_For_Z(Z); C division (toward zero).
- Adjust_For_Z 0x006A2970: (int)(h·0.14350360082660085 + (h ≥ 728) + 0.5)
  (x87; (V) oracle over 0..20 000).
- Coords_To_Client 0x006A29D0 subtracts TacPos; a point counts as visible
  within x ∈ [−360, W+360], y ∈ [−180, H+180].
- The inverse (screen → leptons) is a float matrix built in the
  constructor 0x006A24B0: rows {0x408888CE, 0x410888CE}, {0xC08888CE,
  0x410888CE}, Z 1 (as float bits).
- Center (+0xD64) is the screen point in the middle of the view, Target
  (+0xD74) where it is going; TacPos = Center − (W/2, H/2) (0x006A9170).

Clamp 0x006A8C80 (MapSize Map+0xE8 = 0x008325C8, LocalSize Map+0xF8 =
0x008325D8; W, H of TacticalRect):
minX = W/2 + (LocalX·2 − MapW)·30, maxX = LocalW·60 − W + minX,
minY = (MapW + LocalY·2 − 5)·15 + H/2, maxY = (LocalH·60 + 0x10E)/2 − H
+ minY. SetTacticalPosition 0x006A66B0 and Set_View 0x006A65A0 take the
clamped point unless 0x00A40D13 is set, which only 0x0058A9C0 does, so in
the game the clamp always applies.

TacticalRect 0x00839630 = (SidebarOnRight ? 0 : 168, 0, W − 168, H − 32);
0x00A40B30 is Options.SidebarOnRight (always on in 1.006), so DoBlit and
the mouse do not shift the composite (fixed in Gscreen.cpp/Wwmous.cpp).

Render pipeline:
- GScreenClass::Render 0x004E0B30: LogicPage = CompositeSurface; erase the
  pointer (vf 0x40); complete = IsToRedraw (+0xC) != 0, then cleared;
  Tactical Render mode 0, mode 1; Draw_It(IsToRedraw == 2); mode 2;
  draw the pointer (vf 0x3C); Blit_Display 0x004E0C50 (DoBlit(false,
  Composite, NULL)).
- TacticalClass::Render 0x006A45A0: mode 0 copies the tile surface into
  the composite shifted by the view's move, shifts the Z and alpha
  buffers by the same amount (ZBuffer 0x00839C6C fill 0x8000 with
  MaxValue −= dy; ABuffer 0x008315B4 fill 0x7F) and swaps the surfaces;
  mode 1 draws the exposed strips (or the whole view) into the tile
  surface (0x006A7BA0 tiles, 0x006A7350 overlays, 0x006A9E10 terrain
  objects, 0x006A3EF0 shroud alpha, 0x006A4100 tile-layer buildings) and
  copies it to the composite; mode 2 draws the object layers and shroud.
- Tile pass 0x006A7BA0: p = (R.X + TacPos.X − TacRect.X, R.Y + TacPos.Y
  − TacRect.Y) through the iso matrix; cell0 = (lx/256 − 2, ly/256);
  rows = R.h/15 + 17, cols = R.w/60 + 4; row i starts at (cell0.X + i/2,
  cell0.Y + (i+1)/2) and steps (+1, −1). Draw point = Coords_To_Client
  of the cell corner, x − 30; the cell (0x00475680) draws at
  y = TacRect.Y + pt.y − Level·15.

TMP blit 0x0052C230 (IsometricTileTypeClass::Draw in the port): 29-row
diamond, widths 4, 8 … 60 … 4; zbase = (u16)((short)(MaxValue + Bounds.Y)
− y − BlockHeight) − BlockHeight·level/2; a pixel is drawn when
(u16)(zdata + zbase) ≤ zbuf and writes its Z. The extra image draws at
(ExtraX − X, ExtraY − Y), index 0 transparent. Pixel =
FullColorData[remap[row·256 + abuf] | src], row = min(max(intensity, 0)
·0x105 >> 11, 0xFE); remap = AlphaLightingRemap 0x0041E3E0:
entry[i] = min((i & 255)·(i >> 8)·(N−1)/0x7E02, N−1) << 8.

Lighting:
- CellClass 0x00479440: normal = Ambient·10 + Level·cellLevel − Ground;
  object = base + (level+4)·Level − Ground; 0x005383C0 scales the RGB
  tint so the largest channel is 1000 (ties: red, then green, then blue),
  mult = ftol(max·65536·0.001), the other channels c·65536/x (red from
  the unrounded double, green/blue from the int mult), mult < 0x42 means
  dim; terrain and object intensity = value·mult >> 16, capped at 2000.
- Scenario_Lighting 0x005385A0 clamps to 0..1000 and masks by
  DetailLevel (0: ~0x7F, 1: ~0x3F, 2: ~0x1F, 3: none).
- Get_Light_Convert 0x00529590: shade count 27 if r+g+b < 2000, else 53;
  entry 0 is the white (1000, 1000, 1000) convert that 0x00529720 makes
  after the ISO palette is loaded (it also clears every cell's convert).
- LightConvertClass::Update_Colors 0x00538AA0: R' = (int)(r·1000·0.065536);
  shade s scales by (s·2·R')/(N−1) (accumulated), table-0 entries get a
  flat ramp, channels > 254 become 255.
- Result (V): the start terrain of MP02T2 at 640×480 matches ra2ref
  pixel for pixel up to ±1 in the 5-bit channels (diff histogram of
  matching pixels: 112 122 exact, 33 384 off by 1, 1 849 off by one
  5-bit step), except the cells listed below.

Tile variants: CellClass::Tile_Variant 0x004767A0 picks small tiles
(< 5 variants) from the 4×4 table 0x007D2B90 and the rest from an 8×8
pattern 0x00850AA8 that is made once per process (flag 0x00850C47) from
Randomizer::Random(). In ra2ref the pattern therefore depends on the RNG
state of the first game in that process. Resolved in m4.2 part 2: the
pattern comes from the non-critical generator (see "Overlay, terrain
objects, shroud and the start view (m4.2)").

Start view: Start_Scenario's rest 0x0065CDD0 centres the view on
Waypoints[Scen+0x20C] (Scen+0x632 + 4·i) with Z = GetCellFloorHeight
0x0055A280. DisplayClass::Read_INI's SetTacticalPosition(ViewCell) runs
before LocalSize is read and is clamped with the stale size (in the port
it lands off the map). The player's start waypoint is chosen by the
house set-up 0x0065FBB0 (unported, random start "???"); the port stands
in with waypoint 0 (RA2_START_WP on the host). Measured against ra2ref
the exe's view is not exactly on the waypoint: offsets (ref TacPos − port TacPos) (13, 88) px at
waypoint 1 (with the floor Z) and (23, −10) px at waypoint 0 (measured
with Z = 0). Resolved in m4.2 part 2: in a skirmish the exe centres the
view on the player's start units (DisplayClass::Center_Map 0x0049C670),
not on the waypoint.

Scrolling:
- Keyboard 0x005406E0: the arrow keys set/clear 0x00A6EBDC (0x100 left
  dir 6, 0x1000 right 2, 0x01 up 0, 0x10 down 4); MainLoop scrolls 21 px
  per frame (0x007DFB70) while set. (V) ra2ref: an xdotool tap scrolls
  63 px (3 frames); the host script holds a key 150 ms (105 px).
- Scroll 0x006A8B70 moves Target; the tactical AI 0x006A2DD0 clamps it
  and moves Center there.
- Edge scroll 0x00669EC0: distance table [448, 384, 320, 256, 192, 128,
  64, 32, 16], index max(8 − counter, ScrollRate + 1), +1 with the right
  button held, clamped 4..8, × Rules [AudioVisual] ScrollMultiplier; the
  edge zones are 0.16 and 0.21 of the view. Port simplification: leaving
  the edge stops at once and resets the counter; the scroll cursors are
  not ported.

Port-only: Escape ends the game and returns to the main menu (the exe
opens the options menu 0x00623550, not ported yet).

Performance (host build, -O0, 640×480): 580 frames, 309 ms in Render in
total (0.53 ms per frame, mostly shift frames), slowest frame (a complete
redraw of the view) 7 ms. G3 numbers follow with the PowerBook run.

## Overlay, terrain objects, shroud and the start view (m4.2)

Commits 88aeaf8, b1a3e8e and ba485a5 on the m4.2 part 2 branch. Verified
on the host build against ra2ref only (no PowerBook or QEMU run yet).

Start view: in a skirmish, Multiplayer_Start ends with
DisplayClass::Center_Map 0x0049C670. It averages the coordinates of the
player's technos that are not in limbo (or uses the house's start
coordinate when there are none), sets Scen.ViewCell and
AltHomeCell, and calls Set_Tactical_Position. This explains the old
"offset from the waypoint". The waypoint start view in Run_Game is gone.
Port check mode: RA2_VIEW_CENTER=<x>,<y> puts the view centre on a
screen point instead.

Tile variants: the 8×8 pattern 0x00850AA8 is drawn from the
non-critical generator 0x00839218 (about 105 draws after Init_Random,
rejecting a value equal to one of the 8 neighbours). It is made once per
process, so a second game in the same process keeps the pattern. Checked
against ra2ref's table.

Shroud (mode 1): TacticalClass::Draw_Shroud_Alpha 0x006A7820 walks the
visible cells. CellClass::Draw_Shroud (0x00475520, with 0x00474260 and
0x00474510) blits SHROUD.SHP frames into the alpha buffer. The frame
comes from GetOcclusion 0x006A8D40 (dark sides and corners). The tile pass then darkens through the alpha lighting remap.
Mode 2 has no separate pass: 0x006A7E80 is the sparkle pass,
not a shroud edge, so nothing is missing there.

Blitters (b1a3e8e): Bit_Blit/RLE_Blit pass each row's Z and alpha buffer
elements and a Z value to the blitter:
- The Z gradient table 0x007CE168 has 4 entries: {Unused, Round, Step,
  Period, Delta, Fixed}.
- Fixed gradients: Z = ((u16)(Max + BY − y) + zval) / Round · Round.
- The other gradients start from the bottom (q = Period / Step) and step
  Count by Step per row, adding Delta at Period.
- The Z test is strict (z < *zbuf).
- RLE rows use the zero Z adjust table 0x0084EA78. Z shapes (ramps) are
  not ported.
- The exe's RLE_Blit advances the alpha buffer only when a Z buffer is
  present.
- A pixel is lit as Colors[remap[row·256 + abuf] | index], where
  row = clamp(level · 0x105 >> 11) (Alpha_Lighting_Remap 0x0041E3E0).
- New slots: plain 19, 25 and 45; RLE 17, 21 and 34.

Overlays (ba485a5): Draw_Overlays 0x006A7350 starts 4 cells left of and
2 cells above the cell under the rect's corner (leptons clamped to 0).
It walks rows h/15+21 down to 0, w/60+4 cells each, at the corner point
minus 30. The first walk draws the overlays (rect 0x00474EB0); a second
walk draws the shadows (rect 0x00475100).

DrawOverlay 0x004749C0 draws CC_Draw_Shape onto TempSurface with the
cell's LightConvert and flags 0x4E00:

| Overlay kind | Z adjust | Z gradient | Brightness |
|---|---|---|---|
| Wall | −(Level + bridge·4)·15 − 2 | 2 | IntensityNormal |
| Tiberium | −(Level + bridge·4)·15 − 2 | 0 | 1000 |
| Bridge | −(Level + bridge·4)·15 − 2, −15 unless DrawFlat | 0 if DrawFlat, else 2 | IntensityObject |
| Others | −(Level + bridge·4)·15 − 2, −15 unless DrawFlat | 0 if DrawFlat, else 2 | IntensityTerrain |

- Bridge cells step the frame by the table at
  [(y & 3) << 2 | (x & 3)] when the data is 0 or 9.
- Overlays 0xA7 and 0xB2 are not drawn.
- The shadow 0x00474830 uses frame count / 2 + data, flags 0x4601 and
  brightness 1000.
- Image offset (0x00475440 with 0x005DC050):
  - Base Y: −12 for tiberium, walls, 0x7E and crates; then −1 on rails
    and −1 for overlay 0x7E.
  - Bridges: −16, and a further −15 for data 9..17.
  - Overlay 0xEF (not a bridge): −15.
  - Then x = 30, and y += TacticalRect.Y − Level·15 + 15.

Tiberium images (TiberiumClass Read_INI 0x006E8D30, Read_All 0x006E8FF0,
GetTiberiumType 0x005DC0B0):

| Image= | First overlay slot | Images |
|---|---|---|
| default, 0, 1 | 102 | 12 flat, 8 slope |
| 2 | 27 | 12 flat, no slopes |
| 3 | 127 | 12 flat, 8 slope |
| 4 | 147 | 12 flat, 8 slope |
| −1 | none | none |

The frame is OverlayTypes[(y·x) % 12 + base]. On a slope it is
OverlayTypes[(y·x) % 2 + (slope − 1)·2 + base + 12].

Smudges: [Smudge] is read by 0x006877F0, after the object readers in
0x0065EB40. Each entry is "TYPE,x,y[,flag]", and a non-zero flag skips
the entry. The exe makes a SmudgeClass object whose Mark (0x00687750)
places the type through 0x00688B40: SmudgeTypeIndex goes to cell +0x48,
and SmudgeData = row·Width + column. The port stamps the cells
directly. MP02T2: 55 placed.

Terrain objects: done, see "Terrain objects (TerrainClass, Phase 4 exit)".

Comparison with ra2ref (host build, same RA2_SEED and RA2_AI_COUNTRY,
tactical area only, units masked):

| Size | Seed | AI | Masks | Picture compared | Match | Notes |
|---|---|---|---|---|---|---|
| 640×480 | 0x01656888 | Confederation | 13 | 79.6% | 100.00% | |
| 800×600 | 0x019FED45 | Arabs | | 86.2% | 100.00% | |
| 800×600 | 0x01A40EF8 | French | | 87.1% | 100.00% | |
| 800×600 | 0x01B20756 | French | 11 | 86.9% | 100.00% | the ore field around the start units in view |

The reference shot taken about 15 s later differs only where its units
have moved (97.6%). Moving ra2ref's view by poking Center/Target/TacPos
(+0xD64/+0xD74/+0xB0) does not redraw it, so the port's start view is
the comparison point.
## Houses and start units (m4.4)

The houses, the start set-up and the map's objects of a skirmish, read
from game.exe 1.006 (decompiled, checked against the disassembly) and
compared with a ra2ref dump (MP02T2 "Insel des Krieges (2)", default
skirmish, seed 0x012CD17B; winedbg read of the house and object vectors
at frame 2276). (V) = the port's check log gives the same values.

- The game's random generator is the scenario's Randomizer (Scen
  +0x218): an R250 table (250 words, indices 0 and 103), seeded by a
  psdes mix of the seed and the index (4 rounds, constants
  0xBAA96887/0x1E17D32C/0x03BCDC3C/0x0F33D1B2 and
  0x4B0F3B58/0xE874F0C3/0x6955C5A6/0x55A7CA46). Random() xors two table
  words and returns 0 while disabled; RandomRanged masks to the range's
  bit width and retries above it. Port: RA2/Random.cpp. (V)
- The seed: Init_Random (0x00515710, called at 0x005141D2 in Select_Game
  case 0xB before Start_Scenario) takes GetTickCount() and stores it at
  0x00A40D3C; it seeds the scenario generator and the non-critical one
  (0x00839218). A test reads 0x00A40D3C of the reference with winedbg
  and starts the port with `RA2_SEED=<value>` (decimal or 0x hex); the
  port logs "Init_Random: seed ...". The random countries and colours
  (0x00672BB0) are drawn before the seed, so they are not part of the
  game's stream; the port's `RA2_AI_COUNTRY=<name>` fixes the first
  computer player's country for a comparison.
- The draw stream of a skirmish load (every load-time consumer;
  overlays and the tile variants draw nothing from it): the house
  constructors (0x004E18C0, one RandomRanged(450, 1800) each for the AI
  timer, scaled by [AI] AttackDelay and truncated; the first house
  retries once: draws 0..4), the [Units] and [Structures] constructors
  (TechnoClass 0x006C0CD0 draws one Random() at 0x006C12AA into +0x320:
  draws 5..34), the first start cell (35), the base unit's constructor
  (36), then per start unit its constructor, one scatter direction, and
  for infantry the spot order Random(0,3). (V: draws 0..66 of the
  player's units, AI timers 833/290/229/411)
- Houses (0x0065FBB0, at the end of ScenarioClass::Read_INI): the human
  nodes in ascending colour order (IniName "<human player>", IsHuman, the
  money from the session, colour scheme 0x006715D0 table
  {3,11,21,29,13,25,17,15,5}, the first node is PlayerPtr with +0x135,
  TechLevel 0x007D88D8, IQ 1); the computer slots (IniName "Computer",
  UI name TXT_COMPUTER, IQ from the slot); then Neutral and Special with
  the "LightGrey" scheme of 53 shades. HouseClass +0x130 is the type's
  side only for 0 and 1, else -1. (V)
- Alliances: 0x004E5660 sets +0x5674 (the ally mask) and, while
  0x00A40774 (ScenarioInit in YRpp, ScenarioLoading in the port; the
  port's ScenarioInit is 0x00A40D13) is non-zero, +0x120.
  Can_Ally 0x004EC4E0 refuses a house of the "Civilian" side in a
  multiplayer game, allows anything while loading, otherwise refuses an
  alliance that would leave no enemy. Multiplayer_Start (0x0065E8C0)
  runs with 0x00A40774 = 0, so of the Special alliances only
  Special→player and Neutral→Special pass. The reference dump at frame
  2276 shows more bits (+0x5674 8/8/0xA/3, +0x120 9/0xA/0xC/0xB): later
  code adds them (open; the dump is not at load time).
  Read_Scenario_Data ends with 0x00A40774 = (its value) - 1, so it is -1
  during the game.
- Start positions (MPGameModeClass vtable +0x6C, 0x005B7C00): the
  consecutive valid waypoints 0..7 (0x0065FFF0); the first non-passive
  house takes RandomRanged(0, n-1), every later one the free waypoint
  with the greatest sum of (short)trunc(Fast_Sqrt) distances to the taken
  ones (the first wins ties); StartCoord = cell*256+128, z 0. (V)
- Start units (0x005B7CE0): the owner mask of the non-passive houses;
  the average Cost of the unit types (AllowedToStartInMultiplayer,
  default true at 0x006D9B40; Owner in the mask; TechLevel <= 10; not a
  BaseUnit) and the infantry types, rounded, times UnitCount, is each
  house's budget (4750 with Americans and Arabs: MTNK, HTNK, E1, E2).
  Per house the base unit (0x005B7F90: the first [General] BaseUnit
  whose Owner has the country's bit; Unlimbo at StartCoord, else
  scatter from distance 1), then 0x005B8060: while budget > 0 (20
  failures allowed) a random vehicle while the budget is above a third
  of the start budget, else random infantry, placed by Scatter_Unlimbo
  from distance 4; mission Guard (5) for a human house, Area Guard (0xB)
  for the computer. Finally RandomRanged(0, 0xFFFF) is logged ("Finished
  unit generation"). (V: the player's AMCV, 5 MTNK and 7 E1 on the
  reference's cells and spots; the computer's 4 HTNK and 12 E2 match in
  type and count, the reference had moved them by frame 2276)
- Scatter_Unlimbo (0x00660B60): the cell itself when it is legal and has
  no techno (or infantry joins infantry); else for distance start..31 a
  RandomRanged(0,7) direction and two passes over the eight directions
  (0 north (-Y), clockwise), clamped to the cell array; the second pass
  moves the cell by RandomRanged(0,1) in X and then Y, the sign from
  RandomRanged(0,99) < 50; the original cell is skipped; Unlimbo at the
  centre on the floor with facing 0.
- Infantry spots (0x004764B0): the coordinate's spot (0 within 60
  leptons of the centre, else the quadrant 1..4); spot 0 takes one of
  the orders 0x007D2B80 by Random(0,3), a taken spot the order at
  0x007D2B6C; spots 0 and 1 are never chosen, so three infantry share a
  cell; a unit in the cell means no room. Offsets 0x00850E50: (128,128),
  (64,64), (192,64), (64,192), (192,192). (V)
- Map objects (0x0065EB40 order: [Units] 0x00706AE0, [Aircraft]
  0x0041A840, [Infantry] 0x00506960, [Structures] 0x0044AB80; field lists
  in re/formats/map.md terms: house, type, health, x, y, ...). Strength =
  trunc(health * type strength / 256), max when within 3 of it, at least
  1. A multiplayer game skips the player's own [Structures] entries and
  gives the non-human objects Enter_Idle_Mode instead of the map's
  mission. (V: 5 neutral vehicles, 25 neutral buildings, z 832)
- Unlimbo (ObjectClass 0x005D3890, TechnoClass 0x006C4610, Infantry
  0x00504FD0): refused out of limbo or when the cell refuses (only while
  0x00A40774 is 0); the type's coordinate fix-up (vtable +0x6C: units and
  infantry at least the floor, buildings on it); Mark down (the
  occupation bits: 1 << spot for infantry, 0x20 units, 0x40 buildings;
  buildings at the tail of the cell's object list), the layer (ground
  layer sorted by Sort_Y = X + Y of the render coordinate), then Look:
  Sight_From (0x00549C50) for the player and allies, sight clamped to 10,
  centre moved by AdjustForZ (0x006A2970) / 30 cells, the diamond inside
  MapSize, the ring tables, then RevealArea3 (0x0054A550) at sight+3
  (clamped 3..11) for the shroud edge mask (the frame table 0x007AC3BC
  not ported: the port keeps the 8-neighbour mask).
- Check mode: `RA2_START_CHECK=1` logs every house (type, IniName,
  human/player, IQ, tech, money, side, colour and scheme, start cell,
  both alliance masks, AI timer), every object (type, house, cell, spot,
  z, strength, mission, facing, the +0x320 value and its draw index,
  sight, layer), the layer and logic counts and the revealed cells
  ("Check:" lines). The revealed count (465 on MP02T2 with the default
  units) is not compared with the reference yet.

## Drawing objects (m4.4/m4.5)

V = verified (disassembly, data, host comparison), I = inferred. Port:
`RA2/Objdraw.cpp` (layer pass, Render, Draw_Object, the unit voxel draw
and cache, the Draw_It of units, infantry and buildings, Object_Blit) and
`RA2/ColorScheme.cpp`.

- Colour schemes (ColorScheme 0x33C bytes, list 0x00AB6EFC):
  Read_Colors 0x00647E60 makes per [Colors] entry the scheme with 1 and
  with 53 shades (FindByName 0x00663CA0: name strcmpi and shade count,
  else new and retry), so entry k gives the indices 2k and 2k+1. The
  constructor 0x006639F0 strdups the name, keeps HSV, writes ten ints at
  +0x314 (0x10, 0xF, 0x19, 0x18, 0x16, 0x10, 0x13, 0x10, 0x10, 0x15; no
  reader found) and sets ID = the count after the add (1-based). 0x00663690
  copies the unit palette 0x00838A10 and writes entries 16..31: H kept,
  S' = ftol(Fast_Sin(0.8727 + 0.04654 i) * S), V' = ftol(Fast_Cos(a) * V)
  with a = 0.3491 + 0.08145 i, a = pi/16 for i = 0; HSV to RGB is
  0x004FF050; then LightConvertClass(dest, 0x00837E10, primary, 1000,
  1000, 1000, 0, table 0x007F264C, shades). Init_Theater 0x00519E70
  rebuilds every scheme's convert (0x00663B40) after UNIT<theater>.PAL.
  Techno vtable +0x1CC (0x006D1480) returns the type's custom palette
  convert (+0xB8C) or the house scheme's +0x30C. (V)
- Layer pass 0x006A93F0 (Render mode 2, argument 1): clears +0x85, then
  per layer 0..4 (0x00852578, stride 0x18) and object: techno feet
  (AbstractFlags +0x14 bit 2) when Coords_To_Screen(Center_Coord) - TacPos
  lies in (-0x169, W+0x168] x (-0xB5, H+0xB4] of TacticalView (the fog
  test is skipped for feet): DrawBehind (+0x104), Render (+0xFC, force);
  other technos when Coord lies in the view's lepton box (IsoMatrix of
  TacPos + (W/2, -H), (2W, H/2), (-W, H/2), widths doubled): DrawBehind,
  DrawExtras (+0x108) when the client point is visible, Render. Anims,
  terrain and the rest have their own branches; after layer 2 a pass over
  the buildings draws the primary factory marker (0x0043B660); a last
  pass draws DrawExtras of every marked techno. At rest without a
  selection DrawBehind/DrawExtras draw nothing. (V)
- ObjectClass::Render 0x005D34E0: limbo returns; point =
  CoordsToClient(Render_Coord +0xA8); not visible returns (except RTTI
  0x18); the rect is TacticalRect intersected; Draw_It (+0x10C).
  BuildingClass::Render 0x0043A200 tests the building's dimension rect
  instead and draws whatever CoordsToClient says. Building Render_Coord
  0x00453C70 = Coord - (128, 128); Center_Coord 0x00444080 = Coord +
  (w-1, h-1) * 128 of the foundation. (V)
- UnitClass::Draw_It 0x00700E70: intensity = the cell's +0x10A (-500 with
  cell flag 0x10000) + Rules +0x1418 (ExtraUnitLight * 1000, 200);
  Voxel=no goes to 0x007005B0 (SHP), else 0x006FF690. (V)
- 0x006FF690 draws every part into the 256x256 8-bit staging surface
  0x00AD0604 at (128, 128) (convert 0x00AD0608 over the theater palette,
  plain flags) and unions a dirty rect (0x00AD0490). Body matrix = camera
  (0x00AF77A8) * locomotor Draw_Matrix: DriveLocomotion 0x004A0050 at rest
  = ramp matrix (0x00718D60) * LocomotionClass::Draw_Matrix 0x0053D030 =
  RotateZ((f32 - 8) * -pi/16), f32 = ((dir >> 10) + 1) >> 1 & 31 of the
  facing at +0x2E0. Key = (ramp * 64 ... ) << 5 | f32, << 5 | HVA frame.
  Turret: T = M; TranslateX(TurretOffset * 0x00AD04E0) (= 1 /
  (Fast_Sqrt(2 * 256^2) / 60), post-multiplied); RotateZ(A(+0x2F8) -
  A(+0x2E0)) (turret minus body); barrel B = T; Translate(-t);
  RotateY(-A(+0x2C8)); Translate(t) with t = T's translation; barrel
  before the turret unless ((turret >> 13) + 1) >> 1 & 3 is 1 or 2. Then
  0x006FF3E0 blits the dirty rect to the logic page at point - 128
  through ColorSchemes[house]->LightConvert with SelectPlainBlitter(0x2800
  ZRead|Alpha; 0x2802/0x2804/0x280A/0x280C for the visual characters),
  Z adjust vtable +0x2C0, gradient +0x2C4, brightness = intensity. (V)
- The barrel facing +0x2C8 is 0 after the Techno constructor (0x004B89F0
  ROT 3), which through the formula pitches the barrel by -pi/2; the
  reference shows level barrels at rest, so something sets it to 0x4000
  before the first draw (I; the port uses pitch 0, verified visually). 
- Shadow (0x004C9A40 -> 0x006D21E0 -> 0x006D2810, only when the
  locomotor's Is_To_Have_Shadow, Drive 0x0053D4E0 = 1): Shadow_Matrix
  0x004A0500 -> 0x0053D0D0 = ramp matrix of the cell's +0x11C * RotateZ
  of the body; the section ShadowIndex at HVA frame 0, scaled 0.5 with
  type +0xB46; the staging surface is the mask (no shadow where the unit
  is); cached per type (+0x23C) unless DisableShadowCache; blitted
  Darken|ZRead (0x2001) at 1000. Ground units' Shadow_Point 0x0053D1C0 =
  (0, Adjust_For_Z(height)). (V)
- Voxel cache 0x006D1D00: flags (0x2000|0x800) & ~arg; key -1 without a
  cache or with DisableVoxelCache (+0xB5A); per type part a sorted (key,
  image) vector (+0x214 body, +0x228 turret, +0x250 barrel, +0x23C
  shadow), binary search 0x006D9850, hit drawn by 0x006D29D0, miss
  rendered (0x006D24E0) and stored in the arena 0x0069A1D0. The port
  keeps the images in a hash keyed by type, part and the explicit inputs
  (ramp, facings, frame). (V for the exe, port design I)
- TechnoClass::Draw_Object 0x006D1510 (vtable +0x494; Foot 0x0041B490):
  (shape, frame, point, window, rotation, scale, Z adjust, Z gradient,
  bool, brightness, Z shape, frame, x, y). Flags: visual characters as
  above, |0x2000 ZRead, |0x800 Alpha, |0x600 centre; convert vtable +0x1CC
  (TerrainPalette buildings: the cell's light convert +0x34 and its
  +0x10C intensity). Units and infantry on the ground add vtable +0x2C0
  to the Z adjust; the main frame is drawn with Z adjust - 2, then (unless
  type +0xB48 NoShadow, +0xBB0/+0xBB1, height > 0 or the staging case)
  the shadow frame frame + count/2 with (flags & ~6) | 0x601, Z adjust
  -Adjust_For_Z(z) - 4, gradient 0, brightness 1000. (V)
- Z adjust (vtable +0x2C0): Techno 0x006CFEA0 = -Adjust_For_Z(z) - 1 on
  flat ground (-2 or the cliff constant next to cliffs, -3/-14 for
  special cases); Building 0x0043B7A0 = -Adjust_For_Z(z) (+ type +0xF70
  with +0x135F). Gradient: Foot 0x004C9A10 = the locomotor's (Drive/Walk
  2), Building 0x00453B70 = 2. Bit_Blit's Z (0x00434B40, table 0x007CE168
  of six ints): gradient 2 counts from the clipped rect's bottom row,
  value ((u16)(Max + BoundsY - bottom) + adjust) / 3 * 3 - h / 3, one more
  every three rows down; the others from the top row, gradient 0 one less
  per row. The Z read blitters draw where value < buffer. (V)
- Alpha blitters (BlitTransXlatAlphaZRead 0x00488870, RLE 0x0048B0C0):
  level = min(max(brightness, 0) * 0x105 >> 11, 0xFE), shade =
  table0x0041E3E0[level][abuffer], pixel = full tables[shade | index]. (V)
- InfantryClass::Draw_It 0x00500550 on the ground: intensity = cell +0x10A
  (-500 with 0x10000) + Rules +0x141C (ExtraInfantryLight, 200); frame
  0x00500350 = Sequence[+0x5AC or Ready; 16 in water].Start + (stage
  +0xE0 % count) + 0x007A33F4[f32 of +0x2E0] * FacingMultiplier; Draw_Object
  with Z adjust -10 (0x007DAEB8), gradient 2. (V)
- BuildingClass::Draw_It 0x0043A5E0: image vtable +0x68 (buildup while
  BState 0), frame 0x0043BE20 (stage; 1 at or below ConditionYellow),
  capped at count/2; Z adjust = NormalZAdjust +0x11D4 - Adjust_For_Z(z),
  gradient 2, intensity = cell +0x10A + ExtraLight +0x11FC, Z shape
  0x0085029C at (0xC6, 0x1BE) + ZShapePointMove - AdjustForZShapeMove of
  the foundation (none for foundations wider than 7); then the bib
  (+0x11CC, Z adjust -1 - Adjust_For_Z(z), gradient 0); walls, gates and
  the roof/door anims have their own branches. The active animations are
  AnimClass objects. (V)
- The civilian buildings of the default map (CAMIAM02, CATEXS06, ...) are
  NewTheater=yes and DemandLoad=yes: Init leaves their shape 0 and
  BuildingTypeClass vf27 0x00458CE0 (the image getter) reads ImageName
  (+0x13EB, e.g. CTMIAM02.SHP) with CCFileClass/ReadWholeFile on the first
  call, else the name with 'G' as the second letter, and sets
  ImageAllocated (+0xA8). (V; port 10ea639, checked on the host by eye.)

## Uninitialized members and the pooled allocator (Phase 4)

2026-11-29: phase4-terrain crashed at random on the PowerBook G3 (once at
the first object draw, once while scrolling) and never in QEMU or on the
host. Cause: `BuildingTypeClass` never set `BibShape`, `SpecialZOverlay`
and `UnderRoofDoorAnim` when the art had no entry, and `BuildingClass::
Draw_It` read the garbage pointer as a shape. On the Mac,
`Platform/mac_alloc.cpp` hands back freed blocks unchanged, so a type
object gets whatever the last owner left there. glibc and QEMU's fresh
memory are mostly zero, so the bug did not show there. `tools/host_run.sh --asan`
(AddressSanitizer, 32-bit) fills every new block with 0xBE
(`ASAN_OPTIONS=detect_leaks=0:halt_on_error=1:alloc_dealloc_mismatch=0:max_malloc_fill_size=16777216`)
and found it at once. phase4-terrain and phase4-objects then run clean.
`alloc_dealloc_mismatch=0` is needed because the port mixes new and
delete[] for buffers, as the exe does; the pool treats both the same.
Rule: every constructor initializes every member, and new code runs
under --asan before it goes to the hardware.

## Terrain objects (TerrainClass, Phase 4 exit)

Port: `RA2/Terrain.cpp` (TerrainClass 0x007AD3CC, 200 bytes, an
ObjectClass with a StageClass at +0x98). V = disassembly/decompile and the
ra2ref comparison below.

- [Terrain] 0x006E4260 runs in 0x0065EB40 after the overlays and their
  Recalc_Attributes, before 0x00711280 .. 0x00630A00 and the [Units]
  reader. Key = cell number (x + y * 1000; x + y * 128 before
  NewINIFormat 4), value = the type through TerrainTypeClass Find_Or_Make
  0x006E5A20; an empty value is skipped. MP02T2 has 206 objects, MP06T2
  267. (V)
- Constructor 0x006E33D0: Stage 0, Type +0xB0, +0xB4/+0xB5 0, Strength
  = type Strength (+0xA0); unless the cell is 0x00AC0368 (invalid) it
  Unlimbos at the cell centre, z 0; a failed Unlimbo calls UnInit
  (the port keeps the object in limbo). Then it joins the terrain vector
  0x00A40944 (count 0x00A40950) and the unique-ID list 0x00ABFF58. No
  draw of the scenario generator. (V)
- TerrainTypeClass vtable +0x6C 0x006E5850 raises z to the cell's floor.
  Unlimbo 0x006E47D0: ObjectClass::Unlimbo, then each of the 8 neighbour
  cells (0x00851A70) counts +0x122 up (vf34 0x006E4120 counts it down);
  +0xC0/+0xC4 = Coords_To_Client(Render_Coord) + TacPos (the screen
  point); SpawnsTiberium clears the cell's overlay (+0x44 = -1, +0x11E 0).
  Mark 0x006E37E0 = ObjectClass::Mark + Place_Down/Pick_Up; occupation
  bits 0x006E38F0/0x006E3850: TemperateOccupationBits (SnowOccupationBits
  when Scen +0x838 is 1, snow) bits 1/2/4 -> cell +0x124 bits 4/8/0x10 (the
  infantry spots 2..4: units then refuse the cell, infantry when all three
  are set). (V)
- Objects live in the ground layer (0x008525A8 = DisplayClass layer 2,
  sorted by Sort_Y). Draw_Terrain_Objects 0x006A9E10 (force, rect, rect)
  is called by 0x006A4350 in Render mode 1 for the dirty cells, the
  redraw rects, and the whole view or the two strips that scrolled in; it
  walks the ground layer from the last object to the first, takes RTTI
  0x24, active (+0x7D, vtable +0x44), not animated (type +0x283) and not
  falling (+0xB5), and calls Render (+0xFC) when the redraw rect (+0x124)
  plus TacticalRect.XY meets the rect. Animated/falling terrain is drawn
  by the layer pass 0x006A93F0 (coordinate in the view's lepton box, not
  fogged 0x005683C0) through the same Render. (V)
- Render 0x006E4430: draws when 0x00A40D13 is set, 0x00B263D8 is 0, or
  (force or redraw +0x75) and down and not in limbo; clip = rect ∩
  TacticalRect; the redraw rect must meet it; point = Coords_To_Client
  (Render_Coord), moved by TacticalRect.XY - clip.XY when the clip starts
  further right/down (so the point is window-relative); Draw_It. (V)
- Redraw rect 0x006E4910: the union of frame 0 and the shadow frame
  (count / 2) of the image (vtable +0x68 -> type +0x9C), as the exe
  computes it (+1 when the second frame sticks out right or down), moved
  by -(width/2, height/2) and the kept screen point - TacPos. (V)
- Draw_It 0x006E3990: frame = Stage for animated types, Stage + +0xB5
  while falling, else 1 when Strength < 2 (the damaged frame), else 0.
  Convert = the cell's light convert (made with 0x004790F0 if none),
  brightness = the cell's IntensityTerrain (+0x10C); ore mines
  (SpawnsTiberium) take the convert 0x008323BC (= 0x008323B4, made by
  Init_Game 0x00511C0F from UNITSNO.PAL with 53 shades; the port makes it
  on first use), IntensityNormal (+0x10A) and y - 16. CC_Draw_Shape on
  TempSurface: flags 0x4E00 (Z read/write, alpha, centred) or 0x2E00 (Z
  read only) for animated/falling ones, Z adjust -Adjust_For_Z(Coord.Z) -
  12 (vtable +0x1B8 returns Coord.Z), gradient 2; then, since 0x007D88D5 is
  1 (static data), the shadow frame count / 2 + frame with flags | 1
  through the cell's convert, Z adjust -Adjust_For_Z - 3, gradient 0,
  brightness 1000. (V)
- The AI vf17 0x006E3F10 (not ported, Phase 5): an animated type with no
  animation running starts one when Random() % 1000000 * K is below
  AnimationProbability; this draws from the scenario generator every
  frame per ore mine, so it matters for the frame CRC. Ore mines spread
  tiberium at the middle frame (CellClass::SpreadTiberium); a falling tree
  calls vtable +0xF0 (delete) at its last frame.

## Phase 4 exit comparison (2026-11-29)

Host build (main a4c3a2f + this work) against ra2ref, whole screen
(tactical view, sidebar, command bar), units not masked. Map MP06T2
("second in the map list", roads, cliffs, trees around both starts;
ra2ref's ra2.ini [Skirmish] ScenIndex=1), seed read from ra2ref
(0x00A40D3C with winedbg after the shots: attaching froze the reference's
window, so read it last), the computer player fixed (ra2ref: Slot01=6,5,4,
Africans; port: RA2_AI_COUNTRY), shots 12 s (port) / 27 s (ref) after
the game loop starts, pointer parked at the bottom right.
Scrolled views: the keyboard step differs in time (ra2ref 63 px per
xdotool tap, the host's 150 ms key 105 px) and edge scrolling as well, so
the scrolled pictures are aligned on the tactical area first (best
shift, then the overlap compared); the rest of the screen unshifted.

| Size | Seed | Shot | Picture | Match | Remaining |
|---|---|---|---|---|---|
| 640x480 | 0x01D1B1A1 | start | whole screen | 99.34 % | infantry 3 groups (1 883 px), ref pointer 120 px, power bar 22 px |
| 640x480 | 0x01D1B1A1 | Left, Up (shift 0/63) | tactical overlap 472x385 | 99.37 % | infantry 2 groups |
| 640x480 | 0x01D1B1A1 | right edge (shift 63/63) | tactical overlap 409x385 | 99.13 % | infantry 3 groups |
| 640x480 | | both scrolls | sidebar + command bar | 99.85 % | pointer, power bar |
| 800x600 | 0x01D494A0 | start | whole screen | 99.59 % | infantry 3 groups, pointer 117 px, power bar 22 px, 1 tile px |
| 800x600 | 0x01D494A0 | Left, Up (shift 0/63) | tactical overlap 632x505 | 99.41 % | infantry 3 groups, 1 px |
| 800x600 | 0x01D494A0 | right edge (shift 196/63) | tactical overlap 436x505 | 99.16 % | infantry 3 groups, 1 px |
| 800x600 | | both scrolls | sidebar + command bar | 99.89 % | pointer, power bar |
| 640x480 | 0x01CCBA27 | start (earlier run, 2 s after start) | whole screen | 99.26 % | as above, credits counter still counting (8723 vs 10000) |

Terrain, trees with shadows, cliffs, roads, the shroud edge, the MCV and
all tanks (the shroud and the units after scrolling too) match pixel for
pixel. Every remaining difference, by class:
- Infantry facing (game logic, Phase 5): the reference's GIs turn after
  Unlimbo ("Drawing objects (m4.4/m4.5)"); same cells and spots.
- The pointer (input/cursor, m4.6 open): the reference draws the game's
  MOUSE.SHP pointer; the port's MouseClass::Set_Default_Mouse 0x0059F060
  and the in-game pointer are not ported, the port draws none.
- Power bar top segment (sidebar logic, m4.3 open): the reference's
  PowerClass::AI (0x0061CC30) animates the bar from the house's power;
  the port draws the initial state.
- Credits counter (timing): the tab counts up to the money; a shot 2 s
  after the start catches it at 8723, after 12 s it shows 10000 as in the
  reference.
- One tile pixel at 800x600 (264,433 at the start; the same pixel after
  the scrolls): (115,113,107) in ra2ref, (115,121,123) in the port; not
  traced (a single pixel of a TMP extra image or the alpha remap).
- Not reproduced on MP06T2: the MCV 90 % / tank 93 % of the m4.5 notes
  (MP02T2, seed 0x012CD17B); here the MCV and all five tanks match at
  both sizes. That seed cannot be forced in the reference, so the MP02T2
  case stays open.

### Which map the scripts get (2026-11-30)

The multiplayer map list (Session +0x640) is filled in file order:
MISSIONS.PKT's [MultiMaps] first (MP02T2, MP06T2, MP11T2, MP08T2, ...;
137 maps), then other *.PKT files, then each *.mmx pack's PKT
(FindFirstFile order, sorted on NTFS, HFS and the host; 40 packs, 177
maps in all). The map dialog (0x6B) lists the maps the game mode allows
in that order, unsorted, and Select_Map_Item 0x005C7160 selects and
scrolls to the session's map (LB_SETTOPINDEX), which the skirmish set-up
takes from ra2.ini [Skirmish] ScenIndex (an index into the whole list).
So the scripts' click on the dialog's second row (320,155) picks the map
after the saved one: MP06T2 only from ScenIndex=0. The game saves
ScenIndex (index 1 after MP06T2) when it leaves the set-up, so every run
used to change the next run's map (QEMU got MP11T2 from ScenIndex=1
and MP14T2 from an earlier saved index; the host bundle, made before it
had the *.mmx packs, read 137 maps). Since then every runner starts from the
install's ra2.ini with GameMode=1, ScenIndex=0 (tools/autotest_ini.py)
and the scripts check the map read (`expect_log ... Reading scenario:`).
ra2ref's CRC runs start with ScenIndex=1 (MP06T2 as the default map, no
map dialog), the same map.

## Redraw speed on the G3 (after Phase 4, 2026-11-29)

Target from the original: MainLoop 0x0053FBD0 sets the FrameTimer
(0x00839990 start, 0x00839998 rate) to `Options.GameSpeed` in 60 Hz ticks;
campaign games (SessionType 0) force GameSpeed 2 (30 fps), skirmish uses
the ini value (the install's ra2.ini: GameSpeed=1, 60 fps). The port waits
`Frame_Rate_Ticks()` (Conquer.cpp) the same way instead of a fixed 30 fps.
Must-have 30 fps (33 ms), stretch 60 fps (16.7 ms).

Measured with `tests/autotest/perf-tactical.txt` (profile build, MP06T2,
seed 0x01D1B1A1, 640x480, run with `--put <install>/ra2.ini`: the game
saves the chosen map in ra2.ini, so without it every run plays another
map; that made "random" 14 ms object passes that were really offscreen
buildings of another map), report `ra2prof_report.py --segments`.

| Build | still | keys (21 px/frame) | edge | jump |
|---|---|---|---|---|
| Phase 4 exit (5670719) | 8.3 fps, full redraw every frame | — | — | — |
| this work | 49.8 fps (20 ms) | 29.9 fps (33.4 ms) | 36.8 fps | 33.0 fps |

What changed, by size:
- Real bug: TabDataClass::AI called `Flag_To_Redraw(false)` while the
  credits counted; the exe calls MapClass::RedrawSidebar(0) (0x004E09A0),
  which only redraws the sidebar. The port forced a complete tactical
  redraw (76-81 ms) on every frame of the count-up. `GScreenClass::
  Redraw_Sidebar` now; RedrawSidebar's call 0x0055ACC0 is still unported
  (logged once).
- Present: DSurface::Copy_From to the primary (Blit_Display, Blit_Sidebar)
  compares against the primary and copies only the changed span of each
  row (`RA2DDrawCopyChanged`, ddraw.cpp); bands of changed rows become the
  dirty list for CopyBits. CopyBits RAM→VRAM is already the cheapest
  present (Siedler 4 PPC), so presenting fewer pixels is the only lever.
- Scroll: mode 0 shifts the composite and the tile surface in one pass
  (Shift_Both, Tactical.cpp), and mode 1 then copies only the new strips
  from Tile to Composite instead of the whole 472x448 view. Host shots
  are pixel-identical to the full-copy build (five scroll shots).
- Objects: Object_Draw_Shape rejects frames outside the window first, and
  Object_Blit reads RLE (format 3) rows in place, skipping to the first
  visible row and column (no Unpack_RLE into a buffer): layers 12 → 8.6 ms
  with many buildings on screen.
- Tiles: the diamond loops split rows at the Z/alpha ring buffer end
  (one wrap test per run); BlitPlain copies with RA2CopyPixels (dcbz).

Still frame now (ms): tcopy 5.5 (the whole tactical view restored from
Tile to erase last frame's objects), doblit 6.6, drawit 3.7, layers 3.3,
present 0.25. Scroll frame: scroll 8.4, tcopy 1.3, doblit 6.6, drawit
3.7, present 4.9. Next levers toward 60 fps: restore only the rectangles
objects were drawn into (tcopy), and avoid comparing the unchanged
sidebar every frame (doblit).

## Combat: weapons, damage, bullets, anims (m5.3)

Reconstructed from game.exe 1.006 (disassembly and decompiler, facts
only); port files `RA2/Combat.cpp` (Modify_Damage, Explosion_Damage,
Combat_Anim, the ballistic helpers, Fast_Atan2/Fast_Acos, removal,
the temporary harness), `RA2/Bullet.cpp`, `RA2/Anim.cpp`, the m5.3
blocks of `Object.cpp`, `Techno.cpp`, `Unit.cpp`, `Infantry.cpp`,
`Building.cpp`, `Objdraw.cpp` and `Facing.h`. (V) = checked as noted.

- **The game's x87 rounds toward zero.** The exe's `_ftol` (0x0077F110)
  compares the control word with 0x007D8964 (0x0E7F) and, if different,
  loads it and does not restore it. After the first float-to-int
  conversion of the run every x87 operation of the game is 53-bit
  precision, round toward zero. Port: `Combat_Chop` (Combat.h) sets
  `FE_TOWARDZERO` for the combat frame (Combat_Logic_AI); the combat
  files are compiled with `-ffp-contract=off -frounding-math` (SSE2
  doubles on the host). (V: x86 oracle, Modify_Damage 20000 random and
  rules.ini cases equal with chop, ~2 % differ with round-to-nearest,
  e.g. 90 x 1.2 = 107 in the game; `tools/x86oracle/test_modify_damage.py`.)
  Other phases' float code (Matrix3d tables, Adjust_For_Z) already
  assumed truncation; any further game logic with floats (movement,
  AI) needs the same rounding.
- Modify_Damage 0x0047E1C0 (__fastcall damage, warhead; armor,
  distance): CellSpread (+0x124) and PercentAtMax (+0x12C) are floats;
  damage <0 heals only within 8 leptons; atMax = float(damage x PAM);
  spread = ftol(CellSpread x 256); if atMax != damage and spread != 0:
  ftol((damage - atMax) x (spread - distance) / spread + atMax); then
  max(0); ftol(x Verses[armor]) (doubles at +0xA0); clamp MaxDamage
  (Rules +0x1330). MinDamage is read but unused. A set bit 0x20 of the
  byte at [0x00A3D290] returns 0 (not ported). (V oracle)
- Explosion_Damage 0x0047E2C0: the cells of the sight rings up to
  ftol(CellSpread + 0.99) (0x007A5908), every object in each cell (the
  bridge list over a bridge), no de-duplication; distance to a building
  0 in its own cell (or height - 2 levels), else to the cell centre;
  to others the 3D distance to Target_Coord; then ReceiveDamage on each
  live object within spread. Ported for ground objects; aircraft, iron
  curtain, walls, tiberium, Rocker, bridges, barrels and the warhead's
  particles are not. The ring order within a ring may differ from the
  exe's (Ring_Offsets, Map.cpp).
- ReceiveDamage chain (vtable +0x158): Object 0x005D3D20 (Immune,
  Modify_Damage unless forced, heal, results 1 hit / 2 half / 3 red /
  4 destroyed, Record_The_Kill, detach), Techno 0x006CDC40 (damage /
  (house Armor x ArmorBias), veteran / VeteranArmor, at least 1; death:
  sounds, debris, explosion; damage particle systems at ConditionYellow
  draw Scen.Random_Ranged: not ported), Unit 0x006FCA30 / Explode
  0x006FD3A0 (Explosion[Random() % n], DestroyAnim[Random() % n], crew
  escape Random_Ranged(0, 0x7FFFFFFE) x 4.6566e-10 < CrewEscape),
  Infantry 0x004FFB70 (ProneDamage, InfDeath 1 DIE1, 2 DIE2, 3
  InfantryExplode, 4 FlamingInfantry, 6 HeadPop, 7 Nuked; DeathAnims
  first), Building 0x0043EE70 (Sparky fire anims, destruction 0x0043E270
  with many draws: partial).
- Fire 0x006CA890: target coordinate, FireCoord 0x006C1830 (the FLH
  turned by dir32 of the weapon facing: Translate(TurretOffset),
  RotateZ((d32 - 8) x -pi/16), Translate(F, ±L by burst, H)), damage x
  house firepower x FirepowerBias (veteran: x VeteranCombat; weapon flags
  +0x10C/+0x105 force 0), speed 0x00733F70 (ROT: Speed=, else
  ftol(Fast_Sqrt(dist x Gravity x 1.2))), Create_Bullet 0x00463990, the
  launch vector (direction from Fast_Atan2 for ROT 0, Ballistic_Pitch
  0x0047F8B0 for Arcing, the pitch of steep shots), MoveTo, BurstIndex,
  GetROF 0x006C9C00 (burst: Random_Ranged(3,5); else ROF +
  Random_Ranged(0,2), veteran x VeteranROF), the muzzle anim (eight
  facings or the first), Report by the techno's +0x320 value.
- GetFireError: Techno 0x006C9260 (REARM, AMMO, ILLEGAL by Verses,
  RANGE via IsCloseEnough 0x006C4BB0), Unit 0x00704C00 adds the facing
  check (|turret or body - DirTo| > (ROT ? 16 : 8) << 8 → FACING),
  Infantry 0x00503A60 none, Building 0x004443B0 the turret.
- BulletClass (0x148 bytes, heap 0x00A40CE8): MoveTo 0x004616B0 (Inviso
  shots are placed on the target at once and detonate on the next AI),
  AI 0x0045F710 (gravity per frame, Floater half; detonation in the
  target's cell below 2 levels, near an enemy techno, on the ground;
  off the map removed), Explode 0x00461DE0 / Detonate 0x00462110
  (Explosion_Damage, Inviso anim scattered 32 leptons, Combat_Anim
  0x0047F4D0 by damage / 25 or the SplashList on water, flags 0x2600,
  Z -15), Draw 0x004610D0 (Rotates: frame (28 - dir32) & 31; shadow).
- AnimClass (0x1A8 bytes): ctor 0x00420110 (rate: RandomRate draws one
  Random_Ranged; Normalized by the game speed table), AI 0x00421710
  (frame step, Damage= with FlameDamage2 or C4Warhead for INVISO,
  Biggest → Middle, loops, Next=), Draw 0x00420E50 (ANIM.PAL convert
  0x008323C0 with the cell's IntensityNormal unless UseNormalLight; an
  anim's own convert +0xBC with Brightness +0xE4; Translucent by stage
  60/40/20 %, Translucency 25/50/75; flat Z -3, normal -2, shadow half).
- FacingClass 0x004B8A30/0x004B8B10/0x004B8BE0: DirStruct is 4 bytes
  (Start at +0x04); the turn time is |diff| / ROT frames; Current
  interpolates Desired - (diff / steps) x left.
- Reference (ra2ref, 640x480, MP06T2, GameSpeed 1): a Grizzly (MTNK)
  force-firing at another Grizzly 4 cells away hits every 0.98 s (~59-61
  frames: ROF 60 + Random_Ranged(0, 2)) and destroys it with the fifth
  hit (300 strength, 65 per hit: AP 100 % against heavy); explosion
  anims at each hit, the tank's Explosion= anims and flying voxel debris
  at its death. The port (RA2_COMBAT_TEST=1, RA2_COMBAT_FROM=67,33,
  RA2_COMBAT_TARGET=71,33, seed 0x01D1B1A1): turret turned and first
  shot at frame 10, shell flight 11 frames, 65 per hit, 300 → 235 → 170
  → 105 → 40 → 0, shots 61/62/61/62 frames apart. The reference's seed
  could not be read (winedbg hung on attach), so the two runs are not
  the same game: per-hit damage, hits to kill and cadence agree, exact
  frames are not compared. Other pairs (port): HTNK 120mm 90 per hit, E2
  M1Carbine 3 (SA 25 %), 105mm on E2 16. The voxel debris (DebrisTypes)
  is not ported.
- Time (host, phase5-combat "fight", 16 computer units against the
  player's start units): combat logic at most 7 ms per 300 frames
  (GetTickCount resolution: below 0.03 ms per frame on average, worst
  frame 1 ms); bullets and anims come from free lists (no allocation
  once warm). PowerBook numbers are open.

Not ported yet (docs/todo.md "m5.3 Combat"): particle systems (sync),
EBolt/LaserDraw/Wave beams, the infantry fire and death sequences,
building destruction details, walls, bridges, cliffs (Impact_Check),
homing missiles (ROT steering), positional sounds, the house
multipliers, the per-type VeteranAbilities, translucent anim blits.
(Partly done since: "Combat finishing (m5.3, finishing pass)" below.)

## Combat finishing (m5.3, finishing pass)

- Infantry InfDeath 1/2 (the default for most warheads) plays the
  Die1 (0x0B) / Die2 (0x0C) sequence through Do_Action in 0x004FFB70;
  the dead soldier stays on the map until the stage reaches the
  sequence's frame count. The port takes him out of logic, selection
  and targeting at once and removes him in Infantry_Dying_AI.

Facts from game.exe 1.006 (static analysis; (V) = verified on the host
in tests/autotest/phase5-fight.txt / phase5-combat.txt).

Veterancy and the house's multipliers:

- VeterancyStruct is a double at TechnoClass +0x118: rookie < 1.0,
  veteran 1.0..2.0 (0x007133A0), elite >= 2.0 (0x00713420); the map's
  percent x 0.01 (0x00713590). A kill (Record_The_Kill 0x006CED90,
  vtable +0x94) gives the victim's Cost_Of (its house), x2 when it was
  a veteran, x3 elite, 0 for an ally; a Trainable= killer adds victim /
  (own cost x VeteranRatio) (0x00713360) up to VeteranCap. The transport
  the killer sits in (+0x23C) gains too (not ported).
- The abilities (VeteranAbilities=/EliteAbilities=, names at 0x007F9978:
  FASTER .. CRUSHER, bytes at type +0x26C / +0x27E): an elite has an
  ability from either list. Used: FIREPOWER (damage x VeteranCombat),
  ROF (x VeteranROF), STRONGER (damage / VeteranArmor), FASTER
  (Current_Speed x VeteranSpeed).
- HouseClass::Set_IQ 0x004E2E40 fills the handicap (+0xD0 Firepower,
  +0xD8 Groundspeed, +0xE0 Airspeed, +0xE8 Armor, +0xF0 ROF, +0xF8 Cost,
  +0x100 BuildTime, +0x108 RepairDelay, +0x110 BuildDelay) from Rules
  [Easy]/[Normal]/[Difficult] (0x0064DB60, 0x50 bytes each at Rules
  +0x1198); speeds and build time x GameSpeedBias; in a multiplayer
  session each x the country's value. In 1.006 combat reads only +0xD0
  (Fire 0x006CABB6: house x FirepowerBias x Damage) and +0xF0 (Get_ROF
  0x006C9D15: ROF x house + RandomRanged(0, 2)); +0xE8 has no reader
  (an x87 scan of every load), so [Difficult] Armor= does nothing.
- ReceiveDamage divides by the country's armour of the kind (0x004F58A0:
  ArmorInfantryMult, ArmorUnitsMult, ArmorAircraftMult,
  ArmorBuildingsMult, ArmorDefensesMult for BuildCat 5) x ArmorBias.

Particle systems (Particle.cpp):

- ParticleSystemClass (0xE8 bytes, ctor 0x0060AA70(type, coord, target,
  owner, target coord)) is a logic object; ParticleClass (0x128 bytes,
  ctor 0x00608440, vtable 0x007A7D5C) is in the air layer (0x0060A5B0
  returns 3) and runs only through its system. BehavesLike= names:
  systems 0x007EBFD8 (Smoke, Gas, Fire, Spark, Railgun), particles
  0x007EC1B4 (Gas, Smoke, Fire, Spark, Railgun): different orders.
- Who makes them: the warhead's Particle= at the end of
  Explosion_Damage (0x0047F408; a Gas system is the scenario's one at
  0x00A40D20, every cloud a particle of it); the weapon's
  UseFireParticles/UseSparkParticles (Fire 0x006CB841: techno +0x25C /
  +0x260, the weapon's AttachedParticleSystem=); the damage smoke in
  ReceiveDamage (techno +0x268, below ConditionYellow on a HALF/MAJOR
  result, a RandomRanged pick among the type's DamageParticleSystems=
  of Smoke behaviour, height > -10; above yellow the system UnInits);
  the building's death (0x0043EB1A, DestroyParticleSystems=, +0x278).
  (V) frame 151 of phase5-fight: an HTNK below yellow smokes
  (SmallGreySSys, 5..7 particles).
- The systems' and particles' keys and defaults are those of 0x00620830
  and 0x00621490 (ParticleCap 50, SpawnFrames 1, MaxEC 1, StateAIAdvance
  4, Translucent25/50State 0xFF; FinalDamageState's default is read from
  the EndStateAI byte, an exe slip).
- The fire stream's spread across the flame comes from a 500-entry
  short table at 0x00AF91E4 filled at run time (not in the file): the
  port uses a wave of the same period.

Debris (ReceiveDamage 0x006CE2DD, not over water, MaxDebris > 0):
RandomRanged(MinDebris, MaxDebris - 1) pieces; first DebrisTypes= in
turns of abs(Random) % (DebrisMaximums= + 1) VoxelAnims (0x0070C800,
not ported: the draws are taken), the rest DebrisAnims= (RandomRanged
pick each, 20 leptons up) or, without both lists, Rules MetallicDebris=.
An all-zero DebrisMaximums= would loop for ever in the exe.

Buildings' death (0x0043E270): after the anims a DestroyParticleSystems=
system, Strength 0, the survivors (0x0043F8E0, the sale's routine;
+0x5B0 set by the caller suppresses them).

Beams (Ebolt.cpp): IsElectricBolt= and IsLaser= are looks only; the
shot's damage is its projectile's (InvisibleLow/High). The laser keys
(0x00733220): IsHouseColor, LaserInnerColor, LaserOuterColor,
LaserOuterSpread, LaserDuration (+0x118; default 0), IsBigLaser,
DrawBoltAsLaser.

Drawing: Object_Blit now blends the translucent flags (2/4/6 = 25/50/75 %
see-through) with the 7F/3F masks, one test per pixel on the opaque
path; anims use it too (Translucent=, Translucency=).

## Triggers, teams, scripts and the campaign start (m5.6)

game.exe 1.006, read in the decompile dump; (V) = seen working the same
way in the port and in ra2ref (ALL01T, SOV01T at 640x480, 2026-11-30).

- Map readers (all in Read_Scenario_Data 0x0065EB40, after Scen.Read_INI
  and 0x0068B410): TeamTypes, ScriptTypes, TaskForces, TriggerTypes
  ([Triggers] then [Events]/[Actions]), TagTypes, AITriggerTypes (+
  [AITriggerTypesEnable]); ALL01T: 152 team types, 90 scripts, 110 task
  forces, 130 triggers (132 events, 435 actions), 128 tags, 113 AI
  triggers; SOV01T: 147/83/110/132 (138/380)/132/111.
- TagType: Read_INI "persistence,name,trigger" (the trigger by
  Find_Or_Make); GetFlags = OR of the chain's attach bits; HasAllowWin
  walks the chain. FindByNameOrID: the ID first, then the name.
- TagClass ctor puts its triggers in front per chain; dtor 0x006B39F0
  takes the tag out of LogicTriggers/MapTriggers (index adjust), drops the
  house's allow-win blocker, queues its triggers for the deferred delete;
  Destroy 0x006B3CC0 sets Destroyed and queues the tag (deleted at the end
  of the frame, tags before triggers).
- Objects: ObjectClass::AttachTrigger 0x005D4430 (tag at +0x34,
  InstanceCount +0x2C); the four object readers look the tag token up
  with FindByNameOrID, Get_Instance, attach after `new` and before
  Unlimbo. [CellTags]: key n → X = n % 1000, Y = n / 1000 for
  NewINIFormat >= 4 (else % 128, / 128); CellClass::ReplaceTag 0x0047A460
  (+0x3C). ALL01T 180 tagged cells, SOV01T 158.
- Fill-in 0x0065CDD0: ScenarioLoading++; a campaign (session 0, not
  ScenarioInit) views Waypoints[0x00855A90 ? AltHomeCell : HomeCell]
  (byte 0x00855A90 set by 0x004B5A70 before the faction choice, not the
  scenario variables), centre of the cell, Z = GetCellFloorHeight,
  RadarClass vf34; then the tag lists: attach bit 4 → MapTriggers, 0x10 →
  LogicTriggers, 8 → the house of the first trigger's country;
  ScenarioLoading--; then the allow-win counts (house +0x1C4). ALL01T's
  start view matches the reference to the pixel (edge correlation best
  at 0,0) (V); SOV01T's is 19 px north of the reference's.
- Select_Game case 8 (0x00513B0E): the campaign index into Scen +0x224C,
  the difficulty pair (+0x610/+0x60C) {2,0} {2,1} {1,1} {0,1} {0,2} for
  Options.Difficulty 0..4, session 0, Init_Random, then
  Start_Scenario(name, index): an empty name takes the campaign's
  Scenario= (0x0065BC9B). Read_Scenario_Data then sets the campaign's
  difficulty from Options.Difficulty (0x00A40B1C) and 2 - it.
- MISSION.INI [<map name>]: Briefing (CSF label → 0x400 wchars), UIName
  (0x2D), LSLoadMessage, LSLoadBriefing (0x1F), LS640/LS800BriefLocX/Y,
  LS640/LS800BkgdName (0x40). ALL01T: Brief:ALL01 (660 characters),
  LS640A01.SHP/LS800A01.SHP.
- Campaign houses: Read_Scenario_Houses ([Houses] of the map), then
  IsAllied = side 0 of the [Basic] Player house (default "Americans"),
  Init_Side_Art; after Scen.Read_INI the side again. Scen.Read_INI's
  campaign end: PlayerPtr = the [Basic] Player house (else Houses[0]),
  IsHuman +0x134 and IsPlayerControl +0x135 set. Money: Credits x 100
  plus the difficulty's CampaignMoneyDelta for the player: ALL01T 5500,
  SOV01T 7000, as in the reference's credits tab (V).
- TAction::Read_INI 0x006AD860: the kind's parameter switch, then four
  ints, then the last token (kind 5 → Value, 9 → Value2, else waypoint
  letters A..Z, AA..). Execute 0x006ADAE0: 0x30 camera to the waypoint
  (+0x44), 0x11 reveal around Value's waypoint (0x006B0670), 0x2E/0x2F
  input lock/unlock, 0x35 enable (difficulty-checked 0x006B1F10), 0x36
  disable, 0x37 radar event, 100 and 0x75 a radar movie (0x005A0920,
  Value = the movie index).
- Teams: ctor 0x006B7430 (InstanceCount++, a new tag of the type's tag, a
  new ScriptClass, the base-defense count +0x555C); AddMember 0x006B8CC0,
  LiberateMember 0x006B8FB0, Can_Recruit 0x006B8DC0, Recruit 0x006B91C0
  (nearest; another group counts 0x3200 leptons farther), Recalc
  0x006B8BB0, AI 0x006B7AD0 (an invalid script line removes the team),
  Coordinate_Move 0x006BA1A0. ScriptType keys "0".."49" ("%d,%d");
  TaskForce entries "%d,%s" (infantry, then vehicle, then aircraft type).
- Trigger order in ALL01T's first 505 frames (port, seed 0x01D1B1A1):
  frame 0 Mission Start (4 x create team 0A67F6CC, the dreadnoughts),
  Mission Start 2 (reveals around waypoints 1, 27, 49, 20; radar event),
  Lock Input, Start Ambient Sounds, Break Bridges; 15 Create Crates; 45
  Mission Start 3 (NukeSiren); 75 Initial Audio; 210 Unlock Input; 450
  Start Scroll (camera to waypoint S) and Enable Cargo 1. The reference
  shows the same visible steps: the revealed start area and, after the
  scroll, the view on the four dreadnoughts (V); the reference pans (the
  action's speed 1), the port jumps.
- Time (host, debug build): triggers and teams 7 ms over 505 frames
  (ALL01T, slowest frame 1 ms), 20 ms over 235 frames (SOV01T under
  ASan, slowest 10 ms); no per-frame allocation (teams, tags and triggers
  are made by actions only).

## Logic loop, events and CRC (m5.1)

Read from game.exe 1.006 (decompiled, checked against the disassembly);
port in RA2/Conquer.cpp, Logic.cpp, Queue.cpp, Event.cpp, Mission.cpp,
Radio.cpp, Target.cpp, FootMission.cpp and the AI blocks of the object
classes. (V) = checked against the running reference.

- MainLoop 0x0053FBD0, one frame: the frame timer (0x00839990 start,
  0x00839998 rate in 60 Hz ticks; campaign 2, skirmish
  Options.GameSpeed) is set at the top; GScreenClass::Input, the
  keyboard (0x005406E0) and Render (unless paused); the layer sort
  0x00534920 on 0x008525A8; LogicClass::AI (0x00540504, `ecx =
  0x00832470`); the keyboard scroll; MessageList; Queue_AI (0x00540643);
  Call_Back; then, unless 0x00A35DB1, 0x00A40C78, 0x00866250 or the
  EXIT flag 0x00A35DB0 is set, `Frame++` (0x00540676..0x00540684) and
  the wait for the timer (0x00540960). The port keeps that order; its
  wait is the same "rate ticks from the frame's start".
- LogicClass::AI 0x0053D890 (the order is in Logic.h): the trigger
  events and scenario timers, Tiberium growth/spread (0x006E9F20 and
  0x006E9490 draw from Scen.Random), the teams, the objects of the logic
  list in index order (vtable +0x5C; an object that is no longer active
  leaves the list), the factories, the houses. The port calls m5.6's
  Triggers_AI, Teams_AI and House_Triggers_AI there and weak empty hooks
  for the rest (Logic_Tiberium_AI, Logic_Factories_AI, Logic_Houses_AI;
  Logic_Combat_AI is m5.3's).
- The logic list gets an object at Unlimbo (0x005D3890) when its type
  has IsLogic (+0x204) and it is not terrain, or terrain whose type
  spawns ore (+0x281): the trees are not on it. (V: 42 objects, 39
  technos and the 3 ore mines of the start.)
- Unique IDs: AbstractClass's constructor 0x0040FFD0 takes
  `++Scen.UniqueID` (Scen +0x214); the techno constructors register
  (ID, pointer) in the table 0x00ABFF58 (count 0x00ABFF5C, sorted flag
  0x00ABFF64; qsort, then a binary search). TargetClass (5 bytes: ID,
  RTTI; ctor 0x006B54A0): a cell is RTTI 0x0B with ID x + y * 1000,
  anything else RTTI 0x34 with its unique ID; As_Abstract 0x006B5810,
  As_Techno 0x006B5910, As_Object 0x006B59E0, As_Building 0x006B6470.
- EventClass: 0x6F bytes; +0 type, +1 flags (bit 0 executed), +2 house,
  +3 frame; MEGAMISSION: whom +7, mission +0xC, target +0xE, destination
  +0x13, follow +0x18, planning +0x1D; PLACE: rtti +7, id +0xB, flag
  +0xF, cell +0x13. 46 types (names at 0x007D65CC). Queues: OutList 128
  entries (0x00A32344, count/head/tail 0x00A32338..), DoList 0x4000
  (0x0086627C, 0x00866270..), the MegaMission ring 256 (0x00A35F3C).
  Queue_AI 0x00623770 in single player: the OutList into the DoList
  (executed bit cleared), Execute_DoList 0x00628880 per house with
  IsHuman/IsPlayerControl (MEGAMISSIONs collected and executed after
  each house; runs of equal orders go through the formation spread
  0x00629290, not ported), Clean_DoList 0x00629E80. An event queued in
  frame N runs in frame N.
- Execute 0x004B65C0: MEGAMISSION (checks, OVER_OUT unless tethered,
  team liberate, Queue_Mission, the Area Guard case, archive, target,
  destination, follow), IDLE (stop, OVER_OUT to all, no destination, no
  target), SCATTER (+0x59C and vtable +0x15C), DEPLOY (Queue Unload),
  SELL (building vtable +0x188), PLACE 0x004E6950 / PRODUCE 0x004E5E30 /
  SUSPEND 0x004E63F0 / ABANDON 0x004E64F0 (m5.4), GAMESPEED (0x00A40B18),
  EXIT (0x00A35DB0), OPTIONS (0x00A40D48).
- ComputeFrameCRC 0x00629FA0 is only called for recordings and network
  games, never in a skirmish: crc = rol(crc, 1) + value over the
  infantry (X/10 + (Y/10 << 16) + the body facing in 8 bits), the units
  (also the turret facing), the buildings (as infantry), every object of
  the five layers and of the logic list (X/10 + What_Am_I + (Y/10 <<
  16)), then one Random(); LogFrameCRC 0x0062CF40 keeps it in
  0x00AB5EDC[Frame & 0xFF] and draws once more. The 8-bit facing is
  `(((Current >> 7) + 1) >> 1) & 0xFF` of FacingClass::Current
  0x004B8BE0. Vectors: infantry 0x00A35E4C, units 0x0086619C, buildings
  0x00A40AFC (items, count at +0xC), layers 0x0085257C (stride 0x18),
  logic 0x00832474.
- The comparison therefore uses a sync hash: the same sum without the
  draws and without anims, bullets, particles, particle systems, voxel
  anims and waves (the port makes none yet), plus the generator's state
  (Scen +0x218: Next1 +4, Next2 +8, Table +0xC). The reference side is
  tools/ra2ref_crc.sh with tools/ra2ref-peek/ra2crc.c, a Win32 debugger
  in the reference's prefix (breakpoint at 0x00540676, the state of the
  frame after Logic and the events; the same point where the port logs
  with RA2_CRC_LOG=1); tools/compare_crc.py compares.
- MissionClass (+0x98 Mission, +0x9C Suspended, +0xA0 Queue, +0xA4
  changed, +0xA8 Status, +0xAC start frame, +0xB0 timer; ctor
  0x00594500): QueueMission 0x00594CB0, Commence 0x00594C50 (only with a
  queued mission), ForceMission 0x00594710 (vtable +0x1D8, the port's
  Assign_Mission), Override 0x00594D20, Restore 0x00594D80, Get_Mission
  0x00594770; AI 0x00594790 runs the handler when its timer has run out
  and the object has strength, and sets the timer to the result (the
  handlers' default 450). MissionControl: 30 entries of 0x20 bytes at
  0x00A403B0, read at the end of RulesClass::LoadTypes 0x00652270
  (Rate default 0.016 minutes, AARate = Rate when 0); Normal_Delay =
  (int)(Rate * 900): Guard 26, Area Guard 35 frames with the German
  rules. (V: the reference's draws come in the same bursts)
- The guard handlers draw: FootClass Guard 0x004C4660 answers
  Normal_Delay + RandomRanged(0, 2); Area Guard 0x004C5900 keeps the
  object's cell as the archive and answers Normal_Delay (twice for
  aircraft) + RandomRanged(1, 5); UnitClass Guard 0x00704440 lets an AI
  MCV queue Unload first (the house's +0x13B: m5.5); infantry
  0x00506470/0x00506490 ask the deployer test 0x00507F70 first;
  BuildingClass Guard 0x00445620: unarmed Normal_Delay * 3 +
  RandomRanged(0, 2), armed Normal_Delay + RandomRanged(0, 2).
  The start units get ForceMission (Guard for humans, Area Guard for the
  AI, 0x005B8060); the map's [Units]/[Infantry] readers QueueMission and
  Commence when ready (AI houses: Enter_Idle_Mode).
- The AI chain: UnitClass::AI 0x006FB100 (an AI MCV queues Hunt,
  Commence, FootClass::AI, Commence again), InfantryClass::AI 0x00502D20,
  BuildingClass::AI 0x0043C930 (Commence around TechnoClass::AI),
  TechnoClass::AI 0x006C74C0 (every 16 frames the target check,
  MissionClass::AI, the targeting timer +0x148: m5.3). TerrainClass::AI
  0x006E3F10: an animated ore mine at rest draws Random() every frame
  and starts its animation when abs(r) % 1000000 * 1e-6 is below
  AnimationProbability; the stage steps on its timer; at the middle
  frame the mine spreads ore (CellClass::SpreadTiberium: a weak hook).
- The FPU mode (found by the m5.3 combat work): _ftol 0x0077F110 loads
  the x87 control word 0x0E7F (0x007D8964) and never restores it, so
  after the first float-to-int conversion the game computes with 53-bit
  precision and rounding toward zero. Main_Loop sets that mode around
  LogicClass::AI and Queue_AI (Logic_FPU_Enter/Leave: x87 control word
  and MXCSR on the host, FPSCR RN = 01 on the PPC) and restores the
  previous mode for the drawing. Not covered yet: float code run outside
  that window that feeds game state (the rules' MissionControl delays
  are computed at load time; (int)(Rate * 900) gives the same values
  either way for the German rules), and -frounding-math for the logic
  files (constant folding assumes round-to-nearest).
- Selection and orders: the window procedure's 0x00532A60 queues the
  mouse buttons with x and y (three elements); Left_Release 0x0049BB20
  selects (action 7), toggles (8, Shift) or passes the action to every
  selected object (0x0049E870, Active_Click_With vtable +0x134/+0x138);
  Object_At 0x006AA990 takes the selectable whose drawn point (the
  AddSelectable list 0x00ABE5F8 of the last render) is nearest with a
  squared distance below 200 pixels, else the cell's occupier; Foot
  Active_Click_With 0x004C69F0 (Move: the flash anim, then
  Player_Assign_Mission 0x006CC2A0: the voice from the non-critical
  generator 0x00839218, the MEGAMISSION through 0x006233A0). The port
  computes the drawn points on demand instead of keeping the list; the
  band threshold (4 pixels), CoordsToCell (per level) and DecideAction
  are simplified, documented in Display.cpp.
- Sync hash against the reference (2026-11-30): MP06T2.MAP, seed
  0x004FC0DF, 600 idle frames from frame 0 (tools/ra2ref_crc.sh into
  the reference, tests/autotest/phase5-crc.txt with RA2_SEED in the
  port, tools/compare_crc.py; per-object detail at frame 5,
  RA2_CRC_DETAIL). Object counts agree in every frame (473: 19
  infantry, 11 units, 38 buildings, 335 ground-layer and 70 logic
  objects without the volatile kinds), and so do the infantry, unit,
  building and logic lists entry for entry, except for one unit's
  facing. The hash differs from frame 0. Recomputing it from the detail
  lines reproduces both sides' hashes exactly and separates the causes:
  1. Ground-layer order (frame 0): the exe's BuildingClass::Sort_Y
     0x00445380 is ObjectClass's sum over Render_Coord (vtable +0xA8,
     the top left corner, 0x100 below Coord X + Y), -0x10 for a gate,
     +0x20 for a type with +0x135F. The port used Coord X + Y, so where a
     building and a tree have the same X + Y the port put the tree
     first. Fixed (c992e51); 92 of 93 sort groups now match.
  2. One tie group is left: four start infantry of the computer house
     (next to its MCV) and a tree at X + Y = 27648. Their Sort_Y really
     ties (InfantryClass and TerrainClass inherit ObjectClass's +0x48,
     +0xA8 and +0xB4: Coord). The layer insert 0x00534980 puts a new
     object before the first one with a greater Sort_Y (checked in the
     disassembly: ecx = the list entry, the argument = the new object,
     0x005D4AE0 new < entry), and the per-frame pass 0x00534920 swaps
     only on less. So the infantry must have been submitted while their
     key was lower, or the tree re-submitted after them. Not found yet
     (docs/todo.md). With this group in the reference's order and the
     MCV facing at 0, the port's frame-0 detail gives the reference's
     frame-0 hash 84BF00D7.
  3. From frame 2 the computer house's MCV (start cell 38,73) turns to
     deploy (facing 235 at frame 5): the AI deploys its base at once.
     The port's UnitClass::AI and Mission_Guard ask the house
     (HouseClass +0x13B, +0x60) through AI_House_Deploys_Base, m5.5's
     stub, which answers no.
  4. Random state: the reference draws 5 or 6 numbers a frame at rest,
     the port 2 (the two ore mines' TerrainClass::AI draws). The extra
     draws are the deploying MCV, the house AI and the Tiberium growth
     (0x006E9F20, 0x006E9490), all unported here. The pre-game draws
     differ as well (reference Next1 82 at frame 0; the port 230 draws
     from a fresh table, 261 after the merge with m5.6): the start crates, the AI houses' setup and the
     scenario fill-in are not ported (Scenario.cpp logs them).
  The first diverging frame is therefore frame 0 (cause 2), then frame 2
  (cause 3); causes 3 and 4 belong to m5.5 and to the Tiberium growth.
- After the merge with m5.3 and m5.6 the logic frame is one place:
  LogicClass::AI runs Triggers_AI (step 2), Teams_AI (step 7), the
  objects' AI (bullets and anims are logic objects; TechnoClass::AI
  ends with m5.3's Combat_AI), Logic_Combat_AI (the deferred deletes),
  the factories hook and House_Triggers_AI per house (the trigger part
  of HouseClass::AI 0x004E4B72) before m5.5's hook; MainLoop advances
  the one Frame (0x00A40D2C; m5.3's CombatFrame is gone) and calls
  Delete_Expired_Triggers (0x006ECF10) after the frame wait, as the exe
  does. TechnoClass::Select springs the tag event 0x21 (0x006C91C0).
- Host logic time per frame (Logic.AI + Queue_AI, -O0 host build, the
  "Logic:" line): phase4-objects 4 us, phase4-terrain 4 us, phase4-exit
  5 us, phase5-logic 5 us (slowest 15 to 18 us) before the merge; after
  it (triggers, teams and combat inside) phase4-exit 7 us, phase5-logic
  6 us, phase5-combat 18 us (slowest 517 us), phase5-all01 23 us,
  phase5-sov01 36 us (slowest 1.8 ms). The merged sync hash is unchanged
  (frame 0 3FE4CF65, one tie group left).

## Movement, locomotors and pathfinding (m5.2)

Read from game.exe 1.006 (decompiled, checked against the disassembly);
port in RA2/Foot.cpp, FootPath.cpp, AStar.cpp, MapZones.cpp,
Locomotion.cpp, DriveLocomotion.cpp, WalkLocomotion.cpp and the m5.2
blocks of Unit.cpp, Infantry.cpp and Cell.cpp. (V) = checked against the
running reference (ra2ref, tools/ra2trace: positions, facings, missions
and path entries read every frame with ReadProcessMemory).

- The locomotors are COM objects (object +0 IPersistStream vtable, +4
  ILocomotion vtable = the COM `this`, +8/+0xC the linked FootClass,
  +0x14 the reference count, +0x18 IPiggyback). Create_Locomotor
  0x0041B650 makes the one of the type's Locomotor= CLSID (Drive
  {4A582741-…}, Hover …742, Tunnel …743, Walk …744, DropPod …745, Fly
  …746, Teleport …747, Mech {55D141B8-…}, Ship {2BEA74E1-…}, Jumpjet
  {92612C46-…}, Rocket {B7B49766-…}); the port uses plain virtuals in
  ILocomotion slot order (Locomotion.h). RA2's ILocomotion has no Limbo
  slot (YRpp's has): slots 44..48 are Lock, Unlock, Get_Track_Number,
  Get_Track_Index, Get_Speed_Accum. Drive and Walk are ported; Hover,
  Ship, Mech, Fly, Jumpjet, Rocket, Teleport, Tunnel and DropPod are
  stubs that log "unported" once.
- FacingClass (0x18 bytes): +0 desired, +4 start, +8 a CDTimerClass
  (start frame, unused, length), +0x14 ROT << 8 (Set_ROT 0x004B8E90
  clamps to 0x7F). The current facing is not stored: Current 0x004B8BE0
  = desired − (diff / steps) × remaining, steps = |diff| / ROT. (V: the
  MTNK, ROT=5, turns 0 → 0x4000 in 12 frames standing.) m5.2 and m5.3
  share one FacingClass; CDTimerClass is m5.1's Ftimer.h.
- MoveType (Can_Enter_Cell's answer) in the exe's order: 0 OK, 1 Cloak,
  2 MovingBlock, 3 ClosedGate, 4 FriendlyDestroyable, 5 Destroyable,
  6 Temp, 7 No (the port's earlier order was wrong). Can_Enter_Cell
  (vtable +0x194) is (cell, facing, level, from cell, flag), `ret 0x14`.
- FootClass::AI 0x004C8FF0: TechnoClass::AI, then (not sinking, not
  falling) the locomotor's Process, the animation stage clock, the move
  sounds, the 64-frame scatter test. Unit::AI 0x006FB100 and Infantry::AI
  0x00502D20 fire after FootClass::AI (Firing_AI, then Rotation_AI
  0x006FB890 for the turret), so the port's FootClass::AI calls m5.3's
  Combat_AI after the movement and TechnoClass::AI does not for feet.
- Assign_Destination 0x004C8030: NavCom +0x494 (a CellClass or an
  object; cells are AbstractClass objects in the exe), +0x490 cleared,
  the locomotor's Move_To(target's vtable +0x4C coordinate), the
  blockage path timer (Rules [AI] BlockagePathDelay) and the path delay
  timer restarted. Unit 0x007053F0 and Infantry 0x00501CE0 add their
  own checks first.
- Speed (Current_Speed 0x004C9B10): ftol(type Speed × house bias (the
  HouseType's Mult at +0x128/+0x12C/+0x130 for infantry/units/aircraft,
  a float) × SpeedMultiplier), × VeteranSpeed for veterans (ftol), ×
  SpeedPercentage (ftol), halved for a unit carrying a flag (+0x5B4).
  E1 Speed=4 walks 10 leptons per frame straight. The land speed
  multipliers ([LandCharacteristics]) and Tracked/Wheeled Uphill/
  Downhill scale it in the locomotors.
- Mission_Move 0x004C38D0: idle mode and 1 without NavCom and moving
  locomotor, else ftol(Rate × 900) + Scen.Random Random_Ranged(0, 2)
  (ftol first, then the draw). QMOVE goes to Mission_Sleep in 1.006.
- The path finder (AStarClass, 0x00427060..0x0042ADD0, instance
  0x008315C8): Find_Path 0x0042A1D0 tries up to five times
  (Attempt_Path 0x0042AA30): a hierarchical search over the map's
  movement zones (0x00429B60, three subzone levels) gives a corridor,
  then the cell A* 0x00427370 inside it; costs are IEEE single, per
  MoveType {1, 1000, 1, 1, 60, 20, 8, 10000} plus per-direction
  tie-breaks 0.001..0.008; the heuristic is Fast_Sqrt of the distance;
  terrain speed is not in the cost; no Random draws. The path is then
  straightened (zigzags, corners). FootClass::Find_Path 0x004BB350 /
  UpdatePathfinding 0x004C3000 fill PathDirections (+0x4D0, 24 ints,
  0 = −Y clockwise, 8 a tube, −1 the end). Static buffers, no per-call
  allocation (host -O0: 9 / 5 / 6 µs per Find_Path for the three
  reference orders).
- CellClass +0x122 (YRpp's name TerrainAround) is a count of the foot
  objects in the 8 neighbouring cells (FootClass Unlimbo, Per_Cell_Process
  END and Limbo 0x004C9BD0 update it; buildings 0x0043D3A0/0x00442060,
  overlay 0x005DA970 and 0x00475960/0x00475FE0 too). The A* enters a cell
  off the hierarchical corridor only when it is non-zero, so the path
  around obstacles depends on where other units stand.
- The movement zones (MapZones.cpp): per-cell passability 0..7 per
  movement zone type (0x00478F40), areas by flood fill (0x0054EBD0,
  0x0054F250), three subzone levels (0x00563D80). MP06T2: 11236 cells,
  156 areas, subzones 1444 / 627 / 338. Built once after the scenario
  load (Start_Scenario_Rest). Bridge and tunnel connections and the zone
  updates on map changes are not ported.
- DriveLocomotionClass (ctor 0x0049F640): Process 0x004A05F0, Start_Of_Move
  0x004A2670 (the next path direction, the turn-first step, the track
  choice from TurnTrack 0x007A0180 (67 entries) and RawTracks 0x007A00A0,
  the two-cell check), While_Moving 0x004A1000 (7 speed-accumulator units
  per track point, acceleration Accelerates/AccelerationFactor/
  DeaccelerationFactor, cell change with Mark up/down, the track jump).
  The track point tables 0x0079EA60.. are RA1's DRIVE.CPP Track1..13
  (same layout and facing) except eight points that differ by one lepton
  (Track2 [15], Track3 [11] [38], Track4 [11], Track5 [15] [45], Track6
  [16] [44]) and RA2's own Track11..13. (V: MTNK order, 0 differences
  in 137 frames, below.)
- WalkLocomotionClass (0x3C bytes; Process 0x0071DFF0 → Movement_AI
  0x0071E220): heads for the next cell's infantry spot, facing by
  Fast_ArcTan2 0x004BA600. Its table 0x00813DF4 (4097 floats) is built
  at start-up: x0 = 0, entry = (float)atan(x), x += step (float
  0x3CC7FE84), each step rounded to float; the port generates it the
  same way (all 4097 entries equal). The +Y step of a walking infantry
  needs the game's rounding toward zero (16832 − 2.4e-16 must truncate
  to 16831): the movement runs inside m5.1's Logic_FPU_Enter.
- Infantry: Occupation_Marking is false (Mark up/down does not touch
  the spot bits; Mark/Clear_Occupation_Bits 0x00508410/0x005084A0 set
  the spot bit and the house in CellClass +0x54/+0x58). The walk frames
  come from Do_Action 0x00504740 (DoControls 0x007A3474) and
  Shape_Number 0x00500350 (FacingEighth 0x007A33F4); the art.ini
  sequences' default Facing is −1 (0x00509B20), the port had 0.
- Cell floor height 0x004706C0: ftol(Level × 104 + 0.5) plus, on a ramp,
  the plane (RampPlanes 0x007D27E8, 20 entries: A, B, C, Max, D) at the
  lepton in the cell clamped to 0..Max, truncated.
- Reference runs (ra2ref, MP06T2 640x480, seed 0x00347ACE, computer
  Libyans; three orders, left-click unit then ground) and the port's
  host autotest tests/autotest/phase5-move.txt (the same skirmish, the
  orders through the real MEGAMISSION path, RA2_MOVE_TRACE=1 for the
  per-frame lines):
  - Order 1, MTNK (67,37) → (73,47): path +X, 5× +X+Y, 5× +Y; turns 12
    frames, drives 24–27 leptons per frame straight, 19+19 / 20+20
    diagonally, arrives 138 frames after the order. (V) Port: identical
    position, body facing (desired and start) and path in all 137 frames.
  - Order 2, E1 (71,41) spot 2 → (65,35): six −X−Y steps, 8+8 leptons
    per frame, 198 frames. (V) Port: identical in all 197 frames.
  - Order 3, the same E1 (65,35) → (70,47) around TREE11 on (69,45):
    the reference walks +Y +Y, 5× +X+Y, 5× +Y (past the tree's +X side),
    393 frames. The port walks the same length and arrives in the same
    frame, but plans 4,4,3,3,3,3,4,4,3,4,4,4: identical for 95 frames,
    then the A*'s tie between equal-cost cells goes the other way. In the
    reference the tank had been destroyed and other infantry had moved
    (their +0x122 counts); with that state reproduced (a temporary
    self-test that relocated the objects) the port planned the
    reference's path exactly.
- Mission 5 (Guard) after arriving: tanks the same frame, infantry one
  frame later (the exe queues the mission; NextMission runs the next
  frame). The port matches for the tank and the GI.
- Host times (-O0): logic 11 to 17 µs per frame on average over the
  phase5-move runs (slowest frame 532 to 548 µs: an order's frame).
  The voxel image cache after the three moves: 86 images, 110892 bytes
  (logged with "Move: … arrived"). ASan run of phase5-move clean (the
  pre-existing LoadProgressManager new/delete[] mismatch aside,
  Shell.cpp Create_Convert_From_File).

## Production, buildings and economy (m5.4)

Sources: game.exe disassembly (FactoryClass 0x004B90A0..0x004B9F40,
HouseClass production 0x004E3660..0x004F5A70, BuildingClass missions
and anims, SidebarClass strips 0x0067C370..0x006818D0, PowerClass
0x0061C5F0..0x0061CC30, UnitClass deploy 0x006FDFC0/0x00701580,
TiberiumClass 0x006E9490..0x006EA880, CellClass 0x00476AC0..0x0047C3A0);
YRpp for layout facts only. (V) = checked against ra2ref.

- FactoryClass: 54 stages, rate = clamp(TimeToBuild / 54, 1, 255) frames
  per stage; each stage pays Balance / (54 − Stage) of the unpaid cost
  through the house's IHouse +0x18 (available money) and Spend
  (0x004E5280). Without the money the factory stalls (IsBlocked) and pays
  nothing.
- TechnoClass::TimeToBuild 0x006C22A0: t = ftol(Cost × BuildSpeed × 0.9)
  (0x006DAD10, BuildSpeed a float), × the house's BuildTime multiplier
  (ftol); f = 1 − (1 − power fraction) × LowPowerPenaltyModifier, at
  least MinLowPowerProductionSpeed, at most MaxLowPowerProductionSpeed on
  low power, 0 → 0.01; t = ftol(t / f); MultipleFactory once per extra
  factory of the kind; walls × WallBuildSpeedCoefficient.
- Cost_Of: Techno 0x006DAD30 = ftol(raw × house cost multiplier);
  Building 0x00458A70 adds (HarvesterUnit[0] + HarvesterUnit[1]) / 2 for
  the first harvester dock (SeparateAircraft off) and the FreeUnit's
  Cost_Of; the raw cost 0x004589F0 takes both off again. Refund
  0x006DAD80: ftol(raw × multiplier), × RefundPercent for a human house.
- HouseClass::Can_Build 0x004E3660: PrerequisiteOverride skips to the
  limit test; TechLevel −1 never; RequiredHouses/ForbiddenHouses are bit
  masks of HouseType +0xB8 (exe default −1, 0x006DA4FD); TechLevel above
  the house's no; computer houses pass the rest; prerequisites −1..−6 are
  the [General] groups Power, Factory, Barracks, Radar, Tech, Proc; limit:
  BuildLimit < 1 means "−limit already owned → no", owned < limit yes, at
  the limit −1 unless the factory has it in production. BuildLimit
  defaults to 0x7FFFFFFF (0x006D9D46); the port had 0, which made every
  type unbuildable.
- Buildings: Enter_Idle_Mode 0x004490B0 goes idle (Guard, BState 1) while
  a scenario loads or without `initial`, otherwise starts the buildup
  (BState 0, mission Construction). Begin_Mode 0x00443D60 queues a
  control while another runs. Mission_Construction 0x00445950: status 0
  Begin_Mode(0) → status 1; when +0x5AD (last buildup frame) is set,
  Begin_Mode(1), Grand_Opening (vtable +0x468, FreeUnit), queue Guard;
  delay 1. The DemandLoadBuildup types (the whole Allied/Soviet base)
  load the buildup SHP on demand (0x0045E790): frames = SHP count / 2
  (gates GateStages + 1), rate = ftol(BuildupTime × 900 / frames).
  Power: output 0x00449D40 = ftol(health ratio × Power) while powered,
  drain 0x00449DD0 = the type's Drain.
- MCV deploy (UnitClass::Mission_Unload 0x00701580, Try_To_Deploy
  0x006FDFC0): locomotor stopped and DeploysInto set; the building goes
  on the cell (−1, −1) from the unit (0x00851A8C); the placement test
  (vtable +0xA8) runs with the unit lifted; the unit first turns to
  facing 0x80 (IsDeploying +0x57C, status 2); then the building is
  created, queued Construction and unlimbo'd, everything that targeted
  the unit targets it, +0x5AD = 1, strength = max(1, ftol(health ratio ×
  Strength)), selection and tag carry over, the unit is removed. Delay
  Normal_Delay + Random_Ranged(0, 2). The port tests the foundation
  without a temporary BuildingClass, which would advance Scen.UniqueID.
- Sidebar: cameos with CAMEO.PAL; darkened (flags 0x401) without a
  factory, when not buildable, at the limit or while a building waits
  for placement. The clock is GCLOCK2 frame stage + 1 at 50 %
  translucency (0x404). The 16-bit 50 % blitters (BlitTransLucent50
  0x00487080, RLE 0x00489A60): ((pal[i] >> 1) & mask) + ((dest >> 1) &
  mask), mask = convert +0x180; the port's Create_Blitters lacked them
  (no clock). "Bereit"/"Halt" and the queue count on a black box at
  alpha 0xAF. A finished unit sends PLACE with cell −1; a finished
  building waits for the placement click.
- Power bar Power_Targets 0x0061C700: IHouse +0x24 (0x004E2BB0) is the
  drain, +0x20 (0x004E2BA0) the output. d = output − drain; a = min(d,
  100), b = d − a (both 0 when d < 0); t = drain + a + b; used (frame 1,
  green) = ftol(m·b/t), spare (frame 2, yellow) = ftol(m·a/t), over
  (frame 3, red, the drain's share) = the rest + 0.01. The port had
  output and drain swapped (the bar was red with any surplus); fixed,
  green/yellow/red now as in the reference shot. The bar steps one
  segment per DrainLength on the system timer: no game state.
- Tiberium growth/spread (0x006E9F20, 0x006E9490): per-Tiberium timers
  (growth ftol(Growth × 0.3) with Scen.Special 0x40, 2200 → 659; spread
  Spread; skirmish sets Special |= 0xC0; both due on the first logic
  frame), then min-heaps of cells. Growth: one draw, count = |r| %
  clamp(ftol(heap × GrowthPercentage), 5, 50) + 1; a popped cell grows a
  stage; below stage 11 it goes back with key |r % 50| + Frame (a draw)
  and is registered for spread. Spread: one draw, count = |r| %
  clamp(…, 5, 25) + 1; Random_Ranged(0, 7) for the start direction, a new
  overlay draws Random_Ranged(0, 11) (0..1 on a ramp). Ore mines spread
  from their own cell with force (1 draw). On MP06T2 at rest the port
  draws 2 numbers a frame, the reference 5: the rest is the house AI and
  the AI's MCV (m5.5).
- ScenarioLoading after a skirmish start: the port's Multiplayer_Start
  zeroed it before Read_Scenario_Data's "init − 1" (0x0065F8DA), leaving
  −1 for the whole game (no buildup, no Unlimbo cell test); clamped at 0.
- Reference comparison (ra2ref, MP06T2, 640x480, 2026-11-30):
  tools/ra2ref-peek/ra2crc.c writes "PROD frame N money M build S inf S
  unit S" per frame (player HouseClass +0x24C; factories +0x52E8,
  +0x52DC, +0x52E0; Stage +0x24); the port writes the same line under
  RA2_PROD_TEST (tests/autotest/phase5-build.txt). The reference was
  played by hand: MCV deploy, Kraftwerk (GAPOWR, 800) from the cameo,
  placed south of the yard.
  - (V) Power plant time: PRODUCE executed at frame F, stage 1 at F + 9,
    then every 9 frames, stage 54 at F + 486 (port F 31 → 517, reference
    1272 → 1758).
  - (V) Power plant money: 15 credits a stage, 16 for stages 49..52, 9200
    left at stage 53; all 55 steps identical.
  - (V) Sidebar after placement: the same cameos (Kraftwerk, Raffinerie,
    Kaserne), tabs and layout; 97.2 % of the sidebar pixels equal before
    the power bar fix (the rest: the port's Kaserne clock and the bar).
  - Placement: the reference draws the foundation cursor (green/red
    cells); the port places on a left click in placement mode
    (Production_Place_Click → PLACE) without the cursor yet.
  - Not compared: barracks and infantry; ra2crc cannot attach to the same
    game.exe a second time (error 5), the log ended at frame 3000. Port:
    GAPILE (500) 271 frames, GI 110 frames.
- Port numbers (host -O0, phase5-build): deploy at frame 31, yard buildup
  29 frames (rate 1), GAPOWR/GAPILE buildup 25 frames (rate 2); infantry
  out at frame 901, money 8500; logic 20 µs a frame on average (slowest
  657 µs, a placement frame with the tech recheck); render 0.76 ms a
  frame. ASan clean apart from the older LdPrgMgr.cpp new/delete[]
  mismatch.

## Skirmish AI (m5.5)

Sources: game.exe disassembly (HouseClass::AI 0x004E4110, Set_IQ
0x004E2E40, Expert_AI 0x004E8990, AI_Building 0x004E9660, AI_Unit/
Infantry/Aircraft 0x004E9C90/0x004EA1B0/0x004EA4D0, Plan_Base
0x004EF890, BaseClass 0x0042C000..0x0042C3D0, the AI factory 0x0044B480,
AITriggerTypeClass 0x0041C990, Suggested_Teams 0x006BED50, UnitClass
Mission_Hunt 0x00702F60 and Try_To_Deploy 0x006FDFC0); YRpp for layout
facts only. Port: RA2/HouseAI.cpp, RA2/Base.cpp, House.h "m5.5" block.
(V) = checked against ra2ref (ra2crc RND trace, same seed 0x017E9022).

- HouseClass::AI order: power (Production_AI runs earlier in
  Logic_Factories_AI); every 100 frames each anger node above 1 drops by
  1; a computer house with AutoBaseBuilding (+0x13B) or IQLevel2 >=
  [IQ]Production gets +0x13B/+0x136/+0x137 set; the team timer (+0x5684,
  set by Set_IQ to Frame and TeamDelays[iq] + ArrayIndex × 0xAF, then
  TeamDelays[iq]) runs Suggested_Teams and Create_One_Of; the house
  triggers; the Expert timer (+0x5524, first due at once) runs Expert_AI,
  which returns the next delay 105 + Random_Ranged(1, 7); mode 0 calls
  AI_Building, AI_Unit, AI_Infantry, AI_Aircraft. Each of the last three
  draws Random_Ranged(0, 0x7FFFFFFE) whenever its choice is −1, even with
  no team needing anything: 3 draws a frame per computer house (V).
- Skirmish IQ: IQLevel2 = [IQ]MaxIQLevels (5) for computer houses; the
  difficulty index (+0xC8) is 0 hard, 1 normal, 2 easy and indexes the
  [General] lists (TeamDelays 2000/2500/3500, Allied/SovietBaseDefense
  Counts, AIPickWallDefensePercent, Min/MaximumAIDefensiveTeams,
  TotalAITeamCap 30).
- RatioAITriggerTeam (+0x554C) defaults to 100 in the house constructor
  (Ratio Team Aircraft/Infantry/Units 75); the port had 0, so no
  AITriggerType could ever be picked in a skirmish.
- The AI MCV: Mission_Hunt (vtable +0x210) of a DeploysInto unit whose
  house has AutoBaseBuilding and no yard tests the spot (0x006FD930: the
  foundation at the unit's cell (−1, −1), else the first of 36 offsets)
  and queues the deploy. The deploy (turn to 0x80, then Try_To_Deploy)
  continues through UnitClass::Per_Cell_Process (why 0 or 2) while
  IsDeploying; the port missed that and the MCV never finished. Deploy
  at frame 26 in both (V).
- After the yard stands (0x004EF5A0): StartCoord = the yard cell,
  Plan_Base, node 0's cell = the yard, BaseCenter, +0x136/+0x13A/+0x13B,
  then 0x004F6310 sends the house's other units next to the base
  (Assign_Destination, QueueMission Move).
- Plan_Base 0x004EF890: candidates are the BuildingTypes the house may
  own (owner, side, AIBuildThis= +0x1389, TechLevel). The yard first
  (marked used), then a power plant (not marked); barracks and weapons
  factory are swapped to candidates 0 and 1; prerequisite passes use the
  plan as it was at the start of the pass (groups −1..−6 = power,
  weapons, barracks, radar, tech, refinery); GAPLUG is the fallback;
  (2 − IQ) extra refineries go in at Random_Ranged(i, n − 1) + 1; the
  base defenses (Allied/SovietBaseDefenseCounts[iq]) at Random_Ranged(3,
  n − 1) + 1 as −1 slots filled later. On MP06T2 easy: 11 + 6 = 17 nodes,
  the draws R(3, 10)..R(3, 15) equal to the reference (V).
- The AI's factories (0x0044B480, from BuildingClass::AI 0x0043C930):
  a factory building of a computer house with ProductionStarted makes
  Suggest_New_Object's type in its own FactoryClass; when done, a
  building is placed (result 2), given up (0) or retried after
  PlacementDelay × 900 frames (1). Build order on MP06T2 (port / ra2ref):
  NAPOWR placed 381, NAHAND started 382 / 383, NAREFN started 654 / 655
  (the one-frame offset is the m5.1 start-mission divergence below).
- AITriggerTypes (0x0041C990, 0x006BED50): Random_Ranged(1, 100) against
  RatioAITriggerTeam, team cap and the defense team limits, then the
  valid triggers weighted (a weight of 5000 discards the rest) and
  Random_Ranged(1, total); nothing while a team of a picked type is still
  forming.
- First divergence at rest (MP06T2, phase5-crc setup): up to frame 25 the
  AI's draws equal the reference (frames 12 and 14–16 differ by m5.1/m5.3
  draws: AnimClass idle R(120, 300), BuildingClass::Mission_Guard). At
  frame 26 the reference's start units begin Mission_Move from
  Gather_Units (13 Random_Ranged(0, 2) delays); the port's start units
  are in area guard (mission 11) and Ready_To_Commence refuses while the
  locomotor moves. The reference's start units are in Guard (5): a
  m5.1/m5.2 start mission issue.
- Simplified or not ported (docs/todo.md m5.5): the placement search
  (port: rings around BaseCenter with AIBaseSpacing); the defense
  chooser 0x004F1190 (port: the first BuildDefense type); wall and
  upgrade nodes; Raise_Money 0x004E90F0, Fire_Sale, All_To_Hunt, repair
  and sell if cheap; the superweapon AI; Expert_AI's urgencies (logged
  only); trigger conditions 2, 3, 5, 6, 7 (false); the team movement
  zone test 0x0041E130 and task force prerequisites 0x004F3630 (true);
  the [Easy]/[Normal]/[Difficult] multipliers; the other AI script
  actions (46/47 enemy buildings, 43/55/57, 8/14 transports); the
  threat values; the regroup of a team at its zone (+0x579).
- Recruiting: TechnoClass's constructor (0x006C0CD0) sets +0x379 and
  +0x37A (the port's AutocreateNo/AutocreateYes, the recruitable flags)
  to 1; the port had 0, so no AI team could take any unit.
- The AI teams' script actions (TeamClass::AI 0x006B7AD0 cases): 0x36
  gather at the base (0x006BDDB0: AISafeDistance cells from the house's
  start towards its enemy's, a Random_Ranged(0, 255) direction without
  an enemy), 0x35 gather at the enemy (0x006BDAA0: AISafeDistance cells
  from the enemy's start towards the own; no enemy: line done), 0
  attack the quarry (0x006BB480: the leader's Greatest_Threat, vtable
  +0x36C; a new target whenever the old one is gone, none left: line
  done), 0x31 success, 0x3A move to an own building (0x006BC980). The
  leader is the member with the fastest type (+0x544). The port
  simplifies Greatest_Threat to the nearest enemy techno of the quarry
  kind and NearByLocation to the nearest free 4x4 area passable for the
  leader's SpeedType; the members drive to the target until in weapon
  range and m5.3's Combat_AI fires.
- Coordinate_Move (0x006BA1A0): the distance is [General] Stray=
  (+0x1384; m5.6 read CloseEnough= into it), RelaxedStray= (+0x1388) on
  the gather lines; a member without a NavCom is sent again every frame.
  A member whose path fails (FootClass 0x004C3000) leaves its team
  (LiberateMember) before going to area guard; without that, one boxed-in
  member kept the team on its first line for ever.
- Host run (phase5-ai, seed 0x017E9022): first team "Soviet Infantry
  Easy 1" (8 conscripts) at frame 7185; 5 leave on path failures in the
  base, 3 gather at the base (52,59), then at the enemy (58,52) by frame
  8863, then attack the player's GIs from frame 8866 (two killed by
  frame 10500). Logic with RA2_AI_LOG 24 µs a frame on average, slowest
  838 µs (24633 frames); the committed autotest without it 31 µs, slowest
  2427 µs (14078 frames; which subsystem is not measured). ASan
  (ASAN_OPTIONS=alloc_dealloc_mismatch=0 for the older LdPrgMgr.cpp
  new/delete[] mismatch at the load): pass, no reports.
- Regressions (host, 2026-11-30): phase4-exit/load/objects/terrain and
  phase5-crc/sov01/all01/build/move/combat/logic pass; the seeded
  phase5-crc CRC lines (seed 0x017E9022) are identical to the run before
  the team changes for all 1466 common frames; the Retro68
  build-german-debug compiles without new warnings.
- Logging (PowerBook frame rate): the AI logs only the first line of a
  kind (first placement per house, first team attack, base plan, the
  once-only "unported" notes); every production start (AINEW), every
  placement, gather point and target and the HOUSE/TEAM lines every 30
  frames need RA2_AI_LOG=1. The AI's searches run as in the exe: the
  production choices every frame (their draws are game state), the
  placement search once per finished building, the quarry search only
  when a team has no target.
- Without harvesting (m5.8) the AI spends its 10000 start credits on
  power, barracks, refinery, weapons factory, harvester, second power
  plant, Tesla coil and radar (frame ~5000) and then stalls on the naval
  yard.
- With m5.8 merged the AI still gets no income (host, seed 0x017E9022):
  the factory-built harvester fills at 45,89 and then waits in
  Mission_Harvest status 2 because Find_Docking_Bay_Of's
  Map_Zone_Reachable(45,89 -> refinery 42,68) fails; the refinery is
  powered, BState 1, has no radio contact, and Owned_Count is 1. The free
  harvester finds no ore in its scan and idles (docs/todo.md).
- The computer house now draws from Scen.Random (MCV deploy, base plan,
  AI timers, production choices), so every skirmish test with a computer
  player sees other draws for the mission delays (Random_Ranged(0,2)),
  the infantry sub-cell spots and the aircraft's fire location pick.
  phase5-transport (an unload at frame 917 instead of 918, another
  sub-cell), phase5-airattack (fire cell 57,41 instead of 57,42) and
  phase5-teleport (other CLEG sub-cells) now wait for their lines without
  frame numbers or sub-cell coordinates, with timeout 300. phase5-super
  no longer waits for the score screen: the computer's base, built since
  m5.5, outlives the storm.

## Skirmish AI: income, defenses, combat (m5.5, finishing pass)

Stream "skirmish-ai", 2026-12-01. Reference: ra2ref with ra2crc.exe
(new MIS and AIHARV lines in tools/ra2ref-peek/ra2crc.c: a techno's
mission changes and the AI harvesters every 30 frames), seed 0x0017F21C,
MP06T2, computer Africans, 9000 frames; recording outside the repo
(~/.cache/ra2-ppc/ref-recordings/skirmish-ai-9000.txt). The port writes
the same lines with RA2_AI_LOG=1 (AI_Log_Objects, Conquer.cpp before
Frame++).

- No AI income (seed 0x017E9022, AI base at 38,73) had two causes: the
  refinery was placed across a cliff (row 68 level 0, row 70 level 4) and
  the free harvester landed on a small low-ground zone without ore. The
  exe's placement (0x004F03C0 with 0x004F5320) keeps the foundation on
  flat, buildable ground within height 3 of the base centre; the port's
  Find_Building_Spot now checks that (AI_Ground_Fits). Grand_Opening's
  free unit (0x00443155) falls back to NearByLocation(building cell,
  speed 2, the unit's zone there, its MovementZone). Find_Docking_Bay_Of
  0x004CD760 compares the zones of the building's Center_Coord cell
  (vtable +0x48) and the unit's Head_To_Coord cell (+0x4C). After the
  fix the free harvester harvests from frame 2216 and unloads 1000
  credits at 3722 (V host).
- Naval buildings (BuildingType +0xADA): NearByLocation(BaseCenter,
  speed 5, w+2, h+2), rejected beyond Rules +0xC00 cells; the port
  dropped them on land before (NAYARD at 44,78).
- Defense chooser 0x004F1190 (inferred Pick_Defense): BuildingType
  IsBaseDefense (+0x138A) types with three values from 0x0045EAA0
  (dps = Damage / (ROF * 0.025); AA projectile: dps * Verses[light],
  ground: dps * Verses[medium] and dps * Verses[none], each capped by
  [AI] MaximumBaseDefenseValue, Rules +0x9CC). The quadrant with the
  least defense (from the base centre), the category with the largest
  0.33 - share (all zero: anti-infantry), candidates by country,
  techlevel and owned prerequisites, a weighted Random_Ranged(1, total)
  with value + 10000 / cost; the spot by coverage and angle
  (0x004F02E0), facing quadrant * 0x40. AIDEF lines with RA2_AI_LOG.
- Expert_AI urgencies acted on: fire sale (IHouse +0x34 sells every
  building, AIMode 4) with All_To_Hunt (+0x38); money (0x004E90F0
  Raise_Money: sells node buildings from the last until the money pays
  a refinery or a harvester, then clears the choices and inserts the
  refinery node, or hunts when nothing is left to build).
- FootClass had no target acquisition: Mission_Hunt 0x004C48E0 (threat
  scan, destination, queue Attack, Commence if ready; returns
  Normal_Delay + R(0,2)), Attack, Guard_Look and the area guard scan are
  ported simplified (nearest enemy, armed ones at half distance; the
  exe's threat values and zones are open).
- Idle mode 0x006FD630: an armed unit of a house whose IQ (+0x194)
  reaches [IQ] GuardArea and that is in no team goes to Area Guard (11),
  else Guard (5); the reference shows 11 for the AI, 5 for the player
  (V). Gather_Units' Move starts in the same frame (frame 26, V).
- Same seed, port against reference (V host, 2026-12-01): MCV deploy 26;
  power plant, barracks 382/383, refinery 654/655, war factory
  1898/1899, free harvester 1947/1948, second harvester 3189/3190 equal
  within a frame. Then the reference starts NAWALL walls (3144) where
  the port builds its first NALASR (3142); the reference makes FLAKT
  infantry (3676) and builds radar 4669, power 4994, Tesla 6939, tech
  centre 7267; the port radar 3686, power 4283, Tesla 4609, tech
  centre 6540. Positions differ (own ring search, simplified
  NearByLocation in Gather_Units: AI units gather at 67,39, the
  reference's at 77,33).
- A whole game (tests/autotest/phase5-ai-game.txt, passive player, V
  host): the AI builds its base, harvests (1000 credits per unload, a
  second harvester), forms 'Soviet Infantry Easy 1' (~3680), 'Soviet
  Armor Easy', 'Soviet Terror Drone - Easy', attacks the player's tanks
  from 6029 and their infantry and MCV from 8042, and the player is
  defeated at frame 11319. Host logic 71 us per frame on average,
  slowest frame 1.4 ms (11410 frames).
- Teams stuck at a gather point (phase5-ai, seed 0x017E9022): the gather
  cell (0x35/0x36) was a free cell without a zone test; members whose
  zone could not reach it lost their destination in the walk locomotor
  (Is_Destination_Reachable false: Assign_Destination(0), no path
  failure, so no LiberateMember) and stood in Guard, and the team waited
  for them forever. The gather cell now comes from NearByLocation in the
  leader's movement zone (as 0x006BDAA0/0x006BDDB0 call it), and a member
  without a NavCom whose target is unreachable leaves the team.
- With skirmish-start merged (crates draw Scen.Random every frame) the
  same seed gives other team picks; tools/ai_seeds.sh plays
  phase5-ai-game over five fixed seeds and prints per seed what the AI
  did (V host, see docs/todo.md for the last table). Seen: the build
  order up to the war factory is the same for every seed (power 381,
  barracks 653, refinery 1897, war factory 3141, or the first NALASR
  before the war factory with 0x00347ACE); defenses vary between NALASR,
  TESLA and NAFLAK; the first team is 'Soviet Infantry Easy 1' or '... 2'
  or 'Soviet Armor Easy'; the first attack comes at 5600-12700. Against
  a player whose start units guard, the easy AI's first infantry team can
  die without a kill, and its money then stays near 0 (one or two
  harvesters, every credit spent on defenses and units), so not every
  seed ends in a defeat within 20 minutes.
- Subzones after placement: a full zone rebuild (Map_Init_Zones' tables,
  areas and subzones) after each placed or removed building costs about
  3 ms per building on the host (MP06T2), more than the MCV deploy frame
  it was meant to fix (0.5-1.7 ms on the host, the slowest frame, frame
  26, over four seeds). Not kept; the incremental updaters (0x0054FB20,
  0x00566340, 0x00565EB0) stay open. The log names the slowest frame
  ("Logic: the slowest frame was N").
- The AI's second harvester never unloaded (V host, seed 0x0017F21C:
  built at 3189, full at 5526, at the refinery's queueing cell 78,33 from
  6933 on, standing in Mission_Harvest status 2 to the end). The refinery
  was free, reachable, powered and answered CAN_LOAD, but the harvester's
  HELLO came back NEGATIVE: its one radio slot still held the war factory
  (contact 0 = NAWEAP since it left through the door). RadioClass::
  Transmit_Message (0x00636A50) has a busy case for HELLO: with no free
  slot it sends OVER_OUT to contact 0 (vtable +0x258) and offers slot 0;
  the port had returned NEGATIVE there. Ported; it also returns ROGER or
  NEGATIVE (10) only, as the exe does. Every factory-built harvester was
  affected (same code for the player's, not tested); the free one from the MCV never had
  a factory contact. Before the fix the failing seeds of tools/ai_seeds.sh
  had one harvester unloading (18-29 unloads in 20 minutes).
- Seed set after the radio fix and the MOVE liberation (f2e46f3; V host,
  five games side by side, so the logic times are high): 0x0017F21C
  player defeated at 8597 (both harvesters unload); 0x00347ACE defeated
  at 26887 (17 unloads by two harvesters, first attack only at 22542);
  0x017E9022, 0x01D1B1A1 and 0x02A5C3E7 no defeat by frame 68340 (runs
  stopped there; 38/25/27 unloads, money 13800/5250/4175 unspent). In
  those the AI's attack teams stay at line 0 or 1: their gather cell
  (51,58 or 57,51, on the plateau north-east of the base) counts as
  reachable in the zone tables from the base, but the infantry walk east
  into the lowland (52,73) and stand there with the NavCom, where the
  zone test says unreachable. Liberating such members too (NavCom on the
  target cell and the target unreachable) took 6 of 8 members from a team
  still on its way (seed 0x0017F21C lost its win) and was dropped. The
  zone tables (static, built at load) and the path finder disagree there;
  open (docs/todo.md). Unfilled teams ('Soviet Navy Hunters' on a land
  map, 'Soviet Base Defense Infantry') are created again and again.
- Guard ranges (V host): TechnoClass::Guard_Range (0x006D31E0) was a
  stub answering 0x1000 for every mode; ported (mode 0 GuardRange= or 0;
  else twice GuardRange= or twice the longer weapon range, 0 .. 0x1000,
  mode 2 from 0x700). The guard look (Mission_Guard without a target)
  now scans the weapon range: with 0x1000 SOV01's conscripts took an
  enemy pickup 15 cells off as their target right after the move order.
  The scans stay off in the campaign (SessionType 0): with them SOV01's
  enemy infantry at the bridge hut shoots the engineer, the bridge stays
  down and phase5-sov01-play fails (docs/todo.md).
- Seed set after the guard ranges (3b450c6; V host, five games side by
  side, 20 minutes = 70700 frames each): 0x0017F21C player defeated at
  7577; 0x017E9022 (18 unloads by two harvesters, 5 attack lines, money
  44), 0x01D1B1A1 (35 unloads, 6 attacks, money 13000), 0x00347ACE (24
  unloads, no attack, money 3550), 0x02A5C3E7 (28 unloads by one
  harvester, 3 attacks, money 13656) no defeat. Logic 59-90 us per frame
  on average, slowest frame 1.2-1.7 ms (host, six games running). So
  one of five seeds ends in a win within 20 minutes (two before the
  guard ranges); the gather-cell problem above decides it.
- Fire_At on a cell target (V host): Target_Coord is ObjectClass's
  (vtable +0xA0); called through a cell's vtable it crashed
  phase5-economy at frame 5074 on the merged branch. Cells aim at their
  centre now.
- Attack teams stuck at the gather cell, the cause (skirmish AI pass,
  92c670c): FootClass::Check_Level (0x004C8730, vtable +0x198, called by
  Unit/Infantry Can_Enter_Cell) was a stub. The zone tables were right,
  the move test was wrong. On MP06T2's high bridge 54,69-54,76 the
  walkable deck is x 53..54 (flag 0x200); Cell_Place_Bridge also flags
  the outer column x 52 (0x100 without 0x200). Units stepped onto it,
  fell into the lowland zone under the bridge and every later path from
  there was "unreachable" (PATHFAIL with RA2_AI_LOG): harvesters and
  infantry stood at 52,71..52,73, income stopped, teams waited at line 0
  for those members. Check_Level ported: a step from a deck cell needs
  0x200; a level step of 1 needs a slope on the higher cell; a step of 4
  is a ramp onto/off the bridge (`alt` set going down onto a deck); any
  other step is MOVE_NO.
- Reference, seed 0x017E9022 (ra2ref_crc.sh, hidden, null sink;
  recording `~/.cache/ra2-ppc/ref-recordings/ai-gather-017E9022.txt`):
  the gather cells are the port's (51,58 at the base, 57,51 towards the
  enemy). Terror Drone attack at 7920-8193; an HTNK x2 + SHK x2 group
  gathers at 57,51 at 14767-15038, stands at 72,41/72,42 by the
  player's MCV at 16314, and the player is defeated at frame ~16320
  (units/infantry 5/4 to 0 within 30 frames: the MCV died and the rest
  blew up, short game). The player had lost only one unit and two
  infantry before. The reference's AI builds 29 NAWALL by then (the port
  none).
- Trigger validity (AITriggerTypeClass::Is_Valid 0x0041C990) now has the
  exe's two checks before the Max counts: the zone test 0x0041E130 (a
  team without naval members: the enemy's start in the own start's zone
  for the team type's MovementZone; an amphibious team only when the land
  route is missing and zone 5 connects) and the prerequisites 0x004F3630
  (inferred name Can_Make_Team: every task force type has a powered
  factory that can build it, Who_Can_Build_Me(1, 1, 0, house); in a
  skirmish an unbuildable type fails the trigger, in the campaign an
  existing recruitable object of the type does, TeamType 0x006C0010).
  TeamTypeClass::Process_Task_Force (0x006C0180) combines the members'
  MovementZones with 0x0056A900 (of the twelve the one that passes
  nothing either is blocked by and passes the most types both pass).
  'Soviet Navy Hunters' is no longer created on MP06T2, and no
  unbuildable BuildUnit stays chosen forever.
- Close-enough stop (DriveLocomotionClass::Start_Of_Move, 0x004A373B /
  0x004A4234): a move blocked by a standing own object (MOVE_TEMP) with
  no retry left stops within CloseEnough of the destination (track end
  cleared, destination given up). Seed 0x01D1B1A1's HTNK stood at 51,60
  for 50000 frames with the NavCom 51,58 where a team mate stood (path
  NE then NW over a two-cell track into the occupied cell). The Scatter
  of the blocker (0x00476920) is still not ported.
- Walls: CellClass::DamageWall (0x00475FE0) and its call in
  Explosion_Damage (0x0047E62D) ported: Wall=, Wood= against armor 6 or
  WallAbsoluteDestroyer= (at once); damage below Strength= hits with the
  chance damage/Strength (Scen.Random_Ranged); each hit one damage stage
  (OverlayData's high nibble), neighbours take 200 at the next-to-last,
  then the wall goes; whoever targeted it drops the target (0x006D7C80).
  An HTNK attacked the wall at 55,57 for the rest of the game before
  (seed 0x017E9022). Not ported: the zone updates (ResetZones,
  RecalculateSubZones), the neighbours' wall frames (0x00475960), the
  radar, the cell's +0x50 and +0x122 count.
- Seed table (tools/ai_seeds.sh, host, no frame wait, 70700 frames = 20
  minutes at 60 frames a second; player's defeat frame or "no"; logic
  average / slowest frame):

  | Seed | Before (3b450c6) | Check_Level (92c670c) | All of this pass | Logic now |
  |---|---|---|---|---|
  | 0x0017F21C | 7577 | 7572 | 16179 | 59 us / 1163 us |
  | 0x017E9022 | no | no | no | 26 us / 871 us |
  | 0x01D1B1A1 | no | 26270 | no | 49 us / 1224 us |
  | 0x00347ACE | no | 26094 | 25296 | 21 us / 983 us |
  | 0x02A5C3E7 | no | 34881 | 39806 | 41 us / 891 us |

  Three or four of five seeds now end in a win (the trigger checks change
  the random draws). In the two failures nothing waits at a gather cell
  any more; the teams fight and lose: seed 0x017E9022's Armor team (2
  HTNK + HTK) reaches the player's E1 at 71,41 at 26059 and is gone by
  26700 (the player loses nothing); the drone teams go for the AMCV and
  die. In the reference the player's guard units hold out longer (one
  unit, two infantry lost in 15000 frames) and its HTNK/SHK group reaches
  the MCV: the port's player units are stronger on guard or its AI's
  groups smaller and one at a time (open). The slowest logic frame stays
  below 1.3 ms on the host (frame 26, the start units' first paths).

### Skirmish AI attack pass (m5.5, 2026-12-02)

- Reference, seed 0x017E9022 (recording `ai-gather-017E9022.txt`, NEW/MIS
  lines): the AI makes one team about every 3500 frames (TeamDelays
  easy): Base Defense Infantry (~3676; 4 E2 + 4 FLAKT that stay at the
  refinery), Terror Drone (~7176; attacks 7920-8193), Infantry Easy 2
  (~10676; 3 SHK, moving from 13486) and at 14176 'Soviet Iron Curtain
  Unit Easy' (trigger condition 5, weight 5000: two start HTNK, at 57,51
  at 14767, attack from 14801). The SHK reach 57,51 at 15034; the MCV
  dies and the player is defeated at ~16320. Build order: POWR 382, HAND
  654, REFN 1898, WEAP 3142, RADR 3738, POWR 4065, NAYARD production
  4066 (never placed), TECH 5905, 14 NAWALL 5907-6562, POWR 6889, IRON
  9298, TESLA 11344, NALASR 11841, more walls. Its money stays low and it
  builds no tanks.
- First divergences in the port and their fixes:
  - Script action 11 (TeamClass 0x006BBBB0, inferred name
    TMission_Guard) never completes in the exe; the port ended the line,
    so 'Soviet Base Defense Infantry' was made 2-4 times a game. Ported
    as Script_Assign_Mission (Team.cpp): a member that is not initiated
    and farther than Stray from the team centre moves there, within Stray
    it is initiated; a gathered member without TarCom and NavCom moves
    back when farther than 2 x Stray (not in Area Guard), else it gets
    the line's mission (Guard keeps an Unload).
  - The team centre (+0x34, 0x006B9610) is recomputed every frame in the
    exe; the port only set it from a waypoint (No_Cell otherwise, members
    PATHFAILed to 0,0). Team_Centre: the mean of the initiated living
    members, else of all living members.
  - UseMinDefenseRule ([General]): while the house has fewer base
    defense teams (+0x555C) than MinimumAIDefensiveTeams, only defensive
    triggers are valid (Is_Valid 0x0041C990).
  - Trigger conditions 2/3 (the enemy's power output - drain < 100 / <
    0), 5/6 (0x0041D330 / 0x0041D3E0: the own Iron Curtain /
    Chronosphere present and charged to AIMinorSuperReadyPercent, 0.7)
    and 7 (0x0041CEF0: the last house of side "Civilian" owns N).
  - Script action 0x37: the leader's house fires its Iron Curtain at the
    leader's cell when ready, waits while it is nearly ready, else skips.
  - Team leader (0x006BE010): the highest LeadershipRating (TechnoType
    +0x544, default 5) among living members that are initiated or
    aircraft, else the first member.
  - Blocker scatter (CellClass::ScatterContent 0x00476920, partial):
    Start_Of_Move's MOVE_TEMP branch outside CloseEnough scatters the own
    foot occupiers of the blocked cell (forced). With the persistent base
    defense team its infantry stood on the harvesters' way at 44,78
    (unloads fell to 5+4); with the scatter 12+11 again by frame 30000.
  - AI_Building's power branch (0x004E9660): for a non-Allied house the
    exe builds its list from the house's building objects (house +0x68:
    items +0x6C, count +0x78; 0x004F1190 calls Get_Cell, vtable +0x1A0,
    on the same entries) and hands it to 0x004EF740, which compares the
    entries with building types. Nothing matches, so NodAdvancedPower
    (NANRCT, Prerequisite=NATECH,NACNST) is never chosen and NAPOWR is
    built, as the reference does after NATECH. The port used the owned
    types and built NANRCT. The `house +0x15F88` term subtracted from
    the power output is not identified (port: 0).
- Threat evaluation checked, not ported: Greatest_Threat 0x006C6530,
  Evaluate_Object 0x006C5570, value 0x006D7550 = distance x
  TargetDistanceCoefficient (-10) + effectiveness terms + 100000; with
  the team's coordinate the distance in leptons dominates, so the port's
  "nearest target" is a fair approximation for attack teams.
- Walls: AI_Building draws Random(0,99) < AIPickWallDefensePercent[IQ]
  (easy 10) for a defense node, then 0x004F5D30 plans ConcreteWalls
  around the last ProtectWithWall building. The port keeps the draw but
  cannot place walls as overlays yet; the slot takes a defense, so the
  port builds NALASR/TESLA right after the war factory where the
  reference builds walls after the tech center and no defense before
  ~11300. This delays the port's NATECH (9932 vs 5905) and NAIRON
  (13016 vs 9298) on seed 0x017E9022: the remaining build-order
  divergence.
- Port, seed 0x017E9022 after this pass: Base Defense first and only
  once, then Drone, Armor/Easy 2; the IC team is made at 17679 (two
  HTNK), the Iron Curtain fires at 57,51 at 18259 and the team attacks
  at 71,41 from 19211, but it loses the fight (the player loses one
  unit). The reference's IC group wins the same fight: the guard
  strength of the player's units against HTNK + SHK remains open.
- Harvester livelock (seed 0x01D1B1A1, from frame ~31000): the AI's two
  harvesters circle its NAPOWR at 34,69 in opposite directions, meet
  head-on, both re-path around the other side and meet again forever
  (RA2_MOVE_TRACE: cycle of ~420 frames, money 14 from then on). The
  exe's handling of two moving own units blocking each other
  (MOVE_MOVING_BLOCK / BlockagePathDelay) is to be compared.
- Seed table (tools/ai_seeds.sh, host, 70700 frames; player's defeat
  frame or "no"; logic average / slowest):

  | Seed | Before (f903ca7) | d413a62 | + power plant | Logic (last) |
  |---|---|---|---|---|
  | 0x0017F21C | 16179 | 20355 | 20116 | 123 us / 1379 us (parallel load) |
  | 0x017E9022 | no | 57129 | no | 39 us / 1213 us |
  | 0x01D1B1A1 | no | 24181 | no (harvester livelock) | 26 us / 1409 us |
  | 0x00347ACE | 25296 | 11750 | 12094 | 49 us / 1018 us |
  | 0x02A5C3E7 | 39806 | 55162 | 64957 | 31 us / 874 us |

  The outcome per seed follows the random draws and single fights: the
  power plant fix (faithful to the exe and the reference) moved two
  seeds from a late win to no win. The slowest logic frame stays below
  1.5 ms on the host (frame 26 or a team start), the average 26-50 us
  (123 us with other host runs in parallel).

### AI base area and the occupier list (m5.5, 2026-12-02, 77a8d48, 7152b43)

- Harvester livelock (seed 0x01D1B1A1): the blocking path matches the exe
  statically. UnitClass::Can_Enter_Cell 0x00703040 gives MOVE_NO for a
  head-on pair: 8-way facings opposite, distance <= 0x1FF, and the
  direction to the other equal to the own facing. Start_Of_Move
  0x004A2670 on MOVE_NO with retry clears PathDirections[0] and
  PathDelayTimer and recurses. Update_Pathfinding 0x004C3000 matches too.
  The loop came from the geometry: the port's simplified placement
  packed NAPOWR at 35,69 into the harvesters' lane. The reference puts
  it at 32,70.
- AI placement (0x004F03C0, land branch, reconstructed):
  - Candidates: the house's base edge cells (HouseClass +0x5614, count
    +0x5620), scored by the order callback and sorted ascending
    (qsort, comparator 0x004F8CF0).
    - Building: 0x004F0290, index + 1000 x the Chebyshev distance to the
      base centre.
    - Defense: 0x004F02E0, index + 1000 x (coverage x 0x80 + angle to
      the chosen side).
    - CloakGenerator: index + 1000 x the 3D distance to the start
      coordinate.
  - Per candidate:
    - V = the sum of the Adjacent offsets to the neighbours that have
      the house bit; candidates with V = 0 are skipped.
    - d8 = the 8-way direction of -V (Dir_From_Rad(Fast_Atan2(V.Y,
      -V.X))).
    - The spacing s = AIBaseSpacing, plus 1 for ProtectWithWall or
      WantsExtraSpace.
    - The offset by d8: x is s for d8 1..3 and 1 - w - s for 5..7; y is
      s + 1 for 3..5 and 1 - h - s for 7, 0, 1.
    - The first step T1 = 0x00A40F60. A second attempt adds
      Adjacent[(d8 - 4) & 7] and uses a margin of s - AIBaseSpacing.
    - Three cells along T2 = 0x00A40F80.
  - A cell is accepted when all of these pass:
    - 0x005686B0 (inferred name Is_Area_Free) on the foundation grown
      by the margin: no terrain object, no own base bit, no overlay,
      +0x4C = 0, flat, no building, in the local radar. The port uses
      the usable area for the radar test.
    - CanPlaceHere.
    - The height within 2 levels of the base centre.
    - 0x004F5320.
  - The exe runs the loop twice with identical inputs. The port runs
    it once.
- Base area marking:
  - BuildingClass::Unlimbo 0x0043D3A0 calls 0x004510D0 unless vtable
    +0x7C (0x004527E0: UndeploysInto && !ConstructionYard) is true.
    0x004510D0 sets the house bit (CellClass +0xDC) on the foundation
    grown by AIBaseSpacing. Then, over the ring from x - s - 1 to
    x + w + s + 1 (and the same in y), it updates the edge list with
    the neighbour mask 0x0047BFA0: an inner cell (0xFF) is removed and
    an edge cell (> 0) is appended.
  - Limbo 0x00442060 calls 0x004513B0, which:
    - clears the area;
    - re-marks every other building within s more cells, without the
      list update;
    - updates the ring again; a cell without marked neighbours also
      loses its bit.
  - The port deletes buildings without Limbo, so the destructor
    unmarks too (port flag IsBaseMarked). The bounding box (+0x5644)
    and the coverage map (+0x15F44) are not ported.
- Result on seed 0x017E9022, AI cells against the reference: NAPOWR
  32,70, NAHAND 33,74, NARADR 34,67 and NAPOWR 28,69 are now identical.
  The cells of the war factory (27,65 vs. 42,70) and the refinery
  (37,78 vs. 40,78) still differ. The likely cause is units standing on
  candidate cells (CanThisExistHere 0x004718B0 refuses any techno) and
  the missing walls.
  On 0x01D1B1A1 the harvesters keep unloading after frame 31000: 23
  unloads between 31000 and 67066, money 7850 at the end.
- The player's guard response (seed 0x017E9022) was not a threat
  evaluation problem.
  - Iron Curtain: damage honours it (Take_Damage 0x006CDCD3, checked).
    Can_Fire's vtable +0x32C test only concerns parasites (0x006078F0).
  - The real cause: one deployed GI (000F87BD at 71,41) was untouchable.
    It became elite and killed the attackers alone: ParaE, ROF 5 x
    VeteranROF, 10 damage a shot against HTNK.
  - The cause of that: ObjectClass::Detach 0x005D3BD0 clears a Next
    (+0x30, the cell occupier link) that points at the detached object.
    The port's Combat_Detach runs at the death, while the dying soldier
    is still in its cell for its death sequence, and also in
    Take_Damage before the Mark(MARK_UP). The occupier in front of it
    lost its link, so every occupier behind it fell out of the cell
    list, and Explosion_Damage no longer found them.
  - Fix: Combat_Detach keeps the links to an object that is still down
    (Combat.cpp); Mark(MARK_UP) removes it properly. With the fix the
    GI dies at 13085.
- Seed table (tools/ai_seeds.sh, host, 70700 frames; player's defeat
  frame or "no"; logic average / slowest of the final run):

  | Seed | Before (e3e48a2) | This pass | Logic |
  |---|---|---|---|
  | 0x0017F21C | 20116 | 22081 | 151 us / 1321 us (parallel suite) |
  | 0x017E9022 | no | 13725 | 41 us / 683 us |
  | 0x01D1B1A1 | no (livelock) | 18178 | 38 us / 1339 us |
  | 0x00347ACE | 12094 | 17553 | 39 us / 707 us |
  | 0x02A5C3E7 | 64957 | 15957 | 24 us / 697 us |

  The reference defeats the player at ~16320 on 0x017E9022. With the
  placement alone (occupier fix not yet in) 0x017E9022 stayed "no" and
  the others won (22081, 67626, 17553, 15957).

## Economy: harvesting, factories, placement (m5.8)

Reconstructed from game.exe 1.006 (addresses in re/symbols/functions.csv,
code in RA2/UnitHarvest.cpp, RA2/BuildingDock.cpp, RA2/Economy.h).
(V) = checked against ra2ref.

- Rules: [AI] TiberiumNearScan/TiberiumFarScan are read as leptons
  (cells × 256, truncated; 6 and 48 cells); [General]
  HarvesterTooFarDistance 5, ChronoHarvTooFarDistance 50, PurifierBonus,
  Allied/SovietSurvivorDivisor, SpeakDelay. HarvesterLoadRate (2,
  +0x1180) and HarvesterDumpRate (.016, +0x1188) are not in rules.ini.
- ScenarioLoading (0x00A40774) doubles as "skip the cell test": Unlimbo
  skips Can_Enter_Cell and the refinery's CAN_LOAD skips the free-slot
  test while it is set. Mission_Harvest's queueing-cell search, the
  factories' exits and the sale's survivors raise it around their call.
- Radio messages of the dock: 0x10 ARE_REFINERY, 0x11 TRYING_TO_LOAD,
  0x12 MOVE_HERE, 0x13 NEED_TO_MOVE, 0x14 YEA_NOW_WHAT, 0x15 IM_IN,
  0x16 BACKUP_NOW, 0x17 RUN_AWAY, 0x18 TETHER, 0x19 UNTETHER,
  0x1C REPAIR, 0x23 ON_BUILDING.
- Refineries (GAREFN/NAREFN) are 4x3 with NumberImpassableRows=3: the
  dock cell (3,1) lies inside the foundation and is passable to a unit in
  radio contact. QueueingCell=4,1 (art.ini) is where a harvester waits
  when the dock is busy; NearByLocation finds the free cell next to it.
- Mission_Harvest (0x007025A0) states: 0 find ore (far scan), 1 harvest
  (one bale per HarvesterLoadRate stage cycle; near scan for the next
  cell), 2 find a refinery (HELLO within HarvesterTooFarDistance, else
  drive to the queueing cell), 3 Enter, 4 no ore: Repair or Hunt, then
  Guard. (V) One bale every 19 frames on a cell (port 1997, 2016, 2035;
  reference 9796, 9815, 9834); the first bale 19 frames after the
  harvester reaches the ore in both.
- Unloading (0x00701BB0): the bales go in one Receive_Tiberium call
  (Value × amount, the exe's x87 order, PurifierBonus per purifier).
  (V) 40 bales of ore = 1000 credits per unload (port 6800 → 7800,
  reference 7400 → 8400).
- Ore cells are LAND_TIBERIUM: the overlay part of RecalcAttributes
  (0x00472596/0x00472AA8): a tiberium overlay gives its OverlayType
  Land= or LAND_TIBERIUM when that is clear; walls (4), 9 and
  NoUseTileLandType overlays give their Land=. Without it no ore was
  found at all. The exe drops a tiberium overlay on a slope above 4; the
  port keeps it with the tile's land type.
- Grand_Opening's free unit (0x00443155): placed at the building
  centre's cell + S facing 0xC0, else NearByLocation facing 0xA0, else
  the unit's cost is refunded; then Harvest is queued and started.
  Skipped while ScenarioLoading.
- Exit_Object (0x00440520): the refinery takes its own harvester; the
  barracks (GDIBarracks/NODBarracks, ExitCoord from art.ini) unlimbo the
  infantry at the exit coordinate and give it Move to the exit cell
  (Find_Exit_Cell 0x0044A400 over the FoundationOutside lists of
  0x00456030); the weapons factory unlimbos at its door, links by radio
  and Mission_Unload (0x00449290) drives the unit out, then UNTETHER and
  OVER_OUT once it is off the foundation.
- Repair (0x0044BB93): every ftol(RepairRate × 900) frames (Frame %
  delay); step RepairStep, cost max(1, ftol(raw / (Strength / RepairStep)
  × RepairPercent)) in integer divisions; without the money the repair
  stops ("insufficient funds").
- Survivors of a sale (0x0044622F): count clamp(Refund / divisor, 1, 5),
  divisor by house +0x114 (taken as the side); type: Random_Ranged(0,99)
  < 25 on a construction yard gives an engineer (only one), else the
  side's crew, an armed building a technician on < 15; the cell
  Random_Ranged(0, cells − 1) over Occupy_List.
- Placement grid (0x006A5670, called before the object layers): PLACE.SHP
  (loaded at 0x00498B70) through 0x008323C4 (PALETTE.PAL over the
  theater palette, 53 shades, made in Init_Game 0x00511B53; the port
  makes it on first use) per foundation cell, frame 0 for a blocked
  cell, 2 + the slope for a free one, lifted 15 pixels a level. The
  reference shows units under a cell as red. Port: a cell is free when
  it is on the map, empty and its land buildable; the proximity test is
  m5.4's Building_Can_Place. Not ported: the ghost image of the building
  and the second cell list (flag 4, frame 1).
- EVA voices are VoxClass::Speak (0x00715B40) with eva.ini keys:
  EVA_ConstructionComplete (0x0067F2FC), EVA_UnitReady (0x004E6E94),
  EVA_InsufficientFunds (0x004E4782: money < 100, a factory, SpeakDelay
  × 900 frames apart; also 0x00447A65 in the repair), EVA_LowPower
  (0x004E48D6). The port logs them (speech is Phase 6).
- Path finding: the subzones are not updated when a building is placed
  (ResetZones 0x0054FB20, RecalculateSubZones 0x00566340, the retry's
  flood 0x00565EB0 are m5.2 gaps). A corridor through a new building
  made every retry fail, the harvester's way back to its refinery among
  them; the port then searches once without the hierarchy
  (AStarClass::Find_Path_Unconfined, port only).
- Reference comparison (ra2ref, MP06T2 640x480, player Russians,
  2026-11-30; tools/ra2ref-peek/ra2crc.c now also writes "HARV frame N
  at X,Y mission M status S load L" for the player's harvesters):
  - (V) Tesla reactor 324 frames (port 325), refinery 1242 frames (port
    1243), stage by stage with the money as in m5.4.
  - The reference's start position differs from the port's (the seed
    picks it), so the trips differ in length: reference ore reached 238
    frames after the free harvester appeared, full after 967 more
    frames, docked 332 frames later, credits 125 frames after the dock;
    port 329, 1168, 709 and 151 frames. Moving to the next ore cell:
    reference 73–82 frames, port 94–95 (another field and slope).
  - Not compared: barracks and infantry (ra2crc attaches once per
    session).
- Host numbers (phase5-economy, -O0): free harvester at frame 1649,
  harvests from 1978, full at 3146, docks 3855, unload at 4006 (money
  6800 → 7800), second unload at 6742; E2 out of the Hand of Nod 56
  frames after the order. Logic 26 µs a frame on average, slowest 653 µs.
- Not ported (open): the Chrono Miner's teleport (m5.7's locomotor; it
  drives instead), the refinery's smoke particle systems (their
  Random_Ranged draw is taken), the AI's income bonus (Rules +0xFE0),
  the building dock anims (not drawn), Mission_Enter's NavQueue part,
  RUN_AWAY's scatter, the survivors' free spot and scatter, the
  barracks' radio link, the credits tab counting animation.

## Superweapons, victory and defeat (m5.9)

Reconstructed from game.exe 1.006 (addresses in re/symbols/functions.csv,
code in RA2/Super.cpp, RA2/Ion.cpp, RA2/HouseWin.cpp). (V) = checked
against ra2ref.

- SuperClass (Super.CPP, 0x68 bytes, an AbstractClass): one per
  SuperWeaponType per house, made by the house constructor in type order
  (0x004E24AD) before its Random_Ranged draw. Each takes a UniqueID, so
  every later object's ID moves by seven per house (+28 in the 4-house
  skirmish autotests; phase5-airattack/-transport updated). The charge is a CDTimer
  (+0x2C start, -1 stopped, +0x34 left) of RechargeTime minutes × 900
  frames (storm and nuke 9000, Iron Curtain 4500, paradrop 3600).
  Anim_Stage (0x0069D560) = ftol((Recharge - left) / Recharge × 54),
  capped at 53 while charging, 54 when ready; the cameo draws GCLOCK2
  frame stage + 1 (55 frames; frame 1 is the full 60x48 cover) at 50 %.
- Grant/Remove: 0x004F4DB0 grants every super whose building (its
  SuperWeapon/SuperWeapon2 and the AuxBuilding check, 0x00452800/
  0x00452860) the house owns; 0x004F4B20 removes the others and puts the
  rest on hold when the house has low power (IsPowered types). The
  player's grant adds the cameo to the second strip. The neutral tech
  airport on MP06T2 gives the Neutral house ParaDropSpecial.
- SPECIAL_PLACE (event 0x26): the super's index at +7, the cell at
  +0xB/+0xD. Types with Action=none fire from the cameo click with cell
  (0, 0); the others enter the targeting mode (0x00833694), right click
  cancels. The Chronosphere's first click stores the source cell and sets
  the targeting to its ChronoWarp (type 4).
- Launch jump table 0x0069E958: 0 nuke 0x69E574, 1 Iron Curtain 0x69E11B,
  2 storm 0x69E09D, 3 Chronosphere 0x69D875, 4 ChronoWarp 0x69D96E,
  5 ParaDrop 0x69E267, 6 AmerParaDrop 0x69E43D.
- Nuke: the silo fires NukeCarrier (GiantNukeUp, Speed 100, Vertical,
  DetonationAltitude 20000) straight up with velocity (0, 0, 10) and the
  NukeTakeOff anim (ZAdjust -100); at 20000 its NukeMaker warhead
  (0x00463C50) makes the NukePayload bullet (GiantNukeDown, Speed 10)
  over the target cell, which falls and detonates at the floor. Host: up
  in 194 frames. Vertical= bullets (0x0045F710 branch): accelerate by
  Acceleration while slower than Speed, zero velocity starts as x = 100.
- Bullets at a cell: the cell is no ObjectClass; its Center_Coord
  (AbstractClass vtable) is the aim point (Bullet.cpp's
  Bullet_Target_Coord; the earlier cast crashed on the nuke's cell).
- Lightning storm (Ion.cpp): Start(duration, deferment, cell, house) is
  __fastcall; the super passes the rules' LightningStormDuration (180)
  and LightningDeferment (250); trigger 0x2C passes its Value, the
  rules' deferment and the invalid cell (a random legal cell, Y drawn
  before X), 0x66 the waypoint's cell. Every LightningHitDelay (10)
  frames a cloud over the target, every LightningScatterDelay (5) one
  within LightningCellSpread/2 (3 tries, Manhattan separation
  LightningSeparation 3); a cloud strikes when its anim is past half its
  frames: bolt anim (Random), the sound's Random() draw when
  LightningSounds is set, Combat_Anim, Explosion_Damage(LightningDamage
  250, LightningWarhead), 2..4 MetallicDebris on empty land or when the
  cell changed. Clouds float at Level × 104 + the bolt's half height as
  height (0x006A29B0, ftol((px - 0.5) / 0.14350360082660085)).
- Paratroopers (0x0063A690): [General] Ally/Sov/AmerParaDropInf with
  the ParaDropNum counts (the port's defaults Allied 6, Soviet 9, Americans 8),
  made in limbo and flown in by m5.7's PDPLANE (Paradrop_Reinforcements)
  from the house's edge. The nuke stays a Vertical= bullet (GiantNukeUp/
  GiantNukeDown), not m5.7's Rocket locomotor (that is the V3 and the
  Dreadnought's missiles).
- Iron Curtain: the 3x3 block around the cell, every techno occupier
  gets IronCurtainDuration (750) frames; Take_Damage returns no damage
  unless forced.
- Victory: Flag_To_Win/Lose (0x004E7EE0/0x004E80D0) start the
  BorrowedTime of ftol(SavourDelay × 900) = 90 frames; when it runs out
  HouseClass::AI sets PlayerWins/PlayerLoses; the main loop (0x00481BF0)
  leaves when 0x0053F840 sees win, lose or restart. Short game defeat:
  no buildings and no BaseUnit (MCV); long game: no buildings, aircraft,
  infantry and units. A defeated house blows up everything
  (0x004E7DF0, forced C4Warhead damage) and MPlayer_Defeated
  (0x004E77F0) flags the last human side's win.
- Score (MPScore.cpp): dialog 0x108, title GUI:SkirmishScore (session 5)
  or GUI:MultiplayerScore, TXT_GAME, TXT_TIME_FORMAT_HOURS, rows from
  0x007E5518 (name, kills, lost, built, score), winners first; theme
  SCORE; the close button 0x6D1. The winner's score: harvested credits
  s, plus s/2 and Random_Ranged(s/2, s). The formats are MSVC's 16-bit
  swprintf; the port formats them itself (the host and Retro68 wide
  printf use a 32-bit wchar_t).
- (V) Reference, default skirmish (short game on): the yard deployed and
  sold → no buildings, no MCV → defeat at once, the player's units blow
  up, the score within about 6 s: "Spiel: 1", "Zeit: 00:01:00",
  Computer (winner, first row) killed 0 lost 0 built 5 score 0, the
  player killed 0 lost 15 built 0 score 0. The port's lose test gives
  the same order and zero scores (built 0: the port's AI does not build
  yet, m5.5). Differences: the reference draws the side's
  victory/defeat picture behind a dark panel and the rows in the house
  colours; "Weiter" returns to the skirmish set-up dialog (the port: the
  main menu). tools/compare_screens.py was not run: the reference ran at
  800x600, the port's autotests at 640x480.
- Host numbers (-O0, harness RA2_SUPER_CHARGE 60): storm 352 logic
  frames after the shot, 27–37 µs a frame on average, slowest 230–287 µs
  (frame 413: the defeat's Blowup_All of the base the storm destroyed);
  Iron Curtain 33 µs, slowest 96 µs; nuke: up 194 frames, the payload
  appears at frame 256 and detonates at frame 1068 (600 NUKE damage,
  Detonate 210 µs; the enemy's strength 4350 → 835), 31 µs a frame over
  2600 frames, slowest 375 µs (the detonation frame); chrono warp of one
  unit 87 µs; paratroopers: 9 Soviet infantry, the PDPLANE from the
  north edge drops from frame 463, slowest 291 µs.
  The storm's lists are fixed arrays (64 anims each), no per-frame
  allocation; detailed lines only with RA2_SUPER_LOG=1 or the harness.
- Not ported (open, docs/todo.md m5.9): Escape's in-game options menu
  (0x00623550 queues EVENT_OPTIONS when not winning/losing, 0x00481850
  runs it), the silo door wait, radiation, the delayed ChronoWarp and
  Limbo_Movement, the storm's lighting, messages and sounds, upgrades
  granting supers, Yuri's supers, the campaign's end (0x0058F510),
  messages of Flag_To_Win/Lose, the score's colours and picture; the
  sidebar clock's 50 % blit shows nothing on the host (an opaque draw
  does). Kills, losses and built counts are the port's counters (the exe
  keeps them in HouseClass fields not reconstructed yet).
## Locomotors, aircraft and transports (m5.7)

Sources: game.exe disassembly and decompiles (FlyLocomotionClass
0x004BBxxx..0x004BF8F0, AircraftClass 0x00413A40..0x0041B000,
JumpjetLocomotionClass 0x0052ECA0..0x005329A0, HoverLocomotionClass
0x004FB8D0..0x004FEE20, TeleportLocomotionClass 0x006DFCA0..0x006E1B50,
ShipLocomotionClass 0x00675460..0x0067AE00, RocketLocomotionClass
0x0063DAC0..0x0063EC00, SpawnManagerClass 0x00689710..0x0068A680,
transport radio and Scatter in Foot/Unit/Infantry), YRpp for layout facts
only. (V) = checked against ra2ref; (H) = host run only.

### Aircraft and FlyLocomotion

- AircraftClass layout used: Status +0xA8, TarCom +0x228, Ammo +0x254,
  NavCom +0x494, IFlyControl +0x5A8, Type +0x5AC, +0x5B0, IsKamikaze
  +0x5B2, IsLocked +0x5BA, PassesLeft +0x5BB; SpawnedInAir +0x32C. The
  constructor 0x00413A40 makes the type's locomotor (Fly for planes,
  Rocket for V3/DMISL) and sets Ammo from the type. The aircraft vector is
  the DynamicVectorClass at 0x00A40398 (items +4, count +0x10); 0x00865F38
  is the vector of every foot, not of the aircraft (ra2trace used it first
  by mistake).
- Pick_Cell_On_Edge 0x0049A700: the map edge as local (x, y) through
  0x00547D70 / 0x00547DF0. With a reference cell it takes the nearest edge
  cell without a random draw; without one Scen.Random draws per edge
  (0: (1, W); 1: (1, 2H); 2: (1, W), then a scan of the candidates and
  (0, n − 1); 3: (0, 2H)). The edge cell test 0x0049AD90 always passes for
  speed type 4 (Winged). The zone lookup is not ported.
- Paradrop (TeamClass Droppod= teams through 0x00639970, AircraftClass
  Paradrop_Reinforcements): one PDPLANE per seven passengers from the
  house's edge (TransportWaypoint when UseTransportOrigin), mission
  PARADROP_APPROACH towards the target cell, then PARADROP_OVERFLY drops
  one passenger per pass within ParadropRadius; the passenger falls under
  the parachute anim (ParachuteMaxFallRate) and lands; the empty plane
  retreats to the edge and leaves (Combat_Remove).
- A cell as TarCom: TechnoClass::Can_Fire and Select_Weapon must not cast
  it to ObjectClass (the port did, and dropped the target every 16 frames
  through the FIRE_ILLEGAL/FIRE_CANT test in TechnoClass::AI); the exe
  tests the RTTI first.
- (V) SOV01T paradrop, seed 0x02947860 in both (ra2ref trace frames 0..999
  with the aircraft vector, port with RA2_MOVE_TRACE=1; the ref's frame
  counter reads one higher than the port's f=, ref = port + 1):
  - 4 PDPLANE in both: three at port frame 150 with 7 passengers, one at
    165 with 1; start coordinates and facings identical (e.g.
    (20612, 30082, 1866), facing 20701).
  - Per-frame positions: identical for the first 19 frames of planes 1
    and 4, 110 of plane 2 and 133 of plane 3. Plane 4 then stands still
    for one frame in the ref (ref 168→169) and plane 1 one frame later
    (ref 169→170) while the others move; the port does not hold them.
    Afterwards those two run one frame behind with 1–30 leptons of drift.
    Plane 2 and 3 split at their first big turn after the drops begin
    (desired facing 51165 in the ref against 59524 in the port at ref
    frame 260; 24705 against 42724 for plane 3 at ref 283). Cause not
    found; a candidate is the logic loop (an object removed during
    another object's AI makes the exe skip the next one for a frame).
  - Drops: 22 in both. The first twelve drops are in the same cells at
    the same frames (one exception: the third drop is 1 frame later in the
    port); from the thirteenth on the cells and frames differ, and the ref
    makes the last two drops on a second pass (ref frames 377 and 387)
    where the port drops all 22 by port frame 277.
  - Fall: 302 frames from drop to landing in both (ref 302–303, port
    302–303); first landing ref frame 519 at (90,115), port f=517 (=518).
- (H) Attack run (phase5-airattack: an ORCA spawned in the air and an HTNK
  on MP06T2): Mission_Attack 0x004178A0 (states 0..10), Good_Fire_Location
  0x00418F10 (rings of weapon range − 0x100 around the target, one
  Scen.Random draw) and Cell_Is_Free_For 0x00419250. The ORCA fires once
  at frame 158 from (57,42) at height 1500, then, out of ammo, retreats
  and leaves the map (SpawnedInAir). Fly_Weapon_Run (projectile ROT < 2
  and not Inviso) decides the run. [General] CurleyShuffle (+0x1425) is
  read; the +0x3F0 call and the +0x5BD flag in Mission_Attack are not
  ported. Not compared with the reference (no aircraft of the player's
  in SOV01; a skirmish airfield needs a long reference session).

### Other locomotors (sub-slices, merged)

- Jumpjet (H): seven states (grounded, ascending, hovering, cruising,
  descending, crashing, crashed); height max(JumpjetHeight, 208);
  climb JumpjetClimb per frame; accel JumpjetAccel, decel 1.5×; wobble
  phase step 2π/(15/JumpjetWobbles); only SHAD and HIND land, JUMPJET and
  ZEP hover at the destination with IsMoving set and hold the cell
  (CellClass +0xE0; a held cell sends the next jumpjet to a Scen.Random
  neighbour). JumpjetHeight defaults to 500. FootClass::Mark 0x004C2E60
  puts the object into its cells only in the ground layer.
  MapClass::NearByLocation 0x005502E0: rings up to min(W+H, 32), at most
  24 candidates, the centre tested twice; visible cells (0x006A6A50)
  preferred; pick Frame % count or the nearest by Fast_Sqrt.
- Ship (V for the stationary case): ShipLocomotionClass is a second
  compilation of DriveLocomotionClass (same 0x6C layout, byte-identical
  copies of the track tables, Drive's code in every slot but Process).
  Process 0x006765B0 lacks Drive's infantry-NavCom chase and makes the
  wake every 8th frame (Drive: 10th), not for Underwater types. No rocking.
  ra2ref ALL01T frames 1..701: the four DRED never move (script "1,0"
  attacks from where they are), so no moving ship was compared.
- Hover (H): Velocity_AI/Path_AI as the disassembly (turn when powered and
  |diff| ≤ 0x2000 or pushed; TargetSpeed 0.5 within 256 leptons, else
  1.0); over water the bob stays at about 78..105 leptons, below the 104
  sink threshold (the exe's +0xE4 sink call is not ported). Rules:
  HoverBob 0.04, HoverBoost 1.5, HoverAcceleration 0.02, HoverBrake 0.03,
  HoverDampen 0.4.
- Teleport (H): freeze = distance / ChronoDistanceFactor (48), at least
  ChronoMinimumDelay (16), 0 for a harvester; orders during the freeze are
  dropped; targets outside the usable area answer MOVE_NO. States 2..5
  (IPiggyback, chrono reinforcements) are not ported.
- Rocket (H): V3 (Tilt 60, Pitch 0.21→0.5, Accel 0.4, Altitude 768,
  LazyCurve) and DMisl (Pause 20, Tilt 60, TurnRate 0.08, Accel 0.8, no
  LazyCurve) from [General] and [CombatDamage]; ALL01T overrides both
  altitudes to 1550. A Spawner weapon fires no bullet, it hands the target
  to the SpawnManager; with no living spawn GetFireError is FIRE_REARM.
  The spawn managers make their missiles at map load (each a Scen.Random
  draw and a UniqueID). V3 regen 400 frames, DRED 80.

### Transports and Scatter (H)

- Capacity: (double)Passengers= against the passengers' summed Size=
  (truncated after each, 0x00468A20) plus the newcomer's; Size= must not
  exceed SizeLimit= (1.006: FV 1, HTK 2).
- Mission_Enter: any DOCKING answer but ROGER ends the contact (OVER_OUT)
  and idles, including "the transport drives to you" (another zone or a
  transport on water).
- Transport_Unload (Mission_Unload 0x00701580 for Passengers= > 0): one
  passenger per round, from the rear, preferring a free cell with a free
  cell behind it; a TurretCount= type (IFV) keeps one of several.
  Desired_Unload_Facing 0x00704730 uses −1 as "no best yet".
- The SCATTER key always takes the empty-threat branch (Map_Nearby_
  Location; infantry draws Random_Ranged(0, 4) first);
  Scatter_To_Neighbour only runs with a real threat.
- The transport radio numbers 0x11..0x14 are the dock numbers of m5.8
  (TRYING_TO_LOAD/ENTERING, MOVE_HERE/COME_HERE, NEED_TO_MOVE/ARE_YOU_FREE,
  YEA_NOW_WHAT/IN_PLACE). FootClass::Receive_Message 0x004C7B30 and
  UnitClass::Receive_Message 0x006FC1F0 are one function each in the port
  (UnitHarvest.cpp; the transport cases in Unit.cpp
  Transport_Receive_Message); Mission_Enter 0x004C7E10 is FootCargo.cpp's.

### Logging and frame cost

- Event lines (paradrop, drops, landings, left the map, air shots, warp,
  jumpjet states, enter/unload) are written once per kind; with
  RA2_LOCO_TRACE=1 every event is logged (the autotests set it). Per-frame
  lines only with RA2_MOVE_TRACE=1 (a real environment variable; the host
  script's `env` does not reach Foot.cpp's getenv).
- Host logic after the merge with m5.8 (debug -O0, average / slowest
  frame): phase5-air (SOV01 paradrop) 145 / 595 µs, phase5-sov01
  134 / 1252 µs, phase5-airattack 25 / 491 µs, phase5-hover 90 / 540 µs,
  phase5-ship 91 / 427 µs, phase5-rocket 34 / 472 µs, phase5-jumpjet
  27 / 395 µs, phase5-teleport 20 / 123 µs, phase5-transport 24 / 579 µs. The locomotors and the
  aircraft missions allocate nothing per frame; objects and anims are
  made per event (a plane, a dropped passenger) and the trail, wake and
  warp anims at the exe's intervals (the pooled allocator, Phase 4).

## Frame rate of the simulation on the G3 (Phase 5)

Measured on the PowerBook G3 Lombard 333 MHz (Mac OS 9.2.2), profile
build, `tools/machw.py autotest ... --set yield_ticks=120`, report
`tools/ra2prof_report.py`; "in-game" counts only frames with a logic
pass. Before = main at 0d6f1a8 (m5.8), after = this branch (perf commits,
4278a30). 800x600 runs use an ini with `[Video] ScreenWidth=800,
ScreenHeight=600` (`--ini FILE`) and `tests/autotest/perf-tactical-800.txt`
/ `phase5-combat-800.txt` (the 800x600 shell has its buttons at x 690 /
720; the map list's second row at 420,215).

| Scene | 640x480 before | 640x480 after | 800x600 before | 800x600 after |
|---|---|---|---|---|
| still (perf-tactical) | 48.7 fps, 20.6 ms | 48.3 fps, 20.7 ms | 33.6 fps, 29.7 ms | 33.3 fps, 30.0 ms |
| scrolling, keys 21 px/frame | 29.3 fps, 34.1 ms | 29.2 fps, 34.2 ms | 19.4 fps, 51.4 ms | 19.6 fps, 51.1 ms |
| economy (phase5-economy) | 29.7 ms (34 fps), p95 33.2, 21 frames > 50 ms | 24.7 ms (40 fps), p95 25.7, 6 > 50 ms | — | — |
| build (phase5-build) | 30.3 ms (33 fps), p95 32.8, 14 > 50 ms | 24.8 ms (40 fps), p95 25.1, 6 > 50 ms | — | — |
| busy combat (phase5-combat) | 40.8 ms (25 fps), p95 81, 103 > 50 ms, slowest 947 | 28.6 ms (35 fps), p95 38.2, 10 > 50 ms | 55.5 ms (18 fps), p95 97, 161 > 50 ms | 41.7 ms (24 fps), p95 47.9, 20 > 50 ms |

Repeated after merging m5.7 (f6da020): combat 28.7 ms, p95 38.0, 9 > 50
ms; economy 24.75 ms, p95 25.7; still 48.4 fps, keys 29.6 fps.

Logic per frame: economy 5.5 → 0.6 ms, combat 4.9 → 0.7 ms. The
remaining frames over 50 ms after the change: the first frame of the
game (complete redraw plus first loads, 200-530 ms), the autotest's
screenshots (~250 ms each, `shot`), the frame after the game (log
close), and in combat two to four frames with the audio service
(Call_Back) at 20-46 ms. The scroll segments' worst frames are the
shots, too; their 60-70 ms frames are first-time object art reads while
the view moves (file 28-31 ms inside layers), unchanged by this work.

Causes found, by size:
- The debug log opened, appended and closed RA2PPC-Debug.log per line:
  ~4 ms each on Mac OS 9 (catalog lookup plus the close writing the
  catalog), 5 of the 6 ms "logic" per economy frame (every shot, bale and
  order logs a line). Now buffered (Platform/sdl.c, 16 KB): written in
  the idle wait at most once a second, when full, at the latest 5 s
  after the oldest line, and at shutdown/atexit; on the Mac with
  PBWriteAsync on the open file. A synchronous write that met a spun-down
  disk cost 400 ms in one frame. `log_flush=line` in options.cfg brings
  the per-line writes back (crash hunting). The autotest still sees each
  line at once.
- SidebarClass::Add (0x0067C530) and Recalc (0x0067E1C0) call vtable
  +0x38 with 0; in MouseClass's vtable (0x0079A954) slot 14 is
  0x004E09A0, MapClass::RedrawSidebar. The port called Flag_To_Redraw
  (slot 7, 0x0059F510, a complete redraw): every production start or
  change cost a complete tactical redraw (tiles 46 + shroud 20 ms, about
  100 ms) the next frame. Same mistake as TabDataClass::AI in Phase 4.
- Building placement read the buildup shape (`xxMK.SHP`,
  DemandLoadBuildup, Building_Type_Buildup) in the placement frame:
  150-450 KB, 40-430 ms with a sleeping disk. Port only: the factory
  starts a background read of that file when it starts the building
  (Building_Type_Prefetch_Buildup → RA2PrefetchFile, PBReadAsync into a
  buffer that ReadFile takes when the same range is read; Platform/
  win32_file.c, four slots); the MCVs' buildings at game start. The load
  itself is unchanged.
- The exe redraws the cells whose shroud changed in their rectangles
  (dirty cells and redraw rects, 0x006A33F0, TacticalClass +0xE0,
  0x00ABE5B4; not reconstructed). The port had only complete redraws.
  Stand-in in Tactical.cpp: Render mode 1/3 collects visible cells with
  CellClass::NeedsRedraw (+0x138, set by Reveal_Area3), up to 24 cells /
  40000 px a frame, merges overlapping rectangles, empties their Z and
  alpha and redraws them as strips. Host shots: identical to main except
  the newly revealed shroud edge, which main did not redraw (no seams).
- Draw_Shroud_Shape writes runs with one ring-buffer wrap test per run.
- Port only: the samples of the start objects' weapon reports and their
  warheads' anims are read before the first frame (VocClass::Preload).
  The exe reads a sample at its first play (2-21 ms each on the G3). The
  remaining audio frames were not changed measurably by this; see todo.

Steady state, 640x480 combat (ms per frame): tactical 21-23 (layers 5-7,
tcopy 5.5, doblit 6.4, drawit 3.7), blit 9, logic < 1, audio 0.2-11.
800x600: tactical 33 (tcopy 10.3, doblit 11.7, layers 6), blit 14.8;
800x600 is render-bound and below 30 fps in every scene. 60 fps
(skirmish GameSpeed=1) is out of reach at either size with the current
renderer; 30 fps (campaign) holds at 640x480 in economy and combat, and
scrolling stays at 29 fps.

New profiler zones: triggers (Triggers_AI, Teams_AI, House_Triggers_AI),
tiberium, objects (the object AI loop), combat (Logic_Combat_AI),
factory, houses, log (the log writes), audio (Call_Back in Main_Loop).
`env RA2_FILE_TRACE 1` in an autotest logs every file open and read with
its time ("file: open ...", "file: read PATH at OFF, N bytes, N us").

### Combat logic and path finding on the G3 (Phase 5 finishing, combat)

The PowerBook showed phase5-fight at about 28 fps with 2115 us of logic
per frame and a slowest logic frame of 86 ms. On the host at -O0 the
logic went from about 116–164 us to 56–64 us per frame (G3 estimate
0.85–1 ms with the 15–17x host/G3 ratio); phase5-ai is at 32 us.

- (V) Blocked units, exe chain: DriveLocomotionClass::Start_Of_Move
  0x004A2670 asks Can_Enter_Cell; for MOVE_DESTROYABLE (5) and
  MOVE_FRIENDLY_DESTROYABLE (4) the first pass (retry) clears the path,
  zeroes the PathDelayTimer and recurses; the second pass (no retry), at
  0x004A3B14, takes the cell's object (CellClass 0x00471830), and if it
  is not an ally (0x004E5580) calls Override_Mission(MISSION_ATTACK, obj,
  0) (vtable +0x1DC); with no object a wall overlay (+0x278) is attacked
  through the cell. FootClass::Override_Mission 0x004C7AC0 keeps NavCom
  (+0x494) in +0x498, TechnoClass 0x006CD840 keeps TarCom (+0x228) in
  +0x22C, then MissionClass 0x00594D20, SetTarCom (vtable +0x370) and
  Assign_Destination(0, true) (vtable +0x410). Restores: 0x006CD880,
  0x004C7B00. The port lacked the second pass: blocked units searched a
  new path every frame (phase5-fight 1293 searches, now 71). Now
  Foot_Attack_Obstacle (Foot.cpp) does the chain from Drive and Walk.
  Port differences: the first techno of the cell instead of
  0x00471830's point pick; Restore_Mission is not called afterwards.
- (V) A crusher's Drive_Can_Enter override treats 4/5 as OK when
  `[cell+0x44] == 0` (OverlayTypeIndex); the port matches.
- (V) Buildings do not change passability (0x00478F40): the subzones
  stay as they are when a building is placed. The exe recalculates them
  per cell from cell code (0x00475CB7, 0x00476241) and building code
  (0x0043EC88) through ResetZones 0x0054FB20 and RecalculateSubZones
  0x00566340 (about 0xC50 bytes, not ported). The frame-26 spike of
  phase5-combat (15 gather paths, 12 fail their first hierarchical try,
  5.3 ms host, ~85 ms G3) is the same in the exe.
- (V) Map_Cell_Number = RowLength*Y+X with RowLength = w+h+1, the A*
  Stride: the search index is the zone-table index.
- A* (same searches, same results; RA2_PATH_STATS checksums equal on
  every frame of phase5-sov01-play): a visited non-goal cell skips
  Can_Enter_Cell and Step_Cost (the exe tests the visit before them and
  drops the cell anyway); Step_Cost only for passable cells; zone lookup
  by the search index; the visit counts and distances (+0x18..+0x24,
  four arrays) packed as {count, distance}; Is_Within_Usable_Area on
  the cell without a second map lookup. phase5-sov01-play frame 4409
  (the player's order to ~50 conscripts; 69 searches, 81609 nodes, sum
  957EE04F) at -O2 on the host: 15.3 ms before, 13.0 ms after. What
  remains is spread over Find_Path_Regular (heap, float compares) and
  Find_Hierarchical; Map[] lookups are only 1557 in that frame.
- Tools: `env RA2_LOGIC_SLOW <us>` logs "Logic slow: frame F T us:
  triggers/teams, objects (slowest TYPE us), combat, crates/factories,
  houses" for every logic frame above the limit; `env RA2_PATH_STATS 1`
  logs "Path stats: frame F searches S nodes N us T sum C" per frame
  with searches (C: checksum of the path lengths and directions).

## Campaign playthrough (m5.6, finishing pass)

Goal of the pass (coordinator, 2026-12-01): ALL01 and SOV01 playable from
start to victory and defeat; frame identity moves to the final phase.
Verified on the host build (32-bit Linux) with the scripted player
`RA2_PLAY` (retro68/RA2/CampaignPlay.cpp, tests/autotest/*-play.play);
the reference (ra2ref) was not available to this stream (the shared lock
was held by other streams all session), so the behaviours below are
checked against the exe's code, not against a reference run.

- (V host) Paratroopers: AircraftClass::Drop_Passenger (0x00415510) frees
  the passenger only from the plane's team (0x00415723: ecx =
  [plane+0x4C4]); the dropped infantry stays in its Droppod team and runs
  the team's script (SOV01: guard, then waypoint 31).
- (V host) A cell tag's "entered by" (event 1) springs in
  FootClass::Per_Cell_Process PCP_END (0x004C7220) when the cell has a
  tag and is no bridge cell (+0x140 & 0x500 == 0) or the object is on the
  bridge. SOV01's "Unlock Input 1" (105,131) fires at frame 907 in the
  port. The spy (0x35/0x36) and line (0x19/0x1A) events of the same
  block are not ported.
- (V host) TeamClass::Coordinate_Move (0x006BA1A0): a member farther than
  Rule CloseEnough from the step's cell gets MOVE (or a new destination
  when it has none); near ones idle once their NavCom is gone or within
  CloseEnough and the locomotor stopped. The step is complete when no
  member has a NavCom (a unit's NavCom on its own cell counts as none).
  The zone gathering (0x006BA600, +0x579) is not ported.
- (V host) Script action 9 (deploy, 0x006BB8B0): a member that deploys
  into a building gets UNLOAD when the building fits at its cell - (1,1)
  (Mark up/down around the test); the line completes when no such member
  is left. SOV01's MCV team deploys the construction yard at 107,133
  (frame 772).
- (V host) HouseClass::Who_Can_Build (0x005D5FC0) compares the owner bits
  of the type to build with those of the factory building's type (vtable
  +0x70 on both), not with the house's own country bit: a campaign house
  with Country=Player has its own index and could build nothing.
- (V host) HouseClass::Place_Object (0x004E6950) calls Abandon_Production
  with the PLACE event's id, -1: no queued object is removed, the factory
  resets and the queue's next starts (0x004B9D70). With the placed type's
  index the port removed one queued object per finished one.
- (V host) 0x004B65C0's MEGAMISSION frees a foot from its team (any
  mission but UNLOAD, TeamClass::LiberateMember(this, -1, 1)); ALL01's
  Tanya (team 094F68EC) otherwise walked back after every order.
- (V host) High bridges: OverlayClass's Unlimbo (0x005DA970) calls
  0x004732D0 (0x18/0xED direction 0) or 0x00473700 (same code; 0x19/0xEE
  direction 6) unless the cell's slope (+0x11C) is above 4. It sets on the
  overlay's cell 0x80|0x100|0x200|0x1000|0x10000 (+0x800 for direction 0,
  +0x400 when destroyed instead of 0x100..), on the next two cells along
  the direction 0x100|0x1000|0x10000 (the first also 0x200), on the third
  0x1000, on the cell against it 0x100|0x200|0x10000, and +0x2C (the
  owner cell, not ported). 0x100 is the deck the path finder walks (level
  + 4). The exe keeps OverlayData across it; the OverlayDataPack decides.
- (V host) ZoneConnections (map+0x4C, 16-byte records From, To, intact,
  tunnel), built by 0x0054FDA0 from every BridgeSet/WoodBridgeSet ramp
  tile (16 tiles each) whose sub-tile starts a bridge (0x007E0244 by
  tile, direction 0x007E0284: 2 east or 4 south), walking to the tile
  whose sub-tile ends one (0x007E02C4); a cell on the way without 0x100
  marks it broken. The intact ones link the two ramps' areas
  (0x0054EBD0's end, reverse order, lower << 16 | higher) and, per
  subzone level, the ramps and the cells beside them on the lane
  direction 0x007E0454 (0x00564B60, From's zone << 16 | To's). The deck
  branch of GetMovementZoneType (0x0054F8F0), Zone_Cell (0x00564F70),
  Find_Bridge_Connection (0x005500D0) and Bridge_Exit_Cell (0x00565610)
  use them. SOV01: 20 connections (the Pentagon's bridge 60,62 - 60,71);
  ALL01: 2. Conscripts cross to the Pentagon (frame 3005 order, 35 of 45
  near 61,48 at 5098). Not ported: tunnels, the fallback 0x005653C0,
  destroyed bridges (action 63, BlowUpBridge 0x00473000), the low-bridge
  marks 0x00568B00.
- (V host) SOV01 from the start to the win: frame 150 paradrop, 776 "Con
  Yard Exists", 907/967 "Unlock Input 1/2", base and 29 queued conscripts,
  the army over the bridge; the four Pentagon buildings blown up by the
  harness (the infantry's approach to a far target is not in this
  branch) spring "Pentagon 1..4" (event 57), "Win Condition 1" (locals
  1..4), "VICTORY!" 150 frames later, action 1, Do_Win.
- (V host) ALL01: Tanya swims off Liberty Island (AmphibiousDestroyer) to
  62,86 after the player's order; the Dreadnoughts blown up by the harness
  fire "Objective 1 Complete" (event 11 of BadGuy2); Tanya's death fires
  "Enable Failure" (event 48) and 45 frames later "Mission Failed"
  (action 2), Do_Lose.
- Not ported (each blocks part of a real playthrough): the campaign's
  score and next mission (0x0058F510 MapSel, 0x0058F620, the win movies
  0x005A07F0 in Do_Win 0x0065D7F0) and the lose box; trigger actions 14
  (change house: ALL01's fort), 63 (bridges destroyed at the start of
  both missions: the port keeps them, so the routes differ from the
  original), 108 crates, 41/88 anims, 99 ambient sounds, 100 movies, 113
  cheer, 114/115 sidebar; team script actions 1 (attack waypoint), 46
  (attack enemy building), 19 (panic); reinforcements by cargo plane
  and transports (spiral placement instead); Tanya's C4 on ships.
- (V host) The tag events of a death: ObjectClass::ReceiveDamage
  (0x005D3D20) calls vtable +0xDC when the strength reaches 0;
  TechnoClass's 0x006CED90 springs "attacked by anybody" (6) and 4 with
  a killer, then for a non-unit "destroyed by anybody" (7, with a
  killer), "destroyed by anything" (48) and 29; UnitClass's 0x00707ED0
  springs 7, 48 and 29 itself before it (unless +0x290 ShouldReplace,
  not ported). Each spring is followed by an IsActive/tag test. ALL01's
  "Enable Failure" (event 48 on Tanya) needs it. The damage-level events
  of 0x005D3D20 (0x26..0x2C) are not ported.
- Logic time (host, RA2_FAST, 32-bit Linux, a loaded machine with other
  streams): before this pass phase5-all01 112 us and phase5-sov01 155 us
  per frame (531 frames each, unchanged after it: 112 / 210 us under
  load); the plays: phase5-sov01-play 6842 frames, 227 us per frame,
  slowest 31.7 ms (a single frame; located in pass 2: frame 4409, the path
  searches of the conscripts ordered at once, see below);
  phase5-all01-play 1351 frames, 51 us per frame, slowest 0.4 ms.

## Campaign pass 2: bridges, win/lose flow, actions, damage events (m5.6)

Host build (32-bit Linux, RA2_FAST, seed 0x01D1B1A1) with the scripted
player; the reference comparison through ra2ref with RA2CRC_TRIGGERS
(tools/ra2crc, 3f663f5). Commits 980af74 .. 63c9b6e on the campaign
branch.

- (V host) Bridges fall (action 63, 0x006AFD80): 100 damage with Rule's
  C4Warhead at the waypoint and 0x55 leptons diagonally around it, then
  up to four hits on the deck (0x00569090: the owner's frame 0..5 -> 6,
  9..14 -> 15 on the first hit, the next one collapses it). The
  connections within 3 cells break (0x005501A0, 0x00566C30 unlinks the
  subzones) and the areas are rebuilt (0x0054EBD0). Port: the collapse
  runs at once over the span; the falling pieces and the broken ramp
  tiles (0x005510A0, 0x00550EB0) are not ported.
- (V host) Bridges repaired: an engineer entering a BridgeRepairHut
  (InfantryClass's Per_Cell_Process 0x00500FE6) calls 0x00555A60; the
  port places the recorded span's deck overlays again, restores the
  connections (0x00550230, 0x00566F90 links the subzones) and rebuilds
  the areas. SOV01-play repairs bridge 2 and walks over it.
- (V host) A queued mission counts in Can_Enter_Cell and Set_Head_To:
  the exe calls vtable +0x16C (Get_Mission 0x00594770, the queued
  mission when there is one), not the current mission.
- (V host) Init_Secondary_Mixfiles 0x00515E70 without discs (0x00850828
  == 1): every MAPS*.MIX (0x007DBFA0) and MOVIES*.MIX found by
  FindFirstFile/FindNextFile is mounted (attributes 0x116 skipped; the
  first as MapsMix/MoviesMix, the others in the vectors 0x00837468 /
  0x008374A0). SOV02T.MAP lives only in MAPS02.MIX.
- (V host) Do_Win 0x0065D7F0: MapSel 0x0058F510/0x0058F900 reads
  MAPSEL.INI ([side] stage of the won map, its first link) and
  Start_Scenario starts the next mission; SOV01 -> SOV02 (Side Nod,
  stage Sov01), ALL01 -> ALL02 (ALL02s.MAP, stage 3; phase5-all01-win,
  Do_Win at frame 1433). Do_Lose 0x0065DEC0 asks TXT_TO_REPLAY ("Diesen
  Einsatz wiederholen?", Ja/Nein); Ja restarts the mission. Run_Game
  carries on with the started scenario. Not ported: the score screen
  0x0058F620, the movies (0x005A07F0), the map choice screen.
- (V host, ASan) The second Start_Scenario re-initializes the rules
  (RulesClass::Initialize frees and re-reads the types); the port's
  "once per rules file" caches (Combat.cpp's CombatRules with the Wake,
  InfantryExplode, FlamingInfantry, InfantryHeadPop and InfantryNuked
  anims; Production, Objdraw, UnitHarvest, Super) compared only the
  RuleINI pointer and kept the freed AnimTypeClass pointers: a hover
  unit's wake on SOV02 and ALL01's replay crashed. They re-read when
  RulesGeneration (counted in Initialize) changes.
- (V host) Trigger actions: 14 (change house, Set_Owner 0x006CD940 /
  BuildingClass 0x00444660 partial), 41 (anim at a waypoint, flags 0x600,
  IsInert), 88 (ParticleSystemClass at the waypoint cell's floor), 100
  (returns false: nothing), 108 (Map_Place_Crate), 113 (every infantry
  of House_By_Country(Value) cheers: Can_Cheer 0x00509670 mission 5 or
  11 and sequence 0, 9, 10 or 0x20, Cheer 0x005096B0 Do_Action(0x20),
  Rule CheerSound +0x1C0), 114 (sidebar tab when the column has
  buildables, 0x0067D990), 115 (cameo flash, TechnoTypes 0x00A40AB8,
  0x006822B0). 99/116 (ambient sounds) are logged.
- (V host) Team script actions (jump table 0x006B8768): 1 attack
  waypoint (0x006BB020, Coordinate_Attack 0x006B9BB0, done when no member
  has ammo), 19 panic (vtable +0x49C on each member: PanicDurationLeft
  300 unless Fearless), 46 attack enemy building (0x006BC6D0 with
  0x006BCF70: type BuildingTypes[arg & 0xFFFF], method arg >> 16: 0/1
  threat, 2 nearest, 3 farthest; TeamType +0xEF OnlyTargetHouseEnemy).
- (V host) ReceiveDamage 0x005D3D20 springs the damage tag events: half
  strength 0x27 (with the source) then 0x2A, red 0x28 then 0x2B, the
  first damage from full strength 0x26, 0x29 and 0x29 with the source;
  after the death part 6 and 0x2C with the source unless the object
  died. The tag's IsActive is tested between springs.
- (V ra2ref) ALL01 (no player input, 21 triggers to frame 1654): the
  port matches the reference frame for frame to 1500 (Create Crates 15,
  Initial Audio 75, Unlock Input 210, Start Scroll / Enable Cargo 1 450,
  Enable Objective 1 645, Start Transports 660, Unlock Input 2/3/4
  750/825/840, Enable Cargo 3 1200) except Mission Start 2 (ref 1, port
  0) and Mission Start 3 (ref 46, port 45); "Transport Retreat 1/2"
  (event 36, ref 993 and 0) never fire in the port (the transports'
  reinforcement path 0x0063A050 is not ported).
- (V ra2ref) SOV01 (to frame ~2360): frame-exact to 570 except Lock
  Input and Start Ambients 2/5 (ref 1, port 0) and Panic Fat (ref 257,
  port 256); "Iwo Jima Sound" (event 32 on 209, house Other3) fires at
  744 in the ref and never in the port; Unlock Input 1/2 and Enable
  Objective 1 come 23 frames early (port 907/967/1087, ref
  930/990/1110). Recordings: ~/.cache/ra2-ppc/ref-recordings/
  campaign-{sov01,all01}/ (compare-port.txt).
- (V host) The 34 ms frame of phase5-sov01-play is frame 4409: the
  player's move order of the ~50 conscripts to the Pentagon (61,48)
  right after bridge 2 is repaired. All of it is path finding: 70
  AStarClass::Find_Path calls in that frame, all hierarchical, none
  failing, 81810 A* nodes (1180..1187 per search; paths of 108..115
  steps). 50 are the first searches of the walkers; 20 are a second
  search of the same walker in the same frame: Update_Pathfinding
  (0x004C3000) ends with PathDelayTimer = {Frame, ?, 0} (0x004C3588),
  so a walker whose first step is MOVE_MOVING_BLOCK (another conscript
  starting off) searches again at once with mode 1 (WalkLocomotion's
  blocked branch). The exe does the same, so the frame is the exe's
  cost; nothing spreads the searches over frames. Host times (32-bit
  Linux): -O0 36.8 ms (the coordinator's 34 ms), -O2 19.0 ms. perf
  (cycles:u, -O2) puts the search's time in Find_Path_Regular itself
  (cache misses on the neighbour's CellClass, ZoneCells and the visited
  arrays), Can_Enter_Cell, MapClass::operator[], Fast_Sqrt (New_Node's
  heuristic) and Find_Hierarchical. The port's open heaps now keep each
  key beside its pointer (no node loads in the sifts) and the visited
  test runs before the corridor test (both only skip a cell): the same
  81810 nodes, the same game (trigger and play logs identical at -O0),
  -O2 15.9 ms (-16 %), -O0 32.5 ms (-12 %). On the G3 the frame stays a
  visible stall (estimate 0.2..0.5 s; measure on the PowerBook); a real
  cure needs a compact per-cell table for the search (flags, level,
  zone, visited in one array) or spreading the searches over frames,
  which the exe does not do (owner's decision: it would change the
  simulation).
- Also seen: one conscript (UniqueID 1025166, 93,120 -> 94,120) searches
  a 2-step path (201 nodes) every frame from about frame 4400 on.
- Logic time (host, RA2_FAST, -O0, loaded machine): phase5-all01-play
  3729 frames (lose, replay, again) 93 us per frame, slowest 0.9 ms;
  phase5-all01-win 1433 frames to Do_Win; phase5-sov01-play to SOV02
  (ASan build) 8266 frames, SOV02 then 1365 frames at 401 us per frame
  (ASan), slowest 4 ms.

## Campaign pass 3: transports, score screen, trigger order (m5.6)

- (V host, ra2ref) The map's [VariableNames] are the scenario's local
  variables, "index=name,value" (0x00661770); the global names come from
  the rules' [VariableNames] (0x0065F385). ALL01's "Transport Retreat 2"
  (local variable set, event 36) fires at frame 0 as in the reference.
- (V host, ra2ref) Reinforcements (action 7 and the team types' Reinforce)
  run Create_Group 0x00639DA0 and Place_Group 0x0063A050. Create_Group
  builds the task force; a Full type with passengers is a transport (a
  unit, or an aircraft when the task force has an air transport,
  0x006BD810); transports are chained apart from the others, the first
  one takes the others as Passengers; an aircraft transport with an
  unloading script starts in the air (SpawnedInAir); VeteranLevel 0/2/3
  gives -0.25/1.0/2.0; Full fills Storage; every member IsInitiated.
  Place_Group puts the group at the house's Edge when the waypoint is
  outside the usable area (not tunnel, not droppod) and otherwise at
  Map_Nearby_Location of the waypoint; facing dir << 13 (aircraft
  -0x8000), Unlimbo under ScenarioLoading++; a member that does not fit
  tries the eight neighbour cells (ReinforceAdjacent tables, MOVE_OK);
  if none fits, it and the rest of the group are deleted; non-aircraft
  get GUARD. Team script action 8 (0x006BD4B0, unload): gathering, the
  passengers' UNLOAD off building cells, then argument 1/3 frees the
  passengers and 2/3 the transports (TransportsReturnOnUnload sends them
  back to the archive target); action 37 deletes every member. ALL01's
  "Transport Retreat 1" fires at frame 993 as in the reference.
- (V host, screenshot) The campaign score (stlscore.cpp, 0x0069A650):
  only Do_Win calls it, unless [Basic] SkipScore=yes; Do_Win stops the
  mission timer first (Scen +0x61C += now - +0x614; +0x614 = -1; the
  timer is timeGetTime >> 4, started in Start_Scenario). The side's art
  (0x006F2710, soviet = !IsAllied): A/SSCRBK{SM,MD}.SHP background,
  A/SSCRT title, A/SSCRA animation, A/SSCORE.PAL convert; 0x006F3BF0
  draws the shell frame and the background, then dialog 0x103 runs
  (0x0069A7D0): par time ParTime[difficulty] from [Ranking]
  ParTimeEasy/Medium/Hard ("hh:mm:ss" read by 0x00510460 into
  ((h*60+m)*60+s)*60, default 0xE10), elapsed time ("%02d:%02d:%02d" of
  t/216000, t/3600%60, t/60%60), UnderPar/OverPar Title and Message
  (CSF names from [Ranking], over par when the minutes exceed the par's),
  kills of the human houses (exe: the four KilledX trackers, port:
  Victory.Kills), the animation 0x72B (rect 0x005E6450 by side, +0x50 at
  800 wide), theme SCORE; on 0x4EC the animation starts, on its wrap it
  goes on from frame 0x1D; Continue (0x423) closes. The sound of Rules
  +0x1A8 through the AudioController is Phase 6 (logged).
  phase5-all01-win: ALL01 → score (Staff Sergeant title, par 00:15:00)
  → Continue → ALL02.
- (exe) MAPSEL: 0x0058F900/0x0058FA20 have no interactive map choice in
  1.006; Do_Win takes the stage's first link (port as before). The
  pass-2 note "score screen 0x0058F620 not ported" is superseded: the
  campaign score is 0x0069A650 (above); movies stay Phase 6.
- (V host, ra2ref) Trigger order: TagClass::Spring 0x006B3DF0 calls
  AnnounceExpiredPointer at once for a volatile tag that fired;
  LogicClass::PointerGotInvalid 0x0053E110 and MapClass vf19 0x00559E55
  take it out of the logic list 0x00866164 and the map list 0x0086623C
  without moving the loops' indices, so the next tag in the list is
  skipped that frame (the tag's delete stays deferred). With that the
  port matches the reference: SOV01 Lock Input and Start Ambients 2/5 at
  frame 1, Panic Fat at 257; ALL01 Mission Start 2 at 1, Mission Start 3
  at 46.
- (exe, V host) Event 32 (building exists) is a house event: the house's
  building tracker +0x5460 (indexed by the type's +0xB90) for Value
  (0x006E6558, 0x00491D10). SOV01's "Iwo Jima Sound" (Other3, type 209 =
  CAWASH19, the Iwo Jima memorial, made CanBeOccupied by the map) fires
  when Other3's "Occupy Memorial" conscript (paradropped at 214; script
  3,46 then 46 with 0x200D1 = type 209, nearest) garrisons it. In the
  port the conscript reaches 93,120 at ~725 but a CIV2 (Civie1, Guard)
  stands in the waypoint cell 94,120: the walker re-searches its 2-step
  path every frame, its locomotor never stops, so Coordinate_Move
  (0x006BA1A0: idle only when the NavCom is within CloseEnough and the
  locomotor stands) never ends the line. The cause is the walker's
  blocked-destination behaviour plus garrisoning (not ported), not the
  trigger code.
- (V host) SOV01 Unlock Input 1 (event 1, entered by house 13 = Player,
  cell tag 105,131): the three paratrooper teams switch to the move line
  at 661 in port and ref (guard 34); the port's walkers reach the tag at
  907, the reference's at 930. Not ported in Coordinate_Move: the
  gathering loop (members without IsInitiated +0x579 walk to the team's
  zone until within Stray; TeamClass::Add 0x006B8CC0 sets IsInitiated
  only for the first member; TeamClass::AI sets it for all when the team
  starts reforming or forced active; the zone is Calc_Center 0x006B9610,
  recomputed each AI while the team moves) and 0x006BA600 (+0x7C);
  either may account for the 23 frames. Left open: it needs a position
  trace of the paratroopers in ra2ref to decide.

## Campaign memory: the second mission on the PowerBook (m5.6)

- (V PowerBook) phase5-all01-win died while it loaded ALL02 after the
  score screen. Cause: Init_Theater 0x00519E70 keeps GENERIC.MIX (15.8 MB
  cached) mounted when a snow scenario follows one of another theater,
  and SNOW.MIX (18.4 MB) is cached beside it. ALL01 (URBAN: GENERIC +
  URBAN.MIX, 18.5 MB) → ALL02 (SNOW) needed about 15.5 MB more than the
  PowerBook had left (host, mallinfo2: in use 92.9 MB after ALL02's load
  against 69.1 MB after ALL01's). A snow scenario started first never
  mounts GENERIC.MIX. The port now drops it for the snow theater (port
  deviation, Init.cpp; the art is the same as at a fresh snow start).
  With that: 77.4 MB in use after ALL02's load (host).
- RA2LogMemory (ra2_platform.h): "memory: <step>: ..." at the load steps
  (before/after the map INI, scenario cleared, rules read, scenario
  read), "mission won", "score open", "score closed". Mac: FreeMem,
  MaxBlock and mac_alloc's pool (chunks, small and large blocks in use);
  host: mallinfo2. A failed operator new logs "memory: out of memory"
  before it throws.
- Scenario clear frees little: ALL01's objects and cells are ~1 MB; the
  rules types are freed and re-read in Rule.Initialize. The score art
  (SSCRBK/SSCRT/SSCRA) holds 5.4 MB while the screen is open and is
  freed when it closes.
- PowerBook (2026-12-02, build-german-debug with bcf1807, yield_ticks
  120), free / largest block:
  - phase5-all01-win (pass, 98 s): before ALL01's map INI 52.1/50.5 MB;
    rules read 26.3; ALL01 read 19.2; won 12.0/11.9; score open 6.5;
    score closed 11.8/6.4; ALL02 cleared 11.8; rules read 12.7/5.8; ALL02
    read 10.8/5.3; ALL02 running 10.0/5.3.
  - phase5-sov01-play (pass, 341 s): SOV01 read 17.8; won (frame 8265)
    10.1/10.0; score open 4.5; score closed 10.0/6.5; SOV02 rules read
    10.6/3.4; SOV02 read 10.6/3.4; running 10.2/3.4.
  The largest free block shrinks after the score (a ~100 KB block left
  between the freed art and the rest, probably the SCORE theme's stream)
  and after the second load: 3.4 MB in SOV02. A later request above that
  (a movie's buffers, Phase 6) would fail; watch it.

## Crates and the multiplayer start (m5.x, finishing pass)

Stream "skirmish-start" (port RA2/Crate.cpp). (V) = verified on the host
build against the exe's code or against ra2ref.

- Crate slots: MapClass +0x154 holds 256 slots of {CDTimer regen (start,
  unused, left), CellStruct cell}; an empty slot has cell (0,0).
  0x004939A0 puts a crate into a slot: the regeneration timer is
  ftol(lo + (hi - lo) * R(0, 0x7FFFFFFE) / 2^31) with lo = CrateRegen *
  1800 and hi = CrateRegen * 450 (minutes to frames at 15 fps, so the
  range runs "backwards"; chop mode). 0x00493930 empties a slot (the
  timer keeps running), 0x00493AD0 puts the crate overlay (a new
  OverlayClass, ++Scen.UniqueID, OverlayData 0xFF = random goodie),
  0x00493C80 removes it. (V, code)
- MapClass::Place_Random_Crate 0x0054E410: up to 1000 tries of
  R(0, ArrayWidth-1) + ArrayX, R(0, ArrayHeight-1) + ArrayY, then the
  nearest free cell (NearByLocation, speed 5 on water, 1 otherwise).
  Crate_AI 0x0054E300 runs in LogicClass::AI after the objects and before
  the factories and houses: an expired slot timer with no crate puts a
  new random crate. (V, code)
- Start crates (Multiplayer_Start 0x0065E8C0): max(CrateMinimum, human
  players), capped at CrateMaximum, only with the session's crates on.
  In the reference (MP06T2, one human, seed 0x001D890C) exactly one start
  crate: two R(0,103) draws for the cell and one draw for the timer in
  the RND trace. (V, ra2ref trace, recording
  ~/.cache/ra2-ppc/ref-recordings/skirmish-start-trace40.txt)
- [CrateRules] numbers (part of 0x006469B0): defaults CrateMinimum 1,
  CrateMaximum 255, CrateRadius 0x280, CrateRegen 10.0, SoloCrateMoney
  2000; Silver crate = HealBase, Wood and Water crates = Money.
  [Powerups] (RulesClass::Read_Powerups 0x0064D490): per goodie "weight,
  anim, water, value". rules.ini weights: Armor 10, Firepower 10,
  HealBase 10, Money 20, Reveal 10, Speed 10, Veteran 20, Unit 20, the
  rest 0. (V, code and rules.ini)
- CellClass::Collect_Crate 0x00476CC0: a goodie of 0xFF draws by weight;
  then the fallbacks to Money (Unit when the house is over the unit
  limit, Armor/Firepower when the bias is not 1.0 or the techno has no
  weapon, Veteran when the type is not Trainable or already elite, any
  goodie without the Water flag on water). Then the crate is removed and
  (crates on) a new random one placed, and the goodie applied: Money
  (value + R(0, value) credits, SoloCrateMoney in solo games), Unit (the
  first CrateGoodie unit type the house can own, near the cell;
  HARV/CMIN/MCV are legitimate picks), HealBase (all of the house's
  objects), Reveal (Map_Reveal_All 0x0055A120), Armor/Speed/Firepower/
  Veteran (every ground-layer techno within CrateRadius, any owner). The
  goodie anim plays at the cell's floor + 200. (V, host autotest
  phase5-crate)
- TechnoTypeClass::Trainable defaults to true (ctor 0x006D9B40 sets
  +0xA9A to 1); the port had false, so veteran crates fell back to money.
  (V, code)
- Movers collect crates: DriveLocomotion's Start_Driver and two-cell
  track, WalkLocomotion after the subposition. A refused move (the crate
  put the unit into limbo, e.g. a unit crate on the destination) stops
  the mover. Ship, Hover, Mech and Teleport locomotors do not collect
  yet.
- Computer house start (0x0065EA31 inside Multiplayer_Start): the enemy
  timer at House +0x5530 starts at (Frame, AIHateDelays[difficulty]),
  and the house gets ftol(MultiplayerAICM[difficulty] * 0.01 *
  Available_Money) extra credits (rules.ini: hard +400%, i.e. 5x the
  start money). (V, code)
- Reference vs. port draws (seed 0x001D890C): the reference ends the
  pre-game at Next1 71 and draws 5 times per idle frame (2 ore mines,
  3 house AI). Still different in the port, all draw-order details for
  the final phase: 4 house draws in the reference vs. 10 in the port, a
  "ranged 0 0" facing draw after each start unit (0x005B82B7/0x005B82D6)
  that the port lacks, 255 ore-twinkle draws vs. 272-275, one extra
  growth draw from 0x006E9E4C. Tiberium growth and spread at frame 0
  have the same structure in both (growth draws, then spread triplets
  R(0,7), R(0,11), plain). Comparison method: RA2CRC_TRACE in the
  reference and RA2_RND_TRACE in the port, grouped by caller.
- Host logic time with crates: about 75 us per frame (MP06T2, no change
  from before the crates).
## In-game menu, leave path, score return and clock (m5.9, finishing pass)

Reconstructed from game.exe 1.006 (addresses in re/symbols/functions.csv,
code in RA2/GOptions.cpp, RA2/GameDlg.cpp, RA2/Conquer.cpp, RA2/UICmnds.cpp,
RA2/Ownrdraw.cpp, RA2/HouseWin.cpp). (V) = checked against ra2ref
(640x480, MP06T2 skirmish; scripts in ~/.cache/ra2-ppc/ref-recordings/
ui-*.txt).

- Escape is OptionsCommandClass; it queues EVENT_OPTIONS (0xC) through
  0x00623550. The event sets SpecialDialog (0x00A40D48) to 1 unless a
  recording plays back. Special_Dialog (0x00481850) runs between Main_Loop
  frames in 0x00481BF0: it returns at once while a win, lose or restart
  is pending, shows the mouse and loops over the state until it is 0:
  1 the menu (0x004DD7D0), 2 the network surrender, 3 the leave question
  (0x004DDF20), 4 keyboard (0x005DA360), 5 game controls (0x004CF920),
  6 sound (0x00688CD0), 7..9 network. Keyboard and sound return to 5, 5
  returns to 1. Afterwards UpdateWindow, a complete map redraw, the
  keyboard queue is cleared and the scroll keys are released.
- The menu's template comes from SessionType: 0 (campaign) and 5
  (skirmish) 0xB5, 4 0xFF, else 0xBBA. 0xB5: Fortsetzen 0x686, Spiel-
  steuerung 0x521, Laden 0x51E, Speichern 0x51F, Loeschen 0x520, Mission
  abbrechen 0x522; Set_Load_Buttons (0x004DDE00) enables load and delete
  when save files exist. (V) layout and texts: 100.00 % of the pixels
  equal at 640x480.
- The leave question 0xB6 (0x004DDF90): 0x6C9 "GUI:Leave" answers 2, which
  queues EVENT_EXIT (0x006236B0); 0x712 is "GUI:Restart" (5) in a
  campaign, "GUI:Observe" (4) in a network game and hidden in a skirmish.
  Answer 3 queues DESTRUCT (HouseClass::Flag_To_Die) and EXIT, answer 4
  DESTRUCT alone. (V) 100.00 %.
- Game controls: template 0xBBB in game, 0xF5 outside (FrontEndMenus
  0x00A40958). The speed slider's position is 6 - GameSpeed; the label
  tables are 0x7D83C0 (speed), 0x7D83DC (scroll), 0x7D83F8 (detail),
  0x7D8404 (difficulty). The speed row is hidden in a campaign and while
  observing. "Zurueck" applies the values (0x004CFA00) and saves the
  settings. (V) 99.86 % (the slider thumbs: the two ini files differ),
  99.93 % after two clicks on the speed slider.
- In_Game (0x00672F10) is Session +0x3080, set by 0x00672DE0 when the game
  loop starts, cleared by 0x00672E70 in 0x0053F840 before Do_Win/Do_Lose.
  While it is set the owner-draw dialogs use the game's interface as
  their frame (0x006F4620: BKGDSM/MD/LG with UIBKGD.PAL, then with
  SIDEBAR.PAL the credits, top, radar, side1, the SIDE2B rows, side3,
  addon, LSPACER clipped to width - 168, LENDCAP frame 2 and RENDCAP), the
  column and bottom buttons SIDEBTTN.SHP (frames: pressed 1, flash 2,
  else 0) at X = width - 0x93, row ((centre - 0xC6) / 0x2C) from SIDE2's
  Y, the bottom buttons resting on SIDE3, the bottom controls on ADDON.
  Button positions at 640x480: column x 553, y 239/264/289/314/339,
  "Fortsetzen"/"Zurueck" y 414.
- Select_Game's start choice is SessionType: 0 the main menu (0x12), 4
  0x11, else 0x10, the skirmish set-up. The exe keeps SessionType 5 after
  a skirmish, so EXIT and the score dialog both lead back to the
  skirmish set-up (V). EXIT in a skirmish ends the game without a score
  (V).
- The score dialog (0x005AAA40) is drawn over the side's picture: 0x006F2A30
  loads MPASCRNS.SHP / MPASCRNL.SHP (Allied, Scen +0x2239 set) or
  MPSSCRNS.SHP / MPSSCRNL.SHP (Soviet), S at 640 pixels wide, with
  MPASCRN.PAL / MPSSCRN.PAL; 0x006F3CD0 draws the shell frame with the
  picture in the main screen's place into the hidden surface, DoBlit
  shows it before and after the dialog, 0x006F2AB0 frees it. Not
  compared with the reference (a won skirmish in ra2ref takes a whole
  game).
- RA2 1.006 has no pause command (no PauseCommandClass among the command
  classes); the menu itself pauses: PauseGame 0x0065C040 / ResumeGame
  0x0065C140 stop the elapsed-time timer and the sound. The port's menu
  stops the game loop (no frames run) but does not pause the sound and
  the timer.
- Sidebar clock: the 50 % GCLOCK2 wash (SidebarDrawer, BlitTransLucent50
  / RLEBlitTransLucent50 with the surface's half mask 0x00852FD0) draws
  on the host at the current tip and at the m5.9 tip (dba9334), for a
  cameo clicked with the mouse, through the production harness and on
  the storm's cameo; the sweep opens clockwise and "Bereit" follows, as
  in ra2ref (V, by eye: the reference's wash is the same light blue
  cover with the opened wedge; the two runs' build times differ, so no
  pixel share at equal progress). The "draws nothing" report was not
  reproducible on the host. PowerBook (RGB555, run 20261201-202758,
  phase5-build): drawn as on the host; the washed patch's mean colour is
  identical to the host's (89,143,173; ra2ref 88,140,170), 96 % of the
  fully covered cameo's pixels within 8 of the host (555 against 565
  quantisation). The half mask (0x00852FD0) is built from the surface's
  DDPIXELFORMAT, so 555 and 565 both get the right mask. The clock starts
  as a full cover and opens clockwise.

## FPS counter (port only, 2026-12-02)

- `Platform/fps.c`: "FPS nn nnMS" top left, rate and mean time per picture
  over windows of at least 1 s (pictures = RA2DDrawPresent calls that
  reach the screen). On with `show_fps=1` (options.cfg) or
  `RA2_SHOW_FPS=1` (host); Command-F toggles it (the game never sees the
  key).
- Cost: drawn into the primary only when its text changes (once a
  second) or a dirty rectangle of the picture covers it, then put back
  after the present (like the pointer); otherwise the screen keeps the
  last box. PowerBook phase5-combat 640x480: 923 frames in 24.54 s with
  it, 929 in 24.55 s without (37.6 / 37.8 fps, noise); logic 1.11 /
  1.13 ms per frame. Autotest shots never contain it (the host shot does
  when RA2_SHOW_FPS=1). If the pointer passes over the box it can leave
  a hole until the next one-second update.
- Shell quit fix (same commit): `RequestQuit` stored `SDL_GetTicks()|1`,
  which can be 1 ms ahead of the next `SDL_GetTicks()`; the unsigned
  difference wrapped and the shell exited at once ("the game did not
  quit") before the game loop logged its frame and logic totals (seen in
  several PowerBook runs). Now compared signed.

## Display mode restore (2026-12-02, c24b8f9)

- The PowerBook sometimes stayed at 640x480 after a run. Causes:
  - crashes, where nothing restores the mode;
  - forced quits;
  - exit() paths that skip RA2PlatformShutdown;
  - a start in an already-switched mode, which took 640x480 for the
    desktop's mode.
- Now:
  - the desktop mode is kept in RA2Display.saved while the game's mode
    is on;
  - a start at a game size (≤800 wide) restores the mode from that file;
  - atexit(RestoreDisplay) covers the exit() paths;
  - a PPC exception handler (InstallExceptionHandler) redirects access
    faults and illegal instructions to CrashExit, which logs the PC and
    address, restores the mode and calls ExitToShell;
  - restore_display=1|WxH restores and quits, and tools/machw.py runs
    it after every autotest that left the file or a screen narrower
    than 1024 (`machw.py restore-display` by hand).
- Retro68's libretro implements unlink/rename as "return -1", so
  remove() does nothing on the Mac; the file is deleted with HDelete.

## Music in the game (m6.4, 2026-12-02)

- ThemeClass::Is_Available 0x006E8440: -3/-2 always; a theme needs its
  WAV (+0x28A) and Normal (+0x288); its Side= (+0x28C, read by 0x0046AB30:
  side name → SideClass index, an unknown name makes a new side) must be
  -1 or the player's HouseType Side (+0xBC); outside a session (Session
  type 0) Scen +0x834 (the campaign's mission number: 1 from the
  constructor 0x0065B4F0 and the restart 0x0065E590, +1 in Do_Win
  0x0065D7F0) must reach Scenario= (+0x280).
- MainLoop 0x0053FC69: while 0x00A40380 (a scenario runs: Start_Scenario
  and Load set it, the end of 0x00481BF0, Load and the restart clear it,
  Play_Movie by index 0x005A07F0 holds it clear) and audio exists: with
  Options +0x39 (in-game music) off the theme stops and -3 is queued;
  on, and neither Score nor Pending set, -2 (random) is queued. A
  skirmish's Start_Scenario stops the LOADING theme (Scen.Theme -1), so
  this is how its music starts (host: "Theme::AI(Next song = 1)" one
  second into the game).
- Sound controls 0x00688CD0 (dialog 0xB8 while 0x00A40958, else 0xD6;
  procedure 0x00688DA0): the three volumes (0..10, ftol(v*10+0.5)), and
  in a game the shuffle 0x533 / repeat 0x534 boxes (each clears the
  other), the list 0x530 of the available themes as "%02d - %s [%d:%02d]"
  (0x007F42C8, numbered 1.. over the available ones, item data = theme
  index), play 0x531 (Options +0x39 on; Stop(fade) + Queue when another
  theme), stop 0x535 (Stop(fade), Queue(-3), +0x39 off), back 0x686
  (volumes without feedback; a zero score volume queues the theme and
  stops it). Afterwards the runner 0x00481850 always goes to the game
  controls (5).

## Intro sync on the PowerBook (m6.5, 2026-12-02)

- Measure (port, Platform/binkw32.cpp): for every shown frame the sample
  where its audio starts minus what the sound device has played (its play
  cursor through GetCurrentPosition, unwrapped), in ms; logged every 150
  frames with the window's range and at BinkClose.
- Baseline: the Bink files carry each frame's audio about 700 ms ahead of
  its picture (RAD's interleave); the host (exact cursor) measures
  +683..+726 ms all through A00_F00E, so +700 is "in sync".
- The Mac's cursor moves in ring segments (4 per 2 s ring, 500 ms), so a
  sample reads up to 500 ms high; the window minimum is the true value
  (the cursor marks the segment handed to the Sound Manager; its output
  latency comes on top).
- PowerBook G3 (debug build, 643aeba+, tests/autotest/phase6-intro.txt):
  3,580 of 3,580 frames decoded and shown in 238,672 ms (238.7 s
  nominal); decode 22.4 ms + conversion 19.6 ms per frame (42 of 66.7 ms);
  window minimum +589..+638 ms from frame 150 to 3450, no drift. The
  sound is in sync to within the output latency for the whole intro.
- Briefing (tests/autotest/phase6-movies.txt, 4c754cd): ALL01's Intro=
  A01_F00E, 1,554 of 1,554 frames in 103,619 ms (103.6 s nominal),
  decode 22.0 + conversion 19.6 ms per frame; window minimum +652..+675
  ms from frame 300 to 1500, no drift; then the map loads (free memory
  51 MB before the map INI, 19 MB after the scenario) and EVA speaks
  EstablishBattlefieldControl at frame 0.
- MacDbgAgent gets no time while a full-screen movie plays (the movie
  loop does not yield); macdbg reports "freeze" after ~160 s, the app
  goes on and the result is fetched afterwards (project_logs).
- Port fix: quitting while the movie list (0x129) is open took
  Run_Shell_Menu's 7 as a movie entry (host crash, Mac garbage CD).

### A busy battle on the PowerBook (m6.5)

- tests/autotest/phase6-battle.txt: the phase5-fight skirmish (MP06T2,
  Tesla coils and power plants placed, the AI attacking) with in-game
  music, EVA and every m6.3 battle sound; profile build, segment
  "battle" (25 s, ~880 frames). Baseline 6164a60 (before m6.1-m6.3, no
  battle sounds): frame 27.1 ms (36.9 fps), audio 1.08 ms, p95 38.1 ms,
  33 frames over 40 ms and 5 over 50 ms.
- After the m6.1-m6.3 merges: frame 29.4 ms (34.0 fps), audio 2.43 ms,
  p95 47.9 ms, 101 over 40 ms, 32 over 50 ms. The added time was the
  IMA ADPCM decode in the driver (temporary zones: 1.82 ms per frame, most
  of it in a channel's first fill, not in the 33 ms refill pass) and the
  per-event log lines.
- Fixes: the sound log lines only with RA2_SOUND_LOG=1 (Audio_Log_Enabled);
  the IMA decoder table-driven (ImaDiff[89][8] step × nibble difference,
  ImaNext[89][16] next index; built at device open and checked against
  the plain decoder in debug builds; bit-exact over 20,000 test blocks;
  the step 32767 × nibble 7 needs int, not short), predictor and index in
  registers per block.
- Result (m6e, this commit): frame 28.4 ms (35.2 fps), audio 1.70 ms,
  p95 43.6 ms, 79 over 40 ms, 12 over 50 ms; the decode 0.93 ms. Busy
  time stays under 33 ms (30 fps) and the sound share is 6 % of the
  frame. The tail (frames over 40 ms) comes from frames where many
  sounds start at once (a channel's first fill decodes 4 × 0.24 s
  frames: audio 9.9 ms in slow frames vs. 0.8 ms in fast ones) on top of
  heavy tactical frames; spreading the first fill over passes is left for
  Phase 8 (docs/todo.md).
## EVA speech (m6.2, VoxClass)

V = verified (disassembly, data, host dump), I = inferred.

- VoxClass is 0x007156D0..0x007169F0 (the module map says
  "VeinholeMonster.cpp (near)"; the port's file is RA2/Vox.cpp, name
  inferred). Functions and inferred names in re/symbols/functions.csv. (V)
- EVA.INI (in local.mix of RA2.MIX): [DialogList] (356 entries in the
  German data) names the voices; each [EVA_...] section has Text=
  (unused by the exe), Volume= (float, default 1.0, read but never
  used), Type= (QUEUE 1, STANDARD 0, INTERRUPT 2, QUEUED_INTERRUPT 3;
  default STANDARD), Priority= (LOW 0, NORMAL 1, IMPORTANT 2, CRITICAL 3;
  default NORMAL), Russian= and Allied= (8-character WAV names; ceva048 /
  csof048 for EVA_ConstructionComplete). A VoxClass is 0x4C bytes: name
  +0x00 (0x28), Volume +0x28, Russian +0x2C, Allied +0x35, Priority
  +0x40, Type +0x44, status +0x48 (0 playing, 1 queued, 2 idle).
  Init_Game: VoxClass::Clear 0x00716590, then VoxClass::Init 0x007163F0
  (an existing name re-reads its section). (V)
- The voice set: Init_Side_Art 0x0051A330 stores the player's side in
  0x00AD0958 (0x007168C0); non-zero (Soviet) takes Russian=, else
  Allied=. The file is that name + ".WAV", played through the "EVA
  Stream" 0x00AD095C (AudioStream::PlayWAV 0x00407A90 with from_mix = 1,
  so CCFileClass: the WAVs are IMA ADPCM 22050 Hz mono in AUDIO.MIX of
  LANGUAGE.MIX). The stream is made by 0x007156D0 from Audio_Init (3000
  ms, raised to the stream minimum 7000 ms; channel category +0x94 the
  voice level 0x00831450, +0x9C the level 0x00831460 that Play_Movie
  fades). (V)
- Requests: VoxClass::Play 0x00715B40 (__fastcall name, type; stack
  priority) finds the index by strcmpi and calls PlayIndex 0x007158C0;
  -1 takes the voice's Type/Priority. Every call site in the exe passes
  -1/-1 except: trigger action 21 (0x006AEAD3: PlayIndex(Value,
  INTERRUPT, -1), Value = the [DialogList] index from the trigger's
  token, 0x00716640), EVA_BattleControlTerminated (INTERRUPT), the
  radar's incoming transmission (0x00633C40: STANDARD, CRITICAL, then
  Hold 0x00716940 until it ends) and 0x0059DCE0 (QUEUE). Team script
  action 24 ("play speech") does nothing in the exe but complete the
  step (0x006B7AD0 case 0x18). (V)
- PlayIndex: nothing without the stream, for a bad index, while held
  (0x00AD0878 > 0) or when the voice is the one playing. An INTERRUPT
  while a line plays stops the stream, empties every queue and sets the
  delay to 0. A voice already queued with the same type is not queued
  again (0x00715AC0 searches criticals, pending, the QUEUE lists from
  CRITICAL down, the queued interrupts). Then the speech AI runs at once.
  (V)
- Queue rules (0x007159D0): QUEUED_INTERRUPT → list 0x00AD0868; QUEUE →
  the list of its priority (0x00AD08E0 + 12 × priority); CRITICAL
  (STANDARD/INTERRUPT) → list 0x00AD0890; otherwise the single pending
  slot 0x00AD0948, but only while both lists above are empty and the
  pending line has a lower priority (it replaces it; the exe leaks the
  old item); else the request is dropped. Items are appended (FIFO). (V)
- Speech AI 0x00715BA0 (Audio_Service every 0x21 ms, PlayIndex,
  Is_Speaking): returns in quiet mode (0x00A40D0C), without audio, while
  the stream plays, until Audio_Get_Time > the stream's last activity
  (+0x20, set by its data request 0x00407960 and stop 0x00407990 while
  playing; 0x00408060) + the delay (500 ms after a line, 0 after an
  interrupt), and while suspended (0x00AD08C8). Then the order: queued
  interrupts, criticals (both free the pending line), the pending line,
  the QUEUE lists from CRITICAL to LOW. A started line: delay 500, the
  voice playing (0x00AD0954). (V)
- Suspend 0x00716980 / Resume 0x007169F0 (Play_Movie and the pause pair
  0x00406E40/0x00406E70): the stream pauses and a counter stops the AI.
  Reset 0x007169A0 (0x00672E70 at the end of a game session, before
  Do_Win/Do_Lose): the line stops, the queues empty, both counters 0.
  Speech volume 0x00715EF0 = ftol(VoiceVolume × 255) into 0x007F9BD4,
  which nothing reads; the audible level is the voice category (0.7 →
  DirectSound index 69 = −5.35 dB = ×0.540). (V)
- House::AI waits up to 120 SystemTimer ticks with Game::CallBack while
  EVA speaks (Is_Speaking 0x00715E20) before setting the win (0x004E42B8)
  or the loss (0x004E43F4); Do_Win/Do_Lose wait up to 300 ticks but run
  after Reset, and Select_Game's quit path up to 3000. (V)
- Call sites (0x00715B40 callers): the radar event 0x0063B5B0 gates
  several (UnitReady type 6 in Place_Object, base/ally under attack in
  HouseClass::Attacked 0x004E4F60, ore miner under attack): it returns
  false while an event of the same type lives within its distance
  (table 0x007A8D58, 16 bytes per type: distance, ?, duration, check
  flag). RadarEventClass is not ported, so the port's UnitReady speaks
  for every unit. Superweapon detected (Grand_Opening 0x00442FC7): other
  houses in multiplayer, super index 0..3 = NuclearSiloDetected,
  IronCurtainDetected, WeatherDeviceReady (sic), ChronosphereDetected.
  The sidebar click 0x006809F0: UnableToComply (a busy building
  factory), Building/Training (rtti 0x10 infantry) on a new order with a
  free factory and on resuming a held one, OnHold (SUSPEND) and Canceled
  (ABANDON) on the right button, SelectTarget for a targeted super.
  StripClass::Add 0x0067EDF0 / SidebarClass::Add 0x0067C530:
  NewConstructionOptions unless a scenario loads or the cameo is a
  super's. (V)
- Host test (2026-12-02, phase5-build): ConstructionComplete plays
  ceva048.WAV at frames 513 and 785, NewConstructionOptions ceva049.WAV
  at 26 and 651, UnitReady ceva062.WAV at 924 (after the earlier line
  plus 500 ms). The dump matches the decoded WAV sample-exactly
  (correlation 1.0000, residual 0.6 RMS) at gain 0.540 (VoiceVolume 0.7).
## Movies in the game (m6.1, 2026-12-02)

### The movie list

- A `DynamicVectorClass<char *>` at 0x00A71050 (vtable; +0x04 items
  0x00A71054, +0x08 capacity 0x00A71058, +0x0D owns 0x00A7105D, +0x10
  count 0x00A71060, +0x14 growth 10 0x00A71064). Static ctor 0x005A0D40,
  atexit dtor 0x005A0D80; WinMain 0x0068E280 and 0x006909E0 free the
  strdup'ed names at the end.
- Filled once by 0x0064DC90 (Ghidra: RulesClass::Read_Movies) from
  **ART.INI** [Movies] (Init_Rules 0x005129C0 passes ART.INI 0x008397F0
  in ECX, right after Read_Colors on RULES.INI): every entry's value
  (31 characters, default "<none>") in the section's order, skipped when
  the lookup finds it already. The keys (1=CAP_TRAT, 2=COUP, ...) are not
  used: the index is the position, 0-based. The German ART.INI has 147
  entries (Tiberian Sun leftovers 0..66, the RA2 movies from 67 =
  S02_f00e on); indices used by the maps: 69 A01_p03e, 70 A02_p01e
  (radar), 73/74 A11_p01e/p02e, 81 A02_f00e, 122 A01_f00e, 124 S01_f00e,
  139 A13_f00e, 141 S13_f00e, 143 A13_f01e.
- 0x00482E60 Movie_Index(name) (__fastcall): -1 for NULL or "<none>",
  else a case-insensitive linear search. 0x0046AC10 Get_Movie(ini,
  section, entry, default) (CCINIClass, 128 characters, default "" at
  0x0083C55C): the default when empty or not found. 0x0046AC60 writes the
  name (or "<none>") back (scenario save, not needed yet).
- Readers through Get_Movie: ScenarioClass::Read_INI 0x00661980 ([Basic]
  Intro +0x9BC, Brief +0x9C0, Win +0x9C4, Lose +0x9C8, Action +0x9CC,
  PostScore +0x9D0, PreMapSelect +0x9D4), CampaignClass::Read_INI
  0x004655C0 (FinalMovie +0x29C; BATTLE.INI leaves it empty everywhere,
  and Init_Campaigns runs before Init_Rules, so it stays -1 anyway),
  Start_Scenario's pre-read.
- Owner-drawn static message 0x4DF (0x005F2B50): the movie of list index
  wparam (out of range: default processing); 0x4E4 takes a name.

### Playing

- 0x005A07F0 Play_Movie_Index (__fastcall index, EDX unused; stack
  clear_after, stretch, clear_before): index in range → saves the byte
  0x00A40380 (inferred GameActive: Start_Scenario's end sets it 1, Do_Win
  / Do_Lose / 0x00481BF0 clear it; MainLoop 0x0053FBD0 only advances the
  music while it is 1), clears it, Play_Movie(list[index], theme -1, ...,
  no_escape 0), restores it. Every mission caller passes 1, 1, 1.
- Play_Movie 0x005A02D0 does nothing in a session (Session.Type
  0x00A3D298 != 0) and ends with MapClass::RedrawSidebar(2) (also in the
  front end). The sound suspend/resume blocks (0x00716980 VoxClass
  suspend first, holds, pauses, faders 8/6 to 0x2000; afterwards
  unhold, resume, 0x004082F0(0x4000), faders back, 0x007169F0 VoxClass
  resume last) sit around Audio_Pause / primary format 44.1 kHz stereo /
  BinkMovie::Play / restore / Audio_Resume, guarded by 0x00A7101C.
- Start_Scenario 0x0065BC70 (name ECX, play_movies DL, index on the
  stack): after the CD checks it reads the map file once into a
  temporary CCINIClass (with digest) and plays [Basic] Intro=, or Brief=
  when Intro is none, after ThemeClass::Stop(0) — for every caller,
  including the replay after a loss. After Read_Scenario: a "%s.VQA" of
  the Brief name into a dead buffer, the dropship loadout 0x004A6B90
  (Scenario +0x2250 > 0), then with DL set the Action movie. Callers:
  Select_Game's campaign and skirmish starts (0x005142C6, 0x005142F8) and
  Do_Win (0x0065DD5D) with DL 1; Do_Lose (0x0065E303) and the restart
  0x0065E440 (0x0065E50B) with DL 0.
- Do_Win 0x0065D7F0, campaign branch (0x0065DA52): Win movie; unless the
  recording plays back (0x00A3F600 & 2): keyboard clear, the score
  (unless SkipScore), PostScore movie (+0x9D0), PreMapSelect movie
  (+0x9D4), the CD check / OneTimeOnly; EndOfGame (+0x2230): with a
  campaign index (+0x224C != -1) the campaign's FinalMovie
  (0x00A35D64[index] +0x29C), then 0x004B37C0 (credits), back to the
  menu; else the map selection and the next Start_Scenario.
- Do_Lose 0x0065DEC0: Lose movie (+0x9C8), the fade 0x005159B0, the
  replay box.
- Trigger actions (Execute 0x006ADAE0, switch table 0x006AF754, index
  kind-1): 10 Play_Movie_Index(Value, 1, 1, 1) (0x006AE941); 100 and 117
  Play_Radar_Movie(Value, flag) with flag 0 / 1 (0x006AF501 /
  0x006AF73B). Team script action 26 (0x006B8288): Play_Movie_Index
  (argument, 1, 1, 1), step completed. The campaign maps use action 10
  in ALL12/SOV12 (the end), action 100 in most missions (the radar
  "transmission" movies *_pNNe, 140x110, 22.05 kHz mono; ALL01 frame
  ~1440 A01_p03e, ALL02 frame 450 A02_p01e), 117 in ALL11.
- Main menu: case 0xD's other path (0x00A40D10, never set) steps through
  the list backwards with Play_Movie_Index; case 0xF the credits.

### The radar's movies (0x005A0920, 0x005A09E0; queue only in the port)

- A `DynamicVectorClass<MovieHandle *>` at 0x00AF8FD8 (+0x04 items
  0x00AF8FDC, +0x08 capacity, +0x0D owns 0x00AF8FE5, +0x10 count
  0x00AF8FE8, +0x14 growth).
- 0x005A0920 (index ECX, flag DL): campaign only; OwnerDraw::
  InitMovieHandle 0x005A1D30 on the sidebar surface 0x00839948 at
  (Map +0x11EC - 3, +0x11F0 - 1), subtitle callback 0x005A08F0 (a
  message 0x4046 with the subtitle text), handle +0x04 = flag, appended.
- 0x005A09E0: deletes every handle, frees the list, and runs the movie
  sound resume block when 0x00A7101C is set. Called by Do_Win, Do_Lose,
  the restart 0x0065E440, 0x0065E590, 0x00672E70 and SidebarClass::
  Activate 0x0067E210.
- The consumer is the radar: RadarClass::AI (vfa 0x0062FCC0) switches to
  mode 4 (0x00633000) when the list is not empty, 0x00633C40 plays EVA
  index 3 ("incoming transmission", VoxClass) and waits, then mode 3;
  RadarClass::Draw_It 0x0062F580 mode 3 calls 0x00633D30, which advances
  the first handle into the radar, pauses the game while a flagged
  movie runs (0x0065C1F0 / 0x0065C310), takes finished handles out
  ("Radar: Next movie", "Radar: Movie done") and returns to the previous
  mode. 0x005A0A90 forwards Pause to the first handle. Not ported (the
  radar's states and mini map are not ported): the port queues the
  handles and drops them in Stop_Radar_Movies.

### Measured in the host build (2026-12-02)

- ALL01: A01_F00E.BIK 640x480, 1554 frames at 15 fps (103.5 s), 44.1 kHz
  stereo; SOV01: S01_F00E.BIK 640x480, 1531 frames (101.9 s); ALL02's
  Brief A02_F00E.BIK 640x480, 1225 frames (81.5 s). All play to the end
  before "Reading scenario".
- Do_Win's order checked with a temporary override on ALL01 (Win =
  A04_f03e, 90 frames; PostScore = A13_f02e, 336 frames, 640x480): Win
  movie → score → PostScore movie → map selection → ALL02's Brief.
  Stop_Radar_Movies closed ALL01's queued A01_p03e at Do_Win.
- Tests: tests/autotest/phase6-movies.txt (ALL01's intro to its last
  frame, then the map); phase5-all01, phase5-sov01, phase5-all01-win
  pass.
## Sounds in the battle (m6.3, 2026-12-02, bbbb849)

V = verified (disassembly, host log or dump), I = inferred.

### Event system (0x00401000..0x0040AD00, port RA2/Audioevt.cpp)

- Event type 0x148 bytes (0x004063C0). The fields:
  - +0x0C Valid, +0x10 Control, +0x14 Type flags;
  - +0x18 volume level, +0x40 Priority, +0x44 playing this pass,
    +0x48 Limit, +0x4C Loop, +0x50 Range (cells);
  - +0x54 MinVolume (float, 0.2 until SOUND.INI sets it);
  - +0x58/+0x5C Delay min/max (ms), +0x60/+0x64 FShift, +0x68 VShift;
  - +0x6C name, +0xB4 samples, +0x134 sample count, +0x138 Attack,
    +0x13C Decay. (V)
- Control tokens (0x00406830): LOOP 1, RANDOM 2, ALL 4, PREDELAY 8,
  INTERRUPT 0x10, ATTACK 0x20, DECAY 0x40, AMBIENT 0x80. Type tokens
  (0x00406880): GLOBAL 0x10, SCREEN 0x20, LOCAL 0x40, UNSHROUD 0x400,
  SHROUD 0x800. (V)
- Set_Control 0x00406580 keeps Attack/Decay only with the ATTACK/DECAY
  token (1 when the count is 0). Is_Looping 0x00406660 is LOOP with
  Loop = 0. Getters: Range 0x00405110, MinVolume 0x00405120, flags
  0x00405140. (V)
- Event 0x280 bytes. States: 0 new, 1 next sample, 2 delay, 3 playing,
  4 dead. Flags at +0x18: 1 dead, 2 on a channel, 8 attack done,
  0x10 decay done, 0x20 ending, 0x40 end requested, 0x80 on the heap. (V)
- 0x004055D0 is the state machine (port Update_Event). (V)
  - A Delay= below 33 ms gives a gapless sequence: the next sample goes
    in through the channel's Get_More_Data.
  - Otherwise the event waits a random delay between samples.
  - Each event's pitch is 100 + rand(FShift).
  - Each event's volume is 0x4000 - rand(VShift)*0x4000/100.
- Events_AI 0x004041B0 ranks a type's events against its Limit=. (V)
- Every random draw (sample pick, delay, FShift, VShift) uses the audio
  Randomizer 0x00839218 (Random 0x00638840, RandomRanged 0x006388A0),
  never Scen.Random. (V)
- Port deviations:
  - a fixed pool of 64 events (the exe: a mempool of 200, then
    operator new);
  - an event takes its channel when its first sample starts, not in
    state 0 (0x00405B60);
  - the per-pass priority table 0x00404E00 is folded into Find_Channel
    (a free channel, else the channel of the lowest-priority, then
    quietest event, when its priority is not above the new one's);
  - the audio Randomizer is a stand-in: the MSVC rand() (RA2Rand). Only
    the audio code uses it, so its draws never touch the simulation.
    (I)

### AudioController (16 bytes)

- {+0 event, +4 serial (the event's +0x138), +8 type, +0xC magic
  &0x00830FAC}. A stale serial means the event died and was reused:
  Get_Event returns 0. (V)

  | Address | Function |
  |---|---|
  | 0x00405BF0 | Init |
  | 0x00405C10 | destructor: kills the event |
  | 0x00405D50 | Stop |
  | 0x00405FE0 | End (flags 0x60: the decay plays) |
  | 0x00406070 | EndLooping: a looping sound ends; for a non-looping one only Type is cleared, so the destructor does not cut it |
  | 0x00406100 | SetEvent(controller, event, type) |
  | 0x00406140 / 0x00406180 | GetEvent / GetEventType |
  | 0x004061E0 / 0x00406280 | AdjustVolume / AdjustPan |
  | 0x00406320 | the event's type |
  | 0x004052F0 | event: skip the attack (flag 8) |
  | 0x00405300 | event: stop |
  | 0x004053F0 / 0x00405440 | event: pause / resume (counted) |

- Holders keep it in the object and call EndLooping where the exe does:
  Anim UnInit, the end of a buildup, the end of a sale, the end of a
  foot's move sound. Otherwise the destructor kills the sound. (V)

### VocClass (port RA2/Vocclass.cpp)

- Read_INI 0x007138D0 reads in the exe's order: Sounds, Volume, VShift,
  MinVolume, Priority, Attack, Decay, Control, Type, Limit, Loop, Range,
  Delay and FShift. Delay and FShift are "low high"; one number gives
  both. (V)
- Play_Global 0x00713DB0: ECX index, EDX pan, stack volume and
  controller. Play_At 0x00713E60: ECX index, EDX coordinate, stack
  controller. Both first stop a controller's event of another sound.
  The volume is ftol(volume*16384), at most 0x4000. (V)
- 0x00713F30 gives the tactical volume and pan. The TacticalRect is
  0x00839630: W at +8, H at +0xC. (V)
  - R = Range*60 pixels; (x, y) is the coordinate's client point.
  - SHROUD sounds need a revealed cell (+0x12C & 0x18) and are never
    heard at cell 0,0 (0x00AD07C0).
  - dx = |ftol(x - W/2)| and dy = |ftol(y - H/2)|.
  - A sound that is not LOCAL subtracts W/2 from dx and H/2 from dy,
    each clamped at 0.
  - Then dy is doubled.
  - volume = (R - max(dx, dy)) / R when both are below R, else 0.
  - A GLOBAL sound keeps at least MinVolume.
  - Below 0.05 the sound is not played.
  - pan = ftol(clamp(x - W/2, +-W)*8192/W + 8192): 0x2000 at the centre,
    0x1000/0x3000 at the view's edges.
- Update_At 0x007141B0: a controller's sound follows the view. A
  looping sound that went out of range comes back with its attack
  skipped. (V)
- The kept sounds, Play_At_Pos 0x00714290 (PlayIndexAtPos). (V)
  - The list 0x00AD07D0 holds nodes from a pool of 100 (0x00AD0844).
  - The counters are 0x00AD0848 / 0x00AD084C.
  - Service 0x00714330 updates every node each frame and drops the
    finished ones.
  - Stop_At 0x007143B0 (coordinate and flags) ends a node's sound.
  - Clear 0x00714410 empties the list at the scenario's end
    (Clear_In_Game 0x00672EAD; port Conquer.cpp).
  - Pause_All / Resume_All are 0x007144B0 / 0x007144F0.

### Voice rules

- AllowVoice 0x007D88D6 (inferred name) limits a click to one answer.
  (V)
  - Click_With 0x0049E870 clears it after each object's order and sets
    it at the end.
  - The band select (0x0049C47A, 0x006AACF3) clears it after the first
    selected object.
- TechnoClass vtable +0x310 / +0x314 / +0x318 (0x006D3FA0 / 0x006D4000
  / 0x006D4060). With AllowVoice and a non-empty list they play
  PlayGlobal(list[AudioRandom % n], pan 0x2000, 1.0). No class
  overrides them (six vtables checked). (V)
- Select 0x006C91C0 answers (+0x310) after the tag event, for the
  player's house with AllowVoice. The player test is 0x004F52B0:
  outside network games IsHuman (+0x134) or +0x135; in one, the
  PlayerPtr. (V)
- Player_Assign_Mission 0x006CC37B, with AllowVoice. (V)
  - ATTACK plays +0x318; MOVE plays +0x314.
  - ENTER plays VoiceEnter (+0x4DC), else move.
  - CAPTURE plays VoiceCapture (+0x4E0), else VoiceEnter, else move.
  - Any other mission plays one of VoiceSpecialAttack (+0x424) when it
    has entries.
- TechnoClass::ReceiveDamage 0x006CDC40, by result (jump table
  0x006CED7C). (V)
  - 1, a hit: DamageSound= (+0x4BC) as a kept sound at the location,
    twice (0x006CE7BC, 0x006CE805).
  - 2, half: VoiceFeedback= at the centre, when the list has entries,
    AudioRandomRanged(0,99) < 30 and the house is the player's.
  - 4, destroyed: the player's VoiceDie=, then DieSound=, both at the
    location, before the debris (Scen draws).
  - 0 and 3: nothing.
- BuildingClass::ReceiveDamage 0x0043EE70: results 2 and 3 without
  DamageSound= play Rules BuildingDamageSound= kept. The destruction
  (0x0043E390) plays BuildingDieSound= kept when the type has no
  DieSound=. (V)
- The promotion sound sits in TechnoClass::AI 0x006C75C6, not in the
  experience code. (V)
  - The AI keeps the last rank at +0x110 (0x00713440: 0 elite at 2.0 or
    more, 1 veteran at 1.0 or more, 2 rookie).
  - On a change the player's techno plays UpgradeEliteSound= or
    UpgradeVeteranSound= at itself, and EVA_UnitPromoted.
  - Elite also starts the flash (+0xD8 = Rules +0xAA8).
  - Crate promotions come through here too.
- FootClass move sound, 0x004C93DE..0x004C9770. It runs while the
  locomotor moves (or a path step was counted, +0x430) and the foot is
  neither falling (+0x7A) nor +0x37D. (V)
  - Unless one plays (+0x434), one of MoveSound= starts in the
    controller +0x43C.
  - It outlasts a stop by 3 frames (+0x438), then EndLooping.
  - Update_At runs every frame.
  - The same block plays VoiceFalling, VoiceCrashing, VoiceSinking,
    CrashingSound and SinkingSound; these are not ported.

### TechnoType, BuildingType and Rules keys

- TechnoType 0x006DAF60, defaults -1 (0x006D9EE9). (V)
  - Lists (TypeList, count at +0x10): VoiceSelect +0x3D0, VoiceMove
    +0x3EC, VoiceAttack +0x408, VoiceSpecialAttack +0x424, VoiceDie
    +0x440, VoiceFeedback +0x45C, MoveSound +0x478, DieSound +0x494.
  - Single sounds +0x4B0..+0x4FC: AuxSound1/2, CreateSound,
    DamageSound, ImpactWater/LandSound, CrashingSound, SinkingSound,
    VoiceFalling/Crashing/Sinking, VoiceEnter, VoiceCapture,
    TurretRotateSound, Enter/LeaveTransportSound, Deploy/UndeploySound,
    ChronoIn/OutSound.
- BuildingType: BuildupSound +0xC04 and PackupSound +0xC08 (0x0045A08x,
  defaults -1). Not read yet: CreateUnitSound +0xC0C, UnitEnterSound
  +0xC10, UnitExitSound +0xC14, WorkingSound +0xC18. (V)
- Rules [AudioVisual] (object 0x00839848, reader 0x00643E10): every
  sound key by its offset, in Vocclass.cpp's table, plus [CrateRules]
  HealCrateSound +0x638. (V)

### Ported call sites

- Weapon report: Fire 0x006CBA1A, at the fire coordinate. The pick is
  Report[RandomValue % n]; RandomValue is the techno's +0x320, not a
  draw.
- Anim start/stop sounds: 0x004226D0 / 0x00421710 / 0x00423070, with
  the controllers +0x180 / +0x194.
- Buildup: 0x00445A44 plays BuildupSound=, else Rules Construction=, in
  the controller +0x570 (Update_At, EndLooping at the end).
- Sale: 0x00446472 plays the player's SellSound= and PackupSound=
  (+0x570). The port plays them when its undeploy anim starts: its order
  runs the anim before the refund.
- Transport enter/leave: 0x004CCEB1 / 0x004CD009, kept sounds.
- Chrono: 0x006E1100 (out, at the old place) and 0x006E11DE (in, at the
  new place); the type's sound, else the Rules one.
- Rocket launch: AuxSound1 (0x0063E05D).
- Paradrop: ChuteSound at the plane (0x004156A5).
- Crates (0x00477300..0x004785AF), at the crate cell's centre on its
  floor:
  - the reveal, money, unit and heal crate sounds;
  - the fire, armour, speed and promote crate sounds.
- Sidebar: GUIBuildSound (0x184) on every accepted cameo order
  (0x006809F0).
- Factory: ScoldSound (0x620) for the player at the queue limit
  (0x004B950B).
- Trigger actions 99/116 on a free cell: Play_At_Pos(Value, waypoint,
  1) / Stop_At(waypoint, 1). A building or terrain object there takes
  the sound as its own ambient sound (0x005D5520, Object +0x64 index and
  +0x50 controller); that part is not ported.
- Shell typewriter: the sound at +0x90 plays each drawn step
  (0x005F325C).

### Not ported

- The in-game typewriter (MessageListClass 0x006F1620,
  MessageCharTyped).
- GUITabSound: the strip scroll 0x0067E0F5 is not ported.
- The locomotors' ScoldSound (0x004A2E97, 0x004A3ABA, 0x004FE427). It
  needs Foot +0x57A, which nothing in the exe sets but the constructor.
- TurretRotateSound (controller +0x3D8, 0x006C75C1).
- The building WorkingSound (+0x584 / +0xC18, 0x0043CA44).
- Object ambient sounds (+0x50 / +0x64).
- VoxelAnim sounds (0x0070D3B2).
- The foot's falling, crashing and sinking voices.
- DeploySound, UndeploySound, CreateSound and the Impact sounds.

### Simulation

- No sound decision draws from Scen.Random. The Ion storm's lightning
  sound does in the exe, and Ion.cpp keeps that draw. (V)
- Host check: phase5-fight with RA2_CRC_LOG=1 gives the same CRC lines
  as the build before m6.3 over all 1351 frames. (V)

## Playtest fixes 1 (2026-12-02, branch playtest-fixes-1)

- **Pointer.** Init_Mouse's MOUSE.SHP (0x00ABD488) is not found that
  early in the port (the secondary MIX files open later); the game's
  pointer comes from MouseClass's own copy (0x00A70F64), loaded by
  MouseClass::One_Time 0x0059F4F0. The software pointer is used only
  while captured: Set_In_Game 0x00672DE0 captures it at the game start
  (0x00672E45), Special_Dialog releases it before the dialogs (0x004818BD)
  and captures it after them (0x00481B92), the session end releases it
  (0x00672EDD). MouseControl (0x007E2AF8, 79 rows of six shorts: start
  frame, count, rate in SystemTimer ticks = timeGetTime/16, small frame,
  hot spot X/Y with 12345 = centre, 54321 = far edge). The shape over the
  map comes from DisplayClass::Mouse_Left_Up 0x0049B0F0 (action → shape;
  a shrouded cell turns attack into move). The edge scroll overrides it
  (dir + 1, dir + 9 at the map edge). Over the sidebar the pointer is
  drawn into the sidebar surface for its blit (0x0067D581, Draw_Mouse
  with -TacticalRect.Width, 0x00839638).
- **MCV deploy.** TechnoClass::What_Action returns SELF for the one
  selected own unit clicked on itself (0x006CC7D4); UnitClass::What_Action
  0x00703BD0 turns it into NODEPLOY when Building_Type_Fits fails for
  DeploysInto at cell-(1,1); FootClass::Active_Click_With sends SELF as
  MISSION_UNLOAD (0x004C6560).
- **Selection display.** Draw_Health_Bar 0x006C3F00: PIPBRD.SHP board
  (frame 1 infantry, 0 others), PIPS.SHP frames 15/16/17 by
  ConditionYellow/Red; buildings get diagonal pips (1 green, 2 yellow,
  4 red, 0 empty) along the foundation. The "deselect after scrolling" in
  the playtest was not reproduced in the host build; without the health
  pips nothing showed the selection.
- **Action lines.** Left_Release starts a 25-frame timer (0x006D7990);
  while it runs FootClass::Draw_Action_Lines 0x004CA8B0 draws for each
  selected own foot object a line to its target (drawer colour 8) or to
  its last nav cell / destination (colour 3), dot at the start
  (0x006D0510), gated by Options.UnitActionLines.
- **Colours.** In the playtest skirmish the player is DarkBlue and the AI
  Purple; no bug.

## Save games: techno family (m7.2, 2026-12-02)

Object records (re/formats/save.md): CLSID, u32 old address, the
Size_Of() x86 image, then the class's extras in this order (checked by
decoding every techno record of ALL01T.sav, SOV01T.sav and two fresh
1.006 skirmish saves, SAVE0029/SAVE4823 from ra2ref: each record ends
exactly where the next begins):

- **RadioClass** (Load 0x00636C60 / Save 0x00636D20): u32 count, then
  that many pointers (the contact vector; the count equals image +0xD0,
  the vector's allocated size, normally 1).
- **FootClass** (0x004C9D10 / 0x004C9FE0): after Radio's: the NavQueue
  (+0x478, data +0x47C, count +0x488) and the DestinationQueue (+0x49C,
  data +0x4A0, count +0x4AC), each u32 count + pointers; then the
  locomotor through OleSaveToStream: 16-byte CLSID (16 zero bytes for
  none), u32 old address, the locomotor's image (CLSIDs::Save
  0x0053D360 / Load 0x0053D3C0), and for the IPiggyback classes a byte
  flag plus the carried locomotor the same way.
- **BuildingClass** (0x0044EF90 / 0x0044F2F0): after Techno's extras two
  pointer vectors (+0x53C: data +0x540, count +0x54C; +0x554: data
  +0x558, count +0x564), u32 count + pointers each.
- Object, Mission, Techno, Unit, Infantry, Aircraft add no extras.

Locomotor images (Size_Of / piggyback slot): Drive 0x70 / +0x68, Ship
0x70 / +0x68 (Drive's layout), Walk 0x3C / +0x38, DropPod 0x30 / +0x2C,
Teleport 0x4C / +0x48; Hover 0x78, Fly 0x60, Jumpjet 0x90, Mech 0x34,
Rocket 0x58, Tunnel 0x3C (none). Base part: +0x08 owner, +0x0C LinkedTo
(the same foot), +0x10 powered, +0x11 dirty flag, +0x14 COM reference
count (1 in every save).

Exe structures in the images: FacingClass 0x18 bytes (desired +0, start
+4, timer +8, ROT +0x14); CDTimerClass 12 bytes (start +0, an unused
word +4 that holds heap garbage, time left +8). The Iron Curtain timer is
at Techno +0x154; the port's IronCurtain.State had been placed at +0x16C,
which is the unused word of the timer at +0x160 (garbage in the saves),
so the state is not saved (open item: find its real field).

Load-time side effects: Unit, Infantry, Building and Aircraft Load remove
the object from the unique ID table (0x00ABFF58) and add it again with
its saved ID (port: TechnoClass::Persist_Loaded). Layers and Logic are
pointer lists saved by LayerClass (0x00534A80; Get_All's part); cell
occupation comes back with the cells' occupier pointers and
ObjectClass::Next (+0x30). The building's [Structures] flags sit at
+0x530 (power), +0x599 (nominal), +0x59A (rebuild), +0x59B (AI
repairable), +0x5AC (sellable) (0x0044AB80).

Plausibility over the four saves (scratch decoder, not in the repo;
units/infantry/buildings/aircraft/locomotors): ALL01T 19/40/190/11/70,
SOV01T 78/60/161/0/138, SAVE0029 15/19/33/0/34, SAVE4823 19/23/49/0/42.
Every type pointer is an announced type of the right class, strength is
at most the type's, house pointers are houses, coordinates lie in the
map, missions -1..29, veterancy 0..2, biases 1.0, radio counts match
+0xD0, every locomotor's owner and link are its foot. Mid-game values
look right (harvester storage 39.0/35.0 with IsHarvesting, Drive track
numbers while driving, LastStrength = strength).

Port: a NoInit constructor and Persist / Persist_Extra / Persist_Loaded
per class, helpers in RA2/TechnoPersist.h, Locomotor_Persist in
Locomotion.cpp. Fields the port keeps are mapped at their exe offsets;
the rest of the image is written as zero. Test aid
RA2/PersistTechnoTest.cpp (RA2_PERSIST_TECHNO, RA2_PERSIST_SAV;
tests/autotest/phase7-techno-persist.txt).

## Save games: map, effects and types (m7.2, agent D, 2026-12-02)

Verified against ALL01T.sav, SOV01T.sav (Westwood's campaign saves) and
SAVE0029/SAVE4823.SAV (ra2ref skirmish, start and ~5 min later); scripts
in the scratchpad only (numbers, no game data).

- **Type extras** (what each IPersistStream::Load reads after the image;
  every count is a u32): TechnoTypeClass 0x006DE260 reads 18 vectors of
  4-byte items in the order Dock (+0x3AC), DebrisTypes (+0x2E4),
  DebrisAnims (+0x510), VoiceSelect, VoiceMove, VoiceAttack,
  VoiceSpecialAttack, VoiceDie, VoiceFeedback, MoveSound, DieSound
  (+0x3D0 .. +0x494, 0x1C apart), Explosion (+0x644), DestroyAnim
  (+0x660), DebrisMaximums (+0x300), Prerequisite (+0x560),
  PrerequisiteOverride (+0x57C), DamageParticleSystems (+0x68C),
  DestroyParticleSystems (+0x6A8) (72 bytes when all are empty). Unit and
  aircraft types add nothing; BuildingTypeClass 0x0045DD90 adds
  DockingOffsets (+0x1404, 12-byte items); InfantryTypeClass 0x0050AB40
  adds VoiceComment (+0xBDC, ints), DeadBodies (+0xBA4), DeathAnims
  (+0xBC0) and the 38 sequences (0x260 bytes behind the pointer +0xB98,
  four ints each). WeaponTypeClass: Anim (+0xD8) then Report (+0xBC);
  WarheadTypeClass: AnimList (+0x104); ParticleTypeClass: ColorList
  (+0x288, 3-byte items); TiberiumClass: Debris (+0xC4). Anim, bullet,
  smudge, overlay, terrain, particle system, voxel anim and super weapon
  types: nothing. Walking all four saves with these rules ends every list
  exactly at the next list's count (Python walker and the port's loader
  agree on every end offset).
- **Types by ID**: every type of the four saves exists in the port's
  lists except one AnimType with the ID "D" (all four saves; read into a
  scratch object and dropped).
- **CellClass** 0x00478CB0: extras only when the image's +0x28 (fogged
  object vector) is set (count + pointers); none of the four saves has
  one. The load puts the cell into the map array at y * 0x200 + x
  (replacing the old one), zeroes +0x34 (light convert) and +0x4C,
  swizzles +0x2C, +0x30, +0x3C, +0x40, +0xE0, +0xE4, +0xE8, +0xF8 and
  drops overlays 0xB3 and 0xF2 (overlay -1, +0x11E = 0). In the saves the
  cell coordinates cover the map once each (6336 / 10900 / 19900 cells),
  the occupier pointers all name announced units, infantry, buildings
  and terrain objects, the tag pointers name tags, +0x2C names cells
  (bridge owner), +0x30/+0x40/+0xF8 are 0; overlay and smudge indices
  are in their type lists' range.
- **Tactical** 0x006AC320: no extras; after the image the dirty cell list
  (+0xE0 count, +0xE4) is swizzled, +0xDB0 zeroed, the centre (+0xD64)
  clamped to the map unless the scenario is starting (0x00A40D13), the
  target (+0xD74) set to it, TacPos and the visible cells recomputed
  (0x006A9170), +0xD7D set. Its constructor 0x006A24B0 uses
  AbstractClass's base constructor 0x0040FF10 (no unique ID), as do the
  spawn manager 0x00689710 and the tiberium (through 0x00410580).
- **SpawnManagerClass** 0x0068A7D0: swizzles +0x24 owner, +0x28 type,
  +0x68, +0x6C; after the image the SpawnControl vector: count, then
  0x18 bytes per slot (+0x00 aircraft, swizzled; +0x04 status; +0x08
  timer; +0x14 IsSpawnMissile). ALL01T's seven managers: Dreadnoughts
  (2 slots, regen 80) and V3 launchers (1 slot, regen 400).
- **TiberiumClass** 0x006E9160: the heaps (+0xF4..+0x118) are zeroed by
  the load; LoadGame 0x00656890 calls Init_Growth 0x006E9FE0 and
  Init_Spread 0x006E9520 after Get_All.
- Other classes' extras seen: ParticleSystemClass 0x0060CD30 a vector of
  particle pointers; FootClass's locomotor, HouseClass and SideClass
  vectors belong to the other areas.

## Save games: save order (m7.2, agent A, 2026-12-02)

- Put_All 0x006558B0 and Get_All 0x00656B80 write and read 25 blocks in
  a fixed order (re/formats/save.md "Block order"): the scenario, a
  0x44-byte block, Rules, AnimTypes, the map with its cells, Tubes, the
  globals (GasSystem, PlayerPtr, Frame, the selection, the ion storm,
  the trigger lists, rules tables), Logic, the Tactical, 21 inline
  object vectors, the helper vectors 0x006580C0.. (stride 0x80), the
  super timers, more helper vectors, the veinholes, the radar events,
  the aircraft tracker, the kamikaze and bomb lists, Bombs, RadSites,
  the skirmish's session options (GameType 5 only: u32 0xEC + 0xEC
  bytes), the static sounds, VoxClass's "SxoV"/"ExoV" markers and the
  theme (+4 score, +8 pending).
- The Scenario block stops the elapsed timer before its image (total
  += now - start, start = -1) and starts it again after the save; the
  scenario image keeps the RandomClass state at +0x218 (the load
  continues the save's random sequence).
- The base edge cell list (+0x5610) is read by BaseClass::Load
  0x0042C6A0 (called from the House load), not by 0x004EDA60 itself; the
  port loads it with the house's extras and keeps the save's order.
- Map +0x1158 (data +0x115C, count +0x1168) is the list of cells that
  carry a tag (MapClass::vf19 0x00559D80 removes a tag's cells), CellStruct
  items; SOV01T.sav holds 316.
- SaveGame 0x006554A0's SummaryInformation: 14 properties, code page
  1200, "SUN.EXE" as executable, empty author and last author, all three
  times the save's; the port writes the same bytes (checked against
  SAVE0029.SAV: equal but for the times).
- Verified on the host: save_walk.py consumes ALL01T.sav, SOV01T.sav,
  SAVE0029.SAV and SAVE4823.SAV to the last byte; a port save at frame
  300 of the MP06T2 skirmish (tests/autotest/phase7-save.txt) parses to
  the last byte when the HouseType and Side extras (agent C) are left
  out; the in-game save dialog (phase7-save-dialog.txt) writes a save
  through Save_Game; Load_Game reads the port save and the four Windows
  saves through the container, the scenario re-read and Get_All up to
  HouseTypes, where it stops with "HouseTypeClass at <pos>: class not
  ported" (not yet in this branch). Not run in QEMU or on the PowerBook.

## Skirmish maps and modes (Phase 7 m7.4, 2026-12-02)

- **Map list.** The map list (0x00670C50) reads MISSIONS.PKT, the other
  *.PKT files, then the *.MMX packs: 177 entries in the German 1.006
  install. A map is offered in a skirmish when its game-mode list holds
  a mode whose vtable +0x30 (Allows skirmish) returns true: 71 maps (the
  MP maps of MISSIONS.PKT but MP21S2 and MP10S4, the tournament maps
  TN01T2, TN04T2, TN02s4, and all 40 *.mmx maps). The MW and DU variants
  (Megawealth, Duel) and the campaign entries never appear.
- **Modes.** MPMODES.INI: Battle 1 (MPBattle.ini), FreeForAll 2
  (MPFreeForAll.ini), Cooperative 3, Unholy 4, ManBattle 5..8
  (Megawealth, Duel, MeatGrind, NavalWar). Only Battle ("Schlacht") and
  FreeForAll ("Jeder gegen jeden") allow a skirmish; the map dialog of
  ra2ref lists exactly those two. FreeForAll's vtable differs from
  Battle's only in network player and team numbering (0x005A70C0,
  0x005A7110, 0x005A7150). Both override INIs hold only
  `[MultiplayerDialogSettings] AlliesAllowed=yes`.
- **Rules override.** RulesClass::Initialize 0x006433A0 processes
  RULES.INI, then LANGRULE.INI, then, when SessionType != 0 and a game
  mode is set, the mode's INI from MPGameModeClass::Rules_INI 0x005B7840
  (loaded once and cached at mode +0x38).
- **Set-up flags.** The skirmish set-up's start (0x006829F0) writes
  crates 0x00A3D2C1, short game 0x00A3D2C2, superweapons 0x00A3D2C3,
  build off ally 0x00A3D2C4, MCV repacks 0x00A3D340, bases 0x00A3D2C0 = 1
  and the speed slider into Options.GameSpeed 0x00A40B18. Readers: build
  off ally only in the placement check 0x004991D0 (no effect in a
  skirmish without allies; the reference greys the check box out); MCV
  repacks in the construction yard's undeploy (0x0043FFE0, 0x00440140,
  0x00445B30, 0x0044A930), not ported.
- **RLE Z read blitters.** Slot 8 RLEBlitTransDarkenZRead (0x00489D90,
  vtable 0x0079E0E0) and slot 26 RLEBlitTransXlatAlphaZRead (0x0048B0C0,
  vtable 0x0079E008) are the ZReadWrite loops without the Z store.
  Shapes drawn with flags 0x2E00/0x2E01 use them (bullets; anims draw
  with 0x2000); 17 of the 71 maps reached them in 6000 frames.
- **Trigger action 42** (0x006B1810): the weapon type with index Value
  (TAction +0x74) explodes at the waypoint: Combat_Anim for the weapon's
  Damage (+0xA4) and Warhead (+0xAC), an AnimClass with flags 0x2600 and
  Z -15 (0x0047FCC0), a screen flash (0x0047F600, not ported), then
  Explosion_Damage(coord, damage, 0, warhead, 1). EB2 uses it eight times
  at the start (waypoints 26..33).
- **0x00833968**, set by the map loader for maps wider than 0x3F cells,
  is never read in game.exe.
- **Set-up screens against ra2ref** (640x480, compare_screens.py): map
  dialog 99.44 % (Battle) / 99.39 % (FreeForAll), set-up 96.11 % /
  96.06 %. The differences are the reference's RA2.INI slot state (last
  country and colour in the first AI row), check box glyphs, slider
  thumbs and the pointer-dependent status line. Choosing a map again
  empties the AI rows in both.

## Save games: houses and scenario logic (m7.2, agent C, 2026-12-02)

- HouseClass (0x15F90 bytes, ctor 0x004E18C0) and FactoryClass (0x70,
  ctor 0x004B90A0) call AbstractClass's constructor 0x0040FFD0: both
  take a unique ID. The port's classes now derive from AbstractClass
  (What_Am_I 0x004F6B80 / 0x004B9F20, Size_Of 0x004EE890 / 0x004B9F30),
  which moves the port's unique ID numbering closer to the exe's.
- HouseClass Load 0x004EDA60 / Save 0x004EE440, the extras after the
  image in this order: BaseClass (+0x55F0; Save 0x0042C8E0, Load
  0x0042C6A0): its 0x78 raw bytes (== the image's +0x55F0..+0x5667),
  the nodes (count + 16 bytes: type index, x, y as i16, a rebuild byte,
  3 pad, attempts), the cell vectors at BaseClass +0x20 (house +0x5610,
  the port's AIData.BaseCells, the base edge cells) and +0x38 (count + 4
  bytes each); 12 CounterClasses (+0x5420..+0x54D0: count + ints); the
  supers (+0x19C, count + pointers); the related tags (+0x38); the anger
  nodes (+0x54F4, 8 bytes {house, value}); the scout nodes (+0x550C, 8
  bytes); five building vectors (+0x50, +0x68, +0x80, +0x98, +0xB0:
  count + pointers); a u32 flag for the COM object at +0x56CC (0 in all
  four sample saves). Consumed exactly in ALL01T.sav, SOV01T.sav,
  SAVE0029.SAV and SAVE4823.SAV (300..3156 bytes of extras per house).
  BaseClass::Load 0x0042C6A0 does read the +0x5610 vector (it adds the
  items to BaseClass +0x20), so the edge list is in the save; the port
  loads it and keeps it (the earlier rebuild after the load is gone).
- HouseClass +0x158: 12 WaypointPathClass pointers (the planning paths
  of the waypoint mode, made on demand by 0x004EE8A0, zeroed by the
  constructor at 0x004E26E2, deleted by the destructor at 0x004E3100).
  Every sample save has 12, all owned by the player house, all empty.
  WaypointPathClass: 0x40 bytes, vtable 0x007AEF28, constructors
  0x00724B10 / 0x00724BF0 (AbstractClass 0x0040FF10: unique ID -1;
  +0x24 = -1; a vector of 12-byte items at +0x28), list 0x00B25590
  (Put_All 0x0065651A), Load 0x00725050 / Save 0x00725170 (extras:
  count + 12-byte items). Port: RA2/WaypointPath.cpp (carried only).
- HouseTypeClass Load 0x004F9F60 / Save 0x004FA150: extras = three
  vectors (+0x14C, +0x168, +0x184: count + type pointers: the veteran
  infantry, units, aircraft); the runtime field is the colour +0xC0.
  +0x94 is not an ArrayIndex. The exe has a house type "<none>" the port
  lacks (every save logs it as not in the port's types).
- SideClass Load 0x0067B040 / Save 0x0067B160: extras = the house type
  indices (+0x98 vector: count + ints).
- FactoryClass extras: the queue (+0x3C, data +0x40, count +0x4C: count
  + type pointers). Load swizzles +0x54 (the object in production, in
  limbo) and +0x68 (the house).
- SuperClass: no extras; Load swizzles +0x24 type, +0x28 owner, +0x50
  anim, clears the charge drain timer (+0x40, +0x44) and puts a super
  with an anim into the list 0x00AC0BFC.
- TeamClass (0x9C, no extras): Load swizzles +0x24 type, +0x28 script,
  +0x2C house, +0x30, +0x34 (the zone: an object, in SAVE4823 an
  infantry; the port keeps a cell), +0x38, +0x3C / +0x40 (the targets),
  +0x44, +0x54 (the first member) and +0x70 (tag). The members chain
  through FootClass +0x4C4 (team) and +0x4C8 (next member); the port's
  Team_Persist_Member (called by FootClass::Persist) keeps the links
  until the teams' Persist_Loaded rebuild Members.
- TActionClass / TEventClass: the constructors (0x006AD370, 0x006E5DE0)
  put each object into the vectors 0x00ABFD88 / 0x00AC0808 and set
  ArrayIndex (+0x24) to its index; saves hold them in that order. The
  port keeps TActions / TEvents lists and matches a record by ArrayIndex
  and kind (+0x2C): every action and event of the four sample saves
  matched (ALL01 435/132, SOV01 380/138, the MP02T2 skirmishes 26/4).
- Types (matched by ID +0x24) and the fields the running game changes:
  TeamTypeClass instance count +0xD4 and house +0xC0 (a HouseClass; 49
  non-null in ALL01T); AITriggerTypeClass enable flag +0xA4 and weight
  +0xB8 (double; +0xC0 / +0xC8 the min/max weights); TaskForce,
  ScriptType, TriggerType, TagType: static. Triggers (0x44): type, next
  trigger, destroyed, the timer +0x30 (start, -, left), the events met
  +0x3C, enabled +0x40. Tags (0x38): type, first trigger, instance
  count, default cell +0x30, two flags. Scripts (0x30): type +0x24,
  +0x28, current line +0x2C.
- CampaignClass is not in Put_All (no reference to its vector 0x00A35D60
  on the save path): campaigns are not saved.
- Verified on the host: the round trip (RA2_PERSIST_LOGIC: every house
  and logic object saved, loaded back into itself, saved again) is byte
  identical in the MP06T2 skirmish at frame 5000 (421 objects: 4 houses,
  a factory, 28 supers, a team with 8 members), ALL01 (1597 objects) and
  SOV01 (1604 objects, 37 teams with 58 members) at frame 600; the
  skirmish's per-frame CRC log to frame 6000 equals a run without the
  round trip. The records of these classes cut from the four Windows
  saves (RA2_PERSIST_LOGIC_RECORDS) load with every record consumed to
  its last byte. Through Get_All (RA2_LOAD_AT_FRAME / RA2_LOAD_FILE) the
  port's own save and all four Windows saves load completely and the
  game plays on (SAVE4823: harvesters, new AI teams and buildings).
  Not run in QEMU or on the PowerBook.

## Save games: map objects and effects (m7.2, agent J, 2026-12-02)

Verified against ALL01T.sav, SOV01T.sav, SAVE0029.SAV and SAVE4823.SAV
(1.006, ra2ref) with scratchpad scripts over save_walk's object offsets
and with `tools/save_compare.py` (numbers only). Layouts:
re/formats/save.md "Map objects and effects".

- **TerrainClass** Load 0x006E4570 takes the object out of the unique ID
  table (0x00ABFF58) before the image is read and adds it again with the
  saved ID; the constructor 0x006E33D0 adds every terrain object to that
  table and the destructor 0x006E3620 takes it out (the port does the
  same now). In the samples: strength 200, IsDown set, the ground layer,
  the stage timer with start 0 and 0 left (its unused word +0xA0 holds
  stack garbage), step 1, the types announced TerrainTypes, screen
  points of the map's extent. 344 (ALL01T), 746 (SOV01T) and 206 (both
  skirmish saves) terrain objects.
- **The scenario's terrains**: LoadGame clears every object of the
  scenario before Get_All (Clear_Scenario 0x0065D370), the terrains
  too. The cells' occupier chains, occupation bits and TerrainAround
  counts come with the save's cells, so the loaded terrains need no Mark.
- **AnimClass** Load 0x00422C30: besides the swizzles (+0xB0 type, +0xB4
  owner object, +0x15C bullet) the palette pointer +0xBC is found again
  from the index +0xC0 that Save 0x00422D50 stores (the ColorScheme list
  0x00AB6EFC; -1 for none). The two sound controllers (+0x180, +0x194)
  are raw memory in the save. Samples: 35/44/48/71 anims, brightness
  1000 or a light value (882, 914), accumulator 1.0, draw flags 0x600 or
  0x1600, RemainingIterations 0xFF on the looping ones.
- **BulletClass**: Bullet.h had several offsets wrong (comments only:
  target, speed, warhead, weapon, bright, the arm timer, the
  coordinates). The constructor 0x0045F3B0, Init 0x0045F4F0, MoveTo
  0x004616B0, the AI's start and Load's swizzles give +0xCC bright,
  +0xD0 velocity, +0xF4 target, +0xF8 speed, +0x110 warhead, +0x118
  weapon, +0x11C source, +0x128 target coordinate, +0x138 damage
  multiplier, +0x13C an anim, +0x140 the explode flag; the BulletData
  block +0xA4..+0xCB follows YRpp's layout (no sample save has a bullet
  in flight). The AI waits while +0x13C is set and the explode flag is
  up; a bullet (or a parasite, +0x44) with that anim set is put back
  into the list 0x00AC0BF8 by its Load (not ported: the port's bullets
  start no such anim).
- **ParticleClass** Save 0x0060A650 sets +0x120 to 1 after writing the
  image; nothing else in 1.006 reads it (the constructor clears it).
- **ParticleSystemClass**: each sample has exactly one, the gas system
  (type GasCloudSys, lifetime -1, no particles, at 0xA80,0xA80), and the
  globals block's GasSystem pointer names it. The technos' pointers to
  their systems (+0x25C, +0x260, +0x268) now resolve after a load.
- **LightSourceClass** (0x4C) and **ParasiteClass** (0x58) have no port
  class for the game yet; LightSource.cpp and Parasite.cpp are carrier
  classes that load and save the exe's fields only. ALL01T's 18 and
  SOV01T's 36 lights: intensities 10, 200 and -149, tints 10..750,
  detail level 2, visibilities 3500..5000. ALL01T's four parasites
  belong to the four ADOG attack dogs (no victim, timers at 0). In the
  port a parasite goes with its owner (a Detach_All hook); both lists
  empty with the scenario.
- **Map +0x1158** (the tagged cells, saved after the cells): CellStructs;
  the exe's CellClass::ReplaceTag adds the cell every time it tags it:
  ALL01T has 360 entries and SOV01T 316, each cell twice. The port's
  list (Tag.cpp) is now the save's (order and duplicates kept).
- **Combat's delete queue** (port): Load_Game deletes the scenario's
  units, whose spawn managers queue their nodes with Combat_Remove while
  the vector loops delete those nodes; the next flush deleted them a
  second time (ALL01T crashed in Combat_Flush_Deletes once the loaded
  objects reused the freed blocks). ~ObjectClass now takes the object
  out of the queue (Combat_Unqueue) and Load_Game flushes the queue
  before the scenario clear.

## Phase 7 m7.4: the campaigns (branch phase7-campaigns)

- **Starting a mission directly.** Port-only switch `RA2_START_MISSION`
  (CampaignPlay.cpp, called from Select_Game case 8): the MAPSEL.INI
  stage section's `Scenario=` replaces the first map of the chosen side;
  `Scen.MissionNumber` from the digits. MAPSEL.INI's section names are
  case-sensitive in the port's INI: `ALL01`..`ALL12`, but `Sov01`..`Sov12`
  (the switch also tries the capitalised spelling). Every Allied and
  Soviet mission 02-12 starts this way and runs 9000 frames idle without
  a crash (host build, RA2_FAST).
- **Trigger events name countries.** AllDestroyed, BldgsAllDestroyed,
  EnteredBy and the other house events take a country index resolved by
  House_By_Country (0x004ED760), not the HouseClass ArrayIndex; the
  scripted player's `country=N` selector does the same.
- **Team script action 20 (change house).** 0x006B7FEC: every member
  gets vtable +0x378 (Set_Owner) with House_By_Country(argument); the
  members stay in the team (FootClass::Set_Owner 0x004CA7D0 does not
  remove them); the line is done. ALL02 (paradropped allies join the
  player), ALL05 (Tanya House, Spies House), ALL08 (the "...Landers"
  teams after the paradrop) rely on it.
- **Engineers capture** (0x00500AA0, 0x00500D23..0x0050143A): in the
  cell of its NavCom/TarCom building, missions Capture, Area Guard and
  Patrol; the building's tag springs ENTERED_BY; a Capturable enemy
  building changes owner unless it is being sold; the engineer is gone.
- **C4** (Tanya, SEALs: InfantryType +0xC10 `C4=`): MISSION_SABOTAGE
  (0x11). Can_Enter_Cell (0x00503190) lets a C4 infantry in Sabotage
  (and an engineer, +0xC11, in Guard/Area Guard/Patrol) into the target's
  cell. Per_Cell_Process 0x00501773: in the NavCom building's cell the
  tag springs ENTERED_BY; unless the building is selling or
  iron-curtained (vtable +0x32C), BuildingClass +0x5AF (IsGoingToBlow)
  is set, the timer at +0x420 {Frame, -, ftol(Rules C4Delay * 900)}
  starts and +0x438 keeps the planter; vtable +0x13C gets
  ftol(C4Delay * 450) (not ported); the infantry stops and scatters.
  BuildingClass::AI 0x0043CF20: the timer expired, Take_Damage(Strength,
  Rules C4Warhead, planter, forced); a bridge repair hut drops its
  bridge instead (0x00556520/0x00557090, not ported). Rules
  [CombatDamage] C4Delay is a double at +0x13B8 (0x00646C60).
- **Deleted tags and teams.** TeamClass::Detach (0x006B9590) clears the
  team's own tag (+0x70); without it ~TeamClass used a freed tag after
  Delete_Expired_Triggers (ALL02, crash/ASan use-after-free).
- **Attacking a building.** FootClass::Mission_Attack (0x004C44C0) moves
  through vtable +0x4C0 Approach_Target (FootClass 0x004C4C30; Infantry
  0x00508F30, Unit 0x00705070): a ring search for a cell within weapon
  range, fallback MapClass::NearByLocation (0x005502E0). The port uses
  the fallback for buildings only (a path into the building's own cell
  never exists).
- **ScenTime** (event 0x0D) compares the seconds Frame / 15: ALL11's
  "Heeeere's Cuuuba" (1860/1260/960 s by difficulty) and SOV07's
  "Massive Last Attempt" (2550 s) need 14000-38000 frames.
- **ALL05.** The nuclear silos (65,40 and 56,63) are outside the zone
  Tanya starts in until the map grows ("Resize Player View", after the
  spies infiltrate the battle lab NATECH at 100,94).
- **Spies (ALL05, agent H).** InfantryType +0xC12 is `Agent=` (the
  InfantryTypeClass Read_INI order: C4 +0xC10, Civilian +0xC0F, Engineer +0xC11,
  TiberiumProof +0xC0E, Agent +0xC12, Thief +0xC13, VehicleThief +0xC14,
  Doggie +0xC15). What_Action 0x00505390 / Assign_Target 0x00502470: a
  spy on a building with Spyable (+0x1219) gives action 9, mission
  Capture (8). Per_Cell_Process 0x00500AA0: in the target's cell a
  non-engineer agent calls BuildingClass 0x00452390 (inferred name
  Infiltrate) with its house, the building's tag springs ENTERED_BY
  (event 0x30 path) and the spy is removed. 0x00452390 by building kind:
  radar (+0x1344) 0x004F5880 (radar reset), Power > 0 (+0xC68) the
  blackout 0x004F5800 for Rules +0xB74 frames, a superweapon (+0x1374)
  0x0069EBB0 (charge reset), a building of [AI] BuildTech
  (Rules +0x83C/+0x848): house +0x205 (owner side 0) or +0x204 and the
  tech tree recheck (+0x144), Storage (+0x6FC) > 0 money theft, Factory
  0x28 (vehicles) house +0x207, 0x10 (infantry) +0x206; then EVA and
  vtable +0x11C(2). Ported: the flags and the recheck; the radar, power,
  superweapon, money and EVA parts are logged unported.
- **Why the spies stopped at 101,104.** Can_Enter_Cell 0x00503190 gives
  MOVE_DESTROYABLE for a cell with an enemy infantry when the walker has
  CombatDamage >= 1: the spy's MakeupKit (Damage=1) counts, so the spy
  bump-attacks the RedTeam E2s standing in the only road through the
  sandbag wall (102,103 / 102,104 / 103,104); the exe does the same.
  The scripted player clears the gate with Tanya first (real combat).
- **The spy's disguise.** Warhead +0x161 `MakesDisguise=`: Bullet
  Detonate 0x00462110 calls owner vtable +0x3FC (Disguise_As) with the
  target instead of the damage. TechnoClass 0x006D8680 sets +0x170
  (IsDisguised) and +0x174 (frame), then vtable +0x428; InfantryClass
  0x005092B0 keeps the look at +0x40C (type) and +0x410 (house);
  accessors vf +0xC0 (0x0041B410), +0xC8 (0x00509200, Rules
  AlliedDisguise +0xB6C / SovietDisguise +0xB70 when not disguised),
  +0xCC (0x00509270). Weapon +0x111 `FireOnce=`: Fire_At 0x006CA890 ends
  with Assign_Target(0) (a team member: 0x006B79E0, not ported); Weapon
  +0x11C is `Suicide=`. Range=-2 (-0x200) is infinite (0x006C4BB0).
  Targeting and guard scans do not look at the disguise yet.
- **Trigger action 40 (Resize Player View).** 0x006B1650: LocalSize
  (0x008325D8) = Data[0..3]; radar rebuild 0x00631D40/0x00634030;
  every cell's RecalcAttributes(-1), Update_Pathfinding_1 0x0054EBD0 and
  the subzones 0x00563D40; every building vtable +0x42C(1) (radar blip,
  TechnoClass 0x006D8120); VoxClass::Play. Ported: LocalSize, the cells,
  the zones (Map_Init_Zones); the radar parts are logged unported.
- **The silos are walled.** Both NAMISL stand inside a closed ring of
  NAWALL (overlay 26). Can_Enter_Cell 0x00503190: an intact wall
  (overlay +0x278, damage level below DamageLevels) is MOVE_NO unless
  the walker is armed (vf +0x28C) and its weapon's warhead has `Wall=`
  (warhead +0x144, 0x00733A90). Tanya's DoublePistols (HollowPoint) and
  Sapper (Super) have no Wall=, so her C4 cannot reach a silo in the exe
  either. The mission's way: destroy the prison CAMISC01 at 45,86
  (strength 1; "Prisoners 1", DESTROYED_BY_ANYBODY) and the captives
  (a Grizzly MTNK and four GIs of the Civilians house, "Prisoners 1b"
  action 14 -> country 22) join the player; the tank breaks the silos.
  An engineer of the player entering a silo ("Nuke N Entered",
  ENTERED_BY 22) counts as well (locals 5/6).
- **The prison fence (ALL05).** The captives stand inside CAFNCP
  (overlay 241: Wall=yes, Crushable=yes). Cell_Setup_Passability
  (0x00478F40) gives a crushable overlay passability 1, which
  MovementZone Normal (the Grizzly's) cannot cross (0x007E00C4), so the
  freed tank is in its own zone until a fence cell goes. Its 105mm (AP,
  Wall=yes) breaks the fence on a force-fire (the harness `attack X Y`
  on a wall cell). The exe updates the zones when a wall goes
  (ResetZones 0x0054FB20, RecalculateSubZones 0x00566340); the port
  rebuilds them all in CellClass::Damage_Wall (Map_Init_Zones).
- **Approach_Target (0x004C4C30).** For an attacker out of range of its
  TarCom: radius = weapon range (at least 255), while radius > 204.8
  (0x007A17B8); per radius the 25 angle offsets 0x007D8178 (0, +-1 ..
  +-6, +-8, +-16, +-24, +-32, +-48, +-64, in 1/256 turns) around the
  direction from the target to the attacker; the point is the target
  moved by radius at angle (dir * 256 - 0x3FFF) * -2pi/65536
  (0x0079B620). A cell counts when IsCloseEnough (0x006C4BB0), in the
  usable area and IsClearToMove for the walker's zone; else its eight
  neighbours (0x00851A70) are tried. A path longer than the Chebyshev
  distance + 8 (Attempt_Path 0x0042AA30) is refused. Fallback:
  MapClass::NearByLocation (0x005502E0). Without it the Grizzly asked
  for the cell next to the walled silo, which is not in its zone.
  The port leaves out cells on or under a bridge (Flags 0x80/0x100):
  the bridge part is not ported, and in ALL04 the destroyers were sent
  to 52,84 under the river bridge, which the port's path finder could
  not reach (the ships' Is_Destination_Reachable is true on the whole
  map). The ring's range is In_Range's: an arcing projectile (the
  destroyers' gun) gets no building reach.
- **AI factories at the scenario clear (port).** With the base nodes
  the campaign AI produces at mission end; Read_Scenario_Data deleted the
  factory's limbo object with the units and then reached it through
  AI_Building_Factory_Removed when the factory building went (crash
  loading ALL05 after ALL04). AI_Factories_Clear (Base.cpp) now abandons
  the AI's factories before the objects go; the exe's clear order for
  FactoryClass is not traced.
- **Campaign base nodes (SOV03, agent H).** HouseClass Read_INI
  0x004EBBB0 ends with BaseClass 0x0042C460 (inferred name Read_INI):
  `NodeCount=` and entries `NNN=<type>,<x>,<y>` of the house's map
  section (a type starting with '-' is a number, otherwise a building
  name, 0x004583D0); the node's +8/+0xC stay uninitialised stack words
  (port: 0). The campaign AI builds these nodes through AI_Building
  0x004E9660 (SessionType 0: every frame of HouseClass::AI) once its
  production has begun. SOV03: Other3 (country 20) owns NACNST, NATECH
  and a node NAPSYB at 101,27 (the cell of the Allied battle lab GATECH).
  The player's engineer enters the lab ("Entered Battle Lab", linked
  behind "Lab Damaged" on the lab's tag), the lab is sold ("Sell Lab",
  action 60), "Beacon Placed" begins Other3's production (action 3,
  country 20), Other3 builds NAPSYB (the map sets Cost=50), "Beacon
  Built" (BUILDING_EXISTS 183) starts the 300 s timer and "Change Beacon
  House" (action 36) hands Other3's objects to the player.
- **SOV03's gate.** The Allied base's south entrance is GAGATE_A at
  100,47 between two pillboxes; the road west of the base is another
  zone. Gates are not ported in Can_Enter_Cell (+0x135A), so the gate
  is a building like any other: the player's engineer stops at 101,48
  until the gate is destroyed. Since the defenses pick their own
  targets (agent G, 0x006C7AC0) the gate's pillboxes, the lab's E1s, FV
  and two Grizzlies kill ten conscripts and the engineer; the test
  builds power, barracks, refinery and war factory, seven Rhinos, and
  takes Yuri's four paradropped YURIs along (they take over a Grizzly).
- **InfantryClass::Ready_To_Commence (0x00508770)** asks the
  locomotor's vtable +0x80 (Is_Moving_Now), as UnitClass 0x00707A40
  does (agent I, SOV11's Kirovs); the port asked +0x10 (Is_Moving), so a
  jumpjet infantry hovering at its team's destination never left the
  team's Move for the player's order (ALL02's rocketeers stayed at
  115,125 with the attack queued; the play passed only while the
  random sequence let the engineers through). The exe also tests
  +0x57D (IsFiring), +0x7A (IsFallingDown) and the sequence's
  interrupt flag (DoControls 0x007A3474, 4 bytes per DoType: Down, Up,
  the deaths, Deploy, Undeploy, the air deaths may not be interrupted),
  and the moving case asks Get_Mission (vtable +0x16C); all ported on
  2026-12-07. Visible effect: a paratrooper no longer commences its
  queued mission (a team's Move, the player's order) while it falls;
  before, the port's paradropped infantry walked through the air
  (SOV09's "Initial Drop" Russians "arrived" at Z 1639 by frame 132,
  they now land at ~362 and only then move).
- **SOV05 regression (2026-12-07).** phase7-sov05-win passed at 344232d
  and failed after agent H's merge (fc98c41 already; agent I's side
  afc1b15 with UnitClass Is_Moving_Now passed). Not one wrong change:
  the campaign base nodes (609f079, 0x0042C460) shift the object IDs and
  the random sequence from frame ~127, and with them disabled the run
  still diverges from frame ~316 (b611ad5's Approach_Target ring search
  and In_Range). The battle then runs differently: on main the last
  of country 14 (an IFV and two pillboxes at 74..76,46, off the road)
  were still alive when the final 4000-frame sweep ended, part of the
  conscripts were busy with civilian buildings in their way
  (Foot_Attack_Obstacle: MOVE_DESTROYABLE for a non-allied building,
  CAWASH07/CAPARS04 at 79,54 / 76,54); on some builds the Tesla
  troopers did not reach the tower. The play's final sweep now gets
  7000 frames (Do_Win at ~10080).
- **TechnoClass::Can_Passive_Acquire (0x006D40C0)**: a techno whose
  capture manager (+0x230) holds a victim (+0x24) does not acquire a
  target of its own (ported 2026-12-07). Before, an idle Yuri next to
  enemies mind-controlled one after the other, each capture freeing the
  last thrall (Capture() lets the old victim go); now he keeps it. The
  player's explicit order still swaps the victim.
- **ALL02 and SOV09 after the paratrooper fix (2026-12-07).** Both plays
  had relied on paratroopers walking through the air: ALL02's Russian
  paradrops now land and stay in Area Guard (the play's units attack
  them, Do_Win at ~5200); SOV09's Russian drop groups (script "patrol to
  A": action 16 not ported, the members keep Hunt) land at ~362 and are
  shot up by the SEAL line and prism towers, so the Yuris can no longer
  walk to the president at frame 900. The play holds them at 49,60 (out
  of the towers' 8-cell range), they take the SEALs one by one, and then
  the president once no SEAL is left (Do_Win at ~3560).
- **ALL05 and the defenses.** With auto-targeting the six RedTeam
  Tesla coils (97/107,110 at the gate, 94/107,92 at the lab, 97/104,78)
  kill Tanya. In the exe a spy blacks the base out: one in a power
  plant calls HouseClass 0x004F5800 (house +0x5668 = 1, a timer at
  +0x1EC/+0x1F0 started now, its length +0x1F4 = Rules
  SpyPowerBlackout), Powered= defenses go offline, and disguised spies
  are not targeted. None of that is ported; the test destroys the
  map's 15 Tesla coils (RedTeam's six, OrangeTeam's at the second silo
  and the rest) and the 10 battle lab guards Tanya leaves as stand-ins.

- Save games (Phase 7): the exe keeps a building's art.ini animations
  (ActiveAnim, IdleAnim, ...) as free AnimClass objects (OwnerObject 0)
  that the building points at from its anim slots; SAVE4823 holds 20 of
  them (NAPOWR_A, NACNST_A, GACNST_A, ...). The port draws these with the
  building, so Get_All drops them after swizzling (Saveload.cpp
  Drop_Building_Anims); loaded, they were drawn a second time through
  ANIM.PAL (garbled power plant and construction yard).

## Phase 7 m7.4: auto-targeting (agent G, 2026-12-03)

The port's campaign gate (`Guard_Scans_Enabled`, `RA2_CAMPAIGN_GUARD_SCANS`)
is gone; units pick targets as game.exe does in every session type.

- **No guard look.** The vtable +0x408 slot that Mission_Guard
  (0x004C4660) and Mission_Area_Guard (0x004C5900) call is 0x0041B440
  (`return 0`) for Techno/Unit/Building and 0x00503E00 for infantry,
  which is the idle random animation, not a scan. Target acquisition is
  in TechnoClass::AI (0x006C74C0), part 0x006C7AC0.
- **Targeting timer.** TechnoClass +0x148 (start) / +0x150 (duration);
  the ctor (0x006C0CD0) starts it at Frame with 0x2D and sets +0x3F4
  (last targeting frame) to Frame. Saved with the object.
- **0x006C7AC0.** When the timer has run out: vtable +0x450 (Techno
  0x006D8F90 returns 0; Foot 0x004CDBD0: mission 0x1D) selects +0x458
  (not ported); otherwise in Mission Move (2), Harvest (10) or Guard (5)
  with 0x006D4180 true: +0x3F4 = Frame and Target_And_Estimate (vtable
  +0x344, 0x006D46D0) at the own coord with THREAT_RANGE; a new target
  sets +0x404 (auto-acquired). Assign_Target (0x006C9AF0) clears +0x404
  first. TechnoClass::AI drops an auto-acquired target when the mission
  is 0, 7, 0xD, 0xE, 0x10, 0x12..0x14, 0x16..0x18 or 0x1C.
- **0x006D46D0.** Timer = (Area Guard ? Rules +0xBF8
  `GuardAreaTargetingDelay` (36) : Rules +0xBFC `NormalTargetingDelay`
  (27)) + Random_Ranged(0,2) ([General], defaults in the Rules ctor
  0x00640B80). An auto-acquired TarCom is dropped when Can_Fire (+0x368)
  says ILLEGAL (5) or RANGE (8), kept on CANT (6) with a spawn manager;
  without a target Greatest_Threat (+0x36C) picks one. DistributedFire
  (+0x5CF) and the damage estimate are not ported.
- **0x006D4180 (should auto-target).** An AI foot in an Aggressive
  (TeamType +0xAD), non-Suicide (+0xAF) team in Move without a target:
  yes. Otherwise 0x006D40C0 must hold; the BalloonHover (+0xB1A) move
  case; without OpportunityFire (+0x5CE) only in Guard.
- **0x006D40C0 (can passive acquire).** DAT_00AC01CC is a .bss zero (its
  time test always passes); not temporal (vtable +0x1C4, +0x208);
  TechnoType +0xB49 `CanPassiveAquire` (default yes); a garrisonable
  building (+0x121E) only with occupants (0x004532F0); not while a
  capture manager (+0x230) is busy; a human player's engineer
  (Infantry vtable +0x304 = InfantryType +0xC11) never; armed (vtable
  +0x28C).
- **Greatest_Threat (0x006C6530; Foot 0x004C8420, Infantry 0x00505120,
  Unit 0x00706A10, Building 0x00442650).** `NoAutoFire` (+0xAEC) of a
  human house: none. THREAT_RANGE: Guard_Range(0), else the longest
  weapon range in cells + 1 (+ `AirRangeBonus` +0x5B4); THREAT_AREA:
  Guard_Range(1) (Patrol: mode 2). The scoring (Evaluate_Object
  0x006C5570) is not ported: the nearest candidate wins.
- **Detach (0x006D2D10).** When the detached object is TarCom and the
  timer has more than 10 frames left (and ScenarioLoading 0x00A40774 is
  0), the timer restarts with Random_Ranged(4,8).
- **IsControlledByHuman (0x004F52F0).** SessionType != 0: IsHuman
  (+0x134); campaign: IsHuman || IsPlayerControl (+0x135).
- **Port deviation found on the way.** BuildingClass Can_Fire
  (0x004443B0) asks vtable +0x30C (0x00450360: powered +0x530, Tesla
  charge +0x54C >= 2, house power) before firing; the port has no power
  test, so an unpowered Tesla coil fires (open item).
- **Campaign plays.** With enemies that defend themselves the scripted
  players had to fight: SOV01 (the conscripts clear the second bridge
  hut before the engineer goes in), ALL02 (the rocketeers clear the
  chapel before the engineers arrive).
- **Host build: wide swprintf.** The port compiles with -fshort-wchar;
  the C library's swprintf expects a 32-bit wchar_t, reads the format
  wrong and writes past a 16-bit buffer (sidebar queue count of 20 E2:
  stack smash). Sidebar.cpp uses Wide_Format (Widestr.h); Loaddlg.cpp's
  delete question still calls swprintf (open item).
- **Explosion_Damage's air pass (0x0047E2C0).** Above the cell floor the
  exe first takes the AircraftTracker's objects around the cell (on the
  map +0x74, active +0x7D, Strength > 0) within CellSpread, then the
  cell occupiers. The port takes technos in the air or top layer (it has
  no tracker). Seen in SOV07: flak shells against hovering rocketeers
  burst at about floor + 170 while the rocketeer flies ~330 leptons
  higher, so they still do no damage (open item).
- **Sidebar production needs the tech tree.** The scripted player's
  `produce` now refuses a type the house cannot build (Can_Build 0):
  production of an unbuildable type is abandoned by the tech-tree check
  during the placement's Unlimbo, which deleted the object Place_Object
  still logged (host crash with SOV07's radar before a refinery).

## Mind control, SOV09 and SOV11 (Phase 7 m7.4, agent I, 2026-12-03)

- **CaptureManagerClass** (RTTI 0x42, 0x30 bytes, vector 0x008505A0;
  port `RA2/CaptureManager.cpp`): AbstractClass + `+0x24` the controlled
  techno, `+0x28` its original house, `+0x2C` the owning techno. RA2
  controls one victim per manager. TechnoClass `+0x230` is the manager,
  `+0x234` MindControlledBy. TechnoClass::Init (0x006C1C50) creates the
  manager when weapon 0's warhead (`+0xAC`) has `MindControl=` (WarheadType
  `+0x153`). ctor 0x00467DB0, Can_Capture 0x00467F80 (other house, not
  `ImmuneToPsionics=` TechnoType `+0xAFD`, not already controlled, not
  iron-curtained), Capture 0x00467FF0 (frees the old victim, takes the
  new one: Set_Owner to the controller's house, the victim leaves its
  team, drops destination and target, Guard), Detach_Unit 0x00468120,
  Draw_Links 0x00468150 (a line to the victim for selected
  controllers), Free_All 0x004681E0 (back to the original house; called
  from FootClass's Limbo/removal 0x004CCE40 and the techno's dtor
  0x006C20B0), Load/Save 0x00468280/0x00468300 (pointers fixed up).
- **The bullet.** BulletClass::Detonate (0x00462110) with a MindControl
  warhead does no damage: it springs the victim tag's events 6
  (attacked by anybody) and 0x2C (attacked by house) with the shooter as
  source, calls Capture and plays `YuriMindControlSound` (Rules
  `+0x20C`). GetFireError (0x006C9873) refuses a MindControl weapon on a
  target the manager cannot capture.
- **Infantry keep their target.** InfantryClass::Enter_Idle_Mode
  (0x00503C00) queues Attack while TarCom is set (keeps missions 0x11
  and 8, not in 0x19/0xB); the port's version sent a Yuri that finished
  a move to Guard and he never reached SOV09's president.
- **Save games.** The CaptureManagers vector is saved like the other
  objects (48-byte image, no extras). Round trip on the host (SOV09,
  save at frame 700, load at 760): three managers back, "owner YURI,
  victim CIVA (controlled by it), original house Germans"; tools/
  save_walk.py consumes every byte. No Windows sample save has a
  manager, so the layout is checked against the exe's Save only.
- **SOV09** ("Pres is Captured" = event 44 attacked by house 5, the
  Africans, whose Yuri drop team takes the president PRES; "Pres is Dead"
  = event 41 first damaged): the mind control does no damage, so the
  capture fires and the mission is won (frame 1603 capture, Do_Win 1694).
- **SOV11 and the Kirovs.** The map's "Starting Forces" trigger (frame
  45) puts the two Kirovs (ZEP, jumpjet locomotor, BalloonHover) into
  the teams "Player Kirov 1/2", which move them 9 cells north and stop.
  A balloon stays in the jumpjet's hovering state with IsMoving set, so
  the port's UnitClass::Ready_To_Commence (0x00707A40), which asked the
  locomotor's Is_Moving (vtable +0x10), never let a queued Attack
  replace the team's Move. The exe asks Is_Moving_Now (vtable +0x80),
  false while hovering; with that the Kirovs fly to CARUS03 (46,43) and
  bomb it, the player as the killer. Since auto-targeting (agent G) the
  Yuris of BadGuy2's base (around 78,90) mind-control Kirovs flying over
  it (frames 4100/4363 on the direct line), as Yuri does on Windows; the
  play routes the Kirovs west round it (60,125) first: "Yuri Defeated"
  at frame 7370.
- **Approach_Target** (0x004C4C30, notes): `HunterSeeker=` is TechnoType
  `+0xAF2` (such units head for the target itself), `CanApproachTarget=`
  `+0xAFB`. The ring search is still not ported.

## Flak against jumpjets (Phase 7 m7.4, SOV07, 2026-12-06)

- **FlakProj** (rules: `Inviso=yes`, `AA=yes`, `AG=no`, `Ranged=yes`,
  `Inaccurate=yes`, `FlakScatter=yes`; no ROT, not Arcing). BulletType
  offsets from Read_INI 0x00464800: Inviso +0x26E, Ranged +0x270,
  Inaccurate +0x272, FlakScatter +0x273, AA +0x274, AG +0x275, Arcing
  +0x26B, Floater +0x265, DetonationAltitude +0x28C.
- **Target point.** Move_To (0x004616B0) takes TargetCoords from the
  target's vtable +0x58 (0x004102E0 for every object = Center_Coord,
  +0x48): a hovering rocketeer's own Coord, at its height.
- **Scatter (0x004617A0..0x004618E5).** FlakScatter and Inviso:
  radius = Random_Ranged(0, 2 x BallisticScatter (Rules +0x139C)) x
  ftol(float 3D distance source→target) / weapon Range (+0x118 →
  +0xB4); angle = Random_Ranged(0, 0x7FFFFFFE) x 2^-31 x 2π, made a
  direction (Dir_From_Rad) and back; Y −= Fast_Sin x r, X += Fast_Cos x
  r, Z stays. Both from Scen's random (0x00A3D290 +0x218).
- **Inviso.** The shot is set at the (scattered) point (after the line
  obstacle test 0x00569FB0, not ported); Speed (+0xF8) = 0 and the
  velocity is scaled by 0.0 / |v| (constant 0x0079B610), i.e. zeroed.
- **Detonation.** BulletClass::AI's non-ROT path (0x0046002F) first
  compares |velocity| with 8.0 (0x0079D558): slower shots detonate this
  frame (after the gravity step: 6 leptons below the point). The port
  let the zero-velocity shot fall under gravity until it was 2 levels
  above the floor of the target cell, which is why the flak burst
  ~330 leptons under the hovering rocketeers (findings "auto-targeting").
- **Fire_At (0x006CA890) side notes.** A shooter whose locomotor is
  moving (Is_Moving, +0x564 vtable +0x10) without TechnoType +0xB44
  makes the bullet inaccurate (+0xA0); Inaccurate + Arcing + FlakScatter
  without Inviso has its own scatter (0x006CAE16, not ported; no RA2
  projectile uses it); after Move_To an Inviso shot copies the target's
  +0x79 (OnBridge).
## Power, blackout and disguise: ALL05 without stand-ins (Phase 7 m7.4, ALL05 agent, 2026-12-06)

- **Is the building on?** BuildingClass vtable `+0x30C` (0x00450360,
  name inferred Is_Powered_On): off when the building is switched off
  (`+0x530`, unless two or more "overpowerers" `+0x54C` feed it), the
  techno's `+0x3FC` timer runs, it is dead or typeless, or the type is
  `Powered=` (`+0x1217`) with a positive `Power=` drain (`+0xC6C`),
  `TogglePower=` (`+0x11FE`, default yes) and its house's power fraction
  is below 1.0. `NeedsEngineer=` (`+0x1206`) asks the engineer flag
  `+0x59C`. The port keeps the drain/fraction test and the switch; the
  overpowering, the `+0x3FC` timer and the engineer flag are not kept.
- **Can_Fire** (vtable `+0x368`, 0x004443B0): a CanBeOccupied building
  without occupants is FIRE_ILLEGAL, `+0x135D` gives FIRE_CANT, an
  unpowered building FIRE_CANT, `+0x5D8` FIRE_REARM; then TechnoClass's
  test and a turret facing check. The port does the power test and
  falls through to TechnoClass (Tesla coils at low power or in a
  blackout no longer fire).
- **Power blackout.** HouseClass 0x004F5800 sets the recalc flag
  `+0x5668` and starts the CDTimer at `+0x1EC`/`+0x1F4` with Rules
  `SpyPowerBlackout` (`+0xB74`, [General], 1000 frames).
  Recalc_Power (0x004F2CC0) takes the output as 0 while the timer runs;
  HouseClass::AI (0x004E411C) stops it at Remaining()==1 and
  recalculates. Saved at `+0x1EC`/`+0x1F4`. Building_Infiltrate
  (0x00452390) calls it when a spy enters a building with `Power=` > 0
  and speaks EVA_PowerSabotaged (owner) or EVA_BuildingInfiltrated +
  EVA_EnemyBasePoweredDown (spy's player).
- **Disguise in targeting.** TechnoClass vtable `+0xC4` (0x0041B420,
  name inferred Is_Disguised_To) answers `+0x170`; InfantryClass
  (0x00509390) adds: the spy's house is no ally of the viewer, no
  sensors of the viewer over the cell (`+0xAC`, not kept), and the look
  (`+0x410`) is the viewer's own, an ally's or none. Evaluate_Object
  (0x006C5CB2) rejects such a target unless the viewer's type has
  `DetectDisguise=` (`+0xAF9`); an AI house still takes it by chance
  while the target's `+0x184` timer runs (Rules `+0xC08`), not kept.
  The port tests it in the threat scan and in Team_Quarry.
  `PermaDisguise=` (`+0xAF8`, InfantryClass 0x00509330 / TechnoClass
  0x006C1A70) disguises as the own house, which fools no enemy: a spy
  must "attack" an enemy soldier (MakeupKit) to take his look.
- **ALL05 the intended way** (tests/autotest/phase7-all05-win): the
  spies take a RedTeam conscript's look and walk past the Tesla coils;
  one enters the NAPOWR at 104,102 (RedTeam blackout, frame ~1547),
  Tanya clears the gate guards, two spies enter the battle lab
  ("BattleLab Entered", "Resize Player View"). The next batch comes only
  when all spies are used up: one blacks out RedTeam again (~4240) so
  Tanya walks to the prison (45,86, "Prisoners 1b" ~6389); the other two
  enter OrangeTeam's NAPOWR at 50,68 one after the other (~8620,
  ~9570): one blackout of 1000 frames is too short for the Grizzly to
  shell the silo at 56,63 (~560 frames from 52,64) and get past the
  coils 44,61 / 44,65 / 37,45 on the only road north (west round 38,49).
  It waits at 49,22 out of every coil's reach until a spy of the third
  batch blacks out YellowTeam (NAPOWR 60,32, ~13680) and shells the silo
  at 65,40 from 63,36 (its south side 65,47 is not reachable; the east
  strip around 66,73 is a dead end). Victory 2 at frame ~14650.
- **Open: Tanya's C4 on a 1x1 building.** MISSION_SABOTAGE (0x11):
  Per_Cell_Process (0x00501773) plants the bomb only in the building's
  cell, but WalkLocomotion's Set_Head_To (0x0071F590) forces the spot
  only for missions 7/8/9/0xB/0x19 and Find_Infantry_Spot (0x004764B0)
  refuses building cells, so she stops next to it.
- **Spies stuck at 39,55** when sent to OrangeTeam's power plants
  at 50,58 (earlier attempts); 50,68 and YellowTeam's 60,32 are
  reachable. Not analysed.

## Super weapon countdowns (Phase 7 exit, super timers agent, 2026-12-07)

Reconstructed from game.exe 1.006 (RA2/Super.cpp, RA2/Tactical.cpp
Draw_Timers, RA2/Dialog.cpp, RA2/Saveload.cpp). (V) = checked against
ra2ref (SAVE4823.SAV loaded in the original at 640x480).

- **The list** 0x00A35DB8 is a DynamicVectorClass<SuperClass *> (Vector
  0x00A35DBC, count 0x00A35DC8). Grant (0x0069CD7C, after the on-hold
  part, before the ManualControl branch) adds the super when its type has
  `ShowTimer=` (+0xE8) and the owner's HouseType is not
  `MultiplayPassive` (+0x1A6); Remove (0x0069CF40), the used one-time
  super in Place (0x0069D243) and the destructor (0x0069C8B0) take it out
  (ID + shift down). Nothing else touches it: the list is in grant order,
  any house's supers (the AI's too), so every player sees every
  ShowTimer countdown (SAVE4823: the computer's nuke and Iron
  Curtain).
- **The drawing** is the end of TacticalClass::Render mode 2/3 (after the
  objects, 0x006A5061..0x006A5252) on the composite surface, every frame
  (the composite is rebuilt from the tile surface each frame, so there is
  nothing to draw "only when changed"; a few short lines, cheap next to
  the layers). Lines from the bottom up, a line index counting only the
  lines drawn: (1) the mission timer while it runs (Scen +0x7C8 start !=
  -1), caption Scen +0x7D4, the player's colour scheme; (2) each super of
  the list in its owner's scheme, caption the type's UINameText (+0x60),
  skipped in a campaign (Session.Type 0) while on hold with nothing
  charged yet (time left == RechargeTime); (3) every house whose blackout
  timer (+0x1EC) has time left, caption MSG:BlackoutTime, the house's
  scheme.
- **Print_Timer** (0x006A5280, fastcall line/scheme + 4 stack args):
  seconds = frames / 15; `L"%s  %02d:%02d"` (two spaces; minutes % 60,
  seconds % 60) or `L"%s  %d:%02d:%02d"` from an hour on. At 0 seconds
  with flash fields (supers only: the 64-bit Audio_Get_Time at +0x40 and
  the flag +0x3C) the flag toggles once a second and while set the line
  uses ColorSchemes[0]. Point: x TacticalRect.Width - 3, y
  TacticalRect.Height - (font LineHeight + 2) × (line + 1) (Width and
  Height, not X/Y), window = the composite's rect; printed through
  0x00497B40 with flags 0x4618 (TPF_RIGHT | TPF_BACKGROUND black box |
  0x4000 | 0x18). 0x00497B40 (the ColorScheme overload of
  Fancy_Text_Print_Wide) formats the text (the formatted timer line is
  used as a format again) and prints it in the scheme's base colour: its
  HSV (+0x308) through 0x004FF050 into the surface's pixel format. (V):
  the ref's first frame after the load shows "Atombombe 06:17" and
  "Eiserner Schutz 00:00" right-aligned above the command bar in the AI's
  orange (255,162,25), the ready line flashing to (255,150,0); the port
  draws the same boxes pixel for pixel (474 text pixels, 1401 box pixels
  per line), (255,162,24) and the same flash colour (16-bit rounding).
- **Save games:** Put_All/Get_All write the list after Supers as u32
  count + the supers' swizzle IDs (0x0065661E / 0x006577AD: the load
  empties it first). The scenario image (0x00660F60 / 0x006610C0) holds
  the mission timer (+0x7C8 start, +0x7CC, +0x7D0 left) and its label
  (+0x7D8, 32 chars); the load sets the caption +0x7D4 to the label's CSF
  string again (0x0066124D) or the empty string 0x00839D4C. The port's
  TriggerScen had +0x7D4 as the label; it is the caption pointer.
- **Trigger action 103** (0x006AE87F, jump table 0x006AF754 index 102):
  the mission timer's caption = LoadString(the action's text +0x54),
  label copied; no text: the empty string. Action 27 (timer set) clears
  both. Both then redraw the tab (0x006A17B0, not ported).
## Power at low output: port against the exe (SOV07, 2026-12-07)

SOV07 timed out after fc0a14b (Powered= buildings offline at low power)
with the player's base at 609/610. Checked whether the port is stricter
than game.exe:

- **Is_Powered_On** (0x00450360): the exe compares the house's power
  fraction (0x004E8330: 1.0 when the drain is 0 or not above the
  output, 0.0 at no output, else output/drain on the x87) with the
  constant 1.0 at 0x0079A708; any fraction below 1.0 switches a
  `Powered=` (`+0x1217`) drainer (`+0xC6C` > 0) with `TogglePower=`
  (`+0x11FE`) off unless two overpowerers feed it. One unit short is
  enough, as in the port. TESLA, NAFLAK and NARADR have `Powered=yes`
  and the default `TogglePower=`.
- **Power_Output** (0x00449D40): `Power=` (+ the `+0x538` extra power
  and the upgrades when `+0x5C6`) times the health ratio (0x005D4540,
  `fimul`, ftol): a damaged plant gives less, as in the port. 609 was
  four full plants and a damaged one.
- **Recalc_Power** (0x004F2CC0): sums Power_Output/Power_Drain over the
  house's buildings with `+0x74` set and not in limbo (`+0x76`); the
  port tests `IsActive` (`+0x7D`) instead of `+0x74`. In a campaign
  (Session.Type 0) a human or player-controlled house skips buildings
  whose `+0x373` (IsDiscoveredByPlayer) is clear; the exe sets it when
  the player discovers the object (0x006C2440 region, also setting the
  house's recalc flag `+0x5668`) and at creation in a campaign from the
  shroud of the cell (0x006D8156). The port never sets `+0x373`, so it
  cannot take the filter over yet (it would zero the player's power);
  it only matters for player buildings placed under the shroud. Open
  in docs/todo.md.

So the port is not stricter than the exe: the SOV07 base lost power
because the GI raid of frame ~8600 destroyed the plants at 76,70 (from
the map) and 72,73. The play now builds a margin (seven plants spread
south and west, later flak); tests/autotest/phase7-sov07-win.play.

### Building Mission_Attack: defences go dormant (found with SOV07, 2026-12-07)

A debug run of SOV07 (flak shots logged) showed the flak cannons firing
18 times in 35000 frames while ten rocketeers hovered over the base; the
dumps show Tesla coils and flak cannons in Mission Attack (1) without a
target. The port has no BuildingClass::Mission_Attack (vtable +0x1F8,
0x00446920): MissionClass's returns 450 and never leaves Attack, and
AI_Targeting (0x006C7AC0) only scans in Move, Harvest and Guard, so a
defence that lost its first target never takes another one. The exe's
Mission_Attack (normal case, type +0x1352 SAM= clear): no TarCom →
Assign_Target(0), clear +0x534, Queue_Mission(Guard) + Commence unless
the mission is Wait (0x1C), return 1; else Can_Fire(TarCom, weapon,
true) through a jump table (0x00447214): AMMO/ILLEGAL/CANT/RANGE drop
the target and go back to Guard (1), ROTATING/MOVING turn the turret
(1), FACING/REARM turn it (2), CLOAKED calls vtable +0x3F0 first, BUSY
returns 1, OK fires (upgrade weapons, prism support, charge anims from
0x00446DE3). With the mission part ported the defences re-acquire as in
the exe; SOV07 (both build orders), phase5-combat and phase7-save pass,
but the plays tuned against dormant defences need replaying: SOV03 (the
pillbox at 94,80 kills the engineers; the lab fight leaves 14 stand-ins
instead of 2; with ten Rhinos and the pillbox fought first it is 4,
the engineers take the lab, but the psychic beacon is destroyed right
after it appears, "Player Loses"), ALL05 (the spies for 52,74 die) and SOV11 (three flak cannons at the
start corner survive). Kept on its own branch for now (docs/todo.md).

## Phase 7 exit checks in QEMU (Mac OS 9.2.2, 2026-12-07)

German debug build of 2e9a786 (+ the tool fixes below) in the RA2 QEMU
instance (os9-emu with its own `EMU_RUN_DIR`); the PowerBook
was off. A QEMU pass is a smoke test (AGENTS.md); nothing here is
acceptance or timing.

- **Windows saves** (ra2ref, deployed with `EMU_EXTRA_FILES`), each
  loaded at frame 1500 of the MP06T2 skirmish (`RA2_LOAD_FILE`) and
  played ~60 s (3500-4500 frames) on: `phase7-lwq-all01t.txt` ALL01T.sav
  10234 objects, `phase7-lwq-sov01t.txt` SOV01T.sav 15222,
  `phase7-lwq-save0029.txt` SAVE0029.SAV 22271,
  `phase7-load-windows-qemu.txt` SAVE4823.SAV 22324; "LOADING GAME
  [...] Complete" about 1.5 s after "LOADING GAME". The shots show the
  sidebar with the save's side, credits and cameos (SAVE0029 Kraftwerk;
  SAVE4823 Kraftwerk, Raffinerie, Kaserne; SOV01T the Tesla-Reaktor once
  the construction yard stands), the command bar and the map; the
  missions' triggers, the AI teams and harvesters run on (SAVE4823: the
  computer's team destroys the player's construction yard). ALL01T: the
  statue's wrong palette is the known item (todo "Lamp-post light
  sources"); "34 building anims dropped", "Map +0x50: 2 entries not kept"
  as on the host.
- **Save and load through the dialogs** (`phase7-saveload-qemu.txt`):
  in-game "Speichern" with "[LEERER SLOT]" selected writes SAVEF42D.SAV
  (5.4 MB of state, "Einsatz gespeichert."), in-game "Laden" lists it
  first and selected, loads it (7824 objects) and the game plays on.
  From the main menu ("Einzelspieler", "Einsatz laden", "Laden") the save
  loads too ("LOADING GAME [SAVEF42D.SAV] Complete") but the port then
  logs "unported: start the loaded game (Select_Game case 9)" and shows
  the single-player menu again: **load from the main menu does not start
  the game** (RA2/Init.cpp, game code, same on the host).
- **Mid-mission save/load** (`phase7-campsl-qemu.txt`, ALL01 40 s in):
  save 6.66 MB, load 10215 objects, ALL01's triggers fire on after the
  load ("Enable Cargo 3/4", "Cargo Plane 1", "Objective 1"). Same on the
  host (10216 objects). Both log "swizzle: ... 5 unknown" (pointers to
  records of classes the port does not save), and the smoke columns over
  the harbour are gone after the load (anims/particle systems not kept,
  m7.2 items).
- **Skirmish maps** (`phase7-qemu-map.txt` with the map and 3000 frames):
  MP02T2 (temperate, 2 players), MP31S2 (snow, 2), Arena (urban, 4) start
  and run 3000 frames in ~52 s; every computer player deploys its MCV,
  plans its base and builds (MP02T2 power plant, barracks, refinery,
  three pillboxes; Arena 3 bases, power, barracks, refineries, a Tesla
  coil by frame 2169). Arena's coloured specks near the start are on the
  host too.
- **ALL01 won** (`phase5-all01-win.txt` + `.play`, RA2_FAST): Tanya
  across the water at frame 1181, the harness stand-ins (2 DRED, 79
  objects of house 1), "Mission Victory" at frame 1343, the score
  screen, ALL02 starts (shot of ALL02's first view).
- **SOV01** (`phase5-sov01-play.txt`): the start, the MCV, power plant,
  barracks, 29 conscripts and the engineer's bridge repair (frame 5099)
  run as on the host, but the 51 E2 sent over the bridge never log
  "army at the Pentagon"; the host waits the same way (frame 133817), so
  the scripted win is broken on main (2e9a786), not on the Mac (it won
  at frame 8265 in Phase 5). Mid-mission save/load of SOV01 passes
  (8.4 MB state, 15179 objects, 0 unknown pointers, "Objective 1" after
  the load). No hang: a run with a shot every 30 s instead of the wait
  for the army reached frame 84973 (~9.5 min); the base view simply
  does not change. Note for QEMU runs: RA2PPC-Debug.log is buffered
  (RA2LogIdle), so a run that does not quit before `EMU_TIMEOUT` (QEMU is
  stopped hard) loses the log's last minutes; a script should end with
  `quit` well before the timeout.
- **Persistence round trips on big-endian PowerPC**
  (`phase7-persist-qemu.txt`, `phase7-persist-all01.txt`):
  RA2_PERSIST_LOGIC identical (ALL01 frame 600: 1597 objects, 104
  triggers, 435 actions; skirmish frame 2000: 419 objects),
  RA2_PERSIST_TECHNO at frame 3000: 69 objects, 0 failures. RA2_PERSIST_TEST
  (cells, types) and RA2_PERSIST_SAV (Windows techno records) cannot run
  on the Mac: each needs a second full copy of the state (8 MB realloc),
  and the heap has ~20 MB free after the scenario read ("Persist: out of
  memory (8388608 bytes)"); Load_Game/Save_Game stream 64 KB blocks and
  are not affected. On the host RA2_PERSIST_SAV fails on main too: in all
  four Windows saves every unit, infantry and building writes 1 byte
  differently at image +0x404 (231/212/29/38 objects): the
  IsTargetAutoAcquired byte mapped there for the auto-targeting
  (Techno.cpp `image.Bool(0x404, ...)`) does not hold what the Windows
  saves have at +0x404.
  Fixed 2026-12-07: the exe touches TechnoClass +0x404 only as a byte
  (sets 1 at 0x006C7B65/0x006D436B, clears in Assign_Target 0x006C9B01,
  tests nonzero at 0x006C7A5F/0x006D4773) and its constructor leaves it
  uninitialised, so Windows saves hold leftover heap bytes there (0x10,
  0x30, 0x40 ... 0xC0, all "true" to the exe); the port's bool wrote 0x01.
  The field is now a raw byte persisted with U8: all four saves write back
  0 differing bytes (host).

Tool fixes (QEMU only, tools/ and the Mac autotest runner):
- The guest RTC ran in UTC (QEMU's default) while hfsutils stamps the
  deployed files in the host's local time and Mac OS keeps local time:
  "[LEERER SLOT]" (dated now) sorted below saves deployed an hour "later",
  so "Speichern" picked an existing save and asked to overwrite it.
  QEMU now runs with `-rtc base=localtime`.
- `deploy` removed earlier saves with `hls -1`, which leaves out
  invisible files, so the hidden EMU_EXTRA_FILES saves stayed for every
  later run; now `hls -1a`, keeping the data items' ALL01T.sav.
- The Mac autotest runner (Platform/ra2_autotest.c) read a script line
  longer than 95 characters as two lines, the rest a "bad command"; it
  now drops the rest of an over-long line. HFS file names have at most
  31 characters, so the per-save scripts have short names.

## Loading a save from the main menu (Phase 7 m7.3, 2026-12-07)

Reconstructed from game.exe 1.006 Select_Game (0x005135F0, RA2/Init.cpp).

- **Case 9** (0x00513D06): Init_Campaigns (0x005127F0) inside a counter
  0x00A40774 (++/--, read nowhere the port reaches), LoadOptionsClass on
  the stack, LoadDialog (0x0053B190: the dialog 0xB7; "Laden" loads the
  save through Load_Mission -> LoadGame 0x00656890), the destructor
  0x0053B130. Cancelled: back to the single-player menu (choice 1).
  Loaded: a local flag is set and the code jumps to the start of every
  game (0x00514520, the end of the choice switch).
- **The common start** (0x00514520): WWKeyboardClass::Clear, Init_Random
  (0x00515710), the planning manager's reset (0x00613E50, PlanMgr.cpp:
  the planning paths and their nodes freed). With the load flag (or the
  recording playback 0x00A3D8C8) the scenario start (0x0065BC70, with
  the "About to load a %d player game" line, the timing set-up and the
  recording write) is skipped; both go to the tail 0x00514527: the
  IsTGrowth/IsTSpread log lines, the network timing (session types
  other than 0/5), Game::CallBack, the pointer hidden, the palette fade-in
  (0x004955D0 with Game::CallBack, unless 0x007CE008), the hidden page
  black (vtable +0x18 Fill 0) and shown (DoBlit), the pointer shown,
  MouseClass vf13(0x13, 0) / vf14, TabClass vf36(1) (unless 0x00A40D13),
  RedrawSidebar(0), CallBack, the pointer hidden; return 1 into
  Main_Game's game loop.
- **Init_Random after a load:** outside a recording (0x00A3D8C8,
  0x00A3F600 bit 2) and in a campaign or skirmish (Session.Type 0/5) it
  takes a new seed from the system time / GetTickCount (unless a fixed
  seed 0x00A40D40) and seeds Scen +0x218 and the non-critical generator
  0x00839218 with it. So a game loaded from the menu draws other
  random numbers than the save's state would have; a game loaded in-game
  (LoadOptions in the in-game menu) keeps the save's generator. The port
  does the same (Init_Random after Load_Game; RA2_SEED fixes it in
  tests).
- **Port:** the screen part of the tail is Run_Game's set-up
  (Conquer.cpp: Init_IO, Activate, Reposition_Buttons, the redraw, the
  pointer captured), as for a new game; Load_Game restores the theme of
  the save (Theme_Block). The session type comes from the save
  (Load_Game), so after a loaded skirmish Select_Game opens the skirmish
  set-up again, after a campaign the main menu, as in the exe.
  Host (tests/autotest/phase7-menuload.txt): a port save, SAVE4823.SAV
  (skirmish, 22324 objects) and ALL01T.sav (campaign) load from
  "Einsatz laden" and play on a minute with sidebar, command bar, radar
  buttons, credits and theme as after the in-game load; SAVE4823 plays
  the same events at the same frames as the in-game load of
  phase7-load-windows.txt (the computer's attack on the construction
  yard at frame 25369, its sale).

start corner survive).

Merged on branch worktree-agent-a4a0d9207c657a9ae (2026-12-07,
90b2049, 0776d42). Checked against the jump table 0x00447214 (targets
for FireError 0..10): AMMO, ILLEGAL, CANT and RANGE drop the target and
go to Guard (return 1); REARM and ROTATING return 2; OK, FACING, MOVING
and BUSY return 1. Not ported:
the SAM= case (type +0x1352), the +0x534 clear, vtable +0x3C8, +0x5AD,
the FIRE_FACING turret re-ask and CLOAKED's vtable +0x3F0 call; the fire
itself stays in BuildingClass::AI (Building.cpp 348).

### AA, AG and LandTargeting in Can_Fire (2026-12-07, fed3205)

With the defences firing again, flak cannons shot ground units and
every ground gun hit rocketeers (ALL02 lost its rocketeers to the
chapel's guards). TechnoClass::Can_Fire 0x006C94F5..0x006C961E: a
target in the air (vtable +0x54 IsInAir, 0x005D5410 / 0x004CCE70: on
the map and Height >= 2*CELL_HEIGHT) needs the projectile's AA=
(BulletType +0x274); an object on the floor (+0x50 IsOnFloor) that is
not on water or beach (LandType 2/6, unless on a bridge) is illegal for
a firer whose TechnoType LandTargeting (+0x54C) is 1 (NAFLAK, NASAM,
ships); a non-object target needs AG= (+0x275) unless in the air, and a
cell on land is again illegal for LandTargeting=1. The naval weapon pick
for a target on water (vtable +0x2BC, -1 illegal) is not ported.
Select_Weapon 0x006C14E4: the secondary weapon is taken for a target in
the air when its projectile has AA= (the flak trooper's flak gun). The
port's extra rule "secondary if its value is higher and the primary's
below 0.5" stays.

### TEvent 32/57 count placed buildings (2026-12-07, 3d287c3)

"Building exists" / "does not exist" (TEventClass::Check 0x006E6558 /
0x006E657B) read the house's building counter (+0x5460, Owned_Count),
which excludes objects in limbo; the port counted every BuildingClass of
the type, the factory's limbo object included. SOV03's "Beacon Built"
fired as soon as Other3 began to build the beacon.

### Campaign AI building placement and "Sell building" (2026-12-07, 395313b)

Exit_Object's AI building case (0x00440520 case 6; 0x004417A5): in the
campaign 0x004F5320 accepts a base node's cell as it is (no
Building_Type_Fits); 0x00458B10 (inferred name Can_Place_AI) checks the
foundation cells: 0 free (placed), 1 only the house's or its allies'
units and infantry stand there (they scatter, the node's attempts +1 by
0x0042CB70, return 1: the factory retries after PlacementDelay; only in
multiplayer is the node dropped after Rules +0xC3C attempts), 2 blocked
by an overlay, terrain, a building or an enemy (0x00441CCA: a wall or
gate node is removed from the list, any other node with that cell goes
back to 0,0, so the next try uses 0x004F03C0; return 0, the factory
gives up). The port used Building_Type_Fits and otherwise
Find_Building_Spot, which returns StartCoord 0,0 for a campaign AI
without a base centre ("NAPSYB cannot be placed at 0,0").
TActionClass action 60 (0x006AE0F2) was not ported: every building on
the map (IsActive, IsDown, not in limbo) whose tag holds the trigger is
sold (vtable +0x188, Sell_Back(1)). In SOV03 "Sell Lab" sells the
battle lab the engineer took; until then the lab blocked Other3's
beacon node at 101,27 and "Change Beacon House" (75 frames after "Beacon
Placed") handed the player an unbuilt beacon, "Beacon Destroyed" fired
at once.

### Plays against defences that keep firing (2026-12-07)

Replayed as a player would, no new `destroy` stand-ins: ALL03 (wait for
the map's reinforcements, then the beacon; f1534a6), ALL05 and SOV05
(the forks' plays, f1534a6), SOV01 (`fight` the four CAWA2 parts of the
Pentagon instead of one attack_all, ddb8651). Still open:

- **SOV03 without stand-ins** (play draft: build twelve Rhinos, fight
  the pillboxes, gate and lab guards, capture the lab). The lab is
  taken, sold ("Sell Lab", action 60), Other3 places the beacon at
  101,27 (frame ~25764), "Beacon Built" starts the timer and "Change
  Beacon House" hands it over; the player's 30+ units in area guard
  around it do not hold off the "Beacon Attack Teams" waves (one every
  900 frames, rocketeers among them, which the Rhinos cannot hit): the
  beacon falls at ~29800, before the timer runs out; with flak bought
  as well the draft runs short of money for its twelve Rhinos. The
  committed play (its old `destroy` of the lab guards, now 4 objects)
  adds three flak tracks and six flak troopers and holds the beacon
  until "Beacon Deployed" (Do_Win 22743).
- **SOV09**: the prism towers (ATESLA at 57,53 / 57,56 / 57,62 / 57,66,
  range 8, Powered=) re-acquire, so the Yuris die on their way to 49,60
  (only the one on the cell's west spot survives) and the president at
  63,60 lies inside the towers' range; before, the towers went dormant
  after their first target. Coming from the west (44,61) one Yuri takes
  the whole SEAL line with explicit orders, but a SEAL thrall sent to
  plant C4 on 57,56 dies first. Needs another way in (the towers'
  power plants at 64..70,52..66 are deep in the base).
- **SOV11**: the army fights its way through the south gate (TESLA
  106,121, NAFLAK 104,121 / 108,121; frame ~1700) but dies on the way to
  the flak at 72,122. Cause found with a fire/bullet trace: BulletClass
  ::AI (port, partial) detonates a ballistic shell as soon as it enters
  the target's cell less than two levels above the floor while
  descending; Explode snaps to the target only within 128 leptons. A
  Rhino firing at a conscript on the same level (BadGuy1's E2 at
  109,129, cell floor 416) bursts 168..263 leptons short, outside the
  Cannon's spread: 400+ hits, no damage. The Apocalypse fires its
  MammothTusk (AAHeatSeeker, AG=no) at ground infantry through the
  port's extra Select_Weapon rule (secondary when its value is higher
  and the primary's below 0.5); the missiles burst ~1300 leptons away.
  Both need the exe's 0x0045F710 detonation test and 0x006C1380's
  weapon choice; the fork's "undamageable Tesla at 106,100" is probably
  the same shell problem.

## Hardware acceleration on the PowerBook (Phase 8 spike, 2026-12-01)

Question (owner): can the PowerBook's graphics hardware (ATI Rage LT Pro,
QuickDraw 3D RAVE, accelerated QuickDraw) speed up the frame? Measured on
the PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, profile build, branch
`phase8-hw-spike`. In-game numbers are means over the stored frames with
a logic pass (shots over 150 ms left out); combat = `phase5-combat*.txt`,
scrolling = `perf-tactical*.txt` (segments still/keys/edge/jump),
800x600 and 1024x768 through `--ini` with `[Video] ScreenWidth/Height`.

### Where the frame goes (before)

| Scene | fps | frame | tactical | tcopy | doblit | drawit | layers (voxel) | present |
|---|---|---|---|---|---|---|---|---|
| combat 640x480 | 40.1 | 24.9 | 20.7 | 5.7 | 6.7 | 3.8 | 4.3 (3.2) | 0.8 |
| combat 800x600 | 28.1 | 35.6 | 31.2 | 9.9 | 11.3 | 4.6 | 5.1 (3.7) | 1.2 |
| combat 1024x768 | 17.8 | 56.2 | 50.0 | 17.4 | 19.6 | 5.4 | 7.2 (4.6) | 1.8 |

tcopy (the whole tactical view restored from TileSurface each frame) and
doblit (the composite compared with the primary, changed spans copied)
are two whole-view passes over memory: 50 % of the 640x480 frame, 60 % at
800x600, 66 % at 1024x768. Drawing the objects themselves is 4-7 ms.

### What the hardware can do (gfx_bench, Platform/ra2_gfxbench.c)

`options.cfg gfx_bench=1` runs micro-benchmarks at the first display
switch (800x600x16, frame 960 KB) and logs them:

| Operation | ms per 800x600 frame | MB/s |
|---|---|---|
| RAM → RAM copy (RA2CopyPixels, dcbz) | 12.8 | 75 |
| RAM → RAM memcpy | 15.1 | 63 |
| RAM compare of two equal frames | 13.2 | 73 |
| CopyBits RAM → screen | 13.1 | 73 |
| CPU write RAM → screen (FPU 8-byte stores) | 22.2 | 43 |
| CPU read screen → RAM (FPU) / memcpy | 72.9 / 102 | 13 / 9 |
| CopyBits screen → screen (shifted, scroll) | 4.8 | 200 |
| RAVE texture new+detach 256x256x16 | 1.8 | 74 |
| RAVE full-screen opaque textured quads (130 of 64x64) | 11.1 | 86 |
| RAVE 300 blended 64x64 ARGB16 quads | 24.1 | 102 |
| RAVE 300 QADrawBitmap 64x64 | 33.2 | 74 |
| RAVE empty frame with swap (back → front) | 7.8 | 123 |
| RAVE draw buffer CPU read | 72.8 | 13 |

Engines: "ATI 3DRage QD3D Rave Engine" (vendor 1, id 4, optional
0x3F07F2BE, fast 0x3FDF: textures, blending, CL8 textures fast, draw
buffer access; 7.0 MB texture memory) and Apple's software engine.
`NewGWorld(useDistantHdwrMem)` fails (-155): no offscreen GWorld in video
memory, so VRAM → VRAM blits are only possible inside the screen (or a
RAVE draw context).

Conclusions:
- The G3's memory is the bottleneck: a RAM → RAM copy is no faster than
  CopyBits to the screen (75 vs 73 MB/s). Every whole-frame pass costs
  ~8 ms at 640x480, ~13 ms at 800x600, ~21 ms at 1024x768.
- RAVE fills at 86-102 MB/s, barely faster than the CPU copies, plus
  QASync waits; 300 blended sprites take 24 ms (the software object pass
  takes 4-7 ms). Reading back the draw buffer is 13 MB/s, so any mix of
  hardware terrain and software objects (which need the terrain under
  them for shadows, translucency and the Z buffer) costs more than it
  saves. Moving everything to RAVE would mean redoing the Z-buffered,
  palette-remapped, alpha-shaded blitters as textured quads, which is
  exact neither in pixels nor in cost. **RAVE is not worth it for RA2.**
- The only hardware operation clearly faster than the CPU is the ATI
  2D blitter inside video memory: 200 MB/s, 2.7x a RAM copy. It helps
  where the whole picture moves: scrolling.

### Prototype: render_dirty (no hardware, removes the two passes)

`options.cfg render_dirty=1` (default 0; `check` verifies): the software
draws record the rectangles they write into the CompositeSurface while
GScreenClass::Render draws after mode 1 (objects, sidebar strip, pointer;
WWLib/Dirtyrec.h: Object_Blit, Bit_Blit/RLE_Blit, the XSurface/DSurface
fills, lines and copies, BitFont text, isometric tiles). The next mode 1
restores only those rectangles and this frame's new strips from the
TileSurface (instead of the whole view), and Blit_Display copies only
those rectangles of the view (plus everything outside the view) through
the primary's changed-span compare. Scroll frames and complete redraws
take the old whole-view path. The picture is the same: `check` compares,
each frame, the composite with the terrain outside the recorded
rectangles (unrecorded writes) and the primary with the composite after
the copy (stale pixels): host combat and scroll scripts 1,200 frames
each, PowerBook combat 300 frames, 0 and 0.

| Scene (PowerBook) | before | render_dirty=1 |
|---|---|---|
| combat 640x480 | 40.1 fps (24.9 ms, p95 36.1) | 55.7 fps (17.9 ms, p95 23.6) |
| combat 800x600 | 28.1 fps (35.6 ms, p95 47.9) | 54.9 fps (18.2 ms, p95 25.6) |
| combat 1024x768 | 17.8 fps (56.2 ms, p95 68.8) | 49.4 fps (20.2 ms, p95 31.1) |
| still 640 / 800 / 1024 | 46.9 / 33.0 / 21.1 fps | 58.7 / 58.7 / 58.5 fps (60 fps cap; busy 11.2 / 12.3 / 15.7 ms) |
| keys scrolling 640 / 800 / 1024 | 28.7 / 18.9 / 12.3 fps | 29.9 / 22.2 / 15.4 fps |
| edge scrolling 640 / 800 / 1024 | 35.6 / 23.4 / 14.6 fps | 39.5 / 33.8 / 28.5 fps |

Combat 800x600 after: tcopy 9.9 → 1.2 ms, doblit 11.3 → 2.2 ms.

### What remains: scrolling

A keys-scroll frame at 800x600 with render_dirty: scroll (Shift_Both:
composite and tile shifted in RAM) 12.1 ms, doblit 8.3 (the whole view
compared: everything moved), present 7.3 (the whole view by CopyBits),
drawit 4.1, layers 3.5. With the 2D blitter: shift the tactical view on
the screen by CopyBits screen → screen (~3.5 ms of blitter time at
800x600, measured 4.8 ms for the full screen) and present only the new
strips and the object rectangles; that needs the present to come from
the composite's dirty rectangles directly (no whole-view primary compare,
or a primary shifted by the same blit) and the TileSurface shifted alone
(or kept as a ring buffer so nothing is shifted). Estimate at 800x600:
keys frame 45 → ~22-25 ms (40-45 fps).

### Recommendation for Phase 8

1. Make render_dirty the default after a playtest (docs/playtest.md), and
   keep `check` in the autotests that draw new things (selection boxes,
   health bars, the radial indicators and shroud edges of mode 2 are not
   ported yet: each new drawer must go through a recorded sink).
   Expected: 640x480 and 800x600 combat at ~55 fps, 1024x768 at ~49 fps
   (60 fps cap), still view at the cap at every size.
2. Hardware-assisted scrolling: screen → screen CopyBits for the moved
   view, present of the dirty rectangles straight from the composite,
   tile surface as a ring buffer. Expected keys scrolling 30 → 45+ fps at
   640x480, 22 → 40 fps at 800x600.
3. Sidebar (drawit 3.4-5 ms every frame): redraw and compare only when it
   changed.
4. No RAVE renderer. Mac OS 8.6 and Macs without RAVE lose nothing; the
   gfx_bench RAVE import stays weak.
5. 1024x768 is offered as in the original (the mode list with widths 640,
   800 and 1024) and runs on the PowerBook; with render_dirty it is
   playable (49 fps combat). The panel's native size: no scaling.

## Phase 8: performance and the minimum Mac (2026-12-07)

Profile build of main after the spike merge (1da2c7a and the commits
after it), the same scripts and set-up as the first benchmark
(docs/requirements.md "Measurements 2026-12-07"): three Macs at once
through macdbg, `[Video]` in the uploaded ra2.ini, `display_mode=switch`,
`render_dirty=1` in options.cfg. Means over the frames with a logic pass
(combat) or per segment (scrolling), shots over 150 ms left out. Summary:
docs/benchmarks/2026-12-07-phase8.json.

### render_dirty after the merge

- Since the spike (2026-12-01) these drawers were ported: selection
  boxes and action lines (playtest fixes 1), the super weapon countdown
  text (Print_Timer), the Tesla bolts and Prism lasers (Ebolt.cpp) and
  the spark particles. Host runs with `RA2_RENDER_DIRTY=check`:
  phase5-combat (1200 frames), perf-tactical (900), phase5-super (600),
  phase7-mode-battle (8700, AI attacks, selection), phase7-super-timers
  (6900) all 0 frames with unrecorded writes and 0 with a stale primary.
  phase6-battle (Tesla coil and Prism tower placed) had 1498 of 1500: Beam_Draw
  and the spark particles write through `Lock` without a Dirty_Note
  (44efa66); after the fix 0 and 0.
- Results below; the gain is the two whole-view passes (tcopy, doblit)
  gone, as in the spike.

### Results (render_dirty=1, SIZE 120 MB)

fps / busy ms per frame (p95 frame ms); before = the first benchmark
the same day (render_dirty=0, docs/requirements.md).

| Scene | PowerBook G3 333 | iBook G3 700 | Power Mac G4 400 |
|---|---|---|---|
| Combat 640x480 | 51.5 / 15.3 (29.7); before 35.0 / 31 | 56.8 / 9.6 (19.3); before 52.3 / 18.3 | 58.1 / 9.0 (18.3); before 56.3 / 15 |
| Combat 800x600 | 49.1 / 17.4 (32.9); before 23.8 / 42 | 57.8 / 10.1 (19.5); before 37.6 | 57.9 / 10.0 (18.4); before 47.3 |
| Combat 1024x768 | 42.7 / 23.1 (39.3); before 15.9 / 63 | 56.9 / 13.2 (21.4); before 24.5 | 57.0 / 13.2 (20.5); before 30.8 / 35 |
| Still 640 / 800 / 1024 | 56.9 / 56.3 / 53.9 | 58.5 / 58.4 / 56.6 | 58.5 / 58.8 / 58.3 |
| Keys scrolling 640 / 800 / 1024 | 27.3 / 19.5 / 15.3 | 42.5 / 30.2 / 19.2 | 48.0 / 33.2 / 24.9 |
| Edge scrolling 640 / 800 / 1024 | 34.8 / 27.5 / 21.2 | 43.5 / 35.7 / 25.8 | 46.3 / 31.5 / 25.9 |
| Jump 640 / 800 / 1024 | 40.5 / 38.7 / 26.3 | 43.8 / 37.6 / 29.5 | 41.9 / 48.4 / 37.1 |
| Combat 640x480, 32-bit desktop (display_mode=native) | – | 57.0 / 9.4 | 57.9 / 9.2 |
| Busy battle 640x480 with sound (phase6-battle) | 49.4 / 17.7 (32.7); m6.5: 35.2 / 28.4 | – | – |

The game draws at most 60 pictures per second (the 60 fps cap), so
57-58 fps means the Mac waits for the next tick. The free memory in
combat: ~33.6 MB at 640x480, ~32 MB at 800x600, ~27 MB at 1024x768.

- **Exit criterion met:** a busy battle at 800x600 on the PowerBook
  needs 17.4 ms busy per frame (49 fps, p95 32.9 ms) against the 33 ms
  budget; the m6.5 battle with music, EVA and effects 17.7 ms at
  640x480. Frames over 40 ms in the battle: 18 of 1220 (m6.5: 79 of
  ~880); the slowest ones are file reads in the audio zone (one frame
  337 ms with 312 ms `file`, two of 100-120 ms), not decoding: the
  decode-heavy frames now spend 3-12 ms in `audio`.
- **Scrolling is what is left on the G3:** keys scrolling at 800x600 on
  the PowerBook is 19.5 fps (busy 50 ms: `scroll` 14 ms for the shifted
  composite and tile surface, doblit 9.5 ms for the whole moved view
  into the primary, present 8.5 ms by CopyBits). These are whole-view
  memory passes again (the view moved); the spike's hardware scroll
  (screen → screen CopyBits, tile surface as a ring buffer, present from
  the composite's rectangles) removes them. Follow-up in docs/todo.md.
- The sidebar (`drawit`) is now a large part of a still frame on the
  PowerBook (3.4-5.5 ms): the exe blits it only when it changed
  (0x00ABCD85, not ported).
- 32-bit desktops cost nothing measurable with render_dirty and the
  tables (only the changed rectangles are converted).
- iBook after the runs: the desktop is clean again (the left-overs of
  the first benchmark are gone).
- render_dirty=check on the PowerBook (combat 640x480): 0 frames with
  unrecorded writes, 0 with a stale primary; 598 of every 600 frames take
  the partial copy.

### Sound starts

The tail of slow frames in the busy battle (m6.5) came from
DS_Channel_Start prefilling all four 0.24 s frames of a channel at once
(IMA decoding, ~1 s of sound per started sample). The port now decodes
two frames at the start and one more in each of the next two mixer
passes, before the passed-frame refill, so the writes stay in buffer
order and the cursor (0.48 s away) never meets an unfilled frame
(7215481). Only the driver's timing changes; the same samples play.

### Memory

FreeMem in combat with the 96 MB partition: 9.1 MB left at 640x480,
2.4-2.9 MB at 1024x768 (the game itself takes ~87 / ~94 MB). The SIZE
resource is now 120 MB preferred, 96 MB minimum (ad62aad): ~34 MB / ~27
MB stay free at 640x480 / 1024x768 (table below). A Mac with 128 MB of
physical memory gives the game ~90 MB with virtual memory off: too
little; with virtual memory on (Mac OS 9's default "+1 MB") it starts
with the 96 MB minimum.

### Screen left-overs after quitting

The shell switches the screen back to the desktop's mode after the
game; the Display Manager did not redraw everything (iBook G3: parts of
the last picture or a white window stayed). RedrawScreen (sdl.c,
6d4a2a0) shows and disposes a window over the gray region, which makes
the Window Manager post updates to every window behind it, and draws
the menu bar.

### 32-bit screens

A window surface in 32 bit (a driver without thousands, or
`display_mode=native` on a millions desktop) converted every changed
pixel with SDL_MapRGB. Each bit of the 32-bit pixel is a copy of one
bit of the 16-bit pixel, so the pixel is the OR of two 256-entry tables
(high byte, low byte; 2 KB): exact for RGB565 and RGB555 (all 65536
values checked), unscaled rows without the column map (6d4a2a0).

### Mac OS 8.6 (DingusPPC)

`tools/os9-emu.sh` with `EMU_ENGINE=dingus`, Power Mac 7600 (604),
German Mac OS 8.6, `DINGUS_RAM="--rambank1_size 128 --rambank2_size
128"` (the old 64 MB cannot hold the 96 MB partition), private Xvfb,
sound into the null sink; debug build of 6d4a2a0's tree,
tests/autotest/phase8-dingus86.txt. Result **pass** (RA2AUTOTEST.log
`result=pass`, RA2PPC-Debug.log `WinMain returned 0`): the colour check
(800x600 thousands desktop, no question), the display switch to 640x480
thousands through the Display Manager, Sound Manager output (24
channels, 22050/44100 Hz primary), the intro movie's Bink start, the
title, the main menu ("Main menu shown" at 44.5 s game time, shot
p8-86-menu.bmp: the German menu with "Version 1.006"), quit and the
mode restore; 70-112 MB free in the partition. Under the interpreter
the game needs ~108 s of guest time to the menu and back.
Two lessons: the emulator's screenshots (every 300 s) all came after
the game had already quit, so they showed only the desktop; read the
logs in the image (`EMU_ENGINE=dingus tools/os9-emu.sh collect`)
before judging a run by its screenshots. macdbg cannot drive DingusPPC:
its MACE Ethernet is a register stub without a packet backend, so
MacDbgAgent in the guest is unreachable; the 8.6 check stays file
based (autotest script in, logs out).

## Phase 9 start: Yuri's Revenge's start-up and main menu (m9.1, 2026-12-07)

Owner's decision 2026-12-07: Yuri's Revenge before English (no English
data at hand: the install is German, the Steam folder "Command & Conquer
Red Alert II" holds only the Mental Omega mod). The RA2_YURI build
(docs/plan.md "Phase 9 plan") builds the same sources as gamemd.exe.

- **Decompile.** `re/decomp-out/gamemd.exe/` (git-ignored) has 17,388
  functions. Several start-up functions are not Ghidra functions
  (Init_Bootstrap_Mixfiles 0x005301A0, the rules loader 0x0052CD70, the
  shell art 0x0072AA40, the video memory query 0x004A4130): read them with
  capstone from the string's push (`xref` of the string address).
- **Archives.** gamemd.exe mounts each of its archives before Red Alert
  2's (MixFileClass searches the list in order, so YR's files win):
  EXPANDMD99..00, RA2MD, RA2, CACHEMD, CACHE (both cached), LOCALMD, LOCAL;
  LANGMD before LANGUAGE (WinMain 0x006BD7E8); CONQMD, GENERMD/GENERIC
  (cached), ISOGENMD/ISOGEN (mounted here, not per theater), CONQUER,
  CAMEOMD, CAMEO; the maps are MAPSMD*.MIX only (MAPS*.MIX when there is
  none), so Red Alert 2's campaign maps are not mounted; MULTIMD.MIX
  (no MULTI.MIX); THEMEMD.MIX or else THEME.MIX; the movies are the
  pattern of the last existing probe of MOVIES01/MOVMD01/MOVMD03 (each
  also under MIXFILES\): MOVMD*.MIX with this install, so MOVIES01/02.MIX
  are not mounted; NTRLMD before NEUTRAL (0x00534E50); LOADMD before LOAD
  (0x00552CC0); AUDIOMD.MIX (inside LANGMD.MIX) if available, else
  AUDIO.MIX (0x00406C43). Install items: `RA2_YURI_DATA_ITEMS` and the
  `*.yro` map packs (the exe also searches `*.YRM`).
- **INI names.** RA2MD.INI, ra2md.str (-> RA2MD.CSF), RULEMD*.INI,
  RULESMD.INI, ARTMD.INI, AIMD.INI (LANGRULE.INI unchanged), SOUNDMD,
  EVAMD, THEMEMD, BATTLEMD*, UIMD, MAPSELMD, MISSIONMD, MPModesMD.ini:
  `retro68/RA2/FileNames.h`. The loaders keep game.exe's structure (the
  rules loader 0x0052CD70 is game.exe 0x005129C0 with the names changed).
- **Default mode.** Without a mode in RA2MD.INI, WinMain (0x006BD947)
  takes 800x600 when a flag test passes (0x00887625, 0x00887598 < 5) or
  the card has more than 2 MB (0x004A4130: DirectDrawCreate + GetCaps),
  else 640x480; game.exe always takes 640x480. Under Wine (ra2ref) YR
  stops at 640x480 with "Fehler - Grafikmodus konnte nicht eingestellt
  werden"; at 800x600 it runs. The port's YR defaults to 800x600 (its
  DirectDraw reports 4 MB).
- **Main menu.** Same art names as game.exe (MNSCRN*, MNBTTN, Ra2ts_l);
  YR's versions come from its archives (LANGMD.MIX has its own RA2TS_L.BIK
  with the "Yuris Rache" logo, no RA2TS_S). The version line is 1.001.
  Host at 800x600 against ra2ref: the buttons and version line identical
  (0 pixels over a difference of 15), the warning monitor's animation
  differs by its phase only.
- **Popups.** gamemd.exe has a fourth popup picture PUDLGBGY.SHP and the
  palettes DIALOGY.PAL and DIALOGN.PAL (name table 0x00844B9C). Out of the
  game the popup is PUDLGBGN with DIALOGN.PAL (0x0062225F -> 0x0072B030);
  in the game PUDLGBGA/S with DIALOG.PAL by the player's side, the Yuri
  side PUDLGBGY with DIALOGY.PAL. With game.exe's DIALOG.PAL the exit
  question's picture (Yuri in the storm) showed white blotches; with
  DIALOGN.PAL it is identical to ra2ref.
- Same data tables in both exes: the voxel normals and the arc tangent
  table (`tools/make_voxeldata.py` finds them at other addresses and
  writes byte-identical RA2Voxel.dat), the window cursor; gamemd.exe has
  98 dialog resources (game.exe 97).

## Phase 9 m9.2: Yuri's Revenge's front end (2026-12-07)

- Layout (gamemd.exe 0x0060C0C0, Layout_Child): the RA2 branch that
  centres a 640x480 design area in the screen is gone; children stay at
  their template position (YR's templates are 533x369 DLU = 800x600). Only
  the popups 0xB7, 0x2B4, 0xBBB, 0xF5, 0x2B5, 0xB8, 0xA3, 0xB6, 0x10C,
  0x73, 0xFF, 0xEA are still centred on 640x480, and only in the game
  (0x0060B7A0). 0x007F5BE0.. is the design table {640,800,1024; 480,600,768}.
- Frames: YR's Draw_Frame (0x006208F0, game.exe 0x005FDB20) draws a
  bevel when the thickness is 2: outer ring light 0xC5BEA7 (0x00AC1B98)
  at the top and left, dark 0x807A68 (0x00AC1B94) at the bottom and right,
  inner ring swapped, the odd corners in the mean. gamemd.exe passes 2 at
  10 of the 11 call sites (the exception 0x00610B36 = game.exe 0x005EE2F6).
  The trackbar paint is otherwise byte-identical to game.exe's.
- Screen art: YR gives most shell dialogs their own large picture with
  its own palette (table of names 0x00844D4C.., set per dialog in
  0x0060CF00): 0x94 FSBKGDLG.PAL (the emblems FSALG.PAL / FSSLG.PAL via
  0x006035F0), 0x6B MnScrnLCustomizeBattle, 0x102/0xBC/0xBD/0xC2/0xC9
  MnScrnLCoopGameSetup, 0x113 CustomMatchLobby, 0x114 MyInformation,
  0x10E/0x11C MultiplaySelection, 0x10F/0x11D LoginScreen, 0xE6/0xF3/0xF4
  RegistrationScreen, 0xE7 NewNick2, 0x116 BuddyList, 0x117 quickmatch,
  0x112 AutoLoginQuery, 700 WOLOptions, 0xD6 WOLSoundOptions, 0x103/
  0xBC6/0xBC7 SYCRBKMD + YSCORE.PAL, 0x108 MPYSCRNL + MPYSCRN.PAL; the
  rest SHELL.PAL with MNSCRNS/MNSCRNL. Each large picture is loaded only at
  800x600; the small one is MNSCRNS. The names are in .data and are
  upper-cased in place by MixFileClass::Offset (a string literal crashes).
- Faction choice: no boot camp (its slot loads the Soviet emblem again);
  fixed rectangles in 0x00608500; hints 0x7A7/0x7A8.
- Saves: "Einsatz laden" (0x00559C20) needs a save of YR's version
  0x2B898 (0x0083D560); RA2's 0x288CC saves count as old.


## Phase 9 m9.3: Yuri interface (2026-12-08)

- Side index: gamemd.exe keeps the player's side as an index at Scen
  +0x34B8 (0 Allied, 1 Soviet, 2 Yuri; the constructor 0x00683610 sets 0,
  the scenario clear leaves it). Read_Scenario 0x00684620 sets it from
  the first player node's country's HouseType +0xBC (observer -3 counts
  as country 0); most interface checks stay "== 0" against "!= 0", so
  the port's Scen.IsAllied is "side == 0". Like game.exe's 0x0065EB40,
  Read_Scenario_Data sets the side again for a session after the scenario
  clear: the port missed that (both builds), so a session always loaded
  the Allied side's art. The skirmish dialog (game.exe 0x00683BF0) reads
  the countries and then RulesClass::Read_Sides 0x0064BC10; without the
  second the re-created countries had side -1 until the scenario's rules
  were read, so the side at Read_Scenario (loading screen text colour)
  was always 0.
- Init_Side_Art 0x00534FA0: EVA (VoxClass::Set_Side 0x007534E0) gets the
  side as is; the archives map 2 to 1 (Yuri uses SIDEC02MD.MIX,
  SIDEC02.MIX, SIDENC02.MIX); SIDEC%02dMD.MIX (0x00884E70) is optional
  and cached before SIDEC; UIMD.INI. There is no SIDEC01MD.MIX.
- Init_UI_Art 0x0072F350: side 2 loads UIBKGDY.PAL and RADARYURI.PAL
  (the radar's own convert 0x00B0FBF8, getter 0x0072F510), the others
  UIBKGD.PAL and SIDEBAR.PAL for the radar; then SIDEBAR.PAL,
  OBSERVER.PAL and YRII.PAL (the last two not ported). Load_UI_Shapes
  0x0072FA10: RADARY, BKGDSMY, BKGDMDY, BKGDLGY for side 2. Text colour
  0x0072F440: Yuri FF,FF,00.
- EVA: [Voices] entries have Yuri= (+0x2C) before Russian= and Allied=;
  VoxClass::Speak 0x00752760 picks 0 Allied, 1 Russian, else Yuri
  (cyur*.wav).
- Loading screen 0x00552D60: country 9 YuriCountry uses ls%syuri.shp,
  Name:YuriCountry, LoadBrief:YuriCountry; the palette comes from the
  country (0x0072B530: MPLSU/K/F/G/UK/L/I/C/R, MPYLS for Yuri, MPLSOBS
  for the observer). The YR loading screen also draws a map preview and
  reads an INI (not ported). Yuri's flag yrii.pcx is preloaded after
  obsi.pcx (0x0061F324).
- Cameos: Init_Bulk_Data 0x00531680 caches CONQMD, CONQUER, CAMEOMD (in
  LANGMD.MIX) and CAMEO. The port cached only CONQUER and CAMEO, so YR's
  new cameos (Guardian GI GDGIICON in ALL01's infantry tab, and every
  other YR-only cameo) showed "MISSING CAMEO" (dd6c333).
- Skirmish 0x102 (gamemd.exe): new columns Start (0x6A3..0x6A8, 0x6AA,
  0x6AB; GDlgSupp 0x004E4E60..0x004E5900) and Team (0x76D..0x774;
  0x004E5940..0x004E6030). Start lists "???" (GUI:RandomAsSymbols, data
  -2) and the map's free or owned positions 1..8; Team lists "---"
  (GUI:NoneAsSymbols) when the mode's vtable +0x28 < 0, then A..D. The
  mode's constructor 0x005D5B60 reads [MultiplayerDialogSettings]
  AlliesAllowed (+0x3C) and MustAlly (+0x3F) of its rules INI: +0x28 is
  MustAlly ? 0 : -2, +0x2C (a computer row's team) AlliesAllowed ? 3
  (D) : -2. Empty rows hide both columns. YR's skirmish modes: Schlacht
  (MPBattleMD), Jeder gegen jeden (MPFreeForAllMD), Team-Bündnis
  (MPTeamMD, MustAlly).
- Combo text (0x005F54FF, game.exe and gamemd.exe): drawn into the whole
  field from x+2, the arrow not left out; the port's narrower rect broke
  "???" into two lines.
- HouseClass constructor (gamemd.exe 0x004F6455..): the house's side
  (+0x1E8) keeps 0, 1 and 2 (game.exe only 0 and 1); a Yuri house had -1.
- Short game (gamemd.exe HouseClass::AI 0x004F8440): the defeat check
  counts BaseUnit[0..2] (the PCV too); with two a Yuri player lost at
  frame 1.
## Phase 9 m9.5: the English Steam install (2026-12-08)

The owner's English data: the Steam install "Command & Conquer Red Alert
II" in a second Steam library (path in `local.env` only; not the Mental
Omega folder of m9.1). Compared with the German repack:

- **Same archives.** RA2.MIX, RA2MD.MIX, MULTI*.MIX, THEME*.MIX, MAPS*.MIX,
  EXPANDMD01.MIX and the .mmx/.yro map packs: 94 files byte-identical.
  Different only: LANGUAGE.MIX, LANGMD.MIX and the movie archives
  (English texts, speech and videos). Missing: ECACHE44.MIX and saves.
  Names are partly upper case (MULTI.MIX, MOVIES01.MIX, MAPS01.MIX,
  RA2.INI); RA2.INI is the factory one (intro on, no mode).
- **Same executables.** game.exe and gamemd.exe are the builds the port
  reconstructs (link time 0x3B1EBBED / 0x3BDF544E, versions 1.006 / 1.001,
  FileVersion 1.08 / 1.11). Steam's copies are patched: 81 bytes in
  game.exe, 29 in gamemd.exe: the CD checks, and the call to 0x491A10
  that game.exe 0x0053F840 / gamemd.exe 0x0055CFD0 makes every 1024 frames
  is skipped; plus a "TUC" marker. Resources English, extra 32-bit icons.
  None of this matters for the port (it has no CD check).
- **Result: the port runs the Steam data unmodified.** Needed on our side
  only: install items are found regardless of case (CMake bundle step,
  `tools/host_run.sh`, `tools/os9-emu.sh`, `tools/autotest_ini.py`), the
  autotest ini sets a full baseline (`BASELINE`: intro off, 640x480,
  options, skirmish slots) instead of relying on the repack's RA2.INI,
  the icon tool takes the deepest icon of at most 8 bits, and the
  make_icon step is VERBATIM (the path contains "&").
- **Dates.** GetDateFormatA/GetTimeFormatA follow the build language:
  German "08.12.2026 10:56:09", otherwise en-US "12/8/2026 10:56:09 AM"
  as the reference under Wine shows.
- **Tests.** Host, 86 scripts of phases 2-7, German vs English: the same
  results (71 pass, 7 expected exits; the same 5 failures and 3 timeouts
  in both, test preconditions and a loaded machine), except
  phase7-menuload, which needs a save the Steam install lacks. QEMU 9.2.2:
  phase3-menu, phase3-skirmish, phase5-build pass. PowerBook G3: phase3-menu (39 s) and
  phase5-build (74 s) pass, English texts throughout.
- **German Steam version:** not yet tested (no data); it is the easiest
  legal way to get the data (docs/todo.md).

## Phase 9: shared data on the Mac through Finder aliases (2026-12-08)

The YR and English folders on the PowerBook (macdbg projects `ra2-yuri`,
`ra2-en`) do not copy the 780 MB of archives again: `tools/upload_bundle.py
--share MACDIR` makes a Finder alias for every .mix/.mmx/.yro that exists
with the same name and size in the German folder. The port's file open
(Platform/win32_file.c) resolves an alias when the opened file's data fork
is empty (ResolveAliasFile on the FSSpec), so a plain file costs nothing
extra.

## Phase 9: Yuri's Revenge's defeat check (m9.3, 2026-12-08)

gamemd.exe's HouseClass::AI (0x004F8440, the check at 0x004F8EBD) differs
from game.exe's: in a short game a house is beaten without buildings and
without any of BaseUnit[0..2] (AMCV, SMCV and Yuri's PCV); in a long game
it counts buildings, units, infantry, aircraft and the house's
BuildRefinery[2] (YAREFN, Rules +0x8E4). With game.exe's check (BaseUnit[0..1]) a Yuri
player was beaten in frame 1. `retro68/RA2/HouseWin.cpp` under RA2_YURI.

## Phase 9 m9.3: YR super weapons (2026-12-08)

Port: retro68/RA2/Super.cpp (block "m9.3", RA2_YURI), SuperWeaponType.cpp,
hooks in Infantry.cpp (InfDeath 9), Logic.cpp, HouseAI.cpp, Init.cpp.
Test: tests/autotest/phase9-yr-super.txt.

- Kinds (gamemd.exe 0x008425C0, 12 names): 0 MultiMissile .. 6
  AmerParaDrop as in RA2, then 7 PsychicDominator, 8 SpyPlane, 9
  GeneticConverter, 10 ForceShield, 11 PsychicReveal. Givers in
  rulesmd.ini: YAPPET (dominator), YAGNTC (mutator), **NAPSIS** (the
  psychic radar gives PsychicRevealSpecial, not YAPSYT), NARADR (spy
  plane), GATECH/YATECH (force shield).
- SuperWeaponTypeClass::Read_INI (0x006CEA20) adds FlashSidebarTabFrames,
  AIDefendAgainst, SpecialSound, StartSound (an unknown name keeps the old
  value), Range, LineMultiplier.
- SuperClass::AI (0x006CBCA0): SpecialSound countdown (+0x7C, set by the
  force shield to ForceShieldDuration - ForceShieldPlayFadeSoundTime; at 0
  the type's SpecialSound plays at the stored coordinate); YR's ready EVA
  lines (EVA_PsychicDominatorReady, EVA_SpyPlaneReady,
  EVA_GeneticMutatorReady, EVA_ForceShieldReady, EVA_PsychicRevealReady).
- Place (0x006CB920) refuses a dominator while one runs
  (Msg:DominatorActive; the message is not shown in the port).
- Launch (0x006CC390, jump table 0x006CDE44):
  - 7 dominator: PsyDom start (0x0053AE50), EVA_PsychicDominatorActivated,
    [AudioVisual] PsychicDominatorActivateSound. The sequence (Ion.cpp
    statics 0x00A9FAC0 state, 0x00A9FA48 cell, 0x00A9FAC8 house,
    0x00A9FAC4 anim; update 0x0053AF40): state 1->2; 2 fires when
    DominatorFireAtPercentage*0.01 <= stage/frames of DominatorFirstAnim
    (PDFXCLD, 60 frames: fires at stage 12); 3->4 when < 11 frames remain;
    4->5 when < 2; 5 waits for the scenario lighting to return. Fire
    (0x0053B080): DominatorSecondAnim, DamageArea(DominatorDamage,
    DominatorWarhead) with the *lightning storm's* house (0x00A9FACC, an
    original quirk; the port's Explosion_Damage takes no house), then every
    techno within Ring_Offsets(min(DominatorCaptureRange, 10)) that passes
    0x0053C450 (not a building, not ImmuneToPsionics, not iron-curtained,
    not BalloonHover, not in the air) is freed from its mind controller,
    changes owner, gets +0x2C4 (controlled for good) and the
    PermaControlledAnimationType ring; a computer owner sends them hunting.
  - 8 spy plane: 0x0065EAB0 (plane, flight, missions); not ported, logged.
  - 9 mutator: [General] IonBlast anim at the cell (+5 z),
    EVA_GeneticMutatorActivated, GeneticMutatorActivateSound. With
    MutateExplosion=yes (rulesmd) DamageArea(10000, MutateExplosionWarhead)
    for the owner; else every infantry in the 3x3 takes its Strength with
    MutateWarhead. The warhead's InfDeath=9 (InfantryClass::ReceiveDamage
    0x00517FA0 case 9): no building in the cell and Foot can walk the land
    (or on a bridge) -> the InfantryMutate anim for the killer's house
    (else the damage's house); otherwise Die2. The anim's MakeInfantry=0
    (AnimClass::AI 0x00423AC0) makes AnimToInfantry[0] (BRUTE) for the
    anim's house at the end (Civilian when gone or defeated), facing 0x60,
    hunting for a computer house.
  - 10 force shield: ForceShieldInvokeAnim, SpecialSound timer, StartSound,
    owner power blackout ForceShieldBlackoutDuration (0x0050BC90); the
    owner's and allies' buildings within ForceShieldRadius cells (3D) get
    the iron curtain effect for ForceShieldDuration.
  - 11 reveal: 0x005678E0 twice with min(PsychicRevealRadius, 10)
    (rulesmd 15 -> 10), then PsychicRevealSound.
- AI use (HouseClass 0x005098F0, called from the expert AI when
  SessionType != 0 or [IQ] SuperWeapons <= IQ; game.exe's equivalent
  0x004F3910 is still not ported for RA2): for every ready super: nuke
  and storm 0x0050CBF0 (AIIonCannon*Value scores of the enemy's building
  kinds), storm not while one is pending (0x00509E00); paradrops, spy
  plane and reveal the enemy base centre (0x00509CD0); dominator the foot
  with the most capturable non-allied technos within 3 cells (0x0050A150),
  not while one runs; mutator the infantry with the most non-allied
  infantry in its 3x3 (0x00509F60); force shield the cell the alert set.
- Alert (0x004FAF00, called for every house last to first after
  Place_Special 0x004FAE50): a computer, non-passive house with a base
  centre within AISuperDefenseDistance of a super with AIDefendAgainst
  wants a force shield (AISuperDefenseProbability of its difficulty
  against Random(0,99)) at its first construction yard (else the base
  centre) for AISuperDefenseFrames.
- CONQMD.MIX and CAMEOMD.MIX: gamemd's Init_Bulk_Data (0x00531680)
  caches CONQMD, CONQUER, CAMEOMD, CAMEO (0x005B43F0 each, fails without
  them). The port cached only the RA2 two, so every shape YR adds that is
  fetched by MixFileClass::Retrieve (PDFXCLD.SHP among them) was missing
  (no image, End 0). Fixed in Init.cpp (RA2_YURI); costs memory on the
  G3 (measure in the Phase 8 set-up).
- The port's HouseClass keeps only sides 0 and 1 (game.exe 0x004E18C0),
  so a YuriCountry house has Side -1; the super test harness falls back to
  the house type's side. YR's constructor not checked (open, todo.md).

Not ported / deviations (m9.3): dominator lighting and the 0x0053CB10
object; radar events of the launches; +0x2C4 as a field (the ring anim
marks it); MindControlRingOffset (0); PreferredTargetCell/Type (trigger
action 0x23); the hard AI's second look and the cloak branch of
0x005098F0; the Plug/Temple/HoverPad values in 0x0050CBF0; the free
infantry spot check 0x00481180 of InfDeath 9; building-upgrade grants;
the spy plane; FlashSidebarTabFrames; the Msg:DominatorActive text.
YR's save layout of SuperClass differs (Type at +0x28); saves: m9.4.
## Phase 9 m9.3: YR combat (2026-12-08)

The unit and building logic gamemd.exe adds (port: `RA2/TechnoYR.cpp`,
`RA2/CaptureManager.cpp` under `RA2_YURI`; offsets are gamemd.exe's).

- Gattling (YTNK, YAGGUN; `IsGattling=`): TechnoType +0xCD5 IsGattling,
  +0xCD8 WeaponStages, +0xCDC Stage1..6, +0xCF4 EliteStage1..6, +0xD0C
  RateUp, +0xD10 RateDown (Stage%d/EliteStage%d are read only when
  IsGattling and WeaponStages > 1). TechnoClass +0x140 stage, +0x144 spin
  value, +0x120 last fire frame. Stage n fires weapons 2n (ground) and
  2n+1 (when the secondary's projectile is AA and the target is in the
  air; Select_Weapon 0x006F3330). Rate up 0x0070DE70: value += RateUp x
  count while below the last stage's limit; the stage moves up once when
  the value before the growth reached the stage's limit; the stage's
  ground weapon's Report= loops on the techno's controller +0x4A4 (the
  per-shot Report is skipped). Rate down 0x0070E000: the loop ends,
  value -= RateDown x count (0 when RateDown is 0), one stage down when
  below the previous limit. Callers: UnitClass::Firing_AI 0x00736DF0 (up
  on OK/REARM/FACING/ROTATING, else down; down without a target), the
  building's Mission_Attack (jump table 0x0044B728: up on OK/FACING/
  REARM, nothing on ROTATING/MOVING, down otherwise, count = frames since
  the mission ran), Mission_Guard down, BuildingClass::AI 0x0043FEE3
  decays a building out of Attack once GuardAreaTargetingDelay+5 frames
  passed since its last shot. With RateUp=1 a tank reaches stage 1 after
  200 frames of fighting, stage 2 after 400; RateDown=50 drops a stage
  within a few frames.
- Mind control (CaptureManagerClass, 0x50 bytes): a node vector (+0x24;
  node = victim, original house, link timer of MindControlAttackLineFrames=),
  MaxControlNodes (+0x3C) = the mind control weapon's Damage= (Yuri 1,
  Mastermind 3, Yuri Prime 1), InfiniteMindControl= (+0x40). CanCapture
  0x00471C90 also refuses a victim of another controller (0x007105E0),
  a unit in a tank bunker and a building being built or sold; a one-node
  controller frees its old victim first. Capture 0x00471D40 puts
  ControlledAnimationType= (MINDANIM, endless) over the victim: centre +
  MindControlRingOffset= (0x8C) or, for a building, Height= levels with
  ZAdjust -0x400. FreeUnit 0x00471FF0 plays MindClearedSound= (type, else
  rules) and decides the fate again. Building controllers free their
  victims on death and sale too (0x00442230, 0x004549B0). Only a full,
  finite controller stops auto-targeting (0x004722A0 in 0x007087C0).
- Overload 0x00471A50 (each frame, infinite controllers): delay +0x4C
  (30 at creation, then OverloadFrames= of the bucket); bucket = first
  OverloadCount= (3,6,10,50) not below the node count, the last past
  them; OverloadDamage= (0,50,100,500) from C4Warhead=, no attacker;
  MasterMindOverloadDeathSound= once per overload streak; five
  DefaultSparkSystem= systems at +-200 x/y (sync random), +100 z; the pip
  blink +0x44 = 10; a screen shake for a visible controller (+0x330).
  The delay set to 60 gives a hit every 61 frames.
- AI capture fate 0x004723B0: for a computer house the capturer's house
  state picks [General] AICaptureLowMoney= (money < AICaptureLowMoneyMark=
  2000), AICaptureLowPower= (power fraction < 1), AICaptureWounded=
  (health < AICaptureWoundedMark= .25) or AICaptureNormal=; Scen.Random
  1..100 against the running sum gives 1 add to the capturer's team (same
  house, capturer in a team), 2 grinder (FootClass vtable +0x33C
  0x004DFA70: nearest own grinder, mission Eaten 9), 3 bio reactor
  (vtable +0x340), 4 hunt, 5 nothing; a failed fate hunts. The capturer's
  team type's MindControlDecision= (+0xC0) overrides the roll.
- Grinder (`Grinding=`, BuildingType +0x16AD): a mission-Eaten unit may
  enter the destination grinder's cell (UnitClass::Can_Enter_Cell
  0x0073F0A0); on arrival (0x00739EC0, infantry 0x00519630) the grinder's
  house gets the unit's refund (HouseClass +0x30C; TechnoClass vtable
  +0x2BC 0x0070ADA0 -> TechnoTypeClass 0x00711F60: Soylent= x cost factor,
  else cost x factor x RefundPercent= for a human house), passengers too,
  EnterGrinderSound= plays and the unit is gone. The port grinds a foot
  that stands in or next to the grinder's foundation (no path into the
  building cell).
- Cloning vats (`Cloning=`, game.exe +0x134B, gamemd +0x16AC): an infantry
  factory that is no vat makes, while it lets an infantry out, one more of
  the type for each of the house's vats (house list +0x9C/+0xFC) and the
  vat lets it out (game.exe 0x00441230, gamemd 0x004449E7). Red Alert 2
  has the same code; the port does it in both builds.
- Not done yet (gamemd addresses for later): Magnetron (Warhead
  IsLocomotor= +0x15B / Locomotor= +0x15C, Weapon IsMagBeam= +0x15C),
  Floating Disc (Weapon DrainWeapon= +0x142, DiskLaser= +0x14A, Rules
  DrainMoneyFrameDelay=30, DrainMoneyAmount=30, DrainAnimationType=DISKRAY;
  DiskLaserClass 0x004A7340), Boris (AirstrikeTeam=2, AirstrikeTeamType=
  BPLN, AirstrikeRechargeTime=100; AirstrikeClass 0x0041D6E0..0x0041DD50),
  the bio reactor fate, Guardian GI / Siege Chopper deploy, PoweredUnit,
  OpenTopped firing, Virus cloud, Psychic Sensor.

## Phase 9 m9.3: slave miner (2026-12-08)

- SlaveManagerClass (vtable 0x007F31C8, 0x64 bytes, RTTI 0x48, vector
  0x00B0B5F0): +0x24 owner, +0x28 slave type, +0x2C count, +0x30 regen,
  +0x34 reload, +0x38 vector of SlaveControl* (0x14 bytes: slave, state,
  timer; count +0x48), +0x50 update timer (10 frames), +0x5C master state,
  +0x60 the frame READY was set (0x7FFFFFFF otherwise). TechnoClass +0x2D8
  manager, +0x2DC the slave's master.
- Slave states: 0 ready (in the master), 1 scan (SlaveMinerSlaveScan=; none:
  home), 2 walk to the ore (on ore: Harvest), 3 harvest (full: archive the
  cell, home; off ore: Guard, scan), 4 home (at the dock with no NavCom:
  unload, Limbo, 5; re-route when the NavCom is more than
  ApproachTargetResetMultiplier= cells from the dock, read as an integer:
  "1.5" is 1), 5 reload (SlaveReloadRate=, full strength), 6 dead
  (SlaveRegenRate=, then a new slave).
- Master states: 0 ready (a building not selling/constructing: 5), 1 scan
  (SlaveMinerLongScan=, deploy spot by NearByLocation with the DeploysInto
  foundation), 2 drive (then deploy), 3 deploy retry (30 frames), 4
  deploying (building BState != 0: 5), 5 deployed (slaves out; no ore within
  SlaveMinerShortScan= and a deploy spot SlaveMinerScanCorrection= cells
  better: undeploy), 6 undeploying (the unit: stop the slaves, 1).
- The dock: a unit's cell; a building's cell + (width - 1, height / 2), also
  the master's cell north of it (0x006B0880; InfantryClass Can_Enter_Cell
  lets the slave in).
- Unload (0x00522D50): per tiberium, bonus = purifiers x PurifierBonus x
  amount, purifiers = the house's + AIVirtualPurifiers=[difficulty] for a
  computer house in multiplayer. Slave Mission_Harvest (0x00522E70): one
  bale per HarvestRate= frames (SLAV 150), the Shovel sequence 0x26.
- Master's death (TechnoClass Take_Damage 0x00701900): slaves to the
  killer's house, else the given house, else the house of the Civilian side,
  else C4Warhead death; slaves inside are removed; SlavesFreeSound=.
- YR AI_Unit 0x004FEA60: limit = HarvestersPerRefinery=[difficulty] x
  resource destinations (HouseClass +0x15C; AISlaveMinerNumber= when no
  refinery is ownable) against the gatherers (+0x158); a country without a
  harvester builds its first ownable refinery's UndeploysInto= while the
  gatherers are fewer than AISlaveMinerNumber=. YR Money_Urgency
  0x004FD9A0 asks the destinations, not the first two refineries.
- AI triggers (0x0041E720): Side 3 = the house's side 2 (Yuri); a trigger
  is base defense when either team is (game.exe 0x0041C990: both). Yuri's
  "Guard - Basic" triggers pair a defense team with a non-defense one, and
  with UseMinDefenseRule the AI takes only defense triggers first: without
  the YR rule Yuri never made a team.
- Port deviations: the port's infantry cannot stand in a building's cell,
  so a slave that cannot come out at the dock uses the nearest free cell and
  a slave next to the dock counts as home; the undeploy swaps building and
  unit at once (no build-down anim) at the cell the deploying unit stood
  on; the drive's target is also the archive, so the AI's Area Guard does
  not pull the miner back to the factory.
- Host, phase9-yr-ai.txt, YuriCountry vs. a passive Americans player: the
  first YAREFN undeploys at frame 1791 and deploys on ore at 2221, the AI's
  SMIN deploys at 4960, 110 slave unloads (11000 credits) by frame 30000;
  Yuri builds infantry and buildings; no attack on the player before frame
  30000. Americans (defeats the player at 10752) and Russians run as
  before.

## Phase 9 m9.4: YR campaigns (2026-12-08)

- gamemd.exe's trigger events add 0x3A power full (house), 0x3B entered or
  overflown by (global, object event, not kept), 0x3C techno type exists and
  0x3D techno type does not exist (logic). Their parameter type 2 has a
  fourth token, the techno type name (TEventClass +0x38, 0x18 characters;
  the event grows to 0x58 bytes). 0x3C/0x3D look the name up in the techno
  types (last to first) and count the objects of that type of every house;
  0x3C with Value <= 0 is true for any object, otherwise for at least Value;
  0x3D is true for none (0x0071E980..0x0071EA4F). Low power 0x1E is
  `Power_Fraction() < 1.0` in both exes (constant 0x0079A708), power full
  0x3A is `>= 1.0`; the port had low power as a stub.
- TActionClass in gamemd.exe: the text field is longer, Value moves to
  +0x90; the actions 0x76..0x91 are new (0x77..0x7A destroy all / the
  buildings / the land / the naval units of a house, Value 0x2325 meaning
  the trigger's house; 0x7D create at a waypoint; 0x7F screen effect; 0x81
  a super weapon's charge in percent; 0x82 rebuild the base nodes now; 0x83
  set +0xF0 of the technos of type Text; 0x89/0x8B house fields). Not
  ported yet; ALL01 and SOV01 run without them.
- Waypoints: gamemd.exe has 702 (0x2BE; Is_Waypoint_Valid 0x0068BD80, Read
  0x0068BDC0, Set 0x0068BF50) against 101. YR maps use names beyond CW
  (DX, ST, ...): with 101 the reinforcements of ALL01 and SOV01 were placed
  at 0,0 ("not placed"). The port's saves write the first 101
  (WAYPOINT_SAVE_COUNT); a YR save has room for 702 (PersistYR.cpp).
- Register_Event (game.exe 0x006ED740, 0x006ED7D5): a met event is kept in
  the trigger's occurred bits only when it is an object event (0x006E6CF0)
  and not one of 1/6/0x2C (0x006E6D50). The port kept every kind, so a
  repeating tag whose "local cleared" event had been met once fired every
  frame (YR ALL01's power plant checks: 13796 fires). Both builds; the RA2
  phase 5/7 win scripts give the same results.
- Team script action 42 (Change Facing, game.exe 0x006BC070 / gamemd.exe
  0x006EDCA0): standing members turn to Argument << 13; the line ends when
  no member moves. Action 50 (Flash, 0x006B7AD0 case 0x32): the members'
  flash count +0xD8 = Argument on the first pass, the line done (the flash
  is not drawn by the port yet). SOV01's Boris team ("Boris Intro" 3,61 /
  50,200 / 39,23) waited on 50 forever and the briefing chain stopped.
- ALL01umd on the host (tests/autotest/phase9-yr-all01-win.txt): the
  engineers capture the two power plants, power 800/736, Power_Online at
  frame 3693, the dominator YAPPPT is built on Alcatraz (46,69), which no
  land unit reaches; the script blows it up (`destroy`, a test shortcut),
  Check_New_Dom then WeWin, Do_Win at frame 5245, the score, MapSel's next
  link ALL02umd.MAP. Not yet as in the exe: the team script actions 14,
  16, 59 (YR: attack the building at a waypoint, 0x006ECA70), the trigger
  actions 0, 16, 18, 32, 99, 111, 112 and the YR actions; a French
  dreadnought team attacked a GAPILL (the building type index of script
  action 46 in YR is to be checked); the score screen shows RA2 art.
- SOV01umd on the host: the naval part works with the scripted player
  (carriers, destroyers and the two GTGCAN destroyed by frame 4176),
  SP2.1 .. SP2.16, Boris' intro and SP2.13_Unlock (frame 6620). The
  landed units follow moves; an attack order on the pillboxes 60 cells
  away is not carried out, and moving into the city loses Boris and the
  first tanks. With the four GAPILL at the time machine destroyed
  ("Destroy_Time Defenses", event 48), "Give_Time to Russians" (action 14)
  gives CATIME01 to the player at frame 6635, "Audio_Time Machine Off"
  arms SP3.1 (full power, 0x3A), and the player must capture the Alliance
  power plants (GAPOWRA..F). The 10 engineers of "Reinforce_10
  Engineers" (Droppod=yes) fly in a PDPLANE to DK (130,101); in the port
  the plane is hit and no engineer lands. Unported: trigger actions 38
  (make enemy), 99, 101, 112.
- ALL02umd and sov02smd start from MAPSELMD.INI (RA2_START_MISSION). Idle,
  the ALL02 player is overrun (PlayerLose, all destroyed, frame 8163); team
  script actions 16, 60, 61, 62 and trigger actions 38, 74, 81, 112 are
  unported. SOV02 runs idle 120 s without loss (unported actions 38, 74,
  112).
## Phase 9 m9.3: Yuri AI against the original (2026-12-08)

- Reference: gamemd.exe under ra2ref (hidden Xvfb, null sink), skirmish on
  XMP29U2 with the same seed (tools/ra2ref-peek/yrpeek.c sets the seed word
  0x00A8ED98 that Init_Random 0x0052FC20 takes, and samples the houses,
  their objects and money rises from outside every 500 frames), easy Yuri
  AI against a passive Americans player, GameSpeed 0. Three runs, the same
  result each time:
  - The Yuri AI defeats the player at about frame 20900 (short game).
  - Money 10000 is spent by frame ~7000, the house is broke from ~6000 to
    ~12500, then rises to ~7000 by 20500.
  - At most 3 slave miners / 15 slaves: YAREFN at ~1000, a second at
    ~3000, the third by 6000; all three undeploy to SMIN at ~11000 when
    their ore field is mined out and redeploy at new ore.
  - At 20508: YACNST, 4 YAPOWR, YABRCK, 3 NATBNK, YAWEAP, NAPSIS, YATECH,
    3 YAGGUN, YAPSYT, YAGRND, NACLON, YAGNTC, YAPPET, 3 YAREFN; 32
    infantry (slaves included), ~5 vehicles. The Genetic Mutator countdown
    shows at ~18000 and fires at ~20500 (the player's GIs are gone), then a
    Yuri infantry and vehicle attack kills the MCV and the tanks.
- Port before (phase9-yr-ai.txt, YuriCountry): no defeat by frame 50000.
  Causes found:
  - gamemd.exe 0x004FE3E0 (AI_Building, game.exe 0x004E9660) takes the
    power plant by side: 0 GDIPowerPlant, 2 ThirdPowerPlant= (Rules
    +0x8A8, YAPOWR), else NodRegularPower. The port knew only two sides,
    so Yuri built NAPOWR. Ported (Rules.cpp ThirdPowerPlant, Base.cpp).
  - Walker MOVE_TEMP (game.exe 0x0071E220 at 0x0071EBDE) calls
    CellClass::ScatterContent 0x00476920 for the friends standing in the
    next cell; the port's walker only waited. Yuri's idle infantry walled
    the slaves in. Ported with DriveLocomotion.cpp's Drive_Scatter_Cell
    (RA2 and YR).
  - A slave that counts as home next to the dock (port deviation) went
    into limbo with its walker's head-to spot still set; the Set_Head_To
    after the next Unlimbo cleared the old spot instead of the new one,
    and cells kept a phantom infantry bit for good (~55 such cells by mid
    game). Limbo_Slave now clears the walker's destination after
    Mark_All_Occupation_Bits(0).
  - Ore under a building (the dock cell of a refinery deployed on ore, the
    refinery's own cells): the exe's slaves enter the dock cell, the port's
    infantry cannot stand in a building cell. Slaves walked at it for good
    and the master's search (0x0070F8F0) kept finding it, so the miners
    never moved on. Port: Can_Harvest_Cell refuses ore under a building
    for infantry, and the building search skips it (YR only).
  - Paths through the dock cells: InfantryClass Can_Enter_Cell (gamemd
    0x0051BF90) lets a slave into its master's dock cells; the port's
    path finder used them as a short cut and the walker then stood in
    front of the building (Set_Head_To finds no spot). Port: the dock cell
    is enterable only as the walk's destination.
- Port after: the Yuri AI defeats the passive player at frame 21170
  (original ~20900). Slave unloads per 5000 frames: 21/69/82/51 (80, 265,
  302, 201 bales), the miners undeploy and move to new ore from frame
  ~6900 (25 undeploys, 20 deploys by 21170; the original moved all three
  once at ~11000, the port moves more often). Not compared yet: whether
  the port's AI builds and fires the Genetic Mutator before the attack
  (the port's win came from the attack).
- Regressions (host): phase5-build, phase5-combat, phase5-super,
  phase3-skirmish pass (RA2); phase9-yr-ai with Americans (defeat at
  10752, unchanged) and Russians (defeat at 48117, before ~40700: the walker
  scatter changes the run; close to the 50000 limit), phase9-yr-super,
  phase9-yr-mind, phase9-yr-gattling pass.

## Phase 9 m9.4: YR saves (2026-12-08)

- gamemd.exe 1.001 writes the same compound file as game.exe (15 streams,
  CONTENTS in LZO blocks, "Internal Version" 0x2B898) and the same record
  format (CLSID, u32 old address, the Size_Of() image, the class's
  extras). The CLSIDs are the same in both exes; new are AirstrikeClass
  70de3921-1e26-11d5-8f95-00a024834b9c (0x60 bytes), DiskLaserClass
  5230c9a8-846a-47ec-bda2-7e95445e1d49 (0x40) and SlaveManagerClass
  335aafe4-2da6-11d5-be22-00104b62a16c (0x64). 41 classes grew (UnitClass
  0x7D0 -> 0x8E8, HouseClass 0x15F90 -> 0x160B8, ...; `tools/save_classes.py
  --yr`), locomotors Jumpjet 0x90 -> 0x98 and Rocket 0x58 -> 0x60.
- Put_All 0x0067D300 differs from game.exe's in: the scenario image
  0x3740 (0x00689310), the rules image 0x18C0 with 28 inline and 78
  helper lists and 16 x 3 bytes after them (0x006614F0), the map image
  0x556C with its counts at +0x4C/+0x6C and the theater from Scen +0x1258,
  the ion storm's 4 more ints (0x00539890), 23 inline vectors (TActions
  0x00B0E65C and TEvents 0x00B0F1A4 among them) and 21 by the helper, a
  new list after the super timers (0x008B41E4), seven manager vectors
  (CaptureManagers, DiskLasers, Parasites, Temporals, Airstrikes,
  SpawnManagers, SlaveManagers) and a 0x12C-byte session block
  (0x0069B560). re/formats/save.md "Yuri's Revenge" has the order.
- Class extras that changed: TechnoTypeClass 0x00716DC0 two more lists
  after DieSound; InfantryTypeClass's sequence block 0x5E8 bytes; HouseClass
  0x00504080 twelve counters with their u32 total first (CounterClass
  0x0049FB70), 11 building lists and one of 8-byte items; WarheadTypeClass
  three lists, WeaponTypeClass a third list; CaptureManagerClass 0x004728E0
  per node the original house then the victim (the load 0x00472720 makes
  0x14-byte nodes and starts the link timer at the current frame);
  SlaveManagerClass 0x006B1300 a vector of 0x14-byte nodes (slave, state,
  timer; the load swizzles the slave, +0x24, +0x28).
- Field moves (PersistYR.cpp): found by aligning the matched function pairs
  of re/symbols/match_gamemd_game.csv and the vtable slots of both exes
  (same instructions, other displacements off `this`, of the Scen and Map
  globals and of absolute addresses), checked against the YR class layouts
  (offsets and names only) and against YR_SKIRMISH.SAV: every pointer field
  of game.exe's saves (REF_ALL01T, REF_SAVE4823) is a pointer or zero at
  its YR place, other fields have the same kind of values. ObjectClass
  grew 0x14 bytes (two audio controllers at +0x3C, flags +0x80..+0x84),
  MissionClass 4 (an accumulated time), TechnoClass to 0x520 (gattling
  +0x138..+0x148, drains, airstrike, Berzerk, locomotor links, the
  managers +0x2D0..+0x2DC, eight particle systems, YR sound controllers;
  RA2's TarCom +0x228 is +0x2B4), FootClass to 0x6C0 (the magnetron flags,
  the bio reactor/occupy orders). The scenario adds 601 waypoints, the map
  header, 50 global variables before the local ones and the dominator
  lighting; RA2's "allied" flag (+0x2239) is the player's side index
  (+0x34B8) in YR.
- gamemd.exe's VeterancyStruct is a float (+0x150, compared as one in
  0x0074FF90); game.exe's is a double (+0x118, 0x007133A0).
- Host (RA2_YURI): YR_SKIRMISH.SAV (gamemd.exe under Proton, 60 s of
  XMP29U2) loads from the main menu ("swizzle: 10282 announced, 2245
  pointers, 0 unknown", "Get_All: 10208 objects loaded") and during a game
  and plays on (the AI's harvester, radar and spy plane as after the
  save). Its resave compared field by field with the original through the
  tables: equal except the mission timer's unused word, facing timers,
  path directions and the cell tints (the port's lighting). The port's
  own round trip (phase9-yr-persist.txt, saved at 8000, loaded at 8100,
  saved again, played to 12000) parses to the last byte and compares
  equal except the cell tints of 461 cells and Tactical's redraw flag.
- After a load the map's 3 triggers and tags of XMP29U2 exist again
  (re-read with the scenario; the save had none left). Not YR-specific;
  docs/todo.md.

## SOV05 and the walker's scatter (2026-12-08)

phase7-sov05-win passed at 694cb58 and fails since b09241d, whose only
RA2 change is the walker's MOVE_TEMP scatter (WalkLocomotion.cpp,
Drive_Scatter_Cell). The scatter path was checked against game.exe and
matches; the failure is the play's sensitivity to the random sequence.

- Walker (0x0071E220): MOVE_TEMP with the retry argument (the function's
  own parameter, [esp+0x4C]) restarts the path; within CloseEnough, at the
  same height and not in a tunnel it stops; else
  `ScatterContent(&zero, 1, 1, alt)` on the next cell (pushes at
  0x0071EBDE: alt, 1, 1, 0x00AF9060), alt when the cell is a bridge cell
  (0x100) and the levels differ by more than 2.
- CellClass::ScatterContent (0x00476920): every object of the cell (the
  bridge deck with alt) gets vtable +0x15C (coord, forced, nokidding). The
  per-object gate (a techno of the cell that is the player's, PlayerScatter=,
  HasAbility(SCATTER), the house's IQ against [IQ] Scatter) is skipped when
  nokidding is set, so the walker scatters every occupant.
- InfantryClass::Scatter (0x00504120): Ghidra's parameter names are off
  by one; from the stack offsets bl = forced ([esp+0x50] after two pushes)
  and the player-team test at 0x00504235 reads nokidding ([esp+0x5C]), as
  the port has it. A moving infantry turns forced off; then a non-Fraidycat
  with a target (+0x228) refuses. A standing, firing conscript is
  scattered (forced overrides TarCom), in game.exe as well. With a zero
  coordinate: direction from the sub-cell spot (the facing at the centre),
  Scen.Random(0, 4) at +0x218, MapClass::NearByLocation(own cell, speed,
  -1, 0, OnBridge, 1, 1, 0, 1, 0, 1, (0,0), 0), Assign_Destination(cell, 1)
  and the locomotor's Process (+0x40); no mission change. Only the
  neighbour fallback (no NearByLocation cell) queues MISSION_MOVE. All as
  the port.
- In the failing run the walker scattered 9 times (frames 4733..4925,
  conscripts blocked by three standing conscripts at 56,46 / 55,45 /
  54,45); the scattered units kept their missions and targets. Experiments
  (host, seed 0x01D1B1A1): without the scatter the play passes (Do_Win
  12560); without the scatter but with the scatter's Scen.Random calls
  only (no movement) it fails as well ("Win Timer" not fired, the IFV and
  pillboxes at 75,46 and one straggler left). So the 9 random draws alone
  turn the battle: at 43,32 the conscripts either kill the tower
  pillboxes in passing (passing run) or die to them.
- Moving the second Ivan's bomb on the pillbox 41,36 before the 43,32
  fight does not make the play robust (fails with and without the
  scatter). TACTION_ALL_TO_HUNT ("Final Rush", 0x006AED1F: House of
  country Value, IHouse +0x38 = 0x004EC420: every foot of the house that
  is down and not in limbo leaves its team and queues Hunt; a garrisoned
  building lets its occupants out; house +0x190 = 1; gamemd.exe 0x00501400
  has an extra branch for techno +0x2C4 with type +0x232) was tried: the
  port's AI_All_To_Hunt differs (Assign_Mission, no team release), and with
  the faithful version the sweep ended with 16 country-14 objects alive.
  Not kept; docs/todo.md.
