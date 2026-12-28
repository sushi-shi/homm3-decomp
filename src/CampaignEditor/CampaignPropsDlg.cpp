// The campaign properties dialog.
#include "CampaignEditor/common.h"

#include "campaignmap.h"
#include "campaignmusic.h"
#include "CampaignEditor/Campaign.h"
#include "CampaignEditor/CampaignDoc.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/CampaignPropsDlg.h"
#include "CampaignEditor/DialogUtil.h"

TCampaignPropsDlg::TCampaignPropsDlg(TCampaignDoc* pDoc)
    : Dialog(TCampaignPropsDlg::IDD), _m_versionRadio(-1), _m_pDoc(pDoc), _m_bChanged(false)
{
    bindRadio(IDC_ARMAGEDDONS_BLADE_RADIO, _m_versionRadio);
}

i32 TCampaignPropsDlg::run()
{
    i32 result = Dialog::run();
    if (result == IDOK && _m_bChanged) {
        if (_m_version > _m_pDoc->getVersion())
            _m_pDoc->setVersion(_m_version);
        TCampaign* pCampaign = _m_pDoc->getCampaign();
        pCampaign->setName(_m_name);
        pCampaign->setDescription(_m_description);
        pCampaign->setBDifficultyChoice(_m_bDifficultyChoice);
        pCampaign->setMusic(_m_music);
        _m_pDoc->SetModifiedFlag(true);
        _m_pDoc->UpdateAllViews();
    }
    return result;
}

void TCampaignPropsDlg::onInit()
{
    setText(SCampaignPropsDlgText::kCaptionStr);
    control(IDOK).setText(kOKStr);
    control(IDCANCEL).setText(kCancelStr);
    control(IDC_CAMPAIGN_MAP_LABEL_STATIC).setText(SCampaignPropsDlgText::kRegionMapStaticStr);
    control(IDC_CAMPAIGN_NAME_STATIC).setText(SCampaignPropsDlgText::kNameStaticStr);
    control(IDC_CAMPAIGN_DESCRIPTION_STATIC).setText(SCampaignPropsDlgText::kDescriptionStaticStr);
    control(IDC_MUSIC_STATIC).setText(SCampaignPropsDlgText::kSoundtrackStaticStr);
    control(IDC_DIFFICULTY_CHOICE_CHECK).setText(SCampaignPropsDlgText::kAllowDifficultyChoiceCheckStr);
    control(IDC_VERSION_GROUP).setText(SCampaignPropsDlgText::kVersionGroupStr);
    control(IDC_ARMAGEDDONS_BLADE_RADIO).setText(SCampaignPropsDlgText::kABVersionButtonStr);
    control(IDC_SHADOW_OF_DEATH_RADIO).setText(SCampaignPropsDlgText::kSoDVersionButtonStr);
    _m_bChanged = false;
    _m_version = _m_pDoc->getVersion();
    _m_versionRadio = _m_version - kFirstRadioCampaignVersion;
    const TCampaign* pCampaign = _m_pDoc->getCampaign();
    _m_name = pCampaign->getName();
    _m_description = pCampaign->getDescription();
    _m_bDifficultyChoice = pCampaign->getBDifficultyChoice();
    _m_music = pCampaign->getMusic();
    Dialog::onInit();
    if (_m_version > eCampaignVersionArmageddonsBlade)
        _m_armageddonsBladeRadio.enable(false);
    _m_mapStatic.setText(pCampaign->getMapTraits().m_name);
    _m_nameEdit.setLimit(TCampaign::s_kMaxNameLen);
    _m_nameEdit.setText(_m_name);
    _m_descriptionEdit.setLimit(TCampaign::s_kMaxDescriptionLen);
    _m_descriptionEdit.setText(_m_description);
    u32 numThemes = _m_pDoc->getVersion() > eCampaignVersionArmageddonsBlade ? CAMPAIGN_MUSIC_CUE_COUNT
                                                                             : CAMPAIGN_MUSIC_CUE_COUNT - 1;
    for (u32 theme = 0; theme < numThemes; theme++)
        _m_musicCombo.setItemData(_m_musicCombo.add(g_campaignMusicTraits[theme].m_track), theme);
    _m_musicCombo.select(_m_musicCombo.itemWith(_m_music));
    _m_difficultyChoiceCheck.setCheck(_m_bDifficultyChoice);
}

void TCampaignPropsDlg::onOK()
{
    Dialog::onOK();
    _m_version = _m_versionRadio + kFirstRadioCampaignVersion;
    _m_name = _m_nameEdit.text();
    _m_description = _m_descriptionEdit.text();
    _m_bDifficultyChoice = _m_difficultyChoiceCheck.check() != 0;
    _m_music = _m_musicCombo.selectedData(_m_music);
    const TCampaign* pCampaign = _m_pDoc->getCampaign();
    _m_bChanged = _m_bChanged || _m_version > _m_pDoc->getVersion() || _m_name != pCampaign->getName()
                  || _m_description != pCampaign->getDescription()
                  || _m_bDifficultyChoice != pCampaign->getBDifficultyChoice() || _m_music != pCampaign->getMusic();
}
