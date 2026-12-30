#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "misc.h"
#include "creaturetype.h"
#include "era_creatures.h"
#include "era_events.h"
#include "era_site_battle.h"
#include "army.h"
#include "cmbtmgr.h"
#include "encounter.h"

namespace Era {

LandmarkBattle* LandmarkBattle::s_frame;

LandmarkBattle* LandmarkBattle::enter()
{
    LandmarkBattle* outer = s_frame;
    if (outer) {
        if (outer->m_claimed)
            s_frame = NULL;
        else
            outer->m_claimed = true;
    }
    return outer;
}

void LandmarkBattle::leave(LandmarkBattle* frame)
{
    s_frame = frame;
}

RescueTroops* LandmarkBattle::rescue()
{
    return s_frame ? s_frame->m_rescue : NULL;
}

void LandmarkBattle::retry()
{
    RescueTroops* plan = rescue();
    if (plan) {
        plan->left = plan->generation = 0;
        plan->slot = -1;
    }
}

LandmarkBattle::LandmarkBattle(RescueTroops* plan) : previous(s_frame), m_rescue(plan), m_claimed(false)
{
    s_frame = this;
}

LandmarkBattle::~LandmarkBattle()
{
    s_frame = previous;
}

static bool available(const combatManager& battle, int hex)
{
    return combatManager::ValidHex(hex) && !combatManager::InInvisibleColumn(hex) &&
        !battle.cell[hex].HasArmy() && battle.cell[hex].obstacleIndex < 0 && !battle.HexIsBlocked(hex);
}

static bool fits(const combatManager& battle, int hex, int second)
{
    return available(battle,hex) && (!second || available(battle,hex+second));
}

int summonPosition(const combatManager& battle,int proposed,int side,int unit,int distance)
{
    if (!combatManager::ValidHex(proposed) || unsigned(side)>1 || !unitAvailable(unit))
        return -1;
    const int second=(akCreatureTypeTraits[unit].attributes & creatureDoubleWide) ? (side ? -1 : 1) : 0;
    if (fits(battle,proposed,second))
        return proposed;

    // WOG_GetValidPositionForStack retains x,y beyond the edges of the
    // board. In 2.306 the first step is direction 3 (increasing y).
    //         5 0
    //        4 @ 1
    //         3 2
    int x=proposed%17, y=proposed/17;
    for (int d=1; d<=distance && d<=19; ++d) {
        int candidates[6*19], count=0;
        for (int i=0; i<6*d; ++i) {
            int dir=i ? i/d : 3;
            if (dir==1 || dir==4)
                x+=dir==1 ? 1 : -1;
            else {
                x+=(dir<=2 ? 1 : 0)-(y&1);
                y+=(dir==0 || dir==5) ? -1 : 1;
            }
            if (unsigned(x)<17 && unsigned(y)<11 && fits(battle,x+17*y,second))
                candidates[count++]=x+17*y;
        }
        if (count)
            return candidates[Random(0,count-1)];
    }
    return -1;
}

bool validReinforcements(const GuardHex* stacks)
{
    for (int i = 0; i < 15; ++i) {
        const GuardHex& stack = stacks[i];
        if (!stack.count) {
            if (stack.hex || stack.unit || stack.ally)
                return false;
        } else if (!unitAvailable(stack.unit) || combatManager::InInvisibleColumn(stack.hex))
            return false;
    }
    return true;
}

// The script has chosen free hexes. A wide stack needs both of its own.
void placeArrivals(combatManager& battle, const GuardHex* stacks)
{
    for (int i = 0; i < 15; ++i) {
        const GuardHex& stack = stacks[i];
        const int side = stack.ally ? 0 : 1;
        if (!stack.count || !unitAvailable(stack.unit))
            continue;
        const int hex = summonPosition(battle, stack.hex, side, stack.unit, 0);
        if (hex >= 0)
            battle.AddArmy(ECombatSide(side), TCreatureType(stack.unit), stack.count, hex, 0, 0);
    }
}
} // namespace Era
