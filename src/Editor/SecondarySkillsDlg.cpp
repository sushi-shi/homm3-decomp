// The eight secondary skill slots. Choosing a
// skill in a slot takes it out of the other slots' combos and gives the
// slot basic mastery; clearing it puts the old skill back in order and
// clears the mastery.
#include "Editor/common.h"

#include <algorithm>

#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/SecondarySkillsDlg.h"

static const i32 g_skillSlotControlIds[TSecondarySkillsDlg::s_kNumSlots][2] = {
    { IDC_SKILL_COMBO1, IDC_MASTERY_COMBO1 },
    { IDC_SKILL_COMBO2, IDC_MASTERY_COMBO2 },
    { IDC_SKILL_COMBO3, IDC_MASTERY_COMBO3 },
    { IDC_SKILL_COMBO4, IDC_MASTERY_COMBO4 },
    { IDC_SKILL_COMBO5, IDC_MASTERY_COMBO5 },
    { IDC_SKILL_COMBO6, IDC_MASTERY_COMBO6 },
    { IDC_SKILL_COMBO7, IDC_MASTERY_COMBO7 },
    { IDC_SKILL_COMBO8, IDC_MASTERY_COMBO8 }
};

void TSecondarySkillsDlg::OnSelChangeSkillCombo1()
{
    _onSelChangeSkillCombo(0);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo2()
{
    _onSelChangeSkillCombo(1);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo3()
{
    _onSelChangeSkillCombo(2);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo4()
{
    _onSelChangeSkillCombo(3);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo5()
{
    _onSelChangeSkillCombo(4);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo6()
{
    _onSelChangeSkillCombo(5);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo7()
{
    _onSelChangeSkillCombo(6);
}

void TSecondarySkillsDlg::OnSelChangeSkillCombo8()
{
    _onSelChangeSkillCombo(7);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo1()
{
    _onSelChangeMasteryCombo(0);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo2()
{
    _onSelChangeMasteryCombo(1);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo3()
{
    _onSelChangeMasteryCombo(2);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo4()
{
    _onSelChangeMasteryCombo(3);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo5()
{
    _onSelChangeMasteryCombo(4);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo6()
{
    _onSelChangeMasteryCombo(5);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo7()
{
    _onSelChangeMasteryCombo(6);
}

void TSecondarySkillsDlg::OnSelChangeMasteryCombo8()
{
    _onSelChangeMasteryCombo(7);
}

TSecondarySkillsDlg::TSecondarySkillsDlg(dialogs::Dialog& parent)
    : Dialog(TSecondarySkillsDlg::IDD)
{
    for (u32 slot = 0; slot < s_kNumSlots; slot++)
        _m_aSlotControls.push_back({ get<dialogs::Combo>(g_skillSlotControlIds[slot][0]),
                                     get<dialogs::Combo>(g_skillSlotControlIds[slot][1]) });
    onSelect(IDC_SKILL_COMBO1, &TSecondarySkillsDlg::OnSelChangeSkillCombo1);
    onSelect(IDC_SKILL_COMBO2, &TSecondarySkillsDlg::OnSelChangeSkillCombo2);
    onSelect(IDC_SKILL_COMBO3, &TSecondarySkillsDlg::OnSelChangeSkillCombo3);
    onSelect(IDC_SKILL_COMBO4, &TSecondarySkillsDlg::OnSelChangeSkillCombo4);
    onSelect(IDC_SKILL_COMBO5, &TSecondarySkillsDlg::OnSelChangeSkillCombo5);
    onSelect(IDC_SKILL_COMBO6, &TSecondarySkillsDlg::OnSelChangeSkillCombo6);
    onSelect(IDC_SKILL_COMBO7, &TSecondarySkillsDlg::OnSelChangeSkillCombo7);
    onSelect(IDC_SKILL_COMBO8, &TSecondarySkillsDlg::OnSelChangeSkillCombo8);
    onSelect(IDC_MASTERY_COMBO1, &TSecondarySkillsDlg::OnSelChangeMasteryCombo1);
    onSelect(IDC_MASTERY_COMBO2, &TSecondarySkillsDlg::OnSelChangeMasteryCombo2);
    onSelect(IDC_MASTERY_COMBO3, &TSecondarySkillsDlg::OnSelChangeMasteryCombo3);
    onSelect(IDC_MASTERY_COMBO4, &TSecondarySkillsDlg::OnSelChangeMasteryCombo4);
    onSelect(IDC_MASTERY_COMBO5, &TSecondarySkillsDlg::OnSelChangeMasteryCombo5);
    onSelect(IDC_MASTERY_COMBO6, &TSecondarySkillsDlg::OnSelChangeMasteryCombo6);
    onSelect(IDC_MASTERY_COMBO7, &TSecondarySkillsDlg::OnSelChangeMasteryCombo7);
    onSelect(IDC_MASTERY_COMBO8, &TSecondarySkillsDlg::OnSelChangeMasteryCombo8);
    create(parent);
}

void TSecondarySkillsDlg::setSecondarySkills(const THeroPrototype::TSecondarySkills& skills)
{
    u32 slot;
    for (slot = 0; slot < s_kNumSlots; slot++) {
        if (_m_aSlots[slot].m_skill != eSecSkillNone) {
            _m_aSlotControls[slot].m_skillCombo.select(_findSkillIndex(slot, eSecSkillNone));
            _onSelChangeSkillCombo(slot);
        }
    }
    slot = 0;
    for (THeroPrototype::TSecondarySkills::const_iterator it = skills.begin(); it != skills.end(); ++it)
        _setSlot(slot++, _TSlot(it->first, it->second));
}

THeroPrototype::TSecondarySkills TSecondarySkillsDlg::getSecondarySkills() const
{
    THeroPrototype::TSecondarySkills skills;
    for (u32 slot = 0; slot < s_kNumSlots; slot++) {
        if (_m_aSlots[slot].m_skill != eSecSkillNone)
            skills.insert(THeroPrototype::TSecondarySkills::value_type(TSecondarySkill(_m_aSlots[slot].m_skill),
                                                                        _m_aSlots[slot].m_mastery));
    }
    return skills;
}

void TSecondarySkillsDlg::_onSelChangeSkillCombo(u32 slot)
{
    i32 index;
    i32 oldSkill = _m_aSlots[slot].m_skill;
    dialogs::Combo& skillCombo = _m_aSlotControls[slot].m_skillCombo;
    dialogs::Combo& masteryCombo = _m_aSlotControls[slot].m_masteryCombo;
    i32 newSkill = skillCombo.itemData(skillCombo.selected());
    if (newSkill == oldSkill)
        return;
    _m_aSlots[slot].m_skill = newSkill;
    if (oldSkill == eSecSkillNone) {
        if (isEnabled())
            masteryCombo.enable();
        index = 0;
        while (masteryCombo.itemData(index) != eMasteryBasic)
            index++;
        masteryCombo.select(index);
        _m_aSlots[slot].m_mastery = eMasteryBasic;
    } else {
        for (u32 otherSlot = 0; otherSlot < s_kNumSlots; otherSlot++) {
            if (otherSlot != slot) {
                dialogs::Combo& otherSkillCombo = _m_aSlotControls[otherSlot].m_skillCombo;
                i32 count = otherSkillCombo.count();
                for (index = 0; index < count && i32(otherSkillCombo.itemData(index)) <= oldSkill; index++)
                    ;
                otherSkillCombo.insert(index, THero::s_akSecondarySkillTraits[oldSkill].m_name);
                otherSkillCombo.setItemData(index, oldSkill);
            }
        }
    }
    if (newSkill == eSecSkillNone) {
        _m_aSlots[slot].m_mastery = eMasteryNone;
        masteryCombo.select(-1);
        masteryCombo.enable(false);
    } else {
        for (u32 otherSlot = 0; otherSlot < s_kNumSlots; otherSlot++) {
            if (otherSlot != slot)
                _m_aSlotControls[otherSlot].m_skillCombo.removeItem(_findSkillIndex(otherSlot, newSkill));
        }
    }
}

void TSecondarySkillsDlg::_onSelChangeMasteryCombo(u32 slot)
{
    dialogs::Combo& masteryCombo = _m_aSlotControls[slot].m_masteryCombo;
    _m_aSlots[slot].m_mastery = TSkillMastery(masteryCombo.itemData(masteryCombo.selected()));
}

void TSecondarySkillsDlg::_setSlot(u32 slot, const _TSlot& newSlot)
{
    if (newSlot.m_skill != _m_aSlots[slot].m_skill) {
        _m_aSlotControls[slot].m_skillCombo.select(_findSkillIndex(slot, newSlot.m_skill));
        _onSelChangeSkillCombo(slot);
    }
    if (newSlot.m_mastery != _m_aSlots[slot].m_mastery) {
        dialogs::Combo& masteryCombo = _m_aSlotControls[slot].m_masteryCombo;
        i32 index = 0;
        while (masteryCombo.itemData(index) != newSlot.m_mastery)
            index++;
        masteryCombo.select(index);
        _onSelChangeMasteryCombo(slot);
    }
}

i32 TSecondarySkillsDlg::_findSkillIndex(u32 slot, i32 skill)
{
    dialogs::Combo& skillCombo = _m_aSlotControls[slot].m_skillCombo;
    i32 index = 0;
    while (i32(skillCombo.itemData(index)) != skill)
        index++;
    return index;
}

void TSecondarySkillsDlg::onInit()
{
    control(IDC_TYPE_STATIC).setText(SHeroPropsSecSkillsPageText::kTypeStaticStr);
    control(IDC_MASTERY_STATIC).setText(SHeroPropsSecSkillsPageText::kMasteryStaticStr);
    control(IDC_SLOT1_SKILL_STATIC).setText(TFormattedStdString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 1));
    control(IDC_SLOT2_SKILL_STATIC).setText(TFormattedStdString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 2));
    control(IDC_SLOT3_SKILL_STATIC).setText(TFormattedStdString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 3));
    control(IDC_SLOT4_SKILL_STATIC).setText(TFormattedStdString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 4));
    control(IDC_SLOT5_SKILL_STATIC).setText(TFormattedStdString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 5));
    control(IDC_SLOT6_SKILL_STATIC).setText(TFormattedStdString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 6));
    control(IDC_SLOT7_SKILL_STATIC).setText(TFormattedStdString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 7));
    control(IDC_SLOT8_SKILL_STATIC).setText(TFormattedStdString(SHeroPropsSecSkillsPageText::kSkillStaticFmtStr, 8));
    std::fill(_m_aSlots.begin(), _m_aSlots.end(), _TSlot());
    Dialog::onInit();
    for (u32 slot = 0; slot < s_kNumSlots; slot++) {
        _TSlotControls& controls = _m_aSlotControls[slot];
        i32 index = controls.m_skillCombo.add(kSelNoneStr);
        controls.m_skillCombo.setItemData(index, eSecSkillNone);
        for (i32 skill = 0; skill < kNumSecSkills; skill++) {
            index = controls.m_skillCombo.add(THero::s_akSecondarySkillTraits[skill].m_name);
            controls.m_skillCombo.setItemData(index, skill);
        }
        dialogs::Combo& masteryCombo = controls.m_masteryCombo;
        for (i32 mastery = eMasteryBasic; mastery < eMasteryBasic + kNumMasteries; mastery++) {
            index = masteryCombo.add(THero::s_akSkillMasteryTraits[mastery - eMasteryBasic].m_name);
            masteryCombo.setItemData(index, mastery);
        }
        controls.m_skillCombo.select(_findSkillIndex(slot, eSecSkillNone));
        masteryCombo.select(-1);
        masteryCombo.enable(false);
    }
}

void TSecondarySkillsDlg::onEnable(bool bEnable)
{
    u32 slot;
    if (bEnable) {
        for (slot = 0; slot < s_kNumSlots; slot++) {
            _m_aSlotControls[slot].m_skillCombo.enable();
            if (_m_aSlots[slot].m_skill != eSecSkillNone)
                _m_aSlotControls[slot].m_masteryCombo.enable();
        }
    } else {
        for (slot = 0; slot < s_kNumSlots; slot++) {
            _m_aSlotControls[slot].m_skillCombo.enable(false);
            _m_aSlotControls[slot].m_masteryCombo.enable(false);
        }
    }
}
