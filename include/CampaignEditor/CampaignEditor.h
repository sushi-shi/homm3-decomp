// The campaign editor application. It keeps the directory it found the
// game's Data directory in: new campaigns start in its Maps directory, and
// opening a campaign moves the current directory to the campaign's.
#ifndef HOMM3_CAMPAIGN_EDITOR_CAMPAIGNEDITOR_H
#define HOMM3_CAMPAIGN_EDITOR_CAMPAIGNEDITOR_H

#include "fixed_ints.h"

class TCampaignEditorApp : public CWinApp {
public:
    TCampaignEditorApp();

    virtual BOOL InitInstance();
    virtual i32 Run();
    virtual LRESULT ProcessWndProcException(CException* e, const MSG* pMsg);
    virtual CDocument* OpenDocumentFile(LPCTSTR lpszFileName);

protected:
    afx_msg void OnAppAbout();
    afx_msg void OnFileNew();
    DECLARE_MESSAGE_MAP()

private:
    CString _m_directory;
};

#endif
