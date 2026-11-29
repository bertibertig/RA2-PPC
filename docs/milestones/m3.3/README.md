# m3.3 — Menu sound and music (stage, 2026-11-29)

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
| PowerBook 800x600 | 4 of 7 runs pass; 3 froze (see below) |
| QEMU 640/800 | All runs pass, including 7 loops of the TV movie at 800x600 (200 s) |

| PowerBook 640x480, 40 s of music | PowerBook 800x600, 40 s of music |
|---|---|
| ![](powerbook-640-main-music-40s.png) | ![](powerbook-800-main-music-40s.png) |

That the music can be heard on the PowerBook is shown only by the log (heartbeat: the segments advance through the Sound Manager's callbacks). Nobody has listened to it yet.

## Found and fixed on the PowerBook

- **Retro68's `open()` always asks for `fsRdWrPerm`.** The File Manager grants write permission to one path of a file at a time. The second open of LANGUAGE.MIX (audio.idx and audio.bag are read at the same time) therefore failed, and the game looped forever without giving up the CPU. Read-only files are now opened with `fsRdPerm` (`retro68/Platform/win32_file.c`).
- **Virtual memory is on on the PowerBook.** Everything the interrupt-time callback touches is now held in physical memory: the app's code and globals, the buffer objects, the sample buffers and the channel records.
- **Channels go back only at task level, with a flush.** Empty segments are not queued.

## Open

- **Hard freeze at 800x600, now and then.** After the memory holds, 1 of 2 runs at 800x600 froze. Once it was right at the restart of the main menu's TV movie (between 44 and 46 s).
- **Not yet run on the PowerBook:** the last holds (SampleData and the channel records), and a run without sound (`--set command_line=-noaudio`). The second one separates the movie loop from the sound.
- Every 2 s `RA2PPC-Debug.log` shows the playing rings and the free memory ("dsound: heartbeat").
- DingusPPC/8.6 not tested, nor the mixer's CPU load and the ring gaps by ear.
