// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// AudioIDXData of game.exe 1.006 (names from YRpp): the sample bank,
// audio.idx (the directory) and audio.bag (the sample data), both in
// LANGUAGE.MIX's AUDIO.MIX. Format: re/formats/audio.md. File name
// inferred.

#include "Audio.h"

#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "Ccfile.h"
#include "Wwqsort.h"
#include "ra2_platform.h"

namespace {

unsigned Get_LE32(unsigned char const *p)
{
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}

// The exe sorts and searches with strcmpi on the entries (the name is
// their first field).
int Compare_Entries(void const *left, void const *right)
{
    return _stricmp(((AudioIDXData::Entry const *)left)->Name, ((AudioIDXData::Entry const *)right)->Name);
}

// One directory entry from its little-endian bytes.
void Read_Entry(AudioIDXData::Entry &entry, unsigned char const *bytes, bool chunk)
{
    memcpy(entry.Name, bytes, 16);
    entry.Name[15] = '\0';
    entry.Offset = Get_LE32(bytes + 16);
    entry.Size = Get_LE32(bytes + 20);
    entry.Rate = Get_LE32(bytes + 24);
    entry.Flags = Get_LE32(bytes + 28);
    entry.ChunkSize = chunk ? Get_LE32(bytes + 32) : 0;
}

void Replace_Extension(char *name, char const *extension)
{
    char *dot = strrchr(name, '.');
    if (dot != 0)
        *dot = '\0';
    strcat(name, extension);
}

} // namespace

// game.exe 0x004011C0: `name`.idx read and sorted by name, `name`.bag
// kept open. Version 1 entries are 32 bytes (no chunk size), version 2
// entries 36. `folder` names a folder of loose WAVs ("directory mode");
// RA2 passes NULL, and the port leaves that mode out. NULL on failure.
AudioIDXData *AudioIDXData::Create(char const *name, char const *folder)
{
    char path[260];
    AudioIDXData *data = new AudioIDXData;
    strncpy(path, name, sizeof(path) - 8);
    path[sizeof(path) - 8] = '\0';
    Replace_Extension(path, ".idx");
    CCFileClass index(path);
    bool ok = false;
    if (index.Is_Available()) {
        Replace_Extension(path, ".bag");
        data->Bag = new CCFileClass(path);
        if (data->Bag->Is_Available()) {
            index.Open(READ);
            data->Bag->Open(READ);
            unsigned char header[12];
            if (index.Read(header, 12) == 12) {
                unsigned version = Get_LE32(header + 4);
                data->Count = (int)Get_LE32(header + 8);
                ok = true;
                if (data->Count > 0) {
                    data->Entries = (Entry *)calloc(data->Count, sizeof(Entry));
                    int size = version == 1 ? 32 : 36;
                    unsigned char bytes[36];
                    for (int i = 0; i < data->Count && ok; i++) {
                        if (data->Entries == 0 || index.Read(bytes, size) != size)
                            ok = false;
                        else
                            Read_Entry(data->Entries[i], bytes, version != 1);
                    }
                }
                if (ok) {
                    WW_qsort(data->Entries, data->Count, sizeof(Entry), Compare_Entries);
                    data->DirectoryMode = false;
                    if (folder != 0)
                        RA2Log("unported: AudioIDXData directory mode (%s)", folder);
                }
            }
            index.Close();
        }
    }
    if (!ok) {
        delete data;
        return 0;
    }
    data->Cache = (AudioSampleClass **)calloc(data->Count > 0 ? data->Count : 1, sizeof(AudioSampleClass *));
    RA2Log("AudioIDXData: %s.idx, %d samples", name, data->Count);
    return data;
}

// game.exe 0x00401580
AudioIDXData::~AudioIDXData(void)
{
    if (Cache != 0) {
        for (int i = 0; i < Count; i++) {
            if (Cache[i] != 0) {
                free(Cache[i]->Data);
                free(Cache[i]);
            }
        }
        free(Cache);
    }
    delete Bag;
    free(Entries);
}

// game.exe 0x004015C0: bsearch with strcmpi; -1 when missing.
int AudioIDXData::FindSampleIndex(char const *name) const
{
    int low = 0, high = Count - 1;
    while (low <= high) {
        int middle = (low + high) / 2;
        int order = _stricmp(name, Entries[middle].Name);
        if (order == 0)
            return middle;
        if (order < 0)
            high = middle - 1;
        else
            low = middle + 1;
    }
    return -1;
}

// game.exe 0x00401640: flags 1 stereo, 4 16-bit, 8 IMA ADPCM (2 bytes
// per decoded sample).
void AudioIDXData::GetSampleInformation(int index, AudioFormat &format) const
{
    Entry const &entry = Entries[index];
    format.Size = 4;
    format.Rate = (int)entry.Rate;
    format.Channels = (entry.Flags & 1) ? 2 : 1;
    format.BlockSize = (int)entry.ChunkSize;
    if (entry.Flags & 8) {
        format.Type = 1;
        format.Bytes = 2;
    } else {
        format.Type = 0;
        format.Bytes = (entry.Flags & 4) ? 2 : 1;
    }
}

char const *AudioIDXData::Sample_Name(int index) const
{
    return index >= 0 && index < Count ? Entries[index].Name : "";
}

// game.exe 0x00401C00 (partial): the sample's data from audio.bag. The
// exe keeps a cache of recently played samples in a fixed pool
// (0x004019E0) and reads through ClearCurrentSample (0x00401910); the
// port reads each sample once and keeps it until shutdown.
AudioSampleClass *AudioIDXData::Load_Sample(int index)
{
    if (index < 0 || index >= Count)
        return 0;
    if (Cache[index] != 0)
        return Cache[index];
    Entry const &entry = Entries[index];
    AudioSampleClass *sample = (AudioSampleClass *)calloc(1, sizeof(AudioSampleClass));
    if (sample == 0)
        return 0;
    GetSampleInformation(index, sample->Format);
    Audio_Format_Update(sample->Format);
    sample->Data = (unsigned char *)malloc(entry.Size ? entry.Size : 1);
    sample->Size = (int)entry.Size;
    if (sample->Data == 0 || Bag->Seek((long)entry.Offset, SEEK_SET) != (long)entry.Offset ||
        Bag->Read(sample->Data, (long)entry.Size) != (long)entry.Size) {
        RA2Log("AudioIDXData: cannot read sample %s", entry.Name);
        free(sample->Data);
        free(sample);
        return 0;
    }
    Cache[index] = sample;
    return sample;
}
