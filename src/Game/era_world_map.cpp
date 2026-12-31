#include "era_world_impl.h"
#include "adventureobjecttype.h"
#include "era_abyss.h"
#include "era_cells.h"
#include "era_creature_bank.h"
#include "era_sites.h"
#include "era_hooks.h"
#include "era_options.h"
#include "era_calendar.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace Era {
namespace World {

// ---------------------------------------------------------------- Object
// The call's id is the square. The cell alone does not know where it lies.

int objectKind(NewmapCell& self, Call& c) { return number(c, self.type); }
int objectSite(NewmapCell& self, Call& c) { return number(c, canUncover(&self) ? self.get_map_object() : self.type); }
int objectSubtype(NewmapCell& self, Call& c) { return number(c, self.objectIndex); }
int objectX(NewmapCell&, Call& c) { return number(c, c.id & SquareMask); }
int objectY(NewmapCell&, Call& c) { return number(c, (c.id >> SquareBits) & SquareMask); }
int objectZ(NewmapCell&, Call& c) { return number(c, (c.id >> LayerShift) & LayerMask); }
int objectId(NewmapCell&, Call& c) { return number(c, c.id); }
int objectSquare(NewmapCell&, Call& c) { return handle(c, c.id); }

// Other kinds keep something else in these bits.
static bool keepsVisitors(const NewmapCell& site)
{
    switch (site.type) {
    case UNIVERSITY: case FOUNTAIN_OF_FORTUNE: case PYRAMID: case SHRINE1: case SHRINE2: case SHRINE3: case TREE_OF_KNOWLEDGE:
    case WAGON: case Warehouse: case WARRIOR_TOMB: case WATER_WHEEL: case WINDMILL: case WITCH_HUT: return true;
    default: return bankOf(site.type, site.objectIndex) >= 0;
    }
}

// What is inside a garden is told by a mark of the player, not of the garden.
static bool gardenKept(const NewmapCell& self) { return self.type == MYSTICAL_GARDEN && unsigned(self.GetItemId()) < 32; }

int objectKnown(NewmapCell& self, Call& c)
{
    if (gardenKept(self))
        return number(c, findPlayer(c.args[0]) &&
                             (gpGame->player[c.args[0]].MysticalGardenFlags & (1UL << self.GetItemId())) != 0);
    if (self.type == OBELISK)
        return number(c, findPlayer(c.args[0]) && unsigned(self.extraInfo) < sizeof(gpGame->obeliskPool) &&
                             (gpGame->obeliskPool[self.extraInfo] & (1 << c.args[0])));
    return number(c, findPlayer(c.args[0]) && keepsVisitors(self) && self.PlayerKnowsCell(short(c.args[0])));
}

int objectMarkKnown(NewmapCell& self, Call& c)
{
    if (!findPlayer(c.args[0]))
        return fault(c, "nobody to remember the place");
    if (gardenKept(self)) {
        gpGame->player[c.args[0]].MysticalGardenFlags |= 1UL << self.GetItemId();
        return Done;
    }
    if (!keepsVisitors(self))
        return refuse(c, "nobody remembers a visit to this kind of object");
    self.item_id.visited_bits |= 1 << c.args[0];
    return Done;
}

// Every place of a kind has a number, and the hero a bit for each.
int objectVisitedBy(NewmapCell& self, Call& c)
{
    const hero* who = findHero(c.args[0]);
    if (!who)
        return fault(c, "nobody who could have been here");
    const Uncovered below(&self);
    int place = int(self.extraInfo);
    unsigned been = 0;
    switch (self.type) {
    case ARENA: been = who->ArenaFlags; break;
    case DEFENSE_TOWER: been = who->DefenseTowerFlags; break;
    case GARDEN_OF_REVELATION: been = who->GardenOfRevelationFlags; break;
    case LIBRARY: been = who->LibraryFlags; break;
    case MAGIC_SCHOOL: been = who->MagicSchoolFlags; break;
    case MERC_CAMP: been = who->MercCampFlags; break;
    case POWER_SCHOOL: been = who->PowerSchoolFlags; break;
    case WAR_SCHOOL: been = who->WarSchoolFlags; break;
    case TRAINING_GROUNDS:
        place = self.GetItemId();
        been = who->TrainingGroundFlags;
        break;
    default:
        break;
    }
    return number(c, unsigned(place) < 32 && (been & (1UL << place)) != 0);
}

int objectExperience(NewmapCell& self, Call& c)
{
    const hero* who = findHero(c.args[0]);
    const Uncovered below(&self);
    return who ? number(c, int(who->GetExperienceBonusFactor() * adventureExperience(*who, self, squarePoint(c.id)))) :
        fault(c, "nobody who could learn here");
}

int objectTown(NewmapCell&, Call& c)
{
    MapTarget it;
    return handle(c, targetAt(squarePoint(c.id), it) && it.kind == TOWN ? it.pool : -1);
}

int objectGuards(NewmapCell& self, Call& c)
{
    if (self.type == ARTIFACT || self.type == SPELL_SCROLL || self.type == RESOURCE) {
        const int pile = self.IsCustomized() ? armyOf(HeldByTreasure, self.get_custom_index()) : -1;
        return handle(c, findArmy(pile) ? pile : -1);
    }
    MapTarget it;
    if (!targetAt(squarePoint(c.id), it))
        return handle(c, -1);
    switch (it.kind) {
    case TOWN: return handle(c, armyOf(HeldByTown, it.pool));
    case GARRISON: return handle(c, armyOf(HeldByGarrison, it.pool));
    case MINE: return handle(c, armyOf(HeldByMine, it.pool));
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4: return handle(c, armyOf(HeldByDwelling, it.pool));
    case MONSTER: return handle(c, armyOf(HeldByBand, squareOf(it.x, it.y, it.z)));
    case EVENT:
    case BLACK_BOX: {
        ExtraInfoUnion info;
        info.extraInfo = gpGame->get_cell(type_point(it.x, it.y, it.z))->get_map_extraInfo();
        const int box = armyOf(HeldByBox, info.event_info.get_index());
        return handle(c, findArmy(box) ? box : -1);
    }
    default: return handle(c, bankOf(it.kind, it.subtype) >= 0 ? armyOf(HeldByBank, it.pool) : -1);
    }
}

int objectOwner(NewmapCell& self, Call& c)
{
    MapTarget it;
    const bool rider = self.type == HERO && unsigned(self.extraInfo) < kNumHeroes;
    const int lord = rider ? owner(gpGame->heroPool[self.extraInfo].playerOwner) : NO_PLAYER;
    if (!targetAt(squarePoint(c.id), it))
        return handle(c, lord);
    if (it.kind == SHIPYARD || it.kind == LIGHTHOUSE) {
        ExtraInfoUnion info;
        info.extraInfo = gpGame->get_cell(type_point(it.x, it.y, it.z))->get_map_extraInfo();
        if (it.kind == SHIPYARD)
            return number(c, owner(info.shipyard_info.owner));
        return number(c, info.extraInfo < gpGame->minePool.size()
                         ? owner(gpGame->minePool[info.extraInfo].playerOwner) : NO_PLAYER);
    }
    if (flaggedSite(it.kind)) {
        const Uncovered below(&self);
        return number(c, owner(harvestOwner(&self)));
    }
    if (it.pool < 0)
        return handle(c, lord);
    switch (it.kind) {
    case TOWN: return number(c, owner(gpGame->townPool[it.pool].playerOwner));
    case GARRISON: return number(c, owner(gpGame->garrisonPool[it.pool].playerOwner));
    case MINE: return number(c, owner(gpGame->minePool[it.pool].playerOwner));
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4: return number(c, owner(gpGame->generatorPool[it.pool].get_owner()));
    default: return handle(c, lord);
    }
}

// A sign and a bottle keep their text in one pool.
static Sign* writing(const NewmapCell& self)
{
    return (self.type == SIGN || self.type == OCEAN_BOTTLE) && self.extraInfo < gpGame->signPool.size() ?
        &gpGame->signPool[self.extraInfo] : NULL;
}

int objectHero(NewmapCell& self, Call& c) { return number(c, self.type == HERO ? int(self.GetHeroId()) : eHeroNone); }

int objectEntrance(NewmapCell& self, Call& c)
{
    if (self.cell_is_trigger() || unsigned(self.object_type_index) >= gpGame->worldMap.Objects.size())
        return number(c, c.id);
    const type_point at = gpGame->worldMap.Objects[self.object_type_index].get_trigger();
    return number(c, squareOf(at.x, at.y, at.z));
}

// The author of a map gives a band a message in a list that rules share.
static MonsterData* speaker(const NewmapCell& self)
{
    std::vector<MonsterData>& list = gpGame->worldMap.CustomMonsterList;
    return self.type == MONSTER && self.monster_info.custom && self.monster_info.index < list.size() ?
        &list[self.monster_info.index] : NULL;
}

int objectInscription(NewmapCell& self, Call& c)
{
    if (const MonsterData* band = speaker(self))
        return words(c, band->Message.original().c_str());
    const Sign* sign = writing(self);
    if (!sign)
        return words(c, "");
    return words(c, sign->hasText ? sign->signText.original().c_str() : signLine(self, squarePoint(c.id)));
}

int objectInscribe(NewmapCell& self, Call& c)
{
    if (MonsterData* band = speaker(self)) {
        band->Message = c.text;
        return Done;
    }
    if (self.type == MONSTER && *c.text) {
        ExtraInfoUnion info;
        info.extraInfo = self.extraInfo;
        if (!setUpBand(info, c.text, eArtifactNone))
            return refuse(c, "too many bands have something to say");
        self.extraInfo = info.extraInfo;
        if (unsigned(self.object_type_index) < gpGame->worldMap.Objects.size())
            gpGame->worldMap.Objects[self.object_type_index].extraInfo = self.extraInfo;
        return Done;
    }
    if (self.type == MONSTER)
        return Done;
    Sign* sign = writing(self);
    if (!sign)
        return refuse(c, "nothing can be written on this object");
    sign->signText = c.text;
    sign->hasText = *c.text != 0;
    return Done;
}

}
}
