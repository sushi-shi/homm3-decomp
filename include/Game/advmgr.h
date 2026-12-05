#ifndef HOMM3_ADVMGR_H
#define HOMM3_ADVMGR_H

#include "playercount.h"
#include "va.h"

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

// Dreamcast CodeView supplies the domain and ordering. Retail indexes the
// matching 32-byte per-player flag band and the parallel help-name table with
// this value.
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

// Complete's post-Dreamcast object ids 214..218 (retailobjecttype.h).
// Retail SetRolloverText dispatches 215 (QUEST_GUARD) through NewfullMap's
// five-byte quest-guard pool. The name is corroborated by the admitted retail
// structure evidence; the Dreamcast adventure-object enum predates this object.
// The other four are byte-proven by readObject's (0x502e00) jump table - its
// five highest arms are exactly 214..218, in that order:
//   214  reads an owner byte and a hero id, widens the 0xff sentinel to -1,
//        and only then reads a power-rating byte, appending the record to
//        NewfullMap's +0xa0 pool.  That is a hero PLACEHOLDER, and
//        PlaceObject's skip list agrees - 214 is skipped beside HERO,
//        RANDOM_HERO, BOAT and HOLY_GRAIL, the classes something else
//        places.
//   216  reads owner, a castle id, and - only when that id is zero - a
//        faction mask, then a min and a max level.
//   217  the same record with both levels forced to the object type's own
//        `extra` field, read as a byte.
//   218  the same record with the castle id zeroed and the faction mask
//        set to `1 << extra`, the levels still coming off the stream.
// All three of the 216..218 arms append to the SAME 16-byte-element pool at
// NewfullMap+0xc0 that the retail-only resolution pass at 0x502b60 walks.

// The three cartographer variants, indexed by NewmapCell::objectIndex.
// DispatchEvent's cartographer arm shows one map plane per value, matching
// the three-wide cartographerMask/cartographerFlags arrays.
enum ECartographerType {
    CARTOGRAPHER_WATER = 0,
    CARTOGRAPHER_LAND = 1,
    CARTOGRAPHER_UNDERGROUND = 2
};

#include "retailobjecttype.h"

// The refugee camp (0x4a4600) names the object it is standing on in both
// of its dialogs from this table.
extern const char* gTerrainNames[];
extern int giCurWatchPlayer;
extern int giDebugLevel;
// Paired with giDebugLevel by every non-local adventure command gate.
// The role is byte-proven; no surviving symbol attests a semantic name.
extern int giShowComputerRoute;
// Written at startup by InitializeExtraInfoText (28 rows of
// xtrainfo.txt), so the ELEMENT is not const.
extern const char* gExtraInfoText[];
// Role-derived retail tables used by SetRolloverText. The generator-name
// semantics are corroborated by the DC public roster; the x86 bases and
// owner-color consumer role are fixed directly by the retail switch blocks.
extern const char* gBorderGuardColors[];
// Both written at startup by InitializeCreatureGeneratorNames (80 rows of
// crgen1.txt and 2 of crgen4.txt), so the ELEMENT is not const.
extern const char* gCreatureGenerator1Names[];
extern const char* gCreatureGenerator4Names[];
// InitializeMineNames copies the eight lines of minename.txt here. The mine
// help-text helper indexes 0..6 by mine type and uses row 7 for an abandoned
// mine, independently fixing both the extent and the table's consumer role.
extern const char* gMineDescriptions[8];
// The two mine tables advManager::DoEventMine (0x4a39a0) reads, both
// text.obj/game-side globals declared here because this is where the
// adventure-object tables of the events TU already live.

// 0x678288 is the per-mine-type daily yield and its CONTENTS are the
// proof: 2, 1, 2, 1, 1, 1, 1000 - wood, mercury, ore, sulfur, crystal,
// gems, gold, HoMM3's published mine rates in resource order. The
// Dreamcast publishes `?gMineCharacteristics@@3PAHA` and the shape
// agrees exactly.
// 0x6a5e20 is the per-mine-type capture line, indexed by the same type
// and handed straight to NormalDialog as its text. It has exactly ONE
// code consumer image-wide. The Dreamcast publishes TWO char** mine
// tables - `?gMineEventText@@3PAPBDA` and `?gMineDescriptions@@3PAPBDA` -
// and only the ROLE separates them: this one is an event dialog's text,
// so it takes the event name. PROVISIONAL on that ground alone.
extern int gMineCharacteristics[NUM_RESOURCES];
extern const char* gMineEventText[];
// Route-arrow frame selector, retail .data 0x6782ac: sixty-four signed
// bytes read as [previous step direction][current step direction], both
// in the eight-way order gStepDeltaX/gStepDeltaY use. ShowRoute adds 2 to
// the result, clearing the two non-directional frames. The orientation is
// fixed by the matrix itself - the straight-through diagonal runs
// 8,9,..,15, i.e. 8+dir - and the extent is exact, since 0x6782ec begins
// unrelated float data.
extern signed char gbArrow[8][8];

// advManager::advCommand's domain. The Dreamcast prints the member as a
// plain T_INT4 (classes.csv list[171], offset 84) and no surviving symbol
// names any of its values, so these are ORDINAL PLACEHOLDERS carrying
// only the role each value's DoAdvCommand arm proves, corroborated by the
// ProcessHover/ProcessMapSelect assignments already in this tree. The
// member itself stays `int` - this enum exists so the dispatch labels and
// the one `advCommand != WALK_ROUTE` compare are named rather than magic.
enum EAdvCommand {
    ADV_COMMAND_NONE = -1,
    // Retargets the current hero's path at lastMapHover, then FALLS
    // THROUGH into WALK_ROUTE - the fallthrough is retail's own, proved
    // by the jump table's 0x57 entry landing 0x43 bytes above 0x9a.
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

// Shared adventure state. Original names and retail evidence live beside
// the owning definitions; configuration fields are accessed through gConfig.
extern ds_memsample* hWalkSample;
extern sample* newWalkSample;
// Retail-only byte cleared after animate_move; original name and role unknown.
extern unsigned char g_unnamed6968e8;
extern int gbHitEvent;
extern int gbLowMemory;

DATA(0x006985c0) extern int giOverviewReturnAction;
DATA(0x0069873c) extern int giOverviewReturnActionExtra;

DATA(0x00682a38) extern unsigned char gbFollowPlayerMode;
extern int gbBlackoutPlayer;
extern bool gbGoSolo;

extern int giSoloPos;

extern int gbLastCheaterState;
extern int gbLastDebugState;

extern unsigned long giForceSwitchMusic;


// Retail .bss 0x69928c and the manager that lives there. InitMainClasses
// (0x4edb40) allocates it LAST, immediately after gpSearchArray, and
// Complete InitMainClasses calls philAI::philAI (0x524360) and stores
// the result at 0x69928c; Main calls philAI::DoAI (0x525e80).
class philAI;
extern philAI* gpPhilAI;

// Retail .bss 0x6972b8, game.cpp's game-over latch (Dreamcast's
// `?gbGameOver@@3HA`). Every CheckEndGame caller that then keeps touching
// the adventure UI reads it right afterwards (36 references, most in kb.obj
// beside CheckEndGame); advManager::Main tests it twice - once on entry and
// once after the dispatch - and turns a set latch into the executive's
// terminate-loop message.
DATA(0x006972b8) extern int gbGameOver;

// giOverviewReturnAction's domain. ONE value is byte-proven - the kingdom-
// overview arm answers 2 by viewing giOverviewReturnActionExtra's town and suppressing the
// screen fade - so the label is an ORDINAL PLACEHOLDER carrying only that
// role. This enum exists so the compare is named rather than magic.
enum EOverviewExit {
    OVERVIEW_EXIT_TOWN = 2
};

// Retail .data 0x68c6b8, the view-world tile scale, defined in viewwrld.cpp.
// viewwrld.obj's writers, plus the fsub at 0x5f73b0 and the fdiv at
// 0x5fc274, prove the slot is a FLOAT and not the int at 0x68c6bc it is
// paired with. The only
// three values UpdateRadar tests against are 16.0f, 11.84f and 7.68f -
// 0x41800000, 0x413d70a4 and 0x40f5c28f exactly. No attested name.
extern float giViewWorldScaleFloat;

// The four square map dimensions MAP_WIDTH/MAP_HEIGHT take, named so
// UpdateRadar's three `switch (MAP_HEIGHT)` bodies case on a domain rather
// than on literals. The values are retail's own switch labels, decoded out
// of the two 109-byte index tables at 0x4135e4 and 0x413714; the names are
// HoMM3's published map sizes. advmgr.h already carried 144 as
// ADVENTURE_XLARGE_MAP_WIDTH inside advManager's sound-extent enum - that
// enumerator is left alone, this is the domain's own home.
enum EMapDimension {
    MAP_DIMENSION_SMALL = 36,
    MAP_DIMENSION_MEDIUM = 72,
    MAP_DIMENSION_LARGE = 108,
    MAP_DIMENSION_EXTRA_LARGE = 144
};

// The only three values UpdateRadar tests giViewWorldScaleFloat against. Retail
// compares the float's BIT PATTERN with integer `cmp` immediates
// (0x41800000 / 0x413d70a4 / 0x40f5c28f) - VC6 folding an exact float
// equality against a normal constant - and our CL folds a literal the same
// way. MACROS, not `const float`: the const-object spelling does NOT fold,
// VC6 emitting a memory load per compare. A float domain cannot be an enum,
// so this is the only naming that clears the unnamed-domain-compare floor at
// zero cost.
#define VIEW_WORLD_TILE_SCALE_FULL 16.0f
#define VIEW_WORLD_TILE_SCALE_MID 11.84f
#define VIEW_WORLD_TILE_SCALE_FAR 7.68f


// Retail GetSoundId returns this four-byte enum. The complete Dreamcast
// LF_ENUM (122 enumerators, generator and object aliases included) names
// every value GetSoundId returns and the looping-sample table size.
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

// Dreamcast CodeView publishes this complete eight-byte record and both
// member names. Retail TrimLoopingSounds independently proves the four-entry
// array, stride, and soundId field.
struct soundNode {
public:
    e_looping_sound_id soundId;
    int priority;
};
SIZE(soundNode, 8);

// Dreamcast CodeView publishes this complete cursor-frame domain. Retail's
// ProcessHover independently corroborates every value it uses directly.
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

// GetMapExtra's ninth bit records a monster occupying the map square. The
// role is independently described by the cross-build map inventory and is
// used by retail's normal-cursor decision before inspecting the cell below.
enum EMapExtraFlag {
    MAP_EXTRA_MONSTER = 0x100
};

class textEntryWidget;

class NewfullMap;
class NewmapCell;
class CSprite;
class textWidget;

// Retail's public .data symbol at 0x65f694. The relocation and final byte
// load in GetCloudLookup prove a 256-entry lookup indexed by the eight
// surrounding-cell bits.
extern unsigned char g_cloudType[256];

// Retail .bss 0x69ccbc. GetCloudLookup tests this byte against the low byte
// of every GetMapExtra result. Its role is proved by those xrefs; no public
// retail name survives, so the spelling remains provisional.
extern unsigned char giCurWatchPlayerBit;

// Retail .bss 0x6989f4, in global.obj's explicit-zero tail at the place of
// Dreamcast global.obj's gbDrawingPuzzle (Dreamcast's gbInViewWorld is a
// viewwrld.obj object). Its xrefs gate CompleteDraw's normal layers,
// ScanForHeroOrBoat, ViewPuzzle, and the separate view-world renderer.
extern int gbDrawingPuzzle;

// Retail .bss 0x699538. CompleteDraw forces the source origin to (0, 0)
// while this is set, and DrawShroud uses it to bypass normal fog bounds and
// visibility tests. No public retail spelling survives.
extern int gbAllBlack;

// Dreamcast names this shared cursor-suppression gate. DrawCursorAlpha's
// second entry predicate and philai's sole writer prove the retail cell.
DATA(0x006983f8) extern int bSpecialHideCursor;

// A .data byte advManager::EraseAndFizzle (0x49e170) saves, CLEARS for the
// duration of the erase, and restores on every one of its three exits -
// the same save/clear/restore bracket it puts around animCtrPaused. 86 of
// its 87 image-wide references sit inside events.obj's link bracket.
extern unsigned char ColorCyclingEnabled;
// CompleteDraw's retail-only gate beside bShowIt (global.h): the entry
// predicate at 0x40f3f0 proves its role and width; spelling provisional.
extern unsigned char gbInReplay;

// Six of these records are filled by ScanForHeroOrBoat. Retail writes the
// fields at +0/+4/+8/+c with a 0x10 stride; the names and bool type are the
// surviving CodeView signature/layout evidence.
struct TDrawParts {
public:
    bool IsValid;
    int X;
    int Y;
    int id;

    DC_ADDRESS(0x01eff0, 0xe)
    DC_LOC(187, 1)
    TDrawParts() : IsValid(false) {}
};
SIZE(TDrawParts, 0x10);

// The adventure screen's own window. town::Deallocate (0x5be2d0) ends with
// `mov ecx,[gpAdvManager+0x44]` / push 1 / push 1 / push 0 /
// `call 0x403420`, so +0x44 holds a pointer to the class that owns
// 0x403420 and that entry takes THREE stack arguments.

// Arity note: the adventuremapwindow.cpp claim file pairs 0x403420
// with the DC's `TAdventureMapWindow::UpdateTownLocators()`, which the
// DC build carries as a FOUR-byte stub taking no arguments. The three
// pushed arguments refute that spelling; the signature that fits is the
// DC's `TAdvMenu::UpdateTownLocators(int, unsigned char, unsigned
// char)` (dc 0x2668, 374 B vs retail's 305 - ratio 0.82, and its four
// band neighbours ratio 0.81-0.92 against the same TAdvMenu roster).
// On the DC the menu bar was split out of the adventure window; on this
// image the bodies still sit in adventuremapwindow.obj's own band, so
// the CLASS stays TAdventureMapWindow and only the parameter list comes
// from the DC's TAdvMenu twin.
// hero::UseSpell independently reaches 0x403560 with the same three-argument
// shape; that neighbouring row is the hero-locator counterpart.

// It derives heroWindow because executive::CallManager calls
// `SleepAllWidgets` on this very +0x44 pointer and retail's reloc
// resolves to `?SleepAllWidgets@heroWindow@@QAEXE@Z` - the base body,
// not an override.
class TAdventureMapWindow : public heroWindow {
public:
    // Dreamcast TAdventureMapWindow::EWidgetIDs, complete. Retail uses the
    // same ids in the window's broadcast-message helpers.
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
        // The second hero row, a Complete-era addition the Dreamcast enum
        // (which stops at CHAT_EDIT_ID) never saw, so the spelling is
        // PROVISIONAL and the role is what the bytes prove. Three retail
        // dispatchers agree on the block: advManager::ProcessSelect's
        // byte-index table sends 15..19 AND 39..43 to one arm that
        // normalises the id with `id - 15` below 39 and `id - 39` at or
        // above it and then indexes topHero + slot, and
        // TAdventureMapWindow::ProcessRightSelect (0x402e70) does exactly
        // the same - so 39..43 answer for the same five hero slots as the
        // portrait buttons. ProcessHover (0x403010) leaves them at the
        // default rollover text, which is why the row is the highlight
        // strip rather than a second set of buttons.
        HERO_LOCATOR_0_ID = 39,
        HERO_LOCATOR_1_ID = 40,
        HERO_LOCATOR_2_ID = 41,
        HERO_LOCATOR_3_ID = 42,
        HERO_LOCATOR_4_ID = 43,
        NUM_HERO_BUTTONS = 5,
        NUM_TOWN_BUTTONS = 5
    };
    // Dreamcast CodeView's TAdventureMapWindow::EOtherWidgetIDs.
    enum EOtherWidgetIDs {
        ROLLOVER_ID = 200
    };
    // The DC roster puts RadarWidget/MapWidget at +0x44/+0x48. Retail's
    // heroWindow is eight bytes wider, placing them at +0x4c/+0x50;
    // InMapArea independently proves MapWidget's retail offset and reads
    // its widget x/y/width/height fields. Dreamcast declares both
    // `const widget*`; every reader only takes the widget's bounds.
    const widget* RadarWidget;
    const widget* MapWidget;
    textWidget* ChatTextWidget;  // +0x54, CompleteDraw's chat update target
    // Retail heroWindow is 8 bytes wider than the Dreamcast base (0x4c
    // versus 0x44). Applying that independently proven shift to the DC
    // TAdventureMapWindow member roster puts chatEdit@0x50 at retail
    // +0x58. KeyboardMessageHandler confirms the result directly with
    // `mov ecx,[advWindow+0x58] / mov al,[ecx+0x6d]`; +0x6d is the
    // byte-proven textEntryWidget::bHasFocus field. Dreamcast's member roster
    // supplies the stronger source type CChatEdit*; Complete retains the same
    // inherited field offset.
    CChatEdit* chatEdit;
    // UpdateResourceDisplay (0x403f00) calls through this +0x5c field.
    class TResourceDisplay* ResourceDisplay;

    // Dreamcast makes this private; advManager::DrawRolloverText reads it
    // for the screen update and the natives show no accessor.
    class bitmapBackedTextWidget* RolloverWidget;  // +0x60
    int topHero;
    int topTown;

private:
    // DC member name at +0x64; retail's independently proven 8-byte base
    // shift places it at +0x6c, exactly where animate_bottom_view reads it.
    unsigned char animate_in_background;

public:
    // Complete keeps the byte at +0x6c before the pointer array at +0x70.
    // +0x70 and +0x84, proven by UpdateHeroLocator (0x403560) and
    // HighlightLocators (0x4038c0): the first row takes
    // bitmapBorder::SetImage with the portrait name out of akHeroTraits
    // and is indexed `[this + i*4 + 0x70]`, the second takes SetImage
    // with hpsyyy.pcx plus a send_message/Draw pair and is indexed
    // `[this + i*4 + 0x84]`. Five entries each is fixed at both ends -
    // the loops bound on 5 and 0x70 + 2*5*4 lands exactly on bottomView.
    class bitmapBorder* m_heroPortraits[5];
    class bitmapBorder* m_heroLocators[5];

private:
    // ClearBottomView (0x403ee0) owns and clears the pointer at +0x98.
    class type_bottom_view_window* bottom_view;

public:
    // Complete-only owned popup state: Open constructs it and Close deletes
    // it; the ctor initializes the pointer before installing this vtable.
    // The public name is not attested, so retain the cross-build role name.
    void* m_immersion;
    TAdventureMapWindow();
    ~TAdventureMapWindow();
    virtual int Open(int zOrder, bool update);
    virtual void Close(unsigned char update);
    virtual void onSleepChange(unsigned char on);
    bool ProcessRightSelect(const message* msg);
    bool ProcessHover(int hx, int hy);
    void DoHeroKnob(bool up);
    void DoTownKnob(bool up);
    // Original locator publics encode H_N0: index and two Boolean flags.
    void UpdateHeroLocators(int top, bool drawWin, bool update);
    void UpdateTownLocators(int top, bool drawWin, bool update);
    void UpdateHeroLocator(int which, bool drawWinSect, bool update);
    void UpdateTownLocator(int which, bool drawWinSect, bool update);
    void HighlightLocators(bool update);
    void UpdateSpellButton(const class hero* this_hero);
    void UpdateSleepButton(const class hero* thisHero);
    void UpdateQuestLogButton(bool update);
    bool SetElevationToggleImage(int level);
    // Retail 0x403cc0 is `ret 4` over one stack argument, so the
    // Dreamcast roster's zero-parameter TAdventureMapWindow spelling does
    // not transfer - the same divergence UpdateSleepButton records just
    // above. DC's TAdvMenu sibling (adventuremapwindow.cpp:2056, dc
    // 0x2a74) carries the parameter and names it `image`, and
    // DoAdvCommand's one call site passes the literal 0.
    void SetSleepImage(int image);
    void animate_bottom_view(unsigned char in_background);
    void ClearBottomView();
    void draw_bottom_view(unsigned char update);
    inline void set_background_animation(unsigned char enable);
    void set_bottom_view(class type_bottom_view_window* new_view);
    void UpdateResourceDisplay(bool draw, bool update);
    static void SetAdvWinButtonPalette(int id, int player);
    void DrawChatText(bool update);
    void UpdateButtons(bool draw, bool update);

private:
    int convertID2HelpID(int id) const;
};
SIZE(TAdventureMapWindow, 0xa0);

// The adventure map's visible area on the 800x600 screen: inside the
// 8-pixel frame of the 608x544 view (advManager::ADVENTURE_SCREEN_*).
// QuickInfo keeps its popup inside it and the view-world drawing clips
// to it. Names invented.
enum EAdventureViewBounds {
    ADVENTURE_VIEW_LEFT = 8,
    ADVENTURE_VIEW_TOP = 8,
    ADVENTURE_VIEW_RIGHT = 600,
    ADVENTURE_VIEW_BOTTOM = 552
};

// Derives baseManager (0x38 bytes): executive::CallManager (0x4b0c70)
// compares it against executive::currentManager and writes
// baseManager::status (+0x34) as its suspend/resume mode.
class advManager : public baseManager {
public:
    // The clip rectangle of the adventure map view (DC public static
    // ?mapLimits@advManager@@2USLimitData@@B).
    static const SLimitData mapLimits;

    // Dreamcast CodeView's advManager::EBottomViewType. OverrideBottomView
    // proves the 0..8 range: NONE and HOLD set no deadline (HOLD is the
    // AI's turn), NEW_TURN .. TOWN default to 3 s and RESOURCE_MESSAGE to
    // 5 s.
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
    // The adventure screen's help-id band, proven by ProcessSelect's
    // shared tail: after the widget switch it answers a right-click
    // (MESSAGE_MODIFIER_RIGHT) on any id in this inclusive range with one
    // general-text row through NormalDialog, and ignores every id outside
    // it. Bounds are retail's own `cmp 0x7d0 / jl` and `cmp 0x898 / jg`;
    // no surviving symbol names the band, so the spelling is provisional.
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
    // +0x38, the townManager::netMsgHandler counterpart. Retail proves the
    // identity across three bodies: the constructor nulls the slot, Open
    // allocates the handler (its inlined ctor calls ??0CNetMsgHandler@@QAE@XZ
    // for the base), stores it here and hands it to
    // CDPlayHeroes::SetNetMsgHandler(CNetMsgHandler*), and Close deletes it
    // through vtable slot 0 - the same scalar-deleting-destructor slot
    // townManager::Close uses on its own CTownNetMsgHandler. Dreamcast
    // supplies the name and types the slot as the BASE pointer, which is
    // what retail's delete needs: the destructor is CNetMsgHandler's.
    CNetMsgHandler* pNetMsgHandler;
    unsigned char DebugShowFPS;  // +0x3c, DC name; retail FPS branch proves it
    unsigned char DebugViewAll;  // +0x3d, bypasses hover ownership checks
    // Dreamcast DebugShowFPS/DebugViewAll (+0x50/+0x51) is byte storage;
    // retail retains it at +0x3c/+0x3d.
    int advCommand;  // +0x40, set by map-hover actions
    TAdventureMapWindow* advWindow;  // +0x44 (the button-status target)
    unsigned short* pRouteArray;  // +0x48 (GetRouteArrayPtr)
    int bShowRoute;  // +0x4c, gates both arrow draw passes
    // Dreamcast supplies both names. Retail SeedTo independently proves the
    // pair at +0x50/+0x54: a zero seedingValid starts a fresh search, while a
    // set fullySeeded suppresses an attempted continuation.
    int seedingValid;
    int fullySeeded;
    // +0x58, a dword read as the index into soundmgr's 9-entry terrain
    // -> music-id table at 0x678330 (soundManager::SetMusicVolume
    // 0x5994b0: `mov ecx,[gpAdvManager+0x58]` then
    // `mov al, byte ptr [ecx + 0x678330]`), so it carries the current
    // terrain. Name unattested - the role is what the bytes prove.
    int lastTerrain;
    // +0x5c. Both GetCell overloads dereference this NewfullMap record:
    // cellData at +0xd0 and Size at +0xd4.
    // Dreamcast name.
    NewfullMap* map;
    // Retail tile-set rows. Dreamcast supplies the surviving names and
    // extents; the retail Draw* passes prove every offset reached here.
    CSprite* groundTileset[kNumTerrainTypes];  // +0x60
    CSprite* riverTileset[kNumRiverTypes];  // +0x88
    CSprite* roadTileset[kNumRoadTypes];  // +0x9c
    CSprite* borderTileset;  // +0xac
    CSprite* arrowTileset;  // +0xb0
    CSprite* gemIcons[4];  // +0xb4
    CSprite* starTileset;  // +0xc4
    CSprite* radarIcons;  // +0xc8
    CSprite* cloudIcons;  // +0xcc
    // +0xd0, sixteen bytes. Close proves the Dinkumware vector shape
    // directly: it reads _First at +0xd4 and _Last at +0xd8, derives
    // size() as VC6 spells it (`_First == 0 ? 0 : _Last - _First`, the
    // `cmp eax,0 / je` guard ahead of the `sub/sar 2`), indexes
    // `_First[i]` off +0xd4 to Dispose every element, then inlines
    // erase(begin(), end()) - the provably empty `copy(_L, end(), _F)`
    // loop, the out-of-line `_Destroy(_S, _Last)` COMDAT and
    // `_Last = _S`. The four-byte element stride proves a pointer
    // element and Dispose() proves it is a resource. Dreamcast supplies
    // the name and the element type - `std::vector<resource*>
    // CachedGraphics`, its member 191, sitting between cloudIcons and
    // monAttackSprites exactly as retail does. DC's STL makes the vector
    // twelve bytes against Dinkumware's sixteen, which is the whole of
    // the 232->244 versus 0xd0->0xe0 drift.
    std::vector<resource*> CachedGraphics;
    // Appends one preloaded graphic. No native name survives: open's two
    // cache arms each pass their loaded pointer by value, and retail homes
    // both copies in the one frame slot that also serves the unrelated
    // allocation temporaries (0x407098 and 0x407148 store to [ebp-0x10]).
    // Two direct push_back temporaries interfere and take separate slots.
    void cacheGraphic(resource* graphic) { CachedGraphics.push_back(graphic); }
    // The wandering-monster attack sprite, avwattak.def, loaded once by
    // open. While a hero walks into a monster, DoEventWanderingMonster
    // sets the three monAttack fields below and DrawAdvObj (with its
    // shadow) draws that monster from this sprite, facing the hero. Original
    // Dreamcast monAttackSprites.
    CSprite* monAttackSprites;  // +0xe0
    // +0xe4. The five-argument UpdateRadar overload forwards this packed
    // point by value as the origin argument of the six-argument overload.
    // Dreamcast name.
    type_point map_origin;
    type_point last_map_hover;  // +0xe8
    int lastHoverX;  // +0xec
    int lastHoverY;  // +0xf0
    int scrollX;  // +0xf4, DC advManager::scrollX
    int scrollY;  // +0xf8, DC advManager::scrollY
    // The constructor zeros both animation counters. The second drives the
    // frame-selection modulo.
    int animFrame;  // +0xfc
    int animCtr;  // +0x100
    // +0x104. UpdateScreen skips both the frame increment and timer catch-up
    // while this byte is set. Dreamcast supplies the surviving member name.
    unsigned char animCtrPaused;
    // Dreamcast animCtrPaused (+0x118) is byte storage; retail retains it at
    // +0x104.
    // +0x108, a dword the constructor zeroes right after animFrame.
    // Role unattested; the width is what the ctor's dword store proves.
    int flagFrame;
    // Retail DrawHeroPart indexes these pointer rows directly. The extents
    // close every gap through +0x1ec and agree with the surviving roster.
    CSprite* cursorIcons[18];  // +0x10c, indexed by hero class
    CSprite* boatIcons[3];  // +0x154, indexed by boat type
    CSprite* boatFrothIcons[3];  // +0x160, indexed by boat type
    CSprite* flagIcons[kNumPlayers];  // +0x16c, indexed by player owner
    CSprite* boatFlagIcons[3][kNumPlayers];  // +0x18c, [boat type][player owner]
    unsigned char cursorVisible;  // +0x1ec, gates map cursor overlays
    // Dreamcast cursorVisible (+0x1f8) is byte storage; retail retains it at
    // +0x1ec.
    // DC cursorType, a plain int: the adventure object type the moving
    // cursor stands for, BOAT (8) or HERO (34) of TAdventureObjectType.
    // SetHeroContext picks between the two by HERO_FLAG_IN_BOAT,
    // DoEventBoat stores BOAT as a hero boards and DoEventAnchor (0x49e670)
    // HERO as one steps ashore; SeedTo's in-boat argument is
    // `cursorType == BOAT`.
    int cursorType;  // +0x1f0
    // Cursor animation run. Dreamcast supplies the five consecutive names
    // at +0x200..+0x210; retail's independently proven cursor-array extent
    // and TurnTo body place the same run twelve bytes earlier.
    int cursorDirection;  // +0x1f4
    int cursorBaseFrame;  // +0x1f8
    int cursorSequence;  // +0x1fc
    int cursorFrameCount;  // +0x200
    int cursorTurning;  // +0x204
    int cursorDrawn;  // +0x208, cleared at the start of CompleteDraw
    unsigned char bCurHeroMobile;  // +0x20c, DC name; Mobilize bails when set
    // Dreamcast bCurHeroMobile (+0x218) is byte storage; retail retains it at
    // +0x20c.
    int iShowMode;  // +0x210, DC name
    int gbForceCompleteDraw;  // +0x214, DC name
    // The monster turned to face an attacking hero (Dreamcast
    // monAttackObjIndex/monAttackSpriteIndex/monAttackFlip): the object to
    // redraw, its sequence in monAttackSprites, and whether the hero
    // stands to its left. Index and sequence are -1 when no monster is
    // being attacked.
    int monAttackObjIndex;  // +0x218
    int monAttackSpriteIndex;  // +0x21c
    int monAttackFlip;  // +0x220
    int touchedSounds;  // +0x224, DC name
    soundNode soundArray[4];  // +0x228, DC name and extent
    sample* loopedSample[max_environment_sounds];  // +0x248, DC name
    // horse00..horse10.wav, the hero walking sound per ground set, loaded
    // by GetCursorSampleSet. Original Dreamcast cursorSamples and extent.
    sample* cursorSamples[11];  // +0x360
    int bHeroLogoShowing;  // +0x38c, DC name
    // +0x390. SetHeroContext's tail gates the closing
    // ForceMouseMove/lastHoverX reset on Dreamcast's bHeroMoving byte.
    unsigned char bHeroMoving;
    // Dreamcast bHeroMoving (+0x39c) is byte storage; retail retains it at
    // +0x390.
    // +0x394: UpdBottomViewEnemyTurn compares this against 5 before
    // rebuilding the view, then stores 5 before installing the new window.

    // Dreamcast makes this private; CAdvMgrNetMsgHandler::HandleNetMsg's
    // turn update resets it without the window clear ClearBottomView adds.
    EBottomViewType CurrentBottomView;

private:
    EBottomViewType BottomViewOverride;  // +0x398

    unsigned long BottomViewOverrideEndTime;  // +0x39c
    int BottomViewResource;  // +0x3a0
    int BottomViewResourceQty;  // +0x3a4
    std::string BottomViewText;  // +0x3a8

public:
    advManager();
    virtual int Open(int newPriority);
    virtual void Close();
    virtual int Main(message& msg);
    void UpdateScreen(int bAllowIntermediateMouse, int bForceDraw);
    BlackBoxData* get_black_box(const ExtraInfoUnion* cell) const;
    TreasureData* get_treasure_data(NewmapCell* cell) const;
    void RedrawAdvScreen(unsigned char bUpdate, unsigned char bForceSaveBorder);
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
                   unsigned char human_player);
    // DC events.cpp:5851 proves the creature enum. The mine caller uses
    // the army's typed creature view, preserving the retail argument order
    // without an int facade or an enum-conversion helper in its call.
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
    // Original EraseObj public ends in _N: the recording latch is bool.
    void EraseObj(NewmapCell* thisCell, type_point point,
                  bool record);
    void OverrideBottomView(EBottomViewType view, int time);
    void HideRoute(int bUpdateScreen, int bRemoveTarget, int bChangeButton);
    void Reseed(int targetX, int targetY);
    void CheckDimNextHeroBut();
    // cursor.obj's adjacent-monster sweep (0x481900), an advManager member
    // the Dreamcast defines in cursor.cpp. DoEventAnchor passes a local it
    // never reads back.
    void CheckAdjacentMon(int* bFoughtBattle);
    void SetInitialMapOrigin();
    // 0x4ad470. `ret 0x28` against the Dreamcast's TEN parameters is the arity
    // screen, the 5425/2540 size ratio sits in
    // the SH4->x86 band, and the DC xref graph makes DoCombat exactly the
    // two-call callee TownEvent has left once every other edge is
    // matched. Both retail call sites fill the left/right pairs in the
    // DC's own order.
    int DoCombat(type_point point, class hero* leftHero,
                 armyGroup* leftArmyGroup, long iRightPlayer,
                 class town* rightTown, class hero* rightHero,
                 armyGroup* rightArmyGroup, int iSeed,
                 bool bFinishHeroes,
                 bool alternate_layout);
    int DoNetCombat(class CNetMsg* netMsg);
    void SendHeroTownData(type_point point, hero* leftHero,
                          armyGroup* leftArmyGroup, long right_player,
                          town* rightTown, hero* rightHero,
                          armyGroup* rightArmyGroup, int iSeed,
                          int toWhoNetPos, int iWinner,
                          unsigned char bRetreatWin,
                          unsigned char bCombatSurrender);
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
    void DoArtifactSkillRequirement(class hero* currentHero,
                                    NewmapCell* cell, type_point point,
                                    int skill, const char* dialogText,
                                    bool humanPlayer);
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
    // DC's original GiveBlackBoxReward symbol decorates both its result and
    // human_player as _N (bool); primitive 0x20 alone is ambiguous.
    bool GiveBlackBoxReward(const char* text, class hero* current_hero,
                            NewmapCell* cell, type_point point,
                            bool human_player, class BlackBoxData* BlackBox);
    void DoEventBoat(class hero* current_hero, NewmapCell* cell);
    void DoEventBorderGuard(type_point point, NewmapCell* cell,
                            unsigned char human_player);
    void doEventBorderGate(type_point point, NewmapCell* cell,
                           unsigned char humanPlayer);
    void DoEventBorderTent(NewmapCell* cell, unsigned char human_player);
    void DoEventBouy(class hero* current_hero, NewmapCell* cell,
                     unsigned char human_player);
    // The campfire (jump-table arm 0x0c). FOUR arguments and `ret 0x10`:
    // the map point rides along for EraseAndFizzle, which erases the object
    // the hero just stepped on.
    void DoEventCampfire(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player);
    void DoEventCloverField(class hero* current_hero, NewmapCell* cell,
                            unsigned char human_player);
    void DoEventCoverOfDarkness(NewmapCell* cell, type_point point,
                                bool human_player);
    // 0x4abdc0, located by do_event_dragon_city, which is its only
    // reconstructed caller: retail pushes FIVE arguments in exactly the
    // Dreamcast's parameter order (hero, cell, text, point, human_player)
    // with the advManager in ECX, 1744 B against the DC's 1330 is 1.31 in
    // the SH4->x86 band, and the row sits in the events.obj bracket
    // [0x4ab410..0x4acbb0] that already carries EventSound before it and
    // adjust_army after it, in DC roster order. DC decorates the original
    // cText parameter as char*. The retail pointer ABI is unchanged; the
    // unused parameter and string-literal callers do not prove constness.
    int CreatureBankEvent(class hero* who, NewmapCell* cell,
                          char* cText, type_point point,
                          unsigned char human_player);
    void DoEventCreatureBank(class hero* current_hero, NewmapCell* cell,
                             type_point point, bool human_player);
    // The creature dwelling (jump-table arms 0x11 and 0x14 share the one
    // call). Four parameters and `ret 0x10`, the DC's own order (0x4a18b0).
    void DoEventCreatureGenerator(class hero* current_hero, NewmapCell* cell,
                                  type_point point, bool human_player);
    void DoEventDefenseTower(class hero* current_hero, NewmapCell* cell,
                             bool human_player);
    void do_event_dragon_city(class hero* current_hero, NewmapCell* cell,
                              type_point point, bool human_player);
    void DoEventFaerieRing(class hero* current_hero, NewmapCell* cell,
                           unsigned char human_player);
    void DoEventFlotsam(class hero* current_hero, NewmapCell* cell,
                        type_point point, bool human_player);
    void DoEventFountain(class hero* currentHero, ExtraInfoUnion* cell,
                         bool humanPlayer);
    void DoEventFountainOfYouth(class hero* current_hero, NewmapCell* cell,
                                bool human_player);
    void DoEventGarden(class hero* current_hero, NewmapCell* cell,
                       bool human_player);
    void DoEventIdol(class hero* current_hero, NewmapCell* cell,
                     bool human_player);
    // The two objects that pay a resource out of the cell's own packed
    // record. Both take ExtraInfoUnion for the same reason the war school
    // and the two mills do: nothing but the +0x00 dword is ever touched.
    void DoEventLeanTo(class hero* currentHero, ExtraInfoUnion* cell,
                       bool humanPlayer);
    void DoEventLibrary(class hero* current_hero, NewmapCell* cell,
                        bool human_player);
    void DoEventLighthouse(NewmapCell* cell, unsigned char human_player);
    // The School of Magic (jump-table arm 0x2f). FOUR arguments and
    // `ret 0x10` - the map point rides along because the AI arm appraises
    // the tile with AI_value_of_event before it will pay.
    void DoEventMagicSchool(class hero* current_hero, NewmapCell* cell,
                            type_point point, bool human_player);
    // The two mana refills. Both take the union pointer for the same
    // reason as the mills: only the +0x00 dword is ever touched, and the
    // well's whole use of it is a single `cell->value = 0`.
    void DoEventMagicSpring(class hero* currentHero, ExtraInfoUnion* cell,
                            bool humanPlayer);
    void DoEventMagicWell(class hero* currentHero, ExtraInfoUnion* cell,
                          bool humanPlayer);
    void DoEventMercenaryCamp(class hero* current_hero, NewmapCell* cell,
                              bool human_player);
    void DoEventMermaid(class hero* current_hero, NewmapCell* cell,
                        unsigned char human_player);
    void DoEventMine(NewmapCell* cell, class hero* current_hero,
                     type_point point, bool human);
    void DoEventMysticalGarden(class hero* currentHero, ExtraInfoUnion* cell,
                               bool humanPlayer);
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
    void DoEventSkeleton(class hero* currentHero, ExtraInfoUnion* cell,
                         bool humanPlayer);
    // The shipwreck survivor (jump-table arm 0x56). FOUR arguments and
    // `ret 0x10` - the point is EraseAndFizzle's again.
    void DoEventSurvivor(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player);
    // The three shrine tiers share one handler.  Dreamcast publishes the
    // complete five-argument signature; retail's `ret 0x14` agrees and its
    // cell reads include both the packed spell lane and the visit mask.
    void DoEventShrine(class hero* current_hero, NewmapCell* cell,
                       const char* prompt, GlobalInfoFlags type,
                       bool human_player);
    // The Sirens (jump-table arm 0x5c), same three-parameter `ret 0xc`
    // shape as the stables below and the cell equally unused.
    void DoEventSiren(class hero* current_hero, NewmapCell* cell,
                      bool human_player);
    void DoEventSpellScroll(class hero* current_hero, NewmapCell* cell,
                            type_point point, bool human_player);
    // The spell scroll (jump-table arm 0x5d) and the customised-cell
    // handler it delegates to. Both are the Dreamcast's own four-argument
    // signatures with `ret 0x10`; DoCustomSpellScroll (0x4a5a80) is a
    // PRIVATE member.
    void DoCustomSpellScroll(class hero* current_hero, NewmapCell* cell,
                             type_point point, bool human_player);
    void DoEventStables(class hero* current_hero, NewmapCell* cell,
                        bool human_player);
    void DoEventTemple(class hero* current_hero, NewmapCell* cell,
                       bool human_player);
    void DoEventTrainingGrounds(class hero* current_hero, NewmapCell* cell,
                                bool human_player);
    // The treasure chest (jump-table arm 0x65) and the payout dialog it
    // hands its two amounts to. Both are the Dreamcast's own signatures -
    // the chest four arguments and `ret 0x10`, the dialog a PRIVATE
    // `(hero*, int, bool)` at 0x4a6440.
    void DoTreasureDialog(class hero* current_hero, int amount,
                          bool human_player);
    void DoEventTreasure(class hero* current_hero, NewmapCell* cell,
                         type_point point, bool human_player);
    void DoEventTreeOfKnowledge(class hero* currentHero,
                                ExtraInfoUnion* cell, bool humanPlayer);
    void do_event_undead_lair(class hero* current_hero, NewmapCell* cell,
                              const char* question_text,
                              const char* empty_text,
                              const char* reward_text,
                              unsigned long visited_flag,
                              type_point point);
    void DoEventWagon(class hero* currentHero, ExtraInfoUnion* cell,
                      bool humanPlayer);
    void DoEventWanderingMonster(NewmapCell* cell, class hero* current_hero,
                                 type_point point, bool human_player);
    void DoWanderingMonsterResult(NewmapCell* cell, class hero* current_hero,
                                  type_point point, bool human_player);
    void DoEventWarSchool(class hero* currentHero, ExtraInfoUnion* cell,
                          bool humanPlayer);
    void do_event_warrior_tomb(class hero* currentHero, ExtraInfoUnion* cell,
                               bool humanPlayer);
    void do_event_water_wheel(class hero* currentHero, ExtraInfoUnion* cell,
                              bool humanPlayer);
    void do_event_watering_hole(class hero* current_hero, NewmapCell* cell,
                                bool human_player);
    void do_event_whirlpool(class hero* current_hero, NewmapCell* cell,
                            unsigned char human_player);
    void do_event_windmill(class hero* currentHero, ExtraInfoUnion* cell,
                           bool humanPlayer);
    void do_event_witch_hut(class hero* currentHero, ExtraInfoUnion* cell,
                            bool humanPlayer);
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
                             unsigned char* bRetreatWin,
                             unsigned char* bCombatSurrender);
    // Dreamcast declares DrawCell here and never calls it; no native image has a
    // body.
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
    // Dreamcast declares CheckAdvObjCellRow here and never calls it; no native image has a
    // body.
    bool CheckAdvObjCellRow(int, int, int, int, int, int);
    // Original CompleteDraw publics encode _N for these draw latches.
    void CompleteDraw(int start_x, int start_y, int z,
                      bool bForceDraw,
                      bool bUpdateBottomView);
    void CompleteDraw(bool bForceDraw);
    void EventSound(NewmapCell* cell);
    void EventSound(int eventID, int extraInfo);
    // Dreamcast declares EventWindow here and never calls it; no native image has a
    // body.
    void EventWindow(int, int, const char*, int, int, int, int, int);
    short RecruitEvent(hero* who, TCreatureType creature, short available);
    void SetEnvironmentOrigin(type_point point, int reset);
    // HeroView (0x4e1800) calls this on the dismiss path.
    void FizzleCenter(int whichSound);
    void VWCompleteDraw(int startX, int startY, int z, int drawwidth,
                        int drawheight);

private:
    // human_player is spelled bool: the body forwards it dword-wide to a
    // dozen bool-parameter handlers, and an unsigned char here makes VC6
    // renormalize (`test dl,dl / setne al`) at every one of those sites.
    void DispatchEvent(class hero* current_hero, NewmapCell* cell,
                       type_point point, bool human_player);
    // Three callees of the monolith pair (0x4a2800, 0x4a8230, 0x4a8390);
    // events.cpp records how each was located.
    void do_event_hero(class hero* current_hero, NewmapCell* cell,
                       type_point point, bool human_player);
    void do_event_lith_one_way(class hero* current_hero, NewmapCell* cell,
                               bool human_player);
    void do_event_lith_two_way(class hero* current_hero, NewmapCell* cell,
                               bool human_player);

public:
    // DC's fixed viewport center is (6,5);
    // Complete's wider view uses (9,8).
    DC_ADDRESS(0x01f000, 0x84)
    DC_LOC(1245, 4)
    type_point get_map_center() const
    {
        return type_point(map_origin.x + HERO_VIEW_TILE_X,
                          map_origin.y + HERO_VIEW_TILE_Y,
                          map_origin.z);
    }
    void TurnTo(int newDirection);
    // Dreamcast declares MoveOrigin here and never calls it; no native image has a
    // body.
    void MoveOrigin(int, int);
    // cursor.cpp:52 (dc 0x79a48). Complete has no retained body, but
    // animate_move contains this ordinary helper's complete expansion.
    // Keep the source call and let VC6 make that per-build inline decision.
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

private:
    void ClearBottomView();

public:
    void GetCursorSampleSet(int walkSpeed);
    void ProcessMapSelect2(const message& msg, type_point& trigger_point, NewmapCell*& peventCell);
    NewmapCell* GetCell(int x, int y, int z);
    void CheckLoadSample(e_looping_sound_id id_num);
    void CheckDimHero();
    void PuzzleDraw(int startX, int startY, int z, int ultX, int ultY);
    unsigned short GetRouteArray(int x, int y, int z);
    NewmapCell* GetCell(type_point point);
    void CastSpell(SpellID whichSpell);
    void SummonBoat(TSkillMastery level);
    void SkuttleBoat(TSkillMastery level);
    void DimensionDoor(TSkillMastery level);
    // The four handlers RETAIL HAS NO BODY FOR. Dreamcast keeps each one out
    // of line (advspells.cpp:605 / 629 / 654 / 674, dc 0x228e8 / 0x229c4 /
    // 0x22a40 / 0x22a9c); every one has exactly one call site - its own arm
    // of CastSpell's jump table - so /Ob2 expands them all, and their 668 DC
    // bytes are what makes retail's CastSpell 1028 against the DC's 344.
    void Identify(TSkillMastery level);
    void Flight(TSkillMastery level);
    void Disguise(TSkillMastery level);
    void WaterWalk(TSkillMastery level);
    void TownGate(TSkillMastery level);
    // Original TeleportTo public ends in _N33: three bool latches.
    void TeleportTo(hero* who, type_point destination, const char* sample_name,
                    bool bIsRemoteMove, bool draw_changes,
                    bool is_replay);
    void DoAdventureOptions();
    int ProcessWaitingHover(int mouseX, int mouseY);
    int ProcessHover(int mouseX, int mouseY);
    int ProcessSearch(int x, int y, int z);
    void UpdBottomView(bool force_update, bool bDrawWindow,
                       unsigned char bUpdate);
    void ShowRoute(int bUpdateScreen, int bReseed, int bChangeButton);
    void SeedTo(type_point target);
    void ForceNewHover();
    void ScreenScroll(int iDir, int bChangeMouse);
    void CheckScreenScroll();
    bool FindAdjacentMonster(type_point point, type_point& result,
                             type_point excluded);
    void LoadRemote(unsigned char makeOrig);
    void StartLocalPlayerTurn();
    // Dreamcast declares AutoResolveCombat here and never calls it; no native image has a
    // body.
    int AutoResolveCombat(type_point point, class hero* leftHero,
                          armyGroup* leftArmyGroup, class town* rightTown,
                          class hero* rightHero, armyGroup* rightArmyGroup,
                          int x, int y);
    int GetCloudLookup(int srcX, int srcY, int z);
    void CheckCastSpell();
    void TrimLoopingSounds(int iMaxSoundsAllowed);
    e_looping_sound_id GetSoundId(int x, int y, int z);
    void DisableButtons();
    void EnableButtons();
    int MouseInScrollZone();
    void ProcessMapChangeNew(class CMapChange* change);
    void ViewWorld(int iWhatToDraw, TSkillMastery level);
    int InMapArea(int x, int y);
    type_point get_mouse_map_point() const;
    unsigned short* GetRouteArrayPtr(int x, int y, int z);

private:
    // Project-inferred repeated hover transitions; native-public fields stay public.
    void garrison_quick_view(int id, int x, int y);
    type_adventure_cursor get_garrison_cursor(NewmapCell* currCell);
    type_adventure_cursor get_normal_cursor(NewmapCell* currCell);
    static int get_force_modifier(float strength_ratio);
    static int get_like_modifier(class hero* current_hero,
                                 enum TCreatureType creature);

public:
    void animate_move(class hero* curr, int direction, int xInc, int yInc);
    int ValidMove(const class hero* currHero, int direction, int bWithEvent,
                  bool normal_move_only);
    int ValidMoveWithEvent(class hero* thisHero, int direction);
    // cursor.obj's 0x4805e0 (cursor.cpp:570, dc 0x7aa54). `ret 0x1c` =
    // seven stack arguments over the thiscall `this`, which is the DC
    // parameter count exactly, and the retail call site pushes them in
    // that order: the direction is the cell's own high nibble, standEnd
    // is `i == 0`, and both `int*` slots are read back immediately
    // after the call as the no-move / fought-battle verdicts.
    NewmapCell* MoveHero(int direction, bool standEnd,
                         type_point& trigger_point, int* bNoMove,
                         bool bComputerMove, int* bFoughtBattle,
                         bool bIsRemoteMove);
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

private:
    // events.obj's 0x49e2e0 (events.cpp:317, dc 0x903b4). `ret 0xc` =
    // three stack arguments, matching the DC prototype; the shipyard arm
    // hands it the trigger cell, a second copy of the map point and
    // playerData::IsLocalHuman's bool result unwidened.
    void DoEventShipyard(NewmapCell* cell, type_point point,
                         unsigned char human_player);
    void DoEventPrison(class hero* current_hero, NewmapCell* cell,
                       type_point point, bool human_player);
    NewmapCell* end_move_hero(class hero* curr, NewmapCell* returnCell,
                              bool bIsRemoteMove, long iOrigX,
                              long iOrigY, bool standEnd,
                              int* bFoughtBattle);
    NewmapCell* handle_stop_on_trigger(class hero* curr,
                                       NewmapCell* destCell,
                                       bool bIsRemoteMove,
                                       bool standEnd,
                                       int* bFoughtBattle,
                                       long curMoveCost,
                                       long nextMoveMinCost);
};

DC_ADDRESS(0x01f084, 0x4c)
DC_LOC(1254, 3)
inline int GetMapExtra(type_point point)
{
    return ::GetMapExtra(point.x, point.y, point.z);
}

// Retail .bss 0x699268 (DC ?gpAdvManager@@3PAVadvManager@@A).
DATA(0x00699268)
extern advManager* gpAdvManager;
extern int gbThisNetGotAdventureControl;

// Two town.obj-owned globals advManager::Close reads (retail .data
// 0x6aa5f0 and 0x699548); town::View is the only body that WRITES them.
// town::View raises 0x6aa5f0 for as long as a town
// screen is up and parks the map's size band in 0x699548, which is exactly
// the nesting Close tests: it skips the ambient-music switch and keeps the
// shared tile and cursor sprite sets alive while a town is open.
extern int bEnteringTown;
extern int gAdvDisposeLevel;

int MapExtraPosAndAdjacentsSet(int x, int y, int z, unsigned char bit);
void ComputeAdvNetControl();
bool hasFlag(int objType);
int GetFlaggedObjectOwner(NewmapCell* thisCell);
// Retail-only 0x40d670. Name provisional: SetRolloverText and QuickInfo
// prove this five-parameter /Gr help-text signature, but no surviving name.
void getMineHelpText(char* buffer, NewmapCell* cell, long playerId,
                       const char* separator, unsigned char showFullList);

// --- globals ---
// Dreamcast public ?giHighMemBuffer@@3HA; retail TrimLoopingSounds fixes the
// dword at 0x67f570 through its divide-by-100 adjustment.
extern int giHighMemBuffer;

#endif  /* HOMM3_ADVMGR_H */
