#ifndef HOMM3_CMBTMGR_H
#define HOMM3_CMBTMGR_H

#include <set>
#include <vector>

#include "fixed_ints.h"
#include "army.h"
#include "armygrp.h"
#include "basemgr.h"
#include "hexcell.h"
#include "prefs.h"
#include "spelldefs.h"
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
class type_AI_combat_parameters;
struct tagPOINT;
struct type_artifact;

// One branch of a lightning bolt. DoBolt keeps up to 25 branches.
struct SBolt {
public:
    // AddBolt clamps both endpoints to the 800 by 556 combat area.
    i32 m_sourceX;
    i32 m_sourceY;
    i32 m_destX;
    i32 m_destY;
    i32 m_splitFrequency;
    // Interpolate the thickness over the length of the bolt.
    i32 m_thickness;
    i32 m_color;
    i32 m_field1c;
    i32 m_segmentLength;
    // Fractional drawing position.
    float m_x;
    float m_y;
    // DrawBolt truncates the position to whole pixels.
    i32 m_pixelX;
    i32 m_pixelY;
    // Most bolts use the larger component of the displacement. Spectrum
    // bolts use the horizontal axis when starting on a vertical edge.
    i32 m_shallow;
    float m_angle;
    // The distorted angle used for forks.
    float m_distortedAngle;
    // A completed branch no longer turns or splits.
    i32 m_atDestination;
    // Within 15 pixels the bolt stops turning and continues straight.
    i32 m_nearDestination;
    // Finish within two pixels or when the Manhattan distance rises by
    // more than one pixel above the closest approach.
    i32 m_closestDistance;
    // Inclusive pixel offsets across the width of the line.
    i32 m_spanFirst;
    i32 m_spanLast;
    // The most recent fork becomes the origin for the next split test.
    i32 m_startX;
    i32 m_startY;
    i32 m_startThickness;
    i32 m_endThickness;
    // Straight-line distance between the clamped endpoints.
    i32 m_totalLength;
    i32 m_angleDistortMin;
    i32 m_angleDistortMax;
    // 0 at the source, 1 at the destination.
    float m_progress;
    i32 m_distortAlways;
};

// DrawBolt interprets these values as color sequences. All other
// values, including 0x12d, are literal 16-bit pixels.
enum EBoltColor {
    BOLT_COLOR_SPECTRUM = 0x12c,
    BOLT_COLOR_GREEN = 0x12e,
    BOLT_COLOR_SPECTRUM_REVERSED = 0x12f,
    BOLT_COLOR_WHITE = 0x130,
    BOLT_COLOR_CHAIN_LIGHTNING = 0x131
};

// Eleven rows of seventeen cells. The first and last columns are
// outside the playable field.
//
//   column       0    1    2  ...   15   16
//   row  0          0    1    2  ...   15   16
//   row  1       17   18   19  ...   32   33
//   row  2         34   35   36  ...   49   50
//      ...
//   row 10        170  171  172  ...  185  186
//
// A cell's index is row * 17 + column. Even rows sit half a hex to
// the right.
enum ECombatGrid {
    COMBAT_GRID_CELLS = 0xbb,
    COMBAT_GRID_ROW_STRIDE = 0x11,
    COMBAT_GRID_LAST_COLUMN = COMBAT_GRID_ROW_STRIDE - 1,
    COMBAT_GRID_FIRST_PLAYABLE_COLUMN = 1,
    COMBAT_GRID_LAST_PLAYABLE_COLUMN = COMBAT_GRID_LAST_COLUMN - 1,
    COMBAT_GRID_ROW_COUNT = COMBAT_GRID_CELLS / COMBAT_GRID_ROW_STRIDE,
    COMBAT_AREA_HEIGHT = 556                  // pixels above the combat controls
};

// Each level of Tactics advantage widens the starting area by two columns.
const i32 TACTICS_COLUMNS_PER_LEVEL = 2;

// When planning beyond this turn, search up to this cost instead of
// stopping at the stack's speed.
const i32 COMBAT_PATH_SEARCH_LIMIT = 127;

// Setting lastCommand outside the cursor range forces the next mouse
// move to refresh the combat message, even on the same command.
#define COMBAT_COMMAND_UNSET (-99)

// GetCommand chooses a cursor. DoCommand interprets the command and
// GetPointer selects the frame. The enemy tent and tower use the army
// information frame.
//
// The first six attack frames run clockwise from northeast and
// SetCombatDirections selects them by adding the direction to
// const_attack_northeast.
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
    const_attack_east = 8,
    const_attack_southeast = 9,
    const_attack_southwest = 10,
    const_attack_west = 11,
    const_attack_northwest = 12,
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

// Two mouse sectors share each neighboring hex. The halves start at
// the top and bottom of the target and run clockwise (see SetCombatDirections).
enum ECombatAttackAngle {
    COMBAT_ATTACK_ANGLE_COUNT = 2 * COMBAT_DIRECTION_COUNT,
    COMBAT_ATTACK_HALF_TURN = COMBAT_ATTACK_ANGLE_COUNT / 2,
    COMBAT_ATTACK_QUARTER_TURN = COMBAT_ATTACK_ANGLE_COUNT / 4
};

// A Citadel adds the keep and a Castle adds the two towers.
enum TFortificationLevel {
    eFortificationNone = 0,
    eFortificationFort = 1,
    eFortificationCitadel = 2,
    eFortificationCastle = 3
};

// The gate occupies hex 96 in row five. The drawbridge spans the
// adjacent moat hex and the outer moat hex in a Fortress.
enum ECombatGateHex {
    COMBAT_HEX_OUTER_MOAT = 0x5e,
    COMBAT_HEX_GATE_MOAT = 0x5f
};

// Pending combat action, also sent in the combat network message.
enum ECombatAction {
    COMBAT_ACTION_NONE = 0,
    COMBAT_ACTION_CAST_SPELL = 1,
    COMBAT_ACTION_ARMY_MOVE = 2,
    COMBAT_ACTION_ARMY_DEFENSE = 3,
    COMBAT_ACTION_RETREAT = 4,
    COMBAT_ACTION_SURRENDER = 5,
    COMBAT_ACTION_ARMY_MELEE_ATTACK = 6,
    COMBAT_ACTION_ARMY_SHOOT_ATTACK = 7,
    COMBAT_ACTION_ARMY_WAIT = 8,
    COMBAT_ACTION_CATAPULT_SHOOT = 9,
    COMBAT_ACTION_ARMY_CAST_SPELL = 10,
    COMBAT_ACTION_FIRST_AID_TENT_CURE = 11,
    COMBAT_ACTION_SKIP_TURN = 12,
    COMBAT_ACTION_STACK_ABILITY = 13
};

// A stack is addressed as Armies[side][slot]. An empty hex or a cleared
// attack target has no stack. Some attacks clear only the side.
#define NO_COMBAT_STACK (-1)

// The attacking side is on the left. CheckWin reports no winner if
// neither side survives.
enum ECombatWinner {
    COMBAT_WINNER_NONE = -1,
    COMBAT_WINNER_LEFT = COMBAT_ATTACKER,
    COMBAT_WINNER_RIGHT = COMBAT_DEFENDER
};

class combatManager final : public baseManager {
public:
    enum {
        INVALID_HEX_INDEX = -1,
        // Starting hexes of the war machines. Columns 0 and 16 lie
        // outside the playable field. Only a besieging attacker gets a
        // catapult, so the right catapult hex is never used.
        //
        //                 left           right       (row, column)
        //   ammo cart      18  (1, 1)     32  (1, 15)
        //   ballista       51  (3, 0)     67  (3, 16)
        //   catapult      119  (7, 0)    135  (7, 16)
        //   first aid     153  (9, 0)    169  (9, 16)
        LEFT_AMMOCART_GRIDINDEX = 18,
        RIGHT_AMMOCART_GRIDINDEX = 32,
        LEFT_BALLISTA_GRIDINDEX = 51,
        RIGHT_BALLISTA_GRIDINDEX = 67,
        DOOR_GRIDINDEX = 0x60,
        LEFT_FIRSTAID_GRIDINDEX = 153,
        RIGHT_FIRSTAID_GRIDINDEX = 169,
        LEFT_CATAPULT_GRIDINDEX = 119,
        RIGHT_CATAPULT_GRIDINDEX = 135,

        // Wall, tower and hero-panel hit codes.
        LOWER_WALL_RIGHT_GRIDINDEX = 200,
        LOWER_TOWER_DRAW_GRIDINDEX = 0xfb,
        LEFT_GENERAL_GRIDINDEX = 0xfc,
        RIGHT_GENERAL_GRIDINDEX = 0xfd,
        MAIN_BUILDING_GRIDINDEX = 0xfe,
        UPPER_TOWER_GRIDINDEX = 0xff,
        DRAWBRIDGE_HEX_Y = 5,

        // Draw walls, corpses and obstacles before live stacks.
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

        NUM_SIDES = 2,
        MAX_COMBAT_ARMIES = 20,
        BASE_COMBAT_ANIMATION_PERIOD = 50,
        // DrawFrame scales these delays by the selected combat speed.
        DEFAULT_FRAME_DELAY = 100,
        LIGHTNING_BOLT_DELAY = 10,
        COMBAT_HERO_FIDGET_TIME = 4500,
        MAX_WALL_LEVELS = 5
    };

    // Index into akWallTraits, wallImages, wallLevel and wall_frame.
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
    // Obstacle placement checks the terrain and special terrain masks
    // separately.
    struct TObstacleInfo {
        u16 m_terrainMask;
        u16 m_specialTerrainMask;
        u8 height;
        u8 width;
        u8 numSquares;
        bool underlay;
        i8 sOffsets[8];
        const char* FileName;
    };

    // Each placed obstacle keeps its sprite and a pointer to its shape.
    struct TObstacle {
    public:
        // RemoveObstacle releases the sprite with Dispose.
        CSprite* sprite;
        const TObstacleInfo* info;
        u8 grid_index;
        // The owner always sees the obstacle. Revealing it makes it
        // visible to both sides.
        i8 owner;
        u8 is_visible;

        bool IsVisible(i32 side) const
        {
            return side == owner || is_visible;
        }
        i32 damage;
        i32 duration;
        TSpellEffectID dispel_effect;
    };
    typedef std::vector<TObstacle> TObstacleVector;

    static const SLimitData CombatAreaLimits;
    static const SLimitData CombatAreaLimits_Visible;
    // One entry per row, specified in combat-cell coordinates.
    static const u8 moatCell[];
    static const u8 moat2Cell[];
    static const u8 wallCell[];

    static const u8 leftCell[];
    static const float CombatSpeedMod[COMBAT_SPEED_COUNT];

    bool ScrollTo(i32 x, i32 y, bool draw, bool doscroll_x, bool doscroll_y);
    bool ScrollTo(i32 x, i32 y, i32 width, i32 height, bool draw,
                  bool doscroll_x, bool doscroll_y);
    static const SLimitData DrawbridgeLimits;
    static const SLimitData LeftHeroLimits;
    static const SLimitData RightHeroLimits;
    static const SLimitData MainBuildingLimits;
    static const SLimitData UpperTowerLimits;
    // LowerDoor animates from DOOR_UP to DOOR_DOWN.
    enum TDoorStatus {
        DOOR_BROKEN = 0,
        DOOR_DOWN = 1,
        DOOR_DOWN_1 = 2,
        DOOR_UP = 3
    };

private:
    // Combat hero animation and spell origin for each town and sex.
    struct SCmbtHero {
        const char* SpriteName;
        i32 castX;
        i32 castY;
        i32 castFrame;
    };
    static const SCmbtHero sCmbtHero[][2];
    static const TObstacleInfo ObstacleInfo[];
    static const TObstacleInfo QuicksandInfo[];
    static const TObstacleInfo LandMineInfo[];
    static const TObstacleInfo WallObstacleInfo[];
    // Each large obstacle has one background image and up to 25
    // blocked squares. PlaceLargeObstacle and DrawBackground share the row.
    struct SElevationOverlay {
        u16 terrainMask;
        u16 m_specialTerrainMask;
        i32 x;
        i32 y;
        i16 blockedSquares[25];
        const char* FileName;
    };
    static const SElevationOverlay sElevationOverlay[];

public:
    // The wall table supplies coordinates and images. The loader
    // fills in the name and hit points.
    struct TWallTraits {
        i16 x;
        i16 y;
        i16 hex;
        const char* filenames[MAX_WALL_LEVELS];
        const char* name;
        i16 hitpoints;
    };

private:
    static TWallTraits akWallTraits[][kNumWallSections];

public:
    // Each attackable section supplies an aim point and an optional
    // blocked row. The main building has no blocked row.
    struct TWallTarget {
        i16 target_hex;
        i16 blocked_row;
        i16 hit_x;
        i16 hit_y;
        TWallSection wall;

        i32 get_blocked_hex() const
        {
            return blocked_row != -1 ? wallCell[blocked_row] : INVALID_HEX_INDEX;
        }
    };
    static const TWallTarget wallTargets[kNumWallTargets];
    // The keep and each tower have an archer. DamageWall removes the
    // corresponding stack when the building falls.
    struct TArcher {
        TCreatureType type;
        t_resource_ptr<CSprite> Sprite;
        t_resource_ptr<CSprite> Missile;
        i32 X;
        i32 Y;
        EFacing Facing;
        i32 Sequence;
        i32 Frame;
        i32 m_armySlot;
    };
    enum TArcherID {
        eArcherMainBuilding = 0,
        eArcherLowerTower = 1,
        eArcherUpperTower = 2,
        kNumArchers = 3
    };
    // ShowSpellMessage identifies the casting hero, stack or artifact.
    enum TSpellCasterType {
        eCasterHero = 0,
        eCasterCreature = 1,
        eCasterArtifact = 2,
        eCasterScroll = 3
    };
    struct TArcherTraits {
        TCreatureType CreatureType;
        i32 MainBuildingX;
        i32 MainBuildingY;
        i32 LowerTowerX;
        i32 LowerTowerY;
        i32 UpperTowerX;
        i32 UpperTowerY;
        const char* MissileName;
    };
    // Open pauses the network handler until Close.
    CNetMsgHandlerPause* netMsgHandlerPause;
    // The pending action and its operands. For a melee attack, the
    // extra value is the destination hex and the grid index is the
    // victim's hex. A spell uses the extra value for its ID and both
    // grid indices for targets.
    i32 giNextAction;
    i32 giNextActionExtra;
    i32 giNextActionGridIndex;
    i32 giNextActionGridIndex2;
    // Grid updates compare old and new shading to repaint changed cells.
    u8 iLastDrawGridShade[COMBAT_GRID_CELLS];
    u8 iCurDrawGridShade[COMBAT_GRID_CELLS];
    hexcell cell[COMBAT_GRID_CELLS];
    // PlaceAllObstacles uses the base terrain unless special terrain applies.
    i32 combatTerrain;
    i32 combatFringe;
    i32 iCombatCycleType;
    i32 iElevationOverlay;
    // RaiseDoor and LowerDoor step through the TDoorStatus values.
    i32 iDoorStatus;
    bool bMoatOn;
    // A wide moat has a second row of cells outside the first.
    bool moatIsWide;
    // Saved battlefield images before and after the hex grid is drawn.
    Bitmap16Bit* SaveScreenPreGrid;
    Bitmap16Bit* SaveScreenPostGrid;
    Bitmap16Bit* combatMouseBackground;
    // CombatSystemOptions clears this flag after the modal dialog closes.
    i32 bBackgroundDrawn;
    // Adventure-map cell beneath the battlefield.
    NewmapCell* EventCell;
    // DetermineCombatTerrain selects the magic terrain and records
    // whether an anti-magic garrison blocks spells.
    TSpecialTerrainType m_magicTerrain;
    bool OnAntiMagicGarrison;
    bool IsSurrounded;
    // Ships use the deck background.
    bool OnBoats;
    bool OnBeach;
    // The defending town determines the fortifications.
    town* combatTown;
    hero* Heroes[NUM_SIDES];
    i32 iSideSpellPower[NUM_SIDES];
    // Queue the heroes' defeat and victory reactions. Each can play
    // once per round for each side.
    u8 PlayDoh[NUM_SIDES];
    u8 PlayYeah[NUM_SIDES];
    u8 DohPlayedThisRound[NUM_SIDES];
    u8 YeahPlayedThisRound[NUM_SIDES];
    // Hero and flag animation. ResetCycleTimers stamps both heroes
    // with a single clock reading.
    i32 cmbtHeroFrameType[NUM_SIDES];
    i32 cmbtHeroFrameIndex[NUM_SIDES];
    i32 cmbtHeroDataSet[NUM_SIDES];
    u32 cmbtHeroLastFidgetTime[NUM_SIDES];
    CSprite* cmbtHero[NUM_SIDES];
    CSprite* cmbtHeroFlag[NUM_SIDES];
    i32 cmbtHeroFlagFrame[NUM_SIDES];
    SLimitData sCmbtHeroLimitData[NUM_SIDES];
    SLimitData sCmbtHeroFlagLimitData[NUM_SIDES];
    // Spells observed by each side for Eagle Eye.
    std::set<SpellID> EagleEyeSpellLearned[NUM_SIDES];
    // Mark affected stacks for mass spells and Chain Lightning.
    bool ArmyEffected[NUM_SIDES][MAX_COMBAT_ARMIES];
    // SetupCombat records human and local control separately.
    u8 IsHuman[NUM_SIDES];
    u8 IsLocalHuman[NUM_SIDES];
    // A side without an adventure-map player uses -1.
    i32 iPlayer[NUM_SIDES];
    // Resolve Angelic Alliance and Armor of the Damned once per side.
    u8 m_artifactCastPending[NUM_SIDES];
    // SetupCombat checks for Angelic Alliance before calculating morale.
    bool m_hasAngelicAlliance[NUM_SIDES];
    // A hero can cast once per round unless DebugNoSpellLimit is set.
    i32 bSpellsCast[NUM_SIDES];
    i32 numArmies[NUM_SIDES];
    // The adventure-map armies receive the surviving troops.
    armyGroup* ArmyGroups[NUM_SIDES];
    army Armies[NUM_SIDES][MAX_COMBAT_ARMIES + 1];
    // A stack lets its side see concealed traps on this terrain.
    u8 OnNativeTerrain[NUM_SIDES];
    // ResetRound increments the counter. Enchanters on this side
    // can cast again after three rounds.
    i32 m_turnSinceLastEnchanter[NUM_SIDES];
    // The first elemental summoned locks this side to the same type.
    TCreatureType SummonedElemental[NUM_SIDES];
    // A dropped player also counts as having retreated.
    u8 SideRetreated[NUM_SIDES];
    u8 SideSurrendered[NUM_SIDES];
    // The local machine can issue commands for this battle.
    i32 gbThisNetHasControl;
    // Owner and slot of the acting stack.
    ECombatSide currArmyGroup;
    i32 currArmyIndex;
    // Hypnotize changes control without changing the owner.
    ECombatSide currControl;
    // Enable the automatic combat and war-machine preferences.
    i32 autoCombatOn;
    // The selected stack wears an outline except while moving.
    army* m_selectorArmy;
    // TurnOffHighlighter clears this separate highlight.
    bool highlighterOn;
    i32 highlighterIndex;
    i32 lastCellIndex;
    i32 lastMoveToIndex;
    i32 lastCommand;
    i32 combatCommand;
    u8 CastleAttackDone;
    // LoadSpellEffect caches the sprite. PowEffect advances the frame.
    CSprite* gCurLoadedSpellIcon;
    i32 gCurLoadedSpellEffect;
    i32 gCurSpellEffectFrame;
    TFortificationLevel fortificationLevel;
    i32 bBattleOver;
    TCombatWindow* mainWindow;
    i32 bCombatShowIt;
    iconWidget* iconWidgetWL[25];
    textWidget* textWidgetWL[25];
    // SetCombatDirections records a cursor frame and a target hex
    // for each approach angle.
    type_combat_cursor attack_cursor[COMBAT_ATTACK_ANGLE_COUNT];
    i32 attack_hex[COMBAT_ATTACK_ANGLE_COUNT];
    // Update the pointer only when its frame changes.
    type_combat_cursor last_attack_cursor;
    i32 iTtlCombatDirections;
    i32 iBackgroundFrame;
    // A dead stack that leaves no corpse disappears in two passes.
    // MakeCreaturesVanish first marks the effect and then clears the hex.
    // Each side has twenty flag slots despite the spare entry in Armies.
    u8 bCreatureVanish[NUM_SIDES][MAX_COMBAT_ARMIES];
    bool bSomeCreaturesVanish;
    // Borrowed from the background-name tables.
    const char* cBkgName;
    // Six neighbors per cell. A missing neighbor has index -1.
    struct adjacency_array {
        i16 operator[](ECombatDirection direction) const { return adjacent[direction]; }
        i16& operator[](ECombatDirection direction) { return adjacent[direction]; }
    private:
        i16 adjacent[COMBAT_DIRECTION_COUNT];
    };
    adjacency_array gAdjacentIndex[COMBAT_GRID_CELLS];
    bool SaveBiggestExtent;
    i32 LimitToExtent;
    i32 ComputeExtentOnly;
    SLimitData Extent;
    // InitNonVisualVars sets 3 before CheckWin resolves the outcome.
    i32 winner;
    // If the raised troops cannot join, retry with their upgraded type
    // at two thirds of the count, rounded up.
    i32 SkeletonsCreated;
    TCreatureType skeleton_type;
    // CmNumWin.pcx frames the troop count.
    Bitmap816* NumberWindow;
    // Each hex covered by an obstacle stores its index in this list.
    TObstacleVector Obstacles;
    // During placement the movement search uses a speed limit of 99.
    bool InPlacementPhase;
    i32 turn_number;
    // Attacker's Tactics level minus defender's. The sign determines
    // which side places its stacks.
    i32 BattleTacticsAdvantage;
    bool DebugNoSpellLimit;
    bool DebugShowHiddenObjects;
    bool DebugShowBlockedHexes;

private:
    TArcher Archers[kNumArchers];

    static const TArcherTraits ArcherTraits[];

    // Waiting stacks act in the second phase, slowest first. They have
    // already started their turn and checked morale.
    bool in_second_phase;
    // Q switched the rest of the battle to quick combat; the setting it
    // replaced comes back when the battle ends (HD edition).
    bool m_quickFinish;
    i32 m_quickCombatBeforeFinish;
    // HD edition: the stack under the pointer (on the battlefield or in
    // the queue), the one whose movement range is shown beside the
    // current stack's, Shift or Ctrl held to show it, and the shades.
    army* m_pointerStack;
    army* m_hoverRangeStack;
    u8 m_hoverRange[COMBAT_GRID_CELLS];
    bool m_rangeKeyHeld;
    Bitmap816* m_rangeShade;
    Bitmap816* m_hoverRangeShade;

    // Defending hero's skills and mana before applying town bonuses.
    i32 OriginalAttackSkill;
    i32 OriginalDefenseSkill;
    i32 OriginalPowerSkill;
    i32 original_mana;
    // DamageWall changes the selected image as each section takes damage.
    Bitmap816* wallImages[kNumWallSections][MAX_WALL_LEVELS];
    i32 wallLevel[kNumWallSections];
    i32 wall_frame[kNumWallSections];

    // GetBackgroundName checks nearby trees at this map coordinate.
    type_point map_point;

    // The hex outline and fill images, ccellgrd.pcx and ccellshd.pcx.
    Bitmap816* CombatCellGrid;
    Bitmap816* CombatCellShaded;
    i32 ObstacleAnimationFrame;
    // Marked objects contribute to the next partial repaint.
    u8 bCreatureEffect[NUM_SIDES][MAX_COMBAT_ARMIES];
    u8 bHeroEffect[NUM_SIDES];
    u8 bFlagEffect[NUM_SIDES];
    u8 bArcherEffect[kNumArchers];

    // SetupCombat enables automatic retreat. Command processing can
    // disable it during the battle.
    bool auto_retreat_on;
    bool any_action_taken;

public:
    u8 m_obstacleAttackVisited[COMBAT_GRID_CELLS];

    combatManager();
    bool IsWinner(ECombatSide this_side) const;
    bool CombatIsOver() const;
    void ResetHitByCreature();
    void SetCombatViewArmy(i32 iNewCombatViewArmy);
    void GetHexXY(i32 hex, i32& x, i32& y);
    i32 ValidAttackHex(i32 hex);
    void HighlightHex(i32 hex);
    void HighlightHex(i32 x, i32 y);
    static TWallTargetId GetTargetWallIndex(i32 grid_index);
    void DamageWall(TWallTargetId target_wall, i32 damage);
    i32 GetGridIndex(i32 x, i32 y) const;
    static bool InCastle(i32 index);
    static bool LeftOfMoat(i32 index);
    // A wall hit takes effect partway through the explosion.
    enum { WALL_EXPLOSION_HIT_FRAME = 0x5 };
    bool enemy_is_adjacent(const army* current_army, i32 grid_index,
                         const army* excluded) const;
    bool is_adjacent(i32 first, i32 second) const;
    void ViewArmy(army* thisArmy, i32 isQuickView);
    void RemoveArmyFromGrid(const army& a);
    void PlaceArmyInGrid(const army& a, i32 hex);
    void InitiateSpell(SpellID spellToCast, TSpellCasterType creatureSpell);
    bool place_obstacle(i32 obstacle_id);
    bool layObstacle(i32 kind, i32 hex);

protected:
    // army::simple_move seeds the set of visited obstacles with the
    // stack's current footprint.
    void init_move(army* stack);
    friend class army;

public:
    bool check_obstacle_attacks(army* thisArmy, bool isWalking);

    void Close();
    void InitializeArchers();
    void UpdateArmyLuckAndMorale();
    void DoVictory(i32 winningGroup);
    void LootDeadHero(i32 side,
                      std::vector<type_artifact>& looted_artifacts);
    void CalculateGainedExperience(i32 side, i32* experience_gained);
private:
    bool check_fire_wall(i32 hex, army* current_army, bool is_walking);
    bool check_landmine(i32 hex, army* current_army, bool is_walking);
public:
    bool should_lower_door(army* this_army, i32 hex) const;
    i32 CheckApplyBadMorale(ECombatSide group, i32 index);
    void CheckApplyGoodMorale(ECombatSide group, i32 index);
    i32 ExperienceValueOfStack(i32 whichGroup);
    void MakeCreaturesVanish();
    bool IsQuickCombat() const;
    // HD+: the results window offers to fight the battle again by hand
    // (advManager::DoCombat says for which battles), and whether the
    // player took the offer.
    bool m_replayOffered;
    bool m_replayChosen;

private:
    void FreeArmies();

public:
    void SpellEffect(i32 effect, i32 hex, i32 iDelay,
                     bool leave_last_frame);
    void SpellEffect(i32 effect, army* target_army, i32 iDelay,
                     bool bDoWince);
    void MassSpellEffect(i32, army*, i32, bool);
    void MarkCreatureEffect(i32 group, i32 index);
    void RaiseDoor();
    void TestRaiseDoor();
    void LowerDoor();
    void ShootMissile(i32 startX, i32 startY, i32 destX, i32 destY,
                      const float* angles, const CSprite* missile);
    void ShootAnimatedMissile(i32 startX, i32 startY, i32 destX, i32 destY,
                              i32 nsprites, const float* angles,
                              const char* const* file_names);
    void ShootBallisticMissile(i32 startX, i32 startY, i32 destX, i32 destY,
                               const CSprite* missile);
    bool ShotIsNotOptimal(const army* attacker,
                                   const army* defender) const;
    bool ShotIsThroughWall(const army* shooter, i32 sourceIndex, i32 destIndex) const;
    bool InLineOfSight(i32 sourceIndex, i32 destIndex) const;
    static void GetMissileStartingPosition(TCreatureType army_type, i32 x, i32 y, EFacing facing,
                                          i32 dest_x, i32 dest_y,
                                          const CSprite* missile, i32* start_x,
                                          i32* start_y, i32* army_dir,
                                          i32* missile_frame);
    bool HexIsBlocked(i32 index) const;
    bool is_affected(const army*) const;
    bool IsInMoat(i32 hex, i32* index);

private:
    void LoadIcons();
    void FreeIcons();
    bool DoorCanBeLowered() const;

private:
    // Walking stacks stop the footstep sound when the moat hits them.
    bool check_moat_damage(i32 hex, army* stack, bool isWalking);

public:
    i32 Open(i32 newPriority);
    void InitNonVisualVars();
    void SetupAndLoadObstacles();
    void DetermineCombatTerrain();
    type_point GetMapPoint() const { return map_point; }
    const char* GetBackgroundName();
    void GenerateMap();
    void CombatSystemOptions();
    void PlaceObstacle(const TObstacle& obstacle, i32 id, i32 hex,
                       u32 attributes);
    void RemoveObstacle(i32 index);
    void PlaceAllObstacles();

private:
    void SetupAdjacencyArray();
    void UpdateArmyGroup(i32 whichSide);

public:
    i32 PlaceLargeObstacle(u32 terrain_mask,
                           u32 specialTerrainMask);
    static bool LoadWallTraitsTable();
    void RaiseUndead(i32 side);
    void LearnSpellFromEagleEye(i32 side);
    void ResetLimitCreature();
    void SetupGridForArmy(const army* thisArmy);
    i32 UpdateGrid(i32 bPostGridIsClean, i32 bSetupGrid);
    i32 UpdateGridMarks(i32 bPostGridIsClean, i32 bSetupGrid);
    void ComposeBackground();
    void DrawBackground();
    void DrawScene();
    void ComposeScene(Bitmap16Bit* target);
    bool IsObstacleShown(const TObstacle& obstacle) const;
    void DescribePictures();
    void IncludeChangedPictures();
    void KeepShownPictures();
    Bitmap16Bit* GetCanvas(i32& x, i32& y) const;
    void CopyMouseHex(const hexcell& hex, bool save);
    void UnshadeMouseGrid();
    void ShadeMouseGrid();
    void DrawReference(Bitmap16Bit* target, army* flier, i32 x, i32 y);
    void UpdateCombatArea();
    bool HandleCombatPlayerDrop(u32 dpid, message& msg);
    bool is_computer_action() const;

    void UpdateMouseGrid(i32 iNewMouseGridIndex, const std::vector<i32>& hexes,
                         bool forceUpdate);
    void UpdateMouseGrid(i32 iNewMouseGridIndex, i32 bAllowDuringAction);
    void UpdateCombatArea(const SLimitData& area);
    void UpdateCombatArea(i32 x, i32 y, i32 width, i32 height);
    bool ScrollTo(SLimitData extent, bool draw,
                  bool doscroll_x, bool doscroll_y);
    // Normally refresh the background and show the frame immediately.
    void DrawFrame(bool update = true,
                   bool bLimitCreatureEffect = false,
                   bool bLimitDraw = false, i32 iDelay = 0,
                   bool bRefreshBackground = true,
                   bool bDoDelayTil = false);
    i32 DrawArcher(const CSprite* sprite, i32 sequence, i32 frame,
                   i32 x, i32 y, SLimitData* psLimitData,
                   bool isFlipped, bool colorRow);

    static bool ValidHex(i32 iHex);
    void do_animations();
    void CycleCombatScreen();
    i32 DrawCreature(const CSprite* sprite, i32 sequence, i32 frame,
                     i32 x, i32 y, struct SLimitData* psLimitData,
                     i32 id, bool isFlipped, i32 iColor);
    i32 DrawCreatureAlpha(const CSprite* sprite, i32 sequence, i32 frame,
                          i32 x, i32 y, SLimitData* psLimitData,
                          bool isFlipped, i32 iColor);
    i32 DrawCombatHero(const CSprite* sprite, i32 sequence, i32 frame,
                       i32 x, i32 y, SLimitData* psLimitData,
                       bool isFlipped);
    i32 DrawSpriteObject(const CSprite* sprite, i32 frame, i32 x, i32 y,
                         bool isFlipped);
    i32 DrawSpellEffect(const CSprite* sprite, i32 frame, i32 x, i32 y,
                        bool isFlipped, bool isAlpha);
    i32 DrawWall(const Bitmap816* image, i32 x, i32 y, i32 w, i32 h,
                 i32 dx, i32 dy);
    i32 DrawObject(const Bitmap816* image, i32 x, i32 y);
    i32 DrawObstacle(const hexcell& c);
    i32 DrawMoatOverlay(i32 index);
    void DrawOccupant(i32 index, i32 iDrawPriority, i32 bNumBoxOnly);
    void DrawDeadOccupants(i32 index);
    void DrawWallAt(i32 hex_index, i32 dx);
    void DrawObstacleAt(i32 hex_index);
    i32 DrawCreatureAndHeroSubwindows();

private:
    void ComputeExtent(const CSprite* sprite, i32 sequence, i32 frame,
                       i32 x, i32 y, SLimitData* psLimitData, i32 isFlipped,
                       bool SaveBiggestExtent);

public:
    // Fire Wall starts at the aimed hex and continues one row above.
    // Advanced and Expert add a third cell two rows above the first.
    // GetSpellWallHex adjusts the middle cell for row parity and side.
    enum ESpellWallRowOffset {
        SPELL_WALL_BASE_ROW = 0,
        SPELL_WALL_FIRST_ROW = 1,
        SPELL_WALL_SECOND_ROW = 2
    };
    i32 GetSpellWallHex(i32 base_index, i32 row_offset, i32 side);
    void CheckChangeSelector();
    void CheckChangeHighlighter(i32 current_index);
    void TurnOffSelector(bool draw_it);
    void TurnOffHighlighter(bool draw_it);
    void SetCombatGrid(i32 bCombatShowEntireGrid, i32 bCombatShowMouseHex, i32 iCombatGridLevel,
                       bool draw_it_now);
    // The current tower fires at this slot in the attacking army.
    void KeepAttack(i32 iTowerPos);
    void chooseArrowTowerAction();
    // Both the arrow towers and the ballista use this target selector.
    i32 ChooseBallistaTarget(ECombatSide target_group, i32 attack_skill,
                             i32 average_damage);
    void kill_side(ECombatSide side);
    void checkRebirth();
    bool can_cast_spells(ECombatSide side, bool hero_spell) const;
    bool shacklesHold() const;
    bool canSurrender() const;
    // Area spells suppress individual messages but still apply every hit.
    enum DamagePurpose { EstimateDamage, SilentDamage, ReportDamage };
    i32 compute_fire_shield_damage(i32 damage, const army* attacker,
                                   const army* target,
                                   i32 target_hits, DamagePurpose purpose) const;
    void damage_message(const char* attacker, i32 attacker_qty,
                        i32 damage, const army* defender,
                        i32 deaths);
    void find_move_order(army_array* result);
    i32 get_total_combat_value(ECombatSide side, i32 lowest_attack,
                               i32 lowest_defense,
                               bool include_cripples) const;
    CSprite* LoadSpellEffect(i32 effect);

private:
    bool choose_to_run(const army* our_army,
                                const i32* enemy_attacks,
                                const searchArray* search_array);
    i32 get_attack_change(const army* current_army, const army* enemy,
                          type_AI_combat_parameters& data);
    void mark_firewalls(const army* current_army, i32* enemy_attacks,
                        type_AI_combat_parameters& estimate);
    bool move_toward(const army* current_army, i32 target_hex,
                              const i32* enemy_attacks,
                              bool consider_waiting);
    void mark_moats(const army* currentArmy, i32* enemyAttacks,
                    type_AI_combat_parameters& estimate);

public:
    bool choose_cyclops_action(i32 best_value, ECombatSide side,
                                        type_AI_combat_parameters& estimate);

private:
    bool choose_creature_spell(const army* current_army,
                                        i32& best_value,
                                        type_AI_combat_parameters& estimate);
    bool choose_melee_target(const army* current_army,
                           bool teleport,
                           i32& action_value,
                           type_AI_combat_parameters& estimate);
    bool choose_resurrect_action(
        const army* current_army, i32& best_value,
        type_AI_combat_parameters& estimate);
    i32 choose_shooter_target(const army* current_army,
                              type_AI_combat_parameters& data,
                              i32& best_value) const;
    bool choose_spell_action(const army* current_army,
                                      i32& best_value,
                                      type_AI_combat_parameters& estimate);
    i32 get_area_effect(ECombatSide side, const army* our_army,
                        i32 marked_enemies,
                        const type_AI_combat_parameters& estimate) const;
    void mark_enemy_attacks(const army* our_army, i32* enemy_attacks,
                            i32& dangerous_enemies,
                            const type_AI_combat_parameters& estimate) const;
    void mark_friendly_armies(const army* our_army, i32* enemy_attacks,
                              i32 marked_enemies,
                              const type_AI_combat_parameters& estimate) const;
    void mark_multiheaded_enemy(const army* our_army, const army* enemy,
                                i32* enemy_attacks, i32 limit_value,
                                searchArray* search_array,
                                const type_AI_combat_parameters& estimate) const;
    // The Faerie Dragon chooses a spell in addition to the earlier
    // creature casting paths.
    bool choose_dragon_spell(
        const army* currentArmy, i32& bestValue,
        type_AI_combat_parameters& estimate);

public:
    void berserk_attack(army* current_army, const army* target);
    void berserk_attack_nearer_hex(army* current_army, const army* target);
    i32 choose_melee_action(const army* current_army, bool teleport,
                            bool simulated, ECombatSide side);
    bool failed_siege();
    void find_AI_targets(ECombatSide our_group, const army* current_army,
                         bool melee_only,
                         const type_AI_combat_parameters& data,
                         searchArray* search_array);
    bool is_valid_teleport(const army* this_army, i32 new_hex);
    bool is_valid_teleport(const army* this_army, i32 new_hex, TSkillMastery mastery);
    void simulate_combat(ECombatSide our_group, bool checking_surrender);
    bool valid_wall_target(TWallTargetId wall);
    void DoCompAI(ECombatSide whichGroup);
    bool DoSpellAI();
    i32 retreatValue(ECombatSide side) const;
    bool AICheckRetreat();
    void ClearEffects();
    void CheckGetAIMove();
    bool AbleToSummonElemental(SpellID spell, i32 side);
    i32 GetNextChainLightningTarget(const army* lastTargetArmy,
                                    i32 bUseSRandom);
    i32 EffectSpellCreateCreature(i32, i32);
    bool is_outside_placement_boundry(i32 group, i32 index);

private:
    bool automate_catapult();
    bool attempt_shooter_defense(
        const army* current_army, const searchArray* search_array,
        const type_AI_combat_parameters& estimate);
    bool choose_defense_hex(const army* current_army,
                                     const army* client, i32& best_hex,
                                     i32& open_hexes,
                                     const searchArray* search_array);
    void choose_shooter_action(const army* current_army,
                               bool simulated, ECombatSide side);
    bool has_ranged_advantage(
        type_AI_combat_parameters& data);
    void place_shooter(const army* current_army);
    bool should_stay_in_castle(
        type_AI_combat_parameters& estimate);
    bool show_creature_spell_error(char* buffer,
                                   const army* current_army);
    void show_eagle_eye(i32 winning_group, i32 dialog_timeout);
    void show_looted_artifacts(std::vector<type_artifact>& looted_artifacts,
                               i32 dialog_timeout);
    i32 simulate_actions(army_array& list, i32 i,
                         ECombatSide our_group);
    void simulate_melee_attack(army* current_army, i32 hex, army* target,
                               i32 enemy_hex, ECombatSide our_group);
    void simulate_melee_attack(army* current_army, army* target,
                               ECombatSide our_group);

public:
    bool is_computer_action(const army* currentArmy) const;
    // Return true if the pointer changed.
    bool CheckSetMouseDirection(i32 x, i32 y, i32 hex);
    // A hover identifies the command that a click would execute.
    i32 GetCommand(i32 newIndex);
    void DoCommand(i32 command);
    i32 RightClick(i32 newIndex);
    // The spell book returns eSpellNone on cancellation.
    SpellID ViewSpells() const;
    // Claim a free or expendable slot on one side.
    static bool openArmySlot(const army& old);
    army* AddArmy(ECombatSide iSide, TCreatureType iMonType, i32 iMonQty, i32 iGridIndex,
                  i32 iSetAttributes, i32 bFizzleItIn);
#if HOMM3_FIX_BUGS
    // Tell whether AddArmy can find a slot.
    bool has_army_slot(i32 side) const;
#endif
    army* placeArmyAt(ECombatSide iSide, i32 iSlot, TCreatureType iMonType, i32 iMonQty,
                      i32 iGridIndex, i32 iSetAttributes, i32 bFizzleItIn, i32 retainedGeneration = 0);
    void ViewCastleBallista(i32 bIsQuickInfo);
    void markTowerForEffect(const army* tower);
    void demonic_resurrection(const army* caster, army* target);
    void remove_corpse(army* corpse);
    void remove_corpse(hexcell& hex, i32 group, i32 index);
    bool HasValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                             i32 casting_side,
                             bool first_target,
                             TSpellCasterType creature_spell);
    // HasValidSpellTarget tries ValidSpellTarget on each hex.
    bool ValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                          i32 targetIndex, i32 casting_side,
                          bool first_target,
                          TSpellCasterType creature_spell);
    void Resurrect(army* target_army, i32 hit_points_resurrected,
                   bool temporary);
    // The spell overload serves both Resurrection and Animate Dead.
    void Resurrect(SpellID spell, i32 target_hex, i32 power,
                   TSkillMastery mastery, const hero* casting_hero);
    i32 ComputeSpellDamage(SpellID id, i32 power, i32 spell_level,
                           const hero* casting_hero,
                           const hero* affected_hero,
                           const army* target_army,
                           DamagePurpose purpose) const;
    i32 ModifySpellDamage(i32 base_damage, i32 iSpellType,
                          const hero* castingHero, const hero* affectedHero,
                          const army* targetArmy,
                          DamagePurpose purpose) const;
    i32 ModifySpellDamageForSpells(i32 damage, i32 iSpellType,
                                   const army* targetArmy) const;
    void ComputeMaxExtent();

public:
    i32 get_surrender_cost();
    // Each stack rolls separately. ArmyEffected records the successes.
    void SetMassSpellInfluence(const hero* casting_hero, SpellID spell,
                               TSkillMastery level, i32 power,
                               i32 casting_side,
                               TSpellCasterType creature_spell);
    void AreaEffect(i32 targetCell, SpellID iSpellType, TSkillMastery mastery,
                    i32 power);
    void Armageddon(i32 level, i32 power);
    void ChainLightning(i32 index, i32 level, i32 power);
    void EffectSpellCure(i32*, i32, i32, i32);
    void EffectSpellResurrect(i32*, i32, i32);
    void TurnToStone(army*, i32, i32);
    void BloodLustEffect(army*, i32);
    void Earthquake(i32 level);
    void VaporizeCreature(i32, i32);
    void RippleCreature(i32, i32, i32);
    void CastMassSpell(i32, i32);
    void MirrorImage(i32 targetIndex, i32 level);
    army* CreateMirror(i32 targetIndex, ECombatSide side, i32 power, bool show);
    // The effect mask uses the same side and slot order as ArmyEffected.
    void ShowMassSpell(bool (&bEffected)[NUM_SIDES][MAX_COMBAT_ARMIES], i32 spellEffect,
                       bool bShowWince);
    // A free hex for a summons, in the column nearest to the side's edge that
    // has one. The row is drawn. INVALID_HEX_INDEX without any.
    i32 summonHex(ECombatSide side, TCreatureType type);
    void SummonElemental(SpellID spell, TCreatureType iMonType,
                         i32 iSpellPower, i32 level);
    void ResetBoltAngle(SBolt* psBolt);
    void DrawBolt(SBolt* psBolt, i32 iDrawLength);
    void AddBolt(SBolt* psBolt, i32 iSourceX, i32 iSourceY, i32 iDestX,
                 i32 iDestY, i32 iSplitFrequency, i32 iStartThickness,
                 i32 iEndThickness, i32 iColor, i32 iAngleDistortMin,
                 i32 iAngleDistortMax, i32 iSegmentLength,
                 i32 bDistortAlways);
    // The Enchanter fires a magical bolt.
    void shoot_magic_arrow(i32 x, i32 y, const army* target);

    void mark_area_effect(i32 target_hex, i32 radius,
                          bool include_center,
                          std::vector<i32>& result);
    void SpellTargetMessage(i32 spellId, i32 targetIndex,
                            bool first_target);
    void DoBolt(i32 bHandleResets, i32 iSourceX, i32 iSourceY, i32 iDestX,
                i32 iDestY, i32 iSplitFrequency, i32 iMaxSplitLength,
                i32 iStartThickness, i32 iEndThickness, i32 iColor,
                i32 iAngleDistortMin, i32 iAngleDistortMax,
                i32 iSegmentLength, i32 iDrawsPerSegment,
                i32 bDistortAlways, i32 iDelay,
                i32 bFlashLighten);
    void DoLuck(i32 iTargetGroup, i32 iTargetIndex);
    void display_failure_reason(SpellID spell, const char* msg,
                                i32 hex);

private:
    std::string get_failure_reason(SpellID spell, const char* msg,
                                   i32 hex);

public:
    void mark_berserk_area_effect(i32 target_hex, TSkillMastery mastery,
                                  std::vector<i32>& result);
    static i32 get_distance(tagPOINT start, tagPOINT stop);
    static i32 get_distance(i32 start, i32 stop);
    // The axial coordinate conversions use Win32 points.
    static tagPOINT hex_to_point(i32 hex);
    static i32 point_to_hex(tagPOINT point);
    void mark_wall_area_effect(i32 target_hex, TSkillMastery mastery,
                               std::vector<i32>& result);
    bool ValidSpellTargetArmy(SpellID spellId, i32 casting_side,
                              const army* targetArmy,
                              bool first_target,
                              TSpellCasterType creature_spell) const;
    void CastSpell(SpellID spellId, i32 targetIndex,
                   TSpellCasterType bIsMonsterSpell, i32 secondaryIndex,
                   TSkillMastery monster_skill, i32 monster_power);
    TSkillMastery targetMastery(const hero& caster, SpellID spellId, TSpellCasterType source) const;
    // double: the original returns the chance near a Unicorn unrounded.
    double SpellCastWorkChance(SpellID spellId, i32 casting_side,
                              const army* target_army,
                              bool redirected,
                              bool first_target,
                              TSpellCasterType creature_spell, bool hostile = false) const;
    bool SpellCastWorks(SpellID spellId, i32 casting_side,
                        const army* target_army,
                        bool redirected,
                        TSpellCasterType creature_spell) const;
    army* find_resurrection_target(i32 iArmyGroup, i32 targetIndex,
                                   TSpellCasterType creature_spell,
                                   SpellID tested = eSpellResurrection);
    army* find_animate_dead_target(i32 iArmyGroup, i32 targetIndex);

    // Resurrection, Animate Dead and the first Sacrifice target can
    // select a fallen stack.
    army* find_spell_target(SpellID spell, i32 side, i32 hex,
                          bool first_target,
                          TSpellCasterType creature_spell);

    struct SacrificeTargets {
        army* recipient;
        army* donor;
        bool valid() const { return recipient && donor; }
        bool unchanged(const SacrificeTargets& other) const
        {
            return valid() && recipient == other.recipient && donor == other.donor;
        }
    };
    SacrificeTargets sacrifice_targets(i32 recipientHex, i32 donorHex, TSpellCasterType source);
    static i32 sacrifice_amount(const army& donor, i32 power, TSkillMastery mastery);

    static bool InCombatArea(i32 x, i32 y);

    army* get_current_army();

    const army* get_current_army() const;

    i32 get_wall_strength(TWallTargetId target) const;
    void PowEffect(TSpellEffectID spellEffect, i32 bResetLimitCreature);
    void ShowSpellMessage(TSpellCasterType bIsMonsterSpell, i32 spellId,
                          army* targetArmy);

    army* find_resurrection_target(SpellID spell, i32 group, i32 hex,
                                   TSpellCasterType creature_spell);

    army* find_demonic_resurrection_target(i32 iArmyGroup, i32 targetIndex);
    void ShowSpellCastFailure(army* targetArmy, i32 spellId);

    static i32 GetHexIndex(i32 x, i32 y);

    bool RowIsOdd(i32 y) const;

    hexcell& GetCell(i32 x, i32 y);

    TObstacle& GetObstacle(i32 index);

    static i32 GridY(i32 index);

    static i32 GridX(i32 index);

    static bool InInvisibleColumn(i32 index);

    bool is_in_second_phase() const;
    void mark_area_effect(SpellID spell, i32 target_hex,
                          TSkillMastery mastery,
                          army_array& result);
    void mark_area_effect(i32 target_hex, i32 radius,
                              bool include_center,
                              army_array& result);
    void mark_berserk_area_effect(i32 target_hex,
                                  TSkillMastery mastery,
                                  army_array& result);
    void SetupCombat(type_point point, hero* leftHero,
                     armyGroup* leftArmyGroup, i32 right_player,
                     town* rightTown, hero* rightHero,
                     armyGroup* rightArmyGroup, i32 x, i32 y, i32 iSeed,
                     bool is_surrounded);
    bool NextArmy(bool checking_for_bad_morale);
    void SetNextArmy(ECombatSide group, i32 index);

    static float ComputeDamageModifier(i32 attack, i32 defense);

private:
    void CombineGroups(armyGroup* src, armyGroup* dest);

    void LoadArmies(bool is_surrounded);
    void CheckNativeTerrain();

public:
    bool check_fear(army* selected);
    bool moves_first(const army* incumbent, const army* candidate);
    // What moves_first weighs, taken from a stack now or for a later
    // round, and the rule itself: in the second phase of a round (after
    // the waiting stacks are released) slower stacks go first, and equal
    // speeds alternate with the side that acted last.
    struct TTurnOrderKey {
        bool morale;
        TCreatureType type;
        // A catapult that shoots at the walls.
        bool siege;
        i32 speed;
        ECombatSide group;
        i32 index;
    };
    static bool acts_first(const TTurnOrderKey& incumbent,
                           const TTurnOrderKey& candidate,
                           bool secondPhase, ECombatSide lastGroup);
    // The turns NextArmy will hand out from now on, the current stack's
    // first, then the rest of this round and the rounds after it, until
    // count turns are listed: the battle queue. Bad morale and fear are
    // rolled only when a turn starts, so they are not foreseen; nor is
    // anything the stacks will still do to each other.
    struct TPredictedTurn {
        // roundsAhead of the turns in the round being fought.
        enum { THIS_ROUND = 0 };
        army* stack;
        i32 roundsAhead;
    };
    void PredictTurnOrder(std::vector<TPredictedTurn>& turns,
                          u32 count);
    virtual i32 Main(message& msg);
    i32 ProcessCombatMsg(message& msg);
    bool HandleWindowKeys(message& msg);
    void FinishQuickly();
    bool FinishingQuickly() const { return m_quickFinish; }
    bool LocalHumanAgainstComputer() const;
    // Leave the battle, and the game with it, for the load screen, a
    // restart or the main menu (TLeaveGame): nothing of the battle is
    // applied. HD edition.
    void LeaveBattle(i32 command);
    // HD edition: show the given stack's movement range over the current
    // stack's, as far as the settings allow, and the hexes the pointer's
    // shadow covers. The other stack's range holds the hexes it reaches
    // past the other stacks (HOVER_RANGE_REACH) and those it would reach
    // if no stack stood in its way (HOVER_RANGE_FREE_REACH).
    enum { HOVER_RANGE_NONE = 0, HOVER_RANGE_REACH = 1, HOVER_RANGE_FREE_REACH = 2 };
    void ShowHoverRange(army* stack);
    void FindHoverRange();
    void DrawHoverRange();
    bool PointerShadowHexes(i32 hex, std::vector<i32>& hexes);
    bool TacticsSelect(i32 hex);
    army* StackUnderPointer(const message& msg);
    static bool HDHoverExtensions();
    i32 ProcessNextAction(message& msg, bool automaticTurn);
    i32 ValidHexToStandOn(i32) const;
    void SetCombatDirections(i32 hex);
    i32 DoSurrender();
    i32 CheckWin(message* msg);
    void DoLoseWindow();
    void end_placement();
    void ResetRound();
    void ClearWinLoseBottom(heroWindow*);
    void ShowWinLoseArtifact(heroWindow*, i32);
    // Enable commands for the new active stack.
    void GetControl();
    void SetControlButtons();
    i32 GetPointer(i32 inCombatCommand, i32 iHexIndex);
    void ResetMouse();
    void NoShowCombatLog(char*);
    void ResetCycleTimers();
    void ResetCyclingCreatures();
    void CombatMessage(i32 command);

private:
    std::string get_tower_string(TWallSection wall, i32 archers,
                                 i32 skill) const;
    void auto_resolve_combat();
    bool automate_first_aid_tent();

public:
    bool CheckCastleAttack();

private:
    void process_first_aid(army* current_army);
    bool process_move_then_attack(message& msg);
};

inline bool combatManager::ValidHex(i32 iHex)
{
    return iHex >= 0 && iHex < COMBAT_GRID_CELLS;
}

inline army* combatManager::find_resurrection_target(SpellID spell, i32 group, i32 hex,
                               TSpellCasterType creature_spell)
{
    if (spell == eSpellAnimateDead)
        return find_animate_dead_target(group, hex);
    return find_resurrection_target(group, hex, creature_spell);
}

inline i32 combatManager::get_wall_strength(TWallTargetId target) const
{
    return wallLevel[wallTargets[target].wall];
}

inline army* combatManager::get_current_army()
{
    return &Armies[currArmyGroup][currArmyIndex];
}

inline const army* combatManager::get_current_army() const
{
    return &Armies[currArmyGroup][currArmyIndex];
}

// The combat controls occupy the strip below this area.
inline bool combatManager::InCombatArea(i32 x, i32 y)
{
    return x >= 0 && x < LAYOUT_WIDTH && y >= 0 && y < COMBAT_AREA_HEIGHT;
}

inline bool combatManager::is_in_second_phase() const
{
    return in_second_phase;
}

inline i32 combatManager::GetHexIndex(i32 x, i32 y)
{
    return y * COMBAT_GRID_ROW_STRIDE + x;
}

inline bool combatManager::RowIsOdd(i32 y) const
{
    return (y & 1) != 0;
}

inline i32 combatManager::GridY(i32 index)
{
    return index / COMBAT_GRID_ROW_STRIDE;
}

inline i32 combatManager::GridX(i32 index)
{
    return index % COMBAT_GRID_ROW_STRIDE;
}

// Exclude the two margin columns of a valid row.
inline bool combatManager::InInvisibleColumn(i32 index)
{
    if (!ValidHex(index))
        return false;
    i32 column = GridX(index);
    return column == 0 || column == COMBAT_GRID_LAST_COLUMN;
}

inline hexcell& combatManager::GetCell(i32 x, i32 y)
{
    return cell[GetHexIndex(x, y)];
}

// The argument identifies a hex. Its cell supplies the obstacle index.
//
// The path, message and drawing code also index the obstacle vector
// directly.
inline combatManager::TObstacle& combatManager::GetObstacle(i32 index)
{
    return Obstacles[cell[index].obstacleIndex];
}

inline void combatManager::MarkCreatureEffect(i32 group, i32 index)
{
    if (Armies[group][index].armyType == eCreatureArrowTower)
        markTowerForEffect(&Armies[group][index]);
    else
        bCreatureEffect[group][index] = 1;
}

extern combatManager* gpCombatManager;

// The AI and combat dialog use the same offered surrender price.
extern i32 giSurrenderCost;
// Set while the combat action runs. A win clears it before ResetMouse.
extern i32 gbProcessingCombatAction;

// SetupCombat saves the incoming random seed.
extern i32 giSeed;

// Base damage per town type. The path search also uses this damage to
// decide whether forcing a stack into the moat is worthwhile.
//
// SetupAndLoadObstacles reads the Tower entry.
extern const i32 g_moatDamage[];

extern const char* g_moatAttackMessages[kNumTownTypes];

#endif
