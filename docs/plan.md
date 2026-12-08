# Plan

## Goal

"Command & Conquer: Alarmstufe Rot 2" (Westwood Studios 2000; English
"Red Alert 2"), final patch 1.006 (`game.exe`, FileVersion 1.08, linked
2001-06-06), as a native PowerPC application for Mac OS 8.6–9.2.2 that
looks and plays exactly like the Windows game. **German first, English
second.** The add-on "Yuri's Rache" (`gamemd.exe` 1.001, FileVersion 1.11)
follows as a second build of the same sources (Phase 9). Reference: the
installed German game running under Proton with the `ra2ref` skill
(Phase 0).

Hardware: docs/requirements.md. Planned minimum **PowerPC G3 300 MHz,
128 MB RAM, 640x480 at thousands of colors, Mac OS 8.6**, confirmed by
measurement in Phase 8 (done 2026-12-07, docs/requirements.md). Acceptance machine: PowerBook G3 Lombard (333 MHz,
384 MB, Mac OS 9.2.2). Emulators (QEMU 9.2.2, DingusPPC 8.6) only for smoke
tests and the 8.6 check before releases.

## Can the Siedler 4 / Mana approach be reused?

Siedler 4 PPC and Mana PPC have no sources and reconstruct the game from
its binaries ("Variante D") on a Mac reimplementation of the Windows APIs
the binaries import. Red Alert 2 is in the same situation, with three
differences that make it both larger and better documented:

1. **One monolithic exe.** All game, engine and library code (MSVC 6 CRT
   included, statically linked) is in `game.exe`: `.text` 3.77 MB, about
   three times Siedler 4's `S4_Main.exe`. Ghidra finds 12,597 functions
   (3.0 MB, 80 % of `.text`) after creating the targets of all 1,196
   vtables (docs/findings.md).
2. **Rich RTTI and file names.** 1,229 MSVC RTTI type descriptors name
   nearly every class (`TechnoClass`, `HouseClass`, `DisplayClass`,
   `MixFileClass`, `WalkLocomotionClass`, the blitter templates, ...) and
   73 assert strings give source files (`D:\Ra2\Techno.CPP`, ...). The
   names follow Westwood's C&C code base (classes and file names match
   the released Red Alert 1 / Tiberian Dawn sources).
3. **Public knowledge of the engine.** Red Alert 2 is the Tiberian Sun
   engine; the class hierarchy and many file formats are known from:
   - EA's GPL-3 release of the Red Alert 1 / Tiberian Dawn source
     (`CnC_Remastered_Collection`, 2020): the ancestor of most base
     classes (`AbstractClass` → `ObjectClass` → `TechnoClass`, `INIClass`,
     `MixFileClass`, `CCFileClass`, Straw/Pipe streams, LCW, `Random`).
   - The Yuri's Revenge modding SDK headers (YRpp, used by Ares/Phobos):
     class layouts and function addresses for `gamemd.exe` 1.001, which
     Ghidra can map to `game.exe` by function matching.
   - Tiberian Sun reverse engineering (Vinifera/TS++), OpenRA and
     XCC/ModEnc for MIX, SHP(TS), VXL/HVA, TMP, PAL, CSF, AUD, MAP.
   The port is GPL-3 (owner's decision 2026-11-27, docs/licenses.md), so
   code from EA's release, Vinifera and OpenRA can be adapted where the
   original binary does the same; the binary stays the reference for
   behavior. YRpp (no license) gives facts only.

| Part | Reusable? |
|---|---|
| Platform layer (Win32 subset, DirectDraw, WinMM timers, INI/registry, files, messages) | **Yes**, from Siedler 4 PPC's `Platform/` (itself from Mana/JA2): software DirectDraw with flip chain, input with Windows VK codes, Sound Manager channels, MSVC `rand()`, autotest runner, profiler, host build. |
| DirectSound (`DirectSoundCreate`, primary + secondary buffers, the game mixes in its own `Audio`/`ThreadClass`) | **New** on Sound Manager double buffers, from Mana's sound layer. |
| Bink (`binkw32.dll`, 13 functions) | **From Siedler 4 PPC** (Bink decoder ported from FFmpeg, LGPL). |
| Win32 dialogs (97 `DIALOG` resources: the front end, `GameDlg`, `NetDlg`, `LoadDlg`, owner-drawn controls in `ownrdraw.cpp`) | **New**: a dialog manager subset (`CreateDialogIndirectParamA`, `DialogBoxParamA`, `SendDlgItemMessageA`, list/combo/edit/slider controls with owner draw, `WM_DRAWITEM`) drawn into the game's DirectDraw surface. |
| COM/OLE (`CoCreateInstance` for the locomotors, `CoRegisterClassObject`, `IPersistStream`, `StgCreateDocfile/StgOpenStorage`, `OleSaveToStream/OleLoadFromStream`) | **New**: a minimal in-process COM (static class factory table, `IUnknown` refcounting) and a compound file (structured storage) reader/writer for save games. |
| Winsock/IPX/serial/WOL | Not in the first release; `NullMgr`-style stubs. UDP over Open Transport in Phase 10. |
| Game code (`game.exe`, ~12.6k functions minus the CRT) | **No source.** Reconstructed from the binary. |

### Options for the game code

1. **Decompilation into reconstructed C++ (recommended, "Variante D", as
   Siedler 4 PPC).** Ghidra turns each function into hand-written C++ that
   follows the original control flow, one file per original source file
   (`Techno.cpp`, `House.cpp`, `Display.cpp`, ...; names from asserts,
   RTTI and the Westwood code base). Native speed, byte order handled at
   load sites, maintainable. Cost: the largest part of the project.
2. **Static recompilation x86 → C.** Fast to a running whole program, but
   lifted code is 2–5x slower than native, and the game's software
   blitters and voxel renderer are already the bottleneck on a G3.
   **Not the port path**; used only as a test oracle (Unicorn harness).

Decision: **Variante D**, with the x86 oracle for function-level
differential tests. Gate at the end of Phase 3: if the reconstruction rate
would put the full game beyond plan, re-evaluate a hybrid for leaf code.

### Red Alert 2 or Yuri's Revenge first?

`gamemd.exe` is a later branch of the same source (`D:\ra2mdpost\` vs.
`D:\Ra2\`, same 73 file names, 1,309 vs. 1,229 RTTI classes). The port
reconstructs **`game.exe` (Red Alert 2) first**, because it is what the
owner asked for and it is smaller; YRpp's knowledge of `gamemd.exe` is
transferred by matching functions between the two Ghidra programs. Yuri's
Revenge then becomes `#if RA2_YURI` differences in the same files
(Phase 9), as Westwood did.

## Architecture

```
retro68/
  RA2/               reconstructed game.exe, one file per original file:
    Game/              Techno, Foot, Unit, Infantry, Aircraft, Building,
                       House, Team, Trigger/TAction/TEvent, Scenario,
                       Super, Bullet, Anim, Locomotion/*, AI (Brain/Bases)
    Display/           Display, Tactical, Radar, Sidebar, Power, Mouse
                       (wwmous), ToolTip, Score, CampScor
    Shell/             front end: GameDlg, GDlgSupp, GOptions, MainOpt,
                       LoadDlg, MapSel, Skirmish, MSChoice, ownrdraw,
                       Startup, Init, MainLoop
    Net/               Session, Event, Queue (lockstep), NullMgr; IPX/UDP
                       and WOL stubs until Phase 10
  WWLib/             Westwood library inside game.exe: MixFileClass,
                       CCFileClass, INIClass/CCINIClass, Straw/Pipe (LCW,
                       LZO, PK, Blowfish), DSurface/BSurface, blitters,
                       ShapeFile (SHP), voxel renderer, palettes/ConvertClass,
                       fonts (BitFont/MSFont), Random, timers
  Platform/          Windows API layer for Mac OS 9 (from Siedler 4 PPC):
    win32_*.c          files, find, INI, registry, mutex, threads (the
                       game's audio/file threads), messages, timers
    dialogs.c          Win32 dialog templates and controls (owner draw)
    com.c, storage.c   minimal COM, structured storage for save games
    ddraw.c            software DirectDraw (16-bit, RGB565 → 555)
    dsound.c           DirectSound buffers on the Sound Manager
    gdi_text.c         the GDI text output the dialogs use
    bink.c             BinkOpen/DoFrame/CopyToBuffer on the ported decoder
    sdl.c              the only file using SDL
  third_party/       sdl2macos9 (submodule), bink decoder
re/
  symbols/           functions.csv, classes.csv, imports.txt, types.h
  formats/           data format notes
  scripts/           Ghidra scripts
  ghidra/            Ghidra project (git-ignored)
tools/               ra2ref.sh, ghidra_headless.sh, os9-emu.sh, machw.py, ...
```

Rules (details in AGENTS.md):

- Game code calls the same Windows/DirectX/Bink APIs it called on Windows;
  the platform layer provides them. No game logic in `Platform/`.
- Every little-endian on-disk format (MIX, SHP, VXL, HVA, TMP, PAL, CSF,
  AUD, save games) is read field by field with explicit byte swapping;
  save games stay compatible with Windows saves.
- Exact reproduction of the lockstep simulation: Westwood's `Random`
  classes, integer/fixed-point math, and x87 float evaluation order where
  results feed back into game state (the original's sync/CRC checks in
  `Event`/`Queue` are the reference).
- `game_files/` and everything extracted from it never enter the
  repository (`.gitignore` + `tools/hooks/pre-commit`).

## Data on the Mac

The install tree is used as is: the MIX archives with their Westwood
encryption (header flags `0x00030000` = encrypted index + checksum on
`ra2.mix`, `language.mix`, `movies*.mix`; the key is RSA-style, the index
Blowfish) are read by the reconstructed `MixFileClass`, not converted.
No CD and no disc check: `CD.CPP`'s drive search is answered by the
platform layer with the install folder. Size and "small install": see
docs/requirements.md.

Expected contents (from the public format knowledge; confirmed by the
port's MIX reader in Phase 1):

- `ra2.mix` (282 MB): `local.mix`, `cache.mix`, `conquer.mix`, theaters
  (`isotemp.mix`, `isosnow.mix`, `isourb.mix`, ...), `audio.bag/.idx`.
- `language.mix`: German texts (`ra2.csf`), speech, the German shell art.
- `theme.mix`: music (IMA ADPCM WAV); `movies01/02.mix`: Bink videos.
- `multi.mix`, `maps01/02.mix`, `*.mmx`: maps (INI text with packed
  sections, `IsoMapPack5`, `OverlayPack`; LZO/LCW + Base64).
- `ra2.ini`: options (resolution, volumes, skirmish slots).
- `*.sav`: save games (OLE compound files with persisted COM objects).

Names longer than 31 characters (HFS limit): only the install folder
itself and a manual PDF (`tools/hfs_name.py`, 2026-11-27); the Mac bundle
names its data folder itself.

## Display modes

The game renders 16 bpp into DirectDraw surfaces (`DSurface`) at 640x480,
800x600 or higher (`ScreenWidth`/`ScreenHeight` in `ra2.ini`). As in
Siedler 4: the game keeps its modes internally; only the present step of
`Platform/ddraw.c` converts RGB565 → RGB555 and centers or scales the
frame when the Mac screen has another size. The Display Manager switches
to the game's mode where the monitor offers it. Comparison with Windows
uses the unscaled back buffer.

## Phases

Status: **Phase 0 done 2026-11-27, Phase 1 and Phase 2 done 2026-11-28,
Phase 3 and Phase 4 done 2026-11-29** (m3.1-m3.6, m4: all phase4
scripts pass on the PowerBook, MP06T2 99.3 % against ra2ref; gate and its
re-check below; open details in docs/todo.md "Final polish" and "Phase
4"). Phase 5 first pass (m5.1–m5.9 and a frame-rate pass) done
2026-11-30, milestone m5; the frame-exact CRC moved to the final phase D
(2026-12-01). **Phase 5 done 2026-12-02** (m5.10: playable; the skirmish AI
beats a passive player on all five fixed seeds, ALL01/SOV01 play to the
next mission on the PowerBook; open details in docs/todo.md "Phase 5"). **Phase 6 done 2026-12-02** (m6.1–m6.5: mission movies, EVA,
battle sounds, in-game music; the intro and the ALL01 briefing in sync
on the PowerBook, a busy battle at 35.2 fps with music, EVA and effects;
the radar's events and transmission movies wait for the mini map, open
details in docs/todo.md "Phase 6"). **Phase 8 done 2026-12-07**
(render_dirty: the partial redraw; a busy battle at 800x600 on the
PowerBook 17.4 ms busy per frame, 49 fps; final requirements in
docs/requirements.md: G3 300 MHz for 640x480 and 800x600, 128 MB, 96-120
MB partition; Mac OS 8.6 checked in DingusPPC; follow-ups such as
hardware-assisted scrolling in docs/todo.md "Phase 8").

Milestones `mN.x` (screenshots in `docs/milestones/`, a release per
milestone) as in Siedler 4 PPC.

| Phase | Content | Exit criterion |
|---|---|---|
| 0 | **Foundations.** Repo, skills, MCPs. Ghidra project for `game.exe` and `gamemd.exe` with the functions of all vtables (done 2026-11-27); CRT identified (FLIRT/Function ID for MSVC 6) and dropped from the work list; module map from asserts, RTTI and code order; `re/symbols/functions.csv` seeded. REA cross-check. Proton reference `ra2ref` (German menu, skirmish, sound into a null sink, reference shots). x86 oracle. Formats inventory (`re/formats/`). License: GPL-3 (decided 2026-11-27). | ra2ref reaches the German main menu and a running skirmish; module map covers all non-CRT functions; oracle runs one function |
| 1 | **Platform layer + host build.** Siedler 4's Platform/ adapted to game.exe's import surface (docs/findings.md): files, registry, threads/critical sections, timers, messages, software DirectDraw, DirectSound on the Sound Manager, minimal COM. Reconstruct `WinMain`, `Startup`, `Init` up to the first frame; `MixFileClass` + `CCFileClass` + `INIClass`. 32-bit Linux host build. | The game opens ra2.mix and language.mix, reads rules.ini, shows a test frame on the PowerBook and host |
| 2 | **Rendering core.** Palettes/`ConvertClass`, SHP shapes, the blitter templates (`BlitTrans*`, `RLEBlit*`, Z buffer variants), fonts, CSF strings, mouse cursor, Bink in the front end. | Title screen and main menu background identical to ra2ref |
| 3 | **Front end.** Dialog manager and owner-drawn controls, all menus (single player, campaigns, skirmish setup, options, load/save, credits), sound effects and music in the menus. Reconstruction-rate gate. | Every front-end screen identical to ra2ref; navigation scripted in `tests/autotest/` |
| 4 | **Map and display.** Map loading (INI, IsoMapPack5, overlay), theaters and isometric tiles (TMP), lighting, `Tactical`, `Radar`, `Sidebar`, objects and voxels (VXL/HVA renderer), scrolling. | A skirmish map shows identical to ra2ref, scrolling works |
| 5 | **Simulation.** Techno/Foot/Unit/Infantry/Aircraft/Building, locomotors, pathfinding, weapons/warheads, superweapons, AI (skirmish), triggers/teams/scripts, victory. Faithful to the exe's logic and its random draws; frame-exact identity is the final phase (D). | Playable (owner's decision 2026-12-01): a whole skirmish against an AI that works well and correctly (builds, harvests, attacks, defends, rebuilds, ends the game), and the first Allied and Soviet missions from start to victory, behaviour checked against ra2ref |
| 6 | **Video + audio complete.** Briefings, cut scenes, EVA speech, music playlist (`theme.ini`), voices. Measure on the PowerBook. | Intro and a briefing play in sync on the PowerBook; music + effects in a busy battle within budget |
| 7 | **Save games and full content.** Structured-storage save/load compatible with Windows saves, both campaigns, all skirmish maps and modes. | A Windows save loads on the Mac and continues identically; each campaign completed once |
| 8 | **Performance** for the target (dirty rectangles, blitters, voxel cache, audio mixing). Decide the minimum Mac (docs/requirements.md). DingusPPC 8.6 check. | Busy time per frame within budget on the PowerBook at 800x600 (ra2-profile) |
| 9 | **Yuri's Revenge, then English** (order changed 2026-12-07, "Phase 9 plan" below). English data (an English install's `language.mix`); `gamemd.exe` differences as `RA2_YURI` build (new units, Yuri side, `ra2md.mix`/`langmd.mix`/`expandmd01.mix`, campaigns). | English build and the Yuri's Revenge build pass the same autotests |
| D | **Final phase: determinism** (after 9; owner's decision 2026-12-01). Same map, seed and input script → same per-frame sync hash as ra2ref: the pre-game draws, sort ties, A* tie order, every Scen.Random draw in order (docs/todo.md items marked for the final phase). Needed for Windows-save continuation (Phase 7's exit) and multiplayer. | A skirmish against the AI and the first Allied and Soviet missions play identically to ra2ref (same per-frame CRC) |
| 10 | **Optional: multiplayer.** LAN over UDP (Open Transport), Mac↔Mac, Windows interop if the protocol allows. IPX, modem, serial and Westwood Online out of scope; the map editor (FinalAlert) out of scope. | — |

## Phase 3 gate (2026-11-29)

The question of the gate (above, "Options for the game code"): does the reconstruction rate put the full game beyond plan, so that a hybrid for leaf code must be re-evaluated? Measured with `tools/recon_rate.py`. A function's size is the distance to the next known function start; the CRT ("library") is excluded.

**Where it stands.** At the end of Phase 3, 758 game.exe functions are reconstructed, partial or stub: 298 KB of 3,587 KB of game code (8.3 %). This took about 40 hours since the first commit (2026-11-27 21:37 → 11-29 13:53).

| When | Functions | KB | Share |
|---|---|---|---|
| 11-27 21:37 | 0 | 0 | 0 % |
| 11-28 00:21 | 172 | 51 | 1.4 % |
| 11-28 20:26 | 364 | 107 | 3.0 % |
| 11-29 01:00 | 590 | 205 | 5.7 % |
| 11-29 12:46 | 682 | 269 | 7.5 % |
| 11-29 13:29 | 758 | 298 | 8.3 % |

That is about 7 KB of original code per hour, and the rate has not dropped from phase to phase. At that rate the remaining 3.3 MB need roughly 440 more hours. The front end has been the expensive part per byte: most of its work went into the platform layer (dialogs, DirectDraw, DirectSound, Bink), which the game code reuses from now on.

**What a hybrid would buy.** Static recompilation of leaf code (x86 → C):
- Lifted code runs 2–5 times slower. The hot leaves are exactly the blitters, voxels and audio, and they must be native on a G3.
- Lifted code is not maintainable, and it does not give the byte-order handling at load sites the port needs.
- It would need its own memory model for the game's structures, side by side with reconstructed classes that share them.

The leaves that are cheap to lift (INI readers, list handling, small helpers) are also the cheapest to reconstruct. A hybrid therefore saves little where it could be used, and costs speed where the time goes.

**Decision (recommendation; the owner can override it): continue with Variante D, no hybrid now.** The pace is steady and plan.md sets no fixed time budget.

Measures so that the pace holds in Phases 4 and 5:
- Reconstruct in dependency order of the next exit criterion, not file by file.
- Name the 9,621 still unknown functions in bulk from gamemd/YRpp facts and RTTI before reconstructing them.
- Use the x86 oracle for dense arithmetic (lighting, pathfinding, damage).
- Run independent modules in parallel agents, as in m3.4–m3.6.

**Re-check** at the end of Phase 4 with the same tool (`tools/recon_rate.py --history`). If the KB-per-hour rate falls below half of today's, re-open this question for the non-hot leaves.

**Re-check, end of Phase 4 (2026-11-29 18:35, f56eff5):** 1,213 functions, 594.5 KB, 16.6 % of the game code. Phase 4 added 296 KB in about 5 hours (13:29 → 18:35). That is roughly 60 KB per hour, eight times the Phase 3 rate. Parallel agents and the shared decompile dump (`re/decomp-out/`) carried most of it. The rate has not fallen, so the decision stands: Variante D, no hybrid.

## Phase 9 plan (2026-12-07)

**Order changed (owner's decision 2026-12-07): Yuri's Revenge first,
English second.** No English data is at hand (the install is German; the
Steam folder holds only the Mental Omega mod); the German Yuri's Revenge
data are complete. English follows as soon as an English `language.mix`
is available (found 2026-12-08: the owner's Steam install); code that English needs without data (date/time formats,
the window title) can be prepared alongside. German Red Alert 2 stays the
reference: no change for Yuri's Revenge may break a German RA2 autotest.

**One source tree, two programs.** `gamemd.exe` is the same Westwood tree
one branch later (`D:\ra2mdpost\*.cpp`); about 9,400 of game.exe's
functions match gamemd.exe (`re/symbols/match_gamemd_game.csv`). The
port builds the same sources twice:

- Build switch `RA2_YURI` (CMake `-DRA2_YURI=ON`, defines `RA2_YURI=1`;
  host: `RA2_YURI=1 tools/host_run.sh`, output `.host-out-yuri/`). Build
  dir `retro68/build-yuri-debug`, application `RA2MD PPC` with its own
  creator and bundle; its port data (`RA2Resources.dat`,
  `RA2Cursors.dat`, `RA2Voxel.dat`, icon) come from the user's
  `gamemd.exe` through the same tools.
- Differences inside a function: `#if RA2_YURI` with the gamemd.exe
  address next to the game.exe one (`// game.exe 0x... / gamemd.exe
  0x...`). Functions only in gamemd.exe: `// gamemd.exe 0x...`, built
  only with `RA2_YURI`. `functions.csv` rows with module `gamemd.exe`
  for every reconstructed gamemd function.
- File names (RA2MD.INI, RULESMD.INI, RA2MD.MIX, LANGMD.MIX,
  EXPANDMD%02d.MIX, MAPSMD*.MIX, MOVMD*.MIX, ...) in one place
  (`RA2/FileNames.h`), so the game code keeps one call site.
- Full decompile of gamemd.exe in `re/decomp-out/gamemd.exe/`
  (git-ignored, like game.exe's) for agents to grep.
- Yuri's Revenge saves hold gamemd.exe's class images (other sizes); the
  YR save format is a milestone of its own (m9.4).

**Milestones.**

| | Content | Done when |
|---|---|---|
| m9.1 | Build and start: RA2_YURI build (host, Mac), gamemd.exe's mix sequence and INI names, its dialog resources, YR title, intro, main menu | YR main menu on host and QEMU identical to ra2ref (`YURI.exe`) |
| m9.2 | Front end: YR's menus (campaign choice, skirmish with three sides and the new modes, options, credits, movies) | YR versions of the phase3 scripts pass |
| m9.3 | Skirmish: rulesmd/artmd, the Yuri side and the new logic (slave miner, grinder, cloning vats, gattling, the new super weapons, ...), YR AI | A YR skirmish against the AI as in Phase 5, all three sides |
| m9.4 | Campaigns and saves: YR Allied and Soviet campaigns, YR save format | Each YR campaign's first mission to victory, a YR Windows save loads |
| m9.5 | English: English data, date/time formats, the English build | English build passes the German build's autotests |
| m9.6 | PowerBook: YR frame rate (Phase 8 budget), the 8.6 check | Busy YR battle within budget |

Exit criterion (unchanged): the English build and the Yuri's Revenge
build pass the same autotests as the German Red Alert 2 build.

**Status 2026-12-08.** English data: the owner's Steam install (identical
archives except the language/movie archives; same exe builds, CD checks
patched out), runs unmodified (docs/findings.md "Phase 9 m9.5").

| | State |
|---|---|
| m9.1, m9.2 | done (host, QEMU; YR front end on the PowerBook) |
| m9.3 | done on the host and in QEMU: the AI of each side beats a passive player (phase9-yr-ai: Allied 12687, Yuri 21170 as the original ~20900, Soviet 48117); super weapons, gattling, mind control, grinder, slave miner, Yuri UI and skirmish columns. Open: Magnetron, Floating Disc, Boris air strike and further YR units (docs/todo.md) |
| m9.4 | YR saves done (a gamemd.exe save loads and plays on; the port's saves round-trip); YR ALL01 won on the host. Open: SOV01 and the later missions |
| m9.5 | done: English host suite as German, QEMU and PowerBook pass; English YR front end on the host |
| m9.6 | open: the PowerBook stopped answering in a YR test game (~10 MB free in the partition, docs/todo.md); YR frame rate and 8.6 check not measured yet |

German RA2 regression after the merges: 20 of 23 campaign wins pass;
sov05 fails since the faithful infantry scatter (chaotic play, docs/todo.md),
sov09/sov11 already failed before Phase 9.

## Testing

As in Siedler 4 PPC:

1. **Function level:** reconstructed function vs. original x86 bytes in
   the Unicorn oracle.
2. **Screen/flow level:** `ra2ref` (original under Proton, private Xvfb)
   vs. host build vs. Mac build, same scripted input
   (`tests/autotest/*.txt`), `tools/compare_screens.py`.
3. **Simulation level:** per-frame CRCs from the same map, seed and input
   script (the original's own sync check is the reference).
4. **Hardware acceptance:** PowerBook G3 via macdbg
   (`mac-hw-test`). QEMU/DingusPPC (`os9-emu`) only when the Mac is
   off, and 8.6 before releases.
5. **Playtests** by the owner (docs/playtest.md).

## Risks

- **Size of the reconstruction** (3.8 MB of code). RTTI, asserts, the
  Westwood code base and YRpp make it navigable; `functions.csv` status
  counts are the progress metric; the Phase 3 gate decides about a hybrid.
- **Performance** on a G3: software rendering of voxels and translucent
  effects at 800x600, audio mixing, Bink. Measured from Phase 2 on.
- **Win32 dialog front end:** the menus are dialog resources with owner
  drawing and Windows message flow; the dialog manager must reproduce
  Windows' focus/notification order.
- **COM and structured storage** for locomotors and save games.
- **Determinism** (x87 vs. PPC doubles) in pathing, weapons and AI.
- **Proton fidelity** of the reference (16-bit DirectDraw, DirectSound
  under Wine): cross-check with a Windows 98/XP VM when in doubt.
- **Copyright and licenses:** no game code or data in the repo; GPL-3
  with EA's additional terms for code from EA's release (docs/licenses.md).
