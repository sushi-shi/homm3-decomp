// The properties sheet of one hero's map definition: the general,
// biography, primary skills, secondary skills, artifacts and spells pages
// edit a copy of the map's THeroPrototype, which OK stores back when a page
// changed it. The general page has the sheet disable OK while its name is
// blank or no player may hire the hero.
#ifndef HOMM3_EDITOR_HEROPROTOTYPEPROPSSHEET_H
#define HOMM3_EDITOR_HEROPROTOTYPEPROPSSHEET_H

#include <memory>

#include "fixed_ints.h"
#include "Editor/GameMap.h"
#include "Editor/Hero.h"
#include "Editor/HeroPrototypePropsGeneralPage.h"

class THeroPrototypePropsBiographyPage;
class THeroPrototypePropsPriSkillsPage;
class THeroPrototypePropsSecSkillsPage;
class THeroPrototypePropsArtifactsPage;
class THeroPrototypePropsSpellsPage;

class THeroPrototypePropsSheet : public dialogs::Sheet, private THeroPrototypePropsGeneralPage::TParentSheet {
public:
    THeroPrototypePropsSheet(TGameMap& gameMap, THeroID heroID);
    virtual ~THeroPrototypePropsSheet();

    // Stores the edited prototype in the map when OK is pressed on a
    // changed one.
    i32 run() override;
    bool wasModified() const;

    void onEnableOK() override;
    void onDisableOK() override;

private:
    TGameMap& _m_map;
    THeroID _m_heroID;
    THeroPrototype _m_prototype;
    // The number of reasons holding OK off, as in THeroPropsSheet.
    i32 _m_disableOKCtr;
    std::unique_ptr<THeroPrototypePropsGeneralPage> _m_pGeneralPage;
    std::unique_ptr<THeroPrototypePropsBiographyPage> _m_pBiographyPage;
    std::unique_ptr<THeroPrototypePropsPriSkillsPage> _m_pPriSkillsPage;
    std::unique_ptr<THeroPrototypePropsSecSkillsPage> _m_pSecSkillsPage;
    std::unique_ptr<THeroPrototypePropsArtifactsPage> _m_pArtifactsPage;
    std::unique_ptr<THeroPrototypePropsSpellsPage> _m_pSpellsPage;
};

#endif
