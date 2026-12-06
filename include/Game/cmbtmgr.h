#ifndef HOMM3_CMBTMGR_H
#define HOMM3_CMBTMGR_H

#include <set>
#include <vector>

#include "army.h"
#include "armygrp.h"
#include "basemgr.h"
#include "hexcell.h"
#include "struct.h"
#include "town_type.h"
#include "winmgr.h"

class Bitmap16Bit;
class CNetMsgHandlerPause;
class Bitmap816;
class CSprite;
class hero;
class heroWindow;
class iconWidget;
class textWidget;
class TCombatWindow;
class TPickANumber;
class NewmapCell;
class searchArray;
class town;
struct type_AI_combat_parameters;
struct tagPOINT;
struct type_artifact;

// One segment of an animated lightning bolt.

// The rest is ResetBoltAngle and DrawBolt.
struct SBolt {
public:
    // The four endpoints, clamped by AddBolt into the 800x556 screen
    // (`0..0x31f` on x and `0..0x22b` on y) before they are stored.
    int m_sourceX;
    int m_sourceY;
    int m_destX;
    int m_destY;
    int m_splitFrequency;
    // The CURRENT thickness. AddBolt seeds it from iStartThickness and
    // ResetBoltAngle re-interpolates it toward iEndThickness each step.
    int m_thickness;
    int m_color;
    int m_field1c;
    int m_segmentLength;
    // The pen position, carried in float so the walk can advance by a
    // fractional step; AddBolt seeds both from the (clamped) source.
    float m_x;
    float m_y;
    // The same position rounded to whole pixels - the end of the segment
    // drawn so far, which is what ResetBoltAngle measures the remaining
    // distance from.
    int m_pixelX;
    int m_pixelY;
    // Set when the run is longer than it is tall. AddBolt decides it from
    // `abs(dx) > abs(dy)` for an ordinary bolt, and for the two colours
    // below from whether the source x is strictly inside the screen -
    // those two are drawn as screen-edge flashes, so the shallow/steep
    // choice is made by where the bolt STARTS rather than by its run.
    int m_shallow;
    float m_angle;
    // fAngle plus the progress-weighted distortion ResetBoltAngle adds.
    float m_distortedAngle;
    // "This segment has reached its destination". AddBolt clears it and
    // DrawBolt sets it; DoBolt is what names it - after each drawn pass
    // it walks all live bolts and stops the whole animation only when
    // EVERY one of them has this set, and it skips a bolt's
    // ResetBoltAngle and its split check on the same test.
    int m_atDestination;
    // ResetBoltAngle returns at once while this is set - the "this
    // segment is finished" latch.
    int m_done;
    // Passing the closest approach by more than one pixel ends the bolt.
    int m_closestDistance;
    // The half-width span the thick line is drawn over, recomputed from
    // iThickness every reset: -(t >> 1) to -(t >> 1) + t - 1.
    int m_spanFirst;
    int m_spanLast;
    // The segment's own start, kept while fX/fY walk away from it, and
    // RESTAMPED to the current position every time DoBolt forks a new
    // bolt off this one - that is how a fork throttles the next fork,
    // since the split test measures the manhattan distance from here.
    int m_startX;
    int m_startY;
    int m_startThickness;
    int m_endThickness;
    // The straight-line distance from source to destination, measured
    // once by AddBolt; ResetBoltAngle divides the remaining distance by
    // it to get fProgress.
    int m_totalLength;
    int m_angleDistortMin;
    int m_angleDistortMax;
    // 0 at the source, 1 at the destination.
    float m_progress;
    int m_distortAlways;
};

// SBolt::iColor's SPECIAL values. 0x12d has no arm and no producer.

enum EBoltColor {
    BOLT_COLOR_SPECTRUM = 0x12c,
    BOLT_COLOR_1 = 0x12d,
    BOLT_COLOR_GREEN = 0x12e,
    BOLT_COLOR_SPECTRUM_REVERSED = 0x12f,
    BOLT_COLOR_WHITE = 0x130,
    BOLT_COLOR_CHAIN_LIGHTNING = 0x131
};

// The combat's spell-restriction code, held in combatManager+0x53c0.
// The per-combat initializer writes it exactly once, as -1 or one of
// 0..9 from ten straight-line branches, and clears the two bytes above
// it in the same breath. The only value any decoded reader tests is 2:
// can_cast_spells refuses a CREATURE cast under it while still allowing
// a hero cast.

// FIVE MORE CODES are decoded from the other side, by ai_tactical's
// creature-spell pricers get_ogre_mage_value and get_caliph_value. The
// enumerators are named after that measured EFFECT rather than after
// the battlefield that sets the code; for the record the effects are
// the five spell-affecting special battlefields' published rules, and
// code 2's already-recorded "creature casts refused" is the sixth.
enum ECombatSpellRestriction {
    COMBAT_SPELL_RESTRICTION_NO_CREATURE_SPELLS = 0x2
    ,
    COMBAT_SPELL_RESTRICTION_ALL_EXPERT = 0x1,
    COMBAT_SPELL_RESTRICTION_WATER_EXPERT = 0x6,
    COMBAT_SPELL_RESTRICTION_FIRE_EXPERT = 0x7,
    COMBAT_SPELL_RESTRICTION_EARTH_EXPERT = 0x8,
    COMBAT_SPELL_RESTRICTION_AIR_EXPERT = 0x9
};

enum ECombatGrid {
    COMBAT_GRID_CELLS = 0xbb,
    COMBAT_GRID_ROW_STRIDE = 0x11,
    COMBAT_GRID_LAST_COLUMN = COMBAT_GRID_ROW_STRIDE - 1,
    COMBAT_GRID_ROW_COUNT = COMBAT_GRID_CELLS / COMBAT_GRID_ROW_STRIDE
};

// The combat command domain: what a click on a combat hex means, and with
// it the frame of the combat pointer set that shows it.
// const_attack_northeast opens the six compass sword frames
// SetCombatDirections stores per attack angle, followed by the two
// wide-creature frames (up, down). CBT_ARROW_POINTER is the plain arrow,
// which GetCommand also answers for a hex that is not actionable.
enum type_combat_cursor {
    SELECT_NULL = 0,
    SELECT_MOVE = 1,
    SELECT_FLY = 2,
    SELECT_SPECIAL_ATTACK = 3,
    SELECT_TENT = 4,
    SELECT_ARMY_INFO = 5,
    CBT_ARROW_POINTER = 6,
    const_attack_northeast = 7,
    SELECT_ATTACK = 7,
    const_attack_up = 13,
    const_attack_down = 14,
    SELECT_SPECIAL_ATTACK_BROKEN = 15,
    SELECT_ATTACK_WALL = 16,
    SELECT_FIRST_AID = 17,
    SELECT_SACRIFICE = 18,
    SELECT_TELEPORT = 19,
    SELECT_CREATURE_SPELL = 20,
    SELECT_ENEMY_TENT = 21,
    const_select_tower_info = 22
};

// SetCombatDirections has two approach records per ordinary six-way combat
// direction. These four endpoints are the source's asymmetric tie-break set.
enum ECombatAttackAngle {
    COMBAT_ATTACK_ANGLE_0 = 0,
    COMBAT_ATTACK_ANGLE_5 = 5,
    COMBAT_ATTACK_ANGLE_6 = 6,
    COMBAT_ATTACK_ANGLE_11 = 11,
    COMBAT_ATTACK_ANGLE_COUNT = 12
};

// InitializeArchers confirms the same tiers: Citadel installs the keep;
// Castle adds the two towers.
enum TFortificationLevel {
    eFortificationNone = 0,
    eFortificationFort = 1,
    eFortificationCitadel = 2,
    eFortificationCastle = 3
};

// Row 5's moat columns beside the gate (combatManager::DOOR_GRIDINDEX,
// 0x60, gCastleWallColumns[5]), named from the byte tables they are the
// fifth entry of: 0x5f gMoatColumns[5] and 0x5e gOuterMoatColumns[5].
// HexIsBlocked admits the gate and 0x5f, should_lower_door all three,
// and IsInMoat excludes 0x5f from the moat proper (0x5e from the
// Fortress row) while the bridge is down. Bootstrap names.
enum ECombatGateHex {
    COMBAT_HEX_OUTER_MOAT = 0x5e,
    COMBAT_HEX_GATE_MOAT = 0x5f
};

// The battlefield holds two sides of 21 army slots (20 used -
// ResetHitByCreature clears exactly 20 per side - plus one spare making the
// 0x6ee8 side stride). The combat action codes combatManager::giNextAction
// carries (the network command's m_nextAction): ProcessNextAction's
// twelve-entry switch dispatches 1..12.
//   - army::berserk_attack stores 6 on both of its melee paths and 12 on the
//     path where it gives up, and fills the (giNextActionExtra,
//     giNextActionGridIndex) pair "(where I go, what I hit)" - 6 is the
//     move-and-strike action
//   - army::GoBerserk stores 7 for a ballista, an arrow tower or a stack
//     with shots left, and 12 when the target list comes back empty
//   - ai_tactical's consider_teleport accepts a teleport only while the code
//     is 6
//   - command.cpp's handlers store the hero cast 1 and the creature cast 10,
//     and its own constants name the other rungs (move 2, defense 3, retreat
//     4, surrender 5, wait 8, catapult 9, first-aid cure 11): the full
//     thirteen-member enum here moves combatManager::GetCommand, so only the
//     rungs read outside command.cpp are enumerators.
enum ECombatAction {
    COMBAT_ACTION_CAST_SPELL = 1,
    COMBAT_ACTION_ARMY_MELEE_ATTACK = 6,
    COMBAT_ACTION_ARMY_SHOOT_ATTACK = 7,
    COMBAT_ACTION_ARMY_CAST_SPELL = 10,
    COMBAT_ACTION_SKIP_TURN = 12
};

// Per-castle hex-index table: InCastle divides the hex by 0x11 (the row
// stride) and compares against the row's wall column.
extern const unsigned char wallCell[];

class combatManager : public baseManager {
public:
    // CombatAreaLimits_Visible has no independently identified Complete
    // storage; ScreenLimits is owned by heroWindowManager and is not an
    // alias for that older declaration.
    static const SLimitData CombatAreaLimits;
    static const unsigned char moatCell[COMBAT_GRID_ROW_COUNT];
    static const unsigned char moat2Cell[COMBAT_GRID_ROW_COUNT];

    // moatCell and moat2Cell: the moat column of each row, one hex left
    // of wallCell, and the Fortress's second ring one hex further left.
    static const unsigned char leftCell[COMBAT_GRID_ROW_COUNT];
    static const float CombatSpeedMod[3];
    static const SLimitData s_visibleCombatAreaLimits;

    // range_attack uses this five-argument overload to center the Magog
    // effect before animating it.
    bool ScrollTo(int x, int y, bool draw, bool doscroll_x, bool doscroll_y)
    {
        return ScrollTo(SLimitData(x, y, x + 1, y + 1), draw,
                        doscroll_x, doscroll_y);
    }

    bool ScrollTo(int x, int y, int width, int height, bool draw,
                  bool doscrollX, bool doscrollY);
    static const SLimitData GridAreaLimits;
    static const SLimitData DrawbridgeLimits;
    static const SLimitData LeftHeroLimits;
    static const SLimitData RightHeroLimits;
    static const SLimitData MainBuildingLimits;
    static const SLimitData UpperTowerLimits;
    // LowerDoor draws each step from DOOR_UP to DOOR_DOWN. DamageWall
    // stores DOOR_BROKEN.
    enum TDoorStatus {
        DOOR_BROKEN = 0,
        DOOR_DOWN = 1,
        DOOR_DOWN_1 = 2,
        DOOR_UP = 3
    };

    // Command's get_tower_string takes this type by value.
    enum TWallSection {
        eWallSectionDoor = 0,
        eWallSectionDoorRope = 1,
        eWallSectionMoat = 2,
        eWallSectionMoatLip = 3,
        eWallSectionBackWall = 4,
        eWallSectionUpperTower = 5,
        eWallSectionUpperWall = 6,
        eWallSectionUpperButtress = 7,
        eWallSectionMidUpperWall = 8,
        eWallSectionGate = 9,
        eWallSectionMidLowerWall = 10,
        eWallSectionLowerButtress = 11,
        eWallSectionLowerWall = 12,
        eWallSectionLowerTower = 13,
        eWallSectionMainBuilding = 14,
        eWallSectionMainBuildingCover = 15,
        eWallSectionLowerTowerCover = 16,
        eWallSectionUpperTowerCover = 17,
        kNumWallSections = 18
    };
    struct TObstacleInfo {
        unsigned short m_terrainMask;
        unsigned short m_specialTerrainMask;
        unsigned char height;
        unsigned char width;
        unsigned char numSquares;
        bool underlay;
        signed char sOffsets[8];
        const char* FileName;
    };

private:
    // The combat hero animations, indexed [townType][sex].
    struct SCmbtHero {
        const char* SpriteName;
        int castX;
        int castY;
        int castFrame;
    };
    static const SCmbtHero sCmbtHero[][2];
    static const TObstacleInfo ObstacleInfo[];
    static const TObstacleInfo QuicksandInfo[];
    static const TObstacleInfo LandMineInfo[];
    static const TObstacleInfo WallObstacleInfo[];
    // One 68-byte elevation-overlay catalogue.
    struct SElevationOverlay {
        unsigned short terrainMask;
        unsigned short m_specialTerrainMask;
        int x;
        int y;
        short blockedSquares[25];
        const char* FileName;
    };
    static const SElevationOverlay sElevationOverlay[34];

public:
    struct TWallTraits {
        short x;
        short y;
        short hex;
        const char* filenames[5];
        const char* name;
        short hitpoints;
    };

private:
    static TWallTraits akWallTraits[kNumTownTypes][kNumWallSections];

public:
    enum {
        // The moat row of a town's eighteen wall records: LoadIcons suppresses
        // exactly this row's five icons for Stronghold under the pre-expansion
        // ruleset, and the static table's row 2 is the SgCsMoat.pcx group.
        WALL_TRAITS_ROW_MOAT = 2
    };
    enum {
        MAX_COMBAT_ARMIES = 20,
        MAX_WALL_LEVELS = 5,
        NUM_SIDES = 2,
        INVALID_HEX_INDEX = -1,
        // DrawFrame's passes DP_MIN .. DP_MAX (walls, corpses and
        // obstacles first) and each army's iDrawPriority by animation,
        // walking up 3 .. walking down 7. DrawOccupant draws every
        // occupant for DP_ALL and skips the moat redraw for a stack
        // walking down.
        DP_MIN = 0,
        DP_WALLS = 0,
        DP_DEAD_ARMIES = 1,
        DP_OBSTACLES = 2,
        DP_WALKING_UP = 3,
        DP_NORMAL = 4,
        DP_WINCING = 5,
        DP_ATTACKING = 6,
        DP_WALKING_DOWN = 7,
        DP_MAX = 7,
        DP_ALL = 8,
        // The war-machine hexes: the catapult stands at 119, attacker
        // only; ballista, first-aid tent and ammo cart left and right.
        LEFT_AMMOCART_GRIDINDEX = 18,
        RIGHT_AMMOCART_GRIDINDEX = 32,
        LEFT_BALLISTA_GRIDINDEX = 51,
        RIGHT_BALLISTA_GRIDINDEX = 67,
        LEFT_CATAPULT_GRIDINDEX = 119,
        RIGHT_CATAPULT_GRIDINDEX = 135,
        LEFT_FIRSTAID_GRIDINDEX = 153,
        RIGHT_FIRSTAID_GRIDINDEX = 169,
        // The hero-portrait and tower pseudo-hexes GetGridIndex answers
        // with when the cursor is over a hero panel or a tower rather
        // than the field. RightClick pairs the generals with a side:
        // 0xfc opens heroes[0]'s panel and 0xfd heroes[1]'s, which is
        // also the order the four screen hit rectangles are tested in.
        LEFT_GENERAL_GRIDINDEX = 0xfc,
        RIGHT_GENERAL_GRIDINDEX = 0xfd,
        MAIN_BUILDING_GRIDINDEX = 0xfe,
        UPPER_TOWER_GRIDINDEX = 0xff,
        LOWER_TOWER_DRAW_GRIDINDEX = 0xfb,
        LOWER_WALL_RIGHT_GRIDINDEX = 200,
        // The gate's row and hex. SetupAndLoadObstacles compares the row
        // directly: it lays a mine in every moat row of a Tower except
        // this one, testing the row index before loading gMoatColumns.
        DRAWBRIDGE_HEX_Y = 5,
        DOOR_GRIDINDEX = 0x60,
        // The idle time before a combat hero fidgets (CycleCombatScreen).
        COMBAT_HERO_FIDGET_TIME = 4500,
        BASE_COMBAT_ANIMATION_PERIOD = 50
    };
    // One placed obstacle. Slot 0 holds a polymorphic object
    // RemoveObstacle virtual-calls and then clears - left padded until
    // that class is modelled.
    struct TObstacle {
    public:
        CSprite* sprite;
        const TObstacleInfo* info;
        unsigned char grid_index;
        signed char owner;
        unsigned char is_visible;

        bool IsVisible(int side) const
        {
            return side == owner || is_visible;
        }
        int damage;
        int duration;
        TSpellEffectID dispel_effect;
    };
    typedef std::vector<TObstacle> TObstacleVector;
    struct TWallTarget {
        short target_hex;
        short blocked_row;
        short hit_x;
        short hit_y;
        TWallSection wall;

        int get_blocked_hex() const
        {
            if (blocked_row != -1)
                return wallCell[blocked_row];
            return -1;
        }
    };
    static const TWallTarget wallTargets[kNumWallTargets];
    // One of the three defending-town archer positions. DamageWall uses
    // armySlot from each row when the corresponding tower is destroyed.
    struct TArcher {
        TCreatureType type;
        TResourceHandle<CSprite> Sprite;
        TResourceHandle<CSprite> Missile;
        int X;
        int Y;
        int Facing;
        int Sequence;
        int Frame;
        int m_armySlot;
    };
    enum TArcherID {
        eArcherMainBuilding = 0,
        eArcherLowerTower = 1,
        eArcherUpperTower = 2,
        kNumArchers = 3
    };
    struct TArcherTraits {
        TCreatureType CreatureType;
        int MainBuildingX;
        int MainBuildingY;
        int LowerTowerX;
        int LowerTowerY;
        int UpperTowerX;
        int UpperTowerY;
        const char* MissileName;
    };
    // InitializeArchers' two simultaneously live resource locals.
    struct TArcherLoadState {
        CSprite* m_sprite;
        const char* m_spriteName;
    };
    CNetMsgHandlerPause* netMsgHandlerPause;
    // The pending AI order, written as a (code, hex) pair. move_toward
    // sets the code to 2 the moment a path exists, raises it to 8 when
    // waiting still looks better than the hex it settled on, and finally
    // forces `consider_waiting? 8: 3` whenever the hex it settled on is
    // the stack's own. The hex slot starts at the stack's own gridIndex
    // and is overwritten with each accepted step - and the same body
    // compares it back against gridIndex, so it is a combat cell index,
    // not a pointer.
    int giNextAction;
    // The order's FIRST hex slot. berserk_attack writes the acting stack's
    // own gridIndex here when the target is already adjacent and the next
    // step of the path when it is not, with giNextActionGridIndex taking
    // the target's hex in both cases - so the pair is (where I go, what I
    // hit).
    int giNextActionExtra;
    int giNextActionGridIndex;
    int giNextActionGridIndex2;
    unsigned char iLastDrawGridShade[COMBAT_GRID_CELLS];
    unsigned char iCurDrawGridShade[COMBAT_GRID_CELLS];
    // 187 combat cells, stride 0x70.
    hexcell cell[COMBAT_GRID_CELLS];  // ends 0x5394
    // PlaceAllObstacles shifts one by this dword while m_magicTerrain is -1;
    // it is the current combat terrain selector for the catalogue mask.
    int combatTerrain;
    // GetBackgroundName resets these two dwords after selecting the image.
    // Their wider animation roles await decoded readers/writers.
    int combatFringe;
    int iCombatCycleType;
    // Selected large-obstacle catalogue id, written by PlaceLargeObstacle.
    int iElevationOverlay;
    // The drawbridge state (TDoorStatus). LowerDoor stores UP, DOWN_1,
    // DOWN through it one frame at a time; RaiseDoor gates on DOWN;
    // HexIsBlocked, should_lower_door and IsInMoat all gate on UP.
    int iDoorStatus;
    // "This combat has a moat at all": IsInMoat answers 0 outright
    // while this byte is clear, before it looks at any row.
    bool bMoatOn;
    // "This combat has a SECOND moat row": searchArray::set_moat stamps
    // the eleven hexes of the second table, and later re-opens that
    // table's gate hex, only while this byte is set - always nested
    // inside the bMoatOn test above.
    bool moatIsWide;
    // Open constructs all three saved-screen buffers through the
    // Bitmap16Bit(w, h) constructor, allocating 0x38 bytes each.
    Bitmap16Bit* SaveScreenPreGrid;
    // army::Fly calls Bitmap16Bit::Draw on this slot once per animation
    // frame, blitting the clean battlefield back over the previous
    // frame's extent - so it is the combat back-buffer, not a bare
    // polymorphic object. Close still deletes it through the same
    // slot-0 virtual destructor either way.
    Bitmap16Bit* SaveScreenPostGrid;
    Bitmap16Bit* combatMouseBackground;
    // CombatSystemOptions clears this dword after the modal dialog closes.
    int bBackgroundDrawn;
    // Adventure-map cell under the battlefield. DetermineCombatTerrain
    // reads its terrain, object and special-terrain state.
    NewmapCell* EventCell;
    // can_cast_spells refuses a CREATURE cast (hero_spell clear) while
    // this word reads 2, and refuses every cast at all while the byte
    // below is set. Both names await a writer.
    int m_magicTerrain;
    bool OnAntiMagicGarrison;
    bool IsSurrounded;
    // GetBackgroundName selects CmBkDeck.pcx while this byte is set.
    bool OnBoats;
    char OnBeach[0x1];
    // The defending town. DetermineCombatTerrain calls its
    // GetNativeTerrain method; RaiseDoor and IsInMoat independently
    // read the faction byte at town+4.
    town* combatTown;
    // The two combat heroes, indexed by side: can_cast_spells indexes
    // heroes[side] for the spellbook test and then walks both slots for
    // the Orb of Inhibition, and army::get_controller / army::get_owner
    // do the same lookup off gpCombatManager, with and without the
    // hypnotize flip.
    hero* Heroes[NUM_SIDES];
    int iSideSpellPower[NUM_SIDES];
    // A per-side latch berserk_attack raises, indexed by SIDE as a
    // byte, on exactly one path: when a berserked stack's chosen target
    // turns out to be on its OWN side. Name awaits a writer.
    unsigned char PlayDoh[NUM_SIDES];
    // Three more per-side byte pairs, all cleared together by
    // InitNonVisualVars in the order (0x53e0, 0x53e1), (0x53e2,
    // 0x53e3), (0x53dc, 0x53dd), (0x53de, 0x53df) - each pair written
    // HIGH slot first, which is the `x[0] = x[1] = 0` chained form. No
    // reader is decoded for any of them.
    unsigned char PlayYeah[NUM_SIDES];
    unsigned char DohPlayedThisRound[NUM_SIDES];
    unsigned char YeahPlayedThisRound[NUM_SIDES];
    // The two combat heroes' battlefield animation, indexed by side.
    // LoadIcons loads cmbtHero from the hero's sCmbtHero row and
    // cmbtHeroFlag from CmFlagL/CmFlagR.def and clears the frame pair;
    // DrawFrame and ComputeMaxExtent pass each sprite, frame type and frame
    // index to DrawCombatHero, and CycleCombatScreen advances them.
    int cmbtHeroFrameType[NUM_SIDES];
    int cmbtHeroFrameIndex[NUM_SIDES];
    int cmbtHeroDataSet[NUM_SIDES];
    unsigned long cmbtHeroLastFidgetTime[NUM_SIDES];
    CSprite* cmbtHero[NUM_SIDES];
    CSprite* cmbtHeroFlag[NUM_SIDES];
    int cmbtHeroFlagFrame[NUM_SIDES];
    SLimitData sCmbtHeroLimitData[NUM_SIDES];
    SLimitData sCmbtHeroFlagLimitData[NUM_SIDES];
    // Per-side spells observed during combat and eligible for Eagle Eye.
    std::set<SpellID> EagleEyeSpellLearned[NUM_SIDES];
    // Per-stack "this stack has already been affected" marks, indexed
    // [combatSide][army slot]. THREE independent readings agree on the
    // shape:
    //   * ClearEffects wipes it as ten dwords.
    //   * SetMassSpellInfluence writes a 1 per stack that took the spell,
    //     walking a row pointer that advances 0x14 per SIDE and is indexed
    //     by the army slot - which gives the [2][20].
    //   * ai_tactical's get_chain_lightning_value raises before asking
    //     GetNextChainLightningTarget for the next hop - same indexing.
    // Named generally rather than for chain lightning: the mass-spell
    // writer and the chain-lightning writer both use it. Every source
    // caller of ShowMassSpell supplies this member, whose stores are 0 or
    // 1.
    bool ArmyEffected[NUM_SIDES][MAX_COMBAT_ARMIES];
    // SetupCombat stamps them with game::IsHuman and game::IsLocalHuman of
    // the side's player, and with 0 for a side without one. On the easiest
    // difficulty the combat AI skips part of its lookahead, except while it
    // fights for a human side.
    unsigned char IsHuman[NUM_SIDES];
    unsigned char IsLocalHuman[NUM_SIDES];
    // The adventure-map player ids behind the two combat sides.
    int iPlayer[NUM_SIDES];
    // Per-side latch for the start-of-combat artifact casts: SetupCombat
    // raises it for both sides, and SetNextArmy casts the Angelic
    // Alliance's Prayer and the Armor of the Damned's four curses at the
    // side's first turn and then clears it.
    unsigned char m_artifactCastPending[NUM_SIDES];
    unsigned char m_hasAngelicAlliance[NUM_SIDES];
    // Per-side "this side's hero has already cast this round" latch:
    // DoCommand refuses to open the spell book, and shows genrltxt
    // entry 129 instead, while the acting side's word is set and
    // DebugNoSpellLimit is clear.
    int bSpellsCast[NUM_SIDES];
    // Live stack count per side; every ai_tactical walk of armies[side]
    // bounds itself with it.
    int numArmies[NUM_SIDES];
    // The two persistent army groups combat was initialized from.
    // RaiseSkeletons indexes this pair by side and tries to merge the
    // post-combat raised stack into the selected group.
    armyGroup* ArmyGroups[NUM_SIDES];
    army Armies[NUM_SIDES][21];
    // C1XX numbers member handles from the declarator count; retyping a
    // pad in place does not. The per-side pair InitNonVisualVars' closing
    // walk raises when a side owns at least one stack with
    // army::OnNativeTerrain set.
    unsigned char OnNativeTerrain[NUM_SIDES];
    // Per-side dword SetupCombat initialises to 30000 (0x7530) for both
    // sides, in the same loop as playerIds and m_artifactCastPending.
    int m_turnSinceLastEnchanter[NUM_SIDES];
    // Two dwords InitNonVisualVars sets to -1. A PER-SIDE PAIR, by
    // combatManager:: SummonElemental - so the two dwords are one row
    // indexed by SIDE, exactly like the six other per-side pairs this class
    // already carries, and not two unrelated ordinals.
    int SummonedElemental[NUM_SIDES];
    unsigned char SideRetreated[NUM_SIDES];
    unsigned char SideSurrendered[NUM_SIDES];
    // Read as a full dword by is_computer_action and paired there with
    // the gbGoSolo byte: when that byte is set and this slot is non-zero
    // the acting stack is computer-driven no matter whose side it is on,
    // whatever the per-machine options say.
    int gbThisNetHasControl;
    // The stack whose turn it is, as a (side, slot) pair into armies:
    // should_attack_now forms armies[actingSide][actingSlot] with the
    // flattened index actingSide*21 + actingSlot and then excludes that
    // stack from both of its censuses.
    int currArmyGroup;
    int currArmyIndex;
    // The side whose stack is acting: get_hex_attack_value rejects a
    // neighbour whose army::group equals it.
    int currControl;
    // The automation-preference gate. is_computer_action reads this
    // dword before every one of the four preference fields it consults
    // in gConfig (combatCatapult for the catapult, combatBallista for
    // the ballista and the arrow tower, combatFirstAidTent for the tent,
    // combatAutoCreatures for every other stack) and only honours the
    // preference while it is non-zero. Name is an address ordinal.
    int autoCombatOn;
    // The stack wearing the selector, the outline army::DrawToBuffer draws in colour
    // 0x60 and CycleCombatScreen marks. CheckChangeSelector puts it on the current
    // stack, TurnOffSelector takes it off, and army::simple_move lifts it while a
    // stack moves and puts it back on the mover on every exit.
    army* m_selectorArmy;
    // The earlier reference mapping called them selectorOn/selectorIndex
    // and shifted the following names.
    bool highlighterOn;
    int highlighterIndex;
    int lastCellIndex;
    int lastMoveToIndex;
    int lastCommand;
    int combatCommand;
    unsigned char CastleAttackDone;
    // LoadSpellEffect disposes/refills the sprite and caches the effect
    // ID.
    CSprite* gCurLoadedSpellIcon;
    int gCurLoadedSpellEffect;
    int gCurSpellEffectFrame;
    // HexIsBlocked and door routing use the same tier that selects the
    // defending town's wall targets.
    TFortificationLevel fortificationLevel;
    // Cleared by InitNonVisualVars at full width. Ordinal.
    int bBattleOver;
    TCombatWindow* mainWindow;
    int bCombatShowIt;
    iconWidget* iconWidgetWL[25];
    textWidget* textWidgetWL[25];
    // SetCombatDirections fills twelve direction/hex pairs here.
    int m_combatDirections[2][12];
    // CheckSetMouseDirection caches the current combat cursor frame here and
    // only calls mouseManager::SetPointer when the selected direction maps to
    // a different frame.
    int last_attack_cursor;
    int iTtlCombatDirections;
    int iBackgroundFrame;
    // Twenty bytes per side. army's death path raises it, with
    // bSomeCreaturesVanish, only when LeavesNoBody(); otherwise the stack
    // becomes a corpse in its hex. Both of MakeCreaturesVanish's walks test
    // it. PowEffect, ResetRound, Armageddon and ShowMassSpell clear both
    // before their death sweep and run MakeCreaturesVanish when
    // bSomeCreaturesVanish is set.
    unsigned char bCreatureVanish[NUM_SIDES][MAX_COMBAT_ARMIES];
    bool bSomeCreaturesVanish;
    // The battlefield background image name. SetupCombat caches
    // GetBackgroundName()'s answer here as its very last act.
    const char* cBkgName;
    // Adjacency table [cell][direction] of int16 cell indexes (-1 =
    // off-grid); path.cpp's whole direction system reads it. Slots
    // 6/7 are resolved to real directions by facing first.
    struct adjacency_array {
        short adjacent[COMBAT_DIRECTION_COUNT];
    };
    adjacency_array gAdjacentIndex[COMBAT_GRID_CELLS];
    bool SaveBiggestExtent;
    int LimitToExtent;
    int ComputeExtentOnly;
    // The inclusive drawing extent is also replaced with the fixed bounds
    // before a drawbridge animation.
    SLimitData Extent;
    // Set to 3 by InitNonVisualVars, out of the same register as
    // field_5418. Ordinal.
    int winner;
    // Pending post-combat raised stack. RaiseSkeletons first attempts
    // this pair unchanged, then promotes the creature and converts the
    // count at a two-for-three ratio if the destination group is full.
    int SkeletonsCreated;
    TCreatureType skeleton_type;
    // CmNumWin.pcx, the box army::DrawToBuffer draws a stack's troop
    // count in.
    Bitmap816* NumberWindow;
    TObstacleVector Obstacles;
    // Placement-phase latch: FindPath/ValidPath forward it into
    // FindCombatPath's in_placement_phase and lift the speed limit
    // to 99 while it is set. Main sets it, and the value is forwarded
    // directly to the bool SeedCombatPosition/FindCombatPath flags.
    bool InPlacementPhase;
    // Cleared by Open just before the acting pair is stamped. Ordinal.
    long turn_number;
    int BattleTacticsAdvantage;
    // Second half of DoCommand's spell-book gate: the dialog only fires
    // while bSpellsCast[currentSide] is set AND this byte is clear, so it
    // reads as a "casting restriction lifted" latch.
    bool DebugNoSpellLimit;
    // Its two neighbours, cleared with it in one run by
    // InitNonVisualVars. Ordinals.
    bool DebugShowHiddenObjects;
    bool DebugShowBlockedHexes;

private:
    TArcher Archers[kNumArchers];

    static const TArcherTraits ArcherTraits[kNumTownTypes];

    // "Move order is reversed for this combat": find_move_order reads
    // it through the gpCombatManager GLOBAL - not through its own
    // `this` - and, when it is set, keys every stack that is not
    // already flagged with the NEGATED speed, which turns the
    // descending sort into an ascending one. move_toward is the second
    // reader. Army-slot indexes for the main building, lower tower and
    // upper tower defenders. DamageWall reads one selected slot when
    // the corresponding target falls and marks that stack removed.
    bool in_second_phase;

    // The DEFENDING hero's combat snapshot, taken by InitNonVisualVars
    // before the town's own bonuses are applied: stats[0] and stats[1]
    // clamped to [0, 99], stats[2] clamped to [1, 99] - spell power is
    // never zero - and the mana word widened. All four are zeroed when
    // there is no defending hero.
    int OriginalAttackSkill;
    int OriginalDefenseSkill;
    int OriginalPowerSkill;
    int original_mana;
    // SetupAndLoadObstacles fills the whole level array; the last three
    // rows are the arrow towers/keep. DrawWall indexes the image table by
    // wall_frame; DamageWall switches that frame between the standing and
    // destroyed art.
    Bitmap816* wallImages[kNumWallSections][MAX_WALL_LEVELS];
    int wallLevel[kNumWallSections];
    int wall_frame[kNumWallSections];

    // The battle's packed adventure-map coordinate. GetBackgroundName
    // passes it by value to advManager::MoreTreesNear.
    type_point map_point;

    // ccellgrd.pcx and ccellshd.pcx, the hex grid outline and the cell
    // shade LoadIcons loads with NumberWindow.
    Bitmap816* CombatCellGrid;
    Bitmap816* CombatCellShaded;
    int ObstacleAnimationFrame;
    // Marked drawables contribute to the next limited repaint extent;
    // ResetLimitCreature clears these flags before that set is rebuilt.
    unsigned char bCreatureEffect[NUM_SIDES][MAX_COMBAT_ARMIES];
    unsigned char bHeroEffect[NUM_SIDES];
    unsigned char bFlagEffect[NUM_SIDES];
    unsigned char bArcherEffect[3];

    bool auto_retreat_on;
    bool any_action_taken;

public:
    unsigned char m_obstacleAttackVisited[COMBAT_GRID_CELLS];

    combatManager();
    bool IsWinner(int this_side) const;
    bool CombatIsOver() const;
    void ResetHitByCreature();
    void SetCombatViewArmy(int iNewCombatViewArmy);
    void GetHexXY(int hex, int& x, int& y);
    int ValidAttackHex(int hex);
    void HighlightHex(int hex);
    void HighlightHex(int x, int y);
    static TWallTargetId GetTargetWallIndex(int grid_index);
    void DamageWall(TWallTargetId target_wall, int damage);
    int GetGridIndex(int x, int y) const;
    static bool InCastle(int index);
    static bool LeftOfMoat(int index);
    // The SGTWDEF explosion frame army::attack_wall lets play before it
    // lands the DamageWall - the wall visibly breaks mid-animation, not
    // on the last frame.
    enum { WALL_EXPLOSION_HIT_FRAME = 0x5 };
    bool enemy_is_adjacent(const army* current_army, int grid_index,
                         const army* excluded) const;
    bool is_adjacent(int first, int second) const;
    void ViewArmy(army* thisArmy, int isQuickView);
    void RemoveArmyFromGrid(const army& a);
    void PlaceArmyInGrid(const army& a, int hex);
    void InitiateSpell(SpellID spellToCast, int creatureSpell);
    bool place_obstacle(int obstacle_id);
    void beginObstacleTraversal(army* stack);
    bool checkObstacleAttacks(army* thisArmy, bool isWalking);

    void Close();
    void InitializeArchers();
    void UpdateArmyLuckAndMorale();
    void DoVictory(int winningGroup);
    void LootDeadHero(int side,
                      std::vector<type_artifact>& looted_artifacts);
    void CalculateGainedExperience(int side, int* experience_gained);
    bool check_fire_wall(long hex, army* current_army, bool is_walking);
    bool check_landmine(long hex, army* current_army, bool is_walking);
    bool should_lower_door(army* this_army, long hex) const;
    int CheckApplyBadMorale(int group, int index);
    void CheckApplyGoodMorale(int group, int index);
    int ExperienceValueOfStack(int whichGroup);
    void MakeCreaturesVanish();
    bool IsQuickCombat() const;

private:
    void FreeArmies();

public:
    void SpellEffect(int effect, int hex, int iDelay,
                     bool leave_last_frame);
    void SpellEffect(int effect, army* target_army, int iDelay,
                     bool bDoWince);
    void MassSpellEffect(int, army*, int, bool);
    void MarkCreatureEffect(int group, int index)
    {
        if (Armies[group][index].armyType == eCreatureArrowTower)
            markTowerForEffect(&Armies[group][index]);
        else
            bCreatureEffect[group][index] = 1;
    }
    void RaiseDoor();
    void TestRaiseDoor();
    void LowerDoor();
    void ShootMissile(int startX, int startY, int destX, int destY,
                      const float* angles, const CSprite* missile);
    void ShootAnimatedMissile(int startX, int startY, int destX, int destY,
                              int nsprites, const float* angles,
                              const char* const* file_names);
    // The three missile animators.
    void ShootBallisticMissile(int startX, int startY, int destX, int destY,
                               const CSprite* missile);
    bool ShotIsNotOptimal(const army* attacker,
                                   const army* defender) const;
    unsigned char ShotIsThroughWall(const army* shooter, int sourceIndex,
                                    int destIndex) const;
    bool InLineOfSight(int sourceIndex, int destIndex) const;
    static void GetMissileStartingPosition(int army_type, int x, int y, int facing,
                                          int dest_x, int dest_y,
                                          const CSprite* missile, int* start_x,
                                          int* start_y, int* army_dir,
                                          int* missile_frame);
    bool HexIsBlocked(int index) const;
    bool is_affected(const army*) const;
    bool IsInMoat(int hex, int* index);

private:
    void LoadIcons();
    void FreeIcons();
    bool DoorCanBeLowered() const;

public:
    bool applyMoatDamage(int hex, army* stack,
                                bool playSound);
    int Open(int newPriority);
    void InitNonVisualVars();
    void SetupAndLoadObstacles();
    void DetermineCombatTerrain();
    const char* GetBackgroundName();
    void GenerateMap();
    void CombatSystemOptions();
    void PlaceObstacle(const TObstacle& obstacle, int id, int hex,
                       unsigned attributes);
    void RemoveObstacle(int index);
    void PlaceAllObstacles();

private:
    void SetupAdjacencyArray();
    void UpdateArmyGroup(int whichSide);

public:
    int PlaceLargeObstacle(unsigned terrain_mask,
                           unsigned specialTerrainMask);
    static bool LoadWallTraitsTable();
    void RaiseSkeletons(int side);
    void LearnSpellFromEagleEye(int side);
    void ResetLimitCreature();
    void SetupGridForArmy(const army* thisArmy);
    int UpdateGrid(int bPostGridIsClean, int bSetupGrid);
    void DrawBackground();
    void UpdateCombatArea();
    bool HandleCombatPlayerDrop(unsigned long dpid, message& msg);

private:
    bool is_computer_action();

public:
    void UpdateMouseGrid(int iNewMouseGridIndex, std::vector<long>& hexes,
                         bool forceUpdate);
    void UpdateMouseGrid(int iNewMouseGridIndex, int bAllowDuringAction);
    void UpdateCombatArea(const SLimitData& area);
    void UpdateCombatArea(int x, int y, int width, int height);
    bool ScrollTo(SLimitData extent, bool draw,
                  bool doscrollX, bool doscrollY);
    void DrawFrame(bool update,
                   bool bLimitCreatureEffect,
                   bool bLimitDraw, int iDelay,
                   bool bRefreshBackground,
                   bool bDoDelayTil);
    int DrawArcher(const CSprite* sprite, int sequence, int frame,
                   int x, int y, SLimitData* limits,
                   bool isFlipped, bool colorRow);

    static bool ValidHex(int iHex)
    {
        return iHex >= 0 && iHex < COMBAT_GRID_CELLS;
    }
    void do_animations();
    void CycleCombatScreen();
    int DrawCreature(const CSprite* sprite, int sequence, int frame,
                     int x, int y, struct SLimitData* limitData,
                     int id, bool isFlipped, int iColor);
    int DrawCreatureAlpha(const CSprite* sprite, int sequence, int frame,
                          int x, int y, SLimitData* psLimitData,
                          bool isFlipped, int iColor);
    int DrawCombatHero(const CSprite* sprite, int sequence, int frame,
                       int x, int y, SLimitData* psLimitData,
                       bool isFlipped);
    int DrawSpriteObject(const CSprite* sprite, int frame, int x, int y,
                         bool isFlipped);
    int DrawSpellEffect(const CSprite* sprite, int frame, int x, int y,
                        bool isFlipped, bool isAlpha);
    int DrawWall(const Bitmap816* image, int x, int y, int w, int h,
                 int dx, int dy);
    int DrawObject(const Bitmap816* image, int x, int y);
    int DrawObstacle(const hexcell& c);
    int DrawMoatOverlay(int index);
    void DrawOccupant(int index, int iDrawPriority, int bNumBoxOnly);
    void DrawDeadOccupants(int index);
    void DrawWallAt(int hex_index, int dx);
    void DrawObstacleAt(int hex_index);
    int DrawCreatureAndHeroSubwindows();

private:
    void ComputeExtent(const CSprite* sprite, int sequence, int frame,
                       int x, int y, SLimitData* psLimitData, int isFlipped,
                       bool SaveBiggestExtent);

public:
    // CastSpell calls this boundary while placing Fire Wall segments.
    enum ESpellWallRowOffset {
        SPELL_WALL_SECOND_ROW = 2
    };
    int GetSpellWallHex(int base_index, int row_offset, int side);
    void CheckChangeSelector();
    void CheckChangeHighlighter(int current_index);
    void TurnOffSelector(bool draw_it);
    void TurnOffHighlighter(bool draw_it);
    void SetCombatGrid(int bCombatShowEntireGrid, int bCombatShowMouseHex, int iCombatGridLevel,
                       bool draw_it_now);
    friend void army::range_attack();

private:
    // Complete instead receives the victim's army slot.
    void KeepAttack(int iTowerPos);

public:
    void chooseArrowTowerAction();
    // The arrow tower's target selector.
    int ChooseBallistaTarget(int target_group, int attack_skill,
                             int average_damage);
    void cheatKillSide(int side);
    void checkRebirth();
    bool can_cast_spells(long side, bool hero_spell) const;
    long compute_fire_shield_damage(long damage, const army* attacker,
                                    const army* target,
                                    long target_hits) const;
    void damage_message(const char* attacker, long attacker_qty,
                        long damage, const army* defender,
                        long deaths);
    void find_move_order(army_array* result);
    long get_total_combat_value(long side, long lowest_attack,
                                long lowest_defense,
                                bool include_cripples) const;
    CSprite* LoadSpellEffect(int effect);

private:
    bool choose_to_run(const army* our_army,
                                const long* enemy_attacks,
                                const searchArray* search_array);
    long get_attack_change(const army* current_army, const army* enemy,
                           type_AI_combat_parameters& data);
    void mark_firewalls(const army* current_army, long* enemy_attacks,
                        type_AI_combat_parameters& estimate);
    bool move_toward(const army* current_army, long target_hex,
                              const long* enemy_attacks,
                              bool consider_waiting);

public:
    void markMoat(const army* currentArmy, long* enemyAttacks,
                   type_AI_combat_parameters* estimate);
    bool choose_cyclops_action(long best_value, long side,
                                        type_AI_combat_parameters& estimate);

private:
    bool choose_creature_spell(const army* current_army,
                                        long& best_value,
                                        type_AI_combat_parameters& estimate);
    bool choose_melee_target(const army* current_army,
                           bool teleport,
                           long& action_value,
                           type_AI_combat_parameters& estimate);
    bool choose_resurrect_action(
        const army* current_army, long& best_value,
        type_AI_combat_parameters& estimate);
    long choose_shooter_target(const army* current_army,
                               type_AI_combat_parameters& data,
                               long& best_value) const;
    bool choose_spell_action(const army* current_army,
                                      long& best_value,
                                      type_AI_combat_parameters& estimate);
    long get_area_effect(long side, const army* our_army,
                         long marked_enemies,
                         const type_AI_combat_parameters& estimate) const;
    void mark_enemy_attacks(const army* our_army, long* enemy_attacks,
                            long& dangerous_enemies,
                            const type_AI_combat_parameters& estimate) const;
    void mark_friendly_armies(const army* our_army, long* enemy_attacks,
                              long marked_enemies,
                              const type_AI_combat_parameters& estimate) const;
    void mark_multiheaded_enemy(const army* our_army, const army* enemy,
                                long* enemy_attacks, long limit_value,
                                searchArray* search_array,
                                const type_AI_combat_parameters& estimate) const;
    // The address is fixed independently by that switch; the
    // HD/cross-build symbol can then supply the otherwise unattested
    // private bool/reference declarator.
    bool chooseFaerieDragonSpellTarget(
        const army* currentArmy, long& bestValue,
        type_AI_combat_parameters& estimate);

public:
    void berserk_attack(army* current_army, const army* target);
    long choose_melee_action(const army* current_army, bool teleport,
                             bool simulated, long side);
    bool failed_siege();
    void find_AI_targets(long our_group, const army* current_army,
                         bool melee_only,
                         const type_AI_combat_parameters& data,
                         searchArray* currentSearchArray);
    bool is_valid_teleport(const army* this_army, long new_hex);
    void simulate_combat(long our_group, bool checking_surrender);
    bool valid_wall_target(TWallTargetId wall);
    void DoCompAI(int whichGroup);
    bool DoSpellAI();
    bool AICheckRetreat();
    void ClearEffects();
    void CheckGetAIMove();
    bool AbleToSummonElemental(SpellID spell, long side);
    int GetNextChainLightningTarget(army* lastTargetArmy,
                                    int bUseSRandom);
    int EffectSpellCreateCreature(int, int);
    bool is_outside_placement_boundry(int group, int index);

private:
    bool automate_catapult();
    bool attempt_shooter_defense(
        const army* current_army, const searchArray* currentSearchArray,
        const type_AI_combat_parameters& estimate);
    bool choose_defense_hex(const army* current_army,
                                     const army* client, long& best_hex,
                                     long& open_hexes,
                                     const searchArray* currentSearchArray);
    void choose_shooter_action(const army* current_army,
                               bool simulated, long side);
    bool has_ranged_advantage(
        type_AI_combat_parameters& data);
    void place_shooter(const army* current_army);
    bool should_stay_in_castle(
        type_AI_combat_parameters* estimate);
    bool show_creature_spell_error(char* buffer,
                                   const army* current_army);
    void show_eagle_eye(int winning_group, int dialog_timeout);
    void show_looted_artifacts(std::vector<type_artifact>& looted_artifacts,
                               int dialog_timeout);
    long simulate_actions(army_array& list, long i,
                          long our_group);
    void simulate_melee_attack(army* current_army, long hex, army* target,
                               long enemy_hex, long our_group);
    void simulate_melee_attack(army* current_army, army* target,
                               long our_group);

public:
    bool is_computer_action(const army* currentArmy);
    // Its field/call graph fixes the three arguments as mouse x, mouse y and
    // combat hex.
    bool CheckSetMouseDirection(int x, int y, int hex);
    int GetCommand(int newIndex);
    void DoCommand(int command);
    int RightClick(int newIndex);
    SpellID ViewSpells() const;
    army* AddArmy(int iSide, int iMonType, int iMonQty, int iGridIndex,
                  int iSetAttributes, int bFizzleItIn);
    void ViewCastleBallista(int bIsQuickInfo);
    void markTowerForEffect(const army* tower);
    void demonic_resurrection(const army* caster, army* target);
    void remove_corpse(army* corpse);
    void remove_corpse(hexcell& hex, long group, long index);
    bool HasValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                             int casting_side,
                             bool first_target,
                             long creature_spell);
    // HasValidSpellTarget sweeps the 187-cell grid and answers whether
    // ANY cell passes ValidSpellTarget; the two share every parameter but
    // the cell index, which is what fixes the parameter ORDER of the
    // callee from the caller's push sequence. Hero getSpellLevel already
    // returns this enum; callers forward it directly, including
    // eMasteryExpert for the artifact casts.
    bool ValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                          int targetIndex, int casting_side,
                          bool first_target,
                          long creature_spell);
    void Resurrect(army* target_army, long hit_points_resurrected,
                   bool temporary);
    inline void Resurrect(SpellID spell, int target_hex, int power,
                          TSkillMastery mastery, const hero* casting_hero);
    int ComputeSpellDamage(SpellID spell, int spellPower, int mastery,
                           const hero* casting_hero, const hero* targetHero,
                           const army* target,
                           bool print_result) const;
    int ModifySpellDamage(int base_damage, int iSpellType,
                          const hero* castingHero, const hero* affectedHero,
                          const army* targetArmy,
                          bool print_result) const;
    int ModifySpellDamageForSpells(int damage, int spell,
                                   const army* target) const;
    void ComputeMaxExtent();

private:
    long get_surrender_cost();

public:
    // The three cells a WALL spell occupies, in the order
    // ValidSpellTarget walks them: the aimed hex, then the one a row
    // above it (with a parity nudge that keeps the wall straight across
    // the half-offset rows), then the one two rows above. Basic and
    // Advanced reach the first two, Expert all three. The domain is
    // named because the walk compares the index against 2 directly.
    enum EWallCell {
        WALL_CELL_ANCHOR = 0,
        WALL_CELL_NEAR = 1,
        WALL_CELL_FAR = 2
    };
    // It rolls SpellCastWorkChance separately per stack on both sides
    // and records which ones took the spell.
    void SetMassSpellInfluence(const hero* casting_hero, int spell,
                               TSkillMastery level, int power,
                               int casting_side,
                               long creature_spell);
    void AreaEffect(int targetCell, int iSpellType, TSkillMastery mastery,
                    int power);
    void Armageddon(int level, int power);
    void ChainLightning(int index, int level, int power);
    void EffectSpellCure(int*, int, int, int);
    void EffectSpellResurrect(int*, int, int);
    void TurnToStone(army*, int, int);
    void BloodLustEffect(army*, int);
    void Earthquake(int level);
    void VaporizeCreature(int, int);
    void RippleCreature(int, int, int);
    void CastMassSpell(int, int);
    void MirrorImage(int targetIndex, int level);
    //   * ShowMassSpell's first slot is the `effected` row itself - a
    //     [2][20] byte array indexed `[side][slot]` with a 0x14 stride.
    //   * SummonElemental's iMonType goes straight into a 116-byte
    //     akCreatureTypeTraits copy and into AddArmy, so it is the
    //     creature domain.
    //   * Earthquake's `level` indexes akSpellTraits' mastery_bonus row
    //     for the number of wall sections to bring down.
    void ShowMassSpell(bool (&bEffected)[NUM_SIDES][MAX_COMBAT_ARMIES], int spellEffect,
                       bool bShowWince);
    void SummonElemental(SpellID spell, TCreatureType iMonType,
                         int iSpellPower, int level);
    void ResetBoltAngle(SBolt* psBolt);
    void DrawBolt(SBolt* psBolt, int iDrawLength);
    void AddBolt(SBolt* psBolt, int iSourceX, int iSourceY, int iDestX,
                 int iDestY, int iSplitFrequency, int iStartThickness,
                 int iEndThickness, int iColor, int iAngleDistortMin,
                 int iAngleDistortMax, int iSegmentLength,
                 int bDistortAlways);
    void animateMagicArrow(int x, int y, army* target);

    void mark_area_effect(long target_hex, long radius,
                          bool include_center,
                          std::vector<long>& result);
    void SpellTargetMessage(int spellId, int targetIndex,
                            bool first_target);
    void DoBolt(int bHandleResets, int iSourceX, int iSourceY, int iDestX,
                int iDestY, int iSplitFrequency, int iMaxSplitLength,
                int iStartThickness, int iEndThickness, int iColor,
                int iAngleDistortMin, int iAngleDistortMax,
                int iSegmentLength, int iDrawsPerSegment,
                int bDistortAlways, int iDelay,
                int bFlashLighten);
    void display_failure_reason(SpellID spell, const char* msg,
                                long hex);

private:
    std::string get_failure_reason(SpellID spell, const char* msg,
                                   long hex);

public:
    void mark_berserk_area_effect(long target_hex, TSkillMastery mastery,
                                  std::vector<long>& result);
    static long get_distance(tagPOINT start, tagPOINT stop);
    // The integer-hex overload belongs to cmbtmgr.cpp.
    static long get_distance(long start, long stop);
    static tagPOINT hex_to_point(long hex);
    static long point_to_hex(tagPOINT point);
    void mark_wall_area_effect(long target_hex, TSkillMastery mastery,
                               std::vector<long>& result);
    bool ValidSpellTargetArmy(int spellId, int casting_side,
                              const army* targetArmy,
                              bool first_target,
                              long creature_spell) const;
    // Creature and artifact callers supply the same mastery domain as hero
    // spell levels.
    void CastSpell(SpellID spellId, int targetIndex,
                   int bIsMonsterSpell, int secondaryIndex,
                   TSkillMastery monster_skill, long monster_power);
    float SpellCastWorkChance(int spell, int side, const army* target,
                              bool redirected,
                              bool first_target,
                              long creature_spell) const;
    bool SpellCastWorks(int spell, int side,
                        const army* target,
                        bool redirected,
                        long creature_spell) const;
    army* find_resurrection_target(int side, int hex,
                                   long creature_spell);
    army* find_animate_dead_target(int iArmyGroup, int targetIndex);

private:
    army* find_spell_target(SpellID spell, long side, long hex,
                          bool first_target,
                          long creature_spell);

public:
    // WHO cast the spell ShowSpellMessage is about to announce.
    //   1 names the acting stack, out of armies[actingSide][actingSlot];
    //   2 names an ARTIFACT, out of akArtifactTraits;
    //   everything else names the casting hero, heroes[currentSide].
    enum ESpellCaster {
        SPELL_CASTER_HERO = 0,
        SPELL_CASTER_CREATURE = 1,
        SPELL_CASTER_ARTIFACT = 2
    };

    static bool InCombatArea(int x, int y)
    {
        return x >= 0 && x < 800 && y >= 0 && y < 556;
    }

    army* get_current_army() { return &Armies[currArmyGroup][currArmyIndex]; }

    const army* get_current_army() const
    {
        return &Armies[currArmyGroup][currArmyIndex];
    }

    long get_wall_strength(TWallTargetId target) const
    {
        return wallLevel[wallTargets[target].wall];
    }
    void PowEffect(TSpellEffectID spellEffect, int bResetLimitCreature);
    void ShowSpellMessage(int bIsMonsterSpell, int spellId,
                          army* targetArmy);

    army* find_resurrection_target(SpellID spell, long group, long hex,
                                   bool creature_spell)
    {
        if (spell == eSpellAnimateDead)
            return find_animate_dead_target(group, hex);
        return find_resurrection_target(group, hex, creature_spell);
    }

    army* find_demonic_resurrection_target(int iArmyGroup, int targetIndex);
    inline void ShowSpellCastFailure(army* targetArmy, int spellId);

    static int GetHexIndex(int x, int y)
    {
        return y * COMBAT_GRID_ROW_STRIDE + x;
    }

    bool RowIsOdd(int y) const
    {
        return (y & 1) != 0;
    }

    hexcell& GetCell(int x, int y)
    {
        return cell[GetHexIndex(x, y)];
    }

    TObstacle& GetObstacle(int index) { return Obstacles[index]; }

    static int GridY(int index) { return index / COMBAT_GRID_ROW_STRIDE; }

    static int GridX(int index)
    {
        return index % COMBAT_GRID_ROW_STRIDE;
    }

    // The invisible edge columns are 0 and 16 of each 17-cell row.
    static bool InInvisibleColumn(int index)
    {
        if (!ValidHex(index))
            return false;
        int column = GridX(index);
        return column == 0 || column == COMBAT_GRID_LAST_COLUMN;
    }

    bool is_in_second_phase() const { return in_second_phase; }
    void mark_area_effect(SpellID spell, long hex, TSkillMastery mastery,
                          army_array& targets);
    void mark_area_effect(long target_hex, long radius,
                              bool include_center,
                              army_array& result);
    void mark_berserk_area_effect(long hex, TSkillMastery mastery,
                                  army_array& targets);
    void SetupCombat(type_point point, hero* leftHero,
                     armyGroup* leftArmyGroup, long right_player,
                     town* rightTown, hero* rightHero,
                     armyGroup* rightArmyGroup, int x, int y, int iSeed,
                     bool is_surrounded);
    bool NextArmy(bool checking_for_bad_morale);
    void SetNextArmy(int group, int index);

    static float ComputeDamageModifier(int attack, int defense);

private:
    void CombineGroups(armyGroup* src, armyGroup* dest);

    void LoadArmies(unsigned char is_surrounded);
    void CheckNativeTerrain();

public:
    bool applyAzureDragonFear(army* selected);
    unsigned char actsBefore(const army* incumbent, const army* candidate);
    virtual int Main(message& msg);
    int ProcessCombatMsg(message& msg);
    int ProcessNextAction(message& msg, bool automaticTurn);
    int ValidHexToStandOn(int) const;
    void SetCombatDirections(int hex);
    int DoSurrender();
    int CheckWin(message* msg);
    void DoLoseWindow();
    void finishCreaturePlacement();
    void ResetRound();
    void ClearWinLoseBottom(heroWindow*);
    void ShowWinLoseArtifact(heroWindow*, int);
    // The named command rearm helper. SetNextArmy calls it immediately
    // after clearing lastMovedArmy, re-arming the command bar for the new
    // stack.

    void GetControl();
    int GetPointer(int inCombatCommand, int hexIndex);
    void ResetMouse();
    void NoShowCombatLog(char*);
    void ResetCycleTimers();
    void ResetCyclingCreatures();
    void CombatMessage(int command);

private:
    std::string get_tower_string(TWallSection wall, long archers,
                                 long skill) const;
    void auto_resolve_combat();
    bool automate_first_aid_tent();
    bool automateTower();
    void process_first_aid(army* current_army);
    bool process_move_then_attack(message& msg);
};

extern combatManager* gpCombatManager;

extern long g_surrenderCost;
// Set while the combat action pump is active; process_move_then_attack clears
// it on a win before the ResetMouse path. Definition belongs to drawing.cpp.
extern int gbProcessingCombatAction;

// SetupCombat parks its iSeed parameter here and NOTHING in the image
// ever reads it back. The name states what its only writer calls the
// value.
extern int g_combatSeed;

// The leading two words of each 20-byte obstacle-catalogue row. One spell-effect row,
// with a TWELVE-byte stride. The remaining dword is unread by anything decoded here and
// stays a pad. The placement nibble (flags & 0xf) of a spell-effect row: where
// army::DrawToBuffer anchors the pow sprite against the target's hex.
enum TSpellEffectPlacement {
    SPELL_EFFECT_PLACE_OVERHEAD = 0x0,
    SPELL_EFFECT_PLACE_CENTERED = 0x1,
    SPELL_EFFECT_PLACE_ABOVE = 0x2,
    SPELL_EFFECT_PLACE_FLANK = 0x3,
    SPELL_EFFECT_PLACE_HEX = 0x4
};

struct TSpellEffectTraits {
public:
    const char* m_name;  // the .def sprite
    const char* m_immName;  // the Immersion effect
    // army::DrawToBuffer reads it as the pow overlay's placement word -
    // bits 0..3 select a TSpellEffectPlacement anchor mode over the
    // stack and bit 8 is the draw-alpha flag it hands to
    // DrawSpellEffect.
    unsigned int m_flags;
};
extern const TSpellEffectTraits akSpellEffectTraits[kNumSpellEffects];

// The moat's per-town base damage, and indexed by town type;
// FindCombatPath uses the row twice - at x4 as the "this stack is weak
// enough to be pushed into the moat" floor and at x40 as the ceiling
// above which the pressure is dropped again.
extern const int g_moatDamage[];

extern const char* g_moatDamageMessages[kNumTownTypes];

// Windows fixed-viewport implementations.
//
// The extent overload takes the rectangle by const reference. It presents the
// rectangle with one updateScreen call rather than through the four-int
// overload, and the coordinate scrollTo facade is a fixed-viewport stub like
// the extent one instead of building and forwarding a rectangle. Defining the
// stub in the class body instead perturbs events.cpp's DoCombat.
inline void combatManager::UpdateCombatArea(int x, int y, int width, int height)
{
    gpWindowManager->UpdateScreen(x, y, width, height);
}

inline void combatManager::UpdateCombatArea(const SLimitData& area)
{
    gpWindowManager->UpdateScreen(area);
}

inline bool combatManager::ScrollTo(SLimitData, bool, bool, bool)
{
    return false;
}

inline bool combatManager::ScrollTo(int x, int y, int width, int height, bool draw,
                                    bool doscroll_x, bool doscroll_y)
{
    return false;
}

#endif
