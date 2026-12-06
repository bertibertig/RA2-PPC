# m7-pre2 — Phase 7 interim 2: save games, campaign, skirmish (2026-12-06)

Second interim release of Phase 7 of RA2 PPC, the Mac OS 9 PowerPC port
of "Alarmstufe Rot 2" (game.exe 1.006, German data), reconstructed from
the Windows executable. Same feature set as m7-pre1 (save games that are
compatible with Windows, campaign, skirmish) with one fix: **deleting a
save game ("Einsatz löschen") no longer risks a crash**; its question
"Diesen Einsatz löschen?" shows the save's description.

Frame-for-frame identity with the Windows original is a separate final
phase. **Tested in QEMU (Mac OS 9.2.2) and on the Linux host build
only**, not on the PowerBook.

## Requirements

- A PowerPC Mac with Mac OS 8.6–9.2.2 (reference machine: PowerBook G3
  Lombard 333 MHz, Mac OS 9.2.2), 128 MB RAM or more, thousands of
  colours.
- Your own installed copy of Alarmstufe Rot 2 (German, patch 1.006). **No
  game data is included.** The port's data files (`RA2Cursors.dat`,
  `RA2Resources.dat`, `RA2Voxel.dat`, `RA2Fonts.dat`) are built from your
  copy with the tools in the repository (`.claude/skills/ra2-build`,
  "Outputs").

## Getting started

1. Build the bundle on Linux from your install (`ra2-build` skill), or
   copy the MIX files, `ra2.ini` and the port's `.dat` files into one
   folder on the Mac.
2. Put `RA2PPC` (from `RA2PPC.dsk` or `RA2PPC.bin`, MacBinary) and
   `options.cfg` into that folder and start it.
3. Save games are written into the same folder (`SAVE*.SAV`, file type
   `RA2S`). To continue a game saved on Windows, copy its `.SAV` file
   into that folder; it shows up in "Laden".

## What's new since m7-pre1

### Bug fixes

- The delete question in "Einsatz löschen" was formatted with a function
  that expects twice as wide characters as the port uses and could
  overwrite memory; it now builds the text safely.

Everything new since m6 (save games, Windows saves on the Mac, campaign
and skirmish work): see the m7-pre1 notes
(docs/release-notes/m7-pre1.md).

## Platform status

- QEMU (Mac OS 9.2.2), this release's build: a Windows save
  (SAVE4823.SAV, 22 324 objects) loads and the game plays on with
  correct graphics, command bar and sidebar. Smoke test only, not a
  speed measure.
- Linux host build, this release's code: save through the in-game
  dialog, then the delete question (phase7-delete-dialog.txt).
- Linux host build, m7-pre1's code (the only change since is the delete
  question): four Windows saves load and play on; port save → load; all
  skirmish modes; the campaign missions ALL01–ALL12, SOV01–SOV06 and
  SOV08–SOV12 are won by scripted test players (a few with test
  stand-ins, see docs/todo.md).
- Not tested in this release: the PowerBook, Mac OS 8.6, other Macs.

## Known issues

- Not yet won by the test players: SOV07 (flak cannot hit hovering
  rocketeers yet). ALL05 is only won with test stand-ins: spy
  infiltration (power blackout) and Powered= defenses going offline are
  not ported yet.
- Superweapon countdowns are not shown on screen; after loading a save,
  the countdowns are kept but not displayed.
- Unpowered Tesla coils still fire; target choice takes the nearest
  enemy instead of the original's threat score.
- Mind control lacks the ring overlay and the AI's use of captured
  units.
- From m6: the radar's mini map and its transmission movies, some EVA
  messages and sounds, selection box and tool tips are missing; short
  hitches when many sounds start at once; 800x600 below 30 fps in busy
  scenes.
- Not identical to the original frame for frame (final phase D).
- No multiplayer, Yuri's Revenge or English.

Details: docs/todo.md ("Phase 7"), docs/findings.md, docs/playtest.md.

Full changelog: https://github.com/bertibertig/RA2-PPC/compare/m7-pre1...m7-pre2

License: GPL-3 (with EA's additional terms for files with EA code,
docs/licenses.md).
