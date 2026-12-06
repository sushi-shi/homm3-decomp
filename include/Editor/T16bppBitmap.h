// T16bppBitmap.h - the editor's bitmap templates. TBitmap allocates with
// operator new and pads rows to four bytes. The member names are not
// recorded.
#ifndef HOMM3_EDITOR_T16BPPBITMAP_H
#define HOMM3_EDITOR_T16BPPBITMAP_H

#include <string.h>

#include "exceptions.h"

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

    virtual TBitmapBase& operator=(const TBitmapBase& other)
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

    unsigned int getWidth() const { return _m_width; }
    unsigned int getHeight() const { return _m_height; }
    unsigned int getPitch() const { return _m_pitch; }
    TPixel* getPixels() { return _m_pPixels; }
    // The first pixel of row y: the map edit window's tile layers and the
    // tint/fill bodies address rows through it.
    TPixel* getLine(int y) { return (TPixel*)((unsigned char*)_m_pPixels + y * _m_pitch); }

    void create(unsigned int width, unsigned int height)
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

    void destroy()
    {
        if (_m_pPixels != NULL) {
            free(_m_pPixels);
            _m_pPixels = NULL;
            _m_pitch = 0;
            _m_height = 0;
            _m_width = 0;
        }
    }

    void copy(int x, int y, const TBitmapBase& src, int srcX, int srcY,
              unsigned int width, unsigned int height, unsigned int flags)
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

    virtual TPixel* allocate(unsigned int width, unsigned int height) = 0;
    virtual void free(TPixel* pPixels) = 0;
    virtual unsigned int computePitch(unsigned int width) const = 0;

protected:
    unsigned int _m_width;
    unsigned int _m_height;
    unsigned int _m_pitch;
    TPixel* _m_pPixels;
};

template <class TPixel, class TPaletteIndex>
class TBitmap : public TBitmapBase<TPixel> {
public:
    TBitmap() {}
    virtual ~TBitmap() { destroy(); }

    // Rows of whole pixels padded to a multiple of four bytes.
    static unsigned int _alignedPitch(unsigned int width) { return (width * sizeof(TPixel) + 3) & ~3; }

    virtual TPixel* allocate(unsigned int width, unsigned int height)
    {
        TPixel* pPixels = static_cast<TPixel*>(operator new(_alignedPitch(width) * height));
        if (pPixels == NULL)
            throw TAllocationFailure();
        return pPixels;
    }

    virtual void free(TPixel* pPixels) { operator delete(pPixels); }

    virtual unsigned int computePitch(unsigned int width) const { return _alignedPitch(width); }
};

// The 16-bit RGB 5:5:5 format over TBitmap. It adds no virtual of its
// own.
template <class TPaletteIndex>
class T16bppBitmapBase : public TBitmap<unsigned short, TPaletteIndex> {
public:
    static int redBits() { return 5; }
    static int redShift() { return 10; }
    static int greenBits() { return 5; }
    static int greenShift() { return 5; }
    static int blueBits() { return 5; }
    static int blueShift() { return 0; }
    static unsigned short redMask() { return 0x7c00; }
    static unsigned short greenMask() { return 0x3e0; }
    static unsigned short blueMask() { return 0x1f; }

    // Mixes a colour into a rectangle clipped to the bitmap: half and half,
    // or one part in four (the map edit window's obstacle and passability
    // tints). The mask drops the low bit of the red and green channels so
    // that the sums cannot carry.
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
        color &= 0xfbdf;
        for (; height > 0; height--, y++) {
            unsigned short* pPixel = this->getLine(y) + x;
            for (unsigned int i = 0; i < width; i++, pPixel++)
                *pPixel = static_cast<unsigned short>((*pPixel & 0xfbdf) + color) >> 1;
        }
    }

    // Fills a rectangle clipped to the bitmap (the mini map's cells).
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

    // The pixel is masked in place before the blend reads it back.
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
        color &= 0xfbdf;
        for (; height > 0; height--, y++) {
            unsigned short* pPixel = this->getLine(y) + x;
            for (unsigned int i = 0; i < width; i++, pPixel++) {
                *pPixel &= 0xfbdf;
                *pPixel = (unsigned short)((((*pPixel + color) >> 1) & 0xfbdf) + *pPixel) >> 1;
            }
        }
    }
};

#endif
