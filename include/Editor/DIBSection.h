// DIBSection.h - a 16-bit bitmap whose pixels are a GDI DIB section.
#ifndef HOMM3_EDITOR_DIBSECTION_H
#define HOMM3_EDITOR_DIBSECTION_H

#include "Editor/T16bppBitmap.h"

class T16bppDIBSection : public T16bppBitmapBase<unsigned long>, public CBitmap {
public:
    T16bppDIBSection();
    T16bppDIBSection(unsigned int width, unsigned int height);
    virtual ~T16bppDIBSection();

    virtual T16bppDIBSection& operator=(const T16bppDIBSection& other);

    virtual unsigned short* allocate(unsigned int width, unsigned int height);
    virtual void free(unsigned short* pPixels);
};

#endif
