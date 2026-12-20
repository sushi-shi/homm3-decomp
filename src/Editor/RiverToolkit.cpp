// The river toolkit. The page lays itself out as the erase toolkit does:
// the river type tool bar a margin of 3 dialog units below its label, and
// its own size to fit.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "va.h"
#include "Editor/RiverToolkit.h"
#include "Editor/MapEditorText.h"
#include "Editor/resource.h"

TRiverToolkit::TRiverToolkit(CWnd* pParent) : TToolkitBase(IDD_RIVER_TOOLKIT, pParent)
{
    if (!Create(IDD_RIVER_TOOLKIT, pParent))
        throw TRuntimeError();
    _m_riverTypeStatic.SetWindowText(kRiverTypeStr);
    _m_pToolBar = new TToolkitBaseToolBar(this, IDR_RIVER_TOOLBAR, 1);
    if (_m_pToolBar == NULL)
        throw TAllocationFailure();
    CRect rect;
    rect.top = 0;
    rect.right = 0;
    rect.left = 0;
    rect.bottom = 3;
    MapDialogRect(&rect);
    int margin = rect.Height();
    _m_riverTypeStatic.GetWindowRect(&rect);
    ScreenToClient(&rect);
    int left = rect.left;
    int top = rect.top;
    int width = rect.Width();
    int y = rect.bottom + margin;
    CSize toolBarSize = _m_pToolBar->getSize();
    _m_pToolBar->MoveWindow(left, y, toolBarSize.cx, toolBarSize.cy, FALSE);
    if (toolBarSize.cx > width)
        width = toolBarSize.cx;
    _m_minSize.cx = width + left * 2;
    _m_minSize.cy = toolBarSize.cy + y + top;
    GetWindowRect(&rect);
    pParent->ScreenToClient(&rect);
    rect.right = rect.left + _m_minSize.cx;
    rect.bottom = rect.top + _m_minSize.cy;
    MoveWindow(&rect);
}

TRiverToolkit::~TRiverToolkit()
{
    delete _m_pToolBar;
}

void TRiverToolkit::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_RIVER_TYPE_STATIC, _m_riverTypeStatic);
}

BEGIN_MESSAGE_MAP(TRiverToolkit, TToolkitBase)
END_MESSAGE_MAP()
