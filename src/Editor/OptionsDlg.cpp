// The options dialog. The autosave check enables the controls after it up to
// OK and fills the period with its default of 5 minutes; the period is kept
// within 1..60 minutes, and 0 turns autosave off.
#include "Editor/OptionsDlg.h"
#include "terrain.h"

#include <stdlib.h>
#include <string>

#include "terrainplacement.h"
#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/MapEditorText.h"
#include "Editor/Options.h"

TOptionsDlg::TOptionsDlg()
    : Dialog(TOptionsDlg::IDD),
      _m_bRepaint(0),
      _m_autosaveMinutes(SOptions::kAutosaveMinutes),
      _m_specialTileFrequency(SOptions::kSpecialTileFrequency)
{
    bindCheck(IDC_REPAINT_CHECK, _m_bRepaint);
    onClick(IDC_AUTOSAVE_CHECK, &TOptionsDlg::OnAutosaveCheck);
    onFocusLost(IDC_AUTOSAVE_MINUTES_EDIT, &TOptionsDlg::OnKillFocusMinutesEdit);
}

// Name the controls and show the saved settings; without autosave the
// controls after its check are disabled. The repaint check starts clear.
void TOptionsDlg::onInit()
{
    setText(kOptionsCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).remove();
    control(IDC_TILE_FREQUENCY_STATIC).setText(SOptionsDlgText::kTileFrequencyStaticStr);
    control(IDC_TILE_FREQUENCY_NONE_STATIC).setText(SOptionsDlgText::kNoneStaticStr);
    control(IDC_TILE_FREQUENCY_LOTS_STATIC).setText(SOptionsDlgText::kLotsStaticStr);
    control(IDC_REPAINT_CHECK).setText(SOptionsDlgText::kRepaintCheckStr);
    control(IDC_AUTOSAVE_OPTIONS_STATIC).setText(SOptionsDlgText::kAutosaveOptionsStaticStr);
    control(IDC_AUTOSAVE_CHECK).setText(SOptionsDlgText::kEnableAutosaveCheckStr);
    control(IDC_AUTOSAVE_EVERY_STATIC).setText(SOptionsDlgText::kAutosaveEveryStaticStr);
    control(IDC_AUTOSAVE_MINUTES_STATIC).setText(SOptionsDlgText::kMinutesStaticStr);
    Dialog::onInit();
    _m_minutesEdit.setLimit(TDigits<SOptions::kMaxAutosaveMinutes>::getDigits());
    _m_minutesSpin.setRange(1, SOptions::kMaxAutosaveMinutes);
    _m_autosaveCheck.setCheck(_m_autosaveMinutes > 0);
    if (_m_autosaveMinutes > 0)
        _m_minutesEdit.setText(std::to_string(_m_autosaveMinutes));
    else
        _enableMinutes(false);
    _m_frequencySlider.setRange(0, TTerrainPlacementOp::s_kMaxSpecialTileFrequency);
    _m_frequencySlider.setPosition(_m_specialTileFrequency);
}

void TOptionsDlg::onOK()
{
    Dialog::onOK();
    _m_autosaveMinutes = _m_autosaveCheck.check() ? _getMinutes() : 0;
    _m_specialTileFrequency = _m_frequencySlider.position();
}

// The typed period, within its limits.
i32 TOptionsDlg::_getMinutes() const
{
    return ::clamp<i32>(1, atoi(_m_minutesEdit.text().c_str()), SOptions::kMaxAutosaveMinutes);
}

void TOptionsDlg::_enableMinutes(bool bEnable)
{
    for (dialogs::Control* pControl = _m_autosaveCheck.next(); pControl->id() != IDOK; pControl = pControl->next())
        pControl->enable(bEnable);
}

// Enable the period controls with autosave, showing 5 minutes, or disable
// them showing 0.
void TOptionsDlg::OnAutosaveCheck()
{
    const bool bAutosave = _m_autosaveCheck.check() != 0;
    _enableMinutes(bAutosave);
    _m_minutesEdit.setText(bAutosave ? "5" : "0");
}

// Clamp the typed period when the edit loses the focus.
void TOptionsDlg::OnKillFocusMinutesEdit()
{
    _m_minutesEdit.setText(std::to_string(_getMinutes()));
}
