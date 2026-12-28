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

class THeroPrototypePropsSheet : public CPropertySheet, private THeroPrototypePropsGeneralPage::TParentSheet {
public:
    THeroPrototypePropsSheet(CWnd* pParentWnd, TGameMap& gameMap, THeroID heroID);
    virtual ~THeroPrototypePropsSheet();

    // Stores the edited prototype in the map when OK is pressed on a
    // changed one.
    virtual i32 DoModal();
    bool wasModified() const;

    virtual void onEnableOK();
    virtual void onDisableOK();

protected:
    DECLARE_MESSAGE_MAP()

private:
    TGameMap& _m_map;
    THeroID _m_heroID;
    THeroPrototype _m_prototype;
    // The number of reasons holding OK off, as in THeroPropsSheet.
    i32 _m_disableOKCtr;
    std::auto_ptr<THeroPrototypePropsGeneralPage> _m_pGeneralPage;
    std::auto_ptr<THeroPrototypePropsBiographyPage> _m_pBiographyPage;
    std::auto_ptr<THeroPrototypePropsPriSkillsPage> _m_pPriSkillsPage;
    std::auto_ptr<THeroPrototypePropsSecSkillsPage> _m_pSecSkillsPage;
    std::auto_ptr<THeroPrototypePropsArtifactsPage> _m_pArtifactsPage;
    std::auto_ptr<THeroPrototypePropsSpellsPage> _m_pSpellsPage;
};

#endif
