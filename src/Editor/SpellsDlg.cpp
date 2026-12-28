// The spell check list. Only school spells that are not disabled by default
// are listed, in two columns, each item's data its spell.
#include "Editor/common.h"

#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/SpellsDlg.h"

TSpellsDlg::TSpellsDlg(dialogs::Dialog& parent, EGameVersion mapVersion)
    : Dialog(TSpellsDlg::IDD),
      _m_mapVersion(mapVersion)
{
    onCheck(IDC_SPELLS_LIST, &TSpellsDlg::OnCheckChangeSpellsList);
    create(parent);
}

void TSpellsDlg::setSpells(const std::bitset<kNumSpells>& spells)
{
    _m_spells = spells;
    i32 count = _m_spellsList.count();
    for (i32 index = 0; index < count; index++)
        _m_spellsList.setCheck(index, _m_spells[_m_spellsList.itemData(index)]);
}

void TSpellsDlg::enableSpells(bool bEnable)
{
    i32 count;
    i32 index;
    if (bEnable) {
        if (!_m_bEnabled) {
            _m_bEnabled = true;
            count = _m_spellsList.count();
            for (index = 0; index < count; index++)
                _m_spellsList.enableItem(index, true);
        }
    } else if (_m_bEnabled) {
        _m_bEnabled = false;
        count = _m_spellsList.count();
        for (index = 0; index < count; index++)
            _m_spellsList.enableItem(index, false);
    }
}

// Start with no spells checked and list the spells.
void TSpellsDlg::onInit()
{
    control(IDC_SPELLS_STATIC).setText(SSpellsDlgText::kSpellsStaticStr);
    _m_spells = THeroPrototype::TSpells();
    Dialog::onInit();
    // Without the frame, a pixel on either side.
    _m_spellsList.setColumnWidth((_m_spellsList.rect().width - 2) / 2);
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && akSpellTraits[spell].m_school != const_invalid_school)
            _m_spellsList.setItemData(_m_spellsList.add(akSpellTraits[spell].m_name), spell);
    }
    _m_bEnabled = true;
}

// Follow the changed check; before Shadow of Death a newly checked spell
// clears the one checked before it.
void TSpellsDlg::OnCheckChangeSpellsList()
{
    i32 curSel = _m_spellsList.selected();
    u32 spell = _m_spellsList.itemData(curSel);
    if (_m_mapVersion >= GAME_VERSION_SOD)
        _m_spells[spell] = _m_spellsList.check(curSel) != 0;
    else if (_m_spellsList.check(curSel)) {
        if (!_m_spells[spell]) {
            _m_spells[spell] = true;
            i32 count = _m_spellsList.count();
            for (i32 index = 0; index < count; index++) {
                if (index != curSel && _m_spellsList.check(index)) {
                    u32 otherSpell = _m_spellsList.itemData(index);
                    _m_spellsList.setCheck(index, 0);
                    _m_spells[otherSpell] = false;
                    return;
                }
            }
        }
    } else
        _m_spells[spell] = false;
}
