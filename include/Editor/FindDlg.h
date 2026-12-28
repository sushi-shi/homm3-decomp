// The Edit > Find dialog: a list of what to find, each entry a pattern
// matching objects by type (and subtype). The map view searches with the
// chosen entry's index (Find Next and Find Previous) and seeds the dialog
// from the selected object.
#ifndef HOMM3_EDITOR_FINDDLG_H
#define HOMM3_EDITOR_FINDDLG_H

#include "fixed_ints.h"
#include "Editor/resource.h"

class TGameObject;

class TFindDlg : public CDialog {
public:
    TFindDlg(CWnd* pParent, i32 findType);

    enum { s_kNoFindType = -1 };

    // The first entry that finds the object, or s_kNoFindType.
    static i32 findType(const TGameObject& object);
    static bool matches(const TGameObject& object, i32 findType);

    i32 getFindType() const { return _m_findType; }
    bool getBSearchBackwards() const { return _m_bSearchBackwards; }

    enum { IDD = IDD_FIND };

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnFindNextButton();
    afx_msg void OnFindPrevButton();
    afx_msg void OnDblClkFindWhatList();
    afx_msg void OnSelChangeFindWhatList();
    afx_msg void OnSelCancelFindWhatList();
    DECLARE_MESSAGE_MAP()

private:
    CButton _m_findPrevButton;
    CButton _m_findNextButton;
    CListBox _m_findWhatList;
    i32 _m_findType;
    bool _m_bSearchBackwards;
};

#endif
