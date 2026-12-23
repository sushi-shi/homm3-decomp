// The owner dialog of flaggable objects: a radio group of "none" and the
// eight players. The radio index is the owner plus one, so "none" is the
// owner -1.
#ifndef HOMM3_EDITOR_FLAGGABLEPROPSDLG_H
#define HOMM3_EDITOR_FLAGGABLEPROPSDLG_H

#include "fixed_ints.h"
#include "Editor/resource.h"

class TFlaggableObject;

class TFlaggablePropsDlg : public CDialog {
public:
    TFlaggablePropsDlg(CWnd* pParent, TFlaggableObject* pFlaggable);

    virtual i32 DoModal();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_FLAGGABLE_PROPS };
    i32 _m_owner;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnDoubleClickedOwnerRadio();
    DECLARE_MESSAGE_MAP()

private:
    TFlaggableObject* _m_pFlaggable;
    bool _m_bModified;
};

#endif
