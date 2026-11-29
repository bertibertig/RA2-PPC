/* RA2 PPC, GNU General Public License version 3 (LICENSE). */
/* RA2 PPC: GetPrivateProfileStringA/IntA and WritePrivateProfileStringA
 * with the Windows 9x semantics the game relies on (its .cfg files are
 * INI files; Game_LoadConfig alone makes ~170 lookups at startup).
 *
 * - Sections and keys match case-insensitively; the first match wins.
 * - Values lose surrounding blanks and one pair of matching quotes.
 * - A NULL section lists the section names, a NULL key the keys of the
 *   section, each terminated by 0 and the list by a second 0.
 * - Writing creates the file, the section and the key as needed; a NULL
 *   value deletes the key, a NULL key the section. Lines end in CR LF.
 *
 * Parsed files are cached (re-reading a file per lookup cost seconds on
 * the PowerBook); win32_file.c drops the cache whenever a file is
 * written, deleted or renamed. */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "ra2_platform.h"

void RA2IniInvalidate(void);
void RA2FileCacheInvalidate(void); /* win32_file.c */

#define RA2_INI_CACHE 8
#define RA2_INI_PATH 512

typedef struct {
    char path[RA2_INI_PATH];
    char *text;   /* whole file, 0-terminated; NULL: file missing */
    long length;
    unsigned age;
    int used;
} RA2IniFile;

static RA2IniFile gCache[RA2_INI_CACHE];
static unsigned gAge;

static void FreeEntry(RA2IniFile *entry)
{
    free(entry->text);
    memset(entry, 0, sizeof(*entry));
}

void RA2IniInvalidate(void)
{
    int index;

    RA2FileCacheInvalidate();
    for (index = 0; index < RA2_INI_CACHE; ++index) {
        if (gCache[index].used)
            FreeEntry(&gCache[index]);
    }
}

static RA2IniFile *Load(LPCSTR fileName)
{
    char path[RA2_INI_PATH];
    RA2IniFile *entry = NULL;
    FILE *file;
    int index;

    if (fileName == NULL || !RA2TranslatePath(fileName, path, sizeof(path)))
        return NULL;
    for (index = 0; index < RA2_INI_CACHE; ++index) {
        if (gCache[index].used && strcmp(gCache[index].path, path) == 0) {
            gCache[index].age = ++gAge;
            return &gCache[index];
        }
    }
    for (index = 0; index < RA2_INI_CACHE; ++index) {
        if (!gCache[index].used) {
            entry = &gCache[index];
            break;
        }
        if (entry == NULL || gCache[index].age < entry->age)
            entry = &gCache[index];
    }
    FreeEntry(entry);
    entry->used = 1;
    entry->age = ++gAge;
    strcpy(entry->path, path);
    file = fopen(path, "rb");
    if (file == NULL)
        return entry;
    fseek(file, 0, SEEK_END);
    entry->length = ftell(file);
    fseek(file, 0, SEEK_SET);
    entry->text = (char *)malloc((size_t)entry->length + 1);
    if (entry->text == NULL || fread(entry->text, 1, (size_t)entry->length, file) != (size_t)entry->length) {
        free(entry->text);
        entry->text = NULL;
        entry->length = 0;
    } else {
        entry->text[entry->length] = 0;
    }
    fclose(file);
    return entry;
}

/* One line of the file: [start, end) without the line break. */
typedef struct {
    const char *start;
    const char *end;
    const char *next;
} Line;

static int NextLine(const char *cursor, Line *line)
{
    if (cursor == NULL || *cursor == 0)
        return 0;
    line->start = cursor;
    while (*cursor && *cursor != '\n' && *cursor != '\r')
        ++cursor;
    line->end = cursor;
    if (*cursor == '\r')
        ++cursor;
    if (*cursor == '\n')
        ++cursor;
    line->next = cursor;
    return 1;
}

static void Trim(const char **start, const char **end)
{
    while (*start < *end && isspace((unsigned char)**start))
        ++*start;
    while (*end > *start && isspace((unsigned char)(*end)[-1]))
        --*end;
}

static int SameName(const char *start, const char *end, LPCSTR name)
{
    size_t length = (size_t)(end - start);

    return strlen(name) == length && _strnicmp(start, name, length) == 0;
}

/* The section name of a "[name]" line, or 0. */
static int SectionLine(const Line *line, const char **nameStart, const char **nameEnd)
{
    const char *start = line->start, *end = line->end, *close;

    Trim(&start, &end);
    if (start == end || *start != '[')
        return 0;
    close = start + 1;
    while (close < end && *close != ']')
        ++close;
    *nameStart = start + 1;
    *nameEnd = close;
    Trim(nameStart, nameEnd);
    return 1;
}

/* The key and value of a "key=value" line, or 0. */
static int KeyLine(const Line *line, const char **keyStart, const char **keyEnd,
                   const char **valueStart, const char **valueEnd)
{
    const char *equals = line->start;

    while (equals < line->end && *equals != '=')
        ++equals;
    if (equals == line->end)
        return 0;
    *keyStart = line->start;
    *keyEnd = equals;
    Trim(keyStart, keyEnd);
    *valueStart = equals + 1;
    *valueEnd = line->end;
    Trim(valueStart, valueEnd);
    return 1;
}

static DWORD CopyOut(LPSTR buffer, DWORD size, const char *start, const char *end)
{
    DWORD length = (DWORD)(end - start);

    if (length > size - 1)
        length = size - 1;
    memcpy(buffer, start, length);
    buffer[length] = 0;
    return length;
}

/* Appends name to a double-0-terminated list; returns the new length. */
static DWORD AppendName(LPSTR buffer, DWORD size, DWORD used, const char *start, const char *end)
{
    DWORD length = (DWORD)(end - start);

    if (size < 2)
        return used;
    if (used + length + 2 > size)
        length = size - used >= 2 ? size - used - 2 : 0;
    memcpy(buffer + used, start, length);
    used += length;
    buffer[used++] = 0;
    buffer[used] = 0;
    return used;
}

DWORD GetPrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR defaultValue, LPSTR buffer,
                               DWORD size, LPCSTR fileName)
{
    RA2IniFile *file;
    const char *cursor;
    const char *nameStart, *nameEnd, *keyStart, *keyEnd, *valueStart, *valueEnd;
    int inSection = 0;
    DWORD listed = 0;
    Line line;

    if (buffer == NULL || size == 0)
        return 0;
    buffer[0] = 0;
    if (size > 1)
        buffer[1] = 0;
    file = Load(fileName);
    cursor = file ? file->text : NULL;
    while (NextLine(cursor, &line)) {
        cursor = line.next;
        if (SectionLine(&line, &nameStart, &nameEnd)) {
            if (section == NULL)
                listed = AppendName(buffer, size, listed, nameStart, nameEnd);
            else if (inSection && key != NULL)
                break;
            inSection = section != NULL && SameName(nameStart, nameEnd, section);
            continue;
        }
        if (!inSection || !KeyLine(&line, &keyStart, &keyEnd, &valueStart, &valueEnd))
            continue;
        if (key == NULL) {
            listed = AppendName(buffer, size, listed, keyStart, keyEnd);
            continue;
        }
        if (SameName(keyStart, keyEnd, key)) {
            if (valueEnd - valueStart >= 2 && (*valueStart == '"' || *valueStart == '\'') &&
                valueEnd[-1] == *valueStart) {
                ++valueStart;
                --valueEnd;
            }
            return CopyOut(buffer, size, valueStart, valueEnd);
        }
    }
    if (section == NULL || key == NULL)
        return listed ? listed - 1 : 0;
    {
        const char *start = defaultValue ? defaultValue : "";
        const char *end = start + strlen(start);

        /* Windows drops trailing blanks of the default. */
        while (end > start && end[-1] == ' ')
            --end;
        return CopyOut(buffer, size, start, end);
    }
}

/* All "key=value" lines of a section (comments included, as Windows
   returns them), each 0-terminated, the list ending in a second 0.
   Returns the length without the final 0, or size - 2 when truncated. */
DWORD GetPrivateProfileSectionA(LPCSTR section, LPSTR buffer, DWORD size, LPCSTR fileName)
{
    RA2IniFile *file;
    const char *cursor, *nameStart, *nameEnd;
    int inSection = 0;
    DWORD used = 0;
    Line line;

    if (buffer == NULL || size < 2)
        return 0;
    buffer[0] = buffer[1] = 0;
    file = Load(fileName);
    cursor = file ? file->text : NULL;
    while (NextLine(cursor, &line)) {
        const char *start = line.start, *end = line.end;
        cursor = line.next;
        if (SectionLine(&line, &nameStart, &nameEnd)) {
            if (inSection)
                break;
            inSection = SameName(nameStart, nameEnd, section);
            continue;
        }
        Trim(&start, &end);
        if (!inSection || start == end)
            continue;
        if (used + (DWORD)(end - start) + 2 > size) {
            used = AppendName(buffer, size, used, start, end);
            return size - 2;
        }
        used = AppendName(buffer, size, used, start, end);
    }
    return used ? used - 1 : 0;
}

UINT GetPrivateProfileIntA(LPCSTR section, LPCSTR key, int defaultValue, LPCSTR fileName)
{
    char value[64];
    const char *cursor = value;
    int negative = 0;
    UINT result = 0;

    if (GetPrivateProfileStringA(section, key, "", value, sizeof(value), fileName) == 0)
        return (UINT)defaultValue;
    if (*cursor == '-') {
        negative = 1;
        ++cursor;
    }
    if (!isdigit((unsigned char)*cursor))
        return 0;
    while (isdigit((unsigned char)*cursor))
        result = result * 10 + (UINT)(*cursor++ - '0');
    return negative ? (UINT)-(int)result : result;
}

static void Emit(FILE *file, const char *start, const char *end)
{
    fwrite(start, 1, (size_t)(end - start), file);
    fputs("\r\n", file);
}

BOOL WritePrivateProfileStringA(LPCSTR section, LPCSTR key, LPCSTR value, LPCSTR fileName)
{
    RA2IniFile *entry;
    char path[RA2_INI_PATH];
    char *text = NULL;
    const char *cursor;
    const char *nameStart, *nameEnd, *keyStart, *keyEnd, *valueStart, *valueEnd;
    int inSection = 0, sectionSeen = 0, done = 0;
    FILE *file;
    Line line;

    if (section == NULL || fileName == NULL)
        return FALSE;
    entry = Load(fileName);
    if (entry == NULL)
        return FALSE;
    strcpy(path, entry->path);
    if (entry->text) {
        text = (char *)malloc((size_t)entry->length + 1);
        if (text == NULL)
            return FALSE;
        memcpy(text, entry->text, (size_t)entry->length + 1);
    }
    RA2IniInvalidate();
    file = fopen(path, "wb");
    if (file == NULL) {
        free(text);
        return FALSE;
    }
    cursor = text;
    while (NextLine(cursor, &line)) {
        cursor = line.next;
        if (SectionLine(&line, &nameStart, &nameEnd)) {
            if (inSection && !done && key && value) {
                fprintf(file, "%s=%s\r\n", key, value);
                done = 1;
            }
            inSection = !done && SameName(nameStart, nameEnd, section);
            sectionSeen |= inSection;
            if (inSection && key == NULL) {
                done = 1;
                continue;
            }
            Emit(file, line.start, line.end);
            continue;
        }
        if (inSection && key == NULL)
            continue; /* the deleted section's lines */
        if (inSection && !done && KeyLine(&line, &keyStart, &keyEnd, &valueStart, &valueEnd) &&
            SameName(keyStart, keyEnd, key)) {
            if (value)
                fprintf(file, "%s=%s\r\n", key, value);
            done = 1;
            continue;
        }
        Emit(file, line.start, line.end);
    }
    if (!done && key && value) {
        if (!sectionSeen)
            fprintf(file, "[%s]\r\n", section);
        fprintf(file, "%s=%s\r\n", key, value);
    }
    fclose(file);
    free(text);
    return TRUE;
}
