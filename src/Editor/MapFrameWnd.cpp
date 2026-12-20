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
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "va.h"
#include "Editor/MapEditWnd.h"
#include "Editor/MapFrameWnd.h"
#include "Editor/TileHRuler.h"
#include "Editor/TileVRuler.h"

// Create the frame, the edit window and the two rulers, one tile number
// for each map column and row, both starting at tile 0. The edit window
// takes the focus when the frame has it.
TMapFrameWnd::TMapFrameWnd(CWnd* pParent, TMapEditingWnd::TController* pController, int fileVersion, const TGameMap* pMap,
                           const TGameMapMask* pObstacleMask, bool bSecondLayer, TZoom zoom, bool bShowGrid,
                           bool bShowPassability)
    : _m_pController(pController),
      _m_pEditWnd(NULL),
      _m_pHRuler(NULL),
      _m_pVRuler(NULL)
{
    assert(pMap != NULL);
    assert(!bSecondLayer || pMap->isTwoLayer());
    static CString className;
    if (className.IsEmpty())
        className = AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(NULL, IDC_ARROW), (HBRUSH)(COLOR_BTNFACE + 1));
    if (!Create(className, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, CRect(0, 0, 0, 0), pParent, 0))
        throw TRuntimeError();
    _m_pEditWnd = new TMapEditWnd(this, this, fileVersion, pMap, pObstacleMask, bSecondLayer, zoom, bShowGrid,
                                  bShowPassability);
    if (_m_pEditWnd == NULL)
        throw TAllocationFailure();
    try {
        if (GetFocus() == this)
            _m_pEditWnd->SetFocus();
        _m_pHRuler = new TTileHRuler(this, pMap->getWidth(), zoom);
        if (_m_pHRuler == NULL)
            throw TAllocationFailure();
        _m_pVRuler = new TTileVRuler(this, pMap->getHeight(), zoom);
        if (_m_pVRuler == NULL)
            throw TAllocationFailure();
    } catch (...) {
        _deleteAll();
        throw;
    }
    _m_pHRuler->setStartTile(0);
    _m_pVRuler->setStartTile(0);
}

TMapFrameWnd::~TMapFrameWnd()
{
    _deleteAll();
}

void TMapFrameWnd::clearMap()
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->clearMap();
}

// Show another map or layer: the rulers take its width and height.
void TMapFrameWnd::setMapLayer(const TGameMap* pMap, const TGameMapMask* pObstacleMask, bool bSecondLayer)
{
    assert(pMap != NULL);
    assert(!bSecondLayer || pMap->isTwoLayer());
    assert(_m_pHRuler != NULL);
    _m_pHRuler->setRange(pMap->getWidth());
    assert(_m_pVRuler != NULL);
    _m_pVRuler->setRange(pMap->getHeight());
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->setMapLayer(pMap, pObstacleMask, bSecondLayer);
}

// Scroll the edit window and both rulers to a tile.
void TMapFrameWnd::moveViewRect(const CPoint& pos)
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->moveViewRect(pos);
    assert(_m_pHRuler != NULL);
    _m_pHRuler->setStartTile(pos.x);
    assert(_m_pVRuler != NULL);
    _m_pVRuler->setStartTile(pos.y);
}

void TMapFrameWnd::update(const CRect& rect)
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->update(rect);
}

void TMapFrameWnd::setZoom(TZoom zoom)
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->setZoom(zoom);
    assert(_m_pHRuler != NULL);
    _m_pHRuler->setZoom(zoom);
    assert(_m_pVRuler != NULL);
    _m_pVRuler->setZoom(zoom);
}

void TMapFrameWnd::showGrid(bool bShow)
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->showGrid(bShow);
}

void TMapFrameWnd::showPassability(bool bShow)
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->showPassability(bShow);
}

void TMapFrameWnd::selectObject(unsigned int objID)
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->selectObject(objID);
}

void TMapFrameWnd::grabObject(const TGUIGameObject& obj)
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->grabObject(obj);
}

void TMapFrameWnd::onUndo()
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->onUndo();
}

void TMapFrameWnd::onObjectRemoved(unsigned int objID)
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->onObjectRemoved(objID);
}

void TMapFrameWnd::animate(unsigned int frameNum, bool bForce)
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->animate(frameNum, bForce);
}

void TMapFrameWnd::resetAnimation()
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->resetAnimation();
}

void TMapFrameWnd::makeVisible(unsigned int objID)
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->makeVisible(objID);
}

void TMapFrameWnd::selectionMode()
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->selectionMode();
}

void TMapFrameWnd::brushMode(const CSize& size)
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->brushMode(size);
}

void TMapFrameWnd::fillMode()
{
    assert(_m_pEditWnd != NULL);
    _m_pEditWnd->fillMode();
}

TMapLayerObjectID TMapFrameWnd::getSelectedObjectID() const
{
    assert(_m_pEditWnd != NULL);
    return _m_pEditWnd->getSelectedObjectID();
}

void TMapFrameWnd::onMoveMapViewRect(TMapViewingWnd* pWnd, const CPoint& pos)
{
    assert(_m_pController != NULL);
    _m_pController->onMoveMapViewRect(this, pos);
}

void TMapFrameWnd::onSizeMapViewRect(TMapViewingWnd* pWnd, const CSize& size)
{
    assert(_m_pController != NULL);
    _m_pController->onSizeMapViewRect(this, size);
}

// Pass the cursor's tile on and highlight its column and row in the
// rulers.
void TMapFrameWnd::onEditCursorTilePosChanged(TMapEditingWnd* pWnd, const CPoint& pos)
{
    assert(_m_pController != NULL);
    _m_pController->onEditCursorTilePosChanged(this, pos);
    assert(_m_pHRuler != NULL);
    _m_pHRuler->setHighlight(pos.x);
    assert(_m_pVRuler != NULL);
    _m_pVRuler->setHighlight(pos.y);
}

void TMapFrameWnd::onEditObjectSelected(TMapEditingWnd* pWnd, unsigned int objID)
{
    assert(_m_pController != NULL);
    _m_pController->onEditObjectSelected(this, objID);
}

void TMapFrameWnd::onEditEditObject(TMapEditingWnd* pWnd, unsigned int objID)
{
    assert(_m_pController != NULL);
    _m_pController->onEditEditObject(this, objID);
}

void TMapFrameWnd::onEditDeleteObject(TMapEditingWnd* pWnd, unsigned int objID)
{
    assert(_m_pController != NULL);
    _m_pController->onEditDeleteObject(this, objID);
}

void TMapFrameWnd::onEditGrabObject(TMapEditingWnd* pWnd, unsigned int objID)
{
    assert(_m_pController != NULL);
    _m_pController->onEditGrabObject(this, objID);
}

void TMapFrameWnd::onEditCopyObject(TMapEditingWnd* pWnd, unsigned int objID)
{
    assert(_m_pController != NULL);
    _m_pController->onEditCopyObject(this, objID);
}

void TMapFrameWnd::onEditPlaceObject(TMapEditingWnd* pWnd, const TGUIGameObject& obj, unsigned int x,
                                     unsigned int y)
{
    assert(_m_pController != NULL);
    _m_pController->onEditPlaceObject(this, obj, x, y);
}

void TMapFrameWnd::onEditDiscardObject(TMapEditingWnd* pWnd, const TGUIGameObject& obj)
{
    assert(_m_pController != NULL);
    _m_pController->onEditDiscardObject(this, obj);
}

void TMapFrameWnd::onEditPasteObject(TMapEditingWnd* pWnd, const TGameObject& obj, const CRect& rect)
{
    assert(_m_pController != NULL);
    _m_pController->onEditPasteObject(this, obj, rect);
}

void TMapFrameWnd::onEditBrushBeginDrag(TMapEditingWnd* pWnd, const CRect& rect)
{
    assert(_m_pController != NULL);
    _m_pController->onEditBrushBeginDrag(this, rect);
}

void TMapFrameWnd::onEditBrushEndDrag(TMapEditingWnd* pWnd)
{
    assert(_m_pController != NULL);
    _m_pController->onEditBrushEndDrag(this);
}

void TMapFrameWnd::onEditBrushDrag(TMapEditingWnd* pWnd, const CRect& rect)
{
    assert(_m_pController != NULL);
    _m_pController->onEditBrushDrag(this, rect);
}

void TMapFrameWnd::onEditFillRectAnchor(TMapEditingWnd* pWnd, const CRect& rect)
{
    assert(_m_pController != NULL);
    _m_pController->onEditFillRectAnchor(this, rect);
}

void TMapFrameWnd::onEditFillRectDrag(TMapEditingWnd* pWnd, const CRect& rect)
{
    assert(_m_pController != NULL);
    _m_pController->onEditFillRectDrag(this, rect);
}

void TMapFrameWnd::onEditFillRectEndDrag(TMapEditingWnd* pWnd, const CRect& rect)
{
    assert(_m_pController != NULL);
    _m_pController->onEditFillRectEndDrag(this, rect);
}

void TMapFrameWnd::_deleteAll()
{
    delete _m_pVRuler;
    delete _m_pHRuler;
    delete _m_pEditWnd;
}

BEGIN_MESSAGE_MAP(TMapFrameWnd, TMapEditingWnd)
    ON_WM_SIZE()
    ON_WM_SETFOCUS()
END_MESSAGE_MAP()

// Commands go to the edit window first; the frame handles none itself.
BOOL TMapFrameWnd::OnCmdMsg(UINT nID, int nCode, void* pExtra, AFX_CMDHANDLERINFO* pHandlerInfo)
{
    if (_m_pEditWnd != NULL && _m_pEditWnd->OnCmdMsg(nID, nCode, pExtra, pHandlerInfo))
        return TRUE;
    return FALSE;
}

// Put the edit window right of the vertical ruler and below the
// horizontal one, then line each ruler up with the edit window's client
// area, inside its border and scroll bars:
//
//     +--------+---------------------------------+
//     |        |     horizontal ruler            |
//     +--------+---------------------------------+
//     |        | +-----------------------------+ |
//     | vert.  | |  edit window's client area  | |  the edit window with
//     | ruler  | |                             | |  its border and
//     |        | +-----------------------------+ |  scroll bars
//     +--------+---------------------------------+
//
// The horizontal ruler then starts at the client area's left and is as
// wide as it; the vertical ruler starts at its top and is as high.
void TMapFrameWnd::OnSize(UINT nType, int cx, int cy)
{
    CWnd::OnSize(nType, cx, cy);
    if (_m_pEditWnd != NULL) {
        _m_pEditWnd->MoveWindow(_m_pVRuler->getWidth(), _m_pHRuler->getHeight(), cx - _m_pVRuler->getWidth(),
                                cy - _m_pHRuler->getHeight());
        CRect rect;
        _m_pEditWnd->GetClientRect(&rect);
        _m_pEditWnd->ClientToScreen(&rect);
        ScreenToClient(&rect);
        _m_pHRuler->move(CPoint(rect.left, 0), rect.Width());
        _m_pVRuler->move(CPoint(0, rect.top), rect.Height());
    }
}

// The focus goes on to the edit window.
void TMapFrameWnd::OnSetFocus(CWnd* pOldWnd)
{
    if (_m_pEditWnd != NULL)
        _m_pEditWnd->SetFocus();
    else
        CWnd::OnSetFocus(pOldWnd);
}
