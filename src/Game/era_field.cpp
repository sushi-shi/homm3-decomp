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
#include "era_career.h"
#include "era_sites.h"
#include "era_skills.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "advmgr.h"
#include "era_field.h"
#include "era_ranks.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static SkillFactorsResult s_factors[4];

void skillFactors(bool load)
{
    memset(s_factors,0,sizeof(s_factors));
    if (load && handles(onSkillFactors))
        for (int id=0; id<4; ++id) {
            SkillFactors e={id};
            emit(e,s_factors[id]);
        }
}

float tunedFactor(int skill,int rank,float original)
{
    if (rank<1 || rank>3)
        return original;
    const SkillFactorsResult& table=s_factors[rank];
    int value=skill==eSecSkillDefense ? table.defense :
              skill==eSecSkillMagicResistance ? table.resistance : table.sorcery;
    return value ? value/100.0f : original;
}

float resistanceSet(const hero* who)
{
    return s_factors[0].setBonus && who->IsWieldingArtifact(eArtifactGarnitureOfInterference) &&
        who->IsWieldingArtifact(eArtifactSurcoatOfCounterpoise) &&
        who->IsWieldingArtifact(eArtifactBootsOfPolarity) ? s_factors[0].setBonus/100.0f : 0.0f;
}

int pathSpeed(int mastery,int actual)
{
    return unsigned(mastery)<4 && actual<8 && s_factors[mastery].minimumSpeed ?
        s_factors[mastery].minimumSpeed : actual;
}

bool counterSpell(hero* enemy)
{
    if (!handles(onCounterSpell) || !enemy || !enemy->SSLevel[eSecSkillEagleEye])
        return false;
    CounterSpell e={enemy->SSLevel[eSecSkillEagleEye],enemy->IsWieldingArtifact(eArtifactBirdOfPerception),
        enemy->IsWieldingArtifact(eArtifactStoicWatchman),enemy->IsWieldingArtifact(eArtifactEmblemOfCognizance),
        SRandom(0,99)};
    CounterSpellResult r={0};
    return emit(e,r) && r.cancel;
}

FieldSkills::FieldSkills()
{
    owners[0]=owners[1]=NULL;
}

void FieldSkills::begin(hero* left,hero* right,armyGroup* attack,armyGroup* defense)
{
    if (!handles(onFieldRescue) && !handles(onSkillClash) && !handles(onSkillLoot))
        return;
    owners[0]=left;
    owners[1]=right;
    groups[0]=attack;
    groups[1]=defense;
    for (int side=0; side<2; ++side) {
        hero* h=owners[side];
        mana[side]=0;
        if (!h)
            continue;
        if (handles(onSkillClash) && owners[1-side] && h->mana>0) {
            SkillClash e={owners[1-side]->SSLevel[eSecSkillMysticism],h->mana};
            SkillClashResult r={0};
            if (emit(e,r) && r.sealed<=h->mana) {
                mana[side]=r.sealed;
                h->mana-=r.sealed;
            }
        }
        if (groups[side])
            for (int i=0; i<7; ++i) {
                units[side][i]=groups[side]->armies[i];
                quantity[side][i]=groups[side]->numTroops[i];
            }
    }
}

void FieldSkills::aid(int side)
{
    hero* who=owners[side];
    if (!handles(onFieldRescue) || !who || who->playerOwner<0 || !groups[side] ||
        !who->IsWieldingArtifact(eArtifactFirstAidTent))
        return;
    armyGroup& group=*groups[side];
    FieldRescue e={who->SSLevel[eSecSkillFirstAid],who->Level,who->IsWieldingArtifact(eArtifactAmmoCart)};
    e.roll=Random(1,50);
    e.first=Random(0,6);
    for (int i=0; i<7; ++i) {
        int type=group.armies[i];
        if (unitAvailable(type) && type==units[side][i] && group.numTroops[i]>0 &&
            group.numTroops[i]<quantity[side][i]) {
            e.losses[i]=quantity[side][i]-group.numTroops[i];
            e.health[i]=akCreatureTypeTraits[type].hitPoints;
        }
    }
    FieldRescueResult r={-1};
    if (emit(e,r) && r.slot>=0 && r.count>0 && r.count<=e.losses[r.slot]) {
        group.numTroops[r.slot]+=r.count;
        syncRanks(group);
    }
}

void FieldSkills::finish(int winner)
{
    if (unsigned(winner)<2 && owners[winner]) {
        aid(winner);
        skillLoot(owners[winner],groups[winner],units[winner],quantity[winner],
                  winner==0,owners[1-winner]!=NULL);
    }
    for (int side=0; side<2; ++side) {
        hero* h=owners[side];
        if (h && mana[side])
            h->mana=short(min(int(SHRT_MAX),int(h->mana)+mana[side]));
        owners[side]=NULL;
    }
}

void battleSkills(combatManager& b)
{
    if (!handles(onLuckyRanks))
        return;
    for (int side=0; side<2; ++side) {
        hero* h=b.Heroes[side];
        if (!h)
            continue;
        LuckyRanks e={h->SSLevel[eSecSkillLuck],h->SSLevel[eSecSkillNavigation],
                      (h->flags&hero::HERO_FLAG_IN_BOAT)!=0};
        if (!e.luck && !(e.aboard && e.navigation))
            continue;
        int i;
        for (i=0; i<3; ++i) {
            e.pick[i]=roll16();
            e.roll[i]=SRandom(1,100);
        }
        for (i=0; i<b.numArmies[side]; ++i) {
            army& a=b.Armies[side][i];
            if (unsigned(a.origPos)<7 && a.numTroops>0 && unitAvailable(a.armyType))
                e.live[a.origPos]=true;
        }
        LuckyRanksResult r={0};
        if (!emit(e,r))
            continue;
        for (i=0; i<b.numArmies[side]; ++i) {
            army& a=b.Armies[side][i];
            if (a.numTroops<=0 || !unitAvailable(a.armyType))
                continue;
            bool fortune=unsigned(a.origPos)<7 && r.fortune[a.origPos];
            int bonus=r.bonus+(fortune ? 2 : 0);
            a.sMonInfo.attackSkill+=bonus;
            a.sMonInfo.defenseSkill+=bonus;
            if (fortune && b.SpellCastWorks(eSpellFortune,side,&a,false,combatManager::eCasterCreature))
                a.SetSpellInfluence(eSpellFortune,100,eMasteryNone,h);
        }
    }
}

static army* s_ballista;
static int s_multiplier;

int volleyDamage(const army* source,int damage)
{
    if (!s_ballista || source!=s_ballista || s_multiplier<1 || damage<=0)
        return damage;
    return damage>INT_MAX/s_multiplier ? INT_MAX : damage*s_multiplier;
}

static void openingShot(combatManager& b,int side,army& ballista,int rank)
{
    OpeningShot e={rank};
    int number=ballista.numTroops;
    ballista.numTroops=1;
    long base=ballista.ComputeBaseDamage(true);
    int other=1-side;
    for (int i=0; i<b.numArmies[other] && i<21; ++i) {
        army& a=b.Armies[other][i];
        if (a.numTroops<=0 || a.armyType==eCreatureArrowTower || a.sMonInfo.hitPoints<=0)
            continue;
        long fire=0;
        int damage=ballista.adjust_damage(&a,base*rank,true,true,ballista.joustBonus,&fire);
        int killed=min(a.numTroops,damage/a.sMonInfo.hitPoints);
        int value=a.sMonInfo.baseFightValue;
        if (value>0 && killed>0)
            e.targets[i]=killed>INT_MAX/value ? INT_MAX : killed*value;
    }
    OpeningShotResult r={-1};
    if (emit(e,r) && r.target>=0 && e.targets[r.target]>0 && r.factor>0) {
        const ECombatSide turn=b.currControl,group=b.currArmyGroup;
        int index=b.currArmyIndex;
        b.currControl=b.currArmyGroup=ECombatSide(side);
        b.currArmyIndex=ballista.index;
        s_ballista=&ballista;
        s_multiplier=r.factor;
        ballista.openingShot(&b.Armies[other][r.target]);
        s_ballista=NULL;
        b.currControl=turn;
        b.currArmyGroup=group;
        b.currArmyIndex=index;
    }
    ballista.numTroops=number;
}

void openingVolley(combatManager& b)
{
    if (!handles(onOpeningShot))
        return;
    for (int side=0; side<2; ++side) {
        hero* owner=b.Heroes[side];
        if (!owner || !owner->IsWieldingArtifact(eArtifactBallista) ||
            !owner->SSLevel[eSecSkillBattlefieldBallistics])
            continue;
        for (int i=0; i<b.numArmies[side]; ++i) {
            army& a=b.Armies[side][i];
            if (a.armyType==eCreatureBallista && a.numTroops>0) {
                openingShot(b,side,a,owner->SSLevel[eSecSkillBattlefieldBallistics]);
                break;
            }
        }
    }
}

static int scoutingCreature(int tier,int random)
{
    int pool[kNumCreatureAndSiegeWeaponTypes],count=0;
    int limit=unitAvailable(eCreatureBloodDragon) ? akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue : INT_MAX;
    for (int i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i) {
        const TCreatureTypeTraits& t=akCreatureTypeTraits[i];
        if (unitAvailable(i) && t.level>=0 && t.level<=tier && t.baseFightValue<limit &&
            (i<174 || i>191) && t.growthRate>0)
            pool[count++]=i;
    }
    return count ? pool[random%count] : -1;
}

static void discover(hero* h,const ScoutStep& e,const ScoutStepResult& r,char* text)
{
    if (r.event==4 && r.quality) {
        int id=randomArtifact(1<<r.quality,false);
        if (unsigned(id)<kNumArtifacts && h->GiveArtifact(type_artifact(TArtifact(id)),false,false))
            sprintf(text,"Scouts found %.120s.",akArtifactTraits[id].m_name);
    } else if (r.event==5 && h->IsWieldingArtifact(eArtifactSpellbook)) {
        int pool[kNumSpells],n=0;
        for (int i=0; i<kNumSpells; ++i)
            if (akSpellTraits[i].m_level>=1 && akSpellTraits[i].m_level<=r.maximum &&
                !gpGame->m_spellDisabledInfo[i] && !h->is_in_spellbook(SpellID(i)))
                pool[n++]=i;
        if (n) {
            int spell=pool[e.roll[2]%n];
            h->AddSpell(spell);
            sprintf(text,"Scouts learned %.120s.",akSpellTraits[spell].m_name);
        }
    } else if (r.event==6 && r.reward && r.quantity) {
        int field=Discoveries+r.reward-1;
        setCareerValue(h->id,field,min(1000,max(0,careerValue(h->id,field))+r.quantity));
        strcpy(text,r.text);
    }
}

bool scoutStep(hero* h)
{
    if (!handles(onScoutStep) || !h || h->playerOwner<0 ||
        h->playerOwner!=giCurPlayer || (h->flags&hero::HERO_FLAG_IN_BOAT))
        return false;
    type_point p=h->get_location();
    if (!p.is_valid())
        return false;
    NewmapCell* tile=gpGame->get_cell(p);
    bool advanced=advancedClasses() && unsigned(h->id)<kNumHeroes;
    if (!h->SSLevel[eSecSkillScouting]) {
        if (!advanced)
            return false;
        int n=h->IsWieldingArtifact(TArtifact(164))+h->IsWieldingArtifact(TArtifact(166))+
              h->IsWieldingArtifact(TArtifact(167));
        if (n<2 && !h->IsWieldingArtifact(eArtifactPendantOfSecondSight))
            return false;
    }
    if (tile->GroundSet>=eTerrainWater || h->obscured_is_trigger() ||
        (tile->type!=HERO && (tile->is_trigger || tile->IsBlocked)))
        return false;
    ScoutStep e={h->SSLevel[eSecSkillScouting],gpGame->IsLocalHuman(h->playerOwner),h->Level,
                 (gpGame->month-1)*4+gpGame->week,Random(0,2399)};
    int i;
    for (i=0; i<3; ++i)
        e.roll[i]=roll16();
    e.localTroop=-1;
    if (advanced) {
        e.hero=h->id;
        e.profession=h->hero_class;
        e.day=gpGame->get_current_turn();
        e.rank=skillRank(h,eSecSkillScouting);
        e.wisdom=skillRank(h,eSecSkillWisdom);
        e.attack=h->GetPrimarySkill(0);
        const THeroSpecificAbility& a=akHeroSpecificAbilities[e.hero];
        e.specialty=a.m_type==eHeroAbilitySecondarySkill && a.m_subject==eSecSkillScouting;
        e.mithril=hasMithril();
        e.seed=roll16();
        for (i=0; i<kNumArtifactSlots; ++i) {
            int id=h->get_artifact(TArtifactSlot(i)).type;
            if (unsigned(id)<kNumArtifactTypes)
                e.worn[id]=1;
        }
        for (i=1; i<=2; ++i) {
            int slot=e.roll[i]%7;
            int id=h->heroArmy.armies[slot];
            if (unitAvailable(id) && h->heroArmy.numTroops[slot]>0) {
                e.localTroop=id;
                break;
            }
        }
    }
    ScoutStepResult r={0};
    r.unit=r.resource=-1;
    if (!emit(e,r))
        return false;
    char text[200]="";
    if (r.mana) {
        h->mana=short(min(int(SHRT_MAX),int(h->mana)+r.mana));
        sprintf(text,"Recovered %d spell points.",r.mana);
    }
    if (r.gold || (r.quantity && r.resource>=0)) {
        int id=r.gold ? GOLD : r.resource;
        int n=r.gold ? r.gold : r.quantity;
        if (id==7 && e.mithril && read(Mithril,h->playerOwner)<=INT_MAX-n) {
            store(Mithril,h->playerOwner,read(Mithril,h->playerOwner)+n);
            strcpy(text,"Scouts found mithril.");
        } else if (unsigned(id)<7 && gpGame->player[h->playerOwner].resources[id]<=INT_MAX-n) {
            h->GiveResource(EGameResource(id),n);
            if (e.human)
                sprintf(text,"Scouts found %d %.100s.",n,gResourceNames[id]);
        }
    }
    if (r.morale && h->moraleBonus<SCHAR_MAX) {
        ++h->moraleBonus;
        strcpy(text,"Morale improves by one.");
    }
    if (r.luck && h->luckBonus<SCHAR_MAX) {
        ++h->luckBonus;
        strcpy(text,"Luck improves by one.");
    }
    if (r.experience && h->experience<=INT_MAX-r.experience) {
        h->GiveExperience(r.experience,1,false);
        sprintf(text,"Gained %d experience.",r.experience);
    }
    if (r.movement && h->currMobility<=INT_MAX-r.movement) {
        h->currMobility+=r.movement;
        sprintf(text,"Gained %d movement points.",r.movement);
    }
    if (r.radius) {
        gpGame->SetVisibility(p.x,p.y,p.z,h->playerOwner,r.radius,false);
        strcpy(text,"Scouts reveal the surrounding area.");
    }
    if (r.event>=4)
        discover(h,e,r,text);
    else if (r.event) {
        int unit=unitAvailable(r.unit) ? r.unit : scoutingCreature(r.tier,e.roll[0]);
        if (unit<0)
            return false;
        const TCreatureTypeTraits& t=akCreatureTypeTraits[unit];
        if (r.event==1) {
            int recruits=t.growthRate+r.drawGrowth;
            if (advanced) {
                if ((e.day<30 && unit>=132 && unit<=135) || (e.day<20 && t.level==6))
                    unit=137;
                else if (e.day<8 && t.level==5)
                    unit=138;
            }
            if (recruits>0 && h->heroArmy.Add(TCreatureType(unit),recruits,-1))
                sprintf(text,"%d %.100s join the army.",recruits,GetArmyName(TCreatureType(unit),recruits));
        } else if (e.human && gpAdvManager) {
            int n=r.event==2 ? t.wanderingLow : t.wanderingHigh;
            if (advanced) {
                int k=unit%14;
                int scale=k<5 ? 7+e.roll[1]%3 : k<10 ? 4+e.roll[1]%3 :
                          k<12 ? 2+e.roll[1]%2 : 1+e.roll[1]%2;
                n=e.level*e.attack*scale/3;
                if (n<50)
                    n=25+e.roll[2]%51;
            }
            if (n<=0)
                return false;
            sprintf(text,"Scouts found %d %.100s. Attack?",n,GetArmyName(TCreatureType(unit),n));
            NormalDialog(text,NORMAL_DIALOG_YESNO,-1,-1,
                         RES_MONSTER,unit,-1,0,-1,0,-1,0);
            if (gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT)
                return false;
            armyGroup enemy;
            enemy.Initialize();
            enemy.Add(TCreatureType(unit),n,0);
            int won=gpAdvManager->DoCombat(p,h,&h->heroArmy,-1,NULL,NULL,&enemy,-1,true,false);
            if (r.prize && won==COMBAT_WINNER_LEFT && h->playerOwner==giCurPlayer) {
                h->AdjustPrimarySkill(r.prize-1,1);
                NormalDialog("Victory increased a primary skill.",NORMAL_DIALOG_DEFAULT,-1,-1,
                             -1,0,-1,0,-1,0,-1,0);
            }
            return true;
        }
    }
    if (text[0] && e.human)
        NormalDialog(text,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    return false;
}
}
