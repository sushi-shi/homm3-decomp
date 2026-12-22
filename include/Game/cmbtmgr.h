#ifndef HOMM3_CMBTMGR_H
#define HOMM3_CMBTMGR_H

#include <set>
#include <vector>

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
    int m_sourceX;
    int m_sourceY;
    int m_destX;
    int m_destY;
    int m_splitFrequency;
    // Interpolate the thickness over the length of the bolt.
    int m_thickness;
    int m_color;
    int m_field1c;
    int m_segmentLength;
    // Fractional drawing position.
    float m_x;
    float m_y;
    // DrawBolt truncates the position to whole pixels.
    int m_pixelX;
    int m_pixelY;
    // Most bolts use the larger component of the displacement. Spectrum
    // bolts use the horizontal axis when starting on a vertical edge.
    int m_shallow;
    float m_angle;
    // The distorted angle used for forks.
    float m_distortedAngle;
    // A completed branch no longer turns or splits.
    int m_atDestination;
    // Within 15 pixels the bolt stops turning and continues straight.
    int m_nearDestination;
    // Finish within two pixels or when the Manhattan distance rises by
    // more than one pixel above the closest approach.
    int m_closestDistance;
    // Inclusive pixel offsets across the width of the line.
    int m_spanFirst;
    int m_spanLast;
    // The most recent fork becomes the origin for the next split test.
    int m_startX;
    int m_startY;
    int m_startThickness;
    int m_endThickness;
    // Straight-line distance between the clamped endpoints.
    int m_totalLength;
    int m_angleDistortMin;
    int m_angleDistortMax;
    // 0 at the source, 1 at the destination.
    float m_progress;
    int m_distortAlways;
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
const int TACTICS_COLUMNS_PER_LEVEL = 2;

// When planning beyond this turn, search up to this cost instead of
// stopping at the stack's speed.
const int COMBAT_PATH_SEARCH_LIMIT = 127;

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
    COMBAT_ACTION_SKIP_TURN = 12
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

class combatManager HOMM3_FINAL : public baseManager {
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
        unsigned short m_terrainMask;
        unsigned short m_specialTerrainMask;
        unsigned char height;
        unsigned char width;
        unsigned char numSquares;
        bool underlay;
        signed char sOffsets[8];
        const char* FileName;
    };

    // Each placed obstacle keeps its sprite and a pointer to its shape.
    struct TObstacle {
    public:
        // RemoveObstacle releases the sprite with Dispose.
        CSprite* sprite;
        const TObstacleInfo* info;
        unsigned char grid_index;
        // The owner always sees the obstacle. Revealing it makes it
        // visible to both sides.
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

    static const SLimitData CombatAreaLimits;
    static const SLimitData CombatAreaLimits_Visible;
    // One entry per row, specified in combat-cell coordinates.
    static const unsigned char moatCell[];
    static const unsigned char moat2Cell[];
    static const unsigned char wallCell[];

    static const unsigned char leftCell[];
    static const float CombatSpeedMod[COMBAT_SPEED_COUNT];

    bool ScrollTo(int x, int y, bool draw, bool doscroll_x, bool doscroll_y);
    bool ScrollTo(int x, int y, int width, int height, bool draw,
                  bool doscroll_x, bool doscroll_y);
    static const SLimitData GridAreaLimits;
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
        int castX;
        int castY;
        int castFrame;
    };
    static const SCmbtHero sCmbtHero[][2];
    static const TObstacleInfo ObstacleInfo[];
    static const TObstacleInfo QuicksandInfo[];
    static const TObstacleInfo LandMineInfo[];
    static const TObstacleInfo WallObstacleInfo[];
    // Each large obstacle has one background image and up to 25
    // blocked squares. PlaceLargeObstacle and DrawBackground share the row.
    struct SElevationOverlay {
        unsigned short terrainMask;
        unsigned short m_specialTerrainMask;
        int x;
        int y;
        short blockedSquares[25];
        const char* FileName;
    };
    static const SElevationOverlay sElevationOverlay[];

public:
    // The wall table supplies coordinates and images. The loader
    // fills in the name and hit points.
    struct TWallTraits {
        short x;
        short y;
        short hex;
        const char* filenames[MAX_WALL_LEVELS];
        const char* name;
        short hitpoints;
    };

private:
    static TWallTraits akWallTraits[][kNumWallSections];

public:
    // Each attackable section supplies an aim point and an optional
    // blocked row. The main building has no blocked row.
    struct TWallTarget {
        short target_hex;
        short blocked_row;
        short hit_x;
        short hit_y;
        TWallSection wall;

        int get_blocked_hex() const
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
        int X;
        int Y;
        EFacing Facing;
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
    // ShowSpellMessage identifies the casting hero, stack or artifact.
    enum TSpellCasterType {
        eCasterHero = 0,
        eCasterCreature = 1,
        eCasterArtifact = 2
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
    // Open pauses the network handler until Close.
    CNetMsgHandlerPause* netMsgHandlerPause;
    // The pending action and its operands. For a melee attack, the
    // extra value is the destination hex and the grid index is the
    // victim's hex. A spell uses the extra value for its ID and both
    // grid indices for targets.
    int giNextAction;
    int giNextActionExtra;
    int giNextActionGridIndex;
    int giNextActionGridIndex2;
    // Grid updates compare old and new shading to repaint changed cells.
    unsigned char iLastDrawGridShade[COMBAT_GRID_CELLS];
    unsigned char iCurDrawGridShade[COMBAT_GRID_CELLS];
    hexcell cell[COMBAT_GRID_CELLS];
    // PlaceAllObstacles uses the base terrain unless special terrain applies.
    int combatTerrain;
    int combatFringe;
    int iCombatCycleType;
    int iElevationOverlay;
    // RaiseDoor and LowerDoor step through the TDoorStatus values.
    int iDoorStatus;
    bool bMoatOn;
    // A wide moat has a second row of cells outside the first.
    bool moatIsWide;
    // Saved battlefield images before and after the hex grid is drawn.
    Bitmap16Bit* SaveScreenPreGrid;
    Bitmap16Bit* SaveScreenPostGrid;
    Bitmap16Bit* combatMouseBackground;
    // CombatSystemOptions clears this flag after the modal dialog closes.
    int bBackgroundDrawn;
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
    int iSideSpellPower[NUM_SIDES];
    // Queue the heroes' defeat and victory reactions. Each can play
    // once per round for each side.
    unsigned char PlayDoh[NUM_SIDES];
    unsigned char PlayYeah[NUM_SIDES];
    unsigned char DohPlayedThisRound[NUM_SIDES];
    unsigned char YeahPlayedThisRound[NUM_SIDES];
    // Hero and flag animation. ResetCycleTimers stamps both heroes
    // with a single clock reading.
    int cmbtHeroFrameType[NUM_SIDES];
    int cmbtHeroFrameIndex[NUM_SIDES];
    int cmbtHeroDataSet[NUM_SIDES];
    unsigned long cmbtHeroLastFidgetTime[NUM_SIDES];
    CSprite* cmbtHero[NUM_SIDES];
    CSprite* cmbtHeroFlag[NUM_SIDES];
    int cmbtHeroFlagFrame[NUM_SIDES];
    SLimitData sCmbtHeroLimitData[NUM_SIDES];
    SLimitData sCmbtHeroFlagLimitData[NUM_SIDES];
    // Spells observed by each side for Eagle Eye.
    std::set<SpellID> EagleEyeSpellLearned[NUM_SIDES];
    // Mark affected stacks for mass spells and Chain Lightning.
    bool ArmyEffected[NUM_SIDES][MAX_COMBAT_ARMIES];
    // SetupCombat records human and local control separately.
    unsigned char IsHuman[NUM_SIDES];
    unsigned char IsLocalHuman[NUM_SIDES];
    // A side without an adventure-map player uses -1.
    int iPlayer[NUM_SIDES];
    // Resolve Angelic Alliance and Armor of the Damned once per side.
    unsigned char m_artifactCastPending[NUM_SIDES];
    // SetupCombat checks for Angelic Alliance before calculating morale.
    bool m_hasAngelicAlliance[NUM_SIDES];
    // A hero can cast once per round unless DebugNoSpellLimit is set.
    int bSpellsCast[NUM_SIDES];
    int numArmies[NUM_SIDES];
    // The adventure-map armies receive the surviving troops.
    armyGroup* ArmyGroups[NUM_SIDES];
    army Armies[NUM_SIDES][MAX_COMBAT_ARMIES + 1];
    // A stack lets its side see concealed traps on this terrain.
    unsigned char OnNativeTerrain[NUM_SIDES];
    // ResetRound increments the counter. Enchanters on this side
    // can cast again after three rounds.
    int m_turnSinceLastEnchanter[NUM_SIDES];
    // The first elemental summoned locks this side to the same type.
    TCreatureType SummonedElemental[NUM_SIDES];
    // A dropped player also counts as having retreated.
    unsigned char SideRetreated[NUM_SIDES];
    unsigned char SideSurrendered[NUM_SIDES];
    // The local machine can issue commands for this battle.
    int gbThisNetHasControl;
    // Owner and slot of the acting stack.
    ECombatSide currArmyGroup;
    int currArmyIndex;
    // Hypnotize changes control without changing the owner.
    ECombatSide currControl;
    // Enable the automatic combat and war-machine preferences.
    int autoCombatOn;
    // The selected stack wears an outline except while moving.
    army* m_selectorArmy;
    // TurnOffHighlighter clears this separate highlight.
    bool highlighterOn;
    int highlighterIndex;
    int lastCellIndex;
    int lastMoveToIndex;
    int lastCommand;
    int combatCommand;
    unsigned char CastleAttackDone;
    // LoadSpellEffect caches the sprite. PowEffect advances the frame.
    CSprite* gCurLoadedSpellIcon;
    int gCurLoadedSpellEffect;
    int gCurSpellEffectFrame;
    TFortificationLevel fortificationLevel;
    int bBattleOver;
    TCombatWindow* mainWindow;
    int bCombatShowIt;
    iconWidget* iconWidgetWL[25];
    textWidget* textWidgetWL[25];
    // SetCombatDirections records a cursor frame and a target hex
    // for each approach angle.
    type_combat_cursor attack_cursor[COMBAT_ATTACK_ANGLE_COUNT];
    long attack_hex[COMBAT_ATTACK_ANGLE_COUNT];
    // Update the pointer only when its frame changes.
    type_combat_cursor last_attack_cursor;
    int iTtlCombatDirections;
    int iBackgroundFrame;
    // A dead stack that leaves no corpse disappears in two passes.
    // MakeCreaturesVanish first marks the effect and then clears the hex.
    // Each side has twenty flag slots despite the spare entry in Armies.
    unsigned char bCreatureVanish[NUM_SIDES][MAX_COMBAT_ARMIES];
    bool bSomeCreaturesVanish;
    // Borrowed from the background-name tables.
    const char* cBkgName;
    // Six neighbors per cell. A missing neighbor has index -1.
    struct adjacency_array {
        short operator[](ECombatDirection direction) const { return adjacent[direction]; }
        short& operator[](ECombatDirection direction) { return adjacent[direction]; }
    private:
        short adjacent[COMBAT_DIRECTION_COUNT];
    };
    adjacency_array gAdjacentIndex[COMBAT_GRID_CELLS];
    bool SaveBiggestExtent;
    int LimitToExtent;
    int ComputeExtentOnly;
    SLimitData Extent;
    // InitNonVisualVars sets 3 before CheckWin resolves the outcome.
    int winner;
    // If the raised troops cannot join, retry with their upgraded type
    // at two thirds of the count, rounded up.
    int SkeletonsCreated;
    TCreatureType skeleton_type;
    // CmNumWin.pcx frames the troop count.
    Bitmap816* NumberWindow;
    // Each hex covered by an obstacle stores its index in this list.
    TObstacleVector Obstacles;
    // During placement the movement search uses a speed limit of 99.
    bool InPlacementPhase;
    long turn_number;
    // Attacker's Tactics level minus defender's. The sign determines
    // which side places its stacks.
    int BattleTacticsAdvantage;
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
    int m_quickCombatBeforeFinish;
    // HD edition: the stack under the pointer (on the battlefield or in
    // the queue), the one whose movement range is shown beside the
    // current stack's, Shift or Ctrl held to show it, and the shades.
    army* m_pointerStack;
    army* m_hoverRangeStack;
    unsigned char m_hoverRange[COMBAT_GRID_CELLS];
    bool m_rangeKeyHeld;
    Bitmap816* m_rangeShade;
    Bitmap816* m_hoverRangeShade;

    // Defending hero's skills and mana before applying town bonuses.
    int OriginalAttackSkill;
    int OriginalDefenseSkill;
    int OriginalPowerSkill;
    int original_mana;
    // DamageWall changes the selected image as each section takes damage.
    Bitmap816* wallImages[kNumWallSections][MAX_WALL_LEVELS];
    int wallLevel[kNumWallSections];
    int wall_frame[kNumWallSections];

    // GetBackgroundName checks nearby trees at this map coordinate.
    type_point map_point;

    // The hex outline and fill images, ccellgrd.pcx and ccellshd.pcx.
    Bitmap816* CombatCellGrid;
    Bitmap816* CombatCellShaded;
    int ObstacleAnimationFrame;
    // Marked objects contribute to the next partial repaint.
    unsigned char bCreatureEffect[NUM_SIDES][MAX_COMBAT_ARMIES];
    unsigned char bHeroEffect[NUM_SIDES];
    unsigned char bFlagEffect[NUM_SIDES];
    unsigned char bArcherEffect[kNumArchers];

    // SetupCombat enables automatic retreat. Command processing can
    // disable it during the battle.
    bool auto_retreat_on;
    bool any_action_taken;

public:
    unsigned char m_obstacleAttackVisited[COMBAT_GRID_CELLS];

    combatManager();
    bool IsWinner(ECombatSide this_side) const;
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
    // A wall hit takes effect partway through the explosion.
    enum { WALL_EXPLOSION_HIT_FRAME = 0x5 };
    bool enemy_is_adjacent(const army* current_army, int grid_index,
                         const army* excluded) const;
    bool is_adjacent(int first, int second) const;
    void ViewArmy(army* thisArmy, int isQuickView);
    void RemoveArmyFromGrid(const army& a);
    void PlaceArmyInGrid(const army& a, int hex);
    void InitiateSpell(SpellID spellToCast, TSpellCasterType creatureSpell);
    bool place_obstacle(int obstacle_id);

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
    void DoVictory(int winningGroup);
    void LootDeadHero(int side,
                      std::vector<type_artifact>& looted_artifacts);
    void CalculateGainedExperience(int side, int* experience_gained);
private:
    bool check_fire_wall(long hex, army* current_army, bool is_walking);
    bool check_landmine(long hex, army* current_army, bool is_walking);
public:
    bool should_lower_door(army* this_army, long hex) const;
    int CheckApplyBadMorale(ECombatSide group, int index);
    void CheckApplyGoodMorale(ECombatSide group, int index);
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
    void MarkCreatureEffect(int group, int index);
    void RaiseDoor();
    void TestRaiseDoor();
    void LowerDoor();
    void ShootMissile(int startX, int startY, int destX, int destY,
                      const float* angles, const CSprite* missile);
    void ShootAnimatedMissile(int startX, int startY, int destX, int destY,
                              int nsprites, const float* angles,
                              const char* const* file_names);
    void ShootBallisticMissile(int startX, int startY, int destX, int destY,
                               const CSprite* missile);
    bool ShotIsNotOptimal(const army* attacker,
                                   const army* defender) const;
    bool ShotIsThroughWall(const army* shooter, int sourceIndex, int destIndex) const;
    bool InLineOfSight(int sourceIndex, int destIndex) const;
    static void GetMissileStartingPosition(TCreatureType army_type, int x, int y, EFacing facing,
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

private:
    // Walking stacks stop the footstep sound when the moat hits them.
    bool check_moat_damage(long hex, army* stack, bool isWalking);

public:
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
    void RaiseUndead(int side);
    void LearnSpellFromEagleEye(int side);
    void ResetLimitCreature();
    void SetupGridForArmy(const army* thisArmy);
    int UpdateGrid(int bPostGridIsClean, int bSetupGrid);
    void DrawBackground();
    void UpdateCombatArea();
    bool HandleCombatPlayerDrop(unsigned long dpid, message& msg);
    bool is_computer_action() const;

    void UpdateMouseGrid(int iNewMouseGridIndex, const std::vector<long>& hexes,
                         bool forceUpdate);
    void UpdateMouseGrid(int iNewMouseGridIndex, int bAllowDuringAction);
    void UpdateCombatArea(const SLimitData& area);
    void UpdateCombatArea(int x, int y, int width, int height);
    bool ScrollTo(SLimitData extent, bool draw,
                  bool doscroll_x, bool doscroll_y);
    // Normally refresh the background and show the frame immediately.
    void DrawFrame(bool update = true,
                   bool bLimitCreatureEffect = false,
                   bool bLimitDraw = false, int iDelay = 0,
                   bool bRefreshBackground = true,
                   bool bDoDelayTil = false);
    int DrawArcher(const CSprite* sprite, int sequence, int frame,
                   int x, int y, SLimitData* psLimitData,
                   bool isFlipped, bool colorRow);

    static bool ValidHex(int iHex);
    void do_animations();
    void CycleCombatScreen();
    int DrawCreature(const CSprite* sprite, int sequence, int frame,
                     int x, int y, struct SLimitData* psLimitData,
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
    // Fire Wall starts at the aimed hex and continues one row above.
    // Advanced and Expert add a third cell two rows above the first.
    // GetSpellWallHex adjusts the middle cell for row parity and side.
    enum ESpellWallRowOffset {
        SPELL_WALL_BASE_ROW = 0,
        SPELL_WALL_FIRST_ROW = 1,
        SPELL_WALL_SECOND_ROW = 2
    };
    int GetSpellWallHex(int base_index, int row_offset, int side);
    void CheckChangeSelector();
    void CheckChangeHighlighter(int current_index);
    void TurnOffSelector(bool draw_it);
    void TurnOffHighlighter(bool draw_it);
    void SetCombatGrid(int bCombatShowEntireGrid, int bCombatShowMouseHex, int iCombatGridLevel,
                       bool draw_it_now);
    // The current tower fires at this slot in the attacking army.
    void KeepAttack(int iTowerPos);
    void chooseArrowTowerAction();
    // Both the arrow towers and the ballista use this target selector.
    int ChooseBallistaTarget(ECombatSide target_group, int attack_skill,
                             int average_damage);
    void kill_side(ECombatSide side);
    void checkRebirth();
    bool can_cast_spells(ECombatSide side, bool hero_spell) const;
    long compute_fire_shield_damage(long damage, const army* attacker,
                                    const army* target,
                                    long target_hits) const;
    void damage_message(const char* attacker, long attacker_qty,
                        long damage, const army* defender,
                        long deaths);
    void find_move_order(army_array* result);
    long get_total_combat_value(ECombatSide side, long lowest_attack,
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
    void mark_moats(const army* currentArmy, long* enemyAttacks,
                    type_AI_combat_parameters& estimate);

public:
    bool choose_cyclops_action(long best_value, ECombatSide side,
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
    long get_area_effect(ECombatSide side, const army* our_army,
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
    // The Faerie Dragon chooses a spell in addition to the earlier
    // creature casting paths.
    bool choose_dragon_spell(
        const army* currentArmy, long& bestValue,
        type_AI_combat_parameters& estimate);

public:
    void berserk_attack(army* current_army, const army* target);
    long choose_melee_action(const army* current_army, bool teleport,
                             bool simulated, ECombatSide side);
    bool failed_siege();
    void find_AI_targets(ECombatSide our_group, const army* current_army,
                         bool melee_only,
                         const type_AI_combat_parameters& data,
                         searchArray* search_array);
    bool is_valid_teleport(const army* this_army, long new_hex);
    void simulate_combat(ECombatSide our_group, bool checking_surrender);
    bool valid_wall_target(TWallTargetId wall);
    void DoCompAI(ECombatSide whichGroup);
    bool DoSpellAI();
    bool AICheckRetreat();
    void ClearEffects();
    void CheckGetAIMove();
    bool AbleToSummonElemental(SpellID spell, long side);
    int GetNextChainLightningTarget(const army* lastTargetArmy,
                                    int bUseSRandom);
    int EffectSpellCreateCreature(int, int);
    bool is_outside_placement_boundry(int group, int index);

private:
    bool automate_catapult();
    bool attempt_shooter_defense(
        const army* current_army, const searchArray* search_array,
        const type_AI_combat_parameters& estimate);
    bool choose_defense_hex(const army* current_army,
                                     const army* client, long& best_hex,
                                     long& open_hexes,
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
    void show_eagle_eye(int winning_group, int dialog_timeout);
    void show_looted_artifacts(std::vector<type_artifact>& looted_artifacts,
                               int dialog_timeout);
    long simulate_actions(army_array& list, long i,
                          ECombatSide our_group);
    void simulate_melee_attack(army* current_army, long hex, army* target,
                               long enemy_hex, ECombatSide our_group);
    void simulate_melee_attack(army* current_army, army* target,
                               ECombatSide our_group);

public:
    bool is_computer_action(const army* currentArmy) const;
    // Return true if the pointer changed.
    bool CheckSetMouseDirection(int x, int y, int hex);
    // A hover identifies the command that a click would execute.
    int GetCommand(int newIndex);
    void DoCommand(int command);
    int RightClick(int newIndex);
    // The spell book returns eSpellNone on cancellation.
    SpellID ViewSpells() const;
    // Claim a free or expendable slot on one side.
    army* AddArmy(ECombatSide iSide, TCreatureType iMonType, int iMonQty, int iGridIndex,
                  int iSetAttributes, int bFizzleItIn);
    void ViewCastleBallista(int bIsQuickInfo);
    void markTowerForEffect(const army* tower);
    void demonic_resurrection(const army* caster, army* target);
    void remove_corpse(army* corpse);
    void remove_corpse(hexcell& hex, long group, long index);
    bool HasValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                             int casting_side,
                             bool first_target,
                             TSpellCasterType creature_spell);
    // HasValidSpellTarget tries ValidSpellTarget on each hex.
    bool ValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                          int targetIndex, int casting_side,
                          bool first_target,
                          TSpellCasterType creature_spell);
    void Resurrect(army* target_army, long hit_points_resurrected,
                   bool temporary);
    // The spell overload serves both Resurrection and Animate Dead.
    void Resurrect(SpellID spell, int target_hex, int power,
                   TSkillMastery mastery, const hero* casting_hero);
    int ComputeSpellDamage(SpellID id, int power, int spell_level,
                           const hero* casting_hero,
                           const hero* affected_hero,
                           const army* target_army,
                           bool print_result) const;
    int ModifySpellDamage(int base_damage, int iSpellType,
                          const hero* castingHero, const hero* affectedHero,
                          const army* targetArmy,
                          bool print_result) const;
    int ModifySpellDamageForSpells(int damage, int iSpellType,
                                   const army* targetArmy) const;
    void ComputeMaxExtent();

private:
    long get_surrender_cost();

public:
    // Each stack rolls separately. ArmyEffected records the successes.
    void SetMassSpellInfluence(const hero* casting_hero, SpellID spell,
                               TSkillMastery level, int power,
                               int casting_side,
                               TSpellCasterType creature_spell);
    void AreaEffect(int targetCell, SpellID iSpellType, TSkillMastery mastery,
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
    // The effect mask uses the same side and slot order as ArmyEffected.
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
    // The Enchanter fires a magical bolt.
    void shoot_magic_arrow(int x, int y, const army* target);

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
    void DoLuck(int iTargetGroup, int iTargetIndex);
    void display_failure_reason(SpellID spell, const char* msg,
                                long hex);

private:
    std::string get_failure_reason(SpellID spell, const char* msg,
                                   long hex);

public:
    void mark_berserk_area_effect(long target_hex, TSkillMastery mastery,
                                  std::vector<long>& result);
    static long get_distance(tagPOINT start, tagPOINT stop);
    static long get_distance(long start, long stop);
    // The axial coordinate conversions use Win32 points.
    static tagPOINT hex_to_point(long hex);
    static long point_to_hex(tagPOINT point);
    void mark_wall_area_effect(long target_hex, TSkillMastery mastery,
                               std::vector<long>& result);
    bool ValidSpellTargetArmy(SpellID spellId, int casting_side,
                              const army* targetArmy,
                              bool first_target,
                              TSpellCasterType creature_spell) const;
    void CastSpell(SpellID spellId, int targetIndex,
                   TSpellCasterType bIsMonsterSpell, int secondaryIndex,
                   TSkillMastery monster_skill, long monster_power);
    float SpellCastWorkChance(SpellID spellId, int casting_side,
                              const army* target_army,
                              bool redirected,
                              bool first_target,
                              TSpellCasterType creature_spell) const;
    bool SpellCastWorks(SpellID spellId, int casting_side,
                        const army* target_army,
                        bool redirected,
                        TSpellCasterType creature_spell) const;
    army* find_resurrection_target(int iArmyGroup, int targetIndex,
                                   TSpellCasterType creature_spell);
    army* find_animate_dead_target(int iArmyGroup, int targetIndex);

private:
    // Resurrection, Animate Dead and the first Sacrifice target can
    // select a fallen stack.
    army* find_spell_target(SpellID spell, long side, long hex,
                          bool first_target,
                          TSpellCasterType creature_spell);

public:
    static bool InCombatArea(int x, int y);

    army* get_current_army();

    const army* get_current_army() const;

    long get_wall_strength(TWallTargetId target) const;
    void PowEffect(TSpellEffectID spellEffect, int bResetLimitCreature);
    void ShowSpellMessage(TSpellCasterType bIsMonsterSpell, int spellId,
                          army* targetArmy);

    army* find_resurrection_target(SpellID spell, long group, long hex,
                                   TSpellCasterType creature_spell);

    army* find_demonic_resurrection_target(int iArmyGroup, int targetIndex);
    void ShowSpellCastFailure(army* targetArmy, int spellId);

    static int GetHexIndex(int x, int y);

    bool RowIsOdd(int y) const;

    hexcell& GetCell(int x, int y);

    TObstacle& GetObstacle(int index);

    static int GridY(int index);

    static int GridX(int index);

    static bool InInvisibleColumn(int index);

    bool is_in_second_phase() const;
    void mark_area_effect(SpellID spell, long target_hex,
                          TSkillMastery mastery,
                          army_array& result);
    void mark_area_effect(long target_hex, long radius,
                              bool include_center,
                              army_array& result);
    void mark_berserk_area_effect(long target_hex,
                                  TSkillMastery mastery,
                                  army_array& result);
    void SetupCombat(type_point point, hero* leftHero,
                     armyGroup* leftArmyGroup, long right_player,
                     town* rightTown, hero* rightHero,
                     armyGroup* rightArmyGroup, int x, int y, int iSeed,
                     bool is_surrounded);
    bool NextArmy(bool checking_for_bad_morale);
    void SetNextArmy(ECombatSide group, int index);

    static float ComputeDamageModifier(int attack, int defense);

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
        int speed;
        ECombatSide group;
        int index;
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
        army* stack;
        int roundsAhead;
    };
    void PredictTurnOrder(std::vector<TPredictedTurn>& turns,
                          unsigned count);
    virtual int Main(message& msg);
    int ProcessCombatMsg(message& msg);
    bool HandleWindowKeys(message& msg);
    bool LocalHumanAgainstComputer() const;
    // Leave the battle, and the game with it, for the load screen, a
    // restart or the main menu (TLeaveGame): nothing of the battle is
    // applied. HD edition.
    void LeaveBattle(int command);
    // HD edition: show the given stack's movement range over the current
    // stack's, as far as the settings allow, and the hexes the pointer's
    // shadow covers. The other stack's range holds the hexes it reaches
    // past the other stacks (HOVER_RANGE_REACH) and those it would reach
    // if no stack stood in its way (HOVER_RANGE_FREE_REACH).
    enum { HOVER_RANGE_REACH = 1, HOVER_RANGE_FREE_REACH = 2 };
    void ShowHoverRange(army* stack);
    void FindHoverRange();
    void DrawHoverRange();
    bool PointerShadowHexes(int hex, std::vector<long>& hexes);
    bool TacticsSelect(int hex);
    army* StackUnderPointer(const message& msg);
    static bool HDHoverExtensions();
    int ProcessNextAction(message& msg, bool automaticTurn);
    int ValidHexToStandOn(int) const;
    void SetCombatDirections(int hex);
    int DoSurrender();
    int CheckWin(message* msg);
    void DoLoseWindow();
    void end_placement();
    void ResetRound();
    void ClearWinLoseBottom(heroWindow*);
    void ShowWinLoseArtifact(heroWindow*, int);
    // Enable commands for the new active stack.
    void GetControl();
    void SetControlButtons();
    int GetPointer(int inCombatCommand, int iHexIndex);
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

public:
    bool CheckCastleAttack();

private:
    void process_first_aid(army* current_army);
    bool process_move_then_attack(message& msg);
};

inline bool combatManager::ValidHex(int iHex)
{
    return iHex >= 0 && iHex < COMBAT_GRID_CELLS;
}

inline army* combatManager::find_resurrection_target(SpellID spell, long group, long hex,
                               TSpellCasterType creature_spell)
{
    if (spell == eSpellAnimateDead)
        return find_animate_dead_target(group, hex);
    return find_resurrection_target(group, hex, creature_spell);
}

inline long combatManager::get_wall_strength(TWallTargetId target) const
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
inline bool combatManager::InCombatArea(int x, int y)
{
    return x >= 0 && x < LAYOUT_WIDTH && y >= 0 && y < COMBAT_AREA_HEIGHT;
}

inline bool combatManager::is_in_second_phase() const
{
    return in_second_phase;
}

inline int combatManager::GetHexIndex(int x, int y)
{
    return y * COMBAT_GRID_ROW_STRIDE + x;
}

inline bool combatManager::RowIsOdd(int y) const
{
    return (y & 1) != 0;
}

inline int combatManager::GridY(int index)
{
    return index / COMBAT_GRID_ROW_STRIDE;
}

inline int combatManager::GridX(int index)
{
    return index % COMBAT_GRID_ROW_STRIDE;
}

// Exclude the two margin columns of a valid row.
inline bool combatManager::InInvisibleColumn(int index)
{
    if (!ValidHex(index))
        return false;
    int column = GridX(index);
    return column == 0 || column == COMBAT_GRID_LAST_COLUMN;
}

inline hexcell& combatManager::GetCell(int x, int y)
{
    return cell[GetHexIndex(x, y)];
}

// The argument identifies a hex. Its cell supplies the obstacle index.
//
// The path, message and drawing code also index the obstacle vector
// directly.
inline combatManager::TObstacle& combatManager::GetObstacle(int index)
{
    return Obstacles[cell[index].obstacleIndex];
}

inline void combatManager::MarkCreatureEffect(int group, int index)
{
    if (Armies[group][index].armyType == eCreatureArrowTower)
        markTowerForEffect(&Armies[group][index]);
    else
        bCreatureEffect[group][index] = 1;
}

extern combatManager* gpCombatManager;

// The AI and combat dialog use the same offered surrender price.
extern long g_surrenderCost;
// Set while the combat action runs. A win clears it before ResetMouse.
extern int gbProcessingCombatAction;

// SetupCombat saves the incoming random seed.
extern int g_combatSeed;

// Base damage per town type. The path search also uses this damage to
// decide whether forcing a stack into the moat is worthwhile.
//
// SetupAndLoadObstacles reads the Tower entry.
extern const int g_moatDamage[];

extern const char* g_moatAttackMessages[kNumTownTypes];

#endif
