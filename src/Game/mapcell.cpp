
#include "text.h"
#include "va.h"
#include "objnames.h"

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
#include "objecttype.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "newgame.h"
#include "resourcemanager.h"
#include "smackmgr.h"

VA(0x004fbf90, 0x61)
DC_ADDRESS(0x0eb6a4, 0x98)
MAC_ADDRESS(0x11d404, 0x130)
OD_ADDRESS(0x5a1bc0, 0x9c)
DC_LOC(46, 14)
void ExtraInfoUnion::SetCellVisited(short player)
{
    if (player >= 0 && player < kNumPlayers) {
        int team = gpGame->GetTeam(player);

        for (int x = 0; x < kNumPlayers; ++x) {
            if (gpGame->sMapHeader.teamInfo[x] == team)
                item_id.visited_bits |= 1 << x;
        }
    }
}

VA(0x004fc000, 0x19A)
DC_ADDRESS(0x0eb73c, 0x94)
MAC_ADDRESS(0x11d534, 0xbc)
OD_ADDRESS(0x5a1c90, 0xee)
DC_LOC(62, 20)
int NewfullMap::readTimedEventList(TAbstractFile* infile, int mapVersion)
{
    int x;
    int int_buffer;
    int count;
    int err;

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    TimedEventList.resize(int_buffer);
    for (x = 0; x < TimedEventList.size(); ++x) {
        err = TimedEventList[x].Read(infile, mapVersion);
        if (err < 0)
            return -1;
    }
    return 0;
}

// A map event starts with its editor name and message. Only the message
// survives in a saved game. Map days start at zero. The record ends
// with sixteen reserved bytes.
VA(0x004fc1a0, 0x1EE)
DC_ADDRESS(0x0eb7d0, 0x1ce)
MAC_ADDRESS(0x11d5f0, 0x284)
OD_ADDRESS(0x5a1e20, 0x21e)
DC_LOC(85, 39)
int TTimedEvent::Read(TAbstractFile* infile, int mapVersion)
{
    std::string throwAway;
    int count;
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

VA(0x004fc390, 0xA5)
DC_ADDRESS(0x0eb9a0, 0x98)
MAC_ADDRESS(0x11d874, 0xc4)
OD_ADDRESS(0x5a20d0, 0x99)
DC_LOC(126, 20)
int NewfullMap::saveTimedEventList(TAbstractFile* outfile)
{
    int x;
    int int_buffer;
    int count;
    int err;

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

VA(0x004fc440, 0xB7)
DC_ADDRESS(0x0eba38, 0xd4)
MAC_ADDRESS(0x11d938, 0x1e4)
OD_ADDRESS(0x5a2190, 0xf8)
DC_LOC(148, 29)
int TTimedEvent::Save(TAbstractFile* outfile)
{
    int count;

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

VA(0x004fc500, 0x19A)
DC_ADDRESS(0x0ebb0c, 0xb0)
MAC_ADDRESS(0x11db1c, 0xbc)
OD_ADDRESS(0x5a22d0, 0xee)
DC_LOC(179, 20)
int NewfullMap::loadTimedEventList(TAbstractFile* infile, int saveVersion)
{
    int x;
    int int_buffer;
    int count;
    int err;

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    TimedEventList.resize(int_buffer);
    for (x = 0; x < TimedEventList.size(); ++x) {
        err = TimedEventList[x].Load(infile, saveVersion);
        if (err < 0)
            return -1;
    }
    return 0;
}

VA(0x004fc6a0, 0xC8)
DC_ADDRESS(0x0ebbbc, 0xd4)
MAC_ADDRESS(0x11dbd8, 0x1f0)  // MAC_ABSTRACTION_FROM(tokens1:c60394e17b2f,33.0645): only DC member spellings changed in this body (615ff6cdd); retail's 496-byte body expands more of the string read than the shared canonical game::loadString call.
OD_ADDRESS(0x5a2400, 0x112)
DC_LOC(201, 29)
int TTimedEvent::Load(TAbstractFile* infile, int saveVersion)
{
    int count;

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

DC_ADDRESS(0x0ebc90, 0x92)
MAC_ADDRESS(0x11ddc8, 0x148)
DC_LOC(232, 27)
int TTownEvent::Read(TAbstractFile* infile, int mapVersion)
{
    unsigned char inBuf[(TOWN_EVENT_BUILDING_SLOTS + 7) / 8];
    int count;
    char padding[kNumTownEventReserved];

    TTimedEvent::Read(infile, mapVersion);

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

VA(0x004fc770, 0xFA)
DC_ADDRESS(0x0ebd24, 0x98)
MAC_ADDRESS(0x11df10, 0xbc)
OD_ADDRESS(0x5a2630, 0x99)
DC_LOC(261, 20)
int NewfullMap::saveTownEventList(TAbstractFile* outfile)
{
    int x;
    int int_buffer;
    int count;
    int err;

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

DC_ADDRESS(0x0ebdbc, 0x7e)
MAC_ADDRESS(0x11dfcc, 0xc0)
DC_LOC(283, 22)
int TTownEvent::Save(TAbstractFile* outfile)
{
    int count;

    TTimedEvent::Save(outfile);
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

VA(0x004fc870, 0x1E4)
DC_ADDRESS(0x0ebe3c, 0xb0)
MAC_ADDRESS(0x11e08c, 0xb0)
OD_ADDRESS(0x5a27a0, 0xee)
DC_LOC(307, 20)
int NewfullMap::loadTownEventList(TAbstractFile* infile, int saveVersion)
{
    int x;
    int int_buffer;
    int count;
    int err;

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    TownEventList.resize(int_buffer);
    for (x = 0; x < TownEventList.size(); ++x) {
        err = TownEventList[x].Load(infile, saveVersion);
        if (err < 0)
            return -1;
    }
    return 0;
}

DC_ADDRESS(0x0ebeec, 0x7e)
MAC_ADDRESS(0x11e13c, 0xc0)
DC_LOC(329, 22)
int TTownEvent::Load(TAbstractFile* infile, int saveVersion)
{
    int count;

    TTimedEvent::Load(infile, saveVersion);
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

DC_ADDRESS(0x0ebf6c, 0x2c)
MAC_ADDRESS(0x11e1fc, 0x20)
DC_LOC(354, 3)
CObject* NewmapCell::TObjectCell::get_object() const
{
    return &gpGame->worldMap.Objects[ObjectIndex];
}

VA_COMPGEN(0x004fca60, 0x3E, IMPLICIT_DTOR, TreasureData)

VA(0x004fcaa0, 0x12F)
DC_ADDRESS(0x0ebf98, 0xfe)
MAC_ADDRESS(0x11e21c, 0x130)
OD_ADDRESS(0x5a2a30, 0xda)
DC_LOC(361, 23)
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

VA(0x004fcbd0, 0x5C)
DC_ADDRESS(0x0ec098, 0x7c)
MAC_ADDRESS(0x11e34c, 0x98)
OD_ADDRESS(0x5a2b40, 0x67)
DC_LOC(387, 15)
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

VA(0x004fcc30, 0x4D)
DC_ADDRESS(0x0ec114, 0xb4)
MAC_ADDRESS(0x11e3e4, 0x70)
DC_LOC(404, 13)
unsigned long NewmapCell::get_map_extraInfo() const
{
    if (type == HERO) {
        const hero* current_hero = gpGame->GetHero(extraInfo);
        return current_hero->get_obscured_extra_info();
    }
    if (type == BOAT) {
        const boat* current_boat = gpGame->GetBoat(extraInfo);
        return current_boat->get_obscured_extra_info();
    }
    return extraInfo;
}

VA(0x004fcc80, 0x65)
DC_ADDRESS(0x0ec1c8, 0x8c)
MAC_ADDRESS(0x11e454, 0xc0)
OD_ADDRESS(0x5a2c80, 0x70)
DC_LOC(420, 14)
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

VA(0x004fccf0, 0xD0)
DC_ADDRESS(0x0ec254, 0xd0)
MAC_ADDRESS(0x11e514, 0xe4)
OD_ADDRESS(0x5a2d60, 0xcc)
DC_LOC(436, 24)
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
        for (long i = 0; i < ObjectCellList.size(); ++i) {
            if (ObjectCellList[i].get_object()->get_type() == TERRAIN_HOLE)
                return false;
        }
    }
    return true;
}

VA(0x004fcdc0, 0x58)
DC_ADDRESS(0x0ec324, 0x8e)
MAC_ADDRESS(0x11e5f8, 0xb4)
DC_LOC(464, 20)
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
VA(0x004fce20, 0x116)
DC_ADDRESS(0x0ec3b4, 0x146)
MAC_ADDRESS(0x11e6ac, 0x14c)
DC_LOC(490, 29)
TAdventureObjectType NewmapCell::get_special_terrain() const
{
    if (type == HERO && is_trigger) {
        const hero* our_hero = gpGame->GetHero(extraInfo);
        if (our_hero->get_obscured_object() == GARRISON
                && our_hero->obscured_is_trigger()
                && objectIndex == GARRISON_ANTI_MAGIC)
            return GARRISON;
    }

    if (type == GARRISON
            && is_trigger
            && objectIndex == GARRISON_ANTI_MAGIC)
        return GARRISON;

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

// Only five of the special terrain objects affect spell mastery.
VA(0x004fcf40, 0x112)
MAC_ADDRESS(0x11e7f8, 0x88)
OD_ADDRESS(0x5a3130, 0x140)
TSpecialTerrainType NewmapCell::get_special_magic_terrain() const
{
    TAdventureObjectType terrain = get_special_terrain();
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

VA(0x004fd060, 0x15C)
DC_ADDRESS(0x0ec4fc, 0x1a8)
MAC_ADDRESS(0x11e880, 0x19c)
OD_ADDRESS(0x5a32c0, 0x16f)
DC_LOC(524, 3)
NewfullMap::NewfullMap()
    : cellData(NULL)
{
}

VA_COMPGEN(0x004fd1c0, 0x18, DEFAULT_CTOR_CLOSURE, CObjectType)

VA(0x004fd1e0, 0x271)
DC_ADDRESS(0x0ec6a4, 0x80)
MAC_ADDRESS(0x11ef58, 0x22c)
OD_ADDRESS(0x5a34c0, 0x17a)
DC_LOC(530, 4)
NewfullMap::~NewfullMap()
{
    Close();

    unsigned int i;

    for (i = 0; i < Sprites.size(); ++i)
        ResourceManager::Dispose(Sprites[i]);
    Sprites.clear();
}

// Init reuses the map's sprites. Only the destructor releases them.
DC_ADDRESS(0x0ec724, 0xe8)
MAC_ADDRESS(0x11f184, 0xa0)
DC_LOC(537, 8)
void NewfullMap::Close()
{
    if (cellData) {
        delete[] cellData;
        cellData = NULL;
    }

    for (unsigned int i = 0; i < m_quests.size(); ++i)
        delete m_quests[i];
    m_quests.clear();
}

VA_COMPGEN(0x004fd460, 0x58, VECTOR_DELETING_DTOR, NewmapCell)

VA_COMPGEN(0x004fd4c0, 0x26, IMPLICIT_DTOR, NewmapCell)

VA(0x004fd4f0, 0x160)
DC_ADDRESS(0x0ec80c, 0xe6)
MAC_ADDRESS(0x11f28c, 0xc8)
DC_LOC(550, 61)
void NewfullMap::Init(int size, bool two_layers)
{
    Size = size;
    HasTwoLevels = two_layers;

    Close();

    int MapExtraSize = Size * Size * ((two_layers != 0) + 1);
    cellData = new NewmapCell[MapExtraSize];

    if (mapExtra)
        delete[] mapExtra;
    mapExtra = new unsigned short[MapExtraSize];
    memset(mapExtra, 0, MapExtraSize * sizeof(*mapExtra));
}

// The map body follows the scenario header and its optional records
// (disabled items, rumours, hero settings) in the scenario file:
//
//   surface layer -> [underground layer] -> object templates
//   -> objects -> timed events
//
// Each layer is Size x Size cells of seven bytes, row by row.
VA(0x004fd690, 0x2B3)
DC_ADDRESS(0x0ec8f4, 0x2a0)
MAC_ADDRESS(0x11f3dc, 0x1f0)
OD_ADDRESS(0x5a3af0, 0x204)
DC_LOC(614, 62)
int NewfullMap::Read(TAbstractFile* infile, int size, bool two_layers,
                     int mapVersion)
{
    int count;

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

    placeObjects();

    update_shipyards();
    return 0;
}

MAC_ADDRESS(0x11f5cc, 0xb0)
int NewfullMap::SaveSeerList(TAbstractFile* outfile)
{
    unsigned int i;
    short listSize = static_cast<short>(SeerHutList.size());
    int count = outfile->write(&listSize, sizeof(listSize));
    if (count < sizeof(listSize))
        return -1;
    for (i = 0; i < SeerHutList.size(); ++i)
        SeerHutList[i].save(outfile);
    return 0;
}

// Register the huts' quests with the map so Close can delete them.
MAC_ADDRESS(0x11f67c, 0x11c)
int NewfullMap::LoadSeerList(TAbstractFile* infile, int saveVersion)
{
    int hutIndex;
    short seerCount;
    int count;

    count = infile->read(&seerCount, sizeof(seerCount));
    if (count < sizeof(seerCount))
        return -1;

    SeerHutList.resize(seerCount);
    for (hutIndex = 0; hutIndex < SeerHutList.size(); ++hutIndex) {
        SeerHutList[hutIndex].load(infile, saveVersion);
        type_quest* quest = SeerHutList[hutIndex].get_quest();
        if (quest)
            m_quests.push_back(quest);
    }
    return 0;
}

MAC_ADDRESS(0x11f798, 0x9c)
void NewfullMap::save_quest_guards(TAbstractFile* outfile)
{
    int i;
    write_ushort(outfile, m_questGuardList.size());
    for (i = 0; i < m_questGuardList.size(); ++i)
        m_questGuardList[i].save(outfile);
}

// Saved games from version 25 onward store quest guards after seer huts.
VA(0x004fd950, 0x268)
MAC_ADDRESS(0x11f834, 0x114)
OD_ADDRESS(0x5a3fe0, 0xac)
void NewfullMap::load_quest_guards(
    TAbstractFile* infile, int saveVersion)
{
    int i;
    int count = read_ushort(infile);
    m_questGuardList.resize(count);
    for (i = 0; i < count; ++i) {
        m_questGuardList[i].load(infile, saveVersion);
        type_quest* quest = m_questGuardList[i].get_quest();
        if (quest)
            m_quests.push_back(quest);
    }
}

VA(0x004fdbc0, 0x371)
DC_ADDRESS(0x0ecb94, 0x264)
MAC_ADDRESS(0x11f948, 0x274)
OD_ADDRESS(0x5a40c0, 0x27a)
DC_LOC(679, 78)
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
VA(0x004fdf40, 0x2D1)
DC_ADDRESS(0x0ecdf8, 0x19e)
MAC_ADDRESS(0x11fbbc, 0x164)
OD_ADDRESS(0x5a43e0, 0x132)
DC_LOC(759, 46)
int NewfullMap::Save(TAbstractFile* outfile, int size, bool two_layers)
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

    count = SaveSeerList(outfile);
    if (count < 0)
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
VA(0x004fe220, 0x26B)
DC_ADDRESS(0x0ecf98, 0x3ea)
MAC_ADDRESS(0x11fd20, 0x394)
DC_LOC(809, 96)
int NewfullMap::readMapLayer(TAbstractFile* infile, int size, int layer)
{
    NewmapCell* c = cell(0, 0, layer);
    int y;
    int x;
    int count;

    for (y = 0; y < size; ++y) {
        for (x = 0; x < size; ++x) {
            char char_buffer;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->GroundSet = static_cast<TTerrainType>(char_buffer) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->GroundIndex = char_buffer;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RiverSet = static_cast<TRiverType>(char_buffer) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RiverIndex = char_buffer;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RoadSet = static_cast<TRoadType>(char_buffer) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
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
VA(0x004fe490, 0x22A)
DC_ADDRESS(0x0ed384, 0x302)
MAC_ADDRESS(0x1200b4, 0x334)
OD_ADDRESS(0x5a4ab0, 0x2fe)
DC_LOC(908, 85)
int NewfullMap::saveMapLayer(TAbstractFile* outfile, int size, int layer)
{
    NewmapCell* c = cell(0, 0, layer);
    int y;
    int x;
    int count;
    char char_buffer;
    int int_buffer;
    unsigned short ushort_buffer;
    short short_buffer;
    unsigned long ulong_buffer;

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
            short_buffer = c->object_type_index;
            count = outfile->write(&short_buffer, sizeof(short_buffer));
            if (count < sizeof(short_buffer))
                return -1;

            ulong_buffer = c->extraInfo;
            count = outfile->write(&ulong_buffer, sizeof(ulong_buffer));
            if (count < sizeof(ulong_buffer))
                return -1;

            int_buffer = c->ObjectCellList.size();
            count = outfile->write(&int_buffer, sizeof(int_buffer));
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

// Saves before version 25 pack seven object types differently. Copy the
// old fields first because the converted fields occupy the same word.
VA(0x004fe6c0, 0x254)
MAC_ADDRESS(0x1203e8, 0x2d8)
OD_ADDRESS(0x5a4e70, 0x4cc)
void convert_extra_info(NewmapCell* cell, int saveVersion)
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
    }
}

VA(0x004fe920, 0x2E5)
DC_ADDRESS(0x0ed688, 0x2fc)
MAC_ADDRESS(0x1206c0, 0x354)
DC_LOC(995, 96)
int NewfullMap::loadMapLayer(TAbstractFile* infile, int size, int layer,
                             int saveVersion)
{
    NewmapCell* c = cell(0, 0, layer);
    int y;
    int x;
    int count;

    for (y = 0; y < size; ++y) {
        for (x = 0; x < size; ++x) {
            char char_buffer;
            int int_buffer;
            unsigned short ushort_buffer;
            short short_buffer;
            unsigned long ulong_buffer;

            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->GroundSet = static_cast<TTerrainType>(char_buffer) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->GroundIndex = char_buffer;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RiverSet = static_cast<TRiverType>(char_buffer) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RiverIndex = char_buffer;
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            c->RoadSet = static_cast<TRoadType>(char_buffer) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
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
            c->objectIndex = short_buffer;
            count = infile->read(&short_buffer, sizeof(short_buffer));
            if (count < sizeof(short_buffer))
                return -1;
            c->object_type_index = short_buffer;

            count = infile->read(&ulong_buffer, sizeof(ulong_buffer));
            if (count < sizeof(ulong_buffer))
                return -1;
            c->extraInfo = ulong_buffer;

            count = infile->read(&int_buffer, sizeof(int_buffer));
            if (count < sizeof(int_buffer))
                return -1;
            c->ObjectCellList.resize(int_buffer);

            for (int x = 0; x < c->ObjectCellList.size(); ++x) {
                count = infile->read(&c->ObjectCellList[x],
                                     sizeof(c->ObjectCellList[x]));
                if (count < sizeof(c->ObjectCellList[x]))
                    return -1;
            }

            convert_extra_info(c, saveVersion);
            ++c;
        }
    }
    return size * size;
}

DC_ADDRESS(0x0ed984, 0x98)
MAC_ADDRESS(0x120a14, 0x84)
DC_LOC(1095, 10)
int NewfullMap::readBoatData(TAbstractFile* infile, CObject* boatObject)
{
    int x;
    int y;
    signed char boatType = static_cast<signed char>(
        ObjectTypes[boatObject->TypeID].Extra);
    boatObject->FindTrigger(x, y);
    boatObject->extraInfo = gpGame->CreateBoat(
        x, y, boatObject->z, NO_PLAYER, true, boatType);
    return 0;
}

VA(0x004fec10, 0x1D)
DC_ADDRESS(0x0eda1c, 0x2e)
MAC_ADDRESS(0x120a98, 0x20)
OD_ADDRESS(0x5a5950, 0x2e)
DC_LOC(1110, 3)
CObjectType* CObject::get_object_type_ptr() const
{
    return &gpGame->worldMap.ObjectTypes[TypeID];
}

DC_ADDRESS(0x0eda4c, 0x6c)
MAC_ADDRESS(0x120ab8, 0x80)
DC_LOC(1119, 7)
type_point CObject::get_trigger() const
{
    int result_x;
    int result_y;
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
VA(0x004fec30, 0x106)
DC_ADDRESS(0x0edab8, 0x140)
MAC_ADDRESS(0x120b38, 0x114)
OD_ADDRESS(0x5a59f0, 0x129)
DC_LOC(1131, 28)
void CObject::FindTrigger(int& result_x, int& result_y) const
{
    result_x = -1;
    result_y = -1;

    CObjectType* ObjType = &gpGame->worldMap.ObjectTypes[TypeID];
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

VA(0x004fed40, 0x102)
DC_ADDRESS(0x0edbf8, 0x11a)
MAC_ADDRESS(0x120c4c, 0x148)
DC_LOC(1162, 34)
int NewfullMap::readGeneratorData(
    TAbstractFile* infile, CObject* generatorObject)
{
    int count;
    int x;
    int y;
    generator tempGenerator;
    char owner;
    char padding[kNumFlaggableObjectReserved];

    if (infile->read(&owner, 1) != 1)
        return -1;
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    tempGenerator.genType =
        static_cast<char>(ObjectTypes[generatorObject->TypeID].Extra);
    tempGenerator.genClass =
        static_cast<char>(ObjectTypes[generatorObject->TypeID].Type);

    generatorObject->FindTrigger(x, y);
    tempGenerator.mapX = static_cast<unsigned char>(x);
    tempGenerator.mapY = static_cast<unsigned char>(y);
    tempGenerator.mapZ = generatorObject->z;
    tempGenerator.Initialize(owner);

    gpGame->generatorPool.push_back(tempGenerator);
    generatorObject->extraInfo = gpGame->generatorPool.size() - 1;
    return 0;
}

DC_ADDRESS(0x0edd14, 0xd2)
MAC_ADDRESS(0x120d94, 0xdc)
DC_LOC(1199, 23)
int NewfullMap::readHolyGrailData(TAbstractFile* infile, CObject* grailObject)
{
    int count;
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

DC_ADDRESS(0x0edde8, 0x70)
MAC_ADDRESS(0x120e70, 0xa4)
DC_LOC(1224, 20)
int NewfullMap::readShrineData(TAbstractFile* infile, CObject* shrineObject)
{
    int count;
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

VA(0x004fee50, 0xBC)
DC_ADDRESS(0x0ede58, 0x128)
MAC_ADDRESS(0x120f14, 0x180)
DC_LOC(1246, 44)
int NewfullMap::readTreasureData(TAbstractFile* infile, TreasureData* treasure)
{
    int count;
    short short_buffer;
    char char_buffer;
    int x;
    char padding[kNumTreasureReserved];

    count = NewSMapHeader::readString(infile, treasure->Message);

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

DC_ADDRESS(0x0edf80, 0xa0)
MAC_ADDRESS(0x121094, 0xc4)
DC_LOC(1293, 20)
int NewfullMap::saveTreasureList(TAbstractFile* outfile)
{
    int x;
    short short_buffer = static_cast<short>(CustomTreasureList.size());
    int count = outfile->write(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;
    for (x = 0; x < CustomTreasureList.size(); ++x) {
        int err = saveTreasureData(outfile, CustomTreasureList[x]);
        if (err < 0)
            return -1;
    }
    return 0;
}

VA(0x004fef10, 0x4D)
DC_ADDRESS(0x0ee020, 0x70)
MAC_ADDRESS(0x121158, 0x90)
DC_LOC(1316, 19)
int NewfullMap::saveTreasureData(TAbstractFile* outfile, TreasureData& thisTreasure)
{
    int count;
    char char_buffer;

    count = game::saveString(outfile, thisTreasure.Message);

    char_buffer = thisTreasure.HasCustomGuardians;
    count = outfile->write(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    if (thisTreasure.HasCustomGuardians)
        thisTreasure.Guardians.save(outfile);
    return 0;
}

VA(0x004fef60, 0x1BD)
DC_ADDRESS(0x0ee090, 0x9c)
MAC_ADDRESS(0x1211e8, 0xc4)
DC_LOC(1338, 21)
int NewfullMap::loadTreasureList(TAbstractFile* infile)
{
    int x;
    short short_buffer;
    int count;
    int err;

    count = infile->read(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;

    CustomTreasureList.resize(short_buffer);
    for (x = 0; x < CustomTreasureList.size(); ++x) {
        err = loadTreasureData(infile, CustomTreasureList[x]);
        if (err < 0)
            return -1;
    }
    return 0;
}

DC_ADDRESS(0x0ee12c, 0x76)
MAC_ADDRESS(0x1212ac, 0xa0)
DC_LOC(1362, 19)
int NewfullMap::loadTreasureData(TAbstractFile* infile, TreasureData& thisTreasure)
{
    int count;
    char char_buffer;

    count = game::loadString(infile, thisTreasure.Message);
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
static const int MAX_CUSTOM_OBJECTS_PER_LIST = 4000;

VA(0x004ff120, 0x1C9)
DC_ADDRESS(0x0ee1a4, 0x13a)
MAC_ADDRESS(0x12134c, 0x118)
OD_ADDRESS(0x5a6320, 0x12d)
DC_LOC(1385, 33)
int NewfullMap::readArtifactData(TAbstractFile* infile, CObject* artifactObject)
{
    int count;
    char char_buffer;
    int ListSize = CustomTreasureList.size();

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

VA(0x004ff2f0, 0x1D8)
DC_ADDRESS(0x0ee2e0, 0x130)
MAC_ADDRESS(0x1214bc, 0x168)
OD_ADDRESS(0x5a64a0, 0x168)
DC_LOC(1421, 47)
int NewfullMap::readSpellScrollData(TAbstractFile* infile, CObject* scrollObject)
{
    int count;
    char char_buffer;
    int ListSize = CustomTreasureList.size();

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

VA(0x004ff4d0, 0x1DA)
DC_ADDRESS(0x0ee410, 0x15a)
MAC_ADDRESS(0x121624, 0x17c)
OD_ADDRESS(0x5a6670, 0x16a)
DC_LOC(1470, 48)
int NewfullMap::readResourceData(TAbstractFile* infile, CObject* resourceObject)
{
    int count;
    int int_buffer;
    char char_buffer;
    int ListSize = CustomTreasureList.size();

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
MAC_ADDRESS(0x1217a0, 0x6c)
static TCreatureType readMapCreatureId(TAbstractFile* infile, int mapVersion)
{
    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA)
        return static_cast<TCreatureType>(read_char(infile));
    return static_cast<TCreatureType>(read_short(infile));
}

MAC_ADDRESS(0x12180c, 0x6c)
static TCreatureType readSavedCreatureId(TAbstractFile* infile, int saveVersion)
{
    if (saveVersion < SAVE_FORMAT_FIRST_AB)
        return static_cast<TCreatureType>(read_char(infile));
    return static_cast<TCreatureType>(read_short(infile));
}

// Artifact IDs follow the map header. Creature IDs follow the version
// supplied by the caller.
VA(0x004ff6b0, 0x535)
DC_ADDRESS(0x0ee56c, 0x4f2)
MAC_ADDRESS(0x121878, 0x570)
DC_LOC(1524, 181)
int NewfullMap::readBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                             int mapVersion)
{
    int count;
    int int_buffer;
    short short_buffer;
    char char_buffer;
    int x;
    long number;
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
VA(0x004ffbf0, 0x1F5)
DC_ADDRESS(0x0eea60, 0xdc)
MAC_ADDRESS(0x121de8, 0x180)
DC_LOC(1708, 18)
int NewfullMap::readBlackBoxData(TAbstractFile* infile, CObject* blackboxObject,
                                 int mapVersion)
{
    int ListSize = BlackBoxList.size();

    blackboxObject->extraInfo = 0;

    BlackBoxData thisBox;
    if (readBlackBox(infile, thisBox, mapVersion) != 0)
        return -1;

    if (ListSize < MAX_EVENTS_ON_MAP + MAX_BLACK_BOXES_ON_MAP) {
        BlackBoxList.push_back(thisBox);
        blackboxObject->black_box_info.index = ListSize;
    }
    return 0;
}

DC_ADDRESS(0x0eeb3c, 0xa0)
MAC_ADDRESS(0x1220f8, 0xc4)
DC_LOC(1729, 20)
int NewfullMap::saveBlackBoxList(TAbstractFile* outfile)
{
    int x;
    short short_buffer;
    int count;
    int err;

    short_buffer = static_cast<short>(BlackBoxList.size());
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

VA_COMPGEN(0x004ffdf0, 0xB0, IMPLICIT_DTOR, BlackBoxData)

VA(0x004ffea0, 0x35A)
DC_ADDRESS(0x0eebdc, 0x4c2)
MAC_ADDRESS(0x1221bc, 0x4b0)
DC_LOC(1751, 137)
int NewfullMap::saveBlackBox(TAbstractFile* outfile, BlackBoxData& thisBox)
{
    int count;
    int int_buffer;
    short short_buffer;
    char char_buffer;
    int x;
    long number;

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

VA(0x00500200, 0x222)
DC_ADDRESS(0x0ef0a0, 0xb8)
MAC_ADDRESS(0x12266c, 0xb4)
DC_LOC(1891, 21)
int NewfullMap::loadBlackBoxList(TAbstractFile* infile, int saveVersion)
{
    int x;
    short short_buffer;
    int count;
    int err;

    count = infile->read(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;

    BlackBoxList.resize(short_buffer);
    for (x = 0; x < BlackBoxList.size(); ++x) {
        err = loadBlackBox(infile, BlackBoxList[x], saveVersion);
        if (err < 0)
            return -1;
    }
    return 0;
}

// Saved artifacts have unsigned byte IDs. The other lists read signed
// bytes, including their counts. Creature IDs widen in save version 25.
VA(0x00500430, 0x478)
DC_ADDRESS(0x0ef158, 0x484)
MAC_ADDRESS(0x122720, 0x49c)
OD_ADDRESS(0x5a7890, 0x43e)
DC_LOC(1914, 156)
int NewfullMap::loadBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                             int saveVersion)
{
    int count;
    int int_buffer;
    short short_buffer;
    char char_buffer;
    int x;
    long number;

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

VA(0x005008b0, 0x27A)
DC_ADDRESS(0x0ef5dc, 0x1ea)
MAC_ADDRESS(0x122bbc, 0x3b0)
DC_LOC(2073, 48)
int NewfullMap::readEventData(TAbstractFile* infile, CObject* eventObject,
                              int mapVersion)
{
    int count;
    char char_buffer;
    int ListSize = BlackBoxList.size();

    eventObject->extraInfo = 0;

    BlackBoxData thisBox;
    if (readBlackBox(infile, thisBox, mapVersion) != 0)
        return -1;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    eventObject->event_info.allow_player =
        static_cast<unsigned char>(char_buffer);

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    eventObject->event_info.allow_computer = char_buffer;

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    eventObject->event_info.cancel_after_visit = char_buffer;

    if (ListSize < MAX_EVENTS_ON_MAP + MAX_BLACK_BOXES_ON_MAP) {
        BlackBoxList.push_back(thisBox);
        eventObject->event_info.index = ListSize;
    }

    char padding[kNumEventReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// Draw a primary skill directly. For a secondary skill or spell, build
// the choices allowed on this map before drawing one.
VA(0x00500b30, 0x2AE)
DC_ADDRESS(0x0efbb8, 0x26e)
MAC_ADDRESS(0x122f6c, 0x318)
DC_LOC(2300, 80)
int NewfullMap::readScholarData(TAbstractFile* infile, CObject* scholarObject)
{
    int count;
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

    // Dreamcast mapcell.cpp:2333 calls ExtraInfoUnion::GetScholarAward.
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
VA(0x00500de0, 0x239)
MAC_ADDRESS(0x1232e8, 0x264)
OD_ADDRESS(0x5a8530, 0x27c)
void NewfullMap::update_shipyards()
{
    // Try the water beside the shipyard, then below it and finally above.
    // Numbers give the search order around the three tiles. @ is the trigger.
    //
    //       8  10  12  11   9
    //       1   #   @   #   2
    //       3   5   7   6   4
    DATA(0x0067faa8)
    static POINT legal_cells[] = {
        { -2,  0 }, {  2,  0 }, { -2,  1 }, {  2,  1 },
        { -1,  1 }, {  1,  1 }, {  0,  1 }, { -2, -1 },
        {  2, -1 }, { -1, -1 }, {  1, -1 }, {  0, -1 }
    };

    const int siteCount = sizeof(legal_cells) / sizeof(legal_cells[0]);
    int checkX;
    int checkY;
    int z;
    int cellX;
    int x;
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
                    // Dead in retail (never read; SoD 3.1 /Od 0x5a8530, unconfirmed in Complete):
                    // The water test reads GroundSet again.
                    TTerrainType terrain = static_cast<TTerrainType>(cell->GroundSet);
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
DC_ADDRESS(0x0efe28, 0x1c2)
MAC_ADDRESS(0x12354c, 0xa4)
DC_LOC(2383, 59)
int NewfullMap::readShipyardData(TAbstractFile* infile, CObject* shipyardObject)
{
    int count;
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

VA(0x00501020, 0x110)
DC_ADDRESS(0x0effec, 0x150)
MAC_ADDRESS(0x1235f0, 0x154)
DC_LOC(2445, 41)
int NewfullMap::readMineData(TAbstractFile* infile, CObject* mineObject)
{
    int count;
    char char_buffer;
    int x;
    int y;
    mine tempMine;
    char padding[kNumFlaggableObjectReserved];

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempMine.playerOwner = char_buffer;
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    if (ObjectTypes[mineObject->TypeID].Type != LIGHTHOUSE)
        tempMine.type = static_cast<char>(ObjectTypes[mineObject->TypeID].Extra);
    else
        tempMine.type = mine::MINE_TYPE_LIGHTHOUSE;

    mineObject->FindTrigger(x, y);
    tempMine.mapX = static_cast<unsigned char>(x);
    tempMine.mapY = static_cast<unsigned char>(y);
    tempMine.mapZ = mineObject->z;

    gpGame->minePool.push_back(tempMine);
    mineObject->extraInfo = gpGame->minePool.size() - 1;
    return 0;
}

VA(0x00501130, 0x132)
DC_ADDRESS(0x0f013c, 0x168)
MAC_ADDRESS(0x123744, 0x2e0)
DC_LOC(2489, 60)
int NewfullMap::readAbandonedMineData(TAbstractFile* infile,
                                      CObject* mineObject)
{
    int count;
    int x;
    int y;
    mine tempMine;
    unsigned char uchar_buffer;
    int numChoices;
    int choice;
    int i;
    char padding[kNumAbandonedMineReserved];

    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;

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
    tempMine.mapX = static_cast<unsigned char>(x);
    tempMine.mapY = static_cast<unsigned char>(y);
    tempMine.mapZ = mineObject->z;
    tempMine.is_abandoned = 1;

    gpGame->minePool.push_back(tempMine);
    mineObject->extraInfo = gpGame->minePool.size() - 1;
    return 0;
}

VA(0x00501270, 0x138)
DC_ADDRESS(0x0f02a4, 0xec)
MAC_ADDRESS(0x123a24, 0xec)
DC_LOC(2552, 22)
int NewfullMap::readSignData(TAbstractFile* infile, CObject* signObject)
{
    int count;
    Sign tempSign;
    char padding[kNumSignReserved];

    count = NewSMapHeader::readString(infile, tempSign.signText);
    if (count > 0)
        tempSign.hasText = 1;

    gpGame->signPool.push_back(tempSign);
    signObject->extraInfo = gpGame->signPool.size() - 1;

    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// Read the monster disposition as a signed byte.
//
// Evidence: Complete 0x501493 and Chinese SoD 0x5a8de1 sign-extend
// the grade. Dreamcast reads it as an unsigned byte.
VA(0x005013b0, 0x3DC)
DC_ADDRESS(0x0f0390, 0x358)
MAC_ADDRESS(0x123b10, 0x3dc)  // MAC_ABSTRACTION_FROM(tokens1:e0d3baad5b6f,42.5703): Shared little-endian readers test the byte count before swapping. Mac swaps first.
DC_LOC(2579, 114)
int NewfullMap::readMonsterData(TAbstractFile* infile, CObject* monsterObject)
{
    int count;
    int int_buffer;
    short short_buffer;
    char char_buffer;
    int x;
    // Retail bug: an unknown grade leaves disposition uninitialized.
    //
    // Complete 0x5014de reuses the grade byte. Chinese SoD 0x5a8e35
    // reads a separate stack slot.
    char disposition;
    int ListSize = CustomMonsterList.size();

    monsterObject->extraInfo = 0;

    int identifier;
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

DC_ADDRESS(0x0f06e8, 0xa0)
MAC_ADDRESS(0x123f44, 0xc4)
DC_LOC(2695, 20)
int NewfullMap::saveMonsterList(TAbstractFile* outfile)
{
    int x;
    short short_buffer;
    int count;
    int err;

    short_buffer = static_cast<short>(CustomMonsterList.size());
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

VA(0x00501790, 0x1E3)
DC_ADDRESS(0x0f0788, 0x9c)
MAC_ADDRESS(0x124008, 0xc4)
DC_LOC(2717, 21)
int NewfullMap::loadMonsterList(TAbstractFile* infile)
{
    int x;
    short short_buffer;
    int count;
    int err;

    count = infile->read(&short_buffer, sizeof(short_buffer));
    if (count < sizeof(short_buffer))
        return -1;

    CustomMonsterList.resize(short_buffer);
    for (x = 0; x < CustomMonsterList.size(); ++x) {
        err = loadMonsterData(infile, CustomMonsterList[x]);
        if (err < 0)
            return -1;
    }
    return 0;
}

VA(0x00501980, 0x6B)
DC_ADDRESS(0x0f0824, 0x92)
MAC_ADDRESS(0x1240cc, 0xd8)
DC_LOC(2740, 26)
int NewfullMap::saveMonsterData(TAbstractFile* outfile, MonsterData& thisMonster)
{
    int count;
    int int_buffer;
    char char_buffer;
    int x;

    game::saveString(outfile, thisMonster.Message);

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

DC_ADDRESS(0x0f08b8, 0x94)
MAC_ADDRESS(0x1241a4, 0xd4)
DC_LOC(2768, 28)
int NewfullMap::loadMonsterData(TAbstractFile* infile, MonsterData& thisMonster)
{
    int count;
    int int_buffer;
    int x;

    game::loadString(infile, thisMonster.Message);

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
VA(0x005019f0, 0x7CC)
DC_ADDRESS(0x0f094c, 0x4a8)
MAC_ADDRESS(0x124278, 0x700)
OD_ADDRESS(0x5a9540, 0x7b4)
DC_LOC(2798, 150)
int NewfullMap::readTownData(TAbstractFile* infile, CObject* townObject,
                             int mapVersion)
{
    int count;
    int int_buffer;
    short short_buffer;
    char char_buffer;
    TownExtra tempTown;
    int x;
    unsigned char inBuf[(TOWN_EVENT_BUILDING_SLOTS + 7) / 8];
    unsigned char spellBuf[(kNumSpells + 7) / 8];
    int numTownEvents;

    townObject->extraInfo = gpGame->townExtraPool.size();
    tempTown.townType = ObjectTypes[townObject->TypeID].Extra;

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
    if (count < sizeof(int_buffer)) {
        return -1;
    }
    numTownEvents = int_buffer;
    for (x = 0; x < numTownEvents; ++x) {
        TTownEvent thisEvent;
        thisEvent.Read(infile, mapVersion);
        thisEvent.TownNum = gpGame->townExtraPool.size();
        TownEventList.push_back(thisEvent);
    }

    char alignmentPlayer = NO_PLAYER;
    if (mapVersion >= MAP_FORMAT_SHADOW_OF_DEATH)
        alignmentPlayer = read_char(infile);

    if (ObjectTypes[townObject->TypeID].Type == RANDOM_TOWN) {
        if (alignmentPlayer == NO_PLAYER
            || (!gpGame->sMapHeader.PlayerSlotAttributes[alignmentPlayer].CanBeHuman
                && !gpGame->sMapHeader.PlayerSlotAttributes[alignmentPlayer]
                        .CanBeComputer)) {
            if (tempTown.playerOwner == NO_PLAYER) {
                // Include Conflux when the installation and scenario both allow it.
                int legalAlignments = (1 << kNumRoETownTypes) - 1;
                if ((g_installedGameContext == GAME_CONTEXT_AB
                     || g_installedGameContext == GAME_CONTEXT_COMPLETE)
                    && gpGame->iGameType >= GAME_TYPE_AB)
                    legalAlignments = ALL_TOWN_TYPES_MASK;
                tempTown.townType = pick_alignment(legalAlignments, false);
            } else {
                tempTown.townType = gpGame->sSetup.alignment[tempTown.playerOwner];
            }
        } else {
            tempTown.townType = gpGame->sSetup.alignment[alignmentPlayer];
        }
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
VA(0x005021c0, 0x835)
DC_ADDRESS(0x0f0df4, 0x726)
MAC_ADDRESS(0x124a84, 0x998)
DC_LOC(2951, 275)
int NewfullMap::readHeroData(TAbstractFile* infile, CObject* heroObject,
                             int mapVersion)
{
    int count;
    char tempText[100] = { 0 };
    int x;
    bool customName;
    bool customExperience;
    int experience;
    char Owner = NO_PLAYER;
    THeroID HeroID = eHeroNone;
    // Defeat-hero quests refer to this map identifier.
    int identifier;
    bool isRandomHero;
    HeroExtra* hero_data;

    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA)
        identifier = 0;
    else
        identifier = read_ulong(infile);

    Owner = read_char(infile);

    HeroID = read_hero_id(infile, mapVersion);
    isRandomHero = false;
    if (HeroID == eHeroNone)
        isRandomHero = true;

    customName = read_char(infile) != 0;
    if (customName) {
        count = read_long(infile);
        infile->read(tempText, count);
        tempText[count] = 0;
    }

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

    if (HeroID == eHeroNone) {
        if (playerHeroFaces[Owner] != eHeroNone) {
            HeroID = playerHeroFaces[Owner];
            playerHeroFaces[Owner] = eHeroNone;
        } else {
            HeroID = gpGame->GetStartingHeroId(gpGame->sSetup.alignment[Owner],
                Owner, experience);
        }
    }
    // Retail bug: a prison has owner -1. This reads the four bytes before
    // startingHero and would write the prisoner's ID there if they were
    // all 0xff. They hold other settings that are never all 0xff, so
    // nothing is written.
    //
    // Evidence: type_hero::write emits 0xff at 0x533d15. The sign extension
    // at 0x50235c and store at 0x502372 precede the prison test at 0x502963.
    if (gpGame->sSetup.startingHero[Owner] == eHeroNone)
        gpGame->sSetup.startingHero[Owner] = HeroID;

    hero_data = &gpGame->heroExtraPool[HeroID];
    hero_data->m_mapIdentifier = identifier;
    hero_data->Owner = Owner;
    hero_data->id = HeroID;
    heroObject->extraInfo = HeroID;

    if (customName) {
        hero_data->bCustomName = true;
        strcpy(hero_data->Name, tempText);
    }

    if (customExperience) {
        hero_data->m_customExperience = true;
        hero_data->Experience = experience;
    }

    // A random hero uses the map's portrait only in a campaign.
    if (read_char(infile)) {
        unsigned char portrait = read_uchar(infile);
        if (!isRandomHero || gbInCampaign) {
            hero_data->bCustomPortraitNumber = true;
            hero_data->PortraitNumber = portrait;
        }
    }

    if (read_char(infile)) {
        hero_data->bCustomSecondarySkills = true;
        hero_data->NumSecondarySkills = read_long(infile);
        for (x = 0; x < hero_data->NumSecondarySkills; ++x) {
            hero_data->secondarySkill[x] = read_char(infile);
            hero_data->secondarySkillLevel[x] = read_char(infile);
        }
    }

    if (read_char(infile)) {
        hero_data->bCustomArmies = true;
        for (x = 0; x < armyGroup::ARMY_GROUP_SLOT_COUNT; ++x) {
            hero_data->armies[x] =
                readMapCreatureId(infile, mapVersion);
            hero_data->numTroops[x] = read_short(infile);
        }
    }

    hero_data->GroupFormation = read_char(infile) != 0;

    if (read_char(infile)) {
        hero_data->bCustomArtifacts = true;

        // Shadow of Death appends the fifth miscellaneous slot.
        int numSlots = gpGame->sMapHeader.iVersion == MAP_FORMAT_SHADOW_OF_DEATH
            ? kNumArtifactSlots : kNumRoEArtifactSlots;
        for (x = 0; x < numSlots; ++x) {
            if (gpGame->sMapHeader.iVersion
                == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
                hero_data->artifacts[x].type =
                    static_cast<TArtifact>(read_char(infile));
            } else {
                hero_data->artifacts[x].type = static_cast<TArtifact>(read_short(infile));
            }
        }

        hero_data->numInBackpack = read_short(infile);
        for (x = 0; x < hero_data->numInBackpack; ++x) {
            if (gpGame->sMapHeader.iVersion
                == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
                hero_data->backpack[x].type =
                    static_cast<TArtifact>(read_char(infile));
            } else {
                hero_data->backpack[x].type = static_cast<TArtifact>(read_short(infile));
            }
        }

        // Always replace the fourth war machine from the map with a catapult.
        hero_data->artifacts[eArtifactSlotWarMachine4] = eArtifactCatapult;
    }

    hero_data->PatrolRadius = read_char(infile);

    if (gpGame->sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        if (read_char(infile)) {
            hero_data->m_hasCustomBiography = true;
            hero_data->m_biography = read_string32(infile);
        }

        int sex = read_char(infile);
        if (sex != MAP_HERO_DEFAULT_SEX)
            hero_data->m_sex = sex;

        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_ARMAGEDDONS_BLADE) {
            int spell = read_char(infile);
            if (spell != MAP_HERO_DEFAULT_SPELL) {
                hero_data->m_customSpells = true;
                hero_data->m_spells = std::bitset<kNumSpells>();
                // SoD 3.1 (replaced in Complete): -1 meant no spell, but using it
                // as a bit index threw out_of_range. English SoD 3.2 and Complete
                // skip the store, leaving the spell set empty.
                if (spell != eSpellNone)
                    hero_data->m_spells.set(spell);
            }
        } else {
            if (read_char(infile)) {
                hero_data->m_customSpells = true;
                unsigned char spellMask[(kNumSpells + 7) / 8];
                infile->read(spellMask, sizeof(spellMask));
                for (int spell = 0; spell < kNumSpells; ++spell) {
                    hero_data->m_spells[spell] =
                        (spellMask[spell / 8] & (1 << (spell % 8))) != 0;
                }
            }

            if (read_char(infile)) {
                hero_data->m_customPrimarySkills = true;
                for (int skill = 0; skill < kNumPrimarySkills; ++skill) {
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
        gpGame->heroAllocInfo[HeroID] = Owner;

    hero_data->location = heroObject->get_trigger();
    return 0;
}

VA(0x00502a00, 0x151)
DC_ADDRESS(0x0f151c, 0x1ac)
MAC_ADDRESS(0x12541c, 0x1d4)
DC_LOC(3229, 58)
int NewfullMap::readGarrisonData(TAbstractFile* infile, CObject* garrisonObject,
                                 int mapVersion)
{
    int count;
    short short_buffer;
    char char_buffer;
    int x;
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

    int tx;
    int ty;
    garrisonObject->FindTrigger(tx, ty);
    tempGarrison.mapX = static_cast<unsigned char>(tx);
    tempGarrison.mapY = static_cast<unsigned char>(ty);
    tempGarrison.mapZ = garrisonObject->z;

    gpGame->garrisonPool.push_back(tempGarrison);
    garrisonObject->extraInfo = gpGame->garrisonPool.size() - 1;

    char padding2[kNumGarrisonReserved];
    count = infile->read(padding2, sizeof(padding2));
    if (count < sizeof(padding2))
        return -1;
    return 0;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5aac80, unconfirmed in Complete):
// Map readers use NewSMapHeader::readString. This helper leaks its buffer.
OD_ADDRESS(0x5aac80, 0x9a)
std::string read_string(TAbstractFile* infile)
{
    int length = read_long(infile);
    if (length <= 0)
        return std::string("");
    char* buffer = new char[length + 1];
    infile->read(buffer, length);
    buffer[length] = 0;
    return std::string(buffer);
}

DC_ADDRESS(0x0ef7c8, 0x3f0)
MAC_ADDRESS(0x1255f0, 0xe8)
DC_LOC(2124, 173)
int NewfullMap::readSeerData(TAbstractFile* infile, CObject* seerObject)
{
    TSeerHut SeerData;
    SeerData.read_definition(infile);
    SeerHutList.push_back(SeerData);
    seerObject->extraInfo = SeerHutList.size() - 1;
    if (SeerData.get_quest())
        m_quests.push_back(SeerData.get_quest());
    return 0;
}

MAC_ADDRESS(0x1256d8, 0xe4)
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
MAC_ADDRESS(0x1257bc, 0x74)
static void readWitchHutData(TAbstractFile* infile, CObject* tempObject)
{
    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        tempObject->extraInfo = 0xefbf;
    } else {
        tempObject->extraInfo = read_ulong(infile);
    }
}

MAC_ADDRESS(0x125830, 0x134)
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

MAC_ADDRESS(0x125964, 0x110)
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

    dwelling.m_minLevel = static_cast<signed char>(
        ObjectTypes[object->TypeID].Extra);
    dwelling.m_maxLevel = dwelling.m_minLevel;

    dwelling.m_object = object;
    m_randomDwellings.push_back(dwelling);
}

MAC_ADDRESS(0x125a74, 0x104)
void NewfullMap::read_randomly_leveled_generator(TAbstractFile* infile,
                                                CObject* object)
{
    type_random_generator dwelling;

    dwelling.m_owner = read_char(infile);

    char padding[kNumFlaggableObjectReserved];
    infile->read(padding, sizeof(padding));

    dwelling.m_factionMask = static_cast<short>(
        1 << ObjectTypes[object->TypeID].Extra);
    dwelling.m_linkedTownIdentifier = 0;

    dwelling.m_minLevel = read_char(infile);
    dwelling.m_maxLevel = read_char(infile);

    dwelling.m_object = object;
    m_randomDwellings.push_back(dwelling);
}

// A random dwelling can take its faction from a town read later in the map.
// Resolve the links after reading all objects.
VA(0x00502b60, 0x29B)
MAC_ADDRESS(0x125b78, 0x280)
void NewfullMap::update_random_generators()
{
    int i;
    int x;
    int y;
    int generatorType;
    generator newGenerator;
    int townIndex;
    TCreatureType creature;
    int level;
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
            alignment = TTownType(gpGame->townExtraPool[townIndex].townType);
        } else {
            alignment = pick_alignment(dwelling->m_factionMask, false);
        }

        level = Random(dwelling->m_minLevel, dwelling->m_maxLevel);
        creature = gDwellingType[alignment][level];

        if (creature == eCreatureStoneGolem) {
            setObjectType(dwelling->m_object, CREATURE_GENERATOR_4,
                          CREATURE_GENERATOR_4_GOLEM_FACTORY, -1);
            newGenerator.genClass = CREATURE_GENERATOR_4;
            generatorType = CREATURE_GENERATOR_4_GOLEM_FACTORY;
        } else {
            generatorType = CREATURE_GENERATOR_1_TYPE_COUNT;
            newGenerator.genClass = CREATURE_GENERATOR_1;
            while (generatorType--) {
                if (gCreatureGenerator1Types[generatorType] == creature)
                    break;
            }
            if (generatorType < 0)
                continue;
            setObjectType(dwelling->m_object, CREATURE_GENERATOR_1,
                          generatorType, -1);
        }

        objectType = dwelling->m_object->get_object_type_ptr();
        for (x = 0; x < objectType->Width; ++x) {
            if (!objectType->PassableMask[CObjectType::_getBitPos(x, 0)]
                || objectType->TriggerMask[CObjectType::_getBitPos(x, 0)])
                break;
        }
        dwelling->m_object->x += x;

        dwelling->m_object->FindTrigger(x, y);
        newGenerator.genType = static_cast<char>(generatorType);
        newGenerator.mapX = static_cast<unsigned char>(x);
        newGenerator.mapY = static_cast<unsigned char>(y);
        newGenerator.mapZ = dwelling->m_object->z;
        newGenerator.Initialize(dwelling->m_owner);

        gpGame->generatorPool.push_back(newGenerator);
        dwelling->m_object->extraInfo = gpGame->generatorPool.size() - 1;
    }
}

MAC_ADDRESS(0x125df8, 0xc4)
void NewfullMap::read_hero_placeholder(TAbstractFile* infile, CObject* tempObject)
{
    t_hero_placeholder placeholder;
    placeholder.m_object = tempObject;

    placeholder.m_owner = read_char(infile);

    placeholder.m_heroId = static_cast<THeroID>(read_uchar(infile));
    if (placeholder.m_heroId
            == t_hero_placeholder::HERO_ID_BY_POWER_RATING) {
        placeholder.m_heroId = eHeroNone;
        placeholder.m_powerRating = read_uchar(infile);
    }

    m_heroPlaceholders.push_back(placeholder);
}

// Retail bug: only a short header read reports failure. The dispatcher
// ignores failures while reading each object's data.
VA(0x00502e00, 0x832)
DC_ADDRESS(0x0f16c8, 0x454)
MAC_ADDRESS(0x125ebc, 0x3ac)
OD_ADDRESS(0x5ab4f0, 0x49c)
DC_LOC(3290, 150)
int NewfullMap::readObject(TAbstractFile* infile, CObject& tempObject,
                           int mapVersion)
{
    int count;
    int int_buffer;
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
    if (count < sizeof(int_buffer))
        return -1;
    tempObject.TypeID = static_cast<unsigned short>(int_buffer);

    char padding[kNumObjectReserved];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    switch (ObjectTypes[tempObject.TypeID].Type) {
    case ARTIFACT:
    case RANDOM_ARTIFACT:
    case RANDOM_ARTIFACT_1:
    case RANDOM_ARTIFACT_2:
    case RANDOM_ARTIFACT_3:
    case RANDOM_ARTIFACT_4:
        readArtifactData(infile, &tempObject);
        break;

    case HERO:
    case PRISON:
    case RANDOM_HERO:
        readHeroData(infile, &tempObject, mapVersion);
        break;

    case BOAT:
        readBoatData(infile, &tempObject);
        break;

    case RANDOM_TOWN:
    case TOWN:
        readTownData(infile, &tempObject, mapVersion);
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
        readMonsterData(infile, &tempObject);
        break;

    case EVENT:
        readEventData(infile, &tempObject, mapVersion);
        break;

    case HERO_PLACEHOLDER:
        read_hero_placeholder(infile, &tempObject);
        break;

    case SPELL_SCROLL:
        readSpellScrollData(infile, &tempObject);
        break;

    case SHIPYARD:
        readShipyardData(infile, &tempObject);
        break;

    case RANDOM_RESOURCE:
    case RESOURCE:
        readResourceData(infile, &tempObject);
        break;

    case HOLY_GRAIL:
        readHolyGrailData(infile, &tempObject);
        break;

    case BLACK_BOX:
        readBlackBoxData(infile, &tempObject, mapVersion);
        break;

    case SCHOLAR:
        readScholarData(infile, &tempObject);
        break;

    case SEER:
        readSeerData(infile, &tempObject);
        break;

    case SHRINE1:
    case SHRINE2:
    case SHRINE3:
        readShrineData(infile, &tempObject);
        break;

    case OCEAN_BOTTLE:
    case SIGN:
        readSignData(infile, &tempObject);
        break;

    case MINE:
        if (ObjectTypes[tempObject.TypeID].Extra == NUM_RESOURCES)
            readAbandonedMineData(infile, &tempObject);
        else
            readMineData(infile, &tempObject);
        break;

    case LIGHTHOUSE:
        readMineData(infile, &tempObject);
        break;

    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        readGeneratorData(infile, &tempObject);
        break;

    case GARRISON:
        readGarrisonData(infile, &tempObject, mapVersion);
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

    return 1;
}

VA(0x00503640, 0x8D)
DC_ADDRESS(0x0f1b1c, 0xda)
MAC_ADDRESS(0x126268, 0x108)
OD_ADDRESS(0x5abb10, 0xb9)
DC_LOC(3443, 31)
int NewfullMap::saveObject(TAbstractFile* outfile, CObject& tempObject)
{
    int count;
    unsigned short ushort_buffer;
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

VA(0x005036d0, 0xA4)
DC_ADDRESS(0x0f1bf8, 0xde)
MAC_ADDRESS(0x126370, 0x108)
OD_ADDRESS(0x5abc00, 0xbc)
DC_LOC(3476, 35)
int NewfullMap::loadObject(TAbstractFile* infile, CObject& tempObject)
{
    int count;
    unsigned short ushort_buffer;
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
    if (count < sizeof(ushort_buffer))
        return -1;
    tempObject.TypeID = ushort_buffer;
    return 0;
}

// The .msk resource supplies dimensions, placement and shadow. The map
// supplies passability and triggers. If the object's mask is missing,
// report its type before replacing the type with its base type.
VA(0x00503780, 0x4C0)
DC_ADDRESS(0x0f1cd8, 0x5f2)
MAC_ADDRESS(0x126478, 0x528)
DC_LOC(3514, 141)
int NewfullMap::readObjectType(TAbstractFile* infile,
                               CObjectType& tempObjectType)
{
    int count;
    int int_buffer;
    char char_buffer;
    char tempText[100] = { 0 };
    int x;
    unsigned char inBuf[(OBJECT_MASK_CELLS + 7) / 8];

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    count = infile->read(tempText, int_buffer);
    tempObjectType.ImageName = tempText;

    strrev(tempText);
    tempText[0] = 'k';
    tempText[1] = 's';
    tempText[2] = 'm';
    strrev(tempText);

    bool error = false;
    LODFile* maskFile = ResourceManager::PointToSpriteResource(tempText);
    if (maskFile == NULL) {
        error = true;
        maskFile = ResourceManager::PointToSpriteResource(
            DATA_COMPGEN(0x0067fb3c, readObjectTypeDefaultMask,
                         "default.msk"));
        if (maskFile == NULL)
            return -1;
    }

    ResourceManager::ReadFromResource(maskFile, &char_buffer,
                                            sizeof(char_buffer));
    tempObjectType.Width = char_buffer;
    ResourceManager::ReadFromResource(maskFile, &char_buffer,
                                            sizeof(char_buffer));
    tempObjectType.Height = char_buffer;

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
    tempObjectType.Type = static_cast<TAdventureObjectType>(int_buffer) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
    if (error) {
        sprintf(gText,
                DATA_COMPGEN(0x0067fb10, readObjectTypeMissingMask,
                             "Could not load mask file for %s! - Type: %s"),
                tempObjectType.ImageName.c_str(),
                gQuickViewText[tempObjectType.Type]);
        MessageBoxA(hwndApp, gText, "Error!", 0);
    }

    tempObjectType.Type = static_cast<TAdventureObjectType>(/* HOMM3_ENUM_CAST_REVISION_BOUNDARY */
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

// Dead in retail (never read; SoD 3.1 /Od 0x5ac2f0, unconfirmed in Complete):
// tempText is initialized even though saveString writes the name directly.
VA(0x00503c40, 0x2B9)
DC_ADDRESS(0x0f22cc, 0x4b6)
MAC_ADDRESS(0x1269a0, 0x3a0)
OD_ADDRESS(0x5ac2f0, 0x3e9)
DC_LOC(3658, 90)
int NewfullMap::saveObjectType(TAbstractFile* outfile,
                               CObjectType& tempObjectType)
{
    int count;
    int int_buffer;
    char char_buffer;
    unsigned short ushort_buffer;
    char tempText[100] = { 0 };
    int i;
    unsigned char outBuf[(OBJECT_MASK_CELLS + 7) / 8];

    game::saveString(outfile, tempObjectType.ImageName);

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

VA(0x00503f00, 0x35D)
DC_ADDRESS(0x0f2784, 0x3fa)
MAC_ADDRESS(0x126d40, 0x380)
OD_ADDRESS(0x5ac7e0, 0x32f)
DC_LOC(3752, 82)
int NewfullMap::loadObjectType(TAbstractFile* infile,
                               CObjectType& tempObjectType)
{
    int count;
    int int_buffer;
    char char_buffer;
    unsigned short ushort_buffer;
    int x;
    unsigned char inBuf[(OBJECT_MASK_CELLS + 7) / 8];

    game::loadString(infile, tempObjectType.ImageName);

    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObjectType.Width = char_buffer;
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    tempObjectType.Height = char_buffer;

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
VA_COMPGEN(0x00504290, 0x2A, STATIC_DTOR, InvalidPlacementList)
DATA(0x00699690)
std::vector<int> InvalidPlacementList;

// Different images can share a class and subtype. Match all three
// properties when assigning map IDs to the base templates.
VA(0x005042c0, 0x1A5)
MAC_ADDRESS(0x1270c0, 0x1b8)
void NewfullMap::set_base_type_ids()
{
    int i, j;
    for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; ++i) {
        for (j = 0; j < m_objectTypeTemplates[i].size(); ++j)
            m_objectTypeTemplates[i][j].m_mapTypeId = -1;
    }

    for (i = 0; i < ObjectTypes.size(); ++i) {
        TAdventureObjectType objectClass = ObjectTypes[i].Type;
        int extra = ObjectTypes[i].Extra;
        j = m_objectTypeTemplates[objectClass].size();
        while (j--) {
            if (m_objectTypeTemplates[objectClass][j].Extra == extra
                && m_objectTypeTemplates[objectClass][j].ImageName.compare(
                       ObjectTypes[i].ImageName) == 0)
                break;
        }
        if (j >= 0)
            m_objectTypeTemplates[objectClass][j].m_mapTypeId =
                static_cast<short>(i);
    }
}

VA(0x00504470, 0x5C9)
DC_ADDRESS(0x0f2c20, 0x3f6)
MAC_ADDRESS(0x127278, 0x440)
OD_ADDRESS(0x5ace50, 0x4c7)
DC_LOC(3838, 84)
int NewfullMap::readMapObjects(TAbstractFile* infile, int mapVersion)
{
    int count;
    int int_buffer;
    int x;
    int numObjects;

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
        oldSprites[x]->Dispose();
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
        int v;

        count = readObject(infile, Objects[x], mapVersion);
        if (count < 0)
            return -1;

        for (v = 0; v < InvalidPlacementList.size(); ++v) {
            if (Objects[x].TypeID == InvalidPlacementList[v]) {
                sprintf(gText,
                        DATA_COMPGEN(0x0067fb48, readMapObjectsInvalidObject,
                                     "Invalid Object Referenced!\n\n"
                                     "x: %d y: %d z: %d - Type: %s"),
                        Objects[x].x, Objects[x].y, Objects[x].z,
                        gQuickViewText[
                            ObjectTypes[Objects[x].TypeID].Type]);
                MessageBoxA(hwndApp, gText,
                            DATA_COMPGEN(0x0067fb08,
                                         readMapObjectsErrorCaption, "Error!"),
                            0);
            }
        }

        Objects[x].frameOffset = static_cast<unsigned char>(Random(0, 255));
    }

    IncProgressBar(true);
    return 1;
}

VA(0x00504a40, 0x127)
DC_ADDRESS(0x0f3018, 0x174)
MAC_ADDRESS(0x1276b8, 0x138)
OD_ADDRESS(0x5ad4c0, 0x10d)
DC_LOC(3924, 36)
int NewfullMap::saveMapObjects(TAbstractFile* outfile)
{
    int count;
    int int_buffer;
    int x;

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
VA(0x00504b70, 0x4E9)
DC_ADDRESS(0x0f318c, 0x270)
MAC_ADDRESS(0x1277f0, 0x2a8)
OD_ADDRESS(0x5ad610, 0x388)
DC_LOC(3962, 54)
int NewfullMap::loadMapObjects(TAbstractFile* infile)
{
    int count;
    int int_buffer;
    int x;
    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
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
        oldSprites[x]->Dispose();
    oldSprites.clear();

    IncProgressBar(true);

    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;

    Objects.resize(int_buffer);
    for (x = 0; x < Objects.size(); ++x) {
        count = loadObject(infile, Objects[x]);
        if (count < 0)
            return -1;
        Objects[x].frameOffset = static_cast<unsigned char>(Random(0, 255));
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
VA(0x00505060, 0x1CD)
DC_ADDRESS(0x0f33fc, 0x2b4)
MAC_ADDRESS(0x127a98, 0x1a0)
DC_LOC(4018, 32)
void NewfullMap::GenerateHeightMap(const CObject& obj,
                                   char (&map)[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT])
{
    int type = obj.TypeID;

    memset(map, 0, OBJECT_MASK_CELLS);

    if (!ObjectTypes[type].IsUnderlay) {
        for (int Horiz = 0; Horiz < ObjectTypes[type].Width; ++Horiz) {
            int height = 1;
            for (int Vert = 0; Vert < ObjectTypes[type].Height; ++Vert) {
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
//
// Dead in retail (never read; SoD 3.1 /Od 0x5add30, unconfirmed in Complete):
// Intersects, objOnMapX and objOnMapY. The old object's height comes
// from the cell list.
VA(0x00505230, 0x3D9)
DC_ADDRESS(0x0f36b0, 0x372)
MAC_ADDRESS(0x127c4c, 0x320)
OD_ADDRESS(0x5add30, 0x389)
DC_LOC(4053, 107)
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

    list.insert(pos, objCell);
}

// A trigger takes precedence over a flag, then a blocking object,
// then a hole. Each search starts with the topmost object.
VA(0x00505610, 0x3F8)
DC_ADDRESS(0x0f3a24, 0x8ca)
MAC_ADDRESS(0x127f6c, 0x48c)
DC_LOC(4167, 138)
void NewfullMap::calc_cell_extra(NewmapCell& thisCell, bool bSetExtraInfo)
{
    if (bSetExtraInfo && thisCell.object_type_index >= 0
        && thisCell.object_type_index < Objects.size())
        Objects[thisCell.object_type_index].extraInfo = thisCell.extraInfo;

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
        if (sprite->GetNumFrames() > 1)
            thisCell.Animated = 1;
    }

    for (pos = list.rbegin(); pos != list.rend(); pos++) {
        const CObject& object = Objects[pos->ObjectIndex];
        const CObjectType& object_type = ObjectTypes[object.TypeID];
        if (object_type.TriggerMask[CObjectType::_getBitPos(pos->CellX, pos->CellY)]) {
            thisCell.object_type_index = pos->ObjectIndex;
            thisCell.type = object_type.Type;
            thisCell.is_trigger = 1;
            // Retail bug: a Refugee Camp keeps its creature here, and its
            // type says 0, the Pikeman. When another object that covers the
            // entrance is added or removed, such as a monster beside it, the
            // camp offers Pikemen until the next week.
            thisCell.objectIndex = static_cast<short>(object_type.Extra);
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
                thisCell.objectIndex = static_cast<short>(object_type.Extra);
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
            thisCell.objectIndex = static_cast<short>(object_type.Extra);
            if (bSetExtraInfo)
                thisCell.extraInfo = object.extraInfo;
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
            thisCell.objectIndex = static_cast<short>(object_type.Extra);
            if (bSetExtraInfo)
                thisCell.extraInfo = object.extraInfo;
            return;
        }
    }
}

VA(0x00505a10, 0x108)
DC_ADDRESS(0x0f42f0, 0xf6)
MAC_ADDRESS(0x128408, 0x104)
DC_LOC(4310, 33)
void NewfullMap::CalculateCellExtra(NewmapCell& thisCell, bool bSetExtraInfo)
{
    hero* thisHero = NULL;
    boat* thisBoat = NULL;
    int heroID;
    int boatID;
    bool HeroIsObscuring = false;
    bool BoatIsObscuring = false;

    if (thisCell.get_map_object() == EVENT)
        return;

    if (thisCell.type == HERO) {
        heroID = thisCell.extraInfo;
        thisHero = gpGame->GetHero(heroID);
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

    if (HeroIsObscuring)
        thisHero->obscure_cell();
    if (BoatIsObscuring)
        thisBoat->obscure_cell();
}

// Events mark their trigger cells without entering the drawing list.
VA(0x00505b20, 0x1F2)
DC_ADDRESS(0x0f43e8, 0x356)
MAC_ADDRESS(0x12850c, 0x1fc)
DC_LOC(4346, 55)
int NewfullMap::PlaceObject(int ObjectIndex, bool setExtraInfo)
{
    char HeightMap[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT];
    TAdventureObjectType objectClass;
    CObject* Obj = &Objects[ObjectIndex];
    const CObjectType& objectType = ObjectTypes[Obj->TypeID];

    GenerateHeightMap(*Obj, HeightMap);

    objectClass = Obj->get_type();

    // Walk up each column from right to left. The object starts at the
    // lower right of the 8 x 6 mask, whatever its own size.
    //
    //     Horiz  2   1   0
    //   Vert 1  37  38  39      mask bits for a 3 x 2 object
    //        0  45  46  47  <-  (Obj->x, Obj->y)
    for (int Horiz = 0; Horiz < objectType.Width; ++Horiz) {
        if (Obj->x - Horiz < 0 || Obj->x - Horiz >= MAP_WIDTH)
            continue;

        for (int Vert = 0; Vert < objectType.Height; ++Vert) {
            if (Obj->y - Vert < 0 || Obj->y - Vert >= MAP_HEIGHT)
                continue;

            NewmapCell* thisCell = gpGame->worldMap.cell(
                Obj->x - Horiz, Obj->y - Vert, Obj->z);

            if (objectClass == HOLY_GRAIL || objectClass == HERO
                || objectClass == RANDOM_HERO
                || objectClass == HERO_PLACEHOLDER || objectClass == BOAT)
                continue;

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

DC_ADDRESS(0x0f4740, 0x50)
MAC_ADDRESS(0x128708, 0x5c)
DC_LOC(4404, 14)
int NewfullMap::placeObjects()
{
    for (int x = 0; x < Objects.size(); ++x)
        PlaceObject(x, true);
    return 0;
}

VA(0x00505d20, 0x3F)
MAC_ADDRESS(0x128764, 0x70)
OD_ADDRESS(0x5aed50, 0x66)
void NewfullMap::hero_defeated(THeroID heroId, int player)
{
    for (unsigned int i = 0; i < m_quests.size(); ++i)
        m_quests[i]->hero_defeated(heroId, player);
}

VA(0x00505d60, 0x3F)
MAC_ADDRESS(0x1287d4, 0x88)
OD_ADDRESS(0x5aedd0, 0x66)
void NewfullMap::monster_defeated(type_point point, int player)
{
    for (unsigned int i = 0; i < m_quests.size(); ++i)
        m_quests[i]->monster_defeated(point, player);
}

// Keep the original templates for objects added after the map loads.
VA(0x00505da0, 0xF8)
MAC_ADDRESS(0x12885c, 0xb4)
OD_ADDRESS(0x5aee50, 0xde)
void NewfullMap::read_base_types()
{
    TObjectTypeTable objectTypeTable;
    objectTypeTable.load(
        DATA_COMPGEN(0x0067fb84, objectTypeTableFilename, "objects.txt"));

    for (unsigned int i = 0; i < objectTypeTable.m_objectTypes.size(); ++i) {
        int objectType = objectTypeTable.m_objectTypes[i].getType();
        m_objectTypeTemplates[objectType].push_back(
            CObjectType(objectTypeTable.m_objectTypes[i]));
    }
}

// The caller must supply a subtype present in the template list.
VA(0x00505ea0, 0x80)
MAC_ADDRESS(0x1289dc, 0x50)
OD_ADDRESS(0x5aeff0, 0x7b)
CObjectType* NewfullMap::get_type(TAdventureObjectType objectType, int extra)
{
    int i = m_objectTypeTemplates[objectType].size();
    while (i--) {
        if (m_objectTypeTemplates[objectType][i].Extra == extra)
            break;
    }
    return &m_objectTypeTemplates[objectType][i];
}

// Add the template and its sprite to the map the first time a matching
// object is placed. Terrain -1 accepts any template for the subtype.
VA(0x00505f20, 0x157)
MAC_ADDRESS(0x128a2c, 0x158)
void NewfullMap::setObjectType(CObject* object, int objectType,
                               int objectIndex, int terrain)
{
    int i = m_objectTypeTemplates[objectType].size();
    while (i--) {
        if (m_objectTypeTemplates[objectType][i].Extra != objectIndex)
            continue;
        if (terrain == -1
            || m_objectTypeTemplates[objectType][i].m_recommendedTerrainMask[terrain])
            break;
    }

    if (m_objectTypeTemplates[objectType][i].m_mapTypeId < 0) {
        m_objectTypeTemplates[objectType][i].m_mapTypeId =
            static_cast<short>(ObjectTypes.size());
        ObjectTypes.push_back(m_objectTypeTemplates[objectType][i]);
        CSprite* sprite = ResourceManager::GetSprite(
            m_objectTypeTemplates[objectType][i].ImageName.c_str());
        Sprites.push_back(sprite);
    }

    object->TypeID = m_objectTypeTemplates[objectType][i].m_mapTypeId;
}

CObjectType::CObjectType()
{
}

// Copy the four cell masks and the recommended terrain mask. The game
// uses the latter to select a template for the terrain.
VA(0x00506080, 0x1D4)
MAC_ADDRESS(0x128be8, 0x1c4)
CObjectType::CObjectType(const TObjectType& source)
{
    unsigned x;
    unsigned y;
    int pos;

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

VA_COMPGEN(0x00506260, 0x38, VECTOR_DTOR, CObjectType)

VA_COMPGEN(0x005062a0, 0x21, VECTOR_SIZE, CObjectType)

VA_COMPGEN(0x005062d0, 0x38, VECTOR_DTOR, TreasureData)

VA_COMPGEN(0x00506310, 0x38, VECTOR_DTOR, MonsterData)

VA_COMPGEN(0x00506350, 0x3B, VECTOR_DTOR, BlackBoxData)

VA_COMPGEN(0x00506390, 0x312, VECTOR_RESIZE, TSeerHut)

VA_COMPGEN(0x005066b0, 0x21, VECTOR_SIZE, TSeerHut)

VA_COMPGEN(0x005066e0, 0x20, VECTOR_SIZE, type_quest_guard)

VA_COMPGEN(0x00506700, 0x38, VECTOR_DTOR, TTimedEvent)

VA_COMPGEN(0x00506740, 0x38, VECTOR_DTOR, TTownEvent)

VA_COMPGEN(0x00506880, 0x17, BITSET_TIDY, Bitset10)

VA_COMPGEN(0x005068a0, 0xE0, VECTOR_ERASE, CObjectType)

VA_COMPGEN(0x00506980, 0x340, VECTOR_INSERT, TreasureData)

VA_COMPGEN(0x00506cc0, 0xA7, VECTOR_ERASE, TreasureData)

VA_COMPGEN(0x00506d70, 0x32C, VECTOR_INSERT, MonsterData)

VA_COMPGEN(0x005070a0, 0xA3, VECTOR_ERASE, MonsterData)

VA_COMPGEN(0x00507150, 0x32E, VECTOR_INSERT, BlackBoxData)

VA_COMPGEN(0x00507480, 0x14D, VECTOR_ERASE, BlackBoxData)

VA_COMPGEN(0x005075d0, 0x26B, VECTOR_INSERT, TSeerHut)

VA_COMPGEN(0x00507840, 0x61, VECTOR_ERASE, TSeerHut)

VA_COMPGEN(0x005078b0, 0x217, VECTOR_INSERT, type_quest_guard)

VA_COMPGEN(0x00507dd0, 0x47, VECTOR_ERASE, type_quest_guard)

VA_COMPGEN(0x00507e20, 0x328, VECTOR_INSERT, TTimedEvent)

VA_COMPGEN(0x00508150, 0xC2, VECTOR_ERASE, TTimedEvent)

VA_COMPGEN(0x00508220, 0x23, VECTOR_DESTROY, TTimedEvent)

VA_COMPGEN(0x00508250, 0x34E, VECTOR_INSERT, TTownEvent)

VA_COMPGEN(0x005085a0, 0xF3, VECTOR_ERASE, TTownEvent)

VA_COMPGEN(0x005086a0, 0x23, VECTOR_DESTROY, TTownEvent)

VA_COMPGEN(0x005086d0, 0x53, VECTOR_ERASE, t_hero_placeholder)

VA_COMPGEN(0x00508730, 0x12E, VECTOR_ERASE, TownExtra)

VA_COMPGEN(0x00508860, 0x44, VECTOR_ERASE, generator)

VA_COMPGEN(0x005088b0, 0x58, VECTOR_UCOPY, TSeerHut)

VA_COMPGEN(0x00508910, 0x4E, VECTOR_UFILL, TSeerHut)

VA_COMPGEN(0x00508960, 0x3E, VECTOR_UCOPY, type_quest_guard)

VA_COMPGEN(0x005089a0, 0x34, VECTOR_UFILL, type_quest_guard)

// type_random_generator's instantiation precedes the byte-identical
// t_hero_placeholder instantiation and owns the folded body.
VA_COMPGEN(0x005089e0, 0x30A, VECTOR_INSERT, type_random_generator)

VA_COMPGEN(0x005090b0, 0x30C, VECTOR_INSERT, generator)

VA_COMPGEN(0x005093f0, 0x1A4, STD_COPY, TTimedEvent)

VA_COMPGEN(0x005095a0, 0x33, STD_COPY, garrison)

VA_COMPGEN(0x005095e0, 0x3F, STD_COPY, type_university)

VA_COMPGEN(0x00509620, 0x207, STD_COPY, type_creature_bank)

VA_COMPGEN(0x00509830, 0x168, STD_CONSTRUCT, TreasureData)

VA_COMPGEN(0x005099a0, 0x16A, STD_CONSTRUCT, MonsterData)

VA_COMPGEN(0x00509b10, 0x208, STD_CONSTRUCT, BlackBoxData)

VA_COMPGEN(0x00509d20, 0x29, STD_CONSTRUCT, TSeerHut)

VA_COMPGEN(0x00509d50, 0x0F, STD_CONSTRUCT, type_quest_guard)

VA_COMPGEN(0x00509d60, 0x188, STD_CONSTRUCT, TTimedEvent)

VA_COMPGEN(0x00509ef0, 0x1BA, STD_CONSTRUCT, TTownEvent)

VA_COMPGEN(0x0050a0b0, 0x1DD, STD_CONSTRUCT, TownExtra)

VA_COMPGEN(0x0050a290, 0x161, IMPLICIT_COPY_ASSIGN, MonsterData)

VA_COMPGEN(0x0050a400, 0x2F6, IMPLICIT_COPY_ASSIGN, BlackBoxData)

VA_COMPGEN(0x0050a700, 0x17A, IMPLICIT_COPY_ASSIGN, TTimedEvent)

VA_COMPGEN(0x0050a880, 0x1A2, IMPLICIT_COPY_ASSIGN, TTownEvent)

VA_COMPGEN(0x0050aa30, 0x1CD, IMPLICIT_COPY_ASSIGN, TownExtra)

VA_COMPGEN(0x0050ac00, 0x188, VECTOR_COPY_ASSIGN, TArtifact)

VA_COMPGEN(0x0050ad90, 0x13, VECTOR_CAPACITY, SecondarySkillData)

VA_COMPGEN(0x0050adb0, 0x2B, STD_COPY, SecondarySkillData)

VA_COMPGEN(0x00508cf0, 0x3B9, VECTOR_INSERT, TownExtra)

VA_COMPGEN(0x00507ad0, 0x2F9, VECTOR_INSERT_COUNT, type_quest_guard)

VA_COMPGEN(0x00506820, 0x60, BITSET_SET, bitset10)

VA_COMPGEN(0x0048b4a0, 0x3D, VECTOR_CLEAR, type_quest)

VA_COMPGEN(0x004e66c0, 0x28, BITSET_TIDY, Bitset48)
