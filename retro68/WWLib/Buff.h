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
// Modified for RA2 PPC: the Buffer class of game.exe 1.006 (0x004382C0,
// 0x00438380, 0x00438410). RA2's Buffer(ptr, size) allocates when ptr is
// NULL and size > 0; RA2 code re-runs that constructor on live objects
// (CCFileClass), which Init() stands for.

#ifndef WWLIB_BUFF_H
#define WWLIB_BUFF_H

class Buffer
{
public:
    Buffer(char *ptr, long size = 0);
    Buffer(void *ptr = 0, long size = 0);
    Buffer(void const *ptr, long size = 0);
    Buffer(long size);
    Buffer(Buffer const &buffer);
    ~Buffer(void);
    Buffer &operator=(Buffer const &buffer);

    operator void *(void) const { return BufferPtr; }
    operator char *(void) const { return (char *)BufferPtr; }

    // The (ptr, size) constructor applied to this object again; the old
    // contents are not freed (as in the exe).
    void Init(void *ptr, long size);
    void Reset(void);
    void *Get_Buffer(void) const { return BufferPtr; }
    long Get_Size(void) const { return Size; }
    bool Is_Valid(void) const { return BufferPtr != 0; }

protected:
    void *BufferPtr;    // +0
    long Size;          // +4
    bool IsAllocated;   // +8
};

#endif
