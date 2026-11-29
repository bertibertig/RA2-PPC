// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The wide-string functions of the MSVC 6 CRT game.exe links (wcslen,
// wcscpy, wcsncpy, wcsncat, wcscmp, swprintf) for the port's 16-bit
// wchar_t (-fshort-wchar): the C libraries of the host and of Retro68
// use a 32-bit wchar_t, so their wcs* functions cannot be called. Port
// only; same results as the CRT for the cases the game uses.

#ifndef RA2_WIDESTR_H
#define RA2_WIDESTR_H

#include <stdio.h>

inline int Wide_Len(wchar_t const *text)
{
    int length = 0;
    while (text[length] != 0)
        length++;
    return length;
}

inline wchar_t *Wide_Cpy(wchar_t *dest, wchar_t const *source)
{
    int i = 0;
    for (; source[i] != 0; i++)
        dest[i] = source[i];
    dest[i] = 0;
    return dest;
}

// wcsncpy: at most `count` characters, the rest of `count` zero-filled.
inline wchar_t *Wide_Ncpy(wchar_t *dest, wchar_t const *source, int count)
{
    int i = 0;
    for (; i < count && source[i] != 0; i++)
        dest[i] = source[i];
    for (; i < count; i++)
        dest[i] = 0;
    return dest;
}

// wcsncat: at most `count` characters of `source` and a terminator.
inline wchar_t *Wide_Ncat(wchar_t *dest, wchar_t const *source, int count)
{
    int at = Wide_Len(dest);
    int i = 0;
    for (; i < count && source[i] != 0; i++)
        dest[at + i] = source[i];
    dest[at + i] = 0;
    return dest;
}

inline int Wide_Cmp(wchar_t const *left, wchar_t const *right)
{
    while (*left != 0 && *left == *right) {
        left++;
        right++;
    }
    return (int)(unsigned short)*left - (int)(unsigned short)*right;
}

// swprintf with the conversions the game's formats use: %d (one int
// argument each, `values` in order), %c (a character from `values`),
// %s (the wide string `text`) and %%.
inline int Wide_Format(wchar_t *dest, int size, wchar_t const *format, int const *values, int count,
                       wchar_t const *text = 0)
{
    int out = 0;
    int used = 0;
    for (int i = 0; format[i] != 0 && out < size - 1; i++) {
        if (format[i] != '%' || format[i + 1] == 0) {
            dest[out++] = format[i];
            continue;
        }
        wchar_t kind = format[++i];
        if (kind == '%') {
            dest[out++] = '%';
        } else if (kind == 'd' || kind == 'i') {
            char digits[16];
            sprintf(digits, "%d", used < count ? values[used] : 0);
            used++;
            for (int d = 0; digits[d] != 0 && out < size - 1; d++)
                dest[out++] = (unsigned char)digits[d];
        } else if (kind == 'c') {
            dest[out++] = (wchar_t)(used < count ? values[used] : 0);
            used++;
        } else if (kind == 's' || kind == 'S') {
            for (int s = 0; text != 0 && text[s] != 0 && out < size - 1; s++)
                dest[out++] = text[s];
        } else {
            dest[out++] = '%';
            if (out < size - 1)
                dest[out++] = kind;
        }
    }
    dest[out] = 0;
    return out;
}

#endif
