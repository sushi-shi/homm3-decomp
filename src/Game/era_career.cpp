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
#include "era_arcana.h"
#include "era_officers.h"
#include "era_classes.h"
#include "era_career.h"
#include "herotraits.h"
#include "sskilltraits.h"
#include "philai.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

extern THeroTraits g_heroTraitsStorage[kNumHeroPortraits];
namespace Era {
static CareerRatesResult s_rates[6];

const CareerRatesResult& rates(int rank)
{
    return s_rates[unsigned(rank)<6 ? rank : 0];
}

int skillValue(const hero* who, int skill, int original)
{
    if (!advancedClasses() || !who || unsigned(skill)>=kNumSecSkills)
        return original;
    return rates(skillRank(who,skill)).skill[skill];
}

float skillPercent(const hero* who, int skill, float original)
{
    if (!advancedClasses())
        return original;
    return skillValue(who,skill,0)/100.0f;
}

float skillSpecialty()
{
    return advancedClasses() ? rates(0).specialist/100.0f : 0.05f;
}

int volleyRange(const hero* who)
{
    return advancedClasses() && who ? rates(skillRank(who,eSecSkillSiegeBallistics)).aim : 0;
}

int unityBonus(const hero* who)
{
    return advancedClasses() && who ? rates(skillRank(who,eSecSkillLeadership)).unity : 0;
}

bool deployTactics() { return !advancedClasses() || rates(0).deploy!=0; }
bool classicDiplomacy() { return !advancedClasses() || rates(0).recruit!=0; }

int minimumMovement(const hero* h, int base)
{
    return advancedClasses() ? max(base,rates(skillRank(h,eSecSkillPathfinding)).minLand) : base;
}

int teachLevel(const hero* who)
{
    int rank=skillRank(who,eSecSkillMagicScholar);
    return advancedClasses() ? rates(rank).teach : (rank ? rank+1 : 0);
}

int learnLevel(const hero* who)
{
    int rank=skillRank(who,eSecSkillEagleEye);
    return advancedClasses() ? rates(rank).learn : (rank ? rank+1 : 0);
}

static bool specializes(const hero* who, int skill)
{
    const THeroSpecificAbility& a=akHeroSpecificAbilities[who->id];
    return a.m_type==eHeroAbilitySecondarySkill && a.m_subject==skill;
}

int recoverPoints(const hero* who)
{
    int rank=skillRank(who,eSecSkillMysticism);
    int maximum=who->GetMaxMana();
    int points=2+rates(rank).skill[eSecSkillMysticism]+maximum*rates(rank).manaPercent/100;
    if (specializes(who,eSecSkillMysticism))
        points+=who->Level/2;
    if (who->IsWieldingArtifact(eArtifactCharmOfMana)) points+=4;
    if (who->IsWieldingArtifact(eArtifactTalismanOfMana)) points+=6;
    if (who->IsWieldingArtifact(eArtifactMysticOrbOfMana)) points+=8;
    if (who->IsWieldingArtifact(eArtifactWizardsWell)) points+=194+maximum/5;
    return points;
}

void meetScholar(hero* h, hero* other)
{
    if (!advancedClasses() || h==other || h->playerOwner<0 || h->playerOwner!=other->playerOwner)
        return;
    int amount=max(skillValue(h,eSecSkillMagicScholar,0),skillValue(other,eSecSkillMagicScholar,0));
    int pair=min(h->id,other->id)*kNumHeroes+max(h->id,other->id);
    int day=gpGame->get_current_turn()+1;
    if (!amount || read(ScholarDate,pair)==day)
        return;
    store(ScholarDate,pair,day);
    if (specializes(h,eSecSkillMagicScholar)) amount+=1+h->Level/5;
    if (specializes(other,eSecSkillMagicScholar)) amount+=1+other->Level/5;
    for (int i=0; i<2; ++i) {
        hero* who=i ? other : h;
        int cap=min(int(SHRT_MAX),int(who->GetMaxMana()));
        if (who->mana<cap)
            who->mana=short(min(int(who->mana)+amount,cap));
    }
}

static int selectedUndead(const hero* who)
{
    if (!advancedClasses() || !rates(0).raiseOther)
        return 0;
    int index=careerValue(who->id,NecroTarget);
    return unsigned(index)<6 && rates(skillRank(who,eSecSkillNecromancy)).undead[index] ? index : 0;
}

int raisedCreature(const hero* h, int original)
{
    int index=selectedUndead(h);
    return index ? rates(skillRank(h,eSecSkillNecromancy)).undead[index] : original;
}

float raisingFactor(const hero* h, float power)
{
    if (!advancedClasses())
        return power;
    int index=selectedUndead(h);
    int rank=skillRank(h,eSecSkillNecromancy);
    int normal=eCreatureSkeleton;
    if (h->IsWieldingArtifact(eArtifactCloakOfTheUndeadKing))
        normal=rank>=3 ? eCreatureLich : rank>=2 ? eCreatureWight : rank>=1 ? eCreatureZombie : normal;
    if (index && rates(rank).undead[index]!=normal)
        power*=rates(rank).raiseRate[index]/100.0f;
    return power/2;
}

bool chooseUndead(hero* h)
{
    if (!advancedClasses() || !rates(0).raiseOther || !h || !h->SSLevel[eSecSkillNecromancy])
        return false;
    const CareerRatesResult& row=rates(skillRank(h,eSecSkillNecromancy));
    char text[6][100];
    const char* choices[6]={"Normal Necromancy"};
    int ids[6]={0}, n=1;
    for (int i=1; i<6; ++i) {
        if (!row.undead[i] || !unitAvailable(row.undead[i]))
            continue;
        sprintf(text[n],"%.68s (%d%%)",akCreatureTypeTraits[row.undead[i]].m_plural_name,row.raiseRate[i]);
        choices[n]=text[n];
        ids[n++]=i;
    }
    int answer=choose("{Necromancy}\nChoose the creatures to raise. Expert unlocks Walking Dead, Master unlocks Wights and Grandmaster unlocks the rest.",choices,n);
    if (answer>=0)
        setCareerValue(h->id,NecroTarget,ids[answer]);
    return true;
}


// Expert remains the highest rank in the original tables, icon sheets,
// campaign records and save format. Save the two higher ranks separately.
int careerValue(int id, int field)
{
    return unsigned(id)<kNumHeroes && unsigned(field)<CareerSize ?
        read(CareerState,id*512+field) : 0;
}

void setCareerValue(int id, int field, int n)
{
    if (unsigned(id)<kNumHeroes && unsigned(field)<CareerSize)
        store(CareerState,id*512+field,n);
}

void resetCareer(int id)
{
    if (advancedClasses() && unsigned(id)<kNumHeroes)
        for (int i=0; i<CareerSize; ++i)
            if (careerValue(id,i))
                setCareerValue(id,i,0);
}

void moveCareer(int id, bool restore)
{
    if (unsigned(id)>=kNumHeroes)
        return;
    for (int i=id*512; i<id*512+CareerSize; ++i)
        store(restore ? CareerState : CarriedCareer,i,read(restore ? CarriedCareer : CareerState,i));
}

int skillRank(const hero* who, int skill)
{
    if (!who || unsigned(skill)>=kNumSecSkills)
        return 0;
    int ordinary=who->SSLevel[skill];
    if (!advancedClasses() || ordinary!=eMasteryExpert)
        return ordinary;
    int extra=careerValue(who->id,skill);
    return extra==1 || extra==2 ? ordinary+extra : ordinary;
}

void setRank(hero* who, int skill, int level)
{
    if (!who || unsigned(skill)>=kNumSecSkills || unsigned(level)>5)
        return;
    who->SetSS(skill,min(level,3));
    if (advancedClasses())
        setCareerValue(who->id,skill,level>3 && who->SSLevel[skill]==3 ? level-3 : 0);
}

void resetRank(hero* who, int skill)
{
    if (advancedClasses() && skill==eSecSkillNecromancy)
        setCareerValue(who->id,NecroTarget,0);
    if (advancedClasses() && unsigned(skill)<kNumSecSkills)
        setCareerValue(who->id,skill,0);
}

const char* rankName(int rank)
{
    if (rank==4)
        return "Master";
    if (rank==5)
        return "Grandmaster";
    return rank>0 && rank<=3 ? gSecondarySkillLevels[rank-1] : "";
}

static THeroTraits s_templates[kNumHeroes];
static char s_details[kNumSecSkills][2][512];

const char* skillText(const hero* who, int skill)
{
    int rank=skillRank(who,skill);
    if (rank>3 && s_details[skill][rank-4][0])
        return s_details[skill][rank-4];
    return rank>0 ? akSSkillTraits[skill].m_levelDescriptions[min(3,rank)-1] : "";
}

static void applyTemplate(int id, THeroTraits& t)
{
    HeroTemplate e={id};
    HeroTemplateResult r={{t.m_1stSkill,t.m_2ndSkill},
        {t.m_1stSkillLevel,t.m_2ndSkillLevel},t.m_startsWithSpellbook,t.m_startingSpell,
        {t.m_1stStack,t.m_2ndStack,t.m_3rdStack},
        {t.m_1stStackLow,t.m_2ndStackLow,t.m_3rdStackLow},
        {t.m_1stStackHigh,t.m_2ndStackHigh,t.m_3rdStackHigh}};
    if (!emit(e,r))
        return;
    int i;
    for (i=0; i<2; ++i)
        if ((r.skills[i]>=0)!=(r.ranks[i]>0))
            return;
    for (i=0; i<3; ++i) {
        int type=r.unit[i];
        if (type<0)
            continue;
        if ((!unitAvailable(type) && !(i==1 && (type==eCreatureBallista ||
                type==eCreatureFirstAidTent))) || r.low[i]>r.high[i])
            return;
    }
    t.m_1stSkill=TSecondarySkill(r.skills[0]);
    t.m_2ndSkill=TSecondarySkill(r.skills[1]);
    t.m_1stSkillLevel=TSkillMastery(r.ranks[0]);
    t.m_2ndSkillLevel=TSkillMastery(r.ranks[1]);
    t.m_startsWithSpellbook=r.book!=0;
    t.m_startingSpell=SpellID(r.spell);
    t.m_1stStack=TCreatureType(r.unit[0]);
    t.m_2ndStack=TCreatureType(r.unit[1]);
    t.m_3rdStack=TCreatureType(r.unit[2]);
    t.m_1stStackLow=r.low[0]; t.m_1stStackHigh=r.high[0];
    t.m_2ndStackLow=r.low[1]; t.m_2ndStackHigh=r.high[1];
    t.m_3rdStackLow=r.low[2]; t.m_3rdStackHigh=r.high[2];
}

void classTemplates(bool restore)
{
    memset(s_rates,0,sizeof(s_rates));
    if (!restore && handles(onCareerRates))
        for (int rank=0; rank<=5; ++rank) {
            CareerRates e={rank};
            emit(e,s_rates[rank]);
        }
    if (handles(onHeroTemplate)) {
        if (restore)
            memcpy(g_heroTraitsStorage,s_templates,sizeof(s_templates));
        else {
            memcpy(s_templates,g_heroTraitsStorage,sizeof(s_templates));
            for (int i=0; i<kNumHeroes; ++i)
                applyTemplate(i,g_heroTraitsStorage[i]);
        }
    }
    if (!restore && handles(onSkillStudy))
        for (int skill=0; skill<kNumSecSkills; ++skill)
            for (int j=0; j<2; ++j) {
                SkillStudy e={skill,4+j};
                SkillStudyResult r={0};
                emit(e,r);
                strcpy(s_details[skill][j],r.text);
            }
}

static bool eligible(const hero* h)
{
    return advancedClasses() && h && unsigned(h->id)<kNumHeroes &&
           unsigned(h->hero_class)<kNumHeroClasses;
}

void getCareer(const hero* h, Career& state)
{
    memset(&state,0,sizeof(state));
    if (!h)
        return;
    if (eligible(h)) {
        int path=careerValue(h->id,ActivePath);
        int level=careerValue(h->id,ActiveLevel);
        if (unsigned(path)<=6 && unsigned(level)<=5) {
            state.path=path;
            state.level=level;
        }
    }
    for (int i=0; i<kNumSecSkills; ++i)
        state.skills[i]=skillRank(h,i);
}

static bool evaluate(const hero* h, CareerReviewResult& r, int answer=-1)
{
    if (!eligible(h))
        return false;
    int id=h->id;
    CareerReview e={id,h->hero_class,h->Level,
        unsigned(h->playerOwner)<kNumPlayers && gpGame->IsHuman(h->playerOwner),maxSkills()};
    for (int i=0; i<kNumSecSkills; ++i)
        e.skills[i]=skillRank(h,i);
    e.chosen=careerValue(id,ChosenPath);
    if (unsigned(e.chosen)>6)
        e.chosen=0;
    e.wait=careerValue(id,DelayedChoice)>h->Level;
    e.answer=answer;
    for (int slot=0; slot<kNumArtifactSlots; ++slot) {
        int item=h->get_artifact(TArtifactSlot(slot)).type;
        if (unsigned(item)<kNumArtifactTypes)
            e.worn[item]=1;
    }
    e.medals=careerValue(id,ClassMedals)&7;
    e.battles=max(0,careerValue(id,BattlesWon));
    e.defeated=max(0,careerValue(id,HeroesDefeated));
    e.commander=careerValue(id,CommanderPath);
    e.kills=max(0,careerValue(id,CommanderKills));
    memset(&r,0,sizeof(r));
    return emit(e,r);
}


void adventurer(const hero* who, Adventurer& info)
{
    info.hero=who->id;
    int j;
    for (j=0; j<3; ++j)
        info.victories[j]=min(999,max(0,careerValue(who->id,SetVictories+j)));
    for (j=0; j<6; ++j)
        info.discoveries[j]=min(1000,max(0,careerValue(who->id,Discoveries+j)));
    info.profession=who->hero_class;
    info.level=who->Level;
    info.human=unsigned(who->playerOwner)<kNumPlayers && gpGame->IsHuman(who->playerOwner);
    const THeroSpecificAbility& a=akHeroSpecificAbilities[who->id];
    info.specialty=a.m_type==eHeroAbilitySecondarySkill && unsigned(a.m_subject)<kNumSecSkills ? a.m_subject : -1;
    info.spellSpecialty=a.m_type==eHeroAbilitySpell && unsigned(a.m_subject)<kNumSpells ? a.m_subject : -1;
    getCareer(who,info.career);
    int i;
    for (i=0; i<kNumArtifactSlots; ++i) {
        int type=who->get_artifact(TArtifactSlot(i)).type;
        if (unsigned(type)<kNumArtifactTypes)
            info.worn[type]=1;
    }
    for (i=0; i<4; ++i)
        info.primary[i]=who->GetPrimarySkill(i);
    CareerReviewResult r;
    if (evaluate(who,r))
        memcpy(info.points,r.points,sizeof(r.points));
    info.commander=careerValue(who->id,CommanderPath);
    info.kills=max(0,careerValue(who->id,CommanderKills));
}

static bool localHero(const hero* h)
{
    return !gbInNewGameSetup && unsigned(h->playerOwner)<kNumPlayers && gpGame->IsLocalHuman(h->playerOwner);
}

static bool review(hero* h, bool interactive, CareerReviewResult& r)
{
    if (!evaluate(h,r))
        return false;
    int id=h->id;
    bool ask=interactive && localHero(h);
    if (r.ask && ask) {
        static const char* names[]={"", "Warrior","Mage","Battlemage","Adventurer","Hunter","Druid"};
        const char* labels[8];
        int codes[8], n=0;
        static const int order[]={1,2,4,3,5,6};
        for (int i=0; i<6; ++i) {
            int path=order[i];
            if (r.candidates[path]) {
                labels[n]=names[path];
                codes[n++]=path;
            }
        }
        labels[n]="Decide in two levels"; codes[n++]=-2;
        if (n<7) {
            labels[n]="Decide in five levels"; codes[n++]=-5;
        }
        labels[n]="Keep the current class"; codes[n++]=-1000;
        char question[180];
        sprintf(question,"{%s}  Choose a class\nWarrior %d    Mage %d    Adventurer %d",
                h->name,r.points[0],r.points[1],r.points[2]);
        int selected=choose(question,labels,n);
        int answer=selected>=0 ? codes[selected] : -2;
        if (answer<0)
            setCareerValue(id,DelayedChoice,h->Level-answer);
        else if (!evaluate(h,r,answer))
            return false;
    }
    bool changed=careerValue(id,ActivePath)!=r.path || careerValue(id,ActiveLevel)!=r.level;
    setCareerValue(id,ChosenPath,r.chosen);
    setCareerValue(id,ActivePath,r.path);
    setCareerValue(id,ActiveLevel,r.level);
    if (ask && changed && r.path)
        NormalDialog(r.sheet,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    return true;
}

void reviewCareer(hero* who, bool interactive)
{
    CareerReviewResult r;
    review(who,interactive,r);
}

const char* occupation(const hero* who)
{
    static char titles[kNumHeroes][36];
    CareerReviewResult r;
    if (!evaluate(who,r) || !r.title[0])
        return NULL;
    strcpy(titles[who->id],r.title);
    return titles[who->id];
}

bool careerInfo(hero* who, int view)
{
    CareerReviewResult r;
    if (!review(who,true,r))
        return false;
    if (view==3)
        return spellStudy(who);
    if (view==2 && officerPanel(who))
        return true;
    if (view==2) {
        std::string list;
        for (int skill=0; skill<kNumSecSkills; ++skill) {
            int rank=skillRank(who,skill);
            if (rank<4)
                continue;
            list+=rankName(rank);
            list+=" ";
            list+=akSSkillTraits[skill].m_name;
            list+="\n";
        }
        if (list.empty())
            list="No Master or Grandmaster skills yet.";
        NormalDialog(list.c_str(),NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    } else
        NormalDialog(view==0 ? r.sheet : r.details,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    return true;
}

static void levelEvent(hero* who, int phase, CareerLevel& e)
{
    e.hero=who->id;
    e.profession=who->hero_class;
    e.level=who->Level;
    e.human=gpGame->IsHuman(who->playerOwner);
    getCareer(who,e.career);
    e.limit=maxSkills();
    e.phase=phase;
    int i;
    for (i=0; i<kNumSecSkills; ++i)
        e.banned[i]=gpGame->m_ssDisabled[i];
    for (i=phase*3; i<phase*3+3; ++i)
        e.roll[i]=SRandom(0,32767);
}

// Use the game's weighted draws and due Wisdom/school offers. Feed only the
// draw a view of promotable Expert skills, leaving real skills unchanged.
void prepareLevel(hero* who, int& primary, signed char* levels)
{
    memcpy(levels,who->SSLevel,sizeof(who->SSLevel));
    if (who->playerOwner<0 || gbInNewGameSetup)
        return;
    CareerReviewResult r;
    if (!review(who,true,r))
        return;
    for (int i=0; i<kNumSecSkills; ++i)
        if (r.permitted[i] && levels[i]==3 && skillRank(who,i)<5)
            levels[i]=2;
    CareerLevel e={0};
    levelEvent(who,0,e);
    CareerLevelResult result={primary,{-1,-1,-1}};
    if (emit(e,result)) {
        primary=result.stat;
        if (result.power && who->GetStoredPrimarySkill(ePriSkillPower)<=127-result.power)
            who->AdjustPrimarySkill(ePriSkillPower,result.power);
    }
}

bool careerPromotion(hero* who, int primary, int first, int second, const signed char* levels)
{
    if (!eligible(who) || gbInNewGameSetup || who->playerOwner<0)
        return false;
    CareerLevel e={0};
    levelEvent(who,1,e);
    int i;
    for (i=0; i<kNumSecSkills; ++i)
        if (who->SSLevel[i])
            e.banned[i]=levels[i]>=3;
    CareerLevelResult r={max(primary,0),{first,second,-1}};
    // Never pass a promotable Expert back to the original three-rank dialog,
    // even when a rule rejects the event. The native offers remain valid.
    emit(e,r);
    int n=0;
    for (i=0; i<3; ++i) {
        int sk=r.options[i];
        if (sk<0 || e.banned[sk] || levels[sk]>=3 || skillRank(who,sk)>=5 ||
            (!levels[sk] && who->numSSs>=e.limit))
            continue;
        int j;
        for (j=0; j<n && sk!=r.options[j]; ++j) {}
        if (j==n)
            r.options[n++]=sk;
    }
    int choice=0;
    if (localHero(who)) {
        char title[250], labels[3][110];
        const char* names[3];
        const char* details[3];
        sprintf(title,"{%s}   Level %d\n%s%s\n%s",who->name,who->Level,
                primary>=0 ? gStatNames[primary] : "Primary point saved",primary>=0 ? " +1" : "",
                n ? "Choose a skill. Right-click for details." : "No skills to learn.");
        for (i=0; i<n; ++i) {
            int sk=r.options[i], next=skillRank(who,sk)+1;
            sprintf(labels[i],"%.40s %.60s",rankName(next),akSSkillTraits[sk].m_name);
            names[i]=labels[i];
            details[i]=next>3 ? s_details[sk][next-4] : akSSkillTraits[sk].m_levelDescriptions[next-1];
        }
        if (n) {
            int pick=chooseDetails(title,names,n,details);
            if (pick>=0)
                choice=pick;
        } else
            NormalDialog(title,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    } else {
        for (i=1; i<n; ++i) {
            int candidate=r.options[i], selected=r.options[choice];
            // The original AI evaluator only accepts Basic to Expert offers.
            if (who->SSLevel[candidate]==3 || (who->SSLevel[selected]<3 &&
                AI_choose_secondary_skill(who,TSecondarySkill(selected),TSecondarySkill(candidate),true)==candidate))
                choice=i;
        }
    }
    if (n) {
        int skill=r.options[choice];
        setRank(who,skill,skillRank(who,skill)+1);
        if (skill==eSecSkillWisdom)
            who->lastWisdom=who->Level;
        if (skill>=eSecSkillSchoolOfFireMagic && skill<=eSecSkillSchoolOfEarthMagic)
            who->last_magic_school_level=who->Level;
    }
    reviewCareer(who,true);
    return true;
}
}
