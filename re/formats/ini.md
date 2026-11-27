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

## Semantics (verified in game.exe: INIClass 0x0050B860-0x00510A60, WWLib/Ini.cpp)

- Section and key IDs are `CRCEngine` (0x00493FC0) values of the names as
  written: lookups are **case-sensitive** (`[MultiPlayer]` and
  `[Multiplayer]` are two sections). Every section and every entry is
  indexed, duplicates included; which duplicate a lookup finds is decided
  by MSVC's `qsort` (0x00781D46, not stable) plus a binary search over the
  ID table, so the port reproduces that qsort (WWLib/Wwqsort.cpp).
- Loading: lines up to 0x1FF characters (longer lines are cut, the rest up
  to `\n` is discarded, `\r` is skipped). A header is a line whose first
  non-blank is `[` and that contains `]`. Lines before the first header
  are comments. A section without a valid entry is dropped (unless
  comments are kept): rules.ini has 1,191 headers but `Section_Count` is
  1,165. In a normal load the last line is ignored when it has no newline.
- Entry lines: cut at `;` (then trimmed), skipped when empty, starting with
  `;` or `=`, without `=`, or with an empty key or value after trimming.
- Loading into an INIClass that already has sections merges: every entry
  goes through `Put_String`, comments are dropped, the last line is used
  even without a newline.
- `Put_String` deletes an existing key and adds the new value at the end
  of its section (with the old comments); an empty value deletes the key.
- `Get_Int`: `$hex`, `hexh` or decimal (`atoi`); `Get_Bool`: first
  character `0`/`F`/`N` false, `1`/`T`/`Y` true (case-insensitive), else the
  default; `Get_Double`: `%f` into a float (single precision), times 0.01
  when the value contains `%`.
- Values: leading/trailing blanks trimmed; inline `;` starts a comment.
- Lists (`[InfantryTypes]`, `[BuildingTypes]`, …) are `n=Name` with
  arbitrary keys; their order of appearance defines the type indices — this
  feeds the simulation and must be reproduced exactly.
- Maps (map.md) override `rules.ini` sections. `CCINIClass::Load(file,
  withdigest, keep)` 0x004696B0 optionally checks a `[Digest]` UU block
  (SHA-1 of the file saved without it) and returns 2 when it is missing
  or wrong; WinMain and Init_Rules call it with withdigest = false.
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
(both spellings present; lookups are case-sensitive, so these are two
sections), `[Network]`, `[LAN]`, `[Skirmish]`, `[SerialDefaults]`,
`[WonlinePref]`. On the Mac it lives in the install folder as on Windows.
