/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: files, find, paths, strings, MSVC rand()/qsort() and process
 * state of the Win32 subset (win32.h). Taken over from JA2 PPC's
 * sgp_win32.c; Mana additions: drive types, version, command line, mutex.
 * Builds for Mac OS (File Manager + stdio) and POSIX hosts. */

#if defined(macintosh)
/* Before win32.h: its SetCursor/ShowCursor/OffsetRect link names would
   rename QuickDraw's (which AppleEvents.h pulls in). */
#include <AppleEvents.h>
#include <Aliases.h>
#endif
#include "win32.h"
#include "ra2_platform.h"
#include "ra2_prof.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(macintosh)
#include <Files.h>
#include <Devices.h> /* PBReadAsync (perf, Phase 5) */
#include <Memory.h>
#include <Script.h>
#include <Timer.h>
#else
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#endif

#define RA2_MAX_COMPONENTS 32
#define RA2_COMPONENT_LENGTH 128
#define RA2_HOST_PATH 512
/* Files are read through their own buffer instead of stdio's (Retro68's
   stdio refills 1 KB per File Manager call; a fixed 64 KB stdio buffer
   instead refilled 64 KB after every seek, ~90 MB of reads for the item
   texts at startup). A read right after an open or seek fetches
   RA2_READ_SMALL bytes; reads that continue where the buffer ended fetch
   RA2_READ_LARGE (SLF directories, music streams, movies); requests of
   that size or more go straight to the caller. */
#define RA2_READ_SMALL (4 * 1024)
#define RA2_READ_LARGE (64 * 1024)

typedef struct {
    FILE *file;
    unsigned char *buffer;  /* RA2_READ_LARGE bytes, allocated on first read */
    long bufferStart;       /* file offset of buffer[0] */
    size_t bufferLength;    /* valid bytes in buffer */
    long position;          /* the Win32 file pointer */
    int parkable;           /* read-only: CloseHandle parks it (below) */
    char path[RA2_HOST_PATH];
} RA2File;

typedef struct {
    char components[RA2_MAX_COMPONENTS][RA2_COMPONENT_LENGTH];
    int count;
} RA2Path;

static RA2Path gCurrentDirectory;
static DWORD gLastError;
static int gMutex; /* CreateMutexA's handle; CloseHandle knows it */

/* win32_ini.c caches parsed INI files; every change to a file drops it. */
void RA2IniInvalidate(void);

/* ------------------------------------------------------------------------
   MSVC runtime rand() (see win32.h) */

static unsigned long gRandSeed = 1;

int RA2Rand(void)
{
    gRandSeed = gRandSeed * 214013UL + 2531011UL;
    return (int)((gRandSeed >> 16) & 0x7fff);
}

void RA2Srand(unsigned int seed)
{
    gRandSeed = seed;
}

/* ------------------------------------------------------------------------
   MSVC runtime qsort() (see win32.h): quicksort with the middle
   element as pivot, an explicit stack, and a selection sort for
   partitions of up to 8 elements, as in the Visual C++ 6 runtime. */

#define RA2_QSORT_CUTOFF 8
#define RA2_QSORT_STACK 30

static void QsortSwap(char *a, char *b, size_t width)
{
    char tmp;

    if (a != b) {
        while (width--) {
            tmp = *a;
            *a++ = *b;
            *b++ = tmp;
        }
    }
}

static void QsortShort(char *lo, char *hi, size_t width,
                       int (*compare)(const void *, const void *))
{
    char *p, *max;

    while (hi > lo) {
        max = lo;
        for (p = lo + width; p <= hi; p += width) {
            if (compare(p, max) > 0)
                max = p;
        }
        QsortSwap(max, hi, width);
        hi -= width;
    }
}

void RA2Qsort(void *base, size_t count, size_t width,
              int (*compare)(const void *, const void *))
{
    char *lo, *hi, *mid, *loguy, *higuy;
    char *lostk[RA2_QSORT_STACK], *histk[RA2_QSORT_STACK];
    size_t size;
    int stkptr;

    if (count < 2 || width == 0)
        return;

    stkptr = 0;
    lo = (char *)base;
    hi = (char *)base + width * (count - 1);

recurse:
    size = (size_t)(hi - lo) / width + 1;
    if (size <= RA2_QSORT_CUTOFF) {
        QsortShort(lo, hi, width, compare);
    } else {
        mid = lo + (size / 2) * width;
        QsortSwap(mid, lo, width);

        loguy = lo;
        higuy = hi + width;
        for (;;) {
            do {
                loguy += width;
            } while (loguy <= hi && compare(loguy, lo) <= 0);
            do {
                higuy -= width;
            } while (higuy > lo && compare(higuy, lo) >= 0);
            if (higuy < loguy)
                break;
            QsortSwap(loguy, higuy, width);
        }
        QsortSwap(lo, higuy, width);

        /* Recurse into the smaller partition first, stack the larger. */
        if (higuy - 1 - lo >= hi - loguy) {
            if (lo + width < higuy) {
                lostk[stkptr] = lo;
                histk[stkptr] = higuy - width;
                ++stkptr;
            }
            if (loguy < hi) {
                lo = loguy;
                goto recurse;
            }
        } else {
            if (loguy < hi) {
                lostk[stkptr] = loguy;
                histk[stkptr] = hi;
                ++stkptr;
            }
            if (lo + width < higuy) {
                hi = higuy - width;
                goto recurse;
            }
        }
    }

    --stkptr;
    if (stkptr >= 0) {
        lo = lostk[stkptr];
        hi = histk[stkptr];
        goto recurse;
    }
}

/* ------------------------------------------------------------------------
   Strings */

int _stricmp(const char *left, const char *right)
{
    while (*left && tolower((unsigned char)*left) == tolower((unsigned char)*right)) {
        ++left;
        ++right;
    }
    return tolower((unsigned char)*left) - tolower((unsigned char)*right);
}

int _strnicmp(const char *left, const char *right, size_t count)
{
    while (count > 0 && *left &&
           tolower((unsigned char)*left) == tolower((unsigned char)*right)) {
        ++left;
        ++right;
        --count;
    }
    return count == 0 ? 0 : tolower((unsigned char)*left) - tolower((unsigned char)*right);
}

char *_strupr(char *text)
{
    char *cursor;

    for (cursor = text; *cursor; ++cursor) {
        *cursor = (char)toupper((unsigned char)*cursor);
    }
    return text;
}

char *_strlwr(char *text)
{
    char *cursor;

    for (cursor = text; *cursor; ++cursor) {
        *cursor = (char)tolower((unsigned char)*cursor);
    }
    return text;
}

void _splitpath(const char *path, char *drive, char *directory, char *name, char *extension)
{
    const char *start = path;
    const char *slash = NULL;
    const char *dot = NULL;
    const char *cursor;

    if (path[0] && path[1] == ':') {
        if (drive) {
            drive[0] = path[0];
            drive[1] = ':';
            drive[2] = 0;
        }
        start += 2;
    } else if (drive) {
        drive[0] = 0;
    }
    for (cursor = start; *cursor; ++cursor) {
        if (*cursor == '\\' || *cursor == '/') {
            slash = cursor;
            dot = NULL;
        } else if (*cursor == '.') {
            dot = cursor;
        }
    }
    if (directory) {
        size_t length = slash ? (size_t)(slash - start + 1) : 0;

        memcpy(directory, start, length);
        directory[length] = 0;
    }
    start = slash ? slash + 1 : start;
    if (!dot) {
        dot = cursor;
    }
    if (name) {
        memcpy(name, start, (size_t)(dot - start));
        name[dot - start] = 0;
    }
    if (extension) {
        strcpy(extension, dot);
    }
}

/* ------------------------------------------------------------------------
   Paths: Windows path -> component list below the virtual root */

static int ParsePath(LPCSTR windowsPath, RA2Path *path)
{
    const char *cursor = windowsPath;

    if (cursor[0] && cursor[1] == ':') {
        /* Drive letters name the virtual root. */
        cursor += 2;
        path->count = 0;
    } else if (*cursor == '\\' || *cursor == '/') {
        path->count = 0;
    } else {
        *path = gCurrentDirectory;
    }
    while (*cursor) {
        char component[RA2_COMPONENT_LENGTH];
        size_t length = 0;

        while (*cursor == '\\' || *cursor == '/') {
            ++cursor;
        }
        while (*cursor && *cursor != '\\' && *cursor != '/') {
            if (length + 1 >= sizeof(component)) {
                return 0;
            }
            component[length++] = *cursor++;
        }
        component[length] = 0;
        if (length == 0 || strcmp(component, ".") == 0) {
            continue;
        }
        if (strcmp(component, "..") == 0) {
            if (path->count > 0) {
                --path->count;
            }
            continue;
        }
        if (path->count >= RA2_MAX_COMPONENTS) {
            return 0;
        }
        strcpy(path->components[path->count++], component);
    }
    return 1;
}

static void FormatWindowsPath(const RA2Path *path, char *output, size_t outputSize)
{
    int index;

    output[0] = 0;
    for (index = 0; index < path->count; ++index) {
        if (strlen(output) + strlen(path->components[index]) + 2 >= outputSize) {
            break;
        }
        strcat(output, "\\");
        strcat(output, path->components[index]);
    }
    if (output[0] == 0 && outputSize > 1) {
        strcpy(output, "\\");
    }
}

#if defined(macintosh)

/* HFS names have at most 31 characters. A longer game file name keeps its
   start and extension with '#' and 4 hex digits of the FNV-1a hash of the
   whole name (lower case) in between; tools/hfs_name.py names the files
   the same way when they are copied to the Mac. */
static void HfsName(const char *name, char output[32])
{
    size_t length = strlen(name), extension = 0, keep;
    const char *dot = strrchr(name, '.');
    unsigned long hash = 0x811C9DC5UL;
    const unsigned char *byte;

    if (length <= 31) {
        strcpy(output, name);
        return;
    }
    if (dot != NULL && length - (size_t)(dot - name) <= 5)
        extension = length - (size_t)(dot - name);
    for (byte = (const unsigned char *)name; *byte; ++byte) {
        unsigned char c = *byte >= 'A' && *byte <= 'Z' ? (unsigned char)(*byte + 0x20) : *byte;
        hash = ((hash ^ c) * 0x01000193UL) & 0xFFFFFFFFUL;
    }
    keep = 31 - 5 - extension;
    memcpy(output, name, keep);
    sprintf(output + keep, "#%04lX%s", hash & 0xFFFF, name + length - extension);
}

static int HostPath(const RA2Path *path, char *output, size_t outputSize)
{
    int index;
    size_t length = 1;

    output[0] = ':';
    output[1] = 0;
    for (index = 0; index < path->count; ++index) {
        char name[32];
        size_t part;

        HfsName(path->components[index], name);
        part = strlen(name);
        if (length + part + 2 >= outputSize) {
            return 0;
        }
        if (index > 0) {
            output[length++] = ':';
        }
        memcpy(output + length, name, part);
        length += part;
        output[length] = 0;
    }
    return 1;
}

#else

static int HostPath(const RA2Path *path, char *output, size_t outputSize)
{
    const char *root = getenv("RA2_ROOT");
    int index;

    snprintf(output, outputSize, "%s", root && *root ? root : ".");
    for (index = 0; index < path->count; ++index) {
        char candidate[RA2_HOST_PATH];
        DIR *directory;
        struct dirent *entry;

        snprintf(candidate, sizeof(candidate), "%s/%s", output, path->components[index]);
        if (access(candidate, F_OK) != 0 && (directory = opendir(output)) != NULL) {
            /* Host file systems are case-sensitive; match like HFS. */
            while ((entry = readdir(directory)) != NULL) {
                if (_stricmp(entry->d_name, path->components[index]) == 0) {
                    snprintf(candidate, sizeof(candidate), "%s/%s", output, entry->d_name);
                    break;
                }
            }
            closedir(directory);
        }
        if (strlen(candidate) + 1 >= outputSize) {
            return 0;
        }
        strcpy(output, candidate);
    }
    return 1;
}

#endif

int RA2TranslatePath(LPCSTR windowsPath, char *output, size_t outputSize)
{
    RA2Path path;

    return ParsePath(windowsPath, &path) && HostPath(&path, output, outputSize);
}

long RA2FileSize(const char *windowsPath)
{
    FILE *file = RA2FOpen(windowsPath, "rb");
    long size;

    if (file == NULL) {
        return -1;
    }
    fseek(file, 0, SEEK_END);
    size = ftell(file);
    fclose(file);
    return size;
}

/* Opens a file for reading. Retro68's open() asks the File Manager for
   read/write permission whatever the mode says, and the File Manager
   grants that to one path of a file only: a second open of the same MIX
   archive (audio.idx and audio.bag are both read from LANGUAGE.MIX) then
   fails with opWrErr. The read-only path here has fsRdPerm, which any
   number of paths may share; the stdio stream sits on its refNum (fd =
   refNum + 10, Retro68's libretro/syscalls.c). */
static FILE *OpenRead(const char *hostPath)
{
#if defined(macintosh)
    Str255 name;
    short refNum;
    size_t length = strlen(hostPath);
    FILE *file;

    if (length > 255)
        return NULL;
    name[0] = (unsigned char)length;
    memcpy(name + 1, hostPath, length);
    if (HOpenDF(0, 0, name, fsRdPerm, &refNum) != noErr &&
        HOpen(0, 0, name, fsRdPerm, &refNum) != noErr)
        return NULL;
    {
        /* Port (Phase 9): a Finder alias stands for the file it points
           to, so the Yuri's Revenge and English folders can share Red
           Alert 2's archives with the German one. An alias has an empty
           data fork; only such a file is resolved (no cost for others). */
        long eof = 0;
        FSSpec spec;
        Boolean folder, aliased;

        if (GetEOF(refNum, &eof) == noErr && eof == 0 && FSMakeFSSpec(0, 0, name, &spec) == noErr &&
            ResolveAliasFile(&spec, true, &folder, &aliased) == noErr && aliased && !folder) {
            short target;

            if (FSpOpenDF(&spec, fsRdPerm, &target) == noErr) {
                FSClose(refNum);
                refNum = target;
            }
        }
    }
    file = fdopen(refNum + 10, "rb");
    if (file == NULL)
        FSClose(refNum);
    return file;
#else
    return fopen(hostPath, "rb");
#endif
}

static FILE *ProbeRead(const char *hostPath, int parked);

static int IsReadMode(const char *mode)
{
    return mode[0] == 'r' && strchr(mode, '+') == NULL;
}

FILE *RA2FOpen(const char *windowsPath, const char *mode)
{
    char hostPath[RA2_HOST_PATH];

    if (!RA2TranslatePath(windowsPath, hostPath, sizeof(hostPath))) {
        return NULL;
    }
    if (strpbrk(mode, "wa+")) {
        RA2IniInvalidate();
    }
    if (IsReadMode(mode))
        return ProbeRead(hostPath, 0);
    return fopen(hostPath, mode);
}

/* ------------------------------------------------------------------------
   Files */

/* Port only: the game's file classes probe for files a lot (each
   CCFileClass name is first looked for as a plain file, in every search
   path, an archive member's archive is opened twice, a tile type looks
   for <name>.<suffix> and <name>.<mmsuffix>), cheap on Windows but a
   catalog lookup (about 0.4 ms missing, 1.8 ms present on the PowerBook
   G3) per HOpenDF on Mac OS 9; a skirmish load made ~6,000 of them
   (docs/findings.md "Load time on the G3"). Three caches keep the
   results the same and skip the File Manager:
   - on the Mac, listings of the folders probed (ListedMissing below): a
     name not in its folder is missing without a lookup;
   - the host paths that were found missing for reading;
   - the last RA2_PARKED read-only files CloseHandle closed: still open,
     taken again by the next read-only CreateFileA of the same path.
   Every write, create, delete, move or copy through this layer and every
   INI write (RA2IniInvalidate) empties all three. */
#define RA2_MISS_SLOTS 4096 /* power of two; filled to 3/4 at most */
#define RA2_PARKED 8

static char *gMissing[RA2_MISS_SLOTS];
static int gMissingCount;

typedef struct {
    FILE *file;
    char path[RA2_HOST_PATH];
} RA2Parked;

static RA2Parked gParked[RA2_PARKED];
static int gParkedCount;

static unsigned long HashPath(const char *path)
{
    unsigned long hash = 0x811C9DC5UL;

    for (; *path; ++path)
        hash = ((hash ^ (unsigned char)tolower((unsigned char)*path)) * 0x01000193UL) & 0xFFFFFFFFUL;
    return hash;
}

static int IsMissing(const char *path)
{
    unsigned long slot = HashPath(path) & (RA2_MISS_SLOTS - 1);

    while (gMissing[slot] != NULL) {
        if (strcmp(gMissing[slot], path) == 0)
            return 1;
        slot = (slot + 1) & (RA2_MISS_SLOTS - 1);
    }
    return 0;
}

static void ClearMissing(void)
{
    int slot;

    if (gMissingCount == 0)
        return;
    for (slot = 0; slot < RA2_MISS_SLOTS; ++slot) {
        free(gMissing[slot]);
        gMissing[slot] = NULL;
    }
    gMissingCount = 0;
}

static void AddMissing(const char *path)
{
    unsigned long slot;
    size_t length = strlen(path);

    if (gMissingCount >= RA2_MISS_SLOTS * 3 / 4)
        ClearMissing();
    slot = HashPath(path) & (RA2_MISS_SLOTS - 1);
    while (gMissing[slot] != NULL) {
        if (strcmp(gMissing[slot], path) == 0)
            return;
        slot = (slot + 1) & (RA2_MISS_SLOTS - 1);
    }
    gMissing[slot] = (char *)malloc(length + 1);
    if (gMissing[slot] != NULL) {
        memcpy(gMissing[slot], path, length + 1);
        ++gMissingCount;
    }
}

static FILE *TakeParked(const char *path)
{
    int index;

    for (index = 0; index < gParkedCount; ++index) {
        if (strcmp(gParked[index].path, path) == 0) {
            FILE *file = gParked[index].file;

            memmove(&gParked[index], &gParked[index + 1],
                    (size_t)(gParkedCount - index - 1) * sizeof(gParked[0]));
            --gParkedCount;
            clearerr(file);
            return file;
        }
    }
    return NULL;
}

static void Park(FILE *file, const char *path)
{
    if (gParkedCount == RA2_PARKED) {
        fclose(gParked[RA2_PARKED - 1].file);
        --gParkedCount;
    }
    memmove(&gParked[1], &gParked[0], (size_t)gParkedCount * sizeof(gParked[0]));
    gParked[0].file = file;
    strcpy(gParked[0].path, path);
    ++gParkedCount;
}

#if defined(macintosh)
static int ListedMissing(const char *hostPath);
static void ClearListings(void);
#endif

void RA2FileCacheInvalidate(void)
{
#if defined(macintosh)
    ClearListings();
#endif
    ClearMissing();
    while (gParkedCount > 0)
        fclose(gParked[--gParkedCount].file);
}

/* OpenRead through the caches; `parked` allows taking a parked file
   (unbuffered: only for CreateFileA's handles, not for stdio callers). */
static FILE *ProbeRead(const char *hostPath, int parked)
{
    FILE *file;

    if (IsMissing(hostPath))
        return NULL;
#if defined(macintosh)
    if (ListedMissing(hostPath))
        return NULL;
#endif
    if (parked && (file = TakeParked(hostPath)) != NULL)
        return file;
    file = OpenRead(hostPath);
    if (file == NULL)
        AddMissing(hostPath);
    return file;
}

static int Exists(const char *hostPath)
{
    FILE *file = OpenRead(hostPath);

    if (file != NULL) {
        fclose(file);
        return 1;
    }
    return 0;
}

/* perf (Phase 5): RA2_FILE_TRACE=1 (autotest "env RA2_FILE_TRACE 1")
   logs every open and read with its time, to find the loads that stall
   the game loop; the profiler's "file" zone counts the reads. */
static int gFileTrace = -1;

static int File_Trace(void)
{
    if (gFileTrace < 0) {
        const char *value = RA2GetEnv("RA2_FILE_TRACE");
        if (value == NULL)
            return 0; /* asked again until the script sets it */
        gFileTrace = value[0] == '1';
    }
    return gFileTrace;
}

static HANDLE Create_File(LPCSTR name, DWORD access, DWORD share, void *security,
                          DWORD creation, DWORD flags, HANDLE templateFile);

HANDLE CreateFileA(LPCSTR name, DWORD access, DWORD share, void *security,
                  DWORD creation, DWORD flags, HANDLE templateFile)
{
    unsigned long start;
    HANDLE handle;

    if (!File_Trace())
        return Create_File(name, access, share, security, creation, flags, templateFile);
    start = RA2Microseconds();
    handle = Create_File(name, access, share, security, creation, flags, templateFile);
    RA2Log("file: open %s %s %lu us", name ? name : "", handle == INVALID_HANDLE_VALUE ? "missing" : "ok",
           RA2Microseconds() - start);
    return handle;
}

static HANDLE Create_File(LPCSTR name, DWORD access, DWORD share, void *security,
                          DWORD creation, DWORD flags, HANDLE templateFile)
{
    char hostPath[RA2_HOST_PATH];
    const char *mode;
    RA2File *handle;
    FILE *file;
    int exists = 0;

    (void)share;
    (void)security;
    (void)flags;
    (void)templateFile;
    RA2LoadYield();
    if (!RA2TranslatePath(name, hostPath, sizeof(hostPath))) {
        gLastError = ERROR_PATH_NOT_FOUND;
        return INVALID_HANDLE_VALUE;
    }
    if (!(access & GENERIC_WRITE) && creation == OPEN_EXISTING) {
        /* Read-only: one (cached) open is the existence test as well. */
        file = ProbeRead(hostPath, 1);
        if (file == NULL) {
            gLastError = ERROR_FILE_NOT_FOUND;
            return INVALID_HANDLE_VALUE;
        }
        mode = NULL;
    } else {
        RA2IniInvalidate();
        exists = Exists(hostPath);
        file = NULL;
        mode = "rb";
    }
    if (mode == NULL) {
        /* Opened above. */
    } else switch (creation) {
    case CREATE_NEW:
        if (exists) {
            gLastError = ERROR_FILE_EXISTS;
            return INVALID_HANDLE_VALUE;
        }
        mode = "w+b";
        break;
    case CREATE_ALWAYS:
        mode = "w+b";
        break;
    case OPEN_ALWAYS:
        mode = exists ? ((access & GENERIC_WRITE) ? "r+b" : "rb") : "w+b";
        break;
    case TRUNCATE_EXISTING:
        if (!exists) {
            gLastError = ERROR_FILE_NOT_FOUND;
            return INVALID_HANDLE_VALUE;
        }
        mode = "w+b";
        break;
    case OPEN_EXISTING:
    default:
        if (!exists) {
            gLastError = ERROR_FILE_NOT_FOUND;
            return INVALID_HANDLE_VALUE;
        }
        mode = (access & GENERIC_WRITE) ? "r+b" : "rb";
        break;
    }
    if (mode != NULL) {
        file = IsReadMode(mode) ? OpenRead(hostPath) : fopen(hostPath, mode);
        if (file == NULL) {
            gLastError = ERROR_ACCESS_DENIED;
            return INVALID_HANDLE_VALUE;
        }
    }
    setvbuf(file, NULL, _IONBF, 0);
    handle = (RA2File *)calloc(1, sizeof(*handle));
    if (handle == NULL) {
        fclose(file);
        return INVALID_HANDLE_VALUE;
    }
    handle->file = file;
    if (mode == NULL) {
        handle->parkable = 1;
        strcpy(handle->path, hostPath);
    }
    gLastError = ERROR_SUCCESS;
    return (HANDLE)handle;
}

static RA2File *FileFromHandle(HANDLE handle)
{
    if (handle == NULL || handle == INVALID_HANDLE_VALUE) {
        gLastError = ERROR_INVALID_HANDLE;
        return NULL;
    }
    return (RA2File *)handle;
}

/* perf (Phase 5): asynchronous read-ahead (RA2PrefetchFile,
   ra2_platform.h). The game demand-loads some data in the middle of play
   (a building's buildup shape when it is placed: 150-450 KB from RA2.MIX,
   40-430 ms on the PowerBook, more when the disk had idled). The port
   starts that read when the data becomes likely to be needed (the factory
   starts the building) on a second read-only access path with
   PBReadAsync; the game's own ReadFile of the same bytes later waits for
   it if needed and copies them. Same bytes, same order of the game's
   reads; only the disk time moves out of the frame. */
#define PREFETCH_SLOTS 4

static int gPrefetchCount;

#if defined(macintosh)
typedef struct {
    ParamBlockRec block; /* stays put while the read runs */
    short refNum;
    int used;
    unsigned long serial;
    char path[RA2_HOST_PATH];
    long offset;
    unsigned long length;
    unsigned char *buffer;
} RA2Prefetch;

static RA2Prefetch gPrefetch[PREFETCH_SLOTS];
static unsigned long gPrefetchSerial;

static void Prefetch_Release(RA2Prefetch *prefetch)
{
    while (prefetch->block.ioParam.ioResult > 0) {
        /* the read is still running: wait for it */
    }
    FSClose(prefetch->refNum);
    free(prefetch->buffer);
    prefetch->buffer = NULL;
    prefetch->used = 0;
    gPrefetchCount--;
}
#endif

int RA2PrefetchFile(HANDLE handle, unsigned long length)
{
#if defined(macintosh)
    RA2File *file = FileFromHandle(handle);
    RA2Prefetch *slot = NULL;
    Str255 name;
    FSSpec spec;
    size_t pathLength;
    int i;

    if (file == NULL || !file->parkable || file->path[0] == 0 || length == 0)
        return 0;
    pathLength = strlen(file->path);
    if (pathLength > 255)
        return 0;
    for (i = 0; i < PREFETCH_SLOTS; i++) {
        RA2Prefetch *prefetch = &gPrefetch[i];

        if (prefetch->used && prefetch->offset == file->position && prefetch->length >= length &&
            strcmp(prefetch->path, file->path) == 0)
            return 1;
        if (!prefetch->used)
            slot = prefetch;
        else if (slot == NULL || (slot->used && prefetch->serial < slot->serial))
            slot = prefetch;
    }
    if (slot->used)
        Prefetch_Release(slot); /* the oldest one, never taken */
    name[0] = (unsigned char)pathLength;
    memcpy(name + 1, file->path, pathLength);
    if (FSMakeFSSpec(0, 0, name, &spec) != noErr)
        return 0;
    if (FSpOpenDF(&spec, fsRdPerm, &slot->refNum) != noErr)
        return 0;
    slot->buffer = (unsigned char *)malloc(length);
    if (slot->buffer == NULL) {
        FSClose(slot->refNum);
        return 0;
    }
    memset(&slot->block, 0, sizeof(slot->block));
    slot->block.ioParam.ioRefNum = slot->refNum;
    slot->block.ioParam.ioBuffer = (Ptr)slot->buffer;
    slot->block.ioParam.ioReqCount = (long)length;
    slot->block.ioParam.ioPosMode = fsFromStart;
    slot->block.ioParam.ioPosOffset = file->position;
    slot->used = 1;
    slot->serial = ++gPrefetchSerial;
    strcpy(slot->path, file->path);
    slot->offset = file->position;
    slot->length = length;
    gPrefetchCount++;
    PBReadAsync(&slot->block);
    return 1;
#else
    (void)handle;
    (void)length;
    return 0;
#endif
}

/* ReadFile: the bytes of a read-ahead of this file at its file pointer. */
static int Prefetch_Take(RA2File *file, unsigned char *destination, size_t count, size_t *done)
{
#if defined(macintosh)
    int i;

    for (i = 0; i < PREFETCH_SLOTS; i++) {
        RA2Prefetch *prefetch = &gPrefetch[i];
        int ok;

        if (!prefetch->used || prefetch->offset != file->position || prefetch->length < count ||
            strcmp(prefetch->path, file->path) != 0)
            continue;
        while (prefetch->block.ioParam.ioResult > 0) {
            /* the read is still running: wait for it */
        }
        ok = (prefetch->block.ioParam.ioResult == noErr || prefetch->block.ioParam.ioResult == eofErr) &&
             (unsigned long)prefetch->block.ioParam.ioActCount >= count;
        if (ok) {
            memcpy(destination, prefetch->buffer, count);
            file->position += (long)count;
            *done = count;
        }
        Prefetch_Release(prefetch);
        return ok;
    }
#else
    (void)file;
    (void)destination;
    (void)count;
    (void)done;
#endif
    return 0;
}

/* Reads count bytes at the file pointer through the file's buffer. */
static size_t BufferedRead(RA2File *file, unsigned char *destination, size_t count)
{
    size_t done = 0;

    while (done < count) {
        size_t wanted = count - done;
        size_t fill;
        size_t got;

        if (file->bufferLength > 0 && file->position >= file->bufferStart &&
            file->position < file->bufferStart + (long)file->bufferLength) {
            size_t offset = (size_t)(file->position - file->bufferStart);
            size_t available = file->bufferLength - offset;
            size_t part = wanted < available ? wanted : available;

            memcpy(destination + done, file->buffer + offset, part);
            done += part;
            file->position += (long)part;
            continue;
        }
        if (fseek(file->file, file->position, SEEK_SET) != 0) {
            break;
        }
        if (wanted >= RA2_READ_LARGE) {
            got = fread(destination + done, 1, wanted, file->file);
            done += got;
            file->position += (long)got;
            break;
        }
        if (file->buffer == NULL && (file->buffer = (unsigned char *)malloc(RA2_READ_LARGE)) == NULL) {
            got = fread(destination + done, 1, wanted, file->file);
            done += got;
            file->position += (long)got;
            break;
        }
        /* Sequential: this read starts where the buffer ended. */
        fill = file->bufferLength > 0 && file->position == file->bufferStart + (long)file->bufferLength
                   ? RA2_READ_LARGE : RA2_READ_SMALL;
        if (fill < wanted) {
            fill = wanted;
        }
        got = fread(file->buffer, 1, fill, file->file);
        file->bufferStart = file->position;
        file->bufferLength = got;
        if (got == 0) {
            break;
        }
    }
    return done;
}

BOOL ReadFile(HANDLE handle, void *buffer, DWORD count, LPDWORD bytesRead, void *overlapped)
{
    RA2File *file = FileFromHandle(handle);
    size_t done;

    (void)overlapped;
    if (file == NULL) {
        return FALSE;
    }
    RA2LoadYield();
    RA2_PROF_BEGIN(RA2_PROF_FILE);
    if (File_Trace()) {
        unsigned long start = RA2Microseconds();
        long at = file->position;
        int ahead = gPrefetchCount > 0 && file->parkable &&
                    Prefetch_Take(file, (unsigned char *)buffer, count, &done);

        if (!ahead)
            done = BufferedRead(file, (unsigned char *)buffer, count);
        RA2Log("file: read %s at %ld, %lu bytes, %lu us%s", file->path[0] ? file->path : "(written file)", at,
               (unsigned long)count, RA2Microseconds() - start, ahead ? " (read ahead)" : "");
    } else if (gPrefetchCount == 0 || !file->parkable ||
               !Prefetch_Take(file, (unsigned char *)buffer, count, &done)) {
        done = BufferedRead(file, (unsigned char *)buffer, count);
    }
    RA2_PROF_END(RA2_PROF_FILE);
    if (bytesRead) {
        *bytesRead = (DWORD)done;
    }
    /* Like Win32, reading at end of file succeeds with fewer bytes. */
    return done == count || !ferror(file->file);
}

BOOL WriteFile(HANDLE handle, const void *buffer, DWORD count, LPDWORD bytesWritten,
               void *overlapped)
{
    RA2File *file = FileFromHandle(handle);
    size_t done;

    (void)overlapped;
    if (file == NULL) {
        return FALSE;
    }
    file->bufferLength = 0;
    if (fseek(file->file, file->position, SEEK_SET) != 0) {
        return FALSE;
    }
    done = fwrite(buffer, 1, count, file->file);
    file->position += (long)done;
    if (bytesWritten) {
        *bytesWritten = (DWORD)done;
    }
    return done == count;
}

static long FileLength(RA2File *file)
{
    if (fseek(file->file, 0, SEEK_END) != 0) {
        return -1;
    }
    return ftell(file->file);
}

DWORD SetFilePointer(HANDLE handle, LONG distance, PLONG distanceHigh, DWORD method)
{
    RA2File *file = FileFromHandle(handle);
    long position;

    if (distanceHigh) {
        *distanceHigh = 0;
    }
    if (file == NULL) {
        return INVALID_FILE_SIZE;
    }
    if (method == FILE_CURRENT) {
        position = file->position + distance;
    } else if (method == FILE_END) {
        long length = FileLength(file);

        if (length < 0) {
            return INVALID_FILE_SIZE;
        }
        position = length + distance;
    } else {
        position = distance;
    }
    if (position < 0) {
        return INVALID_FILE_SIZE;
    }
    file->position = position;
    return (DWORD)position;
}

DWORD GetFileSize(HANDLE handle, LPDWORD sizeHigh)
{
    RA2File *file = FileFromHandle(handle);
    long size;

    if (sizeHigh) {
        *sizeHigh = 0;
    }
    if (file == NULL || (size = FileLength(file)) < 0) {
        return INVALID_FILE_SIZE;
    }
    return (DWORD)size;
}

BOOL CloseHandle(HANDLE handle)
{
    RA2File *file;

    if (handle == (HANDLE)&gMutex) {
        return TRUE;
    }
    if (handle != NULL && handle != INVALID_HANDLE_VALUE && RA2CloseMapping(handle))
        return TRUE;
    file = FileFromHandle(handle);
    if (file == NULL) {
        return FALSE;
    }
    if (file->parkable)
        Park(file->file, file->path);
    else
        fclose(file->file);
    free(file->buffer);
    free(file);
    return TRUE;
}

BOOL CopyFileA(LPCSTR source, LPCSTR destination, BOOL failIfExists)
{
    char from[RA2_HOST_PATH];
    char to[RA2_HOST_PATH];
    char buffer[4096];
    FILE *input;
    FILE *output;
    size_t count;
    BOOL ok = TRUE;

    RA2IniInvalidate();
    if (!RA2TranslatePath(source, from, sizeof(from)) ||
        !RA2TranslatePath(destination, to, sizeof(to))) {
        return FALSE;
    }
    if (failIfExists && Exists(to)) {
        gLastError = ERROR_FILE_EXISTS;
        return FALSE;
    }
    input = fopen(from, "rb");
    if (input == NULL) {
        gLastError = ERROR_FILE_NOT_FOUND;
        return FALSE;
    }
    output = fopen(to, "wb");
    if (output == NULL) {
        fclose(input);
        gLastError = ERROR_ACCESS_DENIED;
        return FALSE;
    }
    while ((count = fread(buffer, 1, sizeof(buffer), input)) > 0) {
        if (fwrite(buffer, 1, count, output) != count) {
            ok = FALSE;
            break;
        }
    }
    fclose(input);
    fclose(output);
    return ok;
}

/* ------------------------------------------------------------------------
   Time */

/* FILETIME counts 100 ns units since 1601-01-01. */
static void SecondsToFileTime(unsigned long long secondsSince1601, FILETIME *time)
{
    unsigned long long ticks = secondsSince1601 * 10000000ULL;

    time->dwLowDateTime = (DWORD)(ticks & 0xffffffffUL);
    time->dwHighDateTime = (DWORD)(ticks >> 32);
}

BOOL FileTimeToLocalFileTime(const FILETIME *fileTime, FILETIME *localTime)
{
#if defined(macintosh)
    /* Mac OS file dates are already local time. */
    *localTime = *fileTime;
#else
    /* POSIX file times are UTC: add the host's offset, as Windows does. */
    unsigned long long ticks = ((unsigned long long)fileTime->dwHighDateTime << 32) | fileTime->dwLowDateTime;
    time_t now = (time_t)(ticks / 10000000ULL - 11644473600ULL);
    struct tm local;
    long long offset = 0;

    if (localtime_r(&now, &local) != NULL)
        offset = (long long)local.tm_gmtoff;
    ticks += (unsigned long long)(offset * 10000000LL);
    localTime->dwLowDateTime = (DWORD)(ticks & 0xffffffffUL);
    localTime->dwHighDateTime = (DWORD)(ticks >> 32);
#endif
    return TRUE;
}

LONG CompareFileTime(const FILETIME *first, const FILETIME *second)
{
    if (first->dwHighDateTime != second->dwHighDateTime) {
        return first->dwHighDateTime < second->dwHighDateTime ? -1 : 1;
    }
    if (first->dwLowDateTime != second->dwLowDateTime) {
        return first->dwLowDateTime < second->dwLowDateTime ? -1 : 1;
    }
    return 0;
}

/* MS-DOS dates (RawFileClass::Get_Date_Time/Set_Date_Time, game.exe
   0x006392A0/0x006392F0): days since 1601 to a civil date and back. */
static unsigned long long DaysFromCivil(int year, unsigned month, unsigned day)
{
    /* Days since 1601-01-01 (a 400-year cycle start). */
    int y = year - 1601;
    static const unsigned short before[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
    unsigned long long days = (unsigned long long)y * 365 + y / 4 - y / 100 + y / 400;
    int leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;

    days += before[(month - 1) % 12] + (month > 2 && leap ? 1 : 0) + (day - 1);
    return days;
}

BOOL FileTimeToDosDateTime(const FILETIME *fileTime, WORD *dosDate, WORD *dosTime)
{
    unsigned long long ticks = ((unsigned long long)fileTime->dwHighDateTime << 32)
                               | fileTime->dwLowDateTime;
    unsigned long long seconds = ticks / 10000000ULL;
    unsigned long long days = seconds / 86400ULL;
    unsigned long rest = (unsigned long)(seconds % 86400ULL);
    int year = 1601;
    unsigned month = 1;

    while (DaysFromCivil(year + 1, 1, 1) <= days) {
        ++year;
    }
    while (month < 12 && DaysFromCivil(year, month + 1, 1) <= days) {
        ++month;
    }
    if (year < 1980 || year > 2107) {
        return FALSE;
    }
    *dosDate = (WORD)(((year - 1980) << 9) | (month << 5)
                      | (unsigned)(days - DaysFromCivil(year, month, 1) + 1));
    *dosTime = (WORD)(((rest / 3600) << 11) | (((rest / 60) % 60) << 5) | ((rest % 60) / 2));
    return TRUE;
}

BOOL DosDateTimeToFileTime(WORD dosDate, WORD dosTime, FILETIME *fileTime)
{
    unsigned month = (dosDate >> 5) & 15, day = dosDate & 31;
    unsigned long long seconds;

    if (month < 1 || month > 12 || day < 1) {
        return FALSE;
    }
    seconds = DaysFromCivil(1980 + (dosDate >> 9), month, day) * 86400ULL
              + (unsigned long long)(dosTime >> 11) * 3600 + ((dosTime >> 5) & 63) * 60
              + (dosTime & 31) * 2;
    SecondsToFileTime(seconds, fileTime);
    return TRUE;
}

BOOL FileTimeToSystemTime(const FILETIME *fileTime, SYSTEMTIME *systemTime)
{
    unsigned long long ticks = ((unsigned long long)fileTime->dwHighDateTime << 32)
                               | fileTime->dwLowDateTime;
    unsigned long long seconds = ticks / 10000000ULL;
    unsigned long long days = seconds / 86400ULL;
    unsigned long rest = (unsigned long)(seconds % 86400ULL);
    int year = 1601;
    unsigned month = 1;

    while (DaysFromCivil(year + 1, 1, 1) <= days) {
        ++year;
    }
    while (month < 12 && DaysFromCivil(year, month + 1, 1) <= days) {
        ++month;
    }
    systemTime->wYear = (WORD)year;
    systemTime->wMonth = (WORD)month;
    systemTime->wDay = (WORD)(days - DaysFromCivil(year, month, 1) + 1);
    /* 1601-01-01 was a Monday. */
    systemTime->wDayOfWeek = (WORD)((days + 1) % 7);
    systemTime->wHour = (WORD)(rest / 3600);
    systemTime->wMinute = (WORD)((rest / 60) % 60);
    systemTime->wSecond = (WORD)(rest % 60);
    systemTime->wMilliseconds = (WORD)((ticks / 10000ULL) % 1000ULL);
    return TRUE;
}

BOOL SystemTimeToFileTime(const SYSTEMTIME *systemTime, FILETIME *fileTime)
{
    unsigned long long ticks;

    if (systemTime->wMonth < 1 || systemTime->wMonth > 12 || systemTime->wDay < 1) {
        return FALSE;
    }
    ticks = (DaysFromCivil(systemTime->wYear, systemTime->wMonth, systemTime->wDay) * 86400ULL
             + systemTime->wHour * 3600ULL + systemTime->wMinute * 60ULL + systemTime->wSecond)
                * 10000000ULL
            + systemTime->wMilliseconds * 10000ULL;
    fileTime->dwLowDateTime = (DWORD)(ticks & 0xffffffffUL);
    fileTime->dwHighDateTime = (DWORD)(ticks >> 32);
    return TRUE;
}

void GetSystemTime(SYSTEMTIME *result)
{
    FILETIME now;
#if defined(macintosh)
    unsigned long seconds;

    /* Local time (as the file dates, FileTimeToLocalFileTime). */
    GetDateTime(&seconds);
    SecondsToFileTime((unsigned long long)seconds + 9561628800ULL, &now);
#else
    SecondsToFileTime((unsigned long long)time(NULL) + 11644473600ULL, &now);
#endif
    FileTimeToSystemTime(&now, result);
}

int GetDateFormatA(DWORD locale, DWORD flags, const SYSTEMTIME *time, LPCSTR format, LPSTR buffer, int size)
{
    char text[32];
    int length;

    (void)locale;
    (void)flags;
    (void)format;
#if defined(RA2_LANGUAGE_GERMAN)
    sprintf(text, "%02u.%02u.%04u", (unsigned)time->wDay, (unsigned)time->wMonth, (unsigned)time->wYear);
#else
    /* The English build: Windows' en-US short date (M/d/yyyy). */
    sprintf(text, "%u/%u/%04u", (unsigned)time->wMonth, (unsigned)time->wDay, (unsigned)time->wYear);
#endif
    length = (int)strlen(text) + 1;
    if (buffer == NULL || size == 0)
        return length;
    if (size < length)
        return 0;
    memcpy(buffer, text, (size_t)length);
    return length;
}

int GetTimeFormatA(DWORD locale, DWORD flags, const SYSTEMTIME *time, LPCSTR format, LPSTR buffer, int size)
{
    char text[32];
    int length;

    (void)locale;
    (void)flags;
    (void)format;
#if defined(RA2_LANGUAGE_GERMAN)
    sprintf(text, "%02u:%02u:%02u", (unsigned)time->wHour, (unsigned)time->wMinute, (unsigned)time->wSecond);
#else
    /* The English build: Windows' en-US time (h:mm:ss tt). */
    sprintf(text, "%u:%02u:%02u %s", (unsigned)(time->wHour % 12 == 0 ? 12 : time->wHour % 12),
            (unsigned)time->wMinute, (unsigned)time->wSecond, time->wHour < 12 ? "AM" : "PM");
#endif
    length = (int)strlen(text) + 1;
    if (buffer == NULL || size == 0)
        return length;
    if (size < length)
        return 0;
    memcpy(buffer, text, (size_t)length);
    return length;
}

BOOL GetFileInformationByHandle(HANDLE handle, LPBY_HANDLE_FILE_INFORMATION info)
{
    DWORD size;

    if (info == NULL || !GetFileTime(handle, &info->ftCreationTime, &info->ftLastAccessTime,
                                     &info->ftLastWriteTime)) {
        return FALSE;
    }
    size = GetFileSize(handle, &info->nFileSizeHigh);
    info->dwFileAttributes = FILE_ATTRIBUTE_NORMAL;
    info->dwVolumeSerialNumber = 0;
    info->nFileSizeLow = size == INVALID_FILE_SIZE ? 0 : size;
    info->nNumberOfLinks = 1;
    info->nFileIndexHigh = 0;
    info->nFileIndexLow = 0;
    return TRUE;
}

BOOL SetFileTime(HANDLE handle, const FILETIME *creation, const FILETIME *access,
                 const FILETIME *write)
{
    /* stdio handles cannot set dates; accepted and ignored (only the
       original's editor tools use it). */
    (void)creation;
    (void)access;
    (void)write;
    return FileFromHandle(handle) != NULL;
}

/* ------------------------------------------------------------------------
   Directories, attributes, find: File Manager on the Mac, POSIX on hosts */

typedef struct {
    char directory[RA2_HOST_PATH];
    char pattern[RA2_COMPONENT_LENGTH];
#if defined(macintosh)
    short vRefNum;
    long dirID;
    short index;
#else
    /* The names sorted without case, as NTFS and HFS list them (readdir's
       order is the file system's; the userflags' indexes depend on it). */
    struct dirent **names;
    int count;
    int next;
#endif
} RA2Find;

static int WildcardMatch(const char *pattern, const char *name)
{
    if (*pattern == 0) {
        return *name == 0;
    }
    if (*pattern == '*') {
        /* "*.*" matches names without a dot too, as on Windows. */
        if (strcmp(pattern, "*.*") == 0) {
            return 1;
        }
        do {
            if (WildcardMatch(pattern + 1, name)) {
                return 1;
            }
        } while (*name++);
        return 0;
    }
    if (*name == 0) {
        return 0;
    }
    if (*pattern == '?' || tolower((unsigned char)*pattern) == tolower((unsigned char)*name)) {
        return WildcardMatch(pattern + 1, name + 1);
    }
    return 0;
}

static int SplitPattern(LPCSTR pattern, RA2Path *directory, char *filePattern)
{
    if (!ParsePath(pattern, directory) || directory->count == 0) {
        return 0;
    }
    --directory->count;
    strcpy(filePattern, directory->components[directory->count]);
    return 1;
}

#if defined(macintosh)

static void ToPascal(const char *text, Str255 pascalName)
{
    size_t length = strlen(text);

    if (length > 255) {
        length = 255;
    }
    pascalName[0] = (unsigned char)length;
    memcpy(pascalName + 1, text, length);
}

static OSErr MakeSpec(const char *hostPath, FSSpec *spec)
{
    Str255 pascalName;

    ToPascal(hostPath, pascalName);
    return FSMakeFSSpec(0, 0, pascalName, spec);
}

static OSErr CatInfo(const FSSpec *spec, CInfoPBRec *info)
{
    Str255 name;

    memcpy(name, spec->name, (size_t)spec->name[0] + 1);
    memset(info, 0, sizeof(*info));
    info->hFileInfo.ioNamePtr = name;
    info->hFileInfo.ioVRefNum = spec->vRefNum;
    info->hFileInfo.ioDirID = spec->parID;
    return PBGetCatInfoSync(info);
}

/* The directory listings behind ProbeRead's missing-file answers (Mac
   only): the first probe in a folder reads its names (one indexed
   PBGetCatInfo each), and a name that is not among them is missing
   without a File Manager lookup. ASCII names compare case-insensitively
   like HFS; a name with other characters is always looked up. */
#define RA2_LISTINGS 8

typedef struct {
    char directory[RA2_HOST_PATH];
    char **names;   /* lower case, sorted */
    int count;
    int complete;   /* 0: reading failed, the listing answers nothing */
} RA2Listing;

static RA2Listing gListings[RA2_LISTINGS];
static int gListingCount;

static void ClearListings(void)
{
    while (gListingCount > 0) {
        RA2Listing *listing = &gListings[--gListingCount];
        int index;

        for (index = 0; index < listing->count; ++index)
            free(listing->names[index]);
        free(listing->names);
        memset(listing, 0, sizeof(*listing));
    }
}

static int CompareListed(const void *first, const void *second)
{
    return strcmp(*(char *const *)first, *(char *const *)second);
}

static void LowerAscii(char *text)
{
    for (; *text; ++text)
        if (*text >= 'A' && *text <= 'Z')
            *text = (char)(*text + 0x20);
}

/* Reads a folder's names; a folder that does not exist lists none. */
static void ReadListing(RA2Listing *listing)
{
    long dirID = 0;
    short vRefNum = 0;
    int room = 0;
    short index;

    if (strcmp(listing->directory, ":") != 0) {
        FSSpec spec;
        CInfoPBRec info;

        if (MakeSpec(listing->directory, &spec) != noErr || CatInfo(&spec, &info) != noErr ||
            (info.hFileInfo.ioFlAttrib & ioDirMask) == 0) {
            listing->complete = 1;
            return;
        }
        vRefNum = spec.vRefNum;
        dirID = info.dirInfo.ioDrDirID;
    }
    for (index = 1;; ++index) {
        CInfoPBRec info;
        Str255 name;
        char text[64];

        memset(&info, 0, sizeof(info));
        name[0] = 0;
        info.hFileInfo.ioNamePtr = name;
        info.hFileInfo.ioVRefNum = vRefNum;
        info.hFileInfo.ioDirID = dirID;
        info.hFileInfo.ioFDirIndex = index;
        if (PBGetCatInfoSync(&info) != noErr) {
            listing->complete = 1;
            break;
        }
        if (listing->count == room) {
            char **names;

            room = room ? room * 2 : 64;
            names = (char **)realloc(listing->names, (size_t)room * sizeof(char *));
            if (names == NULL)
                break;
            listing->names = names;
        }
        memcpy(text, name + 1, name[0]);
        text[name[0]] = 0;
        LowerAscii(text);
        listing->names[listing->count] = (char *)malloc(strlen(text) + 1);
        if (listing->names[listing->count] == NULL)
            break;
        strcpy(listing->names[listing->count++], text);
    }
    if (listing->count > 1)
        qsort(listing->names, (size_t)listing->count, sizeof(char *), CompareListed);
}

static int ListedMissing(const char *hostPath)
{
    const char *colon = strrchr(hostPath, ':');
    char leaf[64];
    const char *key = leaf;
    const unsigned char *byte;
    size_t directoryLength;
    RA2Listing *listing = NULL;
    int index;

    if (colon == NULL || strlen(colon + 1) >= sizeof(leaf) || colon[1] == 0)
        return 0;
    for (byte = (const unsigned char *)colon + 1; *byte; ++byte)
        if (*byte >= 0x80)
            return 0;
    strcpy(leaf, colon + 1);
    LowerAscii(leaf);
    directoryLength = (size_t)(colon - hostPath) + 1;
    if (directoryLength >= RA2_HOST_PATH)
        return 0;
    for (index = 0; index < gListingCount; ++index) {
        if (strlen(gListings[index].directory) == (directoryLength == 1 ? 1 : directoryLength - 1) &&
            strncmp(gListings[index].directory, hostPath, directoryLength == 1 ? 1 : directoryLength - 1) == 0) {
            listing = &gListings[index];
            break;
        }
    }
    if (listing == NULL) {
        if (gListingCount == RA2_LISTINGS)
            ClearListings();
        listing = &gListings[gListingCount++];
        /* ":" for the application's folder, else ":a:b" without the last colon. */
        if (directoryLength == 1) {
            strcpy(listing->directory, ":");
        } else {
            memcpy(listing->directory, hostPath, directoryLength - 1);
            listing->directory[directoryLength - 1] = 0;
        }
        ReadListing(listing);
    }
    if (!listing->complete)
        return 0;
    return bsearch(&key, listing->names, (size_t)listing->count, sizeof(char *), CompareListed) == NULL;
}

static void FillFindData(const CInfoPBRec *info, const char *name, WIN32_FIND_DATAA *data)
{
    Boolean isDirectory = (info->hFileInfo.ioFlAttrib & ioDirMask) != 0;
    unsigned long modified = isDirectory ? info->dirInfo.ioDrMdDat : info->hFileInfo.ioFlMdDat;

    memset(data, 0, sizeof(*data));
    data->dwFileAttributes = isDirectory ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    if (!isDirectory && (info->hFileInfo.ioFlAttrib & 0x01)) {
        data->dwFileAttributes = FILE_ATTRIBUTE_READONLY;
    }
    data->nFileSizeLow = isDirectory ? 0 : (DWORD)info->hFileInfo.ioFlLgLen;
    /* Mac dates count seconds since 1904-01-01; 1601 -> 1904 is 9561628800 s. */
    SecondsToFileTime((unsigned long long)modified + 9561628800ULL, &data->ftLastWriteTime);
    data->ftCreationTime = data->ftLastWriteTime;
    data->ftLastAccessTime = data->ftLastWriteTime;
    strncpy(data->cFileName, name, sizeof(data->cFileName) - 1);
}

DWORD GetFileAttributesA(LPCSTR name)
{
    char hostPath[RA2_HOST_PATH];
    FSSpec spec;
    CInfoPBRec info;
    WIN32_FIND_DATA data;

    if (!RA2TranslatePath(name, hostPath, sizeof(hostPath)) || MakeSpec(hostPath, &spec) != noErr ||
        CatInfo(&spec, &info) != noErr) {
        gLastError = ERROR_FILE_NOT_FOUND;
        return INVALID_FILE_SIZE;
    }
    FillFindData(&info, "", &data);
    return data.dwFileAttributes;
}

BOOL SetFileAttributesA(LPCSTR name, DWORD attributes)
{
    char hostPath[RA2_HOST_PATH];
    FSSpec spec;

    if (!RA2TranslatePath(name, hostPath, sizeof(hostPath)) || MakeSpec(hostPath, &spec) != noErr) {
        return FALSE;
    }
    if (attributes & FILE_ATTRIBUTE_READONLY) {
        return FSpSetFLock(&spec) == noErr;
    }
    FSpRstFLock(&spec);
    return TRUE;
}

BOOL GetFileTime(HANDLE handle, FILETIME *creation, FILETIME *access, FILETIME *write)
{
    /* stdio handles carry no catalog information; report the current
       time so comparisons stay well defined. Save games store their own
       time stamps, the original only uses this for editor tools. */
    unsigned long now;
    FILETIME time;

    if (FileFromHandle(handle) == NULL) {
        return FALSE;
    }
    GetDateTime(&now);
    SecondsToFileTime((unsigned long long)now + 9561628800ULL, &time);
    if (creation) *creation = time;
    if (access) *access = time;
    if (write) *write = time;
    return TRUE;
}

BOOL DeleteFileA(LPCSTR name)
{
    char hostPath[RA2_HOST_PATH];
    FSSpec spec;

    RA2IniInvalidate();
    if (!RA2TranslatePath(name, hostPath, sizeof(hostPath)) || MakeSpec(hostPath, &spec) != noErr ||
        FSpDelete(&spec) != noErr) {
        gLastError = ERROR_FILE_NOT_FOUND;
        return FALSE;
    }
    return TRUE;
}

BOOL MoveFileA(LPCSTR source, LPCSTR destination)
{
    char from[RA2_HOST_PATH];
    char to[RA2_HOST_PATH];

    RA2IniInvalidate();
    if (!RA2TranslatePath(source, from, sizeof(from)) ||
        !RA2TranslatePath(destination, to, sizeof(to))) {
        return FALSE;
    }
    if (rename(from, to) == 0) {
        return TRUE;
    }
    return CopyFileA(source, destination, TRUE) && DeleteFileA(source);
}

BOOL CreateDirectoryA(LPCSTR name, void *security)
{
    char hostPath[RA2_HOST_PATH];
    FSSpec spec;
    long newDirID;
    OSErr error;

    (void)security;
    RA2IniInvalidate();
    if (!RA2TranslatePath(name, hostPath, sizeof(hostPath))) {
        return FALSE;
    }
    error = MakeSpec(hostPath, &spec);
    if (error == noErr) {
        gLastError = ERROR_ALREADY_EXISTS;
        return FALSE;
    }
    return error == fnfErr && FSpDirCreate(&spec, smSystemScript, &newDirID) == noErr;
}

BOOL RemoveDirectoryA(LPCSTR name)
{
    RA2IniInvalidate();
    return DeleteFileA(name);
}

HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *data)
{
    RA2Path directory;
    RA2Find *find;
    FSSpec spec;
    CInfoPBRec info;

    find = (RA2Find *)calloc(1, sizeof(*find));
    if (find == NULL) {
        return INVALID_HANDLE_VALUE;
    }
    if (!SplitPattern(pattern, &directory, find->pattern) ||
        !HostPath(&directory, find->directory, sizeof(find->directory))) {
        free(find);
        gLastError = ERROR_PATH_NOT_FOUND;
        return INVALID_HANDLE_VALUE;
    }
    if (directory.count == 0) {
        /* The virtual root is the application's default directory. */
        WDPBRec working;

        memset(&working, 0, sizeof(working));
        if (PBHGetVolSync(&working) != noErr) {
            free(find);
            return INVALID_HANDLE_VALUE;
        }
        find->vRefNum = working.ioWDVRefNum;
        find->dirID = working.ioWDDirID;
    } else if (MakeSpec(find->directory, &spec) != noErr || CatInfo(&spec, &info) != noErr ||
               (info.hFileInfo.ioFlAttrib & ioDirMask) == 0) {
        free(find);
        gLastError = ERROR_PATH_NOT_FOUND;
        return INVALID_HANDLE_VALUE;
    } else {
        find->vRefNum = spec.vRefNum;
        find->dirID = info.dirInfo.ioDrDirID;
    }
    if (!FindNextFileA((HANDLE)find, data)) {
        free(find);
        gLastError = ERROR_FILE_NOT_FOUND;
        return INVALID_HANDLE_VALUE;
    }
    return (HANDLE)find;
}

BOOL FindNextFileA(HANDLE handle, WIN32_FIND_DATAA *data)
{
    RA2Find *find = (RA2Find *)handle;

    if (find == NULL || handle == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    for (;;) {
        CInfoPBRec info;
        Str255 name;
        char cName[256];

        memset(&info, 0, sizeof(info));
        name[0] = 0;
        info.hFileInfo.ioNamePtr = name;
        info.hFileInfo.ioVRefNum = find->vRefNum;
        info.hFileInfo.ioDirID = find->dirID;
        info.hFileInfo.ioFDirIndex = ++find->index;
        if (PBGetCatInfoSync(&info) != noErr) {
            gLastError = ERROR_NO_MORE_FILES;
            return FALSE;
        }
        memcpy(cName, name + 1, name[0]);
        cName[name[0]] = 0;
        if (WildcardMatch(find->pattern, cName)) {
            FillFindData(&info, cName, data);
            return TRUE;
        }
    }
}

BOOL FindClose(HANDLE handle)
{
    if (handle == NULL || handle == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    free(handle);
    return TRUE;
}

BOOL GetDiskFreeSpaceA(LPCSTR root, LPDWORD sectorsPerCluster, LPDWORD bytesPerSector,
                      LPDWORD freeClusters, LPDWORD totalClusters)
{
    HParamBlockRec volume;

    (void)root;
    memset(&volume, 0, sizeof(volume));
    volume.volumeParam.ioVolIndex = 0;
    if (PBHGetVInfoSync(&volume) != noErr) {
        return FALSE;
    }
    if (sectorsPerCluster) *sectorsPerCluster = 1;
    if (bytesPerSector) *bytesPerSector = (DWORD)volume.volumeParam.ioVAlBlkSiz;
    if (freeClusters) *freeClusters = (DWORD)volume.volumeParam.ioVFrBlk;
    if (totalClusters) *totalClusters = (DWORD)volume.volumeParam.ioVNmAlBlks;
    return TRUE;
}

DWORD GetTickCount(void)
{
    UnsignedWide now;

    Microseconds(&now);
    return (DWORD)((((unsigned long long)now.hi << 32) | now.lo) / 1000ULL);
}

unsigned long RA2Microseconds(void)
{
    UnsignedWide now;

    Microseconds(&now);
    return (unsigned long)now.lo;
}

/* Waits in place: single ticks with Delay (which does not hand the CPU to
   other processes; they get it only from the event pump), the rest on
   the millisecond clock. The port's background tasks (the stand-ins for
   the game's threads, RA2RunBackgroundTasks) run in between, as the
   threads would while the game sleeps. */
void Sleep(DWORD milliseconds)
{
    DWORD end = GetTickCount() + milliseconds;
    unsigned long unused;

    RA2LogIdle(); /* perf (Phase 5): the buffered debug log */
    RA2RunBackgroundTasks();
    for (;;) {
        long left = (long)(end - GetTickCount());
        if (left <= 0)
            break;
        if (left >= 17)
            Delay(1, &unused);
        RA2RunBackgroundTasks();
    }
}

void GlobalMemoryStatus(MEMORYSTATUS *status)
{
    memset(status, 0, sizeof(*status));
    status->dwLength = sizeof(*status);
    status->dwAvailPhys = (DWORD)FreeMem();
    status->dwTotalPhys = status->dwAvailPhys;
    status->dwAvailVirtual = status->dwAvailPhys;
    status->dwTotalVirtual = status->dwAvailPhys;
}

void OutputDebugStringA(LPCSTR text)
{
    RA2Log("OutputDebugString: %s", text);
}

/* ShellExecuteA "open" of a document: the Finder opens it with its
   application (an 'odoc' Apple Event to the Finder, signature 'MACS'),
   as Explorer does on Windows. Returns > 32 on success like Windows;
   2 (file not found) or 31 (no association) otherwise. */
HINSTANCE ShellExecuteA(HWND window, LPCSTR operation, LPCSTR file, LPCSTR parameters,
                        LPCSTR directory, INT show)
{
    char hostPath[RA2_HOST_PATH];
    OSType finder = 'MACS';
    AEAddressDesc target;
    AppleEvent event, reply;
    AEDescList list;
    AliasHandle alias;
    FSSpec spec;
    OSErr error;

    (void)window; (void)directory; (void)show;
    if (operation == NULL || strcmp(operation, "open") != 0 || file == NULL ||
        (parameters != NULL && parameters[0] != 0)) {
        RA2Log("win32: ShellExecuteA(%s, %s, %s) not supported", operation ? operation : "",
              file ? file : "", parameters ? parameters : "");
        return (HINSTANCE)31;
    }
    if (!RA2TranslatePath(file, hostPath, sizeof(hostPath)) || MakeSpec(hostPath, &spec) != noErr) {
        RA2Log("win32: ShellExecuteA: %s not found", file);
        return (HINSTANCE)2;
    }
    if (NewAlias(NULL, &spec, &alias) != noErr)
        return (HINSTANCE)31;
    error = AECreateDesc(typeApplSignature, &finder, sizeof(finder), &target);
    if (error == noErr) {
        error = AECreateAppleEvent(kCoreEventClass, kAEOpenDocuments, &target, kAutoGenerateReturnID,
                                   kAnyTransactionID, &event);
        if (error == noErr) {
            HLock((Handle)alias);
            error = AECreateList(NULL, 0, false, &list);
            if (error == noErr) {
                error = AEPutPtr(&list, 1, typeAlias, *alias, GetHandleSize((Handle)alias));
                if (error == noErr)
                    error = AEPutParamDesc(&event, keyDirectObject, &list);
                AEDisposeDesc(&list);
            }
            HUnlock((Handle)alias);
            if (error == noErr)
                error = AESend(&event, &reply, kAENoReply, kAENormalPriority, kAEDefaultTimeout, NULL,
                               NULL);
            AEDisposeDesc(&event);
        }
        AEDisposeDesc(&target);
    }
    DisposeHandle((Handle)alias);
    RA2Log("win32: ShellExecuteA(open, %s) -> Finder odoc %d", file, (int)error);
    return (HINSTANCE)(error == noErr ? 42 : 31);
}


#else /* POSIX host build for tests */

static void FillFindDataPosix(const char *path, const char *name, WIN32_FIND_DATAA *data)
{
    struct stat info;

    memset(data, 0, sizeof(*data));
    if (stat(path, &info) == 0) {
        data->dwFileAttributes = S_ISDIR(info.st_mode) ? FILE_ATTRIBUTE_DIRECTORY
                                                       : FILE_ATTRIBUTE_NORMAL;
        data->nFileSizeLow = S_ISDIR(info.st_mode) ? 0 : (DWORD)info.st_size;
        /* 1601 -> 1970 is 11644473600 s. */
        SecondsToFileTime((unsigned long long)info.st_mtime + 11644473600ULL,
                          &data->ftLastWriteTime);
    }
    strncpy(data->cFileName, name, sizeof(data->cFileName) - 1);
}

DWORD GetFileAttributesA(LPCSTR name)
{
    char hostPath[RA2_HOST_PATH];
    WIN32_FIND_DATA data;

    if (!RA2TranslatePath(name, hostPath, sizeof(hostPath)) || access(hostPath, F_OK) != 0) {
        gLastError = ERROR_FILE_NOT_FOUND;
        return INVALID_FILE_SIZE;
    }
    FillFindDataPosix(hostPath, "", &data);
    return data.dwFileAttributes;
}

BOOL SetFileAttributesA(LPCSTR name, DWORD attributes)
{
    (void)name;
    (void)attributes;
    return TRUE;
}

BOOL GetFileTime(HANDLE handle, FILETIME *creation, FILETIME *access, FILETIME *write)
{
    FILETIME stamp;

    if (FileFromHandle(handle) == NULL) {
        return FALSE;
    }
    SecondsToFileTime((unsigned long long)time(NULL) + 11644473600ULL, &stamp);
    if (creation) *creation = stamp;
    if (access) *access = stamp;
    if (write) *write = stamp;
    return TRUE;
}

BOOL DeleteFileA(LPCSTR name)
{
    char hostPath[RA2_HOST_PATH];

    RA2IniInvalidate();
    return RA2TranslatePath(name, hostPath, sizeof(hostPath)) && remove(hostPath) == 0;
}

BOOL MoveFileA(LPCSTR source, LPCSTR destination)
{
    char from[RA2_HOST_PATH];
    char to[RA2_HOST_PATH];

    RA2IniInvalidate();
    return RA2TranslatePath(source, from, sizeof(from)) &&
           RA2TranslatePath(destination, to, sizeof(to)) && rename(from, to) == 0;
}

BOOL CreateDirectoryA(LPCSTR name, void *security)
{
    char hostPath[RA2_HOST_PATH];

    (void)security;
    RA2IniInvalidate();
    return RA2TranslatePath(name, hostPath, sizeof(hostPath)) && mkdir(hostPath, 0777) == 0;
}

BOOL RemoveDirectoryA(LPCSTR name)
{
    char hostPath[RA2_HOST_PATH];

    RA2IniInvalidate();
    return RA2TranslatePath(name, hostPath, sizeof(hostPath)) && rmdir(hostPath) == 0;
}

static int CompareNames(const struct dirent **first, const struct dirent **second)
{
    return strcasecmp((*first)->d_name, (*second)->d_name);
}

static void FreeNames(RA2Find *find)
{
    int i;

    for (i = 0; i < find->count; ++i) {
        free(find->names[i]);
    }
    free(find->names);
}

HANDLE FindFirstFileA(LPCSTR pattern, WIN32_FIND_DATAA *data)
{
    RA2Path directory;
    RA2Find *find = (RA2Find *)calloc(1, sizeof(*find));

    if (find == NULL) {
        return INVALID_HANDLE_VALUE;
    }
    if (!SplitPattern(pattern, &directory, find->pattern) ||
        !HostPath(&directory, find->directory, sizeof(find->directory)) ||
        (find->count = scandir(find->directory, &find->names, NULL, CompareNames)) < 0) {
        free(find);
        gLastError = ERROR_PATH_NOT_FOUND;
        return INVALID_HANDLE_VALUE;
    }
    if (!FindNextFileA((HANDLE)find, data)) {
        FreeNames(find);
        free(find);
        gLastError = ERROR_FILE_NOT_FOUND;
        return INVALID_HANDLE_VALUE;
    }
    return (HANDLE)find;
}

BOOL FindNextFileA(HANDLE handle, WIN32_FIND_DATAA *data)
{
    RA2Find *find = (RA2Find *)handle;
    struct dirent *entry;

    if (find == NULL || handle == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    while (find->next < find->count) {
        entry = find->names[find->next++];
        if (WildcardMatch(find->pattern, entry->d_name)) {
            char path[RA2_HOST_PATH + 256];

            snprintf(path, sizeof(path), "%s/%s", find->directory, entry->d_name);
            FillFindDataPosix(path, entry->d_name, data);
            return TRUE;
        }
    }
    gLastError = ERROR_NO_MORE_FILES;
    return FALSE;
}

BOOL FindClose(HANDLE handle)
{
    RA2Find *find = (RA2Find *)handle;

    if (find == NULL || handle == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    FreeNames(find);
    free(find);
    return TRUE;
}

BOOL GetDiskFreeSpaceA(LPCSTR root, LPDWORD sectorsPerCluster, LPDWORD bytesPerSector,
                      LPDWORD freeClusters, LPDWORD totalClusters)
{
    (void)root;
    if (sectorsPerCluster) *sectorsPerCluster = 1;
    if (bytesPerSector) *bytesPerSector = 4096;
    if (freeClusters) *freeClusters = 262144;
    if (totalClusters) *totalClusters = 262144;
    return TRUE;
}

DWORD GetTickCount(void)
{
    struct timespec now;

    clock_gettime(CLOCK_MONOTONIC, &now);
    return (DWORD)(now.tv_sec * 1000UL + now.tv_nsec / 1000000UL);
}

unsigned long RA2Microseconds(void)
{
    struct timespec now;

    clock_gettime(CLOCK_MONOTONIC, &now);
    return (unsigned long)(now.tv_sec * 1000000UL + now.tv_nsec / 1000UL);
}

/* As on the Mac: the background tasks run while the game sleeps. */
void Sleep(DWORD milliseconds)
{
    DWORD end = GetTickCount() + milliseconds;

    RA2RunBackgroundTasks();
    for (;;) {
        long left = (long)(end - GetTickCount());
        if (left <= 0)
            break;
        usleep((useconds_t)(left > 2 ? 2 : left) * 1000);
        RA2RunBackgroundTasks();
    }
}

void GlobalMemoryStatus(MEMORYSTATUS *status)
{
    memset(status, 0, sizeof(*status));
    status->dwLength = sizeof(*status);
    status->dwTotalPhys = status->dwAvailPhys = 64UL * 1024UL * 1024UL;
    status->dwTotalVirtual = status->dwAvailVirtual = status->dwTotalPhys;
}

void OutputDebugStringA(LPCSTR text)
{
    RA2Log("OutputDebugString: %s", text);
}


/* Host test build: the document is only logged (no desktop to open it). */
HINSTANCE ShellExecuteA(HWND window, LPCSTR operation, LPCSTR file, LPCSTR parameters,
                        LPCSTR directory, INT show)
{
    char hostPath[RA2_HOST_PATH];
    struct stat info;

    (void)window; (void)directory; (void)show;
    if (file == NULL || !RA2TranslatePath(file, hostPath, sizeof(hostPath)) || stat(hostPath, &info) != 0) {
        RA2Log("win32: ShellExecuteA(%s, %s): not found", operation ? operation : "", file ? file : "");
        return (HINSTANCE)2;
    }
    RA2Log("win32: ShellExecuteA(%s, %s, %s) (host: not opened)", operation ? operation : "", file,
          parameters ? parameters : "");
    return (HINSTANCE)42;
}

#endif

/* ------------------------------------------------------------------------
   Mouse */

RA2CursorPosProc gpRA2GetCursorPos;
RA2SetCursorPosProc gpRA2SetCursorPos;

BOOL GetCursorPos(LPPOINT point)
{
    point->x = 0;
    point->y = 0;
    if (gpRA2GetCursorPos) {
        gpRA2GetCursorPos(&point->x, &point->y);
    }
    return TRUE;
}

/* The window covers the screen: screen and client coordinates are the
   same (ClientToScreen adds the window's place, 0). */
BOOL SetCursorPos(int x, int y)
{
    if (gpRA2SetCursorPos)
        gpRA2SetCursorPos(x, y);
    return TRUE;
}

/* ------------------------------------------------------------------------
   Process state */

BOOL SetCurrentDirectoryA(LPCSTR name)
{
    RA2Path previous = gCurrentDirectory;
    RA2Path path;
    DWORD attributes;

    if (!ParsePath(name, &path)) {
        return FALSE;
    }
    gCurrentDirectory = path;
    attributes = GetFileAttributesA(".");
    if (attributes == INVALID_FILE_SIZE || (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        gCurrentDirectory = previous;
        gLastError = ERROR_PATH_NOT_FOUND;
        return FALSE;
    }
    return TRUE;
}

DWORD GetCurrentDirectoryA(DWORD length, LPSTR buffer)
{
    char path[RA2_HOST_PATH];

    FormatWindowsPath(&gCurrentDirectory, path, sizeof(path));
    if (strlen(path) + 1 > length) {
        return (DWORD)strlen(path) + 1;
    }
    strcpy(buffer, path);
    return (DWORD)strlen(path);
}

DWORD GetModuleFileNameA(HINSTANCE module, LPSTR buffer, DWORD length)
{
    /* The application sits in the virtual root. */
    static const char name[] = "\\game.exe";

    (void)module;
    if (length < sizeof(name)) {
        return 0;
    }
    strcpy(buffer, name);
    return (DWORD)strlen(name);
}

/* Mac OS has no process environment. */
DWORD GetEnvironmentVariableA(LPCSTR name, LPSTR buffer, DWORD size)
{
    (void)name;
    if (buffer && size) {
        buffer[0] = 0;
    }
    return 0;
}

DWORD GetLastError(void)
{
    return gLastError;
}

/* Every drive letter is the virtual root (see win32.h). The CD check
   (CdPlayer_CheckDisc) wants its CDRomDrive.cfg letter to be a CD-ROM
   drive; C: stays the fixed disk the game was installed on. */
UINT GetDriveTypeA(LPCSTR root)
{
    if (root == NULL || root[0] == 0 || root[1] != ':') {
        return DRIVE_FIXED;
    }
    return (root[0] == 'c' || root[0] == 'C') ? DRIVE_FIXED : DRIVE_CDROM;
}

/* Windows 98 SE (4.10.2222), the system the game was made for. */
BOOL GetVersionExA(OSVERSIONINFOA *info)
{
    if (info == NULL || info->dwOSVersionInfoSize < sizeof(*info)) {
        return FALSE;
    }
    info->dwMajorVersion = 4;
    info->dwMinorVersion = 10;
    info->dwBuildNumber = 0x040A08AE;
    info->dwPlatformId = VER_PLATFORM_WIN32_WINDOWS;
    strcpy(info->szCSDVersion, " A ");
    return TRUE;
}

/* The game parses its command line for debug switches (WinMain); the Mac
   shell sets them from options.cfg command_line= (RA2SetCommandLine). */
static char gCommandLine[256] = "game.exe";

void RA2SetCommandLine(const char *arguments)
{
    snprintf(gCommandLine, sizeof(gCommandLine), "game.exe %s", arguments);
}

LPSTR GetCommandLineA(void)
{
    return gCommandLine;
}

/* WinMain's lpCmdLine: the command line without the program name. */
LPSTR RA2WinMainArguments(void)
{
    char *arguments = gCommandLine + strlen("game.exe");
    while (*arguments == ' ')
        ++arguments;
    return arguments;
}

int MultiByteToWideChar(UINT codePage, DWORD flags, LPCSTR text, int length, LPWSTR wide, int wideLength)
{
    int count = length < 0 ? (int)strlen(text) + 1 : length, index;

    (void)codePage;
    (void)flags;
    if (wideLength == 0)
        return count;
    if (count > wideLength)
        return 0;
    for (index = 0; index < count; ++index)
        wide[index] = (WCHAR)(unsigned char)text[index];
    return count;
}

HMODULE GetModuleHandleA(LPCSTR name)
{
    (void)name;
    return NULL;
}

HMODULE LoadLibraryA(LPCSTR name)
{
    RA2Log("win32: LoadLibrary(%s): no DLLs on this platform", name ? name : "");
    return NULL;
}

FARPROC GetProcAddress(HMODULE module, LPCSTR name)
{
    (void)module;
    (void)name;
    return NULL;
}

BOOL FreeLibrary(HMODULE module)
{
    (void)module;
    return TRUE;
}

BOOL OffsetRect(LPRECT rect, int dx, int dy)
{
    if (rect == NULL)
        return FALSE;
    rect->left += dx;
    rect->right += dx;
    rect->top += dy;
    rect->bottom += dy;
    return TRUE;
}

/* Only one copy of the application runs; the mutex is never waited on. */
char *_getcwd(char *buffer, int size)
{
    if (buffer == NULL || size <= 0)
        return NULL;
    return GetCurrentDirectoryA((DWORD)size, buffer) ? buffer : NULL;
}

int _chdir(const char *path)
{
    return SetCurrentDirectoryA(path) ? 0 : -1;
}

/* MSVC runtime directory search (io.h) on FindFirstFileA; the times are
   not needed by the game and stay 0. */
static void FillFindDataCrt(const WIN32_FIND_DATAA *data, struct _finddata_t *info)
{
    memset(info, 0, sizeof(*info));
    info->attrib = data->dwFileAttributes;
    info->size = data->nFileSizeLow;
    memcpy(info->name, data->cFileName, sizeof(info->name) - 1);
}

long _findfirst(const char *pattern, struct _finddata_t *info)
{
    WIN32_FIND_DATAA data;
    HANDLE find = FindFirstFileA(pattern, &data);

    if (find == INVALID_HANDLE_VALUE)
        return -1;
    FillFindDataCrt(&data, info);
    return (long)find;
}

int _findnext(long handle, struct _finddata_t *info)
{
    WIN32_FIND_DATAA data;

    if (!FindNextFileA((HANDLE)handle, &data))
        return -1;
    FillFindDataCrt(&data, info);
    return 0;
}

int _findclose(long handle)
{
    return FindClose((HANDLE)handle) ? 0 : -1;
}

HANDLE CreateMutexA(LPSECURITY_ATTRIBUTES attributes, BOOL initialOwner, LPCSTR name)
{
    (void)attributes;
    (void)initialOwner;
    (void)name;
    return (HANDLE)&gMutex;
}
