// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// LZO1X decompression (see Lzo.h).

#include "Lzo.h"

#include <string.h>

// game.exe 0x0053E970. A stream is a series of instructions: literal runs
// and back references (matches) of three kinds, M2 (distance up to 0x800,
// one extra byte), M3 (up to 0x4000, two bytes), M4 (0x4000..0xBFFF, two
// bytes; distance 0x4000 is the end marker), plus the short M1 form after
// a literal run. The low two bits of a match's last offset byte give the
// number of literals (0..3) that follow it.
int LZO1X_Decompress(unsigned char const *source, unsigned length, unsigned char *dest, unsigned *destlength,
                     unsigned destmax)
{
    unsigned char const *ip = source;
    unsigned char const *ip_end = source + length;
    unsigned char *op = dest;
    unsigned char *op_end = dest + destmax;
    unsigned char const *m_pos;
    unsigned t;

    *destlength = 0;
#define NEED_IP(n) \
    if ((unsigned)(ip_end - ip) < (unsigned)(n)) \
    goto overrun
#define NEED_OP(n) \
    if ((unsigned)(op_end - op) < (unsigned)(n)) \
    goto overrun
#define LOOKBEHIND() \
    if (m_pos < dest || m_pos >= op) \
    goto overrun

    NEED_IP(1);
    if (*ip > 17) {
        t = *ip++ - 17;
        if (t < 4)
            goto match_next;
        NEED_OP(t);
        NEED_IP(t + 1);
        do
            *op++ = *ip++;
        while (--t > 0);
        goto first_literal_run;
    }

    for (;;) {
        NEED_IP(3);
        t = *ip++;
        if (t >= 16)
            goto match;
        // A literal run of t + 3 bytes (0: an extended length).
        if (t == 0) {
            while (*ip == 0) {
                t += 255;
                ip++;
                NEED_IP(1);
            }
            t += 15 + *ip++;
        }
        NEED_OP(t + 3);
        NEED_IP(t + 4);
        t += 3;
        do
            *op++ = *ip++;
        while (--t > 0);

    first_literal_run:
        t = *ip++;
        if (t >= 16)
            goto match;
        // Right after a literal run: 3 bytes from 0x801..0xC00 back.
        m_pos = op - (1 + 0x0800);
        m_pos -= t >> 2;
        m_pos -= *ip++ << 2;
        LOOKBEHIND();
        NEED_OP(3);
        *op++ = *m_pos++;
        *op++ = *m_pos++;
        *op++ = *m_pos;
        goto match_done;

        for (;;) {
        match:
            if (t >= 64) {
                // M2: 3..8 bytes, distance 1..0x800.
                m_pos = op - 1;
                m_pos -= (t >> 2) & 7;
                m_pos -= *ip++ << 3;
                t = (t >> 5) - 1;
                LOOKBEHIND();
                NEED_OP(t + 2);
                goto copy_match;
            } else if (t >= 32) {
                // M3: distance 1..0x4000.
                t &= 31;
                if (t == 0) {
                    NEED_IP(1);
                    while (*ip == 0) {
                        t += 255;
                        ip++;
                        NEED_IP(1);
                    }
                    t += 31 + *ip++;
                }
                NEED_IP(2);
                m_pos = op - 1;
                m_pos -= (ip[0] >> 2) + (ip[1] << 6);
                ip += 2;
            } else if (t >= 16) {
                // M4: distance 0x4000..0xBFFF; 0x4000 ends the stream.
                m_pos = op;
                m_pos -= (t & 8) << 11;
                t &= 7;
                if (t == 0) {
                    NEED_IP(1);
                    while (*ip == 0) {
                        t += 255;
                        ip++;
                        NEED_IP(1);
                    }
                    t += 7 + *ip++;
                }
                NEED_IP(2);
                m_pos -= (ip[0] >> 2) + (ip[1] << 6);
                ip += 2;
                if (m_pos == op)
                    goto eof_found;
                m_pos -= 0x4000;
            } else {
                // M1: 2 bytes, distance 1..0x400.
                m_pos = op - 1;
                m_pos -= t >> 2;
                m_pos -= *ip++ << 2;
                LOOKBEHIND();
                NEED_OP(2);
                *op++ = *m_pos++;
                *op++ = *m_pos;
                goto match_done;
            }
            LOOKBEHIND();
            NEED_OP(t + 2);
        copy_match:
            // Byte by byte: a match may overlap its own output.
            *op++ = *m_pos++;
            *op++ = *m_pos++;
            do
                *op++ = *m_pos++;
            while (--t > 0);

        match_done:
            t = ip[-2] & 3;
            if (t == 0)
                break;
        match_next:
            NEED_OP(t);
            NEED_IP(t + 1);
            do
                *op++ = *ip++;
            while (--t > 0);
            t = *ip++;
        }
    }

eof_found:
    *destlength = (unsigned)(op - dest);
    return (t == 1 && ip == ip_end) ? 0 : -1;

overrun:
    *destlength = (unsigned)(op - dest);
    return -1;
#undef NEED_IP
#undef NEED_OP
#undef LOOKBEHIND
}

// Port-only (Phase 7 save games): an LZO1X compressor. game.exe's
// compressor (the CStreamClass block writer's) is not reconstructed; any
// valid LZO1X stream decodes with LZO1X_Decompress and the exe's
// decompressor. Greedy matching over a hash of three bytes; emits literal
// runs, M2 (3..8 bytes within 0x800), M3 (within 0x4000) and M4 (up to
// 0xBFFF) matches and the M4 end marker. `dest` needs length + length/16
// + 64 + 3 bytes.
unsigned LZO1X_Compress(unsigned char const *source, unsigned length, unsigned char *dest)
{
    enum {
        HASH_BITS = 14
    };
    static unsigned Table[1 << HASH_BITS];
    for (unsigned i = 0; i < (1u << HASH_BITS); i++)
        Table[i] = 0xFFFFFFFFu;

    unsigned char *op = dest;
    unsigned char *state_byte = 0;  // where the last match keeps its trailing literal count
    unsigned ip = 0;
    unsigned lit = 0;  // start of the pending literal run
    bool first = true;

    // Emits the literals source[lit..end).
    #define FLUSH_LITERALS(end) \
        do { \
            unsigned n = (end) - lit; \
            if (n > 0) { \
                if (first) { \
                    if (n <= 238) { \
                        *op++ = (unsigned char)(17 + n); \
                    } else { \
                        *op++ = 0; \
                        unsigned t = n - 18; \
                        while (t > 255) { *op++ = 0; t -= 255; } \
                        *op++ = (unsigned char)t; \
                    } \
                } else if (n <= 3) { \
                    *state_byte |= (unsigned char)n; \
                } else if (n <= 18) { \
                    *op++ = (unsigned char)(n - 3); \
                } else { \
                    *op++ = 0; \
                    unsigned t = n - 18; \
                    while (t > 255) { *op++ = 0; t -= 255; } \
                    *op++ = (unsigned char)t; \
                } \
                memcpy(op, source + lit, n); \
                op += n; \
            } \
            first = false; \
        } while (0)

    while (length >= 4 && ip + 3 <= length - 1) {
        unsigned key = ((unsigned)source[ip] << 16) | ((unsigned)source[ip + 1] << 8) | source[ip + 2];
        unsigned h = ((key * 2654435761u) >> (32 - HASH_BITS)) & ((1u << HASH_BITS) - 1);
        unsigned cand = Table[h];
        Table[h] = ip;
        if (cand == 0xFFFFFFFFu || ip - cand > 0xBFFF || ip - cand == 0
            || source[cand] != source[ip] || source[cand + 1] != source[ip + 1] || source[cand + 2] != source[ip + 2]) {
            ip++;
            continue;
        }
        unsigned dist = ip - cand;
        unsigned len = 3;
        while (ip + len < length && source[cand + len] == source[ip + len] && len < 0x10000)
            len++;
        // A match right after the stream start with only 1..3 literals
        // would make the decoder treat the next short form as M1; long
        // runs and other match kinds are fine.
        FLUSH_LITERALS(ip);
        if (len <= 8 && dist <= 0x800) {
            unsigned d = dist - 1;
            *op++ = (unsigned char)(((len - 1) << 5) | ((d & 7) << 2));
            state_byte = op - 1;
            *op++ = (unsigned char)(d >> 3);
        } else if (dist <= 0x4000) {
            unsigned d = dist - 1;
            if (len - 2 <= 31) {
                *op++ = (unsigned char)(32 | (len - 2));
            } else {
                *op++ = 32;
                unsigned t = len - 2 - 31;
                while (t > 255) { *op++ = 0; t -= 255; }
                *op++ = (unsigned char)t;
            }
            state_byte = op;
            *op++ = (unsigned char)(d << 2);
            *op++ = (unsigned char)(d >> 6);
        } else {
            unsigned d = dist - 0x4000;
            unsigned char hi = (unsigned char)((d >> 11) & 8);
            if (len - 2 <= 7) {
                *op++ = (unsigned char)(16 | hi | (len - 2));
            } else {
                *op++ = (unsigned char)(16 | hi);
                unsigned t = len - 2 - 7;
                while (t > 255) { *op++ = 0; t -= 255; }
                *op++ = (unsigned char)t;
            }
            state_byte = op;
            *op++ = (unsigned char)((d & 0x3F) << 2);
            *op++ = (unsigned char)((d >> 6) & 0xFF);
        }
        ip += len;
        lit = ip;
    }
    FLUSH_LITERALS(length);
    #undef FLUSH_LITERALS
    // End marker: M4 with distance 0.
    *op++ = 17;
    *op++ = 0;
    *op++ = 0;
    return (unsigned)(op - dest);
}
