#ifndef HOMM3_CMBTMGR_H
#define HOMM3_CMBTMGR_H

#include "va.h"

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
//
// Dreamcast names SBolt in the spell interfaces. The member names are
// inferred from AddBolt, ResetBoltAngle and DrawBolt. The allocation and
// 120-byte stride in DoBolt at 0x5a5c20 fix the size.
struct SBolt {
public:
    // AddBolt clamps both endpoints to the 800 by 556 combat area.
    int m_sourceX;  // +0x00
    int m_sourceY;  // +0x04
    int m_destX;  // +0x08
    int m_destY;  // +0x0c
    int m_splitFrequency;  // +0x10
    // Interpolate the thickness over the length of the bolt.
    int m_thickness;  // +0x14
    int m_color;  // +0x18
    int m_field1c;
    int m_segmentLength;  // +0x20
    // Fractional drawing position.
    float m_x;  // +0x24
    float m_y;  // +0x28
    // DrawBolt truncates the position to whole pixels.
    int m_pixelX;  // +0x2c
    int m_pixelY;  // +0x30
    // Most bolts use the larger component of the displacement. Spectrum
    // bolts use the horizontal axis when starting on a vertical edge.
    int m_shallow;  // +0x34
    float m_angle;  // +0x38
    // The distorted angle used for forks.
    float m_distortedAngle;  // +0x3c
    // A completed branch no longer turns or splits.
    int m_atDestination;  // +0x40
    // Within 15 pixels the bolt stops turning and continues straight.
    int m_nearDestination;  // +0x44
    // Finish within two pixels or when the Manhattan distance rises by
    // more than one pixel above the closest approach.
    int m_closestDistance;
    // Inclusive pixel offsets across the width of the line.
    int m_spanFirst;  // +0x4c
    int m_spanLast;  // +0x50
    // The most recent fork becomes the origin for the next split test.
    int m_startX;  // +0x54
    int m_startY;  // +0x58
    int m_startThickness;  // +0x5c
    int m_endThickness;  // +0x60
    // Straight-line distance between the clamped endpoints.
    int m_totalLength;  // +0x64
    int m_angleDistortMin;  // +0x68
    int m_angleDistortMax;  // +0x6c
    // 0 at the source, 1 at the destination.
    float m_progress;  // +0x70
    int m_distortAlways;  // +0x74
};
SIZE(SBolt, 0x78);

// DrawBolt interprets these values as color sequences. All other
// values, including 0x12d, are literal 16-bit pixels.
//
// Evidence: The switch at 0x5a5440 selects the three color tables. ChainLightning
// at 0x5a6360 supplies 0x131.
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
// Dreamcast type_combat_cursor (0x40fd) gives all 24 names. The first
// six attack frames run clockwise from northeast and SetCombatDirections
// selects them by adding the direction to const_attack_northeast.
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
//
// Evidence: ProcessNextAction dispatches 1..12. No native record names
// the actions; the labels are NH3API's.
// berserk_attack chooses 6 for melee, GoBerserk chooses 7 for ranged
// attacks and both skip the turn with 12 if there is no target.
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

class combatManager : public baseManager {
public:
    // Dreamcast combatManager's anonymous enum (0x432a).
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
    //
    // Evidence: Dreamcast type 0x1f11 begins with backgroundMask.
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
        CSprite* sprite;                    // +0x0
        const TObstacleInfo* info;          // +0x4
        unsigned char grid_index;           // +0x8
        // The owner always sees the obstacle. Revealing it makes it
        // visible to both sides.
        signed char owner;                  // +0x9
        unsigned char is_visible;           // +0xa

        DC_ADDRESS(0x0a1144, 0x16)
        DC_LOC(327, 2)
        bool IsVisible(int side) const
        {
            return side == owner || is_visible;
        }
        int damage;                        // +0xc
        int duration;                      // +0x10
        TSpellEffectID dispel_effect;        // +0x14
    };
    typedef std::vector<TObstacle> TObstacleVector;

    static const SLimitData CombatAreaLimits;
    // Evidence: Dreamcast declares a second limit for the visible combat area.
    // The Windows screen limits belong to heroWindowManager.
    static const SLimitData CombatAreaLimits_Visible;
    // One entry per row, specified in combat-cell coordinates.
    static const unsigned char moatCell[];
    static const unsigned char moat2Cell[];
    static const unsigned char wallCell[];

    static const unsigned char leftCell[];
    static const float CombatSpeedMod[COMBAT_SPEED_COUNT];

    // Evidence: Dreamcast scrolls the combat view. The Windows view is fixed.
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
    // Windows adds a ninth town to the Dreamcast table.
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
        // Windows puts a second mask in the alignment gap in Dreamcast's row.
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
        short target_hex;             // +0x0
        short blocked_row;            // +0x2
        short hit_x;                  // +0x4
        short hit_y;                  // +0x6
        TWallSection wall;            // +0x8

        DC_ADDRESS(0x027eac, 0x1c)
        DC_LOC(1150, 2)
        int get_blocked_hex() const
        {
            return blocked_row != -1 ? wallCell[blocked_row] : INVALID_HEX_INDEX;
        }
    };
    static const TWallTarget wallTargets[kNumWallTargets];
    // The keep and each tower have an archer. DamageWall removes the
    // corresponding stack when the building falls.
    //
    // Evidence: Windows owns the two sprites through handles. Their constructor
    // at 0x462920 and destructor at 0x462930 replace Dreamcast's raw
    // pointers in TArcher (0x431d).
    struct TArcher {
        TCreatureType type;                // +0x0
        t_resource_ptr<CSprite> Sprite;          // +0x4
        t_resource_ptr<CSprite> Missile;    // +0x8
        int X;                        // +0xc
        int Y;                        // +0x10
        int Facing;                 // +0x14
        int Sequence;                 // +0x18
        int Frame;                 // +0x1c
        int m_armySlot;                 // +0x20
    };
    enum TArcherID {
        eArcherMainBuilding = 0,
        eArcherLowerTower = 1,
        eArcherUpperTower = 2,
        kNumArchers = 3
    };
    // ShowSpellMessage identifies the casting hero, stack or artifact.
    //
    // Dreamcast distinguished creatures from heroes with a Boolean.
    // The added artifact case needs a third value. TSpellCasterType
    // fits the SoD jump positions for twelve combatManager functions.
    // The enumerator names are inferred.
    enum TSpellCasterType {
        eCasterHero = 0,
        eCasterCreature = 1,
        eCasterArtifact = 2
    };
    // Windows adds a ninth faction to Dreamcast's TArcherTraits table.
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
    //
    // Dreamcast combatManager type 0x1ed7 names the same four words.
    int giNextAction;  // +0x3c
    int giNextActionExtra;  // +0x40
    int giNextActionGridIndex;  // +0x44
    int giNextActionGridIndex2;  // +0x48
    // Grid updates compare old and new shading to repaint changed cells.
    unsigned char iLastDrawGridShade[COMBAT_GRID_CELLS];  // +0x4c
    unsigned char iCurDrawGridShade[COMBAT_GRID_CELLS];  // +0x107
    hexcell cell[COMBAT_GRID_CELLS];  // +0x1c4
    // PlaceAllObstacles uses the base terrain unless special terrain applies.
    int combatTerrain;  // +0x5394
    int combatFringe;  // +0x5398
    int iCombatCycleType;  // +0x539c
    int iElevationOverlay;  // +0x53a0
    // RaiseDoor and LowerDoor step through the TDoorStatus values.
    int iDoorStatus;  // +0x53a4
    bool bMoatOn;  // +0x53a8
    // A wide moat has a second row of cells outside the first.
    bool moatIsWide;  // +0x53a9
    // Saved battlefield images before and after the hex grid is drawn.
    Bitmap16Bit* SaveScreenPreGrid;
    Bitmap16Bit* SaveScreenPostGrid;
    Bitmap16Bit* combatMouseBackground;
    // CombatSystemOptions clears this flag after the modal dialog closes.
    int bBackgroundDrawn;  // +0x53b8
    // Adventure-map cell beneath the battlefield.
    NewmapCell* EventCell;  // +0x53bc
    // DetermineCombatTerrain selects the magic terrain and records
    // whether an anti-magic garrison blocks spells.
    TSpecialTerrainType m_magicTerrain;  // +0x53c0
    bool OnAntiMagicGarrison;  // +0x53c4
    bool IsSurrounded;  // +0x53c5
    // Ships use the deck background.
    bool OnBoats;  // +0x53c6
    bool OnBeach;
    // The defending town determines the fortifications.
    town* combatTown;  // +0x53c8
    hero* Heroes[NUM_SIDES];  // +0x53cc
    int iSideSpellPower[NUM_SIDES];  // +0x53d4
    // Queue the heroes' defeat and victory reactions. Each can play
    // once per round for each side.
    unsigned char PlayDoh[NUM_SIDES];  // +0x53dc
    unsigned char PlayYeah[NUM_SIDES];  // +0x53de
    unsigned char DohPlayedThisRound[NUM_SIDES];  // +0x53e0
    unsigned char YeahPlayedThisRound[NUM_SIDES];  // +0x53e2
    // Hero and flag animation. ResetCycleTimers stamps both heroes
    // with a single clock reading.
    int cmbtHeroFrameType[NUM_SIDES];  // +0x53e4
    int cmbtHeroFrameIndex[NUM_SIDES];  // +0x53ec
    int cmbtHeroDataSet[NUM_SIDES];  // +0x53f4
    unsigned long cmbtHeroLastFidgetTime[NUM_SIDES];  // +0x53fc
    CSprite* cmbtHero[NUM_SIDES];  // +0x5404
    CSprite* cmbtHeroFlag[NUM_SIDES];  // +0x540c
    int cmbtHeroFlagFrame[NUM_SIDES];  // +0x5414
    SLimitData sCmbtHeroLimitData[NUM_SIDES];  // +0x541c
    SLimitData sCmbtHeroFlagLimitData[NUM_SIDES];  // +0x543c
    // Spells observed by each side for Eagle Eye.
    std::set<SpellID> EagleEyeSpellLearned[NUM_SIDES];  // +0x545c; set roots at +0x5460
    // Mark affected stacks for mass spells and Chain Lightning.
    bool ArmyEffected[NUM_SIDES][MAX_COMBAT_ARMIES];  // +0x547c
    // SetupCombat records human and local control separately.
    unsigned char IsHuman[NUM_SIDES];  // +0x54a4
    unsigned char IsLocalHuman[NUM_SIDES];  // +0x54a6
    // A side without an adventure-map player uses -1.
    int iPlayer[NUM_SIDES];  // +0x54a8
    // Resolve Angelic Alliance and Armor of the Damned once per side.
    unsigned char m_artifactCastPending[NUM_SIDES];  // +0x54b0
    // SetupCombat checks for Angelic Alliance before calculating morale.
    bool m_hasAngelicAlliance[NUM_SIDES];  // +0x54b2
    // A hero can cast once per round unless DebugNoSpellLimit is set.
    int bSpellsCast[NUM_SIDES];  // +0x54b4
    int numArmies[NUM_SIDES];  // +0x54bc
    // The adventure-map armies receive the surviving troops.
    armyGroup* ArmyGroups[NUM_SIDES];  // +0x54c4
    army Armies[NUM_SIDES][MAX_COMBAT_ARMIES + 1];  // +0x54cc
    // A native stack lets its side see concealed traps on this terrain.
    unsigned char OnNativeTerrain[NUM_SIDES];  // +0x1329c
    // ResetRound increments the counter. Enchanters on this side
    // can cast again after three rounds.
    int m_turnSinceLastEnchanter[NUM_SIDES];  // +0x132a0
    // The first elemental summoned locks this side to the same type.
    TCreatureType SummonedElemental[NUM_SIDES];  // +0x132a8 .. +0x132af
    // A dropped player also counts as having retreated.
    unsigned char SideRetreated[NUM_SIDES];  // +0x132b0
    unsigned char SideSurrendered[NUM_SIDES];  // +0x132b2
    // The local machine can issue commands for this battle.
    int gbThisNetHasControl;  // +0x132b4
    // Owner and slot of the acting stack.
    int currArmyGroup;  // +0x132b8
    int currArmyIndex;  // +0x132bc
    // Hypnotize changes control without changing the owner.
    int currControl;  // +0x132c0
    // Enable the automatic combat and war-machine preferences.
    int autoCombatOn;  // +0x132c4
    // The selected stack wears an outline except while moving.
    //
    // Windows uses an army pointer where Dreamcast stored selectorOn
    // and selectorIndex.
    army* m_selectorArmy;  // +0x132c8
    // TurnOffHighlighter at 0x477e10 clears this separate highlight.
    bool highlighterOn;  // +0x132cc
    int highlighterIndex;  // +0x132d0
    int lastCellIndex;  // +0x132d4
    int lastMoveToIndex;  // +0x132d8
    int lastCommand;  // +0x132dc
    int combatCommand;  // +0x132e0
    unsigned char CastleAttackDone;  // +0x132e4
    // LoadSpellEffect caches the sprite. PowEffect advances the frame.
    CSprite* gCurLoadedSpellIcon;  // +0x132e8
    int gCurLoadedSpellEffect;  // +0x132ec
    int gCurSpellEffectFrame;  // +0x132f0
    TFortificationLevel fortificationLevel;  // +0x132f4
    int bBattleOver;  // +0x132f8
    TCombatWindow* mainWindow;  // +0x132fc
    int bCombatShowIt;  // +0x13300
    iconWidget* iconWidgetWL[25];  // +0x13304
    textWidget* textWidgetWL[25];  // +0x13368
    // SetCombatDirections records a cursor frame and a target hex
    // for each approach angle.
    type_combat_cursor attack_cursor[COMBAT_ATTACK_ANGLE_COUNT];  // +0x133cc
    long attack_hex[COMBAT_ATTACK_ANGLE_COUNT];  // +0x133fc
    // Update the pointer only when its frame changes.
    type_combat_cursor last_attack_cursor;  // +0x1342c
    int iTtlCombatDirections;  // +0x13430
    int iBackgroundFrame;  // +0x13434
    // A dead stack that leaves no corpse disappears in two passes.
    // MakeCreaturesVanish first marks the effect and then clears the hex.
    // Each side has twenty flag slots despite the spare entry in Armies.
    unsigned char bCreatureVanish[NUM_SIDES][MAX_COMBAT_ARMIES];  // +0x13438
    bool bSomeCreaturesVanish;  // +0x13460
    // Borrowed from the background-name tables.
    const char* cBkgName;  // +0x13464
    // Six neighbors per cell. A missing neighbor has index -1.
    struct adjacency_array {
        short adjacent[COMBAT_DIRECTION_COUNT];
    };
    adjacency_array gAdjacentIndex[COMBAT_GRID_CELLS];  // +0x13468
    bool SaveBiggestExtent;        // +0x13d2c
    int LimitToExtent;  // +0x13d30
    int ComputeExtentOnly;  // +0x13d34
    SLimitData Extent;  // +0x13d38
    // InitNonVisualVars sets 3 before CheckWin resolves the outcome.
    int winner;  // +0x13d48
    // If the raised troops cannot join, retry with their upgraded type
    // at two thirds of the count, rounded up.
    int SkeletonsCreated;  // +0x13d4c
    TCreatureType skeleton_type;  // +0x13d50
    // CmNumWin.pcx frames the troop count.
    Bitmap816* NumberWindow;  // +0x13d54
    // Each hex covered by an obstacle stores its index in this list.
    TObstacleVector Obstacles;  // +0x13d58
    // During placement the movement search uses a speed limit of 99.
    bool InPlacementPhase;  // +0x13d68
    long turn_number;  // +0x13d6c
    // Attacker's Tactics level minus defender's. The sign determines
    // which side places its stacks.
    int BattleTacticsAdvantage;  // +0x13d70
    bool DebugNoSpellLimit;  // +0x13d74
    bool DebugShowHiddenObjects;  // +0x13d75
    bool DebugShowBlockedHexes;  // +0x13d76

private:
    TArcher Archers[kNumArchers];  // +0x13d78; armySlot at +0x20

    static const TArcherTraits ArcherTraits[];

    // Waiting stacks act in the second phase, slowest first. They have
    // already started their turn and checked morale.
    bool in_second_phase;  // +0x13de4

    // Defending hero's skills and mana before applying town bonuses.
    int OriginalAttackSkill;  // +0x13de8
    int OriginalDefenseSkill;  // +0x13dec
    int OriginalPowerSkill;  // +0x13df0
    int original_mana;  // +0x13df4
    // DamageWall changes the selected image as each section takes damage.
    Bitmap816* wallImages[kNumWallSections][MAX_WALL_LEVELS];  // +0x13df8
    int wallLevel[kNumWallSections];            // +0x13f60
    int wall_frame[kNumWallSections];            // +0x13fa8

    // GetBackgroundName checks nearby trees at this map coordinate.
    type_point map_point;  // +0x13ff0

    // The hex outline and fill images, ccellgrd.pcx and ccellshd.pcx.
    Bitmap816* CombatCellGrid;  // +0x13ff4
    Bitmap816* CombatCellShaded;  // +0x13ff8
    int ObstacleAnimationFrame;  // +0x13ffc
    // Marked objects contribute to the next partial repaint.
    unsigned char bCreatureEffect[NUM_SIDES][MAX_COMBAT_ARMIES];  // +0x14000
    unsigned char bHeroEffect[NUM_SIDES];  // +0x14028
    unsigned char bFlagEffect[NUM_SIDES];  // +0x1402a
    unsigned char bArcherEffect[kNumArchers];  // +0x1402c

    // SetupCombat enables automatic retreat. Command processing can
    // disable it during the battle.
    bool auto_retreat_on;  // +0x1402f
    bool any_action_taken;  // +0x14030

public:
    unsigned char m_obstacleAttackVisited[COMBAT_GRID_CELLS];  // +0x14031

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
    // A wall hit takes effect partway through the explosion.
    enum { WALL_EXPLOSION_HIT_FRAME = 0x5 };
    bool enemy_is_adjacent(const army* current_army, int grid_index,
                         const army* excluded) const;
    bool is_adjacent(int first, int second) const;
    void ViewArmy(army* thisArmy, int isQuickView);
    void RemoveArmyFromGrid(const army& a);
    void PlaceArmyInGrid(const army& a, int hex);
    // Windows adds the caster kind to Dreamcast's InitiateSpell.
    void InitiateSpell(SpellID spellToCast, TSpellCasterType creatureSpell);
    bool place_obstacle(int obstacle_id);

protected:
    // army::simple_move seeds the set of visited obstacles with the
    // stack's current footprint. The SoD jump supports protected access.
    void init_move(army* stack);  // 0x46a520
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
    int CheckApplyBadMorale(int group, int index);
    void CheckApplyGoodMorale(int group, int index);
    int ExperienceValueOfStack(int whichGroup);
    void MakeCreaturesVanish();
    bool IsQuickCombat() const;

private:
    void FreeArmies();

public:
    void SpellEffect(int effect, int hex, int iDelay,
                     bool leave_last_frame);          // 0x496a10
    void SpellEffect(int effect, army* target_army, int iDelay,
                     bool bDoWince);
    // Dreamcast declaration. No retained caller.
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
    static void GetMissileStartingPosition(int army_type, int x, int y, int facing,
                                          int dest_x, int dest_y,
                                          const CSprite* missile, int* start_x,
                                          int* start_y, int* army_dir,
                                          int* missile_frame);
    bool HexIsBlocked(int index) const;
    // Dreamcast declaration. No retained caller.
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
    void UpdateCombatArea();  // 0x493780
    bool HandleCombatPlayerDrop(unsigned long dpid, message& msg);
    // SoD 0x4cdab0 and 0x4cdb50 support public const overloads.
    bool is_computer_action() const;

    void UpdateMouseGrid(int iNewMouseGridIndex, std::vector<long>& hexes,
                         bool forceUpdate);
    void UpdateMouseGrid(int iNewMouseGridIndex, int bAllowDuringAction);
    // Evidence: Dreamcast scrolls the visible area. The Windows callers use the
    // window manager's UpdateScreen.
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
    void CheckChangeSelector();  // 0x477ac0
    void CheckChangeHighlighter(int current_index);  // 0x478040
    void TurnOffSelector(bool draw_it);
    void TurnOffHighlighter(bool draw_it);  // 0x477e10
    void SetCombatGrid(int bCombatShowEntireGrid, int bCombatShowMouseHex, int iCombatGridLevel,
                       bool draw_it_now);  // 0x479fc0
    // The current tower fires at this slot in the attacking army.
    //
    // Dreamcast's private KeepAttack takes TArcherID. The public SoD
    // jump and the argument's use as an army index in Windows 0x465ad0
    // distinguish the later interface.
    void KeepAttack(int iTowerPos);  // 0x465ad0
    void chooseArrowTowerAction();  // 0x465f20
    // Both the arrow towers and the ballista use this target selector.
    int ChooseBallistaTarget(int target_group, int attack_skill,
                             int average_damage);
    void kill_side(int side);  // 0x4693a0
    void checkRebirth();  // 0x469440
    bool can_cast_spells(long side, bool hero_spell) const;  // 0x41f890
    long compute_fire_shield_damage(long damage, const army* attacker,
                                    const army* target,
                                    long target_hits) const;
    void damage_message(const char* attacker, long attacker_qty,
                        long damage, const army* defender,
                        long deaths);  // 0x469a90
    void find_move_order(army_array* result);
    long get_total_combat_value(long side, long lowest_attack,
                                long lowest_defense,
                                bool include_cripples) const;
    CSprite* LoadSpellEffect(int effect);  // 0x5a92f0

private:
    bool choose_to_run(const army* our_army,
                                const long* enemy_attacks,
                                const searchArray* search_array);  // 0x4208f0
    long get_attack_change(const army* current_army, const army* enemy,
                           type_AI_combat_parameters& data);  // 0x41f3b0
    void mark_firewalls(const army* current_army, long* enemy_attacks,
                        type_AI_combat_parameters& estimate);  // 0x4214f0
    bool move_toward(const army* current_army, long target_hex,
                              const long* enemy_attacks,
                              bool consider_waiting);  // 0x41f580
    void mark_moats(const army* currentArmy, long* enemyAttacks,
                    type_AI_combat_parameters& estimate);  // 0x421590

public:
    bool choose_cyclops_action(long best_value, long side,
                                        type_AI_combat_parameters& estimate);  // 0x41eea0

private:
    bool choose_creature_spell(const army* current_army,
                                        long& best_value,
                                        type_AI_combat_parameters& estimate);  // 0x420d20
    bool choose_melee_target(const army* current_army,
                           bool teleport,
                           long& action_value,
                           type_AI_combat_parameters& estimate);  // 0x421680
    bool choose_resurrect_action(
        const army* current_army, long& best_value,
        type_AI_combat_parameters& estimate);  // 0x421000
    long choose_shooter_target(const army* current_army,
                               type_AI_combat_parameters& data,
                               long& best_value) const;  // 0x41eb80
    bool choose_spell_action(const army* current_army,
                                      long& best_value,
                                      type_AI_combat_parameters& estimate);
    long get_area_effect(long side, const army* our_army,
                         long marked_enemies,
                         const type_AI_combat_parameters& estimate) const;  // 0x41f920
    void mark_enemy_attacks(const army* our_army, long* enemy_attacks,
                            long& dangerous_enemies,
                            const type_AI_combat_parameters& estimate) const;  // 0x420260
    void mark_friendly_armies(const army* our_army, long* enemy_attacks,
                              long marked_enemies,
                              const type_AI_combat_parameters& estimate) const;  // 0x41fb60
    void mark_multiheaded_enemy(const army* our_army, const army* enemy,
                                long* enemy_attacks, long limit_value,
                                searchArray* search_array,
                                const type_AI_combat_parameters& estimate) const;  // 0x41fd60
    // The Faerie Dragon chooses a spell in addition to the earlier
    // creature casting paths. The HD symbol supplies the interface.
    bool choose_dragon_spell(
        const army* currentArmy, long& bestValue,
        type_AI_combat_parameters& estimate);  // 0x420f00

public:
    void berserk_attack(army* current_army, const army* target);  // 0x4222c0
    long choose_melee_action(const army* current_army, bool teleport,
                             bool simulated, long side);  // 0x421f80
    bool failed_siege();  // 0x41e440
    // Dreamcast 0x27888 takes the combat estimate by const reference.
    void find_AI_targets(long our_group, const army* current_army,
                         bool melee_only,
                         const type_AI_combat_parameters& data,
                         searchArray* search_array);
    bool is_valid_teleport(const army* this_army, long new_hex);
    void simulate_combat(long our_group, bool checking_surrender);  // 0x422a40
    bool valid_wall_target(TWallTargetId wall);  // 0x476440
    void DoCompAI(int whichGroup);  // 0x4221f0
    bool DoSpellAI();  // 0x422da0
    bool AICheckRetreat();  // 0x41e570
    void ClearEffects();  // 0x5a66b0
    void CheckGetAIMove();
    bool AbleToSummonElemental(SpellID spell, long side);
    int GetNextChainLightningTarget(const army* lastTargetArmy,
                                    int bUseSRandom);  // 0x5a61f0
    // Dreamcast declaration. No retained caller.
    int EffectSpellCreateCreature(int, int);
    bool is_outside_placement_boundry(int group, int index);

private:
    bool automate_catapult();  // 0x473c00
    bool attempt_shooter_defense(
        const army* current_army, const searchArray* search_array,
        const type_AI_combat_parameters& estimate);  // 0x420760
    bool choose_defense_hex(const army* current_army,
                                     const army* client, long& best_hex,
                                     long& open_hexes,
                                     const searchArray* search_array);  // 0x4205d0
    void choose_shooter_action(const army* current_army,
                               bool simulated, long side);  // 0x41f060
    bool has_ranged_advantage(
        type_AI_combat_parameters& data);  // 0x420a80
    void place_shooter(const army* current_army);  // 0x422060
    bool should_stay_in_castle(
        type_AI_combat_parameters& estimate);
    bool show_creature_spell_error(char* buffer,
                                   const army* current_army);
    void show_eagle_eye(int winning_group, int dialog_timeout);
    void show_looted_artifacts(std::vector<type_artifact>& looted_artifacts,
                               int dialog_timeout);
    long simulate_actions(army_array& list, long i,
                          long our_group);
    void simulate_melee_attack(army* current_army, long hex, army* target,
                               long enemy_hex, long our_group);  // 0x4224e0
    void simulate_melee_attack(army* current_army, army* target,
                               long our_group);  // 0x4227a0

public:
    bool is_computer_action(const army* currentArmy) const;
    // Return true if the pointer changed.
    //
    // Evidence: The Dreamcast method returns void.
    bool CheckSetMouseDirection(int x, int y, int hex);
    // A hover identifies the command that a click would execute.
    int GetCommand(int newIndex);
    void DoCommand(int command);
    int RightClick(int newIndex);  // 0x4769c0
    // The spell book returns eSpellNone on cancellation.
    SpellID ViewSpells() const;
    // Claim a free or expendable slot on one side.
    army* AddArmy(int iSide, int iMonType, int iMonQty, int iGridIndex,
                  int iSetAttributes, int bFizzleItIn);
    void ViewCastleBallista(int bIsQuickInfo);
    void markTowerForEffect(const army* tower);
    void demonic_resurrection(const army* caster, army* target);
    void remove_corpse(army* corpse);
    void remove_corpse(hexcell& hex, long group, long index);  // 0x5a7320
    bool HasValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                             int casting_side,
                             bool first_target,
                             TSpellCasterType creature_spell);  // 0x5a40d0
    // HasValidSpellTarget tries ValidSpellTarget on each hex.
    bool ValidSpellTarget(SpellID spellId, TSkillMastery mastery,
                          int targetIndex, int casting_side,
                          bool first_target,
                          TSpellCasterType creature_spell);  // 0x5a39c0
    void Resurrect(army* target_army, long hit_points_resurrected,
                   bool temporary);
    // The spell overload serves both Resurrection and Animate Dead.
    void Resurrect(SpellID spell, int target_hex, int power,
                   TSkillMastery mastery, const hero* casting_hero);
    int ComputeSpellDamage(SpellID id, int power, int spell_level,
                           const hero* casting_hero,
                           const hero* affected_hero,
                           const army* target_army,
                           bool print_result) const;  // 0x5a7890
    int ModifySpellDamage(int base_damage, int iSpellType,
                          const hero* castingHero, const hero* affectedHero,
                          const army* targetArmy,
                          bool print_result) const;
    int ModifySpellDamageForSpells(int damage, int iSpellType,
                                   const army* targetArmy) const;  // 0x5a7bb0
    void ComputeMaxExtent();

private:
    long get_surrender_cost();  // 0x477a00

public:
    // Each stack rolls separately. ArmyEffected records the successes.
    void SetMassSpellInfluence(const hero* casting_hero, SpellID spell,
                               TSkillMastery level, int power,
                               int casting_side,
                               TSpellCasterType creature_spell);  // 0x5a66d0
    void AreaEffect(int targetCell, SpellID iSpellType, TSkillMastery mastery,
                    int power);  // 0x5a4970
    void Armageddon(int level, int power);  // 0x5a4bc0
    void ChainLightning(int index, int level, int power);  // 0x5a6360
    // Dreamcast declarations with no retained callers.
    void EffectSpellCure(int*, int, int, int);
    void EffectSpellResurrect(int*, int, int);
    void TurnToStone(army*, int, int);
    void BloodLustEffect(army*, int);
    void Earthquake(int level);
    // Dreamcast declarations with no retained callers.
    void VaporizeCreature(int, int);
    void RippleCreature(int, int, int);
    void CastMassSpell(int, int);
    void MirrorImage(int targetIndex, int level);  // 0x5a6c70
    // The effect mask uses the same side and slot order as ArmyEffected.
    void ShowMassSpell(bool (&bEffected)[NUM_SIDES][MAX_COMBAT_ARMIES], int spellEffect,
                       bool bShowWince);  // 0x5a67c0
    void SummonElemental(SpellID spell, TCreatureType iMonType,
                         int iSpellPower, int level);  // 0x5a7080
    void ResetBoltAngle(SBolt* psBolt);  // 0x5a5260
    void DrawBolt(SBolt* psBolt, int iDrawLength);  // 0x5a5440
    void AddBolt(SBolt* psBolt, int iSourceX, int iSourceY, int iDestX,
                 int iDestY, int iSplitFrequency, int iStartThickness,
                 int iEndThickness, int iColor, int iAngleDistortMin,
                 int iAngleDistortMax, int iSegmentLength,
                 int bDistortAlways);
    // The Enchanter fires a magical bolt.
    void shoot_magic_arrow(int x, int y, const army* target);

    void mark_area_effect(long target_hex, long radius,
                          bool include_center,
                          std::vector<long>& result);  // 0x5a4170
    void SpellTargetMessage(int spellId, int targetIndex,
                            bool first_target);  // 0x5a8690
    void DoBolt(int bHandleResets, int iSourceX, int iSourceY, int iDestX,
                int iDestY, int iSplitFrequency, int iMaxSplitLength,
                int iStartThickness, int iEndThickness, int iColor,
                int iAngleDistortMin, int iAngleDistortMax,
                int iSegmentLength, int iDrawsPerSegment,
                int bDistortAlways, int iDelay,
                int bFlashLighten);  // 0x5a5c20
    void DoLuck(int iTargetGroup, int iTargetIndex);
    void display_failure_reason(SpellID spell, const char* msg,
                                long hex);  // 0x5a2c60

private:
    std::string get_failure_reason(SpellID spell, const char* msg,
                                   long hex);  // 0x5a2880

public:
    void mark_berserk_area_effect(long target_hex, TSkillMastery mastery,
                                  std::vector<long>& result);  // 0x5a4430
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
                              TSpellCasterType creature_spell) const;  // 0x5a3c80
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
                        TSpellCasterType creature_spell) const;  // 0x5a8640
    army* find_resurrection_target(int iArmyGroup, int targetIndex,
                                   TSpellCasterType creature_spell);
    army* find_animate_dead_target(int iArmyGroup, int targetIndex);

private:
    // Resurrection, Animate Dead and the first Sacrifice target can
    // select a fallen stack.
    army* find_spell_target(SpellID spell, long side, long hex,
                          bool first_target,
                          TSpellCasterType creature_spell);  // 0x5a3950

public:
    static bool InCombatArea(int x, int y);

    army* get_current_army();

    const army* get_current_army() const;

    long get_wall_strength(TWallTargetId target) const;
    void PowEffect(TSpellEffectID spellEffect, int bResetLimitCreature);  // 0x468990
    void ShowSpellMessage(TSpellCasterType bIsMonsterSpell, int spellId,
                          army* targetArmy);  // 0x5a8950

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
    void SetNextArmy(int group, int index);

    static float ComputeDamageModifier(int attack, int defense);

private:
    void CombineGroups(armyGroup* src, armyGroup* dest);

    // Dreamcast and the SoD jump agree on bool for is_surrounded.
    void LoadArmies(bool is_surrounded);
    void CheckNativeTerrain();

public:
    bool check_fear(army* selected);
    bool moves_first(const army* incumbent, const army* candidate);
    virtual int Main(message& msg);
    int ProcessCombatMsg(message& msg);
    int ProcessNextAction(message& msg, bool automaticTurn);
    // Dreamcast declaration. No retained caller.
    int ValidHexToStandOn(int) const;
    void SetCombatDirections(int hex);
    int DoSurrender();
    int CheckWin(message* msg);
    // Dreamcast declaration. No retained caller.
    void DoLoseWindow();
    void end_placement();
    void ResetRound();
    // Dreamcast declarations with no retained callers.
    void ClearWinLoseBottom(heroWindow*);
    void ShowWinLoseArtifact(heroWindow*, int);
    // Enable commands for the new active stack.
    void GetControl();
    int GetPointer(int inCombatCommand, int iHexIndex);
    void ResetMouse();
    // Dreamcast declaration. No retained caller.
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
SIZE(combatManager::TWallTraits, 0x24);

DC_ADDRESS(0x027ec8, 0x12)
DC_LOC(1460, 2)
inline bool combatManager::ValidHex(int iHex)
{
    return iHex >= 0 && iHex < COMBAT_GRID_CELLS;
}

// SoD 0x475200 passes the caster kind through unchanged. Dreamcast
// used a Boolean before artifacts could cast spells.
DC_ADDRESS(0x042a3c, 0x38)
DC_LOC(1466, 3)
inline army* combatManager::find_resurrection_target(SpellID spell, long group, long hex,
                               TSpellCasterType creature_spell)
{
    if (spell == eSpellAnimateDead)
        return find_animate_dead_target(group, hex);
    return find_resurrection_target(group, hex, creature_spell);
}

DC_ADDRESS(0x027edc, 0x20)
DC_LOC(1473, 2)
inline long combatManager::get_wall_strength(TWallTargetId target) const
{
    return wallLevel[wallTargets[target].wall];
}

DC_ADDRESS(0x027efc, 0x2c)
DC_LOC(1478, 2)
inline army* combatManager::get_current_army()
{
    return &Armies[currArmyGroup][currArmyIndex];
}

DC_ADDRESS(0x1581b8, 0x2c)
DC_LOC(1483, 2)
inline const army* combatManager::get_current_army() const
{
    return &Armies[currArmyGroup][currArmyIndex];
}

// The combat controls occupy the strip below this area.
DC_ADDRESS(0x070a2c, 0x2a)
DC_LOC(1488, 2)
inline bool combatManager::InCombatArea(int x, int y)
{
    return x >= 0 && x < SCREEN_WIDTH && y >= 0 && y < COMBAT_AREA_HEIGHT;
}

DC_ADDRESS(0x027f28, 0xc)
DC_LOC(1494, 2)
inline bool combatManager::is_in_second_phase() const
{
    return in_second_phase;
}

DC_ADDRESS(0x063a44, 0xa)
DC_LOC(1500, 2)
inline int combatManager::GetHexIndex(int x, int y)
{
    return y * COMBAT_GRID_ROW_STRIDE + x;
}

DC_ADDRESS(0x063a50, 0xa)
DC_LOC(1506, 2)
inline bool combatManager::RowIsOdd(int y) const
{
    return (y & 1) != 0;
}

DC_ADDRESS(0x027f34, 0x18)
DC_LOC(1513, 2)
inline int combatManager::GridY(int index)
{
    return index / COMBAT_GRID_ROW_STRIDE;
}

DC_ADDRESS(0x027f4c, 0x18)
DC_LOC(1519, 2)
inline int combatManager::GridX(int index)
{
    return index % COMBAT_GRID_ROW_STRIDE;
}

// Exclude the two margin columns of a valid row.
DC_ADDRESS(0x027f64, 0x3c)
DC_LOC(1525, 7)
inline bool combatManager::InInvisibleColumn(int index)
{
    if (!ValidHex(index))
        return false;
    int column = GridX(index);
    return column == 0 || column == COMBAT_GRID_LAST_COLUMN;
}

DC_ADDRESS(0x063a5c, 0x2c)
DC_LOC(1537, 2)
inline hexcell& combatManager::GetCell(int x, int y)
{
    return cell[GetHexIndex(x, y)];
}

// The argument identifies a hex. Its cell supplies the obstacle index.
//
// Dreamcast 0x27fa0 and SoD 0x44d0c0 both take this path. The path,
// message and drawing code also index the obstacle vector directly.
DC_ADDRESS(0x027fa0, 0x34)
DC_LOC(1542, 5)
inline combatManager::TObstacle& combatManager::GetObstacle(int index)
{
    return Obstacles[cell[index].obstacleIndex];
}

DC_ADDRESS(0x04cc74, 0x18)
DC_LOC(1555, 2)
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
DATA(0x006989ec) extern int gbProcessingCombatAction;

// SetupCombat saves the incoming random seed.
extern int g_combatSeed;

// Base damage per town type. The path search also uses this damage to
// decide whether forcing a stack into the moat is worthwhile.
//
// SetupAndLoadObstacles reads the Tower entry at 0x63bd20.
extern const int g_moatDamage[];

extern const char* g_moatAttackMessages[kNumTownTypes];

#endif  /* HOMM3_CMBTMGR_H */
