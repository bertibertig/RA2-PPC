// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// Test-only stand-in for WWLib/Blitter.h while the blitters are not in the
// tree: just enough for Xsurface.cpp to compile (tests/font/run.sh puts
// this directory last on the quote path, so the real header wins once it
// exists). The text tests never copy between surfaces.

#ifndef TESTS_FONT_STUB_BLITTER_H
#define TESTS_FONT_STUB_BLITTER_H

class Blitter
{
public:
    virtual ~Blitter(void) {}
};

template <class T> class BlitPlain : public Blitter
{
};

template <class T> class BlitTrans : public Blitter
{
};

#endif
