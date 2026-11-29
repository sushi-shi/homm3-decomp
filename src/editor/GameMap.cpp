// GameMap.cpp - the map model (h3maped object from 0x41e5c5; Loki h3maped
// object 12). TGameMap and TGameMap::TLayer forward to their copy-on-write
// implementations, which this file defines.
//
// Ported so far: the first anonymous helper and the layer's cell lookup.
#include "editor/stdafx.h"

#include <assert.h>
#include <ctype.h>
#include <stdlib.h>
#include <algorithm>
#include <limits>
#include <map>
#include <memory>
#include <vector>

#include "va.h"
#include "artifact.h"
#include "herotraits.h"
#include "editor/Array.h"
#include "editor/BitsetIterator.h"
#include "const_bitset_iterator.h"
#include "editor/BlackBox.h"
#include "editor/Event.h"
#include "editor/GameMap.h"
#include "editor/GameObject.h"
#include "editor/Generator.h"
#include "editor/GameMapHeader.h"
#include "editor/Hero.h"
#include "editor/MapEditorText.h"
#include "editor/Monster.h"
#include "editor/ObjectSpecializations.h"
#include "editor/Quest.h"
#include "editor/QuestGuard.h"
#include "editor/QuestLocation.h"
#include "editor/RawStream.h"
#include "editor/RawStreamWriteValue.h"
#include "editor/SeersHut.h"
#include "TilePoint.h"
#include "editor/TimedEvent.h"
#include "UniqueSet.h"
#include "editor/Town.h"
#include "editor/VictoryCondition.h"
#include "retailobjecttype.h"

// The reserved bytes after each object record and after the map's header,
// and the zeros that end the map file. Loki's GameMap.o keeps three
// four-byte objects 5, 31, 124 in its .rodata (image 0x357fd8), so the
// file-scope constants are proven; no symbol or assert names them, and the
// spellings (after Loki's proven kNum... constants) are ours.
const unsigned int kNumObjectReserved = 5;
const unsigned int kNumMapReserved = 31;
const unsigned int kNumMapTrailer = 124;

// A cell's flips in the map file's flags byte, and the beach border the
// file keeps for the game: seven one-byte objects that follow the three
// counts in Loki's .rodata (names ours, as above).
const unsigned char kCellHFlipped = 0x01;
const unsigned char kCellVFlipped = 0x02;
const unsigned char kCellRiverHFlipped = 0x04;
const unsigned char kCellRiverVFlipped = 0x08;
const unsigned char kCellRoadHFlipped = 0x10;
const unsigned char kCellRoadVFlipped = 0x20;
const unsigned char kCellBeachBorder = 0x40;

namespace {

// The Shadow of Death artifact before Armageddon's Blade (the shared
// artifact enum has no enumerator for it).
const unsigned int kArtifactVialOfDragonBlood = 127;

VA(0x0041e799, 0x92)
bool isBeachBorder(const TGameMap::TLayer& layer, const TTilePoint& loc)
{
    if (layer.getCell(loc).getTerrainType() == eTerrainWater)
        return false;
    bool abAdjacent[TILE_DIR_COUNT];
    computeAdjacentDirs(layer.getWidth(), layer.getHeight(), loc.x(), loc.y(), abAdjacent);
    for (unsigned int dir = 0; dir < TILE_DIR_COUNT; dir++) {
        if (!abAdjacent[dir])
            continue;
        TTilePoint adjLoc = TPoint<int>(loc) + akAdjOffset[dir];
        if (layer.getCell(adjLoc).getTerrainType() == eTerrainWater)
            return true;
    }
    return false;
}

// The height of each placed cell of an object: an underlay lies at 0,
// anything else rises by one per row from its front, and a passable cell
// that continues a blocked one to its left takes that cell's height.
VA(0x0041e84b, 0xca)
void constructObjectHeightMap(const TGameObject& obj, unsigned int (&heightMap)[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT])
{
    for (unsigned int x = 0; x < obj.getWidth(); x++) {
        unsigned int height = obj.getBUnderlay() ? 0 : 1;
        unsigned int y = 0;
        for (;;) {
            if (obj.getBCellPlaced(x, y))
                heightMap[x][y] = height;
            if (++y >= obj.getHeight())
                break;
            if (!obj.getBUnderlay()) {
                if (obj.getBCellPassable(x, y)) {
                    if (x > 0 && !obj.getBCellPassable(x - 1, y))
                        height = heightMap[x - 1][y];
                    else
                        height++;
                } else {
                    if (obj.getBCellPassable(x, y - 1))
                        height = 1;
                    else
                        height++;
                }
            }
        }
    }
}

// The object types the map caps: each info's type, its ordinal in the
// bookkeeping's counts and its cap. Complete lets up to four types share
// one cap (one info), so the map keys every type to its shared info.
struct TCappedObjectTypeInfo {
    TCappedObjectTypeInfo(int type, unsigned int ordinal, unsigned int cap)
        : m_type(type), m_ordinal(ordinal), m_cap(cap) {}

    int m_type;
    unsigned int m_ordinal;
    unsigned int m_cap;
};

class TCappedObjectTypeInfoMap : public std::map<int, const TCappedObjectTypeInfo*> {
public:
    TCappedObjectTypeInfoMap();

    unsigned int getNumInfos() const { return _m_aInfo.size(); }

private:
    std::vector<TCappedObjectTypeInfo> _m_aInfo;
};

// Built on first use (h3maped 0x4226d8).
inline const TCappedObjectTypeInfoMap& getCappedObjectTypeInfoMap()
{
    DATA_COMPGEN_GUARD(0x005aa6b3, cappedObjectTypeInfoMapGuard, s_map)
    DATA(0x005aa6c0) static const TCappedObjectTypeInfoMap s_map;
    return s_map;
}

// One type and its cap.
struct TCappedObjectType {
    int m_type;
    unsigned int m_cap;
};

// Types sharing one cap.
template<unsigned int N>
struct TCappedObjectTypeGroup {
    int m_aType[N];
    unsigned int m_cap;
};

DATA(0x00535128)
static const TCappedObjectType akCappedObjectTypes[] = {
    { EVENT, 200 },
    { BLACK_BOX, 200 },
    { OBELISK, 48 },
    { BOAT, 64 },
    { TRAINING_GROUNDS, 32 },
    { DEFENSE_TOWER, 32 },
    { GARDEN_OF_REVELATION, 32 },
    { MERC_CAMP, 32 },
    { POWER_SCHOOL, 32 },
    { TREE_OF_KNOWLEDGE, 32 },
    { LIBRARY, 32 },
    { ARENA, 32 },
    { MAGIC_SCHOOL, 32 },
    { WAR_SCHOOL, 32 },
    { SIREN, 32 },
    { MYSTICAL_GARDEN, 32 },
    { MAGIC_SPRING, 32 },
    { DEAD_GUY, 32 },
    { LEAN_TO, 32 },
    { SEER, 48 },
    { BLACK_MARKET, 32 },
};

DATA(0x005351d0)
static const TCappedObjectTypeGroup<2> akCappedObjectTypePairs[] = {
    { { SIGN, OCEAN_BOTTLE }, 128 },
    { { GARRISON, GARRISON2 }, 48 },
};

DATA(0x005351e8)
static const TCappedObjectTypeGroup<3> kCappedMineTypes = { { MINE, LIGHTHOUSE, ABANDONED_MINE }, 144 };

DATA(0x005351f8)
static const TCappedObjectTypeGroup<5> kCappedGeneratorTypes = {
    { CREATURE_GENERATOR_1, CREATURE_GENERATOR_4, RANDOM_DWELLING_LVL, RANDOM_DWELLING_FACTION,
      RANDOM_DWELLING },
    144
};

// Loki builds each info through its constructor (Loki GameMap.cpp 150);
// Complete adds the type. Retail resets the ordinal before keying the shared
// infos and discards every insertion result. The ordinal is a plain int (no
// native type; an unsigned counter leaves two result-pair constructors out of
// line, int one, 85.94% -> 91.55%). Residual: retail reads each row's type
// before its cap and expands the remaining insertion result pair; aggregate
// infos and (void) casts recover both, but Loki has neither. The tables'
// end-address names also differ. No gain: ctor parameter order or body
// assignments, no row references, loop-step ordinal increments, a for-init
// counter, an out-of-class ctor, this->insert, inline sizeof bounds.
VA(0x0041e98d, 0x28d)
TCappedObjectTypeInfoMap::TCappedObjectTypeInfoMap()
{
    const unsigned int kNumSingles = sizeof(akCappedObjectTypes) / sizeof(akCappedObjectTypes[0]);
    const unsigned int kNumPairs = sizeof(akCappedObjectTypePairs) / sizeof(akCappedObjectTypePairs[0]);
    _m_aInfo.reserve(kNumSingles + kNumPairs + 2);
    int ordinal = 0;
    unsigned int i;
    for (i = 0; i < kNumSingles; i++) {
        const TCappedObjectType& type = akCappedObjectTypes[i];
        _m_aInfo.push_back(TCappedObjectTypeInfo(type.m_type, ordinal++, type.m_cap));
    }
    for (i = 0; i < kNumPairs; i++) {
        const TCappedObjectTypeGroup<2>& type = akCappedObjectTypePairs[i];
        _m_aInfo.push_back(TCappedObjectTypeInfo(type.m_aType[0], ordinal++, type.m_cap));
    }
    _m_aInfo.push_back(TCappedObjectTypeInfo(kCappedMineTypes.m_aType[0], ordinal++, kCappedMineTypes.m_cap));
    _m_aInfo.push_back(TCappedObjectTypeInfo(kCappedGeneratorTypes.m_aType[0], ordinal++, kCappedGeneratorTypes.m_cap));

    ordinal = 0;
    for (i = 0; i < kNumSingles; i++)
        insert(value_type(akCappedObjectTypes[i].m_type, &_m_aInfo[ordinal++]));
    for (i = 0; i < kNumPairs; i++, ordinal++) {
        insert(value_type(akCappedObjectTypePairs[i].m_aType[0], &_m_aInfo[ordinal]));
        insert(value_type(akCappedObjectTypePairs[i].m_aType[1], &_m_aInfo[ordinal]));
    }
    insert(value_type(kCappedMineTypes.m_aType[0], &_m_aInfo[ordinal]));
    insert(value_type(kCappedMineTypes.m_aType[1], &_m_aInfo[ordinal]));
    insert(value_type(kCappedMineTypes.m_aType[2], &_m_aInfo[ordinal]));
    ordinal++;
    insert(value_type(kCappedGeneratorTypes.m_aType[0], &_m_aInfo[ordinal]));
    insert(value_type(kCappedGeneratorTypes.m_aType[1], &_m_aInfo[ordinal]));
    insert(value_type(kCappedGeneratorTypes.m_aType[2], &_m_aInfo[ordinal]));
    insert(value_type(kCappedGeneratorTypes.m_aType[3], &_m_aInfo[ordinal]));
    insert(value_type(kCappedGeneratorTypes.m_aType[4], &_m_aInfo[ordinal]));
}

// The first edition that has the object's type: Armageddon's Blade added
// the types from 165 and some subtypes (artifacts from 127, the eighth
// town, the Conflux dwellings, hero classes and monsters); Shadow of Death
// the types from 222, the combination artifacts from 129 and the new
// monoliths. Retail has no setcc: each case returns only its newer edition
// and breaks to one shared ROE return. Case order decides which copy of each
// shared return survives: with the one-way monolith case closing the switch
// VC6 keeps retail's SoD return in the monolith case and the AB one at the
// top guard (elsewhere it keeps the SoD return at the top guard, and some
// other orders also move the AB tail). Nested guards, else-if
// guards, break-first monolith cases, one grouped monolith case and a named
// result (inlined away) all lose ground.
VA(0x0041ec1f, 0x79)
EGameVersion getRequiredVersion(const TObjectType& objType)
{
    if (objType.getType() >= CLOVER_FIELD_2)
        return GAME_VERSION_SOD;
    if (objType.getType() >= MAX_EVENT_TYPE)
        return GAME_VERSION_AB;
    switch (objType.getType()) {
    case CREATURE_GENERATOR_1:
        if (objType.getExtra() >= 59)
            return GAME_VERSION_AB;
        break;
    case HERO:
        if (objType.getExtra() >= 16)
            return GAME_VERSION_AB;
        break;
    case LITH_TWOWAY:
        if (objType.getExtra() >= 3)
            return GAME_VERSION_SOD;
        break;
    case MONSTER:
        if (objType.getExtra() >= 118)
            return GAME_VERSION_AB;
        break;
    case TOWN:
        if (objType.getExtra() >= 8)
            return GAME_VERSION_AB;
        break;
    case ARTIFACT:
        if (objType.getExtra() >= 129)
            return GAME_VERSION_SOD;
        if (objType.getExtra() >= 127)
            return GAME_VERSION_AB;
        break;
    case LITH_ONEWAY_ENTRANCE:
    case LITH_ONEWAY_EXIT:
        if (objType.getExtra() >= 3)
            return GAME_VERSION_SOD;
        break;
    }
    return GAME_VERSION_ROE;
}

// The kinds of object the map's conditions name; the reconstructions pass
// them to the layers' searches (isTown h3maped 0x41fe17, isHeroOrTown
// 0x4296c9, isMonster 0x4296a8).
inline bool isTown(const TGameObject& obj)
{
    return dynamic_cast<const TTown*>(&obj) != NULL;
}

inline bool isHero(const TGameObject& obj)
{
    return dynamic_cast<const TBasicHero*>(&obj) != NULL;
}

inline bool isMonster(const TGameObject& obj)
{
    return dynamic_cast<const TMonster*>(&obj) != NULL;
}

inline bool isHeroOrTown(const TGameObject& obj)
{
    return isHero(obj) || isTown(obj);
}

}  // namespace

// A layer's cells in the map file (defined with the layer, 0x42b7e8).
void readCellData(TRawIStream& stream, TGameMap::TLayer* pLayer);
void writeCellData(TRawOStream& stream, const TGameMap::TLayer& layer);

// The object kinds the map keeps books on, the most derived first. Each
// link of a dispatch over the list tries one kind with a dynamic_cast and
// otherwise hands the object on with a null pointer to the rest of the
// list (h3maped's additions 0x434073..0x439dd4, removals 0x434989..0x439e19).
template <class THead, class TTail>
struct TObjectTypeList {
};

struct TNoObjectTypes {
};

typedef TObjectTypeList<THolyGrail,
        TObjectTypeList<TAbstractRandomlyAlignedGenerator,
        TObjectTypeList<TLinkableObject,
        TObjectTypeList<TQuestLocation, TNoObjectTypes> > > > TObjectTypesAfterTown;
typedef TObjectTypeList<TTown, TObjectTypesAfterTown> TObjectTypesFromTown;
typedef TObjectTypeList<THeroPlaceholder,
        TObjectTypeList<TRandomHero,
        TObjectTypeList<TNonRandomHero,
        TObjectTypeList<TPrison, TObjectTypesFromTown> > > > TBookkeptObjectTypes;

// The map's implementation: so far only the dimension of each size.
class TGameMap::_TImpl {
public:
    class _TGetVictoryConditionDataFunc;
    class _TGetLossConditionDataFunc;
    class _TVictoryConditionValidater;
    class _TLossConditionValidater;

    static void streamObject(streambuf* pStreamBuf, const TGameObject& obj);

    // The caps the failures report (h3maped 0x41ec98: 156 heroes; 0x41ecb8:
    // 48 towns).
    enum { s_kMaxHeroesOnMap = 156, s_kMaxTownsOnMap = 48, s_kMaxHeroesPerPlayer = 8 };
    enum { s_kMaxNameLen = 30, s_kMaxDescLen = 300, s_kMaxRumors = 30 };

    static const unsigned int _s_akDimension[TGameMap::s_kNumSizes];
    // The factory every map creates its objects with (TGameMap::
    // setObjectFactory).
    static const TObjectFactory* _s_pObjectFactory;

    _TImpl(TClient* pClient, EGameVersion version, TSize size, bool bTwoLayer);
    _TImpl(TClient* pClient, EGameVersion version, streambuf* pStreamBuf, int fileVersion);
    ~_TImpl();

    void importText(istream* pIStream);
    void exportText(ostream* pOStream) const;
    void save(streambuf* pStreamBuf) const;

    TLayer* getPLayer(unsigned int num) { return &_m_aLayer[num]; }
    TLayer* getPLayer(bool bSecondLayer);
    const TLayer* getPLayer(unsigned int num) const { return &_m_aLayer[num]; }
    const TLayer* getPLayer(bool bSecondLayer) const { return getPLayer(bSecondLayer ? 1U : 0U); }
    const TLayer& getLayer(bool bSecondLayer) const { return *getPLayer(bSecondLayer); }
    const TLayer& getLayer(unsigned int num) const { return *getPLayer(num); }
    EGameVersion getVersion() const { return _m_version; }
    unsigned int getWidth() const { return _s_akDimension[_m_size]; }
    unsigned int getHeight() const { return _s_akDimension[_m_size]; }
    bool isTwoLayer() const { return _m_bTwoLayer; }
    const TGameObject* getPObject(bool bSecondLayer, unsigned int objID) const;
    const TGameObject* getPObject(const TMapObjectRef& objRef) const
    {
        return getPObject(objRef.getBSecondLayer(), objRef.getObjectID());
    }
    TTilePoint getObjectLoc(bool bSecondLayer, unsigned int objID) const
    {
        return getLayer(bSecondLayer).getObjectLoc(objID);
    }
    TMapObjectRef getLinkableObjectRef(int linkID) const { return _m_paLinkableObjectRef->find(linkID)->second; }

    const string& getName() const { return _m_pProperties->m_name; }
    void setName(const string& newName);
    const string& getDesc() const { return _m_pProperties->m_desc; }
    void setDesc(const string& newDesc);
    TDifficulty getDifficulty() const { return _m_pProperties->m_difficulty; }
    void setDifficulty(TDifficulty newDifficulty) { _m_pProperties->m_difficulty = newDifficulty; }
    unsigned int getMaxHeroLevel() const { return _m_pProperties->m_maxHeroLevel; }
    void setMaxHeroLevel(unsigned int newMaxHeroLevel) { _m_pProperties->m_maxHeroLevel = newMaxHeroLevel; }
    const TArray<TPlayerInfo, kNumPlayers>& getPlayers() const { return *_m_pProperties->m_paPlayer; }
    void setPlayers(const TArray<TPlayerInfo, kNumPlayers>& newPlayers);
    const TTeamInfo& getTeamInfo() const { return *_m_pProperties->m_pTeamInfo; }
    void setTeamInfo(const TTeamInfo& newTeamInfo);
    const vector<TRumor>& getRumors() const { return *_m_pProperties->m_paRumor; }
    void setRumors(const vector<TRumor>& newRumors);
    const vector<TTimedEvent>& getTimedEvents() const { return *_m_pProperties->m_paTimedEvent; }
    void setTimedEvents(const vector<TTimedEvent>& newTimedEvents);
    const TVictoryCondition* getPVictoryCondition() const { return _m_pProperties->m_pVictoryCondition.get(); }
    void setVictoryCondition(auto_ptr<TVictoryCondition> pNewVictoryCondition);
    const TLossCondition* getPLossCondition() const { return _m_pProperties->m_pLossCondition.get(); }
    void setLossCondition(auto_ptr<TLossCondition> pNewLossCondition);
    const bitset<kNumHeroes>& getDisabledHeroes() const { return _m_pProperties->m_disabledHeroes; }
    void setDisabledHeroes(const bitset<kNumHeroes>& newMask) { _m_pProperties->m_disabledHeroes = newMask; }
    const bitset<kNumArtifacts>& getDisabledArtifacts() const { return _m_pProperties->m_disabledArtifacts; }
    void setDisabledArtifacts(const bitset<kNumArtifacts>& newMask)
    {
        _m_pProperties->m_disabledArtifacts = newMask;
    }
    const bitset<kNumSpells>& getDisabledSpells() const { return _m_pProperties->m_disabledSpells; }
    void setDisabledSpells(const bitset<kNumSpells>& newMask) { _m_pProperties->m_disabledSpells = newMask; }
    const bitset<kNumSecSkills>& getDisabledSkills() const { return _m_pProperties->m_disabledSkills; }
    void setDisabledSkills(const bitset<kNumSecSkills>& newMask) { _m_pProperties->m_disabledSkills = newMask; }
    const THeroPrototype& getHeroPrototype(THeroID heroID) const { return (*_m_pProperties->m_aHeroPrototype)[heroID]; }
    void setHeroPrototype(THeroID heroID, const THeroPrototype& newPrototype);
    bool isPlayerPresent(TPlayer player) const { return _m_apPlayerBookkeeping[player]->m_numUnits > 0; }
    unsigned int getNumPlayableSlots() const { return _m_pBookkeeping->m_numPlayableSlots; }

    TMapLayerObjectID placeObject(bool bSecondLayer, auto_ptr<TGameObject> pObj, const TTilePoint& loc,
                                  TTileExtent* pUpdatedExtent);
    void removeObject(bool bSecondLayer, unsigned int objID, TTileExtent* pUpdatedExtent);
    TMapLayerObjectID insertObject(bool bSecondLayer, auto_ptr<TGameObject> pObj, const TTilePoint& loc);
    void eraseObject(bool bSecondLayer, unsigned int objID);
    void floatObject(bool bSecondLayer, unsigned int objID, TTileExtent* pUpdatedExtent);
    void unfloatObject(bool bSecondLayer, unsigned int x, unsigned int y, TTileExtent* pUpdatedExtent);
    void removeFloatingObject(bool bSecondLayer);
    bool onTerrainTypeChanged(bool bSecondLayer, unsigned int x, unsigned int y, TTerrainType oldTerrainType,
                              TTileExtent* pUpdatedExtent);
    void setPlaceholderHeroID(bool bSecondLayer, unsigned int objID, THeroID newHeroID);
    void clearPlaceholderHeroID(bool bSecondLayer, unsigned int objID);
    void setPlaceholderOwner(bool bSecondLayer, unsigned int objID, TPlayer newOwner);
    void setHeroID(bool bSecondLayer, unsigned int objID, THeroID newHeroID);
    void setHeroOwner(bool bSecondLayer, unsigned int objID, TPlayer newOwner);
    void setVisitingHero(const THero* pHero, bool bSecondLayer, unsigned int objID);
    void removeVisitingHero(bool bSecondLayer, unsigned int objID);
    void setTownOwner(TPlayer newOwner, bool bSecondLayer, unsigned int objID);
    void linkGeneratorToTown(const TMapObjectRef& generatorRef, const TMapObjectRef& townRef);
    void unlinkGenerator(const TMapObjectRef& generatorRef);
    void setQuest(const TMapObjectRef& questLocationRef, auto_ptr<TQuest> pQuest);
    void clearQuest(const TMapObjectRef& questLocationRef);
    void removeSecondLayer();
    void addSecondLayer();
    void setVersion(EGameVersion newVersion);
    const TLinkableObject* getPLinkableObject(int linkID) const;
    auto_ptr<TGameObject> createObject(const TObjectType& objType, TPlayer owner) const;
    bool canCreate(const TObjectType& objType, TPlayer player) const;
    auto_ptr<TGameObject> reconstructObject(streambuf* pStreamBuf, int version) const;
    set<THeroID> getAvailableHeroesInClass(THeroClass heroClass) const;

    bitset<kNumHeroes> getHeroesOnMap() const { return _m_pBookkeeping->m_heroesOnMap; }
    bitset<kNumPlayers> getAvailableHeroOwnersMask() const;
    const set<TMapObjectRef>& getPlayerTownRefs(TPlayer player) const
    {
        return _m_apPlayerBookkeeping[player]->m_townRefs;
    }
    unsigned int getNumTownsOnMap() const { return _m_pBookkeeping->m_numTowns; }
    bool isGrailOnMap() const { return _m_pBookkeeping->m_bGrailPlaced; }
    unsigned int getNumObelisksOnMap() const;
    TPlayerInfo::TTownTypes getDefaultTownTypes(TPlayer player) const;

    bool isValidPlacement(const TGameObject& obj, bool bSecondLayer, unsigned int x, unsigned int y) const
    {
        return _isValidPlacement(getLayer(bSecondLayer), obj, x, y);
    }

    static bool _isValidPlacement(const TLayer& layer, const TGameObject& obj, unsigned int x, unsigned int y);
    static bool _isValidShipyardPlacement(const TLayer& layer, const TGameObject& shipyard, unsigned int x,
                                          unsigned int y);

    bool _isOnMap(const TGameObject& obj, unsigned int x, unsigned int y) const;
    void _removeObjectHelper(bool bSecondLayer, unsigned int objID);

    // Placement dispatches over the same kinds: each kind's checks may
    // adjust or refuse the new object before the layer takes it, and the
    // books follow; a failed placement deletes the object.
    template <class TObject, class TRest>
    TMapLayerObjectID _placeObject(bool bSecondLayer, TGameObject* pObj, const TTilePoint& loc,
                                   TTileExtent* pUpdatedExtent, TObjectTypeList<TObject, TRest>*)
    {
        TObject* pTypedObj = dynamic_cast<TObject*>(pObj);
        if (pTypedObj != NULL)
            return _placeTypedObject(bSecondLayer, pTypedObj, loc, pUpdatedExtent);
        return _placeObject(bSecondLayer, pObj, loc, pUpdatedExtent, static_cast<TRest*>(NULL));
    }
    TMapLayerObjectID _placeObject(bool bSecondLayer, TGameObject* pObj, const TTilePoint& loc,
                                   TTileExtent* pUpdatedExtent, TNoObjectTypes*)
    {
        return _placeTypedObject(bSecondLayer, pObj, loc, pUpdatedExtent);
    }
    template <class TObject>
    TMapLayerObjectID _placeTypedObject(bool bSecondLayer, TObject* pObj, const TTilePoint& loc,
                                        TTileExtent* pUpdatedExtent)
    {
        TMapLayerObjectID objID;
        try {
            objID = _placeNewObject(bSecondLayer, pObj, loc, pUpdatedExtent);
        } catch (...) {
            delete pObj;
            throw;
        }
        _onObjectAdded(dynamic_cast<const TObject*>(getLayer(bSecondLayer).getPObject(objID)), bSecondLayer, objID);
        return objID;
    }
    // A town brings its visiting hero along.
    TMapLayerObjectID _placeTypedObject(bool bSecondLayer, TTown* pTown, const TTilePoint& loc,
                                        TTileExtent* pUpdatedExtent);
    TMapLayerObjectID _placeNewObject(bool bSecondLayer, TGameObject* pObj, const TTilePoint& loc,
                                      TTileExtent* pUpdatedExtent);
    TMapLayerObjectID _placeNewObject(bool bSecondLayer, TBasicHero* pHero, const TTilePoint& loc,
                                      TTileExtent* pUpdatedExtent);
    TMapLayerObjectID _placeNewObject(bool bSecondLayer, THeroPlaceholder* pPlaceholder, const TTilePoint& loc,
                                      TTileExtent* pUpdatedExtent);
    TMapLayerObjectID _placeNewObject(bool bSecondLayer, TRandomHero* pHero, const TTilePoint& loc,
                                      TTileExtent* pUpdatedExtent)
    {
        _assignUniqueLinkID(pHero);
        return _placeNewObject(bSecondLayer, static_cast<TBasicHero*>(pHero), loc, pUpdatedExtent);
    }
    TMapLayerObjectID _placeNewObject(bool bSecondLayer, TNonRandomHero* pHero, const TTilePoint& loc,
                                      TTileExtent* pUpdatedExtent);
    TMapLayerObjectID _placeNewObject(bool bSecondLayer, TPrison* pPrison, const TTilePoint& loc,
                                      TTileExtent* pUpdatedExtent);
    TMapLayerObjectID _placeNewObject(bool bSecondLayer, TTown* pTown, const TTilePoint& loc,
                                      TTileExtent* pUpdatedExtent);
    TMapLayerObjectID _placeNewObject(bool bSecondLayer, THolyGrail* pHolyGrail, const TTilePoint& loc,
                                      TTileExtent* pUpdatedExtent);
    TMapLayerObjectID _placeNewObject(bool bSecondLayer, TAbstractRandomlyAlignedGenerator* pGenerator,
                                      const TTilePoint& loc, TTileExtent* pUpdatedExtent);
    TMapLayerObjectID _placeNewObject(bool bSecondLayer, TLinkableObject* pLinkable, const TTilePoint& loc,
                                      TTileExtent* pUpdatedExtent)
    {
        _assignUniqueLinkID(pLinkable);
        return _placeNewObject(bSecondLayer, static_cast<TGameObject*>(pLinkable), loc, pUpdatedExtent);
    }
    TMapLayerObjectID _placeNewObject(bool bSecondLayer, TQuestLocation* pQuestLocation, const TTilePoint& loc,
                                      TTileExtent* pUpdatedExtent);
    void _assignUniqueLinkID(TLinkableObject* pLinkable) const;

    template <class TObject, class TRest>
    void _onObjectAdded(const TGameObject& obj, bool bSecondLayer, unsigned int objID,
                        TObjectTypeList<TObject, TRest>*)
    {
        if (const TObject* pObj = dynamic_cast<const TObject*>(&obj))
            _onObjectAdded(pObj, bSecondLayer, objID);
        else
            _onObjectAdded(obj, bSecondLayer, objID, static_cast<TRest*>(NULL));
    }
    // A town brings its visiting hero along.
    void _onObjectAdded(const TGameObject& obj, bool bSecondLayer, unsigned int objID, TObjectTypesFromTown*);
    void _onObjectAdded(const TGameObject& obj, bool bSecondLayer, unsigned int objID, TNoObjectTypes*)
    {
        _onGeneralObjectAdded(obj, bSecondLayer, objID);
    }
    void _onObjectAdded(const THeroPlaceholder* pPlaceholder, bool bSecondLayer, unsigned int objID)
    {
        _onHeroPlaceholderAdded(pPlaceholder, bSecondLayer, objID);
    }
    void _onObjectAdded(const TRandomHero* pHero, bool bSecondLayer, unsigned int objID)
    {
        _onRandomHeroAdded(pHero, bSecondLayer, objID);
    }
    void _onObjectAdded(const TIdentifiedHero* pHero, bool bSecondLayer, unsigned int objID)
    {
        _onIdentifiedHeroAdded(pHero, bSecondLayer, objID);
    }
    void _onObjectAdded(const THolyGrail* pHolyGrail, bool bSecondLayer, unsigned int objID)
    {
        _onHolyGrailAdded(pHolyGrail, bSecondLayer, objID);
    }
    void _onObjectAdded(const TLinkableObject* pLinkable, bool bSecondLayer, unsigned int objID)
    {
        _onLinkableAdded(pLinkable, bSecondLayer, objID);
    }
    // Retail 0x439dd4 expands this typed reference conversion before the
    // shared general-bookkeeping call; converting through a nullable base
    // pointer duplicates argument setup and misses that retained body.
    void _onObjectAdded(const TQuestLocation* pQuestLocation, bool bSecondLayer, unsigned int objID)
    {
        _onGeneralObjectAdded(*pQuestLocation, bSecondLayer, objID);
    }
    void _onObjectAdded(const TGameObject* pObj, bool bSecondLayer, unsigned int objID)
    {
        _onGeneralObjectAdded(*pObj, bSecondLayer, objID);
    }

    template <class TObject, class TRest>
    void _onRemovingObject(const TGameObject& obj, TObjectTypeList<TObject, TRest>*)
    {
        const TObject* pObj = dynamic_cast<const TObject*>(&obj);
        if (pObj != NULL)
            _onRemovingObject(pObj);
        else
            _onRemovingObject(obj, static_cast<TRest*>(NULL));
    }
    // A town takes its visiting hero along.
    void _onRemovingObject(const TGameObject& obj, TObjectTypesFromTown*);
    void _onRemovingObject(const TGameObject& obj, TNoObjectTypes*) { _onRemovingGeneralObject(obj); }
    void _onRemovingObject(const THeroPlaceholder* pPlaceholder) { _onRemovingHeroPlaceholder(pPlaceholder); }
    void _onRemovingObject(const TRandomHero* pHero) { _onRemovingRandomHero(pHero); }
    void _onRemovingObject(const TIdentifiedHero* pHero) { _onRemovingIdentifiedHero(pHero); }
    void _onRemovingObject(const THolyGrail* pHolyGrail) { _onRemovingHolyGrail(pHolyGrail); }
    void _onRemovingObject(const TLinkableObject* pLinkable) { _onRemovingLinkable(pLinkable); }
    void _onRemovingObject(const TGameObject* pObj) { _onRemovingGeneralObject(*pObj); }

    void _onGeneralObjectAdded(const TGameObject& obj, bool bSecondLayer, unsigned int objID);
    void _onRemovingGeneralObject(const TGameObject& obj);
    void _registerLinkable(const TLinkableObject& linkable, bool bSecondLayer, unsigned int objID);
    void _onLinkableAdded(const TLinkableObject* pLinkable, bool bSecondLayer, unsigned int objID);
    void _unregisterLinkable(const TLinkableObject& linkable);
    void _onRemovingLinkable(const TLinkableObject* pLinkable);
    void _onPlayableAdded(const TPlayableObject* pPlayable, bool bSecondLayer, unsigned int objID);
    void _onRemovingPlayable(const TPlayableObject* pPlayable);
    void _onTownAdded(const TTown* pTown, bool bSecondLayer, unsigned int objID);
    void _onRemovingTown(const TTown* pTown);
    void _onBasicHeroAdded(const TBasicHero* pHero, bool bSecondLayer, unsigned int objID);
    void _onRemovingBasicHero(const TBasicHero* pHero);
    void _onHeroPlaceholderAdded(const THeroPlaceholder* pPlaceholder, bool bSecondLayer, unsigned int objID);
    void _onRemovingHeroPlaceholder(const THeroPlaceholder* pPlaceholder);
    void _onRandomHeroAdded(const TRandomHero* pHero, bool bSecondLayer, unsigned int objID);
    void _onRemovingRandomHero(const TRandomHero* pHero);
    void _onIdentifiedHeroAdded(const TIdentifiedHero* pHero, bool bSecondLayer, unsigned int objID);
    void _onRemovingIdentifiedHero(const TIdentifiedHero* pHero);
    void _onHolyGrailAdded(const THolyGrail* pHolyGrail, bool bSecondLayer, unsigned int objID);
    void _onRemovingHolyGrail(const THolyGrail* pHolyGrail);
    bool _isPlayable() const;
    bool _isValid(const TVictoryCondition* pVC) const;
    bool _isValid(const TLossCondition* pLC) const;
    bool _isHeroAvailable(THeroID heroID) const;
    THeroID _pickRandomHero(THeroClass heroClass) const;
    unsigned int _pickAvailableTeam() const;
    void _makeLinkIDUnique(TLinkableObject& linkable) const;
    const TLinkableObject* _findLinkableObject(unsigned int linkID) const;
    bool _isRandomTownLink(unsigned int linkID) const;

    void _getObjectLoc(const TMapObjectRef& objRef, TMapLoc* pLoc) const;
    void _readHeroSettings(TRawIStream* pIStream, int version);
    const TNonRandomHero* _findPlayersNonRandomHero(TPlayer player) const;
    const TIdentifiedHero* _findHero(THeroID heroID) const;
    auto_ptr<TGameObject> _createObject(const TObjectType& objType, TRawIStream* pIStream, int version) const;
    void _writeHeroSettings(TRawOStream* pOStream, int version) const;
    TMapObjectRef _findObject(const TMapLoc& loc, bool (*pfnPredicate)(const TGameObject&)) const;
    auto_ptr<TVictoryCondition> _reconstructVictoryCondition(const TVictoryConditionData& vcData) const;
    auto_ptr<TLossCondition> _reconstructLossCondition(const TLossConditionData& lcData) const;

    void onObjectRemoved();

private:
    // The map's specifications (0x7c bytes; h3maped 0x43334a constructs
    // them): each container is a handle of its own, so the dialogs' edits
    // copy only what they change.
    struct _TProperties {
        _TProperties();

        string m_name;
        string m_desc;
        TDifficulty m_difficulty;
        unsigned int m_maxHeroLevel;
        TRefCountingPtr<TArray<TPlayerInfo, kNumPlayers> > m_paPlayer;
        TRefCountingPtr<TTeamInfo> m_pTeamInfo;
        TRefCountingPtr<vector<TRumor> > m_paRumor;
        TRefCountingPtr<vector<TTimedEvent> > m_paTimedEvent;
        TRefCountingAutoPtr<TVictoryCondition> m_pVictoryCondition;
        TRefCountingAutoPtr<TLossCondition> m_pLossCondition;
        bitset<kNumHeroes> m_disabledHeroes;
        bitset<kNumArtifacts> m_disabledArtifacts;
        bitset<kNumSpells> m_disabledSpells;
        bitset<kNumSecSkills> m_disabledSkills;
        TRefCountingPtr<TArray<THeroPrototype, kNumHeroes> > m_aHeroPrototype;
    };

    // The counts behind the caps (0x38 bytes; 0x4338c8).
    struct _TBookkeeping {
        _TBookkeeping();

        unsigned int m_numPlayableSlots;
        unsigned int m_numTowns;
        unsigned int m_numHeroes;
        bool m_bGrailPlaced;
        vector<unsigned int> m_aNumObjsOfCappedType;
        bitset<kNumHeroes> m_heroesOnMap;
        TRefCountingPtr<map<THeroID, TMapObjectRef> > m_paHeroRef;
    };

    // One player's counts (0x74 bytes; 0x438696).
    struct _TPlayerBookkeeping {
        _TPlayerBookkeeping();

        unsigned int m_numUnits;
        set<TMapObjectRef> m_townRefs;
        unsigned int m_numRandomTowns;
        TArray<unsigned int, kNumTownTypes> m_aNumTownsOfType;
        unsigned int m_numHeroes;
        unsigned int m_numRandomHeroes;
        unsigned int m_numHeroPlaceholders;
        TRefCountingPtr<set<THeroID> > m_paHeroID;
        TRefCountingPtr<set<THeroID> > m_paHeroPlaceholderID;
        TArray<unsigned int, kNumTownTypes> m_aNumHeroesOfType;
    };

    TClient* _m_pClient;
    EGameVersion _m_version;
    TSize _m_size;
    bool _m_bTwoLayer;
    TRefCountingPtr<_TProperties> _m_pProperties;
    vector<TLayer> _m_aLayer;
    TRefCountingPtr<_TBookkeeping> _m_pBookkeeping;
    TArray<TRefCountingPtr<_TPlayerBookkeeping>, kNumPlayers> _m_apPlayerBookkeeping;
    TRefCountingPtr<map<unsigned int, TMapObjectRef> > _m_paLinkableObjectRef;
};

VA(0x0041ec98, 0x20)
TPlaceObjFailureTooManyHeroesOnMap::TPlaceObjFailureTooManyHeroesOnMap()
    : TPlaceObjFailureTooManyInstancesOfTypeOnMap(HERO, TGameMap::_TImpl::s_kMaxHeroesOnMap)
{
}

VA(0x0041ecb8, 0x20)
TPlaceObjFailureTooManyTownsOnMap::TPlaceObjFailureTooManyTownsOnMap()
    : TPlaceObjFailureTooManyInstancesOfTypeOnMap(TOWN, TGameMap::_TImpl::s_kMaxTownsOnMap)
{
}

inline TCreateObjFailureTooManyHeroesOnMap::TCreateObjFailureTooManyHeroesOnMap()
    : TCreateObjFailureTooManyInstancesOfTypeOnMap(HERO, TGameMap::_TImpl::s_kMaxHeroesOnMap)
{
}

inline TCreateObjFailureTooManyTownsOnMap::TCreateObjFailureTooManyTownsOnMap()
    : TCreateObjFailureTooManyInstancesOfTypeOnMap(TOWN, TGameMap::_TImpl::s_kMaxTownsOnMap)
{
}

// Fills a map's victory-condition record from a condition (h3maped RTTI
// _TGetVictoryConditionDataFunc@_TImpl@TGameMap, twelve slots).
class TGameMap::_TImpl::_TGetVictoryConditionDataFunc : private TVictoryCondition::TVisitor {
public:
    explicit _TGetVictoryConditionDataFunc(const _TImpl& map) : _m_map(map), _m_pData(NULL) {}

    // The record of a condition, or of none.
    void getData(const TVictoryCondition* pVC, TVictoryConditionData* pData)
    {
        if (pVC != NULL) {
            _m_pData = pData;
            pVC->accept(this);
        } else {
            pData->m_type = eVCNone;
        }
    }

    virtual void visit(const TVCAquireArtifact& vc);
    virtual void visit(const TVCAccumulateCreature& vc);
    virtual void visit(const TVCAccumulateResource& vc);
    virtual void visit(const TVCUpgradeTown& vc);
    virtual void visit(const TVCBuildHolyGrailStruct& vc);
    virtual void visit(const TVCDefeatHero& vc);
    virtual void visit(const TVCCaptureTown& vc);
    virtual void visit(const TVCDefeatMonster& vc);
    virtual void visit(const TVCFlagAllCreatureGenerators& vc);
    virtual void visit(const TVCFlagAllMines& vc);
    virtual void visit(const TVCTransportArtifact& vc);

private:
    void _setHeader(TVictoryConditionType type, const TVictoryCondition& vc)
    {
        _m_pData->m_type = type;
        _m_pData->m_bAllowNormalVictory = vc.getBAllowNormalVictory();
        _m_pData->m_bAppliesToComputer = vc.getBAppliesToComputer();
    }

    const _TImpl& _m_map;
    TVictoryConditionData* _m_pData;
};

// ...and its loss-condition record (four slots).
class TGameMap::_TImpl::_TGetLossConditionDataFunc : private TLossCondition::TVisitor {
public:
    explicit _TGetLossConditionDataFunc(const _TImpl& map) : _m_map(map), _m_pData(NULL) {}

    void getData(const TLossCondition* pLC, TLossConditionData* pData)
    {
        if (pLC != NULL) {
            _m_pData = pData;
            pLC->accept(this);
        } else {
            pData->m_type = eLCNone;
        }
    }

    virtual void visit(const TLCLoseTown& lc);
    virtual void visit(const TLCLoseHero& lc);
    virtual void visit(const TLCTimeExpires& lc);

private:
    const _TImpl& _m_map;
    TLossConditionData* _m_pData;
};

VA(0x0041ecd8, 0x29)
void TGameMap::_TImpl::_TGetVictoryConditionDataFunc::visit(const TVCAquireArtifact& vc)
{
    _setHeader(eVCAquireArtifact, vc);
    _m_pData->m_aquireArtifact.m_artifact = vc.getArtifact();
}

VA(0x0041ed01, 0x38)
void TGameMap::_TImpl::_TGetVictoryConditionDataFunc::visit(const TVCAccumulateCreature& vc)
{
    _setHeader(eVCAccumulateCreature, vc);
    _m_pData->m_accumulateCreature.m_creatureType = vc.getCreatureType();
    _m_pData->m_accumulateCreature.m_quantity = vc.getQuantity();
}

VA(0x0041ed39, 0x38)
void TGameMap::_TImpl::_TGetVictoryConditionDataFunc::visit(const TVCAccumulateResource& vc)
{
    _setHeader(eVCAccumulateResource, vc);
    _m_pData->m_accumulateResource.m_resourceType = vc.getResourceType();
    _m_pData->m_accumulateResource.m_quantity = vc.getQuantity();
}

VA(0x0041ed71, 0x4d)
void TGameMap::_TImpl::_TGetVictoryConditionDataFunc::visit(const TVCUpgradeTown& vc)
{
    _setHeader(eVCUpgradeTown, vc);
    _m_map._getObjectLoc(vc.getTownRef(), &_m_pData->m_upgradeTown.m_townLoc);
    _m_pData->m_upgradeTown.m_hallLevel = vc.getHallLevel();
    _m_pData->m_upgradeTown.m_castleLevel = vc.getCastleLevel();
}

VA(0x0041edbe, 0x3b)
void TGameMap::_TImpl::_TGetVictoryConditionDataFunc::visit(const TVCBuildHolyGrailStruct& vc)
{
    _setHeader(eVCBuildHolyGrailStruct, vc);
    _m_map._getObjectLoc(vc.getTownRef(), &_m_pData->m_buildHolyGrailStruct.m_townLoc);
}

VA(0x0041edf9, 0x3b)
void TGameMap::_TImpl::_TGetVictoryConditionDataFunc::visit(const TVCDefeatHero& vc)
{
    _setHeader(eVCDefeatHero, vc);
    _m_map._getObjectLoc(vc.getHeroRef(), &_m_pData->m_defeatHero.m_heroLoc);
}

VA(0x0041ee34, 0x3b)
void TGameMap::_TImpl::_TGetVictoryConditionDataFunc::visit(const TVCCaptureTown& vc)
{
    _setHeader(eVCCaptureTown, vc);
    _m_map._getObjectLoc(vc.getTownRef(), &_m_pData->m_captureTown.m_townLoc);
}

VA(0x0041ee6f, 0x3b)
void TGameMap::_TImpl::_TGetVictoryConditionDataFunc::visit(const TVCDefeatMonster& vc)
{
    _setHeader(eVCDefeatMonster, vc);
    _m_map._getObjectLoc(vc.getMonsterRef(), &_m_pData->m_defeatMonster.m_monsterLoc);
}

VA(0x0041eeaa, 0x24)
void TGameMap::_TImpl::_TGetVictoryConditionDataFunc::visit(const TVCFlagAllCreatureGenerators& vc)
{
    _setHeader(eVCFlagAllCreatureGenerators, vc);
}

VA(0x0041eece, 0x24)
void TGameMap::_TImpl::_TGetVictoryConditionDataFunc::visit(const TVCFlagAllMines& vc)
{
    _setHeader(eVCFlagAllMines, vc);
}

VA(0x0041eef2, 0x42)
void TGameMap::_TImpl::_TGetVictoryConditionDataFunc::visit(const TVCTransportArtifact& vc)
{
    _setHeader(eVCTransportArtifact, vc);
    _m_pData->m_transportArtifact.m_artifact = vc.getArtifact();
    _m_map._getObjectLoc(vc.getTownRef(), &_m_pData->m_transportArtifact.m_townLoc);
}

VA(0x0041ef34, 0x20)
void TGameMap::_TImpl::_TGetLossConditionDataFunc::visit(const TLCLoseTown& lc)
{
    _m_pData->m_type = eLCLoseTown;
    _m_map._getObjectLoc(lc.getTownRef(), &_m_pData->m_loseTown.m_townLoc);
}

VA(0x0041ef54, 0x23)
void TGameMap::_TImpl::_TGetLossConditionDataFunc::visit(const TLCLoseHero& lc)
{
    _m_pData->m_type = eLCLoseHero;
    _m_map._getObjectLoc(lc.getHeroRef(), &_m_pData->m_loseHero.m_heroLoc);
}

VA(0x0041ef77, 0x19)
void TGameMap::_TImpl::_TGetLossConditionDataFunc::visit(const TLCTimeExpires& lc)
{
    _m_pData->m_type = eLCTimeExpires;
    _m_pData->m_timeExpires.m_numDays = lc.getNumDays();
}

// Whether a condition still names objects of the right kinds; a missing
// condition is valid. The two validaters' isValid bodies fold (0x41ef90).
class TGameMap::_TImpl::_TVictoryConditionValidater : private TVictoryCondition::TVisitor {
public:
    _TVictoryConditionValidater(const _TImpl& map) : _m_map(map), _m_bValid(false) {}

    bool isValid(const TVictoryCondition* pVC);

    virtual void visit(const TVCAquireArtifact& vc) { _m_bValid = true; }
    virtual void visit(const TVCAccumulateCreature& vc) { _m_bValid = true; }
    virtual void visit(const TVCAccumulateResource& vc) { _m_bValid = true; }
    virtual void visit(const TVCUpgradeTown& vc);
    virtual void visit(const TVCBuildHolyGrailStruct& vc);
    virtual void visit(const TVCDefeatHero& vc);
    virtual void visit(const TVCCaptureTown& vc);
    virtual void visit(const TVCDefeatMonster& vc);
    virtual void visit(const TVCFlagAllCreatureGenerators& vc) { _m_bValid = true; }
    virtual void visit(const TVCFlagAllMines& vc) { _m_bValid = true; }
    virtual void visit(const TVCTransportArtifact& vc);

private:
    bool _isTown(const TMapObjectRef& objRef) const;

    const _TImpl& _m_map;
    bool _m_bValid;
};

class TGameMap::_TImpl::_TLossConditionValidater : private TLossCondition::TVisitor {
public:
    _TLossConditionValidater(const _TImpl& map) : _m_map(map), _m_bValid(false) {}

    bool isValid(const TLossCondition* pLC);

    virtual void visit(const TLCLoseTown& lc);
    virtual void visit(const TLCLoseHero& lc);
    virtual void visit(const TLCTimeExpires& lc) { _m_bValid = true; }

private:
    const _TImpl& _m_map;
    bool _m_bValid;
};

VA(0x0041ef90, 0x20)
bool TGameMap::_TImpl::_TVictoryConditionValidater::isValid(const TVictoryCondition* pVC)
{
    if (pVC == NULL)
        return true;
    pVC->accept(this);
    bool bValid = _m_bValid;
    _m_bValid = false;
    return bValid;
}

bool TGameMap::_TImpl::_TLossConditionValidater::isValid(const TLossCondition* pLC)
{
    if (pLC == NULL)
        return true;
    pLC->accept(this);
    bool bValid = _m_bValid;
    _m_bValid = false;
    return bValid;
}

// Loki retains these outer validation operations (0x8151c84/0x8151d2c),
// with reference parameters and local validators. Complete's inner isValid
// accepts nullable pointers; preserve that path and the short local lifetime.
// These ordinary wrappers inline in onObjectRemoved while isValid stays a call.
bool TGameMap::_TImpl::_isValid(const TVictoryCondition* pVC) const
{
    _TVictoryConditionValidater validater(*this);
    return validater.isValid(pVC);
}

bool TGameMap::_TImpl::_isValid(const TLossCondition* pLC) const
{
    _TLossConditionValidater validater(*this);
    return validater.isValid(pLC);
}

void TGameMap::_TImpl::_TVictoryConditionValidater::visit(const TVCUpgradeTown& vc)
{
    _m_bValid = _isTown(vc.getTownRef());
}

VA(0x0041efb0, 0x2f)
void TGameMap::_TImpl::_TVictoryConditionValidater::visit(const TVCBuildHolyGrailStruct& vc)
{
    _m_bValid = vc.getTownRef() == TMapObjectRef() || _isTown(vc.getTownRef());
}

VA(0x0041efdf, 0x7f)
void TGameMap::_TImpl::_TVictoryConditionValidater::visit(const TVCDefeatHero& vc)
{
    const TGameObject* pObj = _m_map.getPObject(vc.getHeroRef());
    if (pObj != NULL) {
        if (dynamic_cast<const TBasicHero*>(pObj) != NULL) {
            _m_bValid = true;
        } else {
            const TTown* pTown = dynamic_cast<const TTown*>(pObj);
            _m_bValid = pTown != NULL && pTown->getPVisitingHero() != NULL;
        }
    } else {
        _m_bValid = false;
    }
}

VA(0x0041f05e, 0x17)
void TGameMap::_TImpl::_TVictoryConditionValidater::visit(const TVCCaptureTown& vc)
{
    _m_bValid = _isTown(vc.getTownRef());
}

VA(0x0041f075, 0x4c)
void TGameMap::_TImpl::_TVictoryConditionValidater::visit(const TVCDefeatMonster& vc)
{
    const TGameObject* pObj = _m_map.getPObject(vc.getMonsterRef());
    _m_bValid = pObj != NULL && dynamic_cast<const TMonster*>(pObj) != NULL;
}

VA(0x0041f0c8, 0x17)
void TGameMap::_TImpl::_TVictoryConditionValidater::visit(const TVCTransportArtifact& vc)
{
    _m_bValid = _isTown(vc.getTownRef());
}

VA(0x0041f0df, 0x44)
bool TGameMap::_TImpl::_TVictoryConditionValidater::_isTown(const TMapObjectRef& objRef) const
{
    const TGameObject* pObj = _m_map.getPObject(objRef);
    return pObj != NULL && dynamic_cast<const TTown*>(pObj) != NULL;
}

VA(0x0041f123, 0x4c)
void TGameMap::_TImpl::_TLossConditionValidater::visit(const TLCLoseTown& lc)
{
    const TGameObject* pObj = _m_map.getPObject(lc.getTownRef());
    _m_bValid = pObj != NULL && dynamic_cast<const TTown*>(pObj) != NULL;
}

VA(0x0041f16f, 0x7f)
void TGameMap::_TImpl::_TLossConditionValidater::visit(const TLCLoseHero& lc)
{
    const TGameObject* pObj = _m_map.getPObject(lc.getHeroRef());
    if (pObj != NULL) {
        if (dynamic_cast<const TBasicHero*>(pObj) != NULL) {
            _m_bValid = true;
        } else {
            const TTown* pTown = dynamic_cast<const TTown*>(pObj);
            _m_bValid = pTown != NULL && pTown->getPVisitingHero() != NULL;
        }
    } else {
        _m_bValid = false;
    }
}

VA(0x0041f1ee, 0x2f)
void TGameMap::_TImpl::streamObject(streambuf* pStreamBuf, const TGameObject& obj)
{
    assert(pStreamBuf != NULL);
    TRawOStream stream(pStreamBuf);
    stream << obj.getObjectType();
    obj.write(&stream, 2);
}

// A new map: one or two layers of plain water, and every hero the edition
// does not offer, or that only campaigns use, disabled.
// Retail selects the edition's availability byte's record offset once
// before the loop (setge plus the field offset). The pointer to the selected
// bool member reproduces that hoisted offset but has no native evidence; a
// per-hero selection tests the edition in the loop.
// FLAGGED FOR CLEANUP (accepted for 100%, 2026-11-28): the exact form from
// before the October review cleanup is restored; see git log for the cleaner form.
VA(0x0041f21d, 0x133)
TGameMap::_TImpl::_TImpl(TClient* pClient, EGameVersion version, TSize size, bool bTwoLayer)
    : _m_pClient(pClient), _m_version(version), _m_size(size), _m_bTwoLayer(bTwoLayer)
{
    assert(_m_pClient != NULL);
    assert((int)_m_size >= (int)0 && (int)_m_size < (int)s_kNumSizes);
    _m_aLayer.resize(_m_bTwoLayer ? 2 : 1, TLayer(_m_size));
    bool THeroTraits::* availableMember = _m_version >= GAME_VERSION_AB
        ? &THeroTraits::m_availableInExpansion : &THeroTraits::m_availableInOriginal;
    for (unsigned int heroID = 0; heroID < kNumHeroes; heroID++) {
        const THeroTraits& traits = akHeroTraits[heroID];
        _m_pProperties->m_disabledHeroes[heroID] =
            traits.m_special || !(traits.*availableMember);
    }
}

// A map file: the header, the editor's settings by format version, the
// cells, the object types and the objects (a town's visiting hero follows
// it at its location), the timed events, then the players, teams,
// conditions and the heroes the edition and the map leave available.
// The object-type and object counts are Loki's long locals read in place
// (Loki GameMap.cpp 1145-1153): retail tests and counts them in their own
// stack slots with no copy. The timed-event count comes through
// readValue<long>, the Complete-era read form of the campaign editor's
// header reader (h3ccmped GameMapHeader.cpp): retail copies it and counts the
// copy down, which an in-place local does not give. The condition holders
// take the reconstructed auto_ptr by implicit conversion (retail addresses
// the temporary from its slot, not the constructor's return). The hero-mask
// loops index akHeroTraits at each use (retail steps the record offset and
// keeps the hero counter in memory, which a traits reference does not give)
// and read the masks through bitset subscripts, Loki's bitset idiom. The
// team loop counter is signed (retail jl). Residual: retail hoists the
// edition's availability offset (see the new-map constructor) and, with a
// root cost about 80 tuples heavier in the replay, expands the default
// TRumor's first string constructor (a _Tidy call), the loss holder's
// _TProperties get() split and the first loop's header availability bool
// conversion (a test call). Failed probes: Loki's in-place timed-event count
// (92.98: the count is no longer copied), calling
// setVictoryCondition/setLossCondition (92.39), team-info writes through the
// holder instead of a reference (93.24), subscript writes to the disabled
// heroes (94.33), resize's default TRumor, and the timed-event block without
// its braces (both unchanged).
VA(0x0041f350, 0xa6e)
TGameMap::_TImpl::_TImpl(TClient* pClient, EGameVersion version, streambuf* pStreamBuf, int fileVersion)
    : _m_pClient(pClient), _m_version(version)
{
    assert(_m_pClient != NULL);
    assert(pStreamBuf != NULL);
    TRawIStream stream(pStreamBuf);
    TGameMapHeader header(stream, fileVersion);
    signed char aReserved[kNumMapReserved];
    stream >> aReserved;
    _m_size = TSize(find(_s_akDimension, _s_akDimension + s_kNumSizes, header.m_dimension) - _s_akDimension);
    assert((int)_m_size >= (int)0 && (int)_m_size < (int)s_kNumSizes);
    _m_bTwoLayer = header.m_bTwoLayer;
    _m_pProperties->m_name = header.m_name;
    if (_m_pProperties->m_name.size() > s_kMaxNameLen)
        _m_pProperties->m_name.erase(s_kMaxNameLen);
    _m_pProperties->m_desc = header.m_desc;
    if (_m_pProperties->m_desc.size() > s_kMaxDescLen)
        _m_pProperties->m_desc.erase(s_kMaxDescLen);
    _m_pProperties->m_difficulty = TDifficulty(header.m_difficulty);
    _m_pProperties->m_maxHeroLevel = header.m_maxHeroLevel;
    for (map<int, TGameMapHeader::TCustomHero>::const_iterator pCustomHero = header.m_customHeroes.begin();
         pCustomHero != header.m_customHeroes.end(); ++pCustomHero) {
        THeroPrototype& prototype = (*_m_pProperties->m_aHeroPrototype)[pCustomHero->first];
        if (pCustomHero->second.m_portrait != -1)
            prototype.setPortrait(pCustomHero->second.m_portrait);
        if (!pCustomHero->second.m_name.empty())
            prototype.setName(pCustomHero->second.m_name);
        prototype.setAvailability(TPlayerMask(pCustomHero->second.m_availability));
    }
    if (fileVersion >= 27) {
        readBitset(stream, _m_pProperties->m_disabledArtifacts);
    } else if (fileVersion >= 21) {
        bitset<129> disabledArtifacts(0);
        readBitset(stream, disabledArtifacts);
        copy(TBitsetIterator<129>(disabledArtifacts, 0), TBitsetIterator<129>(disabledArtifacts, 129),
             TBitsetIterator<kNumArtifacts>(_m_pProperties->m_disabledArtifacts, 0));
    } else if (fileVersion >= 20) {
        bitset<127> disabledArtifacts(0);
        readBitset(stream, disabledArtifacts);
        copy(TBitsetIterator<127>(disabledArtifacts, 0), TBitsetIterator<127>(disabledArtifacts, 127),
             TBitsetIterator<kNumArtifacts>(_m_pProperties->m_disabledArtifacts, 0));
    }
    if (fileVersion >= 22) {
        readBitset(stream, _m_pProperties->m_disabledSpells);
        readBitset(stream, _m_pProperties->m_disabledSkills);
    }
    readContainer(stream, *_m_pProperties->m_paRumor);
    if (_m_pProperties->m_paRumor->size() > s_kMaxRumors)
        _m_pProperties->m_paRumor->resize(s_kMaxRumors, TRumor());
    if (fileVersion >= 25)
        _readHeroSettings(&stream, fileVersion);
    _m_aLayer.resize(_m_bTwoLayer ? 2 : 1, TLayer(_m_size));
    readCellData(stream, &_m_aLayer[0]);
    if (_m_bTwoLayer)
        readCellData(stream, &_m_aLayer[1]);
    long numObjTypes;
    stream >> numObjTypes;
    vector<TObjectType> tempObjTypeTable;
    tempObjTypeTable.resize(numObjTypes, TObjectType());
    vector<TObjectType>::iterator iter = tempObjTypeTable.begin();
    while (numObjTypes-- > 0)
        stream >> *iter++;
    long numObjs;
    stream >> numObjs;
    if (numObjs > 0) {
        unsigned char x;
        unsigned char y;
        unsigned char layerNum;
        long typeID;
        signed char aObjReserved[kNumObjectReserved];
        stream >> x >> y >> layerNum >> typeID >> aObjReserved;
        for (;;) {
            assert(layerNum == 0 || (_m_bTwoLayer && layerNum == 1));
            assert(typeID < tempObjTypeTable.size());
            auto_ptr<TGameObject> pObj(_createObject(tempObjTypeTable[typeID], &stream, fileVersion));
            assert(pObj.get() != NULL);
            if (!_isOnMap(*pObj, x, y)) {
                if (--numObjs <= 0)
                    break;
                stream >> x >> y >> layerNum >> typeID >> aObjReserved;
                continue;
            }
            TMapLayerObjectID placedObjID = _m_aLayer[layerNum]._placeObject(pObj, x, y);
            assert(placedObjID != TLayer::s_kInvalidObjID);
            TGameObject* pPlacedObj = _m_aLayer[layerNum].getPObject(placedObjID);
            _onObjectAdded(*pPlacedObj, layerNum != 0, placedObjID, static_cast<TBookkeptObjectTypes*>(NULL));
            if (--numObjs <= 0)
                break;
            if (dynamic_cast<TTown*>(pPlacedObj) != NULL) {
                unsigned char nextX;
                unsigned char nextY;
                unsigned char nextLayerNum;
                long nextTypeID;
                stream >> nextX >> nextY >> nextLayerNum >> nextTypeID >> aObjReserved;
                if (nextX == x && nextY == y && nextLayerNum == layerNum
                    && (tempObjTypeTable[nextTypeID].getType() == HERO
                        || tempObjTypeTable[nextTypeID].getType() == RANDOM_HERO)) {
                    auto_ptr<TGameObject> pHeroObj(_createObject(tempObjTypeTable[nextTypeID], &stream, fileVersion));
                    assert(pHeroObj.get() != NULL);
                    THero* pHero = dynamic_cast<THero*>(pHeroObj.get());
                    assert(pHero != NULL);
                    setVisitingHero(pHero, layerNum != 0, placedObjID);
                    if (--numObjs <= 0)
                        break;
                    stream >> nextX >> nextY >> nextLayerNum >> nextTypeID >> aObjReserved;
                }
                x = nextX;
                y = nextY;
                layerNum = nextLayerNum;
                typeID = nextTypeID;
            } else {
                stream >> x >> y >> layerNum >> typeID >> aObjReserved;
            }
        }
    }
    {
        long numTimedEvents = readValue<long>(stream);
        _m_pProperties->m_paTimedEvent->resize(numTimedEvents, TTimedEvent());
        for (unsigned int event = 0; event < numTimedEvents; event++)
            (*_m_pProperties->m_paTimedEvent)[event].read(&stream, fileVersion);
    }
    for (int player = 0; player < kNumPlayers; player++) {
        const TGameMapHeader::TPlayerSlot& slot = header.m_aPlayer[player];
        TPlayerInfo& playerInfo = (*_m_pProperties->m_paPlayer)[player];
        if (playerInfo.getBPresent()) {
            playerInfo.setBHumanPlayable(slot.m_bHumanPlayable);
            playerInfo.setBehaviorType(slot.m_behaviorType);
            if (fileVersion >= 26 && slot.m_bCustomTownTypes) {
                TPlayerInfo::TTownTypes townTypes;
                townTypes.m_mask = slot.m_townTypes;
                townTypes.m_bRandom = slot.m_bRandomTown;
                playerInfo.setBCustomTownTypes(true);
                playerInfo.setTownTypes(townTypes);
            }
            if (fileVersion >= 9 && slot.m_bHasMainTown) {
                TMapObjectRef mainTownRef = _findObject(slot.m_mainTownLoc, isTown);
                playerInfo.setMainTown(mainTownRef);
                playerInfo.setBGenerateHero(slot.m_bGenerateHero);
            }
        }
    }
    if (header.m_numTeams > 0) {
        TTeamInfo& teamInfo = *_m_pProperties->m_pTeamInfo;
        teamInfo.setBHasTeams(true);
        teamInfo.setNumTeams(header.m_numTeams);
        for (int player = 0; player < kNumPlayers; player++)
            teamInfo.setPlayerTeam(TPlayer(player), header.m_aTeam[player]);
    }
    _m_pProperties->m_pVictoryCondition = _reconstructVictoryCondition(header.m_vcData);
    _m_pProperties->m_pLossCondition = _reconstructLossCondition(header.m_lcData);
    if (fileVersion >= 18) {
        bitset<kNumHeroes> heroesOnMap = getHeroesOnMap();
        for (int heroID = 0; heroID < kNumHeroes; heroID++) {
            if (!heroesOnMap[heroID]
                && (!header.m_availableHeroes[heroID]
                    || !(_m_version >= GAME_VERSION_AB ? akHeroTraits[heroID].m_availableInExpansion
                                                       : akHeroTraits[heroID].m_availableInOriginal)
                    || (fileVersion < 20 && akHeroTraits[heroID].m_special)))
                _m_pProperties->m_disabledHeroes.set(heroID, true);
        }
    } else {
        bitset<kNumHeroes> heroesOnMap = getHeroesOnMap();
        for (int heroID = 0; heroID < kNumHeroes; heroID++) {
            if (!heroesOnMap[heroID]
                && (akHeroTraits[heroID].m_special
                    || !(_m_version >= GAME_VERSION_AB ? akHeroTraits[heroID].m_availableInExpansion
                                                       : akHeroTraits[heroID].m_availableInOriginal)))
                _m_pProperties->m_disabledHeroes.set(heroID, true);
        }
    }
}

VA(0x0041fee1, 0x5d)
TGameMap::_TImpl::~_TImpl()
{
    assert(_m_aLayer.size() == (_m_bTwoLayer ? 2 : 1));
}

VA(0x0041ff3e, 0x2d)
void TGameMap::_TImpl::setName(const string& newName)
{
    assert(newName.size() <= s_kMaxNameLen);
    assert(newName.find('\n') == std::string::npos);
    assert(newName.find('\t') == std::string::npos);
    _m_pProperties->m_name = newName;
}

VA(0x0041ff6b, 0x2d)
void TGameMap::_TImpl::setDesc(const string& newDesc)
{
    assert(newDesc.size() <= s_kMaxDescLen);
    assert(newDesc.find('\t') == std::string::npos);
    _m_pProperties->m_desc = newDesc;
}

VA(0x0041ff98, 0x5a)
void TGameMap::_TImpl::setPlayers(const TArray<TPlayerInfo, kNumPlayers>& newPlayers)
{
    *_m_pProperties->m_paPlayer = newPlayers;
}

VA(0x0041fff2, 0x38)
void TGameMap::_TImpl::setTeamInfo(const TTeamInfo& newTeamInfo)
{
    *_m_pProperties->m_pTeamInfo = newTeamInfo;
}

VA(0x00420062, 0x38)
void TGameMap::_TImpl::setRumors(const vector<TRumor>& newRumors)
{
    assert(newRumors.size() <= s_kMaxRumors);
    *_m_pProperties->m_paRumor = newRumors;
}

VA(0x0042009a, 0x38)
void TGameMap::_TImpl::setTimedEvents(const vector<TTimedEvent>& newTimedEvents)
{
    assert(newTimedEvents.size() <= s_kMaxTimedEvents);
    *_m_pProperties->m_paTimedEvent = newTimedEvents;
}

VA(0x004200d2, 0x7b)
void TGameMap::_TImpl::setVictoryCondition(auto_ptr<TVictoryCondition> pNewVictoryCondition)
{
    TRefCountingAutoPtr<TVictoryCondition> pVictoryCondition(pNewVictoryCondition);
    _m_pProperties->m_pVictoryCondition = pVictoryCondition;
}

VA(0x0042014d, 0x7b)
void TGameMap::_TImpl::setLossCondition(auto_ptr<TLossCondition> pNewLossCondition)
{
    TRefCountingAutoPtr<TLossCondition> pLossCondition(pNewLossCondition);
    _m_pProperties->m_pLossCondition = pLossCondition;
}

VA(0x004201c8, 0x5a)
void TGameMap::_TImpl::setHeroPrototype(THeroID heroID, const THeroPrototype& newPrototype)
{
    if (!(newPrototype == getHeroPrototype(heroID)))
        (*_m_pProperties->m_aHeroPrototype)[heroID] = newPrototype;
}

// The placement dispatch takes the object over.
VA(0x00420222, 0x79)
TMapLayerObjectID TGameMap::_TImpl::placeObject(bool bSecondLayer, auto_ptr<TGameObject> pObj, const TTilePoint& loc,
                                               TTileExtent* pUpdatedExtent)
{
    return _placeObject(bSecondLayer, pObj.release(), loc, pUpdatedExtent, static_cast<TBookkeptObjectTypes*>(NULL));
}

VA(0x0042029b, 0x45)
void TGameMap::_TImpl::removeObject(bool bSecondLayer, unsigned int objID, TTileExtent* pUpdatedExtent)
{
    assert(pUpdatedExtent != NULL);
    assert(!bSecondLayer || _m_bTwoLayer);
    TLayer* pLayer = getPLayer(bSecondLayer);
    *pUpdatedExtent = pLayer->getObjectExtent(objID);
    _removeObjectHelper(bSecondLayer, objID);
}

VA(0x004202e0, 0x58)
TMapLayerObjectID TGameMap::_TImpl::insertObject(bool bSecondLayer, auto_ptr<TGameObject> pObj, const TTilePoint& loc)
{
    return getPLayer(bSecondLayer)->_placeObject(pObj, loc);
}

VA(0x00420338, 0x12)
TGameMap::TLayer* TGameMap::_TImpl::getPLayer(bool bSecondLayer)
{
    assert(!bSecondLayer || _m_bTwoLayer);
    assert(_m_aLayer.size() == (_m_bTwoLayer ? 2 : 1));
    return &_m_aLayer[bSecondLayer ? 1U : 0U];
}

VA(0x0042034a, 0x31)
void TGameMap::_TImpl::eraseObject(bool bSecondLayer, unsigned int objID)
{
    getPLayer(bSecondLayer)->_removeObject(objID);
}

VA(0x0042037b, 0x53)
void TGameMap::_TImpl::floatObject(bool bSecondLayer, unsigned int objID, TTileExtent* pUpdatedExtent)
{
    assert(pUpdatedExtent != NULL);
    assert(!bSecondLayer || _m_bTwoLayer);
    TLayer* pLayer = getPLayer(bSecondLayer);
    *pUpdatedExtent = pLayer->getObjectExtent(objID);
    pLayer->_floatObject(objID);
}

VA(0x004203ce, 0x11b)
void TGameMap::_TImpl::unfloatObject(bool bSecondLayer, unsigned int x, unsigned int y, TTileExtent* pUpdatedExtent)
{
    assert(pUpdatedExtent != NULL);
    assert(!bSecondLayer || _m_bTwoLayer);
    TLayer* pLayer = getPLayer(bSecondLayer);
    TMapLayerObjectID objID = pLayer->getFloatingObjID();
    assert(objID != TLayer::s_kInvalidObjID);
    const TGameObject& obj = pLayer->getObject(objID);
    if (!_isOnMap(obj, x, y))
        throw TPlaceObjFailurePlacementNotOnMap();
    if (!(x >= 9 && y >= 9 && x < getWidth() - 9 && y < getHeight() - 9)) {
        const THolyGrail* pHolyGrail = dynamic_cast<const THolyGrail*>(&obj);
        if (pHolyGrail != NULL)
            throw TPlaceObjFailureHolyGrailTooCloseToEdge();
    }
    if (!_isValidPlacement(*pLayer, obj, x, y))
        throw TPlaceObjFailureInvalidPlacement();
    pLayer->_unfloatObject(TTilePoint(x, y));
    *pUpdatedExtent = pLayer->getObjectExtent(objID);
}

VA(0x0042059b, 0x1e)
void TGameMap::_TImpl::removeFloatingObject(bool bSecondLayer)
{
    assert(!bSecondLayer || _m_bTwoLayer);
    _removeObjectHelper(bSecondLayer, getPLayer(bSecondLayer)->getFloatingObjID());
}

// A cell's new terrain removes the objects whose blocking cells (or an
// underlay's cells) it no longer allows, and a shipyard left without water.
// Loki retains the point overloads for adjacent-cell object queries. Those
// helper calls also recover Complete's nested expansions (846 retail bytes).
VA(0x004205b9, 0x34e)
bool TGameMap::_TImpl::onTerrainTypeChanged(bool bSecondLayer, unsigned int x, unsigned int y,
                                            TTerrainType oldTerrainType, TTileExtent* pUpdatedExtent)
{
    assert(!bSecondLayer || _m_bTwoLayer);
    assert(x < getWidth());
    assert(y < getHeight());
    assert(oldTerrainType >= 0 && oldTerrainType < kNumTerrainTypes);
    assert(pUpdatedExtent != NULL);
    bool bObjectsRemoved = false;
    const TLayer& layer = getLayer(bSecondLayer);
    TTerrainType newTerrainType = layer.getCell(x, y).getTerrainType();
    assert(newTerrainType != oldTerrainType);
    unsigned int numObjs = layer.getNumObjectIDsAtCell(x, y);
    DATA_COMPGEN_GUARD(0x0059e280, terrainChangeObjIDsGuard, aObjID)
    VA_COMPGEN(0x00420911, 0xa, STATIC_DTOR, aObjID)
    DATA(0x0059e2b0) static vector<int> aObjID;
    aObjID.clear();
    aObjID.reserve(numObjs);
    for (unsigned int i = 0; i < numObjs; i++)
        aObjID.push_back(layer.getObjectIDAtCell(x, y, i));
    for (vector<int>::const_iterator pObjID = aObjID.begin(); pObjID != aObjID.end(); ++pObjID) {
        const TGameObject& obj = layer.getObject(*pObjID);
        if (!obj.getTerrainMask()[newTerrainType]) {
            TTilePoint objLoc = layer.getObjectLoc(*pObjID);
            unsigned int i = objLoc.x() - x;
            unsigned int j = objLoc.y() - y;
            if (obj.getBUnderlay() ? obj.getBCellPlaced(i, j) : !obj.getBCellPassable(i, j)) {
                TTileExtent removedExtent;
                removeObject(bSecondLayer, *pObjID, &removedExtent);
                if (!bObjectsRemoved) {
                    *pUpdatedExtent = removedExtent;
                    bObjectsRemoved = true;
                } else {
                    *pUpdatedExtent |= removedExtent;
                }
            }
        }
    }
    if (oldTerrainType == eTerrainWater) {
        bool abAdjacent[TILE_DIR_COUNT];
        computeAdjacentDirs(layer.getWidth(), layer.getHeight(), x, y, abAdjacent);
        for (unsigned int dir = 0; dir < TILE_DIR_COUNT; dir++) {
            if (!abAdjacent[dir])
                continue;
            TTilePoint adjLoc = TPoint<int>(x, y) + akAdjOffset[dir];
            if (layer.getCell(adjLoc).getTerrainType() != eTerrainWater) {
                unsigned int numAdjObjs = layer.getNumObjectIDsAtCell(adjLoc);
                VA_COMPGEN(0x00420907, 0xa, STATIC_DTOR, aAdjObjID)
                DATA(0x0059e250) static vector<int> aAdjObjID;
                aAdjObjID.clear();
                aAdjObjID.reserve(numAdjObjs);
                for (unsigned int i = 0; i < numAdjObjs; i++)
                    aAdjObjID.push_back(layer.getObjectIDAtCell(adjLoc, i));
                for (vector<int>::const_iterator pObjID = aAdjObjID.begin(); pObjID != aAdjObjID.end();
                     ++pObjID) {
                    const TGameObject& obj = layer.getObject(*pObjID);
                    if (obj.getType() == SHIPYARD) {
                        TTilePoint objLoc = layer.getObjectLoc(*pObjID);
                        if (!_isValidShipyardPlacement(layer, obj, objLoc.x(), objLoc.y())) {
                            TTileExtent removedExtent;
                            removeObject(bSecondLayer, *pObjID, &removedExtent);
                            if (!bObjectsRemoved) {
                                *pUpdatedExtent = removedExtent;
                                bObjectsRemoved = true;
                            } else {
                                *pUpdatedExtent |= removedExtent;
                            }
                        }
                    }
                }
            }
        }
    }
    return bObjectsRemoved;
}

// A placeholder's hero leaves the books before the new one enters.
VA(0x0042091b, 0x150)
void TGameMap::_TImpl::setPlaceholderHeroID(bool bSecondLayer, unsigned int objID, THeroID newHeroID)
{
    THeroPlaceholder* pPlaceholder = dynamic_cast<THeroPlaceholder*>(getPLayer(bSecondLayer)->getPObject(objID));
    _TPlayerBookkeeping& playerBookkeeping = *_m_apPlayerBookkeeping[pPlaceholder->getOwner()];
    if (pPlaceholder->getHeroID() != eHeroNone) {
        THeroID heroID = pPlaceholder->getHeroID();
        playerBookkeeping.m_aNumHeroesOfType[THero::s_akClassTraits[THero::s_akTraits[heroID].m_class].m_townType]--;
        playerBookkeeping.m_paHeroPlaceholderID->erase(heroID);
        _m_pBookkeeping->m_heroesOnMap.set(heroID, false);
    } else {
        playerBookkeeping.m_numHeroPlaceholders--;
    }
    pPlaceholder->setHeroID(newHeroID);
    _m_pBookkeeping->m_heroesOnMap.set(newHeroID, true);
    playerBookkeeping.m_paHeroPlaceholderID->insert(newHeroID);
    playerBookkeeping.m_aNumHeroesOfType[THero::s_akClassTraits[THero::s_akTraits[newHeroID].m_class].m_townType]++;
}

VA(0x00420a6b, 0xf7)
void TGameMap::_TImpl::clearPlaceholderHeroID(bool bSecondLayer, unsigned int objID)
{
    THeroPlaceholder* pPlaceholder = dynamic_cast<THeroPlaceholder*>(getPLayer(bSecondLayer)->getPObject(objID));
    _TPlayerBookkeeping& playerBookkeeping = *_m_apPlayerBookkeeping[pPlaceholder->getOwner()];
    THeroID heroID = pPlaceholder->getHeroID();
    THeroClass heroClass = THero::s_akTraits[heroID].m_class;
    _m_apPlayerBookkeeping[pPlaceholder->getOwner()]
        ->m_aNumHeroesOfType[THero::s_akClassTraits[heroClass].m_townType]--;
    playerBookkeeping.m_paHeroPlaceholderID->erase(heroID);
    _m_pBookkeeping->m_heroesOnMap.set(heroID, false);
    pPlaceholder->setHeroID(eHeroNone);
}

VA(0x00420b62, 0x6c)
void TGameMap::_TImpl::setPlaceholderOwner(bool bSecondLayer, unsigned int objID, TPlayer newOwner)
{
    THeroPlaceholder* pPlaceholder = dynamic_cast<THeroPlaceholder*>(getPLayer(bSecondLayer)->getPObject(objID));
    _onRemovingHeroPlaceholder(pPlaceholder);
    pPlaceholder->setOwner(newOwner);
    _onHeroPlaceholderAdded(pPlaceholder, bSecondLayer, objID);
}

// The hero may stand on the map or visit a town there. The player-bookkeeping
// pointer recovers retail's first COW expansion. The on-map flags go through
// bitset subscript proxies: with direct set calls the general bookkeeping
// erase expanded two get() calls that retail retains (89.92% -> 99.97%).
VA(0x00420bce, 0x1fc)
void TGameMap::_TImpl::setHeroID(bool bSecondLayer, unsigned int objID, THeroID newHeroID)
{
    TIdentifiedHero* pHero = dynamic_cast<TIdentifiedHero*>(getPLayer(bSecondLayer)->getPObject(objID));
    if (pHero == NULL)
        pHero = static_cast<TIdentifiedHero*>(
            dynamic_cast<TTown*>(getPLayer(bSecondLayer)->getPObject(objID))->getPVisitingHero());
    THeroID oldHeroID = pHero->getHeroID();
    if (pHero->getOwner() != ePlayerNone) {
        _TPlayerBookkeeping* playerBookkeeping = _m_apPlayerBookkeeping[pHero->getOwner()].get();
        playerBookkeeping->m_aNumHeroesOfType[THero::s_akClassTraits[THero::s_akTraits[oldHeroID].m_class].m_townType]--;
        playerBookkeeping->m_paHeroID->erase(oldHeroID);
    }
    _m_pBookkeeping->m_paHeroRef->erase(oldHeroID);
    _m_pBookkeeping->m_heroesOnMap[oldHeroID] = false;
    pHero->setHeroID(newHeroID);
    _m_pBookkeeping->m_heroesOnMap[newHeroID] = true;
    _m_pBookkeeping->m_paHeroRef->insert(map<THeroID, TMapObjectRef>::value_type(newHeroID,
                                                                                 TMapObjectRef(bSecondLayer, objID)));
    if (pHero->getOwner() != ePlayerNone) {
        _TPlayerBookkeeping* playerBookkeeping = _m_apPlayerBookkeeping[pHero->getOwner()].get();
        playerBookkeeping->m_paHeroID->insert(newHeroID);
        playerBookkeeping->m_aNumHeroesOfType[THero::s_akClassTraits[THero::s_akTraits[newHeroID].m_class].m_townType]++;
    }
}

VA(0x00420dca, 0xa1)
void TGameMap::_TImpl::setHeroOwner(bool bSecondLayer, unsigned int objID, TPlayer newOwner)
{
    THero* pHero = dynamic_cast<THero*>(getPLayer(bSecondLayer)->getPObject(objID));
    TRandomHero* pRandomHero = dynamic_cast<TRandomHero*>(pHero);
    if (pRandomHero != NULL)
        _onRemovingRandomHero(pRandomHero);
    else
        _onRemovingIdentifiedHero(static_cast<TIdentifiedHero*>(pHero));
    pHero->setOwner(newOwner);
    if (pRandomHero != NULL)
        _onRandomHeroAdded(pRandomHero, bSecondLayer, objID);
    else
        _onIdentifiedHeroAdded(static_cast<TIdentifiedHero*>(pHero), bSecondLayer, objID);
}

// The town keeps its own copy of the hero.
VA(0x00420e6b, 0x98)
void TGameMap::_TImpl::setVisitingHero(const THero* pHero, bool bSecondLayer, unsigned int objID)
{
    TTown* pTown = dynamic_cast<TTown*>(getPLayer(bSecondLayer)->getPObject(objID));
    pTown->setVisitingHero(pHero);
    TRandomHero* pRandomHero = dynamic_cast<TRandomHero*>(pTown->getPVisitingHero());
    if (pRandomHero != NULL)
        _onRandomHeroAdded(pRandomHero, bSecondLayer, objID);
    else
        _onIdentifiedHeroAdded(static_cast<TIdentifiedHero*>(pTown->getPVisitingHero()), bSecondLayer, objID);
}

VA(0x00420f03, 0x92)
void TGameMap::_TImpl::removeVisitingHero(bool bSecondLayer, unsigned int objID)
{
    TTown* pTown = dynamic_cast<TTown*>(getPLayer(bSecondLayer)->getPObject(objID));
    TRandomHero* pRandomHero = dynamic_cast<TRandomHero*>(pTown->getPVisitingHero());
    if (pRandomHero != NULL)
        _onRemovingRandomHero(pRandomHero);
    else
        _onRemovingIdentifiedHero(static_cast<TIdentifiedHero*>(pTown->getPVisitingHero()));
    pTown->setVisitingHero(NULL);
    onObjectRemoved();
}

// The visiting hero changes owner with the town.
VA(0x00420f95, 0xe7)
void TGameMap::_TImpl::setTownOwner(TPlayer newOwner, bool bSecondLayer, unsigned int objID)
{
    TTown* pTown = dynamic_cast<TTown*>(getPLayer(bSecondLayer)->getPObject(objID));
    THero* pVisitingHero = pTown->getPVisitingHero();
    if (pVisitingHero != NULL) {
        TRandomHero* pRandomHero = dynamic_cast<TRandomHero*>(pVisitingHero);
        if (pRandomHero != NULL)
            _onRemovingRandomHero(pRandomHero);
        else
            _onRemovingIdentifiedHero(static_cast<TIdentifiedHero*>(pVisitingHero));
    }
    _onRemovingTown(pTown);
    pTown->setOwner(newOwner);
    if (pVisitingHero != NULL)
        pVisitingHero->setOwner(newOwner);
    _onTownAdded(pTown, bSecondLayer, objID);
    if (pVisitingHero != NULL) {
        TRandomHero* pRandomHero = dynamic_cast<TRandomHero*>(pVisitingHero);
        if (pRandomHero != NULL)
            _onRandomHeroAdded(pRandomHero, bSecondLayer, objID);
        else
            _onIdentifiedHeroAdded(static_cast<TIdentifiedHero*>(pVisitingHero), bSecondLayer, objID);
    }
}

VA(0x0042107c, 0xa6)
void TGameMap::_TImpl::linkGeneratorToTown(const TMapObjectRef& generatorRef, const TMapObjectRef& townRef)
{
    TAbstractRandomlyAlignedGenerator* pGenerator = dynamic_cast<TAbstractRandomlyAlignedGenerator*>(
        getPLayer(generatorRef.getBSecondLayer())->getPObject(generatorRef.getObjectID()));
    TTown* pTown = dynamic_cast<TTown*>(getPLayer(townRef.getBSecondLayer())->getPObject(townRef.getObjectID()));
    pGenerator->setTownLinkID(pTown->getLinkID());
}

VA(0x00421122, 0x55)
void TGameMap::_TImpl::unlinkGenerator(const TMapObjectRef& generatorRef)
{
    TAbstractRandomlyAlignedGenerator* pGenerator = dynamic_cast<TAbstractRandomlyAlignedGenerator*>(
        getPLayer(generatorRef.getBSecondLayer())->getPObject(generatorRef.getObjectID()));
    pGenerator->setTownLinkID(TLinkableObject::s_kNoLinkID);
}

VA(0x00421177, 0x8f)
void TGameMap::_TImpl::setQuest(const TMapObjectRef& questLocationRef, auto_ptr<TQuest> pQuest)
{
    TQuestLocation* pQuestLocation = dynamic_cast<TQuestLocation*>(
        getPLayer(questLocationRef.getBSecondLayer())->getPObject(questLocationRef.getObjectID()));
    pQuestLocation->setQuest(pQuest);
}

// A linked quest whose target leaves the map goes with it (0x4278a6).
VA(0x00421206, 0x53)
void TGameMap::_TImpl::clearQuest(const TMapObjectRef& questLocationRef)
{
    TQuestLocation* pQuestLocation = dynamic_cast<TQuestLocation*>(
        getPLayer(questLocationRef.getBSecondLayer())->getPObject(questLocationRef.getObjectID()));
    pQuestLocation->clearQuest();
}

VA(0x00421259, 0x64)
void TGameMap::_TImpl::removeSecondLayer()
{
    assert(isTwoLayer());
    TLayer* pLayer = getPLayer(true);
    TLayer::TObjectIDIter iter = pLayer->objectIDBegin();
    while (iter != pLayer->objectIDEnd()) {
        TMapLayerObjectID objID = *iter++;
        _removeObjectHelper(true, objID);
    }
    _m_aLayer.pop_back();
    _m_bTwoLayer = false;
}

VA(0x004212d6, 0x43)
void TGameMap::_TImpl::addSecondLayer()
{
    assert(!isTwoLayer());
    _m_bTwoLayer = true;
    _m_aLayer.push_back(TLayer(_m_size));
}

// One edition at a time. Armageddon's Blade enables the heroes Restoration
// lacked, moves Lord Haart (eHeroLordHaart, 4) to his new id 144, whose
// Complete enumerator is not recovered, and disables the heroes it lacks.
// Cleanup probes: a heroMoved flag with nested breaks flips the layer-loop
// branch; putting the flag in its condition scores 89.67%. No native evidence
// establishes that extra flag, so retain the shared search exit.
VA(0x00421319, 0x1d1)
void TGameMap::_TImpl::setVersion(EGameVersion newVersion)
{
    if (newVersion - _m_version > 1)
        setVersion(EGameVersion(newVersion - 1));
    EGameVersion oldVersion = _m_version;
    if (oldVersion == GAME_VERSION_ROE && newVersion == GAME_VERSION_AB) {
        bitset<kNumHeroes>& disabledHeroes = _m_pProperties->m_disabledHeroes;
        for (unsigned int heroID = 0; heroID < kNumHeroes; heroID++) {
            if (!akHeroTraits[heroID].m_availableInOriginal
                && !akHeroTraits[heroID].m_special)
                disabledHeroes.set(heroID, false);
        }
    }
    _m_version = newVersion;
    if (oldVersion == GAME_VERSION_ROE && newVersion == GAME_VERSION_AB) {
        unsigned int numLayers = _m_bTwoLayer ? 2 : 1;
        for (unsigned int layerNum = 0; layerNum < numLayers; layerNum++) {
            TLayer* pLayer = getPLayer(layerNum);
            for (TLayer::TObjectIDIter iter = pLayer->objectIDBegin(); iter != pLayer->objectIDEnd(); ++iter) {
                TGameObject* pObj = pLayer->getPObject(*iter);
                TIdentifiedHero* pHero = dynamic_cast<TIdentifiedHero*>(pObj);
                if (pHero == NULL) {
                    TTown* pTown = dynamic_cast<TTown*>(pObj);
                    if (pTown != NULL && pTown->getPVisitingHero() != NULL)
                        pHero = dynamic_cast<TIdentifiedHero*>(pTown->getPVisitingHero());
                }
                if (pHero != NULL && pHero->getHeroID() == eHeroLordHaart) {
                    setHeroID(layerNum != 0, *iter, THeroID(144));
                    goto heroMoved;
                }
            }
        }
    heroMoved:
        bitset<kNumHeroes>& disabledHeroes = _m_pProperties->m_disabledHeroes;
        for (unsigned int heroID = 0; heroID < kNumHeroes; heroID++) {
            if (!akHeroTraits[heroID].m_availableInExpansion)
                disabledHeroes.set(heroID, true);
        }
    }
}

VA(0x004214ea, 0x39)
const TGameObject* TGameMap::_TImpl::getPObject(bool bSecondLayer, unsigned int objID) const
{
    assert(!bSecondLayer || _m_bTwoLayer);
    const TLayer& layer = getLayer(bSecondLayer);
    if (!layer.isObjectIDValid(objID))
        return NULL;
    return layer.getPObject(objID);
}

// The object a link id names: the map keeps where each linkable object
// lies, and a town holds its visiting hero's id as well.
VA(0x00421523, 0x69)
const TLinkableObject* TGameMap::_TImpl::getPLinkableObject(int linkID) const
{
    TMapObjectRef objRef = _m_paLinkableObjectRef->find(linkID)->second;
    const TLinkableObject* pLinkable = dynamic_cast<const TLinkableObject*>(
        &getLayer(objRef.getBSecondLayer()).getObject(objRef.getObjectID()));
    while (pLinkable->getLinkID() != linkID)
        pLinkable = pLinkable->getPContainedObject();
    return pLinkable;
}

// A fresh object of the type for its owner, if the map's edition has the
// type and its caps have room: a hero takes a free hero of its class, a
// prisoner one of any class. Retail EH states 0x0d..0x1a establish the
// shared factory arm order: garrisons through shrines, then dwellings and
// quest guards. Keep that source order even though VC6 reorders the blocks.
VA(0x0042158c, 0x1118)
auto_ptr<TGameObject> TGameMap::_TImpl::createObject(const TObjectType& objType, TPlayer owner) const
{
    assert(owner >= ePlayerNone && owner < kNumPlayers);
    assert(_m_pBookkeeping->m_numHeroes <= s_kMaxHeroesOnMap);
    assert(_m_pBookkeeping->m_numTowns <= s_kMaxTownsOnMap);
    EGameVersion requiredVersion = getRequiredVersion(objType);
    if (_m_version < requiredVersion)
        throw TCreateObjFailureNotSupportedByReleaseVersion(requiredVersion);
    TCappedObjectTypeInfoMap::const_iterator pCappedObjTypeInfo = getCappedObjectTypeInfoMap().find(objType.getType());
    if (pCappedObjTypeInfo != getCappedObjectTypeInfoMap().end()) {
        unsigned int typeOrdinal = pCappedObjTypeInfo->second->m_ordinal;
        assert(typeOrdinal < _m_pBookkeeping->m_aNumObjsOfCappedType.size());
        if (_m_pBookkeeping->m_aNumObjsOfCappedType[typeOrdinal] >= pCappedObjTypeInfo->second->m_cap)
            throw TCreateObjFailureTooManyInstancesOfTypeOnMap(pCappedObjTypeInfo->second->m_type,
                                                               pCappedObjTypeInfo->second->m_cap);
    }
    auto_ptr<TGameObject> pObj;
    switch (objType.getType()) {
    case HERO_PLACEHOLDER:
        {
            if (_m_pBookkeeping->m_numHeroes >= s_kMaxHeroesOnMap)
                throw TCreateObjFailureTooManyHeroesOnMap();
            if (owner == ePlayerNone)
                throw TCreateObjFailureNoOwnerForHero();
            unsigned int numHeroes = _m_apPlayerBookkeeping[owner]->m_numHeroes;
            if ((*_m_pProperties->m_paPlayer)[owner].getBGenerateHero())
                numHeroes++;
            if (numHeroes >= s_kMaxHeroesPerPlayer)
                throw TCreateObjFailureTooManyHeroesForPlayer();
            pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createHeroPlaceholder(objType, owner).release());
        }
        break;
    case HERO:
        {
            if (_m_pBookkeeping->m_numHeroes >= s_kMaxHeroesOnMap)
                throw TCreateObjFailureTooManyHeroesOnMap();
            if (owner == ePlayerNone)
                throw TCreateObjFailureNoOwnerForHero();
            unsigned int numHeroes = _m_apPlayerBookkeeping[owner]->m_numHeroes;
            if ((*_m_pProperties->m_paPlayer)[owner].getBGenerateHero())
                numHeroes++;
            if (numHeroes >= s_kMaxHeroesPerPlayer)
                throw TCreateObjFailureTooManyHeroesForPlayer();
            THeroID heroID = _pickRandomHero(THeroClass(objType.getExtra()));
            if (heroID == eHeroNone)
                throw TCreateObjFailureNoAvailableHeroesInClass();
            auto_ptr<TNonRandomHero> pHero = _s_pObjectFactory->createNonRandomHero(objType, owner, heroID);
            if (pHero.get() == NULL)
                throw TAllocationFailure();
            _makeLinkIDUnique(*pHero);
            pObj = auto_ptr<TGameObject>(pHero.release());
        }
        break;
    case RANDOM_HERO:
        {
            if (_m_pBookkeeping->m_numHeroes >= s_kMaxHeroesOnMap)
                throw TCreateObjFailureTooManyHeroesOnMap();
            if (owner == ePlayerNone)
                throw TCreateObjFailureNoOwnerForHero();
            unsigned int numHeroes = _m_apPlayerBookkeeping[owner]->m_numHeroes;
            if ((*_m_pProperties->m_paPlayer)[owner].getBGenerateHero())
                numHeroes++;
            if (numHeroes >= s_kMaxHeroesPerPlayer)
                throw TCreateObjFailureTooManyHeroesForPlayer();
            auto_ptr<TRandomHero> pHero = _s_pObjectFactory->createRandomHero(objType, owner);
            if (pHero.get() == NULL)
                throw TAllocationFailure();
            _makeLinkIDUnique(*pHero);
            pObj = auto_ptr<TGameObject>(pHero.release());
        }
        break;
    case PRISON:
        {
            if (_m_pBookkeeping->m_numHeroes >= s_kMaxHeroesOnMap)
                throw TCreateObjFailureTooManyHeroesOnMap();
            int heroClass = 0;
            THeroID heroID;
            while ((heroID = _pickRandomHero(THeroClass(heroClass))) == eHeroNone) {
                if (++heroClass >= kNumHeroClasses)
                    throw TCreateObjFailureTooManyHeroesOnMap();
            }
            pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createPrison(objType, heroID).release());
        }
        break;
    case RANDOM_TOWN:
    case TOWN:
        assert(objType.getType() == RANDOM_TOWN || (objType.getExtra() >= 0 && objType.getExtra() < kNumTownTypes));
        if (_m_pBookkeeping->m_numTowns == s_kMaxTownsOnMap)
            throw TCreateObjFailureTooManyTownsOnMap();
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createTown(objType, owner).release());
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
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createMonster(objType).release());
        break;
    case EVENT:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createEvent(objType).release());
        break;
    case OCEAN_BOTTLE:
    case SIGN:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createSign(objType).release());
        break;
    case SHIPYARD:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createFlaggable(objType, owner).release());
        break;
    case LIGHTHOUSE:
    case MINE:
    case ABANDONED_MINE:
        if ((objType.getType() != MINE && objType.getType() != ABANDONED_MINE)
            || objType.getExtra() < kNumGameResourceTypes)
            pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createMine(objType, owner).release());
        else {
            assert(objType.getExtra() == kNumGameResourceTypes);
            pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createAbandonedMine(objType).release());
        }
        break;
    case GARRISON:
    case GARRISON2:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createGarrison(objType, owner).release());
        break;
    case ARTIFACT:
    case RANDOM_ARTIFACT:
    case RANDOM_ARTIFACT_1:
    case RANDOM_ARTIFACT_2:
    case RANDOM_ARTIFACT_3:
    case RANDOM_ARTIFACT_4:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createArtifact(objType).release());
        break;
    case SPELL_SCROLL:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createSpellScroll(objType).release());
        break;
    case RANDOM_RESOURCE:
    case RESOURCE:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createResource(objType).release());
        break;
    case BLACK_BOX:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createBlackBox(objType).release());
        break;
    case SCHOLAR:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createScholar(objType).release());
        break;
    case SEER:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createSeersHut(objType).release());
        break;
    case HOLY_GRAIL:
        if (_m_pBookkeeping->m_bGrailPlaced)
            throw TCreateObjFailureHolyGrailAlreadyPlaced();
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createHolyGrail(objType).release());
        break;
    case SHRINE1:
    case SHRINE2:
    case SHRINE3:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createShrine(objType).release());
        break;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createGenerator(objType, owner).release());
        break;
    case RANDOM_DWELLING_LVL:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createRandomlyAlignedGenerator(objType, owner).release());
        break;
    case RANDOM_DWELLING_FACTION:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createRandomlyLeveledGenerator(objType, owner).release());
        break;
    case RANDOM_DWELLING:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createRandomGenerator(objType, owner).release());
        break;
    case QUEST_GUARD:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createQuestGuard(objType).release());
        break;
    case WITCH_HUT:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createWitchHut(objType).release());
        break;
    default:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createGenericObject(objType).release());
        break;
    }
    if (pObj.get() == NULL)
        throw TAllocationFailure();
    return pObj;
}

// An object read from a stream, made by the factory for its kind: the
// mine types hold abandoned mines past the seven resources.
VA(0x00422868, 0xd7a)
auto_ptr<TGameObject> TGameMap::_TImpl::_createObject(const TObjectType& objType, TRawIStream* pIStream,
                                                     int version) const
{
    assert(pIStream != NULL);
    auto_ptr<TGameObject> pObj;
    switch (objType.getType()) {
    case HERO_PLACEHOLDER:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createHeroPlaceholder(objType, pIStream, version).release());
        break;
    case HERO:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createNonRandomHero(objType, pIStream, version).release());
        break;
    case RANDOM_HERO:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createRandomHero(objType, pIStream, version).release());
        break;
    case PRISON:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createPrison(objType, pIStream, version).release());
        break;
    case RANDOM_TOWN:
    case TOWN:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createTown(objType, pIStream, version).release());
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
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createMonster(objType, pIStream, version).release());
        break;
    case EVENT:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createEvent(objType, pIStream, version).release());
        break;
    case OCEAN_BOTTLE:
    case SIGN:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createSign(objType, pIStream, version).release());
        break;
    case SHIPYARD:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createFlaggable(objType, pIStream, version).release());
        break;
    case LIGHTHOUSE:
    case MINE:
    case ABANDONED_MINE:
        if ((objType.getType() != MINE && objType.getType() != ABANDONED_MINE)
            || objType.getExtra() < kNumGameResourceTypes)
            pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createMine(objType, pIStream, version).release());
        else
            pObj = auto_ptr<TGameObject>(
                _s_pObjectFactory->createAbandonedMine(objType, pIStream, version).release());
        break;
    case GARRISON:
    case GARRISON2:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createGarrison(objType, pIStream, version).release());
        break;
    case ARTIFACT:
    case RANDOM_ARTIFACT:
    case RANDOM_ARTIFACT_1:
    case RANDOM_ARTIFACT_2:
    case RANDOM_ARTIFACT_3:
    case RANDOM_ARTIFACT_4:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createArtifact(objType, pIStream, version).release());
        break;
    case SPELL_SCROLL:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createSpellScroll(objType, pIStream, version).release());
        break;
    case RANDOM_RESOURCE:
    case RESOURCE:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createResource(objType, pIStream, version).release());
        break;
    case BLACK_BOX:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createBlackBox(objType, pIStream, version).release());
        break;
    case SCHOLAR:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createScholar(objType, pIStream, version).release());
        break;
    case SEER:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createSeersHut(objType, pIStream, version).release());
        break;
    case HOLY_GRAIL:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createHolyGrail(objType, pIStream, version).release());
        break;
    case SHRINE1:
    case SHRINE2:
    case SHRINE3:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createShrine(objType, pIStream, version).release());
        break;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createGenerator(objType, pIStream, version).release());
        break;
    case RANDOM_DWELLING_LVL:
        pObj = auto_ptr<TGameObject>(
            _s_pObjectFactory->createRandomlyAlignedGenerator(objType, pIStream, version).release());
        break;
    case RANDOM_DWELLING_FACTION:
        pObj = auto_ptr<TGameObject>(
            _s_pObjectFactory->createRandomlyLeveledGenerator(objType, pIStream, version).release());
        break;
    case RANDOM_DWELLING:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createRandomGenerator(objType, pIStream, version).release());
        break;
    case QUEST_GUARD:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createQuestGuard(objType, pIStream, version).release());
        break;
    case WITCH_HUT:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createWitchHut(objType, pIStream, version).release());
        break;
    default:
        pObj = auto_ptr<TGameObject>(_s_pObjectFactory->createGenericObject(objType, pIStream, version).release());
        break;
    }
    if (pObj.get() == NULL)
        throw TAllocationFailure();
    return pObj;
}

// Whether a fresh object of the type could be created for the player: the
// checks createObject makes, and for a hero a free one in its class.
VA(0x004235e2, 0x216)
bool TGameMap::_TImpl::canCreate(const TObjectType& objType, TPlayer player) const
{
    assert(player >= ePlayerNone && player < kNumPlayers);
    if (_m_version < getRequiredVersion(objType))
        return false;
    TCappedObjectTypeInfoMap::const_iterator pCappedObjTypeInfo = getCappedObjectTypeInfoMap().find(objType.getType());
    if (pCappedObjTypeInfo != getCappedObjectTypeInfoMap().end()) {
        unsigned int typeOrdinal = pCappedObjTypeInfo->second->m_ordinal;
        assert(typeOrdinal < _m_pBookkeeping->m_aNumObjsOfCappedType.size());
        if (_m_pBookkeeping->m_aNumObjsOfCappedType[typeOrdinal] >= pCappedObjTypeInfo->second->m_cap)
            return false;
    }
    switch (objType.getType()) {
    case TOWN:
    case RANDOM_TOWN:
        assert(objType.getType() == RANDOM_TOWN || (objType.getExtra() >= 0 && objType.getExtra() < kNumTownTypes));
        return _m_pBookkeeping->m_numTowns < s_kMaxTownsOnMap;
    case RANDOM_HERO:
    case HERO_PLACEHOLDER:
        {
            if (player == ePlayerNone || _m_pBookkeeping->m_numHeroes >= s_kMaxHeroesOnMap)
                return false;
            unsigned int numHeroes = _m_apPlayerBookkeeping[player]->m_numHeroes;
            if ((*_m_pProperties->m_paPlayer)[player].getBGenerateHero())
                numHeroes++;
            return numHeroes < s_kMaxHeroesPerPlayer;
        }
    case PRISON:
        return _m_pBookkeeping->m_numHeroes < s_kMaxHeroesOnMap;
    case HOLY_GRAIL:
        return !_m_pBookkeeping->m_bGrailPlaced;
    case HERO:
        {
            assert(objType.getExtra() >= 0 && objType.getExtra() < kNumHeroClasses);
            if (player == ePlayerNone || _m_pBookkeeping->m_numHeroes >= s_kMaxHeroesOnMap)
                return false;
            unsigned int numHeroes = _m_apPlayerBookkeeping[player]->m_numHeroes;
            if ((*_m_pProperties->m_paPlayer)[player].getBGenerateHero())
                numHeroes++;
            if (numHeroes >= s_kMaxHeroesPerPlayer)
                return false;
            const THero::TClassTraits& classTraits = THero::s_akClassTraits[objType.getExtra()];
            for (set<THeroID>::const_iterator pHeroID = classTraits.m_heroes.begin(); pHeroID != classTraits.m_heroes.end();
                 ++pHeroID)
                if (THero::s_akTraits[*pHeroID].m_gameVersions.test(_m_version)
                    && !_m_pBookkeeping->m_heroesOnMap.test(*pHeroID)
                    && !_m_pProperties->m_disabledHeroes.test(*pHeroID))
                    return true;
            return false;
        }
    default:
        return true;
    }
}

// An object as streamObject wrote it: its type, then its own data.
VA(0x004237f8, 0x47)
auto_ptr<TGameObject> TGameMap::_TImpl::reconstructObject(streambuf* pStreamBuf, int version) const
{
    assert(pStreamBuf != NULL);
    TRawIStream iStream(pStreamBuf);
    TObjectType objType;
    iStream >> objType;
    return _createObject(objType, &iStream, version);
}

// The class's heroes a new hero could be.
VA(0x0042383f, 0x154)
set<THeroID> TGameMap::_TImpl::getAvailableHeroesInClass(THeroClass heroClass) const
{
    const THero::TClassTraits& classTraits = THero::s_akClassTraits[heroClass];
    set<THeroID> result;
    for (set<THeroID>::const_iterator pHeroID = classTraits.m_heroes.begin(); pHeroID != classTraits.m_heroes.end();
         ++pHeroID)
        if (THero::s_akTraits[*pHeroID].m_gameVersions.test(_m_version) && !_m_pBookkeeping->m_heroesOnMap.test(*pHeroID)
            && !_m_pProperties->m_disabledHeroes.test(*pHeroID))
            result.insert(*pHeroID);
    return result;
}

// The players that may take another hero.
VA(0x00423998, 0x5f)
bitset<kNumPlayers> TGameMap::_TImpl::getAvailableHeroOwnersMask() const
{
    bitset<kNumPlayers> result;
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        unsigned int numHeroes = _m_apPlayerBookkeeping[player]->m_numHeroes;
        if (getPlayers()[player].getBGenerateHero())
            numHeroes++;
        result.set(player, numHeroes < s_kMaxHeroesPerPlayer);
    }
    return result;
}

VA(0x004239f7, 0x37)
unsigned int TGameMap::_TImpl::getNumObelisksOnMap() const
{
    TCappedObjectTypeInfoMap::const_iterator pObeliskInfo = getCappedObjectTypeInfoMap().find(OBELISK);
    assert(pObeliskInfo != getCappedObjectTypeInfoMap().end());
    assert(pObeliskInfo->second->m_ordinal < _m_pBookkeeping->m_aNumObjsOfCappedType.size());
    return _m_pBookkeeping->m_aNumObjsOfCappedType[pObeliskInfo->second->m_ordinal];
}

// A player's town types when the map does not choose them: those of its
// towns, else of its heroes; any type when a town or hero is random or the
// player has neither. The fixed-hero arm precedes the random fallback;
// its unsigned <= 0 test preserves retail's JA, and both fixed arms share
// the false-result tail after the town loop.
VA(0x00423a2e, 0xf2)
TPlayerInfo::TTownTypes TGameMap::_TImpl::getDefaultTownTypes(TPlayer player) const
{
    TPlayerInfo::TTownTypes result;
    const _TPlayerBookkeeping& playerBookkeeping = *_m_apPlayerBookkeeping[player];
    int numTownTypes = _m_version != GAME_VERSION_ROE ? kNumTownTypes : kNumTownTypes - 1;
    if (playerBookkeeping.m_townRefs.size() > 0) {
        if (playerBookkeeping.m_numRandomTowns > 0) {
            result.m_mask = ~bitset<kNumTownTypes>(0);
            result.m_bRandom = true;
        } else {
            for (int townType = 0; townType < numTownTypes; townType++)
                result.m_mask.set(townType, playerBookkeeping.m_aNumTownsOfType[townType] > 0);
            result.m_bRandom = false;
        }
    } else if (playerBookkeeping.m_numRandomHeroes <= 0
               && find_if(playerBookkeeping.m_aNumHeroesOfType.begin(),
                          playerBookkeeping.m_aNumHeroesOfType.begin() + numTownTypes,
                          bind2nd(greater<unsigned int>(), 0U))
                      != playerBookkeeping.m_aNumHeroesOfType.begin() + numTownTypes) {
        for (int townType = 0; townType < numTownTypes; townType++)
            result.m_mask.set(townType, playerBookkeeping.m_aNumHeroesOfType[townType] > 0);
        result.m_bRandom = false;
    } else {
        result.m_mask = ~bitset<kNumTownTypes>();
        result.m_bRandom = true;
    }
    return result;
}

// The map file: the header the scenario list reads, the editor's settings,
// the cells, the numbered object types, the objects (a town's visiting hero
// right after it), the timed events and the reserved tail.
// Loki's shared object passes retain object references and named visiting
// heroes, and Loki writes counts as cast size() calls. Const bitset
// subscripts and the positive custom-hero inequality guard reproduce
// Complete's retained test/equality calls. Retail re-reads each player's
// placeholder set through the bookkeeping handle for begin and every end
// test, names the main town's layer before the object lookup, and reads the
// game prototype before the map's. A named first iterator gives the older
// edition's artifact copy retail's argument order and ebx reload. Residual:
// stack homes (retail's 31-byte reserved array shares its slot with later
// block locals, as in the reader, so its scope ends early; a bare block
// reproduces that but has no other evidence), that copy's 0x81 register and
// a pos store at its return slot, and the timed-event count's store order (a
// named size_type count matches it). Temporary condition visitors, a by-value
// main-town reference, implicit resize default arguments and naming the last
// or destination iterator score lower.
VA(0x00423b20, 0xc10)
void TGameMap::_TImpl::save(streambuf* pStreamBuf) const
{
    TRawOStream stream(pStreamBuf);
    TGameMapHeader header;
    header.m_bPlayable = _isPlayable();
    header.m_dimension = _s_akDimension[_m_size];
    header.m_bTwoLayer = _m_bTwoLayer;
    header.m_name = _m_pProperties->m_name;
    header.m_desc = _m_pProperties->m_desc;
    header.m_difficulty = _m_pProperties->m_difficulty;
    header.m_maxHeroLevel = _m_pProperties->m_maxHeroLevel;
    int player;
    for (player = 0; player < kNumPlayers; player++) {
        const _TPlayerBookkeeping& playerBookkeeping = *_m_apPlayerBookkeeping[player];
        const TPlayerInfo& playerInfo = (*_m_pProperties->m_paPlayer)[player];
        TGameMapHeader::TPlayerSlot& slot = header.m_aPlayer[player];
        slot.m_bHumanPlayable = playerInfo.getBHumanPlayable();
        slot.m_bComputerPlayable = playerInfo.getBComputerPlayable();
        slot.m_behaviorType = playerInfo.getBehaviorType();
        if (playerInfo.getBPresent()) {
            TPlayerInfo::TTownTypes townTypes = playerInfo.getBCustomTownTypes()
                                                   ? playerInfo.getTownTypes()
                                                   : getDefaultTownTypes(TPlayer(player));
            slot.m_bCustomTownTypes = playerInfo.getBCustomTownTypes();
            slot.m_townTypes = townTypes.m_mask;
            slot.m_bRandomTown = townTypes.m_bRandom;
        }
        slot.m_bHasMainTown = playerInfo.getBHasMainTown();
        if (playerInfo.getBHasMainTown()) {
            slot.m_bGenerateHero = playerInfo.getBGenerateHero();
            const TMapObjectRef& mainTownRef = playerInfo.getMainTownRef();
            const TLayer& mainTownLayer = getLayer(mainTownRef.getBSecondLayer());
            const TTown* pMainTown = dynamic_cast<const TTown*>(mainTownLayer.getPObject(mainTownRef.getObjectID()));
            slot.m_mainTownType = pMainTown->getType() != RANDOM_TOWN ? pMainTown->getTownType() : -1;
            _getObjectLoc(mainTownRef, &slot.m_mainTownLoc);
        }
        slot.m_bRandomHero = playerBookkeeping.m_numRandomHeroes > 0;
        if (playerBookkeeping.m_paHeroID->size() > 0) {
            const TNonRandomHero* pHero = _findPlayersNonRandomHero(TPlayer(player));
            assert(pHero != NULL);
            slot.m_heroID = pHero->getHeroID();
            slot.m_heroPortrait = pHero->getBCustomPortrait() ? pHero->getPortrait() : -1;
            if (pHero->getBCustomName())
                slot.m_heroName = pHero->getName();
        } else {
            slot.m_heroID = -1;
        }
        slot.m_numPlaceholders = playerBookkeeping.m_numHeroPlaceholders;
        slot.m_heroes.reserve(playerBookkeeping.m_paHeroID->size() + playerBookkeeping.m_paHeroPlaceholderID->size());
        set<THeroID>::const_iterator pHeroID;
        for (pHeroID = playerBookkeeping.m_paHeroID->begin(); pHeroID != playerBookkeeping.m_paHeroID->end();
             ++pHeroID) {
            slot.m_heroes.resize(slot.m_heroes.size() + 1, TGameMapHeader::THeroIdentity());
            slot.m_heroes.back().m_heroID = *pHeroID;
            const TIdentifiedHero* pHero = _findHero(*pHeroID);
            if (pHero->getBCustomName())
                slot.m_heroes.back().m_name = pHero->getName();
        }
        for (pHeroID = playerBookkeeping.m_paHeroPlaceholderID->begin();
             pHeroID != playerBookkeeping.m_paHeroPlaceholderID->end(); ++pHeroID) {
            slot.m_heroes.resize(slot.m_heroes.size() + 1, TGameMapHeader::THeroIdentity());
            slot.m_heroes.back().m_heroID = *pHeroID;
        }
    }
    {
        _TGetVictoryConditionDataFunc getVCData(*this);
        getVCData.getData(_m_pProperties->m_pVictoryCondition.get(), &header.m_vcData);
    }
    {
        _TGetLossConditionDataFunc getLCData(*this);
        getLCData.getData(_m_pProperties->m_pLossCondition.get(), &header.m_lcData);
    }
    const TTeamInfo& teamInfo = *_m_pProperties->m_pTeamInfo;
    header.m_numTeams = teamInfo.getBHasTeams() ? teamInfo.getNumTeams() : 0;
    if (teamInfo.getBHasTeams()) {
        for (player = 0; player < kNumPlayers; player++)
            header.m_aTeam[player] = teamInfo.getPlayerTeam(TPlayer(player));
    }
    int numHeroes = _m_version != GAME_VERSION_ROE ? kNumHeroes : 128;
    int heroID;
    for (heroID = 0; heroID < numHeroes; heroID++)
        header.m_availableHeroes.set(heroID, !_m_pBookkeeping->m_heroesOnMap[heroID]
                                                && !_m_pProperties->m_disabledHeroes[heroID]);
    unsigned int numPlaceholderHeroes = 0;
    for (player = 0; player < kNumPlayers; player++)
        numPlaceholderHeroes += _m_apPlayerBookkeeping[player]->m_paHeroPlaceholderID->size();
    header.m_placeholderHeroIDs.reserve(numPlaceholderHeroes);
    for (player = 0; player < kNumPlayers; player++) {
        for (set<THeroID>::const_iterator pHeroID = _m_apPlayerBookkeeping[player]->m_paHeroPlaceholderID->begin();
             pHeroID != _m_apPlayerBookkeeping[player]->m_paHeroPlaceholderID->end(); ++pHeroID)
            header.m_placeholderHeroIDs.push_back(*pHeroID);
    }
    for (heroID = 0; heroID < kNumHeroes; heroID++) {
        const THeroPrototype& gamePrototype = THero::s_akTraits[heroID].m_prototype;
        const THeroPrototype& prototype = (*_m_pProperties->m_aHeroPrototype)[heroID];
        if (prototype.getName() != gamePrototype.getName() || prototype.getPortrait() != gamePrototype.getPortrait()
            || prototype.getAvailability() != gamePrototype.getAvailability()) {
            TGameMapHeader::TCustomHero customHero;
            if (prototype.getPortrait() != gamePrototype.getPortrait())
                customHero.m_portrait = prototype.getPortrait();
            if (prototype.getName() != gamePrototype.getName())
                customHero.m_name = prototype.getName();
            customHero.m_availability = prototype.getAvailability();
            header.m_customHeroes.insert(map<int, TGameMapHeader::TCustomHero>::value_type(heroID, customHero));
        }
    }
    header.write(stream, _m_version);
    signed char aReserved[kNumMapReserved];
    fill_n(aReserved, sizeof(aReserved), 0);
    stream << aReserved;
    if (_m_version >= GAME_VERSION_SOD) {
        writeBitset(stream, _m_pProperties->m_disabledArtifacts);
    } else if (_m_version >= GAME_VERSION_AB) {
        bitset<129> disabledArtifacts(0);
        TConstBitsetIterator<kNumArtifacts> first(_m_pProperties->m_disabledArtifacts, 0);
        copy(first, TConstBitsetIterator<kNumArtifacts>(_m_pProperties->m_disabledArtifacts, 129),
             TBitsetIterator<129>(disabledArtifacts, 0));
        writeBitset(stream, disabledArtifacts);
    }
    if (_m_version >= GAME_VERSION_SOD) {
        writeBitset(stream, _m_pProperties->m_disabledSpells);
        writeBitset(stream, _m_pProperties->m_disabledSkills);
    }
    writeContainer(stream, *_m_pProperties->m_paRumor);
    if (_m_version >= GAME_VERSION_SOD)
        _writeHeroSettings(&stream, _m_version);
    unsigned int numLayers = _m_bTwoLayer ? 2 : 1;
    unsigned int layerNum;
    long numObjs = 0;
    for (layerNum = 0; layerNum < numLayers; layerNum++) {
        writeCellData(stream, _m_aLayer[layerNum]);
        for (TLayer::TObjectIDIter iter = _m_aLayer[layerNum].objectIDBegin(); iter != _m_aLayer[layerNum].objectIDEnd();
             ++iter) {
            numObjs++;
            const TTown* pTown = dynamic_cast<const TTown*>(_m_aLayer[layerNum].getPObject(*iter));
            if (pTown != NULL && pTown->getPVisitingHero() != NULL)
                numObjs++;
        }
    }
    TUniqueSet<TObjectType> objTypes;
    DATA_COMPGEN_GUARD(0x0059e2c0, objTypeTableGuard, kObjTypeTable)
    VA_COMPGEN(0x0042489a, 0xa, STATIC_DTOR, kObjTypeTable)
    DATA(0x0059e380) static const TObjectTypeTable kObjTypeTable("objtmplt.txt");
    for (vector<TObjectType>::const_iterator pObjType = kObjTypeTable.m_objectTypes.begin();
         pObjType != kObjTypeTable.m_objectTypes.end(); pObjType++)
        objTypes.add(*pObjType);
    vector<long> aObjTypeID(numObjs);
    long objNum = 0;
    for (layerNum = 0; layerNum < numLayers; layerNum++) {
        for (TLayer::TObjectIDIter iter = _m_aLayer[layerNum].objectIDBegin(); iter != _m_aLayer[layerNum].objectIDEnd();
             ++iter) {
            const TGameObject& obj = _m_aLayer[layerNum].getObject(*iter);
            aObjTypeID[objNum++] = objTypes.add(obj.getObjectType());
            const TTown* pTown = dynamic_cast<const TTown*>(&obj);
            if (pTown != NULL) {
                const THero* pHero = pTown->getPVisitingHero();
                if (pHero != NULL)
                    aObjTypeID[objNum++] = objTypes.add(pHero->getObjectType());
            }
        }
    }
    assert(objNum == numObjs);
    stream << static_cast<long>(objTypes.numItems());
    for (unsigned int typeID = 0; typeID < objTypes.numItems(); typeID++)
        stream << objTypes.get(typeID);
    signed char aObjReserved[kNumObjectReserved];
    fill_n(aObjReserved, sizeof(aObjReserved), 0);
    objNum = 0;
    stream << numObjs;
    for (layerNum = 0; layerNum < numLayers; layerNum++) {
        for (TLayer::TObjectIDIter iter = _m_aLayer[layerNum].objectIDBegin(); iter != _m_aLayer[layerNum].objectIDEnd();
             ++iter) {
            TTilePoint loc = _m_aLayer[layerNum].getObjectLoc(*iter);
            stream << static_cast<unsigned char>(loc.x()) << static_cast<unsigned char>(loc.y())
                   << static_cast<unsigned char>(layerNum) << aObjTypeID[objNum++] << aObjReserved;
            const TGameObject& obj = _m_aLayer[layerNum].getObject(*iter);
            obj.write(&stream, _m_version);
            const TTown* pTown = dynamic_cast<const TTown*>(&obj);
            if (pTown != NULL) {
                const THero* pHero = pTown->getPVisitingHero();
                if (pHero != NULL) {
                    stream << static_cast<unsigned char>(loc.x()) << static_cast<unsigned char>(loc.y())
                           << static_cast<unsigned char>(layerNum) << aObjTypeID[objNum++] << aObjReserved;
                    pHero->write(&stream, _m_version);
                }
            }
        }
    }
    assert(objNum == numObjs);
    stream << static_cast<long>(_m_pProperties->m_paTimedEvent->size());
    for (unsigned int event = 0; event < _m_pProperties->m_paTimedEvent->size(); event++)
        (*_m_pProperties->m_paTimedEvent)[event].write(&stream, _m_version);
    signed char aTrailer[kNumMapTrailer];
    fill_n(aTrailer, sizeof(aTrailer), 0);
    stream << aTrailer;
}

namespace {

// The timed events' order in the map text: by their first day, ties kept in
// the map's order (the stable sort's comparison, h3maped 0x439f46).
struct TFirstOccurenceLess {
    bool operator()(const TTimedEvent* pLhs, const TTimedEvent* pRhs) const
    {
        return pLhs->getFirstOccurence() < pRhs->getFirstOccurence();
    }
};

// A character that is not white space.
struct TIsNotSpace {
    bool operator()(char c) const { return !isspace(c); }
};

}

// Reads back the text exportText writes: every section header, field and
// object heading must match the map as it is; the fields replace the
// map's, tabs turning back into spaces or line breaks.
VA(0x00424926, 0x124a)
void TGameMap::_TImpl::importText(istream* pIStream)
{
    assert(pIStream != NULL);
    DATA_COMPGEN_GUARD(0x0059e358, importTextSectionGuard, kSectionStart)
    VA_COMPGEN(0x00425b99, 0xd, STATIC_DTOR, kSectionStart)
    DATA(0x0059e268) static const string kSectionStart("===== ");
    VA_COMPGEN(0x00425b8c, 0xd, STATIC_DTOR, kSectionEnd)
    DATA(0x0059e298) static const string kSectionEnd(" =====");
    string line;
    getline(*pIStream, line);
    if (line != kSectionStart + kMapNameStr + kSectionEnd)
        throw TImportTextFailure();
    getline(*pIStream, line);
    if (line.size() > s_kMaxNameLen)
        line.erase(s_kMaxNameLen);
    replace(line.begin(), line.end(), '\t', ' ');
    setName(line);
    getline(*pIStream, line);
    if (!line.empty())
        throw TImportTextFailure();
    getline(*pIStream, line);
    if (line != kSectionStart + kMapDescriptionStr + kSectionEnd)
        throw TImportTextFailure();
    getline(*pIStream, line);
    if (line.size() > s_kMaxDescLen)
        line.erase(s_kMaxDescLen);
    replace(line.begin(), line.end(), '\t', '\n');
    setDesc(line);
    getline(*pIStream, line);
    if (!line.empty())
        throw TImportTextFailure();
    getline(*pIStream, line);
    if (line != kSectionStart + kRumorsStr + kSectionEnd)
        throw TImportTextFailure();
    for (vector<TRumor>::iterator pRumor = _m_pProperties->m_paRumor->begin();
         pRumor != _m_pProperties->m_paRumor->end(); pRumor++) {
        getline(*pIStream, line);
        if (!line.empty())
            throw TImportTextFailure();
        try {
            pRumor->importText(pIStream, _m_version);
        } catch (const TRumor::TImportTextFailure&) {
            throw TImportTextFailure();
        }
    }
    getline(*pIStream, line);
    if (!line.empty())
        throw TImportTextFailure();
    getline(*pIStream, line);
    if (line != kSectionStart + kTimedEventsStr + kSectionEnd)
        throw TImportTextFailure();
    {
        vector<TTimedEvent>& timedEvents = *_m_pProperties->m_paTimedEvent;
        vector<TTimedEvent*> apTimedEvent;
        apTimedEvent.reserve(timedEvents.size());
        for (vector<TTimedEvent>::iterator pTimedEvent = timedEvents.begin(); pTimedEvent != timedEvents.end();
             pTimedEvent++)
            apTimedEvent.push_back(pTimedEvent);
        stable_sort(apTimedEvent.begin(), apTimedEvent.end(), TFirstOccurenceLess());
        for (vector<TTimedEvent*>::iterator ppTimedEvent = apTimedEvent.begin(); ppTimedEvent != apTimedEvent.end();
             ppTimedEvent++) {
            getline(*pIStream, line);
            if (!line.empty())
                throw TImportTextFailure();
            try {
                (*ppTimedEvent)->importText(pIStream, _m_version);
            } catch (const TTimedEvent::TImportTextFailure&) {
                throw TImportTextFailure();
            }
        }
    }
    getline(*pIStream, line);
    if (!line.empty())
        throw TImportTextFailure();
    if (_m_version >= GAME_VERSION_SOD) {
        getline(*pIStream, line);
        if (line != kSectionStart + kHeroesPageCaptionStr + kSectionEnd)
            throw TImportTextFailure();
        for (THeroID heroID = THeroID(0); heroID < kNumHeroes; heroID = THeroID(heroID + 1)) {
            const THeroPrototype& prototype = getHeroPrototype(heroID);
            bool bCustomName = prototype.getName() != THero::s_akTraits[heroID].m_prototype.getName();
            bool bCustomBiography = prototype.getBiography() != THero::s_akTraits[heroID].m_prototype.getBiography();
            if (bCustomName || bCustomBiography) {
                getline(*pIStream, line);
                if (!line.empty())
                    throw TImportTextFailure();
                THeroPrototype& editedPrototype = (*_m_pProperties->m_aHeroPrototype)[heroID];
                if (bCustomName) {
                    getline(*pIStream, line);
                    if (line != string(kNameStr) + ':')
                        throw TImportTextFailure();
                    getline(*pIStream, line);
                    if (line.size() > THeroPrototype::s_kMaxNameLen)
                        line.erase(THeroPrototype::s_kMaxNameLen);
                    replace(line.begin(), line.end(), '\t', ' ');
                    if (find_if(line.begin(), line.end(), TIsNotSpace()) == line.end())
                        throw TImportTextFailure();
                    editedPrototype.setName(line);
                }
                if (bCustomBiography) {
                    getline(*pIStream, line);
                    if (line != string(kBiographyStr) + ':')
                        throw TImportTextFailure();
                    getline(*pIStream, line);
                    replace(line.begin(), line.end(), '\t', '\n');
                    editedPrototype.setBiography(line);
                }
            }
        }
        getline(*pIStream, line);
        if (!line.empty())
            throw TImportTextFailure();
    }
    getline(*pIStream, line);
    if (line != kSectionStart + kObjectsStr + kSectionEnd)
        throw TImportTextFailure();
    unsigned int numLayers = isTwoLayer() ? 2 : 1;
    for (unsigned int layerNum = 0; layerNum < numLayers; layerNum++) {
        TLayer& layer = _m_aLayer[layerNum];
        for (TLayer::TObjectIDIter iter = layer.objectIDBegin(); iter != layer.objectIDEnd(); iter++) {
            const TGameObject& obj = layer.getObject(*iter);
            if (obj.hasText()) {
                getline(*pIStream, line);
                if (!line.empty())
                    throw TImportTextFailure();
                TTilePoint loc = layer.getObjectLoc(*iter);
                if (obj.hasTrigger())
                    loc -= TTilePoint(obj.getTriggerLoc().m_x, obj.getTriggerLoc().m_y);
                int c = pIStream->get();
                if (c != '(')
                    throw TImportTextFailure();
                int n;
                *pIStream >> n;
                if (n != loc.x())
                    throw TImportTextFailure();
                c = pIStream->get();
                if (c != ',')
                    throw TImportTextFailure();
                c = pIStream->get();
                if (c != ' ')
                    throw TImportTextFailure();
                *pIStream >> n;
                if (n != loc.y())
                    throw TImportTextFailure();
                c = pIStream->get();
                if (c != ',')
                    throw TImportTextFailure();
                c = pIStream->get();
                if (c != ' ')
                    throw TImportTextFailure();
                *pIStream >> n;
                if (n != layerNum)
                    throw TImportTextFailure();
                c = pIStream->get();
                if (c != ')')
                    throw TImportTextFailure();
                c = pIStream->get();
                if (c != ' ')
                    throw TImportTextFailure();
                getline(*pIStream, line);
                if (line != string("***") + obj.getTypeName() + string("***"))
                    throw TImportTextFailure();
                TGameObject* pObj = getPLayer(layerNum)->getPObject(*iter);
                try {
                    pObj->importText(pIStream, _m_version);
                } catch (const TGameObject::TImportTextFailure&) {
                    throw TImportTextFailure();
                }
            }
        }
    }
    getline(*pIStream, line);
    if (!line.empty())
        throw TImportTextFailure();
    getline(*pIStream, line);
    if (line != kSectionStart + kEndOfFileStr + kSectionEnd)
        throw TImportTextFailure();
}

// The map's text for translation: its name, description, rumors, timed
// events (by their first day), the Shadow of Death heroes' custom names and
// biographies, and each object that has text, by its place and type. A
// line break inside a field becomes a tab. The version accessor preserves
// retail's version load and section-string registers; Loki also retains the
// indexed getLayer call. All 0x936 native instruction bytes agree after
// relocation pairing; refreshed retail targets also report the body exact.
VA(0x00425bbe, 0x936)
void TGameMap::_TImpl::exportText(ostream* pOStream) const
{
    assert(pOStream != NULL);
    DATA_COMPGEN_GUARD(0x0059e2e8, exportTextSectionGuard, kSectionStart)
    VA_COMPGEN(0x00426501, 0xd, STATIC_DTOR, kSectionStart)
    DATA(0x0059e360) static const string kSectionStart("===== ");
    VA_COMPGEN(0x004264f4, 0xd, STATIC_DTOR, kSectionEnd)
    DATA(0x0059e2d8) static const string kSectionEnd(" =====");
    *pOStream << kSectionStart + kMapNameStr + kSectionEnd << '\n' << getName() << "\n\n";
    string desc = getDesc();
    replace(desc.begin(), desc.end(), '\n', '\t');
    *pOStream << kSectionStart + kMapDescriptionStr + kSectionEnd << '\n' << desc << "\n\n";
    *pOStream << kSectionStart + kRumorsStr + kSectionEnd << '\n';
    for (vector<TRumor>::const_iterator pRumor = getRumors().begin(); pRumor != getRumors().end(); pRumor++) {
        *pOStream << '\n';
        pRumor->exportText(pOStream, getVersion());
    }
    *pOStream << '\n';
    *pOStream << kSectionStart + kTimedEventsStr + kSectionEnd << '\n';
    {
        const vector<TTimedEvent>& timedEvents = getTimedEvents();
        vector<const TTimedEvent*> apTimedEvent;
        apTimedEvent.reserve(timedEvents.size());
        for (vector<TTimedEvent>::const_iterator pTimedEvent = timedEvents.begin(); pTimedEvent != timedEvents.end();
             pTimedEvent++)
            apTimedEvent.push_back(pTimedEvent);
        stable_sort(apTimedEvent.begin(), apTimedEvent.end(), TFirstOccurenceLess());
        for (vector<const TTimedEvent*>::const_iterator ppTimedEvent = apTimedEvent.begin();
             ppTimedEvent != apTimedEvent.end(); ppTimedEvent++) {
            *pOStream << '\n';
            (*ppTimedEvent)->exportText(pOStream, getVersion());
        }
    }
    *pOStream << '\n';
    if (getVersion() >= GAME_VERSION_SOD) {
        *pOStream << kSectionStart + kHeroesPageCaptionStr + kSectionEnd << '\n';
        for (THeroID heroID = THeroID(0); heroID < kNumHeroes; heroID = THeroID(heroID + 1)) {
            const THeroPrototype& prototype = getHeroPrototype(heroID);
            bool bCustomName = prototype.getName() != THero::s_akTraits[heroID].m_prototype.getName();
            bool bCustomBiography = prototype.getBiography() != THero::s_akTraits[heroID].m_prototype.getBiography();
            if (bCustomName || bCustomBiography) {
                *pOStream << '\n';
                if (bCustomName)
                    *pOStream << kNameStr << ':' << '\n' << prototype.getName() << '\n';
                if (bCustomBiography) {
                    string biography = prototype.getBiography();
                    replace(biography.begin(), biography.end(), '\n', '\t');
                    *pOStream << kBiographyStr << ':' << '\n' << biography << '\n';
                }
            }
        }
        *pOStream << '\n';
    }
    *pOStream << kSectionStart + kObjectsStr + kSectionEnd << '\n';
    unsigned int numLayers = isTwoLayer() ? 2 : 1;
    for (unsigned int layerNum = 0; layerNum < numLayers; layerNum++) {
        const TLayer& layer = getLayer(layerNum);
        for (TLayer::TObjectIDIter iter = layer.objectIDBegin(); iter != layer.objectIDEnd(); ++iter) {
            const TGameObject& obj = layer.getObject(*iter);
            if (obj.hasText()) {
                TTilePoint loc = layer.getObjectLoc(*iter);
                if (obj.hasTrigger())
                    loc -= obj.getTriggerLoc();
                *pOStream << "\n(" << static_cast<int>(loc.x()) << ", " << static_cast<int>(loc.y()) << ", "
                          << static_cast<int>(layerNum) << ") "
                          << string("***") + obj.getTypeName() + string("***") << '\n';
                obj.exportText(pOStream, getVersion());
            }
        }
    }
    *pOStream << '\n';
    *pOStream << kSectionStart + kEndOfFileStr + kSectionEnd << '\n';
}

// Whether an object fits at (x, y): its trigger cells on the map, its
// blocking cells on terrain it allows, no trigger under another's blocking
// cell or blocking cell over another's trigger, and no object both above
// and below it. The id lists hold unsigned ids, as Loki's
// find<unsigned int *, unsigned int> over them shows.
VA(0x0042650e, 0x3dd)
bool TGameMap::_TImpl::_isValidPlacement(const TLayer& layer, const TGameObject& obj, unsigned int x, unsigned int y)
{
    DATA_COMPGEN_GUARD(0x0059e370, placementObjIDsGuard, aLowerObjIDs)
    VA_COMPGEN(0x00426931, 0xa, STATIC_DTOR, aLowerObjIDs)
    DATA(0x0059e2c8) static vector<unsigned int> aLowerObjIDs;
    VA_COMPGEN(0x00426927, 0xa, STATIC_DTOR, aHigherObjIDs)
    DATA(0x0059e288) static vector<unsigned int> aHigherObjIDs;
    aLowerObjIDs.clear();
    aHigherObjIDs.clear();
    unsigned int heightMap[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT];
    constructObjectHeightMap(obj, heightMap);
    for (unsigned int i = 0; i < obj.getWidth(); i++) {
        unsigned int cellX = x - i;
        for (unsigned int j = 0; j < obj.getHeight(); j++) {
            unsigned int cellY = y - j;
            if (cellX >= layer.getWidth() || cellY >= layer.getHeight()) {
                if (obj.getBCellTrigger(i, j))
                    return false;
                continue;
            }
            if (!obj.getBCellPlaced(i, j))
                continue;
            unsigned int height = heightMap[i][j];
            const TLayer::TCell& cell = layer.getCell(cellX, cellY);
            const vector<TLayer::_TObjectCellInfo>* paObjInfo = cell._m_paObjInfo.get();
            if (paObjInfo != NULL) {
                const vector<TLayer::_TObjectCellInfo>& aObjInfo = *paObjInfo;
                vector<TLayer::_TObjectCellInfo>::const_iterator pObjInfo = aObjInfo.begin();
                while (pObjInfo != aObjInfo.end()) {
                    if (pObjInfo->m_height >= height)
                        break;
                    if (find(aLowerObjIDs.begin(), aLowerObjIDs.end(), pObjInfo->m_objID) == aLowerObjIDs.end())
                        aLowerObjIDs.push_back(pObjInfo->m_objID);
                    ++pObjInfo;
                }
                while (pObjInfo != aObjInfo.end()) {
                    if (pObjInfo->m_height > height)
                        break;
                    assert(pObjInfo->m_height == height);
                    ++pObjInfo;
                }
                while (pObjInfo != aObjInfo.end()) {
                    assert(pObjInfo->m_height > height);
                    if (find(aHigherObjIDs.begin(), aHigherObjIDs.end(), pObjInfo->m_objID) == aHigherObjIDs.end())
                        aHigherObjIDs.push_back(pObjInfo->m_objID);
                    ++pObjInfo;
                }
            }
            bool bPassable = obj.getBCellPassable(i, j);
            if ((!bPassable || obj.getBUnderlay()) && !obj.getTerrainMask()[cell.getTerrainType()])
                return false;
            if (!bPassable && paObjInfo != NULL) {
                const vector<TLayer::_TObjectCellInfo>& aObjInfo = *paObjInfo;
                if (obj.getBCellTrigger(i, j)) {
                    for (vector<TLayer::_TObjectCellInfo>::const_iterator pObjInfo = aObjInfo.begin();
                         pObjInfo != aObjInfo.end(); ++pObjInfo) {
                        const TGameObject& otherObj = layer.getObject(pObjInfo->m_objID);
                        TTilePoint otherLoc = layer.getObjectLoc(pObjInfo->m_objID);
                        unsigned int otherI = otherLoc.x() - cellX;
                        unsigned int otherJ = otherLoc.y() - cellY;
                        if (!otherObj.getBCellPassable(otherI, otherJ))
                            return false;
                    }
                } else {
                    for (vector<TLayer::_TObjectCellInfo>::const_iterator pObjInfo = aObjInfo.begin();
                         pObjInfo != aObjInfo.end(); ++pObjInfo) {
                        const TGameObject& otherObj = layer.getObject(pObjInfo->m_objID);
                        TTilePoint otherLoc = layer.getObjectLoc(pObjInfo->m_objID);
                        unsigned int otherI = otherLoc.x() - cellX;
                        unsigned int otherJ = otherLoc.y() - cellY;
                        if (otherObj.getBCellTrigger(otherI, otherJ))
                            return false;
                    }
                }
            }
        }
    }
    for (vector<unsigned int>::const_iterator pObjID = aLowerObjIDs.begin(); pObjID != aLowerObjIDs.end(); ++pObjID)
        if (find(aHigherObjIDs.begin(), aHigherObjIDs.end(), *pObjID) != aHigherObjIDs.end())
            return false;
    return obj.getType() != SHIPYARD || _isValidShipyardPlacement(layer, obj, x, y);
}

// A shipyard needs water at one of the cells beside its dock.
VA(0x0042693b, 0x129)
bool TGameMap::_TImpl::_isValidShipyardPlacement(const TLayer& layer, const TGameObject& shipyard, unsigned int x,
                                                 unsigned int y)
{
    assert(shipyard.getType() == SHIPYARD);
    DATA_COMPGEN_GUARD(0x0059e2e9, waterOffsetGuard, akWaterOffset)
    VA_COMPGEN(0x00426a64, 0x1, STATIC_DTOR, akWaterOffset)
    DATA(0x0059e2f0) static const TPoint<int> akWaterOffset[] = {
        TPoint<int>(1, 1), TPoint<int>(1, 0), TPoint<int>(1, -1), TPoint<int>(0, 1), TPoint<int>(0, -1),
        TPoint<int>(-1, 1), TPoint<int>(-1, -1), TPoint<int>(-2, 1), TPoint<int>(-2, -1), TPoint<int>(-3, 1),
        TPoint<int>(-3, 0), TPoint<int>(-3, -1)
    };
    for (unsigned int i = 0; i < sizeof(akWaterOffset) / sizeof(akWaterOffset[0]); i++) {
        TTilePoint loc = TPoint<int>(x, y) + akWaterOffset[i];
        if (loc.x() >= layer.getWidth() || loc.y() >= layer.getHeight())
            continue;
        if (layer.getCell(loc).getTerrainType() == eTerrainWater)
            return true;
    }
    return false;
}

// The map's customized heroes (Shadow of Death maps): per hero a flag,
// then each customized part behind its own flag. The flags, experience and
// sex come through readValue, the Complete-era read form of the campaign
// editor's header reader (h3ccmped GameMapHeader.cpp); Loki's one reused
// byte flag local is RoE-era. The inline replay fits the lighter,
// free-helper reads: they leave retail's budget for the prototype handles'
// get() splits and the skills map constructor. Retail normalizes the
// secondary-skills, artifacts, biography and primary-skills flags
// (setne/test) before testing them, so those keep bool locals; it
// sign-extends the sex before testing -1. The secondary-skills stream
// temporary preserves its construction/assignment EH states. Residual:
// retail keeps ~TArtifactContainer out of line (its nested ~TArray budget
// falls short here) and the stream in EBX. The inline solver fits only a
// ~TArray<TArtifact, 19> 3+ tuples cheaper or one fewer site after the
// artifacts (the biography string's constructor or destructor): retail's
// ~TArtifactContainer then expands ~TArray and the veto keeps it a call.
// readValue<string> for the biography fixes EBX (93.36) but is an
// out-of-line call retail does not make. Failed probes: an empty explicit
// ~TArtifactContainer, named artifact or secondary-skills locals, a
// signed char sex, a bool experience flag.
VA(0x00426a65, 0x215)
void TGameMap::_TImpl::_readHeroSettings(TRawIStream* pIStream, int version)
{
    for (int heroID = 0; heroID < kNumHeroes; heroID++) {
        if (!readValue<signed char>(*pIStream))
            continue;
        THeroPrototype& prototype = (*_m_pProperties->m_aHeroPrototype)[heroID];
        if (readValue<signed char>(*pIStream))
            prototype.setExperience(readValue<long>(*pIStream));
        bool bHasSecondarySkills = readValue<signed char>(*pIStream) != 0;
        if (bHasSecondarySkills)
            prototype.setSecondarySkills(THeroPrototype::TSecondarySkills(pIStream, version));
        bool bHasArtifacts = readValue<signed char>(*pIStream) != 0;
        if (bHasArtifacts)
            prototype.setArtifacts(THeroPrototype::TArtifactContainer(pIStream, version));
        bool bHasBiography = readValue<signed char>(*pIStream) != 0;
        if (bHasBiography) {
            string biography;
            *pIStream >> biography;
            prototype.setBiography(biography);
        }
        int sex = readValue<signed char>(*pIStream);
        if (sex != -1)
            prototype.setSex(sex);
        if (readValue<signed char>(*pIStream))
            prototype.setSpells(THeroPrototype::TSpells(pIStream, version));
        bool bHasPrimarySkills = readValue<signed char>(*pIStream) != 0;
        if (bHasPrimarySkills)
            prototype.setPrimarySkills(THeroPrototype::TPrimarySkills(pIStream, version));
    }
}

// A town brings its visiting hero along.
VA(0x00426d00, 0xed)
TMapLayerObjectID TGameMap::_TImpl::_placeTypedObject(bool bSecondLayer, TTown* pTown, const TTilePoint& loc,
                                                     TTileExtent* pUpdatedExtent)
{
    TMapLayerObjectID objID;
    try {
        objID = _placeNewObject(bSecondLayer, pTown, loc, pUpdatedExtent);
    } catch (...) {
        delete pTown;
        throw;
    }
    const TTown* pPlacedTown = dynamic_cast<const TTown*>(getLayer(bSecondLayer).getPObject(objID));
    _onTownAdded(pPlacedTown, bSecondLayer, objID);
    if (pPlacedTown->getPVisitingHero() != NULL) {
        const TNonRandomHero* pNonRandomHero = dynamic_cast<const TNonRandomHero*>(pPlacedTown->getPVisitingHero());
        if (pNonRandomHero != NULL)
            _onIdentifiedHeroAdded(pNonRandomHero, bSecondLayer, objID);
        else
            _onRandomHeroAdded(static_cast<const TRandomHero*>(pPlacedTown->getPVisitingHero()), bSecondLayer, objID);
    }
    return objID;
}

// What every object must pass: it lies on the map, the map's edition has
// it, its type's cap has room and its cells take it. The layer then owns
// it, and the cells it covers are the update.
VA(0x00426ded, 0x15a)
TMapLayerObjectID TGameMap::_TImpl::_placeNewObject(bool bSecondLayer, TGameObject* pObj, const TTilePoint& loc,
                                                   TTileExtent* pUpdatedExtent)
{
    if (!_isOnMap(*pObj, loc.x(), loc.y()))
        throw TPlaceObjFailurePlacementNotOnMap();
    EGameVersion requiredVersion = getRequiredVersion(pObj->getObjectType());
    if (_m_version < requiredVersion)
        throw TPlaceObjFailureNotSupportedByReleaseVersion(requiredVersion);
    TCappedObjectTypeInfoMap::const_iterator pCappedObjTypeInfo = getCappedObjectTypeInfoMap().find(pObj->getType());
    if (pCappedObjTypeInfo != getCappedObjectTypeInfoMap().end()) {
        unsigned int typeOrdinal = pCappedObjTypeInfo->second->m_ordinal;
        const TRefCountingPtr<_TBookkeeping>& pConstBookkeeping = _m_pBookkeeping;
        if (pConstBookkeeping->m_aNumObjsOfCappedType[typeOrdinal] >= pCappedObjTypeInfo->second->m_cap)
            throw TPlaceObjFailureTooManyInstancesOfTypeOnMap(pCappedObjTypeInfo->second->m_type,
                                                               pCappedObjTypeInfo->second->m_cap);
    }
    TLayer* pLayer = getPLayer(bSecondLayer);
    if (!_isValidPlacement(*pLayer, *pObj, loc.x(), loc.y()))
        throw TPlaceObjFailureInvalidPlacement();
    TMapLayerObjectID objID = pLayer->_placeObject(auto_ptr<TGameObject>(pObj), loc);
    *pUpdatedExtent = pLayer->getObjectExtent(objID);
    return objID;
}

VA(0x00426fad, 0x50)
void TGameMap::_TImpl::_assignUniqueLinkID(TLinkableObject* pLinkable) const
{
    map<unsigned int, TMapObjectRef>::const_iterator pObjRef = _m_paLinkableObjectRef->find(pLinkable->getLinkID());
    while (pObjRef != _m_paLinkableObjectRef->end()) {
        pLinkable->assignNewLinkID();
        pObjRef = _m_paLinkableObjectRef->find(pLinkable->getLinkID());
    }
}

// No more heroes than the map's cap, nor than eight for a player, counting
// the hero a player's main town generates.
VA(0x00427025, 0x93)
TMapLayerObjectID TGameMap::_TImpl::_placeNewObject(bool bSecondLayer, TBasicHero* pHero, const TTilePoint& loc,
                                                   TTileExtent* pUpdatedExtent)
{
    const TRefCountingPtr<_TBookkeeping>& pConstBookkeeping = _m_pBookkeeping;
    if (pConstBookkeeping->m_numHeroes >= s_kMaxHeroesOnMap)
        throw TPlaceObjFailureTooManyHeroesOnMap();
    if (pHero->getOwner() != ePlayerNone) {
        const TRefCountingPtr<_TPlayerBookkeeping>& pConstPlayerBookkeeping =
            _m_apPlayerBookkeeping[pHero->getOwner()];
        unsigned int numHeroes = pConstPlayerBookkeeping->m_numHeroes;
        if (getPlayers()[pHero->getOwner()].getBGenerateHero())
            numHeroes++;
        if (numHeroes >= s_kMaxHeroesPerPlayer)
            throw TPlaceObjFailureTooManyHeroesForPlayer();
    }
    return _placeNewObject(bSecondLayer, static_cast<TPlayableObject*>(pHero), loc, pUpdatedExtent);
}

// A placeholder's hero must be free, or the placeholder falls back to its
// power rank.
VA(0x0042710f, 0x47)
TMapLayerObjectID TGameMap::_TImpl::_placeNewObject(bool bSecondLayer, THeroPlaceholder* pPlaceholder,
                                                   const TTilePoint& loc, TTileExtent* pUpdatedExtent)
{
    if (pPlaceholder->getHeroID() != eHeroNone && !_isHeroAvailable(pPlaceholder->getHeroID()))
        pPlaceholder->setHeroID(eHeroNone);
    return _placeNewObject(bSecondLayer, static_cast<TBasicHero*>(pPlaceholder), loc, pUpdatedExtent);
}

// A hero that is taken becomes another of its class.
VA(0x00427156, 0x87)
TMapLayerObjectID TGameMap::_TImpl::_placeNewObject(bool bSecondLayer, TNonRandomHero* pHero, const TTilePoint& loc,
                                                   TTileExtent* pUpdatedExtent)
{
    if (!_isHeroAvailable(pHero->getHeroID())) {
        THeroID heroID = _pickRandomHero(pHero->getHeroClass());
        if (heroID == eHeroNone)
            throw TPlaceObjFailureNoAvailableHeroesInClass();
        pHero->setHeroID(heroID);
    }
    _assignUniqueLinkID(pHero);
    return _placeNewObject(bSecondLayer, static_cast<TBasicHero*>(pHero), loc, pUpdatedExtent);
}

// A prisoner that is taken becomes another of its class, or of any.
// Loki _placePrison advances the fallback class and throws inside the loop.
// The same structure reproduces Complete's signed loop and register counter.
VA(0x00427207, 0xa2)
TMapLayerObjectID TGameMap::_TImpl::_placeNewObject(bool bSecondLayer, TPrison* pPrison, const TTilePoint& loc,
                                                   TTileExtent* pUpdatedExtent)
{
    if (!_isHeroAvailable(pPrison->getHeroID())) {
        THeroID heroID = _pickRandomHero(pPrison->getHeroClass());
        if (heroID == eHeroNone) {
            for (int heroClass = 0;;) {
                heroID = _pickRandomHero(THeroClass(heroClass));
                if (heroID != eHeroNone)
                    break;
                if (++heroClass >= kNumHeroClasses)
                    throw TPlaceObjFailureNoAvailableHeroesInClass();
            }
        }
        pPrison->setHeroID(heroID);
    }
    _assignUniqueLinkID(pPrison);
    return _placeNewObject(bSecondLayer, static_cast<TBasicHero*>(pPrison), loc, pUpdatedExtent);
}

// The town cap, and the visiting hero's: a taken visitor becomes another of
// its class or leaves. Retail expands the visitor's _assignUniqueLinkID
// (keeping its find and assignNewLinkID calls); ours is cb 132, past the
// /O1 candidate limit of 128. Spellings under the limit change the helper's
// own exact body: a map reference local (cb 123, 80.79%), a single
// `while (find != end)` test (51.68%) or `end != find` (cb 87, 73.06%).
// Same-code spellings stay over it: `!(it == end)` (cb 132), a for loop
// (135), direct-initialized iterator (140), iterator declared before a for
// loop (141).
VA(0x004272a9, 0x16e)
TMapLayerObjectID TGameMap::_TImpl::_placeNewObject(bool bSecondLayer, TTown* pTown, const TTilePoint& loc,
                                                   TTileExtent* pUpdatedExtent)
{
    const TRefCountingPtr<_TBookkeeping>& pConstBookkeeping = _m_pBookkeeping;
    if (pConstBookkeeping->m_numTowns == s_kMaxTownsOnMap)
        throw TPlaceObjFailureTooManyTownsOnMap();
    THero* pVisitingHero = pTown->getPVisitingHero();
    if (pVisitingHero != NULL) {
        if (pConstBookkeeping->m_numHeroes >= s_kMaxHeroesOnMap)
            throw TPlaceObjFailureTooManyHeroesOnMap();
        const TRefCountingPtr<_TPlayerBookkeeping>& pConstPlayerBookkeeping =
            _m_apPlayerBookkeeping[pTown->getOwner()];
        unsigned int numHeroes = pConstPlayerBookkeeping->m_numHeroes;
        if (getPlayers()[pTown->getOwner()].getBGenerateHero())
            numHeroes++;
        if (numHeroes >= s_kMaxHeroesPerPlayer)
            throw TPlaceObjFailureTooManyHeroesForPlayer();
        TIdentifiedHero* pIdentifiedHero = dynamic_cast<TIdentifiedHero*>(pVisitingHero);
        if (pIdentifiedHero != NULL && !_isHeroAvailable(pIdentifiedHero->getHeroID())) {
            THeroID heroID = _pickRandomHero(pIdentifiedHero->getHeroClass());
            if (heroID != eHeroNone)
                pIdentifiedHero->setHeroID(heroID);
            else
                pTown->setVisitingHero(NULL);
        }
        // FLAGGED FOR CLEANUP (lever, owner's 2026-11-28 rule): the visitor's
        // _assignUniqueLinkID(pVisitingHero) is written out through a const
        // view of the implementation, as retail expands it here; the natural
        // helper call scores 77.02%.
        const TGameMap::_TImpl* pConstThis = this;
        map<unsigned int, TMapObjectRef>::const_iterator pObjRef =
            pConstThis->_m_paLinkableObjectRef->find(pVisitingHero->getLinkID());
        while (pObjRef != pConstThis->_m_paLinkableObjectRef->end()) {
            pVisitingHero->assignNewLinkID();
            pObjRef = pConstThis->_m_paLinkableObjectRef->find(pVisitingHero->getLinkID());
        }
    }
    _assignUniqueLinkID(pTown);
    return _placeNewObject(bSecondLayer, static_cast<TPlayableObject*>(pTown), loc, pUpdatedExtent);
}

// One Grail, at least nine cells from every edge.
VA(0x00427444, 0x89)
TMapLayerObjectID TGameMap::_TImpl::_placeNewObject(bool bSecondLayer, THolyGrail* pHolyGrail, const TTilePoint& loc,
                                                   TTileExtent* pUpdatedExtent)
{
    if (isGrailOnMap())
        throw TPlaceObjFailureHolyGrailAlreadyPlaced();
    if (!(loc.x() >= 9 && loc.y() >= 9 && loc.x() < getWidth() - 9 && loc.y() < getHeight() - 9))
        throw TPlaceObjFailureHolyGrailTooCloseToEdge();
    return _placeNewObject(bSecondLayer, static_cast<TGameObject*>(pHolyGrail), loc, pUpdatedExtent);
}

// A dwelling keeps its town only if that is a random town on the map.
VA(0x004274f7, 0x54)
TMapLayerObjectID TGameMap::_TImpl::_placeNewObject(bool bSecondLayer, TAbstractRandomlyAlignedGenerator* pGenerator,
                                                   const TTilePoint& loc, TTileExtent* pUpdatedExtent)
{
    if (pGenerator->getTownLinkID() != TLinkableObject::s_kNoLinkID && !_isRandomTownLink(pGenerator->getTownLinkID()))
        pGenerator->setTownLinkID(TLinkableObject::s_kNoLinkID);
    return _placeNewObject(bSecondLayer, static_cast<TGameObject*>(pGenerator->getPFlaggableObject()), loc,
                           pUpdatedExtent);
}

// A defeat quest keeps its target only if the map still has it, as a hero
// or a monster. The typed target, null unless the link resolves, gives
// retail's quest-location EBX and zero EDI (99.17%). The remaining residual
// is the merged final test: retail `test eax, eax`, ours `cmp eax, edi`.
// Tested: `pTarget == NULL || dynamic_cast(..) == NULL`, split ifs, a bool
// of that test, a hoisted target or quest local, an early return (92.85% or
// lower); a ternary typed target (96.25%); one arm alone (90.76%).
// The `pTarget == NULL || dynamic_cast(..) == NULL` form (92.85%) emits
// retail's instructions exactly, with the quest location and zero in EDI/EBX
// swapped; dynamic_cast of the lookup result alone has no null test (84.10%).
VA(0x0042754b, 0xb5)
TMapLayerObjectID TGameMap::_TImpl::_placeNewObject(bool bSecondLayer, TQuestLocation* pQuestLocation,
                                                   const TTilePoint& loc, TTileExtent* pUpdatedExtent)
{
    if (pQuestLocation->getPQuest() != NULL) {
        const TQuestDefeatHero* pDefeatHero = dynamic_cast<const TQuestDefeatHero*>(pQuestLocation->getPQuest());
        if (pDefeatHero != NULL) {
            const TLinkableObject* pTarget = _findLinkableObject(pDefeatHero->getHeroLinkID());
            const THero* pHero = NULL;
            if (pTarget != NULL)
                pHero = dynamic_cast<const THero*>(pTarget);
            if (pHero == NULL)
                pQuestLocation->clearQuest();
        } else {
            const TQuestDefeatMonster* pDefeatMonster =
                dynamic_cast<const TQuestDefeatMonster*>(pQuestLocation->getPQuest());
            if (pDefeatMonster != NULL) {
                const TLinkableObject* pTarget = _findLinkableObject(pDefeatMonster->getMonsterLinkID());
                const TMonster* pMonster = NULL;
                if (pTarget != NULL)
                    pMonster = dynamic_cast<const TMonster*>(pTarget);
                if (pMonster == NULL)
                    pQuestLocation->clearQuest();
            }
        }
    }
    return _placeNewObject(bSecondLayer, static_cast<TGameObject*>(pQuestLocation), loc, pUpdatedExtent);
}

VA(0x00427600, 0x61)
void TGameMap::_TImpl::_removeObjectHelper(bool bSecondLayer, unsigned int objID)
{
    TLayer* pLayer = getPLayer(bSecondLayer);
    _onRemovingObject(pLayer->getObject(objID), static_cast<TBookkeptObjectTypes*>(NULL));
    pLayer->_removeObject(objID);
    onObjectRemoved();
    _m_pClient->onMapObjectRemoved(bSecondLayer, objID);
}

// A removed object may have been a condition's town, hero or monster.
VA(0x00427661, 0x101)
void TGameMap::_TImpl::onObjectRemoved()
{
    const TRefCountingPtr<_TProperties>& pConstProperties = _m_pProperties;
    if (!_isValid(pConstProperties->m_pLossCondition.get())) {
        TRefCountingAutoPtr<TLossCondition> pNoLossCondition((auto_ptr<TLossCondition>()));
        _m_pProperties->m_pLossCondition = pNoLossCondition;
    }
    if (!_isValid(pConstProperties->m_pVictoryCondition.get())) {
        TRefCountingAutoPtr<TVictoryCondition> pNoVictoryCondition((auto_ptr<TVictoryCondition>()));
        _m_pProperties->m_pVictoryCondition = pNoVictoryCondition;
    }
}

// A capped type's count follows its objects (the linkable and playable
// additions pass their place, which the count ignores).
VA(0x00427762, 0x5e)
void TGameMap::_TImpl::_onGeneralObjectAdded(const TGameObject& obj, bool bSecondLayer, unsigned int objID)
{
    TCappedObjectTypeInfoMap::const_iterator pCappedObjTypeInfo = getCappedObjectTypeInfoMap().find(obj.getType());
    if (pCappedObjTypeInfo != getCappedObjectTypeInfoMap().end()) {
        unsigned int typeOrdinal = pCappedObjTypeInfo->second->m_ordinal;
        assert(typeOrdinal < _m_pBookkeeping->m_aNumObjsOfCappedType.size());
        assert(_m_pBookkeeping->m_aNumObjsOfCappedType[typeOrdinal] < pCappedObjTypeInfo->second->m_cap);
        _m_pBookkeeping->m_aNumObjsOfCappedType[typeOrdinal]++;
    }
}

VA(0x004277c0, 0x5e)
void TGameMap::_TImpl::_onRemovingGeneralObject(const TGameObject& obj)
{
    TCappedObjectTypeInfoMap::const_iterator pCappedObjTypeInfo = getCappedObjectTypeInfoMap().find(obj.getType());
    if (pCappedObjTypeInfo != getCappedObjectTypeInfoMap().end()) {
        unsigned int typeOrdinal = pCappedObjTypeInfo->second->m_ordinal;
        assert(typeOrdinal < _m_pBookkeeping->m_aNumObjsOfCappedType.size());
        assert(_m_pBookkeeping->m_aNumObjsOfCappedType[typeOrdinal] > 0);
        _m_pBookkeeping->m_aNumObjsOfCappedType[typeOrdinal]--;
    }
}

// Where each linkable object lies, by its link id.
VA(0x0042781e, 0x4a)
void TGameMap::_TImpl::_registerLinkable(const TLinkableObject& linkable, bool bSecondLayer, unsigned int objID)
{
    _m_paLinkableObjectRef->insert(map<unsigned int, TMapObjectRef>::value_type(linkable.getLinkID(),
                                                                                TMapObjectRef(bSecondLayer, objID)));
}

VA(0x00427868, 0x3e)
void TGameMap::_TImpl::_onLinkableAdded(const TLinkableObject* pLinkable, bool bSecondLayer, unsigned int objID)
{
    _onGeneralObjectAdded(*pLinkable, bSecondLayer, objID);
    _registerLinkable(*pLinkable, bSecondLayer, objID);
}

// A linkable object leaves: the linked quests naming it go, and so does
// its place in the registry.
VA(0x004278a6, 0x12a)
void TGameMap::_TImpl::_unregisterLinkable(const TLinkableObject& linkable)
{
    unsigned int numLayers = _m_bTwoLayer ? 2 : 1;
    for (unsigned int layerNum = 0; layerNum < numLayers; layerNum++) {
        const TLayer* pLayer = getPLayer(layerNum);
        for (TLayer::TObjectIDIter iter = pLayer->objectIDBegin(); iter != pLayer->objectIDEnd(); ++iter) {
            const TQuestLocation* pQuestLocation = dynamic_cast<const TQuestLocation*>(pLayer->getPObject(*iter));
            if (pQuestLocation != NULL && pQuestLocation->getPQuest() != NULL) {
                const TLinkedQuest* pLinkedQuest = dynamic_cast<const TLinkedQuest*>(pQuestLocation->getPQuest());
                if (pLinkedQuest != NULL && pLinkedQuest->getLinkID() == linkable.getLinkID())
                    clearQuest(TMapObjectRef(layerNum != 0, *iter));
            }
        }
    }
    map<unsigned int, TMapObjectRef>::iterator iter = _m_paLinkableObjectRef->find(linkable.getLinkID());
    _m_paLinkableObjectRef->erase(iter);
}

VA(0x004279d0, 0x2d)
void TGameMap::_TImpl::_onRemovingLinkable(const TLinkableObject* pLinkable)
{
    _unregisterLinkable(*pLinkable);
    _onRemovingGeneralObject(*pLinkable);
}

// A player's first unit makes the player present: human and computer
// playable as the map's first playable slot, otherwise computer playable
// and on the smallest team.
VA(0x004279fd, 0x11a)
void TGameMap::_TImpl::_onPlayableAdded(const TPlayableObject* pPlayable, bool bSecondLayer, unsigned int objID)
{
    _onGeneralObjectAdded(*pPlayable, bSecondLayer, objID);
    TPlayer owner = pPlayable->getOwner();
    assert(owner >= ePlayerNone && owner < kNumPlayers);
    if (owner != ePlayerNone && _m_apPlayerBookkeeping[owner]->m_numUnits++ == 0) {
        TPlayerInfo& player = (*_m_pProperties->m_paPlayer)[owner];
        assert(!player.getBPresent());
        if (_m_pBookkeeping->m_numPlayableSlots == 0) {
            assert(!_m_pProperties->m_pTeamInfo->getBHasTeams());
            player.setBHumanPlayable(true);
            player.setBComputerPlayable(true);
        } else {
            const TRefCountingPtr<_TProperties>& pConstProperties = _m_pProperties;
            if (pConstProperties->m_pTeamInfo->getBHasTeams()) {
                assert(_m_pBookkeeping->m_numPlayableSlots >= TTeamInfo::s_kMinTeams);
                _m_pProperties->m_pTeamInfo->setPlayerTeam(owner, _pickAvailableTeam());
            }
            player.setBComputerPlayable(true);
        }
        _m_pBookkeeping->m_numPlayableSlots++;
    }
}

// A player's last unit makes the player absent: the first remaining
// computer-playable player becomes human playable if none is, the teams
// close up, and each hero the player could hire is offered elsewhere.
// The has-teams test reads through the const getTeamInfo() accessor and
// each team loop owns its counter (retail steps the counter before its
// strength-reduced offset in the closing-up loop). Residual: retail keeps
// the _TProperties get() of the teamInfo reference out of line (the inline
// solver fits only heavier handle accessors, ~4 more free sites after it,
// or a ~93-tuple lighter caller), the first team loop's counter/offset
// update order and one base+index operand order. Failed probes: the
// pConstProperties alias with scoped counters alone, a static_cast const
// handle, a break-index test instead of bTeamInUse, swapped declarations,
// Loki's reuse of the first loop's counter in the closing-up loop (97.11:
// that loop then takes the first loop's update order), a prefix increment
// or nested ifs in the first loop (unchanged), a non-const team-info
// accessor (86.76). The C2 trace gives the teamInfo get() a 2080/39 = 53
// budget share against cb 49: four more free sites after it would leave it
// a call. Retail's 0x42df99 is TRefCountingPtr<_TProperties>::get(); with
// no masked-exact caller the placements leave it unnamed, which costs the
// four call rows of the get() retail calls. A non-const team-info accessor
// gives exactly retail's nested split (its _TProperties get() starves at 27,
// the TTeamInfo get() expands at 54) but the accessor itself is vetoed 12/9
// and stays a call (86.82). Reference-assignment spellings of the two
// availability set() calls add two sites (share 2108/41 = 51, 97.03).
VA(0x00427b17, 0x3d1)
void TGameMap::_TImpl::_onRemovingPlayable(const TPlayableObject* pPlayable)
{
    TPlayer owner = pPlayable->getOwner();
    assert(owner >= ePlayerNone && owner < kNumPlayers);
    if (owner != ePlayerNone && --_m_apPlayerBookkeeping[owner]->m_numUnits == 0) {
        TPlayerInfo& player = (*_m_pProperties->m_paPlayer)[owner];
        assert(player.getBPresent());
        player = TPlayerInfo();
        if (--_m_pBookkeeping->m_numPlayableSlots != 0) {
            TPlayerInfo* pFirstPlayable = NULL;
            unsigned int i;
            for (i = 0; i < kNumPlayers; i++) {
                if ((*_m_pProperties->m_paPlayer)[i].getBHumanPlayable())
                    break;
                if (pFirstPlayable == NULL && (*_m_pProperties->m_paPlayer)[i].getBComputerPlayable())
                    pFirstPlayable = &(*_m_pProperties->m_paPlayer)[i];
            }
            if (i == kNumPlayers) {
                assert(pFirstPlayable != NULL);
                pFirstPlayable->setBHumanPlayable(true);
            }
        }
        if (getTeamInfo().getBHasTeams()) {
            TTeamInfo& teamInfo = *_m_pProperties->m_pTeamInfo;
            assert(_m_pBookkeeping->m_numPlayableSlots >= teamInfo.getNumTeams());
            if (_m_pBookkeeping->m_numPlayableSlots == TTeamInfo::s_kMinTeams) {
                teamInfo.setBHasTeams(false);
            } else {
                unsigned int team = teamInfo.getPlayerTeam(owner);
                teamInfo.setPlayerTeam(owner, 0);
                bool bTeamInUse = false;
                for (unsigned int otherPlayer = 0; otherPlayer < kNumPlayers; otherPlayer++) {
                    if ((*_m_pProperties->m_paPlayer)[otherPlayer].getBPresent()
                        && teamInfo.getPlayerTeam(TPlayer(otherPlayer)) == team) {
                        bTeamInUse = true;
                        break;
                    }
                }
                if (!bTeamInUse) {
                    if (teamInfo.getNumTeams() == TTeamInfo::s_kMinTeams) {
                        teamInfo.setBHasTeams(false);
                    } else {
                        for (unsigned int otherPlayer = 0; otherPlayer < kNumPlayers; otherPlayer++) {
                            if ((*_m_pProperties->m_paPlayer)[otherPlayer].getBPresent()) {
                                unsigned int otherTeam = teamInfo.getPlayerTeam(TPlayer(otherPlayer));
                                if (otherTeam > team)
                                    teamInfo.setPlayerTeam(TPlayer(otherPlayer), otherTeam - 1);
                            }
                        }
                        teamInfo.setNumTeams(teamInfo.getNumTeams() - 1);
                    }
                } else if (_m_pBookkeeping->m_numPlayableSlots == teamInfo.getNumTeams()) {
                    unsigned int lastTeam = teamInfo.getNumTeams() - 1;
                    for (unsigned int player = 0;; player++) {
                        assert(player < kNumPlayers);
                        if ((*_m_pProperties->m_paPlayer)[player].getBPresent()
                            && teamInfo.getPlayerTeam(TPlayer(player)) == lastTeam) {
                            teamInfo.setPlayerTeam(TPlayer(player), 0);
                            break;
                        }
                    }
                    teamInfo.setNumTeams(lastTeam);
                }
            }
        }
        for (THeroID heroID = THeroID(0); heroID < kNumHeroes; heroID = THeroID(heroID + 1)) {
            TPlayerMask availability = getHeroPrototype(heroID).getAvailability();
            unsigned int availableTo = owner;
            if (availability[owner]) {
                TPlayerMask presentPlayers;
                for (int otherPlayer = 0; otherPlayer < kNumPlayers; otherPlayer++)
                    if (otherPlayer != owner)
                        presentPlayers.set(otherPlayer, isPlayerPresent(TPlayer(otherPlayer)));
                if (!presentPlayers.any())
                    continue;
                if (!(availability & presentPlayers).none())
                    continue;
                for (availableTo = 0; !presentPlayers[availableTo]; availableTo++)
                    ;
            }
            availability.set(availableTo, true);
            (*_m_pProperties->m_aHeroPrototype)[heroID].setAvailability(availability);
        }
    }
    _onRemovingGeneralObject(*pPlayable);
}

// A town counts toward the map's towns and, when owned, its player's
// towns of its faction (or random ones).
VA(0x00427f0e, 0xb0)
void TGameMap::_TImpl::_onTownAdded(const TTown* pTown, bool bSecondLayer, unsigned int objID)
{
    assert(objID != TLayer::s_kInvalidObjID);
    assert(&getLayer(bSecondLayer).getObject(objID) == pTown);
    assert(static_cast<const _TPBookkeeping&>(_m_pBookkeeping)->m_numTowns < s_kMaxTownsOnMap);
    _registerLinkable(*pTown, bSecondLayer, objID);
    _onPlayableAdded(pTown, bSecondLayer, objID);
    _m_pBookkeeping->m_numTowns++;
    if (pTown->getOwner() != ePlayerNone) {
        _TPlayerBookkeeping& playerBookkeeping = *_m_apPlayerBookkeeping[pTown->getOwner()];
        playerBookkeeping.m_townRefs.insert(TMapObjectRef(bSecondLayer, objID));
        if (pTown->getType() == TOWN)
            playerBookkeeping.m_aNumTownsOfType[pTown->getTownType()]++;
        else
            playerBookkeeping.m_numRandomTowns++;
    }
}

// A random town's dwellings lose their link to it; its player loses it
// as a main town.
VA(0x00427fbe, 0x1dd)
void TGameMap::_TImpl::_onRemovingTown(const TTown* pTown)
{
    TMapObjectRef townRef = getLinkableObjectRef(pTown->getLinkID());
    if (pTown->getType() == RANDOM_TOWN) {
        unsigned int numLayers = _m_bTwoLayer ? 2 : 1;
        for (unsigned int layerNum = 0; layerNum < numLayers; layerNum++) {
            TLayer* pLayer = getPLayer(layerNum);
            for (TLayer::TObjectIDIter iter = pLayer->objectIDBegin(); iter != pLayer->objectIDEnd(); ++iter) {
                TAbstractRandomlyAlignedGenerator* pGenerator =
                    dynamic_cast<TAbstractRandomlyAlignedGenerator*>(pLayer->getPObject(*iter));
                if (pGenerator != NULL && pGenerator->getTownLinkID() == pTown->getLinkID())
                    pGenerator->setTownLinkID(TLinkableObject::s_kNoLinkID);
            }
        }
    }
    if (pTown->getOwner() != ePlayerNone) {
        _TPlayerBookkeeping& playerBookkeeping = *_m_apPlayerBookkeeping[pTown->getOwner()];
        if (pTown->getType() == TOWN)
            playerBookkeeping.m_aNumTownsOfType[pTown->getTownType()]--;
        else
            playerBookkeeping.m_numRandomTowns--;
        const TRefCountingPtr<_TProperties>& pConstProperties = _m_pProperties;
        const TPlayerInfo& constPlayer = (*pConstProperties->m_paPlayer)[pTown->getOwner()];
        if (constPlayer.getBHasMainTown() && constPlayer.getMainTownRef() == townRef)
            (*_m_pProperties->m_paPlayer)[pTown->getOwner()].clearMainTown();
        playerBookkeeping.m_townRefs.erase(townRef);
    }
    _m_pBookkeeping->m_numTowns--;
    _onRemovingPlayable(pTown);
    _unregisterLinkable(*pTown);
}

// Heroes and placeholders count toward the map's heroes and their
// player's.
VA(0x0042819b, 0x65)
void TGameMap::_TImpl::_onBasicHeroAdded(const TBasicHero* pHero, bool bSecondLayer, unsigned int objID)
{
    _onPlayableAdded(pHero, bSecondLayer, objID);
    _m_pBookkeeping->m_numHeroes++;
    if (pHero->getOwner() != ePlayerNone) {
        _TPlayerBookkeeping& playerBookkeeping = *_m_apPlayerBookkeeping[pHero->getOwner()];
        playerBookkeeping.m_numHeroes++;
    }
}

VA(0x00428200, 0x5d)
void TGameMap::_TImpl::_onRemovingBasicHero(const TBasicHero* pHero)
{
    if (pHero->getOwner() != ePlayerNone) {
        _TPlayerBookkeeping& playerBookkeeping = *_m_apPlayerBookkeeping[pHero->getOwner()];
        playerBookkeeping.m_numHeroes--;
    }
    _m_pBookkeeping->m_numHeroes--;
    _onRemovingPlayable(pHero);
}

// A placeholder names its hero, which is then on the map, or only a power
// rank.
VA(0x0042825d, 0xf1)
void TGameMap::_TImpl::_onHeroPlaceholderAdded(const THeroPlaceholder* pPlaceholder, bool bSecondLayer,
                                               unsigned int objID)
{
    _onBasicHeroAdded(pPlaceholder, bSecondLayer, objID);
    if (pPlaceholder->getHeroID() != eHeroNone) {
        THeroID heroID = pPlaceholder->getHeroID();
        THeroClass heroClass = THero::s_akTraits[heroID].m_class;
        _m_pBookkeeping->m_heroesOnMap.set(heroID, true);
        _m_apPlayerBookkeeping[pPlaceholder->getOwner()]->m_paHeroPlaceholderID->insert(heroID);
        _m_apPlayerBookkeeping[pPlaceholder->getOwner()]
            ->m_aNumHeroesOfType[THero::s_akClassTraits[heroClass].m_townType]++;
    } else {
        _m_apPlayerBookkeeping[pPlaceholder->getOwner()]->m_numHeroPlaceholders++;
    }
}

VA(0x0042834e, 0xeb)
void TGameMap::_TImpl::_onRemovingHeroPlaceholder(const THeroPlaceholder* pPlaceholder)
{
    if (pPlaceholder->getHeroID() != eHeroNone) {
        THeroID heroID = pPlaceholder->getHeroID();
        THeroClass heroClass = THero::s_akTraits[heroID].m_class;
        _m_apPlayerBookkeeping[pPlaceholder->getOwner()]
            ->m_aNumHeroesOfType[THero::s_akClassTraits[heroClass].m_townType]--;
        _m_apPlayerBookkeeping[pPlaceholder->getOwner()]->m_paHeroPlaceholderID->erase(heroID);
        _m_pBookkeeping->m_heroesOnMap.set(heroID, false);
    } else {
        _m_apPlayerBookkeeping[pPlaceholder->getOwner()]->m_numHeroPlaceholders--;
    }
    _onRemovingBasicHero(pPlaceholder);
}

VA(0x00428439, 0x51)
void TGameMap::_TImpl::_onRandomHeroAdded(const TRandomHero* pHero, bool bSecondLayer, unsigned int objID)
{
    _registerLinkable(*pHero, bSecondLayer, objID);
    _onBasicHeroAdded(pHero, bSecondLayer, objID);
    _m_apPlayerBookkeeping[pHero->getOwner()]->m_numRandomHeroes++;
}

VA(0x0042848a, 0x46)
void TGameMap::_TImpl::_onRemovingRandomHero(const TRandomHero* pHero)
{
    _m_apPlayerBookkeeping[pHero->getOwner()]->m_numRandomHeroes--;
    _onRemovingBasicHero(pHero);
    _unregisterLinkable(*pHero);
}

// A specific hero is on the map once, where the map keeps it by its id.
// A named TMapObjectRef leaves the residual unchanged; make_pair lowers the
// match. Keep the value_type call.
// Loki's class-traits accessor is preserved. Reading the owner once gives
// retail's branch structure and call sequence (78.50 -> 82.05). Residual:
// retail retains _registerLinkable; the C2 trace refuses its nested map
// insert (budget 1000 / 18 sites against cb 64), so the copy survives the
// veto. The solver fits only a root cb of 614+ or a lighter insert.
// Equivalently retail's nested insert needs (1000 - 75) / remain >= 64, at
// most 14 root sites after _registerLinkable where this body has 17. A
// _TPlayerBookkeeping reference for the owner block (as _onTownAdded
// spells it) removes two and scores 74.79.
VA(0x004284d0, 0x130)
void TGameMap::_TImpl::_onIdentifiedHeroAdded(const TIdentifiedHero* pHero, bool bSecondLayer, unsigned int objID)
{
    _registerLinkable(*pHero, bSecondLayer, objID);
    _onBasicHeroAdded(pHero, bSecondLayer, objID);
    THeroID heroID = pHero->getHeroID();
    _m_pBookkeeping->m_paHeroRef->insert(map<THeroID, TMapObjectRef>::value_type(heroID,
                                                                                 TMapObjectRef(bSecondLayer, objID)));
    _m_pBookkeeping->m_heroesOnMap.set(heroID, true);
    TPlayer owner = pHero->getOwner();
    if (owner != ePlayerNone) {
        _m_apPlayerBookkeeping[owner]->m_paHeroID->insert(heroID);
        _m_apPlayerBookkeeping[owner]->m_aNumHeroesOfType[pHero->getClassTraits().m_townType]++;
    }
}

VA(0x00428600, 0x10d)
void TGameMap::_TImpl::_onRemovingIdentifiedHero(const TIdentifiedHero* pHero)
{
    THeroID heroID = pHero->getHeroID();
    if (pHero->getOwner() != ePlayerNone) {
        _m_apPlayerBookkeeping[pHero->getOwner()]
            ->m_aNumHeroesOfType[pHero->getClassTraits().m_townType]--;
        _m_apPlayerBookkeeping[pHero->getOwner()]->m_paHeroID->erase(heroID);
    }
    _m_pBookkeeping->m_heroesOnMap.set(heroID, false);
    _m_pBookkeeping->m_paHeroRef->erase(heroID);
    _onRemovingBasicHero(pHero);
    _unregisterLinkable(*pHero);
}

VA(0x0042870d, 0x42)
void TGameMap::_TImpl::_onHolyGrailAdded(const THolyGrail* pHolyGrail, bool bSecondLayer, unsigned int objID)
{
    _onGeneralObjectAdded(*pHolyGrail, bSecondLayer, objID);
    _m_pBookkeeping->m_bGrailPlaced = true;
}

VA(0x0042874f, 0x39)
void TGameMap::_TImpl::_onRemovingHolyGrail(const THolyGrail* pHolyGrail)
{
    _m_pBookkeeping->m_bGrailPlaced = false;
    _onRemovingGeneralObject(*pHolyGrail);
}

VA(0x00428788, 0x8f)
void TGameMap::_TImpl::_onObjectAdded(const TGameObject& obj, bool bSecondLayer, unsigned int objID,
                                      TObjectTypesFromTown*)
{
    const TTown* pTown = dynamic_cast<const TTown*>(&obj);
    if (pTown != NULL) {
        _onTownAdded(pTown, bSecondLayer, objID);
        if (pTown->getPVisitingHero() != NULL) {
            const TNonRandomHero* pNonRandomHero = dynamic_cast<const TNonRandomHero*>(pTown->getPVisitingHero());
            if (pNonRandomHero != NULL)
                _onIdentifiedHeroAdded(pNonRandomHero, bSecondLayer, objID);
            else
                _onRandomHeroAdded(static_cast<const TRandomHero*>(pTown->getPVisitingHero()), bSecondLayer, objID);
        }
    } else {
        _onObjectAdded(obj, bSecondLayer, objID, static_cast<TObjectTypesAfterTown*>(NULL));
    }
}

VA(0x00428817, 0x7b)
void TGameMap::_TImpl::_onRemovingObject(const TGameObject& obj, TObjectTypesFromTown*)
{
    const TTown* pTown = dynamic_cast<const TTown*>(&obj);
    if (pTown != NULL) {
        if (pTown->getPVisitingHero() != NULL) {
            const TNonRandomHero* pNonRandomHero = dynamic_cast<const TNonRandomHero*>(pTown->getPVisitingHero());
            if (pNonRandomHero != NULL)
                _onRemovingIdentifiedHero(pNonRandomHero);
            else
                _onRemovingRandomHero(static_cast<const TRandomHero*>(pTown->getPVisitingHero()));
        }
        _onRemovingTown(pTown);
    } else {
        _onRemovingObject(obj, static_cast<TObjectTypesAfterTown*>(NULL));
    }
}

// Each hero the map customizes, member by member where it differs from the
// game's definition (_readHeroSettings reads it back).
// Retail retains bitset<70>::operator!=; VC6 expands that wrapper into
// operator== and the inverse branch. Named spell references/flags, explicit
// member syntax and byte-valued flag writes did not recover the retained call.
// The trace: operator!= (cb 30) is free; retail's veto needs its nested
// operator== (cb 75) expanded, i.e. budget / sites >= 75 at that site. This
// form gives 593 / 10; named spell and primary-skill references for the
// writes reach 593 / 8 = 74, one short (82.83%).
VA(0x00428892, 0x237)
void TGameMap::_TImpl::_writeHeroSettings(TRawOStream* pOStream, int version) const
{
    for (int heroID = 0; heroID < kNumHeroes; heroID++) {
        const THeroPrototype& prototype = (*_m_pProperties->m_aHeroPrototype)[heroID];
        const THeroPrototype& gamePrototype = THero::s_akTraits[heroID].m_prototype;
        bool bCustomized = !(prototype == gamePrototype);
        *pOStream << static_cast<signed char>(bCustomized);
        if (bCustomized) {
            if (prototype.getExperience() != gamePrototype.getExperience()) {
                *pOStream << true;
                *pOStream << prototype.getExperience();
            } else {
                *pOStream << false;
            }
            if (prototype.getSecondarySkills() != gamePrototype.getSecondarySkills()) {
                *pOStream << true;
                prototype.getSecondarySkills().write(pOStream, version);
            } else {
                *pOStream << false;
            }
            if (prototype.getArtifacts() != gamePrototype.getArtifacts()) {
                *pOStream << true;
                prototype.getArtifacts().write(pOStream, version);
            } else {
                *pOStream << false;
            }
            if (prototype.getBiography() != gamePrototype.getBiography()) {
                *pOStream << true;
                *pOStream << prototype.getBiography();
            } else {
                *pOStream << false;
            }
            int sex = prototype.getSex();
            if (sex == gamePrototype.getSex())
                sex = -1;
            *pOStream << static_cast<signed char>(sex);
            if (prototype.getSpells() != gamePrototype.getSpells()) {
                *pOStream << true;
                prototype.getSpells().write(pOStream, version);
            } else {
                *pOStream << false;
            }
            const THeroPrototype::TPrimarySkills& primarySkills = prototype.getPrimarySkills();
            const THeroPrototype::TPrimarySkills& gamePrimarySkills = gamePrototype.getPrimarySkills();
            if (!(primarySkills == gamePrimarySkills)) {
                *pOStream << true;
                prototype.getPrimarySkills().write(pOStream, version);
            } else {
                *pOStream << false;
            }
        }
    }
}

// Whether the game can play the map: someone plays it, enough heroes are
// enabled to fill the taverns and towns, and some artifact is left for the
// random ones once the special artifacts and those that quests or the
// victory condition ask for are set aside.
VA(0x00428b34, 0x211)
bool TGameMap::_TImpl::_isPlayable() const
{
    if (_m_pBookkeeping->m_numPlayableSlots == 0)
        return false;
    unsigned int numAvailableHeroes = (~_m_pProperties->m_disabledHeroes).count();
    if (numAvailableHeroes < _m_pBookkeeping->m_numTowns + _m_pBookkeeping->m_numPlayableSlots * 10)
        return false;
    bitset<kNumArtifacts> availableArtifacts = ~_m_pProperties->m_disabledArtifacts;
    for (int artifact = 0; artifact < kNumArtifacts; artifact++)
        if (akArtifactTraits[artifact].m_class & ArtifactClassSpecial)
            availableArtifacts.set(artifact, false);
    unsigned int numLayers = _m_bTwoLayer ? 2 : 1;
    for (unsigned int layerNum = 0; layerNum < numLayers; layerNum++) {
        const TLayer* pLayer = getPLayer(layerNum);
        for (TLayer::TObjectIDIter iter = pLayer->objectIDBegin(); iter != pLayer->objectIDEnd(); ++iter) {
            const TQuestLocation* pQuestLocation = dynamic_cast<const TQuestLocation*>(pLayer->getPObject(*iter));
            if (pQuestLocation != NULL && pQuestLocation->getPQuest() != NULL
                && dynamic_cast<const TQuestBringArtifacts*>(pQuestLocation->getPQuest()) != NULL) {
                const multiset<TArtifact>& artifacts =
                    static_cast<const TQuestBringArtifacts*>(pQuestLocation->getPQuest())->getArtifacts();
                for (multiset<TArtifact>::const_iterator pArtifact = artifacts.begin(); pArtifact != artifacts.end();
                     ++pArtifact)
                    availableArtifacts[*pArtifact] = false;
            }
        }
    }
    const TVictoryCondition* pVictoryCondition = _m_pProperties->m_pVictoryCondition.get();
    if (pVictoryCondition != NULL) {
        if (dynamic_cast<const TVCAquireArtifact*>(pVictoryCondition) != NULL)
            availableArtifacts[static_cast<const TVCAquireArtifact*>(pVictoryCondition)->getArtifact()] = false;
        else if (dynamic_cast<const TVCTransportArtifact*>(pVictoryCondition) != NULL)
            availableArtifacts[static_cast<const TVCTransportArtifact*>(pVictoryCondition)->getArtifact()] = false;
    }
    return availableArtifacts.any();
}

// Whether any cell the object covers lies on the map; the object's
// location is its bottom right cell.
VA(0x00428d45, 0xa9)
bool TGameMap::_TImpl::_isOnMap(const TGameObject& obj, unsigned int x, unsigned int y) const
{
    if (x + 1 >= obj.getWidth() && x + 1 - obj.getWidth() >= getWidth())
        return false;
    if (y + 1 >= obj.getHeight() && y + 1 - obj.getHeight() >= getHeight())
        return false;
    for (unsigned int j = 0; j < obj.getHeight(); j++) {
        if (y - j < getHeight()) {
            for (unsigned int i = 0; i < obj.getWidth(); i++) {
                if (x - i < getWidth() && obj.getBCellPlaced(i, j))
                    return true;
            }
        }
    }
    return false;
}

// A hero the map's version has, not yet on the map and not disabled.
VA(0x00428dee, 0x98)
bool TGameMap::_TImpl::_isHeroAvailable(THeroID heroID) const
{
    return THero::s_akTraits[heroID].m_gameVersions.test(_m_version) && !_m_pBookkeeping->m_heroesOnMap.test(heroID)
           && !_m_pProperties->m_disabledHeroes.test(heroID);
}

// A random available hero of the class, a special one only when no other
// is left; none (-1) when the class has none. Const bitset subscripts and
// postfix iterator advancement preserve retail's retained tests in the first
// scan and its expanded hero masks in the fallback scan.
VA(0x00428e86, 0x1ec)
THeroID TGameMap::_TImpl::_pickRandomHero(THeroClass heroClass) const
{
    const THero::TClassTraits& classTraits = THero::s_akClassTraits[heroClass];
    vector<THeroID> candidates;
    candidates.reserve(classTraits.m_heroes.size());
    set<THeroID>::const_iterator pHeroID;
    for (pHeroID = classTraits.m_heroes.begin(); pHeroID != classTraits.m_heroes.end(); pHeroID++) {
        const THero::TTraits& traits = THero::s_akTraits[*pHeroID];
        if (traits.m_gameVersions[_m_version] && !traits.m_bSpecial
            && !_m_pBookkeeping->m_heroesOnMap[*pHeroID] && !_m_pProperties->m_disabledHeroes[*pHeroID])
            candidates.push_back(*pHeroID);
    }
    if (candidates.empty()) {
        for (pHeroID = classTraits.m_heroes.begin(); pHeroID != classTraits.m_heroes.end(); pHeroID++) {
            const THero::TTraits& traits = THero::s_akTraits[*pHeroID];
            if (traits.m_gameVersions[_m_version] && traits.m_bSpecial
                && !_m_pBookkeeping->m_heroesOnMap[*pHeroID] && !_m_pProperties->m_disabledHeroes[*pHeroID])
                candidates.push_back(*pHeroID);
        }
    }
    THeroID result;
    if (candidates.size() == 0)
        result = eHeroNone;
    else
        result = candidates[rand() % candidates.size()];
    return result;
}

// The smallest team.
VA(0x00429072, 0x89)
unsigned int TGameMap::_TImpl::_pickAvailableTeam() const
{
    const TTeamInfo& teamInfo = *_m_pProperties->m_pTeamInfo;
    assert(teamInfo.getBHasTeams());
    unsigned int aTeamSize[TTeamInfo::s_kMaxTeams];
    fill_n(aTeamSize, teamInfo.getNumTeams(), 0U);
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        if ((*_m_pProperties->m_paPlayer)[player].getBPresent()) {
            unsigned int team = teamInfo.getPlayerTeam(TPlayer(player));
            if (team < teamInfo.getNumTeams())
                aTeamSize[team]++;
        }
    }
    unsigned int result = 0;
    for (unsigned int team = 1; team < teamInfo.getNumTeams(); team++)
        if (aTeamSize[team] < aTeamSize[result])
            result = team;
    return result;
}

// A pasted or read object's link id must not repeat one on the map.
VA(0x004290fb, 0x3c)
void TGameMap::_TImpl::_makeLinkIDUnique(TLinkableObject& linkable) const
{
    while (_m_paLinkableObjectRef->find(linkable.getLinkID()) != _m_paLinkableObjectRef->end())
        linkable.assignNewLinkID();
}

VA(0x00429137, 0x5f)
const TLinkableObject* TGameMap::_TImpl::_findLinkableObject(unsigned int linkID) const
{
    map<unsigned int, TMapObjectRef>::const_iterator pObjRef = _m_paLinkableObjectRef->find(linkID);
    if (pObjRef != _m_paLinkableObjectRef->end()) {
        const TLayer& layer = getLayer(pObjRef->second.getBSecondLayer());
        return dynamic_cast<const TLinkableObject*>(&layer.getObject(pObjRef->second.getObjectID()));
    }
    return NULL;
}

// Whether a link id names a random town.
VA(0x00429196, 0x86)
bool TGameMap::_TImpl::_isRandomTownLink(unsigned int linkID) const
{
    map<unsigned int, TMapObjectRef>::const_iterator pObjRef = _m_paLinkableObjectRef->find(linkID);
    if (pObjRef != _m_paLinkableObjectRef->end()) {
        const TLayer& layer = getLayer(pObjRef->second.getBSecondLayer());
        const TLinkableObject* pLinkable = dynamic_cast<const TLinkableObject*>(
            &layer.getObject(pObjRef->second.getObjectID()));
        const TTown* pTown = dynamic_cast<const TTown*>(pLinkable);
        if (pTown != NULL && pTown->getType() == RANDOM_TOWN)
            return true;
    }
    return false;
}

// Loki h3maped's _write (the map writer's object location) with the
// Windows TMapLoc as its output: Loki's object local and asserts, and its
// three numeric_limits max() calls for no object (parenthesized against
// the MFC max macro). Those three inline calls follow the object lookup,
// so its share of the budget leaves _TObjectLink::getPObject a call and
// the /O1 size veto keeps TLayer::getPObject out of line, as retail does.
// Failed probes: -1 literals with or without the object local and asserts
// (95.88), per-coordinate subtraction through a trigger reference (84.73)
// or repeated getObjectLoc calls (33.78).
VA(0x0042921c, 0x70)
void TGameMap::_TImpl::_getObjectLoc(const TMapObjectRef& objRef, TMapLoc* pLoc) const
{
    assert(!objRef.getBSecondLayer() || _m_bTwoLayer);
    if (objRef.getObjectID() != TLayer::s_kInvalidObjID) {
        const TLayer& layer = getLayer(objRef.getBSecondLayer());
        const TGameObject& obj = layer.getObject(objRef.getObjectID());
        assert(obj.hasTrigger());
        TTilePoint loc = layer.getObjectLoc(objRef.getObjectID()) - obj.getTriggerLoc();
        pLoc->m_x = loc.x();
        pLoc->m_y = loc.y();
        pLoc->m_layer = objRef.getBSecondLayer() ? 1 : 0;
    } else {
        pLoc->m_x = (std::numeric_limits<unsigned int>::max)();
        pLoc->m_y = (std::numeric_limits<unsigned int>::max)();
        pLoc->m_layer = (std::numeric_limits<unsigned int>::max)();
    }
}

// The object a condition record's location names, as the reading maps
// find it: none for no location.
VA(0x0042928c, 0x75)
TMapObjectRef TGameMap::_TImpl::_findObject(const TMapLoc& loc, bool (*pfnPredicate)(const TGameObject&)) const
{
    if (loc.m_x == -1)
        return TMapObjectRef();
    const TLayer& layer = _m_aLayer[loc.m_layer];
    TMapLayerObjectID objID = layer._findObject(TTilePoint(loc.m_x, loc.m_y), pfnPredicate);
    if (objID == TLayer::s_kInvalidObjID)
        return TMapObjectRef();
    return TMapObjectRef(loc.m_layer != 0, objID);
}

// The victory condition a map's record describes.
VA(0x00429301, 0x30d)
auto_ptr<TVictoryCondition> TGameMap::_TImpl::_reconstructVictoryCondition(const TVictoryConditionData& vcData) const
{
    if (vcData.m_type == eVCNone)
        return auto_ptr<TVictoryCondition>();
    TVictoryCondition* pResult;
    switch (vcData.m_type) {
    case eVCAquireArtifact:
        pResult = new TVCAquireArtifact(vcData.m_bAppliesToComputer, vcData.m_aquireArtifact.m_artifact);
        break;
    case eVCAccumulateCreature:
        pResult = new TVCAccumulateCreature(vcData.m_bAllowNormalVictory, vcData.m_bAppliesToComputer,
                                            vcData.m_accumulateCreature.m_creatureType,
                                            vcData.m_accumulateCreature.m_quantity);
        break;
    case eVCAccumulateResource:
        pResult = new TVCAccumulateResource(vcData.m_bAllowNormalVictory, vcData.m_bAppliesToComputer,
                                            vcData.m_accumulateResource.m_resourceType,
                                            vcData.m_accumulateResource.m_quantity);
        break;
    case eVCUpgradeTown: {
        TMapObjectRef townRef = _findObject(vcData.m_upgradeTown.m_townLoc, isTown);
        pResult = new TVCUpgradeTown(vcData.m_bAllowNormalVictory, townRef,
                                     TVCUpgradeTown::THallLevel(vcData.m_upgradeTown.m_hallLevel),
                                     TVCUpgradeTown::TCastleLevel(vcData.m_upgradeTown.m_castleLevel));
        break;
    }
    case eVCBuildHolyGrailStruct: {
        TMapObjectRef townRef = _findObject(vcData.m_buildHolyGrailStruct.m_townLoc, isTown);
        pResult = new TVCBuildHolyGrailStruct(townRef);
        break;
    }
    case eVCDefeatHero: {
        TMapObjectRef heroRef = _findObject(vcData.m_defeatHero.m_heroLoc, isHeroOrTown);
        pResult = new TVCDefeatHero(heroRef);
        break;
    }
    case eVCCaptureTown: {
        TMapObjectRef townRef = _findObject(vcData.m_captureTown.m_townLoc, isTown);
        pResult = new TVCCaptureTown(vcData.m_bAllowNormalVictory, vcData.m_bAppliesToComputer, townRef);
        break;
    }
    case eVCDefeatMonster: {
        TMapObjectRef monsterRef = _findObject(vcData.m_defeatMonster.m_monsterLoc, isMonster);
        pResult = new TVCDefeatMonster(vcData.m_bAllowNormalVictory, monsterRef);
        break;
    }
    case eVCFlagAllCreatureGenerators:
        pResult = new TVCFlagAllCreatureGenerators(vcData.m_bAllowNormalVictory, vcData.m_bAppliesToComputer);
        break;
    case eVCFlagAllMines:
        pResult = new TVCFlagAllMines(vcData.m_bAllowNormalVictory, vcData.m_bAppliesToComputer);
        break;
    case eVCTransportArtifact: {
        TMapObjectRef townRef = _findObject(vcData.m_transportArtifact.m_townLoc, isTown);
        pResult = new TVCTransportArtifact(vcData.m_bAppliesToComputer, vcData.m_transportArtifact.m_artifact,
                                           townRef);
        break;
    }
    }
    if (pResult == NULL)
        throw TAllocationFailure();
    return auto_ptr<TVictoryCondition>(pResult);
}

// The loss condition a map's record describes.
VA(0x00429708, 0xee)
auto_ptr<TLossCondition> TGameMap::_TImpl::_reconstructLossCondition(const TLossConditionData& lcData) const
{
    if (lcData.m_type == eLCNone)
        return auto_ptr<TLossCondition>();
    TLossCondition* pResult;
    switch (lcData.m_type) {
    case eLCLoseTown: {
        TMapObjectRef townRef = _findObject(lcData.m_loseTown.m_townLoc, isTown);
        pResult = new TLCLoseTown(townRef);
        break;
    }
    case eLCLoseHero: {
        TMapObjectRef heroRef = _findObject(lcData.m_loseHero.m_heroLoc, isHeroOrTown);
        pResult = new TLCLoseHero(heroRef);
        break;
    }
    case eLCTimeExpires:
        pResult = new TLCTimeExpires(lcData.m_timeExpires.m_numDays);
        break;
    }
    if (pResult == NULL)
        throw TAllocationFailure();
    return auto_ptr<TLossCondition>(pResult);
}

// The non-random hero a player starts with: one it owns on the map, or
// visiting one of its towns.
VA(0x00429854, 0x112)
const TNonRandomHero* TGameMap::_TImpl::_findPlayersNonRandomHero(TPlayer player) const
{
    assert(player >= 0 && player < kNumPlayers);
    unsigned int numLayers = _m_bTwoLayer ? 2 : 1;
    for (unsigned int layerNum = 0; layerNum < numLayers; layerNum++) {
        const TLayer* pLayer = getPLayer(layerNum);
        for (TLayer::TObjectIDIter iter = pLayer->objectIDBegin(); iter != pLayer->objectIDEnd(); ++iter) {
            const TPlayableObject* pPlayable = dynamic_cast<const TPlayableObject*>(pLayer->getPObject(*iter));
            if (pPlayable != NULL && pPlayable->getOwner() == player) {
                const TNonRandomHero* pHero = dynamic_cast<const TNonRandomHero*>(pPlayable);
                if (pHero != NULL)
                    return pHero;
                const TTown* pTown = dynamic_cast<const TTown*>(pPlayable);
                if (pTown != NULL && pTown->getPVisitingHero() != NULL) {
                    pHero = dynamic_cast<const TNonRandomHero*>(pTown->getPVisitingHero());
                    if (pHero != NULL)
                        return pHero;
                }
            }
        }
    }
    return NULL;
}

// A specific hero on the map: standing there or visiting a town.
VA(0x00429966, 0x77)
const TIdentifiedHero* TGameMap::_TImpl::_findHero(THeroID heroID) const
{
    TMapObjectRef heroRef = _m_pBookkeeping->m_paHeroRef->find(heroID)->second;
    const TGameObject* pObj = getLayer(heroRef.getBSecondLayer()).getPObject(heroRef.getObjectID());
    const TIdentifiedHero* pHero = dynamic_cast<const TIdentifiedHero*>(pObj);
    if (pHero == NULL)
        pHero = static_cast<const TIdentifiedHero*>(dynamic_cast<const TTown*>(pObj)->getPVisitingHero());
    return pHero;
}

VA(0x004299dd, 0xc)
unsigned int TGameMap::getDimension(TSize size)
{
    return _TImpl::_s_akDimension[size];
}

VA(0x004299e9, 0xa)
void TGameMap::setObjectFactory(const TObjectFactory* pObjectFactory)
{
    _TImpl::_s_pObjectFactory = pObjectFactory;
}

VA(0x004299f3, 0x10)
void TGameMap::streamObject(streambuf* pStreamBuf, const TGameObject& obj)
{
    _TImpl::streamObject(pStreamBuf, obj);
}

VA(0x00429a03, 0xf)
TGameMap::TGameMap(const TGameMap& other) : _m_pImpl(other._m_pImpl)
{
}

VA(0x00429a12, 0x4e)
TGameMap::TGameMap(TClient* pClient, EGameVersion version, TSize size, bool bTwoLayer)
    : _m_pImpl(_TImpl(pClient, version, size, bTwoLayer))
{
}

VA(0x00429a60, 0x4e)
TGameMap::TGameMap(TClient* pClient, EGameVersion version, streambuf* pStreamBuf, int fileVersion)
    : _m_pImpl(_TImpl(pClient, version, pStreamBuf, fileVersion))
{
}

VA(0x00429aae, 0x5)
TGameMap::~TGameMap()
{
}

VA(0x00429ab3, 0x12)
TGameMap& TGameMap::operator=(const TGameMap& other)
{
    _m_pImpl = other._m_pImpl;
    return *this;
}

VA(0x00429ac5, 0x21)
void TGameMap::importText(istream* pIStream)
{
    _m_pImpl->importText(pIStream);
}

VA(0x00429ae6, 0x1f)
TGameMap::TLayer* TGameMap::getPLayer(unsigned int num)
{
    return _m_pImpl->getPLayer(num);
}

VA(0x00429b05, 0x21)
void TGameMap::setName(const string& newName)
{
    _m_pImpl->setName(newName);
}

VA(0x00429b26, 0x21)
void TGameMap::setDesc(const string& newDesc)
{
    _m_pImpl->setDesc(newDesc);
}

VA(0x00429b47, 0x2f)
void TGameMap::setDifficulty(TDifficulty newDifficulty)
{
    _m_pImpl->setDifficulty(newDifficulty);
}

VA(0x00429b76, 0x2f)
void TGameMap::setMaxHeroLevel(unsigned int newMaxHeroLevel)
{
    _m_pImpl->setMaxHeroLevel(newMaxHeroLevel);
}

VA(0x00429ba5, 0x21)
void TGameMap::setPlayers(const TArray<TPlayerInfo, kNumPlayers>& newPlayers)
{
    _m_pImpl->setPlayers(newPlayers);
}

VA(0x00429bc6, 0x21)
void TGameMap::setTeamInfo(const TTeamInfo& newTeamInfo)
{
    _m_pImpl->setTeamInfo(newTeamInfo);
}

VA(0x00429be7, 0x21)
void TGameMap::setRumors(const vector<TRumor>& newRumors)
{
    _m_pImpl->setRumors(newRumors);
}

VA(0x00429c08, 0x21)
void TGameMap::setTimedEvents(const vector<TTimedEvent>& newTimedEvents)
{
    _m_pImpl->setTimedEvents(newTimedEvents);
}

VA(0x00429c29, 0x54)
void TGameMap::setVictoryCondition(auto_ptr<TVictoryCondition> pNewVictoryCondition)
{
    _m_pImpl->setVictoryCondition(pNewVictoryCondition);
}

VA(0x00429c7d, 0x54)
void TGameMap::setLossCondition(auto_ptr<TLossCondition> pNewLossCondition)
{
    _m_pImpl->setLossCondition(pNewLossCondition);
}

VA(0x00429cd1, 0x36)
void TGameMap::setDisabledHeroes(const bitset<kNumHeroes>& newMask)
{
    _m_pImpl->setDisabledHeroes(newMask);
}

VA(0x00429d07, 0x36)
void TGameMap::setDisabledArtifacts(const bitset<kNumArtifacts>& newMask)
{
    _m_pImpl->setDisabledArtifacts(newMask);
}

VA(0x00429d3d, 0x34)
void TGameMap::setDisabledSpells(const bitset<kNumSpells>& newMask)
{
    _m_pImpl->setDisabledSpells(newMask);
}

VA(0x00429d71, 0x31)
void TGameMap::setDisabledSkills(const bitset<kNumSecSkills>& newMask)
{
    _m_pImpl->setDisabledSkills(newMask);
}

VA(0x00429da2, 0x25)
void TGameMap::setHeroPrototype(THeroID heroID, const THeroPrototype& newPrototype)
{
    _m_pImpl->setHeroPrototype(heroID, newPrototype);
}

VA(0x00429dc7, 0x5b)
TMapLayerObjectID TGameMap::placeObject(bool bSecondLayer, auto_ptr<TGameObject> pObj, const TTilePoint& loc,
                                        TTileExtent* pUpdatedExtent)
{
    return _m_pImpl->placeObject(bSecondLayer, pObj, loc, pUpdatedExtent);
}

VA(0x00429e22, 0x29)
void TGameMap::removeObject(bool bSecondLayer, unsigned int objID, TTileExtent* pUpdatedExtent)
{
    _m_pImpl->removeObject(bSecondLayer, objID, pUpdatedExtent);
}

VA(0x00429e4b, 0x58)
TMapLayerObjectID TGameMap::insertObject(bool bSecondLayer, auto_ptr<TGameObject> pObj, const TTilePoint& loc)
{
    return _m_pImpl->insertObject(bSecondLayer, pObj, loc);
}

VA(0x00429ea3, 0x25)
void TGameMap::eraseObject(bool bSecondLayer, unsigned int objID)
{
    _m_pImpl->eraseObject(bSecondLayer, objID);
}

VA(0x00429ec8, 0x29)
void TGameMap::floatObject(bool bSecondLayer, unsigned int objID, TTileExtent* pUpdatedExtent)
{
    _m_pImpl->floatObject(bSecondLayer, objID, pUpdatedExtent);
}

VA(0x00429ef1, 0x2d)
void TGameMap::unfloatObject(bool bSecondLayer, unsigned int x, unsigned int y, TTileExtent* pUpdatedExtent)
{
    _m_pImpl->unfloatObject(bSecondLayer, x, y, pUpdatedExtent);
}

VA(0x00429f1e, 0x21)
void TGameMap::removeFloatingObject(bool bSecondLayer)
{
    _m_pImpl->removeFloatingObject(bSecondLayer);
}

VA(0x00429f3f, 0x30)
bool TGameMap::onTerrainTypeChanged(bool bSecondLayer, unsigned int x, unsigned int y, TTerrainType oldTerrainType,
                                    TTileExtent* pUpdatedExtent)
{
    return _m_pImpl->onTerrainTypeChanged(bSecondLayer, x, y, oldTerrainType, pUpdatedExtent);
}

VA(0x00429f6f, 0x29)
void TGameMap::setPlaceholderHeroID(bool bSecondLayer, unsigned int objID, THeroID newHeroID)
{
    _m_pImpl->setPlaceholderHeroID(bSecondLayer, objID, newHeroID);
}

VA(0x00429f98, 0x25)
void TGameMap::clearPlaceholderHeroID(bool bSecondLayer, unsigned int objID)
{
    _m_pImpl->clearPlaceholderHeroID(bSecondLayer, objID);
}

VA(0x00429fbd, 0x29)
void TGameMap::setPlaceholderOwner(bool bSecondLayer, unsigned int objID, TPlayer newOwner)
{
    _m_pImpl->setPlaceholderOwner(bSecondLayer, objID, newOwner);
}

VA(0x00429fe6, 0x29)
void TGameMap::setHeroID(bool bSecondLayer, unsigned int objID, THeroID newHeroID)
{
    _m_pImpl->setHeroID(bSecondLayer, objID, newHeroID);
}

VA(0x0042a00f, 0x29)
void TGameMap::setHeroOwner(bool bSecondLayer, unsigned int objID, TPlayer newOwner)
{
    _m_pImpl->setHeroOwner(bSecondLayer, objID, newOwner);
}

VA(0x0042a038, 0x29)
void TGameMap::setVisitingHero(const THero* pHero, bool bSecondLayer, unsigned int objID)
{
    _m_pImpl->setVisitingHero(pHero, bSecondLayer, objID);
}

VA(0x0042a061, 0x25)
void TGameMap::removeVisitingHero(bool bSecondLayer, unsigned int objID)
{
    _m_pImpl->removeVisitingHero(bSecondLayer, objID);
}

VA(0x0042a086, 0x29)
void TGameMap::setTownOwner(TPlayer newOwner, bool bSecondLayer, unsigned int objID)
{
    _m_pImpl->setTownOwner(newOwner, bSecondLayer, objID);
}

VA(0x0042a0af, 0x25)
void TGameMap::linkGeneratorToTown(const TMapObjectRef& generatorRef, const TMapObjectRef& townRef)
{
    _m_pImpl->linkGeneratorToTown(generatorRef, townRef);
}

VA(0x0042a0d4, 0x21)
void TGameMap::unlinkGenerator(const TMapObjectRef& generatorRef)
{
    _m_pImpl->unlinkGenerator(generatorRef);
}

VA(0x0042a0f5, 0x57)
void TGameMap::setQuest(const TMapObjectRef& questLocationRef, auto_ptr<TQuest> pQuest)
{
    _m_pImpl->setQuest(questLocationRef, pQuest);
}

VA(0x0042a14c, 0x21)
void TGameMap::clearQuest(const TMapObjectRef& questLocationRef)
{
    _m_pImpl->clearQuest(questLocationRef);
}

VA(0x0042a16d, 0x1b)
void TGameMap::removeSecondLayer()
{
    _m_pImpl->removeSecondLayer();
}

VA(0x0042a188, 0x1b)
void TGameMap::addSecondLayer()
{
    _m_pImpl->addSecondLayer();
}

VA(0x0042a1a3, 0x21)
void TGameMap::setVersion(EGameVersion newVersion)
{
    _m_pImpl->setVersion(newVersion);
}

VA(0x0042a1c4, 0x11)
void TGameMap::save(streambuf* pStreamBuf) const
{
    _m_pImpl->save(pStreamBuf);
}

VA(0x0042a1d5, 0x11)
void TGameMap::exportText(ostream* pOStream) const
{
    _m_pImpl->exportText(pOStream);
}

VA(0x0042a1e6, 0x6)
EGameVersion TGameMap::getVersion() const
{
    return _m_pImpl->getVersion();
}

VA(0x0042a1ec, 0xd)
unsigned int TGameMap::getWidth() const
{
    return _m_pImpl->getWidth();
}

unsigned int TGameMap::getHeight() const
{
    return _m_pImpl->getHeight();
}

VA(0x0042a1f9, 0x6)
bool TGameMap::isTwoLayer() const
{
    return _m_pImpl->isTwoLayer();
}

VA(0x0042a1ff, 0x15)
const TGameObject* TGameMap::getPObject(bool bSecondLayer, unsigned int objID) const
{
    return _m_pImpl->getPObject(bSecondLayer, objID);
}

VA(0x0042a214, 0x34)
TTilePoint TGameMap::getObjectLoc(bool bSecondLayer, unsigned int objID) const
{
    return _m_pImpl->getObjectLoc(bSecondLayer, objID);
}

VA(0x0042a248, 0x35)
TMapObjectRef TGameMap::getLinkableObjectRef(int linkID) const
{
    return _m_pImpl->getLinkableObjectRef(linkID);
}

VA(0x0042a27d, 0x11)
const TLinkableObject* TGameMap::getPLinkableObject(int linkID) const
{
    return _m_pImpl->getPLinkableObject(linkID);
}

VA(0x0042a28e, 0xf)
const TGameMap::TLayer* TGameMap::getPLayer(unsigned int num) const
{
    return _m_pImpl->getPLayer(num);
}

VA(0x0042a29d, 0x9)
const string& TGameMap::getName() const
{
    return _m_pImpl->getName();
}

VA(0x0042a2a6, 0x9)
const string& TGameMap::getDesc() const
{
    return _m_pImpl->getDesc();
}

VA(0x0042a2af, 0x9)
TGameMap::TDifficulty TGameMap::getDifficulty() const
{
    return _m_pImpl->getDifficulty();
}

VA(0x0042a2b8, 0x9)
unsigned int TGameMap::getMaxHeroLevel() const
{
    return _m_pImpl->getMaxHeroLevel();
}

VA(0x0042a2c1, 0xc)
const TArray<TPlayerInfo, kNumPlayers>& TGameMap::getPlayers() const
{
    return _m_pImpl->getPlayers();
}

VA(0x0042a2cd, 0xc)
const TTeamInfo& TGameMap::getTeamInfo() const
{
    return _m_pImpl->getTeamInfo();
}

VA(0x0042a2d9, 0xc)
const vector<TRumor>& TGameMap::getRumors() const
{
    return _m_pImpl->getRumors();
}

VA(0x0042a2e5, 0xc)
const vector<TTimedEvent>& TGameMap::getTimedEvents() const
{
    return _m_pImpl->getTimedEvents();
}

VA(0x0042a2f1, 0xc)
const TVictoryCondition* TGameMap::getPVictoryCondition() const
{
    return _m_pImpl->getPVictoryCondition();
}

VA(0x0042a2fd, 0xc)
const TLossCondition* TGameMap::getPLossCondition() const
{
    return _m_pImpl->getPLossCondition();
}

VA(0x0042a309, 0x9)
const bitset<kNumHeroes>& TGameMap::getDisabledHeroes() const
{
    return _m_pImpl->getDisabledHeroes();
}

VA(0x0042a312, 0x9)
const bitset<kNumArtifacts>& TGameMap::getDisabledArtifacts() const
{
    return _m_pImpl->getDisabledArtifacts();
}

VA(0x0042a31b, 0x9)
const bitset<kNumSpells>& TGameMap::getDisabledSpells() const
{
    return _m_pImpl->getDisabledSpells();
}

VA(0x0042a324, 0x9)
const bitset<kNumSecSkills>& TGameMap::getDisabledSkills() const
{
    return _m_pImpl->getDisabledSkills();
}

VA(0x0042a32d, 0x13)
const THeroPrototype& TGameMap::getHeroPrototype(THeroID heroID) const
{
    return _m_pImpl->getHeroPrototype(heroID);
}

VA(0x0042a340, 0x16)
bool TGameMap::isPlayerPresent(TPlayer player) const
{
    return _m_pImpl->isPlayerPresent(player);
}

VA(0x0042a356, 0x9)
unsigned int TGameMap::getNumPlayableSlots() const
{
    return _m_pImpl->getNumPlayableSlots();
}

VA(0x0042a35f, 0x22)
auto_ptr<TGameObject> TGameMap::createObject(const TObjectType& objType, TPlayer owner) const
{
    return _m_pImpl->createObject(objType, owner);
}

VA(0x0042a381, 0x22)
auto_ptr<TGameObject> TGameMap::reconstructObject(streambuf* pStreamBuf, int version) const
{
    return _m_pImpl->reconstructObject(pStreamBuf, version);
}

VA(0x0042a3a3, 0x15)
bool TGameMap::canCreate(const TObjectType& objType, TPlayer player) const
{
    return _m_pImpl->canCreate(objType, player);
}

VA(0x0042a3b8, 0x1f)
set<THeroID> TGameMap::getAvailableHeroesInClass(THeroClass heroClass) const
{
    return _m_pImpl->getAvailableHeroesInClass(heroClass);
}

VA(0x0042a3d7, 0x1a)
bitset<kNumHeroes> TGameMap::getHeroesOnMap() const
{
    return _m_pImpl->getHeroesOnMap();
}

VA(0x0042a3f1, 0x1d)
bitset<kNumPlayers> TGameMap::getAvailableHeroOwnersMask() const
{
    return _m_pImpl->getAvailableHeroOwnersMask();
}

VA(0x0042a40e, 0x10)
const set<TMapObjectRef>& TGameMap::getPlayerTownRefs(TPlayer player) const
{
    return _m_pImpl->getPlayerTownRefs(player);
}

VA(0x0042a41e, 0x9)
unsigned int TGameMap::getNumTownsOnMap() const
{
    return _m_pImpl->getNumTownsOnMap();
}

VA(0x0042a427, 0x9)
bool TGameMap::isGrailOnMap() const
{
    return _m_pImpl->isGrailOnMap();
}

VA(0x0042a430, 0xa)
unsigned int TGameMap::getNumObelisksOnMap() const
{
    return _m_pImpl->getNumObelisksOnMap();
}

VA(0x0042a43a, 0x29)
bool TGameMap::isValidPlacement(const TGameObject& obj, bool bSecondLayer, unsigned int x, unsigned int y) const
{
    return _m_pImpl->isValidPlacement(obj, bSecondLayer, x, y);
}

VA(0x0042a463, 0x29)
TPlayerInfo::TTownTypes TGameMap::getDefaultTownTypes(TPlayer player) const
{
    return _m_pImpl->getDefaultTownTypes(player);
}

DATA(0x00535214)
const unsigned int TGameMap::_TImpl::_s_akDimension[TGameMap::s_kNumSizes] = { 36, 72, 108, 144 };

DATA(0x00535228)
const TMapLayerObjectID TGameMap::TLayer::s_kInvalidObjID = 0;

DATA(0x0059e390)
const TGameMap::TObjectFactory* TGameMap::_TImpl::_s_pObjectFactory;

// A layer's implementation: its size and its cells.
class TGameMap::TLayer::_TImpl {
public:
    static const TMapLayerObjectID s_kInvalidObjID;

    _TImpl(TGameMap::TSize size);
    _TImpl(const _TImpl& other);
    ~_TImpl();

    TCell* getPCell(unsigned int x, unsigned int y) { return _m_pCellGrid->getPCell(x, y); }
    TCell* getPCell(const TTilePoint& loc) { return getPCell(loc.x(), loc.y()); }
    unsigned int getWidth() const { return TGameMap::_TImpl::_s_akDimension[_m_size]; }
    unsigned int getHeight() const { return TGameMap::_TImpl::_s_akDimension[_m_size]; }
    const TCell* getPCell(unsigned int x, unsigned int y) const;
    const TCell& getCell(unsigned int x, unsigned int y) const { return *getPCell(x, y); }
    TGameObject* getPObject(unsigned int objID);
    const TGameObject* getPObject(unsigned int objID) const;
    const TGameObject& getObject(unsigned int objID) const { return *getPObject(objID); }
    TTilePoint getObjectLoc(unsigned int objID) const;
    TTileExtent getObjectExtent(unsigned int objID) const;
    TMapLayerObjectID getFloatingObjID() const { return _m_floatingObjID; }
    bool isObjectIDValid(unsigned int objID) const;
    TMapLayerObjectID getFirstObjectID() const { return (*_m_paObjectLink)[0].m_next; }
    TMapLayerObjectID getLastObjectID() const { return (*_m_paObjectLink)[0].m_prev; }
    TMapLayerObjectID getNextObjectID(unsigned int objID) const { return (*_m_paObjectLink)[objID].m_next; }
    TMapLayerObjectID getPrevObjectID(unsigned int objID) const { return (*_m_paObjectLink)[objID].m_prev; }
    unsigned int getNumObjectIDsAtCell(unsigned int x, unsigned int y) const;
    unsigned int getNumObjectIDsAtCell(const TTilePoint& loc) const { return getNumObjectIDsAtCell(loc.x(), loc.y()); }
    TMapLayerObjectID getObjectIDAtCell(unsigned int x, unsigned int y, unsigned int which) const;
    TMapLayerObjectID getObjectIDAtCell(const TTilePoint& loc, unsigned int which) const;
    unsigned int getNumShadowIDsAtCell(unsigned int x, unsigned int y) const;
    TMapLayerObjectID getShadowIDAtCell(unsigned int x, unsigned int y, unsigned int which) const;

    TMapLayerObjectID _placeObject(auto_ptr<TGameObject> pObj, const TTilePoint& loc);
    void _removeObject(unsigned int objID);
    void _floatObject(unsigned int objID);
    void _unfloatObject(const TTilePoint& loc);
    TMapLayerObjectID _findObject(const TTilePoint& loc, bool (*pfnPredicate)(const TGameObject&)) const;

private:
    // A slot in the layer's object list: the doubly linked order of placed
    // objects (slot 0 is the list head), the object's location and its shared,
    // copy-on-write object. Windows' wrapper owns the object through an
    // auto_ptr (h3maped 0x4370f4 takes it by value; the object follows the
    // count at +4, owner flag first).
    class _TObjectLink {
    public:
        _TObjectLink() : _m_pWrapper(NULL) {}
        _TObjectLink(const _TObjectLink& other)
            : m_next(other.m_next), m_prev(other.m_prev), m_loc(other.m_loc), _m_pWrapper(other._m_pWrapper)
        {
            if (_m_pWrapper != NULL)
                ++_m_pWrapper->m_refCnt;
        }
        ~_TObjectLink()
        {
            if (_m_pWrapper != NULL && --_m_pWrapper->m_refCnt == 0)
                delete _m_pWrapper;
        }
        _TObjectLink& operator=(const _TObjectLink& other)
        {
            m_next = other.m_next;
            m_prev = other.m_prev;
            m_loc = other.m_loc;
            _TWrapper* pOldWrapper = _m_pWrapper;
            _m_pWrapper = other._m_pWrapper;
            if (_m_pWrapper != NULL)
                ++_m_pWrapper->m_refCnt;
            if (pOldWrapper != NULL && --pOldWrapper->m_refCnt == 0)
                delete pOldWrapper;
            return *this;
        }

        // Loki's setObject(NULL) is its own function here (0x42abe8).
        void setObject(auto_ptr<TGameObject> pObj)
        {
            assert(_m_pWrapper == NULL);
            _m_pWrapper = new _TWrapper(pObj);
            if (_m_pWrapper == NULL)
                _fail();
        }
        void clearObject()
        {
            assert(_m_pWrapper != NULL);
            if (--_m_pWrapper->m_refCnt == 0)
                delete _m_pWrapper;
            _m_pWrapper = NULL;
        }

        TGameObject* getPObject()
        {
            if (_m_pWrapper != NULL) {
                if (_m_pWrapper->m_refCnt > 1)
                    _split();
                return _m_pWrapper->m_pObject.get();
            }
            return NULL;
        }
        const TGameObject* getPObject() const
        {
            return _m_pWrapper != NULL ? _m_pWrapper->m_pObject.get() : NULL;
        }

        TMapLayerObjectID m_next;
        TMapLayerObjectID m_prev;
        TTilePoint m_loc;

    private:
        struct _TWrapper {
            _TWrapper(auto_ptr<TGameObject> pObject) : m_refCnt(1), m_pObject(pObject) {}

            unsigned int m_refCnt;
            auto_ptr<TGameObject> m_pObject;
        };

        void _fail()
        {
            throw TAllocationFailure();
        }
        void _split()
        {
            assert(_m_pWrapper != NULL && _m_pWrapper->m_refCnt > 1);
            auto_ptr<TGameObject> pClone = _m_pWrapper->m_pObject->clone();
            if (pClone.get() == NULL)
                _fail();
            _TWrapper* pNewWrapper = new _TWrapper(pClone);
            if (pNewWrapper == NULL)
                _fail();
            --_m_pWrapper->m_refCnt;
            _m_pWrapper = pNewWrapper;
        }

        _TWrapper* _m_pWrapper;
    };

    // The layer's cells in shared, copy-on-write segments of
    // s_kSegmentDim x s_kSegmentDim (six on Windows: the lookup at
    // 0x42a4d0 divides by 6; Loki's port uses 9).
    class _TCellGrid {
    public:
        _TCellGrid() : _m_widthInSegments(0) {}

        void resize(unsigned int width, unsigned int height)
        {
            assert(width % s_kSegmentDim == 0);
            assert(height % s_kSegmentDim == 0);
            _m_widthInSegments = width / s_kSegmentDim;
            _m_aSegment.resize(height / s_kSegmentDim * _m_widthInSegments);
        }
        TCell* getPCell(unsigned int x, unsigned int y)
        {
            return &(*_m_aSegment[y / s_kSegmentDim * _m_widthInSegments + x / s_kSegmentDim])
                [y % s_kSegmentDim][x % s_kSegmentDim];
        }
        const TCell* getPCell(unsigned int x, unsigned int y) const;

    private:
        enum { s_kSegmentDim = 6 };
        typedef TArray<TArray<TCell, s_kSegmentDim>, s_kSegmentDim> _TSegment;

        unsigned int _m_widthInSegments;
        vector<TRefCountingPtr<_TSegment> > _m_aSegment;
    };

    void _stampObject(const TGameObject* pObj, const TTilePoint& loc, unsigned int objID);
    void _unstampObject(unsigned int objID);
    TTileExtent _computeObjExtent(const TTilePoint& loc, const TPoint<unsigned int>& size) const;

    TGameMap::TSize _m_size;
    TRefCountingPtr<_TCellGrid> _m_pCellGrid;
    TMapLayerObjectID _m_nextAvail;
    TRefCountingPtr<vector<_TObjectLink> > _m_paObjectLink;
    TMapLayerObjectID _m_floatingObjID;
};

const TMapLayerObjectID TGameMap::TLayer::_TImpl::s_kInvalidObjID = 0;

VA(0x0042a48c, 0x44)
bool TGameMap::TLayer::_TImpl::isObjectIDValid(unsigned int objID) const
{
    return objID < _m_paObjectLink->size() && (*_m_paObjectLink)[objID].getPObject() != NULL;
}

VA(0x0042a4d0, 0x4c)
const TGameMap::TLayer::TCell* TGameMap::TLayer::_TImpl::_TCellGrid::getPCell(unsigned int x,
                                                                             unsigned int y) const
{
    return &(*_m_aSegment[y / s_kSegmentDim * _m_widthInSegments + x / s_kSegmentDim])
        [y % s_kSegmentDim][x % s_kSegmentDim];
}

VA(0x0042a51c, 0x29)
TGameMap::TLayer::_TImpl::_TImpl(const _TImpl& other)
    : _m_size(other._m_size), _m_pCellGrid(other._m_pCellGrid), _m_nextAvail(other._m_nextAvail),
      _m_paObjectLink(other._m_paObjectLink), _m_floatingObjID(other._m_floatingObjID)
{
}

VA(0x0042a545, 0xbb)
TGameMap::TLayer::_TImpl::_TImpl(TGameMap::TSize size)
    : _m_size(size), _m_nextAvail(0), _m_floatingObjID(0)
{
    assert((int)_m_size >= 0 && (int)_m_size < (int)s_kNumSizes);
    _m_pCellGrid->resize(getWidth(), getHeight());
    vector<_TObjectLink>& aObjectLink = *_m_paObjectLink;
    aObjectLink.resize(1, _TObjectLink());
    aObjectLink[0].m_next = aObjectLink[0].m_prev = 0;
}

VA(0x0042a67d, 0x36)
TGameMap::TLayer::_TImpl::~_TImpl()
{
}

VA(0x0042a70f, 0x2b)
TGameObject* TGameMap::TLayer::_TImpl::getPObject(unsigned int objID)
{
    vector<_TObjectLink>& aObjectLink = *_m_paObjectLink;
    assert(objID != 0 && objID < aObjectLink.size());
    TGameObject* pObj = aObjectLink[objID].getPObject();
    assert(pObj != NULL);
    return pObj;
}

VA(0x0042a824, 0x16)
const TGameMap::TLayer::TCell* TGameMap::TLayer::_TImpl::getPCell(unsigned int x, unsigned int y) const
{
    assert(x < getWidth());
    assert(y < getHeight());
    return _m_pCellGrid->getPCell(x, y);
}

VA(0x0042a83a, 0x21)
const TGameObject* TGameMap::TLayer::_TImpl::getPObject(unsigned int objID) const
{
    const vector<_TObjectLink>& aObjectLink = *_m_paObjectLink;
    assert(objID != 0 && objID < aObjectLink.size());
    const TGameObject* pObj = aObjectLink[objID].getPObject();
    assert(pObj != NULL);
    return pObj;
}

VA(0x0042a85b, 0x23)
TTilePoint TGameMap::TLayer::_TImpl::getObjectLoc(unsigned int objID) const
{
    const vector<_TObjectLink>& aObjectLink = *_m_paObjectLink;
    assert(objID != 0 && objID < aObjectLink.size());
    assert(aObjectLink[objID].getPObject() != NULL);
    return aObjectLink[objID].m_loc;
}

VA(0x0042a87e, 0x5b)
TTileExtent TGameMap::TLayer::_TImpl::getObjectExtent(unsigned int objID) const
{
    const vector<_TObjectLink>& aObjectLink = *_m_paObjectLink;
    assert(objID != 0 && objID < aObjectLink.size());
    const TGameObject* pObj = aObjectLink[objID].getPObject();
    assert(pObj != NULL);
    return _computeObjExtent(aObjectLink[objID].m_loc, TPoint<unsigned int>(pObj->getWidth(), pObj->getHeight()));
}

VA(0x0042a8d9, 0x39)
unsigned int TGameMap::TLayer::_TImpl::getNumObjectIDsAtCell(unsigned int x, unsigned int y) const
{
    const vector<_TObjectCellInfo>* paObjInfo = getCell(x, y)._m_paObjInfo.get();
    return paObjInfo != NULL ? paObjInfo->size() : 0;
}

VA(0x0042a912, 0x2c)
TMapLayerObjectID TGameMap::TLayer::_TImpl::getObjectIDAtCell(unsigned int x, unsigned int y,
                                                             unsigned int which) const
{
    const vector<_TObjectCellInfo>* paObjInfo = getCell(x, y)._m_paObjInfo.get();
    assert(paObjInfo != NULL && paObjInfo->size() > 0);
    assert(which < paObjInfo->size());
    return (*paObjInfo)[which].m_objID;
}

VA(0x0042a93e, 0x19a)
TMapLayerObjectID TGameMap::TLayer::_TImpl::_placeObject(auto_ptr<TGameObject> pObj, const TTilePoint& loc)
{
    vector<_TObjectLink>& aObjectLink = *_m_paObjectLink;
    TMapLayerObjectID objID;
    if (_m_nextAvail != s_kInvalidObjID) {
        assert(_m_nextAvail < aObjectLink.size());
        objID = _m_nextAvail;
        _m_nextAvail = aObjectLink[_m_nextAvail].m_next;
    } else {
        objID = aObjectLink.size();
        aObjectLink.resize(aObjectLink.size() + 1, _TObjectLink());
        aObjectLink[objID].m_next = _m_nextAvail;
    }
    try {
        aObjectLink[objID].setObject(pObj);
        aObjectLink[objID].m_next = 0;
        aObjectLink[objID].m_prev = aObjectLink[0].m_prev;
        aObjectLink[aObjectLink[0].m_prev].m_next = objID;
        aObjectLink[0].m_prev = objID;
        aObjectLink[objID].m_loc = loc;
        try {
            _stampObject(aObjectLink[objID].getPObject(), loc, objID);
        } catch (...) {
            aObjectLink[aObjectLink[objID].m_prev].m_next = aObjectLink[objID].m_next;
            aObjectLink[aObjectLink[objID].m_next].m_prev = aObjectLink[objID].m_prev;
            aObjectLink[objID].m_next = _m_nextAvail;
            throw;
        }
    } catch (...) {
        _m_nextAvail = objID;
        throw;
    }
    return objID;
}

VA(0x0042ab68, 0x80)
void TGameMap::TLayer::_TImpl::_removeObject(unsigned int objID)
{
    vector<_TObjectLink>& aObjectLink = *_m_paObjectLink;
    assert(objID != 0 && objID < aObjectLink.size());
    assert(static_cast<const _TObjectLink&>(aObjectLink[objID]).getPObject() != NULL);
    if (_m_floatingObjID != objID)
        _unstampObject(objID);
    else
        _m_floatingObjID = s_kInvalidObjID;
    aObjectLink[aObjectLink[objID].m_prev].m_next = aObjectLink[objID].m_next;
    aObjectLink[aObjectLink[objID].m_next].m_prev = aObjectLink[objID].m_prev;
    aObjectLink[objID].m_next = _m_nextAvail;
    _m_nextAvail = objID;
    aObjectLink[objID].clearObject();
}

// Enters an object into its cells' footprint lists (Loki mangles the
// object as const TGameObject *).
VA(0x0042ac12, 0x332)
void TGameMap::TLayer::_TImpl::_stampObject(const TGameObject* pObj, const TTilePoint& loc, unsigned int objID)
{
    assert(pObj != NULL);
    const TTileExtent objExtent = _computeObjExtent(loc, TPoint<unsigned int>(pObj->getWidth(), pObj->getHeight()));
    unsigned int heightMap[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT];
    constructObjectHeightMap(*pObj, heightMap);
    for (unsigned int x = 0; x < pObj->getWidth(); x++) {
        unsigned int mapX = loc.x() - x;
        if (mapX >= getWidth())
            continue;
        for (unsigned int y = 0; y < pObj->getHeight(); y++) {
            if (pObj->getBCellPlaced(x, y)) {
                unsigned int mapY = loc.y() - y;
                if (mapY < getHeight()) {
                    unsigned int height = heightMap[x][y];
                    TCell* pCell = getPCell(mapX, mapY);
                    vector<_TObjectCellInfo>& aObjInfo = *pCell->_m_paObjInfo;
                    vector<_TObjectCellInfo>::iterator pInsertAt = aObjInfo.end();
                    while (pInsertAt != aObjInfo.begin()) {
                        const _TObjectCellInfo* const pPrev = pInsertAt - 1;
                        if (height > pPrev->m_height)
                            break;
                        if (height == pPrev->m_height) {
                            if (pObj->getBUnderlay())
                                break;
                            bool bObjOnMapIsAbove = false;
                            TMapLayerObjectID objOnMapID = pPrev->m_objID;
                            const TGameObject& objOnMap = getObject(objOnMapID);
                            TTilePoint objOnMapLoc = getObjectLoc(objOnMapID);
                            TTileExtent objOnMapExtent = getObjectExtent(objOnMapID);
                            assert(intersect(objOnMapExtent, objExtent));
                            TTileExtent intersectExtent = objOnMapExtent & objExtent;
                            for (unsigned int ix = intersectExtent.left(); ix < intersectExtent.right(); ix++) {
                                unsigned int objX = loc.x() - ix;
                                unsigned int objOnMapX = objOnMapLoc.x() - ix;
                                for (unsigned int iy = intersectExtent.top(); iy < intersectExtent.bottom(); iy++) {
                                    unsigned int objY = loc.y() - iy;
                                    if (!pObj->getBCellPlaced(objX, objY))
                                        continue;
                                    unsigned int objOnMapY = objOnMapLoc.y() - iy;
                                    if (!objOnMap.getBCellPlaced(objOnMapX, objOnMapY))
                                        continue;
                                    unsigned int intersectHeight = heightMap[objX][objY];
                                    const TCell& intersectCell = getCell(ix, iy);
                                    assert(intersectCell._m_paObjInfo.get() != NULL);
                                    const vector<_TObjectCellInfo>& aIntersectCellObjInfo = *intersectCell._m_paObjInfo;
                                    vector<_TObjectCellInfo>::const_iterator pObjOnMapCellInfo = aIntersectCellObjInfo.begin();
                                    assert(pObjOnMapCellInfo != aIntersectCellObjInfo.end());
                                    while (pObjOnMapCellInfo->m_objID != objOnMapID) {
                                        ++pObjOnMapCellInfo;
                                        assert(pObjOnMapCellInfo != aIntersectCellObjInfo.end());
                                    }
                                    unsigned int objOnMapHeight = pObjOnMapCellInfo->m_height;
                                    if (objOnMapHeight > intersectHeight) {
                                        bObjOnMapIsAbove = true;
                                        break;
                                    }
                                }
                                if (bObjOnMapIsAbove)
                                    break;
                            }
                            if (!bObjOnMapIsAbove)
                                break;
                        }
                        --pInsertAt;
                    }
                    aObjInfo.insert(pInsertAt, _TObjectCellInfo(objID, height));
                }
            }
            if (pObj->getBCellShadow(x, y)) {
                unsigned int mapY = loc.y() - y;
                if (mapY < getHeight()) {
                    TCell* pCell = getPCell(mapX, mapY);
                    vector<unsigned int>& aShadowID = *pCell->_m_paShadowID;
                    aShadowID.push_back(objID);
                }
            }
        }
    }
}

VA(0x0042b127, 0x1a5)
void TGameMap::TLayer::_TImpl::_unstampObject(unsigned int objID)
{
    vector<_TObjectLink>& aObjectLink = *_m_paObjectLink;
    TTilePoint loc = aObjectLink[objID].m_loc;
    const TGameObject* pObj = static_cast<const _TObjectLink&>(aObjectLink[objID]).getPObject();
    const TTileExtent objExtent = _computeObjExtent(loc, TPoint<unsigned int>(pObj->getWidth(), pObj->getHeight()));
    TTilePoint cell;
    for (cell.y(objExtent.top()); cell.y() < objExtent.bottom(); cell.y(cell.y() + 1)) {
        for (cell.x(objExtent.left()); cell.x() < objExtent.right(); cell.x(cell.x() + 1)) {
            TTilePoint objCell = loc - cell;
            if (pObj->getBCellPlaced(objCell.x(), objCell.y())) {
                TCell* pCell = getPCell(cell);
                vector<_TObjectCellInfo>& aObjInfo = *pCell->_m_paObjInfo;
                assert(aObjInfo.size() > 0);
                vector<_TObjectCellInfo>::iterator pObjInfo = aObjInfo.begin();
                while (pObjInfo->m_objID != objID) {
                    assert(pObjInfo != aObjInfo.end());
                    ++pObjInfo;
                }
                aObjInfo.erase(pObjInfo);
                if (aObjInfo.size() == 0)
                    pCell->_m_paObjInfo.clear();
            }
            if (pObj->getBCellShadow(objCell.x(), objCell.y())) {
                TCell* pCell = getPCell(cell);
                vector<unsigned int>& aShadowID = *pCell->_m_paShadowID;
                assert(aShadowID.size() > 0);
                vector<unsigned int>::iterator pObjID = find(aShadowID.begin(), aShadowID.end(), objID);
                assert(pObjID != aShadowID.end());
                aShadowID.erase(pObjID);
                if (aShadowID.size() == 0)
                    pCell->_m_paShadowID.clear();
            }
        }
    }
}

VA(0x0042b32a, 0x6f)
void TGameMap::TLayer::_TImpl::_floatObject(unsigned int objID)
{
    vector<_TObjectLink>& aObjectLink = *_m_paObjectLink;
    assert(_m_floatingObjID == s_kInvalidObjID);
    assert(objID != 0 && objID < aObjectLink.size());
    assert(static_cast<const _TObjectLink&>(aObjectLink[objID]).getPObject() != NULL);
    _unstampObject(objID);
    aObjectLink[aObjectLink[objID].m_prev].m_next = aObjectLink[objID].m_next;
    aObjectLink[aObjectLink[objID].m_next].m_prev = aObjectLink[objID].m_prev;
    aObjectLink[objID].m_next = aObjectLink[objID].m_prev = objID;
    _m_floatingObjID = objID;
}

VA(0x0042b399, 0x99)
void TGameMap::TLayer::_TImpl::_unfloatObject(const TTilePoint& loc)
{
    vector<_TObjectLink>& aObjectLink = *_m_paObjectLink;
    assert(_m_floatingObjID != s_kInvalidObjID);
    aObjectLink[_m_floatingObjID].m_loc = loc;
    aObjectLink[_m_floatingObjID].m_next = 0;
    aObjectLink[_m_floatingObjID].m_prev = aObjectLink[0].m_prev;
    aObjectLink[aObjectLink[0].m_prev].m_next = _m_floatingObjID;
    aObjectLink[0].m_prev = _m_floatingObjID;
    _stampObject(static_cast<const _TObjectLink&>(aObjectLink[_m_floatingObjID]).getPObject(), loc, _m_floatingObjID);
    _m_floatingObjID = s_kInvalidObjID;
}

VA(0x0042b432, 0x7f)
TTileExtent TGameMap::TLayer::_TImpl::_computeObjExtent(const TTilePoint& loc, const TPoint<unsigned int>& size) const
{
    assert(loc.x() + 1 < size.x() || loc.x() - size.x() + 1 < getWidth());
    assert(loc.y() + 1 < size.y() || loc.y() - size.y() + 1 < getHeight());
    TTilePoint lastCell = loc;
    TPoint<unsigned int> clippedSize = size;
    if (clippedSize.x() > lastCell.x() + 1)
        clippedSize.x(lastCell.x() + 1);
    if (lastCell.x() >= getWidth()) {
        clippedSize.x(clippedSize.x() - (lastCell.x() - (getWidth() - 1)));
        lastCell.x(getWidth() - 1);
    }
    if (clippedSize.y() > lastCell.y() + 1)
        clippedSize.y(lastCell.y() + 1);
    if (lastCell.y() >= getHeight()) {
        clippedSize.y(clippedSize.y() - (lastCell.y() - (getHeight() - 1)));
        lastCell.y(getHeight() - 1);
    }
    return TTileExtent(lastCell + TPoint<unsigned int>(1, 1) - clippedSize, clippedSize);
}

VA(0x0042b4b1, 0x8b)
TMapLayerObjectID TGameMap::TLayer::_TImpl::_findObject(const TTilePoint& loc,
                                                        bool (*pfnPredicate)(const TGameObject&)) const
{
    unsigned int numObjs = getNumObjectIDsAtCell(loc);
    for (unsigned int i = 0; i < numObjs; i++) {
        TMapLayerObjectID objID = getObjectIDAtCell(loc, i);
        const TGameObject& obj = getObject(objID);
        TTilePoint objLoc = getObjectLoc(objID);
        assert(objLoc.x() >= loc.x() && objLoc.y() >= loc.y());
        TTilePoint objCell = objLoc - loc;
        if (obj.getBCellTrigger(objCell.x(), objCell.y()) && pfnPredicate(obj))
            return objID;
    }
    return s_kInvalidObjID;
}

// Defined after _findObject, its first user, which therefore calls it.
VA(0x0042b53c, 0x17)
TMapLayerObjectID TGameMap::TLayer::_TImpl::getObjectIDAtCell(const TTilePoint& loc,
                                                                    unsigned int which) const
{
    return getObjectIDAtCell(loc.x(), loc.y(), which);
}

VA(0x0042b553, 0x51)
TGameMap::TLayer::TLayer(TSize size) : _m_pImpl(_TImpl(size))
{
}

VA(0x0042b5a4, 0x5)
TGameMap::TLayer::~TLayer()
{
}

VA(0x0042b5a9, 0x38)
TGameMap::TLayer::TCell* TGameMap::TLayer::getPCell(unsigned int x, unsigned int y)
{
    return _m_pImpl->getPCell(x, y);
}

VA(0x0042b5e1, 0x21)
TGameObject* TGameMap::TLayer::getPObject(unsigned int objID)
{
    return _m_pImpl->getPObject(objID);
}

VA(0x0042b602, 0xd)
unsigned int TGameMap::TLayer::getWidth() const
{
    return _m_pImpl->getWidth();
}

unsigned int TGameMap::TLayer::getHeight() const
{
    return _m_pImpl->getHeight();
}

VA(0x0042b60f, 0x1b)
const TGameMap::TLayer::TCell* TGameMap::TLayer::getPCell(unsigned int x, unsigned int y) const
{
    return _m_pImpl->getPCell(x, y);
}

VA(0x0042b62a, 0x11)
const TGameObject* TGameMap::TLayer::getPObject(unsigned int objID) const
{
    return _m_pImpl->getPObject(objID);
}

VA(0x0042b63b, 0x25)
TTilePoint TGameMap::TLayer::getObjectLoc(unsigned int objID) const
{
    return _m_pImpl->getObjectLoc(objID);
}

VA(0x0042b660, 0x2a)
TTileExtent TGameMap::TLayer::getObjectExtent(unsigned int objID) const
{
    return _m_pImpl->getObjectExtent(objID);
}

VA(0x0042b68a, 0x6)
TMapLayerObjectID TGameMap::TLayer::getFloatingObjID() const
{
    return _m_pImpl->getFloatingObjID();
}

bool TGameMap::TLayer::isObjectIDValid(unsigned int objID) const
{
    return _m_pImpl->isObjectIDValid(objID);
}

VA(0x0042b690, 0xb)
TMapLayerObjectID TGameMap::TLayer::getFirstObjectID() const
{
    return _m_pImpl->getFirstObjectID();
}

VA(0x0042b69b, 0xc)
TMapLayerObjectID TGameMap::TLayer::getLastObjectID() const
{
    return _m_pImpl->getLastObjectID();
}

VA(0x0042b6a7, 0x15)
TMapLayerObjectID TGameMap::TLayer::getNextObjectID(unsigned int objID) const
{
    return _m_pImpl->getNextObjectID(objID);
}

VA(0x0042b6bc, 0x16)
TMapLayerObjectID TGameMap::TLayer::getPrevObjectID(unsigned int objID) const
{
    return _m_pImpl->getPrevObjectID(objID);
}

VA(0x0042b6d2, 0x15)
unsigned int TGameMap::TLayer::getNumObjectIDsAtCell(unsigned int x, unsigned int y) const
{
    return _m_pImpl->getNumObjectIDsAtCell(x, y);
}

VA(0x0042b6e7, 0x19)
TMapLayerObjectID TGameMap::TLayer::getObjectIDAtCell(unsigned int x, unsigned int y, unsigned int which) const
{
    return _m_pImpl->getObjectIDAtCell(x, y, which);
}

VA(0x0042b700, 0x15)
unsigned int TGameMap::TLayer::getNumShadowIDsAtCell(unsigned int x, unsigned int y) const
{
    return _m_pImpl->getNumShadowIDsAtCell(x, y);
}

VA(0x0042b715, 0x39)
inline unsigned int TGameMap::TLayer::_TImpl::getNumShadowIDsAtCell(unsigned int x, unsigned int y) const
{
    const vector<unsigned int>* paShadowID = getCell(x, y)._m_paShadowID.get();
    return paShadowID != NULL ? paShadowID->size() : 0;
}

VA(0x0042b74e, 0x19)
TMapLayerObjectID TGameMap::TLayer::getShadowIDAtCell(unsigned int x, unsigned int y, unsigned int which) const
{
    return _m_pImpl->getShadowIDAtCell(x, y, which);
}

VA(0x0042b767, 0x2c)
inline TMapLayerObjectID TGameMap::TLayer::_TImpl::getShadowIDAtCell(unsigned int x, unsigned int y,
                                                                    unsigned int which) const
{
    const vector<unsigned int>* paShadowID = getCell(x, y)._m_paShadowID.get();
    assert(paShadowID != NULL && paShadowID->size() > 0);
    assert(which < paShadowID->size());
    return (*paShadowID)[which];
}

VA(0x0042b793, 0x55)
TMapLayerObjectID TGameMap::TLayer::_placeObject(auto_ptr<TGameObject> pObj, const TTilePoint& loc)
{
    return _m_pImpl->_placeObject(pObj, loc);
}

// One cell in the map file. Loki exports both beside readCellData and
// writeCellData (h3maped 0x8157540 readCell__FP11TRawIStreamPQ38TGameMap6TLayer5TCell,
// 0x81576f8 writeCell__FP11TRawOStreamRCQ38TGameMap6TLayer5TCellb), outside
// GameMap.cpp's anonymous namespace.
void readCell(TRawIStream* pIStream, TGameMap::TLayer::TCell* pCell);
void writeCell(TRawOStream* pOStream, const TGameMap::TLayer::TCell& cell, bool bBeachBorder);

// A layer's cells, row by row.
VA(0x0042b7e8, 0x58)
void readCellData(TRawIStream& stream, TGameMap::TLayer* pLayer)
{
    for (unsigned int y = 0; y < pLayer->getHeight(); y++)
        for (unsigned int x = 0; x < pLayer->getWidth(); x++)
            readCell(&stream, pLayer->getPCell(x, y));
}

VA(0x0042b840, 0x7d)
void writeCellData(TRawOStream& stream, const TGameMap::TLayer& layer)
{
    for (unsigned int y = 0; y < layer.getHeight(); y++)
        for (unsigned int x = 0; x < layer.getWidth(); x++)
            writeCell(&stream, layer.getCell(x, y), isBeachBorder(layer, TTilePoint(x, y)));
}

// Seven bytes: the terrain, river and road with their tiles, then the flips.
VA(0x0042b8bd, 0xa0)
void readCell(TRawIStream* pIStream, TGameMap::TLayer::TCell* pCell)
{
    signed char terrainType;
    signed char tileNum;
    signed char riverType;
    signed char riverTileNum;
    signed char roadType;
    signed char roadTileNum;
    unsigned char flags;
    *pIStream >> terrainType >> tileNum >> riverType >> riverTileNum >> roadType >> roadTileNum >> flags;
    pCell->setTerrainType(TTerrainType(terrainType));
    pCell->setTileNum(tileNum);
    pCell->setBHFlipped(flags & 1);
    pCell->setBVFlipped((flags >> 1) & 1);
    pCell->setRiverType(TRiverType(riverType));
    pCell->setRiverTileNum(riverTileNum);
    pCell->setBRiverHFlipped((flags >> 2) & 1);
    pCell->setBRiverVFlipped((flags >> 3) & 1);
    pCell->setRoadType(TRoadType(roadType));
    pCell->setRoadTileNum(roadTileNum);
    pCell->setBRoadHFlipped((flags >> 4) & 1);
    pCell->setBRoadVFlipped((flags >> 5) & 1);
}

VA(0x0042b95d, 0xe9)
void writeCell(TRawOStream* pOStream, const TGameMap::TLayer::TCell& cell, bool bBeachBorder)
{
    unsigned char flags = (cell.getBHFlipped() ? kCellHFlipped : 0)
                        | (cell.getBVFlipped() ? kCellVFlipped : 0)
                        | (cell.getBRiverHFlipped() ? kCellRiverHFlipped : 0)
                        | (cell.getBRiverVFlipped() ? kCellRiverVFlipped : 0)
                        | (cell.getBRoadHFlipped() ? kCellRoadHFlipped : 0)
                        | (cell.getBRoadVFlipped() ? kCellRoadVFlipped : 0)
                        | (bBeachBorder ? kCellBeachBorder : 0);
    *pOStream << static_cast<signed char>(cell.getTerrainType())
              << static_cast<signed char>(cell.getTileNum())
              << static_cast<signed char>(cell.getRiverType())
              << static_cast<signed char>(cell.getRiverTileNum())
              << static_cast<signed char>(cell.getRoadType())
              << static_cast<signed char>(cell.getRoadTileNum())
              << flags;
}

inline TMapLayerObjectID TGameMap::TLayer::_findObject(const TTilePoint& loc,
                                                       bool (*pfnPredicate)(const TGameObject&)) const
{
    return _m_pImpl->_findObject(loc, pfnPredicate);
}

inline void TGameMap::TLayer::_removeObject(unsigned int objID)
{
    _m_pImpl->_removeObject(objID);
}

inline void TGameMap::TLayer::_floatObject(unsigned int objID)
{
    _m_pImpl->_floatObject(objID);
}

inline void TGameMap::TLayer::_unfloatObject(const TTilePoint& loc)
{
    _m_pImpl->_unfloatObject(loc);
}

// Every hero starts from the game's prototype, and the combination
// artifacts, the Vial of Dragon Blood and Armageddon's Blade start disabled.
VA(0x0043334a, 0x189)
inline TGameMap::_TImpl::_TProperties::_TProperties()
    : m_difficulty(TDifficulty(1)), m_maxHeroLevel(0),
      m_pVictoryCondition(auto_ptr<TVictoryCondition>()),
      m_pLossCondition(auto_ptr<TLossCondition>()),
      m_aHeroPrototype(TArray<THeroPrototype, kNumHeroes>(THero::s_akTraits[0].m_prototype))
{
    for (int artifact = 0; artifact < kNumArtifacts; artifact++)
        m_disabledArtifacts.set(artifact, akArtifactTraits[artifact].m_comboType != -1);
    m_disabledArtifacts.set(kArtifactVialOfDragonBlood);
    m_disabledArtifacts.set(ARTIFACT_ARMAGEDDONS_BLADE);
    TArray<THeroPrototype, kNumHeroes>& aPrototype = *m_aHeroPrototype;
    TArray<THeroPrototype, kNumHeroes>::iterator pPrototype = aPrototype.begin();
    const THero::TTraits* pEnd = THero::s_akTraits + aPrototype.size();
    for (const THero::TTraits* pTraits = THero::s_akTraits; pTraits != pEnd; pTraits++, pPrototype++)
        *pPrototype = pTraits->m_prototype;
}

VA(0x004338c8, 0x7c)
inline TGameMap::_TImpl::_TBookkeeping::_TBookkeeping()
    : m_numPlayableSlots(0), m_numTowns(0), m_numHeroes(0), m_bGrailPlaced(false),
      m_aNumObjsOfCappedType(getCappedObjectTypeInfoMap().getNumInfos(), 0U)
{
}

VA(0x00438696, 0x94)
inline TGameMap::_TImpl::_TPlayerBookkeeping::_TPlayerBookkeeping()
    : m_numUnits(0), m_numRandomTowns(0), m_aNumTownsOfType(0), m_numHeroes(0), m_numRandomHeroes(0),
      m_numHeroPlaceholders(0), m_aNumHeroesOfType(0)
{
}

// The capped-type map's and info vector's template members, emitted here; the
// vector's fill insert folds with the RMG's TRmgMapPosition copy (0x430b35).
VA_COMPGEN(0x0042c28f, 0xa4, VECTOR_RESERVE, TCappedObjectTypeInfo)
VA_COMPGEN(0x0042db3f, 0xf0, TREE_INSERT, TCappedObjectTypeInfo)
VA_COMPGEN(0x00430930, 0x89, TREE_INIT, TCappedObjectTypeInfo)

// The hero-ID sets' insert, which setHeroID and the hero bookkeeping call.
VA_COMPGEN(0x0042d20d, 0xf0, TREE_INSERT, THeroID_set)

// The maps' and the object-reference set's implicit destructors, each a tail
// jump to its tree's destructor that only unwind funclets call: the capped
// types', the object types', the secondary skills' and the custom heroes'
// maps, in both retail and COFF order.
VA_COMPGEN(0x0041ec1a, 0x5, IMPLICIT_DTOR, map)
VA_COMPGEN(0x00424921, 0x5, IMPLICIT_DTOR, map)
VA_COMPGEN(0x00426cfb, 0x5, IMPLICIT_DTOR, map)
VA_COMPGEN(0x0043872a, 0x5, IMPLICIT_DTOR, TMapObjectRef_set)
VA_COMPGEN(0x0043b6c3, 0x5, IMPLICIT_DTOR, map)

// Both random-hero scans retain this 45-byte checked bitset<3> read;
// its sole call is the paired _Xran at 0x412919.
VA_COMPGEN(0x0042d1ba, 0x2d, BITSET_TEST, Bitset3)

// The map header's readers and writer (declared in GameMapHeader.h).

// A location: three bytes, x 0xff for none (0x43acf0 reads, 0x43b070 writes).
// Keep this overload visible to the victory writer, before its definition.
inline TRawOStream& operator<<(TRawOStream& stream, const TMapLoc& loc);

VA(0x0043acf0, 0x59)
inline TRawIStream& operator>>(TRawIStream& stream, TMapLoc& loc)
{
    unsigned char value;
    stream >> value;
    loc.m_x = value;
    stream >> value;
    loc.m_y = value;
    stream >> value;
    loc.m_layer = value;
    if (loc.m_x == 0xff) {
        loc.m_x = -1;
        loc.m_y = -1;
        loc.m_layer = -1;
    }
    return stream;
}

VA(0x0043ad49, 0x17d)
inline void TGameMapHeader::_readVictoryCondition(TVictoryConditionData& data, TRawIStream& stream, int version)
{
    signed char value;
    stream >> value;
    data.m_type = value;
    if (data.m_type == eVCNone)
        return;
    stream >> value;
    data.m_bAllowNormalVictory = value != 0;
    stream >> value;
    data.m_bAppliesToComputer = value != 0;
    switch (data.m_type) {
    case eVCAquireArtifact:
        if (version >= 21) {
            short artifact;
            stream >> artifact;
            data.m_aquireArtifact.m_artifact = TArtifact(artifact);
        } else {
            signed char artifact;
            stream >> artifact;
            data.m_aquireArtifact.m_artifact = TArtifact(artifact);
        }
        break;
    case eVCAccumulateCreature:
        {
            if (version >= 20) {
                short creatureType;
                stream >> creatureType;
                data.m_accumulateCreature.m_creatureType = TCreatureType(creatureType);
            } else {
                unsigned char creatureType;
                stream >> creatureType;
                data.m_accumulateCreature.m_creatureType = TCreatureType(creatureType);
                if (static_cast<unsigned char>(data.m_accumulateCreature.m_creatureType) == 0xff)
                    data.m_accumulateCreature.m_creatureType = TCreatureType(-1);
            }
            data.m_accumulateCreature.m_quantity = readValue<long>(stream);
        }
        break;
    case eVCAccumulateResource:
        {
            data.m_accumulateResource.m_resourceType = TGameResourceType(readValue<signed char>(stream));
            data.m_accumulateResource.m_quantity = readValue<long>(stream);
        }
        break;
    case eVCUpgradeTown:
        {
            stream >> data.m_upgradeTown.m_townLoc;
            data.m_upgradeTown.m_hallLevel = readValue<signed char>(stream);
            data.m_upgradeTown.m_castleLevel = readValue<signed char>(stream);
        }
        break;
    case eVCBuildHolyGrailStruct:
        stream >> data.m_buildHolyGrailStruct.m_townLoc;
        break;
    case eVCDefeatHero:
        stream >> data.m_defeatHero.m_heroLoc;
        break;
    case eVCCaptureTown:
        stream >> data.m_captureTown.m_townLoc;
        break;
    case eVCDefeatMonster:
        stream >> data.m_defeatMonster.m_monsterLoc;
        break;
    case eVCTransportArtifact:
        {
            unsigned char artifact;
            stream >> artifact;
            data.m_transportArtifact.m_artifact = TArtifact(artifact);
            stream >> data.m_transportArtifact.m_townLoc;
        }
        break;
    }
}

// The returned type temporary ends before the switch, so the signed-short
// day count can reuse its argument-slot storage, as retail does.
VA(0x0043aec6, 0x4b)
inline void TGameMapHeader::_readLossCondition(TLossConditionData& data, TRawIStream& stream, int version)
{
    data.m_type = readValue<signed char>(stream);
    switch (data.m_type) {
    case eLCLoseTown:
        stream >> data.m_loseTown.m_townLoc;
        break;
    case eLCLoseHero:
        stream >> data.m_loseHero.m_heroLoc;
        break;
    case eLCTimeExpires:
        {
            short numDays;
            stream >> numDays;
            data.m_timeExpires.m_numDays = numDays;
        }
        break;
    }
}

// Retail reuses the version argument slot for both quantity temporaries.
// Named/cast scalar forms and a shared quantity still use the data slot.
VA(0x0043af11, 0x15f)
inline void TGameMapHeader::_writeVictoryCondition(const TVictoryConditionData& data, TRawOStream& stream,
                                                   EGameVersion version)
{
    stream << static_cast<signed char>(data.m_type);
    if (data.m_type == eVCNone)
        return;
    stream << static_cast<signed char>(data.m_bAllowNormalVictory);
    stream << static_cast<signed char>(data.m_bAppliesToComputer);
    switch (data.m_type) {
    case eVCAquireArtifact:
        if (version >= GAME_VERSION_AB) {
            short artifact = data.m_aquireArtifact.m_artifact;
            stream << artifact;
        } else {
            signed char artifact = data.m_aquireArtifact.m_artifact;
            stream << artifact;
        }
        break;
    case eVCAccumulateCreature:
        {
            if (version >= GAME_VERSION_AB) {
                short creatureType = data.m_accumulateCreature.m_creatureType;
                stream << creatureType;
            } else {
                unsigned char creatureType = data.m_accumulateCreature.m_creatureType;
                stream << creatureType;
            }
            long quantity = data.m_accumulateCreature.m_quantity;
            stream << quantity;
        }
        break;
    case eVCAccumulateResource:
        {
            signed char resourceType = data.m_accumulateResource.m_resourceType;
            stream << resourceType;
            long quantity = data.m_accumulateResource.m_quantity;
            stream << quantity;
        }
        break;
    case eVCUpgradeTown:
        {
            stream << data.m_upgradeTown.m_townLoc;
            signed char level = data.m_upgradeTown.m_hallLevel;
            stream << level;
            level = data.m_upgradeTown.m_castleLevel;
            stream << level;
        }
        break;
    case eVCBuildHolyGrailStruct:
        stream << data.m_buildHolyGrailStruct.m_townLoc;
        break;
    case eVCDefeatHero:
        stream << data.m_defeatHero.m_heroLoc;
        break;
    case eVCCaptureTown:
        stream << data.m_captureTown.m_townLoc;
        break;
    case eVCDefeatMonster:
        stream << data.m_defeatMonster.m_monsterLoc;
        break;
    case eVCTransportArtifact:
        {
            unsigned char artifact = data.m_transportArtifact.m_artifact;
            stream << artifact;
            stream << data.m_transportArtifact.m_townLoc;
        }
        break;
    }
}

VA(0x0043b070, 0x43)
inline TRawOStream& operator<<(TRawOStream& stream, const TMapLoc& loc)
{
    stream << static_cast<unsigned char>(loc.m_x);
    stream << static_cast<unsigned char>(loc.m_y);
    stream << static_cast<unsigned char>(loc.m_layer);
    return stream;
}

VA(0x0043b0b3, 0x4c)
inline void TGameMapHeader::_writeLossCondition(const TLossConditionData& data, TRawOStream& stream,
                                                EGameVersion version)
{
    stream << static_cast<signed char>(data.m_type);
    switch (data.m_type) {
    case eLCLoseTown:
        stream << data.m_loseTown.m_townLoc;
        break;
    case eLCLoseHero:
        stream << data.m_loseHero.m_heroLoc;
        break;
    case eLCTimeExpires:
        stream << static_cast<short>(data.m_timeExpires.m_numDays);
        break;
    }
}

// The scalars come through readValue, as in the campaign editor's
// Complete-era copy of this reader (h3ccmped GameMapHeader.cpp), which also
// fills a missing availability with ~TPlayerMask() and reads the placeholder
// and custom-hero IDs into ints; Loki's reads into byte locals (Loki
// GameMap.cpp 1077-1121) are RoE-era. Retail shares the extraction slots
// across the reads as the value-returning reads do. Both container counts
// are read as long before their unsigned size domain (readValue<unsigned
// int> as in the twin scores lower). The first hero ID is stored, then
// compared as a byte through its field, as the writer tests it (the twin's
// byte local compares its stack slot). Keep the identity reference before
// its ID read: dropping it, or reading the name through it as the twin does,
// scores lower. Complete each custom-hero record before its map insertion
// (the twin's inline temporary scores lower). Residual: retail keeps the
// identity loop's vector base across extraction and applies the index
// afterward (h3ccmped's retail loop does the same with registers to spare).
// Reference, pointer, iterator and field-reference spellings, int or long
// counts and resize's default argument all compile alike; without the
// reference the base is loaded after the read.
VA(0x0043b0ff, 0x5c4)
inline TGameMapHeader::TGameMapHeader(TRawIStream& stream, int version)
{
    if (version >= 10) {
        m_bPlayable = readValue<signed char>(stream) != 0;
    } else {
        m_bPlayable = true;
    }
    m_dimension = readValue<long>(stream);
    m_bTwoLayer = readValue<signed char>(stream) != 0;
    stream >> m_name >> m_desc;
    m_difficulty = readValue<signed char>(stream);
    if (version >= 20) {
        m_maxHeroLevel = readValue<unsigned char>(stream);
    } else {
        m_maxHeroLevel = 0;
    }
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        TPlayerSlot& slot = m_aPlayer[player];
        slot.m_bHumanPlayable = readValue<signed char>(stream) != 0;
        slot.m_bComputerPlayable = readValue<signed char>(stream) != 0;
        slot.m_behaviorType = TPlayerInfo::TBehaviorType(readValue<signed char>(stream));
        if (version >= 8) {
            if (version >= 26) {
                slot.m_bCustomTownTypes = readValue<signed char>(stream) != 0;
            }
            if (version >= 16) {
                readBitset(stream, slot.m_townTypes);
            } else {
                std::bitset<8> townTypes;
                readBitset(stream, townTypes);
                std::copy(TBitsetIterator<8>(townTypes, 0), TBitsetIterator<8>(townTypes, 8),
                          TBitsetIterator<kNumTownTypes>(slot.m_townTypes, 0));
            }
            slot.m_bRandomTown = readValue<signed char>(stream) != 0;
        }
        if (version >= 9) {
            slot.m_bHasMainTown = readValue<signed char>(stream) != 0;
            if (slot.m_bHasMainTown) {
                if (version >= 17) {
                    slot.m_bGenerateHero = readValue<signed char>(stream) != 0;
                    slot.m_mainTownType = readValue<signed char>(stream);
                } else {
                    slot.m_mainTownType = -1;
                    slot.m_bGenerateHero = true;
                }
                stream >> slot.m_mainTownLoc;
            } else {
                slot.m_bGenerateHero = false;
            }
        }
        if (version >= 13) {
            slot.m_bRandomHero = readValue<signed char>(stream) != 0;
            slot.m_heroID = readValue<unsigned char>(stream);
            if (static_cast<unsigned char>(slot.m_heroID) != 0xff) {

                slot.m_heroPortrait = readValue<unsigned char>(stream);
                stream >> slot.m_heroName;
            }
        }
        if (version >= 17) {
            slot.m_numPlaceholders = readValue<signed char>(stream);
        } else {
            slot.m_numPlaceholders = 0;
        }
        if (version >= 18) {
            unsigned int numHeroes = readValue<long>(stream);
            slot.m_heroes.resize(numHeroes, THeroIdentity());
            for (unsigned int i = 0; i < numHeroes; i++) {
                THeroIdentity& identity = slot.m_heroes[i];
                identity.m_heroID = readValue<unsigned char>(stream);
                stream >> slot.m_heroes[i].m_name;
            }
        }
    }
    if (version < 9) {
        signed char unused;
        stream >> unused;
    }
    _readVictoryCondition(m_vcData, stream, version);
    _readLossCondition(m_lcData, stream, version);
    m_numTeams = readValue<signed char>(stream);
    if (m_numTeams > 0) {
        for (unsigned int player = 0; player < kNumPlayers; player++) {
            m_aTeam[player] = readValue<signed char>(stream);
        }
    } else {
        std::fill_n(m_aTeam, static_cast<unsigned int>(kNumPlayers), 0);
    }
    if (version >= 16) {
        readBitset(stream, m_availableHeroes);
    } else if (version >= 8) {
        std::bitset<128> availableHeroes;
        readBitset(stream, availableHeroes);
        std::copy(TBitsetIterator<128>(availableHeroes, 0), TBitsetIterator<128>(availableHeroes, 128),
                  TBitsetIterator<kNumHeroes>(m_availableHeroes, 0));
    }
    if (version >= 17) {
        unsigned int numPlaceholderHeroes = readValue<long>(stream);
        m_placeholderHeroIDs.reserve(numPlaceholderHeroes);
        for (unsigned int i = 0; i < numPlaceholderHeroes; i++) {
            THeroID heroID = THeroID(readValue<unsigned char>(stream));
            m_placeholderHeroIDs.push_back(heroID);
        }
    }
    if (version >= 25) {
        unsigned int numCustomHeroes = readValue<unsigned char>(stream);
        for (unsigned int i = 0; i < numCustomHeroes; i++) {
            std::string name;
            TPlayerMask availability;
            int heroID = readValue<unsigned char>(stream);
            int portraitID
 = readValue<unsigned char>(stream);
            if (portraitID == 0xff)
                portraitID = -1;
            stream >> name;
            if (version >= 26)
                readBitset(stream, availability);
            else
                availability = ~TPlayerMask();
            TCustomHero customHero(portraitID, name, availability);
            m_customHeroes.insert(std::map<int, TCustomHero>::value_type(heroID, customHero));
        }
    }
}

// Loki writes the header's scalars as casts straight into the stream
// (Loki GameMap.cpp 2373-2378) and its counts as cast size() calls (Loki
// RawStream.h writeContainer). Residual: the narrowing-copy iterator homes,
// and retail expands the custom-hero map's begin()/end() where the direct
// writes leave them out of line; value-taking scalar writers recover that
// expansion but have no native evidence.
VA(0x0043b6c8, 0x3ee)
inline void TGameMapHeader::write(TRawOStream& stream, EGameVersion version) const
{
    stream << static_cast<signed char>(m_bPlayable);
    stream << static_cast<long>(m_dimension);
    stream << static_cast<signed char>(m_bTwoLayer);
    stream << m_name << m_desc;
    stream << static_cast<signed char>(m_difficulty);
    if (version >= GAME_VERSION_AB)
        stream << static_cast<unsigned char>(m_maxHeroLevel);
    for (unsigned int player = 0; player < kNumPlayers; player++) {
        const TPlayerSlot& slot = m_aPlayer[player];
        stream << static_cast<signed char>(slot.m_bHumanPlayable);
        stream << static_cast<signed char>(slot.m_bComputerPlayable);
        stream << static_cast<signed char>(slot.m_behaviorType);
        if (version >= GAME_VERSION_SOD)
            stream << static_cast<signed char>(slot.m_bCustomTownTypes);
        if (version >= GAME_VERSION_AB) {
            writeBitset(stream, slot.m_townTypes);
        } else {
            std::bitset<8> townTypes;
            std::copy(TConstBitsetIterator<kNumTownTypes>(slot.m_townTypes, 0),
                      TConstBitsetIterator<kNumTownTypes>(slot.m_townTypes, 8), TBitsetIterator<8>(townTypes, 0));
            writeBitset(stream, townTypes);
        }
        stream << static_cast<signed char>(slot.m_bRandomTown);
        if (version >= GAME_VERSION_AB) {
            stream << static_cast<signed char>(slot.m_bHasMainTown);
            if (slot.m_bHasMainTown) {
                stream << static_cast<signed char>(slot.m_bGenerateHero);
                stream << static_cast<signed char>(slot.m_mainTownType);
                stream << slot.m_mainTownLoc;
            }
        } else {
            stream << static_cast<signed char>(slot.m_bHasMainTown);
            if (slot.m_bHasMainTown)
                stream << slot.m_mainTownLoc;
        }
        stream << static_cast<signed char>(slot.m_bRandomHero);
        stream << static_cast<unsigned char>(slot.m_heroID);
        if (static_cast<unsigned char>(slot.m_heroID) != 0xff) {
            stream << static_cast<signed char>(slot.m_heroPortrait);
            stream << slot.m_heroName;
        }
        if (version >= GAME_VERSION_AB) {
            stream << static_cast<signed char>(slot.m_numPlaceholders);
            stream << static_cast<long>(slot.m_heroes.size());
            for (std::vector<THeroIdentity>::const_iterator pHero = slot.m_heroes.begin();
                 pHero != slot.m_heroes.end(); ++pHero) {
                stream << static_cast<unsigned char>(pHero->m_heroID);
                stream << pHero->m_name;
            }
        }
    }
    _writeVictoryCondition(m_vcData, stream, version);
    _writeLossCondition(m_lcData, stream, version);
    stream << static_cast<signed char>(m_numTeams);
    if (m_numTeams > 0) {
        for (unsigned int player = 0; player < kNumPlayers; player++)
            stream << static_cast<signed char>(m_aTeam[player]);
    }
    if (version >= GAME_VERSION_AB) {
        writeBitset(stream, m_availableHeroes);
    } else {
        std::bitset<128> availableHeroes;
        std::copy(TConstBitsetIterator<kNumHeroes>(m_availableHeroes, 0),
                  TConstBitsetIterator<kNumHeroes>(m_availableHeroes, 128), TBitsetIterator<128>(availableHeroes, 0));
        writeBitset(stream, availableHeroes);
    }
    if (version >= GAME_VERSION_AB) {
        stream << static_cast<long>(m_placeholderHeroIDs.size());
        for (std::vector<THeroID>::const_iterator pHeroID = m_placeholderHeroIDs.begin();
             pHeroID != m_placeholderHeroIDs.end(); ++pHeroID)
            stream << static_cast<unsigned char>(*pHeroID);
    }
    if (version >= GAME_VERSION_SOD) {
        stream << static_cast<unsigned char>(m_customHeroes.size());
        for (std::map<int, TCustomHero>::const_iterator pHero = m_customHeroes.begin(); pHero != m_customHeroes.end();
             ++pHero) {
            stream << static_cast<unsigned char>(pHero->first);
            stream << static_cast<unsigned char>(pHero->second.m_portrait);
            stream << pHero->second.m_name;
            writeBitset(stream, pHero->second.m_availability);
        }
    }
}
