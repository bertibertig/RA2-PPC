// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Explicit little-endian access for the Windows on-disk formats (MIX
// headers and indexes, LCW block headers, RSA blocks). Every field is
// assembled byte by byte, so the same code is right on the big-endian
// PowerPC and on the little-endian host; no struct is ever laid over file
// data (AGENTS.md).

#ifndef WWLIB_WWENDIAN_H
#define WWLIB_WWENDIAN_H

// Both targets are ILP32 (Retro68 PowerPC, host -m32).
typedef unsigned int WWUInt32;
typedef int WWInt32;
typedef unsigned short WWUInt16;
typedef short WWInt16;

inline WWUInt16 WW_Get_LE16(void const *p)
{
    unsigned char const *b = (unsigned char const *)p;
    return (WWUInt16)(b[0] | (b[1] << 8));
}

inline WWUInt32 WW_Get_LE32(void const *p)
{
    unsigned char const *b = (unsigned char const *)p;
    return (WWUInt32)b[0] | ((WWUInt32)b[1] << 8) | ((WWUInt32)b[2] << 16) | ((WWUInt32)b[3] << 24);
}

inline WWUInt32 WW_Get_BE32(void const *p)
{
    unsigned char const *b = (unsigned char const *)p;
    return ((WWUInt32)b[0] << 24) | ((WWUInt32)b[1] << 16) | ((WWUInt32)b[2] << 8) | (WWUInt32)b[3];
}

inline void WW_Put_LE16(void *p, unsigned value)
{
    unsigned char *b = (unsigned char *)p;
    b[0] = (unsigned char)value;
    b[1] = (unsigned char)(value >> 8);
}

inline void WW_Put_LE32(void *p, WWUInt32 value)
{
    unsigned char *b = (unsigned char *)p;
    b[0] = (unsigned char)value;
    b[1] = (unsigned char)(value >> 8);
    b[2] = (unsigned char)(value >> 16);
    b[3] = (unsigned char)(value >> 24);
}

inline void WW_Put_BE32(void *p, WWUInt32 value)
{
    unsigned char *b = (unsigned char *)p;
    b[0] = (unsigned char)(value >> 24);
    b[1] = (unsigned char)(value >> 16);
    b[2] = (unsigned char)(value >> 8);
    b[3] = (unsigned char)value;
}

#endif
