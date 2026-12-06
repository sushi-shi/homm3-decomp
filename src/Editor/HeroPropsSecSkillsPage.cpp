// HeroPropsSecSkillsPage.cpp - the secondary skills page of the hero property
// sheets. The skills dialog takes the frame control's place. The object opens
// with the ten terrain.h masks, behind HeroPropsPriSkillsPage.cpp's guard and
// ahead of the constructor.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "Editor/HeroPropsSecSkillsPage.h"
#include "Editor/MapEditorText.h"

THeroPropsSecSkillsPage::THeroPropsSecSkillsPage(const THero* pOldHero, THero* pNewHero)
    : CPropertyPage(THeroPropsSecSkillsPage::IDD),
      _m_pOldHero(pOldHero),
      _m_pNewHero(pNewHero),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = kSecondarySkillsPageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

THeroPropsSecSkillsPage::~THeroPropsSecSkillsPage()
{
}

void THeroPropsSecSkillsPage::setDefaultSecondarySkills(const THeroPrototype::TSecondarySkills& skills)
{
    _m_defaultSkills = skills;
    if (!_m_bCustomSkills)
        _m_pSkillsDlg->setSecondarySkills(_m_defaultSkills);
}

void THeroPropsSecSkillsPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_CUSTOMIZE_CHECK, _m_customizeCheck);
}

BEGIN_MESSAGE_MAP(THeroPropsSecSkillsPage, CPropertyPage)
    ON_BN_CLICKED(IDC_CUSTOMIZE_CHECK, OnCustomizeCheck)
END_MESSAGE_MAP()

void THeroPropsSecSkillsPage::OnOK()
{
    CPropertyPage::OnOK();
    if (_m_bCustomSkills)
        _m_customSkills = _m_pSkillsDlg->getSecondarySkills();
    _m_pNewHero->setBCustomSecondarySkills(_m_bCustomSkills);
    _m_pNewHero->setSecondarySkills(_m_customSkills);
    _m_bModified = _m_bModified
                   || _m_pOldHero->getBCustomSecondarySkills() != _m_pNewHero->getBCustomSecondarySkills()
                   || !(_m_pNewHero->getSecondarySkills() == _m_pOldHero->getSecondarySkills());
}

BOOL THeroPropsSecSkillsPage::OnInitDialog()
{
    GetDlgItem(IDC_CUSTOMIZE_CHECK)->SetWindowText(kCustomizeCheckStr);
    _m_bModified = false;
    _m_bCustomSkills = _m_pNewHero->getBCustomSecondarySkills();
    _m_customSkills = _m_pNewHero->getSecondarySkills();
    CPropertyPage::OnInitDialog();
    _m_pSkillsDlg = std::auto_ptr<TSecondarySkillsDlg>(new TSecondarySkillsDlg(this));
    if (!_m_pSkillsDlg.get())
        throw TAllocationFailure();
    CWnd* pFrame = GetDlgItem(IDC_FRAME);
    CRect rect;
    pFrame->GetWindowRect(&rect);
    ScreenToClient(&rect);
    _m_pSkillsDlg->SetWindowPos(pFrame, rect.left, rect.top, rect.Width(), rect.Height(), 0);
    pFrame->DestroyWindow();
    _m_customizeCheck.SetCheck(_m_bCustomSkills);
    _m_pSkillsDlg->setSecondarySkills(_m_bCustomSkills ? _m_customSkills : _m_defaultSkills);
    if (!_m_bCustomSkills)
        _m_pSkillsDlg->EnableWindow(FALSE);
    return TRUE;
}

void THeroPropsSecSkillsPage::OnCustomizeCheck()
{
    if (_m_customizeCheck.GetCheck()) {
        if (!_m_bCustomSkills) {
            _m_bCustomSkills = true;
            _m_pSkillsDlg->EnableWindow(TRUE);
            _m_pSkillsDlg->setSecondarySkills(_m_customSkills);
        }
    } else if (_m_bCustomSkills) {
        _m_bCustomSkills = false;
        _m_customSkills = _m_pSkillsDlg->getSecondarySkills();
        _m_pSkillsDlg->setSecondarySkills(_m_defaultSkills);
        _m_pSkillsDlg->EnableWindow(FALSE);
    }
}
