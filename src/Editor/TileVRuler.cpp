// The vertical tile ruler: the numbers of the visible tile rows left of the
// map, with the pointer's row highlighted.
#include "Editor/TileVRuler.h"

#include <algorithm>

#include "Dialogs/Desktop.h"
#include "Editor/WindowsMetrics.h"

TTileVRuler::TTileVRuler(u32 range, TZoom zoom)
    : _m_startTileY(0),
      _m_range(range),
      _m_highlight(range),
      _m_zoom(zoom)
{
}

void TTileVRuler::setRange(u32 range)
{
    _m_range = range;
    _m_highlight = range;
    _m_startTileY = 0;
}

// Move the highlight to a tile (the range for none).
void TTileVRuler::setHighlight(u32 tile)
{
    _m_highlight = std::min(static_cast<i32>(tile), _m_range);
}

// Each visible row gets a line on its last pixel row and its number, turned a
// quarter left, so that it reads upwards from the row's bottom:
//
//     +-------+  tile top
//     |   3   |
//     |   2   |
//     |   1   |
//     +-------+  the row's line
//
// The highlighted row's box is as high as the tile, or higher when its number
// and two pixels on each end need more, and centred on it.
void TTileVRuler::onPaint(dialogs::Drawing& drawing)
{
    const i32 tileHeight = akZoomTraits[_m_zoom].m_tileSize;
    const i32 width = client().width;
    const i32 height = client().height;
    drawing.fill({ 0, 0, width, height }, kWindowColor);
    for (i32 y = _m_startTileY; y < _m_range && (y - _m_startTileY) * tileHeight < height; ++y) {
        const i32 top = (y - _m_startTileY) * tileHeight;
        drawing.fill({ 0, top + tileHeight - 1, width, 1 }, kWindowTextColor);
        drawing.text({ 0, top, width, tileHeight - 1 }, utf8::Text::number(y), kWindowTextColor, dialogs::Drawing::Turn::Up);
    }
    if (_m_highlight < _m_range) {
        const utf8::Text text = utf8::Text::number(_m_highlight);
        const i32 boxHeight = std::max(dialogs::Desktop::current().painter().textWidth(text) + 4, tileHeight);
        const dialogs::Rect box{ 0, (_m_highlight - _m_startTileY) * tileHeight - (boxHeight - tileHeight) / 2, width,
                                 boxHeight };
        drawing.fill(box, kWindowTextColor);
        drawing.text(box, text, kWindowColor, dialogs::Drawing::Turn::Up);
    }
}
