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
  palettes and color schemes, Init_Expansion_Mixfiles 0x00515AF0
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
  0x005EAC10, shell art 0x006F1B60 and color schemes 0x00406AD0): GLS.PAL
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
