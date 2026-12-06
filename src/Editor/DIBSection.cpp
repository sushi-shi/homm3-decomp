// DIBSection.cpp - the editor's DIB section bitmaps. The pixels are the
// section's bits, top-down (negative height); releasing them deletes the
// section. The destructor releases them itself before TBitmap's
// destructor runs with TBitmap's release.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "Editor/DIBSection.h"

T16bppDIBSection::T16bppDIBSection()
{
}

T16bppDIBSection::T16bppDIBSection(unsigned int width, unsigned int height)
{
    create(width, height);
}

T16bppDIBSection::~T16bppDIBSection()
{
    destroy();
}

T16bppDIBSection& T16bppDIBSection::operator=(const T16bppDIBSection& other)
{
    if (&other == this)
        return *this;
    TBitmapBase<unsigned short>::operator=(other);
    return *this;
}

unsigned short* T16bppDIBSection::allocate(unsigned int width, unsigned int height)
{
    BITMAPINFO info;
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -static_cast<int>(height);
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 16;
    info.bmiHeader.biCompression = BI_RGB;
    info.bmiHeader.biSizeImage = 0;
    info.bmiHeader.biXPelsPerMeter = 0;
    info.bmiHeader.biYPelsPerMeter = 0;
    info.bmiHeader.biClrUsed = 0;
    info.bmiHeader.biClrImportant = 0;
    CClientDC dc(NULL);
    void* pBits;
    HBITMAP hBitmap = ::CreateDIBSection(dc.GetSafeHdc(), &info, DIB_RGB_COLORS,
                                         &pBits, NULL, 0);
    if (hBitmap == NULL)
        throw TRuntimeError();
    Attach(hBitmap);
    return static_cast<unsigned short*>(pBits);
}

void T16bppDIBSection::free(unsigned short* pPixels)
{
    ::DeleteObject(Detach());
}
