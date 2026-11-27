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
      with the first build; PowerBook FTP user/folder and machine id
      `powerbook-g3-ra2`.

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
      `ra2-profile` (2026-11-27). Stub WinMain `retro68/RA2/Unported.cpp`
      draws a test frame (DirectDraw 800x600x16, GDI text): seen on the
      host and in the RA2 QEMU instance.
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
- [ ] Reconstruct `WinMain` (`0x0068E280`, without the launcher mutex),
      `Startup`/`Init` up to the first frame; `MixFileClass` (from
      `tools/ra2_mix.py` and EA's MIXFILE.CPP), `CCFileClass`, `INIClass`,
      LCW/LZO (oracle-verified).
- [ ] Exit: the game opens ra2.mix and language.mix, reads rules.ini and
      shows a test frame on the PowerBook and the host.

## Final polish (later)

Small deviations found while comparing with Windows go here.
