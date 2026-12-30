#ifndef HOMM3_HERO_H
#define HOMM3_HERO_H

#include <algorithm>
#include <string>

#include "adventureobjecttype.h"
#include "advmgr_popup.h"
#include "armygrp.h"
#include "artifact.h"
#include "csprite.h"
#include "heroid.h"
#include "herospec.h"
#include "primaryskill.h"
#include "spellschool.h"

#include "heroclass.h"
#include "herotraits.h"

class NewmapCell;

// Heroes and boats remember the map object they cover so it can be
// restored when they move.
class type_obscuring_object {
public:
    type_obscuring_object();
    type_point get_location() const;
    TAdventureObjectType get_obscured_object() const;
    bool get_obscured_trigger() const;
    class mine* get_obscured_mine() const;
    class town* get_obscured_town() const;

    TAdventureObjectType get_obscured_type() const { return type; }

    bool obscured_is_trigger() const { return was_trigger; }

    unsigned long get_obscured_extra_info() const { return extra_info; }

    void initialize();
    bool is_on_map() const;
    bool load(TAbstractFile* infile);
    bool obscures_town() const;
    void restore_cell();
    // Mark the object off the map without writing its saved cell back.
    void forget_cell() { valid = false; }
    // An object whose saved cell lies off the map (an old or damaged
    // save) can be lifted from the cell it really covers.
    bool obscured_cell_on_map() const;
    void relocate_obscured_cell(type_point point) { obscured_location = point; }
    // Change the record of the covered object without touching the map.
    void set_obscured_object(TAdventureObjectType new_type, unsigned long new_extra_info)
    {
        type = new_type;
        extra_info = new_extra_info;
    }
    bool save(TAbstractFile* outfile);

    short mapX;
    short mapY;
    short mapZ;

protected:
    void obscure_cell(TAdventureObjectType new_type, long id);

private:
    bool valid;
    type_point obscured_location;
    TAdventureObjectType type;
    bool was_trigger;
    unsigned long extra_info;
};

inline bool type_obscuring_object::is_on_map() const
{
    return valid;
}

inline TAdventureObjectType type_obscuring_object::get_obscured_object() const
{
    if (valid)
        return type;
    return NOTHING;
}

inline type_point type_obscuring_object::get_location() const
{
    return type_point(mapX, mapY, mapZ);
}

inline bool type_obscuring_object::obscures_town() const
{
    return valid && was_trigger && type == TOWN;
}

inline bool type_obscuring_object::get_obscured_trigger() const
{
    return valid && was_trigger;
}

// Like a hero, a boat can temporarily cover another object on the map.
class boat : public type_obscuring_object {
public:
    unsigned char allocated;
    unsigned char id;
    signed char type;
    signed char facing;
    signed char playerOwner;
    THeroID occupying_hero;
    unsigned char occupied;

    boat() : allocated(0) {}

    bool GetHflip() { return facing > MAP_DIRECTION_SOUTH; }
    hero_seqid GetStandSequence();

    void obscure_cell()
    {
        type_obscuring_object::obscure_cell(BOAT, id);
    }
};

#pragma pack(push, 1)

struct type_artifact {
public:
    TArtifact type;
    SpellID spell;

    type_artifact(TArtifact artifact = eArtifactNone)
    {
        type = artifact;
        spell = eSpellNone;
    }

    // Scrolls carry both the artifact ID and the spell they teach.
    explicit type_artifact(SpellID new_spell)
    {
        type = eArtifactSpellScroll;
        spell = new_spell;
    }
    void get_rollover_text(char* buffer) const;
    std::string get_description() const;
};

// Retreat and surrender affect the garrison and the hero's return to the tavern.
extern bool gbRetreatWin;
extern bool gbSurrenderWin;

// The town screen suppresses the hero list.
extern int castleOpen;
// Campaign maps ignore custom experience below the starting roll's minimum.
const int MIN_STARTING_HERO_EXPERIENCE = 40;

// A map event can finish the pickup or mark a visit before the hero
// chooses a skill. The event then calls CheckLevel itself.
#define DEFER_LEVEL_CHECK 0
#define CHECK_LEVEL_NOW 1

// Clearing a destination resets X and Y. The level in targetZ may remain.
#define NO_HERO_TARGET (-1)

// Movement points granted by a visit to the Stables.
extern int stables_bonus;

class hero : public type_obscuring_object {
    friend class advManager;
    friend class CLevelPickWaitDlg;

public:
    // Dialogs over the hero screen open below its top edge. The
    // high-resolution layout centres them on the screen instead.
    static int ScreenDialogY();

    enum {
        HERO_SCREEN_DIALOG_Y = 28,
        HERO_EXPERIENCE_ABBREVIATION_THRESHOLD = 10000,
        // Show the skill adjustment as a quantity beside the skill icon.
        PRIMARY_STAT_RESOURCE_QUANTITY = 0x10000
    };
    // heroAllocInfo holds the owning player number for heroes in play.
    // The tavern draws from free heroes allowed by the map's player mask.
    enum {
        HERO_AVAILABILITY_FREE = -1,
        HERO_AVAILABILITY_RESERVED = 0x40,
        HERO_AVAILABILITY_PRISON = 0x41
    };
    // Level 10 switches to the second primary skill probability table.
    enum {
        LEVEL_UP_LOW_LEVEL_LAST = 9,
        LEVEL_UP_SKILL_CHOICES = 2
    };
    // Explorers receive extra movement on higher difficulties.
    enum { AI_PERSONALITY_EXPLORER = 2, AI_PERSONALITY_HUMAN = 3 };
    short mana;
    THeroID id;
    // hero::initialize copies the identifier from HeroExtra. Defeat-hero
    // quests use it to identify their target. Restoration of Erathia maps
    // lack this field, and campaign setup clears it for crossover heroes.
    int m_mapIdentifier;
    signed char playerOwner;
    char name[kMaxHeroNameLength + 1];
    THeroClass hero_class;
    unsigned char portrait;
    int targetX;
    int targetY;
    short targetZ;
    // Level at which the hero was last offered a magic school.
    short last_magic_school_level;
    unsigned short target_distance;
    bool target_is_critical;
    // A patrol X coordinate of 0xff means no patrol.
    enum { kPatrolNone = 0xff };
    unsigned char patrolX;
    unsigned char patrolY;
    signed char patrolRadius;
    unsigned char facing;
    // Tight formation and the Tactics toggle are independent.
    enum Formation {
        GroupedFormation = 1,
        PlacementFormation = 2
    };
    unsigned char formation;
    // Movement allowance for estimating turns on a route.
    int maxMobility;
    int currMobility;
    int experience;
    short Level;
    unsigned long TrainingGroundFlags;
    unsigned long DefenseTowerFlags;
    unsigned long GardenOfRevelationFlags;
    unsigned long MercCampFlags;
    unsigned long PowerSchoolFlags;
    unsigned long TreeOfKnowledgeFlags;
    unsigned long LibraryFlags;
    unsigned long ArenaFlags;
    unsigned long MagicSchoolFlags;
    unsigned long WarSchoolFlags;
    unsigned long UniversityFlags;
    unsigned long Shrine1Flags;
    unsigned long Shrine2Flags;
    unsigned long Shrine3Flags;
    // Seed for level-up choices and the last level that offered Wisdom.
    unsigned char iLevelSeed;
    unsigned char lastWisdom;
    armyGroup heroArmy;
    signed char SSLevel[kNumSecSkills];
    // Acquisition order, starting at one. Unknown skills have order zero.
    unsigned char SSOrder[kNumSecSkills];
    int numSSs;
    // Most morale and luck bonuses expire after combat. The Magic Well
    // resets daily and the Stables reset weekly.
    enum EHeroFlags {
        HERO_FLAG_VISITED_MAGIC_WELL = 0x1,
        HERO_FLAG_VISITED_STABLES = 0x2,
        HERO_FLAG_VISITED_BUOY = 0x4,                  // morale +1
        HERO_FLAG_VISITED_CLOVER_FIELD = 0x8,          // luck +2
        HERO_FLAG_IDOL_LUCK = 0x10,                    // luck +1
        HERO_FLAG_FOUNTAIN_LUCK_MINUS_1 = 0x20,
        HERO_FLAG_VISITED_WATERING_HOLE = 0x40,        // morale +1
        HERO_FLAG_VISITED_OASIS = 0x80,                // morale +1
        HERO_FLAG_VISITED_TEMPLE = 0x100,              // morale +1
        // The three undead lairs, found already emptied: morale -1.
        HERO_FLAG_EMPTY_SHIPWRECK = 0x200,
        HERO_FLAG_EMPTY_SEPULCHER = 0x400,
        HERO_FLAG_EMPTY_DERELICT_SHIP = 0x800,
        HERO_FLAG_EMPTY_PYRAMID = 0x1000,              // luck -2
        HERO_FLAG_VISITED_FAERIE_RING = 0x2000,        // luck +1
        HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH = 0x4000,  // morale +1
        HERO_FLAG_VISITED_MERMAID = 0x8000,            // luck +1
        HERO_FLAG_VISITED_RALLY_FLAG = 0x10000,        // morale +1, luck +1
        // A retreating or surrendering hero keeps a place in the tavern
        // and returns with the same remaining mana and movement.
        HERO_FLAG_FLED_TO_TAVERN = 0x20000,
        HERO_FLAG_IN_BOAT = 0x40000,
        HERO_FLAG_VISITED_SIRENS = 0x100000,
        HERO_FLAG_VISITED_WARRIOR_TOMB = 0x200000,     // morale -3
        HERO_FLAG_CHEAT_LUCK = 0x400000,
        HERO_FLAG_CHEAT_MORALE = 0x800000,
        HERO_FLAG_CHEAT_MOVEMENT = 0x1000000,
        HERO_FLAG_IDOL_MORALE = 0x2000000,             // morale +1
        HERO_FLAG_TEMPLE_SUNDAY = 0x4000000,           // morale +2
        HERO_FLAG_FOUNTAIN_LUCK_PLUS_1 = 0x8000000,
        HERO_FLAG_FOUNTAIN_LUCK_PLUS_2 = 0x10000000,
        HERO_FLAG_FOUNTAIN_LUCK_PLUS_3 = 0x20000000
    };
    unsigned long flags;
    float turnExperienceToRVRatio;
    char dWalkSpellsCast;
    TSkillMastery disguiseLevel;
    TSkillMastery flightLevel;
    TSkillMastery waterWalkLevel;
    // Temporary bonuses from adventure map visits.
    signed char moraleBonus;
    signed char luckBonus;
    // NextHero skips sleeping heroes.
    unsigned char IsSleeping;
    long bounty;
    std::bitset<MAX_TOWNS_ON_MAP> TownSpecialGrantedMask;
    // Rogues also grant expert identification.
    TSkillMastery identifyLevel;

private:
    type_artifact equipped[kNumArtifactSlots];

public:
    // Each combination artifact locks a position for each component,
    // except the piece whose slot the assembled artifact uses.
    unsigned char m_lockedSlotCounts[kNumArtifactSlotClasses];
    unsigned int getLockedSlotCount(int slotClass) const
    {
        return m_lockedSlotCounts[slotClass];
    }

private:
    type_artifact backpack[HERO_BACKPACK_CAPACITY];
    signed char backpack_count;

public:
    TSex m_sex;

    bool m_hasCustomBiography;
    std::string m_biography;

    hero();
    void initialize(THeroID index);

private:
    // Learned spells persist. Available spells also include temporary
    // grants from equipped artifacts.
    bool in_spellbook[kNumSpells];
    bool available_spells[kNumSpells];
    signed char stats[kNumPrimarySkills];

    float aggression;

    long value_of_power;
    long value_of_duration;
    long value_of_knowledge;
    long value_of_spring;
    long value_of_well;

public:
    bool HasArtifact(TArtifact whichArtifact) const;
    bool HasSecondarySkill(int iWhich);
    void clear_spellbook()
    {
        std::fill_n(in_spellbook, sizeof(in_spellbook), false);
        std::fill_n(available_spells, sizeof(available_spells), false);
    }
    // Campaign carry-over preserves the hero's custom biography and sex.
    bool has_custom_bio() const
    {
        return m_hasCustomBiography;
    }
    void set_custom_bio(const char* biography)
    {
        m_hasCustomBiography = true;
        m_biography = biography;
    }
    TSex get_sex() const
    {
        return m_sex;
    }
    void set_sex(TSex sex)
    {
        m_sex = sex;
    }
    long get_equipped_artifacts(bool countWarMachines) const;
    long get_number_in_backpack(bool countWarMachines) const;
    void AddSpell(int whichSpell);

    void Deallocate(bool bGameLoaded, bool remote_move);
    void UpdateArmies();
    void HeroScreenUpdate();
    void GetArmyStrengths(unsigned long*);
    static int GetLevel(int iExperience);

private:
    void update_spell_list();

public:
    void CheckLevel();
    void initialize(const struct HeroExtra* setup);
    int showDisassembleArtifactDialog(TArtifact artifact);
    int showAssembleArtifactDialog(TArtifact artifact);
    void ViewArtifact(const type_artifact& artifact, int isQuickView);
    void UpdateStats();

    // A slot of -1 allows any legal position. Locked slots count as occupied.
    bool can_equip_artifact(TArtifact artifact, TArtifactSlot slot) const;
    // Check a possible replacement, including the space freed by the old item.
    bool canReplaceArtifactInSlot(long artifact, long slot);
    bool can_summon_boat() const;
    void UpgradeCreatures(TCreatureType sourceCreatureType, TCreatureType destCreatureType);
    long GetNavigationFactor() const;
    float GetLogisticsFactor() const;
    float GetSorceryFactor() const;
    int GetMobility(bool sea_movement) const;
    int GetMobility() const;
    short get_primary_skill_total() const;
    void Fly(int level);
    void WalkOnWater(int level);
    bool IsInIdentifyRange(const type_point& location) const;

private:
    bool can_land() const;

public:
    TSkillMastery get_identify_level() const;
    // Visions sets this level. The daily reset clears it.
    void set_identify_level(TSkillMastery level) { identifyLevel = level; }
    void applyCreatureStatBonuses(TCreatureType creatureType,
                         TCreatureTypeTraits* traits) const;
    class playerData* get_player() const;
    bool belongs_to_human() const;
    int GetMobilityFrame() const;
    int GetManaFrame() const;
    static int GetExperience(int iLevel);
    static int GetExperienceIncrement(int level);
    int GetEstatesBonus() const;
    long get_hit_point_bonus(TCreatureType creatureType) const;
    long get_last_backpack_index() const;
    bool is_in_patrol_radius(struct type_point point) const;
    void remove_backpack_artifact(short slot);
    void compact_backpack();
    bool is_backpack_full() const { return backpack_count >= HERO_BACKPACK_CAPACITY; }
    // Move the backpack, in order, into another hero's backpack as far
    // as it has room; both are left without gaps.
    void give_backpack(hero& receiver);
    void swap_backpack(hero& other);
    // Combination artifacts inside the backpack (HD edition). A component
    // at index assembles its combination there when the backpack holds
    // every other part; the parts leave their places. A combination at
    // index comes apart when the backpack has room for its parts: the
    // first part takes its place, the others the free places.
    // The HD edition's artifact suits: ten outfits of the worn body and
    // miscellaneous artifacts, kept for the session and shared by every
    // hero (not saved). StoreSuit keeps this hero's outfit as suit 0..8;
    // PutOnSuit wears suit 0..9 (9: the outfit worn before the last
    // change), taking its artifacts from the worn ones and the backpack,
    // and puts the rest in the backpack, or with keepLeftovers back on the
    // doll where they fit. Returns false, changing nothing, for an empty
    // suit or a backpack without room for the worn artifacts.
    void StoreSuit(int suit) const;
    bool PutOnSuit(int suit, bool keepLeftovers);
    bool CanAssembleInBackpack(int index) const;
    void AssembleInBackpack(int index);
    bool CanDisassembleInBackpack(int index) const;
    void DisassembleInBackpack(int index);
    void rotate_backpack_left();
    void rotate_backpack_right();
    void ApplyBattleWinTemps();
    void ApplyBattleLossTemps();
    void remove_artifact(TArtifactSlot slot);
    // A negative slot selects the first legal position.
    bool equip_artifact(const type_artifact& artifact, TArtifactSlot slot);
    void disassembleCombinationArtifact(long slot);

    bool GetHflip()
    {
        return facing > MAP_DIRECTION_SOUTH;
    }
    hero_seqid GetStandSequence();
    // Insert at the requested position, or use the first free slot for -1.
    bool add_to_backpack(const type_artifact& artifact, long slot = -1);
    void DestroySiegeWeaponArtifact(TCreatureType creature_type);
    std::string get_backpack_error(TArtifact artifact) const;
    // Try to equip the item first, then use the backpack. The two flags
    // control the combination offer and the victory check.
    bool GiveArtifact(const type_artifact& artifact, bool allowAssembly = true,
                      bool bCheckEnd = true);
    void UseSpell(int cost);
    void hire(int iPlayer, type_point point);
    const char* get_class_name() const;
    bool VisitedArena(const NewmapCell* cell) const;
    void SetVisitedArena(const NewmapCell* cell);
    bool IsWieldingArtifact(TArtifact whichArtifact) const;
    // Search the backpack before the equipped slots.
    bool remove_artifact(TArtifact artifact);
    void TransferArtifacts(hero* src);
    bool IsMobile() const;
    const char* GetSpecificAbilityText();
    const char* GetSpecificAbilityTextShort();
    long get_value_of_spell(SpellID spell) const;
    std::string get_luck_description() const;
    std::string get_morale_description() const;
    int GetLuck(const hero* otherHero, bool on_cursed_ground,
                bool apply_limits) const;
    int GetMorale(const hero* otherHero, bool on_cursed_ground,
                  bool apply_limits) const;
    long get_value_of_morale(int value) const;
    long get_value_of_luck(int value) const;
    long get_value_of_skill(TSecondarySkill skill, TSkillMastery level) const;
    void reset_artifacts();
    int GiveRandomArtifact();
    int GetSpellDurationBonus() const;
    int GiveExperience(int howMuch, int bCheckLevel = CHECK_LEVEL_NOW,
                       bool show_cap_window = true);
    void GiveResource(int whichRes, int howMuch);
    int GetVisibility() const;
    float GetMagicResistanceFactor() const;
    float GetArcheryFactor() const;
    float GetEagleEyeChance() const;
    float GetExperienceBonusFactor() const;
    int GetMysticismBonus() const;
    TAdventureObjectType get_special_terrain() const;
    long get_combat_speed_bonus() const;

    void obscure_cell();

    int GetMaxMana() const;
    void ViewStat(int whichStat, int isQuickView);
    int GiveSS(int iWhichSS, int iNumLevelsToGive);
    void SetSS(int iWhichSS, int iLevelToSet);
    int TakeSS(int iWhichSS, int iNumLevelsToTake);
    int CreatureTypeCount(TCreatureType creatureType);
    int GetNthSS(int iWhich);

    inline town* GetOccupiedTown();
    float GetSurrenderCostFactor() const;
    float GetOffenseFactor() const;
    float GetDefenseFactor() const;
    float GetIntelligenceFactor() const;
    float GetFirstAidFactor() const;

    void AdjustPrimarySkill(int skill, int amount);

    int GetPrimarySkill(int skill) const;
    // The value as stored, before GetPrimarySkill's limits.
    signed char GetStoredPrimarySkill(int skill) const { return stats[skill]; }

    void SetPrimarySkill(int skill, int amount);

    bool IsFlying(bool check_terrain) const;

    bool CanWalkOnWater(bool check_terrain) const;

    bool IsDisguised() const;
    TSpecialTerrainType get_location_special_terrain() const;
    long modify_spell_damage(SpellID spell, int damage, const class army* target_army) const;

    type_point get_target() const;

    float get_aggression() const;

    void set_aggression();

    const type_artifact& get_artifact(TArtifactSlot slot) const;

    const type_artifact& get_backpack(long slot) const;
    TSkillMastery get_spell_level(SpellID spell,
                                  TSpecialTerrainType magicTerrain) const;

    TSkillMastery get_spell_level(SpellID spell) const;

    long get_value_of_duration() const;

    long get_value_of_knowledge() const;

    long get_value_of_power() const;

    long get_value_of_spring() const;

    long get_value_of_well() const;

    bool is_in_spellbook(SpellID spell) const;

    void set_value_of_duration(long arg);

    void set_value_of_knowledge(long arg);

    void set_value_of_power(long arg);

    void set_value_of_spring(long arg);

    void set_value_of_well(long arg);

private:
    TSkillMastery GetSpellSchoolLevel(TSpellSchool school_mask,
                                      TSpecialTerrainType magicTerrain) const;

public:
    TSkillMastery GetSpellSchoolLevel(TSpellSchool school_mask) const;
    TSpellSchool GetHighestSchool(TSpellSchool school_mask) const;

    bool SpellIsAvailable(int spell) const;
    int GetManaCost(SpellID iWhichSpell, const class armyGroup* enemy,
                    TSpecialTerrainType magicTerrain) const;

    int GetManaCost(SpellID iWhichSpell) const;
    float get_combat_value_modifier() const;

    bool HasArmy(TCreatureType type) const;

    int GetExperienceIncrement() const;

    TSkillMastery get_secondary_skill(TSecondarySkill skill) const;
    float GetNecromancyFactor(bool apply_limit) const;
    int GetHeroSpellBonus(SpellID spell_id, int target_level, int value) const;

    bool IsMale() const;
    TCreatureType getNecromancyCreature();
    const char* get_biography() const;
    bool hasCombinationArtifactComponents(int combination);
    bool assembleCombinationArtifact(int combination, long slot);
    void offerCombinationArtifactAssembly(long slot);
    boat* find_summonable_boat() const;
    boat* get_boat() const;
    void PlaceInMap(int iPlayer, type_point point, bool reset_flags);
    void loadUnversioned(TAbstractFile* infile);
    int load(TAbstractFile* infile, int saveVersion);
    int save(TAbstractFile* outfile);
};

inline int hero::GetMaxMana() const
{
    return static_cast<int>(
        GetPrimarySkill(ePriSkillKnowledge) * 10 * GetIntelligenceFactor());
}

inline bool hero::IsFlying(bool check_terrain) const
{
    return !(flags & HERO_FLAG_IN_BOAT)
        && (flightLevel != eMasteryInvalid || IsWieldingArtifact(eArtifactAngelWings))
        && (!check_terrain || !can_land());
}

inline bool hero::CanWalkOnWater(bool check_terrain) const
{
    return !(flags & HERO_FLAG_IN_BOAT)
        && (waterWalkLevel != eMasteryInvalid || IsWieldingArtifact(eArtifactBootsOfLevitation))
        && (!check_terrain || !can_land());
}

inline town* hero::GetOccupiedTown()
{
    return get_obscured_town();
}

// Power and Knowledge have a minimum of one. Attack and Defense can reach zero.
inline int hero::GetPrimarySkill(int skill) const
{
    if (stats[skill] > kMaxPrimarySkillLevel)
        return kMaxPrimarySkillLevel;
    if (stats[skill] > 0)
        return stats[skill];
    if (skill >= ePriSkillPower)
        return 1;
    return 0;
}

inline void hero::obscure_cell()
{
    type_obscuring_object::obscure_cell(HERO, id);
}

inline void hero::SetPrimarySkill(int skill, int amount)
{
    stats[skill] = amount;
}

// Apply adjustments to the raw value. GetPrimarySkill limits it on read.
inline void hero::AdjustPrimarySkill(int skill, int amount)
{
    stats[skill] += amount;
}

inline bool hero::HasArmy(TCreatureType type) const
{
    return heroArmy.IsMember(type);
}

inline int hero::GetManaCost(SpellID iWhichSpell) const
{
    return GetManaCost(
        iWhichSpell, NULL,
        get_location_special_terrain());
}

inline TSkillMastery hero::GetSpellSchoolLevel(TSpellSchool school_mask) const
{
    return GetSpellSchoolLevel(school_mask, get_location_special_terrain());
}

inline TSkillMastery hero::get_spell_level(SpellID spell) const
{
    return get_spell_level(spell, get_location_special_terrain());
}

inline bool hero::IsMale() const
{
    return m_sex == eSexMale;
}

inline float hero::get_aggression() const
{
    return aggression;
}

inline const type_artifact& hero::get_artifact(TArtifactSlot slot) const
{
    return equipped[slot];
}

inline const type_artifact& hero::get_backpack(long slot) const
{
    return backpack[slot];
}

inline int hero::GetExperienceIncrement() const
{
    return GetExperienceIncrement(Level);
}

inline TSkillMastery hero::get_secondary_skill(TSecondarySkill skill) const
{
    return TSkillMastery(SSLevel[skill]);
}

inline type_point hero::get_target() const
{
    return type_point(targetX, targetY, targetZ);
}

inline long hero::get_value_of_duration() const
{
    return value_of_duration;
}

inline long hero::get_value_of_knowledge() const
{
    return value_of_knowledge;
}

inline long hero::get_value_of_power() const
{
    return value_of_power;
}

inline long hero::get_value_of_spring() const
{
    return value_of_spring;
}

inline long hero::get_value_of_well() const
{
    return value_of_well;
}

inline bool hero::is_in_spellbook(SpellID spell) const
{
    return in_spellbook[spell];
}

inline void hero::set_value_of_duration(long arg)
{
    value_of_duration = arg;
}

inline void hero::set_value_of_knowledge(long arg)
{
    value_of_knowledge = arg;
}

inline void hero::set_value_of_power(long arg)
{
    value_of_power = arg;
}

inline void hero::set_value_of_spring(long arg)
{
    value_of_spring = arg;
}

inline void hero::set_value_of_well(long arg)
{
    value_of_well = arg;
}

inline bool hero::SpellIsAvailable(int spell) const
{
    return available_spells[spell];
}

#pragma pack(pop)

// Movement allowances from movement.txt. The Stables bonus is stored separately.
struct type_movement_constants {
public:
    // The slowest creature sets the index, capped at the final row.
    enum { MAX_LAND_SPEED = 20 };
    int m_land[MAX_LAND_SPEED + 1];
    int m_sea[kNumMasteries + 1];
    int m_equestriansGlovesBonus;
    int m_bootsOfSpeedBonus;
    int m_oceanGuidanceBonus;
    int m_seaCaptainsHatBonus;
    int m_lighthouseBonus;
};
extern type_movement_constants move_constants;
// This hero.cpp entry point loads both the ballistics and movement tables.
bool initialize_ballistics_table();

std::bitset<kNumSpells> markArtifactSpells(int artifactId);
int HeroView(THeroID iHeroID, int bNoDismiss, int bAlreadyFaded,
             bool bQuickView);

// The artifact being dragged and the selected army slot.
extern type_artifact holding_artifact;
extern int giHeroScreenSrcIndex;
extern int gbNoDismiss;
extern THeroID iOrigHeroViewID;

class THeroScreenWindow : public CAdvPopup {
public:
    enum EArtifactSlotBounds {
        ARTIFACT_SLOT_FIRST = const_first_artifact_slot,
        ARTIFACT_SLOT_COUNT = kNumArtifactSlots
    };
    // Widget IDs shared by the hero screen, rollover text and click handling.
    enum EHeroScreenWidgetId {
        HERO_NAME_ID = 0x01,
        ARTIFACT_SLOT_0_ID = 0x02,  ARTIFACT_SLOT_1_ID,  ARTIFACT_SLOT_2_ID,
        ARTIFACT_SLOT_3_ID,  ARTIFACT_SLOT_4_ID,  ARTIFACT_SLOT_5_ID,
        ARTIFACT_SLOT_6_ID,  ARTIFACT_SLOT_7_ID,  ARTIFACT_SLOT_8_ID,
        ARTIFACT_SLOT_9_ID,  ARTIFACT_SLOT_10_ID, ARTIFACT_SLOT_11_ID,
        ARTIFACT_SLOT_12_ID, ARTIFACT_SLOT_13_ID, ARTIFACT_SLOT_14_ID,
        ARTIFACT_SLOT_15_ID, ARTIFACT_SLOT_16_ID, ARTIFACT_SLOT_17_ID,
        ARTIFACT_SLOT_18_ID,
        // A highlighted slot draws its old contents underneath.
        ARTIFACT_UNDERLAY_FIRST_ID = 0x15,
        BACKPACK_SLOT_0_ID = 0x28, BACKPACK_SLOT_1_ID, BACKPACK_SLOT_2_ID,
        BACKPACK_SLOT_3_ID, BACKPACK_SLOT_4_ID,
        PORTRAIT_ID = 0x2d,
        PRIMARY_VALUE_FIRST_ID = 0x2e,
        PRIMARY_SKILL_0_ID = 0x32, PRIMARY_SKILL_1_ID, PRIMARY_SKILL_2_ID,
        PRIMARY_SKILL_3_ID,
        ARMY_PORTRAIT_FIRST_ID = 0x36,
        ARMY_COUNT_FIRST_ID = 0x3d,
        ARMY_SLOT_0_ID = 0x44, ARMY_SLOT_1_ID, ARMY_SLOT_2_ID,
        ARMY_SLOT_3_ID, ARMY_SLOT_4_ID, ARMY_SLOT_5_ID, ARMY_SLOT_6_ID,
        BACKPACK_SCROLL_LEFT_ID = 0x4d, BACKPACK_SCROLL_RIGHT_ID = 0x4e,
        SKILL_ICON_FIRST_ID  = 0x4f, SKILL_ICON_LAST_ID  = 0x56,
        SKILL_NAME_FIRST_ID  = 0x57, SKILL_NAME_LAST_ID  = 0x5e,
        SKILL_LEVEL_FIRST_ID = 0x5f, SKILL_LEVEL_LAST_ID = 0x66,
        SPECIALTY_LABEL_ID = 0x6b, EXPERIENCE_LABEL_ID = 0x6c,
        MANA_LABEL_ID = 0x6d,
        EXPERIENCE_TEXT_ID = 0x70, MANA_TEXT_ID = 0x71,
        STATUS_BAR_BORDER_ID = 0x72,
        STATUS_BAR_ID = 0x73,
        MORALE_ID = 0x74,
        LUCK_ID = 0x75,
        SPECIALTY_ICON_ID = 0x76, EXPERIENCE_ICON_ID = 0x77,
        MANA_ICON_ID = 0x78,
        FORMATION_LOOSE_ID = 0x7a, FORMATION_TIGHT_ID = 0x7c,
        TACTICS_ID = 0x7e,
        SPLIT_ID = 0x7f,
        QUEST_LOG_ID = 0x80,
        DISMISS_ID = 0x81,
        HERO_LOCATOR_0_ID = 0x82, HERO_LOCATOR_1_ID, HERO_LOCATOR_2_ID,
        HERO_LOCATOR_3_ID, HERO_LOCATOR_4_ID, HERO_LOCATOR_5_ID,
        HERO_LOCATOR_6_ID, HERO_LOCATOR_7_ID,
        ACTIVE_HERO_BORDER_ID = 0x8a,
        SPECIALTY_TEXT_ID = 0x8b,
        HERO_LEVEL_CLASS_ID = 0x8c,
        OWNER_CREST_ID = 0x8d,
        // The HD edition's Open Backpack button.
        BACKPACK_BUTTON_ID = 8000,
        EXIT_ID = 0x7800
    };
    enum {
        HERO_SCREEN_NO_ARMY_SLOT = -1,
        VISIBLE_BACKPACK_SLOTS = BACKPACK_SLOT_4_ID - BACKPACK_SLOT_0_ID + 1
    };
    // Index of the first hero in the list on the right.
    int m_topHeroIndex;
    // Retail bug: the constructor reads Widgets.back() before adding a widget.
    widget* m_field64;
    THeroScreenWindow();
    virtual ~THeroScreenWindow();
private:
    virtual int WindowHandler(struct message& msg);
public:
    void update_slot(TArtifactSlot slot);
    void update_all_slots();
private:
    void HeroMessageUpdate(char* cText);
    void UpdateHeroScreenStatusBar(struct message& msg);
    void UpdateHeroLocator(int iWhich);
public:
    void UpdateHeroLocators();
    void SetupHeroView();
    virtual int ExitDialog(struct message& msg);
    // Redraw the doll, the backpack, the statistics and the army after
    // they changed; the selected stack is gone.
    void Refresh();
private:
    bool TakesArmyShortcut(int slot, int qualifier) const;
    // The HD edition's additions for the local player's own hero: the
    // backpack window, the artifact picker, Alt moves between the doll
    // and the backpack, the wheel, combinations in the backpack, the
    // tactics question and the artifact suits. Returns whether it took
    // the message.
    bool OnHDMessage(struct message& msg);
    void ArrangeHDLayout();
    void OpenBackpackWindow();
    void OpenArtifactPicker(int slot);
};

// The hero screen opened from the level-up window (HD edition): a right
// click on an artifact only describes it and the middle-button picker
// is off.
void SetHeroScreenFromLevelUp(bool fromLevelUp);

extern THeroScreenWindow* heroWin;
// Splitting highlights empty army slots and matching stacks.
extern int divideStatus;

#endif
