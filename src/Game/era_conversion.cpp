#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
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
#include "era_bank_rewards.h"
#include "era_creature_bank.h"
#include "era_dwelling_types.h"
#include "era_creatures.h"
#include "era_conversion.h"
#include "era_rule_sites.h"
#include "era_rule_host.h"
#include "era_dialog.h"
#include "era_options.h"
#include "era_landmarks.h"
#include "era_commanders.h"
#include "era_sites.h"
#include "era_gear.h"
#include "era_ranks.h"
#include "era_window.h"
#include "era_calendar.h"
#include "creature_bank.h"
#include "spelldefs.h"
#include "resourcemanager.h"
#include "seerhut.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>
#include <set>

namespace Era {

enum ScrollAction { KeepScroll, ChestScroll, ArtifactScroll, GoldScroll };

// The template of an object and its picture. WoG objects come from the WoG
// archive. Without it the old object stays, and the log names the new one.
static bool present(int kind, int subtype)
{
    const CObjectType* shape = hasTemplate(kind, subtype) ?
        gpGame->worldMap.get_type(TAdventureObjectType(kind), subtype) : NULL;
    return shape && (shape->m_mapTypeId >= 0 || ResourceManager::PointToSpriteResource(shape->ImageName.c_str()));
}

static bool usable(int kind, int subtype)
{
    if (present(kind, subtype))
        return true;
    static std::set<int> known;
    if (known.insert(kind * 256 + subtype).second) {
        char text[100];
        sprintf(text, "WoGification cannot place object %d/%d: its template or picture is missing", kind, subtype);
        report(text);
    }
    return false;
}

static NewmapCell* onMap(int x, int y, int z)
{
    return x < 0 || y < 0 || x >= MAP_WIDTH || y >= MAP_HEIGHT ? NULL : gpGame->worldMap.cell(x, y, z);
}

// Each caller checks the template against the live entrance before
// allocating a dwelling, bank or custom treasure record.
static void keepSetup(const NewmapCell& c)
{
    if (unsigned(c.object_type_index)<gpGame->worldMap.Objects.size())
        gpGame->worldMap.Objects[c.object_type_index].extraInfo=c.extraInfo;
}

static bool replacePickup(NewmapCell* old, const type_point& point, int kind, int subtype)
{
    type_point corner;
    if (!fitsSite(*old,point,kind,subtype,-1,corner) ||
        !placeSite(old, corner, kind, subtype, -1, 0, EraseAndPlace))
        return false;
    keepSetup(*gpGame->get_cell(point));
    return true;
}

static bool ofKind(const NewmapCell* c, int kind, int subtype)
{
    // A hero hides the object under it. The original could replace that one
    // and lose the hero.
    if (!c->is_trigger || c->type != kind || (subtype >= 0 && c->objectIndex != subtype))
        return false;
    // Older saves used the crystal subtype for a cached pile of Mithril.
    return kind != RESOURCE || subtype != CRYSTAL || !read(MithrilCache, c->object_type_index);
}

// Walk the map from its last square to its first.
class Backward {
public:
    Backward() : m_x(0), m_y(0), m_z(gpGame->GetNumMapLevels()) {}
    bool find(int kind, int subtype)
    {
        while (step())
            if (ofKind(gpGame->worldMap.cell(m_x, m_y, m_z), kind, subtype))
                return true;
        return false;
    }
    type_point point() const { return type_point(m_x, m_y, m_z); }
private:
    bool step()
    {
        if (--m_x >= 0)
            return true;
        m_x = MAP_WIDTH - 1;
        if (--m_y >= 0)
            return true;
        m_y = MAP_HEIGHT - 1;
        return --m_z >= 0;
    }
    int m_x, m_y, m_z;
};

static int countKind(int kind, int subtype)
{
    int count = 0;
    for (Backward at; at.find(kind, subtype);)
        ++count;
    return count;
}


// Bindings of add-ons can ask for places on a random map. Of every kind of
// source one stays, and so does every third. The generator with the added
// templates has already placed the sites itself.
void scatterSites()
{
    enum { Retained = 1, Limit = 2 };
    const Rules::Api* api = Rules::active();
    if (!api || !generatedMap() || handles(onGenerationRow))
        return;
    const int kind[Rules::Placements] = {SEPULCHER, MYSTICAL_GARDEN, CREATURE_BANK, SHRINE1,
                                  TRAINING_GROUNDS, WITCH_HUT, WINDMILL};
    const int subtype[Rules::Placements] = {0, 0, 1, -1, -1, -1, -1};
    for (int k = 0; k < Rules::Placements; ++k) {
        std::set<int> distinct;
        for (unsigned i = 0; i < api->triggerCount; ++i) {
            const Rules::Trigger& t = api->triggers[i];
            if ((t.scatter & (1u << k)) && present(PYRAMID, t.subtype))
                distinct.insert(t.subtype);
        }
        if (distinct.empty())
            continue;
        std::vector<int> choices;
        for (std::set<int>::const_iterator pos = distinct.begin(); pos != distinct.end(); ++pos)
            choices.push_back(*pos);
        // Rotate the first candidate after each successful placement.
        int left = countKind(kind[k], subtype[k]) - Retained;
        unsigned next = unsigned(lastSeed()) % choices.size();
        int changed = 0;
        for (Backward at; left > 0 && at.find(kind[k], subtype[k]); --left) {
            if (changed == Limit) {
                changed = 0;
                continue;
            }
            const type_point point = at.point();
            NewmapCell* cell = gpGame->get_cell(point);
            for (unsigned j = 0; j < choices.size(); ++j) {
                const unsigned pick = (next + j) % choices.size();
                type_point corner;
                if (cell->GroundSet!=eTerrainWater &&
                    fitsSite(*cell,point,PYRAMID,choices[pick],-1,corner,true) &&
                    placeSite(cell,corner,PYRAMID,choices[pick],-1,0)) {
                    next = (pick + 1) % choices.size();
                    ++changed;
                    break;
                }
            }
        }
    }
}

// A quest item, or a component of a requested combination, may have
// just one authored source. Neither replace it nor create a shortcut.
typedef std::bitset<kNumArtifactTypes> RequiredItems;

static void protect(RequiredItems& required, int id)
{
    if (unsigned(id)>=kNumArtifactTypes)
        return;
    required.set(id);
    const int recipe=akArtifactTraits[id].m_comboType;
    if (unsigned(recipe)<kNumCombinationArtifacts)
        required|=g_combinationArtifacts[recipe].m_components;
}

static RequiredItems requiredItems()
{
    RequiredItems required;
    const VictoryConditionStruct& win=gpGame->sMapHeader.m_victoryCondition;
    if (win.Type==eVCAquireArtifact || win.Type==eVCTransportArtifact)
        protect(required,win.ArtifactNum);
    const std::vector<type_quest*>& quests=gpGame->worldMap.m_quests;
    for (int i=0; i<quests.size(); ++i) {
        if (quests[i]->get_type()!=eQuestBringArtifacts)
            continue;
        const type_artifact_quest* quest=static_cast<const type_artifact_quest*>(quests[i]);
        for (int j=0; j<quest->m_artifacts.size(); ++j)
            protect(required,quest->m_artifacts[j]);
    }
    return required;
}

static void convertItems()
{
    WorldItems start = {0};
    for (Backward it;it.find(ARTIFACT,-1);) {
        const int id=gpGame->get_cell(it.point())->objectIndex;
        if (unsigned(id)<kNumArtifactTypes) ++start.copies[id];
        ++start.count;
    }
    WorldItemsResult first = {{0}};
    if (!start.count || !emit(start,first))
        return;
    const RequiredItems required=requiredItems();
    WorldItem e = {0};
    e.commanders = commandersEnabled() || handles(onGearRoll);
    for (int id=141; id<kNumArtifactTypes; ++id) {
        const TArtifactTraits& t=akArtifactTraits[id];
        e.available[id]=!required[id] && t.m_name && *t.m_name && !t.m_disabled &&
            !visitArtifactBan(id) && present(ARTIFACT,id);
    }
    int counters[8];
    memcpy(counters,first.counters,sizeof(counters));
    for (Backward at; at.find(ARTIFACT,-1);) {
        NewmapCell* c=gpGame->get_cell(at.point());
        e.id=c->objectIndex;
        if (unsigned(e.id)>=kNumArtifactTypes || required[e.id] || c->GetArtifactPrice()!=const_free_artifact)
            continue;
        e.quality=akArtifactTraits[e.id].m_class;
        e.custom=c->IsCustomized();
        e.banned=visitArtifactBan(e.id);
        WorldItemResult r={-1};
        memcpy(r.counters,counters,sizeof(counters));
        if (!emit(e,r))
            continue;
        if (r.id>=0) {
            if (r.id>=kNumArtifactTypes || !e.available[r.id] || !replacePickup(c,at.point(),ARTIFACT,r.id))
                continue;
            if (r.minor)
                makeMinor(r.id);
        }
        memcpy(counters,r.counters,sizeof(counters));
    }
}

static bool requiredStack(const type_point& point)
{
    const VictoryConditionStruct& win=gpGame->sMapHeader.m_victoryCondition;
    if (win.Type==eVCDefeatMonster && win.MonsterX==point.x && win.MonsterY==point.y && win.MonsterZ==point.z)
        return true;
    const std::vector<type_quest*>& quests=gpGame->worldMap.m_quests;
    for (int i=0; i<quests.size(); ++i)
        if (quests[i]->get_type()==eQuestDefeatMonster &&
            static_cast<const type_monster_quest*>(quests[i])->m_position==point)
            return true;
    return read(MonsterLoot,tile(point))!=0;
}

static void convertStacks(bool interactive)
{
    bool replaced = false;
    WorldStack e = {0};
    e.width = MAP_WIDTH;
    for (Backward at; at.find(MONSTER, -1);) {
        NewmapCell* c = gpGame->get_cell(at.point());
        e.unit = c->objectIndex;
        if (!unitAvailable(e.unit) || c->monster_info.never_flee || requiredStack(at.point()))
            continue;
        e.tier = akCreatureTypeTraits[e.unit].level;
        e.count = c->monster_info.qty;
        e.custom = c->IsCustomized();
        e.locked = c->monster_info.dont_grow;
        e.mood = monsterMood(*c);
        WorldStackResult r = {-1};
        if (!emit(e,r) || !unitAvailable(r.unit) || r.count<1 || r.count>4095 ||
            !replacePickup(c,at.point(),MONSTER,r.unit))
            continue;
        replaced = true;
        c->monster_info.qty = r.count;
        c->monster_info.disposition = r.mood;
        c->monster_info.never_flee = r.stationary;
        c->monster_info.dont_grow = r.locked;
        keepSetup(*c);
    }
    // UN:I for monsters updates the guard radius and redraws the map
    // (0x713D68, common.cpp:2567). No window opens between replacements.
    // The following terrain pass stays off screen until the next draw.
    if (!replaced)
        return;
    gpGame->SetupAdjacentMons();
    if (interactive && gpAdvManager && gpAdvManager->advWindow && gpWindowManager &&
        gpWindowManager->TopWindow() == gpAdvManager->advWindow)
        gpAdvManager->CompleteDraw(false);
    refreshQuests();
}

// Four offset patches on the surface. The two large grounds need one.
//     . B . D
//     A . C .
static bool openGround(const CObjectType& shape, int x, int y, bool water)
{
    for (int dx=0; dx<shape.Width; ++dx)
        for (int dy=0; dy<shape.Height; ++dy) {
            const unsigned bit=CObjectType::_getBitPos(dx,dy);
            if (!shape.PassableMask[bit] || shape.TriggerMask[bit])
                return false;
            if (!shape.PlacementMask[bit] && (dx || dy))
                continue;
            const NewmapCell* c=onMap(x-dx,y-dy,0);
            if (!c || c->IsBlocked || c->is_trigger || c->type==EVENT || c->type==HERO ||
                c->type==BOAT || (c->GroundSet==eTerrainWater)!=water)
                return false;
        }
    return true;
}

static void addTerrain(int count)
{
    TerrainPatch e = {MAP_WIDTH};
    for (int i=0; i<count; ++i) {
        TerrainPatchResult r={0};
        if (!emit(e,r))
            return;
        const NewmapCell* c=onMap(r.x,r.y,0);
        if (!c)
            continue;
        const bool water=c->GroundSet==eTerrainWater;
        const TAdventureObjectType kind=TAdventureObjectType(water ? r.water : r.land);
        if (!usable(kind,0))
            continue;
        const CObjectType& shape=*gpGame->worldMap.get_type(kind,0);
        const int patches=r.single && !water ? 1 : 4;
        for (int j=0; j<patches; ++j)
            if (openGround(shape,r.x+j,r.y-j%2,water))
                gpGame->InsertObject(r.x+j,r.y-j%2,0,kind,0,0);
    }
}

static void addBanners()
{
    if (akArtifactTraits[eArtifactWarlordsBanner].m_disabled || visitArtifactBan(eArtifactWarlordsBanner))
        return;
    static const int kinds[5] = {CREATURE_BANK, DERELICT_SHIP, DRAGON_CITY, SEPULCHER, SHIPWRECK};
    for (int i = 0; i < 5; ++i)
        for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
            for (int y = 0; y < MAP_HEIGHT; ++y)
                for (int x = 0; x < MAP_WIDTH; ++x) {
                    NewmapCell* c = gpGame->worldMap.cell(x, y, z);
                    if (!ofKind(c,kinds[i],-1) || c->creature_bank_info.empty ||
                        c->creature_bank_info.index>=gpGame->creature_banks.size())
                        continue;
                    BankBanner e = {kinds[i]};
                    BankBannerResult r = {0};
                    if (!emit(e, r))
                        return;
                    for (int j = 0; j < r.banners; ++j)
                        c->get_creature_bank().artifacts.push_back(eArtifactWarlordsBanner);
                }
}

static void replaceScrolls()
{
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                NewmapCell* c = gpGame->worldMap.cell(x, y, z);
                if (!ofKind(c, SPELL_SCROLL, -1))
                    continue;
                // Spell scroll templates all have subtype zero. The spell
                // lives in the setup word, alongside any custom treasure.
                const bool missing = c->IsCustomized() &&
                    unsigned(c->get_custom_index()) >= gpGame->worldMap.CustomTreasureList.size();
                const int spell = c->IsCustomized() ? c->custom_spell_scroll_info.spell : int(c->extraInfo);
                const bool known = !missing && unsigned(spell) < kNumSpells;
                WorldScroll e = {known ? spell : eSpellNone, known ? akSpellTraits[spell].m_level : 0,
                                 !plainPickup(*c)};
                WorldScrollResult r = {0};
                if (!emit(e, r) || r.action == KeepScroll)
                    continue;
                type_point p(x, y, z);
                if (r.action == GoldScroll) {
                    if (!replacePickup(c,p,RESOURCE,GOLD))
                        continue;
                    c->custom_resource_info.qty=r.amount;
                } else {
                    if (!replacePickup(c,p,TREASURE_CHEST,0))
                        continue;
                    const int item=r.action==ArtifactScroll ? randomArtifact(ArtifactClassTreasure) : -1;
                    c->treasure_info.is_artifact=item>=0;
                    if (item>=0)
                        c->treasure_info.artifact=TArtifact(item);
                    else
                        c->treasure_info.gold_amount=r.amount;
                }
                keepSetup(*c);
            }
}

void convertWorld()
{
    WorldPlan e = {handles(onBattleExperience),generatedMap(),MAP_WIDTH};
    WorldPlanResult plan = {0};
    if (!emit(e, plan))
        return;
    if (plan.artifacts)
        convertItems();
    if (plan.monsters)
        convertStacks(true);
    if (plan.patches)
        addTerrain(plan.patches);
    if (plan.banners)
        addBanners();
    if (plan.scrolls)
        replaceScrolls();
}

} // namespace Era
