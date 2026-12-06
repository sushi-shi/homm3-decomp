#ifndef HOMM3_ARMY_H
#define HOMM3_ARMY_H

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

// Combat-grid directions as path.cpp's walkers consume them: 0..5 are the
// six hex neighbours (combatManager::adjacentCells columns); 6/7 are the
// two WIDE-CREATURE extra attack slots appended after them, remapped to a
// real neighbour of the far hex by `facing` before the table lookup.
enum ECombatDirection {
    COMBAT_DIRECTION_NORTHEAST = 0x0,
    COMBAT_DIRECTION_EAST = 0x1,
    COMBAT_DIRECTION_SOUTHEAST = 0x2,
    COMBAT_DIRECTION_SOUTHWEST = 0x3,
    COMBAT_DIRECTION_WEST = 0x4,
    COMBAT_DIRECTION_NORTHWEST = 0x5,
    COMBAT_DIRECTION_COUNT = 0x6,
    COMBAT_DIRECTION_WIDE_UPPER = 0x6,
    COMBAT_DIRECTION_WIDE_LOWER = 0x7
};

// The way a stack is turned. army::initialize sets it at 1 - side, so the
// attacker (side 0) faces right and the defender left; army::Turn plays
// cs_turn_lf/cs_turn_fr going from 0 to 1, and Attack, fly and path turn a
// stack whose target lies on the other side. ValidAttack dispatches on it
// with a real `switch`.
enum EFacing {
    FACING_LEFT = 0x0,
    FACING_RIGHT = 0x1
};

// ValidAttack's target-filter modes: TARGET accepts only the cell of
// this army's chosen target (groupToAttack/indexToAttack), ENEMY a
// hostile army, OCCUPIED any army.
enum EAttackCriteria {
    ATTACK_CRITERIA_TARGET = 0x0,
    ATTACK_CRITERIA_ENEMY = 0x1,
    ATTACK_CRITERIA_OCCUPIED = 0x2
};

// The eight rows of combatManager::wallTargets. GetTargetWallIndex returns
// const_no_wall_target for a hex no row targets.

// DECLARED HERE RATHER THAN IN cmbtmgr.h, WHICH IS WHERE IT READS: that
// header INCLUDES this one, so a domain army's own members take by value
// - attack_wall's `wall` - cannot be named there and seen here.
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

// One row of the ballistics table the catapult fires by, indexed by the
// attacker's Ballistics mastery. Every read is a movsx, so every field
// is a SIGNED char.

// The first four are per-target hit chances out of 100, and attack_wall's own
// switch is what maps them.

struct type_ballistics_traits {
    char chance_to_hit_main_building;
    char chance_to_hit_tower;
    char chance_to_hit_drawbridge;
    char chance_to_hit_wall;
    // Shots per bombardment: AttackWall reads it as the trip count of
    // the loop that calls attack_wall.
    char shots;
    // The cumulative rolls that decide how many levels one hit takes
    // off: attack_wall subtracts [0] and then [1] from a single
    // Random(1, 100) and stops at the first non-positive remainder, so
    // the answer is 0, 1 or 2.
    char chance_to_inflict_damage[3];
};

// The four rows themselves - one per Ballistics mastery - reached through the
// cell, which is a REFERENCE TO AN ARRAY OF FOUR and not a pointer. army.cpp
// is the only located reader.
extern const type_ballistics_traits (&const_ballistics_traits)[4];

// ResetHitByCreature clears the byte at army+0xf0 (manager+0x55bc).

// The ordinary army destructor owns member cleanup in army.cpp. A TU
// instantiating these handle constructors/destructors must see the complete
// resource types.
template<class T>
class TResourceHandle {
public:
    T* m_resource;

public:
    TResourceHandle() { m_resource = NULL; }
    TResourceHandle(const TResourceHandle& that)
    {
        m_resource = that.m_resource;
        if (m_resource)
            m_resource->AddRef();
    }
    ~TResourceHandle() { if (m_resource) m_resource->dispose(); }

    TResourceHandle& operator=(T* newResource)
    {
        if (m_resource)
            m_resource->dispose();
        m_resource = newResource;
        return *this;
    }
    operator T*() const { return m_resource; }
    T* operator->() const { return m_resource; }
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

    enum {
        OFFSET_X = 196,
        OFFSET_Y = 267
    };

    // PowEffect's first walk writes bShowRangeFrames from the current
    // sequence, picks iNextFrameType (-1 = nothing to play), loads
    // iRemainingFramesToPlay out of CSprite::GetNumFrames and raises
    // iDrawPriority to at least 5; its animation loop then drives all
    // five. CastSpell's shared post-cast walk independently writes
    // bShowAttackFrames and iDrawPriority.
    bool bShowAttackFrames;
    bool bShowRangeFrames;
    signed char iShowAttackFrameType;
    signed char iNextFrameType;
    signed char iRemainingFramesToPlay;
    int iDrawPriority;
    bool bShowTroopCount;
    // The stack this one is moving to attack, as a (side, slot) pair, -1
    // for none: ValidAttack compares the target hexcell's
    // armySide/armySlot against it and ValidFlight looks the enemy up
    // through it.
    int groupToAttack;
    int indexToAttack;
    // army's own constructor zeroes this slot as a DWORD in the same
    // store run that clears targetCellIndex, ySpecialMod and xSpecialMod.
    int attackLimit;
    // ValidPath stores the validated destination here on success, and the
    // fly, teleport and walk moves read it.
    int targetCellIndex;
    // ResetRound raises the first when the round's poison bites and
    // counts the second down, sending the stack to ProcessDeath the
    // moment it reaches zero.
    bool bShowPowEffect;
    int iMirrorSourceIndex;
    int iMirrorDestIndex;
    int iRoundsLeftBeforeVanish;
    bool IsMoving;
    // SetupAnimation raises it across the single
    // combatManager::DrawFrame that captures the clean background and
    // drops it again immediately after - "draw the field without me".
    bool LetsPretendImNotHere;
    enum TCreatureType armyType;
    // Occupied combat cell. ai_tactical's find_attack_hex feeds it
    // straight into check_adjacent_hexes as the enemy hex, and the
    // type_AI_spellcaster ctor walks armies by it.
    int gridIndex;
    int currFrameType;
    int currFrameIndex;
    // 0 = attacker-facing, 1 = defender-facing: selects the 6/7
    // special-direction remaps in GetAdjacentCellIndex.
    int facing;
    int walkDirection;
    // Stack size: set_melee_enemies feeds it to get_average_damage as
    // the attacking creature count.
    int numTroops;
    int numTroopsToShowOverride;
    int numTroopsBattleResurrected;
    // Damage already carried by the stack's top creature: the AI adds
    // its expected extra damage to it and compares against hitPoints to
    // decide whether a boost saves a creature.
    int residualDamage;
    int origPos;
    // The stack's size at the START of the combat, so that
    // origNumTroops - numTroops is the count this side destroyed:
    // CalculateGainedExperience multiplies exactly that difference by
    // the creature's table hitPoints to price the award.
    int origNumTroops;
    // Unmodified speed: get_speed_value adds the spell's increase to it
    // and re-times the stack against the result, while GetSpeed()
    // returns the modified value.
    int origSpeed;
    int origWalkCycleTime;
    // ResetRound recomputes hitPoints from it every round rather than
    // from the live word.
    int origHitPoints;
    // do_multi_head_attack clears it once per head it lands, between the
    // Damage call and the fire-shield test, so the luck roll is spent by
    // the first head and the rest of the sweep swings plain.
    int iLuckStatus;

    // An original class member: keep it declared in every TU.
    TCreatureTypeTraits sMonInfo;  // 116 B
    bool show_fire_shield;
    // Damage sets bSomeUnitsDamaged on every hit and bAllUnitsKilled when the
    // stack becomes empty.
    bool bSomeUnitsDamaged;
    bool bAllUnitsKilled;
    SpellID iPostPowSpellToCast;
    bool hitByCreature;
    int group;
    int index;

    unsigned long iLastFidgetTime;
    // - i.e. the clone slides out of the caster's hex into its own.
    int ySpecialMod;
    int xSpecialMod;
    // PowEffect clears it for every stack before the animation loop and
    // raises it the frame a stack falls back to cs_wait, which is what
    // stops that stack advancing for the rest of the sequence. An INT,
    // not the byte the name suggests: PowEffect both TESTS and STORES it
    // a dword wide.
    int bPowSequenceComplete;
    // range_attack clears it as its first statement and nothing located
    // reads it.
    signed char* yModify;
    // sMonFrameInfo.iMissileOffset, the three launch-point pairs for the
    // ranged poses ur/r/dr.
    SMonFrameInfo sMonFrameInfo;  // 84 B
    TResourceHandle<CSprite> stdIcon;
    TResourceHandle<CSprite> missileIcon;
    int image_height;
    TResourceHandle<sample> armySample[MAX_SAMPLES];
    // Ordering key the AI compares BETWEEN stacks: should_attack_now
    // refuses to cast now when any other still-able stack on our side
    // outranks the target's own value here. Name pending a writer.
    long expected_move_order;

    // The two spell rows and their queue are original aggregate members.
    // They stay source-visible in every TU; replacing them with padding in
    // selected consumers changed the class declaration stream seen by C1.
    int numSpellInfluences;
    int spellInfluence[kNumSpellsAndCreatureEffects];
    // THE SECOND ROW, and it is the one the spellInfluence note above
    // already predicted. It feeds the dereference straight into a
    // type_enchant_data's `mastery` field, which is what names the row:
    // the mastery the standing spell was cast at. THE SPELL QUEUE, and
    // it is a std::deque. That is Dinkumware's `deque::erase(iterator,
    // iterator)` with its map/block distance, over 4-byte elements and
    // a 1024-entry block. The call is `clear()`.

    typedef std::deque<int> TSpellQueue;
    int spell_level[kNumSpellsAndCreatureEffects];
    TSpellQueue SpellInfluenceQueue;
    float PaletteEffect;
    // Retaliations left this round: simulate_attack only lets the
    // defender strike back while it is positive.
    int retaliationCount;
    // The two signed amounts get_average_damage pairs with the Bless and
    // Curse round counters above.
    int blessFactor;
    int curseFactor;
    //   * the WRITER - army::SetSpellInfluence: its ANTI_MAGIC arm stores
    //     the per-mastery amount here and then cancels every standing
    //     spell whose traits level sits below it
    //   * the READER - combatManager::SpellCastWorkChance: a cast is
    //     refused outright while the stack's Anti-Magic round counter is
    //     up AND the cast spell's own akSpellTraits level sits BELOW this
    //     dword.
    // That is Anti-Magic's rule from each end, and the same rounds/amount
    // pairing the Bless and Curse fields above already carry.
    int antiMagicSpellLevel;
    // The two attack amounts get_adjusted_attack pairs with the
    // Bloodlust and Precision round counters above.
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
    // Slayer's mastery level: get_adjusted_attack admits creature bit 7
    // at any level, bit 8 from 2 up and bit 9 from 3 up.
    int slayerLevel;
    int joustBonus;
    int counterstrokeBonus;
    // Frenzy's defense-to-attack conversion factor: while frenzyRounds
    // is up, get_adjusted_attack answers
    // `get_adjusted_defense(enemy, 0) * this + attack`. It is also what
    // makes get_adjusted_defense's own Frenzy early-out consistent -
    // the defense is spent, not counted twice.
    float frenzyAdjust;
    // The damage this stack still does while it is shaking off a blind:
    // ComputeAttackerDamageReduction multiplies the whole reduction by
    // it whenever residualBlindness is up.
    float blindFactor;
    // Active Fire Shield multiplier.  get_fire_shield_strength loads
    // this float whenever fireShieldRounds is non-zero; otherwise the
    // innate Efreet Sultan path supplies the shared 0.2f constant.
    float fire_shield_strength;
    // It is a MULTIPLIER, not a count: ResetRound subtracts 0.1f from
    // it once per round, floors the result at 0.5 and rescales the
    // stack's hitPoints by what is left.
    float poison_penalty;
    float protectionFromAirFactor;
    float protectionFromFireFactor;
    float protectionFromWaterFactor;
    float protectionFromEarthFactor;
    // The two damage multipliers ComputeDefenderDamageReduction pairs
    // with shieldRounds and airShieldRounds above.
    float shieldDamageFactor;
    float airShieldDamageFactor;
    // The two "still recovering" flags ComputeAttackerDamageReduction
    // pairs at its tail: residualBlindness scales the attack by
    // blindFactor, residualParalyze by Blind's own advanced mastery
    // percentage, and a stack carrying BOTH takes the smaller of the
    // two.
    bool residualBlindness;
    bool residualParalyze;
    // Forgetfulness's mastery level, the gate can_shoot pairs with
    // forgetfulnessRounds: `>= 2` (advanced or expert) stops the stack
    // shooting outright. It does NOT land on any of the per-spell rows
    // this class already models.
    int forgetfulness_level;
    // Slow's speed multiplier, applied by GetSpeed while slowRounds is up.
    float slowPenalty;
    int tailwindBonus;
    int diseaseDefensePenalty;
    int diseaseAttackPenalty;
    // combatManager::InitNonVisualVars is the one decoded reader.
    bool OnNativeTerrain;
    // The DEFEND stance's banked defense bonus: new_turn subtracts it
    // back out of defenseSkill and clears creatureId bit 27 in the same
    // breath, so the bit is "is defending" and this word is what the
    // stance added.
    int DefendBonus;
    // Read by combatManager::ViewArmy and forwarded as the first
    // argument of the post-dialog command.
    int m_faerieDragonSpell;
    // Magic Mirror redirect percentage.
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
                              long* fire_damage);

private:
    // One volley.
    void range_attack(army* armyToAttack);

public:
    void range_attack();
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
    void castFaerieDragonSpell(long hex);
    bool check_special_attack(army* target);
    void cast_spell(long hex);
    ~army();
    void chooseFaerieDragonSpell();
    bool castEnchanterSpell();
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
    void markForEffect();
    int get_controlling_side() const;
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
    inline long DamageEnemy(army* enemy, int* iDamage, int* iKilled,
                            bool bIsShot);
    int Damage(int damage);
    int ComputeBaseDamage(bool simulate_only) const;
    int ComputeAttackerDamageBonuses(int base_damage,
                                     bool is_shooting,
                                     army* defender,
                                     bool simulate_only,
                                     long distance) const;
    inline int ComputeDefenderDamageBonuses(int base_damage) const;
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
    void PlayAnimation(int sequence, int nframes, int start_frame);
    void SetupAnimation();
    unsigned long Strength();
    bool IsActive() const;
    inline void CheckLuck();
    void SetSpellInfluence(int spell, int power, int mastery,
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
    int OffsetToFront(int direction) const;
    void ProcessDeath(int bFadeElementals);
    int OtherArmyAdjacent(int OAgroup, int OAindex);
    int GetAdjacentCellIndex(int currIndex, int direction) const;
    long get_adjacent_hex(long hex, long direction) const;
    long get_adjacent_hex(long direction) const;
    long get_attack_direction(long our_hex, const army* enemy,
                              long enemy_hex) const;
    inline long get_attack_direction(long our_hex, const army* enemy) const;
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
    void SetLuck(const hero* ownerHero, const armyGroup* ownerGroup,
                 const town* ownerTown, const hero* otherHero,
                 const armyGroup* otherGroup, int magicTerrain);
    int GetLuck(bool apply_limits) const;
    void SetMorale(const hero* ownerHero, const armyGroup* ownerGroup,
                   const town* ownerTown, const hero* otherHero,
                   const armyGroup* otherGroup, int magicTerrain,
                   unsigned char groupAlignments);
    int GetMorale(bool apply_limits) const;
    int GetSpeed() const;

    int getMagicMirrorChance() const;

    // Complete's NextArmy directly combines the private reset latch with the
    // shared IsIncapacitated helper.
    friend class combatManager;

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
    // The combat AI's per-stack target record; getAITargetTime divides
    // that distance by the stack's speed to get turns.
    long AI_expected_damage;
    const army* AI_target;
    long AI_target_value;
    long AI_target_distance;
    long AI_possible_targets;

    // The creature ids army's own rules test are TCreatureType's
    // (armygrp.h).
};

inline bool army::can_cast_resurrect() const
    {
        return (armyType == eCreatureArchangel
                || armyType == eCreaturePitLord)
               && sMonInfo.m_hasSpell > 0;
    }

inline int army::GetMorale(bool apply_limits) const
    {
        return apply_limits ? limit(-3, iMorale, 3) : iMorale;
    }

inline int army::GetLuck(bool apply_limits) const
    {
        return apply_limits ? limit(-3, iLuck, 3) : iLuck;
    }

inline int army::OffsetToFront(int direction) const
    {
        if (direction >= 0 && direction <= 2)
            return 1;
        if (direction >= 3 && direction <= 5)
            return -1;
        return facing ? 1 : -1;
    }

inline void army::clear_AI_values()
    {
        AI_target = NULL;
        AI_target_value = 0;
        AI_possible_targets = 0;
        AI_target_distance = 0;
    }

inline bool army::NeedToTurn(int direction) const
    {
        return direction < COMBAT_DIRECTION_COUNT && (facing == 0) != (direction >= 3);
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
        if (spellInfluence[60])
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

inline long army::get_spell_time(SpellID spell) const
    {
        return spellInfluence[spell];
    }

inline TSkillMastery army::get_spell_level(SpellID spell) const
    {
        return TSkillMastery(spell_level[spell]);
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
        return spellInfluence[62] || spellInfluence[70]
               || spellInfluence[74];
    }

inline bool army::can_retaliate(const army& attacker) const
    {
        return !attacker.Is(creatureFreeAttack) && !spellInfluence[70]
               && retaliationCount > 0;
    }

inline bool army::cannot_attack() const
    {
        return IsIncapacitated() || Is(creatureImmobilized)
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
// That is what lets a two-hex stack's clockwise / counter-clockwise
// neighbours be found with a single +-1 step modulo 8 where a one-hex
// stack needs only +-1 modulo 6: the two WIDE slots 6 and 7 do not sit
// at the end of the ring, they sit between the real neighbours (the
// ring order is 0,1,2,7,3,4,5,6), and the tables exist to say where.
// Read by army::get_clockwise / get_counter_clockwise, whose only
// located expansion is get_multi_head_directions. Names are bootstrap
// inventions.
extern long g_wideDirectionRingIndex[COMBAT_DIRECTION_WIDE_LOWER + 1];
extern long g_wideDirectionRingOrder[COMBAT_DIRECTION_WIDE_LOWER + 1];

// The five globals a walk publishes for the redraw, and their NAMES ARE
// THE DREAMCAST LITERAL POOL'S. The `2` pair is the SECOND hex of a
// two-hex stack and is set to -1 for a one-hex one; all four are reset
// to -1 once the move has been placed. They sit immediately below
// akWideDirectionRingIndex.
extern int giWalkingFrom;
extern int giWalkingFrom2;
extern int giWalkingTo;
extern int giWalkingTo2;
extern int giWalkingYMod;

bool is_valid_caliph_spell(SpellID spell, const army* target);
// It opens by rejecting a target that already carries the spell.
bool isCreatureSpellUsefulOnTarget(int spell, const army* target);

#endif
