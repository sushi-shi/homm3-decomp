// The scholar's reward dialog: a random reward, a primary skill, a secondary
// skill or a spell, each kind with its combo. The reward radio's data is the
// reward type plus one, random being first.
#ifndef HOMM3_EDITOR_SCHOLARPROPSDLG_H
#define HOMM3_EDITOR_SCHOLARPROPSDLG_H

#include "fixed_ints.h"
#include "armygrp.h"
#include "primaryskill.h"
#include "secondaryskill.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TScholar;

class TScholarPropsDlg : public dialogs::Dialog {
public:
    explicit TScholarPropsDlg(TScholar* pScholar);

    i32 run() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SCHOLAR_PROPS };
    dialogs::Combo& _m_spellCombo = get<dialogs::Combo>(IDC_SPELL_REWARD_COMBO);
    dialogs::Combo& _m_secondarySkillCombo = get<dialogs::Combo>(IDC_SEC_SKILL_REWARD_COMBO);
    dialogs::Combo& _m_primarySkillCombo = get<dialogs::Combo>(IDC_PRI_SKILL_REWARD_COMBO);
    i32 _m_rewardChoice;

protected:
    void onInit() override;
    void onOK() override;
    void OnRewardRadio();

private:
    TScholar* _m_pScholar;
    bool _m_bModified;
    TPrimarySkill _m_primarySkill;
    TSecondarySkill _m_secondarySkill;
    SpellID _m_spell;
};

#endif
