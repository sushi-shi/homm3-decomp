// The shrine's spell dialog: a random spell or one of the spells of the
// shrine's level. The spell radio's data is 0 for random and 1 for a chosen
// spell.
#ifndef HOMM3_EDITOR_SHRINEPROPSDLG_H
#define HOMM3_EDITOR_SHRINEPROPSDLG_H

#include "fixed_ints.h"
#include "armygrp.h"
#include "Editor/resource.h"

class TShrine;

class TShrinePropsDlg : public CDialog {
public:
    TShrinePropsDlg(CWnd* pParent, TShrine* pShrine);

    virtual i32 DoModal();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SHRINE_PROPS };
    CListBox _m_spellList;
    CButton _m_spellGroup;
    i32 _m_spellChoice;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnCustomSpellRadio();
    afx_msg void OnRandomSpellRadio();
    afx_msg void OnDblclkSpellList();
    DECLARE_MESSAGE_MAP()

private:
    TShrine* _m_pShrine;
    bool _m_bModified;
    SpellID _m_spell;
};

#endif
