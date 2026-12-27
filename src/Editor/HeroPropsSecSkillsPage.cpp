// The secondary skills page of the hero property sheets. The skills dialog
// takes the frame control's place and size.
#include "Editor/common.h"

#include "Editor/HeroPropsSecSkillsPage.h"
#include "Editor/MapEditorText.h"

THeroPropsSecSkillsPage::THeroPropsSecSkillsPage(const THero* pOldHero, THero* pNewHero)
    : Page(THeroPropsSecSkillsPage::IDD),
      _m_pOldHero(pOldHero),
      _m_pNewHero(pNewHero),
      _m_bModified(false)
{
    setText(kSecondarySkillsPageCaptionStr);
    onClick(IDC_CUSTOMIZE_CHECK, &THeroPropsSecSkillsPage::OnCustomizeCheck);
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

void THeroPropsSecSkillsPage::onOK()
{
    if (_m_bCustomSkills)
        _m_customSkills = _m_pSkillsDlg->getSecondarySkills();
    _m_pNewHero->setBCustomSecondarySkills(_m_bCustomSkills);
    _m_pNewHero->setSecondarySkills(_m_customSkills);
    _m_bModified = _m_bModified
                   || _m_pOldHero->getBCustomSecondarySkills() != _m_pNewHero->getBCustomSecondarySkills()
                   || !(_m_pNewHero->getSecondarySkills() == _m_pOldHero->getSecondarySkills());
}

void THeroPropsSecSkillsPage::onInit()
{
    control(IDC_CUSTOMIZE_CHECK).setText(kCustomizeCheckStr);
    _m_bModified = false;
    _m_bCustomSkills = _m_pNewHero->getBCustomSecondarySkills();
    _m_customSkills = _m_pNewHero->getSecondarySkills();
    Page::onInit();
    _m_pSkillsDlg = std::make_unique<TSecondarySkillsDlg>(*this);
    dialogs::Control& frame = control(IDC_FRAME);
    _m_pSkillsDlg->placeAt(frame);
    frame.remove();
    _m_customizeCheck.setCheck(_m_bCustomSkills);
    _m_pSkillsDlg->setSecondarySkills(_m_bCustomSkills ? _m_customSkills : _m_defaultSkills);
    if (!_m_bCustomSkills)
        _m_pSkillsDlg->enable(false);
}

// Customizing shows the custom skills kept so far; uncustomizing keeps
// them and shows the defaults again, disabled.
void THeroPropsSecSkillsPage::OnCustomizeCheck()
{
    if (_m_customizeCheck.check()) {
        if (!_m_bCustomSkills) {
            _m_bCustomSkills = true;
            _m_pSkillsDlg->enable();
            _m_pSkillsDlg->setSecondarySkills(_m_customSkills);
        }
    } else if (_m_bCustomSkills) {
        _m_bCustomSkills = false;
        _m_customSkills = _m_pSkillsDlg->getSecondarySkills();
        _m_pSkillsDlg->setSecondarySkills(_m_defaultSkills);
        _m_pSkillsDlg->enable(false);
    }
}
