#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "creaturetype.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "soundmgr.h"
#include "spelleffect_type.h"
#include "era.h"
#include "bridge.h"
#include "era_store.h"
#include "era_actions.h"
#include "era_battle.h"
#include "misc.h"
#include "era_rounds.h"
#include "era_engineering.h"
#include "era_field_training.h"
#include "era_hits.h"
#include "era_career.h"
#include "era_creatures.h"
#include "era_officers.h"
#include "state.h"
#include "battle_turns.h"
#include <string.h>
#include <memory>
#include "era_machines.h"
#include "era_commanders.h"
#include "era_officers.h"
#include "era_strikes.h"
#include "module_memory.h"
#include "era_actor.h"
#include "era_battle_memory.h"
#include <limits.h>

namespace Era {

bool machineMorale()
{
    return BattleStorage::turns().action.morale;
}

namespace {
struct OrderCall { BattleAction event; BattleActionResult reply; };
// Preserve a stack through a form change, but never through replacement
// of the occupant, even by another creature of the same kind.
army* currentMember(combatManager& b, const BattleStack& saved)
{
    if (!saved.generation || unsigned(saved.side) >= 2 ||
        unsigned(saved.slot) > combatManager::MAX_COMBAT_ARMIES)
        return NULL;
    army& a = b.Armies[saved.side][saved.slot];
    return stackGeneration(a) == saved.generation && a.numTroops > 0 ? &a : NULL;
}

void snapshotEffects(combatManager& b, const Listener& who, BattleMemory& cells, BattleAction& e)
{
    e.human = b.IsHuman[0] || b.IsHuman[1];
    const int side = e.actor.side;
    if (e.stage == ActivateStack && side >= 0) {
        for (int i = 0; i < b.numArmies[side] && i <= combatManager::MAX_COMBAT_ARMIES; ++i) {
            const army& a = b.Armies[side][i];
            OrderAlly& ally = e.allies[i];
            ally.generation = stackGeneration(a);
            ally.count = max(0, int(a.numTroops));
            ally.initial = max(0, int(a.origNumTroops));
            ally.wound = a.residualDamage;
            ally.temporary = a.Is(creatureClone | creatureSummoned);
        }
    }
    OrderArmy& facts = e.army;
    int owner;
    if (e.stage == SelectedStack) {
        BattleStack source, target;
        if (!cells.recall(source, target) || !snapshotStack(e.previous, currentMember(b, source)) ||
            !snapshotStack(e.target, currentMember(b, target)) || !unitAvailable(e.target.unit))
            return;
        owner = e.target.side;
    } else if (e.stage == OrderModifiers || e.stage == ActedStack) {
        const int flags = BattleStorage::marked(who, e.actor);
        for (int i = 0; i < 2; ++i)
            e.spent[i] = (flags & (BattleStorage::OrderMark << i)) != 0;
        if (e.stage == ActedStack || side < 0 || !b.Heroes[side])
            return;
        owner = e.battle.controller;
    } else
        return;
    const hero* h = unsigned(owner) < 2 ? b.Heroes[owner] : NULL;
    if (!h || unsigned(h->id) >= kNumHeroes || unsigned(h->hero_class) >= kNumHeroClasses ||
        unsigned(h->playerOwner) >= kNumPlayers)
        return;
    facts.present = true;
    engineering(h, facts.plan);
    adventurer(h, facts.leader);
    strncpy(facts.name, h->name, sizeof(facts.name) - 1);
    if (e.stage == SelectedStack) {
        const army* a = resolveStack(e.target);
        if (!a) {
            facts.present = false;
            return;
        }
        facts.commanded = tentOfficer(owner, facts.officer);
        facts.capacity = tentBudget(h);
        facts.tier = a->sMonInfo.level;
        facts.marked = a->spell_level[4] != 0;
        strncpy(facts.tent, akCreatureTypeTraits[eCreatureFirstAidTent].m_name, sizeof(facts.tent) - 1);
    }
}

// A treatment first restores original health. Only an increase in the
// ceiling can add full creatures beyond the actual healing.
bool validRecovery(combatManager& b, const BattleAction& e, const OrderRecovery& r)
{
    if (!r.healed)
        return true;
    const BattleStack& t = e.target;
    const army* a = resolveStack(t);
    if (e.stage != SelectedStack || !e.army.present || !a || !resolveStack(e.previous) ||
        a->numTroops != t.count || a->origNumTroops != t.initial || a->residualDamage != t.wound ||
        a->sMonInfo.hitPoints != t.health || t.health < 1 || t.count > t.initial || t.wound < 0 ||
        r.wound >= t.health || r.count > r.initial || r.initial < t.initial)
        return false;
    const hero* h = b.Heroes[t.side];
    if (!h || h->id != e.army.leader.hero || tentBudget(h) != e.army.capacity || r.capacity > e.army.capacity)
        return false;
    const __int64 missing = __int64(t.initial - t.count) * t.health + t.wound;
    const __int64 remaining = __int64(r.initial - r.count) * t.health + r.wound;
    return remaining == (missing > r.healed ? missing - r.healed : 0);
}

bool validEffects(combatManager& b, const BattleAction& e, const BattleActionResult& result)
{
    const OrderChange& r = result.change;
    int i;
    for (i = 0; i < 21; ++i) {
        if (!r.wound[i])
            continue;
        if (e.stage != ActivateStack || !resolveStack(e.actor) || !e.allies[i].generation)
            return false;
        const army& a = b.Armies[e.actor.side][i];
        if (stackGeneration(a) != e.allies[i].generation || a.residualDamage || a.numTroops <= 0)
            return false;
    }
    if (r.again[0] || r.again[1]) {
        if (e.stage != ActedStack || e.battle.placement || !resolveStack(e.actor) || !e.actor.count ||
            (r.again[0] && e.spent[0]) || (r.again[1] && e.spent[1]))
            return false;
    }
    for (i = 0; i < 76 && !r.dispel[i]; ++i) {}
    const bool target = r.follow || r.attack || r.defense || r.speed || r.health || i < 76;
    if ((r.morale || target) && (e.stage != OrderModifiers || !resolveStack(e.actor)))
        return false;
    if (target) {
        const army* a = resolveStack(e.target);
        if (!a || a->numTroops <= 0 || a->sMonInfo.attackSkill > INT_MAX - r.attack ||
            a->sMonInfo.defenseSkill > INT_MAX - r.defense || a->sMonInfo.speed > INT_MAX - r.speed ||
            a->sMonInfo.hitPoints > INT_MAX - r.health)
            return false;
    }
    return validRecovery(b, e, result.recovery);
}

void applyEffects(combatManager& b, const Listener& who, const BattleAction& e, const BattleActionResult& result)
{
    const OrderChange& r = result.change;
    if (e.stage == ActivateStack) {
        for (int i = 0; i < 21; ++i)
            if (r.wound[i])
                b.Armies[e.actor.side][i].residualDamage = 1;
    } else if (e.stage == OrderModifiers) {
        if (r.morale)
            BattleStorage::turns().action.morale = true;
        army* a = resolveStack(e.target);
        if (!a)
            return;
        for (int i = 0; i < 76; ++i)
            if (r.dispel[i] && a->spellInfluence[i] > 0)
                a->CancelIndividualSpell(i);
        a->sMonInfo.attackSkill += r.attack;
        a->sMonInfo.defenseSkill += r.defense;
        a->sMonInfo.speed += r.speed;
        if (r.health) {
            a->sMonInfo.hitPoints += r.health;
            a->origHitPoints = a->sMonInfo.hitPoints;
        }
    } else if (r.again[0] || r.again[1]) {
        const int flags = int(r.again[0]) | (int(r.again[1]) << 1);
        BattleStorage::mark(who, e.actor, BattleStorage::OrderMark * flags);
        resolveStack(e.actor)->sMonInfo.attributes &= ~creatureDone;
        if (r.note[0] && !b.IsQuickCombat() && b.mainWindow)
            b.mainWindow->combat_message(r.note, true, false);
    } else if (result.recovery.healed) {
        const OrderRecovery& gain = result.recovery;
        const int side = e.target.side;
        army& a = *resolveStack(e.target);
        hero* h = b.Heroes[side];
        a.numTroops = gain.count;
        a.origNumTroops = gain.initial;
        a.residualDamage = gain.wound;
        spendTent(h, gain.capacity);
        if (gain.improve >= 0) {
            const int index = (h->id * kNumCreatureAndSiegeWeaponTypes + a.armyType) * 5 + gain.improve;
            store(TreatedUnit, index, min(1000, max(0, read(TreatedUnit, index)) + 1));
        }
        const int old = read(TentHealed, 2 + side) == h->id + 1 ? max(0, read(TentHealed, side)) : 0;
        store(TentHealed, side, min(old, INT_MAX - gain.healed) + gain.healed);
        store(TentHealed, 2 + side, h->id + 1);
        Store::set("careers.tentHealed", Store::ScopeHero, h->id, read(TentHealed, side));
        hitNote(gain.learned);
        hitNote(gain.note);
        hitNote(gain.extra);
        hitNote(gain.empty);
        b.DrawFrame();
    }
}

static bool canRaise(const combatManager& b, const army& actor)
{
    if (actor.numTroops != 0 || actor.origNumTroops < 1 || actor.sMonInfo.hitPoints < 1 ||
        actor.Is(creatureClone | creatureSacrificed | creatureDragon))
        return false;
    const int first = actor.gridIndex, second = actor.get_second_grid_index();
    return b.ValidHex(first) && b.ValidHex(second) && !b.cell[first].HasArmy() && !b.cell[second].HasArmy();
}

static void readiness(combatManager& b, const army& actor, BattleAction& e)
{
    if (e.stage != RegroupSide && e.stage != ActivateStack)
        return;
    BattleReadiness& options = e.options;
    if (unsigned(actor.group) < 2 && b.Heroes[actor.group] && officerStack(actor.group) == &actor) {
        options.commander = officerState(actor.group, options.officer);
        options.heals = officerHeals(&actor);
    }
    options.revivable = canRaise(b, actor);
    if (e.stage == ActivateStack)
        snapshotFormation(options.formation, actor);
}

static bool wantsSupport(const BattleSupport& r)
{
    return r.heal || r.revive || r.reload || wantsArrival(r.arrival) ||
           r.cue.message[0] || r.cue.sound[0] || r.cue.effect || r.cue.delay;
}

static bool validSupport(combatManager& b, const BattleAction& e, const BattleSupport& r)
{
    if (!wantsSupport(r))
        return true;
    const army* stack = resolveStack(e.actor);
    if (!stack || e.battle.placement || stack->numTroops != e.actor.count ||
        stack->sMonInfo.hitPoints != e.actor.health || stack->residualDamage != e.actor.wound ||
        stack->gridIndex != e.actor.hex || !validCue(r.cue))
        return false;
    const bool deploy = wantsArrival(r.arrival);
    if (e.stage == RegroupSide) {
        if (r.heal || deploy)
            return false;
        if (r.revive)
            return !r.reload && canRaise(b, *stack) && r.revive <= e.actor.health &&
                   r.revive <= INT_MAX - e.actor.health + 1;
        return r.reload && e.actor.count > 0;
    }
    return e.stage == ActivateStack && !r.revive && !r.reload && e.actor.count > 0 &&
           r.heal <= e.actor.wound && (r.heal || deploy) && (!deploy || validArrival(*stack, r.arrival));
}

// Resurrection plays the native animation first. Wounds close before
// the status message. Equipment follows the commander's own recovery.
static bool support(combatManager& b, army& a, const BattleAction& e, const BattleSupport& r)
{
    if (r.revive)
        b.Resurrect(&a, r.revive, false);
    if (r.reload)
        a.sMonInfo.numShots = r.reload;
    if (r.heal)
        a.residualDamage -= r.heal;
    if (!e.battle.quick && b.mainWindow) {
        const BattleCue& cue = r.cue;
        if (cue.effect)
            b.SpellEffect(cue.effect, &a, cue.delay, false);
        if (r.revive && cue.sound[0])
            launch_sample(cue.sound);
        if (cue.message[0])
            b.mainWindow->combat_message(cue.message, true, false);
        if (!r.revive && cue.sound[0])
            launch_sample(cue.sound);
    }
    if (gpCombatManager != &b || b.bBattleOver || resolveStack(e.actor) != &a)
        return false;
    return !wantsArrival(r.arrival) || callReinforcement(a, r.arrival);
}

bool valid(combatManager& b, const BattleAction& e, const BattleActionResult& r)
{
    return validSupport(b, e, r.support) && validEffects(b, e, r);
}
} // namespace

void regroup(combatManager& b)
{
    if (b.InPlacementPhase || !handles(onBattleAction))
        return;
    for (int side = 0; side < 2; ++side) {
        const army* stack = officerStack(side);
        if (stack && b.Heroes[side])
            battleAction(b, RegroupSide, stack);
    }
}

void battleAction(combatManager& b, ActionStage stage, const army* actor, int requested,
                  int order, int hex, const army* target, bool placement)
{
    Listener who;
    if (!firstListener(onBattleAction, who))
        return;
    std::auto_ptr<OrderCall> call(new OrderCall);
    const MemoryActor map = MemoryActor::forMap();
    BattleStack source, aim;
    snapshotStack(source, actor);
    snapshotStack(aim, target);
    do {
        if (gpCombatManager != &b || b.bBattleOver || !map.current())
            break;
        BattleAction& e = call->event;
        memset(&e, 0, sizeof(e));
        snapshotBattle(e.battle, b);
        e.stage = stage;
        e.battle.placement = e.battle.placement || placement;
        e.battle.order = e.order = unsigned(order) <= COMBAT_ACTION_STACK_ABILITY ? order : COMBAT_ACTION_NONE;
        e.requested = unsigned(requested) <= COMBAT_ACTION_STACK_ABILITY ? requested : COMBAT_ACTION_NONE;
        e.battle.hex = hex;
        e.spell = order == COMBAT_ACTION_CAST_SPELL || order == COMBAT_ACTION_ARMY_CAST_SPELL ?
                  b.giNextActionExtra : -1;
        e.attacker = b.Heroes[0] ? int(b.Heroes[0]->id) : -1;
        e.defender = b.Heroes[1] ? int(b.Heroes[1]->id) : -1;
        army* acting = resolveStack(source);
        snapshotStack(e.actor, acting);
        snapshotStack(e.target, resolveStack(aim));
        if (acting)
            readiness(b, *acting, e);
        if (!readMemory(who, map, e.memory))
            continue;
        BattleMemory cells(who, e.left, e.right);
        snapshotEffects(b, who, cells, e);
        BattleActionResult& r = call->reply;
        memset(&r, 0, sizeof(r));
        if (!emitOne(who, e, r))
            continue;
        if (!valid(b, e, r)) {
            rejectRequest(who, "invalid battle action or unavailable stack");
            continue;
        }
        PendingMemory pending;
        if (r.change.follow)
            cells.defer(e);
        if (!cells.prepare(r.left, r.right) || !prepareMemory(who, map, e.memory, r.memory, pending))
            continue;
        if (wantsSupport(r.support)) {
            if (!support(b, *acting, e, r.support) || !cells.current() || !map.current()) {
                rejectRequest(who, "battle changed during recovery");
                continue;
            }
        }
        cells.commit();
        commitMemory(pending);
        applyEffects(b, who, e, r);
    } while (nextListener(who));
}
}
