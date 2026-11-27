// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Runs test vectors through the reconstructed WWLib functions for
// oracle_compare.py, which runs the same vectors through the original x86
// code of game.exe in the Unicorn oracle.
//
//   vectors CASES_IN RESULTS_OUT
//
// Records (little-endian): u32 kind, u32 payload length, payload. Each
// result is u32 kind, u32 length, data.

#include "Crc.h"
#include "Lcw.h"
#include "Readline.h"
#include "Wwqsort.h"
#include "Straw.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    K_LCW_UNCOMP = 1,   // u32 dest offset, u32 window size, window, stream
    K_LCW_COMP = 2,     // u32 length, data (+ trailing bytes)
    K_CRC32 = 3,        // u32 init, data
    K_CRC_ENGINE = 4,   // u32 count, count x (u32 length, data)
    K_QSORT = 5,        // u32 count, count x (u32 id, u32 data)
    K_STRTRIM = 6,      // 0x200 bytes of buffer
    K_READLINE = 7      // u32 size, u32 calls, stream
};

static unsigned long Get32(unsigned char const *p)
{
    return (unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16)
           | ((unsigned long)p[3] << 24);
}

static void Put32(FILE *f, unsigned long v)
{
    unsigned char b[4] = {(unsigned char)v, (unsigned char)(v >> 8), (unsigned char)(v >> 16),
                          (unsigned char)(v >> 24)};
    fwrite(b, 1, 4, f);
}

static void Emit(FILE *f, unsigned long kind, void const *data, unsigned long len)
{
    Put32(f, kind);
    Put32(f, len);
    fwrite(data, 1, len, f);
}

// 16-byte aligned scratch (the oracle's buffers are 16-aligned too, and the
// LCW fill's stores depend on the destination address mod 4).
static unsigned char *Aligned(size_t size, void **base)
{
    *base = malloc(size + 16);
    return (unsigned char *)(((unsigned long)*base + 15) & ~15UL);
}

// The oracle's stand-in straw: hands out the stream and then 0 (unlike
// BufferStraw, whose size 0 means "unbounded", as in the exe).
class MemStraw : public Straw
{
public:
    MemStraw(unsigned char const *data, int length) : Data(data), Length(length), Pos(0) {}
    virtual int Get(void *buffer, int slen)
    {
        int n = Length - Pos;
        if (slen < n) n = slen;
        if (n <= 0) return 0;
        memcpy(buffer, Data + Pos, (size_t)n);
        Pos += n;
        return n;
    }

private:
    unsigned char const *Data;
    int Length;
    int Pos;
};

static int Compare_Node(void const *a, void const *b)
{
    long ia = (long)Get32((unsigned char const *)a);
    long ib = (long)Get32((unsigned char const *)b);
    if (ia == ib) return 0;
    return ia > ib ? 1 : -1;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: vectors CASES_IN RESULTS_OUT\n");
        return 2;
    }
    FILE *in = fopen(argv[1], "rb");
    FILE *out = fopen(argv[2], "wb");
    if (in == 0 || out == 0) return 1;
    unsigned char head[8];
    while (fread(head, 1, 8, in) == 8) {
        unsigned long kind = Get32(head);
        unsigned long len = Get32(head + 4);
        unsigned char *p = (unsigned char *)malloc(len + 1);
        if (fread(p, 1, len, in) != len) return 1;
        switch (kind) {
        case K_LCW_UNCOMP: {
            unsigned long offset = Get32(p);
            unsigned long window = Get32(p + 4);
            void *base1, *base2;
            unsigned char *win = Aligned(window, &base1);
            unsigned char *src = Aligned(len, &base2);
            memcpy(win, p + 8, window);
            memcpy(src, p + 8 + window, len - 8 - window);
            int count = LCW_Uncomp(src, win + offset, 0);
            unsigned char *res = (unsigned char *)malloc(window + 4);
            res[0] = (unsigned char)count;
            res[1] = (unsigned char)(count >> 8);
            res[2] = (unsigned char)(count >> 16);
            res[3] = (unsigned char)(count >> 24);
            memcpy(res + 4, win, window);
            Emit(out, kind, res, window + 4);
            free(res);
            free(base1);
            free(base2);
            break;
        }
        case K_LCW_COMP: {
            unsigned long n = Get32(p);
            void *base1, *base2;
            unsigned char *src = Aligned(len, &base1);
            unsigned char *dst = Aligned(n * 2 + 0x20000, &base2);
            memcpy(src, p + 4, len - 4);
            int count = LCW_Comp(src, dst, (int)n);
            Emit(out, kind, dst, (unsigned long)count);
            free(base1);
            free(base2);
            break;
        }
        case K_CRC32: {
            WWUInt32 crc = CRC32_Update(p + 4, (int)(len - 4), (WWUInt32)Get32(p));
            unsigned char r[4] = {(unsigned char)crc, (unsigned char)(crc >> 8),
                                  (unsigned char)(crc >> 16), (unsigned char)(crc >> 24)};
            Emit(out, kind, r, 4);
            break;
        }
        case K_CRC_ENGINE: {
            unsigned long count = Get32(p);
            unsigned char *q = p + 4;
            CRCEngine engine;
            unsigned char *res = (unsigned char *)malloc(count * 4 + 4);
            for (unsigned long i = 0; i < count; i++) {
                unsigned long n = Get32(q);
                WWUInt32 v = engine(q + 4, (int)n);
                q += 4 + n;
                for (int b = 0; b < 4; b++) res[i * 4 + b] = (unsigned char)(v >> (8 * b));
            }
            Emit(out, kind, res, count * 4);
            free(res);
            break;
        }
        case K_QSORT: {
            unsigned long count = Get32(p);
            WW_qsort(p + 4, (int)count, 8, Compare_Node);
            Emit(out, kind, p + 4, count * 8);
            break;
        }
        case K_STRTRIM: {
            strtrim((char *)p);
            Emit(out, kind, p, len);
            break;
        }
        case K_READLINE: {
            int size = (int)Get32(p);
            unsigned long calls = Get32(p + 4);
            MemStraw straw(p + 8, (int)(len - 8));
            unsigned long reslen = calls * (8 + (unsigned long)size);
            unsigned char *res = (unsigned char *)malloc(reslen);
            unsigned char *r = res;
            char *buffer = (char *)malloc((size_t)size);
            for (unsigned long i = 0; i < calls; i++) {
                memset(buffer, 0xCC, (size_t)size);
                bool eof = false;
                int got = Read_Line(straw, buffer, size, eof);
                for (int b = 0; b < 4; b++) r[b] = (unsigned char)((unsigned long)got >> (8 * b));
                r[4] = eof ? 1 : 0;
                r[5] = r[6] = r[7] = 0;
                memcpy(r + 8, buffer, (size_t)size);
                r += 8 + size;
            }
            Emit(out, kind, res, reslen);
            free(res);
            free(buffer);
            break;
        }
        default:
            return 1;
        }
        free(p);
    }
    fclose(in);
    fclose(out);
    return 0;
}
