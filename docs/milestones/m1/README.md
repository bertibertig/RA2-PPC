# m1 — Phase 1 exit: archives and rules load, test frame (2026-11-28)

The reconstructed start-up (`retro68/RA2/Startup.cpp`, `Init.cpp`,
`Conquer.cpp`, `Ccini.cpp`) on the reconstructed WWLib (`retro68/WWLib/`):
WinMain loads the public key and LANGUAGE.MIX, Init_Game mounts the
bootstrap, expansion and secondary archives and Init_Rules loads RULES.INI,
ART.INI and AI.INI from them. Main_Game then shows the Phase 1 test frame
instead of the menu, with what was loaded. Steps that are not ported yet
are logged as "unported: ..." (docs/todo.md, Phase 1).

Build: `retro68/build-german-debug` (Retro68 GCC 16.1, debug), German data
from the repacked install; script `tests/autotest/phase1-frame.txt` (replaced by `phase2-title.txt` in m2.1).

## Mac: RA2 QEMU instance (`tools/os9-emu.sh`)

![QEMU](qemu-phase1-frame.png)

- QEMU `mac99`, G3, Mac OS 9.2.2, thousands of colours (RGB555); the game
  switched the screen to 800x600. Monitor screenshot.
- RA2PPC-Debug.log (ms since start): RA2.MIX mounted at 0.28 s, RULES.INI
  loaded at 0.95 s (1,165 sections), the frame drawn at 1.44 s. QEMU
  timings say nothing about the PowerBook.
- 11 archives: LANGUAGE, RA2, CACHE, LOCAL, ecache44, CONQUER, CAMEO
  (both inside RA2.MIX), MAPS01, MULTI, THEME, MOVIES01. ART.INI 1,278
  sections, AI.INI 241.

## Host (32-bit Linux, `tools/host_run.sh`)

![Host](host-phase1-frame.png)

Same log and the same frame (RGB565 there).

## Not shown

- The PowerBook (it runs Siedler 4 PPC for now, owner's decision
  2026-11-27).
- A comparison with the Windows reference: the original has no such
  screen; the section counts match `tests/wwlib/run.sh`, which checks the
  archives and rules.ini against `tools/ra2_mix.py`.
