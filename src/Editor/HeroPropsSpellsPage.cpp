// The spells page of the hero property sheets. The spells dialog takes the
// frame control's place and size; an uncustomized hero keeps no spells of
// its own.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include "va.h"
#include "Editor/Hero.h"
#include "Editor/HeroPropsSpellsPage.h"
#include "Editor/MapEditorText.h"

THeroPropsSpellsPage::THeroPropsSpellsPage(const THero* pOldHero, THero* pNewHero, EGameVersion mapVersion)
    : CPropertyPage(THeroPropsSpellsPage::IDD),
      _m_pOldHero(pOldHero),
      _m_pNewHero(pNewHero),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    m_psp.pszTitle = m_strCaption = SHeroPropsSpellsPageText::kCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

THeroPropsSpellsPage::~THeroPropsSpellsPage()
{
}

void THeroPropsSpellsPage::setDefaultSpells(const std::bitset<kNumSpells>& spells)
{
    _m_defaultSpells = spells;
    if (!_m_bCustomSpells)
        _m_pSpellsDlg->setSpells(_m_defaultSpells);
}

void THeroPropsSpellsPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_CUSTOM_SPELLS_CHECK, _m_customizeCheck);
}

BEGIN_MESSAGE_MAP(THeroPropsSpellsPage, CPropertyPage)
    ON_BN_CLICKED(IDC_CUSTOM_SPELLS_CHECK, OnCustomizeCheck)
END_MESSAGE_MAP()

BOOL THeroPropsSpellsPage::OnInitDialog()
{
    GetDlgItem(IDC_CUSTOM_SPELLS_CHECK)->SetWindowText(SHeroPropsSpellsPageText::kCustomizeCheckStr);
    _m_bModified = false;
    _m_bCustomSpells = _m_pNewHero->getBCustomSpells();
    _m_customSpells = _m_pNewHero->getSpells();
    CPropertyPage::OnInitDialog();
    _m_pSpellsDlg = std::auto_ptr<TSpellsDlg>(new TSpellsDlg(this, _m_mapVersion));
    if (!_m_pSpellsDlg.get())
        throw TAllocationFailure();
    CWnd* pFrame = GetDlgItem(IDC_FRAME);
    CRect rect;
    pFrame->GetWindowRect(&rect);
    ScreenToClient(&rect);
    _m_pSpellsDlg->SetWindowPos(pFrame, rect.left, rect.top, rect.Width(), rect.Height(), 0);
    pFrame->DestroyWindow();
    _m_customizeCheck.SetCheck(_m_bCustomSpells);
    if (_m_mapVersion < GAME_VERSION_AB)
        _m_customizeCheck.EnableWindow(FALSE);
    _m_pSpellsDlg->setSpells(_m_bCustomSpells ? _m_customSpells : _m_defaultSpells);
    if (!_m_bCustomSpells)
        _m_pSpellsDlg->enableSpells(false);
    return TRUE;
}

void THeroPropsSpellsPage::OnOK()
{
    CPropertyPage::OnOK();
    if (_m_bCustomSpells)
        _m_customSpells = _m_pSpellsDlg->getSpells();
    _m_pNewHero->setBCustomSpells(_m_bCustomSpells);
    if (_m_bCustomSpells)
        _m_pNewHero->setSpells(_m_customSpells);
    else
        _m_pNewHero->setSpells(THeroPrototype::TSpells());
    _m_bModified = _m_bModified || _m_pOldHero->getBCustomSpells() != _m_pNewHero->getBCustomSpells()
                   || _m_pNewHero->getSpells() != _m_pOldHero->getSpells();
}

// Customizing shows the custom spells; uncustomizing shows the defaults,
// disabled.
//
// Retail bug: unlike the artifacts page, clearing the check does not keep
// the spells checked so far. Checking spells, clearing the check and
// checking it again shows the custom spells the page opened with, and the
// edits are lost.
void THeroPropsSpellsPage::OnCustomizeCheck()
{
    if (_m_customizeCheck.GetCheck()) {
        if (!_m_bCustomSpells) {
            _m_bCustomSpells = true;
            _m_pSpellsDlg->enableSpells(true);
            _m_pSpellsDlg->setSpells(_m_customSpells);
        }
    } else if (_m_bCustomSpells) {
        _m_bCustomSpells = false;
        _m_pSpellsDlg->setSpells(_m_defaultSpells);
        _m_pSpellsDlg->enableSpells(false);
    }
}
