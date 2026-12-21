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
#include "era_conversion.h"
#include "era_sites.h"
#include "era_gear.h"
#include "era_ranks.h"
#include "creature_bank.h"
#include "spelldefs.h"
#include "resourcemanager.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

enum Change { Keep, DwellingSite, BankSite, FireSite, MillSite, HutSite, BookSite,
              ChestSite, GoldSite, WildSite, ItemSite, TerrainSite };

static bool usable(int kind,int id)
{
    if (!hasTemplate(kind,id))
        return false;
    const CObjectType* shape=gpGame->worldMap.get_type(TAdventureObjectType(kind),id);
    return shape && (shape->m_mapTypeId>=0 || ResourceManager::PointToSpriteResource(shape->ImageName.c_str()));
}

static void arrange(WorldChange& e)
{
    for (int i=0; i<3; ++i)
        e.draw[i]=roll16();
}

static bool decorate(NewmapCell* c,const type_point& p,const WorldChange& e,const WorldChangeResult& r)
{
    int target=r.target;
    ExtraInfoUnion data;
    data.extraInfo=0;
    switch (r.action) {
    case DwellingSite:
        if ((target!=62 && target!=63 && (target<80 || target>100)) ||
            !unitAvailable(gCreatureGenerator1Types[target]) ||
            !usable(CREATURE_GENERATOR_1,target) ||
            !conversionFits(c,p,CREATURE_GENERATOR_1,target))
            return false;
        {
            generator next;
            next.genClass=CREATURE_GENERATOR_1;
            next.genType=char(target);
            next.mapX=p.x;
            next.mapY=p.y;
            next.mapZ=p.z;
            next.Initialize(-1);
            if (!replaceSite(c,p,CREATURE_GENERATOR_1,target,gpGame->generatorPool.size()))
                return false;
            gpGame->generatorPool.push_back(next);
        }
        return true;
    case BankSite:
        if (target<11 || target>=const_expanded_creature_bank_types ||
            const_creature_bank_traits[target].m_name.empty() || !usable(CREATURE_BANK,target) ||
            !conversionFits(c,p,CREATURE_BANK,target) || gpGame->creature_banks.size()>=4096)
            return false;
        {
            type_creature_bank next;
            data.creature_bank_info.index=gpGame->creature_banks.size();
            if (!replaceSite(c,p,CREATURE_BANK,target,data.extraInfo))
                return false;
            initialize_creature_bank(next,type_creature_bank_type(target));
            gpGame->creature_banks.push_back(next);
        }
        return true;
    case MillSite:
        data.set_windmill(EGameResource(1+e.draw[0]%5),3+e.draw[1]%4);
        return usable(WINDMILL,0) && conversionFits(c,p,WINDMILL,0) && replaceSite(c,p,WINDMILL,0,data.extraInfo);
    case FireSite:
        data.extraInfo=((4+e.draw[1]%3)<<4)|(e.draw[2]%6);
        return usable(CAMPFIRE,0) && replaceSite(c,p,CAMPFIRE,0,data.extraInfo);
    case HutSite: {
        int skill=e.draw[0]%27;
        if (skill>=eSecSkillNecromancy)
            ++skill;
        if (gpGame->m_ssDisabled[skill])
            return false;
        data.set_witch_skill(TSecondarySkill(skill));
        return usable(WITCH_HUT,0) && conversionFits(c,p,WITCH_HUT,0) && replaceSite(c,p,WITCH_HUT,0,data.extraInfo);
    }
    case BookSite:
        return usable(ARTIFACT,eArtifactSpellbook) && replaceSite(c,p,ARTIFACT,eArtifactSpellbook,0);
    case ChestSite: {
        int id=!r.count ? randomArtifact(ArtifactClassTreasure,false) : -1;
        if (id>=0) {
            data.treasure_info.is_artifact=1;
            data.treasure_info.artifact=TArtifact(id);
        } else
            data.treasure_info.gold_amount=(r.count>=2 && r.count<=4) ? r.count : 2;
        return usable(TREASURE_CHEST,0) && replaceSite(c,p,TREASURE_CHEST,0,data.extraInfo);
    }
    case GoldSite:
        return r.count>0 && usable(RESOURCE,GOLD) && replaceSite(c,p,RESOURCE,GOLD,r.count);
    case WildSite:
        if (!r.count || !unitAvailable(target) || !usable(MONSTER,target))
            return false;
        data.monster_info.qty=r.count;
        data.monster_info.disposition=target==eCreatureGhost ? 10 : e.mood;
        return replaceSite(c,p,MONSTER,target,data.extraInfo);
    case ItemSite:
        return target<kNumArtifactTypes && e.available[target] &&
            usable(ARTIFACT,target) && replaceSite(c,p,ARTIFACT,target,0);
    }
    return false;
}

static bool bankType(int kind)
{
    return kind==CREATURE_BANK || kind==DERELICT_SHIP || kind==DRAGON_CITY ||
           kind==SEPULCHER || kind==SHIPWRECK;
}

static bool candidate(const NewmapCell* c,const WorldPlanResult& options)
{
    if (!c->is_trigger || c->IsCustomized())
        return false;
    switch (c->type) {
    case ARTIFACT:
        return options.artifacts && unsigned(c->objectIndex)<kNumArtifacts &&
            !gpGame->reservedArtifactInfo[c->objectIndex] && !akArtifactTraits[c->objectIndex].m_disabled;
    case MONSTER:
        return (options.creatures || options.ghosts) && unitAvailable(c->objectIndex);
    case SPELL_SCROLL:
        return options.scrolls || handles(onSpellLoot);
    case DERELICT_SHIP:
    case DRAGON_CITY:
    case SHIPWRECK:
        return options.artifacts!=0;
    case CREATURE_BANK:
        return c->objectIndex<=6;
    case SEPULCHER:
    case SEA_CHEST:
        return options.banks || options.artifacts;
    default:
        if (!(options.banks || options.dwellings || options.elite))
            return false;
        switch (c->type) {
        case 14: case 23: case 28: case 39: case 55: case 64: case 78:
        case 96: case 97: case 106:
            return true;
        default: break;
        }
    }
    return false;
}

static int category(const NewmapCell* cell)
{
    return cell->type*8+(cell->type==CREATURE_BANK ? cell->objectIndex : 0);
}

static void convertSites(const WorldPlanResult& plan,WorldChange& e)
{
    std::vector<type_point> active;
    int remaining[ADVENTURE_OBJECT_TRAIT_COUNT*8]={0};
    for (int z=0; z<gpGame->GetNumMapLevels(); ++z)
        for (int y=0; y<MAP_HEIGHT; ++y)
            for (int x=0; x<MAP_WIDTH; ++x) {
                const NewmapCell* c=gpGame->worldMap.cell(x,y,z);
                if (candidate(c,plan)) {
                    ++remaining[category(c)];
                    active.push_back(type_point(x,y,z));
                }
            }

    for (int i=0; i<active.size(); ++i) {
        const type_point& p=active[i];
        NewmapCell* c=gpGame->get_cell(p);
        if (!candidate(c,plan))
            continue;
        e.object=c->type;
        e.subtype=c->objectIndex;
        e.surface=c->GroundSet;
        e.quality=e.object==ARTIFACT ? akArtifactTraits[e.subtype].m_class : 0;
        if (e.object==MONSTER) {
            e.tier=akCreatureTypeTraits[e.subtype].level;
            e.count=c->monster_info.qty;
            e.locked=c->monster_info.dont_grow;
            e.mood=c->monster_info.disposition;
        }
        if (e.object==SPELL_SCROLL) {
            int spell=c->extraInfo;
            e.level=unsigned(spell)<kNumSpells ? akSpellTraits[spell].m_level : 0;
        }
        arrange(e);
        WorldChangeResult r={0};
        memcpy(r.counters,e.counters,sizeof(e.counters));
        if (!emit(e,r))
            continue;
        bool last=--remaining[category(c)]==0;
        bool keep=last && e.object!=ARTIFACT && e.object!=MONSTER && e.object!=SPELL_SCROLL;
        bool changed=!keep && decorate(c,p,e,r);
        if (e.object==ARTIFACT && (changed || r.action==Keep))
            memcpy(e.counters,r.counters,sizeof(e.counters));
        if (!changed && r.banners && e.available[eArtifactWarlordsBanner] &&
            bankType(e.object) && c->creature_bank_info.index<gpGame->creature_banks.size()) {
            type_creature_bank& bank=c->get_creature_bank();
            for (int j=0; j<r.banners; ++j)
                bank.artifacts.push_back(eArtifactWarlordsBanner);
        }
    }
}

static void addTerrain(WorldChange& e)
{
    // Four offset patches on the surface, clipped to usable cells.
    //    . B . D
    //    A . C .
    if (MAP_WIDTH<4 || MAP_HEIGHT<4)
        return;
    const int offset[4]={0,-1,0,-1};
    e.object=0;
    for (int i=0; i<MAP_WIDTH/9; ++i) {
        int x=Random(0,MAP_WIDTH-4),y=Random(1,MAP_HEIGHT-4);
        const NewmapCell* c=gpGame->worldMap.cell(x,y,0);
        if (!c->Passable || c->is_trigger || c->IsBlocked)
            continue;
        e.surface=c->GroundSet;
        arrange(e);
        WorldChangeResult r={0};
        if (!emit(e,r) || r.action!=TerrainSite || !usable(r.target,0) ||
            (r.target!=21 && r.target!=46 && (r.target<222 || r.target>=ADVENTURE_OBJECT_TRAIT_COUNT)))
            continue;
        for (int j=0; j<(r.scattered ? 4 : 1); ++j) {
            const NewmapCell* part=gpGame->worldMap.cell(x+j,y+offset[j],0);
            if (!part->is_trigger && !part->IsBlocked && part->Passable &&
                (part->GroundSet==eTerrainWater)==(e.surface==eTerrainWater))
                gpGame->InsertObject(x+j,y+offset[j],0,TAdventureObjectType(r.target),0,0);
        }
    }
}

void convertWorld(bool ask)
{
    if (!handles(onWorldPlan))
        return;
    WorldPlan request={unitAvailable(eCreatureDracolich),handles(onBattleExperience),handles(onCommanderRules)};
    WorldPlanResult plan={0};
    if (!emit(request,plan))
        return;
    if (plan.announce && ask)
        NormalDialog("WoGification will now update the adventure map.",NORMAL_DIALOG_DEFAULT,
                     -1,-1,-1,0,-1,0,-1,0,-1,0);
    WorldChange e={0};
    e.width=MAP_WIDTH;
    e.trained=request.trained;
    e.commanders=request.commanders || handles(onGearRoll);
    for (int id=141; id<kNumArtifactTypes; ++id) {
        const TArtifactTraits& t=akArtifactTraits[id];
        e.available[id]=t.m_name && *t.m_name && !t.m_disabled && usable(ARTIFACT,id);
    }
    e.counters[0]=Random(0,5);
    e.counters[1]=Random(0,5);
    e.counters[2]=Random(0,7);
    e.counters[3]=Random(0,9);
    e.counters[4]=Random(0,3);
    convertSites(plan,e);
    if (plan.terrain)
        addTerrain(e);
    if (plan.announce && ask)
        NormalDialog("WoGification is complete.",NORMAL_DIALOG_DEFAULT,
                     -1,-1,-1,0,-1,0,-1,0,-1,0);
}

} // namespace Era
