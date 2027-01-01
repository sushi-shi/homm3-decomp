#include "era_world_impl.h"
#include "era_roamers.h"
#include "era_creature_bank.h"
#include "creature_bank.h"
#include "university_window.h"
#include "events.h"
#include "adventureobjecttype.h"
#include "era_abyss.h"
#include "advmgr.h"
#include "text.h"
#include "era_calendar.h"
#include "era_cells.h"
#include "era_changes.h"
#include "era_creatures.h"
#include "era_dwelling_types.h"
#include "era_mithril.h"
#include "era_sites.h"
#include "bridge.h"
#include "state.h"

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

bool siteStock(NewmapCell& cell, int& resource, int& amount)
{
    const Uncovered below(&cell);
    HarvestView site;
    snapshotHarvest(site, cell);
    resource = site.resource;
    amount = site.amount;
    return site.active;
}

int objectCollect(NewmapCell& self, Call& c)
{
    if (!findPlayer(c.args[0]) || gpGame->playerDead[c.args[0]])
        return refuse(c, "the player is out of the game");
    const Uncovered below(&self);
    HarvestView site;
    snapshotHarvest(site, self);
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

int objectSprite(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    const NewfullMap& map = gpGame->worldMap;
    if (self.type == EVENT || unsigned(self.object_type_index) >= map.Objects.size())
        return words(c, "");
    const unsigned id = map.Objects[self.object_type_index].TypeID;
    if (id >= map.ObjectTypes.size() || map.ObjectTypes[id].Type != self.type)
        return words(c, "");
    return words(c, map.ObjectTypes[id].ImageName.c_str());
}

int objectVariant(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    return number(c, self.objectIndex);
}

int objectCourse(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    type_university* school = self.type == UNIVERSITY ? self.get_university() : NULL;
    if (unsigned(c.args[0]) >= UNIVERSITY_SKILL_COUNT)
        return fault(c, "a university has slots 0 to 3");
    return number(c, school ? school->skills[c.args[0]] : eSecSkillNone);
}

int objectSetCourse(NewmapCell& self, Call& c)
{
    if (unsigned(c.args[0]) >= UNIVERSITY_SKILL_COUNT || unsigned(c.args[1]) >= kNumSecSkills)
        return fault(c, "a university has slots 0 to 3, each for a secondary skill");
    const Uncovered below(&self);
    type_university* school = self.type == UNIVERSITY ? self.get_university() : NULL;
    if (!school)
        return refuse(c, "only a university has courses");
    school->skills[c.args[0]] = TSecondarySkill(c.args[1]);
    return Done;
}

int objectPeek(NewmapCell& self, Call& c)
{
    const Uncovered below(&self);
    hero* who = findHero(c.args[0]);
    if (self.type != UNIVERSITY || !who || !watching())
        return refuse(c, "only a university shows what it teaches, to somebody who watches");
    type_university_window window(who, self.get_university(), false);
    window.QuickView();
    return Done;
}

// The packed goods of a mill, a garden or a fire have no room for Mithril.
// The bars wait beside them and are what a visitor gets.
int objectFill(NewmapCell& self, Call& c)
{
    const int goods = c.args[0], amount = c.args[1];
    if (unsigned(goods) > NUM_RESOURCES || amount < 0)
        return fault(c, "unknown resource or a negative amount");
    const Uncovered below(&self);
    const bool bars = goods == NUM_RESOURCES;
    const int packed = bars ? CRYSTAL : goods;
    if (self.object_type_index < 0)
        return refuse(c, "nothing here holds goods");
    switch (self.type) {
    case RESOURCE:
        if (!bars && self.objectIndex == NUM_RESOURCES) {
            // The picture stays that of the bars.
            const int units = goods == GOLD ? amount / GOLD_PER_PILE_UNIT : amount;
            if (units < 1 || units > 0x7ffff)
                return refuse(c, "a pile holds 1 to 524287 units, a hundred gold each");
            self.objectIndex = goods;
            if (self.IsCustomized())
                self.custom_resource_info.qty = units;
            else
                self.extraInfo = units;
            break;
        }
        if (!bars || self.objectIndex == NUM_RESOURCES || (self.IsCustomized() &&
            (unsigned(self.get_custom_index()) >= gpGame->worldMap.CustomTreasureList.size() || !plainPickup(self))) ||
            !placeMithril(&self, squarePoint(c.id), amount))
            return refuse(c, "this pile keeps its goods");
        break;
    case CAMPFIRE:
        if (packed == GOLD || amount > 0xffff)
            return refuse(c, "a campfire holds up to 65535 of the goods besides gold");
        self.extraInfo = unsigned(amount) << CampfireBits | packed;
        break;
    case WINDMILL:
        if (packed == GOLD || packed == WOOD || (!bars && amount > 15))
            return refuse(c, "a windmill gives up to 15 of the goods besides wood and gold");
        self.set_windmill(EGameResource(packed), short(min(amount, 15)));
        break;
    case WATER_WHEEL:
        if (goods != GOLD || amount > SHRT_MAX)
            return refuse(c, "a water wheel gives gold");
        self.set_wheel_gold(short(amount));
        return Done;
    case MYSTICAL_GARDEN:
        if (!bars)
            return refuse(c, "a garden can only change to Mithril");
        self.mystic_garden_info.resource = EGameResource(packed);
        break;
    case Warehouse:
        return fillWarehouse(&self, goods, amount) ? Done : refuse(c, "a warehouse holds up to 1023 of its goods");
    default:
        return refuse(c, "this object holds no goods");
    }
    store(MithrilCache, self.object_type_index, bars ? amount : 0);
    return Done;
}

// The original asks for nothing but that the square left of the shipyard's entrance is no entrance.
//
//     L L S S
//     L L * S      *: the entrance, L: the lighthouse, S: the shipyard
static bool lightFits(const Call& c)
{
    MapTarget it;
    return targetAt(squarePoint(c.id), it) && it.kind == SHIPYARD && it.x > 0 && hasTemplate(LIGHTHOUSE, 0) &&
           !gpGame->worldMap.cell(it.x - 1, it.y, it.z)->cell_is_trigger();
}

int objectCanLight(NewmapCell&, Call& c) { return number(c, lightFits(c)); }

int objectLight(NewmapCell& self, Call& c)
{
    if (!lightFits(c))
        return refuse(c, "there is no room beside a shipyard");
    const type_point at = squarePoint(c.id);
    ExtraInfoUnion yard;
    yard.extraInfo = self.get_map_extraInfo();
    mine light;
    light.type = mine::MINE_TYPE_LIGHTHOUSE;
    light.mapX = u8(at.x - 1);
    light.mapY = u8(at.y);
    light.mapZ = u8(at.z);
    const int index = gpGame->minePool.size();
    gpGame->minePool.push_back(light);
    const int before = gpGame->worldMap.Objects.size();
    gpGame->InsertObject(light.mapX, light.mapY, light.mapZ, LIGHTHOUSE, 0, index);
    if (gpGame->worldMap.Objects.size() == before) {
        gpGame->minePool.pop_back();
        return refuse(c, "the lighthouse cannot be drawn");
    }
    gpGame->ClaimMine(index, yard.shipyard_info.owner, const_normal_action);
    changedMap();
    return Done;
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
    self.type = TAdventureObjectType(CatalogObjectUnused1);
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
    return roamerOf(self) >= 0 || letRoam(self) ? Done : refuse(c, "only a band can wander, and not too many of them");
}

int objectRoamer(NewmapCell& self, Call& c) { return number(c, roamerOf(self) + 1); }

int objectMarchTo(NewmapCell& self, Call& c)
{
    const int player = c.args[1];
    if (!findPlayer(player) || gpGame->playerDead[player])
        return refuse(c, "the player is out of the game");
    if (!sendRoamerTo(self, squarePoint(c.args[0]), player))
        return refuse(c, "a wandering band needs open land or an entrance on this level");
    return Done;
}

int objectPursue(NewmapCell& self, Call& c)
{
    if (c.args[0] < 1 || c.args[0] > 255)
        return fault(c, "a band sees 1 to 255 squares far");
    return sendRoamer(self, c.args[1], c.args[2], c.args[0]) ? Done : refuse(c, "the band does not wander");
}

int objectName(NewmapCell& self, Call& c)
{
    if (const mine* source = mineAt(c))
        return words(c, gMineDescriptions[source->type]);
    if (const generator* site = dwellingAt(c))
        return words(c, dwellingName(site->genClass, site->genType));
    const Uncovered below(&self);
    return words(c, self.type == CREATURE_BANK ? bankTraits(self.objectIndex).m_name.c_str() : kindName(&self));
}

int objectUnit(NewmapCell& self, Call& c)
{
    const generator* site = dwellingAt(c);
    if (!slotted(c))
        return fault(c, "a dwelling has slots 0 to 3");
    const Uncovered below(&self);
    if (camp(self))
        return number(c, c.args[0] ? -1 : self.objectIndex);
    return number(c, site && unitAvailable(site->type[c.args[0]]) ? site->type[c.args[0]] : eCreatureNone);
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
