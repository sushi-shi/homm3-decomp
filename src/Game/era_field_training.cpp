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
#include "spelldefs.h"
#include "spells.h"
#include "soundmgr.h"
#include "era_career.h"
#include "era_field_training.h"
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
// The rays of Eagle Eye are over in this battle (Magic_Artillery_Shoot_Flag).
static bool s_rays;

static Military* find(const hero* who)
{
    if (!who || !advancedClasses())
        return NULL;
    for (int i=0; i<2; ++i)
        if (who==s_army[i].owner)
            return s_army+i;
    return NULL;
}

const BattleTrainingResult* fieldBonuses(const hero* who)
{
    Military* m=find(who);
    return m ? &m->bonuses : NULL;
}

static void fieldEstimate(BattleEstimate& e,const combatManager& b,DamageStep step,
                          int side,const army* source,const army* target)
{
    e.hit.step=step;
    e.hit.spell=e.hit.selection=-1;
    snapshotBattle(e.hit.battle,b);
    snapshotImpact(e.hit.impact,source,target);
    snapshotDamageTeam(e.hit.teams[0],0,&b);
    snapshotDamageTeam(e.hit.teams[1],1,&b);
    e.hit.caster=e.hit.teams[side].leader;
    e.hit.guard=e.hit.teams[1-side].leader;
}

// A stack keeps its own luck through a multi-target attack or retaliation.
struct StrikeLuck {
    int generation;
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

static void rollLuck(combatManager& b,army* a,int roll,StrikeLuck& result)
{
    result.generation=stackGeneration(*a);
    const int luck=a->takeLuck();
    if (!result.generation || !luck || unsigned(a->group)>=2)
        return;
    BattleEstimate e={{{0}}};
    BattleEstimateResult r={0};
    fieldEstimate(e,b,StrikeFortune,a->group,a,NULL);
    e.luck=luck;
    BattleActor& source=e.hit.impact.source;
    strncpy(source.name,akCreatureTypeTraits[a->armyType].m_plural_name,sizeof(source.name)-1);
    if (estimateBattle(e,r) && roll<r.chance && stackGeneration(*a)==result.generation) {
        result.damage=luck>0 ? r.damage : -1;
        strncpy(result.message,r.help,sizeof(result.message)-1);
    }
}

// Before a stack walks up or shoots, both sides draw. The game's own roll
// finds no luck afterwards. NULL stands for any other action.
void castLots(combatManager& b,army* source,int targetHex,bool shot)
{
    memset(&s_lots,0,sizeof(s_lots));
    if (!advancedClasses() || !source || !handles(onBattleEstimate) || !b.ValidHex(targetHex) || source->numTroops<1)
        return;
    int type=source->armyType;
    if (type==eCreatureCatapult || type==eCreatureFirstAidTent || type==eCreatureAmmoCart || type==eCreatureArrowTower)
        return;
    army* target=b.cell[targetHex].get_army();
    if (!target || (!source->hasLuck() && !target->hasLuck()))
        return;
    const int roll=SRandom(0,99), answer=SRandom(0,99);
    rollLuck(b,source,roll,s_lots.attack);
    rollLuck(b,target,answer,s_lots.answer);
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
    return advancedClasses() && unsigned(a->group)<2 ? s_army[1-a->group].bonuses.omen : 0;
}

// Remember the resurrection ceiling from before each opening volley.
struct Volley {
    int index, generation, type, count;
};
static Volley s_volley[2];
static int s_shot;

static const int kStageStacks=21;
// The names and the order of the choices in schema.py.
enum Moment { momentField, momentVisible, momentDeployed, momentOpening, momentFirst, momentLast, momentSecond };
enum Scope { scopeNone, scopeMachines, scopeArmy, scopeTroops };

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
    if (cell<0 || cell>186 || !b.cell[cell].HasArmy() || b.cell[cell].armyIndex>=kStageStacks)
        return -1;
    return b.cell[cell].armyGroup*kStageStacks+b.cell[cell].armyIndex;
}

static bool reaches(const StageSpell& c,int type)
{
    const bool machine=type>=eCreatureCatapult && type<=eCreatureAmmoCart;
    switch (c.scope) {
    case scopeMachines: return machine;
    case scopeArmy: return !machine;
    case scopeTroops: return type<eCreatureCatapult || type>eCreatureArrowTower;
    default: return false;
    }
}

static void enchant(combatManager& b,const StageSpell& c)
{
    for (int i=0; i<b.numArmies[c.side] && i<kStageStacks; ++i) {
        army& a=b.Armies[c.side][i];
        if (a.numTroops<1 || !reaches(c,a.armyType))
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
    if (!advancedClasses() || !handles(onBattleStage))
        return;
    // Two adventurers and 42 stacks are too large for the game's stack.
    static BattleStage e;
    static BattleStageResult r;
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
            if (h && unsigned(a.armyType)<kNumCreatureAndSiegeWeaponTypes)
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
        t.m_numSpells=max(0,n.casts);
        t.numShots=max(0,n.shots);
        trait(t,creatureShootingArmy,n.shooter!=0);
        trait(t,creatureUndead,n.undead!=0);
        trait(t,creatureMultiHeaded,n.circling!=0);
        trait(t,creatureNoMorale,n.steady!=0);
    }
    for (i=0; i<16; ++i)
        if (r.casts[i].scope!=scopeNone)
            enchant(b,r.casts[i]);
    // 32533-32538. The aura visits each neighbouring hex in order. Even
    // the same stack can receive its bonus and animation more than once.
    for (i=0; i<36; ++i) {
        const MachineAura& aura=r.auras[i];
        const int slot=e.beside[i];
        if (slot<0 || (!aura.bonus && !aura.glow))
            continue;
        army& a=b.Armies[slot/kStageStacks][slot%kStageStacks];
        a.sMonInfo.attackSkill+=aura.bonus;
        a.sMonInfo.defenseSkill+=aura.bonus;
        if (aura.glow && !b.IsQuickCombat() && a.numTroops>0)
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
            // 6912. The table of bonuses keeps the points of an attacker with a tent.
            if (!side && b.Heroes[0] && r.budget[0]>0)
                setCareerValue(b.Heroes[0]->id,TentCapacity,r.budget[0]);
        }
    }
    if (r.sound[0] && !b.IsQuickCombat())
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

// 17464 Slava's Ring of Power.
static void casterRing(combatManager& b)
{
    for (int side=0; side<2; ++side)
        if (b.Heroes[side] && b.Heroes[side]->IsWieldingArtifact(TArtifact(155)))
            for (int i=0; i<b.numArmies[side] && i<21; ++i)
                if (b.Armies[side][i].sMonInfo.m_numSpells>0)
                    ++b.Armies[side][i].sMonInfo.m_numSpells;
}

void clearTraining()
{
    clearCasts();
    memset(&s_lots,0,sizeof(s_lots));
    memset(s_army,0,sizeof(s_army));
    memset(s_volley,0,sizeof(s_volley));
    s_rays=false;
}

void fieldTraining(combatManager& b)
{
    clearTraining();
    castField(b);
    if (!advancedClasses() || !handles(onBattleTraining)) {
        fieldDeployment(b);
        return;
    }
    battleOwners(b.Heroes[0],b.Heroes[1]);
    for (int side=0; side<2; ++side) {
        hero* h=b.Heroes[side];
        if (!h || unsigned(h->id)>=kNumHeroes || unsigned(h->hero_class)>=kNumHeroClasses)
            continue;
        BattleTraining e={{0}};
        adventurer(h,e.leader);
        e.specialtyKind=akHeroSpecificAbilities[h->id].m_type;
        e.specialtySubject=akHeroSpecificAbilities[h->id].m_subject;
        engineering(h,e.plan);
        e.enemy=b.Heroes[1-side]!=NULL;
        e.week=read(CurrentMagicWeek,0);
        e.attack=!side;
        for (int spell=15; spell<=23; ++spell)
            e.knownDamage[spell-15]=h->is_in_spellbook(SpellID(spell))!=0;
        Military& field=s_army[side];
        BattleTrainingResult& r=field.bonuses;
        if (!emit(e,r))
            continue;
        field.owner=h;
    }
    stage(b,momentField);
    fieldDeployment(b);
    casterRing(b);
}

// ACM_Generate_Random_Stack skips the machines, the towers and the unused
// elemental slot 124. Give every remaining stack one possible draw.
static army* openingTarget(combatManager& b,int side)
{
    int targets[21], n=0, other=1-side;
    for (int i=0; i<b.numArmies[other] && i<21; ++i) {
        army& a=b.Armies[other][i];
        if (a.armyType!=124 && a.numTroops>0 && (a.armyType<eCreatureCatapult || a.armyType>eCreatureArrowTower))
            targets[n++]=i;
    }
    return n ? &b.Armies[other][targets[SRandom(0,n-1)]] : NULL;
}

// ACM_KillWithArtillery: a real shot of the Ballista with the damage of the
// Artillery skill. The dead cannot rise again in this battle.
static void openingArtillery(combatManager& b,int side,const BattleTrainingResult& bonus)
{
    if (bonus.volleyMax<1)
        return;
    for (int i=0; i<b.numArmies[side] && i<21; ++i) {
        army& machine=b.Armies[side][i];
        if (machine.armyType!=eCreatureBallista || machine.numTroops<1)
            continue;
        army* target=openingTarget(b,side);
        if (!target)
            continue;
        const ECombatSide turn=b.currControl,group=b.currArmyGroup;
        const int index=b.currArmyIndex, hex=b.giNextActionGridIndex;
        army* selector=b.m_selectorArmy;
        const int before=target->numTroops;
        b.giNextActionGridIndex=target->gridIndex;
        b.currControl=b.currArmyGroup=ECombatSide(side);
        b.currArmyIndex=machine.index;
        b.m_selectorArmy=&machine;
        machine.groupToAttack=target->group;
        machine.indexToAttack=target->index;
        machine.targetCellIndex=target->gridIndex;
        Volley& volley=s_volley[side];
        volley.index=target->index;
        volley.generation=stackGeneration(*target);
        volley.type=target->armyType;
        volley.count=target->origNumTroops;
        int shots=b.Heroes[side]->IsWieldingArtifact(TArtifact(142)) ? 2 : 1;
        for (int shot=0; shot<shots && target->numTroops>0; ++shot) {
            s_shot=SRandom(bonus.volleyMin,bonus.volleyMax);
            machine.openingShot(target);
            s_shot=0;
        }
        if (volley.generation==stackGeneration(*target))
            target->origNumTroops-=before-target->numTroops;
        b.giNextActionGridIndex=hex;
        b.currControl=turn;
        b.currArmyGroup=group;
        b.currArmyIndex=index;
        b.m_selectorArmy=selector;
        // ACM_KillWithArtillery (5936) chooses again after the shot.
        // Its victim might have been due to move first. This also redraws
        // the controls for the selected stack without a morale check.
        b.NextArmy(false);
        return;
    }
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

static bool guarded(const hero* enemy)
{
    return enemy && enemy->IsWieldingArtifact(eArtifactEmblemOfCognizance);
}

// Magic_Artillery_Shoot1, the ray of the Eagle Eye skill. It always leaves
// one hit point.
static void openingBolt(combatManager& b,int side,const BattleTrainingResult& bonus)
{
    if (!bonus.boltTimes)
        return;
    const bool blocked=guarded(b.Heroes[1-side]);
    // 5116. The ordinary draw precedes the battle draw for the target,
    // even if all the opposing creatures are ineligible.
    const int roll=blocked ? 0 : Random(0,49);
    army* target=blocked ? NULL : openingTarget(b,side);
    if (!target && !blocked)
        return;
    BattleEstimate e={{{0}}};
    BattleEstimateResult r={0};
    fieldEstimate(e,b,MagicArtillery,side,NULL,target);
    e.hit.base=roll;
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
    if (!b.IsQuickCombat()) {
        launch_sample("mag_ray.wav");
        b.SpellEffect(49,target,100,false);
        logNotice(r.help);
    }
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
            openingBolt(b,side,s_army[side].bonuses);
}

void deployTraining(combatManager& b)
{
    stage(b,momentDeployed);
}

void trainingRound(combatManager& b,bool afterTactics)
{
    if (!advancedClasses())
        return;
    castRound(b);
    if (roundNow()==1)
        stage(b,momentSecond);
    if (roundNow()) {
        masterRound(b);
        return;
    }
    stage(b,momentOpening);
    int side;
    for (side=0; side<2; ++side)
        if (s_army[side].owner && !guarded(b.Heroes[1-side]))
            openingArtillery(b,side,s_army[side].bonuses);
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
    if (!advancedClasses() || !h || !handles(onSpellShare) || unsigned(h->id)>=kNumHeroes ||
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
            } else if (who && unsigned(who->id)<kNumHeroes) {
                e.opposed=1;
                adventurer(who,e.other);
            }
        }
    spellPower(h,own,e.power);
    e.shocked=target && target->get_spell_time(eSpellChainLightning)>0;
    return emit(e,r);
}

// The engine already supplies the second shot from Advanced Artillery on.
// Only the remainder of the displayed volley needs extra attacks.
int extraBallistaShots(const hero* who)
{
    const BattleTrainingResult* stats=fieldBonuses(who);
    if (!stats)
        return 0;
    const int base=who->SSLevel[eSecSkillBattlefieldBallistics]>eMasteryBasic ? 2 : 1;
    return max(0,stats->shots-base);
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
