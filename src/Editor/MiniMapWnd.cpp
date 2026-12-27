// The mini map. Every cell takes the colour of its terrain, or the mini
// map colour of the last impassable object listed there (ownable objects
// win), and the obstacle area is tinted over it; the view rectangle is a
// dotted frame of inverted pixels. Dragging inside the window moves the view
// through the controller.
//
// The whole layer is scaled to the fixed 144 by 144 client: tile x covers
// the pixels from x * 144 / width up to (x + 1) * 144 / width, and the same
// for y. A small map gives each tile a block of pixels; on a map wider
// than 144 some tiles get no pixel at all.
//
//     36 tiles:    tile   0     1     2      3   ...
//                  pixel  0-3   4-7   8-11   12-15     four pixels each
//     252 tiles:   tile   0  1  2  3  4  5  6  7  ...
//                  pixel  -  0  -  1  -  2  3  -       three in seven: none
#include "Editor/MiniMapWnd.h"
#include "terrain.h"

#include <assert.h>

#include "Editor/Clamp.h"
#include "Editor/GameMapMask.h"
#include "Editor/GUIGameObject.h"

TMiniMapWnd::TMiniMapWnd(TMapViewingWnd::TController* pController, const TGameMap* pMap,
                         const TGameMapMask* pObstacleMask, bool bSecondLayer)
    : Canvas(dialogs::kFrame),
      _m_pController(pController),
      _m_pMap(pMap),
      _m_pObstacleMask(pObstacleMask),
      _m_bSecondLayer(bSecondLayer),
      _m_viewPos(0, 0),
      _m_viewSize(0, 0),
      _m_backBuffer(s_kClientSize, s_kClientSize),
      _m_bChanged(true),
      _m_version(0)
{
    assert(!_m_bSecondLayer || _m_pMap->isTwoLayer());
    setRect({ 0, 0, s_kClientSize + 2, s_kClientSize + 2 });
}

void TMiniMapWnd::clearMap()
{
    _m_pMap = NULL;
    _m_pObstacleMask = NULL;
}

// Show another map or layer; the view rectangle is empty until the view
// sizes it again.
void TMiniMapWnd::setMapLayer(const TGameMap* pMap, const TGameMapMask* pObstacleMask, bool bSecondLayer)
{
    assert(!bSecondLayer || pMap->isTwoLayer());
    _m_pMap = pMap;
    _m_pObstacleMask = pObstacleMask;
    _m_bSecondLayer = bSecondLayer;
    _m_viewPos = TCell(0, 0);
    _m_viewSize = TCellSize(0, 0);
    update();
}

void TMiniMapWnd::moveViewRect(const TCell& pos)
{
    _m_viewPos = pos;
    update();
}

void TMiniMapWnd::sizeViewRect(const TCellSize& size)
{
    _m_viewSize = size;
    update();
}

// Centre the view on the tile under a point, kept inside the map,
// and ask the controller to move it there.
void TMiniMapWnd::_processDrag(dialogs::Point point)
{
    const i32 width = _m_pMap->getWidth();
    const i32 height = _m_pMap->getHeight();
    const TCell pos(::clamp(0, point.x * width / s_kClientSize - _m_viewSize.x() / 2, width - _m_viewSize.x()),
                    ::clamp(0, point.y * height / s_kClientSize - _m_viewSize.y() / 2, height - _m_viewSize.y()));
    if (pos != _m_viewPos)
        _m_pController->onMoveMapViewRect(this, pos);
}

u16 TMiniMapWnd::_computeColor(const TGameMap::TLayer& layer, i32 x, i32 y) const
{
    const TTerrainType terrainType = layer.getCell(x, y).getTerrainType();
    const TGUIGameObject* pTopObj = NULL;
    bool bTopOwnable = false;
    const u32 numObjects = layer.getNumObjectIDsAtCell(x, y);
    for (u32 i = 0; i < numObjects; ++i) {
        const TMapLayerObjectID objID = layer.getObjectIDAtCell(x, y, i);
        const TTilePoint objLoc = layer.getObjectLoc(objID);
        const TGUIGameObject& obj = dynamic_cast<const TGUIGameObject&>(layer.getObject(objID));
        if (!obj.getBCellPassable(objLoc.x() - x, objLoc.y() - y)) {
            const bool bOwnable = obj.isOwnable();
            if (!bTopOwnable || bOwnable) {
                pTopObj = &obj;
                bTopOwnable = bOwnable;
            }
        }
    }
    return pTopObj != NULL ? pTopObj->miniMapColor(terrainType) : akTerrainColors[terrainType].m_color;
}

// Draw the tiles and the view frame over them. An obstacle tile of the
// obstacle area is mixed half and half with blue, a clear one a quarter
// blue.
const T16bppBitmap& TMiniMapWnd::getPicture()
{
    if (!_m_bChanged)
        return _m_backBuffer;
    _m_bChanged = false;
    ++_m_version;
    const u16 kBluePixel = 0x001f;
    const i32 width = _m_pMap->getWidth();
    const i32 height = _m_pMap->getHeight();
    const TGameMap::TLayer& layer = _m_pMap->getLayer(_m_bSecondLayer);
    const bool bObstacles = _m_pObstacleMask->hasTiles(_m_bSecondLayer);
    for (i32 y = 0; y < height; ++y)
        for (i32 x = 0; x < width; ++x) {
            const i32 left = x * s_kClientSize / width;
            const i32 top = y * s_kClientSize / height;
            const i32 cellWidth = (x + 1) * s_kClientSize / width - left;
            const i32 cellHeight = (y + 1) * s_kClientSize / height - top;
            _m_backBuffer.fillRect(left, top, cellWidth, cellHeight, _computeColor(layer, x, y));
            const i32 state = bObstacles ? _m_pObstacleMask->getTileState(x, y, _m_bSecondLayer)
                                         : i32{ TGameMapMask::eTileNone };
            if (state == TGameMapMask::eTileObstacle)
                _m_backBuffer.blendRect(left, top, cellWidth, cellHeight, kBluePixel);
            else if (state == TGameMapMask::eTileClear)
                _m_backBuffer.tintRect(left, top, cellWidth, cellHeight, kBluePixel);
        }
    _drawViewRect();
    return _m_backBuffer;
}

// The view frame runs along the first and last pixels of its tiles, clockwise
// from the top left, and inverts three pixels of every six:
//
//     (view x * 144 / width, view y * 144 / height)
//     +-------------------------+
//     |                         |
//     +-------------------------+
//              ((view x + view width) * 144 / width - 1, ... - 1)
void TMiniMapWnd::_drawViewRect()
{
    const i32 width = _m_pMap->getWidth();
    const i32 height = _m_pMap->getHeight();
    const i32 left = _m_viewPos.x() * s_kClientSize / width;
    const i32 top = _m_viewPos.y() * s_kClientSize / height;
    const i32 right = (_m_viewPos.x() + _m_viewSize.x()) * s_kClientSize / width - 1;
    const i32 bottom = (_m_viewPos.y() + _m_viewSize.y()) * s_kClientSize / height - 1;
    if (right < left || bottom < top)
        return;
    i32 dot = 0;
    const auto invert = [&](i32 x, i32 y) {
        if (dot++ % 6 < 3)
            _m_backBuffer.getLine(y)[x] ^= 0x7fff;
    };
    for (i32 x = left; x < right; ++x)
        invert(x, top);
    for (i32 y = top; y < bottom; ++y)
        invert(right, y);
    for (i32 x = right; x > left; --x)
        invert(x, bottom);
    for (i32 y = bottom; y > top; --y)
        invert(left, y);
}

void TMiniMapWnd::onPaint(dialogs::Drawing& drawing)
{
    if (_m_pMap == NULL)
        return;
    const T16bppBitmap& picture = getPicture();
    drawing.picture({ 0, 0 }, picture.getLine(0), s_kClientSize, s_kClientSize, picture.getPitch() / sizeof(u16),
                    _m_version);
}

// A press starts a drag that moves the view with the pointer until the
// button is released.
void TMiniMapWnd::onButtonDown(dialogs::MouseButton button, u32)
{
    if (button == dialogs::MouseButton::Left) {
        capture();
        _processDrag(pointer());
    }
}

void TMiniMapWnd::onButtonUp(dialogs::MouseButton button)
{
    if (button == dialogs::MouseButton::Left)
        releaseCapture();
}

void TMiniMapWnd::onPointerMoved(dialogs::Point point)
{
    if (hasCapture())
        _processDrag(point);
}
