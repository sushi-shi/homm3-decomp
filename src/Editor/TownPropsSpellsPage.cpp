// The spells page of the town property sheet. A guild level holds a fixed
// number of spells, so once that many must appear the other spells of the
// level cannot be made obligatory. Before Armageddon's Blade no spell can be
// made obligatory, and a spell the town type never offers cannot be allowed.
#include "Editor/common.h"

#include "Editor/GameMap.h"
#include "Editor/MapEditorText.h"
#include "Editor/Town.h"
#include "Editor/TownPropsSpellsPage.h"

TTownPropsSpellsPage::TTownPropsSpellsPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID)
    : Page(TTownPropsSpellsPage::IDD),
      _m_oldMap(oldMap),
      _m_newMap(newMap),
      _m_bSecondLayer(bSecondLayer),
      _m_objectID(objID),
      _m_pOldTown(_getOldTown()),
      _m_bModified(false),
      _m_aNumObligatorySpells()
{
    setText(kSpellsPageCaptionStr);
    onSelect(IDC_SPELL_LEVEL_COMBO, &TTownPropsSpellsPage::OnSelChangeLevelCombo);
    onCheck(IDC_OBLIGATORY_SPELLS_LIST, &TTownPropsSpellsPage::OnCheckChangeObligatorySpellsList);
    onCheck(IDC_DISABLED_SPELLS_LIST, &TTownPropsSpellsPage::OnCheckChangeDisabledSpellsList);
}

// List the level's school spells that are not disabled by default in both
// lists, each item's data its spell: checked in the first when obligatory,
// checked in the second when allowed. A random town may get any of them.
void TTownPropsSpellsPage::_fillSpellLists(i32 level)
{
    TTown* pNewTown = _getNewTown();
    TTownType townType = pNewTown->getTownType();
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        const TSpellTraits& traits = akSpellTraits[spell];
        if (!(traits.m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) && traits.m_school != const_invalid_school && traits.m_level - 1 == level) {
            i32 index = _m_obligatorySpellsList.add(traits.m_name);
            _m_obligatorySpellsList.setItemData(index, spell);
            if (_m_newMap.getVersion() >= GAME_VERSION_AB) {
                if (_m_obligatorySpells[spell])
                    _m_obligatorySpellsList.setCheck(index, 1);
                else {
                    _m_obligatorySpellsList.setCheck(index, 0);
                    if (_m_aNumObligatorySpells[level] == g_spellsPerGuildLevel[level])
                        _m_obligatorySpellsList.enableItem(index, false);
                }
            } else
                _m_obligatorySpellsList.enableItem(index, false);
            index = _m_disabledSpellsList.add(traits.m_name);
            _m_disabledSpellsList.setItemData(index, spell);
            if (townType < kNumTownTypes && traits.m_townGetsItChance[townType] <= 0) {
                _m_disabledSpellsList.setCheck(index, 0);
                _m_disabledSpellsList.enableItem(index, false);
            } else
                _m_disabledSpellsList.setCheck(index, _m_disabledSpells[spell] ? 0 : 1);
        }
    }
}

const TTown* TTownPropsSpellsPage::_getOldTown() const
{
    const TGameMap::TLayer& layer = _m_oldMap.getLayer(_m_bSecondLayer);
    return dynamic_cast<const TTown*>(layer.getPObject(_m_objectID));
}

TTown* TTownPropsSpellsPage::_getNewTown()
{
    TGameMap::TLayer* pLayer = _m_newMap.getPLayer(_m_bSecondLayer);
    return dynamic_cast<TTown*>(pLayer->getPObject(_m_objectID));
}

// Load the spell masks, count the obligatory spells of each level and list
// the levels the town type's guild has, showing the first.
void TTownPropsSpellsPage::onInit()
{
    control(IDC_SPELL_LEVEL_STATIC).setText(STownPropsSpellsPageText::kSpellLevelStaticStr);
    control(IDC_OBLIGATORY_SPELLS_STATIC).setText(STownPropsSpellsPageText::kMustAppearStaticStr);
    control(IDC_DISABLED_SPELLS_STATIC).setText(STownPropsSpellsPageText::kMayAppearStaticStr);
    _m_bModified = false;
    TTown* pNewTown = _getNewTown();
    const TTown::TTypeTraits& typeTraits = pNewTown->getTownTypeTraits();
    _m_obligatorySpells = pNewTown->getObligatorySpellsMask();
    _m_disabledSpells = pNewTown->getDisabledSpellsMask();
    u32 level;
    for (level = 0; level < s_kNumSpellLevels; level++)
        _m_aNumObligatorySpells[level] = 0;
    for (u32 spell = 0; spell < kNumSpells; spell++) {
        if (_m_obligatorySpells[spell]) {
            i32 spellLevel = akSpellTraits[spell].m_level - 1;
            ++_m_aNumObligatorySpells[spellLevel];
        }
    }
    Page::onInit();
    for (level = 0; level < s_kNumSpellLevels; level++) {
        if (typeTraits.hasMageGuildLevel(level)) {
            i32 index = _m_levelCombo.add(utf8::Text::number(level + 1));
            _m_levelCombo.setItemData(index, level);
        }
    }
    _m_levelCombo.select(0);
    _fillSpellLists(_m_levelCombo.itemData(0));
}

void TTownPropsSpellsPage::onOK()
{
    Page::onOK();
    TTown* pNewTown = _getNewTown();
    pNewTown->setObligatorySpellsMask(_m_obligatorySpells);
    pNewTown->setDisabledSpellsMask(_m_disabledSpells);
    _m_bModified = _m_bModified || pNewTown->getObligatorySpellsMask() != _m_pOldTown->getObligatorySpellsMask()
                   || pNewTown->getDisabledSpellsMask() != _m_pOldTown->getDisabledSpellsMask();
}

void TTownPropsSpellsPage::OnSelChangeLevelCombo()
{
    _m_obligatorySpellsList.clear();
    _m_disabledSpellsList.clear();
    _fillSpellLists(_m_levelCombo.itemData(_m_levelCombo.selected()));
}

// Follow the changed check; reaching the level's spell count disables the
// other unchecked spells, and dropping below it enables them again.
void TTownPropsSpellsPage::OnCheckChangeObligatorySpellsList()
{
    i32 curSel = _m_obligatorySpellsList.selected();
    u32 spell = _m_obligatorySpellsList.itemData(curSel);
    i32 level = akSpellTraits[spell].m_level - 1;
    bool bWasObligatory = _m_obligatorySpells[spell];
    bool bObligatory = _m_obligatorySpellsList.check(curSel) != 0;
    _m_obligatorySpells.set(spell, bObligatory);
    if (bObligatory) {
        if (!bWasObligatory && ++_m_aNumObligatorySpells[level] == g_spellsPerGuildLevel[level]) {
            i32 count = _m_obligatorySpellsList.count();
            for (i32 index = 0; index < count; index++) {
                if (index != curSel && !_m_obligatorySpells[_m_obligatorySpellsList.itemData(index)])
                    _m_obligatorySpellsList.enableItem(index, false);
            }
        }
    } else if (bWasObligatory && _m_aNumObligatorySpells[level]-- == g_spellsPerGuildLevel[level]) {
        i32 count = _m_obligatorySpellsList.count();
        for (i32 index = 0; index < count; index++) {
            if (index != curSel && !_m_obligatorySpells[_m_obligatorySpellsList.itemData(index)])
                _m_obligatorySpellsList.enableItem(index, true);
        }
    }
}

void TTownPropsSpellsPage::OnCheckChangeDisabledSpellsList()
{
    i32 curSel = _m_disabledSpellsList.selected();
    u32 spell = _m_disabledSpellsList.itemData(curSel);
    _m_disabledSpells[spell] = !_m_disabledSpellsList.check(curSel);
}
