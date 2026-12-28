// The resource quantities dialog. A taken quantity is negative; it shows as
// its magnitude with the take radio set.
#include "Editor/common.h"

#include <stdio.h>

#include "Editor/Digits.h"
#include "Editor/MapEditorText.h"
#include "Editor/ResourceQuantitiesDlg.h"

// The edit, spin and give radio of each resource; the take radio follows
// the give radio in its group.
struct TResourceControlIDs {
    i32 m_editID;
    i32 m_spinID;
    i32 m_giveRadioID;
};

static const TResourceControlIDs g_resourceQuantityControlIds[kNumGameResourceTypes] = {
    { IDC_RESOURCE1_EDIT, IDC_RESOURCE1_SPIN, IDC_RESOURCE1_GIVE_RADIO },
    { IDC_RESOURCE2_EDIT, IDC_RESOURCE2_SPIN, IDC_RESOURCE2_GIVE_RADIO },
    { IDC_RESOURCE3_EDIT, IDC_RESOURCE3_SPIN, IDC_RESOURCE3_GIVE_RADIO },
    { IDC_RESOURCE4_EDIT, IDC_RESOURCE4_SPIN, IDC_RESOURCE4_GIVE_RADIO },
    { IDC_RESOURCE5_EDIT, IDC_RESOURCE5_SPIN, IDC_RESOURCE5_GIVE_RADIO },
    { IDC_RESOURCE6_EDIT, IDC_RESOURCE6_SPIN, IDC_RESOURCE6_GIVE_RADIO },
    { IDC_RESOURCE7_EDIT, IDC_RESOURCE7_SPIN, IDC_RESOURCE7_GIVE_RADIO }
};

// The highest number that the arrows reach, that of Windows' own spin; a
// higher one can be typed.
static const i32 kMaxSpinQuantity = 0x7fff;

TResourceQuantitiesDlg::TResourceQuantitiesDlg(const TResourceQuantities& resourceQuantities)
    : Dialog(TResourceQuantitiesDlg::IDD),
      _m_originalQuantities(resourceQuantities),
      _m_bModified(false)
{
    for (u32 i = 0; i < kNumGameResourceTypes; i++) {
        _m_aControls[i].m_pEdit = &get<dialogs::Edit>(g_resourceQuantityControlIds[i].m_editID);
        _m_aControls[i].m_pSpin = &get<dialogs::Spin>(g_resourceQuantityControlIds[i].m_spinID);
        _m_aControls[i].m_take = 0;
        bindRadio(g_resourceQuantityControlIds[i].m_giveRadioID, _m_aControls[i].m_take);
    }
}

void TResourceQuantitiesDlg::onInit()
{
    control(IDC_RESOURCE1_STATIC).setText(SResourceQuantitiesDlgText::kRes1StaticStr);
    control(IDC_RESOURCE2_STATIC).setText(SResourceQuantitiesDlgText::kRes2StaticStr);
    control(IDC_RESOURCE3_STATIC).setText(SResourceQuantitiesDlgText::kRes3StaticStr);
    control(IDC_RESOURCE4_STATIC).setText(SResourceQuantitiesDlgText::kRes4StaticStr);
    control(IDC_RESOURCE5_STATIC).setText(SResourceQuantitiesDlgText::kRes5StaticStr);
    control(IDC_RESOURCE6_STATIC).setText(SResourceQuantitiesDlgText::kRes6StaticStr);
    control(IDC_RESOURCE7_STATIC).setText(SResourceQuantitiesDlgText::kRes7StaticStr);
    control(IDC_RESOURCE1_GIVE_RADIO).setText(SResourceQuantitiesDlgText::kGiveRadioStr);
    control(IDC_RESOURCE2_GIVE_RADIO).setText(SResourceQuantitiesDlgText::kGiveRadioStr);
    control(IDC_RESOURCE3_GIVE_RADIO).setText(SResourceQuantitiesDlgText::kGiveRadioStr);
    control(IDC_RESOURCE4_GIVE_RADIO).setText(SResourceQuantitiesDlgText::kGiveRadioStr);
    control(IDC_RESOURCE5_GIVE_RADIO).setText(SResourceQuantitiesDlgText::kGiveRadioStr);
    control(IDC_RESOURCE6_GIVE_RADIO).setText(SResourceQuantitiesDlgText::kGiveRadioStr);
    control(IDC_RESOURCE7_GIVE_RADIO).setText(SResourceQuantitiesDlgText::kGiveRadioStr);
    control(IDC_RESOURCE1_TAKE_RADIO).setText(SResourceQuantitiesDlgText::kTakeRadioStr);
    control(IDC_RESOURCE2_TAKE_RADIO).setText(SResourceQuantitiesDlgText::kTakeRadioStr);
    control(IDC_RESOURCE3_TAKE_RADIO).setText(SResourceQuantitiesDlgText::kTakeRadioStr);
    control(IDC_RESOURCE4_TAKE_RADIO).setText(SResourceQuantitiesDlgText::kTakeRadioStr);
    control(IDC_RESOURCE5_TAKE_RADIO).setText(SResourceQuantitiesDlgText::kTakeRadioStr);
    control(IDC_RESOURCE6_TAKE_RADIO).setText(SResourceQuantitiesDlgText::kTakeRadioStr);
    control(IDC_RESOURCE7_TAKE_RADIO).setText(SResourceQuantitiesDlgText::kTakeRadioStr);
    _m_bModified = false;
    _m_resourceQuantities = _m_originalQuantities;
    u32 type;
    for (type = 0; type < kNumGameResourceTypes; type++)
        _m_aControls[type].m_take = _m_resourceQuantities.get(TGameResourceType(type)) < 0;
    Dialog::onInit();
    for (type = 0; type < kNumGameResourceTypes; type++) {
        _m_aControls[type].m_pEdit->setLimit(TDigits<TResourceQuantities::s_kMax>::getDigits());
        i32 quantity = _m_resourceQuantities.get(TGameResourceType(type));
        if (quantity < 0)
            quantity = -quantity;
        _m_aControls[type].m_pEdit->setText(to_string(quantity));
        _m_aControls[type].m_pSpin->setRange(0, kMaxSpinQuantity);
    }
}

// Take each typed quantity, negated when it is taken.
void TResourceQuantitiesDlg::onOK()
{
    Dialog::onOK();
    for (u32 type = 0; type < kNumGameResourceTypes; type++) {
        i32 quantity = 0;
        sscanf(_m_aControls[type].m_pEdit->text().c_str(), "%d", &quantity);
        if (_m_aControls[type].m_take)
            quantity = -quantity;
        _m_resourceQuantities.set(TGameResourceType(type), quantity);
    }
    _m_bModified = _m_bModified || _m_resourceQuantities != _m_originalQuantities;
}
