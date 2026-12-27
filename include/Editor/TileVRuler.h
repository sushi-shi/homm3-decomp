// The map's vertical tile ruler: the numbered tile rows left of the map
// edit window with the pointer's row highlighted. The numbers read upwards.
// It holds what the horizontal one does (Editor/TileHRuler.h).
#ifndef HOMM3_EDITOR_TILEVRULER_H
#define HOMM3_EDITOR_TILEVRULER_H

#include "fixed_ints.h"
#include "Dialogs/Canvas.h"
#include "Editor/Tile.h"

class TTileVRuler : public dialogs::Canvas {
public:
    TTileVRuler(u32 range, TZoom zoom);

    void setStartTile(i32 startTile) { _m_startTileY = startTile; }
    void setZoom(TZoom zoom) { _m_zoom = zoom; }
    void setRange(u32 range);
    void setHighlight(u32 tile);
    // The height of a line of text.
    static i32 getWidth() { return dialogs::kCellHeight; }

    void onPaint(dialogs::Drawing& drawing) override;

private:
    i32 _m_startTileY;
    i32 _m_range;
    i32 _m_highlight;
    TZoom _m_zoom;
};

#endif
