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
#include "era_commanders.h"
#include "era_actor.h"
#include "era_changes.h"
#include "era_hero_view.h"
#include "era_inventory.h"
#include "era_classes.h"
#include "era_career.h"
#include "era_engineering.h"
#include "era_field_training.h"
#include "era_hits.h"
#include "era_actions.h"
#include "era_strikes.h"
#include "era_damage.h"
#include "era_rounds.h"
#include "era_mastery.h"
#include "era_arcana.h"
#include "era_window.h"
#include "era_officers.h"
#include "era_profile.h"
#include "era_relics.h"
#include "era_specialist.h"
#include "soundmgr.h"
#include "era_site_battle.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <memory>
#include <string.h>

extern TSpellTraits g_spellTraitsImp[kNumSpellsAndCreatureEffects];

namespace Era {

static bool localOfficer(const hero* h)
{
    return h && unsigned(h->playerOwner)<kNumPlayers && gpGame->IsLocalHuman(h->playerOwner);
}

static void message(const char* text)
{
    if (text[0])
        NormalDialog(text,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

// A new Commander starts without a class or the former one's passives.
// Revival keeps the same career.
void forgetOfficer(int id)
{
    int i;
    for (i=0; i<kNumSpells; ++i)
        setCareerValue(id,SpellPurchase+i,0);
    for (i=0; i<8; ++i)
        setCareerValue(id,AncientTraining+i,0);
    setCareerValue(id,AncientTotal,0);
    setCareerValue(id,OpalVisits,0);
    setCareerValue(id,OfficerSpellId,0);
    setCareerValue(id,CommanderKills,0);
    setCareerValue(id,CommanderPath,0);
    setCareerValue(id,InheritedPath,0);
    setCareerValue(id,SecondPassive,0);
}

// Existing profiles store the two unlock bits under these legacy section
// names. The rules decide which paths an unlock makes available.
static const char* s_secrets[2]={"Fire Mage","Ancient"};

static void unlockFile(char* path)
{
    const char* dir=profileDirectory();
    sprintf(path,"%s\\WoG.ini",dir && strlen(dir)+10<MAX_PATH ? dir : ".");
}

// The two section names and values are part of the WoG.ini file format.
void greetings()
{
    static const char* const versions[2]={"ACM Update 1.07","ACM Update 1.09"};
    static const char* const marks[2]={"message shown","message shown2"};
    if (!handles(onGreeting))
        return;
    char path[MAX_PATH],value[32];
    unlockFile(path);
    Greeting e={{0}};
    static GreetingResult r;
    memset(&r,0,sizeof(r));
    int i;
    for (i=0; i<2; ++i) {
        e.shown[i]=GetPrivateProfileStringA(versions[i],"1","",value,sizeof(value),path)!=0;
        r.unit[i]=-1;
    }
    if (!emit(e,r))
        return;
    for (i=0; i<2; ++i) {
        if (!r.text[i][0])
            continue;
        if (r.unit[i]>=0)
            NormalDialog(r.text[i],NORMAL_DIALOG_DEFAULT,-1,-1,RES_MONSTER,r.unit[i],-1,0,-1,0,-1,0);
        else
            message(r.text[i]);
        if (!WritePrivateProfileStringA(versions[i],"1",marks[i],path))
            report("The greeting cannot be marked as shown in WoG.ini");
    }
}

// OnGameEnter (34794) checks the profile again, including on loading a
// game saved before the player unlocked a class in another game.
static int s_knownClasses=-1;

void resetSecretClasses()
{
    s_knownClasses=-1;
}

int secretClasses()
{
    if (s_knownClasses<0) {
        char path[MAX_PATH],value[16];
        unlockFile(path);
        s_knownClasses=0;
        for (int i=0; i<2; ++i)
            if (GetPrivateProfileStringA(s_secrets[i],"1","",value,sizeof(value),path))
                s_knownClasses|=1<<i;
    }
    int bits=(read(OfficerUnlock,0)|s_knownClasses)&3;
    if (bits!=read(OfficerUnlock,0))
        store(OfficerUnlock,0,bits);
    return bits;
}

static void secret(int kind,int number)
{
    OfficerSecret e={kind};
    OfficerSecretResult r={0};
    if (!handles(onOfficerSecret))
        return;
    e.unlock=secretClasses();
    e.number=number;
    e.clicks=read(OfficerUnlock,1);
    e.sum=read(OfficerUnlock,2);
    r.unlock=e.unlock;
    r.clicks=e.clicks;
    r.sum=e.sum;
    if (!emit(e,r) || (r.unlock&e.unlock)!=e.unlock)
        return;
    store(OfficerUnlock,1,r.clicks);
    store(OfficerUnlock,2,r.sum);
    if (r.music[0])
        launch_sample(r.music);
    if (r.unlock!=e.unlock) {
        store(OfficerUnlock,0,r.unlock);
        char path[MAX_PATH];
        unlockFile(path);
        for (int i=0; i<2; ++i)
            if ((r.unlock&~e.unlock&1<<i) && !WritePrivateProfileStringA(s_secrets[i],"1","Unlocked",path))
                report("The unlocked commander class cannot be written to WoG.ini");
    }
    if (r.sound[0])
        launch_sample(r.sound);
    if (r.picture)
        NormalDialog(r.message,NORMAL_DIALOG_DEFAULT,-1,-1,RES_MONSTER,1<<16|r.unit,-1,0,-1,0,-1,0);
    else
        message(r.message);
}

// 34886 a riddle of the Ancient stands on every obelisk.
void officerClue(int number)
{
    secret(2,number);
}

// 34785 after a battle.
void officerSecrets(hero* const* sides)
{
    if (!handles(onOfficerSecret))
        return;
    for (int i=0; i<2; ++i)
        if (localOfficer(sides[i]))
            secret(0,careerValue(sides[i]->id,CommanderKills));
}

// 18547 a crystal of opal.
void officerOpal(const hero* who)
{
    if (who && handles(onOfficerCareer))
        countCareer(who->id,OpalVisits,1);
}

// A progression rule can use the saved path, credits and skill ranks
// without supplying a separate percentage table.
static void baseCareer(OfficerCareerResult& r)
{
    memset(&r,0,sizeof(r));
    r.maximum=9999;
    r.spell=-1;
    for (int i=0; i<8; ++i)
        r.traits[i]=100;
}

static bool career(const hero* h,Commander npc,OfficerCareerResult& r)
{
    if (!h || unsigned(h->id)>=kNumHeroes || unsigned(h->hero_class)>=kNumHeroClasses)
        return false;
    if (!handles(onOfficerCareer)) {
        baseCareer(r);
        return handles(onOfficerGrowth) || handles(onOfficerSpell) || handles(onOfficerAura);
    }
    OfficerCareer e={{0}};
    npc.abilities|=commandAbility(*h);
    adventurer(h,e.leader);
    e.npc=npc;
    for (int i=0; i<8; ++i)
        e.ancient[i]=min(50000,max(0,careerValue(h->id,AncientTraining+i)));
    e.inherited=careerValue(h->id,InheritedPath);
    e.opal=careerValue(h->id,OpalVisits);
    e.pendant=careerValue(h->id,GearWins+4);
    const int chosen=careerValue(h->id,OfficerSpellId);
    e.selected=chosen>0 && chosen<=kNumSpells && careerValue(h->id,SpellPurchase+chosen-1) ? chosen-1 : -1;
    return emit(e,r);
}

static void profile(const hero* who,const Commander& npc,const OfficerCareerResult& r,Officer& o)
{
    o.path=careerValue(who->id,CommanderPath);
    o.kills=careerValue(who->id,CommanderKills);
    o.maximum=r.maximum;
    o.master=r.master;
    o.level=npc.level+1;
    o.hero=who->id;
    o.experienceLevel=who->Level;
    o.magic=npc.skills[4];
    o.faction=npc.faction;
    o.spell=r.spell;
    o.second=careerValue(who->id,SecondPassive)&511;
    o.inherited=careerValue(who->id,InheritedPath);
    o.total=careerValue(who->id,AncientTotal);
    o.reserve=false;
    o.constant=r.constant;
    o.dwarf=r.dwarf;
    o.golem=r.golem;
    memcpy(o.traits,r.traits,sizeof(o.traits));
}

static bool describe(hero* who,Officer& o,Commander* npc=NULL)
{
    Commander c;
    OfficerCareerResult r={0};
    if (!who || !commanderState(who,c) || !c.status || !career(who,c,r))
        return false;
    if (npc)
        *npc=c;
    profile(who,c,r,o);
    return true;
}

bool officerOf(const hero* who,Officer& o)
{
    return describe(const_cast<hero*>(who),o);
}

bool officerRecord(hero& who,Commander& c,Officer& o)
{
    OfficerCareerResult r={0};
    commanderRecord(&who,c);
    if (!career(&who,c,r))
        return false;
    profile(&who,c,r,o);
    return true;
}

enum { growthKill, growthPick, growthBurst, growthWear, growthCast };
enum { stepNothing, stepFirst, stepPromotion, stepPassive };

// 12367 Com_Opt.txt and 36030 Com_Opt2.txt. Each class has a name above its
// picture and a box below it.
//
//   +--------------------+     +--------------------------------+
//   |        title       |     |   title, text, former class    |
//   |  [1]   [2]   [3]   |     |  1: [11][21] 2: [12][22]  3:.. |
//   |   o     o     o    |     |       o   o       o   o        |
//   |  [4]   [5]   [6]   |     |  4: ...      5: ...       6:.. |
//   |  [7]   [8]   [9]   |     |  7: ...      8: [18][28][19]   |
//   |        [OK]        |     |                          [29]  |
//   +--------------------+     +--------------------------------+
class PathWindow : public WindowDriver {
    enum { Name=20, Box=40, Title=60, Info=62, Former=63, Base=120, Okay=30722 };
    Officer& m_officer;
    OfficerMenu& m_question;
    const OfficerMenuResult& m_words;
    int m_chosen;

    bool first() const { return m_question.step==stepFirst; }
    int count() const { return first() ? 9 : 18; }
    int classOf(int place) const { return m_words.places[place].path; }

    void about(int id, bool former) const
    {
        if (!id)
            return;
        static OfficerMenuResult words;
        memset(&words,0,sizeof(words));
        OfficerMenu e=m_question;
        e.about=id;
        if (unsigned(m_officer.spell)<kNumSpells)
            strncpy(e.spell,akSpellTraits[m_officer.spell].m_name,sizeof(e.spell)-1);
        if (former)
            e.step=stepFirst;
        if (!emit(e,words))
            return;
        // The text, two columns of numbers, their heading, what the class can do.
        const char* texts[5];
        for (int i=0; i<5; ++i)
            texts[i]=words.page[i];
        showTexts(WindowKindCommanderClass,texts,1,5,true);
    }

    void open(WindowResult& r) const
    {
        for (int i=0; i<count(); ++i) {
            const int id=classOf(i);
            if (!id) {
                setVisible(r,1+i,false);
                setVisible(r,Name+i,false);
                setVisible(r,Box+i,false);
                continue;
            }
            char picture[16];
            sprintf(picture,"C_Opt%d.pcx",m_words.places[i].picture);
            change(r,WindowChangePicture,1+i,0,picture);
            setHint(r,1+i,m_words.hints[id]);
            setText(r,Name+i,m_words.names[id]);
            if (!first())
                setVisible(r,Box+i,m_words.offered[id]);
        }
        setText(r,Title,m_words.title);
        setHint(r,Okay,m_words.confirm);
        if (!first()) {
            setText(r,Info,m_words.info);
            setText(r,Former,m_words.former);
        }
    }

    void mark(int place, WindowResult& r)
    {
        const int id=classOf(place);
        if (!id)
            return;
        launch_sample("Button.wav");
        m_chosen=m_words.offered[id] && m_chosen!=id ? id : -1;
        for (int i=0; i<count(); ++i)
            setFrame(r,Box+i,classOf(i)==m_chosen);
    }

public:
    PathWindow(Officer& officer,OfficerMenu& question,const OfficerMenuResult& words)
        : m_officer(officer), m_question(question), m_words(words), m_chosen(-1) {}
    int chosen() const { return m_chosen; }

    virtual void answer(const Window& e, WindowResult& r)
    {
        if (e.action==WindowActionOpen) {
            open(r);
        } else if (e.action==WindowActionRight) {
            if (e.item>0 && e.item<=count())
                about(classOf(e.item-1),false);
            else if (!first() && e.item>Base && e.item<=Base+9)
                about(m_words.bases[e.item-Base-1],false);
            else if (!first() && e.item==Former)
                about(m_question.path,true);
        } else if (e.action==WindowActionRelease) {
            if (unsigned(e.item-Box)<unsigned(count()))
                mark(e.item-Box,r);
            else if (e.item==Okay && (!first() || m_chosen>0))
                r.close=WindowCloseAccept;
            if (first())
                secret(1,e.item);
        }
    }
};

// Collect a choice without spending credits or changing the officer.
static int choosePath(hero* who,int step,int proposed=0)
{
    Officer o={0};
    Commander npc;
    if (!handles(onOfficerMenu) || !describe(who,o,&npc))
        return -1;
    const MemoryActor actor=MemoryActor::forHero(who->id,who->playerOwner);
    std::auto_ptr<OfficerMenuResult> alternatives(new OfficerMenuResult);
    OfficerMenuResult& r=*alternatives;
    memset(&r,0,sizeof(r));
    OfficerMenu e={step,o.path,o.faction};
    e.npc=npc;
    e.officer=o;
    e.proposed=proposed;
    adventurer(who,e.leader);
    e.unlock=secretClasses();
    e.aura=o.traits[7];
    // A class preview starts a new career without stacks or distance from a previous battle.
    e.chance=100;
    if (!emit(e,r))
        return -1;
    if (step==stepPassive) {
        const char* names[kNumTownTypes];
        int factions[kNumTownTypes],count=0;
        for (int i=0; i<kNumTownTypes; ++i)
            if (i!=o.faction && r.offered[i+1] && r.names[i+1][0]) {
                names[count]=r.names[1+i];
                factions[count++]=i;
            }
        if (!count)
            return -1;
        const int second=askRadio(r.title,names,count,0);
        Officer current={0};
        Commander live;
        if (!actor.current() || second<0 || second>=count || !describe(who,current,&live) ||
            memcmp(&live,&npc,sizeof(live)) || memcmp(&o,&current,sizeof(o)))
            return -1;
        return factions[second];
    }
    // The two screens fix the number of pictures, not the class IDs.
    // If the pack supplies only names, all of its offers remain reachable.
    int places[30]={0},paths[29],count=0;
    bool illustrated=true,available=false;
    const int size=step==stepFirst ? 9 : 18;
    int i;
    for (i=0; i<size; ++i) {
        const OfficerPlace& place=r.places[i];
        if (!place.path)
            continue;
        if (!place.picture || places[place.path])
            illustrated=false;
        places[place.path]=i+1;
    }
    for (i=1; i<=29; ++i) {
        if (r.offered[i]) {
            if (!r.names[i][0])
                return -1;
            available=true;
            if (!places[i])
                illustrated=false;
        }
        if (r.offered[i] || (step==stepFirst && places[i] && r.names[i][0]))
            paths[count++]=i;
    }
    if (!available)
        return -1;
    PathWindow driver(o,e,r);
    WindowState state;
    state.player=who->playerOwner;
    state.subject=who->id;
    state.name=who->name;
    const int kind=step==stepFirst ? WindowKindCommanderChoice : WindowKindCommanderPromotion;
    int chosen=-1;
    if (illustrated && haveWindow(kind)) {
        if (showWindow(kind,state,&driver))
            chosen=driver.chosen();
    } else {
        // A radio box can hold twelve rows including next page and cancel.
        const char* names[12];
        const bool pages=count>11;
        int first=0;
        while (actor.current()) {
            int n=0;
            while (first+n<count && n<(pages ? 10 : 11)) {
                names[n]=r.names[paths[first+n]];
                ++n;
            }
            if (pages)
                names[n++]="...";
            names[n]=r.later;
            int selected=askRadio(r.title,names,n+1,n);
            if (!actor.current() || selected<0 || selected>=n)
                break;
            if (pages && selected==n-1) {
                first=first+10<count ? first+10 : 0;
                continue;
            }
            const int path=paths[first+selected];
            if (step==stepFirst && places[path])
                secret(1,39+places[path]);
            if (!r.offered[path]) {
                message(r.hints[path]);
                continue;
            }
            std::string text=std::string(r.names[path])+"\n\n"+r.hints[path]+"\n\n"+r.question;
            NormalDialog(text.c_str(),NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT) {
                chosen=path;
                break;
            }
        }
    }
    Officer current={0};
    Commander live;
    if (!actor.current() || unsigned(chosen)>=30 || !r.offered[chosen] || !describe(who,current,&live) ||
        memcmp(&live,&npc,sizeof(live)) || memcmp(&o,&current,sizeof(o)))
        return -1;
    return chosen;
}

static bool validPath(int former,int next,int faction,bool inherit,int second);

static void growthFacts(const hero* who,const Commander& npc,const Officer& o,OfficerGrowth& e)
{
    e.npc=npc;
    e.officer=o;
    adventurer(who,e.leader);
    e.path=o.path;
    e.kills=o.kills;
    e.maximum=o.maximum;
    e.unlock=secretClasses();
    e.human=e.leader.human;
    e.inherited=o.inherited;
    for (int i=0; i<6; ++i) {
        e.equipment[i]=npc.equipment[i];
        const int gear=npc.equipment[i]-eArtifactAxeOfSmashing;
        if (unsigned(gear)<10)
            e.wins[i]=max(0,careerValue(who->id,GearWins+gear));
    }
}

// A declined invitation waits until the next fight. Earning a credit is
// independent of accepting a promotion, even at the current credit cap.
static bool grow(hero* who,OfficerGrowth& e,bool ask)
{
    Officer o={0};
    Commander npc;
    if (!handles(onOfficerGrowth) || !describe(who,o,&npc))
        return false;
    growthFacts(who,npc,o,e);
    e.interactive=ask;
    OfficerGrowthResult r={0};
    r.path=o.path;
    r.kills=o.kills;
    r.gain=-1;
    if (!emit(e,r) || !validSample(r.sound,sizeof(r.sound)) ||
        !validPath(o.path,r.path,o.faction,r.inherit!=0,r.second) ||
        (r.step==stepPassive && (r.path==o.path || r.second)) ||
        ((r.step==stepFirst || r.step==stepPromotion) && (e.kind==growthPick || r.path!=o.path)) ||
        (e.kind==growthPick && (r.counted || r.kills>o.kills || (r.path!=o.path && r.path!=e.answer))) ||
        (r.gain<0 && r.amount) || r.kills>max(o.maximum,o.kills) ||
        r.kills>o.kills+1)
        return false;
    if (r.step==stepPassive) {
        const int second=ask ? choosePath(who,stepPassive,r.path) : -1;
        if (second<0)
            return true;
        r.second=1<<second;
    }
    OfficerLessonResult change={0};
    change.train=true;
    change.path=r.path;
    change.retained=r.kills;
    change.inherit=r.inherit;
    change.second=r.second;
    applyOfficerLesson(who->id,o.path,change);
    if (r.gain>=0) {
        countCareer(who->id,AncientTraining+r.gain,r.amount);
        countCareer(who->id,AncientTotal,r.amount);
    }
    if (r.counted && e.credits<INT_MAX)
        ++e.credits;
    if (r.sound[0] && gpCombatManager && !gpCombatManager->IsQuickCombat())
        launch_sample(r.sound);
    if (ask && (r.step==stepFirst || r.step==stepPromotion)) {
        const int chosen=choosePath(who,r.step);
        if (chosen<0)
            return true;
        OfficerGrowth pick={growthPick,r.step};
        pick.answer=chosen;
        pick.credits=e.credits;
        return grow(who,pick,true);
    }
    return false;
}

// The same leader facts are useful to a Commander pack running without
// the hero career or workshop rules.
void describeOfficer(hero* who, HeroLevel& level)
{
    if (!who || !level.owned || unsigned(who->playerOwner)>=kNumPlayers)
        return;
    Commander npc;
    if (commanderState(who,npc)) {
        if (!level.career)
            adventurer(who,level.leader);
        level.officer=npc;
    }
}

// A change of class can keep the former path and grant one additional
// faction passive. The progression graph and class numbers belong to the rule.
static bool validPath(int former,int next,int faction,bool inherit,int second)
{
    if (unsigned(former)>29 || unsigned(next)>29 || (former && !next))
        return false;
    if (next==former)
        return !inherit && !second;
    return (!inherit || former) && !(second & (second-1)) && !(second & (1<<faction));
}

bool validOfficerLesson(const Commander& npc,const Adventurer& leader,const OfficerLessonResult& lesson)
{
    if (!lesson.train)
        return !lesson.path && !lesson.retained && !lesson.earned && !lesson.inherit && !lesson.second;
    return npc.status && validPath(leader.commander,lesson.path,npc.faction,lesson.inherit!=0,lesson.second) &&
        lesson.retained<=leader.kills && lesson.retained+lesson.earned<=9999;
}

bool checkOfficer(const HeroLevel& level,const HeroLevelResult& result)
{
    if (result.officer.train && (level.phase!=HeroLevelPhaseLessons || result.action!=HeroLevelActionTrain ||
        !level.owned || level.leader.hero!=level.hero))
        return false;
    return validOfficerLesson(level.officer,level.leader,result.officer);
}

void applyOfficerLesson(int heroId,int former,const OfficerLessonResult& lesson)
{
    if (!lesson.train)
        return;
    if (lesson.path!=former) {
        setCareerValue(heroId,InheritedPath,lesson.inherit ? former : 0);
        setCareerValue(heroId,SecondPassive,lesson.second);
    }
    setCareerValue(heroId,CommanderPath,lesson.path);
    setCareerValue(heroId,CommanderKills,lesson.retained+lesson.earned);
}

void applyOfficer(hero* who,const HeroLevel& level,const HeroLevelResult& result)
{
    applyOfficerLesson(who->id,level.leader.commander,result.officer);
}

// A field stack and a commander's preview share the same ability text.
// Only the live field has a particular occupying stack and side reserve.
static bool describeStack(hero* who,int side,const army* stack,int speed,char* text,size_t size)
{
    if (!handles(onStackDescription))
        return false;
    StackDescription e={{0}};
    StackDescriptionResult r={0};
    snapshotStack(e.stack,stack);
    e.stack.speed=speed;
    snapshotGear(who,e.gear);
    e.commander=!stack || (stack->armyType>=eCreatureCommanderAttacker &&
                            stack->armyType<eCreatureCommanderAttacker+2*kNumTownTypes);
    e.chance=100;
    if (e.commander) {
        if (!describe(who,e.officer))
            return false;
        e.unlock=secretClasses();
        if (side>=0)
            officerScore(side,e);
        strncpy(e.spell,akSpellTraits[e.officer.spell].m_name,sizeof(e.spell)-1);
    } else if (e.gear.present) {
        e.commanded=tentOfficer(side,e.officer);
        e.capacity=max(0,tentBudget(who));
    }
    if (!battleWords(side,e,r) || !r.text[0] || strlen(r.text)>=size)
        return false;
    strcpy(text,r.text);
    return true;
}

bool officerNote(hero* who,int side,int speed,char* text)
{
    return describeStack(who,side,NULL,speed,text,700);
}

const char* stackDescription(const army* a)
{
    static char text[1400];
    if (!a || !gpCombatManager || unsigned(a->group)>1)
        return NULL;
    hero* who=gpCombatManager->Heroes[a->group];
    return describeStack(who,a->group,a,a->sMonInfo.speed,text,sizeof(text)) ? text : NULL;
}

struct OfficerBattle {
    hero* owner;
    army* stack;
    int type, generation;
    Officer officer;
    bool closeShot, deferred;
    // Aura of Command: whether it can work, which slots it strengthens and by
    // how much.
    OfficerAuraResult aura;
    bool led[combatManager::MAX_COMBAT_ARMIES];
};
static OfficerBattle s_force[2];
// Credits charged by the rules on this battle attempt.
static int s_credits[2];
// 12575 set once a stack acts in a quick or automatic battle.
static bool s_silenced;
// The side whose commander has learned from its cast, plus one.
static int s_taught;

static bool active(const OfficerBattle& f)
{
    return f.owner && f.stack && f.type==f.stack->armyType && f.stack->numTroops>0 &&
        f.generation && f.generation==stackGeneration(*f.stack);
}

static OfficerBattle* identify(const army* a)
{
    if (!a || unsigned(a->group)>1)
        return NULL;
    OfficerBattle& f=s_force[a->group];
    return active(f) && f.stack==a ? &f : NULL;
}

void beginOfficers()
{
    memset(s_force,0,sizeof(s_force));
    s_credits[0]=s_credits[1]=0;
    s_silenced=false;
    s_taught=0;
}

// The rules read the current number of defeated stacks.
static void refresh(OfficerBattle& f)
{
    Officer o={0};
    if (f.owner && describe(f.owner,o))
        f.officer=o;
}

// A promotion can change the aura and mastery powers before the fight
// ends. Reapply just those powers, leaving the stack's wounds and charges.
static void trainOfficer(int side,int kind)
{
    if (unsigned(side)>=2 || !handles(onOfficerGrowth))
        return;
    OfficerBattle& f=s_force[side];
    if (!f.owner || unsigned(f.owner->playerOwner)>=kNumPlayers)
        return;
    const MemoryActor actor=MemoryActor::forHero(f.owner->id,f.owner->playerOwner);
    const Officer previous=f.officer;
    OfficerGrowth e={kind};
    e.credits=s_credits[side];
    e.answer=-1;
    const bool deferred=grow(f.owner,e,!f.deferred && localOfficer(f.owner));
    if (!actor.current())
        return;
    f.deferred=f.deferred || deferred;
    s_credits[side]=e.credits;
    refresh(f);
    if (gpCombatManager && active(f) && memcmp(&previous,&f.officer,sizeof(previous))) {
        CommanderStatsResult stats;
        if (commanderStats(f.owner,stats,commanderBattle,&previous) && stats.refresh && active(f)) {
            joinOfficer(f.stack,f.owner,f.officer,stats);
            officerAuras(*gpCombatManager,true);
        }
    }
}

// A burst has its own training opportunity even when no stack died.
void officerLesson(int side)
{
    trainOfficer(side,growthBurst);
}

void officerStats(const hero* who,CommanderStats& e)
{
    if (!e.npc.status)
        return;
    OfficerCareerResult r={0};
    // Estimates see only the saved training record. Recomputing a full
    // hero view while valuing an army would reenter the same estimate.
    const bool full=e.context==commanderWindow || e.context==commanderBattle;
    if (!full || !career(who,e.npc,r))
        baseCareer(r);
    profile(who,e.npc,r,e.officer);
    if (!full)
        return;
    e.heroResistance=skillRank(who,eSecSkillMagicResistance);
    e.axe=careerValue(who->id,GearWins);
    e.boots=careerValue(who->id,GearWins+5);
    e.shield=careerValue(who->id,GearWins+8);
}

// Asking for stats does not bind or refresh a combat stack. A failed
// placement leaves that side without an officer.
void joinOfficer(army* stack,hero* who,const Officer& officer,const CommanderStatsResult& stats)
{
    if (!officer.level || !who || officer.hero!=who->id || !stack || unsigned(stack->group)>=2 ||
        !gpCombatManager || gpCombatManager->Heroes[stack->group]!=who)
        return;
    const int generation=stackGeneration(*stack);
    if (handles(onOfficerCareer) || handles(onOfficerGrowth) || handles(onOfficerSpell) ||
        handles(onOfficerAura) || stats.closeShot) {
        OfficerBattle& f=s_force[stack->group];
        f.owner=who;
        f.officer=officer;
        f.closeShot=stats.closeShot!=0;
        f.stack=stack;
        f.type=stack->armyType;
        f.generation=generation;
    }
    for (int i=0; i<3; ++i) {
        const HitCast& effect=stats.enchantments[i];
        if (effect.turns && generation && generation==stackGeneration(*stack))
            stack->SetSpellInfluence(effect.spell,effect.turns,TSkillMastery(effect.rank),NULL);
    }
}

// Wins belong to an item type on this hero. The commander's six equipped
// slots store the progress proposed for that item after this battle.
void officerWear(hero* who)
{
    Commander c;
    if (!handles(onOfficerGrowth) || !commanderState(who,c))
        return;
    OfficerGrowth e={growthWear};
    OfficerGrowthResult r={0};
    Officer o={0};
    OfficerCareerResult traits={0};
    if (c.status && career(who,c,traits))
        profile(who,c,traits,o);
    growthFacts(who,c,o,e);
    e.answer=-1;
    int won[10]={0};
    int i;
    for (i=0; i<6; ++i)
        if (unsigned(c.equipment[i]-eArtifactAxeOfSmashing)<10)
            ++won[c.equipment[i]-eArtifactAxeOfSmashing];
    for (i=0; i<6; ++i) {
        r.battles[i]=c.battles[i];
        const int gear=c.equipment[i]-eArtifactAxeOfSmashing;
        if (unsigned(gear)<10)
            e.wins[i]=min(INT_MAX-won[gear],e.wins[i])+won[gear];
    }
    if (!emit(e,r))
        return;
    for (i=0; i<10; ++i)
        if (won[i])
            countCareer(who->id,GearWins+i,won[i]);
    for (i=0; i<6; ++i)
        if (unsigned(c.equipment[i]-eArtifactAxeOfSmashing)<10)
            c.battles[i]=r.battles[i];
    saveCommander(who->id,c);
}

void finishOfficer(int side)
{
    memset(&s_force[side],0,sizeof(s_force[side]));
}

// 37113 Com_Spell.txt, the spells of the Arch Mage and the Warden. A click on a
// picture buys the spell, one on its box chooses it as well.
//
//   +-----------------------------+
//   |            title            |
//   |  [1]   [2]   [3]  [4]  [5]  |
//   |   o     o     o    o    o   |
//   |  [6]   [7]   [8]  [9]  [10] |
//   |     [11]  [12]  [13]  [14]  |
//   |            [OK]             |
//   +-----------------------------+
// The menu is a read-only projection of the current Commander. A command
// can buy only a spell on that page and cannot select a different item.
class SpellWindow : public WindowDriver {
    enum { Spells=14, Box=40, Title=60, Okay=30722 };
    MemoryActor m_actor;
    int m_id, m_turn, m_side;
    CommanderStudy m_page;
    CommanderBook m_book;

    hero* current() const
    {
        if (!m_actor.current() || gpGame->get_current_turn() != m_turn)
            return NULL;
        hero* h = gpGame->GetHero(THeroID(m_id));
        if (!localOfficer(h) || (m_side < 0 && h->playerOwner != gpGame->GetLocalPlayerGamePos()))
            return NULL;
        if (m_side >= 0 && (!gpCombatManager || gpCombatManager->Heroes[m_side] != h ||
                            gpCombatManager->currControl != m_side))
            return NULL;
        return h;
    }

    bool readPage(hero* h, CommanderStudy& s) const
    {
        Officer o = {0};
        if (!describe(h,o))
            return false;
        memset(&s,0,sizeof(s));
        s.path = o.path;
        s.faction = o.faction;
        s.current = o.spell;
        s.kills = o.kills;
        s.battle = m_side >= 0;
        return true;
    }

    void marks(WindowResult& r) const
    {
        for (int i=0; i<Spells; ++i)
            setFrame(r,Box+i,m_book.spells[i]==m_page.current);
    }

    bool snapshot(int spell, bool mark, HeroCommand& e, Wallet& funds) const
    {
        hero* h = current();
        if (!h || !snapshotWallet(funds,h->playerOwner))
            return false;
        memset(&e,0,sizeof(e));
        if (!readPage(h,e.study) || memcmp(&m_page,&e.study,sizeof(m_page)))
            return false;
        e.view = SheetOfficer;
        e.control = ControlOfficer;
        e.interactive = true;
        e.hero = m_id;
        e.viewer = e.owner = h->playerOwner;
        e.side = m_side == 1;
        e.study.spell = spell;
        e.study.level = min(5,max(0,int(akSpellTraits[spell].m_level)));
        e.study.known = careerValue(m_id,SpellPurchase+spell) != 0;
        e.study.gold = funds.resources[GOLD];
        e.study.mark = mark;
        return true;
    }

    static bool valid(const HeroCommandResult& answer)
    {
        return !answer.page && !answer.disable && !answer.delay && !answer.count &&
               !answer.mask && !useRequested(answer.use);
    }

    bool apply(const CommanderStudy& s, const HeroCommandResult& answer, const Wallet& funds, WindowResult& r)
    {
        const int chosen = answer.study.selected;
        const bool buying = !s.known && s.spell != m_book.initial;
        if (answer.action != CommandStudy || (answer.price && answer.price > s.gold) ||
            (answer.price > 0) != buying || answer.amount > s.kills ||
            (s.mark ? chosen != s.spell && chosen != m_book.initial : chosen != s.current))
            return false;
        ResourceDelta cost = {0};
        cost.change[GOLD] = -answer.price;
        if (!canAdjust(funds,cost))
            return false;
        if (buying) {
            applyChange(funds,cost);
            // Do not reactivate a stale default from an older save by
            // buying its picture while another spell is selected.
            if (careerValue(m_id,OfficerSpellId)==1+s.spell)
                setCareerValue(m_id,OfficerSpellId,0);
            setCareerValue(m_id,SpellPurchase+s.spell,1);
            if (answer.study.sound)
                launch_sample("Gold01");
        }
        if (s.mark) {
            setCareerValue(m_id,OfficerSpellId,chosen == m_book.initial ? 0 : 1+chosen);
            m_page.current = chosen;
            launch_sample("Button.wav");
            marks(r);
        }
        return true;
    }

    void pick(int spell, bool mark, WindowResult& r)
    {
        Listener listener;
        for (bool more=firstListener(onHeroCommand,listener); more; more=nextListener(listener)) {
            Wallet funds;
            HeroCommand e;
            if (!snapshot(spell,mark,e,funds))
                return;
            HeroCommandResult answer = {0};
            answer.study.selected = -1;
            if (!emitOne(listener,e,answer) || answer.action == CommandPass)
                continue;
            const bool question = answer.action == CommandConfirm;
            if (question) {
                if (!valid(answer) || !answer.prompt[0] || !answer.price || e.study.known || spell == m_book.initial) {
                    rejectRequest(listener,"invalid Commander spell offer");
                    continue;
                }
                NormalDialog(answer.prompt,NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT || !activeListener(listener))
                    return;
                HeroCommand fresh;
                if (!snapshot(spell,mark,fresh,funds) || memcmp(&fresh,&e,sizeof(e)))
                    return;
                const int price = answer.price, kills = answer.amount;
                fresh.phase = CommandAccept;
                memset(&answer,0,sizeof(answer));
                answer.study.selected = -1;
                if (!emitOne(listener,fresh,answer))
                    return;
                if (answer.action != CommandNotice &&
                    (answer.action != CommandStudy || price != answer.price || kills != answer.amount)) {
                    rejectRequest(listener,"Commander spell terms changed");
                    return;
                }
            }
            if (!valid(answer)) {
                rejectRequest(listener,"unexpected Commander spell effects");
                if (question)
                    return;
                continue;
            }
            if (answer.action == CommandNotice) {
                message(answer.prompt);
                return;
            }
            if ((question || !answer.price) && apply(e.study,answer,funds,r))
                return;
            rejectRequest(listener,"invalid Commander spell choice");
            if (question)
                return;
        }
    }

    std::string help(hero& h, int spell) const
    {
        if (m_side < 0)
            return "";
        // A Ctrl-click identifies the caster and opposing hero, but it
        // does not designate a victim with stack-specific protection.
        BattleEstimate e = {{{0}}};
        snapshotBattle(e.hit.battle,*gpCombatManager);
        snapshotDamageTeam(e.hit.teams[0],0);
        snapshotDamageTeam(e.hit.teams[1],1);
        e.hit.impact.target.stack.unit = -1;
        e.hit.step = SpellHelp;
        e.hit.spell = spell;
        spellPower(&h,m_side,e.hit.school.power);
        e.hit.school.upgrade = min(1000,max(0,careerValue(m_id,SpellUpgrade+spell)));
        BattleEstimateResult result = {0};
        return estimateBattle(e,result) ? result.help : "";
    }

public:
    SpellWindow(hero& h, bool battle)
        : m_actor(MemoryActor::forHero(h.id,h.playerOwner)), m_id(h.id), m_turn(gpGame->get_current_turn()),
          m_side(battle ? int(gpCombatManager->Heroes[1]==&h) : -1) {}

    bool ready()
    {
        hero* h = current();
        if (!h || !readPage(h,m_page))
            return false;
        HeroSheet e = {0};
        snapshotHeroSheet(e,*h,SheetOfficer,0);
        e.study = m_page;
        HeroSheetResult r;
        if (!projectHeroSheet(e,r,0) || !r.book.available)
            return false;
        m_book = r.book;
        return true;
    }

    void choosePlain()
    {
        std::auto_ptr<WindowResult> view(new WindowResult);
        int page=0;
        while (current()) {
            const char* rows[9];
            std::string names[7];
            for (int i=0; i<7; ++i) {
                const int spell=m_book.spells[7*page+i];
                names[i]=akSpellTraits[spell].m_name;
                if (spell==m_page.current)
                    names[i]+=std::string(" ")+m_book.selected;
                else if (spell==m_book.initial || careerValue(m_id,SpellPurchase+spell))
                    names[i]+=std::string(" ")+m_book.known;
                rows[i]=names[i].c_str();
            }
            rows[7]=page ? m_book.previous : m_book.more;
            rows[8]=m_book.done;
            const int choice=askRadio(m_book.title,rows,9,8);
            if (!current() || choice<0 || choice>=8)
                return;
            if (choice==7) {
                page=1-page;
                continue;
            }
            memset(view.get(),0,sizeof(*view));
            pick(m_book.spells[page*7+choice],true,*view);
        }
    }

    virtual void answer(const Window& e, WindowResult& r)
    {
        const bool box=unsigned(e.item-Box)<unsigned(Spells);
        const int place=box ? e.item-Box : e.item-1;
        hero* h = current();
        if (!h) {
            r.close=WindowCloseCancel;
        } else if (e.action==WindowActionOpen) {
            for (int i=0; i<Spells; ++i) {
                setFrame(r,1+i,m_book.spells[i]);
                setHint(r,1+i,akSpellTraits[m_book.spells[i]].m_name);
            }
            setText(r,Title,m_book.title);
            setHint(r,Okay,m_book.confirm);
            marks(r);
        } else if (e.action==WindowActionRelease && e.item==Okay) {
            r.close=WindowCloseAccept;
        } else if (unsigned(place)>=unsigned(Spells)) {
            return;
        } else if (e.action==WindowActionRight) {
            const int id=m_book.spells[place];
            plainSpells(false);
            std::string text=akSpellTraits[id].m_description[0];
            const std::string suffix=help(*h,id);
            if (!suffix.empty())
                text+=" "+suffix;
            showPopup(text.c_str());
        } else if (e.action==WindowActionRelease) {
            pick(m_book.spells[place],box,r);
        }
    }
};

bool studySpell(hero* who,bool battle)
{
    if (!who || !handles(onOfficerCareer) || !handles(onHeroSheet) || !handles(onHeroCommand) ||
        (battle && !gpCombatManager))
        return false;
    SpellWindow driver(*who,battle);
    if (!driver.ready())
        return false;
    WindowState state;
    state.player=who->playerOwner;
    state.subject=who->id;
    state.name=who->name;
    if (haveWindow(WindowKindCommanderSpells))
        showWindow(WindowKindCommanderSpells,state,&driver);
    else
        driver.choosePlain();
    return true;
}

// 37078 Ctrl and a click on the own commander in its turn.
bool officerSpells(combatManager& b,int hex)
{
    if (!handles(onOfficerCareer) || b.InPlacementPhase || hex<1 || hex>185 || !b.cell[hex].HasArmy())
        return false;
    army* a=b.cell[hex].get_army();
    OfficerBattle* f=identify(a);
    if (!f || !f->owner || a->group!=b.currArmyGroup || a->index!=b.currArmyIndex ||
        a->get_controlling_side()!=a->group)
        return false;
    const int id=f->owner->id, side=a->group, slot=a->index;
    const MemoryActor actor=MemoryActor::forHero(id,f->owner->playerOwner);
    if (!studySpell(f->owner,true))
        return false;
    if (!actor.current() || gpCombatManager!=&b || side!=b.currArmyGroup || slot!=b.currArmyIndex)
        return true;
    a=&b.Armies[side][slot];
    f=identify(a);
    if (f && f->owner==gpGame->GetHero(THeroID(id))) {
        refresh(*f);
        commanderSpellChange(*a,f->officer.spell);
    }
    return true;
}

bool officerIn(int side,Officer& officer)
{
    return active(s_force[side]) && officerState(side,officer);
}

bool officerState(int side,Officer& officer)
{
    if (!s_force[side].owner)
        return false;
    officer=s_force[side].officer;
    return true;
}

// Report whether the officer is in the formation or only on the hero's
// record. The tent's rule chooses which passives apply in each case.
bool tentOfficer(int side,Officer& officer)
{
    if (unsigned(side)>=2)
        return false;
    if (officerState(side,officer))
        return true;
    if (!gpCombatManager || !officerOf(gpCombatManager->Heroes[side],officer))
        return false;
    officer.reserve=true;
    return true;
}

// The commander on the field, dead or alive.
army* officerStack(int side)
{
    const OfficerBattle& f=s_force[side];
    return f.owner && f.stack && f.type==f.stack->armyType ? f.stack : NULL;
}

static void lead(OfficerBattle& f,army& a,bool on,const OfficerAuraResult& r)
{
    const int sign=on ? 1 : -1;
    a.sMonInfo.attackSkill+=sign*r.strength;
    a.sMonInfo.defenseSkill+=sign*r.strength;
    a.sMonInfo.speed+=sign*r.speed;
    f.led[a.index]=on;
}

void clearOfficerSlot(const army& a)
{
    if (unsigned(a.group)>=2 || unsigned(a.index)>=combatManager::MAX_COMBAT_ARMIES ||
        !gpCombatManager || &a!=&gpCombatManager->Armies[a.group][a.index])
        return;
    OfficerBattle& f=s_force[a.group];
    f.led[a.index]=false;
    if (&a==f.stack)
        f.stack=NULL;
}

static void leaderEquipment(const hero& h, int* worn)
{
    for (int i=0; i<kNumArtifactSlots; ++i) {
        const int id=h.get_artifact(TArtifactSlot(i)).type;
        if (unsigned(id)<kNumArtifactTypes)
            worn[id]=1;
    }
}

// A move, a death or a forced displacement can affect either formation.
// Reconcile both sides even if the engine has already selected the next stack.
//
//            . . x x x . .
//             . x x x x . .        C the commander
//            . x x C x x .         x the stacks within two hexes
//             . x x x x . .
//            . . x x x . .
void officerAuras(combatManager& b,bool opening)
{
    if (!handles(onOfficerAura) || b.IsQuickCombat() || b.InPlacementPhase)
        return;
    for (int i=0; i<2; ++i) {
        OfficerBattle& f=s_force[i];
        if (!f.owner || (!opening && !f.aura.active))
            continue;
        OfficerAura e={{0}};
        OfficerAuraResult r={0};
        refresh(f);
        e.officer=f.officer;
        leaderEquipment(*f.owner,e.worn);
        e.leading=!i;
        e.first=opening;
        if (!emit(e,r))
            continue;
        // The previous amount stays attached to every affected stack,
        // including summons and machine slots beyond the Commander.
        int j;
        for (j=0; j<b.numArmies[i]; ++j)
            if (f.led[j])
                lead(f,b.Armies[i][j],false,f.aura);
        if (f.aura.radius || r.radius)
            b.UpdateGrid(0,1);
        f.aura=r;
        if (active(f) && r.active && r.radius) {
            for (j=0; j<b.numArmies[i]; ++j) {
                army& a=b.Armies[i][j];
                if (a.numTroops<1 || a.sMonInfo.speed<1 || &a==f.stack || between(&a,f.stack)>r.radius)
                    continue;
                lead(f,a,true,r);
                if (opening && r.effect)
                    b.SpellEffect(r.effect,&a,r.delay,false);
            }
            b.UpdateGrid(0,1);
        }
    }
}

bool officerCloseShot(const army* a)
{
    OfficerBattle* f=identify(a);
    return f && f->closeShot;
}

// 11946 one more stack counts for the class.
void officerCredit(int side)
{
    trainOfficer(side,growthKill);
}

// The first automatic action can retire unused casts. Neutral commanders
// have a stack but no hero record.
void officerTurn(combatManager& b)
{
    if (!handles(onOfficerSpell) || s_silenced || !(b.IsQuickCombat() || b.autoCombatOn))
        return;
    s_silenced=true;
    for (int side=0; side<2; ++side)
        for (int i=0; i<b.numArmies[side]; ++i) {
            army& a=b.Armies[side][i];
            if (a.armyType<eCreatureCommanderAttacker || a.armyType>=eCreatureCommanderAttacker+2*kNumTownTypes)
                continue;
            OfficerSpell e={{0}};
            OfficerSpellResult r={0};
            e.phase=1;
            e.quick=b.IsQuickCombat()!=0;
            e.automatic=b.autoCombatOn!=0;
            e.unit=a.armyType;
            e.casts=r.remaining=max(0,int(a.sMonInfo.m_numSpells));
            OfficerBattle* officer=identify(&a);
            if (officer) {
                e.officer=officer->officer;
                leaderEquipment(*officer->owner,e.worn);
            }
            if (emit(e,r) && r.remaining<=e.casts)
                a.sMonInfo.m_numSpells=r.remaining;
        }
}

// The spell calculations in spells.cpp also apply to other creature casts.
// Scope the override to this cast so the next hero keeps the normal formula.
static int s_spell=-1, s_quantity, s_castDepth;
int officerQuantity(int spell,int raw)
{
    return spell==s_spell && s_quantity>0 && CasterSide::depth()==s_castDepth ? s_quantity : raw;
}

void castOfficer(int spell,int hex,int quantity,int mastery)
{
    int oldSpell=s_spell,oldQuantity=s_quantity,oldDepth=s_castDepth;
    s_castDepth=CasterSide::depth()+1;
    s_spell=spell;
    s_quantity=quantity;
    gpCombatManager->CastSpell(SpellID(spell),hex,combatManager::eCasterCreature,-1,TSkillMastery(mastery),1);
    s_spell=oldSpell;
    s_quantity=oldQuantity;
    s_castDepth=oldDepth;
}

// Advanced Classes 10434, also used by Cure. Work from the pre-cast
// stack because the spell can already have changed its count or wounds.
void nourish(army& a,int count,int lost,int amount)
{
    const int hp=a.sMonInfo.hitPoints;
    if (hp<1 || amount<=0 || count<0 || count>a.origNumTroops || a.origNumTroops<1)
        return;
    const __int64 capacity=__int64(a.origNumTroops)*hp;
    __int64 life=__int64(count)*hp-lost+amount;
    if (life<=0)
        return;
    if (life>capacity)
        life=capacity;
    // Rounding up once leaves zero wounds for an exact multiple of HP.
    a.numTroops=1+int((life-1)/hp);
    a.residualDamage=int(__int64(a.numTroops)*hp-life);
}

bool officerCast(army& a,int hex,int id,int power)
{
    OfficerBattle* source=identify(&a);
    if (!source || !gpCombatManager || unsigned(id)>69 || !handles(onOfficerSpell))
        return false;
    OfficerBattle& f=*source;
    combatManager& b=*gpCombatManager;
    const int side=a.group;
    army* target=combatManager::ValidHex(hex) && id<eSpellSummonFireElemental ? b.cell[hex].get_army() : NULL;
    OfficerSpell e={{0}};
    OfficerSpellResult r={0};
    refresh(f);
    e.officer=f.officer;
    e.casting=id;
    e.quick=b.IsQuickCombat()!=0;
    e.automatic=b.autoCombatOn!=0;
    e.unit=a.armyType;
    e.casts=max(0,int(a.sMonInfo.m_numSpells));
    leaderEquipment(*f.owner,e.worn);
    e.target=target!=NULL;
    r.summon=-1;
    if (!emit(e,r) || (r.summonedHP && (r.summon<0 || r.low>r.high || !r.speed || !r.turns ||
        r.mark<eSpellSummonFireElemental || r.mark>eSpellSummonAirElemental)))
        return false;
    if (target && r.haste)
        target->sMonInfo.speed+=r.haste;
    const int count=target ? target->numTroops : 0,lost=target ? target->residualDamage : 0;
    const bool hurt=target && target->group==side && (count!=target->origNumTroops || lost);
    // 11842 the spell table changes for as long as a commander casts.
    TSpellTraits& table=g_spellTraitsImp[id];
    const TSpellTraits saved=table;
    if (r.scaled) {
        for (int rank=1; rank<4; ++rank)
            table.m_mastery_bonus[rank]=r.effect;
        if (r.flat)
            table.m_power_factor=0;
    }
    if (!officerCall(a,id)) {
        OfficerInfluence cast(r.charge && target && target->group==side ? target : NULL,id);
        b.CastSpell(SpellID(id),id>=eSpellSummonFireElemental ? 0 : hex,
            combatManager::eCasterCreature,-1,TSkillMastery(r.rank),power);
    }
    table=saved;
    // The script counts from the losses before the cast.
    if (r.heal && hurt)
        nourish(*target,count,lost,r.heal);
    if (r.summonedHP) {
        // Only a friendly summoned stack that has not already received
        // this spell's mark can be changed. Resolve ties in hex order.
        army* summoned=NULL;
        for (int cell=0; cell<187 && !summoned; ++cell) {
            army* x=b.cell[cell].HasArmy() ? b.cell[cell].get_army() : NULL;
            if (x && x->armyType==r.summon && x->group==side && x->Is(creatureSummoned) &&
                !x->get_spell_time(SpellID(r.mark)))
                summoned=x;
        }
        if (summoned) {
            TCreatureTypeTraits& t=summoned->sMonInfo;
            summoned->numTroops=1;
            t.hitPoints=summoned->origHitPoints=r.summonedHP;
            t.damageLowBound=r.low;
            t.damageHighBound=r.high;
            t.speed=r.speed;
            summoned->SetSpellInfluence(SpellID(r.mark),r.turns,TSkillMastery(r.markRank),NULL);
        }
    }
    return true;
}

// 11810 the cast counts after the action.
void officerLearns(int side)
{
    s_taught=side+1;
}

void officerTaught()
{
    const int side=s_taught-1;
    s_taught=0;
    if (side>=0)
        trainOfficer(side,growthCast);
}
}
