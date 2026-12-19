// The primary skills page of the hero prototype sheet: the primary skills
// dialog over the page's frame, filled with the edited prototype's primary
// skills.
//
// Evidence: GOG only. The original and edited prototypes are at 0x8c, then
// the modified flag and the dialog (0xa0 bytes).
#ifndef HOMM3_EDITOR_HEROPROTOTYPEPROPSPRISKILLSPAGE_H
#define HOMM3_EDITOR_HEROPROTOTYPEPROPSPRISKILLSPAGE_H

#include <memory>

#include "Editor/resource.h"

class TPrimarySkillsDlg;
class THeroPrototype;

class THeroPrototypePropsPriSkillsPage : public CPropertyPage {
public:
    THeroPrototypePropsPriSkillsPage(const THeroPrototype& oldPrototype, THeroPrototype* pNewPrototype);
    virtual ~THeroPrototypePropsPriSkillsPage();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HERO_PROTOTYPE_PROPS_PRI_SKILLS };

    virtual BOOL OnInitDialog();
    virtual void OnOK();

protected:
    virtual void DoDataExchange(CDataExchange* pDX);
    DECLARE_MESSAGE_MAP()

private:
    const THeroPrototype& _m_oldPrototype;
    THeroPrototype* _m_pNewPrototype;
    bool _m_bModified;
    std::auto_ptr<TPrimarySkillsDlg> _m_pPrimarySkillsDlg;
};

#endif  /* HOMM3_EDITOR_HEROPROTOTYPEPROPSPRISKILLSPAGE_H */
