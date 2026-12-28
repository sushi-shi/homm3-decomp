// The new campaign dialog.
#include "campaignmap.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/CampaignVersion.h"
#include "CampaignEditor/NewCampaignDlg.h"

TNewCampaignDlg::TNewCampaignDlg(i32 version, i32 type)
    : Dialog(TNewCampaignDlg::IDD), _m_versionRadio(-1), _m_version(version), _m_type(type)
{
    bindRadio(IDC_ARMAGEDDONS_BLADE_RADIO, _m_versionRadio);
    onDoubleClick(IDC_MAP_LIST, &TNewCampaignDlg::OnDblclkMapList);
    onClick(IDC_ARMAGEDDONS_BLADE_RADIO, &TNewCampaignDlg::OnVersionRadio);
    onClick(IDC_SHADOW_OF_DEATH_RADIO, &TNewCampaignDlg::OnVersionRadio);
}

void TNewCampaignDlg::onInit()
{
    setText(SNewCampaignDlgText::kCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(IDC_NEW_CAMPAIGN_MAP_STATIC).setText(SNewCampaignDlgText::kMapStaticStr);
    control(IDC_VERSION_GROUP).setText(SNewCampaignDlgText::kVersionGroupStr);
    control(IDC_ARMAGEDDONS_BLADE_RADIO).setText(SNewCampaignDlgText::kABVersionButtonStr);
    control(IDC_SHADOW_OF_DEATH_RADIO).setText(SNewCampaignDlgText::kSoDVersionButtonStr);
    _m_versionRadio = _m_version - kFirstRadioCampaignVersion;
    Dialog::onInit();
    i32 numCampaigns = _m_version == eCampaignVersionShadowOfDeath ? kNumShadowOfDeathCampaigns
                                                                   : kNumArmageddonsBladeCampaigns;
    for (i32 campaign = 0; campaign < numCampaigns; campaign++) {
        if (akCampaignMapTraits[campaign].m_numRegions > 0)
            _m_mapList.setItemData(_m_mapList.add(akCampaignMapTraits[campaign].m_name), campaign);
    }
    _m_mapList.select(_m_mapList.itemWith(_m_type));
}

void TNewCampaignDlg::onOK()
{
    Dialog::onOK();
    _m_version = _m_versionRadio + kFirstRadioCampaignVersion;
    _m_type = _m_mapList.itemData(_m_mapList.selected());
}

void TNewCampaignDlg::OnDblclkMapList()
{
    onOK();
}

void TNewCampaignDlg::OnVersionRadio()
{
    takeValues();
    if (_m_versionRadio + kFirstRadioCampaignVersion == eCampaignVersionArmageddonsBlade) {
        if (_m_version == eCampaignVersionShadowOfDeath) {
            for (i32 item = _m_mapList.count(); item > 0;) {
                --item;
                i32 campaign = _m_mapList.itemData(item);
                if (campaign >= kNumArmageddonsBladeCampaigns)
                    _m_mapList.removeItem(item);
            }
            if (_m_mapList.selected() == -1)
                _m_mapList.select(0);
            _m_version = eCampaignVersionArmageddonsBlade;
        }
    } else if (_m_version == eCampaignVersionArmageddonsBlade) {
        for (i32 campaign = kNumArmageddonsBladeCampaigns; campaign < kNumShadowOfDeathCampaigns; campaign++) {
            if (akCampaignMapTraits[campaign].m_numRegions > 0)
                _m_mapList.setItemData(_m_mapList.add(akCampaignMapTraits[campaign].m_name), campaign);
        }
        _m_version = eCampaignVersionShadowOfDeath;
    }
}
