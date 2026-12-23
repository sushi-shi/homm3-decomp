// The scholar's reward dialog: a random reward, a primary skill, a secondary
// skill or a spell, each kind with its combo. The reward radio's data is the
// reward type plus one, random being first.
#ifndef HOMM3_EDITOR_SCHOLARPROPSDLG_H
#define HOMM3_EDITOR_SCHOLARPROPSDLG_H

#include "fixed_ints.h"
#include "armygrp.h"
#include "primaryskill.h"
#include "secondaryskill.h"
#include "Editor/resource.h"

class TScholar;

class TScholarPropsDlg : public CDialog {
public:
    TScholarPropsDlg(CWnd* pParent, TScholar* pScholar);

    virtual i32 DoModal();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_SCHOLAR_PROPS };
    CComboBox _m_spellCombo;
    CComboBox _m_secondarySkillCombo;
    CComboBox _m_primarySkillCombo;
    i32 _m_rewardChoice;

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg void OnRewardRadio();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    DECLARE_MESSAGE_MAP()

private:
    TScholar* _m_pScholar;
    bool _m_bModified;
    TPrimarySkill _m_primarySkill;
    TSecondarySkill _m_secondarySkill;
    SpellID _m_spell;
};

#endif
