// The map's horizontal tile ruler: the numbered tile columns above the map
// edit window with the cursor's column highlighted. It is a child window
// that paints through a back buffer bitmap in the system colours with the
// default GUI font. It holds its height, the first visible tile, the tile
// count, the highlighted tile (the tile count for none) and its text, the
// zoom, the back buffer and the font.
#ifndef HOMM3_EDITOR_TILEHRULER_H
#define HOMM3_EDITOR_TILEHRULER_H

#include "fixed_ints.h"
#include "Editor/Tile.h"

class TTileHRuler : public CWnd {
public:
    TTileHRuler(CWnd* pParent, u32 range, TZoom zoom);
    ~TTileHRuler();

    void move(const CPoint& pos, u32 width);
    void setStartTile(i32 startTile);
    void setZoom(TZoom zoom);
    void setRange(u32 range);
    void setHighlight(u32 tile);
    u32 getHeight() const { return _m_height; }

protected:
    afx_msg void OnWindowPosChanging(WINDOWPOS* lpwndpos);
    afx_msg void OnPaint();
    afx_msg void OnSize(UINT nType, int cx, int cy);
    DECLARE_MESSAGE_MAP()

private:
    u32 _computeHighlightWidth(CDC* pDC);
    i32 _computeHighlightPos(u32 width) const;

    u32 _m_height;
    u32 _m_startTileX;
    u32 _m_range;
    u32 _m_highlight;
    CString _m_highlightText;
    TZoom _m_zoom;
    CBitmap _m_backBuffer;
    CFont _m_font;
};

#endif
