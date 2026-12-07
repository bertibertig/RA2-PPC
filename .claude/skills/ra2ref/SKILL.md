---
name: ra2ref
description: Run the original Windows game.exe (Alarmstufe Rot 2 1.006, German data) under Proton on a private, invisible Xvfb display with its sound in a private null sink via tools/ra2ref.sh, and drive it with clicks/keys/screenshots or record its audio to see how the original behaves, looks or sounds. Use whenever a port feature must be compared with the original; never run the game on the user's desktop or through the user's speakers.
---

# Windows reference (Alarmstufe Rot 2 under Proton)

`tools/ra2ref.sh start|shot|click|move|key|type|run|record|view|wine|log|status|stop|reset`

## Setup (once)

`local.env`: `RA2_INSTALL_DIR` (the install tree with `game.exe`,
`Ra2.exe`), `PROTON_DIR` (tested: GE-Proton11-11), `RA2REF_DIR` (prefix and
game copy, outside the repo). `start` creates the prefix and writes the
Westwood registry keys (`HKLM\Software\Westwood\Red Alert 2`: InstallPath,
Serial placeholder, SKU 8448, Version).

## How it runs

- **Always in the background:** private Xvfb `RA2REF_DISPLAY` (default
  `:80`; JA2 `:77`, Mana `:78`, Siedler 4 `:79`), size `RA2REF_RES`
  (default 800x600). Never on the user's desktop.
- **Sound never audible:** all streams go into the PulseAudio null sink
  `ra2ref_null` (`RA2REF_AUDIO=1` only if the user asks to hear it).
  `tools/ra2ref.sh record OUT.wav SECONDS` records the sink's monitor; check
  levels with `ffmpeg -i OUT.wav -af volumedetect -f null -`.
- `game.exe` exits at once unless the launcher's mutex exists
  (docs/findings.md "Start"), so the script starts `Ra2.exe` (the "First
  Decade" launcher), which runs `game.exe`. `RA2REF_EXE=gamemd.exe` starts
  Yuri's Revenge through `YURI.exe` (works since 2026-12-07; its INI is
  `ra2md.ini`). Use 800x600 (the default `RA2REF_RES`): at 640x480 it stops
  with "Fehler - Grafikmodus konnte nicht eingestellt werden" under Wine.
  It plays the EA/Westwood logos first; three `key Escape` a few seconds
  apart skip them, then the main menu shows "Version 1.001".
- The game runs from `$RA2REF_DIR/game` (real directories, symlinked files;
  `ra2.ini` and saves are real copies). The resolution is written into the
  copy's `ra2.ini` (`RA2REF_GAME_RES`, default = screen size). The front end
  follows it: 640x480 and 800x600 both work. Every `start` also puts back
  `[Skirmish] GameMode=1, ScenIndex=${RA2REF_SCEN_INDEX:-0}`
  (tools/autotest_ini.py), the port autotests' state: the game saves the
  chosen map there, and only from ScenIndex=0 is the map dialog's second
  row MP06T2 (`ra2ref_crc.sh` starts with 1: MP06T2 as the default map).
- Wine's builtin `wsock32` replaces the repack's LAN wrapper DLL; Wine's
  builtin ddraw (wined3d) renders the 16-bit surfaces.
- Only the reference's own processes (paths below `RA2REF_DIR`) are touched.

## Driving it

```bash
tools/ra2ref.sh start                    # don't pipe its output (it waits)
sleep 25; tools/ra2ref.sh shot .ra2ref-out/menu.png   # then Read the PNG
tools/ra2ref.sh run tests/autotest/ref-skirmish.txt   # menu -> skirmish
tools/ra2ref.sh stop
```

- Always `shot` and Read before clicking somewhere new; wait 2–3 s after a
  click (the menus slide).
- 800x600 main menu buttons (x 715): Einzelspieler y 220, Internet 262,
  Netzwerk 304, Videos & Team 346, Optionen 388, Spiel beenden 556.
  Einzelspieler: Neue Kampagne 220, Einsatz laden 262, Gefecht 304.
  Gefecht: Spiel starten 262.
- Reference screenshots and recordings stay in `.ra2ref-out/` or the
  scratchpad (git-ignored, never commit).

## Status (2026-11-27)

Working: German main menu "Version 1.006" at 800x600 and 640x480, single
player menu, skirmish setup, a running skirmish (Allied MCV and units on
"Insel des Krieges"), game sound in the null sink. Not checked yet: intro
and briefing videos, campaign start, Yuri's Revenge.
