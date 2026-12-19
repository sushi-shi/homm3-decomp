// The editor's DIB section bitmaps. The pixels are the section's bits,
// top-down (negative height); releasing them deletes the section. The
// destructor releases them itself: by the time TBitmap's destructor runs,
// the release it calls is TBitmap's own.
//
// Evidence: h3maped 0x40d0cd..0x40d6b1, name inferred.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "va.h"
#include "Editor/DIBSection.h"

// TBitmapBase's destructor in the campaign editor.
//
// Evidence: Campaign bitmap destructors unwind through this base vptr
// restoration. Its seven bytes and TBitmapBase<unsigned short> vtable
// identify the body.
VA_COMPGEN_AT(h3ccmped, 0x0041d480, 0x7, IMPLICIT_DTOR, TBitmapBase)

// The copy constructor: the bases start empty (CObject's own copy is
// private) and the assignment copies the pixels into a section of this
// bitmap's own.
//
// Evidence: No caller in either editor, so /OPT:REF leaves no body; it is
// the first function of the object, so its vtable batch (CBitmap's and
// CGdiObject's destructors, ??_GT16bppDIBSection,
// ~T16bppBitmapBase<unsigned long>) comes out ahead of the default
// constructor, as both editors have it (h3maped 0x40d0e9..0x40d1c2,
// h3ccmped 0x41cfe0..0x41d060).
T16bppDIBSection::T16bppDIBSection(const T16bppDIBSection& other)
{
    *this = other;
}

VA(0x0040d1c2, 0x28)
T16bppDIBSection::T16bppDIBSection()
{
}

VA(0x0040d1ea, 0x59)
T16bppDIBSection::T16bppDIBSection(unsigned int width, unsigned int height)
{
    create(width, height);
}

VA_COMPGEN(0x0040d173, 0x1c, SCALAR_DELETING_DTOR, T16bppDIBSection)

VA(0x0040d243, 0x70)
T16bppDIBSection::~T16bppDIBSection()
{
    destroy();
}

// Copy another DIB section's pixels into a section of this bitmap's own.
//
// Evidence: Campaign 0x41d200 returns on self-assignment before the
// expanded base assignment saves its copy-loop registers.
VA(0x0040d2b3, 0x18)
T16bppDIBSection& T16bppDIBSection::operator=(const T16bppDIBSection& other)
{
    if (&other == this)
        return *this;
    TBitmapBase<unsigned short>::operator=(other);
    return *this;
}

// Create a top-down 16-bit (5:5:5) DIB section of the given size.
VA(0x0040d2cb, 0xb2)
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

VA(0x0040d37d, 0x12)
void T16bppDIBSection::free(unsigned short* pPixels)
{
    ::DeleteObject(Detach());
}
