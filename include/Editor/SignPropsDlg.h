// The sign properties dialog: it edits the sign's message.
#ifndef HOMM3_EDITOR_SIGNPROPSDLG_H
#define HOMM3_EDITOR_SIGNPROPSDLG_H

#include "fixed_ints.h"
#include "Editor/resource.h"

class TSign;

class TSignPropsDlg : public CDialog {
public:
    TSignPropsDlg(CWnd* pParent, TSign* pSign);

    virtual i32 DoModal();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SIGN_PROPS };
    CEdit _m_messageEdit;
    CString _m_text;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    DECLARE_MESSAGE_MAP()

private:
    TSign* _m_pSign;
    bool _m_bModified;
};

#endif
