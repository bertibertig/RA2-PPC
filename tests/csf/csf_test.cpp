// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Host test of the reconstructed CSF string table (tests/csf/run.sh):
// mounts LANGUAGE.MIX as WinMain does, loads "ra2.str" (RA2.CSF) through
// StringTable::LoadFile and prints counts, SHA-1 digests over the whole
// table and a handful of short strings (UTF-8) for compare.py to check
// against an independent Python parse of the user's RA2.CSF.
//
//   csf_test GAME_EXE LABEL...    (RA2_ROOT = the install directory)

#include "Mixfile.h"
#include "Ini.h"
#include "Pk.h"
#include "Ramfile.h"
#include "Sha.h"
#include "Stringtable.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void Hex(unsigned char const *digest, char *out)
{
    for (int i = 0; i < 20; i++) sprintf(out + 2 * i, "%02x", digest[i]);
}

// UTF-16 (16-bit wchar_t) to UTF-8.
static void To_UTF8(wchar_t const *text, char *out, size_t size)
{
    size_t n = 0;
    for (size_t i = 0; text[i] != 0 && n + 5 < size; i++) {
        unsigned c = (unsigned short)text[i];
        if (c >= 0xD800 && c < 0xDC00 && text[i + 1] >= 0xDC00 && text[i + 1] < 0xE000) {
            c = 0x10000 + ((c - 0xD800) << 10) + ((unsigned short)text[i + 1] - 0xDC00);
            i++;
        }
        if (c < 0x80) {
            out[n++] = (char)c;
        } else if (c < 0x800) {
            out[n++] = (char)(0xC0 | (c >> 6));
            out[n++] = (char)(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            out[n++] = (char)(0xE0 | (c >> 12));
            out[n++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[n++] = (char)(0x80 | (c & 0x3F));
        } else {
            out[n++] = (char)(0xF0 | (c >> 18));
            out[n++] = (char)(0x80 | ((c >> 12) & 0x3F));
            out[n++] = (char)(0x80 | ((c >> 6) & 0x3F));
            out[n++] = (char)(0x80 | (c & 0x3F));
        }
    }
    out[n] = '\0';
}

static char Utf8[0x10000];

// The public key, as tests/wwlib/wwlib_test.cpp loads it (the "[PublicKey]"
// INI text embedded in the user's game.exe, read at run time).
static bool Load_Key(char const *exe, PKey &key)
{
    FILE *f = fopen(exe, "rb");
    if (f == 0) return false;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *image = (char *)malloc((size_t)len + 1);
    if (fread(image, 1, (size_t)len, f) != (size_t)len) {
        fclose(f);
        free(image);
        return false;
    }
    fclose(f);
    image[len] = '\0';
    char *start = 0;
    for (long i = 0; i + 12 < len; i++) {
        if (memcmp(image + i, "[PublicKey]\n", 12) == 0) {
            start = image + i;
            break;
        }
    }
    if (start == 0) {
        free(image);
        return false;
    }
    RAMFileClass ram(start, (int)strlen(start));
    INIClass ini;
    ini.Load(ram, false);
    key = ini.Get_PKey(true);
    free(image);
    return true;
}

static void Print_Lookup(char const *label)
{
    char *extra = (char *)1;
    wchar_t const *text = StringTable::LoadString(label, &extra, "csf_test.cpp", __LINE__);
    To_UTF8(text, Utf8, sizeof(Utf8));
    // Newlines and tabs printed as \n and \t (one line per lookup).
    static char line[sizeof(Utf8) * 2];
    char *out = line;
    for (char const *p = Utf8; *p; p++) {
        if (*p == '\n') { *out++ = '\\'; *out++ = 'n'; }
        else if (*p == '\t') { *out++ = '\\'; *out++ = 't'; }
        else *out++ = *p;
    }
    *out = '\0';
    printf("STR %s extra=%s text=%s\n", label, extra ? extra : "-", line);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: csf_test GAME_EXE LABEL...\n");
        return 2;
    }

    // Before the load: the FATAL text, extra cleared.
    char *extra = (char *)1;
    To_UTF8(StringTable::LoadString("TXT_COPYRIGHT", &extra), Utf8, sizeof(Utf8));
    printf("BEFORE extra=%s text=%s\n", extra ? "set" : "0", Utf8);

    PKey key;
    if (!Load_Key(argv[1], key)) {
        printf("KEY missing\n");
        return 1;
    }
    new MixFileClass("LANGUAGE.MIX", &key);  // WinMain 0x0068E280

    bool ok = StringTable::LoadFile("ra2.str");
    printf("LOAD %d labels=%d values=%d maxlabel=%d language=%u loaded=%d\n", ok ? 1 : 0,
           StringTable::LabelCount, StringTable::ValueCount, StringTable::MaxLabelLen,
           StringTable::Language, StringTable::Is_Loaded());
    printf("RELOAD %d\n", StringTable::LoadFile("ra2.str") ? 1 : 0);
    if (!ok) return 1;

    // Every value in file order: "index\ttext\textra\n".
    SHAEngine values;
    for (int i = 0; i < StringTable::ValueCount; i++) {
        char line[64];
        To_UTF8(StringTable::Values[i] ? StringTable::Values[i] : L"", Utf8, sizeof(Utf8));
        sprintf(line, "%d\t", i);
        values.Hash(line, (long)strlen(line));
        values.Hash(Utf8, (long)strlen(Utf8));
        char const *ex = StringTable::ExtraValues[i] ? StringTable::ExtraValues[i] : "";
        values.Hash("\t", 1);
        values.Hash(ex, (long)strlen(ex));
        values.Hash("\n", 1);
    }
    // The sorted label table, names lowered: "name\n".
    SHAEngine names;
    for (int i = 0; i < StringTable::LabelCount; i++) {
        char lower[0x20];
        strcpy(lower, StringTable::Labels[i].Name);
        for (char *p = lower; *p; p++) {
            if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + 0x20);
        }
        names.Hash(lower, (long)strlen(lower));
        names.Hash("\n", 1);
    }
    // Every label looked up by its own name: found its own value, or
    // (duplicate names) another entry with the same name.
    int own = 0, other = 0, missing = 0;
    for (int i = 0; i < StringTable::LabelCount; i++) {
        CSFLabelClass const &label = StringTable::Labels[i];
        wchar_t const *text = StringTable::LoadString(label.Name);
        if (text == StringTable::Values[label.FirstValue]) {
            own++;
        } else {
            int found = -1;
            for (int j = 0; j < StringTable::LabelCount; j++) {
                if (StringTable::Values[StringTable::Labels[j].FirstValue] == text) found = j;
            }
            if (found < 0) {
                missing++;
            } else {
                other++;
                printf("DUP %s value=%d -> %s value=%d\n", label.Name, label.FirstValue,
                       StringTable::Labels[found].Name, StringTable::Labels[found].FirstValue);
            }
        }
    }
    // Which value each label's own name finds, in file order ("value
    // found\n"; oracle_compare.py runs the exe's qsort and bsearch).
    SHAEngine map;
    for (int v = 0; v < StringTable::ValueCount; v++) {
        for (int i = 0; i < StringTable::LabelCount; i++) {
            CSFLabelClass const &label = StringTable::Labels[i];
            if (label.FirstValue != v || label.NumValues == 0) continue;
            wchar_t const *text = StringTable::LoadString(label.Name);
            int found = -1;
            for (int j = 0; j < StringTable::ValueCount; j++) {
                if (StringTable::Values[j] == text) found = j;
            }
            char line[32];
            sprintf(line, "%d %d\n", v, found);
            map.Hash(line, (long)strlen(line));
        }
    }
    unsigned char digest[20];
    char hex[41];
    map.Result(digest);
    Hex(digest, hex);
    printf("MAP %s\n", hex);
    values.Result(digest);
    Hex(digest, hex);
    printf("VALUES %s\n", hex);
    names.Result(digest);
    Hex(digest, hex);
    printf("NAMES %s\n", hex);
    printf("LOOKUP own=%d dup=%d missing=%d\n", own, other, missing);

    for (int i = 2; i < argc; i++) Print_Lookup(argv[i]);

    int result = Wide_Message_Box(0, L"Text \x00e4\x00f6\x00fc \x20ac", L"Caption", 0x10);
    printf("MSGBOX result=%d\n", result);

    StringTable::Unload();
    printf("UNLOAD loaded=%d labels=%s\n", StringTable::Is_Loaded(), StringTable::Labels ? "set" : "0");
    To_UTF8(StringTable::LoadString("TXT_COPYRIGHT"), Utf8, sizeof(Utf8));
    printf("AFTER text=%s\n", Utf8);
    return 0;
}
