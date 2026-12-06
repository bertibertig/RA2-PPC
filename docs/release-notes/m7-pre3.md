# m7-pre3 — Phase 7 interim 3: ALL05 and SOV07 playable (2026-12-07)

Third interim release of Phase 7 of RA2 PPC, the Mac OS 9 PowerPC port
of "Alarmstufe Rot 2" (game.exe 1.006, German data), reconstructed from
the Windows executable. **The Allied mission ALL05 can now be won
as the original intends:** spies black out the enemy's power so his
Tesla coils go offline, and disguised spies are left alone. Flak now
hits hovering rocketeers and Kirovs.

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

## What's new since m7-pre2

### New features

- Power matters for defenses: buildings with `Powered=` (Tesla coils and
  others) stop working while their owner lacks power.
- Spies: a spy entering a power plant blacks out its owner's power for
  a while (EVA reports it); a disguised spy is not attacked by enemies
  that cannot see through the disguise.
- Flak (flak cannon, flak trooper) bursts at the height of hovering
  targets such as rocketeers and Kirovs and shoots them down.

### Improvements

- ALL05 is won by the test player with spies and Tanya, without any test
  stand-ins.

Everything new since m6: see docs/release-notes/m7-pre1.md.

## Platform status

- QEMU (Mac OS 9.2.2), this release's build: a Windows save
  (SAVE4823.SAV) loads and the game plays on. Smoke test only.
- Linux host build, this release's code: ALL04, ALL05, SOV03, SOV09
  and SOV11 won by the test players; combat and save tests pass. SOV07
  was won with the flak fix alone; with the power rules of this release
  the test player's base runs one unit short of power during the big
  attack and the test times out.
  Earlier missions as in m7-pre1.
- Not tested in this release: the PowerBook, Mac OS 8.6, other Macs.

## Known issues

- SOV07: the test player's build order needs more power plants now that
  Tesla coils switch off without power (being adapted).
- SOV05 is currently not won by the test player ("Player Near Tower"
  does not fire; a regression since m7-pre1, under investigation).
- Spy infiltration of radar, superweapons and money is not ported yet;
  Tanya does not plant C4 on 1x1 buildings (she stops next to them).
- Superweapon countdowns are not shown on screen.
- Mind control lacks the ring overlay and the AI's use of captured
  units.
- From m6: the radar's mini map and its transmission movies, some EVA
  messages and sounds, selection box and tool tips are missing; short
  hitches when many sounds start at once; 800x600 below 30 fps in busy
  scenes.
- Not identical to the original frame for frame (final phase D).
- No multiplayer, Yuri's Revenge or English.

Details: docs/todo.md ("Phase 7"), docs/findings.md, docs/playtest.md.

Full changelog: https://github.com/bertibertig/RA2-PPC/compare/m7-pre2...m7-pre3

License: GPL-3 (with EA's additional terms for files with EA code,
docs/licenses.md).
