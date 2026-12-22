#include <string.h>

#include "bitmap816.h"

#include "bitmap16.h"
#include "pcx.h"
#include "screen.h"

// Windows allocates a byte per pixel.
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
                     const TPalette16& p16, int csize)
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
    char fileName[MAX_PATH + 1];

    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName, rbits, rshift, gbits, gshift, bbits, bshift);
}

// Both embedded palettes are destroyed after the pixel buffer.
Bitmap816::~Bitmap816()
{
    if (map)
        delete[] map;
}

void Bitmap816::import(int w, int h, unsigned char* data,
                       const TPalette16& p16, int size)
{
    clear();
    Width = w;
    Height = h;
    Pitch = w;
    ImageSize = w * h;
    DataSize = size ? size : ImageSize;
    map = new unsigned char[DataSize];
    if (map)
        memcpy(map, data, DataSize);
    Palette = TPalette16(p16);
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
    imgdes pcxfile;
    int error;
    PcxData pdat;
    int i;

    error = pcxinfo(filename, &pdat);
    if (error)
        return 1;

    Width = pdat.width;
    Height = pdat.length;
    Pitch = pdat.width;
    ImageSize = Width * Height;
    DataSize = ImageSize;
    map = new unsigned char[DataSize];
    if (!map)
        return 2;

    error = allocimage(&pcxfile, pdat.width, pdat.length,
                       pdat.BPPixel * pdat.Nplanes);
    error = loadpcx(filename, &pcxfile);
    error = flipimage(&pcxfile, &pcxfile);

    for (i = 0; i < Height; ++i) {
        unsigned char* src = pcxfile.ibuff + i * pcxfile.buffwidth;
        unsigned char* dst = map + i * Pitch;
        memcpy(dst, src, Width);
    }

    for (i = 0; i < PALETTE_COLOR_COUNT; ++i) {
        Palette.Palette[i] =
            static_cast<unsigned short>(
                ((pcxfile.palette[i].rgbRed >> (8 - rbits)) << rshift) |
                ((pcxfile.palette[i].rgbGreen >> (8 - gbits)) << gshift) |
                ((pcxfile.palette[i].rgbBlue >> (8 - bbits)) << bshift));
        Palette.Palette32[i] = kPixel32PaletteBits
            | (pcxfile.palette[i].rgbRed << 16)
            | (pcxfile.palette[i].rgbGreen << 8) | pcxfile.palette[i].rgbBlue;
    }

    freeimage(&pcxfile);
    return 0;
}

// Write the object id wherever the source index is nonzero.
void Bitmap816::zBufferDraw(int sx, int sy, int sw, int sh,
                            unsigned short* dst, int dx, int dy,
                            int dw, int dh, int dpitch, int id) const
{
    if (dx < 0) {
        sx += -dx;
        sw -= -dx;
        dx = 0;
    }
    if (dy < 0) {
        sy += -dy;
        sh -= -dy;
        dy = 0;
    }
    if (dx + sw > dw)
        sw = dw - dx;
    if (dy + sh > dh)
        sh = dh - dy;
    if (sw <= 0 || sh <= 0)
        return;

    const unsigned char* src = map + sy * Pitch + sx;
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

// A transparent blit skips palette index zero. An opaque blit uses all 256.
// The rows are written once for both screen formats, with the palette's
// 16-bit or 32-bit colours.
template <class TPixel>
static void DrawIndexedRows(const unsigned char* src, int pitch, TPixel* dst,
                            int dpitch, int sw, int sh, const TPixel* palette,
                            bool tblit)
{
    if (tblit) {
        for (int y = 0; y < sh; ++y) {
            TPixel* out = dst;
            const unsigned char* in = src;
            for (int x = 0; x < sw; ++x) {
                unsigned char pixel = *in++;
                if (pixel)
                    *out = palette[pixel];
                ++out;
            }
            dst = static_cast<TPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dpitch));
            src += pitch;
        }
    } else {
        for (int y = 0; y < sh; ++y) {
            TPixel* out = dst;
            const unsigned char* in = src;
            for (int x = 0; x < sw; ++x) {
                *out++ = palette[*in++];
            }
            dst = static_cast<TPixel*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dpitch));
            src += pitch;
        }
    }
}

void Bitmap816::Draw(int sx, int sy, int sw, int sh, unsigned short* dst,
                     int dx, int dy, int dw, int dh, int dpitch,
                     bool tblit) const
{
    if (dx < 0) {
        sx += -dx;
        sw -= -dx;
        dx = 0;
    }
    if (dy < 0) {
        sy += -dy;
        sh -= -dy;
        dy = 0;
    }
    if (dx + sw > dw)
        sw = dw - dx;
    if (dy + sh > dh)
        sh = dh - dy;
    if (sw <= 0 || sh <= 0)
        return;

    const unsigned char* src = map + sy * Pitch + sx;
    dst = static_cast<unsigned short*>(static_cast<void*>(
        static_cast<unsigned char*>(static_cast<void*>(dst))
        + dy * dpitch + dx * ScreenPixelSize()));
    if (TrueColorScreen()) {
        DrawIndexedRows(src, Pitch, reinterpret_cast<TPixel32*>(dst), dpitch,
                        sw, sh, Palette.Palette32, tblit);
    } else {
        DrawIndexedRows(src, Pitch, dst, dpitch, sw, sh, Palette.Palette,
                        tblit);
    }
}

void Bitmap816::Draw(int sx, int sy, int sw, int sh, Bitmap16Bit* dst,
                     int dx, int dy, bool tblit) const
{
    Draw(sx, sy, sw, sh, dst->GetMap(), dx, dy,
         dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), tblit);
}

void Bitmap816::zBufferDraw(int sx, int sy, int sw, int sh,
                            unsigned short* zBuffer, int dx, int dy,
                            int id) const
{
    zBufferDraw(sx, sy, sw, sh, zBuffer, dx, dy,
                LAYOUT_WIDTH, LAYOUT_HEIGHT, LAYOUT_WIDTH * 2, id);
}

int Bitmap816::get_memory_usage() const
{
    return DataSize + sizeof(*this);
}

// Known only by its 16-bit colors, the palette gets 32-bit ones widened
// from them; SetPalette(const TPalette16&) keeps both.
void Bitmap816::SetPalette(const unsigned short* pal)
{
    Palette = TPalette16(pal);
}

void Bitmap816::SetPalette(const TPalette16& pal)
{
    Palette = pal;
}

void Bitmap816::SetPalette(const TPalette24& pal24)
{
    Palette24 = pal24;
}

void Bitmap816::ResetPalette()
{
    SetPalette(TPalette16(GetPalette24()));
}
