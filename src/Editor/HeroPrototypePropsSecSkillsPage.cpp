// The secondary skills page of the hero prototype sheet. The secondary
// skills dialog takes the frame control's place and size; OK stores its
// skills when they changed.
#include "Editor/common.h"

#include "Editor/SecondarySkillsDlg.h"
#include "Editor/Hero.h"
#include "Editor/HeroPrototypePropsSecSkillsPage.h"
#include "Editor/MapEditorText.h"

THeroPrototypePropsSecSkillsPage::THeroPrototypePropsSecSkillsPage(THeroPrototype* pNewPrototype)
    : Page(THeroPrototypePropsSecSkillsPage::IDD),
      _m_pNewPrototype(pNewPrototype),
      _m_bModified(false)
{
    setText(SHeroPrototypePropsSecSkillsPageText::kCaptionStr);
}

THeroPrototypePropsSecSkillsPage::~THeroPrototypePropsSecSkillsPage()
{
}

void THeroPrototypePropsSecSkillsPage::onInit()
{
    _m_bModified = false;
    Page::onInit();
    _m_pSecondarySkillsDlg = std::make_unique<TSecondarySkillsDlg>(*this);
    dialogs::Control& frame = control(IDC_FRAME);
    _m_pSecondarySkillsDlg->placeAt(frame);
    frame.remove();
    _m_pSecondarySkillsDlg->setSecondarySkills(_m_pNewPrototype->getSecondarySkills());
}

void THeroPrototypePropsSecSkillsPage::onOK()
{
    THeroPrototype::TSecondarySkills skills = _m_pSecondarySkillsDlg->getSecondarySkills();
    if (!(skills == _m_pNewPrototype->getSecondarySkills())) {
        _m_bModified = true;
        _m_pNewPrototype->setSecondarySkills(skills);
    }
}
