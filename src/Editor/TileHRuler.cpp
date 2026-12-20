// The horizontal tile ruler: the numbers of the visible tile columns
// above the map, with the cursor's column highlighted.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>

#include "va.h"
#include "Editor/DCAttributeSelector.h"
#include "Editor/GDIObjectSelector.h"
#include "Editor/MemoryDC.h"
#include "Editor/TileHRuler.h"

// Register the ruler's window class once, create the child window and
// make it as high as the default GUI font (or the system font) with its
// external leading.
TTileHRuler::TTileHRuler(CWnd* pParent, unsigned int range, TZoom zoom)
    : _m_startTileX(0),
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
        int textHeight = tm.tmExternalLeading + tm.tmHeight;
        _m_height = textHeight;
    } else
        throw TRuntimeError();
}

TTileHRuler::~TTileHRuler()
{
}

void TTileHRuler::move(const CPoint& pos, unsigned int width)
{
    MoveWindow(pos.x, pos.y, width, _m_height);
}

void TTileHRuler::setStartTile(int startTile)
{
    if (startTile != _m_startTileX) {
        _m_startTileX = startTile;
        Invalidate(FALSE);
        UpdateWindow();
    }
}

void TTileHRuler::setZoom(TZoom zoom)
{
    if (zoom != _m_zoom) {
        _m_zoom = zoom;
        Invalidate(FALSE);
        UpdateWindow();
    }
}

void TTileHRuler::setRange(unsigned int range)
{
    _m_range = range;
    _m_highlight = range;
    setStartTile(0);
}

// Move the highlight to a tile (the range for none): repaint the old
// highlight's box and the new one's.
void TTileHRuler::setHighlight(unsigned int tile)
{
    tile = min(tile, _m_range);
    if (tile == _m_highlight)
        return;
    CClientDC dc(this);
    TGDIObjectSelector<CFont> fontSelector(&dc, &_m_font);
    if (_m_highlight < _m_range) {
        unsigned int width = _computeHighlightWidth(&dc);
        int pos = _computeHighlightPos(width);
        CRect rect(pos, 0, pos + width, _m_height);
        InvalidateRect(&rect, FALSE);
    }
    _m_highlight = tile;
    _m_highlightText.Format("%d", tile);
    if (_m_highlight < _m_range) {
        unsigned int width = _computeHighlightWidth(&dc);
        int pos = _computeHighlightPos(width);
        CRect rect(pos, 0, pos + width, _m_height);
        InvalidateRect(&rect, FALSE);
    }
    UpdateWindow();
}

// The highlight is the tile's width, or wider when its number and two
// pixels on each side need more.
unsigned int TTileHRuler::_computeHighlightWidth(CDC* pDC)
{
    assert(_m_highlight < _m_range);
    assert(_m_highlight >= _m_startTileX);
    TGDIObjectSelector<CFont> fontSelector(pDC, &_m_font);
    unsigned int textWidth = pDC->GetTextExtent(_m_highlightText).cx + 4;
    unsigned int tileWidth = akZoomTraits[_m_zoom].m_tileSize;
    return max(textWidth, tileWidth);
}

// The highlight's left edge: the box is centred on its tile, so a box
// wider than the tile overhangs both neighbours by half the excess.
//
//            tilePos
//            |<- tile ->|
//      +--------------------+
//      |        1013        |   width
//      +--------------------+
//      ^ tilePos - (width - tile) / 2
int TTileHRuler::_computeHighlightPos(unsigned int width) const
{
    assert(_m_highlight < _m_range);
    unsigned int tileWidth = akZoomTraits[_m_zoom].m_tileSize;
    assert(width >= tileWidth);
    int tilePos = (_m_highlight - _m_startTileX) * tileWidth;
    return tilePos - (width - tileWidth) / 2;
}

BEGIN_MESSAGE_MAP(TTileHRuler, CWnd)
    ON_WM_WINDOWPOSCHANGING()
    ON_WM_PAINT()
    ON_WM_SIZE()
END_MESSAGE_MAP()

// The ruler keeps its height whatever its parent asks.
void TTileHRuler::OnWindowPosChanging(WINDOWPOS* lpwndpos)
{
    Default();
    lpwndpos->cy = _m_height;
}

// Draw the visible columns into the back buffer and copy the clip box to
// the screen. Each column gets a line on its last pixel and its tile number
// centred and clipped to the rest of the column; the highlighted tile is
// then drawn over them as a box in inverted colours.
//
//      x = 0       tile        2 * tile
//      |           |           |
//          12     |    13     |    14     |
//                 ^ (column + 1) * tile - 1
//      columns from _m_startTileX, up to the range
void TTileHRuler::OnPaint()
{
    CPaintDC paintDC(this);
    int tileWidth = akZoomTraits[_m_zoom].m_tileSize;
    TMemoryDC dc(&paintDC);
    TGDIObjectSelector<CBitmap> bitmapSelector(&dc, &_m_backBuffer);
    CRect clipRect;
    paintDC.GetClipBox(&clipRect);
    dc.SelectClipRgn(NULL);
    dc.IntersectClipRect(&clipRect);
    CBrush backgroundBrush(GetSysColor(COLOR_WINDOW));
    TGDIObjectSelector<CBrush> backgroundBrushSelector(&dc, &backgroundBrush);
    dc.PatBlt(clipRect.left, clipRect.top, clipRect.Width(), clipRect.Height(), PATCOPY);
    unsigned int fromX = _m_startTileX + clipRect.left / tileWidth;
    if (fromX < _m_range) {
        unsigned int toX = _m_startTileX + (clipRect.right + tileWidth - 1) / tileWidth;
        if (toX > _m_range)
            toX = _m_range;
        CPen pen(PS_SOLID, 1, GetSysColor(COLOR_WINDOWTEXT));
        TGDIObjectSelector<CPen> penSelector(&dc, &pen);
        int x;
        for (x = fromX; x < static_cast<int>(toX); x++) {
            int lineX = (x - _m_startTileX + 1) * tileWidth - 1;
            dc.MoveTo(lineX, 0);
            dc.LineTo(lineX, _m_height + 1);
        }
        TGDIObjectSelector<CFont> fontSelector(&dc, &_m_font);
        TTextColorSelector textColorSelector(&dc, GetSysColor(COLOR_WINDOWTEXT));
        TBkColorSelector bkColorSelector(&dc, GetSysColor(COLOR_WINDOW));
        dc.SelectClipRgn(NULL);
        for (x = fromX; x < static_cast<int>(toX); x++) {
            CPoint pos((x - _m_startTileX) * tileWidth, 0);
            CRect tileRect(pos, CSize(tileWidth - 1, _m_height));
            dc.IntersectClipRect(&tileRect);
            CString text;
            text.Format("%d", x);
            CSize textSize = dc.GetTextExtent(text);
            CPoint textPos = pos + CPoint((tileWidth - textSize.cx) / 2,
                                        (_m_height - textSize.cy) / 2);
            dc.TextOut(textPos.x, textPos.y, text);
            dc.SelectClipRgn(NULL);
        }
        dc.IntersectClipRect(&clipRect);
    }
    if (_m_highlight < _m_range) {
        unsigned int width = _computeHighlightWidth(&dc);
        int pos = _computeHighlightPos(width);
        if (clipRect.right > pos && pos + width > static_cast<unsigned int>(clipRect.left)) {
            CBrush brush(GetSysColor(COLOR_WINDOWTEXT));
            TGDIObjectSelector<CBrush> brushSelector(&dc, &brush);
            dc.PatBlt(pos, 0, width, _m_height, PATCOPY);
            TGDIObjectSelector<CFont> fontSelector(&dc, &_m_font);
            TTextColorSelector textColorSelector(&dc, GetSysColor(COLOR_WINDOW));
            TBkColorSelector bkColorSelector(&dc, GetSysColor(COLOR_WINDOWTEXT));
            CSize textSize = dc.GetTextExtent(_m_highlightText);
            dc.TextOut(pos + (width - textSize.cx) / 2, (_m_height - textSize.cy) / 2, _m_highlightText);
        }
    }
    paintDC.BitBlt(clipRect.left, clipRect.top, clipRect.Width(), clipRect.Height(), &dc, clipRect.left,
                   clipRect.top, SRCCOPY);
}

// Make a new back buffer of the window's size.
void TTileHRuler::OnSize(UINT nType, int cx, int cy)
{
    Default();
    if (cx != 0 && cy != 0) {
        HGDIOBJ hOldBackBuffer = _m_backBuffer.Detach();
        if (hOldBackBuffer != NULL)
            ::DeleteObject(hOldBackBuffer);
        CClientDC dc(this);
        _m_backBuffer.CreateCompatibleBitmap(&dc, cx, cy);
    }
}
