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
      readers; palettes, fonts,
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
- [ ] Movies still open: sound (BinkSetSoundSystem once the sound system
      exists, Phase 3; the shim's DirectSound path is untested on the Mac),
      Escape (WWKeyboardClass), subtitles (0x0069B190), the VQA player
      (0x005A1010), the TV as the real control 1818 of the menu dialog
      (Static procedure 0x005F2B50, paint 0x005EE460; Phase 3), RAD's exact
      YUV rounding (6-9 % of the pixels one 5-bit step off), the obfuscated
      intro command-line switch (0x005D8390). Profile on a release build.
- [x] m2.5 shell borders above 800x600 (2026-11-28, docs/milestones/m2.5):
      `Fill_Shell_Borders` 0x006F34D0; at 1024x768 on the PowerBook the
      frame sits at (112, 84) on black, as in ra2ref. Phase 2 done.
- [ ] Release of the shell art (0x006F1D20).
- [x] m2.3 front-end pointer (2026-11-28, docs/milestones/m2.3):
      WWMouseClass (`RA2/Wwmous.cpp`), mouse palette and Init Mouse, DoBlit's
      Draw_Mouse/Erase_Mouse, the window cursor 104 (`Platform/cursor.c`,
      `tools/make_cursors.py` → RA2Cursors.dat); PowerBook = reference, 0
      differing pixels. The mouse thread runs from the message pump.
- [ ] Mouse still open: MouseClass (Set_Default_Mouse 0x0059F060,
      Override_Mouse_Shape, One_Time 0x0059F4F0, MouseControl 0x007E2AF8
      animations), the in-game MOUSE.SHP cursor against ra2ref, the
      0x00A40B30 sidebar offset in Draw_Mouse/Erase_Mouse; macdbg's
      screenshot shows the Finder instead of the game's full-screen mode.
- [ ] Rendering still open: translucent, Z-buffer, alpha and remap
      blitters; Z shapes in CC_Draw_Shape; 8-bit closest-colour tables
      (ConvertClass); the 0x8000 translucent text box (Surface vtable 0x1C);
      XSurface pixel/line/rect drawing (logged stand-ins); `Draw_Box`
      0x004973D0 and the other text functions listed in fnt.md; the
      ra2.str fallback of the string table; the audio clock (WinMM stands
      in); the wide printf formatter belongs in the platform layer.
- [x] Autotest timing (m2.3): `shot` waited for the next shown picture,
      and a static screen shows none, so the menu shot of m2.1/m2.2 came
      ~24 s late; `shot` now takes the current picture after 500 ms
      without a new one (`ra2_autotest.c`). The waits themselves were
      right.
- [ ] No Cam Link on the Linux host (`/dev/video0` missing at m2.1); the
      milestone pictures are the game's own surface.
- [ ] Platform: `WideCharToMultiByte`; window activation now comes with the
      first `ShowWindow` (game.exe ignores WM_ACTIVATEAPP before
      MainWindow is set); a mode change resizes the full-screen pop-up.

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
      Select_Game choices 2, 3 and 8-0xB (m3.5, WOL/LAN later).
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
- [ ] m3.5 skirmish setup and campaign choice: list boxes, combo boxes,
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
      Open (skirmish): the country/colour/flag lists and choices
      (GDlgSupp.cpp 0x004D16D0, 0x004D1EA0, 0x004D2300, 0x004D1820,
      0x004D23C0, 0x004D1A90, 0x004D2480, 0x004D13B0, 0x004D1230,
      0x004D2700, 0x004D1C70, 0x004D2900); MPGameModeClass and the
      map scan (0x005B6EC0, 0x005C34D0, 0x005C7C30, 0x005C6600), the
      mode/map labels and the preview (PreviewClass, RandMap.img,
      0x005C7570); hiding the rows the map has no room for (0x00683920,
      0x006836F0) and TXT_SCENARIO_TOO_SMALL; the map choice dialog 0x6B
      (0x005C6960); the mode's setup check (vtable +0x14) and the
      session's player list (0x00672A30, 0x00672AE0, 0x00A3D2DC..);
      the rest of 0x0066F3A0/0x00670380 (Color, Side, GameMode, [LAN],
      [WonlinePref], serial and phone book); starting the game; the
      darker edit/combo backgrounds, the 1 px taller combo fields and
      the 1 px check box/grip offset against ra2ref.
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

## Final polish (later)

Small deviations found while comparing with Windows go here.
