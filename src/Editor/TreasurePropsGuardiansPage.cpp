// The guardians page of the treasure property sheets. The army dialog takes
// the frame control's place; unchecking customize disables it.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "va.h"
#include "Editor/ArmyDlg.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/TreasurePropsGuardiansPage.h"

TTreasurePropsGuardiansPage::TTreasurePropsGuardiansPage(TTreasure* pTreasure, EGameVersion mapVersion,
                                                         UINT nIDHelp)
    : CPropertyPage(TTreasurePropsGuardiansPage::IDD),
      _m_pTreasure(pTreasure),
      _m_pArmyDlg(NULL),
      _m_bModified(false)
{
    _m_bCustomize = FALSE;
    m_psp.pszTitle = m_strCaption = kGuardiansPageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
    m_nIDHelp = nIDHelp;
    _m_pArmyDlg = new TArmyDlg(_m_pTreasure->getGuardians(), mapVersion, false);
    if (!_m_pArmyDlg)
        throw TAllocationFailure();
}

TTreasurePropsGuardiansPage::~TTreasurePropsGuardiansPage()
{
    delete _m_pArmyDlg;
}

const TArmy& TTreasurePropsGuardiansPage::getGuardians() const
{
    return _m_pArmyDlg->getArmy();
}

void TTreasurePropsGuardiansPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Check(pDX, IDC_CUSTOMIZE_CHECK, _m_bCustomize);
}

BEGIN_MESSAGE_MAP(TTreasurePropsGuardiansPage, CPropertyPage)
    ON_BN_CLICKED(IDC_CUSTOMIZE_CHECK, OnCustomizeCheck)
    ON_WM_CREATE()
    ON_WM_DESTROY()
END_MESSAGE_MAP()

int TTreasurePropsGuardiansPage::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CPropertyPage::OnCreate(lpCreateStruct) == -1 || !_m_pArmyDlg->Create(TArmyDlg::IDD, this))
        return -1;
    return 0;
}

void TTreasurePropsGuardiansPage::OnDestroy()
{
    _m_pArmyDlg->DestroyWindow();
    CPropertyPage::OnDestroy();
}

BOOL TTreasurePropsGuardiansPage::OnInitDialog()
{
    GetDlgItem(IDC_CUSTOMIZE_CHECK)->SetWindowText(kCustomizeCheckStr);
    _m_bModified = false;
    _m_bCustomGuardians = _m_pTreasure->getBCustomGuardians();
    _m_bCustomize = _m_bCustomGuardians ? TRUE : FALSE;
    CPropertyPage::OnInitDialog();
    CWnd* pFrame = GetDlgItem(IDC_FRAME);
    CRect rect;
    pFrame->GetWindowRect(&rect);
    ScreenToClient(&rect);
    _m_pArmyDlg->SetWindowPos(pFrame, rect.left, rect.top, 0, 0, SWP_NOSIZE);
    pFrame->DestroyWindow();
    _m_pArmyDlg->EnableWindow(_m_bCustomize);
    return TRUE;
}

// Take the customize flag and the army dialog's guardians.
void TTreasurePropsGuardiansPage::OnOK()
{
    CPropertyPage::OnOK();
    _m_pArmyDlg->OnOK();
    _m_bCustomGuardians = _m_bCustomize != FALSE;
    _m_bModified = _m_bModified || _m_bCustomGuardians != _m_pTreasure->getBCustomGuardians()
                   || _m_pArmyDlg->wasModified();
}

void TTreasurePropsGuardiansPage::OnCustomizeCheck()
{
    UpdateData(TRUE);
    _m_pArmyDlg->EnableWindow(_m_bCustomize);
}
