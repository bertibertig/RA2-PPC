//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free
// software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation,
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed
// in the hope that it will be useful, but with permitted additional restrictions
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT
// distributed with this program. You should have received a copy of the
// GNU General Public License along with permitted additional restrictions
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection
//
// Modified for RA2 PPC: the text print functions of game.exe 1.006
// (Dialog.h), reconstructed from the exe. Not yet here: Draw_Box
// (0x004973D0) and the RGB overload of Simple_Text_Print_Wide (0x00497990).

#include "Dialog.h"

#include "Bitfont.h"
#include "ColorScheme.h"
#include "Convert.h"
#include "ra2_platform.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// game.exe 0x00497360
Rect Text_Rect(wchar_t const *text, Point2D point, TextPrintType flags, int marginx, int marginy)
{
    BitFont *font = BitFont::Instance;
    int width = font->Get_Text_Width(text, 0);
    int height = font->Get_Line_Height();
    int x = point.X;
    if ((flags & TPF_CENTER) != 0) {
        x -= width / 2;
    } else if ((flags & TPF_RIGHT) != 0) {
        x -= width;
    }
    return Make_Rect(x - marginx, point.Y - marginy, width + marginx * 2, height + marginy * 2);
}

// game.exe 0x00497830
Point2D Simple_Text_Print_Wide(wchar_t const *text, Surface *surface, Rect const &window,
                               Point2D const &point, unsigned fore, unsigned back,
                               TextPrintType flags, int unused)
{
    (void)back;
    (void)unused;
    BitFont *font = BitFont::Instance;
    int y = point.Y + window.Y;
    int x = point.X + window.X;
    int width = 0;
    int height = 0;
    // The exe calls through the font unchecked.
    if (font != 0)
        font->GetTextDimension(text, &width, &height, window.Width);

    if ((flags & TPF_CENTER) != 0) {
        x -= width / 2;
    } else if ((flags & TPF_RIGHT) != 0) {
        x -= width;
    }

    if ((flags & TPF_TRANSLUCENT_BACKGROUND) != 0) {
        // Surface vtable 0x1C: fill {x-1, y-1, width+2, height+2} with
        // colour (flags & 0xFF000000) at translucency 0x3C.
        RA2Log("unported: Simple_Text_Print_Wide TPF_TRANSLUCENT_BACKGROUND (0x8000)");
    } else if ((flags & TPF_BACKGROUND) != 0) {
        surface->Fill_Rect(Make_Rect(x - 1, y - 1, width + 2, height + 2), 0);
    }

    LTRBRect bounds;
    bounds.Left = window.X;
    bounds.Top = window.Y;
    bounds.Right = window.X + window.Width;
    bounds.Bottom = window.Height + window.Y;
    if (font != 0) {
        font->Set_Clip(true);
        font->Set_Bounds(&bounds);
        font->Set_Color((unsigned short)fore);
    }
    BitText::Print(font, surface, text, x, y, 0, 0);

    Point2D result;
    result.X = x;
    result.Y = y;
    return result;
}

// game.exe 0x00497A50
BitFont *Font_Ptr(TextPrintType flags)
{
    (void)flags;
    return BitFont::Instance;
}

// The exe formats with the MSVC CRT's vswprintf (0x00783A58, 16-bit
// wchar_t: %s and %c take wide arguments, %S and %C narrow ones, h/l force
// narrow/wide). The C libraries of both targets use 32-bit or no wide
// printf, so the port formats here: each conversion goes through the
// narrow vsnprintf, strings and characters are copied as UTF-16 units.
static void Append(wchar_t *buffer, int size, int &length, unsigned short ch)
{
    if (length < size - 1)
        buffer[length++] = (wchar_t)ch;
}

static void Wide_Vsprintf(wchar_t *buffer, int size, wchar_t const *format, va_list args)
{
    int length = 0;
    while (*format != 0) {
        unsigned short ch = (unsigned short)*format++;
        if (ch != '%') {
            Append(buffer, size, length, ch);
            continue;
        }

        // Collect the conversion specification as narrow text.
        char spec[32];
        int speclen = 0;
        spec[speclen++] = '%';
        bool leftalign = false;
        int width = -1;
        int precision = -1;
        while (*format == '-' || *format == '+' || *format == ' ' || *format == '#'
               || *format == '0') {
            if (*format == '-')
                leftalign = true;
            if (speclen < 20)
                spec[speclen++] = (char)*format;
            format++;
        }
        if (*format == '*') {
            width = va_arg(args, int);
            if (width < 0) {
                leftalign = true;
                width = -width;
            }
            format++;
            speclen += sprintf(spec + speclen, "%d", width);
        } else {
            while (*format >= '0' && *format <= '9') {
                width = (width < 0 ? 0 : width * 10) + (*format - '0');
                if (speclen < 24)
                    spec[speclen++] = (char)*format;
                format++;
            }
        }
        if (*format == '.') {
            format++;
            precision = 0;
            spec[speclen++] = '.';
            if (*format == '*') {
                precision = va_arg(args, int);
                format++;
                speclen += sprintf(spec + speclen, "%d", precision < 0 ? 0 : precision);
            } else {
                while (*format >= '0' && *format <= '9') {
                    precision = precision * 10 + (*format - '0');
                    if (speclen < 28)
                        spec[speclen++] = (char)*format;
                    format++;
                }
            }
        }
        int size_mod = 0;  // 'h' narrow, 'l' wide/long
        if (*format == 'h' || *format == 'l' || *format == 'w') {
            size_mod = (*format == 'h') ? 'h' : 'l';
            format++;
        }
        unsigned short conv = (unsigned short)*format;
        if (conv == 0)
            break;
        format++;

        switch (conv) {
        case '%':
            Append(buffer, size, length, '%');
            break;

        case 'c':
        case 'C': {
            unsigned short value = (unsigned short)va_arg(args, int);
            bool narrow = (conv == 'C' && size_mod != 'l') || size_mod == 'h';
            if (narrow)
                value &= 0xFF;
            int pad = width > 1 ? width - 1 : 0;
            if (!leftalign)
                while (pad-- > 0) Append(buffer, size, length, ' ');
            Append(buffer, size, length, value);
            if (leftalign)
                while (pad-- > 0) Append(buffer, size, length, ' ');
            break;
        }

        case 's':
        case 'S': {
            bool narrow = (conv == 'S' && size_mod != 'l') || size_mod == 'h';
            void const *string = va_arg(args, void const *);
            int count = 0;
            if (string == 0) {
                string = narrow ? (void const *)"(null)" : (void const *)L"(null)";
            }
            if (narrow) {
                char const *s = (char const *)string;
                while (s[count] != 0 && (precision < 0 || count < precision)) count++;
            } else {
                wchar_t const *s = (wchar_t const *)string;
                while (s[count] != 0 && (precision < 0 || count < precision)) count++;
            }
            int pad = width > count ? width - count : 0;
            if (!leftalign)
                while (pad-- > 0) Append(buffer, size, length, ' ');
            for (int i = 0; i < count; i++) {
                unsigned short value = narrow ? (unsigned char)((char const *)string)[i]
                                              : (unsigned short)((wchar_t const *)string)[i];
                Append(buffer, size, length, value);
            }
            if (leftalign)
                while (pad-- > 0) Append(buffer, size, length, ' ');
            break;
        }

        case 'd':
        case 'i':
        case 'u':
        case 'x':
        case 'X':
        case 'o':
        case 'p': {
            char text[64];
            spec[speclen++] = (char)conv;
            spec[speclen] = '\0';
            // ILP32: int and long are the same size on both targets.
            if (conv == 'p')
                snprintf(text, sizeof(text), spec, va_arg(args, void *));
            else
                snprintf(text, sizeof(text), spec, va_arg(args, int));
            for (char const *p = text; *p != 0; p++)
                Append(buffer, size, length, (unsigned char)*p);
            break;
        }

        case 'e':
        case 'E':
        case 'f':
        case 'g':
        case 'G': {
            char text[128];
            spec[speclen++] = (char)conv;
            spec[speclen] = '\0';
            snprintf(text, sizeof(text), spec, va_arg(args, double));
            for (char const *p = text; *p != 0; p++)
                Append(buffer, size, length, (unsigned char)*p);
            break;
        }

        default:
            // Unknown conversion: copied as is (MSVC prints the character).
            Append(buffer, size, length, conv);
            break;
        }
    }
    buffer[length] = 0;
}

// game.exe 0x00497A60
Point2D Fancy_Text_Print_Wide(wchar_t const *text, Surface *surface, Rect const &window,
                              Point2D const &point, unsigned fore, unsigned back,
                              TextPrintType flags, ...)
{
    if (text == 0)
        return Simple_Text_Print_Wide(0, surface, window, point, fore, back, flags, 1);

    // 0x400 bytes on the exe's stack.
    wchar_t buffer[512];
    va_list args;
    va_start(args, flags);
    Wide_Vsprintf(buffer, 512, text, args);
    va_end(args);
    return Simple_Text_Print_Wide(buffer, surface, window, point, fore, back, flags, 1);
}

unsigned HSV_To_RGB(int h, int s, int v);  // game.exe 0x004FF050 (LdPrgMgr.cpp)

// game.exe 0x00497B40
Point2D Fancy_Text_Print_Wide(wchar_t const *text, Surface *surface, Rect const &window,
                              Point2D const &point, ColorScheme const *scheme, unsigned back,
                              TextPrintType flags, ...)
{
    wchar_t buffer[512];
    wchar_t const *print = 0;
    if (text != 0) {
        va_list args;
        va_start(args, flags);
        Wide_Vsprintf(buffer, 512, text, args);
        va_end(args);
        print = buffer;
    }
    // The scheme's base colour (+0x308 through 0x004FF050) in the
    // surface's pixel format (the shifts 0x00852FB8..0x00852FCC inline).
    unsigned rgb = HSV_To_RGB(scheme->HSV[0], scheme->HSV[1], scheme->HSV[2]);
    unsigned fore = (unsigned)RGB_To_Pixel(rgb & 0xFF, (rgb >> 8) & 0xFF, (rgb >> 16) & 0xFF);
    return Simple_Text_Print_Wide(print, surface, window, point, fore, back, flags, 1);
}
