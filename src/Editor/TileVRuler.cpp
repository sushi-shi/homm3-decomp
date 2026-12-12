// TileVRuler.cpp - the vertical tile ruler (h3maped 0x4bf365..0x4c016c,
// after TilePoint.cpp's neighbour bodies; Loki h3maped object 59).
// /OPT:ICF folded setZoom and setRange onto the horizontal ruler's
// identical bodies, and that ruler's setStartTile onto this one's.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>
#include <algorithm>

#include "va.h"
#include "Editor/DCAttributeSelector.h"
#include "Editor/GDIObjectSelector.h"
#include "Editor/MemoryDC.h"
#include "Editor/TileVRuler.h"

// The font is measured in the stock-font test's success branch: retail's
// selector shares the creation rectangle's slot (0x70 frame). Unlike the
// horizontal ruler, retail stores the direct sum here; the horizontal
// ruler's named, leading-first textHeight form scores 99.65%.
VA(0x004bf61b, 0x17d)
TTileVRuler::TTileVRuler(CWnd* pParent, unsigned int range, TZoom zoom)
    : _m_startTileY(0),
      _m_range(range),
      _m_highlight(range),
      _m_zoom(zoom)
{
    DATA_COMPGEN_GUARD(0x005a506c, vRulerClassNameGuard, className)
    VA_COMPGEN(0x004bf798, 0xa, STATIC_DTOR, className)
    DATA(0x005a5068) static CString className;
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

VA_COMPGEN(0x004bf7a2, 0x1c, SCALAR_DELETING_DTOR, TTileVRuler)
VA(0x004bf7be, 0x61)
TTileVRuler::~TTileVRuler()
{
}

VA(0x004bf81f, 0x1a)
void TTileVRuler::move(const CPoint& pos, unsigned int height)
{
    MoveWindow(pos.x, pos.y, _m_width, height);
}

VA(0x004bf839, 0x29)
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

VA(0x004bf862, 0x138)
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

VA(0x004bf99a, 0x5c)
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

// The highlight's top edge: centred on its tile (Loki TileVRuler.cpp 124).
int TTileVRuler::_computeHighlightPos(unsigned int height) const
{
    assert(_m_highlight < _m_range);
    unsigned int tileHeight = akZoomTraits[_m_zoom].m_tileSize;
    assert(height >= tileHeight);
    int tilePos = (_m_highlight - _m_startTileY) * tileHeight;
    return tilePos - (height - tileHeight) / 2;
}

VA(0x004bf9f6, 0x6)
BEGIN_MESSAGE_MAP(TTileVRuler, CWnd)
    ON_WM_WINDOWPOSCHANGING()
    ON_WM_PAINT()
    ON_WM_SIZE()
END_MESSAGE_MAP()

VA(0x004bf9fc, 0x16)
void TTileVRuler::OnWindowPosChanging(WINDOWPOS* lpwndpos)
{
    Default();
    lpwndpos->cx = _m_width;
}

// Each number is drawn left to right into a bitmap of its own; its pixels
// go into the back buffer column by column from the bottom up.
// Retail clamps the rotated copy's destination as well as its source start.
// As in the horizontal ruler's Loki geometry, the label's text position and
// both rotated copies' destinations are CPoint values (the label bitmap spans
// the ruler, so its destination column is 0): this reproduces retail's frame
// (textPos.y stays in a register, textPos.x keeps its own slot) and both copy
// loops' register choice (98.30 -> 99.98%). Addressing both bitmaps' rows
// through getLine restores retail's pixel-pointer order. Retail guards only
// the column range before the row loop, sets the source start beside the left
// clamp and opens the highlight's column range before its destination.
// Residual: the label row's source pointer adds the hoisted start before the
// pixel base (retail adds the base first). Adding the label destination's
// zero column (99.60%), declaring the destination pointer before or between
// the source pointers, the source end from getLine + right, folding the start
// into the clamped left, declaring the start after the right clamp or the
// destination, and scalar text/destination coordinates score lower; a
// ternary left clamp, `first +=`, index-address forms and non-const source
// pointers are flat. Earlier, a for-loop pixel advance, a separate inline copy
// helper (VC6 keeps it out of line even when forced), SIZE instead of CSize,
// advancing the destination column, a source-point cursor, byte-offset pixel
// addressing and complete source-rectangle models scored lower.
// The residual is the first copy loop's end, `lea edx, [eax + ecx]` where
// retail has [ecx + eax], an operand-rank tie (HOMM3_VC6_RANK_TRACE; see
// docs/vc6/behavior-catalog.md D29): the hoisted span 2 * (right - first)
// is value symbol 0x400, whose hash ((key & 0x3ff) << 6) is 0, against the
// source pointer's field hash 0x1f00. One to 125 fewer value-numbered
// expressions ahead of it give retail's order and keep the highlight loop's
// [pSrc + span] (its span is 0x47d); more ahead of it (diagnostic
// statements, +5) keep ours. `CPoint destPos;` with only y assigned drops
// the dead zero store, moves the span to 0x3fe and fixes this lea, but
// reallocates both copy loops (98.05). The equivalent spellings tried
// (max/min macros against written clamps, cast forms, reassociated row
// terms, copy-initialized sizes) leave the count unchanged.
// Where the span's key comes from (HOMM3_VC6_SYM_TRACE, 2026-12-12): C2
// hands out keys from one counter, 32 at a time to each record arena. The
// last symbol arena before the value pass (0x2c0..0x2df) is exactly full, so
// the eighteen symbols that pass makes at its start open a new arena
// (0x380) and the values start at 0x3a0, the span 96 keys on. With room
// for those eighteen in the old arena, nothing opens ahead of the span and
// it sits at 0x3e0, which is retail's order. So retail's function has
// eighteen or more fewer symbol records before that pass (locals,
// temporaries, the peak of its inline expansions), one arena fewer of
// another kind, or a value fewer ahead of the span. The row bounds are
// Loki's signed ints with its two asserts (TileVRuler.cpp 298 and 304:
// `fromY >= 0`, `toY >= fromY`), which drop the loop casts; that and a
// for-init `int y` are byte-flat. The source rectangle as one CRect built
// from the four clamps evaluates them right to left (90.60): retail's
// order is top, left, bottom, right.
VA(0x004bfa12, 0x730)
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
    int fromY = _m_startTileY + clipRect.top / tileHeight;
    assert(fromY >= 0);
    if (fromY < _m_range) {
        int toY = _m_startTileY + (clipRect.bottom + tileHeight - 1) / tileHeight;
        if (toY > _m_range)
            toY = _m_range;
        assert(toY >= fromY);
        CPen pen(PS_SOLID, 1, GetSysColor(COLOR_WINDOWTEXT));
        TGDIObjectSelector<CPen> penSelector(&dc, &pen);
        int y;
        for (y = fromY; y < toY; y++) {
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
        for (y = fromY; y < toY; y++) {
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

VA(0x004c0142, 0x2a)
void TTileVRuler::OnSize(UINT nType, int cx, int cy)
{
    Default();
    if (cx != 0 && cy != 0)
        _m_backBuffer.create(cx, cy);
}
