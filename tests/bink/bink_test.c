/* RA2 PPC: host test of the Bink decoder (retro68/third_party/bink).
 * Decodes every frame of a .BIK and writes the pictures as raw YUV 4:2:0
 * (width x height, no padding) and the first audio track as 16-bit
 * little-endian PCM, for run.sh to compare with FFmpeg's decode.
 *
 *   bink_test FILE.BIK OUT.yuv OUT.pcm [loop-from]
 *
 * With loop-from, the frames from that index are decoded a second time
 * after the last one (a seek, as the menu's looping movie does). */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "bink_api.h"

static int Read(void *user, void *buffer, unsigned long count)
{
    return fread(buffer, 1, count, (FILE *)user) == count ? 0 : -1;
}

static int Seek(void *user, unsigned long offset)
{
    return fseek((FILE *)user, (long)offset, SEEK_SET);
}

static void Put(FILE *out, const BinkPicture *p)
{
    int i, y;
    for (i = 0; i < 3; i++) {
        int w = i ? (p->width + 1) / 2 : p->width, h = i ? (p->height + 1) / 2 : p->height;
        for (y = 0; y < h; y++)
            fwrite(p->plane[i] + y * p->pitch[i], 1, (size_t)w, out);
    }
}

int main(int argc, char **argv)
{
    FILE *in, *yuv, *pcm;
    BinkReader reader;
    BinkFile *bink;
    unsigned i, frames, loopFrom;
    clock_t start;

    if (argc < 4)
        return 2;
    in = fopen(argv[1], "rb");
    yuv = fopen(argv[2], "wb");
    pcm = fopen(argv[3], "wb");
    if (!in || !yuv || !pcm)
        return 1;
    reader.read = Read;
    reader.seek = Seek;
    reader.user = in;
    bink = BinkFile_Open(&reader);
    if (!bink) {
        fprintf(stderr, "open failed\n");
        return 1;
    }
    frames = BinkFile_Frames(bink);
    loopFrom = argc > 4 ? (unsigned)atoi(argv[4]) : frames;
    printf("%ux%u frames=%u fps=%u/%u audio=%u Hz x%u\n", BinkFile_Width(bink), BinkFile_Height(bink), frames,
           BinkFile_FrameRate(bink), BinkFile_FrameRateDiv(bink), BinkFile_AudioRate(bink),
           BinkFile_AudioChannels(bink));
    start = clock();
    for (i = 0; i < frames + (frames - loopFrom); i++) {
        unsigned index = i < frames ? i : loopFrom + (i - frames);
        BinkPicture picture;
        const short *samples;
        unsigned count, s;
        if (BinkFile_Decode(bink, index)) {
            fprintf(stderr, "decode %u failed\n", index);
            return 1;
        }
        BinkFile_Picture(bink, &picture);
        Put(yuv, &picture);
        samples = BinkFile_Audio(bink, &count);
        for (s = 0; s < count * BinkFile_AudioChannels(bink); s++) {
            unsigned char b[2] = {(unsigned char)samples[s], (unsigned char)((unsigned short)samples[s] >> 8)};
            fwrite(b, 1, 2, pcm);
        }
    }
    printf("decoded in %.2f s\n", (double)(clock() - start) / CLOCKS_PER_SEC);
    BinkFile_Close(bink);
    fclose(in);
    fclose(yuv);
    fclose(pcm);
    return 0;
}
