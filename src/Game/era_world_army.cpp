#include "era_world_impl.h"
#include "era_changes.h"
#include "creature_bank.h"
#include "creaturetype.h"
#include "era_creatures.h"
#include "era_ranks.h"

#include <limits.h>
#include <vector>

// Troops, whoever holds them. Every change goes through the bookkeeping of
// stack experience, so a stack keeps or loses its rank as in any exchange.
namespace Era {
namespace World {

enum { Places = armyGroup::ARMY_GROUP_SLOT_COUNT, HolderShift = 20 };

int armyOf(Holder holder, int index)
{
    return index < 0 ? -1 : (int(holder) << HolderShift) | index;
}

armyGroup* findArmy(int id)
{
    if (!gpGame || id < 0)
        return NULL;
    const unsigned index = id & ((1 << HolderShift) - 1);
    switch (id >> HolderShift) {
    case HeldByHero: return index < kNumHeroes ? &gpGame->heroPool[index].heroArmy : NULL;
    case HeldByTown: return index < gpGame->townPool.size() ? &gpGame->townPool[index].ownTroops() : NULL;
    case HeldByGarrison: return index < gpGame->garrisonPool.size() ? &gpGame->garrisonPool[index].garrisonArmy : NULL;
    case HeldByMine: return index < gpGame->minePool.size() ? &gpGame->minePool[index].m_guards : NULL;
    case HeldByDwelling: return index < gpGame->generatorPool.size() ? &gpGame->generatorPool[index].guards : NULL;
    case HeldByBank: return index < gpGame->creature_banks.size() ? &gpGame->creature_banks[index].guards : NULL;
    default: return NULL;
    }
}

armyGroup* findTroop(int id)
{
    return id >= 0 && (id & 7) < Places ? findArmy(id >> 3) : NULL;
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
            append(c, c.id * 8 + i);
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

int armyPut(armyGroup& self, Call& c)
{
    const int slot = c.args[0] - 1, count = c.args[2];
    if (unsigned(slot) >= Places || count < 0)
        return fault(c, "a place is 1 to 7 and a count cannot be negative");
    if (count && !ordinaryUnit(c.args[1]))
        return refuse(c, "this game lacks the creature");
    if (count)
        setStack(self, slot, c.args[1], count);
    else if (occupied(self, slot))
        removeStack(self, slot);
    return Done;
}

int armyAdd(armyGroup& self, Call& c)
{
    const int unit = c.args[0], count = c.args[1];
    if (count <= 0)
        return fault(c, "add a positive count");
    if (!ordinaryUnit(unit))
        return refuse(c, "this game lacks the creature");
    int place = -1;
    for (int i = 0; i < Places && place < 0; ++i)
        if (occupied(self, i) && self.armies[i] == unit)
            place = i;
    for (int j = 0; j < Places && place < 0; ++j)
        if (!occupied(self, j))
            place = j;
    if (place < 0 || (occupied(self, place) && count > INT_MAX - self.numTroops[place]))
        return refuse(c, "the army has no room");
    setStack(self, place, unit, count + (occupied(self, place) ? self.numTroops[place] : 0));
    return Done;
}

// ----------------------------------------------------------------- Troop

int troopSlot(armyGroup&, Call& c) { return number(c, (c.id & 7) + 1); }

int troopCreature(armyGroup& self, Call& c)
{
    const int slot = c.id & 7;
    return number(c, occupied(self, slot) ? int(self.armies[slot]) : -1);
}

int troopFree(armyGroup& self, Call& c)
{
    const int slot = c.id & 7;
    struct Era::TroopSlot troops[armyGroup::ARMY_GROUP_SLOT_COUNT] = {{0}};
    return number(c, occupied(self, slot) && snapshotArmy(troops, self) && !troops[slot].banners);
}

int troopCount(armyGroup& self, Call& c)
{
    const int slot = c.id & 7;
    return number(c, occupied(self, slot) ? self.numTroops[slot] : 0);
}

int troopCountSet(armyGroup& self, Call& c)
{
    const int slot = c.id & 7;
    if (c.args[0] < 0)
        return fault(c, "a count cannot be negative");
    if (!occupied(self, slot))
        return c.args[0] ? refuse(c, "the place is empty") : Done;
    if (c.args[0])
        setStack(self, slot, self.armies[slot], c.args[0]);
    else
        removeStack(self, slot);
    return Done;
}

int troopBecome(armyGroup& self, Call& c)
{
    const int slot = c.id & 7;
    if (!occupied(self, slot))
        return refuse(c, "the place is empty");
    if (!ordinaryUnit(c.args[0]))
        return refuse(c, "this game lacks the creature");
    retrain(self, slot, c.args[0]);
    return self.armies[slot] == c.args[0] ? Done : refuse(c, "the stack cannot change");
}

}
}
