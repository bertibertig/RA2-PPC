/* RA2 PPC: FFmpeg support functions for the Bink video decoder (see
 * ffcompat.h): logging, memory, frames, the block/half-pel copies, and the
 * VLC table builder taken from libavcodec/bitstream.c (LGPL 2.1 or later).
 * Taken over from Mana PPC's Indeo 4 port and changed for Bink. */

#include <stdarg.h>
#include <stdio.h>

#include "ffcompat.h"

#define R2(n) n, n + 2 * 64, n + 1 * 64, n + 3 * 64
#define R4(n) R2(n), R2(n + 2 * 16), R2(n + 1 * 16), R2(n + 3 * 16)
#define R6(n) R4(n), R4(n + 2 * 4), R4(n + 1 * 4), R4(n + 3 * 4)
const uint8_t ff_reverse[256] = {R6(0), R6(2), R6(1), R6(3)};

/* libavcodec/mathtables.c */
const uint8_t ff_zigzag_direct[64] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63
};

void av_log(void *context, int level, const char *format, ...)
{
    va_list arguments;

    (void)context;
    if (level > AV_LOG_ERROR)
        return;
    va_start(arguments, format);
    fputs("bink: ", stderr);
    vfprintf(stderr, format, arguments);
    va_end(arguments);
}

void *av_malloc(size_t size)
{
    return malloc(size ? size : 1);
}

void *av_mallocz(size_t size)
{
    return calloc(1, size ? size : 1);
}

void *av_realloc_f(void *ptr, size_t count, size_t size)
{
    void *result = realloc(ptr, count * size);
    if (result == NULL)
        free(ptr);
    return result;
}

void av_free(void *ptr)
{
    free(ptr);
}

void av_freep(void *ptr)
{
    void **slot = (void **)ptr;
    free(*slot);
    *slot = NULL;
}

AVFrame *av_frame_alloc(void)
{
    return (AVFrame *)calloc(1, sizeof(AVFrame));
}

void av_frame_unref(AVFrame *frame)
{
    free(frame->buffer);
    memset(frame, 0, sizeof(*frame));
}

void av_frame_free(AVFrame **frame)
{
    if (*frame) {
        av_frame_unref(*frame);
        free(*frame);
        *frame = NULL;
    }
}

/* YUV 4:2:0 planes, sized for whole 16x16 macroblocks (the decoder writes
   complete 8x8 blocks); the buffer is kept while the size stays the same. */
int ff_get_buffer(AVCodecContext *avctx, AVFrame *frame, int flags)
{
    int lumaPitch = FFALIGN(avctx->width, 32);
    int chromaPitch = lumaPitch >> 1;
    int lumaRows = FFALIGN(avctx->height, 32), chromaRows = lumaRows >> 1;

    (void)flags;
    if (frame->buffer == NULL || frame->width != avctx->width || frame->height != avctx->height) {
        free(frame->buffer);
        frame->buffer = (uint8_t *)calloc(1, (size_t)(lumaPitch * lumaRows + 2 * chromaPitch * chromaRows + 64));
        if (frame->buffer == NULL)
            return AVERROR(ENOMEM);
    }
    frame->width = avctx->width;
    frame->height = avctx->height;
    frame->data[0] = frame->buffer;
    frame->data[1] = frame->data[0] + lumaPitch * lumaRows;
    frame->data[2] = frame->data[1] + chromaPitch * chromaRows;
    frame->linesize[0] = lumaPitch;
    frame->linesize[1] = frame->linesize[2] = chromaPitch;
    return 0;
}

int av_image_check_size(unsigned w, unsigned h, int log_offset, void *log_ctx)
{
    (void)log_offset;
    (void)log_ctx;
    if (w == 0 || h == 0 || w > 4096 || h > 4096)
        return AVERROR(EINVAL);
    return 0;
}

/* libavcodec/blockdsp.c and hpeldsp.c, C versions of the functions Bink
   calls. */
static void clear_block_c(int16_t *block)
{
    memset(block, 0, sizeof(int16_t) * 64);
}

static void fill_block16_c(uint8_t *block, uint8_t value, ptrdiff_t line_size, int h)
{
    int i;
    for (i = 0; i < h; i++) {
        memset(block, value, 16);
        block += line_size;
    }
}

static void fill_block8_c(uint8_t *block, uint8_t value, ptrdiff_t line_size, int h)
{
    int i;
    for (i = 0; i < h; i++) {
        memset(block, value, 8);
        block += line_size;
    }
}

static void put_pixels8_c(uint8_t *block, const uint8_t *pixels, ptrdiff_t line_size, int h)
{
    int i;
    for (i = 0; i < h; i++) {
        memcpy(block, pixels, 8);
        block += line_size;
        pixels += line_size;
    }
}

void ff_blockdsp_init(BlockDSPContext *c, AVCodecContext *avctx)
{
    (void)avctx;
    c->clear_block = clear_block_c;
    c->fill_block_tab[0] = fill_block16_c;
    c->fill_block_tab[1] = fill_block8_c;
}

void ff_hpeldsp_init(HpelDSPContext *c, int flags)
{
    (void)flags;
    memset(c, 0, sizeof(*c));
    c->put_pixels_tab[1][0] = put_pixels8_c;
}

/* ------------------------------------------------------------------ */
/* VLC tables: libavcodec/bitstream.c of FFmpeg 4.3.                   */

static uint32_t bitswap_32(uint32_t x)
{
    return (uint32_t)ff_reverse[x & 0xFF] << 24 | (uint32_t)ff_reverse[(x >> 8) & 0xFF] << 16 |
           (uint32_t)ff_reverse[(x >> 16) & 0xFF] << 8 | (uint32_t)ff_reverse[x >> 24];
}

#define GET_DATA(v, table, i, wrap, size)                   \
    {                                                       \
        const uint8_t *ptr = (const uint8_t *)table + i * wrap; \
        switch (size) {                                     \
        case 1:                                             \
            v = *(const uint8_t *)ptr;                      \
            break;                                          \
        case 2:                                             \
            v = *(const uint16_t *)ptr;                     \
            break;                                          \
        case 4:                                             \
            v = *(const uint32_t *)ptr;                     \
            break;                                          \
        }                                                   \
    }

static int alloc_table(VLC *vlc, int size, int use_static)
{
    int index = vlc->table_size;

    vlc->table_size += size;
    if (vlc->table_size > vlc->table_allocated) {
        if (use_static)
            abort();
        vlc->table_allocated += (1 << vlc->bits);
        vlc->table = av_realloc_f(vlc->table, vlc->table_allocated, sizeof(VLC_TYPE) * 2);
        if (!vlc->table) {
            vlc->table_allocated = 0;
            vlc->table_size = 0;
            return AVERROR(ENOMEM);
        }
        memset(vlc->table + vlc->table_allocated - (1 << vlc->bits), 0, sizeof(VLC_TYPE) * 2 << vlc->bits);
    }
    return index;
}

typedef struct VLCcode {
    uint8_t bits;
    uint16_t symbol;
    uint32_t code;
} VLCcode;

static int compare_vlcspec(const void *a, const void *b)
{
    const VLCcode *sa = a, *sb = b;
    return (sa->code >> 1) - (sb->code >> 1);
}

static int build_table(VLC *vlc, int table_nb_bits, int nb_codes, VLCcode *codes, int flags)
{
    int table_size, table_index, index, code_prefix, symbol, subtable_bits;
    int i, j, k, n, nb, inc;
    uint32_t code;
    VLC_TYPE (*table)[2];

    if (table_nb_bits > 30)
        return AVERROR(EINVAL);
    table_size = 1 << table_nb_bits;
    table_index = alloc_table(vlc, table_size, flags & INIT_VLC_USE_NEW_STATIC);
    if (table_index < 0)
        return table_index;
    table = &vlc->table[table_index];

    for (i = 0; i < nb_codes; i++) {
        n = codes[i].bits;
        code = codes[i].code;
        symbol = codes[i].symbol;
        if (n <= table_nb_bits) {
            j = code >> (32 - table_nb_bits);
            nb = 1 << (table_nb_bits - n);
            inc = 1;
            if (flags & INIT_VLC_LE) {
                j = bitswap_32(code);
                inc = 1 << n;
            }
            for (k = 0; k < nb; k++) {
                int bits = table[j][1];
                int oldsym = table[j][0];
                if ((bits || oldsym) && (bits != n || oldsym != symbol)) {
                    av_log(NULL, AV_LOG_ERROR, "incorrect codes\n");
                    return AVERROR_INVALIDDATA;
                }
                table[j][1] = n;
                table[j][0] = symbol;
                j += inc;
            }
        } else {
            n -= table_nb_bits;
            code_prefix = code >> (32 - table_nb_bits);
            subtable_bits = n;
            codes[i].bits = n;
            codes[i].code = code << table_nb_bits;
            for (k = i + 1; k < nb_codes; k++) {
                n = codes[k].bits - table_nb_bits;
                if (n <= 0)
                    break;
                code = codes[k].code;
                if (code >> (32 - table_nb_bits) != (uint32_t)code_prefix)
                    break;
                codes[k].bits = n;
                codes[k].code = code << table_nb_bits;
                subtable_bits = FFMAX(subtable_bits, n);
            }
            subtable_bits = FFMIN(subtable_bits, table_nb_bits);
            j = (flags & INIT_VLC_LE) ? bitswap_32(code_prefix) >> (32 - table_nb_bits) : code_prefix;
            table[j][1] = -subtable_bits;
            index = build_table(vlc, subtable_bits, k - i, codes + i, flags);
            if (index < 0)
                return index;
            table = &vlc->table[table_index];
            table[j][0] = index;
            if (table[j][0] != index) {
                avpriv_request_sample(NULL, "strange codes");
                return AVERROR_PATCHWELCOME;
            }
            i = k - 1;
        }
    }

    for (i = 0; i < table_size; i++) {
        if (table[i][1] == 0)
            table[i][0] = -1;
    }
    return table_index;
}

int ff_init_vlc_sparse(VLC *vlc_arg, int nb_bits, int nb_codes, const void *bits, int bits_wrap, int bits_size,
                       const void *codes, int codes_wrap, int codes_size, const void *symbols, int symbols_wrap,
                       int symbols_size, int flags)
{
    VLCcode *buf;
    int i, j, ret;
    VLCcode localbuf[1500];
    VLC localvlc, *vlc;

    vlc = vlc_arg;
    vlc->bits = nb_bits;
    if (flags & INIT_VLC_USE_NEW_STATIC) {
        av_assert0(nb_codes + 1 <= (int)FF_ARRAY_ELEMS(localbuf));
        localvlc = *vlc_arg;
        vlc = &localvlc;
        vlc->table_size = 0;
    } else {
        vlc->table = NULL;
        vlc->table_allocated = 0;
        vlc->table_size = 0;
    }
    if (nb_codes + 1 > (int)FF_ARRAY_ELEMS(localbuf)) {
        buf = av_malloc_array((nb_codes + 1), sizeof(VLCcode));
        if (!buf)
            return AVERROR(ENOMEM);
    } else
        buf = localbuf;

    j = 0;
#define COPY(condition)                                                         \
    for (i = 0; i < nb_codes; i++) {                                            \
        GET_DATA(buf[j].bits, bits, i, bits_wrap, bits_size);                   \
        if (!(condition))                                                       \
            continue;                                                           \
        if (buf[j].bits > 3 * nb_bits || buf[j].bits > 32) {                    \
            if (buf != localbuf)                                                \
                av_free(buf);                                                   \
            return AVERROR(EINVAL);                                             \
        }                                                                       \
        GET_DATA(buf[j].code, codes, i, codes_wrap, codes_size);                \
        if (buf[j].code >= (1LL << buf[j].bits)) {                              \
            if (buf != localbuf)                                                \
                av_free(buf);                                                   \
            return AVERROR(EINVAL);                                             \
        }                                                                       \
        if (flags & INIT_VLC_LE)                                                \
            buf[j].code = bitswap_32(buf[j].code);                              \
        else                                                                    \
            buf[j].code <<= 32 - buf[j].bits;                                   \
        if (symbols)                                                            \
            GET_DATA(buf[j].symbol, symbols, i, symbols_wrap, symbols_size)     \
        else                                                                    \
            buf[j].symbol = i;                                                  \
        j++;                                                                    \
    }
    COPY(buf[j].bits > nb_bits);
    qsort(buf, j, sizeof(VLCcode), compare_vlcspec);
    COPY(buf[j].bits && buf[j].bits <= nb_bits);
    nb_codes = j;

    ret = build_table(vlc, nb_bits, nb_codes, buf, flags);

    if (flags & INIT_VLC_USE_NEW_STATIC) {
        av_assert0(ret >= 0);
        *vlc_arg = *vlc;
    } else {
        if (buf != localbuf)
            av_free(buf);
        if (ret < 0) {
            av_freep(&vlc->table);
            return ret;
        }
    }
    return 0;
}

void ff_free_vlc(VLC *vlc)
{
    av_freep(&vlc->table);
}
