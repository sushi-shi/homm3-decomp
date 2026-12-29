#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "textresource.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_actor.h"
#include "era_creatures.h"
#include "era_sites.h"
#include "era_calendar.h"
#include "era_dialog.h"
#include "era_window.h"
#include "era_freelancers.h"
#include "advmgr.h"
#include "bridge.h"
#include "state.h"
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include <algorithm>
#include <vector>

extern const TTextResource* PlayerColors;

namespace Era {

// A company on the map takes one of the places of the wandering monsters. Its place holds the
// map object in WanderingTroops and these numbers in HiredBand. The bands of a week of monsters
// have no employer and hunt any hero.
enum BandField {
    Employer,       // player + 1, or 0
    Quarry,         // what it hunts, see Hunt
    QuarryId,       // the hero or the player
    Plan,           // what it does today, see Order
    Turn,           // the player in whose turn it does that
    Goal,           // the cell it does that to
    QuarryOwner,    // original kingdom of a hired hero target, plus one
};
enum Hunt { AnyHero, OneHero, OnePlayer };
enum Order { Wait, March, Strike };

// What the guild says, in the order of HirerTalk.
enum Talk {
    TalkGuild, TalkBusy, TalkNoEnemy, TalkNobody, TalkOffers, TalkLeave, TalkTooPoor, TalkConfirm,
    TalkThanks, TalkWhom, TalkStill, TalkRefund, TalkWhichHero, TalkUnknownHero, TalkHeroAway,
    TalkOwnSelf, TalkOwnHero, TalkHuntHero, TalkWhichPlayer, TalkHuntPlayer, TalkWords, TalkBetrayed
};

static int field(int band, BandField what)
{
    return read(HiredBand,bandKey(band)+what);
}

static void setField(int band, BandField what, int value)
{
    store(HiredBand,bandKey(band)+what,value);
}

static NewmapCell* bandCell(int band, type_point& at)
{
    NewfullMap& map = gpGame->worldMap;
    int id = read(WanderingTroops,band)-1;
    if (id<0 || id>=map.Objects.size())
        return NULL;
    at = type_point(map.Objects[id].x,map.Objects[id].y,map.Objects[id].z);
    NewmapCell* cell = gpGame->get_cell(at);
    return cell->type==MONSTER && cell->object_type_index==id ? cell : NULL;
}

static bool insideMap(const type_point& p)
{
    return unsigned(p.x)<MAP_WIDTH && unsigned(p.y)<MAP_HEIGHT &&
        unsigned(p.z)<gpGame->GetNumMapLevels();
}

static bool passable(const type_point& p)
{
    if (!insideMap(p))
        return false;
    const NewmapCell& c = *gpGame->get_cell(p);
    return c.Passable && !c.IsBlocked && !c.is_trigger && c.GroundSet<eTerrainWater && c.type==NOTHING;
}

static bool enemy(int player, int other)
{
    return unsigned(player)<kNumPlayers && unsigned(other)<kNumPlayers && player!=other &&
        !gpGame->playerDead[other] && !gpGame->OnSameTeam(player,other);
}

static bool huntable(int player, int id)
{
    if (unsigned(id)>=kNumHeroes)
        return false;
    const hero& h = gpGame->heroPool[id];
    return h.is_on_map() && insideMap(h.get_location()) && enemy(player,h.playerOwner);
}

static bool visibleEnemy(int player, int id, int layer)
{
    if (!mapExtra || !huntable(player,id))
        return false;
    const hero& h = gpGame->heroPool[id];
    return h.mapZ==layer && (*GetMapExtraPtr(h.mapX,h.mapY,h.mapZ)&(1<<player))!=0;
}

static bool targetAlive(int band)
{
    const int employer = field(band,Employer)-1;
    const int id = field(band,QuarryId);
    if (field(band,Quarry)==OnePlayer)
        return enemy(employer,id);
    return field(band,Quarry)==OneHero && huntable(employer,id) &&
        gpGame->heroPool[id].playerOwner+1==field(band,QuarryOwner);
}

// The distance of every cell from one place. A straight step costs 2 and a slanted one 3. The
// place itself has 1, 0 stands for a cell that cannot be reached and -1 for a blocked one.
class Distances {
public:
    Distances(const type_point& from, const type_point& also);
    int at(int x, int y) const;
private:
    std::vector<short> m_cost;
};

int Distances::at(int x, int y) const
{
    return x<0 || x>=MAP_WIDTH || y<0 || y>=MAP_HEIGHT ? -1 : m_cost[y*MAP_WIDTH+x];
}

Distances::Distances(const type_point& from, const type_point& also)
    : m_cost(MAP_WIDTH*MAP_HEIGHT,-1)
{
    int x, y;
    for (y=0; y<MAP_HEIGHT; ++y)
        for (x=0; x<MAP_WIDTH; ++x)
            if (passable(type_point(x,y,from.z)))
                m_cost[y*MAP_WIDTH+x] = 0;
    m_cost[also.y*MAP_WIDTH+also.x] = 0;
    m_cost[from.y*MAP_WIDTH+from.x] = 1;
    // Cells wait in the row of their distance. A step leads one to three rows on.
    std::vector<int> rows[4];
    int waiting = 1;
    rows[1].push_back(from.y*MAP_WIDTH+from.x);
    for (int cost=1; waiting; ++cost) {
        std::vector<int>& row = rows[cost&3];
        for (unsigned i=0; i<row.size(); ++i) {
            --waiting;
            int here = row[i];
            if (m_cost[here]!=cost)
                continue;
            for (int dy=-1; dy<=1; ++dy)
                for (int dx=-1; dx<=1; ++dx) {
                    int next = at(here%MAP_WIDTH+dx,here/MAP_WIDTH+dy);
                    int total = cost+(dx && dy ? 3 : 2);
                    if (next<0 || (next && next<=total))
                        continue;
                    m_cost[here+dy*MAP_WIDTH+dx] = short(total);
                    rows[total&3].push_back(here+dy*MAP_WIDTH+dx);
                    ++waiting;
                }
        }
        row.clear();
    }
}

static bool samePlace(const type_point& a, const type_point& b)
{
    return a.x==b.x && a.y==b.y && a.z==b.z;
}

// The neighbour that is the nearest to the middle of the field.
static type_point firstStep(const type_point& from, const Distances& field)
{
    int least = field.at(from.x,from.y);
    type_point result = from;
    for (int dx=-1; dx<=1; ++dx)
        for (int dy=-1; dy<=1; ++dy) {
            int cost = field.at(from.x+dx,from.y+dy);
            if (cost>0 && cost<least) {
                least = cost;
                result = type_point(from.x+dx,from.y+dy,from.z);
            }
        }
    return result;
}

enum Route { NoRoute, Far, Beside, Reached, Toward, BesidePoint, AtPoint };

// Looks for the way to a goal. If there is none, the straight line from the goal back to the
// monster is searched for the first cell that can be reached.
//
//    G..        G goal, M monster
//    ##*..      * first cell of the line on this side of the
//    ..##.M     wall, which it walks to instead
static Route findRoute(const type_point& from, const type_point& to, type_point& next)
{
    next = from;
    if (!insideMap(from) || !insideMap(to))
        return NoRoute;
    if (from.z==to.z) {
        if (samePlace(from,to))
            return Reached;
        Distances field(to,from);
        if (field.at(from.x,from.y)>0) {
            next = firstStep(from,field);
            return samePlace(next,to) ? Beside : Far;
        }
    }
    int dx = from.x-to.x, dy = from.y-to.y;
    int width = abs(dx), height = abs(dy);
    bool flat = width>=height;
    int longer = flat ? width : height, shorter = flat ? height : width;
    int stepX = dx<0 ? -1 : 1, stepY = dy<0 ? -1 : 1;
    int error = longer;
    int x = to.x, y = to.y;
    if (!longer)
        return NoRoute;
    Distances reach(from,from);
    for (int i=0; i<=longer; ++i) {
        type_point p(x,y,from.z);
        if (samePlace(p,from))
            return AtPoint;
        // A blocked cell counts too if one of its neighbours can be reached.
        bool found = false;
        for (int ny=-1; ny<=1; ++ny)
            for (int nx=-1; nx<=1; ++nx)
                if ((nx || ny) && reach.at(x+nx,y+ny)>0)
                    found = true;
        if (found) {
            next = firstStep(from,Distances(p,from));
            return samePlace(next,p) ? BesidePoint : Toward;
        }
        error -= 2*shorter;
        if (flat)
            x += stepX;
        else
            y += stepY;
        if (error<0) {
            error += 2*longer;
            if (flat)
                y += stepY;
            else
                x += stepX;
        }
    }
    return NoRoute;
}

static void give(int band, Order order, int player, const type_point& at, const type_point& next)
{
    if (samePlace(at,next))
        return;
    setField(band,Plan,order);
    setField(band,Turn,player);
    setField(band,Goal,next.x|next.y<<8|next.z<<16);
}

// The original engine plans the steps of all wandering monsters when a day begins, with the
// heroes where they stand then, and carries them out in the turn of the player they go for.
static void planBand(int band, const type_point& at)
{
    int i;
    type_point next;
    int player = -1;
    setField(band,Plan,Wait);
    if (field(band,Quarry)!=AnyHero && !targetAlive(band)) {
        // A company that loses its contract turns on the nearest hero.
        setField(band,Quarry,AnyHero);
        setField(band,QuarryId,0);
        setField(band,QuarryOwner,0);
    }
    if (field(band,Quarry)==OneHero) {
        hero* prey = gpGame->GetHero(THeroID(field(band,QuarryId)));
        Route route = findRoute(at,prey->get_location(),next);
        if (route!=NoRoute)
            give(band,route==Beside ? Strike : March,prey->playerOwner,at,next);
        return;
    }
    if (field(band,Quarry)==OnePlayer)
        player = field(band,QuarryId);
    // How far it sees to every side. The guild gives its companies the size of the map
    // (57 wog - freelancers guild.erm:612), all others keep 20 (h3era.exe 0x77AB8A).
    const int sight = field(band,Employer) ? MAP_WIDTH : 20;
    int nearest = -1, distance = INT_MAX;
    for (i=0; i<kNumHeroes; ++i) {
        hero* h = gpGame->GetHero(THeroID(i));
        if (h->playerOwner<0 || !h->is_on_map() || (player>=0 && h->playerOwner!=player) || h->mapZ!=at.z)
            continue;
        int d = abs(h->mapX-at.x)+abs(h->mapY-at.y);
        if (max(abs(h->mapX-at.x),abs(h->mapY-at.y))<=sight && d<distance) {
            distance = d;
            nearest = i;
        }
    }
    if (nearest>=0) {
        hero* h = gpGame->GetHero(THeroID(nearest));
        Route route = findRoute(at,type_point(h->mapX,h->mapY,h->mapZ),next);
        if (route==Beside)
            give(band,Strike,h->playerOwner,at,next);
        else if (route!=NoRoute)
            give(band,March,h->playerOwner,at,next);
        if (field(band,Plan)!=Wait)
            return;
    }
    nearest = -1;
    distance = INT_MAX;
    for (i=0; i<gpGame->townPool.size(); ++i) {
        const town& t = gpGame->townPool[i];
        if ((player>=0 && t.playerOwner!=player) || t.mapZ!=at.z)
            continue;
        int d = abs(t.mapX-at.x)+abs(t.mapY-at.y);
        if (max(abs(t.mapX-at.x),abs(t.mapY-at.y))<=sight && d<distance) {
            distance = d;
            nearest = i;
        }
    }
    if (nearest>=0) {
        const town& t = gpGame->townPool[nearest];
        // It waits in front of the gate and never attacks the town.
        if (findRoute(at,type_point(t.mapX,t.mapY+1,t.mapZ),next)!=NoRoute)
            give(band,March,t.playerOwner,at,next);
    }
}

// The company reaches somebody while it looks for one hero. From now on it hunts all heroes of
// that hero's player.
static void strikeHero(int band, bool human, const NewmapCell& cell)
{
    if (field(band,Quarry)!=OneHero)
        return;
    int owner = gpGame->GetHero(THeroID(field(band,QuarryId)))->playerOwner;
    setField(band,Quarry,OnePlayer);
    setField(band,QuarryId,owner);
    if (human)
        NormalDialog(cell.monster_info.custom
            ? gpGame->worldMap.CustomMonsterList[cell.monster_info.index].Message.c_str() : "",
            NORMAL_DIALOG_DEFAULT);
}

static void moveBand(int band, int player)
{
    type_point at;
    NewmapCell* cell = bandCell(band,at);
    if (!cell) {
        releaseBand(band);
        return;
    }
    if (field(band,Turn)!=player || field(band,Plan)==Wait)
        return;
    int goal = field(band,Goal);
    type_point next(goal&255,goal>>8&255,goal>>16);
    Order order = Order(field(band,Plan));
    setField(band,Plan,Wait);
    if (!insideMap(next) || (field(band,Quarry)!=AnyHero && !targetAlive(band)))
        return;
    int id = read(WanderingTroops,band)-1;
    if (order==March) {
        if (!passable(next))
            return;
        moveMonster(id,cell->extraInfo,next);
        updateGuarded(at);
        updateGuarded(next);
        return;
    }
    NewmapCell* there = gpGame->get_cell(next);
    if (there->type!=HERO || unsigned(there->extraInfo)>=kNumHeroes ||
        (field(band,Quarry)==OneHero && there->extraInfo!=field(band,QuarryId)))
        return;
    hero* prey = gpGame->GetHero(THeroID(there->extraInfo));
    if (prey->playerOwner!=player)
        return;
    const MemoryActor actor = MemoryActor::forHero(prey->id,player);
    strikeHero(band,gpGame->IsLocalHuman(player),*cell);
    if (!actor.current() || bandCell(band,at)!=cell)
        return;
    int left = cell->monster_info.qty;
    gpAdvManager->CombatMonsterEvent(prey,TCreatureType(cell->objectIndex),&left,cell,at,
                                     eCreatureNone,0,0,eCreatureNone,0,0);
    if (!actor.sameMap() || bandCell(band,at)!=cell || read(WanderingTroops,band)!=id+1)
        return;
    if (left<=0) {
        releaseBand(band);
        gpAdvManager->EraseObj(cell,at,true);
        return;
    }
    cell->monster_info.qty = left;
    gpGame->worldMap.Objects[id].extraInfo = cell->extraInfo;
}

void drawCompanies()
{
    if (!handles(onContracts))
        return;
    Contracts e = {{0}};
    int i;
    for (i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i)
        e.units[i] = unitAvailable(i) && hasTemplate(MONSTER,i);
    ContractsResult r;
    for (i=0; i<6; ++i)
        r.offers[i] = -1;
    if (!emit(e,r))
        return;
    for (i=0; i<6; ++i)
        store(OfferedBand,i,r.offers[i]+1);
}

// 0x7053A7: before the scripts of the day, so a band that comes today stays today.
void planBands()
{
    type_point at;
    for (int i=0; i<Wanderers; ++i)
        if (read(WanderingTroops,i)) {
            if (bandCell(i,at))
                planBand(i,at);
            else
                releaseBand(i);
        }
}

void pursueBands(int player)
{
    if (unsigned(player)>=8)
        return;
    for (int i=0; i<Wanderers; ++i)
        if (read(WanderingTroops,i))
            moveBand(i,player);
}

static bool quote(int index, FreelancersResult& result)
{
    int unit = read(OfferedBand,index)-1;
    if (unit<0 || unit>=kNumCreatureAndSiegeWeaponTypes)
        return false;
    Freelancers e = {unit,creatureTable[unit].level,gpGame->get_current_turn(),creatureTable[unit].cost[GOLD]};
    strncpy(e.one,creatureTable[unit].m_name,sizeof(e.one)-1);
    strncpy(e.many,creatureTable[unit].m_plural_name,sizeof(e.many)-1);
    memset(&result,0,sizeof(result));
    return emit(e,result) && result.count >= 1 && result.count <= 4095;
}

static bool speak(int topic, HirerTalk& e, HirerTalkResult& r)
{
    e.topic = topic;
    memset(&r,0,sizeof(r));
    return emit(e,r);
}

// Says one of the texts. The pictures are optional.
static bool say(int topic, HirerTalk& e, int kind = -1, int number = 0, int kind2 = -1, int number2 = 0)
{
    HirerTalkResult r;
    if (!speak(topic,e,r))
        return false;
    NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,kind,number,kind2,number2,-1,0,-1,0);
    return true;
}

static bool asks(int topic, HirerTalk& e, int kind = -1, int number = 0, int kind2 = -1, int number2 = 0)
{
    HirerTalkResult r;
    if (!speak(topic,e,r))
        return false;
    NormalDialog(r.text,NORMAL_DIALOG_YESNO,-1,-1,kind,number,kind2,number2,-1,0,-1,0);
    return gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT;
}

static int choose(int topic, HirerTalk& e)
{
    HirerTalkResult r;
    if (!speak(topic,e,r))
        return -1;
    const char* rows[] = {r.names[0],r.names[1],"Leave"};
    return askRadio(r.text,rows,3,0);
}

// A company must have a free square southwest of the guild's entrance G.
//   . G
//   H .
bool sendBand(hero* employer, const type_point& guild, int unit, int count, bool oneHero, int id,
              const char* message)
{
    const type_point p(guild.x-1,guild.y+1,guild.z);
    const int band = wanderSlot(KnownWanderers);
    if (!employer || !handles(onContracts) || !insideMap(guild) || !passable(p) || band<0 ||
        count<1 || count>4095 || !unitAvailable(unit) || !hasTemplate(MONSTER,unit) ||
        !MemoryActor::forHero(employer->id,employer->playerOwner).current())
        return false;
    const int owner = employer->playerOwner;
    if (oneHero ? !visibleEnemy(owner,id,guild.z) : !enemy(owner,id))
        return false;
    ExtraInfoUnion data;
    data.extraInfo = 0;
    data.monster_info.qty = count;
    data.monster_info.never_flee = 1;
    data.monster_info.disposition = 10;
    if (!setUpBand(data,message,eArtifactNone))
        return false;
    gpGame->InsertObject(p.x,p.y,p.z,MONSTER,unit,data.extraInfo);
    NewmapCell* cell = gpGame->get_cell(p);
    if (cell->type!=MONSTER || cell->objectIndex!=unit || cell->object_type_index<0)
        return false;
    releaseBand(band);
    store(WanderingTroops,band,cell->object_type_index+1);
    setField(band,Employer,owner+1);
    setField(band,Quarry,oneHero ? OneHero : OnePlayer);
    setField(band,QuarryId,id);
    if (oneHero)
        setField(band,QuarryOwner,gpGame->heroPool[id].playerOwner+1);
    updateGuarded(p);
    return true;
}

// Keep IDs behind the visible choices. Two enemy heroes can have the same name.
static int chooseEnemyHero(const MemoryActor& actor, int player, int layer, HirerTalk& e)
{
    HirerTalkResult r;
    if (!speak(TalkWhichHero,e,r))
        return -1;
    int targets[kNumHeroes], count=0;
    for (int id=0; id<kNumHeroes; ++id)
        if (visibleEnemy(player,id,layer))
            targets[count++]=id;
    if (!count) {
        say(TalkHeroAway,e);
        return -1;
    }
    int start=0;
    while (actor.current()) {
        char choices[10][96];
        const char* rows[12];
        int n=min(10,count-start);
        for (int i=0; i<n; ++i) {
            const hero& prey=gpGame->heroPool[targets[start+i]];
            if (!visibleEnemy(player,prey.id,layer))
                return -1;
            sprintf(choices[i],"%s (%.52s, %d, %d)",prey.name,PlayerColors->GetText(prey.playerOwner),
                    prey.mapX,prey.mapY);
            rows[i]=choices[i];
        }
        int size=n;
        if (count>10)
            rows[size++]="Next page";
        rows[size++]="Cancel";
        int choice=askRadio(r.text,rows,size,size-1);
        if (!actor.current() || choice<0 || choice>=size-1)
            return -1;
        if (choice<n)
            return targets[start+choice];
        start=start+n<count ? start+n : 0;
    }
    return -1;
}

static void hireCompany(hero* h, const type_point& point)
{
    const int player=h->playerOwner;
    const MemoryActor actor=MemoryActor::forHero(h->id,player);
    const type_point origin=h->get_location();
    const int day=gpGame->get_current_turn();
    HirerTalk e = {0};
    HirerTalkResult r;
    FreelancersResult offers[6];
    int units[6];
    const char* rows[7];
    int i, n = 0;
    bool foe = false;
    for (i=0; i<kNumPlayers; ++i)
        foe = foe || enemy(player,i);
    if (!foe) {
        say(TalkNoEnemy,e);
        return;
    }
    for (i=0; i<6; ++i) {
        const bool there = quote(i,offers[i]);
        units[i] = read(OfferedBand,i)-1;
        rows[i] = there ? offers[i].line : "";
        n += there;
    }
    if (!n) {
        say(TalkNobody,e);
        return;
    }
    if (!speak(TalkOffers,e,r))
        return;
    rows[6] = r.names[0];
    const int offer = askRadio(r.text,rows,7,6);
    if (!actor.current() || offer<0 || offer>=6 || !*rows[offer])
        return;
    const int cost=offers[offer].cost;
    const int unit=units[offer];
    e.count=offers[offer].count;
    e.unit=unit;
    int picture=e.count*65536+unit;
    if (gpGame->player[player].resources[GOLD]<cost) {
        say(TalkTooPoor,e);
        return;
    }
    if (!asks(TalkConfirm,e,GOLD,cost,RES_MONSTER,picture))
        return;
    while (actor.current()) {
        const int hunt=choose(TalkWhom,e);
        if (!actor.current() || hunt<0 || hunt>1)
            return;
        const bool one=hunt==0;
        int target=-1;
        if (one)
            target=chooseEnemyHero(actor,player,point.z,e);
        else if (speak(TalkWhichPlayer,e,r))
            target=askPlayer(r.text,player,EnemyFlags);
        if (!actor.current())
            return;
        if (one ? !visibleEnemy(player,target,point.z) : !enemy(player,target)) {
            if (asks(TalkStill,e))
                continue;
            return;
        }
        char words[64]="";
        if (!speak(TalkWords,e,r) || !askText(r.text,r.names[0],words,sizeof(words)))
            return;
        if (!actor.current() || !samePlace(origin,h->get_location()) || gpGame->get_current_turn()!=day)
            return;
        FreelancersResult latest;
        i32& gold=gpGame->player[player].resources[GOLD];
        if (gold<cost || read(OfferedBand,offer)!=unit+1 || !quote(offer,latest) ||
            latest.count!=e.count || latest.cost!=cost ||
            !sendBand(h,point,unit,e.count,one,target,words)) {
            say(TalkRefund,e);
            return;
        }
        gold-=cost;
        store(OfferedBand,offer,0);
        refreshMapResources();
        strncpy(e.name,one ? gpGame->heroPool[target].name : PlayerColors->GetText(target),sizeof(e.name)-1);
        say(one ? TalkHuntHero : TalkHuntPlayer,e,GOLD,-cost-100000,RES_MONSTER,picture);
        return;
    }
}

bool freelancers(hero* h, const type_point& point, bool human)
{
    const type_point p(point.x-1,point.y+1,point.z);
    if (!handles(onContracts) || !human || !h || !insideMap(p))
        return false;
    const MemoryActor actor=MemoryActor::forHero(h->id,h->playerOwner);
    HirerTalk e = {0};
    const int option=choose(TalkGuild,e);
    if (!actor.current())
        return true;
    if (option==0)
        return false;
    if (option==1) {
        if (passable(p) && wanderSlot(KnownWanderers)>=0 && canPlaceBand())
            hireCompany(h,point);
        else
            say(TalkBusy,e);
    }
    return true;
}

// A hero of the employer's team who attacks a company sends it away. That needs the hunted hero
// on the map or the hunted player in the game.
bool dismissBand(hero* h, NewmapCell* cell, const type_point& point, bool human)
{
    if (!handles(onContracts) || !h || cell->object_type_index<0)
        return false;
    int band;
    for (band=0; band<Wanderers; ++band)
        if (read(WanderingTroops,band)==cell->object_type_index+1)
            break;
    if (band==Wanderers || !field(band,Employer))
        return false;
    if (!targetAlive(band))
        return false;
    if (!gpGame->OnSameTeam(h->playerOwner,field(band,Employer)-1))
        return false;
    if (human) {
        HirerTalk e = {0};
        int unit = cell->objectIndex;
        e.unit = unit;
        e.count = cell->monster_info.qty;
        strncpy(e.one,creatureTable[unit].m_name,sizeof(e.one)-1);
        strncpy(e.many,creatureTable[unit].m_plural_name,sizeof(e.many)-1);
        say(TalkBetrayed,e);
    }
    releaseBand(band);
    gpAdvManager->EraseObj(cell,point,true);
    return true;
}

}
