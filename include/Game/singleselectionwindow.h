#ifndef HOMM3_SINGLESELECTIONWINDOW_H
#define HOMM3_SINGLESELECTIONWINDOW_H

#include "platform_file_time.h"

#include <vector>

#include "advmgr_popup.h"
#include "game.h"
#include "netplayer.h"
#include "remote.h"
#include "rmg_request.h"
#include "town.h"

const char* GetResourceBonusCaption(int townType);
const char* GetResourceBonusDescription(int townType);

enum ESortMapsColumn {
    SORT_MAPS_BY_NAME = 0,
    SORT_MAPS_BY_SIZE = 1,
    SORT_MAPS_BY_VERSION = 2,
    SORT_MAPS_BY_PLAYERS = 3,
    SORT_MAPS_BY_VICTORY = 4,
    SORT_MAPS_BY_LOSS = 5
};

// field_18A0[6] selects one of the first three filter buttons; the fourth
// button is the aggregate choice.
enum EScenarioFilterCategory {
    SCENARIO_FILTER_CATEGORY_ANY = 3
};

// Constructor-only domains. The context values are intentionally ordinal
// until the gpVideoGameState owner supplies names.
enum ESingleSelectionGameMode {
    SINGLE_SELECTION_LOAD_GAME = 1,
    SINGLE_SELECTION_SAVE_GAME = 2
};

enum ESingleSelectionLaunchContext {
    SINGLE_SELECTION_LAUNCHED_FROM_CAMPAIGN = 101
};

// One queued header re-request (CMapHeaderRequestMsg's payload pair);
// CNewPlayerUpdateProc::HandleRequests drains a vector of these.
struct SHeaderRequest {
public:
    unsigned char m_flag;
    int m_number;
};

// Forward-declared for TSingleSelectionWindow's slider members; the full
// layouts stay in the private header so this public header's include
// closure is unchanged for advmgr/townmgr.
class slider;
class Bitmap816;
class CSaveScreen;
class CSprite;
class textEntryWidget;
class CNewPlayerUpdateMan;
class CChatWidget;
class textWidget;
class type_text_scroller;
class textButton;
class button;
struct GameSelectionHeadersStruct;

// Difficulty mirror, teardown mode and constructor headings.
extern int lastDiff;

// Shared selection/scenario presentation tables.
extern const char* TurnDurations[11];
extern unsigned long difficultyRating[5];

// type_map_creation_bar and its abstract base now live in
// singleselectionpopups.h.

std::string getRandomMapName();

// One cached map/save header row of the file list. Only the stride is
// modeled.
struct GameSelectionHeadersStruct {
public:
    NewSMapHeader m_header;
    SGameSetupOptions m_setup;
    // Complete relocates the band and uses SavedGameHeader::humanPlayer
    // for the live restore path. No Complete producer of this legacy band
    // has been located.
    int m_wasHuman[kNumPlayers];
    // The selected row copies this complete 156-byte band to the game's
    // per-hero availability array before assigning the map header.
    unsigned char m_heroAvailability[kNumHeroes];
    // The row's display title: the name getters return it for the
    // single-player list and the net-mode selected panel, and the name
    // comparator ranks it against the "autosave" prefix rule. Extent =
    // the ctor's first zero-fill.
    char m_title[0x5c9 - 0x58c];
    // Second ctor-zeroed text band (extent = the second fill).
    char m_description[0x6f6 - 0x5c9];
    FileTime m_fileTime;
    SavedGameHeader m_saved;

    GameSelectionHeadersStruct()
    {
        memset(m_title, 0, sizeof(m_title));
        memset(m_description, 0, sizeof(m_description));
        m_setup.difficulty = 1;
    }

    bool read(TAbstractFile* infile);
    bool write(TAbstractFile* outfile);

    // Both the copy ctor and operator= are IMPLICIT.
};

class CNetPlayerHandlerPlayer : public CNetPlayerInfo {
public:
    int m_heroIndex;
    int m_townIndex;

    int m_availableHeroesCount;
    int m_availableHeroes[16];
    int m_startBonusIndex;

    int m_playerPos;

    int m_color;
    signed char m_handicap;

    CNetPlayerHandlerPlayer()
    {
        m_heroIndex = -1;
        m_townIndex = -1;
        m_availableHeroesCount = 0;
        m_startBonusIndex = 3;
        m_playerPos = -1;
        m_color = -1;
        m_handicap = 0;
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
        m_playerPos = -1;
        m_townIndex = -1;
        m_heroIndex = -1;
    }

    void ResetAdvancedOptions()
    {
        m_townIndex = -1;
        m_playerPos = -1;
        m_heroIndex = -1;
    }
};

class CNetPlayerHandler {
public:
    CNetPlayerHandlerPlayer m_humanPlayers[kNumPlayers];

    CNetPlayerHandlerPlayer m_computerPlayers[kNumPlayers];

    int m_playerPos;
    int m_playersCount;
    int m_unused;
    int m_assignedPos;

    CNetPlayerHandler();
    int GetNetPos(unsigned long dpid);
    int GetGamePos(unsigned long dpid);
    bool DeletePlayer(unsigned long dpid);
    CNetPlayerHandlerPlayer* GetPlayerInPos(int pos);
    CNetPlayerHandlerPlayer* GetCompPlayerInPos(int pos);
    CNetPlayerHandlerPlayer* GetPlayer(unsigned long dpid);
    bool IsFaceTaken(int face, int exclude);
    bool AddNewPlayer(CNetPlayerInfo* pNetPlayer);
    bool PlayerExists(unsigned long dpid);
    bool SetNextPlayer(int pos);
    bool SetComputer(int pos);
    int GetUnassignedPlayerPos();
    int GetPlayerCount(bool assignedOnly);
};

// The class is embedded by value below. DC0x14515a likewise calls
// CNetMsgHandler's constructor directly.
class CSingleSelectionNetMsgHandler : public CNetMsgHandler {
public:
    CSingleSelectionNetMsgHandler();
    virtual CNetMsg* CheckHandleNet(bool inPopup,
                                    bool* msgReceived);
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg);

    bool m_wasCompressed;  // native GetRemoteData bool* output contract.
};

struct RandomMapOptions {
    int m_mapSize;              // MAP_DIMENSION_*
    int m_mapLevels;            // 1 or 2
    int m_humanPlayerCount;
    int m_humanTeamCount;       // capped by the human player count
    int m_computerPlayerCount;  // capped by 8 - human players
    int m_computerTeamCount;    // capped by the computer player count
    int m_waterContent;         // ERmgWaterContent, widgets 0x146..0x149
    int m_monsterStrength;      // widgets 0x14b..0x14e
};

// The game-selection megawindow.
class TSingleSelectionWindow : public CAdvPopup {
public:
    enum EOtherWidgetIDs {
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
        CHAT_TEXT_ID = 179,
        CHAT_ENTRY_ID = 180,
        CHAT_PLUG_ID = 181,
        CHAT_PLAYER_ID = 182,
        BEGIN_ID = 186,
        BACK_ID = 188,
        SORT_NUMBER_ID = 190,
        SORT_SIZE_ID = 191,
        SSW_SORT_VERSION = 192,
        SORT_ALPHA_ID = 193,
        SORT_VICTORY_ID = 194,
        SORT_LOSS_ID = 195,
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
        SSW_GENERATE_RANDOM_MAP = 279,
        // The random-map pane (createRandomMapOptionWidgets): map size,
        // underground, then the human/human-team/computer/computer-team counts
        // (each with a trailing random button), water, monster strength and the
        // generated-map list button. The 306 label is the computer row's caption.
        SSW_RANDOM_MAP_SIZE_LABEL = 280,
        SSW_RANDOM_MAP_SIZE_SMALL = 281,
        SSW_RANDOM_MAP_SIZE_MEDIUM = 282,
        SSW_RANDOM_MAP_SIZE_LARGE = 283,
        SSW_RANDOM_MAP_SIZE_XLARGE = 284,
        SSW_RANDOM_MAP_UNDERGROUND = 285,
        SSW_RANDOM_MAP_HUMANS_LABEL = 286,
        SSW_RANDOM_MAP_HUMANS_FIRST = 287,
        SSW_RANDOM_MAP_HUMANS_2 = 288,
        SSW_RANDOM_MAP_HUMANS_3 = 289,
        SSW_RANDOM_MAP_HUMANS_4 = 290,
        SSW_RANDOM_MAP_HUMANS_5 = 291,
        SSW_RANDOM_MAP_HUMANS_6 = 292,
        SSW_RANDOM_MAP_HUMANS_7 = 293,
        SSW_RANDOM_MAP_HUMANS_LAST = 294,
        SSW_RANDOM_MAP_HUMANS_ANY = 295,
        SSW_RANDOM_MAP_HUMAN_TEAMS_LABEL = 296,
        SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST = 297,
        SSW_RANDOM_MAP_HUMAN_TEAMS_1 = 298,
        SSW_RANDOM_MAP_HUMAN_TEAMS_2 = 299,
        SSW_RANDOM_MAP_HUMAN_TEAMS_3 = 300,
        SSW_RANDOM_MAP_HUMAN_TEAMS_4 = 301,
        SSW_RANDOM_MAP_HUMAN_TEAMS_5 = 302,
        SSW_RANDOM_MAP_HUMAN_TEAMS_6 = 303,
        SSW_RANDOM_MAP_HUMAN_TEAMS_LAST = 304,
        SSW_RANDOM_MAP_HUMAN_TEAMS_ANY = 305,
        SSW_RANDOM_MAP_COMPUTERS_LABEL = 306,
        SSW_RANDOM_MAP_COMPUTERS_FIRST = 307,
        SSW_RANDOM_MAP_COMPUTERS_1 = 308,
        SSW_RANDOM_MAP_COMPUTERS_2 = 309,
        SSW_RANDOM_MAP_COMPUTERS_3 = 310,
        SSW_RANDOM_MAP_COMPUTERS_4 = 311,
        SSW_RANDOM_MAP_COMPUTERS_5 = 312,
        SSW_RANDOM_MAP_COMPUTERS_6 = 313,
        SSW_RANDOM_MAP_COMPUTERS_LAST = 314,
        SSW_RANDOM_MAP_COMPUTERS_ANY = 315,
        SSW_RANDOM_MAP_COMPUTER_TEAMS_LABEL = 316,
        SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST = 317,
        SSW_RANDOM_MAP_COMPUTER_TEAMS_1 = 318,
        SSW_RANDOM_MAP_COMPUTER_TEAMS_2 = 319,
        SSW_RANDOM_MAP_COMPUTER_TEAMS_3 = 320,
        SSW_RANDOM_MAP_COMPUTER_TEAMS_4 = 321,
        SSW_RANDOM_MAP_COMPUTER_TEAMS_5 = 322,
        SSW_RANDOM_MAP_COMPUTER_TEAMS_LAST = 323,
        SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY = 324,
        SSW_RANDOM_MAP_WATER_LABEL = 325,
        SSW_RANDOM_MAP_WATER_FIRST = 326,
        SSW_RANDOM_MAP_WATER_NORMAL = 327,
        SSW_RANDOM_MAP_WATER_ISLANDS = 328,
        SSW_RANDOM_MAP_WATER_LAST = 329,
        SSW_RANDOM_MAP_MONSTERS_LABEL = 330,
        SSW_RANDOM_MAP_MONSTERS_FIRST = 331,
        SSW_RANDOM_MAP_MONSTERS_NORMAL = 332,
        SSW_RANDOM_MAP_MONSTERS_LAST = 333,
        SSW_RANDOM_MAP_MONSTERS_ANY = 334,
        SSW_SHOW_RANDOM_MAPS = 335,
        SLIDER_CHATWINDOW_ID = 336,
        SLIDER_FILEMENU_ID = 337,
        SLIDER_DURATION_ID = 338,
        PLAYER_HANDICAP_HEADER_ID = 339,
        TURN_DURATION_HEADER_ID = 340,
        STARTING_HERO_HEADER_ID = 343,
        STARTING_BONUS_HEADER_ID = 344,
        HERO_SETTING_1_ID = 345,
        HERO_SETTING_2_ID = 346,
        HERO_SETTING_3_ID = 347,
        HERO_SETTING_4_ID = 348,
        HERO_SETTING_5_ID = 349,
        HERO_SETTING_6_ID = 350,
        HERO_SETTING_7_ID = 351,
        HERO_SETTING_8_ID = 352,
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
        SSW_CHAT_SLIDER_BACKGROUND = 389
    };
    friend class CNewPlayerUpdateProc;
    unsigned long clickTime;
    bool loadMode;
    bool saveGameMode;
    // Third mode byte of the run: SortMaps sorts and refills from
    // m_randomMapHeaders when it is set, m_fileHeaders otherwise.
    // SetupScenarioOptions assigns its randomMaps argument to this byte.

    bool m_randomMapMode;

    int textIndex;  // selected/start row sentinel
    CSprite* m_versionIcon;
    CSprite* VictoryIcon;
    CSprite* LossIcon;
    CSprite* TownPix;
    CSprite* Resource;
    CSprite* heroSpecificAbility;
    char GoldBox[0x88 - 0x84];
    Bitmap816* Flags[kNumPlayers];
    Bitmap816* Panels[kNumPlayers];
    Bitmap816* HeroPix[kNumHeroPortraits + 1];
    char m_pad358[0x35c - 0x358];
    Bitmap816* randomTown;
    Bitmap816* randomHero;
    Bitmap816* noDice;
    Bitmap816* noHero;
    unsigned char sortDirection;
    // The dword access belongs to gGeneralText's string table, not this
    // window.
    int currentIndex;  // top visible file row
    int currentMap;
    int durationIndex;
    bool inAdvancedOptions;
    bool inScenarioOptions;
    // The third right-panel mode byte of the run: the scenario-filter
    // panel. Update gates the general-text 739/740 title pair and the
    // filter-widget refresh on it.
    bool m_inFilterOptions;
    // 0x37f: a setup byte the duration slider snapshots into
    // CNewSetupInfoMsg and OnNewSetupInfoMsg writes back.
    bool m_randomMapSelected;
    textEntryWidget* saveGameEdit;
    unsigned char mode;
    // alignment before the update-manager pointer.
    CNewPlayerUpdateMan* pNewPlayerUpdateMan;
    // The window's own scratch header row - 0x38c..0x1030 is exactly one 0xCA4
    // element. The 11.6KB ctor constructs it in place, and SetCurrentMap points
    // pCurrentHeader at it when m_randomMapSelected selects the setup-local row.
    GameSelectionHeadersStruct m_localHeader;
    // m_randomMapHeaders: the generated maps GetHeaders scans in
    // "random_maps" (getHeaderDirectory, m_randomMapMode). SortMaps sorts
    // one of the two by m_randomMapMode and refills SelectionHeaders from it
    // through the mapSizeFilter.

    std::vector<GameSelectionHeadersStruct> m_fileHeaders;
    std::vector<GameSelectionHeadersStruct> m_randomMapHeaders;

    std::vector<GameSelectionHeadersStruct> SelectionHeaders;
    // The header row of the currently selected map/save;
    // UpdatePlayerPositions reads the per-slot alignments through it.
    GameSelectionHeadersStruct* m_currentHeader;
    CNetPlayerHandler netPlayerHandler;

private:
    bool receivedMaps;

    // The window handler scrolls the file slider. On teardown, doModal resets
    // the duration slider to 11 (unlimited turns).
    slider* chatSlider;
    slider* fileSlider;
    slider* durationSlider;
    slider* nameSlider;
    textWidget* chatWidget;
    // The two 4-seat name columns: UpdateNameLists rebuilds their text
    // (virtual SetText, slot 13) and the TurnChat pair shows/hides them.
    textWidget* nameList1;
    textWidget* nameList2;
    bool mapChanged;
    unsigned char readingMaps;

    // Complete constructs CSingleSelectionChatEdit through the same base.
    CChatEdit* chatEdit;
    int sortWhich;

public:
    // The scenario size filter (0 = all, else an EMapDimension): SortMaps
    // admits a row into SelectionHeaders only when it is clear or equal to
    // the row's Size; SetFilter stores it.
    int filterSize;

private:
    bool scenarioOptionsStarted;
    bool chatShowing;  // , gates the 179 widget show

    // The show/hide-chat textButton whose label the TurnChat pair
    // rewrites from general-text rows 532/533.
    textButton* chatToggle;
    bool receivingMaps;  // , cleared on header-end

    CSaveScreen* flagBack;
    char gameVersion[20];
    CSingleSelectionNetMsgHandler netMsgHandler;

public:
    // The highest EGameContext all seated humans share. Construction seeds
    // it from the local g_installedGameContext; join/drop refresh it.
    int m_commonGameContext;
    // Advanced-options open/close shows/hides this same ID; the
    // player-position renderer places town controls in that column.
    int m_townHeadingId;

    // CNewSetupInfoMsg carries these eight dwords behind the
    // SGameSetupOptions copy, as flat fields copied one store at a time.
    // Every access uses a fixed field.
    RandomMapOptions m_randomMapOptions;
    button* m_humanPlayerButtons[SSW_RANDOM_MAP_HUMANS_ANY - SSW_RANDOM_MAP_HUMANS_FIRST + 1];  // ids 0x11f..0x127
    button* m_humanTeamButtons[SSW_RANDOM_MAP_HUMAN_TEAMS_ANY - SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 1];  // ids 0x129..0x131
    button* m_computerPlayerButtons[SSW_RANDOM_MAP_COMPUTERS_ANY - SSW_RANDOM_MAP_COMPUTERS_FIRST + 1];  // ids 0x133..0x13b
    button* m_computerTeamButtons[SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY - SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 1];  // ids 0x13d..0x144
    button* m_waterContentButtons[SSW_RANDOM_MAP_WATER_LAST - SSW_RANDOM_MAP_WATER_FIRST + 1];  // ids 0x146..0x149
    button* m_monsterStrengthButtons[SSW_RANDOM_MAP_MONSTERS_ANY - SSW_RANDOM_MAP_MONSTERS_FIRST + 1];  // ids 0x14b..0x14e

    // The widget the TurnChat pair shows with widget 105 when chat is OFF
    // and hides when it is ON, always addressed directly, never through
    // GetWidget.
    type_text_scroller* m_descriptionWidget;

    TSingleSelectionWindow(int gameMode);
    virtual ~TSingleSelectionWindow();
    virtual void DoModal(bool fade);
    void UpdatePlayerPositions(bool updateCurPlayer);
    virtual int WindowHandler(message& msg);
    void OnChatWindowSlider(int newIndex);
    void OnDurationSlider(int newIndex);
    void OnFileMenuSlider(int newIndex);
    void OnNameSlider(int newIndex);
    void UpdateAllyEnemyFlags(bool update);

private:
    virtual bool ProcessRightSelect(int id);

public:
    virtual int ExitDialog(message& msg);
    int Update();
    const char* GetMapName(int which);
    const char* GetFileName(int which);
    void DrawBasicMapInfo();
    bool OnGameTransmitInitMsg(CNetMsg* pNetMsg);
    void updateRandomMapOptionWidgets();
    void refreshRandomMapOptionWidgets();
    void toggleGeneratedMapList();
    void SetupSecondMenu();
    void RestoreFirstMenu();
    // re-seat the human players against the refreshed slot attributes.
    void SetHumanSlot();
    bool HandleNetMsg(CNetMsg* pNetMsg, bool& cancel);
    void OnSortMaps(int how);
    bool OnBeginGame();
    void OnPlayerPosClick(int pos);
    int GetThisPlayerGamePos();
    void SetDifficultyHiLite();
    int OnWidgetDeselect(message* msg, bool* bExitFlag,
                         bool remoteClick);
    bool CanChooseTown(int gamePos);
    bool CanChooseHero(int gamePos);
    bool HasMultipleTowns(int gamePos);
    int GetDisplayFace(int gamePos);
    int GetHeroInPos(int gamePos);
    TTownType GetDisplayTown(int gamePos);
    const char* GetHeroName(int gamePos);
    void OnNameChange(int gamePos, const char* newName);
    void UpdateNames();
    bool HighlightFile(char* filename);
    void OnNameClick(int pos);
    bool IsVersionCompatible(const char* otherVersion);
    bool generateRandomMap(const char* name);
    bool OnNewSetupInfoMsg(CNetMsg* pNetMsg);
    void SetCurrentMap(int map, bool bUpdate);
    void DrawHeroAdvancedOption(int playerPos, bool update,
                                int position);
    void OnDeleteFile();
    bool assignPlayerToOpenHumanSlot(unsigned long dpid);
    bool OnNewPlayerMsg(CNetMsg* pNetMsg);
    bool OnPlayerDroppedMsg(CNetMsg* pNetMsg);
    bool OnNewMapHeaderInfo(CNetMsg* pNetMsg);
    bool OnGameHeaderInfoInitMsg(CNetMsg* pNetMsg);
    void onGameHeaderInfoInitMsgEx(CNetMsg* netMsg);
    void MakeHeroFilter();
    void SortMaps(int how, bool sendSortMsg, bool bUpdate);
    bool OnSetAsHostMsg(CNetMsg* pNetMsg);
    bool OnGameHeaderInfoMsg(CNetMsg* pNetMsg);
    bool OnGameHeaderInfoEndMsg(CNetMsg* pNetMsg);
    bool OnScrollMsg(CNetMsg* pNetMsg);
    bool OnBadVersionMsg(CNetMsg* pNetMsg);
    void SetFilter(int size);
    void SendChat(unsigned long dpid, const char* cChat);
    void ReceiveChat(unsigned long dpid, char* cChat,
                     bool inPopup);
    void DisplayChat();
    void OnRequestHeroFaceMsg(CNetMsg* pNetMsg,
                              bool inPopup);
    void OnRequestHeroFaceReplyMsg(CNetMsg* pNetMsg,
                                   bool inPopup);
    void OnPingMsg(CNetMsg* pNetMsg);
    void OnPingResponseMsg(CNetMsg* pNetMsg, bool inPopup);
    void GetHeroFace(int which, CNetPlayerHandlerPlayer* pPlayer);
    void OnSetAGRMsg(CNetMsg* pNetMsg, bool inPopup);
    void OnNewHostMsg(CNetMsg* pNetMsg);
    void OnUpdatePlayerPosMsg(CNetMsg* pNetMsg);
    void CheckFaces();
    bool OnMapFileNameMsg(CNetMsg* pNetMsg);
    bool OnHeaderConfirmMsg(CNetMsg* pNetMsg);
    bool OnReqHeaderConfirmMsg(CNetMsg* pNetMsg);
    bool OnMapHeaderRequestMsg(CNetMsg* pNetMsg);
    bool CheckMissingHeaders(unsigned long dpidHost);
    void TurnOffScenarioOptions();
    void TurnOffAdvancedOptions();
    bool OnClickMsg(CNetMsg* pNetMsg);
    void TurnChatOn(bool update);
    void TurnChatOff(bool update);
    void OnTownUpdateMsg(CNetMsg* pNetMsg, bool inPopup);
    void UpdateNameLists();
    void UpdateTown(int pos, TTownType town, bool inPopup);
    void SetNewPlayerSlot(CNetPlayerInfo* playerInfo);
    void removePlayer(unsigned long dpid);
    void SetupLoadGameMode();
    void SetupNewGameMode();
    int getCommonGameVersion();
    // Copies the selected header's planes into gpGame. Called after the
    // header transfer completes.
    void UpdateGameVars();
    void applyHeaderToGame(GameSelectionHeadersStruct* header);
    bool BeginSavedGame();
    bool BeginNewGame();
    void UpdateMainWindow();
    // The disk header reader family around it, visible only to the
    // owning TU (the vectors gate): GetHeaders scans the picked
    // directory ("random_maps"/"games"/"maps" by mode) into the lists;
    // GetHeader fills one row's header temp from (dir, filename).
    int GetFileSpecNbr();
    char* getHeaderDirectory();
    std::vector<GameSelectionHeadersStruct>* getSourceHeaders();
    void GetHeaders(std::vector<GameSelectionHeadersStruct>* headers);
    void setMapHeaders(
        std::vector<GameSelectionHeadersStruct>* list);
    int GetHeader(char* dir, char* cFilename,
                  GameSelectionHeadersStruct* pHeader);
    void SetupScenarioOptions(bool randomMaps);
    void SetupAdvancedOptions();
    void toggleRandomMapOptions();
    void createRandomMapOptionWidgets();
    void rebuildRandomMapPlayerSetup();
    bool SendPlayerPositions(unsigned long dpidTo);
    bool SendSetupInfo(unsigned long dpid);
    bool IsHost();
    void SendPlayerFaces();
    bool IsMultiPlayer();
    void ShowWidget(int id);
    void hideRandomMapOptions();
    int CalcPosition(int playerPos);

private:
    CNetPlayerHandlerPlayer* GetThisPlayer();
};

extern char saved_game_filename[];
extern char suffix[];
extern int bFreshSave;

#endif
