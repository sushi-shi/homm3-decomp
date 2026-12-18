#ifndef HOMM3_BITMAP16_H
#define HOMM3_BITMAP16_H

#include "va.h"

#include "resource.h"

class Bitmap816;

// The two green-channel widths of a 16-bit screen. On a mode change
// wingraph passes the old width to Remap. SmackManager::SetPixelFormat
// counts the bits in the green mask to choose a Smacker buffer format.
//
// Evidence: 0x601bfe selects six bits for 0x7e0, five otherwise.
// Dreamcast names Remap's argument old_green_bits.
enum EBitmapGreenBits {
    BITMAP_GREEN_BITS_1555 = 5,
    BITMAP_GREEN_BITS_565 = 6
};

// Bitmap16Bit (resource lineage). Layout proven at retail size 0x38:
// heroWindow::SaveBackground news it with `push 0x38`, and the DC roster
// (DataSize@0x1c, ImageSize@0x20, Width@0x24, Height@0x28, Pitch@0x2c,
// map@0x30, referenced@0x34) lands on the exact offsets heroWindow/
// CenterWindow read - retail dropped DC's per-bitmap DDSURFACEDESC/surface
// tail. The resource base supplies +0x00..+0x1b. Darken's retail body is
// 0x44e5f0 (called by widget::Dim).
class Bitmap16Bit : public resource {
public:
    typedef unsigned short TPixel;
    enum { PixelSize = 2 };

    // Slot 0 is the scalar deleting destructor: heroWindow deletes its
    // background through [vptr]+flag 1. Slot 2 reports the resource's
    // total in-memory extent: the 0x38-byte object plus DataSize.
    virtual ~Bitmap16Bit();
    void clear();
    // Original class statics red_mask/green_mask/blue_mask. Complete's
    // ResourceManager::SetPixelFormat stores its arguments at 0x694d68,
    // 0x694d60 and 0x694d64 respectively. PCX bytes are BGR, so its first
    // byte uses blue_mask.
    static unsigned int red_mask;
    static unsigned int green_mask;
    static unsigned int blue_mask;

private:
    int DataSize;
    int ImageSize;
    int Width;
    int Height;
    int Pitch;
    unsigned short* map;
    bool referenced;

public:
    virtual int get_memory_usage() const;
    Bitmap16Bit(int w, int h);
    Bitmap16Bit(const char* name, int w, int h);
    Bitmap16Bit(const char* name, int w, int h,
                const unsigned short* data, int size);
    Bitmap16Bit(const char* name, const char* path);
    void import(int w, int h, const unsigned short* data, int size);
    void reference(int w, int h, int pitch, unsigned short* data);

    static void SetPixelFormat(unsigned int red, unsigned int green, unsigned int blue);
    void Draw(int sx, int sy, int sw, int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch, bool alpha) const;

    void Draw(int sx, int sy, int sw, int sh,
              Bitmap16Bit* dst, int dx, int dy, bool alpha) const;
    void Grab(const unsigned short* src, int sx, int sy, int sw, int sh, int spitch);

    void Grab(const Bitmap16Bit* src, int sx, int sy);
    // Retail 0x44e4c0, thiscall (x, y, w, h, color). TWO independent
    // callers pin it: textWidget::Draw's back-colour fill, and
    // heroWindowManager::FadeToBlack (0x6030e0), whose five-argument push
    // run is the DC signature verbatim.
    void FillRect(int x, int y, int w, int h, unsigned short color);
    // Retail bodies 0x44e540 / 0x44e780, both reached from
    // coloredBorderFrame::Draw (0x4501e0): its five-argument push run is
    // the DC signature verbatim, and the truncating `mov dx, [ecx+0x30]`
    // load off an int member is what fixes the 16-bit colour parameter.
    void FrameRect(int x, int y, int w, int h, unsigned short color);
    void Darken(int x, int y, int w, int h);
    // DC bitmap16.cpp:778; UpdateGrid's seven pushes and retail target
    // 0x44e6a0 independently preserve this masked darken overload.
    void Darken(int x, int y, int w, int h, Bitmap816* mask,
                int sx, int sy);
    void Colorize(int x, int y, int width, int height, unsigned short color);
    void Colorize(float hue, float saturation);
    // The float overload, DC bitmap16.cpp:873. advManager::ViewPuzzle is the
    // retail caller that proves the (hue, saturation) pair as raw dwords.
    void Colorize(int x, int y, int w, int h, float hue, float saturation);
    void Gray();
    void Gray(int x, int y, int w, int h);
    void GrabAndBlur(const Bitmap16Bit* src, int sx, int sy);

    // Dreamcast's class record lists these two between GrabAndBlur and
    // GetWidth; nothing calls them there, so no Dreamcast body. Loki h3maped
    // compiles both (0x08194e50/0x08194e64), returning +0x1c and +0x20. No
    // Complete caller is known.
    // @dc-declaration-only: 0x106a
    int GetDataSize() const { return DataSize; }
    // @dc-declaration-only: 0x106a
    int GetImageSize() const { return ImageSize; }

    // Header accessors (DC Bitmap16.h:111-113, 150/156), inlined in
    // ResourceManager's bitmap-remap blit.
    DC_ADDRESS(0x01f100, 0xc)
    DC_LOC(111, 1)
    int GetWidth() const { return Width; }

    DC_ADDRESS(0x01f10c, 0xc)
    DC_LOC(112, 1)
    int GetHeight() const { return Height; }

    DC_ADDRESS(0x01f118, 0xc)
    DC_LOC(113, 1)
    int GetPitch() const { return Pitch; }

    unsigned short* GetMap(int x, int y);
    const unsigned short* GetMap(int x, int y) const;
    void Remap(int old_green_bits);

private:
    int importPCXFile(const char* filename);
};
SIZE(Bitmap16Bit, 0x38);

DC_ADDRESS(0x122b8c, 0x1c)
DC_LOC(142, 4)
inline void Bitmap16Bit::SetPixelFormat(unsigned int red, unsigned int green, unsigned int blue)
{
    red_mask = red;
    green_mask = green;
    blue_mask = blue;
}

VA(0x004efff0, 0x19)  // COMDAT owner (kb.obj emits ?GetMap@Bitmap16Bit@@QAEPAGHH@Z), body in bitmap16.h
DC_ADDRESS(0x01f124, 0x22)
DC_LOC(150, 3)
inline unsigned short* Bitmap16Bit::GetMap(int x, int y)
{
    // Bitmap16.h:151 (dc 0x1f124): add the byte row stride, then the
    // pixel offset.
    return reinterpret_cast<unsigned short*>(
        reinterpret_cast<unsigned char*>(map) + y * Pitch
        + x * sizeof(*map));
}

// DC Bitmap16.h:156-157 has the same one-expression pixel address:
// y advances bytes by pitch; x advances unsigned-short pixels.
DC_ADDRESS(0x04ca7c, 0x10)
DC_LOC(156, 2)
inline const unsigned short* Bitmap16Bit::GetMap(int x, int y) const
{
    return reinterpret_cast<const unsigned short*>(
        reinterpret_cast<const unsigned char*>(map) + y * Pitch
        + x * sizeof(*map));
}

VA(0x004f0010, 0x3B)  // COMDAT owner + anchor-callee the 0x44e2b0 raw Draw, body in bitmap16.h
DC_ADDRESS(0x04ca8c, 0x90)
DC_LOC(162, 3)
inline void Bitmap16Bit::Draw(int sx, int sy, int sw, int sh,
                              Bitmap16Bit* dst, int dx, int dy, bool alpha) const
{
    Draw(sx, sy, sw, sh, dst->GetMap(0, 0),
         dx, dy, dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
         alpha);
}

// DC Bitmap16.h:168 retains this inline body. This header forwarding
// overload calls GetMap/GetWidth/GetHeight/GetPitch and then the raw
// six-argument Grab; inlined in ShootAnimatedMissile.
DC_ADDRESS(0x04cb1c, 0x74)
DC_LOC(168, 3)
inline void Bitmap16Bit::Grab(const Bitmap16Bit* src, int sx, int sy)
{
    Grab(src->GetMap(0, 0), sx, sy, src->GetWidth(), src->GetHeight(),
         src->GetPitch());
}

// Loki h3maped 0x08195034 and 0x08195064 follow Grab and pass the
// entire image to the six- and four-argument overloads.
// @dc-declaration-only: 0x1065
inline void Bitmap16Bit::Colorize(float hue, float saturation)
{
    Colorize(0, 0, Width, Height, hue, saturation);
}

// @dc-declaration-only: 0x1047
inline void Bitmap16Bit::Gray()
{
    Gray(0, 0, Width, Height);
}

#endif  /* HOMM3_BITMAP16_H */
