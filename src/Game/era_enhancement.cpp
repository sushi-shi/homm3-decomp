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
#include "expansion.h"
#include "creature_bank.h"
#include "sskilltraits.h"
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

std::string getArmyHelpText(const armyGroup* source,bool showFullList);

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
        EnhancementMenuResult r={{0}};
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
        TravelShroud e={{0}};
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

CSprite* combatPortrait(const hero& h)
{
    if (!handles(onCombatPortrait))
        return NULL;
    CombatPortrait e={h.hero_class,h.get_sex()==eSexFemale};
    CombatPortraitResult r={0};
    return emit(e,r) && r.sprite[0] ? ResourceManager::EnhancementHero(r.sprite) : NULL;
}

bool automaticVortex(const town& city,const hero& h)
{
    if (!handles(onManaVortex))
        return true;
    ManaVortex e={false,true,gpGame->IsHuman(h.playerOwner),h.playerOwner==city.playerOwner,city.ManaVortexFull};
    ManaVortexResult r={0};
    return !emit(e,r) || r.action==0;
}

bool manaVortex(town& city,bool right)
{
    if (city.townType!=eTownDungeon || !handles(onManaVortex) ||
        !city.HasBuilding(const_mana_vortex,false))
        return false;
    if (right) {
        NormalDialog("{Mana Vortex}\n\nDouble one hero's normal spell points once a week. "
                     "Click the building with a hero in town to use it.",NORMAL_DIALOG_POPUP);
        return true;
    }
    int id=city.occupyingHero>=0 ? city.occupyingHero : city.garrisonHero;
    hero* h=id>=0 ? gpGame->GetHero(THeroID(id)) : NULL;
    if ((h ? h->playerOwner : city.playerOwner)!=giCurPlayer)
        return false;
    ManaVortex e={true,h!=NULL,true,city.playerOwner==giCurPlayer,city.ManaVortexFull};
    ManaVortexResult r={0};
    if (h) {
        strncpy(e.name,h->name,sizeof(e.name)-1);
        e.mana=h->mana;
        e.maximum=h->GetMaxMana();
    }
    if (!emit(e,r) || !r.action)
        return false;
    bool use=r.action==2 && h && city.ManaVortexFull && r.mana>h->mana;
    NormalDialog(r.text,use ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT);
    if (use && gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT) {
        h->mana=short(r.mana);
        city.ManaVortexFull=false;
    }
    return true;
}

static int team(int player)
{
    int id=gpGame->GetTeam(player);
    return unsigned(id)<kNumPlayers ? id : player;
}

// Associate camp sightings with the team's week. Another player may
// recruit the creatures, but that cannot reveal the new stock to a rival.
static int campKey(const type_point& p,int side)
{
    return (((side*2+p.z)*256+p.y)*256+p.x);
}

static int week()
{
    return (gpGame->get_current_turn()+6)/7;
}

void rememberSite(const hero& h,NewmapCell* cell,const type_point& point)
{
    if (!handles(onObjectPreview) || unsigned(h.playerOwner)>=kNumPlayers)
        return;
    int side=team(h.playerOwner);
    switch (cell->type) {
    case BLACK_MARKET:
        if (unsigned(cell->extraInfo)<gpGame->BlackMarkets.size())
            store(MarketTeam,cell->extraInfo,side+1);
        break;
    case REFUGEE_CAMP: {
        int key=campKey(point,side);
        store(CampTeam,tile(point),side+1);
        store(CampWeek,key,week());
        store(CampQuantity,key,max(0,int(cell->extraInfo)));
        break;
    }
    case DERELICT_SHIP:
    case SEPULCHER:
    case SHIPWRECK:
        cell->creature_bank_info.visited_bits|=1<<h.playerOwner;
        break;
    default: break;
    }
}

static int bankId(const NewmapCell& c)
{
    switch (c.type) {
    case CREATURE_BANK: return c.objectIndex;
    case DERELICT_SHIP: return const_derelict_bank;
    case SHIPWRECK: return const_shipwreck_bank;
    case DRAGON_CITY: return const_dragon_bank;
    case SEPULCHER: return const_sepulcher_bank;
    default: return -1;
    }
}

bool preview(NewmapCell* c,const type_point& point,int player,bool popup)
{
    if (!c || !handles(onObjectPreview) || unsigned(player)>=kNumPlayers)
        return false;
    ObjectPreview e={enhancements(),c->type,c->objectIndex,false,popup};
    int side=team(player);
    int bank=-1;
    switch (c->type) {
    case BLACK_MARKET: {
        if (unsigned(c->extraInfo)>=gpGame->BlackMarkets.size() || read(MarketTeam,c->extraInfo)!=side+1)
            return false;
        const TArtifact* stock=gpGame->BlackMarkets[c->extraInfo].artifacts;
        for (int i=0;i<7;++i) {
            if (unsigned(stock[i])>=kNumArtifactTypes)
                continue;
            const char* name=akArtifactTraits[stock[i]].m_name;
            if (name)
                strncpy(e.items[i].label,name,sizeof(e.items[i].label)-1);
            e.items[i].cost=max(0,akArtifactTraits[stock[i]].m_cost);
        }
        break;
    }
    case REFUGEE_CAMP: {
        type_point p=point;
        if (c->object_type_index>=0 && c->object_type_index<gpGame->worldMap.Objects.size())
            p=gpGame->worldMap.Objects[c->object_type_index].get_trigger();
        if (!p.is_valid() || !unitAvailable(c->objectIndex))
            return false;
        int key=campKey(p,side);
        if (!week() || read(CampWeek,key)!=week())
            return false;
        e.quantity=read(CampTeam,tile(p))==side+1 ? int(c->extraInfo) : read(CampQuantity,key);
        strncpy(e.title,GetArmyName(TCreatureType(c->objectIndex),e.quantity),sizeof(e.title)-1);
        break;
    }
    case UNIVERSITY: {
        if (!(c->university_info.visited_bits&(1<<player)) ||
            c->university_info.index>=gpGame->university_pool.size())
            return false;
        e.hero=gpGame->player[player].currHero!=eHeroNone;
        const type_university* school=c->get_university();
        for (int k=0;k<4;++k) {
            int skill=school->skills[k];
            if (unsigned(skill)<kNumSecSkills && akSSkillTraits[skill].m_name)
                strncpy(e.items[k].label,akSSkillTraits[skill].m_name,sizeof(e.items[k].label)-1);
        }
        break;
    }
    default:
        bank=bankId(*c);
        if (unsigned(bank)>=const_expanded_creature_bank_types || c->creature_bank_info.empty ||
            !(c->creature_bank_info.visited_bits&(1<<player)) ||
            c->creature_bank_info.index>=gpGame->creature_banks.size())
            return false;
        e.available=c->get_creature_bank().guards.HasCreatures();
        break;
    }
    e.seen=true;
    ObjectPreviewResult r={{0}};
    r.creature=-1;
    if (!emit(e,r))
        return false;
    if (!popup) {
        if (r.text[0] && strlen(gText)+strlen(r.text)<sizeof(gText))
            strcat(gText,r.text);
        return r.text[0]!=0;
    }
    if (r.guards && bank>=0) {
        std::string text="{"+const_creature_bank_traits[bank].m_name+"}\n\n";
        text+=getArmyHelpText(&c->get_creature_bank().guards,true);
        NormalDialog(text.c_str(),NORMAL_DIALOG_POPUP);
    } else if (r.text[0] && r.creature>=0 && unitAvailable(r.creature))
        NormalDialog(r.text,NORMAL_DIALOG_POPUP,-1,-1,RES_MONSTER,r.creature);
    else if (r.text[0])
        NormalDialog(r.text,NORMAL_DIALOG_POPUP);
    else
        return false;
    return true;
}

}
