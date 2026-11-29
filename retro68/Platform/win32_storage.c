/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: the read side of OLE structured storage the exe uses (its save
 * games are compound files: StgOpenStorage, IStorage::OpenStream, the
 * "\005SummaryInformation" property set). No COM: RA2StgReadStream
 * (win32.h) reads one named stream of a compound file whole. Every field
 * of the little-endian format is read byte by byte. Writing compound
 * files follows with saving (docs/todo.md). */

#include "win32.h"
#include "ra2_platform.h"

#include <stdlib.h>
#include <string.h>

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
    DWORD length, got = 0;

    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    length = GetFileSize(file, NULL);
    *data = (unsigned char *)malloc(length ? length : 1);
    if (*data == NULL || !ReadFile(file, *data, length, &got, NULL) || got != length) {
        free(*data);
        *data = NULL;
        CloseHandle(file);
        return FALSE;
    }
    CloseHandle(file);
    *size = length;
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
