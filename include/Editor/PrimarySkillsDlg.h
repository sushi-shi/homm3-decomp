// The four primary skill edits, a child dialog of the hero primary skills
// page; each skill runs 0..s_kMaxSkill. Disabling the dialog disables its
// edits and spins.
#ifndef HOMM3_EDITOR_PRIMARYSKILLSDLG_H
#define HOMM3_EDITOR_PRIMARYSKILLSDLG_H

#include "fixed_ints.h"
#include "primaryskill.h"
#include "Editor/Array.h"
#include "Editor/resource.h"

class TPrimarySkillsDlg : public CDialog {
public:
    enum { s_kMaxSkill = kMaxPrimarySkillLevel };

    // Creates the dialog as a child of the parent.
    TPrimarySkillsDlg(CWnd* pParent);

    void setPrimarySkills(const TArray<u32, kNumPrimarySkills>& skills);
    TArray<u32, kNumPrimarySkills> getPrimarySkills() const;

    enum { IDD = IDD_PRIMARY_SKILLS };

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    afx_msg void OnEnable(BOOL bEnable);
    afx_msg void OnKillFocusAttackEdit();
    afx_msg void OnKillFocusDefenseEdit();
    afx_msg void OnKillFocusSpellPowerEdit();
    afx_msg void OnKillFocusKnowledgeEdit();
    DECLARE_MESSAGE_MAP()

private:
    // One skill's edit and spin.
    struct _TSkillControls {
        CEdit m_edit;
        CSpinButtonCtrl m_spin;
    };

    void _onKillFocusSkillEdit(u32 skill);

    _TSkillControls _m_aSkillControls[kNumPrimarySkills];
    // Set to zeros and never read: the skills live in the edits.
    TArray<u32, kNumPrimarySkills> _m_skills;
};

#endif
