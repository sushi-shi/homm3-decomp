// The seven creature stack editor. The type combos list the map version's
// creatures by town, then level, after the "none" row; maps from
// Armageddon's Blade on may offer the random creatures too. A stack whose
// quantity is cleared becomes empty.
#include "Editor/common.h"

#include <assert.h>
#include <stdio.h>

#include "town_type.h"
#include "Editor/ArmyDlg.h"
#include "Editor/CreatureCombo.h"
#include "Editor/Digits.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"

// Each slot's type combo, quantity edit and quantity spin.
static const i32 g_stackControlIds[kNumArmyStacks][3] = {
    { IDC_TYPE_COMBO1, IDC_QTY_EDIT1, IDC_QTY_SPIN1 },
    { IDC_TYPE_COMBO2, IDC_QTY_EDIT2, IDC_QTY_SPIN2 },
    { IDC_TYPE_COMBO3, IDC_QTY_EDIT3, IDC_QTY_SPIN3 },
    { IDC_TYPE_COMBO4, IDC_QTY_EDIT4, IDC_QTY_SPIN4 },
    { IDC_TYPE_COMBO5, IDC_QTY_EDIT5, IDC_QTY_SPIN5 },
    { IDC_TYPE_COMBO6, IDC_QTY_EDIT6, IDC_QTY_SPIN6 },
    { IDC_TYPE_COMBO7, IDC_QTY_EDIT7, IDC_QTY_SPIN7 }
};

// Insert a creature in the list's order after the "none" row, its item
// data the creature.
static void addCreatureTypeToComboBox(dialogs::Combo& combo, TCreatureType creature)
{
    i32 index = combo.count();
    while (index > 0) {
        TCreatureType other = TCreatureType(combo.itemData(index - 1));
        if (other == eCreatureNone || !compareCreatureType(creature, other))
            break;
        index--;
    }
    combo.insert(index, akCreatureTypeTraits[creature].m_name);
    combo.setItemData(index, creature);
}

// The row whose item data is the creature; the creature must be listed.
static i32 findCreatureIndex(const dialogs::Combo& combo, TCreatureType creatureType)
{
    i32 index;
    for (index = 0; combo.itemData(index) != creatureType; index++)
        ;
    return index;
}

TArmyDlg::TArmyDlg(const TArmy& army, EGameVersion mapVersion, bool bRandomCreatures)
    : Dialog(TArmyDlg::IDD),
      _m_originalArmy(army),
      _m_mapVersion(mapVersion),
      _m_bRandomCreatures(bRandomCreatures),
      _m_bModified(false)
{
    _m_pClient = this;
    _initialize();
}

TArmyDlg::TArmyDlg(TArmyDlgClient* pClient, const TArmy& army, EGameVersion mapVersion, bool bRandomCreatures)
    : Dialog(TArmyDlg::IDD),
      _m_pClient(pClient),
      _m_originalArmy(army),
      _m_mapVersion(mapVersion),
      _m_bRandomCreatures(bRandomCreatures),
      _m_bModified(false)
{
    _initialize();
}

TArmyDlg::_TStackData::_TStackData(const TArmyDlg& dlg, u32 stackNum)
    : m_creatureType(eCreatureNone),
      m_quantity(0),
      m_typeCombo(dlg.get<dialogs::Combo>(g_stackControlIds[stackNum][0])),
      m_quantityEdit(dlg.get<dialogs::Edit>(g_stackControlIds[stackNum][1])),
      m_quantitySpin(dlg.get<dialogs::Spin>(g_stackControlIds[stackNum][2]))
{
}

void TArmyDlg::_initialize()
{
    for (u32 stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++)
        _m_aStackData.push_back(_TStackData(*this, stackNum));
    onSelect(IDC_TYPE_COMBO1, &TArmyDlg::OnSelChangeTypeCombo1);
    onSelect(IDC_TYPE_COMBO2, &TArmyDlg::OnSelChangeTypeCombo2);
    onSelect(IDC_TYPE_COMBO3, &TArmyDlg::OnSelChangeTypeCombo3);
    onSelect(IDC_TYPE_COMBO4, &TArmyDlg::OnSelChangeTypeCombo4);
    onSelect(IDC_TYPE_COMBO5, &TArmyDlg::OnSelChangeTypeCombo5);
    onSelect(IDC_TYPE_COMBO6, &TArmyDlg::OnSelChangeTypeCombo6);
    onSelect(IDC_TYPE_COMBO7, &TArmyDlg::OnSelChangeTypeCombo7);
    onFocusLost(IDC_QTY_EDIT1, &TArmyDlg::OnKillFocusQtyEdit1);
    onFocusLost(IDC_QTY_EDIT2, &TArmyDlg::OnKillFocusQtyEdit2);
    onFocusLost(IDC_QTY_EDIT3, &TArmyDlg::OnKillFocusQtyEdit3);
    onFocusLost(IDC_QTY_EDIT4, &TArmyDlg::OnKillFocusQtyEdit4);
    onFocusLost(IDC_QTY_EDIT5, &TArmyDlg::OnKillFocusQtyEdit5);
    onFocusLost(IDC_QTY_EDIT6, &TArmyDlg::OnKillFocusQtyEdit6);
    onFocusLost(IDC_QTY_EDIT7, &TArmyDlg::OnKillFocusQtyEdit7);
}

// Read each occupied slot's quantity from its edit. A slot whose quantity
// reads as zero, or not as a number, becomes empty.
void TArmyDlg::_retrieveStackQuantities()
{
    for (u32 stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++) {
        _TStackData& stack = _m_aStackData[stackNum];
        if (stack.m_creatureType != eCreatureNone) {
            i32 quantity = 0;
            std::string text = stack.m_quantityEdit.text();
            sscanf(text.c_str(), "%d", &quantity);
            stack.m_quantity = quantity;
            if (stack.m_quantity == 0) {
                stack.m_typeCombo.select(findCreatureIndex(stack.m_typeCombo, eCreatureNone));
                _onSelChangeTypeCombo(stackNum);
            }
        } else
            stack.m_quantity = 0;
    }
}

// A slot's creature changed. Another creature resets the quantity to 1; a
// slot that becomes occupied also enables its edit and spin, and one that
// becomes empty clears and disables them. The client hears of either change
// in the number of occupied stacks.
void TArmyDlg::_onSelChangeTypeCombo(u32 stackNum)
{
    assert(stackNum < _s_kNumCreatureStacks);
    TCreatureType newType = TCreatureType(
        _m_aStackData[stackNum].m_typeCombo.itemData(_m_aStackData[stackNum].m_typeCombo.selected()));
    TCreatureType oldType = _m_aStackData[stackNum].m_creatureType;
    if (newType != oldType) {
        _m_aStackData[stackNum].m_creatureType = newType;
        if (newType != eCreatureNone) {
            dialogs::Edit& quantityEdit = _m_aStackData[stackNum].m_quantityEdit;
            if (oldType == eCreatureNone) {
                quantityEdit.enable();
                _m_aStackData[stackNum].m_quantitySpin.enable();
                quantityEdit.setText("1");
                u32 oldNumOccupiedStacks = _m_numOccupiedStacks++;
                _m_pClient->onNumOccupiedStacksChanged(_m_numOccupiedStacks, oldNumOccupiedStacks);
            } else
                quantityEdit.setText("1");
        } else {
            _m_aStackData[stackNum].m_quantitySpin.enable(false);
            _m_aStackData[stackNum].m_quantityEdit.setText("");
            _m_aStackData[stackNum].m_quantityEdit.enable(false);
            u32 oldNumOccupiedStacks = _m_numOccupiedStacks--;
            _m_pClient->onNumOccupiedStacksChanged(_m_numOccupiedStacks, oldNumOccupiedStacks);
        }
    }
}

// Leaving a quantity that reads as zero, or not as a number, empties the
// slot.
void TArmyDlg::_onKillFocusQtyEdit(u32 stackNum)
{
    assert(stackNum < _s_kNumCreatureStacks);
    if (_m_aStackData[stackNum].m_creatureType != eCreatureNone) {
        i32 quantity = 0;
        std::string text = _m_aStackData[stackNum].m_quantityEdit.text();
        sscanf(text.c_str(), "%d", &quantity);
        if (quantity == 0) {
            _m_aStackData[stackNum].m_typeCombo.select(
                findCreatureIndex(_m_aStackData[stackNum].m_typeCombo, eCreatureNone));
            _onSelChangeTypeCombo(stackNum);
        }
    }
}

// Fill each slot's combo and show the army's stacks. A Restoration of
// Erathia map lists only the creatures before the pixie, the first of
// Armageddon's Blade's; creatures without a level are never listed. The
// quantity edits take as many digits as the largest stack has.
void TArmyDlg::onInit()
{
    control(IDC_TYPE_STATIC).setText(SArmyDlgText::kTypeStaticStr);
    control(IDC_QUANTITY_STATIC).setText(SArmyDlgText::kQuantityStaticStr);
    control(IDC_SLOT1_STATIC).setText(TFormattedStdString(SArmyDlgText::kSlotStaticFmtStr, 1));
    control(IDC_SLOT2_STATIC).setText(TFormattedStdString(SArmyDlgText::kSlotStaticFmtStr, 2));
    control(IDC_SLOT3_STATIC).setText(TFormattedStdString(SArmyDlgText::kSlotStaticFmtStr, 3));
    control(IDC_SLOT4_STATIC).setText(TFormattedStdString(SArmyDlgText::kSlotStaticFmtStr, 4));
    control(IDC_SLOT5_STATIC).setText(TFormattedStdString(SArmyDlgText::kSlotStaticFmtStr, 5));
    control(IDC_SLOT6_STATIC).setText(TFormattedStdString(SArmyDlgText::kSlotStaticFmtStr, 6));
    control(IDC_SLOT7_STATIC).setText(TFormattedStdString(SArmyDlgText::kSlotStaticFmtStr, 7));
    _m_bModified = false;
    _m_army = _m_originalArmy;
    Dialog::onInit();
    _m_numOccupiedStacks = 0;
    for (u32 stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++) {
        _TStackData& stack = _m_aStackData[stackNum];
        dialogs::Combo& typeCombo = stack.m_typeCombo;
        stack.m_creatureType = _m_army[stackNum].getCreatureType();
        i32 index = typeCombo.add(kSelNoneStr);
        typeCombo.setItemData(index, eCreatureNone);
        if (_m_army[stackNum].getCreatureType() == eCreatureNone)
            typeCombo.select(index);
        u32 numCreatures = _m_mapVersion >= GAME_VERSION_AB ? kNumCreatureTypes : eCreaturePixie;
        for (u32 creature = 0; creature < numCreatures; creature++) {
            if (akCreatureTypeTraits[creature].level >= 0)
                addCreatureTypeToComboBox(typeCombo, TCreatureType(creature));
        }
        if (_m_mapVersion >= GAME_VERSION_AB && _m_bRandomCreatures) {
            for (u32 random = 0; random < kNumRandomCreatureTypes; random++) {
                index = typeCombo.add(akRandomCreatureTraits[random].m_name);
                typeCombo.setItemData(index, akRandomCreatureTraits[random].m_creatureType);
            }
        }
        for (index = 0; typeCombo.itemData(index) != _m_army[stackNum].getCreatureType(); index++)
            ;
        typeCombo.select(index);
        stack.m_quantityEdit.setLimit(TDigits<TCreatureStack::s_kMaxQuantity>::getDigits());
        stack.m_quantitySpin.setRange(1, TCreatureStack::s_kMaxQuantity);
        if (_m_army[stackNum].getCreatureType() != eCreatureNone) {
            _m_numOccupiedStacks++;
            stack.m_quantityEdit.setText(std::to_string(_m_army[stackNum].getQuantity()));
        } else {
            stack.m_quantitySpin.enable(false);
            stack.m_quantityEdit.setText("");
            stack.m_quantityEdit.enable(false);
        }
    }
}

// Write the slots into the edited army. A disabled dialog read its
// quantities when it was disabled.
void TArmyDlg::onOK()
{
    if (isEnabled())
        _retrieveStackQuantities();
    for (u32 stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++) {
        assert((_m_aStackData[stackNum].m_creatureType == eCreatureNone && _m_aStackData[stackNum].m_quantity == 0) || (_m_aStackData[stackNum].m_creatureType != eCreatureNone && _m_aStackData[stackNum].m_quantity > 0));
        _m_army[stackNum].setCreatureType(_m_aStackData[stackNum].m_creatureType);
        _m_army[stackNum].setQuantity(_m_aStackData[stackNum].m_quantity);
    }
    _m_bModified = _m_bModified || !(_m_army == _m_originalArmy);
}

// Enabling shows the slots' stacks again. Disabling reads the quantities,
// then shows every slot as empty and disables it; the stacks themselves are
// kept for OnOK.
void TArmyDlg::onEnable(bool bEnable)
{
    u32 stackNum;
    if (bEnable) {
        for (stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++) {
            _TStackData& stack = _m_aStackData[stackNum];
            dialogs::Combo& typeCombo = stack.m_typeCombo;
            typeCombo.enable();
            typeCombo.select(findCreatureIndex(typeCombo, stack.m_creatureType));
            if (stack.m_creatureType != eCreatureNone) {
                assert(_m_aStackData[stackNum].m_quantity > 0);
                stack.m_quantityEdit.setText(std::to_string(stack.m_quantity));
                stack.m_quantityEdit.enable();
                stack.m_quantitySpin.enable();
            } else {
                assert(_m_aStackData[stackNum].m_quantity == 0);
            }
        }
    } else {
        _retrieveStackQuantities();
        for (stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++) {
            _TStackData& stack = _m_aStackData[stackNum];
            dialogs::Combo& typeCombo = stack.m_typeCombo;
            if (stack.m_creatureType != eCreatureNone) {
                assert(_m_aStackData[stackNum].m_quantity > 0);
                typeCombo.select(findCreatureIndex(typeCombo, eCreatureNone));
                stack.m_quantitySpin.enable(false);
                stack.m_quantityEdit.setText("");
                stack.m_quantityEdit.enable(false);
            } else {
                assert(_m_aStackData[stackNum].m_quantity == 0);
            }
            typeCombo.enable(false);
        }
    }
}

void TArmyDlg::OnSelChangeTypeCombo1()
{
    _onSelChangeTypeCombo(0);
}

void TArmyDlg::OnSelChangeTypeCombo2()
{
    _onSelChangeTypeCombo(1);
}

void TArmyDlg::OnSelChangeTypeCombo3()
{
    _onSelChangeTypeCombo(2);
}

void TArmyDlg::OnSelChangeTypeCombo4()
{
    _onSelChangeTypeCombo(3);
}

void TArmyDlg::OnSelChangeTypeCombo5()
{
    _onSelChangeTypeCombo(4);
}

void TArmyDlg::OnSelChangeTypeCombo6()
{
    _onSelChangeTypeCombo(5);
}

void TArmyDlg::OnSelChangeTypeCombo7()
{
    _onSelChangeTypeCombo(6);
}

void TArmyDlg::OnKillFocusQtyEdit1()
{
    _onKillFocusQtyEdit(0);
}

void TArmyDlg::OnKillFocusQtyEdit2()
{
    _onKillFocusQtyEdit(1);
}

void TArmyDlg::OnKillFocusQtyEdit3()
{
    _onKillFocusQtyEdit(2);
}

void TArmyDlg::OnKillFocusQtyEdit4()
{
    _onKillFocusQtyEdit(3);
}

void TArmyDlg::OnKillFocusQtyEdit5()
{
    _onKillFocusQtyEdit(4);
}

void TArmyDlg::OnKillFocusQtyEdit6()
{
    _onKillFocusQtyEdit(5);
}

void TArmyDlg::OnKillFocusQtyEdit7()
{
    _onKillFocusQtyEdit(6);
}
