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
#include "objecttype.h"
#include "era_rule_host.h"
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
#include "era_hooks.h"
#include "era_beasts.h"
#include "era_gear.h"
#include "era_mixed.h"
#include "era_abyss.h"
#include "era_lang.h"
#include "era_fate.h"
#include "era_landmarks.h"
#include "era_cells.h"
#include "era_wog_text.h"
#include "seerhut.h"
#include "events.h"
#include "textresource.h"
#include "era_creatures.h"
#include "era_calendar.h"
#include "kbwin.h"
#include "creature_bank_types.h"
#include "era_store.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <map>
#include <string.h>

extern const TTextResource* AdventureEventText;

namespace Era {
int concealedDays(const hero& who)
{
    return unsigned(who.id) < kNumHeroes ? max(0, read(CoverExpiry, who.id) - gpGame->get_current_turn()) : 0;
}

void conceal(hero& who, int days)
{
    store(CoverExpiry, who.id, days ? gpGame->get_current_turn() + days : 0);
}

bool covered(const hero* who)
{
    return who && concealedDays(*who) > 0;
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
    return cell && cell->type == HERO && cell->extraInfo < kNumHeroes &&
           hiddenByCover(gpGame->GetHero(cell->GetHeroId()),observer);
}

// Terrain -1 accepts any template. If no template suits the terrain, take
// the last one of the subtype.
static const CObjectType* templateFor(int kind, int subtype, int terrain = eTerrainNone)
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

bool sitePicture(TAdventureObjectType kind, const SiteShape& site, TObjectType& picture)
{
    const int id = site.id;
    std::string mask(site.sprite);
    mask.replace(mask.rfind('.'), 4, ".msk");
    if (!ResourceManager::PointToSpriteResource(site.sprite) || !ResourceManager::PointToSpriteResource(mask.c_str()))
        return false;
    picture.setImageName(site.sprite).setType(kind).setExtra(id).setBUnderlay(false);
    if (picture.getWidth() < unsigned(site.width) || picture.getHeight() < unsigned(site.height) ||
        picture.getWidth() > OBJECT_MASK_WIDTH || picture.getHeight() > OBJECT_MASK_HEIGHT)
        return false;
    // The top-left grid is aligned to the bottom right corner of the DEF.
    // A closed cell has to belong to the sprite's placement mask.
    for (int y = 0; y < site.height; ++y)
        for (int x = 0; x < site.width; ++x) {
            const char cell = site.cells[site.height - 1 - y][site.width - 1 - x];
            if (cell == '.') continue;
            if (!picture.getBCellPlaced(x, y)) return false;
            picture.setBCellPassable(x, y, false);
            if (cell == '@') picture.setBCellTrigger(x, y, true);
        }
    if (!picture.hasTrigger())
        return false;
    picture.setRecommendedTerrainMask(TTerrainMask().set());
    return true;
}

bool addSiteTemplate(TAdventureObjectType kind, const SiteShape& site)
{
    TObjectType picture;
    if (!sitePicture(kind, site, picture))
        return false;
    std::vector<CObjectType>& types = gpGame->worldMap.m_objectTypeTemplates[kind];
    types.push_back(CObjectType(picture));
    types.back().m_mapTypeId = -1;
    return true;
}

// The Site library already routes hints, AI values and visits by landmark.
// New names share that dispatch with the stock scripted buildings.
static std::map<int, std::string> landmarkNames;

const char* landmarkName(int id)
{
    std::map<int, std::string>::const_iterator found = landmarkNames.find(id);
    return found == landmarkNames.end() ? NULL : found->second.c_str();
}

bool installLandmarks()
{
    const Rules::Api* api = Rules::active();
    for (unsigned index = 0; ; ++index) {
        const Landmark* place = api->game->landmark(api->session, index);
        if (!place) return true;
        const int id = place->site.id;
        if (hasTemplate(PYRAMID, id) || !addSiteTemplate(PYRAMID, place->site)) {
            report(("Cannot install " + std::string(place->name) + " with " + place->site.sprite +
                    ". Check its sprite, mask, footprint and other landmarks.").c_str());
            return false;
        }
        landmarkNames[id] = place->name;
    }
}

void restoreLandmarks()
{
    if (landmarkNames.empty()) return;
    std::vector<CObjectType>& types = gpGame->worldMap.m_objectTypeTemplates[PYRAMID];
    types.resize(types.size() - landmarkNames.size());
    landmarkNames.clear();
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
    return placeSite(cell, type_point(point.x + left, point.y + up, point.z), kind, subtype, eTerrainNone, extra, change);
}

// UN:I places the same 79/7 as a map author. Placing crystals first
// would leave an extra type and shift every later type in the save.
bool placeMithril(NewmapCell* cell, const type_point& point, int bars)
{
    return replaceSite(cell, point, RESOURCE, CatalogResourceMithril, bars, EraseAndPlace);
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

static const char* const s_reassigned = "mines.reassigned";

bool reassignedMines() { return Store::get(s_reassigned, Store::ScopeGame, 0) != 0; }

void reassignMine(int index, int resource)
{
    gpGame->minePool[index].type = char(resource);
    Store::set(s_reassigned, Store::ScopeGame, 0, true);
    refreshMinePicture(index);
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
            const bool terrain = Catalog::terrainLand(cell.GroundSet) && cell.type != EVENT;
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
    setup.bCustomBuildings = setup.bCustomArmies = setup.bCustomName = true;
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
    setup.bIsGrouped = false;
    setup.townArmy.Initialize();
    addTown(gate,setup);
}

JoinPreview previewJoin(const hero* who, const NewmapCell& cell, const type_point& point)
{
    // Match DoWanderingMonsterResult up to its offer, without applying
    // changes to the real troops on a right click.
    NewmapCell view = cell;
    if (plugins())
        view.monster_info.never_flee = standsGround(view, point);
    JoinPreview r;
    r.free = joinsFree(view, point, who);
    r.disposition = view.monster_info.disposition;
    r.neverFlee = view.monster_info.never_flee != 0;
    r.diplomacy = who ? diplomacy(*who) : 0;
    if (plugins() && who && unsigned(who->playerOwner) < kNumPlayers &&
        gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY && gpGame->IsHuman(who->playerOwner))
        r.diplomacy = min(r.diplomacy + 1, int(eMasteryExpert));
    return r;
}

// The places whose owner gets a harvest.
enum { NoSite = -1, GardenSite, WheelSite, WindmillSite, WarehouseSite };

static int siteKind(const NewmapCell* cell)
{
    switch (cell->type) {
    case MYSTICAL_GARDEN: return GardenSite;
    case WATER_WHEEL: return WheelSite;
    case WINDMILL: return WindmillSite;
    case Warehouse: return plugins() ? WarehouseSite : NoSite;
    default: return NoSite;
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
enum { SiteChangeCount, SiteMoves, SiteNumber, SiteBefore, SiteAfter, SiteFields = SiteAfter };

static void recordSiteChange(int id, int before, int after)
{
    if (gbInReplay || before == after)
        return;
    int count = read(SiteReplay, SiteChangeCount);
    int row = count * SiteFields;
    store(SiteReplay, row + SiteMoves, gpGame->recordedEventCount() + 1);
    store(SiteReplay, row + SiteNumber, id + 1);
    store(SiteReplay, row + SiteBefore, before + 1);
    store(SiteReplay, row + SiteAfter, after + 1);
    store(SiteReplay, SiteChangeCount, count + 1);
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
    const int count = read(SiteReplay, SiteChangeCount);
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
        store(SiteReplay, SiteChangeCount, kept);
}

// A replay changes the flag and radar colour without taking the harvest
// from the actual owner. Multiple changes between two moves unwind in the
// opposite order to the visits.
static std::map<int,int> s_playbackOwners;
static int s_nextChange, s_changeCount;

void beginSiteReplay()
{
    s_playbackOwners.clear();
    s_nextChange = s_changeCount = read(SiteReplay, SiteChangeCount);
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

void snapshotHarvest(HarvestView& e, const NewmapCell& cell)
{
    e.resource = const_no_resource;
    e.amount = 0;
    e.active = e.cached = false;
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
            e.resource = CatalogResourceMithril;
            e.amount = bars;
            e.cached = true;
        }
    }
    e.active = true;
}

// The site counts as visited even when the stock does not fit.
bool collectHarvest(const HarvestView& e, NewmapCell& cell, int receiver)
{
    if (cell.type == Warehouse) {
        if (e.resource != NUM_RESOURCES && gpGame->player[receiver].resources[e.resource] > INT_MAX-e.amount)
            return false;
        emptyWarehouse(&cell,receiver);
        return true;
    }
    if (cell.type == MYSTICAL_GARDEN) {
        if (unsigned(cell.GetItemId()) < 32)
            gpGame->player[receiver].MysticalGardenFlags |= 1UL << cell.GetItemId();
    } else {
        cell.SetCellVisited(receiver);
    }
    if (!e.amount)
        return true;
    if (e.cached) {
        const int now = read(Mithril,receiver);
        store(MithrilCache,cell.object_type_index,0);
        store(Mithril,receiver,now > INT_MAX-e.amount ? INT_MAX : now+e.amount);
    } else {
        if (unsigned(e.resource) >= NUM_RESOURCES)
            return false;
        i32& stock = gpGame->player[receiver].resources[e.resource];
        if (stock > INT_MAX-e.amount)
            return false;
        stock += e.amount;
    }
    if (cell.type == MYSTICAL_GARDEN)
        cell.SetGardenEmpty();
    else if (cell.type == WATER_WHEEL)
        cell.set_wheel_gold(0);
    else
        cell.set_windmill(cell.get_windmill_resource(),0);
    return true;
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
    return cell->objectIndex > CatalogShrineFifthLevel ? MAX_SPELL_LEVEL : cell->objectIndex + 1;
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
    if (cell->type == SHRINE1 && cell->objectIndex == CatalogShrineFourthLevel)
        text = "(Learn 4th level spell)";
    else if (cell->type == SHRINE1 && cell->objectIndex == CatalogShrineFifthLevel)
        text = "(Learn 5th level spell)";
    return placeText(cell->type, cell->objectIndex, "text.hint", text);
}

// The Power Stones look like chests and are subtypes of them.
static bool isPowerStone(const NewmapCell* cell)
{
    return cell->type == TREASURE_CHEST && Catalog::chestPowerStone(cell->objectIndex);
}

void siteHint(const NewmapCell* cell, int player, bool popup)
{
    // The Pyramid gets its name before set_pyramid_help appends the visit status.
    if (cell && plugins()) {
        if (isPowerStone(cell))
            strcpy(gText, Wog::powerStoneName(cell->objectIndex));
        else if (isSphinx(cell))
            strcpy(gText, wogText(Wog::SphinxName));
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
