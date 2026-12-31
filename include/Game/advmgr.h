#ifndef HOMM3_ADVMGR_H
#define HOMM3_ADVMGR_H

#include "fixed_ints.h"
#include "playercount.h"

#include <vector>

#include "basemgr.h"
#include "heroclass.h"
#include "herospec.h"
#include "global.h"
#include "primaryskill.h"
#include "secondaryskill.h"
#include "sskilltraits.h"
#include "struct.h"
#include "adventure_info.h"
#include "kb.h"

namespace Era { class AdventureVisit; }
class TAdventureMapWindow;
class heroWindow;
class BlackBoxData;
class CNetMsgHandler;
class resource;
class sample;
struct _SAMPLE;
class TreasureData;
struct ExtraInfoUnion;
struct type_creature_bank;
struct type_university;
class armyGroup;
class playerData;

#include "retailobjecttype.h"
#include "screengeometry.h"

// What the status panel shows in place of a visited object's message
// when the player has object messages skipped (HD's "Show object
// messages" off, UI.AdvMgr.SkipMapMsgs):
//
//     TEXT           ICONS, one     ICONS, two     CAPTION
//   +----------+   +----------+   +----------+   +----------+
//   |          |   |  line 1  |   |  line 1  |   |  line 1  |
//   |   the    |   |          |   |          |   |          |
//   |  whole   |   |   [  ]   |   | [ ]  [ ] |   | caption  |
//   |   text   |   | caption  |   | cap  cap |   |          |
//   |          |   |          |   |          |   |          |
//   +----------+   +----------+   +----------+   +----------+
//
// A caption is the icon's own text: an artifact or spell name, an
// amount, a skill.
struct TObjectPanelMessage {
    enum ELayout {
        // The whole text in the tiny font, centred both ways.
        LAYOUT_TEXT,
        // The text over one or two icons with their captions.
        LAYOUT_ICONS,
        // The text over the first icon's caption, centred in the panel
        // without the icon.
        LAYOUT_CAPTION
    };
    enum { ICON_COUNT = 2 };

    ELayout layout;
    std::string text;
    type_dialog_icon icons[ICON_COUNT];

    TObjectPanelMessage();
    TObjectPanelMessage(ELayout layout_, const char* text_,
                        i32 resource1 = const_no_resource, i32 qualifier1 = 0,
                        i32 resource2 = const_no_resource, i32 qualifier2 = 0);
    // A dialog text up to its first line break.
    static std::string FirstLine(const char* text);
};

// QuickInfo indexes these names by terrain type on empty ground.
extern const char* gTerrainNames[];
// The HD edition draws the radar anew, in its high-resolution layout and in
// the 32-bit modes: all obstacles, large maps scaled evenly, and a frame of
// the real view's size.
bool HasHDRadar();
// How many of the radar's 144 pixels a tile of the map takes.
float RadarPixelsPerTile();
extern i32 giCurWatchPlayer;
// The player whose knowledge and riches the map's texts, right-click boxes
// and panels show. The original takes the player on turn: while the
// computer or another person moves, it tells what that player has visited,
// owns or can afford. With HD+ it is the player at this screen.
i32 InformedPlayer();
extern i32 giDebugLevel;
// Show the computer player's route during AI_AttemptMove.
extern i32 giShowComputerRoute;

bool InitializeCreatureGeneratorNames();
bool InitializeExtraInfoText();

// Populated from xtrainfo.txt at startup.
extern const char* gExtraInfoText[WateringHoleInfo + 1];
extern const char* gBorderGuardColors[];
extern const char* gCreatureGenerator1Names[];
extern const char* gCreatureGenerator4Names[];
extern const char* TerrainFilenames[];
// Mine descriptions 0..6 follow resource order. Row 7 is the abandoned mine.
extern const char* gMineDescriptions[ABANDONED + 1];
// Daily yields and capture messages in resource order.
extern i32 gMineCharacteristics[NUM_RESOURCES];
extern const char* gMineEventText[];
// ShowRoute looks up the arrow frame by outgoing then incoming direction.
// A route value of zero means no arrow and one marks the destination.
// DrawArrow subtracts one from every nonzero value to get a sprite frame.
extern i8 gbArrow[MAP_DIRECTION_COUNT][MAP_DIRECTION_COUNT];

// Pending action for DoAdvCommand.
enum EAdvCommand {
    ADV_COMMAND_NONE = -1,
    // Retarget the path at the last map hover, then walk it.
    ADV_COMMAND_MOVE_HERO = 1,
    ADV_COMMAND_VIEW_HERO = 2,
    ADV_COMMAND_VIEW_TOWN = 3,
    ADV_COMMAND_SELECT_HERO = 4,
    ADV_COMMAND_SELECT_TOWN = 5,
    // View the town under the hero.
    ADV_COMMAND_VIEW_OBSCURED_TOWN = 6,
    ADV_COMMAND_WALK_ROUTE = 7,
    ADV_COMMAND_SHIPYARD = 8
};

extern _SAMPLE* hWalkSample;
extern sample* newWalkSample;
extern i32 gbHitEvent;
extern i32 gbLowMemory;

extern i32 giOverviewReturnAction;
extern i32 giOverviewReturnActionExtra;

extern bool gbFollowPlayerMode;
extern i32 gbBlackoutPlayer;
extern bool gbGoSolo;

extern i32 giSoloPos;

extern i32 gbLastCheaterState;
extern i32 gbLastDebugState;

extern u32 giForceSwitchMusic;
class philAI;
extern philAI* gpPhilAI;

#define END_GAME_FORCE_NONE 0
#define END_GAME_FORCE_VICTORY 1
#define END_GAME_FORCE_DEFEAT 2

void CheckEndGame(i32 bForceWin);

// Main checks for game over before and after dispatching messages.
extern i32 gbGameOver;

// A town selection in Kingdom Overview returns the town ID in
// giOverviewReturnActionExtra and suppresses the screen fade.
enum EOverviewExit {
    OVERVIEW_EXIT_TOWN = 2
};

// Tile size on the world map, in pixels.
extern float giViewWorldScaleFloat;

// The three zoom levels shared by the world map and radar.
#define VIEW_WORLD_TILE_SCALE_FULL 16.0f
#define VIEW_WORLD_TILE_SCALE_MID 11.84f
#define VIEW_WORLD_TILE_SCALE_FAR 7.68f

// Several objects use the same looping sound.
enum e_looping_sound_id {
    invalid_sound = -1,
    minotaur_generator_sound = 0,
    gorgon_generator_sound = 0,
    crossbowman_generator_sound = 1,
    lizardman_generator_sound = 1,
    arena_sound = 2,
    behemoth_generator_sound = 3,
    roc_generator_sound = 4,
    buoy_sound = 5,
    campfire_sound = 6,
    beholder_generator_sound = 7,
    cyclops_generator_sound = 7,
    demon_generator_sound = 7,
    troglodyte_generator_sound = 7,
    cyclops_bank_sound = 7,
    abandoned_mine_sound = 7,
    black_knight_generator_sound = 8,
    lich_generator_sound = 8,
    vampire_generator_sound = 8,
    wight_generator_sound = 8,
    sepulcher_sound = 8,
    zombie_generator_sound = 8,
    devil_generator_sound = 9,
    hell_hound_generator_sound = 10,
    bone_dragon_generator_sound = 11,
    green_dragon_generator_sound = 11,
    red_dragon_generator_sound = 11,
    dragon_city_sound = 11,
    golem_factory_sound = 12,
    siege_weapon_factory_sound = 12,
    fountain_of_youth_sound = 13,
    fire_elemental_generator_sound = 14,
    imp_generator_sound = 14,
    pit_fiend_generator_sound = 14,
    imp_bank_sound = 14,
    pillar_of_fire_sound = 14,
    rally_flag_sound = 15,
    fountain_of_fortune_sound = 16,
    water_elemental_generator_sound = 16,
    magic_spring_sound = 16,
    gem_mine_sound = 17,
    gremlin_generator_sound = 18,
    griffin_generator_sound = 19,
    gargoyle_generator_sound = 19,
    griffin_bank_sound = 19,
    harpy_generator_sound = 20,
    centaur_generator_sound = 21,
    stables_sound = 21,
    cavalier_generator_sound = 21,
    hydra_generator_sound = 22,
    training_grounds_sound = 23,
    dragonfly_generator_sound = 23,
    dragonfly_bank_sound = 23,
    wood_mine_sound = 24,
    shipyard_sound = 24,
    magic_plains_sound = 25,
    genie_generator_sound = 25,
    mage_generator_sound = 25,
    anti_magic_garrison_sound = 25,
    magic_school_sound = 25,
    black_market_sound = 26,
    trading_post_sound = 26,
    merc_camp_sound = 27,
    refugee_camp_sound = 27,
    water_wheel_sound = 28,
    gold_mine_sound = 29,
    lith_one_way_sound = 30,
    lith_two_way_sound = 31,
    monk_generator_sound = 32,
    basilisk_generator_sound = 33,
    wyvern_generator_sound = 33,
    orc_generator_sound = 34,
    gnoll_generator_sound = 34,
    pegasus_generator_sound = 35,
    pikeman_generator_sound = 36,
    angel_generator_sound = 37,
    sanctuary_sound = 37,
    temple_sound = 37,
    shrine_sound = 38,
    star_axis_sound = 39,
    mercury_mine_sound = 39,
    sulfur_mine_sound = 40,
    ore_mine_sound = 40,
    war_school_sound = 41,
    defense_tower_sound = 41,
    hill_fort_sound = 41,
    garrison_sound = 41,
    swordsman_generator_sound = 42,
    titan_generator_sound = 43,
    elemental_conflux_sound = 43,
    unicorn_generator_sound = 44,
    volcano_sound = 45,
    air_elemental_generator_sound = 46,
    crystal_mine_sound = 47,
    cursed_ground_sound = 48,
    thieves_guild_sound = 49,
    dwarf_generator_sound = 50,
    dwarf_bank_sound = 50,
    earth_elemental_generator_sound = 51,
    elf_generator_sound = 52,
    faerie_ring_sound = 53,
    garden_of_revelation_sound = 54,
    treefolk_generator_sound = 54,
    underground_gate_sound = 55,
    goblin_generator_sound = 56,
    mystical_garden_sound = 57,
    manticore_generator_sound = 58,
    medusa_generator_sound = 59,
    medusa_bank_sound = 59,
    naga_generator_sound = 60,
    naga_bank_sound = 60,
    ogre_generator_sound = 61,
    siren_sound = 62,
    skeleton_generator_sound = 63,
    tavern_sound = 64,
    efreet_generator_sound = 65,
    gog_generator_sound = 65,
    windmill_sound = 66,
    whirlpool_sound = 67,
    wolf_rider_generator_sound = 68,
    shore_sound = 69,
    // Banks of the mod "WoG" of ERA.
    beholder_bank_sound = 70,
    mansion_sound = 71,
    spit_sound = 72,
    red_tower_sound = 73,
    black_tower_sound = 74,
    ivory_tower_sound = 75,
    churchyard_sound = 76,
    experimental_shop_sound = 77,
    picket_sound = 78,
    // Its warehouses. That of Mithril sounds like that of crystal.
    wood_warehouse_sound = 79,
    mercury_warehouse_sound = 80,
    ore_warehouse_sound = 81,
    sulfur_warehouse_sound = 82,
    crystal_warehouse_sound = 83,
    gem_warehouse_sound = 84,
    gold_warehouse_sound = 85,
    max_environment_sounds = 86
};

extern const char* const LoopingSampleNames[max_environment_sounds];

struct soundNode {
public:
    i32 soundId; // the standard loop IDs and those added by the mods
    i32 priority;
};

enum type_adventure_cursor {
    ADV_ARROW_POINTER = 0,
    ADV_WAIT_POINTER = 1,
    ADV_HERO_INFO_POINTER = 2,
    ADV_TOWN_INFO_POINTER = 3,
    ADV_WALK_POINTER = 4,
    ADV_SWORD_POINTER = 5,
    ADV_BOAT_POINTER = 6,
    ADV_ANCHOR_POINTER = 7,
    ADV_EXCHANGE_POINTER = 8,
    ADV_EVENT_POINTER = 9,
    ADV_MULTI_TURN_OFFSET = 6,
    ADV_BOAT_EVENT_POINTER = 28,
    ADV_SCROLL_POINTER = 32,
    ADV_SCROLL_NORTH = ADV_SCROLL_POINTER + MAP_DIRECTION_NORTH,
    ADV_SCROLL_NORTHEAST = ADV_SCROLL_POINTER + MAP_DIRECTION_NORTHEAST,
    ADV_SCROLL_EAST = ADV_SCROLL_POINTER + MAP_DIRECTION_EAST,
    ADV_SCROLL_SOUTHEAST = ADV_SCROLL_POINTER + MAP_DIRECTION_SOUTHEAST,
    ADV_SCROLL_SOUTH = ADV_SCROLL_POINTER + MAP_DIRECTION_SOUTH,
    ADV_SCROLL_SOUTHWEST = ADV_SCROLL_POINTER + MAP_DIRECTION_SOUTHWEST,
    ADV_SCROLL_WEST = ADV_SCROLL_POINTER + MAP_DIRECTION_WEST,
    ADV_SCROLL_NORTHWEST = ADV_SCROLL_POINTER + MAP_DIRECTION_NORTHWEST,
    ADV_HIGHLIGHTED_POINTER = 40,
    ADV_DIMENSION_DOOR_POINTER = 41,
    ADV_SKUTTLE_BOAT_POINTER = 42
};

// The ninth bit of GetMapExtra marks a square a monster guards: the
// monster's own square and the neighbors FindAdjacentMonster counts as
// guarded. SetupAdjacentMons sets and clears it across the whole map.
enum EMapExtraFlag {
    MAP_EXTRA_MONSTER = 0x100
};

class textEntryWidget;

class NewfullMap;
class NewmapCell;
class Bitmap816;
class CSprite;
class hero;

void set_pyramid_help(char* buffer, const NewmapCell* cell, const hero* current_hero,
                      const char* separator);

// Bit mask for the player whose map we are viewing.
extern u8 giCurWatchPlayerBit;

extern i32 gbDrawingPuzzle;

// Force the map origin to (0, 0) and draw a full shroud.
extern i32 gbAllBlack;

extern i32 bSpecialHideCursor;

// EraseAndFizzle suspends color cycling until the animation finishes.
extern bool ColorCyclingEnabled;
extern bool gbInReplay;

#define ADV_TILE_SIZE 32

// The three hulls are AB01_, AB02_ and AB03_. A map can place any of them.
// Summon Boat uses AB01_ only when it creates a new boat. Moving an
// existing boat leaves its hull alone.
#define BOAT_TYPE_SUMMONED 0
#define BOAT_TYPE_SHIPYARD 1

enum EBoatTypeCount {
    BOAT_TYPE_COUNT = 3
};

// ScanForHeroOrBoat checks the current row first, from left to right.
enum EHeroBoatFootprint {
    HERO_BOAT_COLUMNS = 3,
    HERO_BOAT_ROWS = 2,
    HERO_BOAT_PARTS = HERO_BOAT_COLUMNS * HERO_BOAT_ROWS,
    HERO_BOAT_WIDTH = HERO_BOAT_COLUMNS * ADV_TILE_SIZE,
    HERO_BOAT_HEIGHT = HERO_BOAT_ROWS * ADV_TILE_SIZE
};

// A sprite anchored one tile to the right contributes its left tile.
// The same reversal applies to the two rows.
#define HERO_BOAT_SOURCE_X(tileX, column) \
    ((tileX) + (HERO_BOAT_COLUMNS - (column) - 1) * ADV_TILE_SIZE)
#define HERO_BOAT_SOURCE_Y(tileY, row) \
    ((tileY) + (HERO_BOAT_ROWS - (row) - 1) * ADV_TILE_SIZE)

struct TDrawParts {
public:
    bool IsValid;
    i32 X;
    i32 Y;
    i32 id;

    TDrawParts() : IsValid(false) {}

    // The scan also stores boat indices here for the boat drawing pass.
    THeroID GetHeroId() const { return THeroID(id); }
};

// The radar and the flags on map objects share one color per player.
#define ADV_PLAYER_COLOR_BASE 64

// On the 800 x 600 screen the map spans 19 by 17 tiles. The frame covers
// eight pixels at each side, leaving 592 pixels for the map and its
// rollover bar. A larger screen widens the view (see TScreenGeometry);
// these constants keep the original view for the rules that are tied to
// it, such as the computer players' grail search.
//
//   screen x    0    8                      600  608
//               |----+-----------------------+----|
//               |    |<--- visible map ----->|    |
enum EAdventureViewBounds {
    ADV_TILE_COLUMNS = 19,
    ADV_TILE_ROWS = 17,
    ADVENTURE_VIEW_LEFT = TScreenGeometry::MAP_VIEW_FRAME,
    ADVENTURE_VIEW_TOP = TScreenGeometry::MAP_VIEW_FRAME,
    ADVENTURE_VIEW_RIGHT = ADV_TILE_COLUMNS * ADV_TILE_SIZE - ADVENTURE_VIEW_LEFT,
    ADVENTURE_VIEW_BOTTOM = ADVENTURE_VIEW_TOP + ADV_TILE_ROWS * ADV_TILE_SIZE,
    ADVENTURE_VIEW_WIDTH = ADVENTURE_VIEW_RIGHT - ADVENTURE_VIEW_LEFT,
    ADVENTURE_VIEW_HEIGHT = ADVENTURE_VIEW_BOTTOM - ADVENTURE_VIEW_TOP
};

// Both map windows draw into the same square radar.
enum EAdventureRadarBounds {
    ADVENTURE_RADAR_LEFT = 630,
    ADVENTURE_RADAR_TOP = 26,
    ADVENTURE_RADAR_SIZE = 144
};

// Selecting a hero between moves rebuilds the route. During a move
// the hero keeps the route already in progress.
enum EHeroMovePhase {
    BETWEEN_HERO_MOVES = 0,
    DURING_HERO_MOVE = 1
};

// Most fights draw a fresh seed. Creature banks and network battles
// supply the seed so the same fight can be reproduced.
#define RANDOM_COMBAT_SEED (-1)

// The HD edition saves the game as BATTLE before each battle the local
// player's hero starts on that player's turn (Misc.BattleSaver, with
// HD+), with the hero's movement points from before the step that led to
// the battle, so that the approach can be tried again (events.cpp).
class TBattleSaver {
public:
    static bool Active();
    // A walk was ordered: a new approach begins.
    static void WalkOrdered();
    // The current hero is about to take a step.
    static void StepStarts(hero* who, EMapDirection direction);
    // A Dimension Door is about to land the hero on the square.
    static void DimensionDoorLands(type_point destination);
    // The hero stands on an object's trigger square.
    static void ObjectVisited();
    // A battle is starting.
    static void BattleStarts();
};

class advManager final : public baseManager {
public:
    // The clip rectangle of the adventure map view.
    static SLimitData mapLimits();

    // NONE and HOLD have no timeout. A resource message stays up for
    // five seconds, compared with three for most other messages.
    enum EBottomViewType {
        BVTYPE_NONE = 0,
        BVTYPE_NEW_TURN,
        BVTYPE_KINGDOM,
        BVTYPE_HERO,
        BVTYPE_TOWN,
        BVTYPE_ENEMY_TURN,
        BVTYPE_RESOURCE_MESSAGE,
        BVTYPE_MESSAGE,
        BVTYPE_HOLD,
        // A visited object's message (TObjectPanelMessage).
        BVTYPE_OBJECT_MESSAGE
    };
    // A negative timeout selects the view's standard delay. The long
    // timeout keeps the new-turn notice up between hotseat players.
    enum EBottomViewTime {
        BOTTOM_VIEW_DEFAULT_TIME = -1,
        BOTTOM_VIEW_LONG_TIME = 9999999
    };
    // The hero's cell in the original view. Dimension Door reaches as far
    // as that view showed round the hero, whatever the screen shows.
    enum EHeroViewTile {
        HERO_VIEW_TILE_X = ADV_TILE_COLUMNS / 2,
        HERO_VIEW_TILE_Y = ADV_TILE_ROWS / 2,
        DIMENSION_DOOR_REACH_X = HERO_VIEW_TILE_X,
        DIMENSION_DOOR_REACH_Y = HERO_VIEW_TILE_Y,
        // For the player the row that shows under the view's bottom edge
        // counts too, so the reach covers 19 x 18 cells.
        DIMENSION_DOOR_REACH_DOWN = DIMENSION_DOOR_REACH_Y + 1,
        DIMENSION_DOOR_COLUMNS = 2 * DIMENSION_DOOR_REACH_X + 1,
        DIMENSION_DOOR_ROWS = DIMENSION_DOOR_REACH_Y + 1 + DIMENSION_DOOR_REACH_DOWN
    };
    // The moving hero occupies the middle tile of the lower row. The map
    // view draws it round gScreen's hero cell; View World keeps these.
    enum ECursorDrawCell {
        CURSOR_DEST_Y0 = HERO_VIEW_TILE_Y - 1,
        CURSOR_DEST_Y1 = HERO_VIEW_TILE_Y,
        CURSOR_DEST_X0 = HERO_VIEW_TILE_X - 1,
        CURSOR_DEST_X1 = HERO_VIEW_TILE_X,
        CURSOR_DEST_X2 = HERO_VIEW_TILE_X + 1
    };
    enum EObjectDrawLayer {
        OBJECT_DRAW_LAYER_HERO_FRONT = 1,
        OBJECT_DRAW_LAYER_HERO_BACK = 2,
        OBJECT_DRAW_LAYER_LAST = 6
    };
    // The map scrolls while the pointer is this close to a screen edge.
    enum EHoverBounds {
        HOVER_SCROLL_MARGIN = 16
    };
    enum ECloudDrawFrame {
        CLOUD_DRAW_FRAME_1 = 1,
        CLOUD_DRAW_FRAME_3 = 3,
        CLOUD_DRAW_FRAME_5 = 5,
        CLOUD_DRAW_FLIPPED_OFFSET = 100
    };
    enum EAdventureScreenUpdate {
        ADVENTURE_SCREEN_X = 0,
        ADVENTURE_SCREEN_Y = ADVENTURE_VIEW_TOP,
        ADVENTURE_SCREEN_WIDTH = ADV_TILE_COLUMNS * ADV_TILE_SIZE,
        ADVENTURE_SCREEN_HEIGHT = ADVENTURE_VIEW_HEIGHT,
        // Minimum interval between animation frames, in milliseconds.
        ADVENTURE_ANIMATION_INTERVAL = 180
    };
    // Clicking here cycles views. Right-clicking opens status window help.
    enum EBottomViewIdBand {
        BOTTOM_VIEW_ID_FIRST = 2000,
        BOTTOM_VIEW_ID_LAST = 2200
    };
    enum EFizzleSound {
        // HeroLoses can skip both the transition and its sound.
        FIZZLE_SKIP = -1,
        FIZZLE_SOUND_KILL_FADE = 0,
        FIZZLE_SOUND_PICKUP = 1
    };
    enum EAdventureSoundExtent {
        ADVENTURE_ACTIVE_SOUND_COUNT = 4,
        // TrimLoopingSounds adjusts the cache for map size and free memory.
        DEFAULT_SOUND_CACHE_LIMIT = 4,
        CURSOR_FLIGHT_SAMPLE = kNumTerrainTypes,
        SOUND_PRIORITY_UNSET = 0x7f
    };
    enum EEnvironmentSoundPass {
        REFRESH_ACTIVE_SOUNDS = 1,
        ADD_NEW_SOUNDS = 2
    };
    CNetMsgHandler* pNetMsgHandler;
    bool DebugShowFPS;
    bool DebugViewAll;  // bypasses hover ownership checks
    i32 advCommand;  // set by map-hover actions
    TAdventureMapWindow* advWindow;
    u16* pRouteArray;
    i32 bShowRoute;  // gates both arrow draw passes
    // SeedTo starts over on an invalid search and skips a completed one.
    i32 seedingValid;
    i32 fullySeeded;
    // Used to choose the terrain music.
    i32 lastTerrain;
    NewfullMap* map;
    CSprite* groundTileset[kNumTerrainTypes];
    CSprite* riverTileset[kNumRiverTypes];
    CSprite* roadTileset[kNumRoadTypes];
    CSprite* borderTileset;
    CSprite* arrowTileset;
    CSprite* gemIcons[4];
    CSprite* starTileset;
    CSprite* radarIcons;
    // The high-resolution interface's lines for the frame round the map
    // view on the radar: a row and a column of pixels. NULL when the
    // player's copy has none.
    Bitmap816* radarFrameRow;
    Bitmap816* radarFrameColumn;
    CSprite* cloudIcons;
    // Close releases each cached resource before clearing the list.
    std::vector<resource*> CachedGraphics;

    advManager();
    virtual i32 Open(i32 newPriority);
    virtual void Close();
    virtual i32 Main(message& msg);
    void UpdateScreen(i32 bAllowIntermediateMouse = 0, i32 bForceDraw = 0);
    BlackBoxData* get_black_box(const ExtraInfoUnion* cell) const;
    TreasureData* get_treasure_data(NewmapCell* cell) const;
    void RedrawAdvScreen(bool bUpdate = true, bool bForceSaveBorder = false);
    NewmapCell* DoAdvCommand(type_point& trigger_point);
    void DoEvent(NewmapCell* eventCell, type_point point);
    void DoAIEvent(NewmapCell* cell, class hero* current_hero,
                   type_point point);
    void DeactivateCurrTown(bool waitingPlayer = false);
    void DemobilizeCurrHero(bool waitingPlayer = false, bool draw_changes = true);
    void DeactivateCurrHero(bool waitingPlayer = false);
    void HeroSwap(class hero* leftHero, class hero* rightHero, bool redraw = true);
    // The heroes of a town share their spells and meet on the town screen (ERA).
    void TownSwap(class hero* leftHero, class hero* rightHero);
    void GeneratorEvent(class hero* who, NewmapCell* eventCell,
                        type_point point);
    void TownEvent(NewmapCell* cell, type_point point,
                   bool human_player);
    i32 CombatMonsterEvent(class hero* who, TCreatureType monType,
                           i32* numMons, NewmapCell* eventCell,
                           type_point point, enum TCreatureType monType2,
                           i32 numMons2, i32 numGroups2,
                           enum TCreatureType monType3, i32 numMons3,
                           i32 numGroups3, bool band = false);
    void DoWhirlpool(class hero* who);
    bool DoSystemOptions();
    void HeroLoses(class hero* who, i32 vanish_sound);
    void InsertSound(i32 x, i32 y, i32 z, i32 soundPriority, i32 soundsType);
    void showPlace(type_point place, i32 wait);
    void EraseAndFizzle(NewmapCell* eventCell, type_point point,
                        i32 fizzleSound);
    i32 ProcessSelect(const message& msg, type_point& trigger_point,
                      NewmapCell*& peventCell);
    i32 ProcessDeSelect(const message& msg, bool& exitFlag,
                        type_point& trigger_point, NewmapCell*& peventCell);
    i32 ProcessKeyPress(const message& msg, bool& exitFlag,
                        type_point& trigger_point, NewmapCell*& peventCell);
    void ProcessRadarSelect(const message& msg);
    void ProcessMapSelect(const message& msg, type_point& trigger_point,
                          NewmapCell*& peventCell);
    void EraseObj(NewmapCell* thisCell, type_point point,
                  bool record);
    void OverrideBottomView(EBottomViewType view, i32 time);
    void HideRoute(i32 bUpdateScreen, i32 bRemoveTarget, i32 bChangeButton);
    // Reseed clears the cached search. SeedTo supplies the next target.
    void Reseed(i32 targetX = 0, i32 targetY = 0);
    void CheckDimNextHeroBut();
    void CheckAdjacentMon(i32* bFoughtBattle);
    void SetInitialMapOrigin();
    i32 DoCombat(type_point point, class hero* leftHero,
                 armyGroup* leftArmyGroup, i32 iRightPlayer,
                 class town* rightTown, class hero* rightHero,
                 armyGroup* rightArmyGroup, i32 iSeed = RANDOM_COMBAT_SEED,
                 bool bFinishHeroes = true, bool alternate_layout = false,
                 bool band = false);
    // One run of DoCombat's battle. When the player asks in the results
    // window to fight it again (combatManager::m_replayChosen), nothing of
    // the result is applied beyond what the battle itself changed.
    i32 FightBattle(type_point point, class hero* leftHero,
                    armyGroup* leftArmyGroup, i32 iRightPlayer,
                    class town* rightTown, class hero* rightHero,
                    armyGroup* rightArmyGroup, i32 iSeed,
                    bool bFinishHeroes, bool alternate_layout, bool band);
    // A wandering monster turns to face the attacking hero.
    CSprite* monAttackSprites;
    type_point map_origin;
    type_point last_map_hover;
    i32 lastHoverX;
    i32 lastHoverY;
    i32 scrollX;
    i32 scrollY;
    i32 animFrame;
    i32 animCtr;
    // Pause frame updates and timer catch-up together.
    bool animCtrPaused;
    i32 flagFrame;
    CSprite* cursorIcons[kNumHeroClasses];  // indexed by hero class
    CSprite* boatIcons[BOAT_TYPE_COUNT];  // indexed by boat type
    CSprite* boatFrothIcons[BOAT_TYPE_COUNT];  // indexed by boat type
    CSprite* flagIcons[kNumPlayers];  // indexed by player owner
    CSprite* boatFlagIcons[BOAT_TYPE_COUNT][kNumPlayers];  // [boat type][player owner]
    bool cursorVisible;  // gates map cursor overlays
    // The moving cursor represents a HERO on land and a BOAT at sea.
    i32 cursorType;
    // Also holds raw hero and boat facings restored from saved games.
    i32 cursorDirection;
    i32 cursorBaseFrame;
    i32 cursorSequence;
    i32 cursorFrameCount;
    i32 cursorTurning;
    i32 cursorDrawn;  // cleared at the start of CompleteDraw
    bool bCurHeroMobile;
    i32 iShowMode;
    i32 gbForceCompleteDraw;
    // Object and sequence are -1 when no monster is attacking.
    i32 monAttackObjIndex;
    i32 monAttackSpriteIndex;
    i32 monAttackFlip;
    i32 touchedSounds;
    soundNode soundArray[ADVENTURE_ACTIVE_SOUND_COUNT];
    std::vector<sample*> loopedSample;
    // The flight sound follows one walking sound per terrain.
    sample* cursorSamples[CURSOR_FLIGHT_SAMPLE + 1];
    i32 bHeroLogoShowing;
    bool bHeroMoving;
    // A turn update resets the current view without clearing the window.
    EBottomViewType CurrentBottomView;

private:
    EBottomViewType BottomViewOverride;

    u32 BottomViewOverrideEndTime;
    i32 BottomViewResource;
    i32 BottomViewResourceQty;
    std::string BottomViewText;
    TObjectPanelMessage BottomViewObjectMessage;
    // Per University, a bit for each player whose team has visited it.
    std::vector<u8> m_universityVisits;
    // The map was checked since another window was last drawn.
    bool m_mapChecked;

public:
    i32 DoNetCombat(class CNetMsg* netMsg);
    void SendHeroTownData(type_point point, hero* leftHero,
                          armyGroup* leftArmyGroup, i32 right_player,
                          town* rightTown, hero* rightHero,
                          armyGroup* rightArmyGroup, i32 iSeed,
                          i32 toWhoNetPos, i32 iWinner,
                          bool bRetreatWin,
                          bool bCombatSurrender);
    void BVResMsg(const char* cMsg, i32 iResType, i32 iResQty);
    void BVMessage(const char* cMsg);

    // An object the local player's hero visits tells its result in a
    // dialog with an OK button and up to two icons. With the HD setting
    // to skip object messages the status panel shows it instead, for
    // OBJECT_MESSAGE_TIME, and the hero walks on: the whole text when
    // there is no icon, else its first line over the icons. A caller
    // whose panel should differ from that gives its own.
    enum { OBJECT_MESSAGE_TIME = 7000 };
    static bool ObjectMessagesInPanel();
    // HD's third adventure screen extension: movement points in the hero
    // list, artifact names on the map.
    static bool ShowsAdventureHints();
    // HD+: a University a team has visited names its four skills to
    // that team. Kept for the game being played and in HD+'s block at the
    // end of a saved game (game.cpp).
    void NoteUniversityVisit(const struct type_university* university,
                             i32 player);
    bool UniversityKnown(const struct type_university* university,
                         i32 player) const;
    void ForgetUniversityVisits();
    // One byte per University, a bit per player, as in the saved game.
    const std::vector<u8>& UniversityVisits() const { return m_universityVisits; }
    void SetUniversityVisits(const std::vector<u8>& visits)
    {
        m_universityVisits = visits;
    }
    // The HD edition checks the map (game::RepairMapConsistency) on the
    // local player's turn when the adventure screen is about to be drawn
    // for the first time since another window was drawn or a game was
    // loaded; every window calls this before it draws itself.
    void CheckMapBeforeDraw(const heroWindow* window);
    // And once a replay of the turns is over, then redraws the screen.
    void CheckMapAfterReplay();
    void ObjectMessage(const char* text,
                       i32 resource1 = const_no_resource, i32 qualifier1 = 0,
                       i32 resource2 = const_no_resource, i32 qualifier2 = 0,
                       const TObjectPanelMessage* panel = NULL);
    void ShowObjectPanel(const TObjectPanelMessage& message);

private:
    bool UpdBottomViewHero(bool force_update);
    bool UpdBottomViewTown(bool force_update);
    bool UpdBottomViewKingdom(bool force_update);
    bool UpdBottomViewEnemyTurn(bool force_update);
    bool UpdBottomViewNewTurn(bool force_update);
    bool UpdBottomViewResMsg(bool force_update);
    bool UpdBottomViewMessage(bool force_update);
    bool UpdBottomViewObjectMessage(bool force_update);
    static bool RecruitsWithoutAsking(TAdventureObjectType dwelling,
                                      const class generator& creatures);
    void DoEventAnchor(class hero* current_hero, bool human_player);
    void DoEventArena(class hero* current_hero, NewmapCell* cell,
                      bool human_player);
    void DoEventArtifact(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player, Era::AdventureVisit& visit);
    void DoArtifactSkillRequirement(class hero* current_hero,
                                    NewmapCell* cell, type_point point,
                                    TSecondarySkill skill, const char* dialog_text,
                                    bool human_player, Era::AdventureVisit& visit);
    void DoEventFreeArtifact(class hero* current_hero, NewmapCell* cell,
                             type_point point, bool human_player, Era::AdventureVisit& visit);
    void FightForArtifact(class hero* current_hero, NewmapCell* cell,
                          type_point point, bool human_player, Era::AdventureVisit& visit);
    void DoCustomArtifact(class hero* current_hero, NewmapCell* cell,
                          type_point point, bool human_player, Era::AdventureVisit& visit);
    void GiveArtifact(class hero* current_hero, type_point point,
                      bool human_player, Era::AdventureVisit& visit, bool ordinaryText = false);
    void PayForArtifact(class hero* current_hero, NewmapCell* cell,
                        type_point point, const char* dialog_text,
                        i16 gold_cost, i16 resource_cost,
                        bool human_player, Era::AdventureVisit& visit);
    // The movement-only map event shares Pandora's Box's record and reward
    // machinery but does not prompt for acceptance.
    void HandleMapEvent(class hero* current_hero, NewmapCell* cell,
                        type_point point, bool human_player);
    void DoEventBlackBox(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player);
    bool GiveBlackBoxReward(const char* text, class hero* current_hero,
                            NewmapCell* cell, type_point point,
                            bool human_player, class BlackBoxData* BlackBox);
    void DoEventBoat(class hero* current_hero, NewmapCell* cell);
    void DoEventBorderGuard(type_point point, NewmapCell* cell,
                            bool human_player);
    void DoEventBorderGate(type_point point, NewmapCell* cell,
                           bool humanPlayer);
    void DoEventBorderTent(NewmapCell* cell, bool human_player);
    void DoEventBouy(class hero* current_hero, NewmapCell* cell,
                     bool human_player);
    void DoEventCampfire(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player);
    void DoEventCloverField(class hero* current_hero, NewmapCell* cell,
                            bool human_player);
    void DoEventCoverOfDarkness(NewmapCell* cell, type_point point,
                                bool human_player);
    i32 CreatureBankEvent(class hero* who, NewmapCell* cell,
                          const char* cText, type_point point,
                          bool human_player);
    void DoEventCreatureBank(class hero* current_hero, NewmapCell* cell,
                             type_point point, bool human_player);
    void DoEventCreatureGenerator(class hero* current_hero, NewmapCell* cell,
                                  type_point point, bool human_player);
    void RecruitAtDwelling(class hero* current_hero, NewmapCell* cell, type_point point,
                           bool human_player, i32 generatorId, const char* generator_name);
    void DoEventDefenseTower(class hero* current_hero, NewmapCell* cell,
                             bool human_player);
    void do_event_dragon_city(class hero* current_hero, NewmapCell* cell,
                              type_point point, bool human_player);
    void DoEventFaerieRing(class hero* current_hero, NewmapCell* cell,
                           bool human_player);
    void DoEventFlotsam(class hero* current_hero, NewmapCell* cell,
                        type_point point, bool human_player);
    void DoEventFountain(class hero* current_hero, NewmapCell* cell,
                         bool human_player);
    void DoEventFountainOfYouth(class hero* current_hero, NewmapCell* cell,
                                bool human_player);
    void DoEventGarden(class hero* current_hero, NewmapCell* cell,
                       bool human_player);
    void DoEventIdol(class hero* current_hero, NewmapCell* cell,
                     bool human_player);
    void DoEventLeanTo(class hero* current_hero, NewmapCell* cell,
                       bool human_player);
    void DoEventLibrary(class hero* current_hero, NewmapCell* cell,
                        bool human_player);
    void DoEventLighthouse(NewmapCell* cell, bool human_player);
    void DoEventMagicSchool(class hero* current_hero, NewmapCell* cell,
                            type_point point, bool human_player);
    void DoEventMagicSpring(class hero* current_hero, NewmapCell* cell,
                            bool human_player);
    void DoEventMagicWell(class hero* current_hero, NewmapCell* cell,
                          bool human_player);
    void DoEventMercenaryCamp(class hero* current_hero, NewmapCell* cell,
                              bool human_player);
    void DoEventMermaid(class hero* current_hero, NewmapCell* cell,
                        bool human_player);
    void DoEventMine(NewmapCell* cell, class hero* current_hero,
                     type_point point, bool human);
    void DoEventMysticalGarden(class hero* current_hero, NewmapCell* cell,
                               bool human_player);
    void DoEventOasis(class hero* current_hero, NewmapCell* cell,
                      bool human_player);
    void do_event_pyramid(class hero* current_hero, NewmapCell* cell,
                          type_point point, bool human_player);
    void DoEventPowerSchool(class hero* current_hero, NewmapCell* cell,
                            bool human_player);
    void DoEventRallyFlag(class hero* current_hero, NewmapCell* cell,
                          bool human_player);
    void DoEventRefugeeCamp(class hero* current_hero, NewmapCell* cell,
                            bool human_player);
    void DoEventResource(NewmapCell* cell, class hero* current_hero,
                         type_point point, bool human_player, Era::AdventureVisit& visit);
    void DoCustomResource(NewmapCell* cell, class hero* current_hero,
                          type_point point, bool human_player, Era::AdventureVisit& visit);
    void DoEventScholar(class hero* current_hero, NewmapCell* cell,
                        type_point point, bool human_player);
    void DoEventSeaChest(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player);
    void DoEventSkeleton(class hero* current_hero, NewmapCell* cell,
                         bool human_player);
    void DoEventSurvivor(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player);
    // One handler serves all three shrine levels.
    void DoEventShrine(class hero* current_hero, NewmapCell* cell,
                       const char* prompt, GlobalInfoFlags type,
                       bool human_player);
    void DoEventSiren(class hero* current_hero, NewmapCell* cell,
                      bool human_player);
    void DoEventSpellScroll(class hero* current_hero, NewmapCell* cell,
                            type_point point, bool human_player);
    void DoCustomSpellScroll(class hero* current_hero, NewmapCell* cell,
                             type_point point, bool human_player);
    void DoEventStables(class hero* current_hero, NewmapCell* cell,
                        bool human_player);
    void DoEventTemple(class hero* current_hero, NewmapCell* cell,
                       bool human_player);
    void DoEventTrainingGrounds(class hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player);
    void DoTreasureDialog(class hero* current_hero, i32 amount,
                          bool human_player);
    void DoEventTreasure(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player, Era::AdventureVisit& visit);
    void DoEventTreeOfKnowledge(class hero* current_hero,
                                NewmapCell* cell, bool human_player);
    void do_event_undead_lair(class hero* current_hero, NewmapCell* cell,
                              const char* question_text,
                              const char* empty_text,
                              const char* reward_text,
                              u32 visited_flag,
                              type_point point);
    void DoEventWagon(class hero* current_hero, NewmapCell* cell,
                      bool human_player);
    void DoEventWanderingMonster(NewmapCell* cell, class hero* current_hero,
                                 type_point point, bool human_player);
    void DoWanderingMonsterResult(NewmapCell* cell, class hero* current_hero,
                                  type_point point, bool human_player);
    void MeetAdjacentMonster(NewmapCell* cell, class hero* current_hero,
                             type_point point, bool human_player);
    void DoEventWarSchool(class hero* current_hero, NewmapCell* cell,
                          bool human_player);
    void do_event_warrior_tomb(class hero* current_hero, NewmapCell* cell,
                               bool human_player);
    void do_event_water_wheel(class hero* current_hero, NewmapCell* cell,
                              bool human_player);
    void do_event_watering_hole(class hero* current_hero, NewmapCell* cell,
                                bool human_player);
    void do_event_whirlpool(class hero* current_hero, NewmapCell* cell,
                            type_point point, bool human_player);
    void do_event_windmill(class hero* current_hero, NewmapCell* cell,
                           bool human_player);
    void do_event_witch_hut(class hero* current_hero, NewmapCell* cell,
                            bool human_player);
    void monsters_fight(class hero* current_hero, NewmapCell* cell,
                        type_point point, bool human_player);
    void monsters_flee(class hero* current_hero, NewmapCell* cell,
                       type_point point, bool human_player);
    void monsters_give_reward(class hero* current_hero, NewmapCell* cell,
                              bool human_player);
    bool monsters_join(class hero* current_hero, NewmapCell* cell,
                       type_point point, bool want_to_fight,
                       bool human_player);
    bool monsters_sell_out(class hero* current_hero, NewmapCell* cell,
                           type_point point, bool want_to_fight,
                           bool human_player);

public:
    void ReceiveHeroTownData(class CCombatInitMsg* pCombatInitMsg,
                             i32* iFromWho, type_point& point,
                             hero** leftHero,
                             armyGroup** leftArmyGroup,
                             i32* right_player, town** rightTown,
                             hero** rightHero,
                             armyGroup** rightArmyGroup, i32* iSeed,
                             i8* iWinner,
                             bool* bRetreatWin,
                             bool* bCombatSurrender);

    // The view's centre: the hero's cell, nine columns from the left and
    // eight rows down on the 800 x 600 screen.
    type_point get_map_center() const
    {
        return type_point(map_origin.x + gScreen.heroColumn,
                          map_origin.y + gScreen.heroRow,
                          map_origin.z);
    }
    void DrawCell(i32, i32, i32, i32, i32, i32, bool);
    void DrawGround(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void DrawUnderlay(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void DrawRoad(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void DrawRiver(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void DrawAdvObjShadow(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void DrawAdvObj(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void DrawArrow(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void DrawArrowShadow(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void DrawShroud(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    // HD's map grid (UI.MapGrid), switched from the quick menu; off when
    // the game starts.
    bool MapGridShown() const { return m_drawMapGrid; }
    void ShowMapGrid(bool shown) { m_drawMapGrid = shown; }
    void VWDrawGround(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void VWDrawUnderlay(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void VWDrawRoad(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void VWDrawRiver(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void VWDrawAdvObjShadow(i32 srcX, i32 srcY, i32 z, i32 destX,
                            i32 destY);
    void VWDrawAdvObj(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void VWDrawShroud(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void VWDrawSymbols(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    bool ScanForHeroOrBoat(i32 srcX, i32 srcY, i32 z, TAdventureObjectType type,
                           TDrawParts (&parts)[HERO_BOAT_PARTS]);
    bool CheckAdvObjCellRow(i32, i32, i32, i32, i32, i32);
    void CompleteDraw(i32 start_x, i32 start_y, i32 z,
                      bool bForceDraw,
                      bool bUpdateBottomView);
    void CompleteDraw(bool bForceDraw);
    void TurnTo(EMapDirection newDirection);
    void MoveOrigin(i32, i32);
    void StartCursor(EMapDirection direction);
    void StopCursor(bool standEnd);
    void DrawCursor(i32 CellX, i32 CellY);
    void DrawCursorShadow(i32 CellX, i32 CellY);
    void DrawCursorAlpha();
    void DrawHeroPart(i32 part, TDrawParts& heroParts, i32 baseX, i32 baseY,
                      i32 tilex, i32 tiley, i32 tilew, i32 tileh);
    void DrawHeroPartShadow(i32 part, TDrawParts& heroParts, i32 baseX,
                            i32 baseY, i32 tilex, i32 tiley, i32 tilew,
                            i32 tileh);
    void DrawBoatPart(i32 part, TDrawParts& boatParts, i32 baseX, i32 baseY,
                      i32 tilex, i32 tiley, i32 tilew, i32 tileh);
    void DrawBoatPartShadow(i32 part, TDrawParts& boatParts, i32 baseX,
                            i32 baseY, i32 tilex, i32 tiley, i32 tilew,
                            i32 tileh);
    void VWDrawHeroPart(i32 part, TDrawParts& heroParts, i32 baseX,
                        i32 baseY, i32 tilex, i32 tiley, i32 tilew,
                        i32 tileh);
    void VWDrawHeroPartShadow(i32 part, TDrawParts& heroParts, i32 baseX,
                              i32 baseY, i32 tilex, i32 tiley, i32 tilew,
                              i32 tileh);
    void VWDrawBoatPart(i32 part, TDrawParts& boatParts, i32 baseX,
                        i32 baseY, i32 tilex, i32 tiley, i32 tilew,
                        i32 tileh);
    void VWDrawBoatPartShadow(i32 part, TDrawParts& boatParts, i32 baseX,
                              i32 baseY, i32 tilex, i32 tiley, i32 tilew,
                              i32 tileh);
    void DrawAdventureMapGems();
    i32 MoreTreesNear(type_point point);
    void PuzzleDraw(i32 startX, i32 startY, i32 z, i32 ultX, i32 ultY);
    void ViewPuzzle();
    void UpdateRadar(type_point origin, bool updateFlag,
                     bool bPartialUpdate, bool view_mines,
                     bool view_heros, bool view_towns);
    void UpdateRadar(bool updateFlag, bool bPartialUpdate, bool view_mines,
                     bool view_heroes, bool view_towns);
    void QuickInfo(i32 cellX, i32 cellY, i32 z);
    void HeroQuickView(THeroID heroId, i32 x, i32 y,
                       bool display_drop_shadow);
    void TownQuickView(i32 townId, i32 x, i32 y,
                       bool display_drop_shadow);
    void MonsterQuickView(const NewmapCell* cell, i32 cellx, i32 celly);
    void SetTownContext(i32 townId, bool waitingPlayer = false,
                        bool update = true);
    void MobilizeCurrHero(i32 bInMove = BETWEEN_HERO_MOVES,
                          bool waitingPlayer = false, bool draw_changes = true);
    void SetHeroContext(THeroID heroId, i32 bInMove = BETWEEN_HERO_MOVES,
                        bool waitingPlayer = false, bool draw_changes = true);
    void DrawRolloverText(const char* text);
    void SetRolloverText(NewmapCell* testCell, i32 rx, i32 ry);
    // Writes the text for a square to gText.
    void WriteRollover(NewmapCell* testCell, i32 rx, i32 ry, const type_point& where);
private:
    void EventSound(NewmapCell* cell);
public:
    void EventSound(i32 eventID, i32 extraInfo);
    void EventWindow(i32, i32, const char*, i32, i32, i32, i32, i32);
    i16 RecruitEvent(hero* who, TCreatureType creature, i16 available);
    NewmapCell* GetCell(i32 x, i32 y, i32 z);
    NewmapCell* GetCell(type_point point);
    void CastSpell(SpellID whichSpell);
    void SummonBoat(TSkillMastery level);
    void SkuttleBoat(TSkillMastery level, bool free = false);
    void DimensionDoor(TSkillMastery level);
    void Identify(TSkillMastery level);
    void Flight(TSkillMastery level);
    void Disguise(TSkillMastery level);
    void WaterWalk(TSkillMastery level);
    enum GateResult { GateUnavailable, GateCancelled, GateArrived };
    // A free gate costs no movement or mana. The computer names its town.
    GateResult TownGate(TSkillMastery level, bool free = false, i32 wanted = -1);
    void TeleportTo(hero* who, type_point destination, const char* sample_name,
                    bool bIsRemoteMove, bool draw_changes,
                    bool is_replay);
    void DoAdventureOptions();

    void GetCursorSampleSet(i32 walkSpeed);
    void SetEnvironmentOrigin(type_point point, i32 reset);
    void FizzleCenter(i32 whichSound);
    void DrawSpellReach();
    void DrawRadarViewFrame(type_point origin, i32 radar_x, i32 radar_y,
                            i32 radar_w, i32 radar_h);
    i32 ProcessWaitingHover(i32 mouseX, i32 mouseY);
    i32 ProcessHover(i32 mouseX, i32 mouseY);
    void ProcessMapSelect2(const message& msg, type_point& trigger_point, NewmapCell*& peventCell);
    // Dig on a square, or with SEARCH_AT_HERO where the selected hero
    // stands.
    enum { SEARCH_AT_HERO = -1 };
    i32 ProcessSearch(i32 x, i32 y, i32 z);
    void UpdBottomView(bool force_update, bool bDrawWindow,
                       bool bUpdate);
    void ShowRoute(i32 bUpdateScreen, i32 bReseed, i32 bChangeButton);
    void SeedTo(type_point target);
    void CheckDimHero();
    void ForceNewHover();
    void ScreenScroll(EMapDirection iDir, i32 bChangeMouse);
    void CheckScreenScroll();
    // HD (UI.AdvMgr.HigherFPS): the view glides from an old origin to the
    // present one.
    void GlideView(i32 fromX, i32 fromY);

    // HD's quick menu, at a point of the screen: the marketplace, the
    // Thieves' Guild and the adventure map switches.
    void QuickMenu(i32 x, i32 y);
    // The HD edition's own adventure map keys, after the game's.
    void ProcessHDKey(const message& msg, bool keyTaken);
    // HD: the wheel over the town list, or over the hero list when it
    // scrolls, moves it a row.
    void ScrollListsWithWheel(const message& msg);
    // HD: the army shown in the status panel can be managed there.
    // The slot marked for a swap, merge or split, or NO_ARMY_SLOT.
    i32 BottomArmySelection() const { return m_bottomArmySlot; }

private:
    i32 m_bottomArmySlot;
    class armyGroup* BottomPanelArmy(class hero*& owner);
    i32 BottomArmySlotAt(i32 x, i32 y) const;
    bool ClickBottomArmy(const message& msg, bool rightClick);
    void MarkBottomArmySlot(i32 slot);
    void RecomputeHeroMovement(class hero* owner);

public:

private:
    // HD's map drag (UI.AdvMgr.DragMap): hold the right or middle button
    // in the map view and the map follows the pointer pixel by pixel,
    // keeping a part-cell offset in scrollX and scrollY.
    struct TMapDrag {
        bool active;
        bool middleButton;
        // Where the button went down.
        i32 pressX;
        i32 pressY;
        // The press point less the part-cell offset at the press, and the
        // view's origin then: the map stays fixed to the pointer.
        i32 anchorX;
        i32 anchorY;
        i32 originX;
        i32 originY;
        u32 lastDrawTime;
    };
    TMapDrag m_mapDrag;
    // Space is being handled for its release (HD).
    bool m_spaceReleased;
    // A rule used the press of Space, so its release does nothing.
    bool m_spaceTaken;
    bool m_drawMapGrid;
    // One draw of a cell of the view, as the passes of CompleteDraw make.
    typedef void (advManager::*TCellDraw)(i32 srcX, i32 srcY, i32 z,
                                          i32 destX, i32 destY);
    void DrawMapGrid();
    void DrawMapGround(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void DrawBorderGround(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY);
    void DrawCells(const std::vector<TCellDraw>& draws, i32 startX, i32 startY,
                   i32 z, i32 columns, i32 firstRow, i32 lastRow);
    void DrawMapInHDOrder(i32 startX, i32 startY, i32 z, i32 columns, i32 rows);
    enum { MAP_DRAG_DRAW_INTERVAL = 7 };

    static bool MapDragEnabled();
    static bool InMapView(i32 x, i32 y);
    bool HandleMapPointer(message& msg);
    void BeginMapDrag(i32 x, i32 y, bool middleButton);
    void DragMapTo(i32 x, i32 y);
    void EndMapDrag();
    void ClampDraggedView();
    void StampLocalHero();
    void DrawDraggedMap();

public:
    bool FindAdjacentMonster(type_point point, type_point& result,
                             type_point excluded);
    void LoadRemote(bool makeOrig);
    void StartLocalPlayerTurn();
    i32 AutoResolveCombat(type_point point, class hero* leftHero,
                          armyGroup* leftArmyGroup, class town* rightTown,
                          class hero* rightHero, armyGroup* rightArmyGroup,
                          i32 x, i32 y);
    i32 GetCloudLookup(i32 srcX, i32 srcY, i32 z);
    void CheckCastSpell();
    void TrimLoopingSounds(i32 iMaxSoundsAllowed);
    i32 GetSoundId(i32 x, i32 y, i32 z);
    bool CheckLoadSample(i32 id_num);
    void DisableButtons();
    void EnableButtons();
    i32 MouseInScrollZone();
    void VWCompleteDraw(i32 startX, i32 startY, i32 z, i32 drawwidth,
                        i32 drawheight);
    u16 GetRouteArray(i32 x, i32 y, i32 z);
    // The hero deals with an object as if he had stepped on it.
    void meet(class hero& who, type_point point);

private:
    void ClearBottomView();

    void DispatchEvent(class hero* current_hero, NewmapCell* cell,
                       type_point point, bool human_player);
    void do_event_hero(class hero* current_hero, NewmapCell* cell,
                       type_point point, bool human_player);
    void do_event_lith_one_way(class hero* current_hero, NewmapCell* cell,
                               type_point point, bool human_player);
    void do_event_lith_two_way(class hero* current_hero, NewmapCell* cell,
                               type_point point, bool human_player);

public:
    void ProcessMapChangeNew(class CMapChange* pMapChange);

    void animate_move(class hero* curr, EMapDirection direction, i32 xInc, i32 yInc);
    // HD (UI.AdvMgr.HigherFPS): one step of a hero at 60 frames a second.
    void GlideHero(i32 speedIndex, i32 xInc, i32 yInc);
    i32 ValidMove(const class hero* currHero, EMapDirection direction, i32 bWithEvent,
                  bool normal_move_only);
    i32 ValidMoveWithEvent(class hero* thisHero, EMapDirection direction);
    NewmapCell* MoveHero(EMapDirection direction, bool standEnd,
                         type_point& trigger_point, i32* bNoMove,
                         bool bComputerMove, i32* bFoughtBattle,
                         bool bIsRemoteMove);
    type_point get_mouse_map_point() const;
    i32 GetMoveShowIt(class hero* currHero, EMapDirection direction);
    void OnMoveHero(class CMapChange* pMapChange);
    void OnTeleportHero(class CMapChange* pMapChange);
    void OnClaimMine(class CMapChange* pMapChange);
    void OnClaimTown(class CMapChange* pMapChange);
    void OnBuildBoat(class CMapChange* pMapChange);
    void OnEraseObject(class CMapChange* pMapChange);
    void OnDeadHero(class CMapChange* pMapChange);
    void OnRecruitHero(class CMapChange* pMapChange);
    void OnDeadPlayer(class CMapChange* pMapChange);
    void OnClaimGenerator(class CMapChange* pMapChange);
    void OnClaimGarrison(class CMapChange* pMapChange);
    void OnClaimShipYard(class CMapChange* pMapChange);
    void OnHideHero(class CMapChange* pMapChange);
    // View World opened without a spell marks nothing on its map.
    enum { VIEW_WORLD_NO_SPELL = 0 };
    void ViewWorld(i32 iWhatToDraw, TSkillMastery level);
    i32 InMapArea(i32 x, i32 y);
    u16* GetRouteArrayPtr(i32 x, i32 y, i32 z);

private:
    void DoEventShipyard(NewmapCell* cell, type_point point,
                         bool human_player);
    void DoEventPrison(class hero* current_hero, NewmapCell* cell,
                       type_point point, bool human_player);
    NewmapCell* end_move_hero(class hero* curr, NewmapCell* returnCell,
                              bool bIsRemoteMove, i32 iOrigX,
                              i32 iOrigY, bool standEnd,
                              i32* bFoughtBattle);

    void garrison_quick_view(i32 id, i32 x, i32 y);
    type_adventure_cursor get_garrison_cursor(NewmapCell* currCell);
    type_adventure_cursor get_normal_cursor(NewmapCell* currCell);
    NewmapCell* handle_stop_on_trigger(class hero* curr,
                                       NewmapCell* destCell,
                                       bool bIsRemoteMove,
                                       bool standEnd,
                                       i32* bFoughtBattle,
                                       i32 curMoveCost,
                                       i32 nextMoveMinCost);
    static i32 get_force_modifier(float strength_ratio);
    static i32 get_like_modifier(class hero* current_hero,
                                 enum TCreatureType creature);
};

inline i32 GetMapExtra(type_point point)
{
    return ::GetMapExtra(point.x, point.y, point.z);
}

extern advManager* gpAdvManager;
extern i32 gbThisNetGotAdventureControl;

// When entering a town, Close leaves the ambient music alone.
extern i32 bEnteringTown;

// Both positive levels keep terrain and cursor graphics loaded in Close.
enum EAdventureDisposeLevel {
    ADV_RELEASE_GRAPHICS = 0,
    ADV_KEEP_GRAPHICS = 1,
    ADV_KEEP_GRAPHICS_HIGH_MEMORY = 2
};
const i32 ADV_HIGH_MEMORY_THRESHOLD = 2900;
extern i32 gAdvDisposeLevel;

i32 MapExtraPosAndAdjacentsSet(i32 x, i32 y, i32 z, u8 bit);
void ComputeAdvNetControl();
i32 GetFlaggedObjectOwner(NewmapCell* thisCell);

extern i32 giHighMemBuffer;

// Set while Dimension Door or Scuttle Boat picks its target: the map
// view dims what the spell cannot reach.
extern bool gbShowSpellReach;

#endif
