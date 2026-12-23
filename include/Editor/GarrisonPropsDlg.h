// The garrison's properties dialog: the owner radios of
// TFlaggablePropsDlg (the radio index is the owner plus one), the army
// dialog in place of a frame control, and whether the units are removable
// (Armageddon's Blade maps and later).
#ifndef HOMM3_EDITOR_GARRISONPROPSDLG_H
#define HOMM3_EDITOR_GARRISONPROPSDLG_H

#include "fixed_ints.h"
#include "gameversion.h"
#include "Editor/resource.h"

class TArmyDlg;
class TGarrison;

class TGarrisonPropsDlg : public CDialog {
public:
    TGarrisonPropsDlg(CWnd* pParent, TGarrison* pGarrison, EGameVersion version);
    virtual ~TGarrisonPropsDlg();

    virtual i32 DoModal();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_GARRISON_PROPS };
    CButton _m_removableCheck;
    i32 _m_owner;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnDestroy();
    DECLARE_MESSAGE_MAP()

private:
    TGarrison* _m_pGarrison;
    EGameVersion _m_version;
    TArmyDlg* _m_pArmyDlg;
    bool _m_bModified;
    bool _m_bRemovableUnits;
};

#endif
