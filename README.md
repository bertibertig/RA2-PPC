# RA2 PPC

A native Mac OS 8.6–9.2.2 (PowerPC) port of **Command & Conquer:
Alarmstufe Rot 2** (Westwood Studios, 2000; English: *Red Alert 2*),
reconstructed from the Windows executable (patch 1.006). Goal: looks and
plays 1:1 like the Windows original. German first, English second;
*Yuri's Rache* (Yuri's Revenge) afterwards.

> This repository contains **no game code and no game data**. You need your
> own copy of the game. Everything taken from it stays outside the
> repository.

## License

GPL-3 (`LICENSE`); see [docs/licenses.md](docs/licenses.md) for the
references used and EA's additional terms. Not affiliated with Electronic
Arts; "Command & Conquer" and "Red Alert" are EA trademarks.

## Status

Phase 0 (foundations) done 2026-11-27; next: Phase 1 (platform layer) — see [docs/plan.md](docs/plan.md)
and [docs/todo.md](docs/todo.md).

## System requirements (planned)

| | Minimum | Recommended |
|---|---|---|
| Mac OS | 8.6 | 9.2.2 |
| CPU | PowerPC G3 300 MHz | G3 400 MHz or G4 |
| RAM | 128 MB (96 MB for the game) | 256 MB |
| Display | 640x480, thousands of colors, 2 MB VRAM | 800x600, 4 MB VRAM or more |
| Disk | 1.2 GB on Mac OS Extended (HFS+) | 2 GB with Yuri's Revenge |

Windows original: Pentium II 266 MHz, 64 MB, 2 MB VRAM, 350 MB. Why the
Mac needs more and what is measured when: [docs/requirements.md](docs/requirements.md).

## Setup

```sh
cp local.env.example local.env          # fill in your paths
git config core.hooksPath tools/hooks   # refuses commits of game data
tools/ghidra_headless.sh import         # analysis database in re/ghidra/
python3 -I tools/vtable_targets.py game.exe > re/ghidra/game.exe.vtargets
tools/ghidra_headless.sh run game.exe CreateFunctions.java "$PWD/re/ghidra/game.exe.vtargets"
```

## Layout

| Path | Content |
|---|---|
| `retro68/` | PPC target: `RA2/` reconstructed game, `WWLib/` Westwood library, `Platform/` Windows/DirectX/Bink API layer (from Phase 1) |
| `re/` | `symbols/` names and types, `formats/` data formats, `scripts/` Ghidra scripts |
| `tools/` | Ghidra wrapper, module map, MIX reader, x86 oracle, Proton reference (`ra2ref.sh`), emulator and hardware test drivers |
| `tests/autotest/` | Scripted test runs (same scripts for Mac, emulator, host) |
| `docs/` | Plan, requirements, findings, todo, playtests |
