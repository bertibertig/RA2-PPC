# Theaters

A map's `[Map] Theater=` names one of three theaters; each brings its own
archives, palettes, tile-set INI and tile files. Port: `RA2/Theater.cpp`
(table), `RA2/Init.cpp` (`Init_Theater`), `RA2/IsometricTileType.cpp`
(tile sets).

## Theater table (game.exe `0x0079AB68`, 3 × 0x68 bytes, read from the exe)

| # | Name | UI name label | Root | Iso root | Suffix | MM suffix | Letter | Floats |
|---|---|---|---|---|---|---|---|---|
| 0 | TEMPERATE | `Name:Temperate` | TEMPERAT | ISOTEMP | TEM | MMT | T | 1.0, 1.6, 1.0, −1, 0 |
| 1 | SNOW | `Name:Snow` | SNOW | ISOSNOW | SNO | MMS | A | 0.8, 1.1, 0.75, −1, 0 |
| 2 | URBAN | `Name:Urban` | URBAN | ISOURB | URB | MMU | U | 1.0, 1.6, 1.0, 0, 0 |

The name lookup (`0x00482B10`, inferred name `Theater_From_Name`) compares
case-insensitively; an unknown name gives −1 (the port then uses
TEMPERATE). The floats' meaning is not traced (lighting factors in
YRpp's naming). YR's `gamemd.exe` adds DESERT, NEWURBAN and LUNAR.

## Init_Theater (game.exe `0x00519E70`)

1. `Scen.Theater` = the theater; progress 8.
2. `GENERIC.MIX` is (re)mounted and cached when the new theater is not
   SNOW and the previous one was SNOW or none (snow has its own generic
   art in `SNOW.MIX`).
3. Only when the theater changed (`LastTheater`, global): `<Root>.MIX` and
   `<Suffix>.MIX` (cached), progress 6; `<IsoRoot>.MIX` and `ISOGEN.MIX`,
   progress 12; the palettes: `<Root>.PAL` (6-bit components, ×4) into the
   theater palette and its copy, `UNIT<Suffix>.PAL` (×4) into the unit
   palette; the colour schemes' theater remaps (not ported); progress 0x19.

Then `DisplayClass::Read_INI` (`0x0049CFD0`) sets up the tiles: with the
same theater as before only the usage counts are reset (`0x0052B650`),
otherwise the tile list is rebuilt from `<Root>.INI` (`TEMPERAT.INI`,
`SNOW.INI`, `URBAN.INI`; `0x00529870`) with `ISO<Suffix>.PAL` as the tile
palette. `LastTheater` is set at the end of the map read.

## Theater INI (`<Root>.INI`, from the user's `local.mix`)

- `[General]`: tile-set numbers of the special sets (`ClearTile`,
  `WaterSet`, `RampBase`, cliffs, bridges, shores, …); `RA2/
  IsometricTileType.cpp` lists the keys the port reads. A missing key is
  −1. `[Map] Fill=Water` fills with `WaterSet`, else `ClearTile`.
- `[TileSetNNNN]` (4 digits from 0000, read until a section is missing):
  `SetName`, `FileName` (tile file base), `TilesInSet`, `MarbleMadness`,
  `NonMarbleMadness`, `AllowToPlace`, `AllowTiberium`, `AllowBurrowing`,
  `Morphable`, `ShadowCaster`, `RequiredForRMG`, `ToSnowTheater`,
  `ToTemperateTheater`; the tile animation keys (`Tile%02dAnim`, …) are
  not ported.
- A map's tile number counts the main tiles of all sets in order;
  `0x00529550` turns a map's number into the list index with the set
  starts (tile.md, map.md).

Measured on the user's files: `TEMPERAT.INI` 82 tile sets, 838 tiles,
226 variant files (`a`, `b`, … on the theater MIX files).
