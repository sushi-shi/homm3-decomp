// The spells page of the map specifications sheet. Only school spells that
// are not disabled by default are listed; before Shadow of Death every spell
// is allowed and the list is read-only. Clearing a level's last allowed spell
// allows the next one of that level in the list.
#include "Editor/common.h"

#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapSpecsSpellsPage.h"

TMapSpecsSpellsPage::TMapSpecsSpellsPage(const TGameMap& oldMap, TGameMap& newMap)
    : Page(TMapSpecsSpellsPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bModified(false)
{
    setText(SMapSpecsSpellsPageText::kCaptionStr);
    onCheck(IDC_AVAILABLE_SPELLS_LIST, &TMapSpecsSpellsPage::OnCheckChangeSpellsList);
}

// List the spells in two columns, each item's data its spell, check the
// allowed ones and count them per level.
void TMapSpecsSpellsPage::onInit()
{
    control(IDC_AVAILABLE_SPELLS_STATIC).setText(SMapSpecsSpellsPageText::kAvailableSpellsStaticStr);
    _m_bModified = false;
    _m_disabledSpells = _m_newMap.getDisabledSpells();
    for (u32 level = 0; level < s_kNumSpellLevels; level++)
        _m_aNumAllowedSpells[level] = 0;
    Page::onInit();
    _m_spellsList.setColumnWidth(_m_spellsList.innerWidth() / 2);
    i32 index;
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && akSpellTraits[spell].m_school != const_invalid_school) {
            index = _m_spellsList.add(akSpellTraits[spell].m_name);
            _m_spellsList.setItemData(index, spell);
        }
    }
    if (_m_newMap.getVersion() >= GAME_VERSION_SOD) {
        i32 count = _m_spellsList.count();
        for (index = 0; index < count; index++) {
            u32 spell = _m_spellsList.itemData(index);
            if (!_m_disabledSpells[spell]) {
                _m_spellsList.setCheck(index, 1);
                ++_m_aNumAllowedSpells[akSpellTraits[spell].m_level - 1];
            }
        }
    } else {
        i32 count = _m_spellsList.count();
        for (index = 0; index < count; index++) {
            _m_spellsList.setCheck(index, 1);
            _m_spellsList.enableItem(index, false);
        }
    }
}

void TMapSpecsSpellsPage::onOK()
{
    Page::onOK();
    _m_newMap.setDisabledSpells(_m_disabledSpells);
    _m_bModified = _m_bModified || _m_newMap.getDisabledSpells() != _m_oldMap.getDisabledSpells();
}

// Follow the changed check. Clearing a level's last allowed spell goes on
// from the cleared item, wrapping to the top, to the next spell of that level
// (the cleared spell itself when it is the level's only one) and allows it.
void TMapSpecsSpellsPage::OnCheckChangeSpellsList()
{
    i32 curSel = _m_spellsList.selected();
    u32 spell = _m_spellsList.itemData(curSel);
    if (_m_spellsList.check(curSel)) {
        if (_m_disabledSpells[spell]) {
            _m_disabledSpells.set(spell, false);
            ++_m_aNumAllowedSpells[akSpellTraits[spell].m_level - 1];
        }
    } else if (!_m_disabledSpells[spell]) {
        _m_disabledSpells.set(spell, true);
        i32 level = akSpellTraits[spell].m_level;
        if (--_m_aNumAllowedSpells[level - 1] == 0) {
            i32 count = _m_spellsList.count();
            i32 index = curSel;
            u32 otherSpell;
            do {
                if (++index >= count)
                    index = 0;
                otherSpell = _m_spellsList.itemData(index);
            } while (akSpellTraits[otherSpell].m_level != level);
            _m_spellsList.setCheck(index, 1);
            _m_disabledSpells.set(otherSpell, false);
            ++_m_aNumAllowedSpells[level - 1];
        }
    }
}
