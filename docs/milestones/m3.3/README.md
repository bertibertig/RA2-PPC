# m3.3 — Menu sound and music (2026-11-29)

The front end is no longer silent:
- The Westwood logo movie plays with its sound.
- The menus play their music: GRINDER, the theme INTRO, at ScoreVolume.
- The slide-in and slide-out sounds and the button clicks play.

What is behind it:
- **Audio library:** game.exe's Westwood audio library, reconstructed: device and channels, the DirectSound driver, IMA/PCM decoding, audio.idx/audio.bag, events and WAV streams.
- **Game layer:** VocClass, ThemeClass, the [Audio] part of OptionsClass, and Game::CallBack.
- **Platform:** DirectSound on the Sound Manager. Each looping buffer is a ring of four segments, re-queued from the callback. The host build has a software mixer whose output can be dumped with RA2_HOST_AUDIO_DUMP.

Build `retro68/build-german-debug`. Scripts:
- `tests/autotest/phase3-menu.txt` (640x480): navigation with clicks.
- `tests/autotest/phase3-sound.txt`: 40 s of menu music. It has no clicks, so it runs at any resolution.

## Verified

| Where | Result |
|---|---|
| Host | The dump has GRINDER sample-exact, the clicks and slides at the script times, and the level within 0.3 dB of the original under Proton |
| PowerBook 640x480 | The menu script passes; 40 s of music pass. The ring plays at the real rate: 4.1 segments/s of 21504 bytes = 22050 Hz stereo. Free memory 75 MB |
| PowerBook 800x600 | Since the Bink fix (below): 5 of 5 runs pass, and 200 s in the main menu with 7 TV loops pass. Before it, 3 of 7 runs froze |
| QEMU 640/800 | All runs pass, including 7 loops of the TV movie at 800x600 (200 s) |

| PowerBook 640x480, 40 s of music | PowerBook 800x600, 40 s of music |
|---|---|
| ![](powerbook-640-main-music-40s.png) | ![](powerbook-800-main-music-40s.png) |

That the music can be heard on the PowerBook is shown only by the log (heartbeat: the segments advance through the Sound Manager's callbacks). Nobody has listened to it yet.

## Found and fixed on the PowerBook

- **Retro68's `open()` always asks for `fsRdWrPerm`.** The File Manager grants write permission to one path of a file at a time. The second open of LANGUAGE.MIX (audio.idx and audio.bag are read at the same time) therefore failed, and the game looped forever without giving up the CPU. Read-only files are now opened with `fsRdPerm` (`retro68/Platform/win32_file.c`).
- **Virtual memory is on on the PowerBook.** Everything the interrupt-time callback touches is now held in physical memory: the app's code and globals, the buffer objects, the sample buffers and the channel records. This is a precaution that is right anyway; the 800x600 freezes had another cause (next points).
- **Channels go back only at task level, with a flush.** Empty segments are not queued.
- **The freezes at 800x600 were not the sound.** They also happened with `-noaudio`, which `Parse_Command_Line` now evaluates (0x005151BA). The cause was the main menu's TV movie (632x570 at 800x600). When the G3 fell behind at the movie's last frame, `Draw_Frame`'s catch-up loop (`while (BinkWait() == 0)`) decoded past the end. `BinkNextFrame` jumped to frame 1 without restarting the clock, so every frame of the next round was overdue, and the loop never returned. The game never yielded the CPU, so MacDbgAgent looked frozen too. Now `BinkWait` reports "wait" at the last frame, and the game decides (Is_Finished, then Goto(1) or the end). The clock also restarts after a wrap. On the host, with decoding slowed to 70 ms per frame, the old state hangs at the Westwood logo; the new one runs the logo and three TV loops and quits cleanly.
- **Long autotests** need `--set yield_ticks=120`. Otherwise the game yields the CPU only every 10 s, and on a busy G3 macdbg can miss the agent 10 times in a row and report a freeze that is not one.

![PowerBook 800x600 after 200 s and 7 TV loops](powerbook-800-after-7-tv-loops.png)

## Open

- Nobody has listened to the PowerBook yet (there is no audio capture). The log only shows that the segments advance through the Sound Manager's callbacks at the real rate.
- DingusPPC/8.6, the mixer's CPU load, and the ring gaps by ear are not tested.
- In debug builds, `RA2PPC-Debug.log` gets a heartbeat line every 2 s ("dsound: heartbeat") for diagnosis.
