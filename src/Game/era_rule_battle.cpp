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

namespace Era {
namespace Rules {

static Attempt* s_live;

Attempt* attempt()
{
    return s_live && s_live->session == generation() && active() ? s_live : NULL;
}

static bool transition(BattlePhase phase)
{
    const Api* api = active();
    Error error = {0};
    if (!api)
        return false;
    if (api->battle(api->session, phase, &error))
        return true;
    scriptFailed(error.text);
    return false;
}

// Only the owning battle can commit its encounter. A nested native battle
// cannot borrow the parent attempt's state, slots or reaction chain.
Battle::Battle() : m_previous(s_live), m_attempt(NULL)
{
    if (!attempt() && active() && transition(Enter)) {
        m_attempt = new Attempt;
        memset(m_attempt, 0, sizeof(Attempt));
        m_attempt->session = generation();
    }
    s_live = m_attempt;
}

Battle::~Battle()
{
    if (m_attempt && attempt() == m_attempt)
        transition(Abandon);
    delete m_attempt;
    s_live = m_previous;
}

void Battle::retry()
{
    if (m_attempt && attempt() == m_attempt && transition(Retry)) {
        memset(m_attempt, 0, sizeof(Attempt));
        m_attempt->session = generation();
    }
}

void Battle::settle()
{
    if (m_attempt && attempt() == m_attempt && transition(Settle)) {
        Attempt* accepted = m_attempt;
        s_live = m_attempt = NULL;
        settleProgress(*accepted);
        delete accepted;
    }
}

void startRound(int number)
{
    Attempt* battle = attempt();
    if (!battle || number <= battle->round)
        return;
    if (battle->round > 0) {
        if (!transition(EndRound))
            return;
        memset(battle->flags, 0, sizeof(battle->flags));
    }
    battle->round = number;
}

int slot(const army* a)
{
    if (!a || unsigned(a->group) >= 2 || unsigned(a->index) >= Slots)
        return -1;
    return a->group * Slots + a->index;
}

void born(const army& occupant)
{
    const int key = slot(&occupant);
    Attempt* battle = attempt();
    if (!battle || key < 0 || !stackGeneration(occupant))
        return;
    battle->flags[key] = 0;
    const Api* api = active();
    api->expire(api->session, BattleStack, key);
    api->expire(api->session, SideTargetRound, key);
    api->expire(api->session, SideTargetRound, BothSides + key);
}

bool permanent(const army& a)
{
    return unsigned(a.origPos) < ArmySize && !a.Is(creatureSummoned | creatureClone | creatureSiegeWeapon)
           && !commanderUnit(a.armyType);
}

bool companion(const army& a)
{
    const Attempt* battle = attempt();
    return battle && unsigned(a.group) < 2 && battle->companion[a.group] &&
        battle->companion[a.group] == stackGeneration(a);
}

const hero* leader(const combatManager& board, const army* bearer)
{
    if (slot(bearer) < 0)
        return NULL;
    const int side = bearer->get_controlling_side();
    return unsigned(side) < 2 ? board.Heroes[side] : NULL;
}

bool onField(const Trigger& t, const army* bearer, const army* other)
{
    if (t.encounter >= 0 && t.encounter != encounter())
        return false;
    if (t.creature >= 0 && (!bearer || t.creature != bearer->armyType))
        return false;
    if (t.companion && (!bearer || !companion(*bearer)))
        return false;
    if (t.permanent && (!bearer || !permanent(*bearer)))
        return false;
    return !t.living || (other && other->Is(creatureAlive) &&
        !other->Is(creatureUndead | creatureSiegeWeapon));
}

bool attach(std::vector<Call>& calls, int index, const hero* h, const army* bearer,
            const army* other, unsigned subject, Facts facts)
{
    const Trigger& t = active()->triggers[index];
    if (!onField(t, bearer, other))
        return false;
    if (t.moment == Value && bearer && unsigned(bearer->armyType) < Creatures)
        facts.amount = unitsOf(bearer->armyType, max(0, bearer->numTroops));
    const bool present = h && snapshotHero(*h, facts);
    if (!eligible(t, facts))
        return false;
    Call c = delivery(index, present ? h->playerOwner : -1, present ? int(h->id) : -1, subject, facts);
    switch (t.owner) {
    case Stateless: break;
    case Player:
        if (!present) {
            if (slot(bearer) < 0 || !gpCombatManager)
                return false;
            c.owner = gpCombatManager->iPlayer[bearer->get_controlling_side()];
            if (c.owner >= kNumPlayers)
                return false;
        }
        break;
    case Hero: case Companion:
        if (!present)
            return false;
        break;
    case Species:
        if (!bearer || unsigned(bearer->armyType) >= Creatures)
            return false;
        c.owner = bearer->armyType;
        break;
    case BattleStack:
        if (!attempt() || slot(bearer) < 0)
            return false;
        c.owner = slot(bearer);
        break;
    case SideTargetRound:
        if (!attempt() || slot(bearer) < 0 || slot(other) < 0)
            return false;
        c.owner = bearer->get_controlling_side() * BothSides + slot(other);
        break;
    default:
        return false;
    }
    calls.push_back(c);
    return true;
}

// An encounter may use a garrison or a temporary formation instead of
// the leader's own army. Ask each listener about the actual participants.
static bool needsBattle(const hero* h, const armyGroup* army)
{
    Listener who;
    if (!firstListener(onBattleSimulation, who))
        return false;
    BattleSimulation e = {0};
    e.hero = e.specialty = -1;
    int i;
    if (h) {
        e.hero = h->id;
        if (unsigned(h->id) < kNumHeroes) {
            const THeroSpecificAbility& ability = akHeroSpecificAbilities[h->id];
            if (ability.m_type == eHeroAbilitySecondarySkill)
                e.specialty = ability.m_subject;
        }
        for (i = 0; i < Skills; ++i)
            e.skills[i] = h->SSLevel[i];
        for (i = 0; i < Items; ++i)
            e.worn[i] = h->IsWieldingArtifact(TArtifact(i));
    }
    e.army = army != NULL;
    if (army)
        for (i = 0; i < ArmySize; ++i) {
            const int unit = army->armies[i];
            if (unsigned(unit) < Creatures && army->numTroops[i] > 0)
                e.troops[unit] += min(army->numTroops[i], INT_MAX - e.troops[unit]);
        }
    do {
        BattleSimulationResult r = {0};
        if (emitOne(who, e, r) && r.tactical)
            return true;
    } while (nextListener(who));
    return false;
}

// Equipped machines are deployed outside the seven troop slots. The
// inventory order differs from the creature catalogue for tent and cart.
static bool equipped(const hero& h, int creature)
{
    static const TArtifact gear[] = {
        eArtifactCatapult, eArtifactBallista, eArtifactFirstAidTent, eArtifactAmmoCart
    };
    return creature >= eCreatureCatapult && creature <= eCreatureAmmoCart &&
           h.IsWieldingArtifact(gear[creature - eCreatureCatapult]);
}

bool tactical(const hero* h, const armyGroup* army)
{
    if (!attempt())
        return false;
    if (needsBattle(h, army))
        return true;
    const Api* api = active();
    Facts view = {0};
    const bool present = h && snapshotHero(*h, view);
    if ((present && companions()) || modified(army))
        return true;
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source != Physical && t.source != Spell &&
            (t.moment < Deploy || t.moment > Acted))
            continue;
        if ((t.encounter >= 0 && t.encounter != encounter()) || !eligible(t, view))
            continue;
        if (t.creature < 0 ||
            (army && army->get_creature_total(TCreatureType(t.creature)) > 0) ||
            (present && equipped(*h, t.creature)))
            return true;
    }
    return false;
}

static Prediction* s_prediction;

Prediction::Prediction() : m_previous(s_prediction), low(-1), high(-1), mean(0)
{
    s_prediction = this;
}

Prediction::~Prediction()
{
    s_prediction = m_previous;
}

static int damage(const combatManager& b, Source kind, const hero* h, const army* from,
                  const army& target, int base, bool simulated)
{
    // Immunity, misses and prior prevention have priority over any floor.
    if (base <= 0 || b.InPlacementPhase || !available(kind))
        return base;
    if (!simulated && (!attempt() || &b != gpCombatManager || !stackGeneration(target) ||
        (from && !stackGeneration(*from))))
        return base;
    const Api* api = active();
    std::vector<Call> calls;
    const unsigned pair = (1 + slot(from)) * (BothSides + 1) + 1 + slot(&target);
    Facts view = {0};
    view.base = base;
    for (unsigned i = 0; i < api->triggerCount; ++i) {
        const Trigger& t = api->triggers[i];
        if (t.source != kind)
            continue;
        if (t.defender)
            attach(calls, i, leader(b, &target), &target, from, pair, view);
        else
            attach(calls, i, h, from, &target, pair, view);
    }
    if (calls.empty())
        return base;
    // army::Damage adds the existing wound to the delivered amount.
    const int cap = INT_MAX - max(0, target.residualDamage);
    Decision decision;
    if (!decision.prepare(calls, 0, cap))
        return base;
    if (!simulated) {
        const Branch* applied = decision.accept(calls, 0, cap);
        return applied ? applied->value : base;
    }
    int low = INT_MAX, high = 0;
    double mean = 0;
    for (unsigned j = 0; j < decision.count(); ++j) {
        const Branch& branch = decision.branch(j);
        low = min(low, branch.value);
        high = max(high, branch.value);
        mean += branch.value * branch.probability;
    }
    if (s_prediction) {
        s_prediction->low = low;
        s_prediction->high = high;
        s_prediction->mean = mean;
    }
    return mean >= cap ? cap : int(mean + 0.5);
}

int physical(const army& from, const army& target, int base, bool simulated)
{
    return gpCombatManager && available(Physical) ? damage(*gpCombatManager, Physical,
        leader(*gpCombatManager, &from), &from, target, base, simulated) : base;
}

int spell(const combatManager& board, const hero* caster, const army* from, const army& target,
          int base, bool simulated)
{
    return damage(board, Spell, caster, from, target, base, simulated);
}

bool forecastSpell(const combatManager& b, int spell, const army* target, char* text, int limit)
{
    if (!available(Spell) || unsigned(b.currControl) > 1 || !target || target->numTroops < 1 ||
        spell < eSpellMagicBolt || spell > eSpellFirestorm ||
        !(akSpellTraits[spell].m_flags & SPELL_FLAG_DAMAGE) || b.giNextAction == COMBAT_ACTION_ARMY_CAST_SPELL)
        return false;
    const hero* caster = b.Heroes[b.currControl];
    if (!caster || !b.ValidSpellTargetArmy(SpellID(spell), b.currControl, target, true, combatManager::eCasterHero))
        return false;
    Prediction range;
    const int mastery = caster->get_spell_level(SpellID(spell), b.m_magicTerrain);
    const int amount = b.ComputeSpellDamage(SpellID(spell), b.iSideSpellPower[b.currControl], mastery,
        caster, leader(b, target), target, combatManager::EstimateDamage);
    if (range.low < 0)
        return false;
    char extra[96];
    if (range.low == range.high)
        sprintf(extra, "  (%d damage on hit)", amount);
    else
        sprintf(extra, "  (%d-%d damage on hit, mean %.1f)", range.low, range.high, range.mean);
    if (int(strlen(text) + strlen(extra)) >= limit)
        return false;
    strcat(text, extra);
    return true;
}
}
}
