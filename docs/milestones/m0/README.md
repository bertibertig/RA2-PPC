# m0 — Phase 0 complete, nothing runs on the Mac yet (2026-11-27)

There is no Mac build yet (Phase 1 is next). This milestone records the
target the port is measured against, the emulator instance the first build
will run in, and the state of the analysis.

## Target: the original under Proton (`tools/ra2ref.sh`)

`tests/autotest/ref-skirmish.txt`: main menu, Einzelspieler, Gefecht,
Spiel starten with the default settings. game.exe 1.006, German data,
800x600, Proton GE-Proton11-11 on the private Xvfb `:80`, sound in the
null sink `ra2ref_null`.

![Main menu](ref-main-menu.png)

![Skirmish setup](ref-skirmish-setup.png)

![Skirmish running](ref-skirmish-start.png)

- Main menu "Version 1.006", German texts.
- Skirmish setup on "Insel des Krieges (2)", game speed 5, start money
  10000, 10 units.
- The running skirmish: Allied units and MCV, sidebar, 10000 credits.

## Mac: the RA2 QEMU instance (`tools/os9-emu.sh`)

![QEMU instance](qemu-ra2-instance.png)

- QEMU `mac99` with a G3 (750), 384 MB, 1024x768 at thousands of colours,
  Mac OS 9.2.2 (German), as close to the PowerBook G3 Lombard as QEMU gets.
  Booted headless (`tools/os9-emu.sh run`, screenshot from the monitor
  socket).
- Working image `$EMU_WORK_DIR/ra2/qemu-work.img`, separate from Siedler
  4 PPC's instances (`s4`, `s4-playtest`); the shared base image is only
  read (`gui`/`install` refuse without `EMU_WRITE_BASE=1`). No network, no
  display, own monitor socket.
- `tools/os9-emu.sh data` copied the game data from the Windows install
  into the boot volume's Startobjekte (hidden): `ra2.mix` 282 MB,
  `language.mix` 54 MB, `theme.mix` 77 MB, `movies01/02.mix` 665 MB,
  `multi.mix`, `maps01/02.mix`, `ra2.ini`; 2.2 GB stay free.

## Analysis state

- game.exe: 17,707 functions, 90 % of `.text`; every function has a source
  file in `re/symbols/functions.csv` (9,622 only by neighbourhood).
  Cross-checked against REA 6.10.1 and pcrecomp's catalog
  (docs/findings.md).
- gamemd.exe: 17,460 functions, 82 % of `.text`; 9,443 functions matched
  to game.exe.
- x86 oracle: `LCW_Uncompress`, `LCW_Comp`, `CRC32_Update` verified.
- Formats in `re/formats/`; the MIX reader checks all 110 archives.
