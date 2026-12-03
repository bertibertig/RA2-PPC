# m7-pre1 — Phase 7 interim: save games, campaign, skirmish (2026-12-03)

Interim release of RA2 PPC, the Mac OS 9 PowerPC port of "Alarmstufe
Rot 2" (game.exe 1.006, German data), reconstructed from the Windows
executable. **Phase 7 is not finished yet.** The headline of this
interim release: **saving and loading works, and save games written by
the Windows original load on the Mac** and play on. Units now pick their
targets on their own as in the original, mind control works, and every
skirmish map and both skirmish modes start.

Frame-for-frame identity with the Windows original (same per-frame sync
hash) is a separate final phase; small differences in timing and
placement remain.

**Tested in QEMU (Mac OS 9.2.2) and on the Linux host build only.** This
release was not run on the PowerBook (the hardware is busy); frame rates
are therefore not measured for it.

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

## What's new since m6

### New features

- Save games:
  - Escape → "Speichern", "Laden" and "Löschen" in a game, and "Laden"
    in the main menu, with the original's dialogs and descriptions;
  - the files are the original's format (compound file, LZO blocks):
    **Windows saves load on the Mac** (tested with two skirmish saves and
    the ALL01/SOV01 saves of the original) and the game plays on with
    the same units, buildings, money, sidebar, AI teams and mission
    triggers;
  - saving needs little memory (the state is packed 64 KB at a time).
- Campaign:
  - engineers capture buildings, Tanya's C4 blows up buildings, spies
    disguise themselves;
  - mind control: Yuri's victims change sides and are released when
    he dies;
  - units pick their targets on their own as in the original
    (guard, area guard, opportunity fire);
  - many missions' special triggers and team actions now work (house
    change, weapon at a waypoint, tags of deleted teams).
- Skirmish:
  - all maps of the install start, with "Schlacht" and "Jeder gegen
    jeden" and the set-up options (money, units, crates, superweapons,
    short game, game speed);
  - every computer player builds its base.

### Bug fixes

- After loading, the power plant and construction yard animations were
  drawn in wrong colours, and on the Mac the command bar and the radar
  buttons stayed empty.
- A crash when the next mission was loaded while the computer player
  was still producing (ALL04 → ALL05).
- A crash when many infantry units were queued in the sidebar (host
  build; the queue count text).
- Some projectiles and darkened effects disappeared behind buildings.

## Platform status

- QEMU (Mac OS 9.2.2), this release's code: a Windows save
  (SAVE4823.SAV, 22 324 objects) loads and the game plays on for 60 s
  with correct graphics, command bar and sidebar (in that minute the
  computer's infantry destroys the construction yard; not yet compared
  with the original); saving and loading
  through the in-game dialogs. Smoke tests only, not a speed measure.
- Linux host build: four Windows saves load and play on; port save →
  load; all skirmish modes; the campaign missions ALL01–ALL12, SOV01–SOV06
  and SOV08–SOV12 are won by
  scripted test players (a few with test stand-ins where the scripted
  player cannot yet do what a human would, see docs/todo.md).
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

Full changelog: https://github.com/bertibertig/RA2-PPC/compare/m6...m7-pre1

License: GPL-3 (with EA's additional terms for files with EA code,
docs/licenses.md).
