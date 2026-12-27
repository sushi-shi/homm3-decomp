// The primary skills page of the hero property sheets: a customize check
// over a TPrimarySkillsDlg panel that shows the custom skills, or the
// hero's default ones while uncustomized. Before Shadow of Death a map
// keeps no custom primary skills.
#ifndef HOMM3_EDITOR_HEROPROPSPRISKILLSPAGE_H
#define HOMM3_EDITOR_HEROPROPSPRISKILLSPAGE_H

#include <memory>

#include "fixed_ints.h"
#include "gameversion.h"
#include "primaryskill.h"
#include "Dialogs/Dialog.h"
#include "Editor/Hero.h"
#include "Editor/PrimarySkillsDlg.h"
#include "Editor/resource.h"

class THero;

class THeroPropsPriSkillsPage : public dialogs::Page {
public:
    THeroPropsPriSkillsPage(const THero* pOldHero, THero* pNewHero, EGameVersion mapVersion);
    virtual ~THeroPropsPriSkillsPage();

    bool wasModified() const { return _m_bModified; }
    // The skills shown while uncustomized (the hero's identity's).
    void setDefaultPrimarySkills(const TArray<u32, kNumPrimarySkills>& skills);

    enum { IDD = IDD_HERO_PROPS_PRI_SKILLS };
    dialogs::Button& _m_customizeCheck = get<dialogs::Button>(IDC_CUSTOMIZE_CHECK);

    void onInit() override;
    void onOK() override;

protected:
    void OnCustomizeCheck();

private:
    const THero* _m_pOldHero;
    THero* _m_pNewHero;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    bool _m_bCustomSkills;
    THeroPrototype::TPrimarySkills _m_defaultSkills;
    THeroPrototype::TPrimarySkills _m_customSkills;
    std::unique_ptr<TPrimarySkillsDlg> _m_pSkillsDlg;
};

#endif
