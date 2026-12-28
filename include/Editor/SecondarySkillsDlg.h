// The eight secondary skill slots, a panel of the hero secondary skills page.
// Each slot is a skill combo (none, then the skills no other slot holds) and
// a mastery combo, which a slot without a skill disables.
#ifndef HOMM3_EDITOR_SECONDARYSKILLSDLG_H
#define HOMM3_EDITOR_SECONDARYSKILLSDLG_H

#include <vector>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/Array.h"
#include "Editor/Hero.h"
#include "Editor/resource.h"

class TSecondarySkillsDlg : public dialogs::Dialog {
public:
    enum { s_kNumSlots = kNumSecSkillsPerHero };

    // Makes itself a panel of the parent.
    explicit TSecondarySkillsDlg(dialogs::Dialog& parent);

    void setSecondarySkills(const THeroPrototype::TSecondarySkills& skills);
    THeroPrototype::TSecondarySkills getSecondarySkills() const;

    enum { IDD = IDD_SECONDARY_SKILLS };

protected:
    void onInit() override;
    void onEnable(bool bEnable) override;
    void OnSelChangeSkillCombo1();
    void OnSelChangeSkillCombo2();
    void OnSelChangeSkillCombo3();
    void OnSelChangeSkillCombo4();
    void OnSelChangeSkillCombo5();
    void OnSelChangeSkillCombo6();
    void OnSelChangeSkillCombo7();
    void OnSelChangeSkillCombo8();
    void OnSelChangeMasteryCombo1();
    void OnSelChangeMasteryCombo2();
    void OnSelChangeMasteryCombo3();
    void OnSelChangeMasteryCombo4();
    void OnSelChangeMasteryCombo5();
    void OnSelChangeMasteryCombo6();
    void OnSelChangeMasteryCombo7();
    void OnSelChangeMasteryCombo8();

private:
    // One slot's combos.
    struct _TSlotControls {
        dialogs::Combo& m_skillCombo;
        dialogs::Combo& m_masteryCombo;
    };

    // One slot's skill (none: -1) and mastery.
    struct _TSlot {
        _TSlot() : m_skill(eSecSkillNone), m_mastery(eMasteryNone) {}
        _TSlot(i32 skill, TSkillMastery mastery) : m_skill(skill), m_mastery(mastery) {}

        i32 m_skill;
        TSkillMastery m_mastery;
    };

    void _onSelChangeSkillCombo(u32 slot);
    void _onSelChangeMasteryCombo(u32 slot);
    void _setSlot(u32 slot, const _TSlot& newSlot);
    i32 _findSkillIndex(u32 slot, i32 skill);

    std::vector<_TSlotControls> _m_aSlotControls;
    TArray<_TSlot, s_kNumSlots> _m_aSlots;
};

#endif
