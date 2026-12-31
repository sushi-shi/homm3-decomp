#ifndef HOMM3_MAPCELL_H
#define HOMM3_MAPCELL_H

#include "fixed_ints.h"
#include "playercount.h"
#include "terrainmask.h"
#include "objectmask.h"
#include "objnames.h"

#include <string>
#include <vector>

#include "armygrp.h"
#include "artifact.h"
#include "heroid.h"
#include "maptext.h"
#include "herospec.h"
#include "mapformat.h"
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
    i32 price : 4;
    TCreatureType guard : 8;
    EGameResource resource_price : 4;
    u32 guard_qty : 15;
    u32 custom : 1;
};

struct LegacySkeletonInfo {
public:
    u32 id : 5;
    u32 unused : 1;
    u32 artifact : 7;
    u32 has_treasure : 1;
    u32 : 18;
};

struct LegacyMonsterInfo {
public:
    u32 qty : 12;
    i32 disposition : 5;
    u32 never_flee : 1;
    u32 dont_grow : 1;
    u32 index : 12;
    u32 custom : 1;
};

// The old pyramid stored the visitor mask and spell one bit lower.
struct LegacyPyramidInfo {
public:
    u32 guarded : 1;
    u32 unused : 3;
    u32 visited_bits : 8;
    SpellID spell : 8;
    u32 : 12;
};

struct LegacyTreasureInfo {
public:
    TArtifact artifact : 8;
    u32 is_artifact : 1;
    u32 gold_amount : 4;
    u32 : 19;
};

struct LegacyWagonInfo {
public:
    u32 resource_amount : 5;
    u32 visited_bits : 8;
    u32 full : 1;
    u32 has_artifact : 1;
    TArtifact artifact : 8;
    EGameResource resource : 4;
    u32 : 5;
};

struct LegacyTombInfo {
public:
    u32 full : 1;
    u32 unused : 4;
    u32 visited_bits : 8;
    TArtifact artifact : 8;
    u32 : 11;
};

struct ShipyardInfo {
public:
    enum { NO_BOAT = 0xff };
    i32 owner : 8;
    u32 boatX : 8;
    u32 boatY : 8;
    u32 unused : 8;
};

// Monster records trade four bits of the old twelve-bit index for
// fractional growth. The custom flag stays at bit 31.
struct MonsterInfo {
public:
    u32 qty : 12;
    i32 disposition : 5;
    u32 never_flee : 1;
    u32 dont_grow : 1;
    u32 index : 8;
    // The weekly growth's fraction in sixteenths of a creature: PerWeek
    // grows (qty << 4) + this by a tenth and keeps the low four bits.
    u32 m_growthRemainder : 4;
    u32 custom : 1;
};

// A treasure chest holds an artifact or a multiple of 500 gold.
struct TreasureInfo {
public:
    TArtifact artifact : 10;
    u32 is_artifact : 1;
    u32 gold_amount : 4;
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
    u32 unused : 5;
    u32 visited_bits : 8;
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
    u32 amount : 5;
    u32 visited_bits : 8;
};

struct WindMillInfo {
public:
    EGameResource resource : 4;
    u32 unused : 1;
    u32 visited_bits : 8;
    u32 amount : 4;
};

struct LeanToInfo {
public:
    u32 id : 5;
    u32 unused : 1;
    u32 amount : 4;
    u32 resource : 4;
};

struct MagicSpringInfo {
public:
    u32 id : 5;
    u32 unused : 1;
    u32 full : 1;
};

struct MysticGardenInfo {
public:
    u32 id : 5;
    u32 unused : 1;
    EGameResource resource : 4;
    u32 full : 1;
};

struct TombInfo {
public:
    u32 full : 1;
    u32 unused : 4;
    u32 visited_bits : 8;
    TArtifact artifact : 10;
};

// The secondary skills a witch hut may teach, one bit each. A Restoration
// of Erathia map does not name them: its huts have the first sixteen
// skills but Leadership and Necromancy. HD+'s huts have every skill but
// Navigation, Leadership and Necromancy (the map keeps the low 28 bits).
const u32 ROE_WITCH_HUT_SKILLS = 0xffffU
    & ~((1U << eSecSkillLeadership) | (1U << eSecSkillNecromancy));
const u32 HD_PLUS_WITCH_HUT_SKILLS = 0xffffffffU
    & ~((1U << eSecSkillNavigation) | (1U << eSecSkillLeadership)
        | (1U << eSecSkillNecromancy));

struct WitchHutInfo {
public:
    u32 unused : 5;
    u32 visited_bits : 8;
    TSecondarySkill skill : 7;
};

// The Fountain of Fortune can change luck by -1 through +3.
struct FountainOfFortuneInfo {
public:
    u32 unused : 5;
    u32 visited_bits : 8;
    i32 luck_bonus : 4;
};

// Many objects share this id and visited-player mask. Custom treasures
// use the high thirteen bits for their flag and index.
struct MapIdInfo {
public:
    u32 id : 5;
    u32 visited_bits : 8;
    u32 unused : 6;
    u32 custom_index : 12;
    u32 custom : 1;
};

// Index into BlackBoxList for Pandora's Box.
//
//     bits   25..20 | 19..10 | 9..0
//            high   |        | index
//
// The game has ten bits for it. "Extended Object Limits.era" (0x10002AD0) adds six.
struct BlackBoxInfo {
public:
    u32 index : 10;
    u32 unused : 10;
    u32 high : 6;

    i32 get_index() const { return high << 10 | index; }
    void set_index(i32 number)
    {
        index = number;
        high = number >> 10;
    }
};

struct EventInfo {
public:
    u32 index : 10;
    u32 allow_player : 8;
    u32 allow_computer : 1;
    u32 cancel_after_visit : 1;
    u32 high : 6;

    i32 get_index() const { return high << 10 | index; }
    void set_index(i32 number)
    {
        index = number;
        high = number >> 10;
    }
};

struct CustomMapArtifactInfo {
public:
    u32 unused : 19;
    u32 index : 12;
    u32 custom : 1;
};

struct CustomSpellScrollInfo {
public:
    u32 spell : 8;
    u32 unused : 11;
    u32 index : 12;
    u32 custom : 1;
};

struct type_pyramid_info {
public:
    u32 guarded : 1;
    u32 unused : 4;
    u32 visited_bits : 8;
    SpellID spell : 8;
};

struct WagonInfo {
    u32 resource_amount : 5;
    u32 visited_bits : 8;
    u32 full : 1;
    u32 has_artifact : 1;
    TArtifact artifact : 10;
    EGameResource resource : 4;
};

// The Corpse object keeps the artifact id even when empty, using -1.
struct SkeletonInfo {
public:
    u32 id : 5;
    u32 unused : 1;
    TArtifact artifact : 10;
    u32 has_treasure : 1;
};

// A ninth guard bit in the expansion takes one bit from the quantity.
struct MapArtifactInfo {
public:
    ArtifactPrices price : 4;
    TCreatureType guard : 9;
    EGameResource resource_price : 4;
    u32 guard_qty : 14;
    u32 custom : 1;
};

enum WiseTreePrices {
    const_tree_wants_nothing = 0,
    const_tree_wants_gold,
    const_tree_wants_gems,
    const_tree_price_count
};

struct WiseTreeInfo {
    u32 id : 5;
    u32 visited_bits : 8;
    WiseTreePrices price : 3;
};

struct type_creature_bank_info {
public:
    u32 unused : 5;
    u32 visited_bits : 8;
    u32 index : 12;
    u32 empty : 1;
};

struct CustomResourceInfo {
public:
    u32 qty : 19;
    u32 index : 12;
    u32 custom : 1;
};

struct type_university_info {
public:
    u32 unused : 5;
    u32 visited_bits : 8;
    u32 index : 12;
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

// The word of an object that has no data of its own. In a cell whose object
// is found by an index it means that there is no such object.
const u32 NO_EXTRA_INFO = 0xffffffff;
// In place of an index into the map's objects.
const i32 NO_OBJECT_INDEX = -1;

// Map cells and objects share a single word of type-specific data.
struct ExtraInfoUnion {
public:
    // Campfires use extraInfo directly.
    union {
        u32 extraInfo;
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
    i16 GetBankBalance() const;
    i16 GetBankGuardCount() const;
    BlackBoxData* get_black_box() const;
    i16 GetCampfireSize() const;
    enum EGameResource GetCampfireResource() const;
    type_creature_bank& get_creature_bank() const;
    void clear_visited_bits();
    i16 GetItemId() const;
    i16 get_custom_index() const;
    bool PlayerKnowsCell(i16 player) const;
    void SetCellVisited(i16 player);
    void FillGarden(EGameResource resource);
    bool GardenIsFull() const;
    enum EGameResource GetGardenResource() const;
    void SetGarden(i16 id, EGameResource resource);
    void SetGardenEmpty();
    void ClearLeanTo();
    i16 GetLeanToAmount() const;
    EGameResource GetLeanToResource() const;
    void SetLeanTo(i16 id, i16 amount, EGameResource resource);
    bool MagicSpringIsFull() const;
    void FillMagicSpring(bool full);
    void SetMagicSpring(i16 id, bool full);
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
    void SetSkeleton(i32 id, bool has_treasure, TArtifact artifact);
    TArtifact GetTreasureArtifact() const;
    i16 GetTreasureSize() const;
    bool TreasureIsArtifact() const;
    WiseTreePrices GetTreePrice() const;
    bool PlayerKnowsTree(i16 player) const;
    void SetTreeVisited(i16 player);
    i32 get_university_index() const;
    type_university* get_university() const;
    void EmptyWagon();
    i16 GetWagonAmount() const;
    TArtifact GetWagonArtifact() const;
    enum EGameResource GetWagonResource() const;
    bool WagonHasArtifact() const;
    bool WagonIsFull() const;
    void SetWagon(EGameResource resource, i16 amount);
    void SetWagon(TArtifact artifact);
    void empty_tomb();
    TArtifact get_tomb_artifact() const;
    bool tomb_is_full() const;
    void set_tomb(TArtifact artifact);
    i16 get_wheel_gold() const;
    void set_wheel_gold(i16 amount);
    i16 get_windmill_amount() const;
    enum EGameResource get_windmill_resource() const;
    void set_windmill(enum EGameResource resource, i16 amount);
    TSecondarySkill get_witch_skill() const;
    void set_witch_skill(TSecondarySkill skill);
};

class TreasureData {
public:
    MapText Message;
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
    i32 ExperienceBonus;
    i32 ManaBonus;
    char MoraleBonus;
    char LuckBonus;
    i32 ResQty[NUM_RESOURCES];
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
    MapText Message;
    i32 ResQty[NUM_RESOURCES];
    u8 PlayerFlags;
    u8 m_applyToHuman;
    u8 ApplyToComputer;
    u16 FirstTime;
    u16 Interval;
    // Map and save versions gate the flag for human players separately.
    i32 Read(TAbstractFile* infile, i32 mapVersion);
    i32 Save(TAbstractFile* outfile);
    i32 Load(TAbstractFile* infile, i32 saveVersion);
};

class TTownEvent : public TTimedEvent {
public:
    char TownNum;
    i64 BuildBuildings;
    u16 generatorBonuses[kNumCreatureTypesPerTown];

    TTownEvent() { BuildBuildings = 0; }
    i32 Read(TAbstractFile* infile, i32 mapVersion);
    i32 Save(TAbstractFile* outfile);
    i32 Load(TAbstractFile* infile, i32 saveVersion);
};

class TObjectType;
i32 Random(i32 min, i32 max);

// The cell and the base template both store a two-byte index. Only ffff
// means absent. Reading the high bit as a sign loses objects 32768..65534.
class TMapObjectIndex {
    u16 m_index;

public:
    enum { absent = 0xffff };
    TMapObjectIndex() : m_index(absent) {}
    TMapObjectIndex& operator=(i32 index)
    {
        m_index = static_cast<u16>(u32(index) < absent ? index : absent);
        return *this;
    }
    operator i32() const { return m_index == absent ? -1 : i32(m_index); }
};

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
    static u32 _getBitPos(u32 x, u32 y)
    {
        return (OBJECT_MASK_HEIGHT - y) * OBJECT_MASK_WIDTH - x - 1;
    }
    CObjectType();
    CObjectType(const TObjectType& source);
    // Template selection uses this terrain mask. Map files omit it.
    TTerrainMask m_recommendedTerrainMask;
    TAdventureObjectType Type;
    i32 Extra;
    bool IsUnderlay;
    // The template gets an index when first added to the map. Until
    // then this is -1. Objects copy the index into TypeID.
    TMapObjectIndex m_mapTypeId;
};

class CObject : public ExtraInfoUnion {
public:
    u8 x;
    u8 y;
    u8 z;
    u16 TypeID;
    u8 frameOffset;
    void FindTrigger(i32& result_x, i32& result_y) const;
    type_point get_trigger() const;
    CObjectType* get_object_type_ptr() const;
    TAdventureObjectType get_type() const;

    CObject()
        : x(NO_MAP_COORDINATE), y(NO_MAP_COORDINATE), z(NO_MAP_COORDINATE),
          TypeID(0xffff)
    {
        extraInfo = 0xffffffff;
        frameOffset = static_cast<u8>(Random(0, 255));
    }

    CObject(u8 _x, u8 _y, u8 _z,
            u16 _type, u32 _extraInfo)
    {
        x = _x;
        y = _y;
        z = _z;
        TypeID = _type;
        extraInfo = _extraInfo;
        frameOffset = static_cast<u8>(Random(0, 255));
    }
};

// Map cells occupy 38 bytes each. The vector begins at offset 14.
#pragma pack(push, 1)
class NewmapCell : public ExtraInfoUnion {
public:
    // The tileset and index fields share two signed 32-bit words.
    // The second word has two unused bytes after RoadIndex.
    TTerrainType GroundSet : 8;
    i32 GroundIndex : 8;
    TRiverType RiverSet : 8;
    i32 RiverIndex : 8;
    TRoadType RoadSet : 8;
    i32 RoadIndex : 8;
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
            u16 GroundFlippedHorizontal : 1;
            u16 GroundFlippedVertical : 1;
            u16 RiverFlippedHorizontal : 1;
            u16 RiverFlippedVertical : 1;
            u16 RoadFlippedHorizontal : 1;
            u16 RoadFlippedVertical : 1;
            u16 Passable : 1;
            u16 Animated : 1;
            u16 IsBlocked : 1;
            u16 IsBeachBorder : 1;
            u16 unused_bit : 1;
            u16 can_build_ship : 1;
            u16 is_trigger : 1;
        };
        u16 cellFlags;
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
        u16 ObjectIndex;
        char CellX : 4;
        char CellY : 4;
        char Height;

        CObject* get_object() const;
    };
    typedef std::vector<TObjectCell> TObjectCellList;
    TObjectCellList ObjectCellList;
    // loadMapLayer widens the serialized unsigned short into this enum.
    TAdventureObjectType type;
    i16 objectIndex;
    TMapObjectIndex object_type_index;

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
    u32 get_map_extraInfo() const;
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
    MapText Message;
    i32 ResQty[NUM_RESOURCES];
    TArtifact Artifact;

    MonsterData() { Artifact = eArtifactNone; }
};

// Upgrade a cell from a save made before version 25.
void convert_extra_info(NewmapCell* cell, i32 saveVersion);

class CSprite;
class TSeerHut;
class type_quest_guard;
struct t_hero_placeholder;
struct type_random_generator;
class type_quest;

class NewfullMap {
public:
    std::vector<CObjectType> ObjectTypes;
    std::vector<CObject> Objects;
    std::vector<CSprite*> Sprites;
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
    i32 Size;
    bool HasTwoLevels;

public:
    // Templates from objects.txt, grouped by object class.
    std::vector<CObjectType> m_objectTypeTemplates[ADVENTURE_OBJECT_TRAIT_COUNT];
    // A map is loaded: the cells exist.
    bool has_cells() const { return cellData != NULL; }
    // A loop using type_point as its cursor must still hold the first
    // coordinate beyond the edge. Both x and y have ten signed bits.
    static bool canPlaySize(i32 side) { return side > 0 && side < (1 << 9); }
    i32 GetMapSize() const;
    const NewmapCell* cell(i32 x, i32 y, i32 z) const;
    NewmapCell* cell(i32 x, i32 y, i32 z);
    NewmapCell* cell(type_point point);
    i32 GetNumLevels();
    bool contains(i32 x, i32 y, i32 z) const;
    bool contains(type_point point) const;
    bool names_cell(i32 x, i32 y, i32 z) const;

private:
    const NewmapCell* zCell(i32 x, i32 y, i32 z) const;
    NewmapCell* zCell(i32 x, i32 y, i32 z);

public:
    i32 Load(TAbstractFile* infile, i32 size, bool two_layers,
             i32 saveVersion);
    i32 Save(TAbstractFile* outfile, i32 size, bool two_layers);
    i32 Read(TAbstractFile* infile, i32 size, bool two_layers,
             i32 mapVersion);

private:
    i32 readMapObjects(TAbstractFile* infile, i32 mapVersion);
    i32 loadMapObjects(TAbstractFile* infile);
    void update_shipyards();

public:
    // Quest guards first appear in save version 25.
    void load_quest_guards(TAbstractFile* infile, i32 saveVersion);
    // Map and save readers assign IDs to the base templates after
    // loading this map's object types.
    void set_base_type_ids();
    void update_random_generators();
    i32 readObjectType(TAbstractFile* infile, CObjectType& tempObjectType);
    i32 saveObjectType(TAbstractFile* outfile, CObjectType& tempObjectType);
    i32 loadObjectType(TAbstractFile* infile, CObjectType& tempObjectType);
    i32 saveObject(TAbstractFile* outfile, CObject& tempObject);
    i32 loadObject(TAbstractFile* infile, CObject& tempObject);

private:
    void Init(i32 size, bool two_layers);
    void Close();
    // Returns the number of cells read.
    i32 readMapLayer(TAbstractFile* infile, i32 size, i32 layer);
    i32 saveMapObjects(TAbstractFile* outfile);
    i32 loadMapLayer(TAbstractFile* infile, i32 size, i32 layer,
                     i32 saveVersion);

public:
    i32 readTreasureData(TAbstractFile* infile, TreasureData* treasure);
    i32 saveBlackBox(TAbstractFile* outfile, BlackBoxData& thisBox);
    i32 saveTreasureData(TAbstractFile* outfile, TreasureData& thisTreasure);
    i32 saveMonsterData(TAbstractFile* outfile, MonsterData& thisMonster);

private:
    i32 saveMapLayer(TAbstractFile* outfile, i32 size, i32 layer);

public:
    i32 loadBlackBoxList(TAbstractFile* infile, i32 saveVersion);
    i32 loadBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                     i32 saveVersion);
    i32 loadMonsterList(TAbstractFile* infile);
    i32 LoadSeerList(TAbstractFile* infile, i32 saveVersion);
    i32 SaveSeerList(TAbstractFile* outfile);
    void save_quest_guards(TAbstractFile* outfile);
    i32 readTimedEventList(TAbstractFile* infile, i32 mapVersion);
    i32 loadTimedEventList(TAbstractFile* infile, i32 saveVersion);
    i32 saveTimedEventList(TAbstractFile* outfile);
    i32 saveTownEventList(TAbstractFile* outfile);
    i32 saveBlackBoxList(TAbstractFile* outfile);
    i32 saveTreasureList(TAbstractFile* outfile);
    i32 loadTreasureData(TAbstractFile* infile, TreasureData& thisTreasure);
    i32 saveMonsterList(TAbstractFile* outfile);
    i32 loadMonsterData(TAbstractFile* infile, MonsterData& thisMonster);
    i32 loadTownEventList(TAbstractFile* infile, i32 saveVersion);
    i32 readArtifactData(TAbstractFile* infile, CObject* artifactObject);
    i32 readResourceData(TAbstractFile* infile, CObject* resourceObject);
    i32 readBoatData(TAbstractFile* infile, CObject* boatObject);
    i32 readGeneratorData(TAbstractFile* infile, CObject* generatorObject);
    i32 readSpellScrollData(TAbstractFile* infile, CObject* scrollObject);
    i32 readHolyGrailData(TAbstractFile* infile, CObject* grailObject);
    i32 readShrineData(TAbstractFile* infile, CObject* shrineObject);
    i32 readShipyardData(TAbstractFile* infile, CObject* shipyardObject);
    // The map version determines the width of creature ids.
    i32 readBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                     i32 mapVersion);
    i32 readBlackBoxData(TAbstractFile* infile, CObject* blackboxObject,
                         i32 mapVersion);
    i32 readEventData(TAbstractFile* infile, CObject* eventObject,
                      i32 mapVersion);
    i32 readMonsterData(TAbstractFile* infile, CObject* monsterObject);
    i32 readScholarData(TAbstractFile* infile, CObject* scholarObject);
    i32 readSeerData(TAbstractFile* infile, CObject* seerObject);
    i32 read_hero_placeholder(TAbstractFile* infile, CObject* tempObject);
    void read_random_generator(TAbstractFile* infile, CObject* object);
    void read_randomly_aligned_generator(TAbstractFile* infile, CObject* object);
    void read_randomly_leveled_generator(TAbstractFile* infile, CObject* object);
    void read_quest_guard(TAbstractFile* infile, CObject* tempObject);
    i32 readObject(TAbstractFile* infile, CObject& tempObject, i32 mapVersion);
    i32 readTownData(TAbstractFile* infile, CObject* townObject,
                     i32 mapVersion);
    i32 readHeroData(TAbstractFile* infile, CObject* heroObject,
                     i32 mapVersion);
    i32 readGarrisonData(TAbstractFile* infile, CObject* garrisonObject,
                         i32 mapVersion);
    // Removing an object can expose another one on the same square.
    void CalculateCellExtra(NewmapCell& thisCell, bool bSetExtraInfo);
    i32 readSignData(TAbstractFile* infile, CObject* signObject);
    i32 readMineData(TAbstractFile* infile, CObject* mineObject);
    i32 readAbandonedMineData(TAbstractFile* infile, CObject* mineObject);
    i32 loadTreasureList(TAbstractFile* infile);

private:
    void calc_cell_extra(NewmapCell& thisCell, bool bSetExtraInfo);

public:
    // Notify active quests of defeated heroes and monster stacks.
    void hero_defeated(THeroID heroId, i32 player);
    void monster_defeated(type_point point, i32 player);
    // EarlySetup reads the base templates from objects.txt once.
    void read_base_types();
    // Select a matching template and add it to the map if necessary.
    // A missing subtype or a full template table leaves the object intact.
    bool setObjectType(CObject* object, i32 objectType, i32 objectIndex, i32 terrain);
    CObjectType* get_type(TAdventureObjectType objectType, i32 extra);
    NewfullMap();
    ~NewfullMap();
    void StampObject(NewmapCell& thisCell, NewmapCell::TObjectCell& objCell);
    void GenerateHeightMap(const CObject& obj, char (&map)[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT]);
    i32 placeObjects();
    i32 PlaceObject(i32 ObjectIndex, bool setExtraInfo);
};

inline i32 NewfullMap::GetMapSize() const { return Size; }

inline i32 NewfullMap::GetNumLevels() { return HasTwoLevels + 1; }

// Whether a point names a cell of this map.
inline bool NewfullMap::contains(i32 x, i32 y, i32 z) const
{
    return x >= 0 && x < Size && y >= 0 && y < Size
        && z >= 0 && z <= static_cast<i32>(HasTwoLevels);
}

inline bool NewfullMap::contains(type_point point) const
{
    return contains(point.x, point.y, point.z);
}

// Whether the sum that finds a place's cell stays inside the map cells. A
// place left or right of the map still names a cell of a neighbouring row.
inline bool NewfullMap::names_cell(i32 x, i32 y, i32 z) const
{
    const i32 levels = HasTwoLevels ? MAP_LEVELS_WITH_UNDERGROUND : MAP_LEVELS_SURFACE_ONLY;
    const i32 index = x + y * Size + z * Size * Size;
    return index >= 0 && index < Size * Size * levels;
}

inline const NewmapCell* NewfullMap::zCell(i32 x, i32 y, i32 z) const
{
    return cellData + x + y * Size + z * Size * Size;
}

// zCell expects valid coordinates.
inline NewmapCell* NewfullMap::zCell(i32 x, i32 y, i32 z)
{
    return cellData + x + y * Size + z * Size * Size;
}

inline const NewmapCell* NewfullMap::cell(i32 x, i32 y, i32 z) const
{
    return zCell(x, y, z);
}

inline NewmapCell* NewfullMap::cell(i32 x, i32 y, i32 z)
{
    return zCell(x, y, z);
}

inline NewmapCell* NewfullMap::cell(type_point point)
{
    return zCell(point.x, point.y, point.z);
}

inline bool ExtraInfoUnion::PlayerKnowsCell(i16 player) const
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
inline i16 ExtraInfoUnion::GetCampfireSize() const { return static_cast<i16>(extraInfo >> 4); }

inline enum EGameResource ExtraInfoUnion::GetCampfireResource() const
{
    return EGameResource(extraInfo & 0xf);
}

inline void ExtraInfoUnion::clear_visited_bits() { item_id.visited_bits = 0; }

// Custom treasure indexes use twelve bits. Monsters have a separate
// eight-bit index in MonsterInfo.
inline i16 ExtraInfoUnion::get_custom_index() const { return custom_resource_info.index; }

inline i16 ExtraInfoUnion::GetItemId() const { return item_id.id; }

inline void ExtraInfoUnion::SetLeanTo(i16 id, i16 amount, EGameResource resource)
{
    lean_to_info.id = id;
    lean_to_info.amount = amount;
    lean_to_info.resource = resource;
}

// The lean-to stores an unsigned resource id.
inline i16 ExtraInfoUnion::GetLeanToAmount() const { return lean_to_info.amount; }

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

inline void ExtraInfoUnion::SetGarden(i16 id, EGameResource resource)
{
    mystic_garden_info.id = id;
    mystic_garden_info.resource = resource;
    mystic_garden_info.full = 1;
}

inline void ExtraInfoUnion::SetGardenEmpty() { mystic_garden_info.full = 0; }

inline void ExtraInfoUnion::SetMagicSpring(i16 id, bool full)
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

inline void ExtraInfoUnion::SetSkeleton(i32 id, bool has_treasure, TArtifact artifact)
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

inline i16 ExtraInfoUnion::GetTreasureSize() const { return treasure_info.gold_amount * 500; }

inline bool ExtraInfoUnion::TreasureIsArtifact() const { return treasure_info.is_artifact; }

inline WiseTreePrices ExtraInfoUnion::GetTreePrice() const
{
    return tree_info.price;
}

inline void ExtraInfoUnion::EmptyWagon() { wagon_info.full = 0; }

inline i16 ExtraInfoUnion::GetWagonAmount() const { return wagon_info.resource_amount; }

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

inline void ExtraInfoUnion::SetWagon(EGameResource resource, i16 amount)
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

inline i16 ExtraInfoUnion::get_wheel_gold() const { return water_wheel_info.amount * 500; }

inline void ExtraInfoUnion::set_wheel_gold(i16 amount) { water_wheel_info.amount = amount / 500; }

inline i16 ExtraInfoUnion::get_windmill_amount() const { return wind_mill_info.amount; }

inline enum EGameResource ExtraInfoUnion::get_windmill_resource() const
{
    return static_cast<EGameResource>(wind_mill_info.resource);
}

inline void ExtraInfoUnion::set_windmill(enum EGameResource resource, i16 amount)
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
    return THeroID(static_cast<i32>(extraInfo));
}

inline TAdventureObjectType CObject::get_type() const
{
    return get_object_type_ptr()->Type;
}

#endif
