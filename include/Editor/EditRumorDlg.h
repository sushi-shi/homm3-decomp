// The rumor editor of the map specifications' rumors page. The dialog
// edits a copy of one TRumor through two DDX strings, its name and text;
// OK stays disabled while either is blank.
#ifndef HOMM3_EDITOR_EDITRUMORDLG_H
#define HOMM3_EDITOR_EDITRUMORDLG_H

#include "Editor/GameMap.h"
#include "Editor/resource.h"

class TEditRumorDlg : public CDialog {
public:
    TEditRumorDlg(CWnd* pParent, const TRumor& rumor);

    const TRumor& getRumor() const { return _m_rumor; }

    enum { IDD = IDD_EDIT_RUMOR };
    CEdit _m_rumorTextEdit;
    CButton _m_okButton;
    CString _m_rumorName;
    CString _m_rumorText;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual void OnOK();
    virtual BOOL OnInitDialog();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnChangeRumorNameEdit();
    afx_msg void OnChangeRumorTextEdit();
    DECLARE_MESSAGE_MAP()

private:
    void _checkStrings();

    TRumor _m_rumor;
};

#endif
