// The map specifications sheet.
#include "Editor/common.h"

#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapSpecsSheet.h"
#include "Editor/Monster.h"
#include "Editor/Town.h"

TMapSpecsSheet::_TObjectsOnMap::_TObjectsOnMap(const TGameMap& gameMap)
{
    u32 numLayers = gameMap.isTwoLayer() ? 2 : 1;
    for (u32 layerNum = 0; layerNum < numLayers; layerNum++) {
        const TGameMap::TLayer& layer = gameMap.getLayer(layerNum);
        for (TGameMap::TLayer::TObjectIDIter it = layer.objectIDBegin(); it != layer.objectIDEnd(); ++it) {
            const TGameObject* pObject = layer.getPObject(*it);
            TMapObjectRef ref(layerNum != 0, *it);
            const TTown* pTown = dynamic_cast<const TTown*>(pObject);
            if (pTown != NULL) {
                m_aTowns.push_back(ref);
                if (pTown->getPVisitingHero() != NULL)
                    m_aHeroes.push_back(ref);
            } else if (dynamic_cast<const TBasicHero*>(pObject) != NULL)
                m_aHeroes.push_back(ref);
            else if (dynamic_cast<const TMonster*>(pObject) != NULL)
                m_aMonsters.push_back(ref);
        }
    }
}

TMapSpecsSheet::TMapSpecsSheet(TGameMap* pMap, i32 specialTileFrequency)
    : Sheet(kMapSpecsSheetCaptionStr),
      _m_pMap(pMap),
      _m_newMap(*pMap),
      _m_disableOKCtr(0),
      _m_objectsOnMap(_m_newMap),
      _m_generalPage(*pMap, _m_newMap, specialTileFrequency),
      _m_playerSpecsPage(this, *pMap, _m_newMap),
      _m_teamsPage(*pMap, _m_newMap),
      _m_rumorsPage(*pMap, _m_newMap),
      _m_timedEventsPage(*pMap, _m_newMap),
      _m_victoryCondPage(*pMap, _m_newMap, _m_objectsOnMap.m_aTowns, _m_objectsOnMap.m_aHeroes,
                         _m_objectsOnMap.m_aMonsters),
      _m_lossCondPage(*pMap, _m_newMap, _m_objectsOnMap.m_aTowns, _m_objectsOnMap.m_aHeroes),
      _m_availableHeroesPage(*pMap, _m_newMap),
      _m_artifactsPage(*pMap, _m_newMap),
      _m_spellsPage(*pMap, _m_newMap),
      _m_secSkillsPage(*pMap, _m_newMap)
{
    addPage(_m_generalPage);
    addPage(_m_playerSpecsPage);
    addPage(_m_teamsPage);
    addPage(_m_rumorsPage);
    addPage(_m_timedEventsPage);
    addPage(_m_victoryCondPage);
    addPage(_m_lossCondPage);
    addPage(_m_availableHeroesPage);
    addPage(_m_artifactsPage);
    addPage(_m_spellsPage);
    addPage(_m_secSkillsPage);
}

bool TMapSpecsSheet::wasModified() const
{
    return _m_generalPage.wasModified() || _m_playerSpecsPage.wasModified() || _m_teamsPage.wasModified()
           || _m_rumorsPage.wasModified() || _m_timedEventsPage.wasModified()
           || _m_victoryCondPage.wasModified() || _m_lossCondPage.wasModified()
           || _m_availableHeroesPage.wasModified() || _m_artifactsPage.wasModified()
           || _m_spellsPage.wasModified() || _m_secSkillsPage.wasModified();
}

i32 TMapSpecsSheet::run()
{
    i32 result = Sheet::run();
#if HOMM3_FIX_BUGS
    // The underground goes after every page has stored its settings, so the
    // map clears the players, teams and conditions that were in it.
    if (result == IDOK && _m_newMap.isTwoLayer() && !_m_generalPage.isTwoLevel())
        _m_newMap.removeSecondLayer();
#endif
    if (result == IDOK && wasModified())
        *_m_pMap = _m_newMap;
    return result;
}

// A page lets the OK button go or holds it off; OK is enabled while no page
// holds it.
void TMapSpecsSheet::onEnableOK()
{
    if (--_m_disableOKCtr == 0)
        control(IDOK).enable();
}

void TMapSpecsSheet::onDisableOK()
{
    if (_m_disableOKCtr++ == 0)
        control(IDOK).enable(false);
}
