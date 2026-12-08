# Todo

## Continue here (handoff 2026-12-08 → 2026-12-09)

State at 0bd98bd (main, 52 commits ahead of origin/main): m9.3 and m9.5
done, m9.4 YR saves and ALL01 done, m9.6 open. Details in the Phase 9
section below and docs/plan.md "Status 2026-12-08".

1. **Push.** `git push origin main` was refused by the auto-mode
   permission check ("Sensitive Information Leakage"). The 52 commits were
   reviewed: no game data, saves, screenshots, IPs or local paths, no
   local.env. docs/benchmarks/2026-12-08-ibook-classic.json (a635b66)
   comes from another session. The owner pushes, or allows the push.
2. **PowerBook after its restart** (it froze in phase9-yr-ai at game frame
   ~19700): first fetch RA2PPC-Debug.log from the Mac folder of project
   `ra2-yuri` (RA2MD-PPC). Then look at memory: only 7.5–10 MB free in the
   partition during a YR game (RA2: ~32 MB). Decide the partition size or
   the caching (CONQMD/CAMEOMD, rulesmd/artmd) and rerun phase9-yr-ai with
   the newest build (m9.6 block below).
3. **m9.6:** YR frame rate on the PowerBook (perf scripts, 33 ms busy per
   frame at 800x600, `ra2-profile` skill), then the 8.6 check in
   DingusPPC. If the PowerBook stays off: QEMU (never the G4).
4. **Rerun the YR tests on the Mac** with the build after all merges
   (QEMU + PowerBook): phase9-yr-ai (3 sides), -super, -gattling, -mind,
   -persist, -menuload; English: phase3-menu, phase5-build.
5. **m9.4 campaigns:** SOV01umd (blockers: the paradropped engineers'
   plane is hit, event 32 building index, long attack orders), then
   ALL02umd and later missions (items below).
6. **German RA2 regressions:** phase7-sov05-win fails since b09241d
   (faithful walker scatter, the IFV at 75,46 survives; seven play
   variants tried, see below). Next idea: port TACTION_ALL_TO_HUNT /
   AI_All_To_Hunt (game.exe 0x004EC420) or a new play plan. sov09/sov11
   time out (older than Phase 9).
7. Later in Phase 9: YR units not started (Magnetron, Floating Disc,
   Boris), the YR UI items below, and the German Steam version as soon as
   its data are there.

Phase 9 exit criterion: English and YR builds pass the same autotests as
German RA2. Host suites: `tools/host_suite.sh german|english|yuri JOBS
[LIST]` (lists in tests/suites/, results in .host-out-suite-<variant>/).

Current phase: **Phase 8 done 2026-12-07** (performance and the minimum
Mac: busy battle at 800x600 on the PowerBook 17.4 ms per frame, final
requirements in docs/requirements.md). **Phase 9 started 2026-12-07:
Yuri's Revenge first, English when its data are available** (owner's
decision; docs/plan.md "Phase 9 plan", section "Phase 9" below).
Phase 7's open items below (campaign plays without stand-ins, persistence
gaps) continue alongside.
Phase 6 (video + audio) done 2026-12-02: exit criterion met on the
PowerBook (intro and ALL01 briefing in sync, busy battle 35.2 fps with
sound); the open m6 items below stay as follow-ups. Phase 5 done
2026-12-02 (playable; identical CRC moved to the final phase D).
Phase 0 done 2026-11-27 (results: docs/findings.md).
Audit of the open items of Phases 0-6 against code and git on
2026-12-02: finished items ticked, partly finished ones cut down to what
is left ("Closed (audit 2026-12-02)" notes).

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
- [ ] Formats still unverified (re/formats/*.md "(reference)"): TMP flag
      bit 2, SHP format 2, AUD IMA state across chunks, Bink audio flag
      0x8000, `CONTENTS` object layout (Phase 7). Closed (audit
      2026-12-02): VXL span data (vxl.md, renderer against the oracle),
      overlay 0xFF (map.md, exe 0x005DB670, Overlay.cpp).
- [ ] ra2ref: intro and briefing videos (same as m6.1's reference check),
      Yuri's Revenge through `YURI.exe` (ra2ref.sh starts it since
      078f334, no run recorded). Closed: campaign start (ALL01/SOV01
      triggers against ra2ref, docs/findings.md).
- [x] Verify the test tools (`machw.py`, `os9-emu.sh`, `upload_bundle.py`)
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
      real critical sections (`EnterCriticalSection` is a no-op macro),
      `WaitForMultipleObjects`, `QueryPerformanceCounter`; COM class
      factories (`CoRegisterClassObject`), the write side of OLE
      structured storage (Phase 7 saves), OLEAUT32; WSOCK32 (Phase 10);
      CD/volume calls (`GetVolumeInformationA`, `GetLogicalDriveStringsA`),
      `ToAscii`/`GetKeyNameTextA`, `CreateDIBSection`; which GDI fonts
      game.exe asks for (RA2Fonts.dat has Siedler 4's Arial heights); which
      DirectDraw methods/IIDs DSurface uses (DD7 face dropped); whether
      registry writes must persist. Closed (audit 2026-12-02): dialogs
      (m3.1), Bink (m2.4), `FindResourceA`, structured storage read side
      (m3.5), locomotors through Locomotion.cpp instead of COM.
- [x] Start-up reconstructed up to the archives and rules (2026-11-28):
      `WinMain` 0x0068E280 (without launcher handshake, mutexes, COM
      registration, network settings), `Main_Game` 0x00481BF0, `Init_Game`
      0x005116A0, `Init_Bootstrap_Mixfiles`, `Init_Expansion_Mixfiles`,
      `Init_Secondary_Mixfiles`, `Init_Rules` (RULES/ART/LANGRULE/AI.INI),
      `CCINIClass::Load` 0x004696B0/0x004697E0. Unported steps are logged
      stand-ins ("unported: ..." in RA2PPC-Debug.log).
- [ ] Start-up still open: `Parse_Command_Line` 0x00515110 (only
      `-noaudio`); the RULE*.INI overrides; the palettes logged
      "unported" in Init.cpp; CD handling (0x0046E4C0/0x0046E4D0,
      Init_CDROM; the port always takes CD 0 = MAPS01/MOVIES01);
      Init_Bulk_Data beyond the caches and the session set-up. Closed
      (audit 2026-12-02): `Rules->Process`, fonts, mouse, Init_Campaigns,
      SOUND/EVA/THEME.INI, intro movies, Select_Game.
- [x] WWLib: file classes, `MixFileClass`, Straw/Pipe, `INIClass`, LCW,
      CRC, SHA-1, Blowfish, PKey (`retro68/WWLib/`, `tests/wwlib/run.sh`:
      against `tools/ra2_mix.py` and the x86 oracle).
- [ ] WWLib open: the INI getters 0x0050D330, 0x0050DA00, 0x0050DF70,
      0x0050E230, 0x0050EB40, 0x0050F610 (closed: LZO m3.5, 0x0050DD50,
      0x0050ECF0, 0x0050EDF0, Put/Get_UUBlock); the string-object overloads that go through 0x0076E730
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

## Phase 2 (done 2026-11-28)

Exit criterion: title screen and main menu background identical to ra2ref.
Hardware: since 2026-11-28 the PowerBook via macdbg (RA2 folder
`/Powerbook G3 OS922/Coding/RA2-PPC`, bundle uploaded with
`tools/upload_bundle.py`); QEMU for smoke tests.

- [x] m2.1 title screen (2026-11-28, docs/milestones/m2.1): CSF string
      table (`RA2/Stringtable.cpp`, `tests/csf/`), DSurface/XSurface/BSurface
      and the video start (`WWLib/Dsurface.cpp`, `Xsurface.cpp`, `Video.cpp`),
      the main window (`RA2/Winstub.cpp`), `GScreenClass::DoBlit`,
      `ConvertClass` with the 16-bit blitters and `CC_Draw_Shape`
      (`WWLib/Convert.cpp`, `Blitters.cpp`, `Shape.cpp`, `tests/shape/`),
      GAME.FNT and the text print (`WWLib/Bitfont.cpp`, `RA2/Dialog.cpp`,
      `tests/font/`), `Load_Title_Screen` 0x00516560. Host at 800x600
      within 1/255 of ra2ref (16-to-24-bit rounding).
- [x] m2.2 main menu background (2026-11-28, docs/milestones/m2.2):
      `RA2/Shell.cpp` (shell art 0x006F1B60, NEUTRAL.MIX 0x0051A2B0,
      layout 0x006F3E70, frame and screen 0x006F3650/0x006F3930/0x006F3A20),
      `Draw_Shell_Background` 0x005159B0, `Load_Whole_File_Ex` 0x00495270;
      Main_Game draws it after the title (as Select_Game does). The frame
      pieces match ra2ref pixel for pixel; the TV screen shows MNSCRNL only.
- [x] m2.4 Bink in the front end (2026-11-28, docs/milestones/m2.4):
      FFmpeg 4.4's Bink decoder (`third_party/bink`, LGPL; pictures
      identical to FFmpeg, `tests/bink/run.sh`), `Platform/binkw32.cpp`,
      the Bink player (`RA2/Binkmovie.cpp`), Play_Movie and the movie
      handles (`RA2/Movie.cpp`), the start-up movie at the end of
      Init_Game; the TV loop Ra2ts_l/Ra2ts_s through a stand-in for control
      1818 in `Conquer.cpp`. PowerBook in real time (logo 19+19 ms per
      frame of 66), colours within one 5-bit step of ra2ref.
- [ ] Movies still open: subtitles (0x0069B190) and the VQA player
      (0x005A1010) (both also under m6.1), RAD's exact YUV rounding (6-9 %
      of the pixels one 5-bit step off), the obfuscated intro command-line
      switch (0x005D8390). Profile on a release build. Closed (audit
      2026-12-02): sound (m3.3, in sync on the PowerBook m6.5), Escape
      (WWKeyboardClass), the TV as control 1818 (m3.1).
- [x] m2.5 shell borders above 800x600 (2026-11-28, docs/milestones/m2.5):
      `Fill_Shell_Borders` 0x006F34D0; at 1024x768 on the PowerBook the
      frame sits at (112, 84) on black, as in ra2ref. Phase 2 done.
- [ ] Release of the shell art (0x006F1D20).
- [x] m2.3 front-end pointer (2026-11-28, docs/milestones/m2.3):
      WWMouseClass (`RA2/Wwmous.cpp`), mouse palette and Init Mouse, DoBlit's
      Draw_Mouse/Erase_Mouse, the window cursor 104 (`Platform/cursor.c`,
      `tools/make_cursors.py` → RA2Cursors.dat); PowerBook = reference, 0
      differing pixels. The mouse thread runs from the message pump.
- [x] Mouse: MouseClass and the 0x00A40B30 sidebar offset done in 66be138
      (playtest fixes 1); the in-game pointer against ra2ref moved to
      "Playtest fixes 1". (Init_Mouse still logs "unported:
      Set_Default_Mouse": correct, the call there has no effect in the
      exe because MOUSE.SHP is not loaded yet.)
- [ ] Rendering still open: the blitter slots still listed in Convert.cpp
      (remap among them); Z shapes in CC_Draw_Shape; 8-bit closest-colour
      tables (ConvertClass); the 0x8000 translucent text box (Surface
      vtable 0x1C); `XSurface::Put_Pixel`; `Draw_Box` 0x004973D0 and the
      other text functions listed in fnt.md; the ra2.str fallback of the
      string table; the audio clock (WinMM stands in); the wide printf
      formatter (RA2/Widestr.h) belongs in the platform layer. Closed
      (audit 2026-12-02): ZBuffer, TransDarken/Alpha/50 % translucent
      slots, XSurface Fill_Rect/Draw_Line.
- [x] Autotest timing (m2.3): `shot` waited for the next shown picture,
      and a static screen shows none, so the menu shot of m2.1/m2.2 came
      ~24 s late; `shot` now takes the current picture after 500 ms
      without a new one (`ra2_autotest.c`). The waits themselves were
      right.
- [ ] No Cam Link on the Linux host at m2.1; the milestone pictures are
      the game's own surface. `/dev/video0` and `/dev/video1` exist now
      (2026-12-02): try a capture.
- [ ] Platform: `WideCharToMultiByte` (only a stand-in in
      Stringtable.cpp). Done: window activation comes with the first
      `ShowWindow` (game.exe ignores WM_ACTIVATEAPP before MainWindow is
      set); a mode change resizes the full-screen pop-up.

## Phase 3

Exit criterion: every front-end screen identical to ra2ref; navigation
scripted in `tests/autotest/`. Facts: docs/findings.md "Front-end dialogs".
The menus are game.exe's 97 DIALOGEX resources (language 1033, texts are
CSF labels) as modeless Win32 dialogs whose controls the game subclasses
and paints itself into the Alternate surface (BitFont text, SHP/PCX art).

- [x] m3.1 main menu (2026-11-28, docs/milestones/m3.1): platform dialog
      manager (`Platform/win32_window.c`, ce587fd; RA2Resources.dat from
      `tools/make_resources.py`), the owner-draw layer and Main_Menu
      (`RA2/Ownrdraw.cpp`, `Init.cpp`); the TV as control 1818. PowerBook
      640x480 and 800x600 100% outside the TV and the warning box.
      Open in m3.2: transitions, clicks, tool tips, keyboard; the port-only
      12 s timeout in Main_Menu goes with the clicks.
- [x] m3.2 navigation (2026-11-28, docs/milestones/m3.2): the slide
      transitions (0x005E5150, 0x005E61B0, 0x005E5FC0, 0x005E5F20), clicks
      to WM_COMMAND, tool tips in the status line, Select_Game's
      single-player path with dialog 0x100, Back, exit; autotest
      `expect_exit`. PowerBook 640x480 = ra2ref (100% main menu, SP menu
      apart from "Einsatz laden", enabled there because of saves).
- [ ] Open from m3.2: the main-screen animation shapes from 800 wide,
      the pressed frame (SDBTNANM 4, mapping inferred) against ra2ref,
      Select_Game choices 2/3 (WOL/LAN, Phase 10). Closed: choices 8,
      0xA, 0xB (m3.5), 9 (start a loaded game, Phase 7 m7.3).
      Closed in m3.6: WWMessageBox 0x005B46B0 with the popup art, the
      disabled text colour 0x00AC109C (RGB 0x48,0,0; = ra2ref), choice 4;
      Game::CallBack already runs in Run_Shell_Menu and the close loop.
- [x] m3.3 menu sound (2026-11-29, docs/milestones/m3.3): the audio
      library (RA2/Audio*.cpp), VocClass, ThemeClass (GRINDER), Options
      [Audio], Game::CallBack, Bink sound; dsound.cpp rings on the Sound
      Manager, host mixer with RA2_HOST_AUDIO_DUMP. Host: sample-exact,
      level within 0.3 dB of Proton. PowerBook 640x480 and 800x600 pass
      (800: 5/5 runs and 200 s with 7 TV loops). Fixed on the way:
      fsRdPerm opens (Retro68's open() asks for write permission),
      VM holds for the interrupt-time callback, the Bink catch-up loop
      at a movie's last frame (BinkWait/BinkNextFrame: the 800x600
      "freezes"), "-noaudio".
      Open: listening on the PowerBook (no audio capture), DingusPPC/8.6,
      mixer CPU on the G3, the Randomizer 0x00839218 (stand-in), the
      event manager's positional/loop/delay parts, EVA speech (VoxClass),
      GenericClick of PCX buttons (style 0); the other command line
      switches of Parse_Command_Line 0x00515110.
- [x] m3.4 options dialog (2026-11-29, docs/milestones/m3.4): trackbars,
      check boxes, combo boxes, saving ra2.ini.
      Done (2026-11-28, host only): the owner-drawn control classes
      (check box, trackbar, group box, combo box with ComboDropWin,
      scroll bar, list box, NewEdit via ReplaceEditWithListboxProc),
      Set_Child_Margin's popup dim, the PCX loader and the dialog-art
      preload, platform list/combo/trackbar stores and EnumDisplayModes.
      Options 0xD5 97.96 %, network 0xD7 97.38 % against ra2ref.
      Done (2026-11-29, host and QEMU): the reconstructed MainOpt.cpp
      replaces the PORT-ONLY stand-ins in Init.cpp: runner 0x00542460,
      procedure 0x00542590 (labels, resolution list 0x004962A0, volume
      sliders), apply 0x00542280, mode question 0xD9 0x00542160 /
      0x00543C40, network 0xD7 0x00542D60 (socket, destination net,
      port override, send delay; no IPX cards). OptionsClass is a real
      class: Load_Settings 0x005D8B00 / Save_Settings 0x005D91B0 through
      the RA2.INI database 0x00839740 (CCINIClass::Save 0x004698F0,
      unicode INI values). Host and QEMU: options 98.61 % against
      ra2ref; network 97.96 %; RA2.INI gets the changed values.
      Open: the run-time mode change 0x005434E0 (stub: the mode stays,
      the shell is redrawn); the keyboard dialog 0xA3 (0x005DA360);
      the 0xD5 tool tips; IPX (0x005D94D0, 0x005B9E70); the rest of
      the Session settings 0x0066F3A0; detail level 0x0049E570, action
      lines 0x006D79C0, 0x0067B880, speech volume 0x00715EF0, shell art
      reload 0x006F33B0; WWMessageBox and popup art (0xD9 without art);
      radio buttons, progress bars, tab and hotkey controls;
      the darker combo/edit backgrounds in the 0xD7 reference; the 1 px
      trackbar thumb offset; NewEdit selection/clipboard and the
      list/combo keyboard. PowerBook 640x480 (2026-11-29): the
      phase3-options, phase3-options-save and phase3-network scripts
      pass, RA2.INI on the Mac gets the changed values; options 98.63 %,
      network 97.99 % against ra2ref (warning box masked).
- [x] m3.5 skirmish setup and campaign choice: list boxes, combo boxes,
      edit fields, map list; load/save dialog.
      Done (2026-11-29, host): the faction choice 0x94 (Campaign.cpp,
      Init_Campaigns 0x005127F0, Campaign_Procedure 0x005147A0, faction
      art 0x006F2C40, its owner-draw parts and 800x600 rects) and the
      load dialog 0xB7 (Loaddlg.cpp: LoadOptionsClass, the save list
      from the summary property set, Scenario.cpp SavegameInformation,
      Platform/win32_storage.c compound file reader; list box columns;
      list box frame/text placement as in 0x005F6690). Host against
      ra2ref 640x480: faction choice 100 %, load dialog 100 %. QEMU
      9.2.2 (phase3-campaign/phase3-load pass): faction choice 100 %,
      "Schwer" 100 %, load dialog 99.96 % (only the file time, which
      the deploy sets).
      ALL01T.sav is in the default data items of host_run.sh and
      os9-emu.sh.
      Open: starting the chosen campaign and loading a save (log
      "unported: start the campaign" / "load the saved game");
      0x004B5A70 before the faction choice; the AudioController (the
      voice of the previous emblem is not stopped, no 3000-tick wait
      after the dialog); FinalMovie as a movie index; the debug campaign
      list (0x00A4168D); list cell images/gradients, 0x4A7/0x4AD; the
      save and delete modes of LoadOptionsClass; GetDateFormat/
      GetTimeFormat are German only (English build: Phase 9); the Mac's
      file dates are local time, its GetSystemTime too.
      Skirmish (2026-11-29, host and QEMU, partial): Skirmish.cpp with
      Skirmish_Dialog 0x00683BF0, Skirmish_Procedure 0x00683D10,
      Skirmish_Init 0x00683FC0 and Skirmish_Command 0x006829F0 in part:
      name edit, AI combos (row enabling, status texts), speed/credits/
      units sliders, the five check boxes, "Spiel starten" (two-players
      check, then "unported: start the skirmish") and "Zurück", the
      settings to and from RA2.INI [Skirmish] and Handle (Session.cpp:
      Read_Game_Prefs 0x0066F1F0, Rules [MultiplayerDialogSettings]
      0x0064B690 in part). 96.64 % against ra2ref with the unported
      parts masked.
      Skirmish finished (2026-11-29, host and QEMU 9.2.2): GDlgSupp.cpp
      (country/colour/flag lists and choices, tool tips), HouseTypeClass
      ([Countries] UIName/Multiplay), MPGameModeClass (mpmodes.ini,
      Multiplayer.cpp), the map scan 0x00670C50 (MISSIONS.PKT, *.PKT,
      *.MMX; the map packs are now bundle items in host_run.sh,
      os9-emu.sh and CMakeLists.txt), PreviewClass (Base64 + LZO,
      WWLib/Lzo.cpp, Lzostraw.cpp), mode/map labels, Hide_Rows/
      Show_Rows 0x00683920/0x006836F0 with TXT_SCENARIO_TOO_SMALL, the
      map choice dialog 0x6B (Netshare.cpp, WinModem dialog stack
      0x00735700..), Session Color/ColorEx/Side/SideEx/GameMode read and
      written, Session_Set_Side/Color. Colour combos draw their swatch
      as the original (text in the swatch colour); combo fields 1 px
      lower (RA2_COMBO_BORDER 5). phase3-skirmish (with the map dialog)
      passes on host and QEMU with identical shots: setup 96.48 %, map
      dialog 99.42 %, map picked 99.39 %, setup with the new map
      96.43 % against ra2ref (status line masked).
      Open (skirmish): starting the game ("unported: start the
      skirmish"); "Karte erstellen" 0x583 (random maps, RandMap.img);
      the mode's setup check (vtable +0x14) and Scenario flag 0x400
      (vtable +0x68); [LAN], [WonlinePref], serial and phone book in
      0x0066F3A0/0x00670380; the rest of Init_Bulk_Data and the rules
      readers; the status-line tool tip of the control under a resting
      cursor after a dialog opens; the darker edit/combo/list
      backgrounds in the reference (about half as bright, not the +0xC8
      dim: 0x102 and 0x6B are not popups); the 1 px check box/slider
      grip offset (same DLU x as the combos, cause open); the name edit
      is 1 px lower than in the reference; the map scan takes about
      2.3 s in QEMU (177 maps, 40 *.MMX mounted; measure on the
      PowerBook); Scenario_Max_Players reads the whole map INI per call
      as the exe does; the AI list under Wine (ra2ref) opens narrow, so
      the AI-list shots are not comparable there.
- [x] m3.6 Movies & Credits, network/WOL screens as far as they open
      without a network; reconstruction-rate gate (docs/plan.md).
      Done (2026-11-29, host and QEMU): WWMessageBox 0x005B46B0 /
      0x005B48C0 with PUDLGBGN and MNBTTN (exit question, network
      warnings; "Abbrechen" back to the main menu); DoBlit's blit flag
      while dialogs are open and the clipper around child windows;
      Videos & Team (0x101, 0x005133E0) with Kurzvorschau (EMPRTRLR),
      the movie list (0x129, 0x005134C0, 0x005DA470) and the credits
      (Egos.cpp 0x004B37C0, 0x004B3690, PrintTextFixedLength
      0x005FE1B0); WWKeyboardClass (Keyboard.cpp: Escape ends movies and
      credits); the disabled button text colour. Scripts phase3-
      exit-cancel, phase3-videos, phase3-credits. See docs/findings.md
      "Message box and Videos & Team (m3.6)" for the ra2ref numbers.
      Open: the Westwood Online menu (0x0073A300, case 2) and the LAN
      path (case 3: 0x00523950, 0x005BC460, 0x005BD070; returns to the
      main menu without a network, as in ra2ref); the movie list shows
      a selection bar on line 0 that ra2ref does not (list box paint
      0x005F6690) and its frame is 1 px off; the CD check 0x0046E4F0
      (assumed present); the colour scheme pointer 0x007D83B4 in the
      credits; the in-game disabled colours 0x00AC1008/0x00AC1100; the
      keyboard queue's mouse buttons and WM_CHAR. The WOL menu and the
      LAN dialogs move to Phase 10 (multiplayer; WOL is out of scope
      there, its menu only leads to "WOL library missing" boxes in
      ra2ref).
      PowerBook (2026-11-29, 640x480): all ten phase3 scripts pass;
      exit question 100 %, Videos & Team 99.69 % (TV masked), movie
      list 100 % (selected line masked), credits 100 % at the matching
      scroll position (62.5 px/s), network warning 99.45 %
      (docs/milestones/m3.6). Gate: docs/plan.md "Phase 3 gate".

Phase 3 closed 2026-11-29 (docs/milestones/m3.1-m3.6). All twelve
phase3 scripts pass on the PowerBook G3 at 640x480. The m3.5 skirmish and
map choice were verified there after the pump fix 14a10b4: setup 96.48 %,
map choice 99.42 %, the same as host and QEMU; the map scan takes 3.2 s.
The exit criterion "identical to ra2ref" holds except for these, which
move to "Final polish":
- the dimmer edit/combo/list backgrounds of the skirmish and network
  dialogs;
- the 1 px offsets (check boxes, slider grips, name edit, movie list
  frame) and the movie list's selection bar;
- the resting-cursor tool tip after a dialog opens;
- 800x600 shots of the m3.4-m3.6 dialogs.
Game start, random maps, WOL and LAN belong to Phases 4/5 and 10.
Gate: continue Variante D (docs/plan.md "Phase 3 gate").

## Phase 4

PowerBook G3 (2026-11-29, main 7632fc3, 640x480): phase4-terrain passes;
the start screen (terrain + sidebar) is 99.97 % equal to the host's shot.
The first run "froze" for macdbg: Retro68's malloc is a NewPtr per block
and Set_Map_Dimensions' 20,000 cells took ~580 s; Platform/mac_alloc.cpp
(pooled operator new) fixed it.
PowerBook G3 (2026-11-29, a4c3a2f): phase4-load, phase4-terrain and
phase4-objects pass (units, infantry, buildings, sidebar, scrolling). The
random crash at the first object draw or while scrolling was
BuildingTypeClass::BibShape left uninitialized (heap garbage from the pool;
QEMU happened to survive it); found with `tools/host_run.sh --asan`. Run
new code under --asan before the hardware (docs/findings.md "Uninitialized
members and the pooled allocator").
Still open for Phase 8 (not blocking):
- [x] Load time (ca0676e; docs/findings.md "Load time on the G3 (Phase 4)",
      not merged yet): the skirmish load took 110 s (the "Init_Rules
      ~25 s" was Rule.Initialize in the load, 36 s; the tile set 22.5 s,
      the used tiles 42.5 s), now 6.9 s. Causes: Retro68's NewPtr per C
      malloc (mac_alloc.cpp now pools malloc too), ~6,000 File Manager
      lookups for file probes (win32_file.c: folder listings, missing
      paths, parked read-only files), a slow SHA-1 (Sha.cpp unrolled).
      Open:
  - [ ] What is left: Init_Theater 2.4 s (18 MB of digest archives,
        disk and SHA), Rule.Initialize 1.8 s (1.1 s CPU), the used tiles
        0.7 s (403 seeks into ISOTEM.MIX).
  - [x] Render 76-81 ms per full redraw at 640x480: the credits
        count-up forced full redraws (Tab.cpp, RedrawSidebar(0));
        changed-span present, shifted scroll, RLE in place. PowerBook
        still 49.8 fps, scrolling 29.9 fps (docs/findings.md "Redraw
        speed on the G3").
  - [ ] 60 fps while scrolling and still: restore only the object
        rectangles instead of the whole view (tcopy 5.5 ms), skip the
        sidebar compare when nothing in it changed (doblit 6.6 ms).
        Still view done with render_dirty (Phase 8); scrolling open
        (Phase 8 follow-up "Hardware scroll").
  - [ ] RedrawSidebar's call 0x0055ACC0 (Gscreen.cpp Redraw_Sidebar).
  - [x] Skirmish game speed slider → Options.GameSpeed (0x006829F0; m7.4, be3aa32)
        (Frame_Rate_Ticks reads Options.GameSpeed).
  - [x] Other autotests should upload the install's ra2.ini
        (`machw.py autotest --put`), the Mac copy keeps the last map.
        Done for every runner: host_run.sh, os9-emu.sh deploy,
        machw.py autotest and ra2ref.sh start write a fresh ra2.ini
        (tools/autotest_ini.py: the install's, [Skirmish] GameMode=1,
        ScenIndex=0); the host bundle has the *.mmx packs (177 maps
        everywhere); the skirmish scripts check the map with
        `expect_log` (MP06T2 from the map dialog's second row, MP02T2
        as the default). The host's wait_log waits again (its own
        echo line had satisfied it since m5.6); the Mac's wait_log
        also sees lines logged since the last wait (phase5-logic hung
        in QEMU on "Executing event IDLE", logged during the key hold).
        Verified 2026-11-30: host phase4-*/phase5-* twice, QEMU
        phase5-logic pass (177 maps, MP06T2). PowerBook not run.
- [x] The start-up and the load yield (RA2LoadYield from CreateFileA and
      ReadFile, WaitNextEvent without events every load_yield_ticks,
      default 200 ms): phase4-terrain passes without yield_ticks=120.
- [ ] Keyboard scroll steps per key hold depend on the frame rate (G3 vs.
      host shots differ after a scroll).

- [x] Voxel library (m4.5 groundwork; worktree branch, not merged yet):
      VXL/HVA/voxels.vpl loaders, Matrix3D and the fast sin/sqrt
      tables, lighting, section/shadow records, sort, rasterizers
      (modes 4/5/12/13) and shadow plotter in `retro68/RA2/Voxlib.cpp`,
      `Motlib.cpp`, `Matrix3d.cpp`, `Voxdraw.cpp`; interface `Voxel.h`
      (Load_Voxel, Voxel_Render, Voxel_Render_Shadow, Voxel_Blit). x86
      oracle (`tools/x86oracle/test_voxel.py`) vs. the host build: 11
      models (MCV, GTNK, GTNKTUR, HTNK, SHAD with 3 sections and 2
      frames, DRED, SREF, V3, HARV, ZEP, CARRIER) x 32 facings, body
      and shadow: 704 dumps, 100 % identical. Normal tables from the
      user's game.exe (`tools/make_voxeldata.py` -> RA2Voxel.dat; owner
      to confirm this route). Open:
  - [ ] PPC exactness on the PowerBook (needs a caller in the game; the
        float code is built with -ffp-contract=off, expected identical,
        not measured) and the render time per model on the G3.
  - [x] The image cache of the Techno draw (0x006D1D00: per-type sorted
        index of (key, image), arena bump allocator 0x0069A1D0, RLE rows
        0x0063D1B0/0x0063D150, drawn by 0x006D29D0 with the RLE blitter)
        when unit drawing arrives. Done in the port's form (hash of type,
        part and inputs, unpacked images; `RA2/Objdraw.cpp`, 003e006).
  - [ ] The shadow mask path (0x00719C10 with a surface; only checked
        without one) and the VoxelAnim variant of the finish
        (0x007176C0, 0x00717050 diffuse light) for debris.
  - [x] Turret/barrel matrices (Techno, locomotors) and the blit flags
        belong to the unit drawing (003e006; at rest on flat ground).

- [ ] m4.1 rules and type classes (part; docs/findings.md "Rules and
      type classes (Phase 4)"). **Done** (merged; host
      check `RA2_RULES_CHECK=exit`, Retro68 build without warnings):
      - AbstractClass/AbstractTypeClass and RTTI_From_Name.
      - The type classes Object, Techno, Building, Unit, Infantry,
        Aircraft, Anim, Overlay, Terrain, Smudge, HouseType and Side.
        Read_INI covers the rules part and the art part that drawing an
        object at rest needs.
      - Weapon, Warhead, Bullet, Particle, ParticleSystem, VoxelAnim and
        SuperWeapon, as far as their references and heaps go.
      - RulesClass Initialize and Process in the exe's order, with every
        reader that makes a type (General, AI, CrateRules, CombatDamage,
        Radiation, AudioVisual, SpecialWeapons) and LoadTypesFromINI.
      - [Colors] and Get_Color; theater image loading (each class's
        Init(theater), the NewTheater letter rule, the generic 'G'
        fallback).
      - The Voxel.h interface. The library itself is the voxel agent's;
        weak stand-ins are linked until then.

      **Open:**
      - Read_Scenario must call Rule.Initialize (Scenario agent), and a
        multiplayer session must process its mode's rules.
      - The numbers of [General], [AI], [CombatDamage] and the rest, plus
        [JumpjetControls], [Powerups], [LandCharacteristics], [IQ],
        [Difficulty], [ElevationModel], [WallModel], [Tiberiums] and the
        AdvancedCommandBar.
      - WeaponTypeClass::CalculateSpeed, 0x0045EAA0 and MissionControl.
      - The colour schemes (Get_Color returns the [Colors] index).
      - The skipped Techno/Building keys (voices, veteran abilities,
        lights, smoke).
      - Charge turrets in Load_Voxel.
      - The 18 session defaults Init_Rules copies, and Read_Movies.
      - Verify the heap counts against the exe (ra2ref or the recomp
        reference).
      - Measure Initialize on the PowerBook. It takes 46 ms on the host;
        Find_Or_Make is a linear search, so if the G3 needs more than
        about 1 s, add a name index.

Skirmish start, map load and terrain. Facts: docs/findings.md "Map
loading (m4.1)", re/formats/map.md, tmp.md, theater.md.

- [x] m4.1 skirmish start and map load (945202b, host build; PowerBook
      and QEMU open): Select_Game 0xB → Start_Scenario → Read_Scenario
      (loading screen LdPrgMgr.cpp + ProgressScreen.cpp) →
      Read_Scenario_INI/0x0065EB40: ScenarioClass [Basic]/[Lighting]/
      [Waypoints]/[VariableNames], Init_Theater, IsometricTileTypeClass
      (TMP headers, on-demand images, variants), MapClass/CellClass
      (Set_Map_Dimensions, IsoMapPack5, Recalc_Attributes tile path),
      OverlayPack/OverlayDataPack as raw indices; "Map summary" in the
      log, then back to the menu. tests/autotest/phase4-load.txt;
      loading screen vs ra2ref 640x480 99.89 % (100 % without the bar
      fill). Retro68 build-german-debug builds.
      Open in m4.1:
      - [ ] PowerBook and QEMU run of phase4-load (the lead), load time
            and audio during the load on the G3.
      - [ ] The bar's player-colour remap (colour scheme LightConvert,
            rules [Colors] schemes 0x00663B40) and the scheme text print
            0x00497B40 for the player's name.
      - [ ] Snow and urban maps, an 800x600 loading screen and the
            observer screen against ra2ref.
      - [ ] Campaign loading screen (0x00535BF0 first half, SPLDBR.SHP).
      - [ ] Waiting on the type classes (other agent): overlay types,
            terrain, smudges, houses and objects of the map, the
            [Basic] movies, AllowableUnits, the rules overrides.
      - [ ] Random maps (.MPR generator 0x005791A0) and the progress
            halving.
- [x] m4.3 sidebar, credits tab, power bar, radar frame and command bar
      of the game start (host build; docs/findings.md "Sidebar, tab,
      power and radar (m4.3)"): RadarClass/PowerClass/SidebarClass/
      TabClass One_Time, Init_Clear, Init_IO, Init_For_House,
      Reposition_Buttons, Activate, Draw_It; gadget classes; UI art
      (UICmnds.cpp); Init_Side_Art. RA2_SIDEBAR_TEST vs ra2ref (tactical
      view masked): 800x600 99.98 %, 640x480 99.98 %.
      Open in m4.3:
      - [x] The lead (audit 2026-12-02: Init.cpp, Conquer.cpp; the real
            mode switch Set_Display_Mode 0x005434E0 is only logged): call Map.One_Time at start-up and the
            Set_Display_Mode sequence (surfaces, TacticalRect,
            Init_IO, Activate(1), Reposition_Buttons, Flag_To_Redraw)
            once the display mode switch exists; Render (slot 15) with
            the sidebar blit.
      - [x] Houses (Tab.cpp, Power.cpp, m5.4 strips): Tab_Player_Credits from PlayerPtr's money,
            PowerClass::AI (0x0061CC30, 0x0061C700) with the house's
            power output/drain, the cameos (StripClass draw 0x0067F800,
            factory links 0x0067C530).
      - [ ] Mini map (0x0063B910, 0x00633210, 0x00630350, 0x00633D30),
            with RadarEventClass (0x0063B5B0..0x0063C640: the event list
            gates EVA UnitReady/under attack; its lifetime is the zoom
            animation plus table 0x007A8D58 +8 frames, so it needs the
            mini map's cell-to-pixel scale) and the radar's movie mode
            (Phase 6 m6.1/m6.2 open items),
            radar switch-on sound, tool tips, the layers' AI/input,
            the command bar's actions (0x006F5940..), credit sounds.
      - [ ] Soviet sidebar against ra2ref; PowerBook run.
- [x] m4.2 terrain renderer (90e58bf, merged 18f70e0): draw the cells from the TMP images
      (IsometricTileTypeClass::Get_Image, CellClass::IsoTileTypeIndex/
      SubTile/Level, Scen.ViewCell as the start view).
- [x] m4.2 game screen and terrain (90e58bf, merged 18f70e0; PowerBook
      in the m4 milestone): view-only MainLoop
      after the skirmish load, GScreenClass::Render, TacticalClass
      (conversions, clamp, Render modes 0/1, tile pass), ZBuffer/ABuffer,
      LightConvertClass and the cell lighting, the Z-buffered TMP blit
      with heights, extra images and variants. Start terrain vs ra2ref
      640x480 equal up to one 5-bit step except the random-variant
      cells, units and shroud (docs/findings.md "Tactical view and
      terrain (m4.2)"). tests/autotest/phase4-terrain.txt.
      Open in m4.2:
      - [x] PowerBook run of phase4-terrain (m4, 3964d51; 539910c), frame time on the G3
            (host -O0: 0.53 ms average, 7 ms complete redraw).
      - [x] Part 2 (88aeaf8, b1a3e8e, ba485a5; host build, worktree
            branch; docs/findings.md "Overlay, terrain objects, shroud
            and the start view (m4.2)"): Z-buffered and lit SHP
            blitters (plain 19/25/45, RLE 17/21/34), overlays with
            shadows (ore/gems, walls, bridges), TiberiumClass images,
            [Smudge], shroud (Draw_Shroud_Alpha, GetOcclusion), the
            start view (Center_Map 0x0049C670), the tile variant
            pattern from the non-critical RNG. 640x480 and 800x600 vs
            ra2ref: 100.00% with units masked.
      - [x] Terrain objects (RA2/Terrain.cpp, host build; docs/findings.md
            "Terrain objects (TerrainClass, Phase 4 exit)"): [Terrain]
            0x006E4260, TerrainClass (Unlimbo, occupation bits, Render,
            Draw_It with shadow, redraw rect), Draw_Terrain_Objects
            0x006A9E10, animated/falling terrain in the layer pass. Trees
            on MP06T2 match ra2ref pixel for pixel at 640x480 and 800x600,
            also after scrolling. Open:
        - [ ] TerrainClass AI 0x006E3F10 (ore mine animation and tiberium
              spread, falling trees; draws Random() every frame: Phase 5),
              the ore mines' light sources (LightIntensity/LightVisibility),
              the redraw flag +0x75 and the dirty cells of 0x006A4350.
        - [ ] Ore mines (TIBTRE*, UNITSNO convert) not seen in a ra2ref
              comparison yet; snow maps (SnowOccupationBits) neither.
- [x] Phase 4 exit comparison (docs/findings.md "Phase 4 exit comparison
      (2026-11-29)", tests/autotest/phase4-exit.txt): whole screen vs
      ra2ref on MP06T2 with the reference's seed, units unmasked:
      640x480 99.34 %, 800x600 99.59 % at the start; after keyboard and
      edge scrolling the tactical overlap 99.13-99.41 %, sidebar and
      command bar 99.85-99.89 %. Remaining: infantry facing (Phase 5),
      the in-game pointer (m4.6), the power bar animation (m4.3), one
      tile pixel at 800x600. Autotest command `env NAME VALUE`
      (RA2GetEnv) gives the Mac the seed and the computer's country.
      Open:
  - [x] PowerBook run of phase4-exit (3964d51, 2026-11-29): pass, start
        99.31 % against ra2ref (host 99.34 %); docs/milestones/m4. QEMU not run.
  - [ ] The single tile pixel at 800x600 (264,433 on MP06T2, seed
        0x01D494A0).
  - [ ] The MP02T2 MCV 90 % / tank 93 % (seed 0x012CD17B) not reproduced
        on MP06T2; re-check when a reference run lands on MP02T2.
  - [x] The in-game pointer (66be138; MouseClass::Set_Default_Mouse 0x0059F060,
        MOUSE.SHP) so that the pointer appears as in ra2ref.
      - [ ] Z shapes of RLE blits (ramps), the backwards Bit_Blit Z
            stepping, the remaining blitter slots and the 8-bit ones.
      - [ ] Rubble overlays (CellClass +0x40), the bridge redraw cache
            in DrawOverlay, SetupLAT; overlays on bridges and walls
            not yet seen in a ra2ref comparison (only ore/gems).
      - [x] Frame time of the alpha/Z blitters on the G3 (Phase 5
            frame-rate pass: rows split at the ring end) (per-pixel
            ring buffer wrap checks).
      - [ ] Dirty cells and redraw rects (0x006A33F0), fogged objects,
            tile shadow casters, ion storm colours, 800x600 vs ra2ref.
- [ ] m4.6 scrolling (90e58bf, host build): arrow keys 21 px per frame,
      edge scroll with ScrollRate and ScrollMultiplier, LocalSize clamp.
      Open: the scroll cursors (default pointer only), the distance
      modifiers (0x00A40BAC..), leaving the edge stops at once (the exe
      keeps its counter), right-button drag scrolling, ra2ref edge-scroll
      comparison.
- [ ] m4.4 houses, start set-up and map objects (docs/findings.md
      "Houses and start units (m4.4)").
      - [x] Part 1 (host build; worktree branch): Randomizer and
            Init_Random (RA2_SEED), HouseClass for the skirmish
            (0x0065FBB0), start positions and start units
            (0x005B7C00..0x005B8060, Scatter_Unlimbo), the object core
            (Object/Mission/Techno/Foot/Unit/Infantry/Building/Aircraft,
            Unlimbo/Mark/layers), [Units]/[Aircraft]/[Infantry]/
            [Structures], the player's sight and shroud flags, check mode
            RA2_START_CHECK=1 (RA2_AI_COUNTRY for the comparison). The
            player's start units match ra2ref (seed 0x012CD17B) cell by
            cell and draw by draw; Retro68 build-german-debug builds.
      - [x] Drawing (m4.4 part 2 + m4.5, a873539/003e006, host build;
            docs/findings.md "Drawing objects (m4.4/m4.5)"): the colour
            scheme list from [Colors] with each scheme's LightConvert
            (`RA2/ColorScheme.cpp`), the layer pass 0x006A93F0 for the
            techno objects, Render, TechnoClass::Draw_Object with the
            shadow frame, the unit voxel draw (body, turret, barrel,
            shadow, staging surface, image cache), infantry and building
            Draw_It with bib, damaged frame, TerrainPalette, the
            DemandLoad shapes of the civilian buildings (0x00458CE0, 10ea639)
            (`RA2/Objdraw.cpp`). Against ra2ref (seed 0x012CD17B, start
            view, object pixels only): MCV 90 %, the five tanks 100/93/
            100/100/100 %, GIs 10-17 % (they face elsewhere in the
            reference, see below). Host Render about 3.5 ms per frame
            (-O0). Open:
            - [ ] Ramps: the slope matrices (0x00718D60) for the body and
                  shadow, the neighbour-cliff cases of the Z adjust
                  0x006CFEA0, the cell floor height.
            - [ ] Building Z shapes (BUILDNGZ.SHP 0x0085029C,
                  ZShapePointMove), walls, gates, buildup, the active
                  anims (AnimClass, needs the anim drawer), the primary
                  factory marker 0x0043B660; the neutral buildings are
                  only checked by eye (host), not against ra2ref.
            - [ ] The barrel facing +0x2C8 setter (the port draws pitch
                  0); SHP vehicles' frame (0x007005B0, approximated);
                  harvester/hover bob, parachute, jumpjets, aircraft.
            - [ ] Infantry: the reference GIs turn after Unlimbo (game
                  logic, Phase 5) and the reference shows 7 GIs where the
                  port has 5 in view (start set-up).
            - [ ] Visual characters (cloak, disguise, flashing), selection
                  brackets and health bars (DrawBehind/DrawExtras), the
                  last DrawExtras pass of 0x006A93F0.
            - [ ] The shroud hook in Draw_Objects_And_Shroud (shroud
                  agent); anims, terrain objects, overlays use
                  Object_Blit or their own blitters.
            - [ ] PowerBook: render time per unit, voxel cache memory.
      - [ ] A reference dump at load time (not at frame 2276): the
            alliance masks, the revealed cell count (465 in the port),
            the computer's start cells.
      - [ ] Unported here: ramp floor heights, the bridge height
            (assumed 4 levels), crates, veterans, tags/triggers, the AI
            money bonus and timer of 0x0065E8C0, 0x004E7150 spare houses,
            0x0049C670, the shroud frame table 0x007AC3BC, the
            3x3Refinery foundation, the waypoint deficiency fill, the
            observer branches, colour scheme list (index inferred).
      - [ ] PowerBook run of phase4-load with RA2_START_CHECK (the env
            vars need a Mac-side equivalent, e.g. options.cfg).

## Phase 5

Done 2026-12-02 (m5.10, docs/milestones/m5.10): playable under the owner's
criterion. The open items below stay for later passes. CRC-only differences
belong to phase D.

### m5.1 Logic loop, events, selection, missions

- [x] Game::MainLoop 0x0053FBD0 in the exe's order (Conquer.cpp): input
      and mouse keys, Render, LogicClass::AI (0x0053D890), Queue_AI
      (0x00623770), Call_Back, Frame++ (not after an EXIT event), the
      frame timer wait. Host logic time per frame in the "Logic:" line.
- [x] LogicClass (Logic.cpp) with m5.6's Triggers_AI, Teams_AI and
      House_Triggers_AI at the exe's steps (merge), m5.3's
      Logic_Combat_AI, and the weak hooks Logic_Factories_AI (m5.4),
      Logic_Houses_AI (m5.5), Logic_Tiberium_AI;
      Detach_All with Register_Detach_Hook; the unique ID table
      (Abstract.cpp) and TargetClass (Target.cpp).
- [x] EventClass (Event.cpp, 0x6F bytes, 46 types) and the queues
      (Queue.cpp: OutList 128, DoList 0x4000, MegaMission ring 256):
      Execute for MEGAMISSION, IDLE, SCATTER, DEPLOY, SELL, OPTIONS,
      GAMESPEED, EXIT; PLACE/PRODUCE/SUSPEND/ABANDON logged for m5.4.
- [x] MissionClass state machine (Mission.cpp): Queue/Commence/AI/
      Assign(Force)/Override/Restore, MissionControl from rules.ini; the
      Guard/Area Guard handlers of foot objects, units, infantry and
      buildings with their Scen.Random draws; RadioClass basics.
- [x] Object/Techno/Unit/Infantry/Building AI chain with Commence;
      TerrainClass::AI (ore mines' animation draw); only ore-mine
      terrain in the logic list (0x005D3890's test).
- [x] Selection and orders: mouse buttons in the keyboard queue,
      Object_At, Click_Cell, Decide_Action, Left_Release (select,
      Shift toggle, orders through Active_Click_With and
      Player_Assign_Mission), band box, right click unselects; S/X/D
      command keys (IDLE, SCATTER, DEPLOY). Host autotest
      tests/autotest/phase5-logic.txt passes.
- [x] Reference sync hash: tools/ra2ref_crc.sh (tools/ra2ref-peek/
      ra2crc.c, breakpoint at 0x00540676), RA2_CRC_LOG in the port,
      tools/compare_crc.py, tests/autotest/phase5-crc.txt.
- [x] First divergence against the reference (MP06T2, seed 0x004FC0DF,
      600 idle frames; docs/findings.md "Logic loop, events and CRC
      (m5.1)"): frame 0. Fixed: BuildingClass::Sort_Y (0x00445380, the
      corner). Left: one ground-layer tie group (4 computer infantry vs.
      a tree at the same X+Y; the exe puts the infantry first, cause not
      found), from frame 2 the computer MCV turning to deploy (m5.5's
      AI_House_Deploys_Base), and the random state (the exe draws 5-6 a
      frame at rest, the port 2; the pre-game draws differ: house AI,
      crates, Tiberium growth unported).
- [ ] The tie group above: find where the exe submits the start
      infantry to the ground layer (or re-sorts it) so that they end up
      ahead of equal terrain.
- [ ] Unported here: the formation spread of equal MEGAMISSIONs
      (0x00629290), the planning mode, the response voices, the move
      flash anim, the action cursors and the selection brackets, the
      type selection, the beacons, Mouse_Left_Held's band threshold (the
      port uses 4 pixels), CoordsToCell's exact probe (simplified per
      level), the cloak/shroud tests of Object_At, the harvester
      cases of IDLE, the infantry deployers (0x00507F70), the AI MCV's
      deploy decision (m5.5 stub), a fallen tree's removal.
- [ ] Unique IDs: the port's cells consume IDs as the exe's do, but the
      port allocates cells differently, so the IDs of objects differ from
      the exe's (only matters for saves and the network, Phase 10).
- [x] (Obsolete: m5.1 merged ad2e045, Retro68 builds run on the
      PowerBook since m5.) Retro68 link of the worktree not checked (no SDL submodule in the
      worktree): the changed files compile without warnings with the
      build-german-debug flags; the weak hooks must link under Elf2Mac.
- [x] PowerBook: the logic time per frame (2026-11-30: 5–6 ms, after the
      frame-rate pass 0.5–0.7 ms; docs/milestones/m5).
- [ ] PowerBook: selection and a move order by hand.
### m5.2 Movement

- [x] FootClass movement fields, Assign_Destination, Current_Speed,
      Mission_Move, Per_Cell_Process, Can_Enter_Cell/Check_Level, Mark,
      the +0x122 neighbour counts, FootClass::AI (TechnoClass::AI, the
      locomotor, then the class firing), the m5.1/m5.6 hooks
      (Assign_Destination_Cell, Is_Locomotor_Moving, Clear_Navigation,
      Detach) (RA2/Foot.cpp).
- [x] LocomotionClass interface in ILocomotion slot order,
      Create_Locomotor; DriveLocomotionClass (tracks, turns, speed,
      acceleration, slopes in Floor_Height) and WalkLocomotionClass
      (spots, Fast_ArcTan2 table built as the exe does); Unit and
      Infantry Can_Enter_Cell, occupation bits, Rotation_AI, walk
      sequences and Shape_Number.
- [x] Path finder (AStar.cpp: hierarchical search, cell A*, straightening)
      and the movement zones (MapZones.cpp), built after the scenario load.
- [x] tests/autotest/phase5-move.txt (MP06T2, seed 0x00347ACE, three
      orders through the MEGAMISSION path, RA2_MOVE_TRACE=1); host vs
      ra2ref: MTNK 0 of 137 frames different, E1 0 of 197, order 3 same
      length and arrival, different tie (docs/findings.md).
- [ ] Order 3 tie: check the A* against the reference with the exact
      reference state (other units' +0x122 counts) in a scripted run, or
      record a new reference order in an undisturbed game.
- [ ] Per-frame CRC of a scripted move against ra2ref
      (tools/ra2ref_crc.sh, RA2_CRC_LOG).
- [ ] Locomotors: Hover, Ship, Mech, Fly, Jumpjet, Rocket, Teleport,
      Tunnel, DropPod (stubs that log "unported").
- [ ] Drive: ramp/tilt matrices in Draw_Matrix/Shadow_Matrix and in
      Objdraw (ramp 0 hard-coded), crates, gates, tubes, trains, scatter,
      crushing walls, shimmer; Unit Can_Enter_Cell's gate/tube/building
      kinds/cloak cases; UnitClass::Assign_Destination beyond the MTNK
      path; Per_Cell_Process deploy/NextMission/wall crush.
- [ ] Walk: tubes, scatter, gates, crates, cloak, attack-in-the-way,
      the scold sound; Do_Action idle/wet/air sequences; drowning.
- [ ] Path finder: Mark_Mode_Cells 0x004285D0, the probe flood 0x00565EB0
      (Adjust_Hierarchy), bridge and tunnel zone connections
      0x0054FDA0/0x00564B60, zone updates 0x0054FB20/0x00566340, threat
      0x0054E3A0/0x00567D20; UpdatePathfinding's NearByLocation 0x005502E0,
      train followers, teams, AI fallback.
- [ ] Scatter (Unit 0x007072D0, Infantry 0x00504120) for m5.1's SCATTER
      event; blocked waiting/scatter logic; the 64-frame scatter test.
- [ ] Move sounds (AudioController +0x43C), the tiberium damage, the
      parasite in FootClass::AI; FootClass::Limbo beyond the +0x122
      counts (the port has no Limbo chain; Combat_Remove calls
      Limbo_Movement).
- [x] Current_Speed's veteran factor (VeteranSpeed, 0839055).
- [ ] PowerBook: phase5-move (logic time per frame, Find_Path time, the
      voxel cache size logged with "Move: … arrived").

### m5.3 Combat

- [x] Modify_Damage, Explosion_Damage (ground objects), Combat_Anim,
      ballistic helpers, Fast_Atan2 (table from RA2Voxel.dat) and
      Fast_Acos (RA2/Combat.cpp); x86 oracle test of Modify_Damage
      (tools/x86oracle/test_modify_damage.py, 20000 of 20000).
- [x] The game's rounding toward zero (x87 0x0E7F) for the combat frame
      (Combat_Chop) and the combat files' compile flags.
- [x] TechnoClass weapons and firing: Get_Weapon, Select_Weapon (ground),
      In_Range, Can_Fire, Get_ROF, Fire_Coord, Fire_At, Combat_AI; Unit
      turret and facing check; Infantry and Building firing.
- [x] Take_Damage chain (Object, Techno, Infantry) and the deaths
      (Explosion=/DestroyAnim=, InfDeath anims), removal through
      Combat_Remove.
- [x] BulletClass (straight, arcing, Inviso; pooled) and AnimClass
      (pooled; drawing in the layer pass).
- [x] Temporary harness RA2_COMBAT_TEST (1 / fight, RA2_COMBAT_FROM,
      RA2_COMBAT_TARGET) and tests/autotest/phase5-combat.txt.
- [x] m5.1 hand-over (merge): bullets and anims run in LogicClass::AI's
      objects loop, TechnoClass::AI calls Combat_AI, Logic_Combat_AI keeps
      the deferred deletes and the test harness; one Frame (0x00A40D2C);
      one TarCom/Assign_Target (m5.1's, with the active/strength check);
      one Detach(target, all) for bullets and anims too. The combat now
      runs in every game, not only under RA2_COMBAT_TEST.
- [ ] Combat_Remove/Combat_Detach → UnInit and Detach_All
      (AnnounceExpiredPointer, Logic.cpp).
- [x] Particle systems (finishing pass, RA2/Particle.cpp): Smoke, Gas,
      Fire, Spark behaviours with their damage, the warhead's Particle=,
      UseFireParticles/UseSparkParticles, the damage smoke below
      ConditionYellow, DestroyParticleSystems=; drawn in the air layer.
- [ ] Particles, the rest: Railgun behaviour, the spark spotlight and
      the systems' lights, gas/smoke bounces off terrain, bridges and
      buildings, NaturalParticleSystem=, DamageSmokeOffset=, the voxel
      anims' AttachedSystem=, EBolt sparks.
- [x] Infantry death sequences DIE1/DIE2 (finishing pass): the soldier
      leaves logic and targeting at once and plays Die1/Die2
      (Infantry_Dying_AI) before he goes.
- [ ] Infantry fire sequences (FireUp frame wait, prone fire): still
      fire without waiting for the fire frame.
- [x] (Superseded: the spike is the exe's own logic; see the frame-4409
      items.) Path retry spike (G3 frame rate): when an MCV deploys, its new
      building blocks a hierarchy corridor (subzones are not recalculated,
      0x0054FB20 / 0x00566340 / 0x00565EB0 unported), and one Find_Path
      runs 5 regular A* passes plus Find_Path_Unconfined: 30 ms on the
      host at frame 26 in phase5-combat with RA2_SEED 1, 0x12345678,
      0x7FFFFFFF and 0x00A40D40 (3 ms with the default seed). Port the
      subzone update on placement before Phase 8.
      Correction (combat pass): buildings do not change passability
      (0x00478F40) and the frame-26 failures happen in the exe too; the
      spike is the exe's logic (5.3 ms host, ~85 ms G3 estimate). Only a
      cheaper search helps; RecalculateSubZones (0x00566340) stays
      unported until terrain changes (walls, bridges) need it.
- [ ] Obstacle attack (Foot_Attack_Obstacle, 0x004A3B14): pick the cell
      object like 0x00471830 (point pick) instead of the first techno,
      and restore the mission/NavCom/TarCom afterwards (0x006CD880,
      0x004C7B00) once units have Mission_Attack.
- [ ] Big move orders on the G3: phase5-sov01-play frame 4409 still
      costs 13 ms on the host at -O2 (~0.2 s G3) for the exe's 69
      searches; measure on the PowerBook and, if needed, speed up
      Find_Path_Regular's heap and Find_Hierarchical (same results).
- Seed sweep (finishing pass): phase5-fight and phase5-combat pass with
  RA2_SEED 0x01D1B1A1, 1, 0x12345678, 0x7FFFFFFF, 0x00A40D40; per seed
  1–10 infantry deaths through Die1/Die2, 1–4 damage smoke systems,
  6–24 particles at most, 131–212 us logic per frame on the host.
- [x] Building destruction 0x0043E270: survivors (Spawn_Survivors) and
      the DestroyParticleSystems= system (finishing pass).
- [ ] Building destruction, the rest: rubble (dead building types),
      smudges, the per-cell anims and their draws, +0x5B0 no-survivor
      flag; Sparky fire anims, the damaged-frame anims.
- [x] Debris draws (DebrisTypes turns, DebrisAnims=, MetallicDebris=);
      the anims are made (finishing pass).
- [ ] VoxelAnimClass (0x0070C800): the TIRE voxel debris pieces
      (their draws are taken, nothing is shown).
- [x] EBolt (Tesla) and LaserDraw (Prism) looks (RA2/Ebolt.cpp,
      finishing pass; jag points and colours approximated).
- [ ] Wave (sonic: the dolphin's SonicZap, its AmbientDamage along the
      wave).
- [ ] ROT homing missiles (course steering 0x0045F8FF.., today a perfect
      chase), cliff/wall/bridge impact (Impact_Check 0x00461C10),
      aircraft targets.
- [x] Translucent blits (Object_Blit 25/50/75 %; anims and particles).
- [ ] The anim's own convert (+0xBC), AltPalette.
- [x] House firepower/ROF/armour multipliers (Set_IQ's handicap,
      Armor_Multiplier) and VeteranAbilities/EliteAbilities, veterancy
      from kills (finishing pass).
- [ ] Veterancy: the rank pips (promotion sound/EVA done in bbbb849); the
      transport's share (+0x23C); SELF_HEAL, SENSORS, CRUSHER abilities.
- [ ] For the final phase (frame-for-frame identity, same CRC; moved
      out of Phase 5 by the owner): the A* tie order of the third
      scripted move (Mark_Mode_Cells 0x004285D0, probe flood
      0x00565EB0); the particles' exact Random order (the gas/smoke
      drift draws, the debris VoxelAnims' own draws, the fire spread
      table 0x00AF91E4); the order of the debris and death draws against
      the exe's ReceiveDamage; ra2crc's VOL/HP lines on the port side
      (Queue.cpp Sync_Hash_Log) and the fight script against ra2ref.
- [x] Positional sounds (PlayAt 0x00713E60) for Report=, StartSound
      (bbbb849).
- [ ] ra2ref: the seed of a combat run (winedbg hung on attach this
      time) and per-shot Strength reads for more weapon pairs; check the
      dark green specks of the TWLT070/S_BANG explosions against the
      reference (probably the missing translucency).
- [x] PowerBook: the combat harness fight, logic time per frame
      (2026-11-30: phase5-combat passes, 28.6 ms per frame = 35 fps at
      640x480, 800x600 24 fps).

### m5.6 Triggers, teams, campaign start

- [x] Map readers: [Tags], [Triggers]/[Events]/[Actions], [TeamTypes],
      [ScriptTypes], [TaskForces], [AITriggerTypes] (+ Enable), [CellTags];
      tags on units, infantry, buildings, aircraft and cells (Tag.cpp,
      Trigger*.cpp, TEvent.cpp, TAction.cpp, Team*.cpp, Script.cpp,
      TaskForce.cpp, AITriggerType.cpp).
- [x] Trigger engine per frame (logic, map and house tags; persistence;
      deferred tag/trigger deletes); about 40 action kinds, the rest
      logged once per kind.
- [x] Teams: Create_One_Of, recruit, members, script lines 3-7, 11, 12,
      17, 18, 24-27, 29, 38-40 (move, guard, waypoints, jump, loop, change
      script/team, variables); Assign_Mission and Assign_Destination(_Cell)
      in Techno.h (no-ops until m5.1/m5.2 fill them).
- [x] Campaign start: faction choice → Start_Scenario (Init_Random, the
      difficulty table), MISSION.INI (UIName, briefing text, loading
      screen names), the map's [Houses], the [Basic] Player house, the
      view on HomeCell (0x0065CDD0); the credits tab shows the player's
      Balance.
- [x] Autotests phase5-all01.txt, phase5-sov01.txt (host).
- [x] m5.1 hand-over (merge): Triggers_AI and Teams_AI in LogicClass::AI
      (steps 2 and 7), House_Triggers_AI at step 15 (the house AI),
      Delete_Expired_Triggers (0x006ECF10) after MainLoop's wait, one
      Frame++ in MainLoop; Assign_Destination unified with m5.1's,
      Assign_Destination_Cell kept; the object's tag is dropped in
      ObjectClass::Detach; TechnoClass::Select springs event 0x21.
- [ ] The other object events through TagClass::Spring: attacked and
      destroyed (ObjectClass::Take_Damage, m5.3's path), entered, spied,
      captured ... (m5.2/m5.4/m5.5 paths).
- [ ] Unported actions (each logs once): speech (VoxClass), radar movies
      (100), ambient sounds (99), bridges (63), crates (108), messages
      (MessageListClass; action 11 text only logged), radar events (55),
      superweapons, AI triggers' team creation (AITriggerType conditions),
      Do_Reinforcements uses a spiral placement instead of 0x0063A050
      (no transports, no paradrop: SOV01's paratroopers missing).
- [ ] Teams: zone gathering (regroup), transports/loading, the movement
      zone of Process_Task_Force (stays 9), script actions that need the
      object AI (attack, hunt, deploy ... stay on their line).
- [ ] Campaign loading screen (0x00535BF0 campaign half, palettes
      0x006F24A0: LS640/LS800 background, LoadBrief text), intro/brief
      movies ([Basic] Intro=), the 0x004B5A70 byte 0x00855A90
      (AltHomeCell), 0x0068B410.
- [ ] Lamp-post light sources (BuildingLightClass): the reference's
      ALL01/SOV01 terrain is tinted by them; the screen match is low
      (ALL01 37 %, SOV01 13 % of the tactical area) although the views
      coincide. The statue (ALL01) draws with the wrong palette.
- [ ] SOV01 start view 19 px north of the reference's (ALL01 exact):
      check TacticalClass::Clamp_Position / the floor height of the home
      cell (ramps).
- [ ] Pre-existing (found here): Load_Alloc_Data allocates with
      operator new, ObjectTypeClass frees with delete[] (ASan
      alloc-dealloc-mismatch on the second scenario start).
- [x] ra2ref trigger order: RA2CRC_TRIGGERS (3f663f5); same order to
      frame 1500 in ALL01 and 570 in SOV01 (m5.10).
- [x] PowerBook: phase5-all01 passes (2026-11-30, same start view).
- [x] PowerBook: phase5-sov01-play passes, 4.1 ms logic per frame (m5.10;
      no separate trigger time).
- [x] Campaign finishing pass (2026-12-01, host): paradrop teams
      (Drop_Passenger), cell tags (event 1), team move/deploy (script
      9), Who_Can_Build owner bits, the production queue (Place_Object
      abandons with -1), high bridges (Cell_Place_Bridge, ZoneConnections,
      Zone_Cell, Bridge_Exit_Cell), a player's order frees a foot from
      its team; scripted player RA2_PLAY (CampaignPlay.cpp); autotests
      phase5-sov01-play.txt (start to "VICTORY!", Do_Win) and
      phase5-all01-play.txt (Objective 1, "Mission Failed", Do_Lose).
- [ ] Merge with skirmish-ai's FootClass Attack/Hunt (24a7d04): then drop
      the harness's `destroy` from both plays and let the conscripts and
      Tanya (C4 on ships) do it.
- [x] Campaign win/lose flow (pass 2, 980af74..63c9b6e): Do_Win's MapSel
      (0x0058F510, MAPSEL.INI first link) starts the next mission
      (SOV01 -> SOV02 from MAPS02.MIX, ALL01 -> ALL02), Do_Lose's
      "Diesen Einsatz wiederholen?" box restarts the mission; the
      CD-less MIX branch mounts every MAPS*/MOVIES*.MIX; the rules
      caches re-read on the second Start_Scenario (ASan UAF fixed).
- [x] Campaign score after a won mission (pass 3, 1d3f83d): 0x0069A650
      / dialog 0x103 with par and mission time, ranking texts, kills,
      side art and animation (phase5-all01-win: score, Continue, ALL02).
      MAPSEL has no choice screen in 1.006 (0x0058F900 takes the first
      link, as the port).
- [x] Second mission on the PowerBook (campaign memory): ALL01 → score
      → ALL02 died loading ALL02 (GENERIC.MIX kept beside SNOW.MIX); the
      port drops GENERIC.MIX for snow; phase5-all01-win and
      phase5-sov01-play pass on the PowerBook (free memory per step in
      docs/findings.md "Campaign memory").
- [ ] PowerBook memory after a mission change: the largest free block is
      3.4 MB in SOV02 (fragmentation after the score and the reload);
      check longer second missions and Phase 6's movie buffers.
- [ ] Win/lose rest (score sound a7274e6, win/lose/briefing/PreMapSelect
      movies 2be92ce done): the score's kills from the house's KilledX trackers
      (+0x2288..+0x3AA0) instead of Victory.Kills.
- [x] Trigger actions 63 (bridges fall), 14, 41, 88, 100 (a no-op in the
      exe), 108, 113, 114, 115; team script actions 1, 19, 46 (pass 2).
- [x] Actions 99/116 (ambient sounds, bbbb849; the building/terrain
      branch is an m6.3 follow-up).
- [x] Bridges: destroyed (0x00569090 high decks, connections broken
      0x005501A0) and repaired by an engineer in the hut (0x00555A60,
      0x00550230, 0x00566F90), the zones rebuilt (pass 2).
- [ ] Bridges: tunnels in ZoneConnections, the fallback 0x005653C0,
      the owner cell +0x2C, low bridges (0x0055DCA0, 0x0055EDB0,
      0x00561340, marks 0x00568B00), the falling pieces and broken ramp
      tiles (0x005510A0, 0x00550EB0).
- [x] Reinforcements with transports (pass 3, 759cf5c): Create_Group
      0x00639DA0, Place_Group 0x0063A050, script actions 8 and 37, the
      map's local variables; ALL01 "Transport Retreat 1/2" at 993 and 0
      as in the reference.
- [x] Frame-0 triggers one frame late in the ref (pass 3, fd0ccbd): a
      volatile tag that fires leaves the logic/map lists at once, the
      next tag is skipped that frame (SOV01 Lock Input, Start Ambients
      2/5, Panic Fat; ALL01 Mission Start 2/3 now as in the ref).
- [ ] SOV01 "Iwo Jima Sound" (event 32 on CAWASH19 for Other3, ref 744):
      the "Occupy Memorial" conscript stops at 93,120 because a CIV2
      stands in its waypoint cell 94,120; the port's walker re-searches
      every frame (Is_Moving stays true), so Coordinate_Move never idles
      it and the team never reaches line 1 (action 46 on type 209 =
      occupy the memorial, the map makes it CanBeOccupied). Needs the
      blocked-destination stop of the walker (movement/path stream) and
      garrisoning (infantry entering an occupiable building, not
      ported).
- [ ] SOV01 Unlock Input 1/2, Enable Objective 1 23 frames early (port
      907/967/1087, ref 930/990/1110): the paratrooper teams start line 1
      (move) at 661 in both; the walk to the cell tag 105,131 is 23
      frames shorter in the port. Candidates: the team gathering of
      0x006BA1A0's first loop (IsInitiated +0x579 set only for the first
      member in TeamClass::Add 0x006B8CC0, the zone recalculated by
      0x006B9610 each AI while the team moves, 0x006BA600), not ported;
      or the walk itself. Needs a position trace from ra2ref.
- [x] Death tag events (0x006CED90/0x00707ED0: 6, 4, 7, 48, 29) and the
      damage-level events 0x26..0x2C of 0x005D3D20 (pass 2).
- [x] SOV01 play: the 31.7/34 ms host frame located (pass 2): frame 4409,
      the move order of ~50 conscripts, 70 path searches (20 immediate
      re-searches after a moving block, as 0x004C3000 in the exe), 81810
      nodes; heap keys and test order: -16 % at -O2, same searches.
- [ ] The frame-4409 path stall on the PowerBook: measured 2026-12-02,
      457 ms logic in that one frame (phase5-sov01-play, df9eba3+); a compact
      per-cell search table (flags, level, zone, visited) for
      Find_Path_Regular, or the owner's decision on spreading searches.
- [ ] A conscript re-searches a 2-step path (93,120 -> 94,120) every
      frame in SOV01-play from about frame 4400 (blocked destination,
      NearByLocation 0x005502E0 / Scatter_Content not ported?).
- [ ] Final phase (frame identity, not chased in this pass): RA2CRC_INPUT
      per-frame CRC of the plays against ra2ref; the trigger frames
      (port: SOV01 paradrop 150, "Con Yard Exists" 776, "Unlock Input 1"
      907) and the team zone gathering (0x006BA600) unchecked against the
      reference; ra2ref was busy for this stream.

### m5.4 Production and economy

- [x] FactoryClass (stages, rate, money per stage, suspend/abandon),
      TimeToBuild, Cost_Of, Refund, Can_Build with prerequisites and
      limits; HouseClass production (Begin_Production, Place_Object,
      Available_Money, Spend_Money, Recalc_Power).
- [x] Events PRODUCE, SUSPEND, ABANDON, PLACE and SELL (Sell_Back) routed;
      Logic_Factories_AI, Logic_Tiberium_AI, Terrain_Spread_Tiberium.
- [x] Building buildup (DemandLoadBuildup), Mission_Construction,
      Grand_Opening, Exit_Object; MCV deploy (Mission_Unload,
      Try_To_Deploy).
- [x] Sidebar cameos, clock (50 % blitters), ready/hold texts, placement
      click; power bar shares (drain/output order fixed).
- [x] Tiberium growth/spread heaps and their Random draws.
- [x] ra2crc PROD line; power plant stage timing and money equal to the
      reference (V); tests/autotest/phase5-build.txt.
- [ ] Barracks and infantry timing against the reference (ra2crc cannot
      re-attach; needs a fresh reference session per measurement).
- [x] Placement foundation cursor (green/red cells): m5.8.
- [x] Units leaving a factory drive to the exit cell with m5.2
      Assign_Destination; harvester Mission_Harvest movement, refinery
      dock and unloading, ore value: m5.8.
- [x] Survivors on sell; repair; EVA voices (logged, speech Phase 6):
      m5.8.
- [ ] Place_Tiberium overlay object; Tiberium frame-0 draws (pre-game
      draws differ); AI production draws (m5.5).
- [ ] RA2_PROD_TEST harness to remove once AI and input cover the path.
- [x] PowerBook: production frame time (2026-11-30: phase5-build 24.8 ms
      per frame after RedrawSidebar replaced the full redraw).

### m5.5 Skirmish AI

- [x] HouseClass::AI (0x004E4110) in exe order: anger decay, AutoBase,
      team timer (Set_IQ TeamDelays), house triggers, Expert_AI timer,
      AI_Building/Unit/Infantry/Aircraft with their draws; Logic_Houses_AI.
- [x] [AI]/[IQ]/[General] AI rules; skirmish IQ (MaxIQLevels,
      CompEasyBonus); AIBuildThis.
- [x] AI MCV: Mission_Hunt deploy, Deploy_Spot_Check, deploy continues in
      Per_Cell_Process; Plan_Base (0x004EF890) with draws equal to ra2ref
      (V), Gather_Units, the AI factory (0x0044B480) and placement.
- [x] AITriggerTypes: Is_Valid (partial), Suggested_Teams weights,
      Create_One_Of; tests/autotest/phase5-ai.txt.
- [x] AI team script actions 0, 0x31, 0x35, 0x36, 0x3A (simplified
      Greatest_Threat and NearByLocation); Stray/RelaxedStray; a member
      whose path fails leaves its team; recruit flags default 1.
- [ ] Greatest_Threat (vtable +0x36C) with threat values and zones;
      Coordinate_Attack 0x006B9BB0 exact; script actions 43, 47 and 57;
      the regroup at the team zone (+0x579). Closed (audit 2026-12-02):
      actions 46 (eefee91) and 55 (d413a62), the transport lines
      (Team.cpp Script_Unload).
- [ ] Why five of eight conscripts fail to path out of the AI base
      (boxed in by the simplified placement, or the m5.2 path finder).
- [x] Placement search: the ring search replaced by the exe's 0x004F03C0
      (77a8d48); PlacementDelay retry since 5096a43. Rest under "AI
      placement, rest".
- [x] Defense chooser 0x004F1190 with the defense values 0x0045EAA0
      (finishing pass, skirmish-ai).
- [ ] Walls: the reference builds NAWALL from frame 3144 (where the port
      builds its first NALASR); AIPickWallDefensePercent's reader not
      found yet. Upgrade nodes; rebuild of lost nodes checked.
- [x] Raise_Money 0x004E90F0, Fire_Sale, All_To_Hunt, Expert_AI
      urgencies acted on (finishing pass; production abandon and upgrades
      not ported).
- [ ] Repair/sell if cheap (IQRepairSell), superweapon AI (IQSuperWeapons).
- [ ] The AI's FLAKT infantry (reference 3676, 4004, 4168): the port
      makes none in the first 9000 frames.
- [x] Trigger conditions 2, 3, 5, 6, 7 and UseMinDefenseRule (AI
      attack pass, d413a62).
- [ ] [Easy]/[Normal]/[Difficult] multipliers: Set_IQ assigns them
      (0839055), but only ROF and Firepower are used; Groundspeed,
      Airspeed, Armor, Cost, BuildTime, RepairDelay, BuildDelay are read
      nowhere (House.h's "not ported" comment is stale for the rest).
- [x] Frame 26: the AI's start units go to Mission_Move and back to
      Area Guard (idle mode 0x006FD630 by IQ), as the reference. Their
      gather cell differs (NearByLocation simplified in Gather_Units).
- [x] Build order against the reference (seed 0x0017F21C, 9000 frames):
      equal to the frame through the second harvester (3190); afterwards
      walls and FLAKT are missing and radar/power/Tesla/tech come earlier
      (docs/findings.md "Skirmish AI: income, defenses, combat").
- [x] A whole game: tests/autotest/phase5-ai-game.txt (passive player
      defeated at frame 11319, host).
- [ ] Foot threat scan with the exe's threat values, zones and
      Greatest_Threat (port: nearest enemy, armed at half distance).
- [x] Teams no longer wait forever for members that cannot reach the
      gather cell (gather cell in the leader's zone, unreachable members
      leave), phase5-ai checks any team and any attack;
      tools/ai_seeds.sh (five fixed seeds) for the AI's distribution.
- [x] Second harvester never unloaded: the factory stayed its radio
      contact; HELLO's busy case (0x00636A50) ported (b58ced3).
- [x] AI attack teams stuck at the gather cell: Check_Level (0x004C8730)
      was a stub, units fell off MP06T2's bridge deck into the lowland
      zone (92c670c); the close-enough stop of Start_Of_Move and wall
      damage (DamageWall 0x00475FE0) keep teams from waiting at a taken
      cell or a wall (docs/findings.md "Attack teams stuck at the gather
      cell"). Seeds: 3 of 5 win within 20 minutes (4 with Check_Level
      alone); gather cells equal ra2ref's for 0x017E9022.
- [x] Teams that can never fill ('Soviet Navy Hunters' on a land map):
      the trigger's zone test 0x0041E130 and task force prerequisites
      0x004F3630 ported, TeamType MovementZone via 0x0056A900.
- [x] AI attack pass (d413a62 and the e3e48a2; docs/findings.md
      "Skirmish AI attack pass"): script action 11 never completes
      (0x006BBBB0), team centre every frame, team leader by
      LeadershipRating, action 0x37 (Iron Curtain), blocker scatter
      (0x00476920, partial), the exe's power plant choice. 'Soviet Base
      Defense Infantry' is made once; the Iron Curtain team forms and
      fires. Seeds: 5 of 5 win with d413a62, 3 of 5 after the
      (faithful) power plant fix.
- [x] Skirmish AI loses its fights where the reference wins (seed
      0x017E9022): a dying object's Combat_Detach cut the cell occupier
      list (ObjectClass::Detach clears a Next pointing at it), so a GI
      behind it was untouchable and became elite. Combat_Detach keeps
      the links of an object still down. Defeat at 13725 (reference
      ~16320). docs/findings.md "AI base area and the occupier list".
- [x] AI harvester livelock (seed 0x01D1B1A1 from frame ~31000): the
      blocking logic matches the exe; the port's simplified placement put
      NAPOWR into the harvesters' lane. AI placement 0x004F03C0 and the
      base area (0x004510D0 / 0x004513B0, CellClass +0xDC, HouseClass
      +0x5614) reconstructed; unloads continue to the end of the game.
      Seeds: 5 of 5 win within 20 minutes.
- [ ] AI placement, rest: the war factory and refinery cells on seed
      0x017E9022 still differ from ra2ref (27,65 / 37,78 vs. 42,70 /
      40,78); 0x005686B0's InLocalRadar (port: usable area), the base
      bounding box (+0x5644) and the defense coverage map (+0x15F44,
      0x004F02E0; port: Defense_Coverage sums), save/load of the base
      area. Greatest_Threat / Evaluate_Object (0x006C6530 / 0x006C5570 /
      0x006D7550) remain simplified (Threat_Scan).
- [ ] AI build order: the defense slot after the war factory builds
      NALASR/TESLA where the reference builds walls after NATECH (wall
      planning 0x004F5D30, walls as overlays), which delays NATECH and
      NAIRON by ~4000 frames; NAYARD node (0x004F2350); the `house
      +0x15F88` term of the power check.
- [ ] Walls, rest of DamageWall: the zone updates (ResetZones
      0x0054FB20, RecalculateSubZones 0x00566340), the neighbours' wall
      frames 0x00475960, +0x122 counts for walls; Scatter (0x00476920)
      at the jump-track site of Start_Of_Move; the AI's NAWALL building
      (29 by frame 16000 in ra2ref, seed 0x017E9022).
- [x] Guard scans in the campaign (agent G, 2026-12-03): the port gate
      is gone; target acquisition is TechnoClass::AI's targeting timer
      as in game.exe (0x006C7AC0, docs/findings.md "Phase 7 m7.4:
      auto-targeting"); 0x00503E00 is the infantry idle animation, not a
      look.
- [ ] Auto-targeting rest: Evaluate_Object 0x006C5570 (the threat score;
      the port takes the nearest candidate), DistributedFire (+0x5CF),
      the damage estimate in 0x006D46D0, vtable +0x450/+0x458 (mission
      0x1D), the BalloonHover case of 0x006D4180.
- [x] Flak against jumpjets (SOV07, 2026-12-06): Inviso shots appear
      at the target's Coord with zero velocity and BulletClass::AI
      detonates shots slower than 8 leptons/frame; the port let them
      fall to 2 levels above the floor. FlakScatter of Inviso shots
      ported (Move_To 0x004616B0). docs/findings.md "Flak against
      jumpjets".
- [ ] Phase 7 plays not passing on the host before this change either
      (checked with the build of b9f2089, 2026-12-06): phase7-sov05-win
      (frame 9933 "Player Near Tower" did not fire) and
      phase5-airattack (its waits name the unique IDs 1017809/1017810;
      the run gives 1017817/1017818, the attack itself works).
- [ ] Bullet rest: the Inviso line obstacle test (0x00569FB0), the
      Inaccurate+Arcing+FlakScatter scatter of Fire_At (0x006CAE16),
      the shooter-moving inaccuracy (0x006CAD04), Move_To's target point
      is Center_Coord (+0x58→+0x48) where the port takes Target_Coord
      (differs for buildings).
- [ ] Building power test before firing (BuildingClass Can_Fire
      0x004443B0, vtable +0x30C 0x00450360): an unpowered Tesla coil
      fires in the port.
- [ ] Flak against jumpjets (SOV07): FlakProj shells (AA, Inaccurate,
      FlakScatter) burst ~330 leptons below a hovering rocketeer, so the
      air pass of Explosion_Damage (m7.4, 0x0047E2C0) never reaches it;
      trace the bullet's flight and detonation against air targets
      (BulletClass AI, FlakScatter) and the jumpjet's
      height.
- [x] Building power test before firing (BuildingClass Can_Fire
      0x004443B0, vtable +0x30C 0x00450360; ALL05 agent).
- [ ] Loaddlg.cpp's delete question calls the C library's swprintf with
      the 16-bit wchar_t (Sidebar.cpp's queue count crashed the same way;
      use Wide_Format).
- [ ] AI economy and army: compare money and production with ra2ref
      beyond frame 3200 (walls, FLAKT).
- [ ] Incremental zone update on placement/removal (ResetZones
      0x0054FB20, RecalculateSubZones 0x00566340, flood 0x00565EB0): a
      full rebuild costs ~3 ms per building on the host, not kept.
- [ ] PowerBook: AI frame time.
- [x] AI income (fixed in the finishing pass: placement on flat ground,
      free unit spot, dock zone test; was: after the m5.8 merge, host, seed 0x017E9022: the AI's
      factory-built harvester fills at 45,89 (frame 5319) and stays in
      Mission_Harvest status 2 without a dock: Find_Docking_Bay_Of fails
      on Map_Zone_Reachable(45,89 -> refinery 42,68) although it drove
      there (refinery: powered, BState 1, no radio contact, owned 1). The
      free harvester (42,67, zone reachable) finds no ore (far scan; ore
      ~18 cells away) and idles in guard. Money stays at 14, the build
      order stops after radar (NAYARD next). Zone map update after AI
      placement or the zone test itself (m5.8) to check; RA2_AI_LOG=1
      prints AIHARV lines per AI harvester.

### m5.8 Economy completion

- [x] Harvester: Mission_Harvest, ore search (near/far scan), bales per
      stage, refinery dock by radio, unload with the exe's credits; free
      harvester of a refinery (Grand_Opening FreeUnit).
- [x] Ore cells LAND_TIBERIUM (RecalcAttributes' overlay part).
- [x] Exit_Object: barracks exit coordinate and exit cell, weapons
      factory door and drive out (Mission_Unload), refinery.
- [x] Repair step/delay/cost; sale survivors; PLACE.SHP placement grid;
      EVA stubs (construction complete, unit ready, insufficient funds,
      low power).
- [x] ra2crc HARV line; reference: reactor and refinery timing, 19 frames
      a bale, 1000 credits per unload (V); tests/autotest/phase5-economy.txt.
- [ ] Chrono Miner teleport (needs m5.7's Teleport locomotor; it drives).
- [ ] Subzone updaters (ResetZones, RecalculateSubZones, the retry flood
      0x00565EB0, m5.2): remove AStarClass::Find_Path_Unconfined then.
- [ ] Same-start reference run (the reference's start position follows
      its seed): harvester trip and dock timing side by side; barracks and
      infantry timing.
- [ ] Placement grid: ghost building image, the exe's per-cell tests
      (0x00471660, 0x004718B0), the flag-4 cell list; the port shows a
      cell under infantry green, the reference red (host shot
      m58-s04-grid-near).
- [ ] (Credits count-up done in 8478f4d; its sound 0x00713DB0 open.)
      Low-power effects on defenses;
      EVA_LowPower repeat timer (MessageDelay); AI income bonus
      (Rules +0xFE0); refinery smoke; dock anims; survivors' scatter.
- [ ] Weapons factory exit only checked by reading (no unit built in the
      economy test).
- [x] PowerBook: harvester frames and the grid draw (2026-11-30:
      phase5-economy 24.7 ms per frame = 40 fps).

### m5.9 Superweapons, victory, defeat

- [x] SuperClass (0x0069C730..0x0069EF60): grant, charge (CDTimer), power
      hold, ready voice (EVA stub), Anim_Stage clock, Cameo_Text; the
      house's supers (constructor, Update_Supers_Power/Grant, Place_Special,
      the AI loop); SuperWeaponTypes Action=, Warhead NukeMaker=.
- [x] Sidebar: super cameos in the second strip, clock, ready/hold
      labels; targeting mode (left click fires through EVENT_SPECIAL_PLACE,
      right click cancels).
- [x] Effects: nuke (silo missile up, NukeMaker payload down, detonation),
      Iron Curtain (3x3, IronCurtainDuration, no damage), lightning storm
      (Ion.cpp, deferment, clouds, strikes, debris, exe Random order),
      Chronosphere + ChronoWarp (immediate), paratroopers (0x0063A690:
      infantry in limbo flown in by m5.7's PDPLANE, Paradrop_Reinforcements;
      host: 9 Soviet conscripts, the plane from the north edge drops at
      frame 463). Trigger actions WIN/LOSE, 0x21/0x22 grants, ion storm
      start/stop/strike, 0x43..0x45; script PLAYER_WINS.
- [x] Victory/defeat: Flag_To_Win/Lose/Die/Win_Or_Time, Blowup_All,
      MPlayer_Defeated, the ShortGame/long defeat check, BorrowedTime
      (SavourDelay), the main loop's end (0x0053F840), Do_Win/Do_Lose,
      score dialog 0x108 (MPScore), back to the menu.
- [x] Host autotests tests/autotest/phase5-super.txt (storm),
      phase5-victory.txt; harness RA2_SUPER_TEST=nuke|curtain|storm|chrono|para,
      RA2_SUPER_CHARGE, RA2_VICTORY_TEST=win|lose.
- [x] Reference (V): short-game defeat by selling the yard, score dialog
      values and flow.
- [x] Escape in game: the in-game menu (finishing pass, ui, 3193881):
      EVENT_OPTIONS, Special_Dialog 0x00481850, menu 0xB5, game controls
      0xBBB (speed, scroll rate, detail; applied and saved), the leave
      question 0xB6 (EXIT; DESTRUCT runs Flag_To_Die), the in-game dialog
      frame and button art. (V) 100 % menu and leave question, 99.86 %
      controls. tests/autotest/phase5-ingame-menu.txt.
- [x] After the skirmish score (and after leaving) the port returns to
      the skirmish set-up, as the reference (finishing pass, ui, 3193881).
- [x] Score dialog: the side's picture MPASCRN/MPSSCRN behind it
      (0x006F2A30/0x006F3CD0; finishing pass, ui, 3193881); not compared
      with the reference.
- [ ] Score dialog: the dark panel behind the table, the rows in the
      house colours; time from game frames.
- [ ] In-game menu: Laden/Speichern/Loeschen (the save dialogs and save
      games, Phase 7), the keyboard dialog (0x005DA360), the network
      cases (2, 7..9 of 0x00481850); closed: the sound dialog (643aeba),
      "Neu starten" in a campaign (3193881, a7274e6); PauseGame/ResumeGame (0x0065C040/0x0065C140: the sound
      and the elapsed timer keep running while the menu is open).
- [ ] In-game menu: the disabled buttons' colours (Laden/Loeschen without
      saves) against the reference; PowerBook check of the frame and
      button placement at 640x480 and 800x600.
- [ ] Skirmish set-up after a game: the reference keeps the resolved AI
      country (e.g. Libyen) and colour, the port shows Zufaellig/???
      (96.26 % of the pixels equal).
- [x] Sidebar clock on the PowerBook (RGB555): drawn (PowerBook run
      20261201-202758, phase5-build after 29d2358): s00 fully covered after
      PRODUCE, s01 half swept, s02 plain; the wash's mean colour equals the
      host's (89,143,173 against ra2ref's 88,140,170). The clock starts as
      a full light-blue cover and opens clockwise, so a building in
      production looks like a tinted cameo, not a dial.
- [ ] Nuke: the silo's door animation and the launch delay, the radiation
      site (RadLevel), the down missile's flight time against the reference
      (port: the payload falls from frame 256 to 1068, 812 frames).
- [ ] ChronoWarp: the exe's delayed warp with the Chronosphere anim and
      Limbo_Movement for moving feet; the rules for occupied target cells.
- [ ] Storm: lighting changes, messages, sounds (draws kept), the reveal.
- [x] Campaign end: score, next mission, lose box (2113cf9, 1d3f83d;
      see m5.6 "Win/lose"). HouseWin.cpp's header still says "not
      ported" (stale comment).
- [ ] Upgrades granting supers; Yuri's superweapons (gamemd).
- [ ] Reference: a charge time and a storm or nuke damage run (needs a
      built Weather Controller/silo in the reference; not done).
- [ ] PowerBook: storm and nuke burst frame times.
### m5.7 Locomotors, aircraft, transports

- [x] FlyLocomotionClass; AircraftClass flight, air layer and drawing in
      flight; Pick_Cell_On_Edge; SOV01 paradrop (PDPLANE, parachutes,
      landing) — tests/autotest/phase5-air.txt; against ra2ref: same 4
      planes, same starts, first 19..133 frames per plane identical, 12
      of 22 drops in the same cell and frame, fall 302 frames in both.
- [x] AircraftClass::Mission_Attack, Good_Fire_Location, Cell_Is_Free_For;
      CurleyShuffle — phase5-airattack (host only).
- [x] Jumpjet, Ship, Hover, Teleport, Rocket locomotors; SpawnManager,
      KamikazeControl — phase5-jumpjet/-ship/-hover/-teleport/-rocket.
- [x] Ground transports (Enter, Unload, passengers) and Scatter —
      phase5-transport.
- [ ] PDPLANE paths after ~19 frames: the ref holds planes 1 and 4 for one
      frame (ref 169/170) and turns planes 2 and 3 to other facings after
      the drops start; find why (logic loop skip after a removal?, the
      overfly target cell), then the drop cells 13..22 and the second pass.
- [ ] Attack run against ra2ref (a skirmish airfield and Harrier/Black
      Eagle, or a campaign mission with player aircraft); Kirov (ZEP) flight
      and bombing; Rocketeer/Kirov flight; rocket flight (ra2trace needs
      the rocket locomotor's State/Pitch/Speed +0x40/+0x48/+0x50).
- [ ] Aircraft docking: return to the airfield/helipad (AircraftClass
      Receive_Message 0x00418840, Mission_Enter 0x004193D0), rearm (Ammo,
      ReloadRate), the airfield's radio slots; PassesLeft; Mission_Attack's
      +0x3F0 call and +0x5BD flag; Scatter_At_Target.
- [ ] A moving ship and a hover unit against ra2ref (needs a scenario where
      ships move in the reference, e.g. a naval yard skirmish).
- [ ] Not ported: Teleport states 2..5 (IPiggyback, chrono
      reinforcements), hover sink (+0xE4) and tilt, the
      AircraftTracker (0x00839EA0; rockets can be hit by ground
      explosions), the jumpjet crash path (IsCrashing from the death path,
      0x117C in Unit 0x00709890), jumpjet infantry drawing, 0x0047C200 and
      the zone test 0x0054F8F0, the edge zone lookup in Pick_Cell_On_Edge.
      (Chrono sounds done in bbbb849.)
- [ ] Transports: Infantry Enter_Idle_Mode 0x00503C00 (queued enter),
      RadioClass::Limbo OVER_OUT, passengers die with the transport, the
      enter cursor and buildings as targets (Occupier=, Engineer=), radio
      7/0x15/0x16/0x24, Gunner. (Enter/leave sounds done in bbbb849.)
- [x] Team script action 1 (Attack Waypoint): Script_Attack_Waypoint
      (eefee91), host-verified; ALL01's dreadnoughts/V3 not yet compared
      with ra2ref.
- [ ] Remove the harnesses SpawnTest.cpp (RA2_SPAWN_*), RocketTest.cpp and
      RA2_SHIP_ORDER once production and mouse orders cover these units.
- [ ] Move_Trace reads RA2_MOVE_TRACE with getenv, so the host script's
      `env` and the Mac's settings do not reach it (m5.2's file; RA2GetEnv
      would).
- [ ] Retro68 link clean (2026-11-30). Open: PowerBook frame cost of the paradrop and the attack run
      not measured.

### Phase 5 frame rate

- [x] Profiler zones for the Phase 5 logic, the log and the audio
      service; RA2_FILE_TRACE file open/read log.
- [x] Debug log buffered, async writes on the Mac (was ~4 ms a line).
- [x] Sidebar Add/Recalc: RedrawSidebar instead of a complete redraw.
- [x] Buildup shapes read ahead (RA2PrefetchFile) when production starts.
- [x] Dirty cells stand-in (shroud edges redrawn in rectangles).
- [x] PowerBook before/after at 640x480 and 800x600 (findings "Frame
      rate of the simulation on the G3 (Phase 5)").
- [x] FPS counter top left (show_fps=1, Command-F; 36ffcb2), no
      measurable cost on the PowerBook; shell quit no longer exits before
      the frame totals are logged.
- [ ] Reconstruct the exe's dirty cells and redraw rects (0x006A33F0,
      TacticalClass +0xE0, 0x00ABE5B4) and drop the stand-in.
- [x] Audio service frames of 20-46 ms in combat: cause found in m6.5 (a
      channel's first fill decodes 4 frames at once); table IMA decoder
      a7274e6; the rest is m6.5's Phase 8 item.
- [ ] First-time object art reads while scrolling (60-70 ms frames,
      perf-tactical keys/edge) and for AI buildings (AI placements also
      load buildup shapes; read-ahead covers only factories' Demand_
      Production).
- [ ] tcopy: restore only the rectangles objects were drawn into; doblit:
      skip comparing the unchanged sidebar (prototype: Phase 8
      render_dirty). Tile drawing is memory-bound
      (~31 cycles per pixel).
- [ ] 800x600 is render-bound (tactical 33 ms, blit 15 ms): below 30 fps
      in every scene. 60 fps (skirmish GameSpeed=1) not reachable.
- [ ] Display restore (c24b8f9): verify on the PowerBook that a clean quit,
      a crash (exception handler) and a forced quit followed by
      `machw.py restore-display` all leave 1024x768 and delete
      RA2Display.saved (HDelete).
- [ ] win32_file.c: DeleteFileA uses FSpDelete on the Mac (c2e0be0);
      MoveFileA still falls back to copy + delete after the no-op
      rename(): use FSpRename/HRename (optional, avoids the copy).
- [ ] LdPrgMgr.cpp:218 delete[] of a new'd Palette (ASan
      alloc-dealloc-mismatch, pre-existing; host ASan runs need
      ASAN_OPTIONS=alloc_dealloc_mismatch=0).

### Phase 5 finishing: crates and the multiplayer start (skirmish-start)

- [x] Crates (RA2/Crate.cpp): map crate slots and regeneration timers,
      Place_Random_Crate, Crate_AI in LogicClass::AI, [CrateRules] and
      [Powerups], the start crates of Multiplayer_Start, collecting by
      the Drive and Walk locomotors; goodies Money, Unit, HealBase,
      Reveal, Armor, Speed, Firepower, Veteran (tests/autotest/
      phase5-crate.txt, test aid RA2_CRATE_AT).
- [x] TechnoTypeClass::Trainable defaults to true (0x006D9B40).
- [x] Computer house start: AIHateDelays enemy timer and the
      MultiplayerAICM bonus money (0x0065EA31).
- [ ] Goodies still falling back to money (logged once): Cloak,
      Darkness, Explosion, Napalm, ICBM, Gas, Tiberium, Invulnerability,
      IonStorm, Pod (all weight 0 in rules.ini, so only maps or mods
      that give them a weight reach them; Squad is money in the exe too).
- [ ] Crate collection in the Ship, Hover, Mech and Teleport locomotors.
- [ ] Crate EVA lines (0x00477FD6) and the goodie's message text
      (crate sounds done in bbbb849).
- [ ] Put_Crate_Overlay's IsClearToMove test (simplified), HealBase's
      techno-only restriction, the Scen +0x223C flag in Collect_Crate.
- [ ] Final phase (same CRC from frame 0; docs/findings.md "Crates and
      the multiplayer start"): the pre-game draw order (4 house draws in
      the reference vs. 10 in the port; the "ranged 0 0" facing draw after
      each start unit, 0x005B82B7/0x005B82D6; ore twinkle 255 vs.
      272-275 draws; the extra growth draw from 0x006E9E4C), the
      ground-layer tie group (m5.1 item above), an RNG-sync debug aid
      (RA2_RND_TRACE exists; a reference-aligned compare by caller is
      not automated).

## Phase 7 — Save games and full content

Exit (docs/plan.md): a Windows save loads on the Mac and continues
identically; each campaign completed once. Identical continuation needs
the same per-frame CRC (final phase D); Phase 7 checks that a Windows
save loads with the same objects, houses, triggers and map state and
plays on. Hardware (owner, 2026-12-02): host and QEMU only, no PowerBook.

### m7.1 Save infrastructure

- [x] Format analysis: object stream = CLSID + swizzle ID + Size_Of()
      x86 image + class extras (re/formats/save.md);
      `tools/save_lzo.py`, `tools/save_classes.py` (77 classes, CLSIDs
      and sizes from the vtables), `tools/save_walk.py`.
- [x] `RA2/Persist.h/.cpp`: PersistStream, PersistImage (field by field,
      little-endian), swizzle manager, class table, factories (new
      objects; types matched by ID).
- [x] LZO1X compressor (WWLib/Lzo.cpp, round trip over a whole save),
      compound file writer (`RA2StgWriteFile`, win32_storage.c),
      CONTENTS block pack/unpack (Saveload.cpp).
- [x] Put_All 0x006558B0 / Get_All 0x00656B80 in exe order with every
      non-object block (Scenario 0x00660F60, 0x004B5C70, 0x0064DE70,
      the map 0x0059FC80, globals 0x00657A60, layers, the tail);
      SaveGame/LoadGame with SavegameInformation and the summary
      property set; exact structured walker.

### Phase 7 exit checks (lead, 2026-12-02)

- [x] Windows saves load on the host and play on
      (tests/autotest/phase7-load-windows.txt, RA2_LOAD_FILE): SAVE0029
      and SAVE4823 (skirmish, 22016/22046 objects, 3700 frames on),
      ALL01T and SOV01T (9832/14395 objects, 1900 frames on); the
      sidebar shows the save's cameos (2642729).
- [x] Port save → load mid-skirmish on the host (phase7-save.txt),
      in-game save through the dialog (phase7-save-dialog.txt).
- [x] The same in QEMU (Mac OS 9.2.2): port save → load
      (phase7-save-dialog in QEMU) and SAVE4823.SAV
      (phase7-load-windows-qemu.txt, 22324 objects): the game plays on;
      after the load the buildings' anims (8a907bb) and the command bar
      and radar buttons (8baec40, gadgets wired again after the scenario
      re-read) are right.
- [x] Same state check after a Windows load: SAVE4823.SAV loaded in
      ra2ref (in-game "Laden", first frame) and on the host: the same
      units, buildings, infantry, 9200 credits, sidebar cameos and tabs;
      differences only in the terrain tiles' shading (not load related)
      and the super weapon countdowns (ported since, next item).
- [x] Super weapon countdowns on screen (Super.cpp ShowTimer list
      0x00A35DB8, the "Atombombe 06:17" lines; 0795dfe): the list
      (Grant/Remove/Place/destructor), Print_Timer 0x006A5280 with the
      mission timer and the blackout lines, the ColorScheme text print
      0x00497B40, Get_All/Put_All (swizzled pointers) and the mission
      timer in the scenario image, trigger action 103. Host:
      tests/autotest/phase7-super-timers.txt (REF_SAVE4823.SAV: the two
      lines, the ready one flashing) matches ra2ref's first frame after
      the same load pixel for pixel in layout and colour (findings
      "Super weapon countdowns"). Not yet on the PowerBook/QEMU.
  - [ ] The mission timer's tab redraw (0x006A17B0) after trigger
        actions 23/27/103; a campaign mission with a timer (e.g. one
        with "Timer Text") compared with ra2ref.

### m7.2 Object persistence

- [x] Techno family: Object, Mission, Radio, Techno, Foot, Unit,
      Infantry, Building, Aircraft, locomotors (NoInit constructors,
      Persist / Persist_Extra / Persist_Loaded, Locomotor_Persist; the
      four sample saves decode exactly; host round trip and Windows-save
      check in tests/autotest/phase7-techno-persist.txt; findings
      "Save games: techno family"). Open:
  - [ ] Building: the two pointer vectors (+0x53C, +0x554) are read and
        dropped, saved empty; the pointers +0x41C, +0x438, +0x440,
        +0x444, +0x4D4, the anims +0x454.., +0x49C, +0x4C0 and the light
        +0x478 are not kept (the port's Spotlight is not saved).
  - [ ] Foot: the team links (+0x4C4..) and other unmapped fields;
        Aircraft +0x5B4; Techno's +0x108 vector (0x00AC0BF8).
  - [ ] TechnoClass IronCurtain.State: its real exe field (+0x16C is a
        timer's unused word); GuardScanTimer is reset on load.
  - [ ] Walk's piggyback slot (+0x38) is not ported (a carried
        locomotor is dropped on load); Mech, Tunnel and DropPod are
        stubs that keep only the base fields.
  - [x] With Get_All (agent A): selection lists (CurrentObjects, read
        as swizzled pointer lists, refilled after Swizzle_Process), the
        base-area edge list (in the save, loaded with the house's
        extras; the port's rebuild was dropped), Swizzle_Process
        before Persist_Loaded.
  - [x] RA2StgReadStream (win32_storage.c) finds no CONTENTS in
        ALL01T.sav, which is 722643 bytes (its last sector is short);
        padded to whole sectors it loads (main bbd44b7).
- [x] Houses and scenario logic (agent C): House, Factory, Super, Side,
      HouseType, teams, team types, task forces, scripts, script types,
      triggers, trigger types, tags, tag types, actions, events (matched
      by ArrayIndex), AI trigger types, waypoint paths (findings "Save
      games: houses and scenario logic"). Host: round trip byte identical
      (tests/autotest/phase7-persist-ai/-all01/-sov01.txt), the four
      Windows saves load through Get_All and play on.
  - [ ] Not kept by the port, written empty or zero on save: the house's
        12 CounterClasses (+0x5420..), BaseClass +0x38 cells, the scout
        nodes (+0x550C), the five building vectors (+0x50..+0xB0), the
        COM object +0x56CC; Victory kills/losses/built counters,
        Production tiberium, PendingType; TeamClass +0x30, +0x38, +0x44
        (the zone and targets are kept as cells: a target object becomes
        its cell). A Windows load of these plays on, but the AI's
        counters restart.
  - [ ] HouseType "<none>" is not in the port's types (logged on every
        load; harmless while nothing points at it).
  - [ ] WaypointPathClass is only carried through a save (no waypoint
        mode yet: 0x004EE8A0, 0x006AB44B).
  - [x] The base edge cells (+0x5610) are in the save (BaseClass::Load
        0x0042C6A0 reads them); the save's list and order are kept,
        Rebuild_Base_Cells is gone.
  - [x] Verified in QEMU 2026-12-07 (big-endian PowerPC): the
        RA2_PERSIST_LOGIC round trip is identical in ALL01 at frame 600
        (phase7-persist-all01.txt: 1597 objects, 104 triggers, 435
        actions, 0 unknown pointers) and in the MP06T2 skirmish at frame
        2000 (phase7-persist-qemu.txt, 419 objects); the four Windows
        saves load through Get_All (findings "Phase 7 exit checks in
        QEMU"). The techno round trip (RA2_PERSIST_TECHNO, frame 3000,
        69 objects) passes there too.
- [x] Map (agent D): CellClass (matched by coordinates; run-time
      fields, fogged-object vector consumed), Tactical (singleton, the
      view position), TiberiumClass (now an AbstractTypeClass: timers,
      Debris vector), SpawnManagerClass (now an AbstractClass: slots).
      Verified: the four sample saves' lists load into the port with
      every list ending at the next count; host round trip of cells,
      Tactical and tiberium timers identical (`RA2_PERSIST_TEST`,
      `RA2_PERSIST_STATE`, RA2/PersistTest.cpp).
- [x] Map objects and effects (agent J): Terrain (the unique ID table,
      the scenario's terrains removed before Get_All), Anim, Bullet (the
      header's offsets corrected), Particle, ParticleSystem (the particle
      vector), carrier classes LightSource and Parasite (LightSource.cpp,
      Parasite.cpp: the exe's fields only), the tagged cells (Map +0x1158,
      Tag.cpp) and the GasSystem pointer (findings "Save games: map
      objects and effects"). Verified: the four Windows saves load with
      no skipped record and a port save made at once after the load
      (RA2_RESAVE_FILE) has the same fields (`tools/save_compare.py`).
      Open:
  - [ ] Not kept: Anim's palette (+0xBC/+0xC0) and bullet (+0x15C), its
        sound controllers (a looping anim sound does not resume after a
        load); Bullet's course lock, colour, anim frame, last cell,
        range and the anim +0x13C (with the waiting list 0x00AC0BF8);
        ParticleSystem's spotlight radius +0xE0. Bullet's BulletData
        offsets (+0xA4..+0xCB) follow YRpp; no sample has a bullet.
  - [ ] LightSource and Parasite are carriers only: no lighting, no
        parasites (Building +0x478 and Foot +0x580 not kept; a building's
        light is not removed with it in the port).
  - [ ] FoggedObject, BuildingLight, VeinholeMonster, Wave, VoxelAnim,
        EMPulse, Temporal, RadSite, Tube, Bomb, AlphaShape, Neuron
        have no port class (none appears in the four samples;
        CaptureManager persists since agent I's mind control). Cell fields the port
        lacks: bridge owner cell +0x2C, rubble +0x40, wall owner +0x50,
        radiation +0xF0/+0xF8, cloak/sensor bits. Overlay/Smudge objects
        do not appear (cells hold them).
  - [x] Run in QEMU 2026-12-07 (findings "Phase 7 exit checks in
        QEMU"): the four Windows saves load through Get_All with no
        skipped record and 0 unknown pointers (terrain, anims, cells,
        Tactical, tiberium as on the host). Not possible there:
        RA2_PERSIST_TEST's round trip and the RA2_PERSIST_SAV comparison
        (phase7-persist-qemu.txt) need an 8 MB second copy of the state
        and the Mac heap has ~20 MB free after the scenario read ("Persist:
        out of memory (8388608 bytes)"; test harness only, Load_Game
        streams 64 KB blocks).
  - [x] Host RA2_PERSIST_SAV with the four Windows saves after the m7.4
        auto-targeting byte (+0x404): it now keeps the raw byte (the exe
        leaves it uninitialised); 0 differing bytes again (2026-12-07).
- [x] LoadGame calls TiberiumClass::Init_Growth / Init_Spread after
      Get_All (0x00656890) and Map_Init_Zones (passability and zones).
- [x] Save order (agent A): Put_All 0x006558B0 / Get_All 0x00656B80 in
      the exe's block order (RA2/Saveload.cpp; re/formats/save.md "Block
      order"), SaveGame 0x006554A0 (the info streams and the
      SummaryInformation property set, field for field as a Windows
      save) and LoadGame 0x00656890 (the scenario re-read, the dynamic
      objects removed, Get_All, the post-load steps);
      tools/save_walk.py is an exact structured parser (the four samples
      to the last byte). Host test tests/autotest/phase7-save.txt
      (RA2_SAVE_AT_FRAME / RA2_LOAD_AT_FRAME). Open:
  - [x] With agent C's classes a port save parses in save_walk.py to
        the last byte (phase7-save.txt's RA2TEST.SAV), and port and
        Windows saves load through Get_All (0ded9f9).
  - [ ] Get_All skips records of classes the port does not persist
        (Wave, FoggedObject, VoxelAnim, ...; pointers to them become 0;
        Terrain, Anim, Bullet, Particle, ParticleSystem, LightSource and
        Parasite persist since agent J); the extras of Wave,
        FoggedObject, Temporal, Tube, AlphaShape, RadSite, Bomb, EMPulse,
        BuildingLight and VoxelAnim come from the exe's Save only (no
        sample has one).
  - [ ] Blocks not kept (written zero/empty, skipped on load): the
        0x44-byte block 0x00855A90, Rules' image and 83 lists (rules
        from RULES.INI), the radar's lists, the map's cell pointer and
        short arrays, the land speed table,
        crate and mission tables, the aircraft tracker, kamikaze, bomb
        and radar event lists, the session options, the static sounds,
        the veinhole monsters, the super timers, the scenario's three
        type lists.
  - [x] GasSystem (0x00A40D20) saved and restored
        (Particle_Gas_System) and the tagged cells (Map +0x1158) loaded
        into Tag.cpp's list (agent J).
  - [ ] LoadGame's unported steps: 0x0065D2C0's rest, the tab/sidebar/
        radar refresh, 0x00A40D04, 0x006F30F0 (TextLabel). A failed load
        leaves the game undefined (the caller must return to the menu).
  - [ ] Load from a running game: Read_Scenario_Data deletes the units
        before the buildings, whose AI factories point at the objects in
        production; Load_Game abandons every factory's production first.
        Combat's delete queue: an object deleted by the scenario clear or
        Load_Game leaves it (~ObjectClass, Combat_Unqueue) and Load_Game
        flushes it first (agent J; ALL01T crashed in the flush).
- [x] Types (agent D): every type class matched by ID, load constructors
      safe for scratch objects, the exe's extras both directions
      (TechnoType's 18 vectors, BuildingType DockingOffsets, InfantryType
      lists + sequences, Weapon, Warhead, ParticleType, Tiberium).
      Unmatched in all four samples: AnimType "D". IsometricTileType is
      not an AbstractClass in the port and appears in no save.

### m7.3 Save/load in the game

- [ ] Save dialog (in-game menu "Speichern"), load from the main menu
      and in-game, delete; the file list after saving.
      QEMU 2026-12-07 (tests/autotest/phase7-saveload-qemu.txt, findings
      "Phase 7 exit checks in QEMU"): in-game save with "[LEERER SLOT]",
      the list after saving (newest first), in-game load, play on: pass.
      Delete only on the host (phase7-delete-dialog.txt).
  - [x] Load from the main menu (Select_Game case 9, docs/findings.md
        "Loading a save from the main menu"; 4f3bbc7): the loaded game
        starts and plays on (tests/autotest/phase7-menuload.txt; host:
        port save, SAVE4823.SAV, ALL01T.sav; QEMU 9.2.2: SAVE4823.SAV, pass, 3821 frames played on, same screen as the host).
        Open: the planning manager's reset (0x00613E50) and the tail's
        palette fade-in (0x004955D0) are not ported (no planning mode;
        the port shows the game screen at once, as for a new game).
- [x] Host: save mid-skirmish and mid-ALL01, load, play on (mid-ALL01:
      tests/autotest/phase7-campsl-qemu.txt on the host and in QEMU
      2026-12-07: 10216/10215 objects, the mission's triggers fire on;
      mid-skirmish: phase7-save.txt, phase7-saveload-qemu.txt).
- [x] Windows saves from ra2ref (ALL01 and a skirmish, mid-game) load
      on the host and in QEMU and play on. QEMU 2026-12-07: ALL01T,
      SOV01T, SAVE0029, SAVE4823 (phase7-lwq-all01t/-sov01t/-save0029.txt,
      phase7-load-windows-qemu.txt), 10234/15222/22271/22324 objects,
      ~3500 frames on, sidebar/command bar/map right in the shots.

### m7.4 Full content

- [ ] Allied campaign ALL01–ALL12 completed once (scripted, host/QEMU).
      QEMU 2026-12-07: ALL01 won (phase5-all01-win); ALL02-ALL12 host only.
- [ ] Soviet campaign SOV01–SOV12 completed once. QEMU 2026-12-07:
      SOV01 starts, plays, saves and loads; its scripted win fails on
      host and QEMU (m7.4 "QEMU smoke check of a few missions").
- [ ] Every skirmish map loads and starts; the game modes of the
      skirmish dialog.

## Phase 6 — Video + audio complete

Exit (docs/plan.md): intro and a briefing play in sync on the PowerBook;
music + effects in a busy battle within budget. **Done 2026-12-02**
(m6.5 below); the unchecked items are follow-ups (radar ones with the
mini map, Phase 4 sidebar list; the tail with Phase 8).

### m6.1 Movies in the game

- [x] The movie list (ART.INI [Movies], 0x0064DC90), Movie_Index
      0x00482E60, Get_Movie 0x0046AC10: the [Basic] movie keys and
      Campaign FinalMovie= resolve (findings "Movies in the game (m6.1)").
- [x] Play_Movie_Index 0x005A07F0 (with 0x00A40380); Play_Movie: no
      movie in a session, RedrawSidebar(2) after it.
- [x] Start_Scenario: Intro/Brief before the load (every caller), Action
      after it with the DL flag (Do_Lose's replay: no Action movie).
      Host: ALL01 A01_f00e, SOV01 S01_f00e, ALL02 A02_f00e play.
- [x] Do_Win: Win, PostScore, PreMapSelect movies; EndOfGame: FinalMovie
      + credits (0x004B37C0) instead of the menu only. Do_Lose: Lose movie.
- [x] Trigger action 10, team script action 26, the owner-drawn static's
      0x4DF (movie by index).
- [x] Trigger actions 100/117 queue the radar's movie (0x005A0920);
      Stop_Radar_Movies 0x005A09E0 at Do_Win/Do_Lose.
- [ ] The radar's movie mode: RadarClass::AI 0x0062FCC0 mode 4,
      0x00633000, 0x00633C40 (EVA "incoming transmission", m6.2),
      0x00633D30 (the movie in the radar, the game paused for flagged
      ones), 0x005A0A90. Needs the radar's states (0x0062F580 switch,
      0x00632F30); every mission has these transmissions (action 100).
- [ ] 0x005A09E0 also from the restart 0x0065E440, 0x0065E590,
      0x00672E70 and SidebarClass::Activate 0x0067E210.
- [ ] The VQA player 0x005A1010 (no VQA in the German data so far) and
      the movie subtitles (0x0069B190, callback 0x005A08F0).
- [ ] PowerBook: the 640x480 mission movies (1200-1550 frames at 15 fps,
      44.1 kHz stereo) in sync and without dropped frames; memory for the
      queued radar handles; the map redraw after an in-game movie
      (ALL12/SOV12 action 10).
- [ ] Reference check (ra2ref): ALL01/SOV01 intro, ALL02 briefing and
      the order movie → loading screen → map.

### m6.2 EVA speech (VoxClass)

- [x] EVA.INI (0x00716590/0x007163F0), per-side voices, Speak/the
      speech AI 0x00715BA0 in Audio_Service, speech volume 0x00715EF0,
      suspend/resume around movies (0x00716980/0x007169F0)
      (RA2/Vox.cpp; docs/findings.md "EVA speech (m6.2)"). Host:
      sample-exact against the decoded WAVs.
- [x] Every EVA_Speak call site speaks; trigger action 21 (INTERRUPT);
      team script action 24 does nothing in the exe either (the port's
      log still says "unported", Team.cpp left for the merge); new call
      sites: unit ready moved to Place_Object (0x004E6E99), cannot deploy
      here (Place_Object, Try_To_Deploy), building/training, on hold,
      canceled, unable to comply (sidebar click), select target, new
      construction options, structure sold, superweapon detected
      (Grand_Opening); Reset at the end of a game (0x00672E70); House
      AI's wait for the line before win/lose.
- [ ] RadarEventClass (0x0063B5B0, Restate.cpp; table 0x007A8D58): its
      same-type suppression gates UnitReady (type 6, 2 cells), base/ally
      under attack and ore miner under attack; without it every unit
      speaks "unit ready".
- [ ] EVA call sites in code not ported yet: base/ally under attack
      (HouseClass::Attacked 0x004E4F60 from BuildingClass::Take_Damage
      0x0043EE70), ore miner under attack (UnitClass::Take_Damage
      0x006FCA30, Temporal 0x006E27B0), unit lost (0x004C83C0), unit sold
      (0x004C8A40, 0x0044668E), tech building lost/captured and building
      captured (Set_Owner 0x00444660), building on/off line (0x0044D3E0/
      0x0044D530), repairing/unit repaired (0x00443680, 0x00447260),
      insufficient funds on repair (0x00447A6A), primary building
      selected (0x00444580), rally point (0x0044029C), beacons
      (0x0042E370), spy infiltration (0x00452390), garrison/abandon
      (0x00453300), crate upgrades (0x00477FD6), unit promoted
      (0x006C74C0, veterancy), alliances (0x004E5660/0x004E5A70, ally
      under attack), battle control terminated (0x0065E590), new terrain
      discovered (0x006B1650), radar incoming transmission (0x00633C40,
      Hold/Unhold), cannot deploy in Display (0x0049BB20).
- [ ] Superweapon detected: the super type's +0x24/+0xC0 building
      counter test (0x00442FD3) is not ported.
- [ ] Save/load of the queues (0x00716790/0x007167D0) with save games.
- [ ] PowerBook: listen (no capture yet), the speech decode's CPU
      (IMA ADPCM mono through the mixer), the 7 s stream ring (77 KB).

### m6.3 Sounds in the battle

- [x] AudioController (0x00405BF0..), VocClass::PlayAt (0x00713E60) with
      the tactical pan/volume 0x00713F30, controller list service
      (bbbb849; docs/findings.md "Sounds in the battle (m6.3)").
- [x] Unit voices (select, move, attack, die), weapon reports, deaths,
      building and sidebar sounds, ambient sounds (trigger actions
      99/116), chrono sounds, the typewriter (shell) (bbbb849; host-verified
      with phase5-fight/-combat/-ai-game/-crate/-logic, per-frame CRC
      unchanged).
- [ ] m6.3 follow-ups:
  - [ ] Reference check: ra2ref vs. host audio dump of phase5-fight
        (volume/pan by ear, the event mix).
  - [x] PowerBook profile in a busy battle: audio 1.70 ms of 28.4 ms
        (phase6-battle, a7274e6); the slow-frame tail is m6.5's Phase 8
        item.
  - [ ] The in-game typewriter (MessageListClass 0x006F1620,
        MessageCharTyped) with the message list.
  - [ ] GUITabSound with the sidebar strip scroll (0x0067E0F5).
  - [ ] Object ambient sounds (Object +0x50/+0x64, 0x005D5520) and the
        building/terrain branch of trigger actions 99/116.
  - [ ] Building WorkingSound and CreateUnit/UnitEnter/UnitExitSound
        (BuildingType +0xC0C..+0xC18, 0x0043CA44).
  - [ ] TurretRotateSound (0x006C75C1), DeploySound/UndeploySound,
        CreateSound, Impact sounds, VoxelAnim sounds (0x0070D3B2), the
        falling/crashing/sinking voices (0x004C94DC..).
  - [ ] The locomotors' ScoldSound (needs Foot +0x57A set).
  - [ ] The exact 0x00404E00 priority table, the 200-event pool, the
        R250 audio Randomizer instead of rand().

### m6.4 Music in the game

- [x] Theme side and mission checks (Is_Available, Side=, Scen +0x834),
      MainLoop's in-game music (random theme, Options' in-game music),
      the sound controls dialog 0x00688CD0 (tests/autotest/
      phase6-sound-dialog.txt).
- [x] Scen +0x834 +1 in Do_Win; 0x00A40380 set by Start_Scenario and
      held clear in Play_Movie by index (m6.1).
- [x] Scen +0x834 = 1 in the restart 0x0065E590 (the port's restart path,
      Game_End_Run).
- [x] The score screen's music (SCORE theme) and sound (ScoreAnimSound =
      ScoreEmblemSoundLoop through the controller 0x00ABD6A0; host:
      phase5-all01-win plays uscolo1).

### m6.5 PowerBook

- [x] Intro in sync on the PowerBook (phase6-intro.txt: all 3,580 frames
      in 238.7 s, no drift; docs/findings.md "Intro sync").
- [x] A mission briefing movie in sync (phase6-movies.txt: A01_F00E,
      1,554 frames in 103.6 s, no drift).
- [x] A busy battle with music, EVA and effects within the frame budget
      (phase6-battle.txt: 28.4 ms, 35.2 fps, audio 1.70 ms against the
      no-sound baseline's 27.1 ms; table IMA decoder, sound log gated;
      docs/findings.md "A busy battle on the PowerBook").
- [x] Phase 8: the tail of frames where many sounds start at once (a
      channel's first fill decodes 4 frames at once: spread it over the
      mixer passes or decode ahead); 79 frames over 40 ms vs. 33 before
      the battle sounds. Done 7215481: 18 over 40 ms (with render_dirty).

### Playtest fixes 1 (branch playtest-fixes-1, 2026-12-02)

From the owner's skirmish playtest: pointer, MCV, selection display,
action lines (docs/findings.md "Playtest fixes 1").

- [x] The game's own pointer: MouseClass (MouseControl table, animation,
      Set_Default/Override/Revert/Mouse_Small), its MOUSE.SHP (One_Time),
      Capture_Mouse at the game start and after the in-game dialogs,
      the pointer per action over the map (DisplayClass::Mouse_Left_Up's
      pointer switch), scroll arrows, the pointer over the sidebar.
- [x] MCV deploy by clicking it (What_Action SELF/NODEPLOY, MISSION_UNLOAD).
- [x] Health pips for selected objects (Draw_Health_Bar 0x006C3F00).
- [x] Action lines after a move or attack order (0x004CA8B0, 25 frames).
- [ ] Not ported: the buildings' selection box (0x006C3B30 +0x104),
      the mouse-over health bars, passenger pips; the action lines'
      bridge height and the formation spread; the superweapon and
      planning mode pointers (0x1A, 0x3E/0x3F); infantry and building
      What_Action SELF (0x00505390, 0x004438A0); the tool tips.
- [ ] Compare the pointer shapes with ra2ref side by side and check the
      pointer on the PowerBook (Process_Mouse over the sidebar).

## Phase 7

### m7.4 Skirmish maps and modes (branch of agent F, 2026-12-02)

Host build; facts in docs/findings.md "Skirmish maps and modes (m7.4)".

- [x] Test driver (port only, Skirmish.cpp): RA2_SKIRMISH_MAP=<file|index>
      fills the set-up as a player would and starts (RA2_SKIRMISH_MODE,
      _PLAYERS, _AI easy|normal|hard, _OPTIONS credits/units/speed/short/
      super/ally/mcv/crates); "list" logs the map list.
      tools/skirmish_maps.sh runs every skirmish map with its most players
      to frame RA2_MAP_FRAMES (default 6000) and prints one line per map;
      tests/autotest/phase7-map.txt is its script; tools/host_run.sh
      --run-only runs a series on its own build while the sources change.
- [x] All 71 skirmish maps (of 177 in the list; MISSIONS.PKT's 28
      standard maps, the 3 tournament maps, the 40 *.mmx packs; the
      Megawealth/Duel/Naval maps and the campaign entries have no
      skirmish mode) load and start with their most players (2..8, the
      rest easy computer players) and run 6000 frames on the host: every
      computer player plans its base and builds (table below). 2026-12-02.
- [x] Modes: the skirmish offers exactly Battle ("Schlacht", ID 1) and
      FreeForAll ("Jeder gegen jeden", ID 2) (vtable +0x30; the map
      dialog in ra2ref lists the same two). The mode's rules override
      (MPBattle.ini / MPFreeForAll.ini, MPMODES.INI third field) is read
      after LANGRULE.INI as in 0x006433A0 (be3aa32). One game per mode on
      the host: phase7-mode-battle (MP05T4, 4 players, all options on)
      and phase7-mode-ffa (MP17T6, 6 players, 5000 credits, 5 units, all
      options off): settings taken, override read, computer players
      build and attack.
- [x] Set-up flags as 0x006829F0: build off ally (0x00A3D2C4), MCV
      repacks (0x00A3D340), bases, the speed slider into
      Options.GameSpeed (closes the Phase 3 item "game speed slider").
- [x] Set-up and map dialog against ra2ref at 640x480
      (phase7-setup.txt / ref-phase7-setup.txt, ref-phase7-ffa.txt):
      map dialog 99.4 % (both modes; the scroll bar column differs),
      set-up 96.1 % (the reference's AI row has RA2.INI's last country and
      colour, check box glyphs and slider thumbs are off by a pixel, the
      status line text depends on the pointer).
- [x] RLE Z read blitters 8 and 26 (shape flags 0x2E01/0x2E00, anims and
      bullets on 17 maps; eaf6268). Trigger action 42, a weapon exploding
      at a waypoint (EB2, 8818e52). 0x00833968 (large map) is never read.
- [ ] MCV repacks: the construction yard's undeploy into an MCV
      (0x0043FFE0, 0x00440140, Mission_Selling 0x00445B30's undeploy
      part, 0x0044A930) is not ported at all; the flag is kept for it.
- [ ] Build off ally (0x004991D0, BuildingType +0x1204) has no effect in a
      skirmish (no allies; the check box is disabled in the reference);
      the placement check does not read the flag yet.
- [ ] Ambient sounds of buildings and terrain objects (trigger action 99
      on an object, 8 maps; the m6.3 item "Object ambient sounds").
- [ ] Voxels on ramps drawn flat (0x00718D60, 5 maps; the m4 item
      "Ramps: the slope matrices").
- [ ] PATHFAIL lines on 22 maps (paths that fail at the start or in the
      AI's gathering; m5.2 / AI placement items), no game stops on them.
- [ ] A whole game per map (6000 frames only checks start and the AI's
      base); the AI's attacks were checked on MP05T4 and MP17T6 (and
      MP06T2, phase5-ai-game).
- [ ] Random maps (RandMap, "Karte erstellen"): 1.006 ships no *.MPR
      templates; the generator is not ported.
- [x] QEMU smoke check of two maps (table below); PowerBook not used (owner's
      decision 2026-12-02); one map per theater again
      on 2026-12-07 (2e9a786, phase7-qemu-map.txt with the map and
      RA2_MAX_FRAME 3000 rewritten).

Map table (host, 2026-12-02, seed from the clock, easy computer players,
all players the map has, 6000 frames; "AI bases" = computer players that
deployed their MCV and planned the base / computer players; "AI
buildings" = buildings the computers placed by frame 6000; TA = trigger
action):

| # | Map | Pl. | Theater | Loads/6000 frames | AI bases | AI buildings | Triggers fired | PATHFAIL | Open / notes |
|---|---|---|---|---|---|---|---|---|---|
| 0 | MP02T2.MAP | 2 | Temperate | yes | 1/1 | 8 | 4 | 0 | TA 99 on an object: no sound (open) |
| 1 | MP06T2.MAP | 2 | Temperate | yes | 1/1 | 8 | 3 | 8 | - |
| 2 | MP11T2.MAP | 2 | Temperate | yes | 1/1 | 9 | 4 | 3 | - |
| 3 | MP08T2.MAP | 2 | Temperate | yes | 1/1 | 8 | 4 | 0 | voxel on a ramp drawn flat (open) |
| 5 | MP14T2.MAP | 2 | Temperate | yes | 1/1 | 9 | 5 | 0 | TA 99 on an object: no sound (open) |
| 6 | MP29U2.MAP | 2 | Urban | yes | 1/1 | 10 | 3 | 0 | - |
| 7 | MP31S2.MAP | 2 | Snow | yes | 1/1 | 9 | 4 | 0 | TA 99 on an object: no sound (open) |
| 8 | MP18S3.MAP | 3 | Snow | yes | 2/2 | 18 | 2 | 0 | - |
| 9 | MP09T3.MAP | 3 | Temperate | yes | 2/2 | 15 | 4 | 1 | - |
| 10 | MP01T4.MAP | 4 | Temperate | yes | 3/3 | 30 | 5 | 0 | chrono stand-in |
| 11 | MP03T4.MAP | 4 | Temperate | yes | 3/3 | 26 | 4 | 0 | TA 99 on an object: no sound (open); Z-read RLE anims (fixed eaf6268) |
| 12 | MP05T4.MAP | 4 | Temperate | yes | 3/3 | 26 | 4 | 0 | - |
| 14 | MP12S4.MAP | 4 | Snow | yes | 3/3 | 24 | 4 | 0 | - |
| 15 | MP13S4.MAP | 4 | Snow | yes | 3/3 | 28 | 4 | 0 | Z-read RLE anims (fixed eaf6268) |
| 16 | MP19T4.MAP | 4 | Temperate | yes | 3/3 | 24 | 4 | 0 | voxel on a ramp drawn flat (open) |
| 17 | MP15S4.MAP | 4 | Snow | yes | 3/3 | 24 | 3 | 0 | Z-read RLE anims (fixed eaf6268) |
| 18 | MP16S4.MAP | 4 | Snow | yes | 3/3 | 23 | 5 | 0 | Z-read RLE anims (fixed eaf6268) |
| 19 | MP23T4.MAP | 4 | Temperate | yes | 3/3 | 21 | 7 | 1 | - |
| 20 | MP33U4.MAP | 4 | Urban | yes | 3/3 | 24 | 4 | 7 | - |
| 21 | MP34U4.MAP | 4 | Urban | yes | 3/3 | 26 | 7 | 0 | - |
| 22 | MP17T6.MAP | 6 | Temperate | yes | 5/5 | 46 | 7 | 0 | TA 99 on an object: no sound (open) |
| 23 | MP20T6.MAP | 6 | Temperate | yes | 5/5 | 46 | 10 | 0 | - |
| 24 | MP25T6.MAP | 6 | Temperate | yes | 5/5 | 43 | 4 | 0 | - |
| 25 | MP26S6.MAP | 6 | Snow | yes | 5/5 | 40 | 3 | 12 | Z-read RLE anims (fixed eaf6268) |
| 26 | MP30S6.MAP | 6 | Snow | yes | 5/5 | 37 | 4 | 0 | voxel on a ramp drawn flat (open) |
| 27 | MP22S8.MAP | 8 | Snow | yes | 7/7 | 60 | 5 | 1 | chrono stand-in |
| 28 | MP27T8.MAP | 8 | Temperate | yes | 7/7 | 58 | 7 | 0 | - |
| 29 | MP32S8.MAP | 8 | Snow | yes | 7/7 | 67 | 2 | 7 | Z-read RLE anims (fixed eaf6268) |
| 131 | TN01T2.MAP | 2 | Temperate | yes | 1/1 | 7 | 0 | 1 | voxel on a ramp drawn flat (open) |
| 133 | TN04T2.MAP | 2 | Temperate | yes | 1/1 | 9 | 0 | 0 | - |
| 135 | TN02s4.MAP | 4 | Snow | yes | 3/3 | 25 | 0 | 0 | - |
| 137 | AMAZON01.MAP | 4 | Temperate | yes | 3/3 | 23 | 8 | 0 | - |
| 138 | Arena.MAP | 4 | Urban | yes | 3/3 | 27 | 15 | 0 | Z-read RLE anims (fixed eaf6268) |
| 139 | Barrel.MAP | 2 | Urban | yes | 1/1 | 8 | 4 | 0 | - |
| 140 | BayOPigs.MAP | 6 | Urban | yes | 5/5 | 42 | 0 | 0 | - |
| 141 | Bermuda.MAP | 6 | Urban | yes | 5/5 | 35 | 6 | 16 | - |
| 142 | Break.MAP | 3 | Snow | yes | 2/2 | 16 | 3 | 0 | - |
| 143 | Carville.MAP | 4 | Snow | yes | 3/3 | 25 | 1 | 7 | - |
| 144 | Deadman.MAP | 2 | Temperate | yes | 1/1 | 8 | 4 | 0 | Z-read RLE anims (fixed eaf6268) |
| 145 | Death.MAP | 8 | Temperate | yes | 7/7 | 65 | 1 | 1 | - |
| 146 | Disaster.MAP | 4 | Snow | yes | 3/3 | 25 | 6 | 0 | - |
| 147 | Dustbowl.MAP | 2 | Temperate | yes | 1/1 | 8 | 3 | 0 | - |
| 148 | EB1.MAP | 4 | Urban | yes | 3/3 | 21 | 1 | 0 | - |
| 149 | EB2.MAP | 4 | Temperate | yes | 3/3 | 21 | 2 | 0 | TA 99 on an object: no sound (open); TA 42 explosions (fixed 8818e52) |
| 150 | EB3.MAP | 2 | Snow | yes | 1/1 | 8 | 6 | 2 | Z-read RLE anims (fixed eaf6268) |
| 151 | EB4.MAP | 4 | Temperate | yes | 3/3 | 23 | 3 | 0 | - |
| 152 | EB5.MAP | 4 | Temperate | yes | 3/3 | 27 | 2 | 7 | - |
| 153 | GoldSt.MAP | 6 | Urban | yes | 5/5 | 42 | 6 | 0 | Z-read RLE anims (fixed eaf6268); chrono stand-in |
| 154 | Grinder.MAP | 2 | Temperate | yes | 1/1 | 8 | 7 | 1 | - |
| 155 | HailMary.MAP | 2 | Urban | yes | 1/1 | 8 | 8 | 1 | - |
| 156 | Hills.MAP | 4 | Temperate | yes | 3/3 | 23 | 3 | 0 | - |
| 157 | Invasion.MAP | 4 | Urban | yes | 3/3 | 23 | 4 | 0 | - |
| 158 | Kaliforn.MAP | 6 | Urban | yes | 5/5 | 46 | 5 | 26 | Z-read RLE anims (fixed eaf6268) |
| 159 | Killer.MAP | 3 | Temperate | yes | 2/2 | 17 | 4 | 0 | voxel on a ramp drawn flat (open); Z-read RLE anims (fixed eaf6268) |
| 160 | Lostlake.MAP | 4 | Temperate | yes | 3/3 | 28 | 5 | 0 | Z-read RLE anims (fixed eaf6268) |
| 161 | NewHghts.MAP | 2 | Temperate | yes | 1/1 | 8 | 3 | 0 | - |
| 162 | Oceansid.MAP | 4 | Urban | yes | 3/3 | 25 | 0 | 0 | - |
| 163 | Pacific.MAP | 4 | Temperate | yes | 3/3 | 27 | 6 | 0 | - |
| 164 | Potomac.MAP | 6 | Urban | yes | 5/5 | 41 | 3 | 0 | - |
| 165 | PowdrKeg.MAP | 8 | Urban | yes | 7/7 | 61 | 8 | 0 | TA 99 on an object: no sound (open) |
| 166 | Rockets.MAP | 4 | Urban | yes | 3/3 | 25 | 4 | 0 | - |
| 167 | Roulette.MAP | 8 | Snow | yes | 7/7 | 58 | 7 | 7 | Z-read RLE anims (fixed eaf6268) |
| 168 | Round.MAP | 4 | Snow | yes | 3/3 | 27 | 4 | 458 | Z-read RLE anims (fixed eaf6268) |
| 169 | Seaofiso.MAP | 4 | Temperate | yes | 3/3 | 26 | 6 | 1 | - |
| 170 | Shrapnel.MAP | 4 | Snow | yes | 3/3 | 25 | 1 | 0 | - |
| 171 | Tanyas.MAP | 4 | Temperate | yes | 3/3 | 25 | 2 | 12 | TA 99 on an object: no sound (open); Z-read RLE anims (fixed eaf6268) |
| 172 | Tower.MAP | 4 | Snow | yes | 3/3 | 26 | 5 | 7 | - |
| 173 | Tsunami.MAP | 4 | Temperate | yes | 3/3 | 27 | 10 | 0 | Z-read RLE anims (fixed eaf6268) |
| 174 | Valley.MAP | 4 | Temperate | yes | 3/3 | 28 | 8 | 0 | - |
| 175 | Xmas.MAP | 2 | Snow | yes | 1/1 | 7 | 3 | 0 | - |
| 176 | YuriPlot.MAP | 3 | Temperate | yes | 2/2 | 19 | 5 | 0 | - |

Modes (host, one game each, seed 0x0017F21C, easy computer players):

| Mode | Script | Map, players | Settings | Override read | AI bases | First AI attack |
|---|---|---|---|---|---|---|
| Battle (1) "Schlacht" | phase7-mode-battle.txt | MP05T4, 4 | 10000 credits, 10 units, short, super, ally, mcv, crates on | MPBattle.ini | 3/3 | frame 8659 (pass) |
| FreeForAll (2) "Jeder gegen jeden" | phase7-mode-ffa.txt | MP17T6, 6 | 5000 credits, 5 units, all options off | MPFreeForAll.ini | 5/5 | frame 10283 (pass) |

QEMU smoke check (Mac OS 9.2.2, German debug build, os9-emu,
tests/autotest/phase7-qemu-map.txt with the map line rewritten; 300
frames, easy computer players, all options on):

| Map | Players | Theater | Result | AI bases | Game loop |
|---|---|---|---|---|---|
| MP29U2.MAP | 2 | Urban | pass | 1/1 | 302 frames in 5788 ms |
| MP12S4.MAP | 4 | Snow | pass | 3/3 | 302 frames in 5666 ms |
| MP02T2.MAP | 2 | Temperate | pass (2026-12-07, 3000 frames) | 1/1 | 3000 frames in ~52 s; power, barracks, refinery, 3 pillboxes |
| MP31S2.MAP | 2 | Snow | pass (2026-12-07, 3000 frames) | 1/1 | power, barracks, refinery |
| Arena.MAP | 4 | Urban | pass (2026-12-07, 3000 frames) | 3/3 | power, barracks, refineries, a Tesla coil |

## Phase 7 — campaigns

### m7.4 Each campaign completed once (branch phase7-campaigns)

Host build only (tools/host_run.sh, RA2_FAST); no QEMU, no PowerBook.
Each mission starts directly with the port-only switch
`RA2_START_MISSION=ALL05` / `SOV05` (docs/findings.md "Phase 7 m7.4").
Tests: `tests/autotest/phase7-<mission>-win.txt` + `.play` (scripted
player RA2_PLAY, CampaignPlay.cpp); each ends in Do_Win, the score and
the next mission's start (ALL12, SOV12: the final movie and the
credits). "Stand-in" = the harness `destroy` removes objects the player
would have to fight (the count is in the test log). ALL01 and SOV01: the
Phase 5 tests (phase5-all01-win, phase5-sov01-play).

| Mission | Starts | Objectives work | Won by script | Stand-ins | Open |
|---|---|---|---|---|---|
| ALL02 | yes | the rocketeers clear the chapel, the engineers capture it, the paratroopers fought (real: they land and guard, the player's units attack them) | yes | rest of countries 7/8 after 900 frames of attack | — |
| ALL03 | yes | the GIs and IFVs wait for the map's reinforcements (east frame ~10500, west ~14250), then everything attacks the beacon (real, frame ~16050) | yes | none | — |
| ALL04 | yes | psychic amplifier destroyed by the destroyers (real) | yes | none | — |
| ALL05 | yes | disguised spies black out RedTeam (power plant), Tanya clears the gate, two spies infiltrate the battle lab ("Resize Player View" grows the map), the next batch blacks out RedTeam again for Tanya's way to the prison and OrangeTeam twice (one plant, back to back) while the Grizzly breaks the prison fence, destroys the silo at 56,63 and passes the coils; a spy of the third batch blacks out YellowTeam for the silo at 65,40 (all real, Victory 2 at frame ~14650) | yes | none | radar/superweapon/money infiltration effects; Tanya's C4 on a 1x1 building (she stops next to it) |
| ALL06 | yes | attack on country 15 (real, 2400 frames) | yes | countries 15, 14 (207 objects) | build and fight the base |
| ALL07 | yes | — | yes | country 14's buildings (44) | as ALL06 |
| ALL08 | yes | paradrop, "...Landers" teams change house (real) | yes | countries 14, 15 (173) | as ALL06 |
| ALL09 | yes | — | yes | countries 21, 14 (151) | as ALL06 |
| ALL10 | yes | — | yes | countries 15, 16, 17 (3) | as ALL06 |
| ALL11 | yes | "Heeeere's Cuuuba" timer chain (31000 frames), the win chain after the silos | yes | the three NAMISL | attack the silos for real |
| ALL12 | yes | "Kremlin Secured 1" chain, final movie, credits | yes | the four APOC, BadGuy3 (8) | SEAL raid, Chronosphere, Tanya into the Kremlin |
| SOV02 | yes | — | yes | countries 0, 3 (71) | as ALL06 |
| SOV03 | yes | the defenders fight (auto-targeting, Mission_Attack): the player builds power, barracks, refinery, war factory, ten conscripts, seven Rhinos, three flak tracks and six flak troopers, Yuri's YURIs join, gate and lab guards fall, an engineer enters the battle lab, "Sell Lab" (action 60) sells it, Other3 builds the psychic beacon at its node 101,27, the player holds it against the attack teams until the timer runs out (Do_Win 22743) | yes | 4 (lab guards left after the second fight) | without stand-ins |
| SOV04 | yes | mission timer, "Allied Fleet Arrival" (real, 15000 frames) | yes | country 15 (36) | as ALL06 |
| SOV05 | yes | conscripts, Ivans and the vehicles found on the way fight to the tower, the Tesla troopers enter it, country 14's units destroyed (real) | yes | none | — |
- [x] SOV05 regression (2026-12-06, closed 2026-12-07): not one wrong
      change; the campaign base nodes (609f079) and agent H's combat work
      (b611ad5) change the battle, the last of country 14 survived the
      final 4000-frame sweep. The sweep now has 7000 frames (Do_Win at
      ~10080). InfantryClass::Ready_To_Commence completed on the way
      (IsFiring, IsFallingDown, the sequence's interrupt flag);
      docs/findings.md "SOV05 regression".
| SOV06 | yes | — | yes | country 14 (106) | as ALL06 |
| SOV07 | yes | the player builds flak, Tesla coils and guards (real); the flak shoots down the two rocketeers of "!Rocketeer (2) - BattleLab" (frame ~6000), the lab holds | yes | country 14 after "Massive Last Attempt" (65) | attack for real |
- [x] SOV07 after the ALL05 merge (0298cb8, 2026-12-07): with Powered=
      coils offline at low power the play ran short of power (the GI raid
      of frame ~8600 destroys the plants at 76,70 and 72,73; 609/610) and
      the lab fell. The play now builds a margin (seven plants south and
      west of the base, later flak cannons and flak troopers); passes on
      the host again (Do_Win frame ~39000). The port's power test matches
      the exe (docs/findings.md "Power at low output").
- [x] BuildingClass::Mission_Attack (0x00446920), mission part
      (2026-12-07, 90b2049, 0776d42): defences re-acquire after losing a
      target (docs/findings.md "Building Mission_Attack"). On the way:
      AA/AG/LandTargeting in Can_Fire and Select_Weapon (fed3205), TEvent
      32/57 count placed buildings (3d287c3), campaign AI node placement
      0x00458B10 and trigger action 60 "sell building" (395313b). ALL03,
      ALL05, SOV05 and SOV01 replayed without stand-ins (f1534a6,
      ddb8651).
- [ ] SOV03 without its four stand-ins (the lab guards): the beacon is
      built at the sold lab's node and handed over; a stand-in-free
      draft fights the lab open but cannot afford Rhinos and flak both
      (docs/findings.md "Plays against defences that keep firing").
- [ ] SOV09 and SOV11 fail since the defences keep firing (prism towers
      kill the Yuris; the army dies on the way to the flak at 72,122):
      the play needs another route for SOV09; SOV11 waits for the
      bullet detonation test (BulletClass::AI 0x0045F710: ballistic
      shells burst at the edge of the target's cell and miss infantry)
      and Select_Weapon's AA-only secondary against ground targets
      (docs/findings.md "Plays against defences that keep firing").
- [ ] Not ported from Mission_Attack: the SAM= case, +0x534, vtable
      +0x3C8, +0x5AD, the FIRE_FACING re-ask, CLOAKED's vtable +0x3F0;
      Can_Fire's naval weapon pick (vtable +0x2BC); AircraftClass's own
      IsInAir; In_Range's line-of-sight test (0x004BBAA0) and elevation
      bonus (0x006C48F0) are approximated; TACTION_ALL_TO_HUNT (6, SOV05
      "Final Rush", SOV03 "Beacon Built"); a captured oil derrick gives
      no money; 0x00458B10's Rules +0x78C overlay exception and the
      upgrade case.
- [ ] Recalc_Power (0x004F2CC0): the campaign filter of undiscovered
      buildings (TechnoClass +0x373, set on discovery ~0x006C24B8 and at
      creation from the cell's shroud 0x006D8156) is not ported, nor is
      +0x373 ever set; the exe's +0x74 test is IsActive (+0x7D) in the
      port.
| SOV08 | yes | White House destroyed by the start force (real) | yes | its 29 defenders (Vlad2, within 10 cells) | build a base and an army; the MCV deploys only away from its start cell |
| SOV09 | yes | the Yuris take the SEAL line (real, CaptureManager) | no (since 2026-12-07: the prism towers re-acquire and kill the Yuris on the way and at the president) | none | a new route (docs/findings.md "Plays against defences that keep firing") |
| SOV10 | yes | — | yes | GAWEAT (1) | attack for real |
| SOV11 | yes | the army clears the south gate (TESLA 106,121, two flak) | no (since 2026-12-07: the army dies on the way to the flak at 72,122; the port's bullet detonation misses infantry) | none | BulletClass::AI 0x0045F710, Select_Weapon |
| SOV12 | yes | final movie, credits | yes | GACSPH (1) | attack for real |

- [x] The failing play (SOV07): passes since the flak fix (2026-12-06).
- [ ] FootClass::Approach_Target (0x004C4C30): the ring search is ported
      for buildings (FootMission.cpp Approach_Ring) without the path
      length test (0x0042AA30), the bridge/level parts and with a port
      margin of half a cell; cells on or under a bridge are skipped
      (ALL04's destroyers found no path to one, and
      Is_Destination_Reachable answers yes everywhere for ships: the
      naval zones need a look); other targets still go to their cell.
- [ ] Spy infiltration (0x00452390): the flags, the tech recheck and
      (ALL05 agent) the power blackout (0x004F5800, timer +0x1EC, Rules
      SpyPowerBlackout, its EVA lines) are ported; the radar reset
      (0x004F5880), the superweapon reset (0x0069EBB0), the money theft
      and the other EVA lines are logged unported. The disguise is
      honoured by the threat scan (Is_Disguised_To vtable +0xC4,
      DetectDisguise=); not: the AI's chance on a target whose +0x184
      timer runs (Rules +0xC08), the cell sensors (+0xAC), PermaDisguise
      (InfantryClass 0x00509330 / TechnoClass 0x006C1A70), the guard
      scans' and Can_Enter_Cell's disguise tests, the drawing.
- [x] Powered= defenses at low power or in a blackout (ALL05 agent:
      BuildingClass Is_Powered_On 0x00450360 / Can_Fire 0x004443B0).
      Not kept: overpowering (+0x54C), the +0x3FC timer, NeedsEngineer=,
      the occupants and +0x135D/+0x5D8 fire errors.
- [ ] Tanya's C4 (MISSION_SABOTAGE) on a 1x1 building: she walks to the
      neighbouring cell and stays (WalkLocomotion Set_Head_To 0x0071F590
      forces the spot only for missions 7/8/9/0xB/0x19, and
      Find_Infantry_Spot refuses building cells), so Per_Cell_Sabotage
      never runs; find how the exe gets a C4 infantry into the cell
      (ALL05 does not need it).
- [ ] Trigger action 40 (Resize Player View, 0x006B1650): the radar
      rebuild (0x00631D40/0x00634030), the building blips (vtable
      +0x42C) and the EVA line are not ported.
- [ ] Zones after a destroyed wall: the port rebuilds all zones
      (Map_Init_Zones) instead of ResetZones 0x0054FB20 /
      RecalculateSubZones 0x00566340 (measure on the G3).
- [x] Mind control (agent I): CaptureManagerClass, MindControl warheads,
      links, saved in the CaptureManagers vector; SOV09 and SOV11 won.
- [ ] Mind control left out: the capture animation/"MindControlRing"
      overlay and the victim's mind-controlled anim, the AI's use of
      captured units, Yuri's Revenge's multi-control (MultipleControl,
      gamemd.exe). SpawnManagers are still not saved.
- [ ] SOV11 with the whole army (GIs stop 10 cells short of CARUS03,
      HTNKs block each other near 113,87; recheck with the Approach_Target
      ring search);
      the play uses the two Kirovs.
- [ ] The engineer's repair (vtable +0x3A4), multiplayer engineer damage.
- [ ] C4 on a bridge repair hut (0x00556520/0x00557090), the building's
      vtable +0x13C on planting; the infantry's +0x244 timer.
- [ ] Trigger actions still logged as unported in the missions: 6 (all
      to hunt), 11 (text, MessageListClass), 38 (make enemy), 55 (radar
      events), 74, 99, 103, 117 (in-game movie); team script actions 13,
      16 (patrol 0x006BB0F0), 21, 50.
- [ ] Team script action 16, patrol to waypoint (0x006BB0F0): Coordinate_
      Move to the waypoint's cell; every ftol(PatrolScan * 900) frames
      (Rules +0xE28, 14) the member with the highest LeadershipRating
      (type +0x544; alive, on the map, gathered or an aircraft) asks
      Greatest_Threat (vtable +0x36C, method 1, its coord), a threat
      becomes the team's target (Coordinate_Attack 0x006B9BB0), none
      returns to the waypoint. Needs an object target in TeamClass (the
      port keeps a cell). SOV09's Russian drop groups ("patrol to A",
      then Hunt) use it; since paratroopers no longer walk while falling
      they land and hunt straight away (2026-12-07).
- [ ] QEMU smoke check of a few missions (os9-emu) and the PowerBook
      (when the owner frees it).
      QEMU 2026-12-07 (2e9a786): ALL01 won by phase5-all01-win (Do_Win
      at frame 1433, score, ALL02 starts); ALL01 and SOV01 saved and
      loaded mid-mission through the dialogs (phase7-campsl-qemu.txt,
      SOV01 with the emblem click 300 300), the triggers fire on.
      **SOV01's play fails** (phase5-sov01-play, host too at 2e9a786):
      the 51 E2 sent over the repaired bridge at frame 5099 never log
      "army at the Pentagon" (host still waiting at frame 133817; it won
      at frame 8265 in Phase 5). QEMU plays on past frame 84973 (no
      hang; findings).

## Phase 8 — Performance and minimum Mac (done 2026-12-07)

Exit criterion met on the PowerBook: a busy battle at 800x600 needs
17.4 ms busy per frame (49 fps) against the 33 ms budget (with
render_dirty=1). Final requirements in docs/requirements.md; numbers in
docs/findings.md "Phase 8: performance and the minimum Mac" and
`docs/benchmarks/2026-12-07-phase8.json`. Hardware-acceleration spike
2026-12-01: docs/findings.md "Hardware acceleration on the PowerBook".

- [x] First benchmark on PowerBook G3 333, iBook G3 700 and Power Mac G4
      400 (2026-12-07, render_dirty=0; requirements.md "Measurements
      2026-12-07"; scripts `phase5-combat*.txt`, `perf-tactical*.txt`).
- [x] gfx_bench (Platform/ra2_gfxbench.c): RAM, CopyBits, VRAM, RAVE
      costs on the PowerBook. RAVE renderer rejected (fill 86-102 MB/s,
      readback 13 MB/s).
- [x] render_dirty merged from `phase8-hw-spike` (1da2c7a). The drawers
      ported since the spike checked with render_dirty=check on the host
      (combat, scrolling, super weapons, mode battle, super timers, the
      m6.5 battle) and on the PowerBook (combat): 0 unrecorded writes
      after recording the Tesla bolts, lasers and sparks (44efa66).
- [x] Three Macs measured again with render_dirty=1 (combat 640/800/1024:
      PowerBook 51/49/43 fps, iBook and G4 at the 60 fps cap); final
      requirements fixed (G3 300 MHz minimum for 640x480 and 800x600,
      128 MB with virtual memory, partition 120/96 MB).
- [x] Memory at 1024x768: SIZE 120 MB preferred, 96 MB minimum (ad62aad);
      ~27 MB free in a 1024x768 battle.
- [x] Screen left-overs after quitting: RedrawScreen after the mode
      restore (6d4a2a0); the iBook's desktop is clean after the runs.
      Siedler 4 PPC has the same shell (sdl.c): port it there too.
- [x] 32-bit screens: the 16 → 32 bit conversion through two byte tables
      for the changed rectangles only (6d4a2a0); combat on a 32-bit
      desktop as fast as in thousands on the iBook and G4. Not done: 8-byte
      stores and a PowerBook measurement (its LCD runs thousands).
- [x] Sound starts: two prefill frames at the start, two in the next
      mixer passes (7215481); battle frames over 40 ms 79 → 18.
- [x] Finder icon (b31afa0); iBook ATI driver and sound driver (Mac OS
      side, requirements.md).
- [x] DingusPPC 8.6 check (Power Mac 7600, 256 MB, Mac OS 8.6):
      phase8-dingus86.txt passes, start through the colour check, display
      switch, Sound Manager and Bink to the main menu, quit (findings
      "Mac OS 8.6 (DingusPPC)"). os9-emu.sh: DINGUS_RAM, sound into a null
      sink (b766eb7). macdbg cannot reach DingusPPC (no network backend).
- [ ] Owner's playtest of render_dirty=1, then make it the default
      (owner's decision 2026-12-01; docs/playtest.md "Teilweises
      Neuzeichnen"). Keep the whole-view path behind render_dirty=0 until
      the final phase D comparison. The requirements assume render_dirty.
- [ ] Every drawer ported later (mode 2's anims/radial indicators/shroud
      edges, tool tips, messages, anything that writes through `Lock`)
      must note its rectangles (Dirtyrec.h); run its autotest once with
      render_dirty=check.

Follow-ups (not blocking; performance beyond the exit criterion):
- [ ] Hardware scroll: keys scrolling on the PowerBook is 27 / 19.5 /
      15 fps at 640 / 800 / 1024 (busy 36 / 50 / 65 ms): screen → screen
      CopyBits for the moved view, present of the dirty rectangles
      straight from the composite, tile surface as a ring buffer (spike
      estimate: 800x600 keys 22 → ~40 fps).
- [ ] Sidebar (drawit 3.4-5.5 ms per frame on the PowerBook): the exe
      blits it only when it changed (0x00ABCD85, not ported).
- [ ] File reads in the audio zone: in the PowerBook battle one frame of
      337 ms (312 ms `file`) and two of 100-120 ms; find which stream or
      sample reads synchronously (music, EVA) and read ahead.
- [ ] 1024x768 against ra2ref in game (the front end matched in m2.5;
      the in-game picture was checked by eye on the PowerBook only).
- [ ] Load time: Init_Theater 2.4 s, Rule.Initialize 1.8 s, the used
      tiles 0.7 s on the PowerBook (Phase 4 item above).

## Phase 9 — Yuri's Revenge, then English (started 2026-12-07)

Order changed by the owner (2026-12-07): Yuri's Revenge first, English
when an English `language.mix` is available (none at hand). Plan and
milestones: docs/plan.md "Phase 9 plan".

m9.1 — build and start
- [x] Full decompile of gamemd.exe into `re/decomp-out/gamemd.exe/`
      (17,388 functions; some start-up functions are missing in Ghidra,
      docs/findings.md "Phase 9 start").
- [x] `RA2_YURI` build switch: CMake option (creator RA2Y), host_run.sh
      (`.host-out-yuri`, ra2md.ini at 800x600), os9-emu.sh (own working
      copy `ra2-yuri`), bundle with the YR data items and `*.yro`, port data
      from gamemd.exe (make_voxeldata.py knows both layouts).
- [x] `RA2/FileNames.h`: the INI names and the string table.
- [x] gamemd.exe's start-up archives (bootstrap, LANGMD, secondary, NTRLMD,
      LOADMD, AUDIOMD), rulesmd/artmd/aimd, the default mode (800x600 with
      more than 2 MB video memory), version 1.001.
- [x] YR main menu, single-player menu and exit question at 800x600 on the
      host identical to ra2ref (`tests/autotest/phase9-yr-menu.txt`; the
      popup's DIALOGN.PAL).
- [x] ra2ref: Yuri's Revenge runs at 800x600 (not at 640x480 under Wine).
- [x] QEMU (Mac OS 9.2.2): phase9-yr-menu.txt with the Mac build passes
      (4 shots as on the host, 800x600).
- [ ] Open from the start-up: the flag test before the default mode
      (0x00887625, 0x00887598 < 5); YR's Init_Theater (GENERIC/ISOGEN are
      mounted at start, the theater's *MD.MIX via "%sMD.MIX" 0x00534A27);
      SIDEC%02dMD.MIX before SIDEC%02d.MIX (0x005350DB); the window title
      and class (game.exe "Red Alert 2"); the registry key YR reads
      (Platform/win32_registry.c seeds only Red Alert 2's);
      the intro and logo movies at the start (YR plays EA/Westwood logos
      with no [Intro] entry).

m9.2 — front end
- [x] Dialog layout (gamemd.exe 0x0060C0C0): no centring of a design
      area; only 12 popups are centred, and only in the game (0x0060B7A0).
- [x] Control frames: YR's Draw_Frame (0x006208F0) draws a bevel at
      thickness 2 (0xC5BEA7 / 0x807A68); 10 of the 11 call sites use it.
- [x] Faction choice 0x94: own palettes FSALG/FSSLG/FSBKGDLG.PAL
      (0x0072D9A0), YR rectangles (0x00608500), hints STT:AlliedCampaignIcon /
      STT:SovietCampaignIcon, emblems stop at frame 0 (0x4D7/0x4D8);
      identical to ra2ref except the slider (INI data).
- [x] Skirmish 0x102 and map choice 0x6B: MnScrnLCoopGameSetup /
      MnScrnLCustomizeBattle with their palettes (0x0060CF00, 0x0072CF40,
      0x0072D120).
- [x] "Einsatz laden" only with YR saves (0x00559C20, save version
      0x2B898).
- [x] tests/autotest/phase9-yr-frontend.txt passes on the host and in QEMU
      (PowerBook off); the German RA2 regression is unchanged.
- [ ] Trackbar grip 1 px further right than in ra2ref (the code is the same
      in both exes, so RA2 probably has it too; Ownrctrl.cpp 0x005FB270).
- [x] Load dialog with YR saves: loads gamemd.exe's skirmish save (m9.4,
      tests/autotest/phase9-yr-menuload.txt).
- [ ] Open, not reachable yet: credits,
      the WOL/network/score screens' YR art (0x0060CF00 table, notes in
      docs/findings.md), YR versions of the phase3 scripts.

m9.3 — skirmish
- [x] YR's skirmish columns Start and Team (dialog 0x102, GDlgSupp
      0x004E4E60..0x004E6030, Skirmish 0x006ACD60..0x006AE6E0): "???" /
      "---" / computer team D as in ra2ref, empty rows hidden; YR's modes
      Schlacht / Jeder gegen jeden / Team-Bündnis in the map choice 0x6B.
- [x] Yuri side interface: side index (Scen +0x34B8), Init_Side_Art
      0x00534FA0 (SIDEC%02dMD.MIX, UIMD.INI), Init_UI_Art 0x0072F350
      (UIBKGDY/RADARYURI), RADARY/BKGD*Y shapes, text colour, EVA Yuri
      voices, loading screen country 9 and MP palettes, yrii.pcx flag.
- [x] Session side after the scenario clear (0x0065EB40; both builds:
      a session always got the Allied art before).
- [x] CAMEOMD/CONQMD cached (0x00531680): YR cameos (dd6c333).
- [x] Combo text in the whole field (0x005F54FF): "???" on one line.
- [x] Short game counts the third base unit (PCV; 0x004F8440).
- [x] Yuri houses keep side 2 (HouseClass constructor 0x004F6455).
- [ ] Start/team choices into the game start (0x006AD3.., start
      positions and alliances), the TeamGame same-team check (0x457).
- [ ] Start markers on the map preview (skirmish and map choice).
- [ ] "Karte erstellen" (random map) in the map choice.
- [ ] Score screen YR art (yscore.pal, MP score bars by side 0x005CA110),
      in-game popups PUDLGBGA/S/Y by side (0x00621E90), dialog rects by
      side (0x00608500), OBSERVER.PAL/YRII.PAL (0x0072F350).
- [ ] YR loading screen: map preview and its INI part (0x00552D60).
- [ ] YR long-game defeat check (0x004F8440 adds a fourth count).
- [x] YR super weapons (host, tests/autotest/phase9-yr-super.txt;
      docs/findings.md "Phase 9 m9.3: YR super weapons"): Psychic
      Dominator, Genetic Mutator, Force Shield, Psychic Reveal, the AI's
      use of all supers (0x005098F0) and the force shield alert; CONQMD/
      CAMEOMD cached as in gamemd.
- [ ] Spy plane (0x0065EAB0): only logged.
- [ ] Dominator lighting, radar events, PreferredTargetCell/Type, the hard
      AI's second look, Msg:DominatorActive, FlashSidebarTabFrames.
- [ ] YR supers on the PowerBook (memory of the cached CONQMD/CAMEOMD,
      frame time of the dominator and mutator).

m9.3 — slave miner, Yuri's economy (docs/findings.md "Phase 9 m9.3:
slave miner")
- [x] SlaveManagerClass (SlaveManager.cpp): slaves out at the dock, ore
      search, harvesting (InfantryClass Mission_Harvest, HarvestRate=),
      unload with purifier bonus and AIVirtualPurifiers, reload, regen,
      freed slaves on the master's death; SMIN deploys into YAREFN and
      YAREFN undeploys to better ore; the AI builds SMIN (AISlaveMinerNumber=,
      YR AI_Unit), YR Money_Urgency on resource destinations, AI trigger
      Side 3 and YR's "either team is defense" rule, Yuri's house side 2.
      phase9-yr-ai.txt with YuriCountry: 110 unloads (11000 credits) by
      frame 30000, units and buildings built.
- [ ] Undeploy anim and sound (the port swaps building and unit at once),
      the player's own undeploy order (YAREFN UndeploysInto=; buildings do
      not read UndeploysInto= yet).
- [ ] Slaves into the dock cell: the port's infantry cannot enter a
      building's foundation (0x004764B0's traversable buildings), so slaves
      come out on the nearest free cell and count as home next to the dock.
- [ ] The Shovel sequence (DoType 0x26) beyond the port's DoType list.
- [ ] Player orders resetting the miner (0x006B0C80 from 0x004D5350 /
      0x004C6CB0), mind control / chrono of a master (0x007187A0,
      0x0054CA90), YR save games of the manager (0x006B1170 / 0x006B1300).
- [ ] HouseClass +0x158/+0x15C counters (0x00502A80 / 0x005025F0): the
      port counts on demand; the AI's extra refineries in the base plan
      (0x005054B0, AIExtraRefineries=).
- [x] The Yuri AI's base plan took NAPOWR: gamemd.exe 0x004FE3E0 takes
      ThirdPowerPlant= for side 2 (NAPSIS is Yuri's in rulesmd.ini).
- [x] Yuri AI against the original (docs/findings.md "Phase 9 m9.3: Yuri
      AI against the original"): the original wins at ~20900, the port at
      21170 (walker scatter, phantom infantry bits, ore under buildings,
      dock-cell paths).
- [ ] Compare the Yuri AI's Genetic Mutator / Psychic Dominator use with
      the original (the original fires the Mutator at ~20500 in
      phase9-yr-ai.txt); the port's miners undeploy more often than the
      original's (25 vs 3 by frame 21000).
- [ ] Slave miner on the PowerBook (frame time with 2-4 managers).

m9.3 — YR combat (units and buildings; docs/findings.md "Phase 9 m9.3:
YR combat")
- [x] Gattling (YTNK, YAGGUN): stages, RateUp/RateDown, the stage's
      weapons and looping sound, the building's rest decay
      (tests/autotest/phase9-yr-gattling.txt).
- [x] Mind control: node list (Damage= nodes, Mastermind 3), infinite
      control and overload damage/sound/sparks, Yuri Prime on buildings,
      the ring anim, MindClearedSound, AI capture fates
      (tests/autotest/phase9-yr-mind.txt).
- [x] Grinder: AI victims sent to the nearest grinder, refund to its house.
- [x] Cloning vats (both builds).
- [ ] Mind control: link drawing only while selected (the exe also draws
      each link for MindControlAttackLineFrames after the capture),
      screen shake on overload, MindControlDecision= of team types,
      PermaControlledAnimationType (dominator, super weapon agent), the
      bio reactor fate.
- [ ] Grinder: the exact path into the grinder's cell (Can_Enter_Cell
      0x0073F0A0), the passengers' refunds, the grinder's anim, the human
      player's "enter grinder" action (What_Action 0x0073FD50).
- [ ] Gattling: the spin-down sound controller (+0x4C0), the rate-up
      sound's audio random against the exe.
- [ ] Not started: Magnetron (IsLocomotor= warhead), Floating Disc drain
      and DiskLaserClass, Boris air strike (AirstrikeClass), Guardian GI and
      Siege Chopper deploy, Robot Tank PoweredUnit, Battle Fortress
      OpenTopped firing, Virus poison cloud, Brute, Psychic Sensor/Tower,
      Boomer.

m9.4 — YR campaigns (docs/findings.md "Phase 9 m9.4: YR campaigns")
- [x] YR trigger events 0x3A..0x3D (power full, entered or overflown by,
      techno type exists / does not exist), the 4th event token; low power
      real in both builds.
- [x] 702 waypoints in YR (reinforcements at DX, ST, ...).
- [x] Register_Event keeps only object events (both builds; repeating
      tags no longer fire every frame).
- [x] Team script actions 42 (change facing) and 50 (flash; the flash is
      not drawn yet).
- [x] ALL01umd won on the host (tests/autotest/phase9-yr-all01-win.txt;
      the dominator on Alcatraz is blown up by the script, no land path).
- [ ] SOV01umd (play notes in docs/findings.md "Phase 9 m9.4"): the
      naval part and the landing work. With the pillboxes around the time
      machine destroyed (the script uses `destroy`), "Give_Time to
      Russians" hands CATIME01 over and SP3.1 (full power, event 0x3A)
      is armed; the player must capture power plants. Open: the 10
      engineers of "Reinforce_10 Engineers" come by paradrop (PDPLANE to
      DK, 130,101) and the plane is shot down (smoke at frame 7147, no
      drop): check against the reference; the 3 landed engineers die on
      the way to the plants. "Detect_Player Has Time" (event 32, building
      type 314) does not fire after the hand-over: check the YR building
      type index (CATIME01 is 390 in RULESMD's list).
- [ ] ALL02umd: a scripted play (idle the player is overrun at frame 8163);
      team script actions 16, 60, 61, 62; trigger actions 74, 81.
- [ ] SOV02 and later: scripted plays; not tried beyond an idle start.
- [ ] YR trigger actions 0x76..0x91 (destroy all of a house, create at a
      waypoint, screen effect, super weapon charge, rebuild base nodes,
      ...), trigger actions 0, 16, 18, 32, 38, 99, 101, 111, 112.
- [ ] Team script actions 14 (load onto transport), 16 (patrol), 59 (YR:
      attack the building at a waypoint, 0x006ECA70); script action 46's
      building type index in YR (a French dreadnought shot a GAPILL).
- [ ] Draw the flash of team script action 50 (TechnoClass +0xD8).
- [ ] YR saves (PersistYR.cpp, merged from main): waypoints 101..701
      are not written (the image keeps game.exe's 101 at 0x632, YR has
      702 there), nor TEventClass's techno name (+0x38) of events 0x3C/0x3D.
- [ ] YR score screen art.
- [ ] ALL01: engineers get blocked by the PP1 team in area guard when sent
      one after the other (the script sends both at once).
- [ ] RA2 host failures not from m9.4: phase7-sov05-win ("Win Timer" did
      not fire by frame 27194) since merge b09241d (passes on 694cb58): the
      infantry scatter in WalkLocomotion (game.exe 0x0071EBDE ->
      ScatterContent 0x00476920, faithful as a call) makes the conscripts
      lose under pillbox fire. The scatter was checked condition by
      condition against game.exe (docs/findings.md "SOV05 and the
      walker's scatter"): faithful; its Scen.Random draws alone flip the
      battle. Play variants tried 2026-12-08 (Tesla troopers with the
      conscripts at the tower, 15 more conscripts before the tower / the
      75,46 group / the final sweep, waiting 2500 frames for the Ivan's
      bomb, attacking the IFV first): the tower falls, but the IFV between
      the two pillboxes at 75,46 survives every time (money runs out, the
      bomb does not clear the pillbox). Needs a new plan for 75,46 (e.g.
      the ported "Final Rush" hunt, todo above) or the reference's
      behaviour of the IFV. phase7-sov09-win (GHOST wait, frame
      4701) and phase7-sov11-win (time out) fail already on the pushed
      ec53df4 (before Phase 9's m9.3 work): older, open.
- [ ] RA2 host failures not from m9.4 (same frame on main and this
      branch): phase7-sov05-win ("Win Timer" did not fire by frame 27194;
      main f497e49, passed before the merge of it) and phase7-sov09-win
      (GHOST wait, frame 4701) / phase7-sov11-win (time out), both also on
      main before the YR saves merge.
- [ ] phase7-sov05-win fails since b09241d (walker scatter, 0x0071EBDE).
      The scatter matches game.exe (ScatterContent 0x00476920,
      InfantryClass::Scatter 0x00504120 checked, 2026-12-08); its nine
      Scen.Random draws alone flip the battle (docs/findings.md "SOV05 and
      the walker's scatter"). The play needs a robust plan (the tower
      pillboxes 41,33/41,36 before Yuri's riflemen, the IFV and pillboxes
      at 75,46), not a code change.
- [ ] TACTION_ALL_TO_HUNT (6) and AI_All_To_Hunt: port 0x004EC420 as it is
      (Queue_Mission Hunt, LiberateMember, garrison unload, house +0x190;
      gamemd.exe 0x00501400's techno +0x2C4 branch) together with the
      AI's Mission_Hunt; tried for SOV05 "Final Rush" (2026-12-08): the
      hunters did not come, 16 left.
m9.4 — YR saves (docs/findings.md "Phase 9 m9.4: YR saves",
re/formats/save.md "Yuri's Revenge")
- [x] gamemd.exe's Put_All order (0x0067D300) and every class extra and
      block size; tools/save_walk.py reads YR saves (save version 0x2B898)
      to the last byte, tools/save_compare.py compares them (--all: word by
      word, pointers by what they point at).
- [x] RA2_YURI build: saves and loads in gamemd.exe's format. The
      persisted classes keep game.exe's offsets; PersistYR.cpp maps them to
      gamemd.exe's (20 classes, the scenario and the map image); YR-only
      fields through `PersistImage::Raw()` (techno gattling/slave/mind
      control fields, the scenario's side index, the float veterancy).
- [x] New records: SlaveManagerClass (0x006B1170/0x006B1300, nodes),
      CaptureManagerClass in gamemd.exe's node format (0x00472720/
      0x004728E0); AirstrikeClass and DiskLaserClass skipped (not ported).
- [x] gamemd.exe's YR_SKIRMISH.SAV loads from the main menu and during a
      game and plays on (phase9-yr-menuload.txt, phase9-yr-load-windows.txt);
      the port's own YR saves round-trip (phase9-yr-persist.txt; YRTEST and
      YRTEST2 equal except cell tints and Tactical's redraw flag).
- [ ] After a load the scenario's map triggers and tags come back (3 in
      XMP29U2: the save had none left, the port re-reads the map and only
      Free_Houses' triggers go). Check against game.exe/gamemd.exe's
      Clear_Scenario order; RA2 likely has the same.
- [ ] Cell tints after a load (+0x110..+0x114): the port writes 1000/1000
      where gamemd.exe has the scenario's green/blue (800/680); the
      port's lighting model, not the format.
- [ ] YR types not in the port's rules (AnimTypes D, WCLBOLT2, MINDANIMR,
      weapons CRSuperMindBlast, UC*): the records' pointers go to 0.
- [ ] Fields of classes not exercised yet (no objects in the test saves):
      Bullet, Particle, Jumpjet/Rocket locomotors, TAction text, Trigger
      (from the YR layouts and code, not checked against a save); a YR
      campaign save (ScenarioClass campaign fields, Scen variables).
- [ ] Mac build: YR save/load on QEMU and the PowerBook.

English (m9.5)
- [x] English data: the owner's Steam install (path in local.env only;
      docs/findings.md "Phase 9 m9.5: the English Steam install"). Same data as the
      German install except the language archives (language.mix,
      langmd.mix) and the movies; game.exe/gamemd.exe the same builds
      (1.006/1.001, same time stamps) with the CD checks patched out and
      English resources. The port runs it unmodified.
- [x] Test set-up for other installs: tools/autotest_ini.py writes the
      entries the scripts depend on (the Steam RA2.INI is the factory one:
      intro, no skirmish set-up); tools/host_run.sh finds the items
      regardless of case (MULTI.MIX, MOVIES01.MIX, RA2.INI on Steam).
- [ ] **German Steam version: test it too** (owner, 2026-12-08). It is the
      easiest legal way for most people to get the port's data, so check
      that it is the same as the reference install (hashes of the MIX
      files, the exe resources) and that the port runs it unmodified,
      including Yuri's Revenge; docs/requirements.md then names it as the
      recommended source.
- [x] GetDateFormat/GetTimeFormat for English: en-US "12/8/2026",
      "10:56:09 AM" as the reference under Wine (Platform/win32_file.c).
- [x] English Mac build (`retro68/build-english-debug`, bundle from the
      Steam install; icon step VERBATIM, deepest icon of at most 8 bits).
      Host: the 86 phase 2-7 scripts give the same results as German
      (except phase7-menuload: no save in the Steam install). QEMU 9.2.2:
      phase3-menu, phase3-skirmish, phase5-build pass. PowerBook (project `ra2-en`,
      archives as Finder aliases of the German folder): phase3-menu,
      phase5-build pass.
- [x] English Yuri's Revenge (`retro68/build-yuri-english-debug`, host
      `RA2_YURI=1 RA2_LANGUAGE=english`): phase9-yr-frontend passes on the
      host with English texts.
- [ ] gamemd.exe coverage: second look (Phase 0 note).

m9.6 — Yuri's Revenge on the PowerBook
- [x] RA2_FAST yields once per frame on the Mac (694cb58): without it
      macdbg's agent stopped answering during a fast test game.
- [ ] **Freeze on the PowerBook in phase9-yr-ai (Yuri player vs Soviet AI,
      2026-12-08, build before the Yuri AI fixes):** the game ran ~13 min
      (game frame ~19700), then the Mac stopped answering on the network.
      The free memory of the game partition was ~10 MB after the YR load
      and fell to 7.5 MB (RA2 at 800x600: ~32 MB free in combat, Phase 8);
      YR caches more (CONQMD/CAMEOMD since m9.3, rulesmd/artmd). Fetch the
      Mac's RA2PPC-Debug.log after the restart; measure the memory and
      decide the partition size / caching for YR (docs/requirements.md).
- [ ] YR frame rate on the PowerBook (Phase 8 budget: busy battle at
      800x600 within 33 ms busy per frame), the 8.6 check (DingusPPC).

## Final polish (later)

Small deviations found while comparing with Windows go here.
