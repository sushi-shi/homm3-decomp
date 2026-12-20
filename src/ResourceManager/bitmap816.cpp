#include "va.h"

#include <string.h>

#include "bitmap816.h"

#include "bitmap16.h"
#include "pcx.h"
#include "screen.h"

VA_COMPGEN(0x0044f7d0, 0x21, SCALAR_DELETING_DTOR, Bitmap816)

// Windows allocates a byte per pixel. Dreamcast may lock a padded surface.
DC_ADDRESS(0x053854, 0x10c)
DC_LOC(36, 38)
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

VA(0x0044f800, 0xCA)
DC_ADDRESS(0x053960, 0x106)
MAC_ADDRESS(0x05daf0, 0xc4)
OD_ADDRESS(0x494ec0, 0x107)
DC_LOC(79, 41)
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

DC_ADDRESS(0x053a68, 0xa4)
DC_LOC(125, 4)
Bitmap816::Bitmap816(const char* name, int rbits, int rshift,
                     int gbits, int gshift, int bbits, int bshift)
    : resource(name, RType_bitmap),
      DataSize(0), ImageSize(0), Width(0), Height(0), Pitch(0), map(NULL)
{
    importPCXFile(name, rbits, rshift, gbits, gshift, bbits, bshift);
}

VA(0x0044f8d0, 0xF8)
DC_ADDRESS(0x053b0c, 0x96)
OD_ADDRESS(0x495130, 0x109)
DC_LOC(133, 9)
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
//
// Evidence: The game's <new> declaration makes operator delete nonthrowing,
// giving this destructor two unwind states. The editors keep a third state
// around the delete. Dreamcast releases separate palettes and a surface.
VA(0x0044f9d0, 0x70)
DC_ADDRESS(0x053ba4, 0xb8)
MAC_ADDRESS(0x05dbb4, 0x88)
OD_ADDRESS(0x495280, 0x8c)
DC_LOC(145, 15)
Bitmap816::~Bitmap816()
{
    if (map)
        delete[] map;
}

DC_ADDRESS(0x053c5c, 0x104)
DC_LOC(163, 53)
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
    // Evidence: Dreamcast 0x53d34..0x53d48 and SoD 3.1 /Od 0x495330
    // construct and destroy a temporary palette around the assignment.
    Palette = TPalette16(p16);
}

DC_ADDRESS(0x053d60, 0x90)
DC_LOC(221, 21)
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

VA(0x0044fa40, 0x155)
DC_ADDRESS(0x053df0, 0x1f2)
OD_ADDRESS(0x495520, 0x1bd)
DC_LOC(244, 80)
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
    }

    freeimage(&pcxfile);
    return 0;
}

// Write the object id wherever the source index is nonzero.
//
// Evidence: Dreamcast calls GetMap. SoD 3.1 /Od 0x495750 computes the
// source address here.
VA(0x0044fba0, 0xCB)
DC_ADDRESS(0x053fe4, 0xc4)
MAC_ADDRESS(0x05dc3c, 0xf8)
OD_ADDRESS(0x495750, 0x15b)
DC_LOC(327, 69)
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
    // Dead in retail (never read; SoD 3.1 /Od 0x495750, unconfirmed in Complete):
    const unsigned short* p16 = Palette.Palette;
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
VA(0x0044fc70, 0x136)
DC_ADDRESS(0x0540a8, 0x108)
MAC_ADDRESS(0x05dd34, 0x21c)
OD_ADDRESS(0x495910, 0x1fc)
DC_LOC(400, 91)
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
        + dy * dpitch + dx * 2));
    const unsigned short* p16 = Palette.Palette;
    if (tblit) {
        for (int y = 0; y < sh; ++y) {
            unsigned short* out = dst;
            const unsigned char* in = src;
            for (int x = 0; x < sw; ++x) {
                unsigned char pixel = *in++;
                if (pixel)
                    *out = p16[pixel];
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
                *out++ = p16[*in++];
            }
            dst = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(dst))
                + dpitch));
            src += Pitch;
        }
    }
}

VA(0x0044fdb0, 0x3B)
DC_ADDRESS(0x0541b0, 0x7a)
MAC_ADDRESS(0x05df50, 0x44)
OD_ADDRESS(0x495b90, 0x61)
DC_LOC(494, 3)
void Bitmap816::Draw(int sx, int sy, int sw, int sh, Bitmap16Bit* dst,
                     int dx, int dy, bool tblit) const
{
    Draw(sx, sy, sw, sh, dst->GetMap(), dx, dy,
         dst->GetWidth(), dst->GetHeight(), dst->GetPitch(), tblit);
}

VA(0x0044fdf0, 0x3B)
DC_ADDRESS(0x05422c, 0x4e)
MAC_ADDRESS(0x05df94, 0x40)
OD_ADDRESS(0x495c10, 0x4c)
DC_LOC(501, 3)
void Bitmap816::zBufferDraw(int sx, int sy, int sw, int sh,
                            unsigned short* zBuffer, int dx, int dy,
                            int id) const
{
    zBufferDraw(sx, sy, sw, sh, zBuffer, dx, dy,
                SCREEN_WIDTH, SCREEN_HEIGHT, SCREEN_WIDTH * 2, id);
}

// Evidence: Dreamcast Bitmap816 (0x105e) lacks this virtual.
VA(0x0044fe30, 0x09)
MAC_ADDRESS(0x05dfd4, 0xc)
OD_ADDRESS(0x495c70, 0x1e)
int Bitmap816::get_memory_usage() const
{
    return DataSize + sizeof(*this);
}

VA(0x0044fe40, 0x18)
DC_ADDRESS(0x05427c, 0x18)
MAC_ADDRESS(0x05dfe0, 0x34)
OD_ADDRESS(0x495ca0, 0x2d)
DC_LOC(506, 3)
void Bitmap816::SetPalette(const unsigned short* pal)
{
    memcpy(Palette.Palette, pal, sizeof(Palette.Palette));
}

VA(0x0044fe60, 0x16)
DC_ADDRESS(0x054294, 0x6)
MAC_ADDRESS(0x05e014, 0x24)
OD_ADDRESS(0x495ce0, 0x27)
DC_LOC(511, 2)
void Bitmap816::SetPalette(const TPalette24& pal24)
{
    Palette24 = pal24;
}

VA(0x0044fe80, 0x40)
DC_ADDRESS(0x05429c, 0x64)
MAC_ADDRESS(0x05e038, 0x4c)
OD_ADDRESS(0x495d10, 0x71)
DC_LOC(516, 4)
void Bitmap816::ResetPalette()
{
    TPalette16 pal16(GetPalette24());
    SetPalette(pal16.Palette);
}
