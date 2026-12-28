// The map editing window interface: an editing window (the map edit
// window) reports cursor, selection, object and brush events to its
// controller besides the view-rectangle moves.
#ifndef HOMM3_EDITOR_MAPEDITINGWND_H
#define HOMM3_EDITOR_MAPEDITINGWND_H

#include "fixed_ints.h"
#include "Editor/MapViewingWnd.h"

class TGameObject;
class TGUIGameObject;

class TMapEditingWnd : public TMapViewingWnd {
public:
    class TController;

protected:
    ~TMapEditingWnd() {}
};

// What the controller hears, in map cells.
class TMapEditingWnd::TController : public TMapViewingWnd::TController {
public:
    virtual void onEditCursorTilePosChanged(TMapEditingWnd* pWnd, const TCell& pos) = 0;
    virtual void onEditObjectSelected(TMapEditingWnd* pWnd, u32 objID) = 0;
    virtual void onEditEditObject(TMapEditingWnd* pWnd, u32 objID) = 0;
    virtual void onEditDeleteObject(TMapEditingWnd* pWnd, u32 objID) = 0;
    virtual void onEditGrabObject(TMapEditingWnd* pWnd, u32 objID) = 0;
    virtual void onEditCopyObject(TMapEditingWnd* pWnd, u32 objID) = 0;
    virtual void onEditPlaceObject(TMapEditingWnd* pWnd, const TGUIGameObject& obj, u32 x,
                                   u32 y) = 0;
    virtual void onEditDiscardObject(TMapEditingWnd* pWnd, const TGUIGameObject& obj) = 0;
    virtual void onEditPasteObject(TMapEditingWnd* pWnd, const TGameObject& obj, const TCellExtent& rect) = 0;
    virtual void onEditBrushBeginDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) = 0;
    virtual void onEditBrushEndDrag(TMapEditingWnd* pWnd) = 0;
    virtual void onEditBrushDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) = 0;
    virtual void onEditFillRectAnchor(TMapEditingWnd* pWnd, const TCellExtent& rect) = 0;
    virtual void onEditFillRectDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) = 0;
    virtual void onEditFillRectEndDrag(TMapEditingWnd* pWnd, const TCellExtent& rect) = 0;

protected:
    ~TController() {}
};

#endif
