#include "prefs.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "terrain.h"
#include "struct.h"
#include "textwdgt.h"
#include "gamecontext.h"
#include "savegame.h"
#include "era_input.h"
#include "era_none.h"
#include "era_profile.h"
#include "era_creature_bank.h"
#include "era_options_window.h"
#include "era_wallpaper.h"
#include "era_generation.h"
#include "era_window.h"
#include "era_lang.h"
#include "era_maps.h"
#include "era.h"
#include "game.h"
#include "map_io.h"
#include "remote.h"
#include "netmsg.h"
#include "singleselectionwindow.h"
#include "button.h"

#include <algorithm>
#include <bitset>
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "advmgr.h"
#include "armygrp.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "border.h"
#include "csprite.h"
#include "font.h"
#include "gametypewindow.h"
#include "global.h"
#include "herotraits.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "language.h"
#include "message.h"
#include "misc.h"
#include "owntext.h"
#include "mousemgr.h"
#include "netgame.h"
#include "newgame.h"
#include "original_sort.h"
#include "playercount.h"
#include "progress_bar.h"
#include "rmg_request.h"
#include "singleselectionpopups.h"
#include "slider.h"
#include "soundmgr.h"
#include "text.h"
#include "text_compare.h"
#include "textntry.h"
#include "textscroller.h"
#include "townmgr.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"
#include "Platform/Input.h"
#include "Platform/Thread.h"
#include "Platform/Folder.h"
#include "Platform/OpenFile.h"

static char g_mapFileName[260] = "Arrogance.h3m";

// The save field starts with the last filename, stripped of its extension.
char lastSaveName[260] = "NEWGAME.gm1";

char saved_game_filename[GAME_PATH_SIZE];

// The selection and scenario panels show the same difficulty percentages.
u32 difficultyRating[GAME_DIFFICULTY_COUNT] = {
    80, 100, 130, 160, 200
};
i32 lastDiff = GAME_DIFFICULTY_NORMAL;
// GetFileSpecNbr selects the search pattern for the current game mode.
const char* fileSpec[5] = {
    "*.h3m",
    "*.gm?",
    "*.cgm",
    "*.tut",
    "*.tgm"
};

// DoDialogDraw uses this message pump alongside HeroWindowHandler.
static i32 Update(message& msg);

static std::string getRandomMapName();

const char* GetResourceBonusCaption(TTownType townType)
{
    switch (townType) {
    case eTownRampart:
        return (*GameText)[GENERAL_TEXT_RESOURCE_BONUS_RAMPART_CAPTION];
    case eTownTower:
        return (*GameText)[GENERAL_TEXT_RESOURCE_BONUS_TOWER_CAPTION];
    case eTownInferno:
    case eTownConflux:
        return (*GameText)[GENERAL_TEXT_RESOURCE_BONUS_INFERNO_CAPTION];
    case eTownDungeon:
        return (*GameText)[GENERAL_TEXT_RESOURCE_BONUS_DUNGEON_CAPTION];
    default:
        return (*GameText)[GENERAL_TEXT_RESOURCE_BONUS_DEFAULT_CAPTION];
    }
}

const char* GetResourceBonusDescription(TTownType townType)
{
    switch (townType) {
    case eTownRampart:
        return (*GameText)[GENERAL_TEXT_RESOURCE_BONUS_RAMPART_DESCRIPTION];
    case eTownTower:
        return (*GameText)[GENERAL_TEXT_RESOURCE_BONUS_TOWER_DESCRIPTION];
    case eTownInferno:
    case eTownConflux:
        return (*GameText)[GENERAL_TEXT_RESOURCE_BONUS_INFERNO_DESCRIPTION];
    case eTownDungeon:
        return (*GameText)[GENERAL_TEXT_RESOURCE_BONUS_DUNGEON_DESCRIPTION];
    default:
        return (*GameText)[GENERAL_TEXT_RESOURCE_BONUS_DEFAULT_DESCRIPTION];
    }
}

// The random map generator displays this progress dialog while it runs.
class type_map_creation_bar : public type_progress_bar {
public:
    std::vector<widget*> m_widgets;
    heroWindow* m_window;
    CSprite* m_barSprite;
    // Skip repaints until the position changes by at least 1/256.
    i32 m_drawnPosition;

    type_map_creation_bar(i32 totalSteps);
    virtual ~type_map_creation_bar();
    virtual void set_max_value(i32 totalSteps);
    virtual void increment(i32 amount);
    void draw();
};

type_map_creation_bar::type_map_creation_bar(i32 totalSteps)
    : type_progress_bar(totalSteps)
{
    m_barSprite = ResourceManager::GetSprite(
        "loadprog.def");
    m_drawnPosition = 0;
    m_window = new TDialogBox(240, 236, 320, 128,
        heroWindow::SAVEBACK | heroWindow::DROP_SHADOW);

    textWidget* captionWidget;
    const char* caption = (*GameText)[GENERAL_TEXT_CREATING_MAP];
    i32 captionX;
    i32 captionWidth = medFont->get_string_width(caption);
    captionX = (m_window->width - captionWidth) / 2;
    captionWidget = new textWidget(
        captionX, 30, captionWidth, 20, caption,
        "medfont.fnt",
        font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED);
    m_widgets.push_back(captionWidget);

    for (u32 i = 0; i < m_widgets.size(); i++)
        m_window->AddWidget(m_widgets[i], APPEND_PRIORITY);
    gpWindowManager->AddWindow(m_window, APPEND_PRIORITY, true);
    draw();
    gpWindowManager->UpdateScreen();
}

type_map_creation_bar::~type_map_creation_bar()
{
    gpWindowManager->RemoveWindow(m_window);
    delete m_window;
    if (m_barSprite)
        ResourceManager::Dispose(m_barSprite);
    for (u32 i = 0; i < m_widgets.size(); i++)
        delete m_widgets[i];
}

void type_map_creation_bar::draw()
{
    i32 i;
    i32 position;
    i32 fullRow;

    if (!m_barSprite || m_steps <= 0)
        return;

    position = m_done * 256 / m_steps;
    fullRow = position / 16;
    if (position == m_drawnPosition)
        return;
    m_drawnPosition = position;
    position = position % 16;
    m_window->DrawWindow(false);

    for (i = 0; i < fullRow; i++) {
        m_barSprite->Draw(0, i, 0, 0, m_barSprite->GetWidth(), m_barSprite->GetHeight(),
                        gpWindowManager->screenBitmap,
                        i * 18 + m_window->x + 16, m_window->y + 0x3c,
                        false, false);
    }
    for (i = 0; i < position; i++) {
        m_barSprite->Draw(0, i, 0, 0, m_barSprite->GetWidth(), m_barSprite->GetHeight(),
                        gpWindowManager->screenBitmap,
                        i * 18 + m_window->x + 16, m_window->y + 0x50,
                        false, false);
    }

    gpWindowManager->UpdateScreen(m_window->x + 16, m_window->y + 60, 288, 16);
    gpWindowManager->UpdateScreen(m_window->x + 16, m_window->y + 80, 288, 16);
}

void type_map_creation_bar::set_max_value(i32 totalSteps)
{
    m_steps = totalSteps;
    draw();
}

void type_map_creation_bar::increment(i32 amount)
{
    m_done = min(m_done + amount, m_steps);
    draw();
}

// Whether there is a saved game of this name with the game mode's suffix.
bool SavedGameExists(char* filename)
{
    char path[GAME_PATH_SIZE];
    std::string leaf(filename);
    leaf += suffix;
    if (!Era::savePath(path, leaf.c_str()))
        return false;
    i32 file = platform::openDescriptor(path);
    if (file != -1) {
        platform::closeDescriptor(file);
        return true;
    }
    return false;
}

bool SaveValid(const char* filename)
{
    char tempText[100];
    bool exitFlag = false;

    // A filename inherited from the directory can exceed the editable
    // field. Never copy such a name into the fixed save and notice buffers.
    if (strlen(filename) > 61 && Era::installed())
        return false;

    // AfterWoG omits this estimate (0x5776F9). SaveGame still checks
    // the complete temporary file before it replaces an existing slot.
    if (!Era::plugins() && get_available_disk_space() < 0x100000) {
        NormalDialog((*GameText)[GENERAL_TEXT_INSUFFICIENT_SAVE_DISK_SPACE],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }
    memset(tempText, 0, sizeof(tempText));
    strcpy(tempText, filename);
    strtok(tempText, ".");
    if (strlen(tempText) != 0) {
        gpWindowManager->dialogReturn = DIALOG_RETURN_ACCEPT;
        if (SavedGameExists(tempText)) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_OVERWRITE_SAVE_PROMPT_FORMAT], tempText);
            NormalDialog(gText, NORMAL_DIALOG_YESNO);
        }
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
            strcpy(saved_game_filename, tempText);
            strcpy(lastSaveName, tempText);
            strcat(lastSaveName, suffix);
            exitFlag = true;
        }
    }
    return exitFlag;
}

i32 saveCurPlayer;
THeroID playerHeroFaces[kNumPlayers];
i32 ArtifactGoldResource[kNumPlayers];
textEntryWidget* tew[16];

// The campaign briefing borrows the live game headers. Copying out saves
// the current player separately and copying back restores it.
void BackupGameHeaders(game* dest, game* src)
{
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

// Show the empty save list notice once on the next pass through WindowHandler.
bool notifyNoSaved = false;
// SetHumanSlot checks the saved human seats before assigning open ones.
// game::Load restores this array from t_save_game_header::m_wasHuman.
i32 g_wasHuman[kNumPlayers] = {0};
// UpdateGameVars restores this snapshot when the save dialog has no
// current file. The campaign briefing borrows the same pointer.
game* saveHeader = NULL;
// The filename editor reduces the save list from eighteen rows to sixteen.
static i32 g_scenarioListVisibleRows = 0;

platform::Thread hMouseThread = NULL;
platform::Event hEndMouseThreadEvent = NULL;

u32 PLATFORM_CALL ProcessMouse(void* nothing)
{
    while (!platform::waitForEvent(hEndMouseThreadEvent, 41)) {
        if (bInShutDown)
            break;

        gpMouseManager->CheckUpdate();
    }
    platform::endWaitedThread(0);
    return 0;
}

void StartMouseThread()
{
    if (hMouseThread)
        return;

    gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
    hEndMouseThreadEvent = platform::createEvent(true, false);
    if (!hEndMouseThreadEvent)
        return;

    gpSoundManager->service_sounds();
    hMouseThread = platform::startWaitedThread(ProcessMouse, NULL);
    if (!hMouseThread) {
        platform::closeEvent(hEndMouseThreadEvent);
        hEndMouseThreadEvent = NULL;
    }
}

void StopMouseThread()
{
    if (!hMouseThread)
        return;

    platform::setEvent(hEndMouseThreadEvent);
    platform::waitForThread(hMouseThread);
    platform::closeThread(hMouseThread);
    hMouseThread = NULL;
    platform::closeEvent(hEndMouseThreadEvent);
    hEndMouseThreadEvent = NULL;
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
}

// The lobby sends the product version with its initial setup message.
void GetGameVersion(char* version)
{
    strcpy(version, szProductVersion);
}

static bool HasNonRandomHero(i32 gamePos)
{
    NewSMapHeader* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    return slotAtt->nonRandomHeroId != eHeroNone;
}

static bool HasRandomHero(i32 gamePos)
{
    NewSMapHeader* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    return slotAtt->hasRandomHero || slotAtt->GenerateHero;
}

bool GameSelectionHeadersStruct::read(TAbstractFile* infile)
{
    m_header.Load(infile, game::SavedGameVersion);
    infile->read(&m_setup, sizeof(m_setup));
    infile->read(&m_wasHuman, sizeof(m_wasHuman));
    infile->read(&m_heroAvailability, sizeof(m_heroAvailability));
    infile->read(&m_title, sizeof(m_title));
    infile->read(&m_description, sizeof(m_description));
    infile->read(&m_fileTime, sizeof(m_fileTime));
    return !m_saved.load(infile);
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
    return !m_saved.save(outfile);
}

TMapOfText GameSelectionHeadersStruct::get_map() const
{
    TMapOfText map = language::MapOfFile(m_setup.m_path, m_setup.cFilename);
    return map.file.empty() ? m_saved.get_map() : map;
}

// Whether kept is what the list keeps of original.
static bool keeps(const char* kept, const MapText& original)
{
    return *kept && strncmp(kept, original.original().c_str(), strlen(kept)) == 0;
}

const char* GameSelectionHeadersStruct::get_title() const
{
    return keeps(m_title, m_header.Name) ? m_header.Name.shown(MAP_TEXT_NAME, get_map())
                                         : m_title;
}

const char* GameSelectionHeadersStruct::get_description() const
{
    return keeps(m_description, m_header.Description)
        ? m_header.Description.shown(MAP_TEXT_DESCRIPTION, get_map()) : m_description;
}

// This animated dialog polls for a message from one player.
class CHostWaitDlg : public CAnimatedDlg {
public:

    CHostWaitDlg()
    {
        m_pNetMsg = NULL;
        m_waitForDPID = 0;
    }

    // Pick a creature from the original eight towns. Skip both devils.
    void Wait(u32 forWho, const char* text)
    {
        m_waitForDPID = forWho;
        SRand(GameTime::Get());
        i32 creature = SRandom(0, kNumAlignedCreatureTypes - 1);
        while (creature == eCreatureArchDevil || creature == eCreatureDevil)
            creature = SRandom(0, kNumAlignedCreatureTypes - 1);
        Setup(text, medFont,
              akCreatureTypeTraits[creature].m_sprite_name, cs_walk);
        DoModal(false);
    }

    virtual i32 handle_message(message& msg)
    {
        i32 ret = CAnimatedDlg::handle_message(msg);
        m_pNetMsg = GetRemoteData(true, NULL);
        if (m_pNetMsg && m_pNetMsg->m_dpidFrom == m_waitForDPID)
            return ExitDialog(msg);
        return ret;
    }

    CNetMsg* m_pNetMsg;
    u32 m_waitForDPID;
};

// These lobby messages start with a 20-byte CNetMsg header. The launch
// notice consists of the header alone.
class CLaunchingGameMsg : public CNetMsg {
public:

    CLaunchingGameMsg()
        : CNetMsg(RS_LAUNCHING_GAME, sizeof(CLaunchingGameMsg))
    {
    }
};

// Start the header transfer with the map count and the load flag.
// The extended form also carries the sender's version in 20 bytes.
class CGameHeaderInfoInitMsg : public CNetMsg {
public:
    u32 m_numMaps;
    bool m_loadGameMode;

    CGameHeaderInfoInitMsg(u32 numMaps,
                           bool loadGameMode,
                           u32 msgSize)
        : CNetMsg(RS_GAME_HEADER_INFO_INIT, msgSize)
    {
        m_numMaps = numMaps;
        m_loadGameMode = loadGameMode;
    }
};

class CGameHeaderInfoInitMsgEx : public CGameHeaderInfoInitMsg {
public:
    char m_version[LOBBY_VERSION_SIZE];

    CGameHeaderInfoInitMsgEx(char* version, u32 numMaps,
                             bool loadGameMode)
        : CGameHeaderInfoInitMsg(numMaps, loadGameMode,
                                 sizeof(CGameHeaderInfoInitMsgEx))
    {
        memset(m_version, 0, sizeof(m_version));
        strncpy(m_version, version, sizeof(m_version) - 1);
    }
};

// A reply supplies one missing header, its list and the row in that list.
class CGameHeaderInfoMsg : public t_complex_net_message {
public:
    bool m_randomMapList;
    i32 m_nbr;
    GameSelectionHeadersStruct m_headerInfo;

    CGameHeaderInfoMsg() {}

    CGameHeaderInfoMsg(
        bool randomMapList, i32 headerNbr, GameSelectionHeadersStruct* pHeader)
        : t_complex_net_message(RS_GAME_HEADER_INFO)
    {
        m_randomMapList = randomMapList;
        m_nbr = headerNbr;
        m_headerInfo = *pHeader;
    }

    virtual bool read(TAbstractFile* infile);
    virtual bool write(TAbstractFile* outfile);
};

class CGameHeaderInfoEndMsg : public CNetMsg {
public:
    CGameHeaderInfoEndMsg()
        : CNetMsg(RS_GAME_HEADER_INFO_END, sizeof(CGameHeaderInfoEndMsg))
    {
    }
};

class CNewSetupInfoMsg : public CNetMsg {
public:
    SGameSetupOptions m_gameSetupOptions;
    bool m_randomMapSelected;
    // SendSetupInfo copies all eight generator settings from the window.
    i32 m_mapSize;
    i32 m_mapLevels;
    i32 m_humanPlayerCount;
    i32 m_humanTeamCount;
    i32 m_computerPlayerCount;
    i32 m_computerTeamCount;
    i32 m_waterContent;
    i32 m_monsterStrength;

    CNewSetupInfoMsg(SGameSetupOptions* pGameSetupOptions)
        : CNetMsg(RS_NEW_SETUP_INFO, sizeof(CNewSetupInfoMsg))
    {
        m_gameSetupOptions = *pGameSetupOptions;
    }
};

class CScrollMsg : public CNetMsg {
public:
    i32 m_currentMap;
    i32 m_currentIndex;

    // SetCurrentMap broadcasts both row indices together.
    CScrollMsg(i32 map, i32 index)
        : CNetMsg(RS_SCROLL, sizeof(CScrollMsg))
    {
        m_currentMap = map;
        m_currentIndex = index;
    }
};

// Send the selected map header as a single complex message.
class CNewMapHeaderInfoMsg : public t_complex_net_message {
public:
    NewSMapHeader m_mapHeader;

    CNewMapHeaderInfoMsg() {}

    CNewMapHeaderInfoMsg(NewSMapHeader* pMapHeader)
        : t_complex_net_message(RS_NEW_MAP_HEADER_INFO)
    {
        m_mapHeader = *pMapHeader;
    }

    virtual bool read(TAbstractFile* infile);
    virtual bool write(TAbstractFile* outfile);
};

// Send the filename, starting towns and timestamp for one map to the
// joining player. The list selector distinguishes saved random maps.
class CMapFileNameMsg : public CNetMsg {
public:
    bool m_randomMapList;
    i32 m_nbr;
    char m_mapFileName[64];
    TTownType m_townType[kNumPlayers];
    FileTime m_fileTime;

    CMapFileNameMsg(bool randomMapList, i32 nbr, char* fileName,
                    TTownType* townType, FileTime fileTime)
        : CNetMsg(RS_MAP_FILE_NAME, sizeof(CMapFileNameMsg))
    {
        m_randomMapList = randomMapList;
        m_nbr = nbr;
        strncpy(m_mapFileName, fileName, 0x3c);
        m_fileTime = fileTime;
        memcpy(m_townType, townType, sizeof(m_townType));
    }
};

class CMapHeaderRequestMsg : public CNetMsg {
public:
    bool m_randomMapList;
    i32 m_nbr;

    CMapHeaderRequestMsg(bool randomMapList, i32 nbr)
        : CNetMsg(RS_MAP_HEADER_REQUEST, sizeof(CMapHeaderRequestMsg))
    {
        m_nbr = nbr;
        m_randomMapList = randomMapList;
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

// The host and the joining player use the same numbers for sort columns.
enum ESortMapsColumn {
    SORT_MAPS_BY_NAME = 0,
    SORT_MAPS_BY_SIZE = 1,
    SORT_MAPS_BY_VERSION = 2,
    SORT_MAPS_BY_PLAYERS = 3,
    SORT_MAPS_BY_VICTORY = 4,
    SORT_MAPS_BY_LOSS = 5
};

class CSortMapsMsg : public CNetMsg {
public:
    i32 m_how;
    i32 m_direction;

    CSortMapsMsg(i32 how, i32 direction)
        : CNetMsg(RS_SORT_MAPS, sizeof(CSortMapsMsg))
    {
        m_how = how;
        m_direction = direction;
    }
};

class CSetFilterMsg : public CNetMsg {
public:
    i32 m_filterSize;

    CSetFilterMsg(i32 size)
        : CNetMsg(RS_SET_FILTER, sizeof(CSetFilterMsg))
    {
        m_filterSize = size;
    }
};

class CRequestHeroFaceMsg : public CNetMsg {
public:
    i32 m_which;

    CRequestHeroFaceMsg(i32 which)
        : CNetMsg(RS_REQUEST_HERO_FACE, sizeof(CRequestHeroFaceMsg))
    {
        m_which = which;
    }
};

class CRequestHeroFaceReplyMsg : public CNetMsg {
public:
    i32 m_pos;
    i32 m_heroFace;

    CRequestHeroFaceReplyMsg(i32 pos, i32 face)
        : CNetMsg(RS_REQUEST_HERO_FACE_REPLY,
                  sizeof(CRequestHeroFaceReplyMsg))
    {
        m_pos = pos;
        m_heroFace = face;
    }
};

class CSetAGRMsg : public CNetMsg {
public:
    i32 m_gamePos;
    i32 m_agr;

    CSetAGRMsg(i32 gamePos, i32 agr)
        : CNetMsg(RS_SETAGR, sizeof(CSetAGRMsg))
    {
        m_gamePos = gamePos;
        m_agr = agr;
    }
};

class CNewHostMsg : public CNetMsg {
public:
    u32 m_dpidHost;

    CNewHostMsg(u32 dpidNewHost)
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
                        CNetPlayerHandlerPlayer* pCompPlayers)
        : CNetMsg(RS_UPDATE_PLAYER_POS, sizeof(CUpdatePlayerPosMsg))
    {
        memcpy(m_netPlayer, pNetPlayers, sizeof(m_netPlayer));
        memcpy(m_compPlayer, pCompPlayers, sizeof(m_compPlayer));
    }
};

class CClickMsg : public CNetMsg {
public:
    i32 m_widgetId;

    CClickMsg(i32 widgetId)
        : CNetMsg(RS_CLICK, sizeof(CClickMsg))
    {
        m_widgetId = widgetId;
    }
};

class CTownUpdateMsg : public CNetMsg {
public:
    i32 m_gamePos;
    TTownType m_town;

    CTownUpdateMsg(i32 gamePos, TTownType town)
        : CNetMsg(RS_TOWN_UPDATE, sizeof(CTownUpdateMsg))
    {
        m_gamePos = gamePos;
        m_town = town;
    }
};

// The player record carries the installed expansions. The separate
// version string lets the host check compatibility with this game.
class CNewPlayerMsg : public CNetMsg {
public:
    CNetPlayerInfo m_playerInfo;
    char m_version[LOBBY_VERSION_SIZE];

    CNewPlayerMsg(CNetPlayerInfo* pPlayerInfo, char* version)
        : CNetMsg(RS_NEW_PLAYER, sizeof(CNewPlayerMsg))
    {
        m_playerInfo = *pPlayerInfo;
        strncpy(m_version, version, sizeof(m_version));
    }
};

// Announce how many generated maps the host will send. The ordinary
// header opener also carries the game mode and version.
class t_random_map_list_msg : public CNetMsg {
public:
    u32 m_numMaps;

    t_random_map_list_msg(u32 numMaps)
        : CNetMsg(RS_RANDOM_MAP_HEADER_INFO_INIT,
                  sizeof(t_random_map_list_msg))
    {
        m_numMaps = numMaps;
    }
};

// A host sends only the header when generation begins.
class t_generating_map_message : public CNetMsg {
public:
    t_generating_map_message()
        : CNetMsg(RS_RANDOM_MAP_GENERATING, sizeof(t_generating_map_message))
    {
    }
};

bool CGameHeaderInfoMsg::read(TAbstractFile* infile)
{
    m_randomMapList = read_char(infile) != 0;
    m_nbr = read_long(infile);
    return m_headerInfo.read(infile);
}

bool CGameHeaderInfoMsg::write(TAbstractFile* outfile)
{
    write_char(outfile, m_randomMapList);
    write_long(outfile, m_nbr);
    return m_headerInfo.write(outfile);
}

bool CNewMapHeaderInfoMsg::read(TAbstractFile* infile)
{
    return !m_mapHeader.Load(infile, game::SavedGameVersion);
}

bool CNewMapHeaderInfoMsg::write(TAbstractFile* outfile)
{
    return !m_mapHeader.Save(outfile);
}

// Row zero describes the standard victory or loss (type -1). The game
// has two more victory conditions than the editor offers.
enum {
    kNumVictoryDescriptions = eVCSurviveTime - eVCNone + 1,
    kNumLossDescriptions = eLCTimeExpires - eLCNone + 1
};

// The selection and scenario panels cache these fixed prefixes of the
// victory, loss and duration text resources.
TTextResource* VCDescriptions;
const char* VictoryText[kNumVictoryDescriptions];
TTextResource* LCDescriptions;
const char* LossText[kNumLossDescriptions];
// CScenarioInfoDlg also reads TurnDurations.
const TTextResource* TurnDurationText;
const char* TurnDurations[TURN_DURATION_COUNT];
// Button and flag filenames use these eight letters without a terminator.
static const char g_playerColorLetters[kNumPlayers] = {
    'r', 'b', 'y', 'g', 'o', 'p', 't', 's'
};
// The last slider setting, zero minutes, means unlimited time.
static const u32 g_turnDurationMinutes[TURN_DURATION_COUNT] = {
    1, 2, 4, 6, 8, 10, 15, 20, 25, 30, 0
};

// Callbacks and network handlers need the current window while it is open.
static TSingleSelectionWindow* g_scenarioSelectionWindow;

// A campaign selection forces unlimited turn duration after transfer.
bool campaignMode;

class CBadVersionMsg : public CNetMsg {
public:
    char m_version[LOBBY_VERSION_SIZE];
    char m_errText[80];  // format string for the local and remote versions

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
    for (i32 x = 0; x < kNumVictoryDescriptions; x++)
        VictoryText[x] = VCDescriptions->GetText(x);
    return true;
}

bool InitializeLCDescriptions()
{
    LCDescriptions = ResourceManager::GetText(
        "lcdesc.txt");
    if (!LCDescriptions)
        return false;
    for (i32 x = 0; x < kNumLossDescriptions; x++)
        LossText[x] = LCDescriptions->GetText(x);
    return true;
}

bool InitializeTurnDurationText()
{
    TurnDurationText = ResourceManager::GetText(
        "turndur.txt");
    if (!TurnDurationText)
        return false;
    for (i32 x = 0; x < TURN_DURATION_COUNT; x++)
        TurnDurations[x] = TurnDurationText->GetText(x);
    return true;
}

// In the save and load dialogs, compare filenames instead of map titles.
// The version column uses the same comparison to break ties.
namespace {
class f_victory_compare {
    bool m_direction;

public:
    f_victory_compare(bool dir) { m_direction = dir; }

    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b)
    {
        i32 typeA = a.m_header.m_victoryCondition.Type;
        i32 typeB = b.m_header.m_victoryCondition.Type;

        if (m_direction)
            return typeB < typeA;
        return typeA < typeB;
    }
};

class f_loss_compare {
    bool m_direction;

public:
    f_loss_compare(bool dir) { m_direction = dir; }

    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b)
    {
        i32 typeA = a.m_header.m_lossCondition.Type;
        i32 typeB = b.m_header.m_lossCondition.Type;

        if (m_direction)
            return typeB < typeA;
        return typeA < typeB;
    }
};

class f_size_compare {
    bool m_direction;

public:
    f_size_compare(bool dir) { m_direction = dir; }

    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b)
    {
        i32 sizeA = a.m_header.Size;
        i32 sizeB = b.m_header.Size;
        if (m_direction)
            return sizeB < sizeA;
        return sizeA < sizeB;
    }
};

class f_number_compare {
    bool m_direction;

public:
    f_number_compare(bool dir) { m_direction = dir; }

    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b)
    {
        i32 rankA = a.m_header.numPlayers * 10 + a.m_header.maxNumHumanPlayers;
        i32 rankB = b.m_header.numPlayers * 10 + b.m_header.maxNumHumanPlayers;

        if (m_direction)
            return rankB < rankA;
        return rankA < rankB;
    }
};

// Prefix autosave filenames with a space so they sort first in ascending order.
class f_alpha_compare {
protected:
    bool m_direction;
    bool m_byFileName;

public:
    f_alpha_compare(bool dir, bool byFileName)
    {
        m_direction = dir;
        m_byFileName = byFileName;
    }

    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b)
    {
        // The players of a network game name a scenario by its place in the list,
        // which must not depend on their languages.
        const char* sa = gbRemoteOn ? a.m_title : a.get_title();
        const char* sb = gbRemoteOn ? b.m_title : b.get_title();
        char nameA[256] = " ";
        char nameB[256] = " ";

        if (m_byFileName) {
            sa = a.m_setup.cFilename;
            sb = b.m_setup.cFilename;
            if (compareIgnoringCase(sa, "AUTOSAVE.", 9) == 0) {
                strcat(nameA, sa);
                sa = nameA;
            }
            if (compareIgnoringCase(sb, "AUTOSAVE.", 9) == 0) {
                strcat(nameB, sb);
                sb = nameB;
            }
        }

        if (m_direction)
            return compareIgnoringCase(sb, sa) < 0;
        return compareIgnoringCase(sa, sb) < 0;
    }
};

class f_version_compare : public f_alpha_compare {
public:
    f_version_compare(bool dir, bool byFileName)
        : f_alpha_compare(dir, byFileName)
    {
    }

    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b)
    {
        if (a.m_header.iVersion == b.m_header.iVersion)
            return f_alpha_compare::operator()(a, b);

        if (m_direction)
            return b.m_header.iVersion < a.m_header.iVersion;
        return a.m_header.iVersion < b.m_header.iVersion;
    }
};
}  // namespace

static void SliderChatWindow(i32 state, heroWindow* parent_window)
{
    g_scenarioSelectionWindow->OnChatWindowSlider(state);
}

static void SliderDuration(i32 state, heroWindow* parent_window)
{
    g_scenarioSelectionWindow->OnDurationSlider(state);
}

static void SliderFileMenu(i32 state, heroWindow* parent_window)
{
    g_scenarioSelectionWindow->OnFileMenuSlider(state);
}

CNetPlayerHandler::CNetPlayerHandler()
{
    m_playersCount = 0;
    m_playerPos = NO_PLAYER_SEAT;
    m_unused = -1;
    m_assignedPos = NO_PLAYER_SEAT;
    for (i32 i = 0; i < kNumPlayers; ++i) {
        m_humanPlayers[i].m_netPos = i;
        strcpy(m_computerPlayers[i].sName, (*GameText)[GENERAL_TEXT_DEFAULT_PLAYER_NAME]);
    }
}

bool CNetPlayerHandler::SetNextPlayer(i32 pos)
{
    CNetPlayerHandlerPlayer* pPlayer = GetPlayerInPos(pos);

    i32 start = GetUnassignedPlayerPos();
    if (start == NO_NET_PLAYER)
        start = 0;

    if (pPlayer) {
        start = pPlayer->m_netPos + 1;
        pPlayer->m_playerPos = NO_PLAYER_SEAT;
    }

    if (pos == m_playerPos) {
        if (m_assignedPos != NO_PLAYER_SEAT) {
            pPlayer->m_playerPos = m_assignedPos;
            m_assignedPos = NO_PLAYER_SEAT;
        }
    } else {
        m_playerPos = pos;
        m_unused = -1;
        m_assignedPos = NO_PLAYER_SEAT;
    }

    if (start >= kNumPlayers) {
        pPlayer->m_playerPos = NO_PLAYER_SEAT;
        return true;
    }

    for (i32 i = start; i < kNumPlayers; ++i) {
        if (m_humanPlayers[i].IsHuman()) {
            m_assignedPos = m_humanPlayers[i].m_playerPos;
            m_humanPlayers[i].m_playerPos = pos;
            m_humanPlayers[i].m_heroIndex = DEFAULT_HERO_INDEX;
            m_humanPlayers[i].m_townType = eTownNeutral;
            return true;
        }
    }
    return true;
}

CNetPlayerHandlerPlayer* CNetPlayerHandler::GetPlayerInPos(i32 pos)
{
    for (i32 i = 0; i < kNumPlayers; ++i)
        if (m_humanPlayers[i].m_playerPos == pos)
            return &m_humanPlayers[i];
    return NULL;
}

CNetPlayerHandlerPlayer* CNetPlayerHandler::GetCompPlayerInPos(i32 pos)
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
    for (i32 i = 0; i < kNumPlayers; ++i) {
        if (m_humanPlayers[i].dpid == 0) {
            m_humanPlayers[i].Clear();
            strcpy(m_humanPlayers[i].sName, pNetPlayer->sName);
            m_humanPlayers[i].dpid = pNetPlayer->dpid;
            m_humanPlayers[i].m_installLevel = pNetPlayer->m_installLevel;
            return true;
        }
    }
    return false;
}

bool CNetPlayerHandler::DeletePlayer(u32 dpid)
{
    i32 netPos = GetNetPos(dpid);
    if (netPos == NO_NET_PLAYER)
        return false;

    m_humanPlayers[netPos].Clear();
    return true;
}

i32 CNetPlayerHandler::GetGamePos(u32 dpid)
{
    i32 netPos = GetNetPos(dpid);
    if (netPos == NO_NET_PLAYER)
        return NO_PLAYER_SEAT;
    return m_humanPlayers[netPos].m_playerPos;
}

bool CNetPlayerHandler::PlayerExists(u32 dpid)
{
    if (GetNetPos(dpid) != NO_NET_PLAYER)
        return true;
    return false;
}

CNetPlayerHandlerPlayer* CNetPlayerHandler::GetPlayer(u32 dpid)
{
    for (i32 i = 0; i < kNumPlayers; ++i)
        if (m_humanPlayers[i].dpid == dpid)
            return &m_humanPlayers[i];
    return NULL;
}

bool CNetPlayerHandler::IsFaceTaken(i32 face, i32 exclude)
{
    CNetPlayerHandlerPlayer* pPlayer;
    for (i32 i = 0; i < kNumPlayers; ++i) {
        if (i == exclude)
            continue;
        pPlayer = GetPlayerInPos(i);
        if (pPlayer && pPlayer->m_heroIndex != DEFAULT_HERO_INDEX) {
            if (pPlayer->m_availableHeroes[pPlayer->m_heroIndex] == face)
                return true;
        }
    }
    return false;
}

i32 CNetPlayerHandler::GetNetPos(u32 dpid)
{
    for (i32 i = 0; i < kNumPlayers; ++i)
        if (m_humanPlayers[i].dpid == dpid)
            return i;
    return NO_NET_PLAYER;
}

bool CNetPlayerHandler::SetComputer(i32 pos)
{
    CNetPlayerHandlerPlayer* pPlayer = GetPlayerInPos(pos);
    if (pPlayer)
        pPlayer->m_playerPos = NO_PLAYER_SEAT;
    return true;
}

i32 CNetPlayerHandler::GetUnassignedPlayerPos()
{
    for (i32 i = 0; i < kNumPlayers; ++i) {
        if (m_humanPlayers[i].IsHuman()
                && m_humanPlayers[i].m_playerPos == NO_PLAYER_SEAT)
            return i;
    }
    return NO_NET_PLAYER;
}

i32 CNetPlayerHandler::GetPlayerCount(bool assignedOnly)
{
    i32 count = 0;
    for (i32 i = 0; i < kNumPlayers; ++i) {
        if (m_humanPlayers[i].IsHuman()) {
            if (assignedOnly) {
                if (m_humanPlayers[i].m_playerPos != NO_PLAYER_SEAT)
                    ++count;
            } else {
                ++count;
            }
        }
    }
    return count;
}

class CNewPlayerUpdateProc {
public:
    enum { BATCH_SIZE = 5, BATCH_INTERVAL_MS = 75 };

    u32 m_dpid;
    i32 m_nextHeader;               // next row to send
    // Each pending request identifies both a list and a row.
    std::vector<t_map_header_request> m_requests;
    u32 m_lastSendTime;
    bool m_finished;  // the manager deletes finished transfers in Tick

    CNewPlayerUpdateProc(u32 dpid)
    {
        m_dpid = dpid;
        m_nextHeader = 0;
        m_finished = false;
        m_lastSendTime = 0;
    }

    virtual ~CNewPlayerUpdateProc() {}

    virtual void Go();
    virtual void Tick();

    bool IsFinished() { return m_finished; }

    void HeaderRequested(bool randomMapList, i32 headerNbr)
    {
        t_map_header_request req;
        req.m_randomMapList = randomMapList;
        req.m_number = headerNbr;
        m_requests.push_back(req);
    }

    void HeaderConfirmed()
    {
        m_finished = true;
        Finish();
    }

protected:
    // No argument supplies the %d. The release logger ignores the format string.
    void RequestConfirmation()
    {
        logFile.Log("Requesting confirmation: %d");
        CReqHeaderConfirmMsg request;
        TransmitRemoteDataDPID(&request, m_dpid, false, true);
    }

    void HandleRequests()
    {
        i32 count = m_requests.size();
        GameSelectionHeadersStruct* row;
        if (count == 0)
            return;
        for (i32 i = 0; i < count; ++i) {
            if (m_requests[i].m_randomMapList)
                row = &g_scenarioSelectionWindow->m_randomMapHeaders[m_requests[i].m_number];
            else
                row = &g_scenarioSelectionWindow->m_fileHeaders[m_requests[i].m_number];
            CGameHeaderInfoMsg msg(m_requests[i].m_randomMapList,
                                   m_requests[i].m_number, row);
            msg.transmit(m_dpid, true, true);
        }
        m_requests.clear();
    }

    virtual void Finish();
};

// The generated map list has its own count message and transfer sequence.
class t_map_list_update : public CNewPlayerUpdateProc {
public:
    t_map_list_update(u32 dpid)
        : CNewPlayerUpdateProc(dpid)
    {
    }

    virtual void Go();
    virtual void Tick();
    virtual void Finish();
};

void t_map_list_update::Go()
{
    t_random_map_list_msg msg(
        g_scenarioSelectionWindow->m_randomMapHeaders.size());
    TransmitRemoteDataDPID(&msg, m_dpid, false, true);
}

// Send filenames in batches and service any missing rows.
void t_map_list_update::Tick()
{
    if (GameTime::ElapsedSince(m_lastSendTime) < BATCH_INTERVAL_MS)
        return;

    if (m_nextHeader < g_scenarioSelectionWindow->m_randomMapHeaders.size()) {
        for (i32 k = 0; k < BATCH_SIZE; ++k) {
            GameSelectionHeadersStruct& header =
                g_scenarioSelectionWindow->m_randomMapHeaders[m_nextHeader];
            CMapFileNameMsg msg(
                true, m_nextHeader, header.m_setup.cFilename,
                header.m_setup.alignment, header.m_fileTime);
            TransmitRemoteDataDPID(&msg, m_dpid, true, false);
            ++m_nextHeader;
            if (m_requests.size() > 0)
                HandleRequests();
            if (m_nextHeader >= g_scenarioSelectionWindow->m_randomMapHeaders.size()) {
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

void t_map_list_update::Finish()
{
    CGameHeaderInfoEndMsg endMsg;
    TransmitRemoteDataDPID(&endMsg, m_dpid, false, true);

    CSetFilterMsg filterMsg(g_scenarioSelectionWindow->filterSize);
    TransmitRemoteDataDPID(&filterMsg, m_dpid, false, true);

    CScrollMsg scrollMsg(g_scenarioSelectionWindow->currentMap,
                         g_scenarioSelectionWindow->currentIndex);
    TransmitRemoteDataDPID(&scrollMsg, m_dpid, false, true);
}

void CNewPlayerUpdateProc::Go()
{
    CGameHeaderInfoInitMsgEx initMsg(
        g_scenarioSelectionWindow->gameVersion,
        g_scenarioSelectionWindow->m_fileHeaders.size(),
        g_scenarioSelectionWindow->loadGameMode);
    TransmitRemoteDataDPID(&initMsg, m_dpid, false, true);
}

// For a saved game send the full header.
// For a new game send filenames and supply missing headers on request.
void CNewPlayerUpdateProc::Tick()
{
    if (GameTime::ElapsedSince(m_lastSendTime) < BATCH_INTERVAL_MS)
        return;

    if (m_nextHeader < g_scenarioSelectionWindow->m_fileHeaders.size()) {
        for (i32 i = 0; i < BATCH_SIZE; ++i) {
            if (g_scenarioSelectionWindow->loadGameMode) {
                CGameHeaderInfoMsg msg(
                    false, m_nextHeader,
                    &g_scenarioSelectionWindow->m_fileHeaders[m_nextHeader]);
                msg.transmit(m_dpid, true, true);
            } else {
                GameSelectionHeadersStruct& header =
                    g_scenarioSelectionWindow->m_fileHeaders[m_nextHeader];
                CMapFileNameMsg msg(
                    false, m_nextHeader, header.m_setup.cFilename,
                    header.m_setup.alignment, header.m_fileTime);
                TransmitRemoteDataDPID(&msg, m_dpid, true, false);
            }

            ++m_nextHeader;
            if (m_requests.size() > 0)
                HandleRequests();
            if (m_nextHeader >= g_scenarioSelectionWindow->m_fileHeaders.size()) {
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

// After the file list, synchronize the current panel, difficulty, seats
// and portraits. SendSetupInfo copies all eight generator settings.
void CNewPlayerUpdateProc::Finish()
{
    CGameHeaderInfoEndMsg endMsg;
    TransmitRemoteDataDPID(&endMsg, m_dpid, false, true);

    CSetFilterMsg filterMsg(g_scenarioSelectionWindow->filterSize);
    TransmitRemoteDataDPID(&filterMsg, m_dpid, false, true);

    CScrollMsg scrollMsg(g_scenarioSelectionWindow->currentMap,
                         g_scenarioSelectionWindow->currentIndex);
    TransmitRemoteDataDPID(&scrollMsg, m_dpid, false, true);

    g_scenarioSelectionWindow->SendSetupInfo(m_dpid);

    if (g_scenarioSelectionWindow->inAdvancedOptions) {
        CClickMsg clickMsg(TSingleSelectionWindow::ADVANCED_OPTIONS_ID);
        TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
    } else {
        if (g_scenarioSelectionWindow->inScenarioOptions) {
            CClickMsg clickMsg(TSingleSelectionWindow::SCENARIO_OPTIONS_ID);
            TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
        } else if (g_scenarioSelectionWindow->m_inRandomMapOptions) {
            CClickMsg clickMsg(TSingleSelectionWindow::SSW_RANDOM_MAP_OPTIONS);
            TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
        }
    }

    CClickMsg clickMsg(gpGame->sSetup.difficulty + TSingleSelectionWindow::EASY_ID);
    TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
    g_scenarioSelectionWindow->SendPlayerPositions(m_dpid);
    g_scenarioSelectionWindow->CheckFaces();
    g_scenarioSelectionWindow->SendPlayerFaces();
}

class CNewPlayerUpdateMan {
public:
    CNewPlayerUpdateProc* m_procs[kNumPlayers];

    CNewPlayerUpdateMan()
    {
        for (i32 i = 0; i < kNumPlayers; ++i)
            m_procs[i] = NULL;
    }

    ~CNewPlayerUpdateMan()
    {
        for (i32 i = 0; i < kNumPlayers; ++i) {
            if (m_procs[i])
                delete m_procs[i];
        }
    }

    void NewPlayer(u32 dpid)
    {
        i32 index = GetFirstAvailable();
        if (index == -1)
            return;
        m_procs[index] = new CNewPlayerUpdateProc(dpid);
        m_procs[index]->Go();
    }

    // A generated map list occupies one of the ordinary transfer slots.
    void send_map_list(u32 dpid)
    {
        i32 index = GetFirstAvailable();
        if (index == -1)
            return;
        m_procs[index] = new t_map_list_update(dpid);
        m_procs[index]->Go();
    }

    void Tick()
    {
        for (i32 i = 0; i < kNumPlayers; ++i) {
            if (m_procs[i]) {
                m_procs[i]->Tick();
                if (m_procs[i]->IsFinished()) {
                    delete m_procs[i];
                    m_procs[i] = NULL;
                }
            }
        }
    }

    void HeaderConfirmed(u32 dpid)
    {
        CNewPlayerUpdateProc* pProc = GetProc(dpid);
        if (pProc)
            pProc->HeaderConfirmed();
    }

    void HeaderRequested(u32 dpid, bool randomMapList, i32 number)
    {
        CNewPlayerUpdateProc* pProc = GetProc(dpid);
        if (pProc)
            pProc->HeaderRequested(randomMapList, number);
    }

    void PlayerDropped(u32 dpid)
    {
        for (i32 i = 0; i < kNumPlayers; ++i) {
            if (m_procs[i] && m_procs[i]->m_dpid == dpid) {
                delete m_procs[i];
                m_procs[i] = NULL;
            }
        }
    }

    bool IsSendingHeaders()
    {
        for (i32 i = 0; i < kNumPlayers; ++i)
            if (m_procs[i])
                return true;
        return false;
    }

protected:
    i32 GetFirstAvailable()
    {
        for (i32 i = 0; i < kNumPlayers; ++i)
            if (m_procs[i] == NULL)
                return i;
        return -1;
    }

    CNewPlayerUpdateProc* GetProc(u32 dpid)
    {
        for (i32 i = 0; i < kNumPlayers; ++i)
            if (m_procs[i] && m_procs[i]->m_dpid == dpid)
                return m_procs[i];
        return NULL;
    }
};

// Only the chat slider overrides SetResolution and SetState. Both methods
// work directly on the inherited state and knob fields.
class CChatSlider : public slider {
public:

    CChatSlider(i32 x, i32 y, i32 w, i32 h, i32 id, i32 num,
                TSliderFunction func, EGraphics graf, i32 page)
        : slider(x, y, w, h, id, num, func, graf, page)
    {
    }

    virtual void SetResolution(i32 num)
    {
        if (num > 0)
            numStates = num;
        else
            numStates = 1;
        if (numStates < currentState) {
            currentState = numStates;
            oldState = currentState;
        }
    }

    virtual void SetState(i32 state)
    {
        if (state >= numStates)
            state = numStates - 1;
        if (state < 0)
            state = 0;
        currentState = state;
        oldState = currentState;
        if (numStates <= 1)
            knobPos = 0x10;
        else
            knobPos = knobRange * currentState / (numStates - 1) + 0x10;
    }
};

// Save the screen under the chat text on the first draw. Restore it
// before each subsequent repaint.
class CChatWidget : public textWidget {
public:
    class CChatSave : public Bitmap16Bit {
    public:
        bool m_saved;

        CChatSave(i32 w, i32 h) : Bitmap16Bit(w, h)
        {
            m_saved = false;
        }

        void Save(i32 x, i32 y)
        {
            m_saved = true;
            Grab(gpWindowManager->screenBitmap, x, y);
        }

        bool IsSaved() { return m_saved; }
    };

    CChatWidget(i32 textWidgetX, i32 textWidgetY, i32 textWidgetWidth, i32 textWidgetHeight, const char* textString,
                const char* textFontName, font::TColor color, i32 textWidgetId,
                u32 justify, i32 back_color, i32 textWidgetStyle)
        : textWidget(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight, textString, textFontName, color, textWidgetId,
                     justify, back_color, textWidgetStyle)
    {
        m_save = new CChatSave(textWidgetWidth, textWidgetHeight);
    }

    virtual ~CChatWidget()
    {
        delete m_save;
    }

    virtual void Draw() const
    {
        if (!m_save->IsSaved())
            SaveBackground();
        else
            RestoreBackground();
        textWidget::Draw();
    }

    void SaveBackground() const
    {
        if (!m_save)
            return;
        m_save->Save(parentWindow->x + x,
                     parentWindow->y + y);
    }

    void RestoreBackground() const
    {
        m_save->Draw(0, 0, width, height,
                     gpWindowManager->screenBitmap,
                     parentWindow->x + x,
                     parentWindow->y + y, false);
    }

    CChatSave* m_save;
};

// The lobby chat editor filters keys without adding any data members.
class CSingleSelectionChatEdit : public CChatEdit {
public:

    CSingleSelectionChatEdit(
        i32 textWidgetX, i32 textWidgetY, i32 textWidgetWidth, i32 textWidgetHeight,
        i32 textStringSize, const char* textString, const char* textFontName,
        i32 colorIndex, font::EJustify justification, const char* backgroundIconName,
        i32 backgroundFrame, i32 textWidgetId, i32 textWidgetStyle, i32 iReadType, i32 textInsetX,
        i32 textInsetY)
        : CChatEdit(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                    textStringSize, textString, textFontName, colorIndex, justification,
                    backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle,
                    iReadType, textInsetX, textInsetY)
    {
    }

    virtual void SendChat(const char* sChat, i32 toWho)
    {
        g_scenarioSelectionWindow->SendChat(NET_BROADCAST_DPID, sChat);
    }

    virtual bool IgnoreKey(message& msg)
    {
        switch (msg.codeX) {
        case KEYCODE_ESCAPE:
        case KEYCODE_UP:
        case KEYCODE_PAGE_UP:
        case KEYCODE_DOWN:
        case KEYCODE_PAGE_DOWN:
            return true;
        default:
            return false;
        }
    }
};

// Enter and focus loss both commit the player's name through OnEnter.
class CEnterNameEdit : public textEntryWidget {
public:

    CEnterNameEdit(
        i32 textWidgetX, i32 textWidgetY, i32 textWidgetWidth, i32 textWidgetHeight,
        i32 textStringSize, const char* textString, const char* textFontName,
        i32 colorIndex, font::EJustify justification, const char* backgroundIconName,
        i32 backgroundFrame, i32 textWidgetId, i32 textWidgetStyle, i32 iReadType, i32 textInsetX,
        i32 textInsetY)
        : textEntryWidget(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                          textStringSize, textString, textFontName, colorIndex, justification,
                          backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle,
                          iReadType, textInsetX, textInsetY)
    {
    }

    virtual i32 OnKeyPress(message& msg)
    {
        if (GetCharPressed(msg) == KEYCODE_ENTER)
            return OnEnter();
        return textEntryWidget::OnKeyPress(msg);
    }

    // The edit ID identifies the seat to update after hiding the field.
    i32 OnEnter()
    {
        i32 pos = id - TSingleSelectionWindow::PLAYER_NAME_EDIT_1;
        hide();
        g_scenarioSelectionWindow->OnNameChange(pos, GetText());
        return 1;
    }

    virtual void OnKillFocus()
    {
        OnEnter();
        textEntryWidget::OnKillFocus();
    }
};

// Filter save filenames and clear the highlighted save when the name changes.
class CSaveGameEdit : public textEntryWidget {
public:

    CSaveGameEdit(
        i32 textWidgetX, i32 textWidgetY, i32 textWidgetWidth, i32 textWidgetHeight,
        i32 textStringSize, const char* textString, const char* textFontName,
        i32 colorIndex, font::EJustify justification, const char* backgroundIconName,
        i32 backgroundFrame, i32 textWidgetId, i32 textWidgetStyle, i32 iReadType, i32 textInsetX,
        i32 textInsetY)
        : textEntryWidget(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                          textStringSize, textString, textFontName, colorIndex, justification,
                          backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle,
                          iReadType, textInsetX, textInsetY)
    {
    }

    // A shifted period falls through to the keys rejected unconditionally.
    virtual bool IgnoreKey(message& msg)
    {
        switch (msg.codeX) {
        case KEYCODE_DELETE:
            if (platform::isModifierDown(platform::modifierControl))
                return true;
            break;
        case KEYCODE_PERIOD:
            if (!platform::isModifierDown(platform::modifierShift))
                return true;
            // fall through
        case KEYCODE_ESCAPE:
        case KEYCODE_TAB:
        case KEYCODE_ENTER:
        case KEYCODE_BACKSLASH:
        case KEYCODE_SLASH:
        case KEYCODE_UP:
        case KEYCODE_PAGE_UP:
        case KEYCODE_DOWN:
        case KEYCODE_PAGE_DOWN:
            return true;
        case KEYCODE_NUMBER_ROW_2:
        case KEYCODE_5:
        case KEYCODE_8:
        case KEYCODE_SEMICOLON:
        case KEYCODE_APOSTROPHE:
        case KEYCODE_GRAVE:
        case KEYCODE_COMMA:
            if (platform::isModifierDown(platform::modifierShift))
                return true;
        }
        return false;
    }

    virtual i32 OnKeyPress(message& msg)
    {
        i32 ret = textEntryWidget::OnKeyPress(msg);
        if (compareIgnoringCase(GetText(), lastSaveName) != 0
                && g_scenarioSelectionWindow->currentMap != -1)
            g_scenarioSelectionWindow->SetCurrentMap(-1, true);
        return ret;
    }
};

// A button of one of the two rows of sizes (era_maps.h). ERA's are narrower.
button* TSingleSelectionWindow::sizeButton(i32 x, i32 xWithMods, i32 widthWithMods,
                                           i32 y, i32 id, const char* picture) const
{
    return m_moreSizes ? new button(xWithMods, y, widthWithMods, 33, id, picture)
                       : new button(x, y, 44, 33, id, picture);
}

// The right panel shows the selected scenario or the network chat. Chat
// is available independently of the advanced options pane. Save mode
// shortens the file list to make room for the name field.
//
// Advanced options use one row per active player, 50 pixels apart.
// Positions are in window pixels, with y = 130 + 50 * row.
//
//     x     62        110       176         252         328
//          +--------------+    +-------+   +-------+   +-------+
//     y    | player name  |    | town  |   | hero  |   | bonus |
//  y+21    |human|handicap|    |       |   |       |   |       |
//          +-----+--------+    +-------+   +-------+   +-------+
//  y+32                           name        name        label
//
// Each 48 by 32 picture has a separate hotspot. Its arrows begin
// three pixels below the top of the picture.
TSingleSelectionWindow::TSingleSelectionWindow(i32 gameMode)
    : CAdvPopup(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, heroWindow::NORMAL),
      m_arrowButtons(LABEL_ARROW_WIDTH), m_selection(netPlayerHandler)
{
    i32 i;
    StartMouseThread();
    Era::takeWheel();

    campaignMode = (gpWindowManager->dialogReturn == TGameTypeWindow::CAMPAIGN_ID
                    || gbInCampaign != 0);
    g_scenarioSelectionWindow = this;
    saveGameMode = false;
    loadGameMode = false;
    m_randomMapMode = false;
    g_scenarioListVisibleRows = 18;

    m_commonInstallLevel = g_installedGameContext;
    m_townHeadingId = STARTING_TOWN_HEADER_ID;
    if (g_installedGameContext == GAME_CONTEXT_AB
        || g_installedGameContext == GAME_CONTEXT_COMPLETE)
        m_townHeadingId = STARTING_TOWN_HEADER_W_CONFLUX_ID;

    if (gameMode == SINGLE_SELECTION_LOAD_GAME) {
        loadGameMode = true;
    } else if (gameMode == SINGLE_SELECTION_SAVE_GAME) {
        saveGameMode = true;
        textIndex = -1;
        memset(saved_game_filename, 0, sizeof(saved_game_filename));
        saveHeader = new game;
        BackupGameHeaders(saveHeader, gpGame);
        g_scenarioListVisibleRows = 16;
    }

    if (!loadGameMode && !saveGameMode && gbRemoteOn && pDPlay)
        pDPlay->SetNetMsgHandler(&netMsgHandler);

    logFile.Log(
        "TSingleSelectionWindow::IsHost()=%d",
        IsHost());

    notifyNoSaved = false;
    receivedMaps = false;
    chatWidget = NULL;
    nameList1 = NULL;
    nameList2 = NULL;
    mapChanged = true;
    chatEdit = NULL;
    sortDirection = false;
    sortWhich = SORT_MAPS_BY_NAME;
    filterSize = 0;
    pNewPlayerUpdateMan = NULL;
    chatShowing = false;
    receivingMaps = false;
    saveGameEdit = NULL;
    durationSlider = NULL;
    durationIndex = gpGame->sSetup.turnDuration;

    flagBack = new CSaveScreen(310, 25);
    font::TColor headerFont = font::PRIMARY_HIGHLIGHT;
    GetGameVersion(gameVersion);

    inAdvancedOptions = false;
    scenarioOptionsStarted = false;
    inScenarioOptions = false;
    m_inRandomMapOptions = false;
    m_randomMapSelected = false;
    clickTime = GameTime::Get();

    if (!saveGameMode) {
        for (i = 0; i < kNumPlayers; ++i)
            gpGame->player[i].Init();
    }

    Widgets.reserve(NWIDGETS);

    sprintf(gText, "gamselb%d.pcx", Random(1, 100) < 51);
    bitmapBorder16* backdrop = new bitmapBorder16(
        0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, BACKGROUND_ID, Era::menuPicture(gText), widget::BITMAP_BORDER);
    Widgets.push_back(backdrop);
    backdrop->borderBitmap16->Draw(0, 0, backdrop->borderBitmap16->GetWidth(),
        backdrop->borderBitmap16->GetHeight(), gpWindowManager->screenBitmap,
        backdrop->x + x, backdrop->y + y, false);

    // The same bitmapBorder pointer is reused for hidden panels.
    bitmapBorder* tempBack = new bitmapBorder(
        396, 6, 370, 585, BACKGROUND_ID, "GSelPop1.pcx", widget::BITMAP_BORDER);
    Widgets.push_back(tempBack);
    tempBack->borderBitmap->Draw(0, 0, tempBack->borderBitmap->GetWidth(),
        tempBack->borderBitmap->GetHeight(), gpWindowManager->screenBitmap,
        tempBack->x + x, tempBack->y + y, false);

    if (!loadGameMode && !saveGameMode)
        if (widget* logo = Era::scenarioLogo())
            Widgets.push_back(logo);

    tempBack = new bitmapBorder(3, 6, 575, 585, SCENARIO_BACKGROUND_ID,
                               "SCSelBck.pcx", widget::BITMAP_BORDER);
    tempBack->hide();
    Widgets.push_back(tempBack);

    Widgets.push_back(new textWidget(
        25, 23, 367, 23, NewLoadSaveText[saveGameMode ? 2 : (loadGameMode ? 1 : 0)],
        "medfont.fnt", font::HEADING_HIGHLIGHT, NEW_LOAD_SAVE_TEXT_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

    if ((!loadGameMode && !saveGameMode) || (loadGameMode && IsMultiPlayer())) {
        tempBack = new bitmapBorder(3, 6, 557, 585, ADVANCED_BACKGROUND_ID,
                                   "AdvOptBk.pcx", widget::BITMAP_BORDER);
        tempBack->hide();
        Widgets.push_back(tempBack);

        tempBack = new bitmapBorder(3, 6, 557, 585, SSW_RANDOM_MAP_BACKGROUND,
                                   "RanMapBk.pcx", widget::BITMAP_BORDER);
        tempBack->hide();
        Widgets.push_back(tempBack);
    }

    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_SCENARIO_PLAYER_DIFFICULTY));
    Widgets.push_back(new textWidget(
        414, 435, 334, 19, gText, "smalfont.fnt", headerFont,
        MAP_DIFFICULTY_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_RATING));
    Widgets.push_back(new textWidget(
        665, 435, 84, 19, gText, "smalfont.fnt", headerFont,
        RATING_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        414, 435, 90, 19, GameText->GetText(GENERAL_TEXT_SCENARIO_MAP_DIFFICULTY_LABEL), "smalfont.fnt",
        headerFont, MAP_SIZE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        422, 27, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_NAME_LABEL), "smalfont.fnt",
        headerFont, 100, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        422, 137, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL), "smalfont.fnt",
        headerFont, SCENARIO_DESC_ID, font::VERT_CENTER_JUSTIFIED));

    m_descriptionWidget = new type_text_scroller(
        "", 422, 155, 319, 115, "smalfont.fnt",
        font::WHITE, slider::BLUE);
    Widgets.push_back(m_descriptionWidget);

    Widgets.push_back(new textWidget(
        422, 288, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_VICTORY_CONDITION_LABEL), "smalfont.fnt",
        headerFont, 100, font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        422, 344, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_LOSS_CONDITION_LABEL), "smalfont.fnt",
        headerFont, 100, font::VERT_CENTER_JUSTIFIED));

    if (gbRemoteOn && !saveGameMode) {
        chatToggle = new textButton(
            622, 81, 128, 20, CHAT_DESC_ID, "gspbut2.def", "",
            "smalfont.fnt", 0, 1, false, KEYCODE_TAB, widget::BUTTON, font::WHITE);
        Widgets.push_back(chatToggle);
    }
    if (Era::installed())
        Widgets.push_back(new textButton(
            622, 105, 128, 20, ACTIVE_RULES_ID, "gspbut2.def", Era::ruleBookTitle(),
            "smalfont.fnt", button::eButtonNormal, button::eButtonSelected, false, Era::CatalogKeyNone, widget::BUTTON, font::PRIMARY));

    // Hidden while the scenario names its language or has plain letters only.
    // It stands beside the button for the rules where there is one.
    m_codePageButton = new textButton(
        Era::installed() ? 488 : 622, 105, 128, 20, SSW_CODE_PAGE, "gspbut2.def", "",
        "smalfont.fnt", 0, 1, false, 0, widget::BUTTON, font::WHITE);
    Widgets.push_back(m_codePageButton);

    iconWidget* mapSizeIcon = new iconWidget(
        714, 28, MAP_SIZE_ICON_WIDTH, MAP_SIZE_ICON_HEIGHT, WHICHMAP_ID,
        "scnrmpsz.def");
    Widgets.push_back(mapSizeIcon);
    m_sizeFrames = Era::sizeFrames(mapSizeIcon->Sprite);
    m_moreSizes = Era::moreSizes(m_sizeFrames);
    {
        sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_ALLIES));
        widget* allies = new textWidget(
            414, 403, 44, 23, gText, "smalfont.fnt", font::WHITE, 100,
            font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED);
        Widgets.push_back(allies);
        sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_ENEMIES));
        widget* enemies = new textWidget(
            579, 403, 58, 23, gText, "smalfont.fnt", font::WHITE, ENEMY_TEXT_ID,
            font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED);
        Widgets.push_back(enemies);

        if (saveGameMode || (loadGameMode && !IsMultiPlayer())) {
            allies->hide();
            enemies->hide();
        }
    }

    for (i = 0; i < kNumPlayers; ++i) {
        widget* w = new iconWidget(
            460 + i * FLAG_WIDTH, 405, FLAG_WIDTH, FLAG_HEIGHT,
            ALLY_FLAG1_ID + i, "itgflags.def");
        w->hide();
        Widgets.push_back(w);

        w = new iconWidget(
            640 + i * FLAG_WIDTH, 405, FLAG_WIDTH, FLAG_HEIGHT,
            ENEMY_FLAG1_ID + i, "itgflags.def");
        w->hide();
        Widgets.push_back(w);
    }

    if (saveGameMode || (loadGameMode && !IsMultiPlayer())) {
    } else {
        Widgets.push_back(new CHotspotWidget(456, 402, 310, 25, FLAG_RCLICK_ID));
    }

    for (i = 0; i < g_scenarioListVisibleRows; ++i) {
        textWidget* tempText = new textWidget(
            57, 122 + i * 25, 314, 25, NULL,
            "smalfont.fnt", font::WHITE, SCENARIO_NAME_1_ID + i, font::CENTER_JUSTIFIED);
        tempText->hide();
        Widgets.push_back(tempText);
    }

    if (saveGameMode) {
        Widgets.push_back(new bitmapBorder(
            3, 520 - y, 399, 65, SAVE_GAME_STRIP, "gsstrip.pcx", widget::BITMAP_BORDER));
        strtok(lastSaveName,
               ".");
        saveGameEdit = new CSaveGameEdit(
            35, 542, 342, 21, 61,
            lastSaveName,
            "smalfont.fnt", font::WHITE, font::VERT_CENTER_JUSTIFIED,
            NULL, 0, ENTRY_SCENARIO_NAME_1_ID, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
        Widgets.push_back(saveGameEdit);
    }

    Widgets.push_back(sizeButton(161, 23, 41, 52, SMALL_FILTER_ID, "scsmbut.def"));
    Widgets.push_back(sizeButton(208, 70, 41, 52, MEDIUM_FILTER_ID, "scmdbut.def"));
    Widgets.push_back(sizeButton(255, 117, 41, 52, LARGE_FILTER_ID, "sclgbut.def"));
    Widgets.push_back(sizeButton(302, 164, 41, 52, EXTRALARGE_FILTER_ID, "scxlbut.def"));
    Widgets.push_back(sizeButton(349, 351, 44, 52, ALL_FILTER_ID, "scalbut.def"));
    if (m_moreSizes) {
        Widgets.push_back(new button(211, 52, 41, 33, FILTER_180_ID, "schgbut.def"));
        Widgets.push_back(new button(258, 52, 41, 33, FILTER_216_ID, "scxhbut.def"));
        Widgets.push_back(new button(305, 52, 41, 33, FILTER_252_ID, "scgtbut.def"));
    }

    Widgets.push_back(new button(
        m_moreSizes ? 25 : 26, 92, 31, 28, SORT_NUMBER_ID, "scbutt1.def"));
    Widgets.push_back(new button(
        58, 92, 32, 28, SORT_SIZE_ID, "scbutt2.def"));
    Widgets.push_back(new button(
        91, 92, 32, 28, k_sort_version, "ScButCp.def"));
    Widgets.push_back(new button(
        124, 92, 184, 33, SORT_ALPHA_ID, "scbutt3.def"));
    Widgets.push_back(new button(
        309, 92, 32, 28, SORT_VICTORY_ID, "scbutt4.def"));
    Widgets.push_back(new button(
        342, 92, 32, 28, SORT_LOSS_ID, "scbutt5.def"));

    // Save mode leaves room below the slider for the filename editor.
    i32 sliderHeight = 480;
    if (saveGameMode)
        sliderHeight = 428;
    fileSlider = new slider(
        375, 92, SLIDER_FRAME_SIZE, sliderHeight, SLIDER_FILEMENU_ID, 10, SliderFileMenu,
        slider::BLUE, g_scenarioListVisibleRows);
    fileSlider->hide();
    Widgets.push_back(fileSlider);

    char flagColors[] = "RBYGOPTS";
    char flagName[256];
    char tempName[100];
    widget* w;
    if ((!loadGameMode && !saveGameMode) || (loadGameMode && IsMultiPlayer())) {
        durationSlider = new slider(
            58, 557, 194, SLIDER_FRAME_SIZE, SLIDER_DURATION_ID, TURN_DURATION_COUNT,
            SliderDuration, slider::BLUE);
        durationSlider->hide();
        Widgets.push_back(durationSlider);

        for (i = 0; i < kNumPlayers; ++i) {
            sprintf(flagName, "AOFLGB%c.DEF", flagColors[i]);
            Widgets.push_back(new button(
                14 - x, 130 - y + i * 50, 42, 50, HERO_POSITION_1_ID + i, flagName));

            Widgets.push_back(new textWidget(
                62, (133 + i * 50) + 18, 46, 24, GameText->GetText(GENERAL_TEXT_HUMAN),
                "tiny.fnt", font::WHITE, HUMAN_CPU1_ID + i,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));

            sprintf(tempName, "adopb2%c.def", g_playerColorLetters[i]);
            if (IsMultiPlayer() || canPickForComputers()) {
                w = new textButton(
                    110, (133 + i * 50) + 18, 50, 24, HANDICAP1_ID + i,
                    tempName, HandiText[NEW_MAP_HANDICAP_NONE], "tiny.fnt",
                    0, 1, false, 0, widget::BUTTON, font::WHITE);
            } else {
                w = new button(
                    110, (133 + i * 50) + 18, 50, 24, HANDICAP1_ID + i, tempName);
            }
            Widgets.push_back(w);

            Widgets.push_back(new button(
                164, (133 + i * 50), 11, 24, TOWN_LEFT1_ID + i,
                "adoplfa.def"));
            Widgets.push_back(new button(
                225, (133 + i * 50), 11, 24, TOWN_RITE1_ID + i,
                "adoprta.def", 1, 0));
            Widgets.push_back(new button(
                240, (133 + i * 50), 11, 24, HERO_LEFT1_ID + i,
                "adoplfa.def"));
            Widgets.push_back(new button(
                301, (133 + i * 50), 11, 24, HERO_RITE1_ID + i,
                "adoprta.def", 1, 0));
            Widgets.push_back(new button(
                316, (133 + i * 50), 11, 24, RES_LEFT1_ID + i,
                "adoplfa.def"));
            Widgets.push_back(new button(
                377, (133 + i * 50), 11, 24, RES_RITE1_ID + i,
                "adoprta.def", 1, 0));

            Widgets.push_back(new textWidget(
                62, (133 + i * 50) - 3, 97, 17, GameText->GetText(GENERAL_TEXT_DEFAULT_PLAYER_NAME),
                "smalfont.fnt", font::PRIMARY, HERO_SETTING_1_ID + i, font::CENTER_JUSTIFIED));
            Widgets.push_back(new CHotspotWidget(
                252, (133 + i * 50) - 3, 48, 32, FACE_ID_1 + i));
            Widgets.push_back(new CHotspotWidget(
                176, (133 + i * 50) - 3, 48, 32, TOWN_ID_1 + i));
            Widgets.push_back(new CHotspotWidget(
                328, (133 + i * 50) - 3, 48, 32, BONUS_ID_1 + i));

            if (!IsMultiPlayer()) {
                CEnterNameEdit* edit = new CEnterNameEdit(
                    62, (133 + i * 50) - 3, 97, 17, kMaxPlayerNameLength + 1, "",
                    "smalfont.fnt", font::PRIMARY, font::LEFT_JUSTIFIED,
                    NULL, 0, PLAYER_NAME_EDIT_1 + i, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
                edit->hide();
                edit->SetAutoDraw(true);
                Widgets.push_back(edit);
            }
        }

        if (canPickForComputers() && ResourceManager::PointToSpriteResource("RMG_chbx.def")) {
            iconWidget* remember = new iconWidget(0, 0, 32, 32, Era::MapSelection::Remember,
                "RMG_chbx.def", Era::MapSelection::remember());
            remember->set_help_text(NULL, Era::modText("RMG.mapSelection.rememberSettingsHint"), false);
            remember->hide();
            Widgets.push_back(remember);
        }
        Widgets.push_back(new textWidget(
            58, 90, 104, 36, GameText->GetText(GENERAL_TEXT_PLAYER_NAME_HANDICAP_HEADER),
            "smalfont.fnt", headerFont, PLAYER_HANDICAP_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        Widgets.push_back(new textWidget(
            163, 90, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_TOWN_HEADER),
            "smalfont.fnt", headerFont, m_townHeadingId,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        Widgets.push_back(new textWidget(
            239, 90, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_HERO_HEADER),
            "smalfont.fnt", headerFont, STARTING_HERO_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        Widgets.push_back(new textWidget(
            315, 90, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_BONUS_HEADER),
            "smalfont.fnt", headerFont, STARTING_BONUS_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        Widgets.push_back(new textWidget(
            58, 534, 334, 20, GameText->GetText(GENERAL_TEXT_PLAYER_TURN_DURATION_HEADER),
            "smalfont.fnt", headerFont, TURN_DURATION_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    }

    if (gbRemoteOn && !saveGameMode) {
        chatWidget = new CChatWidget(
            416, 131, 315, 128, NULL,
            "smalfont.fnt", font::CHAT, CHAT_TEXT_ID,
            font::BOTTOM_JUSTIFIED, 0, widget::TEXT_WIDGET);
        chatSlider = new CChatSlider(
            733, 133, SLIDER_FRAME_SIZE, 126, SLIDER_CHATWINDOW_ID, 0, SliderChatWindow,
            slider::BLUE, 0);
        chatSlider->SetResolution(0);
        chatSlider->SetState(0);
        chatMan.UpdateWidget(chatWidget, false, 5);
        chatMan.SetPosition(-1);

        chatEdit = new CSingleSelectionChatEdit(
            415, 259, 334, 16, CHAT_LINE_LIMIT, "",
            "smalfont.fnt", font::WHITE, font::LEFT_JUSTIFIED,
            "ircentry.pcx", 0, CHAT_ENTRY_ID, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
        bitmapBorder* chatBack = new bitmapBorder(
            412, 282, 340, 114, CHAT_PLUG_ID, "CHATPLUG.pcx", widget::BITMAP_BORDER);
        nameList1 = new textWidget(
            419, 287, 156, 103, NULL,
            "smalfont.fnt", font::PRIMARY, CHAT_PLAYER_ID, font::LEFT_JUSTIFIED);
        nameList2 = new textWidget(
            584, 287, 156, 103, NULL,
            "smalfont.fnt", font::PRIMARY, CHAT_PLAYER_ID, font::LEFT_JUSTIFIED);

        Widgets.push_back(chatBack);
        Widgets.push_back(new bitmapBorder(
            730, 133, 19, 126, SSW_CHAT_SLIDER_BACKGROUND, "selslide.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(chatSlider);
        Widgets.push_back(chatWidget);
        Widgets.push_back(chatEdit);
        Widgets.push_back(nameList1);
        Widgets.push_back(nameList2);
        chatEdit->SetFocus(true);
    }

    if ((!loadGameMode && !saveGameMode) || (loadGameMode && IsMultiPlayer())) {
        create_random_map_widgets();
        if (loadGameMode)
            Widgets.push_back(new textButton(
                414, 81, 200, 20, SCENARIO_OPTIONS_ID, "gspbutt.def",
                GameText->GetText(GENERAL_TEXT_SHOW_SAVED_GAMES), "smalfont.fnt",
                0, 1, false, KEYCODE_S, widget::BUTTON, font::WHITE, &m_arrowButtons));
        else
            Widgets.push_back(new textButton(
                414, 81, 200, 20, SCENARIO_OPTIONS_ID, "gspbutt.def",
                GameText->GetText(GENERAL_TEXT_SHOW_AVAILABLE_SCENARIOS), "smalfont.fnt",
                0, 1, false, KEYCODE_S, widget::BUTTON, font::WHITE, &m_arrowButtons));
        Widgets.push_back(new textButton(
            414, 509, 200, 20, ADVANCED_OPTIONS_ID, "gspbutt.def",
            GameText->GetText(GENERAL_TEXT_SHOW_ADVANCED_OPTIONS), "smalfont.fnt",
            0, 1, false, KEYCODE_A, widget::BUTTON, font::WHITE, &m_arrowButtons));
        if (g_installedGameContext == GAME_CONTEXT_AB
            || g_installedGameContext == GAME_CONTEXT_COMPLETE) {
            Widgets.push_back(new textButton(
                414, 105, 200, 20, SSW_RANDOM_MAP_OPTIONS, "gspbutt.def",
                GameText->GetText(GENERAL_TEXT_RANDOM_MAP_BUTTON), "smalfont.fnt",
                0, 1, false, KEYCODE_R, widget::BUTTON, font::WHITE, &m_arrowButtons));
        }
    }

    Widgets.push_back(new button(
        506, 456, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT, EASY_ID,
        "gspbut3.def"));
    Widgets.push_back(new button(
        538, 456, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT, NORMAL_ID,
        "gspbut4.def"));
    Widgets.push_back(new button(
        570, 456, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT, HARD_ID,
        "gspbut5.def"));
    Widgets.push_back(new button(
        602, 456, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT, EXPERT_ID,
        "gspbut6.def"));
    Widgets.push_back(new button(
        634, 456, DIFFICULTY_BUTTON_WIDTH, DIFFICULTY_BUTTON_HEIGHT, IMPOSSIBLE_ID,
        "gspbut7.def"));

    const char* t = "scnrbeg.def";
    i32 key = KEYCODE_B;
    if (loadGameMode) {
        t = "scnrlod.def";
        key = KEYCODE_L;
    } else if (saveGameMode) {
        t = "scnrsav.def";
        key = KEYCODE_S;
    }
    button* b = new button(
        414, 535, 166, 40, BEGIN_ID, t,
        button::eButtonNormal, button::eButtonSelected, false, key);
    if (loadGameMode)
        b->set_hotkey(KEYCODE_ENTER);
    Widgets.push_back(b);

    // A completed campaign scenario cannot return to the map.
    if (gbInCampaign) {
        if (!gpGame->sCampaign.get_scenario().m_completed) {
            Widgets.push_back(new button(
                584, 535, 166, 40, BACK_ID, "scnrback.def",
                button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE));
        }
    } else {
        Widgets.push_back(new button(
            584, 535, 166, 40, BACK_ID, "scnrback.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE));
    }

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    m_versionIcon = ResourceManager::GetSprite("ScSelC.def");
    VictoryIcon = ResourceManager::GetSprite("scnrvict.def");
    LossIcon = ResourceManager::GetSprite("scnrloss.def");
    TownPix = ResourceManager::GetSprite("itpa.def");
    heroSpecificAbility = ResourceManager::GetSprite("un44.def");

    // The second loop clears any slots left before the random portrait.
    // The game now loads every portrait, so there are no slots to clear.
    const i32 portraitsToLoad = kNumHeroPortraits;
    for (i = 0; i < portraitsToLoad; ++i)
        HeroPix[i] = ResourceManager::GetBitmap816(
            akHeroTraits[i].m_small_portrait_name);
    for (; i < i32(kNumHeroPortraits); ++i)
        HeroPix[i] = NULL;
    HeroPix[i] = ResourceManager::GetBitmap816("hpsrand.pcx");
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

    if (loadGameMode)
        SetupLoadGameMode();
    else if (!saveGameMode)
        SetupNewGameMode();
    StopMouseThread();

    if (SelectionHeaders.size() > 0 || saveGameMode)
        SetDifficultyHiLite();
    SetHumanSlot();

    if (gbRemoteOn && !saveGameMode)
        pNewPlayerUpdateMan = new CNewPlayerUpdateMan;

    if ((loadGameMode && !gbRemoteOn) || saveGameMode) {
        SetupScenarioOptions(false);
    } else {
        turn_off_random_map();
        TurnOffScenarioOptions();
        TurnOffAdvancedOptions();
    }
    UpdateMainWindow();

    if (gbRemoteOn && !saveGameMode) {
        TurnChatOn(false);
        if (!IsHost())
            GetWidget(BEGIN_ID)->enable(false);
    }

    SetHelpText(gSingleSelectionHelp + SINGLE_SELECTION_BACKGROUNDS,
                HELP_START + SINGLE_SELECTION_BACKGROUNDS, HELP_END + 1, false);
    if (m_moreSizes) {     // 0x10016470
        static const i32 ids[] = { WHICHMAP_ID, FILTER_180_ID, FILTER_216_ID, FILTER_252_ID,
                                   const_180_map, const_216_map, const_252_map };
        for (i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i) {
            char place[32];
            sprintf(place, "XXL.rmcHint.%d", ids[i]);
            widget* sized = GetWidget(ids[i]);
            if (sized)
                sized->set_help_text(NULL, Era::modText(place), false);
        }
    }
    for (i = 0; i < kNumPlayers; ++i) {
        ArtifactGoldResource[i] = NEW_MAP_BONUS_RANDOM;
        playerHeroFaces[i] = eHeroNone;
    }

    if (saveGameMode) {
        SetFocus(ENTRY_SCENARIO_NAME_1_ID);
        saveGameEdit->SetAutoDraw(true);
        if (SelectionHeaders.size() == 0)
            SetCurrentMap(-1, false);
        UpdateAllyEnemyFlags(false);
    }
    if (saveGameMode || loadGameMode) {
        for (i32 i = EASY_ID; i <= IMPOSSIBLE_ID; ++i)
            GetWidget(i)->enable(false);
    }
}

const char* TSingleSelectionWindow::get_file_directory() const
{
    if (m_randomMapMode)
        return "random_maps";
    if (loadGameMode || saveGameMode)
        return "games";
    return "maps";
}

static std::string selectionPath(const char* directory, const char* filename)
{
    std::string path(directory);
    if (!path.empty())
        path += "\\";
    path += filename;
    return path;
}

// A listing has folders too. Only a folder has something in it, at least itself.
static bool isFolder(const std::string& path)
{
    platform::FoundFile found;
    const intptr_t search = platform::findFirst((path + "\\*").c_str(), &found);
    if (search == -1)
        return false;
    platform::closeFind(search);
    return true;
}

// Tweaks.OnAfterWoG calls MarkFreshestSavegame once (era.dll +0x7529A,
// +0x6FBB8). A newer file of another kind wins too. The dialog applies
// its own filter later, when it looks for the remembered name.
void Era::markFreshestSavegame()
{
    platform::FoundFile item;
    const intptr_t search = platform::findFirst(selectionPath("games", "*.*").c_str(), &item);
    if (search == -1)
        return;
    platform::FoundFile newest = {};
    do {
        if ((!newest.name[0] || item.time_write > newest.time_write)
            && !isFolder(selectionPath("games", item.name)))
            newest = item;
    } while (platform::findNext(search, &item));
    platform::closeFind(search);

    char path[GAME_PATH_SIZE];
    if (strlen(newest.name) < sizeof(lastSaveName) && savePath(path, newest.name))
        strcpy(lastSaveName, newest.name);
}

// Build the random map controls in display order. Each option row uses
// the button setters to swap the disabled and highlighted frames.
void TSingleSelectionWindow::create_random_map_widgets()
{
    m_mapSize = MAP_DIMENSION_MEDIUM;
    m_mapLevels = 2;
    m_humanPlayerCount = RMG_RANDOM_COUNT;
    m_humanTeamCount = RMG_RANDOM_COUNT;
    m_computerPlayerCount = 0;
    m_computerTeamCount = RMG_RANDOM_COUNT;
    m_waterContent = RMG_WATER_RANDOM;
    m_monsterStrength = RANDOM_MONSTER_STRENGTH;

    // Debug only. Generate a map immediately from the current options.
#ifdef _DEBUG
    Widgets.push_back(new textButton(
        58, 46, 50, 24, const_create_map, "adopb2b.def", "Generate",
        "tiny.fnt", 0, 1, false, 0, widget::BUTTON, font::WHITE));
#endif
    if (!m_moreSizes)
        Widgets.push_back(new textWidget(
            58, 82, 99, 31, (*GameText)[GENERAL_TEXT_MAP_SIZE], "smalfont.fnt",
            font::PRIMARY, const_map_size_label,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
    Widgets.push_back(sizeButton(161, 58, 41, 81, const_small_map, "RanSizS.def"));
    Widgets.push_back(sizeButton(208, 101, 41, 81, const_medium_map, "RanSizM.def"));
    Widgets.push_back(sizeButton(255, 144, 41, 81, const_large_map, "RanSizL.def"));
    Widgets.push_back(sizeButton(302, 187, 41, 81, const_huge_map, "RanSizX.def"));
    if (m_moreSizes) {
        Widgets.push_back(new button(230, 81, 41, 33, const_180_map, "RanSizHG.def"));
        Widgets.push_back(new button(273, 81, 41, 33, const_216_map, "RanSizXH.def"));
        Widgets.push_back(new button(316, 81, 41, 33, const_252_map, "RanSizGT.def"));
    }
    Widgets.push_back(sizeButton(349, 359, 34, 81, const_map_levels, "RanUndr.def"));

    Widgets.push_back(new textWidget(
        71, 133, 250, 16, (*GameText)[GENERAL_TEXT_HUMAN_OR_COMPUTER_PLAYERS], "smalfont.fnt",
        font::PRIMARY, const_human_positions_label, font::LEFT_JUSTIFIED));
    m_humanPlayerButtons[0] = new button(
        70, 153, 30, 32, const_1_human, "RanNum1.def");
    m_humanPlayerButtons[1] = new button(
        102, 153, 30, 32, const_2_humans, "RanNum2.def");
    m_humanPlayerButtons[2] = new button(
        134, 153, 30, 32, const_3_humans, "RanNum3.def");
    m_humanPlayerButtons[3] = new button(
        166, 153, 30, 32, const_4_humans, "RanNum4.def");
    m_humanPlayerButtons[4] = new button(
        198, 153, 30, 32, const_5_humans, "RanNum5.def");
    m_humanPlayerButtons[5] = new button(
        230, 153, 30, 32, const_6_humans, "RanNum6.def");
    m_humanPlayerButtons[6] = new button(
        262, 153, 30, 32, const_7_humans, "RanNum7.def");
    m_humanPlayerButtons[7] = new button(
        294, 153, 30, 32, const_8_humans, "RanNum8.def");
    m_humanPlayerButtons[8] = new button(
        326, 153, 55, 32, const_random_humans, "RanRand.def");
    i32 i;
    for (i = 0; i < const_random_humans - const_1_human + 1; ++i) {
        m_humanPlayerButtons[i]->set_highlighted_frame(2);
        m_humanPlayerButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_humanPlayerButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 199, 250, 16, (*GameText)[GENERAL_TEXT_HUMAN_OR_COMPUTER_TEAMS], "smalfont.fnt",
        font::PRIMARY, const_human_teams_label, font::LEFT_JUSTIFIED));
    m_humanTeamButtons[0] = new button(
        70, 219, 30, 32, const_no_human_teams, "RanNum0.def");
    m_humanTeamButtons[1] = new button(
        102, 219, 30, 24, const_1_human_team, "RanNum1.def");
    m_humanTeamButtons[2] = new button(
        134, 219, 30, 24, const_2_human_teams, "RanNum2.def");
    m_humanTeamButtons[3] = new button(
        166, 219, 30, 32, const_3_human_teams, "RanNum3.def");
    m_humanTeamButtons[4] = new button(
        198, 219, 30, 32, const_4_human_teams, "RanNum4.def");
    m_humanTeamButtons[5] = new button(
        230, 219, 30, 32, const_5_human_teams, "RanNum5.def");
    m_humanTeamButtons[6] = new button(
        262, 219, 30, 32, const_6_human_teams, "RanNum6.def");
    m_humanTeamButtons[7] = new button(
        294, 219, 30, 32, const_7_human_teams, "RanNum7.def");
    m_humanTeamButtons[8] = new button(
        326, 219, 55, 32, const_random_human_teams, "RanRand.def");
    for (i = 0; i < const_random_human_teams - const_no_human_teams + 1; ++i) {
        m_humanTeamButtons[i]->set_highlighted_frame(2);
        m_humanTeamButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_humanTeamButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 265, 250, 16, (*GameText)[GENERAL_TEXT_COMPUTER_ONLY_PLAYERS], "smalfont.fnt",
        font::PRIMARY, const_computer_positions_label, font::LEFT_JUSTIFIED));
    m_computerPlayerButtons[0] = new button(
        70, 285, 30, 32, const_no_computers, "RanNum0.def");
    m_computerPlayerButtons[1] = new button(
        102, 285, 30, 32, const_1_computer, "RanNum1.def");
    m_computerPlayerButtons[2] = new button(
        134, 285, 30, 32, const_2_computers, "RanNum2.def");
    m_computerPlayerButtons[3] = new button(
        166, 285, 30, 32, const_3_computers, "RanNum3.def");
    m_computerPlayerButtons[4] = new button(
        198, 285, 30, 32, const_4_computers, "RanNum4.def");
    m_computerPlayerButtons[5] = new button(
        230, 285, 30, 32, const_5_computers, "RanNum5.def");
    m_computerPlayerButtons[6] = new button(
        262, 285, 30, 32, const_6_computers, "RanNum6.def");
    m_computerPlayerButtons[7] = new button(
        294, 285, 30, 32, const_7_computers, "RanNum7.def");
    m_computerPlayerButtons[8] = new button(
        326, 285, 55, 32, const_random_computers, "RanRand.def");
    for (i = 0; i < const_random_computers - const_no_computers + 1; ++i) {
        m_computerPlayerButtons[i]->set_highlighted_frame(2);
        m_computerPlayerButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_computerPlayerButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 331, 250, 16, (*GameText)[GENERAL_TEXT_COMPUTER_ONLY_TEAMS], "smalfont.fnt",
        font::PRIMARY, const_computer_teams_label, font::LEFT_JUSTIFIED));
    m_computerTeamButtons[0] = new button(
        70, 351, 30, 32, const_no_computer_teams, "RanNum0.def");
    m_computerTeamButtons[1] = new button(
        102, 351, 30, 32, const_1_computer_team, "RanNum1.def");
    m_computerTeamButtons[2] = new button(
        134, 351, 30, 32, const_2_computer_teams, "RanNum2.def");
    m_computerTeamButtons[3] = new button(
        166, 351, 30, 32, const_3_computer_teams, "RanNum3.def");
    m_computerTeamButtons[4] = new button(
        198, 351, 30, 32, const_4_computer_teams, "RanNum4.def");
    m_computerTeamButtons[5] = new button(
        230, 351, 30, 32, const_5_computer_teams, "RanNum5.def");
    m_computerTeamButtons[6] = new button(
        262, 351, 30, 32, const_6_computer_teams, "RanNum6.def");
    m_computerTeamButtons[7] = new button(
        326, 351, 55, 32, const_random_computer_teams, "RanRand.def");
    for (i = 0; i < const_random_computer_teams - const_no_computer_teams + 1; ++i) {
        m_computerTeamButtons[i]->set_highlighted_frame(2);
        m_computerTeamButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_computerTeamButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 398, 105, 16, (*GameText)[GENERAL_TEXT_WATER_CONTENT], "smalfont.fnt",
        font::PRIMARY, const_water_label, font::LEFT_JUSTIFIED));
    m_waterContentButtons[0] = new button(
        70, 419, 83, 32, const_no_water, "RanNone.def");
    m_waterContentButtons[1] = new button(
        155, 419, 83, 32, const_normal_water, "RanNorm.def");
    m_waterContentButtons[2] = new button(
        240, 419, 83, 32, const_islands, "RanIsld.def");
    m_waterContentButtons[3] = new button(
        326, 419, 55, 32, const_random_water, "RanRand.def");
    for (i = 0; i < const_random_water - const_no_water + 1; ++i) {
        m_waterContentButtons[i]->set_highlighted_frame(2);
        m_waterContentButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_waterContentButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 465, 105, 16, (*GameText)[GENERAL_TEXT_MONSTER_STRENGTH], "smalfont.fnt",
        font::PRIMARY, const_monster_strength_label, font::LEFT_JUSTIFIED));
    m_monsterStrengthButtons[0] = new button(
        70, 485, 83, 32, const_weak_monsters, "RanWeak.def");
    m_monsterStrengthButtons[1] = new button(
        155, 485, 83, 32, const_normal_monsters, "RanNorm.def");
    m_monsterStrengthButtons[2] = new button(
        240, 485, 83, 32, const_strong_monsters, "RanStrg.def");
    m_monsterStrengthButtons[3] = new button(
        326, 485, 55, 32, const_random_monsters, "RanRand.def");
    for (i = 0; i < const_random_monsters - const_weak_monsters + 1; ++i) {
        m_monsterStrengthButtons[i]->set_highlighted_frame(2);
        m_monsterStrengthButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_monsterStrengthButtons[i]);
    }

    Widgets.push_back(new button(
        57, 535, 337, 40, const_show_saved_random_maps, "RanShow.def"));
}

void TSingleSelectionWindow::updateRandomMapOptionWidgets()
{
    if (!m_inRandomMapOptions)
        return;
    i32 i;
    for (i = const_small_map; i <= const_huge_map; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    for (i = const_180_map; i <= const_252_map; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    switch (m_mapSize) {
    case MAP_DIMENSION_SMALL:
        WidgetSetStatus(const_small_map, widget::WIDGET_HIGHLIGHTED);
        break;
    case MAP_DIMENSION_MEDIUM:
        WidgetSetStatus(const_medium_map, widget::WIDGET_HIGHLIGHTED);
        break;
    case MAP_DIMENSION_LARGE:
        WidgetSetStatus(const_large_map, widget::WIDGET_HIGHLIGHTED);
        break;
    case MAP_DIMENSION_EXTRA_LARGE:
        WidgetSetStatus(const_huge_map, widget::WIDGET_HIGHLIGHTED);
        break;
    case MAP_DIMENSION_HUGE:
        WidgetSetStatus(const_180_map, widget::WIDGET_HIGHLIGHTED);
        break;
    case MAP_DIMENSION_EXTRA_HUGE:
        WidgetSetStatus(const_216_map, widget::WIDGET_HIGHLIGHTED);
        break;
    case MAP_DIMENSION_GIANT:
        WidgetSetStatus(const_252_map, widget::WIDGET_HIGHLIGHTED);
        break;
    }
    if (m_mapLevels == 1)
        WidgetClearStatus(const_map_levels, widget::WIDGET_HIGHLIGHTED);
    else
        WidgetSetStatus(const_map_levels, widget::WIDGET_HIGHLIGHTED);
    for (i = const_1_human; i <= const_random_humans; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    i32 minHumanPlayerCount = m_humanPlayerCount;
    i32 maxHumanPlayerCount = m_humanPlayerCount;
    if (m_humanPlayerCount == RMG_RANDOM_COUNT) {
        minHumanPlayerCount = 1;
        maxHumanPlayerCount = kNumPlayers;
    }
    if (m_humanPlayerCount == RMG_RANDOM_COUNT)
        WidgetSetStatus(const_random_humans, widget::WIDGET_HIGHLIGHTED);
    else
        WidgetSetStatus(const_1_human + m_humanPlayerCount - 1,
                        widget::WIDGET_HIGHLIGHTED);
    for (i = const_no_human_teams; i <= const_random_human_teams; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    for (i = const_1_human_team;
         i < maxHumanPlayerCount + const_no_human_teams; ++i)
        WidgetClearStatus(i, widget::WIDGET_DIMMED_NODRAW);
    for (; i <= const_7_human_teams; ++i)
        WidgetSetStatus(i, widget::WIDGET_DIMMED_NODRAW);
    if (m_humanTeamCount == RMG_RANDOM_COUNT)
        WidgetSetStatus(const_random_human_teams, widget::WIDGET_HIGHLIGHTED);
    else {
        i32 humanTeams = min(maxHumanPlayerCount, m_humanTeamCount);
        WidgetSetStatus(humanTeams + const_no_human_teams,
                        widget::WIDGET_HIGHLIGHTED);
    }
    for (i = const_no_computers; i <= const_random_computers; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    for (i = const_1_computer;
         i <= const_random_computers - minHumanPlayerCount; ++i)
        WidgetClearStatus(i, widget::WIDGET_DIMMED_NODRAW);
    for (; i <= const_7_computers; ++i)
        WidgetSetStatus(i, widget::WIDGET_DIMMED_NODRAW);
    i32 maxComputerPlayerCount = min(kNumPlayers - minHumanPlayerCount,
                                     m_computerPlayerCount);
    if (m_computerPlayerCount == RMG_RANDOM_COUNT) {
        maxComputerPlayerCount = kNumPlayers - minHumanPlayerCount;
        WidgetSetStatus(const_random_computers, widget::WIDGET_HIGHLIGHTED);
    } else {
        WidgetSetStatus(maxComputerPlayerCount + const_no_computers,
                        widget::WIDGET_HIGHLIGHTED);
    }
    for (i = const_no_computer_teams; i <= const_random_computer_teams; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    for (i = const_1_computer_team;
         i < maxComputerPlayerCount + const_no_computer_teams; ++i)
        WidgetClearStatus(i, widget::WIDGET_DIMMED_NODRAW);
    for (; i <= const_6_computer_teams; ++i)
        WidgetSetStatus(i, widget::WIDGET_DIMMED_NODRAW);
    if (m_computerTeamCount == RMG_RANDOM_COUNT)
        WidgetSetStatus(const_random_computer_teams, widget::WIDGET_HIGHLIGHTED);
    else {
        i32 computerTeams = min(maxComputerPlayerCount, m_computerTeamCount);
        WidgetSetStatus(computerTeams + const_no_computer_teams,
                        widget::WIDGET_HIGHLIGHTED);
    }
    for (i = const_no_water; i <= const_random_water; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    if (m_waterContent == RMG_WATER_RANDOM)
        WidgetSetStatus(const_random_water, widget::WIDGET_HIGHLIGHTED);
    else
        WidgetSetStatus(m_waterContent + const_no_water,
                        widget::WIDGET_HIGHLIGHTED);
    for (i = const_weak_monsters; i <= const_random_monsters; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    if (m_monsterStrength == RANDOM_MONSTER_STRENGTH)
        WidgetSetStatus(const_random_monsters, widget::WIDGET_HIGHLIGHTED);
    else
        WidgetSetStatus(m_monsterStrength + const_weak_monsters,
                        widget::WIDGET_HIGHLIGHTED);
}

void TSingleSelectionWindow::SetupLoadGameMode()
{
    durationIndex = gpGame->sSetup.turnDuration;

    if (gbRemoteOn) {
        GetWidget(SCENARIO_DESC_ID)->hide();
        if (IsHost()) {
            add_new_player(&gsThisNetPlayerInfo);
        } else {
            gpGame->SetupOrigData();
            scenarioOptionsStarted = true;
            if (chatShowing)
                GetWidget(CHAT_TEXT_ID)->hide();

            CNewPlayerMsg msg(&gsThisNetPlayerInfo, gameVersion);
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);

            for (const platform::NetworkPlayer& other : platform::sessionPlayers()) {
                CNetPlayerInfo player(other.name, other.id,
                                      static_cast<t_install_level>(other.installLevel));
                add_new_player(&player);
            }
        }
    } else if (iMPNetProtocol == MP_HOTSEAT) {
        for (i32 i = 0; i < pHotSeatMan->playerCount; ++i) {
            CNetPlayerInfo player(pHotSeatMan->GetName(i), i + 1,
                                  g_installedGameContext);
            add_new_player(&player);
        }
        gsThisNetPlayerInfo.dpid = 1;
        strcpy(gsThisNetPlayerInfo.sName, gpGame->player[0].cName);
        gsThisNetPlayerInfo.m_installLevel = g_installedGameContext;
        delete pHotSeatMan;
        pHotSeatMan = NULL;
    } else {
        gsThisNetPlayerInfo.dpid = 1;
        strcpy(gsThisNetPlayerInfo.sName, gConfig.cNetName);
        gsThisNetPlayerInfo.m_installLevel = g_installedGameContext;
        add_new_player(&gsThisNetPlayerInfo);
    }

    if (IsHost()) {
        GetHeaders(m_fileHeaders);
        scenarioOptionsStarted = true;
        HighlightFile(lastSaveName);
        SetCurrentMap(currentMap, false);
    }

    if (durationSlider)
        durationSlider->enable(false);
}

void TSingleSelectionWindow::SetupNewGameMode()
{
    gpGame->sSetup.turnDuration = TURN_DURATION_UNLIMITED;
    durationIndex = TURN_DURATION_UNLIMITED;

    if (gbRemoteOn) {
        GetWidget(SCENARIO_DESC_ID)->hide();
        if (IsHost()) {
            add_new_player(&gsThisNetPlayerInfo);
        } else {
            gpGame->SetupOrigData();
            scenarioOptionsStarted = true;
            if (chatShowing)
                GetWidget(CHAT_TEXT_ID)->hide();

            CNewPlayerMsg msg(&gsThisNetPlayerInfo, gameVersion);
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);

            for (const platform::NetworkPlayer& other : platform::sessionPlayers()) {
                CNetPlayerInfo player(other.name, other.id,
                                      static_cast<t_install_level>(other.installLevel));
                add_new_player(&player);
            }
        }
    } else if (iMPNetProtocol == MP_HOTSEAT) {
        for (i32 i = 0; i < pHotSeatMan->playerCount; ++i) {
            CNetPlayerInfo player(pHotSeatMan->GetName(i), i + 1,
                                  g_installedGameContext);
            add_new_player(&player);
        }
        gsThisNetPlayerInfo.dpid = 1;
        strcpy(gsThisNetPlayerInfo.sName, gpGame->player[0].cName);
        gsThisNetPlayerInfo.m_installLevel = g_installedGameContext;
        delete pHotSeatMan;
        pHotSeatMan = NULL;
    } else {
        gsThisNetPlayerInfo.dpid = 1;
        strcpy(gsThisNetPlayerInfo.sName, gConfig.cNetName);
        gsThisNetPlayerInfo.m_installLevel = g_installedGameContext;
        add_new_player(&gsThisNetPlayerInfo);
    }

    if (IsHost()) {
        GetHeaders(m_fileHeaders);
        scenarioOptionsStarted = true;
        HighlightFile(g_mapFileName);
        SetCurrentMap(currentMap, false);
    }
}

void TSingleSelectionWindow::ShowWidget(i32 id)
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
    if (g_gameContextFeatures[g_installedGameContext][GAME_CONTEXT_AB])
        ShowWidget(SSW_RANDOM_MAP_OPTIONS);
    ShowWidget(EASY_ID);
    ShowWidget(NORMAL_ID);
    ShowWidget(HARD_ID);
    ShowWidget(EXPERT_ID);
    ShowWidget(IMPOSSIBLE_ID);
    ShowWidget(BEGIN_ID);
    if (SelectionHeaders.size() == 0 && loadGameMode)
        GetWidget(BEGIN_ID)->enable(false);
}

void TSingleSelectionWindow::setup_random_map()
{
    if (loadGameMode || saveGameMode)
        return;

    if (m_inRandomMapOptions) {
        turn_off_random_map();
        return;
    }

    TurnOffScenarioOptions();
    TurnOffAdvancedOptions();

    Era::showScenarioLogo(this, false);
    GetWidget(SSW_RANDOM_MAP_BACKGROUND)->show();
    // Debug only. Show the button for immediate generation.
#ifdef _DEBUG
    GetWidget(const_create_map)->show();
#endif
    if (m_moreSizes) {
        for (i32 i = const_180_map; i <= const_252_map; ++i)
            GetWidget(i)->show();
    } else {
        GetWidget(const_map_size_label)->show();
    }
    GetWidget(const_small_map)->show();
    GetWidget(const_medium_map)->show();
    GetWidget(const_large_map)->show();
    GetWidget(const_huge_map)->show();
    GetWidget(const_map_levels)->show();
    GetWidget(const_human_positions_label)->show();
    GetWidget(const_1_human)->show();
    GetWidget(const_2_humans)->show();
    GetWidget(const_3_humans)->show();
    GetWidget(const_4_humans)->show();
    GetWidget(const_5_humans)->show();
    GetWidget(const_6_humans)->show();
    GetWidget(const_7_humans)->show();
    GetWidget(const_8_humans)->show();
    GetWidget(const_random_humans)->show();
    GetWidget(const_human_teams_label)->show();
    GetWidget(const_no_human_teams)->show();
    GetWidget(const_1_human_team)->show();
    GetWidget(const_2_human_teams)->show();
    GetWidget(const_3_human_teams)->show();
    GetWidget(const_4_human_teams)->show();
    GetWidget(const_5_human_teams)->show();
    GetWidget(const_6_human_teams)->show();
    GetWidget(const_7_human_teams)->show();
    GetWidget(const_random_human_teams)->show();
    // 0x10013700. With the mods every starting position can be human.
    if (!canPickForComputers())
        for (i32 id = const_computer_positions_label; id <= const_random_computers; ++id)
            GetWidget(id)->show();
    GetWidget(const_computer_teams_label)->show();
    GetWidget(const_no_computer_teams)->show();
    GetWidget(const_1_computer_team)->show();
    GetWidget(const_2_computer_teams)->show();
    GetWidget(const_3_computer_teams)->show();
    GetWidget(const_4_computer_teams)->show();
    GetWidget(const_5_computer_teams)->show();
    GetWidget(const_6_computer_teams)->show();
    GetWidget(const_random_computer_teams)->show();
    GetWidget(const_water_label)->show();
    GetWidget(const_no_water)->show();
    GetWidget(const_normal_water)->show();
    GetWidget(const_islands)->show();
    GetWidget(const_random_water)->show();
    GetWidget(const_monster_strength_label)->show();
    GetWidget(const_weak_monsters)->show();
    GetWidget(const_normal_monsters)->show();
    GetWidget(const_strong_monsters)->show();
    GetWidget(const_random_monsters)->show();
    GetWidget(const_show_saved_random_maps)->show();

    UpdateGameVars();
    m_inRandomMapOptions = true;
    if (!m_randomMapSelected) {
        m_randomMapSelected = true;
        set_random_header();
    }
}

// Build a temporary header for the current lobby settings, reset the
// starting towns and heroes, then send the new positions to the players.
void TSingleSelectionWindow::set_random_header()
{
    gpGame->SetupOrigData();

    NewSMapHeader header;
    header.m_lossCondition.Type = eLCNone;
    header.m_victoryCondition.Type = eVCNone;
    header.HasTwoLayers = m_mapLevels > 1;
    header.iDifficulty = GAME_DIFFICULTY_NORMAL;
    header.IsPlayable = 1;
    if (m_commonInstallLevel == GAME_CONTEXT_SOD
            || m_commonInstallLevel == GAME_CONTEXT_COMPLETE)
        header.iVersion = MAP_FORMAT_SHADOW_OF_DEATH;
    else if (m_commonInstallLevel == GAME_CONTEXT_AB)
        header.iVersion = MAP_FORMAT_ARMAGEDDONS_BLADE;
    else
        header.iVersion = MAP_FORMAT_RESTORATION_OF_ERATHIA;
    header.minNumHumanPlayers = 1;
    if (m_humanPlayerCount == RMG_RANDOM_COUNT)
        header.maxNumHumanPlayers = kNumPlayers;
    else
        header.maxNumHumanPlayers = static_cast<u8>(m_humanPlayerCount);
    if (m_humanPlayerCount == RMG_RANDOM_COUNT
            || m_computerPlayerCount == RMG_RANDOM_COUNT)
        header.numPlayers = kNumPlayers;
    else
        header.numPlayers =
            static_cast<u8>(m_humanPlayerCount + m_computerPlayerCount);

    i32 i;
    for (i = 0; i < kNumPlayers; ++i) {
        header.teamInfo[i] = static_cast<char>(i);
        header.PlayerSlotAttributes[i].legal_alignments = ALL_TOWN_TYPES_MASK;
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
    header.numTeams = 0;
    header.Size = m_mapSize;

    memset(m_localHeader.m_heroAvailability, hero::HERO_AVAILABILITY_FREE,
           sizeof(m_localHeader.m_heroAvailability));
    strcpy(m_localHeader.m_title, (*GameText)[GENERAL_TEXT_RANDOM_MAP_SCENARIO_NAME]);
    strcpy(m_localHeader.m_description, (*GameText)[GENERAL_TEXT_RANDOM_MAP_SCENARIO_DESCRIPTION]);
    m_localHeader.m_header = header;

    gpGame->initialize_new_game(gpGame->sSetup.difficulty, 0, &header, NULL);
    m_localHeader.m_setup = gpGame->sSetup;
    m_currentHeader = &m_localHeader;

    update_game_vars(m_localHeader);

    for (i = 0; i < kNumPlayers; ++i) {
        netPlayerHandler.m_humanPlayers[i].m_heroIndex = DEFAULT_HERO_INDEX;
        netPlayerHandler.m_humanPlayers[i].m_townType = eTownNeutral;
        netPlayerHandler.m_computerPlayers[i].m_heroIndex = DEFAULT_HERO_INDEX;
        netPlayerHandler.m_computerPlayers[i].m_townType = eTownNeutral;
    }
    SetHumanSlot();
    THeroID remembered[kNumPlayers];
    bool restoring = canPickForComputers() &&
        m_selection.restore(m_commonInstallLevel != GAME_CONTEXT_ROE, remembered);
    MakeHeroFilter(restoring ? remembered : NULL);
    if (restoring)
        mapChanged = false;  // SetupAdvancedOptions would reset these choices.
    if (m_moreSizes)       // 0x100172C0
        show_map_size(m_mapSize);

    if (IsHost()) {
        UpdateAllyEnemyFlags(true);
        widget* w = GetWidget(BEGIN_ID);
        w->enable(true);
        w->Draw();
    }
    DrawWindow(false);
    Update();

    if (gbRemoteOn && IsHost())
        SendPlayerPositions(NET_BROADCAST_DPID);
}

void TSingleSelectionWindow::SetupScenarioOptions(bool randomMaps)
{
    // Unused. The game constructs this message before checking the
    // mode. Update now takes no arguments.
    message msg;

    if (inScenarioOptions) {
        TurnOffScenarioOptions();
        return;
    }

    turn_off_random_map();
    TurnOffAdvancedOptions();
    m_randomMapSelected = false;

    if (m_randomMapMode != randomMaps) {
        m_randomMapMode = randomMaps;
        if (m_randomMapMode) {
            if (m_randomMapHeaders.size() == 0) {
                if (!gbRemoteOn || IsHost()) {
                    GetHeaders(m_randomMapHeaders);
                } else {
                    CNetMsg msg(RS_RANDOM_MAP_HEADERS_REQUEST, sizeof(CNetMsg));
                    TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
                }
            }
        }
        SortMaps(SORT_MAPS_BY_VERSION, false, false);
    }

    Era::showScenarioLogo(this, false);
    GetWidget(SCENARIO_BACKGROUND_ID)->show();
    GetWidget(NEW_LOAD_SAVE_TEXT_ID)->show();
    for (i32 i = 0; i < g_scenarioListVisibleRows; ++i)
        ShowWidget(i + SCENARIO_NAME_1_ID);

    fileSlider->show();
    fileSlider->SetResolution(
        SelectionHeaders.size() - (g_scenarioListVisibleRows - 1));
    fileSlider->enable(IsHost());
    fileSlider->SetState(currentIndex);

    ShowWidget(SMALL_FILTER_ID);
    ShowWidget(MEDIUM_FILTER_ID);
    ShowWidget(LARGE_FILTER_ID);
    ShowWidget(EXTRALARGE_FILTER_ID);
    for (i32 size = FILTER_180_ID; size <= FILTER_252_ID; ++size)
        ShowWidget(size);
    ShowWidget(ALL_FILTER_ID);
    ShowWidget(SORT_NUMBER_ID);
    ShowWidget(SORT_SIZE_ID);
    ShowWidget(k_sort_version);
    ShowWidget(SORT_ALPHA_ID);
    ShowWidget(SORT_VICTORY_ID);
    ShowWidget(SORT_LOSS_ID);

    if (!scenarioOptionsStarted) {
        StartMouseThread();
        DrawWindow(false);
        smallFont->DrawBoundedString(
            (*GameText)[GENERAL_TEXT_SCENARIO_READING_MAP_FILES], gpWindowManager->screenBitmap,
            123, 122, 184, 25, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        this->Update();
        inScenarioOptions = true;
        if (IsHost() || saveGameMode)
            GetHeaders(m_fileHeaders);
        else
            gpGame->SetupOrigData();
        scenarioOptionsStarted = true;
        StopMouseThread();
    }
    inScenarioOptions = true;
    // 0x100176C0, and "game bug fixes extended.dll" (0x587272) for the saved random maps.
    // Otherwise the right side keeps the random map that was set up before.
    if (Era::installed())
        SetCurrentMap(currentMap, false);
}

// Maps and saved games use different codes for the expansion they need.
inline t_install_level get_map_version_install_level(i32 mapVersion)
{
    if (mapVersion > MAP_FORMAT_ARMAGEDDONS_BLADE)
        return GAME_CONTEXT_SOD;
    else if (mapVersion > MAP_FORMAT_RESTORATION_OF_ERATHIA)
        return GAME_CONTEXT_AB;
    else
        return GAME_CONTEXT_ROE;
}

inline t_install_level get_game_type_install_level(type_game_type gameType)
{
    if (gameType == GAME_TYPE_SOD)
        return GAME_CONTEXT_SOD;
    else if (gameType == GAME_TYPE_AB)
        return GAME_CONTEXT_AB;
    else
        return GAME_CONTEXT_ROE;
}

// The slider saves the previous position on SetState. Match it to the
// new one so the next click does not report this change a second time.
static void setDurationSlider(slider& timer, i32 index)
{
    timer.SetState(index);
    timer.SetState(timer.currentState);
}

// Keep only active slots on screen and move all widgets for a player
// to the same row.
void TSingleSelectionWindow::SetupAdvancedOptions()
{
    if ((loadGameMode && !IsMultiPlayer()) || saveGameMode)
        return;
    if (inAdvancedOptions) {
        TurnOffAdvancedOptions();
        return;
    }

    if (gbRemoteOn) {
        if (loadGameMode) {
            t_install_level requiredLevel =
                get_game_type_install_level(m_currentHeader->m_saved.get_game_type());
            if (!g_gameContextFeatures[m_commonInstallLevel][requiredLevel]) {
                if (IsHost()) {
                    NormalDialog(
                        format_string(
                            (*GameText)[GENERAL_TEXT_SAVED_GAME_VERSION_REQUIREMENT_FORMAT],
                            g_installedGameContext == GAME_CONTEXT_AB
                                ? (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE]
                                : (*GameText)[GENERAL_TEXT_SHADOW_OF_DEATH]).c_str(),
                        NORMAL_DIALOG_DEFAULT);
                }
                return;
            }
        } else if (!m_randomMapSelected) {
            t_install_level requiredLevel = get_map_version_install_level(gpGame->sMapHeader.iVersion);
            if (m_commonInstallLevel < requiredLevel) {
                if (IsHost()) {
                    NormalDialog(
                        format_string(
                            (*GameText)[GENERAL_TEXT_MAP_VERSION_REQUIREMENT_FORMAT],
                            g_installedGameContext == GAME_CONTEXT_AB
                                ? (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE]
                                : (*GameText)[GENERAL_TEXT_SHADOW_OF_DEATH]).c_str(),
                        NORMAL_DIALOG_DEFAULT);
                }
                return;
            }
        }
    }

    TurnOffScenarioOptions();
    turn_off_random_map();

    durationSlider->show();
    if (!loadGameMode)
        durationSlider->enable(IsHost());
    Era::showScenarioLogo(this, false);
    GetWidget(ADVANCED_BACKGROUND_ID)->show();
    GetWidget(PLAYER_HANDICAP_HEADER_ID)->show();
    GetWidget(TURN_DURATION_HEADER_ID)->show();
    GetWidget(m_townHeadingId)->show();
    GetWidget(STARTING_HERO_HEADER_ID)->show();
    GetWidget(STARTING_BONUS_HEADER_ID)->show();
    setDurationSlider(*durationSlider, durationIndex);

    if (mapChanged) {
        for (i32 i = 0; i < kNumPlayers; ++i) {
            netPlayerHandler.m_humanPlayers[i].ResetAdvancedOptions();
            netPlayerHandler.m_computerPlayers[i].ResetAdvancedOptions();
        }
        SetHumanSlot();
        mapChanged = false;
    }

    i32 nextColor = 0;
    widget* typeText;
    widget* handicapButton;
    widget* townPrev;
    widget* townNext;
    widget* heroPrev;
    widget* bonusPrev;
    widget* heroNext;
    widget* bonusNext;
    widget* nameText;
    widget* flagButton;
    widget* heroDetail;
    widget* townDetail;
    widget* bonusDetail;
    textEntryWidget* nameEdit;
    UpdateGameVars();
    for (i32 i = 0; i < kNumPlayers; ++i) {
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;
        if (loadGameMode && gpGame->playerDead[i])
            continue;

        typeText = GetWidget(i + HUMAN_CPU1_ID);
        handicapButton = GetWidget(i + HANDICAP1_ID);
        nameText = GetWidget(i + HERO_SETTING_1_ID);
        flagButton = GetWidget(i + HERO_POSITION_1_ID);
        heroDetail = GetWidget(i + FACE_ID_1);
        townDetail = GetWidget(i + TOWN_ID_1);
        bonusDetail = GetWidget(i + BONUS_ID_1);
        if (!IsMultiPlayer())
            nameEdit = static_cast<textEntryWidget*>(GetWidget(i + PLAYER_NAME_EDIT_1));
        townPrev = GetWidget(i + TOWN_LEFT1_ID);
        townNext = GetWidget(i + TOWN_RITE1_ID);
        townNext->y = townPrev->y = nextColor * 50 + 133;
        flagButton->y = 130 - y + nextColor * 50;

        heroPrev = GetWidget(i + HERO_LEFT1_ID);
        bonusPrev = GetWidget(i + RES_LEFT1_ID);
        heroNext = GetWidget(i + HERO_RITE1_ID);
        bonusNext = GetWidget(i + RES_RITE1_ID);
        heroNext->y = bonusNext->y = heroPrev->y = bonusPrev->y = nextColor * 50 + 133;

        handicapButton->y = typeText->y = nextColor * 50 + 151;
        nameText->y = nextColor * 50 + 130;
        bonusDetail->y = nextColor * 50 + 130;
        heroDetail->y = nextColor * 50 + 130;
        townDetail->y = nextColor * 50 + 130;
        if (!IsMultiPlayer()) {
            nameEdit->y = nextColor * 50 + 130;
            nameEdit->textY = nameEdit->y;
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

        if (!IsMultiPlayer())
            nameEdit->hide();
        if (canPickForComputers()) {
            handicapButton->enable(true);
            handicapButton->send_message(widget::WIDGET_SET_TEXT,
                reinterpret_cast<intptr_t>(HandiText[m_selection.seat(i).m_handicap]));
        } else if (!IsMultiPlayer() || !IsHost()) {
            handicapButton->send_message(widget::WIDGET_CLEAR_STATUS,
                                     widget::WIDGET_ACTIVE);
        }
        if (loadGameMode)
            handicapButton->send_message(widget::WIDGET_CLEAR_STATUS,
                                     widget::WIDGET_ACTIVE);

        i32 strNbr = PLAYER_SLOT_HUMAN_OR_CPU;
        if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeHuman
            && gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeComputer)
            strNbr = PLAYER_SLOT_HUMAN_OR_CPU;
        else if (gpGame->sMapHeader.PlayerSlotAttributes[i].CanBeHuman)
            strNbr = PLAYER_SLOT_HUMAN_ONLY;
        else
            strNbr = PLAYER_SLOT_CPU_ONLY;
        static_cast<textWidget*>(typeText)->SetText(
            HumanCPU[strNbr]);
        ++nextColor;
    }

    if (widget* remember = GetWidget(Era::MapSelection::Remember)) {
        widget* flag = GetWidget(HERO_POSITION_1_ID);
        remember->x = flag->x + (flag->width - remember->width) / 2;
        remember->y = flag->y - remember->height - 4;
        remember->show();
    }
    MakeHeroFilter();
    CheckFaces();

    if (gbRemoteOn && IsHost()) {
        SendPlayerPositions(NET_BROADCAST_DPID);
    }
    inAdvancedOptions = true;
}

void TSingleSelectionWindow::TurnOffScenarioOptions()
{
    GetWidget(SCENARIO_BACKGROUND_ID)->hide();
    Era::showScenarioLogo(this, true);
    GetWidget(NEW_LOAD_SAVE_TEXT_ID)->hide();
    for (i32 i = 0; i < g_scenarioListVisibleRows; ++i)
        GetWidget(i + SCENARIO_NAME_1_ID)->hide();
    fileSlider->hide();
    GetWidget(SMALL_FILTER_ID)->hide();
    GetWidget(MEDIUM_FILTER_ID)->hide();
    GetWidget(LARGE_FILTER_ID)->hide();
    GetWidget(EXTRALARGE_FILTER_ID)->hide();
    if (m_moreSizes) {
        for (i32 size = FILTER_180_ID; size <= FILTER_252_ID; ++size)
            GetWidget(size)->hide();
    }
    GetWidget(ALL_FILTER_ID)->hide();
    GetWidget(SORT_NUMBER_ID)->hide();
    GetWidget(SORT_SIZE_ID)->hide();
    GetWidget(k_sort_version)->hide();
    GetWidget(SORT_ALPHA_ID)->hide();
    GetWidget(SORT_VICTORY_ID)->hide();
    GetWidget(SORT_LOSS_ID)->hide();
    inScenarioOptions = false;
}

void TSingleSelectionWindow::TurnOffAdvancedOptions()
{
    if ((loadGameMode && !IsMultiPlayer()) || saveGameMode)
        return;
    if (!IsMultiPlayer())
        SetFocus(NO_WIDGET_ID);
    GetWidget(ADVANCED_BACKGROUND_ID)->hide();
    Era::showScenarioLogo(this, true);
    if (widget* remember = GetWidget(Era::MapSelection::Remember))
        remember->hide();
    durationSlider->hide();
    for (i32 i = 0; i < kNumPlayers; ++i) {
        GetWidget(i + HUMAN_CPU1_ID)->hide();
        GetWidget(i + HANDICAP1_ID)->hide();
        GetWidget(i + HERO_SETTING_1_ID)->hide();
        GetWidget(i + HERO_POSITION_1_ID)->hide();
        if (!IsMultiPlayer())
            GetWidget(i + PLAYER_NAME_EDIT_1)->hide();
        GetWidget(i + TOWN_LEFT1_ID)->hide();
        GetWidget(i + TOWN_RITE1_ID)->hide();
        GetWidget(i + HERO_LEFT1_ID)->hide();
        GetWidget(i + HERO_RITE1_ID)->hide();
        GetWidget(i + RES_LEFT1_ID)->hide();
        GetWidget(i + RES_RITE1_ID)->hide();
        GetWidget(i + FACE_ID_1)->hide();
        GetWidget(i + TOWN_ID_1)->hide();
        GetWidget(i + BONUS_ID_1)->hide();
    }
    GetWidget(PLAYER_HANDICAP_HEADER_ID)->hide();
    GetWidget(TURN_DURATION_HEADER_ID)->hide();
    GetWidget(m_townHeadingId)->hide();
    GetWidget(STARTING_HERO_HEADER_ID)->hide();
    GetWidget(STARTING_BONUS_HEADER_ID)->hide();
    netPlayerHandler.m_playerPos = NO_PLAYER_SEAT;
    inAdvancedOptions = false;
}

void TSingleSelectionWindow::turn_off_random_map()
{
    if (saveGameMode || (loadGameMode && !IsMultiPlayer()))
        return;

    GetWidget(SSW_RANDOM_MAP_BACKGROUND)->hide();
    Era::showScenarioLogo(this, true);
    // Debug only. Hide the button for immediate generation.
#ifdef _DEBUG
    GetWidget(const_create_map)->hide();
#endif
    if (m_moreSizes) {
        for (i32 i = const_180_map; i <= const_252_map; ++i)
            GetWidget(i)->hide();
    } else {
        GetWidget(const_map_size_label)->hide();
    }
    GetWidget(const_small_map)->hide();
    GetWidget(const_medium_map)->hide();
    GetWidget(const_large_map)->hide();
    GetWidget(const_huge_map)->hide();
    GetWidget(const_map_levels)->hide();
    GetWidget(const_human_positions_label)->hide();
    GetWidget(const_1_human)->hide();
    GetWidget(const_2_humans)->hide();
    GetWidget(const_3_humans)->hide();
    GetWidget(const_4_humans)->hide();
    GetWidget(const_5_humans)->hide();
    GetWidget(const_6_humans)->hide();
    GetWidget(const_7_humans)->hide();
    GetWidget(const_8_humans)->hide();
    GetWidget(const_random_humans)->hide();
    GetWidget(const_human_teams_label)->hide();
    GetWidget(const_no_human_teams)->hide();
    GetWidget(const_1_human_team)->hide();
    GetWidget(const_2_human_teams)->hide();
    GetWidget(const_3_human_teams)->hide();
    GetWidget(const_4_human_teams)->hide();
    GetWidget(const_5_human_teams)->hide();
    GetWidget(const_6_human_teams)->hide();
    GetWidget(const_7_human_teams)->hide();
    GetWidget(const_random_human_teams)->hide();
    GetWidget(const_computer_positions_label)->hide();
    GetWidget(const_no_computers)->hide();
    GetWidget(const_1_computer)->hide();
    GetWidget(const_2_computers)->hide();
    GetWidget(const_3_computers)->hide();
    GetWidget(const_4_computers)->hide();
    GetWidget(const_5_computers)->hide();
    GetWidget(const_6_computers)->hide();
    GetWidget(const_7_computers)->hide();
    GetWidget(const_random_computers)->hide();
    GetWidget(const_computer_teams_label)->hide();
    GetWidget(const_no_computer_teams)->hide();
    GetWidget(const_1_computer_team)->hide();
    GetWidget(const_2_computer_teams)->hide();
    GetWidget(const_3_computer_teams)->hide();
    GetWidget(const_4_computer_teams)->hide();
    GetWidget(const_5_computer_teams)->hide();
    GetWidget(const_6_computer_teams)->hide();
    GetWidget(const_random_computer_teams)->hide();
    GetWidget(const_water_label)->hide();
    GetWidget(const_no_water)->hide();
    GetWidget(const_normal_water)->hide();
    GetWidget(const_islands)->hide();
    GetWidget(const_random_water)->hide();
    GetWidget(const_monster_strength_label)->hide();
    GetWidget(const_weak_monsters)->hide();
    GetWidget(const_normal_monsters)->hide();
    GetWidget(const_strong_monsters)->hide();
    GetWidget(const_random_monsters)->hide();
    GetWidget(const_show_saved_random_maps)->hide();
    m_inRandomMapOptions = false;
}

bool TSingleSelectionWindow::ProcessRightSelect(i32 id)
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
        if (loadGameMode) {
            i32 nbr = id - FACE_ID_1;
            i32 heroId = gpGame->sSetup.startingHero[nbr];
            THeroID heroFace = GetDisplayFace(nbr);
            const char* faceName = GetHeroName(nbr);
            if (heroFace != eHeroNone) {
                hero* theHero = &gpGame->heroPool[heroId];
                CHeroDlg dlg(!saveGameMode && !loadGameMode);
                dlg.CreateWin(HeroPix[heroFace], faceName,
                              heroSpecificAbility, heroId,
                              theHero->GetSpecificAbilityTextShort(),
                              theHero->get_class_name());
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
            if (pPlayer->m_heroIndex == DEFAULT_HERO_INDEX
                && !HasRandomHero(id - FACE_ID_1)
                && !HasNonRandomHero(id - FACE_ID_1))
                noHero = true;
            if (noHero)
                break;

            i32 displayFace = GetDisplayFace(id - FACE_ID_1);
            if (pPlayer->m_heroIndex == DEFAULT_HERO_INDEX
                    && displayFace == eHeroNone) {
                CBonusDlg dlg(!saveGameMode && !loadGameMode);
                dlg.CreateWin((*GameText)[GENERAL_TEXT_SCENARIO_RANDOM_HERO_CAPTION], randomHero,
                              (*GameText)[GENERAL_TEXT_SETUP_RANDOM],
                              (*GameText)[GENERAL_TEXT_SCENARIO_RANDOM_HERO_DESCRIPTION]);
                dlg.DoModal(false);
            } else {
                i32 heroNbr = GetHeroInPos(id - FACE_ID_1);
                if (heroNbr != eHeroNone) {
                    hero* theHero = &gpGame->heroPool[heroNbr];
                    CHeroDlg dlg(!saveGameMode && !loadGameMode);
                    dlg.CreateWin(HeroPix[displayFace],
                                  GetHeroName(id - FACE_ID_1),
                                  heroSpecificAbility, heroNbr,
                                  theHero->GetSpecificAbilityTextShort(),
                                  theHero->get_class_name());
                    dlg.DoModal(false);
                }
            }
        }
        DisplayChat();
        DrawWindow(false);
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
        i32 gamePos = id - TOWN_ID_1;
        TTownType townType;
        if (loadGameMode)
            townType = gpGame->sSetup.alignment[gamePos];
        else {
            townType = GetDisplayTown(gamePos);
        }

        if (townType == eTownNeutral) {
            CBonusDlg dlg(!saveGameMode && !loadGameMode);
            dlg.CreateWin((*GameText)[GENERAL_TEXT_SCENARIO_RANDOM_TOWN_CAPTION], randomTown,
                          (*GameText)[GENERAL_TEXT_SETUP_RANDOM],
                          (*GameText)[GENERAL_TEXT_SCENARIO_RANDOM_TOWN_DESCRIPTION]);
            dlg.DoModal(false);
        } else {
            CTownDlg dlg(!saveGameMode && !loadGameMode);
            dlg.CreateWin(TownPix, townType * 2 + 2, townType);
            dlg.DoModal(false);
        }
        DisplayChat();
        DrawWindow(false);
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
        CBonusDlg dlg(!saveGameMode && !loadGameMode);
        i32 sprite = BONUS_FRAME_ARTIFACT;
        const char* header = "";
        const char* bonusEx = "";
        const char* desc = "";
        i32 bonus = NEW_MAP_BONUS_RANDOM;
        TTownType townType = eTownCastle;

        if (loadGameMode) {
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
            sprite = BONUS_FRAME_ARTIFACT;
            header = (*GameText)[GENERAL_TEXT_ARTIFACT_BONUS];
            desc = (*GameText)[GENERAL_TEXT_STARTING_ARTIFACT_DESCRIPTION];
            break;
        case NEW_MAP_BONUS_GOLD:
            sprite = BONUS_FRAME_GOLD;
            header = (*GameText)[GENERAL_TEXT_GOLD_BONUS];
            bonusEx = (*GameText)[GENERAL_TEXT_STARTING_GOLD_RANGE];
            desc = (*GameText)[GENERAL_TEXT_STARTING_GOLD_DESCRIPTION];
            break;
        case NEW_MAP_BONUS_RESOURCE:
            sprite = townType;
            if (townType == eTownConflux)
                sprite = eTownInferno;
            header = (*GameText)[GENERAL_TEXT_RESOURCE_BONUS];
            bonusEx = GetResourceBonusCaption(townType);
            desc = GetResourceBonusDescription(townType);
            break;
        case NEW_MAP_BONUS_RANDOM:
            sprite = BONUS_FRAME_RANDOM;
            header = (*GameText)[GENERAL_TEXT_RANDOM_BONUS];
            desc = (*GameText)[GENERAL_TEXT_STARTING_RANDOM_BONUS_DESCRIPTION];
            break;
        }

        // An unknown town can leave the resource sprite unassigned.
        if (sprite == -1) {
            sprite = 0;
        }

        dlg.CreateWin(header, Resource, sprite, bonusEx, desc);
        dlg.DoModal(false);
        DisplayChat();
        DrawWindow(false);
        this->Update();
        break;
    }

    case FLAG_RCLICK_ID: {
        CTeamAlignmentDlg dlg(!saveGameMode && !loadGameMode);
        dlg.CreateWin();
        dlg.DoModal(false);
        DisplayChat();
        DrawWindow(false);
        this->Update();
        break;
    }

    default:
        if (CHeroWindowEx::ProcessRightSelect(id)) {
            DisplayChat();
            DrawWindow(false);
            this->Update();
        }
        break;
    }

    return true;
}

i32 TSingleSelectionWindow::GetFileSpecNbr()
{
    if (gpGame->is_tutorial) {
        if (loadGameMode || saveGameMode)
            return 4;
        return 3;
    }
    return (loadGameMode || saveGameMode) + campaignMode;
}

void TSingleSelectionWindow::GetHeaders(
    std::vector<GameSelectionHeadersStruct>& headers)
{
    language::MapsMayHaveChanged();
    headers.clear();
    const char* directory = get_file_directory();
    std::string pattern = selectionPath(directory, fileSpec[GetFileSpecNbr()]);
    platform::FoundFile item;
    intptr_t search = platform::findFirst(pattern.c_str(), &item);
    if (search != -1) {
        GameSelectionHeadersStruct mapHeader;
        do {
            if (GetHeader(directory, item.name, &mapHeader) == 0
                && (!IsMultiPlayer() || mapHeader.m_header.maxNumHumanPlayers >= 2))
                headers.push_back(mapHeader);
        } while (platform::findNext(search, &item));
        platform::closeFind(search);
    }
    setMapHeaders(&headers);
}

// Never read.
// HighlightFile overwrites the initial false value on both paths.
void TSingleSelectionWindow::setMapHeaders(
    std::vector<GameSelectionHeadersStruct>* list)
{
    bool b;

    SelectionHeaders = *list;
    currentMap = 0;
    if (SelectionHeaders.size() == 0 && loadGameMode)
        notifyNoSaved = true;

    sortDirection = false;
    sortWhich = SORT_MAPS_BY_SIZE;
    SortMaps(SORT_MAPS_BY_VERSION, false, false);

    if (SelectionHeaders.size() > 0) {
        fileSlider->SetResolution(
            SelectionHeaders.size() - g_scenarioListVisibleRows + 1);
        b = false;
        if (saveGameMode || loadGameMode)
            b = HighlightFile(lastSaveName);
        else
            b = HighlightFile(g_mapFileName);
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

i32 TSingleSelectionWindow::GetHeader(const char* dir, const char* cFilename,
                                      GameSelectionHeadersStruct* pHeader)
{
    i32 gameFileProblem = 0;

    if (strlen(cFilename) >= sizeof(gpGame->sSetup.cFilename))
        return 1;
    strcpy(gpGame->sSetup.m_path, dir);
    strcpy(gpGame->sSetup.cFilename, cFilename);
    gpGame->sSetup.bThisFileInitialized = 0;

    if (!saveGameMode)
        gpGame->SetupOrigData();

    if (loadGameMode || saveGameMode) {
        if (pHeader->m_saved.load(NULL))
            return 1;
        pHeader->m_header = pHeader->m_saved.get_map_header();
        pHeader->m_setup = pHeader->m_saved.get_setup();
    } else {
        gpGame->initialize_new_game(1, 0, NULL, NULL);
        if (!gpGame->sSetup.bThisFileInitialized)
            return 1;
        pHeader->m_header = gpGame->sMapHeader;
        pHeader->m_setup = gpGame->sSetup;
    }

    memcpy(pHeader->m_heroAvailability, gpGame->heroAllocInfo,
           sizeof(pHeader->m_heroAvailability));
    CharacterSet::copy(pHeader->m_title, pHeader->m_header.Name.original().c_str(),
                       sizeof(pHeader->m_title) - 1);
    CharacterSet::copy(pHeader->m_description,
                       pHeader->m_header.Description.original().c_str(),
                       sizeof(pHeader->m_description) - 1);

    platform::FileHandle hFile = platform::openForReading(selectionPath(dir, cFilename).c_str());
    if (hFile != platform::noFile) {
        platform::getFileTime(hFile, &pHeader->m_fileTime);
        platform::closeFile(hFile);
    }

    if (loadGameMode || saveGameMode) {
        if (pHeader->m_saved.get_version() < SAVE_FORMAT_FIRST_AB
            && (pHeader->m_saved.get_version() < SAVE_FORMAT_FIRST_ROE
                || pHeader->m_saved.get_version() > SAVE_FORMAT_LAST_ROE)) {
            strcpy(pHeader->m_title, (*GameText)[GENERAL_TEXT_OLD_MAP_FORMAT_LABEL]);
            strcpy(pHeader->m_description, (*GameText)[GENERAL_TEXT_MAP_DATA_INVALID]);
        }
        if (gameFileProblem) {
            // Unreachable. Nothing sets the problem flag.
            strcpy(pHeader->m_title, (*GameText)[GENERAL_TEXT_FILE_CORRUPTED]);
            strcpy(pHeader->m_description, (*GameText)[GENERAL_TEXT_MAP_DATA_INVALID]);
        } else if (compareIgnoringCase(pHeader->m_setup.cFilename,
                                       (*GameText)[GENERAL_TEXT_AUTOSAVE_NAME],
                                       strlen((*GameText)[GENERAL_TEXT_AUTOSAVE_NAME])) == 0) {
            strcpy(pHeader->m_title, (*GameText)[GENERAL_TEXT_AUTOSAVE_NAME]);
        }
    } else {
        if (pHeader->m_header.iVersion != MAP_FORMAT_SHADOW_OF_DEATH
            && pHeader->m_header.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
            && pHeader->m_header.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE
            && !Era::wogMap(pHeader->m_header.iVersion)) {
            pHeader->m_header.m_lossCondition.Type = eLCNone;
            pHeader->m_header.m_victoryCondition.Type = eVCNone;
            pHeader->m_header.iDifficulty = GAME_DIFFICULTY_EASY;
            strcpy(pHeader->m_title, (*GameText)[GENERAL_TEXT_OLD_MAP_FORMAT_LABEL]);
            strcpy(pHeader->m_description, (*GameText)[GENERAL_TEXT_MAP_FORMAT_OUTDATED]);
        } else if (!pHeader->m_header.IsPlayable) {
            strcpy(pHeader->m_description, (*GameText)[GENERAL_TEXT_MAP_NOT_PLAYABLE]);
        } else if (Era::wogMap(pHeader->m_header.iVersion) && Era::ownScripts(dir, cFilename)) {
            pHeader->m_header.Description = std::string(Era::ownScriptsNote()) + "\n\n"
                + pHeader->m_header.Description.original();
            CharacterSet::copy(pHeader->m_description,
                               pHeader->m_header.Description.original().c_str(),
                               sizeof(pHeader->m_description) - 1);
        }
    }
    return gameFileProblem;
}

// UpdateGameVars selects the current row. The same transfer installs
// the temporary row before and after random map generation.
void TSingleSelectionWindow::update_game_vars(
    GameSelectionHeadersStruct& header)
{
    gpGame->sSetup = header.m_setup;
    memcpy(gpGame->heroAllocInfo, header.m_heroAvailability,
           sizeof(header.m_heroAvailability));
    gpGame->sMapHeader.AssignData(&header.m_header, header.m_title,
                                 header.m_description);
    gpGame->sSetup.turnDuration = static_cast<i8>(durationIndex);
    gpGame->sSetup.difficulty = static_cast<i8>(lastDiff);
    m_descriptionWidget->set_text(header.get_description());
    update_code_page();
}

// The button shows the letters in which the selected scenario is read, with a
// question mark while nobody and nothing has told which ones it has.
void TSingleSelectionWindow::update_code_page()
{
    language::EMapCodePage source;
    i32 page = language::CodePageOf(get_current_map(), source);
    if (source == language::MAP_CODE_PAGE_NONE || source == language::MAP_CODE_PAGE_NAMED) {
        m_codePageButton->hide();
        return;
    }
    std::string label = language::LettersOf(page);
    if (source == language::MAP_CODE_PAGE_UNKNOWN)
        label += " ?";
    m_codePageButton->SetText(label.c_str());
    m_codePageButton->show();
}

// The player's choice is kept for the scenario's file. After the last page
// comes what the game finds itself.
void TSingleSelectionWindow::next_code_page()
{
    language::ChooseNextCodePage(get_current_map());
    if (currentMap >= 0 && static_cast<u32>(currentMap) < SelectionHeaders.size())
        m_descriptionWidget->set_text(SelectionHeaders[currentMap].get_description());
    update_code_page();
    DrawWindow(false);
    this->Update();
}

// Setting the description can run widget code. In load mode, resolve the
// selected row again before copying both player tables.
void TSingleSelectionWindow::UpdateGameVars()
{
    if (SelectionHeaders.size() == 0)
        return;

    if (m_randomMapSelected) {
        update_game_vars(m_localHeader);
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

    // Retail bug: the strict comparison admits an index equal to the size,
    // one past the last map. An empty list was already handled above.
    if (SelectionHeaders.size() < static_cast<u32>(currentMap))
        return;

    update_game_vars(SelectionHeaders[currentMap]);

    if (campaignMode)
        gpGame->sSetup.turnDuration = TURN_DURATION_UNLIMITED;

    if (loadGameMode) {
        GameSelectionHeadersStruct& loaded = SelectionHeaders[currentMap];
        memcpy(gpGame->playerDead, loaded.m_saved.get_player_dead(),
               sizeof(loaded.m_saved.m_playerDead));
        memcpy(g_wasHuman, loaded.m_saved.get_was_human(),
               sizeof(loaded.m_saved.m_wasHuman));
    }
}

bool TSingleSelectionWindow::canPickForComputers() const
{
    return !loadGameMode && !saveGameMode && !campaignMode && !gbRemoteOn &&
        Era::installed() && Era::generationEnabled();
}

// 0x4BFC27 and 0x4C9E03. Both reserving heroes and placing them in the
// starting towns follow the choices made in this window.
bool Era::startingWithComputers()
{
    return g_scenarioSelectionWindow && g_scenarioSelectionWindow->canPickForComputers();
}

// The digits of the keypad with its minus, plus and point.
static bool keypadKey(i32 scan) { return scan >= KEYCODE_KP_7 && scan <= KEYCODE_DELETE; }

// GEM 0x10008560 runs after IgnoreKey and before the field interprets
// Home, End and Delete. The save window keeps its filename controls.
i32 Era::textEntryScanCode(i32 scan)
{
    if (!keypadKey(scan) || !gpWindowManager)
        return scan;
    const heroWindow* front = gpWindowManager->GetTopWindow();
    if (!front || (front == g_scenarioSelectionWindow && g_scenarioSelectionWindow->saveGameMode) ||
        (!plugins() && !installed()))
        return scan;
    // The keypad shares scan codes with the navigation keys, which write
    // nothing. Minus and plus already type normally.
    const char typed = platform::keypadCharacter(static_cast<platform::Key>(scan));
    if (!typed)
        return scan;
    if (scan == KEYCODE_DELETE)
        return KEYCODE_PERIOD;
    // The row of digits begins with 1 and ends with 0.
    return KEYCODE_1 + (typed == '0' ? 9 : typed - '1');
}

void TSingleSelectionWindow::MakeHeroFilter(const THeroID* remembered)
{
    THeroClass heroClass1;
    THeroClass heroClass2;
    CNetPlayerHandlerPlayer* pPlayer;
    i32 i;
    TTownType town;
    THeroID hero_id;

    if (saveGameMode)
        return;
    if (canPickForComputers()) {
        m_selection.rebuild(*this, remembered);
        return;
    }
    for (i = 0; i < kNumPlayers; ++i) {
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;
        if (loadGameMode && gpGame->playerDead[i])
            continue;
        pPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pPlayer)
            continue;
        town = GetDisplayTown(i);
        if (town == eTownNeutral)
            continue;
        switch (town) {
        case eTownCastle:
            heroClass1 = eClassKnight;
            heroClass2 = eClassCleric;
            break;
        case eTownRampart:
            heroClass1 = eClassDruid;
            heroClass2 = eClassRanger;
            break;
        case eTownTower:
            heroClass1 = eClassWizard;
            heroClass2 = eClassAlchemist;
            break;
        case eTownInferno:
            heroClass1 = eClassPagan;
            heroClass2 = eClassHeretic;
            break;
        case eTownNecropolis:
            heroClass1 = eClassDeathKnight;
            heroClass2 = eClassNecromancer;
            break;
        case eTownDungeon:
            heroClass1 = eClassOverlord;
            heroClass2 = eClassWarlock;
            break;
        case eTownStronghold:
            heroClass1 = eClassBarbarian;
            heroClass2 = eClassBattleMage;
            break;
        case eTownFortress:
            heroClass1 = eClassBeastmaster;
            heroClass2 = eClassWitch;
            break;
        case eTownConflux:
            heroClass1 = eClassPlaneswalker;
            heroClass2 = eClassElementalist;
            break;
        default:
            heroClass1 = eClassKnight;
            heroClass2 = eClassCleric;
            break;
        }
        pPlayer->m_availableHeroesCount = 0;
        for (hero_id = THeroID(0); hero_id < kNumHeroes; hero_id = THeroID(hero_id + 1)) {
            if (gpGame->heroAllocInfo[hero_id] == hero::HERO_AVAILABILITY_FREE
                    && (akHeroTraits[hero_id].m_class == heroClass1
                        || akHeroTraits[hero_id].m_class == heroClass2)) {
                const std::map<THeroID, CMapHeaderData::t_hero_customization>& setups =
                    gpGame->sMapHeader.m_heroPlayerSetups;
                std::map<THeroID, CMapHeaderData::t_hero_customization>::const_iterator it = setups.find(hero_id);
                if (it == setups.end() || it->second.m_players[i]) {
                    pPlayer->m_availableHeroes[pPlayer->m_availableHeroesCount] = hero_id;
                    ++pPlayer->m_availableHeroesCount;
                    if (pPlayer->m_availableHeroesCount >= MAX_AVAILABLE_HEROES)
                        break;
                }
            }
        }
    }
}

// Release all 163 regular portraits and the random portrait.
TSingleSelectionWindow::~TSingleSelectionWindow()
{
    i32 i;

    if (!loadGameMode && !saveGameMode && gbRemoteOn) {
        if (pDPlay)
            pDPlay->SetNetMsgHandler(NULL);
    }

    delete flagBack;

    for (i = 0; i < kNumPlayers; ++i) {
        ResourceManager::Dispose(Panels[i]);
        ResourceManager::Dispose(Flags[i]);
    }

    ResourceManager::Dispose(Resource);
    for (i = 0; i < i32(kNumHeroPortraits) + 1; ++i) {
        if (HeroPix[i])
            ResourceManager::Dispose(HeroPix[i]);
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

    g_scenarioSelectionWindow = NULL;
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        delete *it;
    }

    if (saveGameMode) {
        BackupGameHeaders(gpGame, saveHeader);
        delete saveHeader;
        saveHeader = NULL;
    }
}

// Saved games display the cached map title. Ordinary scenarios use the
// filename. GetMapName supplies the complementary text.
const char* TSingleSelectionWindow::GetFileName(i32 which)
{
    if (which == -1) {
        return gpGame->sMapHeader.Name.shown(MAP_TEXT_NAME);
    }
    if (loadGameMode != 0 || saveGameMode != 0) {
        const char* mapName;
        if (SelectionHeaders.size() > 0
                && SelectionHeaders.size() > static_cast<u32>(which))
            mapName = SelectionHeaders[which].get_title();
        else
            mapName = (*GameText)[GENERAL_TEXT_EMPTY];
        if (strlen(mapName) == 0)
            mapName = (*GameText)[GENERAL_TEXT_UNNAMED];
        return mapName;
    }
    return SelectionHeaders[which].m_setup.cFilename;
}

const char* TSingleSelectionWindow::GetMapName(i32 which)
{
    if (m_randomMapSelected != 0)
        return (*GameText)[GENERAL_TEXT_RANDOM_MAP_SCENARIO_NAME];
    if (which == -1)
        return gpGame->sSetup.cFilename;
    if (loadGameMode || saveGameMode)
        return SelectionHeaders[which].m_setup.cFilename;
    const char* mapName;
    if (which >= 0
            && SelectionHeaders.size() > static_cast<u32>(which))
        mapName = SelectionHeaders[which].get_title();
    else
        mapName = (*GameText)[GENERAL_TEXT_EMPTY];
    if (strlen(mapName) == 0)
        mapName = (*GameText)[GENERAL_TEXT_UNNAMED];
    return mapName;
}

void GetVCText(VictoryConditionStruct* vc, char* sText)
{
    strcpy(sText, VictoryText[vc->Type + 1]);
    if (vc->Type != eVCNone && vc->AllowNormalVictory)
        sprintf(sText,
                "%s %s %s",
                VictoryText[vc->Type + 1],
                (*GameText)[GENERAL_TEXT_OR], VictoryText[0]);
    else
        strcpy(sText, VictoryText[vc->Type + 1]);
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
    bigFont->DrawBoundedString(
        (loadGameMode == 0 && saveGameMode == 0) ? GetMapName(currentMap)
                                             : GetFileName(currentMap),
        gpWindowManager->screenBitmap,
        422, 45, 324, 30, font::HEADING_HIGHLIGHT, font::LEFT_JUSTIFIED);
    if (m_moreSizes) {     // 0x10017460
        i32 size = 0;
        if (m_randomMapSelected)
            size = m_mapSize;
        else if (static_cast<u32>(currentMap) < SelectionHeaders.size())
            size = SelectionHeaders[currentMap].m_header.Size;
        else if (saveGameMode)
            size = mp->Size;
        const std::string text = Era::sizeText(size);
        if (!text.empty())
            tinyFont->DrawBoundedString(text.c_str(), gpWindowManager->screenBitmap, 712, 55, 35, 16,
                                        font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    }
    if (currentMap != -1
            && (loadGameMode != 0 || saveGameMode != 0 || m_randomMapMode != 0)) {
        char tempText[100];
        platform::FileDate date =
            platform::localFileDate(m_fileHeaders[currentMap].m_fileTime);
        sprintf(tempText,
                m_moreSizes ? "%02d.%02d.%d, %d:%02d" : "%d/%d/%d - %d:%02d",
                date.month, date.day, date.year, date.hour, date.minute);
        smallFont->DrawBoundedString(tempText,
            gpWindowManager->screenBitmap, 422, 27, 278, 18, font::WHITE, font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    }
    smallFont->DrawBoundedString(cDifficulty[mp->iDifficulty],
        gpWindowManager->screenBitmap, 414, 454, 89, 48, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    char sTemp[256];
    sprintf(sTemp, "%u%%",
            difficultyRating[gpGame->sSetup.difficulty]);
    smallFont->DrawBoundedString(sTemp,
        gpWindowManager->screenBitmap, 666, 454, 83, 48, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    if (chatShowing == 0) {
        char lcText[256];
        char vcText[256];
        GetVCText(vc, vcText);
        GetLCText(lc, lcText);
        smallFont->DrawBoundedString(vcText,
            gpWindowManager->screenBitmap, 456, 305, 288, 32, font::WHITE, font::VERT_CENTER_JUSTIFIED);
        smallFont->DrawBoundedString(lcText,
            gpWindowManager->screenBitmap, 456, 364, 288, 32, font::WHITE, font::VERT_CENTER_JUSTIFIED);
        // Each sprite has one frame per editor condition and a final
        // frame for the standard rule. Victory type 11 shares that frame.
        if (vc->Type >= 0 && vc->Type <= kNumVictoryConditionTypes)
            VictoryIcon->Draw(0, vc->Type, 0, 0,
                VictoryIcon->GetWidth(), VictoryIcon->GetHeight(),
                gpWindowManager->screenBitmap, 420, 308, false, true);
        else
            VictoryIcon->Draw(0, kNumVictoryConditionTypes, 0, 0,
                VictoryIcon->GetWidth(), VictoryIcon->GetHeight(),
                gpWindowManager->screenBitmap, 420, 308, false, true);
        if (lc->Type >= 0)
            LossIcon->Draw(0, lc->Type, 0, 0,
                LossIcon->GetWidth(), LossIcon->GetHeight(),
                gpWindowManager->screenBitmap, 420, 365, false, true);
        else
            LossIcon->Draw(0, kNumLossConditionTypes, 0, 0,
                LossIcon->GetWidth(), LossIcon->GetHeight(),
                gpWindowManager->screenBitmap, 420, 365, false, true);
    }
}

i32 TSingleSelectionWindow::Update()
{
    NewSMapHeader* mp = &gpGame->sMapHeader;
    VictoryConditionStruct* vc;
    LossConditionStruct* lc;
    i32 i;
    char temp[100];

    if (!receivedMaps) {
        if (!IsHost()) {
            smallFont->DrawBoundedString(
                (*GameText)[GENERAL_TEXT_RECEIVING_MAP_HEADERS], gpWindowManager->screenBitmap,
                433, 46, 210, 23, font::WHITE, font::VERT_CENTER_JUSTIFIED);
            gpWindowManager->UpdateScreen();
        }
        return 1;
    }
    DrawBasicMapInfo();
    if (inScenarioOptions) {
        i32 rows = g_scenarioListVisibleRows;
        if (SelectionHeaders.size() < static_cast<u32>(g_scenarioListVisibleRows))
            rows = SelectionHeaders.size();
        if (!m_moreSizes)
            smallFont->DrawBoundedString(
                (*GameText)[GENERAL_TEXT_MAP_SIZES], gpWindowManager->screenBitmap,
                25, 52, 132, 32, font::PRIMARY_HIGHLIGHT, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        for (i = 0; i < rows; ++i) {
            i32 textColor;
            i32 y = i * 25 + 122;
            if (currentMap == i + currentIndex)
                textColor = font::WHITE_HIGHLIGHT;
            else
                textColor = font::WHITE;
            if (SelectionHeaders.size() > static_cast<u32>(i + currentIndex)) {
                mp = &SelectionHeaders[i + currentIndex].m_header;
                vc = &mp->m_victoryCondition;
                lc = &mp->m_lossCondition;
                i32 frame;
                // ScSelC.def orders the icons by game version.
                switch (mp->iVersion) {
                case MAP_FORMAT_RESTORATION_OF_ERATHIA:
                    frame = GAME_VERSION_ROE;
                    break;
                case MAP_FORMAT_ARMAGEDDONS_BLADE:
                    frame = GAME_VERSION_AB;
                    break;
                case MAP_FORMAT_SHADOW_OF_DEATH:
                    frame = GAME_VERSION_SOD;
                    break;
                default:
                    frame = -1;
                    break;
                }
                const i32 wogFrame = Era::versionFrame(mp->iVersion, m_versionIcon);
                if (wogFrame >= 0)
                    frame = wogFrame;
                if ((saveGameMode != 0 || loadGameMode != 0)
                        && SelectionHeaders[i + currentIndex].m_saved.m_campaignGame != 0) {
                    switch (SelectionHeaders[i + currentIndex].m_saved.m_campaign.iCurrentCampaign) {
                    case CAMPAIGN_GOOD1:
                    case CAMPAIGN_GOOD2:
                    case CAMPAIGN_NEUTRAL1:
                    case CAMPAIGN_GOOD3:
                    case CAMPAIGN_EVIL1:
                    case CAMPAIGN_EVIL2:
                    case CAMPAIGN_SECRET1:
                        frame = GAME_VERSION_ROE;
                        break;
                    case CAMPAIGN_AB:
                    case CAMPAIGN_BLOOD:
                    case CAMPAIGN_SLAYER:
                    case CAMPAIGN_FESTIVAL:
                    case CAMPAIGN_FOOL:
                    case CAMPAIGN_FIRE:
                        frame = GAME_VERSION_AB;
                        break;
                    case CAMPAIGN_CRAG:
                    case CAMPAIGN_YOG:
                    case CAMPAIGN_GEM:
                    case CAMPAIGN_GELU:
                    case CAMPAIGN_SANDRO:
                    case CAMPAIGN_FINAL:
                    case CAMPAIGN_SECRET:
                        // WoG sets this campaign group to frame 3 at 0x584A2F.
                        frame = wogFrame >= 0 ? wogFrame : GAME_VERSION_SOD;
                        break;
                    }
                }
                sprintf(temp,
                        "%d/%d",
                        mp->numPlayers,
                        SelectionHeaders[i + currentIndex].m_header.maxNumHumanPlayers);
                smallFont->DrawBoundedString(
                    temp, gpWindowManager->screenBitmap,
                    26, y, 30, 25, font::TColor(textColor), font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
                const char* larger = Era::sizeLetters(mp->Size);
                strcpy(temp,
                       mp->Size == MAP_DIMENSION_SMALL
                           ? (*GameText)[GENERAL_TEXT_MAP_SIZE_SMALL_ABBREVIATION]
                       : mp->Size == MAP_DIMENSION_MEDIUM
                           ? (*GameText)[GENERAL_TEXT_MAP_SIZE_MEDIUM_ABBREVIATION]
                       : mp->Size == MAP_DIMENSION_LARGE
                           ? (*GameText)[GENERAL_TEXT_MAP_SIZE_LARGE_ABBREVIATION]
                       : larger
                           ? larger
                           : (*GameText)[GENERAL_TEXT_MAP_SIZE_EXTRA_LARGE_ABBREVIATION]);
                smallFont->DrawBoundedString(
                    temp, gpWindowManager->screenBitmap,
                    59, y, 30, 25, font::TColor(textColor), font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
                if (frame >= 0)
                    m_versionIcon->Draw(0, frame, 0, 0,
                        m_versionIcon->GetWidth(), m_versionIcon->GetHeight(),
                        gpWindowManager->screenBitmap, 91, y + 1, false, true);
                smallFont->DrawBoundedString(
                    GetMapName(i + currentIndex),
                    gpWindowManager->screenBitmap,
                    125, y, 184, 25, font::TColor(textColor), font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
                if (vc->Type >= 0 && vc->Type <= kNumVictoryConditionTypes)
                    VictoryIcon->Draw(0, vc->Type, 0, 0,
                        VictoryIcon->GetWidth(), VictoryIcon->GetHeight(),
                        gpWindowManager->screenBitmap, 309, y + 1, false, true);
                else
                    VictoryIcon->Draw(0, kNumVictoryConditionTypes, 0, 0,
                        VictoryIcon->GetWidth(), VictoryIcon->GetHeight(),
                        gpWindowManager->screenBitmap, 309, y + 1, false, true);
                if (lc->Type >= 0)
                    LossIcon->Draw(0, lc->Type, 0, 0,
                        LossIcon->GetWidth(), LossIcon->GetHeight(),
                        gpWindowManager->screenBitmap, 342, y + 1, false, true);
                else
                    LossIcon->Draw(0, kNumLossConditionTypes, 0, 0,
                        LossIcon->GetWidth(), LossIcon->GetHeight(),
                        gpWindowManager->screenBitmap, 342, y + 1, false, true);
            }
        }
    }
    if (inAdvancedOptions) {
        UpdateNames();
        bigFont->DrawBoundedString(
            (*GameText)[GENERAL_TEXT_ADVANCED_OPTIONS], gpWindowManager->screenBitmap,
            58, 24, 334, 25, font::HEADING_HIGHLIGHT, font::CENTER_JUSTIFIED);
        smallFont->DrawBoundedString(
            (*GameText)[GENERAL_TEXT_ADVANCED_OPTIONS_HELP], gpWindowManager->screenBitmap,
            58, 48, 334, 34, font::WHITE, font::CENTER_JUSTIFIED);
        smallFont->DrawBoundedString(
            TurnDurations[gpGame->sSetup.turnDuration],
            gpWindowManager->screenBitmap, 256, 556, 134, 18, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        i32 nextColor = 0;
        for (i = 0; i < kNumPlayers; ++i) {
            if (gpGame->sSetup.playerPos[i] < 0)
                continue;
            if (loadGameMode && gpGame->playerDead[i])
                continue;
            DrawHeroAdvancedOption(i, false, nextColor);
            ++nextColor;
        }
    }
    if (m_inRandomMapOptions) {
        bigFont->DrawBoundedString(
            (*GameText)[GENERAL_TEXT_RANDOM_MAP_SETUP], gpWindowManager->screenBitmap,
            58, 24, 334, 25, font::HEADING_HIGHLIGHT, font::CENTER_JUSTIFIED);
        if (!m_moreSizes)
            smallFont->DrawBoundedString(
                (*GameText)[GENERAL_TEXT_RANDOM_MAP_SETUP_HELP], gpWindowManager->screenBitmap,
                58, 48, 334, 34, font::WHITE, font::CENTER_JUSTIFIED);
        updateRandomMapOptionWidgets();
    }
    gpWindowManager->UpdateScreen();
    return 1;
}

void TSingleSelectionWindow::DoModal(bool fade)
{
    if ((loadGameMode == 0 && saveGameMode == 0)
            || (loadGameMode != 0 && IsMultiPlayer()))
        durationSlider->SetState(TURN_DURATION_COUNT); // Clamps to unlimited.
    gpWindowManager->DoDialogDraw(this,
        heroWindow::HeroWindowHandler, ::Update, 0);
}

// Assign the joining player to the first free human seat.
bool TSingleSelectionWindow::SetNewPlayerSlot(u32 dpid)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayer(dpid);
    if (!player)
        return false;
    NewSMapHeader* mp = &gpGame->sMapHeader;
    for (i32 i = 0; i < kNumPlayers; ++i) {
        if (!netPlayerHandler.GetPlayerInPos(i)
                && mp->PlayerSlotAttributes[i].CanBeHuman) {
            if (loadGameMode && gpGame->playerDead[i])
                continue;
            player->m_playerPos = i;
            return true;
        }
    }
    return false;
}

// Multiplayer fills former human seats first when loading. A single
// player takes the first human-only seat, then any human-capable seat,
// then any enabled seat.
void TSingleSelectionWindow::SetHumanSlot()
{
    NewSMapHeader* mp;
    i32 i;

    if (saveGameMode)
        return;
    UpdateGameVars();
    mp = &gpGame->sMapHeader;
    for (i = 0; i < kNumPlayers; ++i) {
        netPlayerHandler.m_humanPlayers[i].m_playerPos = NO_PLAYER_SEAT;
        if (loadGameMode && gpGame->playerDead[i])
            mp->PlayerSlotAttributes[i].CanBeHuman = 0;
    }
    if (IsMultiPlayer()) {
        if (loadGameMode) {
            i32 i;
            for (i = 0; i < kNumPlayers; ++i) {
                if (g_wasHuman[i]
                        && mp->PlayerSlotAttributes[i].CanBeHuman) {
                    i32 iFreePlayer = netPlayerHandler.GetUnassignedPlayerPos();
                    if (iFreePlayer == NO_NET_PLAYER)
                        break;
                    netPlayerHandler.m_humanPlayers[iFreePlayer].m_playerPos = i;
                }
            }
            for (i = 0; i < kNumPlayers; ++i) {
                if (mp->PlayerSlotAttributes[i].CanBeHuman
                        && !netPlayerHandler.GetPlayerInPos(i)) {
                    i32 iFreePlayer = netPlayerHandler.GetUnassignedPlayerPos();
                    if (iFreePlayer == NO_NET_PLAYER)
                        break;
                    netPlayerHandler.m_humanPlayers[iFreePlayer].m_playerPos = i;
                }
            }
        } else {
            i32 i;
            for (i = 0; i < kNumPlayers; ++i) {
                if (mp->PlayerSlotAttributes[i].CanBeHuman) {
                    i32 iFreePlayer = netPlayerHandler.GetUnassignedPlayerPos();
                    if (iFreePlayer == NO_NET_PLAYER)
                        break;
                    netPlayerHandler.m_humanPlayers[iFreePlayer].m_playerPos = i;
                }
            }
        }
    } else {
        i32 x;
        for (x = 0; x < kNumPlayers; ++x) {
            if (mp->PlayerSlotAttributes[x].CanBeHuman
                    && !mp->PlayerSlotAttributes[x].CanBeComputer) {
                if (!IsMultiPlayer()) {
                    for (i32 q = x; q < kNumPlayers; ++q) {
                        mp->PlayerSlotAttributes[q].CanBeHuman = 0;
                        mp->PlayerSlotAttributes[q].CanBeComputer = 1;
                    }
                }
                if (IsHost() && SelectionHeaders.size() > 0) {
                    CNetPlayerHandlerPlayer* player;
                    player = GetThisPlayer();
                    if (player) {
                        GameSelectionHeadersStruct* header;
                        if (m_randomMapSelected)
                            header = &m_localHeader;
                        else
                            header = &SelectionHeaders[currentMap];
                        player->m_playerPos = x;
                        player->m_townType = header->m_setup.alignment[x];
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
        CNetPlayerHandlerPlayer* player = GetThisPlayer();
        if (player)
            player->m_playerPos = NO_PLAYER_SEAT;
    }
}

// Ignore sort clicks during a header transfer. Clicking the same column
// reverses its direction.
void TSingleSelectionWindow::OnSortMaps(i32 how)
{
    if (pNewPlayerUpdateMan && pNewPlayerUpdateMan->IsSendingHeaders())
        return;
    if (sortWhich == how)
        sortDirection ^= true;
    else {
        sortDirection = false;
        sortWhich = how;
    }
    SortMaps(how, true, true);
    SetCurrentMap(0, true);
}

// Sort the source list before filtering it into the visible rows.
void TSingleSelectionWindow::SortMaps(i32 how, bool sendSortMsg,
                                      bool bUpdate)
{
    i32 x;
    std::vector<GameSelectionHeadersStruct>& src = get_header_list();
    currentIndex = 0;
    currentMap = 0;
    switch (how) {
    case SORT_MAPS_BY_NAME:
        originalSort(src.begin(), src.end(),
                     f_alpha_compare(sortDirection, saveGameMode || loadGameMode));
        break;
    case SORT_MAPS_BY_PLAYERS:
        originalSort(src.begin(), src.end(),
                     f_number_compare(sortDirection));
        break;
    case SORT_MAPS_BY_VERSION:
        originalSort(src.begin(), src.end(),
                     f_version_compare(sortDirection, saveGameMode || loadGameMode));
        break;
    case SORT_MAPS_BY_SIZE:
        originalSort(src.begin(), src.end(),
                     f_size_compare(sortDirection));
        break;
    case SORT_MAPS_BY_VICTORY:
        originalSort(src.begin(), src.end(),
                     f_victory_compare(sortDirection));
        break;
    case SORT_MAPS_BY_LOSS:
        originalSort(src.begin(), src.end(),
                     f_loss_compare(sortDirection));
        break;
    }
    SelectionHeaders.clear();
    for (x = 0; x < src.size(); ++x) {
        if (filter_shows(src[x].m_header.Size)) {
            SelectionHeaders.push_back(src[x]);
        }
    }
    if (gbRemoteOn && IsHost() && sendSortMsg) {
        CSortMapsMsg msg(how, sortDirection);
        TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
    }
    if (SelectionHeaders.size() > 0)
        UpdateGameVars();
    fileSlider->SetState(currentIndex);
    if (bUpdate) {
        DrawWindow(false);
        this->Update();
    }
}

void TSingleSelectionWindow::UpdateAllyEnemyFlags(bool update)
{
    i32 enemy_count = 0;
    i32 ally_count = 0;

    if (saveGameMode || (loadGameMode && !IsMultiPlayer()))
        return;

    if (!flagBack->IsSaved())
        flagBack->Save(456, 402);
    else if (update)
        flagBack->Restore(false);

    i32 playerPos = 0;
    CNetPlayerHandlerPlayer* player;
    if (saveGameMode) {
        playerPos = gpGame->GetLocalPlayerGamePos();
    } else {
        player = GetThisPlayer();
        if (!player)
            return;
        playerPos = player->m_playerPos;
    }

    for (i32 i = 0; i < kNumPlayers; ++i) {
        GetWidget(i + ENEMY_FLAG1_ID)->hide();
        GetWidget(i + ALLY_FLAG1_ID)->hide();

        if (gpGame->sSetup.playerPos[i] < 0)
            continue;

        if (gpGame->OnSameTeam(i, playerPos)) {
            GetWidget(ally_count + ALLY_FLAG1_ID)->show();
            GetWidget(ally_count + ALLY_FLAG1_ID)->send_message(
                widget::WIDGET_SET_ICON_FRAME, i);
            ++ally_count;
        } else {
            GetWidget(enemy_count + ENEMY_FLAG1_ID)->show();
            GetWidget(enemy_count + ENEMY_FLAG1_ID)->send_message(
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

void TSingleSelectionWindow::SetCurrentMap(i32 map, bool bUpdate)
{
    if (map >= static_cast<i32>(SelectionHeaders.size()))
        return;
    message msg;
    mapChanged = currentMap != map || saveGameMode;
    currentMap = map;
    if (currentMap != -1 || m_randomMapSelected) {
        if (m_randomMapSelected)
            m_currentHeader = &m_localHeader;
        else
            m_currentHeader = &SelectionHeaders[currentMap];
        if (saveGameMode) {
            strcpy(lastSaveName, m_currentHeader->m_setup.cFilename);
            strtok(lastSaveName,
                   ".");
            lastDiff = m_currentHeader->m_setup.difficulty;
        } else if (loadGameMode) {
            strcpy(lastSaveName, m_currentHeader->m_setup.cFilename);
            lastDiff = m_currentHeader->m_setup.difficulty;
            durationIndex = m_currentHeader->m_setup.turnDuration;
            if (durationSlider)
                durationSlider->SetState(durationIndex);
        } else {
            strcpy(g_mapFileName, m_currentHeader->m_setup.cFilename);
        }
        UpdateGameVars();
        for (i32 i = 0; i < kNumPlayers; ++i) {
            netPlayerHandler.m_humanPlayers[i].m_heroIndex = DEFAULT_HERO_INDEX;
            netPlayerHandler.m_humanPlayers[i].m_townType = eTownNeutral;
            netPlayerHandler.m_computerPlayers[i].m_heroIndex = DEFAULT_HERO_INDEX;
            netPlayerHandler.m_computerPlayers[i].m_townType = eTownNeutral;
        }
        SetHumanSlot();
        MakeHeroFilter();
        if (saveGameMode) {
            saveGameEdit->SetText(lastSaveName);
            saveGameEdit->Draw();
        }
        msg.id = MESSAGE_WIDGET;
        msg.codeY = WHICHMAP_ID;
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        switch (m_currentHeader->m_header.Size) {
        case MAP_DIMENSION_SMALL:
            msg.extra = MAP_SIZE_SMALL;
            break;
        case MAP_DIMENSION_MEDIUM:
            msg.extra = MAP_SIZE_MEDIUM;
            break;
        case MAP_DIMENSION_LARGE:
            msg.extra = MAP_SIZE_LARGE;
            break;
        case MAP_DIMENSION_EXTRA_LARGE:
            msg.extra = MAP_SIZE_EXTRA_LARGE;
            break;
        default:
            msg.extra = Era::sizeFrame(m_currentHeader->m_header.Size, m_sizeFrames);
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
    } else {
        if (saveGameMode) {
            UpdateGameVars();
            msg.id = MESSAGE_WIDGET;
            msg.codeY = WHICHMAP_ID;
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            switch (gpGame->sMapHeader.Size) {
            case MAP_DIMENSION_SMALL:
                msg.extra = MAP_SIZE_SMALL;
                break;
            case MAP_DIMENSION_MEDIUM:
                msg.extra = MAP_SIZE_MEDIUM;
                break;
            case MAP_DIMENSION_LARGE:
                msg.extra = MAP_SIZE_LARGE;
                break;
            case MAP_DIMENSION_EXTRA_LARGE:
                msg.extra = MAP_SIZE_EXTRA_LARGE;
                break;
            default:
                msg.extra = Era::sizeFrame(gpGame->sMapHeader.Size, m_sizeFrames);
                break;
            }
            BroadcastMessage(msg);
            m_descriptionWidget->set_text(
                gpGame->sMapHeader.Description.shown(MAP_TEXT_DESCRIPTION));
        } else {
            m_descriptionWidget->set_text("");
        }
    }
    if (IsHost()) {
        widget* w = GetWidget(BEGIN_ID);
        if (w) {
            if (!loadGameMode && !saveGameMode
                    && gpGame->sMapHeader.iVersion
                           != MAP_FORMAT_SHADOW_OF_DEATH
                    && gpGame->sMapHeader.iVersion
                           != MAP_FORMAT_RESTORATION_OF_ERATHIA
                    && gpGame->sMapHeader.iVersion
                           != MAP_FORMAT_ARMAGEDDONS_BLADE
                    && !Era::wogMap(gpGame->sMapHeader.iVersion))
                w->enable(false);
            else if (loadGameMode && m_fileHeaders.size() == 0)
                w->enable(false);
            else
                w->enable(true);
            w->Draw();
        }
    }
    if (loadGameMode || saveGameMode) {
        SetDifficultyHiLite();
    }
    if (bUpdate) {
        if (mapChanged) {
            DrawWindow(false);
        } else {
            widget* temp = GetWidget(SCENARIO_BACKGROUND_ID);
            if (temp->status & widget::WIDGET_ACTIVE) {
                temp->Draw();
                GetWidget(NEW_LOAD_SAVE_TEXT_ID)->Draw();
                DrawWindow(false, SMALL_FILTER_ID, ALL_FILTER_ID);
                if (m_moreSizes)
                    DrawWindow(false, FILTER_180_ID, FILTER_252_ID);
                DrawWindow(false, SORT_NUMBER_ID, SORT_LOSS_ID);
                DrawWindow(false, fileSlider->id, fileSlider->id);
            }
            if (saveGameMode) {
                GetWidget(SAVE_GAME_STRIP)->Draw();
                saveGameEdit->Draw();
            }
        }
        this->Update();
    }
    if (loadGameMode) {
        for (i32 i = 0; i < kNumPlayers; ++i) {
            CNetPlayerHandlerPlayer* player =
                netPlayerHandler.GetPlayerInPos(i);
            if (!player)
                player = netPlayerHandler.GetCompPlayerInPos(i);
            player->m_handicap = gpGame->sSetup.handicap[i];
            widget* w = GetWidget(HANDICAP1_ID + i);
            if (w) {
                i32 saveStatus = w->status;
                w->status |= widget::WIDGET_ACTIVE;
                w->send_message(widget::WIDGET_SET_TEXT,
                                reinterpret_cast<intptr_t>(HandiText[player->m_handicap]));
                w->status = saveStatus;
            }
        }
    }
    if (gbRemoteOn && IsHost() && mapChanged) {
        SendPlayerPositions(NET_BROADCAST_DPID);
    }
}

std::vector<GameSelectionHeadersStruct>& TSingleSelectionWindow::get_header_list()
{
    if (m_randomMapMode)
        return m_randomMapHeaders;
    return m_fileHeaders;
}

bool TSingleSelectionWindow::filter_shows(i32 size) const
{
    return Era::sizeShown(size, filterSize, m_moreSizes);
}

void TSingleSelectionWindow::SetFilter(i32 size)
{
    std::vector<GameSelectionHeadersStruct>& src = get_header_list();
    filterSize = size;
    currentIndex = 0;
    currentMap = 0;
    SelectionHeaders.clear();
    for (i32 x = 0; x < src.size(); ++x) {
        if (filter_shows(src[x].m_header.Size)) {
            SelectionHeaders.push_back(src[x]);
        }
    }
    if (SelectionHeaders.size() > 0) {
        m_currentHeader = &SelectionHeaders[0];
        UpdateGameVars();
    }
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = WHICHMAP_ID;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    switch (filterSize) {
    case MAP_DIMENSION_SMALL:
        msg.extra = MAP_SIZE_SMALL;
        break;
    case MAP_DIMENSION_MEDIUM:
        msg.extra = MAP_SIZE_MEDIUM;
        break;
    case MAP_DIMENSION_LARGE:
        msg.extra = MAP_SIZE_LARGE;
        break;
    case MAP_DIMENSION_EXTRA_LARGE:
        msg.extra = MAP_SIZE_EXTRA_LARGE;
        break;
    default:
        msg.extra = Era::sizeFrame(filterSize, m_sizeFrames);
        break;
    }
    BroadcastMessage(msg);
    fileSlider->SetResolution(SelectionHeaders.size() - (g_scenarioListVisibleRows - 1));
    SetCurrentMap(SelectionHeaders.size() > 0 ? 0 : -1, false);
    DrawWindow(false);
    Update();
    if (gbRemoteOn != 0 && IsHost()) {
        CSetFilterMsg msg(size);
        TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
    }
}

void TSingleSelectionWindow::SetDifficultyHiLite()
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_CLEAR_STATUS;
    msg.extra = widget::WIDGET_HIGHLIGHTED;
    for (i32 i = EASY_ID; i <= IMPOSSIBLE_ID; ++i) {
        msg.codeY = i;
        GetWidget(i)->Main(msg);
    }
    msg.codeX = widget::WIDGET_SET_STATUS;
    msg.codeY = EASY_ID + gpGame->sSetup.difficulty;
    BroadcastMessage(msg);
}

bool TSingleSelectionWindow::OnClickMsg(CNetMsg* pNetMsg)
{
    CClickMsg* pMsg = static_cast<CClickMsg*>(pNetMsg);
    message msg;
    bool bExitFlag;
    msg.codeY = pMsg->m_widgetId;
    OnWidgetDeselect(msg, bExitFlag, true);
    return true;
}

// Resolve random player and team counts before building the request.
bool TSingleSelectionWindow::make_random_map(const char* name)
{
    i32 humanPlayerCount = m_humanPlayerCount;
    i32 humanTeamCount = m_humanTeamCount;
    i32 computerPlayerCount = m_computerPlayerCount;
    i32 computerTeamCount = m_computerTeamCount;

    if (humanPlayerCount == RMG_RANDOM_COUNT) {
        i32 j;
        i32 seated = 0;
        for (j = 0; j < kNumPlayers; ++j) {
            CNetPlayerHandlerPlayer* p = netPlayerHandler.GetPlayerInPos(j);
            if (p && p->IsHuman())
                ++seated;
        }
        humanPlayerCount = GameRand() % (kNumPlayers + 1 - seated) + seated;
    }

    if (humanTeamCount == RMG_RANDOM_COUNT)
        humanTeamCount = GameRand() % humanPlayerCount + 1;
    if (humanTeamCount == RMG_NO_TEAMS)
        humanTeamCount = humanPlayerCount;
    if (humanTeamCount > humanPlayerCount)
        humanTeamCount = humanPlayerCount;

    if (humanPlayerCount == kNumPlayers) {
        computerPlayerCount = 0;
        computerTeamCount = 0;
    } else {
        if (computerPlayerCount == RMG_RANDOM_COUNT)
            computerPlayerCount = GameRand() % (kNumPlayers + 1 - humanPlayerCount);
        if (computerPlayerCount + humanPlayerCount > kNumPlayers)
            computerPlayerCount = kNumPlayers - humanPlayerCount;
        if (computerPlayerCount == 0)
            computerTeamCount = 0;
        if (computerTeamCount == RMG_RANDOM_COUNT)
            computerTeamCount = GameRand() % computerPlayerCount + 1;
        if (computerTeamCount == RMG_NO_TEAMS)
            computerTeamCount = computerPlayerCount;
        // Retail bug: the clamp uses the human count for computer teams.
        if (computerTeamCount > computerPlayerCount)
            computerTeamCount = humanPlayerCount;
    }

    i32 waterContent = m_waterContent;
    // Weak, Normal and Strong (0, 1, 2) adjust the generator's default
    // by -1, 0 and +1. Random (-1) becomes -2 until the draw.
    i32 monsterStrength = m_monsterStrength - 1;
    if (monsterStrength == -2)
        monsterStrength = GameRand() % RMG_MONSTER_STRENGTH_COUNT - 1;

    type_release_version mapVersion;
    if (m_commonInstallLevel == GAME_CONTEXT_SOD
            || m_commonInstallLevel == GAME_CONTEXT_COMPLETE)
        mapVersion = RMG_MAP_SHADOW_OF_DEATH;
    else if (m_commonInstallLevel == GAME_CONTEXT_AB)
        mapVersion = RMG_MAP_ARMAGEDDONS_BLADE;
    else
        mapVersion = RMG_MAP_RESTORATION_OF_ERATHIA;
    type_map_generator_error result;

    gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
    StartMouseThread();

    {
        type_map_generator request(m_mapSize, m_mapSize, m_mapLevels);
        type_map_creation_bar progress(1);

        request.set_human_positions(humanPlayerCount, humanTeamCount);
        request.set_computer_positions(computerPlayerCount, computerTeamCount);
        request.set_water_level(static_cast<type_map_water>(waterContent));
        request.set_monster_level(monsterStrength);
        request.set_release_version(mapVersion);

        for (i32 i = 0; i < kNumPlayers; ++i) {
            CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
            if (!player)
                player = netPlayerHandler.GetCompPlayerInPos(i);
            if (player->IsHuman())
                request.set_human(i);
            request.set_town(i, player->m_townType);
        }

        std::string path = selectionPath("random_maps", name);

        result = Era::extendGenerator() ? request.make_map(path.c_str(), &progress) : RANDOM_MAP_GENERATION_FAILED;
        progress.increment(1);
    }

    StopMouseThread();
    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);

    switch (result) {
    case RANDOM_MAP_OK:
        return true;
    case RANDOM_MAP_OPEN_FAILED:
        NormalDialog((*GameText)[GENERAL_TEXT_RANDOM_MAP_FILE_CREATE_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        break;
    case RANDOM_MAP_WRITE_FAILED:
        NormalDialog((*GameText)[GENERAL_TEXT_RANDOM_MAP_FILE_WRITE_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        break;
    case RANDOM_MAP_GENERATION_FAILED:
        NormalDialog((*GameText)[GENERAL_TEXT_RANDOM_MAP_GENERATION_FAILED],
                     NORMAL_DIALOG_DEFAULT);
        break;
    }
    return false;
}

// Refresh the random map buttons after an option changes.
void TSingleSelectionWindow::update_random_map()
{
    updateRandomMapOptionWidgets();
    DrawWindow(false);
    this->Update();
}

// 0x10016240. In the game the header and the picture of the size stay as they were when the
// panel opened.
void TSingleSelectionWindow::select_map_size(i32 size)
{
    m_mapSize = size;
    if (m_moreSizes) {
        m_localHeader.m_header.Size = size;
        gpGame->sMapHeader.Size = size;
        show_map_size(size);
    }
    update_random_map();
}

void TSingleSelectionWindow::show_map_size(i32 size)
{
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    msg.codeY = WHICHMAP_ID;
    msg.extra = Era::sizeFrame(size, m_sizeFrames);
    BroadcastMessage(msg);
}

// Cycle through the allowed towns, including Conflux. The random choice
// between Conflux and Castle is always available.
TTownType pick_prev_alignment(u32 legal_alignments, TTownType type)
{
    do {
        type = static_cast<TTownType>(type - 1);
        if (type < eTownNeutral)
            type = eTownConflux;
    } while (type != eTownNeutral && !((1 << type) & legal_alignments));
    return type;
}

TTownType pick_next_alignment(u32 legal_alignments, TTownType type)
{
    do {
        type = static_cast<TTownType>(type + 1);
        if (type >= kNumTownTypes)
            type = eTownNeutral;
    } while (type != eTownNeutral && !((1 << type) & legal_alignments));
    return type;
}

// RanShow.def opens the list of maps saved in random_maps.
void TSingleSelectionWindow::show_saved_random_maps()
{
    SetupScenarioOptions(true);
    DrawWindow(false);
    this->Update();
}

// Only the host acts on local clicks. IsHost also covers offline games.
i32 TSingleSelectionWindow::OnWidgetDeselect(message& msg,
                                              bool& bExitFlag,
                                              bool remoteClick)
{
    i32 r;
    if (canPickForComputers()) {
        if (msg.codeY == Era::MapSelection::Remember && inAdvancedOptions) {
            const bool on = !Era::MapSelection::remember();
            if (Era::MapSelection::setRemember(on)) {
                static_cast<iconWidget*>(GetWidget(msg.codeY))->SetIconFrame(on);
                DrawWindow(false);
                this->Update();
            } else {
                NormalDialog(Era::modText("RMG.mapSelection.rememberSettingsError"), NORMAL_DIALOG_DEFAULT);
            }
            return 0;
        }
        if (msg.codeY >= const_computer_positions_label && msg.codeY <= const_random_computers)
            return 0;
        if (inAdvancedOptions && msg.codeY >= FACE_ID_1 && msg.codeY <= TOWN_ID_8) {
            const i32 pos = (msg.codeY - FACE_ID_1) % kNumPlayers;
            if (gpGame->sSetup.playerPos[pos] >= 0 && (CanChooseTown(pos) || HasRandomHero(pos))) {
                MakeHeroFilter();
                m_selection.choose(*this, pos, HasRandomHero(pos));
                for (i32 i = 0; i < kNumPlayers; ++i)
                    if (gpGame->sSetup.playerPos[i] >= 0)
                        DrawHeroAdvancedOption(i, true, Era::NotSet);
            }
            return 0;
        }
        if (msg.codeY >= HERO_LEFT1_ID && msg.codeY <= HERO_RITE8_ID) {
            const bool previous = msg.codeY < HERO_RITE1_ID;
            const i32 pos = msg.codeY - (previous ? HERO_LEFT1_ID : HERO_RITE1_ID);
            if (inAdvancedOptions && CanChooseHero(pos)) {
                m_selection.advance(pos, previous ? -1 : 1);
                DrawHeroAdvancedOption(pos, true, Era::NotSet);
            }
            return 0;
        }
    }
    if (gbRemoteOn && !saveGameMode && IsHost()) {
        switch (msg.codeY) {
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
        case const_1_human:
        case const_2_humans:
        case const_3_humans:
        case const_4_humans:
        case const_5_humans:
        case const_6_humans:
        case const_7_humans:
        case const_8_humans:
        case const_random_humans:
        case const_no_human_teams:
        case const_1_human_team:
        case const_2_human_teams:
        case const_3_human_teams:
        case const_4_human_teams:
        case const_5_human_teams:
        case const_6_human_teams:
        case const_7_human_teams:
        case const_random_human_teams:
        // A click on the computer count label also gets broadcast.
        case const_computer_positions_label:
        case const_no_computers:
        case const_1_computer:
        case const_2_computers:
        case const_3_computers:
        case const_4_computers:
        case const_5_computers:
        case const_6_computers:
        case const_7_computers:
        case const_random_computers:
        case const_no_computer_teams:
        case const_1_computer_team:
        case const_2_computer_teams:
        case const_3_computer_teams:
        case const_4_computer_teams:
        case const_5_computer_teams:
        case const_6_computer_teams:
        case const_random_computer_teams:
        case const_no_water:
        case const_normal_water:
        case const_islands:
        case const_random_water:
        case const_weak_monsters:
        case const_normal_monsters:
        case const_strong_monsters:
        case const_random_monsters:
        case const_show_saved_random_maps:
        case const_180_map:
        case const_216_map:
        case const_252_map: {
            CClickMsg netMsg(msg.codeY);
            TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
            break;
        }
        // The game does not tell the others of a click on these, the mods do (0x10017280).
        case const_small_map:
        case const_medium_map:
        case const_large_map:
        case const_huge_map:
        case const_map_levels:
            if (m_moreSizes) {
                CClickMsg netMsg(msg.codeY);
                TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
            }
            break;
        }
    }

    switch (msg.codeY) {
    case BACK_ID:
        msg.codeY = DIALOG_RETURN_CANCEL;
        bExitFlag = true;
        if (IsMultiPlayer() && !saveGameMode)
            RemoteCleanup();
        if (saveGameMode)
            memset(saved_game_filename, 0, sizeof(saved_game_filename));
        break;

    case BEGIN_ID:
        if (saveGameMode) {
            bExitFlag = SaveValid(saveGameEdit->GetText());
            if (bExitFlag)
                gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
        } else {
            bExitFlag = OnBeginGame();
        }
        break;

    case TOWN_LEFT1_ID:
    case TOWN_LEFT2_ID:
    case TOWN_LEFT3_ID:
    case TOWN_LEFT4_ID:
    case TOWN_LEFT5_ID:
    case TOWN_LEFT6_ID:
    case TOWN_LEFT7_ID:
    case TOWN_LEFT8_ID: {
        i32 i = msg.codeY - TOWN_LEFT1_ID;
        CNetPlayerHandlerPlayer* pThisPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pThisPlayer)
            pThisPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pThisPlayer) {
            pThisPlayer->m_heroIndex = DEFAULT_HERO_INDEX;
            TTownType townType = GetDisplayTown(i);
            u16 legal = gpGame->sMapHeader.PlayerSlotAttributes[i].legal_alignments;
            if (m_commonInstallLevel == GAME_CONTEXT_ROE)
                legal &= ~(1 << eTownConflux);
            pThisPlayer->m_townType = pick_prev_alignment(legal, townType);
            CTownUpdateMsg netMsg(i, pThisPlayer->m_townType);
            TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
            UpdateTown(i, pThisPlayer->m_townType, false);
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
        i32 i = msg.codeY - TOWN_RITE1_ID;
        CNetPlayerHandlerPlayer* pThisPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pThisPlayer)
            pThisPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pThisPlayer) {
            pThisPlayer->m_heroIndex = DEFAULT_HERO_INDEX;
            TTownType townType = GetDisplayTown(i);
            u16 legal = gpGame->sMapHeader.PlayerSlotAttributes[i].legal_alignments;
            if (m_commonInstallLevel == GAME_CONTEXT_ROE)
                legal &= ~(1 << eTownConflux);
            pThisPlayer->m_townType = pick_next_alignment(legal, townType);
            CTownUpdateMsg netMsg(i, pThisPlayer->m_townType);
            TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
            UpdateTown(i, pThisPlayer->m_townType, false);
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
            CRequestHeroFaceMsg msg(-1);
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
        } else {
            i32 clickPos = msg.codeY - HERO_LEFT1_ID;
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
            CRequestHeroFaceMsg msg(1);
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
        } else {
            i32 clickPos = msg.codeY - HERO_RITE1_ID;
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
            static_cast<i8>(msg.codeY - EASY_ID);
        lastDiff = gpGame->sSetup.difficulty;
        SetDifficultyHiLite();
        SendSetupInfo(NET_BROADCAST_DPID);
        DrawWindow(false);
        this->Update();
        break;

    case SCENARIO_OPTIONS_ID:
        SetupScenarioOptions(false);
        DrawWindow(false);
        this->Update();
        break;
    case ADVANCED_OPTIONS_ID:
        SetupAdvancedOptions();
        DrawWindow(false);
        this->Update();
        break;
    case SSW_RANDOM_MAP_OPTIONS:
        setup_random_map();
        updateRandomMapOptionWidgets();
        DrawWindow(false);
        this->Update();
        break;

    case const_create_map: {
        if (make_random_map(getRandomMapName().c_str()))
            NormalDialog((*GameText)[GENERAL_TEXT_RANDOM_MAP_CREATED],
                         NORMAL_DIALOG_DEFAULT);
        break;
    }

    case const_small_map:
        select_map_size(MAP_DIMENSION_SMALL);
        break;
    case const_medium_map:
        select_map_size(MAP_DIMENSION_MEDIUM);
        break;
    case const_large_map:
        select_map_size(MAP_DIMENSION_LARGE);
        break;
    case const_huge_map:
        select_map_size(MAP_DIMENSION_EXTRA_LARGE);
        break;
    case const_180_map:
        select_map_size(MAP_DIMENSION_HUGE);
        break;
    case const_216_map:
        select_map_size(MAP_DIMENSION_EXTRA_HUGE);
        break;
    case const_252_map:
        select_map_size(MAP_DIMENSION_GIANT);
        break;
    case const_map_levels:
        m_mapLevels = 3 - m_mapLevels;  // toggle between one level and two
        if (m_moreSizes) {
            m_localHeader.m_header.HasTwoLayers = m_mapLevels > 1;
            gpGame->sMapHeader.HasTwoLayers = m_mapLevels > 1;
        }
        update_random_map();
        break;

    case const_1_human:
    case const_2_humans:
    case const_3_humans:
    case const_4_humans:
    case const_5_humans:
    case const_6_humans:
    case const_7_humans:
    case const_8_humans:
        m_humanPlayerCount = msg.codeY - const_1_human + 1;
        update_random_map();
        set_random_header();
        break;
    case const_random_humans:
        m_humanPlayerCount = RMG_RANDOM_COUNT;
        update_random_map();
        set_random_header();
        break;
    case const_no_human_teams:
    case const_1_human_team:
    case const_2_human_teams:
    case const_3_human_teams:
    case const_4_human_teams:
    case const_5_human_teams:
    case const_6_human_teams:
    case const_7_human_teams:
        m_humanTeamCount = msg.codeY - const_no_human_teams;
        update_random_map();
        set_random_header();
        break;
    case const_random_human_teams:
        m_humanTeamCount = RMG_RANDOM_COUNT;
        update_random_map();
        break;
    case const_no_computers:
    case const_1_computer:
    case const_2_computers:
    case const_3_computers:
    case const_4_computers:
    case const_5_computers:
    case const_6_computers:
    case const_7_computers:
        m_computerPlayerCount = msg.codeY - const_no_computers;
        update_random_map();
        set_random_header();
        break;
    case const_random_computers:
        m_computerPlayerCount = RMG_RANDOM_COUNT;
        update_random_map();
        set_random_header();
        break;
    case const_no_computer_teams:
    case const_1_computer_team:
    case const_2_computer_teams:
    case const_3_computer_teams:
    case const_4_computer_teams:
    case const_5_computer_teams:
    case const_6_computer_teams:
        m_computerTeamCount = msg.codeY - const_no_computer_teams;
        update_random_map();
        break;
    case const_random_computer_teams:
        m_computerTeamCount = RMG_RANDOM_COUNT;
        update_random_map();
        break;
    case const_no_water:
    case const_normal_water:
    case const_islands:
    case const_random_water:
        m_waterContent = msg.codeY - const_no_water;
        update_random_map();
        break;
    case const_weak_monsters:
    case const_normal_monsters:
    case const_strong_monsters:
        m_monsterStrength = msg.codeY - const_weak_monsters;
        update_random_map();
        break;
    case const_random_monsters:
        m_monsterStrength = RANDOM_MONSTER_STRENGTH;
        update_random_map();
        break;
    case const_show_saved_random_maps:
        show_saved_random_maps();
        break;

    case SSW_CODE_PAGE:
        next_code_page();
        break;

    case CHAT_DESC_ID:
        if (gbRemoteOn && !receivingMaps) {
            if (chatShowing)
                TurnChatOff(true);
            else
                TurnChatOn(true);
        }
        break;

    case ACTIVE_RULES_ID:
        Era::showRuleBook();
        break;

    case HANDICAP1_ID:
    case HANDICAP2_ID:
    case HANDICAP3_ID:
    case HANDICAP4_ID:
    case HANDICAP5_ID:
    case HANDICAP6_ID:
    case HANDICAP7_ID:
    case HANDICAP8_ID: {
        if (IsHost() || remoteClick) {
            i32 i = msg.codeY - HANDICAP1_ID;
            CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
            if (!player)
                player = netPlayerHandler.GetCompPlayerInPos(i);
            if (player) {
                player->m_handicap =
                    static_cast<i8>((player->m_handicap + 1) % NEW_MAP_HANDICAP_COUNT);
                widget* w = GetWidget(msg.codeY);
                if (w) {
                    i32 saveStatus = w->status;
                    w->status |= widget::WIDGET_ACTIVE;
                    w->send_message(widget::WIDGET_SET_TEXT,
                                    reinterpret_cast<intptr_t>(HandiText[player->m_handicap]));
                    w->status = saveStatus;
                }
                DrawHeroAdvancedOption(i, true, -1);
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
        OnNameClick(msg.codeY - HERO_SETTING_1_ID);
        break;

    case HERO_POSITION_1_ID:
    case HERO_POSITION_2_ID:
    case HERO_POSITION_3_ID:
    case HERO_POSITION_4_ID:
    case HERO_POSITION_5_ID:
    case HERO_POSITION_6_ID:
    case HERO_POSITION_7_ID:
    case HERO_POSITION_8_ID:
        OnPlayerPosClick(msg.codeY - HERO_POSITION_1_ID);
        this->Update();
        break;

    case SORT_ALPHA_ID:
        OnSortMaps(SORT_MAPS_BY_NAME);
        break;
    case SORT_NUMBER_ID:
        OnSortMaps(SORT_MAPS_BY_PLAYERS);
        break;
    case k_sort_version:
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
        r = currentIndex + (msg.codeY - SCENARIO_NAME_1_ID);
        if (saveGameMode) {
            textIndex = msg.codeY - SCENARIO_NAME_1_ID;
            SetCurrentMap(textIndex + currentIndex, true);
        } else {
            if (r >= SelectionHeaders.size())
                break;
            if (GameTime::ElapsedSince(clickTime) < LIST_DOUBLE_CLICK_MS) {
                bExitFlag = OnBeginGame();
                break;
            }
            clickTime = GameTime::Get();
            if (SelectionHeaders.size() > r && IsHost())
                SetCurrentMap(r, true);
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
        i32 i = msg.codeY - RES_LEFT1_ID;
        CNetPlayerHandlerPlayer* pThisPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pThisPlayer)
            pThisPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pThisPlayer) {
            bool noHero = false;
            if (pThisPlayer->m_heroIndex == DEFAULT_HERO_INDEX
                    && !HasRandomHero(i)
                    && !HasNonRandomHero(i))
                noHero = true;
            --pThisPlayer->m_startBonusIndex;
            if (pThisPlayer->m_startBonusIndex < NEW_MAP_BONUS_ARTIFACT
                    || (pThisPlayer->m_startBonusIndex == NEW_MAP_BONUS_ARTIFACT && noHero))
                pThisPlayer->m_startBonusIndex = NEW_MAP_BONUS_RANDOM;
            if (GetDisplayTown(i) == eTownNeutral
                    && pThisPlayer->m_startBonusIndex == NEW_MAP_BONUS_RESOURCE)
                --pThisPlayer->m_startBonusIndex;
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
        i32 i = msg.codeY - RES_RITE1_ID;
        CNetPlayerHandlerPlayer* pThisPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pThisPlayer)
            pThisPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pThisPlayer) {
            bool noHero = false;
            if (pThisPlayer->m_heroIndex == DEFAULT_HERO_INDEX
                    && !HasRandomHero(i)
                    && !HasNonRandomHero(i))
                noHero = true;
            pThisPlayer->m_startBonusIndex =
                (pThisPlayer->m_startBonusIndex + 1) % (NEW_MAP_BONUS_RANDOM + 1);
            if (pThisPlayer->m_startBonusIndex == NEW_MAP_BONUS_ARTIFACT && noHero)
                ++pThisPlayer->m_startBonusIndex;
            if (GetDisplayTown(i) == eTownNeutral
                    && pThisPlayer->m_startBonusIndex == NEW_MAP_BONUS_RESOURCE)
                ++pThisPlayer->m_startBonusIndex;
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
    case FILTER_180_ID:
        SetFilter(MAP_DIMENSION_HUGE);
        break;
    case FILTER_216_ID:
        SetFilter(MAP_DIMENSION_EXTRA_HUGE);
        break;
    case FILTER_252_ID:
        SetFilter(MAP_DIMENSION_GIANT);
        break;
    case ALL_FILTER_ID:
        SetFilter(0);
        break;
    }
    return 0;
}

// Choose a free slot among fifteen filenames or reuse the oldest one.
static std::string getRandomMapName()
{
    platform::FoundFile fileinfo;

    const std::string pattern = selectionPath("random_maps", "*.h3m");
    intptr_t findHandle = platform::findFirst(pattern.c_str(), &fileinfo);
    if (findHandle == -1)
        return "random_map_1.h3m";

    const i32 numNames = 15;
    char names[numNames][30];
    i32 times[numNames];
    i32 i;
    for (i = 0; i < numNames; ++i) {
        sprintf(names[i],
                "random_map_%i.h3m",
                i + 1);
        times[i] = 0;
    }

    do {
        for (i = 0; i < numNames; ++i) {
            if (compareIgnoringCase(names[i], fileinfo.name) == 0) {
                times[i] = fileinfo.time_write;
                break;
            }
        }
    } while (platform::findNext(findHandle, &fileinfo));

    platform::closeFind(findHandle);

    i32 which = 0;
    i32 oldest = times[0];
    for (i = 1; i < numNames; ++i) {
        if (times[i] < oldest) {
            which = i;
            oldest = times[i];
        }
    }
    return names[which];
}

// Detach the network handler when leaving a new game. The load lobby
// still clears chat and logs the seats. CLogFile::Log is empty in release.
i32 TSingleSelectionWindow::ExitDialog(message& msg)
{
    if (!loadGameMode && !saveGameMode) {
        if (gbRemoteOn)
            pDPlay->SetNetMsgHandler(NULL);
    }

    if (gbRemoteOn && !saveGameMode) {
        CNetPlayerHandlerPlayer* player;
        chatMan.ClearChat();
        logFile.Log("Starting multiplayer game!!! Or maybe exiting??");
        for (i32 i = 0; i < kNumPlayers; ++i) {
            player = netPlayerHandler.GetPlayerInPos(i);
            if (player)
                logFile.Log("Player[%d]=[%s],dpid=[%d]",
                            i, player->sName, player->dpid);
        }
        player = GetThisPlayer();
        if (player)
            logFile.Log("THis player is at [%d]",
                        player->m_playerPos);
        else
            logFile.Log("This player was not found");
    }

    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = msg.codeY;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

// "wog native dialogs.era" 0x10018B10: the wheel over the hero, the town or the bonus
// of a player presses the arrow on its left when it turns up, the right one otherwise.
static i32 wheelArrow(i32 item, bool up)
{
    typedef TSingleSelectionWindow Window;
    if (item >= Window::FACE_ID_1 && item <= Window::FACE_ID_8)
        return item - Window::FACE_ID_1 + (up ? Window::HERO_LEFT1_ID : Window::HERO_RITE1_ID);
    if (item >= Window::TOWN_ID_1 && item <= Window::TOWN_ID_8)
        return item - Window::TOWN_ID_1 + (up ? Window::TOWN_LEFT1_ID : Window::TOWN_RITE1_ID);
    if (item >= Window::BONUS_ID_1 && item <= Window::BONUS_ID_8)
        return item - Window::BONUS_ID_1 + (up ? Window::RES_LEFT1_ID : Window::RES_RITE1_ID);
    return NO_WIDGET_ID;
}

i32 Era::selectionWheel(heroWindow& window, i32 item, bool up, bool editable)
{
    if (!editable || window.IsAsleep())
        return NO_WIDGET_ID;

    const bool duration = item == TSingleSelectionWindow::SLIDER_DURATION_ID;
    const i32 id = duration ? item : wheelArrow(item, up);
    if (id == NO_WIDGET_ID)
        return NO_WIDGET_ID;

    // A fixed town still has a visible picture. Only its arrows know
    // whether that player can change towns and reset the chosen hero.
    widget* target = window.GetWidget(id);
    const i32 shown = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
    const i32 blocked = widget::WIDGET_DISABLED | widget::WIDGET_DIMMED |
                        widget::WIDGET_DIMMED_NODRAW | widget::WIDGET_ASLEEP;
    if (!target || target->is_asleep() || (target->status & (shown | blocked)) != shown)
        return NO_WIDGET_ID;

    if (duration) {
        slider& timer = *static_cast<slider*>(target);
        const i32 before = timer.currentState;
        setDurationSlider(timer, before + (up ? -1 : 1));
        if (before == timer.currentState)
            return NO_WIDGET_ID;
    }
    return id;
}

// Save mode uses the popup handler. In the lobby, service the transfer
// jobs and poll one network message before processing the local input.
i32 TSingleSelectionWindow::WindowHandler(message& msg)
{
    bool bExitFlag = false;
    PollSound();

    i32 steps = Era::takeWheel();
    if (steps && !Era::installed())
        steps = 0;
    for (; steps; steps += steps > 0 ? -1 : 1) {
        message press;
        memset(&press, 0, sizeof(press));
        gpMouseManager->MouseCoords(press.mouseX, press.mouseY);
        press.id = MESSAGE_WIDGET;
        press.codeX = widget::WIDGET_DESELECT;
        const i32 item = findWidget(press.mouseX, press.mouseY);
        const bool editable = inAdvancedOptions && !loadGameMode && !saveGameMode &&
                              (item != SLIDER_DURATION_ID || IsHost());
        press.codeY = Era::selectionWheel(*this, item, steps > 0, editable);
        if (press.codeY == SLIDER_DURATION_ID)
            OnDurationSlider(durationSlider->currentState);
        else if (press.codeY != NO_WIDGET_ID)
            OnWidgetDeselect(press, bExitFlag, false);
    }

    if (loadGameMode && notifyNoSaved) {
        notifyNoSaved = false;
        NormalDialog((*GameText)[GENERAL_TEXT_NO_SAVED_GAMES], NORMAL_DIALOG_DEFAULT);
        GetWidget(BEGIN_ID)->enable(false);
        DrawWindow(false);
        this->Update();
    }

    if (saveGameMode) {
        i32 ret = CAdvPopup::WindowHandler(msg);
        if (ret)
            return ret;
    } else {
        i32 ret = CHeroWindowEx::WindowHandler(msg);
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
            case KEYCODE_DELETE:
                OnDeleteFile();
                break;
            case KEYCODE_UP:
                if (!inScenarioOptions)
                    break;
                if (currentMap != 0 && !saveGameMode) {
                    i32 newMap = currentMap - 1;
                    if (newMap < currentIndex) {
                        currentIndex = newMap;
                        fileSlider->SetState(currentIndex);
                    }
                    DrawWindow(false);
                    SetCurrentMap(newMap, true);
                }
                break;
            case KEYCODE_DOWN:
                if (!inScenarioOptions)
                    break;
                if (currentMap < SelectionHeaders.size() - 1
                        && !saveGameMode) {
                    i32 newMap = currentMap + 1;
                    if (newMap > currentIndex + g_scenarioListVisibleRows - 1) {
                        ++currentIndex;
                        if (currentIndex
                                > SelectionHeaders.size() - g_scenarioListVisibleRows)
                            currentIndex =
                                SelectionHeaders.size() - g_scenarioListVisibleRows;
                        fileSlider->SetState(currentIndex);
                    }
                    DrawWindow(false);
                    SetCurrentMap(newMap, true);
                }
                break;
            case KEYCODE_PAGE_UP:
                if (inScenarioOptions) {
                    // Retail bug: the selection moves with the list and is
                    // not stopped at the first map. With the first map
                    // selected and the list dragged down, Page Up reads
                    // before the start of the list and can crash the game.
                    i32 currentMapOff = currentMap - currentIndex;
                    i32 nextIndex = currentIndex - (g_scenarioListVisibleRows - 1);
                    if (nextIndex < 0)
                        nextIndex = 0;
                    currentIndex = nextIndex;
                    fileSlider->SetState(currentIndex);
                    DrawWindow(false);
                    SetCurrentMap(currentIndex + currentMapOff, true);
                }
                break;
            case KEYCODE_PAGE_DOWN:
                if (inScenarioOptions) {
                    i32 currentMapOff = currentMap - currentIndex;
                    i32 nextIndex = currentIndex + g_scenarioListVisibleRows - 1;
                    if (SelectionHeaders.size() <= static_cast<u32>(g_scenarioListVisibleRows))
                        break;
                    if (nextIndex > SelectionHeaders.size() - g_scenarioListVisibleRows)
                        nextIndex = SelectionHeaders.size() - g_scenarioListVisibleRows;
                    currentIndex = nextIndex;
                    fileSlider->SetState(currentIndex);
                    DrawWindow(false);
                    SetCurrentMap(currentIndex + currentMapOff, true);
                }
                break;
            case KEYCODE_ENTER:
                if (saveGameMode)
                    bExitFlag = SaveValid(saveGameEdit->GetText());
                break;
            }
        } else if (msg.id == MESSAGE_WIDGET) {
            switch (msg.codeX) {
            case widget::WIDGET_DESELECT:
                OnWidgetDeselect(msg, bExitFlag, false);
            }
        } else if (msg.id == MESSAGE_MOUSE_MOVE) {
            static i32 lastIMHoverID = NO_WIDGET_ID;
            i32 iHoverID = findWidget(msg.mouseX, msg.mouseY);
            widget* w;
            if (iHoverID != lastIMHoverID) {
                switch (iHoverID) {
                case HERO_POSITION_1_ID:
                case HERO_POSITION_2_ID:
                case HERO_POSITION_3_ID:
                case HERO_POSITION_4_ID:
                case HERO_POSITION_5_ID:
                case HERO_POSITION_6_ID:
                case HERO_POSITION_7_ID:
                case HERO_POSITION_8_ID:
                    if (lastIMHoverID != NO_WIDGET_ID) {
                        w = GetWidget(lastIMHoverID);
                        w->send_message(
                            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_HIGHLIGHTED);
                        DrawHeroAdvancedOption(
                            lastIMHoverID - HERO_POSITION_1_ID, true, -1);
                    }
                    if (IsHost()) {
                        w = GetWidget(iHoverID);
                        w->send_message(
                            widget::WIDGET_SET_STATUS, widget::WIDGET_HIGHLIGHTED);
                        DrawHeroAdvancedOption(iHoverID - HERO_POSITION_1_ID, true, -1);
                    }
                    lastIMHoverID = iHoverID;
                    break;
                default:
                    if (lastIMHoverID != NO_WIDGET_ID) {
                        w = GetWidget(lastIMHoverID);
                        w->send_message(
                            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_HIGHLIGHTED);
                        DrawHeroAdvancedOption(lastIMHoverID - HERO_POSITION_1_ID, true, -1);
                        lastIMHoverID = NO_WIDGET_ID;
                    }
                }
            }
        }
    }

    if (bExitFlag)
        return ExitDialog(msg);
    msg.id = MESSAGE_NONE;
    return 1;
}

i32 TSingleSelectionWindow::GetThisPlayerGamePos()
{
    return netPlayerHandler.GetGamePos(gsThisNetPlayerInfo.dpid);
}

void TSingleSelectionWindow::UpdatePlayerPositions(bool updateCurPlayer)
{
    giNumHumanPlayers = 0;
    i32 i;
    for (i = 0; i < kNumPlayers; ++i) {
        gpGame->player[i].isLocal = false;
        gpGame->player[i].isHuman = false;
    }

    if (IsMultiPlayer()) {
        CNetPlayerHandlerPlayer* pPlayer;
        for (i32 i = 0; i < kNumPlayers; ++i) {
            pPlayer = netPlayerHandler.GetPlayerInPos(i);
            if (!pPlayer)
                pPlayer = netPlayerHandler.GetCompPlayerInPos(i);
            if (pPlayer && pPlayer->IsHuman()) {
                if (pPlayer->IsHuman()) {
                    gpGame->player[i].AssignNetInfo(pPlayer);
                    if (iMPNetProtocol == MP_HOTSEAT) {
                        gpGame->player[i].isLocal = true;
                        gpGame->player[i].isHuman = true;
                    }
                    ++giNumHumanPlayers;
                }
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
        strcpy(gpGame->player[i].cName, (*GameText)[GENERAL_TEXT_DEFAULT_PLAYER_NAME]);
        CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (pPlayer)
            strcpy(gpGame->player[i].cName, pPlayer->sName);
        if (!pPlayer)
            pPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pPlayer) {
            ArtifactGoldResource[i] = pPlayer->m_startBonusIndex;
            if (!loadGameMode) {
                gpGame->sSetup.startingBonus[i] =
                    static_cast<i8>(pPlayer->m_startBonusIndex);
                gpGame->sSetup.startingHero[i] = eHeroNone;
                if (pPlayer->m_townType != eTownNeutral)
                    gpGame->sSetup.alignment[i] = pPlayer->m_townType;
                else if (pPlayer->IsHuman())
                    gpGame->sSetup.alignment[i] =
                        m_currentHeader->m_setup.alignment[i];
                else if (gpGame->sSetup.playerPos[i] >= 0)
                    gpGame->sSetup.alignment[i] = pick_alignment(
                        gpGame->sMapHeader.PlayerSlotAttributes[i]
                            .legal_alignments, false);
                if (!loadGameMode)
                    gpGame->sSetup.handicap[i] = pPlayer->m_handicap;
            }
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
        case RS_RANDOM_MAP_GENERATING:
        case RS_RANDOM_MAP_HEADER_INFO_INIT:
        case RS_RANDOM_MAP_HEADERS_REQUEST:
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
    case RS_RANDOM_MAP_HEADERS_REQUEST:
        if (IsHost())
            pNewPlayerUpdateMan->send_map_list(pNetMsg->m_dpidFrom);
        break;
    case RS_GAME_TRANSMIT_INIT: {
        receivedMaps = true;
        if (GetThisPlayer() && GetThisPlayer()->m_playerPos == NO_PLAYER_SEAT) {
            DestroyMsg(pNetMsg);
            RemoteCleanup();
            cancel = true;
            NormalDialog((*GameText)[GENERAL_TEXT_HOST_LAUNCHED_WITHOUT_PLAYER],
                         NORMAL_DIALOG_DEFAULT);
            return true;
        }
        if (OnGameTransmitInitMsg(pNetMsg)) {
            DestroyMsg(pNetMsg);
            return true;
        }
        NormalDialog((*GameText)[GENERAL_TEXT_CONNECTION_LOST], NORMAL_DIALOG_DEFAULT);
        ShutDown(NULL);
        break;
    }
    case RS_PLAYER_DROPPED:
        OnPlayerDroppedMsg(pNetMsg);
        break;
    case RS_SET_AS_HOST:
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
    case RS_RANDOM_MAP_HEADER_INFO_INIT:
        receive_map_list(pNetMsg);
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
    case RS_RANDOM_MAP_GENERATING: {
        CHostWaitDlg dlg;
        dlg.Wait(pNetMsg->m_dpidFrom, (*GameText)[GENERAL_TEXT_RANDOM_MAP_GENERATING]);
        HandleNetMsg(dlg.m_pNetMsg, cancel);
        break;
    }
    case RS_LAUNCHING_GAME: {
        CHostWaitDlg dlg;
        dlg.Wait(pNetMsg->m_dpidFrom, (*GameText)[GENERAL_TEXT_HOST_PREPARING_GAME]);
        HandleNetMsg(dlg.m_pNetMsg, cancel);
        break;
    }
    case RS_SESSION_LOST:
        NormalDialog((*GameText)[GENERAL_TEXT_CONNECTION_LOST], NORMAL_DIALOG_DEFAULT);
        ShutDown(NULL);
        break;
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
    default:
        // Discard messages unrelated to scenario selection.
        break;
    }

    DestroyMsg(pNetMsg);
    return false;
}

// The reply echoes the original time in a separate message type.
void TSingleSelectionWindow::OnPingMsg(CNetMsg* pNetMsg)
{
    CPingMsg* pMsg = static_cast<CPingMsg*>(pNetMsg);
    CPingResponseMsg response(pMsg->m_pingTime, RS_SETUP_PING_RESPONSE);
    TransmitRemoteDataDPID(&response, pMsg->m_dpidFrom, false, true);
}

void TSingleSelectionWindow::OnPingResponseMsg(CNetMsg* pNetMsg, bool inPopup)
{
    char sTemp[0x100];
    CPingResponseMsg* pMsg = static_cast<CPingResponseMsg*>(pNetMsg);
    sprintf(sTemp, (*GameText)[GENERAL_TEXT_CHAT_PING_RESULT_FORMAT],
            GameTime::ElapsedSince(pMsg->m_pingTime));
    ReceiveChat(pMsg->m_dpidFrom, sTemp, inPopup);
}

bool TSingleSelectionWindow::OnMapHeaderRequestMsg(CNetMsg* pNetMsg)
{
    CMapHeaderRequestMsg* pMsg = static_cast<CMapHeaderRequestMsg*>(pNetMsg);
    pNewPlayerUpdateMan->HeaderRequested(pNetMsg->m_dpidFrom,
                                         pMsg->m_randomMapList, pMsg->m_nbr);
    logFile.Log("Header requested [%d] [%d] [%d]",
                 pNetMsg->m_dpidFrom, pMsg->m_randomMapList, pMsg->m_nbr);
    return true;
}

bool TSingleSelectionWindow::OnHeaderConfirmMsg(CNetMsg* pNetMsg)
{
    pNewPlayerUpdateMan->HeaderConfirmed(pNetMsg->m_dpidFrom);
    logFile.Log("Header confirmed [%d]", pNetMsg->m_dpidFrom);
    return true;
}

bool TSingleSelectionWindow::CheckMissingHeaders(u32 dpidHost)
{
    bool missing = false;
    i32 i;
    for (i = 0; i < m_fileHeaders.size(); ++i) {
        if (m_fileHeaders[i].m_setup.bThisFileInitialized == 0) {
            CMapHeaderRequestMsg msg(false, i);
            TransmitRemoteDataDPID(&msg, dpidHost, false, true);
            logFile.Log("Missing Header [%d]",
                        i);
            missing = true;
        }
    }
    for (i = 0; i < m_randomMapHeaders.size(); ++i) {
        if (m_randomMapHeaders[i].m_setup.bThisFileInitialized == 0) {
            CMapHeaderRequestMsg msg(true, i);
            TransmitRemoteDataDPID(&msg, dpidHost, false, true);
            logFile.Log("Missing Header [%d]",
                        i);
            missing = true;
        }
    }
    return missing;
}

bool TSingleSelectionWindow::OnReqHeaderConfirmMsg(CNetMsg* pNetMsg)
{
    if (!CheckMissingHeaders(pNetMsg->m_dpidFrom)) {
        logFile.Log("No Missing Headers");
        CHeaderConfirmMsg confirm;
        TransmitRemoteDataDPID(&confirm, pNetMsg->m_dpidFrom, false, true);
    }
    return true;
}

// Reuse a local map only when its timestamp matches. Otherwise request
// the header from the sender.
bool TSingleSelectionWindow::OnMapFileNameMsg(CNetMsg* pNetMsg)
{
    CMapFileNameMsg* mapFileNameMsg = static_cast<CMapFileNameMsg*>(pNetMsg);
    if (m_fileHeaders.size() == 0 || !receivingMaps)
        return true;
    const std::string path = selectionPath(get_file_directory(), mapFileNameMsg->m_mapFileName);
    if (platform::fileExists(path.c_str()))
    {
        GameSelectionHeadersStruct mapHeader;
        GetHeader(get_file_directory(),
                  mapFileNameMsg->m_mapFileName, &mapHeader);
        if (memcmp(&mapHeader.m_fileTime, &mapFileNameMsg->m_fileTime, sizeof(FileTime)) == 0) {
            memcpy(mapHeader.m_setup.alignment, mapFileNameMsg->m_townType,
                   sizeof(mapFileNameMsg->m_townType));
            if (mapFileNameMsg->m_randomMapList)
                m_randomMapHeaders[mapFileNameMsg->m_nbr] = mapHeader;
            else
                m_fileHeaders[mapFileNameMsg->m_nbr] = mapHeader;
            SelectionHeaders[mapFileNameMsg->m_nbr] = mapHeader;
        } else {
            CMapHeaderRequestMsg msg(mapFileNameMsg->m_randomMapList, mapFileNameMsg->m_nbr);
            TransmitRemoteDataDPID(&msg, mapFileNameMsg->m_dpidFrom, false, true);
        }
    } else {
        CMapHeaderRequestMsg msg(mapFileNameMsg->m_randomMapList, mapFileNameMsg->m_nbr);
        TransmitRemoteDataDPID(&msg, mapFileNameMsg->m_dpidFrom, false, true);
    }
    return true;
}

void UpdateTurnDuration()
{
    g_turnDuration.SetDuration(
        g_turnDurationMinutes[gpGame->sSetup.turnDuration] * CTurnDuration::MS_PER_MINUTE);
}

// Preserve the month and week settings across loading the transferred save.
bool TSingleSelectionWindow::OnGameTransmitInitMsg(CNetMsg* pNetMsg)
{
    ShowProgressBar();
    CGameTransmitInitMsg* pMsg =
        static_cast<CGameTransmitInitMsg*>(pNetMsg);
    giCurPlayer = pMsg->m_from;
    gpCurPlayer = &gpGame->player[giCurPlayer];
    UpdatePlayerPositions(false);

    i32 iReturn = gpGame->ReceiveSaveGame(
        pMsg->m_fileSize, pMsg->m_fullGameCRC, pMsg->m_from,
        false, pMsg->m_isDiff);
    if (!iReturn) {
        UnloadProgressBar();
        DrawWindow(true);
        this->Update();
        return false;
    }

    i32 iMonthType = giMonthType;
    i32 iMonthTypeExtra = giMonthTypeExtra;
    type_week_type iWeekType = giWeekType;
    i32 iWeekTypeExtra = giWeekTypeExtra;

    // Save an initial snapshot for later difference transfers.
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
    CNewSetupInfoMsg* pMsg = static_cast<CNewSetupInfoMsg*>(pNetMsg);
    gpGame->sSetup = pMsg->m_gameSetupOptions;
    m_randomMapSelected = pMsg->m_randomMapSelected;
    m_mapSize = pMsg->m_mapSize;
    m_mapLevels = pMsg->m_mapLevels;
    m_humanPlayerCount = pMsg->m_humanPlayerCount;
    m_humanTeamCount = pMsg->m_humanTeamCount;
    m_computerPlayerCount = pMsg->m_computerPlayerCount;
    m_computerTeamCount = pMsg->m_computerTeamCount;
    m_waterContent = pMsg->m_waterContent;
    m_monsterStrength = pMsg->m_monsterStrength;
    durationIndex = gpGame->sSetup.turnDuration;
    durationSlider->SetState(durationIndex);
    DrawWindow(false);
    Update();
    return true;
}

bool TSingleSelectionWindow::IsVersionCompatible(const char* otherVersion)
{
    if (compareIgnoringCase(gameVersion, "1.0") < 0)
        return true;
    i32 cmp = compareIgnoringCase(gameVersion, otherVersion);
    if (cmp == 0)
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

// The host checks versions before adding the player and starting the
// header transfer. Only the advanced panel assigns a specific free seat.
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
            CBadVersionMsg badVersion(gameVersion,
                (*GameText)[GENERAL_TEXT_NETWORK_VERSION_MISMATCH_FORMAT]);
            TransmitRemoteDataDPID(&badVersion, pNetMsg->m_dpidFrom, false, true);
            return true;
        }
    }
    if (!netPlayerHandler.GetPlayer(pMsg->m_playerInfo.dpid))
        add_new_player(&pMsg->m_playerInfo);
    if (chatShowing)
        TurnChatOn(true);
    if (IsHost()) {
        pNewPlayerUpdateMan->NewPlayer(pNetMsg->m_dpidFrom);
        if (inAdvancedOptions) {
            if (SetNewPlayerSlot(pNetMsg->m_dpidFrom)) {
                DrawWindow(false);
                this->Update();
            }
        } else {
            SetHumanSlot();
        }
        SendPlayerPositions(NET_BROADCAST_DPID);
    }
    chatMan.PlayerEnterMsg((*GameText)[GENERAL_TEXT_PLAYER_ENTERS_GAME_FORMAT],
                           language::PlayerName(pMsg->m_playerInfo.sName, true));
    DisplayChat();
    return true;
}

bool TSingleSelectionWindow::OnPlayerDroppedMsg(CNetMsg* pNetMsg)
{
    CNetPlayerInfo* pPlayer = netPlayerHandler.GetPlayer(pNetMsg->m_dpidFrom);
    remove_player(pNetMsg->m_dpidFrom);
    pNewPlayerUpdateMan->PlayerDropped(pNetMsg->m_dpidFrom);
    if (pPlayer)
        chatMan.PlayerDropMsg((*GameText)[GENERAL_TEXT_PLAYER_LEFT_GAME_FORMAT],
                              language::PlayerName(pPlayer->sName, true));
    UpdateNameLists();
    DisplayChat();
    DrawWindow(false);
    this->Update();
    return true;
}

// The game ignores the receive result and resets the setup data.
bool TSingleSelectionWindow::OnNewMapHeaderInfo(CNetMsg* pNetMsg)
{
    CNewMapHeaderInfoMsg pMsg;
    pMsg.receive(pNetMsg);
    gpGame->SetupOrigData();
    return true;
}

bool TSingleSelectionWindow::SendPlayerPositions(
    u32 dpidTo)
{
    CUpdatePlayerPosMsg msg(netPlayerHandler.m_humanPlayers,
                            netPlayerHandler.m_computerPlayers);
    TransmitRemoteDataDPID(&msg, dpidTo, true, true);
    return true;
}

// Send the selected mode and all eight random map options with the setup.
bool TSingleSelectionWindow::SendSetupInfo(
    u32 dpid)
{
    CNewSetupInfoMsg msg(&gpGame->sSetup);
    msg.m_randomMapSelected = m_randomMapSelected;
    msg.m_mapSize = m_mapSize;
    msg.m_mapLevels = m_mapLevels;
    msg.m_humanPlayerCount = m_humanPlayerCount;
    msg.m_humanTeamCount = m_humanTeamCount;
    msg.m_computerPlayerCount = m_computerPlayerCount;
    msg.m_computerTeamCount = m_computerTeamCount;
    msg.m_waterContent = m_waterContent;
    msg.m_monsterStrength = m_monsterStrength;
    TransmitRemoteDataDPID(&msg, dpid, false, true);
    return true;
}

// Reject incompatible sender versions before starting the header transfer.
// The short message form has no version string, so it uses "1.0".
// Only the file rows need their received flags cleared before the transfer.
bool TSingleSelectionWindow::OnGameHeaderInfoInitMsg(CNetMsg* pNetMsg)
{
    CGameHeaderInfoInitMsgEx* pMsg =
        static_cast<CGameHeaderInfoInitMsgEx*>(pNetMsg);
    const char* hostVersion =
        "1.0";
    if (pMsg->m_size == sizeof(CGameHeaderInfoInitMsgEx))
        hostVersion = pMsg->m_version;
    if (!IsVersionCompatible(hostVersion)) {
        CBadVersionMsg badMsg(hostVersion, (*GameText)[GENERAL_TEXT_NETWORK_VERSION_MISMATCH_FORMAT]);
        OnBadVersionMsg(&badMsg);
        return false;
    }
    receivedMaps = false;
    receivingMaps = true;
    i32 count = pMsg->m_numMaps;
    loadGameMode = pMsg->m_loadGameMode;
    m_fileHeaders.clear();
    m_fileHeaders.resize(count);
    SelectionHeaders.clear();
    SelectionHeaders.resize(count);
    for (i32 i = 0; i < count; ++i)
        m_fileHeaders[i].m_setup.bThisFileInitialized = 0;
    return true;
}

void TSingleSelectionWindow::receive_map_list(CNetMsg* netMsg)
{
    t_random_map_list_msg* msg =
        static_cast<t_random_map_list_msg*>(netMsg);
    receivedMaps = false;
    receivingMaps = true;
    i32 count = msg->m_numMaps;
    m_randomMapHeaders.clear();
    m_randomMapHeaders.resize(count);
    SelectionHeaders.clear();
    SelectionHeaders.resize(count);
    for (i32 i = 0; i < count; ++i)
        m_randomMapHeaders[i].m_setup.bThisFileInitialized = 0;
}

bool TSingleSelectionWindow::OnGameHeaderInfoMsg(CNetMsg* pNetMsg)
{
    CGameHeaderInfoMsg pMsg;
    pMsg.receive(pNetMsg);
    logFile.Log("Rec'd game header [%d]",
                pMsg.m_nbr);
    if (pMsg.m_randomMapList) {
        if (static_cast<u32>(pMsg.m_nbr)
                >= m_randomMapHeaders.size())
            return false;
        m_randomMapHeaders[pMsg.m_nbr] = pMsg.m_headerInfo;
    } else {
        if (static_cast<u32>(pMsg.m_nbr) >= m_fileHeaders.size())
            return false;
        m_fileHeaders[pMsg.m_nbr] = pMsg.m_headerInfo;
    }
    if (static_cast<u32>(pMsg.m_nbr)
            < SelectionHeaders.size())
        SelectionHeaders[pMsg.m_nbr] = pMsg.m_headerInfo;
    return true;
}

bool TSingleSelectionWindow::OnGameHeaderInfoEndMsg(CNetMsg* pNetMsg)
{
    receivedMaps = true;
    currentMap = currentIndex = 0;
    receivingMaps = false;
    if (chatShowing)
        GetWidget(CHAT_TEXT_ID)->show();
    fileSlider->SetResolution(SelectionHeaders.size() - (g_scenarioListVisibleRows - 1));
    if (SelectionHeaders.size() > 0)
        UpdateGameVars();
    DrawWindow(false);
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

bool TSingleSelectionWindow::IsHost()
{
    if (!gbRemoteOn)
        return true;
    return platform::isSessionHost();
}

void TSingleSelectionWindow::OnNameSlider(i32 newIndex)
{
}

void TSingleSelectionWindow::OnChatWindowSlider(i32 newIndex)
{
    chatMan.SetPosition(newIndex);
    DisplayChat();
}

void TSingleSelectionWindow::OnFileMenuSlider(i32 newIndex)
{
    currentIndex = newIndex;
    SetCurrentMap(currentMap, true);
}

void TSingleSelectionWindow::OnDurationSlider(i32 newIndex)
{
    // Unused. The redraw no longer takes a message.
    message msg;
    durationIndex = newIndex;
    gpGame->sSetup.turnDuration = static_cast<i8>(durationIndex);
    if (gbRemoteOn && IsHost())
        SendSetupInfo(NET_BROADCAST_DPID);
    DrawWindow(false);
    Update();
}

// A ping bypasses the local echo and guaranteed chat delivery.
void TSingleSelectionWindow::SendChat(
    u32 dpid, const char* cChat)
{
    if (compareIgnoringCase(cChat, (*GameText)[GENERAL_TEXT_CHAT_PING_COMMAND]) == 0) {
        CPingMsg ping(GameTime::Get(), RS_SETUP_PING);
        TransmitRemoteDataDPID(&ping, dpid, false, false);
        return;
    }

    chatMan.AddChat("%s: %s",
                    language::PlayerName(gsThisNetPlayerInfo.sName, true), cChat);
    DisplayChat();
    CChatMsg msg(cChat);
    TransmitRemoteDataDPID(&msg, dpid, false, true);
}

void TSingleSelectionWindow::ReceiveChat(
    u32 dpid, char* cChat, bool inPopup)
{
    CNetPlayerInfo* pPlayer = netPlayerHandler.GetPlayer(dpid);
    if (!pPlayer)
        return;
    chatMan.AddChat(
            "%s: %s",
            language::PlayerName(pPlayer->sName, true), cChat);
    if (!inPopup)
        DisplayChat();
}

void TSingleSelectionWindow::DisplayChat()
{
    if (!gbRemoteOn)
        return;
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

void TSingleSelectionWindow::GetHeroFace(i32 which, CNetPlayerHandlerPlayer* pPlayer)
{
    i32 currFace = pPlayer->m_heroIndex;
    if (pPlayer->m_availableHeroesCount == 0)
        return;
    if (which < 0) {
        while (true) {
            if (currFace > 0)
                --currFace;
            else if (currFace == DEFAULT_HERO_INDEX)
                currFace = pPlayer->m_availableHeroesCount - 1;
            else {
                currFace = DEFAULT_HERO_INDEX;
                break;
            }
            if (!netPlayerHandler.IsFaceTaken(
                    pPlayer->m_availableHeroes[currFace],
                    netPlayerHandler.GetGamePos(pPlayer->dpid)))
                break;
        }
    } else {
        while (true) {
            if (currFace < pPlayer->m_availableHeroesCount - 1 && currFace >= 0)
                ++currFace;
            else if (currFace == DEFAULT_HERO_INDEX)
                currFace = 0;
            else {
                currFace = DEFAULT_HERO_INDEX;
                break;
            }
            if (!netPlayerHandler.IsFaceTaken(
                    pPlayer->m_availableHeroes[currFace],
                    netPlayerHandler.GetGamePos(pPlayer->dpid)))
                break;
        }
    }
    pPlayer->m_heroIndex = currFace;
}

void TSingleSelectionWindow::OnRequestHeroFaceMsg(
        CNetMsg* pNetMsg, bool inPopup)
{
    if (!IsHost())
        return;
    CRequestHeroFaceMsg* pMsg = static_cast<CRequestHeroFaceMsg*>(pNetMsg);
    CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayer(pNetMsg->m_dpidFrom);
    if (!pPlayer)
        return;
    if (pPlayer->m_playerPos == NO_PLAYER_SEAT)
        return;
    GetHeroFace(pMsg->m_which, pPlayer);
    CRequestHeroFaceReplyMsg msg(pPlayer->m_playerPos, pPlayer->m_heroIndex);
    TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
    OnRequestHeroFaceReplyMsg(&msg, inPopup);
}

// Network games identify the local player by network ID.
CNetPlayerHandlerPlayer* TSingleSelectionWindow::GetThisPlayer()
{
    CNetPlayerHandlerPlayer* pPlayer;
    if (iMPNetProtocol == MP_HOTSEAT) {
        return &netPlayerHandler.m_humanPlayers[0];
    }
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
            DrawWindow(false);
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
    chatMan.SystemMsg((*GameText)[GENERAL_TEXT_LOCAL_PLAYER_IS_HOST]);
    DisplayChat();
    CNewHostMsg msg(gsThisNetPlayerInfo.dpid);
    TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
    scenarioOptionsStarted = false;
    inScenarioOptions = false;
    notifyNoSaved = false;
    SetupScenarioOptions(false);
    currentIndex = 0;
    durationIndex = gpGame->sSetup.turnDuration;
    SetCurrentMap(0, false);
    fileSlider->SetResolution(SelectionHeaders.size() - (g_scenarioListVisibleRows - 1));
    for (i32 i = 0; i < kNumPlayers; ++i) {
        CNetPlayerHandlerPlayer* player = &netPlayerHandler.m_humanPlayers[i];
        if (player->IsHuman() && player->dpid != gsThisNetPlayerInfo.dpid)
            pNewPlayerUpdateMan->NewPlayer(player->dpid);
    }
    UpdateMainWindow();
    DrawWindow(true);
    Update();
    return true;
}

void TSingleSelectionWindow::OnNewHostMsg(CNetMsg* pNetMsg)
{
    receivedMaps = false;
    receivingMaps = true;
    if (chatShowing)
        GetWidget(CHAT_TEXT_ID)->hide();
    currentIndex = 0;
    currentMap = 0;
    sortDirection = true;
    sortWhich = SORT_MAPS_BY_NAME;
    TurnOffScenarioOptions();
    TurnOffAdvancedOptions();
    char sOut[0x100];
    CNewHostMsg* pMsg = static_cast<CNewHostMsg*>(pNetMsg);
    TurnChatOn(true);
    CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayer(pMsg->m_dpidHost);
    if (pPlayer)
        sprintf(sOut, (*GameText)[GENERAL_TEXT_NEW_HOST_FORMAT],
                language::PlayerName(pPlayer->sName, true));
    else
        sprintf(sOut, (*GameText)[GENERAL_TEXT_NEW_HOST_FORMAT],
                "????????????");
    chatMan.SystemMsg(sOut);
    DrawWindow(false);
    Update();
}

void TSingleSelectionWindow::OnNameClick(i32 pos)
{
    if (IsMultiPlayer())
        return;
    SetFocus(NO_WIDGET_ID);
    CNetPlayerHandlerPlayer* player = GetThisPlayer();
    if (player->m_playerPos == pos) {
        textWidget* w = static_cast<textWidget*>(GetWidget(pos + PLAYER_NAME_EDIT_1));
        i32 colorPos = CalcPosition(pos);
        if (w) {
            Panels[pos]->Draw(w->x - 57, w->y - (128 + colorPos * 50),
                              w->width, w->height,
                              gpWindowManager->screenBitmap, 57,
                              128 + colorPos * 50, true);
            w->SetText(language::PlayerName(player->sName, true));
            w->show();
            w = static_cast<textWidget*>(GetWidget(pos + HERO_SETTING_1_ID));
            if (w)
                w->hide();
            w->SetText(language::PlayerName(player->sName, true));
            SetFocus(pos + PLAYER_NAME_EDIT_1);
        }
    }
}

// A single player swaps seats through the setup array.
void TSingleSelectionWindow::OnPlayerPosClick(i32 pos)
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
                SendPlayerPositions(NET_BROADCAST_DPID);
                CheckFaces();
                SendPlayerFaces();
            }
        }
    } else {
        SetFocus(NO_WIDGET_ID);
        CNetPlayerHandlerPlayer* player = GetThisPlayer();
        if (mp->PlayerSlotAttributes[pos].CanBeHuman) {
            if (player->m_playerPos == pos) {
            } else {
                if (player->m_playerPos != NO_PLAYER_SEAT) {
                    button* b = static_cast<button*>(
                        GetWidget(player->m_playerPos + HERO_POSITION_1_ID));
                    b->send_message(
                        widget::WIDGET_CLEAR_STATUS,
                        widget::WIDGET_HIGHLIGHTED);
                }
                setup->playerPos[player->m_playerPos] = setup->playerPos[pos];
                setup->playerPos[pos] = pos;
                player->m_playerPos = pos;
                player->m_heroIndex = DEFAULT_HERO_INDEX;
                player->m_townType = eTownNeutral;
                MakeHeroFilter();
            }
        }
    }
    UpdateAllyEnemyFlags(true);
}

// Defer redrawing the options until the header transfer is complete.
void TSingleSelectionWindow::OnUpdatePlayerPosMsg(CNetMsg* pNetMsg)
{
    CUpdatePlayerPosMsg* pMsg = static_cast<CUpdatePlayerPosMsg*>(pNetMsg);
    i32 i;
    CNetPlayerHandlerPlayer* pPlayer;
    UpdateNameLists();
    for (i = 0; i < kNumPlayers; ++i)
        netPlayerHandler.m_humanPlayers[i].m_playerPos = NO_PLAYER_SEAT;
    for (i = 0; i < kNumPlayers; ++i) {
        if (pMsg->m_netPlayer[i].IsHuman()) {
            pPlayer = netPlayerHandler.GetPlayer(pMsg->m_netPlayer[i].dpid);
            if (!pPlayer) {
                add_new_player(&pMsg->m_netPlayer[i]);
                UpdateNameLists();
                pPlayer = netPlayerHandler.GetPlayer(pMsg->m_netPlayer[i].dpid);
            }
            if (pPlayer)
                *pPlayer = pMsg->m_netPlayer[i];
        }
    }
    memcpy(netPlayerHandler.m_computerPlayers, pMsg->m_compPlayer,
           sizeof(netPlayerHandler.m_computerPlayers));
    for (i = 0; i < kNumPlayers; ++i) {
        pPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pPlayer)
            pPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pPlayer) {
            GetWidget(pPlayer->m_playerPos + HANDICAP1_ID)->send_message(
                widget::WIDGET_SET_TEXT, reinterpret_cast<intptr_t>(HandiText[pPlayer->m_handicap]));
        }
    }
    if (!receivingMaps) {
        MakeHeroFilter();
        UpdateAllyEnemyFlags(false);
        DrawWindow(false);
        this->Update();
    }
}

void TSingleSelectionWindow::CheckFaces()
{
    CNetPlayerHandlerPlayer* pPlayer;
    for (i32 i = kNumPlayers - 1; i >= 0; --i) {
        pPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (pPlayer && pPlayer->m_heroIndex != DEFAULT_HERO_INDEX) {
            if (netPlayerHandler.IsFaceTaken(pPlayer->m_availableHeroes[pPlayer->m_heroIndex], i))
                GetHeroFace(1, pPlayer);
        }
    }
}

void TSingleSelectionWindow::SendPlayerFaces()
{
    CNetPlayerHandlerPlayer* pPlayer;
    for (i32 i = 1; i < kNumPlayers; ++i) {
        pPlayer = &netPlayerHandler.m_humanPlayers[i];
        if (pPlayer->IsHuman()
                && pPlayer->m_playerPos != NO_PLAYER_SEAT) {
            CRequestHeroFaceReplyMsg msg(pPlayer->m_playerPos,
                                         pPlayer->m_heroIndex);
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
        }
    }
}

// A generated map enters the same launch checks as a file on disk.
// Check the common installation and player assignments before closing
// the network session to new arrivals.
bool TSingleSelectionWindow::OnBeginGame()
{
    if (m_randomMapSelected) {
        std::string name = getRandomMapName();
        if (gbRemoteOn) {
            t_generating_map_message msg;
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
        }
        if (!make_random_map(name.c_str()))
            return false;
        if (GetHeader("random_maps",
                      name.c_str(), &m_localHeader))
            return false;
        update_game_vars(m_localHeader);
    }

    if (!loadGameMode && gpGame->sMapHeader.iVersion != MAP_FORMAT_SHADOW_OF_DEATH
            && gpGame->sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
            && gpGame->sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE
            && !Era::wogMap(gpGame->sMapHeader.iVersion))
        return false;

    if (loadGameMode) {
        t_install_level requiredLevel =
            get_game_type_install_level(m_currentHeader->m_saved.get_game_type());

        if (!g_gameContextFeatures[m_commonInstallLevel][requiredLevel]) {
            NormalDialog(
                format_string(
                    (*GameText)[GENERAL_TEXT_SAVED_GAME_VERSION_REQUIREMENT_FORMAT],
                    g_installedGameContext == GAME_CONTEXT_AB
                        ? (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE]
                        : (*GameText)[GENERAL_TEXT_SHADOW_OF_DEATH]).c_str(),
                NORMAL_DIALOG_DEFAULT);
            return false;
        }
    } else {
        t_install_level requiredLevel = get_map_version_install_level(gpGame->sMapHeader.iVersion);
        if (m_commonInstallLevel < requiredLevel) {
            NormalDialog(
                format_string(
                    (*GameText)[GENERAL_TEXT_MAP_VERSION_REQUIREMENT_FORMAT],
                    g_installedGameContext == GAME_CONTEXT_AB
                        ? (*GameText)[GENERAL_TEXT_ARMAGEDDONS_BLADE]
                        : (*GameText)[GENERAL_TEXT_SHADOW_OF_DEATH]).c_str(),
                NORMAL_DIALOG_DEFAULT);
            return false;
        }
    }

    widget* w = GetWidget(BEGIN_ID);
    if (w && (w->status & widget::WIDGET_DISABLED))
        return false;

    if (SelectionHeaders.size() == 0 && !m_randomMapSelected) {
        NormalDialog((*GameText)[GENERAL_TEXT_NO_MAPS_TO_PLAY], NORMAL_DIALOG_DEFAULT);
        return false;
    }

    CNetPlayerHandlerPlayer* player = GetThisPlayer();
    if (!loadGameMode && player->m_playerPos == NO_PLAYER_SEAT) {
        NormalDialog((*GameText)[GENERAL_TEXT_MULTIPLAYER_POSITION_REQUIRED],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }

    if (IsMultiPlayer()) {
        if (netPlayerHandler.GetPlayerCount(true) < 2) {
            NormalDialog((*GameText)[GENERAL_TEXT_MULTIPLAYER_REQUIRES_TWO_PLAYERS],
                         NORMAL_DIALOG_DEFAULT);
            return false;
        }
    }

    if (!loadGameMode && !Era::acceptOwnScripts(gpGame->sSetup.m_path, gpGame->sSetup.cFilename))
        return false;

    gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);

    if (gbRemoteOn)
        platform::refuseNewPlayers();

    ShowProgressBar();

    if (loadGameMode)
        return BeginSavedGame();
    Era::GenerationLaunch launch(m_randomMapSelected);
    return BeginNewGame();
}

void TSingleSelectionWindow::restoreSelection()
{
    UnloadProgressBar();
    UpdateGameVars();
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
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

    i32 iMonthType = giMonthType;
    i32 iMonthTypeExtra = giMonthTypeExtra;
    type_week_type iWeekType = giWeekType;
    i32 iWeekTypeExtra = giWeekTypeExtra;

    i32 loaded = gpGame->LoadGame(gpGame->sSetup.cFilename, false, false);

    giMonthType = iMonthType;
    giMonthTypeExtra = iMonthTypeExtra;
    giWeekType = iWeekType;
    giWeekTypeExtra = iWeekTypeExtra;
    if (!loaded) {
        // The header can be readable even if the world or script data
        // fails to load. Keep the picker open until a player is ready.
        restoreSelection();
        NormalDialog(language::Tr("save.error.load"), NORMAL_DIALOG_DEFAULT);
        return false;
    }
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
        SendPlayerPositions(NET_BROADCAST_DPID);
        g_playerTurn = giCurPlayer;
        if (!gpGame->TransmitSaveGame(NET_MESSAGE_RECIPIENT_ALL, 0, false, true)) {
            return false;
        }
    }

    IncProgressBar(true);
    return true;
}

// Resolve player choices through their individual hero lists before
// generating the world. The host then sends the header, seats and save.
bool TSingleSelectionWindow::BeginNewGame()
{
    type_game_type gameType;
    if (m_commonInstallLevel == GAME_CONTEXT_SOD
            || m_commonInstallLevel == GAME_CONTEXT_COMPLETE)
        gameType = GAME_TYPE_SOD;
    else if (m_commonInstallLevel == GAME_CONTEXT_AB)
        gameType = GAME_TYPE_AB;
    else
        gameType = GAME_TYPE_ROE;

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
    CNetPlayerHandlerPlayer* pPlayer;
    i32 i;
    for (i = 0; i < kNumPlayers; ++i)
        playerHeroFaces[i] = eHeroNone;
    for (i = 0; i < kNumPlayers; ++i) {
        pPlayer = &netPlayerHandler.m_humanPlayers[i];
        if (pPlayer->m_playerPos != NO_PLAYER_SEAT
                && pPlayer->m_heroIndex != DEFAULT_HERO_INDEX)
            playerHeroFaces[pPlayer->m_playerPos] =
                pPlayer->m_availableHeroes[pPlayer->m_heroIndex];
    }
    if (canPickForComputers()) {
        for (i = 0; i < kNumPlayers; ++i)
            if (!netPlayerHandler.GetPlayerInPos(i) && CanChooseHero(i))
                playerHeroFaces[i] = m_selection.selected(i);
    }
    bool started = gpGame->NewMap(gpGame->sSetup.m_path, gMapName, playerHeroFaces, gameType);
    if (!started && Era::installed()) {
        restoreSelection();
        Era::showMapStartError();
        return false;
    }
    if (started && m_randomMapSelected && canPickForComputers()
            && Era::MapSelection::remember() && !m_selection.save())
        Era::report("Cannot write MapSelection.ini");
    IncProgressBar(true);

    if (gbRemoteOn) {
        CNewMapHeaderInfoMsg mapHeaderMsg(&gpGame->sMapHeader);
        mapHeaderMsg.transmit(0, false, true);
        if (!SendPlayerPositions(NET_BROADCAST_DPID))
            return false;
        g_playerTurn = giCurPlayer;
        if (!gpGame->TransmitSaveGame(NET_MESSAGE_RECIPIENT_ALL, 0, false, true)) {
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
    i32 i;

    sNames[0] = 0;
    for (i = 0; i < 4; ++i) {
        if (netPlayerHandler.m_humanPlayers[i].IsHuman()) {
            char sTemp[256];
            sprintf(sTemp, "%s\n", language::PlayerName(
                netPlayerHandler.m_humanPlayers[i].sName, true));
            strcat(sNames, sTemp);
        }
    }
    nameList1->SetText(sNames);
    sNames[0] = 0;
    for (i = 4; i < kNumPlayers; ++i) {
        if (netPlayerHandler.m_humanPlayers[i].IsHuman()) {
            char sTemp[256];
            sprintf(sTemp, "%s\n", language::PlayerName(
                netPlayerHandler.m_humanPlayers[i].sName, true));
            strcat(sNames, sTemp);
        }
    }
    nameList2->SetText(sNames);
}

void TSingleSelectionWindow::TurnChatOn(bool update)
{
    chatToggle->SetText((*GameText)[GENERAL_TEXT_HIDE_CHAT]);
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
        DrawWindow(false);
        this->Update();
    }
}

void TSingleSelectionWindow::TurnChatOff(bool update)
{
    chatToggle->SetText((*GameText)[GENERAL_TEXT_SHOW_CHAT]);
    GetWidget(SCENARIO_DESC_ID)->show();
    m_descriptionWidget->show();
    GetWidget(CHAT_PLUG_ID)->hide();
    GetWidget(CHAT_ENTRY_ID)->hide();
    GetWidget(SLIDER_CHATWINDOW_ID)->hide();
    GetWidget(CHAT_TEXT_ID)->hide();
    GetWidget(SSW_CHAT_SLIDER_BACKGROUND)->hide();
    nameList1->hide();
    nameList2->hide();
    SetFocus(NO_WIDGET_ID);
    chatShowing = false;
    if (update) {
        DrawWindow(false);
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
        i32 pos, TTownType town, bool inPopup)
{
    CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayerInPos(pos);
    if (!pPlayer)
        pPlayer = netPlayerHandler.GetCompPlayerInPos(pos);
    if (pPlayer) {
        pPlayer->m_townType = town;
        pPlayer->m_heroIndex = DEFAULT_HERO_INDEX;
        MakeHeroFilter();
        CheckFaces();
        if (!inPopup)
            DrawHeroAdvancedOption(pos, true, -1);
    }
}

bool TSingleSelectionWindow::HasMultipleTowns(i32 gamePos)
{
    NewSMapHeader* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    if (slotAtt->HasRandomAlignment)
        return false;
    i32 alignmentCount = get_alignment_count(slotAtt->legal_alignments);
    if (alignmentCount > 1)
        return true;
    return false;
}

bool TSingleSelectionWindow::CanChooseTown(i32 gamePos)
{
    if (loadGameMode)
        return false;
    CMapHeaderData* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    bool isHotSeat = iMPNetProtocol == MP_HOTSEAT;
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

bool TSingleSelectionWindow::CanChooseHero(i32 gamePos)
{
    if (loadGameMode)
        return false;
    CMapHeaderData* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    if (canPickForComputers())
        return gpGame->sSetup.playerPos[gamePos] >= 0 && GetDisplayTown(gamePos) != eTownNeutral
            && (slotAtt->GenerateHero || slotAtt->hasRandomHero);
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    if (!player)
        player = netPlayerHandler.GetCompPlayerInPos(gamePos);
    bool isHotSeat = iMPNetProtocol == MP_HOTSEAT;
    if (!isHotSeat && player->IsHuman()
            && player->dpid != gsThisNetPlayerInfo.dpid)
        return false;
    if (GetDisplayTown(gamePos) == eTownNeutral)
        return false;
    if (!player->IsHuman())
        return false;
    if (slotAtt->GenerateHero)
        return true;
    if (slotAtt->hasRandomHero)
        return true;
    return false;
}

THeroID TSingleSelectionWindow::GetDisplayFace(i32 gamePos)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    if (!player)
        player = netPlayerHandler.GetCompPlayerInPos(gamePos);
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &gpGame->sMapHeader.PlayerSlotAttributes[gamePos];
    THeroID heroId;
    if (loadGameMode) {
        if (slotAtt->nonRandomHeroCustomPortrait != eHeroNone)
            return slotAtt->nonRandomHeroCustomPortrait;
        heroId = gpGame->sSetup.startingHero[gamePos];
    } else if (slotAtt->GenerateHero || slotAtt->hasRandomHero) {
        if (player->m_heroIndex == DEFAULT_HERO_INDEX)
            return eHeroNone;
        heroId = player->m_availableHeroes[player->m_heroIndex];
    } else {
        if (slotAtt->nonRandomHeroCustomPortrait != eHeroNone)
            return slotAtt->nonRandomHeroCustomPortrait;
        // Retail bug: this returns the absent portrait for a fixed hero.
        // GetHeroInPos reads nonRandomHeroId in the same position.
        heroId = slotAtt->nonRandomHeroCustomPortrait;
    }
    const std::map<THeroID, CMapHeaderData::t_hero_customization>& setups =
        gpGame->sMapHeader.m_heroPlayerSetups;
    std::map<THeroID, CMapHeaderData::t_hero_customization>::const_iterator it = setups.find(heroId);
    if (it != setups.end() && it->second.m_portrait != eHeroNone)
        heroId = it->second.m_portrait;
    return heroId;
}

THeroID TSingleSelectionWindow::GetHeroInPos(i32 gamePos)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    if (!player)
        player = netPlayerHandler.GetCompPlayerInPos(gamePos);
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &gpGame->sMapHeader.PlayerSlotAttributes[gamePos];
    if (slotAtt->GenerateHero || slotAtt->hasRandomHero) {
        if (player->m_heroIndex == DEFAULT_HERO_INDEX)
            return eHeroNone;
        return player->m_availableHeroes[player->m_heroIndex];
    }
    if (slotAtt->nonRandomHeroId != eHeroNone)
        return slotAtt->nonRandomHeroId;
    return player->m_availableHeroes[player->m_heroIndex];
}

// Show the player's choice for a random or multi-town seat, even if it is
// still unset. A seat with one fixed town always shows that town.
TTownType TSingleSelectionWindow::GetDisplayTown(i32 gamePos)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    if (!player)
        player = netPlayerHandler.GetCompPlayerInPos(gamePos);
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &gpGame->sMapHeader.PlayerSlotAttributes[gamePos];
    if (slotAtt->HasRandomAlignment || HasMultipleTowns(gamePos))
        return player->m_townType;
    return pick_alignment(slotAtt->legal_alignments, true);
}

TMapOfText TSingleSelectionWindow::get_current_map() const
{
    if (m_randomMapSelected || currentMap < 0
            || static_cast<u32>(currentMap) >= SelectionHeaders.size())
        return language::RunningMap();
    return SelectionHeaders[currentMap].get_map();
}

const char* TSingleSelectionWindow::GetHeroName(i32 gamePos)
{
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &gpGame->sMapHeader.PlayerSlotAttributes[gamePos];
    if (loadGameMode) {
        if (slotAtt->nonRandomHeroId != eHeroNone) {
            if (strlen(slotAtt->nonRandomHeroCustomName) > 0)
                return language::HeroName(slotAtt->nonRandomHeroCustomName,
                                          slotAtt->nonRandomHeroId, get_current_map());
        }
        THeroID heroId = gpGame->sSetup.startingHero[gamePos];
        if (heroId == eHeroNone)
            return (*GameText)[GENERAL_TEXT_SETUP_NONE];
        const std::map<THeroID, CMapHeaderData::t_hero_customization>& setups =
            gpGame->sMapHeader.m_heroPlayerSetups;
        std::map<THeroID, CMapHeaderData::t_hero_customization>::const_iterator it = setups.find(heroId);
        if (it != setups.end()
                && !it->second.m_name.empty())
            return language::HeroName(it->second.m_name.c_str(), heroId, get_current_map());
        return language::HeroName(gpGame->heroPool[heroId].name, heroId, get_current_map());
    }
    THeroID heroId = GetHeroInPos(gamePos);
    if (heroId == eHeroNone)
        return (*GameText)[GENERAL_TEXT_SETUP_NONE];
    if (slotAtt->nonRandomHeroId != eHeroNone) {
        if (strlen(slotAtt->nonRandomHeroCustomName) > 0)
            return language::HeroName(slotAtt->nonRandomHeroCustomName,
                                      slotAtt->nonRandomHeroId, get_current_map());
    }
    if (slotAtt->nonRandomHeroId != eHeroNone && !slotAtt->GenerateHero
            && !slotAtt->hasRandomHero)
        heroId = slotAtt->nonRandomHeroId;
    const std::map<THeroID, CMapHeaderData::t_hero_customization>& setups =
        gpGame->sMapHeader.m_heroPlayerSetups;
    std::map<THeroID, CMapHeaderData::t_hero_customization>::const_iterator it = setups.find(heroId);
    if (it != setups.end()
            && !it->second.m_name.empty())
        return language::HeroName(it->second.m_name.c_str(), heroId, get_current_map());
    return language::HeroName(gpGame->heroPool[heroId].name, heroId, get_current_map());
}

// Save the edited name as the default for network games and redraw its row.
void TSingleSelectionWindow::OnNameChange(i32 gamePos, const char* newName)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    SetFocus(NO_WIDGET_ID);
    if (player) {
        strcpy(player->sName, newName);
        strcpy(gConfig.cNetName, newName);
        WritePrefs();
    }
    textWidget* w = static_cast<textWidget*>(GetWidget(gamePos + HERO_SETTING_1_ID));
    w->SetText(language::PlayerName(player->sName, true));
    DrawHeroAdvancedOption(gamePos, true, -1);
}

void TSingleSelectionWindow::UpdateNames()
{
    CNetPlayerHandlerPlayer* player;
    textWidget* name;
    for (i32 i = 0; i < kNumPlayers; ++i) {
        player = netPlayerHandler.GetPlayerInPos(i);
        name = static_cast<textWidget*>(GetWidget(i + HERO_SETTING_1_ID));
        if (!player)
            name->SetText((*GameText)[GENERAL_TEXT_DEFAULT_PLAYER_NAME]);
        else
            name->SetText(language::PlayerName(player->sName, true));
    }
}

bool TSingleSelectionWindow::HighlightFile(char* filename)
{
    i32 len = strlen(filename);
    for (i32 i = 0; i < SelectionHeaders.size(); ++i) {
        if (compareIgnoringCase(filename, SelectionHeaders[i].m_setup.cFilename, len)
                == 0) {
            currentIndex = i;
            currentMap = i;
            if (currentIndex + g_scenarioListVisibleRows > SelectionHeaders.size())
                currentIndex = SelectionHeaders.size() - g_scenarioListVisibleRows;
            if (currentIndex < 0)
                currentIndex = 0;
            fileSlider->SetState(currentIndex);
            return true;
        }
    }
    return false;
}

// A generated hero may use the random portrait even when the local
// player cannot change it. A random town has no fixed resource bonus.
void TSingleSelectionWindow::DrawHeroAdvancedOption(i32 playerPos,
                                                    bool update,
                                                    i32 position)
{
    if (position == -1)
        position = CalcPosition(playerPos);
    button* b = static_cast<button*>(GetWidget(playerPos + HERO_POSITION_1_ID));
    b->Draw();
    Panels[playerPos]->Draw(0, 0, Panels[0]->GetWidth(),
                                 Panels[0]->GetHeight(),
                                 gpWindowManager->screenBitmap, 57,
                                 position * 50 + 128, true);
    GetWidget(playerPos + HUMAN_CPU1_ID)->Draw();
    GetWidget(playerPos + HANDICAP1_ID)->Draw();
    CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayerInPos(playerPos);
    if (pPlayer == NULL)
        pPlayer = netPlayerHandler.GetCompPlayerInPos(playerPos);
    if (loadGameMode) {
        const TTownType townType = gpGame->sSetup.alignment[playerPos];
        TownPix->Draw(0, townType * 2 + 2, 0, 0, TownPix->GetWidth(),
                        TownPix->GetHeight(), gpWindowManager->screenBitmap,
                        176, position * 50 + 130, false, true);
        tinyFont->DrawBoundedString(townManager::GetTownTypeName(townType),
            gpWindowManager->screenBitmap, 164, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        THeroID heroFace = GetDisplayFace(playerPos);
        if (heroFace != eHeroNone) {
            HeroPix[heroFace]->Draw(0, 0, HeroPix[0]->GetWidth(),
                HeroPix[0]->GetHeight(), gpWindowManager->screenBitmap,
                252, position * 50 + 130, false);
            const char* faceName = GetHeroName(playerPos);
            tinyFont->DrawBoundedString(faceName,
                gpWindowManager->screenBitmap, 240, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        } else {
            noHero->Draw(0, 0, noHero->GetWidth(), noHero->GetHeight(),
                gpWindowManager->screenBitmap, 252, position * 50 + 130, false);
            tinyFont->DrawBoundedString((*GameText)[GENERAL_TEXT_SETUP_NONE],
                gpWindowManager->screenBitmap, 240, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        }
        i32 sprite;
        i32 agr = gpGame->sSetup.startingBonus[playerPos];
        switch (agr) {
        case NEW_MAP_BONUS_ARTIFACT:
            sprite = BONUS_FRAME_ARTIFACT;
            break;
        case NEW_MAP_BONUS_GOLD:
            sprite = BONUS_FRAME_GOLD;
            break;
        case NEW_MAP_BONUS_RESOURCE:
            if (townType == eTownConflux)
                sprite = eTownInferno;
            else
                sprite = townType;
            break;
        case NEW_MAP_BONUS_RANDOM:
            sprite = BONUS_FRAME_RANDOM;
            break;
        }
        Resource->Draw(0, sprite, 0, 0, Resource->GetWidth(),
                         Resource->GetHeight(),
                         gpWindowManager->screenBitmap, 328, position * 50 + 130, false, true);
        if (agr == NEW_MAP_BONUS_RANDOM)
            tinyFont->DrawBoundedString((*GameText)[GENERAL_TEXT_SETUP_RANDOM],
                gpWindowManager->screenBitmap, 316, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        else
            tinyFont->DrawBoundedString(AGRText[agr],
                gpWindowManager->screenBitmap, 316, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    } else {
        TTownType townType = GetDisplayTown(playerPos);
        widget* left = GetWidget(playerPos + TOWN_LEFT1_ID);
        widget* rite = GetWidget(playerPos + TOWN_RITE1_ID);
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
        if (townType == eTownNeutral) {
            // The town uses the random hero's dimensions. Both
            // images are 48 by 32 pixels in the game data.
            randomTown->Draw(0, 0, randomHero->GetWidth(),
                randomHero->GetHeight(), gpWindowManager->screenBitmap,
                176, position * 50 + 130, false);
            tinyFont->DrawBoundedString((*GameText)[GENERAL_TEXT_SETUP_RANDOM],
                gpWindowManager->screenBitmap, 164, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        } else {
            TownPix->Draw(0, townType * 2 + 2, 0, 0, TownPix->GetWidth(),
                TownPix->GetHeight(), gpWindowManager->screenBitmap, 176,
                position * 50 + 130, false, true);
            tinyFont->DrawBoundedString(townManager::GetTownTypeName(townType),
                gpWindowManager->screenBitmap, 164, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        }
        THeroID heroFace = GetDisplayFace(playerPos);
        left = GetWidget(playerPos + HERO_LEFT1_ID);
        rite = GetWidget(playerPos + HERO_RITE1_ID);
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
        if (heroFace == eHeroNone && !HasRandomHero(playerPos) && !HasNonRandomHero(playerPos))
            bNoHero = true;
        if (heroFace == eHeroNone) {
            if (canChooseHero || (townType == eTownNeutral && !bNoHero)
                    || HasRandomHero(playerPos)) {
                randomHero->Draw(0, 0, randomHero->GetWidth(),
                    randomHero->GetHeight(),
                    gpWindowManager->screenBitmap, 252, position * 50 + 130, false);
                tinyFont->DrawBoundedString(
                    (*GameText)[GENERAL_TEXT_SETUP_RANDOM],
                    gpWindowManager->screenBitmap, 240, position * 50 + 162, 71,
                    16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
            } else {
                noHero->Draw(0, 0, noHero->GetWidth(), noHero->GetHeight(),
                    gpWindowManager->screenBitmap, 252, position * 50 + 130, false);
                tinyFont->DrawBoundedString(
                    (*GameText)[GENERAL_TEXT_SETUP_NONE],
                    gpWindowManager->screenBitmap, 240, position * 50 + 162, 71,
                    16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
            }
        } else {
            const char* faceName = GetHeroName(playerPos);
            HeroPix[heroFace]->Draw(0, 0, HeroPix[0]->GetWidth(),
                HeroPix[0]->GetHeight(), gpWindowManager->screenBitmap,
                252, position * 50 + 130, false);
            tinyFont->DrawBoundedString(faceName,
                gpWindowManager->screenBitmap, 240, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        }
        left = GetWidget(playerPos + RES_LEFT1_ID);
        rite = GetWidget(playerPos + RES_RITE1_ID);
        i32 sprite;
        i32 agr = pPlayer->m_startBonusIndex;
        switch (agr) {
        case NEW_MAP_BONUS_ARTIFACT:
            sprite = BONUS_FRAME_ARTIFACT;
            break;
        case NEW_MAP_BONUS_GOLD:
            sprite = BONUS_FRAME_GOLD;
            break;
        case NEW_MAP_BONUS_RESOURCE:
            if (townType == eTownConflux) {
                sprite = eTownInferno;
                break;
            } else if (townType != eTownNeutral) {
                sprite = townType;
                break;
            } else {
                pPlayer->m_startBonusIndex = NEW_MAP_BONUS_RANDOM;
                agr = NEW_MAP_BONUS_RANDOM;
                sprite = BONUS_FRAME_RANDOM;
                break;
            }
        case NEW_MAP_BONUS_RANDOM:
            sprite = BONUS_FRAME_RANDOM;
            break;
        }
        if (agr == NEW_MAP_BONUS_RANDOM)
            tinyFont->DrawBoundedString((*GameText)[GENERAL_TEXT_SETUP_RANDOM],
                gpWindowManager->screenBitmap, 316, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        else
            tinyFont->DrawBoundedString(AGRText[agr],
                gpWindowManager->screenBitmap, 316, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        Resource->Draw(0, sprite, 0, 0, Resource->GetWidth(),
            Resource->GetHeight(), gpWindowManager->screenBitmap, 328,
            position * 50 + 130, false, true);
        bool hasTown = true;
        if (townType == eTownNeutral)
            hasTown = false;
        if (GetThisPlayerGamePos() == playerPos
                || (IsHost()
                    && !pPlayer->IsHuman()
                    && (CanChooseTown(playerPos) || hasTown))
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
    widget* w = GetWidget(playerPos + HERO_SETTING_1_ID);
    w->show();
    w->Draw();
    if (!IsMultiPlayer())
        GetWidget(playerPos + PLAYER_NAME_EDIT_1)->Draw();
    if (update)
        gpWindowManager->UpdateScreen(13, position * 50 + 127, 382, 54);
}

// Count visible seats before this one. Saved games also skip dead players.
i32 TSingleSelectionWindow::CalcPosition(i32 playerPos)
{
    i32 nextColor = 0;
    for (i32 i = 0; i < playerPos; ++i) {
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;
        if (loadGameMode && gpGame->playerDead[i])
            continue;
        ++nextColor;
    }
    return nextColor;
}

bool TSingleSelectionWindow::OnBadVersionMsg(CNetMsg* pNetMsg)
{
    RemoteCleanup();
    CBadVersionMsg* pMsg = static_cast<CBadVersionMsg*>(pNetMsg);
    sprintf(gText, pMsg->m_errText, gameVersion, pMsg->m_version);
    // 20000 is the x coordinate. The box would run off the screen,
    // so CalculateNormalDialogSize centers it.
    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, 20000);
    return true;
}

// Retail bug: on the save screen no saved game is selected while the typed
// name belongs to none. Ctrl+Delete then asks about whatever lies in memory
// before the list, often an empty name, and Yes crashes the game. In the name
// field Delete alone only edits the name.
void TSingleSelectionWindow::OnDeleteFile()
{
    if (static_cast<u32>(currentMap) >= SelectionHeaders.size()
        || (gbRemoteOn && !saveGameMode))
        return;
    if (!loadGameMode && !saveGameMode)
        return;
#if HOMM3_FIX_BUGS
    // Typing a name that belongs to no saved game selects nothing.
    if (currentMap == -1)
        return;
#endif
    char* fileName = SelectionHeaders[currentMap].m_setup.cFilename;
    sprintf(gText, (*GameText)[GENERAL_TEXT_DELETE_SAVE_PROMPT_FORMAT], fileName);
    NormalDialog(gText, NORMAL_DIALOG_YESNO);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
        return;
    char path[GAME_PATH_SIZE];
    if (!Era::savePath(path, fileName) || !platform::deleteFile(path))
        return;
    i32 i;
    for (i = 0; i < m_fileHeaders.size(); ++i) {
        if (strcmp(m_fileHeaders[i].m_setup.cFilename, fileName) == 0)
            break;
    }
    SelectionHeaders.erase(SelectionHeaders.begin() + currentMap);
    m_fileHeaders.erase(m_fileHeaders.begin() + i);
    fileSlider->SetResolution(SelectionHeaders.size() - (g_scenarioListVisibleRows - 1));
    if (SelectionHeaders.size() > 0) {
        SortMaps(SORT_MAPS_BY_VERSION, true, true);
        SetCurrentMap(0, true);
    } else {
        DrawWindow(false);
        SetCurrentMap(-1, true);
    }
}

// The modal callback still receives a message. The window Update ignores it.
static i32 Update(message& msg)
{
    return g_scenarioSelectionWindow->Update();
}

CSingleSelectionNetMsgHandler::CSingleSelectionNetMsgHandler()
{
    m_wasCompressed = false;
}

// Peek before dispatch. The popup consumes only the messages it handles.
//
// Retail bug: A successful peek at a compressed packet leaks the decoded
// copy. Taking the packet decodes it again and frees only the second copy.
// If the packet stays queued, the cleanup test sees a false flag because
// GetRemoteData ignores the output argument.
CNetMsg* CSingleSelectionNetMsgHandler::CheckHandleNet(bool inPopup, bool* msgReceived)
{
    CNetMsg* pNetMsg = GetRemoteData(false, &m_wasCompressed);
    if (!pNetMsg)
        return NULL;
    return HandleNetMsg(pNetMsg);
}

CNetMsg* CSingleSelectionNetMsgHandler::HandleNetMsg(CNetMsg* pNetMsg)
{
    switch (pNetMsg->m_subType) {
    case RS_REQUEST_HERO_FACE:
        g_scenarioSelectionWindow->OnRequestHeroFaceMsg(pNetMsg, true);
        pNetMsg = GetRemoteData(true, NULL);
        DestroyMsg(pNetMsg);
        break;
    case RS_TOWN_UPDATE:
        g_scenarioSelectionWindow->OnTownUpdateMsg(pNetMsg, true);
        pNetMsg = GetRemoteData(true, NULL);
        DestroyMsg(pNetMsg);
        break;
    case RS_SETAGR:
        g_scenarioSelectionWindow->OnSetAGRMsg(pNetMsg, true);
        pNetMsg = GetRemoteData(true, NULL);
        DestroyMsg(pNetMsg);
        break;
    case RS_REQUEST_HERO_FACE_REPLY:
        g_scenarioSelectionWindow->OnRequestHeroFaceReplyMsg(pNetMsg, true);
        pNetMsg = GetRemoteData(true, NULL);
        DestroyMsg(pNetMsg);
        break;
    case RS_CHAT_MSG: {
        CChatMsg* pMsg = static_cast<CChatMsg*>(pNetMsg);
        g_scenarioSelectionWindow->ReceiveChat(pMsg->m_dpidFrom, pMsg->m_sMsg, true);
        pNetMsg = GetRemoteData(true, NULL);
        DestroyMsg(pNetMsg);
        break;
    }
    case RS_SETUP_PING:
        g_scenarioSelectionWindow->OnPingMsg(pNetMsg);
        pNetMsg = GetRemoteData(true, NULL);
        DestroyMsg(pNetMsg);
        break;
    case RS_SETUP_PING_RESPONSE:
        g_scenarioSelectionWindow->OnPingResponseMsg(pNetMsg, true);
        pNetMsg = GetRemoteData(true, NULL);
        DestroyMsg(pNetMsg);
        break;
    default:
        if (m_wasCompressed)
            DestroyMsg(pNetMsg);
    }
    return NULL;
}

// Register the player before assigning a map seat. A lower common
// installation level may make the current map or Conflux unavailable.
void TSingleSelectionWindow::add_new_player(CNetPlayerInfo* playerInfo)
{
    netPlayerHandler.AddNewPlayer(playerInfo);

    t_install_level level = calc_max_common_install_level();
    if (level != m_commonInstallLevel) {
        m_commonInstallLevel = level;
        if (m_randomMapSelected)
            set_random_header();
        if (inAdvancedOptions) {
            if (loadGameMode) {
                t_install_level requiredLevel =
                    get_game_type_install_level(m_currentHeader->m_saved.get_game_type());
                if (!g_gameContextFeatures[m_commonInstallLevel][requiredLevel])
                    TurnOffAdvancedOptions();
            } else {
                if (!m_randomMapSelected) {
                    t_install_level requiredLevel = get_map_version_install_level(gpGame->sMapHeader.iVersion);
                    if (!g_gameContextFeatures[m_commonInstallLevel][requiredLevel])
                        TurnOffAdvancedOptions();
                }
                if (inAdvancedOptions && m_commonInstallLevel == GAME_CONTEXT_ROE) {
                    for (i32 i = 0; i < kNumPlayers; i++) {
                        if (gpGame->sSetup.playerPos[i] < 0)
                            continue;
                        CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
                        if (!player)
                            player = netPlayerHandler.GetCompPlayerInPos(i);
                        if (player && GetDisplayTown(i) == eTownConflux) {
                            player->m_townType = eTownNeutral;
                            UpdateTown(i, player->m_townType, false);
                        }
                    }
                }
            }
        }
    }
}

void TSingleSelectionWindow::remove_player(u32 dpid)
{
    netPlayerHandler.DeletePlayer(dpid);
    m_commonInstallLevel = calc_max_common_install_level();
}

t_install_level TSingleSelectionWindow::calc_max_common_install_level() const
{
    std::bitset<GAME_CONTEXT_COUNT> features = ~std::bitset<GAME_CONTEXT_COUNT>();
    for (i32 i = 0; i < kNumPlayers; ++i) {
        const CNetPlayerHandlerPlayer* player = &netPlayerHandler.m_humanPlayers[i];
        if (player->dpid)
            features &= g_gameContextFeatures[player->m_installLevel];
    }

    i32 level = GAME_CONTEXT_COMPLETE;
    for (;;) {
        if (features[level])
            break;
        level--;
    }
    return static_cast<t_install_level>(level);
}

// Map list storage and the selection rows copied from it.

// Copy m_heroPlayerSetups with the surrounding NewSMapHeader.
