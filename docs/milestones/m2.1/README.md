# m2.1 — Title screen identical to the original (2026-11-28)

The loading title screen of game.exe 1.006 reconstructed: start-up now
switches the video mode and creates the DirectDraw surfaces as the exe does
(`WWLib/Video.cpp`, `Dsurface.cpp`, `Xsurface.cpp`, `RA2/Winstub.cpp`,
`Gscreen.cpp`), loads RA2.CSF (`RA2/Stringtable.cpp`) and GAME.FNT
(`WWLib/Bitfont.cpp`, `RA2/Dialog.cpp`), and `Load_Title_Screen`
(0x00516560, `RA2/Init.cpp`) draws GLSL.SHP/GLSS.SHP through
`ConvertClass` and `CC_Draw_Shape` (`WWLib/Convert.cpp`, `Blitters.cpp`,
`Shape.cpp`) with the copyright, the Westwood line and "Wird geladen..."
from the string table. Details: docs/findings.md "Title screen and
rendering core".

Build: `retro68/build-german-debug` (Retro68 GCC 16.1, debug), German data;
script `tests/autotest/phase2-title.txt` (title shot right after start).

## PowerBook G3 Lombard (Mac OS 9.2.2, macdbg project `ra2`)

![PowerBook 800x600](powerbook-title-800x600.png)

- 800x600 (`ra2.ini` of the reference installed for the run): **100.00 %
  of the pixels match the Windows original** (`tools/compare_screens.py`;
  every channel within 5/255, the RGB555 quantisation of the Mac screen).
  Side by side: [compare-ref-powerbook-title-side.png](compare-ref-powerbook-title-side.png).
- 640x480 (the install's `ra2.ini`): GLSS.SHP, within 4/255 of the host
  picture ([powerbook-title-640x480.png](powerbook-title-640x480.png)).
- RA2PPC-Debug.log: title shown 1.6 s after start (800x600), autotest
  `result=pass` both modes (runs 20261128-175729, 20261128-175829).
- No Cam Link capture: no capture device was attached to the Linux host;
  the pictures are the game's own surface (autotest `shot`).

## Windows reference (ra2ref, Proton, 800x600)

![Windows](ref-title-800x600.png)

## RA2 QEMU instance and host

- QEMU (`EMU_RA2_INI` = the reference's ra2.ini, 800x600):
  [qemu-title-800x600.png](qemu-title-800x600.png), within 5/255 of
  Windows.
- Host (32-bit Linux, RGB565): [host-title-800x600.png](host-title-800x600.png)
  every pixel within 1/255 of Windows;
  [host-title-640x480.png](host-title-640x480.png).

## Not shown / open

- The mouse cursor (not drawn yet) and the wwlogo Bink that follows the
  title in the original.
- The port holds the title for its 5 s (TitleScreenEndTime) and then draws
  the main-menu background (m2.2).
