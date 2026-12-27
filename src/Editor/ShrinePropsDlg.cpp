// The shrine's spell dialog. The list offers the spells of the shrine's
// level that belong to a school and are not disabled by default; run()
// stores the spell when OK changed it, and a double click on the list is an
// OK.
#include "Editor/common.h"

#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/ShrinePropsDlg.h"

TShrinePropsDlg::TShrinePropsDlg(TShrine* pShrine)
    : Dialog(TShrinePropsDlg::IDD),
      _m_pShrine(pShrine),
      _m_bModified(false),
      _m_spell(eSpellNone)
{
    _m_spellChoice = -1;
    bindRadio(IDC_RANDOM_SPELL_RADIO, _m_spellChoice);
    onClick(IDC_CUSTOM_SPELL_RADIO, &TShrinePropsDlg::OnCustomSpellRadio);
    onClick(IDC_RANDOM_SPELL_RADIO, &TShrinePropsDlg::OnRandomSpellRadio);
    onDoubleClick(IDC_SPELL_LIST, &TShrinePropsDlg::OnDblclkSpellList);
}

i32 TShrinePropsDlg::run()
{
    i32 result = Dialog::run();
    if (_m_bModified)
        _m_pShrine->setSpell(_m_spell);
    return result;
}

// Name the controls, put the shrine's level into the group box's format,
// list the level's spells (each item's data its spell) and select and
// scroll to the shrine's; a random spell disables the list.
void TShrinePropsDlg::onInit()
{
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pShrine->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_RANDOM_SPELL_RADIO).setText(SShrinePropsDlgText::kRandomSpellRadioStr);
    control(IDC_CUSTOM_SPELL_RADIO).setText(SShrinePropsDlgText::kCustomSpellRadioStr);
    _m_bModified = false;
    _m_spell = _m_pShrine->getSpell();
    _m_spellChoice = _m_spell != eSpellNone;
    Dialog::onInit();
    i32 level = _m_pShrine->getSpellLevel();
    _m_spellGroup.setText(TFormattedStdString(SShrinePropsDlgText::kSpellStaticFmtStr, level));
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && akSpellTraits[spell].m_school != const_invalid_school
            && akSpellTraits[spell].m_level == level)
            _m_spellList.setItemData(_m_spellList.add(akSpellTraits[spell].m_name), spell);
    }
    if (_m_spellChoice) {
        i32 index = 0;
        while (_m_spellList.itemData(index) != _m_spell)
            index++;
        _m_spellList.select(index);
        _m_spellList.setTop(index);
    } else {
        _m_spellList.enable(false);
    }
}

void TShrinePropsDlg::onOK()
{
    Dialog::onOK();
    if (_m_spellChoice)
        _m_spell = SpellID(_m_spellList.itemData(_m_spellList.selected()));
    else
        _m_spell = eSpellNone;
    _m_bModified = _m_bModified || _m_spell != _m_pShrine->getSpell();
}

// A chosen spell starts at the first listed one.
void TShrinePropsDlg::OnCustomSpellRadio()
{
    if (!_m_spellChoice) {
        _m_spellChoice = 1;
        _m_spellList.enable();
        _m_spellList.select(0);
    }
}

void TShrinePropsDlg::OnRandomSpellRadio()
{
    if (_m_spellChoice) {
        _m_spellChoice = 0;
        _m_spellList.select(-1);
        _m_spellList.setTop(0);
        _m_spellList.enable(false);
    }
}

void TShrinePropsDlg::OnDblclkSpellList()
{
    onOK();
}
