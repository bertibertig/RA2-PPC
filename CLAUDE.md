# RA2 PPC — Claude Code

@AGENTS.md

Status, findings, plan and open work: `docs/` (plan.md, requirements.md,
findings.md, todo.md, playtest.md). Keep todo.md current when finishing or
discovering work.

Sister projects and templates: Siedler 4 PPC (`../Siedler4-PPC`, the
closest template: "reconstruct from the exe", platform layer, Bink, Proton
reference, autotest, playtests, regression suite), Mana PPC (`../ManaPower`,
x86 oracle, profiler) and JA2 PPC (`../JA2-PPC/ja2`, the original Win32/
DirectDraw shim layer). Check there before writing a Windows API shim or a
test tool from scratch.

## Tooling

- Skills in `.claude/skills/`: `ra2-re` (Ghidra/REA reconstruction),
  `ra2ref` (original under Proton, hidden, sound in a null sink),
  `mac-hw-test`, `os9-emu`; `ra2-build` and `ra2-profile` follow with the
  first build (Phase 1).
- Everything runs in the background: the reference on its own Xvfb with
  its sound in a null sink (recorded when audio must be compared),
  emulators headless. Nothing appears or sounds on the user's desktop.
- MCPs: `macdbg` (`.mcp.json`, PowerBook G3 deploy through MacDbgAgent,
  project `ra2`, `MAC_HARDWARE.md`) and REA
  (`mcp__rea__*`, user-level) for reverse engineering. REA's deep analysis
  needs Ghidra 12.1.x (docs/todo.md); its PE inspectors work.
- Machine-specific paths (toolchain, game data, Proton, emulator images)
  live only in the git-ignored `local.env` (template `local.env.example`).
- `game_files/` is copyrighted and must never be committed; the pre-commit
  hook (`git config core.hooksPath tools/hooks`) enforces it.
- Commit author email: sascha.bertleff@proton.me (set in the repo config).
