// The new campaign dialog: the campaign's version and the campaign map it
// is built on. The version radios choose which maps the list offers; the
// list keeps each map's index in the campaign map table as its item data.
#ifndef HOMM3_CAMPAIGN_EDITOR_NEWCAMPAIGNDLG_H
#define HOMM3_CAMPAIGN_EDITOR_NEWCAMPAIGNDLG_H

#include "fixed_ints.h"
#include "CampaignEditor/resource.h"
#include "Dialogs/Dialog.h"

class TNewCampaignDlg : public dialogs::Dialog {
public:
    TNewCampaignDlg(i32 version, i32 type);

    i32 getVersion() const { return _m_version; }
    i32 getType() const { return _m_type; }

    enum { IDD = IDD_NEW_CAMPAIGN };
    dialogs::List& _m_mapList = get<dialogs::List>(IDC_MAP_LIST);
    i32 _m_versionRadio;

protected:
    void onInit() override;
    void onOK() override;
    void OnDblclkMapList();
    void OnVersionRadio();

private:
    i32 _m_version;
    i32 _m_type;
};

#endif
