// The heroes page of the map specifications sheet: a check list of the
// heroes of the map's version, by class, checked when available; on Shadow
// of Death maps the properties button edits the selected hero's
// definition.
#ifndef HOMM3_EDITOR_MAPSPECSAVAILABLEHEROESPAGE_H
#define HOMM3_EDITOR_MAPSPECSAVAILABLEHEROESPAGE_H

#include <bitset>

#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/Hero.h"
#include "Editor/resource.h"

class TMapSpecsAvailableHeroesPage : public dialogs::Page {
public:
    TMapSpecsAvailableHeroesPage(const TGameMap& oldMap, TGameMap& newMap);

    bool wasModified() const { return _m_bModified; }

    enum { IDD = IDD_MAP_SPECS_AVAILABLE_HEROES };
    dialogs::Button& _m_propertiesButton = get<dialogs::Button>(IDC_PROPERTIES_BUTTON);

    void onInit() override;
    void onOK() override;

protected:
    void OnSelChangeHeroList();
    void OnPropertiesButton();
    void OnDblClkHeroList();
    void OnCheckChangeHeroList();

private:
    const TGameMap& _m_oldMap;
    TGameMap& _m_newMap;
    bool _m_bModified;
    dialogs::CheckList& _m_heroList = get<dialogs::CheckList>(IDC_HERO_LIST);
};

#endif
