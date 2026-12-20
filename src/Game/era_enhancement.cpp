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
#include "era_enhancement.h"
#include "era_classes.h"
#include "advmgr.h"
#include "era_creatures.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Offset by one so zero means that the launcher's defaults still apply.
int enhancements()
{
    return handles(onEnhancementMenu) ? read(EnhancementOptions,0)-1 : -1;
}

bool enhancementMenu()
{
    if (!handles(onEnhancementMenu) || !gpCurPlayer || !gpCurPlayer->IsLocalHuman())
        return false;
    EnhancementMenu e={enhancements(),0,-1};
    for (;;) {
        EnhancementMenuResult r={0};
        if (!emit(e,r))
            return false;
        if (r.apply) {
            store(EnhancementOptions,0,1+r.options);
            return true;
        }
        const char* labels[8];
        const char* details[8];
        for (int i=0;i<8;++i) {
            labels[i]=r.items[i];
            details[i]=r.details[i];
        }
        e.choice=chooseDetails(r.title,labels,8,details);
        if (e.choice<0)
            return true;
        e.page=r.page;
        e.options=r.options;
    }
}

void travelShroud(int owner)
{
    if (!handles(onTravelShroud) || unsigned(owner)>=kNumPlayers)
        return;
    bool changed=false;
    const playerData& p=gpGame->player[owner];
    for (int n=0;n<p.numHeroes;++n) {
        if (unsigned(p.heroes[n])>=kNumHeroes)
            continue;
        const hero* h=gpGame->GetHero(p.heroes[n]);
        if (!h || h->playerOwner!=owner || unsigned(h->mapX)>=MAP_WIDTH ||
            unsigned(h->mapY)>=MAP_HEIGHT || unsigned(h->mapZ)>=gpGame->GetNumMapLevels())
            continue;
        TravelShroud e={0};
        e.width=MAP_WIDTH;
        e.upgrade=unitAvailable(eCreatureDarknessDragon) ?
            gpGame->get_upgraded_creature_type(eCreatureDarknessDragon) : -1;
        for (int i=0;i<7;++i)
            e.units[i]=h->heroArmy.numTroops[i]>0 ? h->heroArmy.armies[i] : -1;
        TravelShroudResult r={-1};
        if (emit(e,r) && r.radius>=0) {
            gpGame->ResetVisibility(h->mapX,h->mapY,h->mapZ,owner,min(e.width,r.radius));
            changed=true;
        }
    }
    if (changed)
        gpGame->ResetAllPlayerVisibility();
}

static bool portal(int object)
{
    return object==LITH_ONEWAY_ENTRANCE || object==LITH_ONEWAY_EXIT || object==LITH_TWOWAY;
}

// The original draws the linked exits in sequence. Check visibility
// before asking the script about any destination, including other levels.
bool portalTour(const type_point& source)
{
    if (!gpAdvManager || !handles(onPortalLink) || unsigned(giCurPlayer)>=kNumPlayers ||
        !mapExtra || unsigned(source.x)>=MAP_WIDTH || unsigned(source.y)>=MAP_HEIGHT ||
        unsigned(source.z)>=gpGame->GetNumMapLevels())
        return false;
    const type_point p=source;
    const int seen=1<<giCurPlayer;
    if (!(*GetMapExtraPtr(p.x,p.y,p.z)&seen))
        return false;
    const NewmapCell* c=gpGame->get_cell(p);
    if (!portal(c->type))
        return false;
    const type_point origin=gpAdvManager->map_origin;
    bool visited=false;
    for (int z=0;z<gpGame->GetNumMapLevels();++z)
        for (int y=0;y<MAP_HEIGHT;++y)
            for (int x=0;x<MAP_WIDTH;++x) {
                if (!(*GetMapExtraPtr(x,y,z)&seen))
                    continue;
                const NewmapCell* d=gpGame->worldMap.cell(x,y,z);
                if (!portal(d->type))
                    continue;
                int dx=x-p.x,dy=y-p.y;
                PortalLink e={c->type,d->type,c->objectIndex==d->objectIndex,
                              z==p.z,dx*dx+dy*dy};
                PortalLinkResult r={0};
                if (emit(e,r) && r.duration) {
                    gpAdvManager->map_origin=type_point(x-advManager::HERO_VIEW_TILE_X,
                        y-advManager::HERO_VIEW_TILE_Y,z);
                    gpAdvManager->CompleteDraw(true);
                    gpAdvManager->UpdateScreen(0,1);
                    GameTime::DelayTil(GameTime::Get()+r.duration);
                    visited=true;
                }
            }
    if (visited) {
        gpAdvManager->map_origin=origin;
        gpAdvManager->CompleteDraw(true);
        gpAdvManager->UpdateScreen(0,1);
        gpAdvManager->ForceNewHover();
    }
    return visited;
}

// One order belongs to the side that issued it. A phase or round
// transition cancels Wait even if no human stack acted in between.
static int s_side=-1;
static int s_order;

void clearOrder()
{
    s_side=-1;
}

static bool command(combatManager& b,int side,int order,bool first)
{
    if (b.InPlacementPhase || b.giNextAction!=COMBAT_ACTION_NONE ||
        unsigned(b.currControl)>=2 || unsigned(b.currArmyGroup)>=2 ||
        unsigned(b.currArmyIndex)>=unsigned(b.numArmies[b.currArmyGroup]))
        return false;
    army* a=b.get_current_army();
    if (!a || a->numTroops<=0)
        return false;
    GroupOrder e={enhancements(),order,first,b.currControl!=side,b.IsLocalHuman[b.currControl]!=0,
                  b.IsLocalHuman[b.currControl] && !b.is_computer_action(a),
                  b.is_in_second_phase(),a->Is(creatureWaiting),
                  a->Is(creatureSiegeWeapon),a->armyType};
    GroupOrderResult r={0};
    if (!emit(e,r) || r.order!=2) {
        if (!first && r.order==0)
            clearOrder();
        return false;
    }
    b.giNextAction=order ? COMBAT_ACTION_ARMY_DEFENSE : COMBAT_ACTION_ARMY_WAIT;
    return true;
}

bool orderAll(combatManager& b,bool wait)
{
    int order=wait ? 0 : 1;
    if (!handles(onGroupOrder) || !command(b,b.currControl,order,true))
        return false;
    s_order=order;
    s_side=b.currControl;
    return true;
}

void nextOrder(combatManager& b)
{
    if (s_side>=0)
        command(b,s_side,s_order,false);
}

}
