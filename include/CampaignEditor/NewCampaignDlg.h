// The new campaign dialog: the campaign's version and the campaign map it
// is built on. The version radios choose which maps the list offers; the
// list keeps each map's index in the campaign map table as its item data.
#ifndef HOMM3_CAMPAIGN_EDITOR_NEWCAMPAIGNDLG_H
#define HOMM3_CAMPAIGN_EDITOR_NEWCAMPAIGNDLG_H

#include "fixed_ints.h"
#include "CampaignEditor/resource.h"

class TNewCampaignDlg : public CDialog {
public:
    TNewCampaignDlg(CWnd* pParent, i32 version, i32 type);

    i32 getVersion() const { return _m_version; }
    i32 getType() const { return _m_type; }

    enum { IDD = IDD_NEW_CAMPAIGN };
    CListBox _m_mapList;
    i32 _m_versionRadio;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg void OnDblclkMapList();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnVersionRadio();
    DECLARE_MESSAGE_MAP()

private:
    i32 _m_version;
    i32 _m_type;
};

#endif
