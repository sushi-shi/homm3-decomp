// The horizontal tile ruler: the numbers of the visible tile columns
// above the map, with the pointer's column highlighted.
#include "Editor/TileHRuler.h"

#include <algorithm>

#include "Dialogs/Desktop.h"
#include "Editor/WindowsMetrics.h"

TTileHRuler::TTileHRuler(u32 range, TZoom zoom)
    : _m_startTileX(0),
      _m_range(range),
      _m_highlight(range),
      _m_zoom(zoom)
{
}

void TTileHRuler::setRange(u32 range)
{
    _m_range = range;
    _m_highlight = range;
    _m_startTileX = 0;
}

// Move the highlight to a tile (the range for none).
void TTileHRuler::setHighlight(u32 tile)
{
    _m_highlight = std::min(static_cast<i32>(tile), _m_range);
}

// Each visible column gets a line on its last pixel and its tile number
// centred in the rest of the column and cut off there.
//
//      x = 0       tile        2 * tile
//      |           |           |
//          12     |    13     |    14     |
//                 ^ (column + 1) * tile - 1
//      columns from _m_startTileX, up to the range
//
// The highlighted tile is then drawn over them as a box in inverted colours.
// It is as wide as the tile, or wider when its number and two pixels on each
// side need more, and centred on it:
//
//            |<- tile ->|
//      +--------------------+
//      |        1013        |
//      +--------------------+
void TTileHRuler::onPaint(dialogs::Drawing& drawing)
{
    const i32 tileWidth = akZoomTraits[_m_zoom].m_tileSize;
    const i32 width = client().width;
    const i32 height = client().height;
    drawing.fill({ 0, 0, width, height }, kWindowColor);
    for (i32 x = _m_startTileX; x < _m_range && (x - _m_startTileX) * tileWidth < width; ++x) {
        const i32 left = (x - _m_startTileX) * tileWidth;
        drawing.fill({ left + tileWidth - 1, 0, 1, height }, kWindowTextColor);
        drawing.text({ left, 0, tileWidth - 1, height }, utf8::Text::number(x), kWindowTextColor);
    }
    if (_m_highlight < _m_range) {
        const utf8::Text text = utf8::Text::number(_m_highlight);
        const i32 boxWidth = std::max(dialogs::Desktop::current().painter().textWidth(text) + 4, tileWidth);
        const dialogs::Rect box{ (_m_highlight - _m_startTileX) * tileWidth - (boxWidth - tileWidth) / 2, 0, boxWidth,
                                 height };
        drawing.fill(box, kWindowTextColor);
        drawing.text(box, text, kWindowColor);
    }
}
