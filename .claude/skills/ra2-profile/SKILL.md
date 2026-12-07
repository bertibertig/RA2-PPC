---
name: ra2-profile
description: Measure RA2 PPC performance on the real Mac OS 9 PowerBook with the built-in frame profiler (RA2_PROFILE build, RA2PROF.csv, tools/ra2prof_report.py), compare runs, and judge results against the G3 target budget. Use for any performance question, before and after optimizations, and when adding new screens or subsystems.
---

# Profiling RA2 PPC on Mac OS 9

**Owner's decision 2026-11-27:** the PowerBook runs Siedler 4 PPC for now;
RA2 has no hardware until the owner frees it. Until then the profile build
can only be checked for running in the RA2 QEMU instance (`os9-emu`); no
performance numbers are taken.

## Rules

- Numbers only count when measured on the real PowerBook G3 (Mac OS 9.2.2).
  Emulators (QEMU, DingusPPC) do not model PPC cache, bus or QuickDraw
  timing; use them only to check that the profile build runs.
- Always compare like with like: same build type, same `options.cfg`, same
  scene, same display depth (log line `window surface format`), AC power,
  no other apps open on the Mac.
- Keep a baseline CSV per scene in `retro68/perf-baselines/` (git-ignored)
  named `<scene>-<commit>.csv`.

## Profiler pieces

- `retro68/Platform/ra2_prof.c/.h` (from Siedler 4 PPC, originally JA2's
  ja2_prof.c): compiled in with `-DRA2_PROFILE=ON` (`retro68/build-profile`);
  otherwise every call compiles away. A frame is the time between two
  pictures shown (the shell's Present), not a main-loop iteration. Time
  base = PPC `mftb`, calibrated against `Microseconds()` at startup.
- Zones (inclusive; nested zones count inside their caller), see the enum
  in `ra2_prof.h` and the names in `ra2_prof.c`: `events`, `logic`,
  `audio`, `video` (Bink), `render` (scaling/conversion into the window),
  `blit` (DirectDraw Blt/BltFast), `present`, `decode` (LCW/LZO), `file`,
  `idle`, `tactical`, `voxel`, `shapes`, `sidebar`, `yield`, the
  tactical passes `tiles`, `shroud`, `overlay`, `terrain`, `layers`
  (objects), `scroll` (mode 0 shift), `tcopy` (Tile→Composite), `drawit`
  (sidebar/tab), `doblit` (Blit_Display), plus `frame`.
  Zones beyond the platform ones are placeholders until the game code
  that fills them is reconstructed; rename them then.
- Markers: `RA2_PROF_MARK("name")` at screen transitions (title, main_menu,
  map_load, game). Add one for each new screen.
- New subsystem? Wrap its per-frame entry in `RA2_PROF_BEGIN/END` (C++:
  `RA2ProfScope zone(RA2_PROF_...)`) with an existing zone, or add a zone
  to the enum and to the name table.
- Memory: `FreeMem()` sampled every 30 frames; `min_free_kb` in the CSV.
- `yield`: each WaitNextEvent that hands the CPU to other processes (SDL
  patch 0003, every `yield_ticks`, default 600). Profile builds log every
  process with its `processActiveTime` at start and end (`process:` lines
  in RA2PPC-Debug.log).

## Options (`options.cfg` beside the app)

```
profile_frames=600     # quit cleanly after N frames (0 = until the script quits)
profile_label=menu     # tag stored in the CSV
```

## Workflow

1. Build: `cmake -S retro68 -B retro68/build-profile -G Ninja
   -DCMAKE_TOOLCHAIN_FILE=$TC -DRA2_INSTALL_DIR="$RA2_INSTALL_DIR"
   -DRA2_LANGUAGE=german -DRA2_DEBUG_BUILD=ON -DRA2_PROFILE=ON &&
   cmake --build retro68/build-profile`
2. Run it through machw.py (`mac-hw-test`), which uploads the options,
   deletes the old outputs, runs the app until it quits and fetches the
   CSV: `python3 tools/machw.py autotest tests/autotest/<scene>.txt --build
   retro68/build-profile --out .hw-out/<scene> --set profile_label=<scene>`.
   With `profile_frames` set the app exits by itself.
3. The CSV is `<out>/RA2PROF.csv`.
4. `python3 -I tools/ra2prof_report.py <csv> --budget-ms 33` or
   `python3 -I tools/ra2prof_report.py <baseline.csv> <new.csv>`;
   `--segments` gives mean per zone, fps and busy time for each span
   between two markers (autotest `mark <name>`).
   Redraw speed: `tests/autotest/perf-tactical.txt` (still, keys, edge,
   jump) with `--put "<install>/ra2.ini"` (machw uploads it raw into the
   Mac folder first; otherwise the Mac's ra2.ini picks another map).
5. Report mean/p95 per zone and the delta against the baseline.

## Budgets

The minimum target is a G3 at ~300 MHz with 128 MB (docs/requirements.md,
confirmed in Phase 8); the PowerBook G3 Lombard (333 MHz) is close to it.

- Judge busy time (`frame` minus `idle`).
- Red Alert 2 runs its logic at the game speed's fixed rate (lockstep) and
  draws one picture per logic frame (at most 60 a second); judge `logic`
  and the whole frame at 800x600.
- Budgets (Phase 8, 2026-12-07, PowerBook, render_dirty=1): busy battle
  (`phase5-combat-800.txt`, `phase6-battle.txt`) under 33 ms busy per
  frame (measured 17.4 / 17.7 ms), p95 under 40 ms; still view at the
  60 fps cap; scrolling has no budget yet (19.5 fps keys at 800x600,
  follow-up "Hardware scroll"). Compare against
  `docs/benchmarks/2026-12-07-phase8.json`; a new subsystem must not move
  these by more than ~1 ms.
- Three Macs at once: the PowerBook (project folder), the iBook G3 and
  the Power Mac G4 (their `project_playtest` folders), as in
  docs/requirements.md "Measurements after Phase 8".
- For a slower approximation, disable the L2 cache in the PowerBook's
  control panel for a run and label it (`profile_label=<scene>-noL2`).

## Deeper analysis

When a zone is too slow and the cause is not obvious, add finer
`RA2_PROF_BEGIN/END` pairs around the suspect calls (temporarily reuse a
zone id) rather than guessing; remove them afterwards.

## Status (2026-11-27)

Taken over from Siedler 4 PPC with the platform layer in Phase 1; builds,
not yet run with `RA2_PROFILE=ON`.
