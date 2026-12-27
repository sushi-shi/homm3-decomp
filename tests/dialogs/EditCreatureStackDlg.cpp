#include "EditCreatureStackDlg.h"

#include <stdio.h>

#include <algorithm>

const TCreatureTypeTraits akCreatureTypeTraits[kNumCreatureTypes] = {
    { "Archer", 0, 1 },   { "Griffin", 0, 2 }, { "Angel", 0, 6 }, { "Centaur", 1, 0 },
    { "Dwarf", 1, 1 },    { "(unused)", 1, -1 }, { "Elf", 1, 2 },   { "Peasant", -1, 0 },
};

// Whether lhs comes before rhs in the creature combos: by town, the
// neutrals after the towns, then by level, then by id.
static bool compareCreatureType(TCreatureType lhs, TCreatureType rhs)
{
    const TCreatureTypeTraits& lhsTraits = akCreatureTypeTraits[lhs];
    const TCreatureTypeTraits& rhsTraits = akCreatureTypeTraits[rhs];
    const i32 lhsTown = lhsTraits.townType == -1 ? 9 : lhsTraits.townType;
    const i32 rhsTown = rhsTraits.townType == -1 ? 9 : rhsTraits.townType;
    if (lhsTown != rhsTown)
        return lhsTown < rhsTown;
    if (lhsTraits.level != rhsTraits.level)
        return lhsTraits.level < rhsTraits.level;
    return lhs < rhs;
}

// Insert a creature at its place in the sorted combo, its item data the
// creature.
static void insertCreatureType(dialogs::Combo& combo, TCreatureType creature)
{
    i32 index = combo.count();
    while (index > 0 && compareCreatureType(creature, TCreatureType(combo.itemData(index - 1))))
        index--;
    combo.insert(index, akCreatureTypeTraits[creature].m_name);
    combo.setItemData(index, creature);
}

static TCreatureType firstAllowed(const std::bitset<kNumCreatureTypes>& abAllowedCreature)
{
    u32 creature = 0;
    while (akCreatureTypeTraits[creature].level < 0 || !abAllowedCreature[creature])
        creature++;
    return TCreatureType(creature);
}

TEditCreatureStackDlg::TEditCreatureStackDlg(const std::bitset<kNumCreatureTypes>& abAllowedCreature)
    : TEditCreatureStackDlg(TCreatureStack(firstAllowed(abAllowedCreature), 1), abAllowedCreature)
{
}

TEditCreatureStackDlg::TEditCreatureStackDlg(const TCreatureStack& stack,
                                             const std::bitset<kNumCreatureTypes>& abAllowedCreature)
    : Dialog(TEditCreatureStackDlg::IDD), _m_stack(stack), _m_abAllowedCreature(abAllowedCreature)
{
    _m_abAllowedCreature[_m_stack.getCreatureType()] = true;
    onFocusLost(IDC_STACK_QUANTITY_EDIT, &TEditCreatureStackDlg::OnKillFocusQuantityEdit);
}

void TEditCreatureStackDlg::onInit()
{
    setText("Edit Creature Stack");
    control(IDOK).setText("OK");
    control(IDCANCEL).setText("Cancel");
    control(ID_HELP).setText("Help");
    control(IDC_TYPE_STATIC).setText("&Type:");
    control(IDC_QUANTITY_STATIC).setText("&Quantity:");
    Dialog::onInit();
    for (u32 creature = 0; creature < kNumCreatureTypes; creature++) {
        if (akCreatureTypeTraits[creature].level >= 0 && _m_abAllowedCreature[creature])
            insertCreatureType(_m_typeCombo, TCreatureType(creature));
    }
    i32 index = 0;
    while (_m_typeCombo.itemData(index) != _m_stack.getCreatureType())
        index++;
    _m_typeCombo.select(index);
    _m_quantityEdit.setLimit(4);
    _m_quantityEdit.setText(std::to_string(_m_stack.getQuantity()));
    _m_quantitySpin.setRange(1, TCreatureStack::s_kMaxQuantity);
}

void TEditCreatureStackDlg::onOK()
{
    Dialog::onOK();
    TCreatureType creature = TCreatureType(_m_typeCombo.itemData(_m_typeCombo.selected()));
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    quantity = std::clamp(quantity, 1, i32(TCreatureStack::s_kMaxQuantity));
    _m_stack = TCreatureStack(creature, quantity);
}

// Leaving a quantity out of range writes the nearest one back, 1 for text
// that is not a number.
void TEditCreatureStackDlg::OnKillFocusQuantityEdit()
{
    i32 quantity = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &quantity);
    if (quantity <= 0 || quantity > TCreatureStack::s_kMaxQuantity) {
        quantity = std::clamp(quantity, 1, i32(TCreatureStack::s_kMaxQuantity));
        _m_quantityEdit.setText(std::to_string(quantity));
    }
}
