#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "artifact.h"
#include "creaturetype.h"
#include "army.h"
#include "armygrp.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "hexcell.h"
#include "spelldefs.h"
#include "spells.h"
#include "era.h"
#include "era_actions.h"
#include "era_creatures.h"
#include "era_strikes.h"
#include "era_rounds.h"
#include "era_rule_combat.h"
#include "era_rule_sites.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "era_rule_world.h"
#include "module_memory.h"
#include "state.h"

namespace Era {
namespace Rules {

bool companions()
{
    const Api* api = active();
    if (api)
        for (unsigned i = 0; i < api->triggerCount; ++i)
            if (api->triggers[i].owner == Companion || api->triggers[i].companion)
                return true;
    return false;
}

static Source actionKind(int action)
{
    switch (action) {
    case COMBAT_ACTION_CAST_SPELL:
    case COMBAT_ACTION_ARMY_CAST_SPELL: return CastOrder;
    case COMBAT_ACTION_ARMY_MOVE: return MoveOrder;
    case COMBAT_ACTION_ARMY_SHOOT_ATTACK: return ShootOrder;
    case COMBAT_ACTION_ARMY_MELEE_ATTACK: return MeleeOrder;
    default: return Sources;
    }
}

Order::Order(combatManager& b) : m_attempt(NULL)
{
    Attempt* battle = attempt();
    if (!battle || battle->generated || b.InPlacementPhase || &b != gpCombatManager)
        return;
    const Source kind = actionKind(b.giNextAction);
    if (kind == Sources || !available(kind) || unsigned(b.currControl) > 1)
        return;
    m_source = kind;
    m_side = b.currControl;
    m_actor = b.giNextAction == COMBAT_ACTION_CAST_SPELL ? NULL : b.get_current_army();
    if (m_actor) {
        m_spawn = stackGeneration(*m_actor);
        if (!m_spawn || m_actor->numTroops <= 0 || m_actor->get_controlling_side() != m_side)
            return;
        m_start = m_actor->gridIndex;
    } else if (!b.Heroes[m_side]) {
        return;
    }
    const int hex = b.giNextActionGridIndex;
    const army* target = b.ValidHex(hex) ? b.cell[hex].get_army() : NULL;
    m_target = slot(target);
    m_mark = m_target < 0 ? 0 : stackGeneration(*target);
    // Compare permanent survivors once after the entire order. Counters
    // are on our side of this comparison. Images, summons, replacement
    // occupants and troops that returned to life award no extra credit.
    memset(m_heads, 0, sizeof(m_heads));
    for (int i = 0; i < b.numArmies[1-m_side]; ++i) {
        const army& a = b.Armies[1-m_side][i];
        if (a.numTroops > 0 && permanent(a) && a.get_controlling_side() != m_side) {
            m_heads[i] = a.numTroops;
            m_enemies[i] = stackGeneration(a);
        }
    }
    m_attempt = battle;
}

static void record(ExperienceAccount& account, const hero& h, const Effect& e)
{
    if (unsigned(h.id) >= kNumHeroes || unsigned(h.playerOwner) >= kNumPlayers ||
        (account.heroKey && (account.heroKey != int(h.id) + 1 || account.player != h.playerOwner)))
        return;
    account.heroKey = int(h.id) + 1;
    account.player = h.playerOwner;
    const int cap = e.id == Credit ? 4 : INT_MAX;
    int& amount = account.increments[e.id];
    amount += min(e.amount, cap - amount);
}

void Order::finish()
{
    if (!m_attempt || m_attempt != attempt() || !gpCombatManager)
        return;
    Attempt* battle = m_attempt;
    m_attempt = NULL;
    combatManager& b = *gpCombatManager;
    if (m_actor && stackGeneration(*m_actor) != m_spawn)
        return;
    Facts view = {0};
    if (m_actor && b.ValidHex(m_start) && b.ValidHex(m_actor->gridIndex))
        view.distance = b.get_distance(m_start, m_actor->gridIndex);
    for (int i = 0; i < b.numArmies[1-m_side]; ++i) {
        const army& a = b.Armies[1-m_side][i];
        if (m_heads[i] && m_enemies[i] && m_enemies[i] == stackGeneration(a)) {
            const int lost = max(0, m_heads[i] - max(0, a.numTroops));
            view.kills += min(lost, INT_MAX - view.kills);
        }
    }
    army* target = m_mark ? &b.Armies[m_target / Slots][m_target % Slots] : NULL;
    if (target && stackGeneration(*target) != m_mark)
        target = NULL;
    const hero* h = b.Heroes[m_side];
    const unsigned subject = m_actor ? slot(m_actor) : BothSides + m_side;
    const Api* api = active();
    std::vector<Call> calls;
    for (unsigned n = 0; n < api->triggerCount; ++n)
        if (api->triggers[n].source == m_source)
            attach(calls, n, h, m_actor, target, subject, view);
    Decision decision;
    if (!decision.prepare(calls))
        return;
    const Branch* applied = decision.accept(calls);
    if (!applied)
        return;
    unsigned conditions[2] = {0}, orders = 0;
    for (unsigned j = 0; j < applied->count; ++j) {
        const Effect& e = applied->effects[j];
        if (e.op == Advance && h)
            record(battle->earned[m_side], *h, e);
        if (e.op == Apply)
            conditions[e.to] |= 1u << e.id;
        if (e.op == Act)
            orders |= 1u << e.id;
    }
    if (target && conditions[Opponent])
        applyConditions(*target, conditions[Opponent]);
    if (m_actor && m_actor->numTroops > 0) {
        applyConditions(*m_actor, conditions[Bearer]);
        for (int id = 0; id < Abilities; ++id)
            if (orders == (1u << id))
                grantOrder(*m_actor, Ability(id), false);
    }
}

void settleProgress(const Attempt& battle)
{
    for (int side = 0; side < 2; ++side) {
        const ExperienceAccount& account = battle.earned[side];
        if (!account.heroKey)
            continue;
        hero* h = gpGame->GetHero(THeroID(account.heroKey - 1));
        if (!h || h->playerOwner != account.player)
            continue;
        int rows = 0;
        if (account.increments[Credit] && !read(RuleCredits, h->id))
            ++rows;
        if (account.increments[Practice] && !read(RulePractice, h->id))
            ++rows;
        if (fitsState(rows))
            award(*h, account.increments);
    }
}

}
}
