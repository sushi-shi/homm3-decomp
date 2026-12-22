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
#include "era_career.h"
#include "era_creatures.h"
#include "era_sorcery.h"
#include "era_landmarks.h"
#include "era_achievements.h"
#include "advmgr.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

int enrich(const hero* h,int type,int amount)
{
    if (handles(onEstatePile) && h && amount>=0 && unsigned(type)<8 && h->SSLevel[eSecSkillEstates]) {
        const THeroSpecificAbility& a=akHeroSpecificAbilities[h->id];
        EstatePile e={skillRank(h,eSecSkillEstates),h->Level,type,amount,
            a.m_type==eHeroAbilitySecondarySkill && a.m_subject==eSecSkillEstates};
        EstatePileResult r={amount};
        if (emit(e,r))
            amount=r.amount;
    }
    if (!handles(onEnrichPickup) || !h || amount<0 || !h->SSLevel[eSecSkillSorcery])
        return amount;
    EnrichPickup e={h->Level,h->SSLevel[eSecSkillSorcery],type,amount};
    EnrichPickupResult r={0};
    return emit(e,r) && r.extra<=INT_MAX-amount ? amount+r.extra : amount;
}

static const char* item(int id)
{
    return unsigned(id)<kNumArtifactTypes && akArtifactTraits[id].m_name ?
        akArtifactTraits[id].m_name : "Empty";
}

static const char* spell(int id)
{
    return unsigned(id)<kNumSpells && akSpellTraits[id].m_name ? akSpellTraits[id].m_name : "Empty";
}

static const char* resource(int id)
{
    return id==7 ? "Mithril" : unsigned(id)<7 ? gResourceNames[id] : "";
}

static void guards(char* text, NewmapCell* c)
{
    if (!c->IsCustomized() || unsigned(c->get_custom_index())>=gpGame->worldMap.CustomTreasureList.size())
        return;
    TreasureData& treasure=gpGame->worldMap.CustomTreasureList[c->get_custom_index()];
    if (!treasure.HasCustomGuardians)
        return;
    armyGroup& defenders=treasure.Guardians;
    for (int i=0; i<7; ++i) {
        int unit=defenders.armies[i],n=defenders.numTroops[i];
        if (unitAvailable(unit) && n>0 && strlen(text)<480)
            sprintf(text+strlen(text),"\n%d %.80s",n,GetArmyName(TCreatureType(unit),n));
    }
}

// Read only the union member selected by the object. Preserve the normal
// right-click panel for a visit flag (shrine, hut, bank or university).
static bool describe(hero* h, NewmapCell* c, char* text)
{
    int kind=c->type;
    int amount=0,goods=-1;
    const char* name=NULL;
    switch (kind) {
    case ARTIFACT:
        name=item(c->GetArtifactIndex());
        break;
    case SPELL_SCROLL:
        name=spell(c->IsCustomized() ? c->custom_spell_scroll_info.spell : c->extraInfo);
        break;
    case RESOURCE:
        amount=cachedMithril(c);
        if (amount)
            goods=7;
        else {
            goods=c->objectIndex;
            amount=c->IsCustomized() ? c->custom_resource_info.qty : c->extraInfo;
            if (goods==GOLD)
                amount*=100;
        }
        amount=enrich(h,goods,amount);
        break;
    case TREASURE_CHEST:
        if (read(Coffer,c->object_type_index))
            return false;
        if (c->TreasureIsArtifact())
            name=item(c->GetTreasureArtifact());
        else {
            goods=GOLD;
            amount=treasure(h,c->GetTreasureSize());
        }
        break;
    case SCHOLAR:
        if (c->GetScholarAward()==const_scholar_primary_skill) {
            static const char* skills[]={"Attack","Defense","Spell Power","Knowledge"};
            if (unsigned(c->GetScholarPrimarySkill())<4)
                name=skills[c->GetScholarPrimarySkill()];
        } else if (c->GetScholarAward()==const_scholar_secondary_skill) {
            if (unsigned(c->GetScholarSecondarySkill())<kNumSecSkills)
                name=akSSkillTraits[c->GetScholarSecondarySkill()].m_name;
        } else
            name=spell(c->GetScholarSpell());
        break;
    case CAMPFIRE:
        sprintf(text,"%d %.64s and %d gold",c->GetCampfireSize(),resource(c->GetCampfireResource()),c->GetCampfireSize()*100);
        return true;
    case PYRAMID:
        if (c->objectIndex)
            return false;
        name=c->pyramid_is_guarded() ? spell(c->get_pyramid_spell()) : "Empty";
        break;
    case SHIPWRECK_SURVIVOR: name=item(c->extraInfo); break;
    case FLOTSAM:
        name=c->extraInfo==3 ? "10 wood and 500 gold" : c->extraInfo==2 ? "5 wood and 200 gold" :
             c->extraInfo==1 ? "5 wood" : "Empty";
        break;
    case SEA_CHEST:
        if (c->GetSeaChestReward()==const_sea_chest_artifact) {
            sprintf(text,"1000 gold and %.128s",item(c->GetSeaChestArtifact()));
            return true;
        }
        name=c->GetSeaChestReward()==const_sea_chest_gold ? "1500 gold" : "Empty";
        break;
    case SIGN:
    case OCEAN_BOTTLE:
        if (unsigned(c->extraInfo)<gpGame->signPool.size() && gpGame->signPool[c->extraInfo].hasText)
            name=gpGame->signPool[c->extraInfo].signText.c_str();
        break;
    case WAGON:
        if (!c->WagonIsFull())
            name="Empty";
        else if (c->WagonHasArtifact())
            name=item(c->GetWagonArtifact());
        else {
            goods=c->GetWagonResource();
            amount=c->GetWagonAmount();
        }
        break;
    case DEAD_GUY: name=c->SkeletonHasTreasure() ? item(c->GetSkeletonArtifact()) : "Empty"; break;
    case LEAN_TO:
        amount=c->GetLeanToAmount();
        goods=c->GetLeanToResource();
        break;
    case WARRIOR_TOMB: name=c->tomb_is_full() ? item(c->get_tomb_artifact()) : "Empty"; break;
    case TRAINING_GROUNDS:
        sprintf(text,"%d experience",int(h->GetExperienceBonusFactor()*learningStone(h->Level)));
        return true;
    case POWER_SCHOOL: name="+1 Spell Power"; break;
    case GARDEN_OF_REVELATION: name="+1 Knowledge"; break;
    case MYSTICAL_GARDEN:
        goods=c->GetGardenResource();
        amount=c->GardenIsFull() ? (goods==GOLD ? 500 : 5) : 0;
        break;
    case WINDMILL:
        goods=c->get_windmill_resource();
        amount=c->get_windmill_amount();
        break;
    case WATER_WHEEL:
        goods=GOLD;
        amount=c->get_wheel_gold();
        break;
    default: return false;
    }
    if (kind==MYSTICAL_GARDEN || kind==WATER_WHEEL || kind==WINDMILL) {
        int bars=read(MithrilCache,c->object_type_index);
        if (bars) {
            amount=bars;
            goods=7;
        }
    }
    if (name)
        sprintf(text,"%.405s",name);
    else if (goods>=0 && amount>0)
        sprintf(text,"%d %.80s",amount,resource(goods));
    else
        return false;
    if (kind==RESOURCE || kind==ARTIFACT || kind==SPELL_SCROLL)
        guards(text,c);
    return true;
}

bool scry(hero* h,type_point point,bool ask)
{
    if (!handles(onScry) || !h || !h->SSLevel[eSecSkillSorcery] ||
        unsigned(h->playerOwner)>=8 || !point.is_valid())
        return false;
    NewfullMap& map=gpGame->worldMap;
    NewmapCell* c=map.cell(point.x,point.y,point.z);
    if (!c->is_trigger && unsigned(c->object_type_index)<map.Objects.size()) {
        point=map.Objects[c->object_type_index].get_trigger();
        if (!point.is_valid())
            return false;
        c=map.cell(point.x,point.y,point.z);
    }
    if (!c->is_trigger)
        return false;
    int dx=h->mapX-point.x,dy=h->mapY-point.y;
    Scry e={c->type,h->Level,h->SSLevel[eSecSkillSorcery],h->mapZ==point.z,dx*dx+dy*dy,
            (*GetMapExtraPtr(point.x,point.y,point.z)&(1<<h->playerOwner))!=0};
    int id=c->extraInfo;
    switch (c->type) {
    case TRAINING_GROUNDS: e.ready=unsigned(id)<32 && !(h->TrainingGroundFlags & (1UL<<id)); break;
    case POWER_SCHOOL: e.ready=unsigned(id)<32 && !(h->PowerSchoolFlags & (1UL<<id)); break;
    case GARDEN_OF_REVELATION: e.ready=unsigned(id)<32 && !(h->GardenOfRevelationFlags & (1UL<<id)); break;
    case MYSTICAL_GARDEN:
    case WATER_WHEEL:
    case WINDMILL:
        e.ready=(c->type==MYSTICAL_GARDEN ? c->GardenIsFull() :
                 c->type==WATER_WHEEL ? c->get_wheel_gold()>0 : c->get_windmill_amount()>0)
                 || read(MithrilCache,c->object_type_index)>0;
        e.claimed=read(SiteOwner,c->object_type_index)==h->playerOwner+1;
        break;
    default: break;
    }
    ScryResult r={0};
    if (!emit(e,r) || !r.action || !e.sameLevel || !e.visible)
        return false;
    if (r.action==2) {
        switch (c->type) {
        case SHRINE1: case SHRINE2: case SHRINE3: case WITCH_HUT: case TREE_OF_KNOWLEDGE:
        case CREATURE_BANK: case DRAGON_CITY: case DERELICT_SHIP: case SHIPWRECK:
        case SEPULCHER: case UNIVERSITY: c->SetCellVisited(h->playerOwner); break;
        default: break;
        }
        return false;
    }
    if (!ask && r.action!=3)
        return false;
    char text[650];
    if (!describe(h,c,text))
        return false;
    if (r.action==3 && e.ready && !e.claimed && gpAdvManager) {
        if (ask) {
            if (gpGame->GetCurrHero()!=h)
                return false;
            strcat(text,"\n\nVisit from here using Sorcery?");
            NormalDialog(text,NORMAL_DIALOG_YESNO,-1,-1,-1,0,-1,0,-1,0,-1,0);
            if (gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT)
                gpAdvManager->DoEvent(c,point);
        } else {
            int before=h->currMobility;
            gpAdvManager->DoAIEvent(c,h,point);
            if (h->currMobility==before-1)
                h->currMobility=before;
        }
        return true;
    }
    if (ask)
        NormalDialog(text,NORMAL_DIALOG_POPUP,-1,-1,-1,0,-1,0,-1,0,-1,0);
    return ask;
}
}
