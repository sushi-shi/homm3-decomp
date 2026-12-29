#include "era_world_impl.h"
#include "adventureobjecttype.h"
#include "era_cells.h"
#include "era_changes.h"
#include "era_creatures.h"
#include "era_sites.h"
#include "bridge.h"

#include <limits.h>

// Flags, stock and wares of the places on the map that serve a player.
namespace Era {
namespace World {

// A guarded mine without an owner keeps a stack in its first place, where
// the game looks for its guards.
static void guardFront(armyGroup& guards)
{
    if (guards.armies[0] != eCreatureNone)
        return;
    for (int i = 1; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (guards.armies[i] != eCreatureNone && guards.numTroops[i] > 0) {
            guards.Swap(i, &guards, 0);
            return;
        }
}

int objectClaim(NewmapCell& self, Call& c)
{
    const int player = c.args[0] < 0 ? NO_PLAYER : c.args[0];
    if (player >= 0 && gpGame->playerDead[player])
        return refuse(c, "the player is out of the game");
    MapTarget it;
    if (!targetAt(squarePoint(c.id), it))
        return refuse(c, "this object has no flag");
    if (flaggedSite(it.kind)) {
        const Uncovered below(&self);
        setHarvestOwner(&self, player);
        return Done;
    }
    if (it.kind == SHIPYARD) {
        gpGame->ClaimShipyard(squarePoint(c.id), player);
        return Done;
    }
    const int pool = it.kind == LIGHTHOUSE ? int(self.get_map_extraInfo()) : it.pool;
    if (pool < 0)
        return refuse(c, "this object has no flag");
    switch (it.kind) {
    case MINE:
    case LIGHTHOUSE:
        if (unsigned(pool) >= gpGame->minePool.size())
            return refuse(c, "this object has no flag");
        if (player < 0 && it.kind == MINE)
            guardFront(gpGame->minePool[pool].m_guards);
        gpGame->ClaimMine(pool, player, const_normal_action);
        return Done;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        gpGame->ClaimGenerator(pool, player);
        return Done;
    case GARRISON:
        gpGame->ClaimGarrison(pool, player);
        return Done;
    default:
        return refuse(c, "this object has no flag");
    }
}

int objectCollect(NewmapCell& self, Call& c)
{
    if (!findPlayer(c.args[0]) || gpGame->playerDead[c.args[0]])
        return refuse(c, "the player is out of the game");
    const Uncovered below(&self);
    HarvestView site = {0};
    snapshotHarvest(site, self, -1);
    if (!site.active || site.amount <= 0)
        return refuse(c, "nothing waits here");
    return collectHarvest(site, self, c.args[0]) ? Done : refuse(c, "the stock would pass the limit");
}

static generator* dwellingAt(const Call& c)
{
    MapTarget it;
    return targetAt(squarePoint(c.id), it) && it.pool >= 0 &&
           (it.kind == CREATURE_GENERATOR_1 || it.kind == CREATURE_GENERATOR_4) ? &gpGame->generatorPool[it.pool] : NULL;
}

static bool slotted(const Call& c)
{
    return unsigned(c.args[0]) < GENERATOR_CREATURE_SLOTS;
}

int objectUnit(NewmapCell&, Call& c)
{
    const generator* site = dwellingAt(c);
    if (!slotted(c))
        return fault(c, "a dwelling has slots 0 to 3");
    return number(c, site && unitAvailable(site->type[c.args[0]]) ? site->type[c.args[0]] : -1);
}

int objectRecruits(NewmapCell&, Call& c)
{
    const generator* site = dwellingAt(c);
    return slotted(c) ? number(c, site ? site->population[c.args[0]] : 0) : fault(c, "a dwelling has slots 0 to 3");
}

int objectSetRecruits(NewmapCell&, Call& c)
{
    generator* site = dwellingAt(c);
    if (!slotted(c) || c.args[1] < 0)
        return fault(c, "a dwelling has slots 0 to 3 and no negative stock");
    if (!site || !unitAvailable(site->type[c.args[0]]) || c.args[1] > SHRT_MAX)
        return refuse(c, "nobody lives here, or more than 32767 would");
    site->population[c.args[0]] = short(c.args[1]);
    return Done;
}

static TArtifact* waresAt(const NewmapCell& cell)
{
    return cell.type == BLACK_MARKET && cell.extraInfo < gpGame->BlackMarkets.size()
        ? gpGame->BlackMarkets[cell.extraInfo].artifacts : NULL;
}

int objectWare(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    const TArtifact* wares = waresAt(self);
    return wares ? wareOf(wares, c) : number(c, eArtifactNone);
}

int objectSetWare(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    TArtifact* wares = waresAt(self);
    return wares ? setWareOf(wares, c) : refuse(c, "this is not a black market");
}

}
}
