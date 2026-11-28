/*
 * RA2 PPC: Bink file reader and decoder front end (bink_api.h).
 *
 * The container layout follows FFmpeg 4.4 libavformat/bink.c (Copyright (c)
 * 2008-2010 Peter Ross, Daniel Verkamp), re-implemented here: a 44-byte
 * header, per audio track the largest decoded size, rate/flags and an ID,
 * then the frame index (offset | key frame bit). Each frame holds, per
 * audio track, a 32-bit size and the packet, then the video packet.
 *
 * This file is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or (at
 * your option) any later version. It is distributed WITHOUT ANY WARRANTY;
 * see the GNU Lesser General Public License for more details.
 */

#include <stdlib.h>
#include <string.h>

#include "bink_api.h"
#include "binkaudio.h"
#include "compat/ffcompat.h"

#define BINK_AUD_STEREO 0x2000
#define BINK_AUD_USEDCT 0x1000
#define PACKET_PADDING 16

extern AVCodec ff_bink_decoder;

struct BinkFile {
    BinkReader reader;
    unsigned version;
    unsigned fileSize;
    unsigned frames, largest, width, height, rate, rateDiv, videoFlags, tracks;
    unsigned audioRate, audioFlags, audioChannels;
    uint32_t *index; /* frames + 1 offsets, bit 0 = key frame */
    uint8_t *packet;
    unsigned packetSize;

    AVCodecContext codec;
    uint8_t extradata[4 + PACKET_PADDING];
    AVFrame frame[2];
    AVFrame *shown;
    int next; /* the frame index that follows the decoded one */

    BinkAudio *audio;
    int16_t *samples;
    unsigned maxSamples, sampleCount;
};

static uint32_t Le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static unsigned Le16(const uint8_t *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

void BinkFile_Close(BinkFile *file)
{
    if (file == NULL)
        return;
    if (file->codec.priv_data) {
        ff_bink_decoder.close(&file->codec);
        free(file->codec.priv_data);
    }
    free(file->frame[0].buffer);
    free(file->frame[1].buffer);
    BinkAudio_Destroy(file->audio);
    free(file->samples);
    free(file->packet);
    free(file->index);
    free(file);
}

BinkFile *BinkFile_Open(const BinkReader *reader)
{
    uint8_t header[44], word[4];
    BinkFile *file;
    unsigned i;

    file = (BinkFile *)calloc(1, sizeof(*file));
    if (file == NULL)
        return NULL;
    file->reader = *reader;
    if (reader->seek(reader->user, 0) || reader->read(reader->user, header, sizeof(header)))
        goto fail;
    if (header[0] != 'B' || header[1] != 'I' || header[2] != 'K' || header[3] < 'f' || header[3] > 'i')
        goto fail; /* 'b' decodes in place and is not supported by this wrapper */
    file->version = header[3];
    file->fileSize = Le32(header + 4) + 8;
    file->frames = Le32(header + 8);
    file->largest = Le32(header + 12);
    file->width = Le32(header + 20);
    file->height = Le32(header + 24);
    file->rate = Le32(header + 28);
    file->rateDiv = Le32(header + 32);
    file->videoFlags = Le32(header + 36);
    file->tracks = Le32(header + 40);
    if (file->frames == 0 || file->frames > 1000000 || file->width == 0 || file->width > 4096 ||
        file->height == 0 || file->height > 4096 || file->rate == 0 || file->rateDiv == 0 || file->tracks > 256)
        goto fail;

    if (file->tracks) {
        for (i = 0; i < file->tracks; i++) /* largest decoded audio size */
            if (reader->read(reader->user, word, 4))
                goto fail;
        for (i = 0; i < file->tracks; i++) {
            if (reader->read(reader->user, word, 4))
                goto fail;
            if (i == 0) {
                file->audioRate = Le16(word);
                file->audioFlags = Le16(word + 2);
            }
        }
        for (i = 0; i < file->tracks; i++) /* track IDs */
            if (reader->read(reader->user, word, 4))
                goto fail;
    }

    file->index = (uint32_t *)malloc((file->frames + 1) * sizeof(uint32_t));
    if (file->index == NULL)
        goto fail;
    for (i = 0; i < file->frames; i++) {
        if (reader->read(reader->user, word, 4))
            goto fail;
        file->index[i] = Le32(word);
    }
    file->index[file->frames] = file->fileSize;
    for (i = 0; i < file->frames; i++)
        if ((file->index[i + 1] & ~1u) <= (file->index[i] & ~1u) || (file->index[i + 1] & ~1u) > file->fileSize)
            goto fail;

    file->packetSize = file->largest + PACKET_PADDING;
    for (i = 0; i < file->frames; i++) {
        unsigned size = (file->index[i + 1] & ~1u) - (file->index[i] & ~1u);
        if (size + PACKET_PADDING > file->packetSize)
            file->packetSize = size + PACKET_PADDING;
    }
    file->packet = (uint8_t *)malloc(file->packetSize);
    if (file->packet == NULL)
        goto fail;

    /* video decoder */
    file->codec.width = (int)file->width;
    file->codec.height = (int)file->height;
    file->codec.codec_id = AV_CODEC_ID_BINKVIDEO;
    file->codec.codec_tag = ((unsigned)'B') | ((unsigned)'I' << 8) | ((unsigned)'K' << 16) | (file->version << 24);
    file->extradata[0] = (uint8_t)file->videoFlags;
    file->extradata[1] = (uint8_t)(file->videoFlags >> 8);
    file->extradata[2] = (uint8_t)(file->videoFlags >> 16);
    file->extradata[3] = (uint8_t)(file->videoFlags >> 24);
    file->codec.extradata = file->extradata;
    file->codec.extradata_size = 4;
    file->codec.priv_data = calloc(1, (size_t)ff_bink_decoder.priv_data_size);
    if (file->codec.priv_data == NULL || ff_bink_decoder.init(&file->codec) < 0)
        goto fail;

    /* audio: the first track, RDFT only (the DCT variant plays silently) */
    if (file->tracks && file->audioRate && !(file->audioFlags & BINK_AUD_USEDCT)) {
        file->audioChannels = (file->audioFlags & BINK_AUD_STEREO) ? 2 : 1;
        file->audio = BinkAudio_Create((int)file->audioRate, (int)file->audioChannels);
        if (file->audio == NULL)
            file->audioChannels = 0;
    }
    file->next = 0;
    return file;

fail:
    BinkFile_Close(file);
    return NULL;
}

unsigned BinkFile_Width(const BinkFile *file) { return file->width; }
unsigned BinkFile_Height(const BinkFile *file) { return file->height; }
unsigned BinkFile_Frames(const BinkFile *file) { return file->frames; }
unsigned BinkFile_FrameRate(const BinkFile *file) { return file->rate; }
unsigned BinkFile_FrameRateDiv(const BinkFile *file) { return file->rateDiv; }
unsigned BinkFile_AudioRate(const BinkFile *file) { return file->audio ? file->audioRate : 0; }
unsigned BinkFile_AudioChannels(const BinkFile *file) { return file->audio ? file->audioChannels : 0; }

static int DecodeOne(BinkFile *file, unsigned index, int wantAudio)
{
    unsigned start = file->index[index] & ~1u, size = (file->index[index + 1] & ~1u) - start;
    uint8_t *p = file->packet, *end;
    unsigned t;
    AVPacket packet;
    AVFrame *target;
    int got = 0;

    if (file->reader.seek(file->reader.user, start) || file->reader.read(file->reader.user, p, size))
        return -1;
    memset(p + size, 0, PACKET_PADDING);
    end = p + size;
    file->sampleCount = 0;
    for (t = 0; t < file->tracks; t++) {
        unsigned audioSize;
        if (end - p < 4)
            return -1;
        audioSize = Le32(p);
        p += 4;
        if (audioSize > (unsigned)(end - p))
            return -1;
        if (t == 0 && file->audio && wantAudio && audioSize >= 4) {
            unsigned needed = Le32(p) / 2 + (unsigned)BinkAudio_BlockSamples(file->audio) * file->audioChannels;
            if (needed > file->maxSamples) {
                int16_t *grown = (int16_t *)realloc(file->samples, needed * sizeof(int16_t));
                if (grown == NULL)
                    return -1;
                file->samples = grown;
                file->maxSamples = needed;
            }
            /* the decoder reads up to 8 bytes past the packet: the next
               bytes of the frame or the padding */
            {
                int n = BinkAudio_DecodePacket(file->audio, p, (int)audioSize, file->samples,
                                               (int)(file->maxSamples / file->audioChannels));
                file->sampleCount = n > 0 ? (unsigned)n : 0;
            }
        }
        p += audioSize;
    }

    packet.data = p;
    packet.size = (int)(end - p);
    target = (file->shown == &file->frame[0]) ? &file->frame[1] : &file->frame[0];
    if (packet.size > 0 && ff_bink_decoder.decode(&file->codec, target, &got, &packet) >= 0 && got)
        file->shown = target;
    return 0;
}

int BinkFile_Decode(BinkFile *file, unsigned index)
{
    if (index >= file->frames)
        return -1;
    if ((int)index != file->next) {
        /* start again from the key frame at or before index */
        unsigned key = index;
        while (key > 0 && !(file->index[key] & 1))
            key--;
        if (ff_bink_decoder.flush)
            ff_bink_decoder.flush(&file->codec);
        file->shown = NULL;
        if (file->audio)
            BinkAudio_Reset(file->audio);
        while (key < index) {
            if (DecodeOne(file, key, 0))
                return -1;
            key++;
        }
    }
    if (DecodeOne(file, index, 1))
        return -1;
    file->next = (int)index + 1;
    return 0;
}

void BinkFile_Picture(const BinkFile *file, BinkPicture *picture)
{
    const AVFrame *frame = file->shown;
    int i;
    memset(picture, 0, sizeof(*picture));
    picture->width = (int)file->width;
    picture->height = (int)file->height;
    if (frame == NULL)
        return;
    for (i = 0; i < 3; i++) {
        picture->plane[i] = frame->data[i];
        picture->pitch[i] = frame->linesize[i];
    }
}

const int16_t *BinkFile_Audio(const BinkFile *file, unsigned *samples)
{
    *samples = file->sampleCount;
    return file->samples;
}
