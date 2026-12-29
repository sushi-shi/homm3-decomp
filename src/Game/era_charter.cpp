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
#include "charter.h"
#include "era_classes.h"
#include "era_dialog.h"
#include "era_window.h"
#include "era_skills.h"
#include "era_sites.h"
#include "era_ranks.h"
#include "resourcemanager.h"
#include "advmgr.h"
#include "bridge.h"
#include "state.h"

#include <vector>
#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static int s_mask;
static bool enabled(CharterLaw rule) { return (s_mask & (1<<rule)) != 0; }
bool everyGrail() { return enabled(EveryGrail); }
static bool s_sale;

extern TCreatureTypeTraits (&creatureTable)[kNumCreatureAndSiegeWeaponTypes];
struct Prior {
    int speed,health,price,fullPrice;
    unsigned attributes;
};
static Prior s_prior[kNumCreatureAndSiegeWeaponTypes];

// Changes are cumulative per rule and unit. Rebuild them from the saved
// date whenever the scenario's creature table returns to its baseline.
struct CreatureBonus {
    unsigned listener;
    TurnCreature total;
};
static std::vector<CreatureBonus> s_bonuses;

void clearCreatureBonuses()
{
    s_bonuses.clear();
}

void resetCharter()
{
    if (!s_mask) {
        // A rematch can restore the same scenario without replacing its
        // creature table. With no charter snapshot, undo dated grants here.
        for (unsigned i = 0; i < s_bonuses.size(); ++i) {
            const TurnCreature& grant = s_bonuses[i].total;
            TCreatureTypeTraits& t = creatureTable[grant.unit];
            t.hitPoints -= grant.hp;
            t.cost[GOLD] -= grant.gold;
        }
        clearCreatureBonuses();
        return;
    }
    for (int i=0; i<kNumCreatureAndSiegeWeaponTypes; ++i) {
        TCreatureTypeTraits& t=creatureTable[i];
        const Prior& p=s_prior[i];
        t.speed=p.speed;
        t.hitPoints=p.health;
        t.attributes=p.attributes;
        t.cost[GOLD]=p.price;
    }
    // The snapshot predates all daily increases, including script 41's.
    clearCreatureBonuses();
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

bool charterSale()
{
    return s_sale;
}

// Preserve the low bit lost to a discount. If another rule edited
// the sale price itself, restore its new value as in WoG 77.
static int regularPrice(int unit)
{
    const int live = creatureTable[unit].cost[GOLD];
    if (!s_sale)
        return live;
    const int full = s_prior[unit].fullPrice;
    if (live == (full >> 1))
        return full;
    if (live < 0 || live > INT_MAX / 2)
        return live;
    const int doubled = live * 2;
    return doubled + (doubled % 10 == 4);
}

bool raiseCreature(const Listener& listener, const TurnCreature& target)
{
    const int unit = target.unit;
    if (!unitAvailable(unit) || (!target.hp && !target.gold))
        return false;
    int hp = target.hp;
    int gold = target.gold;
    unsigned i;
    for (i = 0; i < s_bonuses.size(); ++i) {
        const CreatureBonus& prior = s_bonuses[i];
        if (prior.listener == listener.index && prior.total.unit == unit) {
            hp -= prior.total.hp;
            gold -= prior.total.gold;
            break;
        }
    }

    // Adjust the full price first so a discount never loses an odd coin.
    TCreatureTypeTraits& t = creatureTable[unit];
    const int full = regularPrice(unit);
    if (hp < 0 || gold < 0 || t.hitPoints > INT_MAX - hp ||
        (gold && (full < 0 || full > INT_MAX - gold)))
        return false;
    if (i == s_bonuses.size()) {
        CreatureBonus entry;
        entry.listener = listener.index;
        entry.total = target;
        s_bonuses.push_back(entry);
    } else {
        s_bonuses[i].total = target;
    }
    t.hitPoints += hp;
    if (gold) {
        t.cost[GOLD] = full + gold;
        if (s_sale) {
            s_prior[unit].fullPrice = t.cost[GOLD];
            t.cost[GOLD] >>= 1;
        }
    }
    return true;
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
            // Script 77 modifies the current gold cost. A later script may
            // have changed it since the map opened.
            int& price=creatureTable[id].cost[GOLD];
            if (sale) {
                s_prior[id].fullPrice = price;
                price >>= 1;
            } else
                price = regularPrice(id);
        }
    s_sale=sale;
}

void loadCharter()
{
    int mask=read(RuleMask,0);
    if (handles(onMapCharter) && mask>0 && mask<=2097151) {
        changeCreatures(mask);
        // Old saves may still have the map maker's original mine picture.
        if (changingMines())
            for (int i=0; i<gpGame->minePool.size(); ++i)
                refreshMinePicture(i);
    }
}

static bool describe(int mask,bool log,MapCharterResult& r)
{
    MapCharter e={0,0,mask,log};
    memset(&r,0,sizeof(r));
    return emit(e,r)!=0;
}

// The button of the quest log tells the rules first and asks for the log.
bool showCharter()
{
    MapCharterResult r;
    if (!s_mask || !describe(s_mask,true,r))
        return false;
    NormalDialog(r.story,NORMAL_DIALOG_YESNO,-1,-1,-1,0,-1,0,-1,0,-1,0);
    return gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT;
}

// Draw without replacement, including a partial or empty player selection.
static int drawLaws(int mask)
{
    int pool[CharterLaws], count=0;
    for (int i=0; i<CharterLaws; ++i)
        if (mask & (1<<i))
            pool[count++]=i;
    int chosen=0;
    for (int pick=0; pick<2 && count>0; ++pick) {
        const int index=count>1 ? Random(0,count-1) : 0;
        chosen |= 1<<pool[index];
        pool[index]=pool[--count];
    }
    return chosen;
}

static int chooseRules(bool ask,bool& announce)
{
    MapCharter e={0,0,-1};
    // A free Grail would decide this objective before the first turn.
    e.conflux=gpGame->sMapHeader.m_victoryCondition.Type==eVCBuildHolyGrailStruct;
    int i;
    for (i=0; i<gpGame->townPool.size(); ++i)
        if (gpGame->townPool[i].townType==eTownConflux)
            e.conflux=true;
    e.banner=handles(onBattleExperience) && hasTemplate(ARTIFACT,eArtifactWarlordsBanner) &&
             !akArtifactTraits[eArtifactWarlordsBanner].m_disabled;
    MapCharterResult r={0};
    if (!emit(e,r))
        return 0;
    announce=r.announce!=0;
    const bool random=moduleSetting("random_laws")>0;
    if (!unitAvailable(eCreatureSupremeArchangel)) {
        r.eligible[EliteUpgrade]=0;
        r.mask &= ~(1<<EliteUpgrade);
        strcpy(r.title[EliteUpgrade],"Tier eight troops are unavailable.");
    }
    if (!r.prompt)
        return random ? drawLaws(r.mask) : r.mask;
    // Two windows with check boxes, the rules 0 to 9 and 10 to 20 (lines 247 and 250).
    int mask=0;
    for (int page=0; ask && page<2; ++page) {
        Box box;
        BoxResult answer;
        beginBox(box,BoxCheck,r.heading[page]);
        const int first=10*page;
        box.count=page ? 11 : 10;
        for (i=0; i<box.count; ++i) {
            strncpy(box.rows[i],r.title[first+i],sizeof(box.rows[i])-1);
            box.marks[i]=(r.mask & (1<<(first+i)))!=0;
        }
        showBox(box,answer);
        for (i=0; i<box.count; ++i)
            if (answer.marks[i] && r.eligible[first+i])
                mask|=1<<(first+i);
    }
    return random ? drawLaws(mask) : mask;
}

int activeMapRules() { return s_mask; }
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
        if (!cell->Passable || cell->IsBlocked || cell->is_trigger || cell->GroundSet>=eTerrainWater ||
                cell->type==EVENT || cell->type==HERO || cell->type==BOAT)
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
        if (cell->type==ARTIFACT && cell->objectIndex==eArtifactWarlordsBanner)
            store(GuardedBanner,tile(type_point(x,y,z)),t.playerOwner+2);
        return;
    }
}

// Grow only the banners raised at town gates by this law.
static void strengthenBanners()
{
    RuleBanner e={0,gpGame->sSetup.difficulty,gpGame->week};
    RuleBannerResult r={-1};
    if (!emit(e,r) || !r.grow)
        return;
    NewfullMap& map=gpGame->worldMap;
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        for (int y=0; y<MAP_HEIGHT; ++y)
            for (int x=0; x<MAP_WIDTH; ++x) {
                NewmapCell* cell=map.cell(x,y,z);
                if (cell->type!=ARTIFACT || cell->objectIndex!=eArtifactWarlordsBanner)
                    continue;
                if (cell->IsCustomized() || !read(GuardedBanner,tile(type_point(x,y,z))))
                    continue;
                cell->artifact_info.price=const_artifact_defended;
                if (cell->artifact_info.guard_qty<16383)
                    ++cell->artifact_info.guard_qty;
                if (unsigned(cell->object_type_index)<map.Objects.size())
                    map.Objects[cell->object_type_index].extraInfo=cell->extraInfo;
            }
}

static RuleCompanyResult company(int type,int count)
{
    RuleCompany e={s_mask,type,count,akCreatureTypeTraits[type].level,neutralTown()};
    RuleCompanyResult r={type,count,-1,0};
    emit(e,r);
    return r;
}

// "Heroes start at 5th level" on the first day of a player, also for the two in the tavern.
static void veterans(int player)
{
    if (!enabled(HeroExperience) || gpGame->get_current_turn()!=1 || unsigned(player)>=kNumPlayers)
        return;
    const playerData& p=gpGame->player[player];
    std::vector<int> list;
    unsigned i;
    for (i=0; i<kNumHeroes; ++i)
        if (gpGame->GetHero(THeroID(i))->playerOwner==player)
            list.push_back(i);
    for (i=0; i<2; ++i)
        if (unsigned(p.recruits[i])<kNumHeroes)
            list.push_back(p.recruits[i]);
    for (i=0; i<list.size(); ++i) {
        hero* h=gpGame->GetHero(THeroID(list[i]));
        // The command only raises the hero. A commander gets nothing here.
        if (h->experience<5000) {
            h->experience=5000;
            h->CheckLevel();
        }
    }
}

void startCharter(bool ask)
{
    if (!handles(onMapCharter))
        return;
    bool announce=false;
    int mask=chooseRules(ask,announce);
    store(RuleMask,0,mask);
    store(RuleMask,1,0);
    if (ask && mask)
        setMapWait(true);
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
    // Script 77, line 871, refreshes the radar after building the Grails.
    if (ask && enabled(EveryGrail) && !gpGame->townPool.empty() && gpAdvManager && gpAdvManager->advWindow)
        gpAdvManager->UpdateRadar(true, true, false, false, false);
    if (enabled(BoarDwelling))
        for (i=0; i<gpGame->generatorPool.size(); ++i) {
            generator& site=gpGame->generatorPool[i];
            if (site.genClass!=CREATURE_GENERATOR_1 || !unitAvailable(site.type[0]))
                continue;
            RuleCompanyResult r=company(site.type[0],0);
            if (!unitAvailable(r.companion) || r.stock<=0 || r.stock>SHRT_MAX)
                continue;
            int empty=-1;
            for (int slot=1; slot<GENERATOR_CREATURE_SLOTS; ++slot) {
                if (site.type[slot]==r.companion) {
                    empty=-1;
                    break;
                }
                if (site.type[slot]==eCreatureNone && empty<0)
                    empty=slot;
            }
            if (empty>=0) {
                site.type[empty]=TCreatureType(r.companion);
                site.population[empty]=short(r.stock);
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
    if (enabled(DoubleMovement))
        for (i=0; i<kNumHeroes; ++i) {
            hero* h=gpGame->GetHero(THeroID(i));
            h->maxMobility=travelAllowance(h->maxMobility);
            h->currMobility=travelAllowance(h->currMobility);
        }
    if (ask)
        setMapWait(false);
    MapCharterResult r;
    if (ask && announce && describe(mask,false,r))
        NormalDialog(r.story,NORMAL_DIALOG_DEFAULT,-1,-1,-1,0,-1,0,-1,0,-1,0);
}

static void switchMines()
{
    for (int i=0; i<gpGame->minePool.size(); ++i) {
        mine& m=gpGame->minePool[i];
        if (!at(m.mapX,m.mapY,m.mapZ) ||
            gpGame->worldMap.cell(m.mapX,m.mapY,m.mapZ)->get_map_object()!=MINE)
            continue;
        if (read(MineBoost,i)>0) {
            store(MineBoost,i,0);
            continue;
        }
        m.type=char(Random(WOOD,GOLD));
        refreshMinePicture(i);
    }
}

void charterDay()
{
    if (!s_mask || gpGame->get_current_turn()<=1)
        return;
    int i;
    if (enabled(SundayDiscount)) {
        // NextPlayer calls newDay before selecting the next owner. Humans
        // go first unless all surviving players are under computer control.
        // Price the first turn before script 41 matures the Wyverns.
        int first=-1;
        for (i=0; i<kNumPlayers; ++i) {
            if (gpGame->playerDead[i])
                continue;
            if (first<0)
                first=i;
            if (gpGame->IsHuman(i)) {
                first=i;
                break;
            }
        }
        charterPrices(first);
    }
    if (enabled(EliteUpgrade) || enabled(DailyGrowth))
        for (i=0; i<kNumHeroes; ++i) {
            armyGroup& army=gpGame->GetHero(THeroID(i))->heroArmy;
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
    if (gpGame->day!=1)
        return;
    if (enabled(MonthlyVisits) && gpGame->week==1)
        for (i=0; i<kNumHeroes; ++i) {
            hero* h=gpGame->GetHero(THeroID(i));
            h->TrainingGroundFlags=h->DefenseTowerFlags=h->GardenOfRevelationFlags=0;
            h->MercCampFlags=h->PowerSchoolFlags=h->TreeOfKnowledgeFlags=0;
            h->LibraryFlags=h->ArenaFlags=h->MagicSchoolFlags=h->WarSchoolFlags=0;
        }
    if (enabled(TownBanners)) strengthenBanners();
    if (changingMines()) switchMines();
}

void charterMorning(int player)
{
    veterans(player);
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
        if (!c->is_trigger && !c->IsBlocked && c->GroundSet!=eTerrainWater)
            gpGame->InsertObject(x,y,0,MAGIC_PLAINS,0,0);
    }
}

void conceal(const hero* who)
{
    if (!enabled(Darkness) || !who || who->playerOwner<0 || !gpGame->IsLocalHuman(who->playerOwner))
        return;
    // ResetVisibility derives the whole protected team from the mover,
    // including the first day and a change of seat on the same machine.
    int half=MAP_WIDTH/2;
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        gpGame->ResetVisibility(half,half,z,who->playerOwner,MAP_WIDTH);
    gpGame->ResetAllPlayerVisibility();
}

PairPickup duplicatePickup(hero* who,const type_point& p,int id,bool human)
{
    if (!enabled(DoubleArtifacts) || id<7 || id>=kNumArtifactTypes)
        return SingleItem;
    int key=tile(p);
    if (read(OriginalItem,key)!=id)
        return SingleItem;
    store(OriginalItem,key,0);
    store(GuardedBanner,key,0);
    int copies=0;
    int i;
    for (i=0; i<HERO_BACKPACK_CAPACITY; ++i)
        if (who->get_backpack(i).type==id)
            ++copies;
    for (i=0; i<kNumArtifactSlots; ++i)
        if (who->get_artifact(TArtifactSlot(i)).type==id)
            ++copies;
    if (copies>=2)
        return SingleItem;
    if (!who->add_to_backpack(type_artifact(TArtifact(id)), -1)) {
        // The first artifact filled the last slot. Its guards and price
        // were already dealt with. Leave the second copy here, once.
        NewmapCell* cell = gpGame->get_cell(p);
        cell->extraInfo = 0;
        int object = cell->object_type_index;
        if (object >= 0 && object < gpGame->worldMap.Objects.size())
            gpGame->worldMap.Objects[object].extraInfo = cell->extraInfo;
        return PairOnGround;
    }
    RulePair e;
    RulePairResult r={0};
    memset(&e,0,sizeof(e));
    strncpy(e.item,akArtifactTraits[id].m_name,sizeof(e.item)-1);
    if (human && emit(e,r))
        NormalDialog(r.text,NORMAL_DIALOG_DEFAULT,-1,-1,RES_ARTIFACT,id,-1,0,-1,0,-1,0);
    return PairCollected;
}

// Validate the full set before drawing any artifact. Only successful
// deliveries contribute to the eight pictures in a human player's notice.
bool grantLevelGifts(hero* who,const LevelPlan& plan,const HeroLevel& e,const HeroLevelResult& r)
{
    const int count=e.level-e.previous;
    if (!enabled(LevelGift) || e.setup || count<=0 || count>75 ||
        e.phase!=(e.human ? HeroLevelPhaseBatch : HeroLevelPhaseEnter))
        return false;
    int i;
    for (i=0; i<75; ++i)
        if ((i<count)!=(r.qualities[i]!=0))
            return false;
    std::vector<int> items;
    for (i=0; i<count; ++i) {
        const int id=randomArtifact(1<<r.qualities[i]);
        if (id<0)
            continue;
        const bool delivered=who->GiveArtifact(type_artifact(TArtifact(id)),false,false);
        if (!plan.current(who))
            return true;
        if (delivered)
            items.push_back(id);
    }
    if (!e.interactive)
        return true;
    for (unsigned first=0; first<items.size(); first+=8) {
        std::vector<type_dialog_resource> pictures;
        unsigned end=items.size();
        if (end>first+8)
            end=first+8;
        for (unsigned n=first; n<end; ++n)
            addPicture(pictures,RES_ARTIFACT,items[n]);
        showPictures(end-first>1 ? r.multiple : r.single,pictures,false,EightPictures);
        if (!plan.current(who) || !gpGame->IsLocalHuman(e.owner))
            break;
    }
    return true;
}
}
