// The map's vertical tile ruler: the numbered tile rows left of the map
// edit window with the cursor's row highlighted. Like the horizontal ruler,
// but its numbers read upwards: each is drawn into a bitmap of its own and
// copied into the back buffer turned a quarter left, so the back buffer is
// a 16-bit DIB section. It holds its width, the first visible tile, the
// tile count, the highlighted tile (the tile count for none) and its text,
// the zoom, the back buffer and the font.
//
// Evidence: TileVRuler.cpp; Loki h3maped object 59. The constructor gives
// the layout (0x78 bytes, the map frame's new). Loki's asserts name
// _m_width, _m_startTileY, _m_range and _m_highlight; its int width and
// start tile are unsigned here as in the horizontal one.
#ifndef HOMM3_EDITOR_TILEVRULER_H
#define HOMM3_EDITOR_TILEVRULER_H

#include "Editor/DIBSection.h"
#include "Editor/Tile.h"

class TTileVRuler : public CWnd {
public:
    TTileVRuler(CWnd* pParent, unsigned int range, TZoom zoom);
    ~TTileVRuler();

    void move(const CPoint& pos, unsigned int height);
    void setStartTile(int startTile);
    void setZoom(TZoom zoom);
    void setRange(unsigned int range);
    void setHighlight(unsigned int tile);
    unsigned int getWidth() const { return _m_width; }

protected:
    afx_msg void OnWindowPosChanging(WINDOWPOS* lpwndpos);
    afx_msg void OnPaint();
    afx_msg void OnSize(UINT nType, int cx, int cy);
    DECLARE_MESSAGE_MAP()

private:
    unsigned int _computeHighlightHeight(CDC* pDC);
    int _computeHighlightPos(unsigned int height) const;

    unsigned int _m_width;
    unsigned int _m_startTileY;
    unsigned int _m_range;
    unsigned int _m_highlight;
    CString _m_highlightText;
    TZoom _m_zoom;
    T16bppDIBSection _m_backBuffer;
    CFont _m_font;
};

#endif  /* HOMM3_EDITOR_TILEVRULER_H */
