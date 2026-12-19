// The erase toolkit. The page lays itself out under its label: the brush
// tool bar a margin of 3 dialog units below it, and its own size to fit.
//
//     left
//     |
//     Brush              <- top, where the dialog template puts it
//     [ ][ ][ ][ ]          the tool bar, one row, a margin below
//                        <- top again below the tool bar
//     the page is as wide as the wider of the two plus left on both sides
//
// Evidence: h3maped 0x418960..0x418be8; Loki h3maped object 63. Its
// DoDataExchange is ICF's twin of the obstacle toolkit's (0x492c9f), and
// its implicit base destructor is folded into another dialog's.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "va.h"
#include "Editor/EraseToolkit.h"
#include "Editor/MapEditorText.h"
#include "Editor/resource.h"

VA(0x0041897c, 0x1c9)
TEraseToolkit::TEraseToolkit(CWnd* pParent) : TToolkitBase(IDD_ERASE_TOOLKIT, pParent)
{
    if (!Create(IDD_ERASE_TOOLKIT, pParent))
        throw TRuntimeError();
    _m_brushStatic.SetWindowText(kBrushStr);
    _m_pToolBar = new TToolkitBaseToolBar(this, IDR_BRUSH_TOOLBAR, 1);
    if (_m_pToolBar == NULL)
        throw TAllocationFailure();
    CRect rect;
    rect.top = 0;
    rect.right = 0;
    rect.left = 0;
    rect.bottom = 3;
    MapDialogRect(&rect);
    int margin = rect.Height();
    _m_brushStatic.GetWindowRect(&rect);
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

VA_COMPGEN(0x00418b70, 0x1c, SCALAR_DELETING_DTOR, TEraseToolkit)

VA(0x00418b91, 0x51)
TEraseToolkit::~TEraseToolkit()
{
    delete _m_pToolBar;
}

VA(0x00418be2, 0x6)
BEGIN_MESSAGE_MAP(TEraseToolkit, TToolkitBase)
END_MESSAGE_MAP()

void TEraseToolkit::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_TOOLKIT_STATIC, _m_brushStatic);
}
