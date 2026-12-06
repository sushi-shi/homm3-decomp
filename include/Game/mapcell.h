#ifndef HOMM3_MAPCELL_H
#define HOMM3_MAPCELL_H

#include "playercount.h"
#include "objectmask.h"

#include <string>
#include <vector>

#include "artifact.h"
#include "herospec.h"
#include "primaryskill.h"
#include "secondaryskill.h"
#include "terrain_type.h"
#include "town.h"

class BlackBoxData;
struct type_creature_bank;
struct type_university;
struct tagRECT;

class CObject;

#include "adventureobjecttype.h"

struct LegacyArtifactInfo {
public:
    signed long m_price : 4;
    TCreatureType m_guard : 8;
    EGameResource m_resourcePrice : 4;
    unsigned long m_guardQty : 15;
    unsigned long m_custom : 1;
};

struct LegacySkeletonInfo {
public:
    unsigned long m_id : 5;
    unsigned long m_unused : 1;
    unsigned long m_artifact : 7;
    unsigned long m_hasTreasure : 1;
    unsigned long m_tail : 18;
};

struct LegacyMonsterInfo {
public:
    unsigned long m_qty : 12;
    signed long m_disposition : 5;
    unsigned long m_neverFlee : 1;
    unsigned long m_dontGrow : 1;
    unsigned long m_index : 12;
    unsigned long m_custom : 1;
};

struct LegacyPyramidInfo {
public:
    unsigned long m_guarded : 1;
    unsigned long m_unused : 3;
    unsigned long m_visitedBits : 8;
    signed long m_spell : 8;
    unsigned long m_tail : 12;
};

struct LegacyTreasureInfo {
public:
    signed long m_artifact : 8;
    unsigned long m_isArtifact : 1;
    unsigned long m_goldAmount : 4;
    unsigned long m_tail : 19;
};

struct LegacyWagonInfo {
public:
    unsigned long m_resourceAmount : 5;
    unsigned long m_visitedBits : 8;
    unsigned long m_full : 1;
    unsigned long m_hasArtifact : 1;
    TArtifact m_artifact : 8;
    EGameResource m_resource : 4;
    unsigned long m_tail : 5;
};

struct LegacyTombInfo {
public:
    unsigned long m_full : 1;
    unsigned long m_unused : 4;
    unsigned long m_visitedBits : 8;
    signed long m_artifact : 8;
    unsigned long m_tail : 11;
};

struct ShipyardInfo {
public:
    enum { NO_BOAT = 0xff };
    signed int owner : 8;
    unsigned int boatX : 8;
    unsigned int boatY : 8;
    unsigned int unused : 8;
};

// The wandering-monster arm of the cell's extra-info dword.
struct MonsterInfo {
public:
    unsigned long qty : 12;
    signed long disposition : 5;
    unsigned long never_flee : 1;
    unsigned long dont_grow : 1;
    unsigned long index : 8;
    // The weekly growth's fraction in sixteenths of a creature: PerWeek
    // grows (m_qty << 4) + this by a tenth and keeps the low four bits.
    unsigned long m_growthRemainder : 4;
    unsigned long custom : 1;
};

// The treasure chest's arm. advManager::DoEventTreasure fixes three
// lanes: a SIGNED ten-bit artifact id at bits 0..9, the "this chest holds
// an artifact" flag at bit 10 and a four-bit UNSIGNED gold count at bits
// 11..14 in units of 500.
struct TreasureInfo {
public:
    signed long artifact : 10;
    unsigned int is_artifact : 1;
    unsigned int gold_amount : 4;
};

// The scholar's arm - four lanes, one per award kind plus the selector.
// advManager::DoEventScholar reads every one of them SIGNED: the award at
// bits 0..2, the primary skill at bits 3..5, the secondary skill at bits
// 6..12 and the spell at bits 13..22. Only ONE of the three payload lanes
// is ever read on a given visit, which is what the award selects.

enum ScholarAwards {
    const_scholar_primary_skill = 0,
    const_scholar_secondary_skill = 1,
    const_scholar_spell = 2
};

struct ScholarInfo {
public:
    signed long award_type : 3;
    signed long primary_skill : 3;
    signed long secondary_skill : 7;
    signed long spell : 10;
};

struct ShrineInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    signed long spell : 10;
};

// It lives beside MapArtifactInfo rather than in events.h: the enum is part
// of the packed map-cell representation and is also the return type of
// ExtraInfoUnion::GetArtifactPrice.
enum ArtifactPrices {
    const_free_artifact = 0,
    const_artifact_costs_2000 = 1,
    const_artifact_requires_wisdom = 2,
    const_artifact_requires_leadership = 3,
    const_artifact_costs_2500 = 4,
    const_artifact_costs_3000 = 5,
    const_artifact_defended = 6
};

// Keeping this narrow avoids importing the remaining eighteen bitfield
// views into its TU.

struct WaterWheelInfo {
public:
    unsigned int amount : 5;
    unsigned int visited_bits : 8;
};

// do_event_windmill reads a SIGNED four-bit resource id at bits 0..3 and
// an UNSIGNED four-bit amount at bits 13..16.
struct WindMillInfo {
public:
    EGameResource resource : 4;
    unsigned int unused : 1;
    unsigned int visited_bits : 8;
    unsigned int amount : 4;
};

// DoEventLeanTo reads a five-bit id at bits 0..4, an UNSIGNED four-bit
// amount at bits 6..9 and an UNSIGNED four-bit resource id at bits
// 10..13. Emptying the lean-to rewrites all three fields at once.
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

// do_event_warrior_tomb reads a ONE-BIT occupancy flag at bit 0 and a
// SIGNED ten-bit artifact id at bits 13..22; emptying the tomb clears bit 0
// alone, so the two lanes are separate fields rather than one packed value.
struct TombInfo {
public:
    unsigned int full : 1;
    unsigned int unused : 4;
    unsigned int visited_bits : 8;
    signed long artifact : 10;
};

// do_event_witch_hut reads a SIGNED seven-bit secondary-skill id at bits
// 13..19 and compares it with -1 - the all-ones encoding this header
// already names WitchHutNoSkillMask, i.e. exactly these seven bits.
struct WitchHutInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    signed long skill : 7;
};

// The Fountain of Fortune's luck tier, a SIGNED four-bit field at bits
// 13..16.
struct FountainOfFortuneInfo {
public:
    unsigned int unused : 5;
    unsigned int visited_bits : 8;
    int luck_bonus : 4;
};

struct MapIdInfo {
public:
    unsigned int id : 5;
    unsigned int visited_bits : 8;
    unsigned int unused : 6;
    unsigned int custom_index : 12;
    unsigned int custom : 1;
};

// The BlackBoxList index of a Pandora's box; advManager::get_black_box
// masks it to ten bits.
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
    unsigned long guarded : 1;
    unsigned long unused : 4;
    unsigned long visited_bits : 8;
    signed long spell : 8;
};

struct WagonInfo {
    unsigned int resource_amount : 5;
    unsigned int visited_bits : 8;
    unsigned int full : 1;
    unsigned int has_artifact : 1;
    TArtifact artifact : 10;
    EGameResource resource : 4;
};

// DoEventSkeleton - the Corpse, adventure object 22, whose per-player flag
// game.h already names DeadGuyFlags. Three lanes: a five-bit UNSIGNED item
// id at bits 0..4, read with a BYTE load; a SIGNED ten-bit artifact at bits
// 6..15; and the "still holds something" flag at bit 16. Bit 5 belongs to
// nobody.
struct SkeletonInfo {
public:
    unsigned int id : 5;
    unsigned int unused : 1;
    signed long artifact : 10;
    unsigned int has_treasure : 1;
};

struct MapArtifactInfo {
public:
    ArtifactPrices price : 4;
    TCreatureType guard : 9;
    EGameResource resource_price : 4;
    unsigned long guard_qty : 14;
    unsigned long custom : 1;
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

// The RESOURCE arm in RandomizeEvents preserves the upper 13 bits while
// assigning qty.
struct CustomResourceInfo {
public:
    unsigned int qty : 19;
    unsigned int index : 12;
    unsigned int custom : 1;
};

struct type_university_info {
public:
    unsigned long unused : 5;
    unsigned long visited_bits : 8;
    unsigned long index : 12;
};

// The sea chest's arm. advManager::DoEventSeaChest reads a SIGNED
// three-bit reward kind at bits 0..2 and a SIGNED ten-bit artifact at
// bits 3..12.
struct SeaChestInfo {
public:
    signed long reward : 3;
    signed long artifact : 10;
};

struct ExtraInfoUnion {
public:
    union {
        unsigned long extraInfo;
        MapIdInfo item_id;
        FountainOfFortuneInfo fountain_of_fortune_info;
        ShipyardInfo shipyard_info;
        BlackBoxInfo black_box_info;
        MapArtifactInfo artifact_info;
        type_creature_bank_info creature_bank_info;
        CustomMapArtifactInfo custom_artifact_info;
        EventInfo event_info;
        LeanToInfo lean_to_info;
        MagicSpringInfo magic_spring_info;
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
        WitchHutInfo witch_hut_info;
    };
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
    int GetSeaChestReward() const;
    TArtifact GetSeaChestArtifact() const;
    SpellID GetShrineSpell() const;
    bool SkeletonHasTreasure() const;
    int GetSkeletonArtifact() const;
    void SetSkeleton(int id, bool has_treasure, short artifact);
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
    std::basic_string<char, std::char_traits<char>, std::allocator<char> > Message;
    unsigned char HasCustomGuardians;
    armyGroup Guardians;

    TreasureData() : HasCustomGuardians(0) {}
};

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

    unsigned char HasCustomTreasure;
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

    BlackBoxData() : HasCustomTreasure(0) {}
};

class TAbstractFile;

class TTimedEvent {
public:
    std::basic_string<char, std::char_traits<char>, std::allocator<char> > Message;
    int ResQty[NUM_RESOURCES];
    unsigned char PlayerFlags;
    unsigned char m_applyToHuman;
    unsigned char ApplyToComputer;
    unsigned short FirstTime;
    unsigned short Interval;
    // The map file's format version is a second argument, gating the
    // apply-to-human flag at MAP_FORMAT_SHADOW_OF_DEATH (Load's save
    // version gate is 42).
    int Read(TAbstractFile* infile, int mapVersion);
    int Save(TAbstractFile* outfile);
    int Load(TAbstractFile* infile, int saveVersion);
};

class TTownEvent : public TTimedEvent {
public:
    char TownNum;
    __int64 BuildBuildings;
    unsigned short generatorBonuses[7];

    TTownEvent() { BuildBuildings = 0; }
    // Complete forwards the additional version argument to the base reader.
    int Read(TAbstractFile* infile, int mapVersion);
    int Save(TAbstractFile* outfile);
    int Load(TAbstractFile* infile, int saveVersion);
};

struct TObjectType;
int __fastcall Random(int min, int max);

class CObjectType {
public:
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        ImageName;
    char Width;
    char Height;
    std::bitset<OBJECT_MASK_CELLS> PlacementMask;
    std::bitset<OBJECT_MASK_CELLS> PassableMask;
    std::bitset<OBJECT_MASK_CELLS> ShadowMask;
    std::bitset<OBJECT_MASK_CELLS> TriggerMask;

    static unsigned _getBitPos(unsigned x, unsigned y)
    {
        return (OBJECT_MASK_HEIGHT - y) * OBJECT_MASK_WIDTH - x - 1;
    }
    CObjectType() {}
    // The table loader converts an existing record; no nullable source is
    // used.
    CObjectType(const TObjectType& source);
    // FOUR bytes and unchanged in layout, but not padding: the default
    // constructor CObjectType's `resize` temporary runs calls SIX
    // sub-constructors, and the sixth targets this slot through
    // std::bitset<10>::_Tidy, where the four masks above go through the
    // bitset<48> _Tidy. `char pad_34[4]` emits five and cannot produce the
    // sixth.

    // Complete conversion copies TObjectType's recommended-terrain mask
    // here. setObjectType uses it to choose a terrain-appropriate
    // template. Map serialization omits this cache.
    std::bitset<kNumTerrainTypes> m_recommendedTerrainMask;
    // A scalar preserves that field and its single generated copy; no
    // alternative view exists.
    TAdventureObjectType Type;
    int Extra;
    // The constructor copies TObjectType's getBUnderlay() and
    // DrawUnderlay draws exactly these objects.
    unsigned char IsUnderlay;
    unsigned short m_objectTypeIndex;
};

// Complete's readers/writers use the same payload and offsets.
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

    CObject() : x(0xff), y(0xff), z(0xff), TypeID(0xffff)
    {
        extraInfo = 0xffffffff;
        frameOffset = static_cast<unsigned char>(Random(0, 255));
    }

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

#pragma pack(push, 1)
class NewmapCell : public ExtraInfoUnion {
public:
    TTerrainType GroundSet : 8;
    int GroundIndex : 8;
    TRiverType RiverSet : 8;
    int RiverIndex : 8;
    TRoadType RoadSet : 8;
    int RoadIndex : 8;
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

    struct TObjectCell {
        unsigned short ObjectIndex;
        signed char CellX : 4;
        signed char CellY : 4;
        char Height;

        CObject* get_object() const;
    };
    typedef std::vector<TObjectCell> TObjectCellList;
    TObjectCellList ObjectCellList;
    // loadMapLayer widens the serialized unsigned short into this enum.
    TAdventureObjectType type;
    short objectIndex;
    short object_type_index;

    // The vector-construction callback belongs to this header body.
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
    int getMagicTerrainType();
    TArtifact GetArtifactIndex() const;
    NewmapCell* get_trigger_cell();
    bool is_diggable() const;
    TAdventureObjectType get_map_object() const;
    unsigned long get_map_extraInfo() const;
    bool cell_is_trigger() const;
};
#pragma pack(pop)

enum EMonsterQuantityPreset {
    MONSTER_QTY_UNRESOLVED = 0,
    MONSTER_QTY_RANDOM_1_7 = 1,
    MONSTER_QTY_RANDOM_1_10 = 2,
    MONSTER_QTY_RANDOM_4_10 = 3,
    MONSTER_QTY_FIXED_10 = 4
};

class MonsterData {
public:
    std::basic_string<char, std::char_traits<char>, std::allocator<char> > Message;
    int ResQty[NUM_RESOURCES];
    // The map and save formats encode different widths; decode those at the
    // stream boundary.
    TArtifact Artifact;

    MonsterData() { Artifact = eArtifactNone; }
};

void upgradeCellExtraInfo(NewmapCell* cell, int saveVersion);

// --- type_obscuring_object ---

class CObjectType;
class CSprite;
class TreasureData;
class MonsterData;
class TSeerHut;
class TQuestGuard;
class TTimedEvent;
class TTownEvent;
struct HeroPlaceholderData;
struct RandomDwellingData;
class CMapObjectData;

class NewfullMap {
public:
    std::vector<CObjectType> ObjectTypes;
    std::vector<CObject> Objects;
    std::vector<CSprite*> Sprites;
    std::vector<TreasureData> CustomTreasureList;
    // DoWanderingMonsterResult indexes it with the cell's eight-bit
    // custom-record field and a 48-byte stride, which is exactly
    // sizeof(MonsterData) once the Dinkumware string is 16 wide.
    std::vector<MonsterData> CustomMonsterList;
    std::vector<BlackBoxData> BlackBoxList;
    std::vector<TSeerHut> SeerHutList;
    std::vector<TQuestGuard> m_questGuardList;
    std::vector<TTimedEvent> TimedEventList;
    std::vector<TTownEvent> TownEventList;
    std::vector<HeroPlaceholderData> m_heroPlaceholders;
    std::vector<CMapObjectData*> m_mapObjectData;
    std::vector<RandomDwellingData> m_randomDwellings;

private:
    NewmapCell* cellData;
    int Size;
    unsigned char HasTwoLevels;

public:
    std::vector<CObjectType> m_objectTypeIndex[232];
    int GetMapSize() const { return Size; }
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
    int Save(TAbstractFile* outfile, int size, unsigned char two_layers);
    // The fourth is the map version, and Read forwards it verbatim to
    // readMapObjects and readTimedEventList and reads it nowhere else.
    int Read(TAbstractFile* infile, int size, bool two_layers,
             int mapVersion);

private:
    int readMapObjects(TAbstractFile* infile, int mapVersion);
    int loadMapObjects(TAbstractFile* infile);

public:
    // Load reaches it, and only when the save version is at least 25.
    void loadQuestGuardList(TAbstractFile* infile, int saveVersion);
    // Reached by BOTH readMapObjects and loadMapObjects, right after the
    // object-type list is deserialized. It rebuilds the per-class
    // object-type index.
    void rebuildObjectTypeIndex();
    void resolveRandomDwellings();
    void initializeShipyardBoatPositions();
    int readObjectType(TAbstractFile* infile, CObjectType& tempObjectType);
    int saveObjectType(TAbstractFile* outfile, CObjectType* tempObjectType);
    int loadObjectType(TAbstractFile* infile, CObjectType* tempObjectType);
    int saveObject(TAbstractFile* outfile, CObject& tempObject);
    int loadObject(TAbstractFile* infile, CObject* tempObject);

private:
    void Init(int size, bool two_layers);
    void Close();
    // The layer index is the third argument, and the return is the cell
    // count (size * size), not a status.
    int readMapLayer(TAbstractFile* infile, int size, int layer);
    int saveMapObjects(TAbstractFile* outfile);
    // A fourth argument, the save version, which reaches only the
    // per-cell upgrade pass.
    int loadMapLayer(TAbstractFile* infile, int size, int layer,
                     int saveVersion);

public:
    int readTreasureData(TAbstractFile* infile, TreasureData* treasure);
    int saveBlackBox(TAbstractFile* outfile, BlackBoxData* thisBox);
    int saveTreasureData(TAbstractFile* outfile, TreasureData* thisTreasure);
    int saveMonsterData(TAbstractFile* outfile, MonsterData* thisMonster);

private:
    int saveMapLayer(TAbstractFile* outfile, int size, int layer);

public:
    int loadBlackBoxList(TAbstractFile* infile, int saveVersion);
    int loadBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                     int saveVersion);
    int loadMonsterList(TAbstractFile* infile);
    int loadSeerList(TAbstractFile* infile, int saveVersion);
    int saveSeerList(TAbstractFile* outfile);
    void saveQuestGuardList(TAbstractFile* outfile);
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
    int readBlackBox(TAbstractFile* infile, BlackBoxData& thisBox,
                     int mapVersion);
    int readBlackBoxData(TAbstractFile* infile, CObject* blackboxObject,
                         int mapVersion);
    int readEventData(TAbstractFile* infile, CObject* eventObject,
                      int mapVersion);
    int readMonsterData(TAbstractFile* infile, CObject* monsterObject);
    int readScholarData(TAbstractFile* infile, CObject* scholarObject);
    int readSeerData(TAbstractFile* infile, CObject* seerObject);
    void readHeroPlaceholderData(TAbstractFile* infile, CObject* tempObject);
    void readRandomDwellingData(TAbstractFile* infile, CObject* object);
    void readRandomDwellingLevelData(TAbstractFile* infile, CObject* object);
    void readRandomDwellingFactionData(TAbstractFile* infile, CObject* object);
    void readQuestGuardData(TAbstractFile* infile, CObject* tempObject);
    int readObject(TAbstractFile* infile, CObject* tempObject, int mapVersion);
    // Three arguments, readGarrisonData's divergence again: readObject
    // pushes the map version to both of these as well.
    int readTownData(TAbstractFile* infile, CObject* townObject,
                     int mapVersion);
    int readHeroData(TAbstractFile* infile, CObject* heroObject,
                     int mapVersion);
    int readGarrisonData(TAbstractFile* infile, CObject* garrisonObject,
                         int mapVersion);
    // advManager::EraseObj re-derives every touched cell's extra info
    // through it once the object's entry has been spliced out.
    void CalculateCellExtra(NewmapCell& thisCell, bool bSetExtraInfo);
    int readSignData(TAbstractFile* infile, CObject* signObject);
    int readMineData(TAbstractFile* infile, CObject* mineObject);
    int readAbandonedMineData(TAbstractFile* infile, CObject* mineObject);
    int loadTreasureList(TAbstractFile* infile);

private:
    void calc_cell_extra(NewmapCell& thisCell, bool bSetExtraInfo);

public:
    // Role-based names. DoCombat broadcasts the defeated hero and winning
    // player; monster removal broadcasts the defeated/joined/fled stack's
    // location.
    void notifyHeroDefeated(int heroId, int player);
    void notifyMonsterDefeated(type_point point, int player);
    void loadObjectTypeTemplates();
    // Its behavior selects or appends the matching object-type/sprite pair
    // and writes the resulting type index.
    void setObjectType(CObject* object, int objectType,
                               int objectIndex, int terrain);
    // Used by ConvertObject and hiscore. It scans
    // object_type_index[objectType] backwards for a matching extra and
    // returns its address.
    CObjectType* findObjectType(int objectType, int extra);
    NewfullMap();
    ~NewfullMap();
    void StampObject(NewmapCell& thisCell, NewmapCell::TObjectCell& objectCell);
    void GenerateHeightMap(const CObject* object, signed char heightMap[OBJECT_MASK_WIDTH][OBJECT_MASK_HEIGHT]);
    int placeObjects();
    int PlaceObject(int ObjectIndex, bool setExtraInfo);
};

inline int NewfullMap::GetNumLevels() { return HasTwoLevels + 1; }

inline const NewmapCell* NewfullMap::zCell(int x, int y, int z) const
{
    return cellData + x + y * Size + z * Size * Size;
}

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

// The visited-player mask is eight bits at +5.
inline bool ExtraInfoUnion::PlayerKnowsCell(short player) const
{
    if (player < 0 || player >= kNumPlayers)
        return false;
    return (item_id.visited_bits & (1 << player)) != 0;
}

inline bool ExtraInfoUnion::IsCustomized() const { return artifact_info.custom != 0; }

inline TCreatureType ExtraInfoUnion::GetArtifactDefender() const
{
    return (TCreatureType)artifact_info.guard;
}

inline ArtifactPrices ExtraInfoUnion::GetArtifactPrice() const
{
    return (ArtifactPrices)artifact_info.price;
}

inline enum EGameResource ExtraInfoUnion::GetArtifactResourceCost() const
{
    return artifact_info.resource_price;
}

inline bool ExtraInfoUnion::IsDefendedArtifact() const
{
    return artifact_info.price == const_artifact_defended;
}

inline short ExtraInfoUnion::GetCampfireSize() const { return static_cast<short>(extraInfo >> 4); }

inline enum EGameResource ExtraInfoUnion::GetCampfireResource() const
{
    return EGameResource(extraInfo & 0xf);
}

inline void ExtraInfoUnion::clear_visited_bits() { item_id.visited_bits = 0; }

inline short ExtraInfoUnion::get_custom_index() const { return monster_info.index; }

inline short ExtraInfoUnion::GetItemId() const { return item_id.id; }

inline void ExtraInfoUnion::SetLeanTo(short id, short amount, EGameResource resource)
{
    lean_to_info.id = id;
    lean_to_info.amount = amount;
    lean_to_info.resource = resource;
}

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
    return (EGameResource)mystic_garden_info.resource;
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

// Native get_pyramid_spell/set_pyramid publics both name the SpellID enum.
inline SpellID ExtraInfoUnion::get_pyramid_spell() const { return SpellID(pyramid_info.spell); }

inline bool ExtraInfoUnion::pyramid_is_guarded() const { return pyramid_info.guarded; }

inline void ExtraInfoUnion::set_pyramid(bool guards, SpellID new_spell)
{
    pyramid_info.guarded = guards;
    pyramid_info.spell = new_spell;
}

// All four scholar reward fields are signed.
inline ScholarAwards ExtraInfoUnion::GetScholarAward() const
{
    return ScholarAwards(scholar_info.award_type);
}

inline TPrimarySkill ExtraInfoUnion::GetScholarPrimarySkill() const
{
    return TPrimarySkill(scholar_info.primary_skill);
}

inline TSecondarySkill ExtraInfoUnion::GetScholarSecondarySkill() const
{
    return TSecondarySkill(scholar_info.secondary_skill);
}

inline SpellID ExtraInfoUnion::GetScholarSpell() const
{
    return SpellID(scholar_info.spell);
}

inline void ExtraInfoUnion::SetScholar(ScholarAwards award, TPrimarySkill primary,
                                      TSecondarySkill secondary, SpellID spell)
{
    scholar_info.award_type = award;
    scholar_info.primary_skill = primary;
    scholar_info.secondary_skill = secondary;
    scholar_info.spell = spell;
}

// The corpse's four MapCell.h accessors.
inline bool ExtraInfoUnion::SkeletonHasTreasure() const { return skeleton_info.has_treasure; }

inline int ExtraInfoUnion::GetSkeletonArtifact() const { return skeleton_info.artifact; }

inline void ExtraInfoUnion::SetSkeleton(int id, bool has_treasure, short artifact)
{
    skeleton_info.id = id;
    skeleton_info.artifact = artifact;
    skeleton_info.has_treasure = has_treasure;
}

// The original return domains are SeaChestRewardTypes / TArtifact.
inline int ExtraInfoUnion::GetSeaChestReward() const { return sea_chest_info.reward; }

inline TArtifact ExtraInfoUnion::GetSeaChestArtifact() const
{
    return TArtifact(sea_chest_info.artifact);
}

inline SpellID ExtraInfoUnion::GetShrineSpell() const
{
    return SpellID(shrine_info.spell);
}

// The artifact is signed; the gold amount is truncated to a short after
// multiplying the stored count by 500.
inline TArtifact ExtraInfoUnion::GetTreasureArtifact() const
{
    return TArtifact(treasure_info.artifact);
}

inline short ExtraInfoUnion::GetTreasureSize() const { return treasure_info.gold_amount * 500; }

inline bool ExtraInfoUnion::TreasureIsArtifact() const { return treasure_info.is_artifact; }

inline WiseTreePrices ExtraInfoUnion::GetTreePrice() const
{
    return WiseTreePrices(tree_info.price);
}

inline void ExtraInfoUnion::EmptyWagon() { wagon_info.full = 0; }

inline short ExtraInfoUnion::GetWagonAmount() const { return wagon_info.resource_amount; }

inline TArtifact ExtraInfoUnion::GetWagonArtifact() const
{
    return wagon_info.artifact;
}

inline enum EGameResource ExtraInfoUnion::GetWagonResource() const
{
    return (EGameResource)wagon_info.resource;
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
    return TArtifact(tomb_info.artifact);
}

inline bool ExtraInfoUnion::tomb_is_full() const { return tomb_info.full; }

inline void ExtraInfoUnion::set_tomb(TArtifact artifact)
{
    tomb_info.artifact = artifact;
    tomb_info.full = 1;
    tomb_info.visited_bits = 0;
}

// The wheel's *500 lives inside get_wheel_gold (hence the short
// truncation of the product), and set_windmill writes both fields.
inline short ExtraInfoUnion::get_wheel_gold() const { return water_wheel_info.amount * 500; }

inline void ExtraInfoUnion::set_wheel_gold(short amount) { water_wheel_info.amount = amount / 500; }

inline short ExtraInfoUnion::get_windmill_amount() const { return wind_mill_info.amount; }

inline enum EGameResource ExtraInfoUnion::get_windmill_resource() const
{
    return (EGameResource)wind_mill_info.resource;
}

inline void ExtraInfoUnion::set_windmill(enum EGameResource resource, short amount)
{
    wind_mill_info.resource = resource;
    wind_mill_info.amount = amount;
}

inline TSecondarySkill ExtraInfoUnion::get_witch_skill() const
{
    return TSecondarySkill(witch_hut_info.skill);
}

inline void ExtraInfoUnion::set_witch_skill(TSecondarySkill skill)
{
    witch_hut_info.skill = skill;
    witch_hut_info.visited_bits = 0;
}

inline TArtifact NewmapCell::GetArtifactIndex() const
{
    // The packed signed ordinal crosses the enum boundary in this source
    // accessor.
    return TArtifact(objectIndex);
}

inline TAdventureObjectType CObject::get_type() const
{
    return get_object_type_ptr()->Type;
}

#endif
