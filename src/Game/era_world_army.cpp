#include "era_world_impl.h"
#include "era_none.h"
#include "era_changes.h"
#include "creature_bank.h"
#include "creaturetype.h"
#include "era_creatures.h"
#include "era_mixed.h"
#include "era_hooks.h"
#include "era_store.h"
#include "era_troop_view.h"

#include <limits.h>
#include <vector>

// Troops, whoever holds them. Every change goes through era_troops.cpp, so a
// stack keeps or loses the numbers of the rules as in any exchange.
namespace Era {
namespace World {

enum { Places = armyGroup::ARMY_GROUP_SLOT_COUNT, HolderShift = 20 };

int armyOf(Holder holder, int index)
{
    return index < 0 ? CatalogIdNone : (int(holder) << HolderShift) | index;
}

Holder holderOf(int army) { return Holder(army >> HolderShift); }
int holderIndex(int army) { return army & ((1 << HolderShift) - 1); }

// The row of a table that an army lies in, -1 if it is elsewhere.
template <class Row>
static int rowOf(const Row* first, int rows, const armyGroup& group)
{
    const char* at = reinterpret_cast<const char*>(&group);
    const char* begin = reinterpret_cast<const char*>(first);
    return rows > 0 && at >= begin && at < reinterpret_cast<const char*>(first + rows) ? int((at - begin) / sizeof(Row)) : NoRow;
}

template <class Row>
static int rowOf(const std::vector<Row>& rows, const armyGroup& group)
{
    return rows.empty() ? NoRow : rowOf(&rows[0], int(rows.size()), group);
}

int armyNumber(const armyGroup& group)
{
    if (!gpGame)
        return CatalogIdNone;
    const int rows[] = {
        rowOf(gpGame->heroPool, kNumHeroes, group), rowOf(gpGame->townPool, group), rowOf(gpGame->garrisonPool, group),
        rowOf(gpGame->minePool, group), rowOf(gpGame->generatorPool, group), rowOf(gpGame->creature_banks, group),
        rowOf(gpGame->worldMap.BlackBoxList, group)
    };
    for (int holder = 0; holder < sizeof(rows) / sizeof(rows[0]); ++holder)
        if (rows[holder] >= 0 && findArmy(armyOf(Holder(holder), rows[holder])) == &group)
            return armyOf(Holder(holder), rows[holder]);
    return CatalogIdNone;
}

// A band on the map is a creature and a number, or a saved formation. It
// becomes an army for one call, and keep() writes the changes back.
static armyGroup s_band;

static armyGroup* band(int square)
{
    const NewmapCell* cell = findObject(square);
    if (!cell || cell->type != MONSTER || !cell->is_trigger)
        return NULL;
    s_band.Initialize();
    if (!bandRoster(*cell, squarePoint(square), s_band)) {
        s_band.armies[0] = TCreatureType(cell->objectIndex);
        s_band.numTroops[0] = cell->monster_info.qty;
    }
    return &s_band;
}

// The change of an army is complete. A band cannot vanish this way.
static int keep(int army, Call& c)
{
    if (army >> HolderShift != HeldByBand)
        return Done;
    if (!s_band.HasCreatures())
        return refuse(c, "a band needs at least one creature");
    const int square = army & ((1 << HolderShift) - 1);
    NewmapCell& cell = *findObject(square);
    cell.monster_info.qty = rememberBand(cell, squarePoint(square), s_band);
    if (unsigned(cell.object_type_index) < gpGame->worldMap.Objects.size())
        gpGame->worldMap.Objects[cell.object_type_index].extraInfo = cell.extraInfo;
    return Done;
}

armyGroup* findArmy(int id)
{
    if (!gpGame || id < 0)
        return NULL;
    const unsigned index = id & ((1 << HolderShift) - 1);
    switch (id >> HolderShift) {
    case HeldByHero: {
        hero* who = findHero(index);
        return who ? &who->heroArmy : NULL;
    }
    case HeldByTown: return index < gpGame->townPool.size() ? &gpGame->townPool[index].ownTroops() : NULL;
    case HeldByGarrison: return index < gpGame->garrisonPool.size() ? &gpGame->garrisonPool[index].garrisonArmy : NULL;
    case HeldByMine: return index < gpGame->minePool.size() ? &gpGame->minePool[index].m_guards : NULL;
    case HeldByDwelling: return index < gpGame->generatorPool.size() ? &gpGame->generatorPool[index].guards : NULL;
    case HeldByBank: return index < gpGame->creature_banks.size() ? &gpGame->creature_banks[index].guards : NULL;
    case HeldByBox: {
        std::vector<BlackBoxData>& boxes = gpGame->worldMap.BlackBoxList;
        return index < boxes.size() && boxes[index].HasCustomGuardians ? &boxes[index].Guardians : NULL;
    }
    case HeldByTreasure: {
        std::vector<TreasureData>& piles = gpGame->worldMap.CustomTreasureList;
        return index < piles.size() && piles[index].HasCustomGuardians ? &piles[index].Guardians : NULL;
    }
    case HeldByBand: return band(index);
    case HeldByFighter: return Encounter::army(index);
    default: return NULL;
    }
}

armyGroup* findTroop(int id)
{
    return id >= 0 && (id & SlotMask) < Places ? findArmy(id >> SlotBits) : NULL;
}

static bool occupied(const armyGroup& group, int slot)
{
    return group.armies[slot] >= 0 && group.numTroops[slot] > 0;
}

// ------------------------------------------------------------------ Army

int armyTroops(armyGroup& self, Call& c)
{
    for (int i = 0; i < Places; ++i)
        if (occupied(self, i))
            append(c, c.id * SlotRange + i);
    return Done;
}

int armyCount(armyGroup& self, Call& c)
{
    __int64 total = 0;
    for (int i = 0; i < Places; ++i)
        if (occupied(self, i) && self.armies[i] == c.args[0])
            total += self.numTroops[i];
    return number(c, total > INT_MAX ? INT_MAX : int(total));
}

int armyRoom(armyGroup& self, Call& c)
{
    return number(c, ordinaryUnit(c.args[0]) && self.CanJoin(TCreatureType(c.args[0])));
}

int armyAdd(armyGroup& self, Call& c)
{
    const int unit = c.args[0], count = c.args[1];
    if (count <= 0)
        return fault(c, "add a positive count");
    if (!ordinaryUnit(unit))
        return refuse(c, "this game lacks the creature");
    int place = NoSlot;
    for (int i = 0; i < Places && place < 0; ++i)
        if (occupied(self, i) && self.armies[i] == unit)
            place = i;
    for (int j = 0; j < Places && place < 0; ++j)
        if (!occupied(self, j))
            place = j;
    if (place < 0 || (occupied(self, place) && count > INT_MAX - self.numTroops[place]))
        return refuse(c, "the army has no room");
    Troops::put(self, place, unit, count + (occupied(self, place) ? self.numTroops[place] : 0));
    return keep(c.id, c);
}

// Rules can still take what a stack carries.
static void clearPlace(armyGroup& self, int slot, int army)
{
    if (army >> HolderShift == HeldByHero)
        dismissing(self, slot);
    self.Dismiss(slot);
}

int armySet(armyGroup& self, Call& c)
{
    const int holder = c.id;
    const int slot = c.args[0] - 1, unit = c.args[1], count = c.args[2];
    if (unsigned(slot) >= Places || count < 0)
        return fault(c, "expected a place from 1 to 7 and a count");
    if (!count) {
        if (occupied(self, slot))
            clearPlace(self, slot, holder);
        return keep(c.id, c);
    }
    // Banks and events may hold a commander among their guards.
    if (!unitAvailable(unit) || (!ordinaryUnit(unit) && !figureUnit(unit)))
        return refuse(c, "this game lacks the creature");
    Troops::put(self, slot, unit, count);
    return keep(c.id, c);
}

// ----------------------------------------------------------------- Troop

int troopId(armyGroup&, Call& c) { return number(c, c.id); }
int troopSlot(armyGroup&, Call& c) { return number(c, (c.id & SlotMask) + 1); }

int troopHero(armyGroup&, Call& c) { return handle(c, Troops::heroOf(c.id)); }

int troopCreature(armyGroup& self, Call& c)
{
    const int slot = c.id & SlotMask;
    return number(c, occupied(self, slot) ? int(self.armies[slot]) : eCreatureNone);
}

int troopParted(armyGroup&, Call& c)
{
    const Troops::Load* parts = splitParts();
    if (!parts || !Store::validName(c.text))
        return fault(c, "only a split that a player is choosing has parts");
    return number(c, Troops::valueOf(parts[c.args[1] ? Troops::To : Troops::From], c.text));
}

int troopFree(armyGroup& self, Call& c)
{
    const int slot = c.id & SlotMask;
    return number(c, occupied(self, slot) && !Troops::burdened(self, slot));
}

int troopCount(armyGroup& self, Call& c)
{
    const int slot = c.id & SlotMask;
    return number(c, occupied(self, slot) ? self.numTroops[slot] : 0);
}

int troopCountSet(armyGroup& self, Call& c)
{
    const int holder = c.id >> SlotBits;
    const int slot = c.id & SlotMask;
    if (c.args[0] < 0)
        return fault(c, "a count cannot be negative");
    if (!occupied(self, slot))
        return c.args[0] ? refuse(c, "the place is empty") : Done;
    if (c.args[0])
        Troops::put(self, slot, self.armies[slot], c.args[0]);
    else
        clearPlace(self, slot, holder);
    return keep(c.id >> SlotBits, c);
}

int troopMoveTo(armyGroup& self, Call& c)
{
    const int slot = c.id & SlotMask;
    // A band is an army for one call only, and two of them would be the same.
    if (c.id >> SlotBits >> HolderShift == HeldByBand || c.args[0] >> HolderShift == HeldByBand)
        return refuse(c, "a band of the map keeps to itself");
    armyGroup* target = findArmy(c.args[0]);
    if (!target)
        return fault(c, "a troop needs another army to join");
    if (!occupied(self, slot) || target == &self)
        return refuse(c, "there is nobody to move");
    if ((c.id >> (SlotBits + HolderShift)) == HeldByHero && self.GetNumArmies() <= 1)
        return refuse(c, "a hero needs an army");
    return self.Combine(slot, *target, NoSlot) ? Done : refuse(c, "the army has no room");
}

int troopJoin(armyGroup& self, Call& c)
{
    const int slot = c.id & SlotMask, to = c.args[0] & SlotMask, count = c.args[1];
    if (c.id >> SlotBits >> HolderShift == HeldByBand || c.args[0] >> SlotBits >> HolderShift == HeldByBand)
        return refuse(c, "a band of the map keeps to itself");
    armyGroup* other = findTroop(c.args[0]);
    if (!other || !occupied(*other, to) || count < 1)
        return fault(c, "expected a stack and a positive count");
    if (!occupied(self, slot) || other == &self || self.numTroops[slot] < count ||
        other->numTroops[to] > INT_MAX - count)
        return refuse(c, "the stack is too small, or the other one too large");
    const int size = other->numTroops[to] + count;
    if (!Troops::transfer(self, slot, *other, to, size, other->armies[to]))
        return refuse(c, "the stacks cannot join");
    self.numTroops[slot] -= count;
    if (!self.numTroops[slot])
        self.armies[slot] = eCreatureNone;
    other->numTroops[to] = size;
    return Done;
}

int troopTrain(armyGroup& self, Call& c)
{
    const int slot = c.id & SlotMask;
    if (!occupied(self, slot))
        return refuse(c, "the place is empty");
    if (!ordinaryUnit(c.args[0]) || !Troops::train(self, slot, c.args[0]))
        return refuse(c, "this game lacks the creature, or the stack is one already");
    self.armies[slot] = TCreatureType(c.args[0]);
    return keep(c.id >> SlotBits, c);
}

int troopBecome(armyGroup& self, Call& c)
{
    const int slot = c.id & SlotMask;
    if (!occupied(self, slot))
        return refuse(c, "the place is empty");
    if (!ordinaryUnit(c.args[0]))
        return refuse(c, "this game lacks the creature");
    Troops::become(self, slot, c.args[0]);
    return self.armies[slot] == c.args[0] ? keep(c.id >> SlotBits, c) : refuse(c, "the stack cannot change");
}

}
}
