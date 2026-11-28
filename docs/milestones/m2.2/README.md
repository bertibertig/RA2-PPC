# m2.2 — Main menu background (2026-11-28)

The shell art of the front end reconstructed (`RA2/Shell.cpp`, file name
inferred): Init_Game loads the dialog and main-menu shapes and palettes
(0x006F1B60, NEUTRAL.MIX 0x0051A2B0), computes the frame layout for the
screen size (0x006F3E70) and `Draw_Shell_Background` (0x005159B0) draws
the top-right box, the button column, its foot, the lower status bar and
the screen picture (MNSCRNL.SHP/MNSCRNS.SHP) through a 16-bit buffer
surface. The port calls it after the title, as Select_Game (0x005135F0)
does before it opens the main-menu dialog.

Build: `retro68/build-german-debug`; script `tests/autotest/phase2-title.txt`
(menu shot after the title).

## PowerBook G3 Lombard (Mac OS 9.2.2, macdbg project `ra2`)

![PowerBook 800x600](powerbook-menu-800x600.png)

- 800x600: identical to the QEMU picture (0 differing pixels) and within
  4/255 of the host. Against the Windows main menu
  ([compare-ref-powerbook-menu-side.png](compare-ref-powerbook-menu-side.png))
  every frame piece the port draws matches pixel for pixel: the top-right
  box outside the "Hauptmenü" label and the warning screen, and the lower
  status bar (rows 570-599; rows 568-569 are covered by the TV picture in
  the original).
- 640x480: [powerbook-menu-640x480.png](powerbook-menu-640x480.png), within
  4/255 of the host.
- RA2PPC-Debug.log: "LOADED NEUTRAL.MIX", "Main menu background shown"
  5.1 s after the title.

## Windows reference (ra2ref, 800x600)

![Windows](ref-main-menu-800x600.png)

## What differs, and why

- The TV screen: the original plays the Bink loop `Ra2ts_l` (`Ra2ts_s` at
  640x480; the grey TV frame, the logo and the radar sweep) over
  MNSCRNL.SHP; Bink in the front end is still open (docs/todo.md Phase 2).
- The menu dialog (Phase 3): the labels "Hauptmenü" and "Version 1.006",
  the buttons and the closed shutters of the unused button slots, the
  animated warning screen.

## Also

- QEMU (800x600): [qemu-menu-800x600.png](qemu-menu-800x600.png); host:
  [host-menu-800x600.png](host-menu-800x600.png),
  [host-menu-640x480.png](host-menu-640x480.png).
