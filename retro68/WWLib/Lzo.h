// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LZO1X decompression as game.exe 1.006 links it (the LZO library's
// lzo1x_decompress, used by LZOStraw/LZOPipe for the map packs
// IsoMapPack5 and PreviewPack; re/formats/map.md). Written from the
// format's description, not from the library's source.

#ifndef WWLIB_LZO_H
#define WWLIB_LZO_H

// game.exe 0x0053E970 (lzo1x_decompress): `source` (`length` bytes) into
// `dest`; `*destlength` gets the number of bytes written. Returns 0 when
// the stream ended at its end marker exactly at the input's end, else -1
// (also for a stream that reads or writes past the given sizes: the exe
// passes no output limit, the port checks `destmax`).
int LZO1X_Decompress(unsigned char const *source, unsigned length, unsigned char *dest, unsigned *destlength,
                     unsigned destmax);

// Port-only (Phase 7): LZO1X compression; returns the compressed size.
// `dest` needs length + length / 16 + 67 bytes.
unsigned LZO1X_Compress(unsigned char const *source, unsigned length, unsigned char *dest);

#endif
