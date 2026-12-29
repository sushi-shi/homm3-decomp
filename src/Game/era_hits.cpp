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
enum { partWeigh, partStrike, partFinish };
enum { orderNone, orderMove, orderDefend, orderAttack, orderShoot, orderCast, orderOther, orderHero };

// What the scripts keep for one side during a battle.
struct HitForce {
    int gold, experience, distance, chance, repeatRound;
    bool hardened, rescued;
};
static HitForce s_side[2];
// What a battle leaves for payHits.
struct HitPay { hero* who; int gold, experience; };
static HitPay s_pay[2];
// A charge follows this stack only, even when its slot is reused.
static int s_shielded[2][kSlots], s_enraged[2][kSlots];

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
    int herd, passive;
    const army* rival;
    // The hero has paid for the spell of the commander.
    bool paid;
    // The stack under attack and whether it could answer.
    army* goal;
    bool answers;
};
static Blow s_blow;
// What the scripts do when the next stack is chosen already.
struct Aftermath {
    // The attack of the action, for the poison.
    army* actor;
    army* goal;
    int order;
    bool answers;
    // The army of this stack has killed a commander.
    const army* victor;
    char victory[200];
};
static Aftermath s_after;

static int healthOf(const army* a)
{
    if (!a || a->numTroops<=0 || a->sMonInfo.hitPoints<=0)
        return 0;
    __int64 life=__int64(a->numTroops)*a->sMonInfo.hitPoints-a->residualDamage;
    return life>INT_MAX ? INT_MAX : max(0,int(life));
}

static bool commander(int type)
{
    return type>=eCreatureCommanderAttacker && type<eCreatureCommanderAttacker+2*kNumTownTypes;
}

// The commander of the Necropolis or an Arcanist with that ability.
static bool soulEater(const army* a)
{
    Officer o;
    return commander(a->armyType) && ((a->armyType-eCreatureCommanderAttacker)%kNumTownTypes==4 ||
        (officerState(a->group,o) && (o.second&1<<4)!=0));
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
    memset(s_shielded,0,sizeof(s_shielded));
    memset(s_enraged,0,sizeof(s_enraged));
    memset(&s_blow,0,sizeof(s_blow));
    memset(&s_after,0,sizeof(s_after));
    for (int side=0; side<2; ++side) {
        s_side[side].hardened=true;
        s_side[side].chance=100;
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

// Only few artifacts and the Ballista count for the estimate of a blow.
static bool matters(const army* a,const army* d,bool ranged)
{
    const hero* owner=gpCombatManager->Heroes[a->group];
    if (owner && ranged && a->armyType==eCreatureBallista)
        return true;
    const hero* holder=gpCombatManager->Heroes[a->get_controlling_side()];
    if (holder && (holder->IsWieldingArtifact(TArtifact(148)) || holder->IsWieldingArtifact(TArtifact(153))))
        return true;
    const hero* other=gpCombatManager->Heroes[d->group];
    return other && !d->sMonInfo.level && other->IsWieldingArtifact(TArtifact(147));
}

void aimAt(const army* target)
{
    if (!advancedClasses())
        return;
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
    // 19321 until the first battle the chance is a full one.
    note.chance=s_side[side].chance ? s_side[side].chance : 100;
}

// The Avenger next to a stack of its side.
static army* protector(const army* a)
{
    Officer o;
    army* guard=officerStack(a->group);
    if (!guard || guard==a || guard->numTroops<=0 || !officerState(a->group,o) || o.path!=23 ||
        between(a,guard)>2)
        return NULL;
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

// A wide neighbor can cover two hexes, but the cloud hits it only once.
static void splash(const army* target,int damage)
{
    combatManager& b=*gpCombatManager;
    const int hex=impactHex(target);
    if (!combatManager::ValidHex(hex))
        return;
    if (visible())
        showLichCloud(b,hex);
    bool struck[kSlots]={false};
    for (int i=0; i<COMBAT_DIRECTION_COUNT; ++i) {
        int next=GetAdjacentCellIndexNoArmy(hex,ECombatDirection(i));
        if (!combatManager::ValidHex(next))
            continue;
        army* a=b.cell[next].get_army();
        if (a && a!=target && a->numTroops>0 && a->group==target->group &&
            a->Is(creatureAlive) && unsigned(a->index)<kSlots && !struck[a->index]) {
            struck[a->index]=true;
            applyHit(b,*a,damage);
        }
    }
}

static void snapshotEffects(SpellState& out, const army& stack)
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
    if (advancedClasses()) {
        const int shield = s_shielded[d.group][d.index], rage = s_enraged[a.group][a.index];
        out.shield = shield && shield == stackGeneration(d);
        out.bloodlust = rage && rage == stackGeneration(a);
        if (hit.step == PhysicalContact) {
            bool show = false, good = false;
            out.luck = luckOf(&a, &d, show, good);
            out.fortunate = show;
        }
    }
    snapshotReaction(hit, a, d);
    const bool terminal = hit.step == PhysicalImpact;
    out.block = terminal && commanderBlocks(&d);
    snapshotActor(out.guard, terminal ? protector(&d) : NULL);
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
        (r.track && !adjustment) ||
        ((r.redirect || r.cloud || r.emptyShots) && !impact) ||
        (!r.redirect && (r.transfer || r.absorbed[0])) || (!r.cloud && r.splash) ||
        (r.spendShield && !p.shield) || (r.spendRage && !p.bloodlust) ||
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
    if (r.spendShield)
        s_shielded[d.group][d.index] = 0;
    if (r.spendRage)
        s_enraged[a.group][a.index] = 0;
    if (r.emptyShots)
        a.sMonInfo.numShots = 0;
    if (r.track) {
        s_blow.eater = &a;
        s_blow.prey = &d;
        s_blow.herd = d.numTroops;
        s_blow.passive = hit.teams[a.group].officer.traits[6];
        s_blow.shooting = hit.impact.ranged != 0;
    }
    if (r.redirect) {
        army* guard = resolveStack(hit.physical.guard.stack);
        if (guard && guard->numTroops > 0)
            applyHit(battle, *guard, r.transfer, r.absorbed);
    }
    if (r.cloud && resolveStack(hit.impact.target.stack) == &d)
        splash(&d, r.splash);
    if (hit.step == PhysicalReaction)
        applyReaction(hit, r, a, d);
}

static int hit(int part,const army* a,const army* d,int damage,int constant,bool ranged,bool simulated,bool indirect,bool& blocked)
{
    if (!advancedClasses() || !handles(onHit) || !onField(a) || !onField(d))
        return damage;
    const bool last=part==partFinish;
    combatManager& b=*gpCombatManager;
    army* victim=const_cast<army*>(d);
    army* source=const_cast<army*>(a);
    Hit e={0};
    HitResult r={damage};
    r.transfer=-1;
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
    e.first=d->group==COMBAT_ATTACKER && !d->index;
    e.acting=min(1,max(0,int(b.currControl)));
    e.constant=constant;
    e.damage=damage;
    e.blocked=blocked;
    const int shield=s_shielded[d->group][d->index], rage=s_enraged[a->group][a->index];
    e.shield=shield && shield==stackGeneration(*d);
    e.bloodlust=rage && rage==stackGeneration(*a);
    stackInfo(a,e.attacker);
    stackInfo(d,e.target);
    for (int side=0; side<2; ++side)
        sideInfo(side,e.sides[side]);
    int i;
    bool good=false, lots=false;
    army* guard=NULL;
    if (last) {
        e.block=commanderBlocks(d);
        guard=protector(d);
        e.guard=healthOf(guard);
        e.saver=!s_side[d->group].rescued;
    } else if (part==partStrike)
        e.luck=luckOf(a,d,lots,good);
    if (!emit(e,r))
        return damage;
    if (simulated)
        return r.damage;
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
    f.gold+=r.gold;
    f.experience+=r.experience;
    f.chance=r.chance ? r.chance : f.chance;
    for (i=0; i<7; ++i) {
        give(a->group,i,r.goods[i]);
        const hero* finder=b.Heroes[a->group];
        if (r.goods[i] && finder && unsigned(finder->playerOwner)<kNumPlayers) {
            const int place=finder->playerOwner*7+i;
            store(ScoutGoods,place,read(ScoutGoods,place)+r.goods[i]);
        }
    }
    hero* caster=b.Heroes[e.acting];
    // 12223
    if (caster && r.dealt)
        countCareer(caster->id,WeaponDamage,r.dealt);
    if (caster && r.mana)
        caster->mana=short(min(SHRT_MAX,int(caster->mana)+r.mana));
    TCreatureTypeTraits& t=victim->sMonInfo;
    t.attackSkill+=r.attack;
    t.defenseSkill+=r.defense;
    t.speed+=r.speed;
    if (r.burn)
        burnStack(*victim,r.burn);
    s_blow.drained=r.drain>INT_MAX-s_blow.drained ? INT_MAX : s_blow.drained+r.drain;
    if (r.hardened)
        s_side[d->group].hardened=false;
    if (r.shield)
        s_shielded[d->group][d->index]=0;
    if (r.bloodlust)
        s_enraged[a->group][a->index]=0;
    if (last) {
        if (r.spent && source==officerStack(source->group))
            source->sMonInfo.numShots=0;
        if (guard && guard->numTroops>0 && r.transfer>=0) {
            if (r.saved)
                s_side[guard->group].rescued=true;
            applyHit(b,*guard,r.transfer,r.absorbed);
        }
        if (r.cloud)
            splash(d,r.splash);
    } else if (part==partWeigh && soulEater(a)) {
        s_blow.eater=a;
        s_blow.prey=d;
        s_blow.herd=d->numTroops;
        s_blow.passive=e.sides[a->group].officer.traits[6];
        s_blow.shooting=ranged;
    }
    blocked=r.blocked!=0;
    return r.damage;
}

int weighHit(const army* a,const army* d,int damage,int constant,bool ranged,bool simulated)
{
    bool blocked=false;
    return simulated && !(advancedClasses() && onField(a) && onField(d) && matters(a,d,ranged)) ? damage :
        hit(partWeigh,a,d,damage,constant,ranged,simulated,false,blocked);
}

int strikeHit(const army* a,const army* d,int damage,bool ranged,bool indirect,bool last,bool& blocked)
{
    return hit(last ? partFinish : partStrike,a,d,damage,damage,ranged,false,indirect,blocked);
}

// 12223 has no filter: during a blow or shot of the acting stack its hero's table
// also counts what a stare, a thunderbolt, acid, a Fire Shield, a moat or a tower
// takes, whoever suffers it.
void countDamage(const army& target,int damage)
{
    const combatManager& b=*gpCombatManager;
    if (!advancedClasses() || !handles(onHit) || (b.giNextAction!=COMBAT_ACTION_ARMY_MELEE_ATTACK &&
        b.giNextAction!=COMBAT_ACTION_ARMY_SHOOT_ATTACK) || unsigned(b.currControl)>1)
        return;
    const hero* h=b.Heroes[b.currControl];
    if (h && damage>0)
        countCareer(h->id,WeaponDamage,min(damage,healthOf(&target)));
}

static bool helpless(const army* a)
{
    return a->get_spell_time(eSpellBlind)>0 || a->get_spell_time(eSpellStoneGaze)>0 || a->get_spell_time(eSpellParalyze)>0;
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
    out.wall = target.get_spell_time(eSpellFireWall);
    out.shocked = target.get_spell_time(eSpellChainLightning) > 0;
    const int hex = hit.battle.hex;
    snapshotStack(out.aim, combatManager::ValidHex(hex) ? battle.cell[hex].get_army() : NULL);
    const hero* h = battle.Heroes[side];
    if (h && unsigned(h->id) < kNumHeroes) {
        spellPower(h, side, out.power);
        out.upgrade = min(1000, max(0, careerValue(h->id, SpellUpgrade + hit.spell)));
        out.arrowUpgrade = min(1000, max(0, careerValue(h->id, SpellUpgrade + eSpellMagicBolt)));
    }
}

static bool statChange(int current, int delta)
{
    const __int64 value = __int64(current) + delta;
    return !delta || (value >= 0 && value <= INT_MAX);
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
        (r.stride && (!actor || (actor == &target && r.speed) || !statChange(source.speed, r.stride))) ||
        !statChange(target.sMonInfo.speed, r.speed) || !statChange(target.sMonInfo.defenseSkill, r.defense) ||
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
            setCareerValue(h->id, ResistanceBonus, careerValue(h->id, ResistanceBonus) + 1);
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

static army* anyStack(int side)
{
    combatManager& b=*gpCombatManager;
    army* found[kSlots];
    int n=0;
    for (int i=0; i<b.numArmies[side]; ++i) {
        army& a=b.Armies[side][i];
        if (a.numTroops>0 && a.armyType!=eCreatureArrowTower && !helpless(&a))
            found[n++]=&a;
    }
    return n ? found[SRandom(0,n-1)] : NULL;
}

// A child owns its aim, victims and drain. Keep the order-level effects
// (including a Soul Eater's last victim) when returning to the parent.
void followStrike(army& source, army& target, bool shot)
{
    army* next = shot ? anyStack(target.group) : &target;
    if (!next || next == &source || next->numTroops <= 0 || source.numTroops <= 0)
        return;
    if (!shot)
        s_blow.fresh = false;
    const Blow parent = s_blow;
    if (shot)
        source.shootAt(next);
    else
        source.strikeBack(next);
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
    if (!advancedClasses() || !handles(onHitStart) || !onField(a))
        return;
    s_blow.actor=a;
    s_blow.order=action==COMBAT_ACTION_CAST_SPELL ? orderNone : orderOf(action);
    const bool strikes=s_blow.order==orderAttack || s_blow.order==orderShoot;
    army* target=strikes && combatManager::ValidHex(targetHex) ? b.cell[targetHex].get_army() : NULL;
    s_blow.goal=target;
    s_blow.impact=targetHex;
    s_blow.answers=target && target->retaliationCount>0;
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
        strncpy(e.spell,akSpellTraits[eSpellHypnotize].m_name,sizeof(e.spell)-1);
        if (commander(target->armyType))
            s_blow.rival=target;
    }
    army* helped=s_blow.order==orderCast && combatManager::ValidHex(targetHex) ? b.cell[targetHex].get_army() : NULL;
    if (helped) {
        e.aimed=1;
        stackInfo(helped,e.target);
    }
    sideInfo(a->group,e.side);
    // The Lancer alone checks for placement before measuring the move (38030).
    if (!b.InPlacementPhase && (s_blow.order==orderMove || s_blow.order==orderAttack) && combatManager::ValidHex(targetHex))
        e.distance=stride(a->gridIndex,targetHex);
    if (!emit(e,r))
        return;
    s_blow.strikes=r.strikes;
    if (!e.quick && a->armyType==eCreatureBallista && s_blow.order==orderShoot)
        s_blow.strikes+=extraBallistaShots(b.Heroes[a->group]);
    if (helped && r.resurrect)
        helped->numTroops=min(int(helped->origNumTroops),int(helped->numTroops)+r.resurrect);
    if (r.teach)
        officerLearns(a->group);
    HitForce& f=s_side[a->group];
    f.distance=max(0,f.distance+r.distance);
    if (r.charmLimit && b.Heroes[a->group])
        setCareerValue(b.Heroes[a->group]->id,CharmLimit,r.charmLimit);
    if (r.charm && target) {
        target->SetSpellInfluence(eSpellHypnotize,2,eMasteryExpert,NULL);
        note(r.note);
        sound("hypnotiz.wav");
        picture(eSpellEffectHypnotize,target);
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

// A permanent skeleton stack must have an original army slot. An illusion
// or a summoned creature does not go home with the hero.
static int roomForBones(const army& a)
{
    if (a.numTroops<1 || unsigned(a.origPos)>=7 || a.Is(creatureSummoned|creatureClone) ||
        (a.armyType!=eCreatureSkeleton && a.armyType!=eCreatureSkeletonWarrior))
        return 0;
    return INT_MAX-max(a.numTroops,a.origNumTroops);
}

// 12670 the poison of a commander, once after its attack or answer.
static void venom(combatManager& b)
{
    army* a=s_after.actor;
    army* d=s_after.goal;
    if (!onField(a) || !onField(d) || (s_after.order!=orderAttack && s_after.order!=orderShoot))
        return;
    const bool attack=commanderPoison(a) && SRandom(0,99)<50;
    const bool answer=s_after.order==orderAttack && commanderPoison(d) && s_after.answers && d->numTroops>0 &&
        !a->Is(creatureFreeAttack) && SRandom(0,99)<50;
    if (attack && d->Is(creatureAlive) && d->numTroops>0)
        castAs(*b.get_current_army(),eSpellPoison,d->gridIndex,eMasteryBasic,3,true);
    if (answer && a->Is(creatureAlive) && a->numTroops>0)
        castAs(*b.get_current_army(),eSpellPoison,a->gridIndex,eMasteryBasic,3,true);
}

// A General rallies surviving allies when the next stack takes its turn.
static void cheer(combatManager& b)
{
    if (!s_after.victor || s_after.victor->numTroops<1)
        return;
    const int own=s_after.victor->group;
    for (int i=0; i<b.numArmies[own]; ++i) {
        army& mate=b.Armies[own][i];
        if (mate.numTroops<1 || (mate.armyType>=eCreatureCatapult && mate.armyType<=eCreatureArrowTower))
            continue;
        mate.sMonInfo.attackSkill+=4;
        mate.sMonInfo.defenseSkill+=4;
        ++mate.sMonInfo.speed;
    }
    sound("Heroism.wav");
    note(s_after.victory);
}

void closeAction(combatManager& b)
{
    venom(b);
    cheer(b);
    memset(&s_after,0,sizeof(s_after));
}

void endAction(combatManager& b,army* a)
{
    memset(&s_after,0,sizeof(s_after));
    if (!advancedClasses() || !onField(a) || b.InPlacementPhase || s_blow.actor!=a)
        return;
    s_after.actor=a;
    s_after.goal=s_blow.goal;
    s_after.order=s_blow.order;
    s_after.answers=s_blow.answers;
    if (!handles(onHitOver))
        return;
    HitOver e={0};
    HitOverResult r={0};
    int i;
    e.action=s_blow.order;
    e.visible=visible();
    int origin=-1;
    if (onField(s_blow.prey) && onField(s_blow.eater) && s_blow.eater->numTroops>0 &&
        s_blow.eater==officerStack(s_blow.eater->group)) {
        origin=s_blow.eater->group;
        e.shooting=s_blow.shooting;
        e.before=s_blow.herd;
        e.after=max(0,int(s_blow.prey->numTroops));
        e.passive=s_blow.passive;
        for (i=0; i<8 && i<b.numArmies[origin]; ++i) {
            const army& stack=b.Armies[origin][i];
            e.bones[i].unit=stack.armyType;
            e.bones[i].room=roomForBones(stack);
        }
    }
    e.trophy=s_blow.rival && s_blow.rival->numTroops<=0;
    stackInfo(a,e.acting);
    sideInfo(a->group,e.side);
    HitForce& f=s_side[a->group];
    e.ready=f.repeatRound!=roundNow()+2;
    memset(&s_blow,0,sizeof(s_blow));
    if (!emit(e,r))
        return;
    // CheckWin can dismiss every stack before closeAction. Credit the
    // killing blow here so the living troops return to the hero's army.
    if (r.raised>0 && origin>=0 && unsigned(r.slot)<8 && r.slot<b.numArmies[origin]) {
        army& bones=b.Armies[origin][r.slot];
        if (r.raised<=roomForBones(bones)) {
            bones.numTroops+=r.raised;
            bones.origNumTroops+=r.raised;
            sound("ANIMDEAD.wav");
            picture(eSpellEffectAnimateDead,&bones);
            note(r.note);
        }
    }
    if (r.cheer) {
        s_after.victor=a;
        strcpy(s_after.victory,r.victory);
    }
    if (r.fear)
        for (i=0; i<b.numArmies[1-a->group]; ++i) {
            army& foe=b.Armies[1-a->group][i];
            if (foe.numTroops<1 || between(&foe,a)>2)
                continue;
            sound("Fear.wav");
            picture(eSpellEffectFear,&foe);
            foe.sMonInfo.attributes|=creatureDone|creatureDefending;
            foe.retaliationCount=0;
        }
    if (r.again && a->numTroops>0) {
        f.repeatRound=roundNow()+2;
        a->sMonInfo.attributes&=~creatureDone;
    }
}

// A new round, with 0 for the time before the first one.
// What the Brute and the Paladin have earned, if the commander still lives.
void finishHits(hero* who,int side,bool alive)
{
    HitForce& f=s_side[side];
    HitPay& pay=s_pay[side];
    memset(&pay,0,sizeof(pay));
    if (advancedClasses() && alive && who) {
        pay.who=who;
        pay.gold=f.gold;
        pay.experience=f.experience;
    }
    f.gold=f.experience=0;
}

// Lines 10876 and 11007, the gold of both sides and then the experience. A hero who has
// fled has no owner any more, and his gold goes to the player whose turn it is.
void payHits()
{
    for (int kind=0; kind<2; ++kind)
        for (int side=0; side<2; ++side) {
            const HitPay& pay=s_pay[side];
            HitPrize e={kind ? 0 : pay.gold,kind ? pay.experience : 0};
            HitPrizeResult r={{0}};
            if (!pay.who || (!e.gold && !e.experience) || !emit(e,r))
                continue;
            const int owner=pay.who->playerOwner;
            // Lines 10896 and 11026: only for the player whose turn it is.
            if (owner==giCurPlayer && gpGame->IsLocalHuman(owner))
                NormalDialog(kind ? r.experience : r.gold,NORMAL_DIALOG_DEFAULT);
            if (kind)
                pay.who->GiveExperience(e.experience,true,false);
            else {
                if (owner<0)
                    gpGame->player[giCurPlayer].resources[GOLD]+=e.gold;
                else
                    pay.who->GiveResource(GOLD,e.gold);
                countCareer(pay.who->id,BruteGold,e.gold);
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
    if ((spell!=eSpellShield && spell!=eSpellBloodLust) || !advancedClasses())
        return;
    const int generation=stackGeneration(stack);
    if (!generation)
        return;
    int& mark=spell==eSpellShield ? s_shielded[stack.group][stack.index] : s_enraged[stack.group][stack.index];
    mark=applied && s_cast && s_cast->m_spell==spell && s_cast->m_target==generation ? generation : 0;
}

// 19139 the towers and the moat gain from the efficiency of the machines.
int siegeStrength(const hero* defender,int damage)
{
    const BattleTrainingResult* field=advancedClasses() ? fieldBonuses(defender) : NULL;
    if (!field || !field->efficiency)
        return damage;
    int more=int(__int64(damage)*field->efficiency/100);
    return more>0 ? more : damage;
}
}
