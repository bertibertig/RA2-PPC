# m3.4 — Options dialog (2026-11-29)

The "Optionen" button runs game.exe's options dialog 0xD5. It is reconstructed (MainOpt.cpp):
- the runner 0x00542460, the procedure 0x00542590 and apply 0x00542280;
- the resolution question 0xD9;
- the network dialog 0xD7 0x00542D60;
- `OptionsClass` with Load 0x005D8B00 and Save 0x005D91B0 through the RA2.INI database.

The owner-drawn controls come from stage 1: check boxes, trackbars, group boxes, combo boxes, list boxes, NewEdit fields and the PCX dialog art. The values are applied and saved to `ra2.ini` field by field: Options, Audio, Network, MultiPlayer.

Scripts (640x480):
- `tests/autotest/phase3-options.txt`: the controls and the resolution question.
- `tests/autotest/phase3-options-save.txt`: change values, leave, save.
- `tests/autotest/phase3-network.txt`: type in the network values, OK.

## PowerBook G3 (Mac OS 9.2.2), 640x480

All three scripts pass. Afterwards `ra2.ini` on the Mac has exactly the changed values:
- options-save: `Difficulty=2`, `ShowHidden=yes`, `ScoreVolume=0.000000`;
- network: `[MultiPlayer] SendDelay=yes, PortNumberOverride=1234`, `[Network] Socket=12`.

| | |
|---|---|
| Options | ![](powerbook-01-options.png) |
| Network, values typed in | ![](powerbook-network-typed.png) |
| Resolution list open | ![](powerbook-03-dropped.png) |

Against the Windows original (ra2ref 640x480, warning box masked):

| Screen | Match |
|---|---|
| Options | 98.63 % |
| Network | 97.99 % |

The PowerBook matches QEMU at 99.74–99.76 % and the host at the same level.

Windows | PowerBook | differences:

![](compare-ref-powerbook-options.png)

## Remaining differences and open points

- **Drawing details of the owner-drawn controls:** the shading of the combo and edit backgrounds, and the 1 px offset of the trackbar grip.
- **Resolution change at run time:** not ported (stub 0x005434E0). The resolution question appears, the mode stays, and the shell is redrawn.
- **Not ported yet:**
  - the keyboard dialog 0xA3 and the 0xD5 tool tips;
  - IPX;
  - the rest of the session settings 0x0066F3A0;
  - the details listed in docs/todo.md.
- **WWMessageBox and the popup art** are still stubs, so dialog 0xD9 shows without its art.
- **Default resolution:** without `ScreenWidth`/`ScreenHeight` in `ra2.ini` it is now 640x480, as in the exe. The port used to default to 800x600.
