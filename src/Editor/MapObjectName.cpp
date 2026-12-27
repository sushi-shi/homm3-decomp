// The names of a map's towns, heroes and monsters with their places.
#include "Editor/common.h"

#include "adventureobjecttype.h"
#include "armygrp.h"
#include "objnames.h"
#include "retailobjecttype.h"
#include "Editor/FormattedStdString.h"
#include "Editor/GameMap.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapObjectName.h"
#include "Editor/Monster.h"
#include "Editor/Town.h"

namespace {
std::string createObjectStr(const TGameMap& gameMap, const TMapObjectRef& ref, const std::string& name)
{
    TTilePoint loc = gameMap.getObjectLoc(ref) - gameMap.getPObject(ref)->getTriggerLoc();
    return TFormattedStdString(kObjectAtLocationFmtStr, name.c_str(), loc.x(), loc.y(), ref.getBSecondLayer());
}

std::string createNameAndClassStr(const std::string& name, const char* className)
{
    return TFormattedStdString(kSpecificHeroAndClassFmtStr, name.c_str(), className);
}
}

std::string createTownStr(const TGameMap& gameMap, const TMapObjectRef& townRef)
{
    const TTown* pTown = dynamic_cast<const TTown*>(gameMap.getPObject(townRef));
    return createObjectStr(gameMap, townRef, pTown->getTownTypeTraits().m_pName);
}

// A specific hero goes by its own or its prototype's name and its class, a
// placeholder by the hero it stands for (or as a placeholder), a random hero
// by its custom name or as a random hero.
std::string createHeroStr(const TGameMap& gameMap, const TMapObjectRef& heroRef)
{
    const TGameObject* pObject = gameMap.getPObject(heroRef);
    const TBasicHero* pHero = dynamic_cast<const TBasicHero*>(pObject);
    if (pHero == NULL)
        pHero = dynamic_cast<const TTown*>(pObject)->getPVisitingHero();
    std::string heroStr;
    if (const TIdentifiedHero* pIdentifiedHero = dynamic_cast<const TIdentifiedHero*>(pHero)) {
        const std::string& name = pIdentifiedHero->getBCustomName()
                                      ? pIdentifiedHero->getName()
                                      : gameMap.getHeroPrototype(pIdentifiedHero->getHeroID()).getName();
        heroStr = createNameAndClassStr(name, pIdentifiedHero->getClassTraits().m_name);
    } else if (const THeroPlaceholder* pPlaceholder = dynamic_cast<const THeroPlaceholder*>(pHero)) {
        THeroID heroID = pPlaceholder->getHeroID();
        if (heroID != eHeroNone)
            heroStr = createNameAndClassStr(gameMap.getHeroPrototype(heroID).getName(),
                                            THero::s_akClassTraits[THero::s_akTraits[heroID].m_class].m_name);
        else
            heroStr = akAdvObjectTypeTraits[HERO_PLACEHOLDER].m_name;
    } else {
        const THero* pRandomHero = static_cast<const THero*>(pHero);
        heroStr = akAdvObjectTypeTraits[RANDOM_HERO].m_name;
        if (pRandomHero->getBCustomName())
            heroStr = createNameAndClassStr(pRandomHero->getName(), akAdvObjectTypeTraits[RANDOM_HERO].m_name);
    }
    return createObjectStr(gameMap, heroRef, heroStr);
}

// A placed monster goes by its creature's name for its quantity, a random
// one is a "random monster" or "random monsters".
std::string createMonsterStr(const TGameMap& gameMap, const TMapObjectRef& monsterRef)
{
    const TMonster* pMonster = dynamic_cast<const TMonster*>(gameMap.getPObject(monsterRef));
    const char* monsterName;
    if (pMonster->getType() == MONSTER)
        monsterName = GetArmyName(pMonster->getCreatureType(), pMonster->getQuantity());
    else
        monsterName = pMonster->getQuantity() == 1 ? kRandomMonsterStr : kRandomMonstersStr;
    return createObjectStr(gameMap, monsterRef, monsterName);
}
