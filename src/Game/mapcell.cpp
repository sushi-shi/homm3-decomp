#include "text.h"
#include "objnames.h"

#include <stdexcept>
#include <stdio.h>
#include <string.h>
#include "platform.h"

#include "mapcell.h"
#include "packed_bits.h"

#include "advmgr.h"
#include "advmgr_objects.h"
#include "csprite.h"
#include "game.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "newgame.h"
#include "resourcemanager.h"
#include "smackmgr.h"
#include "terrain.h"

void ExtraInfoUnion::SetCellVisited(short player)
{
    if (player < 0 || player >= kNumPlayers)
        return;

    int team = gpGame->GetTeam(player);

    for (int x = 0; x < kNumPlayers; ++x) {
        if (gpGame->sMapHeader.teamInfo[x] == team)
            item_id.visited_bits |= 1 << x;
    }
}

int NewfullMap::readTimedEventList(TAbstractFile* infile, int mapVersion)
{
    int count;
    if (readValue(infile, count) < sizeof(count))
        return -1;

    TimedEventList.resize(count);
    for (int x = 0; x < TimedEventList.size(); ++x) {
        if (TimedEventList[x].Read(infile, mapVersion) < 0)
            return -1;
    }
    return 0;
}

// The timed-event record. Field order is fixed independently by Save:
// message, seven resource deltas, the player mask, the two apply-to flags,
// then the first-occurrence day and the repeat interval.

// The record carries TWO strings and the first is read into a throwaway -
// `readString` runs once against a local and once against Message, which is
// why this body owns a std::string it never reads and why every error path
// below the first read releases it. The first-occurrence day is incremented
// after reading, so the stream stores it zero-based. And the record ends with
// sixteen discarded bytes.

// The apply-to-human flag is gated on the map format: Shadow of Death maps
// (format 28) store it; older formats force it on rather than read it.
int TTimedEvent::Read(TAbstractFile* infile, int mapVersion)
{
    int count;
    std::string throwAway;
    count = NewSMapHeader::readString(infile, throwAway);
    count = NewSMapHeader::readString(infile, Message);

    count = infile->read(ResQty, sizeof(ResQty));
    if (count < sizeof(ResQty)) {
        return -1;
    }
    count = infile->read(&PlayerFlags, sizeof(PlayerFlags));
    if (count < sizeof(PlayerFlags)) {
        return -1;
    }

    if (mapVersion >= MAP_FORMAT_SHADOW_OF_DEATH) {
        m_applyToHuman = readValue<signed char>(infile) != 0;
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

    char padding[16];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding)) {
        return -1;
    }
    return 0;
}

int NewfullMap::saveTimedEventList(TAbstractFile* outfile)
{
    int int_buffer;
    int count;
    int x;
    int err;

    int_buffer = TimedEventList.size();
    count = writeLittleEndianValue(outfile, int_buffer);
    if (count < sizeof(int_buffer))
        return -1;

    for (x = 0; x < TimedEventList.size(); ++x) {
        err = TimedEventList[x].Save(outfile);
        if (err < 0)
            return -1;
    }
    return 0;
}

int TTimedEvent::Save(TAbstractFile* outfile)
{
    if (game::saveString(outfile, Message) < 0)
        return -1;
    if (static_cast<unsigned>(outfile->write(ResQty, sizeof(ResQty)))
        < sizeof(ResQty))
        return -1;
    if (static_cast<unsigned>(outfile->write(&PlayerFlags, 1)) < 1)
        return -1;

    writeValue<unsigned char>(outfile, m_applyToHuman);

    if (static_cast<unsigned>(outfile->write(&ApplyToComputer, 1)) < 1)
        return -1;
    if (static_cast<unsigned>(outfile->write(&FirstTime, 2)) < 2)
        return -1;
    return static_cast<unsigned>(outfile->write(&Interval, 2)) < 2 ? -1 : 0;
}

int NewfullMap::loadTimedEventList(TAbstractFile* infile, int saveVersion)
{
    int count;
    if (readValue(infile, count) < sizeof(count))
        return -1;

    TimedEventList.resize(count);
    for (int x = 0; x < TimedEventList.size(); ++x) {
        if (TimedEventList[x].Load(infile, saveVersion) < 0)
            return -1;
    }
    return 0;
}

int TTimedEvent::Load(TAbstractFile* infile, int saveVersion)
{
    if (game::loadString(infile, Message) < 0)
        return -1;
    if (static_cast<unsigned>(infile->read(ResQty, sizeof(ResQty)))
        < sizeof(ResQty))
        return -1;
    if (static_cast<unsigned>(infile->read(&PlayerFlags, 1)) < 1)
        return -1;

    if (saveVersion >= 42) {
        m_applyToHuman = readValue<signed char>(infile) != 0;
    } else {
        m_applyToHuman = 1;
    }

    if (static_cast<unsigned>(infile->read(&ApplyToComputer, 1)) < 1)
        return -1;
    if (static_cast<unsigned>(infile->read(&FirstTime, 2)) < 2)
        return -1;
    return static_cast<unsigned>(infile->read(&Interval, 2)) < 2 ? -1 : 0;
}

int TTownEvent::Read(TAbstractFile* infile, int mapVersion)
{
    unsigned char inBuf[6];
    char padding[4];

    TTimedEvent::Read(infile, mapVersion);

    if (infile->read(inBuf, sizeof(inBuf)) < sizeof(inBuf))
        return -1;
    memcpy(&BuildBuildings, inBuf, sizeof(inBuf));

    if (infile->read(generatorBonuses,
                     sizeof(generatorBonuses))
        < sizeof(generatorBonuses))
        return -1;

    if (infile->read(padding, sizeof(padding)) < sizeof(padding))
        return -1;
    return 0;
}

int NewfullMap::saveTownEventList(TAbstractFile* outfile)
{
    int int_buffer;
    int count;
    int x;
    int err;

    int_buffer = TownEventList.size();
    count = writeScalar(outfile, int_buffer);
    if (count < sizeof(int_buffer))
        return -1;

    for (x = 0; x < TownEventList.size(); ++x) {
        err = TownEventList[x].Save(outfile);
        if (err < 0)
            return -1;
    }
    return 0;
}

int TTownEvent::Save(TAbstractFile* outfile)
{
    TTimedEvent::Save(outfile);
    if (static_cast<unsigned>(outfile->write(&TownNum, sizeof(TownNum)))
        < sizeof(TownNum))
        return -1;
    if (static_cast<unsigned>(outfile->write(&BuildBuildings,
                                             sizeof(BuildBuildings)))
        < sizeof(BuildBuildings))
        return -1;
    if (static_cast<unsigned>(outfile->write(generatorBonuses,
                                             sizeof(generatorBonuses)))
        < sizeof(generatorBonuses))
        return -1;
    return 0;
}

int NewfullMap::loadTownEventList(TAbstractFile* infile, int saveVersion)
{
    int count;
    if (readValue(infile, count) < sizeof(count))
        return -1;

    TownEventList.resize(count);
    for (int x = 0; x < TownEventList.size(); ++x) {
        if (TownEventList[x].Load(infile, saveVersion) < 0)
            return -1;
    }
    return 0;
}

int TTownEvent::Load(TAbstractFile* infile, int saveVersion)
{
    TTimedEvent::Load(infile, saveVersion);
    if (static_cast<unsigned>(infile->read(&TownNum, sizeof(TownNum)))
        < sizeof(TownNum))
        return -1;
    if (static_cast<unsigned>(infile->read(&BuildBuildings,
                                           sizeof(BuildBuildings)))
        < sizeof(BuildBuildings))
        return -1;
    if (static_cast<unsigned>(infile->read(generatorBonuses,
                                           sizeof(generatorBonuses)))
        < sizeof(generatorBonuses))
        return -1;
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
        const hero* current_hero = gpGame->GetHero(extraInfo);
        return current_hero->get_obscured_object();
    }
    if (type == BOAT) {
        const boat* current_boat = gpGame->GetBoat(extraInfo);
        return current_boat->get_obscured_object();
    }
    return type;
}

unsigned long NewmapCell::get_map_extraInfo() const
{
    if (type == HERO)
        return gpGame->GetHero(extraInfo)->get_obscured_extra_info();
    if (type == BOAT)
        return gpGame->GetBoat(extraInfo)->get_obscured_extra_info();
    return extraInfo;
}

bool NewmapCell::cell_is_trigger() const
{
    if (type == HERO) {
        const hero* current_hero = gpGame->GetHero(extraInfo);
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
    if (object_type != ANCHOR_POINT) {
        if (object_type != HOLY_GRAIL && object_type != NOTHING)
            return false;
    } else {
        for (long i = 0; i < ObjectCellList.size(); ++i) {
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
            && ((extraInfo >> 10) & giCurPlayerBit))
            return true;

        if (!gpCurPlayer->IsLocalHuman()
            && (extraInfo & 0x40000)
            && ((extraInfo >> 10) & giCurPlayerBit))
            return true;
    }
    return false;
}

TAdventureObjectType NewmapCell::get_special_terrain() const
{
    if (type == HERO && (cellFlags & 0x1000)) {
        const hero* our_hero = gpGame->GetHero(extraInfo);
        if (our_hero->get_obscured_object() == GARRISON
                && our_hero->obscured_is_trigger()
                && objectIndex == 1)
            return GARRISON;
    }

    if (type == GARRISON
            && (cellFlags & 0x1000)
            && objectIndex == 1)
        return type;

    for (int i = ObjectCellList.size(); i-- > 0;) {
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

int NewmapCell::getMagicTerrainType()
{
    switch (get_special_terrain()) {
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

NewfullMap::NewfullMap()
    : cellData(NULL)
{
}

// Complete additionally disposes the sprite resources here.
NewfullMap::~NewfullMap()
{
    Close();

    unsigned int i;

    for (i = 0; i < Sprites.size(); ++i)
        ResourceManager::Dispose(Sprites[i]);
    Sprites.clear();
}

// Complete extends this with map-object deletion/clear, the sequence the
// destructor and init share; sprite disposal stays destructor-only.
void NewfullMap::Close()
{
    if (cellData) {
        delete[] cellData;
        cellData = NULL;
    }

    for (unsigned int i = 0; i < m_mapObjectData.size(); ++i)
        delete m_mapObjectData[i];
    m_mapObjectData.clear();
}

void NewfullMap::Init(int size, bool two_layers)
{
    Size = size;
    HasTwoLevels = two_layers;

    Close();

    int MapExtraSize = (two_layers != 0) + 1;
    MapExtraSize *= Size;
    MapExtraSize *= Size;
    cellData = new NewmapCell[MapExtraSize];

    if (mapExtra)
        delete[] mapExtra;
    mapExtra = new unsigned short[MapExtraSize];
    memset(mapExtra, 0, MapExtraSize * sizeof(*mapExtra));
}

int NewfullMap::Read(TAbstractFile* infile, int size, bool two_layers,
                     int mapVersion)
{
    Init(size, two_layers);

    if (readMapLayer(infile, size, 0) < 0)
        return -1;
    if (two_layers) {
        if (readMapLayer(infile, size, 1) < 0)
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

    if (readMapObjects(infile, mapVersion) < 0)
        return -1;
    if (readTimedEventList(infile, mapVersion) < 0)
        return -1;

    resolveRandomDwellings();

    placeObjects();

    initializeShipyardBoatPositions();
    return 0;
}

// Savegame-only quest-guard list loader. Load calls this only for version 25
// and newer, immediately after the older seer-hut list.

// The quest pointer is a named local read once before the test.
void NewfullMap::loadQuestGuardList(
    TAbstractFile* infile, int saveVersion)
{
    int count = readLittleEndianValue<unsigned short>(infile);
    m_questGuardList.resize(count);
    for (int i = 0; i < count; ++i) {
        m_questGuardList[i].load(infile, saveVersion);
        CMapObjectData* quest = static_cast<CMapObjectData*>(
            static_cast<void*>(m_questGuardList[i].getQuest()));
        if (quest)
            m_mapObjectData.push_back(quest);
    }
}

int NewfullMap::loadSeerList(TAbstractFile* infile, int saveVersion)
{
    short seerCount;
    if (readValue(infile, seerCount) < sizeof(seerCount))
        return -1;

    SeerHutList.resize(seerCount);
    int spriteNum;
    for (spriteNum = 0; spriteNum < SeerHutList.size(); ++spriteNum) {
        SeerHutList[spriteNum].load(infile, saveVersion);
        CMapObjectData* quest = static_cast<CMapObjectData*>(
            static_cast<void*>(SeerHutList[spriteNum].m_quest));
        if (quest)
            m_mapObjectData.push_back(quest);
    }
    return 0;
}

int NewfullMap::saveSeerList(TAbstractFile* outfile)
{
    if (static_cast<unsigned>(writeValue<short>(outfile, static_cast<short>(SeerHutList.size()))) < 2)
        return -1;
    for (unsigned int i = 0; i < SeerHutList.size(); ++i)
        SeerHutList[i].save(outfile);
    return 0;
}

// The count is narrowed at the serialization boundary.
void NewfullMap::saveQuestGuardList(TAbstractFile* outfile)
{
    int count = m_questGuardList.size();
    writeLittleEndianValue<unsigned short>(outfile, count);
    for (int i = 0; i < m_questGuardList.size(); ++i)
        m_questGuardList[i].save(outfile);
}

int NewfullMap::Load(TAbstractFile* infile, int size, bool two_layers,
                     int saveVersion)
{
    int count;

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
    count = loadBlackBoxList(infile, saveVersion);
    if (count < 0)
        return -1;
    count = loadTreasureList(infile);
    if (count < 0)
        return -1;
    count = loadMonsterList(infile);
    if (count < 0)
        return -1;

    count = loadSeerList(infile, saveVersion);
    if (count < 0)
        return -1;

    if (saveVersion >= 25)
        loadQuestGuardList(infile, saveVersion);

    count = loadTimedEventList(infile, saveVersion);
    if (count < 0)
        return -1;
    count = loadTownEventList(infile, saveVersion);
    if (count < 0)
        return -1;

    IncProgressBar(true);
    return 0;
}

// The save-game driver: two layers, the objects, then the five custom
// record sets in the order their vectors sit in the class - black boxes,
// treasure, monsters, seer huts, quest guards - and finally the two event
// lists. The five custom sets' headers are two-byte counts taken from
// size(); the object and event lists' are four-byte.

// Complete's seer pool belongs to this map; the friend relationship
// permits calling private TSeerHut::save.
int NewfullMap::Save(TAbstractFile* outfile, int size, unsigned char two_layers)
{
    int count;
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

    count = saveSeerList(outfile);
    if (count < 0)
        return -1;
    saveQuestGuardList(outfile);

    count = saveTimedEventList(outfile);
    if (count < 0)
        return -1;
    count = saveTownEventList(outfile);
    if (count < 0)
        return -1;
    return 0;
}

// The .h3m map-layer reader, and NOT the twin of saveMapLayer: the map
// format carries seven bytes per cell where the save format carries the
// whole record. Six of them are the terrain/river/road set-index pairs;
// the seventh is a flag byte whose low six bits are the mirror flags, one
// bit each, and whose bit 6 marks a coastal square.

// Everything after that byte is derived, not read, which is why this body
// writes flags the stream never mentions:
//   - a coastal square on anything but water becomes an ANCHOR_POINT and
//     loses its trigger bit;
//   - rock is the one impassable ground;
//   - shallow water (index below 20) is beach border;
//   - water, lava, rivers and roads are the animated surfaces.
// The flag byte's bit 6 and the cell's Passable bit share a position by
// coincidence; the byte is tested with `& 0x40` and never stored whole.

int NewfullMap::readMapLayer(TAbstractFile* infile, int size, int layer)
{
    NewmapCell* c = cell(0, 0, layer);

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            char char_buffer;
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->GroundSet = static_cast<TTerrainType>(char_buffer);
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->GroundIndex = char_buffer;
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->RiverSet = static_cast<TRiverType>(char_buffer);
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->RiverIndex = char_buffer;
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->RoadSet = static_cast<TRoadType>(char_buffer);
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->RoadIndex = char_buffer;

            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->GroundFlippedHorizontal = (char_buffer & 0x01) != 0;
            c->GroundFlippedVertical = (char_buffer & 0x02) != 0;
            c->RiverFlippedHorizontal = (char_buffer & 0x04) != 0;
            c->RiverFlippedVertical = (char_buffer & 0x08) != 0;
            c->RoadFlippedHorizontal = (char_buffer & 0x10) != 0;
            c->RoadFlippedVertical = (char_buffer & 0x20) != 0;

            if ((char_buffer & 0x40) && c->GroundSet != eTerrainWater) {
                c->type = ANCHOR_POINT;
                c->is_trigger = 0;
                c->IsBeachBorder = 1;
            }

            c->IsBlocked = 0;
            c->Passable = 1;
            if (c->GroundSet == eTerrainRock) {
                c->Passable = 0;
                c->IsBlocked = 1;
            }

            if (c->GroundSet == eTerrainWater
                && c->GroundIndex < 20)
                c->IsBeachBorder = 1;

            if (c->GroundSet == eTerrainWater
                || c->GroundSet == eTerrainLava
                || c->RiverSet != 0 || c->RoadSet != 0)
                c->Animated = 1;

            ++c;
        }
    }
    return size * size;
}

int NewfullMap::saveMapLayer(TAbstractFile* outfile, int size, int layer)
{
    NewmapCell* c = cell(0, 0, layer);
    int y;
    int x;
    unsigned short ushort_buffer;
    int int_buffer;
    short short_buffer;
    int count;
    unsigned long ulong_buffer;
    char char_buffer;

    for (y = 0; y < size; ++y) {
        for (x = 0; x < size; ++x) {
            char_buffer = c->GroundSet;
            count = writeScalar(outfile, char_buffer);
            if (count < sizeof(char_buffer))
                return -1;
            char_buffer = c->GroundIndex;
            count = writeScalar(outfile, char_buffer);
            if (count < sizeof(char_buffer))
                return -1;
            char_buffer = c->RiverSet;
            count = writeScalar(outfile, char_buffer);
            if (count < sizeof(char_buffer))
                return -1;
            char_buffer = c->RiverIndex;
            count = writeScalar(outfile, char_buffer);
            if (count < sizeof(char_buffer))
                return -1;
            char_buffer = c->RoadSet;
            count = writeScalar(outfile, char_buffer);
            if (count < sizeof(char_buffer))
                return -1;
            char_buffer = c->RoadIndex;
            count = writeScalar(outfile, char_buffer);
            if (count < sizeof(char_buffer))
                return -1;

            ushort_buffer = c->cellFlags;
            count = writeScalar(outfile, ushort_buffer);
            if (count < sizeof(ushort_buffer))
                return -1;
            ushort_buffer = c->type;
            count = writeScalar(outfile, ushort_buffer);
            if (count < sizeof(ushort_buffer))
                return -1;
            short_buffer = c->objectIndex;
            count = writeScalar(outfile, short_buffer);
            if (count < sizeof(short_buffer))
                return -1;
            short_buffer = c->object_type_index;
            count = writeScalar(outfile, short_buffer);
            if (count < sizeof(short_buffer))
                return -1;

            ulong_buffer = c->extraInfo;
            count = writeScalar(outfile, ulong_buffer);
            if (count < sizeof(ulong_buffer))
                return -1;

            int_buffer = c->ObjectCellList.size();
            count = writeScalar(outfile, int_buffer);
            if (count < sizeof(int_buffer))
                return -1;

            for (int x = 0; x < c->ObjectCellList.size(); ++x) {
                count = outfile->write(&c->ObjectCellList[x], sizeof(int));
                if (count < sizeof(int))
                    return -1;
            }
            ++c;
        }
    }
    return size * size;
}

union LegacyUpgradeExtraInfo {
    unsigned long m_value;
    LegacyArtifactInfo m_artifactInfo;
    LegacySkeletonInfo m_skeletonInfo;
    LegacyMonsterInfo m_monsterInfo;
    LegacyPyramidInfo m_pyramidInfo;
    LegacyTreasureInfo m_treasureInfo;
    LegacyWagonInfo m_wagonInfo;
    LegacyTombInfo m_tombInfo;
};

// The seven non-default lookup-table entries are object ids 5, 22, 54, 63,
// 101, 105 and 108. Each arm snapshots the old packed value before writing
// through the cell's current typed view, because the source and destination
// share one dword.
void upgradeCellExtraInfo(NewmapCell* cell, int saveVersion)
{
    if (saveVersion >= 25)
        return;

    LegacyUpgradeExtraInfo legacy;

    switch (cell->type) {
    case ARTIFACT:
        legacy.m_value = cell->extraInfo;
        cell->artifact_info.custom = legacy.m_artifactInfo.m_custom;
        if (!cell->artifact_info.custom) {
            cell->artifact_info.guard =
                legacy.m_artifactInfo.m_guard;
            cell->artifact_info.resource_price =
                legacy.m_artifactInfo.m_resourcePrice;
            cell->artifact_info.guard_qty =
                legacy.m_artifactInfo.m_guardQty;
        }
        break;

    case DEAD_GUY:
        legacy.m_value = cell->extraInfo;
        cell->skeleton_info.artifact = legacy.m_skeletonInfo.m_artifact;
        cell->skeleton_info.has_treasure =
            legacy.m_skeletonInfo.m_hasTreasure;
        cell->skeleton_info.id = legacy.m_skeletonInfo.m_id;
        break;

    case MONSTER:
        legacy.m_value = cell->extraInfo;
        cell->monster_info.qty = legacy.m_monsterInfo.m_qty;
        cell->monster_info.disposition = legacy.m_monsterInfo.m_disposition;
        cell->monster_info.never_flee = legacy.m_monsterInfo.m_neverFlee;
        cell->monster_info.dont_grow = legacy.m_monsterInfo.m_dontGrow;
        cell->monster_info.index = legacy.m_monsterInfo.m_index;
        cell->monster_info.m_growthRemainder = 0;
        cell->monster_info.custom = legacy.m_monsterInfo.m_custom;
        break;

    case PYRAMID:
        legacy.m_value = cell->extraInfo;
        cell->pyramid_info.guarded = legacy.m_pyramidInfo.m_guarded;
        cell->pyramid_info.visited_bits =
            legacy.m_pyramidInfo.m_visitedBits;
        cell->pyramid_info.spell = legacy.m_pyramidInfo.m_spell;
        break;

    case TREASURE_CHEST:
        legacy.m_value = cell->extraInfo;
        cell->treasure_info.artifact = legacy.m_treasureInfo.m_artifact;
        cell->treasure_info.is_artifact =
            legacy.m_treasureInfo.m_isArtifact;
        cell->treasure_info.gold_amount = legacy.m_treasureInfo.m_goldAmount;
        break;

    case WAGON:
        legacy.m_value = cell->extraInfo;
        cell->wagon_info.artifact =
            legacy.m_wagonInfo.m_artifact;
        cell->wagon_info.full = legacy.m_wagonInfo.m_full;
        cell->wagon_info.has_artifact = legacy.m_wagonInfo.m_hasArtifact;
        cell->wagon_info.resource =
            legacy.m_wagonInfo.m_resource;
        cell->wagon_info.resource_amount =
            legacy.m_wagonInfo.m_resourceAmount;
        cell->wagon_info.visited_bits = legacy.m_wagonInfo.m_visitedBits;
        break;

    case WARRIOR_TOMB:
        legacy.m_value = cell->extraInfo;
        cell->tomb_info.full = legacy.m_tombInfo.m_full;
        cell->tomb_info.visited_bits = legacy.m_tombInfo.m_visitedBits;
        cell->tomb_info.artifact = legacy.m_tombInfo.m_artifact;
        break;
    }
}

// The two-byte object type widens into the four-byte enum field.  That is
// the one crossing this body cannot spell without a cast: the stream
// carries sixteen bits and TAdventureObjectType is a full int, so the
// widening is a real domain crossing, not a modelling slip.
int NewfullMap::loadMapLayer(TAbstractFile* infile, int size, int layer,
                             int saveVersion)
{
    NewmapCell* c = cell(0, 0, layer);

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            signed char char_buffer;
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->GroundSet = static_cast<TTerrainType>(char_buffer);
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->GroundIndex = char_buffer;
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->RiverSet = static_cast<TRiverType>(char_buffer);
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->RiverIndex = char_buffer;
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->RoadSet = static_cast<TRoadType>(char_buffer);
            if (readValue(infile, char_buffer) < sizeof(char_buffer))
                return -1;
            c->RoadIndex = char_buffer;

            unsigned short wordValue;
            if (readValue(infile, wordValue) < sizeof(wordValue))
                return -1;
            c->cellFlags = wordValue;
            if (readValue(infile, wordValue) < sizeof(wordValue))
                return -1;
            c->type = TAdventureObjectType(wordValue);

            unsigned short indexValue;
            if (readValue(infile, indexValue)
                < sizeof(indexValue))
                return -1;
            c->objectIndex = indexValue;
            if (readValue(infile, indexValue)
                < sizeof(indexValue))
                return -1;
            c->object_type_index = indexValue;

            unsigned long ulong_buffer;
            if (readValue(infile, ulong_buffer) < sizeof(ulong_buffer))
                return -1;
            c->extraInfo = ulong_buffer;

            int count;
            if (readValue(infile, count) < sizeof(count))
                return -1;
            c->ObjectCellList.resize(count);

            for (unsigned int i = 0; i < c->ObjectCellList.size(); ++i) {
                if (infile->read(&c->ObjectCellList[i],
                                 sizeof(c->ObjectCellList[i]))
                    < sizeof(c->ObjectCellList[i]))
                    return -1;
            }

            upgradeCellExtraInfo(c, saveVersion);
            ++c;
        }
    }
    return size * size;
}

int NewfullMap::readBoatData(TAbstractFile* infile, CObject* boatObject)
{
    signed char boatType = static_cast<signed char>(
        ObjectTypes[boatObject->TypeID].Extra);
    int x;
    int y;
    boatObject->FindTrigger(x, y);
    boatObject->extraInfo = gpGame->CreateBoat(
        x, y, boatObject->z, -1, true, boatType);
    return 0;
}

CObjectType* CObject::get_object_type_ptr() const
{
    return &gpGame->worldMap.ObjectTypes[TypeID];
}

type_point CObject::get_trigger() const
{
    int result_x;
    int result_y;
    FindTrigger(result_x, result_y);
    return type_point(result_x, result_y, z);
}

void CObject::FindTrigger(int& result_x, int& result_y) const
{
    result_x = -1;
    result_y = -1;

    CObjectType* ObjType = get_object_type_ptr();
    for (int Vert = 0; Vert < ObjType->Height; ++Vert) {
        if (y - Vert < 0 || y - Vert >= MAP_HEIGHT)
            continue;

        for (int Horiz = 0; Horiz < ObjType->Width; ++Horiz) {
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

int NewfullMap::readGeneratorData(
    TAbstractFile* infile, CObject* generatorObject)
{
    generator tempGenerator;
    char owner;
    char padding[3];

    if (infile->read(&owner, 1) != 1)
        return -1;
    if (static_cast<unsigned>(infile->read(padding, 3)) < 3)
        return -1;

    CObjectType& objectType = ObjectTypes[generatorObject->TypeID];
    tempGenerator.genType = static_cast<char>(objectType.Extra);
    tempGenerator.genClass = static_cast<char>(objectType.Type);

    int x;
    int y;
    generatorObject->FindTrigger(x, y);
    tempGenerator.mapX = static_cast<unsigned char>(x);
    tempGenerator.mapY = static_cast<unsigned char>(y);
    tempGenerator.mapZ = generatorObject->z;
    tempGenerator.Initialize(owner);

    gpGame->generatorPool.push_back(tempGenerator);
    generatorObject->extraInfo = gpGame->generatorPool.size() - 1;
    return 0;
}

// readObject discards the -1/0 status.
int NewfullMap::readHolyGrailData(TAbstractFile* infile, CObject* grailObject)
{
    char char_buffer;
    int count;
    count = readValue(infile, char_buffer);
    if (count < sizeof(char_buffer))
        return -1;
    gpGame->ultimateX = grailObject->x;
    gpGame->ultimateY = grailObject->y;
    gpGame->ultimateZ = grailObject->z;
    gpGame->ultimateRadius = char_buffer;

    char padding[3];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// readObject discards the final status.
int NewfullMap::readShrineData(TAbstractFile* infile, CObject* shrineObject)
{
    char char_buffer;
    int count;
    count = readValue(infile, char_buffer);
    if (count < sizeof(char_buffer))
        return -1;
    shrineObject->shrine_info.spell = char_buffer;

    char padding[3];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

int NewfullMap::readTreasureData(TAbstractFile* infile, TreasureData* treasure)
{
    NewSMapHeader::readString(infile, treasure->Message);

    char char_buffer;
    if (static_cast<unsigned>(infile->read(&char_buffer, 1)) < 1)
        return -1;
    treasure->HasCustomGuardians = char_buffer != 0;

    if (treasure->HasCustomGuardians) {
        for (int x = 0; x < armyGroup::ARMY_GROUP_SLOT_COUNT; ++x) {
            if (gpGame->sMapHeader.iVersion
                == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
                signed char creature;
                infile->read(&creature, sizeof(creature));
                treasure->Guardians.armies[x] = static_cast<TCreatureType>(creature);
            } else {
                short creature;
                infile->read(&creature, sizeof(creature));
                treasure->Guardians.armies[x] = static_cast<TCreatureType>(creature);
            }

            short amount;
            if (static_cast<unsigned>(infile->read(&amount, sizeof(amount)))
                < sizeof(amount))
                return -1;
            treasure->Guardians.numTroops[x] = amount;
        }
    }

    int ignored;
    return static_cast<unsigned>(infile->read(&ignored, sizeof(ignored)))
             < sizeof(ignored) ? -1 : 0;
}

int NewfullMap::saveTreasureList(TAbstractFile* outfile)
{
    if (static_cast<unsigned>(writeValue<short>(outfile, static_cast<short>(CustomTreasureList.size()))) < 2)
        return -1;
    for (unsigned int i = 0; i < CustomTreasureList.size(); ++i) {
        if (saveTreasureData(outfile, &CustomTreasureList[i]) < 0)
            return -1;
    }
    return 0;
}

int NewfullMap::saveTreasureData(TAbstractFile* outfile, TreasureData* thisTreasure)
{
    game::saveString(outfile, thisTreasure->Message);

    char char_buffer = thisTreasure->HasCustomGuardians;
    if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
        return -1;
    if (thisTreasure->HasCustomGuardians)
        thisTreasure->Guardians.save(outfile);
    return 0;
}

int NewfullMap::loadTreasureList(TAbstractFile* infile)
{
    short count;
    if (static_cast<unsigned>(infile->read(&count, 2)) < 2)
        return -1;

    CustomTreasureList.resize(count);
    for (int x = 0; x < CustomTreasureList.size(); ++x) {
        TreasureData& treasure = CustomTreasureList[x];
        if (loadTreasureData(infile, treasure) < 0)
            return -1;
    }
    return 0;
}

int NewfullMap::loadTreasureData(TAbstractFile* infile, TreasureData& thisTreasure)
{
    int count;
    char char_buffer;

    count = game::loadString(infile, thisTreasure.Message);
    count = readValue(infile, char_buffer);
    if (count < sizeof(char_buffer))
        return -1;
    thisTreasure.HasCustomGuardians = char_buffer != 0;
    if (thisTreasure.HasCustomGuardians)
        thisTreasure.Guardians.load(infile);
    return 0;
}

int NewfullMap::readArtifactData(TAbstractFile* infile, CObject* artifactObject)
{
    int ListSize = CustomTreasureList.size();

    char char_buffer;
    artifactObject->extraInfo = 0;
    if (static_cast<unsigned>(infile->read(&char_buffer, 1)) < 1)
        return -1;

    if (char_buffer) {
        TreasureData treasure;
        if (readTreasureData(infile, &treasure) == 0) {
            if (ListSize < 4000) {
                CustomTreasureList.push_back(treasure);
                artifactObject->extraInfo = ((ListSize | 0xfffff000) << 19)
                    | (artifactObject->extraInfo & 0x7ffff);
                return 1;
            }
        } else {
            return -1;
        }
    }
    return 0;
}

int NewfullMap::readSpellScrollData(TAbstractFile* infile, CObject* scrollObject)
{
    int ListSize = CustomTreasureList.size();

    char char_buffer;
    int count;
    scrollObject->extraInfo = 0;
    count = infile->read(&char_buffer, 1);
    if (static_cast<unsigned>(count) < 1)
        return -1;

    if (char_buffer) {
        TreasureData treasure;
        if (readTreasureData(infile, &treasure) == 0) {
            if (ListSize < 4000) {
                CustomTreasureList.push_back(treasure);
                scrollObject->extraInfo = ((ListSize | 0xfffff000) << 19)
                    | (scrollObject->extraInfo & 0x7ffff);
            }
        } else {
            return -1;
        }
    }

    // The scroll's own payload, read whether or not a custom treasure
    // record preceded it: the spell id into the low byte of extraInfo,
    // then three bytes of padding whose short count is the only failure
    // this tail reports.
    count = infile->read(&char_buffer, 1);
    if (static_cast<unsigned>(count) < 1)
        return -1;
    scrollObject->extraInfo ^= (scrollObject->extraInfo ^ char_buffer) & 0xff;

    char padding[3];
    count = infile->read(padding, 3);
    if (static_cast<unsigned>(count) < 3)
        return -1;
    return 0;
}

int NewfullMap::readResourceData(TAbstractFile* infile, CObject* resourceObject)
{
    int ListSize = CustomTreasureList.size();

    char char_buffer;
    int count;
    resourceObject->extraInfo = 0;
    count = infile->read(&char_buffer, 1);
    if (static_cast<unsigned>(count) < 1)
        return -1;

    if (char_buffer) {
        TreasureData treasure;
        if (readTreasureData(infile, &treasure) == 0) {
            if (ListSize < 4000) {
                CustomTreasureList.push_back(treasure);
                resourceObject->extraInfo = ((ListSize | 0xfffff000) << 19)
                    | (resourceObject->extraInfo & 0x7ffff);
            }
        } else {
            return -1;
        }
    }

    int int_buffer;
    count = infile->read(&int_buffer, 4);
    if (static_cast<unsigned>(count) < 4)
        return -1;
    resourceObject->extraInfo ^= (resourceObject->extraInfo ^ int_buffer) & 0x7ffff;

    char padding[4];
    count = infile->read(padding, 4);
    if (static_cast<unsigned>(count) < 4)
        return -1;
    return 0;
}

// The map-file twin of loadBlackBox, field for field.

// The two width tests also do not spell their store the same way, and the
// bytes are explicit about it: the artifact arms each write `m_artifacts[x]`
// themselves, while the creature arms join first and store once so the loop's
// induction pointer anchors on numTroops rather than armies - the same
// induction-base shape as readGarrisonData. Both width tests read UNCHECKED;
// only the troop count that follows is checked.

// Each of the three lists carries an explicit zero test that loadBlackBox
// does not: `if (count == 0) list.clear(); else { list.resize(count); <read
// loop> }`. This is a real source difference.

// The first is called by readBlackBox, readTownData and readHeroData; the
// second is called by loadBlackBox. Each reads a signed creature ID using the
// byte width of its older file format and the short width of later formats.
static TCreatureType readMapCreatureId(TAbstractFile* infile, int mapVersion)
{
    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        signed char narrow;
        infile->read(&narrow, sizeof(narrow));
        return static_cast<TCreatureType>(narrow);
    }
    short wide;
    wide = readLittleEndianValue<short>(infile);
    return static_cast<TCreatureType>(wide);
}

static TCreatureType readSavedCreatureId(TAbstractFile* infile, int saveVersion)
{
    if (saveVersion < 25) {
        signed char narrow;
        infile->read(&narrow, sizeof(narrow));
        return static_cast<TCreatureType>(narrow);
    }
    short wide;
    wide = readLittleEndianValue<short>(infile);
    return static_cast<TCreatureType>(wide);
}

int NewfullMap::readBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                             int mapVersion)
{
    char char_buffer;
    short short_buffer;
    int int_buffer;
    int count;
    long number;
    int x;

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
            int skillType = char_buffer;
            thisBox.SecondarySkills[x].type =
                (TSecondarySkill)skillType;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            int skillLevel = char_buffer;
            thisBox.SecondarySkills[x].level =
                (TSkillMastery)skillLevel;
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
                    TArtifact(readValue<signed char>(infile));
            } else {
                short wide;
                wide = readLittleEndianValue<short>(infile);
                thisBox.Artifacts[x] = TArtifact(wide);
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
            thisBox.Spells[x] = (SpellID)char_buffer;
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

    char padding[8];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// The cap here is 400, not the 4000 the treasure readers use, and the index
// lands in extraInfo's LOW TEN BITS rather than the 19..30 custom-record
// field.

// mapVersion is carried purely to hand to readBlackBox - this body never
// inspects it, which is why the third parameter looks unused here.
int NewfullMap::readBlackBoxData(TAbstractFile* infile, CObject* blackboxObject,
                                 int mapVersion)
{
    int ListSize = BlackBoxList.size();

    blackboxObject->extraInfo = 0;

    BlackBoxData thisBox;
    if (readBlackBox(infile, thisBox, mapVersion) != 0)
        return -1;

    if (ListSize < 400) {
        BlackBoxList.push_back(thisBox);
        blackboxObject->extraInfo ^= (blackboxObject->extraInfo ^ ListSize)
            & 0x3ff;
    }
    return 0;
}

int NewfullMap::saveBlackBoxList(TAbstractFile* outfile)
{
    short short_buffer;
    int count;
    int x;
    int err;

    short_buffer = static_cast<short>(BlackBoxList.size());
    count = outfile->write(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;

    for (x = 0; x < BlackBoxList.size(); x++) {
        err = saveBlackBox(outfile, &BlackBoxList[x]);
        if (err < 0)
            return -1;
    }
    return 0;
}

// Three list members go out as a one-byte count followed by that many
// records; the counts are taken with the empty-vector guard, so a null
// _First writes a literal zero rather than differencing two pointers.
int NewfullMap::saveBlackBox(TAbstractFile* outfile, BlackBoxData* thisBox)
{
    char char_buffer = thisBox->HasCustomTreasure;
    if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
        return -1;

    if (thisBox->HasCustomTreasure) {
        if (saveTreasureData(outfile, thisBox) < 0)
            return -1;
    }

    int int_buffer = thisBox->ExperienceBonus;
    if (static_cast<unsigned>(outfile->write(&int_buffer, 4)) < 4)
        return -1;
    int_buffer = thisBox->ManaBonus;
    if (static_cast<unsigned>(outfile->write(&int_buffer, 4)) < 4)
        return -1;

    char_buffer = thisBox->MoraleBonus;
    if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
        return -1;
    char_buffer = thisBox->LuckBonus;
    if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
        return -1;

    int x;
    for (x = 0; x < NUM_RESOURCES; ++x) {
        int_buffer = thisBox->ResQty[x];
        if (static_cast<unsigned>(outfile->write(&int_buffer, 4)) < 4)
            return -1;
    }
    for (x = 0; x < kNumPrimarySkills; ++x) {
        char_buffer = thisBox->PrimarySkillBonus[x];
        if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
            return -1;
    }

    char_buffer = thisBox->SecondarySkills.size();
    if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
        return -1;
    for (x = 0; x < thisBox->SecondarySkills.size(); ++x) {
        char_buffer = thisBox->SecondarySkills[x].type;
        if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
            return -1;
        char_buffer = thisBox->SecondarySkills[x].level;
        if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
            return -1;
    }

    char_buffer = thisBox->Artifacts.size();
    if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
        return -1;
    for (x = 0; x < thisBox->Artifacts.size(); ++x) {
        char_buffer = thisBox->Artifacts[x];
        if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
            return -1;
    }

    char_buffer = thisBox->Spells.size();
    if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
        return -1;
    for (x = 0; x < thisBox->Spells.size(); ++x) {
        char_buffer = thisBox->Spells[x];
        if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
            return -1;
    }

    long number = thisBox->Creatures.GetNumArmies();
    char_buffer = number;
    if (static_cast<unsigned>(outfile->write(&char_buffer, 1)) < 1)
        return -1;
    for (x = 0; x < number; ++x) {
        short short_buffer = static_cast<short>(thisBox->Creatures.armies[x]);
        outfile->write(&short_buffer, sizeof(short_buffer));
        short count = thisBox->Creatures.numTroops[x];
        if (static_cast<unsigned>(outfile->write(&count, 2)) < 2)
            return -1;
    }
    return 0;
}

int NewfullMap::loadBlackBoxList(TAbstractFile* infile, int saveVersion)
{
    short count;
    if (infile->read(&count, sizeof(count)) < sizeof(count))
        return -1;

    BlackBoxList.resize(count);
    for (int x = 0; x < BlackBoxList.size(); ++x) {
        if (loadBlackBox(infile, BlackBoxList[x], saveVersion) < 0)
            return -1;
    }
    return 0;
}

// The two customization flags are NORMALIZED on the way in, not copied,
// where every other scalar is a straight assignment. The three list counts
// arrive as single signed bytes and are widened before resize.

// The three lists do not read alike.

int NewfullMap::loadBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                             int saveVersion)
{
    char char_buffer;
    short short_buffer;
    int int_buffer;
    int count;
    long number;
    int x;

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
            (TSecondarySkill)char_buffer;
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        thisBox.SecondarySkills[x].level =
            (TSkillMastery)char_buffer;
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    number = char_buffer;
    thisBox.Artifacts.resize(number);
    for (x = 0; x < number; ++x) {
        thisBox.Artifacts[x] = TArtifact(readValue<unsigned char>(infile));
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
        thisBox.Spells[x] = (SpellID)char_buffer;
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

int NewfullMap::readEventData(TAbstractFile* infile, CObject* eventObject,
                              int mapVersion)
{
    int ListSize = BlackBoxList.size();

    eventObject->extraInfo = 0;

    BlackBoxData thisBox;
    if (readBlackBox(infile, thisBox, mapVersion) != 0)
        return -1;

    unsigned char value;
    if (infile->read(&value, sizeof(value)) < sizeof(value))
        return -1;
    eventObject->extraInfo = (eventObject->extraInfo & 0xfffc03ff)
        | ((value & 0xff) << 10);

    if (infile->read(&value, sizeof(value)) < sizeof(value))
        return -1;
    eventObject->extraInfo = (eventObject->extraInfo & 0xfffbffff)
        | ((value & 1) << 18);

    if (infile->read(&value, sizeof(value)) < sizeof(value))
        return -1;
    eventObject->extraInfo = (eventObject->extraInfo & 0xfff7ffff)
        | ((value & 1) << 19);

    if (ListSize < 400) {
        BlackBoxList.push_back(thisBox);
        eventObject->extraInfo ^= (eventObject->extraInfo ^ ListSize) & 0x3ff;
    }

    char padding[4];
    if (infile->read(padding, sizeof(padding)) < sizeof(padding))
        return -1;
    return 0;
}

// This wrapper still owns the temporary, pool insertion and map-object index,
// and now registers the polymorphic quest.
int NewfullMap::readSeerData(TAbstractFile* infile, CObject* seerObject)
{
    TSeerHut SeerData;
    SeerData.read(infile);
    SeerHutList.push_back(SeerData);
    seerObject->extraInfo = SeerHutList.size() - 1;
    if (SeerData.m_quest)
        m_mapObjectData.push_back(static_cast<CMapObjectData*>(
            static_cast<void*>(SeerData.m_quest)));
    return 0;
}

// A primary skill is a flat Random(0, 3), but a secondary skill or a spell
// is drawn from a CANDIDATE LIST built on the spot - every skill the
// scenario has not disabled, or every spell that both belongs to a school
// and is not disabled - and then indexed by one Random over the list's
// length. Both lists own their vector teardown. The spell candidates are
// SpellID, the skill candidates TSecondarySkill.
int NewfullMap::readScholarData(TAbstractFile* infile, CObject* scholarObject)
{
    ScholarInfo* scholar_info = &scholarObject->scholar_info;

    signed char char_buffer;
    int count;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    bool is_random = false;
    if (char_buffer == -1) {
        scholar_info->award_type = Random(0, 2);
        is_random = true;
    } else {
        scholar_info->award_type = char_buffer;
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;

    scholar_info->primary_skill = 3;
    scholar_info->secondary_skill = -1;
    scholar_info->spell = -1;

    switch (scholarObject->GetScholarAward()) {
    case const_scholar_primary_skill:
        if (is_random)
            scholar_info->primary_skill = Random(0, 3);
        else
            scholar_info->primary_skill = char_buffer;
        break;

    case const_scholar_secondary_skill:
        if (is_random) {
            std::vector<TSecondarySkill> candidates;
            for (TSecondarySkill skill = eSecSkillPathfinding;
                 skill < kNumSecSkills;
                 skill = (TSecondarySkill)(skill + 1)) {
                if (!gpGame->m_ssDisabled[skill])
                    candidates.push_back(skill);
            }
            scholar_info->secondary_skill =
                candidates[Random(0, candidates.size() - 1)];
        } else {
            scholar_info->secondary_skill = char_buffer;
        }
        break;

    case const_scholar_spell:
        if (is_random) {
            std::vector<SpellID> candidates;
            for (SpellID spell = eSpellSummonBoat;
                 spell < kNumSpells;
                 spell = (SpellID)(spell + 1)) {
                if (akSpellTraits[spell].m_school
                    && !gpGame->m_spellDisabledInfo[spell])
                    candidates.push_back(spell);
            }
            scholar_info->spell =
                candidates[Random(0, candidates.size() - 1)];
        } else {
            scholar_info->spell = char_buffer;
        }
        break;
    }

    char padding[6];
    count = infile->read(padding, sizeof(padding));
    return count < sizeof(padding) ? -1 : 0;
}

int NewfullMap::readShipyardData(TAbstractFile* infile, CObject* shipyardObject)
{
    char char_buffer;
    int count;
    count = readValue(infile, char_buffer);
    if (count < sizeof(char_buffer))
        return -1;
    shipyardObject->shipyard_info.owner = char_buffer;

    char padding[3];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    shipyardObject->shipyard_info.boatX = 0xff;
    shipyardObject->shipyard_info.boatY = 0xff;
    return 0;
}

// For every trigger shipyard, the first valid adjacent square in
// legal_cells order must be water, unblocked, and either non-triggering
// or a boat. Its coordinates are then copied into the ShipyardInfo overlay of
// every shipyard cell in the object's three-wide horizontal footprint.
void NewfullMap::initializeShipyardBoatPositions()
{
    // The twelve adjacent squares. The body strength-reduces the indexed
    // walk to a pointer at +4 (the first dy), reads dx from -4, and
    // advances eight bytes through each pair.
    static POINT legal_cells[12] = {
        { -2,  0 }, {  2,  0 }, { -2,  1 }, {  2,  1 },
        { -1,  1 }, {  1,  1 }, {  0,  1 }, { -2, -1 },
        {  2, -1 }, { -1, -1 }, {  1, -1 }, {  0, -1 }
    };

    type_point newPoint;

    for (int z = 0; z < GetNumLevels(); ++z) {
        for (int y = 0; y < MAP_HEIGHT; ++y) {
            for (int x = 0; x < MAP_WIDTH; ++x) {
                NewmapCell* cell = this->cell(x, y, z);
                if (!cell->is_trigger || cell->type != SHIPYARD)
                    continue;

                newPoint.z = z;
                for (int count = 0; count < 12; ++count) {
                    newPoint.x = x + legal_cells[count].x;
                    newPoint.y = y + legal_cells[count].y;
                    if (!newPoint.is_valid())
                        continue;

                    NewmapCell* boatCell = this->cell(newPoint);
                    if (boatCell->GroundSet == eTerrainWater
                        && !boatCell->IsBlocked
                        && (!boatCell->is_trigger
                            || boatCell->type == BOAT)) {
                        for (int checkX = x - 1; checkX <= x + 1; ++checkX) {
                            if (checkX < 0 || checkX >= MAP_WIDTH)
                                continue;
                            NewmapCell* shipyardCell = this->cell(checkX, y, z);
                            if (shipyardCell->type != SHIPYARD)
                                continue;
                            ShipyardInfo* shipyardInfo =
                                static_cast<ShipyardInfo*>(static_cast<void*>(
                                    &shipyardCell->extraInfo));
                            shipyardInfo->boatX = newPoint.x;
                            shipyardInfo->boatY = newPoint.y;
                        }
                        break;
                    }
                }
            }
        }
    }
}

int NewfullMap::readMineData(TAbstractFile* infile, CObject* mineObject)
{
    mine tempMine;
    signed char char_buffer;
    char padding[3];

    if (static_cast<unsigned>(infile->read(&char_buffer, 1)) < 1)
        return -1;
    tempMine.playerOwner = char_buffer;
    if (static_cast<unsigned>(infile->read(padding, 3)) < 3)
        return -1;

    CObjectType& objectType = ObjectTypes[mineObject->TypeID];
    if (objectType.Type != LIGHTHOUSE)
        tempMine.type = static_cast<char>(objectType.Extra);
    else
        tempMine.type = 100;

    int x;
    int y;
    mineObject->FindTrigger(x, y);
    tempMine.mapX = static_cast<unsigned char>(x);
    tempMine.mapY = static_cast<unsigned char>(y);
    tempMine.mapZ = mineObject->z;

    gpGame->minePool.push_back(tempMine);
    mineObject->extraInfo = gpGame->minePool.size() - 1;
    return 0;
}

int NewfullMap::readAbandonedMineData(TAbstractFile* infile,
                                      CObject* mineObject)
{
    mine tempMine;
    int mineTypes;
    char padding[3];

    if (static_cast<unsigned>(infile->read(&mineTypes, 1)) < 1)
        return -1;

    int count = 0;
    int type = 0;
    int availableTypes = mineTypes & 0xff;
    for (; type < 8; ++type) {
        if (availableTypes & (1 << type))
            ++count;
    }

    int choice = Random(1, count);
    int found = 0;
    type = 0;
    availableTypes = mineTypes & 0xff;
    for (; type < 8; ++type) {
        if (availableTypes & (1 << type)) {
            ++found;
            if (found == choice)
                break;
        }
    }
    tempMine.type = static_cast<char>(type);

    if (static_cast<unsigned>(infile->read(padding, 3)) < 3)
        return -1;

    int x;
    int y;
    mineObject->FindTrigger(x, y);
    tempMine.mapX = static_cast<unsigned char>(x);
    tempMine.mapY = static_cast<unsigned char>(y);
    tempMine.mapZ = mineObject->z;
    tempMine.is_abandoned = 1;

    gpGame->minePool.push_back(tempMine);
    mineObject->extraInfo = gpGame->minePool.size() - 1;
    return 0;
}

int NewfullMap::readSignData(TAbstractFile* infile, CObject* signObject)
{
    Sign tempSign;
    char padding[4];

    if (NewSMapHeader::readString(infile, tempSign.signText) > 0)
        tempSign.hasText = 1;

    gpGame->signPool.push_back(tempSign);
    signObject->extraInfo = gpGame->signPool.size() - 1;

    if (static_cast<unsigned>(infile->read(padding, 4)) < 4)
        return -1;
    return 0;
}

// The map file's wandering-monster record.  Everything it learns is packed
// into the object's extraInfo, one masked insert per field: the troop count
// at bits 0..11, the army-size grade at 12..16, the custom-record index at
// 19..26 with its marker at 31, and the never-flees / no-growth flags above.

// The army-size grade is a five-way dispatch, and four of its arms roll:
// grade 0 is the sentinel -4, grades 1..3 draw Random(1,7), Random(1,10) and
// Random(4,10), grade 4 is a flat 10, and anything past 4 passes the stream
// byte through unchanged.

// Two version tests, both on gpGame->sMapHeader.iVersion rather than a
// parameter: the leading identifier dword is skipped entirely on the oldest
// map format, and the custom record's artifact is a byte there and a short
// after.

// The tail packs the object's own coordinates into a type_point and hands it
// to the game with the identifier read at the top; the two bytes read just
// before are discarded padding.

int NewfullMap::readMonsterData(TAbstractFile* infile, CObject* monsterObject)
{
    int ListSize = CustomMonsterList.size();

    monsterObject->extraInfo = 0;

    int identifier;
    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        identifier = 0;
    } else {
        // The else arm reads into its own local and assigns.
        int rawIdentifier;
        rawIdentifier = readLittleEndianValue<int>(infile);
        identifier = rawIdentifier;
    }

    short quantity;
    if (readLittleEndianValue(infile, quantity) < sizeof(quantity))
        return -1;
    monsterObject->monster_info.qty = quantity;

    unsigned char char_buffer;
    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;

    char disposition;
    switch (static_cast<signed char>(char_buffer)) {
    case MONSTER_QTY_UNRESOLVED:
        disposition = -4;
        break;
    case MONSTER_QTY_RANDOM_1_7:
        disposition = static_cast<signed char>(Random(1, 7));
        break;
    case MONSTER_QTY_RANDOM_1_10:
        disposition = static_cast<signed char>(Random(1, 10));
        break;
    case MONSTER_QTY_RANDOM_4_10:
        disposition = static_cast<signed char>(Random(4, 10));
        break;
    case MONSTER_QTY_FIXED_10:
        disposition = 10;
        break;
    default:
        break;
    }
    monsterObject->monster_info.disposition = disposition;

    if (readValue(infile, char_buffer)
        < sizeof(char_buffer))
        return -1;

    if (char_buffer) {
        // The Artifact = eArtifactNone store is MonsterData's constructor.
        MonsterData monster;
        NewSMapHeader::readString(infile, monster.Message);

        for (int x = 0; x < NUM_RESOURCES; ++x) {
            int int_buffer;
            if (readLittleEndianValue(infile, int_buffer)
                < sizeof(int_buffer))
                return -1;
            monster.ResQty[x] = int_buffer;
        }

        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            signed char narrow;
            infile->read(&narrow, sizeof(narrow));
            monster.Artifact = (TArtifact)narrow;
        } else {
            short wide;
            wide = readLittleEndianValue<short>(infile);
            monster.Artifact = (TArtifact)wide;
        }

        if (ListSize < 4000) {
            CustomMonsterList.push_back(monster);
            monsterObject->monster_info.custom = 1;
            monsterObject->monster_info.index = ListSize;
        }
    }

    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;
    monsterObject->monster_info.never_flee = char_buffer & 1;

    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;
    monsterObject->monster_info.dont_grow = char_buffer & 1;
    monsterObject->monster_info.m_growthRemainder = 0;

    char padding[2];
    if (infile->read(padding, sizeof(padding)) < sizeof(padding))
        return -1;

    type_point point(monsterObject->x, monsterObject->y,
                     monsterObject->z);
    gpGame->recordMonsterIdentifier(identifier, point);
    return 0;
}

int NewfullMap::saveMonsterList(TAbstractFile* outfile)
{
    short short_buffer;
    int count;
    int x;
    int err;

    short_buffer = static_cast<short>(CustomMonsterList.size());
    count = outfile->write(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;

    for (x = 0; x < CustomMonsterList.size(); x++) {
        err = saveMonsterData(outfile, &CustomMonsterList[x]);
        if (err < 0)
            return -1;
    }
    return 0;
}

int NewfullMap::loadMonsterList(TAbstractFile* infile)
{
    short count;
    if (infile->read(&count, sizeof(count)) < sizeof(count))
        return -1;

    CustomMonsterList.resize(count);
    for (int x = 0; x < CustomMonsterList.size(); ++x) {
        if (loadMonsterData(infile, CustomMonsterList[x]) < 0)
            return -1;
    }
    return 0;
}

int NewfullMap::saveMonsterData(TAbstractFile* outfile, MonsterData* thisMonster)
{
    game::saveString(outfile, thisMonster->Message);

    for (int x = 0; x < NUM_RESOURCES; ++x) {
        int int_buffer = thisMonster->ResQty[x];
        if (static_cast<unsigned>(outfile->write(&int_buffer, 4)) < 4)
            return -1;
    }

    unsigned char artifact = static_cast<unsigned char>(thisMonster->Artifact);
    return static_cast<unsigned>(outfile->write(&artifact, 1)) < 1 ? -1 : 0;
}

int NewfullMap::loadMonsterData(TAbstractFile* infile, MonsterData& thisMonster)
{
    game::loadString(infile, thisMonster.Message);

    for (int i = 0; i < NUM_RESOURCES; ++i) {
        int value;
        if (readValue(infile, value) < sizeof(value))
            return -1;
        thisMonster.ResQty[i] = value;
    }

    thisMonster.Artifact = (TArtifact)(readValue<unsigned char>(infile));
    if (thisMonster.Artifact == (eArtifactNone & 0xff))
        thisMonster.Artifact = eArtifactNone;
    return 0;
}

// The h3m town record, and the fullest statement of this pool's layout:
// every offset game.h's gated view models is written here (136-byte stride).

// The record index goes straight into the OBJECT rather than into a local the
// way readArtifactData's does - it is taken BEFORE the push_back that will
// create the entry, so it is the index the entry is about to get.

// THREE version tests, and they do not read the same source. The leading
// identifier dword and the obligatory-spell mask consult
// gpGame->sMapHeader.iVersion; the creature field's WIDTH and the trailing
// alignment byte consult the mapVersion PARAMETER.

// The two spell masks are read into ONE nine-byte buffer, which is why the
// oldest map format still memsets it before skipping the loop that would
// read it: the second Read overwrites the whole thing regardless. Each mask
// is unpacked bit by bit with a signed int counter (`/ 8`, `% 8`).

// The tail resolves a RANDOM_TOWN's faction: the alignment byte's player slot
// if that slot is playable at all, else the town's own owner, else a roll -
// widened to nine alignments only when the scenario is expansion-era.

// The alignment byte is read into its own block-scoped scratch byte; the -1
// default is never stored.
int NewfullMap::readTownData(TAbstractFile* infile, CObject* townObject,
                             int mapVersion)
{
    char padding[3];
    int int_buffer;
    TownExtra tempTown;
    short short_buffer;
    int count;
    int x;
    int numTownEvents;
    unsigned char inBuf[6];
    char char_buffer;
    unsigned char spellBuf[9];

    townObject->extraInfo = gpGame->townExtraPool.size();
    tempTown.townType = ObjectTypes[townObject->TypeID].Extra;

    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        tempTown.m_objRef = 0;
    } else {
        int_buffer = readLittleEndianValue<int>(infile);
        tempTown.m_objRef = int_buffer;
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempTown.playerOwner = char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempTown.bCustomName = char_buffer;
    if (tempTown.bCustomName)
        NewSMapHeader::readString(infile, tempTown.cName);

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempTown.bCustomArmies = char_buffer;
    if (tempTown.bCustomArmies) {
        for (x = 0; x < armyGroup::ARMY_GROUP_SLOT_COUNT; ++x) {
            tempTown.townArmy.armies[x] =
                readMapCreatureId(infile, mapVersion);

            count = infile->read(&short_buffer, sizeof(short_buffer));
            if (count < sizeof(short_buffer))
                return -1;
            DECODE_LITTLE_ENDIAN_SHORT(short_buffer);
            tempTown.townArmy.numTroops[x] = short_buffer;
        }
    }

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempTown.bIsGrouped = char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempTown.bCustomBuildings = char_buffer;

    if (tempTown.bCustomBuildings) {
        count = infile->read(inBuf, sizeof(inBuf));
        if (count < sizeof(inBuf))
            return -1;
        memcpy(&tempTown.BuildingBuiltMask, inBuf, sizeof(inBuf));
        count = infile->read(inBuf, sizeof(inBuf));
        if (count < sizeof(inBuf))
            return -1;
        memcpy(&tempTown.BuildingDisabledMask, inBuf, sizeof(inBuf));
    } else {
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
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
    if (count < sizeof(spellBuf))
        return -1;
    for (x = 0; x < kNumSpells; ++x) {
        tempTown.SpellDisabledMask[x] =
            (spellBuf[x / 8] & (1 << (x % 8))) != 0;
    }

    count = readLittleEndianValue(infile, numTownEvents);
    if (count < sizeof(numTownEvents))
        return -1;

    count = numTownEvents;
    for (x = 0; x < count; ++x) {
        TTownEvent thisEvent;
        thisEvent.Read(infile, mapVersion);
        thisEvent.TownNum = gpGame->townExtraPool.size();
        TownEventList.push_back(thisEvent);
    }

    char alignmentPlayer = -1;
    if (mapVersion >= 28) {
        char value;
        infile->read(&value, sizeof(value));
        alignmentPlayer = value;
    }

    if (ObjectTypes[townObject->TypeID].Type == RANDOM_TOWN) {
        if (alignmentPlayer != -1
            && (gpGame->sMapHeader.PlayerSlotAttributes[alignmentPlayer].CanBeHuman
                || gpGame->sMapHeader.PlayerSlotAttributes[alignmentPlayer]
                       .CanBeComputer)) {
            tempTown.townType = gpGame->sSetup.alignment[alignmentPlayer];
        } else if (tempTown.playerOwner == -1) {
            // Eight town bits, widened to the ninth only for an
            // expansion-era scenario in the two game states that allow it.

            // The enumerator reads oddly: smackmgr named this domain from
            // its own use; the pointee is a small game/resource-context
            // ordinal, not a video flag.
            int legalAlignments = 0xff;
            if ((g_installedGameContext == GAME_CONTEXT_AB
                 || g_installedGameContext == GAME_CONTEXT_COMPLETE)
                && gpGame->m_gameVersion >= GAME_VERSION_AB)
                legalAlignments = 0x1ff;
            tempTown.townType = pick_alignment(legalAlignments, false);
        } else {
            tempTown.townType = gpGame->sSetup.alignment[tempTown.playerOwner];
        }
    }

    gpGame->townExtraPool.push_back(tempTown);

    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// The map file's hero record.

// THREE version gates, and they do not read the same source.  The leading
// quest identifier and the experience block test the mapVersion PARAMETER;
// the armies width tests the parameter again out of its stack home;
// everything from the artifacts on tests gpGame->sMapHeader.iVersion.  That is
// readBlackBox's and readTownData's asymmetry again, not a slip.

// EXACTLY ONE READ IS CHECKED - the sixteen trailing padding bytes, whose
// short count is the function's only -1.  Twenty-eight other Reads ignore
// their result, including every one whose value reaches the record.

// The hero id is resolved in three steps: the stream byte through
// readHeroId, then the per-player reservation playerHeroFaces, then
// getStartingHeroId as the fallback. Whichever answer wins is also latched
// into the setup screen's startingHero slot if that is still -1.

// The two spell formats are exclusive and THE PRIMARY SKILLS RIDE WITH THE
// SECOND: Armageddon's Blade carries one signed spell id (-2 = no record,
// -1 = clear the set) and jumps straight to the padding, while every later
// format carries a 70-bit mask in nine bytes and then the four primaries.

// Both bit stores use `operator[]`.

// The quest identifier is stored before owner and hero ID.
int NewfullMap::readHeroData(TAbstractFile* infile, CObject* heroObject,
                             int mapVersion)
{
    char padding[16];
    bool isRandomHero;
    THeroID HeroID;
    int int_buffer;
    short short_buffer;
    char Owner;
    char customName;
    int count;
    int experience;
    int x;
    char char_buffer;
    char tempText[100] = { 0 };
    HeroExtra* hero_data;

    // The Shadow of Death quest identifier: absent on the oldest format, and
    // it survives the whole body to reach HeroExtra::m_objRef.
    int identifier;
    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        identifier = 0;
    } else {
        int_buffer = readLittleEndianValue<int>(infile);
        identifier = int_buffer;
    }

    char_buffer = readValue<char>(infile);
    Owner = char_buffer;

    HeroID = (THeroID)readHeroId(infile, mapVersion);
    isRandomHero = false;
    if (HeroID == -1)
        isRandomHero = true;

    char_buffer = readValue<char>(infile);
    customName = char_buffer != 0;
    if (customName) {
        int_buffer = readLittleEndianValue<int>(infile);
        infile->read(tempText, int_buffer);
        tempText[int_buffer] = 0;
    }

    // Restoration of Erathia and Armageddon's Blade always carry the
    // experience dword; Shadow of Death gates it behind a flag byte.  In a
    // campaign game a value below forty is treated as no custom experience at
    // all, which is what the gbInCampaign consult is doing on both arms.
    bool customExperience;
    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA
        || mapVersion == MAP_FORMAT_ARMAGEDDONS_BLADE) {
        int_buffer = readLittleEndianValue<int>(infile);
        experience = int_buffer;
        if (experience != 0 && (!gbInCampaign || experience >= 40))
            customExperience = true;
        else
            customExperience = false;
    } else {
        signed char experienceFlag;
        experienceFlag = readValue<signed char>(infile);
        customExperience = experienceFlag != 0;
        if (customExperience) {
            experience = readLittleEndianValue<int>(infile);
            if (gbInCampaign && experience < 40)
                customExperience = false;
        } else {
            experience = 0;
        }
    }

    // Owner must survive the scratch-byte reads above.
    if (HeroID == -1) {
        if (playerHeroFaces[Owner] != -1) {
            HeroID = playerHeroFaces[Owner];
            playerHeroFaces[Owner] = eHeroNone;
        } else {
            HeroID = gpGame->GetStartingHeroId(gpGame->sSetup.alignment[Owner],
                Owner, experience);
        }
    }
    if (gpGame->sSetup.startingHero[Owner] == -1)
        gpGame->sSetup.startingHero[Owner] = HeroID;

    hero_data = &gpGame->heroExtraPool[HeroID];
    hero_data->m_objRef = identifier;
    hero_data->Owner = Owner;
    hero_data->id = HeroID;
    heroObject->extraInfo = HeroID;

    if (customName) {
        hero_data->bCustomName = 1;
        strcpy(hero_data->Name, tempText);
    }

    if (customExperience) {
        hero_data->m_customExperience = true;
        hero_data->Experience = experience;
    }

    // A random hero keeps its rolled portrait unless the campaign engine is
    // running, which is the only reader of the flag byte pair.
    char_buffer = readValue<char>(infile);
    if (char_buffer) {
        char_buffer = readValue<char>(infile);
        if (!isRandomHero || gbInCampaign) {
            hero_data->bCustomPortraitNumber = 1;
            hero_data->PortraitNumber = char_buffer;
        }
    }

    char_buffer = readValue<char>(infile);
    if (char_buffer) {
        hero_data->bCustomSecondarySkills = 1;
        int_buffer = readLittleEndianValue<int>(infile);
        hero_data->NumSecondarySkills = int_buffer;
        for (x = 0; x < hero_data->NumSecondarySkills; ++x) {
            char_buffer = readValue<char>(infile);
            hero_data->secondarySkill[x] = char_buffer;
            char_buffer = readValue<char>(infile);
            hero_data->secondarySkillLevel[x] = char_buffer;
        }
    }

    char_buffer = readValue<char>(infile);
    if (char_buffer) {
        hero_data->bCustomArmies = 1;
        for (x = 0; x < armyGroup::ARMY_GROUP_SLOT_COUNT; ++x) {
            hero_data->armies[x] =
                readMapCreatureId(infile, mapVersion);

            short_buffer = readLittleEndianValue<short>(infile);
            hero_data->numTroops[x] = short_buffer;
        }
    }

    char_buffer = readValue<char>(infile);
    hero_data->GroupFormation = char_buffer != 0;

    char_buffer = readValue<char>(infile);
    if (char_buffer) {
        hero_data->bCustomArtifacts = 1;

        // Eighteen equipped positions before Shadow of Death, nineteen after.
        count = (gpGame->sMapHeader.iVersion
                 == MAP_FORMAT_SHADOW_OF_DEATH) + 18;
        for (x = 0; x < count; ++x) {
            if (gpGame->sMapHeader.iVersion
                == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
                char_buffer = readValue<char>(infile);
                hero_data->artifacts[x].type =
                    (TArtifact)char_buffer;
            } else {
                short_buffer = readLittleEndianValue<short>(infile);
                hero_data->artifacts[x].type =
                    (TArtifact)short_buffer;
            }
        }

        short_buffer = readLittleEndianValue<short>(infile);
        hero_data->numInBackpack = static_cast<unsigned char>(short_buffer);
        for (x = 0; x < hero_data->numInBackpack; ++x) {
            if (gpGame->sMapHeader.iVersion
                == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
                char_buffer = readValue<char>(infile);
                hero_data->backpack[x].type =
                    (TArtifact)char_buffer;
            } else {
                short_buffer = readLittleEndianValue<short>(infile);
                hero_data->backpack[x].type =
                    (TArtifact)short_buffer;
            }
        }

        // The fourth war-machine position is never serialized: every hero
        // starts with the catapult in it.
        hero_data->artifacts[eArtifactSlotWarMachine4] =
            type_artifact(eArtifactCatapult);
    }

    char_buffer = readValue<char>(infile);
    hero_data->PatrolRadius = char_buffer;

    if (gpGame->sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        char_buffer = readValue<char>(infile);
        if (char_buffer) {
            hero_data->m_hasCustomBiography = true;
            hero_data->m_biography = readLengthPrefixedString(infile);
        }

        char_buffer = readValue<char>(infile);
        int_buffer = char_buffer;
        if (int_buffer != -1)
            hero_data->m_sex = int_buffer;

        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_ARMAGEDDONS_BLADE) {
            char_buffer = readValue<char>(infile);
            int_buffer = char_buffer;
            if (int_buffer != -2) {
                hero_data->m_customSpells = true;
                hero_data->m_spells = std::bitset<kNumSpells>();
                if (int_buffer != -1)
                    hero_data->m_spells[int_buffer] = true;
            }
        } else {
            char_buffer = readValue<char>(infile);
            if (char_buffer) {
                hero_data->m_customSpells = true;
                unsigned char spellMask[9];
                infile->read(spellMask, sizeof(spellMask));
                for (int spell = 0; spell < kNumSpells; ++spell) {
                    hero_data->m_spells[spell] =
                        (spellMask[spell / 8] & (1 << (spell % 8))) != 0;
                }
            }

            char_buffer = readValue<char>(infile);
            if (char_buffer) {
                hero_data->m_customPrimarySkills = true;
                for (x = 0; x < kNumPrimarySkills; ++x) {
                    char_buffer = readValue<char>(infile);
                    hero_data->m_primarySkills[x] = char_buffer;
                }
            }
        }
    }

    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    // A prison hero is not owned and not in any tavern pool.
    if (ObjectTypes[heroObject->TypeID].Type == PRISON)
        gpGame->heroAllocInfo[HeroID] = 0x41;
    else
        gpGame->heroAllocInfo[HeroID] = Owner;

    hero_data->location = heroObject->get_trigger();
    return 0;
}

// The map file's garrison record, appended to the game's garrison pool with
// the object's extraInfo left holding its index.
int NewfullMap::readGarrisonData(TAbstractFile* infile, CObject* garrisonObject,
                                 int mapVersion)
{
    garrison tempGarrison;

    unsigned char owner;
    if (readValue(infile, owner) < sizeof(owner))
        return -1;
    tempGarrison.playerOwner = owner;

    unsigned char pad[3];
    if (infile->read(pad, sizeof(pad)) < sizeof(pad))
        return -1;

    for (int x = 0; x < armyGroup::ARMY_GROUP_SLOT_COUNT; ++x) {
        tempGarrison.garrisonArmy.armies[x] =
            readMapCreatureId(infile, mapVersion);

        short count;
        if (readValue(infile, count) < sizeof(count))
            return -1;
        tempGarrison.garrisonArmy.numTroops[x] = count;
    }

    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        tempGarrison.m_removableTroops = 1;
    } else {
        tempGarrison.m_removableTroops = readValue<unsigned char>(infile) != 0;
    }

    int tx;
    int ty;
    garrisonObject->FindTrigger(tx, ty);
    tempGarrison.mapX = static_cast<unsigned char>(tx);
    tempGarrison.mapY = static_cast<unsigned char>(ty);
    tempGarrison.mapZ = garrisonObject->z;

    gpGame->garrisonPool.push_back(tempGarrison);
    garrisonObject->extraInfo = gpGame->garrisonPool.size() - 1;

    unsigned char padding[8];
    if (infile->read(padding, sizeof(padding)) < sizeof(padding))
        return -1;
    return 0;
}

void NewfullMap::resolveRandomDwellings()
{
    generator newGenerator;

    for (unsigned int index = 0; index < m_randomDwellings.size(); ++index) {
        RandomDwellingData& dwelling = m_randomDwellings[index];

        int alignment;
        if (dwelling.m_castleId) {
            int townIndex = gpGame->townExtraPool.size();
            while (townIndex--) {
                if (gpGame->townExtraPool[townIndex].m_objRef
                    == dwelling.m_castleId)
                    break;
            }
            alignment = gpGame->townExtraPool[townIndex].townType;
        } else {
            alignment = pick_alignment(dwelling.m_factionMask, false);
        }

        TCreatureType creature = gDwellingType[alignment][Random(dwelling.m_minLevel, dwelling.m_maxLevel)];

        int generatorType;
        if (creature == eCreatureStoneGolem) {
            setObjectType(dwelling.m_object, CREATURE_GENERATOR_4, 1, -1);
            newGenerator.genClass = CREATURE_GENERATOR_4;
            generatorType = 1;
        } else {
            newGenerator.genClass = CREATURE_GENERATOR_1;
            generatorType = 79;
            do {
            } while (gCreatureGenerator1Types[generatorType] != creature
                     && generatorType--);
            if (generatorType < 0)
                continue;
            setObjectType(dwelling.m_object, CREATURE_GENERATOR_1,
                          generatorType, -1);
        }

        CObjectType* objectType = dwelling.m_object->get_object_type_ptr();
        int x;
        for (x = 0; x < objectType->Width; ++x) {
            if (!objectType->PassableMask[CObjectType::_getBitPos(x, 0)]
                || objectType->TriggerMask[CObjectType::_getBitPos(x, 0)])
                break;
        }
        dwelling.m_object->x += x;

        int triggerY;
        dwelling.m_object->FindTrigger(x, triggerY);
        newGenerator.genType = static_cast<char>(generatorType);
        newGenerator.mapX = static_cast<unsigned char>(x);
        newGenerator.mapY = static_cast<unsigned char>(triggerY);
        newGenerator.mapZ = dwelling.m_object->z;
        newGenerator.Initialize(dwelling.m_owner);

        gpGame->generatorPool.push_back(newGenerator);
        dwelling.m_object->extraInfo = gpGame->generatorPool.size() - 1;
    }
}

void NewfullMap::readQuestGuardData(TAbstractFile* infile, CObject* tempObject)
{
    TQuestGuard questGuard;
    questGuard.read(infile);
    m_questGuardList.push_back(questGuard);
    tempObject->extraInfo = m_questGuardList.size() - 1;
    if (questGuard.m_quest) {
        CMapObjectData* questData = static_cast<CMapObjectData*>(
            static_cast<void*>(questGuard.m_quest));
        m_mapObjectData.push_back(questData);
    }
}

static void readWitchHutData(TAbstractFile* infile, CObject* tempObject)
{
    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        tempObject->extraInfo = 0xefbf;
    } else {
        tempObject->extraInfo = readValue<int>(infile);
    }
}

void NewfullMap::readRandomDwellingData(TAbstractFile* infile,
                                         CObject* object)
{
    RandomDwellingData dwelling;

    dwelling.m_owner = readValue<char>(infile);

    char padding[3];
    infile->read(padding, 3);

    dwelling.m_castleId = readLittleEndianValue<int>(infile);
    if (dwelling.m_castleId == 0)
        dwelling.m_factionMask = readLittleEndianValue<short>(infile);

    dwelling.m_minLevel = readValue<char>(infile);
    dwelling.m_maxLevel = readValue<char>(infile);

    dwelling.m_object = object;
    m_randomDwellings.push_back(dwelling);
}

void NewfullMap::readRandomDwellingLevelData(TAbstractFile* infile,
                                              CObject* object)
{
    RandomDwellingData dwelling;

    dwelling.m_owner = readValue<char>(infile);

    char padding[3];
    infile->read(padding, 3);

    dwelling.m_castleId = readLittleEndianValue<int>(infile);
    if (dwelling.m_castleId == 0)
        dwelling.m_factionMask = readLittleEndianValue<short>(infile);

    dwelling.m_minLevel = static_cast<unsigned char>(
        ObjectTypes[object->TypeID].Extra);
    dwelling.m_maxLevel = dwelling.m_minLevel;

    dwelling.m_object = object;
    m_randomDwellings.push_back(dwelling);
}

void NewfullMap::readRandomDwellingFactionData(TAbstractFile* infile,
                                                CObject* object)
{
    RandomDwellingData dwelling;

    dwelling.m_owner = readValue<char>(infile);

    char padding[3];
    infile->read(padding, 3);

    dwelling.m_factionMask = static_cast<unsigned short>(
        1 << ObjectTypes[object->TypeID].Extra);
    dwelling.m_castleId = 0;

    dwelling.m_minLevel = readValue<char>(infile);
    dwelling.m_maxLevel = readValue<char>(infile);

    dwelling.m_object = object;
    m_randomDwellings.push_back(dwelling);
}

void NewfullMap::readHeroPlaceholderData(TAbstractFile* infile, CObject* tempObject)
{
    HeroPlaceholderData placeholder;
    placeholder.m_object = tempObject;

    placeholder.m_owner = readValue<unsigned char>(infile);

    placeholder.m_heroId = readValue<unsigned char>(infile);
    if (placeholder.m_heroId
            == HeroPlaceholderData::HERO_ID_BY_POWER_RATING) {
        placeholder.m_heroId = -1;
        placeholder.m_powerRating = readValue<unsigned char>(infile);
    }

    m_heroPlaceholders.push_back(placeholder);
}

// The h3m object dispatcher. Five stream fields land in the object itself -
// x, y, z, a FOUR-byte type index of which only the low word is kept, and
// five discarded bytes - and each of those five reads is checked and returns
// -1. Everything after that is a switch on the object TYPE, read out of the
// type record the index selects, and every arm of it returns 1: the reads
// inside an arm that are checked at all `break` to that shared 1, they do not
// report failure.

int NewfullMap::readObject(TAbstractFile* infile, CObject* tempObject,
                           int mapVersion)
{
    int count;
    char char_buffer;
    count = readValue(infile, char_buffer);
    if (count < sizeof(char_buffer))
        return -1;
    tempObject->x = char_buffer;

    count = readValue(infile, char_buffer);
    if (count < sizeof(char_buffer))
        return -1;
    tempObject->y = char_buffer;

    count = readValue(infile, char_buffer);
    if (count < sizeof(char_buffer))
        return -1;
    tempObject->z = char_buffer;

    int int_buffer;
    count = readLittleEndianValue(infile, int_buffer);
    if (count < sizeof(int_buffer))
        return -1;
    tempObject->TypeID = static_cast<unsigned short>(int_buffer);

    char padding[5];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    switch (ObjectTypes[tempObject->TypeID].Type) {
    case ARTIFACT:
    case RANDOM_ARTIFACT:
    case RANDOM_ARTIFACT_1:
    case RANDOM_ARTIFACT_2:
    case RANDOM_ARTIFACT_3:
    case RANDOM_ARTIFACT_4:
        readArtifactData(infile, tempObject);
        break;

    case HERO:
    case PRISON:
    case RANDOM_HERO:
        readHeroData(infile, tempObject, mapVersion);
        break;

    case BOAT:
        readBoatData(infile, tempObject);
        break;

    case RANDOM_TOWN:
    case TOWN:
        readTownData(infile, tempObject, mapVersion);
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
        readMonsterData(infile, tempObject);
        break;

    case EVENT:
        readEventData(infile, tempObject, mapVersion);
        break;

    case HERO_PLACEHOLDER:
        readHeroPlaceholderData(infile, tempObject);
        break;

    case SPELL_SCROLL:
        readSpellScrollData(infile, tempObject);
        break;

    case SHIPYARD:
        readShipyardData(infile, tempObject);
        break;

    case RANDOM_RESOURCE:
    case RESOURCE:
        readResourceData(infile, tempObject);
        break;

    case HOLY_GRAIL:
        readHolyGrailData(infile, tempObject);
        break;

    case BLACK_BOX:
        readBlackBoxData(infile, tempObject, mapVersion);
        break;

    case SCHOLAR:
        readScholarData(infile, tempObject);
        break;

    case SEER:
        readSeerData(infile, tempObject);
        break;

    case SHRINE1:
    case SHRINE2:
    case SHRINE3:
        readShrineData(infile, tempObject);
        break;

    case OCEAN_BOTTLE:
    case SIGN:
        readSignData(infile, tempObject);
        break;

    case MINE:
        if (ObjectTypes[tempObject->TypeID].Extra == NUM_RESOURCES)
            readAbandonedMineData(infile, tempObject);
        else
            readMineData(infile, tempObject);
        break;

    case LIGHTHOUSE:
        readMineData(infile, tempObject);
        break;

    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        readGeneratorData(infile, tempObject);
        break;

    case GARRISON:
        readGarrisonData(infile, tempObject, mapVersion);
        break;

    case RANDOM_DWELLING:
        readRandomDwellingData(infile, tempObject);
        break;

    case RANDOM_DWELLING_LVL:
        readRandomDwellingLevelData(infile, tempObject);
        break;

    case RANDOM_DWELLING_FACTION:
        readRandomDwellingFactionData(infile, tempObject);
        break;

    case QUEST_GUARD:
        readQuestGuardData(infile, tempObject);
        break;

    case WITCH_HUT:
        readWitchHutData(infile, tempObject);
        break;

    default:
        break;
    }

    return 1;
}

int NewfullMap::saveObject(TAbstractFile* outfile, CObject& tempObject)
{
    unsigned short ushort_buffer;
    int count;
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

int NewfullMap::loadObject(TAbstractFile* infile, CObject* tempObject)
{
    unsigned char value;
    if (readValue(infile, value) < sizeof(value))
        return -1;
    tempObject->x = value;

    if (readValue(infile, value) < sizeof(value))
        return -1;
    tempObject->y = value;

    if (readValue(infile, value) < sizeof(value))
        return -1;
    tempObject->z = value;

    unsigned short ushort_buffer;
    if (readValue(infile, ushort_buffer) < sizeof(ushort_buffer))
        return -1;
    tempObject->TypeID = ushort_buffer;
    return 0;
}

// The h3m object-TYPE record. The map file carries the record. Only the
// stream's two are checked; the resource reads discard their result, which
// is why the msk halves have no error path.

// The resource name is built from the image name IN PLACE. That replaces
// whatever extension the name carried without ever measuring it.

// When the object's own mask is missing, "default.msk" stands in, the
// player is told through a message box, and the function answers 100
// instead of 1; readMapObjects cases on it to collect the offending type
// indices.

// The type word the stream carries is not the one that survives: it is
// re-read out of the record and remapped through the 16-byte
// adventure-object trait rows, taking the DWORD at +8.

// Four of the record's fields are read and thrown away - two 2-byte
// landscape masks into one slot, and the object-group byte before the
// overlay flag - and the record ends with sixteen discarded bytes.

// The full-width type read uses the enum, then commits only after the
// short-read guard.
int NewfullMap::readObjectType(TAbstractFile* infile,
                               CObjectType& tempObjectType)
{
    char imageName[100] = { 0 };
    int int_buffer;
    int count;
    char char_buffer;
    unsigned char packed[6];
    int x;

    count = readLittleEndianValue(infile, int_buffer);
    if (count < sizeof(int_buffer))
        return -1;
    infile->read(imageName, int_buffer);
    tempObjectType.ImageName = imageName;

    strrev(imageName);
    imageName[0] = 'k';
    imageName[1] = 's';
    imageName[2] = 'm';
    strrev(imageName);

    bool error = false;
    LODFile* maskFile = ResourceManager::PointToSpriteResource(imageName);
    if (maskFile == NULL) {
        error = true;
        maskFile = ResourceManager::PointToSpriteResource(
            "default.msk");
        if (maskFile == NULL)
            return -1;
    }

    ResourceManager::ReadFromBitmapResource(maskFile, &char_buffer,
                                            sizeof(char_buffer));
    tempObjectType.Width = char_buffer;
    ResourceManager::ReadFromBitmapResource(maskFile, &char_buffer,
                                            sizeof(char_buffer));
    tempObjectType.Height = char_buffer;

    ResourceManager::ReadFromBitmapResource(maskFile, packed, sizeof(packed));
    for (x = 0; x < sizeof(packed) * 8; ++x) {
        tempObjectType.PlacementMask[x] =
            (packed[x / 8] & (1 << (x % 8))) != 0;
    }

    count = infile->read(packed, sizeof(packed));
    if (count < sizeof(packed))
        return -1;
    for (x = 0; x < sizeof(packed) * 8; ++x) {
        tempObjectType.PassableMask[x] =
            (packed[x / 8] & (1 << (x % 8))) != 0;
    }

    ResourceManager::ReadFromBitmapResource(maskFile, packed, sizeof(packed));
    for (x = 0; x < sizeof(packed) * 8; ++x) {
        tempObjectType.ShadowMask[x] =
            (packed[x / 8] & (1 << (x % 8))) != 0;
    }

    count = infile->read(packed, sizeof(packed));
    if (count < sizeof(packed))
        return -1;
    for (x = 0; x < sizeof(packed) * 8; ++x) {
        tempObjectType.TriggerMask[x] =
            (packed[x / 8] & (1 << (x % 8))) != 0;
    }

    char dummy[2];
    count = infile->read(dummy, sizeof(dummy));
    if (count < sizeof(dummy))
        return -1;
    count = infile->read(dummy, sizeof(dummy));
    if (count < sizeof(dummy))
        return -1;

    count = readLittleEndianValue(infile, int_buffer);
    if (count < sizeof(int_buffer))
        return -1;
    tempObjectType.Type = static_cast<TAdventureObjectType>(int_buffer);
    if (error) {
        sprintf(gText,
                "Could not load mask file for %s! - Type: %s",
                tempObjectType.ImageName.c_str(),
                gQuickViewText[tempObjectType.Type]);
        MessageBoxA(hwndApp, gText, "Error!", 0);
    }

    tempObjectType.Type = static_cast<TAdventureObjectType>(
        akAdvObjectTypeTraits[tempObjectType.Type].m_nameRow);

    count = readLittleEndianValue(infile, int_buffer);
    if (count < sizeof(int_buffer))
        return -1;
    tempObjectType.Extra = int_buffer;

    count = readValue(infile, char_buffer);
    if (count < sizeof(char_buffer))
        return -1;
    count = readValue(infile, char_buffer);
    if (count < sizeof(char_buffer))
        return -1;
    tempObjectType.IsUnderlay = char_buffer != 0;

    char padding[16];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return error ? READ_OBJECT_TYPE_DEFAULT_MASK : 1;
}

// The final Write returns 1, not 0, on success.
int NewfullMap::saveObjectType(TAbstractFile* outfile,
                               CObjectType* tempObjectType)
{
    game::saveString(outfile, tempObjectType->ImageName);

    char char_buffer = tempObjectType->Width;
    if (static_cast<unsigned>(writeScalar(outfile, char_buffer)) < 1)
        return -1;
    char_buffer = tempObjectType->Height;
    if (static_cast<unsigned>(writeScalar(outfile, char_buffer)) < 1)
        return -1;

    unsigned char packed[6];
    int i;

    memset(packed, 0, sizeof(packed));
    for (i = 0; i < sizeof(packed) * 8; ++i) {
        if (tempObjectType->PlacementMask[i])
            packed[i / 8] |= 1 << (i % 8);
    }
    if (static_cast<unsigned>(outfile->write(packed, sizeof(packed)))
        < sizeof(packed))
        return -1;

    memset(packed, 0, sizeof(packed));
    for (i = 0; i < sizeof(packed) * 8; ++i) {
        if (tempObjectType->PassableMask[i])
            packed[i / 8] |= 1 << (i % 8);
    }
    if (static_cast<unsigned>(outfile->write(packed, sizeof(packed)))
        < sizeof(packed))
        return -1;

    memset(packed, 0, sizeof(packed));
    for (i = 0; i < sizeof(packed) * 8; ++i) {
        if (tempObjectType->ShadowMask[i])
            packed[i / 8] |= 1 << (i % 8);
    }
    if (static_cast<unsigned>(outfile->write(packed, sizeof(packed)))
        < sizeof(packed))
        return -1;

    memset(packed, 0, sizeof(packed));
    for (i = 0; i < sizeof(packed) * 8; ++i) {
        if (tempObjectType->TriggerMask[i])
            packed[i / 8] |= 1 << (i % 8);
    }
    if (static_cast<unsigned>(outfile->write(packed, sizeof(packed)))
        < sizeof(packed))
        return -1;

    short typeValue = tempObjectType->Type;
    if (static_cast<unsigned>(writeScalar(outfile, typeValue)) < 2)
        return -1;

    int int_buffer = tempObjectType->Extra;
    if (static_cast<unsigned>(writeScalar(outfile, int_buffer)) < 4)
        return -1;

    char_buffer = tempObjectType->IsUnderlay;
    return static_cast<unsigned>(writeScalar(outfile, char_buffer)) < 1 ? -1 : 1;
}

// The trailing byte is normalized to bool, not copied. Like Save, this
// returns 1 on success rather than 0.
int NewfullMap::loadObjectType(TAbstractFile* infile,
                               CObjectType* tempObjectType)
{
    game::loadString(infile, tempObjectType->ImageName);

    char char_buffer;
    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;
    tempObjectType->Width = char_buffer;
    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;
    tempObjectType->Height = char_buffer;

    unsigned char packed[6];
    int x;

    if (infile->read(packed, sizeof(packed)) < sizeof(packed))
        return -1;
    for (x = 0; x < sizeof(packed) * 8; ++x) {
        tempObjectType->PlacementMask[x] =
            (packed[x / 8] & (1 << (x % 8))) != 0;
    }

    if (infile->read(packed, sizeof(packed)) < sizeof(packed))
        return -1;
    for (x = 0; x < sizeof(packed) * 8; ++x) {
        tempObjectType->PassableMask[x] =
            (packed[x / 8] & (1 << (x % 8))) != 0;
    }

    if (infile->read(packed, sizeof(packed)) < sizeof(packed))
        return -1;
    for (x = 0; x < sizeof(packed) * 8; ++x) {
        tempObjectType->ShadowMask[x] =
            (packed[x / 8] & (1 << (x % 8))) != 0;
    }

    if (infile->read(packed, sizeof(packed)) < sizeof(packed))
        return -1;
    for (x = 0; x < sizeof(packed) * 8; ++x) {
        tempObjectType->TriggerMask[x] =
            (packed[x / 8] & (1 << (x % 8))) != 0;
    }

    unsigned short ushort_buffer;
    if (readValue(infile, ushort_buffer) < sizeof(ushort_buffer))
        return -1;
    tempObjectType->Type = TAdventureObjectType(ushort_buffer);

    int int_buffer;
    if (readValue(infile, int_buffer) < sizeof(int_buffer))
        return -1;
    tempObjectType->Extra = int_buffer;

    if (readValue(infile, char_buffer) < sizeof(char_buffer))
        return -1;
    tempObjectType->IsUnderlay = char_buffer != 0;
    return 1;
}

// The h3m object-table reader, loadMapObjects' twin - same resize/refill/
// dispose shape for the sprite table, same re-taken subscripts - plus the
// missing-mask reporting the save path has no need of.

// readObjectType answers 100, not 1, when an object's own .msk was missing
// and default.msk stood in.  Every such TYPE index is collected here, and
// then every OBJECT that turns out to reference one is reported by name and
// position.  That is what the file-scope vector below is for, and why it is
// CLEARED on entry rather than merely constructed empty.

std::vector<int> InvalidPlacementList;

// Each of the 232 adventure-object classes owns a vector of type records.
// Clear every record's resolved index first, then bind each deserialized
// objectTypes entry to the matching (class, extra, image-name) record in
// that per-class vector.

// Each deserialized type's image name is bound once and compared with every
// candidate record of the same class and extra value. Declaration order,
// equality operand order and signedness of a narrowed index are shared source
// decisions.
void NewfullMap::rebuildObjectTypeIndex()
{
    for (int objectClass = 0; objectClass < ADVENTURE_OBJECT_TRAIT_COUNT; ++objectClass) {
        for (int typeIndex = 0;
             typeIndex < m_objectTypeIndex[objectClass].size(); ++typeIndex) {
            m_objectTypeIndex[objectClass][typeIndex].m_objectTypeIndex = 0xffff;
        }
    }

    for (int i = 0; i < ObjectTypes.size(); ++i) {
        int objectClass = ObjectTypes[i].Type;
        int extra = ObjectTypes[i].Extra;
        const std::string& imageName = ObjectTypes[i].ImageName;
        int typeIndex = m_objectTypeIndex[objectClass].size();
        while (typeIndex--) {
            CObjectType& candidate = m_objectTypeIndex[objectClass][typeIndex];
            if (candidate.Extra == extra
                && candidate.ImageName == imageName)
                break;
        }
        if (typeIndex >= 0)
            m_objectTypeIndex[objectClass][typeIndex].m_objectTypeIndex =
                static_cast<unsigned short>(i);
    }
}

// These three loading loops use int x, passed directly to
// vector<int>::push_back(const int&). Both count reads use int_buffer, then
// copy to numObjects; count owns read lengths and object-reader status, and
// int v scans invalid placements.
int NewfullMap::readMapObjects(TAbstractFile* infile, int mapVersion)
{
    int int_buffer;
    int numObjects;
    int count;
    int x;

    InvalidPlacementList.clear();
    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer)) {
        return -1;
    }
    DECODE_LITTLE_ENDIAN_LONG(int_buffer);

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

    rebuildObjectTypeIndex();
    IncProgressBar(true);

    std::vector<CSprite*> oldSprites;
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
        oldSprites[x]->dispose();
    oldSprites.clear();

    IncProgressBar(true);

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer)) {
        return -1;
    }
    DECODE_LITTLE_ENDIAN_LONG(int_buffer);

    numObjects = int_buffer;
    Objects.resize(numObjects);
    for (x = 0; x < Objects.size(); ++x) {
        count = readObject(infile, &Objects[x], mapVersion);
        if (count < 0)
            return -1;

        for (int v = 0; v < InvalidPlacementList.size();
             ++v) {
            if (Objects[x].TypeID == InvalidPlacementList[v]) {
                sprintf(gText,
                        "Invalid Object Referenced!\n\n" "x: %d y: %d z: %d - Type: %s",
                        Objects[x].x, Objects[x].y, Objects[x].z,
                        gQuickViewText[
                            ObjectTypes[Objects[x].TypeID].Type]);
                MessageBoxA(hwndApp, gText,
                            "Error!",
                            0);
            }
        }

        Objects[x].frameOffset = static_cast<unsigned char>(Random(0, 255));
    }

    IncProgressBar(true);
    return 1;
}

int NewfullMap::saveMapObjects(TAbstractFile* outfile)
{
    int int_buffer;
    int count;
    int x;

    int_buffer = ObjectTypes.size();
    count = outfile->write(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    for (x = 0; x < ObjectTypes.size(); ++x) {
        count = saveObjectType(outfile, &ObjectTypes[x]);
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

// Neither list read has the `count == 0 -> clear()` arm readBlackBox
// carries: both go straight into resize, which is loadBlackBox's shape.
int NewfullMap::loadMapObjects(TAbstractFile* infile)
{
    int int_buffer;
    int count;
    int x;
    count = readValue(infile, int_buffer);
    if (count < sizeof(int_buffer))
        return -1;

    ObjectTypes.resize(int_buffer);
    for (x = 0; x < ObjectTypes.size(); ++x) {
        count = loadObjectType(infile, &ObjectTypes[x]);
        if (count < 0)
            return -1;
    }

    IncProgressBar(true);
    rebuildObjectTypeIndex();

    std::vector<CSprite*> oldSprites;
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

    count = readValue(infile, int_buffer);
    if (count < sizeof(int_buffer))
        return -1;

    Objects.resize(int_buffer);
    for (x = 0; x < Objects.size(); ++x) {
        count = loadObject(infile, &Objects[x]);
        if (count < 0)
            return -1;
        Objects[x].frameOffset = static_cast<unsigned char>(Random(0, 255));
    }

    IncProgressBar(true);
    return 1;
}

// The WIDTH index is the outer loop and the height index the inner one,
// which fixes the orientation as heightMap[width][height]. Both loop bounds
// are re-read from the type record on every iteration.

void NewfullMap::GenerateHeightMap(const CObject* object,
                                   signed char heightMap[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT])
{
    int type = object->TypeID;

    memset(heightMap, 0, OBJECT_MASK_CELLS);

    if (ObjectTypes[type].IsUnderlay)
        return;

    for (int Horiz = 0; Horiz < ObjectTypes[type].Width; ++Horiz) {
        int height = 1;
        for (int Vert = 0; Vert < ObjectTypes[type].Height; ++Vert) {
            if (Vert > 0) {
                if (!ObjectTypes[type].PassableMask[CObjectType::_getBitPos(Horiz, Vert)]
                    && ObjectTypes[type].PassableMask[CObjectType::_getBitPos(Horiz, Vert - 1)])
                    height = 1;
            }
            if (Horiz > 0) {
                if (ObjectTypes[type].PassableMask[CObjectType::_getBitPos(Horiz, Vert)]
                    && !ObjectTypes[type].PassableMask[CObjectType::_getBitPos(Horiz - 1, Vert)])
                    height = heightMap[Horiz - 1][Vert];
            }
            heightMap[Horiz][Vert] = static_cast<signed char>(height);
            ++height;
        }
    }
}

void NewfullMap::StampObject(NewmapCell& thisCell,
                             NewmapCell::TObjectCell& objectCell)
{
    std::vector<NewmapCell::TObjectCell>& objectList = thisCell.ObjectCellList;
    std::vector<NewmapCell::TObjectCell>::iterator pos
        = objectList.end();
    CObject* Obj = &Objects[objectCell.ObjectIndex];

    signed char HeightMap[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT];
    GenerateHeightMap(Obj, HeightMap);

    while (pos != objectList.begin()) {
        NewmapCell::TObjectCell& nextCellObjInfo = *(pos - 1);
        if (objectCell.Height > nextCellObjInfo.Height)
            break;

        if (objectCell.Height == nextCellObjInfo.Height) {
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
            bool Intersects = IntersectRect(&intersection, &thisObjRect, &mapObjRect) != 0;
            if (intersection.left < 0)
                intersection.left = 0;
            if (intersection.top < 0)
                intersection.top = 0;
            if (intersection.right > MAP_WIDTH)
                intersection.right = MAP_WIDTH;
            if (intersection.bottom > MAP_HEIGHT)
                intersection.bottom = MAP_HEIGHT;

            for (int IX = intersection.left; IX < intersection.right; ++IX) {
                int objBeingPlacedX = Obj->x - IX;
                int objOnMapX = mapObj->x - IX;
                for (int IY = intersection.top; IY < intersection.bottom; ++IY) {
                    int objBeingPlacedY = Obj->y - IY;
                    int objOnMapY = mapObj->y - IY;
                    int objBeingPlacedHeight = HeightMap[objBeingPlacedX][objBeingPlacedY];
                    NewmapCell* testCell = gpGame->worldMap.cell(
                        IX, IY, Obj->z);
                    std::vector<NewmapCell::TObjectCell>& pOnMapList = testCell->ObjectCellList;
                    const NewmapCell::TObjectCell* pOnMapCellInfo = pOnMapList.begin();
                    while (pOnMapCellInfo->ObjectIndex != nextCellObjInfo.ObjectIndex)
                        ++pOnMapCellInfo;
                    int objOnMapHeight = pOnMapCellInfo->Height;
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

    objectList.insert(pos, objectCell);
}

void NewfullMap::calc_cell_extra(NewmapCell& thisCell, bool bSetExtraInfo)
{
    if (bSetExtraInfo) {
        short storedIndex = thisCell.object_type_index;
        if (storedIndex >= 0 && storedIndex < Objects.size())
            Objects[storedIndex].extraInfo = thisCell.extraInfo;
    }

    thisCell.IsBlocked = 0;
    thisCell.object_type_index = -1;
    if (thisCell.GroundSet == eTerrainRock)
        thisCell.IsBlocked = 1;

    thisCell.type = NOTHING;
    thisCell.is_trigger = 0;
    thisCell.Passable = 1;
    if (thisCell.IsBeachBorder && thisCell.GroundSet != eTerrainWater)
        thisCell.type = ANCHOR_POINT;

    std::vector<NewmapCell::TObjectCell>::reverse_iterator it;

    for (it = thisCell.ObjectCellList.rbegin(); it != thisCell.ObjectCellList.rend();
         ++it) {
        CObject* object = &Objects[it->ObjectIndex];
        if (Sprites[object->TypeID]->GetNumFrames(0) > 1)
            thisCell.Animated = 1;
    }

    for (it = thisCell.ObjectCellList.rbegin(); it != thisCell.ObjectCellList.rend();
         ++it) {
        CObject* object = &Objects[it->ObjectIndex];
        CObjectType* object_type = &ObjectTypes[object->TypeID];
        int row = it->CellY;
        int col = it->CellX;
        if (object_type->TriggerMask.test(
                CObjectType::_getBitPos(col, row))) {
            thisCell.object_type_index = it->ObjectIndex;
            thisCell.type = object_type->Type;
            thisCell.is_trigger = 1;
            thisCell.objectIndex = static_cast<short>(object_type->Extra);
            if (bSetExtraInfo)
                thisCell.extraInfo = object->extraInfo;
            return;
        }
    }

    for (it = thisCell.ObjectCellList.rbegin(); it != thisCell.ObjectCellList.rend();
         ++it) {
        CObject* object = &Objects[it->ObjectIndex];
        CObjectType* object_type = &ObjectTypes[object->TypeID];
        if (hasFlag(object_type->Type)) {
            int row = it->CellY;
            int col = it->CellX;
            if (!object_type->PassableMask.test(
                    CObjectType::_getBitPos(col, row))) {
                thisCell.object_type_index = it->ObjectIndex;
                thisCell.type = object_type->Type;
                thisCell.objectIndex = static_cast<short>(object_type->Extra);
                if (bSetExtraInfo)
                    thisCell.extraInfo = object->extraInfo;
                thisCell.Passable = 0;
                thisCell.IsBlocked = 1;
                return;
            }
        }
    }

    for (it = thisCell.ObjectCellList.rbegin(); it != thisCell.ObjectCellList.rend();
         ++it) {
        CObject* object = &Objects[it->ObjectIndex];
        CObjectType* object_type = &ObjectTypes[object->TypeID];
        int row = it->CellY;
        int col = it->CellX;
        if (!object_type->PassableMask.test(
                CObjectType::_getBitPos(col, row))) {
            thisCell.object_type_index = it->ObjectIndex;
            thisCell.type = object_type->Type;
            thisCell.objectIndex = static_cast<short>(object_type->Extra);
            if (bSetExtraInfo)
                thisCell.extraInfo = object->extraInfo;
            thisCell.Passable = 0;
            thisCell.IsBlocked = 1;
            return;
        }
    }

    for (it = thisCell.ObjectCellList.rbegin(); it != thisCell.ObjectCellList.rend();
         ++it) {
        CObject* object = &Objects[it->ObjectIndex];
        CObjectType* object_type = &ObjectTypes[object->TypeID];
        if (object_type->Type == TERRAIN_HOLE) {
            thisCell.object_type_index = it->ObjectIndex;
            thisCell.type = object_type->Type;
            thisCell.objectIndex = static_cast<short>(object_type->Extra);
            if (bSetExtraInfo)
                thisCell.extraInfo = object->extraInfo;
            return;
        }
    }
}

void NewfullMap::CalculateCellExtra(NewmapCell& thisCell, bool bSetExtraInfo)
{
    hero* thisHero = NULL;
    boat* thisBoat = NULL;
    bool HeroIsObscuring = false;
    bool BoatIsObscuring = false;
    TAdventureObjectType visibleType = thisCell.get_map_object();

    if (visibleType == EVENT)
        return;

    if (thisCell.type == HERO) {
        thisHero = gpGame->GetHero(thisCell.extraInfo);
        HeroIsObscuring = true;
        thisHero->restore_cell();
    }

    if (thisCell.type == BOAT) {
        thisBoat = gpGame->GetBoat(thisCell.extraInfo);
        BoatIsObscuring = true;
        thisBoat->restore_cell();
    }

    calc_cell_extra(thisCell, bSetExtraInfo);

    if (HeroIsObscuring)
        thisHero->obscure_cell();
    if (BoatIsObscuring)
        thisBoat->obscure_cell();
}

// Five object classes are filed by something other than this pass and are
// skipped outright: HOLY_GRAIL, HERO, RANDOM_HERO, HERO_PLACEHOLDER and BOAT.
// EVENT is skipped too but not silently - where its trigger mask covers the
// cell, the cell is cleared of IsBlocked and is_trigger, retyped EVENT, and
// given the object's extraInfo.  Everything else builds a TObjectCell and
// hands it to StampObject, then recalculates the cell's derived extra.

// The two bounds tests are not the same test twice: the x test guards the
// whole inner loop (it `continue`s the OUTER one) while the y test guards a
// single cell.  Both compare against the world extents MAP_WIDTH/MAP_HEIGHT
// that game::SetMapSize writes.
int NewfullMap::PlaceObject(int ObjectIndex, bool setExtraInfo)
{
    CObject* Obj = &Objects[ObjectIndex];
    CObjectType* objectType = &ObjectTypes[Obj->TypeID];

    signed char HeightMap[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT];
    GenerateHeightMap(Obj, HeightMap);

    TAdventureObjectType objectClass = Obj->get_type();

    for (int Horiz = 0; Horiz < objectType->Width; ++Horiz) {
        if (Obj->x - Horiz < 0 || Obj->x - Horiz >= MAP_WIDTH)
            continue;

        for (int Vert = 0; Vert < objectType->Height; ++Vert) {
            if (Obj->y - Vert < 0 || Obj->y - Vert >= MAP_HEIGHT)
                continue;

            NewmapCell* thisCell = gpGame->worldMap.cell(
                Obj->x - Horiz, Obj->y - Vert, Obj->z);

            if (objectClass == HOLY_GRAIL || objectClass == HERO
                || objectClass == RANDOM_HERO
                || objectClass == HERO_PLACEHOLDER || objectClass == BOAT)
                continue;

            if (objectClass == EVENT) {
                if (objectType->TriggerMask.test(
                        CObjectType::_getBitPos(Horiz, Vert))) {
                    thisCell->IsBlocked = 0;
                    thisCell->is_trigger = 0;
                    thisCell->type = EVENT;
                    thisCell->extraInfo = Obj->extraInfo;
                }
                continue;
            }

            NewmapCell::TObjectCell objCell;
            objCell.ObjectIndex = static_cast<unsigned short>(ObjectIndex);
            objCell.CellX = Horiz;
            objCell.CellY = Vert;
            objCell.Height = HeightMap[Horiz][Vert];
            StampObject(*thisCell, objCell);
            CalculateCellExtra(*thisCell, setExtraInfo);
        }
    }
    return 0;
}

void NewfullMap::notifyHeroDefeated(int heroId, int player)
{
    for (unsigned int i = 0; i < m_mapObjectData.size(); ++i)
        m_mapObjectData[i]->notifyHeroDefeated(heroId, player);
}

void NewfullMap::notifyMonsterDefeated(type_point point, int player)
{
    for (unsigned int i = 0; i < m_mapObjectData.size(); ++i)
        m_mapObjectData[i]->notifyMonsterDefeated(point, player);
}

void NewfullMap::loadObjectTypeTemplates()
{
    TObjectTypeTable objectTypeTable;
    objectTypeTable.load(
        "objects.txt");

    for (unsigned int i = 0; i < objectTypeTable.m_objectTypes.size(); ++i) {
        TAdventureObjectType objectType =
            objectTypeTable.m_objectTypes[i].getType();
        m_objectTypeIndex[objectType].push_back(
            CObjectType(objectTypeTable.m_objectTypes[i]));
    }
}

CObjectType* NewfullMap::findObjectType(int objectType, int extra)
{
    int i = m_objectTypeIndex[objectType].size();
    while (i--) {
        if (m_objectTypeIndex[objectType][i].Extra == extra)
            break;
    }
    return &m_objectTypeIndex[objectType][i];
}

// game::InsertObject's helper reverse-scans object_type_index[objectType] for
// the record matching `objectIndex` (its m_extra) and, when terrain != -1,
// recommended for `terrain` (its mask bit). If the matched record has no
// resolved ObjectTypes index yet (object_type_index < 0), it appends a copy
// to ObjectTypes and its sprite to Sprites and records the new index, then
// writes the resolved index into object->TypeID.
void NewfullMap::setObjectType(CObject* object, int objectType,
                               int objectIndex, int terrain)
{
    int i = m_objectTypeIndex[objectType].size();
    while (i--) {
        if (m_objectTypeIndex[objectType][i].Extra == objectIndex) {
            if (terrain == -1)
                break;
            if (m_objectTypeIndex[objectType][i].m_recommendedTerrainMask[terrain])
                break;
        }
    }

    if (static_cast<short>(m_objectTypeIndex[objectType][i].m_objectTypeIndex) < 0) {
        m_objectTypeIndex[objectType][i].m_objectTypeIndex =
            static_cast<unsigned short>(ObjectTypes.size());
        ObjectTypes.push_back(m_objectTypeIndex[objectType][i]);
        Sprites.push_back(ResourceManager::GetSprite(
            m_objectTypeIndex[objectType][i].ImageName.c_str()));
    }

    object->TypeID = m_objectTypeIndex[objectType][i].m_objectTypeIndex;
}

// The map-editor template's conversion into the runtime object-type record,
// and the first row past NewfullMap::setObjectType - the constructor
// NewfullMap::loadObjectTypeTemplates calls once per row of objects.txt, whose address
// advmgr_objects.h already records against this class.

// The four 48-cell masks are transposed cell by cell through the class's own
// _getBitPos(x, y) = 47 - y * 8 - x.

// The image name, sizes, four masks, recommended-terrain mask, type, subtype and
// underlay flag cross here. hasTrigger, triggerCell, slotCategory and terrainMask
// stay with the editor template.
CObjectType::CObjectType(const TObjectType& source)
{
    ImageName = source.getImageName();
    Width = source.getWidth();
    Height = source.getHeight();

    for (unsigned y = 0; y < 6; y++) {
        for (unsigned x = 0; x < 8; x++) {
            int pos = _getBitPos(x, y);
            PlacementMask[pos] = source.getBCellPlaced(x, y);
            PassableMask[pos] = source.getBCellPassable(x, y);
            ShadowMask[pos] = source.getBCellShadow(x, y);
            TriggerMask[pos] = source.getBCellTrigger(x, y);
        }
    }

    // The const source's const mask subscript reads it without a
    // mutable proxy.
    for (int terrain = 0; terrain < kNumTerrainTypes; terrain++)
        m_recommendedTerrainMask[terrain] = source.getRecommendedTerrainMask()[terrain];

    Type = source.getType();
    Extra = source.getExtra();
    IsUnderlay = source.getBUnderlay();
}

// Read's placement pass owns this ordinary helper.
int NewfullMap::placeObjects()
{
    for (int x = 0; x < Objects.size(); ++x)
        PlaceObject(x, true);
    return 0;
}
