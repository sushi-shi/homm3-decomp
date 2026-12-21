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
#include "era_creatures.h"
#include "era_charter.h"
#include "era_skills.h"
#include "era_sites.h"
#include "era_ranks.h"
#include "resourcemanager.h"
#include "advmgr.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

enum Rule {
    GroundFlyers, ReverseSpeed, SundayDiscount, MakePlains, StrikeTwice, DailyGrowth,
    BoarDwelling, HeroExperience, DoubleArtifacts, Darkness, DoubleMovement, ChangeMines,
    MonthlyVisits, ManyCapitols, EliteUpgrade, LevelGift, RogueAmbush, Breath, NoShooters,
    EveryGrail, TownBanners
};
static int s_mask;
static bool enabled(Rule rule) { return (s_mask & (1<<rule)) != 0; }
static bool s_sale;

extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
struct Prior {
    int speed,health,price;
    unsigned attributes;
};
static Prior s_prior[kNumCreatureAndSiegeWeaponTypes];

void resetCharter()
{
    if (!s_mask)
        return;
    for (int i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i) {
        TCreatureTypeTraits& t=creatureTable[i];
        const Prior& p=s_prior[i];
        t.speed=p.speed;
        t.hitPoints=p.health;
        t.attributes=p.attributes;
        t.cost[GOLD]=p.price;
    }
    s_sale=false;
    s_mask=0;
}

static bool eligible(int unit)
{
    return unitAvailable(unit) && (unit<174 || unit>191) &&
           (unit<122 || unit>128 || (unit&1));
}

static void changeCreatures(int mask)
{
    resetCharter();
    if (!mask)
        return;
    s_mask=mask;
    int fastest=0;
    int i;
    for (i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i) {
        const TCreatureTypeTraits& t=creatureTable[i];
        Prior& p=s_prior[i];
        p.speed=t.speed;
        p.health=t.hitPoints;
        p.attributes=t.attributes;
        p.price=t.cost[GOLD];
        if (eligible(i) && t.speed>fastest)
            fastest=t.speed;
    }
    if (!enabled(GroundFlyers) && !enabled(ReverseSpeed) && !enabled(StrikeTwice) &&
        !enabled(Breath) && !enabled(NoShooters))
        return;
    for (i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i) {
        if (!eligible(i))
            continue;
        TCreatureTypeTraits& t=creatureTable[i];
        RuleCreature e={s_mask,i,t.speed,fastest,(t.attributes&creatureFlyingArmy)!=0,
                        (t.attributes&creatureShootingArmy)!=0,t.hitPoints};
        RuleCreatureResult r={t.speed,t.hitPoints};
        if (!emit(e,r) || !r.health)
            continue;
        t.speed=r.speed;
        t.hitPoints=r.health;
        if (r.doubleStrike) t.attributes|=creatureTwoAttacks;
        if (r.breath) t.attributes|=creatureHasExtendedAttack;
        if (r.ground) t.attributes=(t.attributes & ~creatureFlyingArmy)|creatureFreeAttack;
        if (r.melee) t.attributes&=~creatureShootingArmy;
    }
}

void charterPrices(int player)
{
    if (!enabled(SundayDiscount) || unsigned(player)>=kNumPlayers)
        return;
    bool sale=gpGame->get_current_turn()>1 && (!gpGame->IsHuman(player) || gpGame->day==7);
    if (sale==s_sale)
        return;
    for (int id=0; id<kNumCreatureAndSiegeWeaponTypes; ++id)
        if (unitAvailable(id)) {
            int price=s_prior[id].price;
            creatureTable[id].cost[GOLD]=sale ? price/2 : price;
        }
    s_sale=sale;
}

void loadCharter()
{
    int mask=read(RuleMask,0);
    if (handles(onMapCharter) && mask>0 && mask<=2097151) {
        changeCreatures(mask);
        charterPrices(giCurPlayer);
    }
}

static void announce(const MapCharterResult& rules)
{
    char message[720]="{Map rules}";
    for (int i=0; i<21; ++i)
        if (rules.mask & (1<<i)) {
            if (strlen(message)+strlen(rules.title[i])+2>=sizeof(message)) {
                NormalDialog(message,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
                strcpy(message,"{Map rules}");
            }
            strcat(message,"\n");
            strcat(message,rules.title[i]);
        }
    if (rules.mask)
        NormalDialog(message,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

bool showCharter()
{
    if (!s_mask)
        return false;
    MapCharter e={0,0,s_mask,-1};
    MapCharterResult r={0};
    if (!emit(e,r))
        return false;
    announce(r);
    const char* labels[]={"Quest log","Close"};
    return choose("Open the quest log?",labels,2)!=0;
}

static int chooseRules(bool ask)
{
    MapCharter e={0,0,-1,-1};
    int i;
    for (i=0; i<gpGame->townPool.size(); ++i)
        if (gpGame->townPool[i].townType==eTownConflux)
            e.conflux=true;
    e.banner=handles(onBattleExperience) && hasTemplate(ARTIFACT,eArtifactWarlordsBanner) &&
             !akArtifactTraits[eArtifactWarlordsBanner].m_disabled;
    e.draw[0]=roll16();
    e.draw[1]=roll16();
    MapCharterResult r={0};
    if (!emit(e,r))
        return 0;
    if (ask && r.prompt) {
        int start=0;
        for (;;) {
            char rows[6][148];
            const char* labels[8];
            int n=0;
            while (n<6 && start+n<21) {
                i=start+n;
                sprintf(rows[n],"%s %.126s",!r.eligible[i] ? "[-]" :
                        (r.mask & (1<<i)) ? "[+]" : "[ ]", r.title[i]);
                labels[n]=rows[n];
                ++n;
            }
            labels[n]="More rules";
            labels[n+1]="Start";
            int choice=choose("Map rules",labels,n+2);
            if (choice<0 || choice==n+1)
                break;
            if (choice==n) {
                start=start+n<21 ? start+n : 0;
            } else if (r.eligible[start+choice]) {
                e.selected=r.mask;
                e.toggle=start+choice;
                if (!emit(e,r))
                    return 0;
            }
        }
    }
    if (ask && r.announce)
        announce(r);
    return r.mask;
}

bool veteranStart() { return enabled(HeroExperience); }
bool meleeOnly(int id)
{
    return enabled(NoShooters) && eligible(id) && (s_prior[id].attributes&creatureShootingArmy)!=0;
}
bool manyCapitols() { return enabled(ManyCapitols); }
bool changingMines() { return enabled(ChangeMines); }
bool magicPlains() { return enabled(MakePlains); }

int travelAllowance(int value)
{
    return enabled(DoubleMovement) && value>0 ? (value>INT_MAX/2 ? INT_MAX : 2*value) : value;
}

static bool at(int x,int y,int z)
{
    return unsigned(x)<MAP_WIDTH && unsigned(y)<MAP_HEIGHT && unsigned(z)<gpGame->GetNumMapLevels();
}

static bool canPlace(TAdventureObjectType kind,int index)
{
    if (!hasTemplate(kind,index))
        return false;
    const CObjectType& t=*gpGame->worldMap.get_type(kind,index);
    return t.m_mapTypeId>=0 || ResourceManager::PointToSpriteResource(t.ImageName.c_str());
}

static void placeBanner(town& t)
{
    if (unsigned(t.townType)>=kNumTownTypes || !canPlace(ARTIFACT,eArtifactWarlordsBanner))
        return;
    int y=t.mapY+1,z=t.mapZ;
    const int offsets[]={0,1,-1};
    for (int i=0; i<3; ++i) {
        int x=t.mapX+offsets[i];
        if (!at(x,y,z))
            continue;
        NewmapCell* cell=gpGame->worldMap.cell(x,y,z);
        if (!cell->Passable || cell->IsBlocked || cell->is_trigger || cell->GroundSet>=eTerrainWater)
            continue;
        RuleBanner e={t.townType,gpGame->sSetup.difficulty,1};
        for (int j=0; j<14; ++j)
            e.defenders[j]=gDwellingType[t.townType][j];
        RuleBannerResult r={-1};
        if (!emit(e,r) || !unitAvailable(r.unit))
            return;
        ExtraInfoUnion data;
        data.extraInfo=0;
        data.artifact_info.price=t.playerOwner<0 ? const_artifact_defended : const_free_artifact;
        data.artifact_info.guard=TCreatureType(r.unit);
        data.artifact_info.guard_qty=1;
        gpGame->InsertObject(x,y,z,ARTIFACT,eArtifactWarlordsBanner,data.extraInfo);
        store(GuardedBanner,tile(type_point(x,y,z)),t.playerOwner+2);
        return;
    }
}

static void strengthenBanners()
{
    RuleBanner e={0,gpGame->sSetup.difficulty,gpGame->week};
    RuleBannerResult r={-1};
    if (!emit(e,r) || !r.grow)
        return;
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        for (int y=0; y<MAP_HEIGHT; ++y)
            for (int x=0; x<MAP_WIDTH; ++x) {
                NewmapCell* cell=gpGame->worldMap.cell(x,y,z);
                if (cell->type!=ARTIFACT || cell->objectIndex!=eArtifactWarlordsBanner ||
                    !read(GuardedBanner,tile(type_point(x,y,z))) || cell->IsCustomized())
                    continue;
                cell->artifact_info.price=const_artifact_defended;
                if (cell->artifact_info.guard_qty<16383)
                    ++cell->artifact_info.guard_qty;
                if (unsigned(cell->object_type_index)<gpGame->worldMap.Objects.size())
                    gpGame->worldMap.Objects[cell->object_type_index].extraInfo=cell->extraInfo;
            }
}

static bool offered(int id)
{
    for (int p=0; p<kNumPlayers; ++p)
        if (!gpGame->playerDead[p] && (gpGame->player[p].recruits[0]==id || gpGame->player[p].recruits[1]==id))
            return true;
    return false;
}

static RuleCompanyResult company(int type,int count)
{
    RuleCompany e={s_mask,type,count,akCreatureTypeTraits[type].level,neutralTown()};
    RuleCompanyResult r={type,count,-1,0};
    emit(e,r);
    return r;
}

void startCharter(bool ask)
{
    if (!handles(onMapCharter))
        return;
    int mask=chooseRules(ask);
    store(RuleMask,0,mask);
    changeCreatures(mask);
    if (!mask)
        return;
    int i;
    for (i=0; i<gpGame->townPool.size(); ++i) {
        town& city=gpGame->townPool[i];
        if (enabled(EveryGrail) && !city.HasBuilding(HOLY_GRAIL_ID,false))
            city.BuildBuilding(HOLY_GRAIL_ID,false,false);
        if (enabled(TownBanners))
            placeBanner(city);
    }
    if (enabled(BoarDwelling))
        for (i=0; i<gpGame->generatorPool.size(); ++i) {
            generator& site=gpGame->generatorPool[i];
            if (site.genClass!=CREATURE_GENERATOR_1 || !unitAvailable(site.type[0]))
                continue;
            RuleCompanyResult r=company(site.type[0],0);
            if (unitAvailable(r.companion) && r.stock<=SHRT_MAX) {
                site.type[1]=TCreatureType(r.companion);
                site.population[1]=short(r.stock);
            }
        }
    if (enabled(DoubleArtifacts))
        for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
            for (int y=0; y<MAP_HEIGHT; ++y)
                for (int x=0; x<MAP_WIDTH; ++x) {
                    const NewmapCell* c=gpGame->worldMap.cell(x,y,z);
                    if (c->type==ARTIFACT && c->objectIndex>=7)
                        store(OriginalItem,tile(type_point(x,y,z)),c->objectIndex);
                }
    for (i=0; i<kNumHeroes; ++i) {
        hero* h=gpGame->GetHero(THeroID(i));
        if (h->id!=i)
            continue;
        if (enabled(DoubleMovement)) {
            h->maxMobility=travelAllowance(h->maxMobility);
            h->currMobility=travelAllowance(h->currMobility);
        }
        if (enabled(HeroExperience) && h->experience>=0 && h->experience<5000 &&
            (h->playerOwner>=0 || offered(i)))
            h->GiveExperience(5000-h->experience,1,false);
    }
}

static void switchMines()
{
    for (int i=0; i<gpGame->minePool.size(); ++i) {
        mine& m=gpGame->minePool[i];
        if (m.type<0 || m.type>GOLD || !at(m.mapX,m.mapY,m.mapZ))
            continue;
        if (read(MineBoost,i)>0) {
            store(MineBoost,i,0);
            continue;
        }
        int next=Random(WOOD,GOLD);
        NewmapCell* c=gpGame->worldMap.cell(m.mapX,m.mapY,m.mapZ);
        m.type=char(next);
        if (c->type==MINE && c->extraInfo==i && canPlace(MINE,next) &&
            unsigned(c->object_type_index)<gpGame->worldMap.Objects.size()) {
            c->objectIndex=short(next);
            gpGame->ConvertObject(c);
        }
    }
}

void charterDay()
{
    if (!s_mask || gpGame->get_current_turn()<=1)
        return;
    bool monthly=enabled(MonthlyVisits) && gpGame->day==1 && gpGame->week==1;
    if (gpGame->day==1) {
        if (changingMines()) switchMines();
        if (enabled(TownBanners)) strengthenBanners();
    }
    if (!monthly && !enabled(EliteUpgrade) && !enabled(DailyGrowth))
        return;
    for (int i=0; i<kNumHeroes; ++i) {
        hero* h=gpGame->GetHero(THeroID(i));
        if (monthly) {
            h->TrainingGroundFlags=h->DefenseTowerFlags=h->GardenOfRevelationFlags=0;
            h->MercCampFlags=h->PowerSchoolFlags=h->TreeOfKnowledgeFlags=0;
            h->LibraryFlags=h->ArenaFlags=h->MagicSchoolFlags=h->WarSchoolFlags=0;
        }
        if (h->id!=i || (!enabled(EliteUpgrade) && !enabled(DailyGrowth)))
            continue;
        armyGroup& army=h->heroArmy;
        bool change=false;
        for (int j=0; j<7; ++j) {
            int id=army.armies[j];
            if (!unitAvailable(id) || army.numTroops[j]<=0)
                continue;
            RuleCompanyResult r=company(id,army.numTroops[j]);
            if (r.unit!=id && unitAvailable(r.unit)) {
                army.armies[j]=TCreatureType(r.unit);
                change=true;
            }
            if (r.quantity>army.numTroops[j]) {
                army.numTroops[j]=r.quantity;
                change=true;
            }
        }
        if (change) syncRanks(army);
    }
}

void charterMorning(int player)
{
    charterPrices(player);
    if (!magicPlains() || gpGame->get_current_turn()<=1 || !canPlace(MAGIC_PLAINS,0))
        return;
    for (int i=0; i<kNumHeroes; ++i) {
        const hero* h=gpGame->GetHero(THeroID(i));
        if (h->playerOwner!=player || h->mapZ!=0 || !at(h->mapX,h->mapY,0))
            continue;
        int x=h->mapX+2,y=h->mapY+1;
        if (!at(x,y,0))
            continue;
        NewmapCell* c=gpGame->worldMap.cell(x,y,0);
        if (c->Passable && !c->is_trigger && !c->IsBlocked && c->GroundSet<eTerrainWater &&
            c->get_special_magic_terrain()!=MAGIC_TERRAIN_MAGIC_PLAINS)
            gpGame->InsertObject(x,y,0,MAGIC_PLAINS,0,0);
    }
}

void conceal(const hero* who)
{
    if (!enabled(Darkness) || !who || who->playerOwner<0 || !gpGame->IsLocalHuman(who->playerOwner))
        return;
    // ResetVisibility takes a team to keep visible. Clear this team's
    // bits instead and restore sight around all occupied holdings.
    unsigned short clear=gpGame->GetTeamMask(who->playerOwner);
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        for (int y=0; y<MAP_HEIGHT; ++y)
            for (int x=0; x<MAP_WIDTH; ++x)
                *GetMapExtraPtr(x,y,z)&=~clear;
    gpGame->ResetAllPlayerVisibility();
}

void duplicatePickup(hero* who,const type_point& p,int id,bool human)
{
    if (!enabled(DoubleArtifacts) || id<7 || id>=kNumArtifactTypes)
        return;
    int key=tile(p);
    if (read(OriginalItem,key)!=id)
        return;
    store(OriginalItem,key,0);
    store(GuardedBanner,key,0);
    int copies=0;
    int i;
    for (i=0; i<HERO_BACKPACK_CAPACITY; ++i)
        if (who->get_backpack(i).type==id)
            ++copies;
    for (i=0; i<19; ++i)
        if (who->get_artifact(TArtifactSlot(i)).type==id)
            ++copies;
    if (copies<2 && who->GiveArtifact(type_artifact(TArtifact(id)),false,false) && human)
        NormalDialog("You find a second copy.",NORMAL_DIALOG_DEFAULT,-1,-1,RES_ARTIFACT,id,-1,0,-1,0,-1,0);
}

void charterGift(hero* who)
{
    if (!enabled(LevelGift) || who->Level<=1)
        return;
    RuleGift e={who->Level-1,who->playerOwner>=0 && gpGame->IsLocalHuman(who->playerOwner)};
    RuleGiftResult r={0};
    if (!emit(e,r) || !r.quality)
        return;
    int id=randomArtifact(1<<r.quality,false);
    if (id>=0 && who->GiveArtifact(type_artifact(TArtifact(id)),false,false) && e.human)
        NormalDialog("An artifact for your new level.",NORMAL_DIALOG_DEFAULT,-1,-1,
                     RES_ARTIFACT,id,-1,0,-1,0,-1,0);
}

bool charterAmbush(hero* who,NewmapCell* cell,const type_point& p,bool human)
{
    if (!enabled(RogueAmbush) || !gpAdvManager || !who || unsigned(who->playerOwner)>=kNumPlayers)
        return false;
    int today=gpGame->get_current_turn();
    int owner=who->playerOwner;
    if (read(RogueRaid,owner)==today)
        return false;
    RuleVisit e={cell->type,cell->GroundSet==eTerrainWater,human,who->Level,
                 (today-1)/7+1,Random(0,63)};
    RuleVisitResult r={-1};
    if (!emit(e,r) || !r.count || !unitAvailable(r.enemy))
        return false;
    store(RogueRaid,owner,today);
    if (human)
        NormalDialog(e.water ? "Water Elementals attack!" : "Rogues attack!",
                     NORMAL_DIALOG_DEFAULT,-1,-1,RES_MONSTER,r.enemy,-1,0,-1,0,-1,0);
    armyGroup attackers;
    attackers.Initialize();
    attackers.Add(TCreatureType(r.enemy),r.count,0);
    gpAdvManager->DoCombat(p,who,&who->heroArmy,-1,NULL,NULL,&attackers,-1,true,false);
    if (who->playerOwner!=owner)
        return true;
    if (r.gold && gpGame->player[owner].resources[GOLD]<=INT_MAX-r.gold) {
        who->GiveResource(GOLD,r.gold);
        if (human)
            NormalDialog("You find the stolen treasure.",NORMAL_DIALOG_DEFAULT,-1,-1,
                         GOLD,r.gold,-1,0,-1,0,-1,0);
    }
    return false;
}
}
