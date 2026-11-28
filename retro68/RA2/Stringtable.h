// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The CSF string table of game.exe 1.006 (format: re/formats/csf.md).
// Source file name inferred (Stringtable.cpp): the code sits between
// UICmnds.cpp and Unit.CPP in code order and has no assert path of its
// own. Class and member names follow YRpp's StringTable (facts only);
// names YRpp does not have are inferred and marked so.
//
// WinMain loads "ra2.str" through LoadFile, which replaces the extension
// by ".csf" and reads RA2.CSF through CCFileClass (LANGUAGE.MIX). Every
// label is looked up case-insensitively (MSVC _strcmpi) in the label
// table, sorted once with the C runtime's qsort and searched with its
// bsearch, so duplicate labels resolve to the same entry as on Windows.
// The strings are wchar_t (16-bit: every build uses -fshort-wchar).

#ifndef RA2_STRINGTABLE_H
#define RA2_STRINGTABLE_H

#include <windows.h>

// One label (0x28 bytes in the exe; built in memory, never read as a
// struct from the file).
struct CSFLabelClass
{
    char Name[0x20];    // +0x00 NUL-terminated, at most 31 characters
    int NumValues;      // +0x20 strings of this label (always 1 in RA2.CSF)
    int FirstValue;     // +0x24 index into StringTable::Values
};

class StringTable
{
public:
    // game.exe 0x006F8E30. Loads the table once; returns false if neither
    // the CSF nor the text table could be read. A second call after a
    // load (even a failed one) returns true at once until Unload.
    static bool LoadFile(char const *filename);

    // game.exe 0x006F9D90. Frees every string, the label table and the
    // "MISSING" strings handed out by LoadString.
    static void Unload(void);

    // game.exe 0x006F9EC0. The string of a label. A missing label gives a
    // new L"MISSING:'label'" string (freed by Unload); before a load the
    // L"***FATAL*** String Manager ..." text. *extra (if given) receives
    // the WRTS extra value (the speech file name) or 0. file/line are the
    // caller's source position (only logged).
    static wchar_t const *LoadString(char const *label, char **extra = 0,
                                     char const *file = __FILE__, int line = __LINE__);

    // game.exe 0x006F9FB0 / 0x006FA010. Word reversal of the text table
    // ("Jabberwockie" test language; only the text table uses it). A
    // change reloads the table. (Inferred names.)
    static void Set_Reverse(int reverse);
    static int Get_Reverse(void) { return Reverse; }

    // game.exe 0x006F9FE0 / 0x006FA020. Whether the text table may be
    // read when the CSF is missing (1 by default). A change reloads the
    // table. (Inferred names.)
    static void Set_Allow_Text(int allow);
    static int Get_Allow_Text(void) { return AllowText; }

    // game.exe 0x006FA030 (inferred name).
    static int Is_Loaded(void) { return IsLoaded; }

    // The tables (exe addresses; names from YRpp unless marked).
    static int MaxLabelLen;             // 0x00AD0428
    static char const *FileName;        // 0x00AD0434
    static int LabelCount;              // 0x00AD0438
    static int ValueCount;              // 0x00AD043C
    static CSFLabelClass *Labels;       // 0x00AD0440 sorted by Name
    static wchar_t **Values;            // 0x00AD0444
    static char **ExtraValues;          // 0x00AD0448
    static int IsLoaded;                // 0x00AD044C (inferred name)
    static int Reverse;                 // 0x00AD0450 (inferred name)
    static int AllowText;               // 0x007F8CE8 (inferred name)
    static unsigned Language;           // 0x007F8DA0 CSF header language, 10 = unknown

private:
    // game.exe 0x006F9400 (inferred name). Reads the labels and strings of
    // a CSF whose header LoadFile has checked.
    static bool Read_CSF(char const *filename);
};

// game.exe 0x006FA040 (inferred name). MessageBoxA with wide text and
// caption (converted to the ANSI code page first).
int Wide_Message_Box(HWND window, wchar_t const *text, wchar_t const *caption, UINT type);

#endif
