// The seven creature stack editor. The type combos list the map version's
// creatures by town, then level, after the "none" row; maps from
// Armageddon's Blade on may offer the random creatures too. A stack whose
// quantity is cleared becomes empty.
//
// Evidence: h3maped 0x4025b1..0x4031a1; Loki h3maped object 88.
#include "Editor/stdafx.h"
#include "Editor/common.h"

#include <assert.h>
#include <stdio.h>

#include "town_type.h"
#include "va.h"
#include "Editor/ArmyDlg.h"
#include "Editor/CreatureCombo.h"
#include "Editor/Digits.h"
#include "Editor/FormattedString.h"
#include "Editor/MapEditorText.h"

// Each slot's type combo, quantity edit and quantity spin.
DATA(0x0052ff18)
static const int g_stackControlIds[kNumArmyStacks][3] = {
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
//
// Evidence: Loki names its port, in the file's anonymous namespace,
// addCreatureTypeToComboBox (0x081f342c).
VA(0x004025b1, 0x78)
static void addCreatureTypeToComboBox(CComboBox& combo, TCreatureType creature)
{
    int index = combo.GetCount();
    while (index > 0) {
        TCreatureType other = TCreatureType(combo.GetItemData(index - 1));
        if (other == eCreatureNone || !compareCreatureType(creature, other))
            break;
        index--;
    }
    combo.InsertString(index, akCreatureTypeTraits[creature].m_name);
    combo.SetItemData(index, creature);
}

// The row whose item data is the creature; the creature must be listed.
//
// Evidence: Loki's {anonymous}::findCreatureIndex(int*, GtkCombo*,
// TCreatureType) (0x81f3560), which _retrieveStackQuantities,
// _onKillFocusQtyEdit and both arms of OnEnable call.
static int findCreatureIndex(const CComboBox& combo, TCreatureType creatureType)
{
    int index;
    for (index = 0; combo.GetItemData(index) != creatureType; index++)
        ;
    return index;
}

VA(0x00402629, 0x93)
TArmyDlg::TArmyDlg(const TArmy& army, EGameVersion mapVersion, bool bRandomCreatures)
    : CDialog(TArmyDlg::IDD),
      _m_pClient(this),
      _m_originalArmy(army),
      _m_mapVersion(mapVersion),
      _m_bRandomCreatures(bRandomCreatures),
      _m_bModified(false)
{
}

VA(0x004027cc, 0x8b)
TArmyDlg::TArmyDlg(TArmyDlgClient* pClient, const TArmy& army, EGameVersion mapVersion, bool bRandomCreatures)
    : CDialog(TArmyDlg::IDD),
      _m_pClient(pClient),
      _m_originalArmy(army),
      _m_mapVersion(mapVersion),
      _m_bRandomCreatures(bRandomCreatures),
      _m_bModified(false)
{
}

VA(0x00402857, 0x4c)
void TArmyDlg::DoDataExchange(CDataExchange* pDX)
{
    for (unsigned int stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++) {
        DDX_Control(pDX, g_stackControlIds[stackNum][0], _m_aStackData[stackNum].m_typeCombo);
        DDX_Control(pDX, g_stackControlIds[stackNum][1], _m_aStackData[stackNum].m_quantityEdit);
        DDX_Control(pDX, g_stackControlIds[stackNum][2], _m_aStackData[stackNum].m_quantitySpin);
    }
}

// Read each occupied slot's quantity from its edit. A slot whose quantity
// reads as zero, or not as a number, becomes empty.
VA(0x004028a3, 0xd0)
void TArmyDlg::_retrieveStackQuantities()
{
    for (unsigned int stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++) {
        _TStackData& stack = _m_aStackData[stackNum];
        if (stack.m_creatureType != eCreatureNone) {
            int quantity = 0;
            CString text;
            stack.m_quantityEdit.GetWindowText(text);
            sscanf(text, "%d", &quantity);
            stack.m_quantity = quantity;
            if (stack.m_quantity == 0) {
                stack.m_typeCombo.SetCurSel(findCreatureIndex(stack.m_typeCombo, eCreatureNone));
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
VA(0x00402973, 0xce)
void TArmyDlg::_onSelChangeTypeCombo(unsigned int stackNum)
{
    assert(stackNum < _s_kNumCreatureStacks);
    TCreatureType newType = TCreatureType(
        _m_aStackData[stackNum].m_typeCombo.GetItemData(_m_aStackData[stackNum].m_typeCombo.GetCurSel()));
    TCreatureType oldType = _m_aStackData[stackNum].m_creatureType;
    if (newType != oldType) {
        _m_aStackData[stackNum].m_creatureType = newType;
        if (newType != eCreatureNone) {
            CEdit& quantityEdit = _m_aStackData[stackNum].m_quantityEdit;
            if (oldType == eCreatureNone) {
                quantityEdit.EnableWindow(TRUE);
                _m_aStackData[stackNum].m_quantitySpin.EnableWindow(TRUE);
                quantityEdit.SetWindowText("1");
                unsigned int oldNumOccupiedStacks = _m_numOccupiedStacks++;
                _m_pClient->onNumOccupiedStacksChanged(_m_numOccupiedStacks, oldNumOccupiedStacks);
            } else
                quantityEdit.SetWindowText("1");
        } else {
            _m_aStackData[stackNum].m_quantitySpin.EnableWindow(FALSE);
            _m_aStackData[stackNum].m_quantityEdit.SetWindowText("");
            _m_aStackData[stackNum].m_quantityEdit.EnableWindow(FALSE);
            unsigned int oldNumOccupiedStacks = _m_numOccupiedStacks--;
            _m_pClient->onNumOccupiedStacksChanged(_m_numOccupiedStacks, oldNumOccupiedStacks);
        }
    }
}

// Leaving a quantity that reads as zero, or not as a number, empties the
// slot.
VA(0x00402a41, 0xcb)
void TArmyDlg::_onKillFocusQtyEdit(unsigned int stackNum)
{
    assert(stackNum < _s_kNumCreatureStacks);
    if (_m_aStackData[stackNum].m_creatureType != eCreatureNone) {
        int quantity = 0;
        CString text;
        _m_aStackData[stackNum].m_quantityEdit.GetWindowText(text);
        sscanf(text, "%d", &quantity);
        if (quantity == 0) {
            _m_aStackData[stackNum].m_typeCombo.SetCurSel(
                findCreatureIndex(_m_aStackData[stackNum].m_typeCombo, eCreatureNone));
            _onSelChangeTypeCombo(stackNum);
        }
    }
}

VA(0x00402b0c, 0x6)
BEGIN_MESSAGE_MAP(TArmyDlg, CDialog)
    ON_CBN_SELCHANGE(IDC_TYPE_COMBO1, OnSelChangeTypeCombo1)
    ON_CBN_SELCHANGE(IDC_TYPE_COMBO2, OnSelChangeTypeCombo2)
    ON_CBN_SELCHANGE(IDC_TYPE_COMBO3, OnSelChangeTypeCombo3)
    ON_CBN_SELCHANGE(IDC_TYPE_COMBO4, OnSelChangeTypeCombo4)
    ON_CBN_SELCHANGE(IDC_TYPE_COMBO5, OnSelChangeTypeCombo5)
    ON_CBN_SELCHANGE(IDC_TYPE_COMBO6, OnSelChangeTypeCombo6)
    ON_CBN_SELCHANGE(IDC_TYPE_COMBO7, OnSelChangeTypeCombo7)
    ON_EN_KILLFOCUS(IDC_QTY_EDIT1, OnKillFocusQtyEdit1)
    ON_EN_KILLFOCUS(IDC_QTY_EDIT2, OnKillFocusQtyEdit2)
    ON_EN_KILLFOCUS(IDC_QTY_EDIT3, OnKillFocusQtyEdit3)
    ON_EN_KILLFOCUS(IDC_QTY_EDIT4, OnKillFocusQtyEdit4)
    ON_EN_KILLFOCUS(IDC_QTY_EDIT5, OnKillFocusQtyEdit5)
    ON_EN_KILLFOCUS(IDC_QTY_EDIT6, OnKillFocusQtyEdit6)
    ON_EN_KILLFOCUS(IDC_QTY_EDIT7, OnKillFocusQtyEdit7)
    ON_WM_ENABLE()
END_MESSAGE_MAP()

// Fill each slot's combo and show the army's stacks. A Restoration of
// Erathia map lists only the creatures before the pixie, the first of
// Armageddon's Blade's; creatures without a level are never listed. The
// quantity edits take as many digits as the largest stack has.
VA(0x00402b12, 0x3d5)
BOOL TArmyDlg::OnInitDialog()
{
    GetDlgItem(IDC_TYPE_STATIC)->SetWindowText(SArmyDlgText::kTypeStaticStr);
    GetDlgItem(IDC_QUANTITY_STATIC)->SetWindowText(SArmyDlgText::kQuantityStaticStr);
    GetDlgItem(IDC_SLOT1_STATIC)->SetWindowText(TFormattedString(SArmyDlgText::kSlotStaticFmtStr, 1));
    GetDlgItem(IDC_SLOT2_STATIC)->SetWindowText(TFormattedString(SArmyDlgText::kSlotStaticFmtStr, 2));
    GetDlgItem(IDC_SLOT3_STATIC)->SetWindowText(TFormattedString(SArmyDlgText::kSlotStaticFmtStr, 3));
    GetDlgItem(IDC_SLOT4_STATIC)->SetWindowText(TFormattedString(SArmyDlgText::kSlotStaticFmtStr, 4));
    GetDlgItem(IDC_SLOT5_STATIC)->SetWindowText(TFormattedString(SArmyDlgText::kSlotStaticFmtStr, 5));
    GetDlgItem(IDC_SLOT6_STATIC)->SetWindowText(TFormattedString(SArmyDlgText::kSlotStaticFmtStr, 6));
    GetDlgItem(IDC_SLOT7_STATIC)->SetWindowText(TFormattedString(SArmyDlgText::kSlotStaticFmtStr, 7));
    _m_bModified = false;
    _m_army = _m_originalArmy;
    CDialog::OnInitDialog();
    _m_numOccupiedStacks = 0;
    for (unsigned int stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++) {
        _TStackData& stack = _m_aStackData[stackNum];
        CComboBox& typeCombo = stack.m_typeCombo;
        stack.m_creatureType = _m_army[stackNum].getCreatureType();
        int index = typeCombo.AddString(kSelNoneStr);
        typeCombo.SetItemData(index, eCreatureNone);
        if (_m_army[stackNum].getCreatureType() == eCreatureNone)
            typeCombo.SetCurSel(index);
        unsigned int numCreatures = _m_mapVersion >= GAME_VERSION_AB ? kNumCreatureTypes : eCreaturePixie;
        for (unsigned int creature = 0; creature < numCreatures; creature++) {
            if (akCreatureTypeTraits[creature].level >= 0)
                addCreatureTypeToComboBox(typeCombo, TCreatureType(creature));
        }
        if (_m_mapVersion >= GAME_VERSION_AB && _m_bRandomCreatures) {
            for (unsigned int random = 0; random < kNumRandomCreatureTypes; random++) {
                index = typeCombo.AddString(akRandomCreatureTraits[random].m_name);
                typeCombo.SetItemData(index, akRandomCreatureTraits[random].m_creatureType);
            }
        }
        for (index = 0; typeCombo.GetItemData(index) != _m_army[stackNum].getCreatureType(); index++)
            ;
        typeCombo.SetCurSel(index);
        stack.m_quantityEdit.LimitText(TDigits<TCreatureStack::s_kMaxQuantity>::getDigits());
        stack.m_quantitySpin.SetRange(1, TCreatureStack::s_kMaxQuantity);
        if (_m_army[stackNum].getCreatureType() != eCreatureNone) {
            _m_numOccupiedStacks++;
            CString text;
            text.Format("%d", _m_army[stackNum].getQuantity());
            stack.m_quantityEdit.SetWindowText(text);
        } else {
            stack.m_quantitySpin.EnableWindow(FALSE);
            stack.m_quantityEdit.SetWindowText("");
            stack.m_quantityEdit.EnableWindow(FALSE);
        }
    }
    return TRUE;
}

// Write the slots into the edited army. A disabled dialog read its
// quantities when it was disabled.
VA(0x00402f1d, 0x76)
void TArmyDlg::OnOK()
{
    if (IsWindowEnabled())
        _retrieveStackQuantities();
    for (unsigned int stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++) {
        assert((_m_aStackData[stackNum].m_creatureType == eCreatureNone && _m_aStackData[stackNum].m_quantity == 0) || (_m_aStackData[stackNum].m_creatureType != eCreatureNone && _m_aStackData[stackNum].m_quantity > 0));
        _m_army[stackNum].setCreatureType(_m_aStackData[stackNum].m_creatureType);
        _m_army[stackNum].setQuantity(_m_aStackData[stackNum].m_quantity);
    }
    _m_bModified = _m_bModified || !(_m_army == _m_originalArmy);
}

// Enabling shows the slots' stacks again. Disabling reads the quantities,
// then shows every slot as empty and disables it; the stacks themselves are
// kept for OnOK.
//
// Evidence: Loki's OnEnable asserts each slot's quantity inside both loops
// (positive for a creature, zero for an empty slot).
VA(0x00402f93, 0x16d)
void TArmyDlg::OnEnable(BOOL bEnable)
{
    CDialog::OnEnable(bEnable);
    unsigned int stackNum;
    if (bEnable) {
        for (stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++) {
            _TStackData& stack = _m_aStackData[stackNum];
            CComboBox& typeCombo = stack.m_typeCombo;
            typeCombo.EnableWindow(TRUE);
            typeCombo.SetCurSel(findCreatureIndex(typeCombo, stack.m_creatureType));
            if (stack.m_creatureType != eCreatureNone) {
                assert(_m_aStackData[stackNum].m_quantity > 0);
                CString text;
                text.Format("%d", stack.m_quantity);
                stack.m_quantityEdit.SetWindowText(text);
                stack.m_quantityEdit.EnableWindow(TRUE);
                stack.m_quantitySpin.EnableWindow(TRUE);
            } else {
                assert(_m_aStackData[stackNum].m_quantity == 0);
            }
        }
    } else {
        _retrieveStackQuantities();
        for (stackNum = 0; stackNum < _s_kNumCreatureStacks; stackNum++) {
            _TStackData& stack = _m_aStackData[stackNum];
            CComboBox& typeCombo = stack.m_typeCombo;
            if (stack.m_creatureType != eCreatureNone) {
                assert(_m_aStackData[stackNum].m_quantity > 0);
                typeCombo.SetCurSel(findCreatureIndex(typeCombo, eCreatureNone));
                stack.m_quantitySpin.EnableWindow(FALSE);
                stack.m_quantityEdit.SetWindowText("");
                stack.m_quantityEdit.EnableWindow(FALSE);
            } else {
                assert(_m_aStackData[stackNum].m_quantity == 0);
            }
            typeCombo.EnableWindow(FALSE);
        }
    }
}

VA(0x00403100, 0x8)
void TArmyDlg::OnSelChangeTypeCombo1()
{
    _onSelChangeTypeCombo(0);
}

VA(0x00403108, 0x8)
void TArmyDlg::OnSelChangeTypeCombo2()
{
    _onSelChangeTypeCombo(1);
}

VA(0x00403110, 0x8)
void TArmyDlg::OnSelChangeTypeCombo3()
{
    _onSelChangeTypeCombo(2);
}

VA(0x00403118, 0x8)
void TArmyDlg::OnSelChangeTypeCombo4()
{
    _onSelChangeTypeCombo(3);
}

VA(0x00403120, 0x8)
void TArmyDlg::OnSelChangeTypeCombo5()
{
    _onSelChangeTypeCombo(4);
}

VA(0x00403128, 0x8)
void TArmyDlg::OnSelChangeTypeCombo6()
{
    _onSelChangeTypeCombo(5);
}

VA(0x00403130, 0x8)
void TArmyDlg::OnSelChangeTypeCombo7()
{
    _onSelChangeTypeCombo(6);
}

VA(0x00403138, 0x8)
void TArmyDlg::OnKillFocusQtyEdit1()
{
    _onKillFocusQtyEdit(0);
}

VA(0x00403140, 0x8)
void TArmyDlg::OnKillFocusQtyEdit2()
{
    _onKillFocusQtyEdit(1);
}

VA(0x00403148, 0x8)
void TArmyDlg::OnKillFocusQtyEdit3()
{
    _onKillFocusQtyEdit(2);
}

VA(0x00403150, 0x8)
void TArmyDlg::OnKillFocusQtyEdit4()
{
    _onKillFocusQtyEdit(3);
}

VA(0x00403158, 0x8)
void TArmyDlg::OnKillFocusQtyEdit5()
{
    _onKillFocusQtyEdit(4);
}

VA(0x00403160, 0x8)
void TArmyDlg::OnKillFocusQtyEdit6()
{
    _onKillFocusQtyEdit(5);
}

VA(0x00403168, 0x8)
void TArmyDlg::OnKillFocusQtyEdit7()
{
    _onKillFocusQtyEdit(6);
}
