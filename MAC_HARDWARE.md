# Real PowerBook G3 Test Workflow

Real-hardware tests go through
[macdbg](https://github.com/bertibertig/macppc-debug-interface): the
`macdbg` MCP server/CLI runs on the Linux build machine, and **MacDbgAgent**
runs on the PowerBook (Mac OS 9.2.2) as a Startup Item. The agent is its own
FTP server (port 2121, passive ports 2122-2129) and a LaunchAPPL-compatible
listener (port 1984) that puts launched apps into the selected project's
folder. No FTP server, no LaunchAPPLServer and no per-game server copies are
needed on the Mac.

macdbg uploads, launches, waits for the quit, collects logs and screenshots,
drives mouse and keyboard, records the screen and quits hung apps. It is not
a source-level debugger (no breakpoints or PPC registers); MacsBug or another
classic debugger remains a separate optional tool. The day-to-day workflow is
the `mac-hw-test` skill (`.claude/skills/mac-hw-test/SKILL.md`).

## Build machine (Linux)

- A working Retro68 `powerpc-apple-macos` toolchain (paths in `local.env`).
- CMake, Ninja, Python 3.10+; FFmpeg for Cam Link capture.
- A macdbg checkout in `~/Coding/macppc-debug-interface` (other places:
  set `MACDBG_HOME` for `tools/machw.py` / `tools/upload_bundle.py` and
  `PYTHONPATH` for the CLI).
- The checked-in `.mcp.json` starts the `macdbg` MCP
  (`python3 -m macdbg mcp` with `PYTHONPATH=$HOME/Coding/macppc-debug-interface`).
  After a macdbg update restart the MCP server (or use `framework_update`).
- A legally owned Command & Conquer Alarmstufe Rot 2 installation (paths in
  `local.env`).

### Target and project

Targets live in `~/.config/macdbg/targets.json` (outside the repo; example
`examples/targets.example.json` in the macdbg checkout; passwords as `${VAR}`
from the environment). This port uses target `powerbook-g3-ra2` (the same
PowerBook as the other ports, 192.168.0.68, agent on port 2121) and the macdbg
project `ra2` (app `RA2PPC`, build `retro68/build-german-debug/RA2PPC.bin`,
logs `RA2PPC-Debug.log`, `RA2AUTOTEST.log`).

```sh
export PYTHONPATH=~/Coding/macppc-debug-interface
python3 -m macdbg targets
python3 -m macdbg projects
python3 -m macdbg project_status --project ra2
```

### First step: RA2's folder on the Mac

RA2 has no folder on the PowerBook yet. Set one up once, register it as the
project's `mac_dir`, then upload the game data:

```sh
python3 -m macdbg mkdir --target powerbook-g3-ra2 --path '/Powerbook G3 OS922/Coding/RA2-PPC'
python3 -m macdbg project_edit --name ra2 --mac-dir '/Powerbook G3 OS922/Coding/RA2-PPC'
python3 tools/upload_bundle.py
```

`upload_bundle.py` copies the bundle's game data (~700 MB, ~1.1 GB with
Yuri's Revenge) into `mac_dir`, resumes interrupted uploads and uses HFS
short names for names over 31 characters (`tools/hfs_name.py`). The app is
uploaded by every run.

### Yuri's Revenge and English: projects `ra2-yuri`, `ra2-en` (Phase 9)

Two more projects on the same target, each with its own folder:
`ra2-yuri` (`/Powerbook G3 OS922/Coding/RA2MD-PPC`, build
`retro68/build-yuri-debug`) and `ra2-en` (`.../Coding/RA2-PPC-EN`, build
`retro68/build-english-debug`, data from the English Steam install). Their
archives are not copied again: `--share` makes a Finder alias for each
.mix/.mmx/.yro that exists with the same name and size in the German
folder (the port resolves aliases when it opens a file).

```sh
python3 tools/upload_bundle.py --project ra2-yuri --bundle 'retro68/build-yuri-debug/RA2PPC Bundle' \
  --share '/Powerbook G3 OS922/Coding/RA2-PPC'
python3 tools/machw.py --project ra2-yuri autotest tests/autotest/phase9-yr-frontend.txt \
  --build retro68/build-yuri-debug --out .hw-out-yuri/frontend
python3 tools/machw.py --project ra2-en autotest tests/autotest/phase3-menu.txt \
  --build retro68/build-english-debug --out .hw-out-en/menu
```

With a YR build `machw.py` also uploads `ra2md.ini` (800x600).

## PowerBook G3

1. Mac OS 9.2.2 (8.6-9.2.2 supported) with Open Transport TCP/IP and a fixed
   or reserved address (the one in `targets.json`).
2. `MacDbgAgent` (from `dist/` of the macdbg checkout, MacBinary; decode with
   StuffIt Expander) in the Startup Items of the System Folder
   ("Startobjekte" on the German system), so it starts with the Mac. macdbg
   updates it in place when it differs from the checkout.
3. Optional: a password in `MacDbgAgent Prefs` (System Folder/Preferences,
   "Preferences"/"Einstellungen"), referenced as `${VAR}` in `targets.json`.
4. LaunchAPPLServer must not run (it also wants port 1984); RumpusFTP is not
   needed.

## Build and Run

```sh
. tools/local-env.sh
TC=$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
cmake -S retro68 -B retro68/build-german-debug -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$TC -DRA2_INSTALL_DIR="$RA2_INSTALL_DIR" \
  -DRA2_LANGUAGE=german -DRA2_DEBUG_BUILD=ON
cmake --build retro68/build-german-debug
```

The artifact to run is `retro68/build-german-debug/RA2PPC.bin`; the bundle
(`RA2PPC Bundle/`) holds the game data for `upload_bundle.py`. Then:

```sh
python3 -m macdbg status --target powerbook-g3-ra2      # Mac and agent up?
python3 tools/machw.py autotest tests/autotest/phase2-title.txt   # scripted run -> .hw-out/
python3 -m macdbg project_run --project ra2             # unscripted: upload, launch, wait, logs
python3 -m macdbg project_logs --project ra2
```

`machw.py autotest` (macdbg `project_autotest`) uploads the script and an
`options.cfg` naming it, runs the build, waits for the quit and downloads
`RA2AUTOTEST.log`, `RA2PPC-Debug.log`, `RA2PROF.csv`, `RA2TRACE.txt` and the
screenshots (PNG) into `.hw-out/`; exit code 0 means `result=pass`. There is
no time limit and no port lock. Run records go to `.macdbg/runs/<id>/`.

## Troubleshooting

- `status` does not answer: is the PowerBook on, is MacDbgAgent in the
  Startup Items, is the address in `targets.json` right? If the agent does
  not start after booting, the Finder is usually waiting for a server volume
  password: move the aliases out of `Systemordner/Server`.
- Port 1984 busy: LaunchAPPLServer still runs; quit it (or
  `macdbg site --command "PREF launchappl_takeover 1"`).
- `project ra2 has no mac_dir`: do the first step above.
- The app launches but data is missing: check `ls --path '<mac_dir>'`
  against the bundle, rerun `tools/upload_bundle.py`, keep the archive names
  and case expected by the port.
- The app hangs: `screenshot`, `ps`, `tail --path '<mac_dir>/RA2PPC-Debug.log'`,
  then `app_quit --who RA2PPC` (`--force true` if needed); only a frozen Mac
  needs the user.

## Security

Without a password the agent gives full file system access and starts
programs over the network. Use it only on a trusted LAN, set a password if
others share the network, and never expose ports 2121-2129 or 1984 to the
Internet.

## References

- macdbg: `~/Coding/macppc-debug-interface/README.en.md`
  (<https://github.com/bertibertig/macppc-debug-interface>)
- Skills: `mac-hw-test`, `ra2-build`, `ra2-profile`, `os9-emu` (QEMU when the
  Mac is off)
- Repository build instructions: `README.md` and `retro68/README.md`
