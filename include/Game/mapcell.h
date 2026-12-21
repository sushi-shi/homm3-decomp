#ifndef HOMM3_MAPCELL_H
#define HOMM3_MAPCELL_H

#include "playercount.h"
#include "terrainmask.h"
#include "mapobjectindex.h"
#include "objectmask.h"
#include "objnames.h"

#include <string>
#include <vector>

#include "armygrp.h"
#include "artifact.h"
#include "heroid.h"
#include "herospec.h"
#include "primaryskill.h"
#include "secondaryskill.h"
#include "struct.h"
#include "terrain_type.h"

class BlackBoxData;
struct type_creature_bank;
struct type_university;

#include "adventureobjecttype.h"

// The ten-bit x and y fields can hold 255. The signed four-bit z
// field keeps only the low four bits.
//
//   missing point       x     y    z
//   NO_PATH_POINT     255   255   -1   no gate exit or adjacent monster
//   NO_MAP_LOCATION    -1    -1   -1   no hero position or puzzle guess
//
// The victory reader converts 0xff to -1 before testing for any town.
#define NO_PATH_POINT \
    type_point(NO_MAP_COORDINATE, NO_MAP_COORDINATE, NO_MAP_COORDINATE)
#define NO_MAP_LOCATION type_point(-1, -1, -1)

// Saves before version 25 pack these fields differently. On load,
// convert_extra_info copies them into the current extraInfo layout.
struct LegacyArtifactInfo {
public:
    signed long price : 4;
    TCreatureType guard : 8;
    EGameResource resource_price : 4;
    unsigned long guard_qty : 15;
    unsigned long custom : 1;
};

struct LegacySkeletonInfo {
public:
    unsigned long id : 5;
    unsigned long unused : 1;
    unsigned long artifact : 7;
    unsigned long has_treasure : 1;
    unsigned long : 18;
};

struct LegacyMonsterInfo {
public:
    unsigned long qty : 12;
    signed long disposition : 5;
    unsigned long never_flee : 1;
    unsigned long dont_grow : 1;
    unsigned long index : 12;
    unsigned long custom : 1;
};

// The old pyramid stored the visitor mask and spell one bit lower.
struct LegacyPyramidInfo {
public:
    unsigned long guarded : 1;
    unsigned long unused : 3;
    unsigned long visited_bits : 8;
    SpellID spell : 8;
    unsigned long : 12;
};

struct LegacyTreasureInfo {
public:
    TArtifact artifact : 8;
    unsigned long is_artifact : 1;
    unsigned long gold_amount : 4;
    unsigned long : 19;
};

struct LegacyWagonInfo {
public:
    unsigned long resource_amount : 5;
    unsigned long visited_bits : 8;
    unsigned long full : 1;
    unsigned long has_artifact : 1;
    TArtifact artifact : 8;
    EGameResource resource : 4;
    unsigned long : 5;
};

struct LegacyTombInfo {
public:
    unsigned long full : 1;
    unsigned long unused : 4;
    unsigned long visited_bits : 8;
    TArtifact artifact : 8;
    unsigned long : 11;
};

struct ShipyardInfo {
public:
    enum { NO_BOAT = 0xff };
    signed int owner : 8;
    unsigned int boatX : 8;
    unsigned int boatY : 8;
    unsigned int unused : 8;
};

// Monster records trade four bits of the old twelve-bit index for
// fractional growth. The custom flag stays at bit 31.
struct MonsterInfo {
public:
    unsigned int qty : 12;
    int disposition : 5;
    unsigned int never_flee : 1;
    unsigned int dont_grow : 1;
    unsigned int index : 8;
    // The weekly growth's fraction in sixteenths of a creature: PerWeek
    // grows (qty << 4) + this by a tenth and keeps the low four bits.
    unsigned int m_growthRemainder : 4;
    unsigned int custom : 1;
};

// A treasure chest holds an artifact or a multiple of 500 gold.
struct TreasureInfo {
public:
    TArtifact artifact : 10;
    unsigned int is_artifact : 1;
    unsigned int gold_amount : 4;
};

enum ScholarAwards {
    const_scholar_primary_skill = 0,
    const_scholar_secondary_skill = 1,
    const_scholar_spell = 2
};

// Only the field selected by award_type applies.
struct ScholarInfo {
public:
    ScholarAwards award_type : 3;
    TPrimarySkill primary_skill : 3;
    TSecondarySkill secondary_skill : 7;
    SpellID spell : 10;
};

struct ShrineInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    SpellID spell : 10;
};

enum ArtifactPrices {
    const_free_artifact = 0,
    const_artifact_costs_2000 = 1,
    const_artifact_requires_wisdom = 2,
    const_artifact_requires_leadership = 3,
    const_artifact_costs_2500 = 4,
    const_artifact_costs_3000 = 5,
    const_artifact_defended = 6
};

// Water wheels also store gold in units of 500.
struct WaterWheelInfo {
public:
    unsigned int amount : 5;
    unsigned int visited_bits : 8;
};

struct WindMillInfo {
public:
    EGameResource resource : 4;
    unsigned int unused : 1;
    unsigned int visited_bits : 8;
    unsigned int amount : 4;
};

struct LeanToInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    unsigned int amount : 4;
    unsigned int resource : 4;
};

struct MagicSpringInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    unsigned int full : 1;
};

struct MysticGardenInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    EGameResource resource : 4;
    unsigned int full : 1;
};

struct TombInfo {
public:
    unsigned int full : 1;
    unsigned int unused : 4;
    unsigned int visited_bits : 8;
    TArtifact artifact : 10;
};

struct WitchHutInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    TSecondarySkill skill : 7;
};

// The Fountain of Fortune can change luck by -1 through +3.
struct FountainOfFortuneInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    int luck_bonus : 4;
};

// Many objects share this id and visited-player mask. Custom treasures
// use the high thirteen bits for their flag and index.
struct MapIdInfo {
public:
    unsigned int id : 5;
    unsigned int visited_bits : 8;
    unsigned int unused : 6;
    unsigned int custom_index : 12;
    unsigned int custom : 1;
};

// Index into BlackBoxList for Pandora's Box.
struct BlackBoxInfo {
public:
    unsigned int index : 10;
};

struct EventInfo {
public:
    unsigned int index : 10;
    unsigned int allow_player : 8;
    unsigned int allow_computer : 1;
    unsigned int cancel_after_visit : 1;
};

struct CustomMapArtifactInfo {
public:
    unsigned int unused : 19;
    unsigned int index : 12;
    unsigned int custom : 1;
};

struct CustomSpellScrollInfo {
public:
    unsigned int spell : 8;
    unsigned int unused : 11;
    unsigned int index : 12;
    unsigned int custom : 1;
};

struct type_pyramid_info {
public:
    unsigned int guarded : 1;
    unsigned int unused : 4;
    unsigned int visited_bits : 8;
    SpellID spell : 8;
};

struct WagonInfo {
    unsigned int resource_amount : 5;
    unsigned int visited_bits : 8;
    unsigned int full : 1;
    unsigned int has_artifact : 1;
    TArtifact artifact : 10;
    EGameResource resource : 4;
};

// The Corpse object keeps the artifact id even when empty, using -1.
struct SkeletonInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    TArtifact artifact : 10;
    unsigned int has_treasure : 1;
};

// A ninth guard bit in the expansion takes one bit from the quantity.
struct MapArtifactInfo {
public:
    ArtifactPrices price : 4;
    TCreatureType guard : 9;
    EGameResource resource_price : 4;
    unsigned int guard_qty : 14;
    unsigned int custom : 1;
};

enum WiseTreePrices {
    const_tree_wants_nothing = 0,
    const_tree_wants_gold,
    const_tree_wants_gems,
    const_tree_price_count
};

struct WiseTreeInfo {
    unsigned int id : 5;
    unsigned int visited_bits : 8;
    WiseTreePrices price : 3;
};

struct type_creature_bank_info {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    unsigned int index : 12;
    unsigned int empty : 1;
};

struct CustomResourceInfo {
public:
    unsigned int qty : 19;
    unsigned int index : 12;
    unsigned int custom : 1;
};

struct type_university_info {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    unsigned int index : 12;
};

enum SeaChestRewardTypes {
    const_sea_chest_nothing = 0,
    const_sea_chest_gold = 1,
    const_sea_chest_artifact = 2
};

struct SeaChestInfo {
public:
    SeaChestRewardTypes reward : 3;
    TArtifact artifact : 10;
};

// Map cells and objects share a single word of type-specific data.
struct ExtraInfoUnion {
public:
    // Campfires use extraInfo directly.
    union {
        unsigned long extraInfo;
        MapIdInfo item_id;
        struct FountainOfFortuneInfo fountain_of_fortune_info;
        ShipyardInfo shipyard_info;
        BlackBoxInfo black_box_info;
        MapArtifactInfo artifact_info;
        type_creature_bank_info creature_bank_info;
        CustomMapArtifactInfo custom_artifact_info;
        EventInfo event_info;
        LeanToInfo lean_to_info;
        struct MagicSpringInfo magic_spring_info;
        MonsterInfo monster_info;
        MysticGardenInfo mystic_garden_info;
        type_pyramid_info pyramid_info;
        CustomResourceInfo custom_resource_info;
        ScholarInfo scholar_info;
        SeaChestInfo sea_chest_info;
        SkeletonInfo skeleton_info;
        ShrineInfo shrine_info;
        CustomSpellScrollInfo custom_spell_scroll_info;
        TreasureInfo treasure_info;
        WiseTreeInfo tree_info;
        type_university_info university_info;
        WagonInfo wagon_info;
        TombInfo tomb_info;
        WaterWheelInfo water_wheel_info;
        WindMillInfo wind_mill_info;
        struct WitchHutInfo witch_hut_info;
    };

    // Custom pickups share a flag and an index into CustomTreasureList.
    //
    //     bits      31 | 30..19 | 18..8  | 7..0
    //     artifact   1 | index  |    unused
    //     scroll     1 | index  | unused | spell
    //     resource   1 | index  |   qty (19 bits)
    bool IsCustomized() const;
    TCreatureType GetArtifactDefender() const;
    ArtifactPrices GetArtifactPrice() const;
    bool IsDefendedArtifact() const;
    enum EGameResource GetArtifactResourceCost() const;
    short GetBankBalance() const;
    short GetBankGuardCount() const;
    BlackBoxData* get_black_box() const;
    short GetCampfireSize() const;
    enum EGameResource GetCampfireResource() const;
    type_creature_bank& get_creature_bank() const;
    void clear_visited_bits();
    short GetItemId() const;
    short get_custom_index() const;
    bool PlayerKnowsCell(short player) const;
    void SetCellVisited(short player);
    void FillGarden(EGameResource resource);
    bool GardenIsFull() const;
    enum EGameResource GetGardenResource() const;
    void SetGarden(short id, EGameResource resource);
    void SetGardenEmpty();
    void ClearLeanTo();
    short GetLeanToAmount() const;
    EGameResource GetLeanToResource() const;
    void SetLeanTo(short id, short amount, EGameResource resource);
    bool MagicSpringIsFull() const;
    void FillMagicSpring(bool full);
    void SetMagicSpring(short id, bool full);
    SpellID get_pyramid_spell() const;
    bool pyramid_is_guarded() const;
    void set_pyramid(bool guards, SpellID new_spell);
    ScholarAwards GetScholarAward() const;
    TPrimarySkill GetScholarPrimarySkill() const;
    TSecondarySkill GetScholarSecondarySkill() const;
    SpellID GetScholarSpell() const;
    void SetScholar(ScholarAwards award, TPrimarySkill primary,
                    TSecondarySkill secondary, SpellID spell);
    SeaChestRewardTypes GetSeaChestReward() const;
    TArtifact GetSeaChestArtifact() const;
    SpellID GetShrineSpell() const;
    bool SkeletonHasTreasure() const;
    TArtifact GetSkeletonArtifact() const;
    void SetSkeleton(int id, bool has_treasure, TArtifact artifact);
    TArtifact GetTreasureArtifact() const;
    short GetTreasureSize() const;
    bool TreasureIsArtifact() const;
    WiseTreePrices GetTreePrice() const;
    bool PlayerKnowsTree(short player) const;
    void SetTreeVisited(short player);
    long get_university_index() const;
    type_university* get_university() const;
    void EmptyWagon();
    short GetWagonAmount() const;
    TArtifact GetWagonArtifact() const;
    enum EGameResource GetWagonResource() const;
    bool WagonHasArtifact() const;
    bool WagonIsFull() const;
    void SetWagon(EGameResource resource, short amount);
    void SetWagon(TArtifact artifact);
    void empty_tomb();
    TArtifact get_tomb_artifact() const;
    bool tomb_is_full() const;
    void set_tomb(TArtifact artifact);
    short get_wheel_gold() const;
    void set_wheel_gold(short amount);
    short get_windmill_amount() const;
    enum EGameResource get_windmill_resource() const;
    void set_windmill(enum EGameResource resource, short amount);
    TSecondarySkill get_witch_skill() const;
    void set_witch_skill(TSecondarySkill skill);
};

class TreasureData {
public:
    std::string Message;
    bool HasCustomGuardians;
    armyGroup Guardians;

    TreasureData() : HasCustomGuardians(false) {}
};

// Pandora's boxes store a list of these pairs. A Seer's Hut awards one.
struct SecondarySkillData {
public:
    TSecondarySkill type;
    TSkillMastery level;
};

class BlackBoxData : public TreasureData {
public:
    typedef std::vector<SecondarySkillData> TSecSkillList;
    typedef std::vector<TArtifact> TArtifactList;
    typedef std::vector<SpellID> TSpellList;

    bool HasCustomTreasure;
    int ExperienceBonus;
    int ManaBonus;
    char MoraleBonus;
    char LuckBonus;
    int ResQty[NUM_RESOURCES];
    char PrimarySkillBonus[kNumPrimarySkills];
    TSecSkillList SecondarySkills;
    TArtifactList Artifacts;
    TSpellList Spells;
    armyGroup Creatures;

    BlackBoxData() : HasCustomTreasure(false) {}
};

class TAbstractFile;

class TTimedEvent {
public:
    std::string Message;
    int ResQty[NUM_RESOURCES];
    unsigned char PlayerFlags;
    unsigned char m_applyToHuman;
    unsigned char ApplyToComputer;
    unsigned short FirstTime;
    unsigned short Interval;
    // Map and save versions gate the flag for human players separately.
    int Read(TAbstractFile* infile, int mapVersion);
    int Save(TAbstractFile* outfile);
    int Load(TAbstractFile* infile, int saveVersion);
};

class TTownEvent : public TTimedEvent {
public:
    char TownNum;
    __int64 BuildBuildings;
    unsigned short generatorBonuses[kNumCreatureTypesPerTown];

    TTownEvent() { BuildBuildings = 0; }
    int Read(TAbstractFile* infile, int mapVersion);
    int Save(TAbstractFile* outfile);
    int Load(TAbstractFile* infile, int saveVersion);
};

class TObjectType;
int __fastcall Random(int min, int max);

class CObjectType {
public:
    std::string ImageName;
    char Width;
    char Height;
    std::bitset<OBJECT_MASK_CELLS> PlacementMask;
    std::bitset<OBJECT_MASK_CELLS> PassableMask;
    std::bitset<OBJECT_MASK_CELLS> ShadowMask;
    std::bitset<OBJECT_MASK_CELLS> TriggerMask;

    // Offsets increase left and up from the bottom right cell at bit 47.
    //
    //               x offset  7  6  5  4  3  2  1  0
    //     y offset 5           0  1  2  3  4  5  6  7
    //              4           8  9 10 11 12 13 14 15
    //              3          16 17 18 19 20 21 22 23
    //              2          24 25 26 27 28 29 30 31
    //              1          32 33 34 35 36 37 38 39
    //              0          40 41 42 43 44 45 46 47
    static unsigned _getBitPos(unsigned x, unsigned y)
    {
        return (OBJECT_MASK_HEIGHT - y) * OBJECT_MASK_WIDTH - x - 1;
    }
    CObjectType();
    CObjectType(const TObjectType& source);
    // Template selection uses this terrain mask. Map files omit it.
    TTerrainMask m_recommendedTerrainMask;
    TAdventureObjectType Type;
    int Extra;
    bool IsUnderlay;
    // The template gets an index when first added to the map. Until
    // then this is -1. Objects copy the index into TypeID.
    CachedObjectTypeIndex m_mapTypeId;
};

class CObject : public ExtraInfoUnion {
public:
    unsigned char x;
    unsigned char y;
    unsigned char z;
    MapObjectTypeIndex TypeID;
    unsigned char frameOffset;
    void FindTrigger(int& result_x, int& result_y) const;
    type_point get_trigger() const;
    CObjectType* get_object_type_ptr() const;
    TAdventureObjectType get_type() const;

    CObject()
        : x(NO_MAP_COORDINATE), y(NO_MAP_COORDINATE), z(NO_MAP_COORDINATE)
    {
        extraInfo = 0xffffffff;
        frameOffset = static_cast<unsigned char>(Random(0, 255));
    }

    CObject(unsigned char _x, unsigned char _y, unsigned char _z,
            unsigned long _extraInfo)
        : x(_x), y(_y), z(_z)
    {
        extraInfo = _extraInfo;
        frameOffset = static_cast<unsigned char>(Random(0, 255));
    }
};

// Map cells occupy 38 bytes each. The vector begins at offset 14.
#pragma pack(push, 1)
class NewmapCell : public ExtraInfoUnion {
public:
    // The tileset and index fields share two signed 32-bit words.
    // The second word has two unused bytes after RoadIndex.
    TTerrainType GroundSet : 8;
    int GroundIndex : 8;
    TRiverType RiverSet : 8;
    int RiverIndex : 8;
    TRoadType RoadSet : 8;
    int RoadIndex : 8;
    // cellFlags from bit 0. Bits 0 to 5 hold the map file's flip bits
    // in the same positions.
    //
    //      15    13 12 11 10  9  8  7  6  5  4  3  2  1  0
    //     +--------+--+--+--+--+--+--+--+--+--+--+--+--+--+
    //     | unused |tr|sh|--|cs|bl|an|pa|dv|dh|rv|rh|gv|gh|
    //     +--------+--+--+--+--+--+--+--+--+--+--+--+--+--+
    //
    // gh gv, rh rv, dh dv: the ground, river and road image is flipped
    // horizontally or vertically. pa passable, an animated, bl blocked,
    // cs coast, sh a boat site the AI can afford during its search,
    // tr trigger, -- unused.
    union {
        struct {
            unsigned short GroundFlippedHorizontal : 1;
            unsigned short GroundFlippedVertical : 1;
            unsigned short RiverFlippedHorizontal : 1;
            unsigned short RiverFlippedVertical : 1;
            unsigned short RoadFlippedHorizontal : 1;
            unsigned short RoadFlippedVertical : 1;
            unsigned short Passable : 1;
            unsigned short Animated : 1;
            unsigned short IsBlocked : 1;
            unsigned short IsBeachBorder : 1;
            unsigned short unused_bit : 1;
            unsigned short can_build_ship : 1;
            unsigned short is_trigger : 1;
        };
        unsigned short cellFlags;
    };
    // Each object covering this square contributes one entry.
    //
    //     0          2           3          4
    //     +----------+-----+-----+----------+
    //     |  object  |  Y  |  X  |  height  |
    //     +----------+-----+-----+----------+
    //                 7..4  3..0
    //
    // Byte offsets above, bits of byte 2 below. X and Y count cells
    // left and up from the object's origin, the bottom right cell of
    // its footprint. StampObject keeps each list sorted by height,
    // lowest first; underlays have height 0.
    struct TObjectCell {
        DrawObjectIndex ObjectIndex;
        char CellX : 4;
        char CellY : 4;
        char Height;

        TObjectCell(DrawObjectIndex index, int cellX, int cellY, char height)
            : ObjectIndex(index), CellX(cellX), CellY(cellY), Height(height) {}

        CObject* get_object() const;
    };
    typedef std::vector<TObjectCell> TObjectCellList;
    TObjectCellList ObjectCellList;
    // loadMapLayer widens the serialized unsigned short into this enum.
    TAdventureObjectType type;
    // The subtype depends on type (creature, resource, garrison, etc.).
    short objectIndex;
    CellObjectRef placedObject;

    NewmapCell()
    {
        GroundSet = eTerrainDirt;
        GroundIndex = 0;
        RiverSet = eRiverNone;
        RiverIndex = 0;
        RoadSet = eRoadNone;
        RoadIndex = 0;
        cellFlags = 0;
        type = NOTHING;
        objectIndex = -1;
        extraInfo = 0;
    }
    TAdventureObjectType get_special_terrain() const;
    const bool HasTriggerableEvent() const;
    static TSpecialTerrainType spellMasteryTerrain(TAdventureObjectType terrain);
    TSpecialTerrainType get_special_magic_terrain() const;
    TArtifact GetArtifactIndex() const;
    TCreatureType GetCreatureType() const;
    THeroID GetHeroId() const;
    NewmapCell* get_trigger_cell();
    bool is_diggable() const;
    TAdventureObjectType get_map_object() const;
    unsigned long get_map_extraInfo() const;
    bool cell_is_trigger() const;

    // On water, these are the only triggers a hero on foot can target
    // directly. The cursor and route search must agree.
    bool isWaterTargetOnFoot() const
    {
        return is_trigger && (type == HERO || type == BOAT || type == SHIPWRECK);
    }
};
#pragma pack(pop)

class MonsterData {
public:
    std::string Message;
    int ResQty[NUM_RESOURCES];
    TArtifact Artifact;

    MonsterData() { Artifact = eArtifactNone; }
};

// Upgrade a cell from a save made before version 25.
void convert_extra_info(NewmapCell* cell, int saveVersion);

class CSprite;
class TSeerHut;
class type_quest_guard;
struct t_hero_placeholder;
struct type_random_generator;
class type_quest;

class NewfullMap {
    std::vector<CObjectType> ObjectTypes;
    std::vector<CObject> Objects;
    std::vector<CSprite*> Sprites;

    void setObjectType(CObject* object, TAdventureObjectType objectType,
                       int subtype, int terrain);
    MapObjectTypeIndex nextObjectTypeIndex() const
    {
        return MapObjectTypeIndex(static_cast<unsigned short>(ObjectTypes.size()));
    }

public:
    std::vector<TreasureData> CustomTreasureList;
    std::vector<MonsterData> CustomMonsterList;
    std::vector<BlackBoxData> BlackBoxList;
    std::vector<TSeerHut> SeerHutList;
    std::vector<type_quest_guard> m_questGuardList;
    std::vector<TTimedEvent> TimedEventList;
    std::vector<TTownEvent> TownEventList;
    std::vector<t_hero_placeholder> m_heroPlaceholders;
    // Quest guards and Seer's Huts share these quests. Close deletes them.
    std::vector<type_quest*> m_quests;
    std::vector<type_random_generator> m_randomDwellings;

private:
    NewmapCell* cellData;
    int Size;
    bool HasTwoLevels;

public:
    // Templates from objects.txt, grouped by object class.
    std::vector<CObjectType> m_objectTypeTemplates[ADVENTURE_OBJECT_TRAIT_COUNT];
    int GetMapSize() const;
    const NewmapCell* cell(int x, int y, int z) const;
    NewmapCell* cell(int x, int y, int z);
    NewmapCell* cell(type_point point);
    int GetNumLevels();

private:
    const NewmapCell* zCell(int x, int y, int z) const;
    NewmapCell* zCell(int x, int y, int z);

public:
    int Load(TAbstractFile* infile, int size, bool two_layers,
             int saveVersion);
    int Save(TAbstractFile* outfile, int size, bool two_layers);
    int Read(TAbstractFile* infile, int size, bool two_layers,
             int mapVersion);

private:
    int readMapObjects(TAbstractFile* infile, int mapVersion);
    int loadMapObjects(TAbstractFile* infile);
    void update_shipyards();

public:
    // Quest guards first appear in save version 25.
    void load_quest_guards(TAbstractFile* infile, int saveVersion);
    // Map and save readers assign IDs to the base templates after
    // loading this map's object types.
    void set_base_type_ids();
    void update_random_generators();
    int readObjectType(TAbstractFile* infile, CObjectType& tempObjectType);
    int saveObjectType(TAbstractFile* outfile, CObjectType& tempObjectType);
    int loadObjectType(TAbstractFile* infile, CObjectType& tempObjectType);
    int saveObject(TAbstractFile* outfile, CObject& tempObject);
    int loadObject(TAbstractFile* infile, CObject& tempObject);

private:
    void Init(int size, bool two_layers);
    void Close();
    // Returns the number of cells read.
    int readMapLayer(TAbstractFile* infile, int size, int layer);
    int saveMapObjects(TAbstractFile* outfile);
    int loadMapLayer(TAbstractFile* infile, int size, int layer,
                     int saveVersion);

public:
    int readTreasureData(TAbstractFile* infile, TreasureData* treasure);
    int saveBlackBox(TAbstractFile* outfile, BlackBoxData& thisBox);
    int saveTreasureData(TAbstractFile* outfile, TreasureData& thisTreasure);
    int saveMonsterData(TAbstractFile* outfile, MonsterData& thisMonster);

private:
    int saveMapLayer(TAbstractFile* outfile, int size, int layer);

public:
    int loadBlackBoxList(TAbstractFile* infile, int saveVersion);
    int loadBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                     int saveVersion);
    int loadMonsterList(TAbstractFile* infile);
    int LoadSeerList(TAbstractFile* infile, int saveVersion);
    int SaveSeerList(TAbstractFile* outfile);
    void save_quest_guards(TAbstractFile* outfile);
    int readTimedEventList(TAbstractFile* infile, int mapVersion);
    int loadTimedEventList(TAbstractFile* infile, int saveVersion);
    int saveTimedEventList(TAbstractFile* outfile);
    int saveTownEventList(TAbstractFile* outfile);
    int saveBlackBoxList(TAbstractFile* outfile);
    int saveTreasureList(TAbstractFile* outfile);
    int loadTreasureData(TAbstractFile* infile, TreasureData& thisTreasure);
    int saveMonsterList(TAbstractFile* outfile);
    int loadMonsterData(TAbstractFile* infile, MonsterData& thisMonster);
    int loadTownEventList(TAbstractFile* infile, int saveVersion);
    int readArtifactData(TAbstractFile* infile, CObject* artifactObject);
    int readResourceData(TAbstractFile* infile, CObject* resourceObject);
    int readBoatData(TAbstractFile* infile, CObject* boatObject);
    int readGeneratorData(TAbstractFile* infile, CObject* generatorObject);
    int readSpellScrollData(TAbstractFile* infile, CObject* scrollObject);
    int readHolyGrailData(TAbstractFile* infile, CObject* grailObject);
    int readShrineData(TAbstractFile* infile, CObject* shrineObject);
    int readShipyardData(TAbstractFile* infile, CObject* shipyardObject);
    // The map version determines the width of creature ids.
    int readBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                     int mapVersion);
    int readBlackBoxData(TAbstractFile* infile, CObject* blackboxObject,
                         int mapVersion);
    int readEventData(TAbstractFile* infile, CObject* eventObject,
                      int mapVersion);
    int readMonsterData(TAbstractFile* infile, CObject* monsterObject);
    int readScholarData(TAbstractFile* infile, CObject* scholarObject);
    int readSeerData(TAbstractFile* infile, CObject* seerObject);
    void read_hero_placeholder(TAbstractFile* infile, CObject* tempObject);
    void read_random_generator(TAbstractFile* infile, CObject* object);
    void read_randomly_aligned_generator(TAbstractFile* infile, CObject* object);
    void read_randomly_leveled_generator(TAbstractFile* infile, CObject* object);
    void read_quest_guard(TAbstractFile* infile, CObject* tempObject);
    int readObject(TAbstractFile* infile, CObject& tempObject, int mapVersion);
    int readTownData(TAbstractFile* infile, CObject* townObject,
                     int mapVersion);
    int readHeroData(TAbstractFile* infile, CObject* heroObject,
                     int mapVersion);
    int readGarrisonData(TAbstractFile* infile, CObject* garrisonObject,
                         int mapVersion);
    // Removing an object can expose another one on the same square.
    void CalculateCellExtra(NewmapCell& thisCell, bool bSetExtraInfo);
    int readSignData(TAbstractFile* infile, CObject* signObject);
    int readMineData(TAbstractFile* infile, CObject* mineObject);
    int readAbandonedMineData(TAbstractFile* infile, CObject* mineObject);
    int loadTreasureList(TAbstractFile* infile);

private:
    void calc_cell_extra(NewmapCell& thisCell, bool bSetExtraInfo);

public:
    // Notify active quests of defeated heroes and monster stacks.
    void hero_defeated(THeroID heroId, int player);
    void monster_defeated(type_point point, int player);
    // EarlySetup reads the base templates from objects.txt once.
    void read_base_types();
    // Select the template before adding and stamping the new object.
    void addObject(CObject object, TAdventureObjectType objectType,
                   int subtype, int terrain);
    MapObjectTypeIndex addObjectType(const CObjectType& type);

    CObject* findObject(CellObjectRef ref);
    CObject& objectAt(PlacedObjectId id)
    {
        assert(id.m_row >= 0 && id.m_row < Objects.size());
        return Objects[id.m_row];
    }
    CObjectType& objectTypeAt(MapObjectTypeIndex id)
    {
        assert(id.m_row < ObjectTypes.size());
        return ObjectTypes[id.m_row];
    }
    CSprite* spriteAt(MapObjectTypeIndex id) const
    {
        assert(id.m_row < Sprites.size());
        return Sprites[id.m_row];
    }
    CObjectType* get_type(TAdventureObjectType objectType, int extra);
    NewfullMap();
    ~NewfullMap();
    void StampObject(NewmapCell& thisCell, NewmapCell::TObjectCell& objCell);
    void GenerateHeightMap(const CObjectType& type,
                           char (&map)[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT]);
    int placeObjects();
    int PlaceObject(PlacedObjectId id, bool setExtraInfo);
};

inline int NewfullMap::GetNumLevels() { return HasTwoLevels + 1; }

inline const NewmapCell* NewfullMap::zCell(int x, int y, int z) const
{
    return cellData + x + y * Size + z * Size * Size;
}

// zCell expects valid coordinates.
inline NewmapCell* NewfullMap::zCell(int x, int y, int z)
{
    return cellData + x + y * Size + z * Size * Size;
}

inline const NewmapCell* NewfullMap::cell(int x, int y, int z) const
{
    return zCell(x, y, z);
}

inline NewmapCell* NewfullMap::cell(int x, int y, int z)
{
    return zCell(x, y, z);
}

inline NewmapCell* NewfullMap::cell(type_point point)
{
    return zCell(point.x, point.y, point.z);
}

// Both adventure views draw a placed object with the sprite belonging
// to its type. These references only live for one drawing operation.
struct MapObjectImage {
    const CObject& object;
    const CObjectType& type;
    CSprite* sprite;

    MapObjectImage(NewfullMap& map, DrawObjectIndex index)
        : object(map.objectAt(index.id())),
          type(map.objectTypeAt(object.TypeID)),
          sprite(map.spriteAt(object.TypeID)) {}

    int frame(int animationCounter) const;
};

inline bool ExtraInfoUnion::PlayerKnowsCell(short player) const
{
    if (player >= 0 && player < kNumPlayers)
        return (item_id.visited_bits & (1 << player)) != 0;
    return false;
}

inline bool ExtraInfoUnion::IsCustomized() const { return artifact_info.custom; }

inline TCreatureType ExtraInfoUnion::GetArtifactDefender() const
{
    return static_cast<TCreatureType>(artifact_info.guard);
}

inline ArtifactPrices ExtraInfoUnion::GetArtifactPrice() const
{
    return static_cast<ArtifactPrices>(artifact_info.price);
}

inline enum EGameResource ExtraInfoUnion::GetArtifactResourceCost() const
{
    return artifact_info.resource_price;
}

inline bool ExtraInfoUnion::IsDefendedArtifact() const
{
    return artifact_info.price == const_artifact_defended;
}

// A campfire stores the resource in the low four bits and the amount above it.
inline short ExtraInfoUnion::GetCampfireSize() const { return static_cast<short>(extraInfo >> 4); }

inline enum EGameResource ExtraInfoUnion::GetCampfireResource() const
{
    return EGameResource(extraInfo & 0xf);
}

inline void ExtraInfoUnion::clear_visited_bits() { item_id.visited_bits = 0; }

// Custom treasure indexes use twelve bits. Monsters have a separate
// eight-bit index in MonsterInfo.
inline short ExtraInfoUnion::get_custom_index() const { return custom_resource_info.index; }

inline short ExtraInfoUnion::GetItemId() const { return item_id.id; }

inline void ExtraInfoUnion::SetLeanTo(short id, short amount, EGameResource resource)
{
    lean_to_info.id = id;
    lean_to_info.amount = amount;
    lean_to_info.resource = resource;
}

// The lean-to stores an unsigned resource id.
inline short ExtraInfoUnion::GetLeanToAmount() const { return lean_to_info.amount; }

inline EGameResource ExtraInfoUnion::GetLeanToResource() const
{
    return EGameResource(lean_to_info.resource);
}

inline bool ExtraInfoUnion::MagicSpringIsFull() const { return magic_spring_info.full; }

inline void ExtraInfoUnion::FillMagicSpring(bool full) { magic_spring_info.full = full; }

inline void ExtraInfoUnion::FillGarden(enum EGameResource resource)
{
    mystic_garden_info.resource = resource;
    mystic_garden_info.full = 1;
}

inline bool ExtraInfoUnion::GardenIsFull() const { return mystic_garden_info.full; }

inline enum EGameResource ExtraInfoUnion::GetGardenResource() const
{
    return static_cast<EGameResource>(mystic_garden_info.resource);
}

inline void ExtraInfoUnion::SetGarden(short id, EGameResource resource)
{
    mystic_garden_info.id = id;
    mystic_garden_info.resource = resource;
    mystic_garden_info.full = 1;
}

inline void ExtraInfoUnion::SetGardenEmpty() { mystic_garden_info.full = 0; }

inline void ExtraInfoUnion::SetMagicSpring(short id, bool full)
{
    magic_spring_info.id = id;
    magic_spring_info.full = full;
}

inline SpellID ExtraInfoUnion::get_pyramid_spell() const { return pyramid_info.spell; }

inline bool ExtraInfoUnion::pyramid_is_guarded() const { return pyramid_info.guarded; }

inline void ExtraInfoUnion::set_pyramid(bool guards, SpellID new_spell)
{
    pyramid_info.guarded = guards;
    pyramid_info.spell = new_spell;
}

inline ScholarAwards ExtraInfoUnion::GetScholarAward() const
{
    return scholar_info.award_type;
}

inline TPrimarySkill ExtraInfoUnion::GetScholarPrimarySkill() const
{
    return scholar_info.primary_skill;
}

inline TSecondarySkill ExtraInfoUnion::GetScholarSecondarySkill() const
{
    return scholar_info.secondary_skill;
}

inline SpellID ExtraInfoUnion::GetScholarSpell() const
{
    return scholar_info.spell;
}

inline void ExtraInfoUnion::SetScholar(ScholarAwards award, TPrimarySkill primary,
                                      TSecondarySkill secondary, SpellID spell)
{
    scholar_info.award_type = award;
    scholar_info.primary_skill = primary;
    scholar_info.secondary_skill = secondary;
    scholar_info.spell = spell;
}

inline bool ExtraInfoUnion::SkeletonHasTreasure() const { return skeleton_info.has_treasure; }

inline TArtifact ExtraInfoUnion::GetSkeletonArtifact() const
{
    return skeleton_info.artifact;
}

inline void ExtraInfoUnion::SetSkeleton(int id, bool has_treasure, TArtifact artifact)
{
    skeleton_info.id = id;
    skeleton_info.has_treasure = has_treasure;
    skeleton_info.artifact = artifact;
}

inline SeaChestRewardTypes ExtraInfoUnion::GetSeaChestReward() const
{
    return sea_chest_info.reward;
}

inline TArtifact ExtraInfoUnion::GetSeaChestArtifact() const
{
    return sea_chest_info.artifact;
}

inline SpellID ExtraInfoUnion::GetShrineSpell() const
{
    return shrine_info.spell;
}

inline TArtifact ExtraInfoUnion::GetTreasureArtifact() const
{
    return treasure_info.artifact;
}

inline short ExtraInfoUnion::GetTreasureSize() const { return treasure_info.gold_amount * 500; }

inline bool ExtraInfoUnion::TreasureIsArtifact() const { return treasure_info.is_artifact; }

inline WiseTreePrices ExtraInfoUnion::GetTreePrice() const
{
    return tree_info.price;
}

inline void ExtraInfoUnion::EmptyWagon() { wagon_info.full = 0; }

inline short ExtraInfoUnion::GetWagonAmount() const { return wagon_info.resource_amount; }

inline TArtifact ExtraInfoUnion::GetWagonArtifact() const
{
    return wagon_info.artifact;
}

inline enum EGameResource ExtraInfoUnion::GetWagonResource() const
{
    return static_cast<EGameResource>(wagon_info.resource);
}

inline bool ExtraInfoUnion::WagonHasArtifact() const { return wagon_info.has_artifact; }

inline bool ExtraInfoUnion::WagonIsFull() const { return wagon_info.full; }

inline void ExtraInfoUnion::SetWagon(EGameResource resource, short amount)
{
    wagon_info.resource = resource;
    wagon_info.resource_amount = amount;
    wagon_info.full = 1;
    wagon_info.has_artifact = 0;
    wagon_info.visited_bits = 0;
}

inline void ExtraInfoUnion::SetWagon(TArtifact artifact)
{
    wagon_info.artifact = artifact;
    wagon_info.full = 1;
    wagon_info.has_artifact = 1;
    wagon_info.visited_bits = 0;
}

inline void ExtraInfoUnion::empty_tomb() { tomb_info.full = 0; }

inline TArtifact ExtraInfoUnion::get_tomb_artifact() const
{
    return tomb_info.artifact;
}

inline bool ExtraInfoUnion::tomb_is_full() const { return tomb_info.full; }

inline void ExtraInfoUnion::set_tomb(TArtifact artifact)
{
    tomb_info.artifact = artifact;
    tomb_info.full = 1;
    tomb_info.visited_bits = 0;
}

inline short ExtraInfoUnion::get_wheel_gold() const { return water_wheel_info.amount * 500; }

inline void ExtraInfoUnion::set_wheel_gold(short amount) { water_wheel_info.amount = amount / 500; }

inline short ExtraInfoUnion::get_windmill_amount() const { return wind_mill_info.amount; }

inline enum EGameResource ExtraInfoUnion::get_windmill_resource() const
{
    return static_cast<EGameResource>(wind_mill_info.resource);
}

inline void ExtraInfoUnion::set_windmill(enum EGameResource resource, short amount)
{
    wind_mill_info.resource = resource;
    wind_mill_info.amount = amount;
}

inline TSecondarySkill ExtraInfoUnion::get_witch_skill() const
{
    return witch_hut_info.skill;
}

inline void ExtraInfoUnion::set_witch_skill(TSecondarySkill skill)
{
    witch_hut_info.skill = skill;
    witch_hut_info.visited_bits = 0;
}

// The game now uses the full word.
inline TArtifact NewmapCell::GetArtifactIndex() const
{
    return TArtifact(objectIndex);
}

// Wandering stacks and refugee camps store a creature ID in the shared
// 16-bit object subtype. The quantity lives in the cell's extra data.
inline TCreatureType NewmapCell::GetCreatureType() const
{
    return TCreatureType(objectIndex);
}

// Heroes and prisons use the shared 32-bit extra data for the hero ID.
inline THeroID NewmapCell::GetHeroId() const
{
    return THeroID(static_cast<int>(extraInfo));
}

inline TAdventureObjectType CObject::get_type() const
{
    return get_object_type_ptr()->Type;
}

#endif
