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
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "armygrp.h"
#include "misc.h"
#include "era.h"
#include "era_changes.h"
#include "era_dialog.h"
#include "era_rule_orders.h"
#include "module_memory.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include "era_creatures.h"
#include "era_rule_world.h"

namespace Era {
namespace Rules {

struct RosterValues {
    int value[UnitStats];
    void read(int unit);
    void write(int unit, unsigned mask) const;
    bool same(int unit, unsigned mask) const;
};

// An upgrade is a projection from the original roster, never an increment
// to the result of a previous load. Only declared columns are ever written.
static RosterValues s_start[Creatures];
static unsigned s_managed[Creatures];
static bool s_loaded;

static int& column(int unit, int stat)
{
    TCreatureTypeTraits& t = creatureTable[unit];
    switch (stat) {
    case UnitAttack: return t.attackSkill;
    case UnitDefense: return t.defenseSkill;
    case UnitHealth: return t.hitPoints;
    case UnitSpeed: return t.speed;
    case UnitShots: return t.numShots;
    case UnitGrowth: return t.growthRate;
    default: return t.cost[stat - UnitCost];
    }
}

void RosterValues::read(int unit)
{
    for (int i = 0; i < UnitStats; ++i)
        value[i] = column(unit, i);
}

void RosterValues::write(int unit, unsigned mask) const
{
    for (int i = 0; i < UnitStats; ++i)
        if (mask & (1u << i))
            column(unit, i) = value[i];
}

bool RosterValues::same(int unit, unsigned mask) const
{
    for (int i = 0; i < UnitStats; ++i)
        if ((mask & (1u << i)) && column(unit, i) != value[i])
            return false;
    return true;
}

static bool rosterValue(int unit, int stat, int& result)
{
    Facts view = {0};
    view.base = s_start[unit].value[stat];
    view.amount = stat >= UnitCost ? priceOf(stat - UnitCost, unit) : unitsOf(unit);
    const Api* api = active();
    std::vector<Call> calls;
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source == Roster && t.stat == stat && (t.creature < 0 || t.creature == unit)) {
            Call c = delivery(i, -1, unit, unit, view);
            c.view.rank = creatureTable[unit].level + 1;
            calls.push_back(c);
        }
    }
    const int low = stat == UnitHealth || stat == UnitSpeed || stat == UnitGrowth ? 1 : 0;
    const int high = stat == UnitHealth || stat >= UnitCost ? 1000000 : stat == UnitSpeed ? 99 : 255;
    Decision estimate;
    if (!estimate.prepare(calls, low, high) || estimate.count() != 1)
        return false;
    result = estimate.branch(0).value;
    return true;
}

void resetRosterValues()
{
    if (!s_loaded)
        return;
    for (int id = 0; id < Creatures; ++id)
        if (s_managed[id])
            s_start[id].write(id, s_managed[id]);
    s_loaded = false;
}

static bool inRoster(int id)
{
    // Four unoccupied slots between elemental upgrades and the machines
    // have entries in some creature tables, but are never recruitable.
    return !(id >= 122 && id < 130 && id % 2 == 0) && ordinaryUnit(id) &&
           creatureTable[id].m_name && creatureTable[id].hitPoints > 0;
}

void loadRosterValues()
{
    if (!available(Roster) || s_loaded)
        return;
    const Api* api = active();
    RosterValues next[Creatures];
    int id;
    for (id = 0; id < Creatures; ++id) {
        s_managed[id] = 0;
        if (!inRoster(id))
            continue;
        for (unsigned i = 0; i < api->triggerCount; ++i) {
            const Trigger& t = api->triggers[i];
            if (t.source == Roster && (t.creature < 0 || t.creature == id))
                s_managed[id] |= 1u << t.stat;
        }
        if (!s_managed[id])
            continue;
        s_start[id].read(id);
        for (int j = 0; j < UnitStats; ++j)
            if ((s_managed[id] & (1u << j)) && !rosterValue(id, j, next[id].value[j]))
                return;
    }
    for (id = 0; id < Creatures; ++id)
        if (s_managed[id])
            next[id].write(id, s_managed[id]);
    s_loaded = true;
}

bool modified(const armyGroup* party)
{
    if (!party || !s_loaded)
        return false;
    // Economic changes alone do not require a tactical battle.
    const unsigned combat = (1u << UnitGrowth) - 1;
    for (int i = 0; i < ArmySize; ++i) {
        const int id = party->armies[i];
        if (party->numTroops[i] > 0 && unsigned(id) < Creatures &&
            !s_start[id].same(id, s_managed[id] & combat))
            return true;
    }
    return false;
}

}
}
