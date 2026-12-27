// The general page of the spell scroll property sheet. It shares the
// artifact general page's texts; a Restoration of Erathia map keeps 300
// characters of the message.
#include "Editor/common.h"

#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/SpellScrollPropsGeneralPage.h"
#include "Editor/StringUtil.h"

TSpellScrollPropsGeneralPage::TSpellScrollPropsGeneralPage(TSpellScroll* pSpellScroll, EGameVersion mapVersion)
    : Page(TSpellScrollPropsGeneralPage::IDD),
      _m_pSpellScroll(pSpellScroll),
      _m_mapVersion(mapVersion),
      _m_spell(eSpellNone),
      _m_bModified(false)
{
    setText(kGeneralPageCaptionStr);
    bindText(IDC_ARTIFACT_TYPE_STATIC, _m_typeName);
    bindText(IDC_MESSAGE_EDIT, _m_message);
}

// Load the scroll into the controls and list the school spells that are not
// disabled by default, each item's data its spell; select the scroll's.
void TSpellScrollPropsGeneralPage::onInit()
{
    control(IDC_TYPE_STATIC).setText(SArtifactPropsGeneralPageText::kTypeStaticStr);
    control(IDC_MESSAGE_STATIC).setText(SArtifactPropsGeneralPageText::kMessageStaticStr);
    control(IDC_NOTE_STATIC).setText(SArtifactPropsGeneralPageText::kNoteStaticStr);
    control(IDC_SPELL_STATIC).setText(SArtifactPropsGeneralPageText::kSpellStaticStr);
    _m_bModified = false;
    _m_typeName = _m_pSpellScroll->getTypeName();
    _m_message = _m_pSpellScroll->getMessage();
    replaceAll(_m_message, "\n", "\r\n");
    _m_spell = _m_pSpellScroll->getSpell();
    Page::onInit();
    if (_m_mapVersion == GAME_VERSION_ROE)
        _m_messageEdit.setLimit(TTreasure::s_kMaxMessageLen);
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        if (!(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && akSpellTraits[spell].m_school != const_invalid_school)
            _m_spellCombo.setItemData(_m_spellCombo.add(akSpellTraits[spell].m_name), spell);
    }
    _m_spellCombo.select(_m_spellCombo.itemWith(_m_spell));
}

// A spell that is not on the list, which only another program gives a
// scroll, stays.
void TSpellScrollPropsGeneralPage::onOK()
{
    Page::onOK();
    replaceAll(_m_message, "\r\n", "\n");
    if (_m_spellCombo.selected() != -1)
        _m_spell = SpellID(_m_spellCombo.itemData(_m_spellCombo.selected()));
    _m_bModified = _m_bModified || _m_message != _m_pSpellScroll->getMessage()
                   || _m_spell != _m_pSpellScroll->getSpell();
}
