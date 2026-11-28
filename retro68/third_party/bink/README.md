# Bink decoder (from FFmpeg 4.4)

The RAD Bink video and audio decoders the port's `BINKW32.DLL`
(`retro68/Platform/binkw32.cpp`) plays the game's `.BIK` movies with.
GNU Lesser General Public License 2.1 or later, as FFmpeg; the port as a
whole is GPL-3 (docs/licenses.md).

| File | Origin |
|---|---|
| `bink.c` | FFmpeg n4.4 `libavcodec/bink.c`, changed: frames without reference counting (marked "RA2 PPC") |
| `binkdsp.c`, `binkdsp.h`, `binkdata.h` | FFmpeg n4.4, unchanged |
| `binkaudio.c`, `binkaudio.h` | rewritten from FFmpeg n4.4 `libavcodec/binkaudio.c`: RDFT variant only, 16-bit output, own FFT in place of `rdft.c`/`fft_template.c` |
| `bink_api.c`, `bink_api.h` | the port's container reader (layout from FFmpeg's `libavformat/bink.c`) and decoder front end |
| `compat/` | the parts of libavcodec/libavutil the decoder uses (bit reader, VLC builder from `bitstream.c`, block/half-pel copies), taken over from Mana PPC's Indeo 4 port |

Source: https://github.com/FFmpeg/FFmpeg tag `n4.4` (downloaded
2026-11-28). Supported: Bink versions 'f' to 'i' (Red Alert 2 uses 'i'),
YUV 4:2:0 with or without alpha, RDFT audio. Test: `tests/bink/run.sh`
compares every picture with FFmpeg's decode of the user's movies.

The files build without warnings flags (`-w`, as FFmpeg's own code would
need its configure); keep them close to upstream so fixes can be taken
over.
