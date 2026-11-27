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
// Modified for RA2 PPC: EA's B64PIPE.CPP.

#include "B64pipe.h"
#include "Base64.h"

#include <string.h>

int Base64Pipe::Put(void const *source, int slen)
{
    if (source == 0 || slen < 1) {
        return Pipe::Put(source, slen);
    }
    int total = 0;
    char *from;
    int fromsize;
    char *to;
    int tosize;
    if (Control == ENCODE) {
        from = PBuffer;
        fromsize = sizeof(PBuffer);
        to = CBuffer;
        tosize = sizeof(CBuffer);
    } else {
        from = CBuffer;
        fromsize = sizeof(CBuffer);
        to = PBuffer;
        tosize = sizeof(PBuffer);
    }
    if (Counter > 0) {
        int len = (slen < (fromsize - Counter)) ? slen : (fromsize - Counter);
        memmove(&from[Counter], source, len);
        Counter += len;
        slen -= len;
        source = (char const *)source + len;
        if (Counter == fromsize) {
            int outcount;
            if (Control == ENCODE) {
                outcount = Base64_Encode(from, fromsize, to, tosize);
            } else {
                outcount = Base64_Decode(from, fromsize, to, tosize);
            }
            total += Pipe::Put(to, outcount);
            Counter = 0;
        }
    }
    while (slen >= fromsize) {
        int outcount;
        if (Control == ENCODE) {
            outcount = Base64_Encode(source, fromsize, to, tosize);
        } else {
            outcount = Base64_Decode(source, fromsize, to, tosize);
        }
        source = (char const *)source + fromsize;
        total += Pipe::Put(to, outcount);
        slen -= fromsize;
    }
    if (slen > 0) {
        memmove(from, source, slen);
        Counter = slen;
    }
    return total;
}

int Base64Pipe::Flush(void)
{
    int len = 0;
    if (Counter) {
        if (Control == ENCODE) {
            int chars = Base64_Encode(PBuffer, Counter, CBuffer, sizeof(CBuffer));
            len += Pipe::Put(CBuffer, chars);
        } else {
            int chars = Base64_Decode(CBuffer, Counter, PBuffer, sizeof(PBuffer));
            len += Pipe::Put(PBuffer, chars);
        }
        Counter = 0;
    }
    len += Pipe::Flush();
    return len;
}
