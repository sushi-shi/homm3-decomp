// The creature stack editor. The type combo lists the creatures in the
// army editor's order: by town (the neutrals last), then level, then id. A
// quantity outside 1..TCreatureStack::s_kMaxQuantity is pulled back into
// that range.
#include "Editor/common.h"

#include <stdio.h>

#include "town_type.h"
#include "Editor/Clamp.h"
#include "Editor/CreatureCombo.h"
#include "Editor/Digits.h"
#include "Editor/EditCreatureStackDlg.h"
#include "Editor/MapEditorText.h"

TEditCreatureStackDlg::TEditCreatureStackDlg(EGameVersion mapVersion,
                                             const std::bitset<kNumCreatureTypes>& abAllowedCreature)
    : Dialog(TEditCreatureStackDlg::IDD),
      _m_mapVersion(mapVersion),
      _m_abAllowedCreature(abAllowedCreature)
{
    u32 creature = 0;
    while (akCreatureTypeTraits[creature].level < 0 || !_m_abAllowedCreature[creature])
        creature++;
    _m_stack = TCreatureStack(TCreatureType(creature), 1);
    onFocusLost(IDC_STACK_QUANTITY_EDIT, &TEditCreatureStackDlg::OnKillFocusQuantityEdit);
}

TEditCreatureStackDlg::TEditCreatureStackDlg(const TCreatureStack& stack, EGameVersion mapVersion,
                                             const std::bitset<kNumCreatureTypes>& abAllowedCreature)
    : Dialog(TEditCreatureStackDlg::IDD),
      _m_stack(stack),
      _m_mapVersion(mapVersion),
      _m_abAllowedCreature(abAllowedCreature)
{
    _m_abAllowedCreature[_m_stack.getCreatureType()] = true;
    onFocusLost(IDC_STACK_QUANTITY_EDIT, &TEditCreatureStackDlg::OnKillFocusQuantityEdit);
}

void TEditCreatureStackDlg::onInit()
{
    setText(kEditCreatureStackCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_TYPE_STATIC).setText(SEditCreatureStackDlgText::kTypeStaticStr);
    control(IDC_QUANTITY_STATIC).setText(SEditCreatureStackDlgText::kQuantityStaticStr);
    Dialog::onInit();
    u32 numCreatures = _m_mapVersion >= GAME_VERSION_AB ? kNumCreatureTypes : eCreaturePixie;
    for (u32 creature = 0; creature < numCreatures; creature++) {
        if (akCreatureTypeTraits[creature].level >= 0 && _m_abAllowedCreature[creature])
            insertCreature(_m_typeCombo, TCreatureType(creature));
    }
    _m_typeCombo.select(_m_typeCombo.itemWith(_m_stack.getCreatureType()));
    _m_quantityEdit.setLimit(TDigits<TCreatureStack::s_kMaxQuantity>::getDigits());
    _m_quantityEdit.setText(std::to_string(_m_stack.getQuantity()));
    _m_quantitySpin.setRange(1, TCreatureStack::s_kMaxQuantity);
}

// A creature that is not listed, which only another program gives a box,
// stays.
void TEditCreatureStackDlg::onOK()
{
    Dialog::onOK();
    TCreatureType creature = _m_stack.getCreatureType();
    if (_m_typeCombo.selected() != -1)
        creature = TCreatureType(_m_typeCombo.itemData(_m_typeCombo.selected()));
    i32 quantity = 0;
    std::string text = _m_quantityEdit.text();
    sscanf(text.c_str(), "%d", &quantity);
    quantity = ::clamp(1, quantity, i32(TCreatureStack::s_kMaxQuantity));
    _m_stack = TCreatureStack(creature, quantity);
}

// Leaving a quantity out of range writes the nearest one back, 1 for text
// that is not a number.
void TEditCreatureStackDlg::OnKillFocusQuantityEdit()
{
    i32 quantity = 0;
    std::string text = _m_quantityEdit.text();
    sscanf(text.c_str(), "%d", &quantity);
    if (quantity <= 0 || quantity > TCreatureStack::s_kMaxQuantity) {
        quantity = ::clamp(1, quantity, i32(TCreatureStack::s_kMaxQuantity));
        _m_quantityEdit.setText(std::to_string(quantity));
    }
}
