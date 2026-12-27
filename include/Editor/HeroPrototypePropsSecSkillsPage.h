// The secondary skills page of the hero prototype sheet: the secondary
// skills dialog over the page's frame, filled with the edited prototype's
// secondary skills.
#ifndef HOMM3_EDITOR_HEROPROTOTYPEPROPSSECSKILLSPAGE_H
#define HOMM3_EDITOR_HEROPROTOTYPEPROPSSECSKILLSPAGE_H

#include <memory>

#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TSecondarySkillsDlg;
class THeroPrototype;

class THeroPrototypePropsSecSkillsPage : public dialogs::Page {
public:
    explicit THeroPrototypePropsSecSkillsPage(THeroPrototype* pNewPrototype);
    virtual ~THeroPrototypePropsSecSkillsPage();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HERO_PROTOTYPE_PROPS_SEC_SKILLS };

    void onInit() override;
    void onOK() override;

private:
    THeroPrototype* _m_pNewPrototype;
    bool _m_bModified;
    std::unique_ptr<TSecondarySkillsDlg> _m_pSecondarySkillsDlg;
};

#endif
