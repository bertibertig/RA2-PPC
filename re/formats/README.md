# Data formats

One file per format of the Red Alert 2 data, written from the public format
knowledge (EA's GPL-3 RA1 source, OpenRA, XCC/ModEnc facts) and checked
against the user's install. No game data here: only layouts, class names
and counts/sizes/header numbers measured on the user's files. Anything
marked "(reference)" or "(reference, unverified)" is not yet confirmed on
the files or in game.exe.

| File | Format | Main game.exe classes |
|---|---|---|
| [mix.md](mix.md) | MIX archives: header flags, RSA key block, Blowfish index, SHA-1, CRC IDs; contents of `ra2.mix`, `language.mix` | MixFileClass, PKStraw, BlowStraw, SHAStraw, CCFileClass |
| [shp.md](shp.md) | SHP(TS) shapes | SHPStruct, ConvertClass, RLEBlitter |
| [vxl.md](vxl.md) | VXL voxels, HVA motion, VPL | VoxelAnimClass, VoxClass |
| [tmp.md](tmp.md) | Isometric TMP tiles | IsometricTileTypeClass |
| [pal.md](pal.md) | Palettes | ConvertClass, LightConvertClass |
| [csf.md](csf.md) | CSF string tables | StringTable (inferred name, RA2/Stringtable.cpp) |
| [fnt.md](fnt.md) | GAME.FNT bitmap font ("fonT", "FoNt") | BitFont, BitText |
| [audio.md](audio.md) | audio.idx/audio.bag, AUD, IMA ADPCM WAV | AudioIDXData, AudioStream |
| [bink.md](bink.md) | Bink header facts | BinkMovieHandle |
| [theater.md](theater.md) | Theater table, Init_Theater, theater INI ([General], [TileSetNNNN]) | Init_Theater, IsometricTileTypeClass |
| [map.md](map.md) | Map INI with IsoMapPack5/OverlayPack/OverlayDataPack/PreviewPack, `.mmx`, `.mpr` | INIClass, Base64Straw, LZOStraw, LCWStraw |
| [ini.md](ini.md) | rules/art/sound/eva/theme INI, `ra2.ini` | INIClass, CCINIClass |
| [save.md](save.md) | Save games (OLE compound file) | CStreamClass, SwizzleManagerClass |

Tools (Python 3, stdlib only, run with `python3 -I`):

- `tools/ra2_mix.py` — list/extract/verify MIX archives, nested
  `outer.mix::inner.mix`, name IDs, candidate name harvesting.
  Extraction refuses output paths inside the repository.
- `tools/cfb_list.py` — storages and streams of a compound file.
- `tools/hfs_name.py` — HFS name mapping (31-character limit).

Name lists harvested from the game data and every extracted file stay
outside the repository (scratch directory).

## HFS names (31 characters)

Checked 2026-11-27 over the install tree (351 entries) and the 9664
distinct names resolved inside all MIX archives: no clash
(`hfs_name.py --check`); longer than 31 characters only the install
folder itself (`Command and Conquer Red Alert II`, 32) and the YR manual
PDF (34). No MIX entry name exceeds 27 characters; the files game.exe
writes (`RA2.INI`, `SCRN%04d.pcx`, `*.sav`, `SYNC%01d_%03d.TXT`,
`except.txt`, `mpstats.txt`, …) are short.
