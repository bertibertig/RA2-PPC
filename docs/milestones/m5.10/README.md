# m5.10 — Phase 5 exit: playable (2026-12-02)

Phase 5 is complete under the owner's exit criterion (2026-12-01,
docs/plan.md): **playable, with an AI that works well and correctly**.
Frame-for-frame identity with the Windows original (same per-frame sync
hash) is the separate final phase D.

What the finishing pass after m5 added (docs/findings.md, docs/todo.md):

- **Skirmish AI**:
  - It builds its base on the cells the original picks: AI placement
    0x004F03C0, base area marking, power plant choice.
  - Its harvesters reach the ore over the high bridge (Check_Level
    0x004C8730) and unload.
  - It makes each team once, only when the team can reach its target and
    can be built, and gathers it before the attack.
  - It fires the Iron Curtain on its attack team and attacks within 4–6
    minutes.
  - Against a passive player it wins on all five fixed seeds within 20
    minutes. On seed 0x017E9022 it wins at frame 13725; the original wins
    at about 16320 with the same gather cells and the same Iron Curtain
    team.
- **Combat**:
  - particles and damage smoke, Tesla and Prism effects, veterancy,
    death animations;
  - blocked units attack the obstacle;
  - walls can be destroyed;
  - a unit in a cell where another one dies can still be hit (the
    cell's occupier list stayed whole);
  - cheaper A* with the same searches.
- **Campaign**:
  - ALL01 and SOV01 play from the start to the victory, the score screen
    (rank, par time, kills) and the next mission (ALL02, SOV02);
  - reinforcements arrive in transports;
  - bridges fall and are repaired;
  - the trigger order matches the original (ALL01 to frame 1500, SOV01
    to frame 570).
- **Interface**: in-game menu, controls, leaving a game, score picture,
  crates.
- **Port**:
  - FPS counter (`show_fps=1`, Command-F) at no measurable cost;
  - the desktop's display mode comes back after a crash;
  - a snow mission after an urban one fits in the G3's memory (GENERIC.MIX
    dropped).

## Verified on the PowerBook G3 (640x480, build-german-debug, 2026-12-02)

| Script | Result | Frame rate | Logic per frame (slowest) |
|---|---|---|---|
| phase5-ai-game (AI vs. passive player, seed 0x0017F21C) | pass, player defeated at frame 22081 | 41 fps* | 3.2 ms (34 ms) |
| phase5-fight | pass | 35 fps | 1.3 ms (62 ms) |
| phase5-build | pass | 39 fps | 1.0 ms (54 ms) |
| phase5-economy | pass | 38 fps | 1.7 ms (34 ms) |
| phase5-all01-win → score → ALL02 | pass | 34 fps* | 3.1 ms (29 ms) |
| phase5-sov01-play → score → SOV02 | pass | 30 fps* | 4.1 ms (457 ms at the ~50-conscript order, frame 4409) |

\* Scripts with RA2_FAST, which runs without the frame limiter. The
numbers there are the picture rate the G3 reaches, not the game speed.

All 31 phase4/phase5 scripts pass on the Linux host. After every run the
PowerBook is back at 1024x768.

## Still open (docs/todo.md)

- The ~0.46 s stall when about 50 units get one move order (SOV01 frame
  4409; the exe runs the same 70 searches).
- The AI builds no walls (the original builds 14–29), and two of its
  buildings still land on other cells than in the original.
- Second missions leave a largest free block of 3.4–5.3 MB. Phase 6's
  movie buffers need checking.
- EVA speech, the score's sound and movies (Phase 6). Save/load (Phase 7).
- Frame-exact sync hash (phase D).

## Screenshots (PowerBook, 640x480)

| AI attack on the player's base | Combat |
|---|---|
| ![](powerbook-01-ai-attack.png) | ![](powerbook-02-fight.png) |

| Base building | Harvester unloaded |
|---|---|
| ![](powerbook-03-build.png) | ![](powerbook-04-economy.png) |

| ALL01 won: score screen | ALL02 starts (snow) |
|---|---|
| ![](powerbook-05-all01-score.png) | ![](powerbook-06-all02-start.png) |

| SOV01: the Pentagon | SOV01 won: score screen |
|---|---|
| ![](powerbook-07-sov01-pentagon.png) | ![](powerbook-08-sov01-score.png) |

| SOV02 starts | FPS counter (Mac screen) |
|---|---|
| ![](powerbook-09-sov02-start.png) | ![](powerbook-10-fps-counter.png) |
