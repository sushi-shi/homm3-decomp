// The names of a map's towns, heroes and monsters with their places.
#include "Editor/common.h"

#include "adventureobjecttype.h"
#include "armygrp.h"
#include "objnames.h"
#include "retailobjecttype.h"
#include "messages.h"
#include "Editor/GameMap.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/MapObjectName.h"
#include "Editor/Monster.h"
#include "Editor/Town.h"

namespace {
utf8::Text createObjectStr(const TGameMap& gameMap, const TMapObjectRef& ref, const utf8::Text& name)
{
    TTilePoint loc = gameMap.getObjectLoc(ref) - gameMap.getPObject(ref)->getTriggerLoc();
    return language::FormatText(kObjectAtLocationFmtStr, name, loc.x(), loc.y(), ref.getBSecondLayer());
}

utf8::Text createNameAndClassStr(const utf8::Text& name, utf8::View className)
{
    return language::FormatText(kSpecificHeroAndClassFmtStr, name, className);
}
}

utf8::Text createTownStr(const TGameMap& gameMap, const TMapObjectRef& townRef)
{
    const TTown* pTown = dynamic_cast<const TTown*>(gameMap.getPObject(townRef));
    return createObjectStr(gameMap, townRef, pTown->getTownTypeTraits().m_pName);
}

// A specific hero goes by its own or its prototype's name and its class, a
// placeholder by the hero it stands for (or as a placeholder), a random hero
// by its custom name or as a random hero.
utf8::Text createHeroStr(const TGameMap& gameMap, const TMapObjectRef& heroRef)
{
    const TGameObject* pObject = gameMap.getPObject(heroRef);
    const TBasicHero* pHero = dynamic_cast<const TBasicHero*>(pObject);
    if (pHero == NULL)
        pHero = dynamic_cast<const TTown*>(pObject)->getPVisitingHero();
    utf8::Text heroStr;
    if (const TIdentifiedHero* pIdentifiedHero = dynamic_cast<const TIdentifiedHero*>(pHero)) {
        const utf8::Text& name = pIdentifiedHero->getBCustomName()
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
utf8::Text createMonsterStr(const TGameMap& gameMap, const TMapObjectRef& monsterRef)
{
    const TMonster* pMonster = dynamic_cast<const TMonster*>(gameMap.getPObject(monsterRef));
    utf8::View monsterName;
    if (pMonster->getType() == MONSTER)
        monsterName = GetArmyName(pMonster->getCreatureType(), pMonster->getQuantity());
    else
        monsterName = pMonster->getQuantity() == 1 ? kRandomMonsterStr : kRandomMonstersStr;
    return createObjectStr(gameMap, monsterRef, monsterName);
}
