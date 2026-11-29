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
// Modified for RA2 PPC: INIClass of game.exe 1.006 (vtable 0x007A2B34),
// based on EA's INI.H with RA2's data layout and semantics:
// - section and entry IDs are CRCEngine values of the names as written:
//   lookups are case-sensitive;
// - duplicate sections and entries are all indexed; which one a lookup
//   finds follows the exe's qsort and binary search (Index.h);
// - comments and the column of '=', the value and ';' are kept when
//   loading with keep_comments, so Save() can reproduce the layout;
// - Load() into a non-empty INIClass merges (Put_String per entry);
// - Put_String replaces an entry by a new one at the end of its section.

#ifndef WWLIB_INI_H
#define WWLIB_INI_H

#include "Index.h"
#include "Listnode.h"

class FileClass;
class Straw;
class Pipe;
class PKey;
struct Rect;

// A kept comment line (8 bytes in the exe: text, next).
struct INICommentClass {
    char *Text;
    INICommentClass *Next;
};

class INIEntry : public Node<INIEntry>
{
public:
    INIEntry(char *key, char *value, INICommentClass *comments, char *commentstring,
             int preindent, int postindent, int commentcursor);
    virtual ~INIEntry(void);   // game.exe 0x005109B0

    char *Key;                  // +0x0C
    char *Value;                // +0x10
    INICommentClass *Comments;  // +0x14
    char *CommentString;        // +0x18
    int PreIndentCursor;        // +0x1C column of '='
    int PostIndentCursor;       // +0x20 column of the value
    int CommentCursor;          // +0x24 column of ';'
};

class INISection : public Node<INISection>
{
public:
    INISection(char *name);
    virtual ~INISection(void);  // game.exe 0x00510A60 / 0x00510850

    INIEntry *Find_Entry(char const *entry);

    char *Name;                         // +0x0C
    List<INIEntry> EntryList;           // +0x10
    IndexClass<INIEntry *> EntryIndex;  // +0x2C
    INICommentClass *Comments;          // +0x40
};

class INIClass
{
public:
    enum INIIntegerType {
        INIINTEGER_AS_DECIMAL = 0,
        INIINTEGER_AS_HEX = 1,
        INIINTEGER_AS_MOTOROLA_HEX = 2
    };

    INIClass(void) : LineComments(0) {}
    virtual ~INIClass(void);

    bool Clear(char const *section = 0, char const *entry = 0);
    bool Is_Loaded(void) const { return !SectionList.Is_Empty(); }

    int Load(FileClass &file, bool keep_comments = false);
    int Load(Straw &straw, bool keep_comments = false);
    int Save(FileClass &file);
    int Save(Pipe &pipe);

    List<INISection> &Get_Section_List(void) { return SectionList; }
    IndexClass<INISection *> &Get_Section_Index(void) { return SectionIndex; }

    INISection *Find_Section(char const *section);
    INIEntry *Find_Entry(char const *section, char const *entry);
    bool Is_Present(char const *section, char const *entry = 0);
    int Section_Count(void) { return SectionIndex.Count(); }
    int Entry_Count(char const *section);
    char const *Get_Entry(char const *section, int index);

    bool Put_String(char const *section, char const *entry, char const *string);
    int Get_String(char const *section, char const *entry, char const *defvalue, char *buffer,
                   int size);
    bool Put_Int(char const *section, char const *entry, int number, int format = 0);
    int Get_Int(char const *section, char const *entry, int defvalue = 0);
    bool Put_Bool(char const *section, char const *entry, bool value);
    bool Get_Bool(char const *section, char const *entry, bool defvalue = false);
    bool Put_Double(char const *section, char const *entry, double number);
    double Get_Double(char const *section, char const *entry, double defvalue = 0.0);
    // game.exe 0x0050F670 / 0x0050FA40 (inferred names): "x,y" and
    // "x,y,z" (sscanf "%d,%d" / "%d,%d,%d") into `value`, which keeps
    // `defvalue` when the entry is missing or empty. Values sscanf does
    // not reach keep the default (in the exe: stale stack words).
    void Get_Point2D(char const *section, char const *entry, int value[2], int const defvalue[2]);
    void Get_Point3D(char const *section, char const *entry, int value[3], int const defvalue[3]);
    // game.exe 0x0050DD50: "x,y,w,h"; a missing entry reads as "0,0,0,0"
    // (the exe's fallback text), numbers missing at the end keep `defvalue`.
    Rect Get_Rect(char const *section, char const *entry, Rect const &defvalue);
    // RA2: a wide string as its characters in hex, each followed by ','.
    bool Put_UnicodeString(char const *section, char const *entry, wchar_t const *string);
    int Get_UnicodeString(char const *section, char const *entry, wchar_t const *defvalue,
                          wchar_t *buffer, int length);
    bool Put_UUBlock(char const *section, void const *block, int len);
    int Get_UUBlock(char const *section, void *buffer, int length);
    PKey Get_PKey(bool fast);

    static void Free_Comments(INICommentClass *list);

protected:
    List<INISection> SectionList;           // +0x04
    IndexClass<INISection *> SectionIndex;  // +0x20
    INICommentClass *LineComments;          // +0x34 comments after the last section

private:
    INIClass(INIClass const &);
    INIClass &operator=(INIClass const &);
};

#endif
