#ifndef HOMM3_SINGLESELECTIONWINDOW_H
#define HOMM3_SINGLESELECTIONWINDOW_H

#include "fixed_ints.h"
#include "platform_file_time.h"

#include <string.h>
#include <string>
#include <vector>

#include "advmgr_popup.h"
#include "button.h"
#include "difficulty.h"
#include "era_map_selection.h"
#include "game.h"
#include "heroid.h"
#include "mapformat.h"
#include "playercount.h"
#include "remote.h"
#include "savegame.h"
#include "struct.h"
#include "town_type.h"
#include "videogamestate.h"

// The briefing saves the current game headers while showing a campaign.
extern game* saveHeader;
void BackupGameHeaders(game* dest, game* src);

const char* GetResourceBonusCaption(TTownType townType);
const char* GetResourceBonusDescription(TTownType townType);

// ScnrStar.def starts with the eight original towns' resource icons.
// Conflux shares Inferno's icon. Its town index, 8, would show gold.
enum EStartingBonusFrame {
    BONUS_FRAME_GOLD = 8,
    BONUS_FRAME_ARTIFACT = 9,
    BONUS_FRAME_RANDOM = 10
};

// scnrmpsz.def uses the last frame for the "all sizes" filter
// and for maps whose dimensions don't match one of the four sizes.
const i32 MAP_SIZE_FRAME_ALL = MAP_SIZE_COUNT;
#define MAP_SIZE_ICON_WIDTH 29
#define MAP_SIZE_ICON_HEIGHT 23

// The arrow of gspbutt.def ends in its 14th column; a label starts two later.
const i32 LABEL_ARROW_WIDTH = 16;

// Scenario selection, scenario info and the campaign briefing share
// the five difficulty buttons from gspbut3.def through gspbut7.def.
#define DIFFICULTY_BUTTON_WIDTH 30
#define DIFFICULTY_BUTTON_HEIGHT 46

#define SINGLE_SELECTION_BACKGROUNDS 4

// New games use the default mode. Load and save use these two commands.
enum ESingleSelectionGameMode {
    SINGLE_SELECTION_NEW_GAME = 0,
    SINGLE_SELECTION_LOAD_GAME = 1,
    SINGLE_SELECTION_SAVE_GAME = 2
};

// The lobby exchanges the same version string in three messages.
const i32 LOBBY_VERSION_SIZE = 20;

// A request selects a list of headers and a row in that list.
struct t_map_header_request {
public:
    bool m_randomMapList;
    i32 m_number;
};

class slider;
class Bitmap816;
class CSaveScreen;
class CSprite;
class textEntryWidget;
class CNewPlayerUpdateMan;
class textWidget;
class type_text_scroller;
class textButton;
class button;

bool InitializeVCDescriptions();
bool InitializeLCDescriptions();
bool InitializeTurnDurationText();

// Scenario information and the selection window share these tables.
extern const char* TurnDurations[TURN_DURATION_COUNT];
extern u32 difficultyRating[GAME_DIFFICULTY_COUNT];

// One cached map or saved-game header in the selection list.
struct GameSelectionHeadersStruct {
public:
    NewSMapHeader m_header;
    SGameSetupOptions m_setup;
    // The game restores the live player flags from m_saved.
    i32 m_wasHuman[kNumPlayers];
    // Copied to the game before assigning the selected map header.
    u8 m_heroAvailability[kNumHeroes];
    // The scenario list sorts by title. Save and load modes compare
    // m_setup.cFilename, with autosaves first.
    char m_title[61];
    char m_description[301];
    FileTime m_fileTime;
    t_save_game_header m_saved;
    // A row of the HD edition's folders (TSingleSelectionWindow::
    // ShowsFolders) names the folder, ".." for the one above; the rest of
    // the row is empty. A file's row leaves it empty. Never sent over the
    // network.
    std::string m_folder;

    GameSelectionHeadersStruct()
    {
        memset(m_title, 0, sizeof(m_title));
        memset(m_description, 0, sizeof(m_description));
        m_setup.difficulty = GAME_DIFFICULTY_NORMAL;
        memset(&m_fileTime, 0, sizeof(m_fileTime));
    }

    bool IsFolder() const { return !m_folder.empty(); }

    bool read(TAbstractFile* infile);
    bool write(TAbstractFile* outfile);

    // The scenario, also of a saved game.
    TMapOfText get_map() const;
    // In the player's language. m_title and m_description hold the map's bytes
    // or, in place of these, why the file cannot be played.
    const char* get_title() const;
    const char* get_description() const;
};

// No row of the list of maps or saves: none is selected, or none fits.
#define NO_LIST_ROW (-1)
#define NO_PLAYER_SEAT (-1)
#define NO_NET_PLAYER (-1)

// The arrows step through m_availableHeroes. Clearing the choice
// restores the map's default, which may itself be a random hero.
//
//    m_heroIndex       -1       0     1     2
//                   default <-> A <-> B <-> C
//                      ^                    ^
//                      +--------------------+
#define DEFAULT_HERO_INDEX (-1)
#define MAX_AVAILABLE_HEROES 16

// A network player can change seats while keeping the same connection.
// DeletePlayer clears the network ID, hero, town and seat.
class CNetPlayerHandlerPlayer : public CNetPlayerInfo {
public:
    i32 m_heroIndex;
    TTownType m_townType;

    i32 m_availableHeroesCount;
    THeroID m_availableHeroes[MAX_AVAILABLE_HEROES];
    i32 m_startBonusIndex;

    i32 m_playerPos;

    // Fixed index in m_humanPlayers. SetNextPlayer changes m_playerPos
    // independently as a network player moves between seats.
    i32 m_netPos;
    i8 m_handicap;

    CNetPlayerHandlerPlayer()
    {
        m_heroIndex = DEFAULT_HERO_INDEX;
        m_townType = eTownNeutral;
        m_availableHeroesCount = 0;
        m_startBonusIndex = NEW_MAP_BONUS_RANDOM;
        m_playerPos = NO_PLAYER_SEAT;
        m_netPos = NO_NET_PLAYER;
        m_handicap = NEW_MAP_HANDICAP_NONE;
        memset(m_availableHeroes, 0, sizeof(m_availableHeroes));
    }

    bool IsHuman()
    {
        if (dpid)
            return true;
        return false;
    }

    void Clear()
    {
        dpid = 0;
        m_playerPos = NO_PLAYER_SEAT;
        m_townType = eTownNeutral;
        m_heroIndex = DEFAULT_HERO_INDEX;
    }

    void ResetAdvancedOptions()
    {
        m_townType = eTownNeutral;
        m_playerPos = NO_PLAYER_SEAT;
        m_heroIndex = DEFAULT_HERO_INDEX;
    }
};

class CNetPlayerHandler {
public:
    CNetPlayerHandlerPlayer m_humanPlayers[kNumPlayers];

    CNetPlayerHandlerPlayer m_computerPlayers[kNumPlayers];

    i32 m_playerPos;
    i32 m_playersCount;
    i32 m_unused;
    i32 m_assignedPos;

    CNetPlayerHandler();
    i32 GetNetPos(u32 dpid);
    i32 GetGamePos(u32 dpid);
    bool DeletePlayer(u32 dpid);
    CNetPlayerHandlerPlayer* GetPlayerInPos(i32 pos);
    CNetPlayerHandlerPlayer* GetCompPlayerInPos(i32 pos);
    CNetPlayerHandlerPlayer* GetPlayer(u32 dpid);
    bool IsFaceTaken(i32 face, i32 exclude);
    bool AddNewPlayer(CNetPlayerInfo* pNetPlayer);
    bool PlayerExists(u32 dpid);
    // The player who comes to the seat starts with a random town and hero,
    // or keeps the ones already chosen.
    bool SetNextPlayer(i32 pos, bool keepsChoices = false);
    // Note the human players' town, hero and bonus as those of the computer
    // players of their seats, and take those of their seats now.
    void LeaveChoicesToSeats();
    void TakeChoicesOfSeats();
    bool SetComputer(i32 pos);
    i32 GetUnassignedPlayerPos();
    i32 GetPlayerCount(bool assignedOnly);
};

class CSingleSelectionNetMsgHandler : public CNetMsgHandler {
public:
    CSingleSelectionNetMsgHandler();
    virtual CNetMsg* CheckHandleNet(bool inPopup,
                                    bool* msgReceived);
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg);

    // Never set: CheckHandleNet frees the decompressed copy of a peek
    // itself.
    bool m_wasCompressed;
};

// Hosts can browse scenarios or generate a map. Players choose towns,
// heroes and bonuses before the host starts the game.
class TSingleSelectionWindow : public CAdvPopup {
public:
    // The pictures of the window, which the scenario info window shows too:
    // hd_gselp.pcx behind all of it, or GSelPop1.pcx behind the panel at
    // its right.
    enum EPictureLayout {
        PICTURE_X = 3,
        PICTURE_Y = 6,
        PICTURE_WIDTH = 763,
        PICTURE_HEIGHT = 585,
        INFO_PANEL_WIDTH = 370
    };
    // The panel at the right, which describes the map. The scenario info
    // window shows the same, moved by the picture's corner.
    enum EInfoPanelLayout {
        INFO_TEXT_X = 422,
        // The map's name; the HD edition's is a little lower.
        INFO_NAME_Y = 45,
        INFO_NAME_HD_Y = 52,
        INFO_NAME_WIDTH = 324,
        INFO_NAME_HEIGHT = 30,
        // The victory and the loss condition, each an icon and a text.
        CONDITION_ICON_X = 420,
        VICTORY_ICON_Y = 308,
        LOSS_ICON_Y = 365,
        CONDITION_TEXT_X = 456,
        VICTORY_TEXT_Y = 305,
        LOSS_TEXT_Y = 364,
        CONDITION_TEXT_WIDTH = 288,
        CONDITION_TEXT_HEIGHT = 32,
        // The flags of the allies and the enemies.
        FLAGS_X = 456,
        FLAGS_Y = 402,
        FLAGS_WIDTH = 290,
        FLAGS_HEIGHT = 25,
        // The map's difficulty and the player's rating.
        DIFFICULTY_TEXT_Y = 454,
        DIFFICULTY_TEXT_HEIGHT = 48
    };
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 100,
        HELP_START = BACKGROUND_ID,
        SCENARIO_BACKGROUND_ID = 101,
        ADVANCED_BACKGROUND_ID = 102,
        SSW_RANDOM_MAP_BACKGROUND = 103,
        SCENARIO_DESC_ID = 105,
        EASY_ID = 107,
        NORMAL_ID = 108,
        HARD_ID = 109,
        EXPERT_ID = 110,
        IMPOSSIBLE_ID = 111,
        ALLY_FLAG1_ID = 112,
        ALLY_FLAG2_ID = 113,
        ALLY_FLAG3_ID = 114,
        ALLY_FLAG4_ID = 115,
        ALLY_FLAG5_ID = 116,
        ALLY_FLAG6_ID = 117,
        ALLY_FLAG7_ID = 118,
        ALLY_FLAG8_ID = 119,
        ENEMY_FLAG1_ID = 120,
        ENEMY_FLAG2_ID = 121,
        ENEMY_FLAG3_ID = 122,
        ENEMY_FLAG4_ID = 123,
        ENEMY_FLAG5_ID = 124,
        ENEMY_FLAG6_ID = 125,
        ENEMY_FLAG7_ID = 126,
        ENEMY_FLAG8_ID = 127,
        SCENARIO_OPTIONS_ID = 128,
        ADVANCED_OPTIONS_ID = 129,
        SSW_RANDOM_MAP_OPTIONS = 130,
        CHAT_DESC_ID = 131,
        ACTIVE_RULES_ID = 4444,    // ERA's extra scenario selection button
        // The inherited names predate the current captions. The constructor
        // puts player difficulty, rating and map difficulty in these slots.
        MAP_DIFFICULTY_ID = 132,
        RATING_ID = 133,
        MAP_SIZE_ID = 134,
        SMALL_FILTER_ID = 137,
        MEDIUM_FILTER_ID = 138,
        LARGE_FILTER_ID = 139,
        EXTRALARGE_FILTER_ID = 140,
        ALL_FILTER_ID = 141,
        SCENARIO_NAME_1_ID = 142,
        SCENARIO_NAME_2_ID = 143,
        SCENARIO_NAME_3_ID = 144,
        SCENARIO_NAME_4_ID = 145,
        SCENARIO_NAME_5_ID = 146,
        SCENARIO_NAME_6_ID = 147,
        SCENARIO_NAME_7_ID = 148,
        SCENARIO_NAME_8_ID = 149,
        SCENARIO_NAME_9_ID = 150,
        SCENARIO_NAME_10_ID = 151,
        SCENARIO_NAME_11_ID = 152,
        SCENARIO_NAME_12_ID = 153,
        SCENARIO_NAME_13_ID = 154,
        SCENARIO_NAME_14_ID = 155,
        SCENARIO_NAME_15_ID = 156,
        SCENARIO_NAME_16_ID = 157,
        SCENARIO_NAME_17_ID = 158,
        SCENARIO_NAME_18_ID = 159,
        // The save-name entry follows the 18 scenario rows.
        ENTRY_SCENARIO_NAME_1_ID = 160,
        CHAT_TEXT_ID = 179,
        CHAT_ENTRY_ID = 180,
        CHAT_PLUG_ID = 181,
        CHAT_PLAYER_ID = 182,
        BEGIN_ID = 186,
        BACK_ID = 188,
        WHICHMAP_ID = 189,
        SORT_NUMBER_ID = 190,
        SORT_SIZE_ID = 191,
        k_sort_version = 192,
        SORT_ALPHA_ID = 193,
        SORT_VICTORY_ID = 194,
        SORT_LOSS_ID = 195,
        HUMAN_CPU1_ID = 199,
        HUMAN_CPU2_ID = 200,
        HUMAN_CPU3_ID = 201,
        HUMAN_CPU4_ID = 202,
        HUMAN_CPU5_ID = 203,
        HUMAN_CPU6_ID = 204,
        HUMAN_CPU7_ID = 205,
        HUMAN_CPU8_ID = 206,
        HANDICAP1_ID = 207,
        HANDICAP2_ID = 208,
        HANDICAP3_ID = 209,
        HANDICAP4_ID = 210,
        HANDICAP5_ID = 211,
        HANDICAP6_ID = 212,
        HANDICAP7_ID = 213,
        HANDICAP8_ID = 214,
        TOWN_LEFT1_ID = 215,
        TOWN_LEFT2_ID = 216,
        TOWN_LEFT3_ID = 217,
        TOWN_LEFT4_ID = 218,
        TOWN_LEFT5_ID = 219,
        TOWN_LEFT6_ID = 220,
        TOWN_LEFT7_ID = 221,
        TOWN_LEFT8_ID = 222,
        TOWN_RITE1_ID = 223,
        TOWN_RITE2_ID = 224,
        TOWN_RITE3_ID = 225,
        TOWN_RITE4_ID = 226,
        TOWN_RITE5_ID = 227,
        TOWN_RITE6_ID = 228,
        TOWN_RITE7_ID = 229,
        TOWN_RITE8_ID = 230,
        HERO_LEFT1_ID = 231,
        HERO_LEFT2_ID = 232,
        HERO_LEFT3_ID = 233,
        HERO_LEFT4_ID = 234,
        HERO_LEFT5_ID = 235,
        HERO_LEFT6_ID = 236,
        HERO_LEFT7_ID = 237,
        HERO_LEFT8_ID = 238,
        HERO_RITE1_ID = 239,
        HERO_RITE2_ID = 240,
        HERO_RITE3_ID = 241,
        HERO_RITE4_ID = 242,
        HERO_RITE5_ID = 243,
        HERO_RITE6_ID = 244,
        HERO_RITE7_ID = 245,
        HERO_RITE8_ID = 246,
        RES_LEFT1_ID = 247,
        RES_LEFT2_ID = 248,
        RES_LEFT3_ID = 249,
        RES_LEFT4_ID = 250,
        RES_LEFT5_ID = 251,
        RES_LEFT6_ID = 252,
        RES_LEFT7_ID = 253,
        RES_LEFT8_ID = 254,
        RES_RITE1_ID = 255,
        RES_RITE2_ID = 256,
        RES_RITE3_ID = 257,
        RES_RITE4_ID = 258,
        RES_RITE5_ID = 259,
        RES_RITE6_ID = 260,
        RES_RITE7_ID = 261,
        RES_RITE8_ID = 262,
        HERO_POSITION_1_ID = 263,
        HERO_POSITION_2_ID = 264,
        HERO_POSITION_3_ID = 265,
        HERO_POSITION_4_ID = 266,
        HERO_POSITION_5_ID = 267,
        HERO_POSITION_6_ID = 268,
        HERO_POSITION_7_ID = 269,
        HERO_POSITION_8_ID = 270,

        const_create_map = 279,
        const_map_size_label = 280,
        const_small_map = 281,
        const_medium_map = 282,
        const_large_map = 283,
        const_huge_map = 284,
        const_map_levels = 285,
        // Three sizes more with ERA (era_maps.h), of the list and of a random map.
        FILTER_180_ID = 3000,
        FILTER_216_ID = 3001,
        FILTER_252_ID = 3002,
        const_180_map = 3003,
        const_216_map = 3004,
        const_252_map = 3005,
        const_human_positions_label = 286,
        const_1_human = 287,
        const_2_humans = 288,
        const_3_humans = 289,
        const_4_humans = 290,
        const_5_humans = 291,
        const_6_humans = 292,
        const_7_humans = 293,
        const_8_humans = 294,
        const_random_humans = 295,
        const_human_teams_label = 296,
        const_no_human_teams = 297,
        const_1_human_team = 298,
        const_2_human_teams = 299,
        const_3_human_teams = 300,
        const_4_human_teams = 301,
        const_5_human_teams = 302,
        const_6_human_teams = 303,
        const_7_human_teams = 304,
        const_random_human_teams = 305,
        const_computer_positions_label = 306,
        const_no_computers = 307,
        const_1_computer = 308,
        const_2_computers = 309,
        const_3_computers = 310,
        const_4_computers = 311,
        const_5_computers = 312,
        const_6_computers = 313,
        const_7_computers = 314,
        const_random_computers = 315,
        const_computer_teams_label = 316,
        const_no_computer_teams = 317,
        const_1_computer_team = 318,
        const_2_computer_teams = 319,
        const_3_computer_teams = 320,
        const_4_computer_teams = 321,
        const_5_computer_teams = 322,
        const_6_computer_teams = 323,
        const_random_computer_teams = 324,
        const_water_label = 325,
        const_no_water = 326,
        const_normal_water = 327,
        const_islands = 328,
        const_random_water = 329,
        const_monster_strength_label = 330,
        const_weak_monsters = 331,
        const_normal_monsters = 332,
        const_strong_monsters = 333,
        const_random_monsters = 334,
        const_show_saved_random_maps = 335,
        SLIDER_CHATWINDOW_ID = 336,
        SLIDER_FILEMENU_ID = 337,
        SLIDER_DURATION_ID = 338,
        PLAYER_HANDICAP_HEADER_ID = 339,
        TURN_DURATION_HEADER_ID = 340,
        STARTING_TOWN_HEADER_ID = 341,
        STARTING_TOWN_HEADER_W_CONFLUX_ID = 342,
        STARTING_HERO_HEADER_ID = 343,
        STARTING_BONUS_HEADER_ID = 344,
        HELP_END = STARTING_BONUS_HEADER_ID,
        HERO_SETTING_1_ID = 345,
        HERO_SETTING_2_ID = 346,
        HERO_SETTING_3_ID = 347,
        HERO_SETTING_4_ID = 348,
        HERO_SETTING_5_ID = 349,
        HERO_SETTING_6_ID = 350,
        HERO_SETTING_7_ID = 351,
        HERO_SETTING_8_ID = 352,
        PLAYER_NAME_EDIT_1 = 353,
        PLAYER_NAME_EDIT_2 = 354,
        PLAYER_NAME_EDIT_3 = 355,
        PLAYER_NAME_EDIT_4 = 356,
        PLAYER_NAME_EDIT_5 = 357,
        PLAYER_NAME_EDIT_6 = 358,
        PLAYER_NAME_EDIT_7 = 359,
        PLAYER_NAME_EDIT_8 = 360,
        NEW_LOAD_SAVE_TEXT_ID = 361,
        FACE_ID_1 = 362,
        FACE_ID_2 = 363,
        FACE_ID_3 = 364,
        FACE_ID_4 = 365,
        FACE_ID_5 = 366,
        FACE_ID_6 = 367,
        FACE_ID_7 = 368,
        FACE_ID_8 = 369,
        TOWN_ID_1 = 370,
        TOWN_ID_2 = 371,
        TOWN_ID_3 = 372,
        TOWN_ID_4 = 373,
        TOWN_ID_5 = 374,
        TOWN_ID_6 = 375,
        TOWN_ID_7 = 376,
        TOWN_ID_8 = 377,
        BONUS_ID_1 = 378,
        BONUS_ID_2 = 379,
        BONUS_ID_3 = 380,
        BONUS_ID_4 = 381,
        BONUS_ID_5 = 382,
        BONUS_ID_6 = 383,
        BONUS_ID_7 = 384,
        BONUS_ID_8 = 385,
        ENEMY_TEXT_ID = 386,
        FLAG_RCLICK_ID = 387,
        SAVE_GAME_STRIP = 388,
        SSW_CHAT_SLIDER_BACKGROUND = 389,
        SSW_CODE_PAGE = 390,

        // The HD edition's random map panel (HasHDRandomMapPanel).
        RMG_TEMPLATE_BACKGROUND_ID = 7000,
        RMG_TEMPLATE_BOX_ID = 7001,
        RMG_TEMPLATE_TEXT_ID = 7002,
        RMG_TEMPLATE_LABEL_ID = 7003,
        RMG_TEAMS_LABEL_ID = 7004,
        RMG_TEAMS_SETUP_ID = 7005,
        RMG_ROADS_LABEL_ID = 7006,
        RMG_DIRT_ROADS_ID = 7007,
        RMG_GRAVEL_ROADS_ID = 7008,
        RMG_COBBLESTONE_ROADS_ID = 7009,
        RMG_DIRT_PICTURE_ID = 7010,
        RMG_GRAVEL_PICTURE_ID = 7011,
        RMG_COBBLESTONE_PICTURE_ID = 7012,
        RMG_TEMPLATE_HOTSPOT_ID = 7013,
        RMG_FIRST_HD_ID = RMG_TEMPLATE_BACKGROUND_ID,
        RMG_LAST_HD_ID = RMG_TEMPLATE_HOTSPOT_ID
    };
    enum { NWIDGETS = 111 };

    // Go reads gameVersion for the setup message.
    friend class CNewPlayerUpdateProc;
    u32 clickTime;
    bool loadGameMode;
    bool saveGameMode;
    // SortMaps selects m_randomMapHeaders when this flag is set.
    bool m_randomMapMode;
    i32 textIndex;  // clicked file row or -1
    // Update draws the format, victory and loss strips at x = 91, 309, 342.
    CSprite* m_versionIcon;
    CSprite* VictoryIcon;
    CSprite* LossIcon;
    // DrawHeroAdvancedOption uses two frames per town and takes the
    // drawing dimensions from the first flag and first hero portrait.
    // It draws randomTown with the size of randomHero.
    CSprite* TownPix;
    CSprite* Resource;
    CSprite* heroSpecificAbility;
    Bitmap816* GoldBox;
    Bitmap816* Flags[kNumPlayers];  // adopflg%c.pcx
    Bitmap816* Panels[kNumPlayers];  // adop_cpnl.pcx
    // Retail bug: the constructor writes the random portrait one past
    // HeroPix, into randomTownQuestion. The destructor releases that
    // same extra entry through HeroPix.
    Bitmap816* HeroPix[kNumHeroPortraits];
    Bitmap816* randomTownQuestion;
    Bitmap816* randomHeroQuestion;
    Bitmap816* randomTown;
    Bitmap816* randomHero;
    // No Windows access has been found.
    Bitmap816* noDice;
    Bitmap816* noHero;
    bool sortDirection;
    i32 currentIndex;  // top visible file row
    i32 currentMap;
    i32 durationIndex;
    bool inAdvancedOptions;
    bool inScenarioOptions;
    // setup_random_map and turn_off_random_map show and hide the pane.
    bool m_inRandomMapOptions;
    // CNewSetupInfoMsg carries this selection independently of the visible
    // pane. UpdateGameVars uses m_localHeader for a generated map.
    bool m_randomMapSelected;
    textEntryWidget* saveGameEdit;
    u8 mode;
    CNewPlayerUpdateMan* pNewPlayerUpdateMan;
    // The window owns the generated map header in place.
    GameSelectionHeadersStruct m_localHeader;
    // Sorting and the size filter apply to one list at a time.
    //
    //     maps or saves     -> m_fileHeaders       -+
    //                                              +-> SelectionHeaders
    //     saved random maps -> m_randomMapHeaders -+
    //
    // A newly generated map uses m_localHeader instead.
    std::vector<GameSelectionHeadersStruct> m_fileHeaders;
    std::vector<GameSelectionHeadersStruct> m_randomMapHeaders;
    std::vector<GameSelectionHeadersStruct> SelectionHeaders;
    // The selected row supplies the per-seat alignments.
    GameSelectionHeadersStruct* m_currentHeader;
    CNetPlayerHandler netPlayerHandler;

private:
    bool receivedMaps;
    slider* chatSlider;
    slider* fileSlider;
    slider* durationSlider;
    slider* nameSlider;
    textWidget* chatWidget;
    // UpdateNameLists builds two columns of four names each.
    textWidget* nameList1;
    textWidget* nameList2;
    bool mapChanged;
    u8 readingMaps;

    // The selection window supplies its own chat editor.
    CChatEdit* chatEdit;
    i32 sortWhich;

public:
    // Zero admits all map sizes.
    i32 filterSize;
    enum { ALL_MAP_SIZES = 0 };

private:
    // A new host resets this before opening the scenario options.
    bool scenarioOptionsStarted;
    bool chatShowing;
    textButton* chatToggle;  // switches between Show Chat and Hide Chat
    bool receivingMaps;  // cleared after the last header

    CSaveScreen* flagBack;
    char gameVersion[LOBBY_VERSION_SIZE];  // product version for OnBadVersionMsg
    CSingleSelectionNetMsgHandler netMsgHandler;

public:
    // Recalculate the features shared by all seated humans whenever
    // someone joins or leaves.
    t_install_level m_commonInstallLevel;
    i32 m_townHeadingId;

    // The monster buttons use 0, 1, 2 for weak, normal and strong.
    enum { RANDOM_MONSTER_STRENGTH = -1 };

    // CNewSetupInfoMsg sends these eight settings in order. A zero
    // team count gives each player a separate team. Random settings
    // use -1 for counts and monster strength, and 3 for water.
    i32 m_mapSize;              // MAP_DIMENSION_*
    i32 m_mapLevels;            // 1 or 2
    i32 m_humanPlayerCount;
    i32 m_humanTeamCount;
    i32 m_computerPlayerCount;
    i32 m_computerTeamCount;
    i32 m_waterContent;
    i32 m_monsterStrength;

    // Each button row ends in a random choice. Some counts are
    // disabled when a different row leaves too few players.
    //
    //     human players       1  2  3  4  5  6  7  8  ?
    //     human teams         0  1  2  3  4  5  6  7  ?
    //     computer players    0  1  2  3  4  5  6  7  ?
    //     computer teams      0  1  2  3  4  5  6  ?
    //     water               none    normal   islands   ?
    //     monsters            weak    normal   strong    ?
    button* m_humanPlayerButtons[const_random_humans - const_1_human + 1];
    button* m_humanTeamButtons[const_random_human_teams - const_no_human_teams + 1];
    button* m_computerPlayerButtons[const_random_computers - const_no_computers + 1];
    button* m_computerTeamButtons[const_random_computer_teams - const_no_computer_teams + 1];
    button* m_waterContentButtons[const_random_water - const_no_water + 1];
    button* m_monsterStrengthButtons[const_random_monsters - const_weak_monsters + 1];

    // Chat replaces the selected map description.
    type_text_scroller* m_descriptionWidget;
    // The letters of a scenario that does not name its language.
    textButton* m_codePageButton;
    TArrowButtons m_arrowButtons;

    Era::MapSelection m_selection;
    i32 m_sizeFrames;
    bool m_moreSizes;
    button* sizeButton(i32 x, i32 xWithMods, i32 widthWithMods, i32 y, i32 id, const char* picture) const;
    bool canPickForComputers() const;

    TSingleSelectionWindow(i32 gameMode);
    virtual ~TSingleSelectionWindow();
    virtual void DoModal(bool fade);
    // Fill in the name HD+ proposes for a hot-seat game's first save.
    void ProposeHotSeatSaveName();
    void UpdatePlayerPositions(bool updateCurPlayer);
    virtual i32 WindowHandler(message& msg);
    void OnChatWindowSlider(i32 newIndex);
    void OnDurationSlider(i32 newIndex);
    void OnFileMenuSlider(i32 newIndex);
    void OnNameSlider(i32 newIndex);
    void UpdateAllyEnemyFlags(bool update);

private:
    virtual bool ProcessRightSelect(i32 id);

protected:
    using CAdvPopup::OnWidgetDeselect;

public:
    virtual i32 ExitDialog(message& msg);
    i32 Update();
    // The scenario whose header the game holds.
    TMapOfText get_current_map() const;
    const char* GetMapName(i32 which);
    const char* GetFileName(i32 which);
    void DrawBasicMapInfo();
    bool OnGameTransmitInitMsg(CNetMsg* pNetMsg);
    void updateRandomMapOptionWidgets();

private:
    void update_random_map();
    void select_map_size(i32 size);
    void show_map_size(i32 size);
    void show_random_map_size();
    bool filter_shows(i32 size) const;
    void show_saved_random_maps();

public:
    void SetupSecondMenu();
    void RestoreFirstMenu();
    // Reseat human players after refreshing the slot attributes.
    void SetHumanSlot();
    bool HandleNetMsg(CNetMsg* pNetMsg, bool& cancel);
    void OnSortMaps(i32 how);
    void update_code_page();
    void next_code_page();
    bool OnBeginGame();
    void OnPlayerPosClick(i32 pos);
    i32 GetThisPlayerGamePos();
    void SetDifficultyHiLite();
    i32 OnWidgetDeselect(message& msg, bool& bExitFlag,
                         bool remoteClick);
    bool CanChooseTown(i32 gamePos);
    bool CanChooseHero(i32 gamePos);
    bool HasMultipleTowns(i32 gamePos);
    THeroID GetDisplayFace(i32 gamePos);
    THeroID GetHeroInPos(i32 gamePos);
    TTownType GetDisplayTown(i32 gamePos);
    const char* GetHeroName(i32 gamePos);
    void OnNameChange(i32 gamePos, const char* newName);
    void UpdateNames();
    bool HighlightFile(char* filename);
    void OnNameClick(i32 pos);
    bool IsVersionCompatible(const char* otherVersion);

private:
    bool make_random_map(const char* name, const std::string& mapName);

public:
    bool OnNewSetupInfoMsg(CNetMsg* pNetMsg);
    void SetCurrentMap(i32 map, bool bUpdate);
    // The position is the seat's row in the pane; the automatic one is
    // found with CalcPosition.
    enum { SEAT_POSITION_AUTOMATIC = -1 };
    void DrawHeroAdvancedOption(i32 playerPos, bool update,
                                i32 position);
    void OnDeleteFile();
    bool SetNewPlayerSlot(u32 dpid);
    bool OnNewPlayerMsg(CNetMsg* pNetMsg);
    bool OnPlayerDroppedMsg(CNetMsg* pNetMsg);
    bool OnNewMapHeaderInfo(CNetMsg* pNetMsg);
    bool OnGameHeaderInfoInitMsg(CNetMsg* pNetMsg);
    void receive_map_list(CNetMsg* netMsg);
    void MakeHeroFilter(const THeroID* remembered = NULL);
    void SortMaps(i32 how, bool sendSortMsg, bool bUpdate);
    bool OnSetAsHostMsg(CNetMsg* pNetMsg);
    bool OnGameHeaderInfoMsg(CNetMsg* pNetMsg);
    bool OnGameHeaderInfoEndMsg(CNetMsg* pNetMsg);
    bool OnScrollMsg(CNetMsg* pNetMsg);
    bool OnBadVersionMsg(CNetMsg* pNetMsg);
    void SendChat(u32 dpid, const char* cChat);
    void ReceiveChat(u32 dpid, char* cChat,
                     bool inPopup);
    void DisplayChat();
    void OnRequestHeroFaceMsg(CNetMsg* pNetMsg,
                              bool inPopup);
    void OnRequestHeroFaceReplyMsg(CNetMsg* pNetMsg,
                                   bool inPopup);
    void OnPingMsg(CNetMsg* pNetMsg);
    void OnPingResponseMsg(CNetMsg* pNetMsg, bool inPopup);
    void GetHeroFace(i32 which, CNetPlayerHandlerPlayer* pPlayer);
    void OnSetAGRMsg(CNetMsg* pNetMsg, bool inPopup);
    void OnNewHostMsg(CNetMsg* pNetMsg);
    void OnUpdatePlayerPosMsg(CNetMsg* pNetMsg);
    void CheckFaces();
    bool OnMapFileNameMsg(CNetMsg* pNetMsg);
    bool OnHeaderConfirmMsg(CNetMsg* pNetMsg);
    bool OnReqHeaderConfirmMsg(CNetMsg* pNetMsg);
    bool OnMapHeaderRequestMsg(CNetMsg* pNetMsg);
    bool CheckMissingHeaders(u32 dpidHost);
    void TurnOffScenarioOptions();
    void TurnOffAdvancedOptions();
    bool OnClickMsg(CNetMsg* pNetMsg);
    void TurnChatOn(bool update);
    void TurnChatOff(bool update);
    void OnTownUpdateMsg(CNetMsg* pNetMsg, bool inPopup);
    void UpdateNameLists();
    void UpdateTown(i32 pos, TTownType town, bool inPopup);
    void add_new_player(CNetPlayerInfo* playerInfo);
    void remove_player(u32 dpid);
    void SetupLoadGameMode();
    void SetupNewGameMode();
    // Give a seat the town or hero its player picked (eTownNeutral or
    // DEFAULT_HERO_INDEX for random) and tell the other players, as the
    // seat's arrows do. A hero another seat has gives the random one.
    void TakeTown(i32 pos, TTownType town);
    void TakeHero(i32 pos, i32 heroIndex);
    // Whether another seat, a human's or a computer's, has the hero.
    bool HasOtherSeatHero(i32 pos, THeroID heroId);
    t_install_level calc_max_common_install_level() const;
    // Apply the selected header and game setup after transfer.
    void UpdateGameVars();
    void restoreSelection();
    bool BeginSavedGame();
    bool BeginNewGame();
    void UpdateMainWindow();
    i32 GetFileSpecNbr();

private:
    const char* get_file_directory() const;

public:
    std::vector<GameSelectionHeadersStruct>& get_header_list();
    void GetHeaders(std::vector<GameSelectionHeadersStruct>& headers);
    void setMapHeaders(
        std::vector<GameSelectionHeadersStruct>* list);
    i32 GetHeader(const char* dir, const char* cFilename,
                  GameSelectionHeadersStruct* pHeader);
    void SetupScenarioOptions(bool randomMaps);
    void SetupAdvancedOptions();
    void setup_random_map();
    void create_random_map_widgets();
    bool SendPlayerPositions(u32 dpidTo);
    bool SendSetupInfo(u32 dpid);
    bool IsHost();
    void SendPlayerFaces();
    bool IsMultiPlayer();
    void ShowWidget(i32 id);
    void turn_off_random_map();
    i32 CalcPosition(i32 playerPos);

private:
    void update_game_vars(GameSelectionHeadersStruct& header);
    void set_random_header();
    void SetFilter(i32 size);
    CNetPlayerHandlerPlayer* GetThisPlayer();

    // The HD edition's folders. The scenario list and the saved-game
    // lists show the folders inside the folder they list as rows, and a
    // click on one lists that folder instead:
    //
    //     maps\               m_folder ""            [Campaigns]
    //     maps\Campaigns      m_folder "Campaigns"   [..]  [Old]  maps
    //     maps\Campaigns\Old  m_folder "Campaigns\Old"
    //
    // The rows of the folders lead the list and end it when it is sorted
    // the other way; the size filter keeps them.
    bool ShowsFolders() const;
    // The folder listed, relative to the game directory.
    std::string GetFolderPath() const;
    bool IsFolderRow(i32 row) const;
    void ListFolders();
    void SetUpFolderRows();
    void FillSelectionList();
    void EnterFolder(const std::string& name);
    // The row each folder had selected, for the rest of the session.
    void RememberRow();
    i32 RememberedRow() const;
    void RememberGameChoices();
    void RestoreRandomMapChoices();
    // HD's town and hero picker for a seat; false when the seat has
    // nothing to pick or is not the player's.
    bool PickTownOrHero(i32 pos, i32 mouseY);
    void SaveGameBegin();
    // With HD+ the seats of the computer players of a new random map have
    // the arrows for the hero too. (HD's host has them in a network game as
    // well; not done.)
    bool PicksComputerHeroes() const;
    // The towns, heroes and bonuses chosen for the computer players of a
    // new random map come back when Advanced Options open again.
    void RememberComputerChoices();
    void RestoreComputerChoices();
    // Whether the hero arrows pass over the hero for the seat's player.
    bool SkipsHero(CNetPlayerHandlerPlayer* player, i32 heroIndex);
    // HD+'s new map from the last random map's set-up, made by a window
    // that is never shown.
    bool Regenerate();
    friend bool RegenerateRandomMap();
    bool m_regenerating;
    void DrawFolderRow(Bitmap16Bit* view, i32 visibleRow,
                       const GameSelectionHeadersStruct& row, bool selected);

    std::string m_folder;
    std::vector<GameSelectionHeadersStruct> m_folderRows;
    // The folder rows' strip and icon (FM_DirBk.bmp, FM_Dir.bmp), when
    // the HD data has them.
    Bitmap816* m_folderStrip;
    Bitmap816* m_folderIcon;

    // The window is HD's 766 x 591 popup, drawn on the picture
    // hd_gselp.pcx with the game's backdrop showing through it.
    bool m_hdLayout;

    // The HD edition's random map panel: a template row above the map
    // size, the computer players where the human teams were, then the
    // team set-up and the road types in place of both team rows:
    //
    //     y  55   Template: [ Jebus Cross (4p; M - XL+U) v]
    //        81   map size S M L XL, underground
    //       133   human or computer players 1..8 ?
    //       199   computer only players 0..7 ?
    //       265   Team Alignments [Setup...]
    //       331   Road Type [x] dirt [x] gravel [x] cobblestone
    //       398   water, monsters as before
    bool HasHDRandomMapPanel() const;
    // The template chosen gives a mirrored map (rmg_mirror.h). HD+ pairs
    // the seats from then on, even while the list shows other scenarios.
    bool HasMirrorTemplate() const;
    bool IgnoredByMirrorTemplate(i32 buttonId) const;
    void PairRandomMapPlayers();
    void StepTwinSeat(const message& msg, i32 seat);
    void CreateHDRandomMapWidgets();
    void ShowHDRandomMapWidgets(bool show);
    bool RandomMapIslands() const;
    void UpdateTemplateText(bool draw);
    void ChooseTemplate();
    void SetupTeams();
    void ToggleRoadType(i32 road);
    // Keep the map's size and player counts within what the template
    // allows; with adjustPlayers also the player counts.
    void FitRandomMapToTemplate(bool adjustPlayers);
    // The team of each colour, every player alone each time the window
    // opens.
    u8 m_teamOfColour[kNumPlayers];
};

// SaveGame uses an empty filename to detect cancellation. A committed
// save sets bFreshSave and uses suffix for the game or campaign extension.
extern char saved_game_filename[];
// The name the save dialog proposes: the last save, or the release's default.
extern char lastSaveName[260];
// The folder of GAMES the save window showed, relative to GAMES; empty
// for GAMES itself.
extern char saved_game_folder[];
// Whether the player has named a save since the adventure map opened.
extern bool g_saveNamed;

// HD+'s restart of a newly generated random map, in single player and hot
// seat: System Options' Restart offers the same map again or a new map
// from the same set-up. (In a network game HD offers it only to games
// started from its online lobby; not done.)
bool RandomMapRestartOffered();
// Ask which; false when the player cancels.
bool AskRandomMapRestart();
// The restart command then makes a new map instead of restarting.
bool RandomMapRegenerationRequested();
bool RegenerateRandomMap();
extern char suffix[];
extern i32 bFreshSave;

#endif
