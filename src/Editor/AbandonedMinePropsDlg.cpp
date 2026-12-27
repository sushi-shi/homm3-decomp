// The abandoned mine's resources dialog. Unchecking the last checked
// resource checks the next one; run() stores the resources when OK
// changed them.
#include "Editor/common.h"

#include "Editor/AbandonedMinePropsDlg.h"
#include "Editor/FormattedStdString.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"

static const i32 g_resourceCheckIds[kNumGameResourceTypes] = {
    0,
    IDC_RES2_CHECK,
    IDC_RES3_CHECK,
    IDC_RES4_CHECK,
    IDC_RES5_CHECK,
    IDC_RES6_CHECK,
    IDC_RES7_CHECK
};

TAbandonedMinePropsDlg::TAbandonedMinePropsDlg(TAbandonedMine* pMine)
    : Dialog(TAbandonedMinePropsDlg::IDD),
      _m_pMine(pMine),
      _m_bModified(false),
      _m_numPotentialResources(0)
{
    onClick(IDC_RES2_CHECK, &TAbandonedMinePropsDlg::OnRes2Check);
    onClick(IDC_RES3_CHECK, &TAbandonedMinePropsDlg::OnRes3Check);
    onClick(IDC_RES4_CHECK, &TAbandonedMinePropsDlg::OnRes4Check);
    onClick(IDC_RES5_CHECK, &TAbandonedMinePropsDlg::OnRes5Check);
    onClick(IDC_RES6_CHECK, &TAbandonedMinePropsDlg::OnRes6Check);
    onClick(IDC_RES7_CHECK, &TAbandonedMinePropsDlg::OnRes7Check);
}

dialogs::Button& TAbandonedMinePropsDlg::_resourceCheck(u32 type)
{
    return get<dialogs::Button>(g_resourceCheckIds[type]);
}

// Note a resource check's new state. When the last checked resource is
// cleared, the next resource after it (wrapping round, wood skipped) is
// checked and noted in its place.
void TAbandonedMinePropsDlg::_onResourceCheck(u32 type)
{
    if (!_resourceCheck(type).check()) {
        if (!_m_abPotentialResource[type])
            return;
        _m_abPotentialResource.set(type, false);
        if (--_m_numPotentialResources != 0)
            return;
        u32 nextType = type;
        do {
            if (++nextType >= kNumGameResourceTypes)
                nextType = eResourceWood;
        } while (nextType == eResourceWood);
        _resourceCheck(nextType).setCheck(1);
        _onResourceCheck(nextType);
        return;
    }
    if (!_m_abPotentialResource[type]) {
        _m_abPotentialResource.set(type, true);
        ++_m_numPotentialResources;
    }
}

i32 TAbandonedMinePropsDlg::run()
{
    i32 result = Dialog::run();
    if (_m_bModified) {
        for (u32 type = 0; type < kNumGameResourceTypes; type++) {
            if (type != eResourceWood)
                _m_pMine->setBIsPotentialResource(TGameResourceType(type), _m_abPotentialResource[type]);
        }
    }
    return result;
}

void TAbandonedMinePropsDlg::onInit()
{
    setText(TFormattedStdString(kObjectPropertiesCaptionFmtStr, _m_pMine->getTypeName().c_str()));
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(ID_HELP).setText(kHelpStr);
    control(IDC_POTENTIAL_RESOURCES_GROUP).setText(SAbandonedMinePropsDlgText::kPotentialResourcesStaticStr);
    control(IDC_RES2_CHECK).setText(SAbandonedMinePropsDlgText::kRes2CheckStr);
    control(IDC_RES3_CHECK).setText(SAbandonedMinePropsDlgText::kRes3CheckStr);
    control(IDC_RES4_CHECK).setText(SAbandonedMinePropsDlgText::kRes4CheckStr);
    control(IDC_RES5_CHECK).setText(SAbandonedMinePropsDlgText::kRes5CheckStr);
    control(IDC_RES6_CHECK).setText(SAbandonedMinePropsDlgText::kRes6CheckStr);
    control(IDC_RES7_CHECK).setText(SAbandonedMinePropsDlgText::kRes7CheckStr);
    _m_bModified = false;
    _m_numPotentialResources = _m_pMine->getNumPotentialResources();
    u32 type;
    for (type = 0; type < kNumGameResourceTypes; type++) {
        if (type != eResourceWood)
            _m_abPotentialResource[type] = _m_pMine->getBIsPotentialResource(TGameResourceType(type));
    }
    Dialog::onInit();
    for (type = 0; type < kNumGameResourceTypes; type++) {
        if (type != eResourceWood)
            _resourceCheck(type).setCheck(_m_abPotentialResource[type]);
    }
}

void TAbandonedMinePropsDlg::onOK()
{
    Dialog::onOK();
    u32 type;
    for (type = 0; type < kNumGameResourceTypes; type++) {
        if (type != eResourceWood)
            _m_abPotentialResource[type] = _resourceCheck(type).check() != 0;
    }
    for (type = 0; !_m_bModified && type < kNumGameResourceTypes; type++) {
        if (type != eResourceWood)
            _m_bModified = _m_abPotentialResource[type] != _m_pMine->getBIsPotentialResource(TGameResourceType(type));
    }
}

void TAbandonedMinePropsDlg::OnRes2Check()
{
    _onResourceCheck(eResourceMercury);
}

void TAbandonedMinePropsDlg::OnRes3Check()
{
    _onResourceCheck(eResourceOre);
}

void TAbandonedMinePropsDlg::OnRes4Check()
{
    _onResourceCheck(eResourceSulfur);
}

void TAbandonedMinePropsDlg::OnRes5Check()
{
    _onResourceCheck(eResourceCrystal);
}

void TAbandonedMinePropsDlg::OnRes6Check()
{
    _onResourceCheck(eResourceGems);
}

void TAbandonedMinePropsDlg::OnRes7Check()
{
    _onResourceCheck(eResourceGold);
}
