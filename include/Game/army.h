#ifndef HOMM3_ARMY_H
#define HOMM3_ARMY_H

#include "fixed_ints.h"
#include "includes.h"

#include <deque>
#include <vector>

#include "armygrp.h"
#include "creaturetype.h"
#include "era_strikes.h"
#include "herospec.h"
#include "monframeinfo.h"
#include "path.h"

class hero;
class armyGroup;
class town;
class sample;
class CSprite;

// Attackers start facing right and defenders start facing left.
enum EFacing {
    FACING_LEFT = 0x0,
    FACING_RIGHT = 0x1
};

inline EFacing initial_combat_facing(ECombatSide side)
{
    return side == COMBAT_ATTACKER ? FACING_RIGHT : FACING_LEFT;
}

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
const i32 ARCHANGEL_RESURRECTION_HP = 100;
const i32 PIT_LORD_RESURRECTION_HP = 50;
const i32 FAERIE_DRAGON_SPELL_POWER = 5;

// Master Genies, Ogre Mages and upgraded elementals cast at fixed power.
// The AI uses this as the duration when valuing their enchantments.
const i32 CREATURE_ENCHANTMENT_POWER = 6;

// Familiars return a fifth of the opposing hero's spell cost.
const i32 FAMILIAR_MANA_DIVISOR = 5;

#if HOMM3_FIX_BUGS
// The limit of get_total_hit_points. The computer adds the damage it
// already expects to that of the next blow, and each can be this large.
const i32 MAX_TOTAL_HIT_POINTS = 0x3fffffff;
#endif

const i32 MAX_BALLISTICS_DAMAGE = 2;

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
    i8 iShowAttackFrameType;
    i8 iNextFrameType;
    i8 iRemainingFramesToPlay;
    // Walk changes draw order as the stack crosses into a different row.
    i32 iDrawPriority;
    bool bShowTroopCount;
    // Siege pairs -1 with an aim code. Melee can clear only the side, leaving the slot.
    i32 groupToAttack;
    i32 indexToAttack;
    i32 attackLimit;
    // Destination accepted by ValidPath.
    i32 targetCellIndex;
    bool bShowPowEffect;
    i32 iMirrorSourceIndex;
    i32 iMirrorDestIndex;
    i32 iRoundsLeftBeforeVanish;
    bool IsMoving;
    // Hide the stack for one frame to capture the background.
    bool LetsPretendImNotHere;
    enum TCreatureType armyType;
    i32 gridIndex;
    i32 currFrameType;
    i32 currFrameIndex;
    EFacing facing;
    ECombatDirection walkDirection;
    i32 numTroops;
    // Damage can leave the old count on screen until the effect finishes.
    enum { NO_TROOP_COUNT_OVERRIDE = -1 };
    i32 numTroopsToShowOverride;
    i32 numTroopsBattleResurrected;
    // Damage already taken by the top creature in the stack.
    i32 residualDamage;
    // Original army-group slot, restored by combatManager::UpdateArmyGroup
    // when it writes surviving stacks back after combat.
    i32 origPos;
    // Experience depends on losses relative to this starting count.
    i32 origNumTroops;
    i32 origSpeed;
    i32 origWalkCycleTime;
    i32 origHitPoints;
    // Multi-head attacks spend the luck roll on the first hit.
    i32 iLuckStatus;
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
    ECombatSide group;
    i32 index;

    u32 iLastFidgetTime;
    // Mirror Image slides the clone from the original's hex into its own.
    i32 ySpecialMod;
    i32 xSpecialMod;
    // A stack that has returned to its waiting pose stops advancing.
    i32 bPowSequenceComplete;
    i8* yModify;
    SMonFrameInfo sMonFrameInfo;
    t_resource_ptr<CSprite> stdIcon;
    t_resource_ptr<CSprite> missileIcon;
    i32 image_height;
    t_resource_ptr<sample> armySample[MAX_SAMPLES];
    // Larger values act sooner in the AI's predicted move order.
    i32 expected_move_order;
    // Each spell has a duration and a mastery level.
    i32 numSpellInfluences;
    i32 spellInfluence[kNumSpellsAndCreatureEffects];
    typedef std::deque<SpellID> TSpellQueue;
    TSkillMastery spell_level[kNumSpellsAndCreatureEffects];
    TSpellQueue SpellInfluenceQueue;
    float PaletteEffect;
    i32 retaliationCount;
    // Bless adds to maximum damage and Curse subtracts from minimum damage.
    i32 blessFactor;
    i32 curseFactor;
    // Anti-Magic blocks spells below this level.
    i32 antiMagicSpellLevel;
    i32 bloodlustBonus;
    i32 precisionBonus;
    i32 weaknessPenalty;
    i32 toughskinBonus;
    i32 disruptiverayPenalty;
    i32 prayerBonus;
    i32 mirthBonus;
    i32 sorrowPenalty;
    i32 fortuneBonus;
    i32 misfortunePenalty;
    i32 slayerLevel;
    // Jousting uses the distance traveled. Counterstrike increases the
    // number of retaliations allowed per round.
    i32 joustBonus;
    i32 counterstrokeBonus;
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
    i32 tailwindBonus;
    i32 diseaseDefensePenalty;
    i32 diseaseAttackPenalty;
    // Native terrain grants attack and defense, plus speed for mobile units.
    bool OnNativeTerrain;
    // new_turn removes the temporary defense bonus.
    i32 DefendBonus;
    i32 m_faerieDragonSpell;
    // Magic Mirror redirection chance in percent.
    i32 backlash_chance;

    army();
    void Init(TCreatureType armyId, i32 newNumTroops, const hero* owner, ECombatSide side,
              i32 inIndex, i32 iGridIndex, i32 iOrigPos,
              const TCreatureTypeTraits* traits = NULL, bool keepSpawn = false);
    void initialize(TCreatureType type, i32 number, const hero* owner,
                    ECombatSide new_group, i32 new_index, i32 new_grid_index,
                    const TCreatureTypeTraits* traits = NULL);
    void InitClean();
    void LoadResources();
    void ResetRound();
    void EndWalk();
    void Walk(ECombatDirection direction, bool end_walk, bool initial_walk);
    bool WalkTo(i32 destIndex, bool restore_facing);
    i32 Fly(i32 destIndex);
    i32 FlyTo(i32 destIndex, bool restore_facing);
    i32 Teleport(i32 destIndex);
    i32 TeleportTo(i32 destIndex, bool restore_facing);
    i32 adjust_damage(army* enemy, i32 base_damage, bool bIsShot,
                      bool simulated, i32 distance,
                      i32* fire_damage) const;
    void adjust_hitpoints();
    bool attack_hex(i32 hex, bool restore_facing);

private:
    bool do_attack(army* armyToAttack, ECombatDirection direction,
                   Era::StrikeRole role = Era::StrikeOrdinary, i32 ordinal = 1);

public:
    void do_attack(ECombatDirection direction);
    void changeForm(TCreatureType form, i32 count);

    void do_multi_head_attack(u32 attackMask, i32* damage, i32* killed,
                              i32* fire_damage, const army* primary,
                              i32* landedBase = NULL);

private:
    // One volley.
    void range_attack(army* armyToAttack, Era::StrikeRole role = Era::StrikeOrdinary, i32 ordinal = 1);

public:
    void range_attack();
    void openingShot(army* target);
    // One more shot or blow of the ERA rules, without an order.
    void shootAt(army* target);
    void followUp(army* target);
    void AttackWall(i32 iTargetGridIndex);
    void Turn(bool play_animation);
    bool NeedToTurn(ECombatDirection direction) const;
    bool can_cast_resurrect(i32 hex) const;
    bool can_cast_resurrect() const;
    i32 resurrection_power() const;
    bool can_cast_spell(i32 hex) const;
    bool can_retaliate(const army& attacker) const;
    bool can_shoot(const army* excluded) const;
    void cast_caliph_spell(i32 hex);
    void cast_resurrect(i32 hex);
    void cast_demonic_resurrect(i32 hex);

private:
    void cast_dragon_spell(i32 hex);

public:
    bool check_special_attack(army* target);
    void cast_spell(i32 hex);
    ~army();
    void set_dragon_spell();
    bool cast_enchanter_spell();
    bool check_obstacle_attacks(bool is_walking);
    void clear_AI_values();
    void consider_attack(const army* enemy, i32 value,
                         i32 attack_distance);
    bool enemy_is_adjacent(const army* excluded) const;
    i32 attack_direction_count() const
    {
        return Is(creatureDoubleWide) ? COMBAT_DIRECTION_WIDE_COUNT : COMBAT_DIRECTION_COUNT;
    }

    u32 GetAttackMask(i32 currIndex, EAttackCriteria criteria,
                      i32 iLiteralTargetIndex) const;
    i32 get_adjusted_attack(const army* enemy,
                            bool ranged_attack) const;
    i32 get_adjusted_defense(const army* enemy,
                             bool frenzy_included) const;
    i32 get_AI_expected_damage() const;
    const army* get_AI_target() const;
    i32 get_AI_target_value() const;
    i32 get_AI_target_time(i32 speed) const;
    i32 get_AI_target_time() const;
    i32 get_AI_possible_targets() const;
    i32 get_attack_modifier(const army* enemy,
                            bool ranged_attack) const;
    i32 get_average_damage(const army& enemy, bool ranged_attack,
                           i32 amount, bool limit_damage,
                           i32 distance) const;
    double get_average_damage() const;
    i32 getEstimatedDamage(const army* target, i32 amount,
                              bool ranged, i32 distance) const;
    void get_berserk_targets(army_array& armies) const;
    ECombatSide get_owning_side() const;
    ECombatSide get_controlling_side() const;
    SpellID get_dragon_spell() const { return SpellID(m_faerieDragonSpell); }
    struct SpellStrength {
        TSkillMastery mastery;
        i32 minimum;
        i32 maximum;
    };
    SpellStrength get_creature_spell_strength() const;
    hero* get_owner() const;
    hero* get_controller() const;
    inline double get_defense_damage_modifier(
        bool ranged_attack) const;
    i32 get_defense_modifier() const;
    ECombatDirection get_clockwise(ECombatDirection direction) const;
    ECombatDirection get_counter_clockwise(ECombatDirection direction) const;
    float get_fire_shield_strength() const;
    i32 get_loss_combat_value(i32 lowest_attack, i32 lowest_defense,
                              bool ranged, i32 damage,
                              bool kills_only) const;
    i32 get_resurrection_size(const army* target) const;
    i32 get_second_grid_index() const;
    i32 get_total_combat_value(i32 lowest_attack,
                               i32 lowest_defense) const;
    i32 get_total_hit_points(bool simulated) const;
    double get_unit_combat_value(i32 lowest_attack, i32 lowest_defense,
                                 bool ranged,
                                 const army* excluded) const;
    i32 get_valid_caliph_spells(const army* target) const;
    ECombatDirection GetBestDirection(i32 currIndex, i32 destIndex, i32 currMask);
    bool is_adjacent(const army& other_army) const;
    bool is_adjacent(i32 arg) const;
    bool is_enemy(const army* arg) const;
    bool is_in_aura() const;
    bool move_to(i32 hex, bool restore_facing);
    void new_turn();
    void set_AI_expected_damage(i32 arg);
    i32 FindPath(i32 fpTargetCellIndex, i32 maxMoves,
                 bool bMoveUnlimited,
                 bool bLiteralTarget);
    void set_retaliation_count();
    i32 ValidAttack(i32 currIndex, ECombatDirection direction, EAttackCriteria criteria,
                    i32 iLiteralIndex, i32* testCellIndex) const;
    void ResetPath();
    bool ValidPath(i32 destIndex, bool bLiteralTest);
    bool ValidFlight(i32 destIndex, bool bLiteralTest) const;
    i32 ValidRange(i32 destIndex);
    i32 DamageEnemy(army* enemy, i32* iDamage, i32* iKilled,
                    bool bIsShot, bool indirect = false,
                    i32* landedBase = NULL, i32 base = 0);
    i32 Damage(i32 damage);
    i32 ComputeBaseDamage(bool simulate_only) const;
    i32 ComputeAttackerDamageBonuses(i32 base_damage,
                                     bool is_shooting,
                                     army* defender,
                                     bool simulate_only,
                                     i32 distance) const;
    i32 ComputeDefenderDamageBonuses(i32 base_damage) const;
    double ComputeAttackerDamageReduction(const army* defender,
                                          bool is_shooting) const;
    double ComputeDefenderDamageReduction(
        bool is_shooting) const;
    i32 computeAttackerBonus(i32 baseDamage, bool isShooting,
                               army* defender, bool announce,
                               i32 distance) const;
    void CancelSpellType(i32 iSpellType);
    void DecrementSpellRounds();
    void GoBerserk();
    void Cure(i32 level, i32 iSpellPower, const hero* casting_hero);
    i32 CanFit(i32 destIndex, i32 bAllowShifting,
               i32* iNewDestIndex) const;
    void DrawToBuffer(i32 x, i32 y, i32 bNumBoxOnly);
    enum { PLAY_TO_END = -1 };
    void PlayAnimation(i32 sequence, i32 nframes, i32 start_frame);
    void IncludeExtent();
    void DescribePicture(i32* state, i32 size) const;
    void SetupAnimation();
    u32 Strength();
    bool IsActive() const;
    void CheckLuck();
    void SetSpellInfluence(i32 spell, i32 power, TSkillMastery mastery,
                           const hero* casting_hero);
    void CancelIndividualSpell(i32 spell);
    void CancelAllSpells();
    i32 BottomY() const;
    i32 MidY() const;
    i32 TopY() const;
    i32 LeftX() const;
    i32 RightX() const;
    i32 FrontX() const;
    i32 MidX() const;
    bool Is(u32 attribute) const;
    bool is_in_area_highlight() const;
    // BattleQueue uses the same outline without starting a spell's fidget
    // animation. Castle towers need no creature sprite for this.
    void set_queue_outline(bool show) { is_area_effect_target = show; }
    i32 OffsetToFront(ECombatDirection direction = COMBAT_DIRECTION_NONE) const;
    void ProcessDeath(i32 bFadeElementals);
    i32 OtherArmyAdjacent(i32 OAgroup, i32 OAindex);
    i32 GetAdjacentCellIndex(i32 currIndex, ECombatDirection direction) const;
    i32 get_adjacent_hex(i32 hex, ECombatDirection direction) const;
    i32 get_adjacent_hex(ECombatDirection direction) const;
    ECombatDirection get_attack_direction(i32 our_hex, const army* enemy,
                              i32 enemy_hex) const;
    ECombatDirection get_attack_direction(i32 our_hex, const army* enemy) const;
    ECombatDirection get_attack_direction(const army* enemy) const;
    i32 get_multi_head_directions(i32 our_hex, const army* enemy,
                                  i32 enemy_hex) const;
    i32 get_spell_time(SpellID spell) const;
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
    inline const char* GetName(i32 count) const;
    bool IsIncapacitated() const;
    // NextArmy checks this before testing for incapacitation.
    bool was_reset_this_round() const { return reset_this_round; }
    // Reads the luck of the next attack and leaves none for the usual roll.
    void SetLuck(const hero* ownerHero, const armyGroup* ownerGroup,
                 const town* ownerTown, const hero* otherHero,
                 const armyGroup* otherGroup, TSpecialTerrainType magicTerrain);
    i32 GetLuck(bool apply_limits) const;
    void SetMorale(const hero* ownerHero, const armyGroup* ownerGroup,
                   const town* ownerTown, const hero* otherHero,
                   const armyGroup* otherGroup, TSpecialTerrainType magicTerrain,
                   bool hasAngelicAlliance);
    i32 GetMorale(bool apply_limits) const;
    void adjustBattleMorale(i32 by) { iMorale+=by; }
    void setBattleLuck(i32 luck) { iLuck=luck; }
    i32 GetSpeed() const;
    // The same questions for a round that has not started yet, rounds
    // after this one, as the spells on the stack run out at each new
    // round: its speed, whether it is blind, paralysed or turned to stone,
    // and whether it is still on the field (a clone vanishes).
    i32 GetSpeedInRound(i32 roundsAhead) const;
    bool IsIncapacitatedInRound(i32 roundsAhead) const;
    bool IsPresentInRound(i32 roundsAhead) const;

    i32 get_backlash_chance() const;

private:
    void attack_wall(TWallTargetId wall, i32 levelsDestroyed);
    void attack_wall(TWallTargetId wall,
                     const type_ballistics_traits& ballistics);

    void animate_missile(army* armyToAttack);
    void do_fire_shield(i32 damage);
    void stare(army* target, i32 stares);
    void do_post_attack(army* target, i32 iDamage, i32 iKilled,
                        i32 total_life, bool special);
    void DoHydraAttack(i32 direction);
    bool find_flyer_attack_cell(i32 start, i32 target) const;
    bool find_flyer_attack_cell(i32 target) const;
    bool LeavesNoBody() const;
    bool simple_move(i32 hex, bool restore_facing);
    double ComputeKarma() const;

    i32 iMorale;
    i32 iLuck;
    bool reset_this_round;
    bool is_area_effect_target;
    army_array bound_armies;
    army_array binders;
    army_array aura_clients;
    army_array aura_sources;
    // The AI converts the target distance to turns using the stack's speed.
    i32 AI_expected_damage;
    const army* AI_target;
    i32 AI_target_value;
    i32 AI_target_distance;
    i32 AI_possible_targets;
};

inline bool army::can_cast_resurrect() const
    {
        return (resurrection_power() > 0 || armyType == eCreaturePitFoe)
               && sMonInfo.m_numSpells > 0;
    }

inline i32 army::GetMorale(bool apply_limits) const
    {
        return apply_limits
            ? limit(-MORALE_LUCK_LIMIT, iMorale, MORALE_LUCK_LIMIT) : iMorale;
    }

inline i32 army::GetLuck(bool apply_limits) const
    {
        return apply_limits
            ? limit(-MORALE_LUCK_LIMIT, iLuck, MORALE_LUCK_LIMIT) : iLuck;
    }

// Without a direction, the second hex follows the current facing.
inline i32 army::OffsetToFront(ECombatDirection direction) const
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

inline bool army::NeedToTurn(ECombatDirection direction) const
    {
        return direction < COMBAT_DIRECTION_COUNT
            && (facing == FACING_LEFT) != (direction >= COMBAT_DIRECTION_SOUTHWEST);
    }

    // Any requested attribute suffices, including a combined trait mask.
inline bool army::Is(u32 attribute) const
    {
        return (sMonInfo.attributes & attribute) != 0;
    }

inline i32 army::get_AI_expected_damage() const
    {
        return AI_expected_damage;
    }

inline const army* army::get_AI_target() const
    {
        return AI_target;
    }

inline i32 army::get_AI_target_value() const
    {
        return AI_target_value;
    }

inline i32 army::get_AI_target_time() const
    {
        return get_AI_target_time(GetSpeed());
    }

inline i32 army::get_AI_possible_targets() const
    {
        return AI_possible_targets;
    }

inline ECombatSide army::get_owning_side() const
    {
        return group;
    }

inline ECombatSide army::get_controlling_side() const
    {
        if (spellInfluence[eSpellHypnotize])
            return opposite_combat_side(get_owning_side());
        return get_owning_side();
    }

inline const char* army::GetName() const
    {
        return GetName(numTroops);
    }

inline const char* army::GetName(i32 count) const
    {
        // A rule can rename a stack for the battle. The table still has the
        // name of the creature then.
        const char* name = count == 1 ? sMonInfo.m_name : sMonInfo.m_plural_name;
        return name ? name : GetArmyName(armyType, count);
    }

// External readers use the getter.
inline i32 army::get_spell_time(SpellID spell) const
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

inline i32 army::get_adjacent_hex(ECombatDirection direction) const
    {
        return get_adjacent_hex(gridIndex, direction);
    }

inline ECombatDirection army::get_attack_direction(const army* enemy) const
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
extern i32 g_wideDirectionRingIndex[COMBAT_DIRECTION_WIDE_COUNT];
extern ECombatDirection g_wideDirectionRingOrder[COMBAT_DIRECTION_WIDE_COUNT];

// During a walk the redraw needs both the old and new cells. The second
// cell is -1 for a creature that occupies just one hex.
extern i32 giWalkingFrom;
extern i32 giWalkingFrom2;
extern i32 giWalkingTo;
extern i32 giWalkingTo2;
extern i32 giWalkingYMod;

bool is_valid_caliph_spell(SpellID spell, const army* target);

#endif
