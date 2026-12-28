// The general page of the monster property sheet. A quantity of 0 is
// random: the edit shows nothing and is disabled; entering 0 selects random.
#include "Editor/common.h"

#include <stdio.h>

#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/MonsterPropsGeneralPage.h"
#include "Editor/StringUtil.h"

TMonsterPropsGeneralPage::TMonsterPropsGeneralPage(TMonster* pMonster, EGameVersion mapVersion)
    : Page(TMonsterPropsGeneralPage::IDD),
      _m_pMonster(pMonster),
      _m_mapVersion(mapVersion),
      _m_bModified(false),
      _m_quantity(0)
{
    _m_disposition = -1;
    _m_quantityChoice = -1;
    _m_bNeverFlees = 0;
    _m_bNeverGrows = 0;
    setText(kGeneralPageCaptionStr);
    bindText(IDC_CREATURE_TYPE_STATIC, _m_typeName);
    bindRadio(IDC_COMPLIANT_RADIO, _m_disposition);
    bindText(IDC_MESSAGE_EDIT, _m_message);
    bindRadio(IDC_RANDOM_QTY_RADIO, _m_quantityChoice);
    bindCheck(IDC_NEVER_FLEES_CHECK, _m_bNeverFlees);
    bindCheck(IDC_NEVER_GROWS_CHECK, _m_bNeverGrows);
    onFocusLost(IDC_QUANTITY_EDIT, &TMonsterPropsGeneralPage::OnKillFocusQuantityEdit);
    onClick(IDC_RANDOM_QTY_RADIO, &TMonsterPropsGeneralPage::OnRandomQtyRadio);
    onClick(IDC_CUSTOM_QTY_RADIO, &TMonsterPropsGeneralPage::OnCustomQtyRadio);
}

// Load the monster into the controls; the message edit shows Windows line
// breaks, and on a Restoration of Erathia map is limited in length.
void TMonsterPropsGeneralPage::onInit()
{
    control(IDC_TYPE_STATIC).setText(SMonsterPropsGeneralPageText::kTypeStaticStr);
    control(IDC_QUANTITY_STATIC).setText(SMonsterPropsGeneralPageText::kQuantityStaticStr);
    control(IDC_RANDOM_QTY_RADIO).setText(SMonsterPropsGeneralPageText::kRandomQtyRadioStr);
    control(IDC_CUSTOM_QTY_RADIO).setText(SMonsterPropsGeneralPageText::kCustomQtyRadioStr);
    control(IDC_NEVER_GROWS_CHECK).setText(SMonsterPropsGeneralPageText::kNeverGrowsCheckStr);
    control(IDC_DISPOSITION_STATIC).setText(SMonsterPropsGeneralPageText::kDispositionStaticStr);
    control(IDC_COMPLIANT_RADIO).setText(SMonsterPropsGeneralPageText::kDispositionCompliantRadioStr);
    control(IDC_FRIENDLY_RADIO).setText(SMonsterPropsGeneralPageText::kDispositionFriendlyRadioStr);
    control(IDC_AGGRESSIVE_RADIO).setText(SMonsterPropsGeneralPageText::kDispositionAggressiveRadioStr);
    control(IDC_HOSTILE_RADIO).setText(SMonsterPropsGeneralPageText::kDispositionHostileRadioStr);
    control(IDC_SAVAGE_RADIO).setText(SMonsterPropsGeneralPageText::kDispositionSavageRadioStr);
    control(IDC_NEVER_FLEES_CHECK).setText(SMonsterPropsGeneralPageText::kNeverFleesCheckStr);
    control(IDC_MESSAGE_STATIC).setText(SMonsterPropsGeneralPageText::kMessageStaticStr);
    _m_bModified = false;
    _m_typeName = _m_pMonster->getTypeName();
    _m_quantity = _m_pMonster->getQuantity();
    _m_quantityChoice = _m_quantity > 0;
    _m_disposition = _m_pMonster->getDisposition();
    _m_bNeverFlees = _m_pMonster->getBNeverFlees();
    _m_bNeverGrows = _m_pMonster->getBNeverGrows();
    _m_message = _m_pMonster->getMessage();
    replaceAll(_m_message, "\n", "\r\n");
    Page::onInit();
    _m_quantityEdit.setLimit(TDigits<TMonster::s_kMaxQuantity>::getDigits());
    _m_quantitySpin.setRange(1, TMonster::s_kMaxQuantity);
    if (_m_quantityChoice) {
        _m_quantityEdit.setText(to_string(i32(_m_quantity)));
    } else {
        _m_quantityEdit.setText("");
        _m_quantitySpin.enable(false);
        _m_quantityEdit.enable(false);
    }
    if (_m_mapVersion == GAME_VERSION_ROE)
        _m_messageEdit.setLimit(TMonster::s_kMaxMessageLen);
}

// Take the quantity (0 for random, at most the maximum) and note whether any
// field differs from the monster's.
void TMonsterPropsGeneralPage::onOK()
{
    Page::onOK();
    replaceAll(_m_message, "\r\n", "\n");
    if (_m_quantityChoice) {
        i32 value = 0;
        sscanf(_m_quantityEdit.text().c_str(), "%d", &value);
        _m_quantity = ::clamp(0U, u32(value), u32(TMonster::s_kMaxQuantity));
    } else {
        _m_quantity = 0;
    }
    _m_bModified = _m_bModified || _m_quantity != _m_pMonster->getQuantity()
                   || _m_disposition != _m_pMonster->getDisposition()
                   || getBNeverFlees() != _m_pMonster->getBNeverFlees()
                   || getBNeverGrows() != _m_pMonster->getBNeverGrows()
                   || _m_message != _m_pMonster->getMessage();
}

// A typed 0 switches to a random quantity.
// Retail bug: showing that puts the page's other fields back too. A message,
// disposition or flag changed since the page came to the front, or since the
// last change between a random and a custom quantity, is lost.
void TMonsterPropsGeneralPage::OnKillFocusQuantityEdit()
{
    i32 value = 0;
    sscanf(_m_quantityEdit.text().c_str(), "%d", &value);
    if (value == 0) {
#if HOMM3_FIX_BUGS
        // The other fields keep what was typed.
        takeValues();
#endif
        _m_quantityChoice = 0;
        showValues();
        _m_quantityEdit.setText("");
        _m_quantitySpin.enable(false);
        _m_quantityEdit.enable(false);
    } else if (value > TMonster::s_kMaxQuantity) {
        _m_quantityEdit.setText(to_string(TMonster::s_kMaxQuantity));
    }
}

void TMonsterPropsGeneralPage::OnRandomQtyRadio()
{
    if (_m_quantityChoice) {
        takeValues();
        if (!_m_quantityChoice) {
            _m_quantityEdit.setText("");
            _m_quantitySpin.enable(false);
            _m_quantityEdit.enable(false);
        }
    }
}

// A custom quantity starts at 1.
void TMonsterPropsGeneralPage::OnCustomQtyRadio()
{
    if (!_m_quantityChoice) {
        takeValues();
        if (_m_quantityChoice) {
            _m_quantityEdit.enable();
            _m_quantitySpin.enable();
            _m_quantityEdit.setText("1");
        }
    }
}
