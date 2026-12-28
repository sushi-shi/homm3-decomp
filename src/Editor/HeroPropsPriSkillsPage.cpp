// The primary skills page of the hero property sheets. The skills dialog
// takes the frame control's place and size.
#include "Editor/common.h"

#include <algorithm>

#include "Editor/Hero.h"
#include "Editor/HeroPropsPriSkillsPage.h"
#include "Editor/MapEditorText.h"

THeroPropsPriSkillsPage::THeroPropsPriSkillsPage(const THero* pOldHero, THero* pNewHero, EGameVersion mapVersion)
    : Page(THeroPropsPriSkillsPage::IDD),
      _m_pOldHero(pOldHero),
      _m_pNewHero(pNewHero),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    setText(SHeroPropsPriSkillsPageText::kCaptionStr);
    onClick(IDC_CUSTOMIZE_CHECK, &THeroPropsPriSkillsPage::OnCustomizeCheck);
}

THeroPropsPriSkillsPage::~THeroPropsPriSkillsPage()
{
}

void THeroPropsPriSkillsPage::setDefaultPrimarySkills(const TArray<u32, kNumPrimarySkills>& skills)
{
    _m_defaultSkills = skills;
    if (!_m_bCustomSkills)
        _m_pSkillsDlg->setPrimarySkills(_m_defaultSkills);
}

// Show the custom skills, or the defaults disabled; the defaults are zero
// until the sheet sets them. Before Shadow of Death the check is disabled.
void THeroPropsPriSkillsPage::onInit()
{
    control(IDC_CUSTOMIZE_CHECK).setText(SHeroPropsPriSkillsPageText::kCustomizeCheckStr);
    _m_bModified = false;
    _m_bCustomSkills = _m_pNewHero->getBCustomPrimarySkills();
    _m_customSkills = _m_pNewHero->getPrimarySkills();
    std::fill(_m_defaultSkills.begin(), _m_defaultSkills.end(), 0);
    Page::onInit();
    _m_pSkillsDlg = std::make_unique<TPrimarySkillsDlg>(*this);
    dialogs::Control& frame = control(IDC_FRAME);
    _m_pSkillsDlg->placeAt(frame);
    frame.remove();
    _m_customizeCheck.setCheck(_m_bCustomSkills);
    if (_m_mapVersion < GAME_VERSION_SOD)
        _m_customizeCheck.enable(false);
    _m_pSkillsDlg->setPrimarySkills(_m_bCustomSkills ? _m_customSkills : _m_defaultSkills);
    if (!_m_bCustomSkills)
        _m_pSkillsDlg->enable(false);
}

void THeroPropsPriSkillsPage::onOK()
{
    if (_m_bCustomSkills)
        _m_customSkills = _m_pSkillsDlg->getPrimarySkills();
    _m_pNewHero->setBCustomPrimarySkills(_m_bCustomSkills);
    _m_pNewHero->setPrimarySkills(_m_customSkills);
    _m_bModified = _m_bModified
                   || _m_pOldHero->getBCustomPrimarySkills() != _m_pNewHero->getBCustomPrimarySkills()
                   || !(_m_pNewHero->getPrimarySkills() == _m_pOldHero->getPrimarySkills());
}

// Customizing shows the custom skills kept so far; uncustomizing keeps
// them and shows the defaults again, disabled.
void THeroPropsPriSkillsPage::OnCustomizeCheck()
{
    if (_m_customizeCheck.check()) {
        if (!_m_bCustomSkills) {
            _m_bCustomSkills = true;
            _m_pSkillsDlg->enable();
            _m_pSkillsDlg->setPrimarySkills(_m_customSkills);
        }
    } else if (_m_bCustomSkills) {
        _m_bCustomSkills = false;
        _m_customSkills = _m_pSkillsDlg->getPrimarySkills();
        _m_pSkillsDlg->setPrimarySkills(_m_defaultSkills);
        _m_pSkillsDlg->enable(false);
    }
}
