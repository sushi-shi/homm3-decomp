// The creatures page of the hero property sheets. The army dialog takes
// the frame control's place; unchecking customize disables it. The
// formation radios are spread (0) and grouped (1).
//
// Evidence: h3maped 0x44f06d..0x44f548; Loki h3maped object 85.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <assert.h>

#include "va.h"
#include "Editor/Hero.h"
#include "Editor/HeroPropsCreaturesPage.h"
#include "Editor/MapEditorText.h"

VA(0x0044f089, 0x11c)
THeroPropsCreaturesPage::THeroPropsCreaturesPage(THeroPropsCreaturesPageParentSheet* pParentSheet, const THero* pOldHero,
                                                 THero* pNewHero, EGameVersion mapVersion, bool bRandomCreatures)
    : CPropertyPage(THeroPropsCreaturesPage::IDD),
      _m_pParentSheet(pParentSheet),
      _m_pOldHero(pOldHero),
      _m_pNewHero(pNewHero),
      _m_bModified(false),
      _m_pArmyDlg(NULL)
{
    assert(_m_pParentSheet != NULL);
    _m_formation = -1;
    m_psp.pszTitle = m_strCaption = kCreaturesPageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
    _m_pArmyDlg = new TArmyDlg(this, _m_pNewHero->getArmy(), mapVersion, bRandomCreatures);
    if (!_m_pArmyDlg)
        throw TAllocationFailure();
}

VA_COMPGEN(0x0044f1a5, 0x1c, SCALAR_DELETING_DTOR, THeroPropsCreaturesPage)

VA(0x0044f1c1, 0x5e)
THeroPropsCreaturesPage::~THeroPropsCreaturesPage()
{
    delete _m_pArmyDlg;
}

// While the army is customized, its last stack emptied disables the
// sheet's OK and its first stack filled enables it again.
VA(0x0044f21f, 0x42)
void THeroPropsCreaturesPage::onNumOccupiedStacksChanged(unsigned int newNum, unsigned int oldNum)
{
    if (_m_customizeCheck.GetCheck()) {
        if (newNum == 0) {
            if (oldNum > 0)
                _m_pParentSheet->onDisableOK();
        } else if (oldNum == 0)
            _m_pParentSheet->onEnableOK();
    }
}

VA(0x0044f261, 0x31)
void THeroPropsCreaturesPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_CUSTOMIZE_CHECK, _m_customizeCheck);
    DDX_Radio(pDX, IDC_SPREAD_RADIO, _m_formation);
}

VA(0x0044f292, 0x6)
BEGIN_MESSAGE_MAP(THeroPropsCreaturesPage, CPropertyPage)
    ON_BN_CLICKED(IDC_CUSTOMIZE_CHECK, OnCustomizeCheck)
    ON_WM_CREATE()
    ON_WM_DESTROY()
END_MESSAGE_MAP()

VA(0x0044f298, 0x2d)
int THeroPropsCreaturesPage::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CPropertyPage::OnCreate(lpCreateStruct) == -1 || !_m_pArmyDlg->Create(TArmyDlg::IDD, this))
        return -1;
    return 0;
}

VA(0x0044f2c5, 0x17)
void THeroPropsCreaturesPage::OnDestroy()
{
    _m_pArmyDlg->DestroyWindow();
    CPropertyPage::OnDestroy();
}

// Show the hero's army, disabled unless it is customized.
//
// Retail bug: a hero who opens with a custom army without a creature does not
// hold OK off. The first creature chosen then takes the sheet's count below
// zero, and OK stays enabled when the army is empty again.
VA(0x0044f2dc, 0x112)
BOOL THeroPropsCreaturesPage::OnInitDialog()
{
    GetDlgItem(IDC_CUSTOMIZE_CHECK)->SetWindowText(kCustomizeCheckStr);
    GetDlgItem(IDC_FORMATION_STATIC)->SetWindowText(SHeroPropsCreaturesPageText::kFormationStaticStr);
    GetDlgItem(IDC_SPREAD_RADIO)->SetWindowText(SHeroPropsCreaturesPageText::kSpreadRadioStr);
    GetDlgItem(IDC_GROUPED_RADIO)->SetWindowText(SHeroPropsCreaturesPageText::kGroupedRadioStr);
    _m_bModified = false;
    _m_formation = _m_pNewHero->getBGroupedFormation();
    CPropertyPage::OnInitDialog();
    CWnd* pFrame = GetDlgItem(IDC_FRAME);
    CRect rect;
    pFrame->GetWindowRect(&rect);
    ScreenToClient(&rect);
    _m_pArmyDlg->SetWindowPos(pFrame, rect.left, rect.top, 0, 0, SWP_NOSIZE);
    pFrame->DestroyWindow();
    bool bCustomArmy = _m_pNewHero->getBCustomArmy();
    if (!bCustomArmy)
        _m_pArmyDlg->EnableWindow(FALSE);
    _m_customizeCheck.SetCheck(bCustomArmy);
    return TRUE;
}

// The army dialog's OK comes first, so its stacks are read while it may
// still be enabled.
VA(0x0044f3ee, 0xd6)
void THeroPropsCreaturesPage::OnOK()
{
    _m_pArmyDlg->OnOK();
    CPropertyPage::OnOK();
    _m_pNewHero->setBCustomArmy(_m_customizeCheck.GetCheck() != 0);
    _m_pNewHero->setArmy(_m_pArmyDlg->getArmy());
    _m_pNewHero->setBGroupedFormation(_m_formation != 0);
    _m_bModified = _m_bModified || _m_pOldHero->getBCustomArmy() != _m_pNewHero->getBCustomArmy()
                   || !(_m_pNewHero->getArmy() == _m_pOldHero->getArmy())
                   || _m_pNewHero->getBGroupedFormation() != _m_pOldHero->getBGroupedFormation();
}

// Uncustomizing disables the army and releases OK if the army was empty;
// customizing enables it and holds OK off while it is empty.
VA(0x0044f4c4, 0x84)
void THeroPropsCreaturesPage::OnCustomizeCheck()
{
    if (!_m_customizeCheck.GetCheck()) {
        if (_m_pArmyDlg->IsWindowEnabled()) {
            if (_m_pArmyDlg->getNumOccupiedStacks() == 0)
                _m_pParentSheet->onEnableOK();
            _m_pArmyDlg->EnableWindow(FALSE);
        }
    } else if (!_m_pArmyDlg->IsWindowEnabled()) {
        _m_pArmyDlg->EnableWindow(TRUE);
        if (_m_pArmyDlg->getNumOccupiedStacks() == 0)
            _m_pParentSheet->onDisableOK();
    }
}
