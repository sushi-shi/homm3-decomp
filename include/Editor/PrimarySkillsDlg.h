// The four primary skill edits, a panel of the hero primary skills
// page; each skill runs 0..s_kMaxSkill. Disabling the dialog disables its
// edits and spins.
#ifndef HOMM3_EDITOR_PRIMARYSKILLSDLG_H
#define HOMM3_EDITOR_PRIMARYSKILLSDLG_H

#include <vector>

#include "fixed_ints.h"
#include "primaryskill.h"
#include "Dialogs/Dialog.h"
#include "Editor/Array.h"
#include "Editor/resource.h"

class TPrimarySkillsDlg : public dialogs::Dialog {
public:
    enum { s_kMaxSkill = kMaxPrimarySkillLevel };

    // Makes itself a panel of the parent.
    explicit TPrimarySkillsDlg(dialogs::Dialog& parent);

    void setPrimarySkills(const TArray<u32, kNumPrimarySkills>& skills);
    TArray<u32, kNumPrimarySkills> getPrimarySkills() const;

    enum { IDD = IDD_PRIMARY_SKILLS };

protected:
    void onInit() override;
    void onEnable(bool bEnable) override;
    void OnKillFocusAttackEdit();
    void OnKillFocusDefenseEdit();
    void OnKillFocusSpellPowerEdit();
    void OnKillFocusKnowledgeEdit();

private:
    // One skill's edit and spin.
    struct _TSkillControls {
        dialogs::Edit& m_edit;
        dialogs::Spin& m_spin;
    };

    void _onKillFocusSkillEdit(u32 skill);

    std::vector<_TSkillControls> _m_aSkillControls;
};

#endif
