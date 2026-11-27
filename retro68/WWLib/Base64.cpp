// RA2 PPC, GNU General Public License version 3 (LICENSE).

#include "Base64.h"

static char const Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int Base64_Encode(void const *source, int slen, void *dest, int dlen)
{
    unsigned char const *s = (unsigned char const *)source;
    char *d = (char *)dest;
    int out = 0;
    if (s == 0 || d == 0) {
        return 0;
    }
    while (slen > 0 && out + 4 <= dlen) {
        unsigned long group = (unsigned long)s[0] << 16;
        if (slen > 1) {
            group |= (unsigned long)s[1] << 8;
        }
        if (slen > 2) {
            group |= s[2];
        }
        d[out++] = Alphabet[(group >> 18) & 0x3F];
        d[out++] = Alphabet[(group >> 12) & 0x3F];
        d[out++] = (slen > 1) ? Alphabet[(group >> 6) & 0x3F] : '=';
        d[out++] = (slen > 2) ? Alphabet[group & 0x3F] : '=';
        s += 3;
        slen -= 3;
    }
    return out;
}

static int Decode_Char(unsigned char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

int Base64_Decode(void const *source, int slen, void *dest, int dlen)
{
    unsigned char const *s = (unsigned char const *)source;
    unsigned char *d = (unsigned char *)dest;
    int out = 0;
    if (s == 0 || d == 0) {
        return 0;
    }
    unsigned long group = 0;
    int have = 0;
    for (int i = 0; i < slen; i++) {
        if (s[i] == '=') {
            break;
        }
        int v = Decode_Char(s[i]);
        if (v < 0) {
            continue;
        }
        group = (group << 6) | (unsigned long)v;
        if (++have == 4) {
            for (int k = 2; k >= 0 && out < dlen; k--) {
                d[out++] = (unsigned char)(group >> (8 * k));
            }
            group = 0;
            have = 0;
        }
    }
    // A partial group: 2 characters -> 1 byte, 3 -> 2 bytes.
    if (have >= 2) {
        group <<= 6 * (4 - have);
        for (int k = 0; k < have - 1 && out < dlen; k++) {
            d[out++] = (unsigned char)(group >> (16 - 8 * k));
        }
    }
    return out;
}
