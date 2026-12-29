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

static bool rosterValue(int unit, int stat, const Decision* proposed, int& result)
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
    if (proposed)
        return proposed->project(0, calls, low, high, result);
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
            if ((s_managed[id] & (1u << j)) && !rosterValue(id, j, NULL, next[id].value[j]))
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

static int contribution(const Trigger& t, int id, int have)
{
    if (have < 1 || !ordinaryUnit(id))
        return 0;
    if (t.troopRate < 0)
        return have;
    const int growth = akCreatureTypeTraits[id].growthRate;
    const __int64 scaled = __int64(growth) * t.troopRate / 10000;
    const __int64 needed = scaled < t.minimumTroops ? t.minimumTroops : scaled;
    return needed <= have ? int(needed) : 0;
}

bool selectTroops(const Trigger& t, int unit, Call& c)
{
    if (!t.troopRate || unsigned(unit) >= Creatures || !c.view.hero)
        return false;
    int amount = contribution(t, unit, c.view.party.troops[unit]);
    if (amount <= 0)
        return false;
    c.view.day.choice = unit;
    c.view.day.quantity = amount;
    if (t.owner == Species)
        c.owner = unit;
    return true;
}

bool WorldOrder::select(const Call& call)
{
    const Trigger& t = active()->triggers[call.trigger];
    if (!t.troopRate)
        return true;
    const hero* h = m_hero < 0 ? NULL : gpGame->GetHero(THeroID(m_hero));
    if (!h || !snapshotArmy(m_slots, *h))
        return false;
    m_unit = call.view.day.choice;
    m_quantity = call.view.day.quantity;
    if (t.owner != Species)
        return true;
    if (!s_loaded || m_decision.count() != 1 || !s_managed[m_unit])
        return false;
    m_before.read(m_unit);
    m_after = m_before;
    for (int i = 0; i < UnitStats; ++i) {
        if (!(s_managed[m_unit] & (1u << i)))
            continue;
        // Preserve independent changes since the scenario opened, such
        // as a dated health bonus. Buy only the delta of this lesson.
        int before, after;
        if (!rosterValue(m_unit, i, NULL, before) || !rosterValue(m_unit, i, &m_decision, after))
            return false;
        const __int64 value = __int64(m_before.value[i]) + after - before;
        const int low = i == UnitHealth || i == UnitSpeed || i == UnitGrowth ? 1 : 0;
        const int high = i == UnitHealth || i >= UnitCost ? 1000000 : i == UnitSpeed ? 99 : 255;
        if (value < low || value > high)
            return false;
        m_after.value[i] = int(value);
        if (m_after.value[i] != m_before.value[i])
            m_changed |= 1u << i;
    }
    return m_changed != 0;
}

// A conservative estimate of the benefit to the buyer's remaining troops.
// A larger weekly supply or a lower future price does not help this army now.
int WorldOrder::improvementPercent() const
{
    if (!m_changed)
        return 0;
    const int* old = m_before.value;
    const int* now = m_after.value;
    const int gain = (now[UnitAttack] - old[UnitAttack]) * 5 +
        (now[UnitDefense] - old[UnitDefense]) * 3 +
        (now[UnitSpeed] - old[UnitSpeed]) * 5 +
        (now[UnitHealth] - old[UnitHealth]) * 100 / max(1, old[UnitHealth]) +
        min(10, now[UnitShots] - old[UnitShots]);
    return min(300, max(-100, gain));
}

std::string WorldOrder::terms() const
{
    std::string text;
    if (m_unit >= 0) {
        char number[96];
        sprintf(number, " %d ", m_quantity);
        text += number;
        text += GetArmyName(TCreatureType(m_unit), m_quantity);
        static const char* const names[] = {"Attack", "Defense", "Health", "Speed", "Shots", "Growth"};
        for (int i = 0; i < UnitStats; ++i) {
            if (!(m_changed & (1u << i)))
                continue;
            text += "\n";
            if (i < UnitCost)
                text += names[i];
            else {
                text += gResourceNames[i - UnitCost];
                text += " cost";
            }
            sprintf(number, " for every owner   %d to %d", m_before.value[i], m_after.value[i]);
            text += number;
        }
    }
    if (m_decision.count() == 1 && m_decision.branch(0).receipt)
        text += m_decision.branch(0).receipt;
    return text;
}

}
}
