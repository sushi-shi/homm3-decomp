#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "townmgr.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_actions.h"
#include "era_rematch.h"
#include "era_dialog.h"
#include "era_window.h"
#include "era_training.h"
#include "era_creatures.h"
#include "era_henchmen.h"
#include "era_site_battle.h"
#include "era_trainer.h"
#include "era_commanders.h"
#include "era_skills.h"
#include "era_bank.h"
#include "era_night.h"
#include "era_ranks.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

namespace Era {

enum { NoHenchman, Declined, Active, Fallen };
static const int s_maximum[] = {1000,1000,100,1000,1000,1000,1,1,1};

// "Free banner" counts for heroes without a record when a map begins. The options
// of the first day stand for those of the original, set before the map.
static void freeBanners(const HenchSettings& s)
{
    if (!s.enhanced || !s.free || gpGame->get_current_turn()>1)
        return;
    for (int id = 0; id < kNumHeroes; ++id)
        if (!read(HenchState,id*8+1) && !read(HenchState,id*8+4))
            store(HenchState,id*8+4,1);
}

bool henchSettings(int id,HenchSettings& s)
{
    HenchRules e = {id};
    HenchRulesResult r = {0};
    if (!handles(onHenchRules) || !emit(e,r) || r.settings.minimum > r.settings.maximum)
        return false;
    s = r.settings;
    if (s.enhanced) {
        int* options[] = {&s.base,&s.random,&s.battlePercent,&s.level,&s.daily,&s.ai,&s.ranks,&s.free,&s.revive};
        for (int i = 0; i < 9; ++i) {
            int value = read(HenchOverride,i);
            if (value>0 && value<=s_maximum[i]+1)
                *options[i] = value-1;
        }
        s.ranks = s.ranks && r.settings.ranks;
        s.banners = s.banners && s.ranks;
        s.free = s.free && s.banners;
    }
    return true;
}

void recordHench(const int* values)
{
    for (int i = 0; i < 9; ++i)
        store(HenchOverride,i,1+(i==7 && !values[6] ? 0 : max(0,min(s_maximum[i],values[i]))));
    HenchSettings s;
    if (henchSettings(0,s))
        freeBanners(s);
}

// All fields stay local until the whole offer is accepted. Ranks and
// starting banners share one choice, including when reopening the editor.
void configureHenchmen()
{
    HenchSettings s;
    if (moduleSetting("henchman_settings")<=0 || network() || !henchSettings(0,s))
        return;
    int player;
    for (player=0; player<kNumPlayers && !gpGame->IsLocalHuman(player); ++player) {}
    if (player==kNumPlayers)
        return;
    const char* const names[]={"Base XP per victory","Random XP up to","Share of square root of hero XP",
        "XP per hero level","XP per day","Computer XP"};
    int v[]={s.base,s.random,s.battlePercent,s.level,s.daily,s.ai,s.ranks,s.free,s.revive};
    int selected=8;
    for (;;) {
        const char* rows[10];
        char text[6][100];
        for (int i=0;i<6;++i) {
            sprintf(text[i],"%s    %d%s",names[i],v[i],i==2 || i==5 ? "%" : "");
            rows[i]=text[i];
        }
        rows[6]=!v[6] ? "Stack ranks off" : v[7] ? "Stack ranks with free banners" : "Stack ranks with earned banners";
        rows[7]=v[8] ? "Revive anywhere" : "Revive in an owned town";
        rows[8]="Apply settings";
        rows[9]="Cancel";
        selected=askRadio("Enhanced Henchmen",rows,10,selected);
        if (selected<0 || selected>=9)
            return;
        if (selected==8) {
            recordHench(v);
            return;
        }
        if (selected==7) {
            v[8]=!v[8];
        } else if (selected==6) {
            HenchRules e={0};
            HenchRulesResult r={{0}};
            if (!emit(e,r) || !r.settings.ranks) {
                NormalDialog("Enable troop experience to use stack ranks and banners.",NORMAL_DIALOG_DEFAULT);
                continue;
            }
            const int policy=!v[6] ? 1 : v[7] ? 0 : 2;
            v[6]=policy!=0;
            v[7]=policy==2;
        } else {
            char prompt[100],line[64];
            sprintf(prompt,"Enter a value from 0 to %d.",s_maximum[selected]);
            if (askText(prompt,names[selected],line,sizeof(line))) {
                char* end;
                const long value=strtol(line,&end,10);
                if (line!=end && !*end)
                    v[selected]=max(0,min(s_maximum[selected],int(value)));
            }
        }
    }
}

void saveHenchman(int id,const Henchman& n)
{
    store(HenchState,id*8,n.unit+1);
    store(HenchState,id*8+1,n.status);
    store(HenchState,id*8+2,n.experience);
    store(HenchState,id*8+3,n.stackXP);
    store(HenchState,id*8+4,n.banner+1);
}

void resetHench(int id)
{
    for (int i = 0; i < 5; ++i)
        store(HenchState,id*8+i,0);
}

void carryHench(const CampaignHero& event, bool banner)
{
    // A companion's unit, status and experience form one record. Stack
    // experience belongs to the old map. An absent banner clears a stale
    // choice on capture, but leaves a grant from the new map alone.
    const int first = event.actor.hero*8;
    const Field target = event.actor.arriving ? HenchState : CarriedHench;
    const Field source = event.actor.arriving ? CarriedHench : HenchState;
    for (int i = first; i < first+3; ++i)
        store(target,i,read(source,i));
    if (banner && event.banner >= 1 && event.banner <= 9)
        store(target,first+4,event.banner);
    else if (!event.actor.arriving)
        store(target,first+4,0);
    if (event.actor.arriving)
        freeBanners(event.hench);
}

bool henchState(int id,Henchman& n)
{
    if (!handles(onHenchRules) || unsigned(id)>=kNumHeroes)
        return false;
    n.unit = read(HenchState,id*8)-1;
    n.status = read(HenchState,id*8+1);
    n.experience = read(HenchState,id*8+2);
    n.stackXP = read(HenchState,id*8+3);
    n.banner = read(HenchState,id*8+4)-1;
    return unsigned(n.status)<=Fallen && n.experience>=0 && unsigned(n.stackXP)<=1000000 &&
        n.banner>=-1 && n.banner<=8 && (n.status>=Active ? unitAvailable(n.unit) : n.unit==-1);
}

static int banner(hero* who)
{
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
        if (who->get_backpack(i).type==eArtifactWarlordsBanner)
            return i;
    return -1;
}

static bool words(hero* who,HenchTextsResult& r)
{
    HenchTexts e = {{0}};
    return henchSettings(who->id,e.settings) && emit(e,r) && r.help[0];
}

// The army comes first. "field" adds the stacks of the hero's side of a battle.
static bool candidates(hero* who,int selected,bool human,HenchSelect& e,HenchSelectResult& r,
                       const army* field = NULL)
{
    if (!who || unsigned(who->playerOwner)>=kNumPlayers || !henchState(who->id,e.npc) ||
        !henchSettings(who->id,e.settings))
        return false;
    e.human = human;
    e.slot = selected;
    e.hasBanner = banner(who)>=0;
    e.empty = unarmedSpeed() != 0;
    int i;
    for (i = 0; i < 7; ++i) {
        readCompany(e.troops[i],who,i);
        if (e.troops[i].unit>=0)
            e.shots[i] = akCreatureTypeTraits[e.troops[i].unit].numShots;
    }
    for (i = 0; i < combatManager::MAX_COMBAT_ARMIES+1; ++i) {
        e.field[i].unit = -1;
        if (field && i<combatManager::MAX_COMBAT_ARMIES && field[i].numTroops>0 &&
            unitAvailable(field[i].armyType)) {
            const TCreatureTypeTraits& t = akCreatureTypeTraits[field[i].armyType];
            e.field[i].unit = field[i].armyType;
            e.field[i].shots = t.numShots;
            e.field[i].fight = t.baseFightValue;
        }
    }
    r.npc = e.npc;
    r.remove = r.give = -1;
    return emit(e,r);
}

// The old henchman joins the army. A full army opens the window for troops
// that want to join.
static void comeBack(hero* who,int unit,int experience)
{
    armyGroup& group = who->heroArmy;
    int i,before[7];
    __int64 trained[7];
    for (i = 0; i < 7; ++i) {
        Company c;
        readCompany(c,who,i);
        before[i] = c.unit==unit ? c.count : 0;
        trained[i] = before[i] ? __int64(c.experience)*before[i] : 0;
    }
    if (!addStack(group,unit,1,-1))
        do_monster_join_dialog(who,TCreatureType(unit),1);
    for (i = 0; i < 7; ++i)
        if (group.armies[i]==unit && group.numTroops[i]==before[i]+1) {
            setTraining(group,i,int((trained[i]+experience)/group.numTroops[i]));
            break;
        }
}

bool selectHench(hero* who,int slot,bool human,const army* field)
{
    HenchSelect e = {{0}};
    HenchSelectResult r = {{0}};
    if (!candidates(who,slot,human,e,r,field))
        return false;
    if (slot==-2) {
        if (human && e.npc.unit>=0 && e.npc.banner>=0 &&
            !who->add_to_backpack(type_artifact(eArtifactWarlordsBanner),-1))
            return false;
        saveHenchman(who->id,r.npc);
        return true;
    }
    if (!human && r.npc.unit<0) {
        saveHenchman(who->id,r.npc);
        return false;
    }
    if (!unitAvailable(r.npc.unit) || r.npc.status!=Active)
        return false;
    armyGroup& group = who->heroArmy;
    if (human) {
        if (slot<0 || r.remove!=slot || !r.slots[slot] || e.troops[slot].unit!=r.npc.unit)
            return false;
        if (r.give>=0 && (e.npc.status!=Active || r.give!=e.npc.unit))
            return false;
        if (group.numTroops[slot]==1) {
            if (!releaseBanners(who, slot))
                return false;
            removeStack(group,slot);
        } else if (group.numTroops[slot]>1) {
            if (!group.Add(group.armies[slot], -1, slot))
                return false;
        } else
            return false;
        if (r.give>=0)
            comeBack(who,r.give,e.npc.stackXP);
    }
    if (r.banner && e.hasBanner)
        who->clearBackpackSlot(banner(who));
    saveHenchman(who->id,r.npc);
    return true;
}

bool henchStats(hero* who,HenchStatsResult& r,bool human,int tactics,bool offer)
{
    HenchStats e = {{0}};
    if (!who || !henchState(who->id,e.npc) || e.npc.status<Active || !henchSettings(who->id,e.settings))
        return false;
    const TCreatureTypeTraits& t = akCreatureTypeTraits[e.npc.unit];
    int day = gpGame->get_current_turn();
    e.day = day>0 ? day : 1;
    e.level = who->Level;
    e.spells = t.m_numSpells;
    e.power = who->GetPrimarySkill(ePriSkillPower);
    e.knowledge = who->GetPrimarySkill(ePriSkillKnowledge);
    e.attack = t.attackSkill;
    e.defense = t.defenseSkill;
    e.speed = t.speed;
    e.low = t.damageLowBound;
    e.high = t.damageHighBound;
    e.health = t.hitPoints;
    e.fight = t.baseFightValue;
    e.ai = t.AI_value;
    e.gold = t.cost[GOLD];
    e.difficulty = gpGame->sSetup.difficulty;
    e.human = human;
    e.faction = unsigned(who->hero_class)<kNumHeroClasses ? who->hero_class/2 : 0;
    e.tier = t.level;
    e.tactics = tactics;
    e.offer = offer;
    e.rank = rankOf(e.npc.unit,e.npc.stackXP);
    memset(&r,0,sizeof(r));
    return emit(e,r) && r.requirement>0;
}

static void report(const char* message,int id)
{
    NormalDialog(message,NORMAL_DIALOG_DEFAULT,-1,-1,id>=0 ? RES_MONSTER : -1,id,-1,0,-1,0,-1,0);
}

static bool askPicture(const char* message,int kind,int number)
{
    std::vector<type_dialog_resource> pictures;
    addPicture(pictures,kind,number);
    return showPictures(message,pictures,true);
}

bool raiseHench(hero* who,bool human)
{
    Henchman n;
    HenchStatsResult r;
    HenchTextsResult t = {{0}};
    if (!who || unsigned(who->playerOwner)>=kNumPlayers || !henchState(who->id,n))
        return false;
    if (n.status!=Fallen || !henchStats(who,r,human) || !words(who,t))
        return false;
    playerData& p = gpGame->player[who->playerOwner];
    if (human && !askPicture(r.revive,RES_MONSTER,n.unit))
        return false;
    if (p.resources[GOLD]<r.price) {
        if (human)
            report(t.poor,-1);
        return false;
    }
    p.resources[GOLD] -= r.price;
    n.status = Active;
    saveHenchman(who->id,n);
    return true;
}

// The army slots that can serve, or none when the hero has to keep the last creature.
static int eligible(hero* who,int slots[7],HenchSelect& e)
{
    HenchSelectResult r = {{0}};
    int n = 0;
    if (candidates(who,-1,true,e,r))
        for (int i = 0; i < 7; ++i)
            if (r.slots[i])
                slots[n++] = i;
    return n;
}

static bool enlist(hero* who)
{
    HenchSelect e = {{0}};
    HenchTextsResult t = {{0}};
    int slots[7];
    int n = eligible(who,slots,e);
    if (!n || !words(who,t))
        return false;
    // A row for each army slot, and for a dismissal if there is a henchman.
    const char* names[9] = {"","","","","","","",e.npc.unit>=0 ? t.dismiss : "",t.decline};
    for (int i = 0; i < n; ++i)
        names[slots[i]] = akCreatureTypeTraits[e.troops[slots[i]].unit].m_name;
    int selected = askRadio(t.choose,names,9,8);
    if (selected==7 && e.npc.unit>=0)
        selectHench(who,-2,true);
    return selected>=0 && selected<7 && selectHench(who,selected,true);
}

void askHench(hero* who,bool human)
{
    HenchSelect e = {{0}};
    HenchTextsResult t = {{0}};
    int slots[7];
    if (!human || !who || !handles(onHenchRules) || !eligible(who,slots,e) ||
        e.npc.status!=NoHenchman || !words(who,t))
        return;
    if (askPicture(t.ask,RES_COLOR,who->playerOwner)) {
        if (enlist(who))
            refreshDialog();
    } else
        selectHench(who,-2,true);
}

// hench_OpenBannerDlg: nine effects, back to the hero, cancel.
static void bannerEffect(hero* who,const HenchTextsResult& t)
{
    Henchman n;
    if (!henchState(who->id,n) || n.unit<0)
        return;
    const char* effects[11];
    for (int i = 0; i < 11; ++i)
        effects[i] = t.effects[i];
    int choice = askRadio(t.title,effects,11,n.banner);
    if (choice<0 || choice>9)
        return;
    if (choice==9) {
        if (!who->add_to_backpack(type_artifact(eArtifactWarlordsBanner),-1))
            return;
        choice = -1;
    }
    n.banner = choice;
    saveHenchman(who->id,n);
}

// hench_ManageHenchBanner. A dead henchman takes a banner unless it can be
// revived here.
static void offerBanner(hero* who,const HenchSettings& s,const HenchTextsResult& t)
{
    Henchman n;
    if (!henchState(who->id,n) || n.unit<0 || n.banner>=0 || (n.status!=Active && s.revive))
        return;
    int pack = banner(who);
    if (pack<0) {
        NormalDialog(t.none,NORMAL_DIALOG_DEFAULT,-1,-1,RES_ARTIFACT,eArtifactWarlordsBanner,-1,0,-1,0,-1,0);
        return;
    }
    if (!askPicture(t.give,RES_ARTIFACT,eArtifactWarlordsBanner))
        return;
    who->clearBackpackSlot(pack);
    n.banner = 0;
    saveHenchman(who->id,n);
}

// hench_SmartHenchDlg, a right click: all that applies, one after another.
static void smartPanel(hero* who,const HenchSettings& s,const HenchTextsResult& t)
{
    Henchman n;
    HenchSelect e = {{0}};
    int slots[7];
    // The crest handler redraws on exit. Show the new stack count under any
    // intervening banner or help prompt too (hench_ChooseHench).
    if (henchState(who->id,n) && n.unit<0 && eligible(who,slots,e)) {
        if (enlist(who) && (s.banners || !s.revive))
            refreshDialog();
    }
    if (s.revive && henchState(who->id,n) && n.status==Fallen)
        raiseHench(who,true);
    if (s.banners) {
        offerBanner(who,s,t);
        if (henchState(who->id,n) && n.banner>=0 && n.unit>=0)
            bannerEffect(who,t);
    } else if (!s.revive)
        report(t.help,-1);
}

// A click with the banner on the pointer hands it over.
bool handBanner(hero* who)
{
    Henchman n;
    HenchSettings s;
    HenchTextsResult t = {{0}};
    if (!who || who->playerOwner!=giCurPlayer || unsigned(giCurPlayer)>=kNumPlayers ||
        !gpGame->IsLocalHuman(giCurPlayer) || !henchState(who->id,n) || n.unit<0 || n.banner>=0 ||
        !henchSettings(who->id,s) || !s.banners || !words(who,t))
        return false;
    n.banner = 0;
    saveHenchman(who->id,n);
    bannerEffect(who,t);
    return true;
}

static bool describe(hero* who,bool canChange)
{
    Henchman n;
    HenchStatsResult r;
    HenchSelect e = {{0}};
    int slots[7];
    if (!henchState(who->id,n))
        return false;
    bool offer = canChange && eligible(who,slots,e)>0;
    if (!henchStats(who,r,true,0,offer))
        return false;
    if (!offer)
        report(r.info,n.unit);
    else if (askPicture(r.info,RES_MONSTER,n.unit))
        enlist(who);
    return true;
}

bool henchPanel(hero* who,bool right,bool ctrl)
{
    Henchman n;
    HenchSettings s;
    HenchTextsResult t = {{0}};
    if (!who || !henchState(who->id,n) || !henchSettings(who->id,s) || !words(who,t))
        return false;
    bool own = who->playerOwner==giCurPlayer && unsigned(giCurPlayer)<kNumPlayers && gpGame->IsLocalHuman(giCurPlayer);
    if (right && ctrl && own && !network() && moduleSetting("henchman_settings")>0)
        configureHenchmen();
    else if (right && s.enhanced && own && !ctrl)
        smartPanel(who,s,t);
    else if (right)
        report(t.help,-1);
    else if (n.unit>=0)
        describe(who,own);
    else {
        HenchSelect e = {{0}};
        int slots[7];
        if (own && eligible(who,slots,e))
            enlist(who);
        else
            report(t.cannot,-1);
    }
    return true;
}

struct Retainer {
    hero* who;
    army* stack;
    int type,generation,initial,damage,guards;
    bool human;
};
static Retainer s_hired[2];
// Both profiles settle one award for each participant in the accepted attempt.
struct Pupil {
    hero* who;
    int type,initial;
    bool human,alive;
};
static Pupil s_pupils[2];

bool isHench(const army* stack)
{
    if (!stack || unsigned(stack->group)>=2)
        return false;
    const Retainer& v = s_hired[stack->group];
    return v.stack==stack && v.generation && v.generation==stackGeneration(*stack);
}

bool henchHint(const army* stack)
{
    return isHench(stack) && describe(s_hired[stack->group].who,false);
}

// hench_ManageSantaGuards (line 1026), at the start of the first round: each
// guard of a Santa Gremlin in service counts as many times as its level.
int henchGuards(const army* santa)
{
    return isHench(santa) ? s_hired[santa->group].guards : 1;
}

// Row 1, in front of the first stack. In a creature bank the attacker stands
// in the middle, and defender stack 3 holds hex 2.
static army* position(combatManager& b,int side,int type)
{
    bool wide = (akCreatureTypeTraits[type].attributes & creatureDoubleWide)!=0;
    int pos = side ? (b.fortificationLevel>eFortificationNone && wide ? 31 : 30)
                   : (b.cell[2].armyGroup<=0 ? 20 : 25);
    // AddArmy itself only checks the rear hex. A wide recruit needs both.
    if (summonPosition(b,pos,side,type,0)<0)
        return NULL;
    return b.AddArmy(ECombatSide(side),TCreatureType(type),1,pos,0,0);
}

// How much faster the better tactician's henchman is.
static int advantage(const combatManager& battle,int side)
{
    if (!replaceTactics())
        return 0;
    int skill[2];
    for (int i = 0; i < 2; ++i)
        skill[i] = battle.Heroes[i] ? battle.Heroes[i]->SSLevel[eSecSkillBattleTactics] : 0;
    return max(0,skill[side]-skill[1-side]);
}

void putHenchmen(combatManager& battle)
{
    memset(s_hired,0,sizeof(s_hired));
    memset(s_pupils,0,sizeof(s_pupils));
    if (!handles(onHenchRules))
        return;
    for (int side = 0; side < 2; ++side) {
        hero* who = battle.Heroes[side];
        if (!who || unsigned(who->playerOwner)>=kNumPlayers || unsigned(who->id)>=kNumHeroes ||
            gpGame->GetHero(who->id)!=who)
            continue;
        Retainer& v = s_hired[side];
        v.human = gpGame->IsHuman(who->playerOwner);
        if (!v.human)
            selectHench(who,-1,false,battle.Armies[side]);
        Henchman n;
        HenchSettings s;
        HenchStatsResult r;
        if (!henchState(who->id,n) || n.status!=Active || !henchSettings(who->id,s) ||
            !henchStats(who,r,v.human,advantage(battle,side)))
            continue;
        army* a = position(battle,side,n.unit);
        if (!a)
            continue;
        v.who = who;
        v.initial = who->experience;
        v.stack = a;
        v.type = n.unit;
        v.generation = stackGeneration(*a);
        v.damage = r.bonusDamage;
        v.guards = r.guards;
        TCreatureTypeTraits& t = a->sMonInfo;
        t.attackSkill += r.attack;
        t.defenseSkill += r.defense;
        t.damageLowBound += r.low;
        t.damageHighBound += r.high;
        t.speed += r.speed;
        t.hitPoints += r.health;
        a->origHitPoints = t.hitPoints;
        // Disguise has no effect in a battle. It colors the number of the stack.
        a->SetSpellInfluence(eSpellDisguise,1000,eMasteryNone,NULL);
        t.m_numSpells += r.bonusCasts;
        if (s.ranks)
            henchRank(*a,r.stackXP,s.banners ? n.banner : -1);
    }
}

int henchDamage(const combatManager& battle,int damage)
{
    if (damage<=0 || battle.giNextAction!=COMBAT_ACTION_ARMY_CAST_SPELL ||
        unsigned(battle.currArmyGroup)>=2 || unsigned(battle.currArmyIndex)>=combatManager::MAX_COMBAT_ARMIES ||
        !isHench(battle.get_current_army()))
        return damage;
    int bonus = s_hired[battle.currArmyGroup].damage;
    if (bonus<0)
        return damage+bonus > 0 ? damage+bonus : 0;
    return damage>INT_MAX-bonus ? INT_MAX : damage+bonus;
}

// A recruit that attracts dead souls cannot grow beyond two. Resolve
// survival only after the final action, including any resurrection.
void henchAction(combatManager& battle)
{
    for (int side = 0; side < 2; ++side) {
        Retainer& v = s_hired[side];
        if (!isHench(v.stack) || v.who!=battle.Heroes[side])
            continue;
        if (v.stack->numTroops>2) {
            v.stack->numTroops = 2;
            v.stack->residualDamage = 0;
        }
    }
}

bool keepsSpell(int spell)
{
    return spell==eSpellDisguise && handles(onHenchRules);
}

void henchHover(const combatManager& battle,int hex,char* text)
{
    if (!combatManager::ValidHex(hex) || !battle.cell[hex].HasArmy())
        return;
    for (int side = 0; side < 2; ++side) {
        const Retainer& v = s_hired[side];
        if (!isHench(v.stack) || v.who!=battle.Heroes[side])
            continue;
        int from = v.stack->gridIndex;
        int front = v.stack->Is(creatureDoubleWide) ? from+(side ? -1 : 1) : from;
        HenchStatsResult r;
        if ((hex==from || hex==front) && henchStats(v.who,r,v.human)) {
            strcat(text," ");
            strcat(text,r.hint);
            return;
        }
    }
}

void finishHenchmen(combatManager& battle)
{
    memset(s_pupils,0,sizeof(s_pupils));
    for (int side = 0; side < 2; ++side) {
        const Retainer& v = s_hired[side];
        if (!v.stack || v.who!=battle.Heroes[side] || rematchAsked())
            continue;
        const bool alive = isHench(v.stack) && v.stack->numTroops>0;
        const Pupil pupil = {v.who,v.type,v.initial,v.human,alive};
        s_pupils[side] = pupil;
    }
    memset(s_hired,0,sizeof(s_hired));
}

// Match the deployed identity again before crediting the battle.
void trainHenchmen(hero* attacker,hero* defender)
{
    hero* heroes[2] = {attacker,defender};
    for (int side = 0; side < 2; ++side) {
        const Pupil p = s_pupils[side];
        s_pupils[side].who = NULL;
        hero* who = heroes[side];
        HenchReward e = {{0}};
        if (!who || p.who!=who || unsigned(who->id)>=kNumHeroes || gpGame->GetHero(who->id)!=who ||
            !henchState(who->id,e.npc) || e.npc.status!=Active || e.npc.unit!=p.type ||
            !henchSettings(who->id,e.settings))
            continue;
        e.human=p.human;
        e.level=who->Level;
        e.tier=akCreatureTypeTraits[p.type].level;
        e.alive=p.alive;
        const __int64 gain=__int64(who->experience)-p.initial;
        e.gain=gain<0 ? 0 : gain>INT_MAX ? INT_MAX : int(gain);
        HenchRewardResult r = {0};
        r.npc=e.npc;
        if (emit(e,r))
            saveHenchman(who->id,r.npc);
    }
}
} // namespace Era
