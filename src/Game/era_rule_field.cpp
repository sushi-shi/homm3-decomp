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
#include "era_battle_hooks.h"
#include "era_commanders.h"
#include "era_creatures.h"
#include "era_machines.h"
#include "era_strikes.h"
#include "era_rounds.h"
#include "era_rule_combat.h"
#include "era_rule_sites.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "era_hits.h"

namespace Era {
namespace Rules {

static bool occupied(const combatManager& board, int hex)
{
    const int column = hex % COMBAT_GRID_ROW_STRIDE;
    return !board.ValidHex(hex) || column < COMBAT_GRID_FIRST_PLAYABLE_COLUMN ||
        column > COMBAT_GRID_LAST_PLAYABLE_COLUMN || board.cell[hex].HasArmy() ||
        board.HexIsBlocked(hex) || board.cell[hex].obstacleIndex >= 0;
}

static int home(int side)
{
    return COMBAT_GRID_ROW_COUNT / 2 * COMBAT_GRID_ROW_STRIDE +
        (side ? COMBAT_GRID_LAST_PLAYABLE_COLUMN - 1 : COMBAT_GRID_FIRST_PLAYABLE_COLUMN + 1);
}

// Look outward from the source, then break ties from the home edge.
// The initial facing puts the front half of a wide creature toward the
// enemy. Both cells must be free before AddArmy can occupy either.
static int landing(const combatManager& board, int side, int anchor, bool wide)
{
    int selected = -1;
    int best = INT_MAX;
    for (int i = 0; i < COMBAT_GRID_CELLS; ++i) {
        const int hex = side ? COMBAT_GRID_CELLS - 1 - i : i;
        if (occupied(board, hex) || (wide && occupied(board, hex + (side ? -1 : 1))))
            continue;
        const int distance = board.get_distance(anchor, hex);
        if (distance < best) {
            selected = hex;
            best = distance;
        }
    }
    return selected;
}

static bool standing(const army& a)
{
    return a.armyType != eCreatureNone && a.numTroops > 0 && !a.Is(creatureDead) &&
        combatManager::ValidHex(a.gridIndex) && stackGeneration(a);
}

// Restrict both the projection and the real shot to one machine in the
// original stack. The unit count stays intact for casualties and reactions.
int openingRank(const army& source)
{
    const Attempt* battle = attempt();
    if (!battle || !battle->openingGun || battle->openingGun != stackGeneration(source))
        return 0;
    return battle->openingMultiplier;
}

static bool legalOpponent(combatManager& b, int side, const army* source, int action, int status, army& d)
{
    if (!standing(d) || d.get_controlling_side() == side || d.Is(creatureSiegeWeapon) ||
        (status >= 0 && !susceptible(d, Condition(status))))
        return false;
    if (action == Pursue && source->get_attack_direction(&d) == COMBAT_DIRECTION_NONE)
        return false;
    return action != Bolt || b.ValidSpellTargetArmy(eSpellMagicBolt, side, &d, true, combatManager::eCasterCreature);
}

// Default for effects that leave targeting to the engine.
static army* opponent(combatManager& b, int side, const army* source, int action, int status)
{
    __int64 best = -1;
    int distance = INT_MAX;
    army* target = NULL;
    const int anchor = source ? source->gridIndex : home(side);
    for (int i = 0; i < b.numArmies[1-side]; ++i) {
        army& d = b.Armies[1-side][i];
        if (!legalOpponent(b, side, source, action, status, d))
            continue;
        const __int64 value = __int64(max(1, d.sMonInfo.baseFightValue)) * d.numTroops;
        int range = b.get_distance(anchor, d.gridIndex);
        if (value > best || (value == best && range < distance)) {
            target = &d;
            best = value;
            distance = range;
        }
    }
    return target;
}

// Forecast only the legal opponents. A continuation can choose one of
// these slots or give up the action. It cannot grant an additional order.
static void forecast(combatManager& b, army& a, Ability id, GrantedOrder& e)
{
    const int side = a.group;
    const int base = id == Bolt ? 0 : a.ComputeBaseDamage(true);
    for (int i = 0; i < b.numArmies[1-side] && i < Slots; ++i) {
        army& d = b.Armies[1-side][i];
        if (!legalOpponent(b, side, &a, id, -1, d) || d.sMonInfo.hitPoints <= 0 ||
            b.cell[d.gridIndex].get_army() != &d)
            continue;
        OrderTarget& choice = e.targets[i];
        snapshotStack(choice.stack, &d);
        choice.value = d.sMonInfo.baseFightValue;
        choice.distance = b.get_distance(a.gridIndex, d.gridIndex);
        const int forecastDamage = id == Bolt ?
            b.ComputeSpellDamage(eSpellMagicBolt, max(1, min(100, a.numTroops)), eMasteryBasic,
                leader(b, &a), leader(b, &d), &d, combatManager::EstimateDamage) :
            a.adjust_damage(&d, base, id == Shot, true, a.joustBonus, NULL);
        choice.damage = max(0, forecastDamage);
    }
}

static army* selectTarget(combatManager& b, Attempt& battle, army& a, Ability id, bool opening,
                          GrantedOrderResult& selected)
{
    Listener who;
    if (!firstListener(onGrantedOrder, who))
        return opponent(b, a.group, &a, id, -1);
    GrantedOrder e = {0};
    snapshotBattle(e.battle, b);
    if (!snapshotStack(e.actor, &a))
        return NULL;
    e.opening = opening;
    e.equipment = deployedMachine(a);
    e.ability = id;
    const hero* h = leader(b, &a);
    if (h)
        for (int i = 0; i < Skills; ++i)
            e.skills[i] = max(0, min(3, h->SSLevel[i]));
    do {
        GrantedOrderResult proposal = {0};
        if (!emitOne(who, e, proposal))
            continue;
        // Only a deployed machine may scale a single piece's opening shot.
        if (proposal.target || proposal.notice[0] || proposal.decision == GrantChoose ||
            (proposal.multiplier && (proposal.decision != GrantAim || !opening || id != Shot ||
                !e.equipment || unsigned(proposal.multiplier) > 3))) {
            rejectRequest(who, "invalid granted order preparation");
            continue;
        }
        if (proposal.decision == GrantPass)
            continue;
        if (proposal.decision != GrantAim)
            return NULL;
        if (proposal.multiplier) {
            battle.openingGun = e.actor.generation;
            battle.openingMultiplier = proposal.multiplier;
        }
        e.stage = 1;
        forecast(b, a, id, e);
        if (!activeListener(who) || !emitOne(who, e, selected))
            return NULL;
        if (selected.decision == GrantCancel && !selected.target && !selected.multiplier && !selected.notice[0])
            return NULL;
        if (selected.decision != GrantChoose || selected.multiplier || unsigned(selected.target) >= Slots ||
            !e.targets[selected.target].stack.generation) {
            rejectRequest(who, "invalid granted order target");
            return NULL;
        }
        const Era::BattleStack& saved = e.targets[selected.target].stack;
        army* d = resolveStack(saved);
        if (attempt() != &battle || gpCombatManager != &b || b.bBattleOver || resolveStack(e.actor) != &a ||
            !standing(a) || a.numTroops != e.actor.count || a.gridIndex != e.actor.hex ||
            a.get_controlling_side() != a.group || (proposal.multiplier && !deployedMachine(a)) ||
            !d || d->numTroops != saved.count || d->gridIndex != saved.hex ||
            b.cell[saved.hex].get_army() != d || !legalOpponent(b, a.group, &a, id, -1, *d))
            return NULL;
        return d;
    } while (nextListener(who));
    return opponent(b, a.group, &a, id, -1);
}

// Run one native attack. Its hits can trigger other reactions, but
// it is never a new order and cannot grant yet another action.
void grantOrder(army& a, Ability id, bool opening)
{
    Attempt* battle = attempt();
    if (!battle || battle->generated || !standing(a) || a.cannot_attack() ||
        a.get_controlling_side() != a.group || a.spellInfluence[eSpellBerserk] ||
        (a.armyType == eCreatureBallista && !a.get_controller()))
        return;
    combatManager& b = *gpCombatManager;
    if ((id == Shot && !a.can_shoot(NULL)) || (id == Bolt && (silenced(a) ||
        !b.can_cast_spells(ECombatSide(a.group), false))) || (id == Pursue && a.Is(creatureSiegeWeapon)))
        return;
    GrantedOrderResult selected = {0};
    army* d = selectTarget(b, *battle, a, id, opening, selected);
    if (!d) {
        battle->openingGun = battle->openingMultiplier = 0;
        return;
    }

    const ECombatSide group = b.currArmyGroup, controller = b.currControl;
    const int index = b.currArmyIndex, action = b.giNextAction, extra = b.giNextActionExtra;
    const int first = b.giNextActionGridIndex, second = b.giNextActionGridIndex2;
    ++battle->generated;
    b.currControl = b.currArmyGroup = ECombatSide(a.group);
    b.currArmyIndex = a.index;
    b.giNextActionGridIndex = d->gridIndex;
    b.giNextActionGridIndex2 = -1;
    b.giNextActionExtra = 0;
    if (id == Shot) {
        b.giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
        notice(a, selected.notice[0] ? selected.notice : opening ? "Opening shot" : "Extra shot");
        if (opening) {
            const int source = stackGeneration(a);
            const int target = stackGeneration(*d);
            a.openingShot(d);
            // This order has no actionEnds callback. Finish the volley
            // once, provided that neither slot has been reused.
            if (source && battle == attempt() && source == stackGeneration(a) &&
                target == stackGeneration(*d) && standing(*d))
                ordered(b, source, COMBAT_ACTION_ARMY_SHOOT_ATTACK, d->gridIndex, target);
        } else
            a.shootAt(d);
    } else if (id == Bolt) {
        b.giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
        b.giNextActionExtra = eSpellMagicBolt;
        if (selected.notice[0])
            notice(a, selected.notice);
        b.CastSpell(eSpellMagicBolt, d->gridIndex, combatManager::eCasterCreature, -1,
                    eMasteryBasic, max(1, min(100, a.numTroops)));
    } else if (id == Pursue) {
        b.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
        notice(a, selected.notice[0] ? selected.notice : "Follow-up strike");
        a.followUp(d);
    }
    b.currArmyGroup = group;
    b.currControl = controller;
    b.currArmyIndex = index;
    b.giNextAction = action;
    b.giNextActionExtra = extra;
    b.giNextActionGridIndex = first;
    b.giNextActionGridIndex2 = second;
    battle->openingGun = battle->openingMultiplier = 0;
    --battle->generated;
}

struct Arrival {
    int side, anchor, type, count;
};

struct Formation {
    int spawn[BothSides];
    unsigned conditions[BothSides];
    unsigned orders[BothSides];
    std::vector<Arrival> arrivals;
    Formation()
    {
        memset(spawn, 0, sizeof(spawn));
        memset(conditions, 0, sizeof(conditions));
        memset(orders, 0, sizeof(orders));
    }
};

static void collect(combatManager& b, Formation& plan, Source source, int side, army* bearer)
{
    const Api* api = active();
    std::vector<Call> calls;
    Facts view = {0};
    view.round = source == Deployment ? 0 : attempt()->round;
    const int key = slot(bearer);
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source != source)
            continue;
        const bool stack = t.creature >= 0 || t.companion || t.permanent;
        if (stack != (bearer != NULL) || (t.encounter >= 0 && t.defender != side))
            continue;
        attach(calls, i, b.Heroes[side], bearer, NULL, bearer ? key : BothSides + side, view);
    }
    Decision decision;
    if (!decision.prepare(calls))
        return;
    const Branch* branch = decision.accept(calls);
    if (!branch)
        return;
    for (unsigned j = 0; j < branch->count; ++j) {
        const Effect& e = branch->effects[j];
        if (e.op == Summon) {
            Arrival entry = {side, bearer ? bearer->gridIndex : home(side), e.id, e.amount};
            plan.arrivals.push_back(entry);
        } else if (e.op == Apply) {
            army* recipient = e.to == Bearer ? bearer : opponent(b, side, bearer, -1, e.id);
            if (recipient)
                plan.conditions[slot(recipient)] |= 1u << e.id;
        } else if (e.op == Act && bearer) {
            plan.orders[key] |= 1u << e.id;
        }
    }
}

static void reinforce(combatManager& b, const Arrival& incoming)
{
    if (!ordinaryUnit(incoming.type) || incoming.count <= 0 || incoming.count > 10000)
        return;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[incoming.type];
    if (t.hitPoints < 1 || t.hitPoints > INT_MAX / incoming.count || !t.m_name)
        return;
    const int hex = landing(b, incoming.side, incoming.anchor, (t.attributes & creatureDoubleWide) != 0);
    if (hex >= 0)
        b.AddArmy(ECombatSide(incoming.side), TCreatureType(incoming.type),
                  incoming.count, hex, creatureSummoned, 1);
}

static army* resolve(combatManager& b, const Formation& plan, int key)
{
    if (!plan.spawn[key])
        return NULL;
    army& a = b.Armies[key / Slots][key % Slots];
    return standing(a) && stackGeneration(a) == plan.spawn[key] ? &a : NULL;
}

// Bind companion rules to this attempt's actual Commander. A dead or
// unhired Commander has no stack. Reusing the slot expires the binding.
static void identifyCommander(combatManager& b, Attempt& battle, int side)
{
    if (!b.Heroes[side])
        return;
    for (int i = 0; i < b.numArmies[side]; ++i) {
        const army& a = b.Armies[side][i];
        if (standing(a) && commanderHasRecord(a)) {
            battle.companion[side] = stackGeneration(a);
            return;
        }
    }
}

void field(combatManager& b, bool deploy)
{
    Attempt* battle = attempt();
    if (!battle || &b != gpCombatManager || b.InPlacementPhase)
        return;
    if (deploy ? battle->deployed != 0 : battle->opened >= battle->round)
        return;
    if (deploy)
        battle->deployed = 1;
    else
        battle->opened = battle->round;
    if (deploy && companions()) {
        identifyCommander(b, *battle, COMBAT_ATTACKER);
        identifyCommander(b, *battle, COMBAT_DEFENDER);
    }
    const Source source = deploy ? Deployment : NewRound;
    if (!available(source))
        return;
    // Visit the original formation before placing anything. A new recruit
    // can never summon another recruit during the same round opening.
    Formation plan;
    int side, i;
    for (side = 0; side < 2; ++side) {
        collect(b, plan, source, side, NULL);
        for (i = 0; i < b.numArmies[side]; ++i) {
            army& a = b.Armies[side][i];
            if (standing(a)) {
                plan.spawn[slot(&a)] = stackGeneration(a);
                collect(b, plan, source, side, &a);
            }
        }
    }
    for (i = 0; i < BothSides; ++i)
        if (plan.conditions[i]) {
            army* a = resolve(b, plan, i);
            if (a)
                applyConditions(*a, plan.conditions[i]);
        }
    for (unsigned j = 0; j < plan.arrivals.size(); ++j)
        reinforce(b, plan.arrivals[j]);
    for (i = 0; i < BothSides; ++i)
        if (plan.orders[i]) {
            army* a = resolve(b, plan, i);
            for (int id = 0; a && id < Abilities; ++id)
                if (plan.orders[i] == (1u << id))
                    grantOrder(*a, Ability(id), deploy);
        }
}

}
}
