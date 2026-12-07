# System requirements

What the Mac needs to run RA2 PPC, derived from the Windows original's
requirements and the work the port does in place of Windows, DirectX and
the PC hardware. The values are a **plan until Phase 8** (docs/plan.md):
then they are confirmed or raised by measurement on the PowerBook G3
(`ra2-profile`), and this file says which values are measured.

## Windows original (box/PCGamingWiki)

| | Minimum | Recommended |
|---|---|---|
| OS | Windows 95, 98, NT 4.0, ME | Windows 2000 |
| CPU | Intel Pentium II 266 MHz | Pentium II 450 MHz |
| RAM | 64 MB | 128 MB |
| Disk | 350 MB (+350 MB Yuri's Revenge) | |
| Video | 2 MB VRAM, DirectX 7.0a | |

## Mac OS (PowerPC), preliminary (measured 2026-12-07)

Planned in Phase 0, revised after the first benchmark on three Macs
("Measurements 2026-12-07" below). Still preliminary: final values come
with Phase 8 (busier scenes, Yuri's Revenge, render_dirty).

| | Minimum | Recommended | For 1024x768 |
|---|---|---|---|
| OS | Mac OS 8.6 | Mac OS 9.2.2 | |
| CPU | PowerPC G3 333 MHz (640x480) | PowerPC G4 400 MHz (800x600) | G4 400 MHz or faster |
| RAM (physical) | 128 MB | 256 MB | |
| App memory partition | 96 MB | 128 MB | 128 MB (see below) |
| Display | 640x480 at thousands of colors | 800x600 at thousands | 1024x768 at thousands |
| Graphics driver | must offer the game's mode in **thousands of colors** (16 bit) | | |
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

**CPU: G3 300 MHz instead of "Pentium II 266".** Clock for clock a G3 does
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

**RAM: 128 MB instead of 64 MB.** The game asks for about 64 MB on Windows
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
| iBook G3 | 750FX 700 MHz | 640 MB, VM on | ATI (not recognised, see below) | 1024x768 LCD, 32 bit only | on AC power |
| Power Mac G4 "Sawtooth" | 7400 400 MHz | 1.5 GB, VM off | ATI Rage 128 | 1280x960 CRT, 32 bit desktop | |

| Scene | PowerBook G3 333 | iBook G3 700* | Power Mac G4 400 |
|---|---|---|---|
| Combat 640x480 | 35.0 fps / 29 ms (p95 44) | 17.8 fps / 56 ms (p95 70) | 56.3 fps / 18 ms (p95 21) |
| Combat 800x600 | 23.8 fps / 42 ms (p95 56) | 14.9 fps / 67 ms (p95 80) | 47.3 fps / 21 ms (p95 28) |
| Combat 1024x768 | 15.9 fps / 63 ms (p95 78) | crash (see below) | 30.8 fps / 32 ms (p95 39) |
| Still view 640x480 | 41.8 fps / 24 ms (p95 30) | 20.7 fps / 48 ms (p95 52) | 58.4 fps / 17 ms (p95 18) |
| Key scrolling 640x480 | 25.6 fps / 39 ms (p95 50) | 14.4 fps / 70 ms (p95 80) | 47.4 fps / 21 ms (p95 28) |
| Edge scrolling 640x480 | 28.4 fps / 35 ms (p95 51) | 13.9 fps / 72 ms (p95 92) | 46.2 fps / 22 ms (p95 34) |
| Still view 1024x768 | 18.7 fps / 53 ms (p95 59) | 14.4 fps / 70 ms (p95 73) | 35.7 fps / 28 ms (p95 30) |
| Key scrolling 1024x768 | 11.6 fps / 86 ms (p95 109) | 8.6 fps / 116 ms (p95 142) | 21.5 fps / 46 ms (p95 63) |
| Edge scrolling 1024x768 | 13.0 fps / 77 ms (p95 110) | 13.2 fps / 76 ms (p95 88) | 19.6 fps / 51 ms (p95 80) |

\* The iBook numbers are not its CPU's: they show a broken set-up (below).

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
  scaled into a 32-bit window (`window surface format RGB888`). On the
  iBook the display driver offers exactly one mode, 1024x768 in 32 bit
  (`HasDepth 16` = 0; probe of the Display Manager's mode list, the
  PowerBook and the G4 list 8/16/32 bit for every mode). Its ATI
  extensions are the 2001 ones of Mac OS 9.2.2 (the same files as on the
  PowerBook), which do not know the iBook's ATI chip: the Mac falls back
  to the ROM's framebuffer driver (no 16 bit, no acceleration, RAVE only
  "Apple Software"). Fix on the Mac: install the ATI drivers of that
  iBook's own Mac OS 9 restore CD / ATI's later Mac OS 9 driver update.
  It is not a setting: the Monitors control panel can only offer the
  depths the driver lists.
- **Memory at 1024x768.** In combat at 1024x768 only 2.4-2.9 MB of the
  partition stay free (640x480: 9.1 MB). On the iBook, with ~2 MB less
  (its 32-bit window surface), the 1024x768 combat ends without a result
  after Escape (twice; the log stops without an error): most likely out
  of memory. 1024x768 needs the 128 MB partition until this is checked.
- **iBook sound:** `dsound: SndNewChannel failed` over and over and
  ~35 ms per frame in `audio`, plus ~11 ms per frame in `file`; to be
  checked once the iBook has its drivers (VM may play a part). The CPU is
  not throttled: the iBook's pure game work (`tactical` 15 ms vs. 23.6 ms
  at 640x480) is 1.6x the PowerBook's.

## Status

2026-11-27: planned values. 2026-12-07: first measurement on PowerBook
G3, iBook G3 and Power Mac G4 (above); CPU and display values revised.
