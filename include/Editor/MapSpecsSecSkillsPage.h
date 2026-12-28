// The secondary skills page of the map specifications sheet: a check list of
// the skills the map allows; at least four stay allowed.
#ifndef HOMM3_EDITOR_MAPSPECSSECSKILLSPAGE_H
#define HOMM3_EDITOR_MAPSPECSSECSKILLSPAGE_H

#include <bitset>

#include "secondaryskill.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TGameMap;

class TMapSpecsSecSkillsPage : public dialogs::Page {
public:
    enum { s_kMinNumAllowedSkills = 4 };

    TMapSpecsSecSkillsPage(const TGameMap& oldMap, TGameMap& newMap);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MAP_SPECS_SEC_SKILLS };

    void onInit() override;
    void onOK() override;

protected:
    void OnCheckChangeSecSkillsList();

private:
    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bModified;
    std::bitset<kNumSecSkills> _m_disabledSkills;

public:
    dialogs::CheckList& _m_secSkillsList = get<dialogs::CheckList>(IDC_AVAILABLE_SEC_SKILLS_LIST);
};

#endif
