#include "era_world_impl.h"
#include "era_rules.h"
#include "adventureobjecttype.h"
#include "advmgr.h"
#include "text.h"
#include "era_calendar.h"
#include "era_cells.h"
#include "era_changes.h"
#include "era_creatures.h"
#include "era_mithril.h"
#include "era_options.h"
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

int objectPledged(NewmapCell&, Call& c)
{
    MapTarget it;
    return number(c, targetAt(squarePoint(c.id), it) && it.kind == CREATURE_GENERATOR_1 && unsigned(it.subtype - 80) < 9 &&
                     plugins() && !setting(World::SettingPlainDwellings));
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

bool siteStock(NewmapCell& cell, int& resource, int& amount)
{
    const Uncovered below(&cell);
    HarvestView site = {0};
    snapshotHarvest(site, cell, -1);
    resource = site.resource;
    amount = site.amount;
    return site.active != 0;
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

mine* mineAt(const Call& c)
{
    MapTarget it;
    if (!targetAt(squarePoint(c.id), it) || it.kind != MINE || it.pool < 0)
        return NULL;
    mine& source = gpGame->minePool[it.pool];
    return unsigned(source.type) < NUM_RESOURCES ? &source : NULL;
}

int objectName(NewmapCell& self, Call& c)
{
    const mine* source = mineAt(c);
    const Uncovered below(&self);
    return words(c, source ? gMineDescriptions[source->type] : kindName(&self));
}

int objectYield(NewmapCell&, Call& c)
{
    const mine* source = mineAt(c);
    return number(c, source ? mineYield(int(source - &gpGame->minePool[0]), source->type,
                                        gMineCharacteristics[source->type]) : 0);
}

// A sign takes the entrance of a closed mine.
//
//     . M M .        . M M .
//     . M M .   ->   . M M .
//     . . M @        . . S @       @ hero, S sign, can no longer be entered
int objectClose(NewmapCell& self, Call& c)
{
    const type_point at = squarePoint(c.id);
    if (!mineAt(c))
        return refuse(c, "this is not an open mine");
    if (gpAdvManager)
        gpAdvManager->showPlace(at, 500);
    mineAt(c)->playerOwner = NO_PLAYER;
    const Uncovered below(&self);
    if (hasTemplate(SIGN, 0))
        gpGame->InsertObject(at.x, at.y, at.z, SIGN, 0, 0);
    // UN:I uses a sign for the drawing and OBJ_BLANK_1 for the object.
    // TR:E1 P0 clears the entrance and sets the blocked bit.
    self.type = TAdventureObjectType(1);
    self.objectIndex = 0;
    self.is_trigger = false;
    self.IsBlocked = true;
    self.Passable = false;
    return Done;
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

static bool camp(const NewmapCell& cell)
{
    return cell.type == REFUGEE_CAMP && cell.is_trigger;
}

int objectPopulate(NewmapCell& self, Call& c)
{
    const int slot = c.args[0], unit = c.args[1], count = c.args[2];
    if (!slotted(c) || count < 0)
        return fault(c, "a dwelling has slots 0 to 3 and no negative stock");
    if (!unitAvailable(unit) || count > SHRT_MAX)
        return refuse(c, "this game lacks the creature, or more than 32767 would live here");
    if (generator* site = dwellingAt(c)) {
        site->type[slot] = TCreatureType(unit);
        site->population[slot] = short(count);
        return Done;
    }
    const Uncovered below(&self);
    if (!camp(self) || slot)
        return refuse(c, "nobody can live here");
    self.objectIndex = unit;
    self.extraInfo = count;
    return Done;
}

int objectRoam(NewmapCell& self, Call& c)
{
    return letRoam(self) ? Done : refuse(c, "only a band can wander, and not too many of them");
}

int objectUnit(NewmapCell& self, Call& c)
{
    const generator* site = dwellingAt(c);
    if (!slotted(c))
        return fault(c, "a dwelling has slots 0 to 3");
    const Uncovered below(&self);
    if (camp(self))
        return number(c, c.args[0] ? -1 : self.objectIndex);
    return number(c, site && unitAvailable(site->type[c.args[0]]) ? site->type[c.args[0]] : -1);
}

int objectRecruits(NewmapCell& self, Call& c)
{
    const generator* site = dwellingAt(c);
    const Uncovered below(&self);
    if (camp(self))
        return slotted(c) ? number(c, c.args[0] ? 0 : int(self.extraInfo)) : fault(c, "a dwelling has slots 0 to 3");
    return slotted(c) ? number(c, site ? site->population[c.args[0]] : 0) : fault(c, "a dwelling has slots 0 to 3");
}

int objectSetRecruits(NewmapCell& self, Call& c)
{
    generator* site = dwellingAt(c);
    if (!slotted(c) || c.args[1] < 0)
        return fault(c, "a dwelling has slots 0 to 3 and no negative stock");
    const Uncovered below(&self);
    if (camp(self) && !c.args[0] && c.args[1] <= SHRT_MAX) {
        self.extraInfo = c.args[1];
        return Done;
    }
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
