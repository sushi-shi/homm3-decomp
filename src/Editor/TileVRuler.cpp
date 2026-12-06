#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>

#include "Editor/DCAttributeSelector.h"
#include "Editor/GDIObjectSelector.h"
#include "Editor/MemoryDC.h"
#include "Editor/TileVRuler.h"

// The font is measured in the stock-font test's success branch.
TTileVRuler::TTileVRuler(CWnd* pParent, unsigned int range, TZoom zoom)
    : _m_startTileY(0),
      _m_range(range),
      _m_highlight(range),
      _m_zoom(zoom)
{
    static CString className;
    if (className.IsEmpty())
        className = AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(NULL, IDC_ARROW));
    if (!Create(className, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, CRect(0, 0, 0, 0), pParent, 0))
        throw TRuntimeError();
    CClientDC dc(this);
    if (_m_font.CreateStockObject(DEFAULT_GUI_FONT) || _m_font.CreateStockObject(SYSTEM_FONT)) {
        TGDIObjectSelector<CFont> fontSelector(&dc, &_m_font);
        TEXTMETRIC tm;
        dc.GetTextMetrics(&tm);
        _m_width = tm.tmHeight + tm.tmExternalLeading;
    } else
        throw TRuntimeError();
}

TTileVRuler::~TTileVRuler()
{
}

void TTileVRuler::move(const CPoint& pos, unsigned int height)
{
    MoveWindow(pos.x, pos.y, _m_width, height);
}

void TTileVRuler::setStartTile(int startTile)
{
    if (startTile != _m_startTileY) {
        _m_startTileY = startTile;
        Invalidate(FALSE);
        UpdateWindow();
    }
}

void TTileVRuler::setZoom(TZoom zoom)
{
    if (zoom != _m_zoom) {
        _m_zoom = zoom;
        Invalidate(FALSE);
        UpdateWindow();
    }
}

void TTileVRuler::setRange(unsigned int range)
{
    _m_range = range;
    _m_highlight = range;
    setStartTile(0);
}

void TTileVRuler::setHighlight(unsigned int tile)
{
    tile = min(tile, _m_range);
    if (tile == _m_highlight)
        return;
    CClientDC dc(this);
    TGDIObjectSelector<CFont> fontSelector(&dc, &_m_font);
    if (_m_highlight < _m_range) {
        unsigned int height = _computeHighlightHeight(&dc);
        int pos = _computeHighlightPos(height);
        CRect rect(0, pos, _m_width, pos + height);
        InvalidateRect(&rect, FALSE);
    }
    _m_highlight = tile;
    _m_highlightText.Format("%d", tile);
    if (_m_highlight < _m_range) {
        unsigned int height = _computeHighlightHeight(&dc);
        int pos = _computeHighlightPos(height);
        CRect rect(0, pos, _m_width, pos + height);
        InvalidateRect(&rect, FALSE);
    }
    UpdateWindow();
}

unsigned int TTileVRuler::_computeHighlightHeight(CDC* pDC)
{
    assert(_m_highlight < _m_range);
    assert(_m_highlight >= _m_startTileY);
    TGDIObjectSelector<CFont> fontSelector(pDC, &_m_font);
    // The label runs along the ruler: its text width is its height here.
    unsigned int textHeight = pDC->GetTextExtent(_m_highlightText).cx + 4;
    unsigned int tileHeight = akZoomTraits[_m_zoom].m_tileSize;
    return max(textHeight, tileHeight);
}

// The highlight's top edge: centred on its tile.
int TTileVRuler::_computeHighlightPos(unsigned int height) const
{
    assert(_m_highlight < _m_range);
    unsigned int tileHeight = akZoomTraits[_m_zoom].m_tileSize;
    assert(height >= tileHeight);
    int tilePos = (_m_highlight - _m_startTileY) * tileHeight;
    return tilePos - (height - tileHeight) / 2;
}

BEGIN_MESSAGE_MAP(TTileVRuler, CWnd)
    ON_WM_WINDOWPOSCHANGING()
    ON_WM_PAINT()
    ON_WM_SIZE()
END_MESSAGE_MAP()

void TTileVRuler::OnWindowPosChanging(WINDOWPOS* lpwndpos)
{
    Default();
    lpwndpos->cx = _m_width;
}

// Each number is drawn left to right into a bitmap of its own; its pixels go
// into the back buffer column by column from the bottom up.
void TTileVRuler::OnPaint()
{
    CPaintDC paintDC(this);
    int tileHeight = akZoomTraits[_m_zoom].m_tileSize;
    TMemoryDC dc(&paintDC);
    TGDIObjectSelector<CBitmap> bitmapSelector(&dc, &_m_backBuffer);
    CRect clipRect;
    paintDC.GetClipBox(&clipRect);
    dc.SelectClipRgn(NULL);
    dc.IntersectClipRect(&clipRect);
    CBrush backgroundBrush(GetSysColor(COLOR_WINDOW));
    TGDIObjectSelector<CBrush> backgroundBrushSelector(&dc, &backgroundBrush);
    dc.PatBlt(clipRect.left, clipRect.top, clipRect.Width(), clipRect.Height(), PATCOPY);
    unsigned int fromY = _m_startTileY + clipRect.top / tileHeight;
    if (fromY < _m_range) {
        unsigned int toY = _m_startTileY + (clipRect.bottom + tileHeight - 1) / tileHeight;
        if (toY > _m_range)
            toY = _m_range;
        CPen pen(PS_SOLID, 1, GetSysColor(COLOR_WINDOWTEXT));
        TGDIObjectSelector<CPen> penSelector(&dc, &pen);
        int y;
        for (y = fromY; y < (int)toY; y++) {
            int lineY = (y - _m_startTileY + 1) * tileHeight - 1;
            dc.MoveTo(0, lineY);
            dc.LineTo(_m_width + 1, lineY);
        }
        T16bppDIBSection labelBitmap(tileHeight, _m_width);
        TMemoryDC labelDC(&dc);
        TGDIObjectSelector<CBitmap> labelBitmapSelector(&labelDC, &labelBitmap);
        TGDIObjectSelector<CFont> fontSelector(&labelDC, &_m_font);
        TTextColorSelector textColorSelector(&labelDC, GetSysColor(COLOR_WINDOWTEXT));
        TBkColorSelector bkColorSelector(&labelDC, GetSysColor(COLOR_WINDOW));
        for (y = fromY; y < (int)toY; y++) {
            CString text;
            text.Format("%d", y);
            CSize textSize = labelDC.GetTextExtent(text);
            CPoint textPos((tileHeight - textSize.cx) / 2, (_m_width - textSize.cy) / 2);
            labelDC.TextOut(textPos.x, textPos.y, text);
            int top = textPos.y > 0 ? textPos.y : 0;
            int left = textPos.x;
            if (left <= 1)
                left = 1;
            int first = left;
            int bottom = min(textPos.y + textSize.cy, _m_width);
            int right = min(textPos.x + textSize.cx, tileHeight);
            CPoint destPos(0, (y - _m_startTileY + 1) * tileHeight - left);
            if (destPos.y > clipRect.bottom) {
                first = destPos.y - clipRect.bottom + left;
                destPos.y = clipRect.bottom;
            }
            if (first < right) {
                for (int row = top; row < bottom; row++) {
                    const uword* pSrc = labelBitmap.getLine(row) + first;
                    const uword* pSrcEnd = pSrc + (right - first);
                    uword* pDest = _m_backBuffer.getLine(destPos.y - 1) + row;
                    while (pSrc < pSrcEnd) {
                        *pDest = *pSrc++;
                        pDest = (uword*)((ubyte*)pDest - _m_backBuffer.getPitch());
                    }
                }
            }
        }
    }
    if (_m_highlight < _m_range) {
        unsigned int height = _computeHighlightHeight(&dc);
        int pos = _computeHighlightPos(height);
        if (clipRect.bottom > pos && pos + height > (unsigned int)clipRect.top) {
            {
                CBrush brush(GetSysColor(COLOR_WINDOWTEXT));
                TGDIObjectSelector<CBrush> brushSelector(&dc, &brush);
                dc.PatBlt(0, pos, _m_width, height, PATCOPY);
            }
            TMemoryDC labelDC(&dc);
            CSize textSize;
            {
                TGDIObjectSelector<CFont> fontSelector(&labelDC, &_m_font);
                textSize = labelDC.GetTextExtent(_m_highlightText);
            }
            T16bppDIBSection labelBitmap(textSize.cx, textSize.cy);
            {
                TGDIObjectSelector<CBitmap> labelBitmapSelector(&labelDC, &labelBitmap);
                TGDIObjectSelector<CFont> fontSelector(&labelDC, &_m_font);
                TTextColorSelector textColorSelector(&labelDC, GetSysColor(COLOR_WINDOW));
                TBkColorSelector bkColorSelector(&labelDC, GetSysColor(COLOR_WINDOWTEXT));
                labelDC.TextOut(0, 0, _m_highlightText);
            }
            int skip = 0;
            int end = textSize.cx;
            CPoint destPos((_m_width - textSize.cy) / 2,
                           pos + height - (height - textSize.cx) / 2);
            if (destPos.y > clipRect.bottom) {
                skip = destPos.y - clipRect.bottom;
                destPos.y = clipRect.bottom;
            }
            if (destPos.y - textSize.cx + skip < clipRect.top)
                end = destPos.y - clipRect.top + skip;
            if (skip < end) {
                for (int row = 0; row < textSize.cy; row++) {
                    const uword* pSrc = labelBitmap.getLine(row) + skip;
                    const uword* pSrcEnd = pSrc + (end - skip);
                    uword* pDest = _m_backBuffer.getLine(destPos.y - 1) + destPos.x + row;
                    while (pSrc < pSrcEnd) {
                        *pDest = *pSrc++;
                        pDest = (uword*)((ubyte*)pDest - _m_backBuffer.getPitch());
                    }
                }
            }
        }
    }
    paintDC.BitBlt(clipRect.left, clipRect.top, clipRect.Width(), clipRect.Height(), &dc, clipRect.left,
                   clipRect.top, SRCCOPY);
}

void TTileVRuler::OnSize(UINT nType, int cx, int cy)
{
    Default();
    if (cx != 0 && cy != 0)
        _m_backBuffer.create(cx, cy);
}
