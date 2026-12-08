# System requirements

What the Mac needs to run RA2 PPC, derived from the Windows original's
requirements and the work the port does in place of Windows, DirectX and
the PC hardware. Planned in Phase 0, **fixed by measurement in Phase 8**
(2026-12-07) on a PowerBook G3 333, an iBook G3 700 and a Power Mac G4
400 (`ra2-profile`; "Measurements after Phase 8" below). Yuri's Revenge
(Phase 9) is measured again when it runs.

## Windows original (box/PCGamingWiki)

| | Minimum | Recommended |
|---|---|---|
| OS | Windows 95, 98, NT 4.0, ME | Windows 2000 |
| CPU | Intel Pentium II 266 MHz | Pentium II 450 MHz |
| RAM | 64 MB | 128 MB |
| Disk | 350 MB (+350 MB Yuri's Revenge) | |
| Video | 2 MB VRAM, DirectX 7.0a | |

## Mac OS (PowerPC), final (Phase 8, 2026-12-07)

With render_dirty=1 (the partial redraw; the default once the owner's
playtest passes, docs/todo.md Phase 8). Without it the values of the
first benchmark apply ("Measurements 2026-12-07").

| | Minimum | Recommended | For 1024x768 |
|---|---|---|---|
| OS | Mac OS 8.6 | Mac OS 9.2.2 | |
| CPU | PowerPC G3 300 MHz (640x480 and 800x600) | PowerPC G3 500 MHz or G4 400 MHz | G3 300 MHz plays (43 fps battle, slow scrolling); G3 600 MHz / G4 400 MHz recommended |
| RAM (physical) | 128 MB (virtual memory on) | 192 MB or more | |
| App memory partition | 96 MB (SIZE minimum) | 120 MB (SIZE preferred) | 120 MB |
| Display | 640x480 at thousands of colors | 800x600 at thousands | 1024x768 at thousands |
| Graphics driver | the game's mode in **thousands of colors** (16 bit); millions only works (each changed rectangle converted, no measurable cost on the iBook and G4 since Phase 8) | thousands | |
| VRAM | 2 MB | 4 MB or more | 4 MB or more |
| Disk | 1.2 GB on Mac OS Extended (HFS+) | 2 GB (with Yuri's Revenge) | |
| Sound | Sound Manager 3.x, 16-bit stereo | | |
| Input | mouse (Ctrl-click = right click) | two-button USB mouse | |
| Network (Phase 10) | Open Transport TCP/IP for LAN games | | |

The 3D hardware does not count: the port renders everything in software
(RAVE was measured on the PowerBook and rejected, branch
`phase8-hw-spike`, findings "Hardware acceleration on the PowerBook").

Acceptance machine: PowerBook G3 "Lombard" (333 MHz G3, 384 MB, ATI Rage
LT Pro 8 MB, 1024x768 LCD, Mac OS 9.2.2). Smoke tests: QEMU (G3, 9.2.2)
and DingusPPC (Power Mac 7600, 604, 8.6); the 604 is **below** the
minimum and only proves that the app starts on 8.6.

## Why these values

**CPU (measured):** the PowerBook G3 333 MHz plays a busy battle at
51 fps (640x480), 49 fps (800x600) and 43 fps (1024x768), busy 15-23 ms
per frame against the 33 ms budget; still views at the 60 fps cap.
Scrolling is its weak point: 27-35 fps at 640x480, 20-28 fps at
800x600, 15-21 fps at 1024x768. The iBook G3 700 and the G4 400 run
every battle at the cap and scroll at 42-48 fps (640x480), 30-36 fps
(800x600), 19-26 fps (1024x768). So G3 300 MHz is the minimum for
640x480 and 800x600; for smooth scrolling and 1024x768 a G3 at 500 MHz
or more or any G4. Below 300 MHz (beige G3 233/266, first iMac 233)
battles stay playable at 640x480 by extrapolation (busy ~19-21 ms), not
measured; a 604e is not supported.

**CPU: G3 300 MHz instead of "Pentium II 266" (the plan's reasoning).** Clock for clock a G3 does
the game's integer work about as fast as a Pentium II or faster (larger
L1, backside L2 cache on most G3 Macs). But the Mac does work the PC
handed to hardware or to hand-tuned DirectX/RAD code:

- The mixing of all sound effects, voices and music (the original hands
  its DirectSound buffers to the sound card; the port mixes and converts
  them for the Sound Manager in software, plus IMA ADPCM decoding of the
  music and speech).
- Bink video decoding (cut scenes, briefings, the menus' animated
  backgrounds) in portable C instead of RAD's MMX code; the G3 has no
  AltiVec.
- Presenting the 16-bit frame (RGB565 on Windows → RGB555 "thousands" on
  the Mac, one conversion per changed pixel).
- Red Alert 2 draws everything in software, including the voxel units
  (tanks, ships, aircraft); the busiest scenes (many voxels, smoke, the
  superweapons) are the ones that decide the minimum.
Therefore one step above the PC minimum: G3 300 MHz. The G3 233/266 Macs
(beige G3, first iMac) are expected to run skirmishes with few units; a
604e is not supported. Decided by measurement in Phase 8.

**RAM (measured):** a battle takes ~87 MB of the partition at 640x480
and ~94 MB at 1024x768 (FreeMem with the old 96 MB partition: 9.1 and
2.4-2.9 MB left). The SIZE resource asks for 120 MB and accepts 96 MB;
with 120 MB, 27-34 MB stay free. A Mac with 128 MB of physical memory
needs virtual memory on (Mac OS 9 itself takes ~30-40 MB); 192 MB or
more run it with virtual memory off.

**RAM: 128 MB instead of 64 MB (the plan's reasoning).** The game asks for about 64 MB on Windows
(it keeps ra2.mix's index, the theater's tiles, the shapes and voxels of
all loaded units, the map and the save game streams in memory). On Mac OS
9 the application gets a fixed memory partition: 96 MB for the game,
plus Mac OS 9 itself (~30–40 MB with Open Transport) gives 128 MB of
physical memory. Virtual memory should stay off or at "+1 MB" (it slows
the game down). With Yuri's Revenge and large 8-player maps 128 MB of
partition is recommended.

**Display: 640x480 thousands, 800x600 recommended.** The game renders
16-bit (Windows "High Color"), so the Mac runs at thousands of colors
(RGB555). The original's default is 640x480, and the reference shows that
the front end follows the game resolution (640x480 and 800x600 seen,
2026-11-27): 640x480 is therefore enough, as on the PC. 800x600 shows more
of the battlefield and is recommended. Modes the monitor does not have are
shown centered or scaled (docs/plan.md, "Display modes").

**VRAM: 2 MB stays.** The port draws into surfaces in main memory (like
the original's software DirectDraw paths) and copies only the finished
frame; the screen itself needs 0.6 MB at 640x480, 0.94 MB at 800x600 and
1.5 MB at 1024x768 (2 bytes per pixel). 2 MB suffice up to 800x600
thousands; 4 MB are needed
for 1024x768 thousands on most cards.

**Disk: 1.2 GB instead of 350 MB.** The PC installs 350 MB and reads the
videos and parts of the data from the CD at run time (copy protection
and disc swapping included). The Mac port does not use the CDs: it reads
the complete install tree (no disc check, see docs/plan.md "Data on the
Mac"). Red Alert 2 alone is about 1.1 GB (ra2.mix 282 MB, language.mix
54 MB, theme.mix 77 MB, movies01/02.mix 665 MB, maps/multi ~30 MB);
Yuri's Revenge adds about 780 MB (ra2md.mix, langmd.mix, thememd.mix,
movmd03.mix, ...). A "small install" without the movie archives
(~430 MB) plays without cut scenes and briefing videos.
**Where to get the data.** The Steam version ("Command & Conquer Red
Alert II", with Yuri's Revenge) runs unmodified: its archives are the
retail ones (English tested 2026-12-08; item names partly upper case,
which the port accepts). The German Steam version is expected to be the
easiest legal source of the German data, but is not tested yet
(docs/todo.md).
**Mac OS Extended (HFS+) is required** for the data volume: on Mac OS
Standard (HFS) the allocation blocks of a large volume waste a lot of
space and the 31-character name limit is checked anyway by
`tools/hfs_name.py`. Mac OS 8.6 reads HFS+.

**OS: Mac OS 8.6 through 9.2.2.** Same range as the sister ports
(Sound Manager 3.x, Open Transport, Display Manager, HFS+). Version-gated
APIs are tested on 8.6 (DingusPPC) before releases. Mac OS X Classic is
not a target.

**Network (Phase 10).** The original plays LAN games over IPX and UDP
(and serial/modem, Westwood Online). The port can offer only UDP over Open
Transport TCP/IP; IPX, modem, serial and Westwood Online are not ported.

## Measurements 2026-12-07

Profile build (`RA2_PROFILE`, main 2ccbfb7), autotests through macdbg on
three Macs at once, each Mac with its own copy of the game data
(PowerBook: the project folder; iBook and G4: `project_playtest`
folders). Scenes: `phase5-combat*.txt` (MP06T2, both start forces in a
fight, mean over the frames with a logic pass, screenshot frames over
150 ms left out) and `perf-tactical*.txt` (segments still/keys/edge).
640x480, 800x600 and 1024x768 set through `[Video]` in the uploaded
ra2.ini; `display_mode=switch` (the screen takes the game's mode in
thousands of colors). Values: mean fps / mean frame time (p95).

| Mac | CPU | RAM | Graphics | Screen | Notes |
|---|---|---|---|---|---|
| PowerBook G3 "Lombard" | 750 333 MHz | 384 MB, VM on | ATI Rage LT Pro 8 MB | 1024x768 LCD, 16 bit | acceptance machine |
| iBook G3 (PowerBook4,3) | 750FX 700 MHz | 640 MB, VM on | ATI Mobility Radeon M6 (`ATY,Fall`), ATI Driver Update 2.0.7 | 1024x768 LCD, 8/16/32 bit | on AC power; Mac OS ROM 9.2.1, sound driver fixed; final run after the driver update |
| Power Mac G4 "Sawtooth" | 7400 400 MHz | 1.5 GB, VM off | ATI Rage 128 | 1280x960 CRT, 32 bit desktop | |

| Scene | PowerBook G3 333 | iBook G3 700* | Power Mac G4 400 |
|---|---|---|---|
| Combat 640x480 | 35.0 fps / 29 ms (p95 44) | 52.3 fps / 19 ms (p95 27) | 56.3 fps / 18 ms (p95 21) |
| Combat 800x600 | 23.8 fps / 42 ms (p95 56) | 37.6 fps / 27 ms (p95 35) | 47.3 fps / 21 ms (p95 28) |
| Combat 1024x768 | 15.9 fps / 63 ms (p95 78) | 24.5 fps / 41 ms (p95 48) | 30.8 fps / 32 ms (p95 39) |
| Still view 640x480 | 41.8 fps / 24 ms (p95 30) | 57.4 fps / 17 ms (p95 20) | 58.4 fps / 17 ms (p95 18) |
| Key scrolling 640x480 | 25.6 fps / 39 ms (p95 50) | 41.6 fps / 24 ms (p95 30) | 47.4 fps / 21 ms (p95 28) |
| Edge scrolling 640x480 | 28.4 fps / 35 ms (p95 51) | 39.6 fps / 25 ms (p95 34) | 46.2 fps / 22 ms (p95 34) |
| Still view 1024x768 | 18.7 fps / 53 ms (p95 59) | 27.2 fps / 37 ms (p95 39) | 35.7 fps / 28 ms (p95 30) |
| Key scrolling 1024x768 | 11.6 fps / 86 ms (p95 109) | 18.5 fps / 54 ms (p95 67) | 21.5 fps / 46 ms (p95 63) |
| Edge scrolling 1024x768 | 13.0 fps / 77 ms (p95 110) | 19.3 fps / 52 ms (p95 70) | 19.6 fps / 51 ms (p95 80) |

\* iBook final run the same day after its driver update (ATI display
driver, sound driver, Mac OS ROM 9.2.1; below;
`docs/benchmarks/2026-12-07-ibook-final.json`). Earlier runs: without
the ATI driver in `2026-12-07.json` (combat 640x480 17.8 fps, 1024x768
combat crashed), with the ATI driver but the broken sound in
`2026-12-07-ibook-ati.json` (18.6 fps: ~37 ms `audio` and ~11 ms `file`
per frame). Now the iBook does the game work about 1.5x as fast as the
PowerBook (`tactical` 15.5 ms vs. 23.6 ms in combat at 640x480) and
comes close to the G4 at 640x480.

Where the time goes (combat, busy ms per frame): PowerBook 640x480 31 ms
(tactical 23.6: tile copy 6.2, blit/compare 10.2, objects 5.2), 1024x768
73 ms (tactical 55); G4 640x480 15 ms, 1024x768 35 ms. The whole-view
passes (tcopy, doblit) grow with the pixel count, as in the spike; the
G4's faster memory halves them.

Reading:
- **G3 333 MHz is the minimum at 640x480** (35 fps in combat, 26-28 fps
  scrolling). At 800x600 it drops to 24 fps in combat, at 1024x768 to
  12-16 fps: playable as a slide show only.
- **G4 400 MHz runs 800x600 well** (47 fps combat, 46-47 fps scrolling)
  and **1024x768 acceptably** (31 fps combat, 20-22 fps scrolling).
- `render_dirty` (spike: combat 1024x768 on the PowerBook 18 → 49 fps)
  would move all of these up; the values above are without it.

### Stoppers and limits found

- **Thousands of colors are required.** The game draws 16 bit; a screen
  that offers only millions (32 bit) gets every picture converted and
  scaled into a 32-bit window (`window surface format RGB888`).
  `display_mode=switch` (default) takes thousands of colors where the
  display driver offers them. Since Phase 8 the conversion uses two
  byte tables and only the changed rectangles: combat 640x480 on a
  32-bit desktop 57-58 fps on the iBook and G4, the same as in
  thousands (not measured on the PowerBook, whose LCD runs thousands).
- **iBook driver (fixed 2026-12-07).** The iBook G3 (PowerBook4,3, ATI
  Mobility Radeon M6, Open Firmware nodes `ATY,Fall_A/B`) offered exactly
  one mode, 1024x768 in 32 bit (`HasDepth 16` = 0): the "ATI Driver
  Update" 2.0.4 (2001-11-14) of retail Mac OS 9.2.2 has no driver for
  `ATY,Fall`, so the Mac ran on Open Firmware's framebuffer driver
  (`.Display_Video_Apple_COFB`, no 16 bit, no acceleration, RAVE only
  "Apple Software"). Fix: "ATI Driver Update" **2.0.7** (2001-12-20, Mac
  OS CPU Software 4.5; e.g. from a later Mac OS 9.2.2 install CD such as
  the iMac CD) brings `.Display_DualHead` for `ATY,Fall`: 640x480 to
  1024x768 at 8/16/32 bit and the RAVE engine "ATI 3DRage QD3D Rave
  Engine" (id 6). The Monitors control panel cannot help: it only offers
  the depths the driver lists. Macs whose ATI chip is newer than their
  ATI extensions show the same symptom. The newer 2.1.3 (April 2002,
  `.Display_Cascade`) loses the ATI RAVE engine on this iBook (only
  "Apple Software"), so stay with 2.0.7. With ROM 8.7 of retail 9.2.2
  the backlight stayed dark with 2.0.7/2.1.3 (brightness keys showed
  the bar, the picture stayed dark): **Mac OS ROM 9.2.1** fixes it, and
  Apple CPU Plugins 3.7 needs it too (on ROM 8.7 3.7 switched the iBook
  off at the end of the start-up bar).
- **Memory at 1024x768.** In combat at 1024x768 only 2.4-2.9 MB of the
  partition stay free (640x480: 9.1 MB). On the iBook, with ~2 MB less
  (its 32-bit window surface without the ATI driver), the 1024x768
  combat ended without a result after Escape (twice; the log stops
  without an error): most likely out of memory. With the driver (16-bit
  surface) it passes with 2.8 MB free. 1024x768 needs the 128 MB
  partition until this is checked.
- **iBook sound (fixed 2026-12-07).** `dsound: SndNewChannel failed`
  over and over cost ~35-41 ms per frame in `audio` plus ~11 ms in
  `file`. Cause: SndNewChannel returned -201 (`notEnoughHardwareErr`),
  no Sound Manager output component (`sdev`): the iBook's sound chip
  (KeyLargo i2s-a "snapper", TAS3001) needs the SnapperPlugin, which
  the "Apple Audio Extension" 1.5.1 of retail Mac OS 9.2.2 does not
  have. Fix: Apple Audio Extension 2.0.2 (Dec 2001) or 2.1.2 (April
  2002). Afterwards `audio` is ~1 ms per frame and combat 640x480 went
  from 18.6 to 52 fps.

## Measurements after Phase 8 (2026-12-07)

Same scripts, Macs and set-up as below, profile build of main after the
spike merge with `render_dirty=1` and the 120 MB partition
(`docs/benchmarks/2026-12-07-phase8.json`, docs/findings.md "Phase 8:
performance and the minimum Mac"). Values: mean fps / busy ms (p95
frame ms).

| Scene | PowerBook G3 333 | iBook G3 700 | Power Mac G4 400 |
|---|---|---|---|
| Combat 640x480 | 51.5 / 15.3 (29.7) | 56.8 / 9.6 (19.3) | 58.1 / 9.0 (18.3) |
| Combat 800x600 | 49.1 / 17.4 (32.9) | 57.8 / 10.1 (19.5) | 57.9 / 10.0 (18.4) |
| Combat 1024x768 | 42.7 / 23.1 (39.3) | 56.9 / 13.2 (21.4) | 57.0 / 13.2 (20.5) |
| Still view 640 / 800 / 1024 | 56.9 / 56.3 / 53.9 fps | 58.5 / 58.4 / 56.6 fps | 58.5 / 58.8 / 58.3 fps |
| Key scrolling 640 / 800 / 1024 | 27.3 / 19.5 / 15.3 fps | 42.5 / 30.2 / 19.2 fps | 48.0 / 33.2 / 24.9 fps |
| Edge scrolling 640 / 800 / 1024 | 34.8 / 27.5 / 21.2 fps | 43.5 / 35.7 / 25.8 fps | 46.3 / 31.5 / 25.9 fps |
| Combat 640x480 on a 32-bit desktop (`display_mode=native`) | – | 57.0 / 9.4 | 57.9 / 9.2 |
| Busy battle with music, EVA, effects (640x480) | 49.4 / 17.7 (32.7) | – | – |

The game draws at most 60 pictures a second. Free memory in combat
(120 MB partition): ~34 MB at 640x480, ~32 MB at 800x600, ~27 MB at
1024x768.

## Status

2026-11-27: planned values. 2026-12-07: first measurement on PowerBook
G3, iBook G3 and Power Mac G4 (above); CPU and display values revised. Same day: iBook rerun after its ATI driver fix (16-bit modes, ATI RAVE), then final run after the sound driver and Mac OS ROM 9.2.1 fix. Same day, end of Phase 8: final values with render_dirty and the 120 MB partition ("Measurements after Phase 8").
