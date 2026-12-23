// The new map dialog: the new map's version, size and levels, and the random
// map generator's settings, shown only while the generate check is set. It
// runs from an in-memory copy of its dialog template whose size it sets to
// the collapsed one before InitModalIndirect.
#ifndef HOMM3_EDITOR_NEWMAPDLG_H
#define HOMM3_EDITOR_NEWMAPDLG_H

#include "fixed_ints.h"
#include "Editor/MapDoc.h"
#include "Editor/resource.h"

class TNewMapDlg : public CDialog {
public:
    TNewMapDlg(CWnd* pParent, const TMapDoc::TNewMapParams& params);
    virtual ~TNewMapDlg();

    const TMapDoc::TNewMapParams& getParams() const { return _m_params; }

    enum { IDD = IDD_NEW_MAP };

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnSelchangeHumanPlayersCombo();
    afx_msg void OnSelchangeComputerPlayersCombo();
    afx_msg void OnGenerateRandomMapCheck();
    DECLARE_MESSAGE_MAP()

private:
    CButton _m_randomMapCheck;
    CComboBox _m_computerTeamsCombo;
    CComboBox _m_humanTeamsCombo;
    CComboBox _m_computerPlayersCombo;
    CComboBox _m_humanPlayersCombo;
    i32 _m_size;
    i32 _m_bTwoLevel;
    i32 _m_version;
    i32 _m_waterContent;
    i32 _m_monsterStrength;
    TMapDoc::TNewMapParams _m_params;
    DLGTEMPLATE* _m_pTemplate;
    // The window's sizes without and with the random map settings.
    CSize _m_collapsedSize;
    CSize _m_expandedSize;
};

#endif
