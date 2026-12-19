
#include "text.h"
#include "va.h"
#include "objnames.h"

#include <stdio.h>
#include <string.h>
#include "platform.h"

#include "hero.h"
#include "terrain.h"
#include "mapcell.h"
#include "map_io.h"

#include "advmgr_objects.h"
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
        // DC mapcell.cpp:49 calls the canonical Game.h GetTeam member.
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

// The timed-event record.  Field order is fixed independently by Save
// (0x4fc440, exact): message, seven resource deltas, the player mask, the
// two apply-to flags, then the first-occurrence day and the repeat interval.

// Three details are retail's and none of them is tidy.  The record carries
// TWO strings and the first is read into a throwaway - `readString` runs
// once against a local and once against Message, which is why this body owns
// a std::string it never reads and why every error path below the first read
// releases it.  The first-occurrence day is incremented after reading
// (`inc word ptr [ebx]`), so the stream stores it zero-based.  And the record
// ends with sixteen discarded bytes.

// The apply-to-human flag is gated on the map format: Shadow of Death maps
// (format 28) store it; older formats force it on rather than read it.
// (The version is NewfullMap::Read's mapVersion, not a save version: Load
// gates the same flag at save version 42.)
// DC locals prove int count, string throwAway, and char padding[16].
VA(0x004fc1a0, 0x1EE)
DC_ADDRESS(0x0eb7d0, 0x1ce)
MAC_ADDRESS(0x11d5f0, 0x284)  // order-map: callers readTimedEventList + readTownData (inlined TTownEvent::Read), calls readString 0x4c6010; EH-bearing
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

    char padding[16];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding)) {
        return -1;
    }
    return 0;
}

// DC records separate int_buffer/count/x/err locals.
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

    if (saveVersion >= 42) {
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
    unsigned char inBuf[6];
    int count;
    char padding[4];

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

// DC records int_buffer/count/x/err separately.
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

// CodeView calls the base at dc 0xebdca and deliberately ignores its result;
// inlined in saveTownEventList.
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

// Complete adds saveVersion for the canonical base loader; inlined in the
// list caller. CodeView calls the base at dc 0xebefa and ignores its result.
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

// Dreamcast retains an out-of-line copy; is_diggable and get_special_terrain
// inline this ordinary lookup.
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

// DC 0xec354/0xec396 test giCurPlayerBit; retail reads 0x69ccc4.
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
                && objectIndex == 1)
            return GARRISON;
    }

    if (type == GARRISON
            && is_trigger
            && objectIndex == 1)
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

// Chinese SoD 0x5a3130 gives the const classifier bucket 3215 in
// 3214..3215. The inferred name follows get_special_terrain(), which
// returns the adventure object. Only five of those objects affect magic.
VA(0x004fcf40, 0x112)
MAC_ADDRESS(0x11e7f8, 0x88)  // hd-crossbuild, anchor-callee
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

// DC line 532 calls Close before member destruction. Complete additionally
// disposes the sprite resources here.
VA(0x004fd1e0, 0x271)
DC_ADDRESS(0x0ec6a4, 0x80)
MAC_ADDRESS(0x11ef58, 0x22c)  // anchor-global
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

// DC lines 539/541/542 prove the guard, array deletion and null store.
// Complete also deletes and clears the quests. The destructor and Init
// share this cleanup. Only the destructor disposes of sprites.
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

// CodeView marks this destructor compiler-generated (dc 0xf4bdc).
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

// Inlined in NewfullMap::Save; Mac retains it.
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

// DC TSeerHut::LoadSeerList (0x12d854, seerhut.cpp:503..522) owns the
// count/read/resize/row-load operation. Complete moves the pool into this
// map, makes row load void, and registers quests in m_quests.
//
// Evidence: the SoD jump table places this body (0x5a3e30) and its save
// twin (0x5a3d80) under Dreamcast's capitalized names as NewfullMap
// members (buckets 2040 of 2037..2041 and 4705 of 4704..4707).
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

// Inlined in save; Mac retains it. The count is narrowed at the
// serialization boundary.
MAC_ADDRESS(0x11f798, 0x9c)
void NewfullMap::save_quest_guards(TAbstractFile* outfile)
{
    int i;
    write_ushort(outfile, m_questGuardList.size());
    for (i = 0; i < m_questGuardList.size(); ++i)
        m_questGuardList[i].save(outfile);
}

// Savegame-only quest-guard list loader. Load calls this only for version 25
// and newer, immediately after the older seer-hut list. Retail reads the
// 16-bit count without branching on the byte count, resizes the five-byte
// type_quest_guard vector, loads every row, and registers each non-null polymorphic
// quest record in m_quests just as the seer-hut loop in Load does.

// The quest pointer is a named local read once before the test: Mac
// 0x11f8a8..0x11f8b8 loads it, stores it to its own slot ahead of the branch
// and pushes that slot, and retail stores [ebp-4] in the shadow of the same
// test. Retail also keeps resize's erase out of line, which the budget rule
// allows only with six root inline candidates after the count read (the
// resize body then starts at 886/5 = 177 and reaches erase's 69 with 51;
// with five it starts at 221 and erase expands, 85.90%). Two subscripts and
// the push_back leave one candidate missing, so the pointer read goes
// through type_quest_guard's accessor. SoD 3.1 calls the same getter at 0x5a4061
// and 0x5a3ec8 in the seer-hut loader. Its name is inferred.
// Native Mac 0x11f86c decodes the little-endian count; 0x11f924..0x11f930
// increments an index and compares against the unchanged count.
// Both _Ufill calls reach 0x48d940. LINK folds the pointer specialization
// with the campaign's four-byte hero ID specialization.
//
// Evidence: load_quest_guards, save_quest_guards, read_quest_guard and
// read_hero_placeholder fit the SoD 3.1 jump table.
VA(0x004fd950, 0x268)
MAC_ADDRESS(0x11f834, 0x114)  // caller Load 0xfdbc0; type_quest_guard ctor/load + vector resize/push_back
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

// Dreamcast's int count is the reusable result of the layer/list loaders,
// distinct from Complete's signed-short seerCount read from the save stream.
VA(0x004fdbc0, 0x371)
DC_ADDRESS(0x0ecb94, 0x264)
MAC_ADDRESS(0x11f948, 0x274)  // order-map: calls loadTimedEventList 0xfc500, loadTownEventList 0xfc870, Init 0xfd4f0, loadMapLayer 0xfe920 x2, loadBlackBoxList/loadMonsterList/loadMapObjects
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

    if (saveVersion >= 25)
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

// E:\gamedcs\mapcell.cpp:759
// The save-game driver: two layers, the objects, then the five custom
// record sets in the order their vectors sit in the class - black boxes,
// treasure, monsters, seer huts, quest guards - and finally the two event
// lists. The five custom sets' headers are two-byte counts taken from
// size(); the object and event lists' are four-byte.

// The first three sets retain their DC-proven ordinary member helpers.
// Complete's seer pool belongs to this map (DC SaveSeerList is a static
// TSeerHut helper); the friend relationship permits calling private
// TSeerHut::save.
VA(0x004fdf40, 0x2D1)
DC_ADDRESS(0x0ecdf8, 0x19e)
MAC_ADDRESS(0x11fbbc, 0x164)  // order-map: calls saveTimedEventList 0xfc390, saveTownEventList 0xfc770, saveMapLayer 0xfe490 x2, saveMapObjects 0x104a40, type_quest_guard::save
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

// E:\gamedcs\mapcell.cpp:809
// The .h3m map-layer reader, and NOT the twin of saveMapLayer: the map
// format carries seven bytes per cell where the save format carries the
// whole record.  Six of them are the terrain/river/road set-index pairs;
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

// DC names plain char char_buffer; its 861..866 flag groups mask each bit
// and test truth before the bitfield assignment.
// DC and SoD 3.1 /Od 0x5a4560 declare c, y, x and count in that order and
// store each read result in count. The staging byte belongs to the inner
// loop: declared beside count, Complete's /O2 body drops to 80.35%.
VA(0x004fe220, 0x26B)
DC_ADDRESS(0x0ecf98, 0x3ea)
MAC_ADDRESS(0x11fd20, 0x394)  // order-map: leaf (file I/O devirtualized-inline); called x2 by Read 0xfd690 in the layer slot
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
            c->GroundFlippedHorizontal = (char_buffer & 0x01) != 0;
            c->GroundFlippedVertical = (char_buffer & 0x02) != 0;
            c->RiverFlippedHorizontal = (char_buffer & 0x04) != 0;
            c->RiverFlippedVertical = (char_buffer & 0x08) != 0;
            c->RoadFlippedHorizontal = (char_buffer & 0x10) != 0;
            c->RoadFlippedVertical = (char_buffer & 0x20) != 0;

            if ((char_buffer & 0x40) && c->GroundSet != eTerrainWater) {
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

// DC records separate byte, unsigned/signed short, int and unsigned-long
// staging, count and two scoped x counters.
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

// The game converts each loaded map cell when reading a save older than version 25.
// The seven non-default lookup-table entries are object ids 5, 22, 54, 63,
// 101, 105 and 108; the case spellings below are therefore byte-proven.
// Each arm snapshots the old packed value before writing through the cell's
// current typed view, because the source and destination share one dword.
// SoD 3.1 /Od 0x5a4e70 gives each arm its own snapshot slot.
VA(0x004fe6c0, 0x254)
MAC_ADDRESS(0x1203e8, 0x2d8)  // caller loadMapLayer; v25 gate + seven-arm bitfield upgrade
OD_ADDRESS(0x5a4e70, 0x4cc)
void convert_extra_info(NewmapCell* cell, int saveVersion)
{
    if (saveVersion >= 25)
        return;

    switch (cell->type) {
    case ARTIFACT: {
        LegacyArtifactInfo legacy =
            *reinterpret_cast<LegacyArtifactInfo*>(&cell->extraInfo);
        cell->artifact_info.custom = legacy.custom;
        if (!cell->artifact_info.custom) {
            cell->artifact_info.guard = legacy.guard;
            cell->artifact_info.resource_price = legacy.resource_price;
            cell->artifact_info.guard_qty = legacy.guard_qty;
        }
        break;
    }

    case DEAD_GUY: {
        LegacySkeletonInfo legacy =
            *reinterpret_cast<LegacySkeletonInfo*>(&cell->extraInfo);
        cell->skeleton_info.artifact = legacy.artifact;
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

// The two-byte object type widens into the four-byte enum field.  That is
// the one crossing this body cannot spell without a cast: the stream
// carries sixteen bits and TAdventureObjectType is a full int, so the
// widening is a real domain crossing, not a modelling slip.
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

// DC proves the ordinary helper, boatType/x/y locals and call order.
// Inlined in readObject's BOAT arm, which discards the status.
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
        x, y, boatObject->z, -1, true, boatType);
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

// Dreamcast retains this source helper out of
// line; Complete inlines its uses.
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
    char padding[3];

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

// readObject discards the -1/0 status.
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

    char padding[3];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// readObject discards the final status.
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
    shrineObject->shrine_info.spell = char_buffer;

    char padding[3];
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
    char padding[4];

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

// DC mapcell.cpp:1293 records this ordinary public member.
// Inlined in Save. The file interface replaces DC gzwrite through void*.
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

// CodeView proves this NewfullMap member (inlined in its callers); the
// record is a reference in the formal list. DC stores both loadString and
// read results in count; the first result is intentionally overwritten
// before the scalar read guard.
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
            if (ListSize < 4000) {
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
            if (ListSize < 4000) {
                CustomTreasureList.push_back(treasure);
                scrollObject->custom_spell_scroll_info.custom = 1;
                scrollObject->custom_spell_scroll_info.index = ListSize;
            }
        } else {
            return -1;
        }
    }

    // The scroll's own payload, read whether or not a custom treasure
    // record preceded it: the spell id into the low byte of extraInfo,
    // then three bytes of padding whose short count is the only failure
    // this tail reports.
    count = infile->read(&char_buffer, sizeof(char_buffer));
    if (count < sizeof(char_buffer))
        return -1;
    scrollObject->custom_spell_scroll_info.spell = char_buffer;

    char padding[3];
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
            if (ListSize < 4000) {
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

    char padding[4];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// E:\gamedcs\mapcell.cpp:1524
// The map-file twin of loadBlackBox (0x500430), field for field.

// Two things separate it from the save-file reader.  readTreasureData is
// CALLED where loadBlackBox inlines its twin, and the two narrow/wide width
// tests read from DIFFERENT sources: the artifact ids consult
// gpGame->sMapHeader.iVersion while the creature ids consult the
// mapVersion PARAMETER.  Both gates are retail's, and the asymmetry is the
// same one readGarrisonData carries.

// The two width tests also do not spell their store the same way, and the
// bytes are explicit about it: the artifact arms each write
// `m_artifacts[x]` themselves (`mov [edx+4*edi],ecx` in one arm,
// `mov [eax+4*edi],edx` in the other), while the creature arms join first and
// store once (`mov [ebx-0x1c],eax`) so the loop's induction pointer anchors on
// numTroops rather than armies - the same induction-base shape as
// readGarrisonData.  Both width tests read UNCHECKED; only the troop count
// that follows is checked.

// The record ends with eight discarded bytes whose short count is folded into
// the return by `cmp eax,8 / sbb eax,eax`.

// Each of the three lists carries an explicit zero test that loadBlackBox
// does not: `if (count == 0) list.clear(); else { list.resize(count); <read
// loop> }`.  This is a real source difference, not a codegen artifact:
// retail's own loadBlackBox reaches the same resize with no zero test, and a
// plain `resize(count)` here leaves the CFG one branch short.  Tried and
// rejected: spelling the empty case `erase(begin(), end())` rather than
// `clear()` (93.0057 -> 66.1138 when measured).

// Mac retains these adjacent source helpers at 0:0x1217a0 and 0:0x12180c.
// The first is called by readBlackBox, readTownData and readHeroData; the
// second is called by loadBlackBox. Each reads a signed creature ID using the
// byte width of its older file format and the short width of later formats.
// Complete VC6 expands the calls in all four readers. The original names are
// unavailable in the older Dreamcast build.
// SoD 3.1 /Od 0x5a6e50 and 0x5a7de0 return the char or short value reader
// directly (0x4eddf0, 0x4ec780); Mac 0x1217f4/0x121860 byte-reverses the
// short inside the same read.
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
    if (saveVersion < 25)
        return static_cast<TCreatureType>(read_char(infile));
    return static_cast<TCreatureType>(read_short(infile));
}

// DC names int count (sp+0x14) and long number (sp+0x20). Lines
// 1532/1533 store read status before the guard; 1597/1599 store and test
// the list length before resize at 1603, repeated at 1628/1630. Keep those
// distinct owners and the char/short/int buffers with int x.
// Native Mac 0x12193c/0x121978/0x121a24 decodes checked int scalars and
// 0x121d84 the checked troop short in place after each guard (stored back
// to the buffer), as LITTLE_ENDIAN_LONG/SHORT spell it. The unchecked
// artifact short (0x121c34) keeps the value reader.
// DC mapcell.cpp:1524 proves BlackBoxData&. Both Complete callers
// supply their constructed stack records; retain that interface through
// the versioned creature reader rather than introducing a nullable pointer.
VA(0x004ff6b0, 0x535)
DC_ADDRESS(0x0ee56c, 0x4f2)
MAC_ADDRESS(0x121878, 0x570)  // order-map: calls armyGroup::Initialize + readTreasureData 0x4fee50; callers readBlackBoxData + readEventData (DC-isomorphic)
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
    char padding[8];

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
            // Mac 0x121b14..0x121b68 directly stores each decoded enum word.
            thisBox.SecondarySkills[x].type =
                H3_ENUM_DECODE(TSecondarySkill, char_buffer);
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            thisBox.SecondarySkills[x].level =
                H3_ENUM_DECODE(TSkillMastery, char_buffer);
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
        // Dreamcast mapcell.cpp:1655 calls vector<SpellID>::clear here,
        // just as the two preceding empty-list arms do.
        // Mac clear 0xbed64 is also called by the scholar spell-vector
        // destructor 0xbe748; resize 0x128e9c is the same enum family.
        thisBox.Spells.clear();
    } else {
        thisBox.Spells.resize(number);
        for (x = 0; x < number; ++x) {
            count = infile->read(&char_buffer, sizeof(char_buffer));
            if (count < sizeof(char_buffer))
                return -1;
            thisBox.Spells[x] = H3_ENUM_DECODE(SpellID, char_buffer);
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

// The cap here is 400, not the 4000 the treasure readers use, and the index
// lands in extraInfo's LOW TEN BITS rather than the 19..30 custom-record
// field.

// mapVersion is carried purely to hand to readBlackBox - this body never
// inspects it, which is why the third parameter looks unused here.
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

    if (ListSize < 400) {
        BlackBoxList.push_back(thisBox);
        blackboxObject->black_box_info.index = ListSize;
    }
    return 0;
}

// DC mapcell.cpp:1729 records this ordinary public member.
// Inlined in Save. The file interface replaces DC gzwrite through void*.
// DC CodeView names short_buffer, count, x and err, each with its own
// statement row.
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

// CodeView marks this destructor compiler-generated (dc 0xf4bfc).
VA_COMPGEN(0x004ffdf0, 0xB0, IMPLICIT_DTOR, BlackBoxData)

// saveTreasureData is inlined into the leading conditional; the guardians
// flag gets a byte local of its own while every other byte write shares one.

// Three list members go out as a one-byte count followed by that many
// records; the counts are taken with the empty-vector guard, so a null
// _First writes a literal zero rather than differencing two pointers.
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

// E:\gamedcs\mapcell.cpp:1914
// The load twin of saveBlackBox, field for field, plus the one thing Save
// has no counterpart for: a save VERSION, which picks the creature id's
// width in the army tail - one byte below version 25, two from 25 on.

// The two customization flags are NORMALIZED on the way in (`setne`), not
// copied, where every other scalar is a straight assignment. The three
// list counts arrive as single signed bytes and are widened before resize.

// The three lists do not read alike, and the asymmetry is retail's:
// secondary skills and spells come in as SIGNED bytes through checked
// reads, while each artifact is an UNCHECKED unsigned byte.

// DC records the BlackBoxData reference and function-scope
// int_buffer, short_buffer, char_buffer, count (read status), number (list
// length), and x; all six locals and the NUM_RESOURCES/kNumPrimarySkills
// bounds are kept. Mac reuses scalar homes +0x60/+0x5d across the resource
// and skill reads, and the creature reader owns the versioned unchecked read.
// Every checked read stores its status in count and tests it in the next
// statement: Dreamcast's unoptimized body writes count (@r14) after each
// gzread, from 0xef17c on, with the comparison on the following source line.
// The unchecked artifact byte is the value reader, like the creature id's:
// Mac 0x122a38 gives it a byte slot of its own (+0x5c, lbz) apart from the
// shared buffers, and VC6 widens the returned unsigned char with retail's
// dword load and `and 0xff`. As a root inline candidate it also lowers the
// secondary-skill resize's share so that erase stays a call, as in retail;
// reading the byte into int_buffer through the stream expanded erase into
// copy/_Destroy (91.45%). With the reader: 100%.
// Retail's std::copy<SecondarySkillData> at 0x50adb0 is the const-iterator
// instantiation: BlackBoxData's assignment (0x50a543) is its only caller.
VA(0x00500430, 0x478)
DC_ADDRESS(0x0ef158, 0x484)
MAC_ADDRESS(0x122720, 0x49c)  // order-map: calls armyGroup::load + Initialize + loadString 0x4bb990 (loadTreasureData inlined); sole caller loadBlackBoxList (DC-isomorphic)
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
        // Mac 0x12298c..0x1229d8 stores enum words directly after each read.
        thisBox.SecondarySkills[x].type =
            H3_ENUM_DECODE(TSecondarySkill, char_buffer);
        count = infile->read(&char_buffer, sizeof(char_buffer));
        if (count < sizeof(char_buffer))
            return -1;
        thisBox.SecondarySkills[x].level =
            H3_ENUM_DECODE(TSkillMastery, char_buffer);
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
        thisBox.Spells[x] = H3_ENUM_DECODE(SpellID, char_buffer);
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

    if (ListSize < 400) {
        BlackBoxList.push_back(thisBox);
        eventObject->event_info.index = ListSize;
    }

    char padding[4];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// The random arms differ by lane.  A primary skill is a flat Random(0, 3),
// but a secondary skill or a spell is drawn from a CANDIDATE LIST built on
// the spot - every skill the scenario has not disabled, or every spell that
// both belongs to a school and is not disabled - and then indexed by one
// Random over the list's length. Both lists own their vector teardown.
// The spell candidates are SpellID (exchange_spells' DC locals prove
// vector<enum SpellID>), the skill candidates TSecondarySkill.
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

    // Dreamcast mapcell.cpp:2333 calls ExtraInfoUnion::GetScholarAward.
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
                 skill = H3_ENUM_DECODE(TSecondarySkill, skill + 1)) {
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
                 spell = H3_ENUM_DECODE(SpellID, spell + 1)) {
                if (akSpellTraits[spell].m_school != const_invalid_school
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
    if (count < sizeof(padding))
        return -1;
    return 0;
}

// For every trigger shipyard, the first valid adjacent square in
// legal_cells order must be water, unblocked, and either non-triggering
// or a boat. Its coordinates are then copied into the ShipyardInfo overlay of
// every shipyard cell in the object's three-wide horizontal footprint.
// The private name follows town::update_shipyard in Dreamcast. Its
// Chinese SoD 0x5a8530 jump lies in 3..5 and the candidate gives 4.
// Dreamcast readShipyardData gets checkX and checkY from FindTrigger.
// The map scan now supplies those coordinates for legal_cells[x].
// Its candidate point, cell and terrain keep the earlier local names.
// Dead in retail (never read; SoD 3.1 /Od 0x5a8530, unconfirmed in Complete):
// the candidate cell's terrain is copied to a local before the water test.
VA(0x00500de0, 0x239)
MAC_ADDRESS(0x1232e8, 0x264)
OD_ADDRESS(0x5a8530, 0x27c)
void NewfullMap::update_shipyards()
{
    // The twelve adjacent squares, in retail order. The body
    // strength-reduces the indexed walk to a pointer at +4 (the first dy),
    // reads dx from -4, and advances eight bytes through each pair.
    // Retail's writable .data bytes at 0x67faa8..0x67fb07 prove every
    // value. Dreamcast names the table legal_cells, a POINT[12] local
    // static of readShipyardData, which did this search before Complete
    // moved it here.
    DATA(0x0067faa8)
    static POINT legal_cells[12] = {
        { -2,  0 }, {  2,  0 }, { -2,  1 }, {  2,  1 },
        { -1,  1 }, {  1,  1 }, {  0,  1 }, { -2, -1 },
        {  2, -1 }, { -1, -1 }, {  1, -1 }, {  0, -1 }
    };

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
                for (x = 0; x < 12; ++x) {
                    new_point.x = checkX + legal_cells[x].x;
                    new_point.y = checkY + legal_cells[x].y;
                    if (!new_point.is_valid())
                        continue;

                    NewmapCell* cell = this->cell(new_point);
                    TTerrainType terrain = cell->GroundSet;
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

// Complete defers the later DC
// trigger/terrain scan to update_shipyards; its readObject arm only initializes
// the two boat coordinates after the reads, then discards the status.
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

    char padding[3];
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
    char padding[3];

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
        tempMine.type = 100;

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
    char padding[3];

    count = infile->read(&uchar_buffer, sizeof(uchar_buffer));
    if (count < sizeof(uchar_buffer))
        return -1;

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
    char padding[4];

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

// The map file's wandering-monster record.  Everything it learns is packed
// into the object's extraInfo, one masked insert per field: the troop count
// at bits 0..11, the army-size grade at 12..16, the custom-record index at
// 19..26 with its marker at 31, and the never-flees / no-growth flags above.

// Disposition grade 0 sets the sentinel -4. Grades 1..3 draw Random(1,7),
// Random(1,10) and Random(4,10). Grade 4 always sets 10.

// Two version tests, both on gpGame->sMapHeader.iVersion rather than a
// parameter: the leading identifier dword is skipped entirely on the oldest
// map format, and the custom record's artifact is a byte there and a short
// after.

// The tail packs the object's own coordinates into a type_point and hands it
// to the game with the identifier read at the top; the two bytes read just
// before are discarded padding.

// Dreamcast uses unsigned char_buffer. Complete 0x501493 and Chinese SoD
// 0x5a8de1 sign-extend the grade byte. Chinese SoD also preserves the
// distinct grade and disposition slots seen on Dreamcast.
// Both Complete builds clear MonsterInfo bits 27..30 after dontGrow (mask
// 0x87fbffff).
VA(0x005013b0, 0x3DC)
DC_ADDRESS(0x0f0390, 0x358)
MAC_ADDRESS(0x123b10, 0x3dc)  // order-map: calls Random 0x50b230 + readString 0x4c6010 + vector<MonsterData> grow 0x506d70; called by readObject; EH-bearing; MAC_ABSTRACTION_FROM(tokens1:e0d3baad5b6f,42.5703): native little-endian readers replace the pasted read/swap pairs; Mac swaps before its count test, so the reader order costs masked 180 -> 172 of 247.
DC_LOC(2579, 114)
int NewfullMap::readMonsterData(TAbstractFile* infile, CObject* monsterObject)
{
    int count;
    int int_buffer;
    short short_buffer;
    char char_buffer;
    int x;
    // Retail bug: An invalid grade leaves disposition uninitialized.
    // Complete reloads the input byte at 0x5014de. Chinese SoD 0x5a8e35
    // reads a separate stack slot. The switch has no default in either.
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
        // The Artifact = eArtifactNone store is MonsterData's constructor.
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
                H3_ENUM_DECODE(TArtifact, read_char(infile));
        } else {
            monster.Artifact = H3_ENUM_DECODE(
                TArtifact, read_short(infile));
        }

        if (ListSize < 4000) {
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
    // Retail clears bits 27..30 in the same masked store as this flag
    // (bit 18; mask 0x87fbffff), hence the m_growthRemainder store.
    monsterObject->monster_info.dont_grow = char_buffer;
    monsterObject->monster_info.m_growthRemainder = 0;

    char padding[2];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;

    type_point point(monsterObject->x, monsterObject->y,
                     monsterObject->z);
    gpGame->add_monster(identifier, point);
    return 0;
}

// DC mapcell.cpp:2695 records this ordinary public member.
// Inlined in Save. The file interface replaces DC gzwrite through void*.
// DC CodeView names short_buffer, count, x and err, each with its own
// statement row.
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

// CodeView proves this NewfullMap member (inlined in its callers); the
// record is a reference in the formal list.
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

    thisMonster.Artifact = H3_ENUM_DECODE(TArtifact, read_uchar(infile));
    if (thisMonster.Artifact == (eArtifactNone & 0xff))
        thisMonster.Artifact = eArtifactNone;
    return 0;
}

// E:\gamedcs\mapcell.cpp:2798
// The h3m town record, and the fullest statement of this pool's layout:
// every offset game.h's gated view models is written here (136-byte stride).

// The record index goes straight into the OBJECT rather than into a local the
// way readArtifactData's does - it is taken BEFORE the push_back that will
// create the entry, so it is the index the entry is about to get.

// THREE version tests, and they do not read the same source.  The leading
// identifier dword and the obligatory-spell mask consult
// gpGame->sMapHeader.iVersion; the creature field's WIDTH and the trailing
// alignment byte consult the mapVersion PARAMETER.  That asymmetry is
// retail's, the same one readGarrisonData and readBlackBox carry.

// The two spell masks are read into ONE nine-byte buffer, which is why the
// oldest map format still memsets it before skipping the loop that would
// read it: the second Read overwrites the whole thing regardless. Each mask
// is unpacked bit by bit with a signed int counter (`/ 8`, `% 8`).

// The tail resolves a RANDOM_TOWN's faction: the alignment byte's player slot
// if that slot is playable at all, else the town's own owner, else a roll -
// widened to nine alignments only when the scenario is expansion-era.

// DC records plain char char_buffer and a shared int count read-status owner
// (2814/2815, 2821/2822); DC 2887/2888, 2894/2895, 2913/2914 and 2942/2943
// read every checked field through the shared count before testing it, and
// DC 2919's spell loop body is braced.
// SoD 3.1 /Od 0x5a9540 form: locals in its declaration order, the three
// custom flags tested through char_buffer, the random-town arms nested as
// there, m_mapIdentifier assigned straight from the reader, the event count read
// into int_buffer and the loop bounded by numTownEvents, and the alignment
// byte taken through read_char. Those forms alone leave retail at
// 91.47 (the inline budget needs root cost 1265..1325, ours 1256); each
// checked read's `return -1;` is braced, as DC's one unrecorded line after
// every such return records (2817, 2824, 2844, 2856, 2863, 2872, 2881, 2890,
// 2897, 2906, 2916, 2926, 2945), which is +24 and exact.
VA(0x005019f0, 0x7CC)
DC_ADDRESS(0x0f094c, 0x4a8)
MAC_ADDRESS(0x124278, 0x700)  // order-map: calls TTimedEvent::Read 0x4fc1a0 (TTownEvent::Read inlined) + bitset<70> throw helper + vector<TTownEvent> grow 0x508250 + vector<TownExtra> grow 0x508cf0; called by readObject; EH-bearing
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
    unsigned char inBuf[6];
    unsigned char spellBuf[9];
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

    char alignmentPlayer = -1;
    if (mapVersion >= 28)
        alignmentPlayer = read_char(infile);

    if (ObjectTypes[townObject->TypeID].Type == RANDOM_TOWN) {
        if (alignmentPlayer == -1
            || (!gpGame->sMapHeader.PlayerSlotAttributes[alignmentPlayer].CanBeHuman
                && !gpGame->sMapHeader.PlayerSlotAttributes[alignmentPlayer]
                        .CanBeComputer)) {
            if (tempTown.playerOwner == -1) {
                // Eight town bits, widened to the ninth only for an
                // expansion-era scenario in the two game states that allow it.

                // The enumerator reads oddly: smackmgr named this domain (global
                // 0x69923c) from its own use; the pointee is a small
                // game/resource-context ordinal, not a video flag.
                int legalAlignments = 0xff;
                if ((g_installedGameContext == GAME_CONTEXT_AB
                     || g_installedGameContext == GAME_CONTEXT_COMPLETE)
                    && gpGame->iGameType >= GAME_TYPE_AB)
                    legalAlignments = 0x1ff;
                tempTown.townType = pick_alignment(legalAlignments, false);
            } else {
                tempTown.townType = gpGame->sSetup.alignment[tempTown.playerOwner];
            }
        } else {
            tempTown.townType = gpGame->sSetup.alignment[alignmentPlayer];
        }
    }

    gpGame->townExtraPool.push_back(tempTown);

    char padding[3];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding)) {
        return -1;
    }
    return 0;
}

// E:\gamedcs\mapcell.cpp:2951
// The map file's hero record, and the widest one this compiland reads: it
// fills a whole HeroExtra out of gpGame's 156-record setup pool at +0xa4 and
// leaves the object's extraInfo holding the hero id.

// THREE version gates, and they do not read the same source.  The leading
// quest identifier and the experience block test the mapVersion PARAMETER;
// the armies width tests the parameter again out of its stack home;
// everything from the artifacts on tests gpGame->sMapHeader.iVersion.  That is
// readBlackBox's and readTownData's asymmetry again, not a slip.

// EXACTLY ONE READ IS CHECKED - the sixteen trailing padding bytes, whose
// short count is the function's only -1.  Twenty-eight other Reads ignore
// their result, including every one whose value reaches the record.

// The hero id is resolved in three steps: the stream byte through read_hero_id
// (0x4ba1c0), then the per-player reservation playerHeroFaces
// (0x69fb24; CONSUMED on use - the slot is stored -1 again), then
// get_start_hero as the fallback. Whichever answer wins is also latched
// into the setup screen's startingHero slot if that is still -1.

// The two spell formats are exclusive and THE PRIMARY SKILLS RIDE WITH THE
// SECOND: Armageddon's Blade carries one signed spell id (-2 = no record,
// -1 = clear the set) and jumps straight to the padding, while every later
// format carries a 70-bit mask in nine bytes and then the four primaries.

// All thirteen DC locals are function-scope: one int_buffer, short_buffer
// and char_buffer are reused across the reads. HeroID is a THeroID;
// Complete expands the roster to 156.

// The mask loop's bit store uses `operator[]`. Complete has no Random here:
// unlike Dreamcast, an absent custom experience stays zero and is passed
// unchanged to GetStartingHeroId.

// DC char_buffer is plain char. The quest identifier is stored before owner
// and hero ID.
VA(0x005021c0, 0x835)
DC_ADDRESS(0x0f0df4, 0x726)
MAC_ADDRESS(0x124a84, 0x998)  // order-map: calls GetStartingHeroId 0x4bb400 (DC-unique callee) + FindTrigger 0x4fec30 (get_trigger inlined); called by readObject
DC_LOC(2951, 275)
int NewfullMap::readHeroData(TAbstractFile* infile, CObject* heroObject,
                             int mapVersion)
{
    // Dreamcast records thirteen source locals at function scope and reads
    // through shared buffers; the Windows source reads each value through
    // scalar readers and keeps block locals for the portrait, the slot count, the
    // sex and the spell.
    int count;
    char tempText[100] = { 0 };
    int x;
    bool customName;
    bool customExperience;
    int experience;
    char Owner = -1;
    THeroID HeroID = eHeroNone;
    // The map object identifier (Armageddon's Blade and later formats;
    // absent on Restoration of Erathia). It survives the whole body to
    // reach HeroExtra::m_mapIdentifier, which defeat-hero quests match.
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
    if (HeroID == -1)
        isRandomHero = true;

    customName = read_char(infile) != 0;
    if (customName) {
        count = read_long(infile);
        infile->read(tempText, count);
        tempText[count] = 0;
    }

    // Restoration of Erathia and Armageddon's Blade always carry the
    // experience dword; Shadow of Death gates it behind a flag byte.  In a
    // campaign game a value below forty is treated as no custom experience at
    // all, which is what the gbInCampaign consult is doing on both arms.
    if (mapVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA
        || mapVersion == MAP_FORMAT_ARMAGEDDONS_BLADE) {
        experience = read_long(infile);
        customExperience =
            experience != 0 && (!gbInCampaign || experience >= 40);
    } else {
        customExperience = read_char(infile) != 0;
        if (customExperience) {
            experience = read_long(infile);
            if (gbInCampaign && experience < 40)
                customExperience = false;
        } else {
            experience = 0;
        }
    }

    // Owner must survive the scratch-byte reads above. DC lines 3035/3039
    // use the preserved Owner (sp+0x13); retail likewise uses the original
    // owner byte for these player-table lookups.
    if (HeroID == -1) {
        if (playerHeroFaces[Owner] != -1) {
            HeroID = playerHeroFaces[Owner];
            playerHeroFaces[Owner] = eHeroNone;
        } else {
            HeroID = gpGame->GetStartingHeroId(gpGame->sSetup.alignment[Owner],
                Owner, experience);
        }
    }
    if (gpGame->sSetup.startingHero[Owner] == eHeroNone)
        gpGame->sSetup.startingHero[Owner] = HeroID;

    hero_data = &gpGame->heroExtraPool[HeroID];
    hero_data->m_mapIdentifier = identifier;
    hero_data->Owner = Owner;
    hero_data->id = HeroID;
    heroObject->extraInfo = HeroID;

    // Complete has one customName guard, stores 1, then copies with strcpy;
    // DC's bounded copy and isRandomHero guard are DC-only.
    if (customName) {
        hero_data->bCustomName = true;
        strcpy(hero_data->Name, tempText);
    }

    if (customExperience) {
        hero_data->m_customExperience = true;
        hero_data->Experience = experience;
    }

    // A random hero keeps its rolled portrait unless the campaign engine is
    // running, which is the only reader of the flag byte pair.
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

        // Eighteen equipped positions before Shadow of Death, nineteen after.
        int numSlots = (gpGame->sMapHeader.iVersion
                        == MAP_FORMAT_SHADOW_OF_DEATH) + 18;
        for (x = 0; x < numSlots; ++x) {
            if (gpGame->sMapHeader.iVersion
                == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
                hero_data->artifacts[x].type =
                    H3_ENUM_DECODE(TArtifact, read_char(infile));
            } else {
                hero_data->artifacts[x].type = H3_ENUM_DECODE(
                    TArtifact, read_short(infile));
            }
        }

        hero_data->numInBackpack = read_short(infile);
        for (x = 0; x < hero_data->numInBackpack; ++x) {
            if (gpGame->sMapHeader.iVersion
                == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
                hero_data->backpack[x].type =
                    H3_ENUM_DECODE(TArtifact, read_char(infile));
            } else {
                hero_data->backpack[x].type = H3_ENUM_DECODE(
                    TArtifact, read_short(infile));
            }
        }

        // The fourth war-machine position is never serialized: every hero
        // starts with the catapult in it.
        hero_data->artifacts[eArtifactSlotWarMachine4] = eArtifactCatapult;
    }

    hero_data->PatrolRadius = read_char(infile);

    if (gpGame->sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        if (read_char(infile)) {
            hero_data->m_hasCustomBiography = true;
            hero_data->m_biography = read_string32(infile);
        }

        int sex = read_char(infile);
        if (sex != -1)
            hero_data->m_sex = sex;

        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_ARMAGEDDONS_BLADE) {
            int spell = read_char(infile);
            if (spell != -2) {
                hero_data->m_customSpells = true;
                hero_data->m_spells = std::bitset<kNumSpells>();
                // SoD 3.1 (replaced in Complete): every value but -2 is
                // stored, so -1 (no spell) reaches the range error;
                //     hero_data->m_spells[spell] = true;
                // English 3.2 and Complete skip -1 and call set(): English
                // SoD 3.1's optimized body keeps the assign call in the mask
                // loop's range error and Complete expands it, which the
                // guarded subscript does not reproduce and set() does.
                if (spell != -1)
                    hero_data->m_spells.set(spell);
            }
        } else {
            if (read_char(infile)) {
                hero_data->m_customSpells = true;
                unsigned char spellMask[9];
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

    char padding[16];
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

    char padding1[3];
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

    char padding2[8];
    count = infile->read(padding2, sizeof(padding2));
    if (count < sizeof(padding2))
        return -1;
    return 0;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5aac80, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// Unreferenced in SoD 3.1 (/Od 0x5aac80, between readGarrisonData and
// readSeerData) and linked out of Complete: a length-prefixed map string
// returned by value; it never frees its buffer (NewSMapHeader::readString
// is what the map readers use). The cdecl name read_string fits the
// only possible SoD jump bucket, 3100.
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

// SoD 3.1 (0x5aad40) and Mac group this with the quest guard and
// dwelling readers. Dreamcast read the fixed quest fields here.
// TSeerHut::read_definition now decodes the quest and reward. The map adds the hut
// to its pool, records its index and registers the polymorphic quest.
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

// Mac retains these map-object readers. Windows inlines them in readObject.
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

// SoD 3.1 0x5abae6 calls the four-byte value reader. Mac 0x125814
// byte-reverses the result before storing the mask.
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

    char padding[3];
    infile->read(padding, 3);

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

    char padding[3];
    infile->read(padding, 3);

    dwelling.m_linkedTownIdentifier = read_long(infile);
    if (dwelling.m_linkedTownIdentifier == 0)
        dwelling.m_factionMask = read_ushort(infile);

    dwelling.m_minLevel = static_cast<signed char>(
        ObjectTypes[object->TypeID].Extra);
    // Native Mac 0x125a3c..0x125a4c stores the subtype into minLevel,
    // then reads it back into maxLevel. Retail shares that single byte;
    // repeating the table lookup gives it two independent source owners.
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

    char padding[3];
    infile->read(padding, 3);

    // Native Mac 0x125b08/0x125b0c stores the faction mask before the zero
    // castle id; retail readObject schedules the two stores in that order.
    dwelling.m_factionMask = static_cast<short>(
        1 << ObjectTypes[object->TypeID].Extra);
    dwelling.m_linkedTownIdentifier = 0;

    dwelling.m_minLevel = read_char(infile);
    dwelling.m_maxLevel = read_char(infile);

    dwelling.m_object = object;
    m_randomDwellings.push_back(dwelling);
}

// Evidence: update_random_generators and the three readers above it
// (read_random_generator, read_randomly_aligned_generator,
// read_randomly_leveled_generator) fit the SoD 3.1 jump table; the readers are
// named for what they leave random.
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
    int alignment;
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
            alignment = gpGame->townExtraPool[townIndex].townType;
        } else {
            alignment = pick_alignment(dwelling->m_factionMask, false);
        }

        level = Random(dwelling->m_minLevel, dwelling->m_maxLevel);
        creature = gDwellingType[alignment][level];

        if (creature == eCreatureStoneGolem) {
            setObjectType(dwelling->m_object, CREATURE_GENERATOR_4, 1, -1);
            newGenerator.genClass = CREATURE_GENERATOR_4;
            generatorType = 1;
        } else {
            generatorType = 80;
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

    // Mac 0x125e58 and Windows 0x502fe1 widen the serialized ID unsigned.
    placeholder.m_heroId = H3_ENUM_DECODE(THeroID, read_uchar(infile));
    if (placeholder.m_heroId
            == t_hero_placeholder::HERO_ID_BY_POWER_RATING) {
        placeholder.m_heroId = eHeroNone;
        placeholder.m_powerRating = read_uchar(infile);
    }

    m_heroPlaceholders.push_back(placeholder);
}

// E:\gamedcs\mapcell.cpp:3290
// The h3m object dispatcher.  Five stream fields land in the object itself -
// x, y, z, a FOUR-byte type index of which only the low word is kept, and
// five discarded bytes - and each of those five reads is checked and returns
// -1.  Everything after that is a switch on the object TYPE, read out of the
// type record the index selects, and every arm of it returns 1: the reads
// inside an arm that are checked at all `break` to that shared 1, they do not
// report failure.

// The switch is a jump table over 5..218 with a 214-entry byte index, and its
// arm order is retail's own source order - the reconstruction keeps it.
// Dreamcast calls the ordinary readBoatData/readShipyardData/
// readHolyGrailData/readShrineData members. Their definitions stay at their
// original mapcell.cpp positions, and Complete expands those calls here.
// No standalone retail slot is needed to preserve those source boundaries.
// Mac retains the placeholder, quest, witch-hut, and random-dwelling
// readers; Complete expands their calls in this dispatcher.

// MINE and LIGHTHOUSE share a compiler-generated tail. Retail calls the three
// dwelling inserts, both quest-guard inserts, and the quest-guard size query;
// natural push_back reproduces all three dwelling count-insert calls without
// pins. All 29 virtual read calls agree; DC's gzread calls are the older file
// API. Complete additionally passes mapVersion and includes the new object
// arms. Keep DC's function-scope count and the five separate
// header-read/result-test statements. SoD 3.1 calls the stream directly
// for x, y and z (0x5ab50a, 0x5ab535, 0x5ab560). Routing those reads
// through scalar readers leaves readWitchHutData out of line once both quest
// readers use get_quest at the test and at the insertion.
// Failed probe (older pinned model): a second `char entry;` for the switch
// arms' byte scratch moves the header reads onto retail's [ebp+0xb] but homes
// `entry` at [ebp-0x4] and grows the frame 0x2c -> 0x30; retail packs that
// scratch into the dead `mapVersion` parameter slot, which no declaration
// reaches.
VA(0x00502e00, 0x832)
DC_ADDRESS(0x0f16c8, 0x454)
MAC_ADDRESS(0x125ebc, 0x3ac)  // order-map: dispatches to all read*Data rows (DC-isomorphic callee set) + CreateBoat 0x4bb250 (readBoatData inlined) + type_quest_guard::read_definition (retail quest path); readHolyGrail/readShrine/readShipyard inlined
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

    // Native Mac 0x125fb0..0x125fcc decodes the map type index with lwbrx.
    count = infile->read(&int_buffer, sizeof(int_buffer));
    if (count < sizeof(int_buffer))
        return -1;
    tempObject.TypeID = static_cast<unsigned short>(int_buffer);

    char padding[5];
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

// DC records char_buffer, ushort_buffer and count at function scope and
// calls gzwrite directly at each of the four rows.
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

// E:\gamedcs\mapcell.cpp:3514
// The h3m object-TYPE record, and the only reader in this compiland that
// draws on TWO streams at once.  The map file carries the record, but the
// PLACEMENT and SHADOW footprints come out of the object's own .msk
// resource, and retail interleaves them: msk mask -> drawCells, stream mask
// -> passableCells, msk mask -> shadowCells, stream mask -> triggerCells.
// Only the stream's two are checked; the resource reads discard their
// result, which is why the msk halves have no error path.

// The resource name is built from the image name IN PLACE, and the way it
// is built is retail's: `_strrev`, overwrite the first three characters
// with "ksm", `_strrev` back. That replaces whatever extension the name
// carried without ever measuring it.

// When the object's own mask is missing, "default.msk" stands in, the
// player is told through a message box, and the function answers 100
// instead of 1; readMapObjects cases on it to collect the offending type
// indices. The caption is the same pooled "Error!" readMapObjects claims,
// written bare here.

// The missing-mask report uses the original object type. Only then
// does the game replace it with m_baseType from the adventure-object
// trait table at 0x660428, a dword at offset eight in each 16-byte row.

// Four of the record's fields are read and thrown away - two 2-byte
// landscape masks into one slot, and the object-group byte before the
// overlay flag - and the record ends with sixteen discarded bytes.

// The full-width type read uses the native enum, then commits only after
// the short-read guard. DC's CObjectType reference, separate int count, and
// char dummy[2] are recorded in Dreamcast. It assigns tempText at
// sp+0x70 to ImageName before reversing it in place. The six bytes
// read into inBuf at sp+0x38 supply each of the four footprint masks.
VA(0x00503780, 0x4C0)
DC_ADDRESS(0x0f1cd8, 0x5f2)
MAC_ADDRESS(0x126478, 0x528)  // order-map: calls _strrev + sprintf + PointToSpriteResource 0x55cf50 x2 + the 0x55d0d0 resource reader x4 (DC call counts match exactly); called by readMapObjects
DC_LOC(3514, 141)
int NewfullMap::readObjectType(TAbstractFile* infile,
                               CObjectType& tempObjectType)
{
    int count;
    int int_buffer;
    char char_buffer;
    char tempText[100] = { 0 };
    int x;
    unsigned char inBuf[6];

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

    char padding[16];
    count = infile->read(padding, sizeof(padding));
    if (count < sizeof(padding))
        return -1;
    if (error)
        return READ_OBJECT_TYPE_DEFAULT_MASK;
    return READ_OBJECT_TYPE_OK;
}

// The final Write returns 1, not 0, on success.
// Written as the /Od SoD 3.1 body (0x5ac2f0): every write's result through
// count.
// Dead in retail (never read; SoD 3.1 /Od 0x5ac2f0, unconfirmed in Complete):
// a hundred-byte tempText, zero-filled and never read (readHeroData and its
// siblings keep the same buffer in retail).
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
    unsigned char outBuf[6];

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

// The trailing byte is normalized to bool, not copied. Like Save, this
// returns 1 on success rather than 0.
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
    unsigned char inBuf[6];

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

// The h3m object-table reader, loadMapObjects' twin - same resize/refill/
// dispose shape for the sprite table, same re-taken subscripts - plus the
// missing-mask reporting the save path has no need of.

// readObjectType answers 100, not 1, when an object's own .msk was missing
// and default.msk stood in.  Every such TYPE index is collected here, and
// then every OBJECT that turns out to reference one is reported by name and
// position.  That is what the file-scope vector below is for, and why it is
// CLEARED on entry rather than merely constructed empty.

VA_COMPGEN(0x00504290, 0x2A, STATIC_DTOR, InvalidPlacementList)
DATA(0x00699690)
std::vector<int> InvalidPlacementList;

// A map can contain several images with the same object class and
// subtype. Clear the base templates' map IDs, then look backwards for
// each matching image and record its index in this map.
//
// Mac 0x1270c0 and Complete 0x5042c0 both run this pass after reading
// the object types from a map or save. Dreamcast has no corresponding
// member. In Chinese SoD the jump for set_base_type_ids lands at 4625,
// between the TObjectCell reverse iterator's postfix ++ (0x5b1d60,
// bucket 4624) and the THeroID customization tree's _Init (0x4a9700,
// bucket 4626). The spelling is inferred together with read_base_types.
//
// Chinese SoD 0x5acc80 reuses both indices and calls string::compare
// after testing Extra. Mac 0x1271fc reloads ObjectTypes in that branch.
// With an unsigned template index VC6 reloads ObjectTypes' first pointer
// third at 0x504408 (99.89%). The signed field restores the first reload.
VA(0x005042c0, 0x1A5)
MAC_ADDRESS(0x1270c0, 0x1b8)  // retail body + two callers: readMapObjects/loadMapObjects; no DC roster row
void NewfullMap::set_base_type_ids()
{
    int i, j;
    for (i = 0; i < ADVENTURE_OBJECT_TRAIT_COUNT; ++i) {
        for (j = 0; j < m_objectTypeTemplates[i].size(); ++j)
            m_objectTypeTemplates[i][j].m_mapTypeId = -1;
    }

    for (i = 0; i < ObjectTypes.size(); ++i) {
        int objectClass = ObjectTypes[i].Type;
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

// DC's long i belongs to the preceding hero-reset loop, absent in Complete.
// These three loading loops use int x, passed directly to
// vector<int>::push_back(const int&). Both count reads use int_buffer, then
// copy to numObjects; count owns read lengths and object-reader status, and
// int v scans invalid placements.
//
// Evidence: Dreamcast's CodeView scopes v to the object loop's block, and
// SoD 3.1 /Od 0x5ace50 frames it last, after oldSprites; it is declared at
// the head of that block rather than in its for (Dreamcast leaves two
// lines, 3900..3901, between the loop and its first statement). With the
// stream's unsigned byte counts converted into count, that body costs 940
// IL tuples, inside the 940..942 for which the game's inline decisions
// hold (943 with v declared in the for: one more size() expanded in the
// sprite resize and oldSprites' _Destroy kept a call, 90.80%).
VA(0x00504470, 0x5C9)
DC_ADDRESS(0x0f2c20, 0x3f6)
MAC_ADDRESS(0x127278, 0x440)  // order-map: calls readObject 0x502e00 + readObjectType 0x503780 + GetSprite 0x55c7b0 + Random x2 (CObject ctor inlined) + progress-bar helpers; $E482-$E485 pair sits just before at 0x104260/0x104290 matching DC link order; EH-bearing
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

// DC separates int_buffer from write/helper status count, records int x and
// calls gzwrite directly.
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

// Neither list read has the `count == 0 -> clear()` arm readBlackBox
// carries: both go straight into resize, which is loadBlackBox's shape.
// DC mapcell.cpp:3974 names distinct int_buffer, count and x locals;
// Both Windows readers copy the old CSprite pointers into a vector of
// resource pointers. SoD calls its subscript at 0x5ad762 and dispatches
// dispose directly at 0x5ad862. Its resize body survives at 0x5b1c70.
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

// The WIDTH index is the outer loop and the height index the inner one,
// which fixes the orientation as heightMap[width][height]. Both loop bounds
// are re-read from the type record on every iteration.

// DC names four CObjectType::_getBitPos calls; Complete inlines them.
// DC joins each pair of mask tests on one line (4032, 4039). SoD 3.1 /Od
// 0x5ada80 skips the whole body for underlays, calls _getBitPos through
// the object type (its discarded subscript call precedes each position)
// and tests the masks one at a time: VC6 /Od materializes a logical operand
// paired with a bitset reference temporary, which the SoD body never does.
//
// Evidence: Dreamcast's signature is (const CObject &obj, char (&map)[8][6])
// and the SoD jump at 0x5ada80 fits only that decorated name (bucket 3662
// of 3662..3662).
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

// DC record 0x30b7 declares four-bit char CellX at bit 0 and CellY at bit 4,
// read signed for the 47 - row*8 - col index.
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
        if (sprite->GetNumFrames(0) > 1)
            thisCell.Animated = 1;
    }

    for (pos = list.rbegin(); pos != list.rend(); pos++) {
        const CObject& object = Objects[pos->ObjectIndex];
        const CObjectType& object_type = ObjectTypes[object.TypeID];
        if (object_type.TriggerMask[CObjectType::_getBitPos(pos->CellX, pos->CellY)]) {
            thisCell.object_type_index = pos->ObjectIndex;
            thisCell.type = object_type.Type;
            thisCell.is_trigger = 1;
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

// Read's placement pass owns this ordinary helper; the int loop variable is
// compared with vector::size() as in DC.
DC_ADDRESS(0x0f4740, 0x50)
MAC_ADDRESS(0x128708, 0x5c)
DC_LOC(4404, 14)
int NewfullMap::placeObjects()
{
    for (int x = 0; x < Objects.size(); ++x)
        PlaceObject(x, true);
    return 0;
}

// Evidence: the SoD jump table names the two broadcasts and the quest
// virtuals they call hero_defeated(THeroID, int) and
// monster_defeated(type_point, int): six jumps fit (0x5aed50, 0x5aedd0,
// type_quest 0x65d190 and 0x65d1b0, type_defeat_hero_quest 0x65eb10,
// type_monster_quest 0x65f290), none fits an int hero id.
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

// The base types come from objects.txt. Each template keeps a slot for
// the ID assigned by set_base_type_ids when a map is opened.
//
// Chinese SoD 0x5aee50 places this method between the TShipWindow and
// TTavernWindow destructors at 0x6ebd10 and 0x6f3470. The inferred
// public read_base_types gives bucket 3009 in 3009..3010.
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

// The two callers pass MONSTER and a creature ID. Chinese SoD 0x5aeff0
// indexes the matching vector at +0xdc and returns the element address
// in EAX. The inferred name with CObjectType* and TAdventureObjectType
// gives 3742 in the jump interval 3741..3743.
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

// game::InsertObject's helper reverse-scans m_objectTypeTemplates[objectType] for
// the record matching `objectIndex` (its m_extra) and, when terrain != -1,
// recommended for `terrain` (its mask bit). If the matched record has no
// resolved ObjectTypes index yet (m_mapTypeId < 0), it appends a copy
// to ObjectTypes and its sprite to Sprites and records the new index,
// then writes the resolved index into object->TypeID.
// No direct DC counterpart; Complete retains both vector count-insert
// calls. There is no missing-record failure branch; the caller must supply
// a match.
VA(0x00505f20, 0x157)
MAC_ADDRESS(0x128a2c, 0x158)  // linkorder + this@+0xdc=objectTypeIndex; caller game::InsertObject, retail-only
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

// SoD 0x5af280 places the default constructor beside the conversion
// constructor, after NewfullMap::setObjectType.
CObjectType::CObjectType()
{
}

// NewfullMap::read_base_types converts each objects.txt row
// from the map editor's template to the runtime object type here.

// The four 48-cell masks are transposed cell by cell through the class's own
// _getBitPos(x, y) = 47 - y * 8 - x.

// The image name, sizes, four masks, recommended-terrain mask, type, subtype
// and underlay flag cross here. hasTrigger, triggerCell, slotCategory and
// terrainMask stay with the editor template.
// Complete-only conversion constructor: retail 0x506080 constructs the
// string and five masks, then copies the editor template's runtime fields.
// Controls: equivalent reversed-grid _getBitPos arithmetic and signed/long
// position locals produced no constructor gain across nine source states.
// DC CObjectType fieldlist 0x309c (class 0x309b) declares only the generated
// default/copy constructors (attributes 0x103), with no editor-template overload.
// Lane A r4: retail CALLS bitset<48>::test for the draw and passable cells
// and expands it (with _Xran) for shadow and trigger; set is always called.
// Caller cb 454 floors the /Ob2 budget at 1000, so a direct depth-1 test
// (cb 58, budget 956) cannot be refused: retail's test sits at depth >= 2,
// where budget/remaining grows as the cell's later candidates are consumed.
// Retail also keeps the tested position (esi = 0x2f - 8y - x, recomputed)
// apart from the strength-reduced set position (edi), so the two positions
// are not one shared `pos` expression. Source-mask subscripts assigned
// reference-to-reference (test at depth 3) fall to 41.91%.
// Lane A r5: that form for draw/passable only refuses both tests at depth 3
// (budgets 31/34) and calls set, as retail does, but the shadow/trigger
// _Xran<48> then expands at 70/71 (retail calls it; needs <= 64, one or two
// more candidates after each test) and the terrain loop still calls
// test<10> (52 < 58) and expands set<10> (155), the reverse of retail
// (44.72%). Not adopted.
// Canonical const cell queries now own each source mask lookup and its
// coordinate mapping. Template mask and metadata storage is private;
// existing setters own their updates. The terrain copy reads Loki's const
// getRecommendedTerrainMask() through its subscript: that one more inline
// site divides the passable test's nested budget below its cost, so draw and
// passable call test while shadow and trigger expand it, as retail does
// (77.93% -> 85.24%; the project-named isRecommendedTerrain query and a
// direct .test(terrain) on the mask (65.93%) do not). The destination
// position is a signed local: retail strength-reduces it apart from the
// unsigned query positions (edi versus esi), which an unsigned pos shared
// with them through CSE (85.24% -> 100%). Failed probe: a _getBitPos call in
// each destination subscript instead of the local (62.81%).
// Const-reference input is inferred from the sole caller converting an
// existing table record, with no writes or nullable-source path.
// SoD 3.1 /Od 0x5af330 declares x, y and pos ahead of the body and reuses
// pos as the terrain copy's index.
VA(0x00506080, 0x1D4)
MAC_ADDRESS(0x128be8, 0x1c4)  // sole caller NewfullMap::read_base_types, retail-only
CObjectType::CObjectType(const TObjectType& source)
{
    unsigned x;
    unsigned y;
    int pos;

    ImageName = source.getImageName();
    Width = source.getWidth();
    Height = source.getHeight();

    for (y = 0; y < 6; y++) {
        for (x = 0; x < 8; x++) {
            pos = _getBitPos(x, y);
            PlacementMask[pos] = source.getBCellPlaced(x, y);
            PassableMask[pos] = source.getBCellPassable(x, y);
            ShadowMask[pos] = source.getBCellShadow(x, y);
            TriggerMask[pos] = source.getBCellTrigger(x, y);
        }
    }

    // Mac 0x128d4c..0x128d6c tests and sets each terrain bit. The const
    // source's const mask subscript reads it without a mutable proxy.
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

// COMDAT pairing: bitset10::set.
VA_COMPGEN(0x00506820, 0x60, BITSET_SET, bitset10)

// COMDAT pairing: vector<type_quest*>::clear.
VA_COMPGEN(0x0048b4a0, 0x3D, VECTOR_CLEAR, type_quest)

// COMDAT pairing: bitset<48>::_Tidy.
VA_COMPGEN(0x004e66c0, 0x28, BITSET_TIDY, Bitset48)
