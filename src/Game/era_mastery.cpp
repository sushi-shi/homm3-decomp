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
#include "era_actions.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "spelleffect_type.h"
#include "era_arcana.h"
#include "era_career.h"
#include "era_hits.h"
#include "era_strikes.h"
#include "era_damage.h"
#include "era_mastery.h"
#include "era_magic.h"
#include "era_officers.h"
#include "era_relics.h"
#include "hexcell.h"
#include "path.h"
#include "soundmgr.h"
#include "bridge.h"
#include "battle_turns.h"
#include "state.h"

#include <limits.h>
#include <memory>
#include <string.h>

namespace Era {

enum { kSlots=combatManager::MAX_COMBAT_ARMIES+1, kStacks=2*kSlots };

static BattleMastery& masteryState()
{
    return BattleStorage::turns().mastery;
}

static int side(int number) { return number/kSlots; }

static army* stackAt(int number)
{
    combatManager& b=*gpCombatManager;
    return unsigned(number)<kStacks && number%kSlots<b.numArmies[side(number)] ?
        &b.Armies[side(number)][number%kSlots] : NULL;
}

static int numberOf(const army* a)
{
    return a && unsigned(a->group)<2 && unsigned(a->index)<kSlots ? a->group*kSlots+a->index : -1;
}

static MasterStack* slot(const army* a)
{
    const int number=numberOf(a);
    return number<0 || !gpCombatManager || &gpCombatManager->Armies[a->group][a->index]!=a ? NULL : &masteryState().stack[number];
}

static bool active(const army* a,int spell)
{
    return a && a->spellInfluence[spell]!=0;
}

static int whole(__int64 n)
{
    return n<0 ? 0 : n>INT_MAX ? INT_MAX : int(n);
}

static int lifeOf(const army* a)
{
    if (!a || a->numTroops<1 || a->sMonInfo.hitPoints<1)
        return 0;
    return whole(__int64(a->numTroops)*a->sMonInfo.hitPoints-a->residualDamage);
}

static int increase(int n,int amount)
{
    return n>INT_MAX-amount ? INT_MAX : n+amount;
}

static army* standing(combatManager& b,int hex)
{
    army* a=combatManager::ValidHex(hex) ? b.cell[hex].get_army() : NULL;
    return a && a->numTroops>0 ? a : NULL;
}

static int obstacles(combatManager& b,int hex)
{
    return b.cell[hex].attributes&0x3F;
}

static void give(army* a,int spell,int turns,int rank)
{
    a->SetSpellInfluence(SpellID(spell),turns,TSkillMastery(rank),NULL);
}

// A replacement can arrive before an order finishes. Drop the old
// generation's observations as well as its marks and applied modifiers.
void masterStack(const army& a)
{
    MasterStack* m=slot(&a);
    if (!m)
        return;
    memset(m,0,sizeof(*m));
    MasterOrder& order=masteryState().order;
    const int number=numberOf(&a);
    order.affected[number]=false;
    order.previousHex[number]=order.before[number]=order.removed[number]=0;
    if (order.actor==number)
        order.actor=-1;
    if (order.donor==number)
        order.donor=-1;
}

void clearMastery()
{
    BattleMastery& state=masteryState();
    memset(&state,0,sizeof(state));
}

void masterOver()
{
    clearMastery();
}

int masterMines()
{
    return masteryState().mines;
}

void spendMine()
{
    if (masteryState().mines>0)
        --masteryState().mines;
}

void incinerate(int damage)
{
    masteryState().incinerate=damage;
}

void burnStack(army& a,int damage)
{
    MasterStack* m=slot(&a);
    if (m)
        m->burn=increase(m->burn,damage);
}

int trapHex()
{
    return masteryState().trap-1;
}

void burnDamage(army& a,int damage)
{
    a.Damage(min(damage,lifeOf(&a)));
    if (a.numTroops<=0) {
        a.sMonInfo.attributes|=creatureRedColoring|creatureSacrificed|creatureClone;
        a.Damage(1);
    }
}

// A real application is distinct from a resisted cast, another caster's
// spell and a pre-existing effect with a matching duration.
void masterApplied(army& a,int spell,const hero* caster)
{
    if (!caster || !slot(&a))
        return;
    MasterOrder& order=masteryState().order;
    if (order.pending && order.spell==spell && caster==gpCombatManager->Heroes[order.side])
        order.affected[numberOf(&a)]=true;
}

static int adjust(int value,int amount,int minimum)
{
    return max(minimum,whole(__int64(value)+amount));
}

static void withdraw(army& a,MasterStack& m,int spell)
{
    TCreatureTypeTraits& t=a.sMonInfo;
    if (m.defense.amount && (spell<0 || spell==m.defense.spell)) {
        t.defenseSkill=adjust(t.defenseSkill,-m.defense.amount,0);
        m.defense.amount=0;
    }
    if (m.attack.amount && (spell<0 || spell==m.attack.spell)) {
        t.attackSkill=adjust(t.attackSkill,-m.attack.amount,0);
        m.attack.amount=0;
    }
    if (m.speed.amount && (spell<0 || spell==m.speed.spell)) {
        t.speed=adjust(t.speed,-m.speed.amount,1);
        m.speed.amount=0;
    }
}

void masterCanceled(army& a,int spell)
{
    MasterStack* m=slot(&a);
    if (!m || unsigned(spell)>=kNumSpellsAndCreatureEffects)
        return;
    MasterOrder& order=masteryState().order;
    withdraw(a,*m,spell);
    if (m->marks.expire && spell==m->marks.expire)
        m->marks.value[spell]=0;
    if (order.pending && spell==order.spell)
        order.affected[numberOf(&a)]=false;
    if (order.removal && spell==order.removal && unsigned(a.spell_level[spell])<=eMasteryExpert) {
        int& previous=order.removed[numberOf(&a)];
        previous=max(previous,1+int(a.spell_level[spell]));
    }
}

// The engine recalculates morale after every action and when inspecting a
// stack. Include the same round modifier on each calculation.
int masterMorale(const army& a)
{
    if (!slot(&a) || !a.Is(creatureAlive) || a.numTroops<1)
        return 0;
    BattleMastery& state=masteryState();
    return state.team[a.group].alliedMorale+state.team[1-a.group].enemyMorale;
}

// A boost changes the current recipients of a cast, or one stack
// entering a wall's aura. Reversals use the applied amount.
static bool spellBonus(combatManager& b, int spell, int expertEffect, const army* stack, CastBonus& bonus)
{
    BattleMastery& state=masteryState();
    Listener listener;
    for (bool more=firstListener(onBattleCast,listener); more; more=nextListener(listener)) {
        CastDelivery call(CastBoost,b);
        BattleCast& e=call.input;
        const hero* source=stack ? NULL : b.Heroes[state.order.side];
        snapshotCast(e.cast,source,spell,source ? source->GetPrimarySkill(ePriSkillPower) : 0,0);
        if (source)
            e.cast.effect[eMasteryExpert]=expertEffect;
        e.hex=stack ? stack->gridIndex : state.order.hex;
        snapshotStack(e.subject,stack);
        if (stack) {
            e.health=stack->origHitPoints;
            e.tier=stack->sMonInfo.level;
        }
        if (!call.send(listener))
            continue;
        const CastBonus& change=call.result.bonus;
        const bool stats=change.attack || change.defense || change.speed;
        const bool wall=change.health || change.damage;
        if ((stack ? (stats || change.morale) : wall) ||
            (stats && change.morale)) {
            rejectRequest(listener,"incompatible temporary spell bonus");
            continue;
        }
        if (wall || stats || change.morale) {
            bonus=change;
            return true;
        }
    }
    return false;
}

static bool trapSite(combatManager& b,int hex)
{
    return combatManager::ValidHex(hex) && !combatManager::InInvisibleColumn(hex) &&
        !obstacles(b,hex) && !b.cell[hex].HasArmy() && !b.cell[hex].iBodiesInHex;
}

static bool placeTrap(combatManager& b,army* by,int spell,int hex,int rank,int power,bool draw)
{
    if (!by || by->numTroops<1 || !trapSite(b,hex))
        return false;
    BattleMastery& state=masteryState();
    const int quick=gConfig.QuickCombat;
    if (!draw)
        gConfig.QuickCombat=1;
    const int previous=state.trap;
    state.trap=hex+1;
    castAs(*by,spell,hex,rank,power,false);
    state.trap=previous;
    gConfig.QuickCombat=quick;
    return true;
}

bool layTrap(combatManager& b,army* by,int spell,int hex,bool draw)
{
    return placeTrap(b,by,spell,hex,eMasteryExpert,3,draw);
}

static bool byWall(combatManager& b,int hex)
{
    for (int dir=0; dir<COMBAT_DIRECTION_COUNT; ++dir) {
        const int next=GetAdjacentCellIndexNoArmy(hex,ECombatDirection(dir));
        if (!combatManager::ValidHex(next) || !(b.cell[next].attributes&hexcell::IS_STONEWALL))
            continue;
        const int id=b.cell[next].obstacleIndex;
        if (unsigned(id)<b.Obstacles.size()) {
            const int anchor=b.Obstacles[id].grid_index;
            if (combatManager::ValidHex(anchor) && masteryState().wall[anchor]==id+1)
                return true;
        }
    }
    return false;
}

// Only a wall newly created by this order, with this anchor and owner,
// can be registered. A neighboring hex can belong to any of its segments.
static int createdWall(combatManager& b,const MasterOrder& order)
{
    const int hex=order.hex;
    if (!combatManager::ValidHex(hex) || !(b.cell[hex].attributes&hexcell::IS_STONEWALL))
        return -1;
    const int id=b.cell[hex].obstacleIndex;
    return id>=order.obstacles && unsigned(id)<b.Obstacles.size() &&
        b.Obstacles[id].owner==order.side && b.Obstacles[id].grid_index==hex ? id : -1;
}

static bool canReturn(combatManager& b,const army* donor,int own)
{
    return donor && donor->group==own && donor->Is(creatureSacrificed) && unitAvailable(donor->armyType) &&
        combatManager::ValidHex(donor->gridIndex) && !b.cell[donor->gridIndex].HasArmy() &&
        b.numArmies[own]<combatManager::MAX_COMBAT_ARMIES;
}

struct EffectPacket {
    BattleEffects input;
    BattleEffectsResult result;
};

// One input per batch. A resumed listener sees the result of earlier
// commands, including cancellations, deaths and newly occupied hexes.
static void snapshotMembers(combatManager& b,BattleEffects& e,BattleEffectsResult& r)
{
    const BattleMastery& state=masteryState();
    for (int i=0; i<kStacks; ++i) {
        EffectMember& m=e.members[i];
        const army* a=stackAt(i);
        snapshotActor(m.actor,a);
        if (!m.actor.stack.generation || !a)
            continue;
        snapshotEffects(m.spells,*a);
        const MasterStack& s=state.stack[i];
        r.marks[i]=s.marks;
        m.originalHealth=a->origHitPoints;
        m.boosted=s.attack.amount || s.defense.amount || s.speed.amount;
        m.wide=a->Is(creatureDoubleWide);
        m.second=a->get_second_grid_index();
        m.previousHex=state.order.previousHex[i];
        m.affected=state.order.affected[i];
        m.before=state.order.before[i];
        m.removed=state.order.removed[i];
        m.fortified=s.wallHealth || s.wallDamage;
        m.nearWall=state.walls && standing(b,a->gridIndex)==a &&
            (byWall(b,a->gridIndex) || (m.wide && combatManager::ValidHex(m.second) && byWall(b,m.second)));
    }
}

static void snapshotBoard(combatManager& b,EffectPacket& data,int phase,int step,
                          int actor,int spell,int expertEffect,bool returned)
{
    memset(&data,0,sizeof(data));
    BattleEffects& e=data.input;
    BattleEffectsResult& r=data.result;
    const BattleMastery& state=masteryState();
    const MasterOrder& order=state.order;
    const bool action=phase==EffectPhaseOrder || phase==EffectPhaseResolve;
    snapshotBattle(e.battle,b);
    e.phase=phase;
    e.step=step;
    e.fire=state.incinerate;
    e.returned=returned;
    e.actor=action ? order.actor : actor;
    e.side=action ? order.side : actor>=0 ? side(actor) : max(0,e.battle.controller);
    e.aim=e.donor=-1;
    if (action) {
        e.battle.hex=order.hex;
        e.order=order.order;
        e.pending=order.pending;
        spell=order.spell;
        e.life=order.life;
        e.aim=numberOf(standing(b,order.hex));
        e.donor=order.donor;
        const army* donor=stackAt(e.donor);
        e.returnable=canReturn(b,donor,e.side);
        e.bodies=combatManager::ValidHex(order.hex) && !b.cell[order.hex].HasArmy() &&
            b.cell[order.hex].iBodiesInHex>0;
        e.wall=createdWall(b,order)>=0;
    }
    if (unsigned(spell)<kNumSpells) {
        const hero* h=b.Heroes[e.side];
        snapshotCast(e.cast,h,spell,h ? h->GetPrimarySkill(ePriSkillPower) : 0,0);
        if (phase==EffectPhaseResolve)
            e.expert=expertEffect;
        e.schools=akSpellTraits[spell].m_school&eSchoolAll;
    } else {
        e.cast.hero=e.cast.spellSpecialty=e.cast.messenger=e.cast.elemental=e.cast.greater=-1;
    }
    r.probe=state.probe;
    for (int team=0; team<2; ++team) {
        snapshotDamageTeam(e.teams[team],team,&b);
        r.history[team]=state.team[team].history;
    }
    snapshotMembers(b,e,r);
    for (int hex=0; hex<COMBAT_GRID_CELLS; ++hex) {
        EffectCell& cell=e.hexes[hex];
        cell.open=trapSite(b,hex);
        for (int dir=0; dir<COMBAT_DIRECTION_COUNT; ++dir)
            cell.adjacent[dir]=GetAdjacentCellIndexNoArmy(hex,ECombatDirection(dir));
    }
}

static bool influence(int id)
{
    return id>=eSpellFirstCombatSpell && id<kNumSpellsAndCreatureEffects &&
        ((akSpellTraits[id].m_flags&SPELL_FLAG_DURATION) || id==eSpellParalyze);
}

static bool validReturn(combatManager& b,const BattleEffects& e,const EffectReturn& a)
{
    if (!a.count) {
        static const EffectReturn empty={0};
        return memcmp(&a,&empty,sizeof(a))==0;
    }
    if (e.phase!=EffectPhaseResolve || !e.pending || !e.returnable || e.returned || e.donor<0 ||
        !canReturn(b,resolveStack(e.members[e.donor].actor.stack),e.side) ||
        !a.health.times || !a.health.divisor || !a.damage.divisor)
        return false;
    for (int i=0; i<2; ++i) {
        const HitCast& gift=a.spells[i];
        // A sacrificed stack can carry the spell that consumed it as
        // a marker. Ordinary influences must have a duration.
        if (!gift.turns ? gift.spell || gift.rank :
            !influence(gift.spell) && !(gift.spell==eSpellSacrifice && gift.spell==e.cast.spell))
            return false;
    }
    return true;
}

static bool validCommand(combatManager& b,const BattleEffects& e,const EffectCommand& c)
{
    const EffectMember& m=e.members[c.target];
    const army* a=resolveStack(m.actor.stack);
    if (!a || !slot(a) || c.visual>=kNumSpellEffects || !validSample(c.sound,sizeof(c.sound)))
        return false;
    if (c.spell && c.spell<eSpellFirstCombatSpell)
        return false;
    switch (c.op) {
    case EffectOpInfluence:
        return influence(c.spell) && c.value<=1000;
    case EffectOpDuration:
        return c.spell && c.value && a->spellInfluence[c.spell]>=c.value;
    case EffectOpCancel:
        return c.spell && active(a,c.spell);
    case EffectOpHeal:
        return a->numTroops>0 && a->origNumTroops>0 && a->sMonInfo.hitPoints>0;
    case EffectOpCount:
    case EffectOpGrow:
        return a->numTroops>0 && c.value>0;
    case EffectOpSpeed:
        return a->sMonInfo.speed<=INT_MAX-c.value;
    case EffectOpAttack:
        return a->sMonInfo.attackSkill<=INT_MAX-c.value;
    case EffectOpShots:
        return c.value<=a->sMonInfo.numShots;
    case EffectOpTrap:
        return (c.spell==eSpellQuicksand || c.spell==eSpellLandMine) && c.value<=1000 &&
            a->numTroops>0 && e.hexes[c.hex].open && trapSite(b,c.hex);
    case EffectOpBurn:
        return e.phase==EffectPhaseRound && c.spell && c.value<=e.fire && a->numTroops>0 &&
            a->spellInfluence[c.spell]>0;
    case EffectOpWithdraw:
        return m.boosted;
    case EffectOpBoost:
        return e.phase==EffectPhaseResolve && e.pending && m.affected && c.spell==e.cast.spell &&
            a->numTroops>0 && active(a,c.spell);
    case EffectOpFortify:
        return c.spell && c.spell<kNumSpells && m.nearWall && !m.fortified &&
            a->origHitPoints>0 && standing(b,a->gridIndex)==a;
    case EffectOpRelease:
        return !m.nearWall && m.fortified;
    }
    return false;
}

// Validate the complete plan before consuming any private cell or applying
// even the first command. A generation of zero never authorizes a write.
static bool validEffects(combatManager& b,const BattleEffects& e,const BattleEffectsResult& r)
{
    if ((r.resume && r.resume<=e.step) || r.massEffect>=kNumSpellEffects ||
        !validSample(r.massSound,sizeof(r.massSound)) || !validReturn(b,e,r.arrival) ||
        ((r.track || r.watch || r.removal || r.mines) && e.phase!=EffectPhaseOrder) ||
        ((r.track || r.mines) && (e.order!=COMBAT_ACTION_CAST_SPELL || e.cast.spell<eSpellFirstCombatSpell)) ||
        (r.wall && (e.phase!=EffectPhaseResolve || !e.pending || !e.wall || createdWall(b,masteryState().order)<0)) ||
        (r.morale && (e.phase!=EffectPhaseResolve || !e.pending)) ||
        ((r.resetMorale || r.clearFire) && e.phase!=EffectPhaseRound) ||
        (r.probe && (r.probe<eSpellFirstCombatSpell || r.probe>=kNumSpells)))
        return false;
    static const SpellMarks empty={{0}};
    int i;
    for (i=0; i<kStacks; ++i) {
        const BattleActor& a=e.members[i].actor;
        if (a.stack.generation ? !matchesActor(a,stackAt(i)) :
            memcmp(&r.marks[i],&empty,sizeof(empty))!=0)
            return false;
    }
    bool traps[COMBAT_GRID_CELLS]={false};
    bool boosted[kStacks]={false}, walls[kStacks]={false}, burned[kStacks]={false};
    bool mass=false;
    for (i=0; i<r.count; ++i) {
        const EffectCommand& c=r.commands[i];
        if (!validCommand(b,e,c))
            return false;
        if (c.op==EffectOpTrap) {
            if (traps[c.hex])
                return false;
            traps[c.hex]=true;
        } else if (c.op==EffectOpBoost) {
            if (boosted[c.target])
                return false;
            boosted[c.target]=true;
        } else if (c.op==EffectOpFortify || c.op==EffectOpRelease) {
            if (walls[c.target])
                return false;
            walls[c.target]=true;
        } else if (c.op==EffectOpBurn) {
            if (burned[c.target])
                return false;
            burned[c.target]=mass=true;
        }
    }
    return mass || (!r.massEffect && !r.massSound[0]);
}

static void rememberEffects(combatManager& b,const BattleEffects& e,const BattleEffectsResult& r)
{
    BattleMastery& state=masteryState();
    MasterOrder& order=state.order;
    int i;
    for (i=0; i<2; ++i)
        state.team[i].history=r.history[i];
    for (i=0; i<kStacks; ++i)
        if (e.members[i].actor.stack.generation)
            state.stack[i].marks=r.marks[i];
    state.probe=r.probe;
    if (r.clearFire)
        state.incinerate=0;
    state.mines=min(1000,increase(state.mines,r.mines));
    if (r.track)
        order.pending=true;
    if (r.watch) {
        for (i=0; i<kStacks; ++i)
            order.before[i]=e.members[i].spells.turns[r.watch];
    }
    if (r.removal)
        order.removal=r.removal;
    if (r.wall) {
        const int id=createdWall(b,order);
        if (!state.wall[order.hex])
            ++state.walls;
        state.wall[order.hex]=id+1;
    }
    if (r.resetMorale) {
        bool changed=false;
        for (i=0; i<2; ++i) {
            MasterSide& team=state.team[i];
            changed|=team.alliedMorale!=0 || team.enemyMorale!=0;
            team.alliedMorale=team.enemyMorale=0;
        }
        if (changed)
            b.UpdateArmyLuckAndMorale();
    }
}

static int boostStat(TimedStat& applied,int spell,int before,int delta,int minimum)
{
    const int after=adjust(before,delta,minimum);
    applied.spell=spell;
    applied.amount=after-before;
    return after;
}

static void boost(army& a,MasterStack& m,int spell,const CastBonus& bonus)
{
    TCreatureTypeTraits& t=a.sMonInfo;
    if (bonus.defense)
        t.defenseSkill=boostStat(m.defense,spell,t.defenseSkill,bonus.defense,0);
    if (bonus.attack)
        t.attackSkill=boostStat(m.attack,spell,t.attackSkill,bonus.attack,0);
    if (bonus.speed)
        t.speed=boostStat(m.speed,spell,t.speed,bonus.speed,1);
}

static bool fortification(combatManager& b,army& a,MasterStack& m,const EffectCommand& c)
{
    TCreatureTypeTraits& t=a.sMonInfo;
    if (c.op==EffectOpFortify) {
        BattleStack recipient;
        CastBonus bonus;
        if (!snapshotStack(recipient,&a) || !spellBonus(b,c.spell,0,&a,bonus) ||
            gpCombatManager!=&b || resolveStack(recipient)!=&a || slot(&a)!=&m || a.origHitPoints<1)
            return false;
        m.wallHealth=min(bonus.health,INT_MAX-a.origHitPoints);
        m.wallDamage=min(bonus.damage,INT_MAX-max(0,max(t.damageLowBound,t.damageHighBound)));
        a.origHitPoints+=m.wallHealth;
        t.damageLowBound+=m.wallDamage;
        t.damageHighBound+=m.wallDamage;
    } else {
        a.origHitPoints=max(1,a.origHitPoints-m.wallHealth);
        t.damageLowBound=max(0,t.damageLowBound-m.wallDamage);
        t.damageHighBound=max(0,t.damageHighBound-m.wallDamage);
        m.wallHealth=m.wallDamage=0;
    }
    return true;
}

static bool returnDonor(combatManager& b,const BattleEffects& e,const EffectReturn& r)
{
    army* donor=resolveStack(e.members[e.donor].actor.stack);
    if (!canReturn(b,donor,e.side))
        return false;
    army* a=b.AddArmy(ECombatSide(e.side),donor->armyType,r.count,donor->gridIndex,0,1);
    BattleStack recipient;
    if (!a || gpCombatManager!=&b || !snapshotStack(recipient,a))
        return false;
    TCreatureTypeTraits& t=a->sMonInfo;
    const __int64 health=__int64(t.hitPoints)*r.health.times/r.health.divisor;
    t.hitPoints=a->origHitPoints=min(INT_MAX/r.count,max(1,whole(health)));
    t.damageHighBound=whole(__int64(t.damageHighBound)*r.damage.times/r.damage.divisor);
    for (int i=0; i<2; ++i) {
        const HitCast& gift=r.spells[i];
        if (gift.turns && resolveStack(recipient)==a)
            give(a,gift.spell,gift.turns,gift.rank);
    }
    return true;
}

static bool executeEffects(combatManager& b,const BattleEffects& e,const BattleEffectsResult& r,
                           const BattleMemory& cells,bool& returned)
{
    rememberEffects(b,e,r);
    if (!cells.sameAttempt() || gpCombatManager!=&b)
        return false;
    bool needsBonus=r.morale!=BattleEffectsResultMoraleNone;
    int i;
    for (i=0; i<r.count; ++i)
        needsBonus|=r.commands[i].op==EffectOpBoost;
    CastBonus bonus={0};
    if (needsBonus && spellBonus(b,e.cast.spell,e.expert,NULL,bonus)) {
        if (!cells.sameAttempt() || gpCombatManager!=&b)
            return false;
        if (r.morale && bonus.morale) {
            MasterSide& team=masteryState().team[e.side];
            if (r.morale==BattleEffectsResultMoraleOwn)
                team.alliedMorale=bonus.morale;
            else
                team.enemyMorale=bonus.morale;
            b.UpdateArmyLuckAndMorale();
        }
    }
    // The animation mask has one fewer slot per side than the battlefield.
    bool shown[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES]={{false}};
    bool burned=false;
    for (i=0; i<r.count; ++i) {
        if (!cells.sameAttempt() || gpCombatManager!=&b)
            return false;
        const EffectCommand& c=r.commands[i];
        const BattleStack& target=e.members[c.target].actor.stack;
        army* a=resolveStack(target);
        // Earlier commands may have removed an occupant or its influence.
        if (!a || !validCommand(b,e,c))
            continue;
        MasterStack& m=masteryState().stack[c.target];
        switch (c.op) {
        case EffectOpInfluence:
            give(a,c.spell,c.value,c.rank);
            break;
        case EffectOpDuration:
            a->spellInfluence[c.spell]=c.value;
            break;
        case EffectOpCancel:
            a->CancelIndividualSpell(SpellID(c.spell));
            break;
        case EffectOpHeal:
            nourish(*a,a->numTroops,a->residualDamage,c.value);
            break;
        case EffectOpCount:
            a->numTroops=c.value;
            break;
        case EffectOpGrow:
            a->numTroops=a->origNumTroops=c.value;
            break;
        case EffectOpSpeed:
            a->sMonInfo.speed+=c.value;
            break;
        case EffectOpAttack:
            a->sMonInfo.attackSkill+=c.value;
            break;
        case EffectOpShots:
            a->sMonInfo.numShots=c.value;
            break;
        case EffectOpTrap:
            placeTrap(b,a,c.spell,c.hex,c.rank,c.value,true);
            break;
        case EffectOpBurn:
            if (a->index<combatManager::MAX_COMBAT_ARMIES)
                shown[a->group][a->index]=true;
            burned=true;
            burnImpact(*a,c.spell,c.value,m.burn);
            break;
        case EffectOpWithdraw:
            withdraw(*a,m,-1);
            break;
        case EffectOpBoost:
            boost(*a,m,c.spell,bonus);
            break;
        case EffectOpFortify:
        case EffectOpRelease:
            if (!fortification(b,*a,m,c))
                continue;
            break;
        }
        if (!cells.sameAttempt() || gpCombatManager!=&b)
            return false;
        if (resolveStack(target)!=a)
            continue;
        if (c.sound[0])
            hitSound(c.sound);
        if (c.visual)
            hitPicture(c.visual,a);
        if (c.op==EffectOpFortify || c.op==EffectOpRelease)
            a->adjust_hitpoints();
    }
    if (burned && !b.IsQuickCombat()) {
        if (r.massSound[0])
            launch_sample(r.massSound);
        if (r.massEffect) {
            b.ShowMassSpell(shown,r.massEffect,true);
            b.PowEffect(eSpellEffectNone,1);
        }
    }
    if (r.arrival.count && cells.sameAttempt() && gpCombatManager==&b)
        returned=returnDonor(b,e,r.arrival);
    return cells.sameAttempt() && gpCombatManager==&b;
}

static void battleEffects(combatManager& b,int phase,const army* actor=NULL,int spell=-1,int expertEffect=0)
{
    Listener who;
    if (gpCombatManager!=&b || !firstListener(onBattleEffects,who))
        return;
    BattleStack original;
    if (actor && !snapshotStack(original,actor))
        return;
    std::auto_ptr<EffectPacket> data(new EffectPacket);
    do {
        int step=0;
        bool returned=false;
        do {
            if (gpCombatManager!=&b || (actor && resolveStack(original)!=actor))
                return;
            snapshotBoard(b,*data,phase,step,numberOf(actor),spell,expertEffect,returned);
            BattleEffects& e=data->input;
            BattleEffectsResult& r=data->result;
            BattleMemory cells(who,e.left,e.right);
            if (!emitOne(who,e,r) || !cells.current() || gpCombatManager!=&b)
                break;
            if (!validEffects(b,e,r)) {
                rejectRequest(who,"invalid spell effects or changed battlefield");
                break;
            }
            if (!cells.prepare(r.left,r.right))
                break;
            cells.commit();
            if (!executeEffects(b,e,r,cells,returned))
                return;
            step=r.resume;
        } while (step);
    } while (nextListener(who));
}

void masterOrder(combatManager& b,army* actor,int order,int hex,int extra)
{
    if (b.InPlacementPhase || unsigned(b.currControl)>1 ||
        !(handles(onBattleEffects) || handles(onBattleDamage) || handles(onBattleEstimate)))
        return;
    MasterOrder& o=masteryState().order;
    memset(&o,0,sizeof(o));
    o.side=b.currControl;
    o.order=unsigned(order)<=COMBAT_ACTION_STACK_ABILITY ? order : COMBAT_ACTION_NONE;
    o.hex=hex;
    o.spell=order==COMBAT_ACTION_CAST_SPELL && unsigned(extra)<kNumSpells ? extra : -1;
    o.actor=numberOf(actor);
    o.donor=numberOf(standing(b,b.giNextActionGridIndex2));
    o.life=lifeOf(standing(b,hex));
    o.obstacles=int(b.Obstacles.size());
    for (int i=0; i<kStacks; ++i) {
        const army* a=stackAt(i);
        if (a)
            o.previousHex[i]=a->gridIndex;
    }
    battleEffects(b,EffectPhaseOrder);
}

void masterDone(combatManager& b,int expertEffect)
{
    if (b.InPlacementPhase)
        return;
    const unsigned attempt=BattleStorage::serial();
    battleEffects(b,EffectPhaseResolve,NULL,-1,expertEffect);
    if (gpCombatManager==&b && attempt==BattleStorage::serial()) {
        MasterOrder& o=masteryState().order;
        memset(&o,0,sizeof(o));
        o.actor=o.donor=o.spell=-1;
    }
}

void masterRound(combatManager& b)
{
    if (!b.InPlacementPhase)
        battleEffects(b,EffectPhaseRound);
}

void masterTurn(const army& actor)
{
    if (slot(&actor))
        battleEffects(*gpCombatManager,EffectPhaseTurn,&actor);
}

void elementalCalled(army* a,int spell)
{
    if (slot(a) && unsigned(spell)<kNumSpells)
        battleEffects(*gpCombatManager,EffectPhaseSummoned,a,spell);
}

void masterWallRemoved(combatManager& b,int index,int hex)
{
    if (!combatManager::ValidHex(hex) || index<0)
        return;
    BattleMastery& state=masteryState();
    if (state.wall[hex]!=index+1)
        return;
    state.wall[hex]=0;
    --state.walls;
    battleEffects(b,EffectPhaseTerrain);
}

// 25017. A wide stack can occupy two neighbors of the impact hex.
static void scatter(combatManager& b,const army* target,int damage)
{
    const int hex=impactHex(target);
    if (!combatManager::ValidHex(hex))
        return;
    bool hit=false, seen[kStacks]={false};
    for (int dir=0; dir<6; ++dir) {
        army* a=standing(b,GetAdjacentCellIndexNoArmy(hex,ECombatDirection(dir)));
        const int number=numberOf(a);
        if (number>=0 && a!=target && a->group==target->group && !seen[number]) {
            seen[number]=true;
            a->Damage(min(damage,lifeOf(a)));
            hit=true;
        }
    }
    // 25061 checks for rebirth only after all six hexes.
    if (hit) {
        b.PowEffect(eSpellEffectNone,1);
        b.checkRebirth();
    }
}

static void snapshotHistory(ReactionFacts& out)
{
    const BattleMastery& state=masteryState();
    out.controller=state.order.side;
    out.casting=state.order.order==COMBAT_ACTION_CAST_SPELL;
    out.casts[0]=state.team[0].history;
    out.casts[1]=state.team[1].history;
}

void snapshotWard(DamageContext& hit,const army& target)
{
    snapshotEffects(hit.physical.target,target);
    ReactionFacts& facts=hit.physical.reaction;
    snapshotHistory(facts);
    const MasterStack* stack=slot(&target);
    if (stack)
        facts.target=stack->marks;
}

// The original order and target need not be the current striker and victim.
void snapshotReaction(DamageContext& hit,const army& a,const army& d)
{
    const BattleMastery& state=masteryState();
    PhysicalFacts& p=hit.physical;
    p.order=state.order.order==COMBAT_ACTION_ARMY_MELEE_ATTACK ? 1 :
        state.order.order==COMBAT_ACTION_ARMY_SHOOT_ATTACK ? 2 : 0;
    if (hit.step!=PhysicalReaction || !slot(&a) || !slot(&d))
        return;
    combatManager& b=*gpCombatManager;
    ReactionFacts& facts=p.reaction;
    snapshotHistory(facts);
    facts.source=slot(&a)->marks;
    facts.target=slot(&d)->marks;
    facts.aimed=&d==standing(b,state.order.hex);
    const army* aim=victimOf();
    if (snapshotStack(facts.aim,aim) && slot(aim)) {
        facts.aimMarks=slot(aim)->marks;
        snapshotEffects(facts.aimSpells,*aim);
        snapshotFormation(facts.formation,*aim);
    }
    facts.probe=state.probe;
    if (facts.probe && facts.casts[a.group].battle[facts.probe] && active(&a,facts.probe))
        facts.vulnerable=b.SpellCastWorkChance(SpellID(facts.probe),a.group,&d,false,true,
                                               combatManager::eCasterCreature,true)>0;
}

static bool transferable(int source,int target,int delta,int amount)
{
    return source<=INT_MAX-amount && __int64(target)+delta>=amount;
}

bool validReaction(const DamageContext& hit,const PhysicalEffects& effect)
{
    const ReactionEffects& r=effect.reaction;
    static const ReactionEffects empty={0};
    if (!memcmp(&r,&empty,sizeof(empty)))
        return true;
    if (hit.step!=PhysicalReaction)
        return false;
    const ReactionFacts& p=hit.physical.reaction;
    const BattleActor& a=hit.impact.source;
    const BattleActor& d=hit.impact.target;
    if (!resolveStack(a.stack) || !resolveStack(d.stack) ||
        (!r.reflection.write && (r.reflection.value || r.reflectSpell)) ||
        r.sourceShown>=kNumSpellEffects || r.healingShown>=kNumSpellEffects ||
        (r.healingShown && !r.healing) || (r.healing && !r.leech) ||
        (r.leech && (!p.source.value[r.leech] || !a.hp || !d.hp || !p.aimed ||
                     r.healing>d.hp || r.healing>max(0,a.maximum-a.hp))) ||
        (r.consume[0] && !p.source.value[r.consume[0]]) || (r.consume[1] && !p.source.value[r.consume[1]]) ||
        (r.scatter && !p.source.value[r.scatter]) || (r.splash && !r.scatter) ||
        (r.reflection.write && (hit.impact.ranged || r.reflection.value<0 || r.reflection.value>d.hp)) ||
        bool(r.steal)!=bool(r.stolen) || !validSample(r.sound,sizeof(r.sound)))
        return false;
    if (r.summon) {
        const army* owner=resolveStack(p.aim);
        if (!owner || !p.aimMarks.value[r.summon] || p.aimSpells.turns[r.summon]<=0 ||
            !p.formation.room || !validArrival(*owner,r.arrival))
            return false;
    } else if (wantsArrival(r.arrival) || r.sound[0])
        return false;
    switch (r.steal) {
    case 1: return transferable(a.stack.attack,d.stack.attack,effect.attack,r.stolen);
    case 2: return transferable(a.stack.defense,d.stack.defense,effect.defense,r.stolen);
    case 3: return transferable(a.stack.speed,d.stack.speed,effect.speed,r.stolen);
    case 4: return transferable(a.low,d.low,0,r.stolen) && transferable(a.high,d.high,0,r.stolen);
    default: return !r.steal;
    }
}

void applyReaction(const DamageContext& hit,const PhysicalEffects& effect,army& source,army& target)
{
    if (!slot(&source) || !slot(&target))
        return;
    const ReactionEffects& r=effect.reaction;
    const BattleStack& aim=hit.physical.reaction.aim;
    MasterStack& from=*slot(&source);
    if (r.reflection.write) {
        from.physical=r.reflection.value;
        from.shield=aim.generation;
        from.reflectSpell=r.reflectSpell;
    }
    TCreatureTypeTraits& t=target.sMonInfo;
    TCreatureTypeTraits& u=source.sMonInfo;
    switch (r.steal) {
    case 1:
        t.attackSkill-=r.stolen;
        u.attackSkill+=r.stolen;
        break;
    case 2:
        t.defenseSkill-=r.stolen;
        u.defenseSkill+=r.stolen;
        break;
    case 3:
        t.speed-=r.stolen;
        u.speed+=r.stolen;
        break;
    case 4:
        t.damageLowBound-=r.stolen;
        t.damageHighBound-=r.stolen;
        u.damageLowBound+=r.stolen;
        u.damageHighBound+=r.stolen;
        break;
    }
    if (r.leech) {
        from.marks.value[r.leech]=0;
        if (r.healing) {
            nourish(source,source.numTroops,source.residualDamage,r.healing);
            hitPicture(r.healingShown,&source);
        }
    }
    if (r.consume[0])
        from.marks.value[r.consume[0]]=0;
    if (r.summon) {
        const army* owner=resolveStack(aim);
        if (owner && callReinforcement(*owner,r.arrival))
            hitSound(r.sound);
    }
    if (resolveStack(hit.impact.source.stack)!=&source || resolveStack(hit.impact.target.stack)!=&target)
        return;
    if (r.consume[1])
        from.marks.value[r.consume[1]]=0;
    if (r.scatter) {
        from.marks.value[r.scatter]=0;
        scatter(*gpCombatManager,&target,r.splash);
    }
}

// Read-only engine questions share the same history and resistance facts as
// real impacts. These hooks identify the spell queried by the game.
static bool activeSpell(const army* a,int spell,bool resistance=false)
{
    if (!handles(onBattleEstimate) || !gpCombatManager || !a || unsigned(a->group)>1 ||
        a->armyType==eCreatureNone || (!resistance && !slot(a)))
        return false;
    combatManager& b=*gpCombatManager;
    BattleEstimate e={{{0}}};
    BattleEstimateResult r={0};
    DamageContext& hit=e.hit;
    snapshotBattle(hit.battle,b);
    snapshotActor(hit.impact.target,a);
    hit.step=ActiveSpell;
    hit.spell=spell;
    snapshotWard(hit,*a);
    ReactionFacts& facts=hit.physical.reaction;
    if (resistance) {
        facts.probe=spell;
        facts.vulnerable=b.SpellCastWorkChance(SpellID(spell),1-a->group,a,false,true,
                                               combatManager::eCasterCreature,true)>0;
    }
    return estimateBattle(e,r) && r.applies;
}

bool masterSlayer(const army* a)
{
    return activeSpell(a,eSpellSlayer);
}

bool flameProof(const army* a)
{
    return activeSpell(a,eSpellFireShield,true);
}

int berserkReach(int mastery,int reach)
{
    if (!handles(onBattleEstimate) || unsigned(mastery)>eMasteryExpert)
        return reach;
    BattleEstimate e={{{0}}};
    BattleEstimateResult r={0};
    if (gpCombatManager)
        snapshotBattle(e.hit.battle,*gpCombatManager);
    e.hit.step=SpellRadius;
    e.hit.spell=eSpellBerserk;
    snapshotCast(e.cast,NULL,e.hit.spell,0,mastery);
    r.radius=min(2,max(0,reach));
    return estimateBattle(e,r) ? r.radius : reach;
}

int shieldBurn(const army* burned,int damage)
{
    const army* aim=victimOf();
    const MasterStack* from=slot(burned);
    if (!from || !slot(aim) || !from->shield || from->shield!=stackGeneration(*aim))
        return damage;
    const bool cast=from->reflectSpell && slot(aim)->marks.value[from->reflectSpell];
    return reflectImpact(*aim,*burned,damage,from->physical,cast);
}

// Only occupied stacks, bodies and actual terrain obstacles block a call.
static bool freeForSummon(combatManager& b, int hex)
{
    return b.ValidHex(hex) && !b.cell[hex].HasArmy() && !b.cell[hex].iBodiesInHex &&
           !obstacles(b,hex);
}

// A summon listener chooses a single legal landing from the supplied board.
bool officerCall(army& a,int spell)
{
    if (!gpCombatManager || !handles(onBattleCast) || unsigned(spell)>=kNumSpells)
        return false;
    combatManager& b=*gpCombatManager;
    const int own=b.currControl;
    if (unsigned(own)>1 || !b.Heroes[own])
        return false;
    Listener listener;
    for (bool more=firstListener(onBattleCast,listener); more; more=nextListener(listener)) {
        CastDelivery call(CastSummon,b);
        BattleCast& e=call.input;
        snapshotStack(e.subject,&a);
        const hero* h=b.Heroes[own];
        snapshotCast(e.cast,h,spell,h->GetPrimarySkill(ePriSkillPower),0);
        if (b.EventCell)
            e.cast.terrain=boostedSpellSchools(b.EventCell->get_special_magic_terrain())&15;
        e.hex=a.gridIndex;
        adventurer(h,e.leader);
        e.order.side=own;
        officerState(own,e.order.officer);
        int i;
        e.armies=b.numArmies[own];
        for (i=0; i<COMBAT_GRID_CELLS; ++i)
            e.vacant[i]=freeForSummon(b,i);
        if (!call.send(listener))
            continue;
        const BattleCastResult& r=call.result;
        bool valid=validSample(r.summonSound,sizeof(r.summonSound)) &&
            gpCombatManager==&b && resolveStack(e.subject)==&a && b.currControl==own && b.Heroes[own]==h;
        if (!r.quantity)
            valid=valid && r.creature==-1 && !r.locations && !r.summonSound[0];
        else
            valid=valid && r.locations==1 && !r.notice[0] && unitAvailable(r.creature) &&
                  b.numArmies[own]<combatManager::MAX_COMBAT_ARMIES && e.vacant[r.hexes[0]] &&
                  freeForSummon(b,r.hexes[0]);
        if (!valid) {
            rejectRequest(listener,"invalid creature, count or placement for a summon");
            continue;
        }
        if (!r.quantity) {
            if (!r.notice[0])
                continue;
            hitNote(r.notice);
            return false;
        }
        army* added=b.AddArmy(ECombatSide(own),TCreatureType(r.creature),r.quantity,r.hexes[0],0,1);
        if (!added)
            return false;
        added->sMonInfo.attributes|=creatureSummoned;
        elementalCalled(added,spell);
        if (r.summonSound[0])
            hitSound(r.summonSound);
        return true;
    }
    return false;
}
}
