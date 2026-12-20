// The editor's memory DC and its GDI helpers. The transparent blits treat
// one colour of a bitmap, by default its top-left pixel, as see-through;
// the menu helpers skip separators.
#ifndef HOMM3_EDITOR_MEMORYDC_H
#define HOMM3_EDITOR_MEMORYDC_H

#include "exceptions.h"
#include "va.h"

class TMemoryDC : public CDC {
public:
    class TError : public TRuntimeError {
    public:
        TError();
    };

    TMemoryDC(CDC* pDC)
    {
        if (!CreateCompatibleDC(pDC))
            throw TError();
    }
};

COLORREF getTransparentColor(CBitmap* pBitmap);
void drawTransparentBitmap(CDC* pDC, CBitmap* pBitmap, int x, int y, COLORREF transparentColor);
void drawTransparentBitmap(CDC* pDC, CBitmap* pBitmap, int x, int y);
bool isPixelColor(CBitmap* pBitmap, int x, int y, COLORREF color);
bool isTransparentPixel(CBitmap* pBitmap, int x, int y);
unsigned int getFirstMenuItem(CMenu* pMenu);
bool setMenuItemText(CMenu* pMenu, unsigned int& index, CString text);

#endif
