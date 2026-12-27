// The secondary skills page of the hero property sheets: a customize check
// over a TSecondarySkillsDlg child that shows the custom skills, or the
// hero's default ones while uncustomized.
#ifndef HOMM3_EDITOR_HEROPROPSSECSKILLSPAGE_H
#define HOMM3_EDITOR_HEROPROPSSECSKILLSPAGE_H

#include <memory>

#include "Dialogs/Dialog.h"
#include "Editor/Hero.h"
#include "Editor/resource.h"
#include "Editor/SecondarySkillsDlg.h"

class THeroPropsSecSkillsPage : public dialogs::Page {
public:
    THeroPropsSecSkillsPage(const THero* pOldHero, THero* pNewHero);
    virtual ~THeroPropsSecSkillsPage();

    bool wasModified() const { return _m_bModified; }
    // The skills shown while uncustomized (the hero's identity's).
    void setDefaultSecondarySkills(const THeroPrototype::TSecondarySkills& skills);

    enum { IDD = IDD_HERO_PROPS_SEC_SKILLS };
    dialogs::Button& _m_customizeCheck = get<dialogs::Button>(IDC_CUSTOMIZE_CHECK);

    void onInit() override;
    void onOK() override;

protected:
    void OnCustomizeCheck();

private:
    const THero* _m_pOldHero;
    THero* _m_pNewHero;
    bool _m_bModified;
    THeroPrototype::TSecondarySkills _m_defaultSkills;
    bool _m_bCustomSkills;
    THeroPrototype::TSecondarySkills _m_customSkills;
    std::unique_ptr<TSecondarySkillsDlg> _m_pSkillsDlg;
};

#endif
