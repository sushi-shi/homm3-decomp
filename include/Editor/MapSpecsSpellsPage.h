// The spells page of the map specifications sheet: a check list of the
// spells the map allows. Every spell level keeps at least one allowed spell.
#ifndef HOMM3_EDITOR_MAPSPECSSPELLSPAGE_H
#define HOMM3_EDITOR_MAPSPECSSPELLSPAGE_H

#include <bitset>

#include "fixed_ints.h"
#include "armygrp.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TGameMap;

class TMapSpecsSpellsPage : public dialogs::Page {
public:
    enum { s_kNumSpellLevels = MAGE_GUILD_LEVELS };

    TMapSpecsSpellsPage(const TGameMap& oldMap, TGameMap& newMap);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MAP_SPECS_SPELLS };

    void onInit() override;
    void onOK() override;

protected:
    void OnCheckChangeSpellsList();

private:
    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bModified;
    std::bitset<kNumSpells> _m_disabledSpells;
    u32 _m_aNumAllowedSpells[s_kNumSpellLevels];

public:
    dialogs::CheckList& _m_spellsList = get<dialogs::CheckList>(IDC_AVAILABLE_SPELLS_LIST);
};

#endif
