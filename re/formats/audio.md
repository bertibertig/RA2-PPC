# Audio: audio.bag/audio.idx, AUD, theme WAVs

All integers little-endian. Three containers, two codecs (PCM and IMA
ADPCM; Westwood's own ADPCM type 1 is not used by any file checked).

## game.exe

- `AudioIDXData` (`Rawfile.cpp` area; `AudioIDXData::GetSampleInformation`
  `0x00401640`, `::ClearCurrentSample` `0x00401910`; names from YRpp) reads
  `audio.idx` and serves samples from `audio.bag`.
- `AudioController` (`0x00405C10`…), `AudioStream::PlayWAV` (`0x00407A90`)
  for streamed WAV (music, speech); `PAUThemeControl` vector for the
  `theme.ini` entries. Mixing goes to DirectSound (Platform: Sound Manager).

## audio.idx / audio.bag

`language.mix::audio.mix` (and YR `langmd.mix::audiomd.mix`). The `.idx`
is the directory, the `.bag` the concatenated raw sample data.

`audio.idx` header (12 bytes): `"GABA"`, `u32 version` (2), `u32 count`.
Entries, 36 bytes each (version 2):

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | name, NUL-terminated (no extension; `sound.ini`/`eva.ini` refer to it) |
| 16 | u32 | offset in `audio.bag` |
| 20 | u32 | size |
| 24 | u32 | sample rate |
| 28 | u32 | flags: 1 stereo, 2 PCM, 4 16-bit, 8 IMA ADPCM |
| 32 | u32 | ADPCM block size (512 mono, 1024 stereo; 0 for PCM) |

ADPCM data is MS-IMA blocks without a RIFF wrapper: per channel a 4-byte
block header (`s16` first sample, `u8` step index, `u8` 0), then 4-bit
nibbles, low nibble first (reference: same codec as the WAVs below, block
layout unverified on bag data).

Verified (German `audio.idx` 41 520 bytes, `audio.bag` 18 068 636 bytes):
version 2, 1153 entries of 36 bytes; flags 12 (ADPCM, mono) 1126 entries
with block 512, 13 (ADPCM stereo) 2 with block 1024, 6 (PCM 16-bit mono)
21, 7 (PCM 16-bit stereo) 4, both with block 0; every rate 22050 Hz; the
last entry ends exactly at the end of the bag; all names NUL-terminated.

## AUD (Westwood audio, `local.mix`, `sidenc0N.mix`)

Header (12 bytes):

| Offset | Size | Field |
|---|---|---|
| 0 | u16 | sample rate |
| 2 | u32 | compressed size (file size − 12) |
| 6 | u32 | uncompressed size |
| 10 | u8 | flags (1 stereo, 2 16-bit) |
| 11 | u8 | compression (1 Westwood ADPCM, 99 IMA ADPCM) |

Chunks: `u16 compressed size, u16 output size, u32 0x0000DEAF`, then data.
IMA ADPCM in AUD has no block headers; the predictor/step index carry over
across chunks (reference, unverified).

Verified: 5 AUD in `local.mix`: rate 22050, flags 2 (16-bit mono), type 99;
header size field = file size − 12 in all; chunk chain (with `0xDEAF`)
covers each file exactly (2…4611 chunks).

## Theme music and speech WAVs

`theme.mix` (16 tracks), `thememd.mix` (10, YR), and the 459 WAVs in
`language.mix::audio.mix` (speech/EVA). RIFF/WAVE, `fmt ` chunk of 20
bytes: format tag 0x11 (IMA ADPCM), 4 bits per sample, extra field
`u16 cbSize = 2, u16 samples per block = 1017`.

Verified: all 16 theme WAVs stereo, 22050 Hz, block align 1024; all 459
speech WAVs mono, 22050 Hz, block align 512; RIFF size + 8 = MIX entry size
in all. Multiplayer taunts: 80 WAV files in the `Taunts` folder (not in a
MIX; format not checked).
