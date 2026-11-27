# Bink video (header facts)

Videos are Bink (`BINKW32.DLL` 2000 in the install folder) inside
`movies01.mix`, `movies02.mix` (YR: `movmd03.mix`) and two in
`language.mix`. game.exe plays them through `BinkMovieHandle` (vtable
`0x007A6684`, base `MovieHandle`; `MSBinkAnim` for menu animations;
`VQMovieHandle` also exists, no VQA files checked). The port uses the
FFmpeg-derived Bink decoder from Siedler 4 PPC (docs/licenses.md).

## Header (little-endian)

| Offset | Size | Field |
|---|---|---|
| 0 | 3 | `"BIK"` |
| 3 | 1 | revision (`'i'`) |
| 4 | u32 | file size − 8 |
| 8 | u32 | frame count |
| 12 | u32 | largest frame size |
| 16 | u32 | frame count (again) |
| 20 | u32 | width |
| 24 | u32 | height |
| 28 | u32 | fps dividend |
| 32 | u32 | fps divider |
| 36 | u32 | video flags |
| 40 | u32 | audio track count `a` |
| 44 | 4 × a | per track: max decoded size (reference) |
| 44 + 4a | 4 × a | per track: `u16 sample rate`, `u16 flags` (0x2000 stereo, 0x4000 16-bit, 0x1000 DCT codec; reference FFmpeg) |
| 44 + 8a | 4 × a | per track: track id |
| … | 4 × (frames + 1) | frame offset table (bit 0 = key frame) (reference) |

## Verified on the user's files

85 Bink files (movies01.mix: 43, movies02.mix: 40 — one per archive with
an unresolved name —, language.mix: 2): revision `i` in all; file size field + 8
= MIX entry size in all; 15 fps (15/1) in all; 140×110: 47 files (small
videos; purpose not checked), 640×480: 36, 472×450: 1, 632×570: 1; frame
counts 80…3580. Audio: 47 files one track 22050 Hz flags `0xC000` (mono,
16-bit, RDFT), 36 files one track 44100 Hz flags `0xE000` (stereo, 16-bit,
RDFT), 2 files without audio. The `0x8000` audio flag bit is not explained
by the reference.
