// The shrine's spell dialog: a random spell or one of the spells of the
// shrine's level. The spell radio's data is 0 for random and 1 for a chosen
// spell.
#ifndef HOMM3_EDITOR_SHRINEPROPSDLG_H
#define HOMM3_EDITOR_SHRINEPROPSDLG_H

#include "fixed_ints.h"
#include "armygrp.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TShrine;

class TShrinePropsDlg : public dialogs::Dialog {
public:
    explicit TShrinePropsDlg(TShrine* pShrine);

    i32 run() override;

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SHRINE_PROPS };
    dialogs::List& _m_spellList = get<dialogs::List>(IDC_SPELL_LIST);
    dialogs::Control& _m_spellGroup = control(IDC_SPELL_STATIC);
    i32 _m_spellChoice;

protected:
    void onInit() override;
    void onOK() override;
    void OnCustomSpellRadio();
    void OnRandomSpellRadio();
    void OnDblclkSpellList();

private:
    TShrine* _m_pShrine;
    bool _m_bModified;
    SpellID _m_spell;
};

#endif
