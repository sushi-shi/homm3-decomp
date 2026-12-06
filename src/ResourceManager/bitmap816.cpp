#include <string.h>

#include "bitmap816.h"

#include "bitmap16.h"
#include "pcx.h"

// Complete removes that per-bitmap surface tail: the constructor owns the
// byte buffer directly, and the destructor releases it with delete[].
Bitmap816::Bitmap816(int w, int h)
    : resource(NULL, RType_null),
      ImageSize(w * h), Width(w), Height(h), Pitch(w)
{
    DataSize = ImageSize;
    if (w && h)
        map = new unsigned char[DataSize];
    else
        map = NULL;
}

Bitmap816::Bitmap816(const char* name, int w, int h, unsigned char* data,
                     TPalette16* p16, int csize)
    : resource(name, RType_bitmap),
      ImageSize(w * h), Width(w), Height(h), Pitch(w), Palette(p16)
{
    DataSize = csize ? csize : ImageSize;
    map = new unsigned char[DataSize];
    if (map)
        memcpy(map, data, DataSize);
}

Bitmap816::Bitmap816(const char* name, int rbits, int rshift,
                     int gbits, int gshift, int bbits, int bshift)
    : resource(name, RType_bitmap),
      DataSize(0), ImageSize(0), Width(0), Height(0), Pitch(0), map(NULL)
{
    importPCXFile(name, rbits, rshift, gbits, gshift, bbits, bshift);
}

Bitmap816::Bitmap816(const char* name, const char* path,
                     int rbits, int rshift, int gbits, int gshift,
                     int bbits, int bshift)
    : resource(name, RType_bitmap),
      DataSize(0), ImageSize(0), Width(0), Height(0), Pitch(0), map(NULL)
{
    char fileName[264];

    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName, rbits, rshift, gbits, gshift, bbits, bshift);
}

Bitmap816::~Bitmap816()
{
    if (map)
        delete[] map;
}

void Bitmap816::import(int w, int h, unsigned char* data,
                       TPalette16& p16, int size)
{
    clear();
    Width = w;
    Height = h;
    Pitch = w;
    ImageSize = w * h;
    DataSize = size ? size : ImageSize;
    if (w && h)
        map = new unsigned char[DataSize];
    if (map)
        memcpy(map, data, DataSize);
    TPalette16 palette(&p16);
    Palette = &palette;
}

void Bitmap816::clear()
{
    Width = 0;
    Height = 0;
    Pitch = 0;
    DataSize = 0;
    ImageSize = 0;
    if (map) {
        delete[] map;
        map = NULL;
    }
}

int Bitmap816::importPCXFile(const char* filename, int rbits, int rshift,
                             int gbits, int gshift, int bbits, int bshift)
{
    PcxData pdat;
    imgdes pcxfile;
    int error = pcxinfo(filename, &pdat);
    if (error)
        return 1;

    Width = pdat.width;
    Height = pdat.length;
    Pitch = Width;
    ImageSize = Width * Height;
    DataSize = ImageSize;
    map = new unsigned char[ImageSize];
    if (!map)
        return 2;

    allocimage(&pcxfile, pdat.width, pdat.length,
               pdat.BPPixel * pdat.Nplanes);
    loadpcx(filename, &pcxfile);
    flipimage(&pcxfile, &pcxfile);

    for (int y = 0; y < Height; ++y) {
        memcpy(map + y * Pitch,
               pcxfile.ibuff + y * pcxfile.buffwidth,
               Width);
    }

    for (int i = 0; i < 256; ++i) {
        Palette.Palette[i] =
            static_cast<unsigned short>(
                ((pcxfile.palette[i].rgbRed >> (8 - rbits)) << rshift) |
                ((pcxfile.palette[i].rgbGreen >> (8 - gbits)) << gshift) |
                ((pcxfile.palette[i].rgbBlue >> (8 - bbits)) << bshift));
    }

    freeimage(&pcxfile);
    return 0;
}

// Bitmap816.h's const getMap helper owns the source-pixel address
// calculation in both draw loops.
void Bitmap816::zBufferDraw(int sx, int sy, int sw, int sh,
                            unsigned short* dst, int dx, int dy,
                            int dw, int dh, int dpitch, int id) const
{
    if (dx < 0) {
        sx -= dx;
        sw += dx;
        dx = 0;
    }
    if (dy < 0) {
        sy -= dy;
        sh += dy;
        dy = 0;
    }
    if (dx + sw > dw)
        sw = dw - dx;
    if (dy + sh > dh)
        sh = dh - dy;

    if (sw > 0 && sh > 0) {
        const unsigned char* src = GetMap(sx, sy);
        dst = static_cast<unsigned short*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch + dx * 2));
        for (int y = 0; y < sh; ++y) {
            unsigned short* out = dst;
            const unsigned char* in = src;
            for (int x = 0; x < sw; ++x) {
                unsigned char pixel = *in++;
                if (pixel)
                    *out = static_cast<unsigned short>(id);
                ++out;
            }
            dst = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dpitch));
            src += Pitch;
        }
    }
}

void Bitmap816::Draw(int sx, int sy, int sw, int sh, unsigned short* dst,
                     int dx, int dy, int dw, int dh, int dpitch,
                     bool tblit) const
{
    if (dx < 0) {
        sx -= dx;
        sw += dx;
        dx = 0;
    }
    if (dy < 0) {
        sy -= dy;
        sh += dy;
        dy = 0;
    }
    if (dx + sw > dw)
        sw = dw - dx;
    if (dy + sh > dh)
        sh = dh - dy;

    if (sw > 0 && sh > 0) {
        const unsigned char* src = GetMap(sx, sy);
        dst = static_cast<unsigned short*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(dst))
            + dy * dpitch + dx * 2));
        if (tblit) {
            for (int y = 0; y < sh; ++y) {
                unsigned short* out = dst;
                const unsigned char* in = src;
                for (int x = 0; x < sw; ++x) {
                    unsigned char pixel = *in++;
                    if (pixel)
                        *out = Palette.Palette[pixel];
                    ++out;
                }
                dst = static_cast<unsigned short*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(dst))
                    + dpitch));
                src += Pitch;
            }
        } else {
            for (int y = 0; y < sh; ++y) {
                unsigned short* out = dst;
                const unsigned char* in = src;
                for (int x = 0; x < sw; ++x) {
                    *out++ = Palette.Palette[*in++];
                }
                dst = static_cast<unsigned short*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(dst))
                    + dpitch));
                src += Pitch;
            }
        }
    }
}

void Bitmap816::Draw(int sx, int sy, int sw, int sh, Bitmap16Bit* dst,
                     int dx, int dy, bool tblit) const
{
    Draw(sx, sy, sw, sh, dst->GetMap(0, 0), dx, dy,
         dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), tblit);
}

void Bitmap816::zBufferDraw(int sx, int sy, int sw, int sh,
                            unsigned short* zBuffer, int dx, int dy,
                            int id) const
{
    zBufferDraw(sx, sy, sw, sh, zBuffer, dx, dy, 800, 600, 1600, id);
}

unsigned int Bitmap816::getSize() const
{
    return DataSize + sizeof(*this);
}

void Bitmap816::SetPalette(const unsigned short* pal)
{
    memcpy(Palette.Palette, pal, sizeof(Palette.Palette));
}

void Bitmap816::SetPalette(TPalette24* pal24)
{
    Palette24 = *pal24;
}

void Bitmap816::ResetPalette()
{
    TPalette16 pal16(GetPalette24());
    SetPalette(pal16.Palette);
}
