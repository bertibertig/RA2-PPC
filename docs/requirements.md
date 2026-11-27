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

## Mac OS (PowerPC), planned

| | Minimum | Recommended |
|---|---|---|
| OS | Mac OS 8.6 | Mac OS 9.2.2 |
| CPU | PowerPC G3 300 MHz | PowerPC G3 400 MHz or G4 |
| RAM (physical) | 128 MB | 256 MB |
| App memory partition | 96 MB | 128 MB |
| Display | 640x480 at thousands of colors | 800x600 or 1024x768 at thousands |
| VRAM | 2 MB | 4 MB or more |
| Disk | 1.2 GB on Mac OS Extended (HFS+) | 2 GB (with Yuri's Revenge) |
| Sound | Sound Manager 3.x, 16-bit stereo | |
| Input | mouse (Ctrl-click = right click) | two-button USB mouse |
| Network (Phase 10) | Open Transport TCP/IP for LAN games | |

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

## Status

2026-11-27: planned values, nothing measured yet (no build exists).
