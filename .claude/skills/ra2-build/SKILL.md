---
name: ra2-build
description: Configure and build the RA2 PPC Retro68 targets (German/English, debug/release, profile) and the 32-bit Linux host build, and locate the deployable RA2PPC.bin, .dsk and bundle. Use before any hardware or emulator test, after every code change, and when switching toolchains.
---

# Building RA2 PPC

All paths relative to the repo root. Machine-specific paths live in the
git-ignored `local.env` (template `local.env.example`); scripts load it
through `tools/local-env.sh`.

## Toolchain

Same as Siedler 4 PPC, JA2 PPC and Mana PPC: Retro68 `powerpc-apple-macos`
(GCC 16.1, universal interfaces) from `RETRO68_TOOLCHAIN`; toolchain file
`$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake`.
The game is MSVC 6 C++: game and WWLib sources build with `-std=gnu++98`,
`-fshort-wchar` (16-bit wide strings), Latin-1 input. A build dir is bound
to its toolchain.

SDL2 (`retro68/third_party/sdl2macos9`, submodule at the commit Siedler 4
PPC uses; `git submodule update --init` after a clone) and its port
patches come from Siedler 4 PPC (`retro68/cmake/SDL2Classic.cmake`,
`retro68/patches/sdl2macos9/`). The fork's Makefile builds in a copy
under the build dir, so build dirs never share objects.

## Sources

`retro68/CMakeLists.txt` keeps the lists in variables:
`RA2_PLATFORM_SOURCES` (Platform/, without the shells `sdl.c`/`host.c`),
`RA2_WWLIB_SOURCES` (defined by `retro68/WWLib/WWLib.cmake`, included
OPTIONAL) and `RA2_GAME_SOURCES` (retro68/RA2/). One path per line, relative
to `retro68/`: `tools/host_run.sh` reads the same lists with sed, so keep
that format (comments on their own lines).

## Configurations

| Dir | Flags |
|---|---|
| `retro68/build-german-debug` (default for validation) | `-DRA2_LANGUAGE=german -DRA2_DEBUG_BUILD=ON` |
| `retro68/build-german-release` | `-DRA2_LANGUAGE=german -DRA2_DEBUG_BUILD=OFF` |
| `retro68/build-english-debug` | `-DRA2_LANGUAGE=english -DRA2_DEBUG_BUILD=ON` (Phase 9) |
| `retro68/build-yuri-debug` | `-DRA2_LANGUAGE=german -DRA2_DEBUG_BUILD=ON -DRA2_YURI=ON` (Phase 9: Yuri's Revenge) |
| `retro68/build-yuri-english-debug` | `-DRA2_LANGUAGE=english -DRA2_DEBUG_BUILD=ON -DRA2_YURI=ON`, `RA2_INSTALL_DIR` = the English (Steam) install |
| `retro68/build-profile` | German + `-DRA2_PROFILE=ON` (see `ra2-profile`) |

```sh
. tools/local-env.sh
TC=$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
cmake -S retro68 -B retro68/build-german-debug -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$TC -DRA2_INSTALL_DIR="$RA2_INSTALL_DIR" \
  -DRA2_LANGUAGE=german -DRA2_DEBUG_BUILD=ON
cmake --build retro68/build-german-debug
```

`RA2_LANGUAGE` only sets `RA2_LANGUAGE_GERMAN`/`_ENGLISH` (window title so
far, and the date/time format); the data decide the language. An English
build takes `-DRA2_INSTALL_DIR` of the English install (`RA2_EN_INSTALL_DIR`
in local.env, the Steam folder); items are matched regardless of case. Host:
`RA2_LANGUAGE=english RA2_INSTALL_DIR=... RA2_HOST_BUILD=.host-out-en
tools/host_run.sh`.

`RA2_YURI=ON` builds Yuri's Revenge (gamemd.exe) from the same sources
(`RA2_YURI=1`; docs/plan.md "Phase 9 plan"): creator `RA2Y`, the port data
(`RA2Resources.dat`, `RA2Cursors.dat`, `RA2Voxel.dat`, icon) from the
user's `gamemd.exe`, the bundle adds `RA2_YURI_DATA_ITEMS` (ra2md.mix,
langmd.mix, expandmd01.mix, mapsmd03.mix, movmd03.mix, multimd.mix,
thememd.mix) and the `*.yro` map packs. File names that differ live in
`retro68/RA2/FileNames.h`. Host: `RA2_YURI=1 tools/host_run.sh` (output
`.host-out-yuri/`, writes `ra2md.ini` at 800x600, `RA2_HOST_YURI_RES`);
emulator: `RA2_YURI=1 tools/os9-emu.sh ...` (own working copy
`$EMU_WORK_DIR/ra2-yuri`). Every change for Yuri's Revenge must leave the
German Red Alert 2 build and its autotests unchanged.

Host build (logic debugging, 32-bit like the original; headless, log on
stderr): `tools/host_run.sh [--gdb] [--build-only]`. Output in `.host-out/` (the game runs there, so autotest `shot` files land in `.host-out/` too)
(`ra2host`, `bundle/` with symlinks to the install's data items and its
40 map packs `*.mmx` (177 multiplayer maps, as on the Mac and in ra2ref;
checked on every run), `ra2.ini`, `RA2Fonts.dat`, `RA2Cursors.dat`, `RA2Resources.dat` and `RA2Voxel.dat`).
`ra2.ini` is written fresh before every run (`tools/autotest_ini.py`: the
install's with `[Skirmish] GameMode=1, ScenIndex=0`, the state every
autotest runner starts from, because the game saves the chosen skirmish
map there); `RA2_HOST_KEEP_INI=1` keeps the last run's. Variables: `RA2_HOST_SECONDS`,
`RA2_HOST_SHOT` (+ `RA2_HOST_SHOT_AT`), `RA2_HOST_ESCAPE_AT`,
`RA2_HOST_SCRIPT` (Platform/host.c). Needs `gcc-multilib`/`lib32` and
Pillow for `tools/make_fonts.py`.

Host autotests: `RA2_HOST_SCRIPT=tests/autotest/<t>.txt RA2_HOST_SECONDS=1200
tools/host_run.sh` (run it from a scratch directory: the shots land in the
current one). The script ends with the log line `host script:
result=pass|fail|timeout` and the exit code is 1 unless it passed;
`timeout <s>`, `wait_log` and `expect_log <ms> <text>` (fail when the text
is not logged in time, e.g. `Reading scenario: MP06T2.MAP`) work as on the
Mac.

## Outputs

- `RA2PPC.bin` — MacBinary for macdbg (`machw.py autotest`, `project_run`) and LaunchAPPL.
- `RA2PPC.dsk` — HFS image.
- `RA2PPC Bundle/` (with `RA2_INSTALL_DIR`): `RA2PPC.bin`, `options.cfg`
  (from `retro68/options.cfg`), `RA2Cursors.dat` (tools/make_cursors.py:
  the window cursors from the user's game.exe), `RA2Resources.dat`
  (tools/make_resources.py: the dialog templates from the user's game.exe;
  upload it to the Mac folder with `macdbg put` when it changes),
  `RA2Voxel.dat` (tools/make_voxeldata.py: the voxel normal tables from
  the user's game.exe),
  `RA2Fonts.dat` (tools/make_fonts.py,
  Liberation Sans) and symlinks to the install's top-level data items
  (`RA2_DATA_ITEMS`: ra2.mix language.mix multi.mix theme.mix maps01.mix
  maps02.mix movies01.mix movies02.mix ra2.ini), plus the stamp
  `.bundle-complete`. `tools/os9-emu.sh deploy` copies the data items again
  when the stamp is newer than its image's data stamp (about 1.1 GB, a few
  minutes) and the port files (`RA2_PORT_FILES`, RA2Fonts.dat, RA2Cursors.dat, RA2Resources.dat, RA2Voxel.dat) every time.
  Built from local data; never committed.

## Checks after a build

- No new warnings in touched files; `RA2PPC.bin` newer than the sources.
- `tools/host_run.sh` still builds and runs (the stub logs
  `RA2 PPC Phase 1 stub`).
- Never commit build dirs, `.host-out/`, game data, logs or emulator images
  (the pre-commit hook in `tools/hooks/` refuses game data).
