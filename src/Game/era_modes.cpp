#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_modes.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

int selectedUnit(const combatManager& b)
{
    if (b.InPlacementPhase || unsigned(b.currArmyGroup)>=2 ||
        unsigned(b.currArmyIndex)>=unsigned(b.numArmies[b.currArmyGroup]))
        return -1;
    const army& a=b.Armies[b.currArmyGroup][b.currArmyIndex];
    return a.numTroops>0 ? a.armyType : -1;
}

bool keepBlind(const army& a, const army& b)
{
    return b.spellInfluence[eSpellBlind]>0 && gpCombatManager->Heroes[a.group] && combatTraits(a.armyType).quietShot;
}

}
