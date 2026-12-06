// CampaignPropsDlg.h - the campaign properties dialog (CampaignPropsDlg.cpp):
// the campaign's name, description, difficulty choice, theme music and
// version. DoModal writes the edits back to the document when OK changed
// anything.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNPROPSDLG_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNPROPSDLG_H

#include <string>

#include "CampaignEditor/resource.h"

class TCampaignDoc;

class TCampaignPropsDlg : public CDialog {
public:
    TCampaignPropsDlg(CWnd* pParent, TCampaignDoc* pDoc);

    virtual int DoModal();

    enum { IDD = IDD_CAMPAIGN_PROPS };
    CComboBox _m_musicCombo;
    CButton _m_difficultyChoiceCheck;
    CEdit _m_nameEdit;
    CStatic _m_mapStatic;
    CEdit _m_descriptionEdit;
    int _m_versionRadio;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    DECLARE_MESSAGE_MAP()

private:
    TCampaignDoc* _m_pDoc;
    bool _m_bChanged;
    int _m_version;
    std::string _m_name;
    std::string _m_description;
    bool _m_bDifficultyChoice;
    int _m_music;
    CButton _m_armageddonsBladeRadio;
};

#endif
