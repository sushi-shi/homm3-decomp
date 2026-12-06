#ifndef HOMM3_ADVMGR_H
#define HOMM3_ADVMGR_H

#include "playercount.h"

#include "basemgr.h"
#include "herospec.h"
#include "kb.h"
#include "mapcell.h"
#include "primaryskill.h"
#include "secondaryskill.h"
#include "sskilltraits.h"
#include "struct.h"
#include "town.h"
#include "window.h"

class BlackBoxData;
class CNetMsgHandler;
class CChatEdit;
class resource;
class sample;
class ds_memsample;
class TreasureData;
struct ExtraInfoUnion;
struct type_creature_bank;
struct type_university;
class armyGroup;
class playerData;

struct type_creature_bank;
struct type_university;

enum GlobalInfoFlags {
    BuoyInfo = 0,
    CloverFieldInfo,
    FaerieRingInfo,
    FountainOfFortuneInfo,
    GardenOfRevelationInfo,
    TrainingGroundsInfo,
    LibraryInfo,
    DefenseTowerInfo,
    MercCampInfo,
    MagicSchoolInfo,
    WarSchoolInfo,
    PowerSchoolInfo,
    WitchHutInfo,
    FountainOfYouthInfo,
    HillFortInfo,
    MagicSpringInfo,
    MermaidInfo,
    RallyFlagInfo,
    TreeOfKnowledgeInfo,
    Shrine1Info,
    Shrine2Info,
    Shrine3Info,
    IdolOfFortuneInfo,
    TempleInfo,
    UniversityInfo,
    MagicWellInfo,
    OasisInfo,
    WateringHoleInfo,
    const_sacrifice_info,
    MaxInfoFlags = 32
};

enum WitchHutSkillEncoding {
    WitchHutNoSkillMask = 0x000fe000
};

// The three cartographer variants, indexed by NewmapCell::objectIndex.
// DispatchEvent's cartographer arm shows one map plane per value, matching
// the three-wide cartographerMask/cartographerFlags arrays.
enum ECartographerType {
    CARTOGRAPHER_WATER = 0,
    CARTOGRAPHER_LAND = 1,
    CARTOGRAPHER_UNDERGROUND = 2
};

#include "retailobjecttype.h"

// The refugee camp names the object it is standing on in both of its
// dialogs from this table.
extern const char* gTerrainNames[];
extern int giCurWatchPlayer;
extern int giDebugLevel;
// Paired with giDebugLevel by every non-local adventure command gate.
extern int giShowComputerRoute;
// Written at startup by InitializeExtraInfoText (28 rows of
// xtrainfo.txt), so the ELEMENT is not const.
extern const char* gExtraInfoText[];
extern const char* gBorderGuardColors[];
// Both written at startup by InitializeCreatureGeneratorNames (80 rows of
// crgen1.txt and 2 of crgen4.txt), so the ELEMENT is not const.
extern const char* gCreatureGenerator1Names[];
extern const char* gCreatureGenerator4Names[];
// InitializeMineNames copies the eight lines of minename.txt here. The mine
// help-text helper indexes 0..6 by mine type and uses row 7 for an abandoned
// mine, independently fixing both the extent and the table's consumer role.
extern const char* gMineDescriptions[8];

extern int gMineCharacteristics[NUM_RESOURCES];
extern const char* gMineEventText[];
// ShowRoute adds 2 to the result, clearing the two non-directional
// frames. The orientation is fixed by the matrix itself - the
// straight-through diagonal runs 8,9,..,15, i.e. 8+dir.
extern signed char gbArrow[8][8];

// advManager::advCommand's domain. The member itself stays `int` - this
// enum exists so the dispatch labels and the one `advCommand !=
// WALK_ROUTE` compare are named rather than magic.
enum EAdvCommand {
    ADV_COMMAND_NONE = -1,
    // Retargets the current hero's path at lastMapHover, then FALLS
    // THROUGH into WALK_ROUTE.
    ADV_COMMAND_MOVE_HERO = 1,
    ADV_COMMAND_VIEW_HERO = 2,
    ADV_COMMAND_VIEW_TOWN = 3,
    ADV_COMMAND_SELECT_HERO = 4,
    ADV_COMMAND_SELECT_TOWN = 5,
    // The hero is standing on the town it obscures; the arm views that
    // town through type_obscuring_object::get_obscured_town.
    ADV_COMMAND_VIEW_OBSCURED_TOWN = 6,
    ADV_COMMAND_WALK_ROUTE = 7,
    ADV_COMMAND_SHIPYARD = 8
};

// Shared adventure state.
extern ds_memsample* hWalkSample;
extern sample* newWalkSample;
extern unsigned char g_unnamed6968e8;
extern int gbHitEvent;
extern int gbLowMemory;

extern int giOverviewReturnAction;
extern int giOverviewReturnActionExtra;

extern bool gbFollowPlayerMode;
extern int gbBlackoutPlayer;
extern bool gbGoSolo;

extern int giSoloPos;

extern int gbLastCheaterState;
extern int gbLastDebugState;

extern unsigned long giForceSwitchMusic;

// InitMainClasses allocates it LAST, immediately after gpSearchArray,
// and Complete InitMainClasses calls philAI::philAI and stores the
// result; Main calls philAI::DoAI.
class philAI;
extern philAI* gpPhilAI;

// Every CheckEndGame caller that then keeps touching the adventure UI reads
// it right afterwards; advManager::Main tests it twice - once on entry and
// once after the dispatch - and turns a set latch into the executive's
// terminate-loop message.
extern int gbGameOver;

// giOverviewReturnAction's domain. This enum exists so the compare is named rather than
// magic.
enum EOverviewExit {
    OVERVIEW_EXIT_TOWN = 2
};

extern float giViewWorldScaleFloat;

// The four square map dimensions MAP_WIDTH/MAP_HEIGHT take, named so
// UpdateRadar's three `switch (MAP_HEIGHT)` bodies case on a domain rather
// than on literals.
enum EMapDimension {
    MAP_DIMENSION_SMALL = 36,
    MAP_DIMENSION_MEDIUM = 72,
    MAP_DIMENSION_LARGE = 108,
    MAP_DIMENSION_EXTRA_LARGE = 144
};

// The only three values UpdateRadar tests giViewWorldScaleFloat against. A
// float domain cannot be an enum, so this is the only naming that clears the
// unnamed-domain-compare floor at zero cost.
#define VIEW_WORLD_TILE_SCALE_FULL 16.0f
#define VIEW_WORLD_TILE_SCALE_MID 11.84f
#define VIEW_WORLD_TILE_SCALE_FAR 7.68f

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
    max_environment_sounds = 70
};

struct soundNode {
public:
    e_looping_sound_id soundId;
    int priority;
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
    ADV_SCROLL_NORTH = 32,
    ADV_SCROLL_NORTHEAST = 33,
    ADV_SCROLL_EAST = 34,
    ADV_SCROLL_SOUTHEAST = 35,
    ADV_SCROLL_SOUTH = 36,
    ADV_SCROLL_SOUTHWEST = 37,
    ADV_SCROLL_WEST = 38,
    ADV_SCROLL_NORTHWEST = 39,
    ADV_HIGHLIGHTED_POINTER = 40,
    ADV_DIMENSION_DOOR_POINTER = 41,
    ADV_SKUTTLE_BOAT_POINTER = 42
};

// GetMapExtra's ninth bit records a monster occupying the map square.
enum EMapExtraFlag {
    MAP_EXTRA_MONSTER = 0x100
};

class textEntryWidget;

class NewfullMap;
class NewmapCell;
class CSprite;
class textWidget;

extern unsigned char g_cloudType[256];

// GetCloudLookup tests this byte against the low byte of every GetMapExtra
// result.
extern unsigned char giCurWatchPlayerBit;

extern int gbDrawingPuzzle;

// CompleteDraw forces the source origin to (0, 0) while this is set, and
// DrawShroud uses it to bypass normal fog bounds and visibility tests.
extern int gbAllBlack;

extern int bSpecialHideCursor;

extern bool ColorCyclingEnabled;
extern bool gbInReplay;

// Six of these records are filled by ScanForHeroOrBoat.
struct TDrawParts {
public:
    bool IsValid;
    int X;
    int Y;
    int id;

    TDrawParts() : IsValid(false) {}
};

class TAdventureMapWindow : public heroWindow {
public:
    enum EWidgetIDs {
        MAP_ID = 0,
        RADAR_ID = 1,
        SELECTION_WINDOW_ID = 2,
        KINGDOM_OVERVIEW_ID = 3,
        ELEVATION_TOGGLE_ID = 4,
        QUEST_LOG_ID = 5,
        SLEEP_ID = 6,
        MOVE_ID = 7,
        CAST_SPELL_ID = 8,
        ADVENTURE_OPTIONS_ID = 9,
        SYSTEM_OPTIONS_ID = 10,
        NEXT_HERO_ID = 11,
        END_TURN_ID = 12,
        HERO_UP_ID = 13,
        HERO_DOWN_ID = 14,
        HERO_0_ID = 15,
        HERO_1_ID = 16,
        HERO_2_ID = 17,
        HERO_3_ID = 18,
        HERO_4_ID = 19,
        HERO_MOVEMENT_0_ID = 20,
        HERO_MOVEMENT_1_ID = 21,
        HERO_MOVEMENT_2_ID = 22,
        HERO_MOVEMENT_3_ID = 23,
        HERO_MOVEMENT_4_ID = 24,
        HERO_MANA_0_ID = 25,
        HERO_MANA_1_ID = 26,
        HERO_MANA_2_ID = 27,
        HERO_MANA_3_ID = 28,
        HERO_MANA_4_ID = 29,
        TOWN_UP_ID = 30,
        TOWN_DOWN_ID = 31,
        TOWN_0_ID = 32,
        TOWN_1_ID = 33,
        TOWN_2_ID = 34,
        TOWN_3_ID = 35,
        TOWN_4_ID = 36,
        CHAT_TEXT_ID = 37,
        CHAT_EDIT_ID = 38,
        // Three dispatchers agree on the block - so 39..43 answer for the
        // same five hero slots as the portrait buttons. ProcessHover
        // leaves them at the default rollover text, which is why the row
        // is the highlight strip rather than a second set of buttons.
        HERO_LOCATOR_0_ID = 39,
        HERO_LOCATOR_1_ID = 40,
        HERO_LOCATOR_2_ID = 41,
        HERO_LOCATOR_3_ID = 42,
        HERO_LOCATOR_4_ID = 43,
        NUM_HERO_BUTTONS = 5,
        NUM_TOWN_BUTTONS = 5
    };
    enum EOtherWidgetIDs {
        ROLLOVER_ID = 200
    };
    const widget* RadarWidget;
    const widget* MapWidget;
    textWidget* ChatTextWidget;  // CompleteDraw's chat update target
    CChatEdit* chatEdit;
    class TResourceDisplay* ResourceDisplay;

    class bitmapBackedTextWidget* RolloverWidget;
    int topHero;
    int topTown;

private:
    bool animate_in_background;

public:
    // Five entries each is fixed at both ends - the loops bound on 5 and
    // 0x70 + 2*5*4 lands exactly on bottomView.
    class bitmapBorder* m_heroPortraits[5];
    class bitmapBorder* m_heroLocators[5];

private:
    class type_bottom_view_window* bottom_view;

public:
    void* m_immersion;
    TAdventureMapWindow();
    ~TAdventureMapWindow();
    virtual int Open(int zOrder, bool update);
    virtual void Close(bool update);
    virtual void onSleepChange(bool on);
    bool ProcessRightSelect(const message* msg);
    bool ProcessHover(int hx, int hy);
    void DoHeroKnob(bool up);
    void DoTownKnob(bool up);
    void UpdateHeroLocators(int top, bool drawWin, bool update);
    void UpdateTownLocators(int top, bool drawWin, bool update);
    void UpdateHeroLocator(int which, bool drawWinSect, bool update);
    void UpdateTownLocator(int which, bool drawWinSect, bool update);
    void HighlightLocators(bool update);
    void UpdateSpellButton(const class hero* this_hero);
    void UpdateSleepButton(const class hero* thisHero);
    void UpdateQuestLogButton(bool update);
    bool SetElevationToggleImage(int level);
    void SetSleepImage(int image);
    void animate_bottom_view(bool in_background);
    void ClearBottomView();
    void draw_bottom_view(bool update);
    inline void set_background_animation(bool enable);
    void set_bottom_view(class type_bottom_view_window* new_view);
    void UpdateResourceDisplay(bool draw, bool update);
    static void SetAdvWinButtonPalette(int id, int player);
    void DrawChatText(bool update);
    void UpdateButtons(bool draw, bool update);

private:
    int convertID2HelpID(int id) const;
};

// The adventure map's visible area on the 800x600 screen: inside the
// 8-pixel frame of the 608x544 view (advManager::ADVENTURE_SCREEN_*).
// QuickInfo keeps its popup inside it and the view-world drawing clips
// to it.
enum EAdventureViewBounds {
    ADVENTURE_VIEW_LEFT = 8,
    ADVENTURE_VIEW_TOP = 8,
    ADVENTURE_VIEW_RIGHT = 600,
    ADVENTURE_VIEW_BOTTOM = 552
};

// Derives baseManager (0x38 bytes): executive::CallManager compares it
// against executive::currentManager and writes baseManager::status as
// its suspend/resume mode.
class advManager : public baseManager {
public:
    // The clip rectangle of the adventure map view.
    static const SLimitData mapLimits;

    enum EBottomViewType {
        BVTYPE_NONE = 0,
        BVTYPE_NEW_TURN,
        BVTYPE_KINGDOM,
        BVTYPE_HERO,
        BVTYPE_TOWN,
        BVTYPE_ENEMY_TURN,
        BVTYPE_RESOURCE_MESSAGE,
        BVTYPE_MESSAGE,
        BVTYPE_HOLD
    };
    enum ECursorDrawCell {
        CURSOR_DEST_Y0 = 7,
        CURSOR_DEST_Y1 = 8,
        CURSOR_DEST_X0 = 8,
        CURSOR_DEST_X1 = 9,
        CURSOR_DEST_X2 = 10
    };
    enum EObjectDrawLayer {
        OBJECT_DRAW_LAYER_HERO_FRONT = 1,
        OBJECT_DRAW_LAYER_HERO_BACK = 2,
        OBJECT_DRAW_LAYER_LAST = 6
    };
    enum ECompleteDrawExtent {
        COMPLETE_DRAW_LAST_X = 19,
        COMPLETE_DRAW_LAST_Y = 17
    };
    // The view-relative tile the acting hero is always parked on. The
    // adventure view shows 19 by 17 tiles (608 by 544 pixels); the draw
    // loops run -1..COMPLETE_DRAW_LAST_X/Y, one margin cell on each side.
    // Every recentring path derives radarOrigin as
    // `mapX - 9 / mapY - 8` (ProcessRadarSelect and the kingdom-overview
    // arm of ProcessDeSelect both spell it out), so this pair is that
    // offset read back: ProcessMapSelect compares lastHoverX/lastHoverY
    // against it to recognise a click on the hero's own square,
    // type_cell_adjuster::get_trigger_cell its view cell, and get_map_center
    // adds it to the radar origin.
    enum EHeroViewTile {
        HERO_VIEW_TILE_X = 9,
        HERO_VIEW_TILE_Y = 8
    };
    enum EHoverBounds {
        HOVER_SCREEN_WIDTH = 800,
        HOVER_SCREEN_HEIGHT = 600,
        HOVER_SCROLL_MARGIN = 16,
        HOVER_SCROLL_RIGHT = 784,
        HOVER_SCROLL_BOTTOM = 584,
        HOVER_SCROLL_POINTER_FIRST = 32,
        HOVER_SCROLL_POINTER_LAST = 39
    };
    enum ECloudDrawFrame {
        CLOUD_DRAW_FRAME_1 = 1,
        CLOUD_DRAW_FRAME_3 = 3,
        CLOUD_DRAW_FRAME_4 = 4,
        CLOUD_DRAW_FRAME_5 = 5,
        CLOUD_DRAW_FLIPPED_OFFSET = 100
    };
    enum EAdventureScreenUpdate {
        ADVENTURE_SCREEN_X = 0,
        ADVENTURE_SCREEN_Y = 8,
        ADVENTURE_SCREEN_WIDTH = 608,
        ADVENTURE_SCREEN_HEIGHT = 544,
        // Milliseconds between two adventure animation frames: the timer
        // is set to `GameTime::Get() + 180` and advanced by
        // `max(180, elapsed)`, so it is the least step, not a ceiling.
        ADVENTURE_ANIMATION_INTERVAL = 180
    };
    enum EAdventureHelpIds {
        ADV_HELP_ID_FIRST = 2000,
        ADV_HELP_ID_LAST = 2200
    };
    enum EAdventureSoundExtent {
        ADVENTURE_ACTIVE_SOUND_COUNT = 4,
        ADVENTURE_XLARGE_MAP_WIDTH = 144
    };
    // Open's load-bar pacing: the two mid-batch IncProgressBar ticks fire
    // at the halfway index of the cached-graphics and cursor-icon loops.
    enum EAdventureOpenProgress {
        CACHED_GRAPHIC_TICK = 19,
        CURSOR_ICON_TICK = 9
    };
    CNetMsgHandler* pNetMsgHandler;
    bool DebugShowFPS;
    bool DebugViewAll;  // bypasses hover ownership checks
    int advCommand;  // set by map-hover actions
    TAdventureMapWindow* advWindow;  // (the button-status target)
    unsigned short* pRouteArray;  // (GetRouteArrayPtr)
    int bShowRoute;  // gates both arrow draw passes
    int seedingValid;
    int fullySeeded;
    // A dword read as the index into soundmgr's 9-entry terrain ->
    // music-id table, so it carries the current terrain.
    int lastTerrain;
    NewfullMap* map;
    CSprite* groundTileset[kNumTerrainTypes];
    CSprite* riverTileset[kNumRiverTypes];
    CSprite* roadTileset[kNumRoadTypes];
    CSprite* borderTileset;
    CSprite* arrowTileset;
    CSprite* gemIcons[4];
    CSprite* starTileset;
    CSprite* radarIcons;
    CSprite* cloudIcons;
    std::vector<resource*> CachedGraphics;
    // Appends one preloaded graphic. Two direct push_back temporaries
    // interfere and take separate slots.
    void cacheGraphic(resource* graphic) { CachedGraphics.push_back(graphic); }

    advManager();
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);
    void UpdateScreen(int bAllowIntermediateMouse, int bForceDraw);
    BlackBoxData* get_black_box(const ExtraInfoUnion* cell) const;
    TreasureData* get_treasure_data(NewmapCell* cell) const;
    void RedrawAdvScreen(bool bUpdate, bool bForceSaveBorder);
    NewmapCell* DoAdvCommand(type_point& trigger_point);
    // DoAdvCommand's route walker hands the trigger cell straight to this
    // dispatcher.
    void DoEvent(NewmapCell* eventCell, type_point point);
    void DoAIEvent(NewmapCell* cell, class hero* current_hero,
                   type_point point);
    void DeactivateCurrTown(bool waitingPlayer);
    void DemobilizeCurrHero(bool waitingPlayer, bool draw_changes);
    void DeactivateCurrHero(bool waitingPlayer);
    void HeroSwap(class hero* leftHero, class hero* rightHero);
    void GeneratorEvent(class hero* who, NewmapCell* eventCell,
                        type_point point);
    void TownEvent(NewmapCell* cell, type_point point,
                   bool human_player);
    // The mine caller uses the army's typed creature view, preserving the
    // argument order without an int facade or an enum-conversion helper in
    // its call.
    int CombatMonsterEvent(class hero* who, TCreatureType monType,
                           int* numMons, NewmapCell* eventCell,
                           type_point point, enum TCreatureType monType2,
                           int numMons2, int numGroups2,
                           enum TCreatureType monType3, int numMons3,
                           int numGroups3);
    void DoWhirlpool(class hero* who);
    bool DoSystemOptions();
    void HeroLoses(class hero* who, int vanish_sound);
    void InsertSound(int x, int y, int z, int soundPriority, int soundsType);
    void EraseAndFizzle(NewmapCell* eventCell, type_point point,
                        int fizzleSound);
    int ProcessSelect(const message& msg, type_point& trigger_point,
                      NewmapCell*& peventCell);
    int ProcessDeSelect(const message& msg, bool& exitFlag,
                        type_point& trigger_point, NewmapCell*& peventCell);
    int ProcessKeyPress(const message& msg, bool& exitFlag,
                        type_point& trigger_point, NewmapCell*& peventCell);
    void ProcessRadarSelect(const message* msg);
    void ProcessMapSelect(const message& msg, type_point& trigger_point,
                          NewmapCell*& peventCell);
    void EraseObj(NewmapCell* thisCell, type_point point,
                  bool record);
    void OverrideBottomView(EBottomViewType view, int time);
    void HideRoute(int bUpdateScreen, int bRemoveTarget, int bChangeButton);
    void Reseed(int targetX, int targetY);
    void CheckDimNextHeroBut();
    // DoEventAnchor passes a local it never reads back.
    void CheckAdjacentMon(int* bFoughtBattle);
    void SetInitialMapOrigin();
    int DoCombat(type_point point, class hero* leftHero,
                 armyGroup* leftArmyGroup, long iRightPlayer,
                 class town* rightTown, class hero* rightHero,
                 armyGroup* rightArmyGroup, int iSeed,
                 bool bFinishHeroes,
                 bool alternate_layout);
    // The wandering-monster attack sprite, avwattak.def, loaded once by
    // open. While a hero walks into a monster, DoEventWanderingMonster sets
    // the three monAttack fields below and DrawAdvObj (with its shadow)
    // draws that monster from this sprite, facing the hero.
    CSprite* monAttackSprites;
    // The five-argument UpdateRadar overload forwards this packed point
    // by value as the origin argument of the six-argument overload.
    type_point map_origin;
    type_point last_map_hover;
    int lastHoverX;
    int lastHoverY;
    int scrollX;
    int scrollY;
    // The constructor zeros both animation counters. The second drives the
    // frame-selection modulo.
    int animFrame;
    int animCtr;
    // UpdateScreen skips both the frame increment and timer catch-up while
    // this byte is set.
    bool animCtrPaused;
    int flagFrame;
    CSprite* cursorIcons[18];  // indexed by hero class
    CSprite* boatIcons[3];  // indexed by boat type
    CSprite* boatFrothIcons[3];  // indexed by boat type
    CSprite* flagIcons[kNumPlayers];  // indexed by player owner
    CSprite* boatFlagIcons[3][kNumPlayers];  // [boat type][player owner]
    bool cursorVisible;  // gates map cursor overlays
    int cursorType;
    // Cursor animation run.
    int cursorDirection;
    int cursorBaseFrame;
    int cursorSequence;
    int cursorFrameCount;
    int cursorTurning;
    int cursorDrawn;  // cleared at the start of CompleteDraw
    bool bCurHeroMobile;
    int iShowMode;
    int gbForceCompleteDraw;
    // The monster turned to face an attacking hero: the object to redraw,
    // its sequence in monAttackSprites, and whether the hero stands to its
    // left. Index and sequence are -1 when no monster is being attacked.
    int monAttackObjIndex;
    int monAttackSpriteIndex;
    int monAttackFlip;
    int touchedSounds;
    soundNode soundArray[4];
    sample* loopedSample[max_environment_sounds];
    // horse00..horse10.wav, the hero walking sound per ground set, loaded
    // by GetCursorSampleSet.
    sample* cursorSamples[11];
    int bHeroLogoShowing;
    bool bHeroMoving;
    // UpdBottomViewEnemyTurn compares this against 5 before rebuilding the
    // view, then stores 5 before installing the new window.

    EBottomViewType CurrentBottomView;

private:
    EBottomViewType BottomViewOverride;

    unsigned long BottomViewOverrideEndTime;
    int BottomViewResource;
    int BottomViewResourceQty;
    std::string BottomViewText;

public:
    int DoNetCombat(class CNetMsg* netMsg);
    void SendHeroTownData(type_point point, hero* leftHero,
                          armyGroup* leftArmyGroup, long right_player,
                          town* rightTown, hero* rightHero,
                          armyGroup* rightArmyGroup, int iSeed,
                          int toWhoNetPos, int iWinner,
                          bool bRetreatWin,
                          bool bCombatSurrender);
    void BVResMsg(const char* cMsg, int iResType, int iResQty);
    void BVMessage(const char* cMsg);

private:
    bool UpdBottomViewHero(bool force_update);
    bool UpdBottomViewTown(bool force_update);
    bool UpdBottomViewKingdom(bool force_update);
    bool UpdBottomViewEnemyTurn(bool force_update);
    bool UpdBottomViewNewTurn(bool force_update);
    bool UpdBottomViewResMsg(bool force_update);
    bool UpdBottomViewMessage(bool force_update);
    void DoEventAnchor(class hero* current_hero, bool human_player);
    void DoEventArena(class hero* current_hero, NewmapCell* cell,
                      bool human_player);
    void DoEventArtifact(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player);
    void DoArtifactSkillRequirement(class hero* current_hero,
                                    NewmapCell* cell, type_point point,
                                    TSecondarySkill skill, const char* dialog_text,
                                    bool human_player);
    void DoEventFreeArtifact(class hero* current_hero, NewmapCell* cell,
                             type_point point, bool human_player);
    void FightForArtifact(class hero* current_hero, NewmapCell* cell,
                          type_point point, bool human_player);
    void DoCustomArtifact(class hero* current_hero, NewmapCell* cell,
                          type_point point, bool human_player);
    void GiveArtifact(class hero* current_hero, type_point point,
                      bool human_player);
    void PayForArtifact(class hero* current_hero, NewmapCell* cell,
                        type_point point, const char* dialog_text,
                        short gold_cost, short resource_cost,
                        bool human_player);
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
    void doEventBorderGate(type_point point, NewmapCell* cell,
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
    int CreatureBankEvent(class hero* who, NewmapCell* cell,
                          char* cText, type_point point,
                          bool human_player);
    void DoEventCreatureBank(class hero* current_hero, NewmapCell* cell,
                             type_point point, bool human_player);
    // The creature dwelling.
    void DoEventCreatureGenerator(class hero* current_hero, NewmapCell* cell,
                                  type_point point, bool human_player);
    void DoEventDefenseTower(class hero* current_hero, NewmapCell* cell,
                             bool human_player);
    void do_event_dragon_city(class hero* current_hero, NewmapCell* cell,
                              type_point point, bool human_player);
    void DoEventFaerieRing(class hero* current_hero, NewmapCell* cell,
                           bool human_player);
    void DoEventFlotsam(class hero* current_hero, NewmapCell* cell,
                        type_point point, bool human_player);
    void DoEventFountain(class hero* current_hero, ExtraInfoUnion* cell,
                         bool human_player);
    void DoEventFountainOfYouth(class hero* current_hero, NewmapCell* cell,
                                bool human_player);
    void DoEventGarden(class hero* current_hero, NewmapCell* cell,
                       bool human_player);
    void DoEventIdol(class hero* current_hero, NewmapCell* cell,
                     bool human_player);
    // The two objects that pay a resource out of the cell's own packed
    // record. Both take ExtraInfoUnion for the same reason the war school
    // and the two mills do.
    void DoEventLeanTo(class hero* current_hero, ExtraInfoUnion* cell,
                       bool human_player);
    void DoEventLibrary(class hero* current_hero, NewmapCell* cell,
                        bool human_player);
    void DoEventLighthouse(NewmapCell* cell, bool human_player);
    // The School of Magic.
    void DoEventMagicSchool(class hero* current_hero, NewmapCell* cell,
                            type_point point, bool human_player);
    // The two mana refills. Both take the union pointer for the same
    // reason as the mills.
    void DoEventMagicSpring(class hero* current_hero, ExtraInfoUnion* cell,
                            bool human_player);
    void DoEventMagicWell(class hero* current_hero, ExtraInfoUnion* cell,
                          bool human_player);
    void DoEventMercenaryCamp(class hero* current_hero, NewmapCell* cell,
                              bool human_player);
    void DoEventMermaid(class hero* current_hero, NewmapCell* cell,
                        bool human_player);
    void DoEventMine(NewmapCell* cell, class hero* current_hero,
                     type_point point, bool human);
    void DoEventMysticalGarden(class hero* current_hero, ExtraInfoUnion* cell,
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
                         type_point point, bool human_player);
    void DoCustomResource(NewmapCell* cell, class hero* current_hero,
                          type_point point, bool human_player);
    void DoEventScholar(class hero* current_hero, NewmapCell* cell,
                        type_point point, bool human_player);
    void DoEventSeaChest(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player);
    void DoEventSkeleton(class hero* current_hero, ExtraInfoUnion* cell,
                         bool human_player);
    // The shipwreck survivor.
    void DoEventSurvivor(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player);
    // The three shrine tiers share one handler.
    void DoEventShrine(class hero* current_hero, NewmapCell* cell,
                       const char* prompt, GlobalInfoFlags type,
                       bool human_player);
    void DoEventSiren(class hero* current_hero, NewmapCell* cell,
                      bool human_player);
    void DoEventSpellScroll(class hero* current_hero, NewmapCell* cell,
                            type_point point, bool human_player);
    // The spell scroll and the customised-cell handler it delegates to.
    void DoCustomSpellScroll(class hero* current_hero, NewmapCell* cell,
                             type_point point, bool human_player);
    void DoEventStables(class hero* current_hero, NewmapCell* cell,
                        bool human_player);
    void DoEventTemple(class hero* current_hero, NewmapCell* cell,
                       bool human_player);
    void DoEventTrainingGrounds(class hero* current_hero, NewmapCell* cell,
                                bool human_player);
    // The treasure chest and the payout dialog it hands its two amounts
    // to.
    void DoTreasureDialog(class hero* current_hero, int amount,
                          bool human_player);
    void DoEventTreasure(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player);
    void DoEventTreeOfKnowledge(class hero* current_hero,
                                ExtraInfoUnion* cell, bool human_player);
    void do_event_undead_lair(class hero* current_hero, NewmapCell* cell,
                              const char* question_text,
                              const char* empty_text,
                              const char* reward_text,
                              unsigned long visited_flag,
                              type_point point);
    void DoEventWagon(class hero* current_hero, ExtraInfoUnion* cell,
                      bool human_player);
    void DoEventWanderingMonster(NewmapCell* cell, class hero* current_hero,
                                 type_point point, bool human_player);
    void DoWanderingMonsterResult(NewmapCell* cell, class hero* current_hero,
                                  type_point point, bool human_player);
    void DoEventWarSchool(class hero* current_hero, ExtraInfoUnion* cell,
                          bool human_player);
    void do_event_warrior_tomb(class hero* current_hero, ExtraInfoUnion* cell,
                               bool human_player);
    void do_event_water_wheel(class hero* current_hero, ExtraInfoUnion* cell,
                              bool human_player);
    void do_event_watering_hole(class hero* current_hero, NewmapCell* cell,
                                bool human_player);
    void do_event_whirlpool(class hero* current_hero, NewmapCell* cell,
                            bool human_player);
    void do_event_windmill(class hero* current_hero, ExtraInfoUnion* cell,
                           bool human_player);
    void do_event_witch_hut(class hero* current_hero, ExtraInfoUnion* cell,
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
                             int* iFromWho, type_point& point,
                             hero** leftHero,
                             armyGroup** leftArmyGroup,
                             int* right_player, town** rightTown,
                             hero** rightHero,
                             armyGroup** rightArmyGroup, int* iSeed,
                             signed char* iWinner,
                             bool* bRetreatWin,
                             bool* bCombatSurrender);

    type_point get_map_center() const
    {
        return type_point(map_origin.x + HERO_VIEW_TILE_X,
                          map_origin.y + HERO_VIEW_TILE_Y,
                          map_origin.z);
    }
    void DrawCell(int, int, int, int, int, int, bool);
    void DrawGround(int srcX, int srcY, int z, int destX, int destY);
    void DrawUnderlay(int srcX, int srcY, int z, int destX, int destY);
    void DrawRoad(int srcX, int srcY, int z, int destX, int destY);
    void DrawRiver(int srcX, int srcY, int z, int destX, int destY);
    void DrawAdvObjShadow(int srcX, int srcY, int z, int destX, int destY);
    void DrawAdvObj(int srcX, int srcY, int z, int destX, int destY);
    void DrawArrow(int srcX, int srcY, int z, int destX, int destY);
    void DrawArrowShadow(int srcX, int srcY, int z, int destX, int destY);
    void DrawShroud(int srcX, int srcY, int z, int destX, int destY);
    void VWDrawGround(int srcX, int srcY, int z, int destX, int destY);
    void VWDrawUnderlay(int srcX, int srcY, int z, int destX, int destY);
    void VWDrawRoad(int srcX, int srcY, int z, int destX, int destY);
    void VWDrawRiver(int srcX, int srcY, int z, int destX, int destY);
    void VWDrawAdvObjShadow(int srcX, int srcY, int z, int destX,
                            int destY);
    void VWDrawAdvObj(int srcX, int srcY, int z, int destX, int destY);
    void VWDrawShroud(int srcX, int srcY, int z, int destX, int destY);
    void VWDrawSymbols(int srcX, int srcY, int z, int destX, int destY);
    bool ScanForHeroOrBoat(int srcX, int srcY, int z, unsigned short type,
                           TDrawParts (&parts)[6]);
    bool CheckAdvObjCellRow(int, int, int, int, int, int);
    void CompleteDraw(int start_x, int start_y, int z,
                      bool bForceDraw,
                      bool bUpdateBottomView);
    void CompleteDraw(bool bForceDraw);
    void TurnTo(int newDirection);
    void MoveOrigin(int, int);
    void StartCursor(int direction);
    void StopCursor(bool standEnd);
    void DrawCursor(int CellX, int CellY);
    void DrawCursorShadow(int CellX, int CellY);
    void DrawCursorAlpha();
    void DrawHeroPart(int part, TDrawParts& heroParts, int baseX, int baseY,
                      int tilex, int tiley, int tilew, int tileh);
    void DrawHeroPartShadow(int part, TDrawParts& heroParts, int baseX,
                            int baseY, int tilex, int tiley, int tilew,
                            int tileh);
    void DrawBoatPart(int part, TDrawParts& boatParts, int baseX, int baseY,
                      int tilex, int tiley, int tilew, int tileh);
    void DrawBoatPartShadow(int part, TDrawParts& boatParts, int baseX,
                            int baseY, int tilex, int tiley, int tilew,
                            int tileh);
    void VWDrawHeroPart(int part, TDrawParts& heroParts, int baseX,
                        int baseY, int tilex, int tiley, int tilew,
                        int tileh);
    void VWDrawHeroPartShadow(int part, TDrawParts& heroParts, int baseX,
                              int baseY, int tilex, int tiley, int tilew,
                              int tileh);
    void VWDrawBoatPart(int part, TDrawParts& boatParts, int baseX,
                        int baseY, int tilex, int tiley, int tilew,
                        int tileh);
    void VWDrawBoatPartShadow(int part, TDrawParts& boatParts, int baseX,
                              int baseY, int tilex, int tiley, int tilew,
                              int tileh);
    void DrawAdventureMapGems();
    int MoreTreesNear(type_point point);
    void PuzzleDraw(int startX, int startY, int z, int ultX, int ultY);
    void ViewPuzzle();
    void UpdateRadar(type_point origin, bool updateFlag,
                     bool bPartialUpdate, bool view_mines,
                     bool view_heros, bool view_towns);
    void UpdateRadar(bool updateFlag, bool bPartialUpdate, bool view_mines,
                     bool view_heroes, bool view_towns);
    void QuickInfo(int cellX, int cellY, int z);
    void HeroQuickView(int heroId, int x, int y,
                       bool display_drop_shadow);
    void TownQuickView(int townId, int x, int y,
                       bool display_drop_shadow);
    void MonsterQuickView(const NewmapCell* cell, int cellx, int celly);
    void SetTownContext(int townId, bool waitingPlayer,
                        bool update);
    void MobilizeCurrHero(int bInMove, bool waitingPlayer,
                          bool draw_changes);
    void SetHeroContext(int heroId, int bInMove,
                        bool waitingPlayer,
                        bool draw_changes);
    void DrawRolloverText(char* text);
    void SetRolloverText(NewmapCell* testCell, int rx, int ry);
    void EventSound(NewmapCell* cell);
    void EventSound(int eventID, int extraInfo);
    void EventWindow(int, int, const char*, int, int, int, int, int);
    short RecruitEvent(hero* who, TCreatureType creature, short available);
    NewmapCell* GetCell(int x, int y, int z);
    NewmapCell* GetCell(type_point point);
    void CastSpell(SpellID whichSpell);
    void SummonBoat(TSkillMastery level);
    void SkuttleBoat(TSkillMastery level);
    void DimensionDoor(TSkillMastery level);
    void Identify(TSkillMastery level);
    void Flight(TSkillMastery level);
    void Disguise(TSkillMastery level);
    void WaterWalk(TSkillMastery level);
    void TownGate(TSkillMastery level);
    void TeleportTo(hero* who, type_point destination, const char* sample_name,
                    bool bIsRemoteMove, bool draw_changes,
                    bool is_replay);
    void DoAdventureOptions();

    void GetCursorSampleSet(int walkSpeed);
    void SetEnvironmentOrigin(type_point point, int reset);
    // HeroView calls this on the dismiss path.
    void FizzleCenter(int whichSound);
    int ProcessWaitingHover(int mouseX, int mouseY);
    int ProcessHover(int mouseX, int mouseY);
    void ProcessMapSelect2(const message& msg, type_point& trigger_point, NewmapCell*& peventCell);
    int ProcessSearch(int x, int y, int z);
    void UpdBottomView(bool force_update, bool bDrawWindow,
                       bool bUpdate);
    void ShowRoute(int bUpdateScreen, int bReseed, int bChangeButton);
    void SeedTo(type_point target);
    void CheckDimHero();
    void ForceNewHover();
    void ScreenScroll(int iDir, int bChangeMouse);
    void CheckScreenScroll();
    bool FindAdjacentMonster(type_point point, type_point& result,
                             type_point excluded);
    void LoadRemote(bool makeOrig);
    void StartLocalPlayerTurn();
    int AutoResolveCombat(type_point point, class hero* leftHero,
                          armyGroup* leftArmyGroup, class town* rightTown,
                          class hero* rightHero, armyGroup* rightArmyGroup,
                          int x, int y);
    int GetCloudLookup(int srcX, int srcY, int z);
    void CheckCastSpell();
    void TrimLoopingSounds(int iMaxSoundsAllowed);
    e_looping_sound_id GetSoundId(int x, int y, int z);
    void CheckLoadSample(e_looping_sound_id id_num);
    void DisableButtons();
    void EnableButtons();
    int MouseInScrollZone();
    void VWCompleteDraw(int startX, int startY, int z, int drawwidth,
                        int drawheight);
    unsigned short GetRouteArray(int x, int y, int z);

private:
    void ClearBottomView();

    // human_player is spelled bool: the body forwards it dword-wide to a
    // dozen bool-parameter handlers.
    void DispatchEvent(class hero* current_hero, NewmapCell* cell,
                       type_point point, bool human_player);
    // Three callees of the monolith pair; events.cpp records how each
    // was located.
    void do_event_hero(class hero* current_hero, NewmapCell* cell,
                       type_point point, bool human_player);
    void do_event_lith_one_way(class hero* current_hero, NewmapCell* cell,
                               bool human_player);
    void do_event_lith_two_way(class hero* current_hero, NewmapCell* cell,
                               bool human_player);

public:
    void ProcessMapChangeNew(class CMapChange* change);

    void animate_move(class hero* curr, int direction, int xInc, int yInc);
    int ValidMove(const class hero* currHero, int direction, int bWithEvent,
                  bool normal_move_only);
    int ValidMoveWithEvent(class hero* thisHero, int direction);
    NewmapCell* MoveHero(int direction, bool standEnd,
                         type_point& trigger_point, int* bNoMove,
                         bool bComputerMove, int* bFoughtBattle,
                         bool bIsRemoteMove);
    type_point get_mouse_map_point() const;
    int GetMoveShowIt(class hero* currHero, int direction);
    void OnMoveHero(class CMapChange* change);
    void OnTeleportHero(class CMapChange* change);
    void OnClaimMine(class CMapChange* change);
    void OnClaimTown(class CMapChange* change);
    void OnBuildBoat(class CMapChange* change);
    void OnEraseObject(class CMapChange* change);
    void OnDeadHero(class CMapChange* change);
    void OnRecruitHero(class CMapChange* change);
    void OnDeadPlayer(class CMapChange* change);
    void OnClaimGenerator(class CMapChange* change);
    void OnClaimGarrison(class CMapChange* change);
    void OnClaimShipYard(class CMapChange* change);
    void OnHideHero(class CMapChange* change);
    void ViewWorld(int iWhatToDraw, TSkillMastery level);
    int InMapArea(int x, int y);
    unsigned short* GetRouteArrayPtr(int x, int y, int z);

private:
    void DoEventShipyard(NewmapCell* cell, type_point point,
                         bool human_player);
    void DoEventPrison(class hero* current_hero, NewmapCell* cell,
                       type_point point, bool human_player);
    NewmapCell* end_move_hero(class hero* curr, NewmapCell* returnCell,
                              bool bIsRemoteMove, long iOrigX,
                              long iOrigY, bool standEnd,
                              int* bFoughtBattle);

    void garrison_quick_view(int id, int x, int y);
    type_adventure_cursor get_garrison_cursor(NewmapCell* currCell);
    type_adventure_cursor get_normal_cursor(NewmapCell* currCell);
    NewmapCell* handle_stop_on_trigger(class hero* curr,
                                       NewmapCell* destCell,
                                       bool bIsRemoteMove,
                                       bool standEnd,
                                       int* bFoughtBattle,
                                       long curMoveCost,
                                       long nextMoveMinCost);
    static int get_force_modifier(float strength_ratio);
    static int get_like_modifier(class hero* current_hero,
                                 enum TCreatureType creature);
};

inline int GetMapExtra(type_point point)
{
    return ::GetMapExtra(point.x, point.y, point.z);
}

extern advManager* gpAdvManager;
extern int gbThisNetGotAdventureControl;

extern int bEnteringTown;
extern int gAdvDisposeLevel;

int MapExtraPosAndAdjacentsSet(int x, int y, int z, unsigned char bit);
void ComputeAdvNetControl();
bool hasFlag(int objType);
int GetFlaggedObjectOwner(NewmapCell* thisCell);
void getMineHelpText(char* buffer, NewmapCell* cell, long playerId,
                       const char* separator, bool showFullList);

extern int giHighMemBuffer;

#endif
