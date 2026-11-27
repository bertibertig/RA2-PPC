/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: file mappings (CreateFileMappingA, MapViewOfFile(Ex),
 * UnmapViewOfFile), taken over from Siedler 4 PPC, where the game mapped
 * whole graphics files read-only. game.exe imports MapViewOfFileEx and
 * UnmapViewOfFile (docs/findings.md "Import surface"); who calls them and
 * how is still to be analysed (docs/todo.md).
 *
 * Mac OS 9 has no mapped files. A view is the requested range read into
 * memory when it is mapped. As on Windows, a mapping keeps its file open:
 * the game may close the file handle between CreateFileMapping and
 * MapViewOfFile; the file is closed with the mapping. This keeps the
 * Win32 semantics exactly; the memory it costs is logged (total of live
 * views). Write access is refused (no view is written back). */

#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "ra2_platform.h"

#define MAPPING_MAGIC 0x52324D50UL /* 'R2MP' */
#define MAX_VIEWS 64

typedef struct {
    unsigned long magic;
    HANDLE file;
    DWORD size;
    int fileClosed;   /* the game closed the file; close it with the mapping */
} Mapping;

static Mapping *gMappings[MAX_VIEWS];

typedef struct {
    void *data;
    DWORD size;
} View;

static View gViews[MAX_VIEWS];
static unsigned long gMappedBytes, gPeakBytes;

HANDLE CreateFileMappingA(HANDLE file, void *security, DWORD protect, DWORD sizeHigh, DWORD sizeLow, LPCSTR name)
{
    Mapping *mapping;
    DWORD size;
    int slot;

    (void)security;
    (void)name;
    if (protect != PAGE_READONLY || sizeHigh != 0) {
        RA2Log("win32: CreateFileMappingA protect 0x%lx unsupported", (unsigned long)protect);
        return NULL;
    }
    size = sizeLow ? sizeLow : GetFileSize(file, NULL);
    if (size == INVALID_FILE_SIZE)
        return NULL;
    mapping = (Mapping *)malloc(sizeof(Mapping));
    if (mapping == NULL)
        return NULL;
    mapping->magic = MAPPING_MAGIC;
    mapping->file = file;
    mapping->size = size;
    mapping->fileClosed = 0;
    for (slot = 0; slot < MAX_VIEWS && gMappings[slot]; ++slot)
        ;
    if (slot == MAX_VIEWS) {
        free(mapping);
        return NULL;
    }
    gMappings[slot] = mapping;
    return (HANDLE)mapping;
}

void *MapViewOfFile(HANDLE handle, DWORD access, DWORD offsetHigh, DWORD offsetLow, DWORD bytes)
{
    Mapping *mapping = (Mapping *)handle;
    DWORD read = 0;
    int slot;
    void *data;

    if (mapping == NULL || mapping->magic != MAPPING_MAGIC || offsetHigh != 0 || offsetLow > mapping->size ||
        (access & FILE_MAP_WRITE))
        return NULL;
    if (bytes == 0)
        bytes = mapping->size - offsetLow;
    for (slot = 0; slot < MAX_VIEWS && gViews[slot].data; ++slot)
        ;
    if (slot == MAX_VIEWS || (data = malloc(bytes ? bytes : 1)) == NULL) {
        RA2LogAlways("win32: MapViewOfFile of %lu bytes failed (%lu bytes mapped)", (unsigned long)bytes,
                    gMappedBytes);
        return NULL;
    }
    if (SetFilePointer(mapping->file, (LONG)offsetLow, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER ||
        !ReadFile(mapping->file, data, bytes, &read, NULL) || read != bytes) {
        free(data);
        return NULL;
    }
    gViews[slot].data = data;
    gViews[slot].size = bytes;
    gMappedBytes += bytes;
    if (gMappedBytes > gPeakBytes)
        gPeakBytes = gMappedBytes;
    RA2Log("win32: MapViewOfFile %lu bytes (live views %lu bytes, peak %lu)", (unsigned long)bytes, gMappedBytes,
          gPeakBytes);
    return data;
}

void *MapViewOfFileEx(HANDLE handle, DWORD access, DWORD offsetHigh, DWORD offsetLow, DWORD bytes, void *base)
{
    if (base != NULL)
        RA2Log("win32: MapViewOfFileEx base %p ignored", base);
    return MapViewOfFile(handle, access, offsetHigh, offsetLow, bytes);
}

BOOL UnmapViewOfFile(const void *address)
{
    int slot;

    for (slot = 0; slot < MAX_VIEWS; ++slot) {
        if (gViews[slot].data == address && address != NULL) {
            free(gViews[slot].data);
            gMappedBytes -= gViews[slot].size;
            gViews[slot].data = NULL;
            gViews[slot].size = 0;
            return TRUE;
        }
    }
    return FALSE;
}

/* CloseHandle (win32_file.c) asks here first: a mapping, or a file a
 * mapping still needs (closed later with the mapping). */
int RA2CloseMapping(void *handle)
{
    Mapping *mapping = (Mapping *)handle;
    HANDLE file;
    int slot, closeFile;

    for (slot = 0; slot < MAX_VIEWS; ++slot)
        if (gMappings[slot] && gMappings[slot]->file == handle && !gMappings[slot]->fileClosed) {
            gMappings[slot]->fileClosed = 1;
            return TRUE;
        }
    for (slot = 0; slot < MAX_VIEWS && gMappings[slot] != mapping; ++slot)
        ;
    if (mapping == NULL || slot == MAX_VIEWS || mapping->magic != MAPPING_MAGIC)
        return FALSE;
    gMappings[slot] = NULL;
    file = mapping->file;
    closeFile = mapping->fileClosed;
    mapping->magic = 0;
    free(mapping);
    if (closeFile)
        CloseHandle(file);
    return TRUE;
}
