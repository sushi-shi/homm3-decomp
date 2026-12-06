// AbandonedMinePropsDlg.h - the abandoned mine's resources dialog: one
// check per resource the mine may yield, wood excepted, at least one of
// them checked.
#ifndef HOMM3_EDITOR_ABANDONEDMINEPROPSDLG_H
#define HOMM3_EDITOR_ABANDONEDMINEPROPSDLG_H

#include <bitset>

#include "Editor/GameResource.h"
#include "Editor/resource.h"

class TAbandonedMine;

class TAbandonedMinePropsDlg : public CDialog {
public:
    TAbandonedMinePropsDlg(CWnd* pParent, TAbandonedMine* pMine);

    virtual int DoModal();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_ABANDONED_MINE_PROPS };

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnRes2Check();
    afx_msg void OnRes3Check();
    afx_msg void OnRes4Check();
    afx_msg void OnRes5Check();
    afx_msg void OnRes6Check();
    afx_msg void OnRes7Check();
    DECLARE_MESSAGE_MAP()

private:
    void _onResourceCheck(unsigned int type);

    TAbandonedMine* _m_pMine;
    bool _m_bModified;
    unsigned int _m_numPotentialResources;
    std::bitset<kNumGameResourceTypes> _m_abPotentialResource;
    CButton _m_aResourceCheck[kNumGameResourceTypes];
};

#endif
