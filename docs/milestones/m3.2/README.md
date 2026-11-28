# m3.2 — Menu navigation (2026-11-28)

The front-end menus now respond to the mouse as on Windows:
- The buttons slide in and out (DrawCampaignMenuTransition 0x005E5150 with its
  opening and closing paths).
- Hovering a button shows its tool tip in the status line.
- A click goes through BN_CLICKED → WM_COMMAND to the dialog procedure.
- Select_Game 0x005135F0 runs the single-player submenu (dialog 0x100, procedure
  0x00513290, runner 0x005EAB60).
- "Hauptmenü" returns to the main menu, and "Spiel beenden" ends the game.

Still logged and not done here:
- The sounds (m3.3).
- The exit question's popup: WWMessageBox 0x005B46B0 with dialog 0x120 answers OK
  for now.
- The other menu choices (m3.4–m3.6).

Build: `retro68/build-german-debug`. The script is `tests/autotest/phase3-menu.txt`
(640x480): main menu, tool tip, press, single-player menu, back, exit. The new
autotest command `expect_exit` lets the game's own quit end the test.

## PowerBook G3 Lombard (Mac OS 9.2.2), 640x480

Run 20261128-222645, `result=pass`.

| | |
|---|---|
| Opening transition | ![](powerbook-01-opening-transition.png) |
| Tool tip "Kampagne oder Gefecht starten." | ![](powerbook-02-tooltip.png) |
| Button pressed | ![](powerbook-03-pressed.png) |
| Closing transition | ![](powerbook-04-closing-transition.png) |
| Single-player menu | ![](powerbook-05-single-player.png) |
| Back in the main menu | ![](powerbook-06-main-again.png) |

Windows reference (ra2ref, 640x480): the single-player menu and the exit question
that is still to come.

![](ref-single-player.png) ![](ref-exit-confirm.png)

Windows | PowerBook | differences:

![](compare-ref-powerbook-single-player.png)

Comparison with ra2ref, ignoring the TV and the warning box:

| Screen | Match |
|---|---|
| Main menu, and back in it | 100.00 % |
| Tool tip | 99.69 % |
| Single-player menu | 99.66 % |
| Single-player menu with tool tip | 99.56 % |

- **Tool tip:** the remaining difference is the typewriter, which the shot caught
  three letters earlier.
- **Single-player menu:** in the reference, "Einsatz laden" is enabled because its
  prefix has save games. With no save game it is disabled, as in the port.
- **Pressed frame:** SDBTNANM frame 4, a bright yellow bar. This state was not yet
  checked against the reference (docs/todo.md).
- **Not tested:** the navigation at 800x600 on hardware (the script uses 640x480
  coordinates), and QEMU.
