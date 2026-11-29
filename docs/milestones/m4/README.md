# m4 — Map and display, Phase 4 exit (2026-11-29)

A skirmish map loads and shows as in the original, and scrolling works (m4.1–m4.6, docs/plan.md Phase 4):

- **m4.1 map loading:**
  - the scenario INI and the map's rules overrides
  - theaters, the TMP tile sets and the used tiles
  - the cells with their heights
  - `[Lighting]` and the light converts
- **m4.2 tactical view:**
  - the iso tiles with the Z buffer
  - cliffs, overlays, ore and smudges
  - the shroud and its edge
  - the start view (Center_Map)
  - keyboard and screen-edge scrolling
- **m4.3 sidebar:**
  - the display class chain GScreen → Map → Display → Radar → Power → Sidebar → Tab → Scroll → Mouse
  - the sidebar art, the tabs, the credits counter and the power bar
- **m4.4/m4.5 objects:**
  - houses and start units
  - units drawn as voxels through the voxel image cache, with turrets, barrels and shadows
  - infantry and buildings as SHP through the Z-read alpha blitters, with house colours and lighting
- **m4.6 terrain objects:** trees and the other terrain objects (TerrainClass), with shadows.
- **Load time on the G3:** the skirmish load takes 6.9 s, down from 110 s. The fix is pooled malloc/new (`Platform/mac_alloc.cpp`) and fewer File Manager calls (docs/findings.md, "Load time on the G3").

Build `retro68/build-german-debug`, main 3964d51. Scripts: `tests/autotest/phase4-load.txt`, `phase4-terrain.txt`, `phase4-objects.txt`, and `phase4-exit.txt`, which seeds the game like the reference run through the new `env` command.

## Verified on the PowerBook G3 (640x480)

All four phase4 scripts pass on the PowerBook: load, terrain, objects and exit. Comparison of `phase4-exit` (map MP06T2, seed 0x01D1B1A1, computer Africans) against the original under Proton (ra2ref), with units not masked:

| Picture | PowerBook | Host |
|---|---|---|
| Start, whole screen | 99.31 % | 99.34 % |
| Start, tactical view | 99.10 % | — |
| Start, sidebar and command bar | 99.70 % | 99.85 % |
| Scrolled with the keys (tactical overlap, aligned) | — | 99.37 % |
| Scrolled at the screen edge (aligned) | — | 99.13 % |

The host build also gave 99.59 % at 800x600. Terrain, trees with their shadows, cliffs, roads, the shroud edge, the MCV and the tanks match pixel for pixel. The remaining differences:
- the infantry's facing (the reference's GIs turn after Unlimbo: game logic, Phase 5)
- the in-game mouse pointer (not ported yet)
- the power bar's top segment
- the credits counter, which still counts up at the time of the shot

| Loading screen | Start (Insel des Krieges) |
|---|---|
| ![](powerbook-01-loading.png) | ![](powerbook-02-start-mp.png) |

| Scrolled to the corner | Objects after scrolling |
|---|---|
| ![](powerbook-03-scrolled-corner.png) | ![](powerbook-06-objects.png) |

| MP06T2 start | MP06T2 after edge scrolling |
|---|---|
| ![](powerbook-04-exit-start.png) | ![](powerbook-05-exit-edge.png) |

MP06T2 start, Windows | PowerBook | differences:

![](compare-ref-powerbook-exit.png)

## Found on the PowerBook

- **The "freeze" on the first load** was Retro68's malloc: one NewPtr per block, and the Memory Manager walks all non-relocatable blocks on each one. Set_Map_Dimensions alone took about 580 s. The fix is the pooled allocator.
- **Random crashes** came at the first object draw or while scrolling, and never in QEMU. `BuildingTypeClass` left `BibShape` and two other shape pointers uninitialized, and the pool hands back old blocks unchanged. It was found with `tools/host_run.sh --asan` (a4c3a2f). New code now runs under ASan before it goes to the hardware.

## Open

- **Performance:** a full redraw takes ~80 ms on the G3 (Phase 8).
- **Not ported yet:**
  - ramps and slopes for units
  - building animations, health bars and the in-game pointer
  - Terrain AI (ore mines, falling trees; Phase 5, affects the frame CRC)
- **Not checked yet:**
  - the 800x600 run on the PowerBook
  - snow maps and ore mines against ra2ref
  - one tile pixel at 800x600 on the host
