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
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_rounds.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "era_arcana.h"
#include "era_career.h"
#include "era_commanders.h"
#include "era_field_training.h"
#include "era_hits.h"
#include "era_damage.h"
#include "spelleffect_type.h"
#include "era_strikes.h"
#include "era_battle_memory.h"
#include "era_actions.h"
#include "era_mastery.h"
#include "era_officers.h"
#include "era_site_battle.h"
#include "hexcell.h"
#include "path.h"
#include "soundmgr.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

enum { kSlots=combatManager::MAX_COMBAT_ARMIES+1 };
enum {
    partWeigh = HitPartWeigh, partStrike = HitPartStrike, partFinish = HitPartFinish,
    partIndirect = HitPartIndirect
};
enum {
    orderNone = HitOrderNone, orderMove = HitOrderMove, orderDefend = HitOrderDefend, orderAttack = HitOrderAttack,
    orderShoot = HitOrderShoot, orderCast = HitOrderCast, orderOther = HitOrderOther, orderHero = HitOrderHero
};

// What the scripts keep for one side during a battle.
struct HitForce {
    int gold, experience, distance, chance, repeatRound;
    bool hardened, rescued;
};
static HitForce s_side[2];
// What a battle leaves for payHits.
struct HitPay { hero* who; int gold, experience; bool survived; };
static HitPay s_pay[2];
// A charge follows this stack only, even when its slot is reused.
static int s_charges[2][kSlots][kNumSpellsAndCreatureEffects];

// The order of a stack and the blow it is part of.
struct Blow {
    int order;
    const army* actor;
    const army* aim;
    int strikes, drained, impact;
    bool shooting, fresh;
    const army* victims[2*kSlots];
    int generations[2*kSlots];
    int count;
    // The last victim of a Soul Eater, whoever acts.
    const army* prey;
    const army* eater;
    int herd, passive, preyGeneration, eaterGeneration;
    // The hero has paid for the spell of the commander.
    bool paid;
    // The stack under attack and whether it could answer.
    army* goal;
    int goalGeneration, goalUnit;
    bool answers;
};
static Blow s_blow;
// What the scripts do when the next stack is chosen already.
struct Aftermath {
    BattleStack actor, goal;
    int order, goalUnit;
    bool answers, rally;
};
static Aftermath s_after;

static int healthOf(const army* a)
{
    if (!a || a->numTroops<=0 || a->sMonInfo.hitPoints<=0)
        return 0;
    __int64 life=__int64(a->numTroops)*a->sMonInfo.hitPoints-a->residualDamage;
    return life>INT_MAX ? INT_MAX : max(0,int(life));
}

static int orderOf(int action)
{
    switch (action) {
    case COMBAT_ACTION_CAST_SPELL: return orderHero;
    case COMBAT_ACTION_ARMY_MOVE: return orderMove;
    case COMBAT_ACTION_ARMY_DEFENSE: return orderDefend;
    case COMBAT_ACTION_ARMY_MELEE_ATTACK: return orderAttack;
    case COMBAT_ACTION_ARMY_SHOOT_ATTACK: return orderShoot;
    case COMBAT_ACTION_ARMY_CAST_SPELL: return orderCast;
    case COMBAT_ACTION_CATAPULT_SHOOT: case COMBAT_ACTION_FIRST_AID_TENT_CURE: return orderOther;
    }
    return orderNone;
}

static bool onField(const army* a)
{
    return a && gpCombatManager && unsigned(a->group)<2 && unsigned(a->index)<kSlots;
}

void beginHits()
{
    memset(s_side,0,sizeof(s_side));
    memset(s_pay,0,sizeof(s_pay));
    memset(s_charges,0,sizeof(s_charges));
    memset(&s_blow,0,sizeof(s_blow));
    memset(&s_after,0,sizeof(s_after));
    for (int side=0; side<2; ++side) {
        s_side[side].hardened=true;
    }
}

static void stackInfo(const army* a,HitStack& s)
{
    const TCreatureTypeTraits& t=a->sMonInfo;
    s.hex=a->gridIndex;
    s.unit=a->armyType;
    s.side=a->group;
    s.control=a->get_controlling_side();
    s.count=max(0,int(a->numTroops));
    s.initial=max(0,int(a->origNumTroops));
    s.health=max(0,int(t.hitPoints));
    s.life=healthOf(a);
    s.tier=t.level;
    s.attack=t.attackSkill;
    s.defense=t.defenseSkill;
    s.speed=t.speed;
    s.low=t.damageLowBound;
    s.high=t.damageHighBound;
    s.living=a->Is(creatureAlive);
    s.undead=a->Is(creatureUndead);
    s.done=a->Is(creatureDone);
    s.shooter=a->Is(creatureShootingArmy);
    s.dragon=a->Is(creatureDragon);
    s.fireproof=a->Is(creatureImmuneToFireSpells);
    s.steadfast=a->Is(creatureImmuneToMindSpells);
    s.summoned=a->Is(creatureSummoned);
    for (int i=0; i<kNumSpells; ++i) {
        s.turns[i]=a->spellInfluence[i];
        s.rank[i]=a->spell_level[i];
    }
}

static void sideInfo(int side,HitSide& s)
{
    combatManager& b=*gpCombatManager;
    const HitForce& f=s_side[side];
    s.gold=f.gold;
    s.experience=f.experience;
    s.distance=f.distance;
    s.chance=f.chance;
    s.hardened=f.hardened;
    const hero* h=b.Heroes[side];
    if (!h || unsigned(h->id)>=kNumHeroes)
        return;
    s.present=1;
    adventurer(h,s.leader);
    s.human=s.leader.human;
    strncpy(s.name,h->name,sizeof(s.name)-1);
    officerState(side,s.officer);
    s.mana=h->mana;
    s.maximum=spellLimit(h);
    const BattleTrainingResult* field=fieldBonuses(h);
    s.efficiency=field ? field->efficiency : 100;
}

void spellSide(int side,HitSide& s)
{
    sideInfo(side,s);
}

static bool visible()
{
    return gpCombatManager && !gpCombatManager->IsQuickCombat() && gpCombatManager->mainWindow;
}

static void note(const char* text)
{
    if (visible() && text[0])
        gpCombatManager->mainWindow->combat_message(text,true,false);
}

static void sound(const char* name)
{
    if (visible() && name[0])
        launch_sample(name);
}

static void picture(int effect,army* a)
{
    if (visible() && effect)
        gpCombatManager->SpellEffect(effect,a,100,false);
}

void aimAt(const army* target)
{
    s_blow.aim=target;
    s_blow.drained=0;
    s_blow.count=0;
}

static void remember(const army* a)
{
    const int generation = a ? stackGeneration(*a) : 0;
    if (!generation)
        return;
    for (int i = 0; i < s_blow.count; ++i)
        if (s_blow.generations[i] == generation)
            return;
    if (s_blow.count < 2 * kSlots) {
        s_blow.generations[s_blow.count] = generation;
        s_blow.victims[s_blow.count++] = a;
    }
}

int hitKind(const army* a,bool ranged,bool indirect)
{
    if (ranged)
        return a->armyType==eCreatureMagog ? kindFireball : deathCloud(a->armyType) ? kindCloud : kindShot;
    return a->Is(creatureMultiHeaded) ? kindAround : indirect ? kindBehind : kindMelee;
}

// The scripts measure from the front hex of wide stacks.
int between(const army* a,const army* b)
{
    return combatManager::get_distance(a->get_second_grid_index(),b->get_second_grid_index());
}

// Commanders' descriptions use the same subscriber's current side, and
// always see an empty reserve outside a battle.
template<class View, class Result>
static bool describeSide(Event event, int side, View& e, Result& words)
{
    if (unsigned(side) >= 2)
        return emit(e, words);
    Listener listener;
    bool accepted = false;
    for (bool more = firstListener(event, listener); more; more = nextListener(listener)) {
        int other[sizeof(e.reserve) / sizeof(int)];
        BattleMemory cells(listener, side ? other : e.reserve, side ? e.reserve : other);
        Result next = words;
        if (emitOne(listener, e, next) && cells.current()) {
            words = next;
            accepted = true;
        }
    }
    return accepted;
}

bool battleWords(int side, StackDescription& e, StackDescriptionResult& words)
{
    return describeSide(onStackDescription, side, e, words);
}

bool battleWords(int side, BonusTable& e, BonusTableResult& words)
{
    return describeSide(onBonusTable, side, e, words);
}

void officerScore(int side,StackDescription& note)
{
    note.distance=s_side[side].distance;
    note.chance=s_side[side].chance;
}

// Present the defending officer and the distance from the victim. A
// listener chooses whether damage can be transferred at that distance.
static army* protector(const army* a,int& distance)
{
    distance=-1;
    army* guard=officerStack(a->group);
    if (!guard || guard==a || guard->numTroops<=0 || !stackGeneration(*guard))
        return NULL;
    distance=between(a,guard);
    return guard;
}

// 37009-37014 and 38184-38185. The scripts update damaged stacks and
// resolve Phoenix rebirth before proceeding, even when BM:K deals zero.
static void applyHit(combatManager& b,army& victim,int damage,const char* message=NULL)
{
    victim.Damage(min(damage,healthOf(&victim)));
    if (message)
        note(message);
    b.PowEffect(eSpellEffectNone,1);
    b.checkRebirth();
}

static void give(int side,int resource,int amount)
{
    const hero* h=gpCombatManager->Heroes[side];
    if (!h || amount<=0 || unsigned(h->playerOwner)>=kNumPlayers)
        return;
    i32& stock=gpGame->player[h->playerOwner].resources[resource];
    stock=stock>INT_MAX-amount ? INT_MAX : stock+amount;
}

static void neighbors(const army& target,ImpactNeighbor* out)
{
    const int hex=impactHex(&target);
    for (int i=0; i<COMBAT_DIRECTION_COUNT; ++i) {
        const int next=combatManager::ValidHex(hex) ? GetAdjacentCellIndexNoArmy(hex,ECombatDirection(i)) : -1;
        const army* a=combatManager::ValidHex(next) ? gpCombatManager->cell[next].get_army() : NULL;
        if (snapshotStack(out[i].stack,a!=&target ? a : NULL)) {
            out[i].living=a->Is(creatureAlive);
            out[i].undead=a->Is(creatureUndead);
        }
    }
}

// A wide neighbor can cover two hexes, but the cloud hits it only once.
static void splash(const army* target,int damage,const ImpactNeighbor* seen,const int* spread)
{
    combatManager& b=*gpCombatManager;
    const int hex=impactHex(target);
    if (!combatManager::ValidHex(hex))
        return;
    if (visible())
        showLichCloud(b,hex);
    bool struck[2][kSlots]={{false}};
    for (int i=0; i<COMBAT_DIRECTION_COUNT; ++i) {
        if (!spread[i])
            continue;
        int next=GetAdjacentCellIndexNoArmy(hex,ECombatDirection(i));
        if (!combatManager::ValidHex(next))
            continue;
        army* a=b.cell[next].get_army();
        if (a && a!=target && a==resolveStack(seen[i].stack) && a->numTroops>0 &&
            unsigned(a->group)<2 && unsigned(a->index)<kSlots && !struck[a->group][a->index]) {
            struck[a->group][a->index]=true;
            applyHit(b,*a,damage);
        }
    }
}

static void snapshotCharges(int* out,const army& a)
{
    const int generation=stackGeneration(a);
    for (int i=0; i<kNumSpellsAndCreatureEffects; ++i)
        out[i]=generation && s_charges[a.group][a.index][i]==generation;
}

void snapshotEffects(SpellState& out, const army& stack)
{
    for (int i = 0; i < kNumSpellsAndCreatureEffects; ++i) {
        out.turns[i] = stack.spellInfluence[i];
        out.rank[i] = stack.spell_level[i];
    }
}

void snapshotPhysical(DamageContext& hit, const army& a, const army& d)
{
    PhysicalFacts& out = hit.physical;
    snapshotEffects(out.source, a);
    snapshotEffects(out.target, d);
    out.opening = openingShot() != 0;
    out.aimed = &d == s_blow.aim;
    if (!onField(&a) || !onField(&d))
        return;
    snapshotCharges(out.sourceCharges,a);
    snapshotCharges(out.targetCharges,d);
    if (hit.step == PhysicalContact) {
        bool show = false, good = false;
        out.luck = luckOf(&a, &d, show, good);
        out.fortunate = show;
    }
    snapshotReaction(hit, a, d);
    const bool terminal = hit.step == PhysicalImpact;
    out.block = terminal && commanderBlocks(&d);
    snapshotActor(out.guard, terminal ? protector(&d,out.guardDistance) : NULL);
    if (terminal)
        neighbors(d,out.neighbors);
}

static bool changeStat(int before, int delta)
{
    const __int64 after = __int64(before) + delta;
    return !delta || (after >= 0 && after <= INT_MAX);
}

bool validatePhysical(const DamageContext& hit, const PhysicalEffects& r, bool allowBlind)
{
    const BattleActor& a = hit.impact.source;
    const BattleActor& d = hit.impact.target;
    const PhysicalFacts& p = hit.physical;
    const bool adjustment = hit.step == PhysicalAdjustment;
    const bool impact = hit.step == PhysicalImpact;
    if (unsigned(a.stack.side) >= 2 || unsigned(d.stack.side) >= 2 ||
        (r.blind && (!allowBlind || hit.step != PhysicalReaction)) ||
        (r.showLuck && (!p.fortunate || hit.step != PhysicalContact)) ||
        (r.track && !adjustment) || (r.trackPower && !r.track) ||
        ((r.redirect || r.cloud || r.emptyShots) && !impact) ||
        (!r.redirect && (r.transfer || r.absorbed[0])) || (!r.cloud && r.splash) ||
        (r.targetCharge && !p.targetCharges[r.targetCharge]) ||
        (r.sourceCharge && !p.sourceCharges[r.sourceCharge]) ||
        (r.emptyShots && !hit.impact.ranged) ||
        !changeStat(d.stack.attack, r.attack) || !changeStat(d.stack.defense, r.defense) ||
        !changeStat(d.stack.speed, r.speed))
        return false;
    if (r.redirect && (!p.guard.hp || r.transfer > p.guard.hp || !matchesActor(p.guard, resolveStack(p.guard.stack))))
        return false;
    if (r.cloud && (!hit.impact.ranged || !combatManager::ValidHex(hit.impact.hex)))
        return false;
    const int side = hit.battle.controller;
    if (r.mana || r.dealt) {
        if (unsigned(side) >= 2 || hit.teams[side].leader.hero < 0)
            return false;
        const DamageTeam& team = hit.teams[side];
        if ((r.mana && (__int64(team.mana) + r.mana > team.maximum || r.mana > SHRT_MAX - team.mana)) ||
            r.dealt > d.hp)
            return false;
    }
    int i;
    for (i = 0; i < 10; ++i)
        if (!validSample(r.sounds[i], sizeof r.sounds[i]))
            return false;
    for (i = 0; i < 6; ++i)
        if (r.shown[i] >= kNumSpellEffects)
            return false;
    for (i = 0; i < 4; ++i) {
        const HitCast& cast = r.casts[i];
        if (!cast.turns) {
            if (cast.spell || cast.rank)
                return false;
        } else if (cast.spell < eSpellFirstCombatSpell || cast.spell >= kNumSpells ||
                   (cast.spell != eSpellSpontaneousCombustion && !(akSpellTraits[cast.spell].m_flags & SPELL_FLAG_DURATION)))
            return false;
    }
    const hero* finder = gpCombatManager->Heroes[a.stack.side];
    for (i = 0; i < 7; ++i)
        if (r.goods[i] && (!finder || unsigned(finder->playerOwner) >= kNumPlayers))
            return false;
    return validReaction(hit, r);
}

void applyPhysical(const DamageContext& hit, const PhysicalEffects& r, army& a, army& d)
{
    combatManager& battle = *gpCombatManager;
    if (r.showLuck)
        showLots(&a, hit.physical.luck > 0);
    int i;
    for (i = 0; i < 10; ++i)
        sound(r.sounds[i]);
    for (i = 0; i < 6; ++i)
        picture(r.shown[i], &d);
    picture(r.reaction.sourceShown, &a);
    for (i = 0; i < 16; ++i)
        note(r.notes[i]);
    if (gpCombatManager != &battle || resolveStack(hit.impact.source.stack) != &a ||
        resolveStack(hit.impact.target.stack) != &d)
        return;
    for (i = 0; i < 4; ++i) {
        const HitCast& cast = r.casts[i];
        if (cast.turns)
            d.SetSpellInfluence(cast.spell, cast.turns, TSkillMastery(cast.rank), NULL);
    }
    for (i = 0; i < 7; ++i) {
        if (!r.goods[i])
            continue;
        give(a.group, i, r.goods[i]);
        const int place = battle.Heroes[a.group]->playerOwner * 7 + i;
        const int amount = read(ScoutGoods, place);
        store(ScoutGoods, place, amount > INT_MAX - r.goods[i] ? INT_MAX : amount + r.goods[i]);
    }
    if (r.mana || r.dealt) {
        hero& caster = *battle.Heroes[hit.battle.controller];
        if (r.dealt)
            countCareer(caster.id, WeaponDamage, r.dealt);
        caster.mana = short(caster.mana + r.mana);
    }
    d.sMonInfo.attackSkill += r.attack;
    d.sMonInfo.defenseSkill += r.defense;
    d.sMonInfo.speed += r.speed;
    if (r.burn)
        burnStack(d, r.burn);
    s_blow.drained = r.drain > INT_MAX - s_blow.drained ? INT_MAX : s_blow.drained + r.drain;
    if (r.targetCharge)
        s_charges[d.group][d.index][r.targetCharge] = 0;
    if (r.sourceCharge)
        s_charges[a.group][a.index][r.sourceCharge] = 0;
    if (r.emptyShots)
        a.sMonInfo.numShots = 0;
    if (r.track) {
        s_blow.eater = &a;
        s_blow.prey = &d;
        s_blow.eaterGeneration=stackGeneration(a);
        s_blow.preyGeneration=stackGeneration(d);
        s_blow.herd = d.numTroops;
        s_blow.passive = r.trackPower;
        s_blow.shooting = hit.impact.ranged != 0;
    }
    if (r.redirect) {
        army* guard = resolveStack(hit.physical.guard.stack);
        if (guard && guard->numTroops > 0)
            applyHit(battle, *guard, r.transfer, r.absorbed);
    }
    if (r.cloud && resolveStack(hit.impact.target.stack) == &d)
        splash(&d,r.splash,hit.physical.neighbors,r.spread);
    if (hit.step == PhysicalReaction)
        applyReaction(hit, r, a, d);
}

static int hit(int part,const army* a,const army* d,int damage,int constant,bool ranged,bool simulated,bool indirect,bool& blocked)
{
    if (!handles(onHit) || !onField(a) || !onField(d))
        return damage;
    const bool last=part==partFinish;
    combatManager& b=*gpCombatManager;
    army* victim=const_cast<army*>(d);
    army* source=const_cast<army*>(a);
    Hit e={0};
    HitResult r={damage};
    r.transfer=-1;
    r.blocked=blocked;
    r.chance=s_side[a->group].chance;
    e.part=part;
    e.kind=hitKind(a,ranged,indirect);
    // The volley before the first round is no order of a stack.
    e.action=openingShot() ? 0 : ranged ? 2 : 1;
    e.preview=simulated;
    e.quick=b.IsQuickCombat();
    e.visible=visible();
    e.aimed=d==s_blow.aim;
    e.answer=!ranged && answering();
    e.shooting=ranged;
    e.targetSlot=d->index;
    e.acting=min(1,max(0,int(b.currControl)));
    e.officer=a==officerStack(a->group);
    e.constant=constant;
    e.damage=damage;
    e.blocked=blocked;
    snapshotCharges(e.sourceCharges,*a);
    snapshotCharges(e.targetCharges,*d);
    stackInfo(a,e.attacker);
    stackInfo(d,e.target);
    for (int side=0; side<2; ++side)
        sideInfo(side,e.sides[side]);
    int i;
    bool good=false, lots=false;
    army* guard=NULL;
    if (last) {
        e.block=commanderBlocks(d);
        guard=protector(d,e.guardDistance);
        e.guard=healthOf(guard);
        e.saver=!s_side[d->group].rescued;
        neighbors(*d,e.neighbors);
    } else if (part==partStrike)
        e.luck=luckOf(a,d,lots,good);
    if (!emit(e,r))
        return damage;
    if (simulated)
        return r.damage;
    if ((r.targetCharge && !e.targetCharges[r.targetCharge]) ||
        (r.sourceCharge && !e.sourceCharges[r.sourceCharge]) ||
        (r.transfer>=0 && (!guard || r.transfer>e.guard)) ||
        (r.track && part!=partWeigh) || (r.trackPower && !r.track) ||
        (r.cloud && (!last || !ranged || !combatManager::ValidHex(impactHex(d)))) ||
        (r.spent && (!last || !ranged)) || !changeStat(e.target.attack,r.attack) ||
        !changeStat(e.target.defense,r.defense) || !changeStat(e.target.speed,r.speed))
        return damage;
    for (i=0; i<8; ++i)
        if (!validSample(r.sounds[i],sizeof(r.sounds[i])))
            return damage;
    const int guardGeneration=guard ? stackGeneration(*guard) : 0;
    const int targetGeneration=stackGeneration(*d);
    if (part==partStrike) {
        remember(d);
        if (lots)
            showLots(source,good);
    }
    for (i=0; i<8; ++i)
        sound(r.sounds[i]);
    for (i=0; i<4; ++i)
        picture(r.shown[i],victim);
    for (i=0; i<16; ++i)
        note(r.notes[i]);
    for (i=0; i<4; ++i)
        if (r.casts[i].turns)
            victim->SetSpellInfluence(r.casts[i].spell,r.casts[i].turns,TSkillMastery(r.casts[i].rank),NULL);
    HitForce& f=s_side[a->group];
    f.gold=r.gold>INT_MAX-f.gold ? INT_MAX : f.gold+r.gold;
    f.experience=r.experience>INT_MAX-f.experience ? INT_MAX : f.experience+r.experience;
    f.chance=r.chance;
    for (i=0; i<7; ++i) {
        give(a->group,i,r.goods[i]);
        const hero* finder=b.Heroes[a->group];
        if (r.goods[i] && finder && unsigned(finder->playerOwner)<kNumPlayers) {
            const int place=finder->playerOwner*7+i;
            const int amount=read(ScoutGoods,place);
            store(ScoutGoods,place,amount>INT_MAX-r.goods[i] ? INT_MAX : amount+r.goods[i]);
        }
    }
    hero* caster=b.Heroes[e.acting];
    // 12223
    if (caster && r.dealt)
        countCareer(caster->id,WeaponDamage,r.dealt);
    if (caster && r.mana)
        caster->mana=short(int(caster->mana)+min(SHRT_MAX-int(caster->mana),r.mana));
    TCreatureTypeTraits& t=victim->sMonInfo;
    t.attackSkill+=r.attack;
    t.defenseSkill+=r.defense;
    t.speed+=r.speed;
    if (r.burn)
        burnStack(*victim,r.burn);
    s_blow.drained=r.drain>INT_MAX-s_blow.drained ? INT_MAX : s_blow.drained+r.drain;
    if (r.hardened)
        s_side[d->group].hardened=false;
    if (r.targetCharge)
        s_charges[d->group][d->index][r.targetCharge]=0;
    if (r.sourceCharge)
        s_charges[a->group][a->index][r.sourceCharge]=0;
    if (last) {
        if (r.spent)
            source->sMonInfo.numShots=0;
        if (guard && guard->numTroops>0 && r.transfer>=0 && stackGeneration(*guard)==guardGeneration) {
            if (r.saved)
                s_side[guard->group].rescued=true;
            applyHit(b,*guard,r.transfer,r.absorbed);
        }
        if (r.cloud && stackGeneration(*d)==targetGeneration)
            splash(d,r.splash,e.neighbors,r.spread);
    } else if (r.track) {
        s_blow.eater=a;
        s_blow.prey=d;
        s_blow.eaterGeneration=stackGeneration(*a);
        s_blow.preyGeneration=stackGeneration(*d);
        s_blow.herd=d->numTroops;
        s_blow.passive=r.trackPower;
        s_blow.shooting=ranged;
    }
    blocked=r.blocked!=0;
    return r.damage;
}

int weighHit(const army* a,const army* d,int damage,int constant,bool ranged,bool simulated)
{
    bool blocked=false;
    return hit(partWeigh,a,d,damage,constant,ranged,simulated,false,blocked);
}

int strikeHit(const army* a,const army* d,int damage,bool ranged,bool indirect,bool last,bool& blocked)
{
    return hit(last ? partFinish : partStrike,a,d,damage,damage,ranged,false,indirect,blocked);
}

// The damage has already been determined for indirect sources. Only
// credit to the acting hero can change at this stage.
void countDamage(const army& target,int damage)
{
    if (!handles(onHit) || !onField(&target) || damage<=0)
        return;
    const combatManager& b=*gpCombatManager;
    if (unsigned(b.currControl)>1)
        return;
    const hero* h=b.Heroes[b.currControl];
    if (!h || unsigned(h->id)>=kNumHeroes)
        return;
    Hit e={0};
    HitResult r={damage};
    e.part=partIndirect;
    e.acting=b.currControl;
    e.action=b.giNextAction==COMBAT_ACTION_ARMY_MELEE_ATTACK ? 1 :
        b.giNextAction==COMBAT_ACTION_ARMY_SHOOT_ATTACK ? 2 : 0;
    e.shooting=e.action==2;
    e.quick=b.IsQuickCombat();
    e.visible=visible();
    e.damage=e.constant=damage;
    e.targetSlot=target.index;
    e.attacker.unit=-1;
    stackInfo(&target,e.target);
    for (int side=0; side<2; ++side)
        sideInfo(side,e.sides[side]);
    r.transfer=-1;
    if (emit(e,r) && r.dealt && r.dealt<=min(damage,e.target.life))
        countCareer(h->id,WeaponDamage,r.dealt);
}

static bool helpless(const army* a)
{
    return a->IsIncapacitated();
}

// The correction stage precedes festival damage and evasion. One school
// snapshot serves the commander's spell, its critical and the Brute's
// separate valuation of the targeted stack.
void snapshotSchool(DamageContext& hit, const army& target, const army* actor)
{
    const combatManager& battle = *gpCombatManager;
    const int side = hit.battle.controller;
    SchoolImpact& out = hit.school;
    out.order = orderOf(hit.battle.order);
    out.automatic = battle.autoCombatOn != 0;
    out.paid = s_blow.paid;
    out.opening = openingSpell(side, hit.spell);
    out.boosted = castBoosted();
    out.week = read(CurrentMagicWeek, 0);
    out.mines = masterMines();
    out.gold = s_side[side].gold;
    out.tier = actor ? actor->sMonInfo.level : 0;
    snapshotEffects(out.effects, target);
    const int hex = hit.battle.hex;
    snapshotStack(out.aim, combatManager::ValidHex(hex) ? battle.cell[hex].get_army() : NULL);
    const hero* h = battle.Heroes[side];
    if (h && unsigned(h->id) < kNumHeroes) {
        spellPower(h, side, out.power);
        for (int spell=0; spell<kNumSpells; ++spell)
            out.upgrades[spell]=min(1000,max(0,careerValue(h->id,SpellUpgrade+spell)));
        if (unsigned(hit.spell)<kNumSpells)
            out.upgrade=out.upgrades[hit.spell];
    }
}

bool validSchool(const DamageContext& hit, const BattleDamageResult& result, const army& target)
{
    const SchoolEffects& r = result.school;
    const int side = hit.battle.controller;
    hero* h = gpCombatManager->Heroes[side];
    const DamageTeam& team = hit.teams[side];
    const BattleStack& source = hit.impact.source.stack;
    army* actor = resolveStack(source);
    army* aim = resolveStack(hit.school.aim);
    const HitCast& influence = r.influence;
    if (gpCombatManager->currControl != side || team.leader.hero != (h ? h->id : -1) ||
        (h && h->mana != team.mana) ||
        (!h && (r.cost || r.mana || r.gains || r.dealt || r.gold || r.lesson || r.arrow)) ||
        (r.cost && s_blow.paid) || (r.gold && r.gold > 1000000 - s_side[side].gold) ||
        (r.mine && !masterMines()) || (r.arrow && hit.school.aim.life && !aim) ||
        (r.stride && (!actor || (actor == &target && r.speed) || !changeStat(source.speed, r.stride))) ||
        !changeStat(target.sMonInfo.speed, r.speed) || !changeStat(target.sMonInfo.defenseSkill, r.defense) ||
        (influence.spell && (influence.spell < eSpellFirstCombatSpell || !influence.turns)))
        return false;
    return true;
}

void applySchool(const DamageContext& hit, const BattleDamageResult& result, army& target)
{
    const SchoolEffects& r = result.school;
    const int side = hit.battle.controller;
    hero* h = gpCombatManager->Heroes[side];
    const HitCast& influence = r.influence;
    if (r.lesson)
        castStruck(&target, hit.spell);
    if (r.cost) {
        s_blow.paid = true;
        h->mana = short(max(0, h->mana - r.cost));
    }
    s_side[side].gold += r.gold;
    if (h) {
        if (r.dealt)
            countCareer(h->id, SpellDamage, r.dealt);
        if (r.mana)
            h->mana = short(min(SHRT_MAX, h->mana + r.mana));
        if (r.gains)
            countCareer(h->id, ResistanceBonus, r.gains);
    }
    if (r.stride)
        resolveStack(hit.impact.source.stack)->sMonInfo.speed += r.stride;
    target.sMonInfo.speed += r.speed;
    target.sMonInfo.defenseSkill += r.defense;
    if (influence.spell)
        target.SetSpellInfluence(influence.spell, influence.turns, TSkillMastery(influence.rank), h);
    // 22805 can overwrite the preceding hit with zero.
    if (r.burn >= 0)
        incinerate(r.burn);
    if (r.mine)
        spendMine();
    if (r.arrow)
        castArrow(resolveStack(hit.school.aim));
    showCue(target, result.cue);
    for (int i = 0; i < 2; ++i)
        note(r.notes[i]);
}

void hitStackInfo(const army* a,HitStack& s)
{
    stackInfo(a,s);
}

void hitNote(const char* text)
{
    note(text);
}

void hitSound(const char* name)
{
    sound(name);
}

void hitPicture(int effect,army* a)
{
    picture(effect,a);
}

const army* victimOf()
{
    return onField(s_blow.aim) ? s_blow.aim : NULL;
}

int impactHex(const army* target)
{
    if (!onField(target))
        return -1;
    const int hex=s_blow.impact;
    if (s_blow.order==orderShoot && target==s_blow.goal && combatManager::ValidHex(hex) &&
        gpCombatManager->cell[hex].get_army()==target)
        return hex;
    return target->get_second_grid_index();
}

int takeDrain()
{
    const int amount = s_blow.drained;
    s_blow.drained = 0;
    return amount;
}

int killedStacks(const army& target, bool ranged)
{
    if (ranged)
        return target.numTroops <= 0;
    int kills = 0;
    for (int i = 0; i < s_blow.count; ++i) {
        const army& stack = *s_blow.victims[i];
        if (stackGeneration(stack) == s_blow.generations[i] && stack.numTroops <= 0)
            ++kills;
    }
    return kills;
}

bool freshAnswer()
{
    return s_blow.fresh;
}

// Restrict area casts to the spells handled by combatManager::AreaEffect.
// A new cast of the same spell must not inherit the previous target filter.
struct AreaCast {
    const army* source;
    int generation, spell, depth;
    bool hostile;
};
static const AreaCast* s_area;

int commanderFire(const army* target, int spell)
{
    if (!s_area || spell != s_area->spell || s_area->depth != CasterSide::depth() ||
        stackGeneration(*s_area->source) != s_area->generation)
        return -1;
    remember(target);
    if (!s_area->hostile)
        return -1;
    return target != s_area->source && target->group != s_area->source->get_controlling_side();
}

bool quoteArea(const army& a, const army& d, int spell, StrikeQuote& out)
{
    if (spell != eSpellSpontaneousCombustion && spell != eSpellFireblast &&
        spell != eSpellFrostRing && spell != eSpellMeteorShower)
        return false;
    const hero* h = gpCombatManager->Heroes[a.group];
    if (!h || unsigned(h->id) >= kNumHeroes || unsigned(h->hero_class) >= kNumHeroClasses ||
        a.numTroops <= 0 || d.numTroops <= 0 || !combatManager::ValidHex(d.gridIndex))
        return false;
    out.spell = spell;
    spellPower(h, a.group, out.power);
    out.upgrade = min(1000, max(0, careerValue(h->id, SpellUpgrade + spell)));
    out.factor = akSpellTraits[spell].m_power_factor;
    return true;
}

void castArea(army& a, army& d, const StrikeArea& request)
{
    combatManager& battle = *gpCombatManager;
    const ECombatSide side = battle.currArmyGroup;
    const int index = battle.currArmyIndex;
    const AreaCast cast = { &a, stackGeneration(a), request.spell, CasterSide::depth() + 1,
                            request.hostile != 0 };
    const AreaCast* previous = s_area;
    battle.currArmyGroup = ECombatSide(a.group);
    battle.currArmyIndex = a.index;
    s_area = &cast;
    castOfficer(request.spell, d.gridIndex, request.quantity, request.rank);
    s_area = previous;
    battle.currArmyGroup = side;
    battle.currArmyIndex = index;
}

// A child owns its aim, victims and drain. Keep the order-level effects
// (including a Soul Eater's last victim) when returning to the parent.
void followStrike(army& source, army& target, bool shot)
{
    if (&target == &source || target.numTroops <= 0 || source.numTroops <= 0)
        return;
    if (!shot)
        s_blow.fresh = false;
    const Blow parent = s_blow;
    if (shot)
        source.shootAt(&target);
    else
        source.strikeBack(&target);
    s_blow.aim = parent.aim;
    s_blow.drained = parent.drained;
    s_blow.count = parent.count;
    memcpy(s_blow.victims, parent.victims, sizeof(parent.victims));
    memcpy(s_blow.generations, parent.generations, sizeof(parent.generations));
}

// Hexes a commander covers, by the script's own formula.
static int stride(int from,int to)
{
    int rows=abs(from/17-to/17);
    int columns=abs(2*(from%17)-(from/17&1)-2*(to%17)+(to/17&1))-rows;
    return (max(0,columns)+2*rows)/2;
}

// Before a stack acts. The order says how often it strikes; a commander also
// charms here and counts the hexes it is about to walk.
void beginAction(combatManager& b,army* a,int action,int targetHex)
{
    memset(&s_blow,0,sizeof(s_blow));
    s_blow.fresh=true;
    if (!onField(a))
        return;
    s_blow.actor=a;
    s_blow.order=action==COMBAT_ACTION_CAST_SPELL ? orderNone : orderOf(action);
    const bool strikes=s_blow.order==orderAttack || s_blow.order==orderShoot;
    army* target=strikes && combatManager::ValidHex(targetHex) ? b.cell[targetHex].get_army() : NULL;
    s_blow.goal=target;
    s_blow.goalGeneration=target ? stackGeneration(*target) : 0;
    s_blow.goalUnit=target ? int(target->armyType) : -1;
    s_blow.impact=targetHex;
    s_blow.answers=target && target->retaliationCount>0;
    if (!handles(onHitStart))
        return;
    HitStart e={0};
    HitStartResult r={0};
    e.action=s_blow.order;
    e.quick=b.IsQuickCombat();
    e.visible=visible();
    stackInfo(a,e.actor);
    if (target) {
        e.aimed=1;
        stackInfo(target,e.target);
        strncpy(e.name,a->GetName(1),sizeof(e.name)-1);
        strncpy(e.foe,target->GetName(target->numTroops),sizeof(e.foe)-1);
    }
    army* helped=s_blow.order==orderCast && combatManager::ValidHex(targetHex) ? b.cell[targetHex].get_army() : NULL;
    if (helped) {
        e.aimed=1;
        stackInfo(helped,e.target);
    }
    sideInfo(a->group,e.side);
    const hero* owner=b.Heroes[a->group];
    if (owner && e.side.present) {
        const BattleTrainingResult* field=fieldBonuses(owner);
        e.trainedShots=field ? field->shots : 0;
        for (int skill=0; skill<kNumSecSkills; ++skill)
            e.skills[skill]=owner->SSLevel[skill];
    }
    if (!b.InPlacementPhase && combatManager::ValidHex(targetHex) && combatManager::ValidHex(a->gridIndex))
        e.distance=stride(a->gridIndex,targetHex);
    if (!emit(e,r) || !validCue(r.cue))
        return;
    const HitCast& influence=r.influence;
    if (influence.turns && (!target || target->numTroops<1 || stackGeneration(*target)!=s_blow.goalGeneration ||
        influence.spell<eSpellFirstCombatSpell || !(akSpellTraits[influence.spell].m_flags & SPELL_FLAG_DURATION)))
        return;
    s_blow.strikes=r.strikes;
    if (helped && r.resurrect && helped->numTroops>=0 && helped->numTroops<helped->origNumTroops)
        helped->numTroops+=min(int(helped->origNumTroops-helped->numTroops),r.resurrect);
    if (r.teach)
        officerLearns(a->group);
    HitForce& f=s_side[a->group];
    f.distance=r.distance>INT_MAX-f.distance ? INT_MAX : max(0,f.distance+r.distance);
    if (r.charmLimit && b.Heroes[a->group])
        setCareerValue(b.Heroes[a->group]->id,CharmLimit,r.charmLimit);
    if (influence.turns) {
        target->SetSpellInfluence(influence.spell,influence.turns,TSkillMastery(influence.rank),NULL);
        showCue(*target,r.cue);
    }
}

int moreStrikes(const army* a,const army* target,bool shooting)
{
    if (s_blow.actor!=a || s_blow.strikes<1 || a->numTroops<1 || target->numTroops<1 || helpless(a) ||
        (shooting && a->sMonInfo.numShots<1)) {
        s_blow.strikes=0;
        return 0;
    }
    return s_blow.strikes--;
}

// A permanent addition needs an original army slot. An illusion or a
// summoned creature does not go home with the hero.
static int roomForBones(const army& a)
{
    if (a.numTroops<1 || unsigned(a.origPos)>=7 || a.Is(creatureSummoned|creatureClone))
        return 0;
    return INT_MAX-max(a.numTroops,a.origNumTroops);
}

enum EndPhase { endSettle = HitOverPhaseSettle, endNext = HitOverPhaseNext };

static void describeEnd(combatManager& b,army& actor,HitOver& e,EndPhase phase)
{
    e.phase=phase;
    e.action=s_after.order;
    e.visible=visible();
    e.answers=s_after.answers;
    e.original=s_after.goalUnit;
    e.freeAttack=actor.Is(creatureFreeAttack);
    e.rally=s_after.rally;
    const int side=actor.group;
    army* target=resolveStack(s_after.goal);
    snapshotActor(e.target,target);
    stackInfo(&actor,e.acting);
    sideInfo(side,e.side);
    e.poison=commanderPoison(&actor);
    e.retaliationPoison=target && commanderPoison(target);
    e.ready=s_side[side].repeatRound!=roundNow()+2;
    for (int i=0; i<kSlots; ++i) {
        snapshotStack(e.allies[i],i<b.numArmies[side] ? &b.Armies[side][i] : NULL);
        const army* foe=i<b.numArmies[1-side] ? &b.Armies[1-side][i] : NULL;
        e.distance[i]=-1;
        if (snapshotStack(e.foes[i],foe) && foe->numTroops>0 &&
            b.ValidHex(actor.get_second_grid_index()) && b.ValidHex(foe->get_second_grid_index()))
            e.distance[i]=between(&actor,foe);
    }
}

// At this point the newly selected stack is the caster. Only a duration
// spell or a creature condition can be delivered to one live recipient.
static void afterCast(combatManager& b,const BattleStack& to,const AfterCast& spell)
{
    if (!spell.power || gpCombatManager!=&b || spell.spell<eSpellFirstCombatSpell)
        return;
    if (spell.spell>=kNumSpells ? spell.spell>eSpellAge :
        !(akSpellTraits[spell.spell].m_flags & SPELL_FLAG_DURATION))
        return;
    army* recipient=resolveStack(to);
    army* caster=b.get_current_army();
    if (caster && recipient && recipient->numTroops>0 && b.ValidHex(recipient->gridIndex) &&
        b.cell[recipient->gridIndex].get_army()==recipient)
        castAs(*caster,spell.spell,recipient->gridIndex,spell.rank,spell.power,true);
}

void closeAction(combatManager& b)
{
    const BattleStack actor=s_after.actor;
    army* a=resolveStack(actor);
    if (!a || !handles(onHitOver)) {
        memset(&s_after,0,sizeof(s_after));
        return;
    }
    HitOver e={0};
    HitOverResult r={0};
    describeEnd(b,*a,e,endNext);
    memset(&s_after,0,sizeof(s_after));
    if (!emit(e,r) || !validCue(r.rallyCue))
        return;
    afterCast(b,e.target.stack,r.attack);
    afterCast(b,actor,r.answer);
    if (gpCombatManager!=&b || resolveStack(actor)!=a || a->numTroops<1)
        return;
    for (int i=0; i<kSlots; ++i) {
        const RallyBonus& bonus=r.bonuses[i];
        if (!bonus.attack && !bonus.defense && !bonus.speed)
            continue;
        army* ally=resolveStack(e.allies[i]);
        if (!ally || ally->numTroops<1 || ally->group!=a->group)
            continue;
        TCreatureTypeTraits& t=ally->sMonInfo;
        if (!changeStat(t.attackSkill,bonus.attack) || !changeStat(t.defenseSkill,bonus.defense) ||
            !changeStat(t.speed,bonus.speed))
            continue;
        t.attackSkill+=bonus.attack;
        t.defenseSkill+=bonus.defense;
        t.speed+=bonus.speed;
    }
    showCue(*a,r.rallyCue);
}

void endAction(combatManager& b,army* a)
{
    memset(&s_after,0,sizeof(s_after));
    if (!handles(onHitOver) || !onField(a) || b.InPlacementPhase || s_blow.actor!=a)
        return;
    if (!snapshotStack(s_after.actor,a))
        return;
    if (s_blow.goal && stackGeneration(*s_blow.goal)==s_blow.goalGeneration)
        snapshotStack(s_after.goal,s_blow.goal);
    s_after.order=s_blow.order;
    s_after.goalUnit=s_blow.goalUnit;
    s_after.answers=s_blow.answers;
    HitOver e={0};
    HitOverResult r={0};
    int i;
    describeEnd(b,*a,e,endSettle);
    int origin=-1;
    int generation[8]={0};
    if (onField(s_blow.prey) && onField(s_blow.eater) && s_blow.eater->numTroops>0 &&
        s_blow.eaterGeneration && stackGeneration(*s_blow.eater)==s_blow.eaterGeneration &&
        s_blow.preyGeneration && stackGeneration(*s_blow.prey)==s_blow.preyGeneration) {
        origin=s_blow.eater->group;
        e.shooting=s_blow.shooting;
        e.before=s_blow.herd;
        e.after=max(0,int(s_blow.prey->numTroops));
        e.passive=s_blow.passive;
        for (i=0; i<8 && i<b.numArmies[origin]; ++i) {
            const army& stack=b.Armies[origin][i];
            generation[i]=stackGeneration(stack);
            e.bones[i].unit=stack.armyType;
            e.bones[i].room=roomForBones(stack);
        }
    }
    HitForce& f=s_side[a->group];
    memset(&s_blow,0,sizeof(s_blow));
    if (!emit(e,r) || !validCue(r.raiseCue) || !validCue(r.fearCue) || resolveStack(s_after.actor)!=a)
        return;
    // CheckWin can dismiss every stack before closeAction. Credit the
    // killing blow here so the living troops return to the hero's army.
    if (r.raised>0 && origin>=0 && unsigned(r.slot)<8 && r.slot<b.numArmies[origin]) {
        army& bones=b.Armies[origin][r.slot];
        if (generation[r.slot] && generation[r.slot]==stackGeneration(bones) && r.raised<=roomForBones(bones)) {
            bones.numTroops+=r.raised;
            bones.origNumTroops+=r.raised;
            showCue(bones,r.raiseCue);
        }
    }
    s_after.rally=r.rally!=0;
    for (i=0; i<kSlots; ++i) {
        if (!r.frighten[i])
            continue;
        army* foe=resolveStack(e.foes[i]);
        if (!foe || foe->numTroops<1 || foe->group==a->group)
            continue;
        showCue(*foe,r.fearCue);
        foe->sMonInfo.attributes|=creatureDone|creatureDefending;
        foe->retaliationCount=0;
    }
    if (r.again && e.ready && a->numTroops>0) {
        f.repeatRound=roundNow()+2;
        a->sMonInfo.attributes&=~creatureDone;
    }
}

// Save the amounts before the battlefield and its commander disappear.
void finishHits(hero* who,int side,bool alive)
{
    HitForce& f=s_side[side];
    HitPay& pay=s_pay[side];
    memset(&pay,0,sizeof(pay));
    if (handles(onHitPrize) && who && unsigned(who->id)<kNumHeroes) {
        pay.who=who;
        pay.gold=f.gold;
        pay.experience=f.experience;
        pay.survived=alive;
    }
    f.gold=f.experience=0;
}

// Both sides receive gold before either side gains experience.
void payHits()
{
    for (int kind=0; kind<2; ++kind)
        for (int side=0; side<2; ++side) {
            const HitPay& pay=s_pay[side];
            HitPrize e={kind ? 0 : pay.gold,kind ? pay.experience : 0};
            HitPrizeResult r={{0}};
            if (!pay.who || (!e.gold && !e.experience))
                continue;
            e.survived=pay.survived;
            e.hero=pay.who->id;
            e.owner=pay.who->playerOwner;
            if (!emit(e,r) || r.pay>e.gold || r.award>e.experience || (!r.pay && !r.award) ||
                (r.currentPlayer && (!r.pay || e.owner>=0 || unsigned(giCurPlayer)>=kNumPlayers)) ||
                (r.pay && !r.currentPlayer && unsigned(e.owner)>=kNumPlayers))
                continue;
            if (e.owner==giCurPlayer && unsigned(e.owner)<kNumPlayers && gpGame->IsLocalHuman(e.owner) &&
                (kind ? r.experience[0] : r.gold[0]))
                NormalDialog(kind ? r.experience : r.gold,NORMAL_DIALOG_DEFAULT);
            if (pay.who->id!=e.hero || pay.who->playerOwner!=e.owner)
                continue;
            if (r.award)
                pay.who->GiveExperience(r.award,true,false);
            else {
                if (r.currentPlayer) {
                    i32& gold=gpGame->player[giCurPlayer].resources[GOLD];
                    gold=gold>INT_MAX-r.pay ? INT_MAX : gold+r.pay;
                } else
                    pay.who->GiveResource(GOLD,r.pay);
                countCareer(pay.who->id,BruteGold,r.pay);
            }
        }
    memset(s_pay,0,sizeof(s_pay));
}

static const OfficerInfluence* s_cast;

OfficerInfluence::OfficerInfluence(const army* target,int spell)
    : m_previous(s_cast), m_target(target ? stackGeneration(*target) : 0), m_spell(spell)
{
    s_cast=this;
}

OfficerInfluence::~OfficerInfluence()
{
    s_cast=m_previous;
}

void OfficerInfluence::change(const army& stack,int spell,bool applied)
{
    if (!onField(&stack) || unsigned(spell)>=kNumSpellsAndCreatureEffects)
        return;
    const int generation=stackGeneration(stack);
    if (!generation)
        return;
    int& mark=s_charges[stack.group][stack.index][spell];
    mark=applied && s_cast && s_cast->m_spell==spell && s_cast->m_target==generation ? generation : 0;
}

}
