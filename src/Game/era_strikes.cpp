#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "army.h"
#include "hero.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "soundmgr.h"
#include "spelleffect_type.h"
#include "era.h"
#include "era_actions.h"
#include "era_battle_memory.h"
#include "era_creatures.h"
#include "era_hits.h"
#include "era_damage.h"
#include "era_mastery.h"
#include "era_officers.h"
#include "era_rounds.h"
#include "era_strikes.h"
#include "bridge.h"
#include "path.h"

#include <limits.h>
#include <string.h>
#include <vector>

namespace Era {

static const StrikeFrame* s_blow;

StrikeFrame::StrikeFrame(const army* a, const army* d, bool shot, StrikeRole reply, int number)
    : m_previous(s_blow), source(a), target(d),
      sourceGeneration(a ? stackGeneration(*a) : 0), targetGeneration(d ? stackGeneration(*d) : 0),
      hex(plugins() ? impactHex(d) : -1),
      ranged(shot), role(reply), ordinal(number), depth(m_previous ? m_previous->depth + 1 : 1)
{
    if (m_previous && source == m_previous->source)
        ordinal += m_previous->ordinal;
    s_blow = this;
}

StrikeFrame::~StrikeFrame()
{
    s_blow = m_previous;
}

const StrikeFrame* StrikeFrame::current()
{
    return s_blow;
}

bool activeStrike(const army& source, const army& target)
{
    if (s_blow)
        return s_blow->role == StrikeOrdinary && s_blow->source == &source &&
            s_blow->target == &target && s_blow->sourceGeneration == stackGeneration(source) &&
            s_blow->targetGeneration == stackGeneration(target);
    return gpCombatManager && gpCombatManager->currArmyGroup == source.group &&
           gpCombatManager->currArmyIndex == source.index;
}

int stackHealth(int count, int hp, int lost)
{
    if (count <= 0 || hp <= 0)
        return 0;
    if (count > INT_MAX / hp)
        return INT_MAX;
    return count * hp > lost ? count * hp - lost : 0;
}

void snapshotActor(BattleActor& out, const army* a)
{
    memset(&out, 0, sizeof out);
    snapshotStack(out.stack, a);
    out.hero = -1;
    if (!a || a->armyType == eCreatureNone)
        return;
    if (gpCombatManager && unsigned(out.stack.controller) < 2) {
        const hero* owner = gpCombatManager->Heroes[out.stack.controller];
        if (owner)
            out.hero = owner->id;
        out.active = gpCombatManager->currArmyGroup == a->group &&
                     gpCombatManager->currArmyIndex == a->index;
    }
    out.hp = stackHealth(out.stack.count, out.stack.health, out.stack.wound);
    out.maximum = stackHealth(out.stack.initial, out.stack.health, 0);
    const char* name = a->GetName();
    if (name)
        strncpy(out.name, name, sizeof out.name - 1);
    out.tier = a->sMonInfo.level;
    out.low = a->sMonInfo.damageLowBound;
    out.high = a->sMonInfo.damageHighBound;
    out.living = a->Is(creatureAlive);
    out.undead = a->Is(creatureUndead);
    out.dragon = a->Is(creatureDragon);
    out.fireproof = a->Is(creatureImmuneToFireSpells);
    out.steadfast = a->Is(creatureImmuneToMindSpells);
    out.clone = a->Is(creatureClone);
    out.siege = a->Is(creatureSiegeWeapon);
    out.summoned = a->Is(creatureSummoned);
    out.flying = a->Is(creatureFlyingArmy);
    out.shooting = a->Is(creatureShootingArmy);
    out.freeAttack = a->Is(creatureFreeAttack);
    out.disabled = a->IsIncapacitated();
    out.acted = a->Is(creatureDone);
    out.morale = a->Is(creatureMorale);
    out.retaliations = a->retaliationCount;
}

bool matchesActor(const BattleActor& previous, const army* a)
{
    if (!a || resolveStack(previous.stack) != a)
        return false;
    BattleActor now;
    snapshotActor(now, a);
    return !memcmp(&now, &previous, sizeof now);
}

void snapshotImpact(BattleImpact& out, const army* a, const army* d,
                    int hex, bool ranged, bool indirect)
{
    snapshotActor(out.source, a);
    snapshotActor(out.target, d);
    const StrikeFrame* frame = s_blow && s_blow->source == a ? s_blow : NULL;
    out.ranged = frame ? frame->ranged : ranged;
    out.direct = !indirect && (!frame || frame->target == d);
    out.hex = hex;
    if (hex < 0 && out.target.stack.life)
        out.hex = out.direct && frame ? frame->hex : impactHex(d);
    out.distance = -1;
    if (out.source.stack.life && out.target.stack.life &&
        combatManager::ValidHex(a->get_second_grid_index()) && combatManager::ValidHex(d->get_second_grid_index()))
        out.distance = between(a, d);
    out.kind = out.source.stack.life ? hitKind(a, out.ranged, !out.direct) : kindMelee;
    out.role = frame ? frame->role : StrikeOrdinary;
    out.ordinal = frame ? frame->ordinal : 1;
}

static bool openHex(const combatManager& battle, int hex)
{
    return combatManager::ValidHex(hex) && !battle.cell[hex].HasArmy() && !battle.HexIsBlocked(hex);
}

void snapshotFormation(BattleFormation& out, const army& actor)
{
    memset(&out, 0, sizeof out);
    if (!stackGeneration(actor) || actor.numTroops < 1 || !combatManager::ValidHex(actor.gridIndex))
        return;
    combatManager& battle = *gpCombatManager;
    out.room = battle.numArmies[actor.group] < combatManager::MAX_COMBAT_ARMIES;
    for (int slot = 0; slot < battle.numArmies[actor.group]; ++slot)
        if (battle.Armies[actor.group][slot].numTroops > 0)
            ++out.standing;
    for (int i = 0; i < 6; ++i) {
        BattleSpace& space = out.spaces[i];
        space.hex = GetAdjacentCellIndexNoArmy(actor.gridIndex, ECombatDirection(i));
        space.open = openHex(battle, space.hex);
        if (space.open) {
            // The wing nearest the opponent follows the initial facing.
            const int second = space.hex + (actor.group ? -1 : 1);
            space.wide = openHex(battle, second) && second / 17 == space.hex / 17;
        }
    }
}

bool wantsArrival(const BattleArrival& r)
{
    return r.unit || r.count || r.hex || r.health || r.attack || r.defense || r.damage || r.bonus;
}

bool validArrival(const army& actor, const BattleArrival& r)
{
    // BU:S accepts field machines too. The Catapult and Arrow Tower belong
    // to the siege, and a commander needs its own deployment and state.
    if (r.count < 1 || r.count > 10000 || !combatManager::ValidHex(r.hex) ||
        (!ordinaryUnit(r.unit) && (r.unit < eCreatureBallista || r.unit > eCreatureAmmoCart)))
        return false;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[r.unit];
    if (!t.m_name || t.hitPoints <= 0 || r.health < 0 || r.attack < 0 || r.defense < 0 ||
        r.damage < 0 || r.bonus < 0)
        return false;
    BattleFormation formation;
    snapshotFormation(formation, actor);
    if (!formation.room)
        return false;
    for (int i = 0; i < 6; ++i) {
        const BattleSpace& space = formation.spaces[i];
        if (space.hex == r.hex && space.open)
            return !(t.attributes & creatureDoubleWide) || space.wide;
    }
    return false;
}

// A zero scale preserves the ordinary value. A thousand is 100 percent.
static int scaledStat(int base, int scale, int bonus = 0)
{
    const __int64 value = (scale ? __int64(base) * scale / 1000 : base) + bonus;
    return value > INT_MAX ? INT_MAX : value > 0 ? int(value) : 0;
}

army* callReinforcement(const army& actor, const BattleArrival& r)
{
    if (!validArrival(actor, r))
        return NULL;
    army* helper = gpCombatManager->AddArmy(ECombatSide(actor.group), TCreatureType(r.unit), r.count,
                                           r.hex, 0, 1);
    if (!helper)
        return NULL;
    // The fade and the joining hero's bonuses precede the script's changes.
    TCreatureTypeTraits& t = helper->sMonInfo;
    t.hitPoints = helper->origHitPoints = min(INT_MAX / r.count, max(1, scaledStat(t.hitPoints, r.health)));
    t.attackSkill = scaledStat(t.attackSkill, r.attack);
    t.defenseSkill = scaledStat(t.defenseSkill, r.defense);
    t.damageHighBound = max(t.damageLowBound, scaledStat(t.damageHighBound, r.damage, r.bonus));
    return helper;
}

bool validSample(const char* wave, unsigned size)
{
    const size_t n = strlen(wave);
    // Weapon impacts have spaces in their resource names. No drives,
    // paths or further extensions are valid here.
    return !n || (n >= 5 && n < size && !stricmp(wave + n - 4, ".wav") &&
        wave[0] != ' ' && wave[n - 5] != ' ' &&
        strspn(wave, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_- ") == n - 4);
}

bool validCue(const BattleCue& cue)
{
    if (cue.effect < 0 || cue.effect >= kNumSpellEffects || cue.delay < 0 || cue.delay > 1000)
        return false;
    return validSample(cue.sound, sizeof(cue.sound));
}

void showCue(army& at, const BattleCue& cue)
{
    if (!gpCombatManager || gpCombatManager->IsQuickCombat() || !gpCombatManager->mainWindow)
        return;
    if (cue.message[0])
        gpCombatManager->mainWindow->combat_message(cue.message, true, false);
    if (cue.sound[0])
        launch_sample(cue.sound);
    if (cue.effect)
        gpCombatManager->SpellEffect(cue.effect, &at, cue.delay, false);
}

// A mark belongs to this subscriber, this spawn and this round. ResetRound
// also runs during placement, when the script round number need not advance.
void resetRoundMarks(const army& stack)
{
    if (!stackGeneration(stack))
        return;
    std::vector<RoundMark>& marks = BattleStorage::marks();
    if (marks.empty())
        return;
    for (size_t i = marks.size(); i > 0; --i) {
        RoundMark& mark = marks[i - 1];
        if (mark.side == stack.group && mark.slot == stack.index) {
            mark = marks.back();
            marks.pop_back();
        }
    }
}

static bool changesStack(const StrikeChange& edit)
{
    return edit.endTurn || edit.clearAnswers || edit.attack || edit.defense || edit.speed ||
           edit.restore || edit.mark || edit.ground || edit.disarm || edit.restoreAnswer;
}

static bool requested(const StrikeChange& edit)
{
    return changesStack(edit) || edit.cue.message[0] || edit.cue.sound[0] || edit.cue.effect || edit.cue.delay;
}

static bool validStat(int current, int delta)
{
    return !delta || (current >= 0 && delta <= INT_MAX - current && delta >= -current);
}

static bool permitted(const BattleActor& actor, const StrikeChange& edit)
{
    if (!requested(edit))
        return true;
    if (!actor.hp || !validCue(edit.cue) || (edit.ground && !actor.flying) ||
        (edit.disarm && !actor.shooting) || (edit.restoreAnswer && (edit.clearAnswers || actor.retaliations >= 5000)))
        return false;
    const BattleStack& a = actor.stack;
    const __int64 capacity = __int64(max(0, a.initial - a.count)) * a.health + a.wound;
    if (edit.restore && edit.restore > capacity)
        return false;
    return validStat(a.attack, edit.attack) && validStat(a.defense, edit.defense) && validStat(a.speed, edit.speed);
}

static void apply(const Listener& who, army& a, const BattleActor& actor, const StrikeChange& edit)
{
    if (edit.ground)
        a.sMonInfo.attributes &= ~creatureFlyingArmy;
    if (edit.disarm)
        a.sMonInfo.attributes &= ~creatureShootingArmy;
    if (edit.restoreAnswer)
        ++a.retaliationCount;
    if (edit.endTurn)
        a.sMonInfo.attributes |= creatureDone;
    if (edit.clearAnswers)
        a.retaliationCount = 0;
    a.sMonInfo.attackSkill += edit.attack;
    a.sMonInfo.defenseSkill += edit.defense;
    a.sMonInfo.speed += edit.speed;
    if (edit.restore) {
        const int hp = actor.stack.health;
        const __int64 total = __int64(actor.stack.count) * hp - actor.stack.wound + edit.restore;
        a.numTroops = 1 + int((total - 1) / hp);
        a.residualDamage = hp - 1 - int((total - 1) % hp);
    }
    if (edit.mark)
        BattleStorage::mark(who, actor.stack, BattleStorage::StrikeMark);
}

enum StrikeStage {
    Response = BattleStrikeStageResponse, After = BattleStrikeStageAfter, Contact = BattleStrikeStageContact,
    Complete = BattleStrikeStageComplete
};

// A creature may put a hostile enchantment on the stack it just hit.
// Direct damage, summons and spells with a second target use other operations.
static bool validContact(const BattleSpell& spell, const army& a, const army& d)
{
    if (spell.spell < eSpellQuicksand || spell.spell >= kNumSpells || spell.power < 1 ||
        a.numTroops <= 0 || !firstSpellTargetLives(*gpCombatManager, d.gridIndex) ||
        gpCombatManager->cell[d.gridIndex].get_army() != &d)
        return false;
    const TSpellTraits& traits = akSpellTraits[spell.spell];
    return traits.m_karma < 0 && (traits.m_flags & SPELL_FLAG_DURATION) != 0;
}

// A continuation belongs to the requesting subscriber. A fresh snapshot
// follows every applied step, even when it triggered another attack.
struct Continuation {
    int step;
    StrikeQuote quote;
    bool fired, studied;
    int credited;
};

static bool react(const Listener& who, const BattleStrike& e, const BattleStrikeResult& r,
                  army& a, army& d, BattleMemory& cells, Continuation& next)
{
    const bool deploy = wantsArrival(r.arrival);
    const bool area = r.area.spell || r.area.quantity || r.area.rank || r.area.hostile;
    const bool experience = r.study || r.credit;
    const bool edits = requested(r.source) || requested(r.target);
    if ((r.resume && r.resume <= e.step) || (r.quote && (!r.resume || area)) ||
        (area && (!e.quote.spell || r.area.spell != e.quote.spell || !r.area.quantity ||
                  !e.impact.source.hp || !e.impact.target.hp || !combatManager::ValidHex(d.gridIndex))) ||
        ((deploy || area) && (edits || r.follow || experience)) || (deploy && (area || r.quote)) ||
        (experience && (officerStack(a.group) != &a || next.credited + r.credit > e.kills ||
                        (r.study && (!e.fired || next.studied)))) ||
        (r.follow == BattleStrikeResultFollowCounter && (!e.fresh || e.impact.ranged || e.impact.role != StrikeCounter)) ||
        (r.follow == BattleStrikeResultFollowShot ? !e.impact.ranged || unsigned(r.followTarget) >= 21 : r.followTarget >= 0) ||
        (r.follow && s_blow && s_blow->depth >= 24) ||
        !permitted(e.impact.source, r.source) || !permitted(e.impact.target, r.target)) {
        rejectRequest(who, "invalid strike changes");
        return false;
    }

    army* follow = &d;
    if (r.follow == BattleStrikeResultFollowShot) {
        const StrikeCandidate& choice = e.foes[r.followTarget];
        follow = resolveStack(choice.stack);
        if (!follow || follow == &a || follow->group != d.group || follow->numTroops <= 0 ||
            follow->gridIndex != choice.stack.hex || choice.disabled || follow->IsIncapacitated() ||
            !combatManager::ValidHex(follow->gridIndex) || gpCombatManager->cell[follow->gridIndex].get_army() != follow) {
            rejectRequest(who, "invalid follow-up target");
            return false;
        }
    }

    memset(&next.quote, 0, sizeof(next.quote));
    if (r.quote && !quoteArea(a, d, r.quote, next.quote)) {
        rejectRequest(who, "invalid area spell");
        return false;
    }
    if (!cells.current() || !matchesActor(e.impact.source, &a) || !matchesActor(e.impact.target, &d))
        return false;
    if (deploy && !callReinforcement(a, r.arrival)) {
        rejectRequest(who, "invalid strike deployment");
        return false;
    }
    if (edits) {
        apply(who, a, e.impact.source, r.source);
        apply(who, d, e.impact.target, r.target);
    }
    next.step = r.resume;
    cells.commit();
    if (r.study) {
        officerLesson(a.group);
        next.studied = true;
    }
    for (int i = 0; i < r.credit; ++i)
        officerCredit(a.group);
    next.credited += r.credit;
    if (area) {
        castArea(a, d, r.area);
        next.fired = true;
    }
    if (edits) {
        showCue(a, r.source.cue);
        if (resolveStack(e.impact.target.stack) == &d)
            showCue(d, r.target.cue);
    }
    if (r.follow && resolveStack(e.impact.source.stack) == &a && resolveStack(e.impact.target.stack) == &d &&
        (r.follow != BattleStrikeResultFollowShot || resolveStack(e.foes[r.followTarget].stack) == follow))
        followStrike(a, *follow, r.follow == BattleStrikeResultFollowShot);
    return next.step != 0;
}

static bool deliverStrike(army* a, army* d, bool ranged, StrikeStage stage, int consumed, int drain = 0)
{
    Listener who;
    if (!a || !d || a == d || !firstListener(onBattleStrike, who))
        return false;
    combatManager* battle = gpCombatManager;
    const int source = stackGeneration(*a);
    const int target = stackGeneration(*d);
    if (!source || !target)
        return false;
    if (s_blow && s_blow->source == a && s_blow->target == d &&
        (s_blow->sourceGeneration != source || s_blow->targetGeneration != target))
        return false;
    BattleContext start;
    snapshotBattle(start, *battle);
    bool respond = false;
    do {
        Continuation next = {0};
        for (;;) {
            if (battle != gpCombatManager || stackGeneration(*a) != source || stackGeneration(*d) != target)
                return false;
            BattleStrike e = {{0}};
            snapshotBattle(e.battle, *battle);
            if (e.battle.attempt != start.attempt || e.battle.action != start.action)
                return false;
            snapshotImpact(e.impact, a, d, -1, ranged);
            e.stage = stage;
            if (stage == Response || stage == Complete)
                e.impact.ordinal = 0;
            const BattleOrigin* striker = battleOrigin(*a);
            const BattleOrigin* victim = battleOrigin(*d);
            e.ambush = (striker && striker->temporaryStrike) || (victim && victim->temporaryStrike);
            e.acting = turnStack() == a;
            e.visible = !e.battle.quick && battle->mainWindow;
            if (stage == After) {
                snapshotFormation(e.formation, *a);
                snapshotDamageTeam(e.teams[0], 0, battle);
                snapshotDamageTeam(e.teams[1], 1, battle);
                e.step = next.step;
                e.quote = next.quote;
                e.fired = next.fired;
                e.drain = ranged ? 0 : drain;
                e.fresh = freshAnswer();
                e.kills = killedStacks(*d, ranged);
                e.slayer = masterSlayer(a);
                if (ranged && unsigned(d->group) < 2)
                    for (int i = 0; i < 21; ++i) {
                        const army* foe = i < battle->numArmies[d->group] ? &battle->Armies[d->group][i] : NULL;
                        if (snapshotStack(e.foes[i].stack, foe))
                            e.foes[i].disabled = foe->IsIncapacitated();
                    }
            }
            e.respond = respond;
            e.consumed = consumed;
            e.sourceMarked = (BattleStorage::marked(who, e.impact.source.stack) & BattleStorage::StrikeMark) != 0;
            e.targetMarked = (BattleStorage::marked(who, e.impact.target.stack) & BattleStorage::StrikeMark) != 0;
            BattleMemory cells(who, e.left, e.right);
            BattleStrikeResult r = {0};
            r.followTarget = -1;
            if (!emitOne(who, e, r))
                break;
            if (!activeListener(who) || battle != gpCombatManager)
                return false;
            const bool edits = requested(r.source) || requested(r.target);
            const bool casts = r.cast.spell || r.cast.rank || r.cast.power;
            const bool reaction = r.resume || r.quote || r.study || r.credit || r.follow || r.followTarget >= 0 ||
                r.area.spell || r.area.quantity || r.area.rank || r.area.hostile || wantsArrival(r.arrival);
            if (!cells.prepare(r.left, r.right))
                break;
            if (!edits && !r.response && !casts && !r.extraTurn && !reaction) {
                cells.commit();
                break;
            }
            const bool contactEdit = stage == Contact && !casts && !requested(r.source) &&
                !r.target.endTurn && !r.target.clearAnswers && !r.target.restore && !r.target.mark;
            if ((r.response && stage != Response) || (casts && stage != Contact) ||
                (r.extraTurn && stage != Complete) || (reaction && stage != After) ||
                (edits && !contactEdit && stage != After && !(r.extraTurn && !changesStack(r.source) && !requested(r.target)))) {
                rejectRequest(who, "strike request at the wrong stage");
                break;
            }
            if (stage == After || contactEdit) {
                if (react(who, e, r, *a, *d, cells, next))
                    continue;
                break;
            }
            if (!matchesActor(e.impact.source, a) || !matchesActor(e.impact.target, d))
                return false;
            if (stage == Response) {
                respond = r.response == BattleStrikeResultResponseGrant;
                cells.commit();
            } else if (stage == Contact) {
                if (!validContact(r.cast, *a, *d)) {
                    rejectRequest(who, "invalid strike spell");
                    break;
                }
                cells.commit();
                if (battle->SpellCastWorks(SpellID(r.cast.spell), a->group, d, true, combatManager::eCasterCreature))
                    castAs(*a, r.cast.spell, d->gridIndex, r.cast.rank, r.cast.power, true);
            } else {
                const BattleActor& actor = e.impact.source;
                if (!actor.active || !actor.acted || actor.morale || !actor.hp || !validCue(r.source.cue)) {
                    rejectRequest(who, "extra turn unavailable");
                    break;
                }
                a->sMonInfo.attributes &= ~creatureDone;
                a->sMonInfo.attributes |= creatureMorale;
                cells.commit();
                showCue(*a, r.source.cue);
            }
            break;
        }
    } while (nextListener(who));
    return respond;
}

bool strikeResponse(army* attacker, army* defender, bool ranged)
{
    if (!deliverStrike(attacker, defender, ranged, Response, 0) || attacker->numTroops <= 0 ||
        defender->numTroops <= 0 || defender->IsIncapacitated() || defender->retaliationCount <= 0)
        return false;
    return !ranged || (attacker->armyType != eCreatureArrowTower && defender->can_shoot(NULL));
}

// Every melee contact, including retaliation, before shape changes.
void meleeHit(army& attacker, army& defender)
{
    deliverStrike(&attacker, &defender, false, Contact, 0);
}

// A complete melee order, including all counters, spends exactly one turn.
void afterMelee(army* attacker, army* defender)
{
    deliverStrike(attacker, defender, false, Complete, 0);
}

// After do_post_attack or the report of a plain shot and before Fire Shield.
void afterHit(army* attacker, army* defender, bool ranged, int devoured)
{
    const int source = stackGeneration(*attacker);
    const int target = stackGeneration(*defender);
    const int drain = takeDrain();
    if (!source || !target || stackGeneration(*attacker)!=source || stackGeneration(*defender)!=target)
        return;
    deliverStrike(attacker, defender, ranged, After, devoured, drain);
}

}
