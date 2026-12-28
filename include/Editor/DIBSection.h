// A 16-bit bitmap whose pixels are a GDI DIB section, so GDI can draw into
// it and the editor can write its pixels directly. Its CBitmap base holds
// the section's handle.
#ifndef HOMM3_EDITOR_DIBSECTION_H
#define HOMM3_EDITOR_DIBSECTION_H

#include "fixed_ints.h"
#include "Editor/T16bppBitmap.h"

class T16bppDIBSection : public T16bppBitmapBase<u32>, public CBitmap {
public:
    T16bppDIBSection();
    T16bppDIBSection(u32 width, u32 height);
    T16bppDIBSection(const T16bppDIBSection& other);
    virtual ~T16bppDIBSection();

    virtual T16bppDIBSection& operator=(const T16bppDIBSection& other);

    virtual u16* allocate(u32 width, u32 height);
    virtual void free(u16* pPixels);
};

#endif
