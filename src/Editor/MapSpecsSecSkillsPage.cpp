// The secondary skills page of the map specifications sheet. Before Shadow
// of Death every skill is allowed and the list is read-only. Clearing a skill
// that would leave fewer than four allowed allows the next cleared one in
// the list.
#include "Editor/common.h"

#include "Editor/GameMap.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapSpecsSecSkillsPage.h"

TMapSpecsSecSkillsPage::TMapSpecsSecSkillsPage(const TGameMap& oldMap, TGameMap& newMap)
    : Page(TMapSpecsSecSkillsPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bModified(false)
{
    setText(SMapSpecsSecSkillsPageText::kCaptionStr);
    onCheck(IDC_AVAILABLE_SEC_SKILLS_LIST, &TMapSpecsSecSkillsPage::OnCheckChangeSecSkillsList);
}

// List every skill in two columns, its item data the skill, and check the
// allowed ones.
void TMapSpecsSecSkillsPage::onInit()
{
    control(IDC_AVAILABLE_SEC_SKILLS_STATIC).setText(SMapSpecsSecSkillsPageText::kAvailableSecSkillsStaticStr);
    _m_bModified = false;
    _m_disabledSkills = _m_newMap.getDisabledSkills();
    Page::onInit();
    _m_secSkillsList.setColumnWidth(_m_secSkillsList.innerWidth() / 2);
    for (u32 skill = 0; skill < kNumSecSkills; skill++) {
        i32 index = _m_secSkillsList.add(THero::s_akSecondarySkillTraits[skill].m_name);
        _m_secSkillsList.setItemData(index, skill);
    }
    i32 count = _m_secSkillsList.count();
    i32 index;
    if (_m_newMap.getVersion() >= GAME_VERSION_SOD) {
        for (index = 0; index < count; index++) {
            if (!_m_disabledSkills[_m_secSkillsList.itemData(index)])
                _m_secSkillsList.setCheck(index, 1);
        }
    } else {
        for (index = 0; index < count; index++) {
            _m_secSkillsList.setCheck(index, 1);
            _m_secSkillsList.enableItem(index, false);
        }
    }
}

void TMapSpecsSecSkillsPage::onOK()
{
    Page::onOK();
    _m_newMap.setDisabledSkills(_m_disabledSkills);
    _m_bModified = _m_bModified || _m_newMap.getDisabledSkills() != _m_oldMap.getDisabledSkills();
}

// Follow the changed check. When too few skills would stay allowed, the
// search goes on from the cleared item, wrapping to the top, and checks the
// first cleared item it finds.
void TMapSpecsSecSkillsPage::OnCheckChangeSecSkillsList()
{
    i32 curSel = _m_secSkillsList.selected();
    u32 skill = _m_secSkillsList.itemData(curSel);
    if (_m_secSkillsList.check(curSel)) {
        _m_disabledSkills.set(skill, false);
    } else if (!_m_disabledSkills[skill]) {
        _m_disabledSkills.set(skill, true);
        if ((~_m_disabledSkills).count() < s_kMinNumAllowedSkills) {
            i32 index = curSel;
            do {
                if (++index >= _m_secSkillsList.count())
                    index = 0;
            } while (_m_secSkillsList.check(index));
            u32 otherSkill = _m_secSkillsList.itemData(index);
            _m_secSkillsList.setCheck(index, 1);
            _m_disabledSkills.set(otherSkill, false);
        }
    }
}
