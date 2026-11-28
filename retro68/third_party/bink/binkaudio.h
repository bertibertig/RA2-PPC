/* RA2 PPC: Bink audio (RDFT variant), see binkaudio.c. LGPL 2.1 or later. */
#ifndef RA2_BINKAUDIO_H
#define RA2_BINKAUDIO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct BinkAudio BinkAudio;

BinkAudio *BinkAudio_Create(int sample_rate, int channels);
void BinkAudio_Destroy(BinkAudio *audio);
/* Forget the overlap of the previous block (after a seek). */
void BinkAudio_Reset(BinkAudio *audio);
/* Samples per channel one block yields. */
int BinkAudio_BlockSamples(const BinkAudio *audio);
/* Decodes one audio packet of a frame (with its leading size field) into
   interleaved 16-bit samples; returns the samples per channel written
   (at most max_samples), or -1 on a damaged packet. The packet needs 8
   readable bytes after its end. */
int BinkAudio_DecodePacket(BinkAudio *audio, const uint8_t *data, int size, int16_t *out, int max_samples);

#ifdef __cplusplus
}
#endif

#endif
