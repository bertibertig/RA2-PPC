# m3.5 — Campaign choice, load dialog, skirmish setup (2026-11-29)

The single-player submenu now leads somewhere:
- **Neue Kampagne** opens the faction choice (dialog 0x94). It has the Allied and Soviet emblems, the hover animation and the difficulty slider (Campaign.cpp: Init_Campaigns 0x005127F0, Campaign_Procedure 0x005147A0, the faction art 0x006F2C40).
- **Einsatz laden** opens the load dialog (0xB7, LoadOptionsClass 0x0053B770). It lists the save games with their description, date and time, read from the summary property set of the save's compound file (Loaddlg.cpp, Scenario.cpp SavegameInformation, Platform/win32_storage.c). "Laden" logs "unported: load the saved game" and stays in the dialog, because there is no game state yet.
- **Gefecht** opens the skirmish setup (0x102, Skirmish.cpp):
  - player rows with countries, colours and flags (GDlgSupp.cpp, HouseTypeClass [Countries]), AI combo boxes, check boxes and sliders;
  - the game mode (MPGameModeClass, mpmodes.ini) and the map with its preview (PreviewClass: Base64 + LZO from the map's [PreviewPack]);
  - rows the map has no room for are hidden (0x00683920, 0x006836F0).
- **Karte wählen** opens the map choice dialog (0x6B, Netshare.cpp) with the modes, the 177 maps of the map scan (0x00670C50: MISSIONS.PKT, *.PKT, *.MMX) and the preview. "Karte verwenden" takes the map back into the setup.

"Spiel starten" and "Karte erstellen" (random maps) only log "unported"; there is no game yet.

Build `retro68/build-german-debug`. Scripts:
- `tests/autotest/phase3-campaign.txt`
- `tests/autotest/phase3-load.txt`, which needs `ALL01T.sav` of the install.
- `tests/autotest/phase3-skirmish.txt`, which needs the *.mmx map packs.

The save and the map packs are bundle items now. A build dir configured before them needs `cmake -U RA2_DATA_ITEMS`.

## Verified

All runs are at 640x480 and compared with the original under Proton (ra2ref). The masks are the warning box (496,36,616,106) for the faction choice and the load dialog, and the status line (0,452,470,480) for the skirmish.

| Screen | Host | QEMU 9.2.2 | PowerBook G3 |
|---|---|---|---|
| Faction choice | 100 % | 100 % | 100 % |
| Faction choice, "Schwer" | 100 % | 100 % | 99.72 % |
| Load dialog | 100 % | 99.96 % | 99.94 %, only the save's file time, which the upload sets |
| Skirmish setup | 96.48 % | 96.48 % | 96.48 % |
| Map choice dialog | 99.42 % | 99.42 % | 99.42 % |
| Map picked | 99.39 % | 99.39 % | 99.39 % |
| Setup with the new map | 96.43 % | 96.43 % | 96.43 % |

The rest of the skirmish setup's difference is the edit, combo and list backgrounds: they are about half as bright in the reference, and the cause is still open. The AI list cannot be compared, because under Wine the reference opens it narrow and garbled.

On the PowerBook, the map scan at the start takes about 3.2 s for 177 maps.

| Faction choice | Load dialog |
|---|---|
| ![](powerbook-02-faction.png) | ![](powerbook-04-load.png) |

| Skirmish setup | Map choice |
|---|---|
| ![](powerbook-05-skirmish.png) | ![](powerbook-06-map-choice.png) |

| Setup with "Sturm in der Vorstadt" | AI list open |
|---|---|
| ![](powerbook-07-skirmish-new-map.png) | ![](powerbook-08-skirmish-ai-list.png) |

Map choice, Windows | PowerBook | differences (magenta):

![](compare-ref-powerbook-map-choice.png)

Load dialog, Windows | PowerBook | differences:

![](compare-ref-powerbook-load.png)

## Found on the PowerBook

- **The save never reached the Mac.** The first PowerBook run of the load script passed, but its shots showed "Einsatz laden" greyed out. The build dir still had the old cached `RA2_DATA_ITEMS`, so the bundle lacked the save. The script only clicks and shoots, so it could not notice.
- **The message pump hung on the G3.** "Karte wählen" sometimes left the skirmish screen stuck in its closing transition: three of five runs with tool tips on. The three typed-text statics of the setup (30 ms timers) refilled the message queue faster than the G3 handled it. `Process_Windows_Messages` (0x005B5EE0) loops until the queue is empty, so it never returned. Since 14a10b4 it ends after 100 ms. Afterwards 4 of 4 runs pass, with the same numbers as host and QEMU (docs/findings.md, "Message pump on the G3").

## Open

- Starting the skirmish (Phase 4/5).
- "Karte erstellen" (random maps).
- The mode's setup check.
- [LAN], [WonlinePref] and the serial/phone book settings.
- The darker edit, combo and list backgrounds of the reference.
- The 1 px offsets of the check boxes, the slider grips and the name edit.
- The tool tip under a resting cursor right after a dialog opens.
- 800x600 shots of these dialogs on the PowerBook.
