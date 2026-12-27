// The map specifications sheet: the general, players, teams, rumors, timed
// events, victory and loss condition, heroes, artifacts, spells and
// secondary skills pages edit a copy of the map, which OK stores back when a
// page changed it. The sheet collects the map's towns, heroes and monsters
// for the condition pages, and lets the players page hold OK off.
#ifndef HOMM3_EDITOR_MAPSPECSSHEET_H
#define HOMM3_EDITOR_MAPSPECSSHEET_H

#include <vector>

#include "fixed_ints.h"
#include "Dialogs/Dialog.h"
#include "Editor/GameMap.h"
#include "Editor/MapObjectRef.h"
#include "Editor/MapSpecsArtifactsPage.h"
#include "Editor/MapSpecsAvailableHeroesPage.h"
#include "Editor/MapSpecsGeneralPage.h"
#include "Editor/MapSpecsLossCondPage.h"
#include "Editor/MapSpecsPlayerSpecsPage.h"
#include "Editor/MapSpecsRumorsPage.h"
#include "Editor/MapSpecsSecSkillsPage.h"
#include "Editor/MapSpecsSpellsPage.h"
#include "Editor/MapSpecsTeamsPage.h"
#include "Editor/MapSpecsTimedEventsPage.h"
#include "Editor/MapSpecsVictoryCondPage.h"

// The sheet answers the players page through a private interface base.
class TMapSpecsSheet : public dialogs::Sheet, private TMapSpecsPlayerSpecsPage::TParentSheet {
public:
    TMapSpecsSheet(TGameMap* pMap, i32 specialTileFrequency);

    // Stores the edited copy in the map when OK is pressed on a changed
    // one.
    i32 run() override;
    // Retail bug: also true after Cancel if a hero's properties were changed
    // before it, though the map is as it was.
    bool wasModified() const;

    void onEnableOK() override;
    void onDisableOK() override;

private:
    // What a condition can name, of both layers. A town with a visiting hero
    // is among the heroes too.
    struct _TObjectsOnMap {
        explicit _TObjectsOnMap(const TGameMap& gameMap);

        std::vector<TMapObjectRef> m_aTowns;
        std::vector<TMapObjectRef> m_aHeroes;
        std::vector<TMapObjectRef> m_aMonsters;
    };

    TGameMap* _m_pMap;
    TGameMap _m_newMap;
    // How many pages hold the OK button off.
    i32 _m_disableOKCtr;
    const _TObjectsOnMap _m_objectsOnMap;
    TMapSpecsGeneralPage _m_generalPage;
    TMapSpecsPlayerSpecsPage _m_playerSpecsPage;
    TMapSpecsTeamsPage _m_teamsPage;
    TMapSpecsRumorsPage _m_rumorsPage;
    TMapSpecsTimedEventsPage _m_timedEventsPage;
    TMapSpecsVictoryCondPage _m_victoryCondPage;
    TMapSpecsLossCondPage _m_lossCondPage;
    TMapSpecsAvailableHeroesPage _m_availableHeroesPage;
    TMapSpecsArtifactsPage _m_artifactsPage;
    TMapSpecsSpellsPage _m_spellsPage;
    TMapSpecsSecSkillsPage _m_secSkillsPage;
};

#endif
