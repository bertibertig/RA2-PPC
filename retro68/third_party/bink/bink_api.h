/* RA2 PPC: a Bink file (.BIK, versions 'f' to 'i') read through callbacks
 * and decoded with FFmpeg's Bink video decoder (bink.c) and the RDFT audio
 * decoder (binkaudio.c). The container is read field by field
 * (little-endian). LGPL 2.1 or later, as the decoders. */
#ifndef RA2_BINK_API_H
#define RA2_BINK_API_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct BinkReader {
    /* both return 0 on success */
    int (*read)(void *user, void *buffer, unsigned long count);
    int (*seek)(void *user, unsigned long offset); /* from the start of the .BIK */
    void *user;
} BinkReader;

typedef struct BinkFile BinkFile;

typedef struct BinkPicture {
    const uint8_t *plane[3]; /* Y, U (Cb), V (Cr); 4:2:0 */
    int pitch[3];
    int width, height;
} BinkPicture;

BinkFile *BinkFile_Open(const BinkReader *reader);
void BinkFile_Close(BinkFile *file);

unsigned BinkFile_Width(const BinkFile *file);
unsigned BinkFile_Height(const BinkFile *file);
unsigned BinkFile_Frames(const BinkFile *file);
unsigned BinkFile_FrameRate(const BinkFile *file);
unsigned BinkFile_FrameRateDiv(const BinkFile *file);
/* First audio track: rate in Hz and channels (0 when there is none). */
unsigned BinkFile_AudioRate(const BinkFile *file);
unsigned BinkFile_AudioChannels(const BinkFile *file);

/* Decodes frame `index` (0-based). Frames must follow each other; another
   index starts again from the key frame at or before it. Returns 0. */
int BinkFile_Decode(BinkFile *file, unsigned index);
/* The picture of the last decoded frame. */
void BinkFile_Picture(const BinkFile *file, BinkPicture *picture);
/* The audio of the last decoded frame: interleaved 16-bit samples, the
   count per channel in *samples (0 when the frame had none). */
const int16_t *BinkFile_Audio(const BinkFile *file, unsigned *samples);

#ifdef __cplusplus
}
#endif

#endif
