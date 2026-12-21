// The toolkit window. It creates the five toolkits and the object palette
// as its children, takes the largest of their minimum sizes as its own and
// shows one of them at a time, sized to its client area.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "Editor/EraseToolkit.h"
#include "Editor/ObjectPaletteWnd.h"
#include "Editor/ObstacleToolkit.h"
#include "Editor/RiverToolkit.h"
#include "Editor/RoadToolkit.h"
#include "Editor/TerrainToolkit.h"
#include "Editor/ToolkitWnd.h"

TToolkitWnd::TToolkitWnd(CWnd* pParent, TToolkitWndClient* pClient)
    : _m_pClient(pClient),
      _m_pShownPane(NULL)
{
    assert(pClient != NULL);
    static CString className;
    if (className.IsEmpty())
        className = AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(NULL, IDC_ARROW), (HBRUSH)(COLOR_BTNFACE + 1));
    if (!Create(className, NULL, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, CRect(0, 0, 0, 0), pParent, 0))
        throw TRuntimeError();
    _m_pTerrainToolkit = auto_ptr<TTerrainToolkit>(new TTerrainToolkit(this));
    if (_m_pTerrainToolkit.get() == NULL)
        throw TAllocationFailure();
    _m_pRiverToolkit = auto_ptr<TRiverToolkit>(new TRiverToolkit(this));
    if (_m_pRiverToolkit.get() == NULL)
        throw TAllocationFailure();
    _m_pRoadToolkit = auto_ptr<TRoadToolkit>(new TRoadToolkit(this));
    if (_m_pRoadToolkit.get() == NULL)
        throw TAllocationFailure();
    _m_pEraseToolkit = auto_ptr<TEraseToolkit>(new TEraseToolkit(this));
    if (_m_pEraseToolkit.get() == NULL)
        throw TAllocationFailure();
    _m_pObstacleToolkit = auto_ptr<TObstacleToolkit>(new TObstacleToolkit(this));
    if (_m_pObstacleToolkit.get() == NULL)
        throw TAllocationFailure();
    _m_pObjectPaletteWnd = auto_ptr<TObjectPaletteWnd>(new TObjectPaletteWnd(this, this));
    if (_m_pObjectPaletteWnd.get() == NULL)
        throw TAllocationFailure();

    _m_minSize = _m_pTerrainToolkit->getMinSize();
    CSize size = _m_pRiverToolkit->getMinSize();
    _m_minSize.cx = max(_m_minSize.cx, size.cx);
    _m_minSize.cy = max(_m_minSize.cy, size.cy);
    size = _m_pRoadToolkit->getMinSize();
    _m_minSize.cx = max(_m_minSize.cx, size.cx);
    _m_minSize.cy = max(_m_minSize.cy, size.cy);
    size = _m_pEraseToolkit->getMinSize();
    _m_minSize.cx = max(_m_minSize.cx, size.cx);
    _m_minSize.cy = max(_m_minSize.cy, size.cy);
    size = _m_pObstacleToolkit->getMinSize();
    _m_minSize.cx = max(_m_minSize.cx, size.cx);
    _m_minSize.cy = max(_m_minSize.cy, size.cy);
    size = _m_pObjectPaletteWnd->getMinSize();
    _m_minSize.cx = max(_m_minSize.cx, size.cx);
    _m_minSize.cy = max(_m_minSize.cy, size.cy);
}

TToolkitWnd::~TToolkitWnd()
{
}

void TToolkitWnd::showTerrainToolkit()
{
    _showPane(_m_pTerrainToolkit.get());
}

void TToolkitWnd::showRiverToolkit()
{
    _showPane(_m_pRiverToolkit.get());
}

void TToolkitWnd::showRoadToolkit()
{
    _showPane(_m_pRoadToolkit.get());
}

void TToolkitWnd::showEraseToolkit()
{
    _showPane(_m_pEraseToolkit.get());
}

void TToolkitWnd::showObstacleToolkit()
{
    _showPane(_m_pObstacleToolkit.get());
}

void TToolkitWnd::showObjectPalette(TObjectSlot slot)
{
    assert(_m_pObjectPaletteWnd.get() != NULL);
    _m_pObjectPaletteWnd->setSlot(slot);
    _showPane(_m_pObjectPaletteWnd.get());
}

void TToolkitWnd::setPlayer(TPlayer player)
{
    assert(_m_pObjectPaletteWnd.get() != NULL);
    _m_pObjectPaletteWnd->setPlayer(player);
}

// The palette's questions go to the window's own client.
bool TToolkitWnd::onPaletteCanCreateObject(TObjectPaletteWnd* pPaletteWnd, const TObjectType& objType)
{
    assert(pPaletteWnd == _m_pObjectPaletteWnd.get());
    assert(_m_pClient != NULL);
    return _m_pClient->onToolkitCanCreateObject(this, objType);
}

void TToolkitWnd::onPaletteGrabObject(TObjectPaletteWnd* pPaletteWnd, const TObjectType& objType)
{
    assert(pPaletteWnd == _m_pObjectPaletteWnd.get());
    assert(_m_pClient != NULL);
    _m_pClient->onToolkitGrabObject(this, objType);
}

// Hide the pane shown and show another over the whole window.
void TToolkitWnd::_showPane(CWnd* pPane)
{
    if (pPane == _m_pShownPane)
        return;
    if (_m_pShownPane != NULL)
        _m_pShownPane->ShowWindow(SW_HIDE);
    _m_pShownPane = pPane;
    if (_m_pShownPane != NULL) {
        CRect rect;
        GetWindowRect(&rect);
        CSize size = rect.Size();
        _m_pShownPane->MoveWindow(0, 0, size.cx, size.cy);
        _m_pShownPane->ShowWindow(SW_SHOW);
    }
}

BEGIN_MESSAGE_MAP(TToolkitWnd, CWnd)
    ON_WM_SIZE()
END_MESSAGE_MAP()

// The pane shown follows the window's size once the panes exist.
void TToolkitWnd::OnSize(UINT nType, int cx, int cy)
{
    CWnd::OnSize(nType, cx, cy);
    if (_m_pTerrainToolkit.get() != NULL && _m_pShownPane != NULL)
        _m_pShownPane->MoveWindow(0, 0, cx, cy);
}
