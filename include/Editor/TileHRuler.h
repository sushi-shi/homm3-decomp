// The map's horizontal tile ruler: the numbered tile columns above the map
// edit window with the pointer's column highlighted. It holds the first
// visible tile, the tile count, the highlighted tile (the tile count for
// none) and the zoom.
#ifndef HOMM3_EDITOR_TILEHRULER_H
#define HOMM3_EDITOR_TILEHRULER_H

#include "fixed_ints.h"
#include "Dialogs/Canvas.h"
#include "Editor/Tile.h"

class TTileHRuler : public dialogs::Canvas {
public:
    TTileHRuler(u32 range, TZoom zoom);

    void setStartTile(i32 startTile) { _m_startTileX = startTile; }
    void setZoom(TZoom zoom) { _m_zoom = zoom; }
    void setRange(u32 range);
    void setHighlight(u32 tile);
    // The height of a line of text.
    static i32 getHeight() { return dialogs::kCellHeight; }

    void onPaint(dialogs::Drawing& drawing) override;

private:
    i32 _m_startTileX;
    i32 _m_range;
    i32 _m_highlight;
    TZoom _m_zoom;
};

#endif
