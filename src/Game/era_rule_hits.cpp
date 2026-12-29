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
#include "era_health_bars.h"

namespace Era {
namespace Rules {

void notice(const army& target, const char* change)
{
    if (!gpCombatManager || gpCombatManager->IsQuickCombat() || !gpCombatManager->mainWindow)
        return;
    std::string text = target.GetName();
    text += "   ";
    text += change;
    gpCombatManager->mainWindow->combat_message(text.c_str(), true, false);
}

// Refresh native spell conditions through the game's own duration,
// cancellation, immunity and dispel mechanisms. A passive has already
// earned its chance, so testing eligibility must not roll a second time.
static SpellID influence(Condition id)
{
    switch (id) {
    case Blessed: return eSpellBless;
    case Blind: return eSpellBlind;
    case Petrified: return eSpellStoneGaze;
    case Paralyzed: return eSpellParalyze;
    case Poison: return eSpellPoison;
    case Berserk: return eSpellBerserk;
    default: return SpellID(-1);
    }
}

static bool marked(const army& a, Condition id)
{
    Attempt* battle = attempt();
    int key = slot(&a);
    return battle && key >= 0 && (battle->flags[key] & (1u << id)) && stackGeneration(a);
}

bool silenced(const army& a)
{
    return marked(a, Silenced);
}

bool susceptible(const army& a, Condition id)
{
    if (!attempt() || !stackGeneration(a) || a.numTroops < 1 || a.Is(creatureDead | creatureSiegeWeapon))
        return false;
    switch (id) {
    case Stunned: return !a.Is(creatureDone) || a.retaliationCount > 0;
    case Braced: return !marked(a, Braced) && a.sMonInfo.defenseSkill <= INT_MAX - 2;
    case FearWard: return !marked(a, FearWard);
    case Afraid: return a.Is(creatureAlive) && !a.Is(creatureImmuneToMindSpells | creatureDone) && !marked(a, FearWard);
    case Silenced: return !silenced(a);
    case Conditions: return false;
    case Enraged: return a.sMonInfo.defenseSkill > 0 && a.sMonInfo.attackSkill <= INT_MAX - 3;
    case Blessed: case Petrified: case Paralyzed:
        break;
    case Poison:
        if (!a.Is(creatureAlive))
            return false;
        break;
    case Berserk: case Blind:
        if (a.Is(creatureImmuneToMindSpells))
            return false;
        break;
    }
    const SpellID spell = influence(id);
    const int side = a.get_controlling_side();
    return spell >= 0 && gpCombatManager->ValidSpellTargetArmy(spell,
        id == Blessed ? side : 1 - side, &a, true, combatManager::eCasterCreature);
}

void apply(army& a, Condition id)
{
    if (!susceptible(a, id))
        return;
    static const char* const description[] = {
        "Stunned", "Defense +2", "Blessed", "Blinded", "Petrified", "Paralyzed",
        "Frightened", "Protected from fear", "Poisoned", "Rage   Attack +3, Defense -1", "Silenced", "Berserk"
    };
    switch (id) {
    case Stunned: case Afraid:
        a.sMonInfo.attributes |= creatureDone;
        a.sMonInfo.attributes &= ~(creatureMorale | creatureWaiting);
        if (id == Stunned)
            a.retaliationCount = 0;
        break;
    case Braced:
        a.sMonInfo.defenseSkill += 2;
        attempt()->flags[slot(&a)] |= 1u << Braced;
        break;
    case Enraged:
        // Only a surviving fighting unit can trade defense for attack.
        // The loss of defense is the limit on further applications.
        a.sMonInfo.attackSkill += 3;
        --a.sMonInfo.defenseSkill;
        break;
    case FearWard: case Silenced:
        attempt()->flags[slot(&a)] |= 1u << id;
        break;
    default:
        a.SetSpellInfluence(influence(id), id == Poison ? 4 : 2, eMasteryBasic, NULL);
        break;
    }
    notice(a, description[id]);
}

// Coalesce equal conditions. A ward always takes effect before fear.
// Native spell cancellation is responsible for other incompatibilities.
void applyConditions(army& a, unsigned mask)
{
    if (mask & (1u << FearWard))
        apply(a, FearWard);
    for (int id = 0; id < Conditions; ++id)
        if (id != FearWard && (mask & (1u << id)))
            apply(a, Condition(id));
}

void contact(army& from, army& target, int lost, bool ranged, bool indirect)
{
    if (!attempt() || lost <= 0 || !gpCombatManager || !stackGeneration(from) || !stackGeneration(target) ||
        from.get_controlling_side() == target.get_controlling_side() || target.Is(creatureClone))
        return;
    const Api* api = active();
    const bool direct = !indirect && activeStrike(from, target);
    Facts view = {0};
    view.sourceHP = stackHealth(from.numTroops, from.sMonInfo.hitPoints, from.residualDamage);
    view.targetHP = stackHealth(target.numTroops, target.sMonInfo.hitPoints, target.residualDamage);
    view.lostHP = lost;
    std::vector<Call> calls;
    const unsigned pair = slot(&from) * BothSides + slot(&target);
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.moment != Hit)
            continue;
        if (t.status >= 0) {
            bool recipient = (t.source == Defending) == (t.recipient == Bearer);
            if (!susceptible(recipient ? target : from, Condition(t.status)))
                continue;
        }
        if (t.source == Defending) {
            if (view.targetHP)
                attach(calls, i, leader(*gpCombatManager, &target), &target, &from, pair, view);
            continue;
        }
        if (!view.sourceHP || (t.source == Melee && (ranged || !direct)) ||
            (t.permanent && !permanent(target)))
            continue;
        // A shared attempt belongs to this side and opponent. Neither
        // splitting the attacker nor taking a second swing resets it.
        const unsigned subject = t.owner == SideTargetRound ? unsigned(slot(&target)) : pair;
        attach(calls, i, leader(*gpCombatManager, &from), &from, &target, subject, view);
    }
    if (calls.empty())
        return;
    Decision decision;
    if (!decision.prepare(calls))
        return;
    const Branch* accepted = decision.accept(calls);
    if (!accepted)
        return;
    unsigned conditions[2] = {0};
    __int64 healed[2] = {0};
    for (unsigned j = 0; j < accepted->count; ++j) {
        const Effect& e = accepted->effects[j];
        const int self = api->triggers[calls[e.call].trigger].source == Defending ? 1 : 0;
        if (e.op == Apply)
            conditions[e.to == Bearer ? self : 1-self] |= 1u << e.id;
        else if (e.op == Recover)
            healed[self] += e.amount;
    }
    for (int who = 0; who < 2; ++who) {
        army& a = who ? target : from;
        if (a.numTroops <= 0)
            continue;
        if (healed[who] && a.residualDamage > 0 && !a.Is(creatureClone | creatureSiegeWeapon)) {
            int amount = int(min(healed[who], a.residualDamage));
            a.residualDamage -= amount;
            woundSeen(a);
            char text[48];
            sprintf(text, "Recovered %d HP", amount);
            notice(a, text);
        }
        applyConditions(a, conditions[who]);
    }
}
}
}
