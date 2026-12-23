// The campaign properties dialog: the campaign's name, description,
// difficulty choice, theme music and version. DoModal writes the edits back
// to the document when OK changed anything.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNPROPSDLG_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNPROPSDLG_H

#include <string>

#include "fixed_ints.h"
#include "CampaignEditor/resource.h"

class TCampaignDoc;

class TCampaignPropsDlg : public CDialog {
public:
    TCampaignPropsDlg(CWnd* pParent, TCampaignDoc* pDoc);

    virtual i32 DoModal();

    enum { IDD = IDD_CAMPAIGN_PROPS };
    CComboBox _m_musicCombo;
    CButton _m_difficultyChoiceCheck;
    CEdit _m_nameEdit;
    CStatic _m_mapStatic;
    CEdit _m_descriptionEdit;
    i32 _m_versionRadio;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    DECLARE_MESSAGE_MAP()

private:
    TCampaignDoc* _m_pDoc;
    bool _m_bChanged;
    i32 _m_version;
    std::string _m_name;
    std::string _m_description;
    bool _m_bDifficultyChoice;
    i32 _m_music;
    CButton _m_armageddonsBladeRadio;
};

#endif
