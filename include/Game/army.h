#ifndef HOMM3_ARMY_H
#define HOMM3_ARMY_H

#include "va.h"
#include "includes.h"

#include <deque>
#include <vector>

#include "armygrp.h"
#include "herospec.h"
#include "monframeinfo.h"

class hero;
class armyGroup;
class town;
class sample;
class CSprite;

inline const char* GetArmyName(int type, int count);

// Directions 0..5 follow the six neighbors clockwise. A two-hex creature
// also has attack positions directly above and below it. GetAdjacentCellIndex
// maps those positions to neighbors of the other hex according to facing.
enum ECombatDirection {
    COMBAT_DIRECTION_NONE = -1,
    COMBAT_DIRECTION_NORTHEAST = 0x0,
    COMBAT_DIRECTION_EAST = 0x1,
    COMBAT_DIRECTION_SOUTHEAST = 0x2,
    COMBAT_DIRECTION_SOUTHWEST = 0x3,
    COMBAT_DIRECTION_WEST = 0x4,
    COMBAT_DIRECTION_NORTHWEST = 0x5,
    COMBAT_DIRECTION_COUNT = 0x6,
    COMBAT_DIRECTION_WIDE_UPPER = 0x6,
    COMBAT_DIRECTION_WIDE_LOWER = 0x7,
    COMBAT_DIRECTION_WIDE_COUNT = 0x8
};

// One bit per neighboring attack position.
const int COMBAT_DIRECTION_MASK = (1 << COMBAT_DIRECTION_COUNT) - 1;
const int COMBAT_DIRECTION_WIDE_MASK = (1 << COMBAT_DIRECTION_WIDE_COUNT) - 1;

// Attackers start facing right and defenders start facing left.
enum EFacing {
    FACING_LEFT = 0x0,
    FACING_RIGHT = 0x1
};

// Attack times are one-based, even for an attacker already in position.
#define AI_ATTACK_THIS_TURN 1

// ValidAttack can require the chosen target, any enemy or any occupied cell.
enum EAttackCriteria {
    ATTACK_CRITERIA_TARGET = 0x0,
    ATTACK_CRITERIA_ENEMY = 0x1,
    ATTACK_CRITERIA_OCCUPIED = 0x2
};

// Wall segments in combatManager::wallTargets order.
enum TWallTargetId {
    const_no_wall_target = -1,
    eTargetUpperTower = 0,
    eTargetUpperWall = 1,
    eTargetMidUpperWall = 2,
    eTargetGate = 3,
    eTargetMidLowerWall = 4,
    eTargetLowerWall = 5,
    eTargetLowerTower = 6,
    eTargetMainBuilding = 7,
    kNumWallTargets = 8
};

enum EArmySpellCancelType {
    ARMY_CANCEL_SPELLS_AFTER_MOVE = 0,
    ARMY_CANCEL_SPELLS_AFTER_ATTACK = 1,
    ARMY_CANCEL_SPELLS_AFTER_DAMAGE = 2
};

// Each creature in the casting stack contributes this much.
const int ARCHANGEL_RESURRECTION_HP = 100;
const int PIT_LORD_RESURRECTION_HP = 50;
const int FAERIE_DRAGON_SPELL_POWER = 5;

// Master Genies, Ogre Mages and upgraded elementals cast at fixed power.
// The AI uses this as the duration when valuing their enchantments.
const int CREATURE_ENCHANTMENT_POWER = 6;

// Familiars return a fifth of the opposing hero's spell cost.
const int FAMILIAR_MANA_DIVISOR = 5;

const int MAX_BALLISTICS_DAMAGE = 2;

// One row per Ballistics mastery. Hit chances are percentages.
struct type_ballistics_traits {
    char chance_to_hit_main_building;
    char chance_to_hit_tower;
    char chance_to_hit_drawbridge;
    char chance_to_hit_wall;
    char shots;
    // Roll once for zero, one or two levels of damage.
    char chance_to_inflict_damage[MAX_BALLISTICS_DAMAGE + 1];
};

// initialize_ballistics_table loads these rows from Ballist.txt.
extern const type_ballistics_traits (&const_ballistics_traits)[kNumMasteries + 1];

// Each copy owns a reference. Assignment from a raw pointer takes over
// the caller's reference and releases the previous resource.
template<class T>
class t_resource_ptr {
public:
    T* m_resource;
    t_resource_ptr() { m_resource = NULL; }
    t_resource_ptr(const t_resource_ptr& that)
    {
        m_resource = that.m_resource;
        if (m_resource)
            m_resource->AddRef();
    }
    ~t_resource_ptr() { if (m_resource) m_resource->Dispose(); }

    operator T*() { return m_resource; }
    operator const T*() const { return m_resource; }
    T* operator->() { return m_resource; }
    const T* operator->() const { return m_resource; }

    t_resource_ptr& operator=(T* newResource)
    {
        if (m_resource)
            m_resource->Dispose();
        m_resource = newResource;
        return *this;
    }
};

class army;
typedef std::vector<army*> army_array;

class army {
public:
    enum TSampleID {
        WALK_SAMPLE = 0,
        ATTACK_SAMPLE = 1,
        WINCE_SAMPLE = 2,
        SHOOT_SAMPLE = 3,
        DIE_SAMPLE = 4,
        DEFEND_SAMPLE = 5,
        PRE_WALK_SAMPLE = 6,
        POST_WALK_SAMPLE = 7,
        MAX_SAMPLES = 8
    };

    // Offset from the combat stack's screen position to the sprite origin.
    enum {
        OFFSET_X = 196,
        OFFSET_Y = 267
    };

    // PowEffect advances each stack's animation independently.
    bool bShowAttackFrames;
    bool bShowRangeFrames;
    signed char iShowAttackFrameType;
    signed char iNextFrameType;
    signed char iRemainingFramesToPlay;
    // Walk changes draw order as the stack crosses into a different row.
    int iDrawPriority;
    bool bShowTroopCount;
    // Siege pairs -1 with an aim code. Melee can clear only the side, leaving the slot.
    int groupToAttack;
    int indexToAttack;
    int attackLimit;
    // Destination accepted by ValidPath.
    int targetCellIndex;
    bool bShowPowEffect;
    int iMirrorSourceIndex;
    int iMirrorDestIndex;
    int iRoundsLeftBeforeVanish;
    bool IsMoving;
    // Hide the stack for one frame to capture the background.
    bool LetsPretendImNotHere;
    enum TCreatureType armyType;
    int gridIndex;
    int currFrameType;
    int currFrameIndex;
    int facing;
    int walkDirection;
    int numTroops;
    // Damage can leave the old count on screen until the effect finishes.
    enum { NO_TROOP_COUNT_OVERRIDE = -1 };
    int numTroopsToShowOverride;
    int numTroopsBattleResurrected;
    bool eraReinforced;
    bool eraAlternate;
    bool eraManeuver;
    // Damage already taken by the top creature in the stack.
    int residualDamage;
    // Original army-group slot, restored by combatManager::UpdateArmyGroup
    // when it writes surviving stacks back after combat.
    int origPos;
    // Experience depends on losses relative to this starting count.
    int origNumTroops;
    int origSpeed;
    int origWalkCycleTime;
    int origHitPoints;
    // Multi-head attacks spend the luck roll on the first hit.
    int iLuckStatus;
    // Each stack has its own traits, including shots and spells remaining.
    TCreatureTypeTraits sMonInfo;
    bool show_fire_shield;
    // Damage sets bSomeUnitsDamaged on every hit and bAllUnitsKilled when the
    // stack becomes empty.
    bool bSomeUnitsDamaged;
    bool bAllUnitsKilled;
    // Spell to cast on this stack after the animation, or -1 for none.
    SpellID iPostPowSpellToCast;
    bool hitByCreature;
    // Hypnotize changes the controlling side without changing ownership.
    int group;
    int index;

    unsigned long iLastFidgetTime;
    // Mirror Image slides the clone from the original's hex into its own.
    int ySpecialMod;
    int xSpecialMod;
    // A stack that has returned to its waiting pose stops advancing.
    int bPowSequenceComplete;
    signed char* yModify;
    SMonFrameInfo sMonFrameInfo;
    t_resource_ptr<CSprite> stdIcon;
    t_resource_ptr<CSprite> missileIcon;
    int image_height;
    t_resource_ptr<sample> armySample[MAX_SAMPLES];
    // Larger values act sooner in the AI's predicted move order.
    long expected_move_order;
    // Each spell has a duration and a mastery level.
    int numSpellInfluences;
    int spellInfluence[kNumSpellsAndCreatureEffects];
    typedef std::deque<SpellID> TSpellQueue;
    TSkillMastery spell_level[kNumSpellsAndCreatureEffects];
    TSpellQueue SpellInfluenceQueue;
    float PaletteEffect;
    int retaliationCount;
    // Bless adds to maximum damage and Curse subtracts from minimum damage.
    long blessFactor;
    long curseFactor;
    // Anti-Magic blocks spells below this level.
    int antiMagicSpellLevel;
    int bloodlustBonus;
    int precisionBonus;
    int weaknessPenalty;
    int toughskinBonus;
    int disruptiverayPenalty;
    int prayerBonus;
    int mirthBonus;
    int sorrowPenalty;
    int fortuneBonus;
    int misfortunePenalty;
    int slayerLevel;
    // Jousting uses the distance traveled. Counterstrike increases the
    // number of retaliations allowed per round.
    int joustBonus;
    int counterstrokeBonus;
    // Frenzy converts defense to attack.
    float frenzyAdjust;
    // Fraction of damage dealt while recovering from Blind.
    float blindFactor;
    // An Efreet Sultan has an innate 20% shield when the spell is absent.
    float fire_shield_strength;
    // Poison reduces maximum hit points by 10% per round, down to 50%.
    float poison_penalty;
    float protectionFromAirFactor;
    float protectionFromFireFactor;
    float protectionFromWaterFactor;
    float protectionFromEarthFactor;
    float shieldDamageFactor;
    float airShieldDamageFactor;
    // A stack recovering from both effects takes the larger damage penalty.
    bool residualBlindness;
    bool residualParalyze;
    // Advanced or Expert Forgetfulness prevents ranged attacks.
    TSkillMastery forgetfulness_level;
    float slowPenalty;
    int tailwindBonus;
    int diseaseDefensePenalty;
    int diseaseAttackPenalty;
    // Native terrain grants attack and defense, plus speed for mobile units.
    bool OnNativeTerrain;
    // new_turn removes the temporary defense bonus.
    int DefendBonus;
    int m_faerieDragonSpell;
    // Magic Mirror redirection chance in percent.
    long backlash_chance;

    army();
    void Init(int armyId, int newNumTroops, const hero* owner, int side,
              int inIndex, int iGridIndex, int iOrigPos);
    void initialize(TCreatureType type, long number, const hero* owner,
                    long new_group, long new_index, long new_grid_index);
    void InitClean();
    void LoadResources();
    void ResetRound();
    void EndWalk();
    void Walk(int direction, bool end_walk, bool initial_walk);
    bool WalkTo(int destIndex, bool restore_facing);
    int Fly(int destIndex);
    int FlyTo(int destIndex, bool restore_facing);
    int Teleport(int destIndex);
    int TeleportTo(int destIndex, bool restore_facing);
    long adjust_damage(army* enemy, long base_damage, bool bIsShot,
                       bool simulated, long distance,
                       long* fire_damage) const;
    void adjust_hitpoints();
    bool attack_hex(int hex, bool restore_facing);

private:
    bool do_attack(army* armyToAttack, int direction);

public:
    void do_attack(int direction);

    void do_multi_head_attack(unsigned attackMask, int* damage, int* killed,
                              long* fire_damage, const army* primary);

private:
    // One volley.
    void range_attack(army* armyToAttack);

public:
    void range_attack();
    void openingShot(army* target);
    void AttackWall(int iTargetGridIndex);
    void Turn(bool play_animation);
    bool NeedToTurn(int direction) const;
    bool can_cast_resurrect(long hex) const;
    bool can_cast_resurrect() const;
    bool can_cast_spell(long hex) const;
    bool can_retaliate(const army& attacker) const;
    bool can_shoot(const army* excluded) const;
    void cast_caliph_spell(long hex);
    void cast_resurrect(long hex);
    void cast_demonic_resurrect(long hex);

private:
    void cast_dragon_spell(long hex);

public:
    bool check_special_attack(army* target);
    void cast_spell(long hex);
    ~army();
    void set_dragon_spell();
    bool cast_enchanter_spell();
    bool check_obstacle_attacks(bool is_walking);
    void clear_AI_values();
    void consider_attack(const army* enemy, long value,
                         long attack_distance);
    bool enemy_is_adjacent(const army* excluded) const;
    unsigned GetAttackMask(int currIndex, int criteria,
                           int iLiteralTargetIndex) const;
    long get_adjusted_attack(const army* enemy,
                             bool ranged_attack) const;
    long get_adjusted_defense(const army* enemy,
                              bool frenzy_included) const;
    long get_AI_expected_damage() const;
    const army* get_AI_target() const;
    long get_AI_target_value() const;
    long get_AI_target_time(long speed) const;
    long get_AI_target_time() const;
    long get_AI_possible_targets() const;
    long get_attack_modifier(const army* enemy,
                             bool ranged_attack) const;
    long get_average_damage(const army& enemy, bool ranged_attack,
                            long amount, bool limit_damage,
                            long distance) const;
    double get_average_damage() const;
    long getEstimatedDamage(const army* target, long amount,
                              bool ranged, long distance) const;
    void get_berserk_targets(army_array& armies) const;
    int get_owning_side() const;
    int get_controlling_side() const;
    SpellID get_dragon_spell() const { return SpellID(m_faerieDragonSpell); }
    hero* get_owner() const;
    hero* get_controller() const;
    inline double get_defense_damage_modifier(
        bool ranged_attack) const;
    long get_defense_modifier() const;
    long get_clockwise(long direction) const;
    long get_counter_clockwise(long direction) const;
    float get_fire_shield_strength() const;
    long get_loss_combat_value(long lowest_attack, long lowest_defense,
                               bool ranged, long damage,
                               bool kills_only) const;
    long get_resurrection_size(const army* target) const;
    int get_second_grid_index() const;
    long get_total_combat_value(long lowest_attack,
                                long lowest_defense) const;
    long get_total_hit_points(bool simulated) const;
    double get_unit_combat_value(long lowest_attack, long lowest_defense,
                                 bool ranged,
                                 const army* excluded) const;
    long get_valid_caliph_spells(const army* target) const;
    int GetBestDirection(int currIndex, int destIndex, int currMask);
    bool is_adjacent(const army& other_army) const;
    bool is_adjacent(int arg) const;
    bool is_enemy(const army* arg) const;
    bool is_in_aura() const;
    bool move_to(int hex, bool restore_facing);
    void new_turn();
    void set_AI_expected_damage(long arg);
    int FindPath(int fpTargetCellIndex, int maxMoves,
                 bool bMoveUnlimited,
                 bool bLiteralTarget);
    void set_retaliation_count();
    int ValidAttack(int currIndex, int direction, int criteria,
                    int iLiteralIndex, int* testCellIndex) const;
    void ResetPath();
    bool ValidPath(int destIndex, bool bLiteralTest);
    bool ValidFlight(int destIndex, bool bLiteralTest) const;
    int ValidRange(int destIndex);
    long DamageEnemy(army* enemy, int* iDamage, int* iKilled,
                     bool bIsShot, bool indirect = false);
    int Damage(int damage);
    int ComputeBaseDamage(bool simulate_only) const;
    int ComputeAttackerDamageBonuses(int base_damage,
                                     bool is_shooting,
                                     army* defender,
                                     bool simulate_only,
                                     long distance) const;
    int ComputeDefenderDamageBonuses(int base_damage) const;
    double ComputeAttackerDamageReduction(const army* defender,
                                          bool is_shooting) const;
    double ComputeDefenderDamageReduction(
        bool is_shooting) const;
    int computeAttackerBonus(int baseDamage, bool isShooting,
                               army* defender, bool announce,
                               long distance) const;
    void CancelSpellType(int iSpellType);
    void DecrementSpellRounds();
    void GoBerserk();
    void Cure(int level, int iSpellPower, const hero* casting_hero);
    int CanFit(int destIndex, int bAllowShifting,
               int* iNewDestIndex) const;
    void DrawToBuffer(int x, int y, int bNumBoxOnly);
    enum { PLAY_TO_END = -1 };
    void PlayAnimation(int sequence, int nframes, int start_frame);
    void SetupAnimation();
    unsigned long Strength();
    bool IsActive() const;
    void CheckLuck();
    void SetSpellInfluence(int spell, int power, TSkillMastery mastery,
                           const hero* casting_hero);
    void CancelIndividualSpell(int spell);
    void CancelAllSpells();
    int BottomY() const;
    int MidY() const;
    int TopY() const;
    int LeftX() const;
    int RightX() const;
    int FrontX() const;
    int MidX() const;
    bool Is(unsigned attribute) const;
    bool is_in_area_highlight() const;
    int OffsetToFront(int direction = COMBAT_DIRECTION_NONE) const;
    void ProcessDeath(int bFadeElementals);
    int OtherArmyAdjacent(int OAgroup, int OAindex);
    int GetAdjacentCellIndex(int currIndex, int direction) const;
    long get_adjacent_hex(long hex, long direction) const;
    long get_adjacent_hex(long direction) const;
    long get_attack_direction(long our_hex, const army* enemy,
                              long enemy_hex) const;
    long get_attack_direction(long our_hex, const army* enemy) const;
    long get_attack_direction(const army* enemy) const;
    long get_multi_head_directions(long our_hex, const army* enemy,
                                   long enemy_hex) const;
    long get_spell_time(SpellID spell) const;
    TSkillMastery get_spell_level(SpellID spell) const;
    bool set_inside_area_effect(bool arg);
    void play_sample(TSampleID id);
    void stop_sample(TSampleID id);
    void WaitSample(TSampleID which);
    void add_aura();
    void remove_aura();
    void remove_binding();
    bool cannot_attack() const;
    inline const char* GetName() const;
    inline const char* GetName(int count) const;
    bool IsIncapacitated() const;
    // NextArmy checks this before testing for incapacitation.
    bool was_reset_this_round() const { return reset_this_round; }
    void SetLuck(const hero* ownerHero, const armyGroup* ownerGroup,
                 const town* ownerTown, const hero* otherHero,
                 const armyGroup* otherGroup, TSpecialTerrainType magicTerrain);
    int GetLuck(bool apply_limits) const;
    void SetMorale(const hero* ownerHero, const armyGroup* ownerGroup,
                   const town* ownerTown, const hero* otherHero,
                   const armyGroup* otherGroup, TSpecialTerrainType magicTerrain,
                   bool hasAngelicAlliance);
    int GetMorale(bool apply_limits) const;
    void adjustBattleMorale(int by) { iMorale+=by; }
    int GetSpeed() const;

    long get_backlash_chance() const;

private:
    void attack_wall(TWallTargetId wall, long levelsDestroyed);
    void attack_wall(TWallTargetId wall,
                     const type_ballistics_traits& ballistics);

    void animate_missile(army* armyToAttack);
    void do_fire_shield(long damage);
    void do_post_attack(army* target, int iDamage, int iKilled,
                        int total_life);
    void DoHydraAttack(int direction);
    bool find_flyer_attack_cell(int start, int target) const;
    bool find_flyer_attack_cell(int target) const;
    bool LeavesNoBody() const;
    bool simple_move(int hex, bool restore_facing);
    double ComputeKarma() const;

    int iMorale;
    int iLuck;
    bool reset_this_round;
    bool is_area_effect_target;
    army_array bound_armies;
    army_array binders;
    army_array aura_clients;
    army_array aura_sources;
    // The AI converts the target distance to turns using the stack's speed.
    long AI_expected_damage;
    const army* AI_target;
    long AI_target_value;
    long AI_target_distance;
    long AI_possible_targets;
};

inline bool army::can_cast_resurrect() const
    {
        return (armyType == eCreatureArchangel
                || armyType == eCreatureSupremeArchangel
                || armyType == eCreaturePitFoe)
               && sMonInfo.m_numSpells > 0;
    }

inline int army::GetMorale(bool apply_limits) const
    {
        return apply_limits
            ? limit(-MORALE_LUCK_LIMIT, iMorale, MORALE_LUCK_LIMIT) : iMorale;
    }

inline int army::GetLuck(bool apply_limits) const
    {
        return apply_limits
            ? limit(-MORALE_LUCK_LIMIT, iLuck, MORALE_LUCK_LIMIT) : iLuck;
    }

// Without a direction, the second hex follows the current facing.
inline int army::OffsetToFront(int direction) const
    {
        if (direction >= COMBAT_DIRECTION_NORTHEAST
                && direction <= COMBAT_DIRECTION_SOUTHEAST)
            return 1;
        if (direction >= COMBAT_DIRECTION_SOUTHWEST
                && direction <= COMBAT_DIRECTION_NORTHWEST)
            return -1;
        return facing ? 1 : -1;
    }

// Finding targets preserves the expected damage from earlier calculations.
inline void army::clear_AI_values()
    {
        AI_target = NULL;
        AI_target_value = 0;
        AI_possible_targets = 0;
        AI_target_distance = 0;
    }

inline bool army::NeedToTurn(int direction) const
    {
        return direction < COMBAT_DIRECTION_COUNT
            && (facing == FACING_LEFT) != (direction >= COMBAT_DIRECTION_SOUTHWEST);
    }

    // Any requested attribute suffices, including a combined trait mask.
inline bool army::Is(unsigned attribute) const
    {
        return (sMonInfo.attributes & attribute) != 0;
    }

inline long army::get_AI_expected_damage() const
    {
        return AI_expected_damage;
    }

inline const army* army::get_AI_target() const
    {
        return AI_target;
    }

inline long army::get_AI_target_value() const
    {
        return AI_target_value;
    }

inline long army::get_AI_target_time() const
    {
        return get_AI_target_time(GetSpeed());
    }

inline long army::get_AI_possible_targets() const
    {
        return AI_possible_targets;
    }

inline int army::get_owning_side() const
    {
        return group;
    }

inline int army::get_controlling_side() const
    {
        if (spellInfluence[eSpellHypnotize])
            return 1 - get_owning_side();
        return get_owning_side();
    }

inline const char* army::GetName() const
    {
        return GetArmyName(armyType, numTroops);
    }

inline const char* army::GetName(int count) const
    {
        return GetArmyName(armyType, count);
    }

// External readers use the getter.
inline long army::get_spell_time(SpellID spell) const
    {
        return spellInfluence[spell];
    }

inline TSkillMastery army::get_spell_level(SpellID spell) const
    {
        return spell_level[spell];
    }

inline bool army::IsActive() const
    {
        return armyType >= 0 && numTroops > 0;
    }

inline bool army::is_in_aura() const
    {
        return aura_sources.size() > 0;
    }

inline bool army::IsIncapacitated() const
    {
        return spellInfluence[eSpellBlind] || spellInfluence[eSpellStoneGaze]
               || spellInfluence[eSpellParalyze];
    }

inline bool army::can_retaliate(const army& attacker) const
    {
        return !attacker.Is(creatureFreeAttack) && !spellInfluence[eSpellStoneGaze]
               && retaliationCount > 0;
    }

// Windows checks the First Aid Tent and Ammo Cart here.
inline bool army::cannot_attack() const
    {
        return IsIncapacitated() || Is(creatureDead)
               || armyType == eCreatureFirstAidTent
               || armyType == eCreatureAmmoCart;
    }

inline long army::get_adjacent_hex(long direction) const
    {
        return get_adjacent_hex(gridIndex, direction);
    }

inline long army::get_attack_direction(const army* enemy) const
    {
        return get_attack_direction(gridIndex, enemy);
    }

inline bool army::LeavesNoBody() const
    {
        return Is(creatureSummoned | creatureSacrificed);
    }

inline bool army::is_in_area_highlight() const
    {
        return is_area_effect_target;
    }
// In clockwise order the extra positions of a wide stack fall between
// the six regular directions (0, 1, 2, 7, 3, 4, 5, 6). These tables map
// between a direction and its position in that ring.
extern long g_wideDirectionRingIndex[COMBAT_DIRECTION_WIDE_COUNT];
extern long g_wideDirectionRingOrder[COMBAT_DIRECTION_WIDE_COUNT];

// During a walk the redraw needs both the old and new cells. The second
// cell is -1 for a creature that occupies just one hex.
extern int giWalkingFrom;
extern int giWalkingFrom2;
extern int giWalkingTo;
extern int giWalkingTo2;
extern int giWalkingYMod;

bool is_valid_caliph_spell(SpellID spell, const army* target);

#endif
