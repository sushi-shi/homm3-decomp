#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "era.h"
#include "era_actor.h"
#include "era_creatures.h"
#include "era_sites.h"
#include "era_calendar.h"
#include "era_hooks.h"
#include "era_store.h"
#include "era_roamers.h"
#include "advmgr.h"
#include "bridge.h"
#include "state.h"
#include <stdlib.h>
#include <limits.h>
#include <vector>

namespace Era {

// What the engine keeps for a band that wanders. The names stand for saved
// numbers of its place, which are forgotten when the band is gone.
enum Hunt { Nearest, OneHero, OnePlayer, ToLand, ToEntrance, Standing };
enum Order { Wait, March, Strike };          // what it does today
static const char* const Quarry = "band.quarry";       // see Hunt
static const char* const QuarryId = "band.quarryId";   // the hero, player or destination
static const char* const Sight = "band.sight";         // how far it looks, 0 for as far as at first
static const char* const Plan = "band.plan";           // see Order
static const char* const Turn = "band.turn";           // the player in whose turn it does that
static const char* const Goal = "band.goal";           // the cell it does that to
enum { FirstSight = 20 };                              // h3era.exe 0x77AB8A

static int position(const type_point& at)
{
    return at.x | (at.y << 8) | (at.z << 16);
}

static type_point point(int value)
{
    return type_point(value & 255, (value >> 8) & 255, value >> 16);
}

// ScopeBand follows the square of a band. Its place among the roamers can
// be reused and may itself be the square number of some other band.
static int owner(int band)
{
    type_point at;
    return roamerAt(band, at) ? position(at) : -1;
}

static int field(int band, const char* what)
{
    return Store::get(what, Store::ScopeBand, owner(band));
}

static void setField(int band, const char* what, int value)
{
    Store::set(what, Store::ScopeBand, owner(band), value);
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
    return c.Passable && !c.IsBlocked && !c.is_trigger && Catalog::terrainLand(c.GroundSet) && c.type==NOTHING;
}

// A band whose target has left the map goes after whoever is nearest.
static bool targetAlive(int band)
{
    const int id = field(band, QuarryId);
    if (field(band, Quarry) == OnePlayer)
        return unsigned(id) < kNumPlayers && !gpGame->playerDead[id];
    if (field(band, Quarry) != OneHero || unsigned(id) >= kNumHeroes)
        return false;
    const hero& prey = gpGame->heroPool[id];
    return prey.playerOwner >= 0 && prey.is_on_map() && insideMap(prey.get_location());
}

// The distance of every cell from one place. A straight step costs 2 and a slanted one 3. The
// place itself has 1, 0 stands for a cell that cannot be reached and -1 for a blocked one.
class Distances {
public:
    enum { Blocked = -1, Unreached, Start };
    Distances(const type_point& from, const type_point& also);
    int at(int x, int y) const;
private:
    std::vector<short> m_cost;
};

int Distances::at(int x, int y) const
{
    return x<0 || x>=MAP_WIDTH || y<0 || y>=MAP_HEIGHT ? Blocked : m_cost[y*MAP_WIDTH+x];
}

Distances::Distances(const type_point& from, const type_point& also)
    : m_cost(MAP_WIDTH*MAP_HEIGHT,short(Blocked))
{
    int x, y;
    for (y=0; y<MAP_HEIGHT; ++y)
        for (x=0; x<MAP_WIDTH; ++x)
            if (passable(type_point(x,y,from.z)))
                m_cost[y*MAP_WIDTH+x] = Unreached;
    m_cost[also.y*MAP_WIDTH+also.x] = Unreached;
    m_cost[from.y*MAP_WIDTH+from.x] = Start;
    // Cells wait in the row of their distance. A step leads one to three rows on.
    std::vector<int> rows[4];
    int waiting = 1;
    rows[Start].push_back(from.y*MAP_WIDTH+from.x);
    for (int cost=Start; waiting; ++cost) {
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
    setField(band,Goal,position(next));
}

static bool hasDestination(int band)
{
    const int hunt = field(band, Quarry);
    return hunt == ToLand || hunt == ToEntrance;
}

static bool arrived(int band, const type_point& at, const type_point& destination)
{
    if (field(band, Quarry) == ToLand)
        return samePlace(at, destination);
    return destination.z == at.z && abs(at.x - destination.x) <= 1 && abs(at.y - destination.y) <= 1;
}

// Do not substitute the nearest hero or an unreachable route's fallback
// point for a fixed destination. An obstructed band tries again tomorrow.
static void planMarch(int band, const type_point& at)
{
    const type_point destination = point(field(band, QuarryId));
    if (!insideMap(destination) || destination.z != at.z)
        return;
    type_point next = at;
    if (!arrived(band, at, destination)) {
        const Route route = findRoute(at, destination, next);
        if (route != Far && route != Beside)
            return;
    }
    setField(band, Goal, position(next));
    setField(band, Plan, March);
}

// The original engine plans the steps of all wandering monsters when a day begins, with the
// heroes where they stand then, and carries them out in the turn of the player they go for.
static void planBand(int band, const type_point& at)
{
    int i;
    type_point next;
    int player = NO_PLAYER;
    setField(band,Plan,Wait);
    if (field(band, Quarry) == Standing)
        return;
    if (hasDestination(band)) {
        planMarch(band, at);
        return;
    }
    if (field(band,Quarry)!=Nearest && !targetAlive(band)) {
        setField(band,Quarry,Nearest);
        setField(band,QuarryId,0);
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
    const int sight = field(band,Sight) ? field(band,Sight) : FirstSight;
    int nearest = eHeroNone, distance = INT_MAX;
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
    const type_point next = point(field(band, Goal));
    const Order order = Order(field(band, Plan));
    const bool directed = hasDestination(band);
    setField(band, Plan, Wait);
    if (!insideMap(next) || (!directed && field(band, Quarry) != Nearest && !targetAlive(band)))
        return;
    int id = read(WanderingTroops,band)-1;
    if (order == March) {
        if (!samePlace(at, next)) {
            if (!passable(next))
                return;
            moveMonster(id, cell->extraInfo, next);
            updateGuarded(at);
            updateGuarded(next);
        }
        if (directed && bandCell(band, at)) {
            const type_point destination = point(field(band, QuarryId));
            if (arrived(band, at, destination)) {
                setField(band, Quarry, Standing);
                bandArrived(at, destination, player);
            }
        }
        return;
    }
    if (directed)
        return;
    NewmapCell* there = gpGame->get_cell(next);
    if (there->type!=HERO || unsigned(there->extraInfo)>=kNumHeroes ||
        (field(band,Quarry)==OneHero && there->extraInfo!=field(band,QuarryId)))
        return;
    hero* prey = gpGame->GetHero(THeroID(there->extraInfo));
    if (prey->playerOwner!=player)
        return;
    const MemoryActor actor = MemoryActor::forHero(prey->id,player);
    bandStrikes(at,*prey,gpGame->IsHuman(player)!=0);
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

int roamerOf(const NewmapCell& band)
{
    if (band.type == MONSTER && band.object_type_index >= 0)
        for (int i = 0; i < Wanderers; ++i)
            if (read(WanderingTroops, i) == band.object_type_index + 1)
                return i;
    return -1;
}

bool roamerAt(int place, type_point& at)
{
    return bandCell(place, at) != NULL;
}

bool sendRoamerTo(const NewmapCell& cell, const type_point& destination, int player)
{
    const int band = roamerOf(cell);
    type_point at;
    if (band < 0 || !bandCell(band, at) || !insideMap(destination) || at.z != destination.z)
        return false;
    const bool land = samePlace(at, destination) || passable(destination);
    if (!land && !gpGame->get_cell(destination)->is_trigger)
        return false;
    setField(band, Plan, Wait);
    setField(band, Quarry, land ? ToLand : ToEntrance);
    setField(band, QuarryId, position(destination));
    setField(band, Turn, player);
    return true;
}

bool sendRoamer(const NewmapCell& cell, int hero, int player, int sight)
{
    const int band = roamerOf(cell);
    if (band < 0)
        return false;
    if (hasDestination(band))
        setField(band, Plan, Wait);
    setField(band, Quarry, hero >= 0 ? OneHero : player >= 0 ? OnePlayer : Nearest);
    setField(band, QuarryId, max(0, hero >= 0 ? hero : player));
    setField(band, Sight, sight);
    return true;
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
    if (unsigned(player)>=kNumPlayers)
        return;
    for (int i=0; i<Wanderers; ++i)
        if (read(WanderingTroops,i))
            moveBand(i,player);
}

} // namespace Era
