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
// Modified for RA2 PPC: EA's BUFF.CPP with game.exe 1.006's allocation rule
// for Buffer(ptr, size).

#include "Buff.h"

// game.exe 0x004382C0
void Buffer::Init(void *ptr, long size)
{
    BufferPtr = ptr;
    Size = size;
    IsAllocated = false;
    if (ptr == 0 && size > 0) {
        BufferPtr = new char[size];
        IsAllocated = true;
    }
}

// game.exe 0x004382C0
Buffer::Buffer(void *ptr, long size)
{
    Init(ptr, size);
}

// game.exe 0x004382C0
Buffer::Buffer(char *ptr, long size)
{
    Init(ptr, size);
}

// game.exe 0x004382C0
Buffer::Buffer(void const *ptr, long size)
{
    Init((void *)ptr, size);
}

// game.exe 0x00438380
Buffer::Buffer(long size) :
    BufferPtr(0),
    Size(size),
    IsAllocated(false)
{
    if (size > 0) {
        BufferPtr = new char[size];
        IsAllocated = true;
    }
}

Buffer::Buffer(Buffer const &buffer) :
    BufferPtr(buffer.BufferPtr),
    Size(buffer.Size),
    IsAllocated(false)
{
}

Buffer &Buffer::operator=(Buffer const &buffer)
{
    if (&buffer != this) {
        if (IsAllocated) {
            delete[] (char *)BufferPtr;
        }
        IsAllocated = false;
        BufferPtr = buffer.BufferPtr;
        Size = buffer.Size;
    }
    return *this;
}

// game.exe 0x00438410
Buffer::~Buffer(void)
{
    Reset();
}

// game.exe 0x00438410
void Buffer::Reset(void)
{
    if (IsAllocated) {
        delete[] (char *)BufferPtr;
    }
    BufferPtr = 0;
    Size = 0;
    IsAllocated = false;
}
