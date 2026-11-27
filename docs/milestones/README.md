# Milestones

One folder per milestone (docs/plan.md): what was shown, on which machine,
with which build, and the screenshots. Until the owner frees the PowerBook
(it runs Siedler 4 PPC for now, owner's decision 2026-11-27), Mac pictures
come from the RA2 QEMU instance (`tools/os9-emu.sh`, os9-emu skill);
Windows reference pictures come from `tools/ra2ref.sh` (the original
game.exe under Proton, 800x600).

Screenshots show game content and are kept here by the owner's decision
(private repository, 2026-11-27, as in Siedler 4 PPC). They must be
removed before the repository is ever made public.

| Milestone | Date | Shown |
|---|---|---|
| [m0](m0/) | 2026-11-27 | Phase 0 complete: Windows reference (main menu, skirmish setup, running skirmish), RA2 QEMU instance with the game data, analysis state; no Mac build yet |
| [m1](m1/) | 2026-11-28 | Phase 1 exit: reconstructed start-up mounts the MIX archives and loads rules.ini/art.ini/ai.ini, test frame in the RA2 QEMU instance and on the host |
