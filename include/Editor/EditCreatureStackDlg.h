// The creature stack editor that the black box contents page's creature
// list opens: a creature type among the allowed ones and a quantity of
// 1..TCreatureStack::s_kMaxQuantity. Restoration of Erathia maps offer only
// its creatures.
#ifndef HOMM3_EDITOR_EDITCREATURESTACKDLG_H
#define HOMM3_EDITOR_EDITCREATURESTACKDLG_H

#include <bitset>

#include "armygrp.h"
#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/Army.h"
#include "Editor/resource.h"

class TEditCreatureStackDlg : public dialogs::Dialog {
public:
    // A new stack: one of the first allowed creature that has a level.
    TEditCreatureStackDlg(EGameVersion mapVersion, const std::bitset<kNumCreatureTypes>& abAllowedCreature);
    // An existing stack, whose creature stays allowed.
    TEditCreatureStackDlg(const TCreatureStack& stack, EGameVersion mapVersion,
                          const std::bitset<kNumCreatureTypes>& abAllowedCreature);

    const TCreatureStack& getStack() const { return _m_stack; }

    enum { IDD = IDD_EDIT_CREATURE_STACK };
    dialogs::Spin& _m_quantitySpin = get<dialogs::Spin>(IDC_STACK_QUANTITY_SPIN);
    dialogs::Edit& _m_quantityEdit = get<dialogs::Edit>(IDC_STACK_QUANTITY_EDIT);
    dialogs::Combo& _m_typeCombo = get<dialogs::Combo>(IDC_TYPE_COMBO);

protected:
    void onInit() override;
    void onOK() override;
    void OnKillFocusQuantityEdit();

private:
    TCreatureStack _m_stack;
    EGameVersion _m_mapVersion;
    std::bitset<kNumCreatureTypes> _m_abAllowedCreature;
};

#endif
