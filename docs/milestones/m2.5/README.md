# m2.5 — Shell borders above 800x600 (2026-11-28, end of Phase 2)

From 1024 pixels wide on, the menu shell stays 800x600 and sits in the
middle of the screen; game.exe 0x006F34D0 (`Fill_Shell_Borders`, inferred
name, `RA2/Shell.cpp`) fills the eight areas around it black (corners and
sides, clockwise from the top left) through the surface's
`Fill_Rect(area, window, 0)`. Until now the port only logged the call.

The frame's offsets come from the shell layout (0x006F3E70): left/top
from the main screen rectangle, the right edge from the top box, the
bottom from the lower status bar. At 1024x768: offset (112, 84), frame
x 112–911, y 84–683.

Build: `retro68/build-german-debug`; script `tests/autotest/phase2-movie.txt`
with `ScreenWidth=1024`, `ScreenHeight=768` in the Mac's `ra2.ini`
(afterwards back to the bundle's 640x480).

## PowerBook G3 Lombard (Mac OS 9.2.2), 1024x768

Display switched to 1024x768 (mode 46), run 20261128-202412, `result=pass`.

![PowerBook menu 1024x768](powerbook-1024x768-menu.png)

![PowerBook logo 1024x768](powerbook-1024x768-logo.png)

## Windows reference (ra2ref, 1024x768)

![Reference menu 1024x768](ref-1024x768-menu.png)

![Reference logo 1024x768](ref-1024x768-logo.png)

Windows | PowerBook | differences (magenta):

![Comparison](compare-ref-powerbook-1024x768-menu.png)

- The non-black area is x 112–911, y 84–683 in the reference, on the
  host and on the PowerBook; all 306,432 pixels outside the frame are
  black in both shots.
- Inside the frame the differences are the TV picture (another frame of
  the loop) and the menu buttons and texts, which come with the dialog
  manager (Phase 3).
- The logo movie is centred on the 1024x768 screen as on Windows
  (640x480 at 192,144).
- Speed (debug build, 1024x768): the TV loop ran 197 frames in 13.35 s
  (14.8 fps, the movie's 15 fps); the logo played its 129 frames in
  8673 ms.

## Not done

- The release of the shell art (0x006F1D20) is still open (docs/todo.md).
- QEMU not run for this milestone.
