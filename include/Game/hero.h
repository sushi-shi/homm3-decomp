#ifndef HOMM3_HERO_H
#define HOMM3_HERO_H

#include <algorithm>
#include <stddef.h>
#include <string.h>
#include <string>

#include "fixed_ints.h"
#include "adventureobjecttype.h"
#include "advmgr_popup.h"
#include "armygrp.h"
#include "artifact.h"
#include "csprite.h"
#include "heroid.h"
#include "era_hero_view.h"
#include "herospec.h"
#include "maptext.h"
#include "primaryskill.h"
#include "spellschool.h"

#include "heroclass.h"
#include "herotraits.h"

class hero;
namespace Era {
bool highSkills();
i32 combatPower(const hero* who, i32 base);
}

class NewmapCell;
struct THeroRecord;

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

    u32 get_obscured_extra_info() const { return extra_info; }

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
    void set_obscured_object(TAdventureObjectType new_type, u32 new_extra_info)
    {
        type = new_type;
        extra_info = new_extra_info;
    }
    bool save(TAbstractFile* outfile);

    i16 mapX;
    i16 mapY;
    i16 mapZ;

protected:
    void obscure_cell(TAdventureObjectType new_type, i32 id);

private:
    bool valid;
    type_point obscured_location;
    TAdventureObjectType type;
    bool was_trigger;
    u32 extra_info;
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
    u8 allocated;
    u16 id;
    i8 type;
    i8 facing;
    i8 playerOwner;
    THeroID occupying_hero;
    u8 occupied;

    // Asking whether a boat can be built already adds one, which a saved game
    // then holds (game::get_new_boat_id).
    boat() : allocated(0), id(0), type(0), facing(MAP_DIRECTION_NORTH), playerOwner(-1),
             occupying_hero(eHeroNone), occupied(0)
    {
        initialize();
    }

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
    std::string get_description(const class hero* viewer, bool plain = false) const;
};

// Retreat and surrender affect the garrison and the hero's return to the tavern.
extern bool gbRetreatWin;
extern bool gbSurrenderWin;

// The town screen suppresses the hero list.
extern i32 castleOpen;
// Campaign maps ignore custom experience below the starting roll's minimum.
const i32 MIN_STARTING_HERO_EXPERIENCE = 40;

// A map event can finish the pickup or mark a visit before the hero
// chooses a skill. The event then calls CheckLevel itself.
#define DEFER_LEVEL_CHECK 0
#define CHECK_LEVEL_NOW 1

// Clearing a destination resets X and Y. The level in targetZ may remain.
#define NO_HERO_TARGET (-1)

// Movement points granted by a visit to the Stables.
extern i32 stables_bonus;

class hero : public type_obscuring_object {
    friend class advManager;
    friend class CLevelPickWaitDlg;

public:
    // Dialogs over the hero screen open below its top edge. The
    // high-resolution layout centres them on the screen instead.
    static i32 ScreenDialogY();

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
    enum { AI_PERSONALITY_WARRIOR = 0, AI_PERSONALITY_BUILDER = 1 };
    enum { AI_PERSONALITY_EXPLORER = 2, AI_PERSONALITY_HUMAN = 3 };
    i16 mana;
    THeroID id;
    // hero::initialize copies the identifier from HeroExtra. Defeat-hero
    // quests use it to identify their target. Restoration of Erathia maps
    // lack this field, and campaign setup clears it for crossover heroes.
    i32 m_mapIdentifier;
    i8 playerOwner;
    char name[kMaxHeroNameLength + 1];
    THeroClass hero_class;
    u8 portrait;
    i32 targetX;
    i32 targetY;
    i16 targetZ;
    // Level at which the hero was last offered a magic school.
    i16 last_magic_school_level;
    u16 target_distance;
    bool target_is_critical;
    // A patrol X coordinate of 0xff means no patrol.
    enum { kPatrolNone = 0xff };
    u8 patrolX;
    u8 patrolY;
    i8 patrolRadius;
    u8 facing;
    // Tight formation and the Tactics toggle are independent.
    enum Formation {
        GroupedFormation = 1,
        PlacementFormation = 2
    };
    u8 formation;
    // Movement allowance for estimating turns on a route.
    i32 maxMobility;
    i32 currMobility;
    i32 experience;
    i16 Level;
    u32 TrainingGroundFlags;
    u32 DefenseTowerFlags;
    u32 GardenOfRevelationFlags;
    u32 MercCampFlags;
    u32 PowerSchoolFlags;
    u32 TreeOfKnowledgeFlags;
    u32 LibraryFlags;
    u32 ArenaFlags;
    u32 MagicSchoolFlags;
    u32 WarSchoolFlags;
    u32 UniversityFlags;
    u32 Shrine1Flags;
    u32 Shrine2Flags;
    u32 Shrine3Flags;
    // Seed for level-up choices and the last level that offered Wisdom.
    u8 iLevelSeed;
    u8 lastWisdom;
    armyGroup heroArmy;
    i8 SSLevel[kNumSecSkills];
    // Acquisition order, starting at one. Unknown skills have order zero.
    u8 SSOrder[kNumSecSkills];
    i32 numSSs;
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
    u32 flags;
    float turnExperienceToRVRatio;
    char dWalkSpellsCast;
    TSkillMastery disguiseLevel;
    TSkillMastery flightLevel;
    TSkillMastery waterWalkLevel;
    // Temporary bonuses from adventure map visits.
    i8 moraleBonus;
    i8 luckBonus;
    // NextHero skips sleeping heroes.
    u8 IsSleeping;
    i32 bounty;
    std::bitset<MAX_TOWNS_ON_MAP> TownSpecialGrantedMask;
    // Rogues also grant expert identification.
    TSkillMastery identifyLevel;

private:
    type_artifact equipped[kNumArtifactSlots];

public:
    // Each combination artifact locks a position for each component,
    // except the piece whose slot the assembled artifact uses.
    u8 m_lockedSlotCounts[kNumArtifactSlotClasses];
    u32 getLockedSlotCount(i32 slotClass) const
    {
        return m_lockedSlotCounts[slotClass];
    }
    // ERA: what a place holds, without the effects of the artifact.
    void setPlace(TArtifactSlot slot, const type_artifact& artifact)
    {
        equipped[slot] = artifact;
    }

private:
    type_artifact backpack[HERO_BACKPACK_CAPACITY];
    i8 backpack_count;

public:
    TSex m_sex;

    bool m_hasCustomBiography;
    MapText m_biography;

    hero();
    hero& operator=(const THeroRecord& record);
    void initialize(THeroID index);

private:
    // Learned spells persist. Available spells also include temporary
    // grants from equipped artifacts.
    bool in_spellbook[kNumSpells];
    bool available_spells[kNumSpells];
    i8 stats[kNumPrimarySkills];

    float aggression;

    i32 value_of_power;
    i32 value_of_duration;
    i32 value_of_knowledge;
    i32 value_of_spring;
    i32 value_of_well;

public:
    bool HasArtifact(TArtifact whichArtifact) const;
    bool HasSecondarySkill(i32 iWhich);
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
    i32 get_equipped_artifacts(bool countWarMachines) const;
    i32 get_number_in_backpack(bool countWarMachines) const;
    void AddSpell(i32 whichSpell);
    void ForgetSpell(SpellID spell);
    void SetSpellAccess(SpellID spell, bool learned, bool available);

    // behindScreen: the hero is dismissed on a screen that covers the
    // adventure map, which then neither selects another hero nor draws.
    void Deallocate(bool bGameLoaded, bool remote_move,
                    bool behindScreen = false);
    void disownAndKill();
    void releaseBoat();
    void UpdateArmies();
    void HeroScreenUpdate();
    void GetArmyStrengths(u32*);
    static i32 GetLevel(i32 iExperience);

private:
    void releaseFromPlayer(i32 oldOwner, bool bGameLoaded, bool remote_move,
                           bool behindScreen = false);
    void update_spell_list();

public:
    // If requested, report gold credited by this Commander's level check.
    void CheckLevel();
    void initialize(const struct HeroExtra* setup);
    i32 showDisassembleArtifactDialog(TArtifact artifact);
    i32 showAssembleArtifactDialog(TArtifact artifact);
    void ViewArtifact(const type_artifact& artifact, i32 isQuickView);
    void inspectArtifact(const type_artifact& artifact, i32 isQuickView, bool ownScreen = false);
    void UpdateStats();

    // A slot of -1 allows any legal position. Locked slots count as occupied.
    bool can_equip_artifact(TArtifact artifact, TArtifactSlot slot) const;
    // Check a possible replacement, including the space freed by the old item.
    bool canReplaceArtifactInSlot(i32 artifact, i32 slot);
    bool fitsArtifactSlot(TArtifact artifact, TArtifactSlot slot) const;
    bool can_summon_boat() const;
    void UpgradeCreatures(TCreatureType sourceCreatureType, TCreatureType destCreatureType);
    i32 GetNavigationFactor() const;
    // The factors that end in 1 + x or 1 - x are double. Visual C++ 6.0 left the
    // sum unrounded in an x87 register even when the function returned float.
    // Rounded to float, 1000 experience with basic Learning would give 1049
    // instead of 1050.
    double GetLogisticsFactor() const;
    double GetSorceryFactor() const;
    i32 GetMobility(bool sea_movement) const;
    i32 GetMobility() const;
    i16 get_primary_skill_total() const;
    void Fly(i32 level);
    void WalkOnWater(i32 level);
    bool IsInIdentifyRange(const type_point& location) const;

private:
    bool can_land() const;

public:
    TSkillMastery get_identify_level() const;
    // Visions sets this level. The daily reset clears it.
    void set_identify_level(TSkillMastery level) { identifyLevel = level; }
    void applyCreatureStatBonuses(TCreatureType creatureType,
                         TCreatureTypeTraits* traits, bool battle = false) const;
    class playerData* get_player() const;
    bool belongs_to_human() const;
    i32 GetMobilityFrame() const;
    i32 GetManaFrame() const;
    static i32 GetExperience(i32 iLevel);
    static i32 GetExperienceIncrement(i32 level);
    i32 GetEstatesBonus() const;
    i32 get_hit_point_bonus(TCreatureType creatureType) const;
    i32 get_last_backpack_index() const;
    void compactBackpack(bool clearEmptySpells = false);
    bool is_in_patrol_radius(struct type_point point) const;
    void remove_backpack_artifact(i16 slot);
    void compact_backpack();
    // Scripts take an item out and leave the place empty.
    void clearBackpackSlot(i32 slot);
    // Clear the slot without processing a change of equipment.
    void clearArtifactSlot(TArtifactSlot slot) { equipped[slot] = type_artifact(); }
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
    // hero (not saved). StoreSuit keeps this hero's outfit as a suit below
    // UNDO_SUIT; PutOnSuit wears any suit (UNDO_SUIT: the outfit worn
    // before the last change), taking its artifacts from the worn ones and
    // the backpack, and puts the rest in the backpack, or with
    // keepLeftovers back on the doll where they fit. Returns false,
    // changing nothing, for an empty suit or a backpack without room for
    // the worn artifacts.
    enum {
        UNDO_SUIT = 9,
        ARTIFACT_SUIT_COUNT
    };
    void StoreSuit(i32 suit) const;
    bool PutOnSuit(i32 suit, bool keepLeftovers);
    bool CanAssembleInBackpack(i32 index) const;
    void AssembleInBackpack(i32 index);
    bool CanDisassembleInBackpack(i32 index) const;
    void DisassembleInBackpack(i32 index);
    void rotate_backpack_left();
    void rotate_backpack_right();
    void ApplyBattleWinTemps();
    void ApplyBattleLossTemps();
    // Take back from a copy made before a battle what the battle changed:
    // artifacts, spells, spell points, experience, level and skills.
    void UndoBattle(const hero& before);
    void remove_artifact(TArtifactSlot slot);
    // A negative slot selects the first legal position.
    bool equip_artifact(const type_artifact& artifact, TArtifactSlot slot);
    void disassembleCombinationArtifact(i32 slot);

    bool GetHflip()
    {
        return facing > MAP_DIRECTION_SOUTH;
    }
    hero_seqid GetStandSequence();
    enum { FIRST_BACKPACK_PLACE = 0 };
    // Insert at the requested position, or use the first free slot for -1.
    bool add_to_backpack(const type_artifact& artifact, i32 slot = -1);
    void DestroySiegeWeaponArtifact(TCreatureType creature_type);
    std::string get_backpack_error(TArtifact artifact) const;
    // Try to equip the item first, then use the backpack. The two flags
    // control the combination offer and the victory check.
    bool GiveArtifact(const type_artifact& artifact, bool allowAssembly = true,
                      bool bCheckEnd = true);
    void UseSpell(i32 cost);
    void hire(i32 iPlayer, type_point point);
    // The name on the screen. The field name holds the map's bytes.
    const char* get_name() const;
    bool has_default_name() const;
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
    i32 get_value_of_spell(SpellID spell) const;
    std::string get_luck_description() const;
    std::string get_morale_description() const;
    i32 GetLuck(const hero* otherHero, bool on_cursed_ground,
                bool apply_limits) const;
    i32 GetMorale(const hero* otherHero, bool on_cursed_ground,
                  bool apply_limits) const;
    i32 get_value_of_morale(i32 value) const;
    i32 get_value_of_luck(i32 value) const;
    i32 get_value_of_skill(TSecondarySkill skill, TSkillMastery level) const;
    void reset_artifacts();
    i32 GiveRandomArtifact();
    i32 GetSpellDurationBonus() const;
    i32 GiveExperience(i32 howMuch, i32 bCheckLevel = CHECK_LEVEL_NOW,
                       bool show_cap_window = true);
    void GiveResource(i32 whichRes, i32 howMuch);
    i32 GetVisibility() const;
    // HD+: uncover the map round the hero now, when the radius may have
    // grown or the hero has just come onto the map. Nothing for a hero
    // without an owner or off the map.
    void UncoverSurroundings() const;
    double GetMagicResistanceFactor() const;
    float GetArcheryFactor() const;
    float GetEagleEyeChance() const;
    double GetExperienceBonusFactor() const;
    i32 GetMysticismBonus() const;
    TAdventureObjectType get_special_terrain() const;
    i32 get_combat_speed_bonus() const;

    void obscure_cell();

    i32 GetMaxMana() const;
    void ViewStat(i32 whichStat, i32 isQuickView);
    i32 GiveSS(i32 iWhichSS, i32 iNumLevelsToGive);
    void SetSS(i32 iWhichSS, i32 iLevelToSet);
    i32 TakeSS(i32 iWhichSS, i32 iNumLevelsToTake);
    i32 CreatureTypeCount(TCreatureType creatureType);
    i32 GetNthSS(i32 iWhich);

    inline town* GetOccupiedTown();
    double GetSurrenderCostFactor() const;
    float GetOffenseFactor() const;
    double GetDefenseFactor() const;
    double GetIntelligenceFactor() const;
    double GetFirstAidFactor() const;

    void AdjustPrimarySkill(i32 skill, i32 amount);

    i32 GetPrimarySkill(i32 skill) const;
    i32 GetAdventurePrimarySkill(i32 skill) const;
    // The value as stored, before GetPrimarySkill's limits.
    i32 GetStoredPrimarySkill(i32 skill) const;

    void SetPrimarySkill(i32 skill, i32 amount);

    bool IsFlying(bool check_terrain) const;

    bool CanWalkOnWater(bool check_terrain) const;

    bool IsDisguised() const;
    TSpecialTerrainType get_location_special_terrain() const;
    i32 modify_spell_damage(SpellID spell, i32 damage, const class army* target_army) const;

    type_point get_target() const;

    float get_aggression() const;

    void set_aggression();

    const type_artifact& get_artifact(TArtifactSlot slot) const;

    const type_artifact& get_backpack(i32 slot) const;
    TSkillMastery get_spell_level(SpellID spell,
                                  TSpecialTerrainType magicTerrain) const;

    TSkillMastery get_spell_level(SpellID spell) const;

    i32 get_value_of_duration() const;

    i32 get_value_of_knowledge() const;

    i32 get_value_of_power() const;

    i32 get_value_of_spring() const;

    i32 get_value_of_well() const;

    bool is_in_spellbook(SpellID spell) const;

    void set_value_of_duration(i32 arg);

    void set_value_of_knowledge(i32 arg);

    void set_value_of_power(i32 arg);

    void set_value_of_spring(i32 arg);

    void set_value_of_well(i32 arg);

private:
    TSkillMastery GetSpellSchoolLevel(TSpellSchool school_mask,
                                      TSpecialTerrainType magicTerrain) const;

public:
    TSkillMastery GetSpellSchoolLevel(TSpellSchool school_mask) const;
    TSpellSchool GetHighestSchool(TSpellSchool school_mask) const;

    bool SpellIsAvailable(i32 spell) const;
    i32 GetManaCost(SpellID iWhichSpell, const class armyGroup* enemy,
                    TSpecialTerrainType magicTerrain) const;

    i32 GetManaCost(SpellID iWhichSpell) const;
    float get_combat_value_modifier() const;

    bool HasArmy(TCreatureType type) const;

    i32 GetExperienceIncrement() const;

    TSkillMastery get_secondary_skill(TSecondarySkill skill) const;
    float GetNecromancyFactor(bool apply_limit) const;
    i32 GetHeroSpellBonus(SpellID spell_id, i32 target_level, i32 value) const;

    bool IsMale() const;
    TCreatureType getNecromancyCreature();
    const char* get_biography() const;
    bool hasCombinationArtifactComponents(i32 combination);
    bool assembleCombinationArtifact(i32 combination, i32 slot);
    void offerCombinationArtifactAssembly(i32 slot);
    boat* find_summonable_boat() const;
    boat* get_boat() const;
    void PlaceInMap(i32 iPlayer, type_point point, bool reset_flags);
    void assignMapPosition(i32 iPlayer, type_point point, bool reset_flags);
    void loadUnversioned(TAbstractFile* infile);
    i32 load(TAbstractFile* infile, i32 saveVersion);
    i32 save(TAbstractFile* outfile);
};

inline i32 hero::GetMaxMana() const
{
    return static_cast<i32>(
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

inline i32 hero::GetPrimarySkill(i32 skill) const
{
    const i32 value = GetAdventurePrimarySkill(skill);
    return skill == ePriSkillPower ? Era::combatPower(this, value) : value;
}

// Power and Knowledge have a minimum of one. Attack and Defense can reach zero.
inline i32 hero::GetAdventurePrimarySkill(i32 skill) const
{
    if (Era::highSkills()) {
        // GEM's prima.dll lets 249 count in place of 99; what is above is
        // taken for a skill below zero.
        const i32 value = static_cast<u8>(stats[skill]);
        if (value > 0 && value < 250)
            return value;
        return skill >= ePriSkillPower ? 1 : 0;
    }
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

inline i32 hero::GetStoredPrimarySkill(i32 skill) const
{
    // Not a choice between two casts of the same byte: VC6 then reads it from a wrong address in a loop.
    const i32 value = stats[skill];
    return value < 0 && Era::highSkills() ? value + 256 : value;
}

inline void hero::SetPrimarySkill(i32 skill, i32 amount)
{
    stats[skill] = amount;
}

// Apply adjustments to the raw value. GetPrimarySkill limits it on read.
// Retail bug: the raw value is a signed byte. Raised past 127 it turns
// negative, and the skill drops from 99 to 0 or 1.
inline void hero::AdjustPrimarySkill(i32 skill, i32 amount)
{
    stats[skill] += amount;
}

inline bool hero::HasArmy(TCreatureType type) const
{
    return heroArmy.IsMember(type);
}

inline i32 hero::GetManaCost(SpellID iWhichSpell) const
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

inline void hero::clearBackpackSlot(i32 slot)
{
    if (backpack[slot].type != eArtifactNone) {
        backpack[slot] = type_artifact();
        --backpack_count;
    }
}

inline const type_artifact& hero::get_backpack(i32 slot) const
{
    return backpack[slot];
}

inline i32 hero::GetExperienceIncrement() const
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

inline i32 hero::get_value_of_duration() const
{
    return value_of_duration;
}

inline i32 hero::get_value_of_knowledge() const
{
    return value_of_knowledge;
}

inline i32 hero::get_value_of_power() const
{
    return value_of_power;
}

inline i32 hero::get_value_of_spring() const
{
    return value_of_spring;
}

inline i32 hero::get_value_of_well() const
{
    return value_of_well;
}

inline bool hero::is_in_spellbook(SpellID spell) const
{
    return in_spellbook[spell];
}

inline void hero::set_value_of_duration(i32 arg)
{
    value_of_duration = arg;
}

inline void hero::set_value_of_knowledge(i32 arg)
{
    value_of_knowledge = arg;
}

inline void hero::set_value_of_power(i32 arg)
{
    value_of_power = arg;
}

inline void hero::set_value_of_spring(i32 arg)
{
    value_of_spring = arg;
}

inline void hero::set_value_of_well(i32 arg)
{
    value_of_well = arg;
}

inline bool hero::SpellIsAvailable(i32 spell) const
{
    return available_spells[spell];
}

// A hero in CTradeRequestMsg and CHeroUpdateMsg. The original sends the whole
// object, 1170 bytes. A current std::string is larger than the 16 bytes of
// Visual C++ 6.0's, so the record keeps those 16 bytes and leaves them zero.
// The original reads that as an empty string. The receiver keeps its own copy
// of the biography, which came with the map.
//
//   +------+----+--------+-----------+--------+
//   | head | id | middle | biography |  tail  |
//   +------+----+--------+-----------+--------+
// A hero has private members, so C++ leaves offsetof to the compiler. All of
// ours give the member's place.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
struct THeroRecord {
    enum { BIOGRAPHY_SIZE = 16 };
    u8 m_head[offsetof(hero, id)];
    THeroID id;
    u8 m_middle[offsetof(hero, m_biography) - offsetof(hero, id) - sizeof(THeroID)];
    u8 m_biography[BIOGRAPHY_SIZE];
    u8 m_tail[sizeof(hero) - offsetof(hero, m_biography) - sizeof(MapText)];

    THeroRecord& operator=(const hero& source)
    {
        const u8* bytes = reinterpret_cast<const u8*>(&source);
        memcpy(this, bytes, offsetof(hero, m_biography));
        memset(m_biography, 0, sizeof(m_biography));
        memcpy(m_tail, bytes + sizeof(hero) - sizeof(m_tail), sizeof(m_tail));
        return *this;
    }
};

inline hero& hero::operator=(const THeroRecord& record)
{
    u8* bytes = reinterpret_cast<u8*>(this);
    memcpy(bytes, &record, offsetof(hero, m_biography));
    memcpy(bytes + sizeof(hero) - sizeof(record.m_tail), record.m_tail, sizeof(record.m_tail));
    return *this;
}
#pragma GCC diagnostic pop

#pragma pack(pop)

// Movement allowances from movement.txt. The Stables bonus is stored separately.
struct type_movement_constants {
public:
    // The slowest creature sets the index, capped at the final row.
    enum { MAX_LAND_SPEED = 20 };
    i32 m_land[MAX_LAND_SPEED + 1];
    i32 m_sea[kNumMasteries + 1];
    i32 m_equestriansGlovesBonus;
    i32 m_bootsOfSpeedBonus;
    i32 m_oceanGuidanceBonus;
    i32 m_seaCaptainsHatBonus;
    i32 m_lighthouseBonus;
};
extern type_movement_constants move_constants;
// This hero.cpp entry point loads both the ballistics and movement tables.
bool initialize_ballistics_table();

std::bitset<kNumSpells> markArtifactSpells(i32 artifactId);
i32 HeroView(THeroID iHeroID, i32 bNoDismiss, i32 bAlreadyFaded,
             bool bQuickView);

// The artifact being dragged and the selected army slot.
extern type_artifact holding_artifact;
extern i32 giHeroScreenSrcIndex;
extern i32 gbNoDismiss;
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
        PRIMARY_NAME_FIRST_ID = 0x67,
        SPECIALTY_LABEL_ID = 0x6b, EXPERIENCE_LABEL_ID = 0x6c,
        MANA_LABEL_ID = 0x6d,
        QUEST_LOG_LABEL_ID = 0x6e, DISMISS_LABEL_ID = 0x6f,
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
        // Items of the mod 10SSkills: picture, name and rank of two more skills, and the
        // numbers of morale and luck.
        ADDED_SKILL_FIRST_ID = 0x1f5, ADDED_SKILL_LAST_ID = 0x1fa,
        MORALE_VALUE_ID = 0x1fb, LUCK_VALUE_ID = 0x1fc,
        EXIT_ID = 0x7800
    };
    enum {
        HERO_SCREEN_NO_ARMY_SLOT = -1,
        VISIBLE_BACKPACK_SLOTS = BACKPACK_SLOT_4_ID - BACKPACK_SLOT_0_ID + 1,
        MOST_VISIBLE_SKILLS = 10
    };
    // Index of the first hero in the list on the right.
    i32 m_topHeroIndex;
    bool m_tavernPreview;
    i32 m_skillPage;
    Era::SkillCard m_visibleSkills[MOST_VISIBLE_SKILLS];
    i32 m_skillHero, m_lastPage;
    bool m_quickView;
    // Retail bug: the constructor reads Widgets.back() before adding a widget.
    widget* m_field64;
    THeroScreenWindow();
    virtual ~THeroScreenWindow();
private:
    virtual i32 WindowHandler(struct message& msg);
public:
    void update_slot(TArtifactSlot slot);
    void update_all_slots();
private:
    void HeroMessageUpdate(char* cText);
    void UpdateHeroScreenStatusBar(struct message& msg);
    void UpdateHeroLocator(i32 iWhich);
public:
    void UpdateHeroLocators();
    void SetupHeroView();
    virtual i32 ExitDialog(struct message& msg);
    // Redraw the doll, the backpack, the statistics and the army after
    // they changed; the selected stack is gone.
    void Refresh();
private:
    bool TakesArmyShortcut(i32 slot, i32 qualifier) const;
    // The HD edition's additions for the local player's own hero: the
    // backpack window, the artifact picker, Alt moves between the doll
    // and the backpack, the wheel, combinations in the backpack, the
    // tactics question and the artifact suits. Returns whether it took
    // the message.
    bool OnHDMessage(struct message& msg);
    void ArrangeHDLayout();
    void OpenBackpackWindow();
    void OpenArtifactPicker(i32 slot);
};

// The hero screen opened from the level-up window (HD edition): a right
// click on an artifact only describes it and the middle-button picker
// is off.
void SetHeroScreenFromLevelUp(bool fromLevelUp);

extern THeroScreenWindow* heroWin;
// Splitting highlights empty army slots and matching stacks.
extern i32 divideStatus;

#endif
