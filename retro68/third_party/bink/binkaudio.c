/*
 * Bink Audio decoder (RDFT variant)
 * Copyright (c) 2007-2011 Peter Ross (pross@xvid.org)
 * Copyright (c) 2009 Daniel Verkamp (daniel@drv.nu)
 *
 * This file is part of FFmpeg.
 *
 * FFmpeg is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * FFmpeg is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with FFmpeg; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 *
 * RA2 PPC (2026-11-28): rewritten from FFmpeg 4.4 libavcodec/binkaudio.c
 * for the port: only the RDFT variant (the one Red Alert 2's movies use;
 * the DCT variant and version 'b' are left out), a plain interface
 * (binkaudio.h) instead of AVCodec, 16-bit output, and its own real
 * inverse transform in place of FFmpeg's rdft.c/fft_template.c (the same
 * transform: the RDFT "DFT_C2R" unpacking followed by a forward complex FFT
 * of half the length). The band and coefficient parsing follows FFmpeg.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "binkaudio.h"
#include "compat/ffcompat.h"

#define MAX_CHANNELS 2
#define MAX_FRAME_LEN 4096 /* 1 << 12: 44.1 kHz stereo */

/* libavcodec/wma_freqs.c */
static const uint16_t wma_critical_freqs[25] = {
    100,   200,  300,  400,  510,  630,   770,   920,
    1080, 1270, 1480, 1720, 2000, 2320,  2700,  3150,
    3700, 4400, 5300, 6400, 7700, 9500, 12000, 15500,
    24500,
};

static const uint8_t rle_length_tab[16] = {
    2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 32, 64
};

struct BinkAudio {
    int channels;      /* of the stream; the RDFT variant decodes them interleaved */
    int frame_len;     /* transform size (samples) */
    int frame_bits;
    int overlap_len;
    int block_size;    /* new interleaved samples per block */
    int num_bands;
    int first;
    float root;
    unsigned bands[26];
    float quant_table[96];
    float previous[MAX_FRAME_LEN / 16];
    float coeffs[MAX_FRAME_LEN];
    float tcos[MAX_FRAME_LEN / 4], tsin[MAX_FRAME_LEN / 4];
    float fcos[MAX_FRAME_LEN / 4], fsin[MAX_FRAME_LEN / 4]; /* FFT twiddles, size frame_len / 2 */
    uint16_t bitrev[MAX_FRAME_LEN / 2];
};

BinkAudio *BinkAudio_Create(int sample_rate, int channels)
{
    BinkAudio *s;
    int frame_len_bits, i, n, half, bits;
    int sample_rate_half;

    if (channels < 1 || channels > MAX_CHANNELS || sample_rate <= 0)
        return NULL;
    s = (BinkAudio *)calloc(1, sizeof(*s));
    if (s == NULL)
        return NULL;

    if (sample_rate < 22050)
        frame_len_bits = 9;
    else if (sample_rate < 44100)
        frame_len_bits = 10;
    else
        frame_len_bits = 11;
    /* RDFT: the channels are interleaved into one transform */
    sample_rate *= channels;
    frame_len_bits += av_log2((unsigned)channels);

    s->channels = channels;
    s->frame_bits = frame_len_bits;
    s->frame_len = 1 << frame_len_bits;
    s->overlap_len = s->frame_len / 16;
    s->block_size = s->frame_len - s->overlap_len;
    sample_rate_half = (sample_rate + 1) / 2;
    s->root = (float)(2.0 / (sqrt((double)s->frame_len) * 32768.0));
    for (i = 0; i < 96; i++) {
        /* constant is result of 0.066399999/log10(M_E) */
        s->quant_table[i] = expf(i * 0.15289164787221953823f) * s->root;
    }

    for (s->num_bands = 1; s->num_bands < 25; s->num_bands++)
        if (sample_rate_half <= wma_critical_freqs[s->num_bands - 1])
            break;
    s->bands[0] = 2;
    for (i = 1; i < s->num_bands; i++)
        s->bands[i] = (wma_critical_freqs[i - 1] * s->frame_len / sample_rate_half) & ~1;
    s->bands[s->num_bands] = s->frame_len;
    s->first = 1;

    n = s->frame_len;
    for (i = 0; i < n / 4; i++) {
        s->tcos[i] = (float)cos(2.0 * M_PI * i / n);
        s->tsin[i] = (float)sin(2.0 * M_PI * i / n);
    }
    half = n / 2;
    for (i = 0; i < half / 2; i++) {
        s->fcos[i] = (float)cos(2.0 * M_PI * i / half);
        s->fsin[i] = (float)sin(2.0 * M_PI * i / half);
    }
    bits = frame_len_bits - 1;
    for (i = 0; i < half; i++) {
        int j, r = 0;
        for (j = 0; j < bits; j++)
            if (i & (1 << j))
                r |= 1 << (bits - 1 - j);
        s->bitrev[i] = (uint16_t)r;
    }
    return s;
}

void BinkAudio_Destroy(BinkAudio *s)
{
    free(s);
}

void BinkAudio_Reset(BinkAudio *s)
{
    s->first = 1;
}

int BinkAudio_BlockSamples(const BinkAudio *s)
{
    return s->block_size / s->channels;
}

/* Forward complex FFT, in place, n = frame_len / 2 points as (re, im)
   pairs: X[k] = sum x[j] e^(-2 pi i j k / n). Radix 2, decimation in time. */
static void fft_forward(BinkAudio *s, float *z)
{
    int n = s->frame_len / 2;
    int i, size;

    for (i = 0; i < n; i++) {
        int j = s->bitrev[i];
        if (j > i) {
            float t;
            t = z[2 * i]; z[2 * i] = z[2 * j]; z[2 * j] = t;
            t = z[2 * i + 1]; z[2 * i + 1] = z[2 * j + 1]; z[2 * j + 1] = t;
        }
    }
    for (size = 2; size <= n; size <<= 1) {
        int halfsize = size >> 1, step = n / size, start;
        for (start = 0; start < n; start += size) {
            int k, t = 0;
            for (k = 0; k < halfsize; k++, t += step) {
                float *a = z + 2 * (start + k), *b = z + 2 * (start + k + halfsize);
                float wr = s->fcos[t], wi = -s->fsin[t];
                float br = b[0] * wr - b[1] * wi;
                float bi = b[0] * wi + b[1] * wr;
                b[0] = a[0] - br;
                b[1] = a[1] - bi;
                a[0] += br;
                a[1] += bi;
            }
        }
    }
}

/* FFmpeg's ff_rdft with DFT_C2R: unpack the half spectrum, then the FFT. */
static void rdft_c2r(BinkAudio *s, float *data)
{
    const int n = s->frame_len;
    const float k1 = 0.5f, k2 = -0.5f;
    float ev_re, ev_im, od_re, od_im, sum_re, sum_im;
    int i, i1, i2;

    ev_re = data[0];
    data[0] = ev_re + data[1];
    data[1] = ev_re - data[1];
    for (i = 1; i < (n >> 2); i++) {
        i1 = 2 * i;
        i2 = n - i1;
        ev_re = k1 * (data[i1] + data[i2]);
        od_im = k2 * (data[i2] - data[i1]);
        ev_im = k1 * (data[i1 + 1] - data[i2 + 1]);
        od_re = k2 * (data[i1 + 1] + data[i2 + 1]);
        sum_re = od_re * s->tcos[i] + od_im * s->tsin[i];
        sum_im = od_im * s->tcos[i] - od_re * s->tsin[i];
        data[i1] = ev_re + sum_re;
        data[i1 + 1] = ev_im + sum_im;
        data[i2] = ev_re - sum_re;
        data[i2 + 1] = sum_im - ev_im;
    }
    data[0] *= k1;
    data[1] *= k1;
    fft_forward(s, data);
}

static float get_float(GetBitContext *gb)
{
    int power = get_bits(gb, 5);
    float f = ldexpf((float)get_bits(gb, 23), power - 23);
    if (get_bits1(gb))
        f = -f;
    return f;
}

static int16_t to_s16(float v)
{
    int x = (int)lrintf(v * 32768.0f);
    return (int16_t)(x > 32767 ? 32767 : x < -32768 ? -32768 : x);
}

/* One block: frame_len coefficients → block_size new interleaved samples. */
static int decode_block(BinkAudio *s, GetBitContext *gb, int16_t *out)
{
    float *coeffs = s->coeffs;
    float q, quant[25];
    int i, j, k, width, coeff;
    int count = s->overlap_len;

    if (get_bits_left(gb) < 58)
        return -1;
    coeffs[0] = get_float(gb) * s->root;
    coeffs[1] = get_float(gb) * s->root;
    if (get_bits_left(gb) < s->num_bands * 8)
        return -1;
    for (i = 0; i < s->num_bands; i++) {
        int value = get_bits(gb, 8);
        quant[i] = s->quant_table[FFMIN(value, 95)];
    }

    k = 0;
    q = quant[0];
    i = 2;
    while (i < s->frame_len) {
        if (get_bits1(gb))
            j = i + rle_length_tab[get_bits(gb, 4)] * 8;
        else
            j = i + 8;
        j = FFMIN(j, s->frame_len);

        width = get_bits(gb, 4);
        if (width == 0) {
            memset(coeffs + i, 0, (size_t)(j - i) * sizeof(*coeffs));
            i = j;
            while (s->bands[k] < (unsigned)i)
                q = quant[k++];
        } else {
            while (i < j) {
                if (s->bands[k] == (unsigned)i)
                    q = quant[k++];
                coeff = get_bits(gb, width);
                if (coeff) {
                    if (get_bits1(gb))
                        coeffs[i] = -q * coeff;
                    else
                        coeffs[i] = q * coeff;
                } else {
                    coeffs[i] = 0.0f;
                }
                i++;
            }
        }
    }
    if (get_bits_left(gb) < 0)
        return -1;

    rdft_c2r(s, coeffs);

    /* the RDFT variant decodes one interleaved channel (s->channels in
       FFmpeg is 1 here), so the cross-fade weight runs over the samples */
    if (!s->first) {
        for (i = 0; i < s->overlap_len; i++)
            coeffs[i] = (s->previous[i] * (count - i) + coeffs[i] * i) / count;
    }
    memcpy(s->previous, &coeffs[s->frame_len - s->overlap_len], (size_t)s->overlap_len * sizeof(float));
    s->first = 0;

    for (i = 0; i < s->block_size; i++)
        out[i] = to_s16(coeffs[i]);
    return 0;
}

int BinkAudio_DecodePacket(BinkAudio *s, const uint8_t *data, int size, int16_t *out, int max_samples)
{
    GetBitContext gb;
    int produced = 0;

    if (size < 4)
        return 0;
    if (init_get_bits8(&gb, data, size) < 0)
        return -1;
    skip_bits_long(&gb, 32); /* reported size */
    while (get_bits_left(&gb) > 0) {
        int n;
        if ((produced + s->block_size) > max_samples * s->channels)
            break;
        if (decode_block(s, &gb, out + produced) < 0)
            break;
        produced += s->block_size;
        n = (-get_bits_count(&gb)) & 31;
        if (n)
            skip_bits(&gb, n);
    }
    return produced / s->channels;
}
