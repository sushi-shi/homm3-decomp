// The creatures page of the town event sheet: a 0..s_kMax growth bonus for
// each creature generator. Each label's text in the dialog's table is a
// format for the generator's base and upgraded creature names.
#include "Editor/common.h"

#include <assert.h>
#include <stdio.h>

#include "Editor/Digits.h"
#include "Editor/EditTownEventCreaturesPage.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"

// Each generator's label, bonus edit and bonus spin.
static const i32 g_generatorControlIds[TTown::s_kNumGeneratorTypes][3] = {
    { IDC_GENERATOR1_STATIC, IDC_QTY_EDIT1, IDC_QTY_SPIN1 },
    { IDC_GENERATOR2_STATIC, IDC_QTY_EDIT2, IDC_QTY_SPIN2 },
    { IDC_GENERATOR3_STATIC, IDC_QTY_EDIT3, IDC_QTY_SPIN3 },
    { IDC_GENERATOR4_STATIC, IDC_QTY_EDIT4, IDC_QTY_SPIN4 },
    { IDC_GENERATOR5_STATIC, IDC_QTY_EDIT5, IDC_QTY_SPIN5 },
    { IDC_GENERATOR6_STATIC, IDC_QTY_EDIT6, IDC_QTY_SPIN6 },
    { IDC_GENERATOR7_STATIC, IDC_QTY_EDIT7, IDC_QTY_SPIN7 }
};

TEditTownEventCreaturesPage::TEditTownEventCreaturesPage(const TTown::TTimedEvent& event, TTownType townType)
    : Page(TEditTownEventCreaturesPage::IDD),
      _m_event(event),
      _m_townType(townType),
      _m_bModified(false)
{
    assert(townType >= 0 && townType <= kNumTownTypes);
    setText(kCreaturesPageCaptionStr);
    for (u32 i = 0; i < TTown::s_kNumGeneratorTypes; i++) {
        _m_aGeneratorControls[i].m_pNameStatic = &get<dialogs::Text>(g_generatorControlIds[i][0]);
        _m_aGeneratorControls[i].m_pBonusEdit = &get<dialogs::Edit>(g_generatorControlIds[i][1]);
        _m_aGeneratorControls[i].m_pBonusSpin = &get<dialogs::Spin>(g_generatorControlIds[i][2]);
    }
}

void TEditTownEventCreaturesPage::onInit()
{
    control(IDC_GENERATOR_NO_STATIC).setText(SEditTownEventCreaturesPageText::kGeneratorNoStaticStr);
    control(IDC_QUANTITY_STATIC).setText(SEditTownEventCreaturesPageText::kQuantityStaticStr);
    control(IDC_NOTE_STATIC).setText(SEditTownEventCreaturesPageText::kNoteStaticStr);
    _m_bModified = false;
    _m_generatorBonuses = _m_event.getGeneratorBonuses();
    Page::onInit();
    for (u32 i = 0; i < TTown::s_kNumGeneratorTypes; i++) {
        const std::string nameFormat = _m_aGeneratorControls[i].m_pNameStatic->text();
        const TTownGeneratorTraits* pTraits = TTown::s_akTypeTraits[_m_townType].m_apGeneratorTraits[i];
        _m_aGeneratorControls[i].m_pNameStatic->setText(
            TFormattedStdString(nameFormat.c_str(), pTraits->getBaseCreatureName(), pTraits->getUpgradeCreatureName()));
        _m_aGeneratorControls[i].m_pBonusEdit->setLimit(TDigits<TTown::TGeneratorBonuses::s_kMax>::getDigits());
        _m_aGeneratorControls[i].m_pBonusEdit->setText(to_string(i32(_m_generatorBonuses.get(TTown::TGeneratorType(i)))));
        _m_aGeneratorControls[i].m_pBonusSpin->setRange(0, TTown::TGeneratorBonuses::s_kMax);
    }
}

void TEditTownEventCreaturesPage::onOK()
{
    Page::onOK();
    for (u32 i = 0; i < TTown::s_kNumGeneratorTypes; i++) {
        i32 bonus = 0;
        sscanf(_m_aGeneratorControls[i].m_pBonusEdit->text().c_str(), "%d", &bonus);
        _m_generatorBonuses.set(TTown::TGeneratorType(i), bonus);
    }
    _m_bModified = _m_bModified || _m_generatorBonuses != _m_event.getGeneratorBonuses();
}
