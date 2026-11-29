# m3.6 — Message box, Videos & Team, credits (2026-11-29)

The rest of the front end:
- **Message box:** WWMessageBox (0x005B46B0, 0x005B48C0) with the popup art (PUDLGBGN, MNBTTN). It replaces the stub that always answered OK. "Spiel beenden" now asks "Soll Alarmstufe Rot 2 wirklich beendet werden?", and "Abbrechen" returns to the main menu. The network dialog's warnings use the same box.
- **Videos & Team** (dialog 0x101, 0x005133E0):
  - "Kurzvorschau" plays the sneak preview.
  - "Videos abspielen" opens the movie list (0x129, 0x005134C0, filled by OptionsClass 0x005DA470 from the campaign progress).
  - "Team ansehen" runs the credits (Egos.cpp 0x004B37C0, 0x004B3690; PrintTextFixedLength 0x005FE1B0).
- **Keyboard queue:** WWKeyboardClass (Keyboard.cpp). Escape ends movies and the credits.
- **Disabled buttons** have the menu's dark red text colour (0x00AC109C).

Build `retro68/build-german-debug`. New scripts: `tests/autotest/phase3-exit-cancel.txt`, `phase3-videos.txt` and `phase3-credits.txt`. The older scripts now answer the exit question with OK.

## Verified on the PowerBook G3 (640x480)

All ten phase3 scripts pass on the PowerBook with the merged build (2c857e2): menu, exit-cancel, videos, credits, network, options, options-save, campaign, load and skirmish. The comparison is against the original under Proton (ra2ref), with the warning box (496,36,616,106) masked.

| Screen | PowerBook vs. Windows |
|---|---|
| Exit question | 100 % |
| Main menu after "Abbrechen" (TV masked) | 100 % |
| Videos & Team (TV masked) | 99.69 % |
| Movie list (selected line masked) | 100 % |
| After the sneak preview (TV and status line masked) | 100 % |
| Credits, at the same scroll position | 100 % |
| Network warning | 99.45 % |

**Credits:** they scroll at 62.5 px/s on the PowerBook. The host and QEMU measure about 64 px/s. Each shot is compared with the reference frame at the same scroll position: the PowerBook's frame at 3 s equals the reference frame s-cred2 pixel for pixel when shifted by 24 px.

**Sneak preview:** it plays on the PowerBook, but the frame at 4 s is a different one than in the reference. This is timing.

| Exit question | Videos & Team |
|---|---|
| ![](powerbook-01-exit-question.png) | ![](powerbook-02-videos-team.png) |

| Movie list | Sneak preview |
|---|---|
| ![](powerbook-03-movie-list.png) | ![](powerbook-04-sneak-preview.png) |

| Credits | Network warning |
|---|---|
| ![](powerbook-05-credits.png) | ![](powerbook-06-network-warning.png) |

Exit question, Windows | PowerBook | differences:

![](compare-ref-powerbook-exit.png)

## Found on the PowerBook

The first PowerBook run of `phase3-credits.txt` passed but never showed the credits. The click on "Team ansehen" came 2.5 s after "Videos & Team", while the G3 was still sliding the menu in, so it was lost. The script now waits 4 s. As in m3.5, a passing script only means that nothing crashed; the shots must be read.

## Open

- **Westwood Online menu** (0x0073A300) and the **LAN dialogs** (0x00523950, 0x005BC460, 0x005BD070): moved to Phase 10. Without a network, "Netzwerk" returns to the main menu, as in ra2ref.
- **Movie list:**
  - The port draws a selection bar on line 0 that ra2ref does not draw.
  - The list frame is 1 px off.
- **Credits:** the colour scheme pointer 0x007D83B4.
- **Not ported yet:**
  - the movie CD check (0x0046E4F0)
  - the keyboard queue's mouse buttons and WM_CHAR
  - the in-game disabled colours
