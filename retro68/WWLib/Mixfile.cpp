//
// Copyright 2020 Electronic Arts Inc.
//
// TiberianDawn.DLL and RedAlert.dll and corresponding source code is free
// software: you can redistribute it and/or modify it under the terms of
// the GNU General Public License as published by the Free Software Foundation,
// either version 3 of the License, or (at your option) any later version.

// TiberianDawn.DLL and RedAlert.dll and corresponding source code is distributed
// in the hope that it will be useful, but with permitted additional restrictions
// under Section 7 of the GPL. See the GNU General Public License in LICENSE.TXT
// distributed with this program. You should have received a copy of the
// GNU General Public License along with permitted additional restrictions
// with this program. If not, see https://github.com/electronicarts/CnC_Remastered_Collection
//
// Modified for RA2 PPC: reconstructed from game.exe 1.006 (0x00595190-
// 0x00595C60), based on EA's MIXFILE.H. RA2 differences from Red Alert 1:
// the flags word and the digest/encryption bits, the stored name is the
// one the search paths resolved, the CD is forced before opening, Cache()
// takes a caller's buffer only when it is big enough (or of unknown size),
// a failed digest check discards the image, Offset() upper-cases the
// caller's string and returns absolute offsets for archives that are not
// cached (needed for archives inside archives).

#include "Mixfile.h"
#include "Ccfile.h"
#include "Crc.h"
#include "Pkstraw.h"
#include "Shastraw.h"
#include "Wwendian.h"
#include "Wwhooks.h"
#include "Xstraw.h"

#include <windows.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

bool (*WWLib_Force_CD_Available)(int) = 0;
int WWLib_Required_CD = -1;
void (*WWLib_Fatal_Exit)(void) = 0;
void (*WWLib_Call_Back)(void) = 0;

// game.exe 0x00595190 (constructed), 0x005951E0 (destroyed at exit)
List<MixFileClass> MixFileClass::MixList;

// The random source the exe hands to PKStraw (CryptRandom 0x00A40778); a
// decrypting PKStraw never draws from it.
static Straw NoRandom;

// game.exe 0x005952F0
MixFileClass::MixFileClass(char const *filename, PKey const *key) :
    Filename(0),
    IsDigest(false),
    IsEncrypted(false),
    IsAllocated(false),
    Count(0),
    DataSize(0),
    DataStart(0),
    HeaderBuffer(0),
    Data(0)
{
    if (WWLib_Force_CD_Available != 0 && !WWLib_Force_CD_Available(WWLib_Required_CD)) {
        if (WWLib_Fatal_Exit != 0) {
            WWLib_Fatal_Exit();
        }
        abort();
    }

    CCFileClass file(filename);
    Filename = strdup(file.File_Name());
    FileStraw fstraw(file);
    PKStraw pstraw(PKStraw::DECRYPT, NoRandom);
    Straw *straw = &fstraw;

    if (!file.Is_Available()) {
        return;
    }

    unsigned char header[6];
    fstraw.Get(header, 4);
    if (WW_Get_LE16(header) == 0) {
        WWUInt32 flags = WW_Get_LE32(header);
        IsDigest = (flags & 0x00010000UL) != 0;
        IsEncrypted = (flags & 0x00020000UL) != 0;
        if (IsEncrypted) {
            pstraw.Key(key);
            pstraw.Get_From(fstraw);
            straw = &pstraw;
        }
        straw->Get(header, 6);
    } else {
        // Old (TD/RA1) header: the four bytes were count and size.
        straw->Get(header + 4, 2);
    }
    Count = (WWInt16)WW_Get_LE16(header);
    DataSize = (long)WW_Get_LE32(header + 2);

    HeaderBuffer = new SubBlock[Count];
    unsigned char *raw = new unsigned char[Count * 12];
    straw->Get(raw, Count * 12);
    for (int i = 0; i < Count; i++) {
        HeaderBuffer[i].CRC = (long)WW_Get_LE32(raw + 12 * i);
        HeaderBuffer[i].Offset = (long)WW_Get_LE32(raw + 12 * i + 4);
        HeaderBuffer[i].Size = (long)WW_Get_LE32(raw + 12 * i + 8);
    }
    delete[] raw;

    DataStart = file.Seek(0, SEEK_CUR) + file.Bias_Start();
    MixList.Add_Tail(this);
}

// game.exe 0x00595620 (deleting form 0x00595C60)
MixFileClass::~MixFileClass(void)
{
    if (Filename != 0) {
        free(Filename);
    }
    if (Data != 0 && IsAllocated) {
        delete[] (char *)Data;
        IsAllocated = false;
    }
    Data = 0;
    delete[] HeaderBuffer;
    HeaderBuffer = 0;
}

MixFileClass *MixFileClass::Finder(char const *filename)
{
    for (MixFileClass *mix = MixList.First(); GenericNode::Valid(mix); mix = mix->Next()) {
        char name[_MAX_PATH];
        char ext[_MAX_PATH];
        char path[_MAX_PATH];
        _splitpath(mix->Filename, 0, 0, name, ext);
        strcpy(path, name);
        strcat(path, ext);
        if (_stricmp(path, filename) == 0) {
            return mix;
        }
    }
    return 0;
}

// game.exe 0x00595770
bool MixFileClass::Cache(char const *filename, Buffer const *buffer)
{
    MixFileClass *mix = Finder(filename);
    if (mix != 0) {
        return mix->Cache(buffer);
    }
    return false;
}

bool MixFileClass::Free(char const *filename)
{
    MixFileClass *mix = Finder(filename);
    if (mix != 0) {
        mix->Free();
        return true;
    }
    return false;
}

// game.exe 0x00595810
bool MixFileClass::Cache(Buffer const *buffer)
{
    if (Data != 0) {
        return true;
    }
    if (buffer == 0 || (buffer->Get_Size() != 0 && buffer->Get_Size() < DataSize)) {
        Data = new char[DataSize];
        IsAllocated = true;
        if (WWLib_Call_Back != 0) {
            WWLib_Call_Back();
        }
    } else {
        Data = buffer->Get_Buffer();
    }
    if (Data == 0) {
        IsAllocated = false;
        return false;
    }

    CCFileClass file(Filename);
    FileStraw fstraw(file);
    SHAStraw sha;
    Straw *straw = &fstraw;
    if (IsDigest) {
        sha.Get_From(fstraw);
        straw = &sha;
    }
    file.CCFileClass::Open(READ);
    file.Bias(0);
    file.Bias(DataStart);

    long got = straw->Get(Data, DataSize);
    if (got != DataSize) {
        // As in the exe the image is deleted even when it was the
        // caller's buffer, and IsAllocated stays set.
        delete[] (char *)Data;
        Data = 0;
        file.Error(5, false, 0);
        return false;
    }
    if (IsDigest) {
        unsigned char digest[20];
        unsigned char stored[20];
        sha.Result(digest);
        fstraw.Get(stored, 20);
        if (memcmp(digest, stored, 20) != 0) {
            delete[] (char *)Data;
            Data = 0;
            return false;
        }
    }
    return true;
}

// game.exe 0x00595A70
void MixFileClass::Free(void)
{
    if (Data != 0 && IsAllocated) {
        delete[] (char *)Data;
    }
    Data = 0;
    IsAllocated = false;
}

// game.exe 0x00595AA0
bool MixFileClass::Offset(char const *filename, void **realptr, MixFileClass **mixfile,
                          long *offset, long *size)
{
    if (filename == 0) {
        return false;
    }
    int length = (int)strlen(filename);
    // RA2 calls strupr on the caller's string.
    char *text = (char *)filename;
    for (int i = 0; i < length; i++) {
        int upper = toupper((unsigned char)text[i]);
        if (upper != (unsigned char)text[i]) {
            text[i] = (char)upper;
        }
    }
    long crc = (long)WW_String_CRC(filename, length);

    for (MixFileClass *mix = MixList.First(); GenericNode::Valid(mix); mix = mix->Next()) {
        SubBlock *base = mix->HeaderBuffer;
        int n = mix->Count;
        while (n > 0) {
            int half = n / 2;
            SubBlock *mid = base + half;
            if (crc < mid->CRC) {
                n = half;
            } else if (crc == mid->CRC) {
                if (mixfile != 0) {
                    *mixfile = mix;
                }
                if (size != 0) {
                    *size = mid->Size;
                }
                if (realptr != 0) {
                    *realptr = 0;
                }
                if (offset != 0) {
                    *offset = mid->Offset;
                }
                if (realptr != 0 && mix->Data != 0) {
                    *realptr = (char *)mix->Data + mid->Offset;
                }
                if (mix->Data == 0 && offset != 0) {
                    *offset += mix->DataStart;
                }
                return true;
            } else {
                base = mid + 1;
                n = n - 1 - half;
            }
        }
    }
    return false;
}

// game.exe 0x005956C0
void const *MixFileClass::Retrieve(char const *filename)
{
    void *ptr = 0;
    Offset(filename, &ptr, 0, 0, 0);
    return ptr;
}
