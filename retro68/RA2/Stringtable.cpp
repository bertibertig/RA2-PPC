// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The CSF string table of game.exe 1.006 (Stringtable.h; source file name
// inferred). The file is read field by field through CCFileClass; every
// little-endian integer and UTF-16 character is assembled from its bytes.
//
// Not ported yet: the text table ("ra2.str", read with fopen when the CSF
// is missing and AllowText is set; 0x006F9790 with the line parser
// 0x006F92A0 and the word reversal 0x006F9D50). A retail install always
// has RA2.CSF; without it LoadFile fails as the exe does without both.

#include "Stringtable.h"

#include <stdio.h>
#include <string.h>

#include "Ccfile.h"
#include "Wwendian.h"
#include "Wwqsort.h"
#include "ra2_platform.h"

int StringTable::MaxLabelLen;
char const *StringTable::FileName;
int StringTable::LabelCount;
int StringTable::ValueCount;
CSFLabelClass *StringTable::Labels;
wchar_t **StringTable::Values;
char **StringTable::ExtraValues;
int StringTable::IsLoaded;
int StringTable::Reverse;
int StringTable::AllowText = 1;
unsigned StringTable::Language = 10;

namespace {

// The "MISSING" strings LoadString hands out (0x00AD0454) and a second
// list Unload frees that nothing in the exe fills (0x00AD0458). Each node
// is 0x208 bytes in the exe: the link and 258 characters.
struct MissingNode
{
    MissingNode *Next;
    wchar_t Text[258];
};
MissingNode *MissingList;
MissingNode *UnusedList;

// The exe's static read buffers: label names 0x00ACF410 (0x1000 bytes),
// string text 0x00AC93FC (0x6014 bytes), the CSF name 0x00AC5388. The
// exe reads without bounds; the port reads at most the buffer and skips
// the rest of an oversized field.
char NameBuffer[0x1000];
wchar_t TextBuffer[0x6014 / 2];
char CSFName[260];

// The language table at 0x007F8CF0 (id, name, two- and one-letter codes;
// only the name is used here, for the log).
struct LanguageEntry
{
    unsigned ID;
    char const *Name;
};
LanguageEntry const Languages[] = {
    {0, "US"}, {1, "UK"}, {2, "German"}, {3, "French"}, {4, "Spanish"},
    {5, "Italian"}, {6, "Japanese"}, {7, "Jabberwockie"}, {8, "Korean"},
    {9, "Chinese"}, {10, "Unknown"},
};

WWUInt32 const TAG_FSC = 0x43534620;   // " FSC"
WWUInt32 const TAG_LBL = 0x4C424C20;   // " LBL"
WWUInt32 const TAG_RTS = 0x53545220;   // " RTS"
WWUInt32 const TAG_WRTS = 0x53545257;  // "WRTS"

// _strcmpi of the exe's C runtime (0x00781F20) in the "C" locale: bytes
// compared unsigned after 'A'..'Z' are lowered; the result is -1, 0 or 1.
int Compare_Names(char const *left, char const *right)
{
    for (;;) {
        unsigned char a = (unsigned char)*left++;
        unsigned char b = (unsigned char)*right++;
        if (a >= 'A' && a <= 'Z') a = (unsigned char)(a + 0x20);
        if (b >= 'A' && b <= 'Z') b = (unsigned char)(b + 0x20);
        if (a != b) return a < b ? -1 : 1;
        if (a == 0) return 0;
    }
}

int Compare_Labels(void const *left, void const *right)
{
    return Compare_Names((char const *)left, (char const *)right);
}

// bsearch of the exe's C runtime (0x00782025), reproduced step by step:
// with duplicate keys (RA2.CSF has three labels twice, differing only in
// case) the probe order decides which one is found.
void *CRT_bsearch(void const *key, void const *base, size_t num, size_t width,
                  int (*compare)(void const *, void const *))
{
    char const *lo = (char const *)base;
    char const *hi = lo + (num - 1) * width;
    while (lo <= hi) {
        size_t half = num / 2;
        if (half != 0) {
            char const *mid = lo + ((num & 1) ? half : half - 1) * width;
            int result = compare(key, mid);
            if (result == 0) return (void *)mid;
            if (result < 0) {
                hi = mid - width;
                num = (num & 1) ? half : half - 1;
            } else {
                lo = mid + width;
                num = half;
            }
        } else {
            if (num == 0) break;
            return compare(key, lo) == 0 ? (void *)lo : 0;
        }
    }
    return 0;
}

// Reads a little-endian 32-bit field; 0 when the file ends (the exe reads
// into an uninitialised local and only checks the count where shown).
long Read_LE32(CCFileClass &file, WWUInt32 &value)
{
    unsigned char bytes[4] = {0, 0, 0, 0};
    long got = file.Read(bytes, 4);
    value = WW_Get_LE32(bytes);
    return got;
}

// Reads 'length' bytes of a field into a buffer of 'capacity' bytes and
// skips what does not fit.
void Read_Field(CCFileClass &file, void *buffer, long length, long capacity)
{
    long take = length < capacity ? length : capacity;
    if (take > 0) file.Read(buffer, take);
    if (length > take) file.Seek(length - take, SEEK_CUR);
}

// The string clean-up of the CSF reader: runs of spaces become one space,
// spaces at the start of a line (after a newline or tab) and before a
// newline, tab or the end are dropped.
void Collapse_Spaces(wchar_t *text)
{
    wchar_t *out = text;
    wchar_t last = 0;
    bool linestart = true;
    for (wchar_t const *in = text; *in != 0; ++in) {
        wchar_t ch = *in;
        if (ch == L' ') {
            if (last != L' ' && !linestart) {
                *out++ = ch;
                linestart = false;
                last = ch;
            }
        } else if (ch == L'\n' || ch == L'\t') {
            if (last == L' ') --out;
            *out++ = ch;
            linestart = true;
            last = ch;
        } else {
            *out++ = ch;
            linestart = false;
            last = ch;
        }
    }
    if (last == L' ') --out;
    *out = 0;
}

size_t Wide_Length(wchar_t const *text)
{
    size_t length = 0;
    while (text[length] != 0) ++length;
    return length;
}

} // namespace

// game.exe 0x006F8E30
bool StringTable::LoadFile(char const *filename)
{
    if (IsLoaded) return true;
    IsLoaded = 1;
    MaxLabelLen = 0;
    FileName = filename;
    if (filename == 0 || *filename == '\0') return false;

    // "ra2.str" -> "ra2.csf": cut at the first '.', append ".csf".
    strncpy(CSFName, filename, sizeof(CSFName) - 5);
    CSFName[sizeof(CSFName) - 5] = '\0';
    char *dot = strchr(CSFName, '.');
    if (dot != 0) *dot = '\0';
    strcat(CSFName, ".csf");

    bool csf = false;
    {
        CCFileClass file(CSFName);
        if (file.Is_Available() && file.Open(READ)) {
            unsigned char header[0x18];
            if (file.Read(header, sizeof(header)) == (long)sizeof(header) &&
                WW_Get_LE32(header) == TAG_FSC) {
                LabelCount = (int)WW_Get_LE32(header + 8);
                ValueCount = (int)WW_Get_LE32(header + 12);
                csf = true;
                // Version 1 files carry no language.
                Language = (int)WW_Get_LE32(header + 4) < 2 ? 0 : WW_Get_LE32(header + 20);
            }
        }
    }
    if (!csf) {
        if (!AllowText) return false;
        // The exe now reads the text table with fopen (one label per
        // "END"-terminated block, the values in quotes): first a pass that
        // counts labels (+500) and values (+1000), then 0x006F9790.
        RA2Log("unported: StringTable text table \"%s\"", filename);
        return false;
    }

    if (ValueCount == 0 || LabelCount == 0 || LabelCount < 0 || ValueCount < 0) return false;
    Labels = new CSFLabelClass[LabelCount];
    memset(Labels, 0, sizeof(CSFLabelClass) * LabelCount);
    Values = new wchar_t *[ValueCount];
    memset(Values, 0, sizeof(wchar_t *) * ValueCount);
    ExtraValues = new char *[ValueCount];
    memset(ExtraValues, 0, sizeof(char *) * ValueCount);

    // The exe ignores the reader's result: a truncated file leaves the rest
    // of the table empty.
    Read_CSF(CSFName);

    WW_qsort(Labels, (size_t)LabelCount, sizeof(CSFLabelClass), Compare_Labels);
    RA2Log("MaxLabelLen = %d", MaxLabelLen);
    char const *name = "unknown";
    for (LanguageEntry const *entry = Languages; entry->ID != 10; ++entry) {
        if (entry->ID == Language) {
            name = entry->Name;
            break;
        }
    }
    RA2Log("Language: %s", name);

    // The exe then refreshes two string copies made before a reload:
    // Session.CPP 0x0066EAA0 (the TXT_CWAIT_STAR* wait messages of the
    // session at 0x00A3D298) and MapGen.cpp 0x00576FE0 (a name copied into
    // the object at 0x00A6FD68). Neither exists yet.
    RA2Log("unported: StringTable refresh of Session and MapGen strings");
    return true;
}

// game.exe 0x006F9400 (inferred name)
bool StringTable::Read_CSF(char const *filename)
{
    CCFileClass file(filename);
    unsigned char header[0x18];
    if (!file.Is_Available() || !file.Open(READ) ||
        file.Read(header, sizeof(header)) != (long)sizeof(header)) {
        return false;
    }

    int value = 0;
    int label = 0;
    WWUInt32 tag;
    if (Read_LE32(file, tag) != 4) return true;
    do {
        if (tag != TAG_LBL) return false;
        WWUInt32 count;
        WWUInt32 length;
        Read_LE32(file, count);
        Read_LE32(file, length);
        long namelen = (long)length;
        if (namelen > (long)sizeof(NameBuffer) - 1) namelen = (long)sizeof(NameBuffer) - 1;
        Read_Field(file, NameBuffer, (long)length, namelen);
        NameBuffer[namelen] = '\0';

        // The exe strcpy's the name into the 0x20-byte field; RA2.CSF's
        // longest label has 31 characters.
        CSFLabelClass *entry = label < LabelCount ? &Labels[label] : 0;
        if (entry != 0) {
            strncpy(entry->Name, NameBuffer, sizeof(entry->Name) - 1);
            entry->Name[sizeof(entry->Name) - 1] = '\0';
        }
        if (MaxLabelLen < (int)length) MaxLabelLen = (int)length;
        if (entry != 0) {
            entry->FirstValue = value;
            entry->NumValues = (int)count;
        }

        for (int index = 0; index < (int)count; ++index) {
            Read_LE32(file, tag);
            if (tag != TAG_RTS && tag != TAG_WRTS) return false;

            // UTF-16LE with every byte inverted; inverting stops at a raw
            // 0 (the exe inverts in place up to the first 0 word).
            WWUInt32 chars;
            Read_LE32(file, chars);
            long capacity = (long)(sizeof(TextBuffer) / sizeof(TextBuffer[0])) - 1;
            long take = (long)chars < capacity ? (long)chars : capacity;
            unsigned char *raw = (unsigned char *)TextBuffer;
            Read_Field(file, raw, (long)chars * 2, take * 2);
            // Assemble the words from the back so the in-place conversion
            // never overwrites bytes it still needs.
            for (long i = take - 1; i >= 0; --i) {
                TextBuffer[i] = (wchar_t)WW_Get_LE16(raw + 2 * i);
            }
            TextBuffer[take] = 0;
            for (wchar_t *p = TextBuffer; *p != 0; ++p) {
                *p = (wchar_t)~*p;
            }
            Collapse_Spaces(TextBuffer);

            int slot = value + index;
            bool keep = slot >= 0 && slot < ValueCount;
            if (keep) {
                size_t textlen = Wide_Length(TextBuffer);
                Values[slot] = new wchar_t[textlen + 1];
                memcpy(Values[slot], TextBuffer, (textlen + 1) * sizeof(wchar_t));
            }

            if (tag == TAG_WRTS) {
                WWUInt32 extralen;
                Read_LE32(file, extralen);
                long elen = (long)extralen;
                if (elen > (long)sizeof(NameBuffer) - 1) elen = (long)sizeof(NameBuffer) - 1;
                Read_Field(file, NameBuffer, (long)extralen, elen);
                NameBuffer[elen] = '\0';
                if (extralen != 0 && keep) {
                    ExtraValues[slot] = new char[strlen(NameBuffer) + 1];
                    strcpy(ExtraValues[slot], NameBuffer);
                }
            }
        }
        ++label;
        value += (int)count;
    } while (Read_LE32(file, tag) == 4);
    return true;
}

// game.exe 0x006F9D90
void StringTable::Unload(void)
{
    while (UnusedList != 0) {
        MissingNode *node = UnusedList;
        UnusedList = node->Next;
        delete node;
    }
    if (Values != 0) {
        for (int i = 0; i < ValueCount; ++i) {
            delete[] Values[i];
        }
        delete[] Values;
        Values = 0;
    }
    if (ExtraValues != 0) {
        for (int i = 0; i < ValueCount; ++i) {
            delete[] ExtraValues[i];
        }
        delete[] ExtraValues;
        ExtraValues = 0;
    }
    if (Labels != 0) {
        delete[] Labels;
        Labels = 0;
    }
    while (MissingList != 0) {
        MissingNode *node = MissingList;
        MissingList = node->Next;
        delete node;
    }
    IsLoaded = 0;
}

// game.exe 0x006F9EC0
wchar_t const *StringTable::LoadString(char const *label, char **extra, char const *file, int line)
{
    static wchar_t const Fatal[] = L"***FATAL*** String Manager failed to initilaized properly";

    if (extra != 0) *extra = 0;
    if (Labels == 0) return Fatal;

    CSFLabelClass const *entry = (CSFLabelClass const *)CRT_bsearch(
        label, Labels, (size_t)LabelCount, sizeof(CSFLabelClass), Compare_Labels);
    if (entry == 0) {
        // swprintf(L"MISSING:'%hs'", label): the narrow label widened byte
        // by byte (the "C" locale), cut to the node's 258 characters.
        MissingNode *node = new MissingNode;
        static char const prefix[] = "MISSING:'";
        size_t out = 0;
        size_t const limit = sizeof(node->Text) / sizeof(node->Text[0]) - 2;
        for (char const *p = prefix; *p != 0 && out < limit; ++p) {
            node->Text[out++] = (wchar_t)(unsigned char)*p;
        }
        for (char const *p = label; *p != 0 && out < limit; ++p) {
            node->Text[out++] = (wchar_t)(unsigned char)*p;
        }
        node->Text[out++] = L'\'';
        node->Text[out] = 0;
        RA2Log("***NO_STRING*** '%s' -> file:%s line:%d", label, file != 0 ? file : "", line);
        node->Next = MissingList;
        MissingList = node;
        return node->Text;
    }
    if (extra != 0) *extra = ExtraValues[entry->FirstValue];
    return Values[entry->FirstValue];
}

// game.exe 0x006F9FB0
void StringTable::Set_Reverse(int reverse)
{
    if (Reverse != reverse) {
        Unload();
        Reverse = reverse;
        LoadFile(FileName);
    }
}

// game.exe 0x006F9FE0
void StringTable::Set_Allow_Text(int allow)
{
    if (AllowText != allow) {
        Unload();
        AllowText = allow;
        LoadFile(FileName);
    }
}

// WideCharToMultiByte(CP_ACP, ...) stand-in until the platform layer has
// it: the inverse of its MultiByteToWideChar (Latin-1), '?' for the rest.
static void Wide_To_ANSI(wchar_t const *text, char *out, int size)
{
    int i = 0;
    if (text != 0) {
        for (; text[i] != 0 && i < size - 1; ++i) {
            unsigned ch = (unsigned)(unsigned short)text[i];
            out[i] = (char)(ch < 0x100 ? ch : '?');
        }
    }
    out[i] = '\0';
}

// game.exe 0x006FA040 (inferred name)
int Wide_Message_Box(HWND window, wchar_t const *text, wchar_t const *caption, UINT type)
{
    static char textbuf[0x1400];
    static char captionbuf[0x800];
    Wide_To_ANSI(text, textbuf, (int)sizeof(textbuf));
    Wide_To_ANSI(caption, captionbuf, (int)sizeof(captionbuf));
    return MessageBoxA(window, textbuf, captionbuf, type);
}
