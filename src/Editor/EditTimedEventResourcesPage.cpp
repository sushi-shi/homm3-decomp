// The resources page of the timed event sheet: the resources the event
// gives or takes, edited in a resource quantities dialog that sits at the
// page's frame.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include "va.h"
#include "Editor/EditTimedEventResourcesPage.h"
#include "Editor/MapEditorText.h"
#include "Editor/ResourceQuantitiesDlg.h"
#include "Editor/TimedEvent.h"

TEditTimedEventResourcesPage::TEditTimedEventResourcesPage(const TTimedEvent& event)
    : CPropertyPage(TEditTimedEventResourcesPage::IDD),
      _m_pResourceQuantitiesDlg(NULL)
{
    _m_pResourceQuantitiesDlg = new TResourceQuantitiesDlg(event.getResourceQuantities());
    if (!_m_pResourceQuantitiesDlg)
        throw TAllocationFailure();
    m_psp.pszTitle = m_strCaption = kResourcesPageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

TEditTimedEventResourcesPage::~TEditTimedEventResourcesPage()
{
    delete _m_pResourceQuantitiesDlg;
}

const TResourceQuantities& TEditTimedEventResourcesPage::getResourceQuantities() const
{
    return _m_pResourceQuantitiesDlg->getResourceQuantities();
}

bool TEditTimedEventResourcesPage::wasModified() const
{
    return _m_pResourceQuantitiesDlg->wasModified();
}

BEGIN_MESSAGE_MAP(TEditTimedEventResourcesPage, CPropertyPage)
    ON_WM_CREATE()
    ON_WM_DESTROY()
END_MESSAGE_MAP()

int TEditTimedEventResourcesPage::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CPropertyPage::OnCreate(lpCreateStruct) == -1
        || !_m_pResourceQuantitiesDlg->Create(TResourceQuantitiesDlg::IDD, this))
        return -1;
    return 0;
}

void TEditTimedEventResourcesPage::OnDestroy()
{
    _m_pResourceQuantitiesDlg->DestroyWindow();
    CPropertyPage::OnDestroy();
}

// Move the resource quantities dialog to the frame's top-left corner,
// after it in the tab order. The frame stays.
BOOL TEditTimedEventResourcesPage::OnInitDialog()
{
    CPropertyPage::OnInitDialog();
    CWnd* pFrame = GetDlgItem(IDC_FRAME);
    CRect rect;
    pFrame->GetWindowRect(&rect);
    ScreenToClient(&rect);
    _m_pResourceQuantitiesDlg->SetWindowPos(pFrame, rect.left, rect.top, 0, 0, SWP_NOSIZE);
    return TRUE;
}

void TEditTimedEventResourcesPage::OnOK()
{
    CPropertyPage::OnOK();
    _m_pResourceQuantitiesDlg->OnOK();
}
