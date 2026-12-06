#include "prefs.h"
#include "singleselectionwindow.h"

#include <algorithm>
#include "global.h"
#include "homm3_minmax.h"
#include <bitset>
#include <direct.h>
#include <io.h>
#include <memory>
#include <string.h>
#include <vector>

#include "advmgr.h"
#include "armygrp.h"
#include "bitmap816.h"
#include "border.h"
#include "button.h"
#include "campaignbrief.h"
#include "crt_process.h"
#include "csprite.h"
#include "font.h"
#include "game.h"
#include "gamecontext.h"
#include "gametypewindow.h"
#include "hotseat.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "multiplayerwindow.h"
#include "netgame.h"
#include "netmsg.h"
#include "newgame.h"
#include "ownership.h"
#include "remotedlg.h"
#include "resourcemanager.h"
#include "savegame.h"
#include "scenarioinfo.h"
#include "singleselectionpopups.h"
#include "slider.h"
#include "terrain.h"
#include "textresource.h"
#include "townmgr.h"
#include "soundmgr.h"
#include "text.h"
#include "textntry.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "u2dvers.h"
#include "winmgr.h"

// Mutable path buffer passed to strcpy, strcat and strtok. The next buffer
// starts 260 bytes later.
static char g_mapFileName[260] = "Arrogance.h3m";

// Mutable path buffer passed to strcpy, strcat and strtok. The zero tail
// does not distinguish storage from padding.
static char g_newGameFileName[260] = "NEWGAME.gm1";

char saved_game_filename[351];

// The five per-difficulty score ratings DrawBasicMapInfo formats as
// "%d%%".
unsigned long difficultyRating[5] = {
    80, 100, 130, 160, 200
};
int lastDiff = 1;
// The disk-list pattern table selected by GetFileSpecNbr. The declaration
// order explains the reverse literal run.
const char* fileSpec[5] = {
    "*.h3m",
    "*.gm?",
    "*.cgm",
    "*.tut",
    "*.tgm"
};

// The lobby message shapes HandleNetMsg reads and builds.
class CScrollMsg : public CNetMsg {
public:
    int m_currentMap;
    int m_currentIndex;

    CScrollMsg(int map, int index);
};

// The six std::sort predicates SortMaps instantiates.
struct TSortMapsByName {
    unsigned char m_direction;
    // Kept a byte (with `net`): as bool the by-name _Unguarded_partition drops.
    unsigned char m_isNet;
    TSortMapsByName(unsigned char dir, unsigned char net)
    {
        m_direction = dir;
        m_isNet = net;
    }
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const;
};

struct TSortMapsByPlayers {
    unsigned char m_direction;
    TSortMapsByPlayers(unsigned char dir) { m_direction = dir; }
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const;
};

struct TSortMapsByVersion : public TSortMapsByName {
    TSortMapsByVersion(unsigned char dir, unsigned char net)
        : TSortMapsByName(dir, net)
    {
    }
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const;
};

struct TSortMapsBySize {
    unsigned char m_direction;
    TSortMapsBySize(unsigned char dir) { m_direction = dir; }
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const;
};

struct TSortMapsByVictory {
    unsigned char m_direction;
    TSortMapsByVictory(unsigned char dir) { m_direction = dir; }
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const;
};

struct TSortMapsByLoss {
    unsigned char m_direction;
    TSortMapsByLoss(unsigned char dir) { m_direction = dir; }
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const;
};

class CSetFilterMsg : public CNetMsg {
public:
    int m_filterSize;

    CSetFilterMsg(int size);
};

class CGameHeaderInfoEndMsg : public CNetMsg {
public:
    CGameHeaderInfoEndMsg();
};

class CClickMsg : public CNetMsg {
public:
    int m_widgetId;
    CClickMsg(int widgetId);
};

class CNewSetupInfoMsg : public CNetMsg {
public:
    SGameSetupOptions m_gameSetupOptions;
    bool m_flag;
    // The window's RandomMapOptions, as flat fields.
    int m_mapSize;
    int m_mapLevels;
    int m_humanPlayerCount;
    int m_humanTeamCount;
    int m_computerPlayerCount;
    int m_computerTeamCount;
    int m_waterContent;
    int m_monsterStrength;

    CNewSetupInfoMsg(SGameSetupOptions* pGameSetupOptions);
};

// The join announcement: the joining player's full CNetPlayerInfo
// record plus a version string tail.
class CNewPlayerMsg : public CNetMsg {
public:
    CNetPlayerInfo m_playerInfo;  // (dpid/sName/version int)
    char m_version[20];

    CNewPlayerMsg(CNetPlayerInfo* pPlayerInfo, char* version);
};

class CNewMapHeaderInfoMsg : public t_complex_net_message {
public:
    NewSMapHeader m_mapHeader;

    // Complete's receive arm constructs the complex-message base and header
    // before deserialization.
    CNewMapHeaderInfoMsg() {}
    CNewMapHeaderInfoMsg(NewSMapHeader* pMapHeader);
    virtual bool read(TAbstractFile* infile);
    virtual bool write(TAbstractFile* outfile) const;
};

// The re-requested-row reply: one full list row plus the transfer flag and
// row number.
class CGameHeaderInfoMsg : public t_complex_net_message {
public:
    unsigned char m_flag;
    int m_nbr;
    GameSelectionHeadersStruct m_headerInfo;

    CGameHeaderInfoMsg() {}
    CGameHeaderInfoMsg(unsigned char flag, int number,
                       GameSelectionHeadersStruct* header);
    virtual bool read(TAbstractFile* infile);
    virtual bool write(TAbstractFile* outfile) const;
};

class CRandomMapHeaderInfoInitMsg : public CNetMsg {
public:
    unsigned long m_numMaps;

    CRandomMapHeaderInfoInitMsg(unsigned long numMaps)
        : CNetMsg(RS_GAME_HEADER_INFO_INIT_EX,
                  sizeof(CRandomMapHeaderInfoInitMsg))
    {
        m_numMaps = numMaps;
    }
};

class CNewPlayerUpdateProc {
public:
    CNewPlayerUpdateProc(unsigned long dpid);
    bool IsFinished();
    void HeaderRequested(unsigned char flag, int number);
    void HeaderConfirmed();
    virtual void Go();
    virtual void Tick();
    virtual void Finish();
    void RequestConfirmation();
    void HandleRequests();

    unsigned long m_dpid;
    int m_nextHeader;               // next row to send
    std::vector<SHeaderRequest> m_requests;
    unsigned long m_lastSendTime;   // Tick's 75-tick throttle
    bool m_finished;                // Tick-loop delete gate
};

// Complete's derived map-list implementation for the added 1083
// random-map header protocol.
class t_map_list_update : public CNewPlayerUpdateProc {
public:
    t_map_list_update(unsigned long dpid);
    virtual void Go();
    virtual void Tick();
    virtual void Finish();
};

// The per-lobby set of header-transfer jobs: eight slots, ticked from
// WindowHandler every pump. Tick is defined out of class in the TU.
class CNewPlayerUpdateMan {
public:
    CNewPlayerUpdateProc* m_procs[kNumPlayers];

    ~CNewPlayerUpdateMan();

    CNewPlayerUpdateMan();

    bool IsSendingHeaders();

    int GetFirstAvailable();

    CNewPlayerUpdateProc* GetProc(unsigned long dpid);

    void Tick();
    void PlayerDropped(unsigned long dpid);
    void HeaderConfirmed(unsigned long dpid);
    void HeaderRequested(unsigned long dpid, unsigned char flag,
                         int number);
    void NewPlayer(unsigned long dpid);
    void requestMapHeaders(unsigned long dpid);
};

// The free game-selection message pump, passed by address to DoDialogDraw
// alongside HeroWindowHandler. message& (not message*) so it binds the
// int(*)(message&) TDialogHandler.
static int Update(message& msg);

const char* GetResourceBonusCaption(int townType)
{
    switch (townType) {
    case TOWN_RAMPART:
        return GameText->GetText(GENERAL_TEXT_RESOURCE_BONUS_RAMPART_CAPTION);
    case TOWN_TOWER:
        return GameText->GetText(GENERAL_TEXT_RESOURCE_BONUS_TOWER_CAPTION);
    case TOWN_INFERNO:
    case TOWN_CONFLUX:
        return GameText->GetText(GENERAL_TEXT_RESOURCE_BONUS_INFERNO_CAPTION);
    case TOWN_DUNGEON:
        return GameText->GetText(GENERAL_TEXT_RESOURCE_BONUS_DUNGEON_CAPTION);
    default:
        return GameText->GetText(GENERAL_TEXT_RESOURCE_BONUS_DEFAULT_CAPTION);
    }
}

const char* GetResourceBonusDescription(int townType)
{
    switch (townType) {
    case TOWN_RAMPART:
        return GameText->GetText(GENERAL_TEXT_RESOURCE_BONUS_RAMPART_DESCRIPTION);
    case TOWN_TOWER:
        return GameText->GetText(GENERAL_TEXT_RESOURCE_BONUS_TOWER_DESCRIPTION);
    case TOWN_INFERNO:
    case TOWN_CONFLUX:
        return GameText->GetText(GENERAL_TEXT_RESOURCE_BONUS_INFERNO_DESCRIPTION);
    case TOWN_DUNGEON:
        return GameText->GetText(GENERAL_TEXT_RESOURCE_BONUS_DUNGEON_DESCRIPTION);
    default:
        return GameText->GetText(GENERAL_TEXT_RESOURCE_BONUS_DEFAULT_DESCRIPTION);
    }
}

// ============================================================================
// type_map_creation_bar - the modal progress bar around the generator run.
// ============================================================================

type_map_creation_bar::type_map_creation_bar(int totalSteps)
    : type_progress_bar(totalSteps)
{
    m_barSprite = ResourceManager::GetSprite(
        "loadprog.def");
    m_drawnPosition = 0;
    m_window = new TDialogBox(240, 236, 320, 128,
        heroWindow::SAVEBACK | heroWindow::DROP_SHADOW);

    const char* caption = GameText->GetText(GENERAL_TEXT_CREATING_MAP);
    int captionWidth = medFont->get_string_width(caption);
    int captionX = (m_window->width - captionWidth) / 2;
    textWidget* captionWidget = new textWidget(
        captionX, 30, captionWidth, 20, caption,
        "medfont.fnt",
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(captionWidget);

    for (unsigned int i = 0; i < m_widgets.size(); i++)
        m_window->AddWidget(m_widgets[i], -1);
    gpWindowManager->AddWindow(m_window, -1, true);
    updateProgressBar();
    gpWindowManager->UpdateScreen();
}

type_map_creation_bar::~type_map_creation_bar()
{
    gpWindowManager->RemoveWindow(m_window);
    delete m_window;
    if (m_barSprite)
        ResourceManager::Dispose(m_barSprite);
    for (unsigned int i = 0; i < m_widgets.size(); i++)
        delete m_widgets[i];
}

void type_map_creation_bar::updateProgressBar()
{
    if (!m_barSprite)
        return;
    if (m_steps <= 0)
        return;

    int position = m_done * 256 / m_steps;
    int fullRow = position / 16;
    if (position == m_drawnPosition)
        return;
    m_drawnPosition = position;
    int partialRow = position % 16;
    m_window->DrawWindow(false,
        heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);

    for (int i = 0; i < fullRow; i++) {
        m_barSprite->Draw(0, i, 0, 0, m_barSprite->GetWidth(), m_barSprite->GetHeight(),
                        gpWindowManager->screenBitmap,
                        m_window->x + i * 18 + 16, m_window->y + 0x3c,
                        false, false);
    }
    for (int j = 0; j < partialRow; j++) {
        m_barSprite->Draw(0, j, 0, 0, m_barSprite->GetWidth(), m_barSprite->GetHeight(),
                        gpWindowManager->screenBitmap,
                        m_window->x + j * 18 + 16, m_window->y + 0x50,
                        false, false);
    }

    gpWindowManager->UpdateScreen(m_window->x + 16, m_window->y + 60, 288, 16);
    gpWindowManager->UpdateScreen(m_window->x + 16, m_window->y + 80, 288, 16);
}

// The base's SetTotal override.
void type_map_creation_bar::setTotal(int totalSteps)
{
    m_steps = totalSteps;
    updateProgressBar();
}

bool SavedGameExists(char* filename)
{
    char tempText[100];
    sprintf(tempText, "%s%s", filename, suffix);
    chdir("games");
    int file = _open(tempText, 0);
    chdir("..");
    if (file != -1) {
        _close(file);
        return true;
    }
    return false;
}

bool SaveValid(const char* filename)
{
    bool exitFlag = false;

    if (get_available_disk_space() < 0x100000) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_INSUFFICIENT_SAVE_DISK_SPACE),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }
    char tempText[100];
    memset(tempText, 0, sizeof(tempText));
    strcpy(tempText, filename);
    strtok(tempText, ".");
    if (strlen(tempText) != 0) {
        gpWindowManager->dialogReturn = DIALOG_RETURN_ACCEPT;
        if (SavedGameExists(tempText)) {
            sprintf(gText, GameText->GetText(GENERAL_TEXT_OVERWRITE_SAVE_PROMPT_FORMAT), tempText);
            NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
            exitFlag = true;
            strcpy(saved_game_filename, tempText);
            strcpy(g_newGameFileName,
                   tempText);
            strcat(g_newGameFileName,
                   suffix);
        }
    }
    return exitFlag;
}

int saveCurPlayer;

void BackupGameHeaders(game* dest, game* src)
{
    int i;

    dest->sMapHeader = src->sMapHeader;
    dest->sSetup = src->sSetup;
    dest->sCampaign = src->sCampaign;
    dest->bNewCampaignStarted = src->bNewCampaignStarted;
    dest->difficultyRating = src->difficultyRating;
    dest->numDeadPlayers = src->numDeadPlayers;

    if (src == gpGame) {
        saveCurPlayer = giCurPlayer;
    } else {
        giCurPlayer = saveCurPlayer;
    }

    std::copy(src->player, src->player + kNumPlayers, dest->player);

    std::copy(src->heroAllocInfo,
              src->heroAllocInfo + sizeof(src->heroAllocInfo),
              dest->heroAllocInfo);
    std::copy(src->cGameFilename,
              src->cGameFilename + sizeof(src->cGameFilename),
              dest->cGameFilename);
    std::copy(src->playerDead,
              src->playerDead + sizeof(src->playerDead),
              dest->playerDead);
}

// notifyNoSaved, g_wasHuman, g_scenarioListVisibleRows, hMouseThread and
// hEndMouseThreadEvent are defined with a zero, in this order.

// The one-shot empty-save-list notice: WindowHandler tests and clears it
// before showing general-text row 686.
unsigned char notifyNoSaved = 0;
// The eight-seat table SetHumanSlot consults in network load mode before
// the plain unassigned fill.
int g_wasHuman[kNumPlayers] = {0};
// Descriptive name: list population, scrolling and slider resolution use
// this row count (18 normally, 16 in the alternate layout).
static int g_scenarioListVisibleRows = 0;

HANDLE hMouseThread = NULL;
HANDLE hEndMouseThreadEvent = NULL;

unsigned __stdcall ProcessMouse(void* nothing)
{
    while (WaitForSingleObject(hEndMouseThreadEvent, 41) == WAIT_TIMEOUT &&
           !bInShutDown)
        gpMouseManager->CheckUpdate();
    _endthreadex(0);
    return 0;
}

void StartMouseThread()
{
    unsigned threadId;

    if (!hMouseThread) {
        gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
        hEndMouseThreadEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
        if (hEndMouseThreadEvent) {
            gpSoundManager->service_sounds();
            hMouseThread = (HANDLE)_beginthreadex(
                NULL, 0, ProcessMouse, NULL, 0, &threadId);
            if (!hMouseThread) {
                CloseHandle(hEndMouseThreadEvent);
                hEndMouseThreadEvent = NULL;
            }
        }
    }
}

void StopMouseThread()
{
    if (hMouseThread) {
        SetEvent(hEndMouseThreadEvent);
        WaitForSingleObject(hMouseThread, INFINITE);
        CloseHandle(hMouseThread);
        hMouseThread = NULL;
        CloseHandle(hEndMouseThreadEvent);
        hEndMouseThreadEvent = NULL;
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    }
}

void GetGameVersion(char* version)
{
    char filename[351];
    GetModuleFileNameA(NULL, filename, sizeof(filename));
    TFileVersionInfo file_version_info(filename);
    std::string product_version;
    if (file_version_info.GetProductVersion(&product_version))
        strcpy(version, product_version.c_str());
    else
        version[0] = 0;
}

static inline bool HasNonRandomHero(int gamePos)
{
    NewSMapHeader* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    return slotAtt->nonRandomHeroId != eHeroNone;
}

static inline bool HasRandomHero(int gamePos)
{
    NewSMapHeader* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    return slotAtt->hasRandomHero || slotAtt->GenerateHero;
}

bool GameSelectionHeadersStruct::read(TAbstractFile* infile)
{
    m_header.Load(infile, 42);
    infile->read(&m_setup, sizeof(m_setup));
    infile->read(&m_wasHuman, sizeof(m_wasHuman));
    infile->read(&m_heroAvailability, sizeof(m_heroAvailability));
    infile->read(&m_title, sizeof(m_title));
    infile->read(&m_description, sizeof(m_description));
    infile->read(&m_fileTime, sizeof(m_fileTime));
    return !m_saved.Load(infile);
}

bool GameSelectionHeadersStruct::write(TAbstractFile* outfile)
{
    m_header.Save(outfile);
    outfile->write(&m_setup, sizeof(m_setup));
    outfile->write(&m_wasHuman, sizeof(m_wasHuman));
    outfile->write(&m_heroAvailability, sizeof(m_heroAvailability));
    outfile->write(&m_title, sizeof(m_title));
    outfile->write(&m_description, sizeof(m_description));
    outfile->write(&m_fileTime, sizeof(m_fileTime));
    return !m_saved.Save(outfile);
}

bool CGameHeaderInfoMsg::read(TAbstractFile* infile)
{
    m_flag = readValue<unsigned char>(infile) != 0;
    m_nbr = readValue<int>(infile);
    return m_headerInfo.read(infile);
}

bool CGameHeaderInfoMsg::write(TAbstractFile* outfile) const
{
    unsigned char flag = m_flag;
    outfile->write(&flag, 1);
    int number = m_nbr;
    outfile->write(&number, 4);
    return const_cast<GameSelectionHeadersStruct&>(m_headerInfo).write(outfile);
}

bool CNewMapHeaderInfoMsg::read(TAbstractFile* infile)
{
    return !m_mapHeader.Load(infile, 42);
}

bool CNewMapHeaderInfoMsg::write(TAbstractFile* outfile) const
{
    return !const_cast<NewSMapHeader&>(m_mapHeader).Save(outfile);
}

// The host-wait animated dialog.
class CHostWaitDlg : public CAnimatedDlg {
public:

    CHostWaitDlg()
    {
        m_pNetMsg = NULL;
        m_waitForDPID = 0;
    }

    void Wait(unsigned long forWho, const char* text)
    {
        m_waitForDPID = forWho;
        SRand(GameTime::Get());
        int creature;
        do {
            creature = SRandom(0, 111);
        } while (creature == eCreatureArchDevil
                 || creature == eCreatureDevil);
        Setup(text, medFont,
              akCreatureTypeTraits[creature].m_sprite_name, 0);
        DoModal(false);
    }

    // Defined in the class.
    virtual int handle_message(message& msg)
    {
        int ret = CAnimatedDlg::handle_message(msg);
        m_pNetMsg = GetRemoteData(true, NULL);
        if (m_pNetMsg && m_pNetMsg->m_dpidFrom == m_waitForDPID)
            return ExitDialog(msg);
        return ret;
    }

    CNetMsg* m_pNetMsg;
    unsigned long m_waitForDPID;
};

class CLaunchingGameMsg : public CNetMsg {
public:

    CLaunchingGameMsg()
        : CNetMsg(RS_LAUNCHING_GAME, sizeof(CLaunchingGameMsg))
    {
    }
};

class CGameHeaderInfoInitMsg : public CNetMsg {
public:
    unsigned long m_numMaps;
    bool m_netGame;

    CGameHeaderInfoInitMsg(unsigned long numMaps,
                           bool loadGameMode,
                           unsigned long msgSize)
        : CNetMsg(RS_GAME_HEADER_INFO_INIT, msgSize)
    {
        m_numMaps = numMaps;
        m_netGame = loadGameMode;
    }
};

class CGameHeaderInfoInitMsgEx : public CGameHeaderInfoInitMsg {
public:
    char m_version[20];

    CGameHeaderInfoInitMsgEx(char* version, unsigned long numMaps,
                             bool loadGameMode)
        : CGameHeaderInfoInitMsg(numMaps, loadGameMode,
                                 sizeof(CGameHeaderInfoInitMsgEx))
    {
        memset(m_version, 0, sizeof(m_version));
        strncpy(m_version, version, sizeof(m_version) - 1);
    }
};

CGameHeaderInfoEndMsg::CGameHeaderInfoEndMsg()
    : CNetMsg(RS_GAME_HEADER_INFO_END, sizeof(CGameHeaderInfoEndMsg))
{
}

CNewSetupInfoMsg::CNewSetupInfoMsg(SGameSetupOptions* pGameSetupOptions)
    : CNetMsg(RS_NEW_SETUP_INFO, sizeof(CNewSetupInfoMsg))
{
    m_gameSetupOptions = *pGameSetupOptions;
}

CScrollMsg::CScrollMsg(int map, int index)
    : CNetMsg(RS_SCROLL, sizeof(CScrollMsg))
{
    m_currentMap = map;
    m_currentIndex = index;
}

inline CNewMapHeaderInfoMsg::CNewMapHeaderInfoMsg(
    NewSMapHeader* pMapHeader)
    : t_complex_net_message(RS_NEW_MAP_HEADER_INFO)
{
    m_mapHeader = *pMapHeader;
}

// The per-row header broadcast Tick streams (subtype 0x406, 0x84 B).
class CMapFileNameMsg : public CNetMsg {
public:
    unsigned char m_flag;
    int m_nbr;
    char m_mapFileName[0x40];
    TTownType m_townType[8];
    FileTime m_fileTime;

    CMapFileNameMsg(unsigned char flag, int number, char* fileName,
                    TTownType* townTypes, FileTime fileTime)
        : CNetMsg(RS_MAP_FILE_NAME, sizeof(CMapFileNameMsg))
    {
        m_flag = flag;
        m_nbr = number;
        strncpy(m_mapFileName, fileName, 0x3c);
        m_fileTime = fileTime;
        memcpy(m_townType, townTypes, sizeof(m_townType));
    }
};

class CMapHeaderRequestMsg : public CNetMsg {
public:
    unsigned char m_flag;
    int m_nbr;

    CMapHeaderRequestMsg(unsigned char flag, int number)
        : CNetMsg(RS_MAP_HEADER_REQUEST, sizeof(CMapHeaderRequestMsg))
    {
        m_nbr = number;
        m_flag = flag;
    }
};

class CReqHeaderConfirmMsg : public CNetMsg {
public:

    CReqHeaderConfirmMsg()
        : CNetMsg(RS_REQ_HEADER_CONFIRM, sizeof(CReqHeaderConfirmMsg))
    {
    }
};

class CHeaderConfirmMsg : public CNetMsg {
public:

    CHeaderConfirmMsg()
        : CNetMsg(RS_HEADER_CONFIRM, sizeof(CHeaderConfirmMsg))
    {
    }
};

class CSortMapsMsg : public CNetMsg {
public:
    int m_how;
    int m_direction;

    CSortMapsMsg(int how, int direction)
        : CNetMsg(RS_SORT_MAPS, sizeof(CSortMapsMsg))
    {
        m_how = how;
        m_direction = direction;
    }
};

CSetFilterMsg::CSetFilterMsg(int size)
    : CNetMsg(RS_SET_FILTER, sizeof(CSetFilterMsg))
{
    m_filterSize = size;
}

class CRequestHeroFaceMsg : public CNetMsg {
public:
    int m_which;

    CRequestHeroFaceMsg(int which)
        : CNetMsg(RS_REQUEST_HERO_FACE, sizeof(CRequestHeroFaceMsg))
    {
        m_which = which;
    }
};

class CRequestHeroFaceReplyMsg : public CNetMsg {
public:
    int m_pos;
    int m_heroFace;

    CRequestHeroFaceReplyMsg(int pos, int face)
        : CNetMsg(RS_REQUEST_HERO_FACE_REPLY,
                  sizeof(CRequestHeroFaceReplyMsg))
    {
        m_pos = pos;
        m_heroFace = face;
    }
};

class CSetAGRMsg : public CNetMsg {
public:
    int m_gamePos;
    int m_agr;

    CSetAGRMsg(int gamePos, int agr)
        : CNetMsg(RS_SETAGR, sizeof(CSetAGRMsg))
    {
        m_gamePos = gamePos;
        m_agr = agr;
    }
};

class CNewHostMsg : public CNetMsg {
public:
    unsigned long m_dpidHost;

    CNewHostMsg(unsigned long dpidNewHost)
        : CNetMsg(RS_NEW_HOST, sizeof(CNewHostMsg))
    {
        m_dpidHost = dpidNewHost;
    }
};

class CUpdatePlayerPosMsg : public CNetMsg {
public:
    CNetPlayerHandlerPlayer m_netPlayer[kNumPlayers];
    CNetPlayerHandlerPlayer m_compPlayer[kNumPlayers];

    CUpdatePlayerPosMsg(CNetPlayerHandlerPlayer* pNetPlayers,
                        CNetPlayerHandlerPlayer* pCompPlayers);
};

CClickMsg::CClickMsg(int widgetId)
    : CNetMsg(RS_CLICK, sizeof(CClickMsg))
{
    m_widgetId = widgetId;
}

class CTownUpdateMsg : public CNetMsg {
public:
    int m_gamePos;
    TTownType m_town;

    CTownUpdateMsg(int gamePos, TTownType town)
        : CNetMsg(RS_TOWN_UPDATE, sizeof(CTownUpdateMsg))
    {
        m_gamePos = gamePos;
        m_town = town;
    }
};

inline CNewPlayerMsg::CNewPlayerMsg(CNetPlayerInfo* pPlayerInfo,
                                    char* version)
    : CNetMsg(RS_NEW_PLAYER, sizeof(CNewPlayerMsg))
{
    m_playerInfo = *pPlayerInfo;
    strncpy(m_version, version, sizeof(m_version));
}

// The three game-selection description tables: each caches a fixed-count
// prefix of a text resource into a flat char*[] the info panels index. Array
// base = store displacement + 4 (the events precedent).
TTextResource* VCDescriptions;
const char* VictoryText[14];
TTextResource* LCDescriptions;
const char* LossText[4];
const TTextResource* TurnDurationText;
const char* TurnDurations[11];
// Player colour letters for the per-slot "adopb2%c.def" buttons and the
// constructor's panel/flag loaders.
static const char g_playerColorLetters[kNumPlayers] = {
    'r', 'b', 'y', 'g', 'o', 'p', 't', 's'
};
static const int g_turnDurationMinutes[10] = {
    1, 2, 4, 6, 8, 10, 15, 20, 25, 30
};

// The live TSingleSelectionWindow (set for the dialog's lifetime; every
// widget callback and net handler reaches the window through it). All 35
// references sit inside this TU's span, so the cell is file-static.
// Descriptive name from the constructor and the callbacks; original unknown.
static TSingleSelectionWindow* g_singleSelectionWindow;

// The selected campaign row forces the unlimited (10) duration after
// transfer.
bool campaignMode;

class CBadVersionMsg : public CNetMsg {
public:
    char m_version[20];
    char m_errText[80];   // format string

    // Both source builds construct the header, then copy the two bounded
    // strings (20/80 bytes).
    CBadVersionMsg(const char* version, const char* errText)
        : CNetMsg(RS_BAD_VERSION, sizeof(CBadVersionMsg))
    {
        strncpy(m_version, version, sizeof(m_version));
        strncpy(m_errText, errText, sizeof(m_errText));
    }
};

bool InitializeVCDescriptions()
{
    VCDescriptions = ResourceManager::GetText(
        "vcdesc.txt");
    if (!VCDescriptions)
        return false;
    for (int x = 0; x < 14; x++)
        VictoryText[x] = VCDescriptions->GetText(x);
    return true;
}

bool InitializeLCDescriptions()
{
    LCDescriptions = ResourceManager::GetText(
        "lcdesc.txt");
    if (!LCDescriptions)
        return false;
    for (int x = 0; x < 4; x++)
        LossText[x] = LCDescriptions->GetText(x);
    return true;
}

bool InitializeTurnDurationText()
{
    TurnDurationText = ResourceManager::GetText(
        "turndur.txt");
    if (!TurnDurationText)
        return false;
    for (int x = 0; x < 11; x++)
        TurnDurations[x] = TurnDurationText->GetText(x);
    return true;
}

static void SliderChatWindow(int state, heroWindow* parent_window)
{
    g_singleSelectionWindow->OnChatWindowSlider(state);
}

static void SliderDuration(int state, heroWindow* parent_window)
{
    g_singleSelectionWindow->OnDurationSlider(state);
}

static void SliderFileMenu(int state, heroWindow* parent_window)
{
    g_singleSelectionWindow->OnFileMenuSlider(state);
}

// The two seat-array constructions, the four seat counters and the
// human-seat colour / computer-seat name loop.
CNetPlayerHandler::CNetPlayerHandler()
{
    m_playersCount = 0;
    m_playerPos = -1;
    m_unused = -1;
    m_assignedPos = -1;
    for (int i = 0; i < kNumPlayers; ++i) {
        m_humanPlayers[i].m_color = i;
        strcpy(m_computerPlayers[i].sName, GameText->GetText(GENERAL_TEXT_DEFAULT_PLAYER_NAME));
    }
}

bool CNetPlayerHandler::SetNextPlayer(int pos)
{
    CNetPlayerHandlerPlayer* pPlayer = GetPlayerInPos(pos);

    int start = GetUnassignedPlayerPos();
    if (start == -1)
        start = 0;

    if (pPlayer) {
        start = pPlayer->m_color + 1;
        pPlayer->m_playerPos = -1;
    }

    if (pos == m_playerPos) {
        if (m_assignedPos != -1) {
            pPlayer->m_playerPos = m_assignedPos;
            m_assignedPos = -1;
        }
    } else {
        m_playerPos = pos;
        m_unused = -1;
        m_assignedPos = -1;
    }

    if (start >= kNumPlayers) {
        pPlayer->m_playerPos = -1;
        return true;
    }

    int i = start;
    while (i < kNumPlayers) {
        if (m_humanPlayers[i].IsHuman()) {
            m_assignedPos = m_humanPlayers[i].m_playerPos;
            m_humanPlayers[i].m_playerPos = pos;
            m_humanPlayers[i].m_heroIndex = -1;
            m_humanPlayers[i].m_townIndex = -1;
            return true;
        }
        ++i;
    }
    return true;
}

CNetPlayerHandlerPlayer* CNetPlayerHandler::GetPlayerInPos(int pos)
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (m_humanPlayers[i].m_playerPos == pos)
            return &m_humanPlayers[i];
    return NULL;
}

CNetPlayerHandlerPlayer* CNetPlayerHandler::GetCompPlayerInPos(int pos)
{
    return &m_computerPlayers[pos];
}

bool CNetPlayerHandler::AddNewPlayer(CNetPlayerInfo* pNetPlayer)
{
    if (m_playersCount >= kNumPlayers) {
        return false;
    }
    if (PlayerExists(pNetPlayer->dpid))
        return true;
    for (int i = 0; i < kNumPlayers; ++i) {
        if (m_humanPlayers[i].dpid == 0) {
            m_humanPlayers[i].Clear();
            strcpy(m_humanPlayers[i].sName, pNetPlayer->sName);
            m_humanPlayers[i].dpid = pNetPlayer->dpid;
            m_humanPlayers[i].m_version = pNetPlayer->m_version;
            return true;
        }
    }
    return false;
}

bool CNetPlayerHandler::DeletePlayer(unsigned long dpid)
{
    int netPos = GetNetPos(dpid);
    if (netPos == -1)
        return false;

    CNetPlayerHandlerPlayer* player = &m_humanPlayers[netPos];
    player->Clear();
    return true;
}

// The netPos local, an early `return -1` on the not-found arm and the
// playerPos load as the fall-through.
int CNetPlayerHandler::GetGamePos(unsigned long dpid)
{
    int netPos = GetNetPos(dpid);
    if (netPos == -1)
        return -1;
    return m_humanPlayers[netPos].m_playerPos;
}

bool CNetPlayerHandler::PlayerExists(unsigned long dpid)
{
    if (GetNetPos(dpid) != -1)
        return true;
    return false;
}

CNetPlayerHandlerPlayer* CNetPlayerHandler::GetPlayer(unsigned long dpid)
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (m_humanPlayers[i].dpid == dpid)
            return &m_humanPlayers[i];
    return NULL;
}

bool CNetPlayerHandler::IsFaceTaken(int face, int exclude)
{
    CNetPlayerHandlerPlayer* pPlayer;
    for (int i = 0; i < kNumPlayers; ++i) {
        if (i == exclude)
            continue;
        pPlayer = GetPlayerInPos(i);
        if (pPlayer && pPlayer->m_heroIndex != -1) {
            if (pPlayer->m_availableHeroes[pPlayer->m_heroIndex] == face)
                return true;
        }
    }
    return false;
}

int CNetPlayerHandler::GetNetPos(unsigned long dpid)
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (m_humanPlayers[i].dpid == dpid)
            return i;
    return -1;
}

bool CNetPlayerHandler::SetComputer(int pos)
{
    CNetPlayerHandlerPlayer* pPlayer = GetPlayerInPos(pos);
    if (pPlayer)
        pPlayer->m_playerPos = -1;
    return true;
}

int CNetPlayerHandler::GetUnassignedPlayerPos()
{
    for (int i = 0; i < kNumPlayers; ++i) {
        if (m_humanPlayers[i].IsHuman() && m_humanPlayers[i].m_playerPos == -1)
            return i;
    }
    return -1;
}

int CNetPlayerHandler::GetPlayerCount(bool assignedOnly)
{
    int count = 0;
    for (int i = 0; i < kNumPlayers; ++i) {
        if (m_humanPlayers[i].IsHuman()) {
            if (assignedOnly) {
                if (m_humanPlayers[i].m_playerPos != -1)
                    ++count;
            } else {
                ++count;
            }
        }
    }
    return count;
}

void t_map_list_update::Go()
{
    TSingleSelectionWindow* win = g_singleSelectionWindow;
    CRandomMapHeaderInfoInitMsg msg(
        win->m_randomMapHeaders.size());
    TransmitRemoteDataDPID(&msg, m_dpid, false, true);
}

inline CNewPlayerUpdateProc::CNewPlayerUpdateProc(unsigned long dpid)
{
    m_dpid = dpid;
    m_nextHeader = 0;
    m_finished = false;
    m_lastSendTime = 0;
}

inline bool CNewPlayerUpdateProc::IsFinished() { return m_finished; }

void CNewPlayerUpdateProc::HeaderRequested(unsigned char flag, int number)
{
    SHeaderRequest req;
    req.m_flag = flag;
    req.m_number = number;
    m_requests.push_back(req);
}

void CNewPlayerUpdateProc::HeaderConfirmed()
{
    m_finished = true;
    Finish();
}

inline void CNewPlayerUpdateProc::RequestConfirmation()
{
    logFile.Log("Requesting confirmation: %d");
    CReqHeaderConfirmMsg msg;
    TransmitRemoteDataDPID(&msg, m_dpid, false, true);
}

// Stream up to five header rows per throttle window at the joining player.
void t_map_list_update::Tick()
{
    if (GameTime::ElapsedSince(m_lastSendTime) < 75)
        return;

    if (m_nextHeader < g_singleSelectionWindow->m_randomMapHeaders.size()) {
        for (int k = 0; k < 5; ++k) {
            GameSelectionHeadersStruct& header =
                g_singleSelectionWindow->m_randomMapHeaders[m_nextHeader];
            CMapFileNameMsg msg(
                1, m_nextHeader, header.m_setup.cFilename,
                header.m_setup.alignment, header.m_fileTime);
            TransmitRemoteDataDPID(&msg, m_dpid, true, false);
            ++m_nextHeader;
            if (m_requests.size() > 0)
                HandleRequests();
            if (m_nextHeader >= g_singleSelectionWindow->m_randomMapHeaders.size()) {
                RequestConfirmation();
                break;
            }
        }
    } else if (m_requests.size() > 0) {
        HandleRequests();
        RequestConfirmation();
    }

    m_lastSendTime = GameTime::Get();
}

inline void CNewPlayerUpdateProc::HandleRequests()
{
    int count = m_requests.size();
    if (count == 0)
        return;
    for (int i = 0; i < count; ++i) {
        GameSelectionHeadersStruct* row;
        if (m_requests[i].m_flag)
            row = &g_singleSelectionWindow->m_randomMapHeaders[m_requests[i].m_number];
        else
            row = &g_singleSelectionWindow->m_fileHeaders[m_requests[i].m_number];
        CGameHeaderInfoMsg msg(m_requests[i].m_flag,
                               m_requests[i].m_number, row);
        msg.sendToDPID(m_dpid, true, true);
    }
    m_requests.clear();
}

void t_map_list_update::Finish()
{
    CGameHeaderInfoEndMsg endMsg;
    TransmitRemoteDataDPID(&endMsg, m_dpid, false, true);

    CSetFilterMsg filterMsg(g_singleSelectionWindow->filterSize);
    TransmitRemoteDataDPID(&filterMsg, m_dpid, false, true);

    CScrollMsg scrollMsg(g_singleSelectionWindow->currentMap,
                         g_singleSelectionWindow->currentIndex);
    TransmitRemoteDataDPID(&scrollMsg, m_dpid, false, true);
}

void CNewPlayerUpdateProc::Go()
{
    CGameHeaderInfoInitMsgEx initMsg(
        g_singleSelectionWindow->gameVersion,
        g_singleSelectionWindow->m_fileHeaders.size(),
        g_singleSelectionWindow->loadMode);
    TransmitRemoteDataDPID(&initMsg, m_dpid, false, true);
}

void CNewPlayerUpdateProc::Tick()
{
    if (GameTime::ElapsedSince(m_lastSendTime) < 75)
        return;

    if (m_nextHeader < g_singleSelectionWindow->m_fileHeaders.size()) {
        for (int i = 0; i < 5; ++i) {
            if (g_singleSelectionWindow->loadMode) {
                CGameHeaderInfoMsg msg(
                    0, m_nextHeader,
                    &g_singleSelectionWindow->m_fileHeaders[m_nextHeader]);
                msg.sendToDPID(m_dpid, true, true);
            } else {
                GameSelectionHeadersStruct& header =
                    g_singleSelectionWindow->m_fileHeaders[m_nextHeader];
                CMapFileNameMsg msg(
                    0, m_nextHeader, header.m_setup.cFilename,
                    header.m_setup.alignment, header.m_fileTime);
                TransmitRemoteDataDPID(&msg, m_dpid, true, false);
            }

            ++m_nextHeader;
            if (m_requests.size() > 0)
                HandleRequests();
            if (m_nextHeader >= g_singleSelectionWindow->m_fileHeaders.size()) {
                RequestConfirmation();
                break;
            }
        }
    } else if (m_requests.size() > 0) {
        HandleRequests();
        RequestConfirmation();
    }

    m_lastSendTime = GameTime::Get();
}

CGameHeaderInfoMsg::CGameHeaderInfoMsg(
    unsigned char flag, int number, GameSelectionHeadersStruct* pHeader)
    : t_complex_net_message(RS_GAME_HEADER_INFO)
{
    m_flag = flag;
    m_nbr = number;
    m_headerInfo = *pHeader;
}

// Ticks every live transfer job and reaps the finished ones. The manager
// owns eight CNewPlayerUpdateProc pointers.
CNewPlayerUpdateMan::~CNewPlayerUpdateMan()
{
    for (int i = 0; i < kNumPlayers; ++i) {
        if (m_procs[i])
            delete m_procs[i];
    }
}

void CNewPlayerUpdateMan::Tick()
{
    for (int i = 0; i < kNumPlayers; ++i) {
        if (m_procs[i]) {
            m_procs[i]->Tick();
            if (m_procs[i]->IsFinished()) {
                delete m_procs[i];
                m_procs[i] = NULL;
            }
        }
    }
}

inline bool CNewPlayerUpdateMan::IsSendingHeaders()
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (m_procs[i])
            return true;
    return false;
}

inline int CNewPlayerUpdateMan::GetFirstAvailable()
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (m_procs[i] == NULL)
            return i;
    return -1;
}

inline CNewPlayerUpdateProc* CNewPlayerUpdateMan::GetProc(unsigned long dpid)
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (m_procs[i] && m_procs[i]->m_dpid == dpid)
            return m_procs[i];
    return NULL;
}

// The chat/duration/file-menu slider.
class CChatSlider : public slider {
public:

    CChatSlider(int x, int y, int w, int h, int id, int num,
                TSliderFunction func, EGraphics graphics, int page)
        : slider(x, y, w, h, id, num, func, graphics, page, false)
    {
    }

    virtual void SetResolution(int num);
    virtual void SetState(int state);
};

// The chat text widget.
class CChatWidget : public textWidget {
public:
    class CChatSave : public Bitmap16Bit {
    public:
        bool m_saved;

        CChatSave(int w, int h) : Bitmap16Bit(w, h)
        {
            m_saved = false;
        }

        void Save(int x, int y)
        {
            m_saved = true;
            Grab(gpWindowManager->screenBitmap, x, y);
        }

        bool IsSaved() { return m_saved; }
    };

    CChatWidget(int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight, const char* textString,
                const char* textFontName, font::TColor color, int textWidgetId,
                unsigned justify, int back_color, int textWidgetStyle)
        : textWidget(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight, textString, textFontName, color, textWidgetId,
                     justify, back_color, textWidgetStyle)
    {
        m_save = new CChatSave(textWidgetWidth, textWidgetHeight);
    }

    virtual ~CChatWidget();
    virtual void Draw() const;

    void SaveBackground() const
    {
        if (!m_save)
            return;
        m_save->Save(x + parentWindow->x,
                     y + parentWindow->y);
    }

    void RestoreBackground() const
    {
        m_save->Draw(0, 0, width, height,
                     gpWindowManager->screenBitmap,
                     x + parentWindow->x,
                     y + parentWindow->y, false);
    }

    CChatSave* m_save;
};

// The lobby chat-entry subtype.
class CSingleSelectionChatEdit : public CChatEdit {
public:

    CSingleSelectionChatEdit(
        int textWidgetX, int textWidgetY, int w, int h, int textSize, char* text,
        char* fontName, font::TColor color,
        font::EJustify justification,
        char* backgroundIcon, int backgroundFrame, int textWidgetId, int textWidgetStyle,
        int readType, int insetX, int insetY)
        : CChatEdit(textWidgetX, textWidgetY, w, h, textSize, const_cast<char*>(text),
                    const_cast<char*>(fontName), color, justification,
                    const_cast<char*>(backgroundIcon), backgroundFrame, textWidgetId,
                    textWidgetStyle, readType, insetX, insetY)
    {
    }

    virtual void SendChat(const char* text, int toWho);
    virtual bool IgnoreKey(message* msg);
};

class CEnterNameEdit : public textEntryWidget {
public:

    CEnterNameEdit(int textWidgetX, int textWidgetY, int w, int h, int textSize,
                   char* text, char* fontName,
                   font::TColor color, font::EJustify justification,
                   char* backgroundIcon, int backgroundFrame, int textWidgetId,
                   int textWidgetStyle, int readType, int insetX, int insetY)
        : textEntryWidget(textWidgetX, textWidgetY, w, h, textSize, text, fontName, color,
                          justification, backgroundIcon, backgroundFrame, textWidgetId,
                          textWidgetStyle, readType, insetX, insetY)
    {
    }

    virtual void OnKillFocus();
    virtual int OnKeyPress(message* msg);
    int OnEnter();
};

// The committed name lands in three places.
int CEnterNameEdit::OnEnter()
{
    int pos;
    pos = id - 353;
    hide();
    g_singleSelectionWindow->OnNameChange(pos, GetText());
    return 1;
}

class CSaveGameEdit : public textEntryWidget {
public:

    CSaveGameEdit(int textWidgetX, int textWidgetY, int w, int h, int textSize,
                  char* text, char* fontName,
                  font::TColor color, unsigned justification,
                  char* backgroundIcon, int backgroundFrame, int textWidgetId,
                  int textWidgetStyle, int readType, int insetX, int insetY)
        : textEntryWidget(textWidgetX, textWidgetY, w, h, textSize, text, fontName, color,
                          justification, backgroundIcon, backgroundFrame, textWidgetId,
                          textWidgetStyle, readType, insetX, insetY)
    {
    }

    virtual int OnKeyPress(message* msg);
    virtual bool IgnoreKey(message* msg);
};

// SendSetupInfo copies the flag and the eight random-map options into the
// message one field at a time; memcpy (rep movsd) or passing them through
// the CNewSetupInfoMsg constructor do not match.
void CNewPlayerUpdateProc::Finish()
{
    CGameHeaderInfoEndMsg endMsg;
    TransmitRemoteDataDPID(&endMsg, m_dpid, false, true);

    CSetFilterMsg filterMsg(g_singleSelectionWindow->filterSize);
    TransmitRemoteDataDPID(&filterMsg, m_dpid, false, true);

    CScrollMsg scrollMsg(g_singleSelectionWindow->currentMap,
                         g_singleSelectionWindow->currentIndex);
    TransmitRemoteDataDPID(&scrollMsg, m_dpid, false, true);

    g_singleSelectionWindow->SendSetupInfo(m_dpid);

    if (g_singleSelectionWindow->inAdvancedOptions) {
        CClickMsg clickMsg(129);
        TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
    } else {
        if (g_singleSelectionWindow->inScenarioOptions) {
            CClickMsg clickMsg(128);
            TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
        } else if (g_singleSelectionWindow->m_inFilterOptions) {
            CClickMsg clickMsg(130);
            TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
        }
    }

    CClickMsg clickMsg(gpGame->sSetup.difficulty + 107);
    TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
    g_singleSelectionWindow->SendPlayerPositions(m_dpid);
    g_singleSelectionWindow->CheckFaces();
    g_singleSelectionWindow->SendPlayerFaces();
}

CUpdatePlayerPosMsg::CUpdatePlayerPosMsg(
    CNetPlayerHandlerPlayer* pNetPlayers,
    CNetPlayerHandlerPlayer* pCompPlayers)
    : CNetMsg(RS_UPDATE_PLAYER_POS, sizeof(CUpdatePlayerPosMsg))
{
    memcpy(m_netPlayer, pNetPlayers, sizeof(m_netPlayer));
    memcpy(m_compPlayer, pCompPlayers, sizeof(m_compPlayer));
}

TSingleSelectionWindow::TSingleSelectionWindow(int gameMode)
    : CAdvPopup(0, 0, 800, 600, 0)
{
    StartMouseThread();

    campaignMode = (gpWindowManager->dialogReturn
                        == SINGLE_SELECTION_LAUNCHED_FROM_CAMPAIGN
                    || gbInCampaign != 0);
    g_singleSelectionWindow = this;
    saveGameMode = false;
    loadMode = false;
    m_randomMapMode = false;
    g_scenarioListVisibleRows = 18;

    m_commonGameContext = g_installedGameContext;
    m_townHeadingId = 341;
    if (g_installedGameContext == GAME_CONTEXT_AB
        || g_installedGameContext == GAME_CONTEXT_COMPLETE)
        m_townHeadingId = 342;

    if (gameMode == SINGLE_SELECTION_LOAD_GAME) {
        loadMode = true;
    } else if (gameMode == SINGLE_SELECTION_SAVE_GAME) {
        saveGameMode = true;
        textIndex = -1;
        memset(saved_game_filename, 0, sizeof(saved_game_filename));
        saveHeader = new game;
        BackupGameHeaders(saveHeader, gpGame);
        g_scenarioListVisibleRows = 16;
    }

    if (!loadMode && !saveGameMode && gbRemoteOn && pDPlay)
        pDPlay->SetNetMsgHandler(&netMsgHandler);

    logFile.Log(
        "TSingleSelectionWindow::IsHost()=%d",
        IsHost());

    notifyNoSaved = 0;
    receivedMaps = false;
    chatWidget = NULL;
    nameList1 = NULL;
    nameList2 = NULL;
    mapChanged = true;
    chatEdit = NULL;
    sortDirection = 0;
    sortWhich = 0;
    filterSize = 0;
    pNewPlayerUpdateMan = NULL;
    chatShowing = false;
    receivingMaps = false;
    saveGameEdit = NULL;
    durationSlider = NULL;
    durationIndex = gpGame->sSetup.turnDuration;

    flagBack = new CSaveScreen(310, 25);
    // The named heading color precedes GetGameVersion.
    font::TColor headerFont = font::PRIMARY_HIGHLIGHT;
    GetGameVersion(gameVersion);

    inAdvancedOptions = false;
    scenarioOptionsStarted = false;
    inScenarioOptions = false;
    m_inFilterOptions = false;
    m_randomMapSelected = false;
    clickTime = GameTime::Get();

    int i;
    if (!saveGameMode) {
        for (i = 0; i < kNumPlayers; ++i)
            gpGame->player[i].Init();
    }

    Widgets.reserve(111);

    sprintf(gText, "gamselb%d.pcx", Random(1, 100) < 51);
    bitmapBorder16* backdrop = new bitmapBorder16(
        0, 0, 800, 600, 100, gText, 0x800);
    Widgets.push_back(backdrop);
    backdrop->borderBitmap16->Draw(0, 0, backdrop->borderBitmap16->GetWidth(),
        backdrop->borderBitmap16->GetHeight(), gpWindowManager->screenBitmap,
        backdrop->x + x, backdrop->y + y, false);

    // Its stored owner is distinct from the handicap widget w.
    bitmapBorder* tempBack = new bitmapBorder(
        396, 6, 370, 585, 100, "GSelPop1.pcx", 0x800);
    Widgets.push_back(tempBack);
    tempBack->borderBitmap->Draw(0, 0, tempBack->borderBitmap->GetWidth(),
        tempBack->borderBitmap->GetHeight(), gpWindowManager->screenBitmap,
        tempBack->x + x, tempBack->y + y, false);

    tempBack = new bitmapBorder(3, 6, 575, 585, SCENARIO_BACKGROUND_ID,
                               "SCSelBck.pcx", 0x800);
    tempBack->hide();
    Widgets.push_back(tempBack);

    Widgets.push_back(new textWidget(
        25, 23, 367, 23, NewLoadSaveText[saveGameMode ? 2 : (loadMode ? 1 : 0)],
        "medfont.fnt", font::HEADING_HIGHLIGHT, NEW_LOAD_SAVE_TEXT_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));

    if ((!loadMode && !saveGameMode) || (loadMode && IsMultiPlayer())) {
        tempBack = new bitmapBorder(3, 6, 557, 585, ADVANCED_BACKGROUND_ID,
                                   "AdvOptBk.pcx", 0x800);
        tempBack->hide();
        Widgets.push_back(tempBack);

        tempBack = new bitmapBorder(3, 6, 557, 585, SSW_RANDOM_MAP_BACKGROUND,
                                   "RanMapBk.pcx", 0x800);
        tempBack->hide();
        Widgets.push_back(tempBack);
    }

    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_SCENARIO_PLAYER_DIFFICULTY));
    Widgets.push_back(new textWidget(
        414, 435, 334, 19, gText, "smalfont.fnt", headerFont,
        132, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_RATING));
    Widgets.push_back(new textWidget(
        665, 435, 84, 19, gText, "smalfont.fnt", headerFont,
        133, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        414, 435, 90, 19, GameText->GetText(GENERAL_TEXT_SCENARIO_MAP_DIFFICULTY_LABEL), "smalfont.fnt",
        headerFont, 134,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        422, 27, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_NAME_LABEL), "smalfont.fnt",
        headerFont, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        422, 137, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL), "smalfont.fnt",
        headerFont, SCENARIO_DESC_ID, font::VERT_CENTER_JUSTIFIED, 0, 8));

    m_descriptionWidget = new CScrollTextWidget(
        "", 422, 155, 319, 115, "smalfont.fnt",
        font::WHITE, slider::BLUE);
    Widgets.push_back(m_descriptionWidget);

    Widgets.push_back(new textWidget(
        422, 288, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_VICTORY_CONDITION_LABEL), "smalfont.fnt",
        headerFont, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new textWidget(
        422, 344, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_LOSS_CONDITION_LABEL), "smalfont.fnt",
        headerFont, 100, font::VERT_CENTER_JUSTIFIED, 0, 8));

    if (gbRemoteOn && !saveGameMode) {
        chatToggle = new textButton(
            622, 81, 128, 20, CHAT_DESC_ID, "gspbut2.def", "",
            "smalfont.fnt", 0, 1, false, 15, 2, font::WHITE);
        Widgets.push_back(chatToggle);
    }

    Widgets.push_back(new iconWidget(
        714, 28, 29, 23, 189, "scnrmpsz.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN));
    // The two team headings share this lexical phase.
    {
        sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_ALLIES));
        widget* allies = new textWidget(
            414, 403, 44, 23, gText, "smalfont.fnt", font::WHITE, 100,
            font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, 8);
        Widgets.push_back(allies);
        sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_ENEMIES));
        widget* enemies = new textWidget(
            579, 403, 58, 23, gText, "smalfont.fnt", font::WHITE, ENEMY_TEXT_ID,
            font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, 8);
        Widgets.push_back(enemies);

        if (saveGameMode || (loadMode && !IsMultiPlayer())) {
            allies->hide();
            enemies->hide();
        }
    }

    for (i = 0; i < kNumPlayers; ++i) {
        widget* w = new iconWidget(
            460 + i * 15, 405, 15, 20, ALLY_FLAG1_ID + i, "itgflags.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        w->hide();
        Widgets.push_back(w);

        w = new iconWidget(
            640 + i * 15, 405, 15, 20, ENEMY_FLAG1_ID + i, "itgflags.def",
            0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
        w->hide();
        Widgets.push_back(w);
    }

    if (!saveGameMode && (!loadMode || IsMultiPlayer()))
        Widgets.push_back(new CHotspotWidget(456, 402, 310, 25, FLAG_RCLICK_ID));

    for (i = 0; i < g_scenarioListVisibleRows; ++i) {
        textWidget* tempText = new textWidget(
            57, 122 + i * 25, 314, 25, NULL,
            "smalfont.fnt", font::WHITE, SCENARIO_NAME_1_ID + i,
            font::CENTER_JUSTIFIED, 0, 8);
        tempText->hide();
        Widgets.push_back(tempText);
    }

    if (saveGameMode) {
        Widgets.push_back(new bitmapBorder(
            3, 520 - y, 399, 65, SAVE_GAME_STRIP, "gsstrip.pcx", 0x800));
        strtok(g_newGameFileName,
               ".");
        saveGameEdit = new CSaveGameEdit(
            35, 542, 342, 21, 61,
            g_newGameFileName,
            "smalfont.fnt", font::WHITE, font::VERT_CENTER_JUSTIFIED,
            NULL, 0, 160, 0x100, 0, 7, 5);
        Widgets.push_back(saveGameEdit);
    }

    Widgets.push_back(new button(
        161, 52, 44, 33, SMALL_FILTER_ID, "scsmbut.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        208, 52, 44, 33, MEDIUM_FILTER_ID, "scmdbut.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        255, 52, 44, 33, LARGE_FILTER_ID, "sclgbut.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        302, 52, 44, 33, EXTRALARGE_FILTER_ID, "scxlbut.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        349, 52, 44, 33, ALL_FILTER_ID, "scalbut.def", 0, 1, false, 0, 2));

    Widgets.push_back(new button(
        26, 92, 31, 28, SORT_NUMBER_ID, "scbutt1.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        58, 92, 32, 28, SORT_SIZE_ID, "scbutt2.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        91, 92, 32, 28, SSW_SORT_VERSION, "ScButCp.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        124, 92, 184, 33, SORT_ALPHA_ID, "scbutt3.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        309, 92, 32, 28, SORT_VICTORY_ID, "scbutt4.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        342, 92, 32, 28, SORT_LOSS_ID, "scbutt5.def", 0, 1, false, 0, 2));

    int sliderHeight = 480;
    if (saveGameMode)
        sliderHeight = 428;
    fileSlider = new slider(
        375, 92, 16, sliderHeight, SLIDER_FILEMENU_ID, 10, SliderFileMenu,
        slider::BLUE, g_scenarioListVisibleRows, false);
    fileSlider->hide();
    Widgets.push_back(fileSlider);

    widget* w;
    char flagName[256];
    char tempName[100];
    char flagColors[] = "RBYGOPTS";
    if ((!loadMode && !saveGameMode) || (loadMode && IsMultiPlayer())) {
        durationSlider = new slider(
            58, 557, 194, 16, SLIDER_DURATION_ID, 11, SliderDuration,
            slider::BLUE, 0, false);
        durationSlider->hide();
        Widgets.push_back(durationSlider);

        for (i = 0; i < kNumPlayers; ++i) {
            sprintf(flagName, "AOFLGB%c.DEF", flagColors[i]);
            Widgets.push_back(new button(
                14 - x, (133 + i * 50) - y - 3, 42, 50, 263 + i,
                flagName, 0, 1, false, 0, 2));

            Widgets.push_back(new textWidget(
                62, (133 + i * 50) + 18, 46, 24, GameText->GetText(GENERAL_TEXT_HUMAN),
                "tiny.fnt", font::WHITE, 199 + i,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                0, 8));

            sprintf(tempName, "adopb2%c.def", g_playerColorLetters[i]);
            if (IsMultiPlayer()) {
                w = new textButton(
                    110, (133 + i * 50) + 18, 50, 24, 207 + i,
                    tempName, HandiText[0], "tiny.fnt",
                    0, 1, false, 0, 2, font::WHITE);
            } else {
                w = new button(
                    110, (133 + i * 50) + 18, 50, 24, 207 + i,
                    tempName, 0, 1, false, 0, 2);
            }
            Widgets.push_back(w);

            Widgets.push_back(new button(
                164, (133 + i * 50), 11, 24, 215 + i,
                "adoplfa.def", 0, 1, false, 0, 2));
            Widgets.push_back(new button(
                225, (133 + i * 50), 11, 24, 223 + i,
                "adoprta.def", 1, 0, false, 0, 2));
            Widgets.push_back(new button(
                240, (133 + i * 50), 11, 24, 231 + i,
                "adoplfa.def", 0, 1, false, 0, 2));
            Widgets.push_back(new button(
                301, (133 + i * 50), 11, 24, 239 + i,
                "adoprta.def", 1, 0, false, 0, 2));
            Widgets.push_back(new button(
                316, (133 + i * 50), 11, 24, 247 + i,
                "adoplfa.def", 0, 1, false, 0, 2));
            Widgets.push_back(new button(
                377, (133 + i * 50), 11, 24, 255 + i,
                "adoprta.def", 1, 0, false, 0, 2));

            Widgets.push_back(new textWidget(
                62, (133 + i * 50) - 3, 97, 17, GameText->GetText(GENERAL_TEXT_DEFAULT_PLAYER_NAME),
                "smalfont.fnt", font::PRIMARY, 345 + i,
                font::CENTER_JUSTIFIED, 0, 8));
            Widgets.push_back(new CHotspotWidget(
                252, (133 + i * 50) - 3, 48, 32, 362 + i));
            Widgets.push_back(new CHotspotWidget(
                176, (133 + i * 50) - 3, 48, 32, 370 + i));
            Widgets.push_back(new CHotspotWidget(
                328, (133 + i * 50) - 3, 48, 32, 378 + i));

            if (!IsMultiPlayer()) {
                CEnterNameEdit* edit = new CEnterNameEdit(
                    62, (133 + i * 50) - 3, 97, 17, 21, "",
                    "smalfont.fnt", font::PRIMARY, font::LEFT_JUSTIFIED,
                    NULL, 0, 353 + i, 0x100, 0, 7, 5);
                edit->hide();
                edit->SetAutoDraw(true);
                Widgets.push_back(edit);
            }
        }

        Widgets.push_back(new textWidget(
            58, 90, 104, 36, GameText->GetText(GENERAL_TEXT_PLAYER_NAME_HANDICAP_HEADER),
            "smalfont.fnt", headerFont, PLAYER_HANDICAP_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
        Widgets.push_back(new textWidget(
            163, 90, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_TOWN_HEADER),
            "smalfont.fnt", headerFont, m_townHeadingId,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
        Widgets.push_back(new textWidget(
            239, 90, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_HERO_HEADER),
            "smalfont.fnt", headerFont, STARTING_HERO_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
        Widgets.push_back(new textWidget(
            315, 90, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_BONUS_HEADER),
            "smalfont.fnt", headerFont, STARTING_BONUS_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
        Widgets.push_back(new textWidget(
            58, 534, 334, 20, GameText->GetText(GENERAL_TEXT_PLAYER_TURN_DURATION_HEADER),
            "smalfont.fnt", headerFont, TURN_DURATION_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    }

    if (gbRemoteOn && !saveGameMode) {
        chatWidget = new CChatWidget(
            416, 131, 315, 128, NULL,
            "smalfont.fnt", font::CHAT, CHAT_TEXT_ID,
            font::BOTTOM_JUSTIFIED, 0, 8);
        chatSlider = new CChatSlider(
            733, 133, 16, 126, SLIDER_CHATWINDOW_ID, 0, SliderChatWindow,
            slider::BLUE, 0);
        chatSlider->SetResolution(0);
        chatSlider->SetState(0);
        chatMan.UpdateWidget(chatWidget, false, 5);
        chatMan.SetPosition(-1);

        CSingleSelectionChatEdit* edit =
            new CSingleSelectionChatEdit(
                415, 259, 334, 16, 127, "",
                "smalfont.fnt", font::WHITE, font::LEFT_JUSTIFIED,
                "ircentry.pcx", 0, CHAT_ENTRY_ID, 0x100, 0, 7, 5);
        chatEdit = edit;
        bitmapBorder* chatBack = new bitmapBorder(
            412, 282, 340, 114, CHAT_PLUG_ID, "CHATPLUG.pcx", 0x800);
        nameList1 = new textWidget(
            419, 287, 156, 103, NULL,
            "smalfont.fnt", font::PRIMARY, CHAT_PLAYER_ID,
            font::LEFT_JUSTIFIED, 0, 8);
        nameList2 = new textWidget(
            584, 287, 156, 103, NULL,
            "smalfont.fnt", font::PRIMARY, CHAT_PLAYER_ID,
            font::LEFT_JUSTIFIED, 0, 8);

        Widgets.push_back(chatBack);
        Widgets.push_back(new bitmapBorder(
            730, 133, 19, 126, SSW_CHAT_SLIDER_BACKGROUND, "selslide.pcx", 0x800));
        Widgets.push_back(chatSlider);
        Widgets.push_back(chatWidget);
        Widgets.push_back(chatEdit);
        Widgets.push_back(nameList1);
        Widgets.push_back(nameList2);
        chatEdit->SetFocus(true);
    }

    if ((!loadMode && !saveGameMode) || (loadMode && IsMultiPlayer())) {
        createRandomMapOptionWidgets();
        if (loadMode)
            Widgets.push_back(new textButton(
                414, 81, 200, 20, SCENARIO_OPTIONS_ID, "gspbutt.def",
                GameText->GetText(GENERAL_TEXT_SHOW_SAVED_GAMES), "smalfont.fnt",
                0, 1, false, 31, 2, font::WHITE));
        else
            Widgets.push_back(new textButton(
                414, 81, 200, 20, SCENARIO_OPTIONS_ID, "gspbutt.def",
                GameText->GetText(GENERAL_TEXT_SHOW_AVAILABLE_SCENARIOS), "smalfont.fnt",
                0, 1, false, 31, 2, font::WHITE));
        Widgets.push_back(new textButton(
            414, 509, 200, 20, ADVANCED_OPTIONS_ID, "gspbutt.def",
            GameText->GetText(GENERAL_TEXT_SHOW_ADVANCED_OPTIONS), "smalfont.fnt",
            0, 1, false, 30, 2, font::WHITE));
        if (g_installedGameContext == GAME_CONTEXT_AB
            || g_installedGameContext == GAME_CONTEXT_COMPLETE) {
            Widgets.push_back(new textButton(
                414, 105, 200, 20, SSW_RANDOM_MAP_OPTIONS, "gspbutt.def",
                GameText->GetText(GENERAL_TEXT_RANDOM_MAP_BUTTON), "smalfont.fnt",
                0, 1, false, 19, 2, font::WHITE));
        }
    }

    Widgets.push_back(new button(
        506, 456, 30, 46, EASY_ID, "gspbut3.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        538, 456, 30, 46, NORMAL_ID, "gspbut4.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        570, 456, 30, 46, HARD_ID, "gspbut5.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        602, 456, 30, 46, EXPERT_ID, "gspbut6.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        634, 456, 30, 46, IMPOSSIBLE_ID, "gspbut7.def", 0, 1, false, 0, 2));

    // resource/key selection and both navigation buttons.
    const char* t = "scnrbeg.def";
    int key = 48;
    if (loadMode) {
        t = "scnrlod.def";
        key = 38;
    } else if (saveGameMode) {
        t = "scnrsav.def";
        key = 31;
    }
    button* b = new button(
        414, 535, 166, 40, BEGIN_ID, t,
        0, 1, false, key, 2);
    if (loadMode)
        b->set_hotkey(KEYCODE_ENTER);
    Widgets.push_back(b);

    // Complete campaign saves may only return from an unfinished scenario.
    if (gbInCampaign) {
        if (!gpGame->sCampaign.getCurrentScenario()->m_completed) {
            Widgets.push_back(new button(
                584, 535, 166, 40, BACK_ID, "scnrback.def",
                0, 1, false, 1, 2));
        }
    } else {
        Widgets.push_back(new button(
            584, 535, 166, 40, BACK_ID, "scnrback.def",
            0, 1, false, 1, 2));
    }

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    m_versionIcon = ResourceManager::GetSprite("ScSelC.def");
    VictoryIcon = ResourceManager::GetSprite("scnrvict.def");
    LossIcon = ResourceManager::GetSprite("scnrloss.def");
    TownPix = ResourceManager::GetSprite("itpa.def");
    heroSpecificAbility = ResourceManager::GetSprite("un44.def");
    const int randomPortrait = kNumHeroPortraits;
    for (i = 0; i < randomPortrait; ++i)
        HeroPix[i] = ResourceManager::GetBitmap816(
            akHeroTraits[i].m_small_portrait_name);
    HeroPix[randomPortrait] = ResourceManager::GetBitmap816("hpsrand.pcx");
    Resource = ResourceManager::GetSprite("ScnrStar.def");

    for (i = 0; i < kNumPlayers; ++i) {
        sprintf(tempName, "adop%cpnl.pcx", g_playerColorLetters[i]);
        Panels[i] = ResourceManager::GetBitmap816(tempName);
        sprintf(tempName, "adopflg%c.pcx", g_playerColorLetters[i]);
        Flags[i] = ResourceManager::GetBitmap816(tempName);
    }
    randomTown = ResourceManager::GetBitmap816("hpsrand0.pcx");
    randomHero = ResourceManager::GetBitmap816("hpsrand1.pcx");
    noHero = ResourceManager::GetBitmap816("hpsrand6.pcx");
    currentIndex = 0;
    currentMap = 0;

    if (loadMode)
        SetupLoadGameMode();
    else if (!saveGameMode)
        SetupNewGameMode();
    StopMouseThread();

    if (SelectionHeaders.size() > 0 || saveGameMode)
        SetDifficultyHiLite();
    SetHumanSlot();

    if (gbRemoteOn && !saveGameMode)
        pNewPlayerUpdateMan = new CNewPlayerUpdateMan;

    if ((loadMode && !gbRemoteOn) || saveGameMode) {
        SetupScenarioOptions(false);
    } else {
        hideRandomMapOptions();
        TurnOffScenarioOptions();
        TurnOffAdvancedOptions();
    }
    UpdateMainWindow();

    if (gbRemoteOn && !saveGameMode) {
        TurnChatOn(false);
        if (!IsHost())
            GetWidget(BEGIN_ID)->enable(false);
    }

    SetHelpText(gSingleSelectionHelp + 4, 104, 345, false);
    for (i = 0; i < kNumPlayers; ++i) {
        ArtifactGoldResource[i] = NEW_MAP_BONUS_RANDOM;
        playerHeroFaces[i] = eHeroNone;
    }

    if (saveGameMode) {
        SetFocus(160);
        saveGameEdit->SetAutoDraw(true);
        if (SelectionHeaders.size() == 0)
            SetCurrentMap(-1, false);
        UpdateAllyEnemyFlags(false);
    }
    if (saveGameMode || loadMode) {
        for (int i = EASY_ID; i <= IMPOSSIBLE_ID; ++i)
            GetWidget(i)->enable(false);
    }
}

CNewPlayerUpdateMan::CNewPlayerUpdateMan()
{
    int i;
    for (i = 0; i < static_cast<int>(sizeof(m_procs) / sizeof(m_procs[0])); ++i)
        m_procs[i] = 0;
}

void CChatSlider::SetResolution(int num)
{
    if (num > 0)
        numStates = num;
    else
        numStates = 1;
    if (numStates < currentState) {
        currentState = numStates;
        oldState = numStates;
    }
}

void CChatSlider::SetState(int state)
{
    int n = numStates;
    if (state >= n)
        state = n - 1;
    if (state < 0)
        state = 0;
    currentState = state;
    oldState = state;
    if (n <= 1)
        knobPos = 0x10;
    else
        knobPos = knobRange * state / (n - 1) + 0x10;
}

void CChatWidget::Draw() const
{
    if (!m_save->IsSaved())
        SaveBackground();
    else
        RestoreBackground();
    textWidget::Draw();
}

CChatWidget::~CChatWidget()
{
    delete m_save;
}

void CSingleSelectionChatEdit::SendChat(const char* sChat, int toWho)
{
    g_singleSelectionWindow->SendChat(NET_BROADCAST_DPID, sChat);
}

bool CSingleSelectionChatEdit::IgnoreKey(message* msg)
{
    switch (msg->codeX) {
    case KEYCODE_ESCAPE:
    case KEYCODE_KP_8:
    case KEYCODE_KP_9:
    case KEYCODE_KP_2:
    case KEYCODE_KP_3:
        return true;
    default:
        return false;
    }
}

int CEnterNameEdit::OnKeyPress(message* msg)
{
    if (GetCharPressed(msg) == KEYCODE_ENTER)
        return OnEnter();
    return textEntryWidget::OnKeyPress(msg);
}

void CEnterNameEdit::OnKillFocus()
{
    OnEnter();
    textEntryWidget::OnKillFocus();
}

bool CSaveGameEdit::IgnoreKey(message* msg)
{
    switch (msg->codeX) {
    case KEYCODE_KP_DECIMAL:
        if (HIWORD(GetKeyState(VK_CONTROL)))
            return true;
        break;
    case KEYCODE_PERIOD:
        if (HIWORD(GetKeyState(VK_SHIFT)))
            goto ignore;
        return true;
    case KEYCODE_2:
    case KEYCODE_5:
    case KEYCODE_8:
    case KEYCODE_SEMICOLON:
    case KEYCODE_APOSTROPHE:
    case KEYCODE_GRAVE:
    case KEYCODE_COMMA:
        if (HIWORD(GetKeyState(VK_SHIFT)))
            return true;
        break;
    case KEYCODE_ESCAPE:
    case KEYCODE_TAB:
    case KEYCODE_ENTER:
    case KEYCODE_BACKSLASH:
    case KEYCODE_SLASH:
    case KEYCODE_KP_8:
    case KEYCODE_KP_9:
    case KEYCODE_KP_2:
    case KEYCODE_KP_3:
    ignore:
        return true;
    }
    return false;
}

int CSaveGameEdit::OnKeyPress(message* msg)
{
    int ret = textEntryWidget::OnKeyPress(msg);
    if (stricmp(GetText(), g_newGameFileName) != 0
            && g_singleSelectionWindow->currentMap != -1)
        g_singleSelectionWindow->SetCurrentMap(-1, true);
    return ret;
}

void TSingleSelectionWindow::createRandomMapOptionWidgets()
{
    m_randomMapOptions.m_mapSize = MAP_DIMENSION_MEDIUM;
    m_randomMapOptions.m_mapLevels = 2;
    m_randomMapOptions.m_humanPlayerCount = -1;
    m_randomMapOptions.m_humanTeamCount = -1;
    m_randomMapOptions.m_computerPlayerCount = 0;
    m_randomMapOptions.m_computerTeamCount = -1;
    m_randomMapOptions.m_waterContent = RMG_WATER_RANDOM;
    m_randomMapOptions.m_monsterStrength = -1;

    Widgets.push_back(new textWidget(
        58, 82, 99, 31, GameText->GetText(GENERAL_TEXT_MAP_SIZE), "smalfont.fnt",
        font::PRIMARY, SSW_RANDOM_MAP_SIZE_LABEL,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8));
    Widgets.push_back(new button(
        161, 81, 44, 33, SSW_RANDOM_MAP_SIZE_SMALL, "RanSizS.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        208, 81, 44, 33, SSW_RANDOM_MAP_SIZE_MEDIUM, "RanSizM.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        255, 81, 44, 33, SSW_RANDOM_MAP_SIZE_LARGE, "RanSizL.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        302, 81, 44, 33, SSW_RANDOM_MAP_SIZE_XLARGE, "RanSizX.def", 0, 1, false, 0, 2));
    Widgets.push_back(new button(
        349, 81, 44, 33, SSW_RANDOM_MAP_UNDERGROUND, "RanUndr.def", 0, 1, false, 0, 2));

    Widgets.push_back(new textWidget(
        71, 133, 250, 16, GameText->GetText(GENERAL_TEXT_HUMAN_OR_COMPUTER_PLAYERS), "smalfont.fnt",
        font::PRIMARY, SSW_RANDOM_MAP_HUMANS_LABEL, font::LEFT_JUSTIFIED, 0, 8));
    m_humanPlayerButtons[0] = new button(
        70, 153, 30, 32, SSW_RANDOM_MAP_HUMANS_FIRST, "RanNum1.def", 0, 1, false, 0, 2);
    m_humanPlayerButtons[1] = new button(
        102, 153, 30, 32, SSW_RANDOM_MAP_HUMANS_2, "RanNum2.def", 0, 1, false, 0, 2);
    m_humanPlayerButtons[2] = new button(
        134, 153, 30, 32, SSW_RANDOM_MAP_HUMANS_3, "RanNum3.def", 0, 1, false, 0, 2);
    m_humanPlayerButtons[3] = new button(
        166, 153, 30, 32, SSW_RANDOM_MAP_HUMANS_4, "RanNum4.def", 0, 1, false, 0, 2);
    m_humanPlayerButtons[4] = new button(
        198, 153, 30, 32, SSW_RANDOM_MAP_HUMANS_5, "RanNum5.def", 0, 1, false, 0, 2);
    m_humanPlayerButtons[5] = new button(
        230, 153, 30, 32, SSW_RANDOM_MAP_HUMANS_6, "RanNum6.def", 0, 1, false, 0, 2);
    m_humanPlayerButtons[6] = new button(
        262, 153, 30, 32, SSW_RANDOM_MAP_HUMANS_7, "RanNum7.def", 0, 1, false, 0, 2);
    m_humanPlayerButtons[7] = new button(
        294, 153, 30, 32, SSW_RANDOM_MAP_HUMANS_LAST, "RanNum8.def", 0, 1, false, 0, 2);
    m_humanPlayerButtons[8] = new button(
        326, 153, 55, 32, SSW_RANDOM_MAP_HUMANS_ANY, "RanRand.def", 0, 1, false, 0, 2);
    int i;
    for (i = 0; i <= SSW_RANDOM_MAP_HUMANS_ANY - SSW_RANDOM_MAP_HUMANS_FIRST; ++i) {
        m_humanPlayerButtons[i]->setHighlightFrame(2);
        m_humanPlayerButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_humanPlayerButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 199, 250, 16, GameText->GetText(GENERAL_TEXT_HUMAN_OR_COMPUTER_TEAMS), "smalfont.fnt",
        font::PRIMARY, SSW_RANDOM_MAP_HUMAN_TEAMS_LABEL, font::LEFT_JUSTIFIED, 0, 8));
    m_humanTeamButtons[0] = new button(
        70, 219, 30, 32, SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST, "RanNum0.def", 0, 1, false, 0, 2);
    m_humanTeamButtons[1] = new button(
        102, 219, 30, 24, SSW_RANDOM_MAP_HUMAN_TEAMS_1, "RanNum1.def", 0, 1, false, 0, 2);
    m_humanTeamButtons[2] = new button(
        134, 219, 30, 24, SSW_RANDOM_MAP_HUMAN_TEAMS_2, "RanNum2.def", 0, 1, false, 0, 2);
    m_humanTeamButtons[3] = new button(
        166, 219, 30, 32, SSW_RANDOM_MAP_HUMAN_TEAMS_3, "RanNum3.def", 0, 1, false, 0, 2);
    m_humanTeamButtons[4] = new button(
        198, 219, 30, 32, SSW_RANDOM_MAP_HUMAN_TEAMS_4, "RanNum4.def", 0, 1, false, 0, 2);
    m_humanTeamButtons[5] = new button(
        230, 219, 30, 32, SSW_RANDOM_MAP_HUMAN_TEAMS_5, "RanNum5.def", 0, 1, false, 0, 2);
    m_humanTeamButtons[6] = new button(
        262, 219, 30, 32, SSW_RANDOM_MAP_HUMAN_TEAMS_6, "RanNum6.def", 0, 1, false, 0, 2);
    m_humanTeamButtons[7] = new button(
        294, 219, 30, 32, SSW_RANDOM_MAP_HUMAN_TEAMS_LAST, "RanNum7.def", 0, 1, false, 0, 2);
    m_humanTeamButtons[8] = new button(
        326, 219, 55, 32, SSW_RANDOM_MAP_HUMAN_TEAMS_ANY, "RanRand.def", 0, 1, false, 0, 2);
    for (i = 0; i <= SSW_RANDOM_MAP_HUMAN_TEAMS_ANY - SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST; ++i) {
        m_humanTeamButtons[i]->setHighlightFrame(2);
        m_humanTeamButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_humanTeamButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 265, 250, 16, GameText->GetText(GENERAL_TEXT_COMPUTER_ONLY_PLAYERS), "smalfont.fnt",
        font::PRIMARY, SSW_RANDOM_MAP_COMPUTERS_LABEL, font::LEFT_JUSTIFIED, 0, 8));
    m_computerPlayerButtons[0] = new button(
        70, 285, 30, 32, SSW_RANDOM_MAP_COMPUTERS_FIRST, "RanNum0.def", 0, 1, false, 0, 2);
    m_computerPlayerButtons[1] = new button(
        102, 285, 30, 32, SSW_RANDOM_MAP_COMPUTERS_1, "RanNum1.def", 0, 1, false, 0, 2);
    m_computerPlayerButtons[2] = new button(
        134, 285, 30, 32, SSW_RANDOM_MAP_COMPUTERS_2, "RanNum2.def", 0, 1, false, 0, 2);
    m_computerPlayerButtons[3] = new button(
        166, 285, 30, 32, SSW_RANDOM_MAP_COMPUTERS_3, "RanNum3.def", 0, 1, false, 0, 2);
    m_computerPlayerButtons[4] = new button(
        198, 285, 30, 32, SSW_RANDOM_MAP_COMPUTERS_4, "RanNum4.def", 0, 1, false, 0, 2);
    m_computerPlayerButtons[5] = new button(
        230, 285, 30, 32, SSW_RANDOM_MAP_COMPUTERS_5, "RanNum5.def", 0, 1, false, 0, 2);
    m_computerPlayerButtons[6] = new button(
        262, 285, 30, 32, SSW_RANDOM_MAP_COMPUTERS_6, "RanNum6.def", 0, 1, false, 0, 2);
    m_computerPlayerButtons[7] = new button(
        294, 285, 30, 32, SSW_RANDOM_MAP_COMPUTERS_LAST, "RanNum7.def", 0, 1, false, 0, 2);
    m_computerPlayerButtons[8] = new button(
        326, 285, 55, 32, SSW_RANDOM_MAP_COMPUTERS_ANY, "RanRand.def", 0, 1, false, 0, 2);
    for (i = 0; i <= SSW_RANDOM_MAP_COMPUTERS_ANY - SSW_RANDOM_MAP_COMPUTERS_FIRST; ++i) {
        m_computerPlayerButtons[i]->setHighlightFrame(2);
        m_computerPlayerButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_computerPlayerButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 331, 250, 16, GameText->GetText(GENERAL_TEXT_COMPUTER_ONLY_TEAMS), "smalfont.fnt",
        font::PRIMARY, SSW_RANDOM_MAP_COMPUTER_TEAMS_LABEL, font::LEFT_JUSTIFIED, 0, 8));
    m_computerTeamButtons[0] = new button(
        70, 351, 30, 32, SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST, "RanNum0.def", 0, 1, false, 0, 2);
    m_computerTeamButtons[1] = new button(
        102, 351, 30, 32, SSW_RANDOM_MAP_COMPUTER_TEAMS_1, "RanNum1.def", 0, 1, false, 0, 2);
    m_computerTeamButtons[2] = new button(
        134, 351, 30, 32, SSW_RANDOM_MAP_COMPUTER_TEAMS_2, "RanNum2.def", 0, 1, false, 0, 2);
    m_computerTeamButtons[3] = new button(
        166, 351, 30, 32, SSW_RANDOM_MAP_COMPUTER_TEAMS_3, "RanNum3.def", 0, 1, false, 0, 2);
    m_computerTeamButtons[4] = new button(
        198, 351, 30, 32, SSW_RANDOM_MAP_COMPUTER_TEAMS_4, "RanNum4.def", 0, 1, false, 0, 2);
    m_computerTeamButtons[5] = new button(
        230, 351, 30, 32, SSW_RANDOM_MAP_COMPUTER_TEAMS_5, "RanNum5.def", 0, 1, false, 0, 2);
    m_computerTeamButtons[6] = new button(
        262, 351, 30, 32, SSW_RANDOM_MAP_COMPUTER_TEAMS_LAST, "RanNum6.def", 0, 1, false, 0, 2);
    m_computerTeamButtons[7] = new button(
        326, 351, 55, 32, SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY, "RanRand.def", 0, 1, false, 0, 2);
    for (i = 0; i <= SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY - SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST; ++i) {
        m_computerTeamButtons[i]->setHighlightFrame(2);
        m_computerTeamButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_computerTeamButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 398, 105, 16, GameText->GetText(GENERAL_TEXT_WATER_CONTENT), "smalfont.fnt",
        font::PRIMARY, SSW_RANDOM_MAP_WATER_LABEL, font::LEFT_JUSTIFIED, 0, 8));
    m_waterContentButtons[0] = new button(
        70, 419, 83, 32, SSW_RANDOM_MAP_WATER_FIRST, "RanNone.def", 0, 1, false, 0, 2);
    m_waterContentButtons[1] = new button(
        155, 419, 83, 32, SSW_RANDOM_MAP_WATER_NORMAL, "RanNorm.def", 0, 1, false, 0, 2);
    m_waterContentButtons[2] = new button(
        240, 419, 83, 32, SSW_RANDOM_MAP_WATER_ISLANDS, "RanIsld.def", 0, 1, false, 0, 2);
    m_waterContentButtons[3] = new button(
        326, 419, 55, 32, SSW_RANDOM_MAP_WATER_LAST, "RanRand.def", 0, 1, false, 0, 2);
    for (i = 0; i <= SSW_RANDOM_MAP_WATER_LAST - SSW_RANDOM_MAP_WATER_FIRST; ++i) {
        m_waterContentButtons[i]->setHighlightFrame(2);
        m_waterContentButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_waterContentButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 465, 105, 16, GameText->GetText(GENERAL_TEXT_MONSTER_STRENGTH), "smalfont.fnt",
        font::PRIMARY, SSW_RANDOM_MAP_MONSTERS_LABEL, font::LEFT_JUSTIFIED, 0, 8));
    m_monsterStrengthButtons[0] = new button(
        70, 485, 83, 32, SSW_RANDOM_MAP_MONSTERS_FIRST, "RanWeak.def", 0, 1, false, 0, 2);
    m_monsterStrengthButtons[1] = new button(
        155, 485, 83, 32, SSW_RANDOM_MAP_MONSTERS_NORMAL, "RanNorm.def", 0, 1, false, 0, 2);
    m_monsterStrengthButtons[2] = new button(
        240, 485, 83, 32, SSW_RANDOM_MAP_MONSTERS_LAST, "RanStrg.def", 0, 1, false, 0, 2);
    m_monsterStrengthButtons[3] = new button(
        326, 485, 55, 32, SSW_RANDOM_MAP_MONSTERS_ANY, "RanRand.def", 0, 1, false, 0, 2);
    for (i = 0; i <= SSW_RANDOM_MAP_MONSTERS_ANY - SSW_RANDOM_MAP_MONSTERS_FIRST; ++i) {
        m_monsterStrengthButtons[i]->setHighlightFrame(2);
        m_monsterStrengthButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_monsterStrengthButtons[i]);
    }

    Widgets.push_back(new button(
        57, 535, 337, 40, SSW_SHOW_RANDOM_MAPS, "RanShow.def", 0, 1, false, 0, 2));
}

void TSingleSelectionWindow::updateRandomMapOptionWidgets()
{
    if (!m_inFilterOptions)
        return;
    int i;
    for (i = SSW_RANDOM_MAP_SIZE_SMALL; i <= SSW_RANDOM_MAP_SIZE_XLARGE; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    switch (m_randomMapOptions.m_mapSize) {
    case MAP_DIMENSION_SMALL:
        WidgetSetStatus(SSW_RANDOM_MAP_SIZE_SMALL, widget::WIDGET_HIGHLIGHTED);
        break;
    case MAP_DIMENSION_MEDIUM:
        WidgetSetStatus(SSW_RANDOM_MAP_SIZE_MEDIUM, widget::WIDGET_HIGHLIGHTED);
        break;
    case MAP_DIMENSION_LARGE:
        WidgetSetStatus(SSW_RANDOM_MAP_SIZE_LARGE, widget::WIDGET_HIGHLIGHTED);
        break;
    case MAP_DIMENSION_EXTRA_LARGE:
        WidgetSetStatus(SSW_RANDOM_MAP_SIZE_XLARGE, widget::WIDGET_HIGHLIGHTED);
        break;
    }
    if (m_randomMapOptions.m_mapLevels == 1)
        WidgetClearStatus(SSW_RANDOM_MAP_UNDERGROUND, widget::WIDGET_HIGHLIGHTED);
    else
        WidgetSetStatus(SSW_RANDOM_MAP_UNDERGROUND, widget::WIDGET_HIGHLIGHTED);
    for (i = 0x11f; i <= 0x127; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    int minHumanPlayerCount = m_randomMapOptions.m_humanPlayerCount;
    int maxHumanPlayerCount = m_randomMapOptions.m_humanPlayerCount;
    if (m_randomMapOptions.m_humanPlayerCount == -1) {
        minHumanPlayerCount = 1;
        maxHumanPlayerCount = kNumPlayers;
    }
    if (m_randomMapOptions.m_humanPlayerCount == -1)
        WidgetSetStatus(SSW_RANDOM_MAP_HUMANS_ANY, widget::WIDGET_HIGHLIGHTED);
    else
        WidgetSetStatus(m_randomMapOptions.m_humanPlayerCount + 0x11e,
                        widget::WIDGET_HIGHLIGHTED);
    for (i = 0x129; i <= 0x131; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    for (i = 0x12a; i < maxHumanPlayerCount + 0x129; ++i)
        WidgetClearStatus(i, widget::WIDGET_DIMMED_NODRAW);
    for (; i <= SSW_RANDOM_MAP_HUMAN_TEAMS_LAST; ++i)
        WidgetSetStatus(i, widget::WIDGET_DIMMED_NODRAW);
    int humanTeamCount = m_randomMapOptions.m_humanTeamCount;
    if (humanTeamCount == -1)
        WidgetSetStatus(SSW_RANDOM_MAP_HUMAN_TEAMS_ANY, widget::WIDGET_HIGHLIGHTED);
    else {
        int selectedFilter = min(maxHumanPlayerCount, humanTeamCount);
        WidgetSetStatus(selectedFilter + 0x129, widget::WIDGET_HIGHLIGHTED);
    }
    for (i = 0x133; i <= 0x13b; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    for (i = 0x134; i <= 0x13b - minHumanPlayerCount; ++i)
        WidgetClearStatus(i, widget::WIDGET_DIMMED_NODRAW);
    for (; i <= SSW_RANDOM_MAP_COMPUTERS_LAST; ++i)
        WidgetSetStatus(i, widget::WIDGET_DIMMED_NODRAW);
    int computerPlayerCount = m_randomMapOptions.m_computerPlayerCount;
    int maxComputerPlayerCount = std::min(kNumPlayers - minHumanPlayerCount, computerPlayerCount);
    if (computerPlayerCount == -1) {
        maxComputerPlayerCount = kNumPlayers - minHumanPlayerCount;
        WidgetSetStatus(SSW_RANDOM_MAP_COMPUTERS_ANY, widget::WIDGET_HIGHLIGHTED);
    } else {
        WidgetSetStatus(maxComputerPlayerCount + 0x133, widget::WIDGET_HIGHLIGHTED);
    }
    for (i = 0x13d; i <= 0x144; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    for (i = 0x13e; i < maxComputerPlayerCount + 0x13d; ++i)
        WidgetClearStatus(i, widget::WIDGET_DIMMED_NODRAW);
    for (; i <= SSW_RANDOM_MAP_COMPUTER_TEAMS_LAST; ++i)
        WidgetSetStatus(i, widget::WIDGET_DIMMED_NODRAW);
    int computerTeamCount = m_randomMapOptions.m_computerTeamCount;
    if (computerTeamCount == -1)
        WidgetSetStatus(SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY, widget::WIDGET_HIGHLIGHTED);
    else
        WidgetSetStatus(min(maxComputerPlayerCount, computerTeamCount) + 0x13d,
                        widget::WIDGET_HIGHLIGHTED);
    for (i = SSW_RANDOM_MAP_WATER_FIRST; i <= SSW_RANDOM_MAP_WATER_LAST; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    if (m_randomMapOptions.m_waterContent == RMG_WATER_RANDOM)
        WidgetSetStatus(SSW_RANDOM_MAP_WATER_LAST, widget::WIDGET_HIGHLIGHTED);
    else
        WidgetSetStatus(m_randomMapOptions.m_waterContent + 0x146,
                        widget::WIDGET_HIGHLIGHTED);
    for (i = 0x14b; i <= 0x14e; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    if (m_randomMapOptions.m_monsterStrength == -1)
        WidgetSetStatus(SSW_RANDOM_MAP_MONSTERS_ANY, widget::WIDGET_HIGHLIGHTED);
    else
        WidgetSetStatus(m_randomMapOptions.m_monsterStrength + 0x14b,
                        widget::WIDGET_HIGHLIGHTED);
}

// The version-data guards use std::auto_ptr<int>, which performs scalar deletion.
void TSingleSelectionWindow::SetupLoadGameMode()
{
    durationIndex = gpGame->sSetup.turnDuration;

    if (gbRemoteOn) {
        GetWidget(SCENARIO_DESC_ID)->hide();
        if (IsHost()) {
            SetNewPlayerSlot(&gsThisNetPlayerInfo);
        } else {
            gpGame->SetupOrigData();
            scenarioOptionsStarted = true;
            if (chatShowing)
                GetWidget(CHAT_TEXT_ID)->hide();

            CNewPlayerMsg msg(&gsThisNetPlayerInfo, gameVersion);
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);

            CAutoArray<CDPlayPlayer> playerArray;
            pDPlay->EnumPlayers(&playerArray, NULL, 0);
            for (int i = 0; i < playerArray.GetCount(); ++i) {
                CDPlayPlayer* curr = playerArray.Get(i);
                std::auto_ptr<int> version(static_cast<int*>(
                    pDPlay->GetPlayerData(curr->GetId(), NULL, 0)));
                if (!version.get())
                    continue;
                CNetPlayerInfo player(curr->GetName(), curr->GetId());
                SetNewPlayerSlot(&player);
            }
        }
    } else if (iMPNetProtocol == MP_HOTSEAT) {
        for (int i = 0; i < pHotSeatMan->playerCount; ++i) {
            CNetPlayerInfo player(pHotSeatMan->GetName(i), i + 1);
            SetNewPlayerSlot(&player);
        }
        gsThisNetPlayerInfo.dpid = 1;
        strcpy(gsThisNetPlayerInfo.sName, gpGame->player[0].cName);
        gsThisNetPlayerInfo.m_version = g_installedGameContext;
        delete pHotSeatMan;
        pHotSeatMan = NULL;
    } else {
        gsThisNetPlayerInfo.dpid = 1;
        strcpy(gsThisNetPlayerInfo.sName, gConfig.cNetName);
        gsThisNetPlayerInfo.m_version = g_installedGameContext;
        SetNewPlayerSlot(&gsThisNetPlayerInfo);
    }

    if (IsHost()) {
        GetHeaders(&m_fileHeaders);
        scenarioOptionsStarted = true;
        HighlightFile(g_newGameFileName);
        SetCurrentMap(currentMap, false);
    }

    if (durationSlider)
        durationSlider->enable(false);
}

void TSingleSelectionWindow::SetupNewGameMode()
{
    gpGame->sSetup.turnDuration = 10;
    durationIndex = 10;

    if (gbRemoteOn) {
        GetWidget(SCENARIO_DESC_ID)->hide();
        if (IsHost()) {
            SetNewPlayerSlot(&gsThisNetPlayerInfo);
        } else {
            gpGame->SetupOrigData();
            scenarioOptionsStarted = true;
            if (chatShowing)
                GetWidget(CHAT_TEXT_ID)->hide();

            CNewPlayerMsg msg(&gsThisNetPlayerInfo, gameVersion);
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);

            CAutoArray<CDPlayPlayer> playerArray;
            pDPlay->EnumPlayers(&playerArray, NULL, 0);
            for (int i = 0; i < playerArray.GetCount(); ++i) {
                CDPlayPlayer* curr = playerArray.Get(i);
                std::auto_ptr<int> version(static_cast<int*>(
                    pDPlay->GetPlayerData(curr->GetId(), NULL, 0)));
                if (!version.get())
                    continue;
                CNetPlayerInfo player(curr->GetName(), curr->GetId());
                SetNewPlayerSlot(&player);
            }
        }
    } else if (iMPNetProtocol == MP_HOTSEAT) {
        for (int i = 0; i < pHotSeatMan->playerCount; ++i) {
            CNetPlayerInfo player(pHotSeatMan->GetName(i), i + 1);
            SetNewPlayerSlot(&player);
        }
        gsThisNetPlayerInfo.dpid = 1;
        strcpy(gsThisNetPlayerInfo.sName, gpGame->player[0].cName);
        gsThisNetPlayerInfo.m_version = g_installedGameContext;
        delete pHotSeatMan;
        pHotSeatMan = NULL;
    } else {
        gsThisNetPlayerInfo.dpid = 1;
        strcpy(gsThisNetPlayerInfo.sName, gConfig.cNetName);
        gsThisNetPlayerInfo.m_version = g_installedGameContext;
        SetNewPlayerSlot(&gsThisNetPlayerInfo);
    }

    if (IsHost()) {
        GetHeaders(&m_fileHeaders);
        scenarioOptionsStarted = true;
        HighlightFile(g_mapFileName);
        SetCurrentMap(currentMap, false);
    }
}

void TSingleSelectionWindow::ShowWidget(int id)
{
    widget* pWidget = GetWidget(id);
    if (!pWidget)
        return;
    pWidget->show();
    pWidget->enable(IsHost() || saveGameMode);
}

void TSingleSelectionWindow::UpdateMainWindow()
{
    ShowWidget(SCENARIO_OPTIONS_ID);
    ShowWidget(ADVANCED_OPTIONS_ID);
    if (g_gameContextFeatures[g_installedGameContext].test(1))
        ShowWidget(SSW_RANDOM_MAP_OPTIONS);
    ShowWidget(EASY_ID);
    ShowWidget(NORMAL_ID);
    ShowWidget(HARD_ID);
    ShowWidget(EXPERT_ID);
    ShowWidget(IMPOSSIBLE_ID);
    ShowWidget(BEGIN_ID);
    if (SelectionHeaders.size() == 0 && loadMode)
        GetWidget(BEGIN_ID)->enable(false);
}

void TSingleSelectionWindow::toggleRandomMapOptions()
{
    if (loadMode || saveGameMode)
        return;

    if (m_inFilterOptions) {
        hideRandomMapOptions();
        return;
    }

    TurnOffScenarioOptions();
    TurnOffAdvancedOptions();

    GetWidget(SSW_RANDOM_MAP_BACKGROUND)->show();
    GetWidget(SSW_RANDOM_MAP_SIZE_LABEL)->show();
    GetWidget(SSW_RANDOM_MAP_SIZE_SMALL)->show();
    GetWidget(SSW_RANDOM_MAP_SIZE_MEDIUM)->show();
    GetWidget(SSW_RANDOM_MAP_SIZE_LARGE)->show();
    GetWidget(SSW_RANDOM_MAP_SIZE_XLARGE)->show();
    GetWidget(SSW_RANDOM_MAP_UNDERGROUND)->show();
    GetWidget(SSW_RANDOM_MAP_HUMANS_LABEL)->show();
    GetWidget(SSW_RANDOM_MAP_HUMANS_FIRST)->show();
    GetWidget(SSW_RANDOM_MAP_HUMANS_2)->show();
    GetWidget(SSW_RANDOM_MAP_HUMANS_3)->show();
    GetWidget(SSW_RANDOM_MAP_HUMANS_4)->show();
    GetWidget(SSW_RANDOM_MAP_HUMANS_5)->show();
    GetWidget(SSW_RANDOM_MAP_HUMANS_6)->show();
    GetWidget(SSW_RANDOM_MAP_HUMANS_7)->show();
    GetWidget(SSW_RANDOM_MAP_HUMANS_LAST)->show();
    GetWidget(SSW_RANDOM_MAP_HUMANS_ANY)->show();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_LABEL)->show();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST)->show();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_1)->show();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_2)->show();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_3)->show();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_4)->show();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_5)->show();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_6)->show();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_LAST)->show();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_ANY)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_LABEL)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_FIRST)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_1)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_2)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_3)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_4)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_5)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_6)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_LAST)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_ANY)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_LABEL)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_1)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_2)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_3)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_4)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_5)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_LAST)->show();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY)->show();
    GetWidget(SSW_RANDOM_MAP_WATER_LABEL)->show();
    GetWidget(SSW_RANDOM_MAP_WATER_FIRST)->show();
    GetWidget(SSW_RANDOM_MAP_WATER_NORMAL)->show();
    GetWidget(SSW_RANDOM_MAP_WATER_ISLANDS)->show();
    GetWidget(SSW_RANDOM_MAP_WATER_LAST)->show();
    GetWidget(SSW_RANDOM_MAP_MONSTERS_LABEL)->show();
    GetWidget(SSW_RANDOM_MAP_MONSTERS_FIRST)->show();
    GetWidget(SSW_RANDOM_MAP_MONSTERS_NORMAL)->show();
    GetWidget(SSW_RANDOM_MAP_MONSTERS_LAST)->show();
    GetWidget(SSW_RANDOM_MAP_MONSTERS_ANY)->show();
    GetWidget(SSW_SHOW_RANDOM_MAPS)->show();

    UpdateGameVars();
    m_inFilterOptions = true;
    if (!m_randomMapSelected) {
        m_randomMapSelected = true;
        rebuildRandomMapPlayerSetup();
    }
}

// Synthesize a random-map header from the eight filter slots and install it as
// the window's own selection row. The map-format version follows the running
// game context (RoE 14, AB 21, SoD 28), the seat table is filled from the two
// player-count filters, and the header/setup transfer into gpGame repeats
// UpdateGameVars' field_37F arm verbatim. The tail resets every seat's
// hero/town choice, redraws, and mirrors the new positions to the other
// machines through SendPlayerPositions. This restores Windows's local-header
// frame and destructor frontier. Two `for (int ...)` loops gave 764. One `int
// i` shared by both loops.
void TSingleSelectionWindow::rebuildRandomMapPlayerSetup()
{
    int i;

    gpGame->SetupOrigData();

    NewSMapHeader header;
    header.m_lossCondition.Type = eLCNone;
    header.m_victoryCondition.Type = eVCNone;
    header.HasTwoLayers = m_randomMapOptions.m_mapLevels > 1;
    header.iDifficulty = 1;
    header.IsPlayable = 1;
    if (m_commonGameContext == GAME_CONTEXT_SOD
            || m_commonGameContext == GAME_CONTEXT_COMPLETE)
        header.iVersion = 28;
    else
        header.iVersion = m_commonGameContext == GAME_CONTEXT_AB ? 21 : 14;
    header.minNumHumanPlayers = 1;
    if (m_randomMapOptions.m_humanPlayerCount == -1)
        header.maxNumHumanPlayers = 8;
    else
        header.maxNumHumanPlayers =
            static_cast<unsigned char>(m_randomMapOptions.m_humanPlayerCount);
    if (m_randomMapOptions.m_humanPlayerCount == -1 || m_randomMapOptions.m_computerPlayerCount == -1)
        header.numPlayers = 8;
    else
        header.numPlayers =
            static_cast<unsigned char>(m_randomMapOptions.m_humanPlayerCount + m_randomMapOptions.m_computerPlayerCount);

    for (i = 0; i < kNumPlayers; ++i) {
        header.teamInfo[i] = static_cast<char>(i);
        header.PlayerSlotAttributes[i].legal_alignments = 0x1ff;
        header.PlayerSlotAttributes[i].CanBeHuman =
            i < header.maxNumHumanPlayers;
        header.PlayerSlotAttributes[i].HasRandomAlignment = 1;
        header.PlayerSlotAttributes[i].GenerateHero = 1;
        header.PlayerSlotAttributes[i].nonRandomHeroId = eHeroNone;
        if (i < header.numPlayers)
            header.PlayerSlotAttributes[i].CanBeComputer = 1;
        else
            header.PlayerSlotAttributes[i].CanBeComputer = 0;
    }
    header.Size = m_randomMapOptions.m_mapSize;
    header.numTeams = 0;

    memset(m_localHeader.m_heroAvailability, -1,
           sizeof(m_localHeader.m_heroAvailability));
    strcpy(m_localHeader.m_title, (*GameText)[GENERAL_TEXT_RANDOM_MAP_SCENARIO_NAME]);
    strcpy(m_localHeader.m_description, (*GameText)[GENERAL_TEXT_RANDOM_MAP_SCENARIO_DESCRIPTION]);
    m_localHeader.m_header = header;

    gpGame->InitNewGame(gpGame->sSetup.difficulty, 0, &header, NULL);
    m_localHeader.m_setup = gpGame->sSetup;
    m_currentHeader = &m_localHeader;

    applyHeaderToGame(&m_localHeader);

    for (i = 0; i < kNumPlayers; ++i) {
        netPlayerHandler.m_humanPlayers[i].m_heroIndex = -1;
        netPlayerHandler.m_humanPlayers[i].m_townIndex = -1;
        netPlayerHandler.m_computerPlayers[i].m_heroIndex = -1;
        netPlayerHandler.m_computerPlayers[i].m_townIndex = -1;
    }
    SetHumanSlot();
    MakeHeroFilter();

    if (IsHost()) {
        UpdateAllyEnemyFlags(true);
        widget* w = GetWidget(BEGIN_ID);
        w->enable(true);
        w->Draw();
    }
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();

    if (gbRemoteOn && IsHost())
        SendPlayerPositions(0);
}

void TSingleSelectionWindow::SetupScenarioOptions(bool randomMaps)
{
    message msg;

    if (inScenarioOptions) {
        TurnOffScenarioOptions();
        return;
    }

    hideRandomMapOptions();
    TurnOffAdvancedOptions();
    m_randomMapSelected = false;

    if (m_randomMapMode != randomMaps) {
        m_randomMapMode = randomMaps;
        if (randomMaps) {
            if (m_randomMapHeaders.size() == 0) {
                if (!gbRemoteOn || IsHost()) {
                    GetHeaders(&m_randomMapHeaders);
                } else {
                    CNetMsg msg(RS_HEADERS_REQUEST, sizeof(CNetMsg));
                    TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
                }
            }
        }
        SortMaps(2, false, false);
    }

    GetWidget(SCENARIO_BACKGROUND_ID)->show();
    GetWidget(NEW_LOAD_SAVE_TEXT_ID)->show();
    for (int i = 0; i < g_scenarioListVisibleRows; ++i)
        ShowWidget(i + 142);

    fileSlider->show();
    fileSlider->SetResolution(
        SelectionHeaders.size() - g_scenarioListVisibleRows + 1);
    randomMaps = IsHost();
    fileSlider->enable(randomMaps);
    fileSlider->SetState(currentIndex);

    ShowWidget(SMALL_FILTER_ID);
    ShowWidget(MEDIUM_FILTER_ID);
    ShowWidget(LARGE_FILTER_ID);
    ShowWidget(EXTRALARGE_FILTER_ID);
    ShowWidget(ALL_FILTER_ID);
    ShowWidget(SORT_NUMBER_ID);
    ShowWidget(SORT_SIZE_ID);
    ShowWidget(SSW_SORT_VERSION);
    ShowWidget(SORT_ALPHA_ID);
    ShowWidget(SORT_VICTORY_ID);
    ShowWidget(SORT_LOSS_ID);

    if (!scenarioOptionsStarted) {
        StartMouseThread();
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        smallFont->DrawBoundedString(
            (*GameText)[GENERAL_TEXT_SCENARIO_READING_MAP_FILES], gpWindowManager->screenBitmap,
            123, 122, 184, 25, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        this->Update();
        inScenarioOptions = true;
        if (IsHost() || saveGameMode)
            GetHeaders(&m_fileHeaders);
        else
            gpGame->SetupOrigData();
        scenarioOptionsStarted = true;
        StopMouseThread();
    }
    inScenarioOptions = true;
}

void TSingleSelectionWindow::SetupAdvancedOptions()
{
    if (loadMode && !IsMultiPlayer())
        return;
    if (saveGameMode)
        return;
    if (inAdvancedOptions) {
        TurnOffAdvancedOptions();
        return;
    }

    if (gbRemoteOn) {
        if (loadMode) {
            int gameVersionClass;
            if (m_currentHeader->m_saved.m_gameVersion == GAME_VERSION_SOD)
                gameVersionClass = GAME_VERSION_SOD;
            else
                gameVersionClass =
                    m_currentHeader->m_saved.m_gameVersion == GAME_VERSION_AB;

            if (!static_cast<const std::bitset<4>&>(
                    g_gameContextFeatures[m_commonGameContext])[gameVersionClass]) {
                if (!IsHost())
                    return;
                const char* gameType;
                if (g_installedGameContext == 1) {
                    gameType = (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE];
                } else {
                    gameType = (*GameText)[GENERAL_TEXT_SHADOW_OF_DEATH];
                }
                const char* compatibilityMessage = (*GameText)[GENERAL_TEXT_SAVED_GAME_VERSION_REQUIREMENT_FORMAT];
                NormalDialog(
                    format_string(
                        compatibilityMessage,
                        gameType).c_str(),
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                return;
            }
        } else if (!m_randomMapSelected) {
            int mapVersionClass;
            if (gpGame->sMapHeader.iVersion > MAP_FORMAT_ARMAGEDDONS_BLADE)
                mapVersionClass = 2;
            else
                mapVersionClass = gpGame->sMapHeader.iVersion > MAP_FORMAT_RESTORATION_OF_ERATHIA;

            if (m_commonGameContext < mapVersionClass) {
                if (!IsHost())
                    return;
                const char* gameType;
                if (g_installedGameContext == 1) {
                    gameType = (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE];
                } else {
                    gameType = (*GameText)[GENERAL_TEXT_SHADOW_OF_DEATH];
                }
                const char* compatibilityMessage = (*GameText)[GENERAL_TEXT_MAP_VERSION_REQUIREMENT_FORMAT];
                NormalDialog(
                    format_string(
                        compatibilityMessage,
                        gameType).c_str(),
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                return;
            }
        }
    }

    TurnOffScenarioOptions();
    hideRandomMapOptions();

    durationSlider->show();
    if (!loadMode)
        durationSlider->enable(IsHost());
    GetWidget(ADVANCED_BACKGROUND_ID)->show();
    GetWidget(PLAYER_HANDICAP_HEADER_ID)->show();
    GetWidget(TURN_DURATION_HEADER_ID)->show();
    GetWidget(m_townHeadingId)->show();
    GetWidget(STARTING_HERO_HEADER_ID)->show();
    GetWidget(STARTING_BONUS_HEADER_ID)->show();
    durationSlider->SetState(durationIndex);
    durationSlider->SetState(durationIndex);

    if (mapChanged) {
        for (int i = 0; i < kNumPlayers; ++i) {
            netPlayerHandler.m_humanPlayers[i].ResetAdvancedOptions();
            netPlayerHandler.m_computerPlayers[i].ResetAdvancedOptions();
        }
        SetHumanSlot();
        mapChanged = false;
    }

    int i;
    int nextColor = 0;
    widget* typeText;
    widget* handicapButton;
    widget* nameText;
    widget* flagButton;
    widget* heroDetail;
    widget* townDetail;
    widget* bonusDetail;
    textEntryWidget* nameEdit;
    widget* townPrev;
    widget* townNext;
    UpdateGameVars();
    for (i = 0; i < kNumPlayers; ++i) {
        int strNbr = 0;
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;
        if (loadMode && gpGame->playerDead[i])
            continue;

        typeText = GetWidget(i + 199);
        handicapButton = GetWidget(i + 207);
        nameText = GetWidget(i + 345);
        flagButton = GetWidget(i + 263);
        heroDetail = GetWidget(i + 362);
        townDetail = GetWidget(i + 370);
        bonusDetail = GetWidget(i + 378);
        if (!IsMultiPlayer())
            nameEdit = static_cast<textEntryWidget*>(GetWidget(i + 353));
        townPrev = GetWidget(i + 215);
        townNext = GetWidget(i + 223);

        townPrev->y = nextColor * 50 + 133;
        townNext->y = nextColor * 50 + 133;
        flagButton->y = nextColor * 50 - y + 130;

        widget* heroPrev = GetWidget(i + 231);
        widget* bonusPrev = GetWidget(i + 247);
        widget* heroNext = GetWidget(i + 239);
        widget* bonusNext = GetWidget(i + 255);
        bonusPrev->y = nextColor * 50 + 133;
        heroPrev->y = nextColor * 50 + 133;
        bonusNext->y = nextColor * 50 + 133;
        heroNext->y = nextColor * 50 + 133;

        typeText->y = nextColor * 50 + 151;
        handicapButton->y = nextColor * 50 + 151;
        nameText->y = nextColor * 50 + 130;
        bonusDetail->y = nextColor * 50 + 130;
        heroDetail->y = nextColor * 50 + 130;
        townDetail->y = nextColor * 50 + 130;
        if (!IsMultiPlayer()) {
            nameEdit->y = nextColor * 50 + 130;
            nameEdit->textY = nextColor * 50 + 130;
        }

        if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeHuman) {
            flagButton->show();
            flagButton->enable(IsHost());
        }
        typeText->show();
        handicapButton->show();
        nameText->show();
        townDetail->show();
        heroDetail->show();
        bonusDetail->show();

        if (!IsMultiPlayer()) {
            handicapButton->send_message(widget::WIDGET_CLEAR_STATUS,
                                     widget::WIDGET_ACTIVE);
            nameEdit->hide();
        } else if (!IsHost()) {
            handicapButton->send_message(widget::WIDGET_CLEAR_STATUS,
                                     widget::WIDGET_ACTIVE);
        }
        if (loadMode)
            handicapButton->send_message(widget::WIDGET_CLEAR_STATUS,
                                     widget::WIDGET_ACTIVE);

        if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeHuman
            && gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeComputer)
            strNbr = 0;
        else if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeHuman)
            strNbr = 1;
        else
            strNbr = 2;
        static_cast<textWidget*>(typeText)->SetText(
            HumanCPU[strNbr]);
        ++nextColor;
    }

    MakeHeroFilter();
    CheckFaces();

    if (gbRemoteOn && IsHost()) {
        SendPlayerPositions(0);
    }
    inAdvancedOptions = true;
}

void TSingleSelectionWindow::TurnOffScenarioOptions()
{
    GetWidget(SCENARIO_BACKGROUND_ID)->hide();
    GetWidget(NEW_LOAD_SAVE_TEXT_ID)->hide();
    for (int i = 0; i < g_scenarioListVisibleRows; ++i)
        GetWidget(i + 142)->hide();
    fileSlider->hide();
    GetWidget(SMALL_FILTER_ID)->hide();
    GetWidget(MEDIUM_FILTER_ID)->hide();
    GetWidget(LARGE_FILTER_ID)->hide();
    GetWidget(EXTRALARGE_FILTER_ID)->hide();
    GetWidget(ALL_FILTER_ID)->hide();
    GetWidget(SORT_NUMBER_ID)->hide();
    GetWidget(SORT_SIZE_ID)->hide();
    GetWidget(SSW_SORT_VERSION)->hide();
    GetWidget(SORT_ALPHA_ID)->hide();
    GetWidget(SORT_VICTORY_ID)->hide();
    GetWidget(SORT_LOSS_ID)->hide();
    inScenarioOptions = false;
}

void TSingleSelectionWindow::TurnOffAdvancedOptions()
{
    if (loadMode && !IsMultiPlayer())
        return;
    if (saveGameMode)
        return;
    if (!IsMultiPlayer())
        SetFocus(-1);
    GetWidget(ADVANCED_BACKGROUND_ID)->hide();
    durationSlider->hide();
    for (int i = 0; i < kNumPlayers; ++i) {
        GetWidget(i + 199)->hide();
        GetWidget(i + 207)->hide();
        GetWidget(i + 345)->hide();
        GetWidget(i + 263)->hide();
        if (!IsMultiPlayer())
            GetWidget(i + 353)->hide();
        GetWidget(i + 215)->hide();
        GetWidget(i + 223)->hide();
        GetWidget(i + 231)->hide();
        GetWidget(i + 239)->hide();
        GetWidget(i + 247)->hide();
        GetWidget(i + 255)->hide();
        GetWidget(i + 362)->hide();
        GetWidget(i + 370)->hide();
        GetWidget(i + 378)->hide();
    }
    GetWidget(PLAYER_HANDICAP_HEADER_ID)->hide();
    GetWidget(TURN_DURATION_HEADER_ID)->hide();
    GetWidget(m_townHeadingId)->hide();
    GetWidget(STARTING_HERO_HEADER_ID)->hide();
    GetWidget(STARTING_BONUS_HEADER_ID)->hide();
    netPlayerHandler.m_playerPos = -1;
    inAdvancedOptions = false;
}

// SetupAdvancedOptions calls it after TurnOffScenarioOptions, and the
// constructor calls it too.
void TSingleSelectionWindow::hideRandomMapOptions()
{
    if (saveGameMode || (loadMode && !IsMultiPlayer()))
        return;

    GetWidget(SSW_RANDOM_MAP_BACKGROUND)->hide();
    GetWidget(SSW_RANDOM_MAP_SIZE_LABEL)->hide();
    GetWidget(SSW_RANDOM_MAP_SIZE_SMALL)->hide();
    GetWidget(SSW_RANDOM_MAP_SIZE_MEDIUM)->hide();
    GetWidget(SSW_RANDOM_MAP_SIZE_LARGE)->hide();
    GetWidget(SSW_RANDOM_MAP_SIZE_XLARGE)->hide();
    GetWidget(SSW_RANDOM_MAP_UNDERGROUND)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMANS_LABEL)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMANS_FIRST)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMANS_2)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMANS_3)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMANS_4)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMANS_5)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMANS_6)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMANS_7)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMANS_LAST)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMANS_ANY)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_LABEL)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_1)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_2)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_3)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_4)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_5)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_6)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_LAST)->hide();
    GetWidget(SSW_RANDOM_MAP_HUMAN_TEAMS_ANY)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_LABEL)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_FIRST)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_1)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_2)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_3)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_4)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_5)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_6)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_LAST)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTERS_ANY)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_LABEL)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_1)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_2)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_3)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_4)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_5)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_LAST)->hide();
    GetWidget(SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY)->hide();
    GetWidget(SSW_RANDOM_MAP_WATER_LABEL)->hide();
    GetWidget(SSW_RANDOM_MAP_WATER_FIRST)->hide();
    GetWidget(SSW_RANDOM_MAP_WATER_NORMAL)->hide();
    GetWidget(SSW_RANDOM_MAP_WATER_ISLANDS)->hide();
    GetWidget(SSW_RANDOM_MAP_WATER_LAST)->hide();
    GetWidget(SSW_RANDOM_MAP_MONSTERS_LABEL)->hide();
    GetWidget(SSW_RANDOM_MAP_MONSTERS_FIRST)->hide();
    GetWidget(SSW_RANDOM_MAP_MONSTERS_NORMAL)->hide();
    GetWidget(SSW_RANDOM_MAP_MONSTERS_LAST)->hide();
    GetWidget(SSW_RANDOM_MAP_MONSTERS_ANY)->hide();
    GetWidget(SSW_SHOW_RANDOM_MAPS)->hide();
    m_inFilterOptions = false;
}

bool TSingleSelectionWindow::ProcessRightSelect(int id)
{
    // File rows consume right clicks without opening a popup.
    if (id >= SCENARIO_NAME_1_ID && id <= SCENARIO_NAME_18_ID)
        return true;

    switch (id) {
    case FACE_ID_1:
    case FACE_ID_2:
    case FACE_ID_3:
    case FACE_ID_4:
    case FACE_ID_5:
    case FACE_ID_6:
    case FACE_ID_7:
    case FACE_ID_8: {
        if (loadMode) {
            int nbr = id - FACE_ID_1;
            int heroId = gpGame->sSetup.startingHero[nbr];
            int displayFace = GetDisplayFace(nbr);
            const char* faceName = GetHeroName(nbr);
            if (displayFace != -1) {
                hero* theHero = &gpGame->getHeroReference(heroId);
                CHeroDlg dlg(!saveGameMode && !loadMode);
                dlg.CreateWin(HeroPix[displayFace], faceName,
                              heroSpecificAbility, heroId,
                              theHero->GetSpecificAbilityTextShort(),
                              theHero->getClassName());
                dlg.DoModal(false);
            }
        } else {
            CNetPlayerHandlerPlayer* pPlayer =
                netPlayerHandler.GetPlayerInPos(id - FACE_ID_1);
            if (!pPlayer)
                pPlayer = netPlayerHandler.GetCompPlayerInPos(id - FACE_ID_1);
            if (!pPlayer)
                break;

            bool noHero = false;
            if (pPlayer->m_heroIndex == -1
                && !HasRandomHero(id - FACE_ID_1)
                && !HasNonRandomHero(id - FACE_ID_1))
                noHero = true;
            if (noHero)
                break;

            int displayFace = GetDisplayFace(id - FACE_ID_1);
            if (pPlayer->m_heroIndex == -1 && displayFace == -1) {
                CBonusDlg dlg(!saveGameMode && !loadMode);
                dlg.CreateWin((*GameText)[GENERAL_TEXT_SCENARIO_RANDOM_HERO_CAPTION], randomHero,
                              (*GameText)[GENERAL_TEXT_RANDOM_HERO],
                              (*GameText)[GENERAL_TEXT_SCENARIO_RANDOM_HERO_DESCRIPTION]);
                dlg.DoModal(false);
            } else {
                int heroNbr = GetHeroInPos(id - FACE_ID_1);
                if (heroNbr != -1) {
                    hero* theHero = &gpGame->getHeroReference(heroNbr);
                    CHeroDlg dlg(!saveGameMode && !loadMode);
                    dlg.CreateWin(HeroPix[displayFace],
                                  GetHeroName(id - FACE_ID_1),
                                  heroSpecificAbility, heroNbr,
                                  theHero->GetSpecificAbilityTextShort(),
                                  theHero->getClassName());
                    dlg.DoModal(false);
                }
            }
        }
        DisplayChat();
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        break;
    }

    case TOWN_ID_1:
    case TOWN_ID_2:
    case TOWN_ID_3:
    case TOWN_ID_4:
    case TOWN_ID_5:
    case TOWN_ID_6:
    case TOWN_ID_7:
    case TOWN_ID_8: {
        int gamePos = id - TOWN_ID_1;
        TTownType townType;
        if (loadMode)
            townType = gpGame->sSetup.alignment[gamePos];
        else {
            townType = GetDisplayTown(gamePos);
        }

        if (townType == eTownNeutral) {
            CBonusDlg dlg(!saveGameMode && !loadMode);
            dlg.CreateWin((*GameText)[GENERAL_TEXT_SCENARIO_RANDOM_TOWN_CAPTION], randomTown,
                          (*GameText)[GENERAL_TEXT_RANDOM_HERO],
                          (*GameText)[GENERAL_TEXT_SCENARIO_RANDOM_TOWN_DESCRIPTION]);
            dlg.DoModal(false);
        } else {
            CTownDlg dlg(!saveGameMode && !loadMode);
            dlg.CreateWin(TownPix, townType * 2 + 2, townType);
            dlg.DoModal(false);
        }
        DisplayChat();
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        break;
    }

    case BONUS_ID_1:
    case BONUS_ID_2:
    case BONUS_ID_3:
    case BONUS_ID_4:
    case BONUS_ID_5:
    case BONUS_ID_6:
    case BONUS_ID_7:
    case BONUS_ID_8: {
        CBonusDlg dlg(!saveGameMode && !loadMode);
        int sprite = 9;
        const char* header = "";
        const char* bonusEx = "";
        const char* desc = "";
        int bonus = NEW_MAP_BONUS_RANDOM;
        int townType = TOWN_CASTLE;

        if (loadMode) {
            bonus = gpGame->sSetup.startingBonus[id - BONUS_ID_1];
            townType = gpGame->sSetup.alignment[id - BONUS_ID_1];
        } else {
            CNetPlayerHandlerPlayer* pPlayer =
                netPlayerHandler.GetPlayerInPos(id - BONUS_ID_1);
            if (!pPlayer)
                pPlayer = netPlayerHandler.GetCompPlayerInPos(id - BONUS_ID_1);
            if (!pPlayer)
                break;
            bonus = pPlayer->m_startBonusIndex;
            townType = GetDisplayTown(id - BONUS_ID_1);
        }

        switch (bonus) {
        case NEW_MAP_BONUS_ARTIFACT:
            sprite = 9;
            header = (*GameText)[GENERAL_TEXT_ARTIFACT_BONUS];
            desc = (*GameText)[GENERAL_TEXT_STARTING_ARTIFACT_DESCRIPTION];
            break;
        case NEW_MAP_BONUS_GOLD:
            sprite = 8;
            header = (*GameText)[GENERAL_TEXT_GOLD_BONUS];
            bonusEx = (*GameText)[GENERAL_TEXT_STARTING_GOLD_RANGE];
            desc = (*GameText)[GENERAL_TEXT_STARTING_GOLD_DESCRIPTION];
            break;
        case NEW_MAP_BONUS_RESOURCE:
            sprite = townType;
            if (sprite == TOWN_CONFLUX)
                sprite = TOWN_INFERNO;
            header = (*GameText)[GENERAL_TEXT_RESOURCE_BONUS];
            bonusEx = GetResourceBonusCaption(townType);
            desc = GetResourceBonusDescription(townType);
            break;
        case NEW_MAP_BONUS_RANDOM:
            sprite = 10;
            header = (*GameText)[GENERAL_TEXT_RANDOM_BONUS];
            desc = (*GameText)[GENERAL_TEXT_STARTING_RANDOM_BONUS_DESCRIPTION];
            break;
        }

        if (sprite == -1) {
            sprite = 0;
        }

        dlg.CreateWin(header, Resource, sprite, bonusEx, desc);
        dlg.DoModal(false);
        DisplayChat();
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        break;
    }

    case FLAG_RCLICK_ID: {
        CTeamAlignmentDlg dlg(!saveGameMode && !loadMode);
        dlg.CreateWin();
        dlg.DoModal(false);
        DisplayChat();
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        break;
    }

    default:
        if (!CHeroWindowEx::ProcessRightSelect(id))
            break;
        DisplayChat();
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        break;
    }

    return true;
}

int TSingleSelectionWindow::GetFileSpecNbr()
{
    if (gpGame->is_tutorial) {
        if (!loadMode && !saveGameMode)
            return 3;
        return 4;
    }
    return (loadMode || saveGameMode) + campaignMode;
}

char* TSingleSelectionWindow::getHeaderDirectory()
{
    if (m_randomMapMode)
        return const_cast<char*>("random_maps");
    if (loadMode || saveGameMode)
        return const_cast<char*>("games");
    return const_cast<char*>("maps");
}

void TSingleSelectionWindow::GetHeaders(
    std::vector<GameSelectionHeadersStruct>* headers)
{
    _finddata_t* mapNames = new _finddata_t[5000];
    int count = 0;
    long res;
    char* pszDir;
    int gameFileProblem;
    int x;
    chdir(getHeaderDirectory());
    res = _findfirst(fileSpec[GetFileSpecNbr()], mapNames);
    if (res != -1) {
        count = 1;
        while (_findnext(res, &mapNames[count]) == 0)
            ++count;
        _findclose(res);
    }
    chdir("..");

    headers->clear();
    GameSelectionHeadersStruct mapHeader;
    pszDir = getHeaderDirectory();
    for (x = 0; x < count; ++x) {
        gameFileProblem = GetHeader(pszDir, mapNames[x].name, &mapHeader);
        if (!gameFileProblem) {
            if (!IsMultiPlayer()
                    || mapHeader.m_header.maxNumHumanPlayers >= 2)
                headers->push_back(mapHeader);
        }
    }
    delete[] mapNames;
    setMapHeaders(headers);
}

void TSingleSelectionWindow::setMapHeaders(
    std::vector<GameSelectionHeadersStruct>* list)
{
    bool b;

    SelectionHeaders = *list;
    currentMap = 0;
    if (SelectionHeaders.size() == 0 && loadMode)
        notifyNoSaved = 1;

    sortDirection = 0;
    sortWhich = 1;
    SortMaps(2, false, false);

    if (SelectionHeaders.size()) {
        fileSlider->SetResolution(
            SelectionHeaders.size() - g_scenarioListVisibleRows + 1);
        if (saveGameMode || loadMode)
            b = HighlightFile(
                g_newGameFileName);
        else
            b = HighlightFile(
                g_mapFileName);
        if (saveGameMode && !b) {
            currentMap = -1;
            BackupGameHeaders(gpGame, saveHeader);
        } else {
            SetCurrentMap(currentMap, false);
            lastDiff = SelectionHeaders[currentMap].m_setup.difficulty;
            UpdateGameVars();
        }
    }
    receivedMaps = true;
}

int TSingleSelectionWindow::GetHeader(char* dir, char* cFilename, GameSelectionHeadersStruct* pHeader)
{
    int gameFileProblem = 0;

    strcpy(gpGame->sSetup.m_path, dir);
    strcpy(gpGame->sSetup.cFilename, cFilename);
    gpGame->sSetup.bThisFileInitialized = 0;

    if (!saveGameMode)
        gpGame->SetupOrigData();

    const SGameSetupOptions* setup;
    if (!loadMode && !saveGameMode) {
        gpGame->InitNewGame(1, 0, NULL, NULL);
        if (!gpGame->sSetup.bThisFileInitialized)
            return 1;
        pHeader->m_header = gpGame->sMapHeader;
        setup = &gpGame->sSetup;
    } else {
        gameFileProblem = pHeader->m_saved.Load(NULL);
        if (gameFileProblem)
            return 1;
        pHeader->m_header = pHeader->m_saved.m_mapHeader;
        setup = &pHeader->m_saved.m_mapSetup;
    }

    pHeader->m_setup = *setup;
    memcpy(pHeader->m_heroAvailability, gpGame->heroAllocInfo,
           sizeof(pHeader->m_heroAvailability));
    strncpy(pHeader->m_title, pHeader->m_header.Name.c_str(),
            sizeof(pHeader->m_title) - 1);
    strncpy(pHeader->m_description, pHeader->m_header.Description.c_str(),
            sizeof(pHeader->m_description) - 1);

    if (dir[0])
        chdir(dir);
    HANDLE hFile = CreateFileA(
        cFilename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (hFile != INVALID_HANDLE_VALUE) {
        GetFileTime(hFile, NULL, NULL, &pHeader->m_fileTime);
        CloseHandle(hFile);
    }
    if (dir[0])
        chdir("..");

    if (!loadMode && !saveGameMode) {
        if (pHeader->m_header.iVersion == MAP_FORMAT_SHADOW_OF_DEATH
            || pHeader->m_header.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA
            || pHeader->m_header.iVersion == MAP_FORMAT_ARMAGEDDONS_BLADE) {
            if (pHeader->m_header.IsPlayable)
                return gameFileProblem;
            strcpy(pHeader->m_description, GameText->GetText(GENERAL_TEXT_MAP_NOT_PLAYABLE));
        } else {
            pHeader->m_header.m_lossCondition.Type = eLCNone;
            pHeader->m_header.m_victoryCondition.Type = eVCNone;
            pHeader->m_header.iDifficulty = 0;
            strcpy(pHeader->m_title, GameText->GetText(GENERAL_TEXT_OLD_MAP_FORMAT_LABEL));
            strcpy(pHeader->m_description, GameText->GetText(GENERAL_TEXT_MAP_FORMAT_OUTDATED));
        }
        return gameFileProblem;
    }

    if (pHeader->m_saved.version < 25
        && (pHeader->m_saved.version < 16
            || pHeader->m_saved.version > 18)) {
        strcpy(pHeader->m_title, GameText->GetText(GENERAL_TEXT_OLD_MAP_FORMAT_LABEL));
        strcpy(pHeader->m_description, GameText->GetText(GENERAL_TEXT_MAP_DATA_INVALID));
    }

    if (strnicmp(pHeader->m_setup.cFilename, GameText->GetText(GENERAL_TEXT_AUTOSAVE_NAME),
                  strlen(GameText->GetText(GENERAL_TEXT_AUTOSAVE_NAME))) == 0)
        strcpy(pHeader->m_title, GameText->GetText(GENERAL_TEXT_AUTOSAVE_NAME));
    return gameFileProblem;
}

void TSingleSelectionWindow::applyHeaderToGame(
    GameSelectionHeadersStruct* header)
{
    gpGame->sSetup = header->m_setup;
    memcpy(gpGame->heroAllocInfo, header->m_heroAvailability,
           sizeof(header->m_heroAvailability));
    gpGame->sMapHeader.AssignData(&header->m_header, header->m_title,
                                 header->m_description);
    gpGame->sSetup.turnDuration = static_cast<signed char>(durationIndex);
    gpGame->sSetup.difficulty = static_cast<signed char>(lastDiff);
    m_descriptionWidget->setText(header->m_description);
}

// Load mode re-resolves the selected row after the description's setText
// has run widget code, so it checks that the row is still inside the
// table.
void TSingleSelectionWindow::UpdateGameVars()
{
    if (SelectionHeaders.size() == 0)
        return;

    if (m_randomMapSelected) {
        applyHeaderToGame(&m_localHeader);
        return;
    }

    if (currentMap == -1) {
        if (saveGameMode) {
            BackupGameHeaders(gpGame, saveHeader);
            durationIndex = gpGame->sSetup.turnDuration;
            lastDiff = gpGame->sSetup.difficulty;
        }
        return;
    }

    if (SelectionHeaders.size() < static_cast<unsigned int>(currentMap))
        return;

    GameSelectionHeadersStruct& selected = SelectionHeaders[currentMap];
    applyHeaderToGame(&selected);

    if (campaignMode)
        gpGame->sSetup.turnDuration = 10;

    if (loadMode) {
        // SetText can run widget code. Measured, not adopted: indexing
        // SelectionHeaders [currentMap] in each copy below.
        static_cast<void>(SelectionHeaders.begin() + currentMap < SelectionHeaders.end());
        GameSelectionHeadersStruct& loaded = SelectionHeaders[currentMap];
        memcpy(gpGame->playerDead, loaded.m_saved.m_deadPlayer,
               sizeof(loaded.m_saved.m_deadPlayer));
        memcpy(g_wasHuman, loaded.m_saved.m_humanPlayer,
               sizeof(loaded.m_saved.m_humanPlayer));
    }
}

void TSingleSelectionWindow::MakeHeroFilter()
{
    THeroClass heroClass1;
    THeroClass heroClass2;
    int i;
    CNetPlayerHandlerPlayer* pPlayer;
    TTownType town;
    int hero_id;

    if (saveGameMode)
        return;
    for (i = 0; i < kNumPlayers; ++i) {
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;
        if (loadMode && gpGame->playerDead[i])
            continue;
        pPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pPlayer)
            continue;
        town = GetDisplayTown(i);
        if (town == eTownNeutral)
            continue;
        switch (town) {
        case TOWN_RAMPART:
            heroClass1 = eClassDruid;
            heroClass2 = eClassRanger;
            break;
        case TOWN_TOWER:
            heroClass1 = eClassWizard;
            heroClass2 = eClassAlchemist;
            break;
        case TOWN_INFERNO:
            heroClass1 = eClassPagan;
            heroClass2 = eClassHeretic;
            break;
        case TOWN_NECROPOLIS:
            heroClass1 = eClassDeathKnight;
            heroClass2 = eClassNecromancer;
            break;
        case TOWN_DUNGEON:
            heroClass1 = eClassOverlord;
            heroClass2 = eClassWarlock;
            break;
        case TOWN_STRONGHOLD:
            heroClass1 = eClassBarbarian;
            heroClass2 = eClassBattleMage;
            break;
        case TOWN_FORTRESS:
            heroClass1 = eClassBeastmaster;
            heroClass2 = eClassWitch;
            break;
        case TOWN_CONFLUX:
            heroClass1 = eClassPlanesWalker;
            heroClass2 = eClassElementalist;
            break;
        case TOWN_CASTLE:
            heroClass1 = eClassKnight;
            heroClass2 = eClassCleric;
            break;
        default:
            heroClass1 = eClassKnight;
            heroClass2 = eClassCleric;
            break;
        }
        pPlayer->m_availableHeroesCount = 0;
        for (hero_id = 0; hero_id < kNumHeroes; ++hero_id) {
            if (gpGame->heroAllocInfo[hero_id] != -1)
                continue;
            if (akHeroTraits[hero_id].m_class != heroClass1
                    && akHeroTraits[hero_id].m_class != heroClass2)
                continue;
            const std::map<int, type_map_hero_info>& setups =
                gpGame->sMapHeader.m_heroPlayerSetups;
            std::map<int, type_map_hero_info>::const_iterator it = setups.find(hero_id);
            if (it != setups.end()) {
                if (!it->second.m_players[i])
                    continue;
            }
            pPlayer->m_availableHeroes[pPlayer->m_availableHeroesCount] = hero_id;
            ++pPlayer->m_availableHeroesCount;
            if (pPlayer->m_availableHeroesCount >= 16)
                break;
        }
    }
}

TSingleSelectionWindow::~TSingleSelectionWindow();

const char* TSingleSelectionWindow::GetFileName(int which)
{
    if (which == -1) {
        return gpGame->sMapHeader.Name.c_str();
    }
    if (loadMode != 0 || saveGameMode != 0) {
        const char* mapName;
        if (SelectionHeaders.size() != 0
                && SelectionHeaders.size() > static_cast<unsigned int>(which))
            mapName = SelectionHeaders[which].m_title;
        else
            mapName = GameText->GetText(GENERAL_TEXT_EMPTY);
        if (strlen(mapName) == 0)
            mapName = GameText->GetText(GENERAL_TEXT_UNNAMED);
        return mapName;
    }
    return SelectionHeaders[which].m_setup.cFilename;
}

const char* TSingleSelectionWindow::GetMapName(int which)
{
    if (m_randomMapSelected != 0)
        return GameText->GetText(GENERAL_TEXT_RANDOM_MAP_SCENARIO_NAME);
    if (which == -1)
        return gpGame->sSetup.cFilename;
    if (loadMode == 0 && saveGameMode == 0) {
        const char* mapName;
        if (which >= 0
                && SelectionHeaders.size() > static_cast<unsigned int>(which))
            mapName = SelectionHeaders[which].m_title;
        else
            mapName = GameText->GetText(GENERAL_TEXT_EMPTY);
        if (strlen(mapName) == 0)
            mapName = GameText->GetText(GENERAL_TEXT_UNNAMED);
        return mapName;
    }
    return SelectionHeaders[which].m_setup.cFilename;
}

void GetVCText(VictoryConditionStruct* vc, char* sText)
{
    signed char vcType = vc->Type;
    const char* desc = VictoryText[vcType + 1];
    strcpy(sText, desc);
    if (vcType != -1 && vc->AllowNormalVictory != 0)
        sprintf(sText,
                "%s %s %s",
                desc,
                GameText->GetText(GENERAL_TEXT_LEVEL_UP_OR), VictoryText[0]);
    else
        strcpy(sText, desc);
}

void GetLCText(LossConditionStruct* lc, char* sText)
{
    strcpy(sText, LossText[lc->Type + 1]);
}

void TSingleSelectionWindow::DrawBasicMapInfo()
{
    if (SelectionHeaders.size() == 0 && saveGameMode == 0)
        return;
    NewSMapHeader* mp = &gpGame->sMapHeader;
    VictoryConditionStruct* vc = &gpGame->sMapHeader.m_victoryCondition;
    LossConditionStruct* lc = &gpGame->sMapHeader.m_lossCondition;
    const char* name;
    if (loadMode == 0 && saveGameMode == 0)
        name = GetMapName(currentMap);
    else
        name = GetFileName(currentMap);
    bigFont->DrawBoundedString(name, gpWindowManager->screenBitmap,
                                 422, 45, 324, 30, font::HEADING_HIGHLIGHT, font::LEFT_JUSTIFIED, -1);
    if (currentMap != -1
            && (loadMode != 0 || saveGameMode != 0 || m_randomMapMode != 0)) {
        _FILETIME time;
        _SYSTEMTIME sTime;
        char dateBuf[100];
        FileTimeToLocalFileTime(&m_fileHeaders[currentMap].m_fileTime,
                                &time);
        FileTimeToSystemTime(&time, &sTime);
        sprintf(dateBuf,
                "%d/%d/%d - %d:%02d",
                sTime.wMonth, sTime.wDay, sTime.wYear, sTime.wHour, sTime.wMinute);
        smallFont->DrawBoundedString(dateBuf,
            gpWindowManager->screenBitmap, 422, 27, 278, 18, font::WHITE, font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    }
    smallFont->DrawBoundedString(cDifficulty[mp->iDifficulty],
        gpWindowManager->screenBitmap, 414, 454, 89, 48, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    char ratingBuf[256];
    sprintf(ratingBuf, "%d%%",
            difficultyRating[gpGame->sSetup.difficulty]);
    smallFont->DrawBoundedString(ratingBuf,
        gpWindowManager->screenBitmap, 666, 454, 83, 48, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    if (chatShowing != 0)
        return;
    char vcText[256];
    char lcText[256];
    GetVCText(vc, vcText);
    GetLCText(lc, lcText);
    smallFont->DrawBoundedString(vcText,
        gpWindowManager->screenBitmap, 456, 305, 288, 32, font::WHITE, font::VERT_CENTER_JUSTIFIED, -1);
    smallFont->DrawBoundedString(lcText,
        gpWindowManager->screenBitmap, 456, 364, 288, 32, font::WHITE, font::VERT_CENTER_JUSTIFIED, -1);
    if (vc->Type >= 0 && vc->Type <= 11)
        VictoryIcon->Draw(0, vc->Type, 0, 0,
            VictoryIcon->GetWidth(), VictoryIcon->GetHeight(),
            gpWindowManager->screenBitmap, 420, 308, false, true);
    else
        VictoryIcon->Draw(0, 11, 0, 0,
            VictoryIcon->GetWidth(), VictoryIcon->GetHeight(),
            gpWindowManager->screenBitmap, 420, 308, false, true);
    if (lc->Type >= 0)
        LossIcon->Draw(0, lc->Type, 0, 0,
            LossIcon->GetWidth(), LossIcon->GetHeight(),
            gpWindowManager->screenBitmap, 420, 365, false, true);
    else
        LossIcon->Draw(0, 3, 0, 0,
            LossIcon->GetWidth(), LossIcon->GetHeight(),
            gpWindowManager->screenBitmap, 420, 365, false, true);
}

int TSingleSelectionWindow::Update()
{
    if (receivedMaps == 0) {
        if (IsHost())
            return 1;
        smallFont->DrawBoundedString(
            GameText->GetText(GENERAL_TEXT_RECEIVING_MAP_HEADERS), gpWindowManager->screenBitmap,
            433, 46, 210, 23, font::WHITE, font::VERT_CENTER_JUSTIFIED, -1);
        gpWindowManager->UpdateScreen();
        return 1;
    } else {
        DrawBasicMapInfo();
        if (inScenarioOptions) {
            int rows = g_scenarioListVisibleRows;
            if (SelectionHeaders.size() < static_cast<unsigned int>(rows))
                rows = SelectionHeaders.size();
            smallFont->DrawBoundedString(
                GameText->GetText(GENERAL_TEXT_MAP_SIZES), gpWindowManager->screenBitmap,
                25, 52, 132, 32, font::PRIMARY_HIGHLIGHT, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
            for (int i = 0; i < rows; ++i) {
                int rowY = 123 + i * 25;
                int nextColor = currentMap == currentIndex + i
                ? font::WHITE_HIGHLIGHT : font::WHITE;
                if (SelectionHeaders.size()
                        > static_cast<unsigned int>(currentIndex + i)) {
                    GameSelectionHeadersStruct* hdr =
                        &SelectionHeaders[currentIndex + i];
                    int frame;
                    switch (hdr->m_header.iVersion) {
                    case MAP_FORMAT_RESTORATION_OF_ERATHIA:
                        frame = 0;
                        break;
                    case MAP_FORMAT_ARMAGEDDONS_BLADE:
                        frame = 1;
                        break;
                    default:
                        frame = hdr->m_header.iVersion == MAP_FORMAT_SHADOW_OF_DEATH
                            ? 2 : -1;
                        break;
                    }
                    if ((saveGameMode != 0 || loadMode != 0)
                            && hdr->m_saved.m_campaignGame != 0) {
                        switch (hdr->m_saved.m_campaign.iCurrentCampaign) {
                        case CAMPAIGN_GOOD1:
                        case CAMPAIGN_GOOD2:
                        case CAMPAIGN_NEUTRAL1:
                        case CAMPAIGN_GOOD3:
                        case CAMPAIGN_EVIL1:
                        case CAMPAIGN_EVIL2:
                        case CAMPAIGN_SECRET1:
                            frame = 0;
                            break;
                        case CAMPAIGN_AB:
                        case CAMPAIGN_BLOOD:
                        case CAMPAIGN_SLAYER:
                        case CAMPAIGN_FESTIVAL:
                        case CAMPAIGN_FOOL:
                        case CAMPAIGN_FIRE:
                            frame = 1;
                            break;
                        case CAMPAIGN_CRAG:
                        case CAMPAIGN_YOG:
                        case CAMPAIGN_GEM:
                        case CAMPAIGN_GELU:
                        case CAMPAIGN_SANDRO:
                        case CAMPAIGN_FINAL:
                        case CAMPAIGN_SECRET:
                            frame = 2;
                            break;
                        }
                    }
                    char text[100];
                    sprintf(text,
                            "%d/%d",
                            hdr->m_header.numPlayers, hdr->m_header.maxNumHumanPlayers);
                    smallFont->DrawBoundedString(
                        text, gpWindowManager->screenBitmap,
                        26, rowY - 1, 30, 25, font::TColor(nextColor), font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                    const char* sizeText;
                    if (hdr->m_header.Size == MAP_DIMENSION_SMALL)
                        sizeText = GameText->GetText(GENERAL_TEXT_MAP_SIZE_SMALL_ABBREVIATION);
                    else if (hdr->m_header.Size == MAP_DIMENSION_MEDIUM)
                        sizeText = GameText->GetText(GENERAL_TEXT_MAP_SIZE_MEDIUM_ABBREVIATION);
                    else if (hdr->m_header.Size == MAP_DIMENSION_LARGE)
                        sizeText = GameText->GetText(GENERAL_TEXT_MAP_SIZE_LARGE_ABBREVIATION);
                    else
                        sizeText = GameText->GetText(GENERAL_TEXT_MAP_SIZE_EXTRA_LARGE_ABBREVIATION);
                    strcpy(text, sizeText);
                    smallFont->DrawBoundedString(
                        text, gpWindowManager->screenBitmap,
                        59, rowY - 1, 30, 25, font::TColor(nextColor), font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                    if (frame >= 0)
                        m_versionIcon->Draw(0, frame, 0, 0,
                            m_versionIcon->GetWidth(), m_versionIcon->GetHeight(),
                            gpWindowManager->screenBitmap, 91, rowY, false, true);
                    smallFont->DrawBoundedString(
                        GetMapName(currentIndex + i),
                        gpWindowManager->screenBitmap,
                        125, rowY - 1, 184, 25, font::TColor(nextColor), font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                    if (hdr->m_header.m_victoryCondition.Type >= 0
                            && hdr->m_header.m_victoryCondition.Type <= 11)
                        VictoryIcon->Draw(0,
                            hdr->m_header.m_victoryCondition.Type, 0, 0,
                            VictoryIcon->GetWidth(),
                            VictoryIcon->GetHeight(),
                            gpWindowManager->screenBitmap, 309, rowY, false, true);
                    else
                        VictoryIcon->Draw(0, 11, 0, 0,
                            VictoryIcon->GetWidth(),
                            VictoryIcon->GetHeight(),
                            gpWindowManager->screenBitmap, 309, rowY, false, true);
                    if (hdr->m_header.m_lossCondition.Type >= 0)
                        LossIcon->Draw(0,
                            hdr->m_header.m_lossCondition.Type, 0, 0,
                            LossIcon->GetWidth(),
                            LossIcon->GetHeight(),
                            gpWindowManager->screenBitmap, 342, rowY, false, true);
                    else
                        LossIcon->Draw(0, 3, 0, 0,
                            LossIcon->GetWidth(),
                            LossIcon->GetHeight(),
                            gpWindowManager->screenBitmap, 342, rowY, false, true);
                }
            }
        }
        if (inAdvancedOptions) {
            UpdateNames();
            int pos;
            bigFont->DrawBoundedString(
                GameText->GetText(GENERAL_TEXT_ADVANCED_OPTIONS), gpWindowManager->screenBitmap,
                58, 24, 334, 25, font::HEADING_HIGHLIGHT, font::CENTER_JUSTIFIED, -1);
            smallFont->DrawBoundedString(
                GameText->GetText(GENERAL_TEXT_ADVANCED_OPTIONS_HELP), gpWindowManager->screenBitmap,
                58, 48, 334, 34, font::WHITE, font::CENTER_JUSTIFIED, -1);
            smallFont->DrawBoundedString(
                TurnDurations[gpGame->sSetup.turnDuration],
                gpWindowManager->screenBitmap, 256, 556, 134, 18, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
            pos = 0;
            for (int i = 0; i < kNumPlayers; ++i) {
                if (gpGame->sSetup.playerPos[i] >= 0
                        && (loadMode == 0
                            || gpGame->playerDead[i] == 0)) {
                    DrawHeroAdvancedOption(i, false, pos);
                    ++pos;
                }
            }
        }
        if (m_inFilterOptions) {
            bigFont->DrawBoundedString(
                GameText->GetText(GENERAL_TEXT_RANDOM_MAP_SETUP), gpWindowManager->screenBitmap,
                58, 24, 334, 25, font::HEADING_HIGHLIGHT, font::CENTER_JUSTIFIED, -1);
            smallFont->DrawBoundedString(
                GameText->GetText(GENERAL_TEXT_RANDOM_MAP_SETUP_HELP), gpWindowManager->screenBitmap,
                58, 48, 334, 34, font::WHITE, font::CENTER_JUSTIFIED, -1);
            updateRandomMapOptionWidgets();
        }
    }
    gpWindowManager->UpdateScreen();
    return 1;
}

void TSingleSelectionWindow::DoModal(bool fade)
{
    if ((loadMode == 0 && saveGameMode == 0)
            || (loadMode != 0 && IsMultiPlayer()))
        durationSlider->SetState(11);
    gpWindowManager->DoDialogDraw(this,
        heroWindow::HeroWindowHandler, ::Update, 0);
}

// Refresh the game vars, clear every seat and the disabled slots' CanBeHuman,
// then re-seat. Multiplayer fills seats from the unassigned pool; single-player
// walks the attribute rungs - first human-only slot (converting the rest to
// computer-only and seeding townIndex from the row's alignment), else first
// human slot, else the first enabled slot with its CanBeComputer dropped.
void TSingleSelectionWindow::SetHumanSlot()
{
    CNetPlayerHandlerPlayer* player;
    int i;
    NewSMapHeader* mp;

    if (saveGameMode)
        return;
    UpdateGameVars();
    mp = &gpGame->sMapHeader;
    for (i = 0; i < kNumPlayers; ++i) {
        netPlayerHandler.m_humanPlayers[i].m_playerPos = -1;
        if (loadMode && gpGame->playerDead[i])
            mp->PlayerSlotAttributes[i].CanBeHuman = 0;
    }
    if (IsMultiPlayer()) {
        if (loadMode) {
            int i;
            for (i = 0; i < kNumPlayers; ++i) {
                if (g_wasHuman[i]
                        && mp->PlayerSlotAttributes[i].CanBeHuman) {
                    int iFreePlayer = netPlayerHandler.GetUnassignedPlayerPos();
                    if (iFreePlayer == -1)
                        break;
                    netPlayerHandler.m_humanPlayers[iFreePlayer].m_playerPos = i;
                }
            }
            for (i = 0; i < kNumPlayers; ++i) {
                if (mp->PlayerSlotAttributes[i].CanBeHuman
                        && !netPlayerHandler.GetPlayerInPos(i)) {
                    int iFreePlayer = netPlayerHandler.GetUnassignedPlayerPos();
                    if (iFreePlayer == -1)
                        break;
                    netPlayerHandler.m_humanPlayers[iFreePlayer].m_playerPos = i;
                }
            }
            return;
        } else {
            int i;
            for (i = 0; i < kNumPlayers; ++i) {
                if (mp->PlayerSlotAttributes[i].CanBeHuman) {
                    int iFreePlayer = netPlayerHandler.GetUnassignedPlayerPos();
                    if (iFreePlayer == -1)
                        break;
                    netPlayerHandler.m_humanPlayers[iFreePlayer].m_playerPos = i;
                }
            }
        }
    } else {
        int x;
        for (x = 0; x < kNumPlayers; ++x) {
            if (mp->PlayerSlotAttributes[x].CanBeHuman
                    && !mp->PlayerSlotAttributes[x].CanBeComputer) {
                if (!IsMultiPlayer()) {
                    for (int q = x; q < kNumPlayers; ++q) {
                        mp->PlayerSlotAttributes[q].CanBeHuman = 0;
                        mp->PlayerSlotAttributes[q].CanBeComputer = 1;
                    }
                }
                if (IsHost() && SelectionHeaders.size() > 0) {
                    CNetPlayerHandlerPlayer* player;
                    player = GetThisPlayer();
                    if (player) {
                        GameSelectionHeadersStruct* header = m_randomMapSelected
                            ? &m_localHeader
                            : &SelectionHeaders[currentMap];
                        player->m_playerPos = x;
                        player->m_townIndex = header->m_setup.alignment[x];
                    }
                }
                return;
            }
        }
        for (x = 0; x < kNumPlayers; ++x) {
            if (mp->PlayerSlotAttributes[x].CanBeHuman) {
                if (IsHost()) {
                    CNetPlayerHandlerPlayer* player;
                    player = GetThisPlayer();
                    if (player)
                        player->m_playerPos = x;
                }
                return;
            }
        }
        for (x = 0; x < kNumPlayers; ++x) {
            if (mp->PlayerSlotAttributes[x].CanBeHuman
                    || mp->PlayerSlotAttributes[x].CanBeComputer) {
                mp->PlayerSlotAttributes[x].CanBeComputer = 0;
                if (IsHost()) {
                    CNetPlayerHandlerPlayer* player;
                    player = GetThisPlayer();
                    if (player)
                        player->m_playerPos = x;
                }
                return;
            }
        }
        player = GetThisPlayer();
        if (player)
            player->m_playerPos = -1;
    }
}

inline void TSingleSelectionWindow::OnSortMaps(int how)
{
    if (pNewPlayerUpdateMan && pNewPlayerUpdateMan->IsSendingHeaders())
        return;
    if (sortWhich == how)
        sortDirection ^= 1;
    else {
        sortDirection = 0;
        sortWhich = how;
    }
    SortMaps(how, true, true);
    SetCurrentMap(0, true);
}

// Sort the source list (m_randomMapHeaders in random-map mode, m_fileHeaders
// otherwise) by the picked column, refill SelectionHeaders through the size filter,
// broadcast the pick when hosting, and redraw. The sorts are std::sort over the
// module-local per-column functors.
void TSingleSelectionWindow::SortMaps(int how, bool sendSortMsg,
                                      bool bUpdate)
{
    std::vector<GameSelectionHeadersStruct>* src = getSourceHeaders();
    currentIndex = 0;
    currentMap = 0;
    switch (how) {
    case SORT_MAPS_BY_NAME: {
        std::sort(src->begin(), src->end(),
                  TSortMapsByName(sortDirection, saveGameMode || loadMode));
        break;
    }
    case SORT_MAPS_BY_PLAYERS:
        std::sort(src->begin(), src->end(),
                  TSortMapsByPlayers(sortDirection));
        break;
    case SORT_MAPS_BY_VERSION: {
        std::sort(src->begin(), src->end(),
                  TSortMapsByVersion(sortDirection, saveGameMode || loadMode));
        break;
    }
    case SORT_MAPS_BY_SIZE:
        std::sort(src->begin(), src->end(),
                  TSortMapsBySize(sortDirection));
        break;
    case SORT_MAPS_BY_VICTORY:
        std::sort(src->begin(), src->end(),
                  TSortMapsByVictory(sortDirection));
        break;
    case SORT_MAPS_BY_LOSS:
        std::sort(src->begin(), src->end(),
                  TSortMapsByLoss(sortDirection));
        break;
    }
    SelectionHeaders.clear();
    for (int x = 0; x < src->size(); ++x) {
        if (filterSize == 0 || filterSize == (*src)[x].m_header.Size) {
            SelectionHeaders.push_back((*src)[x]);
        }
    }
    if (gbRemoteOn != 0 && IsHost() && sendSortMsg != 0) {
        CSortMapsMsg msg(how, sortDirection);
        TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
    }
    if (SelectionHeaders.size() != 0)
        UpdateGameVars();
    fileSlider->SetState(currentIndex);
    if (bUpdate) {
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
    }
}

void TSingleSelectionWindow::UpdateAllyEnemyFlags(bool update)
{
    long ally_count = 0;
    long enemy_count = 0;
    int playerPos;
    CNetPlayerHandlerPlayer* player;

    if (saveGameMode || (loadMode && !IsMultiPlayer()))
        return;

    if (!flagBack->IsSaved())
        flagBack->Save(456, 402);
    else if (update)
        flagBack->Restore(false);

    if (saveGameMode) {
        playerPos = gpGame->GetLocalPlayerGamePos();
    } else {
        player = GetThisPlayer();
        if (!player)
            return;
        playerPos = player->m_playerPos;
    }

    widget* flag;
    for (int i = 0; i < kNumPlayers; ++i) {
        flag = GetWidget(i + 120);
        flag->hide();
        flag = GetWidget(i + 112);
        flag->hide();

        if (gpGame->sSetup.playerPos[i] < 0)
            continue;

        if (gpGame->OnSameTeam(i, playerPos)) {
            flag = GetWidget(ally_count + 112);
            flag->show();
            GetWidget(ally_count + 112)->send_message(
                widget::WIDGET_SET_ICON_FRAME, i);
            ++ally_count;
        } else {
            flag = GetWidget(enemy_count + 120);
            flag->show();
            GetWidget(enemy_count + 120)->send_message(
                widget::WIDGET_SET_ICON_FRAME, i);
            ++enemy_count;
        }
    }

    if (update) {
        DrawWindow(false, ALLY_FLAG1_ID, ENEMY_FLAG8_ID);
        DrawWindow(false, ENEMY_TEXT_ID, ENEMY_TEXT_ID);
        gpWindowManager->UpdateScreen(456, 402, 290, 25);
    }
}

void TSingleSelectionWindow::SetCurrentMap(int map, bool bUpdate)
{
    int i;
    if (map >= static_cast<int>(SelectionHeaders.size()))
        return;
    message msg;
    msg.id = 0;
    msg.codeX = 0;
    msg.codeY = 0;
    msg.qualifier = 0;
    msg.mouseX = 0;
    msg.mouseY = 0;
    msg.extra = 0;
    msg.window = NULL;
    mapChanged = currentMap != map || saveGameMode;
    currentMap = map;
    if (map == -1 && !m_randomMapSelected) {
        if (saveGameMode) {
            UpdateGameVars();
            msg.id = MESSAGE_WIDGET;
            msg.codeY = 189;
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            switch (gpGame->sMapHeader.Size) {
            case MAP_DIMENSION_SMALL:
                msg.extra = 0;
                break;
            case MAP_DIMENSION_MEDIUM:
                msg.extra = 1;
                break;
            case MAP_DIMENSION_LARGE:
                msg.extra = 2;
                break;
            case MAP_DIMENSION_EXTRA_LARGE:
                msg.extra = 3;
                break;
            default:
                msg.extra = 4;
                break;
            }
            BroadcastMessage(msg);
            m_descriptionWidget->setText(gpGame->sMapHeader.Description.c_str());
        } else {
            m_descriptionWidget->setText("");
        }
    } else {
        if (m_randomMapSelected)
            m_currentHeader = &m_localHeader;
        else
            m_currentHeader = &SelectionHeaders[map];
        if (saveGameMode) {
            strcpy(g_newGameFileName,
                   m_currentHeader->m_setup.cFilename);
            strtok(g_newGameFileName,
                   ".");
            lastDiff = m_currentHeader->m_setup.difficulty;
        } else if (loadMode) {
            strcpy(g_newGameFileName,
                   m_currentHeader->m_setup.cFilename);
            lastDiff = m_currentHeader->m_setup.difficulty;
            durationIndex = m_currentHeader->m_setup.turnDuration;
            if (durationSlider)
                durationSlider->SetState(durationIndex);
        } else {
            strcpy(g_mapFileName,
                   m_currentHeader->m_setup.cFilename);
        }
        UpdateGameVars();
        for (i = 0; i < kNumPlayers; ++i) {
            netPlayerHandler.m_humanPlayers[i].m_heroIndex = -1;
            netPlayerHandler.m_humanPlayers[i].m_townIndex = -1;
            netPlayerHandler.m_computerPlayers[i].m_heroIndex = -1;
            netPlayerHandler.m_computerPlayers[i].m_townIndex = -1;
        }
        SetHumanSlot();
        MakeHeroFilter();
        if (saveGameMode) {
            saveGameEdit->SetText(g_newGameFileName);
            saveGameEdit->Draw();
        }
        msg.id = MESSAGE_WIDGET;
        msg.codeY = 189;
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        switch (m_currentHeader->m_header.Size) {
        case MAP_DIMENSION_SMALL:
            msg.extra = 0;
            break;
        case MAP_DIMENSION_MEDIUM:
            msg.extra = 1;
            break;
        case MAP_DIMENSION_LARGE:
            msg.extra = 2;
            break;
        case MAP_DIMENSION_EXTRA_LARGE:
            msg.extra = 3;
            break;
        default:
            msg.extra = 4;
            break;
        }
        BroadcastMessage(msg);
        if (IsHost())
            UpdateAllyEnemyFlags(bUpdate);
        if (gbRemoteOn && !saveGameMode && IsHost()
                && !m_randomMapSelected) {
            CScrollMsg scrollMsg(currentMap, currentIndex);
            TransmitRemoteDataDPID(&scrollMsg, NET_BROADCAST_DPID, false, true);
        }
    }
    if (IsHost()) {
        widget* w = GetWidget(BEGIN_ID);
        if (w) {
            if (!loadMode && !saveGameMode
                    && gpGame->sMapHeader.iVersion
                           != MAP_FORMAT_SHADOW_OF_DEATH
                    && gpGame->sMapHeader.iVersion
                           != MAP_FORMAT_RESTORATION_OF_ERATHIA
                    && gpGame->sMapHeader.iVersion
                           != MAP_FORMAT_ARMAGEDDONS_BLADE)
                w->enable(false);
            else if (loadMode && m_fileHeaders.size() == 0)
                w->enable(false);
            else
                w->enable(true);
            w->Draw();
        }
    }
    if (loadMode || saveGameMode) {
        SetDifficultyHiLite();
    }
    if (bUpdate) {
        if (mapChanged) {
            DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        } else {
            widget* temp = GetWidget(SCENARIO_BACKGROUND_ID);
            if (temp->status & widget::WIDGET_ACTIVE) {
                temp->Draw();
                GetWidget(NEW_LOAD_SAVE_TEXT_ID)->Draw();
                DrawWindow(false, 137, 141);
                DrawWindow(false, 190, 195);
                DrawWindow(false, fileSlider->id, fileSlider->id);
            }
            if (saveGameMode) {
                GetWidget(SAVE_GAME_STRIP)->Draw();
                saveGameEdit->Draw();
            }
        }
        this->Update();
    }
    if (loadMode) {
        for (i = 0; i < kNumPlayers; ++i) {
            CNetPlayerHandlerPlayer* player =
                netPlayerHandler.GetPlayerInPos(i);
            if (!player)
                player = netPlayerHandler.GetCompPlayerInPos(i);
            player->m_handicap = gpGame->sSetup.handicap[i];
            widget* w = GetWidget(207 + i);
            if (w) {
                int saveStatus = w->status;
                w->status |= widget::WIDGET_ACTIVE;
                w->send_message(widget::WIDGET_SET_TEXT,
                                int(HandiText[player->m_handicap]));
                w->status = saveStatus;
            }
        }
    }
    if (gbRemoteOn && IsHost() && mapChanged) {
        SendPlayerPositions(0);
    }
}

std::vector<GameSelectionHeadersStruct>* TSingleSelectionWindow::getSourceHeaders()
{
    return m_randomMapMode ? &m_randomMapHeaders : &m_fileHeaders;
}

void TSingleSelectionWindow::SetFilter(int size)
{
    std::vector<GameSelectionHeadersStruct>* src = getSourceHeaders();
    filterSize = size;
    currentIndex = 0;
    currentMap = 0;
    std::vector<GameSelectionHeadersStruct>& dst = SelectionHeaders;
    dst.clear();
    for (unsigned int i = 0; i < src->size(); ++i) {
        if (filterSize == 0 || filterSize == (*src)[i].m_header.Size) {
            dst.push_back((*src)[i]);
        }
    }
    if (SelectionHeaders.size() != 0) {
        m_currentHeader = SelectionHeaders.begin();
        UpdateGameVars();
    }
    message msg;
    msg.qualifier = 0;
    msg.mouseX = 0;
    msg.mouseY = 0;
    msg.window = NULL;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = 189;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    switch (filterSize) {
    case MAP_DIMENSION_SMALL:
        msg.extra = 0;
        break;
    case MAP_DIMENSION_MEDIUM:
        msg.extra = 1;
        break;
    case MAP_DIMENSION_LARGE:
        msg.extra = 2;
        break;
    case MAP_DIMENSION_EXTRA_LARGE:
        msg.extra = 3;
        break;
    default:
        msg.extra = 4;
        break;
    }
    BroadcastMessage(msg);
    fileSlider->SetResolution(SelectionHeaders.size() - g_scenarioListVisibleRows + 1);
    SetCurrentMap(SelectionHeaders.size() > 0 ? 0 : -1, false);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
    if (gbRemoteOn != 0 && IsHost()) {
        CSetFilterMsg msg(size);
        TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
    }
}

void TSingleSelectionWindow::SetDifficultyHiLite()
{
    message msg;
    msg.qualifier = 0;
    msg.mouseX = 0;
    msg.mouseY = 0;
    msg.window = NULL;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_HIGHLIGHTED;
    for (int i = EASY_ID; i <= IMPOSSIBLE_ID; ++i) {
        msg.codeY = i;
        GetWidget(i)->Main(msg);
    }
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.codeY = EASY_ID + gpGame->sSetup.difficulty;
    BroadcastMessage(msg);
}

// Generates a map after resolving any random filter rungs. Every "random"
// rung (-1) is rolled here first, clamped against the seat count, and the
// resolved values plus the eight seats' town picks go into the request
// record. The mouse thread runs for the duration and the modal progress bar
// advances one step; the generator's result code selects one of three
// general-text failure dialogs.

bool TSingleSelectionWindow::generateRandomMap(const char* name)
{
    int humanPlayerCount = m_randomMapOptions.m_humanPlayerCount;
    int humanTeamCount = m_randomMapOptions.m_humanTeamCount;
    int computerPlayerCount = m_randomMapOptions.m_computerPlayerCount;
    int computerTeamCount = m_randomMapOptions.m_computerTeamCount;
    int result;

    if (humanPlayerCount == -1) {
        int seated = 0;
        for (int j = 0; j < kNumPlayers; ++j) {
            CNetPlayerHandlerPlayer* p = netPlayerHandler.GetPlayerInPos(j);
            if (p && p->IsHuman())
                ++seated;
        }
        humanPlayerCount = seated + rand() % (9 - seated);
    }

    if (humanTeamCount == -1)
        humanTeamCount = rand() % humanPlayerCount + 1;
    if (humanTeamCount == 0)
        humanTeamCount = humanPlayerCount;
    if (humanTeamCount > humanPlayerCount)
        humanTeamCount = humanPlayerCount;

    if (humanPlayerCount == kNumPlayers) {
        computerPlayerCount = 0;
        computerTeamCount = 0;
    } else {
        if (computerPlayerCount == -1)
            computerPlayerCount = rand() % (9 - humanPlayerCount);
        if (computerPlayerCount + humanPlayerCount > kNumPlayers)
            computerPlayerCount = 8 - humanPlayerCount;
        if (computerPlayerCount == 0)
            computerTeamCount = 0;
        if (computerTeamCount == -1)
            computerTeamCount = rand() % computerPlayerCount + 1;
        if (computerTeamCount == 0)
            computerTeamCount = computerPlayerCount;
        // Retail bug: clamps the computer teams to the human count, not
        // to computerPlayerCount as the human block above does.
        if (computerTeamCount > computerPlayerCount)
            computerTeamCount = humanPlayerCount;
    }

    int waterContent = m_randomMapOptions.m_waterContent;
    int monsterStrength = m_randomMapOptions.m_monsterStrength - 1;
    if (monsterStrength == -2)
        monsterStrength = rand() % 3 - 1;

    ERmgMapVersion mapVersion;
    if (m_commonGameContext == GAME_CONTEXT_SOD
            || m_commonGameContext == GAME_CONTEXT_COMPLETE)
        mapVersion = RMG_MAP_SHADOW_OF_DEATH;
    else
        mapVersion = m_commonGameContext == GAME_CONTEXT_AB
            ? RMG_MAP_ARMAGEDDONS_BLADE
            : RMG_MAP_RESTORATION_OF_ERATHIA;

    gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
    StartMouseThread();

    {
        TRandomMapRequest request(m_randomMapOptions.m_mapSize, m_randomMapOptions.m_mapSize,
                                  m_randomMapOptions.m_mapLevels);
        type_map_creation_bar progress(1);

        request.m_humanPlayerCount = humanPlayerCount;
        request.m_humanTeamCount = humanTeamCount;
        request.m_computerPlayerCount = computerPlayerCount;
        request.m_computerTeamCount = computerTeamCount;
        request.m_waterContent = static_cast<ERmgWaterContent>(waterContent);
        request.m_monsterStrength = monsterStrength;
        request.m_mapVersion = mapVersion;

        for (int i = 0; i < kNumPlayers; ++i) {
            TTownType& townChoice = request.m_townChoices[i];
            CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
            if (!player)
                player = netPlayerHandler.GetCompPlayerInPos(i);
            if (player->IsHuman())
                request.m_isHumanSeat[i] = 1;
            int townIndex = player->m_townIndex;
            townChoice = static_cast<TTownType>(townIndex);
        }

        std::string path("random_maps\\");
        path += name;

        result = request.generate(path.c_str(), &progress);
        progress.advance(1);
    }

    StopMouseThread();
    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);

    switch (result) {
    case RANDOM_MAP_OK:
        return true;
    case RANDOM_MAP_OPEN_FAILED:
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_RANDOM_MAP_FILE_CREATE_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case RANDOM_MAP_WRITE_FAILED:
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_RANDOM_MAP_FILE_WRITE_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case RANDOM_MAP_GENERATION_FAILED:
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_RANDOM_MAP_GENERATION_FAILED),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    }
    return false;
}

bool TSingleSelectionWindow::OnClickMsg(CNetMsg* pNetMsg)
{
    CClickMsg* pMsg = static_cast<CClickMsg*>(pNetMsg);
    message msg;
    bool bExitFlag;
    msg.codeY = pMsg->m_widgetId;
    OnWidgetDeselect(&msg, &bExitFlag, true);
    return true;
}

void TSingleSelectionWindow::refreshRandomMapOptionWidgets()
{
    updateRandomMapOptionWidgets();
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    this->Update();
}

TTownType pick_prev_alignment(int legal_alignments, TTownType type)
{
    do {
        type = static_cast<TTownType>(type - 1);
        if (type < -1)
            type = TOWN_CONFLUX;
        else if (type == eTownNeutral)
            break;
    } while (!(legal_alignments & (1 << type)));
    return type;
}

TTownType pick_next_alignment(int legal_alignments, TTownType type)
{
    do {
        type = static_cast<TTownType>(type + 1);
        if (type >= TOWN_CONFLUX + 1)
            type = static_cast<TTownType>(-1);
    } while (type != eTownNeutral && !(legal_alignments & (1 << type)));
    return type;
}

void TSingleSelectionWindow::toggleGeneratedMapList()
{
    SetupScenarioOptions(true);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    this->Update();
}

// The first switch also broadcasts the computer-row label (306).
int TSingleSelectionWindow::OnWidgetDeselect(message* msg,
                                              bool* bExitFlag,
                                              bool remoteClick)
{
    if (gbRemoteOn && !saveGameMode && IsHost()) {
        switch (msg->codeY) {
        case EASY_ID:
        case NORMAL_ID:
        case HARD_ID:
        case EXPERT_ID:
        case IMPOSSIBLE_ID:
        case SCENARIO_OPTIONS_ID:
        case ADVANCED_OPTIONS_ID:
        case SSW_RANDOM_MAP_OPTIONS:
        case HANDICAP1_ID:
        case HANDICAP2_ID:
        case HANDICAP3_ID:
        case HANDICAP4_ID:
        case HANDICAP5_ID:
        case HANDICAP6_ID:
        case HANDICAP7_ID:
        case HANDICAP8_ID:
        case SSW_RANDOM_MAP_HUMANS_FIRST:
        case SSW_RANDOM_MAP_HUMANS_FIRST + 1:
        case SSW_RANDOM_MAP_HUMANS_FIRST + 2:
        case SSW_RANDOM_MAP_HUMANS_FIRST + 3:
        case SSW_RANDOM_MAP_HUMANS_FIRST + 4:
        case SSW_RANDOM_MAP_HUMANS_FIRST + 5:
        case SSW_RANDOM_MAP_HUMANS_FIRST + 6:
        case SSW_RANDOM_MAP_HUMANS_LAST:
        case SSW_RANDOM_MAP_HUMANS_ANY:
        case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST:
        case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 1:
        case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 2:
        case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 3:
        case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 4:
        case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 5:
        case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 6:
        case SSW_RANDOM_MAP_HUMAN_TEAMS_LAST:
        case SSW_RANDOM_MAP_HUMAN_TEAMS_ANY:
        // Both native dispatchers also broadcast the computer-row label (306).
        case SSW_RANDOM_MAP_COMPUTERS_LABEL:
        case SSW_RANDOM_MAP_COMPUTERS_FIRST:
        case SSW_RANDOM_MAP_COMPUTERS_FIRST + 1:
        case SSW_RANDOM_MAP_COMPUTERS_FIRST + 2:
        case SSW_RANDOM_MAP_COMPUTERS_FIRST + 3:
        case SSW_RANDOM_MAP_COMPUTERS_FIRST + 4:
        case SSW_RANDOM_MAP_COMPUTERS_FIRST + 5:
        case SSW_RANDOM_MAP_COMPUTERS_FIRST + 6:
        case SSW_RANDOM_MAP_COMPUTERS_LAST:
        case SSW_RANDOM_MAP_COMPUTERS_ANY:
        case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST:
        case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 1:
        case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 2:
        case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 3:
        case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 4:
        case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 5:
        case SSW_RANDOM_MAP_COMPUTER_TEAMS_LAST:
        case SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY:
        case SSW_RANDOM_MAP_WATER_FIRST:
        case SSW_RANDOM_MAP_WATER_FIRST + 1:
        case SSW_RANDOM_MAP_WATER_FIRST + 2:
        case SSW_RANDOM_MAP_WATER_LAST:
        case SSW_RANDOM_MAP_MONSTERS_FIRST:
        case SSW_RANDOM_MAP_MONSTERS_FIRST + 1:
        case SSW_RANDOM_MAP_MONSTERS_LAST:
        case SSW_RANDOM_MAP_MONSTERS_ANY:
        case SSW_SHOW_RANDOM_MAPS: {
            CClickMsg netMsg(msg->codeY);
            TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
            break;
        }
        }
    }

    switch (msg->codeY) {
    case BACK_ID:
        msg->codeY = DIALOG_RETURN_CANCEL;
        *bExitFlag = true;
        if (IsMultiPlayer() && !saveGameMode)
            RemoteCleanup();
        if (saveGameMode)
            memset(saved_game_filename, 0, sizeof(saved_game_filename));
        break;

    case BEGIN_ID:
        if (saveGameMode) {
            *bExitFlag = SaveValid(saveGameEdit->GetText());
            if (*bExitFlag)
                gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
        } else {
            *bExitFlag = OnBeginGame();
        }
        break;

    // Both town arms read townIndex back from the player record for
    // UpdateTown.
    case TOWN_LEFT1_ID:
    case TOWN_LEFT2_ID:
    case TOWN_LEFT3_ID:
    case TOWN_LEFT4_ID:
    case TOWN_LEFT5_ID:
    case TOWN_LEFT6_ID:
    case TOWN_LEFT7_ID:
    case TOWN_LEFT8_ID: {
        int i = msg->codeY - TOWN_LEFT1_ID;
        CNetPlayerHandlerPlayer* pThisPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pThisPlayer)
            pThisPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pThisPlayer) {
            pThisPlayer->m_heroIndex = -1;
            TTownType townType = GetDisplayTown(i);
            unsigned short legal = static_cast<unsigned short>(
                gpGame->sMapHeader.PlayerSlotAttributes[i].legal_alignments);
            if (!m_commonGameContext)
                legal &= ~0x100;
            townType = pick_prev_alignment(legal, townType);
            pThisPlayer->m_townIndex = townType;
            CTownUpdateMsg netMsg(i, townType);
            TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
            UpdateTown(i,
                       static_cast<TTownType>(pThisPlayer->m_townIndex),
                       false);
        }
        break;
    }
    case TOWN_RITE1_ID:
    case TOWN_RITE2_ID:
    case TOWN_RITE3_ID:
    case TOWN_RITE4_ID:
    case TOWN_RITE5_ID:
    case TOWN_RITE6_ID:
    case TOWN_RITE7_ID:
    case TOWN_RITE8_ID: {
        int i = msg->codeY - TOWN_RITE1_ID;
        CNetPlayerHandlerPlayer* pThisPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pThisPlayer)
            pThisPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pThisPlayer) {
            pThisPlayer->m_heroIndex = -1;
            TTownType townType = GetDisplayTown(i);
            unsigned short legal = static_cast<unsigned short>(
                gpGame->sMapHeader.PlayerSlotAttributes[i].legal_alignments);
            if (!m_commonGameContext)
                legal &= ~0x100;
            townType = pick_next_alignment(legal, townType);
            pThisPlayer->m_townIndex = townType;
            CTownUpdateMsg netMsg(i, townType);
            TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
            UpdateTown(i,
                       static_cast<TTownType>(pThisPlayer->m_townIndex),
                       false);
        }
        break;
    }

    case HERO_LEFT1_ID:
    case HERO_LEFT2_ID:
    case HERO_LEFT3_ID:
    case HERO_LEFT4_ID:
    case HERO_LEFT5_ID:
    case HERO_LEFT6_ID:
    case HERO_LEFT7_ID:
    case HERO_LEFT8_ID: {
        if (!IsHost()) {
            CRequestHeroFaceMsg netMsg(-1);
            TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
        } else {
            int clickPos = msg->codeY - HERO_LEFT1_ID;
            CNetPlayerHandlerPlayer* pThisPlayer =
                netPlayerHandler.GetPlayerInPos(clickPos);
            if (pThisPlayer) {
                GetHeroFace(-1, pThisPlayer);
                CRequestHeroFaceReplyMsg netMsg(
                    pThisPlayer->m_playerPos, pThisPlayer->m_heroIndex);
                TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
                DrawHeroAdvancedOption(clickPos, true, -1);
            }
        }
        break;
    }
    case HERO_RITE1_ID:
    case HERO_RITE2_ID:
    case HERO_RITE3_ID:
    case HERO_RITE4_ID:
    case HERO_RITE5_ID:
    case HERO_RITE6_ID:
    case HERO_RITE7_ID:
    case HERO_RITE8_ID: {
        if (!IsHost()) {
            CRequestHeroFaceMsg netMsg(1);
            TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
        } else {
            int clickPos = msg->codeY - HERO_RITE1_ID;
            CNetPlayerHandlerPlayer* pThisPlayer =
                netPlayerHandler.GetPlayerInPos(clickPos);
            if (pThisPlayer) {
                GetHeroFace(1, pThisPlayer);
                CRequestHeroFaceReplyMsg netMsg(
                    pThisPlayer->m_playerPos, pThisPlayer->m_heroIndex);
                TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
                DrawHeroAdvancedOption(clickPos, true, -1);
            }
        }
        break;
    }

    case EASY_ID:
    case NORMAL_ID:
    case HARD_ID:
    case EXPERT_ID:
    case IMPOSSIBLE_ID:
        gpGame->sSetup.difficulty =
            static_cast<signed char>(msg->codeY - EASY_ID);
        lastDiff = gpGame->sSetup.difficulty;
        SetDifficultyHiLite();
        SendSetupInfo(0);
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        break;

    case SCENARIO_OPTIONS_ID:
        SetupScenarioOptions(false);
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        break;
    case ADVANCED_OPTIONS_ID:
        SetupAdvancedOptions();
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        break;
    case SSW_RANDOM_MAP_OPTIONS:
        toggleRandomMapOptions();
        updateRandomMapOptionWidgets();
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        break;

    case SSW_GENERATE_RANDOM_MAP: {
        if (generateRandomMap(getRandomMapName().c_str()))
            NormalDialog((*GameText)[GENERAL_TEXT_RANDOM_MAP_CREATED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        break;
    }

    case SSW_RANDOM_MAP_SIZE_SMALL:
        m_randomMapOptions.m_mapSize = MAP_DIMENSION_SMALL;
        refreshRandomMapOptionWidgets();
        break;
    case SSW_RANDOM_MAP_SIZE_MEDIUM:
        m_randomMapOptions.m_mapSize = MAP_DIMENSION_MEDIUM;
        refreshRandomMapOptionWidgets();
        break;
    case SSW_RANDOM_MAP_SIZE_LARGE:
        m_randomMapOptions.m_mapSize = MAP_DIMENSION_LARGE;
        refreshRandomMapOptionWidgets();
        break;
    case SSW_RANDOM_MAP_SIZE_XLARGE:
        m_randomMapOptions.m_mapSize = MAP_DIMENSION_EXTRA_LARGE;
        refreshRandomMapOptionWidgets();
        break;
    case SSW_RANDOM_MAP_UNDERGROUND:
        m_randomMapOptions.m_mapLevels = 3 - m_randomMapOptions.m_mapLevels;  // 1 <-> 2
        refreshRandomMapOptionWidgets();
        break;

    case SSW_RANDOM_MAP_HUMANS_FIRST:
    case SSW_RANDOM_MAP_HUMANS_FIRST + 1:
    case SSW_RANDOM_MAP_HUMANS_FIRST + 2:
    case SSW_RANDOM_MAP_HUMANS_FIRST + 3:
    case SSW_RANDOM_MAP_HUMANS_FIRST + 4:
    case SSW_RANDOM_MAP_HUMANS_FIRST + 5:
    case SSW_RANDOM_MAP_HUMANS_FIRST + 6:
    case SSW_RANDOM_MAP_HUMANS_LAST:
        m_randomMapOptions.m_humanPlayerCount = msg->codeY - SSW_RANDOM_MAP_HUMANS_FIRST + 1;
        refreshRandomMapOptionWidgets();
        rebuildRandomMapPlayerSetup();
        break;
    case SSW_RANDOM_MAP_HUMANS_ANY:
        m_randomMapOptions.m_humanPlayerCount = -1;
        refreshRandomMapOptionWidgets();
        rebuildRandomMapPlayerSetup();
        break;
    case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST:
    case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 1:
    case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 2:
    case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 3:
    case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 4:
    case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 5:
    case SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 6:
    case SSW_RANDOM_MAP_HUMAN_TEAMS_LAST:
        m_randomMapOptions.m_humanTeamCount = msg->codeY - SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST;
        refreshRandomMapOptionWidgets();
        rebuildRandomMapPlayerSetup();
        break;
    case SSW_RANDOM_MAP_HUMAN_TEAMS_ANY:
        m_randomMapOptions.m_humanTeamCount = -1;
        refreshRandomMapOptionWidgets();
        break;
    case SSW_RANDOM_MAP_COMPUTERS_FIRST:
    case SSW_RANDOM_MAP_COMPUTERS_FIRST + 1:
    case SSW_RANDOM_MAP_COMPUTERS_FIRST + 2:
    case SSW_RANDOM_MAP_COMPUTERS_FIRST + 3:
    case SSW_RANDOM_MAP_COMPUTERS_FIRST + 4:
    case SSW_RANDOM_MAP_COMPUTERS_FIRST + 5:
    case SSW_RANDOM_MAP_COMPUTERS_FIRST + 6:
    case SSW_RANDOM_MAP_COMPUTERS_LAST:
        m_randomMapOptions.m_computerPlayerCount = msg->codeY - SSW_RANDOM_MAP_COMPUTERS_FIRST;
        refreshRandomMapOptionWidgets();
        rebuildRandomMapPlayerSetup();
        break;
    case SSW_RANDOM_MAP_COMPUTERS_ANY:
        m_randomMapOptions.m_computerPlayerCount = -1;
        refreshRandomMapOptionWidgets();
        rebuildRandomMapPlayerSetup();
        break;
    case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST:
    case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 1:
    case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 2:
    case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 3:
    case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 4:
    case SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 5:
    case SSW_RANDOM_MAP_COMPUTER_TEAMS_LAST:
        m_randomMapOptions.m_computerTeamCount = msg->codeY - SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST;
        refreshRandomMapOptionWidgets();
        break;
    case SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY:
        m_randomMapOptions.m_computerTeamCount = -1;
        refreshRandomMapOptionWidgets();
        break;
    case SSW_RANDOM_MAP_WATER_FIRST:
    case SSW_RANDOM_MAP_WATER_FIRST + 1:
    case SSW_RANDOM_MAP_WATER_FIRST + 2:
    case SSW_RANDOM_MAP_WATER_LAST:
        m_randomMapOptions.m_waterContent = msg->codeY - SSW_RANDOM_MAP_WATER_FIRST;
        refreshRandomMapOptionWidgets();
        break;
    case SSW_RANDOM_MAP_MONSTERS_FIRST:
    case SSW_RANDOM_MAP_MONSTERS_FIRST + 1:
    case SSW_RANDOM_MAP_MONSTERS_LAST:
        m_randomMapOptions.m_monsterStrength = msg->codeY - SSW_RANDOM_MAP_MONSTERS_FIRST;
        refreshRandomMapOptionWidgets();
        break;
    case SSW_RANDOM_MAP_MONSTERS_ANY:
        m_randomMapOptions.m_monsterStrength = -1;
        refreshRandomMapOptionWidgets();
        break;
    case SSW_SHOW_RANDOM_MAPS:
        toggleGeneratedMapList();
        break;

    case CHAT_DESC_ID:
        if (gbRemoteOn && !receivingMaps) {
            if (chatShowing)
                TurnChatOff(true);
            else
                TurnChatOn(true);
        }
        break;

    case HANDICAP1_ID:
    case HANDICAP2_ID:
    case HANDICAP3_ID:
    case HANDICAP4_ID:
    case HANDICAP5_ID:
    case HANDICAP6_ID:
    case HANDICAP7_ID:
    case HANDICAP8_ID: {
        if (!gbRemoteOn || IsHost() || remoteClick) {
            int pos = msg->codeY - HANDICAP1_ID;
            CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(pos);
            if (!player)
                player = netPlayerHandler.GetCompPlayerInPos(pos);
            if (player) {
                player->m_handicap =
                    static_cast<signed char>((player->m_handicap + 1) % 3);
                widget* w = GetWidget(msg->codeY);
                if (w) {
                    int saveStatus = w->status;
                    w->status |= widget::WIDGET_ACTIVE;
                    w->send_message(widget::WIDGET_SET_TEXT,
                                    int(HandiText[player->m_handicap]));
                    w->status = saveStatus;
                }
                DrawHeroAdvancedOption(pos, true, -1);
            }
        }
        break;
    }

    case HERO_SETTING_1_ID:
    case HERO_SETTING_2_ID:
    case HERO_SETTING_3_ID:
    case HERO_SETTING_4_ID:
    case HERO_SETTING_5_ID:
    case HERO_SETTING_6_ID:
    case HERO_SETTING_7_ID:
    case HERO_SETTING_8_ID:
        OnNameClick(msg->codeY - HERO_SETTING_1_ID);
        break;

    case HERO_POSITION_1_ID:
    case HERO_POSITION_2_ID:
    case HERO_POSITION_3_ID:
    case HERO_POSITION_4_ID:
    case HERO_POSITION_5_ID:
    case HERO_POSITION_6_ID:
    case HERO_POSITION_7_ID:
    case HERO_POSITION_8_ID:
        OnPlayerPosClick(msg->codeY - HERO_POSITION_1_ID);
        this->Update();
        break;

    case SORT_ALPHA_ID:
        OnSortMaps(SORT_MAPS_BY_NAME);
        break;
    case SORT_NUMBER_ID:
        OnSortMaps(SORT_MAPS_BY_PLAYERS);
        break;
    case SSW_SORT_VERSION:
        OnSortMaps(SORT_MAPS_BY_VERSION);
        break;
    case SORT_SIZE_ID:
        OnSortMaps(SORT_MAPS_BY_SIZE);
        break;
    case SORT_VICTORY_ID:
        OnSortMaps(SORT_MAPS_BY_VICTORY);
        break;
    case SORT_LOSS_ID:
        OnSortMaps(SORT_MAPS_BY_LOSS);
        break;

    case SCENARIO_NAME_1_ID:
    case SCENARIO_NAME_2_ID:
    case SCENARIO_NAME_3_ID:
    case SCENARIO_NAME_4_ID:
    case SCENARIO_NAME_5_ID:
    case SCENARIO_NAME_6_ID:
    case SCENARIO_NAME_7_ID:
    case SCENARIO_NAME_8_ID:
    case SCENARIO_NAME_9_ID:
    case SCENARIO_NAME_10_ID:
    case SCENARIO_NAME_11_ID:
    case SCENARIO_NAME_12_ID:
    case SCENARIO_NAME_13_ID:
    case SCENARIO_NAME_14_ID:
    case SCENARIO_NAME_15_ID:
    case SCENARIO_NAME_16_ID:
    case SCENARIO_NAME_17_ID:
    case SCENARIO_NAME_18_ID: {
        unsigned int map = msg->codeY - SCENARIO_NAME_1_ID + currentIndex;
        if (saveGameMode) {
            textIndex = msg->codeY - SCENARIO_NAME_1_ID;
            SetCurrentMap(textIndex + currentIndex, true);
        } else if (map < SelectionHeaders.size()) {
            unsigned long lastClick = clickTime;
            if (GameTime::ElapsedSince(lastClick) < 400) {
                *bExitFlag = OnBeginGame();
            } else {
                clickTime = GameTime::Get();
                if (SelectionHeaders.size() > map
                        && (!gbRemoteOn || IsHost()))
                    SetCurrentMap(map, true);
            }
        }
        break;
    }

    case RES_LEFT1_ID:
    case RES_LEFT2_ID:
    case RES_LEFT3_ID:
    case RES_LEFT4_ID:
    case RES_LEFT5_ID:
    case RES_LEFT6_ID:
    case RES_LEFT7_ID:
    case RES_LEFT8_ID: {
        int i = msg->codeY - RES_LEFT1_ID;
        CNetPlayerHandlerPlayer* pThisPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pThisPlayer)
            pThisPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pThisPlayer) {
            bool noHero = false;
            if (pThisPlayer->m_heroIndex == -1 && !HasRandomHero(i)
                    && !HasNonRandomHero(i))
                noHero = true;
            --pThisPlayer->m_startBonusIndex;
            if (pThisPlayer->m_startBonusIndex < 0
                    || (pThisPlayer->m_startBonusIndex == 0 && noHero))
                pThisPlayer->m_startBonusIndex = NEW_MAP_BONUS_RANDOM;
            if (GetDisplayTown(i) == eTownNeutral
                    && pThisPlayer->m_startBonusIndex == NEW_MAP_BONUS_RESOURCE)
                pThisPlayer->m_startBonusIndex = NEW_MAP_BONUS_GOLD;
            if (gbRemoteOn) {
                CSetAGRMsg msg(i, pThisPlayer->m_startBonusIndex);
                TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
            }
            DrawHeroAdvancedOption(i, true, -1);
        }
        break;
    }
    case RES_RITE1_ID:
    case RES_RITE2_ID:
    case RES_RITE3_ID:
    case RES_RITE4_ID:
    case RES_RITE5_ID:
    case RES_RITE6_ID:
    case RES_RITE7_ID:
    case RES_RITE8_ID: {
        int i = msg->codeY - RES_RITE1_ID;
        CNetPlayerHandlerPlayer* pThisPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pThisPlayer)
            pThisPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pThisPlayer) {
            bool noHero = false;
            if (pThisPlayer->m_heroIndex == -1 && !HasRandomHero(i)
                    && !HasNonRandomHero(i))
                noHero = true;
            pThisPlayer->m_startBonusIndex =
                (pThisPlayer->m_startBonusIndex + 1) % 4;
            if (pThisPlayer->m_startBonusIndex == 0 && noHero)
                pThisPlayer->m_startBonusIndex = NEW_MAP_BONUS_GOLD;
            if (GetDisplayTown(i) == eTownNeutral
                    && pThisPlayer->m_startBonusIndex == NEW_MAP_BONUS_RESOURCE)
                pThisPlayer->m_startBonusIndex = NEW_MAP_BONUS_RANDOM;
            if (gbRemoteOn) {
                CSetAGRMsg msg(i, pThisPlayer->m_startBonusIndex);
                TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
            }
            DrawHeroAdvancedOption(i, true, -1);
        }
        break;
    }

    case SMALL_FILTER_ID:
        SetFilter(MAP_DIMENSION_SMALL);
        break;
    case MEDIUM_FILTER_ID:
        SetFilter(MAP_DIMENSION_MEDIUM);
        break;
    case LARGE_FILTER_ID:
        SetFilter(MAP_DIMENSION_LARGE);
        break;
    case EXTRALARGE_FILTER_ID:
        SetFilter(MAP_DIMENSION_EXTRA_LARGE);
        break;
    case ALL_FILTER_ID:
        SetFilter(0);
        break;
    }
    return 0;
}

// It enumerates random_maps/*.h3m and returns the generated filename - i.e.
// the free slot if there is one, otherwise the oldest.
std::string getRandomMapName()
{
    char names[15][30];
    int times[15];
    _finddata_t fileinfo;
    int i;

    chdir("random_maps");
    long findHandle = _findfirst("*.h3m",
                            &fileinfo);
    if (findHandle == -1) {
        chdir("..");
        return "random_map_1.h3m";
    }

    char* name = names[0];
    i = 0;
    memset(times, 0, sizeof(times));
    for (; i < 15; ++i, name += 30)
        sprintf(name,
                "random_map_%i.h3m",
                i + 1);

    do {
        for (int j = 0; j < 15; ++j) {
            if (strcmpi(names[j], fileinfo.name) == 0) {
                times[j] = fileinfo.time_write;
                break;
            }
        }
    } while (_findnext(findHandle, &fileinfo) == 0);

    chdir("..");
    _findclose(findHandle);

    int oldest = times[0];
    int which = 0;
    for (int k = 1; k < 15; ++k) {
        if (times[k] < oldest) {
            which = k;
            oldest = times[k];
        }
    }
    return names[which];
}

// On the way out of a network lobby: detach the net-message handler, clear
// the chat pane, and dump the final seat map into the network log. The tail
// rewrites the message into the shared end-dialog command exactly as the
// tradpost handlers do.
int TSingleSelectionWindow::ExitDialog(message& msg)
{
    if (!loadMode && !saveGameMode) {
        if (gbRemoteOn)
            pDPlay->SetNetMsgHandler(NULL);
    }

    if (gbRemoteOn && !saveGameMode) {
        chatMan.ClearChat();
        logFile.Log("Starting multiplayer game!!! Or maybe exiting??");
        for (int i = 0; i < kNumPlayers; ++i) {
            CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
            if (player)
                logFile.Log("Player[%d]=[%s],dpid=[%d]",
                            i, player->sName, player->dpid);
        }
        CNetPlayerHandlerPlayer* player = GetThisPlayer();
        if (player)
            logFile.Log("THis player is at [%d]",
                        player->m_playerPos);
        else
            logFile.Log("This player was not found");
    }

    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = msg.codeY;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    return 2;
}

// The lobby pump: poll the sound engine, pop the one-shot multiplayer
// notice, run the base handler (the CAdvPopup one in save mode, the
// CHeroWindowEx one otherwise), tick the header-transfer jobs, drain the
// network queue, then dispatch the local message - the key arms page the
// file list, the 0x200 arm forwards widget deselects, and the mouse arm
// tracks the hero-face hover highlight through lastIMHoverID.
int TSingleSelectionWindow::WindowHandler(message& msg)
{
    static int lastIMHoverID = -1;

    bool bExitFlag = false;
    PollSound();

    if (loadMode && notifyNoSaved) {
        notifyNoSaved = 0;
        NormalDialog(GameText->GetText(GENERAL_TEXT_NO_SAVED_GAMES),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        GetWidget(BEGIN_ID)->enable(false);
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
    }

    if (saveGameMode) {
        int ret = CAdvPopup::WindowHandler(msg);
        if (ret)
            return ret;
    } else {
        int ret = CHeroWindowEx::WindowHandler(msg);
        if (ret)
            return ret;

        if (pNewPlayerUpdateMan)
            pNewPlayerUpdateMan->Tick();

        CNetMsg* pNetMsg = GetRemoteData(true, NULL);
        bool cancel = false;
        if (pNetMsg) {
            bExitFlag = HandleNetMsg(pNetMsg, cancel);
            if (bExitFlag && cancel)
                msg.codeY = DIALOG_RETURN_CANCEL;
        }
    }

    if (!bExitFlag && msg.id != MESSAGE_NONE) {
        if (msg.id == MESSAGE_KEY_DOWN) {
            switch (msg.codeX) {
            case KEYCODE_KP_DECIMAL:
                OnDeleteFile();
                break;
            case KEYCODE_KP_8:
                if (inScenarioOptions && currentMap != 0 && !saveGameMode) {
                    int newMap = currentMap - 1;
                    if (newMap < currentIndex) {
                        currentIndex = newMap;
                        fileSlider->SetState(newMap);
                    }
                    DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                               heroWindow::MAX_WIDGET_ID);
                    SetCurrentMap(newMap, true);
                }
                break;
            case KEYCODE_KP_2:
                if (inScenarioOptions
                        && currentMap < SelectionHeaders.size() - 1
                        && !saveGameMode) {
                    int newMap = currentMap + 1;
                    if (newMap > currentIndex + g_scenarioListVisibleRows - 1) {
                        ++currentIndex;
                        if (currentIndex
                                > SelectionHeaders.size() - g_scenarioListVisibleRows)
                            currentIndex =
                                SelectionHeaders.size() - g_scenarioListVisibleRows;
                        fileSlider->SetState(currentIndex);
                    }
                    DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                               heroWindow::MAX_WIDGET_ID);
                    SetCurrentMap(newMap, true);
                }
                break;
            case KEYCODE_KP_9:
                if (inScenarioOptions) {
                    int offset = currentMap - currentIndex;
                    int newTop = currentIndex - g_scenarioListVisibleRows + 1;
                    if (newTop < 0)
                        newTop = 0;
                    currentIndex = newTop;
                    fileSlider->SetState(newTop);
                    DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                               heroWindow::MAX_WIDGET_ID);
                    SetCurrentMap(currentIndex + offset, true);
                }
                break;
            case KEYCODE_KP_3:
                if (inScenarioOptions) {
                    int offset = currentMap - currentIndex;
                    int newTop = currentIndex + g_scenarioListVisibleRows - 1;
                    if (SelectionHeaders.size() > static_cast<unsigned int>(g_scenarioListVisibleRows)) {
                        if (newTop > SelectionHeaders.size() - g_scenarioListVisibleRows)
                            newTop = SelectionHeaders.size() - g_scenarioListVisibleRows;
                        currentIndex = newTop;
                        fileSlider->SetState(newTop);
                        DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                                   heroWindow::MAX_WIDGET_ID);
                        SetCurrentMap(currentIndex + offset, true);
                    }
                }
                break;
            case KEYCODE_ENTER:
                if (saveGameMode)
                    bExitFlag = SaveValid(saveGameEdit->GetText());
                break;
            }
        } else if (msg.id == MESSAGE_WIDGET) {
            if (msg.codeX == widget::WIDGET_DESELECT)
                OnWidgetDeselect(&msg, &bExitFlag, false);
        } else if (msg.id == MESSAGE_MOUSE_MOVE) {
            static int lastIMHoverID = -1;
            int iHoverID = findWidget(msg.mouseX, msg.mouseY);
            if (iHoverID != lastIMHoverID) {
                if (iHoverID >= HERO_POSITION_1_ID && iHoverID <= HERO_POSITION_8_ID) {
                    if (lastIMHoverID != -1) {
                        widget* previous = GetWidget(lastIMHoverID);
                        previous->send_message(
                            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_HIGHLIGHTED);
                        DrawHeroAdvancedOption(
                            lastIMHoverID - HERO_POSITION_1_ID, true, -1);
                    }
                    if (IsHost()) {
                        widget* hovered = GetWidget(iHoverID);
                        hovered->send_message(
                            widget::WIDGET_SET_STATUS, widget::WIDGET_HIGHLIGHTED);
                        DrawHeroAdvancedOption(iHoverID - HERO_POSITION_1_ID, true, -1);
                    }
                    lastIMHoverID = iHoverID;
                } else if (lastIMHoverID != -1) {
                    widget* previous = GetWidget(lastIMHoverID);
                    previous->send_message(
                        widget::WIDGET_CLEAR_STATUS, widget::WIDGET_HIGHLIGHTED);
                    DrawHeroAdvancedOption(lastIMHoverID - HERO_POSITION_1_ID, true, -1);
                    lastIMHoverID = -1;
                }
            }
        }
    }

    if (bExitFlag)
        return ExitDialog(msg);
    msg.id = 0;
    return 1;
}

inline int TSingleSelectionWindow::GetThisPlayerGamePos()
{
    return netPlayerHandler.GetGamePos(gsThisNetPlayerInfo.dpid);
}

void TSingleSelectionWindow::UpdatePlayerPositions(bool updateCurPlayer)
{
    giNumHumanPlayers = 0;
    int i;
    for (i = 0; i < kNumPlayers; ++i) {
        gpGame->player[i].isLocal = false;
        gpGame->player[i].isHuman = false;
    }

    if (IsMultiPlayer()) {
        for (int i = 0; i < kNumPlayers; ++i) {
            CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayerInPos(i);
            if (!pPlayer)
                pPlayer = netPlayerHandler.GetCompPlayerInPos(i);
            if (pPlayer && pPlayer->IsHuman()) {
                gpGame->player[i].AssignNetInfo(pPlayer);
                if (iMPNetProtocol == MP_HOTSEAT) {
                    gpGame->player[i].isLocal = true;
                    gpGame->player[i].isHuman = true;
                }
                ++giNumHumanPlayers;
            } else {
                gpGame->player[i].ClearNetInfo();
            }
        }
        if (iMPNetProtocol != MP_HOTSEAT) {
            giThisGamePos = GetThisPlayerGamePos();
            if (giThisGamePos != -1) {
                gpGame->player[giThisGamePos].isLocal = true;
                gpGame->player[giThisGamePos].isHuman = true;
            }
            if (IsHost() && updateCurPlayer)
                giCurPlayer = giThisGamePos;
        }
    } else {
        giNumHumanPlayers = 0;
        CNetPlayerHandlerPlayer* pPlayer = GetThisPlayer();
        if (pPlayer) {
            giThisGamePos = pPlayer->m_playerPos;
            gpGame->player[giThisGamePos].isHuman = true;
            gpGame->player[giThisGamePos].isLocal = true;
            giNumHumanPlayers = 1;
        }
    }

    for (i = 0; i < kNumPlayers; ++i) {
        strcpy(gpGame->player[i].cName, GameText->GetText(GENERAL_TEXT_DEFAULT_PLAYER_NAME));
        CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (pPlayer)
            strcpy(gpGame->player[i].cName, pPlayer->sName);
        if (!pPlayer)
            pPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pPlayer) {
            ArtifactGoldResource[i] = pPlayer->m_startBonusIndex;
            if (!loadMode) {
                gpGame->sSetup.startingBonus[i] =
                    static_cast<signed char>(pPlayer->m_startBonusIndex);
                gpGame->sSetup.startingHero[i] = -1;
                if (pPlayer->m_townIndex != -1)
                    gpGame->sSetup.alignment[i] = TTownType(pPlayer->m_townIndex);
                else if (pPlayer->IsHuman())
                    gpGame->sSetup.alignment[i] =
                        m_currentHeader->m_setup.alignment[i];
                else if (gpGame->sSetup.playerPos[i] >= 0)
                    gpGame->sSetup.alignment[i] = pick_alignment(
                        gpGame->sMapHeader.PlayerSlotAttributes[i]
                            .legal_alignments, false);
            }
            if (!loadMode)
                gpGame->sSetup.handicap[i] = pPlayer->m_handicap;
        }
    }

    if (updateCurPlayer)
        gpGame->SetupFirstPlayer();

    if (iMPNetProtocol == MP_HOTSEAT) {
        giCurWatchPlayer = giCurPlayer;
        giCurWatchPlayerBit = 1 << giCurPlayer;
    } else {
        giCurWatchPlayer = giThisGamePos;
        giCurWatchPlayerBit = 1 << giThisGamePos;
    }
    bShowIt = gpGame->IsLocalHuman(giCurPlayer);
}

bool TSingleSelectionWindow::HandleNetMsg(CNetMsg* pNetMsg, bool& cancel)
{
    if (!receivedMaps) {
        switch (pNetMsg->m_subType) {
        case RS_GAME_TRANSMIT_INIT:
        case RS_CHAT_MSG:
        case RS_PLAYER_DROPPED:
        case RS_SET_AS_HOST:
        case RS_GAME_HEADER_INFO:
        case RS_GAME_HEADER_INFO_INIT:
        case RS_GAME_HEADER_INFO_END:
        case RS_MAP_FILE_NAME:
        case RS_UPDATE_PLAYER_POS:
        case RS_REQ_HEADER_CONFIRM:
        case RS_LAUNCHING_GAME:
        case RS_BAD_VERSION:
        case RS_SETUP_PING:
        case RS_SETUP_PING_RESPONSE:
        case RS_SESSION_LOST:
        case RS_GAME_TRANSMIT_PENDING:
        case RS_GAME_HEADER_INFO_INIT_EX:
        case RS_HEADERS_REQUEST:
            break;
        default:
            DestroyMsg(pNetMsg);
            return false;
        }
    }

    switch (pNetMsg->m_subType) {
    case RS_UPDATE_PLAYER_POS:
        OnUpdatePlayerPosMsg(pNetMsg);
        break;
    case RS_NEW_SETUP_INFO:
        OnNewSetupInfoMsg(pNetMsg);
        break;
    case RS_NEW_PLAYER:
        OnNewPlayerMsg(pNetMsg);
        break;
    case RS_HEADERS_REQUEST:
        if (IsHost())
            pNewPlayerUpdateMan->requestMapHeaders(pNetMsg->m_dpidFrom);
        break;
    case RS_GAME_TRANSMIT_INIT: {
        receivedMaps = true;
        if (GetThisPlayer() && GetThisPlayer()->m_playerPos == -1) {
            DestroyMsg(pNetMsg);
            RemoteCleanup();
            cancel = true;
            NormalDialog(
                GameText->GetText(GENERAL_TEXT_HOST_LAUNCHED_WITHOUT_PLAYER),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return true;
        }
        if (OnGameTransmitInitMsg(pNetMsg)) {
            DestroyMsg(pNetMsg);
            return true;
        }
    }
        // fall through: a failed transfer is a lost session
    case RS_SESSION_LOST:
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_REMOTE_SESSION_DESTROYED),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        ShutDown(NULL);
        break;
    case RS_PLAYER_DROPPED:
        OnPlayerDroppedMsg(pNetMsg);
        break;
    case RS_SET_AS_HOST:
        if (gbNoCDRom) {
            RemoteCleanup();
            NormalDialog(
                GameText->GetText(GENERAL_TEXT_HOST_LEFT_GAME_CD_REQUIRED),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            cancel = true;
            return true;
        }
        OnSetAsHostMsg(pNetMsg);
        break;
    case RS_NEW_MAP_HEADER_INFO:
        OnNewMapHeaderInfo(pNetMsg);
        break;
    case RS_GAME_HEADER_INFO:
        OnGameHeaderInfoMsg(pNetMsg);
        break;
    case RS_GAME_HEADER_INFO_END:
        OnGameHeaderInfoEndMsg(pNetMsg);
        break;
    case RS_SCROLL:
        OnScrollMsg(pNetMsg);
        break;
    case RS_GAME_HEADER_INFO_INIT:
        if (!OnGameHeaderInfoInitMsg(pNetMsg)) {
            cancel = true;
            DestroyMsg(pNetMsg);
            return true;
        }
        break;
    case RS_GAME_HEADER_INFO_INIT_EX:
        onGameHeaderInfoInitMsgEx(pNetMsg);
        break;
    case RS_SORT_MAPS: {
        CSortMapsMsg* pMsg = static_cast<CSortMapsMsg*>(pNetMsg);
        sortDirection = pMsg->m_direction != 0;
        SortMaps(pMsg->m_how, true, true);
        break;
    }
    case RS_SET_FILTER: {
        CSetFilterMsg* pMsg = static_cast<CSetFilterMsg*>(pNetMsg);
        SetFilter(pMsg->m_filterSize);
        break;
    }
    case RS_REQUEST_HERO_FACE:
        OnRequestHeroFaceMsg(pNetMsg, false);
        break;
    case RS_REQUEST_HERO_FACE_REPLY:
        OnRequestHeroFaceReplyMsg(pNetMsg, false);
        break;
    case RS_SETAGR:
        OnSetAGRMsg(pNetMsg, false);
        break;
    case RS_NEW_HOST:
        OnNewHostMsg(pNetMsg);
        break;
    case RS_CHAT_MSG: {
        CChatMsg* pMsg = static_cast<CChatMsg*>(pNetMsg);
        ReceiveChat(pMsg->m_dpidFrom, pMsg->m_sMsg, false);
        break;
    }
    case RS_MAP_FILE_NAME:
        OnMapFileNameMsg(pNetMsg);
        break;
    case RS_HEADER_CONFIRM:
        OnHeaderConfirmMsg(pNetMsg);
        break;
    case RS_REQ_HEADER_CONFIRM:
        OnReqHeaderConfirmMsg(pNetMsg);
        break;
    case RS_MAP_HEADER_REQUEST:
        OnMapHeaderRequestMsg(pNetMsg);
        break;
    case RS_CLICK:
        OnClickMsg(pNetMsg);
        break;
    case RS_TOWN_UPDATE:
        OnTownUpdateMsg(pNetMsg, false);
        break;
    case RS_GAME_TRANSMIT_PENDING: {
        CHostWaitDlg dlg;
        dlg.Wait(pNetMsg->m_dpidFrom, GameText->GetText(GENERAL_TEXT_RANDOM_MAP_GENERATING));
        HandleNetMsg(dlg.m_pNetMsg, cancel);
        break;
    }
    case RS_LAUNCHING_GAME: {
        CHostWaitDlg dlg;
        dlg.Wait(pNetMsg->m_dpidFrom, GameText->GetText(GENERAL_TEXT_HOST_PREPARING_GAME));
        HandleNetMsg(dlg.m_pNetMsg, cancel);
        break;
    }
    case RS_BAD_VERSION:
        OnBadVersionMsg(pNetMsg);
        cancel = true;
        return true;
    case RS_SETUP_PING:
        OnPingMsg(pNetMsg);
        break;
    case RS_SETUP_PING_RESPONSE:
        OnPingResponseMsg(pNetMsg, false);
        break;
    }

    DestroyMsg(pNetMsg);
    return false;
}

t_map_list_update::t_map_list_update(unsigned long dpid)
    : CNewPlayerUpdateProc(dpid)
{
}

void CNewPlayerUpdateMan::HeaderConfirmed(unsigned long dpid)
{
    CNewPlayerUpdateProc* pProc = GetProc(dpid);
    if (pProc)
        pProc->HeaderConfirmed();
}

void CNewPlayerUpdateMan::HeaderRequested(unsigned long dpid, unsigned char flag, int number)
{
    CNewPlayerUpdateProc* pProc = GetProc(dpid);
    if (pProc)
        pProc->HeaderRequested(flag, number);
}

void CNewPlayerUpdateMan::PlayerDropped(unsigned long dpid)
{
    for (int i = 0; i < kNumPlayers; ++i) {
        if (m_procs[i] && m_procs[i]->m_dpid == dpid) {
            delete m_procs[i];
            m_procs[i] = NULL;
        }
    }
}

void TSingleSelectionWindow::OnPingMsg(CNetMsg* pNetMsg)
{
    CPingResponseMsg response(static_cast<CPingMsg*>(pNetMsg)->m_pingTime,
                      RS_SETUP_PING_RESPONSE);
    TransmitRemoteDataDPID(&response, pNetMsg->m_dpidFrom, false, true);
}

void TSingleSelectionWindow::OnPingResponseMsg(CNetMsg* pNetMsg, bool inPopup)
{
    CPingResponseMsg* pMsg = static_cast<CPingResponseMsg*>(pNetMsg);
    char sTemp[0x100];
    sprintf(sTemp, GameText->GetText(GENERAL_TEXT_CHAT_PING_RESULT_FORMAT),
            GameTime::ElapsedSince(pMsg->m_pingTime));
    ReceiveChat(pMsg->m_dpidFrom, sTemp, inPopup);
}

bool TSingleSelectionWindow::CheckMissingHeaders(unsigned long dpidHost)
{
    bool missing = false;
    int i;
    for (i = 0; i < m_fileHeaders.size(); ++i) {
        if (m_fileHeaders[i].m_setup.bThisFileInitialized == 0) {
            CMapHeaderRequestMsg msg(0, i);
            TransmitRemoteDataDPID(&msg, dpidHost, false, true);
            logFile.Log("Missing Header [%d]",
                        i);
            missing = true;
        }
    }
    for (i = 0; i < m_randomMapHeaders.size(); ++i) {
        if (m_randomMapHeaders[i].m_setup.bThisFileInitialized == 0) {
            CMapHeaderRequestMsg msg(1, i);
            TransmitRemoteDataDPID(&msg, dpidHost, false, true);
            logFile.Log("Missing Header [%d]",
                        i);
            missing = true;
        }
    }
    return missing;
}

bool TSingleSelectionWindow::OnMapFileNameMsg(CNetMsg* pNetMsg)
{
    if (m_fileHeaders.size() == 0 || !receivingMaps)
        return true;
    CMapFileNameMsg* mapFileNameMsg = static_cast<CMapFileNameMsg*>(pNetMsg);
    chdir(getHeaderDirectory());
    if (access(mapFileNameMsg->m_mapFileName, 0) == 0)
    {
        chdir("..");
        GameSelectionHeadersStruct mapHeader;
        GetHeader(getHeaderDirectory(),
                  mapFileNameMsg->m_mapFileName, &mapHeader);
        if (memcmp(&mapHeader.m_fileTime, &mapFileNameMsg->m_fileTime, sizeof(FileTime)) == 0) {
            memcpy(mapHeader.m_setup.alignment, mapFileNameMsg->m_townType,
                   sizeof(mapFileNameMsg->m_townType));
            if (mapFileNameMsg->m_flag)
                m_randomMapHeaders[mapFileNameMsg->m_nbr] = mapHeader;
            else
                m_fileHeaders[mapFileNameMsg->m_nbr] = mapHeader;
            SelectionHeaders[mapFileNameMsg->m_nbr] = mapHeader;
        } else {
            CMapHeaderRequestMsg msg(mapFileNameMsg->m_flag, mapFileNameMsg->m_nbr);
            TransmitRemoteDataDPID(&msg, mapFileNameMsg->m_dpidFrom, false, true);
        }
    } else {
        chdir("..");
        CMapHeaderRequestMsg msg(mapFileNameMsg->m_flag, mapFileNameMsg->m_nbr);
        TransmitRemoteDataDPID(&msg, mapFileNameMsg->m_dpidFrom, false, true);
    }
    return true;
}

bool TSingleSelectionWindow::OnMapHeaderRequestMsg(CNetMsg* pNetMsg)
{
    CMapHeaderRequestMsg* pMsg = static_cast<CMapHeaderRequestMsg*>(pNetMsg);
    pNewPlayerUpdateMan->HeaderRequested(pNetMsg->m_dpidFrom,
                                         pMsg->m_flag, pMsg->m_nbr);
    logFile.Log("Header requested [%d] [%d] [%d]",
                 pNetMsg->m_dpidFrom, pMsg->m_flag, pMsg->m_nbr);
    return true;
}

bool TSingleSelectionWindow::OnHeaderConfirmMsg(CNetMsg* pNetMsg)
{
    pNewPlayerUpdateMan->HeaderConfirmed(pNetMsg->m_dpidFrom);
    logFile.Log("Header confirmed [%d]", pNetMsg->m_dpidFrom);
    return true;
}

bool TSingleSelectionWindow::OnReqHeaderConfirmMsg(CNetMsg* pNetMsg)
{
    if (!CheckMissingHeaders(pNetMsg->m_dpidFrom)) {
        logFile.Log("No Missing Headers");
        TransmitRemoteDataDPID(&CHeaderConfirmMsg(), pNetMsg->m_dpidFrom,
                               false, true);
    }
    return true;
}

inline void UpdateTurnDuration()
{
    g_turnDuration.SetDuration(
        g_turnDurationMinutes[gpGame->sSetup.turnDuration] * 60000);
}

bool TSingleSelectionWindow::OnPlayerDroppedMsg(CNetMsg* pNetMsg)
{
    CNetPlayerInfo* pPlayer = netPlayerHandler.GetPlayer(pNetMsg->m_dpidFrom);
    netPlayerHandler.DeletePlayer(pNetMsg->m_dpidFrom);
    m_commonGameContext = getCommonGameVersion();
    pNewPlayerUpdateMan->PlayerDropped(pNetMsg->m_dpidFrom);
    if (pPlayer)
        chatMan.PlayerDropMsg(GameText->GetText(GENERAL_TEXT_PLAYER_LEFT_GAME_FORMAT), pPlayer->sName);
    UpdateNameLists();
    DisplayChat();
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    this->Update();
    return true;
}

bool TSingleSelectionWindow::OnNewMapHeaderInfo(CNetMsg* pNetMsg)
{
    CNewMapHeaderInfoMsg pMsg;
    pMsg.readMessage(pNetMsg);
    gpGame->SetupOrigData();
    return true;
}

bool TSingleSelectionWindow::SendPlayerPositions(
    unsigned long dpidTo)
{
    CUpdatePlayerPosMsg msg(netPlayerHandler.m_humanPlayers,
                            netPlayerHandler.m_computerPlayers);
    TransmitRemoteDataDPID(&msg, dpidTo, true, true);
    return true;
}

bool TSingleSelectionWindow::SendSetupInfo(
    unsigned long dpid)
{
    CNewSetupInfoMsg msg(&gpGame->sSetup);
    msg.m_flag = m_randomMapSelected;
    msg.m_mapSize = m_randomMapOptions.m_mapSize;
    msg.m_mapLevels = m_randomMapOptions.m_mapLevels;
    msg.m_humanPlayerCount = m_randomMapOptions.m_humanPlayerCount;
    msg.m_humanTeamCount = m_randomMapOptions.m_humanTeamCount;
    msg.m_computerPlayerCount = m_randomMapOptions.m_computerPlayerCount;
    msg.m_computerTeamCount = m_randomMapOptions.m_computerTeamCount;
    msg.m_waterContent = m_randomMapOptions.m_waterContent;
    msg.m_monsterStrength = m_randomMapOptions.m_monsterStrength;
    TransmitRemoteDataDPID(&msg, dpid, false, true);
    return true;
}

bool TSingleSelectionWindow::OnGameHeaderInfoEndMsg(CNetMsg* pNetMsg)
{
    receivedMaps = true;
    currentMap = currentIndex = 0;
    receivingMaps = false;
    if (chatShowing)
        GetWidget(CHAT_TEXT_ID)->show();
    fileSlider->SetResolution(SelectionHeaders.size() - g_scenarioListVisibleRows + 1);
    if (SelectionHeaders.size() > 0)
        UpdateGameVars();
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    this->Update();
    return true;
}

bool TSingleSelectionWindow::OnScrollMsg(CNetMsg* pNetMsg)
{
    CScrollMsg* pMsg = static_cast<CScrollMsg*>(pNetMsg);
    currentIndex = pMsg->m_currentIndex;
    fileSlider->SetState(currentIndex);
    SetCurrentMap(pMsg->m_currentMap, true);
    return true;
}

void TSingleSelectionWindow::OnNameSlider(int newIndex)
{
}

// The extra month type is saved and restored before the month type.
bool TSingleSelectionWindow::OnGameTransmitInitMsg(CNetMsg* pNetMsg)
{
    CGameTransmitInitMsg* pMsg =
        static_cast<CGameTransmitInitMsg*>(pNetMsg);

    ShowProgressBar();
    giCurPlayer = pMsg->m_from;
    gpCurPlayer = &gpGame->player[giCurPlayer];
    UpdatePlayerPositions(false);

    int iReturn = gpGame->ReceiveSaveGame(
        pMsg->m_fileSize, pMsg->m_fullGameCRC, pMsg->m_from,
        false, pMsg->m_isDiff);
    if (!iReturn) {
        UnloadProgressBar();
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        return false;
    }

    int iMonthType = giMonthType;
    int iMonthTypeExtra = giMonthTypeExtra;
    type_week_type iWeekType = giWeekType;
    int iWeekTypeExtra = giWeekTypeExtra;

    // Loads the received RMT%sRC.BIN file named in the preferences, then
    // saves the original-game snapshot as orig.dat, as
    // advManager::LoadRemote does.
    gpGame->LoadGame(gConfig.cCurRemoteReceive, 0, 1);
    gpGame->SaveGame(
        "orig.dat",
        false, false, false, true);

    giMonthType = iMonthType;
    giMonthTypeExtra = iMonthTypeExtra;
    giWeekType = iWeekType;
    giWeekTypeExtra = iWeekTypeExtra;
    giCurWatchPlayer = giThisGamePos;
    giCurWatchPlayerBit = 1 << giThisGamePos;
    g_playerTurn = giCurPlayer;
    UpdateTurnDuration();
    return true;
}

bool TSingleSelectionWindow::OnNewSetupInfoMsg(CNetMsg* pNetMsg)
{
    CNewSetupInfoMsg* msg = static_cast<CNewSetupInfoMsg*>(pNetMsg);
    gpGame->sSetup = msg->m_gameSetupOptions;
    m_randomMapSelected = msg->m_flag;
    m_randomMapOptions.m_mapSize = msg->m_mapSize;
    m_randomMapOptions.m_mapLevels = msg->m_mapLevels;
    m_randomMapOptions.m_humanPlayerCount = msg->m_humanPlayerCount;
    m_randomMapOptions.m_humanTeamCount = msg->m_humanTeamCount;
    m_randomMapOptions.m_computerPlayerCount = msg->m_computerPlayerCount;
    m_randomMapOptions.m_computerTeamCount = msg->m_computerTeamCount;
    m_randomMapOptions.m_waterContent = msg->m_waterContent;
    m_randomMapOptions.m_monsterStrength = msg->m_monsterStrength;
    durationIndex = gpGame->sSetup.turnDuration;
    durationSlider->SetState(durationIndex);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
    return true;
}

bool TSingleSelectionWindow::IsVersionCompatible(const char* otherVersion)
{
    if (stricmp(gameVersion,
                 "1.0")
            < 0)
        return true;
    if (stricmp(gameVersion, otherVersion) == 0)
        return true;
    if (strcmp(gameVersion,
               "1.4") == 0
            || strcmp(gameVersion,
                      "3.2")
                == 0
            || strcmp(gameVersion,
                      "4.0")
                == 0) {
        if (strcmp(otherVersion, "1.4") == 0
                || strcmp(otherVersion, "3.2") == 0
                || strcmp(otherVersion, "4.0") == 0)
            return true;
    }
    if (strcmp(gameVersion,
               "1.3") == 0
            || strcmp(gameVersion,
                      "3.1")
                == 0) {
        if (strcmp(otherVersion, "1.3") == 0
                || strcmp(otherVersion, "3.1") == 0)
            return true;
    }
    return false;
}

bool TSingleSelectionWindow::assignPlayerToOpenHumanSlot(unsigned long dpid)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayer(dpid);
    if (!player)
        return false;
    for (int pos = 0; pos < kNumPlayers; ++pos) {
        if (netPlayerHandler.GetPlayerInPos(pos))
            continue;
        if (!gpGame->sMapHeader.PlayerSlotAttributes[pos].CanBeHuman)
            continue;
        if (loadMode && gpGame->playerDead[pos])
            continue;
        player->m_playerPos = pos;
        return true;
    }
    return false;
}

bool TSingleSelectionWindow::OnNewPlayerMsg(CNetMsg* pNetMsg)
{
    CNewPlayerMsg* pMsg = static_cast<CNewPlayerMsg*>(pNetMsg);
    logFile.Log("OnNewPlayerMsg (%d)",
                pMsg->m_playerInfo.dpid);
    if (IsHost()) {
        if (!IsVersionCompatible(pMsg->m_version)) {
            logFile.Log(
                "New Player has incompatible version #%s",
                pMsg->m_version);
            const char* errText = (*GameText)[GENERAL_TEXT_NETWORK_VERSION_MISMATCH_FORMAT];
            CBadVersionMsg reply(gameVersion, errText);
            TransmitRemoteDataDPID(&reply, pNetMsg->m_dpidFrom, false, true);
            return true;
        }
    }
    if (!netPlayerHandler.GetPlayer(pMsg->m_playerInfo.dpid))
        SetNewPlayerSlot(&pMsg->m_playerInfo);
    if (chatShowing)
        TurnChatOn(true);
    if (IsHost()) {
        pNewPlayerUpdateMan->NewPlayer(pNetMsg->m_dpidFrom);
        if (inAdvancedOptions) {
            if (assignPlayerToOpenHumanSlot(pNetMsg->m_dpidFrom)) {
                DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                           heroWindow::MAX_WIDGET_ID);
                this->Update();
            }
        } else {
            SetHumanSlot();
        }
        SendPlayerPositions(0);
    }
    chatMan.PlayerEnterMsg((*GameText)[GENERAL_TEXT_PLAYER_ENTERS_GAME_FORMAT],
                   pMsg->m_playerInfo.sName);
    DisplayChat();
    return true;
}

void CNewPlayerUpdateMan::NewPlayer(unsigned long dpid)
{
    int index = GetFirstAvailable();
    if (index != -1) {
        m_procs[index] = new CNewPlayerUpdateProc(dpid);
        m_procs[index]->Go();
    }
}

void CNewPlayerUpdateMan::requestMapHeaders(unsigned long dpid)
{
    int index = GetFirstAvailable();
    if (index != -1) {
        m_procs[index] = new t_map_list_update(dpid);
        m_procs[index]->Go();
    }
}

// Reject incompatible sender versions before starting the header transfer.
// The short message form has no version string, so it uses "1.0".
// Starting a transfer resizes both header lists and clears their received flags.
bool TSingleSelectionWindow::OnGameHeaderInfoInitMsg(CNetMsg* pNetMsg)
{
    CGameHeaderInfoInitMsgEx* pMsg =
        static_cast<CGameHeaderInfoInitMsgEx*>(pNetMsg);
    const char* hostVersion =
        "1.0";
    if (pMsg->m_size == sizeof(CGameHeaderInfoInitMsgEx))
        hostVersion = pMsg->m_version;
    if (!IsVersionCompatible(hostVersion)) {
        CBadVersionMsg badMsg(hostVersion, GameText->GetText(GENERAL_TEXT_NETWORK_VERSION_MISMATCH_FORMAT));
        OnBadVersionMsg(&badMsg);
        return false;
    }
    receivedMaps = false;
    receivingMaps = true;
    int count = pMsg->m_numMaps;
    loadMode = pMsg->m_netGame;
    m_fileHeaders.clear();
    m_fileHeaders.resize(count);
    SelectionHeaders.clear();
    SelectionHeaders.resize(count);
    for (int i = 0; i < count; ++i)
        m_fileHeaders[i].m_setup.bThisFileInitialized = 0;
    return true;
}

void TSingleSelectionWindow::onGameHeaderInfoInitMsgEx(CNetMsg* netMsg)
{
    CRandomMapHeaderInfoInitMsg* msg =
        static_cast<CRandomMapHeaderInfoInitMsg*>(netMsg);
    receivedMaps = false;
    receivingMaps = true;
    int count = msg->m_numMaps;
    m_randomMapHeaders.clear();
    m_randomMapHeaders.resize(count);
    SelectionHeaders.clear();
    SelectionHeaders.resize(count);
    for (int i = 0; i < count; ++i)
        m_randomMapHeaders[i].m_setup.bThisFileInitialized = 0;
}

bool TSingleSelectionWindow::OnGameHeaderInfoMsg(CNetMsg* pNetMsg)
{
    CGameHeaderInfoMsg pMsg;
    pMsg.readMessage(pNetMsg);
    logFile.Log("Rec'd game header [%d]",
                pMsg.m_nbr);
    if (pMsg.m_flag) {
        if (static_cast<unsigned int>(pMsg.m_nbr)
                >= m_randomMapHeaders.size())
            return false;
        m_randomMapHeaders[pMsg.m_nbr] = pMsg.m_headerInfo;
    } else {
        if (static_cast<unsigned int>(pMsg.m_nbr) >= m_fileHeaders.size())
            return false;
        m_fileHeaders[pMsg.m_nbr] = pMsg.m_headerInfo;
    }
    if (static_cast<unsigned int>(pMsg.m_nbr)
            < SelectionHeaders.size())
        SelectionHeaders[pMsg.m_nbr] = pMsg.m_headerInfo;
    return true;
}

bool TSingleSelectionWindow::IsHost()
{
    if (!gbRemoteOn)
        return true;
    return pDPlay->IsHost();
}

inline void TSingleSelectionWindow::OnChatWindowSlider(int newIndex)
{
    chatMan.SetPosition(newIndex);
    DisplayChat();
}

inline void TSingleSelectionWindow::OnFileMenuSlider(int newIndex)
{
    currentIndex = newIndex;
    SetCurrentMap(currentMap, true);
}

// A host setup broadcast followed by the full-window redraw and
// duration-clock refresh.
inline void TSingleSelectionWindow::OnDurationSlider(int newIndex)
{
    durationIndex = newIndex;
    gpGame->sSetup.turnDuration = static_cast<signed char>(durationIndex);
    if (gbRemoteOn && IsHost())
        SendSetupInfo(0);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
}

inline void TSingleSelectionWindow::SendChat(
    unsigned long dpid, const char* cChat)
{
    if (stricmp(cChat,
                 GameText->GetText(GENERAL_TEXT_CHAT_PING_COMMAND)) == 0) {
        CPingMsg msg(GameTime::Get(), RS_SETUP_PING);
        TransmitRemoteDataDPID(&msg, dpid, false, false);
        return;
    }

    chatMan.AddChat("%s: %s",
            gsThisNetPlayerInfo.sName, cChat);
    DisplayChat();
    CChatMsg msg(cChat);
    TransmitRemoteDataDPID(&msg, dpid, false, true);
}

void TSingleSelectionWindow::ReceiveChat(
    unsigned long dpid, char* cChat, bool inPopup)
{
    CNetPlayerInfo* pPlayer = netPlayerHandler.GetPlayer(dpid);
    if (!pPlayer)
        return;
    chatMan.AddChat(
            "%s: %s",
            pPlayer->sName, cChat);
    if (!inPopup)
        DisplayChat();
}

void TSingleSelectionWindow::DisplayChat()
{
    if (gbRemoteOn) {
        chatMan.UpdateWidget(chatWidget, false, 8);
        chatSlider->SetResolution(chatMan.GetCount());
        chatSlider->SetState(chatMan.GetPosition());
        if (chatShowing) {
            chatWidget->Draw();
            chatSlider->Draw();
            DrawWindow(true, chatWidget->id, chatWidget->id);
            DrawWindow(true, chatSlider->id, chatSlider->id);
        }
    }
}

void TSingleSelectionWindow::GetHeroFace(int which, CNetPlayerHandlerPlayer* pPlayer)
{
    int currFace = pPlayer->m_heroIndex;
    if (pPlayer->m_availableHeroesCount == 0)
        return;
    if (which < 0) {
        do {
            if (currFace > 0)
                --currFace;
            else if (currFace == -1)
                currFace = pPlayer->m_availableHeroesCount - 1;
            else {
                currFace = -1;
                break;
            }
        } while (netPlayerHandler.IsFaceTaken(
                     pPlayer->m_availableHeroes[currFace],
                     netPlayerHandler.GetGamePos(pPlayer->dpid)));
    } else {
        do {
            if (currFace < pPlayer->m_availableHeroesCount - 1 && currFace >= 0)
                ++currFace;
            else if (currFace == -1)
                currFace = 0;
            else {
                currFace = -1;
                break;
            }
        } while (netPlayerHandler.IsFaceTaken(
                     pPlayer->m_availableHeroes[currFace],
                     netPlayerHandler.GetGamePos(pPlayer->dpid)));
    }
    pPlayer->m_heroIndex = currFace;
}

void TSingleSelectionWindow::OnRequestHeroFaceMsg(
        CNetMsg* pNetMsg, bool inPopup)
{
    if (!IsHost())
        return;
    CRequestHeroFaceMsg* msg = static_cast<CRequestHeroFaceMsg*>(pNetMsg);
    CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayer(pNetMsg->m_dpidFrom);
    if (!pPlayer)
        return;
    if (pPlayer->m_playerPos == -1)
        return;
    GetHeroFace(msg->m_which, pPlayer);
    CRequestHeroFaceReplyMsg reply(pPlayer->m_playerPos, pPlayer->m_heroIndex);
    TransmitRemoteDataDPID(&reply, NET_BROADCAST_DPID, false, true);
    OnRequestHeroFaceReplyMsg(&reply, inPopup);
}

CNetPlayerHandlerPlayer* TSingleSelectionWindow::GetThisPlayer()
{
    CNetPlayerHandlerPlayer* pPlayer;
    if (iMPNetProtocol == MP_HOTSEAT)
        return &netPlayerHandler.m_humanPlayers[0];
    pPlayer = netPlayerHandler.GetPlayer(gsThisNetPlayerInfo.dpid);
    return pPlayer;
}

void TSingleSelectionWindow::OnRequestHeroFaceReplyMsg(CNetMsg* pNetMsg, bool inPopup)
{
    CRequestHeroFaceReplyMsg* pMsg =
        static_cast<CRequestHeroFaceReplyMsg*>(pNetMsg);
    CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayerInPos(pMsg->m_pos);
    if (pPlayer) {
        pPlayer->m_heroIndex = pMsg->m_heroFace;
        if (!inPopup) {
            DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            this->Update();
        }
    }
}

void TSingleSelectionWindow::OnSetAGRMsg(
        CNetMsg* pNetMsg, bool inPopup)
{
    CSetAGRMsg* pMsg = static_cast<CSetAGRMsg*>(pNetMsg);
    CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayerInPos(pMsg->m_gamePos);
    if (!pPlayer)
        pPlayer = netPlayerHandler.GetCompPlayerInPos(pMsg->m_gamePos);
    if (!pPlayer)
        return;
    pPlayer->m_startBonusIndex = pMsg->m_agr;
    if (!inPopup)
        DrawHeroAdvancedOption(pMsg->m_gamePos, true, -1);
}

bool TSingleSelectionWindow::OnSetAsHostMsg(CNetMsg* pNetMsg)
{
    chatMan.SystemMsg(GameText->GetText(GENERAL_TEXT_LOCAL_PLAYER_IS_HOST));
    DisplayChat();
    CNewHostMsg msg(gsThisNetPlayerInfo.dpid);
    TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
    scenarioOptionsStarted = false;
    inScenarioOptions = false;
    notifyNoSaved = 0;
    SetupScenarioOptions(false);
    currentIndex = 0;
    durationIndex = gpGame->sSetup.turnDuration;
    SetCurrentMap(0, false);
    fileSlider->SetResolution(SelectionHeaders.size() - g_scenarioListVisibleRows + 1);
    for (int i = 0; i < kNumPlayers; ++i) {
        if (netPlayerHandler.m_humanPlayers[i].IsHuman()
                && netPlayerHandler.m_humanPlayers[i].dpid
                       != gsThisNetPlayerInfo.dpid)
            pNewPlayerUpdateMan->NewPlayer(netPlayerHandler.m_humanPlayers[i].dpid);
    }
    UpdateMainWindow();
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
    return true;
}

void TSingleSelectionWindow::OnNewHostMsg(CNetMsg* pNetMsg)
{
    receivedMaps = false;
    receivingMaps = true;
    if (chatShowing) {
        widget* chatBox = GetWidget(CHAT_TEXT_ID);
        chatBox->hide();
    }
    currentIndex = 0;
    currentMap = 0;
    sortDirection = 1;
    sortWhich = 0;
    TurnOffScenarioOptions();
    TurnOffAdvancedOptions();
    TurnChatOn(true);
    char text[0x100];
    CNetPlayerHandlerPlayer* pPlayer =
        netPlayerHandler.GetPlayer(static_cast<CNewHostMsg*>(pNetMsg)->m_dpidHost);
    if (pPlayer)
        sprintf(text, GameText->GetText(GENERAL_TEXT_NEW_HOST_FORMAT), pPlayer->sName);
    else
        sprintf(text, GameText->GetText(GENERAL_TEXT_NEW_HOST_FORMAT),
                "????????????");
    chatMan.SystemMsg(text);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
}

void TSingleSelectionWindow::OnNameClick(int pos)
{
    if (IsMultiPlayer())
        return;
    SetFocus(-1);
    CNetPlayerHandlerPlayer* player = GetThisPlayer();
    if (player->m_playerPos != pos)
        return;

    textWidget* w = static_cast<textWidget*>(GetWidget(pos + 353));
    int colorPos = CalcPosition(pos);
    if (w) {
        Panels[pos]->Draw(w->x - 57, w->y - 128 - colorPos * 50,
                          w->width, w->height,
                          gpWindowManager->screenBitmap, 57,
                          128 + colorPos * 50, true);
        w->SetText(player->sName);
        w->show();
        w = static_cast<textWidget*>(GetWidget(pos + 345));
        if (w)
            w->hide();
        w->SetText(player->sName);
        SetFocus(pos + 353);
    }
}

void TSingleSelectionWindow::OnPlayerPosClick(int pos)
{
    if (!IsHost())
        return;
    SGameSetupOptions* setup = &gpGame->sSetup;
    NewSMapHeader* mp = &gpGame->sMapHeader;
    if (IsMultiPlayer()) {
        if (mp->PlayerSlotAttributes[pos].CanBeHuman) {
            netPlayerHandler.SetNextPlayer(pos);
            MakeHeroFilter();
            if (gbRemoteOn) {
                SendPlayerPositions(0);
                CheckFaces();
                SendPlayerFaces();
            }
        }
    } else {
        SetFocus(-1);
        CNetPlayerHandlerPlayer* player = GetThisPlayer();
        if (mp->PlayerSlotAttributes[pos].CanBeHuman
                && player->m_playerPos != pos) {
            if (player->m_playerPos != -1) {
                button* b = static_cast<button*>(
                    GetWidget(player->m_playerPos + 263));
                b->send_message(
                    widget::WIDGET_CLEAR_STATUS,
                    widget::WIDGET_HIGHLIGHTED);
            }
            setup->playerPos[player->m_playerPos] = setup->playerPos[pos];
            setup->playerPos[pos] = pos;
            player->m_playerPos = pos;
            player->m_heroIndex = -1;
            player->m_townIndex = -1;
            MakeHeroFilter();
        }
    }
    UpdateAllyEnemyFlags(true);
}

void TSingleSelectionWindow::OnUpdatePlayerPosMsg(CNetMsg* pNetMsg)
{
    UpdateNameLists();
    int i;
    for (i = 0; i < kNumPlayers; ++i)
        netPlayerHandler.m_humanPlayers[i].m_playerPos = -1;
    CUpdatePlayerPosMsg* pMsg = static_cast<CUpdatePlayerPosMsg*>(pNetMsg);
    for (i = 0; i < kNumPlayers; ++i) {
        CNetPlayerHandlerPlayer* rec = &pMsg->m_netPlayer[i];
        if (rec->IsHuman()) {
            CNetPlayerHandlerPlayer* p = netPlayerHandler.GetPlayer(rec->dpid);
            if (!p) {
                SetNewPlayerSlot(rec);
                UpdateNameLists();
                p = netPlayerHandler.GetPlayer(rec->dpid);
            }
            if (p)
                *p = *rec;
        }
    }
    memcpy(netPlayerHandler.m_computerPlayers, pMsg->m_compPlayer,
           sizeof(netPlayerHandler.m_computerPlayers));
    for (i = 0; i < kNumPlayers; ++i) {
        CNetPlayerHandlerPlayer* p = netPlayerHandler.GetPlayerInPos(i);
        if (!p)
            p = netPlayerHandler.GetCompPlayerInPos(i);
        if (p) {
            GetWidget(p->m_playerPos + 207)->send_message(
                widget::WIDGET_SET_TEXT, int(HandiText[p->m_handicap]));
        }
    }
    if (!receivingMaps) {
        MakeHeroFilter();
        UpdateAllyEnemyFlags(false);
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
    }
}

void TSingleSelectionWindow::CheckFaces()
{
    for (int i = 7; i >= 0; --i) {
        CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (pPlayer && pPlayer->m_heroIndex != -1) {
            if (netPlayerHandler.IsFaceTaken(pPlayer->m_availableHeroes[pPlayer->m_heroIndex], i))
                GetHeroFace(1, pPlayer);
        }
    }
}

void TSingleSelectionWindow::SendPlayerFaces()
{
    for (int i = 1; i < kNumPlayers; ++i) {
        CNetPlayerHandlerPlayer* pPlayer = &netPlayerHandler.m_humanPlayers[i];
        if (pPlayer->IsHuman() && pPlayer->m_playerPos != -1) {
            CRequestHeroFaceReplyMsg msg(pPlayer->m_playerPos,
                                         pPlayer->m_heroIndex);
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
        }
    }
}

// The begin-button gate.

bool TSingleSelectionWindow::OnBeginGame()
{
    if (m_randomMapSelected) {
        std::string name = getRandomMapName();
        if (gbRemoteOn) {
            CNetMsg msg(RS_GAME_TRANSMIT_PENDING, sizeof(CNetMsg));
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
        }
        if (!generateRandomMap(name.c_str()))
            return false;
        if (GetHeader("random_maps",
                      const_cast<char*>(name.c_str()), &m_localHeader))
            return false;
        applyHeaderToGame(&m_localHeader);
    }

    if (!loadMode && gpGame->sMapHeader.iVersion != MAP_FORMAT_SHADOW_OF_DEATH
            && gpGame->sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
            && gpGame->sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE)
        return false;

    if (loadMode) {
        int gameVersionClass;
        if (m_currentHeader->m_saved.m_gameVersion == GAME_VERSION_SOD)
            gameVersionClass = GAME_VERSION_SOD;
        else
            gameVersionClass =
                m_currentHeader->m_saved.m_gameVersion == GAME_VERSION_AB;

        if (!static_cast<const std::bitset<4>&>(
                g_gameContextFeatures[m_commonGameContext])[gameVersionClass]) {
            const char* gameType;
            if (g_installedGameContext == GAME_CONTEXT_AB) {
                gameType = (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE];
            } else {
                gameType = (*GameText)[GENERAL_TEXT_SHADOW_OF_DEATH];
            }
            const char* versionMessage = (*GameText)[GENERAL_TEXT_SAVED_GAME_VERSION_REQUIREMENT_FORMAT];
            NormalDialog(format_string(versionMessage, gameType).c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
            return false;
        }
    } else {
        int mapVersionClass;
        if (gpGame->sMapHeader.iVersion > MAP_FORMAT_ARMAGEDDONS_BLADE)
            mapVersionClass = GAME_VERSION_SOD;
        else
            mapVersionClass = gpGame->sMapHeader.iVersion
                > MAP_FORMAT_RESTORATION_OF_ERATHIA;

        if (m_commonGameContext < mapVersionClass) {
            const char* gameType;
            if (g_installedGameContext == GAME_CONTEXT_AB) {
                gameType = (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE];
            } else {
                gameType = (*GameText)[GENERAL_TEXT_SHADOW_OF_DEATH];
            }
            const char* versionMessage = (*GameText)[GENERAL_TEXT_MAP_VERSION_REQUIREMENT_FORMAT];
            NormalDialog(format_string(versionMessage, gameType).c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
            return false;
        }
    }

    widget* w = GetWidget(BEGIN_ID);
    if (w && (w->status & widget::WIDGET_DISABLED))
        return false;

    if (SelectionHeaders.size() == 0 && !m_randomMapSelected) {
        NormalDialog((*GameText)[GENERAL_TEXT_NO_MAPS_TO_PLAY],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    CNetPlayerHandlerPlayer* player = GetThisPlayer();
    if (!loadMode && player->m_playerPos == -1) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_MULTIPLAYER_POSITION_REQUIRED],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    if (IsMultiPlayer()) {
        if (netPlayerHandler.GetPlayerCount(true) < 2) {
            NormalDialog(
                (*GameText)[GENERAL_TEXT_MULTIPLAYER_REQUIRES_TWO_PLAYERS],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return false;
        }
    }

    gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);

    if (gbRemoteOn) {
        DPSESSIONDESC2* pSessionDesc = pDPlay->GetCurrSession();
        pSessionDesc->dwFlags |=
            DPSESSION_NEWPLAYERSDISABLED | DPSESSION_JOINDISABLED;
        pDPlay->UpdateSessionDesc(pSessionDesc);
        ::operator delete(pSessionDesc);
    }

    ShowProgressBar();

    if (loadMode)
        return BeginSavedGame();
    return BeginNewGame();
}

bool TSingleSelectionWindow::BeginSavedGame()
{
    IncProgressBar(true);
    UpdateTurnDuration();

    if (!IsMultiPlayer()) {
        SetHumanSlot();
    }

    IncProgressBar(true);

    if (gbRemoteOn) {
        CLaunchingGameMsg msg;
        TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
    }

    int iMonthType = giMonthType;
    int iMonthTypeExtra = giMonthTypeExtra;
    type_week_type iWeekType = giWeekType;
    int iWeekTypeExtra = giWeekTypeExtra;

    gpGame->LoadGame(gpGame->sSetup.cFilename, 0, 0);

    giMonthType = iMonthType;
    giMonthTypeExtra = iMonthTypeExtra;
    giWeekType = iWeekType;
    giWeekTypeExtra = iWeekTypeExtra;
    g_playerTurn = giCurPlayer;

    IncProgressBar(true);

    if (!IsMultiPlayer()) {
        CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayer(1);
        player->m_playerPos = giCurPlayer;
    }

    if (!IsMultiPlayer()) {
        CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayer(1);
        player->m_playerPos = giCurPlayer;
    }

    UpdatePlayerPositions(false);

    if (gbRemoteOn) {
        SendPlayerPositions(0);
        g_playerTurn = giCurPlayer;
        if (!gpGame->TransmitSaveGame(0x7f, 0, false, true)) {
            return false;
        }
    }

    IncProgressBar(true);
    return true;
}

// The new-scenario launch arm. Size the world, reseat the duration and the
// player positions, announce the launch, then hand the picked scenario to
// game::NewMap with the per-seat hero choices resolved through each seat's
// own availability list. On a network game the fresh map header, the seat
// map and the whole save image go out to the other machines before the last
// progress tick.
bool TSingleSelectionWindow::BeginNewGame()
{
    int gameVersionClass;
    if (m_commonGameContext == GAME_CONTEXT_SOD
            || m_commonGameContext == GAME_CONTEXT_COMPLETE)
        gameVersionClass = GAME_VERSION_SOD;
    else
        gameVersionClass = m_commonGameContext == GAME_CONTEXT_AB;

    gpGame->SetMapSize(gpGame->sMapHeader.Size, gpGame->sMapHeader.Size);
    UpdateTurnDuration();
    UpdatePlayerPositions(true);
    IncProgressBar(true);

    if (gbRemoteOn) {
        CLaunchingGameMsg msg;
        TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
    }

    gpGame->SetupOrigData();
    IncProgressBar(true);

    strcpy(gMapName, gpGame->sSetup.cFilename);
    memset(playerHeroFaces, -1, sizeof(playerHeroFaces));
    for (int i = 0; i < kNumPlayers; ++i) {
        CNetPlayerHandlerPlayer* pPlayer = &netPlayerHandler.m_humanPlayers[i];
        if (pPlayer->m_playerPos != -1 && pPlayer->m_heroIndex != -1)
            playerHeroFaces[pPlayer->m_playerPos] =
                THeroID(pPlayer->m_availableHeroes[pPlayer->m_heroIndex]);
    }
    gpGame->NewMap(gpGame->sSetup.m_path, gMapName, playerHeroFaces,
                   gameVersionClass);
    IncProgressBar(true);

    if (gbRemoteOn) {
        CNewMapHeaderInfoMsg mapHeaderMsg(&gpGame->sMapHeader);
        // The player-recipient overload with toWho=0.
        int iReturn = mapHeaderMsg.send(0, false, true);
        if (!SendPlayerPositions(0))
            return false;
        g_playerTurn = giCurPlayer;
        if (!gpGame->TransmitSaveGame(0x7f, 0, false, true)) {
            if (!gbPlayerDrop) {
                return false;
            }
        }
    }

    IncProgressBar(true);
    return true;
}

bool TSingleSelectionWindow::IsMultiPlayer()
{
    if (gbRemoteOn)
        return true;
    if (iMPNetProtocol == MP_HOTSEAT)
        return true;
    return false;
}

void TSingleSelectionWindow::UpdateNameLists()
{
    char sNames[256];
    char line[256];
    int i;

    sNames[0] = 0;
    for (i = 0; i < 4; ++i) {
        if (netPlayerHandler.m_humanPlayers[i].IsHuman()) {
            sprintf(line, "%s\n", netPlayerHandler.m_humanPlayers[i].sName);
            strcat(sNames, line);
        }
    }
    nameList1->SetText(sNames);
    sNames[0] = 0;
    for (i = 4; i < kNumPlayers; ++i) {
        if (netPlayerHandler.m_humanPlayers[i].IsHuman()) {
            sprintf(line, "%s\n", netPlayerHandler.m_humanPlayers[i].sName);
            strcat(sNames, line);
        }
    }
    nameList2->SetText(sNames);
}

void TSingleSelectionWindow::TurnChatOn(bool update)
{
    chatToggle->SetText(GameText->GetText(GENERAL_TEXT_HIDE_CHAT));
    GetWidget(SCENARIO_DESC_ID)->hide();
    m_descriptionWidget->hide();
    GetWidget(CHAT_PLUG_ID)->show();
    GetWidget(CHAT_ENTRY_ID)->show();
    GetWidget(SLIDER_CHATWINDOW_ID)->show();
    GetWidget(CHAT_TEXT_ID)->show();
    GetWidget(SSW_CHAT_SLIDER_BACKGROUND)->show();
    UpdateNameLists();
    nameList1->show();
    nameList2->show();
    chatShowing = true;
    SetFocus(chatEdit->id);
    if (update) {
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
    }
}

void TSingleSelectionWindow::TurnChatOff(bool update)
{
    chatToggle->SetText(GameText->GetText(GENERAL_TEXT_SHOW_CHAT));
    GetWidget(SCENARIO_DESC_ID)->show();
    m_descriptionWidget->show();
    GetWidget(CHAT_PLUG_ID)->hide();
    GetWidget(CHAT_ENTRY_ID)->hide();
    GetWidget(SLIDER_CHATWINDOW_ID)->hide();
    GetWidget(CHAT_TEXT_ID)->hide();
    GetWidget(SSW_CHAT_SLIDER_BACKGROUND)->hide();
    nameList1->hide();
    nameList2->hide();
    SetFocus(-1);
    chatShowing = false;
    if (update) {
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
    }
}

void TSingleSelectionWindow::OnTownUpdateMsg(
        CNetMsg* pNetMsg, bool inPopup)
{
    CTownUpdateMsg* pMsg = static_cast<CTownUpdateMsg*>(pNetMsg);
    UpdateTown(pMsg->m_gamePos, pMsg->m_town, inPopup);
}

void TSingleSelectionWindow::UpdateTown(
        int pos, TTownType town, bool inPopup)
{
    CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayerInPos(pos);
    if (!pPlayer)
        pPlayer = netPlayerHandler.GetCompPlayerInPos(pos);
    if (pPlayer) {
        pPlayer->m_townIndex = town;
        pPlayer->m_heroIndex = -1;
        MakeHeroFilter();
        CheckFaces();
        if (!inPopup)
            DrawHeroAdvancedOption(pos, true, -1);
    }
}

bool TSingleSelectionWindow::HasMultipleTowns(int gamePos)
{
    NewSMapHeader* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    if (slotAtt->HasRandomAlignment)
        return false;
    long alignmentCount = get_alignment_count(
        static_cast<unsigned short>(slotAtt->legal_alignments));
    if (alignmentCount > 1)
        return true;
    return false;
}

bool TSingleSelectionWindow::CanChooseTown(int gamePos)
{
    if (loadMode)
        return false;
    CMapHeaderData* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    bool isHotSeat =
        iMPNetProtocol == MP_HOTSEAT;
    if (!player)
        player = netPlayerHandler.GetCompPlayerInPos(gamePos);
    if (!isHotSeat) {
        if (player->IsHuman()
                && player->dpid != gsThisNetPlayerInfo.dpid)
            return false;
        if (!player->IsHuman() && !IsHost())
            return false;
    }
    return slotAtt->HasRandomAlignment || HasMultipleTowns(gamePos);
}

bool TSingleSelectionWindow::CanChooseHero(int gamePos)
{
    if (loadMode)
        return false;
    CMapHeaderData* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    if (!player)
        player = netPlayerHandler.GetCompPlayerInPos(gamePos);
    bool isHotSeat =
        iMPNetProtocol == MP_HOTSEAT;
    if (!isHotSeat && player->IsHuman()
            && player->dpid != gsThisNetPlayerInfo.dpid)
        return false;
    if (GetDisplayTown(gamePos) == eTownNeutral)
        return false;
    if (!player->IsHuman())
        return false;
    if (slotAtt->GenerateHero)
        return true;
    bool hasRandomHero = slotAtt->hasRandomHero != 0;
    return hasRandomHero;
}

int TSingleSelectionWindow::GetDisplayFace(int gamePos)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    if (!player)
        player = netPlayerHandler.GetCompPlayerInPos(gamePos);
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &gpGame->sMapHeader.PlayerSlotAttributes[gamePos];
    int heroId;
    if (loadMode) {
        if (slotAtt->nonRandomHeroCustomPortrait != eHeroNone)
            return slotAtt->nonRandomHeroCustomPortrait;
        heroId = gpGame->sSetup.startingHero[gamePos];
    } else if (slotAtt->GenerateHero || slotAtt->hasRandomHero) {
        if (player->m_heroIndex == -1)
            return eHeroNone;
        heroId = player->m_availableHeroes[player->m_heroIndex];
    } else {
        if (slotAtt->nonRandomHeroCustomPortrait != eHeroNone)
            return slotAtt->nonRandomHeroCustomPortrait;
        // The portrait is -1 here (tested above); GetHeroInPos reads
        // nonRandomHeroId in the same position.
        heroId = slotAtt->nonRandomHeroCustomPortrait;
    }
    const std::map<int, type_map_hero_info>& setups =
        gpGame->sMapHeader.m_heroPlayerSetups;
    std::map<int, type_map_hero_info>::const_iterator it = setups.find(heroId);
    if (it != setups.end() && it->second.m_portrait != -1)
        heroId = it->second.m_portrait;
    return heroId;
}

// generated/random hero first, then the fixed hero and finally the
// selected available hero.
inline int TSingleSelectionWindow::GetHeroInPos(int gamePos)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    if (!player)
        player = netPlayerHandler.GetCompPlayerInPos(gamePos);
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &gpGame->sMapHeader.PlayerSlotAttributes[gamePos];
    if (slotAtt->GenerateHero || slotAtt->hasRandomHero) {
        if (player->m_heroIndex == -1)
            return eHeroNone;
        return player->m_availableHeroes[player->m_heroIndex];
    }
    if (slotAtt->nonRandomHeroId != eHeroNone)
        return slotAtt->nonRandomHeroId;
    return player->m_availableHeroes[player->m_heroIndex];
}

// The selected seat's town.
TTownType TSingleSelectionWindow::GetDisplayTown(int gamePos)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    if (!player)
        player = netPlayerHandler.GetCompPlayerInPos(gamePos);
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &gpGame->sMapHeader.PlayerSlotAttributes[gamePos];
    if (slotAtt->HasRandomAlignment || HasMultipleTowns(gamePos))
        return static_cast<TTownType>(player->m_townIndex);
    return pick_alignment(
        static_cast<unsigned short>(slotAtt->legal_alignments), true);
}

const char* TSingleSelectionWindow::GetHeroName(int gamePos)
{
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &gpGame->sMapHeader.PlayerSlotAttributes[gamePos];
    if (loadMode) {
        if (slotAtt->nonRandomHeroId != eHeroNone) {
            if (strlen(slotAtt->nonRandomHeroCustomName) != 0)
                return slotAtt->nonRandomHeroCustomName;
        }
        int heroId = gpGame->sSetup.startingHero[gamePos];
        if (heroId == eHeroNone)
            return GameText->GetText(GENERAL_TEXT_NO_HERO);
        std::map<int, type_map_hero_info>& setups =
            gpGame->sMapHeader.m_heroPlayerSetups;
        std::map<int, type_map_hero_info>::iterator it = setups.find(heroId);
        if (it != setups.end()
                && it->second.m_name.size() != 0)
            return it->second.m_name.c_str();
        return gpGame->heroPool[heroId].name;
    }
    int heroId = GetHeroInPos(gamePos);
    if (heroId == eHeroNone)
        return GameText->GetText(GENERAL_TEXT_NO_HERO);
    if (slotAtt->nonRandomHeroId != eHeroNone) {
        if (strlen(slotAtt->nonRandomHeroCustomName) != 0)
            return slotAtt->nonRandomHeroCustomName;
    }
    if (slotAtt->nonRandomHeroId != eHeroNone && !slotAtt->GenerateHero
            && !slotAtt->hasRandomHero)
        heroId = slotAtt->nonRandomHeroId;
    std::map<int, type_map_hero_info>& setups =
        gpGame->sMapHeader.m_heroPlayerSetups;
    std::map<int, type_map_hero_info>::iterator it = setups.find(heroId);
    if (it != setups.end()
            && it->second.m_name.size() != 0)
        return it->second.m_name.c_str();
    return gpGame->heroPool[heroId].name;
}

void TSingleSelectionWindow::OnNameChange(int gamePos, const char* newName)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    SetFocus(-1);
    if (player) {
        strcpy(player->sName, newName);
        strcpy(gConfig.cNetName, newName);
        WritePrefs();
    }
    textWidget* w = static_cast<textWidget*>(GetWidget(gamePos + 345));
    w->SetText(player->sName);
    DrawHeroAdvancedOption(gamePos, true, -1);
}

// Each row resolves its seated player and name widget, then chooses the
// computer label or player name.
void TSingleSelectionWindow::UpdateNames()
{
    for (int i = 0; i < kNumPlayers; ++i) {
        CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
        textWidget* name = static_cast<textWidget*>(GetWidget(i + 345));
        if (!player)
            name->SetText(GameText->GetText(GENERAL_TEXT_DEFAULT_PLAYER_NAME));
        else
            name->SetText(player->sName);
    }
}

bool TSingleSelectionWindow::HighlightFile(char* filename)
{
    int len = strlen(filename);
    int i = 0;
    while (static_cast<unsigned int>(i) < SelectionHeaders.size()) {
        if (strnicmp(filename, SelectionHeaders[i].m_setup.cFilename, len)
                == 0) {
            currentIndex = i;
            currentMap = i;
            if (i + g_scenarioListVisibleRows > SelectionHeaders.size())
                currentIndex = SelectionHeaders.size() - g_scenarioListVisibleRows;
            if (currentIndex < 0)
                currentIndex = 0;
            fileSlider->SetState(currentIndex);
            return true;
        }
        ++i;
    }
    return false;
}

// 8504/8511 name HasRandomHero/HasNonRandomHero, and 8603/8631 name
// IsHost/IsHuman/IsMultiPlayer. Complete's GetDisplayTown keeps -1 for an
// uncommitted multi-town seat. The resource-bonus arm selects by townType and
// breaks rather than falling through into the random case.
void TSingleSelectionWindow::DrawHeroAdvancedOption(int playerPos,
                                                    bool update,
                                                    int position)
{
    if (position == -1)
        position = CalcPosition(playerPos);
    GetWidget(playerPos + 263)->Draw();
    Panels[playerPos]->Draw(0, 0, Panels[0]->GetWidth(),
                                 Panels[0]->GetHeight(),
                                 gpWindowManager->screenBitmap, 57,
                                 position * 50 + 128, true);
    GetWidget(playerPos + 199)->Draw();
    GetWidget(playerPos + 207)->Draw();
    CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayerInPos(playerPos);
    if (pPlayer == NULL)
        pPlayer = netPlayerHandler.GetCompPlayerInPos(playerPos);
    if (loadMode != 0) {
        int townType = gpGame->sSetup.alignment[playerPos];
        TownPix->Draw(0, townType * 2 + 2, 0, 0, TownPix->GetWidth(),
                        TownPix->GetHeight(), gpWindowManager->screenBitmap,
                        176, position * 50 + 130, false, true);
        tinyFont->DrawBoundedString(townManager::GetTownTypeName(townType),
            gpWindowManager->screenBitmap, 164, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        int face = GetDisplayFace(playerPos);
        if (face != -1) {
            HeroPix[face]->Draw(0, 0, HeroPix[0]->GetWidth(),
                HeroPix[0]->GetHeight(), gpWindowManager->screenBitmap,
                252, position * 50 + 130, false);
            const char* faceName = GetHeroName(playerPos);
            tinyFont->DrawBoundedString(faceName,
                gpWindowManager->screenBitmap, 240, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                -1);
        } else {
            noHero->Draw(0, 0, noHero->GetWidth(), noHero->GetHeight(),
                gpWindowManager->screenBitmap, 252, position * 50 + 130, false);
            tinyFont->DrawBoundedString(GameText->GetText(GENERAL_TEXT_NO_HERO),
                gpWindowManager->screenBitmap, 240, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                -1);
        }
        int agr = gpGame->sSetup.startingBonus[playerPos];
        int sprite;
        switch (agr) {
        case NEW_MAP_BONUS_ARTIFACT:
            sprite = 9;
            break;
        case NEW_MAP_BONUS_GOLD:
            sprite = 8;
            break;
        case NEW_MAP_BONUS_RESOURCE:
            sprite = townType == TOWN_CONFLUX ? 3 : townType;
            break;
        case NEW_MAP_BONUS_RANDOM:
            sprite = 10;
            break;
        }
        Resource->Draw(0, sprite, 0, 0, Resource->GetWidth(),
                         Resource->GetHeight(),
                         gpWindowManager->screenBitmap, 328, position * 50 + 130, false, true);
        if (agr == NEW_MAP_BONUS_RANDOM)
            tinyFont->DrawBoundedString(GameText->GetText(GENERAL_TEXT_RANDOM_HERO),
                gpWindowManager->screenBitmap, 316, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                -1);
        else
            tinyFont->DrawBoundedString(AGRText[agr],
                gpWindowManager->screenBitmap, 316, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                -1);
    } else {
        TTownType townType = GetDisplayTown(playerPos);
        widget* left = GetWidget(playerPos + 215);
        widget* rite = GetWidget(playerPos + 223);
        if (CanChooseTown(playerPos)) {
            left->enable(true);
            rite->enable(true);
            left->show();
            rite->show();
            left->Draw();
            rite->Draw();
        } else {
            left->enable(false);
            rite->enable(false);
            left->hide();
            rite->hide();
        }
        if (townType == -1) {
            randomTown->Draw(0, 0, randomHero->GetWidth(),
                randomHero->GetHeight(), gpWindowManager->screenBitmap,
                176, position * 50 + 130, false);
            tinyFont->DrawBoundedString(GameText->GetText(GENERAL_TEXT_RANDOM_HERO),
                gpWindowManager->screenBitmap, 164, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        } else {
            TownPix->Draw(0, townType * 2 + 2, 0, 0, TownPix->GetWidth(),
                TownPix->GetHeight(), gpWindowManager->screenBitmap, 176,
                position * 50 + 130, false, true);
            tinyFont->DrawBoundedString(townManager::GetTownTypeName(townType),
                gpWindowManager->screenBitmap, 164, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        }
        int face = GetDisplayFace(playerPos);
        left = GetWidget(playerPos + 231);
        rite = GetWidget(playerPos + 239);
        bool canChooseHero = this->CanChooseHero(playerPos);
        if (canChooseHero) {
            left->enable(true);
            rite->enable(true);
            left->show();
            rite->show();
            left->Draw();
            rite->Draw();
        } else {
            left->enable(false);
            rite->enable(false);
            left->hide();
            rite->hide();
        }
        bool bNoHero = false;
        if (face == -1) {
            if (!HasRandomHero(playerPos) && !HasNonRandomHero(playerPos))
                bNoHero = true;
            if (canChooseHero == 0 && (townType != -1 || bNoHero != 0)
                    && !HasRandomHero(playerPos)) {
                noHero->Draw(0, 0, noHero->GetWidth(), noHero->GetHeight(),
                    gpWindowManager->screenBitmap, 252, position * 50 + 130, false);
                tinyFont->DrawBoundedString(
                    GameText->GetText(GENERAL_TEXT_NO_HERO),
                    gpWindowManager->screenBitmap, 240, position * 50 + 162, 71,
                    16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
            } else {
                randomHero->Draw(0, 0, randomHero->GetWidth(),
                    randomHero->GetHeight(),
                    gpWindowManager->screenBitmap, 252, position * 50 + 130, false);
                tinyFont->DrawBoundedString(
                    GameText->GetText(GENERAL_TEXT_RANDOM_HERO),
                    gpWindowManager->screenBitmap, 240, position * 50 + 162, 71,
                    16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
            }
        } else {
            const char* faceName = GetHeroName(playerPos);
            HeroPix[face]->Draw(0, 0, HeroPix[0]->GetWidth(),
                HeroPix[0]->GetHeight(), gpWindowManager->screenBitmap,
                252, position * 50 + 130, false);
            tinyFont->DrawBoundedString(faceName,
                gpWindowManager->screenBitmap, 240, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        }
        left = GetWidget(playerPos + 247);
        rite = GetWidget(playerPos + 255);
        int agr = pPlayer->m_startBonusIndex;
        int sprite;
        switch (agr) {
        case NEW_MAP_BONUS_ARTIFACT:
            sprite = 9;
            break;
        case NEW_MAP_BONUS_GOLD:
            sprite = 8;
            break;
        case NEW_MAP_BONUS_RESOURCE:
            if (townType == TOWN_CONFLUX)
                sprite = 3;
            else if (townType != -1)
                sprite = townType;
            else {
                pPlayer->m_startBonusIndex = NEW_MAP_BONUS_RANDOM;
                agr = NEW_MAP_BONUS_RANDOM;
                sprite = 10;
            }
            break;
        case NEW_MAP_BONUS_RANDOM:
            sprite = 10;
            break;
        }
        if (agr == NEW_MAP_BONUS_RANDOM)
            tinyFont->DrawBoundedString(GameText->GetText(GENERAL_TEXT_RANDOM_HERO),
                gpWindowManager->screenBitmap, 316, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        else
            tinyFont->DrawBoundedString(AGRText[agr],
                gpWindowManager->screenBitmap, 316, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        Resource->Draw(0, sprite, 0, 0, Resource->GetWidth(),
            Resource->GetHeight(), gpWindowManager->screenBitmap, 328,
            position * 50 + 130, false, true);
        bool hasTown = true;
        if (townType == -1)
            hasTown = false;
        if (GetThisPlayerGamePos() == playerPos
                || (IsHost()
                    && !pPlayer->IsHuman()
                    && (CanChooseTown(playerPos) || hasTown != 0))
                || iMPNetProtocol == MP_HOTSEAT) {
            left->enable(true);
            rite->enable(true);
            left->show();
            rite->show();
            left->Draw();
            rite->Draw();
        } else {
            left->enable(false);
            rite->enable(false);
            left->hide();
            rite->hide();
        }
    }
    widget* w = GetWidget(playerPos + 345);
    w->show();
    w->Draw();
    if (!IsMultiPlayer())
        GetWidget(playerPos + 353)->Draw();
    if (update)
        gpWindowManager->UpdateScreen(13, position * 50 + 127, 382, 54);
}

// The first byte is setup.playerPos; the second PC-only veto is the
// game's per-seat disabled byte when the network header mode is active.
inline int TSingleSelectionWindow::CalcPosition(int playerPos)
{
    int nextColor = 0;
    for (int i = 0; i < playerPos; ++i) {
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;
        if (loadMode && gpGame->playerDead[i])
            continue;
        ++nextColor;
    }
    return nextColor;
}

bool TSingleSelectionWindow::OnBadVersionMsg(CNetMsg* pNetMsg)
{
    CBadVersionMsg* pMsg = static_cast<CBadVersionMsg*>(pNetMsg);
    RemoteCleanup();
    sprintf(gText, pMsg->m_errText, gameVersion, pMsg->m_version);
    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, 20000, -1, -1, 0, -1, 0, -1, 0,
                 -1, 0);
    return true;
}

void TSingleSelectionWindow::OnDeleteFile()
{
    if (SelectionHeaders.size() == 0)
        return;
    if (gbRemoteOn && !saveGameMode)
        return;
    if (!loadMode && !saveGameMode)
        return;
    char* fileName = SelectionHeaders[currentMap].m_setup.cFilename;
    sprintf(gText, GameText->GetText(GENERAL_TEXT_DELETE_SAVE_PROMPT_FORMAT), fileName);
    NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                 -1, 0);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
        return;
    chdir("games");
    DeleteFileA(fileName);
    chdir("..");
    int i = 0;
    while (static_cast<unsigned int>(i) < m_fileHeaders.size()) {
        if (strcmp(m_fileHeaders[i].m_setup.cFilename, fileName) == 0)
            break;
        ++i;
    }
    SelectionHeaders.erase(SelectionHeaders.begin() + currentMap);
    m_fileHeaders.erase(m_fileHeaders.begin() + i);
    fileSlider->SetResolution(SelectionHeaders.size() - g_scenarioListVisibleRows + 1);
    if (SelectionHeaders.size() != 0) {
        SortMaps(SORT_MAPS_BY_VERSION, true, true);
        SetCurrentMap(0, true);
    } else {
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        SetCurrentMap(-1, true);
    }
}

// DoModal's update callback: forwards to TSingleSelectionWindow::Update.
static int Update(message& msg)
{
    return g_singleSelectionWindow->Update();
}

inline CSingleSelectionNetMsgHandler::CSingleSelectionNetMsgHandler()
{
    m_wasCompressed = false;
}

CNetMsg* CSingleSelectionNetMsgHandler::CheckHandleNet(bool inPopup, bool* msgReceived)
{
    CNetMsg* pNetMsg = GetRemoteData(false, &m_wasCompressed);
    if (!pNetMsg)
        return NULL;
    return HandleNetMsg(pNetMsg);
}

CNetMsg* CSingleSelectionNetMsgHandler::HandleNetMsg(CNetMsg* pNetMsg)
{
    CNetMsg* pMsg;
    switch (pNetMsg->m_subType) {
    case RS_REQUEST_HERO_FACE:
        g_singleSelectionWindow->OnRequestHeroFaceMsg(pNetMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_TOWN_UPDATE:
        g_singleSelectionWindow->OnTownUpdateMsg(pNetMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_SETAGR:
        g_singleSelectionWindow->OnSetAGRMsg(pNetMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_REQUEST_HERO_FACE_REPLY:
        g_singleSelectionWindow->OnRequestHeroFaceReplyMsg(pNetMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_CHAT_MSG:
        g_singleSelectionWindow->ReceiveChat(
            pNetMsg->m_dpidFrom, static_cast<CChatMsg*>(pNetMsg)->m_sMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_SETUP_PING:
        g_singleSelectionWindow->OnPingMsg(pNetMsg);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_SETUP_PING_RESPONSE:
        g_singleSelectionWindow->OnPingResponseMsg(pNetMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    default:
        if (m_wasCompressed)
            DestroyMsg(pNetMsg);
        return NULL;
    }
}

TSingleSelectionWindow::~TSingleSelectionWindow()
{
    int i;

    if (!loadMode && !saveGameMode && gbRemoteOn && pDPlay)
        pDPlay->SetNetMsgHandler(NULL);

    delete flagBack;

    for (i = 0; i < kNumPlayers; ++i) {
        ResourceManager::Dispose(Panels[i]);
        ResourceManager::Dispose(Flags[i]);
    }

    ResourceManager::Dispose(Resource);
    for (unsigned int portrait = 0; portrait < kNumHeroPortraits + 1; ++portrait) {
        if (HeroPix[portrait])
            ResourceManager::Dispose(HeroPix[portrait]);
    }

    ResourceManager::Dispose(TownPix);
    ResourceManager::Dispose(LossIcon);
    ResourceManager::Dispose(VictoryIcon);
    ResourceManager::Dispose(m_versionIcon);
    ResourceManager::Dispose(randomTown);
    ResourceManager::Dispose(randomHero);
    ResourceManager::Dispose(noHero);
    ResourceManager::Dispose(heroSpecificAbility);

    if (pNewPlayerUpdateMan) {
        delete pNewPlayerUpdateMan;
        pNewPlayerUpdateMan = NULL;
    }

    g_singleSelectionWindow = NULL;
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }

    if (saveGameMode) {
        BackupGameHeaders(gpGame, saveHeader);
        delete saveHeader;
        saveHeader = NULL;
    }

    if (!saveGameMode)
        ResourceManager::del_Spr_from_Cache();
}

// It seats the player, recomputes the shared game-context level through the
// same feature-bitset intersection GetPlayerCount runs, and when that level
// MOVES it rebuilds the filtered setup, re-gates the advanced pane against
// the new level, and - when the level drops to zero - walks the eight map
// slots and clears every seat still holding the ninth (Conflux) alignment.
void TSingleSelectionWindow::SetNewPlayerSlot(CNetPlayerInfo* playerInfo)
{
    netPlayerHandler.AddNewPlayer(playerInfo);

    int level = getCommonGameVersion();
    if (level == m_commonGameContext)
        return;

    m_commonGameContext = level;
    if (m_randomMapSelected)
        rebuildRandomMapPlayerSetup();
    if (!inAdvancedOptions)
        return;

    if (loadMode) {
        int savedGameVersion = m_currentHeader->m_saved.m_gameVersion;
        if (!g_gameContextFeatures[m_commonGameContext][
                savedGameVersion == GAME_VERSION_SOD ? 2 :
                savedGameVersion == GAME_VERSION_AB])
            TurnOffAdvancedOptions();
        return;
    }

    if (!m_randomMapSelected) {
        int mapVersion = gpGame->sMapHeader.iVersion;
        if (!g_gameContextFeatures[m_commonGameContext][
                mapVersion > MAP_FORMAT_ARMAGEDDONS_BLADE ? 2 :
                mapVersion > MAP_FORMAT_RESTORATION_OF_ERATHIA])
            TurnOffAdvancedOptions();
    }
    if (!inAdvancedOptions)
        return;
    if (m_commonGameContext != 0)
        return;

    for (int i = 0; i < kNumPlayers; i++) {
        if (gpGame->sSetup.playerPos[i] >= 0) {
            CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
            if (!player)
                player = netPlayerHandler.GetCompPlayerInPos(i);
            if (player && GetDisplayTown(i) == TOWN_CONFLUX) {
                player->m_townIndex = eTownNeutral;
                UpdateTown(i, (TTownType)player->m_townIndex, false);
            }
        }
    }
}

void TSingleSelectionWindow::removePlayer(unsigned long dpid)
{
    netPlayerHandler.DeletePlayer(dpid);
    m_commonGameContext = getCommonGameVersion();
}

int TSingleSelectionWindow::getCommonGameVersion()
{
    std::bitset<4> features = ~std::bitset<4>();
    CNetPlayerHandlerPlayer* player = netPlayerHandler.m_humanPlayers;
    for (int i = kNumPlayers; i != 0; i--, player++) {
        if (player->dpid)
            features &= g_gameContextFeatures[player->m_version];
    }

    int level = 3;
    while (!features[level])
        level--;
    return level;
}

// ---------------------------------------------------------------------------
// SortMaps' six column comparators.

// The two text comparators share one shape.

inline bool TSortMapsByName::operator()(const GameSelectionHeadersStruct& a,
                                 const GameSelectionHeadersStruct& b) const
{
    const char* sa = a.m_title;
    const char* sb = b.m_title;
    char nameA[256] = " ";
    char nameB[256] = " ";

    if (m_isNet) {
        sa = a.m_setup.cFilename;
        sb = b.m_setup.cFilename;
        if (strnicmp(sa, "AUTOSAVE.", 9) == 0) {
            strcat(nameA, sa);
            sa = nameA;
        }
        if (strnicmp(sb, "AUTOSAVE.", 9) == 0) {
            strcat(nameB, sb);
            sb = nameB;
        }
    }

    if (m_direction)
        return strcmpi(sb, sa) < 0;
    return strcmpi(sa, sb) < 0;
}

bool TSortMapsByPlayers::operator()(const GameSelectionHeadersStruct& a,
                                    const GameSelectionHeadersStruct& b) const
{
    int rankA = a.m_header.numPlayers * 10 + a.m_header.maxNumHumanPlayers;
    int rankB = b.m_header.numPlayers * 10 + b.m_header.maxNumHumanPlayers;

    if (m_direction)
        return rankB < rankA;
    return rankA < rankB;
}

bool TSortMapsByVersion::operator()(const GameSelectionHeadersStruct& a,
                                    const GameSelectionHeadersStruct& b) const
{
    if (a.m_header.iVersion == b.m_header.iVersion)
        return TSortMapsByName::operator()(a, b);

    if (m_direction)
        return b.m_header.iVersion < a.m_header.iVersion;
    return a.m_header.iVersion < b.m_header.iVersion;
}

bool TSortMapsBySize::operator()(const GameSelectionHeadersStruct& a,
                                 const GameSelectionHeadersStruct& b) const
{
    int sizeA = a.m_header.Size;
    int sizeB = b.m_header.Size;
    if (m_direction)
        return sizeB < sizeA;
    return sizeA < sizeB;
}

bool TSortMapsByVictory::operator()(const GameSelectionHeadersStruct& a,
                                    const GameSelectionHeadersStruct& b) const
{
    int typeA = a.m_header.m_victoryCondition.Type;
    int typeB = b.m_header.m_victoryCondition.Type;

    if (m_direction)
        return typeB < typeA;
    return typeA < typeB;
}

bool TSortMapsByLoss::operator()(const GameSelectionHeadersStruct& a,
                                 const GameSelectionHeadersStruct& b) const
{
    int typeA = a.m_header.m_lossCondition.Type;
    int typeB = b.m_header.m_lossCondition.Type;

    if (m_direction)
        return typeB < typeA;
    return typeA < typeB;
}

// ---------------------------------------------------------------------------
// The vector<GameSelectionHeadersStruct> machinery behind m_fileHeaders /
// m_randomMapHeaders / SelectionHeaders.

// The _Tree copy ctor NewSMapHeader's own copy calls for heroPlayerSetups.

// ---------------------------------------------------------------------------
// SortMaps' six std::sort instantiations, one family per SortMaps arm
// (BY_NAME, BY_PLAYERS, BY_VERSION, BY_SIZE, BY_VICTORY, BY_LOSS): _Sort_0,
// _Sort, _Median, _Unguarded_partition and _Unguarded_insert, beside the
// functors' operator()s.

// SortMaps arm 0
// SortMaps arm 1
// SortMaps arm 2
// SortMaps arm 3
// SortMaps arm 4
// SortMaps arm 5

// 1st call in _Sort

// 2nd call in _Sort
