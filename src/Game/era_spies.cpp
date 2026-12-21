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
#include "era_research.h"
#include "era_creatures.h"
#include "era_spies.h"
#include "era_calendar.h"
#include "era_bank.h"
#include "castle.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// A single duty determines the state. 0 none, 1 trained, +2 and up a
// destination, negative for the counter-spy guarding a friendly town.
enum SpyField { Duty, Departure, Successes, PriorDay, Attempts, Fields };
static int spy(int id, SpyField field)
{
    return read(SpyRecord,id*Fields+field);
}

static void record(int id, SpyField field, int value)
{
    store(SpyRecord,id*Fields+field,value);
}

void forgetSpy(int id)
{
    if (handles(onSpyOrders) && unsigned(id)<kNumHeroes)
        for (int i=0; i<Fields; ++i)
            record(id,SpyField(i),0);
}

void recruitSpy(hero* h)
{
    if (!handles(onSpyOrders) || unsigned(h->id)>=kNumHeroes || spy(h->id,Duty))
        return;
    SpyOrders e={h->SSLevel[eSecSkillScouting],true};
    SpyOrdersResult r={0};
    if (emit(e,r) && r.recruit)
        record(h->id,Duty,1);
}

static bool defended(int townId)
{
    int owner=gpGame->GetTown(townId)->playerOwner;
    for (int i=0; i<kNumHeroes; ++i)
        if (spy(i,Duty)==-townId-2 && owner>=0 && gpGame->GetHero(THeroID(i))->playerOwner==owner)
            return true;
    return false;
}

static bool orders(hero* h,int city,bool guard,SpyOrdersResult& r)
{
    if (!handles(onSpyOrders) || unsigned(city)>=gpGame->townPool.size() ||
        unsigned(h->id)>=kNumHeroes || unsigned(h->playerOwner)>=8)
        return false;
    town& site=*gpGame->GetTown(city);
    int status=spy(h->id,Duty);
    SpyOrders e={h->SSLevel[eSecSkillScouting],false,status!=0,site.playerOwner==h->playerOwner,guard,
        gpGame->get_current_turn()-spy(h->id,Departure),status==1,defended(city)};
    if (e.waiting && !guard && site.mapX<MAP_WIDTH && site.mapY<MAP_HEIGHT &&
        site.mapZ<gpGame->GetNumMapLevels())
        e.revealed=(*GetMapExtraPtr(site.mapX,site.mapY,site.mapZ)&(1<<h->playerOwner))!=0;
    return emit(e,r);
}

bool sendSpy(hero* h, int city, bool guard)
{
    SpyOrdersResult r={0};
    if (!orders(h,city,guard,r) || !r.send)
        return false;
    forgetSpy(h->id);
    record(h->id,Duty,guard ? -city-2 : city+2);
    record(h->id,Departure,gpGame->get_current_turn());
    return true;
}

static void message(const char* body)
{
    NormalDialog(body,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

static int spells(const town& site,int* book)
{
    int count=0;
    for (int level=0; level<site.mageLevel && level<5; ++level)
        for (int slot=0; slot<site.maxTownSpellAvailable[level] && slot<6; ++slot) {
            if (pendingResearch(site,level,slot))
                continue;
            int spell=site.townSpells[level][slot];
            if (unsigned(spell)<kNumSpells && akSpellTraits[spell].m_name)
                book[count++]=spell;
        }
    return count;
}

static int balance(int owner,int resource)
{
    if (owner<0)
        return 0;
    return resource==7 ? read(Mithril,owner) : gpGame->player[owner].resources[resource];
}

static void report(town& site,bool economy)
{
    char line[120];
    std::string list=site.cName+"\n";
    if (economy)
        for (int i=0; i<8; ++i) {
            sprintf(line,"\n%.65s %d",i<7 ? gResourceNames[i] : "Mithril",balance(site.playerOwner,i));
            list+=line;
        }
    list+="\n\n{Buildings}";
    for (int b=0; b<44; ++b)
        if (site.HasBuilding(b,false)) {
            if (list.size()>410) {
                message(list.c_str());
                list="";
            }
            sprintf(line,"\n%.110s",GetBuildingName(TTownType(site.townType),b));
            list+=line;
        }
    int book[30];
    int count=spells(site,book);
    if (count)
        list+="\n\n{Spells}";
    for (int j=0; j<count; ++j) {
        if (list.size()>410) {
            message(list.c_str());
            list="";
        }
        list+="\n";
        list+=akSpellTraits[book[j]].m_name;
    }
    message(list.c_str());
    if (site.garrisonHero>=0)
        inspectHero(gpGame->GetHero(site.garrisonHero));
    if (site.occupyingHero>=0)
        inspectHero(gpGame->GetHero(site.occupyingHero));
}

static void demolish(town& site,int target)
{
    __int64 mask=0;
    for (int id=0; id<MAX_BUILDING_TYPE; ++id)
        if (id!=target && site.HasBuilding(id,false))
            mask|=bitNumber[id];
    site.set_mask(mask);
    if (target<5 && site.mageLevel>target)
        site.mageLevel=target;
    site.set_spells_available();
}

bool mission(hero* h,Assignment job,int index,bool announce)
{
    if (!handles(onSpyMission) || unsigned(job)>=6 || unsigned(index)>=8)
        return false;
    int city=spy(h->id,Duty)-2;
    SpyOrdersResult plan={0};
    if (!orders(h,city,false,plan) || !plan.operations[job])
        return false;
    town& site=*gpGame->GetTown(city);
    int owner=site.playerOwner;
    if (owner<0 && (job==StealResource || job==StealScroll))
        return false;
    int day=gpGame->get_current_turn();
    SpyMission e={job,h->id,site.townType};
    e.fort=site.HasBuilding(CASTLE_CASTLE_ID,false) ? 3 :
           site.HasBuilding(CASTLE_CITADEL_ID,false) ? 2 : site.HasBuilding(CASTLE_FORT_ID,false);
    e.guard=defended(city);
    e.success=spy(h->id,Successes);
    if (spy(h->id,PriorDay)==day)
        e.attempts=spy(h->id,Attempts);
    e.index=index;
    e.unit=-1;
    int spell=-1;
    armyGroup& troops=site.get_army();
    if (job==StealResource) {
        e.available=balance(owner,index);
        if (e.available<0)
            e.available=0;
    } else if (job==StealScroll) {
        int book[30],count=spells(site,book);
        if (!count || h->get_number_in_backpack(true)>=HERO_BACKPACK_CAPACITY)
            return false;
        spell=book[Random(0,count-1)];
        e.spellLevel=akSpellTraits[spell].m_level;
    } else if (job==GarrisonRaid) {
        index=Random(0,6);
        e.unit=troops.armies[index];
        e.available=e.unit<0 ? 0 : troops.numTroops[index];
    } else if (job==DwellingRaid) {
        if (index>6)
            return false;
        e.available=max(site.population[index],site.population[index+7]);
    } else if (job==Sabotage) {
        for (int b=0; b<44; ++b)
            e.built[b]=site.HasBuilding(b,false);
    }
    SpyMissionResult r;
    for (int trial=0; trial<21; ++trial) {
        for (int j=0; j<5; ++j)
            e.dice[j]=Random(1,21);
        if (job==Sabotage)
            e.building=Random(0,32);
        memset(&r,0,sizeof(r));
        r.demolish=-1;
        if (!emit(e,r) || r.amount>e.available)
            return false;
        if (!r.retry)
            break;
    }
    if (r.lost) {
        forgetSpy(h->id);
        if (announce)
            message("The spy was exposed. Gain another level to train a replacement.");
        return true;
    }
    if (r.report && announce)
        report(site,r.resources!=0);
    if (job==StealResource && r.amount) {
        int to=h->playerOwner;
        if (balance(to,index)>INT_MAX-r.amount)
            return false;
        if (index==7) {
            store(Mithril,owner,e.available-r.amount);
            store(Mithril,to,balance(to,index)+r.amount);
        } else {
            gpGame->player[owner].resources[index]-=r.amount;
            gpGame->player[to].resources[index]+=r.amount;
        }
    } else if (r.steal && spell>=0) {
        if (!h->GiveArtifact(type_artifact(SpellID(spell)),false,false))
            return false;
    } else if (job==GarrisonRaid && r.amount && r.amount<e.available)
        troops.numTroops[index]-=r.amount;
    else if (job==DwellingRaid) {
        site.population[index]=max(0,site.population[index]-r.amount);
        site.population[index+7]=max(0,site.population[index+7]-r.amount);
    } else if (job==Sabotage && r.demolish>=0 && e.built[r.demolish])
        demolish(site,r.demolish);
    record(h->id,Attempts,r.attempts);
    record(h->id,PriorDay,day);
    record(h->id,Successes,r.success);
    if (announce && !r.report) {
        char result[240];
        if (r.steal && spell>=0)
            sprintf(result,"Stolen spell scroll: %.150s",akSpellTraits[spell].m_name);
        else if (r.demolish>=0)
            sprintf(result,"Demolished %.150s",GetBuildingName(TTownType(site.townType),r.demolish));
        else if (r.amount)
            sprintf(result,"%s: %d",job==StealResource ? "Stolen" : "Losses per stack",r.amount);
        else
            strcpy(result,"The mission yielded nothing.");
        message(result);
    }
    return true;
}

bool manageSpy(hero* h)
{
    if (!handles(onSpyOrders) || h->playerOwner!=gpGame->GetLocalPlayerGamePos())
        return false;
    int id=h->id,status=spy(id,Duty);
    if (!status) {
        message("Gain a level with Scouting to train a spy.");
        return true;
    }
    if (status==1) {
        const char* modes[]={"Infiltrate a discovered town","Guard one of your towns"};
        int pick=choose("Spy orders",modes,h->SSLevel[eSecSkillScouting]>=3 ? 2 : 1);
        char name[96];
        if (pick<0 || !textInput("Spy orders","Town name",name,sizeof(name)))
            return true;
        for (int i=0; i<gpGame->townPool.size(); ++i)
            if (!_stricmp(name,gpGame->GetTown(i)->cName.c_str()) && sendSpy(h,i,pick==1)) {
                message(pick ? "Counter-spy assigned." : "Your spy will arrive in three days.");
                return true;
            }
        message("No eligible town found.");
        return true;
    }
    int city=status<0 ? -status-2 : status-2;
    SpyOrdersResult r={0};
    if (!orders(h,city,status<0,r) || r.recall) {
        record(id,Duty,1);
        message("Your spy has returned.");
        return true;
    }
    town& site=*gpGame->GetTown(city);
    char title[200];
    sprintf(title,"{%.90s}\nSuccessful missions: %d",site.cName.c_str(),spy(id,Successes));
    if (r.delay) {
        sprintf(title,"Days until arrival: %d",r.delay);
        message(title);
        return true;
    }
    const char* labels[]={"Status report","Steal resources","Steal a spell scroll",
                          "Attack the garrison","Attack a dwelling","Sabotage a building"};
    const char* menu[7]={"Withdraw spy"};
    int jobs[7],count=1;
    for (int i=0; i<6; ++i)
        if (r.operations[i] && (site.playerOwner>=0 || (i!=StealResource && i!=StealScroll))) {
            menu[count]=labels[i];
            jobs[count++]=i;
        }
    int choice=choose(title,menu,count);
    if (choice==0)
        record(id,Duty,1);
    else if (choice>0) {
        Assignment job=Assignment(jobs[choice]);
        int subject=0;
        if (job==StealResource) {
            const char* names[8];
            for (int j=0; j<7; ++j)
                names[j]=gResourceNames[j];
            names[7]="Mithril";
            subject=choose("Resource",names,8);
        } else if (job==DwellingRaid) {
            const char* dwellings[]={"Level 1","Level 2","Level 3","Level 4","Level 5","Level 6","Level 7"};
            subject=choose("Dwelling",dwellings,7);
        }
        if (subject>=0 && !mission(h,job,subject,true))
            message("No eligible target.");
    }
    return true;
}
}
