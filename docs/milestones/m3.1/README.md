# m3.1 — Main menu as a dialog (2026-11-28)

The main menu is now game.exe's dialog 0xE2, as on Windows. It is created from the exe's
own template and painted by the reconstructed owner-draw layer:

- the six buttons with their German texts from ra2.csf (Einzelspieler, Internet, Netzwerk,
  Videos & Team, Optionen, Spiel beenden)
- the title "Hauptmenü" with its typewriter effect
- the warning box with its SHP animation
- "Version 1.006"
- the TV loop as the real STATIC control 1818 (34 ms window timer)

**Platform** (ce587fd, `retro68/Platform/win32_window.c`):
- child windows and dialog templates (`tools/make_resources.py` writes `RA2Resources.dat`
  from the user's game.exe; it is uploaded to the Mac folder like the other port files)
- BUTTON/STATIC behaviour
- WM_PAINT/WM_TIMER made when the queue is empty
- subclassing and hit-testing

**Game side** (`retro68/RA2/Ownrdraw.cpp`, `Init.cpp`):
- UI::BeginDialog/EndDialog, StandardWndProc
- the control registry (0x005ED180), ScaleControls
- the shell layout of the dialog's controls
- the common subclass procedure 0x005EE460 (paint nesting, Alternate→Primary blit)
- OwnerDraw::Paint, the owner-drawn button (SDBTNANM art) and the Static procedure (text,
  typewriter, SHP animation, movie)
- Main_Menu 0x00516F00 with its procedure 0x005171D0

Details are in docs/findings.md under "Front-end dialogs".

Not yet: the opening and closing transitions, clicks with what follows them, sounds, the
tool tips in the status line, and keyboard navigation (all m3.2/m3.3). For now the menu
closes after 12 s (port-only, logged).

Build: `retro68/build-german-debug`; script: `tests/autotest/phase2-movie.txt` (the menu
shots 3.5, 6.5 and 10.5 s into the menu).

## PowerBook G3 Lombard (Mac OS 9.2.2)

640x480 (run 20261128-213027) and 800x600 (run 20261128-213242), both `result=pass`:

![PowerBook 640x480](powerbook-menu-640x480.png)

![PowerBook 800x600](powerbook-menu-800x600.png)

Windows reference, 640x480 (ra2ref):

![Reference 640x480](ref-menu-640x480.png)

Windows | PowerBook | differences:

![640x480](compare-ref-powerbook-640x480.png)

![800x600](compare-ref-powerbook-800x600.png)

- **Outside the TV and the warning box** (the movie frame and the animation phase depend on
  the moment of the shot), the PowerBook matches ra2ref to 100.00 % at 640x480 and 800x600
  (last menu shot; the 800x600 reference is m2.4's). On the host, 1024x768 also matches
  100.00 %.
- **Typewriter bug found on hardware and fixed:** at 800x600 on the PowerBook the title
  first stopped after its "H". A TV frame takes longer than its 34 ms timer, so the platform
  always delivered that same overdue timer first and the title's timer starved. Now the
  longest-overdue timer goes first, which matches what Windows does.
- **Speed:** the TV ran at 14.7 fps (164 frames in 11.2 s) while the menu was up (800x600,
  debug build).

QEMU was not run.
