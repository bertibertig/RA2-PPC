# m2.3 — Front-end mouse pointer (2026-11-28)

The mouse of game.exe 1.006 reconstructed: WWMouseClass (`RA2/Wwmous.cpp`,
wwmous.cpp 0x007717E0..0x00773710: hide count, capture, background
save/restore, Draw_Mouse/Erase_Mouse in DoBlit, the 16 ms Process_Mouse
pass), the mouse palette and "Init Mouse" (MOUSE.SHP through MouseDrawer)
in Init_Game, and the window's cursor.

In the front end the pointer is **not** MOUSE.SHP: WWMouseClass only draws
the game cursor while the mouse is captured (in game). The menus show the
main window's Windows cursor, `LoadCursorA(instance, 104)` in
Create_Main_Window: a 32x32 black-and-white arrow, hot spot (1,0). The
platform draws it into each shown picture (`Platform/cursor.c`, from
Siedler 4 PPC); `tools/make_cursors.py` takes it from the user's game.exe
into `RA2Cursors.dat` at bundle time. Details: docs/findings.md "Mouse
cursor (m2.3)".

Deviation from the exe: the mouse thread (time-critical, every 16 ms,
under a mutex) runs from the message pump instead (Mac OS 9 has no
preemptive threads in this port).

Build: `retro68/build-german-debug`; script `tests/autotest/phase2-title.txt`
(pointer moved to 300,200 on the menu background, `shot … pointer`).

## PowerBook G3 Lombard (Mac OS 9.2.2, 800x600)

![PowerBook](powerbook-pointer-800x600.png)

- The pointer at 300,200: the Windows reference cursor (read from the
  running original under Proton) laid over the m2.2 background differs from
  the PowerBook picture in **0 pixels**
  ([compare-ref-powerbook-pointer-zoom.png](compare-ref-powerbook-pointer-zoom.png):
  reference left, PowerBook right, 8x).
- Same picture in QEMU and on the host (0 differing pixels).
- Autotest `result=pass` (run 20261128-191030); the menu shot now comes
  0.5 s after the background instead of 24 s late (see below).

## RA2 QEMU instance: the live screen

![QEMU live](qemu-live-screen-800x600.png)

A QEMU monitor screenshot of the real frame buffer during the hold: the
pointer is drawn into the shown picture, not only into the autotest shot.
(macdbg's screenshot on the PowerBook showed the Finder desktop instead of
the game's full-screen mode; not looked into yet.)

## Also in this milestone

- Autotest `shot` takes the current picture after 500 ms without a new one
  (a static screen showed none, so the m2.1/m2.2 menu shot was late).
  `shot <name> pointer` adds the front-end pointer on the Mac as on the
  host.

## Not shown / open

- The in-game cursor (MOUSE.SHP, the MouseControl animations of
  MouseClass) needs the game screens.
- The pointer during loading: Windows hides it while the title shows; the
  port has the same hide count, not compared frame by frame.
