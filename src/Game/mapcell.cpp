#include "era.h"
#include "era_creature_bank.h"
#include "era_calendar.h"
#include "era_dwelling_types.h"
#include "era_town_looks.h"
#include "era_gear.h"
#include "text.h"
#include "objnames.h"

#include <algorithm>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "platform.h"

#include "hero.h"
#include "terrain.h"
#include "mapcell.h"
#include "mapformat.h"
#include "map_io.h"

#include "advmgr_objects.h"
#include "creaturegenerator.h"
#include "csprite.h"
#include "game.h"
#include "seerhut.h"
#include "global.h"
#include "hdoptions.h"
#include "objecttype.h"
#include "era_landmarks.h"
#include "era_generation.h"
#include "era_garrison.h"
#include "era_maps.h"
#include "kb.h"
#include "misc.h"
#include "newgame.h"
#include "resourcemanager.h"
#include "smackmgr.h"
#include "Platform/Notice.h"
#include "Platform/Rect.h"
#include "messages.h"

void ExtraInfoUnion::SetCellVisited(i16 player)
{
    if (player >= 0 && player < kNumPlayers) {
        i32 team = gpGame->GetTeam(player);

        for (i32 x = 0; x < kNumPlayers; ++x) {
            if (gpGame->sMapHeader.teamInfo[x] == team)
                item_id.visited_bits |= 1 << x;
        }
    }
}

i32 NewfullMap::readTimedEventList(TAbstractFile* infile, i32 mapVersion)
{
    i32 x;
    i32 int_buffer;
    i32 count;
    i32 err;

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count != sizeof(int_buffer) || int_buffer < 0)
        return -1;

    TimedEventList.clear();
    for (x = 0; x < int_buffer; ++x) {
        TTimedEvent event;
        err = event.Read(infile, mapVersion);
        if (err < 0)
            return -1;
        TimedEventList.push_back(event);
    }
    return 0;
}

// A map event starts with its editor name and message. Only the message
// survives in a saved game. Map days start at zero. The record ends
// with sixteen reserved bytes.
i32 TTimedEvent::Read(TAbstractFile* infile, i32 mapVersion)
{
    std::string throwAway;
    i32 count;
    if (NewSMapHeader::readString(infile, throwAway) < 0 ||
        NewSMapHeader::readString(infile, Message) < 0)
        return -1;

    count = infile->read(ResQty, sizeof(ResQty));
    if (count < sizeof(ResQty)) {
        return -1;
    }
    count = infile->read(&PlayerFlags, sizeof(PlayerFlags));
    if (count < sizeof(PlayerFlags)) {
        return -1;
    }

    if (mapVersion >= MAP_FORMAT_SHADOW_OF_DEATH) {
        m_applyToHuman = read_char(infile) != 0;
    } else {
        m_applyToHuman = 1;
    }

    count = infile->read(&ApplyToComputer, sizeof(ApplyToComputer));
    if (count < sizeof(ApplyToComputer)) {
        return -1;
    }
    count = infile->read(&FirstTime, sizeof(FirstTime));
    if (count < sizeof(FirstTime)) {
        return -1;
    }
    ++FirstTime;
    count = infile->read(&Interval, sizeof(Interval));
    if (count < sizeof(Interval)) {
        return -1;
    }

    char padding[kNumTimedEventReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding)) {
        return -1;
    }
    return 0;
}

i32 NewfullMap::saveTimedEventList(TAbstractFile* outfile)
{
    i32 x;
    i32 int_buffer;
    i32 count;
    i32 err;

    int_buffer = TimedEventList.size();
    count = outfile->write(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    for (x = 0; x < TimedEventList.size(); ++x) {
        err = TimedEventList[x].Save(outfile);
        if (err < 0)
            return -1;
    }
    return 0;
}

i32 TTimedEvent::Save(TAbstractFile* outfile)
{
    i32 count;

    count = game::saveString(outfile, Message);
    if (count < 0) {
        return -1;
    }
    count = outfile->write(ResQty, sizeof(ResQty));
    if (count < sizeof(ResQty)) {
        return -1;
    }
    count = outfile->write(&PlayerFlags, sizeof(PlayerFlags));
    if (count < sizeof(PlayerFlags)) {
        return -1;
    }

    write_char(outfile, m_applyToHuman);

    count = outfile->write(&ApplyToComputer, sizeof(ApplyToComputer));
    if (count < sizeof(ApplyToComputer)) {
        return -1;
    }
    count = outfile->write(&FirstTime, sizeof(FirstTime));
    if (count < sizeof(FirstTime)) {
        return -1;
    }
    count = outfile->write(&Interval, sizeof(Interval));
    if (count < sizeof(Interval)) {
        return -1;
    }
    return 0;
}

i32 NewfullMap::loadTimedEventList(TAbstractFile* infile, i32 saveVersion)
{
    i32 x;
    i32 int_buffer;
    i32 count;
    i32 err;

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count != sizeof(int_buffer) || int_buffer < 0)
        return -1;

    TimedEventList.clear();
    for (x = 0; x < int_buffer; ++x) {
        TTimedEvent event;
        err = event.Load(infile, saveVersion);
        if (err < 0)
            return -1;
        TimedEventList.push_back(event);
    }
    return 0;
}

i32 TTimedEvent::Load(TAbstractFile* infile, i32 saveVersion)
{
    i32 count;

    count = game::loadString(infile, Message);
    if (count < 0) {
        return -1;
    }
    count = infile->read(ResQty, sizeof(ResQty));
    if (count < sizeof(ResQty)) {
        return -1;
    }
    count = infile->read(&PlayerFlags, sizeof(PlayerFlags));
    if (count < sizeof(PlayerFlags)) {
        return -1;
    }

    if (saveVersion >= SAVE_FORMAT_TIMED_EVENT_HUMANS) {
        m_applyToHuman = read_char(infile) != 0;
    } else {
        m_applyToHuman = 1;
    }

    count = infile->read(&ApplyToComputer, sizeof(ApplyToComputer));
    if (count < sizeof(ApplyToComputer)) {
        return -1;
    }
    count = infile->read(&FirstTime, sizeof(FirstTime));
    if (count < sizeof(FirstTime)) {
        return -1;
    }
    count = infile->read(&Interval, sizeof(Interval));
    if (count < sizeof(Interval)) {
        return -1;
    }
    return 0;
}

i32 TTownEvent::Read(TAbstractFile* infile, i32 mapVersion)
{
    u8 inBuf[(TOWN_EVENT_BUILDING_SLOTS + 7) / 8];
    i32 count;
    char padding[kNumTownEventReserved];

    if (TTimedEvent::Read(infile, mapVersion) < 0)
        return -1;

    count = infile->read(inBuf, sizeof(inBuf));
    if (count < sizeof(inBuf)) {
        return -1;
    }
    memcpy(&BuildBuildings, inBuf, sizeof(inBuf));

    count = infile->read(generatorBonuses, sizeof(generatorBonuses));
    if (count < sizeof(generatorBonuses)) {
        return -1;
    }

    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding)) {
        return -1;
    }
    return 0;
}

i32 NewfullMap::saveTownEventList(TAbstractFile* outfile)
{
    i32 x;
    i32 int_buffer;
    i32 count;
    i32 err;

    int_buffer = TownEventList.size();
    count = outfile->write(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    for (x = 0; x < TownEventList.size(); ++x) {
        err = TownEventList[x].Save(outfile);
        if (err < 0)
            return -1;
    }
    return 0;
}

i32 TTownEvent::Save(TAbstractFile* outfile)
{
    i32 count;

    if (TTimedEvent::Save(outfile) < 0)
        return -1;
    count = outfile->write(&TownNum, sizeof(TownNum));
    if (count < sizeof(TownNum)) {
        return -1;
    }
    count = outfile->write(&BuildBuildings, sizeof(BuildBuildings));
    if (count < sizeof(BuildBuildings)) {
        return -1;
    }
    count = outfile->write(generatorBonuses, sizeof(generatorBonuses));
    if (count < sizeof(generatorBonuses)) {
        return -1;
    }
    return 0;
}

i32 NewfullMap::loadTownEventList(TAbstractFile* infile, i32 saveVersion)
{
    i32 x;
    i32 int_buffer;
    i32 count;
    i32 err;

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count != sizeof(int_buffer) || int_buffer < 0)
        return -1;

    TownEventList.clear();
    for (x = 0; x < int_buffer; ++x) {
        TTownEvent event;
        err = event.Load(infile, saveVersion);
        if (err < 0)
            return -1;
        TownEventList.push_back(event);
    }
    return 0;
}

i32 TTownEvent::Load(TAbstractFile* infile, i32 saveVersion)
{
    i32 count;

    if (TTimedEvent::Load(infile, saveVersion) < 0)
        return -1;
    count = infile->read(&TownNum, sizeof(TownNum));
    if (count < sizeof(TownNum)) {
        return -1;
    }
    count = infile->read(&BuildBuildings, sizeof(BuildBuildings));
    if (count < sizeof(BuildBuildings)) {
        return -1;
    }
    count = infile->read(generatorBonuses, sizeof(generatorBonuses));
    if (count < sizeof(generatorBonuses)) {
        return -1;
    }
    return 0;
}

CObject* NewmapCell::TObjectCell::get_object() const
{
    return &gpGame->worldMap.Objects[ObjectIndex];
}

NewmapCell* NewmapCell::get_trigger_cell()
{
    if (is_trigger)
        return this;

    if (type == NOTHING || type == ANCHOR_POINT || type == EVENT
        || type == HOLY_GRAIL)
        return NULL;

    if (object_type_index < 0
        || object_type_index >= gpGame->worldMap.Objects.size())
        return NULL;

    CObject* object = &gpGame->worldMap.Objects[object_type_index];
    type_point location = object->get_trigger();

    if (location.x < 0)
        return NULL;
    return gpGame->get_cell(location);
}

TAdventureObjectType NewmapCell::get_map_object() const
{
    if (type == HERO) {
        const hero* current_hero = gpGame->GetHero(GetHeroId());
        return current_hero->get_obscured_object();
    }
    if (type == BOAT) {
        const boat* current_boat = gpGame->GetBoat(extraInfo);
        return current_boat->get_obscured_object();
    }
    return type;
}

u32 NewmapCell::get_map_extraInfo() const
{
    if (type == HERO) {
        const hero* current_hero = gpGame->GetHero(GetHeroId());
        return current_hero->get_obscured_extra_info();
    }
    if (type == BOAT) {
        const boat* current_boat = gpGame->GetBoat(extraInfo);
        return current_boat->get_obscured_extra_info();
    }
    return extraInfo;
}

bool NewmapCell::cell_is_trigger() const
{
    if (type == HERO) {
        const hero* current_hero = gpGame->GetHero(GetHeroId());
        return current_hero->get_obscured_trigger();
    }
    if (type == BOAT) {
        const boat* current_boat = gpGame->GetBoat(extraInfo);
        return current_boat->get_obscured_trigger();
    }
    return is_trigger;
}

bool NewmapCell::is_diggable() const
{
    if (GroundSet == eTerrainWater || GroundSet == eTerrainRock)
        return false;
    if (!Passable)
        return false;

    TAdventureObjectType object_type = get_map_object();
    if (object_type != ANCHOR_POINT && object_type != HOLY_GRAIL
        && object_type != NOTHING)
        return false;
    if (object_type == ANCHOR_POINT) {
        for (i32 i = 0; i < ObjectCellList.size(); ++i) {
            if (ObjectCellList[i].get_object()->get_type() == TERRAIN_HOLE)
                return false;
        }
    }
    return true;
}

const bool NewmapCell::HasTriggerableEvent() const
{
    if (type == EVENT) {
        if (gpCurPlayer->IsLocalHuman()
            && (event_info.allow_player & giCurPlayerBit))
            return true;

        if (!gpCurPlayer->IsLocalHuman()
            && event_info.allow_computer
            && (event_info.allow_player & giCurPlayerBit))
            return true;
    }
    return false;
}

// An anti-magic garrison (subtype 1) takes precedence over other
// terrain at its entrance. When a hero stands there, obscure_cell
// changes the type to HERO but leaves the subtype in objectIndex.
TAdventureObjectType NewmapCell::get_special_terrain() const
{
    if (type == HERO && is_trigger) {
        const hero* our_hero = gpGame->GetHero(GetHeroId());
        if (our_hero->get_obscured_object() == GARRISON
                && our_hero->obscured_is_trigger()
                && objectIndex == GARRISON_ANTI_MAGIC)
            return GARRISON;
    }

    if (type == GARRISON
            && is_trigger
            && objectIndex == GARRISON_ANTI_MAGIC)
        return GARRISON;

    for (i32 i = ObjectCellList.size(); i-- > 0;) {
        CObject* object = ObjectCellList[i].get_object();
        CObjectType* object_type = object->get_object_type_ptr();
        if (object_type->Type == CURSED_GROUND
                || object_type->Type == MAGIC_PLAINS
                || object_type->Type == HOLY_GROUND
                || object_type->Type == EVIL_FOG
                || object_type->Type == CLOVER_FIELD_2
                || object_type->Type == FAVORABLE_WINDS
                || object_type->Type == LUCID_POOLS
                || object_type->Type == FIERY_FIELDS
                || object_type->Type == ROCKLANDS
                || object_type->Type == MAGIC_CLOUDS)
            return object_type->Type;
    }
    return NOTHING;
}

// Only five of the special terrain objects affect spell mastery.
TSpecialTerrainType NewmapCell::spellMasteryTerrain(TAdventureObjectType terrain)
{
    switch (terrain) {
    case MAGIC_PLAINS:
        return MAGIC_TERRAIN_MAGIC_PLAINS;
    case LUCID_POOLS:
        return MAGIC_TERRAIN_LUCID_POOLS;
    case FIERY_FIELDS:
        return MAGIC_TERRAIN_FIERY_FIELDS;
    case ROCKLANDS:
        return MAGIC_TERRAIN_ROCKLANDS;
    case MAGIC_CLOUDS:
        return MAGIC_TERRAIN_MAGIC_CLOUDS;
    default:
        return MAGIC_TERRAIN_INVALID;
    }
}

TSpecialTerrainType NewmapCell::get_special_magic_terrain() const
{
    return spellMasteryTerrain(get_special_terrain());
}

NewfullMap::NewfullMap()
    : cellData(NULL)
{
}

NewfullMap::~NewfullMap()
{
    Close();

    u32 i;

    for (i = 0; i < Sprites.size(); ++i)
        ResourceManager::Dispose(Sprites[i]);
    Sprites.clear();
}

// Init reuses the map's sprites. Only the destructor releases them.
void NewfullMap::Close()
{
    if (cellData) {
        delete[] cellData;
        cellData = NULL;
    }

    for (u32 i = 0; i < m_quests.size(); ++i)
        delete m_quests[i];
    m_quests.clear();
}

void NewfullMap::Init(i32 size, bool two_layers)
{
    Size = size;
    HasTwoLevels = two_layers;

    Close();

    i32 MapExtraSize = Size * Size * ((two_layers != 0) + 1);
    cellData = new NewmapCell[MapExtraSize];

    if (mapExtra)
        delete[] mapExtra;
    mapExtra = new u16[MapExtraSize];
    memset(mapExtra, 0, MapExtraSize * sizeof(*mapExtra));
}

// The map body follows the scenario header and its optional records
// (disabled items, rumours, hero settings) in the scenario file:
//
//   surface layer -> [underground layer] -> object templates
//   -> objects -> timed events
//
// Each layer is Size x Size cells of seven bytes, row by row.
i32 NewfullMap::Read(TAbstractFile* infile, i32 size, bool two_layers,
                     i32 mapVersion)
{
    i32 count;

    if (!canPlaySize(size))
        return -1;
    Init(size, two_layers);

    count = readMapLayer(infile, size, 0);
    if (count < 0)
        return -1;
    if (two_layers) {
        count = readMapLayer(infile, size, 1);
        if (count < 0)
            return -1;
    }

    IncProgressBar(true);

    ObjectTypes.clear();
    Objects.clear();
    m_randomDwellings.clear();
    CustomTreasureList.clear();
    CustomMonsterList.clear();
    BlackBoxList.clear();
    SeerHutList.clear();
    m_questGuardList.clear();
    TimedEventList.clear();
    TownEventList.clear();
    m_heroPlaceholders.clear();
    gpGame->townPool.clear();
    gpGame->townExtraPool.clear();
    gpGame->signPool.clear();
    gpGame->minePool.clear();
    gpGame->generatorPool.clear();
    gpGame->garrisonPool.clear();
    gpGame->boatPool.clear();
    gpGame->BlackMarkets.clear();
    gpGame->university_pool.clear();
    gpGame->creature_banks.clear();

    count = readMapObjects(infile, mapVersion);
    if (count < 0)
        return -1;
    count = readTimedEventList(infile, mapVersion);
    if (count < 0)
        return -1;

    update_random_generators();

    if (placeObjects() < 0)
        return -1;

    update_shipyards();
    return 0;
}

i32 NewfullMap::SaveSeerList(TAbstractFile* outfile)
{
    u32 i;
    if (SeerHutList.size() > USHRT_MAX)
        return -1;
    u16 listSize = static_cast<u16>(SeerHutList.size());
    i32 count = outfile->write(&listSize, sizeof(listSize));
    if (count < sizeof(listSize))
        return -1;
    for (i = 0; i < SeerHutList.size(); ++i)
        SeerHutList[i].save(outfile);
    return 0;
}

// Register the huts' quests with the map so Close can delete them.
i32 NewfullMap::LoadSeerList(TAbstractFile* infile, i32 saveVersion)
{
    i32 hutIndex;
    i16 seerCount;
    i32 count;

    count = infile->read(&seerCount, sizeof(seerCount));
    if (count < sizeof(seerCount))
        return -1;

    SeerHutList.resize(static_cast<u16>(seerCount));
    for (hutIndex = 0; hutIndex < SeerHutList.size(); ++hutIndex) {
        SeerHutList[hutIndex].load(infile, saveVersion);
        type_quest* quest = SeerHutList[hutIndex].get_quest();
        if (quest)
            m_quests.push_back(quest);
    }
    return 0;
}

void NewfullMap::save_quest_guards(TAbstractFile* outfile)
{
    i32 i;
    write_ushort(outfile, m_questGuardList.size());
    for (i = 0; i < m_questGuardList.size(); ++i)
        m_questGuardList[i].save(outfile);
}

// Saved games from version 25 onward store quest guards after seer huts.
void NewfullMap::load_quest_guards(
    TAbstractFile* infile, i32 saveVersion)
{
    i32 i;
    i32 count = read_ushort(infile);
    m_questGuardList.resize(count);
    for (i = 0; i < count; ++i) {
        m_questGuardList[i].load(infile, saveVersion);
        type_quest* quest = m_questGuardList[i].get_quest();
        if (quest)
            m_quests.push_back(quest);
    }
}

i32 NewfullMap::Load(TAbstractFile* infile, i32 size, bool two_layers,
                     i32 saveVersion)
{
    i32 count;

    if (!canPlaySize(size))
        return -1;
    Init(size, two_layers);

    count = loadMapLayer(infile, size, 0, saveVersion);
    if (count < 0)
        return -1;
    if (two_layers) {
        count = loadMapLayer(infile, size, 1, saveVersion);
        if (count < 0)
            return -1;
    }

    IncProgressBar(true);

    ObjectTypes.clear();
    Objects.clear();
    m_randomDwellings.clear();
    m_heroPlaceholders.clear();
    CustomTreasureList.clear();
    CustomMonsterList.clear();
    BlackBoxList.clear();
    SeerHutList.clear();
    m_questGuardList.clear();
    TimedEventList.clear();
    TownEventList.clear();
    gpGame->townPool.clear();
    gpGame->townExtraPool.clear();
    gpGame->signPool.clear();
    gpGame->minePool.clear();
    gpGame->generatorPool.clear();
    gpGame->garrisonPool.clear();
    gpGame->boatPool.clear();
    gpGame->university_pool.clear();
    gpGame->creature_banks.clear();

    count = loadMapObjects(infile);
    if (count < 0)
        return -1;
    // Cells precede the object table in a save. Only now can the loader
    // check the trigger and the other objects sharing each square.
    const i32 cells = Size * Size * GetNumLevels();
    for (i32 i = 0; i < cells; ++i) {
        const NewmapCell& c = cellData[i];
        if (c.object_type_index >= 0 && u32(c.object_type_index) >= Objects.size())
            return -1;
        for (u32 j = 0; j < c.ObjectCellList.size(); ++j)
            if (c.ObjectCellList[j].ObjectIndex >= Objects.size())
                return -1;
    }
    count = loadBlackBoxList(infile, saveVersion);
    if (count < 0)
        return -1;
    count = loadTreasureList(infile);
    if (count < 0)
        return -1;
    count = loadMonsterList(infile);
    if (count < 0)
        return -1;

    count = LoadSeerList(infile, saveVersion);
    if (count < 0)
        return -1;

    if (saveVersion >= SAVE_FORMAT_FIRST_AB)
        load_quest_guards(infile, saveVersion);

    count = loadTimedEventList(infile, saveVersion);
    if (count < 0)
        return -1;
    count = loadTownEventList(infile, saveVersion);
    if (count < 0)
        return -1;

    IncProgressBar(true);
    return 0;
}

// The five custom lists have two-byte counts. Object and event lists
// have four-byte counts.
i32 NewfullMap::Save(TAbstractFile* outfile, i32 size, bool two_layers)
{
    if (!cellData || size != Size || two_layers != HasTwoLevels)
        return -1;
    i32 count;
    count = saveMapLayer(outfile, size, 0);
    if (count < 0)
        return -1;
    if (two_layers) {
        count = saveMapLayer(outfile, size, 1);
        if (count < 0)
            return -1;
    }
    count = saveMapObjects(outfile);
    if (count < 0)
        return -1;

    count = saveBlackBoxList(outfile);
    if (count < 0)
        return -1;
    count = saveTreasureList(outfile);
    if (count < 0)
        return -1;
    count = saveMonsterList(outfile);
    if (count < 0)
        return -1;

    count = SaveSeerList(outfile);
    if (count < 0)
        return -1;
    if (m_questGuardList.size() > USHRT_MAX)
        return -1;
    save_quest_guards(outfile);

    count = saveTimedEventList(outfile);
    if (count < 0)
        return -1;
    count = saveTownEventList(outfile);
    if (count < 0)
        return -1;
    return 0;
}

// Each .h3m cell stores three pairs of surface and image indices followed
// by a flag byte. Bits 0 to 5 flip the images and bit 6 marks the coast.
// A saved game also stores the flags and objects derived from this data.
i32 NewfullMap::readMapLayer(TAbstractFile* infile, i32 size, i32 layer)
{
    NewmapCell* c = cell(0, 0, layer);
    i32 y;
    i32 x;
    i32 count;

    for (y = 0; y < size; ++y) {
        for (x = 0; x < size; ++x) {
            char char_buffer;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->GroundSet = static_cast<TTerrainType>(char_buffer);
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->GroundIndex = char_buffer;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RiverSet = static_cast<TRiverType>(char_buffer);
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RiverIndex = char_buffer;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RoadSet = static_cast<TRoadType>(char_buffer);
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RoadIndex = char_buffer;

            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->GroundFlippedHorizontal = (char_buffer & kCellHFlipped) != 0;
            c->GroundFlippedVertical = (char_buffer & kCellVFlipped) != 0;
            c->RiverFlippedHorizontal = (char_buffer & kCellRiverHFlipped) != 0;
            c->RiverFlippedVertical = (char_buffer & kCellRiverVFlipped) != 0;
            c->RoadFlippedHorizontal = (char_buffer & kCellRoadHFlipped) != 0;
            c->RoadFlippedVertical = (char_buffer & kCellRoadVFlipped) != 0;

            if ((char_buffer & kCellBeachBorder) && c->GroundSet != eTerrainWater) {
                c->IsBeachBorder = 1;
                c->type = ANCHOR_POINT;
                c->is_trigger = 0;
            }

            c->Passable = 1;
            c->IsBlocked = 0;
            if (c->GroundSet == eTerrainRock) {
                c->Passable = 0;
                c->IsBlocked = 1;
            }

            // Frame 20 plays the shore sound but gets no beach flag here.
            if (c->GroundSet == eTerrainWater
                && c->GroundIndex < 20)
                c->IsBeachBorder = 1;

            if (c->GroundSet == eTerrainWater
                || c->GroundSet == eTerrainLava
                || c->RiverSet != eRiverNone || c->RoadSet != eRoadNone)
                c->Animated = 1;

            ++c;
        }
    }
    return size * size;
}

// A saved cell takes 22 bytes plus four for each entry of its object
// list. loadMapLayer reads the same fields in the same order.
//
//   0  1  2  3  4  5  6    8    10   12   14     18     22
//   +--+--+--+--+--+--+----+----+----+----+------+------+---------
//   |G |g |R |r |D |d |flag|type|obj |otyp|extra |count | entries
//   +--+--+--+--+--+--+----+----+----+----+------+------+---------
//
// G g, R r, D d: ground, river and road set and image. flag is
// cellFlags, obj the object index, otyp the object type index and
// extra the cell's extraInfo word.
i32 NewfullMap::saveMapLayer(TAbstractFile* outfile, i32 size, i32 layer)
{
    NewmapCell* c = cell(0, 0, layer);
    i32 y;
    i32 x;
    i32 count;
    char char_buffer;
    i32 int_buffer;
    u16 ushort_buffer;
    i16 short_buffer;
    u32 ulong_buffer;

    for (y = 0; y < size; ++y) {
        for (x = 0; x < size; ++x) {
            char_buffer = c->GroundSet;
            count = outfile->write(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            char_buffer = c->GroundIndex;
            count = outfile->write(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            char_buffer = c->RiverSet;
            count = outfile->write(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            char_buffer = c->RiverIndex;
            count = outfile->write(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            char_buffer = c->RoadSet;
            count = outfile->write(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            char_buffer = c->RoadIndex;
            count = outfile->write(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;

            ushort_buffer = c->cellFlags;
            count = outfile->write(&ushort_buffer, sizeof(ushort_buffer));
            if (count < sizeof(ushort_buffer))
                return -1;
            ushort_buffer = c->type;
            count = outfile->write(&ushort_buffer, sizeof(ushort_buffer));
            if (count < sizeof(ushort_buffer))
                return -1;
            short_buffer = c->objectIndex;
            count = outfile->write(&short_buffer, sizeof(short_buffer));
            if (count < sizeof(short_buffer))
                return -1;
            ushort_buffer = static_cast<u16>(c->object_type_index);
            count = outfile->write(&ushort_buffer, sizeof(ushort_buffer));
            if (count < sizeof(ushort_buffer))
                return -1;

            ulong_buffer = c->extraInfo;
            count = outfile->write(&ulong_buffer, sizeof(ulong_buffer));
            if (count < sizeof(ulong_buffer))
                return -1;

            int_buffer = c->ObjectCellList.size();
            count = outfile->write(&int_buffer, sizeof(int_buffer));
            if (count < sizeof(int_buffer))
                return -1;

            for (i32 x = 0; x < c->ObjectCellList.size(); ++x) {
                count = outfile->write(&c->ObjectCellList[x], sizeof(i32));
                if (count < sizeof(i32))
                    return -1;
            }
            ++c;
        }
    }
    return size * size;
}

// Saves before version 25 pack seven object types differently. Copy the
// old fields first because the converted fields occupy the same word.
void convert_extra_info(NewmapCell* cell, i32 saveVersion)
{
    if (saveVersion >= SAVE_FORMAT_FIRST_AB)
        return;

    switch (cell->type) {
    case ARTIFACT: {
        LegacyArtifactInfo legacy =
            *reinterpret_cast<LegacyArtifactInfo*>(&cell->extraInfo);
        cell->artifact_info.custom = legacy.custom;
        if (!cell->artifact_info.custom) {
            cell->artifact_info.guard = legacy.guard;
            cell->artifact_info.resource_price = static_cast<EGameResource>(legacy.resource_price);
            // The wider creature ID leaves fourteen bits for the old
            // fifteen-bit count. A quantity of 16384 would become zero.
            cell->artifact_info.guard_qty = legacy.guard_qty;
        }
        break;
    }

    case DEAD_GUY: {
        LegacySkeletonInfo legacy =
            *reinterpret_cast<LegacySkeletonInfo*>(&cell->extraInfo);
        cell->skeleton_info.artifact = TArtifact(legacy.artifact);
        cell->skeleton_info.has_treasure = legacy.has_treasure;
        cell->skeleton_info.id = legacy.id;
        break;
    }

    case MONSTER: {
        LegacyMonsterInfo legacy =
            *reinterpret_cast<LegacyMonsterInfo*>(&cell->extraInfo);
        cell->monster_info.qty = legacy.qty;
        cell->monster_info.disposition = legacy.disposition;
        cell->monster_info.never_flee = legacy.never_flee;
        cell->monster_info.dont_grow = legacy.dont_grow;
        // Retail bug: converting the old twelve-bit index loses its top four bits.
        cell->monster_info.index = legacy.index;
        cell->monster_info.m_growthRemainder = 0;
        cell->monster_info.custom = legacy.custom;
        break;
    }

    case PYRAMID: {
        LegacyPyramidInfo legacy =
            *reinterpret_cast<LegacyPyramidInfo*>(&cell->extraInfo);
        cell->pyramid_info.guarded = legacy.guarded;
        cell->pyramid_info.visited_bits = legacy.visited_bits;
        cell->pyramid_info.spell = legacy.spell;
        break;
    }

    case TREASURE_CHEST: {
        LegacyTreasureInfo legacy =
            *reinterpret_cast<LegacyTreasureInfo*>(&cell->extraInfo);
        cell->treasure_info.artifact = legacy.artifact;
        cell->treasure_info.gold_amount = legacy.gold_amount;
        cell->treasure_info.is_artifact = legacy.is_artifact;
        break;
    }

    case WAGON: {
        LegacyWagonInfo legacy =
            *reinterpret_cast<LegacyWagonInfo*>(&cell->extraInfo);
        cell->wagon_info.artifact = legacy.artifact;
        cell->wagon_info.full = legacy.full;
        cell->wagon_info.has_artifact = legacy.has_artifact;
        cell->wagon_info.resource = legacy.resource;
        cell->wagon_info.resource_amount = legacy.resource_amount;
        cell->wagon_info.visited_bits = legacy.visited_bits;
        break;
    }

    case WARRIOR_TOMB: {
        LegacyTombInfo legacy =
            *reinterpret_cast<LegacyTombInfo*>(&cell->extraInfo);
        cell->tomb_info.full = legacy.full;
        cell->tomb_info.visited_bits = legacy.visited_bits;
        cell->tomb_info.artifact = legacy.artifact;
        break;
    }
    default:
        // The other object types retain their saved extra-info layout.
        break;
    }
}

// Pile names and AI values use the seven resource slots. WoG handles
// Mithril separately, before either lookup. Check the full subtype
// before it narrows to a short on the square.
static bool validPileSubtype(i32 id)
{
    return u32(id) < NUM_RESOURCES || (id == Era::CatalogResourceMithril && Era::plugins());
}

i32 NewfullMap::loadMapLayer(TAbstractFile* infile, i32 size, i32 layer,
                             i32 saveVersion)
{
    NewmapCell* c = cell(0, 0, layer);
    i32 y;
    i32 x;
    i32 count;

    for (y = 0; y < size; ++y) {
        for (x = 0; x < size; ++x) {
            char char_buffer;
            i32 int_buffer;
            u16 ushort_buffer;
            i16 short_buffer;
            u32 ulong_buffer;

            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->GroundSet = static_cast<TTerrainType>(char_buffer);
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->GroundIndex = char_buffer;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RiverSet = static_cast<TRiverType>(char_buffer);
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RiverIndex = char_buffer;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RoadSet = static_cast<TRoadType>(char_buffer);
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RoadIndex = char_buffer;

            count = infile->read(&ushort_buffer, sizeof(ushort_buffer));
            if (count < sizeof(ushort_buffer))
                return -1;
            c->cellFlags = ushort_buffer;
            count = infile->read(&ushort_buffer, sizeof(ushort_buffer));
            if (count < sizeof(ushort_buffer))
                return -1;
            c->type = TAdventureObjectType(ushort_buffer);

            count = infile->read(&short_buffer, sizeof(short_buffer));
            if (count < sizeof(short_buffer))
                return -1;
            if (c->is_trigger && c->type == RESOURCE && !validPileSubtype(short_buffer))
                return -1;
            c->objectIndex = short_buffer;
            count = infile->read(&ushort_buffer, sizeof(ushort_buffer));
            if (count < sizeof(ushort_buffer))
                return -1;
            c->object_type_index = ushort_buffer;

            count = infile->read(&ulong_buffer, sizeof(ulong_buffer));
            if (count < sizeof(ulong_buffer))
                return -1;
            c->extraInfo = ulong_buffer;

            count = infile->read(&int_buffer, sizeof(int_buffer));
            if (count < sizeof(int_buffer))
                return -1;
            if (u32(int_buffer) > TMapObjectIndex::absent)
                return -1;
            c->ObjectCellList.resize(int_buffer);

            for (i32 x = 0; x < c->ObjectCellList.size(); ++x) {
                count = infile->read(&c->ObjectCellList[x],
                                     sizeof(c->ObjectCellList[x]));
                const NewmapCell::TObjectCell& part = c->ObjectCellList[x];
                if (count != sizeof(part) || part.ObjectIndex == TMapObjectIndex::absent ||
                    u32(part.CellX) >= OBJECT_MASK_WIDTH || u32(part.CellY) >= OBJECT_MASK_HEIGHT)
                    return -1;
            }

            convert_extra_info(c, saveVersion);
            ++c;
        }
    }
    return size * size;
}

i32 NewfullMap::readBoatData(TAbstractFile* infile, CObject* boatObject)
{
    i32 x;
    i32 y;
    i8 boatType = static_cast<i8>(
        ObjectTypes[boatObject->TypeID].Extra);
    boatObject->FindTrigger(x, y);
    if (x < 0 || y < 0 || boatObject->z >= GetNumLevels())
        return -1;
    const i32 id = gpGame->CreateBoat(x, y, boatObject->z, NO_PLAYER, true, boatType);
    if (id < 0)
        return -1;
    boatObject->extraInfo = id;
    return 0;
}

CObjectType* CObject::get_object_type_ptr() const
{
    return &gpGame->worldMap.ObjectTypes[TypeID];
}

type_point CObject::get_trigger() const
{
    i32 result_x;
    i32 result_y;
    FindTrigger(result_x, result_y);
    return type_point(result_x, result_y, z);
}

// The entrance is the first trigger cell found starting at the object's
// own cell: each row right to left, the rows bottom to top, within the
// template's width and height. Cells off the map are skipped. With no
// trigger cell the result is (-1, -1).
//
//   A 4 x 3 template at (x, y), in search order:
//
//      x-3 x-2 x-1  x
//       12  11  10   9    y-2
//        8   7   6   5    y-1
//        4   3   2   1    y
void CObject::FindTrigger(i32& result_x, i32& result_y) const
{
    result_x = -1;
    result_y = -1;

    CObjectType* ObjType = &gpGame->worldMap.ObjectTypes[TypeID];
    for (i32 Vert = 0; Vert < ObjType->Height; ++Vert) {
        if (y - Vert < 0 || y - Vert >= MAP_HEIGHT)
            continue;

        for (i32 Horiz = 0; Horiz < ObjType->Width; ++Horiz) {
            if (x - Horiz < 0 || x - Horiz >= MAP_WIDTH)
                continue;

            if (ObjType->TriggerMask[
                    CObjectType::_getBitPos(Horiz, Vert)]) {
                result_x = x - Horiz;
                result_y = y - Vert;
                return;
            }
        }
    }
}

i32 NewfullMap::readGeneratorData(
    TAbstractFile* infile, CObject* generatorObject)
{
    i32 count;
    i32 x;
    i32 y;
    generator tempGenerator;
    char owner;
    char padding[kNumFlaggableObjectReserved];

    if (infile->read(&owner, 1) != 1)
        return -1;
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    const CObjectType& shape = ObjectTypes[generatorObject->TypeID];
    tempGenerator.genClass = static_cast<char>(shape.Type);
    if (Era::plugins()) {
        if (!Era::dwellingCreatures(shape.Type, shape.Extra))
            return -1;
        tempGenerator.genType = static_cast<i16>(shape.Extra);
    } else
        tempGenerator.genType = static_cast<char>(shape.Extra);

    generatorObject->FindTrigger(x, y);
    tempGenerator.mapX = static_cast<u8>(x);
    tempGenerator.mapY = static_cast<u8>(y);
    tempGenerator.mapZ = generatorObject->z;
    tempGenerator.Initialize(owner);

    gpGame->generatorPool.push_back(tempGenerator);
    generatorObject->extraInfo = gpGame->generatorPool.size() - 1;
    return 0;
}

i32 NewfullMap::readHolyGrailData(TAbstractFile* infile, CObject* grailObject)
{
    i32 count;
    char char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    gpGame->ultimateX = grailObject->x;
    gpGame->ultimateY = grailObject->y;
    gpGame->ultimateZ = grailObject->z;
    gpGame->ultimateRadius = char_buffer;

    char padding[kNumHolyGrailReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

i32 NewfullMap::readShrineData(TAbstractFile* infile, CObject* shrineObject)
{
    i32 count;
    char char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer)) {
        return -1;
    }
    shrineObject->shrine_info.spell = SpellID(char_buffer);

    char padding[kNumShrineReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding)) {
        return -1;
    }
    return 0;
}

i32 NewfullMap::readTreasureData(TAbstractFile* infile, TreasureData* treasure)
{
    i32 count;
    i16 short_buffer;
    char char_buffer;
    i32 x;
    char padding[kNumTreasureReserved];

    count = NewSMapHeader::readString(infile, treasure->Message);
    if (count < 0)
        return -1;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer)) {
        return -1;
    }
    treasure->HasCustomGuardians = char_buffer != 0;

    if (treasure->HasCustomGuardians) {
        for (x = 0; x < armyGroup::ARMY_GROUP_SLOT_COUNT; ++x) {
            if (gpGame->sMapHeader.iVersion
                == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
                treasure->Guardians.armies[x] =
                    static_cast<TCreatureType>(read_char(infile));
            } else {
                treasure->Guardians.armies[x] = static_cast<TCreatureType>(
                    read_short(infile));
            }

            count = infile->read(&short_buffer, sizeof(short_buffer));
            if (count < sizeof(short_buffer)) {
                return -1;
            }
            treasure->Guardians.numTroops[x] = short_buffer;
        }
    }

    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding)) {
        return -1;
    }
    return 0;
}

i32 NewfullMap::saveTreasureList(TAbstractFile* outfile)
{
    i32 x;
    if (CustomTreasureList.size() > SHRT_MAX)
        return -1;
    i16 short_buffer = static_cast<i16>(CustomTreasureList.size());
    i32 count = outfile->write(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;
    for (x = 0; x < CustomTreasureList.size(); ++x) {
        i32 err = saveTreasureData(outfile, CustomTreasureList[x]);
        if (err < 0)
            return -1;
    }
    return 0;
}

i32 NewfullMap::saveTreasureData(TAbstractFile* outfile, TreasureData& thisTreasure)
{
    i32 count;
    char char_buffer;

    if (game::saveString(outfile, thisTreasure.Message) < 0)
        return -1;

    char_buffer = thisTreasure.HasCustomGuardians;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    if (thisTreasure.HasCustomGuardians)
        thisTreasure.Guardians.save(outfile);
    return 0;
}

i32 NewfullMap::loadTreasureList(TAbstractFile* infile)
{
    i32 x;
    i16 short_buffer;
    i32 count;
    i32 err;

    count = infile->read(&short_buffer, sizeof(short_buffer));
    if (count != sizeof(short_buffer) || short_buffer < 0)
        return -1;

    CustomTreasureList.resize(short_buffer);
    for (x = 0; x < CustomTreasureList.size(); ++x) {
        err = loadTreasureData(infile, CustomTreasureList[x]);
        if (err < 0)
            return -1;
    }
    return 0;
}

i32 NewfullMap::loadTreasureData(TAbstractFile* infile, TreasureData& thisTreasure)
{
    i32 count;
    char char_buffer;

    if (game::loadString(infile, thisTreasure.Message) < 0)
        return -1;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer)) {
        return -1;
    }
    thisTreasure.HasCustomGuardians = char_buffer != 0;
    if (thisTreasure.HasCustomGuardians) {
        thisTreasure.Guardians.load(infile);
    }
    return 0;
}

// Treasure and monster records each have their own list of custom data.
static const i32 MAX_CUSTOM_OBJECTS_PER_LIST = 4000;

i32 NewfullMap::readArtifactData(TAbstractFile* infile, CObject* artifactObject)
{
    i32 count;
    char char_buffer;
    i32 ListSize = CustomTreasureList.size();

    artifactObject->extraInfo = 0;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    if (char_buffer) {
        TreasureData treasure;
        if (readTreasureData(infile, &treasure) == 0) {
            if (ListSize < MAX_CUSTOM_OBJECTS_PER_LIST) {
                CustomTreasureList.push_back(treasure);
                artifactObject->custom_artifact_info.custom = 1;
                artifactObject->custom_artifact_info.index = ListSize;
                return 1;
            }
        } else {
            return -1;
        }
    }
    return 0;
}

i32 NewfullMap::readSpellScrollData(TAbstractFile* infile, CObject* scrollObject)
{
    i32 count;
    char char_buffer;
    i32 ListSize = CustomTreasureList.size();

    scrollObject->extraInfo = 0;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    if (char_buffer) {
        TreasureData treasure;
        if (readTreasureData(infile, &treasure) == 0) {
            if (ListSize < MAX_CUSTOM_OBJECTS_PER_LIST) {
                CustomTreasureList.push_back(treasure);
                scrollObject->custom_spell_scroll_info.custom = 1;
                scrollObject->custom_spell_scroll_info.index = ListSize;
            }
        } else {
            return -1;
        }
    }

    // The spell follows the optional treasure record.
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    scrollObject->custom_spell_scroll_info.spell = char_buffer;

    char padding[kNumSpellScrollReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

i32 NewfullMap::readResourceData(TAbstractFile* infile, CObject* resourceObject)
{
    i32 count;
    i32 int_buffer;
    char char_buffer;
    i32 ListSize = CustomTreasureList.size();

    resourceObject->extraInfo = 0;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    if (char_buffer) {
        TreasureData treasure;
        if (readTreasureData(infile, &treasure) == 0) {
            if (ListSize < MAX_CUSTOM_OBJECTS_PER_LIST) {
                CustomTreasureList.push_back(treasure);
                resourceObject->custom_resource_info.custom = 1;
                resourceObject->custom_resource_info.index = ListSize;
            }
        } else {
            return -1;
        }
    }

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    resourceObject->custom_resource_info.qty = int_buffer;

    char padding[kNumGameResourceReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// Both formats widened creature IDs from one to two bytes. Map files
// and saved games use different version numbers for that change.
static TCreatureType readMapCreatureId(TAbstractFile* infile, i32 mapVersion)
{
    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA)
        return static_cast<TCreatureType>(read_char(infile));
    return static_cast<TCreatureType>(read_short(infile));
}

static TCreatureType readSavedCreatureId(TAbstractFile* infile, i32 saveVersion)
{
    if (saveVersion < SAVE_FORMAT_FIRST_AB)
        return static_cast<TCreatureType>(read_char(infile));
    return static_cast<TCreatureType>(read_short(infile));
}

// Artifact IDs follow the map header. Creature IDs follow the version
// supplied by the caller.
i32 NewfullMap::readBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                             i32 mapVersion)
{
    i32 count;
    i32 int_buffer;
    i16 short_buffer;
    char char_buffer;
    i32 x;
    i32 number;
    char padding[kNumBlackBoxReserved];

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    thisBox.HasCustomTreasure = char_buffer != 0;
    if (thisBox.HasCustomTreasure) {
        if (readTreasureData(infile, &thisBox) != 0)
            return -1;
    }

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    DECODE_LITTLE_ENDIAN_LONG(int_buffer);
    thisBox.ExperienceBonus = int_buffer;
    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    DECODE_LITTLE_ENDIAN_LONG(int_buffer);
    thisBox.ManaBonus = int_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    thisBox.MoraleBonus = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    thisBox.LuckBonus = char_buffer;

    for (x = 0; x < NUM_RESOURCES; ++x) {
        count = infile->read(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer))
            return -1;
        DECODE_LITTLE_ENDIAN_LONG(int_buffer);
        thisBox.ResQty[x] = int_buffer;
    }
    for (x = 0; x < kNumPrimarySkills; ++x) {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        thisBox.PrimarySkillBonus[x] = char_buffer;
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    number = char_buffer;
    if (number == 0) {
        thisBox.SecondarySkills.clear();
    } else {
        thisBox.SecondarySkills.resize(number);
        for (x = 0; x < number; ++x) {
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            thisBox.SecondarySkills[x].type =
                static_cast<TSecondarySkill>(char_buffer);
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            thisBox.SecondarySkills[x].level =
                static_cast<TSkillMastery>(char_buffer);
        }
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    number = char_buffer;
    if (number == 0) {
        thisBox.Artifacts.clear();
    } else {
        thisBox.Artifacts.resize(number);
        for (x = 0; x < number; ++x) {
            if (gpGame->sMapHeader.iVersion
                == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
                thisBox.Artifacts[x] =
                    TArtifact(read_char(infile));
            } else {
                thisBox.Artifacts[x] =
                    TArtifact(read_short(infile));
            }
        }
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    number = char_buffer;
    if (number == 0) {
        thisBox.Spells.clear();
    } else {
        thisBox.Spells.resize(number);
        for (x = 0; x < number; ++x) {
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            thisBox.Spells[x] = static_cast<SpellID>(char_buffer);
        }
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    number = char_buffer;
    thisBox.Creatures.Initialize();
    for (x = 0; x < number; ++x) {
        thisBox.Creatures.armies[x] =
            readMapCreatureId(infile, mapVersion);

        count = infile->read(&short_buffer, sizeof(short_buffer));
        if (count < sizeof(short_buffer))
            return -1;
        DECODE_LITTLE_ENDIAN_SHORT(short_buffer);
        thisBox.Creatures.numTroops[x] = short_buffer;
    }

    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// The editor limits events and Pandora's Boxes separately. The game pools
// their rewards in BlackBoxList and checks only the combined limit.
i32 NewfullMap::readBlackBoxData(TAbstractFile* infile, CObject* blackboxObject,
                                 i32 mapVersion)
{
    i32 ListSize = BlackBoxList.size();

    blackboxObject->extraInfo = 0;

    BlackBoxData thisBox;
    if (readBlackBox(infile, thisBox, mapVersion) != 0)
        return -1;

    if (ListSize < Era::boxLimit()) {
        BlackBoxList.push_back(thisBox);
        blackboxObject->black_box_info.set_index(ListSize);
    }
    return 0;
}

i32 NewfullMap::saveBlackBoxList(TAbstractFile* outfile)
{
    i32 x;
    u16 short_buffer;
    i32 count;
    i32 err;

    if (BlackBoxList.size() > USHRT_MAX)
        return -1;
    short_buffer = static_cast<u16>(BlackBoxList.size());
    count = outfile->write(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;

    for (x = 0; x < BlackBoxList.size(); x++) {
        err = saveBlackBox(outfile, BlackBoxList[x]);
        if (err < 0)
            return -1;
    }
    return 0;
}

i32 NewfullMap::saveBlackBox(TAbstractFile* outfile, BlackBoxData& thisBox)
{
    i32 count;
    i32 int_buffer;
    i16 short_buffer;
    char char_buffer;
    i32 x;
    i32 number;

    char_buffer = thisBox.HasCustomTreasure;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    if (thisBox.HasCustomTreasure) {
        if (saveTreasureData(outfile, thisBox) != 0)
            return -1;
    }

    int_buffer = thisBox.ExperienceBonus;
    count = outfile->write(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    int_buffer = thisBox.ManaBonus;
    count = outfile->write(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    char_buffer = thisBox.MoraleBonus;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = thisBox.LuckBonus;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    for (x = 0; x < NUM_RESOURCES; ++x) {
        int_buffer = thisBox.ResQty[x];
        count = outfile->write(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer))
            return -1;
    }
    for (x = 0; x < kNumPrimarySkills; ++x) {
        char_buffer = thisBox.PrimarySkillBonus[x];
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
    }

    char_buffer = thisBox.SecondarySkills.size();
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    for (x = 0; x < thisBox.SecondarySkills.size(); ++x) {
        char_buffer = thisBox.SecondarySkills[x].type;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        char_buffer = thisBox.SecondarySkills[x].level;
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
    }

    char_buffer = thisBox.Artifacts.size();
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    for (x = 0; x < thisBox.Artifacts.size(); ++x) {
        char_buffer = thisBox.Artifacts[x];
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
    }

    char_buffer = thisBox.Spells.size();
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    for (x = 0; x < thisBox.Spells.size(); ++x) {
        char_buffer = thisBox.Spells[x];
        count = outfile->write(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
    }

    number = thisBox.Creatures.GetNumArmies();
    char_buffer = number;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    for (x = 0; x < number; ++x) {
        write_short(outfile, thisBox.Creatures.armies[x]);
        short_buffer = thisBox.Creatures.numTroops[x];
        count = outfile->write(&short_buffer, sizeof(short_buffer));
        if (count < sizeof(short_buffer))
            return -1;
    }
    return 0;
}

i32 NewfullMap::loadBlackBoxList(TAbstractFile* infile, i32 saveVersion)
{
    i32 x;
    i16 short_buffer;
    i32 count;
    i32 err;

    count = infile->read(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;

    BlackBoxList.resize(static_cast<u16>(short_buffer));
    for (x = 0; x < BlackBoxList.size(); ++x) {
        err = loadBlackBox(infile, BlackBoxList[x], saveVersion);
        if (err < 0)
            return -1;
    }
    return 0;
}

// Saved artifacts have unsigned byte IDs. The other lists read signed
// bytes, including their counts. Creature IDs widen in save version 25.
i32 NewfullMap::loadBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                             i32 saveVersion)
{
    i32 count;
    i32 int_buffer;
    i16 short_buffer;
    char char_buffer;
    i32 x;
    i32 number;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    thisBox.HasCustomTreasure = char_buffer != 0;
    if (thisBox.HasCustomTreasure) {
        if (loadTreasureData(infile, thisBox) != 0)
            return -1;
    }

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    thisBox.ExperienceBonus = int_buffer;
    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    thisBox.ManaBonus = int_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    thisBox.MoraleBonus = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    thisBox.LuckBonus = char_buffer;

    for (x = 0; x < NUM_RESOURCES; ++x) {
        count = infile->read(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer))
            return -1;
        thisBox.ResQty[x] = int_buffer;
    }
    for (x = 0; x < kNumPrimarySkills; ++x) {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        thisBox.PrimarySkillBonus[x] = char_buffer;
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    number = char_buffer;
    thisBox.SecondarySkills.resize(number);
    for (x = 0; x < number; ++x) {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        thisBox.SecondarySkills[x].type =
            static_cast<TSecondarySkill>(char_buffer);
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        thisBox.SecondarySkills[x].level =
            static_cast<TSkillMastery>(char_buffer);
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    number = char_buffer;
    thisBox.Artifacts.resize(number);
    for (x = 0; x < number; ++x) {
        thisBox.Artifacts[x] = TArtifact(read_uchar(infile));
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    number = char_buffer;
    thisBox.Spells.resize(number);
    for (x = 0; x < number; ++x) {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        thisBox.Spells[x] = static_cast<SpellID>(char_buffer);
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    number = char_buffer;
    thisBox.Creatures.Initialize();
    for (x = 0; x < number; ++x) {
        thisBox.Creatures.armies[x] =
            readSavedCreatureId(infile, saveVersion);
        count = infile->read(&short_buffer, sizeof(short_buffer));
        if (count < sizeof(short_buffer))
            return -1;
        thisBox.Creatures.numTroops[x] = short_buffer;
    }
    return 0;
}

i32 NewfullMap::readEventData(TAbstractFile* infile, CObject* eventObject,
                              i32 mapVersion)
{
    i32 count;
    char char_buffer;
    i32 ListSize = BlackBoxList.size();

    eventObject->extraInfo = 0;

    BlackBoxData thisBox;
    if (readBlackBox(infile, thisBox, mapVersion) != 0)
        return -1;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    eventObject->event_info.allow_player =
        static_cast<u8>(char_buffer);

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    eventObject->event_info.allow_computer = char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    eventObject->event_info.cancel_after_visit = char_buffer;

    if (ListSize < Era::boxLimit()) {
        BlackBoxList.push_back(thisBox);
        eventObject->event_info.set_index(ListSize);
    }

    char padding[kNumEventReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// Draw a primary skill directly. For a secondary skill or spell, build
// the choices allowed on this map before drawing one.
i32 NewfullMap::readScholarData(TAbstractFile* infile, CObject* scholarObject)
{
    i32 count;
    char char_buffer;
    ScholarInfo* scholar_info;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    scholar_info = &scholarObject->scholar_info;
    bool is_random = false;
    if (char_buffer == MAP_SCHOLAR_RANDOM_REWARD) {
        scholar_info->award_type = ScholarAwards(
            Random(const_scholar_primary_skill, const_scholar_spell));
        is_random = true;
    } else {
        scholar_info->award_type = ScholarAwards(char_buffer);
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    scholar_info->primary_skill = ePriSkillKnowledge;
    scholar_info->secondary_skill = eSecSkillNone;
    scholar_info->spell = eSpellNone;

    switch (scholarObject->GetScholarAward()) {
    case const_scholar_primary_skill:
        if (is_random)
            scholar_info->primary_skill = TPrimarySkill(
                Random(ePriSkillAttack, ePriSkillKnowledge));
        else
            scholar_info->primary_skill = TPrimarySkill(char_buffer);
        break;

    case const_scholar_secondary_skill:
        if (is_random) {
            std::vector<TSecondarySkill> candidates;
            for (TSecondarySkill skill = eSecSkillPathfinding;
                 skill < kNumSecSkills;
                 skill = static_cast<TSecondarySkill>(skill + 1)) {
                if (!gpGame->m_ssDisabled[skill])
                    candidates.push_back(skill);
            }
            scholar_info->secondary_skill =
                candidates[Random(0, candidates.size() - 1)];
        } else {
            scholar_info->secondary_skill = TSecondarySkill(char_buffer);
        }
        break;

    case const_scholar_spell:
        if (is_random) {
            std::vector<SpellID> candidates;
            for (SpellID spell = eSpellSummonBoat;
                 spell < kNumSpells;
                 spell = static_cast<SpellID>(spell + 1)) {
                if (akSpellTraits[spell].m_school != const_invalid_school
                    && !gpGame->m_spellDisabledInfo[spell])
                    candidates.push_back(spell);
            }
            scholar_info->spell =
                candidates[Random(0, candidates.size() - 1)];
        } else {
            scholar_info->spell = SpellID(char_buffer);
        }
        break;
    }

    char padding[kNumScholarReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// Pick the first unblocked water tile next to the shipyard and copy its
// coordinates to all three shipyard squares. A boat can occupy that tile.
void NewfullMap::update_shipyards()
{
    // Try the water beside the shipyard, then below it and finally above.
    // Numbers give the search order around the three tiles. @ is the trigger.
    //
    //       8  10  12  11   9
    //       1   #   @   #   2
    //       3   5   7   6   4
    static POINT legal_cells[] = {
        { -2,  0 }, {  2,  0 }, { -2,  1 }, {  2,  1 },
        { -1,  1 }, {  1,  1 }, {  0,  1 }, { -2, -1 },
        {  2, -1 }, { -1, -1 }, {  1, -1 }, {  0, -1 }
    };

    const i32 siteCount = sizeof(legal_cells) / sizeof(legal_cells[0]);
    i32 checkX;
    i32 checkY;
    i32 z;
    i32 cellX;
    i32 x;
    NewmapCell* shipyardCell;

    for (z = 0; z < GetNumLevels(); ++z) {
        for (checkY = 0; checkY < MAP_HEIGHT; ++checkY) {
            for (checkX = 0; checkX < MAP_WIDTH; ++checkX) {
                shipyardCell = this->cell(checkX, checkY, z);
                if (!shipyardCell->is_trigger)
                    continue;
                if (shipyardCell->type != SHIPYARD)
                    continue;

                type_point new_point;
                new_point.z = z;
                for (x = 0; x < siteCount; ++x) {
                    new_point.x = checkX + legal_cells[x].x;
                    new_point.y = checkY + legal_cells[x].y;
                    if (!new_point.is_valid())
                        continue;

                    NewmapCell* cell = this->cell(new_point);
                    if (cell->GroundSet != eTerrainWater)
                        continue;
                    if (cell->IsBlocked)
                        continue;
                    if (cell->is_trigger && cell->type != BOAT)
                        continue;

                    for (cellX = checkX - 1; cellX <= checkX + 1;
                         ++cellX) {
                        if (cellX < 0 || cellX >= MAP_WIDTH)
                            continue;
                        shipyardCell = this->cell(cellX, checkY, z);
                        if (shipyardCell->type != SHIPYARD)
                            continue;
                        shipyardCell->shipyard_info.boatX = new_point.x;
                        shipyardCell->shipyard_info.boatY = new_point.y;
                    }
                    break;
                }
            }
        }
    }
}

// update_shipyards chooses the boat location once all objects are placed.
i32 NewfullMap::readShipyardData(TAbstractFile* infile, CObject* shipyardObject)
{
    i32 count;
    char char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer)) {
        return -1;
    }
    shipyardObject->shipyard_info.owner = char_buffer;

    char padding[kNumFlaggableObjectReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding)) {
        return -1;
    }
    shipyardObject->shipyard_info.boatX = ShipyardInfo::NO_BOAT;
    shipyardObject->shipyard_info.boatY = ShipyardInfo::NO_BOAT;
    return 0;
}

i32 NewfullMap::readMineData(TAbstractFile* infile, CObject* mineObject)
{
    i32 count;
    char char_buffer;
    i32 x;
    i32 y;
    mine tempMine;
    char padding[kNumFlaggableObjectReserved];

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempMine.playerOwner = char_buffer;
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    const CObjectType& shape = ObjectTypes[mineObject->TypeID];
    if (Era::plugins() && (tempMine.playerOwner < NO_PLAYER || tempMine.playerOwner >= kNumPlayers ||
                          (shape.Type != LIGHTHOUSE && u32(shape.Extra) >= NUM_RESOURCES)))
        return -1;
    if (shape.Type != LIGHTHOUSE)
        tempMine.type = static_cast<char>(shape.Extra);
    else
        tempMine.type = mine::MINE_TYPE_LIGHTHOUSE;

    mineObject->FindTrigger(x, y);
    tempMine.mapX = static_cast<u8>(x);
    tempMine.mapY = static_cast<u8>(y);
    tempMine.mapZ = mineObject->z;

    gpGame->minePool.push_back(tempMine);
    mineObject->extraInfo = gpGame->minePool.size() - 1;
    return 0;
}

i32 NewfullMap::readAbandonedMineData(TAbstractFile* infile,
                                      CObject* mineObject)
{
    i32 count;
    i32 x;
    i32 y;
    mine tempMine;
    u8 uchar_buffer;
    i32 numChoices;
    i32 choice;
    i32 i;
    char padding[kNumAbandonedMineReserved];

    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;

    // The editor writes seven resource bits. Bit 7 is not a resource.
    // With no candidates the original loop below would select type 8.
    if (Era::plugins()) {
        uchar_buffer &= (1 << NUM_RESOURCES) - 1;
        if (!uchar_buffer)
            return -1;
    }
    // Choose uniformly among the set bits in the mine's resource byte.
    numChoices = 0;
    for (i = 0; i < 8; ++i) {
        if (uchar_buffer & (1 << i))
            ++numChoices;
    }

    choice = Random(1, numChoices);
    numChoices = 0;
    for (i = 0; i < 8; ++i) {
        if (uchar_buffer & (1 << i)) {
            ++numChoices;
            if (numChoices == choice)
                break;
        }
    }
    tempMine.type = static_cast<char>(i);

    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    mineObject->FindTrigger(x, y);
    tempMine.mapX = static_cast<u8>(x);
    tempMine.mapY = static_cast<u8>(y);
    tempMine.mapZ = mineObject->z;
    tempMine.is_abandoned = 1;

    gpGame->minePool.push_back(tempMine);
    mineObject->extraInfo = gpGame->minePool.size() - 1;
    return 0;
}

i32 NewfullMap::readSignData(TAbstractFile* infile, CObject* signObject)
{
    i32 count;
    Sign tempSign;
    char padding[kNumSignReserved];

    count = NewSMapHeader::readString(infile, tempSign.signText);
    if (count < 0 || infile->read(padding, sizeof(padding)) != sizeof(padding))
        return -1;
    if (count > 0)
        tempSign.hasText = 1;

    gpGame->signPool.push_back(tempSign);
    signObject->extraInfo = gpGame->signPool.size() - 1;
    return 0;
}

// Read the monster disposition as a signed byte.
i32 NewfullMap::readMonsterData(TAbstractFile* infile, CObject* monsterObject)
{
    i32 count;
    i32 int_buffer;
    i16 short_buffer;
    char char_buffer;
    i32 x;
    // Retail bug: an unknown grade leaves disposition uninitialized.
    char disposition;
    i32 ListSize = CustomMonsterList.size();

    monsterObject->extraInfo = 0;

    i32 identifier;
    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA)
        identifier = 0;
    else
        identifier = read_ulong(infile);

    count = infile->read(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;
    monsterObject->monster_info.qty = short_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    switch (char_buffer) {
    case MONSTER_DISPOSITION_COMPLIANT:
        disposition = -4;
        break;
    case MONSTER_DISPOSITION_FRIENDLY:
        disposition = Random(1, 7);
        break;
    case MONSTER_DISPOSITION_AGGRESSIVE:
        disposition = Random(1, 10);
        break;
    case MONSTER_DISPOSITION_HOSTILE:
        disposition = Random(4, 10);
        break;
    case MONSTER_DISPOSITION_SAVAGE:
        disposition = 10;
        break;
    }
    monsterObject->monster_info.disposition = disposition;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    if (char_buffer) {
        MonsterData monster;
        count = NewSMapHeader::readString(infile, monster.Message);

        for (x = 0; x < NUM_RESOURCES; ++x) {
            count = infile->read(&int_buffer, sizeof(int_buffer));
            if (count < sizeof(int_buffer))
                return -1;
            monster.ResQty[x] = int_buffer;
        }

        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            monster.Artifact =
                static_cast<TArtifact>(read_char(infile));
        } else {
            monster.Artifact = static_cast<TArtifact>(read_short(infile));
        }

        // Retail bug: the list accepts 4,000 records, but the eight-bit
        // index wraps to zero on the 257th custom monster.
        if (ListSize >= Era::MonsterSetupCount && Era::running()) {
            Era::report("The map has more than 256 custom monster records. A monster can only address records 0 through 255.");
            return -1;
        }
        if (ListSize < MAX_CUSTOM_OBJECTS_PER_LIST) {
            CustomMonsterList.push_back(monster);
            monsterObject->monster_info.custom = 1;
            monsterObject->monster_info.index = ListSize;
        }
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    monsterObject->monster_info.never_flee = char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    monsterObject->monster_info.dont_grow = char_buffer;
    monsterObject->monster_info.m_growthRemainder = 0;

    char padding[kNumMonsterReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    type_point point(monsterObject->x, monsterObject->y,
                     monsterObject->z);
    gpGame->add_monster(identifier, point);
    return 0;
}

i32 NewfullMap::saveMonsterList(TAbstractFile* outfile)
{
    i32 x;
    i16 short_buffer;
    i32 count;
    i32 err;

    if (CustomMonsterList.size() > SHRT_MAX)
        return -1;
    short_buffer = static_cast<i16>(CustomMonsterList.size());
    count = outfile->write(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;

    for (x = 0; x < CustomMonsterList.size(); x++) {
        err = saveMonsterData(outfile, CustomMonsterList[x]);
        if (err < 0)
            return -1;
    }
    return 0;
}

i32 NewfullMap::loadMonsterList(TAbstractFile* infile)
{
    i32 x;
    i16 short_buffer;
    i32 count;
    i32 err;

    count = infile->read(&short_buffer, sizeof(short_buffer));
    if (count != sizeof(short_buffer) || short_buffer < 0)
        return -1;

    CustomMonsterList.resize(short_buffer);
    for (x = 0; x < CustomMonsterList.size(); ++x) {
        err = loadMonsterData(infile, CustomMonsterList[x]);
        if (err < 0)
            return -1;
    }
    return 0;
}

i32 NewfullMap::saveMonsterData(TAbstractFile* outfile, MonsterData& thisMonster)
{
    i32 count;
    i32 int_buffer;
    char char_buffer;
    i32 x;

    if (game::saveString(outfile, thisMonster.Message) < 0)
        return -1;

    for (x = 0; x < NUM_RESOURCES; ++x) {
        int_buffer = thisMonster.ResQty[x];
        count = outfile->write(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer))
            return -1;
    }

    char_buffer = thisMonster.Artifact;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    return 0;
}

i32 NewfullMap::loadMonsterData(TAbstractFile* infile, MonsterData& thisMonster)
{
    i32 count;
    i32 int_buffer;
    i32 x;

    if (game::loadString(infile, thisMonster.Message) < 0)
        return -1;

    for (x = 0; x < NUM_RESOURCES; ++x) {
        count = infile->read(&int_buffer, sizeof(int_buffer));
        if (count < sizeof(int_buffer)) {
            return -1;
        }
        thisMonster.ResQty[x] = int_buffer;
    }

    thisMonster.Artifact = static_cast<TArtifact>(read_uchar(infile));
    if (thisMonster.Artifact == (eArtifactNone & 0xff))
        thisMonster.Artifact = eArtifactNone;
    return 0;
}

// The map header determines whether the town has an identifier and a
// list of required spells. The caller's map version determines the width
// of creature IDs and whether the town has an alignment player.
i32 NewfullMap::readTownData(TAbstractFile* infile, CObject* townObject,
                             i32 mapVersion)
{
    i32 count;
    i32 int_buffer;
    i16 short_buffer;
    char char_buffer;
    TownExtra tempTown;
    i32 x;
    u8 inBuf[(TOWN_EVENT_BUILDING_SLOTS + 7) / 8];
    u8 spellBuf[(kNumSpells + 7) / 8];
    i32 numTownEvents;

    townObject->extraInfo = gpGame->townExtraPool.size();

    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        tempTown.m_mapIdentifier = 0;
    } else {
        tempTown.m_mapIdentifier = read_ulong(infile);
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer)) {
        return -1;
    }
    tempTown.playerOwner = char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer)) {
        return -1;
    }
    tempTown.bCustomName = char_buffer;
    if (char_buffer)
        NewSMapHeader::readString(infile, tempTown.cName);

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer)) {
        return -1;
    }
    tempTown.bCustomArmies = char_buffer;
    if (char_buffer) {
        for (x = 0; x < armyGroup::ARMY_GROUP_SLOT_COUNT; ++x) {
            tempTown.townArmy.armies[x] =
                readMapCreatureId(infile, mapVersion);

            count = infile->read(&short_buffer, sizeof(short_buffer));
            if (count < sizeof(short_buffer)) {
                return -1;
            }
            DECODE_LITTLE_ENDIAN_SHORT(short_buffer);
            tempTown.townArmy.numTroops[x] = short_buffer;
        }
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer)) {
        return -1;
    }
    tempTown.bIsGrouped = char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer)) {
        return -1;
    }
    tempTown.bCustomBuildings = char_buffer;

    if (char_buffer) {
        count = infile->read(inBuf, sizeof(inBuf));
        if (count < sizeof(inBuf)) {
            return -1;
        }
        memcpy(&tempTown.BuildingBuiltMask, inBuf, sizeof(inBuf));
        count = infile->read(inBuf, sizeof(inBuf));
        if (count < sizeof(inBuf)) {
            return -1;
        }
        memcpy(&tempTown.BuildingDisabledMask, inBuf, sizeof(inBuf));
    } else {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer)) {
            return -1;
        }
        tempTown.HasFort = char_buffer;
    }

    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        memset(spellBuf, 0, sizeof(spellBuf));
    } else {
        infile->read(spellBuf, sizeof(spellBuf));
        for (x = 0; x < kNumSpells; ++x)
            tempTown.m_fixedSpells[x] =
                (spellBuf[x / 8] & (1 << (x % 8))) != 0;
    }

    count = infile->read(spellBuf, sizeof(spellBuf));
    if (count < sizeof(spellBuf)) {
        return -1;
    }
    for (x = 0; x < kNumSpells; ++x) {
        tempTown.SpellDisabledMask[x] =
            (spellBuf[x / 8] & (1 << (x % 8))) != 0;
    }

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count != sizeof(int_buffer) || int_buffer < 0)
        return -1;
    numTownEvents = int_buffer;
    for (x = 0; x < numTownEvents; ++x) {
        TTownEvent thisEvent;
        if (thisEvent.Read(infile, mapVersion) < 0)
            return -1;
        thisEvent.TownNum = gpGame->townExtraPool.size();
        TownEventList.push_back(thisEvent);
    }

    // The map stores a signed byte. Keep the sentinel until we know
    // whether the selected player is present in this scenario.
    i32 alignmentPlayer = mapVersion >= MAP_FORMAT_SHADOW_OF_DEATH
        ? read_char(infile) : NO_PLAYER;
    const CObjectType& townType = ObjectTypes[townObject->TypeID];
    if (townType.Type == RANDOM_TOWN) {
        if (alignmentPlayer != NO_PLAYER) {
            const CMapHeaderData::TPlayerSlotAttributes& slot =
                gpGame->sMapHeader.PlayerSlotAttributes[alignmentPlayer];
            if (!slot.CanBeHuman && !slot.CanBeComputer)
                alignmentPlayer = NO_PLAYER;
        }
        if (alignmentPlayer == NO_PLAYER)
            alignmentPlayer = tempTown.playerOwner;

        if (alignmentPlayer != NO_PLAYER) {
            tempTown.townType = gpGame->sSetup.alignment[alignmentPlayer];
        } else {
            // Include Conflux when the installation and scenario both allow it.
            i32 legalAlignments = (1 << kNumRoETownTypes) - 1;
            if ((g_installedGameContext == GAME_CONTEXT_AB
                 || g_installedGameContext == GAME_CONTEXT_COMPLETE)
                && gpGame->iGameType >= GAME_TYPE_AB)
                legalAlignments = ALL_TOWN_TYPES_MASK;
            tempTown.townType = pick_alignment(legalAlignments, false);
        }
    } else {
        tempTown.townType = TTownType(townType.Extra);
    }

    gpGame->townExtraPool.push_back(tempTown);

    char padding[kNumTownReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding)) {
        return -1;
    }
    return 0;
}

// Use a hero ID from the map, then the player's reserved hero, then a
// starting hero chosen for that player. The object keeps the chosen ID.
// Only the trailing padding read is checked.
i32 NewfullMap::readHeroData(TAbstractFile* infile, CObject* heroObject,
                             i32 mapVersion)
{
    i32 count;
    std::string name;
    i32 x;
    bool customName;
    bool customExperience;
    i32 experience;
    THeroID HeroID = eHeroNone;
    // Defeat-hero quests refer to this map identifier.
    i32 identifier;
    HeroExtra* hero_data;

    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA)
        identifier = 0;
    else
        identifier = read_ulong(infile);

    const i32 owner = read_char(infile);

    HeroID = read_hero_id(infile, mapVersion);
    const bool isRandomHero = HeroID == eHeroNone;

    customName = read_char(infile) != 0;
    if (customName && NewSMapHeader::readString(infile, name) < 0)
        return -1;

    // Only Shadow of Death has a separate flag for custom experience.
    // Campaigns ignore experience below the lowest starting roll.
    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA
        || mapVersion == MAP_FORMAT_ARMAGEDDONS_BLADE) {
        experience = read_long(infile);
        customExperience = experience != 0
            && (!gbInCampaign || experience >= MIN_STARTING_HERO_EXPERIENCE);
    } else {
        customExperience = read_char(infile) != 0;
        if (customExperience) {
            experience = read_long(infile);
            if (gbInCampaign && experience < MIN_STARTING_HERO_EXPERIENCE)
                customExperience = false;
        } else {
            experience = 0;
        }
    }

    if (isRandomHero) {
        if (u32(owner) >= kNumPlayers)
            return -1;
        if (playerHeroFaces[owner] != eHeroNone) {
            HeroID = playerHeroFaces[owner];
            playerHeroFaces[owner] = eHeroNone;
        } else {
            HeroID = gpGame->GetStartingHeroId(gpGame->sSetup.alignment[owner],
                owner, experience);
        }
    }
    if (u32(HeroID) >= kNumHeroes)
        return -1;
#if HOMM3_FIX_BUGS
    if (owner >= 0 && owner < kNumPlayers
        && gpGame->sSetup.startingHero[owner] == eHeroNone && !Era::plugins())
#else
    // Retail bug: a prison has owner -1. This reads the four bytes before
    // startingHero and would write the prisoner's ID there if they were
    // all 0xff. They hold other settings that are never all 0xff, so
    // nothing is written.
    // "game bug fixes extended.dll" (0x5029C0) leaves the heroes of the map out: only
    // the one who starts in a town gets the artifact chosen as a bonus.
    if (!Era::plugins() && gpGame->sSetup.startingHero[owner] == eHeroNone)
#endif
        gpGame->sSetup.startingHero[owner] = HeroID;

    hero_data = &gpGame->heroExtraPool[HeroID];
    hero_data->m_mapIdentifier = identifier;
    hero_data->Owner = static_cast<char>(owner);
    hero_data->id = HeroID;
    heroObject->extraInfo = HeroID;

    if (customName) {
        hero_data->bCustomName = true;
        strncpy(hero_data->Name, name.c_str(), kMaxHeroNameLength);
        hero_data->Name[kMaxHeroNameLength] = 0;
    }

    if (customExperience) {
        hero_data->m_customExperience = true;
        hero_data->Experience = experience;
    }

    // A random hero uses the map's portrait only in a campaign.
    if (read_char(infile)) {
        u8 portrait = read_uchar(infile);
        if (!isRandomHero || gbInCampaign) {
            hero_data->bCustomPortraitNumber = true;
            hero_data->PortraitNumber = portrait;
        }
    }

    if (read_char(infile) && !hero_data->readMapSkills(infile))
        return -1;

    if (read_char(infile)) {
        hero_data->bCustomArmies = true;
        for (x = 0; x < armyGroup::ARMY_GROUP_SLOT_COUNT; ++x) {
            hero_data->armies[x] =
                readMapCreatureId(infile, mapVersion);
            hero_data->numTroops[x] = read_short(infile);
        }
    }

    hero_data->GroupFormation = read_char(infile) != 0;

    if (read_char(infile) && !hero_data->readMapArtifacts(infile, mapVersion))
        return -1;

    hero_data->PatrolRadius = read_char(infile);

    if (gpGame->sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        if (read_char(infile)) {
            hero_data->m_hasCustomBiography = true;
            hero_data->m_biography = read_string32(infile);
        }

        i32 sex = read_char(infile);
        if (sex != MAP_HERO_DEFAULT_SEX)
            hero_data->m_sex = sex;

        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_ARMAGEDDONS_BLADE) {
            i32 spell = read_char(infile);
            if (spell != MAP_HERO_DEFAULT_SPELL) {
                hero_data->m_customSpells = true;
                hero_data->m_spells = std::bitset<kNumSpells>();
                if (spell != eSpellNone)
                    hero_data->m_spells.set(spell);
            }
        } else {
            if (read_char(infile)) {
                hero_data->m_customSpells = true;
                u8 spellMask[(kNumSpells + 7) / 8];
                infile->read(spellMask, sizeof(spellMask));
                for (i32 spell = 0; spell < kNumSpells; ++spell) {
                    hero_data->m_spells[spell] =
                        (spellMask[spell / 8] & (1 << (spell % 8))) != 0;
                }
            }

            if (read_char(infile)) {
                hero_data->m_customPrimarySkills = true;
                for (i32 skill = 0; skill < kNumPrimarySkills; ++skill) {
                    hero_data->m_primarySkills[skill] =
                        read_uchar(infile);
                }
            }
        }
    }

    char padding[kNumHeroReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    if (ObjectTypes[heroObject->TypeID].Type == PRISON)
        gpGame->heroAllocInfo[HeroID] = hero::HERO_AVAILABILITY_PRISON;
    else
        gpGame->heroAllocInfo[HeroID] = static_cast<i8>(owner);

    hero_data->location = heroObject->get_trigger();
    return 0;
}

i32 NewfullMap::readGarrisonData(TAbstractFile* infile, CObject* garrisonObject,
                                 i32 mapVersion)
{
    i32 count;
    i16 short_buffer;
    char char_buffer;
    i32 x;
    garrison tempGarrison;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempGarrison.playerOwner = char_buffer;

    char padding1[kNumFlaggableObjectReserved];
    count = infile->read(padding1, sizeof(padding1));
    if (count < sizeof(padding1))
        return -1;

    for (x = 0; x < armyGroup::ARMY_GROUP_SLOT_COUNT; ++x) {
        tempGarrison.garrisonArmy.armies[x] =
            readMapCreatureId(infile, mapVersion);

        count = infile->read(&short_buffer, sizeof(short_buffer));
        if (count < sizeof(short_buffer))
            return -1;
        tempGarrison.garrisonArmy.numTroops[x] = short_buffer;
    }

    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        tempGarrison.m_removableTroops = 1;
    } else {
        tempGarrison.m_removableTroops = read_uchar(infile) != 0;
    }

    i32 tx;
    i32 ty;
    garrisonObject->FindTrigger(tx, ty);
    tempGarrison.mapX = static_cast<u8>(tx);
    tempGarrison.mapY = static_cast<u8>(ty);
    tempGarrison.mapZ = garrisonObject->z;

    gpGame->garrisonPool.push_back(tempGarrison);
    garrisonObject->extraInfo = gpGame->garrisonPool.size() - 1;

    char padding2[kNumGarrisonReserved];
    count = infile->read(padding2, sizeof(padding2));
    if (count < sizeof(padding2))
        return -1;
    return 0;
}

// Never called.
// Map readers use NewSMapHeader::readString. This helper leaks its buffer.
std::string read_string(TAbstractFile* infile)
{
    i32 length = read_long(infile);
    if (length <= 0)
        return std::string("");
    char* buffer = new char[length + 1];
    infile->read(buffer, length);
    buffer[length] = 0;
    return std::string(buffer);
}

i32 NewfullMap::readSeerData(TAbstractFile* infile, CObject* seerObject)
{
    TSeerHut SeerData;
    SeerData.read_definition(infile);
    SeerHutList.push_back(SeerData);
    seerObject->extraInfo = SeerHutList.size() - 1;
    if (SeerData.get_quest())
        m_quests.push_back(SeerData.get_quest());
    return 0;
}

void NewfullMap::read_quest_guard(TAbstractFile* infile, CObject* tempObject)
{
    type_quest_guard questGuard;
    questGuard.read_definition(infile);
    m_questGuardList.push_back(questGuard);
    tempObject->extraInfo = m_questGuardList.size() - 1;
    if (questGuard.get_quest())
        m_quests.push_back(questGuard.get_quest());
}

// Retail bug: on a Restoration of Erathia map a Witch Hut teaches only the
// first sixteen secondary skills, except Leadership and Necromancy. No hut
// there has Water Magic, Earth Magic, Tactics, Offense or the others after.
// HD+ allows every skill but Navigation, Leadership and Necromancy, as in
// the random maps it makes.
static void readWitchHutData(TAbstractFile* infile, CObject* tempObject)
{
    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        tempObject->extraInfo = gHDOptions.hdPlus ? HD_PLUS_WITCH_HUT_SKILLS
                                                  : ROE_WITCH_HUT_SKILLS;
    } else {
        tempObject->extraInfo = read_ulong(infile);
    }
}

void NewfullMap::read_random_generator(TAbstractFile* infile,
                                         CObject* object)
{
    type_random_generator dwelling;

    dwelling.m_owner = read_char(infile);

    char padding[kNumFlaggableObjectReserved];
    infile->read(padding, sizeof(padding));

    dwelling.m_linkedTownIdentifier = read_long(infile);
    if (dwelling.m_linkedTownIdentifier == 0)
        dwelling.m_factionMask = read_ushort(infile);

    dwelling.m_minLevel = read_char(infile);
    dwelling.m_maxLevel = read_char(infile);

    dwelling.m_object = object;
    m_randomDwellings.push_back(dwelling);
}

void NewfullMap::read_randomly_aligned_generator(TAbstractFile* infile,
                                              CObject* object)
{
    type_random_generator dwelling;

    dwelling.m_owner = read_char(infile);

    char padding[kNumFlaggableObjectReserved];
    infile->read(padding, sizeof(padding));

    dwelling.m_linkedTownIdentifier = read_long(infile);
    if (dwelling.m_linkedTownIdentifier == 0)
        dwelling.m_factionMask = read_ushort(infile);

    dwelling.m_minLevel = static_cast<i8>(
        ObjectTypes[object->TypeID].Extra);
    dwelling.m_maxLevel = dwelling.m_minLevel;

    dwelling.m_object = object;
    m_randomDwellings.push_back(dwelling);
}

void NewfullMap::read_randomly_leveled_generator(TAbstractFile* infile,
                                                CObject* object)
{
    type_random_generator dwelling;

    dwelling.m_owner = read_char(infile);

    char padding[kNumFlaggableObjectReserved];
    infile->read(padding, sizeof(padding));

    const u32 faction = ObjectTypes[object->TypeID].Extra;
    dwelling.m_factionMask = static_cast<i16>(
        faction < kNumTownTypes ? 1 << faction : 0);
    dwelling.m_linkedTownIdentifier = 0;

    dwelling.m_minLevel = read_char(infile);
    dwelling.m_maxLevel = read_char(infile);

    dwelling.m_object = object;
    m_randomDwellings.push_back(dwelling);
}

// A random dwelling can take its faction from a town read later in the map.
// Resolve the links after reading all objects.
void NewfullMap::update_random_generators()
{
    const i32 dwellingCount = Era::plugins() ? ERA_CREATURE_GENERATOR_1_TYPE_COUNT
                                            : CREATURE_GENERATOR_1_TYPE_COUNT;
    i32 i;
    i32 x;
    i32 y;
    i32 generatorType;
    generator newGenerator;
    i32 townIndex;
    TCreatureType creature;
    i32 level;
    TTownType alignment;
    type_random_generator* dwelling;
    CObjectType* objectType;

    for (i = 0; i < m_randomDwellings.size(); ++i) {
        dwelling = &m_randomDwellings[i];

        if (dwelling->m_linkedTownIdentifier) {
            townIndex = gpGame->townExtraPool.size();
            while (townIndex--) {
                if (gpGame->townExtraPool[townIndex].m_mapIdentifier
                    == dwelling->m_linkedTownIdentifier)
                    break;
            }
            if (townIndex < 0)
                continue;
            alignment = gpGame->townExtraPool[townIndex].townType;
        } else {
            alignment = pick_alignment(dwelling->m_factionMask, false);
        }

        if (u32(alignment) >= kNumTownTypes || dwelling->m_minLevel < 0 ||
            dwelling->m_minLevel > dwelling->m_maxLevel || dwelling->m_maxLevel >= TOWN_DWELLING_SLOTS)
            continue;
        level = Random(dwelling->m_minLevel, dwelling->m_maxLevel);
        creature = gDwellingType[alignment][level];

        if (creature == eCreatureStoneGolem) {
            if (!setObjectType(dwelling->m_object, CREATURE_GENERATOR_4,
                               CREATURE_GENERATOR_4_GOLEM_FACTORY, eTerrainNone))
                continue;
            newGenerator.genClass = CREATURE_GENERATOR_4;
            generatorType = CREATURE_GENERATOR_4_GOLEM_FACTORY;
        } else {
            generatorType = dwellingCount;
            newGenerator.genClass = CREATURE_GENERATOR_1;
            while (generatorType--) {
                if (gCreatureGenerator1Types[generatorType] == creature)
                    break;
            }
            // The patched reverse search at 0x5032BC includes higher
            // subtypes. Only a dwelling with an object row can be placed.
            if (Era::plugins() && Era::dwellingLimit(CREATURE_GENERATOR_1) > dwellingCount) {
                const std::vector<CObjectType>& choices = m_objectTypeTemplates[CREATURE_GENERATOR_1];
                for (u32 j = 0; j < choices.size(); ++j) {
                    const i32 subtype = choices[j].Extra;
                    if (subtype < dwellingCount || subtype <= generatorType)
                        continue;
                    const TCreatureType* row = Era::dwellingCreatures(CREATURE_GENERATOR_1, subtype);
                    if (row && row[0] == creature)
                        generatorType = subtype;
                }
            }
            if (generatorType < 0 ||
                !setObjectType(dwelling->m_object, CREATURE_GENERATOR_1, generatorType, eTerrainNone))
                continue;
        }

        objectType = dwelling->m_object->get_object_type_ptr();
        for (x = 0; x < objectType->Width; ++x) {
            if (!objectType->PassableMask[CObjectType::_getBitPos(x, 0)]
                || objectType->TriggerMask[CObjectType::_getBitPos(x, 0)])
                break;
        }
        dwelling->m_object->x += x;

        dwelling->m_object->FindTrigger(x, y);
        newGenerator.genType = static_cast<i16>(generatorType);
        newGenerator.mapX = static_cast<u8>(x);
        newGenerator.mapY = static_cast<u8>(y);
        newGenerator.mapZ = dwelling->m_object->z;
        newGenerator.Initialize(dwelling->m_owner);

        gpGame->generatorPool.push_back(newGenerator);
        dwelling->m_object->extraInfo = gpGame->generatorPool.size() - 1;
    }
}

// A campaign lists named heroes in the header, then places them and
// the heroes chosen by rank with separate records in the object table.
// Placement uses the owner and the trigger as indices in the live map.
i32 NewfullMap::read_hero_placeholder(TAbstractFile* infile, CObject* tempObject)
{
    u8 record[2];
    if (infile->read(record, sizeof(record)) != sizeof(record) || record[0] >= kNumPlayers)
        return -1;
    i32 x;
    i32 y;
    tempObject->FindTrigger(x, y);
    if (x < 0 || y < 0 || tempObject->z >= GetNumLevels())
        return -1;

    t_hero_placeholder placeholder;
    placeholder.m_object = tempObject;
    placeholder.m_owner = record[0];
    if (record[1] == t_hero_placeholder::HERO_ID_BY_POWER_RATING) {
        placeholder.m_heroId = eHeroNone;
        if (infile->read(&placeholder.m_powerRating, 1) != 1)
            return -1;
    } else {
        if (record[1] >= kNumHeroes)
            return -1;
        placeholder.m_heroId = static_cast<THeroID>(record[1]);
    }

    m_heroPlaceholders.push_back(placeholder);
    return 0;
}

// Keep the full four-byte template ID until the bounds check. A short
// record from a type-specific reader also invalidates the object.
i32 NewfullMap::readObject(TAbstractFile* infile, CObject& tempObject,
                           i32 mapVersion)
{
    i32 count;
    i32 int_buffer;
    char char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObject.x = char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObject.y = char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObject.z = char_buffer;

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count != sizeof(int_buffer) || u32(int_buffer) >= ObjectTypes.size() ||
        u32(int_buffer) >= TMapObjectIndex::absent)
        return -1;
    tempObject.TypeID = static_cast<u16>(int_buffer);

    char padding[kNumObjectReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    i32 result = 0;
    const CObjectType& shape = ObjectTypes[tempObject.TypeID];
    switch (shape.Type) {
    case CREATURE_BANK:
        if (Era::bankOf(CREATURE_BANK, shape.Extra) < 0)
            return -1;
        break;

    case ARTIFACT:
    case RANDOM_ARTIFACT:
    case RANDOM_ARTIFACT_1:
    case RANDOM_ARTIFACT_2:
    case RANDOM_ARTIFACT_3:
    case RANDOM_ARTIFACT_4:
        result = readArtifactData(infile, &tempObject);
        break;

    case HERO:
    case PRISON:
    case RANDOM_HERO:
        result = readHeroData(infile, &tempObject, mapVersion);
        break;

    case BOAT:
        result = readBoatData(infile, &tempObject);
        break;

    case RANDOM_TOWN:
    case TOWN:
        result = readTownData(infile, &tempObject, mapVersion);
        break;

    case MONSTER:
    case RANDOM_MONSTER:
    case RANDOM_MONSTER_1:
    case RANDOM_MONSTER_2:
    case RANDOM_MONSTER_3:
    case RANDOM_MONSTER_4:
    case RANDOM_MONSTER_5:
    case RANDOM_MONSTER_6:
    case RANDOM_MONSTER_7:
        result = readMonsterData(infile, &tempObject);
        break;

    case EVENT:
        result = readEventData(infile, &tempObject, mapVersion);
        break;

    case HERO_PLACEHOLDER:
        result = read_hero_placeholder(infile, &tempObject);
        break;

    case SPELL_SCROLL:
        result = readSpellScrollData(infile, &tempObject);
        break;

    case SHIPYARD:
        result = readShipyardData(infile, &tempObject);
        break;

    case RANDOM_RESOURCE:
    case RESOURCE:
        if (shape.Type == RESOURCE && !validPileSubtype(shape.Extra))
            return -1;
        result = readResourceData(infile, &tempObject);
        break;

    case HOLY_GRAIL:
        result = readHolyGrailData(infile, &tempObject);
        break;

    case BLACK_BOX:
        result = readBlackBoxData(infile, &tempObject, mapVersion);
        break;

    case SCHOLAR:
        result = readScholarData(infile, &tempObject);
        break;

    case SEER:
        result = readSeerData(infile, &tempObject);
        break;

    case SHRINE1:
    case SHRINE2:
    case SHRINE3:
        result = readShrineData(infile, &tempObject);
        break;

    case OCEAN_BOTTLE:
    case SIGN:
        result = readSignData(infile, &tempObject);
        break;

    case MINE:
        if (shape.Extra == NUM_RESOURCES)
            result = readAbandonedMineData(infile, &tempObject);
        else
            result = readMineData(infile, &tempObject);
        break;

    case LIGHTHOUSE:
        result = readMineData(infile, &tempObject);
        break;

    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        result = readGeneratorData(infile, &tempObject);
        break;

    case GARRISON:
        result = readGarrisonData(infile, &tempObject, mapVersion);
        break;

    case RANDOM_DWELLING:
        read_random_generator(infile, &tempObject);
        break;

    case RANDOM_DWELLING_LVL:
        read_randomly_aligned_generator(infile, &tempObject);
        break;

    case RANDOM_DWELLING_FACTION:
        read_randomly_leveled_generator(infile, &tempObject);
        break;

    case QUEST_GUARD:
        read_quest_guard(infile, &tempObject);
        break;

    case WITCH_HUT:
        readWitchHutData(infile, &tempObject);
        break;

    default:
        break;
    }

    return result < 0 ? -1 : 1;
}

i32 NewfullMap::saveObject(TAbstractFile* outfile, CObject& tempObject)
{
    i32 count;
    u16 ushort_buffer;
    char char_buffer;

    char_buffer = tempObject.x;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    char_buffer = tempObject.y;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    char_buffer = tempObject.z;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    ushort_buffer = tempObject.TypeID;
    count = outfile->write(&ushort_buffer, sizeof(ushort_buffer));
    if (count < sizeof(ushort_buffer))
        return -1;
    return 0;
}

i32 NewfullMap::loadObject(TAbstractFile* infile, CObject& tempObject)
{
    i32 count;
    u16 ushort_buffer;
    char char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObject.x = char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObject.y = char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObject.z = char_buffer;

    count = infile->read(&ushort_buffer, sizeof(ushort_buffer));
    if (count != sizeof(ushort_buffer) || ushort_buffer >= ObjectTypes.size())
        return -1;
    tempObject.TypeID = ushort_buffer;
    const CObjectType& shape = ObjectTypes[ushort_buffer];
    if (shape.Type == RESOURCE && !validPileSubtype(shape.Extra))
        return -1;
    if (shape.Type == CREATURE_BANK && Era::bankOf(CREATURE_BANK, shape.Extra) < 0)
        return -1;
    return 0;
}

// The .msk resource supplies dimensions, placement and shadow. The map
// supplies passability and triggers. If the object's mask is missing,
// report its type before replacing the type with its base type.
i32 NewfullMap::readObjectType(TAbstractFile* infile,
                               CObjectType& tempObjectType)
{
    i32 count;
    i32 int_buffer;
    char char_buffer;
    char tempText[100] = { 0 };
    i32 x;
    u8 inBuf[(OBJECT_MASK_CELLS + 7) / 8];

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    if (int_buffer < 3 || u32(int_buffer) >= sizeof(tempText) ||
        infile->read(tempText, int_buffer) != u32(int_buffer))
        return -1;
    tempObjectType.ImageName = tempText;

    std::reverse(tempText, tempText + strlen(tempText));
    tempText[0] = 'k';
    tempText[1] = 's';
    tempText[2] = 'm';
    std::reverse(tempText, tempText + strlen(tempText));

    bool error = false;
    LODFile* maskFile = ResourceManager::PointToSpriteResource(tempText);
    if (maskFile == NULL) {
        error = true;
        maskFile = ResourceManager::PointToSpriteResource(
            "default.msk");
        if (maskFile == NULL)
            return -1;
    }

    ResourceManager::ReadFromResource(maskFile, &char_buffer,
                                            sizeof(char_buffer));
    tempObjectType.Width = char_buffer;
    ResourceManager::ReadFromResource(maskFile, &char_buffer,
                                            sizeof(char_buffer));
    tempObjectType.Height = char_buffer;
    if (u32(tempObjectType.Width) > OBJECT_MASK_WIDTH ||
        u32(tempObjectType.Height) > OBJECT_MASK_HEIGHT)
        return -1;

    ResourceManager::ReadFromResource(maskFile, inBuf, sizeof(inBuf));
    for (x = 0; x < sizeof(inBuf) * 8; ++x) {
        tempObjectType.PlacementMask[x] =
            (inBuf[x / 8] & (1 << (x % 8))) != 0;
    }

    count = infile->read(inBuf, sizeof(inBuf));
    if (count < sizeof(inBuf))
        return -1;
    for (x = 0; x < sizeof(inBuf) * 8; ++x) {
        tempObjectType.PassableMask[x] =
            (inBuf[x / 8] & (1 << (x % 8))) != 0;
    }

    ResourceManager::ReadFromResource(maskFile, inBuf, sizeof(inBuf));
    for (x = 0; x < sizeof(inBuf) * 8; ++x) {
        tempObjectType.ShadowMask[x] =
            (inBuf[x / 8] & (1 << (x % 8))) != 0;
    }

    count = infile->read(inBuf, sizeof(inBuf));
    if (count < sizeof(inBuf))
        return -1;
    for (x = 0; x < sizeof(inBuf) * 8; ++x) {
        tempObjectType.TriggerMask[x] =
            (inBuf[x / 8] & (1 << (x % 8))) != 0;
    }

    char dummy[2];
    count = infile->read(dummy, sizeof(dummy));
    if (count < sizeof(dummy))
        return -1;
    count = infile->read(dummy, sizeof(dummy));
    if (count < sizeof(dummy))
        return -1;

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    if (u32(int_buffer) >= ADVENTURE_OBJECT_TRAIT_COUNT)
        return -1;
    tempObjectType.Type = static_cast<TAdventureObjectType>(int_buffer);
    if (error) {
        sprintf(gText,
                language::Tr("map.error.mask_missing"),
                tempObjectType.ImageName.c_str(),
                gQuickViewText[tempObjectType.Type]);
        platform::showNotice(NULL, gText, language::Tr("map.error.title"), platform::noticePlain);
    }

    tempObjectType.Type = static_cast<TAdventureObjectType>(
        akAdvObjectTypeTraits[tempObjectType.Type].m_baseType);

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    tempObjectType.Extra = int_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObjectType.IsUnderlay = char_buffer != 0;

    char padding[kNumObjectTypeReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    if (error)
        return READ_OBJECT_TYPE_DEFAULT_MASK;
    return READ_OBJECT_TYPE_OK;
}

i32 NewfullMap::saveObjectType(TAbstractFile* outfile,
                               CObjectType& tempObjectType)
{
    i32 count;
    i32 int_buffer;
    char char_buffer;
    u16 ushort_buffer;
    i32 i;
    u8 outBuf[(OBJECT_MASK_CELLS + 7) / 8];

    if (game::saveString(outfile, tempObjectType.ImageName) < 0)
        return -1;

    char_buffer = tempObjectType.Width;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    char_buffer = tempObjectType.Height;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    memset(outBuf, 0, sizeof(outBuf));
    for (i = 0; i < sizeof(outBuf) * 8; ++i) {
        if (tempObjectType.PlacementMask[i])
            outBuf[i / 8] |= 1 << (i % 8);
    }
    count = outfile->write(outBuf, sizeof(outBuf));
    if (count < sizeof(outBuf))
        return -1;

    memset(outBuf, 0, sizeof(outBuf));
    for (i = 0; i < sizeof(outBuf) * 8; ++i) {
        if (tempObjectType.PassableMask[i])
            outBuf[i / 8] |= 1 << (i % 8);
    }
    count = outfile->write(outBuf, sizeof(outBuf));
    if (count < sizeof(outBuf))
        return -1;

    memset(outBuf, 0, sizeof(outBuf));
    for (i = 0; i < sizeof(outBuf) * 8; ++i) {
        if (tempObjectType.ShadowMask[i])
            outBuf[i / 8] |= 1 << (i % 8);
    }
    count = outfile->write(outBuf, sizeof(outBuf));
    if (count < sizeof(outBuf))
        return -1;

    memset(outBuf, 0, sizeof(outBuf));
    for (i = 0; i < sizeof(outBuf) * 8; ++i) {
        if (tempObjectType.TriggerMask[i])
            outBuf[i / 8] |= 1 << (i % 8);
    }
    count = outfile->write(outBuf, sizeof(outBuf));
    if (count < sizeof(outBuf))
        return -1;

    ushort_buffer = tempObjectType.Type;
    count = outfile->write(&ushort_buffer, sizeof(ushort_buffer));
    if (count < sizeof(ushort_buffer))
        return -1;

    int_buffer = tempObjectType.Extra;
    count = outfile->write(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    char_buffer = tempObjectType.IsUnderlay;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    return 1;
}

i32 NewfullMap::loadObjectType(TAbstractFile* infile,
                               CObjectType& tempObjectType)
{
    i32 count;
    i32 int_buffer;
    char char_buffer;
    u16 ushort_buffer;
    i32 x;
    u8 inBuf[(OBJECT_MASK_CELLS + 7) / 8];

    if (game::loadString(infile, tempObjectType.ImageName) < 0)
        return -1;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObjectType.Width = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObjectType.Height = char_buffer;
    if (u32(tempObjectType.Width) > OBJECT_MASK_WIDTH ||
        u32(tempObjectType.Height) > OBJECT_MASK_HEIGHT)
        return -1;

    count = infile->read(inBuf, sizeof(inBuf));
    if (count < sizeof(inBuf))
        return -1;
    for (x = 0; x < sizeof(inBuf) * 8; ++x) {
        tempObjectType.PlacementMask[x] =
            (inBuf[x / 8] & (1 << (x % 8))) != 0;
    }

    count = infile->read(inBuf, sizeof(inBuf));
    if (count < sizeof(inBuf))
        return -1;
    for (x = 0; x < sizeof(inBuf) * 8; ++x) {
        tempObjectType.PassableMask[x] =
            (inBuf[x / 8] & (1 << (x % 8))) != 0;
    }

    count = infile->read(inBuf, sizeof(inBuf));
    if (count < sizeof(inBuf))
        return -1;
    for (x = 0; x < sizeof(inBuf) * 8; ++x) {
        tempObjectType.ShadowMask[x] =
            (inBuf[x / 8] & (1 << (x % 8))) != 0;
    }

    count = infile->read(inBuf, sizeof(inBuf));
    if (count < sizeof(inBuf))
        return -1;
    for (x = 0; x < sizeof(inBuf) * 8; ++x) {
        tempObjectType.TriggerMask[x] =
            (inBuf[x / 8] & (1 << (x % 8))) != 0;
    }

    count = infile->read(&ushort_buffer, sizeof(ushort_buffer));
    if (count < sizeof(ushort_buffer))
        return -1;
    if (ushort_buffer >= ADVENTURE_OBJECT_TRAIT_COUNT)
        return -1;
    tempObjectType.Type = TAdventureObjectType(ushort_buffer);

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    tempObjectType.Extra = int_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObjectType.IsUnderlay = char_buffer != 0;
    return 1;
}

// Remember which types used default.msk so each affected object can
// be reported with its map coordinates.
std::vector<i32> InvalidPlacementList;

// Different images can share a class and subtype. Match all three
// properties when assigning map IDs to the base templates.
void NewfullMap::set_base_type_ids()
{
    i32 i, j;
    for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; ++i) {
        for (j = 0; j < m_objectTypeTemplates[i].size(); ++j)
            m_objectTypeTemplates[i][j].m_mapTypeId = -1;
    }

    for (i = 0; i < ObjectTypes.size(); ++i) {
        TAdventureObjectType objectClass = ObjectTypes[i].Type;
        i32 extra = ObjectTypes[i].Extra;
        j = m_objectTypeTemplates[objectClass].size();
        while (j--) {
            const CObjectType& base = m_objectTypeTemplates[objectClass][j];
            if (base.Extra != extra || base.ImageName != ObjectTypes[i].ImageName)
                continue;
            // A map can reuse a sprite with a different entrance or footprint.
            // New mines and gates must keep their own template.
            if ((objectClass == MINE || objectClass == GARRISON) && Era::plugins() &&
                (base.Width != ObjectTypes[i].Width || base.Height != ObjectTypes[i].Height ||
                 base.PassableMask != ObjectTypes[i].PassableMask || base.TriggerMask != ObjectTypes[i].TriggerMask))
                continue;
            break;
        }
        if (j >= 0)
            m_objectTypeTemplates[objectClass][j].m_mapTypeId = i;
    }
}

// Both files count objects in four bytes. A map can exceed 65535
// records because heroes, boats and events have no drawing index.
// Only allocate the next batch once the preceding records were read.
// Dwellings and campaign placeholders retain pointers into this table.
// Reuse the initial fill object so its animation roll happens once.
static void growMapObjects(NewfullMap& map, i32 declared, const CObject& blank)
{
    const i32 old = map.Objects.size();
    if (!old) {
        map.Objects.resize(declared < TMapObjectIndex::absent ? declared : TMapObjectIndex::absent, blank);
        return;
    }
    const i32 size = declared - old < old ? declared : old + old;
    std::vector<CObject> next(size, blank);
    std::copy(map.Objects.begin(), map.Objects.end(), next.begin());
    const CObject* first = &map.Objects[0];
    i32 i;
    for (i = 0; i < map.m_randomDwellings.size(); ++i) {
        type_random_generator& dwelling = map.m_randomDwellings[i];
        dwelling.m_object = &next[dwelling.m_object - first];
    }
    for (i = 0; i < map.m_heroPlaceholders.size(); ++i) {
        t_hero_placeholder& placeholder = map.m_heroPlaceholders[i];
        placeholder.m_object = &next[placeholder.m_object - first];
    }
    map.Objects.swap(next);
}

i32 NewfullMap::readMapObjects(TAbstractFile* infile, i32 mapVersion)
{
    i32 count;
    i32 int_buffer;
    i32 x;
    i32 numObjects;

    InvalidPlacementList.clear();
    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer)) {
        return -1;
    }
    DECODE_LITTLE_ENDIAN_LONG(int_buffer);

    if (u32(int_buffer) > TMapObjectIndex::absent)
        return -1;
    numObjects = int_buffer;
    ObjectTypes.resize(numObjects);
    for (x = 0; x < ObjectTypes.size(); ++x) {
        count = readObjectType(infile, ObjectTypes[x]);
        if (count < 0)
            return -1;
        if (x == ObjectTypes.size() / 2)
            IncProgressBar(true);
        if (count == READ_OBJECT_TYPE_DEFAULT_MASK)
            InvalidPlacementList.push_back(x);
    }

    set_base_type_ids();
    IncProgressBar(true);

    std::vector<resource*> oldSprites;
    oldSprites.resize(Sprites.size());
    for (x = 0; x < Sprites.size(); ++x)
        oldSprites[x] = Sprites[x];

    Sprites.resize(numObjects);
    for (x = 0; x < ObjectTypes.size(); ++x) {
        Sprites[x] =
            ResourceManager::GetSprite(ObjectTypes[x].ImageName.c_str());
        if (x == ObjectTypes.size() / 3)
            IncProgressBar(true);
        if (x == ObjectTypes.size() / 3 * 2)
            IncProgressBar(true);
    }

    for (x = 0; x < oldSprites.size(); ++x)
        ResourceManager::Dispose(oldSprites[x]);
    oldSprites.clear();

    IncProgressBar(true);

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer)) {
        return -1;
    }
    DECODE_LITTLE_ENDIAN_LONG(int_buffer);

    if (int_buffer < 0 || (int_buffer && ObjectTypes.empty()))
        return -1;
    numObjects = int_buffer;
    // One object is made and copied: an object's constructor draws a
    // random number.
    const CObject blank;
    growMapObjects(*this, numObjects, blank);
    for (x = 0; x < numObjects; ++x) {
        i32 v;
        if (x == Objects.size())
            growMapObjects(*this, numObjects, blank);

        count = readObject(infile, Objects[x], mapVersion);
        if (count < 0)
            return -1;

        for (v = 0; v < InvalidPlacementList.size(); ++v) {
            if (Objects[x].TypeID == InvalidPlacementList[v]) {
                sprintf(gText,
                        language::Tr("map.error.invalid_object"),
                        Objects[x].x, Objects[x].y, Objects[x].z,
                        gQuickViewText[
                            ObjectTypes[Objects[x].TypeID].Type]);
                platform::showNotice(NULL, gText, language::Tr("map.error.title"), platform::noticePlain);
            }
        }

        Objects[x].frameOffset = static_cast<u8>(Random(0, 255));
    }

    IncProgressBar(true);
    return 1;
}

i32 NewfullMap::saveMapObjects(TAbstractFile* outfile)
{
    i32 count;
    i32 int_buffer;
    i32 x;

    if (ObjectTypes.size() > TMapObjectIndex::absent)
        return -1;
    int_buffer = ObjectTypes.size();
    count = outfile->write(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    for (x = 0; x < ObjectTypes.size(); ++x) {
        count = saveObjectType(outfile, ObjectTypes[x]);
        if (count < 0)
            return -1;
    }

    int_buffer = Objects.size();
    count = outfile->write(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    for (x = 0; x < Objects.size(); ++x) {
        count = saveObject(outfile, Objects[x]);
        if (count < 0)
            return -1;
    }
    return 1;
}

// Load the new sprites before disposing of the previous references.
// A sprite can occur in both lists.
i32 NewfullMap::loadMapObjects(TAbstractFile* infile)
{
    i32 count;
    i32 int_buffer;
    i32 x;
    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    if (u32(int_buffer) > TMapObjectIndex::absent)
        return -1;
    ObjectTypes.resize(int_buffer);
    for (x = 0; x < ObjectTypes.size(); ++x) {
        count = loadObjectType(infile, ObjectTypes[x]);
        if (count < 0)
            return -1;
    }

    IncProgressBar(true);
    set_base_type_ids();

    std::vector<resource*> oldSprites;
    oldSprites.resize(Sprites.size());
    for (x = 0; x < Sprites.size(); ++x)
        oldSprites[x] = Sprites[x];

    Sprites.resize(ObjectTypes.size());
    for (x = 0; x < ObjectTypes.size(); ++x) {
        Sprites[x] =
            ResourceManager::GetSprite(ObjectTypes[x].ImageName.c_str());
        if (x == ObjectTypes.size() / 3)
            IncProgressBar(true);
        if (x == ObjectTypes.size() / 3 * 2)
            IncProgressBar(true);
    }

    for (x = 0; x < oldSprites.size(); ++x)
        ResourceManager::Dispose(oldSprites[x]);
    oldSprites.clear();

    IncProgressBar(true);

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    if (int_buffer < 0 || (int_buffer && ObjectTypes.empty()))
        return -1;
    const CObject blank;
    growMapObjects(*this, int_buffer, blank);
    for (x = 0; x < int_buffer; ++x) {
        if (x == Objects.size())
            growMapObjects(*this, int_buffer, blank);
        count = loadObject(infile, Objects[x]);
        if (count < 0)
            return -1;
        Objects[x].frameOffset = static_cast<u8>(Random(0, 255));
    }

    IncProgressBar(true);
    return 1;
}

// Build columns from right to left, each from the bottom up. A blocked
// cell above an open one starts at 1. An open cell copies the height of
// a blocked neighbor on its right. Underlays stay at height zero.
//
//   map    height
//   . .     2 2        . open
//   . #     1 1        # blocked
//   . .     1 1
void NewfullMap::GenerateHeightMap(const CObject& obj,
                                   char (&map)[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT])
{
    i32 type = obj.TypeID;

    memset(map, 0, OBJECT_MASK_CELLS);

    if (!ObjectTypes[type].IsUnderlay) {
        for (i32 Horiz = 0; Horiz < ObjectTypes[type].Width; ++Horiz) {
            i32 height = 1;
            for (i32 Vert = 0; Vert < ObjectTypes[type].Height; ++Vert) {
                if (Vert > 0) {
                    if (!ObjectTypes[type].PassableMask[ObjectTypes[type]._getBitPos(Horiz, Vert)]) {
                        if (ObjectTypes[type].PassableMask[ObjectTypes[type]._getBitPos(Horiz, Vert - 1)])
                            height = 1;
                    }
                }
                if (Horiz > 0) {
                    if (ObjectTypes[type].PassableMask[ObjectTypes[type]._getBitPos(Horiz, Vert)]) {
                        if (!ObjectTypes[type].PassableMask[ObjectTypes[type]._getBitPos(Horiz - 1, Vert)])
                            height = map[Horiz - 1][Vert];
                    }
                }
                map[Horiz][Vert] = static_cast<char>(height);
                ++height;
            }
        }
    }
}

// For equal heights, compare the two objects across their whole overlap.
// The old object's height comes from the cell list.
void NewfullMap::StampObject(NewmapCell& thisCell,
                             NewmapCell::TObjectCell& objCell)
{
    std::vector<NewmapCell::TObjectCell>& list = thisCell.ObjectCellList;
    std::vector<NewmapCell::TObjectCell>::iterator pos
        = list.end();
    char HeightMap[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT];
    CObject* Obj = &Objects[objCell.ObjectIndex];

    GenerateHeightMap(*Obj, HeightMap);

    for (;;) {
        if (pos == list.begin())
            break;
        NewmapCell::TObjectCell& nextCellObjInfo = *(pos - 1);
        if (objCell.Height > nextCellObjInfo.Height)
            break;

        if (objCell.Height == nextCellObjInfo.Height) {
            bool bMustCover = false;
            CObject* mapObj = &Objects[nextCellObjInfo.ObjectIndex];

            RECT thisObjRect;
            thisObjRect.left = Obj->x - ObjectTypes[Obj->TypeID].Width + 1;
            thisObjRect.top = Obj->y - ObjectTypes[Obj->TypeID].Height + 1;
            thisObjRect.right = Obj->x + 1;
            thisObjRect.bottom = Obj->y + 1;

            RECT mapObjRect;
            mapObjRect.left = mapObj->x
                - ObjectTypes[mapObj->TypeID].Width + 1;
            mapObjRect.top = mapObj->y
                - ObjectTypes[mapObj->TypeID].Height + 1;
            mapObjRect.right = mapObj->x + 1;
            mapObjRect.bottom = mapObj->y + 1;

            RECT intersection;
            platform::intersectRect(&intersection, &thisObjRect, &mapObjRect);
            if (intersection.left < 0)
                intersection.left = 0;
            if (intersection.top < 0)
                intersection.top = 0;
            if (intersection.right > MAP_WIDTH)
                intersection.right = MAP_WIDTH;
            if (intersection.bottom > MAP_HEIGHT)
                intersection.bottom = MAP_HEIGHT;

            for (i32 IX = intersection.left; IX < intersection.right; ++IX) {
                i32 objBeingPlacedX = Obj->x - IX;
                for (i32 IY = intersection.top; IY < intersection.bottom; ++IY) {
                    i32 objBeingPlacedY = Obj->y - IY;
                    i32 objBeingPlacedHeight = HeightMap[objBeingPlacedX][objBeingPlacedY];
                    NewmapCell* testCell = gpGame->worldMap.cell(
                        IX, IY, Obj->z);
                    std::vector<NewmapCell::TObjectCell>& pOnMapList = testCell->ObjectCellList;
                    std::vector<NewmapCell::TObjectCell>::const_iterator pOnMapCellInfo = pOnMapList.begin();
                    // An object put back by a replay can meet a neighbor
                    // that is missing from part of its area. It goes below
                    // that neighbor. The original searched on past the end
                    // of the cell's list and compared with whatever lay
                    // there.
                    while (pOnMapCellInfo != pOnMapList.end()
                           && pOnMapCellInfo->ObjectIndex != nextCellObjInfo.ObjectIndex)
                        ++pOnMapCellInfo;
                    if (pOnMapCellInfo == pOnMapList.end()) {
                        bMustCover = true;
                        break;
                    }
                    i32 objOnMapHeight = pOnMapCellInfo->Height;
                    if (objOnMapHeight > objBeingPlacedHeight) {
                        bMustCover = true;
                        break;
                    }
                }
                if (bMustCover)
                    break;
            }
            if (!bMustCover)
                break;
        }

        --pos;
    }

    list.insert(pos, objCell);
}

// A trigger takes precedence over a flag, then a blocking object,
// then a hole. Each search starts with the topmost object.
void NewfullMap::calc_cell_extra(NewmapCell& thisCell, bool bSetExtraInfo)
{
    if (bSetExtraInfo && thisCell.object_type_index >= 0
        && thisCell.object_type_index < Objects.size())
        Objects[thisCell.object_type_index].extraInfo = thisCell.extraInfo;

    const i32 previousTrigger = thisCell.is_trigger ? thisCell.object_type_index : NO_OBJECT_INDEX;
    thisCell.object_type_index = -1;
    thisCell.IsBlocked = 0;
    if (thisCell.GroundSet == eTerrainRock)
        thisCell.IsBlocked = 1;

    thisCell.Passable = 1;
    thisCell.type = NOTHING;
    thisCell.is_trigger = 0;
    if (thisCell.IsBeachBorder && thisCell.GroundSet != eTerrainWater)
        thisCell.type = ANCHOR_POINT;

    std::vector<NewmapCell::TObjectCell>& list = thisCell.ObjectCellList;
    std::vector<NewmapCell::TObjectCell>::reverse_iterator pos;

    for (pos = list.rbegin(); pos != list.rend(); pos++) {
        const CObject& object = Objects[pos->ObjectIndex];
        const CSprite* sprite = Sprites[object.TypeID];
        if (sprite && sprite->GetNumFrames() > 1)
            thisCell.Animated = 1;
    }

    for (pos = list.rbegin(); pos != list.rend(); pos++) {
        const CObject& object = Objects[pos->ObjectIndex];
        const CObjectType& object_type = ObjectTypes[object.TypeID];
        if (object_type.TriggerMask[CObjectType::_getBitPos(pos->CellX, pos->CellY)]) {
            // A trigger cell can hold its object's own state in
            // objectIndex: a Refugee Camp keeps the week's creature there.
            // Recounting the cell after a neighbour is erased (a guard
            // whose picture covers the camp's entrance) reset it to the
            // type's value, so the camp offered Pikemen until the next
            // week. With HD+ a recount keeps the value while the same
            // object is still the cell's trigger.
            const bool sameTrigger = pos->ObjectIndex == previousTrigger;
            thisCell.object_type_index = pos->ObjectIndex;
            thisCell.type = object_type.Type;
            thisCell.is_trigger = 1;
            // Retail bug: a Refugee Camp keeps its creature here, and its
            // type says 0, the Pikeman. When another object that covers the
            // entrance is added or removed, such as a monster beside it, the
            // camp offers Pikemen until the next week.
            // The rules keep the camp's creature in every recount.
            const bool keepsState = (gHDOptions.hdPlus && sameTrigger)
                || (Era::plugins() && object_type.Type == REFUGEE_CAMP);
            if (bSetExtraInfo || !keepsState)
                thisCell.objectIndex = static_cast<i16>(object_type.Extra);
            if (bSetExtraInfo)
                thisCell.extraInfo = object.extraInfo;
            return;
        }
    }

    for (pos = list.rbegin(); pos != list.rend(); pos++) {
        const CObject& object = Objects[pos->ObjectIndex];
        const CObjectType& object_type = ObjectTypes[object.TypeID];
        if (hasFlag(object_type.Type)) {
            if (!object_type.PassableMask[CObjectType::_getBitPos(pos->CellX, pos->CellY)]) {
                thisCell.object_type_index = pos->ObjectIndex;
                thisCell.type = object_type.Type;
                thisCell.objectIndex = static_cast<i16>(object_type.Extra);
                if (bSetExtraInfo)
                    thisCell.extraInfo = object.extraInfo;
                thisCell.IsBlocked = 1;
                thisCell.Passable = 0;
                return;
            }
        }
    }

    for (pos = list.rbegin(); pos != list.rend(); pos++) {
        const CObject& object = Objects[pos->ObjectIndex];
        const CObjectType& object_type = ObjectTypes[object.TypeID];
        if (!object_type.PassableMask[CObjectType::_getBitPos(pos->CellX, pos->CellY)]) {
            thisCell.object_type_index = pos->ObjectIndex;
            thisCell.type = object_type.Type;
            thisCell.objectIndex = static_cast<i16>(object_type.Extra);
            // AddStrObject writes a bank number at the entrance only.
            // Its other blocked squares retain the initial all-ones word.
            if (bSetExtraInfo)
                thisCell.extraInfo = object_type.Type == CREATURE_BANK && Era::plugins()
                    ? 0xffffffffU : object.extraInfo;
            thisCell.IsBlocked = 1;
            thisCell.Passable = 0;
            return;
        }
    }

    for (pos = list.rbegin(); pos != list.rend(); pos++) {
        const CObject& object = Objects[pos->ObjectIndex];
        const CObjectType& object_type = ObjectTypes[object.TypeID];
        if (object_type.Type == TERRAIN_HOLE) {
            thisCell.object_type_index = pos->ObjectIndex;
            thisCell.type = object_type.Type;
            thisCell.objectIndex = static_cast<i16>(object_type.Extra);
            if (bSetExtraInfo)
                thisCell.extraInfo = object.extraInfo;
            return;
        }
    }
}

void NewfullMap::CalculateCellExtra(NewmapCell& thisCell, bool bSetExtraInfo)
{
    hero* thisHero = NULL;
    boat* thisBoat = NULL;
    i32 boatID;
    bool HeroIsObscuring = false;
    bool BoatIsObscuring = false;

    if (thisCell.get_map_object() == EVENT)
        return;

    if (thisCell.type == HERO) {
        thisHero = gpGame->GetHero(thisCell.GetHeroId());
        HeroIsObscuring = true;
        thisHero->restore_cell();
    }

    if (thisCell.type == BOAT) {
        boatID = thisCell.extraInfo;
        thisBoat = gpGame->GetBoat(boatID);
        BoatIsObscuring = true;
        thisBoat->restore_cell();
    }

    calc_cell_extra(thisCell, bSetExtraInfo);
    if (thisCell.type == GARRISON && Era::plugins())
        Era::normalizeGate(thisCell);
    if (Era::gateClosed(thisCell))
        thisCell.IsBlocked = true;

    if (HeroIsObscuring)
        thisHero->obscure_cell();
    if (BoatIsObscuring)
        thisBoat->obscure_cell();
}

// Events mark their trigger cells without entering the drawing list.
i32 NewfullMap::PlaceObject(i32 ObjectIndex, bool setExtraInfo)
{
    char HeightMap[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT];
    if (u32(ObjectIndex) >= Objects.size())
        return -1;
    CObject* Obj = &Objects[ObjectIndex];
    if (Obj->TypeID >= ObjectTypes.size())
        return -1;
    const CObjectType& objectType = ObjectTypes[Obj->TypeID];
    const TAdventureObjectType objectClass = Obj->get_type();
    if (objectClass == HOLY_GRAIL || objectClass == HERO || objectClass == RANDOM_HERO ||
        objectClass == HERO_PLACEHOLDER || objectClass == BOAT)
        return 0;

    // Only the drawn objects need a two-byte index in a cell.
    if (Obj->z >= GetNumLevels() || (objectClass != EVENT && ObjectIndex >= TMapObjectIndex::absent))
        return -1;
    GenerateHeightMap(*Obj, HeightMap);

    // Walk up each column from right to left. The object starts at the
    // lower right of the 8 x 6 mask, whatever its own size.
    //
    //     Horiz  2   1   0
    //   Vert 1  37  38  39      mask bits for a 3 x 2 object
    //        0  45  46  47  <-  (Obj->x, Obj->y)
    for (i32 Horiz = 0; Horiz < objectType.Width; ++Horiz) {
        if (Obj->x - Horiz < 0 || Obj->x - Horiz >= MAP_WIDTH)
            continue;

        for (i32 Vert = 0; Vert < objectType.Height; ++Vert) {
            if (Obj->y - Vert < 0 || Obj->y - Vert >= MAP_HEIGHT)
                continue;

            NewmapCell* thisCell = gpGame->worldMap.cell(
                Obj->x - Horiz, Obj->y - Vert, Obj->z);

            if (objectClass == EVENT) {
                if (objectType.TriggerMask[CObjectType::_getBitPos(Horiz, Vert)]) {
                    thisCell->type = EVENT;
                    thisCell->is_trigger = 0;
                    thisCell->IsBlocked = 0;
                    thisCell->extraInfo = Obj->extraInfo;
                }
                continue;
            }

            NewmapCell::TObjectCell objCell;
            // Retail bug: from object 65,536 on, after many holes or months
            // of new monsters, the tile gets the number of an older object.
            // The cell's own copy is signed: objects from 32,768 on can never
            // be removed again.
            objCell.ObjectIndex = static_cast<u16>(ObjectIndex);
            objCell.CellX = Horiz;
            objCell.CellY = Vert;
            objCell.Height = HeightMap[Horiz][Vert];
            StampObject(*thisCell, objCell);
            CalculateCellExtra(*thisCell, setExtraInfo);
        }
    }
    return 0;
}

i32 NewfullMap::placeObjects()
{
    for (i32 x = 0; x < Objects.size(); ++x) {
        if (PlaceObject(x, true) < 0)
            return -1;
    }
    return 0;
}

void NewfullMap::hero_defeated(THeroID heroId, i32 player)
{
    for (u32 i = 0; i < m_quests.size(); ++i)
        m_quests[i]->hero_defeated(heroId, player);
}

void NewfullMap::monster_defeated(type_point point, i32 player)
{
    for (u32 i = 0; i < m_quests.size(); ++i)
        m_quests[i]->monster_defeated(point, player);
}

void NewfullMap::read_base_types()
{
    TObjectTypeTable objectTypeTable;
    objectTypeTable.load(
        "objects.txt");

    for (u32 i = 0; i < objectTypeTable.m_objectTypes.size(); ++i) {
        i32 objectType = objectTypeTable.m_objectTypes[i].getType();
        m_objectTypeTemplates[objectType].push_back(
            CObjectType(objectTypeTable.m_objectTypes[i]));
    }
    Era::readLandmarks(*this);
    Era::readExtraTemplates(*this);
}

// The caller must supply a subtype present in the template list.
CObjectType* NewfullMap::get_type(TAdventureObjectType objectType, i32 extra)
{
    i32 i = m_objectTypeTemplates[objectType].size();
    while (i--) {
        if (m_objectTypeTemplates[objectType][i].Extra == extra)
            break;
    }
    return &m_objectTypeTemplates[objectType][i];
}

// Add the template and its sprite to the map the first time a matching
// object is placed. Terrain -1 accepts any template for the subtype.
bool NewfullMap::setObjectType(CObject* object, i32 objectType,
                               i32 objectIndex, i32 terrain)
{
    if (!object || u32(objectType) >= ADVENTURE_OBJECT_TRAIT_COUNT ||
        (terrain != eTerrainNone && u32(terrain) >= kNumTerrainTypes))
        return false;
    i32 i = m_objectTypeTemplates[objectType].size();
    while (i--) {
        if (m_objectTypeTemplates[objectType][i].Extra != objectIndex)
            continue;
        if (terrain == -1
            || m_objectTypeTemplates[objectType][i].m_recommendedTerrainMask[terrain])
            break;
    }

    if (i < 0)
        return false;

    CObjectType& shape = m_objectTypeTemplates[objectType][i];
    if (shape.m_mapTypeId < 0) {
        if (ObjectTypes.size() >= TMapObjectIndex::absent)
            return false;
        shape.m_mapTypeId = ObjectTypes.size();
        ObjectTypes.push_back(shape);
        Sprites.push_back(ResourceManager::GetSprite(shape.ImageName.c_str()));
    }

    object->TypeID = shape.m_mapTypeId;
    return true;
}

CObjectType::CObjectType()
{
}

// Copy the four cell masks and the recommended terrain mask. The game
// uses the latter to select a template for the terrain.
CObjectType::CObjectType(const TObjectType& source)
{
    u32 x;
    u32 y;
    i32 pos;

    ImageName = source.getImageName();
    Width = source.getWidth();
    Height = source.getHeight();

    for (y = 0; y < OBJECT_MASK_HEIGHT; y++) {
        for (x = 0; x < OBJECT_MASK_WIDTH; x++) {
            pos = _getBitPos(x, y);
            PlacementMask[pos] = source.getBCellPlaced(x, y);
            PassableMask[pos] = source.getBCellPassable(x, y);
            ShadowMask[pos] = source.getBCellShadow(x, y);
            TriggerMask[pos] = source.getBCellTrigger(x, y);
        }
    }

    for (pos = 0; pos < kNumTerrainTypes; pos++)
        m_recommendedTerrainMask[pos] = source.getRecommendedTerrainMask()[pos];

    Type = TAdventureObjectType(source.getType());
    Extra = source.getExtra();
    IsUnderlay = source.getBUnderlay();
}
