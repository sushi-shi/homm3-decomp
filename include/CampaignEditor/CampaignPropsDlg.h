// The campaign properties dialog: the campaign's name, description,
// difficulty choice, theme music and version. run writes the edits back to
// the document when OK changed anything.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNPROPSDLG_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNPROPSDLG_H

#include "Platform/Utf8.h"

#include "fixed_ints.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/Dialog.h"

class TCampaignDoc;

class TCampaignPropsDlg : public dialogs::Dialog {
public:
    explicit TCampaignPropsDlg(TCampaignDoc* pDoc);

    i32 run() override;

    enum { IDD = IDD_CAMPAIGN_PROPS };
    dialogs::Combo& _m_musicCombo = get<dialogs::Combo>(IDC_MUSIC_COMBO);
    dialogs::Button& _m_difficultyChoiceCheck = get<dialogs::Button>(IDC_DIFFICULTY_CHOICE_CHECK);
    dialogs::Edit& _m_nameEdit = get<dialogs::Edit>(IDC_CAMPAIGN_NAME_EDIT);
    dialogs::Text& _m_mapStatic = get<dialogs::Text>(IDC_CAMPAIGN_MAP_STATIC);
    dialogs::Edit& _m_descriptionEdit = get<dialogs::Edit>(IDC_CAMPAIGN_DESCRIPTION_EDIT);
    i32 _m_versionRadio;

protected:
    void onInit() override;
    void onOK() override;

private:
    TCampaignDoc* _m_pDoc;
    bool _m_bChanged;
    i32 _m_version;
    utf8::Text _m_name;
    utf8::Text _m_description;
    bool _m_bDifficultyChoice;
    i32 _m_music;
    dialogs::Button& _m_armageddonsBladeRadio = get<dialogs::Button>(IDC_ARMAGEDDONS_BLADE_RADIO);
};

#endif
