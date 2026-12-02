# m6 — Video and audio, Phase 6 (2026-12-02)

The game now has its movies, EVA, battle sounds and in-game music, and
the PowerBook G3 keeps them in sync and within its frame budget. **Phase
6's exit criterion is met** (docs/plan.md).

- **m6.1 movies in the game:** the ART.INI movie list, the intro,
  briefing and action movies around Start_Scenario, win/lose/post-score
  movies, the final movie and the credits, trigger and team movies.
- **m6.2 EVA speech:** VoxClass with EVA.INI, Allied and Soviet voices,
  the queue rules and the speech AI, pausing during movies; every ported
  EVA call site speaks. On the host the output matches the decoded WAVs
  sample-exactly.
- **m6.3 sounds in the battle:** AudioController, positional sounds
  with the tactical view's volume and pan, unit voices, weapons, deaths,
  buildings, crates, chrono, ambient trigger sounds.
- **m6.4 music in the game:** THEME.INI side and mission checks, random
  in-game music, the sound controls dialog, the campaign score's theme
  and emblem sound, the mission number for unlocked themes.
- **m6.5 PowerBook:** the intro (3,580 frames in 238.7 s) and the
  ALL01 briefing (1,554 frames in 103.6 s) in sync with no drift; a busy
  skirmish battle with music, EVA and effects runs at 35.2 fps (28.4 ms
  per frame, audio 1.70 ms) after a table-driven IMA ADPCM decoder.

Open (docs/todo.md "Phase 6"): the radar's events and transmission
movies (wait for the mini map), more EVA/sound call sites, reference
comparisons by ear, and the frame-time tail when many sounds start at
once (Phase 8).

| Screenshot | What |
|---|---|
| powerbook-01-battle-with-sound.png | tests/autotest/phase6-battle.txt on the PowerBook G3, the battle with music, EVA and effects |
