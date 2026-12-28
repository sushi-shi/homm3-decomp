// The spells page of the hero property sheets. The spells dialog takes the
// frame control's place and size; an uncustomized hero keeps no spells of
// its own.
#include "Editor/common.h"

#include "Editor/Hero.h"
#include "Editor/HeroPropsSpellsPage.h"
#include "Editor/MapEditorText.h"

THeroPropsSpellsPage::THeroPropsSpellsPage(const THero* pOldHero, THero* pNewHero, EGameVersion mapVersion)
    : Page(THeroPropsSpellsPage::IDD),
      _m_pOldHero(pOldHero),
      _m_pNewHero(pNewHero),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    setText(SHeroPropsSpellsPageText::kCaptionStr);
    onClick(IDC_CUSTOM_SPELLS_CHECK, &THeroPropsSpellsPage::OnCustomizeCheck);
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

void THeroPropsSpellsPage::onInit()
{
    control(IDC_CUSTOM_SPELLS_CHECK).setText(SHeroPropsSpellsPageText::kCustomizeCheckStr);
    _m_bModified = false;
    _m_bCustomSpells = _m_pNewHero->getBCustomSpells();
    _m_customSpells = _m_pNewHero->getSpells();
    Page::onInit();
    _m_pSpellsDlg = std::make_unique<TSpellsDlg>(*this, _m_mapVersion);
    dialogs::Control& frame = control(IDC_FRAME);
    _m_pSpellsDlg->placeAt(frame);
    frame.remove();
    _m_customizeCheck.setCheck(_m_bCustomSpells);
    if (_m_mapVersion < GAME_VERSION_AB)
        _m_customizeCheck.enable(false);
    _m_pSpellsDlg->setSpells(_m_bCustomSpells ? _m_customSpells : _m_defaultSpells);
    if (!_m_bCustomSpells)
        _m_pSpellsDlg->enableSpells(false);
}

void THeroPropsSpellsPage::onOK()
{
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
    if (_m_customizeCheck.check()) {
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
