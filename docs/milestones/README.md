# Milestones

One folder per milestone (docs/plan.md): what was shown, on which machine,
with which build, and the screenshots. Mac pictures come from the PowerBook G3 (macdbg project `ra2`, since
m2.1) and the RA2 QEMU instance (`tools/os9-emu.sh`, os9-emu skill; m0
and m1 were QEMU only);
Windows reference pictures come from `tools/ra2ref.sh` (the original
game.exe under Proton, 800x600).

Screenshots show game content and are kept here by the owner's decision
(private repository, 2026-11-27, as in Siedler 4 PPC). They must be
removed before the repository is ever made public.

| Milestone | Date | Shown |
|---|---|---|
| [m0](m0/) | 2026-11-27 | Phase 0 complete: Windows reference (main menu, skirmish setup, running skirmish), RA2 QEMU instance with the game data, analysis state; no Mac build yet |
| [m1](m1/) | 2026-11-28 | Phase 1 exit: reconstructed start-up mounts the MIX archives and loads rules.ini/art.ini/ai.ini, test frame in the RA2 QEMU instance and on the host |
| [m2.1](m2.1/) | 2026-11-28 | Title screen: PowerBook at 800x600 matches the Windows original (100.00 % of pixels), also 640x480, QEMU and host |
| [m2.2](m2.2/) | 2026-11-28 | Main menu background (shell frame) on the PowerBook, QEMU and host; frame pieces match ra2ref, TV Bink loop and menu dialog still open |
| [m2.3](m2.3/) | 2026-11-28 | Front-end mouse pointer (window cursor 104) on the PowerBook: 0 pixels off the Windows reference; live pointer in QEMU; autotest shot timing fixed |
| [m2.4](m2.4/) | 2026-11-28 | Bink movies: Westwood logo after the title and the looping main-menu TV on the PowerBook in real time; decoder identical to FFmpeg, colours within one 5-bit step of Windows |
| [m2.5](m2.5/) | 2026-11-28 | Shell borders at 1024x768 on the PowerBook: frame at (112, 84) on black, as in the Windows reference; end of Phase 2 |
| [m3.1](m3.1/) | 2026-11-28 | Main menu as game.exe's dialog 0xE2: buttons, German texts, title, warning box, TV control on the PowerBook, 100 % outside the TV against Windows |
| [m3.2](m3.2/) | 2026-11-28 | Menu navigation on the PowerBook: slide transitions, tool tips, single-player submenu, back, exit; screens equal to Windows |
| [m3.3](m3.3/) | 2026-11-29 | Menu sound and music: Westwood logo sound, GRINDER, slide and click sounds on the PowerBook at 640x480 and 800x600; the 800x600 hang was a Bink catch-up loop at the TV's loop (fixed) |
| [m3.4](m3.4/) | 2026-11-29 | Options and network dialogs reconstructed (0x00542590, 0x00542D60), values saved to ra2.ini; PowerBook 98.6 % / 98.0 % against Windows |
| [m3.5](m3.5/) | 2026-11-29 | Faction choice, load dialog, skirmish setup with countries, colours, maps and preview, and the map choice dialog on the PowerBook; faction choice 100 %, load 99.94 %, map choice 99.42 % against Windows; a message-pump hang on the G3 found and fixed |
| [m3.6](m3.6/) | 2026-11-29 | Message box (exit question), Videos & Team, movie list, sneak preview and credits on the PowerBook; all ten phase3 scripts pass; exit question and credits 100 % against Windows |
| [m4](m4/) | 2026-11-29 | Phase 4 exit: skirmish map with terrain, overlays, shroud, units (voxels), infantry, buildings, trees and the sidebar on the PowerBook; scrolling; MP06T2 99.31 % against Windows; load 6.9 s; a random G3 crash (uninitialized shapes) found with ASan |
| [m5](m5/) | 2026-11-30 | Phase 5 first pass: logic loop, movement, combat, production, skirmish AI, triggers, aircraft, economy, superweapons, victory/defeat; PowerBook 35–40 fps at 640x480 after a frame-rate pass; exit criterion (identical CRC) still open |
| [m5.10](m5.10/) | 2026-12-02 | Phase 5 exit, playable: skirmish AI wins against a passive player on all five fixed seeds; ALL01/SOV01 from start to victory, score screen and next mission on the PowerBook; combat, crates, in-game menu; FPS counter; 30–41 fps at 640x480 |
