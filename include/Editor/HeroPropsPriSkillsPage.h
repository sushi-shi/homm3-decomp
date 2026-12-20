// The primary skills page of the hero property sheets: a customize check
// over a TPrimarySkillsDlg child that shows the custom skills, or the
// hero's default ones while uncustomized. Before Shadow of Death a map
// keeps no custom primary skills.
//
// Evidence: GOG only; Loki's port has no counterpart. The check is at
// 0x8c, then the original and edited heroes, the map's version, the
// modified and custom flags, the default and custom skills and the dialog
// (0x100 bytes, the size the sheets allocate).
#ifndef HOMM3_EDITOR_HEROPROPSPRISKILLSPAGE_H
#define HOMM3_EDITOR_HEROPROPSPRISKILLSPAGE_H

#include <memory>

#include "gameversion.h"
#include "primaryskill.h"
#include "Editor/Hero.h"
#include "Editor/PrimarySkillsDlg.h"
#include "Editor/resource.h"

class THero;

class THeroPropsPriSkillsPage : public CPropertyPage {
public:
    THeroPropsPriSkillsPage(const THero* pOldHero, THero* pNewHero, EGameVersion mapVersion);
    virtual ~THeroPropsPriSkillsPage();

    bool wasModified() const { return _m_bModified; }
    // The skills shown while uncustomized (the hero's identity's).
    void setDefaultPrimarySkills(const TArray<unsigned int, kNumPrimarySkills>& skills);

    enum { IDD = IDD_HERO_PROPS_PRI_SKILLS };
    CButton _m_customizeCheck;

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    afx_msg void OnCustomizeCheck();
    DECLARE_MESSAGE_MAP()

private:
    const THero* _m_pOldHero;
    THero* _m_pNewHero;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    bool _m_bCustomSkills;
    THeroPrototype::TPrimarySkills _m_defaultSkills;
    THeroPrototype::TPrimarySkills _m_customSkills;
    std::auto_ptr<TPrimarySkillsDlg> _m_pSkillsDlg;
};

#endif  /* HOMM3_EDITOR_HEROPROPSPRISKILLSPAGE_H */
