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
#include "era_sites.h"
#include "era_calendar.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "advmgr.h"
#include "era_bank.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];

enum Schedule { Current, Subject, Next, Predicted, PlayerLastWeek };
static WeekEffectResult s_effect;
static int s_kind, s_subject;

bool weekBonus(int unit)
{
    return (s_kind!=0 && s_kind!=2 && s_subject==unit) || (s_kind==4 && unit==eCreatureFamiliar);
}

bool weekly()
{
    return handles(onForecast) && handles(onWeekEffect);
}

static bool grail()
{
    for (int i = 0; i < gpGame->townPool.size(); ++i) {
        town& city = gpGame->townPool[i];
        if (city.townType == eTownInferno && city.HasBuilding(HOLY_GRAIL_ID,false))
            return true;
    }
    return false;
}

// Choose uniformly within each level of the original selection: living
// player, qualifying hero, then distinct eligible units in that hero's army.
static int playerUnit(int ceiling)
{
    int result = -1, players = 0;
    for (int p = 0; p < kNumPlayers; ++p) {
        if (gpGame->playerDead[p])
            continue;
        int choice = -1, count = 0;
        for (int h = 0; h < kNumHeroes; ++h) {
            hero* who = gpGame->GetHero(THeroID(h));
            if (who->id != h || who->playerOwner != p)
                continue;
            const armyGroup& group = who->heroArmy;
            int units[7], n = 0;
            for (int i = 0; i < 7; ++i) {
                int unit = group.armies[i];
                if (!unitAvailable(unit) || group.numTroops[i] <= 0 ||
                    akCreatureTypeTraits[unit].baseFightValue > ceiling)
                    continue;
                int j = 0;
                while (j < n && units[j] != unit)
                    ++j;
                if (j == n)
                    units[n++] = unit;
            }
            if (n && Random(1,++count) == 1)
                choice = units[Random(0,n-1)];
        }
        if (count && Random(1,++players) == 1)
            result = choice;
    }
    return result;
}

// WoG 20 uses the Blood Dragon's fight value for both the random
// fallback and placement. Keep its ERA 2.306 threshold when running the
// scripts with only the original creature tables.
static int bloodDragonValue()
{
    return unitAvailable(eCreatureBloodDragon) ? akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue : 12000;
}

static void forecast()
{
    int ceiling = akCreatureTypeTraits[eCreatureAzureDragon].baseFightValue;
    int limit = bloodDragonValue();
    Forecast e = {s_kind,s_subject,grail(),roll16(),-1};
    if (s_kind == 2 && !e.grail)
        e.playerUnit = playerUnit(ceiling);
    for (int i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
        const TCreatureTypeTraits& t = akCreatureTypeTraits[i];
        if (!unitAvailable(i) || t.level < 0 || t.level > 6 || (i >= 174 && i <= 191))
            continue;
        e.eligible[i] = t.baseFightValue <= ceiling;
        e.fallback[i] = t.baseFightValue < limit;
    }
    ForecastResult r = {0,-1};
    if (emit(e,r)) {
        store(WeekSchedule,Next,r.kind);
        store(WeekSchedule,Predicted,r.subtype);
    }
}

static void bonus(int id, int sign)
{
    if (!unitAvailable(id))
        return;
    TCreatureTypeTraits& t = creatureTable[id];
    t.attackSkill += sign*s_effect.extra[0];
    t.defenseSkill += sign*s_effect.extra[1];
    t.damageLowBound += sign*s_effect.extra[2];
    t.damageHighBound += sign*s_effect.extra[3];
    t.hitPoints += sign*s_effect.extra[4];
    t.speed += sign*s_effect.extra[5];
    t.growthRate += sign*s_effect.extra[6];
}

void clearWeek()
{
    if (s_kind && s_kind != 2)
        bonus(s_subject,-1);
    if (s_kind == 4)
        bonus(eCreatureFamiliar,-1);
    memset(&s_effect,0,sizeof(s_effect));
    s_kind = 0;
    s_subject = -1;
}

static bool describe(int kind, int subject, int week, WeekEffectResult& result)
{
    if (kind < 1 || kind > 4 || (kind == 2 ? unsigned(subject) >= NUM_RESOURCES : !unitAvailable(subject)))
        return false;
    WeekEffect e = {kind,subject,MAP_WIDTH,week};
    if (kind != 2) {
        const TCreatureTypeTraits& t = akCreatureTypeTraits[subject];
        e.stats[0] = t.attackSkill;
        e.stats[1] = t.defenseSkill;
        e.stats[2] = t.damageLowBound;
        e.stats[3] = t.damageHighBound;
        e.stats[4] = t.hitPoints;
        e.stats[5] = t.speed;
        e.stats[6] = t.growthRate;
        e.danger = t.baseFightValue >= bloodDragonValue();
        const TArtifactTraits& banner = akArtifactTraits[eArtifactWarlordsBanner];
        e.banner = banner.m_name && !banner.m_disabled;
    }
    return emit(e,result);
}

static void applyWeek(int week)
{
    int kind = read(WeekSchedule,Current), subject = read(WeekSchedule,Subject);
    if (!describe(kind,subject,week,s_effect))
        return;
    s_kind = kind;
    s_subject = subject;
    if (s_kind != 2)
        bonus(subject,1);
    if (s_kind == 4)
        bonus(eCreatureFamiliar,1);
}

void startCalendar()
{
    clearWeek();
    if (weekly())
        forecast();
}

void loadWeek()
{
    clearWeek();
    if (weekly()) {
        applyWeek((gpGame->get_current_turn()-1)/7+1);
        if (!read(WeekSchedule,Next))
            forecast();
    }
}

int advanceWeek()
{
    if (!weekly())
        return -1;
    if (!read(WeekSchedule,Next) || grail() != (read(WeekSchedule,Next) == 4))
        forecast();
    clearWeek();
    store(WeekSchedule,Current,read(WeekSchedule,Next));
    store(WeekSchedule,Subject,read(WeekSchedule,Predicted));
    // PerWeek resets the day before it increments the week.
    applyWeek((gpGame->get_current_turn()-1)/7+2);
    forecast();
    return s_kind && s_kind != 2 ? s_subject : -1;
}

int refugee(int fallback)
{
    return weekly() && s_effect.refugees && unitAvailable(s_subject) ? s_subject : fallback;
}

int production(int resource, int amount)
{
    return weekly() && s_effect.mines && resource == s_subject ? amount*2 : amount;
}

bool weekMessage(char* text)
{
    if (!weekly() || !s_effect.report[0])
        return false;
    strcpy(text,s_effect.report);
    return true;
}

// Advanced Classes rolls once on the human's Monday. The global new
// day still has the last computer's view and the previous date on screen.
// Keep the turn alongside the effect because zero is also a valid week.
void appendMagicWeek(int player, char* text, unsigned capacity)
{
    if (!handles(onMagicWeek) || !gpGame->IsLocalHuman(player) || gpGame->day != 1)
        return;
    int turn = gpGame->get_current_turn();
    if (turn <= 1 || read(CurrentMagicWeek, 1) == turn)
        return;
    MagicWeek e = {SRandom(0, 46), SRandom(0, 1), read(CurrentMagicWeek, 0)};
    MagicWeekResult r = {0};
    if (!emit(e, r))
        return;
    store(CurrentMagicWeek, 0, r.week);
    store(CurrentMagicWeek, 1, turn);
    if (!r.text[0])
        return;
    unsigned length = strlen(text);
    if (length + 3 + strlen(r.text) <= capacity)
        sprintf(text + length, "\n\n%s", r.text);
    else if (gpWindowManager)
        NormalDialog(r.text, NORMAL_DIALOG_DEFAULT);
}

static bool openGround(const NewmapCell& c)
{
    return c.GroundSet < eTerrainWater && c.Passable && !c.IsBlocked && !c.is_trigger && c.type == NOTHING;
}

// Wandering groups retain their original adventure object and rewards.
// Track at most 48 object IDs, the limit of the original option.
static int wanderSlot()
{
    for (int i = 0; i < 48; ++i)
        if (!read(WanderingTroops,i))
            return i;
    return -1;
}

// Only cells immediately adjacent to the old and new anchor can
// change their monster interception mask.
//    ...   ...       ...   ...
//    .M. > ...   ->  ...   .M.
//    ...   ...       ...   ...
static void updateGuarded(const type_point& point)
{
    if (!gpAdvManager)
        return;
    type_point excluded(255,255,255), monster;
    for (int dy=-1; dy<=1; ++dy)
        for (int dx=-1; dx<=1; ++dx) {
            type_point p(point.x+dx,point.y+dy,point.z);
            if (p.x<0 || p.x>=MAP_WIDTH || p.y<0 || p.y>=MAP_HEIGHT)
                continue;
            unsigned short& bits = *GetMapExtraPtr(p.x,p.y,p.z);
            if (gpAdvManager->FindAdjacentMonster(p,monster,excluded))
                bits |= MAP_EXTRA_MONSTER;
            else
                bits &= ~MAP_EXTRA_MONSTER;
        }
}

static void releaseBand(int i)
{
    store(WanderingTroops,i,0);
    for (int j=0; j<5; ++j)
        store(HiredBand,i*5+j,0);
}

static bool roster()
{
    int week = (gpGame->get_current_turn()-1)/7+1;
    if (read(ContractsWeek,0)==week)
        return true;
    Contracts e = {{0}};
    for (int u=0; u<kNumCreatureAndSiegeWeaponTypes; ++u)
        e.units[u] = unitAvailable(u) && hasTemplate(MONSTER,u);
    ContractsResult r;
    int i;
    for (i=0; i<6; ++i) {
        e.roll[i] = roll16();
        r.offers[i] = -1;
    }
    if (!emit(e,r))
        return false;
    store(ContractsWeek,0,week);
    for (i=0; i<6; ++i)
        store(OfferedBand,i,r.offers[i]+1);
    return true;
}

static int quote(int index, FreelancersResult& result)
{
    int u = read(OfferedBand,index)-1;
    if (!unitAvailable(u) || !hasTemplate(MONSTER,u))
        return -1;
    Freelancers e = {u,creatureTable[u].level,gpGame->get_current_turn(),creatureTable[u].cost[GOLD]};
    memset(&result,0,sizeof(result));
    return emit(e,result) && result.count>0 ? u : -1;
}

// Hired companies assemble southwest of the guild entrance G.
//   . G .
//   H . .
bool hireBand(hero* h, const type_point& point, int offer, int owner, int target)
{
    int slot = wanderSlot();
    if (!h || slot<0 || unsigned(h->playerOwner)>=8 || unsigned(owner)>=8 ||
        gpGame->playerDead[owner] || gpGame->OnSameTeam(owner,h->playerOwner) ||
        (target!=-1 && (unsigned(target)>=kNumHeroes || gpGame->GetHero(THeroID(target))->playerOwner!=owner)) ||
        unsigned(offer)>=6 || point.x<1 || point.y+1>=MAP_HEIGHT)
        return false;
    type_point p(point.x-1,point.y+1,point.z);
    NewmapCell* c = gpGame->get_cell(p);
    if (!openGround(*c) || read(NightEvents,tile(p)*8))
        return false;
    long& gold = gpGame->player[h->playerOwner].resources[GOLD];
    FreelancersResult r;
    int u = quote(offer,r);
    if (u<0 || r.cost>gold)
        return false;
    ExtraInfoUnion data;
    data.extraInfo = 0;
    data.monster_info.qty = r.count;
    data.monster_info.never_flee = 1;
    data.monster_info.dont_grow = 1;
    data.monster_info.disposition = 10;
    gpGame->InsertObject(p.x,p.y,p.z,MONSTER,u,data.extraInfo);
    if (c->type!=MONSTER || c->object_type_index<0)
        return false;
    store(WanderingTroops,slot,c->object_type_index+1);
    store(HiredBand,slot*5,h->playerOwner+1);
    store(HiredBand,slot*5+1,owner+1);
    store(HiredBand,slot*5+2,target+1);
    store(HiredBand,slot*5+3,gpGame->get_current_turn()+r.delay);
    store(HiredBand,slot*5+4,0);
    store(OfferedBand,offer,0);
    gold -= r.cost;
    updateGuarded(p);
    return true;
}

static void guildNotice(const char* body)
{
    NormalDialog(body,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

static bool opponent(hero* h, int owner)
{
    return unsigned(owner)<8 && !gpGame->playerDead[owner] && !gpGame->OnSameTeam(h->playerOwner,owner);
}

bool freelancers(hero* h, const type_point& point)
{
    if (!handles(onContracts) || !h)
        return false;
    const char* choices[8] = {"Sell creatures","Hire a company"};
    int answer = choose("Freelancers' Guild",choices,2);
    if (answer!=1)
        return answer!=0;
    char labels[6][128];
    int ids[8], n=0;
    if (roster())
        for (int i=0; i<6; ++i) {
            FreelancersResult r;
            int u = quote(i,r);
            if (u<0)
                continue;
            sprintf(labels[n],"%d %.60s  (%d gold)",r.count,
                    r.count==1 ? creatureTable[u].m_name : creatureTable[u].m_plural_name,r.cost);
            ids[n] = i;
            choices[n] = labels[n];
            ++n;
        }
    if (!n || wanderSlot()<0) {
        guildNotice("No companies are available this week.");
        return true;
    }
    int selected = choose("Which company will you hire?",choices,n);
    if (selected<0)
        return true;
    int offer = ids[selected];
    const char* modes[] = {"Specific hero","Enemy faction"};
    int kind = choose("Who should they hunt?",modes,2);
    int target=-1, owner=-1;
    if (kind==0) {
        char name[64];
        if (!textInput("Freelancers","Enemy hero name or number",name,sizeof(name)) || !*name)
            return true;
        char* end;
        long number = strtol(name,&end,10);
        for (int i=0; i<kNumHeroes; ++i) {
            hero* enemy = gpGame->GetHero(THeroID(i));
            if (enemy->id==i && opponent(h,enemy->playerOwner) &&
                ((!*end && number==i) || !_stricmp(name,enemy->name))) {
                target = i;
                owner = enemy->playerOwner;
                break;
            }
        }
        if (target<0) {
            guildNotice("That hero is not an active opponent.");
            return true;
        }
    } else if (kind==1) {
        static const char* colors[] = {"Red","Blue","Tan","Green","Orange","Purple","Teal","Pink"};
        n = 0;
        for (int i=0; i<8; ++i)
            if (opponent(h,i)) {
                ids[n] = i;
                choices[n++] = colors[i];
            }
        if (!n)
            return true;
        int choice = choose("Select the opposing player.",choices,n);
        if (choice<0)
            return true;
        owner = ids[choice];
    } else
        return true;
    if (!hireBand(h,point,offer,owner,target))
        guildNotice("Check your gold and leave the tile southwest of the guild open.");
    return true;
}

bool dismissBand(hero* h, NewmapCell* cell, const type_point& point, bool human)
{
    if (!handles(onPursuit) || !h)
        return false;
    for (int slot=0; slot<48; ++slot) {
        if (read(WanderingTroops,slot)!=cell->object_type_index+1)
            continue;
        int employer = read(HiredBand,slot*5)-1;
        int owner = read(HiredBand,slot*5+1)-1;
        if (unsigned(employer)>=8 || unsigned(owner)>=8)
            continue;
        Pursuit e = {0,gpGame->OnSameTeam(h->playerOwner,employer),!gpGame->playerDead[owner],false};
        PursuitResult r = {0};
        if (!emit(e,r) || r.action!=4)
            return false;
        if (human)
            guildNotice("The company recognizes its employers and disbands.");
        releaseBand(slot);
        gpAdvManager->EraseObj(cell,point,true);
        return true;
    }
    return false;
}

static int distanceTo(const type_point& p, const type_point& q)
{
    int dx = abs(p.x-q.x), dy = abs(p.y-q.y);
    return p.z!=q.z ? INT_MAX : dx>dy ? dx : dy;
}

// Breadth first search over the land component. The eight neighbors of
// the target are acceptable destinations. If water cuts it off, approach
// the nearest reachable point without taking a gate or portal.
static type_point nextStep(const type_point& from, const type_point& to)
{
    int start = from.y*MAP_WIDTH+from.x;
    std::vector<int> queue;
    std::vector<int> first(MAP_WIDTH*MAP_HEIGHT,-1);
    queue.push_back(start);
    first[start] = start;
    int best=start, distance=distanceTo(from,to);
    for (int i=0; i<queue.size() && distance>1; ++i) {
        int at = queue[i];
        for (int dy=-1; dy<=1; ++dy)
            for (int dx=-1; dx<=1; ++dx) {
                int x = at%MAP_WIDTH+dx, y = at/MAP_WIDTH+dy;
                if (x<0 || x>=MAP_WIDTH || y<0 || y>=MAP_HEIGHT)
                    continue;
                int next = y*MAP_WIDTH+x;
                type_point p(x,y,from.z);
                if (first[next]>=0 || !openGround(*gpGame->get_cell(p)) || read(NightEvents,tile(p)*8))
                    continue;
                first[next] = at==start ? next : first[at];
                queue.push_back(next);
                int d = distanceTo(p,to);
                if (d<distance) {
                    best = next;
                    distance = d;
                }
            }
    }
    return type_point(first[best]%MAP_WIDTH,first[best]/MAP_WIDTH,from.z);
}

void pursueBands(int player)
{
    if (!handles(onPursuit) || unsigned(player)>=8)
        return;
    int day = gpGame->get_current_turn();
    NewfullMap& map = gpGame->worldMap;
    for (int slot=0; slot<48; ++slot) {
        int key = slot*5;
        int owner = read(HiredBand,key+1)-1;
        int id = read(WanderingTroops,slot)-1;
        if (!read(HiredBand,key) || id<0)
            continue;
        if (unsigned(owner)>=8 || gpGame->playerDead[owner] || id>=map.Objects.size()) {
            releaseBand(slot);
            continue;
        }
        if (owner!=player || read(HiredBand,key+4)==day)
            continue;
        const CObject& object = map.Objects[id];
        type_point p(object.x,object.y,object.z);
        NewmapCell* c = gpGame->get_cell(p);
        if (c->type!=MONSTER || c->object_type_index!=id || !c->monster_info.qty) {
            releaseBand(slot);
            continue;
        }
        int marked = read(HiredBand,key+2)-1;
        if (unsigned(marked)<kNumHeroes && gpGame->GetHero(THeroID(marked))->playerOwner!=owner) {
            marked = -1;
            store(HiredBand,key+2,0);
        }
        hero* target = NULL;
        type_point to = p;
        int distance = INT_MAX;
        int i;
        for (i=0; i<kNumHeroes; ++i) {
            hero* h = gpGame->GetHero(THeroID(i));
            if (h->playerOwner!=player || h->id!=i || (marked>=0 && marked!=i) || !h->get_location().is_valid())
                continue;
            int d = distanceTo(p,h->get_location());
            if (d<distance) {
                target = h;
                to = h->get_location();
                distance = d;
            }
        }
        if (!target && marked<0)
            for (i=0; i<gpGame->townPool.size(); ++i) {
                town& t = gpGame->townPool[i];
                int d = distanceTo(p,t.get_location());
                if (t.playerOwner==player && d<distance) {
                    to = t.get_location();
                    distance = d;
                }
            }
        if (distance==INT_MAX)
            continue;
        Pursuit e = {read(HiredBand,key+3)-day,false,true,target && distance<=1};
        PursuitResult r = {0};
        if (!emit(e,r))
            continue;
        store(HiredBand,key+4,day);
        if (r.action==1 && distance>1) {
            type_point next = nextStep(p,to);
            if (!(p==next)) {
                moveMonster(id,c->extraInfo,next);
                updateGuarded(p);
                updateGuarded(next);
            }
        } else if (r.action==2 && target && gpAdvManager) {
            armyGroup band;
            band.Initialize();
            band.Add(TCreatureType(c->objectIndex),c->monster_info.qty,0);
            store(HiredBand,key+2,0);
            int winner = gpAdvManager->DoCombat(p,target,&target->heroArmy,-1,NULL,NULL,&band,-1,true,false);
            int left = 0;
            for (i=0; i<7; ++i)
                if (band.armies[i]==c->objectIndex)
                    left += band.numTroops[i];
            if (winner!=COMBAT_WINNER_RIGHT || left<1) {
                releaseBand(slot);
                gpAdvManager->EraseObj(c,p,true);
            } else {
                c->monster_info.qty = left>4095 ? 4095 : left;
                map.Objects[id].extraInfo=c->extraInfo;
            }
        }
    }
}

void populateWeek()
{
    if (!weekly() || !s_effect.placements || s_effect.minimum > s_effect.maximum || !s_effect.minimum)
        return;
    TAdventureObjectType kind = s_kind == 2 ? RESOURCE : MONSTER;
    if (!hasTemplate(kind,s_subject))
        return;
    int levels = gpGame->GetNumMapLevels();
    int chance = MAP_WIDTH*MAP_HEIGHT*levels/2/s_effect.placements;
    for (int z = 0; z < levels; ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                type_point p(x,y,z);
                NewmapCell* cell = gpGame->get_cell(p);
                if (!openGround(*cell) || read(NightEvents,tile(p)*8) || (chance > 1 && Random(1,chance) != chance))
                    continue;
                int slot = s_effect.wandering ? wanderSlot() : -1;
                if (s_effect.wandering && slot < 0)
                    return;
                int qty = Random(s_effect.minimum,s_effect.maximum);
                ExtraInfoUnion info;
                info.extraInfo = qty;
                if (kind == MONSTER)
                    info.monster_info.disposition = Random(4,10);
                gpGame->InsertObject(x,y,z,kind,s_subject,info.extraInfo);
                if (cell->type != kind || cell->object_type_index < 0)
                    continue;
                int id = cell->object_type_index;
                if (slot >= 0) {
                    releaseBand(slot);
                    store(WanderingTroops,slot,id+1);
                }
                if (s_effect.banner && kind == MONSTER && !Random(0,9))
                    store(WanderingTroops,id+48,1);
            }
}

void moveWanderers()
{
    if (!weekly() && !handles(onPursuit))
        return;
    NewfullMap& map = gpGame->worldMap;
    for (int i = 0; i < 48; ++i) {
        int id = read(WanderingTroops,i)-1;
        if (id < 0)
            continue;
        if (id >= map.Objects.size()) {
            releaseBand(i);
            continue;
        }
        CObject& object = map.Objects[id];
        type_point p(object.x,object.y,object.z);
        NewmapCell* cell = gpGame->get_cell(p);
        if (cell->object_type_index != id || cell->type != MONSTER || !cell->monster_info.qty) {
            releaseBand(i);
            continue;
        }
        if (!weekly() || read(HiredBand,i*5))
            continue;
        type_point valid[8];
        int n = 0;
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                type_point pos(p.x+dx,p.y+dy,p.z);
                if (pos.x < 0 || pos.x >= MAP_WIDTH || pos.y < 0 || pos.y >= MAP_HEIGHT)
                    continue;
                if (openGround(*gpGame->get_cell(pos)) && !read(NightEvents,tile(pos)*8))
                    valid[n++] = pos;
            }
        if (n) {
            type_point next = valid[Random(0,n-1)];
            moveMonster(id,cell->extraInfo,next);
            updateGuarded(p);
            updateGuarded(next);
        }
    }
}

void claimBanner(hero* who, NewmapCell* cell, bool victory)
{
    int id = cell->object_type_index;
    if (!weekly() || id < 0 || !read(WanderingTroops,id+48))
        return;
    store(WanderingTroops,id+48,0);
    if (victory)
        who->GiveArtifact(eArtifactWarlordsBanner,false,true);
}

bool prediction(hero* who, int kind, const char* name, int guild, int faction,
                int distance, DivinationResult& result)
{
    if (!who || !who->SSLevel[eSecSkillMysticism] || !handles(onDivination))
        return false;
    Divination e = {kind,who->SSLevel[eSecSkillMysticism],guild,faction,who->mana};
    strncpy(e.name,name,sizeof(e.name)-1);
    e.dist2 = distance;
    e.radius = who->GetVisibility();
    e.level = who->Level;
    return emit(e,result) && result.allow && result.mana <= who->mana;
}

static bool predict(hero* who, int kind, const char* name, int guild = 0, int faction = -1, int distance = 0)
{
    DivinationResult r = {0};
    if (!prediction(who,kind,name,guild,faction,distance,r))
        return false;
    if (r.prompt[0]) {
        NormalDialog(r.prompt,NORMAL_DIALOG_YESNO,-1,-1,-1,0,-1,0,-1,0,-1,0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return false;
    }
    who->mana -= r.mana;
    if (r.movement)
        who->currMobility = 0;
    return true;
}

static void page(std::string& list)
{
    if (list.size())
        NormalDialog(list.c_str(),NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
    list = "";
}

static void line(std::string& list, const char* name)
{
    if (!name || !name[0])
        return;
    if (list.size()+strlen(name)+1 > 480)
        page(list);
    list += name;
    list += "\n";
}

bool divineGuild(town& city)
{
    if (!handles(onDivination) || city.playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    hero* who = gpGame->GetHero(city.occupyingHero >= 0 ? city.occupyingHero : city.garrisonHero);
    if (!predict(who,0,city.cName.c_str(),city.mageLevel,city.townType))
        return false;
    std::string list;
    for (int level = 0; level < 5; ++level) {
        char label[32];
        sprintf(label,"{Level %d}",level+1);
        bool heading = true;
        for (int j = 0; j < 5-level+(city.townType == eTownTower); ++j) {
            if (pendingResearch(city,level,j))
                continue;
            int spell = city.townSpells[level][j];
            if (unsigned(spell) >= kNumSpells || !akSpellTraits[spell].m_name)
                continue;
            if (heading) {
                line(list,label);
                heading = false;
            }
            line(list,akSpellTraits[spell].m_name);
        }
    }
    page(list);
    return true;
}

bool divineHero(hero* who, int target)
{
    if (!handles(onDivination) || !who || unsigned(target) >= kNumHeroes ||
        who->playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    hero* enemy = gpGame->GetHero(THeroID(target));
    if (!enemy || unsigned(enemy->playerOwner) >= kNumPlayers || enemy->mapZ != who->mapZ ||
            gpGame->OnSameTeam(enemy->playerOwner,who->playerOwner))
        return false;
    int x = who->mapX-enemy->mapX, y = who->mapY-enemy->mapY;
    if (!predict(who,1,enemy->name,0,-1,x*x+y*y))
        return false;
    inspectHero(enemy);
    return true;
}

void inspectHero(hero* enemy)
{
    // Inspect from the current hero's perspective. No equipment or
    // troop controls are exposed for another player's hero.
    char row[320];
    sprintf(row,"{%s}\nLevel %d   Experience %d\nAttack %d   Defense %d   Power %d   Knowledge %d\nMana %d/%d   Luck %d   Morale %d",
        enemy->name,enemy->Level,enemy->experience,enemy->GetPrimarySkill(0),enemy->GetPrimarySkill(1),
        enemy->GetPrimarySkill(2),enemy->GetPrimarySkill(3),enemy->mana,enemy->GetMaxMana(),
        enemy->GetLuck(NULL,false,true),enemy->GetMorale(NULL,false,true));
    std::string list;
    line(list,row);
    line(list,"{Army}");
    int i;
    for (i = 0; i < 7; ++i) {
        int unit = enemy->heroArmy.armies[i], count = enemy->heroArmy.numTroops[i];
        if (unitAvailable(unit) && count > 0) {
            sprintf(row,"%d %.240s",count,GetArmyName(TCreatureType(unit),count));
            line(list,row);
        }
    }
    line(list,"{Skills}");
    for (i = 0; i < kNumSecSkills; ++i)
        if (enemy->SSLevel[i]) {
            sprintf(row,"%.240s %d",akSSkillTraits[i].m_name,enemy->SSLevel[i]);
            line(list,row);
        }
    line(list,"{Equipment}");
    for (i = 0; i < kNumArtifactSlots; ++i) {
        int id = enemy->get_artifact(TArtifactSlot(i)).type;
        if (unsigned(id) < kNumArtifactTypes)
            line(list,akArtifactTraits[id].m_name);
    }
    line(list,"{Spells}");
    for (i = 0; i < kNumSpells; ++i)
        if (enemy->SpellIsAvailable(i))
            line(list,akSpellTraits[i].m_name);
    page(list);
}

void revealWeek(int player)
{
    if (!weekly() || !handles(onDivination) || !gpGame->IsLocalHuman(player))
        return;
    int week = (gpGame->get_current_turn()-1)/7+1;
    if (read(WeekSchedule,PlayerLastWeek+player) == week)
        return;
    store(WeekSchedule,PlayerLastWeek+player,week);
    WeekEffectResult r = {{0}};
    if (!describe(read(WeekSchedule,Next),read(WeekSchedule,Predicted),week+1,r))
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->id == i && who->playerOwner == player && predict(who,2,"")) {
            char text[256];
            sprintf(text,"%s predicts the next week.\n%s",who->name,r.forecast);
            NormalDialog(text,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
            return;
        }
    }
}

void recoverMystics()
{
    if (!handles(onMysticism))
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (unsigned(who->playerOwner) >= kNumPlayers || who->id != i || !who->SSLevel[eSecSkillMysticism])
            continue;
        const THeroSpecificAbility& ability = akHeroSpecificAbilities[i];
        Mysticism e = {who->SSLevel[eSecSkillMysticism],who->Level,who->mana,who->GetMaxMana(),
            ability.m_type == eHeroAbilitySecondarySkill && ability.m_subject == eSecSkillMysticism,
            gpGame->IsHuman(who->playerOwner)};
        MysticismResult r = {who->mana};
        if (emit(e,r) && r.mana >= 0 && r.mana <= SHRT_MAX)
            who->mana = short(r.mana);
    }
}
} // namespace Era
