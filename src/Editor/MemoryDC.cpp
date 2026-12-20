// The editor's memory DC errors and GDI helpers. drawTransparentBitmap
// masks the transparent colour out of the bitmap and the bitmap out of the
// background in memory, then copies the combination in one blit.
#include "Editor/stdafx.h"

#include <string>

#include "va.h"
#include "Editor/DCAttributeSelector.h"
#include "Editor/GDIObjectSelector.h"
#include "Editor/MemoryDC.h"

// A bitmap's transparent colour is its top-left pixel's.
COLORREF getTransparentColor(CBitmap* pBitmap)
{
    CDC dc;
    dc.CreateCompatibleDC(NULL);
    TGDIObjectSelector<CBitmap> selector(&dc, pBitmap);
    return dc.GetPixel(0, 0);
}

TMemoryDC::TError::TError()
{
}

TGDIObjectSelectorError::TGDIObjectSelectorError()
{
}

// Draw a bitmap at (x, y) with its pixels of the transparent colour left
// out. A monochrome mask is white where the bitmap has that colour; the
// background keeps the screen there, the foreground keeps the bitmap
// everywhere else, and the two are combined before one copy to the screen:
//
//     bitmap      mask        background         foreground
//                             screen AND mask    bitmap AND NOT mask
//     ..##..      ##..##      ss..ss             ..##..
//     .####.      #....#      s....s     OR      .####.    -> (x, y)
//     ..##..      ##..##      ss..ss             ..##..
void drawTransparentBitmap(CDC* pDC, CBitmap* pBitmap, int x, int y, COLORREF transparentColor)
{
    BITMAP bitmap;
    pBitmap->GetBitmap(&bitmap);
    CSize size(bitmap.bmWidth, bitmap.bmHeight);
    CDC imageDC;
    CDC inverseMaskDC;
    CDC maskDC;
    CDC backgroundDC;
    CDC foregroundDC;
    CBitmap inverseMaskBitmap;
    CBitmap maskBitmap;
    CBitmap backgroundBitmap;
    CBitmap foregroundBitmap;
    try {
        if (!imageDC.CreateCompatibleDC(pDC))
            return;
        TGDIObjectSelector<CBitmap> imageSelector(&imageDC, pBitmap);
        if (!inverseMaskDC.CreateCompatibleDC(pDC)
            || !inverseMaskBitmap.CreateBitmap(size.cx, size.cy, 1, 1, NULL))
            return;
        TGDIObjectSelector<CBitmap> inverseMaskSelector(&inverseMaskDC, &inverseMaskBitmap);
        if (!maskDC.CreateCompatibleDC(pDC)
            || !maskBitmap.CreateBitmap(size.cx, size.cy, 1, 1, NULL))
            return;
        TGDIObjectSelector<CBitmap> maskSelector(&maskDC, &maskBitmap);
        if (!backgroundDC.CreateCompatibleDC(pDC)
            || !backgroundBitmap.CreateCompatibleBitmap(pDC, size.cx, size.cy))
            return;
        TGDIObjectSelector<CBitmap> backgroundSelector(&backgroundDC, &backgroundBitmap);
        if (!foregroundDC.CreateCompatibleDC(pDC)
            || !foregroundBitmap.CreateCompatibleBitmap(pDC, size.cx, size.cy))
            return;
        TGDIObjectSelector<CBitmap> foregroundSelector(&foregroundDC, &foregroundBitmap);
        {
            TBkColorSelector bkColorSelector(&imageDC, transparentColor);
            maskDC.BitBlt(0, 0, size.cx, size.cy, &imageDC, 0, 0, SRCCOPY);
        }
        inverseMaskDC.BitBlt(0, 0, size.cx, size.cy, &maskDC, 0, 0, NOTSRCCOPY);
        backgroundDC.BitBlt(0, 0, size.cx, size.cy, pDC, x, y, SRCCOPY);
        backgroundDC.BitBlt(0, 0, size.cx, size.cy, &maskDC, 0, 0, SRCAND);
        foregroundDC.BitBlt(0, 0, size.cx, size.cy, &imageDC, 0, 0, SRCCOPY);
        foregroundDC.BitBlt(0, 0, size.cx, size.cy, &inverseMaskDC, 0, 0, SRCAND);
        backgroundDC.BitBlt(0, 0, size.cx, size.cy, &foregroundDC, 0, 0, SRCPAINT);
        pDC->BitBlt(x, y, size.cx, size.cy, &backgroundDC, 0, 0, SRCCOPY);
    } catch (const TGDIObjectSelector<CBitmap>::TError&) {
    }
}

void drawTransparentBitmap(CDC* pDC, CBitmap* pBitmap, int x, int y)
{
    drawTransparentBitmap(pDC, pBitmap, x, y, getTransparentColor(pBitmap));
}

bool isPixelColor(CBitmap* pBitmap, int x, int y, COLORREF color)
{
    CDC dc;
    dc.CreateCompatibleDC(NULL);
    TGDIObjectSelector<CBitmap> selector(&dc, pBitmap);
    return dc.GetPixel(x, y) == color;
}

bool isTransparentPixel(CBitmap* pBitmap, int x, int y)
{
    return isPixelColor(pBitmap, x, y, getTransparentColor(pBitmap));
}

// The index of a menu's first item that is not a separator.
unsigned int getFirstMenuItem(CMenu* pMenu)
{
    unsigned int index = 0;
    MENUITEMINFO info;
    info.cbSize = sizeof(info);
    info.fMask = MIIM_TYPE;
    info.dwTypeData = NULL;
    for (;;) {
        info.cch = 0;
        pMenu->GetMenuItemInfo(index, &info, TRUE);
        if (!(info.fType & MFT_SEPARATOR))
            break;
        index++;
    }
    return index;
}

// Set the text of the item at index and move index on to the next item
// that is not a separator; false when there is none.
bool setMenuItemText(CMenu* pMenu, unsigned int& index, CString text)
{
    MENUITEMINFO info;
    info.cbSize = sizeof(info);
    info.fMask = MIIM_TYPE;
    info.dwTypeData = NULL;
    info.cch = 0;
    pMenu->GetMenuItemInfo(index, &info, TRUE);
    info.dwTypeData = text.GetBuffer(0);
    ::SetMenuItemInfo(pMenu->m_hMenu, index, TRUE, &info);
    text.ReleaseBuffer();
    info.dwTypeData = NULL;
    for (;;) {
        index++;
        if (index >= pMenu->GetMenuItemCount())
            return false;
        info.cch = 0;
        pMenu->GetMenuItemInfo(index, &info, TRUE);
        if (!(info.fType & MFT_SEPARATOR))
            return true;
    }
}
