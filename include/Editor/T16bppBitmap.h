// The editor's bitmap templates. TBitmapBase owns a pixel buffer of
// width x height rows, pitch bytes apart, and leaves allocation, release
// and the row pitch to its derived classes; its assignment reallocates
// through them and copies the pixels. TBitmap allocates with operator new
// and pads rows to four bytes. T16bppBitmapBase adds the 16-bit RGB 5:5:5
// format and fills and tints rectangles of it. T16bppBitmap is the picture
// itself, which the map windows draw and show.
//
//     _m_pPixels
//     |
//     v
//     +--------------------------+-----+
//     | row 0: width pixels      | pad |  pitch bytes
//     +--------------------------+-----+
//     | row 1                    | pad |
//     +--------------------------+-----+
//     ...                                 height rows
#ifndef HOMM3_EDITOR_T16BPPBITMAP_H
#define HOMM3_EDITOR_T16BPPBITMAP_H

#include <string.h>

#include "fixed_ints.h"
#include "exceptions.h"
#include "Point.h"

template <class TPixel>
class TBitmapBase {
public:
    // copy's flags: mirror the rows top to bottom, the pixels left to right.
    enum {
        kFlipVertical = 1,
        kFlipHorizontal = 2
    };

    TBitmapBase() : _m_width(0), _m_height(0), _m_pitch(0), _m_pPixels(NULL) {}
    virtual ~TBitmapBase() {}

    virtual TBitmapBase& operator=(const TBitmapBase& other);

    u32 getWidth() const { return _m_width; }
    u32 getHeight() const { return _m_height; }
    u32 getPitch() const { return _m_pitch; }
    TPixel* getPixels() { return _m_pPixels; }
    // The first pixel of row y.
    TPixel* getLine(i32 y) { return (TPixel*)((u8*)_m_pPixels + y * _m_pitch); }
    const TPixel* getLine(i32 y) const { return (const TPixel*)((const u8*)_m_pPixels + y * _m_pitch); }

    void create(u32 width, u32 height);
    void destroy();
    void copy(i32 x, i32 y, const TBitmapBase& src, i32 srcX, i32 srcY,
              u32 width, u32 height, u8 flags);

    virtual TPixel* allocate(u32 width, u32 height) = 0;
    virtual void free(TPixel* pPixels) = 0;
    virtual u32 computePitch(u32 width) const = 0;

protected:
    u32 _m_width;
    u32 _m_height;
    u32 _m_pitch;
    TPixel* _m_pPixels;
};

template <class TPixel>
TBitmapBase<TPixel>& TBitmapBase<TPixel>::operator=(const TBitmapBase& other)
{
    if (&other == this)
        return *this;
    if (_m_pPixels != NULL) {
        free(_m_pPixels);
        _m_pPixels = NULL;
    }
    _m_width = other._m_width;
    _m_height = other._m_height;
    _m_pitch = computePitch(_m_width);
    if (other._m_pPixels != NULL) {
        _m_pPixels = allocate(_m_width, _m_height);
        copy(0, 0, other, 0, 0, _m_width, _m_height, 0);
    }
    return *this;
}

template <class TPixel>
void TBitmapBase<TPixel>::create(u32 width, u32 height)
{
    if (_m_pPixels != NULL) {
        free(_m_pPixels);
        _m_pPixels = NULL;
    }
    _m_width = width;
    _m_height = height;
    if (_m_width > 0 && _m_height > 0) {
        _m_pitch = computePitch(_m_width);
        _m_pPixels = allocate(_m_width, _m_height);
    }
}

template <class TPixel>
void TBitmapBase<TPixel>::destroy()
{
    if (_m_pPixels != NULL) {
        free(_m_pPixels);
        _m_pPixels = NULL;
        _m_pitch = 0;
        _m_height = 0;
        _m_width = 0;
    }
}

// Copy a width x height block of another bitmap from (srcX, srcY) to
// (x, y), mirrored top to bottom and left to right as the flags ask.
// Nothing is clipped. A vertical flip reads the source rows from the
// block's bottom up; a horizontal one writes each row's pixels in reverse.
template <class TPixel>
void TBitmapBase<TPixel>::copy(i32 x, i32 y, const TBitmapBase& src, i32 srcX, i32 srcY,
                               u32 width, u32 height, u8 flags)
{
    if (!(flags & kFlipVertical)) {
        u8* pDest = (u8*)_m_pPixels + y * _m_pitch + x * sizeof(TPixel);
        const u8* pSrc = (const u8*)src._m_pPixels + srcY * src._m_pitch
                                    + srcX * sizeof(TPixel);
        if (!(flags & kFlipHorizontal)) {
            while (height-- > 0) {
                memcpy(pDest, pSrc, width * sizeof(TPixel));
                pDest += _m_pitch;
                pSrc += src._m_pitch;
            }
        } else {
            while (height-- > 0) {
                TPixel* pDestPixel = (TPixel*)pDest;
                u32 i = width;
                while (i-- > 0)
                    *pDestPixel++ = ((const TPixel*)pSrc)[i];
                pDest += _m_pitch;
                pSrc += src._m_pitch;
            }
        }
    } else {
        u8* pDest = (u8*)_m_pPixels + y * _m_pitch + x * sizeof(TPixel);
        const u8* pSrc = (const u8*)src._m_pPixels
                                    + (srcY + height - 1) * src._m_pitch + srcX * sizeof(TPixel);
        if (!(flags & kFlipHorizontal)) {
            while (height-- > 0) {
                memcpy(pDest, pSrc, width * sizeof(TPixel));
                pDest += _m_pitch;
                pSrc -= src._m_pitch;
            }
        } else {
            while (height-- > 0) {
                TPixel* pDestPixel = (TPixel*)pDest;
                u32 i = width;
                while (i-- > 0)
                    *pDestPixel++ = ((const TPixel*)pSrc)[i];
                pDest += _m_pitch;
                pSrc -= src._m_pitch;
            }
        }
    }
}

template <class TPixel, class TPaletteIndex>
class TBitmap : public TBitmapBase<TPixel> {
public:
    TBitmap() {}
    virtual ~TBitmap();

    // Rows of whole pixels padded to a multiple of four bytes.
    static u32 _alignedPitch(u32 width) { return (width * sizeof(TPixel) + 3) & ~3; }

    virtual TPixel* allocate(u32 width, u32 height);
    virtual void free(TPixel* pPixels);
    virtual u32 computePitch(u32 width) const;
};

template <class TPixel, class TPaletteIndex>
TBitmap<TPixel, TPaletteIndex>::~TBitmap()
{
    this->destroy();
}

template <class TPixel, class TPaletteIndex>
TPixel* TBitmap<TPixel, TPaletteIndex>::allocate(u32 width, u32 height)
{
    TPixel* pPixels = static_cast<TPixel*>(operator new(_alignedPitch(width) * height));
    if (pPixels == NULL)
        throw TAllocationFailure();
    return pPixels;
}

template <class TPixel, class TPaletteIndex>
void TBitmap<TPixel, TPaletteIndex>::free(TPixel* pPixels)
{
    operator delete(pPixels);
}

template <class TPixel, class TPaletteIndex>
u32 TBitmap<TPixel, TPaletteIndex>::computePitch(u32 width) const
{
    return _alignedPitch(width);
}

// The 16-bit RGB 5:5:5 format over TBitmap:
//
//     bit   15   14 .. 10   9 .. 5   4 .. 0
//           -    red        green    blue
template <class TPaletteIndex>
class T16bppBitmapBase : public TBitmap<u16, TPaletteIndex> {
public:
    T16bppBitmapBase() {}

    static i32 redBits() { return 5; }
    static i32 redShift() { return 10; }
    static i32 greenBits() { return 5; }
    static i32 greenShift() { return 5; }
    static i32 blueBits() { return 5; }
    static i32 blueShift() { return 0; }
    static u16 redMask() { return 0x7c00; }
    static u16 greenMask() { return 0x3e0; }
    static u16 blueMask() { return 0x1f; }

    enum { kBlendMask = 0xfbdf };

    // Mix a colour half and half into a rectangle clipped to the bitmap
    // (the obstacle tiles of the obstacle area, in the map edit window and
    // the mini map). The mask clears the low bit of red and green, which
    // leaves room for the carry of the channel below, so halving the sum
    // averages all three channels at once:
    //
    //     pixel & mask   r r r r 0 g g g g 0 b b b b b
    //     colour & mask  r r r r 0 g g g g 0 b b b b b
    //     sum            each channel's carry lands in the 0 above it
    //     sum >> 1       the three averages, each back in place
    //
    // x and y are compared with the bitmap's width and height unsigned, so a
    // rectangle that starts left of or above the bitmap is skipped whole and
    // the clipping of a negative x or y never runs. No caller passes one:
    // the map edit window clips its cells to the painted rectangle, and the
    // mini map's cells start at 0.
    void blendRect(i32 x, i32 y, u32 width, u32 height, u16 color)
    {
        if (x >= this->_m_width || width == 0 || y >= this->_m_height || height == 0)
            return;
        if (x < 0) {
            if (u32(-x) >= width)
                return;
            width += x;
            x = 0;
        }
        if (x + width > this->_m_width)
            width = this->_m_width - x;
        if (y < 0) {
            if (u32(-y) >= height)
                return;
            height += y;
            y = 0;
        }
        if (y + height > this->_m_height)
            height = this->_m_height - y;
        color &= kBlendMask;
        for (; height > 0; height--, y++) {
            u16* pPixel = this->getLine(y) + x;
            for (u32 i = 0; i < width; i++, pPixel++)
                *pPixel = static_cast<u16>((*pPixel & kBlendMask) + color) >> 1;
        }
    }

    // Fill a rectangle clipped to the bitmap (the mini map's cells).
    void fillRect(i32 x, i32 y, u32 width, u32 height, u16 color)
    {
        if (width == 0 || height == 0)
            return;
        if (i32(x + width) < 0 || x >= i32(this->_m_width))
            return;
        if (i32(y + height) < 0 || y >= i32(this->_m_height))
            return;
        if (x < 0) {
            width += x;
            x = 0;
        }
        if (x + width > this->_m_width)
            width = this->_m_width - x;
        if (y < 0) {
            height += y;
            y = 0;
        }
        if (y + height > this->_m_height)
            height = this->_m_height - y;
        u16* pRow = this->getLine(y) + x;
        while (height-- > 0) {
            u32 i = width;
            while (i-- > 0)
                pRow[i] = color;
            pRow = (u16*)((u8*)pRow + this->_m_pitch);
        }
    }

    // Mix a colour one part in four into a rectangle clipped to the bitmap
    // (the map edit window's passability tints and the obstacle area's
    // clear tiles): a pixel becomes the average of itself and its average
    // with the colour, (3 * pixel + colour) / 4.
    //
    // As in blendRect, a rectangle that starts left of or above the bitmap
    // would be skipped whole; the callers never pass one.
    void tintRect(i32 x, i32 y, u32 width, u32 height, u16 color)
    {
        if (x >= this->_m_width || width == 0 || y >= this->_m_height || height == 0)
            return;
        if (x < 0) {
            if (u32(-x) >= width)
                return;
            width += x;
            x = 0;
        }
        if (x + width > this->_m_width)
            width = this->_m_width - x;
        if (y < 0) {
            if (u32(-y) >= height)
                return;
            height += y;
            y = 0;
        }
        if (y + height > this->_m_height)
            height = this->_m_height - y;
        color &= kBlendMask;
        for (; height > 0; height--, y++) {
            u16* pPixel = this->getLine(y) + x;
            for (u32 i = 0; i < width; i++, pPixel++) {
                *pPixel &= kBlendMask;
                *pPixel = (u16)((((*pPixel + color) >> 1) & kBlendMask) + *pPixel) >> 1;
            }
        }
    }
};

// A picture with a copy constructor: a copy has pixels of its own.
class T16bppBitmap : public T16bppBitmapBase<u32> {
public:
    T16bppBitmap() {}
    T16bppBitmap(u32 width, u32 height) { create(width, height); }
    T16bppBitmap(const T16bppBitmap& other) : T16bppBitmapBase<u32>() { *this = other; }

    T16bppBitmap& operator=(const T16bppBitmap& other)
    {
        TBitmapBase<u16>::operator=(other);
        return *this;
    }
};

// A rectangle of a picture's pixels, such as the part of the map window
// that has to be painted.
typedef TExtent<i32, i32> TPixelExtent;

inline bool isEmpty(const TPixelExtent& extent)
{
    return extent.width() <= 0 || extent.height() <= 0;
}

// A picture's top-left pixel has its transparent colour. Draw the others
// with the picture's top-left corner at (x, y), as far as they lie in the
// clip rectangle.
void drawTransparentBitmap(T16bppBitmap* pDest, const TPixelExtent& clip, const T16bppBitmap& bitmap, i32 x, i32 y);
bool isTransparentPixel(const T16bppBitmap& bitmap, i32 x, i32 y);

#endif
