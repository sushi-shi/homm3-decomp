#ifndef HOMM3_SINGLESELECTIONWINDOW_H
#define HOMM3_SINGLESELECTIONWINDOW_H

#include "va.h"
#include "platform_file_time.h"

#include <string.h>
#include <vector>

#include "advmgr_popup.h"
#include "game.h"
#include "heroid.h"
#include "playercount.h"
#include "remote.h"
#include "savegame.h"
#include "struct.h"
#include "town_type.h"
#include "videogamestate.h"

// The briefing saves the current game headers while showing a campaign.
extern game* saveHeader;
void BackupGameHeaders(game* dest, game* src);

const char* GetResourceBonusCaption(int townType);
const char* GetResourceBonusDescription(int townType);

// Dreamcast takes gameMode as an int. The two non-default commands
// enter the load and save setup branches in both Windows builds.
enum ESingleSelectionGameMode {
    SINGLE_SELECTION_LOAD_GAME = 1,
    SINGLE_SELECTION_SAVE_GAME = 2
};

// HeaderRequested queues a list selector and a row number. HandleRequests
// reads the flag at +0 and the row at +4 in each eight-byte request.
struct t_map_header_request {
public:
    bool m_randomMapList;
    int m_number;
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
extern const char* TurnDurations[11];
extern unsigned long difficultyRating[5];

// One cached map or saved-game header in the selection list.
//
// WindowHandler indexes rows at a stride of 0xca4. OnGameHeaderInfoInitMsg
// (0x58a440) constructs the map, setup and saved-game members at +0,
// +0x304 and +0x700, then clears both strings and sets the difficulty.
struct GameSelectionHeadersStruct {
public:
    NewSMapHeader m_header;  // +0x000
    SGameSetupOptions m_setup;  // +0x304
    // DC GetHeader (0x138b76) copies g_wasHuman to an eight-int array.
    // The corresponding band here is inferred from memberwise copies.
    // Complete restores the live flags from m_saved instead.
    int m_wasHuman[kNumPlayers];  // +0x4d0
    // Copied to the game before assigning the selected map header.
    unsigned char m_heroAvailability[kNumHeroes];  // +0x4f0
    // The scenario list sorts by title. Save and load modes compare
    // m_setup.cFilename, with autosaves first.
    char m_title[61];  // +0x58c
    char m_description[301];  // +0x5c9
    // The implicit assignment in OnMapFileNameMsg skips two alignment
    // bytes before FILETIME. Mac serializers 0x16e4d4 and 0x16e5d0 use
    // a fourteen-byte DateTimeRec at +0x6ba and m_saved at +0x6c8.
    FileTime m_fileTime;  // +0x6f8
    t_save_game_header m_saved;  // +0x700

    VA(0x00578E00, 0x25F)
    DC_ADDRESS(0x1474b8, 0xbc)
    DC_LOC(73, 8)
    GameSelectionHeadersStruct()
    {
        memset(m_title, 0, sizeof(m_title));
        memset(m_description, 0, sizeof(m_description));
        m_setup.difficulty = 1;
    }

    bool read(TAbstractFile* infile);
    bool write(TAbstractFile* outfile);

    // The implicit copy constructor and assignment operator also survive
    // out of line at 0x5904f0 and 0x578440.
};
SIZE(GameSelectionHeadersStruct, 0xCA4);

// DeletePlayer walks eight 0x7c-byte records and clears the network ID,
// hero, town and player position. Network and seat indices are independent.
class CNetPlayerHandlerPlayer : public CNetPlayerInfo {
public:
    int m_heroIndex;  // +0x20
    // UpdateTown writes this field and GetDisplayTown returns it. Both
    // use TTownType. The declaration itself is inferred.
    TTownType m_townType;  // +0x24

    int m_availableHeroesCount;  // +0x28
    THeroID m_availableHeroes[16];  // +0x2c
    int m_startBonusIndex;  // +0x6c

    int m_playerPos;  // +0x70

    // Fixed index in m_humanPlayers. SetNextPlayer changes m_playerPos
    // independently as a network player moves between seats.
    int m_netPos;  // +0x74
    // The constructor writes a byte and OnUpdatePlayerPosMsg sign-extends it.
    signed char m_handicap;  // +0x78

    VA(0x0057C790, 0x40)
    DC_ADDRESS(0x147574, 0x68)
    MAC_ADDRESS(0x16ed9c, 0x78)
    DC_LOC(108, 12)
    CNetPlayerHandlerPlayer()
    {
        m_heroIndex = -1;
        m_townType = eTownNeutral;
        m_availableHeroesCount = 0;
        m_startBonusIndex = NEW_MAP_BONUS_RANDOM;
        m_playerPos = -1;
        m_netPos = -1;
        m_handicap = NEW_MAP_HANDICAP_NONE;
        memset(m_availableHeroes, 0, sizeof(m_availableHeroes));
    }

    DC_ADDRESS(0x1475dc, 0x12)
    DC_LOC(122, 6)
    bool IsHuman()
    {
        if (dpid)
            return true;
        return false;
    }

    DC_ADDRESS(0x1475f0, 0x20)
    DC_LOC(130, 6)
    void Clear()
    {
        dpid = 0;
        m_playerPos = -1;
        m_townType = eTownNeutral;
        m_heroIndex = -1;
    }

    // Both SetupAdvancedOptions calls expand these stores. Dreamcast
    // resets hero, player and town in that order.
    DC_ADDRESS(0x147610, 0x1a)
    DC_LOC(138, 5)
    void ResetAdvancedOptions()
    {
        m_townType = eTownNeutral;
        m_playerPos = -1;
        m_heroIndex = -1;
    }
};
SIZE(CNetPlayerHandlerPlayer, 0x7c);

class CNetPlayerHandler {
public:
    CNetPlayerHandlerPlayer m_humanPlayers[kNumPlayers];  // +0x000

    CNetPlayerHandlerPlayer m_computerPlayers[kNumPlayers];  // +0x3e0

    int m_playerPos;  // +0x7c0
    int m_playersCount;  // +0x7c4
    int m_unused;  // +0x7c8
    int m_assignedPos;  // +0x7cc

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
SIZE(CNetPlayerHandler, 0x7d0);

// DC 0x14515a calls the CNetMsgHandler constructor directly. The four
// slots at 0x641ce8 also rule out CAdvMgrNetMsgHandler as the base.
class CSingleSelectionNetMsgHandler : public CNetMsgHandler {
public:
    CSingleSelectionNetMsgHandler();
    virtual CNetMsg* CheckHandleNet(bool inPopup,
                                    bool* msgReceived);  // slot 1
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg);  // slot 3

    bool m_wasCompressed;  // +0x0c, GetRemoteData output
};
SIZE(CSingleSelectionNetMsgHandler, 0x10);

// SaveGame in advmgr.cpp reserves 0x1970 bytes for this window. It embeds
// the player handler at +0x1064 and the network handler at +0x1888.
// Dreamcast ends there. Windows adds the shared installation level,
// random map controls and description scroller.
class TSingleSelectionWindow : public CAdvPopup {
public:
    // Dreamcast EOtherWidgetIDs (0x473a) with the Windows values from
    // construction and message dispatch. The random map pane and version
    // sort move later IDs by 2 to 62 (EASY_ID 105 to 107, FACE_ID_1 300
    // to 362). HERO_SETTING_1_ID and FLAG_RCLICK_ID follow the final +62
    // shift. SSW_* names are inferred from the Windows controls.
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
        // The save-name entry follows the 18 scenario rows in both builds.
        ENTRY_SCENARIO_NAME_1_ID = 160,
        CHAT_TEXT_ID = 179,
        CHAT_ENTRY_ID = 180,
        CHAT_PLUG_ID = 181,
        CHAT_PLAYER_ID = 182,
        BEGIN_ID = 186,
        BACK_ID = 188,
        // Dreamcast SetFilter loads 186 at 0x13c542 from 0x13c5a8 for the map size icon.
        WHICHMAP_ID = 189,
        // Retail OnWidgetDeselect sends request 3 for 190 and request 1 for 191.
        SORT_NUMBER_ID = 190,
        SORT_SIZE_ID = 191,
        SSW_SORT_VERSION = 192,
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
        SSW_GENERATE_RANDOM_MAP = 279,
        // The random-map pane (create_random_map_widgets): map size,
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
        SSW_RANDOM_MAP_WATER_NONE = 326,
        SSW_RANDOM_MAP_WATER_NORMAL = 327,
        SSW_RANDOM_MAP_WATER_ISLANDS = 328,
        SSW_RANDOM_MAP_WATER_RANDOM = 329,
        SSW_RANDOM_MAP_MONSTERS_LABEL = 330,
        SSW_RANDOM_MAP_MONSTERS_WEAK = 331,
        SSW_RANDOM_MAP_MONSTERS_NORMAL = 332,
        SSW_RANDOM_MAP_MONSTERS_STRONG = 333,
        SSW_RANDOM_MAP_MONSTERS_ANY = 334,
        SSW_SHOW_RANDOM_MAPS = 335,
        SLIDER_CHATWINDOW_ID = 336,
        SLIDER_FILEMENU_ID = 337,
        SLIDER_DURATION_ID = 338,
        PLAYER_HANDICAP_HEADER_ID = 339,
        TURN_DURATION_HEADER_ID = 340,
        STARTING_TOWN_HEADER_ID = 341,
        SSW_AB_STARTING_TOWN_HEADER = 342,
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
        SSW_CHAT_SLIDER_BACKGROUND = 389
    };
    // Dreamcast 0x130e78 passes its NWIDGETS (211) to Widgets.reserve.
    // Complete requests 111 in the corresponding constructor.
    enum { NWIDGETS = 111 };

    // Go reads gameVersion directly for the setup message (DC 0x1480cc,
    // Complete 0x5789f0).
    friend class CNewPlayerUpdateProc;
    unsigned long clickTime;  // 0x60
    // Dreamcast also has a separate loadMode at +0x62. Its constructor
    // tests loadGameMode (+0xdc) before SetupLoadGameMode, just as
    // Windows tests +0x64 at 0x57c51b.
    bool loadGameMode;  // 0x64
    bool saveGameMode;  // 0x65
    // SortMaps selects m_randomMapHeaders when this flag is set.
    bool m_randomMapMode;  // 0x66
    int textIndex;  // 0x68, clicked file row or -1
    // Update draws the format, victory and loss strips at x = 91, 309, 342.
    CSprite* m_versionIcon;  // 0x6c
    CSprite* VictoryIcon;  // 0x70
    CSprite* LossIcon;  // 0x74
    // DrawHeroAdvancedOption uses two frames per town and takes the
    // drawing dimensions from the first flag and first hero portrait.
    // It draws randomTown with the size of randomHero.
    CSprite* TownPix;  // 0x78
    CSprite* Resource;  // 0x7c
    CSprite* heroSpecificAbility;  // 0x80
    Bitmap816* GoldBox;  // 0x84
    Bitmap816* Flags[kNumPlayers];  // 0x88, adopflg%c.pcx
    Bitmap816* Panels[kNumPlayers];  // 0xa8, adop_cpnl.pcx
    // Retail bug: the constructor writes the random portrait one past
    // HeroPix, into randomTownQuestion. The destructor releases that
    // same extra entry through HeroPix.
    //
    // Dreamcast class 0x246e has 130 portraits, then the two question
    // pointers at +0x344 and +0x348. At 0x13512a it stores hpsrand.pcx
    // through HeroPix[130]. Windows keeps the following four pointers
    // from randomTown to noHero at the Dreamcast offsets +0x10.
    // Chinese SoD 0x66f25e indexes 163 after two loops bounded by 163.
    // Complete 0x57c467 stores at +0x354. Both destructors visit 164
    // entries (0x67937f and 0x583bd6). The Windows bound and question
    // pointers are inferred from the Dreamcast layout.
    Bitmap816* HeroPix[kNumHeroPortraits];  // 0xc8..0x353
    Bitmap816* randomTownQuestion;  // 0x354
    Bitmap816* randomHeroQuestion;  // 0x358
    Bitmap816* randomTown;  // 0x35c
    Bitmap816* randomHero;  // 0x360
    // DC places noDice between randomHero and noHero. Windows preserves
    // this slot between those pointers. No Windows access has been found.
    Bitmap816* noDice;  // 0x364
    Bitmap816* noHero;  // 0x368
    // The direction toggles at 0x587188 and 0x5871c5 use a byte. Chinese
    // SoD passes it to six bool comparison constructors. DC used an int
    // for qsort.
    bool sortDirection;  // 0x36c
    int currentIndex;  // 0x370, top visible file row
    int currentMap;  // 0x374
    int durationIndex;  // 0x378
    bool inAdvancedOptions;  // 0x37c
    bool inScenarioOptions;  // 0x37d
    // setup_random_map and turn_off_random_map show and hide the pane.
    bool m_inRandomMapOptions;  // 0x37e
    // CNewSetupInfoMsg carries this selection independently of the visible
    // pane. UpdateGameVars uses m_localHeader for a generated map.
    bool m_randomMapSelected;  // 0x37f
    textEntryWidget* saveGameEdit;  // 0x380
    // DC places a byte between these pointers at +0x374. Both pointers
    // move by 0x10 on Windows and leave room for this field. No Windows
    // access has been identified.
    unsigned char mode;  // 0x384
    CNewPlayerUpdateMan* pNewPlayerUpdateMan;  // 0x388
    // The window owns the generated map header in place.
    GameSelectionHeadersStruct m_localHeader;  // 0x38c
    // GetHeaders scans maps or games into m_fileHeaders and random_maps
    // into m_randomMapHeaders. SortMaps orders the chosen list and copies
    // rows matching filterSize into SelectionHeaders.
    std::vector<GameSelectionHeadersStruct> m_fileHeaders;  // 0x1030
    std::vector<GameSelectionHeadersStruct> m_randomMapHeaders;  // 0x1040
    std::vector<GameSelectionHeadersStruct> SelectionHeaders;  // 0x1050
    // The selected row supplies the per-seat alignments.
    GameSelectionHeadersStruct* m_currentHeader;  // 0x1060
    CNetPlayerHandler netPlayerHandler;  // 0x1064

private:
    bool receivedMaps;  // 0x1834
    slider* chatSlider;  // 0x1838
    slider* fileSlider;  // 0x183c
    slider* durationSlider;  // 0x1840
    slider* nameSlider;  // 0x1844
    textWidget* chatWidget;  // 0x1848
    // UpdateNameLists builds two columns of four names each.
    textWidget* nameList1;  // 0x184c
    textWidget* nameList2;  // 0x1850
    // The fields from chatWidget through flagBack keep the Dreamcast
    // layout. The position of readingMaps is inferred from that sequence.
    bool mapChanged;  // 0x1854
    unsigned char readingMaps;  // 0x1855

    // Windows uses a CSingleSelectionChatEdit through this base pointer.
    CChatEdit* chatEdit;  // 0x1858
    int sortWhich;  // 0x185c

public:
    // Zero admits all map sizes. DC recorded this field as private.
    // The Windows t_map_list_update::Finish reads it at 0x578930.
    int filterSize;  // 0x1860

private:
    // A new host resets this before opening the scenario options.
    bool scenarioOptionsStarted;  // 0x1864
    bool chatShowing;  // 0x1865
    textButton* chatToggle;  // 0x1868, general text 532/533
    bool receivingMaps;  // 0x186c, cleared on header-end

    CSaveScreen* flagBack;  // 0x1870
    char gameVersion[20];  // 0x1874, product version for OnBadVersionMsg
    CSingleSelectionNetMsgHandler netMsgHandler;  // 0x1888

public:
    // The local installation sets the initial level. Joining or leaving
    // players trigger a new intersection of the seated humans' features.
    t_install_level m_commonInstallLevel;  // +0x1898
    // The town column heading uses ID 341 or 342 by game context.
    int m_townHeadingId;  // +0x189c

    // CNewSetupInfoMsg transmits these same eight fields in order.
    // make_random_map sends the values to the generator. A count or
    // strength of -1 requests a random setting.
    int m_mapSize;              // +0x18a0, MAP_DIMENSION_*
    int m_mapLevels;            // +0x18a4, 1 or 2
    int m_humanPlayerCount;     // +0x18a8
    int m_humanTeamCount;       // +0x18ac, capped by the human player count
    int m_computerPlayerCount;  // +0x18b0, capped by 8 - human players
    int m_computerTeamCount;    // +0x18b4, see the clamp in make_random_map
    int m_waterContent;         // +0x18b8, type_map_water, widgets 0x146..0x149
    int m_monsterStrength;      // +0x18bc, widgets 0x14b..0x14e

    // create_random_map_widgets registers the buttons in row order. The
    // counts include a random setting at the end of each row.
    button* m_humanPlayerButtons[SSW_RANDOM_MAP_HUMANS_ANY - SSW_RANDOM_MAP_HUMANS_FIRST + 1];  // 0x18c0, ids 0x11f..0x127
    button* m_humanTeamButtons[SSW_RANDOM_MAP_HUMAN_TEAMS_ANY - SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 1];  // 0x18e4, ids 0x129..0x131
    button* m_computerPlayerButtons[SSW_RANDOM_MAP_COMPUTERS_ANY - SSW_RANDOM_MAP_COMPUTERS_FIRST + 1];  // 0x1908, ids 0x133..0x13b
    button* m_computerTeamButtons[SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY - SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 1];  // 0x192c, ids 0x13d..0x144
    button* m_waterContentButtons[SSW_RANDOM_MAP_WATER_RANDOM - SSW_RANDOM_MAP_WATER_NONE + 1];  // 0x194c, ids 0x146..0x149
    button* m_monsterStrengthButtons[SSW_RANDOM_MAP_MONSTERS_ANY - SSW_RANDOM_MAP_MONSTERS_WEAK + 1];  // 0x195c, ids 0x14b..0x14e

    // Chat replaces the selected map description. The constructor inserts
    // this scroller through a converted widget pointer at +0xb3c.
    type_text_scroller* m_descriptionWidget;  // 0x196c

    TSingleSelectionWindow(int gameMode);
    virtual ~TSingleSelectionWindow();
    virtual void DoModal(bool fade);
    void UpdatePlayerPositions(bool updateCurPlayer);
    virtual int WindowHandler(message& msg);  // slot 9
    void OnChatWindowSlider(int newIndex);
    void OnDurationSlider(int newIndex);
    void OnFileMenuSlider(int newIndex);
    void OnNameSlider(int newIndex);
    void UpdateAllyEnemyFlags(bool update);

private:
    virtual bool ProcessRightSelect(int id);  // slot 11

public:
    virtual int ExitDialog(message& msg);   // slot 14
    int Update();
    const char* GetMapName(int which);
    const char* GetFileName(int which);
    void DrawBasicMapInfo();
    bool OnGameTransmitInitMsg(CNetMsg* pNetMsg);
    void updateRandomMapOptionWidgets();

private:
    void update_random_map();
    void show_saved_random_maps();

public:
    // Dreamcast declares both menu methods here. No body or call has
    // been identified.
    void SetupSecondMenu();
    void RestoreFirstMenu();
    // Reseat human players after refreshing the slot attributes.
    void SetHumanSlot();
    bool HandleNetMsg(CNetMsg* pNetMsg, bool& cancel);
    void OnSortMaps(int how);
    bool OnBeginGame();
    void OnPlayerPosClick(int pos);
    int GetThisPlayerGamePos();
    void SetDifficultyHiLite();
    int OnWidgetDeselect(message& msg, bool& bExitFlag,
                         bool remoteClick);
    bool CanChooseTown(int gamePos);
    bool CanChooseHero(int gamePos);
    bool HasMultipleTowns(int gamePos);
    THeroID GetDisplayFace(int gamePos);
    THeroID GetHeroInPos(int gamePos);
    TTownType GetDisplayTown(int gamePos);
    const char* GetHeroName(int gamePos);
    void OnNameChange(int gamePos, const char* newName);
    void UpdateNames();
    bool HighlightFile(char* filename);
    void OnNameClick(int pos);
    bool IsVersionCompatible(const char* otherVersion);

private:
    bool make_random_map(const char* name);

public:
    bool OnNewSetupInfoMsg(CNetMsg* pNetMsg);
    void SetCurrentMap(int map, bool bUpdate);
    void DrawHeroAdvancedOption(int playerPos, bool update,
                                int position);
    void OnDeleteFile();
    bool SetNewPlayerSlot(unsigned long dpid);
    bool OnNewPlayerMsg(CNetMsg* pNetMsg);
    bool OnPlayerDroppedMsg(CNetMsg* pNetMsg);
    bool OnNewMapHeaderInfo(CNetMsg* pNetMsg);
    bool OnGameHeaderInfoInitMsg(CNetMsg* pNetMsg);
    void receive_map_list(CNetMsg* netMsg);
    void MakeHeroFilter();
    void SortMaps(int how, bool sendSortMsg, bool bUpdate);
    bool OnSetAsHostMsg(CNetMsg* pNetMsg);
    bool OnGameHeaderInfoMsg(CNetMsg* pNetMsg);
    bool OnGameHeaderInfoEndMsg(CNetMsg* pNetMsg);
    bool OnScrollMsg(CNetMsg* pNetMsg);
    bool OnBadVersionMsg(CNetMsg* pNetMsg);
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
    void add_new_player(CNetPlayerInfo* playerInfo);
    void remove_player(unsigned long dpid);
    void SetupLoadGameMode();
    void SetupNewGameMode();
    t_install_level calc_max_common_install_level() const;
    // Apply the selected header and game setup after transfer.
    void UpdateGameVars();
    bool BeginSavedGame();
    bool BeginNewGame();
    void UpdateMainWindow();
    int GetFileSpecNbr();

private:
    const char* get_file_directory() const;
    void change_to_file_directory();

public:
    std::vector<GameSelectionHeadersStruct>& get_header_list();
    void GetHeaders(std::vector<GameSelectionHeadersStruct>& headers);
    void setMapHeaders(
        std::vector<GameSelectionHeadersStruct>* list);
    // Windows adds a directory to the Dreamcast filename and output header.
    int GetHeader(const char* dir, const char* cFilename,
                  GameSelectionHeadersStruct* pHeader);
    void SetupScenarioOptions(bool randomMaps);
    void SetupAdvancedOptions();
    void setup_random_map();
    void create_random_map_widgets();
    bool SendPlayerPositions(unsigned long dpidTo);
    bool SendSetupInfo(unsigned long dpid);
    bool IsHost();
    void SendPlayerFaces();
    bool IsMultiPlayer();
    void ShowWidget(int id);
    void turn_off_random_map();
    int CalcPosition(int playerPos);

private:
    void update_game_vars(GameSelectionHeadersStruct& header);
    void set_random_header();
    void SetFilter(int size);
    CNetPlayerHandlerPlayer* GetThisPlayer();
};
SIZE(TSingleSelectionWindow, 0x1970);

// SaveGame uses an empty filename to detect cancellation. A committed
// save sets bFreshSave and uses suffix for the game or campaign extension.
extern char saved_game_filename[];
extern char suffix[];
extern int bFreshSave;

#endif  /* HOMM3_SINGLESELECTIONWINDOW_H */
