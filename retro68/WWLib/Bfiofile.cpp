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
// Modified for RA2 PPC: EA's BFIOFILE.CPP, checked against game.exe 1.006
// (0x0042F200-0x0042FDF0): same algorithm; flags are bytes, errors are
// passed as numbers (22 EINVAL, 5 EIO, 12 ENOMEM, 13 EACCES), Is_Available
// and Is_Open return bool. The buffered path is only used by code that
// calls Cache() and has not been differential-tested yet (docs/todo.md).

#include "Bfiofile.h"

#include <string.h>
// game.exe 0x0042F200
BufferIOFileClass::BufferIOFileClass(char const * filename) :
    IsAllocated(false),
    IsOpen(false),
    IsDiskOpen(false),
    IsCached(false),
    IsChanged(false),
    UseBuffer(false),
    BufferRights(0),
    Buffer(0),
    BufferSize(0),
    BufferPos(0),
    BufferFilePos(0),
    BufferChangeBeg(-1),
    BufferChangeEnd(-1),
    FileSize(0),
    FilePos(0),
    TrueFileStart(0)
{
    BufferIOFileClass::Set_Name(filename);
}

// game.exe 0x0042F2F0
BufferIOFileClass::BufferIOFileClass(void) :
    IsAllocated(false),
    IsOpen(false),
    IsDiskOpen(false),
    IsCached(false),
    IsChanged(false),
    UseBuffer(false),
    BufferRights(0),
    Buffer(0),
    BufferSize(0),
    BufferPos(0),
    BufferFilePos(0),
    BufferChangeBeg(-1),
    BufferChangeEnd(-1),
    FileSize(0),
    FilePos(0),
    TrueFileStart(0)
{
}

// game.exe 0x0042F350
BufferIOFileClass::~BufferIOFileClass(void)
{
    Free();
}

// game.exe 0x0042F390
bool BufferIOFileClass::Cache( long size, void * ptr )
{
    if (Buffer) {

        if (size || ptr) {
            return( false );
        } else {
            return( true );
        }
    }

    if ( Is_Available() ) {
        FileSize = Size();
    } else {
        FileSize = 0;
    }

    if (size) {

        if (size < MINIMUM_BUFFER_SIZE) {
            size = MINIMUM_BUFFER_SIZE;

            if (ptr) {
                Error(22);
            }
        }

        BufferSize = size;
    } else {
        BufferSize = FileSize;
    }

    if ( (size == 0 && ptr) || !BufferSize) {
        return( false );
    }

    if (ptr) {
        Buffer = ptr;
    } else {
        Buffer = new char[BufferSize];
    }

    if (Buffer) {
        IsAllocated            = true;
        IsDiskOpen            = false;
        BufferPos            = 0;
        BufferFilePos        = 0;
        BufferChangeBeg    = -1;
        BufferChangeEnd    = -1;
        FilePos                = 0;
        TrueFileStart        = 0;

        if (FileSize) {
            long readsize;
            int opened = false;
            long prevpos = 0;

            if (FileSize <= BufferSize) {
                readsize = FileSize;
            } else {
                readsize = BufferSize;
            }

            if ( Is_Open() ) {

                prevpos = Seek(0);

                if ( RawFileClass::Is_Open() ) {
                    TrueFileStart = RawFileClass::Seek(0);
                } else {
                    TrueFileStart = prevpos;
                }

                if (FileSize <= BufferSize) {

                    if (prevpos) {
                        Seek(0, SEEK_SET);
                    }

                    BufferPos = prevpos;
                } else {
                    BufferFilePos = prevpos;
                }

                FilePos = prevpos;
            } else {
                if ( Open() ) {
                    TrueFileStart = RawFileClass::Seek(0);
                    opened = true;
                }
            }

            long actual = Read(Buffer, readsize);

            if (actual != readsize) {
                Error(5);
            }

            if (opened) {
                Close();
            } else {

                Seek(prevpos, SEEK_SET);
            }

            IsCached = true;
        }

        UseBuffer = true;
        return(true);
    }

    Error(12);

    return(false);
}

// game.exe 0x0042F560
void BufferIOFileClass::Free(void)
{
    if (Buffer) {
        if (IsAllocated) {
            delete[] (char *)Buffer;
            IsAllocated = false;
        }

        Buffer = 0;
    }

    BufferSize        = 0;
    IsOpen            = false;
    IsCached            = false;
    IsChanged        = false;
    UseBuffer        = false;
}

// game.exe 0x0042F5A0
bool BufferIOFileClass::Commit( void )
{
    long size;

    if (UseBuffer) {
        if (IsChanged) {
            size = BufferChangeEnd - BufferChangeBeg;

            if (IsDiskOpen) {
                RawFileClass::Seek( TrueFileStart + BufferFilePos +
                                          BufferChangeBeg, SEEK_SET );
                RawFileClass::Write( Buffer, size );
                RawFileClass::Seek( TrueFileStart + FilePos, SEEK_SET );
            } else {
                RawFileClass::Open();
                RawFileClass::Seek( TrueFileStart + BufferFilePos +
                                          BufferChangeBeg, SEEK_SET );
                RawFileClass::Write( Buffer, size );
                RawFileClass::Close();
            }

            IsChanged = false;
            return( true );
        } else {
            return( false );
        }
    } else {
        return( false );
    }
}

// game.exe 0x0042F650
char const * BufferIOFileClass::Set_Name(char const * filename)
{
    if ( File_Name() && UseBuffer) {
        if ( strcmp(filename, File_Name() ) == 0) {
            return( File_Name() );
        } else {
            Commit();
            IsCached = false;
        }
    }

    RawFileClass::Set_Name(filename);
    return( File_Name() );
}

// game.exe 0x0042F6E0
bool BufferIOFileClass::Is_Available(bool)
{
    if (UseBuffer) {
        return(true);
    }

    return( RawFileClass::Is_Available() );
}

// game.exe 0x0042F700
bool BufferIOFileClass::Is_Open(void) const
{
    if (IsOpen && UseBuffer) {
        return( true );
    }

    return( RawFileClass::Is_Open() );
}

// game.exe 0x0042F720
int BufferIOFileClass::Open(char const * filename, int rights)
{
    Set_Name(filename);
    return( BufferIOFileClass::Open( rights ) );
}

// game.exe 0x0042F740
int BufferIOFileClass::Open(int rights)
{
    BufferIOFileClass::Close();

    if (UseBuffer) {

        BufferRights = rights;

        if (rights != READ ||
             (rights == READ && FileSize > BufferSize) ) {

            if (rights == WRITE) {
                RawFileClass::Open( rights );
                RawFileClass::Close();
                rights = READ | WRITE;
                TrueFileStart = 0;
            }

            if (TrueFileStart) {
                UseBuffer = false;
                Open( rights );
                UseBuffer = true;
            } else {
                RawFileClass::Open( rights );
            }

            IsDiskOpen = true;

            if (BufferRights == WRITE) {
                FileSize = 0;
            }

        } else {
            IsDiskOpen = false;
        }

        BufferPos            = 0;
        BufferFilePos        = 0;
        BufferChangeBeg    = -1;
        BufferChangeEnd    = -1;
        FilePos                = 0;
        IsOpen                = true;
    } else {
        RawFileClass::Open( rights );
    }

    return( true );
}

// game.exe 0x0042F830
long BufferIOFileClass::Write(void const * buffer, long size)
{
    int opened = false;

    if ( !Is_Open() ) {
        if (!Open(WRITE)) {
            return(0);
        }
        TrueFileStart = RawFileClass::Seek(0);
        opened = true;
    }

    if (UseBuffer) {
        long sizewritten = 0;

        if (BufferRights != READ) {
            while (size) {
                long sizetowrite;

                if (size >= (BufferSize - BufferPos) ) {
                    sizetowrite = (BufferSize - BufferPos);
                } else {
                    sizetowrite = size;
                }

                if (sizetowrite != BufferSize) {

                    if ( !IsCached ) {
                        long readsize;

                        if (FileSize < BufferSize) {
                            readsize = FileSize;
                            BufferFilePos = 0;
                        } else {
                            readsize = BufferSize;
                            BufferFilePos = FilePos;
                        }

                        if (TrueFileStart) {
                            UseBuffer = false;
                            Seek( FilePos, SEEK_SET );
                            Read( Buffer, BufferSize );
                            Seek( FilePos, SEEK_SET );
                            UseBuffer = true;
                        } else {
                            RawFileClass::Seek( BufferFilePos, SEEK_SET );
                            RawFileClass::Read( Buffer, readsize );
                        }

                        BufferPos            = 0;
                        BufferChangeBeg    = -1;
                        BufferChangeEnd    = -1;

                        IsCached = true;
                    }
                }

                memmove((char *)Buffer + BufferPos, (char *)buffer + sizewritten, sizetowrite);

                IsChanged = true;
                sizewritten += sizetowrite;
                size -= sizetowrite;

                if (BufferChangeBeg == -1) {
                    BufferChangeBeg = BufferPos;
                    BufferChangeEnd = BufferPos;
                } else {
                    if (BufferChangeBeg > BufferPos) {
                        BufferChangeBeg = BufferPos;
                    }
                }

                BufferPos += sizetowrite;

                if (BufferChangeEnd < BufferPos) {
                    BufferChangeEnd = BufferPos;
                }

                FilePos = BufferFilePos + BufferPos;

                if (FileSize < FilePos) {
                    FileSize = FilePos;
                }

                if (BufferPos == BufferSize) {
                    Commit();

                    BufferPos = 0;
                    BufferFilePos = FilePos;
                    BufferChangeBeg = -1;
                    BufferChangeEnd = -1;

                    if (size && FileSize > FilePos) {
                        if (TrueFileStart) {
                            UseBuffer = false;
                            Seek( FilePos, SEEK_SET );
                            Read( Buffer, BufferSize );
                            Seek( FilePos, SEEK_SET );
                            UseBuffer = true;
                        } else {
                            RawFileClass::Seek( FilePos, SEEK_SET );
                            RawFileClass::Read( Buffer, BufferSize );
                        }
                    } else {
                        IsCached = false;
                    }
                }
            }
        } else {
            Error(13);
        }

        size = sizewritten;
    } else {
        size = RawFileClass::Write(buffer, size);
    }

    if (opened) {
        Close();
    }

    return( size );
}

// game.exe 0x0042FA80
long BufferIOFileClass::Read(void * buffer, long size)
{
    int opened = false;

    if ( !Is_Open() ) {
        if ( Open() ) {
            TrueFileStart = RawFileClass::Seek(0);
            opened = true;
        }
    }

    if (UseBuffer) {
        long sizeread = 0;

        if (BufferRights != WRITE) {
            while (size) {
                long sizetoread;

                if (size >= (BufferSize - BufferPos) ) {
                    sizetoread = (BufferSize - BufferPos);
                } else {
                    sizetoread = size;
                }

                if ( !IsCached ) {
                    long readsize;

                    if (FileSize < BufferSize) {
                        readsize = FileSize;
                        BufferFilePos = 0;
                    } else {
                        readsize = BufferSize;
                        BufferFilePos = FilePos;
                    }

                    if (TrueFileStart) {
                        UseBuffer = false;
                        Seek( FilePos, SEEK_SET );
                        Read( Buffer, BufferSize );
                        Seek( FilePos, SEEK_SET );
                        UseBuffer = true;
                    } else {
                        RawFileClass::Seek( BufferFilePos, SEEK_SET );
                        RawFileClass::Read( Buffer, readsize );
                    }

                    BufferPos            = 0;
                    BufferChangeBeg    = -1;
                    BufferChangeEnd    = -1;

                    IsCached = true;
                }

                memmove((char *)buffer + sizeread, (char *)Buffer + BufferPos, sizetoread);

                sizeread += sizetoread;
                size -= sizetoread;
                BufferPos += sizetoread;
                FilePos = BufferFilePos + BufferPos;

                if (BufferPos == BufferSize) {
                    Commit();

                    BufferPos = 0;
                    BufferFilePos = FilePos;
                    BufferChangeBeg = -1;
                    BufferChangeEnd = -1;

                    if (size && FileSize > FilePos) {
                        if (TrueFileStart) {
                            UseBuffer = false;
                            Seek( FilePos, SEEK_SET );
                            Read( Buffer, BufferSize );
                            Seek( FilePos, SEEK_SET );
                            UseBuffer = true;
                        } else {
                            RawFileClass::Seek( FilePos, SEEK_SET );
                            RawFileClass::Read( Buffer, BufferSize );
                        }
                    } else {
                        IsCached = false;
                    }
                }
            }
        } else {
            Error(13);
        }

        size = sizeread;
    } else {
        size = RawFileClass::Read(buffer, size);
    }

    if (opened) {
        Close();
    }

    return( size );
}

// game.exe 0x0042FC90
long BufferIOFileClass::Seek(long pos, int dir)
{
    if (UseBuffer) {
        bool adjusted = false;

        switch (dir) {
            case SEEK_END:
                FilePos = FileSize;
                break;

            case SEEK_SET:
                FilePos = 0;
                break;

            case SEEK_CUR:
            default:
                break;
        }

        if (TrueFileStart) {
            if (pos >= TrueFileStart) {
                pos -= TrueFileStart;
                adjusted = true;
            }
        }

        FilePos += pos;

        if (FilePos < 0) {
            FilePos = 0;
        }

        if (FilePos > FileSize ) {
            FilePos = FileSize;
        }

        if (FileSize <= BufferSize) {
            BufferPos = FilePos;
        } else {
            if (FilePos >= BufferFilePos &&
                 FilePos < (BufferFilePos + BufferSize) ) {
                BufferPos = FilePos - BufferFilePos;
            } else {
                Commit();

                if (TrueFileStart) {
                    UseBuffer = false;
                    Seek(FilePos, SEEK_SET);
                    UseBuffer = true;
                } else {
                    RawFileClass::Seek(FilePos, SEEK_SET);
                }

                IsCached = false;
            }
        }

        if (TrueFileStart && adjusted) {
            return( FilePos + TrueFileStart );
        }

        return( FilePos );
    }

    return( RawFileClass::Seek(pos, dir) );
}

// game.exe 0x0042FD80
long BufferIOFileClass::Size(void)
{
    if (IsOpen && UseBuffer) {
        return( FileSize );
    }

    return( RawFileClass::Size() );
}

// game.exe 0x0042FDA0
void BufferIOFileClass::Close(void)
{
    if (UseBuffer) {
        Commit();

        if (IsDiskOpen) {

            if (TrueFileStart) {
                UseBuffer = false;
                Close();
                UseBuffer = true;
            } else {
                RawFileClass::Close();
            }

            IsDiskOpen = false;
        }

        IsOpen = false;
    } else {
        RawFileClass::Close();
    }
}
