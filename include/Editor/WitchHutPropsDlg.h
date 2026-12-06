// WitchHutPropsDlg.h - the witch hut's skills dialog: the secondary skills
// the hut may teach, at least one of them. Maps before Armageddon's Blade
// show the list disabled.
#ifndef HOMM3_EDITOR_WITCHHUTPROPSDLG_H
#define HOMM3_EDITOR_WITCHHUTPROPSDLG_H

#include <bitset>

#include "gameversion.h"
#include "secondaryskill.h"
#include "Editor/resource.h"

class TWitchHut;

class TWitchHutPropsDlg : public CDialog {
public:
    TWitchHutPropsDlg(CWnd* pParent, TWitchHut* pWitchHut, EGameVersion version);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_WITCH_HUT_PROPS };

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    virtual BOOL OnInitDialog();
    virtual void OnOK();
    afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnCheckChangeSkillsList();
    DECLARE_MESSAGE_MAP()

private:
    TWitchHut* _m_pWitchHut;
    EGameVersion _m_version;
    bool _m_bModified;
    std::bitset<kNumSecSkills> _m_abPotentialSkill;
    CCheckListBox _m_skillsList;
};

#endif
