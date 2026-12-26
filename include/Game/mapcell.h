#ifndef HOMM3_MAPCELL_H
#define HOMM3_MAPCELL_H

#include "playercount.h"
#include "va.h"
#include "terrainmask.h"
#include "objectmask.h"
#include "objnames.h"

#include <string>
#include <vector>

#include "armygrp.h"
#include "artifact.h"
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
SIZE(LegacyArtifactInfo, 4);

struct LegacySkeletonInfo {
public:
    unsigned long id : 5;
    unsigned long unused : 1;
    unsigned long artifact : 7;
    unsigned long has_treasure : 1;
    unsigned long : 18;
};
SIZE(LegacySkeletonInfo, 4);

struct LegacyMonsterInfo {
public:
    unsigned long qty : 12;
    signed long disposition : 5;
    unsigned long never_flee : 1;
    unsigned long dont_grow : 1;
    unsigned long index : 12;
    unsigned long custom : 1;
};
SIZE(LegacyMonsterInfo, 4);

// The old pyramid stored the visitor mask and spell one bit lower.
struct LegacyPyramidInfo {
public:
    unsigned long guarded : 1;
    unsigned long unused : 3;
    unsigned long visited_bits : 8;
    SpellID spell : 8;
    unsigned long : 12;
};
SIZE(LegacyPyramidInfo, 4);

struct LegacyTreasureInfo {
public:
    TArtifact artifact : 8;
    unsigned long is_artifact : 1;
    unsigned long gold_amount : 4;
    unsigned long : 19;
};
SIZE(LegacyTreasureInfo, 4);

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
SIZE(LegacyWagonInfo, 4);

struct LegacyTombInfo {
public:
    unsigned long full : 1;
    unsigned long unused : 4;
    unsigned long visited_bits : 8;
    TArtifact artifact : 8;
    unsigned long : 11;
};
SIZE(LegacyTombInfo, 4);

struct ShipyardInfo {
public:
    enum { NO_BOAT = 0xff };
    signed int owner : 8;
    unsigned int boatX : 8;
    unsigned int boatY : 8;
    unsigned int unused : 8;
};
SIZE(ShipyardInfo, 4);

// Monster records trade four bits of the old twelve-bit index for
// fractional growth. The custom flag stays at bit 31.
//
// Evidence: Mac readMonsterData at 0x123e64 uses the same bit positions
// as Windows. Reverse the usual PowerPC order for this packed word.
#if defined(__MWERKS__)
#pragma reverse_bitfields on
#endif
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
#if defined(__MWERKS__)
#pragma reverse_bitfields off
#endif
SIZE(MonsterInfo, 4);

// A treasure chest holds an artifact or a multiple of 500 gold.
struct TreasureInfo {
public:
    TArtifact artifact : 10;
    unsigned int is_artifact : 1;
    unsigned int gold_amount : 4;
};
SIZE(TreasureInfo, 4);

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
SIZE(ScholarInfo, 4);

struct ShrineInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    SpellID spell : 10;
};
SIZE(ShrineInfo, 4);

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
SIZE(WaterWheelInfo, 4);

struct WindMillInfo {
public:
    EGameResource resource : 4;
    unsigned int unused : 1;
    unsigned int visited_bits : 8;
    unsigned int amount : 4;
};
SIZE(WindMillInfo, 4);

struct LeanToInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    unsigned int amount : 4;
    unsigned int resource : 4;
};
SIZE(LeanToInfo, 4);

struct MagicSpringInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    unsigned int full : 1;
};
SIZE(MagicSpringInfo, 4);

struct MysticGardenInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    EGameResource resource : 4;
    unsigned int full : 1;
};
SIZE(MysticGardenInfo, 4);

struct TombInfo {
public:
    unsigned int full : 1;
    unsigned int unused : 4;
    unsigned int visited_bits : 8;
    TArtifact artifact : 10;
};
SIZE(TombInfo, 4);

struct WitchHutInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    TSecondarySkill skill : 7;
};
SIZE(WitchHutInfo, 4);

// The Fountain of Fortune can change luck by -1 through +3.
struct FountainOfFortuneInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    int luck_bonus : 4;
};
SIZE(FountainOfFortuneInfo, 4);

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
SIZE(MapIdInfo, 4);

// Index into BlackBoxList for Pandora's Box.
struct BlackBoxInfo {
public:
    unsigned int index : 10;
};
SIZE(BlackBoxInfo, 4);

struct EventInfo {
public:
    unsigned int index : 10;
    unsigned int allow_player : 8;
    unsigned int allow_computer : 1;
    unsigned int cancel_after_visit : 1;
};
SIZE(EventInfo, 4);

struct CustomMapArtifactInfo {
public:
    unsigned int unused : 19;
    unsigned int index : 12;
    unsigned int custom : 1;
};
SIZE(CustomMapArtifactInfo, 4);

struct CustomSpellScrollInfo {
public:
    unsigned int spell : 8;
    unsigned int unused : 11;
    unsigned int index : 12;
    unsigned int custom : 1;
};
SIZE(CustomSpellScrollInfo, 4);

struct type_pyramid_info {
public:
    unsigned int guarded : 1;
    unsigned int unused : 4;
    unsigned int visited_bits : 8;
    SpellID spell : 8;
};
SIZE(type_pyramid_info, 4);

struct WagonInfo {
    unsigned int resource_amount : 5;
    unsigned int visited_bits : 8;
    unsigned int full : 1;
    unsigned int has_artifact : 1;
    TArtifact artifact : 10;
    EGameResource resource : 4;
};
SIZE(WagonInfo, 4);

// The Corpse object keeps the artifact id even when empty, using -1.
struct SkeletonInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    TArtifact artifact : 10;
    unsigned int has_treasure : 1;
};
SIZE(SkeletonInfo, 4);

// A ninth guard bit in the expansion takes one bit from the quantity.
struct MapArtifactInfo {
public:
    ArtifactPrices price : 4;
    TCreatureType guard : 9;
    EGameResource resource_price : 4;
    unsigned int guard_qty : 14;
    unsigned int custom : 1;
};
SIZE(MapArtifactInfo, 4);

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
SIZE(WiseTreeInfo, 4);

// Evidence: These two map records also keep their numeric bit positions on Mac.
#if defined(__MWERKS__)
#pragma reverse_bitfields on
#endif
struct type_creature_bank_info {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    unsigned int index : 12;
    unsigned int empty : 1;
};
SIZE(type_creature_bank_info, 4);

struct CustomResourceInfo {
public:
    unsigned int qty : 19;
    unsigned int index : 12;
    unsigned int custom : 1;
};
SIZE(CustomResourceInfo, 4);
#if defined(__MWERKS__)
#pragma reverse_bitfields off
#endif

struct type_university_info {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    unsigned int index : 12;
};
SIZE(type_university_info, 4);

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
SIZE(SeaChestInfo, 4);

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
    // Evidence: Dreamcast declares the two bank accessors. No body is known.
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
    // Evidence: Windows uses TArtifact and an int id here. Dreamcast used shorts.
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
SIZE(ExtraInfoUnion, 4);

class TreasureData {
public:
    std::string Message;
    bool HasCustomGuardians;
    armyGroup Guardians;

    DC_ADDRESS(0x0f4790, 0x3c)
    DC_LOC(333, 1)
    TreasureData() : HasCustomGuardians(false) {}
};
SIZE(TreasureData, 0x4c);

// Pandora's boxes store a list of these pairs. A Seer's Hut awards one.
struct SecondarySkillData {
public:
    TSecondarySkill type;
    TSkillMastery level;
};
SIZE(SecondarySkillData, 8);

class BlackBoxData : public TreasureData {
public:
    typedef std::vector<SecondarySkillData> TSecSkillList;
    typedef std::vector<TArtifact> TArtifactList;
    typedef std::vector<SpellID> TSpellList;

    bool HasCustomTreasure;  // +0x4c
    int ExperienceBonus;  // +0x50
    int ManaBonus;  // +0x54
    char MoraleBonus;  // +0x58
    char LuckBonus;  // +0x59
    int ResQty[NUM_RESOURCES];  // +0x5c
    char PrimarySkillBonus[kNumPrimarySkills];  // +0x78
    TSecSkillList SecondarySkills;  // +0x7c
    TArtifactList Artifacts;  // +0x8c
    TSpellList Spells;  // +0x9c
    armyGroup Creatures;  // +0xac

    DC_ADDRESS(0x0f47cc, 0xf0)
    DC_LOC(364, 1)
    BlackBoxData() : HasCustomTreasure(false) {}
};
SIZE(BlackBoxData, 0xe4);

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
SIZE(TTimedEvent, 0x34);

class TTownEvent : public TTimedEvent {
public:
    char TownNum;
    __int64 BuildBuildings;
    unsigned short generatorBonuses[kNumCreatureTypesPerTown];

    DC_ADDRESS(0x0f48d8, 0x30)
    DC_LOC(400, 1)
    TTownEvent() { BuildBuildings = 0; }
    int Read(TAbstractFile* infile, int mapVersion);
    int Save(TAbstractFile* outfile);
    int Load(TAbstractFile* infile, int saveVersion);
};
SIZE(TTownEvent, 0x50);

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
    DC_ADDRESS(0x01f958, 0x1a)
    MAC_ADDRESS(0x127c38, 0x14)
    DC_LOC(565, 1)
    static unsigned _getBitPos(unsigned x, unsigned y)
    {
        return (OBJECT_MASK_HEIGHT - y) * OBJECT_MASK_WIDTH - x - 1;
    }
    CObjectType();
    CObjectType(const TObjectType& source);  // 0x506080
    // Template selection uses this terrain mask. Map files omit it.
    TTerrainMask m_recommendedTerrainMask;
    TAdventureObjectType Type;
    int Extra;
    bool IsUnderlay;
    // The template gets an index when first added to the map. Until
    // then this is -1. Objects copy the index into TypeID.
    short m_mapTypeId;
};
SIZE(CObjectType, 0x44);

class CObject : public ExtraInfoUnion {
public:
    unsigned char x;
    unsigned char y;
    unsigned char z;
    unsigned short TypeID;
    unsigned char frameOffset;
    void FindTrigger(int& result_x, int& result_y) const;
    type_point get_trigger() const;
    CObjectType* get_object_type_ptr() const;
    TAdventureObjectType get_type() const;

    DC_ADDRESS(0x0f4944, 0x60)
    DC_LOC(587, 5)
    CObject()
        : x(NO_MAP_COORDINATE), y(NO_MAP_COORDINATE), z(NO_MAP_COORDINATE),
          TypeID(0xffff)
    {
        extraInfo = 0xffffffff;
        frameOffset = static_cast<unsigned char>(Random(0, 255));
    }

    DC_ADDRESS(0x0bc868, 0x74)
    DC_LOC(595, 5)
    CObject(unsigned char _x, unsigned char _y, unsigned char _z,
            unsigned short _type, unsigned long _extraInfo)
    {
        x = _x;
        y = _y;
        z = _z;
        TypeID = _type;
        extraInfo = _extraInfo;
        frameOffset = static_cast<unsigned char>(Random(0, 255));
    }
};
SIZE(CObject, 0xc);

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
        unsigned short ObjectIndex;
        char CellX : 4;
        char CellY : 4;
        char Height;

        CObject* get_object() const;
    };
    typedef std::vector<TObjectCell> TObjectCellList;
    TObjectCellList ObjectCellList;
    // loadMapLayer widens the serialized unsigned short into this enum.
    TAdventureObjectType type;  // +0x1e
    short objectIndex;  // +0x22
    short object_type_index;  // +0x24

    VA(0x004fd650, 0x3E)
    DC_ADDRESS(0x0f49a4, 0xac)
    MAC_ADDRESS(0x11f354, 0x80)
    DC_LOC(685, 16)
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
        object_type_index = -1;
    }
    TAdventureObjectType get_special_terrain() const;
    const bool HasTriggerableEvent() const;
    TSpecialTerrainType get_special_magic_terrain() const;
    TArtifact GetArtifactIndex() const;
    NewmapCell* get_trigger_cell();
    bool is_diggable() const;
    TAdventureObjectType get_map_object() const;
    unsigned long get_map_extraInfo() const;
    bool cell_is_trigger() const;
};
#pragma pack(pop)

class MonsterData {
public:
    std::string Message;
    int ResQty[NUM_RESOURCES];
    TArtifact Artifact;

    DC_ADDRESS(0x0f4a50, 0x28)
    DC_LOC(735, 3)
    MonsterData() { Artifact = eArtifactNone; }
};
SIZE(MonsterData, 0x30);

// Upgrade a cell from a save made before version 25.
void convert_extra_info(NewmapCell* cell, int saveVersion);

class CSprite;
class TSeerHut;
class type_quest_guard;
struct t_hero_placeholder;
struct type_random_generator;
class type_quest;

class NewfullMap {
public:
    std::vector<CObjectType> ObjectTypes;  // +0x00, first at +0x04
    std::vector<CObject> Objects;  // +0x10, first at +0x14
    std::vector<CSprite*> Sprites;  // +0x20
    std::vector<TreasureData> CustomTreasureList;  // +0x30, first at +0x34
    std::vector<MonsterData> CustomMonsterList;
    std::vector<BlackBoxData> BlackBoxList;  // +0x50, first at +0x54
    std::vector<TSeerHut> SeerHutList;  // +0x60
    std::vector<type_quest_guard> m_questGuardList;  // +0x70
    std::vector<TTimedEvent> TimedEventList;  // +0x80
    std::vector<TTownEvent> TownEventList;  // +0x90
    std::vector<t_hero_placeholder> m_heroPlaceholders;
    // Quest guards and Seer's Huts share these quests. Close deletes them.
    std::vector<type_quest*> m_quests;  // +0xb0
    std::vector<type_random_generator> m_randomDwellings;  // +0xc0

private:
    NewmapCell* cellData;
    int Size;
    bool HasTwoLevels;

public:
    // Templates from objects.txt, grouped by object class.
    std::vector<CObjectType> m_objectTypeTemplates[ADVENTURE_OBJECT_TRAIT_COUNT];
    // @dc-declaration-only: 0x345c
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
    // Select a matching template and add it to the map if necessary.
    void setObjectType(CObject* object, int objectType,
                               int objectIndex, int terrain);
    CObjectType* get_type(TAdventureObjectType objectType, int extra);
    NewfullMap();
    ~NewfullMap();
    void StampObject(NewmapCell& thisCell, NewmapCell::TObjectCell& objCell);
    void GenerateHeightMap(const CObject& obj, char (&map)[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT]);
    int placeObjects();
    int PlaceObject(int ObjectIndex, bool setExtraInfo);
};

DC_ADDRESS(0x002e48, 0xa)
DC_LOC(769, 1)
inline int NewfullMap::GetNumLevels() { return HasTwoLevels + 1; }

DC_ADDRESS(0x0bc8dc, 0x52)
DC_LOC(847, 1)
inline const NewmapCell* NewfullMap::zCell(int x, int y, int z) const
{
    return cellData + x + y * Size + z * Size * Size;
}

// zCell expects valid coordinates.
VA(0x00408770, 0x31)
DC_ADDRESS(0x01f974, 0x52)
DC_LOC(850, 1)
inline NewmapCell* NewfullMap::zCell(int x, int y, int z)
{
    return cellData + x + y * Size + z * Size * Size;
}

DC_ADDRESS(0x0bc930, 0x2c)
DC_LOC(889, 4)
inline const NewmapCell* NewfullMap::cell(int x, int y, int z) const
{
    return zCell(x, y, z);
}

DC_ADDRESS(0x01f9c8, 0x2c)
DC_LOC(895, 4)
inline NewmapCell* NewfullMap::cell(int x, int y, int z)
{
    return zCell(x, y, z);
}

DC_ADDRESS(0x01f9f4, 0x4c)
DC_LOC(906, 3)
inline NewmapCell* NewfullMap::cell(type_point point)
{
    return zCell(point.x, point.y, point.z);
}

VA(0x00529690, 0x33)
DC_ADDRESS(0x01fa40, 0x40)
DC_LOC(914, 7)
inline bool ExtraInfoUnion::PlayerKnowsCell(short player) const
{
    if (player >= 0 && player < kNumPlayers)
        return (item_id.visited_bits & (1 << player)) != 0;
    return false;
}

DC_ADDRESS(0x09c778, 0x8)
DC_LOC(923, 2)
inline bool ExtraInfoUnion::IsCustomized() const { return artifact_info.custom; }

// FLAGGED FOR CLEANUP (accepted for 100%): CodeWarrior needs this cast and
// the four in GetArtifactPrice, GetGardenResource, GetWagonResource and
// get_windmill_resource. VC6 does not, but without them it compiles
// TCampaignBrief's constructor differently. H3_ENUM_BITFIELD drops the
// cast for VC6, so it does not fit here.
DC_ADDRESS(0x09c780, 0xa)
DC_LOC(928, 2)
inline TCreatureType ExtraInfoUnion::GetArtifactDefender() const
{
    return static_cast<TCreatureType>(artifact_info.guard);
}

DC_ADDRESS(0x09c78c, 0xc)
DC_LOC(933, 2)
inline ArtifactPrices ExtraInfoUnion::GetArtifactPrice() const
{
    return static_cast<ArtifactPrices>(artifact_info.price);
}

DC_ADDRESS(0x09c798, 0xa)
DC_LOC(938, 3)
inline enum EGameResource ExtraInfoUnion::GetArtifactResourceCost() const
{
    return artifact_info.resource_price;
}

DC_ADDRESS(0x09c7a4, 0x10)
DC_LOC(944, 2)
inline bool ExtraInfoUnion::IsDefendedArtifact() const
{
    return artifact_info.price == const_artifact_defended;
}

// A campfire stores the resource in the low four bits and the amount above it.
DC_ADDRESS(0x09c7b4, 0xa)
DC_LOC(959, 2)
inline short ExtraInfoUnion::GetCampfireSize() const { return static_cast<short>(extraInfo >> 4); }

DC_ADDRESS(0x09c7c0, 0x6)
DC_LOC(964, 2)
inline enum EGameResource ExtraInfoUnion::GetCampfireResource() const
{
    return EGameResource(extraInfo & 0xf);
}

DC_ADDRESS(0x0bc95c, 0x16)
DC_LOC(969, 3)
inline void ExtraInfoUnion::clear_visited_bits() { item_id.visited_bits = 0; }

// Custom treasure indexes use twelve bits. Monsters have a separate
// eight-bit index in MonsterInfo.
DC_ADDRESS(0x09c7c8, 0xc)
DC_LOC(974, 2)
inline short ExtraInfoUnion::get_custom_index() const { return custom_resource_info.index; }

DC_ADDRESS(0x01fa80, 0x12)
DC_LOC(979, 3)
inline short ExtraInfoUnion::GetItemId() const { return item_id.id; }

DC_ADDRESS(0x09c7d4, 0x32)
DC_LOC(985, 4)
inline void ExtraInfoUnion::SetLeanTo(short id, short amount, EGameResource resource)
{
    lean_to_info.id = id;
    lean_to_info.amount = amount;
    lean_to_info.resource = resource;
}

// The lean-to stores an unsigned resource id.
DC_ADDRESS(0x09c808, 0xc)
DC_LOC(992, 2)
inline short ExtraInfoUnion::GetLeanToAmount() const { return lean_to_info.amount; }

DC_ADDRESS(0x09c814, 0xa)
DC_LOC(997, 2)
inline EGameResource ExtraInfoUnion::GetLeanToResource() const
{
    return EGameResource(lean_to_info.resource);
}

DC_ADDRESS(0x09c820, 0xa)
DC_LOC(1002, 2)
inline bool ExtraInfoUnion::MagicSpringIsFull() const { return magic_spring_info.full; }

DC_ADDRESS(0x09c82c, 0x14)
DC_LOC(1007, 2)
inline void ExtraInfoUnion::FillMagicSpring(bool full) { magic_spring_info.full = full; }

DC_ADDRESS(0x0bc974, 0x3a)
DC_LOC(1012, 4)
inline void ExtraInfoUnion::FillGarden(enum EGameResource resource)
{
    mystic_garden_info.resource = resource;
    mystic_garden_info.full = 1;
}

DC_ADDRESS(0x09c840, 0xa)
DC_LOC(1018, 2)
inline bool ExtraInfoUnion::GardenIsFull() const { return mystic_garden_info.full; }

DC_ADDRESS(0x09c84c, 0xc)
DC_LOC(1023, 2)
inline enum EGameResource ExtraInfoUnion::GetGardenResource() const
{
    return static_cast<EGameResource>(mystic_garden_info.resource);
}

DC_ADDRESS(0x0bc9b0, 0x54)
DC_LOC(1028, 5)
inline void ExtraInfoUnion::SetGarden(short id, EGameResource resource)
{
    mystic_garden_info.id = id;
    mystic_garden_info.resource = resource;
    mystic_garden_info.full = 1;
}

DC_ADDRESS(0x09c858, 0xc)
DC_LOC(1035, 2)
inline void ExtraInfoUnion::SetGardenEmpty() { mystic_garden_info.full = 0; }

DC_ADDRESS(0x0bca04, 0x48)
DC_LOC(1040, 4)
inline void ExtraInfoUnion::SetMagicSpring(short id, bool full)
{
    magic_spring_info.id = id;
    magic_spring_info.full = full;
}

DC_ADDRESS(0x09c864, 0xa)
DC_LOC(1046, 2)
inline SpellID ExtraInfoUnion::get_pyramid_spell() const { return pyramid_info.spell; }

DC_ADDRESS(0x09c870, 0x6)
DC_LOC(1051, 2)
inline bool ExtraInfoUnion::pyramid_is_guarded() const { return pyramid_info.guarded; }

VA(0x004c2330, 0x27)
DC_ADDRESS(0x09c878, 0x20)
DC_LOC(1056, 3)
inline void ExtraInfoUnion::set_pyramid(bool guards, SpellID new_spell)
{
    pyramid_info.guarded = guards;
    pyramid_info.spell = new_spell;
}

// Evidence: CodeWarrior reads these packed enums as signed bytes
// or shorts. VC6 preserves the declared enum type.
#if defined(__MWERKS__)
#define H3_ENUM_BITFIELD(type, field) static_cast<type>(field)
#else
#define H3_ENUM_BITFIELD(type, field) (field)
#endif

DC_ADDRESS(0x09c898, 0xc)
DC_LOC(1063, 2)
inline ScholarAwards ExtraInfoUnion::GetScholarAward() const
{
    return H3_ENUM_BITFIELD(ScholarAwards, scholar_info.award_type);
}

DC_ADDRESS(0x09c8a4, 0xc)
DC_LOC(1068, 2)
inline TPrimarySkill ExtraInfoUnion::GetScholarPrimarySkill() const
{
    return H3_ENUM_BITFIELD(TPrimarySkill, scholar_info.primary_skill);
}

DC_ADDRESS(0x09c8b0, 0xc)
DC_LOC(1073, 2)
inline TSecondarySkill ExtraInfoUnion::GetScholarSecondarySkill() const
{
    return H3_ENUM_BITFIELD(TSecondarySkill, scholar_info.secondary_skill);
}

DC_ADDRESS(0x09c8bc, 0xc)
DC_LOC(1078, 2)
inline SpellID ExtraInfoUnion::GetScholarSpell() const
{
    return scholar_info.spell;
}

DC_ADDRESS(0x0bca4c, 0x7c)
DC_LOC(1084, 6)
inline void ExtraInfoUnion::SetScholar(ScholarAwards award, TPrimarySkill primary,
                                      TSecondarySkill secondary, SpellID spell)
{
    scholar_info.award_type = award;
    scholar_info.primary_skill = primary;
    scholar_info.secondary_skill = secondary;
    scholar_info.spell = spell;
}

DC_ADDRESS(0x09c8c8, 0xe)
DC_LOC(1092, 2)
inline bool ExtraInfoUnion::SkeletonHasTreasure() const { return skeleton_info.has_treasure; }

DC_ADDRESS(0x09c8d8, 0xc)
DC_LOC(1097, 2)
inline TArtifact ExtraInfoUnion::GetSkeletonArtifact() const
{
    return H3_ENUM_BITFIELD(TArtifact, skeleton_info.artifact);
}

DC_ADDRESS(0x09c8e4, 0x32)
DC_LOC(1104, 4)
inline void ExtraInfoUnion::SetSkeleton(int id, bool has_treasure, TArtifact artifact)
{
    skeleton_info.id = id;
    skeleton_info.has_treasure = has_treasure;
    skeleton_info.artifact = artifact;
}

DC_ADDRESS(0x09c918, 0xc)
DC_LOC(1111, 2)
inline SeaChestRewardTypes ExtraInfoUnion::GetSeaChestReward() const
{
    return H3_ENUM_BITFIELD(SeaChestRewardTypes, sea_chest_info.reward);
}

DC_ADDRESS(0x09c924, 0xa)
DC_LOC(1116, 2)
inline TArtifact ExtraInfoUnion::GetSeaChestArtifact() const
{
    return H3_ENUM_BITFIELD(TArtifact, sea_chest_info.artifact);
}

DC_ADDRESS(0x01fa94, 0x14)
DC_LOC(1121, 3)
inline SpellID ExtraInfoUnion::GetShrineSpell() const
{
    return shrine_info.spell;
}

DC_ADDRESS(0x09c930, 0x4)
DC_LOC(1126, 2)  // DC stub
inline TArtifact ExtraInfoUnion::GetTreasureArtifact() const
{
    return H3_ENUM_BITFIELD(TArtifact, treasure_info.artifact);
}

DC_ADDRESS(0x09c934, 0x14)
DC_LOC(1131, 2)
inline short ExtraInfoUnion::GetTreasureSize() const { return treasure_info.gold_amount * 500; }

DC_ADDRESS(0x09c948, 0x8)
DC_LOC(1136, 2)
inline bool ExtraInfoUnion::TreasureIsArtifact() const { return treasure_info.is_artifact; }

DC_ADDRESS(0x01faa8, 0x12)
DC_LOC(1141, 3)
inline WiseTreePrices ExtraInfoUnion::GetTreePrice() const
{
    return H3_ENUM_BITFIELD(WiseTreePrices, tree_info.price);
}

#undef H3_ENUM_BITFIELD

DC_ADDRESS(0x09c950, 0xc)
DC_LOC(1146, 2)
inline void ExtraInfoUnion::EmptyWagon() { wagon_info.full = 0; }

DC_ADDRESS(0x09c95c, 0x8)
DC_LOC(1151, 2)
inline short ExtraInfoUnion::GetWagonAmount() const { return wagon_info.resource_amount; }

DC_ADDRESS(0x09c964, 0xa)
DC_LOC(1156, 2)
inline TArtifact ExtraInfoUnion::GetWagonArtifact() const
{
    return wagon_info.artifact;
}

DC_ADDRESS(0x09c970, 0xc)
DC_LOC(1161, 2)
inline enum EGameResource ExtraInfoUnion::GetWagonResource() const
{
    return static_cast<EGameResource>(wagon_info.resource);
}

DC_ADDRESS(0x09c97c, 0xa)
DC_LOC(1166, 2)
inline bool ExtraInfoUnion::WagonHasArtifact() const { return wagon_info.has_artifact; }

DC_ADDRESS(0x09c988, 0xe)
DC_LOC(1171, 2)
inline bool ExtraInfoUnion::WagonIsFull() const { return wagon_info.full; }

VA(0x004c2360, 0x27)
DC_ADDRESS(0x0bcac8, 0x74)
DC_LOC(1176, 7)
inline void ExtraInfoUnion::SetWagon(EGameResource resource, short amount)
{
    wagon_info.resource = resource;
    wagon_info.resource_amount = amount;
    wagon_info.full = 1;
    wagon_info.has_artifact = 0;
    wagon_info.visited_bits = 0;
}

VA(0x004c2390, 0x21)
DC_ADDRESS(0x0bcb3c, 0x58)
DC_LOC(1185, 6)
inline void ExtraInfoUnion::SetWagon(TArtifact artifact)
{
    wagon_info.artifact = artifact;
    wagon_info.full = 1;
    wagon_info.has_artifact = 1;
    wagon_info.visited_bits = 0;
}

DC_ADDRESS(0x09c998, 0xa)
DC_LOC(1193, 2)
inline void ExtraInfoUnion::empty_tomb() { tomb_info.full = 0; }

DC_ADDRESS(0x09c9a4, 0xa)
DC_LOC(1198, 2)
inline TArtifact ExtraInfoUnion::get_tomb_artifact() const
{
    return tomb_info.artifact;
}

DC_ADDRESS(0x09c9b0, 0x6)
DC_LOC(1203, 2)
inline bool ExtraInfoUnion::tomb_is_full() const { return tomb_info.full; }

DC_ADDRESS(0x0bcb94, 0x48)
DC_LOC(1208, 5)
inline void ExtraInfoUnion::set_tomb(TArtifact artifact)
{
    tomb_info.artifact = artifact;
    tomb_info.full = 1;
    tomb_info.visited_bits = 0;
}

DC_ADDRESS(0x01fabc, 0x1a)
DC_LOC(1220, 3)
inline short ExtraInfoUnion::get_wheel_gold() const { return water_wheel_info.amount * 500; }

DC_ADDRESS(0x09c9b8, 0x2c)
DC_LOC(1225, 3)
inline void ExtraInfoUnion::set_wheel_gold(short amount) { water_wheel_info.amount = amount / 500; }

DC_ADDRESS(0x01fad8, 0x16)
DC_LOC(1230, 3)
inline short ExtraInfoUnion::get_windmill_amount() const { return wind_mill_info.amount; }

DC_ADDRESS(0x09c9e4, 0xc)
DC_LOC(1235, 2)
inline enum EGameResource ExtraInfoUnion::get_windmill_resource() const
{
    return static_cast<EGameResource>(wind_mill_info.resource);
}

DC_ADDRESS(0x09c9f0, 0x24)
DC_LOC(1240, 3)
inline void ExtraInfoUnion::set_windmill(enum EGameResource resource, short amount)
{
    wind_mill_info.resource = resource;
    wind_mill_info.amount = amount;
}

DC_ADDRESS(0x01faf0, 0x14)
DC_LOC(1246, 3)
inline TSecondarySkill ExtraInfoUnion::get_witch_skill() const
{
    return witch_hut_info.skill;
}

VA(0x004c23c0, 0x1c)
DC_ADDRESS(0x0bcbdc, 0x3c)
DC_LOC(1251, 4)
inline void ExtraInfoUnion::set_witch_skill(TSecondarySkill skill)
{
    witch_hut_info.skill = skill;
    witch_hut_info.visited_bits = 0;
}

// Dreamcast masks the index to seven bits. The game now uses the full word.
DC_ADDRESS(0x09ca14, 0x8)
DC_LOC(1260, 2)
inline TArtifact NewmapCell::GetArtifactIndex() const
{
    return TArtifact(objectIndex);
}

DC_ADDRESS(0x0f4a78, 0x24)
DC_LOC(1269, 3)
inline TAdventureObjectType CObject::get_type() const
{
    return get_object_type_ptr()->Type;
}

#endif  /* HOMM3_MAPCELL_H */
