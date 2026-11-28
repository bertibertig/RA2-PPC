# m2.4 — Bink movies in the front end (2026-11-28)

The movies of the start-up and the main menu play: the Westwood logo
(`WESTLOGO.BIK`) after the 5 s title screen, then the looping TV picture
of the main menu (`RA2TS_L.BIK` at 800x600, `RA2TS_S.BIK` at 640x480)
over the shell background.

- Decoder: FFmpeg 4.4's Bink video decoder and a port of its RDFT audio
  decoder (`retro68/third_party/bink`, LGPL 2.1+, see its README), on
  Mana PPC's FFmpeg compat layer. Host test `tests/bink/run.sh`: all 991
  pictures of the three movies are byte-identical to FFmpeg's decode,
  the logo's audio is at 108 dB SNR against FFmpeg's.
- `BINKW32.DLL` (`Platform/binkw32.cpp`): the 13 functions game.exe
  imports, YUV to RGB565/RGB555 by tables, audio through a looping
  DirectSound buffer, timing by the millisecond clock.
- Game side: the Bink player (`RA2/Binkmovie.cpp`, 0x0042FE50..
  0x00430D1F), `Play_Movie` 0x005A02D0, the movie handles and the name
  lookup (`RA2/Movie.cpp`), the end of `Init_Game` (title wait, `[Intro]
  Play`, "Playing startup movie."). The TV loop runs through the movie
  handle as the menu's control 1818 does it (Alternate surface, 34 ms
  timer, copy to Primary, `Goto(1)` at the end); the control itself is a
  stand-in in `Conquer.cpp` until the dialog manager (Phase 3).

Build: `retro68/build-german-debug`; script `tests/autotest/phase2-movie.txt`.

## PowerBook G3 Lombard (Mac OS 9.2.2)

800x600 (the reference's `ra2.ini`), the logo about 4.8 s in and the TV
about 6.6 s into the menu:

![PowerBook logo](powerbook-logo-800x600.png)

![PowerBook menu](powerbook-menu-tv-800x600.png)

- Every TV pixel of the three menu shots equals the expected conversion
  of the decoded frame (frames 35, 88 and 156; the decode itself is
  identical to FFmpeg's), 0 differing pixels in RGB555.
- Speed (RA2PPC-Debug.log, debug build): the logo, 640x480, played its
  129 frames in 8654 ms (8.6 s nominal), 19.1 ms decode and 19.3 ms
  conversion per frame. The TV, 632x570: 20.9 ms decode, 22.5 ms
  conversion; 175 frames in 11.9 s (14.7 fps, the 34 ms timer).
- Timing: the logo starts 5.1 s after the title appears (5 s title);
  the menu follows 9.1 s after the logo starts (opening the movie
  0.27 s, playing it 8.65 s; ra2ref, shots every 1.3 s: about 8.5 s).
- 640x480 (the install's `ra2.ini`): [logo](powerbook-logo-640x480.png),
  [menu with RA2TS_S](powerbook-menu-tv-640x480.png); 128 frames decoded
  in 2442 ms, the TV at 15.7 ms decode and 13.5 ms conversion per frame.
- Autotest `result=pass` both modes (runs 20261128-201610,
  20261128-201658).

## Against Windows (ra2ref, 800x600)

![Windows logo](ref-logo-800x600.png)

![Windows menu](ref-menu-tv-800x600.png)

The reference shots come from a live run, so they show other frames than
the PowerBook shots. Same frame side by side: the port's conversion of
the frame the reference shows (bit-identical to what the PowerBook draws,
see above):

- TV frame 254: [compare-ref-port-tv-frame254.png](compare-ref-port-tv-frame254.png),
  91.1 % of the pixels equal in RGB555, the rest one 5-bit step off.
- Logo frame 39 at (80,60) on black: [compare-ref-port-logo-frame39.png](compare-ref-port-logo-frame39.png),
  94.4 % equal, the rest one step; the black border is black in both.

The one-step differences come from RAD's own YUV conversion (rounding,
chroma); the formula is BT.601 limited range as in FFmpeg.

## Not done / open

- Movie sound: the game's sound system is not ported yet (Phase 3), so
  `BinkSetSoundSystem` is not called and movies play silently, as the exe
  does without sound. The audio path of the shim is in place but not yet
  heard on the Mac.
- Escape does not end the logo yet (WWKeyboardClass, Phase 3).
- Subtitles (`SUBTITLE.TXT`, none in the German data), the VQA player,
  the first-time intro `A00_F00E` (only with `[Intro] Play=yes`) not
  shown here.
- QEMU not run for this milestone (PowerBook first).
