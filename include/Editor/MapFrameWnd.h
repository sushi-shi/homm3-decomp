// The map frame: the map edit window between its two tile rulers. The
// frame is itself an editing window to the map view and the edit window's
// controller, so it passes every edit window event on as its own and keeps
// the rulers' start tiles, zoom and highlight in step.
#ifndef HOMM3_EDITOR_MAPFRAMEWND_H
#define HOMM3_EDITOR_MAPFRAMEWND_H

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/MapEditWnd.h"
#include "Editor/MapEditingWnd.h"
#include "Editor/Tile.h"
#include "Editor/TileHRuler.h"
#include "Editor/TileVRuler.h"

class TGUIGameObject;
class TGameMapMask;

class TMapFrameWnd : public dialogs::Dialog, public TMapEditingWnd, private TMapEditingWnd::TController {
public:
    TMapFrameWnd(TMapEditingWnd::TController* pController, i32 fileVersion, const TGameMap* pMap,
                 const TGameMapMask* pObstacleMask, bool bSecondLayer, TZoom zoom, bool bShowGrid,
                 bool bShowPassability);

    TMapEditWnd& getEditWnd() { return _m_editWnd; }

    void clearMap() { _m_editWnd.clearMap(); }
    void setMapLayer(const TGameMap* pMap, const TGameMapMask* pObstacleMask, bool bSecondLayer);
    void moveViewRect(const TCell& pos);
    void update() { _m_editWnd.update(); }
    void setZoom(TZoom zoom);
    void showGrid(bool bShow) { _m_editWnd.showGrid(bShow); }
    void showPassability(bool bShow) { _m_editWnd.showPassability(bShow); }
    void selectObject(u32 objID) { _m_editWnd.selectObject(objID); }
    // Float an object under the pointer until it is let go.
    void grabObject(const TGUIGameObject& obj) { _m_editWnd.grabObject(obj); }
    void onUndo() { _m_editWnd.onUndo(); }
    void onObjectRemoved(u32 objID) { _m_editWnd.onObjectRemoved(objID); }
    void animate(u32 frameNum) { _m_editWnd.animate(frameNum); }
    void resetAnimation() { _m_editWnd.resetAnimation(); }
    void makeVisible(u32 objID) { _m_editWnd.makeVisible(objID); }
    void selectionMode() { _m_editWnd.selectionMode(); }
    void brushMode(const TCellSize& size) { _m_editWnd.brushMode(size); }
    void fillMode() { _m_editWnd.fillMode(); }
    TMapLayerObjectID getSelectedObjectID() const { return _m_editWnd.getSelectedObjectID(); }

    void onSize() override;

private:
    void onMoveMapViewRect(TMapViewingWnd* pWnd, const TCell& pos) override;
    void onSizeMapViewRect(TMapViewingWnd* pWnd, const TCellSize& size) override;
    void onEditCursorTilePosChanged(TMapEditingWnd* pWnd, const TCell& pos) override;
    void onEditObjectSelected(TMapEditingWnd* pWnd, u32 objID) override;
    void onEditEditObject(TMapEditingWnd* pWnd, u32 objID) override;
    void onEditDeleteObject(TMapEditingWnd* pWnd, u32 objID) override;
    void onEditGrabObject(TMapEditingWnd* pWnd, u32 objID) override;
    void onEditCopyObject(TMapEditingWnd* pWnd, u32 objID) override;
    void onEditPlaceObject(TMapEditingWnd* pWnd, const TGUIGameObject& obj, u32 x, u32 y) override;
    void onEditDiscardObject(TMapEditingWnd* pWnd, const TGUIGameObject& obj) override;
    void onEditPasteObject(TMapEditingWnd* pWnd, const TGameObject& obj, const TCellExtent& rect) override;
    void onEditBrushBeginDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) override;
    void onEditBrushEndDrag(TMapEditingWnd* pWnd) override;
    void onEditBrushDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) override;
    void onEditFillRectAnchor(TMapEditingWnd* pWnd, const TCellExtent& rect) override;
    void onEditFillRectDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) override;
    void onEditFillRectEndDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) override;

    TMapEditingWnd::TController* _m_pController;
    TMapEditWnd& _m_editWnd;
    TTileHRuler& _m_hRuler;
    TTileVRuler& _m_vRuler;
};

#endif
