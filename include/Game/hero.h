#ifndef HOMM3_HERO_H
#define HOMM3_HERO_H

#include <algorithm>
#include <string>

#include "advmgr_popup.h"
#include "armygrp.h"
#include "artifact.h"
#include "csprite.h"
#include "heroid.h"
#include "herospec.h"
#include "mapcell.h"
#include "primaryskill.h"
#include "spellschool.h"

#include "heroclass.h"
#include "herotraits.h"

#pragma pack(push, 1)

enum EHeroBackpackLimit {
    HERO_BACKPACK_CAPACITY = 64
};

// Shared packed prefix of heroes and boats.
struct type_obscuring_object {
public:
    short mapX;
    short mapY;
    short mapZ;

private:
    // Native bool accessors return these bytes directly, without conversion.
    bool valid;
    type_point obscured_location;

public:
    char m_paddingBeforeObscuredType;

private:
    TAdventureObjectType type;

    bool was_trigger;

public:
    char m_paddingBeforeExtraInfo[3];

    type_obscuring_object();
    class mine* get_obscured_mine() const;

    type_point get_location() const
    {
        return type_point(mapX, mapY, mapZ);
    }

    TAdventureObjectType get_obscured_object() const
    {
        if (valid)
            return type;
        return NOTHING;
    }

    bool get_obscured_trigger() const { return valid && was_trigger; }
    class town* get_obscured_town() const;

    TAdventureObjectType get_obscured_type() const { return type; }

    bool obscured_is_trigger() const
    {
        return was_trigger;
    }

    unsigned long get_obscured_extra_info() const { return extra_info; }
    void initialize();

    bool is_on_map() const { return valid; }
    bool load(void* infile);

    bool obscures_town() const
    {
        return valid && was_trigger && type == TOWN;
    }
    void restore_cell();
    bool save(void* outfile);

protected:
    void obscure_cell(TAdventureObjectType new_type, long id);

private:
    unsigned long extra_info;
};

#pragma pack(pop)

// boat - the adventure-map vessel. It lives here for the same reason
// type_obscuring_object does.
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

    // A spell scroll is represented by artifact id 1 and its SpellID
    // payload; this semantic constructor is distinct from the generic
    // TArtifact constructor above.
    explicit type_artifact(SpellID new_spell)
    {
        type = eArtifactSpellScroll;
        spell = new_spell;
    }
    void get_rollover_text(char* buffer) const;
    // Ordinary artifacts use the TArtifact constructor; scrolls use SpellID.
    // A separately decoded payload is assigned explicitly by its owning
    // caller.

    // townmgr.cpp's blacksmith right-click text calls this on a copy of
    // the war machine's artifact record.
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        get_description() const;
};

class boat;

// The two combat latches hero::Deallocate consults before dismissing the
// army and before re-rolling the garrison. Defined in cmbtmgr.cpp;
// declared here rather than by including cmbtmgr.h.
extern bool gbRetreatWin;
extern bool gbSurrenderWin;

std::string readLengthPrefixedString(TAbstractFile* infile);

extern int castleOpen;
// movement.txt row 6 column 5, the Stables bonus: three readers fix the
// role. The ballist.txt parser loads it with five siblings; its definition
// is hero.cpp's.
extern int stables_bonus;

class hero : public type_obscuring_object {
    friend class advManager;

public:
    enum {
        // The first portrait row past the heroes' own (a campaign hero's).
        CUSTOM_NAME_CAMPAIGN_PORTRAIT = kNumHeroes,
        PRIMARY_STAT_DIALOG_TYPE = 1,
        PRIMARY_STAT_QUICK_DIALOG_TYPE = 4,
        PRIMARY_STAT_DIALOG_Y = 28,
        PRIMARY_STAT_RESOURCE_FIRST = 31,
        PRIMARY_STAT_RESOURCE_QUANTITY = 0x10000
    };
    // The nineteenth equipped position.
    enum { EQUIPPED_SLOT_SOD_MISC = kNumArtifactSlots };
    // hero::Deallocate's domain. The availability byte's 0x40 rung is the
    // "sits in a tavern recruit pool" sentinel game::Load memsets the whole
    // array with; two campaigns (CAMPAIGN_BLOOD and CAMPAIGN_FIRE) keep one
    // specific hero recruitable after death, addressed once by portrait
    // (one of the portrait rows past the 156 heroes) and once by id,
    // eHeroLordHaartLich.
    enum {
        HERO_AVAILABILITY_TAVERN_POOL = 0x40,
        HERO_AVAILABILITY_PRISON = 0x41,
        DEALLOCATE_KEPT_PORTRAIT = 0x9e
    };
    // hero::CheckLevel's domain. The class-traits row carries TWO
    // primary-skill chance columns and the level-up takes the second from
    // level 10 up. The campaign/hero pair (CAMPAIGN_YOG and its Yog, who
    // has eHeroSolmyr's id there) is the one scenario that swaps in the
    // Barbarian class row instead of the hero's own, and re-rolls against
    // that row's first two chances rather than a percentile;
    // CAMPAIGN_YOG's 14 collides in VALUE with eSecSkillSchoolOfAirMagic
    // - different domains.
    enum {
        LEVEL_UP_LOW_LEVEL_LAST = 9,
        LEVEL_UP_SKILL_CHOICES = 2
    };
    // playerData::personality as hero::GetMobility reads it: an AI player
    // above the difficulty threshold gets +75 movement, and +50 more when
    // its personality is the Explorer. game setup gives humans
    // personality 3 and computers Random(0, 2), and the thieves guild
    // prints it through ARRAYTXT's cPersonality rows: Warrior, Builder,
    // Explorer, Human.
    enum { AI_PERSONALITY_EXPLORER = 2, AI_PERSONALITY_HUMAN = 3 };
    // Spell points.
    short mana;
    // The enum's underlying int and the Windows town callers' dword
    // loads agree with this packed offset.
    THeroID id;
    int m_order;
    // Owning player.
    signed char playerOwner;
    // hero::initialize_hero copies exactly thirteen bytes of the setup
    // record's name here; SetRolloverText passes this band to sprintf.
    char name[13];
    THeroClass hero_class;
    // The current-hero gate in hero::getBiography compares this byte
    // directly against portrait id 156.
    unsigned char portrait;
    // BuildPath copies this packed target point out of the record. The
    // two leading coordinates are dwords.
    int targetX;
    int targetY;
    // The short width is invisible to the only other consumer.
    short targetZ;
    short last_magic_school_level;
    unsigned short target_distance;
    bool target_is_critical;
    // The two coordinates are read ZERO-extended and the radius SIGNED.

    // kPatrolNone is the "not patrolling" sentinel patrolX carries.
    enum { kPatrolNone = 0xff };
    // facing below takes an EMapDirection (struct.h).
    // sw, w, nw.
    unsigned char patrolX;
    unsigned char patrolY;
    signed char patrolRadius;
    unsigned char facing;
    // Bit 0, GroupedFormation, is the tight formation: the hero
    // screen's WindowHandler clears it for FORMATION_LOOSE_ID and sets
    // it for FORMATION_TIGHT_ID. Bit 1, PlacementFormation, is the
    // tactics toggle: TACTICS_ID flips it, and SetupHeroView highlights
    // that button from it while the hero has Battle Tactics.
    enum Formation {
        GroupedFormation = 1,
        PlacementFormation = 2
    };
    unsigned char formation;
    // ProcessHover uses this full signed DWORD as the movement allowance
    // for each later day when converting a path cost to turns.
    int maxMobility;
    // The hero's remaining movement points.
    int currMobility;
    int experience;
    // That is HoMM3's per-level specialty growth, so the field is the
    // hero's level.
    short Level;
    unsigned long TrainingGroundFlags;
    unsigned long DefenseTowerFlags;
    unsigned long GardenOfRevelationFlags;
    unsigned long MercCampFlags;
    unsigned long PowerSchoolFlags;
    // One visit bit per Tree of Knowledge id. SetTreeHelpText masks the
    // cell's low five extra-info bits into this dword.
    unsigned long TreeOfKnowledgeFlags;
    unsigned long LibraryFlags;
    // One dword of "this hero has already used that object" bits, indexed
    // by the cell's extraInfo: hero::VisitedArena tests `(1 <<
    // cell->extraInfo) & [this+0x73]` and SetVisitedArena ORs the same bit
    // in.
    unsigned long ArenaFlags;
    unsigned long MagicSchoolFlags;
    unsigned long WarSchoolFlags;
    unsigned long UniversityFlags;
    unsigned long Shrine1Flags;
    unsigned long Shrine2Flags;
    unsigned long Shrine3Flags;
    //   SRand(level*214013 + iLevelSeed*156823 + 154079)
    unsigned char iLevelSeed;
    unsigned char lastWisdom;
    armyGroup heroArmy;
    signed char SSLevel[kNumSecSkills];
    // Acquisition-order band. GetNthSS scans it for order iWhich+1 and
    // returns the slot index; GiveSS writes skillCount+1 into the
    // newly-learned slot and TakeSS decrements every entry above the
    // vacated one before zeroing it.
    unsigned char SSOrder[kNumSecSkills];
    // Number of secondary skills known.
    int numSSs;
    // The hero's flag word. Read as a full DWORD and tested bitwise.
    //
    // Most bits mark an adventure object visited since the hero's last
    // battle, usually with a morale or luck change carried in
    // moraleBonus/luckBonus: ApplyBattleWinTemps clears every one
    // of them together with the two bonuses, and the morale and luck
    // descriptions print a line per set bit. The well mark lasts the
    // day and the stables mark the week (game::PerDay, game::PerWeek).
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
        // Set by deallocate on a hero who retreated or surrendered into
        // the tavern: he keeps his spent mana and movement, and the
        // weekly tavern refresh leaves him in his slot. Cleared when
        // the owner's turn comes round (game::NextPlayer) and by
        // game::PerDay.
        HERO_FLAG_FLED_TO_TAVERN = 0x20000,
        HERO_FLAG_IN_BOAT = 0x40000,
        HERO_FLAG_VISITED_SIRENS = 0x100000,
        HERO_FLAG_VISITED_WARRIOR_TOMB = 0x200000,     // morale -3
        // The three hero cheats: maximum luck, maximum morale, and
        // unlimited movement (getMobility returns 1000000).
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
    // Disguise controls the enemy-army view; flight/water-walking feed
    // movement costs.
    TSkillMastery disguiseLevel;
    TSkillMastery flightLevel;
    TSkillMastery waterWalkLevel;
    signed char moraleBonus;
    signed char luckBonus;
    // The "skip me" byte. playerData::NextHero takes a hero only when
    // IsMobile() is true AND this byte is zero, which is exactly the
    // adventure screen's next-hero button skipping a sleeping hero.
    unsigned char IsSleeping;
    long bounty;
    std::bitset<48> TownSpecialGrantedMask;
    TSkillMastery identifyLevel;

private:
    type_artifact equipped[kNumArtifactSlots + 1];

public:
    // Per slot class (TArtifactTraits::m_allowableSlotMask), the positions
    // locked by assembled combination artifacts. Equipping a combination
    // counts one position for every component except the first one of the
    // assembled artifact's own class; remove_artifact uncounts the same.
    // canEquipArtifactInEmptySlot refuses a class whose free positions the
    // locks fill, and update_slot and swapManager::UpdateSlot draw that many
    // empty positions of the class with the lock (artifact frame 0x91).
    unsigned char m_lockedSlotCounts[15];

private:
    type_artifact backpack[HERO_BACKPACK_CAPACITY];
    signed char backpack_count;

public:
    // Per-hero sex copied from THeroTraits during initialize.
    int m_sex;

    // The custom BIOGRAPHY flag and text: getBiography returns the text,
    // and hero::initialize_hero fills the pair from
    // HeroExtra::m_hasCustomBiography/m_biography.
    unsigned char m_hasCustomBiography;
    // Dinkumware std::string object, not merely its internal +4 pointer.
    // hero::initialize_hero assigns the shared empty string through the normal
    // operator= path.
    std::string m_biography;

    // The base and the four members that carry constructors run first
    // (type_obscuring_object, army, TownSpecialGrantedMask,
    // equipped/backpack, customName), then the body re-clears the
    // identity band. The class ALREADY had a non-trivial implicit
    // constructor - army, the bitset and the Dinkumware string each have
    // one - so declaring this changes what that constructor does, not
    // whether one exists.
    hero();
    void initialize(short index);

private:
    //   - 0x3ea + 70 == 0x430, the second table's own base;
    //   - 0x430 + 70 == 0x476, and 0x476 is where the four primary skills
    //     start. A whole-image scan of byte displacements in 0x3ea..0x47f
    //     matches.

    bool in_spellbook[kNumSpells];
    bool available_spells[kNumSpells];
    signed char stats[kNumPrimarySkills];

    // AI_value_of_combat reads this as a float, widens it to double and
    // uses it as the attacking side's combat modifier.
    float aggression;

    long value_of_power;
    long value_of_duration;
    long value_of_knowledge;
    long value_of_spring;
    long value_of_well;

public:
    void setPrimarySkills(const signed char* newStats);
    unsigned char HasArtifact(int whichArtifact) const;
    bool HasSecondarySkill(int iWhich);
    // The fill value is the bool tables' own false; an unsigned char 0
    // converts it per store (neg/addic/subfe). Windows bytes are the same
    // either way.
    void clearSpells()
    {
        std::fill_n(in_spellbook, sizeof(in_spellbook), false);
        std::fill_n(available_spells, sizeof(available_spells), false);
    }
    long get_equipped_artifacts(bool countWarMachines) const;
    long get_number_in_backpack(bool countWarMachines) const;
    // Sets both per-spell byte tables for one spell.
    void AddSpell(int whichSpell);

    void Deallocate(bool bGameLoaded, bool remote_move);
    void UpdateArmies();
    void HeroScreenUpdate();
    void GetArmyStrengths(unsigned long*);
    // GiveExperience calls CheckLevel on both of its arms.
    static int GetLevel(int iExperience);

private:
    // Rebuilds available_spells after artifact changes.
    void update_spell_list();

public:
    bool isLevelUpCampaignOverride() const;
    void CheckLevel();
    // Map/scenario setup application.
    void initialize_hero(const class HeroExtra* setup);
    // The hero screen's yes/no prompt for taking a combination artifact
    // apart: it builds `<artifact description>\n\n<general text 734>`
    // and returns the dialog reply.
    int showDisassembleArtifactDialog(int artifact);
    // It resolves the component's targetCombo, describes the ASSEMBLED
    // artifact and asks general text 733 with the component's name
    // formatted in.
    int showAssembleArtifactDialog(int artifact);
    // The Windows body passes the artifact's one-word address and never
    // treats it as optional.
    void ViewArtifact(const type_artifact& artifact, int isQuickView);
    // Repaints the hero screen's four primary-stat texts and its luck
    // and morale icon frames.
    void UpdateStats();

    // The placement test hero::canReplaceArtifactInSlot wraps. It changes
    // nothing: it answers whether `artifact` fits `slot` (any slot for
    // -1), counting the positions combination artifacts lock.
    bool canEquipArtifactInEmptySlot(long artifact, long slot);
    // Decides whether the artifact being dragged may drop into an
    // equipment slot.
    bool canReplaceArtifactInSlot(long artifact, long slot);
    // Checks spell access, mana, boat reachability and pool space.
    bool can_summon_boat() const;
    void UpgradeCreatures(int sourceCreatureType, int destCreatureType);
    long GetNavigationFactor() const;
    float GetLogisticsFactor() const;
    float GetSorceryFactor() const;
    // The mobility pair: the no-arg form reads the boat bit out of
    // `flags` and forwards to the other.
    int GetMobility(bool sea_movement) const;
    int GetMobility() const;
    // The four primary skills, each clamped to 0..99, with slots 2 and
    // 3 floored at 1.
    short get_primary_skill_total() const;
    // Enables overland flight and charges its terrain-adjusted
    // per-mastery mana cost.
    void Fly(int level);
    // one-argument setter for waterWalkLevel.
    void WalkOnWater(int level);
    // Tests whether a packed map point is inside Visions range.
    bool IsInIdentifyRange(const type_point& location) const;

private:
    // Checks terrain, passability and blocking trigger objects.
    bool can_land() const;

public:
    TSkillMastery getIdentifyLevel() const;
    void applyCreatureStatBonuses(int creatureType,
                         TCreatureTypeTraits* traits) const;
    class playerData* get_player() const;
    bool belongs_to_human() const;
    int GetMobilityFrame() const;
    int GetManaFrame() const;
    static int GetExperience(int iLevel);
    static int GetExperienceIncrement(int level);
    // Estates gold per day, the int twin of the five specialty-factor
    // getters.
    int GetEstatesBonus() const;
    long get_hit_point_bonus(int creatureType) const;
    // The three backpack primitives; all three walk `backpack` above.
    long get_last_backpack_index() const;
    // The patrol test: Manhattan distance from the patrol anchor, same
    // level, against patrolRadius.
    bool is_in_patrol_radius(struct type_point point) const;
    // The fourth backpack primitive; closes the hole a removed slot
    // leaves and drops `backpackCount`.
    void remove_backpack_artifact(short slot);
    void rotate_backpack_left();
    void rotate_backpack_right();
    void ApplyBattleWinTemps();
    void ApplyBattleLossTemps();
    // Unequips ONE equipped slot, by slot INDEX.
    void remove_artifact(long slot);
    // Equips an artifact record into an ordinal slot; negative slot
    // selects the first legal position.
    bool equip_artifact(const type_artifact& artifact, long slot);
    // Disassembles the combination artifact in one equipped slot, then
    // equips each component into its first legal position.
    void disassembleCombinationArtifact(long slot);

    // DrawHeroPart and its shadow twin call this header helper at each
    // sprite draw.
    bool GetHflip()
    {
        return facing > MAP_DIRECTION_SOUTH;
    }
    // The idle frame for the hero's current facing.
    hero_seqid GetStandSequence();
    // Inserts an artifact into the backpack, shifting the tail up when
    // the requested slot is occupied. `slot` < 0 means "first free".
    bool add_to_backpack(const type_artifact& artifact, long slot);
    // Drops the artifact backing a war machine when the machine dies.
    void DestroySiegeWeaponArtifact(int creature_type);
    std::string get_backpack_error(TArtifact artifact) const;
    unsigned char GiveArtifact(const type_artifact& artifact,
                               unsigned char announce,
                               bool bCheckEnd);
    // Spends mana and refreshes the local adventure hero locators while
    // that manager is active.
    void UseSpell(int cost);
    // Consumes this hero from one player's tavern offers, charges the
    // standard gold cost and places the hero on the map.
    void hire(int iPlayer, type_point point);
    const char* getClassName();
    bool VisitedArena(const NewmapCell* cell) const;
    void SetVisitedArena(const NewmapCell* cell);
    unsigned char IsWieldingArtifact(int whichArtifact) const;
    // The by-id overload: finds the artifact in the backpack first,
    // then in the equipped slots, and unequips it.
    bool remove_artifact(TArtifact artifact);
    // Drains another hero's equipped slots and backpack into this
    // hero's backpack.
    void TransferArtifacts(hero* src);
    // "this hero can still be given an order this turn".
    bool IsMobile() const;
    const char* GetSpecificAbilityText();
    const char* GetSpecificAbilityTextShort();
    int valueOfSpell(SpellID spell) const;
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        get_luck_description() const;
    std::basic_string<char, std::char_traits<char>, std::allocator<char> >
        get_morale_description() const;
    int GetLuck(const hero* otherHero, bool on_cursed_ground,
                bool apply_limits) const;
    int GetMorale(const hero* otherHero, bool on_cursed_ground,
                  bool apply_limits) const;
    int MoraleIncreaseValue(int value);
    int LuckIncreaseValue(int value);
    int getSeerSkillRewardValue(int skill, int level);
    void reset_artifacts();
    int GiveRandomArtifact();
    int GetSpellDurationBonus() const;
    int GiveExperience(int howMuch, int bCheckLevel,
                       bool show_cap_window);
    void GiveResource(int whichRes, int howMuch);
    int GetVisibility() const;
    float GetMagicResistanceFactor() const;
    // The rest of the specialty factor family, all one shape (see the note
    // over GetOffenseFactor in src/Game/hero.cpp).
    float GetArcheryFactor() const;
    float GetEagleEyeChance() const;
    float GetExperienceBonusFactor() const;
    int GetMysticismBonus() const;
    TAdventureObjectType getSpecialTerrainObjectType();
    long get_combat_speed_bonus() const;

    void obscure_cell()
    {
        type_obscuring_object::obscure_cell(HERO, id);
    }

    int GetMaxMana() const
    {
        return static_cast<int>(
            GetPrimarySkill(3) * 10 * GetIntelligenceFactor());
    }
    void ViewStat(int whichStat, int isQuickView);
    int GiveSS(int iWhichSS, int iNumLevelsToGive);
    // The secondary-skill trio; SetSS dispatches to the other two, so
    // all three need the declaration.
    void SetSS(int iWhichSS, int iLevelToSet);
    int TakeSS(int iWhichSS, int iNumLevelsToTake);
    int CreatureTypeCount(int creatureType);
    int GetNthSS(int iWhich);

    inline town* GetOccupiedTown()
    {
        return get_obscured_town();
    }
    float GetSurrenderCostFactor() const;
    float GetOffenseFactor() const;
    float GetDefenseFactor() const;
    float GetIntelligenceFactor() const;
    float GetFirstAidFactor() const;

    void AdjustPrimarySkill(int skill, int amount) { stats[skill] += amount; }

    // The floor is an if/return pair.
    int GetPrimarySkill(int skill) const
    {
        if (stats[skill] > 99)
            return 99;
        if (stats[skill] > 0)
            return stats[skill];
        if (skill >= 2)
            return 1;
        return 0;
    }

    void SetPrimarySkill(int skill, int amount) { stats[skill] = amount; }

    bool IsFlying(bool check_terrain) const
    {
        return !(flags & HERO_FLAG_IN_BOAT)
            && (flightLevel != eMasteryInvalid || IsWieldingArtifact(eArtifactAngelWings))
            && (!check_terrain || !can_land());
    }

    bool CanWalkOnWater(bool check_terrain) const
    {
        return !(flags & HERO_FLAG_IN_BOAT)
            && (waterWalkLevel != eMasteryInvalid || IsWieldingArtifact(eArtifactBootsOfLevitation))
            && (!check_terrain || !can_land());
    }

    bool IsDisguised() const;
    int get_special_terrain() const;
    long modify_spell_damage(SpellID spell, int damage, const class army* target_army) const;

    type_point get_target() const
    {
        return type_point(targetX, targetY, targetZ);
    }

    float get_aggression() const { return aggression; }

    void set_aggression();

    // UI-decoded indices convert to that domain at use.
    const type_artifact& get_artifact(TArtifactSlot slot) const
    {
        return equipped[slot];
    }

    const type_artifact& get_backpack(long slot) const
    {
        return backpack[slot];
    }
    TSkillMastery get_spell_level(SpellID spell, int magicTerrain) const;

    TSkillMastery get_spell_level(SpellID spell) const
    {
        return get_spell_level(spell, get_special_terrain());
    }

    long get_value_of_duration() const { return value_of_duration; }

    long get_value_of_knowledge() const
    {
        return value_of_knowledge;
    }

    long get_value_of_power() const
    {
        return value_of_power;
    }

    long get_value_of_spring() const { return value_of_spring; }

    long get_value_of_well() const { return value_of_well; }

    bool is_in_spellbook(SpellID spell) const
    {
        return in_spellbook[spell];
    }

    void set_value_of_duration(long arg)
    {
        value_of_duration = arg;
    }

    void set_value_of_knowledge(long arg)
    {
        value_of_knowledge = arg;
    }

    void set_value_of_power(long arg)
    {
        value_of_power = arg;
    }

    void set_value_of_spring(long arg)
    {
        value_of_spring = arg;
    }

    void set_value_of_well(long arg)
    {
        value_of_well = arg;
    }
    TSkillMastery GetSpellSchoolLevel(TSpellSchool school_mask,
                                      int magicTerrain) const;

    // Complete's two-argument member accepts the terrain id so the four
    // expansion magic terrains remain distinct from Magic Plains.
    TSkillMastery GetSpellSchoolLevel(TSpellSchool school_mask) const
    {
        return GetSpellSchoolLevel(school_mask, get_special_terrain());
    }
    TSpellSchool GetHighestSchool(TSpellSchool school_mask) const;

    bool SpellIsAvailable(int spell) const
    {
        return available_spells[spell];
    }
    int GetManaCost(int iWhichSpell, const class armyGroup* enemy,
                    int magicTerrain) const;

    int GetManaCost(int iWhichSpell) const
    {
        return GetManaCost(
            iWhichSpell, NULL,
            get_special_terrain());
    }
    float get_combat_value_modifier() const;

    // The header helper used by GetManaCost's own-stack discount
    // (armyGroup::IsMember).
    bool HasArmy(TCreatureType type) const
    {
        return heroArmy.IsMember(type);
    }

    int GetExperienceIncrement() const
    {
        return GetExperienceIncrement(Level);
    }

    TSkillMastery get_secondary_skill(TSecondarySkill skill) const
    {
        return TSkillMastery(SSLevel[skill]);
    }
    float GetNecromancyFactor(bool apply_limit) const;
    int GetHeroSpellBonus(SpellID spell_id, int target_level, int value) const;

    bool IsMale() const
    {
        return m_sex == 0;
    }
    TCreatureType getNecromancyCreature();
    const char* getBiography();
    bool hasCombinationArtifactComponents(int combination);
    bool assembleCombinationArtifact(int combination, long slot);
    // Called after a slot changes, it records the assembled combination the artifact
    // belongs to, or - when every component of a combination is now worn - offers the
    // assembly through a NormalDialog and calls hero::assembleCombinationArtifact on yes.
    void offerCombinationArtifactAssembly(long slot);
    boat* find_summonable_boat() const;
    void PlaceInMap(int iPlayer, type_point point, bool reset_flags);
    int load(TAbstractFile* infile, int saveVersion);
    int save(TAbstractFile* outfile);
};

#pragma pack(pop)

struct type_movement_constants {
public:
    int m_land[21];
    int m_sea[4];
    int m_equestriansGlovesBonus;
    int m_bootsOfSpeedBonus;
    int m_oceanGuidanceBonus;
    int m_seaCaptainsHatBonus;
    int m_lighthouseBonus;
};
extern type_movement_constants move_constants;

std::bitset<kNumSpells> markArtifactSpells(int artifactId);
int HeroView(int iHeroID, int bNoDismiss, int bAlreadyFaded,
             bool bQuickView);

// The first datum is an actual type_artifact: its adjacent dword is
// initialized to -1 by the same static initializer, and every artifact-drag
// path treats the pair as one artifact record. The second is the selected
// army slot used by the hero-screen message paths.
extern type_artifact holding_artifact;
extern int giHeroScreenSrcIndex;
// The hero on screen is hero.cpp's own static (g_currentHero there).
// HeroView stores GetLocalPlayer()->FindHero(gpCurrentHero->id) here before
// SetupHeroView. UpdateHeroLocator compares it with topHero + locator index.
extern int g_heroScreenHeroPosition;
// HeroView's second argument, stashed on entry. SetupHeroView reads it as
// the "dismiss button stays dead" latch, a full DWORD.
extern int gbNoDismiss;
// HeroView's FIRST argument, stashed on entry beside the one above.
extern int iOrigHeroViewID;

class THeroScreenWindow : public CAdvPopup {
public:
    enum EArtifactSlotBounds {
        ARTIFACT_SLOT_FIRST = 0,
        ARTIFACT_SLOT_COUNT = kNumArtifactSlots + 1
    };
    // The hero screen's widget ids, as UpdateHeroScreenStatusBar's switch
    // surfaces them in message::codeY. Enumerated exhaustively even across
    // consecutive runs, the TCombatOptionsWindow::*_ID precedent - and
    // required, because raw hex `case` labels trip the magic-case-label
    // cleanliness floor. The three label/value/icon triplets are told apart
    // by what SetupHeroView writes into them (the specialty icon frame is the
    // hero id, the experience and mana values are formatted there) and by the
    // WindowHandler arm each triplet shares (specialty text, experience and
    // spell-point dialogs). The buttons' roles follow from their handlers and
    // hotkeys: Q quest log, D dismiss, L/T formation, and the tactics toggle
    // SetupHeroView enables only for a hero with Battle Tactics.
    enum EHeroScreenWidgetId {
        ARTIFACT_SLOT_0_ID = 0x02,  ARTIFACT_SLOT_1_ID,  ARTIFACT_SLOT_2_ID,
        ARTIFACT_SLOT_3_ID,  ARTIFACT_SLOT_4_ID,  ARTIFACT_SLOT_5_ID,
        ARTIFACT_SLOT_6_ID,  ARTIFACT_SLOT_7_ID,  ARTIFACT_SLOT_8_ID,
        ARTIFACT_SLOT_9_ID,  ARTIFACT_SLOT_10_ID, ARTIFACT_SLOT_11_ID,
        ARTIFACT_SLOT_12_ID, ARTIFACT_SLOT_13_ID, ARTIFACT_SLOT_14_ID,
        ARTIFACT_SLOT_15_ID, ARTIFACT_SLOT_16_ID, ARTIFACT_SLOT_17_ID,
        ARTIFACT_SLOT_18_ID,
        BACKPACK_SLOT_0_ID = 0x28, BACKPACK_SLOT_1_ID, BACKPACK_SLOT_2_ID,
        BACKPACK_SLOT_3_ID, BACKPACK_SLOT_4_ID,
        PORTRAIT_ID = 0x2d,
        PRIMARY_SKILL_0_ID = 0x32, PRIMARY_SKILL_1_ID, PRIMARY_SKILL_2_ID,
        PRIMARY_SKILL_3_ID,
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
        // The split button: its deselect arm arms divideStatus,
        // under which an army-slot click splits the selected stack.
        SPLIT_ID = 0x7f,
        QUEST_LOG_ID = 0x80,
        DISMISS_ID = 0x81,
        SPECIALTY_TEXT_ID = 0x8b,
        // The eight hero locators down the right edge.
        HERO_LOCATOR_0_ID = 0x82, HERO_LOCATOR_1_ID, HERO_LOCATOR_2_ID,
        HERO_LOCATOR_3_ID, HERO_LOCATOR_4_ID, HERO_LOCATOR_5_ID,
        HERO_LOCATOR_6_ID, HERO_LOCATOR_7_ID,
        EXIT_ID = 0x7800
    };
    // The "no army slot selected" sentinel gHeroScreenArmySlot carries.
    enum { HERO_SCREEN_NO_ARMY_SLOT = -1 };
    // Constructor-initialized hero-list scroll origin. Locator i displays
    // localPlayer->heroes[topHero + i].
    int m_topHero;
    // The base constructors do not populate the vector, so this does not
    // establish a background or last-base-widget role.
    widget* m_field64;
    THeroScreenWindow();
    virtual ~THeroScreenWindow();
    virtual int WindowHandler(class message& msg);
    void update_slot(TArtifactSlot slot);
    void update_all_slots();
    void HeroMessageUpdate(char* cText);
    void UpdateHeroScreenStatusBar(class message* msg);
    void UpdateHeroLocator(int iWhich);
    void UpdateHeroLocators();
    // It dereferences no THeroScreenWindow member at all - `this` only
    // ever feeds member calls - so the layout above needs nothing for
    // it.
    void SetupHeroView();
    virtual int ExitDialog(class message& msg);
};

// The live hero-screen window. HeroView stores its `new
// THeroScreenWindow` result here before calling SetupHeroView.
extern THeroScreenWindow* heroWin;
// HeroView clears it on entry; the army repaint uses it three ways - it
// decides whether an EMPTY slot's widget is drawn at all, and it gates
// both selection-highlight arms of an occupied slot.
extern int divideStatus;

#endif
