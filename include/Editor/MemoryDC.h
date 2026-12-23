// The editor's memory DC and its GDI helpers. The transparent blits treat
// one colour of a bitmap, by default its top-left pixel, as see-through;
// the menu helpers skip separators.
#ifndef HOMM3_EDITOR_MEMORYDC_H
#define HOMM3_EDITOR_MEMORYDC_H

#include "fixed_ints.h"
#include "exceptions.h"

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
void drawTransparentBitmap(CDC* pDC, CBitmap* pBitmap, i32 x, i32 y, COLORREF transparentColor);
void drawTransparentBitmap(CDC* pDC, CBitmap* pBitmap, i32 x, i32 y);
bool isPixelColor(CBitmap* pBitmap, i32 x, i32 y, COLORREF color);
bool isTransparentPixel(CBitmap* pBitmap, i32 x, i32 y);
u32 getFirstMenuItem(CMenu* pMenu);
bool setMenuItemText(CMenu* pMenu, u32& index, CString text);

#endif
