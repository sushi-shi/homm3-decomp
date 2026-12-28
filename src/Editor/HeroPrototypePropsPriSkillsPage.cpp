// The primary skills page of the hero prototype sheet. The primary skills
// dialog takes the frame control's place and size; OK stores its skills
// when they changed.
#include "Editor/common.h"

#include "Editor/PrimarySkillsDlg.h"
#include "Editor/Hero.h"
#include "Editor/HeroPrototypePropsPriSkillsPage.h"
#include "Editor/MapEditorText.h"

THeroPrototypePropsPriSkillsPage::THeroPrototypePropsPriSkillsPage(THeroPrototype* pNewPrototype)
    : Page(THeroPrototypePropsPriSkillsPage::IDD),
      _m_pNewPrototype(pNewPrototype),
      _m_bModified(false)
{
    setText(SHeroPrototypePropsPriSkillsPageText::kCaptionStr);
}

THeroPrototypePropsPriSkillsPage::~THeroPrototypePropsPriSkillsPage()
{
}

void THeroPrototypePropsPriSkillsPage::onInit()
{
    _m_bModified = false;
    Page::onInit();
    _m_pPrimarySkillsDlg = std::make_unique<TPrimarySkillsDlg>(*this);
    dialogs::Control& frame = control(IDC_FRAME);
    _m_pPrimarySkillsDlg->placeAt(frame);
    frame.remove();
    _m_pPrimarySkillsDlg->setPrimarySkills(_m_pNewPrototype->getPrimarySkills());
}

void THeroPrototypePropsPriSkillsPage::onOK()
{
    TArray<u32, kNumPrimarySkills> skills = _m_pPrimarySkillsDlg->getPrimarySkills();
    if (!(skills == _m_pNewPrototype->getPrimarySkills())) {
        _m_bModified = true;
        _m_pNewPrototype->setPrimarySkills(skills);
    }
}
