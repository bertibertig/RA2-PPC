/* RA2 PPC: the parts of FFmpeg's libavcodec/libavutil that the Bink video
 * decoder (bink.c, binkdsp.c of FFmpeg 4.4) uses, so it builds without
 * FFmpeg. Taken over from Mana PPC's Indeo 4 port (FFmpeg 4.3) and changed
 * for Bink: YUV 4:2:0 frames, codec tag and extradata, the block and
 * half-pel DSP functions Bink calls. The bit reader is the little-endian
 * reader the decoder selects (BITSTREAM_READER_LE); the VLC builder is
 * FFmpeg's (ffcompat.c). LGPL 2.1 or later, as the decoder. */
#ifndef RA2_BINK_FFCOMPAT_H
#define RA2_BINK_FFCOMPAT_H

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define av_cold
#define av_always_inline inline __attribute__((always_inline))
#define av_unused __attribute__((unused))
#define av_noinline __attribute__((noinline))
#define DECLARE_ALIGNED(n, t, v) t __attribute__((aligned(n))) v
#define LOCAL_ALIGNED_16(t, v, ...) t __attribute__((aligned(16))) v __VA_ARGS__
#define LOCAL_ALIGNED_32(t, v, ...) t __attribute__((aligned(16))) v __VA_ARGS__
#define av_restrict __restrict
#define emms_c() ((void)0)
#define CONFIG_SMALL 0
#define NULL_IF_CONFIG_SMALL(x) x
#define FF_ARRAY_ELEMS(a) (sizeof(a) / sizeof((a)[0]))
#define FFMAX(a, b) ((a) > (b) ? (a) : (b))
#define FFMIN(a, b) ((a) > (b) ? (b) : (a))
#define FFALIGN(x, a) (((x) + (a) - 1) & ~((a) - 1))
#define FFSWAP(type, a, b) do { type SWAP_tmp = b; b = a; a = SWAP_tmp; } while (0)
#define FFABS(a) ((a) >= 0 ? (a) : (-(a)))
#define FFSIGN(a) ((a) > 0 ? 1 : -1)

#define AVERROR(e) (-(e))
#define AVERROR_INVALIDDATA (-0x41444E49)
#define AVERROR_PATCHWELCOME (-0x45574950)

#define AV_LOG_ERROR 16
#define AV_LOG_WARNING 24
#define AV_LOG_INFO 32
#define AV_LOG_DEBUG 48
void av_log(void *context, int level, const char *format, ...);
#define ff_dlog(ctx, ...) do { if (0) av_log(ctx, AV_LOG_DEBUG, __VA_ARGS__); } while (0)
#define av_assert0(cond) do { if (!(cond)) { av_log(NULL, AV_LOG_ERROR, "assertion %s failed\n", #cond); abort(); } } while (0)
#define av_assert1(cond) ((void)0)
#define av_assert2(cond) ((void)0)
#define avpriv_request_sample(ctx, ...) av_log(ctx, AV_LOG_ERROR, __VA_ARGS__)
#define avpriv_report_missing_feature(ctx, ...) av_log(ctx, AV_LOG_ERROR, __VA_ARGS__)

void *av_malloc(size_t size);
void *av_mallocz(size_t size);
void *av_realloc_f(void *ptr, size_t count, size_t size);
void av_free(void *ptr);
void av_freep(void *ptr);
static inline void *av_mallocz_array(size_t count, size_t size) { return av_mallocz(count * size); }
static inline void *av_malloc_array(size_t count, size_t size) { return av_malloc(count * size); }

static inline int av_clip(int a, int amin, int amax) { return a < amin ? amin : a > amax ? amax : a; }
static inline uint8_t av_clip_uint8(int a) { return (a & ~0xFF) ? (uint8_t)((~a) >> 31) : (uint8_t)a; }
static inline unsigned av_clip_uintp2(int a, int p) { return (a & ~((1 << p) - 1)) ? (unsigned)((~a) >> 31) & ((1u << p) - 1) : (unsigned)a; }

extern const uint8_t ff_reverse[256];
extern const uint8_t ff_zigzag_direct[64];

static inline int av_log2(unsigned v)
{
    int n = 0;
    while (v >>= 1)
        n++;
    return n;
}
static inline uint32_t AV_RL32(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}
static inline void *av_calloc(size_t count, size_t size) { return av_mallocz(count * size); }

/* Codec context, frame, packet: only the fields the decoder touches. */
enum AVPixelFormat { AV_PIX_FMT_NONE = -1, AV_PIX_FMT_YUV420P = 0, AV_PIX_FMT_YUVA420P = 33 };
enum AVColorRange { AVCOL_RANGE_UNSPECIFIED = 0, AVCOL_RANGE_MPEG = 1, AVCOL_RANGE_JPEG = 2 };
enum AVCodecID { AV_CODEC_ID_BINKVIDEO = 1 };
enum AVMediaType { AVMEDIA_TYPE_VIDEO = 0 };
#define AV_CODEC_CAP_DR1 (1 << 1)
#define FF_CODEC_CAP_INIT_CLEANUP (1 << 1)
#define AV_GET_BUFFER_FLAG_REF 1
#define AV_NUM_DATA_POINTERS 8

/* RA2 PPC: a frame owns its planes (no reference counting); the Bink
   wrapper (bink_api.c) keeps two and lets the decoder alternate. */
typedef struct AVFrame {
    uint8_t *data[AV_NUM_DATA_POINTERS];
    int linesize[AV_NUM_DATA_POINTERS];
    int width, height;
    uint8_t *buffer;
} AVFrame;

typedef struct AVCodecContext {
    void *priv_data;
    int width, height;
    enum AVPixelFormat pix_fmt;
    enum AVColorRange color_range;
    enum AVCodecID codec_id;
    unsigned int codec_tag;
    uint8_t *extradata;
    int extradata_size;
    int flags;
} AVCodecContext;

typedef struct AVPacket {
    uint8_t *data;
    int size;
} AVPacket;

typedef struct AVCodec {
    const char *name;
    const char *long_name;
    enum AVMediaType type;
    enum AVCodecID id;
    int priv_data_size;
    int (*init)(AVCodecContext *);
    int (*close)(AVCodecContext *);
    int (*decode)(AVCodecContext *, void *, int *, AVPacket *);
    void (*flush)(AVCodecContext *);
    int capabilities;
    int caps_internal;
} AVCodec;

AVFrame *av_frame_alloc(void);
void av_frame_free(AVFrame **frame);
void av_frame_unref(AVFrame *frame);
int ff_get_buffer(AVCodecContext *avctx, AVFrame *frame, int flags);
int av_image_check_size(unsigned w, unsigned h, int log_offset, void *log_ctx);

/* libavcodec/blockdsp.h and hpeldsp.h: the members Bink uses. */
typedef void (*op_fill_func)(uint8_t *block, uint8_t value, ptrdiff_t line_size, int h);
typedef void (*op_pixels_func)(uint8_t *block, const uint8_t *pixels, ptrdiff_t line_size, int h);
typedef struct BlockDSPContext {
    void (*clear_block)(int16_t *block);
    op_fill_func fill_block_tab[2];
} BlockDSPContext;
typedef struct HpelDSPContext {
    op_pixels_func put_pixels_tab[4][4];
} HpelDSPContext;
void ff_blockdsp_init(BlockDSPContext *c, AVCodecContext *avctx);
void ff_hpeldsp_init(HpelDSPContext *c, int flags);

/* Little-endian bit reader (FFmpeg's BITSTREAM_READER_LE semantics). */
typedef struct GetBitContext {
    const uint8_t *buffer, *buffer_end;
    int index;
    int size_in_bits;
    int size_in_bits_plus8;
} GetBitContext;

static inline uint32_t ff_rl32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline unsigned int show_bits(const GetBitContext *s, int n)
{
    unsigned index = (unsigned)s->index;
    uint32_t cache = ff_rl32(s->buffer + (index >> 3)) >> (index & 7);
    if ((index & 7) + n > 32)
        cache |= (uint32_t)s->buffer[(index >> 3) + 4] << (32 - (index & 7));
    return n >= 32 ? cache : cache & ((1u << n) - 1);
}

static inline void skip_bits(GetBitContext *s, int n)
{
    s->index += n;
    if (s->index > s->size_in_bits_plus8)
        s->index = s->size_in_bits_plus8;
}

static inline unsigned int get_bits(GetBitContext *s, int n)
{
    unsigned int value = show_bits(s, n);
    skip_bits(s, n);
    return value;
}

static inline unsigned int get_bits1(GetBitContext *s) { return get_bits(s, 1); }
static inline unsigned int get_bits_long(GetBitContext *s, int n) { return get_bits(s, n); }
static inline void skip_bits_long(GetBitContext *s, int n) { skip_bits(s, n); }
static inline void skip_bits1(GetBitContext *s) { skip_bits(s, 1); }
static inline int get_bits_count(const GetBitContext *s) { return s->index; }
static inline int get_bits_left(GetBitContext *s) { return s->size_in_bits - s->index; }
static inline void align_get_bits(GetBitContext *s) { int n = (-s->index) & 7; if (n) skip_bits(s, n); }

/* The buffer must have 8 readable padding bytes after the data. */
static inline int init_get_bits(GetBitContext *s, const uint8_t *buffer, int bit_size)
{
    if (bit_size < 0 || buffer == NULL) {
        buffer = NULL;
        bit_size = 0;
    }
    s->buffer = buffer;
    s->size_in_bits = bit_size;
    s->size_in_bits_plus8 = bit_size + 8;
    s->buffer_end = buffer + ((bit_size + 7) >> 3);
    s->index = 0;
    return buffer ? 0 : AVERROR_INVALIDDATA;
}

static inline int init_get_bits8(GetBitContext *s, const uint8_t *buffer, int byte_size)
{
    if (byte_size > INT_MAX / 8 || byte_size < 0)
        byte_size = -1;
    return init_get_bits(s, buffer, byte_size * 8);
}

/* VLC tables (vlc.h). */
#define VLC_TYPE int16_t
typedef struct VLC {
    int bits;
    VLC_TYPE (*table)[2];
    int table_size, table_allocated;
} VLC;

#define INIT_VLC_LE 2
#define INIT_VLC_USE_NEW_STATIC 4
int ff_init_vlc_sparse(VLC *vlc, int nb_bits, int nb_codes, const void *bits, int bits_wrap, int bits_size,
                       const void *codes, int codes_wrap, int codes_size, const void *symbols, int symbols_wrap,
                       int symbols_size, int flags);
void ff_free_vlc(VLC *vlc);
#define init_vlc(vlc, nb_bits, nb_codes, bits, bits_wrap, bits_size, codes, codes_wrap, codes_size, flags) \
    ff_init_vlc_sparse(vlc, nb_bits, nb_codes, bits, bits_wrap, bits_size, codes, codes_wrap, codes_size, \
                       NULL, 0, 0, flags)

static inline int get_vlc2(GetBitContext *s, VLC_TYPE (*table)[2], int bits, int max_depth)
{
    int index = (int)show_bits(s, bits);
    int code = table[index][0];
    int n = table[index][1];

    if (max_depth > 1 && n < 0) {
        skip_bits(s, bits);
        int nb_bits = -n;
        index = (int)show_bits(s, nb_bits) + code;
        code = table[index][0];
        n = table[index][1];
        if (max_depth > 2 && n < 0) {
            skip_bits(s, nb_bits);
            nb_bits = -n;
            index = (int)show_bits(s, nb_bits) + code;
            code = table[index][0];
            n = table[index][1];
        }
    }
    skip_bits(s, n);
    return code;
}

#endif
