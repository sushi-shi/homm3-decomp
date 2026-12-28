// The map frame: the map edit window with the horizontal ruler above it
// and the vertical ruler at its left. The frame forwards the map view's
// calls to the edit window and the edit window's events to its own
// controller, with itself as the window, and keeps the rulers in step.
//
//     +-----+--------------------------------+
//     |     |  0   1   2   3   4  ...        |  horizontal ruler
//     +-----+--------------------------------+
//     |  0  |                                |
//     |  1  |                                |
//     |  2  |        map edit window         |
//     |  .  |                                |
//     |  .  |                                |
//     +-----+--------------------------------+
//     vertical ruler
#include "Editor/MapFrameWnd.h"
#include "terrain.h"

#include <assert.h>

// Create the edit window and the two rulers, one tile number for each map
// column and row.
TMapFrameWnd::TMapFrameWnd(TMapEditingWnd::TController* pController, i32 fileVersion, const TGameMap* pMap,
                           const TGameMapMask* pObstacleMask, bool bSecondLayer, TZoom zoom, bool bShowGrid,
                           bool bShowPassability)
    : Dialog(dialogs::kEmptyPanel),
      _m_pController(pController),
      _m_editWnd(static_cast<TMapEditWnd&>(adopt(std::make_unique<TMapEditWnd>(
          static_cast<TMapEditingWnd::TController*>(this), fileVersion, pMap, pObstacleMask, bSecondLayer, zoom, bShowGrid, bShowPassability)))),
      _m_hRuler(static_cast<TTileHRuler&>(adopt(std::make_unique<TTileHRuler>(pMap->getWidth(), zoom)))),
      _m_vRuler(static_cast<TTileVRuler&>(adopt(std::make_unique<TTileVRuler>(pMap->getHeight(), zoom))))
{
    show();
}

// Show another map or layer: the rulers take its width and height.
void TMapFrameWnd::setMapLayer(const TGameMap* pMap, const TGameMapMask* pObstacleMask, bool bSecondLayer)
{
    assert(!bSecondLayer || pMap->isTwoLayer());
    _m_hRuler.setRange(pMap->getWidth());
    _m_vRuler.setRange(pMap->getHeight());
    _m_editWnd.setMapLayer(pMap, pObstacleMask, bSecondLayer);
}

// Scroll the edit window and both rulers to a tile.
void TMapFrameWnd::moveViewRect(const TCell& pos)
{
    _m_editWnd.moveViewRect(pos);
    _m_hRuler.setStartTile(pos.x());
    _m_vRuler.setStartTile(pos.y());
}

void TMapFrameWnd::setZoom(TZoom zoom)
{
    _m_editWnd.setZoom(zoom);
    _m_hRuler.setZoom(zoom);
    _m_vRuler.setZoom(zoom);
}

// Put the edit window right of the vertical ruler and below the
// horizontal one, then line each ruler up with the edit window's client
// area, inside its frame and scroll bars:
//
//     +--------+---------------------------------+
//     |        |     horizontal ruler            |
//     +--------+---------------------------------+
//     |        | +-----------------------------+ |
//     | vert.  | |  edit window's client area  | |  the edit window with
//     | ruler  | |                             | |  its frame and
//     |        | +-----------------------------+ |  scroll bars
//     +--------+---------------------------------+
//
// The horizontal ruler then starts at the client area's left and is as
// wide as it; the vertical ruler starts at its top and is as high.
void TMapFrameWnd::onSize()
{
    const i32 left = TTileVRuler::getWidth();
    const i32 top = TTileHRuler::getHeight();
    _m_editWnd.setRect({ left, top, rect().width - left, rect().height - top });
    const dialogs::Rect client = _m_editWnd.client();
    _m_hRuler.setRect({ left + client.x, 0, client.width, top });
    _m_vRuler.setRect({ 0, top + client.y, left, client.height });
    _m_editWnd.OnSize();
}

void TMapFrameWnd::onMoveMapViewRect(TMapViewingWnd*, const TCell& pos)
{
    _m_pController->onMoveMapViewRect(this, pos);
}

void TMapFrameWnd::onSizeMapViewRect(TMapViewingWnd*, const TCellSize& size)
{
    _m_pController->onSizeMapViewRect(this, size);
}

// Pass the pointer's tile on and highlight its column and row in the
// rulers.
void TMapFrameWnd::onEditCursorTilePosChanged(TMapEditingWnd*, const TCell& pos)
{
    _m_pController->onEditCursorTilePosChanged(this, pos);
    _m_hRuler.setHighlight(pos.x());
    _m_vRuler.setHighlight(pos.y());
}

void TMapFrameWnd::onEditObjectSelected(TMapEditingWnd*, u32 objID)
{
    _m_pController->onEditObjectSelected(this, objID);
}

void TMapFrameWnd::onEditEditObject(TMapEditingWnd*, u32 objID)
{
    _m_pController->onEditEditObject(this, objID);
}

void TMapFrameWnd::onEditDeleteObject(TMapEditingWnd*, u32 objID)
{
    _m_pController->onEditDeleteObject(this, objID);
}

void TMapFrameWnd::onEditGrabObject(TMapEditingWnd*, u32 objID)
{
    _m_pController->onEditGrabObject(this, objID);
}

void TMapFrameWnd::onEditCopyObject(TMapEditingWnd*, u32 objID)
{
    _m_pController->onEditCopyObject(this, objID);
}

void TMapFrameWnd::onEditPlaceObject(TMapEditingWnd*, const TGUIGameObject& obj, u32 x, u32 y)
{
    _m_pController->onEditPlaceObject(this, obj, x, y);
}

void TMapFrameWnd::onEditDiscardObject(TMapEditingWnd*, const TGUIGameObject& obj)
{
    _m_pController->onEditDiscardObject(this, obj);
}

void TMapFrameWnd::onEditPasteObject(TMapEditingWnd*, const TGameObject& obj, const TCellExtent& rect)
{
    _m_pController->onEditPasteObject(this, obj, rect);
}

void TMapFrameWnd::onEditBrushBeginDrag(TMapEditingWnd*, const TCellExtent& rect)
{
    _m_pController->onEditBrushBeginDrag(this, rect);
}

void TMapFrameWnd::onEditBrushEndDrag(TMapEditingWnd*)
{
    _m_pController->onEditBrushEndDrag(this);
}

void TMapFrameWnd::onEditBrushDrag(TMapEditingWnd*, const TCellExtent& rect)
{
    _m_pController->onEditBrushDrag(this, rect);
}

void TMapFrameWnd::onEditFillRectAnchor(TMapEditingWnd*, const TCellExtent& rect)
{
    _m_pController->onEditFillRectAnchor(this, rect);
}

void TMapFrameWnd::onEditFillRectDrag(TMapEditingWnd*, const TCellExtent& rect)
{
    _m_pController->onEditFillRectDrag(this, rect);
}

void TMapFrameWnd::onEditFillRectEndDrag(TMapEditingWnd*, const TCellExtent& rect)
{
    _m_pController->onEditFillRectEndDrag(this, rect);
}
