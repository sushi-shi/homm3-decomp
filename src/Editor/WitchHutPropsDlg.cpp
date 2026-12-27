// The witch hut's skills dialog. onOK stores changed skills in the hut;
// unchecking the last skill checks the next one, wrapping to the top.
#include "Editor/common.h"

#include "Editor/FormattedStdString.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/WitchHutPropsDlg.h"

TWitchHutPropsDlg::TWitchHutPropsDlg(TWitchHut* pWitchHut, EGameVersion version)
    : Dialog(TWitchHutPropsDlg::IDD),
      _m_pWitchHut(pWitchHut),
      _m_version(version),
      _m_bModified(false)
{
    onCheck(IDC_POTENTIAL_SKILLS_LIST, &TWitchHutPropsDlg::OnCheckChangeSkillsList);
}

void TWitchHutPropsDlg::onInit()
{
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pWitchHut->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_POTENTIAL_SKILLS_STATIC).setText(SWitchHutPropsDlgText::kPotentialSkillsStaticStr);
    _m_bModified = false;
    _m_abPotentialSkill = _m_pWitchHut->getPotentialSkills();
    Dialog::onInit();
    for (u32 skill = 0; skill < kNumSecSkills; skill++) {
        i32 index = _m_skillsList.add(THero::s_akSecondarySkillTraits[skill].m_name);
        _m_skillsList.setItemData(index, skill);
        _m_skillsList.setCheck(index, _m_abPotentialSkill[skill]);
        if (_m_version < GAME_VERSION_AB)
            _m_skillsList.enableItem(index, false);
    }
}

void TWitchHutPropsDlg::onOK()
{
    Dialog::onOK();
    if (_m_abPotentialSkill != _m_pWitchHut->getPotentialSkills()) {
        _m_pWitchHut->setPotentialSkills(_m_abPotentialSkill);
        _m_bModified = true;
    }
}

void TWitchHutPropsDlg::OnCheckChangeSkillsList()
{
    i32 index = _m_skillsList.selected();
    u32 skill = _m_skillsList.itemData(index);
    _m_abPotentialSkill[skill] = _m_skillsList.check(index) != 0;
    if (_m_abPotentialSkill.none()) {
        i32 nextIndex = index + 1;
        if (nextIndex >= _m_skillsList.count())
            nextIndex = 0;
        _m_abPotentialSkill.set(_m_skillsList.itemData(nextIndex), true);
        _m_skillsList.setCheck(nextIndex, 1);
    }
}
