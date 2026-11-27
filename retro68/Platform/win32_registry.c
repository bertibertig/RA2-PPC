/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: the registry of the Win32 subset (win32.h): the nine ADVAPI32
 * functions game.exe imports (docs/findings.md "Import surface").
 *
 * Mac OS has no registry. The port keeps a small table in memory, seeded
 * with the values Westwood's installer writes and the game reads
 * (HKEY_LOCAL_MACHINE\Software\Westwood\Red Alert 2 and ...\Yuri's
 * Revenge, the same values tools/ra2ref.sh puts into the reference's
 * prefix; the serial is a placeholder, only Westwood Online used it).
 * Writes (RegCreateKeyExA, RegSetValueExA) change the table for the rest
 * of the run and are logged; they are not saved yet, so options the game
 * keeps in the registry start from the seed on every run (Phase 3 decides
 * whether they need a file, docs/todo.md). Names compare without case, as
 * on Windows. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "ra2_platform.h"

#define MAX_KEYS 32
#define MAX_VALUES 128
#define NAME_LENGTH 128
#define DATA_LENGTH 260

typedef struct {
    int used;
    HKEY root;
    char path[NAME_LENGTH]; /* below root, without leading backslash */
} Key;

typedef struct {
    int used;
    int key;                /* index into gKeys */
    char name[NAME_LENGTH]; /* "" is the key's default value */
    DWORD type;
    DWORD size;
    BYTE data[DATA_LENGTH];
} Value;

static Key gKeys[MAX_KEYS];
static Value gValues[MAX_VALUES];
static int gSeeded;

/* Handles of open keys are index + 1 with this tag in the high bits, so
   they never collide with the predefined HKEY_* roots (0x8000000x). */
#define HANDLE_TAG 0x52320000UL /* 'R2' */

static int FindKey(HKEY root, const char *path)
{
    int i;

    for (i = 0; i < MAX_KEYS; ++i)
        if (gKeys[i].used && gKeys[i].root == root && _stricmp(gKeys[i].path, path) == 0)
            return i;
    return -1;
}

static int AddKey(HKEY root, const char *path)
{
    int i = FindKey(root, path);

    if (i >= 0)
        return i;
    for (i = 0; i < MAX_KEYS; ++i) {
        if (!gKeys[i].used) {
            gKeys[i].used = 1;
            gKeys[i].root = root;
            snprintf(gKeys[i].path, sizeof(gKeys[i].path), "%s", path);
            return i;
        }
    }
    RA2LogAlways("registry: table full (%d keys)", MAX_KEYS);
    return -1;
}

static Value *FindValue(int key, const char *name)
{
    int i;

    for (i = 0; i < MAX_VALUES; ++i)
        if (gValues[i].used && gValues[i].key == key && _stricmp(gValues[i].name, name) == 0)
            return &gValues[i];
    return NULL;
}

static LSTATUS SetValue(int key, const char *name, DWORD type, const BYTE *data, DWORD size)
{
    Value *value = FindValue(key, name);
    int i;

    if (size > DATA_LENGTH)
        return ERROR_OUTOFMEMORY;
    for (i = 0; value == NULL && i < MAX_VALUES; ++i)
        if (!gValues[i].used)
            value = &gValues[i];
    if (value == NULL) {
        RA2LogAlways("registry: table full (%d values)", MAX_VALUES);
        return ERROR_OUTOFMEMORY;
    }
    value->used = 1;
    value->key = key;
    snprintf(value->name, sizeof(value->name), "%s", name);
    value->type = type;
    value->size = size;
    if (size)
        memcpy(value->data, data, size);
    return ERROR_SUCCESS;
}

static void SeedString(int key, const char *name, const char *text)
{
    SetValue(key, name, REG_SZ, (const BYTE *)text, (DWORD)strlen(text) + 1);
}

/* REG_DWORD data is little-endian, as RegQueryValueExA hands it to x86
   code; the game reads it into a DWORD, so the port stores it in the
   machine's order (the game code is compiled for the same machine). */
static void SeedDword(int key, const char *name, DWORD number)
{
    SetValue(key, name, REG_DWORD, (const BYTE *)&number, sizeof(number));
}

static void Seed(void)
{
    int key;

    if (gSeeded)
        return;
    gSeeded = 1;
    /* The application stands for RA2.exe in the virtual root (win32.h). */
    key = AddKey(HKEY_LOCAL_MACHINE, "Software\\Westwood\\Red Alert 2");
    if (key >= 0) {
        SeedString(key, "InstallPath", "C:\\RA2.exe");
        SeedString(key, "Serial", "000000000000000000000");
        SeedDword(key, "SKU", 8448);
        SeedDword(key, "Version", 65542);
        SeedString(key, "Name", "Red Alert 2");
    }
    key = AddKey(HKEY_LOCAL_MACHINE, "Software\\Westwood\\Yuri's Revenge");
    if (key >= 0) {
        SeedString(key, "InstallPath", "C:\\RA2MD.exe");
        SeedString(key, "Serial", "000000000000000000000");
    }
}

/* An open key's handle -> (root, path); a predefined root has path "". */
static int Resolve(HKEY key, HKEY *root, char *path, size_t size)
{
    unsigned long handle = (unsigned long)key;

    if ((handle & 0xFFFF0000UL) == HANDLE_TAG) {
        int index = (int)(handle & 0xFFFF) - 1;

        if (index < 0 || index >= MAX_KEYS || !gKeys[index].used)
            return 0;
        *root = gKeys[index].root;
        snprintf(path, size, "%s", gKeys[index].path);
        return 1;
    }
    if (key == HKEY_CLASSES_ROOT || key == HKEY_CURRENT_USER || key == HKEY_LOCAL_MACHINE || key == HKEY_USERS) {
        *root = key;
        path[0] = 0;
        return 1;
    }
    return 0;
}

static int Join(HKEY key, LPCSTR subKey, HKEY *root, char *path, size_t size)
{
    char base[NAME_LENGTH];
    size_t length;

    if (!Resolve(key, root, base, sizeof(base)))
        return 0;
    while (subKey != NULL && *subKey == '\\')
        ++subKey;
    if (subKey == NULL)
        subKey = "";
    length = strlen(base);
    if (length + 1 + strlen(subKey) >= size)
        return 0; /* longer than any key the table holds */
    strcpy(path, base);
    if (length > 0 && *subKey)
        path[length++] = '\\';
    strcpy(path + length, subKey);
    length = strlen(path);
    while (length > 0 && path[length - 1] == '\\')
        path[--length] = 0;
    return 1;
}

static HKEY HandleOf(int index)
{
    return (HKEY)(HANDLE_TAG | (unsigned long)(index + 1));
}

static int IndexOf(HKEY key)
{
    HKEY root;
    char path[NAME_LENGTH];

    if (!Resolve(key, &root, path, sizeof(path)))
        return -1;
    return FindKey(root, path);
}

LSTATUS RegOpenKeyExA(HKEY key, LPCSTR subKey, DWORD options, DWORD access, HKEY *result)
{
    HKEY root;
    char path[NAME_LENGTH];
    int index;

    (void)options; (void)access;
    Seed();
    if (result)
        *result = NULL;
    if (!Join(key, subKey, &root, path, sizeof(path)))
        return ERROR_INVALID_HANDLE;
    if ((index = FindKey(root, path)) < 0) {
        RA2Log("registry: RegOpenKeyExA(%s): no such key", path);
        return ERROR_FILE_NOT_FOUND;
    }
    if (result)
        *result = HandleOf(index);
    return ERROR_SUCCESS;
}

LSTATUS RegCreateKeyExA(HKEY key, LPCSTR subKey, DWORD reserved, LPSTR className, DWORD options,
                        DWORD access, void *security, HKEY *result, LPDWORD disposition)
{
    HKEY root;
    char path[NAME_LENGTH];
    int index, existed;

    (void)reserved; (void)className; (void)options; (void)access; (void)security;
    Seed();
    if (result)
        *result = NULL;
    if (!Join(key, subKey, &root, path, sizeof(path)))
        return ERROR_INVALID_HANDLE;
    existed = FindKey(root, path) >= 0;
    if ((index = AddKey(root, path)) < 0)
        return ERROR_OUTOFMEMORY;
    if (!existed)
        RA2Log("registry: key %s created (in memory)", path);
    if (disposition)
        *disposition = existed ? REG_OPENED_EXISTING_KEY : REG_CREATED_NEW_KEY;
    if (result)
        *result = HandleOf(index);
    return ERROR_SUCCESS;
}

LSTATUS RegQueryValueExA(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, BYTE *data,
                         LPDWORD size)
{
    int index;
    Value *value;

    (void)reserved;
    Seed();
    if ((index = IndexOf(key)) < 0)
        return ERROR_INVALID_HANDLE;
    if ((value = FindValue(index, name ? name : "")) == NULL) {
        RA2Log("registry: RegQueryValueExA(%s, %s): no such value", gKeys[index].path, name ? name : "");
        return ERROR_FILE_NOT_FOUND;
    }
    if (type)
        *type = value->type;
    if (data != NULL) {
        if (size == NULL)
            return ERROR_INVALID_PARAMETER;
        if (*size < value->size) {
            *size = value->size;
            return ERROR_MORE_DATA;
        }
        memcpy(data, value->data, value->size);
    }
    if (size)
        *size = value->size;
    return ERROR_SUCCESS;
}

LSTATUS RegSetValueExA(HKEY key, LPCSTR name, DWORD reserved, DWORD type, const BYTE *data, DWORD size)
{
    int index;

    (void)reserved;
    Seed();
    if ((index = IndexOf(key)) < 0)
        return ERROR_INVALID_HANDLE;
    RA2Log("registry: %s\\%s set (type %lu, %lu bytes, in memory)", gKeys[index].path, name ? name : "",
           (unsigned long)type, (unsigned long)size);
    return SetValue(index, name ? name : "", type, data, size);
}

LSTATUS RegDeleteValueA(HKEY key, LPCSTR name)
{
    int index;
    Value *value;

    Seed();
    if ((index = IndexOf(key)) < 0)
        return ERROR_INVALID_HANDLE;
    if ((value = FindValue(index, name ? name : "")) == NULL)
        return ERROR_FILE_NOT_FOUND;
    value->used = 0;
    return ERROR_SUCCESS;
}

/* Deletes a key without subkeys (Windows NT refuses keys that have
   subkeys; the game deletes leaf keys only). */
LSTATUS RegDeleteKeyA(HKEY key, LPCSTR subKey)
{
    HKEY root;
    char path[NAME_LENGTH];
    int index, i;

    Seed();
    if (!Join(key, subKey, &root, path, sizeof(path)))
        return ERROR_INVALID_HANDLE;
    if ((index = FindKey(root, path)) < 0)
        return ERROR_FILE_NOT_FOUND;
    for (i = 0; i < MAX_VALUES; ++i)
        if (gValues[i].used && gValues[i].key == index)
            gValues[i].used = 0;
    gKeys[index].used = 0;
    return ERROR_SUCCESS;
}

/* The direct subkeys of key, in table order. */
static const char *Subkey(int parent, HKEY root, DWORD wanted, DWORD *count)
{
    const char *base = parent >= 0 ? gKeys[parent].path : "";
    size_t length = strlen(base);
    int i;

    *count = 0;
    for (i = 0; i < MAX_KEYS; ++i) {
        const char *rest;

        if (!gKeys[i].used || gKeys[i].root != root || i == parent)
            continue;
        if (length > 0 && (_strnicmp(gKeys[i].path, base, length) != 0 || gKeys[i].path[length] != '\\'))
            continue;
        rest = gKeys[i].path + (length > 0 ? length + 1 : 0);
        if (strchr(rest, '\\') != NULL)
            continue; /* deeper; the table holds every level the game made */
        if ((*count)++ == wanted)
            return rest;
    }
    return NULL;
}

LSTATUS RegEnumKeyExA(HKEY key, DWORD index, LPSTR name, LPDWORD nameLength, LPDWORD reserved,
                      LPSTR className, LPDWORD classLength, FILETIME *lastWrite)
{
    HKEY root;
    char path[NAME_LENGTH];
    const char *found;
    DWORD count;

    (void)reserved;
    Seed();
    if (!Resolve(key, &root, path, sizeof(path)))
        return ERROR_INVALID_HANDLE;
    found = Subkey(FindKey(root, path), root, index, &count);
    if (found == NULL)
        return ERROR_NO_MORE_ITEMS;
    if (name == NULL || nameLength == NULL || *nameLength <= strlen(found))
        return ERROR_MORE_DATA;
    strcpy(name, found);
    *nameLength = (DWORD)strlen(found);
    if (className && classLength && *classLength)
        className[0] = 0;
    if (classLength)
        *classLength = 0;
    if (lastWrite)
        lastWrite->dwLowDateTime = lastWrite->dwHighDateTime = 0;
    return ERROR_SUCCESS;
}

LSTATUS RegQueryInfoKeyA(HKEY key, LPSTR className, LPDWORD classLength, LPDWORD reserved,
                         LPDWORD subKeys, LPDWORD maxSubKeyLength, LPDWORD maxClassLength,
                         LPDWORD values, LPDWORD maxValueNameLength, LPDWORD maxValueLength,
                         LPDWORD securityDescriptor, FILETIME *lastWrite)
{
    HKEY root;
    char path[NAME_LENGTH];
    int index, i;
    DWORD count = 0, longest = 0, valueCount = 0, longestName = 0, longestData = 0, n;
    const char *sub;

    (void)reserved;
    Seed();
    if (!Resolve(key, &root, path, sizeof(path)))
        return ERROR_INVALID_HANDLE;
    index = FindKey(root, path);
    for (n = 0; (sub = Subkey(index, root, n, &count)) != NULL; ++n)
        if (strlen(sub) > longest)
            longest = (DWORD)strlen(sub);
    for (i = 0; index >= 0 && i < MAX_VALUES; ++i) {
        if (!gValues[i].used || gValues[i].key != index)
            continue;
        ++valueCount;
        if (strlen(gValues[i].name) > longestName)
            longestName = (DWORD)strlen(gValues[i].name);
        if (gValues[i].size > longestData)
            longestData = gValues[i].size;
    }
    if (className && classLength && *classLength)
        className[0] = 0;
    if (classLength)
        *classLength = 0;
    if (subKeys)
        *subKeys = n;
    if (maxSubKeyLength)
        *maxSubKeyLength = longest;
    if (maxClassLength)
        *maxClassLength = 0;
    if (values)
        *values = valueCount;
    if (maxValueNameLength)
        *maxValueNameLength = longestName;
    if (maxValueLength)
        *maxValueLength = longestData;
    if (securityDescriptor)
        *securityDescriptor = 0;
    if (lastWrite)
        lastWrite->dwLowDateTime = lastWrite->dwHighDateTime = 0;
    return ERROR_SUCCESS;
}

LSTATUS RegCloseKey(HKEY key)
{
    (void)key;
    return ERROR_SUCCESS;
}
