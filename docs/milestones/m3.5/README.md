# m3.5 — Campaign choice, load dialog, skirmish setup (2026-11-29, in progress)

The single-player submenu now leads somewhere:
- **Neue Kampagne** opens the faction choice (dialog 0x94). It has the Allied and Soviet emblems, the hover animation and the difficulty slider (Campaign.cpp: Init_Campaigns 0x005127F0, Campaign_Procedure 0x005147A0, the faction art 0x006F2C40).
- **Einsatz laden** opens the load dialog (0xB7, LoadOptionsClass 0x0053B770). It lists the save games with their description, date and time, read from the summary property set of the save's compound file (Loaddlg.cpp, Scenario.cpp SavegameInformation, Platform/win32_storage.c). "Laden" logs "unported: load the saved game" and stays in the dialog, because there is no game state yet.
- **Gefecht** opens the skirmish setup (0x102, Skirmish.cpp). It has player rows, AI combo boxes, check boxes, sliders, the buttons and tool tips. Countries, colours, flags, maps, the map preview and the map choice dialog 0x6B are still missing. They are the last part of m3.5.

Build `retro68/build-german-debug`. Scripts:
- `tests/autotest/phase3-campaign.txt`
- `tests/autotest/phase3-load.txt`, which needs `ALL01T.sav` of the install. It is now in the bundle; a build dir from before 9f00d61 needs `cmake -U RA2_DATA_ITEMS`.
- `tests/autotest/phase3-skirmish.txt`

## Verified

All runs are at 640x480 and compared with the original under Proton (ra2ref). The masked area is the warning box at 496,36,616,106. The faction choice and the load dialog have no TV movie, so the rest of the screen is compared.

| Screen | Host | QEMU 9.2.2 | PowerBook G3 |
|---|---|---|---|
| Faction choice | 100 % | 100 % | 100 % |
| Faction choice, "Schwer" | 100 % | 100 % | 99.72 % |
| Load dialog | 100 % | 99.96 % | 99.94 %, only the save's file time, which the upload sets |
| Single-player menu (TV masked) | — | — | 98.82 % |
| Skirmish setup (partial) | 96.64 % with masks | — | 90.13 % without masks: map, preview and the country, colour and flag columns are still empty |

All three scripts pass on the PowerBook, and the game quits cleanly.

| Faction choice | Load dialog |
|---|---|
| ![](powerbook-02-faction.png) | ![](powerbook-04-load.png) |

| Skirmish setup (partial) | AI list open |
|---|---|
| ![](powerbook-05-skirmish-partial.png) | ![](powerbook-06-skirmish-ai-list.png) |

Load dialog, Windows | PowerBook | differences (magenta):

![](compare-ref-powerbook-load.png)

## Found on the PowerBook

The first PowerBook run of the load script passed, but its shots showed "Einsatz laden" greyed out. `ALL01T.sav` had never reached the Mac: the build dir still had the old cached `RA2_DATA_ITEMS`, so the bundle lacked the save. The script only clicks and shoots, so it could not notice.

## Open

- Skirmish: countries, colours, flags (GDlgSupp), MPGameModeClass and the map scan, the map preview, the map size limits, and the map choice dialog 0x6B. This is in progress.
- 800x600 shots of these dialogs on the PowerBook.
