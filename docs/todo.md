# Todo

Current phase: **1 — Platform layer + host build** (docs/plan.md).
Phase 0 done 2026-11-27 (results: docs/findings.md).

## Phase 0 (done 2026-11-27)

- [x] Repo, AGENTS/CLAUDE, plan, requirements, findings, licenses, skills
      (`ra2-re`, `ra2ref`, `mac-hw-test`, `os9-emu`), pre-commit hook,
      local.env, private GitHub repository `bertibertig/RA2-PPC`.
- [x] License GPL-3 with the GPL-3 references in `RA2_REFS_DIR`
      (docs/licenses.md); work with the repacked tree (owner, 2026-11-27).
- [x] Ghidra project with `game.exe` (17,126 functions, 87 % of `.text`)
      and `gamemd.exe` (17,388, 75 %): vtable targets, pointer scan, RTTI
      names, wrong no-return flags repaired.
- [x] RTTI class list, imports, module map of every game.exe function
      (`tools/module_map.py` → `re/symbols/functions.csv`), CRT tail from
      `0x00781B66` identified.
- [x] gamemd.exe ↔ game.exe match (8,552 functions) and YRpp names (facts).
- [x] Proton reference `tools/ra2ref.sh`: German main menu 1.006, skirmish,
      sound into the null sink; launcher mutex found.
- [x] x86 oracle: `LCW_Uncompress`, `LCW_Comp`, `CRC32_Update` verified.
- [x] Formats `re/formats/` with `tools/ra2_mix.py` and `tools/cfb_list.py`;
      HFS name check; float use per file; role of `blowfish.dll`.
- [x] REA: PE imports and resources of game.exe.

Carried over (not blocking Phase 1):
- [x] REA cross-check of the function entries (REA 6.10.1 CLI on Ghidra
      12.2): 2 missing functions in game.exe and 647 in gamemd.exe added
      (docs/findings.md). The REA MCP of the desktop app still starts
      `rea-agents@6.5.0` (`~/.config/Claude/claude_desktop_config.json`),
      which refuses Ghidra 12.2; the CLI of 6.10.1 works.
- [ ] Module map: 9,236 functions only by `near`; confirm per file while
      reconstructing. Raise coverage of `.text` (87 %) where functions are
      missing (data in `.text`, jump tables): redalert2-recomp's catalog
      has 23,192 functions in game.exe against our 17,126; its
      `disasm32.py` (pcrecomp, MIT) run on our exe: 604 confirmed entries
      added (game.exe now 17,707 functions, 90 %). Open: ~1,900 further
      differences (811-483 gap starts, 1,571 starts inside our functions
      without a clear `ret`/`jmp` before them, 813 of ours unknown to
      pcrecomp) — decide case by case while reconstructing.
- [ ] gamemd.exe: coverage 82 % after the no-return repair and the REA
      entries (recomp catalog: 22,682 functions, 89 %); second look before
      Phase 9.
- [ ] Formats still unverified (re/formats/*.md "(reference)"): VXL span
      data, TMP flag bit 2, SHP format 2, AUD IMA state across chunks,
      Bink audio flag 0x8000, overlay 0xFF, `CONTENTS` object layout.
- [ ] ra2ref: intro and briefing videos, campaign start, Yuri's Revenge
      through `YURI.exe`.
- [ ] Verify the test tools (`machw.py`, `os9-emu.sh`, `upload_bundle.py`)
      with the first build; RA2 folder on the PowerBook
      (`macdbg mkdir`, `project_edit --name ra2 --mac-dir …`, then
      `tools/upload_bundle.py`; target `powerbook-g3-ra2`).

## Phase 1

Hardware (owner's decision 2026-11-27): the PowerBook and the Power Mac run
Siedler 4 PPC for now. RA2 tests run only in the RA2 QEMU instance
(`tools/os9-emu.sh`, ready with the data since m0) until the owner frees
the hardware; acceptance on the PowerBook comes later.
- [x] RA2 QEMU instance with the game data, isolated from Siedler 4's
      (docs/milestones/m0).

- [x] `retro68/` CMake project and host build from Siedler 4 PPC
      (sdl2macos9 submodule + patches, `RA2PPC Bundle` with
      `.bundle-complete`, `tools/host_run.sh`); skills `ra2-build`,
      `ra2-profile` (2026-11-27). The test frame (DirectDraw 800x600x16,
      GDI text) is now `retro68/RA2/Phase1Screen.cpp` (port only), shown by
      Main_Game instead of the menu.
- [x] Platform layer, Siedler 4's part: files/find/INI/mappings
      (+`MapViewOfFileEx`), messages and window, WinMM timers, software
      DirectDraw (DD1/DD2 vtables, RGB565/555), DirectSound on the Sound
      Manager, GDI text (+`CreateFontIndirectA`), registry (all nine ADVAPI32
      calls on an in-memory table with the Westwood keys; writes not saved),
      autotest, profiler, logic trace.
- [ ] Platform layer, still open (stubs or missing): threads, events,
      real critical sections, `WaitForMultipleObjects`,
      `QueryPerformanceCounter`; dialogs (97 templates); COM class
      factories (`CoRegisterClassObject`), OLE structured storage, OLEAUT32;
      Bink; WSOCK32; CD/volume calls (`GetVolumeInformationA`,
      `GetLogicalDriveStringsA`), resources (`FindResourceA`, ...),
      `ToAscii`/`GetKeyNameTextA`, `CreateDIBSection`; which GDI fonts
      game.exe asks for (RA2Fonts.dat has Siedler 4's Arial heights); which
      DirectDraw methods/IIDs DSurface uses (DD7 face dropped); whether
      registry writes must persist.
- [x] Start-up reconstructed up to the archives and rules (2026-11-28):
      `WinMain` 0x0068E280 (without launcher handshake, mutexes, COM
      registration, network settings), `Main_Game` 0x00481BF0, `Init_Game`
      0x005116A0, `Init_Bootstrap_Mixfiles`, `Init_Expansion_Mixfiles`,
      `Init_Secondary_Mixfiles`, `Init_Rules` (RULES/ART/LANGRULE/AI.INI),
      `CCINIClass::Load` 0x004696B0/0x004697E0. Unported steps are logged
      stand-ins ("unported: ..." in RA2PPC-Debug.log).
- [ ] Start-up still open: `Parse_Command_Line` 0x00515110 (switches only
      logged); the RULE*.INI overrides; `Rules->Process` and the rule
      readers; StringTable (RA2.CSF) load 0x006F8E30; palettes, fonts,
      mouse, CD handling (0x0046E4C0/0x0046E4D0, the port always takes CD
      0 = MAPS01/MOVIES01), Init_Campaigns, SOUND/EVA/THEME.INI,
      Init_Bulk_Data, intro movies, Select_Game.
- [x] WWLib: file classes, `MixFileClass`, Straw/Pipe, `INIClass`, LCW,
      CRC, SHA-1, Blowfish, PKey (`retro68/WWLib/`, `tests/wwlib/run.sh`:
      against `tools/ra2_mix.py` and the x86 oracle).
- [ ] WWLib open: LZO; `Get_Fixed`/`Get_Unicode`/`Put_UUBlock`-users and
      the other INI getters (0x0050D330, 0x0050DA00, 0x0050DD50,
      0x0050DF70, 0x0050E230, 0x0050EB40, 0x0050ECF0, 0x0050EDF0,
      0x0050F610); the string-object overloads that go through 0x0076E730
      (e.g. CCFileClass 0x00468F90, Put_Int 0x0050D760); `INIClass::Save`
      column padding with comments (unverified, only the comment-free
      layout is exercised); BufferIOFileClass's buffered path is not
      differential-tested; `Read_Line`/`Load` of INI in the oracle (needs
      malloc stubs); real-time file dates on the Mac (GetFileTime reports
      "now").
- [x] Exit: the game opens ra2.mix and language.mix, reads rules.ini and
      shows a test frame: host and RA2 QEMU instance, 2026-11-28
      (docs/milestones/m1; `tests/autotest/phase1-frame.txt`). The
      PowerBook run follows when the owner frees the hardware.

## Final polish (later)

Small deviations found while comparing with Windows go here.
