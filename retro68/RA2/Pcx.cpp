// RA2 PPC, GNU General Public License version 3 (LICENSE).
//
// The PCX reader and picture cache of game.exe 1.006 (Pcx.h). File name
// inferred: the reader lies among ParticleSystem.cpp's functions, the
// cache near Startup.CPP (re/symbols/functions.csv).

#include "Pcx.h"

#include <string.h>

#include "Ccfile.h"
#include "Dsurface.h"
#include "Surface.h"
#include "ra2_platform.h"

namespace {

// The 128-byte header, read field by field (little-endian).
struct PCX_Header
{
    unsigned char Manufacturer;  // +0x00 10 (ZSoft)
    unsigned char Version;       // +0x01 5
    unsigned char Encoding;      // +0x02 1 (RLE)
    unsigned char BitsPerPixel;  // +0x03 8
    int XMin;                    // +0x04
    int YMin;                    // +0x06
    int XMax;                    // +0x08
    int YMax;                    // +0x0A
    int Planes;                  // +0x41
    int BytesPerLine;            // +0x42
};

const int kHeaderSize = 0x80;
const int kPaletteSize = 0x300;
// The exe reads the file through a 0x800-byte buffer.
const int kChunkSize = 0x800;

int Read_LE16(unsigned char const *p)
{
    return p[0] | (p[1] << 8);
}

void Parse_Header(unsigned char const *raw, PCX_Header &header)
{
    header.Manufacturer = raw[0x00];
    header.Version = raw[0x01];
    header.Encoding = raw[0x02];
    header.BitsPerPixel = raw[0x03];
    header.XMin = Read_LE16(raw + 0x04);
    header.YMin = Read_LE16(raw + 0x06);
    header.XMax = Read_LE16(raw + 0x08);
    header.YMax = Read_LE16(raw + 0x0A);
    header.Planes = raw[0x41];
    header.BytesPerLine = Read_LE16(raw + 0x42);
}

// The RLE stream: bytes with both top bits set repeat the next byte
// (count in the low 6 bits); a run may cross the end of a line.
class RLE_Reader
{
public:
    RLE_Reader(CCFileClass &file) : File(file), Next(0), End(0), Run(0), Value(0) {}

    unsigned char Get(void)
    {
        if (Run == 0) {
            unsigned char code = Raw();
            if ((code & 0xC0) == 0xC0) {
                Run = code & 0x3F;
                Value = Raw();
            } else {
                return code;
            }
            if (Run == 0)
                return Get();
        }
        Run--;
        return Value;
    }

private:
    unsigned char Raw(void)
    {
        if (Next == End) {
            long got = File.Read(Buffer, kChunkSize);
            Next = 0;
            End = got > 0 ? (int)got : 0;
            if (End == 0)
                return 0;
        }
        return Buffer[Next++];
    }

    CCFileClass &File;
    unsigned char Buffer[kChunkSize];
    int Next;
    int End;
    int Run;
    unsigned char Value;
};

// The 16-bit pixel of an 8-bit RGB colour in the primary's format.
unsigned short Pixel(unsigned red, unsigned green, unsigned blue)
{
    return (unsigned short)(((red >> DSurface_RedRight) << DSurface_RedLeft)
                            | ((green >> DSurface_GreenRight) << DSurface_GreenLeft)
                            | ((blue >> DSurface_BlueRight) << DSurface_BlueLeft));
}

} // namespace

// game.exe 0x0060D110
BSurface *Read_PCX_File(CCFileClass &file, unsigned char *palette)
{
    if (!file.Is_Available())
        return 0;
    file.Open(READ);
    unsigned char raw[kHeaderSize];
    if (file.Read(raw, kHeaderSize) != kHeaderSize) {
        file.Close();
        return 0;
    }
    PCX_Header header;
    Parse_Header(raw, header);
    // The exe refuses a file only when all three fields are wrong.
    if (header.Manufacturer != 10 && header.Version != 5 && header.BitsPerPixel != 8) {
        file.Close();
        return 0;
    }
    int width = header.XMax - header.XMin + 1;
    int height = header.YMax - header.YMin + 1;
    int bytes = header.Planes != 1 ? 2 : 1;
    int line = header.BytesPerLine * header.Planes;
    if (width <= 0 || height <= 0 || line <= 0 || header.BytesPerLine < width) {
        file.Close();
        return 0;
    }

    BSurface *picture = new BSurface(width, height, bytes);
    unsigned char *pixels = (unsigned char *)picture->Lock(0, 0);
    if (pixels == 0) {
        picture->Unlock();
        delete picture;
        file.Close();
        return 0;
    }
    int pitch = picture->Get_Pitch();
    unsigned char *scan = new unsigned char[line];
    RLE_Reader reader(file);
    for (int y = 0; y < height; y++) {
        for (int i = 0; i < line; i++)
            scan[i] = reader.Get();
        unsigned char *row = pixels + y * pitch;
        if (header.Planes == 3) {
            // Red, green and blue planes of one scan line.
            unsigned short *out = (unsigned short *)row;
            for (int x = 0; x < width; x++)
                out[x] = Pixel(scan[x], scan[header.BytesPerLine + x], scan[2 * header.BytesPerLine + x]);
        } else {
            memcpy(row, scan, (size_t)width);
        }
    }
    delete[] scan;
    picture->Unlock();

    if (palette != 0 && header.Planes == 1) {
        file.Seek(-kPaletteSize, SEEK_END);
        file.Read(palette, kPaletteSize);
    }
    file.Close();
    return picture;
}

PCX PCX::Instance;

namespace {

unsigned Hash(char const *name)
{
    unsigned value = 0;
    for (; *name != 0; name++) {
        unsigned char ch = (unsigned char)*name;
        if (ch >= 'A' && ch <= 'Z')
            ch = (unsigned char)(ch - 'A' + 'a');
        value = value * 31 + ch;
    }
    return value;
}

bool Same_Name(char const *a, char const *b)
{
    for (;; a++, b++) {
        unsigned char x = (unsigned char)*a;
        unsigned char y = (unsigned char)*b;
        if (x >= 'A' && x <= 'Z')
            x = (unsigned char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z')
            y = (unsigned char)(y - 'A' + 'a');
        if (x != y)
            return false;
        if (x == 0)
            return true;
    }
}

} // namespace

PCX::Entry *PCX::Find(char const *name) const
{
    for (Entry *entry = Buckets[Hash(name) % kBuckets]; entry != 0; entry = entry->Next)
        if (Same_Name(entry->Name, name))
            return entry;
    return 0;
}

// game.exe 0x0068C600
bool PCX::ForceLoadFile(char const *name, int mode, int remap)
{
    unsigned char palette[kPaletteSize];
    memset(palette, 0, sizeof(palette));
    CCFileClass file(name);
    BSurface *picture = Read_PCX_File(file, palette);
    if (picture == 0)
        return false;

    if (mode == 2 && picture->Get_Bytes_Per_Pixel() == 1) {
        // Through the palette into the primary's pixel format.
        unsigned short colors[256];
        for (int i = 0; i < 256; i++)
            colors[i] = Pixel(palette[i * 3], palette[i * 3 + 1], palette[i * 3 + 2]);
        int width = picture->Get_Width();
        int height = picture->Get_Height();
        BSurface *converted = new BSurface(width, height, 2);
        unsigned char *to = (unsigned char *)converted->Lock(0, 0);
        unsigned char const *from = (unsigned char const *)picture->Lock(0, 0);
        if (to != 0 && from != 0) {
            for (int y = 0; y < height; y++) {
                unsigned short *out = (unsigned short *)(to + y * converted->Get_Pitch());
                unsigned char const *in = from + y * picture->Get_Pitch();
                for (int x = 0; x < width; x++)
                    out[x] = colors[in[x]];
            }
        }
        picture->Unlock();
        converted->Unlock();
        delete picture;
        picture = converted;
    }
    if (remap && mode == 1 && picture->Get_Bytes_Per_Pixel() == 1) {
        unsigned char *pixels = (unsigned char *)picture->Lock(0, 0);
        if (pixels != 0) {
            for (int y = 0; y < picture->Get_Height(); y++) {
                unsigned char *row = pixels + y * picture->Get_Pitch();
                for (int x = 0; x < picture->Get_Width(); x++)
                    row[x] = palette[row[x] * 3];
            }
        }
        picture->Unlock();
    }

    Entry *entry = Find(name);
    if (entry != 0) {
        delete entry->Picture;
    } else {
        entry = new Entry;
        memset(entry, 0, sizeof(*entry));
        strncpy(entry->Name, name, sizeof(entry->Name) - 1);
        unsigned bucket = Hash(name) % kBuckets;
        entry->Next = Buckets[bucket];
        Buckets[bucket] = entry;
    }
    entry->Picture = picture;
    if (mode == 1)
        memcpy(entry->Palette, palette, sizeof(entry->Palette));
    return true;
}

// game.exe 0x0068CA20
bool PCX::LoadFile(char const *name)
{
    return ForceLoadFile(name, 1, 1);
}

// game.exe 0x0068CA40
BSurface *PCX::GetSurface(char const *name, unsigned char *palette)
{
    Entry *entry = Find(name);
    if (entry == 0)
        return 0;
    if (palette != 0)
        memcpy(palette, entry->Palette, sizeof(entry->Palette));
    return entry->Picture;
}

// game.exe 0x0068CCE0
bool PCX::Blit_Tiled(Rect const &dest, Surface &surface, Surface &source, int x, int y)
{
    unsigned char *to = (unsigned char *)surface.Lock(0, 0);
    if (to == 0) {
        surface.Unlock();
        return false;
    }
    unsigned char const *from = (unsigned char const *)source.Lock(0, 0);
    if (from == 0) {
        source.Unlock();
        surface.Unlock();
        return false;
    }
    int topitch = surface.Get_Pitch() / 2;
    int frompitch = source.Get_Pitch() / 2;
    int width = source.Get_Width();
    int height = source.Get_Height();
    int offsetx = (width - dest.Width) / 2;
    int offsety = (height - dest.Height) / 2;
    if (offsetx < 0)
        offsetx = 0;
    if (offsety < 0)
        offsety = 0;
    // No clipping, as in the exe: callers keep the rectangle inside.
    for (int row = 0; row < dest.Height; row++) {
        unsigned short *out = (unsigned short *)to + (dest.Y + row) * topitch + dest.X;
        unsigned short const *in = (unsigned short const *)from + ((offsety + y + row) % height) * frompitch;
        for (int col = 0; col < dest.Width; col++)
            out[col] = in[(offsetx + x + col) % width];
    }
    source.Unlock();
    surface.Unlock();
    return true;
}

bool PCX::BlitToSurface(Rect const &dest, Surface &surface, Surface &source, unsigned short key)
{
    unsigned short *to = (unsigned short *)surface.Lock(0, 0);
    if (to == 0)
        return false;
    unsigned short const *from = (unsigned short const *)source.Lock(0, 0);
    if (from == 0) {
        surface.Unlock();
        return false;
    }
    int width = source.Get_Width();
    int height = source.Get_Height();
    int pitch = surface.Get_Pitch() / 2;
    // The exe walks the source as one run of width x height pixels.
    unsigned short *row = to + dest.Y * pitch + dest.X;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            if (*from != key)
                row[x] = *from;
            from++;
        }
        row += pitch;
    }
    surface.Unlock();
    source.Unlock();
    return true;
}
