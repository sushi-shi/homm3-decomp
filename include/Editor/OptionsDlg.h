// The options dialog: the special tile frequency slider, the repaint check
// and the autosave period. The caller reads the chosen values through the
// getters.
#ifndef HOMM3_EDITOR_OPTIONSDLG_H
#define HOMM3_EDITOR_OPTIONSDLG_H

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TOptionsDlg : public dialogs::Dialog {
public:
    TOptionsDlg();

    bool getBRepaint() const { return _m_bRepaint != 0; }
    u32 getAutosaveMinutes() const { return _m_autosaveMinutes; }
    u32 getSpecialTileFrequency() const { return _m_specialTileFrequency; }

    enum { IDD = IDD_OPTIONS };

protected:
    void onInit() override;
    void onOK() override;

private:
    void OnAutosaveCheck();
    void OnKillFocusMinutesEdit();

    void _enableMinutes(bool bEnable);
    i32 _getMinutes() const;

    dialogs::Gauge& _m_frequencySlider = get<dialogs::Gauge>(IDC_TILE_FREQUENCY_SLIDER);
    dialogs::Spin& _m_minutesSpin = get<dialogs::Spin>(IDC_AUTOSAVE_MINUTES_SPIN);
    dialogs::Edit& _m_minutesEdit = get<dialogs::Edit>(IDC_AUTOSAVE_MINUTES_EDIT);
    dialogs::Button& _m_autosaveCheck = get<dialogs::Button>(IDC_AUTOSAVE_CHECK);
    i32 _m_bRepaint;
    u32 _m_autosaveMinutes;
    u32 _m_specialTileFrequency;
};

#endif
