// The map's vertical tile ruler: the numbered tile rows left of the map
// edit window with the cursor's row highlighted. Like the horizontal ruler,
// but its numbers read upwards: each is drawn into a bitmap of its own and
// copied into the back buffer turned a quarter left, so the back buffer is
// a 16-bit DIB section. It holds its width, the first visible tile, the
// tile count, the highlighted tile (the tile count for none) and its text,
// the zoom, the back buffer and the font.
#ifndef HOMM3_EDITOR_TILEVRULER_H
#define HOMM3_EDITOR_TILEVRULER_H

#include "fixed_ints.h"
#include "Editor/DIBSection.h"
#include "Editor/Tile.h"

class TTileVRuler : public CWnd {
public:
    TTileVRuler(CWnd* pParent, u32 range, TZoom zoom);
    ~TTileVRuler();

    void move(const CPoint& pos, u32 height);
    void setStartTile(i32 startTile);
    void setZoom(TZoom zoom);
    void setRange(u32 range);
    void setHighlight(u32 tile);
    u32 getWidth() const { return _m_width; }

protected:
    afx_msg void OnWindowPosChanging(WINDOWPOS* lpwndpos);
    afx_msg void OnPaint();
    afx_msg void OnSize(UINT nType, int cx, int cy);
    DECLARE_MESSAGE_MAP()

private:
    u32 _computeHighlightHeight(CDC* pDC);
    i32 _computeHighlightPos(u32 height) const;

    u32 _m_width;
    u32 _m_startTileY;
    u32 _m_range;
    u32 _m_highlight;
    CString _m_highlightText;
    TZoom _m_zoom;
    T16bppDIBSection _m_backBuffer;
    CFont _m_font;
};

#endif
