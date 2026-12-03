/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: the read side of OLE structured storage the exe uses (its save
 * games are compound files: StgOpenStorage, IStorage::OpenStream, the
 * "\005SummaryInformation" property set). No COM: RA2StgReadStream
 * (win32.h) reads one named stream of a compound file whole. Every field
 * of the little-endian format is read byte by byte. RA2StgWriteFile (below) writes
 * one for the save games (Phase 7). */

#include "win32.h"
#include "ra2_platform.h"

#include <stdlib.h>
#include <string.h>

#if defined(macintosh)
#include <Files.h>
#endif

#define CFB_FREE 0xFFFFFFFFUL
#define CFB_END 0xFFFFFFFEUL
#define CFB_LAST_SECTOR 0xFFFFFFFAUL
#define CFB_MAX_CHAIN 0x100000UL

typedef struct {
    unsigned char *file;
    DWORD fileSize;
    DWORD sectorSize;
    DWORD miniSectorSize;
    DWORD cutoff;
    DWORD *fat;
    DWORD fatCount;
    DWORD *miniFat;
    DWORD miniFatCount;
} Compound;

static DWORD Le32(const unsigned char *p)
{
    return (DWORD)p[0] | ((DWORD)p[1] << 8) | ((DWORD)p[2] << 16) | ((DWORD)p[3] << 24);
}

static WORD Le16(const unsigned char *p)
{
    return (WORD)(p[0] | (p[1] << 8));
}

static const unsigned char *Sector(const Compound *cf, DWORD sector)
{
    DWORD offset = (sector + 1) * cf->sectorSize;

    if (sector >= CFB_LAST_SECTOR || offset < cf->sectorSize || offset + cf->sectorSize > cf->fileSize)
        return NULL;
    return cf->file + offset;
}

/* A chain of the FAT (or the mini FAT) read into malloc'd memory. */
static unsigned char *Read_Chain(const Compound *cf, DWORD start, DWORD size, BOOL mini,
                                 const unsigned char *miniStream, DWORD miniStreamSize)
{
    unsigned char *out = (unsigned char *)malloc(size ? size : 1);
    DWORD unit = mini ? cf->miniSectorSize : cf->sectorSize;
    DWORD done = 0, sector = start, steps = 0;

    if (out == NULL)
        return NULL;
    while (done < size) {
        DWORD count = size - done < unit ? size - done : unit;
        const unsigned char *from;

        if (sector >= CFB_LAST_SECTOR || ++steps > CFB_MAX_CHAIN)
            break;
        if (mini) {
            if ((sector + 1) * unit > miniStreamSize)
                break;
            from = miniStream + sector * unit;
            if (sector >= cf->miniFatCount)
                break;
        } else {
            from = Sector(cf, sector);
            if (from == NULL || sector >= cf->fatCount)
                break;
        }
        memcpy(out + done, from, count);
        done += count;
        sector = mini ? cf->miniFat[sector] : cf->fat[sector];
    }
    if (done < size) {
        free(out);
        return NULL;
    }
    return out;
}

/* The length of a FAT chain in sectors. */
static DWORD Chain_Length(const Compound *cf, DWORD start)
{
    DWORD count = 0;

    while (start < CFB_LAST_SECTOR && start < cf->fatCount && count < CFB_MAX_CHAIN) {
        ++count;
        start = cf->fat[start];
    }
    return count;
}

static BOOL Load_File(LPCSTR path, unsigned char **data, DWORD *size)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD length, padded, got = 0;

    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    length = GetFileSize(file, NULL);
    /* Windows writes the last sector short (ALL01T.sav: 722 643 bytes);
       the buffer is padded with zeros to whole 4096-byte units so every
       sector the FAT names lies inside it. */
    padded = (length + 4095UL) & ~4095UL;
    *data = (unsigned char *)calloc(padded ? padded : 1, 1);
    if (*data == NULL || !ReadFile(file, *data, length, &got, NULL) || got != length) {
        free(*data);
        *data = NULL;
        CloseHandle(file);
        return FALSE;
    }
    CloseHandle(file);
    *size = padded;
    return TRUE;
}

static BOOL Same_Name(const unsigned char *entry, const char *name)
{
    WORD bytes = Le16(entry + 64);
    int i, length = (int)strlen(name);

    if (bytes != (WORD)((length + 1) * 2) || bytes > 64)
        return FALSE;
    for (i = 0; i < length; i++)
        if (Le16(entry + i * 2) != (unsigned char)name[i])
            return FALSE;
    return TRUE;
}

BOOL RA2StgReadStream(LPCSTR path, const char *name, unsigned char **data, DWORD *size)
{
    static const unsigned char signature[8] = {0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1};
    Compound cf;
    unsigned char *directory = NULL, *miniStream = NULL;
    DWORD fatSectors, directoryStart, miniFatStart, miniFatSectors, difatStart, difatSectors;
    DWORD directorySize, miniStreamSize = 0, i, entries;
    BOOL ok = FALSE;

    *data = NULL;
    *size = 0;
    memset(&cf, 0, sizeof(cf));
    if (!Load_File(path, &cf.file, &cf.fileSize))
        return FALSE;
    if (cf.fileSize < 512 || memcmp(cf.file, signature, 8) != 0)
        goto done;
    cf.sectorSize = 1UL << Le16(cf.file + 30);
    cf.miniSectorSize = 1UL << Le16(cf.file + 32);
    if (cf.sectorSize < 128 || cf.sectorSize > 4096 || cf.miniSectorSize > cf.sectorSize)
        goto done;
    fatSectors = Le32(cf.file + 0x2C);
    directoryStart = Le32(cf.file + 0x30);
    cf.cutoff = Le32(cf.file + 0x38);
    miniFatStart = Le32(cf.file + 0x3C);
    miniFatSectors = Le32(cf.file + 0x40);
    difatStart = Le32(cf.file + 0x44);
    difatSectors = Le32(cf.file + 0x48);
    if (fatSectors == 0 || fatSectors > 0x10000UL)
        goto done;

    /* The FAT: its first 109 sectors listed in the header, the rest in the
       DIFAT sectors (each ending with the next one's number). */
    cf.fatCount = fatSectors * (cf.sectorSize / 4);
    cf.fat = (DWORD *)malloc(cf.fatCount * sizeof(DWORD));
    if (cf.fat == NULL)
        goto done;
    {
        DWORD listed = 0, perDifat = cf.sectorSize / 4 - 1, difat = difatStart, k;

        for (k = 0; k < 109 && listed < fatSectors; k++, listed++) {
            const unsigned char *from = Sector(&cf, Le32(cf.file + 0x4C + k * 4));
            DWORD j;
            if (from == NULL)
                goto done;
            for (j = 0; j < cf.sectorSize / 4; j++)
                cf.fat[listed * (cf.sectorSize / 4) + j] = Le32(from + j * 4);
        }
        for (k = 0; k < difatSectors && listed < fatSectors; k++) {
            const unsigned char *list = Sector(&cf, difat);
            DWORD m;
            if (list == NULL)
                goto done;
            for (m = 0; m < perDifat && listed < fatSectors; m++, listed++) {
                const unsigned char *from = Sector(&cf, Le32(list + m * 4));
                DWORD j;
                if (from == NULL)
                    goto done;
                for (j = 0; j < cf.sectorSize / 4; j++)
                    cf.fat[listed * (cf.sectorSize / 4) + j] = Le32(from + j * 4);
            }
            difat = Le32(list + perDifat * 4);
        }
        if (listed < fatSectors)
            goto done;
    }

    /* The mini FAT. */
    if (miniFatSectors != 0 && miniFatStart < CFB_LAST_SECTOR) {
        unsigned char *bytes;
        cf.miniFatCount = miniFatSectors * (cf.sectorSize / 4);
        bytes = Read_Chain(&cf, miniFatStart, miniFatSectors * cf.sectorSize, FALSE, NULL, 0);
        if (bytes == NULL)
            goto done;
        cf.miniFat = (DWORD *)malloc(cf.miniFatCount * sizeof(DWORD));
        if (cf.miniFat == NULL) {
            free(bytes);
            goto done;
        }
        for (i = 0; i < cf.miniFatCount; i++)
            cf.miniFat[i] = Le32(bytes + i * 4);
        free(bytes);
    }

    /* The directory (128-byte entries); entry 0 is the root, whose stream
       is the mini stream. */
    directorySize = Chain_Length(&cf, directoryStart) * cf.sectorSize;
    directory = Read_Chain(&cf, directoryStart, directorySize, FALSE, NULL, 0);
    if (directory == NULL || directorySize < 128)
        goto done;
    entries = directorySize / 128;
    if (directory[66] == 5) {
        miniStreamSize = Le32(directory + 120);
        if (miniStreamSize != 0) {
            miniStream = Read_Chain(&cf, Le32(directory + 116), miniStreamSize, FALSE, NULL, 0);
            if (miniStream == NULL)
                goto done;
        }
    }
    for (i = 1; i < entries; i++) {
        const unsigned char *entry = directory + i * 128;
        DWORD start, length;

        if (entry[66] != 2 || !Same_Name(entry, name))
            continue;
        start = Le32(entry + 116);
        length = Le32(entry + 120);
        if (length < cf.cutoff)
            *data = Read_Chain(&cf, start, length, TRUE, miniStream, miniStreamSize);
        else
            *data = Read_Chain(&cf, start, length, FALSE, NULL, 0);
        if (*data != NULL) {
            *size = length;
            ok = TRUE;
        }
        break;
    }

done:
    free(miniStream);
    free(directory);
    free(cf.miniFat);
    free(cf.fat);
    free(cf.file);
    return ok;
}

/* ---- The write side (Phase 7 save games) ----
   RA2StgWriteFile writes a version 3 compound file (512-byte sectors,
   64-byte mini sectors, cutoff 4096) with `count` streams in the root
   storage, as StgCreateDocfile + IStorage::CreateStream + Write +
   Commit leave it for the exe's SaveGame (0x006554A0). Layout: header,
   the big streams, the mini stream, the mini FAT, the directory, the FAT.
   The directory tree is a balanced red-black tree in the format's name
   order (length first, then upper case). No DIFAT: at most 109 FAT
   sectors (7 MB), far above a save's size. */

#define CFB_SECTOR 512UL
#define CFB_MINI 64UL
#define CFB_CUTOFF 4096UL
#define CFB_FATSECT 0xFFFFFFFDUL

static void Put32(unsigned char *p, DWORD v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

static void Put16(unsigned char *p, WORD v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
}

static int Name_Compare(const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b), i;
    if (la != lb)
        return la < lb ? -1 : 1;
    for (i = 0; i < la; i++) {
        int ca = (unsigned char)a[i], cb = (unsigned char)b[i];
        if (ca >= 'a' && ca <= 'z')
            ca -= 32;
        if (cb >= 'a' && cb <= 'z')
            cb -= 32;
        if (ca != cb)
            return ca < cb ? -1 : 1;
    }
    return 0;
}

/* Builds the subtree of sorted[lo..hi) (directory indexes); returns its
   root; colours the deepest level red. */
static DWORD Build_Tree(unsigned char *dir, const int *sorted, int lo, int hi, int depth, int height)
{
    int mid;
    unsigned char *e;
    if (lo >= hi)
        return CFB_FREE;
    mid = (lo + hi) / 2;
    e = dir + sorted[mid] * 128;
    Put32(e + 0x44, Build_Tree(dir, sorted, lo, mid, depth + 1, height));
    Put32(e + 0x48, Build_Tree(dir, sorted, mid + 1, hi, depth + 1, height));
    e[0x43] = (height > 1 && depth == height - 1) ? 0 : 1; /* 0 red, 1 black */
    return (DWORD)sorted[mid];
}

BOOL RA2StgWriteFile(LPCSTR path, int count, const char *const *names, const unsigned char *const *datas,
                     const DWORD *sizes)
{
    DWORD bigSectors = 0, miniSectors = 0, miniStreamSectors, miniFatSectors, dirSectors, fatSectors;
    DWORD total, next, i;
    DWORD *fat = NULL, *miniFat = NULL;
    unsigned char *file = NULL, *dir;
    int *sorted = NULL;
    int k, height, n;
    HANDLE out;
    BOOL ok = FALSE;

    for (k = 0; k < count; k++) {
        if (sizes[k] >= CFB_CUTOFF)
            bigSectors += (sizes[k] + CFB_SECTOR - 1) / CFB_SECTOR;
        else
            miniSectors += (sizes[k] + CFB_MINI - 1) / CFB_MINI;
    }
    miniStreamSectors = (miniSectors * CFB_MINI + CFB_SECTOR - 1) / CFB_SECTOR;
    miniFatSectors = (miniSectors * 4 + CFB_SECTOR - 1) / CFB_SECTOR;
    dirSectors = ((DWORD)count + 1 + 3) / 4;
    fatSectors = 1;
    for (;;) {
        total = bigSectors + miniStreamSectors + miniFatSectors + dirSectors + fatSectors;
        if (fatSectors * (CFB_SECTOR / 4) >= total)
            break;
        fatSectors++;
    }
    if (fatSectors > 109)
        return FALSE;

    file = (unsigned char *)calloc(1, (total + 1) * CFB_SECTOR);
    fat = (DWORD *)malloc(fatSectors * (CFB_SECTOR / 4) * sizeof(DWORD));
    miniFat = (DWORD *)malloc((miniFatSectors * (CFB_SECTOR / 4) + 1) * sizeof(DWORD));
    sorted = (int *)malloc(((size_t)count + 1) * sizeof(int));
    if (file == NULL || fat == NULL || miniFat == NULL || sorted == NULL)
        goto done;
    for (i = 0; i < fatSectors * (CFB_SECTOR / 4); i++)
        fat[i] = CFB_FREE;
    for (i = 0; i < miniFatSectors * (CFB_SECTOR / 4); i++)
        miniFat[i] = CFB_FREE;

    /* Sector numbers: big streams, mini stream, mini FAT, directory, FAT. */
    dir = file + CFB_SECTOR * (1 + bigSectors + miniStreamSectors + miniFatSectors);
    next = 0;
    {
        DWORD miniNext = 0;
        unsigned char *miniBase = file + CFB_SECTOR * (1 + bigSectors);
        for (k = 0; k < count; k++) {
            unsigned char *e = dir + (k + 1) * 128;
            size_t len = strlen(names[k]);
            DWORD n2, j;
            for (j = 0; j < len && j < 31; j++)
                Put16(e + j * 2, (unsigned char)names[k][j]);
            Put16(e + 0x40, (WORD)((len + 1) * 2));
            e[0x42] = 2;
            Put32(e + 0x44, CFB_FREE);
            Put32(e + 0x48, CFB_FREE);
            Put32(e + 0x4C, CFB_FREE);
            Put32(e + 0x78, sizes[k]);
            if (sizes[k] >= CFB_CUTOFF) {
                n2 = (sizes[k] + CFB_SECTOR - 1) / CFB_SECTOR;
                Put32(e + 0x74, next);
                memcpy(file + CFB_SECTOR * (1 + next), datas[k], sizes[k]);
                for (j = 0; j < n2; j++)
                    fat[next + j] = j + 1 < n2 ? next + j + 1 : CFB_END;
                next += n2;
            } else if (sizes[k] == 0) {
                Put32(e + 0x74, CFB_END);
            } else {
                n2 = (sizes[k] + CFB_MINI - 1) / CFB_MINI;
                Put32(e + 0x74, miniNext);
                memcpy(miniBase + CFB_MINI * miniNext, datas[k], sizes[k]);
                for (j = 0; j < n2; j++)
                    miniFat[miniNext + j] = j + 1 < n2 ? miniNext + j + 1 : CFB_END;
                miniNext += n2;
            }
        }
    }
    /* Mini stream chain (the root's stream). */
    for (i = 0; i < miniStreamSectors; i++)
        fat[next + i] = i + 1 < miniStreamSectors ? next + i + 1 : CFB_END;
    {
        DWORD miniStart = miniStreamSectors ? next : CFB_END;
        next += miniStreamSectors;
        /* Mini FAT sectors. */
        for (i = 0; i < miniFatSectors; i++) {
            DWORD j;
            for (j = 0; j < CFB_SECTOR / 4; j++)
                Put32(file + CFB_SECTOR * (1 + next + i) + j * 4, miniFat[i * (CFB_SECTOR / 4) + j]);
            fat[next + i] = i + 1 < miniFatSectors ? next + i + 1 : CFB_END;
        }
        {
            DWORD miniFatStart = miniFatSectors ? next : CFB_END;
            next += miniFatSectors;
            /* Directory. */
            for (i = 0; i < dirSectors; i++)
                fat[next + i] = i + 1 < dirSectors ? next + i + 1 : CFB_END;
            {
                DWORD dirStart = next;
                const char *rootName = "Root Entry";
                unsigned char *root = dir;
                next += dirSectors;
                for (i = 0; i < 10; i++)
                    Put16(root + i * 2, (unsigned char)rootName[i]);
                Put16(root + 0x40, 22);
                root[0x42] = 5;
                root[0x43] = 1;
                Put32(root + 0x44, CFB_FREE);
                Put32(root + 0x48, CFB_FREE);
                Put32(root + 0x74, miniStart);
                Put32(root + 0x78, miniSectors * CFB_MINI);
                /* Unused directory slots. */
                for (k = count + 1; k < (int)(dirSectors * 4); k++) {
                    unsigned char *e = dir + k * 128;
                    Put32(e + 0x44, CFB_FREE);
                    Put32(e + 0x48, CFB_FREE);
                    Put32(e + 0x4C, CFB_FREE);
                }
                /* The tree. */
                n = 0;
                for (k = 0; k < count; k++) {
                    int m = n;
                    while (m > 0 && Name_Compare(names[sorted[m - 1] - 1], names[k]) > 0) {
                        sorted[m] = sorted[m - 1];
                        m--;
                    }
                    sorted[m] = k + 1;
                    n++;
                }
                height = 0;
                while ((1 << height) <= n)
                    height++;
                Put32(root + 0x4C, Build_Tree(dir, sorted, 0, n, 0, height));
                /* FAT sectors. */
                for (i = 0; i < fatSectors; i++)
                    fat[next + i] = CFB_FATSECT;
                for (i = 0; i < fatSectors; i++) {
                    DWORD j;
                    for (j = 0; j < CFB_SECTOR / 4; j++)
                        Put32(file + CFB_SECTOR * (1 + next + i) + j * 4, fat[i * (CFB_SECTOR / 4) + j]);
                }
                /* Header. */
                {
                    static const unsigned char signature[8] = {0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1};
                    memcpy(file, signature, 8);
                    Put16(file + 0x18, 0x3E);
                    Put16(file + 0x1A, 3);
                    Put16(file + 0x1C, 0xFFFE);
                    Put16(file + 0x1E, 9);
                    Put16(file + 0x20, 6);
                    Put32(file + 0x2C, fatSectors);
                    Put32(file + 0x30, dirStart);
                    Put32(file + 0x38, CFB_CUTOFF);
                    Put32(file + 0x3C, miniFatStart);
                    Put32(file + 0x40, miniFatSectors);
                    Put32(file + 0x44, CFB_END);
                    Put32(file + 0x48, 0);
                    for (i = 0; i < 109; i++)
                        Put32(file + 0x4C + i * 4, i < fatSectors ? next + i : CFB_FREE);
                }
            }
        }
    }

    out = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (out == INVALID_HANDLE_VALUE)
        goto done;
    {
        DWORD wrote = 0;
        ok = WriteFile(out, file, (total + 1) * CFB_SECTOR, &wrote, NULL) && wrote == (total + 1) * CFB_SECTOR;
    }
    CloseHandle(out);
#if defined(macintosh)
    /* The Finder's type and creator: a save game of RA2 PPC (creator
       'RA2P' as the application, type 'RA2S'); without them the Finder
       knows no application for it. */
    if (ok) {
        char host[256];
        Str255 name;
        FSSpec spec;
        FInfo info;
        size_t length;
        if (RA2TranslatePath(path, host, sizeof(host))) {
            length = strlen(host);
            if (length > 255)
                length = 255;
            name[0] = (unsigned char)length;
            memcpy(name + 1, host, length);
            if (FSMakeFSSpec(0, 0, name, &spec) == noErr && FSpGetFInfo(&spec, &info) == noErr) {
                info.fdType = 'RA2S';
                info.fdCreator = 'RA2P';
                FSpSetFInfo(&spec, &info);
            }
        }
    }
#endif

done:
    free(sorted);
    free(miniFat);
    free(fat);
    free(file);
    return ok;
}
