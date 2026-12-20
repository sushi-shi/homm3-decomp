// The editor's bitmap templates. TBitmapBase owns a pixel buffer of
// width x height rows, pitch bytes apart, and leaves allocation, release
// and the row pitch to its derived classes; its assignment reallocates
// through them and copies the pixels. TBitmap allocates with operator new
// and pads rows to four bytes. T16bppBitmapBase adds the 16-bit RGB 5:5:5
// format and fills and tints rectangles of it.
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
//
// Evidence: Loki h3maped; the header name is Loki's. RTTI proves
// TBitmapBase<unsigned short> and TBitmap<unsigned short, unsigned long>
// (h3maped vtables 0x531e54 and 0x531e6c, five slots each: slot 1 the
// assignment, pure slots 2..4 allocation, release and pitch). Every body
// is a COMDAT that DIBSection.cpp emits first (0x40d38f..0x40d6b1). The
// member names are not recorded.
//
// Evidence: Where the bodies stand is what both editors' DIBSection objects
// show (h3maped 0x40d38f..0x40d6b1, h3ccmped 0x41d480..0x41d670):
// ~TBitmapBase, ??_GTBitmapBase, ??_GTBitmap, then operator=, create,
// destroy, ~TBitmap, allocate, free, computePitch and last copy. VC6 writes
// the in-class bodies of a round of instances first, then the compiler's
// own members, and the members defined behind their class after those,
// class by class in declaration order (docs/vc6/emission-order.md). So
// ~TBitmapBase is an in-class body and the seven behind the deleting
// destructors are defined behind their classes; as in-class bodies
// allocate, free and computePitch led the batch and ??_GTBitmapBase closed
// it. copy follows whichever way it is defined: only operator= needs it.
#ifndef HOMM3_EDITOR_T16BPPBITMAP_H
#define HOMM3_EDITOR_T16BPPBITMAP_H

#include <string.h>

#include "exceptions.h"
#include "va.h"

template <class TPixel>
class TBitmapBase {
public:
    // copy's flags: mirror the rows top to bottom, the pixels left to right.
    enum {
        kFlipVertical = 1,
        kFlipHorizontal = 2
    };

    TBitmapBase() : _m_width(0), _m_height(0), _m_pitch(0), _m_pPixels(NULL) {}
    // VA instance: TBitmapBase<unsigned short>::~TBitmapBase
    VA(0x0040d38f, 0x7)
    virtual ~TBitmapBase() {}

    virtual TBitmapBase& operator=(const TBitmapBase& other);

    unsigned int getWidth() const { return _m_width; }
    unsigned int getHeight() const { return _m_height; }
    unsigned int getPitch() const { return _m_pitch; }
    TPixel* getPixels() { return _m_pPixels; }
    // The first pixel of row y.
    //
    // Evidence: Loki's getImgLine over its GdkImage. The map edit window's
    // tile layers and the tint/fill bodies address rows through it; its
    // inline argument binding fixes the row load order.
    TPixel* getLine(int y) { return (TPixel*)((unsigned char*)_m_pPixels + y * _m_pitch); }

    void create(unsigned int width, unsigned int height);
    void destroy();
    void copy(int x, int y, const TBitmapBase& src, int srcX, int srcY,
              unsigned int width, unsigned int height, unsigned char flags);

    virtual TPixel* allocate(unsigned int width, unsigned int height) = 0;
    virtual void free(TPixel* pPixels) = 0;
    virtual unsigned int computePitch(unsigned int width) const = 0;

protected:
    unsigned int _m_width;
    unsigned int _m_height;
    unsigned int _m_pitch;
    TPixel* _m_pPixels;
};

template <class TPixel>
// VA instance: TBitmapBase<unsigned short>::operator=
VA(0x0040d3cf, 0x6e)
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
// VA instance: TBitmapBase<unsigned short>::create
VA(0x0040d43d, 0x49)
void TBitmapBase<TPixel>::create(unsigned int width, unsigned int height)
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
// VA instance: TBitmapBase<unsigned short>::destroy
VA(0x0040d486, 0x22)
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
//
// Evidence: The flags are one byte. C2 offers the parameter homes to
// spilled values in the order of its stack-symbol list, sorted by size and
// then by reference count, so a byte parameter's home leads: the memcpy
// byte count and the reversed source pointer live in the flags home
// (+0x24), the memcpy row counter in width's (+0x1c), the reversed row
// counter in height's and the pixel counter in src's. As `unsigned int`,
// the flags sat behind width, src and height and every home rotated. The
// fifteen editor builds from RoE 1.0 to Complete all have these homes, and
// the one caller pushes a zero dword either way. The postdecrement pixel
// countdown gives the unsigned bottom test in both horizontal-flip arms,
// as in fillRect below.
template <class TPixel>
// VA instance: TBitmapBase<unsigned short>::copy
VA(0x0040d544, 0x16d)
void TBitmapBase<TPixel>::copy(int x, int y, const TBitmapBase& src, int srcX, int srcY,
                               unsigned int width, unsigned int height, unsigned char flags)
{
    if (!(flags & kFlipVertical)) {
        unsigned char* pDest = (unsigned char*)_m_pPixels + y * _m_pitch + x * sizeof(TPixel);
        const unsigned char* pSrc = (const unsigned char*)src._m_pPixels + srcY * src._m_pitch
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
                unsigned int i = width;
                while (i-- > 0)
                    *pDestPixel++ = ((const TPixel*)pSrc)[i];
                pDest += _m_pitch;
                pSrc += src._m_pitch;
            }
        }
    } else {
        unsigned char* pDest = (unsigned char*)_m_pPixels + y * _m_pitch + x * sizeof(TPixel);
        const unsigned char* pSrc = (const unsigned char*)src._m_pPixels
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
                unsigned int i = width;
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
    static unsigned int _alignedPitch(unsigned int width) { return (width * sizeof(TPixel) + 3) & ~3; }

    virtual TPixel* allocate(unsigned int width, unsigned int height);
    virtual void free(TPixel* pPixels);
    virtual unsigned int computePitch(unsigned int width) const;
};

template <class TPixel, class TPaletteIndex>
// VA instance: TBitmap<unsigned short, unsigned long>::~TBitmap
VA(0x0040d4a8, 0x33)
TBitmap<TPixel, TPaletteIndex>::~TBitmap()
{
    destroy();
}

template <class TPixel, class TPaletteIndex>
// VA instance: TBitmap<unsigned short, unsigned long>::allocate
VA(0x0040d4db, 0x38)
TPixel* TBitmap<TPixel, TPaletteIndex>::allocate(unsigned int width, unsigned int height)
{
    TPixel* pPixels = static_cast<TPixel*>(operator new(_alignedPitch(width) * height));
    if (pPixels == NULL)
        throw TAllocationFailure();
    return pPixels;
}

template <class TPixel, class TPaletteIndex>
// VA instance: TBitmap<unsigned short, unsigned long>::free
VA(0x0040d52a, 0xd)
void TBitmap<TPixel, TPaletteIndex>::free(TPixel* pPixels)
{
    operator delete(pPixels);
}

template <class TPixel, class TPaletteIndex>
// VA instance: TBitmap<unsigned short, unsigned long>::computePitch
VA(0x0040d537, 0xd)
unsigned int TBitmap<TPixel, TPaletteIndex>::computePitch(unsigned int width) const
{
    return _alignedPitch(width);
}

// The 16-bit RGB 5:5:5 format over TBitmap:
//
//     bit   15   14 .. 10   9 .. 5   4 .. 0
//           -    red        green    blue
//
// Evidence: Loki's accessors. It adds no virtual of its own: h3maped keeps
// no vtable for it, and its implicit destructor (0x40d18f) is TBitmap's
// body.
template <class TPaletteIndex>
class T16bppBitmapBase : public TBitmap<unsigned short, TPaletteIndex> {
public:
    // Evidence: Declared, as TBitmap's: with the compiler's own constructor
    // here ??_GTBitmap leads ??_GTBitmapBase in DIBSection's closing batch;
    // both editors have them the other way round (h3maped 0x40d396,
    // 0x40d3b3; h3ccmped 0x41d490, 0x41d4b0). Any earlier instance of
    // TBitmapBase<unsigned short> would do the same; none is known.
    T16bppBitmapBase() {}

    static int redBits() { return 5; }
    static int redShift() { return 10; }
    static int greenBits() { return 5; }
    static int greenShift() { return 5; }
    static int blueBits() { return 5; }
    static int blueShift() { return 0; }
    static unsigned short redMask() { return 0x7c00; }
    static unsigned short greenMask() { return 0x3e0; }
    static unsigned short blueMask() { return 0x1f; }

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
    //
    // Evidence: The names of this and tintRect are not proven.
    // VA instance: T16bppBitmapBase<unsigned long>::blendRect
    VA(0x0046f33b, 0xb5)
    void blendRect(int x, int y, unsigned int width, unsigned int height, unsigned short color)
    {
        if (x >= this->_m_width || width == 0 || y >= this->_m_height || height == 0)
            return;
        if (x < 0) {
            if (unsigned(-x) >= width)
                return;
            width += x;
            x = 0;
        }
        if (x + width > this->_m_width)
            width = this->_m_width - x;
        if (y < 0) {
            if (unsigned(-y) >= height)
                return;
            height += y;
            y = 0;
        }
        if (y + height > this->_m_height)
            height = this->_m_height - y;
        color &= kBlendMask;
        for (; height > 0; height--, y++) {
            unsigned short* pPixel = this->getLine(y) + x;
            for (unsigned int i = 0; i < width; i++, pPixel++)
                *pPixel = static_cast<unsigned short>((*pPixel & kBlendMask) + color) >> 1;
        }
    }

    // Fill a rectangle clipped to the bitmap (the mini map's cells).
    // VA instance: T16bppBitmapBase<unsigned long>::fillRect
    VA(0x00488486, 0xbf)
    void fillRect(int x, int y, unsigned int width, unsigned int height, unsigned short color)
    {
        if (width == 0 || height == 0)
            return;
        if (int(x + width) < 0 || x >= int(this->_m_width))
            return;
        if (int(y + height) < 0 || y >= int(this->_m_height))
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
        unsigned short* pRow = this->getLine(y) + x;
        while (height-- > 0) {
            unsigned int i = width;
            while (i-- > 0)
                pRow[i] = color;
            pRow = (unsigned short*)((unsigned char*)pRow + this->_m_pitch);
        }
    }

    // Mix a colour one part in four into a rectangle clipped to the bitmap
    // (the map edit window's passability tints and the obstacle area's
    // clear tiles): a pixel becomes the average of itself and its average
    // with the colour, (3 * pixel + colour) / 4.
    //
    // As in blendRect, a rectangle that starts left of or above the bitmap
    // would be skipped whole; the callers never pass one.
    //
    // Evidence: The pixel is masked in place before the blend reads it
    // back: VC6 drops that dead store but keeps the 16-bit AND DX,SI it
    // implies, where a separately masked local (even through &= or a ushort
    // cast) ANDs EDX,ESI.
    // VA instance: T16bppBitmapBase<unsigned long>::tintRect
    VA(0x0046f3f0, 0xde)
    void tintRect(int x, int y, unsigned int width, unsigned int height, unsigned short color)
    {
        if (x >= this->_m_width || width == 0 || y >= this->_m_height || height == 0)
            return;
        if (x < 0) {
            if (unsigned(-x) >= width)
                return;
            width += x;
            x = 0;
        }
        if (x + width > this->_m_width)
            width = this->_m_width - x;
        if (y < 0) {
            if (unsigned(-y) >= height)
                return;
            height += y;
            y = 0;
        }
        if (y + height > this->_m_height)
            height = this->_m_height - y;
        color &= kBlendMask;
        for (; height > 0; height--, y++) {
            unsigned short* pPixel = this->getLine(y) + x;
            for (unsigned int i = 0; i < width; i++, pPixel++) {
                *pPixel &= kBlendMask;
                *pPixel = (unsigned short)((((*pPixel + color) >> 1) & kBlendMask) + *pPixel) >> 1;
            }
        }
    }
};

#endif  /* HOMM3_EDITOR_T16BPPBITMAP_H */
