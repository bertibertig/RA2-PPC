# m5 — Simulation, first pass of Phase 5 (2026-11-30)

The game runs: units move, fight and die, bases are built, harvesters
bring in money, the computer opponent builds and attacks, aircraft fly,
superweapons fire, and a game ends with victory or defeat. All of it is
reconstructed from game.exe 1.006 in nine milestones (m5.1–m5.9) plus a
frame-rate pass on the G3.

**Phase 5's exit criterion is not met yet.** A whole skirmish and the
first two missions do not yet play *identically* to the Windows original
(same per-frame CRC). This milestone is the first complete pass; the
remaining differences are listed below and in docs/todo.md ("Phase 5").

- **m5.1 logic loop:** Main_Loop in the exe's order, LogicClass::AI,
  the event queue (EventClass, 46 types), selection, move/attack orders,
  the mission state machine, the per-frame sync hash and the tools that
  record the original's hash under Proton (`tools/ra2ref_crc.sh`,
  `tools/compare_crc.py`). The logic runs in the exe's FPU mode
  (53-bit, round toward zero: `_ftol` leaves it set).
- **m5.2 movement:** the path finder (A*, zones), Drive and Walk
  locomotors. The first two scripted orders (a tank over 13 cells, a GI)
  match the original on every frame (139 and 199 frames, 0 differences).
- **m5.3 combat:** weapons, Modify_Damage (x86 oracle: 20,000 of 20,000
  equal), bullets, anims, death. Damage per hit, hits to kill and fire
  rate match the original.
- **m5.4 production:** factories (power plant 486 frames and the money
  taken in all 55 steps as in the original), MCV deploy, placement,
  sidebar build clock, ore growth.
- **m5.5 skirmish AI:** house AI, base planning (its random draws match
  the original), AI production (the first buildings within one frame of
  the original), AI teams that attack.
- **m5.6 triggers:** tags, triggers, teams, scripts, the campaign start.
  ALL01 opens on the same view as the original.
- **m5.7 aircraft and the other locomotors:** flight, the SOV01 paradrop
  (22 paratroopers; the first 12 land as in the original), jumpjet, ship,
  hover, teleport, rockets, transports, scatter.
- **m5.8 economy:** harvesting and refinery docking (19 frames per bale
  and 1000 credits per unload as in the original), factory exits, the
  placement grid, repair, survivors.
- **m5.9 superweapons and the end:** nuke, lightning storm, iron curtain,
  chronosphere, paratroopers; victory/defeat, score screen.

Build `retro68/build-german-debug`, -O2, 640x480. Scripts: the 21
`tests/autotest/phase5-*.txt` (all pass on the host). The skirmish
scripts now pick the same map on every platform (fresh ra2.ini per run,
`expect_log`).

## Verified on the PowerBook G3 (640x480)

phase5-build, phase5-combat, phase5-economy and phase5-all01 pass on the
PowerBook. Frame times after the frame-rate pass (docs/findings.md
"Frame rate of the simulation on the G3 (Phase 5)"):

| Scene | Before | After |
|---|---|---|
| Economy | 29.7 ms per frame | 24.7 ms (40 fps) |
| Build | 30.3 ms | 24.8 ms |
| Busy combat | 40.8 ms (25 fps), slowest 947 ms | 28.6 ms (35 fps) |
| Logic alone | 5–6 ms | 0.5–0.7 ms |

The game holds its normal 30 frames a second at 640x480. 800x600 stays
below 30 fps (busy combat 24 fps: drawing). The causes found: the debug
log opened and closed the file per line (4 ms each), every production
change redrew the whole battlefield, and building art loaded in the frame
of placement.

The screenshots were taken before the frame-rate pass and before the
AI, aircraft and superweapon merges.

| Combat | Building clock |
|---|---|
| ![](powerbook-01-combat.png) | ![](powerbook-02-build-clock.png) |

| Barracks and infantry | Harvester unloaded |
|---|---|
| ![](powerbook-03-barracks.png) | ![](powerbook-04-harvest-unloaded.png) |

| Placement grid | ALL01 start |
|---|---|
| ![](powerbook-05-placement-grid.png) | ![](powerbook-06-all01-start.png) |

QEMU: phase4-exit, phase5-logic, phase5-combat,
phase5-move, phase5-build, phase5-economy, phase5-all01 and
phase5-sov01 pass. Host: all phase4/phase5 scripts pass except
phase5-combat-800 (needs an 800x600 ra2.ini).

## Not yet identical to the original

- The idle sync hash differs from frame 0 by one draw-order tie (four
  infantry and a tree); from frame 26 the AI's start units take another
  mission.
- The third scripted move (around a tree) plans an equally long but
  different path; the paradrop drifts after 19 frames for two planes.
- Particle systems are stubs (they draw random numbers in the original).
- The skirmish AI earns no money: its harvester finds no reachable ore
  (zone reachability, docs/todo.md m5.5); its first buildings come from
  the start credits.
- (Corrected 2026-12-01: the sidebar build clock is drawn on the host
  and the PowerBook — a light-blue 50 % cover that opens clockwise; it
  was misread as missing.)
- Not ported: the in-game options menu (Escape returns to the menu),
  aircraft docking and rearming, EVA speech (Phase 6), the dirty-cell
  system (a stand-in redraws changed cells).
