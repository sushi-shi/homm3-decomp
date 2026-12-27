// The grail's placement radius dialog. run() stores the radius on OK;
// leaving the edit clamps a too large radius.
#include "Editor/common.h"

#include <stdio.h>

#include "Editor/Clamp.h"
#include "Editor/Digits.h"
#include "Editor/FormattedStdString.h"
#include "Editor/HolyGrailPropsDlg.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"

THolyGrailPropsDlg::THolyGrailPropsDlg(THolyGrail* pHolyGrail)
    : Dialog(THolyGrailPropsDlg::IDD),
      _m_pHolyGrail(pHolyGrail),
      _m_radius(0),
      _m_bModified(false)
{
    onFocusLost(IDC_RADIUS_EDIT, &THolyGrailPropsDlg::OnKillFocusRadiusEdit);
}

i32 THolyGrailPropsDlg::run()
{
    i32 result = Dialog::run();
    if (result == IDOK)
        _m_pHolyGrail->setRadius(_m_radius);
    return result;
}

void THolyGrailPropsDlg::onInit()
{
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pHolyGrail->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_RADIUS_STATIC).setText(kPlacementRadiusStaticStr);
    _m_bModified = false;
    _m_radius = _m_pHolyGrail->getRadius();
    Dialog::onInit();
    _m_radiusEdit.setLimit(TDigits<THolyGrail::s_kMaxRadius>::getDigits());
    _m_radiusEdit.setText(to_string(_m_radius));
    _m_radiusSpin.setRange(0, THolyGrail::s_kMaxRadius);
}

// Read the radius, pulled into range. The value is taken as unsigned, so
// a negative one becomes the largest radius.
void THolyGrailPropsDlg::onOK()
{
    Dialog::onOK();
    i32 value = 0;
    sscanf(_m_radiusEdit.text().c_str(), "%d", &value);
    _m_radius = ::clamp(0U, u32(value), u32(THolyGrail::s_kMaxRadius));
    _m_bModified = _m_bModified || _m_radius != _m_pHolyGrail->getRadius();
}

void THolyGrailPropsDlg::OnKillFocusRadiusEdit()
{
    i32 value = 0;
    sscanf(_m_radiusEdit.text().c_str(), "%d", &value);
    if (value > THolyGrail::s_kMaxRadius)
        _m_radiusEdit.setText(to_string(THolyGrail::s_kMaxRadius));
}
