#include <bitset>
#include <string>

using namespace std;

#include "va.h"
#include "Editor/GameMap.h"

void TPlayerInfo::setBehaviorType(TBehaviorType newBehaviorType)
{
    _m_behaviorType = newBehaviorType;
}

void TPlayerInfo::setMainTown(const TMapObjectRef& mainTownRef)
{
    _m_bHasMainTown = true;
    _m_mainTownRef = mainTownRef;
}

void TPlayerInfo::clearMainTown()
{
    _m_mainTownRef = TMapObjectRef();
    _m_bHasMainTown = false;
    _m_bGenerateHero = false;
}

void TPlayerInfo::setBGenerateHero(bool bGenerateHero)
{
    _m_bGenerateHero = bGenerateHero;
}
