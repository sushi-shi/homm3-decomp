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
#include "era_damage.h"
#include "era_strikes.h"
#include "era_relics.h"
#include "era_arcana.h"
#include "era_engineering.h"
#include "era_actions.h"
#include "era_officers.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelleffect_type.h"
#include "spelldefs.h"
#include "spells.h"
#include "soundmgr.h"
#include "era_career.h"
#include "era_field_training.h"
#include "era_hits.h"
#include "era_deploy.h"
#include "era_achievements.h"
#include "era_mastery.h"
#include "era_training.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

struct Military {
    const hero* owner;
    BattleTrainingResult bonuses;
    StageDialog report;
    int capacity;
};
static Military s_army[2];
// The first stack can be chosen during tactics, before the first round.
static bool s_rays;

static Military* find(const hero* who)
{
    if (!who)
        return NULL;
    for (int i=0; i<2; ++i)
        if (who==s_army[i].owner)
            return s_army+i;
    return NULL;
}

const BattleTrainingResult* fieldBonuses(const hero* who)
{
    Military* m=find(who);
    return m && handles(onBattleTraining) ? &m->bonuses : NULL;
}

static void fieldEstimate(BattleEstimate& e,const combatManager& b,DamageStep step,
                          int side,const army* source,const army* target,bool ranged=false)
{
    e.hit.step=step;
    e.hit.spell=e.hit.selection=-1;
    snapshotBattle(e.hit.battle,b);
    snapshotImpact(e.hit.impact,source,target,-1,ranged);
    snapshotDamageTeam(e.hit.teams[0],0,&b);
    snapshotDamageTeam(e.hit.teams[1],1,&b);
    e.hit.caster=e.hit.teams[side].leader;
    e.hit.guard=e.hit.teams[1-side].leader;
}

// A stack keeps its own luck through a multi-target attack or retaliation.
struct StrikeLuck {
    int generation;
    int chance;
    int damage; // Good luck percentage, -1 for bad luck, 0 for an ordinary strike.
    char message[401];
};

struct Lots {
    StrikeLuck attack, answer;
    bool shot;
};
static Lots s_lots;

static void logNotice(const char* message)
{
    if (*message && !gpCombatManager->IsQuickCombat() && gpCombatManager->mainWindow)
        gpCombatManager->mainWindow->combat_message(message,true,false);
}

void showLots(army* a,bool good)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    launch_sample(good ? "goodluck.82m" : "misfort.82m");
    gpCombatManager->SpellEffect(good ? eSpellEffectFortune : eSpellEffectMisfortune,a,
        good ? int(combatManager::DEFAULT_FRAME_DELAY) : 100,false);
    const int generation=stackGeneration(*a);
    if (generation && generation==s_lots.attack.generation)
        logNotice(s_lots.attack.message);
    else if (generation && generation==s_lots.answer.generation)
        logNotice(s_lots.answer.message);
}

// A query can leave the stack's ordinary luck entirely to the game. In
// particular, unrelated damage listeners must not consume luck or draws.
enum Fortune { fortuneStock, fortuneGood, fortuneBad };

static void proposeLuck(combatManager& b,army* a,army* other,bool shot,bool answer,StrikeLuck& result)
{
    if (!a->hasLuck() || unsigned(a->group)>=2 || unsigned(a->armyType)>=kNumCreatureAndSiegeWeaponTypes)
        return;
    BattleEstimate e={{{0}}};
    BattleEstimateResult r={0};
    fieldEstimate(e,b,StrikeFortune,a->group,a,other,shot);
    e.luck=a->GetLuck(false);
    e.answer=answer;
    BattleActor& source=e.hit.impact.source;
    strncpy(source.name,akCreatureTypeTraits[a->armyType].m_plural_name,sizeof(source.name)-1);
    if (!estimateBattle(e,r) || r.fortune==fortuneStock || resolveStack(source.stack)!=a)
        return;
    result.generation=source.stack.generation;
    result.chance=r.chance;
    result.damage=r.fortune==fortuneGood ? r.damage : -1;
    strncpy(result.message,r.help,sizeof(result.message)-1);
}

static void rollLuck(army* a,StrikeLuck& result)
{
    const int roll=SRandom(0,99);
    if (!result.generation || stackGeneration(*a)!=result.generation) {
        result.generation=result.damage=0;
        return;
    }
    a->takeLuck();
    if (roll>=result.chance)
        result.damage=0;
}

// Before a stack walks up or shoots, both sides draw. The game's own roll
// finds no luck afterwards. NULL stands for any other action.
void castLots(combatManager& b,army* source,int targetHex,bool shot)
{
    memset(&s_lots,0,sizeof(s_lots));
    if (!source || !handles(onBattleEstimate) || !b.ValidHex(targetHex) || source->numTroops<1)
        return;
    army* target=b.cell[targetHex].get_army();
    if (!target || (!source->hasLuck() && !target->hasLuck()))
        return;
    proposeLuck(b,source,target,shot,false,s_lots.attack);
    proposeLuck(b,target,source,shot,true,s_lots.answer);
    if (!s_lots.attack.generation && !s_lots.answer.generation)
        return;
    rollLuck(source,s_lots.attack);
    rollLuck(target,s_lots.answer);
    s_lots.shot=shot;
    if (shot && s_lots.attack.damage)
        showLots(source,s_lots.attack.damage>0);
}

// Every hit of the action takes part, also the second one, the other heads
// and the stack behind. The percentage of a good hit, -1 for a bad one and 0
// for an ordinary one; "show" says whether the picture is still to come.
int luckOf(const army* striker,const army* victim,bool& show,bool& good)
{
    show=false;
    if (!striker || striker==victim)
        return 0;
    const int generation=stackGeneration(*striker);
    const bool attack=generation==s_lots.attack.generation;
    if (!generation || (!attack && generation!=s_lots.answer.generation))
        return 0;
    const int damage=attack ? s_lots.attack.damage : s_lots.answer.damage;
    show=damage!=0 && !(attack && s_lots.shot);
    good=damage>0;
    return damage;
}

int omen(const army* a)
{
    return a && unsigned(a->group)<2 ? s_army[1-a->group].bonuses.omen : 0;
}

// Remember the resurrection ceiling from before each opening volley.
struct Volley {
    int index, generation, type, count;
};
static Volley s_volley[2];
static int s_shot;

static const int kStageStacks=21;
// The names and the order of the choices in schema.py.
enum Moment { momentField, momentVisible, momentDeployed, momentOpening, momentFirst, momentLast, momentSecond, momentReady };
enum TrainingPhase { trainingPrepare, trainingVolley, trainingRay, trainingShot };

// Where the machines of a side stand: the hex that must hold the machine and
// the hex whose six neighbours its aura reaches.
//        #  #
//      # [o] #
//        #  #
struct MachinePost {
    int hex, center, type;
};
static const MachinePost s_posts[2][3]={
    {{18,18,eCreatureAmmoCart},{51,52,eCreatureBallista},{153,154,eCreatureFirstAidTent}},
    {{32,32,eCreatureAmmoCart},{67,67,eCreatureBallista},{169,169,eCreatureFirstAidTent}}
};

static int standing(const combatManager& b,int cell)
{
    if (cell<0 || cell>186 || !b.cell[cell].HasArmy() || unsigned(b.cell[cell].armyGroup)>=2 ||
        unsigned(b.cell[cell].armyIndex)>=kStageStacks)
        return -1;
    return b.cell[cell].armyGroup*kStageStacks+b.cell[cell].armyIndex;
}

static void enchant(combatManager& b,const StageSpell& c,const int* generations)
{
    for (int i=0; i<b.numArmies[c.side] && i<kStageStacks; ++i) {
        army& a=b.Armies[c.side][i];
        if (!c.targets[i] || a.numTroops<1 || stackGeneration(a)!=generations[c.side*kStageStacks+i])
            continue;
        const bool fresh=!a.spellInfluence[c.spell];
        a.SetSpellInfluence(c.spell,c.turns,TSkillMastery(c.rank),NULL);
        if (!fresh || !c.effect)
            continue;
        if (c.spell==eSpellShield)
            a.shieldDamageFactor=c.effect/100.0;
        else if (c.spell==eSpellAirShield)
            a.airShieldDamageFactor=c.effect/100.0;
        else if (c.spell==eSpellFireShield)
            a.fire_shield_strength=c.effect/100.0;
    }
}

static void trait(TCreatureTypeTraits& t,int flag,bool on)
{
    if (on)
        t.attributes|=flag;
    else
        t.attributes&=~flag;
}

static void stage(combatManager& b,int moment)
{
    if (!handles(onBattleStage))
        return;
    // Two adventurers and 42 stacks are too large for the game's stack.
    static BattleStage e;
    static BattleStageResult r;
    int generations[2*kStageStacks]={0};
    memset(&e,0,sizeof(e));
    memset(&r,0,sizeof(r));
    e.stage=moment;
    e.shown=!b.IsQuickCombat();
    // BF&1000 (14119) and the other human-only triggers. A neutral army
    // has no player. Asking game::IsHuman(-1) would look at player zero.
    e.human=b.IsHuman[0] || b.IsHuman[1];
    e.fort=b.fortificationLevel;
    e.tactics=deployTactics();
    int side,i,j;
    for (side=0; side<2; ++side) {
        hero* h=b.Heroes[side];
        e.specialtyUnit[side]=e.officerSlot[side]=-1;
        // 12046 and 12559. Without an owner the current player counts.
        const bool played=gpGame->IsHuman(b.iPlayer[side]<0 ? giCurPlayer : b.iPlayer[side]);
        e.ai[side]=!played;
        if (side)
            e.defenderHuman=played;
        for (i=0; i<3; ++i) {
            const MachinePost& post=s_posts[side][i];
            const int machine=standing(b,post.hex);
            for (j=0; j<6; ++j)
                e.beside[(side*3+i)*6+j]=machine>=0 && b.Armies[machine/kStageStacks][machine%kStageStacks].armyType==post.type ?
                    standing(b,b.gAdjacentIndex[post.center][ECombatDirection(j)]) : -1;
        }
        for (i=0; i<kStageStacks; ++i) {
            Fighter& f=e.stacks[side*kStageStacks+i];
            f.unit=-1;
            if (i>=b.numArmies[side])
                continue;
            const army& a=b.Armies[side][i];
            generations[side*kStageStacks+i]=stackGeneration(a);
            const TCreatureTypeTraits& t=a.sMonInfo;
            FighterStats& n=r.stacks[side*kStageStacks+i];
            f.unit=a.armyType;
            f.count=max(0,a.numTroops);
            f.hex=a.gridIndex;
            f.tier=t.level;
            f.shooter=a.Is(creatureShootingArmy);
            f.living=a.Is(creatureAlive);
            f.undead=a.Is(creatureUndead);
            f.summoned=a.Is(creatureSummoned);
            f.attack=n.attack=t.attackSkill;
            f.defense=n.defense=t.defenseSkill;
            f.health=n.health=t.hitPoints;
            f.low=n.low=t.damageLowBound;
            f.high=n.high=t.damageHighBound;
            f.speed=n.speed=t.speed;
            f.casts=n.casts=t.m_numSpells;
            f.shots=n.shots=t.numShots;
            n.shooter=f.shooter;
            n.undead=f.undead;
            f.circling=n.circling=a.Is(creatureMultiHeaded);
            f.steady=n.steady=a.Is(creatureNoMorale);
            if (h && unsigned(h->id)<kNumHeroes && unsigned(a.armyType)<kNumCreatureAndSiegeWeaponTypes)
                for (j=0; j<5; ++j)
                    f.treated[j]=min(1000,max(0,read(TreatedUnit,(h->id*kNumCreatureAndSiegeWeaponTypes+a.armyType)*5+j)));
        }
        if (!h || unsigned(h->id)>=kNumHeroes || unsigned(h->hero_class)>=kNumHeroClasses)
            continue;
        e.present[side]=true;
        e.toggle[side]=(h->formation & hero::PlacementFormation)!=0;
        adventurer(h,e.leaders[side]);
        engineering(h,e.plans[side]);
        strncpy(e.names[side],h->name,sizeof(e.names[side])-1);
        const THeroSpecificAbility& ability=akHeroSpecificAbilities[h->id];
        if (ability.m_type==eHeroAbilityCreature && unsigned(ability.m_subject)<kNumCreatureAndSiegeWeaponTypes)
            e.specialtyUnit[side]=ability.m_subject;
        const army* officer=officerStack(side);
        if (officer && officerIn(side,e.officers[side]))
            e.officerSlot[side]=officer->index;
        e.aided[side]=e.officerSlot[side]>=0 || tentOfficer(side,e.officers[side]);
        e.foresight[side]=s_army[side].bonuses.foresight;
    }
    for (i=0; i<2; ++i)
        r.dialogs[i].picture=-1;
    if (!emit(e,r))
        return;
    for (i=0; i<2*kStageStacks; ++i) {
        const Fighter& f=e.stacks[i];
        if (f.unit<0)
            continue;
        army& a=b.Armies[i/kStageStacks][i%kStageStacks];
        TCreatureTypeTraits& t=a.sMonInfo;
        const FighterStats& n=r.stacks[i];
        t.attackSkill=n.attack;
        t.defenseSkill=n.defense;
        if (n.health!=f.health)
            a.origHitPoints=t.hitPoints=max(1,n.health);
        t.damageLowBound=n.low;
        t.damageHighBound=n.high;
        t.speed=n.speed;
        if (n.casts!=f.casts)
            t.m_numSpells=max(0,n.casts);
        if (n.shots!=f.shots)
            t.numShots=max(0,n.shots);
        trait(t,creatureShootingArmy,n.shooter!=0);
        trait(t,creatureUndead,n.undead!=0);
        trait(t,creatureMultiHeaded,n.circling!=0);
        trait(t,creatureNoMorale,n.steady!=0);
    }
    for (i=0; i<16; ++i)
        if (r.casts[i].enabled)
            enchant(b,r.casts[i],generations);
    // 32533-32538. The aura visits each neighbouring hex in order. Even
    // the same stack can receive its bonus and animation more than once.
    for (i=0; i<36; ++i) {
        const MachineAura& aura=r.auras[i];
        const int slot=e.beside[i];
        if (slot<0 || (!aura.bonus && !aura.glow))
            continue;
        army& a=b.Armies[slot/kStageStacks][slot%kStageStacks];
        if (stackGeneration(a)!=generations[slot])
            continue;
        if (a.sMonInfo.attackSkill<=INT_MAX-aura.bonus && a.sMonInfo.defenseSkill<=INT_MAX-aura.bonus) {
            a.sMonInfo.attackSkill+=aura.bonus;
            a.sMonInfo.defenseSkill+=aura.bonus;
        }
        if (aura.glow && aura.glow<kNumSpellEffects && !b.IsQuickCombat() && a.numTroops>0)
            b.SpellEffect(aura.glow,&a,100,false);
    }
    for (i=0; i<8; ++i)
        if (r.notes[i][0] && !b.IsQuickCombat() && b.mainWindow)
            b.mainWindow->combat_message(r.notes[i],true,false);
    for (side=0; side<2; ++side) {
        if (moment==momentField)
            s_army[side].report=r.dialogs[side];
        if (moment==momentFirst) {
            s_army[side].capacity=r.budget[side];
            if (r.saveBudget[side] && e.present[side] && b.Heroes[side] &&
                b.Heroes[side]->id==e.leaders[side].hero)
                setCareerValue(e.leaders[side].hero,TentCapacity,r.budget[side]);
        }
    }
    if (r.sound[0] && validSample(r.sound,sizeof(r.sound)) && !b.IsQuickCombat())
        launch_sample(r.sound);
    if (moment==momentVisible && !b.IsQuickCombat()) {
        for (i=0; i<2; ++i)
            if (r.dialogs[i].text[0])
                NormalDialog(r.dialogs[i].text,NORMAL_DIALOG_DEFAULT,-1,-1,r.dialogs[i].picture,r.dialogs[i].item,-1,0,-1,0,-1,0);
        for (side=0; side<2; ++side) {
            StageDialog& report=s_army[side].report;
            if (report.text[0] && s_army[side].owner==b.Heroes[side])
                NormalDialog(report.text,NORMAL_DIALOG_DEFAULT,-1,-1,report.picture,report.item,-1,0,-1,0,-1,0);
            report.text[0]=0;
        }
    }
}

void fieldVisible(combatManager& b)
{
    disarmVisible(b);
    castVisible(b);
    stage(b,momentVisible);
    openedDeployment(b);
    drawMerits(b);
}

void clearTraining()
{
    clearCasts();
    memset(&s_lots,0,sizeof(s_lots));
    memset(s_army,0,sizeof(s_army));
    memset(s_volley,0,sizeof(s_volley));
    s_rays=false;
}

// The two opening windows see the bonuses accepted before deployment.
// Refresh the actual armies for each decision, including each shot.
static bool training(combatManager& b,int side,TrainingPhase phase,BattleTraining& e,
                     BattleTrainingResult& r,int shot=0)
{
    hero* h=b.Heroes[side];
    if (!h || h!=s_army[side].owner || !handles(onBattleTraining))
        return false;
    memset(&e,0,sizeof(e));
    e.phase=phase;
    e.shot=shot;
    e.attack=!side;
    e.week=read(CurrentMagicWeek,0);
    adventurer(h,e.leader);
    e.specialtyKind=akHeroSpecificAbilities[h->id].m_type;
    e.specialtySubject=akHeroSpecificAbilities[h->id].m_subject;
    engineering(h,e.plan);
    const hero* enemy=b.Heroes[1-side];
    if (enemy && unsigned(enemy->id)<kNumHeroes && unsigned(enemy->hero_class)<kNumHeroClasses) {
        e.enemy=true;
        adventurer(enemy,e.other);
    }
    for (int spell=0; spell<kNumSpells; ++spell)
        e.known[spell]=h->is_in_spellbook(SpellID(spell))!=0;
    for (int i=0; i<kStageStacks; ++i) {
        snapshotStack(e.army[i],i<b.numArmies[side] ? &b.Armies[side][i] : NULL);
        snapshotStack(e.foes[i],i<b.numArmies[1-side] ? &b.Armies[1-side][i] : NULL);
    }
    if (phase!=trainingShot) {
        memset(&r.order,0,sizeof(r.order));
        r.order.shooter=r.order.target=-1;
    }
    return emit(e,r) && b.Heroes[side]==h && h->id==e.leader.hero;
}

void fieldTraining(combatManager& b)
{
    clearTraining();
    castField(b);
    if (!handles(onBattleTraining) && !handles(onBattleStage)) {
        fieldDeployment(b);
        return;
    }
    battleOwners(b.Heroes[0],b.Heroes[1]);
    for (int side=0; side<2; ++side) {
        hero* h=b.Heroes[side];
        if (!h || unsigned(h->id)>=kNumHeroes || unsigned(h->hero_class)>=kNumHeroClasses)
            continue;
        Military& field=s_army[side];
        field.owner=h;
        field.capacity=-1;
        field.bonuses.efficiency=100;
        BattleTraining e;
        BattleTrainingResult r=field.bonuses;
        if (training(b,side,trainingPrepare,e,r))
            field.bonuses=r;
    }
    stage(b,momentField);
    fieldDeployment(b);
    stage(b,momentReady);
}

// A slot may be recycled by a reaction. A later shot still addresses the
// two original occupants. Losing creatures does not change their identity.
static army* openingStack(combatManager& b,int side,int slot,const BattleStack* stacks)
{
    if (gpCombatManager!=&b || unsigned(slot)>=kStageStacks || slot>=b.numArmies[side])
        return NULL;
    const BattleStack& saved=stacks[slot];
    army* a=resolveStack(saved);
    if (a!=&b.Armies[side][slot] || a->numTroops<=0 || a->gridIndex!=saved.hex ||
        !b.ValidHex(a->gridIndex) || b.cell[a->gridIndex].get_army()!=a)
        return NULL;
    return a;
}

static void openingArtillery(combatManager& b,int side)
{
    BattleTraining e;
    BattleTrainingResult r=s_army[side].bonuses;
    if (!training(b,side,trainingVolley,e,r) || !r.order.enabled || r.order.blocked || !r.order.shots)
        return;
    const OpeningOrder& order=r.order;
    army* shooter=openingStack(b,side,order.shooter,e.army);
    army* target=openingStack(b,1-side,order.target,e.foes);
    if (!shooter || !target || !shooter->Is(creatureShootingArmy))
        return;
    const BattleStack source=e.army[order.shooter], victim=e.foes[order.target];
    const ECombatSide turn=b.currControl,group=b.currArmyGroup;
    const int index=b.currArmyIndex, hex=b.giNextActionGridIndex;
    army* selector=b.m_selectorArmy;
    b.giNextActionGridIndex=target->gridIndex;
    b.currControl=b.currArmyGroup=ECombatSide(side);
    b.currArmyIndex=shooter->index;
    b.m_selectorArmy=shooter;
    shooter->groupToAttack=target->group;
    shooter->indexToAttack=target->index;
    shooter->targetCellIndex=target->gridIndex;
    bool fired=false;
    for (int shot=1; shot<=order.shots; ++shot) {
        if (resolveStack(source)!=shooter || resolveStack(victim)!=target ||
            shooter->numTroops<1 || target->numTroops<1 || target->gridIndex!=victim.hex)
            break;
        BattleTrainingResult one=r;
        if (!training(b,side,trainingShot,e,one,shot))
            break;
        s_shot=one.order.roll;
        shooter->openingShot(target);
        s_shot=0;
        fired=true;
    }
    if (fired && order.permanent && resolveStack(victim)==target && victim.count>target->numTroops) {
        Volley& volley=s_volley[side];
        volley.index=victim.slot;
        volley.generation=victim.generation;
        volley.type=victim.unit;
        volley.count=victim.initial;
        target->origNumTroops=max(0,int(target->origNumTroops)-(victim.count-target->numTroops));
    }
    b.giNextActionGridIndex=hex;
    b.currControl=turn;
    b.currArmyGroup=group;
    b.currArmyIndex=index;
    b.m_selectorArmy=selector;
    // The victim might have been due to move first. Re-select without a
    // morale check and redraw the controls for the selected stack.
    if (fired)
        b.NextArmy(false);
}

// End the resurrection restriction for both sides before counting losses.
void volleyLosses(combatManager& b)
{
    for (int side=0; side<2; ++side) {
        const Volley& v=s_volley[side];
        if (!v.generation)
            continue;
        army& a=b.Armies[1-side][v.index];
        if (stackGeneration(a)==v.generation && a.armyType==v.type)
            a.origNumTroops=max(int(a.origNumTroops),v.count);
    }
    memset(s_volley,0,sizeof(s_volley));
}

// The estimate sees the chosen victim's current health. It cannot turn a
// blocked order into a hit or deal lethal damage with this effect.
static void openingBolt(combatManager& b,int side)
{
    BattleTraining facts;
    BattleTrainingResult bonus=s_army[side].bonuses;
    if (!training(b,side,trainingRay,facts,bonus) || !bonus.order.enabled || !validCue(bonus.order.cue))
        return;
    const bool blocked=bonus.order.blocked!=0;
    army* target=blocked ? NULL : openingStack(b,1-side,bonus.order.target,facts.foes);
    if (!target && !blocked)
        return;
    BattleEstimate e={{{0}}};
    BattleEstimateResult r={0};
    fieldEstimate(e,b,MagicArtillery,side,NULL,target);
    e.hit.base=bonus.order.roll;
    e.artillery.side=side;
    e.artillery.blocked=blocked;
    e.artillery.bonus=bonus.boltBase;
    e.artillery.multiplier=bonus.boltTimes;
    if (!estimateBattle(e,r))
        return;
    if (blocked) {
        logNotice(r.help);
        return;
    }
    if (!matchesActor(e.hit.impact.target,target))
        return;
    target->Damage(r.damage);
    showCue(*target,bonus.order.cue);
    logNotice(r.help);
    // 5154-5155 update all damaged stacks even when the ray leaves its target alive.
    b.PowEffect(eSpellEffectNone,1);
    b.checkRebirth();
}

// 5061: the first stack of the battle that has its turn, in a tactics phase too.
void openingRays(combatManager& b)
{
    if (s_rays)
        return;
    s_rays=true;
    for (int side=0; side<2; ++side)
        if (s_army[side].owner)
            openingBolt(b,side);
}

void deployTraining(combatManager& b)
{
    stage(b,momentDeployed);
}

void trainingRound(combatManager& b,bool afterTactics)
{
    castRound(b);
    if (roundNow()==1)
        stage(b,momentSecond);
    if (roundNow()) {
        masterRound(b);
        return;
    }
    stage(b,momentOpening);
    for (int side=0; side<2; ++side)
        if (s_army[side].owner)
            openingArtillery(b,side);
    recallMagic(b,afterTactics);
    stage(b,momentFirst);
    officerAuras(b,true);
    masterRound(b);
    stage(b,momentLast);
}

int openingShot()
{
    return s_shot;
}

// What the spells of a hero depend on besides the hero. "side" is -1 outside
// a battle.
void spellPower(const hero* h,int side,SpellPower& p)
{
    p.mana=h->mana;
    p.maximum=spellLimit(h);
    p.arrows=min(1000,max(0,careerValue(h->id,ArrowWins)));
    p.rings=min(1000,max(0,careerValue(h->id,RingWins)));
    if (unsigned(side)<2)
        p.foresight=s_army[side].bonuses.foresight;
}

// The hero's part in a spell. "target" is the stack it hits, if any.
bool spellShare(const hero* h,int spell,const army* target,bool battle,SpellShareResult& r)
{
    memset(&r,0,sizeof(r));
    if (!h || !handles(onSpellShare) || unsigned(h->id)>=kNumHeroes ||
        unsigned(h->hero_class)>=kNumHeroClasses || unsigned(spell)>=kNumSpells)
        return false;
    SpellShare e={{0}};
    adventurer(h,e.leader);
    e.spell=spell;
    e.battle=battle;
    e.week=read(CurrentMagicWeek,0);
    int own=-1;
    e.upgrade=min(1000,max(0,careerValue(h->id,SpellUpgrade+spell)));
    if (battle && gpCombatManager)
        for (int side=0; side<2; ++side) {
            const hero* who=gpCombatManager->Heroes[side];
            if (who==h) {
                own=side;
                officerState(side,e.officer);
            } else if (who && unsigned(who->id)<kNumHeroes && unsigned(who->hero_class)<kNumHeroClasses) {
                e.opposed=1;
                adventurer(who,e.other);
            }
        }
    spellPower(h,own,e.power);
    if (target)
        snapshotEffects(e.effects,*target);
    return emit(e,r);
}

// Towers and moats can deal damage without an attacking stack.
int siegeStrength(const hero* defender,int damage)
{
    if (!defender || damage<0 || !gpCombatManager || !handles(onBattleEstimate))
        return damage;
    combatManager& b=*gpCombatManager;
    const int side=b.Heroes[0]==defender ? 0 : b.Heroes[1]==defender ? 1 : -1;
    if (side<0)
        return damage;
    BattleEstimate e={{{0}}};
    BattleEstimateResult r={0};
    fieldEstimate(e,b,SiegeEstimate,side,NULL,NULL);
    e.artillery.side=side;
    e.hit.base=r.damage=damage;
    return estimateBattle(e,r) ? r.damage : damage;
}

int tentBudget(const hero* who)
{
    Military* m=find(who);
    return m ? m->capacity : -1;
}

void spendTent(const hero* who,int left)
{
    Military* m=find(who);
    if (m)
        m->capacity=left;
}
}
