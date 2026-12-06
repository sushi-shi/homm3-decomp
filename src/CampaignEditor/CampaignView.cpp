// CampaignView.cpp - the campaign view.
#include "CampaignEditor/stdafx.h"
#include "CampaignEditor/common.h"

#include "campaignmap.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignPropsDlg.h"
#include "CampaignEditor/CampaignView.h"
#include "CampaignEditor/resource.h"
#include "CampaignEditor/ScenarioPropsSheet.h"

IMPLEMENT_DYNCREATE(TCampaignView, CView)

BEGIN_MESSAGE_MAP(TCampaignView, CView)
    ON_WM_DESTROY()
    ON_WM_CREATE()
    ON_WM_SIZE()
    ON_COMMAND(ID_CAMPAIGN_PROPERTIES, OnCampaignProperties)
END_MESSAGE_MAP()

TCampaignView::TCampaignView()
    : _m_pStatusUI(NULL), _m_pMapWnd(NULL)
{
}

TCampaignView::~TCampaignView()
{
}

BOOL TCampaignView::PreCreateWindow(CREATESTRUCT& cs)
{
    static CString className;
    if (className.IsEmpty())
        className = AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursor(NULL, IDC_ARROW), (HBRUSH)(COLOR_BTNFACE + 1));
    cs.lpszClass = className;
    cs.style = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS;
    return CView::PreCreateWindow(cs);
}

void TCampaignView::setStatusUI(TStatusUI* pStatusUI)
{
    _m_pStatusUI = pStatusUI;
}

TCampaignDoc* TCampaignView::GetDocument()
{
    return static_cast<TCampaignDoc*>(m_pDocument);
}

CSize TCampaignView::getMapSize()
{
    CSize size = _m_pMapWnd->getSize();
    return size;
}

const TCampaign* TCampaignView::getCampaign()
{
    return GetDocument()->getCampaign();
}

void TCampaignView::selectScenario(int scenario)
{
    CString name(GetDocument()->getCampaign()->getMapTraits().m_akRegionTraits[scenario].m_name);
    _m_pStatusUI->setScenarioName(name);
}

void TCampaignView::editScenario(int scenario)
{
    TCampaignDoc* pDoc = GetDocument();
    TScenarioPropsSheet sheet(this, pDoc, scenario);
    sheet.DoModal();
    if (sheet.wasModified()) {
        pDoc->SetModifiedFlag();
        pDoc->UpdateAllViews(NULL);
    }
}

void TCampaignView::OnInitialUpdate()
{
    _m_pMapWnd->initialUpdate();
}

void TCampaignView::OnUpdate(CView* pSender, LPARAM lHint, CObject* pHint)
{
    _m_pMapWnd->update();
}

void TCampaignView::OnDraw(CDC* pDC)
{
}

int TCampaignView::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CView::OnCreate(lpCreateStruct) == -1)
        return -1;
    _m_pMapWnd = new TCampaignMapWnd(this, this);
    if (_m_pMapWnd == NULL)
        throw TAllocationFailure();
    return 0;
}

void TCampaignView::OnDestroy()
{
    delete _m_pMapWnd;
    CView::OnDestroy();
}

void TCampaignView::OnSize(UINT nType, int cx, int cy)
{
    CView::OnSize(nType, cx, cy);
    if (_m_pMapWnd != NULL) {
        CSize size = _m_pMapWnd->getSize();
        _m_pMapWnd->MoveWindow(0, 0, min(cx, size.cx), min(cy, size.cy));
    }
}

BOOL TCampaignView::OnCmdMsg(UINT nID, int nCode, void* pExtra, AFX_CMDHANDLERINFO* pHandlerInfo)
{
    if (_m_pMapWnd != NULL && _m_pMapWnd->OnCmdMsg(nID, nCode, pExtra, pHandlerInfo))
        return TRUE;
    return CView::OnCmdMsg(nID, nCode, pExtra, pHandlerInfo);
}

void TCampaignView::OnCampaignProperties()
{
    TCampaignPropsDlg dlg(this, GetDocument());
    dlg.DoModal();
}
