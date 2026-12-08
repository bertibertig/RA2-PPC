---
name: mac-hw-test
description: Deploy and run a RA2 PPC build on the real PowerBook G3 Lombard (Mac OS 9.2.2) through macdbg (MacDbgAgent on the Mac, macdbg MCP/CLI on Linux; project `ra2`, target `powerbook-g3-ra2`), run scripted autotests, fetch RA2PPC-Debug.log / profiler CSVs / screenshots, drive the app remotely and record the screen with the Cam Link. Use for every acceptance test and every performance measurement; emulators never replace this step.
---

# Real-hardware test on the PowerBook G3

macdbg project `ra2`, target `powerbook-g3-ra2` (config
`~/.config/macdbg/targets.json`, outside the repo; G3 333 MHz, 384 MB,
Mac OS 9.2.2 German, Open Transport). It is the same PowerBook as JA2
PPC's `powerbook-g3`, Mana PPC's `powerbook-g3-mana` and Siedler 4 PPC's
`powerbook-g3-s4`; the project decides the folder: RA2 lives in its own
Mac folder (`mac_dir` of project `ra2`, app `RA2PPC` inside it, logs and
screenshots beside it). Never run RA2 tests through another port's
project. On the Mac, MacDbgAgent runs from the Startup Items
("Startobjekte"): FTP on port 2121 plus a LaunchAPPL-compatible listener
on 1984. Nothing else (no FTP server, no LaunchAPPLServer) is needed.

macdbg lives in `~/Coding/macppc-debug-interface` (`README.en.md` lists
every tool). MCP tool names are CLI commands:
`PYTHONPATH=~/Coding/macppc-debug-interface python3 -m macdbg <cmd> [--arg …]`.
Agent paths are absolute (`/Powerbook G3 OS922/Coding/…`).

## First step: set up RA2's folder on the Mac (once)

RA2 has no folder on the PowerBook yet (`mac_dir` of project `ra2` is
empty; `upload_bundle.py` and `project_run` refuse until it is set):

```sh
export PYTHONPATH=~/Coding/macppc-debug-interface
python3 -m macdbg mkdir --target powerbook-g3-ra2 --path '/Powerbook G3 OS922/Coding/RA2-PPC'
python3 -m macdbg project_edit --name ra2 --mac-dir '/Powerbook G3 OS922/Coding/RA2-PPC'
python3 tools/upload_bundle.py        # game data, ~700 MB (~1.1 GB with Yuri's Revenge)
```

`upload_bundle.py` resumes (files with matching size are skipped) and
gives names over 31 characters their HFS short name (`tools/hfs_name.py`).
The app itself comes with every `autotest`/`project_run`.

Phase 9: projects `ra2-yuri` (folder `RA2MD-PPC`, build
`retro68/build-yuri-debug`) and `ra2-en` (folder `RA2-PPC-EN`, build
`retro68/build-english-debug`) on the same target. `upload_bundle.py
--project ra2-yuri --bundle ... --share '/Powerbook G3 OS922/Coding/RA2-PPC'`
makes Finder aliases to the German folder's archives instead of copying
them; `machw.py --project ra2-yuri autotest ... --build retro68/build-yuri-debug`
(details in MAC_HARDWARE.md).

## 0. Is the Mac up?

```sh
python3 -m macdbg status --target powerbook-g3-ra2
python3 -m macdbg project_status --project ra2
```

If the agent does not answer, stop and tell the user the PowerBook must be
switched on (MacDbgAgent starts with it). Do not fall back to an emulator
for acceptance.

## Fast path: scripted autotest (preferred)

Interactive steps (clicks, keys, screen checks) are scripted instead of
asking the user to operate the Mac. `tools/machw.py` is macdbg's
`project_autotest` for project `ra2` and does steps 1-4 below in one
command:

```sh
python3 tools/machw.py autotest tests/autotest/phase2-title.txt \
  --build retro68/build-german-debug [--set KEY=VALUE] [--capture 75]
```

- The script format is documented at the top of
  `retro68/Platform/ra2_autotest.c` (`wait`, `frames`, `wait_log`,
  `expect_log`, `move`, `click`, `down`/`up`, `key`, `shot`, `mark`,
  `log`, `seed`, `file`, `trace`, …).
  Coordinates are game picture coordinates (640x480 or 800x600).
- Outputs land in `.hw-out/` (or `--out`): `RA2AUTOTEST.log` (with
  `result=pass|...`), `RA2PPC-Debug.log`, `RA2PROF.csv` (profile builds),
  `RA2TRACE.txt`, one PNG per `shot` (the game's own surface, including the
  game cursor), `capture.mp4`. A run record goes to `.macdbg/runs/<id>/`.
- No time limit and no port lock: runs can be as long as needed
  (`--max-wait` is only a safety net). For scripts longer than about a
  minute add `--set yield_ticks=120`: by default the game yields the CPU
  only every 10 s, and on a busy G3 the freeze detection (10 failed agent
  polls in a row) can then fire in a run that actually passes (check
  the Mac's RA2AUTOTEST.log before believing a "freeze").
- Before the start `machw.py` uploads a fresh `ra2.ini`
  (`tools/autotest_ini.py`: the install's with `[Skirmish] GameMode=1,
  ScenIndex=0`), because the game saves the chosen skirmish map there and
  the next run would otherwise start from another one (the map dialog's
  second row is MP06T2 only from ScenIndex=0). `--ini FILE` starts from
  another file (e.g. one with 800x600 in `[Video]`), `--keep-ini` keeps
  the Mac's; a `--put X=ra2.ini` replaces it as is.
- Skirmish scripts check the map with `expect_log <ms> Reading scenario:
  MP06T2.MAP` before "Spiel starten": another map fails the run
  (`result=fail`) within <ms> instead of hanging in a later `wait_log`.
- Exit code 0 only on `result=pass`. Afterwards the bundle's normal
  `options.cfg` is restored on the Mac, so a manual start is not scripted.
- Keep reusable scripts in `tests/autotest/`; write a new one per feature
  and commit it with the feature. Read the PNGs before reporting.
- From the MCP: `project_autotest --script tests/autotest/x.txt
  [--overrides k=v …] [--capture N]` (background job, then `job_wait`).
- `python3 tools/machw.py call TOOL '{json}'` issues raw macdbg calls,
  project/target filled in (e.g. `ls '{"path":"/Powerbook G3 OS922/Coding"}'`,
  `tail`, `ps`, `screenshot`, `status`).

Comparing with the Windows original: take the same states in the
reference (`ra2ref` skill, same coordinates and waits; e.g.
`tests/autotest/ref-skirmish.txt` mirrors a ra2ref click sequence), then
`python3 tools/compare_screens.py WIN.png MAC.png OUT` reports the share of
matching pixels (5 bits per channel, one step tolerance), the differing
32x32 areas and writes OUT-side.png (Windows | Mac | differences in
magenta). Mouse cursors differ by position; everything else should match.
`screen_compare --reference ref.png` compares the live Mac screen.

Only ask the user to operate the Mac for things outside the app (control
panels, Finder dialogs, hardware). Inside the app use `click`, `key`,
`type_text`, `screenshot`; a hung app often quits with `app_quit --who
RA2PPC` before the user needs Cmd-Opt-Esc.

## 1. Connection

`status`, `projects`, `project_status --project ra2` (agent version; it is
updated automatically when it differs from the macdbg checkout).

## 2. Prepare a bounded run

- `project_run` and `autotest` delete the old logs in the folder, so each
  log holds only this run. For manual runs: `rm --path
  '<mac_dir>/RA2PPC-Debug.log'` (same for `RA2PROF.csv` on profile runs).
- If `options.cfg` changed, `put --local retro68/options.cfg --remote
  '<mac_dir>/options.cfg'`.
- Game data on the Mac only changes when the bundle data changed (rare;
  `tools/upload_bundle.py --only …`). `ls --path '<mac_dir>'` to check.

## 3. Run (with optional screen capture)

`machw.py autotest --capture N` records the Cam Link itself
(`--video-device`, default `/dev/video0`). For a manual recording find the
node first: `v4l2-ctl --list-devices`; make sure it is free:
`fuser -v /dev/video0` (never kill another process holding it).

```sh
OUT=/tmp/claude-1000/ra2-capture; mkdir -p $OUT
ffmpeg -y -f v4l2 -framerate 30 -video_size 1024x768 -i /dev/video0 \
  -t 120 -an -c:v libx264 -preset ultrafast -crf 18 $OUT/run.mp4
```

Unscripted run: `python3 -m macdbg project_run --project ra2 --binary
retro68/build-german-debug/RA2PPC.bin` (uploads into `mac_dir`, launches,
waits for the quit, collects the logs into a run record; `project_logs`
shows them). Live log: `tail --path '<mac_dir>/RA2PPC-Debug.log'`.
`video_start`/`video_stop` record through the target's capture device.

## 4. Collect evidence

- `RA2PPC-Debug.log` (in `.hw-out/` or the run record; manually `get
  --remote '<mac_dir>/RA2PPC-Debug.log' --local <scratchpad>/…`) — read it
  before diagnosing.
- Profile runs: also `RA2PROF.csv` (see `ra2-profile`).
- `ps` and `screenshot` (PNG) show what the Mac is doing right now.
- Frames from a capture:
  `ffmpeg -y -i $OUT/run.mp4 -vf fps=1/3 $OUT/frame-%02d.png`, then read
  the PNGs and compare them with log timestamps and the Windows original.
- Mark the result: `run_mark --result pass|fail --notes …`; `commit` adds
  the Tested-on trailer.

Optional, not needed for the autotest flow: macdbg's client library
(`client/macdbg.c`: `MDB_Log`, `MDB_Checkpoint`, `MDB_VAR`, live log,
crash detection, profiler) and JSON scenarios (`project_test`). The port's
own runner (`ra2_autotest.c`, `options.cfg` `autotest=`) stays the main
path.

## Display modes

Red Alert 2 renders in software into 16-bit DirectDraw surfaces only (no
Direct3D). Run acceptance scenes at the game's default 640x480 and at
800x600 (`ScreenWidth`/`ScreenHeight` in `ra2.ini`, docs/plan.md "Display
modes") and name the mode in every report and every screenshot file name.

## 5. Report

State what was verified on hardware and what was not. A feature counts as
working only when the log and the captured frames both confirm it.

## Status

- 2026-11-27: Taken over from Siedler 4 PPC. `tools/machw.py` and the
  autotest flow work as soon as the port has its in-app script runner
  (Phase 1 of docs/plan.md). The RA2 folder on the PowerBook does not
  exist yet.
- 2026-11-28: switched to macdbg (MacDbgAgent replaces RumpusFTP and
  LaunchAPPLServer; project `ra2`, target `powerbook-g3-ra2`). The RA2
  folder on the Mac and `mac_dir` are still to be set up (first step above).
- 2026-11-28 (m2.1): RA2 folder `/Powerbook G3 OS922/Coding/RA2-PPC` set
  as `mac_dir`, bundle uploaded (1.1 GB, 12 files); `phase2-title.txt`
  passes at 640x480 and at 800x600 (the reference's ra2.ini put into the
  folder for the run, then the bundle's copy restored).
