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
// (Dialog.cpp; the exe places them right after Dial8.cpp, as RA1's
// DIALOG.CPP follows DIAL8.CPP). TextPrintType keeps Red Alert's TPF_
// values (DEFINES.H); RA2 adds 0x400 and 0x8000. In RA2 every text uses the
// one BitFont (GAME.FNT): the point size (low 4 bits), shadow and colour
// bits select nothing any more.

#ifndef RA2_DIALOG_H
#define RA2_DIALOG_H

#include "Surface.h"

class BitFont;

enum TextPrintType
{
    TPF_LASTPOINT = 0x0000,
    TPF_6POINT = 0x0001,
    TPF_8POINT = 0x0002,
    TPF_3POINT = 0x0003,
    TPF_LED = 0x0004,
    TPF_VCR = 0x0005,
    TPF_6PT_GRAD = 0x0006,
    TPF_MAP = 0x0007,
    TPF_METAL12 = 0x0008,
    TPF_EFNT = 0x0009,
    TPF_TYPE = 0x000A,
    TPF_SCORE = 0x000B,
    TPF_LASTSHADOW = 0x0000,
    TPF_NOSHADOW = 0x0010,
    TPF_DROPSHADOW = 0x0020,
    TPF_FULLSHADOW = 0x0040,
    TPF_LIGHTSHADOW = 0x0080,
    TPF_CENTER = 0x0100,
    TPF_RIGHT = 0x0200,
    TPF_BACKGROUND = 0x0400,             // RA2: black box behind the text (inferred name)
    TPF_MEDIUM_COLOR = 0x1000,
    TPF_BRIGHT_COLOR = 0x2000,
    TPF_USE_GRAD_PAL = 0x4000,
    TPF_TRANSLUCENT_BACKGROUND = 0x8000  // RA2: translucent box (inferred name)
};

// Red Alert's TPF_TEXT; the title screen's flags.
#define TPF_TEXT ((TextPrintType)(TPF_6PT_GRAD | TPF_NOSHADOW))

// game.exe 0x00497360 (__fastcall): the box `text` covers when printed at
// `point` with `flags` (TPF_CENTER/TPF_RIGHT), grown by the margins.
Rect Text_Rect(wchar_t const *text, Point2D point, TextPrintType flags, int marginx = 0,
               int marginy = 0);

// game.exe 0x00497830 (__fastcall): print `text` at window.X + point.X,
// window.Y + point.Y in `fore` (already in the surface's pixel format),
// clipped to `window`. `back` and `unused` are not used by the exe.
// Returns the point the text was drawn at (after alignment).
Point2D Simple_Text_Print_Wide(wchar_t const *text, Surface *surface, Rect const &window,
                               Point2D const &point, unsigned fore, unsigned back,
                               TextPrintType flags, int unused = 1);

// game.exe 0x00497A50 (__fastcall, flags in ECX): the font for `flags`;
// always the one BitFont. Name inferred.
BitFont *Font_Ptr(TextPrintType flags);

// game.exe 0x00497A60 (cdecl): `text` is a printf format (MSVC wide
// rules: %s wide, %S narrow) when it is not NULL.
Point2D Fancy_Text_Print_Wide(wchar_t const *text, Surface *surface, Rect const &window,
                              Point2D const &point, unsigned fore, unsigned back,
                              TextPrintType flags, ...);

// game.exe 0x00497B40 (cdecl): the same in the colour scheme's base colour
// (its HSV, +0x308, as a pixel of the surface's format).
class ColorScheme;
Point2D Fancy_Text_Print_Wide(wchar_t const *text, Surface *surface, Rect const &window,
                              Point2D const &point, ColorScheme const *scheme, unsigned back,
                              TextPrintType flags, ...);

#endif
