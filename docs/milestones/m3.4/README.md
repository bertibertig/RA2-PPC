# m3.4 — Options dialog (stage 1 of 2, 2026-11-29)

Stage 1 covers the owner-drawn controls of game.exe and the PCX dialog art:
- check boxes, trackbars, group boxes
- combo boxes with their drop-down list, scroll bars, list boxes
- NewEdit fields

The procedure behind the options dialog 0xD5 is still a port-only stand-in (`retro68/RA2/Init.cpp`). It does not fill the labels and does not save anything. Stage 2 brings the real procedure 0x00542590 with apply and save. Its work in progress is on the local branch `worktree-agent-a3f275652d150e8c9` and does not build yet.

Script `tests/autotest/phase3-options.txt` (640x480): check boxes, trackbars (click and drag), the resolution list (open, hover, choose, close), back to the main menu, quit.

| | |
|---|---|
| Options (QEMU) | ![](qemu-01-options.png) |
| After clicks and a drag | ![](qemu-02-changed.png) |
| Resolution list open | ![](qemu-03-dropped.png) |
| Second item chosen | ![](qemu-04-selected.png) |

## Verified

- **Host against the Windows original (ra2ref 640x480):** options 0xD5 97.96 % match, network 0xD7 97.38 %. The remaining differences are the labels the stand-in does not fill, the TV, a 1 px trackbar thumb offset, and the darker field backgrounds of the reference.
- **QEMU (Mac build):** the script passes, and the shots match the host's at 99.8 % (the differences are in the TV).
- **PowerBook 640x480:** the script passes. The shots match QEMU at 99.46–99.75 % (the differences are in the TV).

![PowerBook: resolution list open](powerbook-03-dropped.png)
