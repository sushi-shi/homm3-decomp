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
#include "textresource.h"
#include "soundmgr.h"
#include "objnames.h"
#include "castle.h"
#include "misc.h"
#include "era.h"
#include "era_actor.h"
#include "era_creature_bank.h"
#include "era_enhancement.h"
#include "era_buttons.h"
#include "era_research.h"
#include "era_language.h"
#include "csprite.h"
#include "resourcemanager.h"
#include "era_window.h"
#include "era_map_names.h"
#include "era_profile.h"
#include "era_frame.h"
#include "era_classes.h"
#include "expansion.h"
#include "creature_bank.h"
#include "sskilltraits.h"
#include "advmgr.h"
#include "recruit.h"
#include "university_window.h"
#include "era_creatures.h"
#include "tradpost.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <vector>
#include <stdio.h>
#include <limits.h>
#include <string.h>


namespace Era {

// One listener owns the profile window, its INI and the map's research
// decision. Other listeners see the effective settings for this map.
static const char s_preferences[]="profile_preferences";
static unsigned s_preferenceGeneration;
static int s_options=-1;

static int preferenceDefaults(const Listener& who)
{
    const int value=moduleSetting(who.module);
    return unsigned(value)<=511 ? value : -1;
}

int enhancements()
{
    Listener who;
    if (!provider(onEnhancementStore,s_preferences,who))
        return -1;
    return who.generation==s_preferenceGeneration && s_options>=0 ? s_options : preferenceDefaults(who);
}

static const char* const s_settings[]={"TownTraining","SpellResearch","ConfirmOrders","SkipSiege",
    "AllyHero","EnemyHero","ArtifactSkills","ArtifactParts","MapLabels"};
enum { SettingCount=sizeof(s_settings)/sizeof(s_settings[0]) };

static const char* settingsFile()
{
    static char path[MAX_PATH];
    _snprintf(path,sizeof(path)-1,"%s\\enhancements.ini",profileDirectory() ? profileDirectory() : ".");
    return path;
}

bool keepEnhancementSetting(const char* name,int value)
{
    char text[16];
    sprintf(text,"%d",value);
    return WritePrivateProfileStringA("main",name,text,settingsFile())!=0;
}

int enhancementSetting(const char* name,int missing)
{
    return GetPrivateProfileIntA("main",name,missing,settingsFile());
}

static void applyEnhancements(const Listener& who,EnhancementStore& e)
{
    EnhancementStoreResult r={0};
    if (!emitOne(who,e,r) || !activeListener(who))
        return;
    changeModuleSetting(who.module,r.defaults);
    s_preferenceGeneration=who.generation;
    s_options=r.options;
    store(EnhancementOptions,0,1+r.research);
}

static bool mapResearch()
{
    return handles(onGuildAction) && read(EnhancementOptions,0)==2;
}

void recallEnhancements(bool loading)
{
    Listener who;
    s_options=-1;
    if (!provider(onEnhancementStore,s_preferences,who))
        return;
    const int defaults=preferenceDefaults(who);
    EnhancementStore e={0,defaults,loading ? int(mapResearch()) : -1};
    for (int i=0;i<SettingCount;++i)
        if (enhancementSetting(s_settings[i],defaults>=0 ? (defaults>>i)&1 : 0))
            e.stored|=1<<i;
    applyEnhancements(who,e);
}

// Window 505. It has no Cancel: closing it keeps the settings.
bool enhancementMenu()
{
    Listener who;
    if (!provider(onEnhancementStore,s_preferences,who) || !gpCurPlayer || !gpCurPlayer->IsLocalHuman())
        return false;
    WindowState state;
    state.player=giCurPlayer;
    const int defaults=preferenceDefaults(who);
    int i;
    for (i=0;i<SettingCount;++i)
        state.values[i]=defaults>=0 ? defaults>>i & 1 : 0;
    const int research=mapResearch();
    state.values[SettingCount]=research;
    if (!showWindow(WindowKindEnhancements,state) || !activeListener(who))
        return true;
    int options=0;
    bool kept=true;
    for (i=0;i<SettingCount;++i) {
        options|=(state.values[i]!=0)<<i;
        kept=keepEnhancementSetting(s_settings[i],state.values[i]!=0) && kept;
    }
    EnhancementStore e={options,defaults,research};
    applyEnhancements(who,e);
    if (!kept)
        report("Could not save profile preferences");
    return true;
}

void travelShroud(int owner)
{
    if (!handles(onTravelShroud) || unsigned(owner)>=kNumPlayers)
        return;
    TravelShroud e={{0}};
    e.width=MAP_WIDTH;
    for (int unit=0;unit<kNumCreatureAndSiegeWeaponTypes;++unit)
        e.upgrades[unit]=unitAvailable(unit) ?
            gpGame->get_upgraded_creature_type(TCreatureType(unit)) : -1;
    // A garrison hero is absent from the traveling heroes list.
    bool changed=false;
    const playerData& player=gpGame->player[owner];
    for (int index=0;index<player.numHeroes;++index) {
        int id=player.heroes[index];
        if (unsigned(id)>=kNumHeroes)
            continue;
        const hero* h=gpGame->GetHero(THeroID(id));
        if (h->playerOwner!=owner || unsigned(h->mapX)>=MAP_WIDTH ||
            unsigned(h->mapY)>=MAP_HEIGHT || unsigned(h->mapZ)>=gpGame->GetNumMapLevels())
            continue;
        for (int i=0;i<7;++i)
            e.units[i]=h->heroArmy.numTroops[i]>0 ? h->heroArmy.armies[i] : eCreatureNone;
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

static bool knownPortal(const type_point& at,int kind,int color,int viewer)
{
    if (unsigned(at.x)>=MAP_WIDTH || unsigned(at.y)>=MAP_HEIGHT ||
        unsigned(at.z)>=gpGame->GetNumMapLevels() || !(*GetMapExtraPtr(at.x,at.y,at.z)&(1<<viewer)))
        return false;
    const NewmapCell* cell=gpGame->get_cell(at);
    return cell->cell_is_trigger() && cell->get_map_object()==kind && cell->objectIndex==color;
}

// Show one chosen link, with the same destination pools as travel. An
// exit can be inspected in reverse, but has no outgoing route of its own.
bool portalTour(const type_point& source)
{
    if (!gpAdvManager || unsigned(giCurPlayer)>=kNumPlayers ||
        !mapExtra || unsigned(source.x)>=MAP_WIDTH || unsigned(source.y)>=MAP_HEIGHT ||
        unsigned(source.z)>=gpGame->GetNumMapLevels())
        return false;
    const int viewer=giCurPlayer;
    if (!gpGame->IsLocalHuman(viewer) || !(*GetMapExtraPtr(source.x,source.y,source.z)&(1<<viewer)))
        return false;
    const NewmapCell* c=gpGame->get_cell(source);
    if (!portal(c->get_map_object()))
        return false;
    const int kind=c->get_map_object();
    const int color=c->objectIndex;
    type_point p=source;
    if (!c->cell_is_trigger() && unsigned(c->object_type_index)<gpGame->worldMap.Objects.size())
        p=gpGame->worldMap.Objects[c->object_type_index].get_trigger();
    if (!knownPortal(p,kind,color,viewer))
        return false;
    const bool incoming=kind==LITH_ONEWAY_EXIT;
    const int target=incoming ? LITH_ONEWAY_ENTRANCE :
        kind==LITH_ONEWAY_ENTRANCE ? LITH_ONEWAY_EXIT : LITH_TWOWAY;
    std::vector<type_point> places;
    if (incoming) {
        // The game indexes exits, so find explored entrances on both layers.
        type_point at;
        for (at.z=0;at.z<gpGame->GetNumMapLevels();++at.z)
            for (at.y=0;at.y<MAP_HEIGHT;++at.y)
                for (at.x=0;at.x<MAP_WIDTH;++at.x)
                    if (knownPortal(at,target,color,viewer))
                        places.push_back(at);
    } else {
        const std::vector<type_point>& pool=kind==LITH_TWOWAY ?
            gpGame->get_liths(color) : gpGame->get_lith_exits(color);
        for (unsigned i=0;i<pool.size();++i) {
            const type_point& at=pool[i];
            if ((p.x==at.x && p.y==at.y && p.z==at.z) || !knownPortal(at,target,color,viewer))
                continue;
            const NewmapCell* exit=gpGame->get_cell(at);
            if (exit->type==HERO && gpGame->OnSameTeam(gpGame->GetHero(exit->GetHeroId())->playerOwner,viewer))
                continue;
            places.push_back(at);
        }
    }
    AdventureLook e={0};
    e.phase=LookRoutes;
    e.object=kind;
    e.subtype=color;
    e.x=p.x;
    e.y=p.y;
    e.z=p.z;
    e.player=viewer;
    e.hero=gpGame->player[viewer].currHero;
    e.options=enhancements();
    e.routes.incoming=incoming;
    e.routes.total=places.size();
    const MemoryActor actor=MemoryActor::forPlayer(viewer);
    int start=0;
    while (actor.current() && viewer==giCurPlayer) {
        const int shown=min(10,int(places.size())-start);
        e.routes.first=start;
        e.routes.count=shown;
        memset(e.routes.places,0,sizeof(e.routes.places));
        for (int j=0;j<shown;++j) {
            const type_point& place=places[start+j];
            e.routes.places[j].x=place.x;
            e.routes.places[j].y=place.y;
            e.routes.places[j].z=place.z;
        }
        AdventureLookResult r={{0}};
        if (!emit(e,r)) return false;
        if (!shown) {
            if (!r.text[0]) return false;
            showPopup(r.text);
            return true;
        }
        if (!r.caption[0]) return false;
        const char* rows[12];
        for (int k=0;k<shown;++k) rows[k]=r.destinations[k];
        int count=shown,previous=-1,next=-1;
        if (start>0 && r.previous[0]) rows[previous=count++]=r.previous;
        if (start+shown<places.size() && r.next[0]) rows[next=count++]=r.next;
        int choice=askRadio(r.caption,rows,count,0);
        if (choice<0 || choice>=count || !actor.current() || viewer!=giCurPlayer || !gpAdvManager || !mapExtra)
            break;
        if (choice==previous) { start-=10; continue; }
        if (choice==next) { start+=10; continue; }
        const type_point& destination=places[start+choice];
        if (!knownPortal(destination,target,color,viewer))
            break;
        gpAdvManager->showPlace(destination,0);
        gpAdvManager->ForceNewHover();
        break;
    }
    return true;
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
                  a->Is(creatureSiegeWeapon),b.IsHuman[0] && b.IsHuman[1],a->armyType};
    GroupOrderResult r={0};
    if (!emit(e,r) || r.order!=2 || e.opposing || !e.controlled ||
        (!order && (b.is_in_second_phase() || a->Is(creatureWaiting)))) {
        if (!first && r.order==0)
            clearOrder();
        return false;
    }
    if (r.question[0]) {
        const int group=b.currArmyGroup,index=b.currArmyIndex;
        NormalDialog(r.question,NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT || gpCombatManager!=&b ||
            b.currControl!=side || b.currArmyGroup!=group || b.currArmyIndex!=index ||
            b.InPlacementPhase || b.giNextAction!=COMBAT_ACTION_NONE || !b.IsLocalHuman[side] ||
            b.get_current_army()!=a || a->numTroops<=0 || b.is_computer_action(a) ||
            (!order && (b.is_in_second_phase() || a->Is(creatureWaiting))))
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
    if (s_side<0)
        return;
    if (b.currControl!=s_side || !b.IsLocalHuman[s_side] || b.InPlacementPhase ||
        b.giNextAction!=COMBAT_ACTION_NONE || (!s_order && b.is_in_second_phase())) {
        clearOrder();
        return;
    }
    command(b,s_side,s_order,false);
}

CSprite* gemSprite(const char* name, EResourceType type, int width, int height)
{
    const size_t n=name ? strlen(name) : 0;
    if (n<5 || n>=sizeof(resource::TResourceName) || strcspn(name,"\\/:.*?\"<>|")!=n-4 ||
        stricmp(name+n-4,".def") || !ResourceManager::PointToSpriteResource(name))
        return NULL;
    CSprite* sprite=ResourceManager::GetSprite(name);
    if (sprite && (sprite->get_resType()!=type || sprite->GetWidth()!=width ||
                   sprite->GetHeight()!=height || !sprite->HasFrame(0,0))) {
        ResourceManager::Dispose(sprite);
        return NULL;
    }
    return sprite;
}

// AdventureManager_Show/Hide, GEM 0x1000B7A0 and 0x1000BA30. Keep the
// plugin's two tables for the life of the map graphics, loading on first use.
struct HeroPicture {
    bool loaded;
    CSprite* sprite;

    void load(const std::string& field)
    {
        const char* name=findModText("gem_plugin.map_item_view.54."+field);
        sprite=gemSprite(name,RType_hero,96,64);
        // DrawHero, DrawHeroShadow and DrawHeroAlpha index the original
        // standing and walking sequences even on a replacement sprite.
        for (int seq=hs_stand_n; sprite && seq<=hs_walk_s; ++seq)
            if (!sprite->HasFrame(seq,seq<hs_walk_n ? 0 : 7))
                clear();
        loaded=true;
    }

    void clear()
    {
        if (sprite)
            ResourceManager::Dispose(sprite);
        sprite=NULL;
        loaded=false;
    }
};

enum { HeroImages=1024, ClassImages=128 };
static HeroPicture s_heroes[HeroImages], s_classes[2][ClassImages];

// 0x1000B630 checks a valid hero ID before falling back to class and sex.
CSprite* mapHero(const hero& h, CSprite* man)
{
    if (!archRepairs())
        return man;
    if (unsigned(h.id)<HeroImages) {
        HeroPicture& named=s_heroes[h.id];
        if (!named.loaded)
            named.load("id."+numberText(h.id));
        if (named.sprite)
            return named.sprite;
    }
    const int sex=h.get_sex();
    if (unsigned(sex)>=2 || unsigned(h.hero_class)>=ClassImages)
        return man;
    HeroPicture& group=s_classes[sex][h.hero_class];
    if (!group.loaded)
        group.load("class."+numberText(h.hero_class)+"."+numberText(sex));
    return group.sprite ? group.sprite : man;
}

void releaseMapHeroes()
{
    int i;
    for (i=0; i<HeroImages; ++i)
        s_heroes[i].clear();
    for (i=0; i<ClassImages; ++i)
        for (int sex=0; sex<2; ++sex)
            s_classes[sex][i].clear();
}

// GEM 0x1000B520 at 0x4C980D. ConvertObject handles towns with no fort
// and capitols separately, and leaves a castle with its usual picture.
const char* mapTown(const town& city, const char* castle)
{
    if (!archRepairs() || unsigned(city.townType)>=kNumTownTypes || city.HasBuilding(CASTLE_CASTLE_ID,false))
        return castle;
    const char* field=city.HasBuilding(CASTLE_CITADEL_ID,false) ? ".citadel" : ".fort";
    const char* name=findModText("gem_plugin.map_item_view.98."+numberText(city.townType)+field);
    CSprite* sprite=gemSprite(name,RType_advobj,192,192);
    if (!sprite)
        return castle;
    ResourceManager::Dispose(sprite);
    return name;
}

CSprite* combatPortrait(const hero& h)
{
    if (!handles(onCombatPortrait))
        return NULL;
    CombatPortrait e={h.hero_class,h.get_sex()==eSexFemale};
    CombatPortraitResult r={0};
    return emit(e,r) && r.sprite[0] && havePicture("of the battle",r.sprite,true) ? ResourceManager::GetSprite(r.sprite) : NULL;
}

int automaticVortexMana(const town& city,const hero& h)
{
    if (!handles(onManaVortex))
        return h.GetMaxMana()*2;
    ManaVortex e={false,false,true,gpGame->IsHuman(h.playerOwner),h.playerOwner==city.playerOwner,city.ManaVortexFull};
    if (!e.owned || !e.available)
        return h.mana;
    e.maximum=h.GetMaxMana();
    e.mana=h.mana;
    ManaVortexResult r={0};
    return emit(e,r) && r.action==2 && r.mana>h.mana ? r.mana : h.mana;
}

static hero* vortexHero(int id,int owner)
{
    hero* h=unsigned(id)<kNumHeroes ? gpGame->GetHero(THeroID(id)) : NULL;
    return h && h->playerOwner==owner ? h : NULL;
}

bool manaVortex(town& city,bool right)
{
    if (city.townType!=eTownDungeon || !handles(onManaVortex) ||
        !city.HasBuilding(const_mana_vortex,false))
        return false;
    if (right) {
        ManaVortex about={true,true};
        about.available=city.ManaVortexFull;
        ManaVortexResult text={0};
        if (!emit(about,text) || !text.text[0])
            return false;
        std::string info="{";
        info+=GetBuildingName(eTownDungeon,const_mana_vortex);
        info+="}\n\n";
        info+=text.text;
        NormalDialog(info.c_str(),NORMAL_DIALOG_POPUP);
        return true;
    }
    const int player=giCurPlayer;
    if (unsigned(player)>=kNumPlayers || !gpGame->IsLocalHuman(player) || city.playerOwner!=player)
        return false;
    const MemoryActor townView=MemoryActor::forTown(city.id,player);
    hero* visitor=vortexHero(city.occupyingHero,player);
    hero* governor=vortexHero(city.garrisonHero,player);
    hero* h=visitor ? visitor : governor;
    if (visitor && governor && city.ManaVortexFull) {
        ManaVortex choice={true,false,true,true,true,true};
        choice.choosing=true;
        ManaVortexResult selected={0};
        if (!emit(choice,selected)) return false;
        const char* names[]={visitor->name,governor->name};
        const int chosen=selected.recipient==2 ? askRadio(selected.text,names,2,0) : selected.recipient;
        if (unsigned(chosen)>=2 || !townView.current() || giCurPlayer!=player ||
            visitor!=vortexHero(city.occupyingHero,player) || governor!=vortexHero(city.garrisonHero,player))
            return true;
        h=chosen ? governor : visitor;
    }
    ManaVortex e={true,false,h!=NULL,true,true,city.ManaVortexFull};
    ManaVortexResult r={0};
    if (h) {
        strncpy(e.name,h->name,sizeof(e.name)-1);
        e.mana=h->mana;
        e.maximum=h->GetMaxMana();
    }
    if (!emit(e,r) || !r.action)
        return false;
    const bool use=r.action==2 && h && city.ManaVortexFull && r.mana>h->mana;
    const int id=h ? h->id : -1;
    const int day=gpGame->get_current_turn();
    NormalDialog(r.text,use ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT,DIALOG_CENTER,DIALOG_CENTER,
                 RES_BUILDING_TT_0+eTownDungeon,const_mana_vortex);
    if (use && gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT && townView.current() &&
        giCurPlayer==player && gpGame->get_current_turn()==day && city.ManaVortexFull &&
        city.HasBuilding(const_mana_vortex,false) && (city.occupyingHero==id || city.garrisonHero==id) &&
        h==vortexHero(id,player) && h->mana==e.mana && h->GetMaxMana()==e.maximum) {
        h->mana=short(r.mana);
        city.ManaVortexFull=false;
        launch_sample("view.wav");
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

// Seven stock slots and a visit date per market and team. Empty slots
// remain empty in the summary even if a different player visits later.
static int marketKey(int index,int side)
{
    return (index*kNumPlayers+side)*8;
}

static int guardKey(const NewmapCell& c,int side)
{
    return (c.creature_bank_info.index*kNumPlayers+side)*armyGroup::ARMY_GROUP_SLOT_COUNT;
}

void rememberSite(const hero& h,NewmapCell* cell,const type_point& point)
{
    if (!cell || unsigned(h.playerOwner)>=kNumPlayers)
        return;
    int side=team(h.playerOwner);
    switch (cell->type) {
    case BLACK_MARKET: {
        if (unsigned(cell->extraInfo)>=gpGame->BlackMarkets.size())
            return;
        const int base=marketKey(cell->extraInfo,side);
        const TArtifact* stock=gpGame->BlackMarkets[cell->extraInfo].artifacts;
        for (int i=0;i<7;++i)
            store(MarketTeam,base+i,unsigned(stock[i])<kNumArtifactTypes ? int(stock[i])+1 : 0);
        store(MarketTeam,base+7,gpGame->get_current_turn());
        break;
    }
    case REFUGEE_CAMP: {
        int key=campKey(point,side);
        store(CampTeam,key,cell->objectIndex+1);
        store(CampWeek,key,week());
        store(CampQuantity,key,max(0,int(cell->extraInfo)));
        break;
    }
    case CREATURE_BANK:
    case DRAGON_CITY:
    case DERELICT_SHIP:
    case SEPULCHER:
    case SHIPWRECK: {
        if (cell->creature_bank_info.index>=gpGame->creature_banks.size())
            return;
        const int base=guardKey(*cell,side);
        const armyGroup& defenders=cell->get_creature_bank().guards;
        for (int i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i) {
            const int unit=defenders.armies[i];
            const int count=min(0x7fffff,int(defenders.numTroops[i]));
            const bool seen=!cell->creature_bank_info.empty && unitAvailable(unit) && count>0;
            store(GuardSight,base+i,seen ? (count<<8)|(unit+1) : 0);
        }
        break;
    }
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

// gem_extra_hints.erm 290-349: the kinds of creatures in the bank with a word
// for their number.
static void showGuards(const armyGroup& guards,const std::string& name)
{
    Box box;
    beginBox(box,BoxPopup,("{"+name+"}\n\n"+(*GameText)[GENERAL_TEXT_ARMY_HELP_PREFIX]).c_str());
    box.wide=true;
    box.pinned=true;
    armyGroup kinds;
    kinds.Initialize();
    PictureWords names;
    int i;
    for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i)
        if (guards.armies[i]!=eCreatureNone)
            kinds.Add(guards.armies[i],guards.numTroops[i]);
    for (i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i) {
        const TCreatureType type=kinds.armies[i];
        if (type==eCreatureNone)
            continue;
        names.add(RES_MONSTER,type,(std::string(armyGroup::GetArmySizeName(kinds.numTroops[i],ARMY_SIZE_MONSTER))+" "+
                        GetArmyName(type)).c_str());
        boxPicture(box,RES_MONSTER,type);
    }
    showBox(box);
}

bool preview(NewmapCell* c,const type_point& point,int player,bool popup)
{
    if (!c || !handles(onAdventureLook) || unsigned(player)>=kNumPlayers)
        return false;
    AdventureLook e={0};
    e.phase=popup ? LookPopup : LookHover;
    e.object=c->type;
    e.subtype=c->objectIndex;
    e.x=point.x;
    e.y=point.y;
    e.z=point.z;
    e.player=player;
    e.hero=gpGame->player[player].currHero;
    e.options=enhancements();
    e.popup=popup;
    e.map=namingMap();
    int side=team(player);
    int bank=-1;
    WindowState market;
    armyGroup guards;
    switch (c->type) {
    case BLACK_MARKET: {
        if (unsigned(c->extraInfo)>=gpGame->BlackMarkets.size())
            return false;
        const int base=marketKey(c->extraInfo,side);
        if (!read(MarketTeam,base+7))
            return false;
        market.values[28]=read(MarketTeam,base+7);
        strncpy(e.title,akAdvObjectTypeTraits[BLACK_MARKET].m_name,sizeof(e.title)-1);
        for (int i=0;i<7;++i) {
            market.values[i]=-1;
            const int item=read(MarketTeam,base+i)-1;
            if (unsigned(item)>=kNumArtifactTypes)
                continue;
            const char* name=akArtifactTraits[item].m_name;
            if (name)
                strncpy(e.items[i].label,name,sizeof(e.items[i].label)-1);
            market.values[i]=item;
            market.values[7+i]=artifactOfferPrice(TArtifact(item),WOOD,ADVENTURE_MARKET_COUNT);
            market.values[14+i]=artifactOfferPrice(TArtifact(item),GEMS,ADVENTURE_MARKET_COUNT);
            market.values[21+i]=artifactOfferPrice(TArtifact(item),GOLD,ADVENTURE_MARKET_COUNT);
        }
        break;
    }
    case REFUGEE_CAMP: {
        type_point p=point;
        if (c->object_type_index>=0 && c->object_type_index<gpGame->worldMap.Objects.size())
            p=gpGame->worldMap.Objects[c->object_type_index].get_trigger();
        if (!p.is_valid())
            return false;
        int key=campKey(p,side);
        e.subtype=read(CampTeam,key)-1;
        if (!week() || read(CampWeek,key)!=week() || !unitAvailable(e.subtype))
            return false;
        e.quantity=read(CampQuantity,key);
        strncpy(e.title,GetArmyName(TCreatureType(e.subtype),e.quantity),sizeof(e.title)-1);
        break;
    }
    case UNIVERSITY: {
        if (!(c->university_info.visited_bits&(1<<player)) ||
            c->university_info.index>=gpGame->university_pool.size())
            return false;
        strncpy(e.title,akAdvObjectTypeTraits[UNIVERSITY].m_name,sizeof(e.title)-1);
        const type_university* school=c->get_university();
        for (int k=0;k<4;++k) {
            int skill=school->skills[k];
            if (unsigned(skill)<kNumSecSkills && akSSkillTraits[skill].m_name)
                strncpy(e.items[k].label,akSSkillTraits[skill].m_name,sizeof(e.items[k].label)-1);
        }
        break;
    }
    default: {
        bank=bankId(*c);
        if (bankOf(CREATURE_BANK,bank)<0 || c->creature_bank_info.index>=gpGame->creature_banks.size())
            return false;
        guards.Initialize();
        const int base=guardKey(*c,side);
        for (int i=0;i<armyGroup::ARMY_GROUP_SLOT_COUNT;++i) {
            const int sight=read(GuardSight,base+i);
            const int unit=(sight&255)-1;
            if (sight>255 && unitAvailable(unit))
                guards.Add(TCreatureType(unit),sight>>8);
        }
        e.available=guards.HasCreatures();
        if (!e.available)
            return false;
        strncpy(e.title,bankTraits(bank).m_name.c_str(),sizeof(e.title)-1);
        break;
    }
    }
    e.seen=true;
    AdventureLookResult r={{0}};
    Listener who;
    for (bool more=firstListener(onAdventureLook,who);more;more=nextListener(who)) {
        AdventureLookResult proposal={{0}};
        if (!emitOne(who,e,proposal))
            continue;
        // Never reinterpret the cell as another object because of a popup.
        const bool valid=proposal.show==PreviewMarket ? c->type==BLACK_MARKET :
            proposal.show==PreviewSchool ? c->type==UNIVERSITY && unsigned(e.hero)<kNumHeroes :
            proposal.show==PreviewGuards ? bank>=0 && e.available :
            proposal.show==PreviewCamp ? c->type==REFUGEE_CAMP && e.quantity>=0 : true;
        if (!valid || !coherentLook(e,proposal)) {
            rejectRequest(who,"preview window does not match the known object");
            continue;
        }
        if (!proposal.show && !proposal.text[0])
            continue;
        r=proposal;
        break;
    }
    if (!popup) {
        if (r.text[0] && strlen(gText)+strlen(r.text)<sizeof(gText))
            strcat(gText,r.text);
        return r.text[0]!=0;
    }
    switch (r.show) {
    case PreviewMarket:
        showWindow(WindowKindMarket,market);
        break;
    case PreviewSchool: {
        type_university_window window(gpGame->GetHero(gpGame->player[player].currHero),c->get_university(),false);
        window.QuickView();
        break;
    }
    case PreviewGuards:
        showGuards(guards,r.caption[0] ? r.caption : e.title);
        break;
    case PreviewCamp: {
        short count=short(e.quantity);
        int x,y;
        placeObjectPreview(PreviewCamp,RECRUIT_QUICK_WIDTH,RECRUIT_QUICK_HEIGHT,x,y);
        QuickViewRecruit(TCreatureType(e.subtype),&count,x,y);
        break;
    }
    default:
        if (!r.text[0])
            return false;
        NormalDialog(r.text,NORMAL_DIALOG_POPUP);
    }
    return true;
}

}
