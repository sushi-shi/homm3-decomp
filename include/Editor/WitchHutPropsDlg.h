// The witch hut's skills dialog: the secondary skills the hut may teach, at
// least one of them. Maps before Armageddon's Blade show the list disabled.
#ifndef HOMM3_EDITOR_WITCHHUTPROPSDLG_H
#define HOMM3_EDITOR_WITCHHUTPROPSDLG_H

#include <bitset>

#include "gameversion.h"
#include "secondaryskill.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TWitchHut;

class TWitchHutPropsDlg : public dialogs::Dialog {
public:
    TWitchHutPropsDlg(TWitchHut* pWitchHut, EGameVersion version);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_WITCH_HUT_PROPS };

protected:
    void onInit() override;
    void onOK() override;
    void OnCheckChangeSkillsList();

private:
    TWitchHut* _m_pWitchHut;
    EGameVersion _m_version;
    bool _m_bModified;
    std::bitset<kNumSecSkills> _m_abPotentialSkill;
    dialogs::CheckList& _m_skillsList = get<dialogs::CheckList>(IDC_POTENTIAL_SKILLS_LIST);
};

#endif
