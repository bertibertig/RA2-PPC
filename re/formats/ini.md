# INI files (rules, art, sound, eva, theme, … and ra2.ini)

Plain 8-bit text, CR LF, `[Section]` headers, `Key=Value` lines, `;`
comments. Read by `INIClass` (vtable `0x007A2B34`, `Ini.CPP` 257
functions; nested `INIClass::INISection`/`INIEntry` list nodes) and
`CCINIClass` (`0x0079AAE4`, `Ccini.cpp`), which adds the typed getters
(houses, theaters, armor, fixed-point numbers, …) and the digest. Strings
in game.exe name `RULES.INI`, `ART.INI`, `SOUND.INI`, `EVA.INI`,
`THEME.INI`, `AI.INI`, `BATTLE.INI`, `LANGRULE.INI`, `RA2.INI`, `UI.INI`,
`MAPSEL.INI`, `MISSION.INI`, `KEYBOARD.INI`, `RMG.INI`, `MPModes.ini`,
`CoopCamp.ini`, `coopsave.ini`.

## Semantics (reference: EA INI.CPP, Westwood; to verify in game.exe)

- Section and key lookup case-insensitive; the first occurrence of a key
  wins; a duplicate section merges (one duplicate exists in `art.ini`, so
  the exact rule must be checked in game.exe).
- Values: leading/trailing blanks trimmed; inline `;` starts a comment.
- Lists (`[InfantryTypes]`, `[BuildingTypes]`, …) are `n=Name` with
  arbitrary keys; their order of appearance defines the type indices — this
  feeds the simulation and must be reproduced exactly.
- Maps (map.md) override `rules.ini` sections; `INIClass` keeps a SHA-1
  digest of the loaded text for multiplayer checks (`[Digest]`,
  reference).
- No `#include` and no `[#include]` in RA2 1.006 data (YR/Ares feature
  only; verified absent in all 27 `local.mix` INIs).

## Verified on the user's files (`ra2.mix::local.mix`)

27 INI files, all CR LF, all without bytes ≥ 0x80 except `eva.ini` (69):

| File | Bytes | Sections | Keys |
|---|---|---|---|
| rules.ini | 541 915 | 1191 | 17 476 |
| art.ini | 245 825 | 1300 (1 duplicate) | 10 342 |
| ai.ini | 84 972 | 241 | 4020 |
| sound.ini | 60 455 | 501 | 2356 |
| eva.ini | 58 619 | 357 | 1545 |
| urban.ini / temperat.ini / snow.ini | 30 093 / 25 269 / 22 603 | 119 / 91 / 80 | 1033 / 860 / 732 |
| tutorial.ini | 14 762 | 1 | 249 |
| mission.ini | 9756 | 101 | 325 |
| mapsel.ini | 7875 | 32 | 259 |
| battle.ini | 4054 | 29 | 163 |
| theme.ini | 3646 | 18 | 72 |

plus `keyboard.ini`, `coopcamp.ini`, `mpmodes.ini`, `mp*.ini` (game mode
overrides: battle, coop, duel, freeforall, meat, mw, naval, unholy),
`rmg.ini`, `ui.ini`, `key.ini` (the MIX public key, mix.md). The German
`language.mix` adds no INI; `ra2.mix` holds `key.ini` at top level.

## ra2.ini (install folder, written by the game)

Options file, read and written by the game (`RA2.INI`). The user's copy has
11 sections and 96 keys: `[Video]` (`ScreenWidth`, `ScreenHeight`, …),
`[Audio]`, `[Intro]`, `[Options]`, `[MultiPlayer]` and `[Multiplayer]`
(both spellings present — case-insensitive lookup makes them one section,
to be checked), `[Network]`, `[LAN]`, `[Skirmish]`, `[SerialDefaults]`,
`[WonlinePref]`. On the Mac it lives in the install folder as on Windows.
