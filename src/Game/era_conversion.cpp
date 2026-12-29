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

enum Footprint { Single, Left, Right, Both, Dreams, Academy };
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

// Ground beyond the edge counts as red, water never does.
static bool red(const type_point& p, int dx, int dy)
{
    const NewmapCell* c = onMap(p.x + dx, p.y + dy, p.z);
    return !c || (c->IsBlocked && c->GroundSet != eTerrainWater);
}

static bool sailable(int x, int y, int z)
{
    const NewmapCell* c = onMap(x, y, z);
    return c && c->GroundSet == eTerrainWater && !c->IsBlocked;
}

// A ship can take a Sea Chest E from any side, but a Lost Bottle only from
// the sides and below. If water above E leads to the chest, one side must be
// open, and that side must connect to the row above.
//
//     0 1 2
//     L E R
static bool bottleFits(const type_point& p)
{
    if (gpGame->get_cell(p)->GroundSet != eTerrainWater)
        return false;
    if (!p.y)
        return true;
    bool above[3];
    int i;
    for (i = 0; i < 3; ++i)
        above[i] = sailable(p.x + i - 1, p.y - 1, p.z);
    if (!above[0] && !above[1] && !above[2])
        return true;
    for (i = 0; i < 3; i += 2)
        if (sailable(p.x + i - 1, p.y, p.z) && (above[1] || above[i]))
            return true;
    return false;
}

// Squares that must be red behind the entrance E. The Junk Merchant (wall 2)
// needs J instead.
//
//   single     left      right      both
//     #        # #        # #      # # #
//     E          E        E          E      J . E
static bool suits(const type_point& p, int source, const ConversionSite& site)
{
    int ground = gpGame->get_cell(p)->GroundSet;
    if (site.terrain >= 0 && site.terrain != ground)
        return false;
    if (source == DRAGON_CITY && ground == eTerrainWater)
        return false;
    if (source == SEA_CHEST && !bottleFits(p))
        return false;
    if (site.wall == 2)
        return red(p, -2, 0);
    if (!site.wall)
        return true;
    if (!red(p, 0, -1))
        return false;
    bool left = site.footprint == Left || site.footprint == Both;
    bool right = site.footprint == Right || site.footprint == Both;
    return (!left || red(p, -1, -1)) && (!right || red(p, 1, -1));
}

// Each caller checks the template against the live entrance before
// allocating a dwelling, bank or custom treasure record.
static void keepSetup(const NewmapCell& c)
{
    if (unsigned(c.object_type_index)<gpGame->worldMap.Objects.size())
        gpGame->worldMap.Objects[c.object_type_index].extraInfo=c.extraInfo;
}

static int witchLessons(const ConversionSite& site,int* skills)
{
    int count=0;
    for (int id=0; id<kNumSecSkills; ++id)
        if (!site.excluded[id] && !gpGame->m_ssDisabled[id])
            skills[count++]=id;
    return count;
}

static bool build(NewmapCell* old, const type_point& corner, int kind, int subtype, int terrain,
                  const ConversionSite* site=NULL)
{
    const type_point gate = siteEntrance(corner, kind, subtype, terrain);
    int skills[kNumSecSkills];
    const int lessons=kind==WITCH_HUT && site ? witchLessons(*site,skills) : 0;
    if (!gate.is_valid() || (kind==WITCH_HUT && !lessons))
        return false;
    if ((kind==WINDMILL || kind==CAMPFIRE) &&
        (!site || site->firstResource>site->lastResource || site->low>site->high || !site->low))
        return false;
    if (kind == CREATURE_GENERATOR_1) {
        const TCreatureType* types=dwellingCreatures(kind, subtype);
        if (!types || !unitAvailable(types[0]))
            return false;
        generator next;
        next.genClass = CREATURE_GENERATOR_1;
        next.genType = short(subtype);
        next.mapX = gate.x;
        next.mapY = gate.y;
        next.mapZ = gate.z;
        next.Initialize(-1);
        if (!placeSite(old, corner, kind, subtype, terrain, gpGame->generatorPool.size(), EraseAndPlace))
            return false;
        gpGame->generatorPool.push_back(next);
        return true;
    }
    if (kind == CREATURE_BANK) {
        const int row=bankOf(kind,subtype);
        if (row<0 || (row>=11 && bankTraits(row).m_name.empty()))
            return false;
        if (!placeSite(old, corner, kind, subtype, terrain, 0, EraseAndPlace))
            return false;
        fillPlacedBank(*gpGame->get_cell(gate), row);
        return true;
    }
    if (!placeSite(old, corner, kind, subtype, terrain, 0, EraseAndPlace))
        return false;
    NewmapCell* cell = gpGame->get_cell(gate);
    switch (kind) {
    case WINDMILL: case CAMPFIRE: {
        const int goods=Random(site->firstResource,site->lastResource);
        const int quantity=site->low==site->high ? site->low : site->low+Random(0,site->high-site->low);
        if (kind==WINDMILL)
            cell->set_windmill(EGameResource(goods),short(quantity));
        else
            cell->extraInfo=quantity<<4 | goods;
        break;
    }
    case WITCH_HUT: {
        cell->set_witch_skill(TSecondarySkill(skills[Random(0,lessons-1)]));
        break;
    }
    }
    keepSetup(*cell);
    return true;
}

static bool replacePickup(NewmapCell* old, const type_point& point, int kind, int subtype)
{
    type_point corner;
    return fitsSite(*old,point,kind,subtype,-1,corner) &&
        build(old,corner,kind,subtype,-1);
}

// Logs and stumps on the ground of a Dragon Utopia that its replacement
// leaves open. E is the entrance.
//
//     dreams             academy
//     . . + . + +        . . + . + +
//     + + . . . .        + . . . . .
//     . . . . E .        . . + . E .
static const signed char gaps[2][5][2] = {
    {{-4,-1}, {-3,-1}, {-2,-2}, {0,-2}, {1,-2}},
    {{-4,-1}, {-2,0}, {-2,-2}, {0,-2}, {1,-2}},
};

static int coveredGaps(const type_point& p, bool academy)
{
    int covered=0;
    for (int i=0; i<5; ++i) {
        const NewmapCell* c=onMap(p.x+gaps[academy][i][0],p.y+gaps[academy][i][1],p.z);
        if (c && c->IsBlocked && !c->is_trigger)
            covered|=1<<i;
    }
    return covered;
}

static void fillGaps(const type_point& p, bool academy, int covered)
{
    for (int i=0; i<5; ++i) {
        if (!(covered & (1<<i)))
            continue;
        const int x=p.x+gaps[academy][i][0], y=p.y+gaps[academy][i][1];
        const NewmapCell* c=onMap(x,y,p.z);
        if (!c || c->IsBlocked || c->is_trigger || c->type==EVENT || c->type==HERO || c->type==BOAT)
            continue;
        const TAdventureObjectType kind=Random(0,1) ? TERRAIN_STUMP : TERRAIN_LOG;
        if (!present(kind,0))
            continue;
        const CObjectType& shape=*gpGame->worldMap.get_type(kind,0);
        bool safe=shape.TriggerMask.none();
        for (int dy=0; dy<shape.Height; ++dy)
            for (int dx=0; dx<shape.Width; ++dx)
                if ((dx || dy) && !shape.PassableMask[CObjectType::_getBitPos(dx,dy)])
                    safe=false;
        if (safe)
            gpGame->InsertObject(x,y,p.z,kind,0,0);
    }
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

static void replaceSource(const type_point& p, int source, int chance, const ConversionSite* sites, int count)
{
    NewmapCell* from=gpGame->get_cell(p);
    const VictoryConditionStruct& win=gpGame->sMapHeader.m_victoryCondition;
    if (source==RESOURCE && win.Type==eVCAccumulateResource && win.ResourceType==from->objectIndex)
        return;
    if ((source==RESOURCE || source==SPELL_SCROLL) && from->IsCustomized() &&
        (unsigned(from->get_custom_index())>=gpGame->worldMap.CustomTreasureList.size() || !plainPickup(*from)))
        return;
    if (source==TREASURE_CHEST && (from->TreasureIsArtifact() || from->treasure_info.gold_amount>4))
        return;
    if (source==SEA_CHEST && from->GetSeaChestReward()==const_sea_chest_artifact)
        return;
    if (Random(0,99)>=chance)
        return;
    // Draw from the legal candidates. A single missing pack or a different
    // wall shape does not prevent other conversions on this square.
    int choices[16], valid=0;
    type_point corners[16];
    for (int i=0; i<count; ++i) {
        const ConversionSite& site=sites[i];
        if (site.object==CREATURE_GENERATOR_1 && win.Type==eVCFlagAllCreatureGenerators)
            continue;
        if (suits(p,source,site) &&
            fitsSite(*from,p,site.object,site.subtype,from->GroundSet,corners[i]))
            choices[valid++]=i;
    }
    while (valid) {
        const int slot=Random(0,valid-1);
        const int pick=choices[slot];
        choices[slot]=choices[--valid];
        const ConversionSite& site=sites[pick];
        const bool academy=site.footprint==Academy;
        const int covered=academy || site.footprint==Dreams ? coveredGaps(p,academy) : 0;
        if (!build(from,corners[pick],site.object,site.subtype,from->GroundSet,&site))
            continue;
        if (covered)
            fillGaps(p,academy,covered);
        return;
    }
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


namespace Rules {

static void scatterSites(const WorldPlanResult& plan)
{
    const Api* api = active();
    if (!api || !generatedMap() || !plan.scatterLimit)
        return;
    const int kind[Placements] = {SEPULCHER, MYSTICAL_GARDEN, CREATURE_BANK, SHRINE1,
                                  TRAINING_GROUNDS, WITCH_HUT, WINDMILL};
    const int subtype[Placements] = {0, 0, 1, -1, -1, -1, -1};
    for (int k = 0; k < Placements; ++k) {
        std::set<int> distinct;
        for (unsigned i = 0; i < api->triggerCount; ++i) {
            const Trigger& t = api->triggers[i];
            if ((t.scatter & (1u << k)) && present(PYRAMID, t.subtype))
                distinct.insert(t.subtype);
        }
        if (distinct.empty())
            continue;
        std::vector<int> choices;
        for (std::set<int>::const_iterator pos = distinct.begin(); pos != distinct.end(); ++pos)
            choices.push_back(*pos);
        // Rotate the first candidate after each successful placement.
        int left = countKind(kind[k], subtype[k]) - plan.retain;
        unsigned next = unsigned(lastSeed()) % choices.size();
        int changed = 0;
        for (Backward at; left > 0 && at.find(kind[k], subtype[k]); --left) {
            if (changed == plan.scatterLimit) {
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

}

static void convertBuildings(const WorldPlanResult& plan)
{
    Rules::scatterSites(plan);
    bool seeded = false;
    if (handles(onConversionPass)) {
        ConversionPass e = {0, commandersEnabled(), generatedMap()};
        for (;e.step<256; ++e.step) {
            ConversionPassResult r = {0};
            if (!emit(e, r) || !r.run)
                break;
            int count = 0;
            while (count < 16 && r.sites[count].object)
                ++count;
            for (int i = 0; i < 8 && r.sources[i].object && count; ++i) {
                const ConversionSource& source = r.sources[i];
                int left = countKind(source.object, source.subtype) - source.keep;
                for (Backward at; left > 0 && at.find(source.object, source.subtype); --left)
                    replaceSource(at.point(), source.object, source.chance, r.sites, count);
            }
            if (r.seedChests) {
                seedChests();
                seedEarlySites();
                seeded = true;
            }
        }
    }
    if (!seeded) {
        seedChests();
        seedEarlySites();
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

// The text of the question, or of the message the hero reads.
bool bottleText(const char* message, std::string& text)
{
    LostBottle e = {{0}};
    strncpy(e.message, message, sizeof(e.message) - 1);
    LostBottleResult r = {{0}};
    if (!handles(onLostBottle) || !emit(e, r))
        return false;
    text = r.text;
    return true;
}

void convertWorld(bool ask)
{
    WorldPlan e = {handles(onBattleExperience),generatedMap(),MAP_WIDTH};
    WorldPlanResult plan = {0};
    // Standalone scatter bindings also work without a conversion plan.
    plan.scatterLimit=2;
    plan.retain=1;
    beginBox(plan.before, BoxNone, "");
    beginBox(plan.after, BoxNone, "");
    bool more = handles(onWorldPlan) && emit(e, plan) &&
        (plan.before.kind || plan.after.kind || plan.artifacts || plan.monsters ||
         plan.patches || plan.banners || plan.scrolls);
    // Script 78 selects the hourglass on PI and again after the
    // opening message (491-492, 565-566), through the closing message.
    if (more && ask) {
        setMapWait(true);
        if (plan.before.kind) {
            showBox(plan.before);
            setMapWait(true);
        }
    }
    convertBuildings(plan);
    if (!more)
        return;
    if (plan.artifacts)
        convertItems();
    if (plan.monsters)
        convertStacks(ask);
    if (plan.patches)
        addTerrain(plan.patches);
    if (plan.banners)
        addBanners();
    if (ask) {
        if (plan.after.kind)
            showBox(plan.after);
        setMapWait(false);
    }
    if (plan.scrolls)
        replaceScrolls();
}

} // namespace Era
