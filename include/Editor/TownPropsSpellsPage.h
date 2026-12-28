// The spells page of the town property sheet: for one mage guild level, the
// spells that must appear in the guild and those that may.
#ifndef HOMM3_EDITOR_TOWNPROPSSPELLSPAGE_H
#define HOMM3_EDITOR_TOWNPROPSSPELLSPAGE_H

#include <bitset>

#include "fixed_ints.h"
#include "armygrp.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TGameMap;
class TTown;

class TTownPropsSpellsPage : public dialogs::Page {
public:
    enum { s_kNumSpellLevels = MAGE_GUILD_LEVELS };

    TTownPropsSpellsPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_TOWN_PROPS_SPELLS };
    dialogs::Combo& _m_levelCombo = get<dialogs::Combo>(IDC_SPELL_LEVEL_COMBO);

    void onInit() override;
    void onOK() override;

protected:
    void OnSelChangeLevelCombo();
    void OnCheckChangeObligatorySpellsList();
    void OnCheckChangeDisabledSpellsList();

private:
    void _fillSpellLists(i32 level);
    const TTown* _getOldTown() const;
    TTown* _getNewTown();

    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bSecondLayer;
    u32 _m_objectID;
    const TTown* _m_pOldTown;
    bool _m_bModified;
    std::bitset<kNumSpells> _m_obligatorySpells;
    std::bitset<kNumSpells> _m_disabledSpells;
    i32 _m_aNumObligatorySpells[s_kNumSpellLevels];
    dialogs::CheckList& _m_obligatorySpellsList = get<dialogs::CheckList>(IDC_OBLIGATORY_SPELLS_LIST);
    dialogs::CheckList& _m_disabledSpellsList = get<dialogs::CheckList>(IDC_DISABLED_SPELLS_LIST);
};

#endif
