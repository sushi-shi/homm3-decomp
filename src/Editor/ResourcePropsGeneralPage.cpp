// The general page of the resource property sheet. A quantity of 0 is
// random: the edit shows nothing and is disabled; entering 0 selects random.
// It works as the monster's general page does.
#include "Editor/common.h"

#include <stdio.h>

#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/ResourcePropsGeneralPage.h"
#include "Editor/StringUtil.h"

// The highest number that the arrows reach; a higher one can be typed.
static const i32 kMaxSpinQuantity = 0x7fff;

TResourcePropsGeneralPage::TResourcePropsGeneralPage(TGameResource* pResource, EGameVersion mapVersion)
    : Page(TResourcePropsGeneralPage::IDD),
      _m_pResource(pResource),
      _m_mapVersion(mapVersion),
      _m_quantity(0),
      _m_bModified(false)
{
    _m_quantityChoice = -1;
    setText(kGeneralPageCaptionStr);
    bindText(IDC_MESSAGE_EDIT, _m_message);
    bindRadio(IDC_RANDOM_QTY_RADIO, _m_quantityChoice);
    bindText(IDC_RESOURCE_TYPE_STATIC, _m_typeName);
    onClick(IDC_RANDOM_QTY_RADIO, &TResourcePropsGeneralPage::OnRandomQtyRadio);
    onClick(IDC_CUSTOM_QTY_RADIO, &TResourcePropsGeneralPage::OnCustomQtyRadio);
    onFocusLost(IDC_QUANTITY_EDIT, &TResourcePropsGeneralPage::OnKillFocusQuantityEdit);
}

// Load the resource into the controls; the message edit shows Windows line
// breaks, and on a Restoration of Erathia map is limited in length.
void TResourcePropsGeneralPage::onInit()
{
    control(IDC_TYPE_STATIC).setText(SResourcePropsGeneralPageText::kTypeStaticStr);
    control(IDC_QUANTITY_STATIC).setText(SResourcePropsGeneralPageText::kQuantityStaticStr);
    control(IDC_RANDOM_QTY_RADIO).setText(SResourcePropsGeneralPageText::kRandomQtyRadioStr);
    control(IDC_CUSTOM_QTY_RADIO).setText(SResourcePropsGeneralPageText::kCustomQtyRadioStr);
    control(IDC_QUANTITY_NOTE_STATIC).setText(SResourcePropsGeneralPageText::kQuantityNoteStaticStr);
    control(IDC_MESSAGE_STATIC).setText(SResourcePropsGeneralPageText::kMessageStaticStr);
    control(IDC_NOTE_STATIC).setText(SResourcePropsGeneralPageText::kNoteStaticStr);
    _m_bModified = false;
    _m_typeName = _m_pResource->getTypeName();
    _m_quantity = _m_pResource->getQuantity();
    _m_quantityChoice = _m_quantity > 0;
    _m_message = _m_pResource->getMessage();
    replaceAll(_m_message, "\n", "\r\n");
    Page::onInit();
    _m_quantityEdit.setLimit(TDigits<TGameResource::s_kMaxQuantity>::getDigits());
    _m_quantitySpin.setRange(1, kMaxSpinQuantity);
    if (_m_quantityChoice) {
        _m_quantityEdit.setText(to_string(i32(_m_quantity)));
    } else {
        _m_quantityEdit.setText("");
        _m_quantitySpin.enable(false);
        _m_quantityEdit.enable(false);
    }
    if (_m_mapVersion == GAME_VERSION_ROE)
        _m_messageEdit.setLimit(TTreasure::s_kMaxMessageLen);
}

// Take the quantity (0 for random, at most the maximum) and the message.
void TResourcePropsGeneralPage::onOK()
{
    Page::onOK();
    replaceAll(_m_message, "\r\n", "\n");
    if (_m_quantityChoice) {
        i32 value = 0;
        sscanf(_m_quantityEdit.text().c_str(), "%d", &value);
        _m_quantity = ::clamp(0U, u32(value), u32(TGameResource::s_kMaxQuantity));
    } else {
        _m_quantity = 0;
    }
    _m_bModified = _m_bModified || _m_quantity != _m_pResource->getQuantity()
                   || _m_message != _m_pResource->getMessage();
}

// A typed 0 switches to a random quantity.
// Retail bug: showing that puts the message back too, as on the monster's
// page.
void TResourcePropsGeneralPage::OnKillFocusQuantityEdit()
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
    } else if (value > TGameResource::s_kMaxQuantity) {
        _m_quantityEdit.setText(to_string(TGameResource::s_kMaxQuantity));
    }
}

void TResourcePropsGeneralPage::OnRandomQtyRadio()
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
void TResourcePropsGeneralPage::OnCustomQtyRadio()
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
