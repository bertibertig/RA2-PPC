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
// Modified for RA2 PPC: INIClass reconstructed from game.exe 1.006
// (0x0050B860-0x00510A60). EA's INI.CPP is the starting point; the
// loader, the comment keeping, the merge mode, Put_String and the getters
// follow the exe (see Ini.h and re/formats/ini.md).

#include "Ini.h"

#include "B64pipe.h"
#include "Base64.h"
#include "Crc.h"
#include "Cstraw.h"
#include "Pk.h"
#include "Readline.h"
#include "Surface.h"
#include "Wwfile.h"
#include "Xpipe.h"
#include "Xstraw.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace {

WWInt32 Text_ID(char const *text)
{
    return WW_String_CRC(text, (int)strlen(text));
}

// The section header test of the loader: first non-blank is '[' and the
// line holds a ']'.
bool Is_Header(char const *buffer)
{
    char const *ptr = buffer;
    while (*ptr != '\0' && (unsigned char)*ptr <= ' ') {
        ptr++;
    }
    return *ptr == '[' && strchr(ptr, ']') != 0;
}

// game.exe 0x005106B0: the columns of '=', of the value and of ';' (tab
// stops every 8), and the comment text after ';'.
char const *Line_Cursors(char const *line, int &pre, int &post, int &comment)
{
    pre = -1;
    post = -1;
    comment = -1;
    char const *text = 0;
    int column = 0;
    for (char const *ptr = line; *ptr != '\0'; ptr++) {
        if (pre >= 0 && post < 0 && (unsigned char)*ptr > ' ') {
            post = column;
        }
        if (*ptr == ';') {
            comment = column;
            text = ptr + 1;
            break;
        }
        if (*ptr == '\t') {
            column = (column & ~7) + 8;
        } else {
            if (*ptr == '=' && pre < 0) {
                pre = column;
            }
            column++;
        }
    }
    if (pre < 0) pre = 0;
    if (post < 0) post = 0;
    if (comment < 0) comment = 0;
    return text;
}

int Put_Text(Pipe &pipe, char const *text)
{
    return pipe.Put(text, (int)strlen(text));
}

// Spaces up to a column (at most 0x100 at a time).
int Put_Padding(Pipe &pipe, int count)
{
    static char const spaces[] =
        "                                                                "
        "                                                                "
        "                                                                "
        "                                                                ";
    if (count <= 0) {
        return 0;
    }
    if (count > 0x100) {
        count = 0x100;
    }
    return pipe.Put(spaces, count);
}

}   // namespace

void INIClass::Free_Comments(INICommentClass *list)
{
    while (list != 0) {
        INICommentClass *next = list->Next;
        free(list->Text);
        delete list;
        list = next;
    }
}

// game.exe 0x00510B60
INIEntry::INIEntry(char *key, char *value, INICommentClass *comments, char *commentstring,
                   int preindent, int postindent, int commentcursor) :
    Key(key),
    Value(value),
    Comments(comments),
    CommentString(commentstring),
    PreIndentCursor(preindent),
    PostIndentCursor(postindent),
    CommentCursor(commentcursor)
{
}

// game.exe 0x005109B0
INIEntry::~INIEntry(void)
{
    free(Key);
    Key = 0;
    free(Value);
    Value = 0;
    INIClass::Free_Comments(Comments);
    Comments = 0;
    free(CommentString);
    CommentString = 0;
}

// game.exe: inlined into Load 0x0050BC30 and Put_String 0x0050E5F0
INISection::INISection(char *name) : Name(name), Comments(0)
{
}

// game.exe 0x00510A60 (body 0x00510850)
INISection::~INISection(void)
{
    EntryList.Delete();
    EntryIndex.Clear();
    free(Name);
    Name = 0;
    INIClass::Free_Comments(Comments);
    Comments = 0;
}

// game.exe 0x005101D0
INIEntry *INISection::Find_Entry(char const *entry)
{
    if (entry == 0) {
        return 0;
    }
    return EntryIndex.Fetch_Index(Text_ID(entry));
}

// game.exe 0x0050B8D0
INIClass::~INIClass(void)
{
    Clear();
}

// game.exe 0x0050B9A0
bool INIClass::Clear(char const *section, char const *entry)
{
    if (section == 0) {
        SectionList.Delete();
        SectionIndex.Clear();
        Free_Comments(LineComments);
        LineComments = 0;
        return true;
    }
    INISection *secptr = Find_Section(section);
    if (secptr == 0) {
        return true;
    }
    if (entry == 0) {
        SectionIndex.Remove_Index(Text_ID(secptr->Name));
        delete secptr;
        return true;
    }
    INIEntry *entptr = secptr->Find_Entry(entry);
    if (entptr != 0) {
        secptr->EntryIndex.Remove_Index(Text_ID(entptr->Key));
        delete entptr;
    }
    return true;
}

// game.exe 0x0050BBE0
int INIClass::Load(FileClass &file, bool keep_comments)
{
    FileStraw straw(file);
    return Load(straw, keep_comments);
}

// game.exe 0x0050BC30
int INIClass::Load(Straw &ffile, bool keep_comments)
{
    bool merge = SectionIndex.Count() > 0;
    if (merge) {
        keep_comments = false;
    }
    CacheStraw file(0x1000);
    file.Get_From(ffile);

    char buffer[0x200];
    bool end_of_file = false;
    INICommentClass *pending = 0;
    INICommentClass *pending_tail = 0;

    // Everything up to the first section header; kept as the comments of
    // the first section. A last line without a newline is not looked at.
    for (;;) {
        Read_Line(file, buffer, sizeof(buffer), end_of_file);
        if (end_of_file) {
            if (keep_comments) {
                LineComments = pending;
                return true;
            }
            Free_Comments(pending);
            return false;
        }
        if (Is_Header(buffer)) {
            break;
        }
        if (keep_comments) {
            INICommentClass *node = new INICommentClass;
            node->Text = 0;
            node->Next = 0;
            if (pending_tail == 0) {
                pending = node;
            } else {
                pending_tail->Next = node;
            }
            pending_tail = node;
            node->Text = strdup(buffer);
        }
    }

    if (merge) {
        // Loading into a filled INIClass: every entry goes through
        // Put_String; comments are dropped (and the old trailing comment
        // list is lost, as in the exe).
        char section[0x200];
        for (;;) {
            section[0] = '\0';
            strtrim(buffer);
            if (buffer[0] == '[') {
                char *ptr = strchr(buffer, ']');
                if (ptr != 0) {
                    *ptr = '\0';
                }
                strcpy(section, buffer + 1);
            }
            bool next_section = false;
            while (!end_of_file) {
                int len = Read_Line(file, buffer, sizeof(buffer), end_of_file);
                if (Is_Header(buffer)) {
                    next_section = !end_of_file;
                    break;
                }
                char *ptr = strchr(buffer, ';');
                if (ptr != 0) {
                    *ptr = '\0';
                    strtrim(buffer);
                }
                if (len == 0 || buffer[0] == ';' || buffer[0] == '=') {
                    continue;
                }
                char *divider = strchr(buffer, '=');
                if (divider == 0) {
                    continue;
                }
                *divider++ = '\0';
                strtrim(buffer);
                if (strlen(buffer) == 0) {
                    continue;
                }
                strtrim(divider);
                if (strlen(divider) == 0) {
                    continue;
                }
                if (!Put_String(section, buffer, divider)) {
                    return false;
                }
            }
            if (!next_section) {
                LineComments = pending;
                return true;
            }
        }
    }

    Free_Comments(LineComments);
    LineComments = 0;

    for (;;) {
        // The header line in `buffer` starts a section.
        strtrim(buffer);
        if (buffer[0] == '[') {
            char *ptr = strchr(buffer, ']');
            if (ptr != 0) {
                *ptr = '\0';
            }
        } else {
            buffer[0] = '\0';
            buffer[1] = '\0';
        }
        INISection *secptr = new INISection(strdup(buffer + 1));
        secptr->Comments = pending;
        pending = 0;
        pending_tail = 0;

        for (;;) {
            int len = Read_Line(file, buffer, sizeof(buffer), end_of_file);
            if (end_of_file || Is_Header(buffer)) {
                break;
            }
            if (keep_comments) {
                INICommentClass *node = new INICommentClass;
                node->Text = 0;
                node->Next = 0;
                if (pending_tail == 0) {
                    pending = node;
                } else {
                    pending_tail->Next = node;
                }
                pending_tail = node;
                node->Text = strdup(buffer);
            }

            int pre = 0;
            int post = 0;
            int comment = 0;
            char *commentstring = 0;
            if (keep_comments) {
                char const *text = Line_Cursors(buffer, pre, post, comment);
                if (text != 0) {
                    commentstring = strdup(text);
                }
            }

            char *ptr = strchr(buffer, ';');
            if (ptr != 0) {
                *ptr = '\0';
                strtrim(buffer);
            }
            char *divider = 0;
            if (len == 0 || buffer[0] == ';' || buffer[0] == '='
                || (divider = strchr(buffer, '=')) == 0) {
                free(commentstring);
                continue;
            }
            *divider++ = '\0';
            strtrim(buffer);
            if (strlen(buffer) == 0) {
                free(commentstring);
                continue;
            }
            strtrim(divider);
            if (strlen(divider) == 0) {
                free(commentstring);
                continue;
            }

            // The entry line itself was queued as a comment; keep the node
            // (Save skips it) but not its text.
            if (keep_comments && pending_tail != 0 && pending_tail->Text != 0) {
                free(pending_tail->Text);
                pending_tail->Text = 0;
            }

            char *value = strdup(divider);
            char *key = strdup(buffer);
            INIEntry *entryptr = new INIEntry(key, value, pending, commentstring, pre, post,
                                              comment);
            pending = 0;
            pending_tail = 0;
            secptr->EntryIndex.Add_Index(Text_ID(entryptr->Key), entryptr);
            secptr->EntryList.Add_Tail(entryptr);
        }

        if (!keep_comments && secptr->EntryList.Is_Empty()) {
            Free_Comments(pending);
            pending = 0;
            delete secptr;
        } else {
            SectionIndex.Add_Index(Text_ID(secptr->Name), secptr);
            SectionList.Add_Tail(secptr);
        }

        if (end_of_file) {
            LineComments = pending;
            return true;
        }
    }
}

// game.exe 0x0050C5E0
int INIClass::Save(FileClass &file)
{
    FilePipe pipe(file);
    return Save(pipe);
}

// game.exe 0x0050C620
int INIClass::Save(Pipe &pipe)
{
    int total = 0;
    for (INISection *secptr = SectionList.First(); GenericNode::Valid(secptr);
         secptr = secptr->Next()) {
        if (total != 0 && secptr->Comments == 0) {
            total += Put_Text(pipe, "\r\n");
        }
        for (INICommentClass *node = secptr->Comments; node != 0; node = node->Next) {
            if (node->Text != 0) {
                total += Put_Text(pipe, node->Text);
            }
            total += Put_Text(pipe, "\r\n");
        }
        total += Put_Text(pipe, "[");
        total += Put_Text(pipe, secptr->Name);
        total += Put_Text(pipe, "]");
        total += Put_Text(pipe, "\r\n");

        for (INIEntry *entryptr = secptr->EntryList.First(); GenericNode::Valid(entryptr);
             entryptr = entryptr->Next()) {
            for (INICommentClass *node = entryptr->Comments; node != 0; node = node->Next) {
                if (node->Text != 0) {
                    total += Put_Text(pipe, node->Text);
                    total += Put_Text(pipe, "\r\n");
                }
            }
            int column = Put_Text(pipe, entryptr->Key);
            column += Put_Padding(pipe, entryptr->PreIndentCursor - column);
            column += Put_Text(pipe, "=");
            column += Put_Padding(pipe, entryptr->PostIndentCursor - column);
            column += Put_Text(pipe, entryptr->Value);
            if (entryptr->CommentString != 0) {
                column += Put_Padding(pipe, entryptr->CommentCursor - column);
                column += Put_Text(pipe, ";");
                column += Put_Text(pipe, entryptr->CommentString);
            }
            total += column;
            total += Put_Text(pipe, "\r\n");
        }
    }
    for (INICommentClass *node = LineComments; node != 0; node = node->Next) {
        if (node->Text != 0) {
            total += Put_Text(pipe, node->Text);
        }
        total += Put_Text(pipe, "\r\n");
    }
    return total + pipe.End();
}

// game.exe 0x0050C9B0
INISection *INIClass::Find_Section(char const *section)
{
    if (section == 0) {
        return 0;
    }
    return SectionIndex.Fetch_Index(Text_ID(section));
}

// game.exe: inlined (0x0050CCA0 is the same lookup)
INIEntry *INIClass::Find_Entry(char const *section, char const *entry)
{
    INISection *secptr = Find_Section(section);
    if (secptr == 0) {
        return 0;
    }
    return secptr->Find_Entry(entry);
}

// game.exe 0x0050CCA0 (entry), section only: inlined
bool INIClass::Is_Present(char const *section, char const *entry)
{
    if (entry == 0) {
        return Find_Section(section) != 0;
    }
    return Find_Entry(section, entry) != 0;
}

// game.exe 0x0050CB00
int INIClass::Entry_Count(char const *section)
{
    INISection *secptr = Find_Section(section);
    if (secptr == 0) {
        return 0;
    }
    return secptr->EntryIndex.Count();
}

// game.exe 0x0050CE00
char const *INIClass::Get_Entry(char const *section, int index)
{
    INISection *secptr = Find_Section(section);
    if (secptr == 0 || index >= secptr->EntryIndex.Count()) {
        return 0;
    }
    for (INIEntry *entryptr = secptr->EntryList.First(); GenericNode::Valid(entryptr);
         entryptr = entryptr->Next()) {
        if (index == 0) {
            return entryptr->Key;
        }
        index--;
    }
    return 0;
}

// game.exe 0x0050E5F0
bool INIClass::Put_String(char const *section, char const *entry, char const *string)
{
    if (section == 0 || entry == 0) {
        return false;
    }
    INISection *secptr = Find_Section(section);
    if (secptr == 0) {
        secptr = new INISection(strdup(section));
        SectionList.Add_Tail(secptr);
        SectionIndex.Add_Index(Text_ID(secptr->Name), secptr);
    }

    // An existing entry is replaced; its comments and columns move to the
    // new entry, which goes to the end of the section.
    INICommentClass *comments = 0;
    char *commentstring = 0;
    int pre = 0;
    int post = 0;
    int comment = 0;
    INIEntry *entryptr = secptr->Find_Entry(entry);
    if (entryptr != 0) {
        commentstring = entryptr->CommentString;
        comments = entryptr->Comments;
        pre = entryptr->PreIndentCursor;
        post = entryptr->PostIndentCursor;
        comment = entryptr->CommentCursor;
        entryptr->Comments = 0;
        entryptr->CommentString = 0;
        secptr->EntryIndex.Remove_Index(Text_ID(entryptr->Key));
        delete entryptr;
    }

    if (string != 0 && string[0] != '\0') {
        char *value = strdup(string);
        char *key = strdup(entry);
        entryptr = new INIEntry(key, value, comments, commentstring, pre, post, comment);
        secptr->EntryList.Add_Tail(entryptr);
        secptr->EntryIndex.Add_Index(Text_ID(entryptr->Key), entryptr);
        return true;
    }
    // Removing an entry: the exe leaks its comments here; the port frees
    // them (no visible difference).
    free(commentstring);
    Free_Comments(comments);
    return true;
}

// game.exe 0x0050E9A0
int INIClass::Get_String(char const *section, char const *entry, char const *defvalue,
                         char *buffer, int size)
{
    if (buffer == 0 || size < 2 || section == 0 || entry == 0) {
        return 0;
    }
    char const *value = defvalue;
    INIEntry *entryptr = Find_Entry(section, entry);
    if (entryptr != 0 && entryptr->Value != 0) {
        value = entryptr->Value;
    }
    if (value == 0) {
        buffer[0] = '\0';
        return 0;
    }
    // The callers pass their buffer as the default as well (the exe's
    // strncpy onto itself is a no-op there).
    if (value != buffer)
        strncpy(buffer, value, (size_t)size);
    buffer[size - 1] = '\0';
    strtrim(buffer);
    return (int)strlen(buffer);
}

// game.exe 0x0050ECF0 (RA2): every character of `string` as lower-case
// hex (_itoa base 16) followed by ',' ("ffcf,ffdf," for two characters),
// stored with Put_String; an empty string removes the entry.
bool INIClass::Put_UnicodeString(char const *section, char const *entry, wchar_t const *string)
{
    if (string == 0) {
        return false;
    }
    int length = 0;
    while (string[length] != 0) {
        length++;
    }
    char *buffer = (char *)malloc((size_t)length * 8 + 1);
    if (buffer == 0) {
        return false;
    }
    buffer[0] = '\0';
    char *end = buffer;
    for (int i = 0; i < length; i++) {
        sprintf(end, "%x,", (unsigned)(unsigned short)string[i]);
        end += strlen(end);
    }
    bool result = Put_String(section, entry, buffer);
    free(buffer);
    return result;
}

// game.exe 0x0050EDF0 (RA2): the reverse of Put_UnicodeString: the value
// (trimmed) split at ',', each piece read with "%x" into one character,
// at most `length` of them; `defvalue` when the entry is missing or
// empty. Returns the string's length. Port: one character less, so the
// terminator stays inside `buffer` (the exe writes it after `length`).
int INIClass::Get_UnicodeString(char const *section, char const *entry, wchar_t const *defvalue,
                                wchar_t *buffer, int length)
{
    if (buffer == 0 || length < 1 || section == 0 || entry == 0) {
        return 0;
    }
    static char value[0x5000];
    value[0] = '\0';
    INIEntry *entryptr = Find_Entry(section, entry);
    if (entryptr != 0 && entryptr->Value != 0) {
        strncpy(value, entryptr->Value, sizeof(value));
        value[sizeof(value) - 1] = '\0';
        strtrim(value);
    }
    int count = 0;
    if (value[0] == '\0') {
        while (defvalue != 0 && count < length - 1 && defvalue[count] != 0) {
            buffer[count] = defvalue[count];
            count++;
        }
        buffer[count] = 0;
        return count;
    }
    for (char *token = strtok(value, ","); token != 0 && count < length - 1; token = strtok(0, ",")) {
        unsigned character = 0;
        sscanf(token, "%x", &character);
        buffer[count++] = (wchar_t)(unsigned short)character;
    }
    buffer[count] = 0;
    return count;
}

// game.exe 0x0050D6E0
bool INIClass::Put_Int(char const *section, char const *entry, int number, int format)
{
    char buffer[0x200];
    switch (format) {
    case INIINTEGER_AS_HEX:
        sprintf(buffer, "%Xh", number);
        break;
    case INIINTEGER_AS_MOTOROLA_HEX:
        sprintf(buffer, "$%X", number);
        break;
    default:
        sprintf(buffer, "%d", number);
        break;
    }
    return Put_String(section, entry, buffer);
}

// game.exe 0x0050D7F0
int INIClass::Get_Int(char const *section, char const *entry, int defvalue)
{
    if (section == 0 || entry == 0) {
        return defvalue;
    }
    INIEntry *entryptr = Find_Entry(section, entry);
    if (entryptr == 0 || entryptr->Value == 0) {
        return defvalue;
    }
    char const *value = entryptr->Value;
    if (value[0] == '$') {
        sscanf(value, "$%x", (unsigned int *)&defvalue);
        return defvalue;
    }
    if (tolower((unsigned char)value[strlen(value) - 1]) == 'h') {
        sscanf(value, "%xh", (unsigned int *)&defvalue);
        return defvalue;
    }
    return atoi(value);
}

// game.exe 0x0050F380
bool INIClass::Put_Bool(char const *section, char const *entry, bool value)
{
    return Put_String(section, entry, value ? "yes" : "no");
}

// game.exe 0x0050F410
// game.exe 0x0050F670
void INIClass::Get_Point2D(char const *section, char const *entry, int value[2], int const defvalue[2])
{
    int result[2] = {defvalue[0], defvalue[1]};
    char buffer[0x40];
    if (Get_String(section, entry, "", buffer, sizeof(buffer)) > 0)
        sscanf(buffer, "%d,%d", &result[0], &result[1]);
    value[0] = result[0];
    value[1] = result[1];
}

// game.exe 0x0050FA40
void INIClass::Get_Point3D(char const *section, char const *entry, int value[3], int const defvalue[3])
{
    int result[3] = {defvalue[0], defvalue[1], defvalue[2]};
    char buffer[0x40];
    if (Get_String(section, entry, "", buffer, sizeof(buffer)) > 0)
        sscanf(buffer, "%d,%d,%d", &result[0], &result[1], &result[2]);
    value[0] = result[0];
    value[1] = result[1];
    value[2] = result[2];
}

bool INIClass::Get_Bool(char const *section, char const *entry, bool defvalue)
{
    if (section == 0 || entry == 0) {
        return defvalue;
    }
    INIEntry *entryptr = Find_Entry(section, entry);
    if (entryptr != 0 && entryptr->Value != 0) {
        switch (toupper((unsigned char)entryptr->Value[0])) {
        case '0':
        case 'F':
        case 'N':
            return false;
        case '1':
        case 'T':
        case 'Y':
            return true;
        default:
            break;
        }
    }
    return defvalue;
}

// game.exe 0x0050E540
bool INIClass::Put_Double(char const *section, char const *entry, double number)
{
    char buffer[0x200];
    sprintf(buffer, "%f", number);
    return Put_String(section, entry, buffer);
}

// game.exe 0x0050DD50
Rect INIClass::Get_Rect(char const *section, char const *entry, Rect const &defvalue)
{
    if (section == 0 || entry == 0) {
        return defvalue;
    }
    char const *value = "0,0,0,0";
    INIEntry *entryptr = Find_Entry(section, entry);
    if (entryptr != 0 && entryptr->Value != 0) {
        value = entryptr->Value;
    }
    char buffer[64];
    strncpy(buffer, value, sizeof(buffer));
    buffer[sizeof(buffer) - 1] = 0;
    strtrim(buffer);
    Rect rect = defvalue;
    if (buffer[0] != 0) {
        sscanf(buffer, "%d,%d,%d,%d", &rect.X, &rect.Y, &rect.Width, &rect.Height);
    }
    return rect;
}

// game.exe 0x0050E3A0
double INIClass::Get_Double(char const *section, char const *entry, double defvalue)
{
    if (section == 0 || entry == 0) {
        return defvalue;
    }
    WWInt32 section_id = Text_ID(section);
    INISection *secptr = SectionIndex.Fetch_Index(section_id);
    if (secptr == 0) {
        return defvalue;
    }
    INIEntry *entryptr = secptr->Find_Entry(entry);
    if (entryptr == 0 || entryptr->Value == 0) {
        return defvalue;
    }
    // The float that sscanf fills shares its stack slot with the section
    // ID: an unparsable value yields that bit pattern (game.exe quirk).
    float result;
    WWUInt32 bits = (WWUInt32)section_id;
    memcpy(&result, &bits, sizeof(result));
    sscanf(entryptr->Value, "%f", &result);
    double value = (double)result;
    if (strchr(entryptr->Value, '%') != 0) {
        value *= 0.01;
    }
    return value;
}

// game.exe 0x0050CFC0
bool INIClass::Put_UUBlock(char const *section, void const *block, int len)
{
    if (section == 0 || block == 0 || len < 1) {
        return false;
    }
    Clear(section);

    // Base64Straw(ENCODE) over a BufferStraw, read 70 characters at a time:
    // the same as encoding the whole block and cutting it into lines.
    int encoded_size = ((len + 2) / 3) * 4;
    char *encoded = new char[encoded_size + 1];
    int encoded_len = Base64_Encode(block, len, encoded, encoded_size);
    int counter = 1;
    for (int pos = 0; pos < encoded_len; pos += 70) {
        char line[71];
        int count = encoded_len - pos;
        if (count > 70) {
            count = 70;
        }
        memcpy(line, encoded + pos, (size_t)count);
        line[count] = '\0';
        char name[36];
        sprintf(name, "%d", counter++);
        Put_String(section, name, line);
    }
    delete[] encoded;
    return true;
}

// game.exe 0x0050D0F0
int INIClass::Get_UUBlock(char const *section, void *block, int len)
{
    if (section == 0) {
        return 0;
    }
    Base64Pipe b64pipe(Base64Pipe::DECODE);
    BufferPipe bpipe(block, len);
    b64pipe.Put_To(&bpipe);

    int total = 0;
    int count = Entry_Count(section);
    for (int index = 0; index < count; index++) {
        char buffer[128];
        int length = Get_String(section, Get_Entry(section, index), "=", buffer, sizeof(buffer));
        total += b64pipe.Put(buffer, length);
    }
    total += b64pipe.Flush();
    return total;
}

// game.exe 0x00510370
PKey INIClass::Get_PKey(bool fast)
{
    PKey key;
    unsigned char buffer[0x200];
    memset(buffer, 0, sizeof(buffer));
    if (fast) {
        // DER INTEGER 65537 (PKey::Fast_Exponent).
        buffer[0] = 0x02;
        buffer[1] = 0x03;
        buffer[2] = 0x01;
        buffer[3] = 0x00;
        buffer[4] = 0x01;
    } else {
        Get_UUBlock("PrivateKey", buffer, sizeof(buffer));
    }
    key.Decode_Exponent(buffer);
    Get_UUBlock("PublicKey", buffer, sizeof(buffer));
    key.Decode_Modulus(buffer);
    return key;
}
