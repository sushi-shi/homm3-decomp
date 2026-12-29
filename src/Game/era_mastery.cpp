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

#include <stdio.h>
#include <limits.h>
#include <string.h>

extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];

// The spells of a Master or Grandmaster of a magic school, "advanced classes
// skills.erm" 20245 to 25170. The script numbers the stacks of both sides from
// 0 to 41, and many of its rules mean only some of them.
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

// The rank of a school, 4 for a Master and 5 for a Grandmaster.
static int school(const hero* h,int skill)
{
    return h ? skillRank(h,skill) : 0;
}

static int skillOf(int spell)
{
    const int mask=akSpellTraits[spell].m_school;
    return mask&eSchoolFire ? eSecSkillSchoolOfFireMagic : mask&eSchoolAir ? eSecSkillSchoolOfAirMagic :
        mask&eSchoolWater ? eSecSkillSchoolOfWaterMagic : eSecSkillSchoolOfEarthMagic;
}

static int powerOf(const hero* h)
{
    return h ? h->GetPrimarySkill(ePriSkillPower) : 0;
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

static bool machine(const army* a)
{
    return a->armyType>=eCreatureCatapult && a->armyType<=eCreatureArrowTower;
}

static int obstacles(combatManager& b,int hex)
{
    return b.cell[hex].attributes&0x3F;
}

static void give(army* a,int spell,int turns,int rank)
{
    a->SetSpellInfluence(SpellID(spell),turns,TSkillMastery(rank),NULL);
}

static bool human(const hero* h)
{
    return h && unsigned(h->playerOwner)<kNumPlayers && gpGame->IsHuman(h->playerOwner);
}

// New occupants do not inherit the previous stack's wards or modifiers.
void masterStack(const army& a)
{
    if (!advancedClasses())
        return;
    MasterStack* m=slot(&a);
    if (!m)
        return;
    memset(m,0,sizeof(*m));
    MasterOrder& order=masteryState().order;
    const int number=numberOf(&a);
    order.affected[number]=order.blind[number]=false;
    if (order.rageStack==number)
        order.rageStack=-1;
    if (order.donor==number)
        order.donor=-1;
}

// MasterMemory from older saves is obsolete. All of these effects belong
// to one battle, including the first attempt before a replay.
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
    --masteryState().mines;
}

void incinerate(int damage)
{
    masteryState().incinerate=damage;
}

// Fire arrows make every later fire on this stack hotter.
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

// 20253 Berserk reaches one hex further only for an Expert.
int berserkReach(int mastery,int reach)
{
    return advancedClasses() ? mastery==eMasteryExpert : reach;
}

// 22892 and 32157. A lethal hit is followed by BM:F and one more BM:K
// so the body vanishes and even a Phoenix stays dead.
void burnDamage(army& a,int damage)
{
    a.Damage(min(damage,lifeOf(&a)));
    if (a.numTroops<=0) {
        a.sMonInfo.attributes|=creatureRedColoring|creatureSacrificed|creatureClone;
        a.Damage(1);
    }
}

// 22764 and 22869 whoever stands in the flames of a Fireball or an Inferno
// burns at the start of a round, with all that fire arrows have added.
static void burning(combatManager& b)
{
    BattleMastery& state=masteryState();
    const int fire=state.incinerate;
    state.incinerate=0;
    if (b.IsQuickCombat())
        return;
    army* found[kStacks];
    int n=0,i;
    for (i=0; i<kStacks; ++i) {
        army* a=stackAt(i);
        if (a && a->numTroops>0 && a->armyType!=eCreatureArrowTower && a->spellInfluence[eSpellSpontaneousCombustion]>0)
            found[n++]=a;
    }
    if (!n)
        return;
    // 22911 omits the last slot of each side from its forty-byte mask.
    bool shown[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES]={{false}};
    for (i=0; i<n; ++i) {
        army& a=*found[i];
        if (a.index<combatManager::MAX_COMBAT_ARMIES)
            shown[a.group][a.index]=true;
        burnImpact(a,fire,state.stack[numberOf(&a)].burn);
    }
    launch_sample("Fireblst.wav");
    b.ShowMassSpell(shown,eSpellEffectDeathRipple,true);
    b.PowEffect(eSpellEffectNone,1);
}

// The recipient is known when the engine actually applies an effect.
// A resisted cast, another caster's spell or a matching duration is insufficient.
void masterApplied(army& a,int spell,const hero* caster)
{
    if (!caster || !advancedClasses() || !slot(&a))
        return;
    BattleMastery& state=masteryState();
    if (state.order.pending!=spell || caster!=gpCombatManager->Heroes[state.order.side])
        return;
    state.order.affected[numberOf(&a)]=true;
}

static void withdraw(army& a,MasterStack& m,int spell)
{
    TCreatureTypeTraits& t=a.sMonInfo;
    if (m.stone && (spell<0 || spell==eSpellToughSkin)) {
        t.defenseSkill=max(0,t.defenseSkill-m.stone);
        m.stone=0;
    }
    if (m.rage && (spell<0 || spell==eSpellBloodLust)) {
        t.attackSkill=max(0,t.attackSkill-m.rage);
        m.rage=0;
    }
    if (m.pace && (spell<0 || spell==(m.pace>0 ? eSpellTailWind : eSpellMuckAndMire))) {
        t.speed=max(1,t.speed-m.pace);
        m.pace=0;
    }
}

void masterCanceled(army& a,int spell)
{
    if (!advancedClasses())
        return;
    BattleMastery& state=masteryState();
    MasterStack* m=slot(&a);
    if (!m)
        return;
    withdraw(a,*m,spell);
    if (spell==eSpellWeakness)
        m->weakness=0;
    if (spell==state.order.pending)
        state.order.affected[numberOf(&a)]=false;
    if (spell==eSpellBlind && a.spell_level[spell]==eMasteryExpert &&
        state.order.order==COMBAT_ACTION_CAST_SPELL && (state.order.extra==eSpellDispel || state.order.extra==eSpellCure))
        state.order.blind[numberOf(&a)]=true;
}

// The engine recalculates morale after every action and when inspecting a
// stack. Include the same round modifier on each calculation.
int masterMorale(const army& a)
{
    if (!advancedClasses() || !slot(&a) || !a.Is(creatureAlive) || a.numTroops<1)
        return 0;
    BattleMastery& state=masteryState();
    return state.team[a.group].alliedMorale+state.team[1-a.group].enemyMorale;
}

// A boost changes the current recipients of a cast, or one stack
// entering a wall's aura. Reversals use the applied amount.
static bool spellBonus(combatManager& b, int spell, int rage, const army* stack, CastBonus& bonus)
{
    BattleMastery& state=masteryState();
    Listener listener;
    for (bool more=firstListener(onBattleCast,listener); more; more=nextListener(listener)) {
        CastDelivery call(CastBoost,b);
        BattleCast& e=call.input;
        const hero* source=stack ? NULL : b.Heroes[state.order.side];
        snapshotCast(e.cast,source,spell,source ? source->GetPrimarySkill(ePriSkillPower) : 0,0);
        if (spell==eSpellBloodLust)
            e.cast.effect[eMasteryExpert]=rage;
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

// 22955. Keep the actual increment so removal cannot depend on the
// caster's current Power, equipment or spell training.
static bool pulse(combatManager& b,int spell,int rage)
{
    BattleMastery& state=masteryState();
    CastBonus r;
    if (!spellBonus(b,spell,rage,NULL,r))
        return false;
    if (r.morale) {
        MasterSide& caster=state.team[state.order.side];
        if (r.morale>0)
            caster.alliedMorale=r.morale;
        else
            caster.enemyMorale=r.morale;
        b.UpdateArmyLuckAndMorale();
        return true;
    }
    bool any=false;
    for (int i=0; i<kStacks; ++i) {
        army* a=stackAt(i);
        if (!state.order.affected[i] || !a || a->numTroops<1 || !active(a,spell))
            continue;
        MasterStack& m=state.stack[i];
        TCreatureTypeTraits& t=a->sMonInfo;
        if (r.defense) {
            m.stone=r.defense;
            t.defenseSkill+=m.stone;
        }
        if (r.attack) {
            m.rage=r.attack;
            t.attackSkill+=m.rage;
        }
        if (r.speed && !a->Is(creatureSiegeWeapon) && (r.speed>0 || t.speed>1)) {
            m.pace=r.speed;
            t.speed+=m.pace;
        }
        any=true;
    }
    return any;
}

static void settle(combatManager& b)
{
    BattleMastery& state=masteryState();
    for (int i=0; i<kStacks; ++i) {
        army* a=stackAt(i);
        if (!a)
            continue;
        MasterStack& m=state.stack[i];
        withdraw(*a,m,-1);
        if (m.weakness)
            m.weakness=min(26,m.weakness+1);
        const int own=side(i);
        const hero* h=b.Heroes[own];
        // The elementals of a Master grow for one more round.
        static const int kinds[4][2]={
            {eCreatureFireElemental,eCreatureEnergyElemental},{eCreatureEarthElemental,eCreatureMagmaElemental},
            {eCreatureWaterElemental,eCreatureIceElemental},{eCreatureAirElemental,eCreatureStormElemental}};
        static const int skills[4]={eSecSkillSchoolOfFireMagic,eSecSkillSchoolOfEarthMagic,eSecSkillSchoolOfWaterMagic,eSecSkillSchoolOfAirMagic};
        for (int j=0; j<4; ++j) {
            if (!state.called[j] || !state.team[own].summoned || a->numTroops<1 || !a->Is(creatureSummoned))
                continue;
            const bool grand=school(h,skills[j])==5;
            if (a->armyType!=kinds[j][grand] || roundNow()>state.team[own].called[j]+1)
                continue;
            const __int64 n=__int64(a->numTroops)*(powerOf(h)/2+(grand ? 120 : 110))/100;
            a->numTroops=a->origNumTroops=whole(n);
        }
    }
}

// 20359 a Master's Protection may shake off the harmful spells of its school.
static void cleanse(combatManager& b)
{
    static const int spells[4][5]={
        {eSpellHypnotize},{eSpellCurse,eSpellMisfortune,eSpellBerserk,eSpellBlind},
        {eSpellWeakness,eSpellForgetfulness},{eSpellSorrow,eSpellMuckAndMire}};
    // The loops of the scripts count through all numbers and roll for each.
    static const int range[4][2]={{60,60},{42,62},{45,62},{50,62}};
    static const int skills[4]={eSecSkillSchoolOfAirMagic,eSecSkillSchoolOfFireMagic,eSecSkillSchoolOfWaterMagic,eSecSkillSchoolOfEarthMagic};
    for (int team=0; team<2; ++team) {
        int j;
        bool any=false;
        for (j=0; j<4; ++j)
            any|=masteryState().team[team].battle[eSpellProtectionFromAir+j];
        const hero* h=b.Heroes[team];
        if (!any || !h)
            continue;
        for (int i=team*kSlots; i<(team+1)*kSlots; ++i) {
            army* a=stackAt(i);
            if (!a)
                continue;
            for (j=0; j<4; ++j) {
                const int guard=eSpellProtectionFromAir+j;
                const int rank=school(h,skills[j]);
                if (a->spellInfluence[guard]<=0 || a->spell_level[guard]!=eMasteryExpert || rank<4)
                    continue;
                const int chance=min(75,powerOf(h)/2+(rank==5 ? 30 : 10));
                for (int id=range[j][0]; id<=range[j][1]; ++id) {
                    const int roll=SRandom(0,99);
                    for (int k=0; k<5 && spells[j][k]; ++k)
                        if (spells[j][k]==id && a->spellInfluence[id]>0 && roll<chance) {
                            a->spellInfluence[id]=1;
                            hitSound("CURE.wav");
                        }
                }
            }
        }
    }
}

void masterRound(combatManager& b)
{
    if (!advancedClasses() || b.InPlacementPhase)
        return;
    BattleMastery& state=masteryState();
    const bool first=!roundNow();
    bool morale=false;
    for (int j=0; j<2; ++j) {
        MasterSide& f=state.team[j];
        morale|=f.alliedMorale!=0 || f.enemyMorale!=0;
        f.alliedMorale=f.enemyMorale=0;
    }
    if (morale)
        b.UpdateArmyLuckAndMorale();
    if (!b.IsQuickCombat()) {
        int i;
        if (!first)
            settle(b);
        state.spread=false;
        static const int spells[]={eSpellMuckAndMire,eSpellTailWind,eSpellBless,eSpellToughSkin,eSpellBloodLust,
            eSpellDeathRipple,eSpellSacredBreath};
        for (int team=0; team<2; ++team)
            for (i=0; i<int(sizeof(spells)/sizeof(spells[0])); ++i)
                state.team[team].round[spells[i]]=false;
    }
    if (!first) {
        cleanse(b);
        burning(b);
    }
}

// One hex of quicksand or a land mine, as BM:Q places it for a stack.
void layTrap(combatManager& b,army* by,int spell,int hex,bool draw)
{
    BattleMastery& state=masteryState();
    if (!by || by->numTroops<1 || !combatManager::ValidHex(hex) || combatManager::InInvisibleColumn(hex) ||
        obstacles(b,hex) || b.cell[hex].HasArmy() || b.cell[hex].iBodiesInHex)
        return;
    const int quick=gConfig.QuickCombat;
    if (!draw)
        gConfig.QuickCombat=1;
    const int previous=state.trap;
    state.trap=hex+1;
    castAs(*by,spell,hex,eMasteryExpert,3,false);
    state.trap=previous;
    gConfig.QuickCombat=quick;
}

// 22687 spells on a side with a Master's Magic Mirror come back, once for
// each of its stacks that wears one.
static void reflect(combatManager& b,int spell)
{
    BattleMastery& state=masteryState();
    static const int spells[]={42,45,50,52,54,59,61};
    int i,count=0;
    bool found=false;
    for (i=0; i<int(sizeof(spells)/sizeof(spells[0])); ++i)
        found|=spell==spells[i];
    const int own=state.order.side,foe=1-own;
    const hero* h=b.Heroes[foe];
    if (!found || !state.team[foe].battle[eSpellBacklash] || school(h,eSecSkillSchoolOfAirMagic)<4)
        return;
    for (i=foe*kSlots; i<(foe+1)*kSlots; ++i)
        count+=stackAt(i) && stackAt(i)->numTroops>0 && stackAt(i)->spellInfluence[eSpellBacklash]>0;
    army* choice[kSlots];
    int goals=0;
    for (i=0; i<kSlots; ++i) {
        army* a=stackAt(own*kSlots+i);
        if (a && a->numTroops>0 && !machine(a))
            choice[goals++]=a;
    }
    if (!goals)
        return;
    while (count-->0)
        give(choice[SRandom(0,goals-1)],spell,powerOf(h),eMasteryExpert);
}

// 20455 and the other handlers before an action.
void masterOrder(combatManager& b,army* actor,int order,int hex,int extra)
{
    if (!advancedClasses() || b.InPlacementPhase || unsigned(b.currControl)>1)
        return;
    BattleMastery& state=masteryState();
    const int own=b.currControl;
    MasterOrder& o=state.order;
    memset(&o,0,sizeof(o));
    o.rageStack=o.donor=-1;
    o.side=own;
    o.order=order;
    o.hex=hex;
    o.extra=extra;
    const bool cast=order==COMBAT_ACTION_CAST_SPELL && unsigned(extra)<kNumSpells;
    const int spell=cast ? extra : 0;
    army* aim=standing(b,hex);
    // 27224
    if (spell==eSpellFireShield && aim)
        state.stack[numberOf(aim)].fireShield=true;
    if (b.IsQuickCombat())
        return;
    const hero* h=b.Heroes[own];
    MasterSide& f=state.team[own];
    int i;
    if (spell>=10 && human(h)) {
        const int skill=skillOf(spell);
        bool master=school(h,skill)>=4;
        if (spell==eSpellMagicBolt)
            master=false;
        if (master && spell!=eSpellDispel && spell!=eSpellFrenzy && spell!=eSpellAntiMagic &&
            (spell!=eSpellSacrifice || !f.sacrificed))
            o.pending=spell;
        if (master)
            switch (spell) {
            case eSpellMirth: case eSpellProtectionFromAir: case eSpellProtectionFromFire: case eSpellProtectionFromWater:
            case eSpellProtectionFromEarth: case eSpellPrayer: case eSpellSorrow: case eSpellWeakness: case eSpellCurse:
            case eSpellShield: case eSpellMisfortune: case eSpellFortune:
                f.battle[spell]=true;
                break;
            case eSpellSummonFireElemental: case eSpellSummonEarthElemental: case eSpellSummonWaterElemental:
            case eSpellSummonAirElemental:
                f.summoned=true;
                break;
            case eSpellLandMine:
                ++state.mines;
                break;
            case eSpellStoneWall:
                o.obstacles=int(b.Obstacles.size());
                break;
            case eSpellTeleport:
                for (i=0; i<kStacks; ++i)
                    state.stack[i].place=stackAt(i) ? stackAt(i)->gridIndex : 0;
                if (school(h,eSecSkillSchoolOfFireMagic)>=4)
                    ++state.mines;
                break;
            case eSpellFirestorm:
                // 24792 the own troops stand in the Armageddon better.
                for (i=own*kSlots; i<(own+1)*kSlots; ++i)
                    if (stackAt(i))
                        give(stackAt(i),eSpellProtectionFromFire,1,eMasteryExpert);
                break;
            case eSpellBerserk:
                state.berserk=true;
                break;
            case eSpellAnimateDead:
                o.life=lifeOf(aim);
                break;
            case eSpellSacrifice:
                o.donor=numberOf(standing(b,b.giNextActionGridIndex2));
                break;
            }
    }
    const int acting=numberOf(actor);
    const bool turn=actor && actor->group==own;
    // 22160 Bloodlust waits for a stack to kill in this blow.
    if (f.round[eSpellBloodLust] && order==COMBAT_ACTION_ARMY_MELEE_ATTACK && turn && active(actor,eSpellBloodLust) &&
        school(h,eSecSkillSchoolOfFireMagic)>=4 && aim)
        o.rageStack=acting;
    if (state.berserk)
        for (i=0; i<kStacks; ++i)
            state.stack[i].berserk=stackAt(i) ? stackAt(i)->spellInfluence[eSpellBerserk] : 0;
    // 22457
    if (turn && active(actor,eSpellMirth) && school(h,eSecSkillSchoolOfWaterMagic)>=4 && actor->Is(creatureMorale)) {
        state.mirth=stackGeneration(*actor);
        state.mirthRound=roundNow();
    }
    if (cast)
        reflect(b,spell);
}

// 23255. Only the donor consumed by this cast may become a martyr.
static void martyr(combatManager& b)
{
    BattleMastery& state=masteryState();
    const int own=state.order.side;
    army* a=stackAt(state.order.donor);
    if (!a || a->group!=own || !a->Is(creatureSacrificed) || !unitAvailable(a->armyType) ||
        !combatManager::ValidHex(a->gridIndex) || b.cell[a->gridIndex].HasArmy() ||
        b.numArmies[own]>=combatManager::MAX_COMBAT_ARMIES)
        return;
    const int start=max(1,int(a->origNumTroops));
    army* raised=b.AddArmy(ECombatSide(own),a->armyType,1,a->gridIndex,0,1);
    if (!raised)
        return;
    TCreatureTypeTraits& t=raised->sMonInfo;
    const __int64 life=__int64(t.hitPoints)*start/3,strength=__int64(t.damageHighBound)*start;
    t.hitPoints=raised->origHitPoints=max(1,whole(life));
    t.damageHighBound=whole(strength);
    give(raised,eSpellSacrifice,10,eMasteryExpert);
    give(raised,eSpellTailWind,3,eMasteryExpert);
    state.team[own].sacrificed=true;
}

// 20773 behind the improved spell of a human.
static void improve(combatManager& b,int spell,int rage)
{
    BattleMastery& state=masteryState();
    const int own=state.order.side,foe=1-own;
    const hero* h=b.Heroes[own];
    MasterSide& f=state.team[own];
    MasterSide& g=state.team[foe];
    army* aim=standing(b,state.order.hex);
    int i;
    switch (spell) {
    case eSpellToughSkin:
        f.battle[spell]=true;
    case eSpellBloodLust: case eSpellTailWind: case eSpellMuckAndMire:
        if (!f.round[spell])
            f.round[spell]=pulse(b,spell,rage);
        if (spell==eSpellTailWind)
            g.round[eSpellMuckAndMire]=false;
        if (spell==eSpellMuckAndMire)
            g.round[eSpellTailWind]=false;
        break;
    case eSpellStoneWall: {
        const int hex=state.order.hex;
        if (!combatManager::ValidHex(hex) || !(b.cell[hex].attributes&hexcell::IS_STONEWALL))
            break;
        const int id=b.cell[hex].obstacleIndex;
        if (id>=state.order.obstacles && unsigned(id)<b.Obstacles.size() &&
            b.Obstacles[id].owner==own && b.Obstacles[id].grid_index==hex) {
            if (!state.wall[hex])
                ++state.walls;
            state.wall[hex]=id+1;
        }
        break;
    }
    case eSpellWeakness:
        for (i=0; i<kStacks; ++i)
            if (state.order.affected[i])
                state.stack[i].weakness=1;
        break;
    case eSpellCure:
        g.round[eSpellMuckAndMire]=false;
        break;
    case eSpellCurse:
        g.round[eSpellBless]=false;
        break;
    case eSpellBless:
        f.round[spell]=true;
    case eSpellPrecision:
        for (i=own*kSlots; i<(own+1)*kSlots; ++i)
            (spell==eSpellBless ? state.stack[i].blessed : state.stack[i].precise)=true;
        break;
    case eSpellAirShield: case eSpellBacklash: case eSpellCounterstroke: case eSpellSlayer:
        f.battle[spell]=true;
        break;
    case eSpellDeathRipple: case eSpellSacredBreath:
        if (!f.round[spell])
            f.round[spell]=pulse(b,spell,rage);
        break;
    // 23230 leaves the HP write disabled. Shield's two wards absorb damage instead.
    case eSpellShield:
        break;
    case eSpellSummonFireElemental: case eSpellSummonEarthElemental: case eSpellSummonWaterElemental:
    case eSpellSummonAirElemental:
        state.called[spell-eSpellSummonFireElemental]=true;
        f.called[spell-eSpellSummonFireElemental]=roundNow();
        break;
    case eSpellClone:
        for (i=0; i<kStacks; ++i) {
            army* a=stackAt(i);
            if (a && a->Is(creatureClone) && a->numTroops>0) {
                const __int64 n=(__int64(a->numTroops)*(school(h,eSecSkillSchoolOfWaterMagic)==5 ? 135 : 125)+99)/100;
                a->numTroops=whole(n);
            }
        }
        break;
    case eSpellResurrection: {
        static const int gifts[]={27,28,29,30,31,32,33,36,41,43,44,46,48,49,51,53,55,58};
        const int gift=gifts[SRandom(0,17)];
        if (aim)
            give(aim,gift,2,eMasteryExpert);
        break;
    }
    case eSpellDisruptiveRay:
        if (!aim)
            break;
        ++state.stack[numberOf(aim)].rays;
        if (aim->spellInfluence[eSpellToughSkin])
            aim->CancelIndividualSpell(eSpellToughSkin);
        break;
    case eSpellForgetfulness:
        // 24409
        for (i=0; i<kStacks; ++i) {
            army* a=stackAt(i);
            const int rank=school(h,eSecSkillSchoolOfWaterMagic);
            if (a && active(a,eSpellForgetfulness) && rank>=4 &&
                SRandom(0,99)<powerOf(h)/5+(rank==5 ? 10 : 5))
                give(a,eSpellBerserk,1,eMasteryExpert);
        }
        break;
    case eSpellSacrifice:
        martyr(b);
        break;
    case eSpellQuicksand:
        // 24613
        for (i=own*kSlots; i<(own+1)*kSlots; ++i) {
            army* a=stackAt(i);
            if (a && a->Is(creatureShootingArmy))
                layTrap(b,a,eSpellQuicksand,GetAdjacentCellIndexNoArmy(a->get_second_grid_index(),
                    ECombatDirection(own ? 4 : 1)));
        }
        break;
    case eSpellTeleport: {
        // 24649
        army* by=&b.Armies[b.currArmyGroup][b.currArmyIndex];
        const int last=own ? kStacks-2 : 10;
        for (i=own*kSlots; i<=last; ++i) {
            army* a=stackAt(i);
            if (!a || a->gridIndex==state.stack[i].place)
                continue;
            int dir;
            for (dir=0; dir<6; ++dir)
                layTrap(b,by,eSpellLandMine,GetAdjacentCellIndexNoArmy(a->gridIndex,ECombatDirection(dir)));
            if (a->Is(creatureDoubleWide))
                for (dir=0; dir<6; ++dir)
                    layTrap(b,by,eSpellLandMine,GetAdjacentCellIndexNoArmy(a->gridIndex+(own ? -1 : 1),ECombatDirection(dir)));
        }
        break;
    }
    case eSpellEarthquake:
        // 24744. The quake shakes the opposing army.
        for (i=foe*kSlots; i<(foe+1)*kSlots; ++i) {
            army* a=stackAt(i);
            if (!a || a->numTroops<1)
                continue;
            const int shots=a->sMonInfo.numShots;
            if (SRandom(0,99)<min(30,powerOf(h)*3/10+15))
                give(a,eSpellParalyze,1,eMasteryNone);
            if (shots>0 && SRandom(0,1)==1) {
                a->sMonInfo.numShots=max(0,shots-3);
                hitPicture(48,a);
            }
        }
        break;
    case eSpellAnimateDead:
        // The spell ends on the same hex even when it brings back a corpse.
        if (!f.animated && aim && aim->group==own && aim->Is(creatureUndead) && lifeOf(aim)>state.order.life) {
            state.stack[numberOf(aim)].servant=true;
            f.animated=true;
        }
        break;
    }
}

// 24502. Either occupied hex can touch any segment of a Master's field.
// Count the bonus once even when several fields meet.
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

static void entrench(combatManager& b)
{
    BattleMastery& state=masteryState();
    for (int i=0; i<kStacks; ++i) {
        army* a=stackAt(i);
        if (!a)
            continue;
        MasterStack& m=state.stack[i];
        const bool present=state.walls && a->armyType!=eCreatureNone && a->numTroops>0 && standing(b,a->gridIndex)==a &&
            (byWall(b,a->gridIndex) || (a->Is(creatureDoubleWide) && byWall(b,a->get_second_grid_index())));
        if (present==(m.wallHealth>0 || m.wallDamage>0))
            continue;
        TCreatureTypeTraits& t=a->sMonInfo;
        if (present) {
            CastBonus r;
            if (a->origHitPoints<1 || !spellBonus(b,eSpellStoneWall,0,a,r))
                continue;
            m.wallHealth=min(r.health,INT_MAX-a->origHitPoints);
            m.wallDamage=min(r.damage,INT_MAX-max(0,max(t.damageLowBound,t.damageHighBound)));
            a->origHitPoints+=m.wallHealth;
            t.damageLowBound+=m.wallDamage;
            t.damageHighBound+=m.wallDamage;
            hitSound("MAGCHDRN.wav");
            hitPicture(77,a);
        } else {
            a->origHitPoints=max(1,a->origHitPoints-m.wallHealth);
            t.damageLowBound=max(0,t.damageLowBound-m.wallDamage);
            t.damageHighBound=max(0,t.damageHighBound-m.wallDamage);
            m.wallHealth=m.wallDamage=0;
        }
        a->adjust_hitpoints();
    }
}

void masterWallRemoved(combatManager& b,int index,int hex)
{
    if (!advancedClasses() || !combatManager::ValidHex(hex))
        return;
    BattleMastery& state=masteryState();
    if (state.wall[hex]!=index+1)
        return;
    state.wall[hex]=0;
    --state.walls;
    entrench(b);
}

// 24823 AC_Function_99 the exhaustion behind Berserk, and its infection.
static void exhaust(combatManager& b)
{
    BattleMastery& state=masteryState();
    army* aim=standing(b,state.order.hex);
    for (int i=0; i<kStacks; ++i) {
        army* a=stackAt(i);
        if (i%kSlots>=(i<kSlots ? 10 : 9) || !a || a->spellInfluence[eSpellBerserk] || state.stack[i].berserk<=0 || a->numTroops<1)
            continue;
        give(a,eSpellMuckAndMire,2,eMasteryExpert);
        hitPicture(19,a);
        if (!aim || state.spread || machine(aim) || aim->spellInfluence[eSpellBerserk])
            continue;
        if (SRandom(0,5)==1) {
            give(aim,eSpellBerserk,2,eMasteryExpert);
            hitPicture(35,aim);
            state.spread=true;
        }
    }
}

// The handlers behind an action, in the order of their lines. "rage" is the
// Attack of the Bloodlust that has just been cast.
void masterDone(combatManager& b,int rage)
{
    if (!advancedClasses() || b.InPlacementPhase)
        return;
    BattleMastery& state=masteryState();
    const int own=state.order.side,foe=1-own;
    const bool quick=b.IsQuickCombat();
    int i;
    if (!quick && state.order.pending)
        improve(b,state.order.pending,rage);
    // 21285. A Master's Cure also raises fallen allies.
    if (!quick && state.order.pending==eSpellCure) {
        const hero* caster=b.Heroes[own];
        __int64 heal=__int64(powerOf(caster))*g_spellTraitsImp[eSpellCure].m_power_factor
            +g_spellTraitsImp[eSpellCure].m_mastery_bonus[3];
        if (school(caster,eSecSkillSchoolOfWaterMagic)==5)
            heal+=100;
        if (caster) {
            const THeroSpecificAbility& a=akHeroSpecificAbilities[caster->id];
            if (a.m_type==eHeroAbilitySpell && a.m_subject==eSpellCure)
                heal*=caster->Level>=50 ? 4 : 2;
        }
        for (i=own*kSlots; i<(own+1)*kSlots; ++i) {
            army* a=stackAt(i);
            if (!a || a->numTroops<1 || a->origNumTroops<1 || a->sMonInfo.hitPoints<1 ||
                (a->numTroops==a->origNumTroops && !a->residualDamage) || a->Is(creatureClone) || a->Is(creatureSummoned))
                continue;
            nourish(*a,a->numTroops,a->residualDamage,whole(heal));
        }
    }
    // A real Cure or Dispel can remove an Expert Blind only one rank at a time.
    if (!quick && school(b.Heroes[foe],eSecSkillSchoolOfFireMagic)>=4)
        for (i=0; i<kStacks; ++i) {
            army* a=stackAt(i);
            if (state.order.blind[i] && a && a->numTroops>0 && !active(a,eSpellBlind))
                give(a,eSpellBlind,1,eMasteryAdvanced);
        }
    // 22198. Only the current melee order can earn the kill bonus.
    const int hex=state.order.hex;
    if (state.order.rageStack>=0 && state.order.order==COMBAT_ACTION_ARMY_MELEE_ATTACK &&
        combatManager::ValidHex(hex) && !b.cell[hex].HasArmy() && b.cell[hex].iBodiesInHex>0) {
        army* a=stackAt(state.order.rageStack);
        if (a)
            a->sMonInfo.attackSkill+=3;
        hitSound("BLOODLUS.wav");
    }
    if (state.walls)
        entrench(b);
    if (!quick && state.berserk)
        exhaust(b);
    memset(&state.order,0,sizeof(state.order));
}

static void force(int team,SpellHistory& f)
{
    BattleMastery& state=masteryState();
    for (int i=0; i<kNumSpells; ++i) {
        f.battle[i]=state.team[team].battle[i];
        f.round[i]=state.team[team].round[i];
    }
    f.water=state.team[team].water;
    f.earth=state.team[team].earth;
}

// 22481 Fire Elementals on the first free hex next to the shield.
static void kindle(combatManager& b,const army* shield,int count)
{
    for (int dir=0; dir<6; ++dir) {
        const int hex=GetAdjacentCellIndexNoArmy(shield->gridIndex,ECombatDirection(dir));
        if (!combatManager::ValidHex(hex) || b.cell[hex].HasArmy() || obstacles(b,hex))
            continue;
        b.AddArmy(ECombatSide(shield->group),eCreatureFireElemental,count,hex,0,1);
        hitSound("SUMNELM.wav");
        return;
    }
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

// The combat order may already be showing a spell or a secondary victim.
// Keep the original attack separate from the current striker and victim.
void snapshotReaction(DamageContext& hit, const army& a, const army& d)
{
    if (!advancedClasses())
        return;
    BattleMastery& state=masteryState();
    PhysicalFacts& p=hit.physical;
    p.order=state.order.order==COMBAT_ACTION_ARMY_MELEE_ATTACK ? 1 :
        state.order.order==COMBAT_ACTION_ARMY_SHOOT_ATTACK ? 2 : 0;
    if (hit.step!=PhysicalReaction || !slot(&a) || !slot(&d))
        return;
    combatManager& b=*gpCombatManager;
    const MasterStack& from=*slot(&a);
    ReactionFacts& facts=p.reaction;
    for (int i=0; i<2; ++i)
        force(i,facts.casts[i]);
    facts.rays=min(1000,slot(&d)->rays);
    facts.blessed=from.blessed;
    facts.precise=from.precise;
    facts.mirth=state.mirth && state.mirth==hit.impact.source.stack.generation && state.mirthRound==roundNow();
    const army* aim=victimOf();
    if (snapshotStack(facts.aim,aim) && slot(aim)) {
        facts.flame=slot(aim)->fireShield && aim->spellInfluence[eSpellFireShield]>0 &&
            aim->armyType!=eCreatureFireElemental;
        facts.crowded=b.numArmies[aim->group]>=20;
    }
    facts.weakRounds=max(0,from.weakness-1);
    if (from.servant && hit.impact.source.active && a.group==state.order.side && p.order==1 &&
        d.Is(creatureAlive) && &d==standing(b,state.order.hex))
        facts.pool=hit.impact.target.hp;
    if (facts.casts[a.group].battle[eSpellFortune] && a.spellInfluence[eSpellFortune])
        facts.vulnerable=b.SpellCastWorkChance(eSpellFortune,a.group,&d,false,true,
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
    if (hit.step!=PhysicalReaction || !advancedClasses())
        return false;
    const ReactionFacts& p=hit.physical.reaction;
    const BattleActor& a=hit.impact.source;
    const BattleActor& d=hit.impact.target;
    if ((!r.reflection.write && r.reflection.value) ||
        r.sourceShown>=kNumSpellEffects || r.healingShown>=kNumSpellEffects ||
        (r.healingShown && !r.healing) || (r.healing && !r.leech) ||
        (r.leech && (!p.pool || r.healing>p.pool || r.healing>max(0,a.maximum-a.hp))) ||
        (r.mirth && !p.mirth) || (r.blessed && !p.blessed) || (r.precise && !p.precise) ||
        (r.splash && !r.precise) || (r.fire && (!p.flame || p.crowded || !resolveStack(p.aim))) ||
        (r.reflection.write && (hit.impact.ranged || r.reflection.value<0 || r.reflection.value>d.hp)) ||
        bool(r.steal)!=bool(r.stolen))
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
    if (!advancedClasses() || !slot(&source) || !slot(&target))
        return;
    const ReactionEffects& r=effect.reaction;
    const BattleStack& aim=hit.physical.reaction.aim;
    MasterStack& from=*slot(&source);
    if (r.reflection.write) {
        from.physical=r.reflection.value;
        from.shield=aim.generation;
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
        from.servant=false;
        if (r.healing) {
            nourish(source,source.numTroops,source.residualDamage,r.healing);
            hitPicture(r.healingShown,&source);
        }
    }
    if (r.mirth)
        masteryState().mirth=0;
    if (r.fire) {
        const army* shield=resolveStack(aim);
        if (shield)
            kindle(*gpCombatManager,shield,r.fire);
    }
    if (resolveStack(hit.impact.source.stack)!=&source || resolveStack(hit.impact.target.stack)!=&target)
        return;
    if (r.blessed)
        from.blessed=false;
    if (r.precise) {
        from.precise=false;
        scatter(*gpCombatManager,&target,r.splash);
    }
}

// The recipient's current Shield and the opposing order must both be real.
bool protectedFromCast(const army& target)
{
    BattleMastery& state=masteryState();
    return slot(&target) && state.order.order==COMBAT_ACTION_CAST_SPELL &&
        unsigned(state.order.side)<2 && state.team[1-state.order.side].battle[eSpellShield] &&
        active(&target,eSpellShield);
}

// 22595. The combatant must still have the spell supplied by its side.
bool masterSlayer(const army* a)
{
    return advancedClasses() && slot(a) && masteryState().team[a->group].battle[eSpellSlayer] && active(a,eSpellSlayer);
}

// 27116 a shield does not burn whoever could not get one from an enemy.
bool flameProof(const army* a)
{
    if (!advancedClasses() || !gpCombatManager || !a)
        return false;
    return gpCombatManager->SpellCastWorkChance(eSpellFireShield,1-a->group,a,false,true,
                                                combatManager::eCasterCreature,true)<=0;
}

// 27045 the stack burns that has struck at a Fire Shield.
int shieldBurn(const army* burned,int damage)
{
    const army* aim=victimOf();
    if (!advancedClasses())
        return damage;
    const MasterStack* from=slot(burned);
    if (!from || !slot(aim) || !from->shield || from->shield!=stackGeneration(*aim))
        return damage;
    return reflectImpact(*aim,*burned,damage,from->physical,slot(aim)->fireShield);
}

// 27315 what a new elemental brings, and 27417 for those of a commander.
void elementalCalled(army* a,int spell)
{
    if (!a || !advancedClasses())
        return;
    MasterSide& f=masteryState().team[a->group];
    if (spell==eSpellSummonWaterElemental)
        f.water=true;
    else if (spell==eSpellSummonEarthElemental)
        f.earth=true;
    else if (spell==eSpellSummonFireElemental)
        give(a,eSpellFireShield,99,eMasteryExpert);
    else if (spell==eSpellSummonAirElemental)
        ++a->sMonInfo.speed;
}

// 27611 before the turn of a stack: do the Water and Earth Elementals live?
void masterTurn(const army& actor)
{
    if (!advancedClasses() || gpCombatManager->IsQuickCombat() || unsigned(actor.group)>1 || !gpCombatManager->Heroes[actor.group])
        return;
    BattleMastery& state=masteryState();
    if (!state.team[0].water && !state.team[0].earth && !state.team[1].water && !state.team[1].earth)
        return;
    int i;
    for (i=0; i<2; ++i)
        state.team[i].water=state.team[i].earth=false;
    for (i=0; i<kStacks; ++i) {
        const army* a=stackAt(i);
        if (!a || !a->numTroops || !a->Is(creatureSummoned))
            continue;
        MasterSide& f=state.team[side(i)];
        f.earth|=a->armyType==eCreatureEarthElemental || a->armyType==eCreatureMagmaElemental;
        f.water|=a->armyType==eCreatureWaterElemental || a->armyType==eCreatureIceElemental;
    }
}

// Only occupied stacks, bodies and actual terrain obstacles block a call.
static bool freeForSummon(combatManager& b, int hex)
{
    return b.ValidHex(hex) && !b.cell[hex].HasArmy() && !b.cell[hex].iBodiesInHex &&
           !obstacles(b,hex);
}

// The commander uses the original battlefield random stream. The script
// supplies the eligible locations in the order used by its roll.
bool officerCall(army& a,int spell)
{
    if (!advancedClasses() || spell<eSpellSummonFireElemental || spell>eSpellSummonAirElemental)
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
        bool valid=true;
        if (!r.quantity)
            valid=valid && r.creature==-1 && !r.locations;
        else
            valid=valid && r.locations && !r.notice[0] && unitAvailable(r.creature) &&
                  e.armies<combatManager::MAX_COMBAT_ARMIES;
        for (i=0; valid && i<r.locations; ++i) {
            const int hex=r.hexes[i];
            valid=e.vacant[hex];
            e.vacant[hex]=false;
        }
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
        const int chosen=r.locations>1 ? SRandom(0,r.locations-1) : 0;
        // 27411 fades the new stack in before marking it as summoned.
        army* added=b.AddArmy(ECombatSide(own),TCreatureType(r.creature),r.quantity,r.hexes[chosen],0,1);
        if (!added)
            return false;
        added->sMonInfo.attributes|=creatureSummoned;
        elementalCalled(added,spell);
        hitSound("SUMNELM.wav");
        return true;
    }
    return false;
}
}
