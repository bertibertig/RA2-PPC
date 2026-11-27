# Todo

Current phase: **0 — Foundations** (docs/plan.md).

## Phase 0

Done (2026-11-27):
- [x] Repo, AGENTS/CLAUDE, plan, requirements, findings, skills,
      pre-commit hook, local.env.
- [x] Ghidra project `re/ghidra/` with `game.exe` and `gamemd.exe`
      (`tools/ghidra_headless.sh import`); functions at every vtable
      target (`tools/vtable_targets.py`, `CreateFunctions.java`):
      game.exe 12,597 functions, gamemd.exe 13,364.
- [x] RTTI class list `re/symbols/classes.csv`, imports
      `re/symbols/imports.txt` (`tools/pe_inventory.py`).
- [x] Private GitHub repository `bertibertig/RA2-PPC`, remote `origin`.
- [x] REA: PE imports and resources of game.exe (docs/findings.md).

Open:
- [ ] Decide: license policy for the public references (EA's GPL-3
      RA1/TD source, YRpp, Vinifera, OpenRA): names/layouts only, or GPL-3
      for the whole port?
- [ ] Legally owned reference copy: compare `game.exe`/`gamemd.exe`
      hashes with an unmodified 1.006/1.001 (retail + patch or EA's "The
      Ultimate Collection"); this tree is a repack (docs/findings.md).
- [ ] REA deep analysis: REA accepts Ghidra 12.1.x only (installed 12.2):
      install a 12.1.4 next to it for REA (`GHIDRA_HOME` stays 12.2 for the
      project) or wait for a REA update; then `open_binary` game.exe and
      cross-check function boundaries on a sample.
- [ ] Ghidra: second pass for functions reached only through function
      pointers (scan `.data`/`.rdata` for `.text` addresses); target > 95 %
      of `.text` in functions.
- [ ] Identify the statically linked MSVC 6 CRT (Function ID/FLIRT
      signatures for VC6 `libc.lib`/`libcmt.lib`) and drop it from the work list.
- [ ] Module map (`tools/module_map.py`, adapt from Siedler 4 PPC): assert
      paths, RTTI vtables and code order → source file per function; seed
      `re/symbols/functions.csv` (`module,address,name,source_file,status,notes`).
- [ ] Apply RTTI names: vtable labels and virtual function names
      (`Class::vfN`) in Ghidra from `classes.csv` (script, rebuildable).
- [ ] Match `gamemd.exe` → `game.exe` functions (Ghidra Version Tracking
      or a hash/callgraph matcher) so YR knowledge transfers to RA2.
- [ ] Proton reference `tools/ra2ref.sh` (from Siedler 4's s4ref.sh):
      private Xvfb `:80`, prefix + game copy in `RA2REF_DIR`, registry keys
      the game needs (`HKLM\SOFTWARE\Westwood\Red Alert 2`), German main
      menu, skirmish start, sound into a null sink. Find the front end's
      resolution (docs/requirements.md "Display").
- [ ] Formats into `re/formats/`: MIX (encrypted header, key, SHA-1),
      SHP(TS), VXL/HVA, TMP, PAL, CSF, AUD/`audio.bag`, IMA ADPCM WAV
      (theme), Bink, map INI packs (IsoMapPack5, OverlayPack/DataPack), save
      game storage layout, `ra2.ini`.
- [ ] Role of `Blowfish.dll` (COM server): MIX keys or WOL only?
- [ ] Float use in simulation code (pathing, weapons, AI) → findings.
- [ ] x86 oracle (`tools/x86oracle/` from Siedler 4 PPC) for game.exe;
      one function (e.g. LCW decompression or `Random`).
- [ ] Verify the adapted test tools (`machw.py`, `os9-emu.sh`,
      `upload_bundle.py`) once a build exists; create the PowerBook FTP
      user/folder and machine id `powerbook-g3-ra2`.
- [ ] Skills still to write when their tools exist: `ra2-build`
      (Phase 1), `ra2-profile` (Phase 1/2), `ra2ref` script.
- [ ] Measure: install tree names over 31 characters (`tools/hfs_name.py`).

## Final polish (later)

Small deviations found while comparing with Windows go here.
