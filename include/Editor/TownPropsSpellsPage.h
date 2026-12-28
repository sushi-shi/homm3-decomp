// The spells page of the town property sheet: for one mage guild level, the
// spells that must appear in the guild and those that may.
#ifndef HOMM3_EDITOR_TOWNPROPSSPELLSPAGE_H
#define HOMM3_EDITOR_TOWNPROPSSPELLSPAGE_H

#include <bitset>

#include "fixed_ints.h"
#include "armygrp.h"
#include "Editor/MapObjectRef.h"
#include "Editor/resource.h"

class TGameMap;
class TTown;

class TTownPropsSpellsPage : public CPropertyPage {
public:
    enum { s_kNumSpellLevels = MAGE_GUILD_LEVELS };

    TTownPropsSpellsPage(const TGameMap& oldMap, TGameMap& newMap, bool bSecondLayer, u32 objID);
    virtual ~TTownPropsSpellsPage();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_TOWN_PROPS_SPELLS };
    CComboBox _m_levelCombo;

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    afx_msg void OnSelChangeLevelCombo();
    afx_msg void OnCheckChangeObligatorySpellsList();
    afx_msg void OnCheckChangeDisabledSpellsList();
    DECLARE_MESSAGE_MAP()

private:
    void _fillSpellLists(u32 level);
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
    CCheckListBox _m_obligatorySpellsList;
    CCheckListBox _m_disabledSpellsList;
};

#endif
