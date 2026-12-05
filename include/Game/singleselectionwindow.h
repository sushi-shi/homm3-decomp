#ifndef HOMM3_SINGLESELECTIONWINDOW_H
#define HOMM3_SINGLESELECTIONWINDOW_H

#include "va.h"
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

// The sort columns SortMaps' jump table dispatches (`how`), in the file
// list's column order. Retail table 0x5852e0 routes 1 to Size and 3 to
// Players. These values are carried in RS_SORT_MAPS messages.
enum ESortMapsColumn {
    SORT_MAPS_BY_NAME = 0,
    SORT_MAPS_BY_SIZE = 1,
    SORT_MAPS_BY_VERSION = 2,
    SORT_MAPS_BY_PLAYERS = 3,
    SORT_MAPS_BY_VICTORY = 4,
    SORT_MAPS_BY_LOSS = 5
};

// field_18A0[6] selects one of the first three filter buttons; the fourth
// button is the aggregate choice. The underlying category names are not yet
// attested, so only the byte-proven aggregate member is named.
enum EScenarioFilterCategory {
    SCENARIO_FILTER_CATEGORY_ANY = 3
};

// Constructor-only domains. DC gives gameMode as int; retail proves the two
// non-default commands by their load/save setup arms. The context values are
// intentionally ordinal until the gpVideoGameState owner supplies names.
enum ESingleSelectionGameMode {
    SINGLE_SELECTION_LOAD_GAME = 1,
    SINGLE_SELECTION_SAVE_GAME = 2
};

enum ESingleSelectionLaunchContext {
    SINGLE_SELECTION_LAUNCHED_FROM_CAMPAIGN = 101
};

// One queued header re-request (CMapHeaderRequestMsg's payload pair);
// CNewPlayerUpdateProc::HandleRequests drains a vector of these. Field
// order is byte-proven by both ends: HeaderRequested's push_back fills
// the byte at +0 and the dword at +4, and HandleRequests reads
// [elem+8*i] as the transfer flag and [elem+8*i+4] as the row number.
struct SHeaderRequest {
public:
    unsigned char m_flag;
    int m_number;
};

// Forward-declared for TSingleSelectionWindow's slider members
// (+0x1838..+0x1844); the full layouts stay in the private header so this
// public header's include closure is unchanged for advmgr/townmgr.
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

// Difficulty mirror (DC lastDiff), teardown mode and constructor headings.
// Retail addresses: 0x683454, 0x6989f0 and 0x6a8098 respectively.
extern int lastDiff;

// Shared selection/scenario presentation tables. Retail scenarioinfo.obj
// references the same addresses initialized and owned by
// singleselectionwindow.obj, which proves external rather than file linkage.
extern const char* TurnDurations[11];
extern unsigned long difficultyRating[5];
// Starting-bonus labels shared by the selection window and the Complete-only
// scenario-info row renderer. No source symbol survives for the retail table.

// type_map_creation_bar and its abstract base now live in
// singleselectionpopups.h - singleselectionpopups.obj owns every one of their
// retail bodies (0x576f00..0x577320) and this TU already includes that header.

// Complete-only random-map filename chooser. Retail 0x5879a0 receives the
// hidden std::string result in ECX under /Gr; it is a free function, not a
// TSingleSelectionWindow member.
std::string getRandomMapName();

// One cached map/save header row of the file list. Only the stride is
// modeled: 0xCA4 is fixed by the size() magic-multiply in every
// vector<GameSelectionHeadersStruct>::size() expansion (WindowHandler's
// scroll arms): 0x5102371 * 2^-38 is 1/3236 exactly (the /3235 constant
// would take the add-fix form retail lacks). The DC record
// (SingleSelectionWindow.h:73) awaits field reconstruction.
struct GameSelectionHeadersStruct {
public:
    // COMPOSITION byte-proven round 2 by OnGameHeaderInfoInitMsg's two
    // resize temps (0x58a440): the default construction calls
    // ??0NewSMapHeader at +0, the SGameSetupOptions ctor at +0x304 and
    // ??0SavedGameHeader at +0x700, then zero-fills 61 B at +0x58c and
    // 301 B at +0x5c9 and stores 1 to setup.difficulty; the temp
    // teardown calls ??1SavedGameHeader then ??1NewSMapHeader. Every
    // previously proven field lands inside a member: version/numPlayers/
    // maxNumHumanPlayers/Size/condition types are header's own
    // CMapHeaderData band, slotAlignments +0x314 = setup.alignment,
    // fileName +0x33d = setup.filename, the received flag +0x4a5 =
    // setup.fileInitialized, isCampaign +0xbe0 = saved.campaignGame and
    // campaignIndex +0xbe8 = saved.campaign.currentCampaign. 0xCA4 =
    // 0x304 + 0x1cc + 0xbc + 0x3d + 0x12d + 2 + 8 + 0x5a4 exactly.
    NewSMapHeader m_header;  // +0x000
    SGameSetupOptions m_setup;  // +0x304
    // Retail's synthesized copies establish eight ints at +0x4d0.
    // Role inferred from the older header's eight-int band at DC +0x55c:
    // GetHeader 0x138b76 copies 32 bytes from original g_wasHuman into
    // it; the header ctor 0x14752c zeros the same band. Complete relocates
    // the band and uses SavedGameHeader::humanPlayer for the live restore
    // path. No Complete producer of this legacy band has been located.
    int m_wasHuman[kNumPlayers];  // +0x4d0
    // The selected row copies this complete 156-byte band to the game's
    // per-hero availability array before assigning the map header.
    unsigned char m_heroAvailability[kNumHeroes];  // +0x4f0
    // The row's display title: the name getters return it for the
    // single-player list and the net-mode selected panel, and the name
    // comparator ranks it against the "autosave" prefix rule. Extent =
    // the ctor's first zero-fill.
    char m_title[0x5c9 - 0x58c];  // +0x58c
    // Second ctor-zeroed text band (extent = the second fill); role
    // unexercised by reconstructed bodies - provisional name.
    char m_description[0x6f6 - 0x5c9];  // +0x5c9
    // +0x6f6..+0x6f8 is an UNNAMED alignment hole: retail's synthesized
    // operator= copies description's 0x12d bytes then stores fileTime's
    // two dwords directly (OnMapFileNameMsg's two expansions) - a named
    // pad array here adds a fourth byte-copy loop retail lacks.
    // Windows uses FILETIME (+0x6f8, eight bytes). Mac serializers
    // 0:0x16e4d4/0x16e5d0 use DateTimeRec (+0x6ba, fourteen bytes);
    // the following SavedGameHeader starts at Mac +0x6c8.
    FileTime m_fileTime;  // +0x6f8
    SavedGameHeader m_saved;  // +0x700

    VA(0x00578E00, 0x25F)  // retained retail body
    DC_ADDRESS(0x1474b8, 0xbc)
    DC_LOC(73, 8)
    GameSelectionHeadersStruct()
    {
        memset(m_title, 0, sizeof(m_title));
        memset(m_description, 0, sizeof(m_description));
        m_setup.difficulty = 1;
    }

    unsigned char read(TAbstractFile* infile);
    unsigned char write(TAbstractFile* outfile);

    // Both the copy ctor and operator= are IMPLICIT: the synthesized
    // memberwise bodies are retail's 0x5904f0 and 0x578440 COMDATs, and
    // /Ob2 reproduces retail's per-site split on each - operator= called
    // in SortMaps'/OnDeleteFile's move loops and the SelectionHeaders
    // mirror, expanded for OnGameHeaderInfoMsg's source-list row; the
    // copy ctor called from the six _Sort/_Median/_Unguarded_partition
    // families and expanded into std::_Construct at 0x58f480.
};
SIZE(GameSelectionHeadersStruct, 0xCA4);

// DC supplies the source identities and member names.  Retail independently
// proves the Windows layout used here: DeletePlayer walks eight records with
// a 0x7c stride and clears dpid/+0x20/+0x24/+0x70; the constructor at
// 0x57c790 proves the remaining initialized offsets and the full record
// extent.  The containing handler's two eight-record arrays and four tail
// dwords are the complete 0x7d0-byte Windows layout.  Defined ahead of
// TSingleSelectionWindow because that window embeds one at +0x1064.
// The ctor below seeds version from the game-context cell
// (videogamestate.h).
class CNetPlayerHandlerPlayer : public CNetPlayerInfo {
public:
    int m_heroIndex;  // +0x20
    int m_townIndex;  // +0x24

public:
    int m_availableHeroesCount;  // +0x28
    int m_availableHeroes[16];  // +0x2c
    int m_startBonusIndex;  // +0x6c

    int m_playerPos;  // +0x70

public:
    int m_color;  // +0x74
    // A byte in retail: the ctor 0x57c790 stores it with a byte mov and
    // OnUpdatePlayerPosMsg re-reads it movsx.
    signed char m_handicap;  // +0x78
    // Retail constructor 0x57c790 writes handicap as a byte at +0x78.

    VA(0x0057C790, 0x40)
    DC_ADDRESS(0x147574, 0x68)
    MAC_ADDRESS(0x16ed9c, 0x78)
    DC_LOC(108, 12)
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

    // Native IsHuman public: QAA_NXZ (DC file 0x5fdce3).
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
        m_townIndex = -1;
        m_heroIndex = -1;
    }

    // DC SingleSelectionWindow.h:138; inlined at both calls in
    // SetupAdvancedOptions. Complete changes the three independent stores
    // from DC's hero/player/town order to town/player/hero.
    DC_ADDRESS(0x147610, 0x1a)
    DC_LOC(138, 5)
    void ResetAdvancedOptions()
    {
        m_townIndex = -1;
        m_playerPos = -1;
        m_heroIndex = -1;
    }
};
SIZE(CNetPlayerHandlerPlayer, 0x7c);

class CNetPlayerHandler {
public:
    CNetPlayerHandlerPlayer m_humanPlayers[kNumPlayers];  // +0x000

    CNetPlayerHandlerPlayer m_computerPlayers[kNumPlayers];  // +0x3e0

public:
    int m_playerPos;  // +0x7c0
    int m_playersCount;  // +0x7c4
    int m_unused;  // +0x7c8
    int m_assignedPos;  // +0x7cc

    // Dreamcast singleselectionwindow.cpp:1005 (dc 0x1303fc); retail
    // expands it into the window constructor's member initialisation.
    CNetPlayerHandler();
    int GetNetPos(unsigned long dpid);
    int GetGamePos(unsigned long dpid);
    bool DeletePlayer(unsigned long dpid);
    CNetPlayerHandlerPlayer* GetPlayerInPos(int pos);
    CNetPlayerHandlerPlayer* GetCompPlayerInPos(int pos);
    CNetPlayerHandlerPlayer* GetPlayer(unsigned long dpid);
    // Original native publics prove _N returns for these five predicates.
    bool IsFaceTaken(int face, int exclude);
    bool AddNewPlayer(CNetPlayerInfo* pNetPlayer);
    bool PlayerExists(unsigned long dpid);
    bool SetNextPlayer(int pos);
    bool SetComputer(int pos);
    int GetUnassignedPlayerPos();
    int GetPlayerCount(bool assignedOnly);
};
SIZE(CNetPlayerHandler, 0x7d0);

// Dreamcast names this as the window's final shared-build member, and the
// retail constructor independently proves the same composition at +0x1888:
// CNetMsgHandler's ctor is followed by the derived vtable store and a clear
// of m_wasCompressed at +0x0c. The class is embedded by value below;
// its constructor body belongs to singleselectionwindow.cpp:8758.
// The retail vtable at 0x641ce8 has only CNetMsgHandler's four slots;
// CAdvMgrNetMsgHandler adds a fifth (HandleGiftMsg), so it cannot be the
// base. DC0x14515a likewise calls CNetMsgHandler's constructor directly.
class CSingleSelectionNetMsgHandler : public CNetMsgHandler {
public:
    CSingleSelectionNetMsgHandler();
    virtual CNetMsg* CheckHandleNet(bool inPopup,
                                    bool* msgReceived);  // slot 1
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg);  // slot 3

    bool m_wasCompressed;  // +0x0c; native GetRemoteData bool* output contract.
};
SIZE(CSingleSelectionNetMsgHandler, 0x10);

// Complete-only random-map generator options (window +0x18a0). Role-derived
// names: generateRandomMap (0x5860e0) consumes them for the generator
// request and updateRandomMapOptionWidgets selects one button per field.
// -1 selects "random" for the counts and the strength.
struct RandomMapOptions {
    int m_mapSize;              // +0x00, MAP_DIMENSION_*
    int m_mapLevels;            // +0x04, 1 or 2
    int m_humanPlayerCount;     // +0x08
    int m_humanTeamCount;       // +0x0c, capped by the human player count
    int m_computerPlayerCount;  // +0x10, capped by 8 - human players
    int m_computerTeamCount;    // +0x14, capped by the computer player count
    int m_waterContent;         // +0x18, ERmgWaterContent, widgets 0x146..0x149
    int m_monsterStrength;      // +0x1c, widgets 0x14b..0x14e
};
SIZE(RandomMapOptions, 0x20);

// The game-selection megawindow. DC reports size 2928 with SH4 STL; the
// retail extent 0x1970 is frame-derived from advmgr's SaveGame (window local
// ebp-0x19ec..ebp-0x7c around an __alloca_probe frame). The members below are
// the ones the reconstructed methods reach and each is retail-byte proven:
// two mode bytes at +0x64/+0x65 (DoModal/ExitDialog test them), the embedded
// CNetPlayerHandler at +0x1064 (ExitDialog walks it at a 0x7c stride) and the
// file-list slider* at +0x1840 (DoModal calls its SetState). The exact
// UpdateAllyEnemyFlags body adds the DC-named saved-background pointer
// flagBack at +0x1870. The constructor further proves the DC-named embedded
// netMsgHandler at +0x1888; the tail after it remains under reconstruction.
class TSingleSelectionWindow : public CAdvPopup {
public:
    // Dreamcast TSingleSelectionWindow::EOtherWidgetIDs, with Complete's
    // values: the constructor, retail jump table and Dreamcast's named
    // handler calls agree on these ranges. Complete inserts its random-map
    // pane and a version sort, so each Dreamcast name sits 2..62 above its
    // Dreamcast value (EASY_ID 105 -> 107, SCENARIO_NAME_1_ID 139 -> 142,
    // HANDICAP1_ID 203 -> 207, FACE_ID_1 300 -> 362); HERO_SETTING_1_ID and
    // FLAG_RCLICK_ID are placed by that uniform +62 shift. The backgrounds,
    // flags, chat, slider and header names are placed by what the constructor
    // builds with each id (SCENARIO_DESC_ID is the description caption).
    // SSW_* members are Complete-only widgets with no Dreamcast name: their
    // names are the project's.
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
        // Retail OnWidgetDeselect sends request 3 for 190 and request 1 for 191.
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
    // DC CNewPlayerUpdateProc::Go at singleselectionwindow.cpp:1277
    // loads private gameVersion directly for the message constructor
    // (dc 0x1480cc); retail 0x5789f0 preserves that relationship.
    friend class CNewPlayerUpdateProc;
    // DC names the constructor's timeGetTime snapshot clickTime; retail
    // places it at the first derived dword.
    unsigned long clickTime;  // 0x60
    // DC loadMode; Complete's constructor separates load and save modes.
    unsigned char loadMode;  // 0x64
    // Before normalization (Dreamcast): saveGameMode.
    unsigned char saveGameMode;  // 0x65
    // Third mode byte of the run: SortMaps (0x585050) sorts and refills
    // from m_randomMapHeaders when it is set, m_fileHeaders otherwise.
    // SetupScenarioOptions assigns its randomMaps argument to this byte.

    unsigned char m_randomMapMode;  // 0x66

public:
    // The three PC mode bytes end at +0x67; textIndex starts at the next dword
    // boundary, +0x68.
    // Original Dreamcast textIndex follows the load/save mode bytes.
    // Retail initializes -1 and stores the clicked file-row index here.
    int textIndex;  // 0x68, selected/start row sentinel
    // The scenario list's three icon strips, byte-proven by Update
    // (0x584550): each is the receiver of a CSprite::Draw at columns
    // 91/309/342 with its own Width/Height re-read off the same load -
    // map format (frames 0..2), victory condition (0..11) and loss
    // condition (0..3).
    CSprite* m_versionIcon;  // 0x6c, Complete-only format strip
    CSprite* VictoryIcon;  // 0x70, DC name
    CSprite* LossIcon;  // 0x74, DC name
    // The advanced-options row art, all byte-proven by
    // DrawHeroAdvancedOption (0x58d510): the town strip (frames
    // 2*town+2 at column 0xb0), the bonus strip (frames 3/8/9/10/town
    // at 0x148), the eight seat flags at 0x39 (element 0 supplies the
    // blit extent), the portrait plates at 0xfc (again extent from
    // element 0; the array extent to +0x35c is the layout bound, the
    // interior count is not otherwise attested), and the three special
    // plates - random town (drawn with the random-hero plate's
    // extent, exactly as retail does), random hero, and the locked
    // no-hero plate.
    CSprite* TownPix;  // 0x78, DC name
    CSprite* Resource;  // 0x7c, DC name
    CSprite* heroSpecificAbility;  // 0x80, DC name
    char GoldBox[0x88 - 0x84];
    Bitmap816* Flags[kNumPlayers];  // 0x88, DC name; adopflg%c.pcx
    Bitmap816* Panels[kNumPlayers];  // 0xa8, DC name; adop_cpnl.pcx
    Bitmap816* HeroPix[kNumHeroPortraits + 1];  // 0xc8..0x357, expanded retail roster
    char m_pad358[0x35c - 0x358];
    Bitmap816* randomTown;  // 0x35c
    Bitmap816* randomHero;  // 0x360
    // Dreamcast noDice is Bitmap816* between randomHero and noHero
    // (+0x350/+0x354/+0x358). Retail's adjacent bitmap pointers are
    // +0x360/+0x368, preserving the +0x10 shift and intervening slot.
    // Source/layout recovery; no retail access to this member located.
    Bitmap816* noDice;  // 0x364
    Bitmap816* noHero;  // 0x368
    // The DC currentIndex/currentMap/durationIndex run (dc offsets
    // 864/868/872) followed by the two option-mode bytes, the save-name
    // editor and the update-proc manager (dc 876/877/880/888) - the whole
    // block sits at DC+0x10 here. Retail bytes prove each: the
    // WindowHandler scroll arms read/write +0x370 and gate on +0x37d,
    // CSaveGameEdit::OnKeyPress compares +0x374 against -1 before its
    // SetCurrentMap(-1, 1) call, the duration-slider callback 0x57c7f0
    // stores its state to +0x378 alongside gpGame->setup.turnDuration,
    // WindowHandler's Enter arm reads the editor's text through +0x380,
    // and its net pump ticks the manager at +0x388.
    unsigned char sortDirection;  // 0x36c (DC sortDirection, a byte here)
    // 0x5850ae and direction toggles 0x587188/0x5871c5 all access
    // sortDirection as one byte, unlike Dreamcast's int. The dword access at
    // 0x57a2a6 belongs to gGeneralText's string table, not this window.
    int currentIndex;  // 0x370, top visible file row
    int currentMap;  // 0x374
    int durationIndex;  // 0x378
    unsigned char inAdvancedOptions;  // 0x37c
    unsigned char inScenarioOptions;  // 0x37d
    // The third right-panel mode byte of the run: the scenario-filter
    // panel (retail-only - no DC counterpart). Update gates the
    // general-text 739/740 title pair and the filter-widget refresh
    // (0x57ef70) on it.
    unsigned char m_inFilterOptions;  // 0x37e
    // 0x37f: a setup byte the duration slider snapshots into
    // CNewSetupInfoMsg and OnNewSetupInfoMsg writes back.
    // Role-derived: entering random-map options sets this flag;
    // UpdateGameVars uses the synthesized localHeader when it is set.
    unsigned char m_randomMapSelected;
    textEntryWidget* saveGameEdit;  // 0x380
    // Dreamcast mode is a byte at +0x374 between saveGameEdit (+0x370)
    // and pNewPlayerUpdateMan (+0x378). Both retail pointer anchors shift
    // by +0x10, preserving this slot. No retail mode access located.
    unsigned char mode;  // 0x384
    // +0x385..0x387: alignment before the update-manager pointer.
    CNewPlayerUpdateMan* pNewPlayerUpdateMan;  // 0x388
    // The window's own scratch header row - 0x38c..0x1030 is exactly one
    // 0xCA4 element. The 11.6KB ctor constructs it in place (the
    // SavedGameHeader member ctor at this+0x38c+0x700 on its claim), and
    // SetCurrentMap points pCurrentHeader at it when m_randomMapSelected selects
    // the setup-local row.
    GameSelectionHeadersStruct m_localHeader;  // 0x38c
    // The three header lists are real Dinkumware vectors, 0x1030/0x1040/
    // 0x1050 (allocator, _First, _Last, _End - the size() null-_First
    // ternary and the 0xCA4 magic-multiply in every consumer, plus
    // SortMaps' erase/insert calling the out-of-line element operator=
    // 0x578440 and the _Destroy loop 0x58f080, and the out-of-line
    // size() COMDAT 0x58eab0 seventeen callers reach with ecx =
    // this+0x1050).
    // m_fileHeaders: the map or saved-game files GetHeaders scans in
    // "maps" or "games"; CheckMissingHeaders checks it with request-flag 0.
    // m_randomMapHeaders: the generated maps GetHeaders scans in
    // "random_maps" (getHeaderDirectory, m_randomMapMode). The Complete-only
    // opcode-1083 messages send it to joining players
    // (t_map_list_update). SortMaps sorts one of the two by
    // m_randomMapMode and refills SelectionHeaders from it through the
    // mapSizeFilter.

    std::vector<GameSelectionHeadersStruct> m_fileHeaders;  // 0x1030
    std::vector<GameSelectionHeadersStruct> m_randomMapHeaders;  // 0x1040

public:
    std::vector<GameSelectionHeadersStruct> SelectionHeaders;  // 0x1050
    // The header row of the currently selected map/save;
    // UpdatePlayerPositions reads the per-slot alignments through it.
    GameSelectionHeadersStruct* m_currentHeader;  // 0x1060
    CNetPlayerHandler m_players;  // 0x1064

private:
    // Before normalization (Dreamcast): netPlayerHandler.

    unsigned char netPlayerHandler;  // 0x1834 (DC receivedMaps)

    // Dreamcast receivedMaps is one byte before chatSlider; retail keeps them
    // at +0x1834 and +0x1838.

    // The window handler scrolls the file slider. On teardown, doModal resets
    // the duration slider to 11 (unlimited turns).
    slider* chatSlider;  // 0x1838
    slider* fileSlider;  // 0x183c
    slider* durationSlider;  // 0x1840
    slider* nameSlider;  // 0x1844
    textWidget* chatWidget;  // 0x1848 (DC chatWidget: textWidget*)
    // The DC chatWidget..flagBack member run (dc 2848..2888) maps onto
    // retail 0x1848..0x1870 LINEARLY (constant delta 3368, every
    // already-proven anchor agrees: chatShowing 2877->0x1865, chatToggle
    // 2880->0x1868, receivingMaps 2884->0x186c, flagBack 2888->0x1870).
    // The two 4-seat name columns: UpdateNameLists (0x58c960) rebuilds
    // their text (virtual SetText, slot 13) and the TurnChat pair
    // shows/hides them.
    textWidget* nameList1;  // 0x184c (DC nameList1)
    textWidget* nameList2;  // 0x1850 (DC nameList2)
    // DC mapChanged/readingMaps; no reconstructed body exercises them
    // yet - position is the linear-run proof above.
    unsigned char mapChanged;  // 0x1854
    unsigned char readingMaps;  // 0x1855

private:
    // DC chatEdit is CChatEdit*: TurnChatOn (0x58ca80) focuses its id.
    // Complete constructs CSingleSelectionChatEdit through the same base.
    CChatEdit* chatEdit;  // 0x1858
    int sortWhich;  // 0x185c

public:
    // The scenario size filter (0 = all, else an EMapDimension):
    // SortMaps admits a row into SelectionHeaders only when it is clear
    // or equal to the row's Size; SetFilter stores it. Dreamcast records it
    // private; Complete's t_map_list_update::Finish (0x578930), absent from
    // Dreamcast, reads it directly to send the filter message.
    int filterSize;  // 0x1860

private:
    // DC scenarioOptionsStarted (2876 on the linear run); cleared by
    // the host-handover reset before SetupScenarioOptions(0).
    unsigned char scenarioOptionsStarted;  // 0x1864
    unsigned char chatShowing;  // 0x1865 (DC chatShowing), gates the 179 widget show

private:
    // DC chatToggle: the show/hide-chat textButton whose label the
    // TurnChat pair rewrites from general-text rows 532/533.
    textButton* chatToggle;  // 0x1868
    unsigned char receivingMaps;  // 0x186c (DC receivingMaps), cleared on header-end

private:
    CSaveScreen* flagBack;  // 0x1870, DC-attested name
    // DC gameVersion (a 20-byte TFileVersionInfo product string there);
    // OnBadVersionMsg formats it against the offender's.
    char gameVersion[20];  // 0x1874
    // DC's last window member. Retail constructs it in place with the
    // CNetMsgHandler base ctor, the 0x641ce8 derived vtable and a zero byte at
    // +0x0c before installing TSingleSelectionWindow's own vtable. The public
    // include view keeps the same proven extent without importing remote.h.
    CSingleSelectionNetMsgHandler netMsgHandler;  // 0x1888

public:
    // The highest EGameContext all seated humans share: retail 0x58ea00
    // intersects their contexts' feature sets (g_gameContextFeatures).
    // Construction seeds it from the local g_installedGameContext; join/drop
    // refresh it. PC-only role-derived name; not a player count or the
    // product string.
    int m_commonGameContext;  // +0x1898
    // Role-derived: the constructor creates the general-text 519 heading
    // above the town controls (x=163, width=75), with ID 341 or 342 by
    // game context. Advanced-options open/close shows/hides this same ID;
    // the player-position renderer places town controls in that column.
    int m_townHeadingId;  // +0x189c

    // Project-owned boundary for the Complete-only random-map state/controls.
    // CNewSetupInfoMsg carries these eight dwords behind the
    // SGameSetupOptions copy, as flat fields copied one store at a time.
    // Every access uses a fixed field. Window-side flat members instead of an
    // aggregate lower rebuildRandomMapPlayerSetup from 97.69% to 94.97%; an
    // array or a nested struct both keep it, so the names live in a struct.
    RandomMapOptions m_randomMapOptions;  // 0x18a0
    // Complete-only random-map option rows. createRandomMapOptionWidgets
    // constructs each family explicitly, then walks these contiguous pointer
    // arrays to select the disabled/highlight frames and register them with
    // the window. The six loop bases and counts in retail prove every
    // boundary below. The rows follow their GENRLTXT labels: "Human or
    // Computer Players" (1..8, random), "Human or Computer Teams" (0..7,
    // random), "Computer Only Players" (0..7, random), "Computer Only Teams"
    // (0..6, random), "Water Content" and "Monster Strength"; the window
    // handler stores each into the matching m_randomMapOptions count.
    button* m_humanPlayerButtons[SSW_RANDOM_MAP_HUMANS_ANY - SSW_RANDOM_MAP_HUMANS_FIRST + 1];  // 0x18c0, ids 0x11f..0x127
    button* m_humanTeamButtons[SSW_RANDOM_MAP_HUMAN_TEAMS_ANY - SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 1];  // 0x18e4, ids 0x129..0x131
    button* m_computerPlayerButtons[SSW_RANDOM_MAP_COMPUTERS_ANY - SSW_RANDOM_MAP_COMPUTERS_FIRST + 1];  // 0x1908, ids 0x133..0x13b
    button* m_computerTeamButtons[SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY - SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 1];  // 0x192c, ids 0x13d..0x144
    button* m_waterContentButtons[SSW_RANDOM_MAP_WATER_LAST - SSW_RANDOM_MAP_WATER_FIRST + 1];  // 0x194c, ids 0x146..0x149
    button* m_monsterStrengthButtons[SSW_RANDOM_MAP_MONSTERS_ANY - SSW_RANDOM_MAP_MONSTERS_FIRST + 1];  // 0x195c, ids 0x14b..0x14e

public:
    // Retail-only tail member (no DC counterpart - DC's roster ends at
    // netMsgHandler): the widget the TurnChat pair shows with widget 105
    // when chat is OFF and hides when it is ON, always addressed
    // directly, never through GetWidget.
    // Role-derived: construction creates a CScrollTextWidget here;
    // UpdateGameVars (0x583580) fills it from the selected map description.
    // Retain the concrete type: ctor retail +0xb3c/+0xb3f binds the widget
    // vector insert to a converted pointer temporary at EBP+8, not this
    // member's address. All text accesses use this same scroller class.
    // Complete-only type inference; the older DC class has no such member.
    type_text_scroller* m_descriptionWidget;  // 0x196c

    TSingleSelectionWindow(int gameMode);
    virtual ~TSingleSelectionWindow();
    virtual void DoModal(bool fade);
    void UpdatePlayerPositions(bool updateCurPlayer);
    virtual int WindowHandler(message& msg);  // slot 9
    void OnNameSlider(int newIndex);
    void OnChatWindowSlider(int newIndex);
    void OnDurationSlider(int newIndex);
    void OnFileMenuSlider(int newIndex);
    // DC publics retain native bool (_N), although lowered CV says UCHAR.
    void UpdateAllyEnemyFlags(bool update);

private:
    virtual bool ProcessRightSelect(int id);  // slot 11

public:
    virtual int ExitDialog(message& msg);   // slot 14
    int Update();
    const char* GetMapName(int which);
    const char* GetFileName(int which);
    void DrawBasicMapInfo();
    // Native DC public names prove _N returns for this network callback
    // family: OnGameTransmitInitMsg, OnNewSetupInfoMsg, OnNewPlayerMsg,
    // OnGameHeaderInfoInitMsg, OnGameHeaderInfoMsg, OnSetAsHostMsg,
    // OnBadVersionMsg, OnMapFileNameMsg and CheckMissingHeaders. Their
    // primitive 0x20 formal records are lowered bool storage.
    bool OnGameTransmitInitMsg(CNetMsg* pNetMsg);
    void updateRandomMapOptionWidgets();
    void refreshRandomMapOptionWidgets();
    void toggleGeneratedMapList();
    // Retail 0x584c40 (no DC row proven): the post-join roster
    // re-seat OnNewPlayerMsg's non-advanced arm runs. Ordinal name.
    // Dreamcast declares SetupSecondMenu and RestoreFirstMenu between
    // SortMaps and SetHumanSlot and never calls them; no native image has a
    // body.
    void SetupSecondMenu();
    void RestoreFirstMenu();
    // DC SetHumanSlot (dc 0x13b22c, 0.84x): re-seat the human players
    // against the refreshed slot attributes.
    void SetHumanSlot();
    bool HandleNetMsg(CNetMsg* pNetMsg, bool& cancel);
    void OnSortMaps(int how);
    bool OnBeginGame();
    void OnPlayerPosClick(int pos);
    int GetThisPlayerGamePos();
    void SetDifficultyHiLite();
    int OnWidgetDeselect(message* msg, unsigned char* exitFlag,
                         unsigned char remoteClick);
    bool CanChooseTown(int gamePos);
    bool CanChooseHero(int gamePos);
    bool HasMultipleTowns(int gamePos);
    int GetDisplayFace(int gamePos);
    int GetHeroInPos(int gamePos);
    // Dreamcast names the enum return, and Complete's inlined nine-town
    // callers retain that enum-typed local and mask lowering.
    TTownType GetDisplayTown(int gamePos);
    const char* GetHeroName(int gamePos);
    void OnNameChange(int gamePos, const char* newName);
    void UpdateNames();
    bool HighlightFile(char* filename);
    void OnNameClick(int pos);
    // Native ?IsVersionCompatible@TSingleSelectionWindow@@QAA_NPBD@Z.
    bool IsVersionCompatible(const char* otherVersion);
    // Complete-only random-map helpers at 0x5879a0 and 0x5860e0. Their
    // provisional role names describe the byte-decoded caller contract.
    unsigned char generateRandomMap(const char* name);
    void SetCurrentMap(int map, bool bUpdate);
    void DrawHeroAdvancedOption(int playerPos, unsigned char update,
                                int position);
    void OnDeleteFile();
    bool OnNewSetupInfoMsg(CNetMsg* pNetMsg);
    bool assignPlayerToOpenHumanSlot(unsigned long dpid);
    bool OnNewPlayerMsg(CNetMsg* pNetMsg);
    // DC ordinary OnPlayerDroppedMsg, line 6937; QAA_N return.
    bool OnPlayerDroppedMsg(CNetMsg* pNetMsg);
    // DC ordinary OnNewMapHeaderInfo, source line 6968; QAA_N return.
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
    // Native ?OnPingResponseMsg@TSingleSelectionWindow@@QAAXPAVCNetMsg@@_N@Z.
    void OnPingResponseMsg(CNetMsg* pNetMsg, bool inPopup);
    void GetHeroFace(int which, CNetPlayerHandlerPlayer* pPlayer);
    void OnSetAGRMsg(CNetMsg* pNetMsg, bool inPopup);
    void OnNewHostMsg(CNetMsg* pNetMsg);
    void OnUpdatePlayerPosMsg(CNetMsg* pNetMsg);
    void CheckFaces();
    // Always returns 1 (retail sets al on every exit); DC agrees.
    bool OnMapFileNameMsg(CNetMsg* pNetMsg);
    bool OnHeaderConfirmMsg(CNetMsg* pNetMsg);
    bool OnReqHeaderConfirmMsg(CNetMsg* pNetMsg);
    bool OnMapHeaderRequestMsg(CNetMsg* pNetMsg);
    bool CheckMissingHeaders(unsigned long dpidHost);
    void TurnOffScenarioOptions();
    void TurnOffAdvancedOptions();
    bool OnClickMsg(CNetMsg* pNetMsg);
    void TurnChatOn(bool update);
    void TurnChatOff(unsigned char update);
    void OnTownUpdateMsg(CNetMsg* pNetMsg, bool inPopup);
    void UpdateNameLists();
    void UpdateTown(int pos, TTownType town, unsigned char inPopup);
    void SetNewPlayerSlot(CNetPlayerInfo* playerInfo);
    void removePlayer(unsigned long dpid);
    void SetupLoadGameMode();
    void SetupNewGameMode();
    int getCommonGameVersion();
    // Retail 0x583580: copies the selected header's planes into
    // gpGame (+0x1f6a0 header band, +0x4df18 setup band) - the DC
    // UpdateGameVars role (dc 0x139090, void()). Called after the
    // header transfer completes.
    void UpdateGameVars();
    void applyHeaderToGame(GameSelectionHeadersStruct* header);
    bool BeginSavedGame();
    bool BeginNewGame();
    void UpdateMainWindow();
    // The disk header reader family around it, visible only to the
    // owning TU (the vectors gate): GetHeaders scans the picked
    // directory ("random_maps"/"games"/"maps" by mode) into the lists;
    // GetHeader fills one row's header temp from (dir, filename) -
    // retail widened DC's (cFilename, pHeader) with the dir argument
    // its chdir dance needs.
    int GetFileSpecNbr();
    char* getHeaderDirectory();
    std::vector<GameSelectionHeadersStruct>* getSourceHeaders();
    void GetHeaders(std::vector<GameSelectionHeadersStruct>* headers);
    void setMapHeaders(
        std::vector<GameSelectionHeadersStruct>* list);
    int GetHeader(char* dir, char* filename,
                  GameSelectionHeadersStruct* header);
    void SetupScenarioOptions(unsigned char randomMaps);
    void SetupAdvancedOptions();
    void toggleRandomMapOptions();
    void createRandomMapOptionWidgets();
    // Complete-only member at 0x580430. Its body rebuilds the map header and
    // player slots from m_randomMapOptions, redraws, and broadcasts the
    // resulting setup. The role name is provisional.
    void rebuildRandomMapPlayerSetup();
    // Native ?SendPlayerPositions@TSingleSelectionWindow@@QAA_NK@Z.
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
SIZE(TSingleSelectionWindow, 0x1970);

// Cross-TU cells used by advmgr's SaveGame and the selection window.
// game.h owns the inCampaign DATA claim; the other cells retain their
// provisional address-based names.
//   0x69fc2c  the chosen save filename (empty = the dialog was cancelled)
//   0x691268  the extension scratch SaveGame sprintf's (.GM%d / .CGM)
//   0x69774c  campaign-game byte: picks the .CGM extension (gbInCampaign,
//             game.h)
//   0x697774  set to 1 the moment a save filename is committed
extern char saved_game_filename[];
extern char suffix[];
extern int bFreshSave;

#endif  /* HOMM3_SINGLESELECTIONWINDOW_H */
