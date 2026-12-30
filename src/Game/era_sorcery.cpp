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
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "textresource.h"
#include "era.h"
#include "era_creatures.h"
#include "era_sorcery.h"
#include "era_actor.h"
#include "era_buttons.h"
#include "era_dialog.h"
#include "era_visits.h"
#include "era_landmarks.h"
#include "era_abyss.h"
#include "era_sites.h"
#include "era_achievements.h"
#include "era_options.h"
#include "advmgr.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "bridge.h"
#include "state.h"

#include <limits.h>
#include <string.h>

namespace Era {

int pileSize(const NewmapCell* c)
{
    const int bars = cachedMithril(c);
    if (bars)
        return bars;
    if (c->type == CAMPFIRE)
        return c->GetCampfireSize();
    return c->IsCustomized() ? c->custom_resource_info.qty : c->extraInfo;
}

void setPile(NewmapCell* c, int amount)
{
    // ERM FR:B and AR:V change the same quantity that the hero picks
    // up and EraseObj records. Keep Mithril's separate award in sync.
    if (c->type == CAMPFIRE)
        c->extraInfo = (amount << 4) | (c->extraInfo & 15);
    else if (c->IsCustomized()) {
        amount = min(amount, (1 << 19) - 1);
        c->custom_resource_info.qty = amount;
    } else
        c->extraInfo = amount;
    if (cachedMithril(c))
        store(MithrilCache, c->object_type_index, amount);
}

static void guards(AdventureLook& e, NewmapCell* c)
{
    if (!c->IsCustomized() || unsigned(c->get_custom_index())>=gpGame->worldMap.CustomTreasureList.size())
        return;
    TreasureData& treasure=gpGame->worldMap.CustomTreasureList[c->get_custom_index()];
    if (!treasure.HasCustomGuardians)
        return;
    armyGroup& defenders=treasure.Guardians;
    bool guarded=false;
    for (int i=0; i<7; ++i) {
        int unit=defenders.armies[i],n=defenders.numTroops[i];
        if (!unitAvailable(unit) || n<=0)
            continue;
        SiteDefender& stack=e.guards[i];
        stack.unit=unit;
        stack.count=n;
        strncpy(stack.name,GetArmyName(TCreatureType(unit),n),sizeof stack.name-1);
        guarded=true;
    }
    if (guarded)
        strncpy(e.guarded,(*GameText)[GENERAL_TEXT_ARMY_HELP_PREFIX],sizeof(e.guarded)-1);
}

enum {
    AwardNone = AdventureLookAwardNone, AwardPrimary = AdventureLookAwardPrimary,
    AwardSkill = AdventureLookAwardSkill, AwardSpell = AdventureLookAwardSpell,
    AwardResource = AdventureLookAwardResource, AwardArtifact = AdventureLookAwardArtifact
};

static void holds(AdventureLook& e, int award, int id, int amount)
{
    e.award = award;
    e.item = id;
    e.amount = amount;
    if (award == AwardArtifact && unsigned(id) < kNumArtifactTypes)
        e.rarity = akArtifactTraits[id].m_class;
    if (award == AwardSpell && unsigned(id) < kNumSpells && akSpellTraits[id].m_name)
        strncpy(e.label, akSpellTraits[id].m_name, sizeof(e.label)-1);
}

// Read only the union member selected by the object.
static void look(const hero* h, NewmapCell* c, const type_point& point, AdventureLook& e)
{
    const int id=c->extraInfo;
    const int bars=read(MithrilCache,c->object_type_index);
    e.amount=0;
    e.available=false;
    int amount;
    switch (c->type) {
    case ARTIFACT:
        holds(e, AwardArtifact, c->GetArtifactIndex(), 1);
        if (unsigned(e.item) < kNumArtifactTypes && akArtifactTraits[e.item].m_description)
            strncpy(e.text, akArtifactTraits[e.item].m_description, sizeof(e.text)-1);
        guards(e, c);
        break;
    case SPELL_SCROLL:
        holds(e, AwardSpell, c->IsCustomized() ? c->custom_spell_scroll_info.spell : id, 1);
        strncpy(e.text, akArtifactTraits[eArtifactSpellScroll].m_name, sizeof(e.text)-1);
        guards(e, c);
        break;
    case RESOURCE:
        amount=cachedMithril(c);
        if (amount)
            holds(e, AwardResource, 7, amount);
        else
            holds(e, AwardResource, c->objectIndex, c->IsCustomized() ? c->custom_resource_info.qty : id);
        guards(e, c);
        break;
    case TREASURE_CHEST:
        // The chests of rules say themselves what is in them.
        if (c->objectIndex)
            break;
        if (c->TreasureIsArtifact())
            holds(e, AwardArtifact, c->GetTreasureArtifact(), 1);
        else
            holds(e, AwardResource, GOLD, c->GetTreasureSize());
        break;
    case SCHOLAR:
        if (c->GetScholarAward()==const_scholar_primary_skill)
            holds(e, AwardPrimary, c->GetScholarPrimarySkill(), 1);
        else if (c->GetScholarAward()==const_scholar_secondary_skill) {
            holds(e, AwardSkill, c->GetScholarSecondarySkill(), 1);
            if (unsigned(e.item) < kNumSecSkills)
                e.rank = h->SSLevel[e.item];
        } else
            holds(e, AwardSpell, c->GetScholarSpell(), 1);
        break;
    case CAMPFIRE:
        holds(e, AwardResource, bars ? 7 : c->GetCampfireResource(), bars ? bars : c->GetCampfireSize());
        break;
    case PYRAMID:
        if (c->objectIndex)
            break;
        holds(e, AwardSpell, c->get_pyramid_spell(), 1);
        e.known = unsigned(e.item) < kNumSpells && h->is_in_spellbook(SpellID(e.item));
        if (!c->pyramid_is_guarded())
            e.award = AwardNone;
        break;
    case SHIPWRECK_SURVIVOR: holds(e, AwardArtifact, id, 1); break;
    case FLOTSAM: e.amount = id; break;
    case SEA_CHEST:
        if (c->GetSeaChestReward()==const_sea_chest_artifact)
            holds(e, AwardArtifact, c->GetSeaChestArtifact(), 1);
        else if (c->GetSeaChestReward()==const_sea_chest_gold)
            holds(e, AwardResource, GOLD, 0);
        break;
    case SIGN:
    case OCEAN_BOTTLE:
        if (unsigned(id)<gpGame->signPool.size() && gpGame->signPool[id].hasText)
            strncpy(e.text, gpGame->signPool[id].signText.c_str(), sizeof(e.text)-1);
        break;
    case WAGON:
        if (!c->WagonIsFull())
            break;
        if (c->WagonHasArtifact())
            holds(e, AwardArtifact, c->GetWagonArtifact(), 1);
        else
            holds(e, AwardResource, c->GetWagonResource(), c->GetWagonAmount());
        break;
    case DEAD_GUY:
        if (c->SkeletonHasTreasure())
            holds(e, AwardArtifact, c->GetSkeletonArtifact(), 1);
        break;
    case LEAN_TO: holds(e, AwardResource, c->GetLeanToResource(), c->GetLeanToAmount()); break;
    case WARRIOR_TOMB:
        if (c->tomb_is_full())
            holds(e, AwardArtifact, c->get_tomb_artifact(), 1);
        break;
    case TRAINING_GROUNDS:
        e.item = RES_EXPERIENCE;
        e.amount = int(h->GetExperienceBonusFactor()*adventureExperience(*h,*c,point,e.human != 0));
        break;
    case POWER_SCHOOL:
        e.item = RES_PRIMARY_SKILL_POWER;
        e.amount = unsigned(id)<32 && !(h->PowerSchoolFlags & (1UL<<id));
        break;
    case GARDEN_OF_REVELATION:
        e.item = RES_PRIMARY_SKILL_KNOWLEDGE;
        e.amount = unsigned(id)<32 && !(h->GardenOfRevelationFlags & (1UL<<id));
        break;
    case MYSTICAL_GARDEN:
        e.item = c->GetGardenResource();
        e.available = c->GardenIsFull();
        break;
    case WINDMILL:
        e.item = c->get_windmill_resource();
        e.amount = c->get_windmill_amount();
        break;
    case WATER_WHEEL:
        e.item = GOLD;
        e.amount = c->get_wheel_gold();
        break;
    case Warehouse:
        if (plugins()) {
            e.item = warehouseKind(c);
            e.amount = warehouseStock(c);
        }
        break;
    default: break;
    }
    e.owner = -1;
    if (c->type==Warehouse)
        e.owner = e.flagged ? harvestOwner(c) : -1;
    if (c->type==MYSTICAL_GARDEN || c->type==WATER_WHEEL || c->type==WINDMILL) {
        if (bars) {
            e.item = 7;
            e.amount = bars;
        }
        e.owner = harvestOwner(c);
    }
}

static bool knowsObject(int object)
{
    switch (object) {
    case SHRINE1: case SHRINE2: case SHRINE3: case WITCH_HUT: case TREE_OF_KNOWLEDGE:
    case CREATURE_BANK: case DRAGON_CITY: case DERELICT_SHIP: case SHIPWRECK:
    case SEPULCHER: case UNIVERSITY:
        return true;
    default:
        return false;
    }
}

static bool remoteSite(int object)
{
    switch (object) {
    case TRAINING_GROUNDS: case POWER_SCHOOL: case GARDEN_OF_REVELATION:
    case MYSTICAL_GARDEN: case WATER_WHEEL: case WINDMILL:
        return true;
    case Warehouse:
        return plugins();
    default:
        return false;
    }
}

static bool validLook(const AdventureLook& e,const AdventureLookResult& r)
{
    if (r.seen && e.object!=MYSTICAL_GARDEN)
        return false;
    if (r.action==AdventureLookResultActionReveal && !e.canReveal)
        return false;
    if (r.action==AdventureLookResultActionVisit && !e.canVisit)
        return false;
    if (r.movement && (e.human || r.action!=AdventureLookResultActionVisit))
        return false;
    if (r.radius && (r.action!=AdventureLookResultActionVisit || !e.flagged))
        return false;
    const bool dialog=e.human && (r.action==AdventureLookResultActionInspect || r.action==AdventureLookResultActionVisit);
    if ((!e.human && r.action==AdventureLookResultActionInspect) || dialog!=(r.prompt[0]!=0))
        return false;
    for (int i=0;i<2;++i) {
        const Picture& icon=r.pictures[i];
        if (icon.kind<0)
            continue;
        if (!dialog || (icon.kind!=RES_SMALL_GOLD && !validDialogPicture(icon.kind,icon.id)))
            return false;
    }
    return true;
}

static bool visibleTo(int owner,const type_point& point)
{
    return (*GetMapExtraPtr(point.x,point.y,point.z)&(1<<owner))!=0;
}

static bool requestLook(const AdventureLook& e,AdventureLookResult& r)
{
    Listener who;
    for (bool more=firstListener(onAdventureLook,who);more;more=nextListener(who)) {
        AdventureLookResult proposal={0};
        proposal.pictures[0].kind=proposal.pictures[1].kind=-1;
        if (!emitOne(who,e,proposal))
            continue;
        if (!validLook(e,proposal)) {
            rejectRequest(who,"invalid request for an adventure object");
            continue;
        }
        if (!proposal.action && !proposal.seen)
            continue;
        r=proposal;
        return true;
    }
    return false;
}

// The question for a person, or a quiet visit of the computer.
bool inspectAdventure(hero* h,type_point point,bool human)
{
    if (!handles(onAdventureLook) || !h || unsigned(h->id)>=kNumHeroes ||
        unsigned(h->playerOwner)>=kNumPlayers || !point.is_valid() || point.z!=h->mapZ)
        return false;
    if (human && point.x==h->mapX && point.y==h->mapY)
        return false;
    NewfullMap& map=gpGame->worldMap;
    NewmapCell* c=map.cell(point.x,point.y,point.z);
    const int object=c->object_type_index;
    if (!c->is_trigger && unsigned(object)<map.Objects.size()) {
        point=map.Objects[object].get_trigger();
        if (!point.is_valid() || point.z!=h->mapZ)
            return false;
        c=map.cell(point.x,point.y,point.z);
    }
    if (!c->is_trigger || object!=c->object_type_index || !visibleTo(h->playerOwner,point))
        return false;
    const int x=h->mapX,y=h->mapY;
    const int dx=x-point.x,dy=y-point.y;
    AdventureLook e={0};
    e.object=c->type;
    e.subtype=c->objectIndex;
    e.player=h->playerOwner;
    e.hero=h->id;
    e.level=h->Level;
    for (int i=0; i<kNumSecSkills; ++i)
        e.skills[i]=h->SSLevel[i];
    e.canReveal=knowsObject(c->type);
    e.canVisit=remoteSite(c->type);
    e.sameLevel=true;
    e.distanceSquared=dx*dx+dy*dy;
    e.visible=true;
    e.human=human;
    e.flagged=flaggedSite(c->type);
    e.x=point.x;
    e.y=point.y;
    e.z=point.z;
    const char* name=plugins() ? abyssName(c->type,c->objectIndex) : NULL;
    if (!name && unsigned(c->type)<ADVENTURE_OBJECT_TRAIT_COUNT)
        name=gQuickViewText[c->type];
    if (name)
        strncpy(e.name,name,sizeof(e.name)-1);
    look(h,c,point,e);
    AdventureLookResult r={0};
    if (!requestLook(e,r))
        return false;
    if (r.seen && unsigned(c->GetItemId())<32)
        gpGame->player[e.player].MysticalGardenFlags|=1UL<<c->GetItemId();
    if (r.action==AdventureLookResultActionReveal) {
        c->SetCellVisited(e.player);
        // The game's own right click tells the rest.
        return false;
    }
    if (!r.action)
        return false;
    const MemoryActor actor=MemoryActor::forHero(e.hero,e.player);
    if (human) {
        NormalDialog(r.prompt,r.action==AdventureLookResultActionVisit ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_POPUP,-1,-1,
                     r.pictures[0].kind,r.pictures[0].id,r.pictures[1].kind,r.pictures[1].id,-1,0,-1,0);
        if (r.action!=AdventureLookResultActionVisit || gpWindowManager->dialogReturn!=DIALOG_RETURN_ACCEPT || !actor.current() ||
            !gpCurPlayer || gpGame->GetCurrHeroId()!=e.hero || giCurPlayer!=e.player)
            return true;
        h=gpGame->GetHero(THeroID(e.hero));
        if (h->Level!=e.level ||
            h->mapX!=x || h->mapY!=y || h->mapZ!=point.z || !visibleTo(e.player,point))
            return true;
        for (int skill=0; skill<kNumSecSkills; ++skill)
            if (h->SSLevel[skill]!=e.skills[skill])
                return true;
        c=gpGame->worldMap.cell(point.x,point.y,point.z);
        if (!c->is_trigger || c->object_type_index!=object || c->type!=e.object || c->objectIndex!=e.subtype ||
            !remoteSite(c->type))
            return true;
        AdventureLook fresh=e;
        look(h,c,point,fresh);
        if (fresh.owner!=e.owner || fresh.amount!=e.amount || fresh.item!=e.item || fresh.available!=e.available ||
            flaggedSite(c->type)!=bool(e.flagged))
            return true;
        gpAdvManager->DoEvent(c,point);
    } else {
        if (!actor.current() || h!=gpGame->GetHero(THeroID(e.hero)) || h->currMobility>INT_MAX-r.movement)
            return false;
        h->currMobility+=r.movement;
        gpAdvManager->DoAIEvent(c,h,point);
    }
    if (r.radius && actor.current()) {
        c=gpGame->worldMap.cell(point.x,point.y,point.z);
        if (c->object_type_index==object && c->type==e.object && flaggedSite(c->type))
            gpGame->SetVisibility(point.x,point.y,point.z,e.player,r.radius,false);
    }
    return true;
}
}
