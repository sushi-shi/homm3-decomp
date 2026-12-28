// The spells page of the hero prototype sheet: the spells dialog over the
// page's frame, filled with the edited prototype's spells.
#ifndef HOMM3_EDITOR_HEROPROTOTYPEPROPSSPELLSPAGE_H
#define HOMM3_EDITOR_HEROPROTOTYPEPROPSSPELLSPAGE_H

#include <memory>

#include "gameversion.h"
#include "Dialogs/Dialog.h"
#include "Editor/resource.h"

class TSpellsDlg;
class THeroPrototype;

class THeroPrototypePropsSpellsPage : public dialogs::Page {
public:
    THeroPrototypePropsSpellsPage(THeroPrototype* pNewPrototype, EGameVersion mapVersion);
    virtual ~THeroPrototypePropsSpellsPage();

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_HERO_PROTOTYPE_PROPS_SPELLS };

    void onInit() override;
    void onOK() override;

private:
    THeroPrototype* _m_pNewPrototype;
    EGameVersion _m_mapVersion;
    bool _m_bModified;
    std::unique_ptr<TSpellsDlg> _m_pSpellsDlg;
};

#endif
