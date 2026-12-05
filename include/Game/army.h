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

// Combat-grid directions as path.cpp's walkers consume them: 0..5 are
// the six hex neighbours (combatManager::adjacentCells columns); 6/7
// are the two WIDE-CREATURE extra attack slots appended after them,
// remapped to a real neighbour of the far hex by `facing` before the
// table lookup (GetAdjacentCellIndex 0x523d90; GetAttackMask pre-sets
// their mask bits for one-hex creatures; OppositeDirection pairs them
// 6<->7). No DC/NH3API roster survives for the direction ids; the names
// are the neighbour's compass position, from SetupAdjacencyArray's offsets
// (0 the row above on the right, 1 hex + 1, 2 the row below on the right,
// 3 below left, 4 hex - 1, 5 above left) and corroborated by Dreamcast's
// type_combat_cursor: an attacker standing on the target's neighbour d
// strikes toward the opposite direction, and SetCombatDirections shows
// const_attack_northeast + (d + 3) % 6, whose members run northeast, east,
// southeast, southwest, west, northwest (then const_attack_up/down, 13/14,
// for 6/7).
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

// The way a stack is turned (army::facing, +0x44). army::initialize sets it
// at 1 - side, so the attacker (side 0) faces right and the defender
// left; army::Turn plays cs_turn_lf/cs_turn_fr going from 0 to 1, and
// Attack, fly and path turn a stack whose target lies on the other
// side. ValidAttack dispatches on it with a real `switch` - byte-proven
// at 0x523bb0, where retail emits VC6's switch chain (`sub ecx,0` /
// `dec ecx`) and lays the RIGHT arm out first, which an if/else-if
// chain on the same values cannot reproduce. No native names survive.
enum EFacing {
    FACING_LEFT = 0x0,
    FACING_RIGHT = 0x1
};

// ValidAttack's target-filter modes (byte-derived from the criteria
// switch at 0x523bb0; no native names survive): TARGET accepts only the
// cell of this army's chosen target (groupToAttack/indexToAttack),
// ENEMY a hostile army, OCCUPIED any army.
enum EAttackCriteria {
    ATTACK_CRITERIA_TARGET = 0x0,
    ATTACK_CRITERIA_ENEMY = 0x1,
    ATTACK_CRITERIA_OCCUPIED = 0x2
};

// The eight rows of combatManager::wallTargets. Retail DamageWall dispatches
// on all eight values. The names are Dreamcast CodeView's TWallTargetId
// enumerators (it also has const_first_wall_target = 0, not taken: it would
// alias eTargetUpperTower); the ballistics chances and DamageWall's arms
// agree: 0 and 6 the towers, 3 the drawbridge, 7 the main building.
// GetTargetWallIndex returns const_no_wall_target for a hex no row targets.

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
// attacker's Ballistics mastery. EIGHT BYTES, byte-proven by its two
// readers: AttackWall (0x445d30) indexes the table pointer at 0x679c84
// with `movsx ebx, [edx + eax*8 + 4]` and hands `edx + eax*8` straight
// to attack_wall as the row, and attack_wall (0x445ec0) movsx-loads
// +0x0..+0x3 and +0x5..+0x6 off that pointer. Every read is a movsx, so
// every field is a SIGNED char.

// The first four are per-target hit chances out of 100, and
// attack_wall's own switch is what maps them: +0x1 answers the two
// tower rows (eTargetUpperTower and _6), +0x0 the keep (eTargetMainBuilding),
// +0x2 eTargetGate, and +0x3 every remaining segment. Names stay
// ordinal past that pairing - no roster reaches the row.

// Dreamcast's field list names this type in army's unconditional private
// attack_wall overload.
struct type_ballistics_traits {
    char chance_to_hit_main_building;
    char chance_to_hit_tower;
    char chance_to_hit_drawbridge;
    char chance_to_hit_wall;
    // Shots per bombardment: AttackWall reads it as the trip count of
    // the loop that calls attack_wall.
    char shots;                // +0x4
    // The cumulative rolls that decide how many levels one hit
    // takes off: attack_wall subtracts [0] and then [1] from a single
    // Random(1, 100) and stops at the first non-positive remainder, so
    // the answer is 0, 1 or 2. The ballist.txt parser independently
    // proves THREE source entries at +5..+7; only the first two need be
    // subtracted because falling through both already selects level 2.
    char chance_to_inflict_damage[3];       // +0x5
};
SIZE(type_ballistics_traits, 8);

// The four rows themselves - one per Ballistics mastery - reached
// through the cell at 0x679c84, which is a REFERENCE TO AN ARRAY OF
// FOUR and not a pointer: the Dreamcast public is
// ?const_ballistics_traits@@3AAY03$$CBUtype_ballistics_traits@@A,
// i.e. `const type_ballistics_traits (&)[4]`, and that is exactly why
// retail's read is an indirect load off 0x679c84 followed by an
// 8-byte-strided index rather than a direct displacement. hero.cpp
// OWNS the definition - the cell sits in .data, not .rdata, because
// its initialize_ballistics_table (dc 0xca984) is what binds the reference at
// startup, immediately before the
// experience ladder at 0x679c88 - so no DATA claim is made here.
// army.cpp is the only located reader.
extern const type_ballistics_traits (&const_ballistics_traits)[4];

// The army stride: the 0x548 stride and the 0x54cc array base in
// combatManager are byte-proven by hexcell::get_army/get_dead_army
// (0x4e7170/0x4e71b0: index = side*21 + slot, scaled by 0x548 from
// gpCombatManager + 0x54cc). ResetHitByCreature (0x465fe0) clears the
// byte at army+0xf0 (manager+0x55bc); the dc-attested IsWinner walk
// tests the int at army+0x84 against -1.

// TResourceHandle<T> - PROVISIONAL NAME, and a PROVISIONAL TYPE: no roster
// names it. It is Complete-era, and the Dreamcast build does not have it -
// DC type 0x1A63 is a plain LF_POINTER to 0x17D3 and 0x1FE5 a plain LF_ARRAY
// of 32 bytes of those pointers. The retail x86 bytes are the whole
// evidence, and they are unambiguous: army's compiler-generated copy
// constructor (0x437a00) copies stdIcon, missileIcon and every element of
// armySample[8] as
//     mov ecx,[src+off] / xor edx,edx / cmp ecx,edx / mov [dst+off],ecx
//     / je +5 / inc dword ptr [ecx+0x18]
// with an eight-iteration counted loop over the array (`mov [ebp+8],8` ...
// `dec edi` / `jne`) and unwind-state stores across the run - state 0 right
// after stdIcon, a byte store of state 2 inside the loop. A raw pointer
// member cannot produce any of that. +0x18 is resource::ReferenceCount
// (resource.h: vptr 0, Name[13] 4..0x10, resType 0x14, ReferenceCount 0x18),
// and image_height at +0x16c is copied as a PLAIN dword in the middle of the
// run, which proves the refcount belongs to the pointer members themselves
// rather than to a wrapper spanning the band.

// Retail retains the handle destructor at 0x43cb10: a non-null resource
// receives its virtual dispose() call. The ordinary army destructor at
// 0x43d400 owns member cleanup in army.cpp. A TU instantiating these handle
// constructors/destructors must see the complete resource types.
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
        // Mac army assignments (0x494e0..0x49b78) and tower assignments
        // (0x72f18..0x73080) inline the same release-and-replace operation.
        if (m_resource)
            m_resource->dispose();
        m_resource = newResource;
        return *this;
    }
    operator T*() const { return m_resource; }
    T* operator->() const { return m_resource; }
};

// Dreamcast's typedef for a list of combat stacks (S_UDT army_array in
// ai, adventuremapwindow, fly, hexcell and iconwdgt).
class army;
typedef std::vector<army*> army_array;

class army {
public:
    // Dreamcast Army.h enum; retail Teleport passes the two corresponding
    // immediate values to the independently located play_sample body.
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

    // Dreamcast CodeView army::__unnamed: OFFSET_X 196 and OFFSET_Y 267, the
    // offset from a stack's screen anchor to its sprite's origin (army's
    // own draw, its cropped-extent helpers and the castle archers drawn
    // on the wall).
    enum {
        OFFSET_X = 196,
        OFFSET_Y = 267
    };

    // The five animation-state bytes that open the record, all proven by
    // combatManager::PowEffect (0x468990) and named from the Dreamcast
    // members.csv run army@0..army@4. PowEffect's first walk writes
    // bShowRangeFrames from the current sequence, picks iNextFrameType
    // (-1 = nothing to play), loads iRemainingFramesToPlay out of
    // CSprite::GetNumFrames and raises iDrawPriority to at least 5; its
    // animation loop then drives all five. CastSpell's shared post-cast
    // walk independently writes bShowAttackFrames and iDrawPriority.
    unsigned char bShowAttackFrames;     // +0x00
    // The retained copy constructor (0x437a00) proves these five
    // animation-state bytes and the byte at +0x0c are independent
    // members: retail copies each one and leaves their alignment bytes
    // untouched, so no pad is spelled after them.
    unsigned char bShowRangeFrames;      // +0x01
    signed char iShowAttackFrameType;    // +0x02
    signed char iNextFrameType;          // +0x03
    signed char iRemainingFramesToPlay;  // +0x04
    // DC army.iDrawPriority (members.csv army@8), UNSHIFTED in this band
    // exactly like groupToAttack 16/+0x10 below. army::Walk
    // (0x43f0b0) writes three literals into it - 3 for a step to
    // direction 0 or 5, 7 for a step to 2 or 3, and 4 once the stack has
    // been re-placed in the grid - i.e. the draw order a moving stack
    // takes against the row it is entering.
    int iDrawPriority;                   // +0x08
    unsigned char bShowTroopCount;              // +0x0c
    // The stack this one is moving to attack, as a (side, slot) pair, -1
    // for none: ValidAttack (0x523bb0) compares the target hexcell's
    // armySide/armySlot against it and ValidFlight looks the enemy up
    // through it. Original Dreamcast groupToAttack/indexToAttack.
    int groupToAttack;              // +0x10
    int indexToAttack;              // +0x14
    // army's own constructor (0x43d250) zeroes this slot as a DWORD (`mov
    // dword ptr [esi+0x18], ebx`) in the same store run that clears
    // targetCellIndex, ySpecialMod and xSpecialMod. Original Dreamcast
    // attackLimit.
    int attackLimit;                // +0x18
    // ValidPath stores the validated destination here on success, and the
    // fly, teleport and walk moves read it. Original Dreamcast
    // targetCellIndex.
    int targetCellIndex;            // +0x1c
    // DC army.bShowPowEffect (members.csv army@32) and
    // army.iRoundsLeftBeforeVanish (army@44) - the low run this class
    // already pairs UNSHIFTED, IsMoving 48/+0x30 through origSpeed
    // 100/+0x64. ResetRound (0x447120) raises the first when the round's
    // poison bites and counts the second down, sending the stack to
    // ProcessDeath the moment it reaches zero.
    unsigned char bShowPowEffect;  // +0x20
    // DC army.iMirrorSourceIndex / army.iMirrorDestIndex (members.csv
    // army@36 and @40, the same unshifted low run bShowPowEffect 32 and
    // iRoundsLeftBeforeVanish 44 already pair). InitClean (0x43d5c0)
    // resets both to -1 out of the same `or eax,-1` it uses for
    // iPostPowSpellToCast, originalIndex and numTroopsToShowOverride,
    // which is what fixes them as ints rather than the pad.
    int iMirrorSourceIndex;        // +0x24
    int iMirrorDestIndex;          // +0x28
    int iRoundsLeftBeforeVanish;   // +0x2c
    // DC army.IsMoving (members.csv army@48, which is retail +0x30 -
    // the whole DC run 48..100 lands on retail 0x30..0x64 unshifted).
    // army::Fly (0x4b4a40) raises it for the duration of the flight
    // animation and clears it in the same quick-combat-gated tail that
    // stops the walk sample.
    unsigned char IsMoving;       // +0x30
    // DC army.LetsPretendImNotHere (members.csv army@49, the byte
    // straight after IsMoving in the run this header already pairs
    // unshifted). SetupAnimation (0x446830) raises it across the single
    // combatManager::DrawFrame that captures the clean background and
    // drops it again immediately after - "draw the field without me".
    unsigned char LetsPretendImNotHere; // +0x31
    // Creature roster id: ai_tactical compares it against the war
    // machines 0x93/0x94 (get_ranged_attack_value 0x435cb0,
    // set_melee_enemies 0x43bf20) and 0x95 (get_damage_value 0x436e30).
    // enum, not int: hero::modify_spell_damage takes a TCreatureType and
    // retail's S_PUB32 mangling for that slot is `W4TCreatureType`. The
    // ELABORATED spelling parses in every include order without armygrp.h
    // being visible, which is why this needs no view macro.
    // Before normalization (Dreamcast): armyType.
    enum TCreatureType armyType;   // +0x34, DC army::armyType
    // Occupied combat cell. ai_tactical's find_attack_hex (0x436840)
    // feeds it straight into check_adjacent_hexes as the enemy hex,
    // and the type_AI_spellcaster ctor walks armies by it.
    int gridIndex;                // +0x38
    // DC army.currFrameType / army.currFrameIndex (members.csv army@60
    // and @64). army::Fly drives BOTH: it parks frame type 2 (the stand
    // pose) with index 0 before the drawbridge redraw, switches to type
    // 0 (cs_walk) for the flight, and uses currFrameIndex itself as the
    // per-step frame loop's induction variable.
    int currFrameType;            // +0x3c
    int currFrameIndex;           // +0x40
    // 0 = attacker-facing, 1 = defender-facing: selects the 6/7
    // special-direction remaps in GetAdjacentCellIndex.
    int facing;                   // +0x44
    // DC army.walkDirection (members.csv army@72), the direction id of
    // the step in progress - the run 48..100 this class already pairs
    // unshifted (facing 68/+0x44 one line above, numTroops 76/+0x4c one
    // line below). army::Walk (0x43f0b0) stores its `direction`
    // parameter here before it touches the animation.
    int walkDirection;            // +0x48
    // Stack size: set_melee_enemies (0x43bf20) feeds it to
    // get_average_damage as the attacking creature count.
    int numTroops;                // +0x4c
    // Dreamcast names the adjacent display override and the count restored
    // during this battle. Retail get_surrender_cost subtracts the latter
    // before pricing the surviving stack, independently fixing +0x54.
    int numTroopsToShowOverride;  // +0x50
    int numTroopsBattleResurrected; // +0x54
    // Damage already carried by the stack's top creature: the AI adds
    // its expected extra damage to it and compares against hitPoints to
    // decide whether a boost saves a creature (get_defense_boost_value
    // 0x4387c0). Name provisional.
    int residualDamage;        // +0x58
    // Original army-group slot, restored by combatManager::UpdateArmyGroup
    // when it writes surviving stacks back after combat.
    int origPos;            // +0x5c (DC origPos)
    // The stack's size at the START of the combat, so that
    // origNumTroops - numTroops is the count this side destroyed:
    // CalculateGainedExperience (0x46a350) multiplies exactly that
    // difference by the creature's table hitPoints to price the award.
    // The NAME is the DC roster's army.origNumTroops - and the DC
    // layout is aligned with retail's across this whole run
    // (armyType/creatureType 0x34, facing 0x44, numTroops 0x4c,
    // residualDamage 0x58, origPos 0x5c, origNumTroops 0x60,
    // origSpeed 0x64 all land on the offsets already proven here),
    // so the pairing is positional, not just nominal.
    int origNumTroops;            // +0x60
    // Unmodified speed: get_speed_value (0x439550) adds the spell's
    // increase to it and re-times the stack against the result, while
    // GetSpeed() returns the modified value.
    int origSpeed;                // +0x64
    // DC army.origWalkCycleTime (members.csv army@104), the slot the
    // iLuckStatus note below always placed here. Proven by
    // CancelIndividualSpell (0x444510): its HASTE and SLOW arms both
    // restore frameInfoWalkCycleTime (+0x158) from this word.
    int origWalkCycleTime;         // +0x68
    // DC army.origHitPoints (members.csv army@108), the third of the
    // orig* trio after origPos 92/+0x5c and origSpeed 100/+0x64 that
    // this class already carries unshifted. ResetRound recomputes
    // hitPoints from it every round rather than from the live word.
    int origHitPoints;             // +0x6c
    // DC army.iLuckStatus (members.csv army@112), UNSHIFTED in this band
    // exactly like origHitPoints 108/+0x6c above and origWalkCycleTime
    // 104/+0x68. do_multi_head_attack (0x440310) clears it
    // once per head it lands, between the Damage call and the
    // fire-shield test, so the luck roll is spent by the first head and
    // the rest of the sweep swings plain.
    int iLuckStatus;               // +0x70
    // +0x74 is an EMBEDDED copy of the creature's traits row - the
    // Dreamcast roster's `TCreatureTypeTraits sMonInfo` at 116. The
    // retail offsets agree with the DC record field for field: +0x84 is
    // sMonInfo.attributes +0x10, +0xc0 is sMonInfo.hitPoints +0x4c, +0xc4
    // is sMonInfo.speed +0x50, and hero::modify_spell_damage (0x4e5760)
    // hands `[army + 0x78]` to GetHeroSpellBonus as the target LEVEL,
    // which is sMonInfo + 4, TCreatureTypeTraits::level.

    // THE SLOT IS FIXED BY THE RECORD, not by a roster. The DC
    // TCreatureTypeTraits run hitPoints 60 / speed 64 / attackSkill 68
    // / defenseSkill 72 / damageLowBound 76 / damageHighBound 80 /
    // numShots 84 lands on retail +0x4c/+0x50/+0x54/+0x58/+0x5c/+0x60/
    // +0x64 inside the row (a flat +16), which this header already
    // pairs field for field as hitPoints..shotsLeft; the DC record then
    // ends 88/92 wanderingLow/wanderingHigh at 96 bytes where retail's
    // stride is 0x74 - byte-proven by get_resurrection_size's own
    // akCreatureTypeTraits[0x30].hitPoints, which retail addresses at
    // +0x160c == 0x30*0x74 + 0x4c. The extra dword retail carries is
    // the one CRTRAITS.TXT column the Dreamcast port dropped, and it
    // sits exactly here at +0x68 in the row. Name provisional.

    // An original class member: keep it declared in every TU (hiding it
    // changes VC6's member-handle population).
    // -> sMonInfo.hasSpell        (+0xdc, row +0x68)
    // -> sMonInfo.wanderingLow/wanderingHigh (+0xe0/+0xe4)
    TCreatureTypeTraits sMonInfo;  // +0x74 .. +0xe8, 116 B
    // Named from the Dreamcast member table: DC army@212 is show_fire_shield
    // against this band's already-anchored +20 shift
    // (DC hitByCreature 220 = retail +0xf0, six lines below).
    // do_multi_head_attack (0x440310) is the witness - it raises the
    // byte on the head it burned, and only when adjust_damage handed
    // back a non-zero fire component.
    unsigned char show_fire_shield;  // +0xe8
    // Damage sets bSomeUnitsDamaged on every hit and bAllUnitsKilled when the
    // stack becomes empty.
    unsigned char bSomeUnitsDamaged; // +0xe9
    unsigned char bAllUnitsKilled;   // +0xea
    // DC army.iPostPowSpellToCast (members.csv army@216, a SpellID -
    // retail sits a flat +0x14 above the DC record from hitByCreature
    // onward, so DC 216 lands on +0xec). PowEffect's post-animation
    // walk is its only decoded reader: any stack whose value is not -1
    // gets that spell cast on its own hex, and the slot is reset to -1
    // straight after. Spelled int because SpellID's enum lives in a
    // header this one does not include. InitClean (0x43d5c0) resets it to -1
    // out of the same shared `or eax,-1` it uses for originalIndex and
    // the iMirror pair, which is a second and independent witness that
    // +0xec is a dword field and not pad.
    int iPostPowSpellToCast;         // +0xec
    unsigned char hitByCreature;  // +0xf0
    // The stack's own place in combatManager::Armies, the original
    // Dreamcast (group, index) pair that groupToAttack/indexToAttack
    // above mirror for the target. group is the side that OWNS the
    // stack, written once by Init and never by a spell: the hypnotize
    // flip is applied ON READ by get_controlling_side (0x440140), which
    // is why is_enemy (0x442880) compares its own flipped side against
    // the other stack's raw one and why get_owner (0x4426d0) reads this
    // field directly while get_controller (0x442690) flips it. index is
    // the slot: PlaceArmyInGrid (0x4687c0) narrows it to a byte and
    // stores the pair as the occupied hexcell's armySide/armySlot, and
    // the combat AI also uses it as the stack's bit in its 20-bit
    // per-side masks (get_hex_attack_value 0x436180 builds 1 << index).
    int group;                      // +0xf4
    int index;                      // +0xf8

    // DC army.iLastFidgetTime (members.csv army@232, the flat +0x14
    // this band carries from hitByCreature onward - the same shift that
    // lands DC index 228 on group's neighbour +0xf8). InitClean
    // (0x43d5c0) stamps GameTime::Get() into it, the command.obj cycle
    // reset rewrites it from GameTime, and the name is independently
    // corroborated by set_inside_area_effect (0x43efe0), whose whole
    // animation arm is about the cs_fidget sequence.
    unsigned long iLastFidgetTime; // +0xfc
    // The per-frame DRAW OFFSET a stack is currently displaced by,
    // byte-proven by MirrorImage (0x5a6c70): it sets the pair from the
    // difference between the source hex's and the clone's own hexcell
    // screen coordinates (+0x1c4 / +0x1c6), divides both by 16, counts
    // them down over sixteen DrawFrame steps and zeroes them at the end
    // - i.e. the clone slides out of the caster's hex into its own.
    // +0x100 carries the Y difference and +0x104 the X one. The names
    // are role-derived: the behaviour is proven, the roster has no row
    // for either, and nothing else decoded reads them.
    int ySpecialMod;                 // +0x100
    int xSpecialMod;                 // +0x104
    // +0x108, the DC roster's `bPowSequenceComplete` (army@244, the same
    // flat +0x14 the band above carries). PowEffect clears it for every
    // stack before the animation loop and raises it the frame a stack
    // falls back to cs_wait, which is what stops that stack advancing
    // for the rest of the sequence.
    // An INT, not the byte the name suggests (byte-proven):
    // PowEffect both TESTS and STORES it a dword wide -
    // `mov eax,[esi+0x108] / test eax,eax` and
    // `mov dword ptr [esi+0x108],1` - where a char field would emit
    // `mov al` / `mov byte ptr`.
    int bPowSequenceComplete;      // +0x108
    // +0x10c, the DC roster's `yModify` (army@248, a char*) - retail
    // sits a flat +0x14 above the DC record from hitByCreature onward,
    // the same shift group/index already carry (DC group 224 ->
    // +0xf4, index 228 -> +0xf8, sMonFrameInfo 252 -> +0x110), so DC
    // 248 lands here. range_attack (0x440160) clears it as its first
    // statement and nothing located reads it.
    signed char* yModify;                 // +0x10c
    // sMonFrameInfo.iMissileOffset (DC SMonFrameInfo@0, short[6] -
    // monframeinfo.h carries the record), the three launch-point pairs
    // for the ranged poses ur/r/dr. Byte-proven by attack_wall
    // (0x445fd0): the first angle estimate reads the middle pair
    // [2]/[3] and the aimed shot reads [2*pose]/[2*pose+1], both
    // movsx'd shorts at +0x110..+0x11b.
    // -> sMonFrameInfo.iMissileOffset          (+0x110, row +0x00)
    // -> sMonFrameInfo.fArrowAngle[12]         (+0x11c, row +0x0c)
    // sMonFrameInfo.iExtraNumTroopsXOffset (+0x3c of the record):
    // DrawToBuffer (0x43e140) shifts the troop-count box by it when the
    // box's neighbour hex is free.
    // -> sMonFrameInfo.iExtraNumTroopsXOffset  (+0x14c, row +0x3c)
    // Two more fields of the embedded animation-traits row, both
    // byte-proven by DoBolt (0x5a5c20): its reset tail guards the
    // whole attack-animation flush on +0x150 and divides +0x15c by the
    // sequence's frame count for the per-frame delay, which is exactly
    // SMonFrameInfo's iAttackFrames (+0x40 of the row) and
    // iAttackStartCycleTime (+0x4c).
    // -> sMonFrameInfo.iAttackFrames           (+0x150, row +0x40)
    // Embedded SMonFrameInfo::iFidgetFrequency (+0x44 in the 0x54 row).
    // ResetCycleTimers compares it with 51 and uses it as Random's upper
    // bound before retiming iLastFidgetTime.
    // -> sMonFrameInfo.iFidgetFrequency        (+0x154, row +0x44)
    // -> sMonFrameInfo.iWalkCycleTime          (+0x158, row +0x48)
    // sMonFrameInfo.iAttackStartCycleTime (DC TMonFrameInfo@76, between
    // iWalkCycleTime@72 and iFlightPixelSpan@80 exactly as the two
    // proven neighbours sit here). Byte-proven by cast_spell (0x448260):
    // the cast loop's per-frame delay is this word over the sequence's
    // frame count.
    // -> sMonFrameInfo.iAttackStartCycleTime   (+0x15c, row +0x4c)
    // -> sMonFrameInfo.iFlightPixelSpan        (+0x160, row +0x50)
    SMonFrameInfo sMonFrameInfo;  // +0x110 .. +0x164, 84 B
    // DC army.stdIcon (members.csv army@336). army::Fly asks it for the
    // walk sequence's frame count through CSprite::GetNumFrames, which
    // is what fixes the type: the retail expansion is that inline's
    // exact three-part shape (numSequences at +0x28, validSeqMask at
    // +0x2c, s at +0x1c) against the CSprite layout csprite.h proves.
    // NOT A RAW POINTER - see the TResourceHandle note above the class.
    // Retail's compiler-generated copy constructor (0x437a00) shows the
    // whole refcount run - stdIcon, missileIcon, image_height's plain dword
    // in the middle of it, and the eight-iteration armySample loop
    // (fn+0x192..fn+0x202).
    TResourceHandle<CSprite> stdIcon;    // +0x164
    // DC army.missileIcon (members.csv army@340, right between stdIcon
    // @336 = +0x164 and image_height @344 = +0x16c). attack_wall
    // (0x445fd0) hands it to ShootBallisticMissile as the CSprite*
    // missile, which is what fixes the type.
    // image_height is DC army@344: MidY (0x446630) subtracts HALF of it
    // from the hexcell's own y, and LoadResources (0x43dd62) writes it
    // as `0x10b - <stdIcon frame metric>` - the stack's own vertical
    // span on the combat field. InitClean zeroes it.
    TResourceHandle<CSprite> missileIcon;  // +0x168
    int image_height;             // +0x16c
    // DC army::armySample is sample*[8] at +0x15c; retail's preceding STL
    // expansion shifts it to +0x170, independently confirmed by play_sample.
    TResourceHandle<sample> armySample[MAX_SAMPLES];  // +0x170
    // Ordering key the AI compares BETWEEN stacks: should_attack_now
    // (0x436c60) refuses to cast now when any other still-able stack
    // on our side outranks the target's own value here. Name pending a
    // writer.
    long expected_move_order;                // +0x190
    // DC army.numSpellInfluences (members.csv army@384, which is retail
    // +0x194 on the flat +0x14 shift this class carries from
    // hitByCreature 220/+0xf0 onward).

    // The two spell rows and their queue are original aggregate members.
    // They stay source-visible in every TU; replacing them with padding in
    // selected consumers changed the class declaration stream seen by C1.
    int numSpellInfluences;       // +0x194
    int spellInfluence[kNumSpellsAndCreatureEffects];          // +0x198 .. +0x2db
    // THE SECOND ROW, and it is the one the spellInfluence note above
    // already predicted: "DC's own spellInfluence[80] at 388 with
    // spell_level[80] straight after it at 708". Retail's pair is
    // 81 wide, so +0x198 + 81*4 == +0x2dc is where the second row
    // starts, and DC's 708 - 388 == 320 == 80*4 is the same
    // back-to-back layout one element shorter.
    // BYTE-PROVEN by ai_tactical's get_cancel_value (0x439a80), which
    // walks ONE pointer over this row - `p = &current_army[0x304]`,
    // stride 4 - and reads the ROUNDS row through the same pointer at
    // a constant `-0x144`, i.e. exactly 81 dwords lower. It feeds the
    // dereference straight into a type_enchant_data's `mastery` field,
    // which is what names the row: the mastery the standing spell was
    // cast at.
    // THE SPELL QUEUE, and it is a std::deque - not this header's
    // guess but retail's own container arithmetic. InitClean (0x43d5c0)
    // calls ONE function on the object at +0x420, handing it the two
    // SIXTEEN-BYTE values at +0x424 and +0x434 BY VALUE and taking a
    // sixteen-byte answer back through a hidden return pointer; that
    // callee (0x448db0) opens by comparing the +0xc words of the two
    // and, when they differ, computes `((a-b)>>2 + 0x3fffff) << 10`
    // plus a second scaled difference. That is Dinkumware's
    // `deque::erase(iterator, iterator)` with its map/block distance,
    // over 4-byte elements and a 1024-entry block - so +0x424 is
    // `_First`, +0x434 is `_Last`, and the whole record is
    // allocator(4) + two 16-byte iterators + _Map + _Mapsize + _Size =
    // 48 bytes, 0x420..0x44f. The call is `clear()`, which /Ob2 folds
    // into `erase(begin(), end())` exactly as seen.

    // DC names it (members.csv army@1028 SpellInfluenceQueue, nested
    // type TSpellQueue) and the DC procedure inventory for army.obj records
    // its whole COMDAT set, `deque<enum SpellID, allocator<enum SpellID>,
    // 0>`. THE OFFSET IS THE LAYOUT PROOF: DC 1028 -> retail 0x420 is a
    // 28-byte shift while DC 1072 retaliationCount -> retail +0x454 is
    // 36, and the difference is exactly the 8 bytes Dinkumware's deque
    // is bigger than STLport's - the same "retail's preceding STL
    // expansion shifts it" the armySample note records.

    // Spelled `int` rather than SpellID for the reason
    // iPostPowSpellToCast above already carries: that enum lives in a
    // header this one does not include. Same 4-byte element, same
    // codegen; only the mangled COMDAT name differs, and those are
    // unclaimed rows whose reloc names are cosmetic anyway.
    typedef std::deque<int> TSpellQueue;
    int spell_level[kNumSpellsAndCreatureEffects];          // +0x2dc .. +0x41f
    TSpellQueue SpellInfluenceQueue;  // +0x420 .. +0x44f
    float PaletteEffect;          // +0x450 (DC army@1068)
    // Retaliations left this round: simulate_attack (0x4359b0) only
    // lets the defender strike back while it is positive, and the DC
    // roster has army::set_retaliation_count feeding it.
    int retaliationCount;         // +0x454
    // The two signed amounts get_average_damage (0x4426f0) pairs with
    // the Bless and Curse round counters above: it adds +0x458 to
    // maxDamage under Bless and subtracts +0x45c from minDamage under
    // Curse. Proven by that body alone - the amounts row is offset
    // from the rounds row by one slot against the morale/luck pair
    // below, so no array relation is asserted here.
    // Dreamcast types both long; get_average_damage's cppMax(int, int) still
    // reads curseFactor as int (a long makes the deduction ambiguous): review
    // together with that helper call.
    int blessFactor;              // +0x458
    int curseFactor;              // +0x45c
    // DC army.antiMagicSpellLevel (members.csv army@1084, the slot
    // before bloodlustBonus 1088/+0x464 on the same +0x24 shift).
    // PROVEN FROM BOTH SIDES:
    //   * the WRITER - army::SetSpellInfluence (0x4448f0): its ANTI_MAGIC
    //     arm stores the per-mastery amount here and then cancels every
    //     standing spell whose traits level sits below it;
    //   * the READER - combatManager::SpellCastWorkChance (0x5a8090): a
    //     cast is refused outright while the stack's Anti-Magic round
    //     counter (spellInfluence[34], +0x220) is up AND the cast spell's
    //     own akSpellTraits level sits BELOW this dword.
    // That is Anti-Magic's rule from each end, and the same rounds/amount
    // pairing the Bless and Curse fields above already carry.
    int antiMagicSpellLevel;      // +0x460
    // The two attack amounts get_adjusted_attack pairs with the
    // Bloodlust and Precision round counters above.
    int bloodlustBonus;          // +0x464
    int precisionBonus;          // +0x468
    // Three more of the DC amounts run (members.csv army@1096/1100/1108
    // weaknessPenalty / toughskinBonus / prayerBonus, on the same +0x24
    // shift slayerLevel 1128/+0x48c below anchors), each byte-proven by
    // CancelIndividualSpell (0x444510): its WEAKNESS arm adds +0x46c
    // back onto attackSkill, its STONE_SKIN arm subtracts +0x470 from
    // defenseSkill, and its PRAYER arm subtracts +0x478 from attack,
    // defense and speed. The slot between them, DC 1104
    // disruptiverayPenalty/+0x474, is an int there too.
    int weaknessPenalty;          // +0x46c
    int toughskinBonus;           // +0x470
    int disruptiverayPenalty;     // +0x474
    int prayerBonus;              // +0x478
    int mirthBonus;              // +0x47c
    int sorrowPenalty;            // +0x480
    int fortuneBonus;                // +0x484
    int misfortunePenalty;              // +0x488
    // Slayer's mastery level: get_adjusted_attack admits creature bit 7
    // at any level, bit 8 from 2 up and bit 9 from 3 up.
    int slayerLevel;              // +0x48c
    // DC army.counterstrokeBonus (members.csv army@1136 on the flat
    // +0x24 shift retaliationCount 1072/+0x454 fixes for this run;
    // slayerLevel 1128/+0x48c two lines above is the same shift).
    // ResetRound adds it to the round's retaliation allowance exactly
    // while spellInfluence[eSpellCounterstrike] is standing.
    // DC army.joustBonus (members.csv army@1132), the same +0x24 shift
    // one slot earlier - and the name is exactly what the field does:
    // do_multi_head_attack (0x440310) hands it straight to
    // adjust_damage's fifth parameter, the one the DC prototype calls
    // `distance`, which is the Champion's per-hex charge bonus.
    // process_move_then_attack clears it before movement and once more
    // after the strike.
    int joustBonus;                // +0x490
    int counterstrokeBonus;        // +0x494
    // Frenzy's defense-to-attack conversion factor: while frenzyRounds
    // is up, get_adjusted_attack answers
    // `get_adjusted_defense(enemy, 0) * this + attack`. It is also what
    // makes get_adjusted_defense's own Frenzy early-out consistent -
    // the defense is spent, not counted twice.
    float frenzyAdjust;           // +0x498
    // The damage this stack still does while it is shaking off a blind:
    // ComputeAttackerDamageReduction (0x443b90) multiplies the whole
    // reduction by it whenever residualBlindness (+0x4c0) is up. DC name
    // (members.csv army@1144 blindFactor), and the DC run 1140..1181 -
    // frenzyAdjust / blindFactor / fire_shield_strength ... /
    // shieldDamageFactor / airShieldDamageFactor / residualBlindness /
    // residualParalyze - lands on retail +0x498..+0x4c1 unshifted
    // against the three names this header already proved from bodies.
    float blindFactor;            // +0x49c
    // Active Fire Shield multiplier.  get_fire_shield_strength loads
    // this float whenever fireShieldRounds is non-zero; otherwise the
    // innate Efreet Sultan path supplies the shared 0.2f constant.
    float fire_shield_strength;     // +0x4a0
    // DC army.poison_penalty (members.csv army@1152), the word straight
    // after fire_shield_strength 1148/+0x4a0 in the same DC run. It is
    // a MULTIPLIER, not a count: ResetRound subtracts 0.1f from it once
    // per round, floors the result at 0.5 and rescales the stack's
    // hitPoints by what is left.
    float poison_penalty;           // +0x4a4
    // The four Protection-from-<school> damage multipliers, DC-named
    // (members.csv army 1156/1160/1164/1168 protectionFrom{Air,Fire,
    // Water,Earth}Factor) and pinned to these retail offsets by the same
    // unshifted DC run that fixes their neighbours: DC 1152
    // poison_penalty is retail +0x4a4 and DC 1172 shieldDamageFactor is
    // retail +0x4b8, so the four words between them are +0x4a8..+0x4b4
    // in DC order. ModifySpellDamageForSpells (0x5a7bb0) reads all four
    // and pairs each with the round counter at +0x210..+0x21c above.
    float protectionFromAirFactor;   // +0x4a8
    float protectionFromFireFactor;  // +0x4ac
    float protectionFromWaterFactor; // +0x4b0
    float protectionFromEarthFactor; // +0x4b4
    // The two damage multipliers ComputeDefenderDamageReduction pairs
    // with shieldRounds and airShieldRounds above.
    float shieldDamageFactor;           // +0x4b8
    float airShieldDamageFactor;        // +0x4bc
    // The two "still recovering" flags ComputeAttackerDamageReduction
    // pairs at its tail: residualBlindness scales the attack by
    // blindFactor (+0x49c), residualParalyze by Blind's own advanced
    // mastery percentage, and a stack carrying BOTH takes the smaller of
    // the two. DC names (members.csv army@1180 / @1181), both T_UCHAR,
    // and the retail body loads each with a byte `mov`/`test` pair.
    unsigned char residualBlindness;  // +0x4c0
    unsigned char residualParalyze;   // +0x4c1
    // Forgetfulness's mastery level, the gate can_shoot pairs with
    // forgetfulnessRounds: `>= 2` (advanced or expert) stops the stack
    // shooting outright. It does NOT land on any of the per-spell rows
    // this class already models - neither the +0x198 round base nor
    // slayerLevel's - so it rests on the body alone and the row it
    // belongs to is left open.
    int forgetfulness_level;       // +0x4c4
    // Slow's speed multiplier, applied by GetSpeed while slowRounds is up.
    float slowPenalty;             // +0x4c8
    // The tail of the DC amounts run on the +0x20 shift this band
    // carries (DC 1188 forgetfulness_level -> +0x4c4 and DC 1192
    // slowPenalty -> +0x4c8 anchor it): 1196 tailwindBonus, 1200
    // diseaseDefensePenalty, 1204 diseaseAttackPenalty. Byte-proven by
    // CancelIndividualSpell (0x444510): its HASTE arm subtracts +0x4cc
    // from the speed word and its DISEASE arm adds +0x4d0/+0x4d4 back
    // onto defenseSkill/attackSkill.
    int tailwindBonus;            // +0x4cc
    int diseaseDefensePenalty;    // +0x4d0
    int diseaseAttackPenalty;     // +0x4d4
    // +0x4d8. combatManager::InitNonVisualVars (0x463c60) is the one
    // decoded reader: its closing walk scans each side's stacks and
    // raises the per-side latch at combatManager+0x1329c the moment it
    // finds a stack whose byte here is non-zero, so the byte is a
    // per-stack "this side has one of these" marker whose meaning that
    // latch does not name either.
    unsigned char OnNativeTerrain;      // +0x4d8
    // The DEFEND stance's banked defense bonus: new_turn (0x446e30)
    // subtracts it back out of defenseSkill and clears creatureId bit
    // 27 in the same breath, so the bit is "is defending" and this word
    // is what the stance added. The name is role-derived - no roster row
    // reaches it and the writer (the defend command) is not decoded.
    int DefendBonus;                // +0x4dc
    // Read by combatManager::ViewArmy and forwarded as the first
    // argument of the post-dialog command. The DC name for the nearby
    // scalar run does not survive the retail STL-layout shift, so the
    // name is role-derived.
    int m_faerieDragonSpell;                // +0x4e0
    // Magic Mirror redirect percentage; DC/NH3API name backlash_chance,
    // a long in the Dreamcast fieldlist.
    long backlash_chance;  // +0x4e4

    // Dreamcast LF_FIELDLIST 0x205b, entries 97..114.  This is the exact
    // declaration prefix through do_attack, after the public data run and
    // before every later member.  Keep source facts here even while a retail
    // candidate temporarily scores lower: C1XX assigns member handles from
    // this stream before C2 optimizes any individual function.
    army();
    void Init(int armyId, int newNumTroops, const hero* owner, int side,
              int inIndex, int iGridIndex, int iOrigPos);
    void initialize(TCreatureType type, long number, const hero* owner,
                    long new_group, long new_index, long new_grid_index);
    void InitClean();
    void LoadResources();
    void ResetRound();
    void EndWalk();
    // Original Walk@@QAAXH_N0 and WalkTo@@QAA_NH_N publics prove
    // bool flags/results. FlyTo/TeleportTo retain int results (QAAHH_N).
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
    // Original attack_hex@@QAA_NH_N; the facing restoration is boolean.
    bool attack_hex(int hex, bool restore_facing);

private:
    // Original public ?do_attack@army@@AAA_NPAV1@H@Z: private bool.
    // Keep this overload in its attested LF_FIELDLIST position.
    bool do_attack(army* armyToAttack, int direction);

public:
    void do_attack(int direction);

    // LF_FIELDLIST 0x205b entries 115..227. Overloads share one roster
    // entry; Complete-only additions are kept adjacent to the closest shared
    // family without changing the attested relative order below.
    void do_multi_head_attack(unsigned attackMask, int* damage, int* killed,
                              long* fire_damage);

private:
    // Original public ?range_attack@army@@AAAXPAV1@@Z: one private volley.
    void range_attack(army* armyToAttack);

public:
    void range_attack();
    void AttackWall(int iTargetGridIndex);
    // Original Turn@@QAAX_N.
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
    // Complete retains this ordinary destructor in Army code at 0x43d400,
    // immediately after army(). Its body owns the member cleanup; callers
    // such as get_cure_value keep the call. DC attributes it to an ai.cpp use site.
    ~army();
    void chooseFaerieDragonSpell();
    unsigned char castEnchanterSpell();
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
        unsigned char ranged_attack) const;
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
    // Original move_to@@QAA_NH_N.
    bool move_to(int hex, bool restore_facing);
    void new_turn();
    void set_AI_expected_damage(long arg);
    int FindPath(int fpTargetCellIndex, int maxMoves,
                 unsigned char bMoveUnlimited,
                 unsigned char bLiteralTarget);
    void set_retaliation_count();
    int ValidAttack(int currIndex, int direction, int criteria,
                    int iLiteralIndex, int* testCellIndex) const;
    void ResetPath();
    bool ValidPath(int destIndex, bool bLiteralTest);
    // Original ValidFlight@@QBA_NH_N.
    bool ValidFlight(int destIndex, bool bLiteralTest) const;
    int ValidRange(int destIndex);
    inline long DamageEnemy(army* enemy, int* iDamage, int* iKilled,
                            bool bIsShot);
    int Damage(int damage);
    int ComputeBaseDamage(unsigned char simulate_only) const;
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
                           const hero* castingHero);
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
    long get_spell_time(int spell) const;
    TSkillMastery get_spell_level(int spell) const;
    bool set_inside_area_effect(unsigned char arg);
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
    int GetLuck(unsigned char apply_limits) const;
    void SetMorale(const hero* ownerHero, const armyGroup* ownerGroup,
                   const town* ownerTown, const hero* otherHero,
                   const armyGroup* otherGroup, int magicTerrain,
                   unsigned char groupAlignments);
    int GetMorale(unsigned char apply_limits) const;
    int GetSpeed() const;

    int getMagicMirrorChance() const;

    // Complete's NextArmy directly combines the private reset latch with the
    // shared IsIncapacitated helper. The exact retail lowering proves that
    // combatManager can read this tail without making the Dreamcast-private
    // data public; friendship is the source-level access that preserves both.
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
    // DC find_flyer_attack_cell parameters are start/target and target.
    bool find_flyer_attack_cell(int start, int target) const;
    bool find_flyer_attack_cell(int target) const;
    bool LeavesNoBody() const;
    // Original simple_move@@AAA_NH_N: private, bool result and flag.
    bool simple_move(int hex, bool restore_facing);
    double ComputeKarma() const;

    // LF_FIELDLIST entries 237..249. The established source aliases preserve
    // retail layout while the gate records the Dreamcast names.
    int iMorale;                           // +0x4e8, DC iMorale
    int iLuck;                             // +0x4ec, DC iLuck
    unsigned char reset_this_round;              // +0x4f0, DC reset_this_round
    unsigned char is_area_effect_target;  // +0x4f1
    army_array bound_armies;      // +0x4f4
    army_array binders;           // +0x504
    army_array aura_clients;      // +0x514
    army_array aura_sources;      // +0x524
    // The combat AI's per-stack target record, in the original Dreamcast
    // spellings. consider_attack keeps the best enemy, its value and the
    // attack DISTANCE in hexes; getAITargetTime divides that distance by
    // the stack's speed to get turns.
    long AI_expected_damage;               // +0x534
    // Dreamcast records the target as const army*.
    const army* AI_target;                // +0x538
    long AI_target_value;                 // +0x53c
    long AI_target_distance;              // +0x540
    long AI_possible_targets;             // +0x544

    // The creature ids army's own rules test are TCreatureType's
    // (armygrp.h). The retail bodies that fixed each one: ResetRound
    // (0x447120) the Griffin 4 and Royal Griffin 5; add_aura (0x43ea70)
    // the Unicorns 0x18/0x19; AttackWall (0x445d30, Dreamcast 0x4a97c) the
    // Cyclopes 0x5e/0x5f; ComputeAttackerDamageReduction (0x443b90) the
    // Black Dragon 0x53 and the Psychic and Magic Elementals 0x78/0x79;
    // get_multi_head_directions (0x448ab0) the Cerberus 0x2f;
    // get_resurrection_size (0x447330) the Pit Lord 0x33, priced from the
    // Demon 0x30; process_move_then_attack the Harpies 0x48/0x49;
    // SetNextArmy (0x465330) the Wraith 0x3d, Faerie Dragon 0x86 and
    // Enchanter 0x88; can_shoot (0x4428f0) the Ballista 0x92 and Arrow
    // Tower 0x95, which check_obstacle_attacks (0x441f70) also exempts.
};
SIZE(army, 0x548);

// Dreamcast CodeView source lines Army.h:718..881 are out-of-class header
// definitions.  LF_FIELDLIST 0x205b proves this: these declarations are
// interspersed through the class roster while the bodies form this later
// source-line run.

DC_ADDRESS(0x027c78, 0x24)
DC_LOC(718, 3)
inline bool army::can_cast_resurrect() const
    {
        return (armyType == eCreatureArchangel
                || armyType == eCreaturePitLord)
               && sMonInfo.m_hasSpell > 0;
    }

DC_ADDRESS(0x0429c0, 0x34)
DC_LOC(724, 2)
inline int army::GetMorale(unsigned char apply_limits) const
    {
        return apply_limits ? limit(-3, iMorale, 3) : iMorale;
    }

DC_ADDRESS(0x0429f4, 0x34)
DC_LOC(730, 2)
inline int army::GetLuck(unsigned char apply_limits) const
    {
        return apply_limits ? limit(-3, iLuck, 3) : iLuck;
    }

VA(0x00445cd0, 0x38)  // anchor-caller + exact header-inline body
DC_ADDRESS(0x027c9c, 0x30)
DC_LOC(736, 9)
inline int army::OffsetToFront(int direction) const
    {
        if (direction >= 0 && direction <= 2)
            return 1;
        if (direction >= 3 && direction <= 5)
            return -1;
        return facing ? 1 : -1;
    }

    // The older DC helper clears
    // expectedDamage, target, time and value; Complete's find_AI_targets
    // clears target, value, possibleTargets and time in this order, leaving
    // expectedDamage intact.
DC_ADDRESS(0x027ccc, 0x16)
DC_LOC(752, 5)
inline void army::clear_AI_values()
    {
        AI_target = NULL;
        AI_target_value = 0;
        AI_possible_targets = 0;
        AI_target_distance = 0;
    }

DC_ADDRESS(0x04c9ec, 0x20)
DC_LOC(760, 2)
inline bool army::NeedToTurn(int direction) const
    {
        return direction < COMBAT_DIRECTION_COUNT && (facing == 0) != (direction >= 3);
    }

    // Any requested attribute suffices, including a combined trait mask.
    // Native DC public ?Is@army@@QBA_NI@Z proves bool despite the debug
    // type record lowering that result to the unsigned-char primitive.
DC_ADDRESS(0x027ce4, 0xe)
DC_LOC(765, 2)
inline bool army::Is(unsigned attribute) const
    {
        return (sMonInfo.attributes & attribute) != 0;
    }

DC_ADDRESS(0x027cf4, 0x8)
DC_LOC(770, 2)
inline long army::get_AI_expected_damage() const
    {
        return AI_expected_damage;
    }

DC_ADDRESS(0x027cfc, 0x8)
DC_LOC(775, 2)
inline const army* army::get_AI_target() const
    {
        return AI_target;
    }

DC_ADDRESS(0x027d04, 0x8)
DC_LOC(780, 2)
inline long army::get_AI_target_value() const
    {
        return AI_target_value;
    }

DC_ADDRESS(0x027d0c, 0x28)
DC_LOC(785, 2)
inline long army::get_AI_target_time() const
    {
        return get_AI_target_time(GetSpeed());
    }

DC_ADDRESS(0x027d34, 0x8)
DC_LOC(790, 2)
inline long army::get_AI_possible_targets() const
    {
        return AI_possible_targets;
    }

DC_ADDRESS(0x027d3c, 0x8)
DC_LOC(795, 2)
inline int army::get_owning_side() const
    {
        return group;
    }

// DC line 803 records the condition and line 804 the first owning-side
// call. DC's lexical scopes close the if statement before the second call,
// so that call is a return after the if, not a conditional-expression arm.
VA(0x00440140, 0x1F)  // anchor-callee + body identity, retail-only slot
DC_ADDRESS(0x027d44, 0x30)
DC_LOC(800, 5)
inline int army::get_controlling_side() const
    {
        if (spellInfluence[60])
            return 1 - get_owning_side();
        return get_owning_side();
    }

DC_ADDRESS(0x04ca0c, 0x20)
DC_LOC(810, 2)
inline const char* army::GetName() const
    {
        return GetArmyName(armyType, numTroops);
    }

DC_ADDRESS(0x04ca2c, 0x18)
DC_LOC(815, 2)
inline const char* army::GetName(int count) const
    {
        return GetArmyName(armyType, count);
    }

    // SpellID is still represented by its retail-width int domain here.
    // Dreamcast's army.obj and ai.obj call even tiny header inlines out of
    // line, yet only is_valid_caliph_spell calls get_spell_time in army.obj;
    // the is_incapacitated, can_retaliate and get_controlling_side copies
    // read the rows directly. Army members with a DC counterpart therefore
    // read spellInfluence; the getter belongs to the external readers DC
    // records (ai, spells, findpath, path, command, viewarmywindow) and to
    // Complete-only code.
DC_ADDRESS(0x027d74, 0x12)
DC_LOC(820, 2)
inline long army::get_spell_time(int spell) const
    {
        return spellInfluence[spell];
    }

DC_ADDRESS(0x042a28, 0x12)
DC_LOC(825, 2)
inline TSkillMastery army::get_spell_level(int spell) const
    {
        return TSkillMastery(spell_level[spell]);
    }

    // Native DC public ?IsActive@army@@QBA_NXZ proves the bool result.
DC_ADDRESS(0x027d88, 0x14)
DC_LOC(830, 2)
inline bool army::IsActive() const
    {
        return armyType >= 0 && numTroops > 0;
    }

DC_ADDRESS(0x158180, 0x20)
DC_LOC(835, 2)
inline bool army::is_in_aura() const
    {
        return aura_sources.size() > 0;
    }

VA(0x0041f380, 0x27)  // anchor-callee
DC_ADDRESS(0x027d9c, 0x3a)
DC_LOC(840, 4)
inline bool army::IsIncapacitated() const
    {
        return spellInfluence[62] || spellInfluence[70]
               || spellInfluence[74];
    }

DC_ADDRESS(0x027dd8, 0x44)
DC_LOC(847, 4)
inline bool army::can_retaliate(const army& attacker) const
    {
        return !attacker.Is(creatureFreeAttack) && !spellInfluence[70]
               && retaliationCount > 0;
    }

// Complete keeps the recovered incapacity/attribute prefix but replaces
// Dreamcast's final Psychic/Magic Elemental pair with First Aid Tent and
// Ammo Cart.
DC_ADDRESS(0x027e1c, 0x54)
DC_LOC(855, 6)
inline bool army::cannot_attack() const
    {
        return IsIncapacitated() || Is(creatureImmobilized)
               || armyType == eCreatureFirstAidTent
               || armyType == eCreatureAmmoCart;
    }

DC_ADDRESS(0x027e70, 0x1c)
DC_LOC(864, 2)
inline long army::get_adjacent_hex(long direction) const
    {
        return get_adjacent_hex(gridIndex, direction);
    }

DC_ADDRESS(0x04ca44, 0x1c)
DC_LOC(869, 2)
inline long army::get_attack_direction(const army* enemy) const
    {
        return get_attack_direction(gridIndex, enemy);
    }

DC_ADDRESS(0x04ca60, 0x1c)
DC_LOC(875, 2)
inline bool army::LeavesNoBody() const
    {
        return Is(creatureSummoned | creatureSacrificed);
    }

DC_ADDRESS(0x0872f4, 0xa)
DC_LOC(881, 2)
inline bool army::is_in_area_highlight() const
    {
        return is_area_effect_target;
    }
// The WIDE-creature direction ring, byte-read from the hash-verified
// image and self-proving: the two tables are exact mutual inverses
// (0x660878 = {0,1,2,4,5,6,7,3}, 0x660898 = {0,1,2,7,3,4,5,6}), so one
// maps a direction id onto its position around an eight-slot ring and
// the other maps back. That is what lets a two-hex stack's clockwise /
// counter-clockwise neighbours be found with a single +-1 step modulo
// 8 where a one-hex stack needs only +-1 modulo 6: the two WIDE slots
// 6 and 7 do not sit at the end of the ring, they sit between the real
// neighbours (the ring order is 0,1,2,7,3,4,5,6), and the tables exist
// to say where. Read by army::get_clockwise / get_counter_clockwise,
// whose only located expansion is get_multi_head_directions
// (0x448ab0). Names are bootstrap inventions - no roster attests them.
extern long g_wideDirectionRingIndex[COMBAT_DIRECTION_WIDE_LOWER + 1];
extern long g_wideDirectionRingOrder[COMBAT_DIRECTION_WIDE_LOWER + 1];

// The five globals a walk publishes for the redraw, and their NAMES ARE
// THE DREAMCAST LITERAL POOL'S - army::Walk's own SH4 body (dc 0x45254)
// loads ?giWalkingFrom@@3HA / ?giWalkingFrom2@@3HA / ?giWalkingTo@@3HA /
// ?giWalkingTo2@@3HA / ?giWalkingYMod@@3HA in exactly the order retail's
// five stores use, so the pairing is positional AND nominal. The `2`
// pair is the SECOND hex of a two-hex stack and is set to -1 for a
// one-hex one; all four are reset to -1 once the move has been placed.
// They sit immediately below akWideDirectionRingIndex at 0x660878,
// which is the four dwords 0x660868..0x660874 exactly.
extern int giWalkingFrom;
extern int giWalkingFrom2;
extern int giWalkingTo;
extern int giWalkingTo2;
extern int giWalkingYMod;

bool is_valid_caliph_spell(SpellID spell, const army* target);
// 0x447a80 (1065 B), the worker is_valid_caliph_spell tail-jumps to
// and army::can_cast_spell (0x4476c0) also calls. It opens by
// rejecting a target that already carries the spell
// (`target->rounds[spell]`, the +0x198 row base again). The DC build
// has NO row for it - that logic lives inside DC's
// is_valid_caliph_spell and can_cast_spell - so it is a retail-only
// factoring and the NAME BELOW IS A BOOTSTRAP INVENTION, same class as
// get_estimated_damage.
bool isCreatureSpellUsefulOnTarget(int spell, const army* target);

#endif  /* HOMM3_ARMY_H */
