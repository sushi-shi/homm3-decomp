// The general page of the monster property sheet. A quantity of 0 is
// random: the edit shows nothing and is disabled; entering 0 selects random.
#include "Editor/stdafx.h"
#include "Editor/common.h"
#include "terrain.h"

#include <stdio.h>

#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/MonsterPropsGeneralPage.h"

TMonsterPropsGeneralPage::TMonsterPropsGeneralPage(TMonster* pMonster, EGameVersion mapVersion)
    : CPropertyPage(TMonsterPropsGeneralPage::IDD),
      _m_pMonster(pMonster),
      _m_mapVersion(mapVersion),
      _m_bModified(false)
{
    _m_typeName = _T("");
    _m_disposition = -1;
    _m_message = _T("");
    _m_quantityChoice = -1;
    _m_bNeverFlees = FALSE;
    _m_bNeverGrows = FALSE;
    m_psp.pszTitle = m_strCaption = kGeneralPageCaptionStr;
    m_psp.dwFlags |= PSP_USETITLE;
}

TMonsterPropsGeneralPage::~TMonsterPropsGeneralPage()
{
}

void TMonsterPropsGeneralPage::DoDataExchange(CDataExchange* pDX)
{
    DDX_Control(pDX, IDC_QUANTITY_SPIN, _m_quantitySpin);
    DDX_Control(pDX, IDC_QUANTITY_EDIT, _m_quantityEdit);
    DDX_Control(pDX, IDC_MESSAGE_EDIT, _m_messageEdit);
    DDX_Text(pDX, IDC_CREATURE_TYPE_STATIC, _m_typeName);
    DDX_Radio(pDX, IDC_COMPLIANT_RADIO, _m_disposition);
    DDX_Text(pDX, IDC_MESSAGE_EDIT, _m_message);
    DDX_Radio(pDX, IDC_RANDOM_QTY_RADIO, _m_quantityChoice);
    DDX_Check(pDX, IDC_NEVER_FLEES_CHECK, _m_bNeverFlees);
    DDX_Check(pDX, IDC_NEVER_GROWS_CHECK, _m_bNeverGrows);
}

BEGIN_MESSAGE_MAP(TMonsterPropsGeneralPage, CPropertyPage)
    ON_EN_KILLFOCUS(IDC_QUANTITY_EDIT, OnKillFocusQuantityEdit)
    ON_BN_CLICKED(IDC_RANDOM_QTY_RADIO, OnRandomQtyRadio)
    ON_BN_CLICKED(IDC_CUSTOM_QTY_RADIO, OnCustomQtyRadio)
END_MESSAGE_MAP()

// Load the monster into the controls; the message edit shows Windows line
// breaks, and on a Restoration of Erathia map is limited in length.
BOOL TMonsterPropsGeneralPage::OnInitDialog()
{
    GetDlgItem(IDC_TYPE_STATIC)->SetWindowText(SMonsterPropsGeneralPageText::kTypeStaticStr);
    GetDlgItem(IDC_QUANTITY_STATIC)->SetWindowText(SMonsterPropsGeneralPageText::kQuantityStaticStr);
    GetDlgItem(IDC_RANDOM_QTY_RADIO)->SetWindowText(SMonsterPropsGeneralPageText::kRandomQtyRadioStr);
    GetDlgItem(IDC_CUSTOM_QTY_RADIO)->SetWindowText(SMonsterPropsGeneralPageText::kCustomQtyRadioStr);
    GetDlgItem(IDC_NEVER_GROWS_CHECK)->SetWindowText(SMonsterPropsGeneralPageText::kNeverGrowsCheckStr);
    GetDlgItem(IDC_DISPOSITION_STATIC)->SetWindowText(SMonsterPropsGeneralPageText::kDispositionStaticStr);
    GetDlgItem(IDC_COMPLIANT_RADIO)->SetWindowText(SMonsterPropsGeneralPageText::kDispositionCompliantRadioStr);
    GetDlgItem(IDC_FRIENDLY_RADIO)->SetWindowText(SMonsterPropsGeneralPageText::kDispositionFriendlyRadioStr);
    GetDlgItem(IDC_AGGRESSIVE_RADIO)->SetWindowText(SMonsterPropsGeneralPageText::kDispositionAggressiveRadioStr);
    GetDlgItem(IDC_HOSTILE_RADIO)->SetWindowText(SMonsterPropsGeneralPageText::kDispositionHostileRadioStr);
    GetDlgItem(IDC_SAVAGE_RADIO)->SetWindowText(SMonsterPropsGeneralPageText::kDispositionSavageRadioStr);
    GetDlgItem(IDC_NEVER_FLEES_CHECK)->SetWindowText(SMonsterPropsGeneralPageText::kNeverFleesCheckStr);
    GetDlgItem(IDC_MESSAGE_STATIC)->SetWindowText(SMonsterPropsGeneralPageText::kMessageStaticStr);
    _m_bModified = false;
    _m_typeName = _m_pMonster->getTypeName().c_str();
    _m_quantity = _m_pMonster->getQuantity();
    _m_quantityChoice = _m_quantity > 0;
    _m_disposition = _m_pMonster->getDisposition();
    _m_bNeverFlees = _m_pMonster->getBNeverFlees();
    _m_bNeverGrows = _m_pMonster->getBNeverGrows();
    _m_message = _m_pMonster->getMessage().c_str();
    _m_message.Replace("\n", "\r\n");
    CPropertyPage::OnInitDialog();
    _m_quantityEdit.LimitText(TDigits<TMonster::s_kMaxQuantity>::getDigits());
    _m_quantitySpin.SetRange(1, TMonster::s_kMaxQuantity);
    if (_m_quantityChoice) {
        CString text;
        text.Format("%d", _m_quantity);
        _m_quantityEdit.SetWindowText(text);
    } else {
        _m_quantityEdit.SetWindowText("");
        _m_quantitySpin.EnableWindow(FALSE);
        _m_quantityEdit.EnableWindow(FALSE);
    }
    if (_m_mapVersion == GAME_VERSION_ROE)
        _m_messageEdit.LimitText(TMonster::s_kMaxMessageLen);
    return TRUE;
}

// Take the quantity (0 for random, at most the maximum) and note whether any
// field differs from the monster's.
void TMonsterPropsGeneralPage::OnOK()
{
    CPropertyPage::OnOK();
    _m_message.Replace("\r\n", "\n");
    if (_m_quantityChoice) {
        i32 value = 0;
        CString text;
        _m_quantityEdit.GetWindowText(text);
        sscanf(text, "%d", &value);
        _m_quantity = ::clamp(0U, u32(value), u32(TMonster::s_kMaxQuantity));
    } else {
        _m_quantity = 0;
    }
    _m_bModified = _m_bModified || _m_quantity != _m_pMonster->getQuantity()
                   || _m_disposition != _m_pMonster->getDisposition()
                   || (_m_bNeverFlees != FALSE) != _m_pMonster->getBNeverFlees()
                   || (_m_bNeverGrows != FALSE) != _m_pMonster->getBNeverGrows()
                   || std::string(_m_message) != _m_pMonster->getMessage();
}

// A typed 0 switches to a random quantity.
//
// Retail bug: showing the random quantity puts the page's other fields back
// too. A message, disposition or flag changed since the page came to the
// front, or since the last change between a random and a custom quantity, is
// lost.
void TMonsterPropsGeneralPage::OnKillFocusQuantityEdit()
{
    i32 value = 0;
    CString text;
    _m_quantityEdit.GetWindowText(text);
    sscanf(text, "%d", &value);
    if (value == 0) {
#if HOMM3_FIX_BUGS
        // The other fields keep what was typed.
        UpdateData(TRUE);
#endif
        _m_quantityChoice = 0;
        UpdateData(FALSE);
        _m_quantityEdit.SetWindowText("");
        _m_quantitySpin.EnableWindow(FALSE);
        _m_quantityEdit.EnableWindow(FALSE);
    } else if (value > TMonster::s_kMaxQuantity) {
        text.Format("%d", TMonster::s_kMaxQuantity);
        _m_quantityEdit.SetWindowText(text);
    }
}

void TMonsterPropsGeneralPage::OnRandomQtyRadio()
{
    if (_m_quantityChoice) {
        UpdateData(TRUE);
        if (!_m_quantityChoice) {
            _m_quantityEdit.SetWindowText("");
            _m_quantitySpin.EnableWindow(FALSE);
            _m_quantityEdit.EnableWindow(FALSE);
        }
    }
}

// A custom quantity starts at 1.
void TMonsterPropsGeneralPage::OnCustomQtyRadio()
{
    if (!_m_quantityChoice) {
        UpdateData(TRUE);
        if (_m_quantityChoice) {
            _m_quantityEdit.EnableWindow(TRUE);
            _m_quantitySpin.EnableWindow(TRUE);
            _m_quantityEdit.SetWindowText("1");
        }
    }
}
