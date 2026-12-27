// The spell check list, a panel of the hero spells page. Before
// Shadow of Death a hero keeps a single spell: checking one clears the
// other.
#ifndef HOMM3_EDITOR_SPELLSDLG_H
#define HOMM3_EDITOR_SPELLSDLG_H

#include <bitset>

#include "armygrp.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TSpellsDlg : public dialogs::Dialog {
public:
    // Makes itself a panel of the parent.
    TSpellsDlg(dialogs::Dialog& parent, EGameVersion mapVersion);

    const std::bitset<kNumSpells>& getSpells() const { return _m_spells; }
    void setSpells(const std::bitset<kNumSpells>& spells);
    // Enables or disables the list's items.
    void enableSpells(bool bEnable);

    enum { IDD = IDD_SPELLS };

protected:
    void onInit() override;
    void OnCheckChangeSpellsList();

private:
    EGameVersion _m_mapVersion;
    bool _m_bEnabled = true;
    std::bitset<kNumSpells> _m_spells;
    dialogs::CheckList& _m_spellsList = get<dialogs::CheckList>(IDC_SPELLS_LIST);
};

#endif
