#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "screen.h"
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
#include "advmgr.h"
#include "recruit.h"
#include "army.h"
#include "soundmgr.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "sskilltraits.h"
#include "spelldefs.h"
#include "era.h"
#include "era_dwelling_types.h"
#include "resourcemanager.h"
#include "modpicture.h"
#include "era_sites.h"
#include "era_site_battle.h"
#include "era_rule_sites.h"
#include "era_visits.h"
#include "era_beasts.h"
#include "era_gear.h"
#include "era_mixed.h"
#include "era_abyss.h"
#include "era_lang.h"
#include "era_fate.h"
#include "era_sphinx.h"
#include "era_neutral.h"
#include "era_research.h"
#include "era_charter.h"
#include "era_cells.h"
#include "era_dialog.h"
#include "era_mithril.h"
#include "era_machines.h"
#include "era_commanders.h"
#include "era_wog_text.h"
#include "seerhut.h"
#include "events.h"
#include "textresource.h"
#include "era_creatures.h"
#include "era_calendar.h"
#include "kbwin.h"
#include "creature_bank_types.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <map>
#include <string.h>

extern const TTextResource* AdventureEventText;

namespace Era {
static const hero* g_intruder;

void startSiege(hero* attacker, const town* site)
{
    g_intruder = veil() && site && site->townType == eTownNecropolis &&
        site->HasBuilding(SPECIAL_BUILDING_ID, false) ? attacker : NULL;
}

void endSiege(hero* attacker, hero* defender)
{
    g_intruder = NULL;
    if (veil()) {
        if (attacker)
            store(CoverExpiry, attacker->id, 0);
        if (defender)
            store(CoverExpiry, defender->id, 0);
    }
}

int siegePenalty(const hero* who)
{
    return who && who == g_intruder ? veilMorale() : 0;
}

bool covered(const hero* who)
{
    return veil() && who && read(CoverExpiry, who->id) > gpGame->get_current_turn();
}

bool hiddenByCover(const hero* who, int observer)
{
    if (!covered(who) || observer == who->playerOwner)
        return false;
    if (unsigned(observer) >= kNumPlayers || unsigned(who->playerOwner) >= kNumPlayers)
        return true;
    // Two unassigned team numbers do not make an alliance.
    return gpGame->GetTeam(observer) < 0 || !gpGame->OnSameTeam(who->playerOwner,observer);
}

bool hiddenVisitor(const NewmapCell* cell, int observer)
{
    return veil() && cell && cell->type == HERO && cell->extraInfo < kNumHeroes &&
           hiddenByCover(gpGame->GetHero(cell->GetHeroId()),observer);
}

// Darkness Dragons disguise the army of a computer hero each morning. Human
// heroes get it in network games only, as computer players are not deceived.
void disguiseHeroes()
{
    if (disguiseUnit() <= 0)
        return;
    for (int i = 0; i < kNumHeroes; ++i) {
        hero* who = gpGame->GetHero(THeroID(i));
        if (who->id != i || who->playerOwner < 0 ||
            (gpGame->IsHuman(who->playerOwner) && !gbRemoteOn) ||
            who->heroArmy.get_creature_total(TCreatureType(disguiseUnit())) <= 0)
            continue;
        who->disguiseLevel = eMasteryExpert;
    }
}

// Terrain -1 accepts any template. If no template suits the terrain, take
// the last one of the subtype.
static const CObjectType* templateFor(int kind, int subtype, int terrain = -1)
{
    if (kind < 0 || kind >= ADVENTURE_OBJECT_TRAIT_COUNT || terrain >= kNumTerrainTypes)
        return NULL;
    const std::vector<CObjectType>& choices = gpGame->worldMap.m_objectTypeTemplates[kind];
    const CObjectType* last = NULL;
    for (int i = choices.size(); i-- > 0;)
        if (choices[i].Extra == subtype) {
            if (terrain < 0 || choices[i].m_recommendedTerrainMask[terrain])
                return &choices[i];
            if (!last)
                last = &choices[i];
        }
    return last;
}

bool hasTemplate(int kind, int subtype)
{
    return templateFor(kind, subtype) != NULL;
}

static void clearFootprint(NewfullMap& map, int id)
{
    const CObject& object = map.Objects[id];
    const CObjectType& old = map.ObjectTypes[object.TypeID];
    for (int y = 0; y < old.Height && y <= object.y; ++y) {
        for (int col = 0; col < old.Width && col <= object.x; ++col) {
            if (object.x-col>=MAP_WIDTH || object.y-y>=MAP_HEIGHT)
                continue;
            NewmapCell* part = map.cell(object.x - col, object.y - y, object.z);
            for (NewmapCell::TObjectCellList::iterator it = part->ObjectCellList.begin();
                 it != part->ObjectCellList.end(); ++it) {
                if (it->ObjectIndex == id) {
                    part->ObjectCellList.erase(it);
                    break;
                }
            }
            map.CalculateCellExtra(*part, false);
        }
    }
}

void moveMonster(int id, int data, const type_point& point)
{
    NewfullMap& map = gpGame->worldMap;
    CObject& object = map.Objects[id];
    if (object.TypeID >= map.ObjectTypes.size())
        return;
    const type_point from(object.x, object.y, object.z);
    clearFootprint(map,id);
    object.x = (unsigned char)point.x;
    object.y = (unsigned char)point.y;
    object.extraInfo = data;
    if (map.PlaceObject(id,true) >= 0)
        moveTroops(from,point);
}

// A quest to defeat a replaced stack asks for the new one, with new texts.
void refreshQuests()
{
    std::vector<type_quest*>& quests = gpGame->worldMap.m_quests;
    for (int i = 0; i < quests.size(); ++i) {
        if (quests[i]->get_type() != eQuestDefeatMonster)
            continue;
        type_monster_quest* quest = static_cast<type_monster_quest*>(quests[i]);
        if (!quest->m_position.is_valid())
            continue;
        const NewmapCell* cell = gpGame->get_cell(quest->m_position);
        if (cell->type != MONSTER || cell->objectIndex < 0 || cell->objectIndex == quest->m_creatureType)
            continue;
        quest->m_proposalText = quest->m_progressText = quest->m_completionText = "";
        quest->update();
    }
}

// The square of the template's entrance, counted from the lower right corner.
static bool entrance(const CObjectType& shape, int& left, int& up)
{
    for (up = 0; up < shape.Height; ++up)
        for (left = 0; left < shape.Width; ++left)
            if (shape.TriggerMask[CObjectType::_getBitPos(left, up)])
                return true;
    return false;
}

type_point siteEntrance(const type_point& corner, int kind, int subtype, int terrain)
{
    const CObjectType* shape = templateFor(kind, subtype, terrain);
    int left, up;
    return shape && entrance(*shape, left, up) ? type_point(corner.x - left, corner.y - up, corner.z) : corner;
}

// Offset the lower right corner C to keep entrance E fixed. New walls
// may cover already blocked tiles (#), never a passable tile or a trigger.
//
//      before         after
//       # #           # # .
//       E .           E . C
bool fitsSite(const NewmapCell& old, const type_point& point, int kind, int subtype, int terrain,
              type_point& corner, bool exact)
{
    NewfullMap& map=gpGame->worldMap;
    if (!old.is_trigger || unsigned(old.object_type_index)>=map.Objects.size() ||
        old.type==HERO || old.type==BOAT || old.GroundSet==eTerrainRock)
        return false;
    const CObject& object=map.Objects[old.object_type_index];
    if (object.TypeID>=map.ObjectTypes.size() || object.get_trigger()!=point)
        return false;
    const CObjectType& before=map.ObjectTypes[object.TypeID];
    const CObjectType* shape=templateFor(kind,subtype,terrain);
    int left,up;
    if (!shape || before.TriggerMask.count()!=1 || shape->TriggerMask.count()!=1 ||
        !entrance(*shape,left,up) || (shape->m_mapTypeId<0 &&
        !ResourceManager::PointToSpriteResource(shape->ImageName.c_str())))
        return false;
    corner=type_point(point.x+left,point.y+up,point.z);
    if (!corner.is_valid())
        return false;
    int x,y;
    for (y=0; y<shape->Height; ++y)
        for (x=0; x<shape->Width; ++x) {
            if (shape->PassableMask[CObjectType::_getBitPos(x,y)])
                continue;
            if (x>corner.x || y>corner.y)
                return false;
            const NewmapCell& cell=*map.cell(corner.x-x,corner.y-y,point.z);
            if (&cell!=&old && (!cell.IsBlocked || cell.is_trigger || cell.type==EVENT ||
                    cell.type==HERO || cell.type==BOAT ||
                    (cell.GroundSet==eTerrainWater)!=(old.GroundSet==eTerrainWater)))
                return false;
            if (exact) {
                const int dx=object.x-corner.x+x, dy=object.y-corner.y+y;
                if (unsigned(dx)>=before.Width || unsigned(dy)>=before.Height ||
                    before.PassableMask[CObjectType::_getBitPos(dx,dy)])
                    return false;
            }
        }
    if (exact)
        for (y=0; y<before.Height; ++y)
            for (x=0; x<before.Width; ++x) {
                const int dx=corner.x-object.x+x, dy=corner.y-object.y+y;
                if (!before.PassableMask[CObjectType::_getBitPos(x,y)] &&
                    (unsigned(dx)>=shape->Width || unsigned(dy)>=shape->Height ||
                     shape->PassableMask[CObjectType::_getBitPos(dx,dy)]))
                    return false;
            }
    return true;
}

// An edit to the type keeps the number used by quests and saved site
// data. UN:O followed by UN:I leaves the old object for the turn replay
// and appends the new one, even when both occupy the same square.
bool placeSite(NewmapCell* old, const type_point& corner, int kind, int subtype, int terrain, int extra,
               SiteChange change)
{
    NewfullMap& map = gpGame->worldMap;
    int id = old->object_type_index;
    const CObjectType* shape = templateFor(kind, subtype, terrain);
    if (!shape || !old->is_trigger || id < 0 || id >= map.Objects.size())
        return false;
    const CObject& original = map.Objects[id];
    if (original.TypeID >= map.ObjectTypes.size() || unsigned(corner.x) > UCHAR_MAX ||
        unsigned(corner.y) > UCHAR_MAX || corner.z != original.z ||
        (change == EraseAndPlace && map.Objects.size() >= TMapObjectIndex::absent))
        return false;
    CObject replacement(original);
    if (!map.setObjectType(&replacement, kind, subtype,
                           terrain >= 0 && shape->m_recommendedTerrainMask[terrain] ? terrain : -1))
        return false;
    type_point trigger;
    if (change == EraseAndPlace) {
        trigger = original.get_trigger();
        if (!trigger.is_valid())
            return false;
    }
    ExtraInfoUnion data;
    data.extraInfo = extra;
    if (!setUpPlaced(kind, data))
        return false;
    const bool wasMonster = old->type == MONSTER || map.ObjectTypes[original.TypeID].Type == MONSTER;
    if (plugins() && wasMonster && (change == EraseAndPlace || kind != MONSTER)) {
        const type_point point = original.get_trigger();
        if (point.is_valid())
            forgetTroops(point);
    }
    if (change == EraseAndPlace)
        gpGame->record_erase_object(old, trigger);
    if (plugins())
        Rules::forgetSite(original.get_trigger());
    clearFootprint(map, id);
    replacement.x = (unsigned char)corner.x;
    replacement.y = (unsigned char)corner.y;
    replacement.extraInfo = data.extraInfo;
    replacement.frameOffset = (unsigned char)Random(0, 255);
    if (change == EraseAndPlace) {
        id = map.Objects.size();
        map.Objects.push_back(replacement);
    } else
        map.Objects[id] = replacement;
    if (map.PlaceObject(id, true) != 0)
        return false;
    if (plugins() && kind == MONSTER && (change == EraseAndPlace || !wasMonster)) {
        const type_point point = map.Objects[id].get_trigger();
        if (point.is_valid())
            forgetTroops(point);
    }
    return true;
}

// Replace an object in place using the requested trigger even when the new
// template has a different lower right corner.
bool replaceSite(NewmapCell* cell, const type_point& point, int kind, int subtype, int extra, SiteChange change)
{
    const CObjectType* shape = templateFor(kind, subtype);
    int left, up;
    if (!shape || !entrance(*shape, left, up) || point.x + left >= MAP_WIDTH || point.y + up >= MAP_HEIGHT)
        return false;
    return placeSite(cell, type_point(point.x + left, point.y + up, point.z), kind, subtype, -1, extra, change);
}

// UN:I places the same 79/7 as a map author. Placing crystals first
// would leave an extra type and shift every later type in the save.
bool placeMithril(NewmapCell* cell, const type_point& point, int bars)
{
    return replaceSite(cell, point, RESOURCE, 7, bars, EraseAndPlace);
}

// The number of an object type with this picture in the list of the map.
static int pictureType(const CObjectType& shape)
{
    NewfullMap& map = gpGame->worldMap;
    int type = 0;
    while (type < map.ObjectTypes.size() &&
           (map.ObjectTypes[type].Type != shape.Type || map.ObjectTypes[type].Extra != shape.Extra ||
            map.ObjectTypes[type].ImageName != shape.ImageName ||
            map.ObjectTypes[type].Width != shape.Width || map.ObjectTypes[type].Height != shape.Height ||
            map.ObjectTypes[type].PassableMask != shape.PassableMask ||
            map.ObjectTypes[type].TriggerMask != shape.TriggerMask))
        ++type;
    if (type == map.ObjectTypes.size()) {
        if (type >= TMapObjectIndex::absent || !ResourceManager::PointToSpriteResource(shape.ImageName.c_str()))
            return -1;
        CSprite* sprite = ResourceManager::GetSprite(shape.ImageName.c_str());
        if (!sprite)
            return -1;
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(sprite);
    }
    return type;
}

// The mine's entrance, passability and guards belong to the site, even
// when this week's production calls for a picture of a different size.
// The bottom row is aligned on the same trigger for all seven resources.
//
//     . . . . .    a sawmill may extend farther up and to the left
//     . . # # #    without closing a road behind the old mine
//     . . # @ #    @ trigger, # blocked
void refreshMinePicture(int index)
{
    if (unsigned(index) >= gpGame->minePool.size())
        return;
    NewfullMap& map = gpGame->worldMap;
    const mine& site = gpGame->minePool[index];
    if (unsigned(site.type) >= NUM_RESOURCES || site.mapX >= MAP_WIDTH || site.mapY >= MAP_HEIGHT ||
        site.mapZ >= map.GetNumLevels())
        return;
    NewmapCell* gate = map.cell(site.mapX, site.mapY, site.mapZ);
    const int id = gate->object_type_index;
    if (gate->get_map_object() != MINE || gate->get_map_extraInfo() != unsigned(index) ||
        id < 0 || id >= map.Objects.size() || map.Objects[id].TypeID >= map.ObjectTypes.size())
        return;
    CObject& object = map.Objects[id];
    const CObjectType& old = map.ObjectTypes[object.TypeID];
    const int shown = site.is_abandoned && site.playerOwner < 0 ? ABANDONED : site.type;
    if (old.Type != MINE || (!site.is_abandoned && old.Extra == shown))
        return;
    const CObjectType* image = templateFor(MINE, shown, gate->GroundSet);
    if (!image || old.ImageName == image->ImageName)
        return;

    CObjectType next(*image);
    // Keep the abandoned subtype for guard combat even after capture.
    if (site.is_abandoned)
        next.Extra = ABANDONED;
    next.PassableMask = old.PassableMask;
    next.TriggerMask = old.TriggerMask;
    if (old.Width > next.Width) next.Width = old.Width;
    if (old.Height > next.Height) next.Height = old.Height;
    for (int x = 0; x < next.Width; ++x)
        for (int y = 0; y < next.Height; ++y)
            if (x >= old.Width || y >= old.Height)
                next.PassableMask.set(CObjectType::_getBitPos(x, y));
    const int type = pictureType(next);
    if (type < 0)
        return;
    clearFootprint(map, id);
    object.TypeID = (unsigned short)type;
    // Keep live data at every overlapping entrance and the animation phase.
    map.PlaceObject(id, false);
}

// A smaller sprite inside a larger saved footprint still draws from the
// bottom right of its own image, including its shadow.
CObjectType* mineImage(CObjectType* shape)
{
    std::vector<CObjectType>& mines = gpGame->worldMap.m_objectTypeTemplates[MINE];
    for (int i = mines.size(); i-- > 0;)
        if (mines[i].ImageName == shape->ImageName)
            return &mines[i];
    return shape;
}

bool editingWorld()
{
    return handles(onEditDialog);
}

bool dragonTowns()
{
    return handles(onDragonTown);
}

// Project the real template at the proposed entrance. Never clear a
// neighbouring object or draw a new road by hand. Keep a one-cell border
// around the footprint to check that displaced paths have a way around.
//
//    .......    . free land, # new building, @ gate
//    .#####.    + approaches from below
//    .##@##.
//    ..+++..
bool fitsSettlement(const NewmapCell& old, const type_point& gate, int kind, int subtype)
{
    NewfullMap& map = gpGame->worldMap;
    const int id = old.object_type_index;
    const CObjectType* shape = templateFor(kind, subtype);
    int left, up;
    if (!gate.is_valid() || unsigned(gate.z) >= map.GetNumLevels() ||
        !old.is_trigger || unsigned(id) >= map.Objects.size() ||
        map.Objects[id].TypeID >= map.ObjectTypes.size() || map.Objects[id].z != gate.z ||
        !shape || shape->Width <= 0 || shape->Width > OBJECT_MASK_WIDTH ||
        shape->Height <= 0 || shape->Height > OBJECT_MASK_HEIGHT ||
        shape->TriggerMask.count() != 1 || !entrance(*shape,left,up) ||
        (shape->m_mapTypeId < 0 && !ResourceManager::PointToSpriteResource(shape->ImageName.c_str())) ||
        map.ObjectTypes.size() + (shape->m_mapTypeId < 0) + (kind == TOWN) > TMapObjectIndex::absent)
        return false;
    const type_point source = map.Objects[id].get_trigger();
    if (!source.is_valid() || gpGame->get_cell(source) != &old)
        return false;
    const int right = gate.x + left, bottom = gate.y + up;
    const int x0 = right - shape->Width, y0 = bottom - shape->Height;
    if (right >= MAP_WIDTH || bottom >= MAP_HEIGHT || x0 < -1 || y0 < -1)
        return false;

    enum { Blocked, Open, Displaced, Reached };
    unsigned char space[OBJECT_MASK_HEIGHT + 2][OBJECT_MASK_WIDTH + 2] = {{0}};
    int x, y;
    for (y = 0; y <= shape->Height + 1; ++y)
        for (x = 0; x <= shape->Width + 1; ++x) {
            const int col = x0 + x, row = y0 + y;
            if (col < 0 || row < 0 || col >= MAP_WIDTH || row >= MAP_HEIGHT)
                continue;
            const NewmapCell& cell = *map.cell(col,row,gate.z);
            const bool inside = x > 0 && y > 0 && x <= shape->Width && y <= shape->Height;
            const bool covered = inside && ((col == gate.x && row == gate.y) ||
                !shape->PassableMask[CObjectType::_getBitPos(right - col,bottom - row)]);
            const bool previous = cell.object_type_index == id;
            const bool terrain = cell.GroundSet < eTerrainWater && cell.type != EVENT;
            const bool free = terrain && cell.Passable && !cell.IsBlocked && !cell.is_trigger;
            if (!covered) {
                if (free || (terrain && previous) ||
                    (terrain && cell.type == HERO && canUncover(&cell) && !cell.cell_is_trigger()))
                    space[y][x] = Open;
                continue;
            }
            if (!terrain || (!previous && (!free || cell.RoadSet != eRoadNone)))
                return false;
            for (int i = 0; i < cell.ObjectCellList.size(); ++i) {
                const NewmapCell::TObjectCell& part = cell.ObjectCellList[i];
                if (part.ObjectIndex == id)
                    continue;
                if (part.ObjectIndex >= map.Objects.size() ||
                    map.Objects[part.ObjectIndex].TypeID >= map.ObjectTypes.size())
                    return false;
                const CObjectType& other = map.ObjectTypes[map.Objects[part.ObjectIndex].TypeID];
                const unsigned bit = CObjectType::_getBitPos(part.CellX,part.CellY);
                if (other.TriggerMask[bit] || !other.PassableMask[bit])
                    return false;
            }
            if (!previous)
                space[y][x] = Displaced;
        }
    const int entry = gate.y + 1 - y0;
    for (x = gate.x - x0 - 1; x <= gate.x - x0 + 1; ++x)
        if (space[entry][x] == Open) {
            space[entry][x] = Reached;
            break;
        }
    if (x > gate.x - x0 + 1)
        return false;

    // Flood the local path from one approach. A disconnected piece of
    // land matters only if the new building took away a path to it.
    bool moved;
    do {
        moved = false;
        for (y = 0; y <= shape->Height + 1; ++y)
            for (x = 0; x <= shape->Width + 1; ++x) {
                if (space[y][x] != Open)
                    continue;
                for (int j = max(0,y-1); j <= min(int(shape->Height)+1,y+1); ++j)
                    for (int i = max(0,x-1); i <= min(int(shape->Width)+1,x+1); ++i)
                        if (space[j][i] == Reached) {
                            space[y][x] = Reached;
                            moved = true;
                        }
            }
    } while (moved);
    for (y = 1; y <= shape->Height; ++y)
        for (x = 1; x <= shape->Width; ++x)
            if (space[y][x] == Displaced)
                for (int j = y-1; j <= y+1; ++j)
                    for (int i = x-1; i <= x+1; ++i)
                        if (space[j][i] == Open)
                            return false;
    return true;
}

// The live names include map-authored towns and renames. Fewer than 48
// towns exist at this point, so one of these three sets always has room.
static std::string dragonTownName()
{
    static const char* const names[] = {
        "Dragonorb", "Dragonbone", "Dragonfang", "Dragontail", "Dragoneye", "Dragonliver",
        "Dragonsinew", "Dragontongue", "Dragonspine", "Dragonheart", "Dragonheel",
        "Dragonscales", "Dragonclaw", "Dragonblood", "Dragonwing", "Dragonpaw"
    };
    static const char* const suffix[] = {""," II"," III"};
    std::string choices[16];
    int count = 0;
    for (int round = 0; round < 3 && !count; ++round)
        for (int i = 0; i < 16; ++i) {
            const std::string candidate = std::string(names[i]) + suffix[round];
            unsigned city = 0;
            while (city < gpGame->townPool.size() && gpGame->townPool[city].cName != candidate)
                ++city;
            if (city == gpGame->townPool.size())
                choices[count++] = candidate;
        }
    return choices[count > 1 ? Random(0,count-1) : 0];
}

void addTown(const type_point& gate,const TownExtra& setup)
{
    int id=gpGame->townPool.size();
    gpGame->townPool.resize(id + 1);
    town& city = gpGame->townPool[id];
    city.mapX = gate.x;
    city.mapY = gate.y;
    city.mapZ = gate.z;
    city.id = (signed char)id;
    city.threatening_heroes = 0;
    city.summoningPopulation = 0;
    city.cName = setup.cName;
    city.initialize(&setup);
}

void addTown(const type_point& gate,int faction,int owner,const char* name,int guild,int fort)
{
    TownExtra setup;
    setup.m_mapIdentifier = -1;
    setup.playerOwner = owner;
    setup.bCustomBuildings = setup.bCustomArmies = setup.bCustomName = 1;
    setup.cName = name;
    setup.townType = TTownType(faction);
    setup.BuildingDisabledMask = 0;
    // TownExtra is indexed by the editor's slot, not the in-game ID.
    setup.BuildingBuiltMask = 0;
    for (int i = 0; i < TOWN_EVENT_BUILDING_SLOTS; ++i) {
        int building = g_eventBuildingIds[faction][i];
        if (building == TAVERN_ID ||
            (building >= MAGE_GUILD_ID && building < MAGE_GUILD_ID + guild) ||
            (building >= CASTLE_FORT_ID && building < CASTLE_FORT_ID + fort))
            setup.BuildingBuiltMask |= bitNumber[i];
    }
    setup.HasFort = fort != 0;
    setup.bIsGrouped = 0;
    setup.townArmy.Initialize();
    addTown(gate,setup);
}

bool buildTown(hero* who, NewmapCell* cell, const type_point& point, bool ask, type_point* entrance)
{
    if (!dragonTowns() || gbRemoteOn || !who || !cell || unsigned(who->playerOwner) >= kNumPlayers ||
        !who->belongs_to_human() || who->playerOwner != giCurPlayer || cell->type != DRAGON_CITY ||
        !cell->creature_bank_info.empty || !cell->is_trigger)
        return false;
    const int owner = who->playerOwner, visitor = who->id, object = cell->object_type_index;
    const int faction = who->hero_class / 2, id = gpGame->townPool.size();
    if (unsigned(who->hero_class) >= 2 * kNumTownTypes ||
        unsigned(object) >= gpGame->worldMap.Objects.size())
        return false;
    const MemoryActor actor = MemoryActor::forHero(visitor,owner);
    const type_point from = who->get_location();
    // Prefer the gate one tile to the west. A narrow or edge site
    // may still fit with the entrance at the old gate or to its east.
    type_point gate = point;
    int i;
    for (i = -1; i <= 1; ++i) {
        gate.x = point.x + i;
        if (fitsSettlement(*cell,gate,TOWN,faction))
            break;
    }
    DragonTown e = {faction,id,i <= 1};
    for (i = 0; i < NUM_RESOURCES; ++i)
        e.stock[i] = gpGame->player[owner].resources[i];
    DragonTownResult r = {0};
    if (!emit(e,r) || !r.message[0])
        return false;
    if (!e.clear || id >= 48) {
        if (ask)
            NormalDialog(r.message,NORMAL_DIALOG_DEFAULT,-1,-1,RES_BUILDING_TT_0 + faction,
                         CASTLE_CASTLE_ID,-1,0,-1,0,-1,0);
        return false;
    }
    if (ask) {
        std::vector<type_dialog_resource> pictures;
        addPicture(pictures,RES_TOWN_ICON,faction);
        for (i = 0; i < NUM_RESOURCES; ++i)
            addPicture(pictures,RES_SMALL_RESOURCE + i,r.price[i]);
        if (!showPictures(r.message,pictures,r.build,EightPictures))
            return false;
    }
    // A modal encounter can replace the map. Validate the visitor, bank,
    // funds and the complete projected footprint again before committing.
    if (!r.build || !actor.current() || giCurPlayer != owner || gpGame->townPool.size() != id)
        return false;
    who = gpGame->GetHero(THeroID(visitor));
    cell = gpGame->get_cell(point);
    playerData& p = gpGame->player[owner];
    if (who->get_location() != from || who->hero_class / 2 != faction ||
        unsigned(p.numTowns) >= playerData::TOWN_SLOT_COUNT ||
        !cell || cell->type != DRAGON_CITY || cell->object_type_index != object ||
        !cell->creature_bank_info.empty || !fitsSettlement(*cell,gate,TOWN,faction))
        return false;
    for (i = 0; i < NUM_RESOURCES; ++i)
        if (r.price[i] < 0 || p.resources[i] < r.price[i])
            return false;
    if (!replaceSite(cell,gate,TOWN,faction,id))
        return false;
    const std::string name = dragonTownName();
    for (i = 0; i < NUM_RESOURCES; ++i)
        p.resources[i] -= r.price[i];
    addTown(gate,faction,owner,name.c_str(),r.guild,r.fort);
    startResearch(gpGame->townPool[id]);
    if (everyGrail() && faction != eTownConflux)
        gpGame->townPool[id].BuildBuilding(HOLY_GRAIL_ID,false,false);
    firstMachines(id);
    gpGame->ConvertObject(gpGame->get_cell(gate));
    if (entrance)
        *entrance = gate;
    if (ask)
        refreshMapResources();
    return true;
}

// A stack remembers who left it. Movement carries the marker, and removal
// clears it. Looking at or declining an offer leaves the same stack eligible.
void ownNeutrals(const type_point& point, int player)
{
    if (unsigned(player) < kNumPlayers && subscribed(onAdventureQuery,"no_free_joining"))
        store(NeutralOwner, tile(point), player + 1);
}

bool offersFreeJoin(const hero* who, const NewmapCell& cell, const type_point& point)
{
    if (!who || cell.type != MONSTER || !handles(onAdventureQuery))
        return true;
    AdventureQuery e = {{{0}}};
    AdventureQueryResult r = {0};
    e.purpose = QueryPurposeJoin;
    e.disposition = cell.monster_info.disposition;
    e.placedBy = read(NeutralOwner,tile(point)) - 1;
    return !queryAdventure(e,r,who,cell,point) || !r.blocked;
}

JoinPreview previewJoin(const hero* who, const NewmapCell& cell, const type_point& point)
{
    // Match DoWanderingMonsterResult up to its offer, without applying
    // Mixed Neutrals or Bargaining to the real troops on a right click.
    NewmapCell view = cell;
    if (plugins())
        mixDisposition(&view, leftBehind(point));
    JoinPreview r;
    r.free = offersFreeJoin(who,view,point);
    bargainMonster(who, &view);
    r.disposition = view.monster_info.disposition;
    r.neverFlee = view.monster_info.never_flee != 0;
    r.diplomacy = who ? negotiate(who) : 0;
    if (plugins() && who && unsigned(who->playerOwner) < kNumPlayers &&
        gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY && gpGame->IsHuman(who->playerOwner))
        r.diplomacy = min(r.diplomacy + 1, int(eMasteryExpert));
    return r;
}

// The clicked tile must show the dwelling itself. A hero in its doorway
// hides only that one tile:
//
//    D D D     right click on any D: the stock
//    D H D     right click on H: the hero
//
static const generator* clickedDwelling(NewmapCell* cell)
{
    if (cell->type != CREATURE_GENERATOR_1 && cell->type != CREATURE_GENERATOR_4)
        return NULL;
    NewmapCell* door = cell->get_trigger_cell();
    for (int i = 0; door && i < gpGame->generatorPool.size(); ++i) {
        const generator& site = gpGame->generatorPool[i];
        // An unplaced dwelling can carry byte coordinates 255,255. On a
        // two-level map the corresponding linear index can alias the cave.
        if (site.mapX < MAP_WIDTH && site.mapY < MAP_HEIGHT && site.mapZ < gpGame->worldMap.GetNumLevels() &&
            gpGame->worldMap.cell(site.mapX, site.mapY, site.mapZ) == door)
            return &site;
    }
    return NULL;
}

bool dwellingStock(NewmapCell* cell, const type_point& point, hero* selected, int player,
                   DwellingStock& stock)
{
    if (!handles(onAdventureQuery) || !cell || unsigned(player) >= kNumPlayers)
        return false;
    const generator* found = clickedDwelling(cell);
    if (!found)
        return false;
    const generator& site = *found;
    int owner = site.get_owner();
    if (unsigned(owner) >= kNumPlayers || !dwellingCreatures(site.genClass, site.genType))
        return false;
    AdventureQuery query = {{{0}}};
    query.purpose = QueryPurposePopup;
    DwellingView& e = query.stock;
    e.owner = owner;
    e.ally = gpGame->OnSameTeam(player, owner);
    e.heroOnSite = selected && selected->mapX == point.x &&
        selected->mapY == point.y && selected->mapZ == point.z;
    const char* name = dwellingName(site.genClass, site.genType);
    if (!name || !gOwnedByColor[owner] || !e.ally)
        return false;
    strncpy(e.site, name, sizeof(e.site)-1);
    strncpy(e.ownerName, gOwnedByColor[owner], sizeof(e.ownerName)-1);
    int used = 0;
    for (int i = 0; i < 4; ++i) {
        stock.types[i] = -1;
        stock.details[i] = 0;
        e.recruits[i].unit = -1;
        if (unitAvailable(site.type[i]) && site.population[i] >= 0) {
            e.recruits[i].unit = site.type[i];
            e.recruits[i].count = site.population[i];
            stock.types[used] = RES_MONSTER;
            stock.details[used++] = (site.population[i] << 16) | site.type[i];
        }
    }
    AdventureQueryResult answer = {0};
    if (!used || !queryAdventure(query,answer,NULL,*cell,point,player) || !answer.hint[0])
        return false;
    strcpy(stock.notice,answer.hint);
    return true;
}

// A window centred on the pointer, moved back onto the screen.
static int beside(int pointer, int size, int screen)
{
    return __min(__max(pointer - size/2, 0), screen - size);
}

bool dwellingHint(NewmapCell* cell, const type_point& point, hero* selected, int player,
                  int mouseX, int mouseY, bool underlying)
{
    DwellingStock stock;
    if (underlying && !subscribed(onAdventureQuery,"dwelling_hint"))
        return false;
    if (underlying && cell && cell->type == HERO) {
        // Shift selects the entrance under the occupant. Restore the
        // hero before opening the modal inspection.
        Uncovered door(cell);
        if (!dwellingStock(cell,point,NULL,player,stock))
            return false;
    } else if (!dwellingStock(cell,point,selected,player,stock))
        return false;
    const int* types = stock.types;
    const int* details = stock.details;
    if (types[1] < 0) {
        short available = short(details[0] >> 16);
        QuickViewRecruit(TCreatureType(details[0] & 0xffff), &available,
                         beside(mouseX, RECRUIT_QUICK_WIDTH, SCREEN_WIDTH),
                         beside(mouseY, RECRUIT_QUICK_HEIGHT, SCREEN_HEIGHT));
        return true;
    }
    NormalDialog(stock.notice, NORMAL_DIALOG_POPUP, -1, -1, types[0], details[0],
                 types[1], details[1], types[2], details[2], types[3], details[3]);
    return true;
}

// The guardian's description and bonuses live for a single visit, including
// quick combat. The stack copy owns the mutable hit points and charges.
static const GuardianResult* g_guard;
static std::string g_guardDescription;
static bool g_summoned;

bool skeleton(hero* who, NewmapCell* cell, const type_point& point, bool human)
{
    if (!handles(onGuardian) || !cell->SkeletonHasTreasure())
        return true;
    int item = cell->GetSkeletonArtifact();
    if (item < 0 || item >= kNumArtifacts)
        return true;
    int kind = akArtifactTraits[item].m_class;
    int quality = kind == ArtifactClassMajor ? 3 : kind == ArtifactClassMinor ? 2 : 1;
    Guardian e = { quality, gpGame->sSetup.difficulty, gpGame->get_current_turn() };
    GuardianResult r = { -1 };
    if (!emit(e, r) || !unitAvailable(r.monster) || !r.hp || r.minimum > r.maximum)
        return true;
    if (who->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY) {
        if (human)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BACKPACK_FULL],NORMAL_DIALOG_DEFAULT);
        return false;
    }
    if (human) {
        NormalDialog(r.prompt, NORMAL_DIALOG_YESNO, -1, -1, RES_MONSTER,
                     r.monster, RES_ARTIFACT, item, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return false;
    }
    int number = 1;
    g_guard = &r;
    int winner = gpAdvManager->CombatMonsterEvent(who, TCreatureType(r.monster), &number,
        cell, point, eCreatureNone, 0, 0, eCreatureNone, 0, 0);
    g_guard = NULL;
    g_summoned = false;
    return winner == COMBAT_WINNER_LEFT;
}

static void abilities(army& stack)
{
    if (g_guard->free)
        stack.sMonInfo.attributes |= creatureFreeAttack;
    if (g_guard->twice)
        stack.sMonInfo.attributes |= creatureTwoAttacks;
    if (g_guard->around)
        stack.sMonInfo.attributes |= creatureMultiHeaded;
    stack.sMonInfo.special_ability = g_guardDescription.c_str();
}

static bool s_quietBank;

// WoG 53, line 70: nobody in a Dragon Utopia has morale, whatever its guards
// are. The option for growing banks does the same.
void enterBank(const type_point& point)
{
    s_quietBank = (moduleSetting("dragonmaster")>0 || guardGrowth()) &&
        gpGame->get_cell(point)->get_map_object() == DRAGON_CITY;
}

void leaveBank()
{
    s_quietBank = false;
}

void guard(army& stack)
{
    if (s_quietBank && stack.group == 1) {
        stack.sMonInfo.attributes |= creatureNoMorale;
    }
    if (!g_guard || stack.group != 1 || stack.index != 0 || stack.armyType != g_guard->monster)
        return;
    g_guardDescription = stack.sMonInfo.special_ability ? stack.sMonInfo.special_ability : "";
    g_guardDescription += g_guard->description;
    stack.sMonInfo.attackSkill = g_guard->attack;
    stack.sMonInfo.defenseSkill = g_guard->defense;
    stack.sMonInfo.speed = g_guard->speed;
    stack.sMonInfo.hitPoints = g_guard->hp;
    stack.sMonInfo.damageLowBound = g_guard->minimum;
    stack.sMonInfo.damageHighBound = g_guard->maximum;
    stack.sMonInfo.m_numSpells = g_guard->spells;
    stack.retaliationCount = g_guard->counters;
    abilities(stack);
}

void reinforce(army* who)
{
    if (!g_guard || !who || who->group != 1 || who->index ||
        who->armyType != g_guard->monster || who->numTroops <= 0 ||
        who->sMonInfo.m_numSpells <= 0 || who->IsIncapacitated())
        return;
    Reinforce e = { who->sMonInfo.hitPoints - who->residualDamage, who->sMonInfo.m_numSpells };
    ReinforceResult r = { -1 };
    if (!emit(e, r) || !unitAvailable(r.creature) || r.count <= 0)
        return;
    combatManager& battle = *gpCombatManager;
    // Reserve a real hex before consuming a charge. A mirror would
    // manufacture a death and invoke unrelated casualty effects.
    const int hex = summonPosition(battle,who->gridIndex,COMBAT_DEFENDER,r.creature,10);
    if (hex < 0)
        return;
    army* added = battle.AddArmy(COMBAT_DEFENDER,TCreatureType(r.creature),r.count,hex,creatureSummoned,1);
    if (!added)
        return;
    g_summoned = true;
    const bool visible = !battle.IsQuickCombat() && battle.mainWindow;
    if (visible) {
        battle.mainWindow->combat_message(r.notice,true,false);
        launch_sample("ANIMDEAD.82M");
    }
    abilities(*added);
    if (visible) {
        battle.SpellEffect(eSpellEffectDrainLife, added, combatManager::DEFAULT_FRAME_DELAY, false);
        battle.PowEffect(eSpellEffectNone, 0); // SN:D, line 139
    }
}

// Option 882, lines 147 to 149. The guard keeps the charge through his action.
void reinforcementEnds()
{
    if (g_summoned) {
        --gpCombatManager->Armies[COMBAT_DEFENDER][0].sMonInfo.m_numSpells;
        g_summoned = false;
    }
}

static int siteKind(const NewmapCell* cell)
{
    switch (cell->type) {
    case MYSTICAL_GARDEN: return 0;
    case WATER_WHEEL: return 1;
    case WINDMILL: return 2;
    case Warehouse: return plugins() ? 3 : -1;
    default: return -1;
    }
}

// The old PO:O entry is per square. Do not copy it over an active claim
// on load, even if a trainer edited the old field on the same entrance.
int legacySiteOwner(const NewmapCell* entrance)
{
    return read(LegacySiteOwner, entrance - gpGame->worldMap.cell(0, 0, 0)) - 1;
}

void setLegacySiteOwner(const NewmapCell* entrance, int owner)
{
    store(LegacySiteOwner, entrance - gpGame->worldMap.cell(0, 0, 0), owner + 1);
}

// ERA_RuntimeServices.OwnerReplay.v1. A capture belongs just after the
// last ordinary move, including before the first move. Save it alongside
// the scripts' other values so a reload keeps both histories in step.
// Slot zero holds the count. The following rows use one-based values for
// moves, object and player numbers (zero denotes neutral ownership).
enum { SiteMoves = 1, SiteNumber, SiteBefore, SiteAfter, SiteFields = SiteAfter };

static void recordSiteChange(int id, int before, int after)
{
    if (gbInReplay || before == after)
        return;
    int count = read(SiteReplay, 0);
    int row = count * SiteFields;
    store(SiteReplay, row + SiteMoves, gpGame->recordedEventCount() + 1);
    store(SiteReplay, row + SiteNumber, id + 1);
    store(SiteReplay, row + SiteBefore, before + 1);
    store(SiteReplay, row + SiteAfter, after + 1);
    store(SiteReplay, 0, count + 1);
}

int harvestOwner(const NewmapCell* entrance)
{
    if (!capturesSites())
        return legacySiteOwner(entrance);
    const int id = entrance->object_type_index;
    return id < 0 ? NO_PLAYER : read(SiteOwner,id) - 1;
}

// A transfer changes the flag and the next delivery, never the current stock.
void setHarvestOwner(const NewmapCell* entrance, int owner)
{
    if (owner < NO_PLAYER || owner >= kNumPlayers)
        return;
    if (!capturesSites()) {
        setLegacySiteOwner(entrance,owner);
        return;
    }
    const int id = entrance->object_type_index;
    if (id < 0)
        return;
    const int previous = harvestOwner(entrance);
    if (previous != owner) {
        store(SiteOwner,id,owner + 1);
        recordSiteChange(id,previous,owner);
    }
}

// RuntimeServices 0x100044E5 drops changes at or before the removed
// prefix, then renumbers the rest. A full history reset passes -1.
void discardSiteChanges(int removed)
{
    const int count = read(SiteReplay, 0);
    int kept = 0;
    for (int i = 0; i < count; ++i) {
        int row = i * SiteFields;
        int moves = read(SiteReplay, row + SiteMoves) - 1;
        if (removed >= 0 && moves > removed) {
            store(SiteReplay, kept * SiteFields + SiteMoves, moves - removed + 1);
            if (kept != i)
                for (int j = SiteNumber; j <= SiteAfter; ++j)
                    store(SiteReplay, kept * SiteFields + j, read(SiteReplay, row + j));
            ++kept;
        }
    }
    for (int j = kept * SiteFields + 1; j <= count * SiteFields; ++j)
        store(SiteReplay, j, 0);
    if (kept != count)
        store(SiteReplay, 0, kept);
}

// A replay changes the flag and radar colour without taking the harvest
// from the actual owner. Multiple changes between two moves unwind in the
// opposite order to the visits.
static std::map<int,int> s_playbackOwners;
static int s_nextChange, s_changeCount;

void beginSiteReplay()
{
    s_playbackOwners.clear();
    s_nextChange = s_changeCount = read(SiteReplay, 0);
}

bool replaySites(int moves, bool undo)
{
    int start = s_nextChange;
    while (undo ? s_nextChange > 0 : s_nextChange < s_changeCount) {
        int row = (undo ? s_nextChange - 1 : s_nextChange) * SiteFields;
        if (read(SiteReplay, row + SiteMoves) != moves + 1)
            break;
        int site = read(SiteReplay, row + SiteNumber) - 1;
        s_playbackOwners[site] = read(SiteReplay, row + (undo ? SiteBefore : SiteAfter)) - 1;
        s_nextChange += undo ? -1 : 1;
    }
    return start != s_nextChange;
}

void endSiteReplay()
{
    s_playbackOwners.clear();
    s_changeCount = s_nextChange = 0;
}

void snapshotHarvest(HarvestView& e, const NewmapCell& cell, int visitor)
{
    e.owner = -1;
    e.resource = -1;
    if (!cell.is_trigger || cell.object_type_index < 0)
        return;
    switch (cell.type) {
    case MYSTICAL_GARDEN:
        e.resource = cell.GetGardenResource();
        e.amount = cell.GardenIsFull() ? (e.resource == GOLD ? 500 : 5) : 0;
        break;
    case WATER_WHEEL:
        e.resource = GOLD;
        e.amount = cell.get_wheel_gold();
        break;
    case WINDMILL:
        e.resource = cell.get_windmill_resource();
        e.amount = cell.get_windmill_amount();
        break;
    case Warehouse:
        if (!plugins() || unsigned(warehouseKind(&cell)) > NUM_RESOURCES)
            return;
        e.resource = warehouseKind(&cell);
        e.amount = warehouseStock(&cell);
        break;
    default:
        return;
    }
    if (cell.type == MYSTICAL_GARDEN || cell.type == WINDMILL) {
        const int bars = read(MithrilCache,cell.object_type_index);
        if (bars > 0) {
            e.resource = NUM_RESOURCES;
            e.amount = bars;
            e.cached = true;
        }
    }
    if (capturesSites()) {
        const int owner = harvestOwner(&cell);
        if (unsigned(owner) < kNumPlayers) {
            e.owner = owner;
            e.defeated = gpGame->playerDead[owner] != 0;
            e.allied = visitor >= 0 && gpGame->OnSameTeam(owner,visitor);
        }
    }
    e.active = true;
}

bool harvestEdits(const HarvestChange& order)
{
    return order.owner != HarvestOwnerKeep || order.collect;
}

// The visitor can claim the current entrance. Only the map can release
// a defeated owner or collect ordinary resources on a player's behalf.
bool checkHarvest(const HarvestView& e, const HarvestChange& order, const NewmapCell& cell,
                  int visitor, int& rows)
{
    HarvestView live = {0};
    snapshotHarvest(live,cell,visitor);
    if (!live.active || !e.active || live.owner != e.owner || live.defeated != e.defeated ||
        live.allied != e.allied || live.cached != e.cached ||
        live.resource != e.resource || live.amount != e.amount ||
        (visitor >= 0 && order.collect != e.cached))
        return false;
    if (order.owner != HarvestOwnerKeep) {
        if (!capturesSites())
            return false;
        if (order.owner == HarvestOwnerClaim) {
            if (visitor < 0 || visitor == e.owner)
                return false;
        } else if (visitor >= 0 || !e.defeated || order.collect) {
            return false;
        }
        // The replay stores a count, two mandatory keys and non-neutral
        // endpoints. The live owner field disappears on release.
        if (!gbInReplay)
            rows += !read(SiteReplay,0) + 2 + (e.owner >= 0) + (visitor >= 0);
        rows += (visitor >= 0) - (e.owner >= 0);
    }
    if (order.collect) {
        const int receiver = visitor >= 0 ? visitor : e.owner;
        if (unsigned(receiver) >= kNumPlayers || gpGame->playerDead[receiver] ||
            (visitor >= 0 && !e.cached) || (visitor < 0 && !capturesSites()))
            return false;
        if (e.resource == NUM_RESOURCES && e.amount && !e.cached && !read(Mithril,receiver))
            ++rows;
    }
    return true;
}

void applyHarvest(const HarvestView& e, const HarvestChange& order, NewmapCell& cell, int visitor)
{
    if (order.owner != HarvestOwnerKeep)
        setHarvestOwner(&cell,visitor);
    if (!order.collect)
        return;
    const int receiver = visitor >= 0 ? visitor : e.owner;
    if (cell.type == Warehouse) {
        if (e.resource == NUM_RESOURCES || gpGame->player[receiver].resources[e.resource] <= INT_MAX-e.amount)
            emptyWarehouse(&cell,receiver);
        return;
    }
    if (cell.type == MYSTICAL_GARDEN) {
        if (unsigned(cell.GetItemId()) < 32)
            gpGame->player[receiver].MysticalGardenFlags |= 1UL << cell.GetItemId();
    } else {
        cell.SetCellVisited(receiver);
    }
    if (!e.amount)
        return;
    if (e.cached) {
        const int now = read(Mithril,receiver);
        store(MithrilCache,cell.object_type_index,0);
        store(Mithril,receiver,now > INT_MAX-e.amount ? INT_MAX : now+e.amount);
    } else {
        if (unsigned(e.resource) >= NUM_RESOURCES)
            return;
        i32& stock = gpGame->player[receiver].resources[e.resource];
        if (stock > INT_MAX-e.amount)
            return;
        stock += e.amount;
    }
    if (cell.type == MYSTICAL_GARDEN)
        cell.SetGardenEmpty();
    else if (cell.type == WATER_WHEEL)
        cell.set_wheel_gold(0);
    else
        cell.set_windmill(cell.get_windmill_resource(),0);
}

void reportHarvest(const HarvestView& e, const HarvestChange& order, int kind)
{
    if (order.owner != HarvestOwnerKeep)
        gpAdvManager->UpdateRadar(true,true,false,false,false);
    if (order.collect && e.cached)
        showMithril((*AdventureEventText)[kind == MYSTICAL_GARDEN ? ADV_EVENT_TEXT_MYSTICAL_GARDEN
                                                                 : ADV_EVENT_TEXT_WINDMILL_RESOURCE],
                    e.amount,std::vector<type_dialog_resource>(),false);
}

// Option 879, lines 314 to 342: owners see their mills and gardens again each
// day, after the Cover of Darkness has grown.
void revealSites()
{
    if (!capturesSites())
        return;
    for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
        for (int y = 0; y < MAP_HEIGHT; ++y)
            for (int x = 0; x < MAP_WIDTH; ++x) {
                const NewmapCell* cell = gpGame->worldMap.cell(x, y, z);
                if (!cell->is_trigger || cell->object_type_index < 0 || siteKind(cell) < 0)
                    continue;
                const int owner = read(SiteOwner, cell->object_type_index) - 1;
                if (owner >= 0 && owner < kNumPlayers)
                    gpGame->SetVisibility(x, y, z, owner, 3, false);
            }
}

// Option 879, lines 43 to 106. Water wheels in the snow and two of the warehouses have one picture.
void sitePictures()
{
    static const struct {
        const char* def;
        const char* flagged;
        int frames;
    } s_sites[] = {
        {"avmwndd0.def", "eswind00.def", 8}, {"avmwmsn0.def", "eswind10.def", 8},
        {"avmwwhl0.def", "eswtr00.def", 8}, {"avmwwsn0.def", "eswtr10.def", 1},
        {"avtmyst0.def", "esmyst0.def", 14}, {"avtmystd0.def", "esmystd0.def", 14},
        {"avwrhswd.def", "eswrhswd.def", 1}, {"avwrhsmc.def", "eswrhsmc.def", 8},
        {"avwrhsor.def", "eswrhsor.def", 1}, {"avwrhssf.def", "eswrhssf.def", 12},
        {"avwrhscr.def", "eswrhscr.def", 8}, {"avwrhsgm.def", "eswrhsgm.def", 8},
        {"avwrhsgl.def", "eswrhsgl.def", 6}, {"avwrhsmt.def", "eswrhsmt.def", 7}
    };
    const bool on = capturesSites();
    for (int i = 0; i < sizeof(s_sites) / sizeof(s_sites[0]); ++i)
        for (int frame = 0; frame < s_sites[i].frames; ++frame) {
            char picture[32];
            sprintf(picture, "%s/0_%d", s_sites[i].flagged, frame);
            ResourceManager::RedirectFrame(s_sites[i].def, frame, on ? picture : NULL);
        }
}

bool flaggedSite(int type)
{
    return (type == MYSTICAL_GARDEN || type == WATER_WHEEL || type == WINDMILL || (type == Warehouse && plugins())) &&
        capturesSites();
}

int siteHolder(int object)
{
    std::map<int,int>::const_iterator shown = s_playbackOwners.find(object);
    const int holder = shown != s_playbackOwners.end() ? shown->second : read(SiteOwner, object) - 1;
    return holder >= 0 && holder < kNumPlayers ? holder : NO_PLAYER;
}

// View World can show terrain in the fog, but never the owner of an
// unexplored harvest. Use the same replay colour as the adventure map.
bool worldSiteFlag(int type, int object, bool explored, int& holder)
{
    if (!explored || !flaggedSite(type))
        return false;
    holder = siteHolder(object);
    return true;
}

// ERA_RuntimeServices.era 0x10007890: the entrance and the blocked tiles.
bool siteCovers(const NewmapCell* cell, int& holder)
{
    if (!capturesSites() || (cell->Passable && !cell->is_trigger))
        return false;
    const NewfullMap& map = gpGame->worldMap;
    for (int i = cell->ObjectCellList.size(); i--;) {
        const NewmapCell::TObjectCell& part = cell->ObjectCellList[i];
        const CObjectType& type = map.ObjectTypes[map.Objects[part.ObjectIndex].TypeID];
        const int bit = CObjectType::_getBitPos(part.CellX, part.CellY);
        if (!flaggedSite(type.Type) || (cell->is_trigger ? !type.TriggerMask[bit] : type.PassableMask[bit]))
            continue;
        holder = siteHolder(part.ObjectIndex);
        return true;
    }
    return false;
}

// WoG_Objects_Original.json, read by ERA_JsonOverrides. Its other names are the game's.
const char* objectName(int type, const char* name)
{
    if (!installed())
        return name;
    switch (type) {
    case OBSERVATORY:
        return "Observation deck";
    case TERRAIN_SKULL:
    case TERRAIN_SKULL_2:
        return "Bones";
    }
    return name;
}

// RMG_CustomizeObjectProperties at 0x40D052 and 0x415999.
const char* hintName(const NewmapCell* cell)
{
    if (plugins() && cell->type == ARTIFACT) {
        const int id = cell->GetArtifactIndex();
        if (id >= 0 && id < kNumArtifacts)
            return akArtifactTraits[id].m_name;
    }
    return gQuickViewText[cell->type];
}

// RMG_CustomizeObjectProperties at 0x4C1974: shrines of the fourth and fifth level.
int shrineLevel(const NewmapCell* cell, int level)
{
    if (!plugins() || cell->type != SHRINE1 || cell->objectIndex <= 0)
        return level;
    return cell->objectIndex > 4 ? 5 : cell->objectIndex + 1;
}

// The plugin has rules for the kinds above 0 of the first two shrines.
static bool ownShrine(const NewmapCell* cell)
{
    return plugins() && cell->objectIndex > 0 && (cell->type == SHRINE1 || cell->type == SHRINE2);
}

// 0x4C1A0E. The game has drawn a spell by then.
void chooseShrineSpell(NewmapCell* cell)
{
    if (ownShrine(cell) && cell->type == SHRINE2)
        cell->shrine_info.spell = SpellID((cell->objectIndex > kNumSpells ? kNumSpells : cell->objectIndex) - 1);
}

// 0x40D858, 0x40CAE5, 0x415439, 0x5EFA36
const char* kindName(const NewmapCell* cell)
{
    return plugins() ? placeName(cell->type, cell->objectIndex) : gQuickViewText[cell->type];
}

// 0x1002D0F0, 0x4C03B0. "skills.allowed.0", ".1" and so on have the numbers of the skills. The
// list ends at the first gap after a number, and is filled up to four from Pathfinding on:
//
//     allowed   7 14 -          7 14 0 1
//     allowed   - - 7 -         7 0 1 2
//     allowed   - - - ...       every skill, as in the game
//
// The skills that the map forbids stay forbidden. If fewer than four are left then, the original
// reads behind its list; here such a University teaches what the map allows.
void limitStudies(const NewmapCell* cell, std::bitset<kNumSecSkills>& skills)
{
    if (!plugins() || cell->objectIndex <= 0)
        return;
    std::bitset<kNumSecSkills> chosen;
    int i;
    for (i = 0; i < kNumSecSkills; ++i) {
        char key[32];
        sprintf(key, "skills.allowed.%d", i);
        int skill;
        if (placeNumber(cell->type, cell->objectIndex, key, skill)) {
            if (unsigned(skill) < kNumSecSkills)
                chosen.set(skill);
        } else if (chosen.any()) {
            break;
        }
    }
    if (i == kNumSecSkills)
        return;
    for (i = 0; chosen.count() < UNIVERSITY_SKILL_COUNT; ++i)
        chosen.set(i);
    chosen &= skills;
    if (chosen.count() >= UNIVERSITY_SKILL_COUNT)
        skills = chosen;
}

// 0x40DA24
const char* shrineHint(const NewmapCell* cell, const char* text)
{
    if (!ownShrine(cell))
        return text;
    if (cell->type == SHRINE2)
        return modText(placeKey(cell->type, cell->objectIndex) + ".text.hint");
    if (cell->type == SHRINE1 && cell->objectIndex == 3)
        text = "(Learn 4th level spell)";
    else if (cell->type == SHRINE1 && cell->objectIndex == 4)
        text = "(Learn 5th level spell)";
    return placeText(cell->type, cell->objectIndex, "text.hint", text);
}

void siteHint(const NewmapCell* cell, int player, bool popup)
{
    // The Pyramid gets its name before set_pyramid_help appends the visit status.
    if (cell && plugins()) {
        if (isPowerStone(cell))
            strcpy(gText, Wog::powerStoneName(cell->objectIndex));
        else if (isSphinx(cell))
            strcpy(gText, wogText(Wog::SphinxName));
        else if (player >= 0 && player < kNumPlayers)
            abyssHint(gText, cell, gpGame->GetHero(gpGame->player[player].currHero), player, popup);
    }
    if (!cell || !cell->is_trigger || cell->object_type_index < 0 || unsigned(player) >= kNumPlayers)
        return;
    int id = cell->object_type_index;
    const char* suffix = NULL;
    if (capturesSites() && siteKind(cell) >= 0) {
        int owner = read(SiteOwner, id) - 1;
        if (owner >= 0 && owner < kNumPlayers && !gpGame->playerDead[owner])
            suffix = gOwnedByColor[owner];
    }
    if (suffix && *suffix && strlen(gText) + strlen(suffix) + 4 < sizeof(gText)) {
        strcat(gText, popup ? "\n" : " - ");
        strcat(gText, suffix);
    }
}
}
