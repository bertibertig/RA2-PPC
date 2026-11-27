// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Host test of the reconstructed WWLib (tests/wwlib/run.sh): loads the
// public key the way WinMain does, opens LANGUAGE.MIX, RA2.MIX and the
// nested LOCAL.MIX through MixFileClass, reads RULES.INI through
// CCFileClass + INIClass, and prints only counts, IDs, sizes, SHA-1s and
// a few [General] values for compare.py to check against tools/ra2_mix.py.
// Never prints game content.
//
//   wwlib_test GAME_EXE NAME...    (RA2_ROOT = the install directory)

#include "Ccfile.h"
#include "Crc.h"
#include "Ini.h"
#include "Mixfile.h"
#include "Pk.h"
#include "Ramfile.h"
#include "Sha.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void Hex(unsigned char const *digest, char *out)
{
    for (int i = 0; i < 20; i++) {
        sprintf(out + 2 * i, "%02x", digest[i]);
    }
}

static int Compare_Blocks(void const *a, void const *b)
{
    unsigned long ia = (unsigned long)((MixFileClass::SubBlock const *)a)->CRC;
    unsigned long ib = (unsigned long)((MixFileClass::SubBlock const *)b)->CRC;
    return ia < ib ? -1 : (ia > ib ? 1 : 0);
}

// "LIST name count datastart-relative digest": SHA-1 over "%08X %ld %ld\n"
// of the index sorted by unsigned ID.
static void Print_List(char const *label, char const *filename)
{
    MixFileClass *mix = MixFileClass::Finder(filename);
    if (mix == 0) {
        printf("LIST %s missing\n", label);
        return;
    }
    MixFileClass::SubBlock *blocks = new MixFileClass::SubBlock[mix->Count > 0 ? mix->Count : 1];
    memcpy(blocks, mix->HeaderBuffer, sizeof(MixFileClass::SubBlock) * mix->Count);
    qsort(blocks, (size_t)mix->Count, sizeof(blocks[0]), Compare_Blocks);
    SHAEngine sha;
    for (int i = 0; i < mix->Count; i++) {
        char line[64];
        sprintf(line, "%08lX %ld %ld\n", (unsigned long)blocks[i].CRC & 0xFFFFFFFFUL,
                blocks[i].Offset, blocks[i].Size);
        sha.Hash(line, (long)strlen(line));
    }
    delete[] blocks;
    unsigned char digest[20];
    char hex[41];
    sha.Result(digest);
    Hex(digest, hex);
    printf("LIST %s %d %s %s %s\n", label, mix->Count, mix->IsEncrypted ? "enc" : "plain",
           mix->IsDigest ? "digest" : "nodigest", hex);
}

// "FILE id size sha1 resident" through CCFileClass (MIX lookup first).
static void Print_File(char const *name)
{
    char upper[260];
    strncpy(upper, name, sizeof(upper) - 1);
    upper[sizeof(upper) - 1] = '\0';
    for (char *p = upper; *p; p++) {
        if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);
    }
    WWUInt32 id = (WWUInt32)WW_String_CRC(upper, (int)strlen(upper));
    CCFileClass file(name);
    if (!file.Is_Available()) {
        printf("FILE %08lX missing\n", (unsigned long)id);
        return;
    }
    long size = file.Size();
    file.Open(READ);
    SHAEngine sha;
    char chunk[4096];
    long total = 0;
    for (;;) {
        long got = file.Read(chunk, sizeof(chunk));
        if (got <= 0) break;
        sha.Hash(chunk, got);
        total += got;
    }
    bool resident = file.Is_Resident();
    file.Close();
    unsigned char digest[20];
    char hex[41];
    sha.Result(digest);
    Hex(digest, hex);
    printf("FILE %08lX %ld %ld %s %s\n", (unsigned long)id, size, total, hex,
           resident ? "ram" : "disk");
}

// The public key: WinMain loads the "[PublicKey]" INI text embedded in
// game.exe through a RAMFileClass and takes Get_PKey(true). The text is
// read from the user's game.exe at run time (never stored in the repo).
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
    int textlen = (int)strlen(start);
    RAMFileClass ram(start, textlen);
    INIClass ini;
    ini.Load(ram, false);
    key = ini.Get_PKey(true);
    printf("KEY sections=%d entries=%d\n", ini.Section_Count(), ini.Entry_Count("PublicKey"));
    free(image);
    return true;
}

static void Print_Rules(char const *tag)
{
    CCFileClass file("RULES.INI");
    INIClass ini;
    int result = ini.Load(file, false);
    printf("RULES %s load=%d sections=%d general=%d\n", tag, result, ini.Section_Count(),
           ini.Entry_Count("General"));
    // A few [General] values (numbers only).
    static char const *const ints[] = {"MaximumQueuedObjects", "RefundPercent", "RepairPercent",
                                       "BuildSpeed", "Money", 0};
    for (int i = 0; ints[i] != 0; i++) {
        char buffer[128];
        int len = ini.Get_String("General", ints[i], "", buffer, sizeof(buffer));
        printf("GENERAL %s present=%d int=%d double=%.6f len=%d\n", ints[i],
               ini.Is_Present("General", ints[i]) ? 1 : 0, ini.Get_Int("General", ints[i], -12345),
               ini.Get_Double("General", ints[i], -1.0), len);
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: wwlib_test GAME_EXE NAME...\n");
        return 2;
    }
    PKey key;
    if (!Load_Key(argv[1], key)) {
        printf("KEY missing\n");
        return 1;
    }

    // Init_Bootstrap_Mixfiles order (0x00515C90): LANGUAGE.MIX was opened in
    // WinMain, then RA2.MIX, then LOCAL.MIX (found inside RA2.MIX).
    new MixFileClass("LANGUAGE.MIX", &key);
    new MixFileClass("RA2.MIX", &key);
    new MixFileClass("LOCAL.MIX", &key);
    Print_List("language.mix", "LANGUAGE.MIX");
    Print_List("ra2.mix", "RA2.MIX");
    Print_List("local.mix", "LOCAL.MIX");

    Print_Rules("disk");
    for (int i = 2; i < argc; i++) {
        Print_File(argv[i]);
    }

    // Cached archive: the same reads from memory.
    bool cached = MixFileClass::Cache("LOCAL.MIX");
    printf("CACHE local.mix %d\n", cached ? 1 : 0);
    Print_Rules("ram");
    for (int i = 2; i < argc; i++) {
        Print_File(argv[i]);
    }
    MixFileClass::Free("LOCAL.MIX");
    return 0;
}
