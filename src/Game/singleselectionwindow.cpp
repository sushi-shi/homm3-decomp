#include "prefs.h"
#include "va.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "terrain.h"
#include "struct.h"
#include "textwdgt.h"
#include "gamecontext.h"
#include "savegame.h"
#include "game.h"
#include "map_io.h"
#include "dxplay.h"
#include "remote.h"
#include "netmsg.h"
#include "singleselectionwindow.h"
#include "button.h"
#include "u2dvers.h"
#include "array.h"

#include <algorithm>
#include <bitset>
#include <direct.h>
#include <io.h>
#include <map>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "advmgr.h"
#include "armygrp.h"
#include "autoarrayptr.h"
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
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "netgame.h"
#include "newgame.h"
#include "playercount.h"
#include "progress_bar.h"
#include "rmg_request.h"
#include "singleselectionpopups.h"
#include "slider.h"
#include "soundmgr.h"
#include "text.h"
#include "textntry.h"
#include "textscroller.h"
#include "townmgr.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"
// FLAGGED FOR CLEANUP (accepted for 100%): nothing here uses
// campaignmusic.h. Its declarations keep CEnterNameEdit::OnKeyPress's
// stack slots now that this file reads the game's shared precompiled
// prefix, which numbers its own symbols one higher.
//
// Evidence: homm3 vc6 states 0x57cdc0 --knob handles. See
// docs/cleanup/levers.md, "Name entry include".
#include "campaignmusic.h"

// Evidence: The next aligned object leaves 257 to 260 bytes for the map path.
// The Windows path limit is inferred.
DATA(0x00683238) static char g_mapFileName[260] = "Arrogance.h3m";

// The save field starts with the last filename, stripped of its extension.
//
// Evidence: Android exports the NEWGAME.gm1 buffer at 0x292c30. OnKeyPress at
// 0x1de41c compares the edit text against it. Windows leaves 253..260
// bytes before the following aligned object. The path limit is inferred.
DATA(0x0068333c) char lastSaveName[260] = "NEWGAME.gm1";

DATA(0x0069fc2c) char saved_game_filename[351];

// The selection and scenario panels show the same difficulty percentages.
//
// Evidence: DC declares unsigned long elements. Windows stores writable data.
DATA(0x00683440) unsigned long difficultyRating[GAME_DIFFICULTY_COUNT] = {
    80, 100, 130, 160, 200
};
DATA(0x00683454) int lastDiff = GAME_DIFFICULTY_NORMAL;
// GetFileSpecNbr selects the search pattern for the current game mode.
//
// Evidence: The literal addresses run in reverse order. DC exports fileSpec.
DATA(0x00683458) const char* fileSpec[5] = {
    DATA_COMPGEN(0x00683494, mapFileSpec, "*.h3m"),
    DATA_COMPGEN(0x0068348c, savedGameFileSpec, "*.gm?"),
    DATA_COMPGEN(0x00683484, campaignGameFileSpec, "*.cgm"),
    DATA_COMPGEN(0x0068347c, tutorialMapFileSpec, "*.tut"),
    DATA_COMPGEN(0x00683474, tutorialGameFileSpec, "*.tgm")
};

// DoDialogDraw uses this message pump alongside HeroWindowHandler.
static int Update(message& msg);

// Evidence: Both calls in SoD reach 0x67e7e0 directly, with no incremental jump.
static std::string getRandomMapName();

// Evidence: ProcessRightSelect expands both resource bonus helpers.
VA(0x00576e00, 0x80)
DC_ADDRESS(0x12f6d4, 0xbc)
MAC_ADDRESS(0x16d4f4, 0xb0)
OD_ADDRESS(0x668c10, 0xa4)
DC_LOC(164, 20)
const char* GetResourceBonusCaption(int townType)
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

VA(0x00576e80, 0x80)
DC_ADDRESS(0x12f790, 0xbc)
MAC_ADDRESS(0x16d5a4, 0xb0)
OD_ADDRESS(0x668ce0, 0xa4)
DC_LOC(187, 19)
const char* GetResourceBonusDescription(int townType)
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
//
// Evidence: Mac RTTI at data+0x4f340 identifies the class. Windows vtable 0x641b14
// includes the deleting destructor, set_max_value and increment.
class type_map_creation_bar : public type_progress_bar {
public:
    std::vector<widget*> m_widgets;   // +0x0c
    heroWindow* m_window;             // +0x1c
    CSprite* m_barSprite;             // +0x20
    // Skip repaints until the position changes by at least 1/256.
    int m_drawnPosition;              // +0x24

    type_map_creation_bar(int totalSteps);
    virtual ~type_map_creation_bar();
    virtual void set_max_value(int totalSteps);
    virtual void increment(int amount);
    void draw();
};
// Evidence: make_random_map places the progress object at ebp-0x5c (0x5862ef).
SIZE(type_map_creation_bar, 0x28);

// Evidence: Complete and Mac place these definitions between the bonus text
// functions and SavedGameExists.
VA(0x00576F00, 0x190)
MAC_ADDRESS(0x16d654, 0x21c)
OD_ADDRESS(0x668db0, 0x200)
type_map_creation_bar::type_map_creation_bar(int totalSteps)
    : type_progress_bar(totalSteps)
{
    m_barSprite = ResourceManager::GetSprite(
        DATA_COMPGEN(0x0067F5AC, progressBarSpriteName, "loadprog.def"));
    m_drawnPosition = 0;
    m_window = new TDialogBox(240, 236, 320, 128,
        heroWindow::SAVEBACK | heroWindow::DROP_SHADOW);

    textWidget* captionWidget;
    const char* caption = (*GameText)[GENERAL_TEXT_CREATING_MAP];
    int captionX;
    int captionWidth = medFont->get_string_width(caption);
    captionX = (m_window->width - captionWidth) / 2;
    captionWidget = new textWidget(
        captionX, 30, captionWidth, 20, caption,
        DATA_COMPGEN(0x0065F2EC, progressBarFontName, "medfont.fnt"),
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
    m_widgets.push_back(captionWidget);

    for (unsigned int i = 0; i < m_widgets.size(); i++)
        m_window->AddWidget(m_widgets[i], -1);
    gpWindowManager->AddWindow(m_window, -1, true);
    draw();
    gpWindowManager->UpdateScreen();
}

VA_COMPGEN(0x00577090, 0x21, SCALAR_DELETING_DTOR, type_map_creation_bar)

VA(0x005770C0, 0xBE)
MAC_ADDRESS(0x16d870, 0x118)
OD_ADDRESS(0x669080, 0x113)
type_map_creation_bar::~type_map_creation_bar()
{
    gpWindowManager->RemoveWindow(m_window);
    delete m_window;
    if (m_barSprite)
        ResourceManager::Dispose(m_barSprite);
    for (unsigned int i = 0; i < m_widgets.size(); i++)
        delete m_widgets[i];
}

VA(0x00577180, 0x17F)
MAC_ADDRESS(0x16d988, 0x1fc) // MAC_ABSTRACTION_FROM(tokens1:adf3e602a908,33.7891): restore both CSprite bitmap-overload calls; native 0x16da90/0x16db18 expands the same map/width/height/pitch forwarding.
void type_map_creation_bar::draw()
{
    int i;
    int position;
    int fullRow;

    if (!m_barSprite || m_steps <= 0)
        return;

    position = m_done * 256 / m_steps;
    fullRow = position / 16;
    if (position == m_drawnPosition)
        return;
    m_drawnPosition = position;
    position = position % 16;
    m_window->DrawWindow(false,
        heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);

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

VA(0x00577300, 0x12)
MAC_ADDRESS(0x16db84, 0x24)
OD_ADDRESS(0x669440, 0x26)
void type_map_creation_bar::set_max_value(int totalSteps)
{
    m_steps = totalSteps;
    draw();
}

// Evidence: Both Mac and Windows keep this vtable method after set_max_value.
// The generator also expands its final increment.
VA(0x00577320, 0x31)
MAC_ADDRESS(0x16dba8, 0x58)
OD_ADDRESS(0x669470, 0x3c)
void type_map_creation_bar::increment(int amount)
{
    m_done = min(m_done + amount, m_steps);
    draw();
}

// Try the selected filename with the game mode's suffix in the games
// directory. Move up one directory even if the open fails.
//
// Evidence: DC keeps tempText[100] and the call from SaveValid but returns false.
DC_ADDRESS(0x12f84c, 0x20)
MAC_ADDRESS(0x16dc00, 0x84)
DC_LOC(209, 19)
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

VA(0x00577360, 0x1C5)
DC_ADDRESS(0x12f86c, 0x15c)
MAC_ADDRESS(0x16dc84, 0x18c)
OD_ADDRESS(0x669550, 0x14f)
DC_LOC(230, 36)
bool SaveValid(const char* filename)
{
    char tempText[100];
    bool exitFlag = false;

    if (get_available_disk_space() < 0x100000) {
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

DATA(0x0069fb0c) int saveCurPlayer;
DATA(0x0069fb24) THeroID playerHeroFaces[kNumPlayers];
DATA(0x0069fbf8) int ArtifactGoldResource[kNumPlayers];
// Evidence: DC exports tew. Complete has 64 unreferenced bytes between VictoryText
// and the scenario window pointer, enough for sixteen pointers.
DATA(0x0069fba8) textEntryWidget* tew[16];

// The campaign briefing borrows the live game headers. Copying out saves
// the current player separately and copying back restores it.
VA(0x00577530, 0x20C)
DC_ADDRESS(0x12f9c8, 0x3a0)
MAC_ADDRESS(0x16de10, 0x320)
OD_ADDRESS(0x669700, 0x147)
DC_LOC(268, 26)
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

// Evidence: Explicit zero initializers place these globals together at 0x69fda0
// through 0x69fdd3 in declaration order. DC retains the same order for
// the shared globals.

// Show the empty save list notice once on the next pass through WindowHandler.
DATA(0x0069fda0) bool notifyNoSaved = false;
// SetHumanSlot checks the saved human seats before assigning open ones.
// game::Load restores this array from t_save_game_header::m_wasHuman.
DATA(0x0069fda4) int g_wasHuman[kNumPlayers] = {0};
// UpdateGameVars restores this snapshot when the save dialog has no
// current file. The campaign briefing borrows the same pointer.
DATA(0x0069fdc4) game* saveHeader = NULL;
// The filename editor reduces the save list from eighteen rows to sixteen.
DATA(0x0069fdc8) static int g_scenarioListVisibleRows = 0;

DATA(0x0069fdcc) HANDLE hMouseThread = NULL;
DATA(0x0069fdd0) HANDLE hEndMouseThreadEvent = NULL;

VA(0x00577740, 0x4E)
DC_ADDRESS(0x12fd68, 0x4e)
OD_ADDRESS(0x6698a0, 0x4e)
DC_LOC(299, 13)
unsigned __stdcall ProcessMouse(void* nothing)
{
    while (WaitForSingleObject(hEndMouseThreadEvent, 41) == WAIT_TIMEOUT) {
        if (bInShutDown)
            break;

        gpMouseManager->CheckUpdate();
    }
    _endthreadex(0);
    return 0;
}

VA(0x00577790, 0x7B)
DC_ADDRESS(0x12fdb8, 0x1c)
MAC_ADDRESS(0x16e31c, 0x3c)
OD_ADDRESS(0x669910, 0x91)
DC_LOC(314, 28)
void StartMouseThread()
{
    unsigned threadId;

    if (hMouseThread)
        return;

    gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
    hEndMouseThreadEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
    if (!hEndMouseThreadEvent)
        return;

    gpSoundManager->service_sounds();
    hMouseThread = (HANDLE)_beginthreadex(
        NULL, 0, ProcessMouse, NULL, 0, &threadId);
    if (!hMouseThread) {
        CloseHandle(hEndMouseThreadEvent);
        hEndMouseThreadEvent = NULL;
    }
}

// Evidence: Windows calls this from SetupScenarioOptions and expands it in make_random_map.
VA(0x00577810, 0x61)
DC_ADDRESS(0x12fdd4, 0x1c)
MAC_ADDRESS(0x16e358, 0x30)
OD_ADDRESS(0x6699d0, 0x72)
DC_LOC(344, 21)
void StopMouseThread()
{
    if (!hMouseThread)
        return;

    SetEvent(hEndMouseThreadEvent);
    WaitForSingleObject(hMouseThread, INFINITE);
    CloseHandle(hMouseThread);
    hMouseThread = NULL;
    CloseHandle(hEndMouseThreadEvent);
    hEndMouseThreadEvent = NULL;
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
}

// The lobby sends the product version with its initial setup message.
DC_ADDRESS(0x12fdf0, 0x92)
MAC_ADDRESS(0x16e388, 0x24)
DC_LOC(368, 12)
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

// Evidence: DC keeps both hero tests file-local and calls them from ProcessRightSelect.
// Windows expands both calls and looks up the current slot for each test.
DC_ADDRESS(0x12fe84, 0x2c)
MAC_ADDRESS(0x16e3ac, 0x34)
DC_LOC(382, 6)
static bool HasNonRandomHero(int gamePos)
{
    NewSMapHeader* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    return slotAtt->nonRandomHeroId != eHeroNone;
}

DC_ADDRESS(0x12feb0, 0x90)
MAC_ADDRESS(0x16e3e0, 0x40)
DC_LOC(390, 6)
static bool HasRandomHero(int gamePos)
{
    NewSMapHeader* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    return slotAtt->hasRandomHero || slotAtt->GenerateHero;
}

// Evidence: Mac retains the row serializers. Windows expands them in the message wrappers.
MAC_ADDRESS(0x16e420, 0x100)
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

MAC_ADDRESS(0x16e520, 0xfc)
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

// This animated dialog polls for a message from one player.
//
// Evidence: Its vtable overrides the deleting destructor and handle_message.
class CHostWaitDlg : public CAnimatedDlg {
public:

    DC_ADDRESS(0x14767c, 0x60)
    DC_LOC(429, 6)
    CHostWaitDlg()
    {
        m_pNetMsg = NULL;
        m_waitForDPID = 0;
    }

    // Pick a creature from the original eight towns. Skip both devils.
    //
    // Evidence: DC uses general text 534. Windows callers choose 731 or 534
    // before setting forWho and seeding the roll (0x588ea1, 0x588f67).
    // DC, Mac and Chinese 0x680440 all reroll the two devil creatures.
    void Wait(unsigned long forWho, const char* text)
    {
        m_waitForDPID = forWho;
        SRand(GameTime::Get());
        int creature = SRandom(0, kNumAlignedCreatureTypes - 1);
        while (creature == eCreatureArchDevil || creature == eCreatureDevil)
            creature = SRandom(0, kNumAlignedCreatureTypes - 1);
        Setup(text, medFont,
              akCreatureTypeTraits[creature].m_sprite_name, cs_walk);
        DoModal(false);
    }

    // Evidence: DC defines this override inside the class. Windows emits it between
    // the first vtable use in HandleNetMsg and the deleting destructor.
    VA(0x005891b0, 0x45)
    DC_ADDRESS(0x1477b0, 0x78)
    MAC_ADDRESS(0x186528, 0x88)
    OD_ADDRESS(0x6804f0, 0x61)
    DC_LOC(454, 12)
    virtual int handle_message(message& msg)  // slot 3
    {
        int ret = CAnimatedDlg::handle_message(msg);
        m_pNetMsg = GetRemoteData(true, NULL);
        if (m_pNetMsg && m_pNetMsg->m_dpidFrom == m_waitForDPID)
            return ExitDialog(msg);
        return ret;
    }

    CNetMsg* m_pNetMsg;         // +0x78
    unsigned long m_waitForDPID;  // +0x7c
};

// These lobby messages start with a 20-byte CNetMsg header. The launch
// notice consists of the header alone.
//
// Evidence: DC groups the messages together. Chinese SoD emits their small
// constructors with their callers.
class CLaunchingGameMsg : public CNetMsg {
public:

    DC_ADDRESS(0x14787c, 0x28)
    DC_LOC(473, 4)
    CLaunchingGameMsg()
        : CNetMsg(RS_LAUNCHING_GAME, sizeof(CLaunchingGameMsg))
    {
    }
};

// Start the header transfer with the map count and the load flag.
// The extended form also carries the sender's version in 20 bytes.
class CGameHeaderInfoInitMsg : public CNetMsg {
public:
    unsigned long m_numMaps;   // +0x14
    bool m_loadGameMode;   // +0x18

    DC_ADDRESS(0x1478a4, 0x40)
    DC_LOC(487, 5)
    CGameHeaderInfoInitMsg(unsigned long numMaps,
                           bool loadGameMode,
                           unsigned long msgSize)
        : CNetMsg(RS_GAME_HEADER_INFO_INIT, msgSize)
    {
        m_numMaps = numMaps;
        m_loadGameMode = loadGameMode;
    }
};

class CGameHeaderInfoInitMsgEx : public CGameHeaderInfoInitMsg {
public:
    char m_version[20];        // +0x1c

    DC_ADDRESS(0x1478e4, 0x5c)
    DC_LOC(505, 5)
    CGameHeaderInfoInitMsgEx(char* version, unsigned long numMaps,
                             bool loadGameMode)
        : CGameHeaderInfoInitMsg(numMaps, loadGameMode,
                                 sizeof(CGameHeaderInfoInitMsgEx))
    {
        memset(m_version, 0, sizeof(m_version));
        strncpy(m_version, version, sizeof(m_version) - 1);
    }
};

// A reply supplies one missing header, its list and the row in that list.
//
// Evidence: Windows adds the list selector and serializes the payload
// through the complex message vtable at 0x641b20.
class CGameHeaderInfoMsg : public t_complex_net_message {
public:
    bool m_randomMapList;                 // +0x18
    int m_nbr;                         // +0x1c
    GameSelectionHeadersStruct m_headerInfo;  // +0x20

    CGameHeaderInfoMsg() {}

    // Evidence: Chinese SoD emits this constructor after HandleRequests, followed
    // by the destructor and the header assignment operator (0x66b070).
    VA(0x00579060, 0x251)
    DC_ADDRESS(0x147940, 0x18c)
    OD_ADDRESS(0x66ae80, 0x87)
    DC_LOC(520, 5)
    CGameHeaderInfoMsg(
        bool randomMapList, int headerNbr, GameSelectionHeadersStruct* pHeader)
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
    DC_ADDRESS(0x147acc, 0x28)
    DC_LOC(532, 3)
    CGameHeaderInfoEndMsg()
        : CNetMsg(RS_GAME_HEADER_INFO_END, sizeof(CGameHeaderInfoEndMsg))
    {
    }
};

class CNewSetupInfoMsg : public CNetMsg {
public:
    SGameSetupOptions m_gameSetupOptions;  // +0x14
    bool m_randomMapSelected;  // +0x1e0, the window's +0x37f byte
    // SendSetupInfo copies all eight generator settings from the window.
    //
    // Evidence: A nested record here loses the expansion in
    // CNewPlayerUpdateProc::Finish.
    int m_mapSize;              // +0x1e4
    int m_mapLevels;            // +0x1e8
    int m_humanPlayerCount;     // +0x1ec
    int m_humanTeamCount;       // +0x1f0
    int m_computerPlayerCount;  // +0x1f4
    int m_computerTeamCount;    // +0x1f8
    int m_waterContent;         // +0x1fc
    int m_monsterStrength;      // +0x200

    DC_ADDRESS(0x147af4, 0xfc)
    DC_LOC(544, 4)
    CNewSetupInfoMsg(SGameSetupOptions* pGameSetupOptions)
        : CNetMsg(RS_NEW_SETUP_INFO, sizeof(CNewSetupInfoMsg))
    {
        m_gameSetupOptions = *pGameSetupOptions;
    }
};

class CScrollMsg : public CNetMsg {
public:
    int m_currentMap;    // +0x14
    int m_currentIndex;  // +0x18

    // SetCurrentMap broadcasts both row indices together.
    DC_ADDRESS(0x147bf0, 0x38)
    DC_LOC(557, 5)
    CScrollMsg(int map, int index)
        : CNetMsg(RS_SCROLL, sizeof(CScrollMsg))
    {
        m_currentMap = map;
        m_currentIndex = index;
    }
};

// Send the selected map header as a single complex message.
//
// Evidence: The read and write methods agree on the payload at +0x18.
class CNewMapHeaderInfoMsg : public t_complex_net_message {
public:
    NewSMapHeader m_mapHeader;  // +0x18

    // Evidence: Complete's receive arm constructs the complex-message base and header
    // before deserialization (HandleNetMsg +0x310, vtable 0x641d30).
    CNewMapHeaderInfoMsg() {}

    DC_ADDRESS(0x147c28, 0x50)
    DC_LOC(571, 4)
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
//
// Evidence: DC 0x147c78 records the mutable filename parameter. Windows
// adds the list selector at +0x14.
class CMapFileNameMsg : public CNetMsg {
public:
    bool m_randomMapList;         // +0x14
    int m_nbr;                 // +0x18
    char m_mapFileName[64];      // +0x1c
    TTownType m_townType[kNumPlayers];  // +0x5c
    FileTime m_fileTime;          // +0x7c

    DC_ADDRESS(0x147c78, 0x74)
    DC_LOC(587, 10)
    CMapFileNameMsg(bool randomMapList, int nbr, char* fileName,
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
    bool m_randomMapList;  // +0x14
    int m_nbr;          // +0x18

    // Evidence: Windows adds a list selector before the original row
    // number. The constructor writes the row number first.
    DC_ADDRESS(0x147cec, 0x30)
    DC_LOC(605, 4)
    CMapHeaderRequestMsg(bool randomMapList, int nbr)
        : CNetMsg(RS_MAP_HEADER_REQUEST, sizeof(CMapHeaderRequestMsg))
    {
        m_nbr = nbr;
        m_randomMapList = randomMapList;
    }
};

class CReqHeaderConfirmMsg : public CNetMsg {
public:

    DC_ADDRESS(0x147d1c, 0x28)
    DC_LOC(616, 3)
    CReqHeaderConfirmMsg()
        : CNetMsg(RS_REQ_HEADER_CONFIRM, sizeof(CReqHeaderConfirmMsg))
    {
    }
};

class CHeaderConfirmMsg : public CNetMsg {
public:

    DC_ADDRESS(0x147d44, 0x28)
    DC_LOC(626, 3)
    CHeaderConfirmMsg()
        : CNetMsg(RS_HEADER_CONFIRM, sizeof(CHeaderConfirmMsg))
    {
    }
};

// The host and the joining player use the same numbers for sort columns.
//
// Evidence: SortMaps dispatches these values through the table at 0x5852e0.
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
    int m_how;        // +0x14
    int m_direction;  // +0x18

    DC_ADDRESS(0x147d6c, 0x38)
    DC_LOC(638, 5)
    CSortMapsMsg(int how, int direction)
        : CNetMsg(RS_SORT_MAPS, sizeof(CSortMapsMsg))
    {
        m_how = how;
        m_direction = direction;
    }
};

class CSetFilterMsg : public CNetMsg {
public:
    int m_filterSize;  // +0x14

    DC_ADDRESS(0x147da4, 0x30)
    DC_LOC(651, 4)
    CSetFilterMsg(int size)
        : CNetMsg(RS_SET_FILTER, sizeof(CSetFilterMsg))
    {
        m_filterSize = size;
    }
};

class CRequestHeroFaceMsg : public CNetMsg {
public:
    int m_which;  // +0x14

    DC_ADDRESS(0x147dd4, 0x30)
    DC_LOC(663, 4)
    CRequestHeroFaceMsg(int which)
        : CNetMsg(RS_REQUEST_HERO_FACE, sizeof(CRequestHeroFaceMsg))
    {
        m_which = which;
    }
};

class CRequestHeroFaceReplyMsg : public CNetMsg {
public:
    int m_pos;   // +0x14
    int m_heroFace;  // +0x18

    VA(0x0058e6c0, 0x31)
    DC_ADDRESS(0x147e04, 0x38)
    OD_ADDRESS(0x67e6f0, 0x39)
    DC_LOC(676, 5)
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
    int m_gamePos;  // +0x14
    int m_agr;      // +0x18

    DC_ADDRESS(0x147e3c, 0x38)
    DC_LOC(690, 5)
    CSetAGRMsg(int gamePos, int agr)
        : CNetMsg(RS_SETAGR, sizeof(CSetAGRMsg))
    {
        m_gamePos = gamePos;
        m_agr = agr;
    }
};

class CNewHostMsg : public CNetMsg {
public:
    unsigned long m_dpidHost;  // +0x14

    DC_ADDRESS(0x147e74, 0x30)
    DC_LOC(703, 4)
    CNewHostMsg(unsigned long dpidNewHost)
        : CNetMsg(RS_NEW_HOST, sizeof(CNewHostMsg))
    {
        m_dpidHost = dpidNewHost;
    }
};

// Evidence: The receiver reads the human roster at +0x14 and the computer
// roster at +0x3f4.
class CUpdatePlayerPosMsg : public CNetMsg {
public:
    CNetPlayerHandlerPlayer m_netPlayer[kNumPlayers];   // +0x014
    CNetPlayerHandlerPlayer m_compPlayer[kNumPlayers];  // +0x3f4

    VA(0x00579870, 0xEA)
    DC_ADDRESS(0x147ea4, 0x84)
    OD_ADDRESS(0x681b10, 0x8a)
    DC_LOC(717, 5)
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
    int m_widgetId;  // +0x14

    DC_ADDRESS(0x147f28, 0x30)
    DC_LOC(730, 5)
    CClickMsg(int widgetId)
        : CNetMsg(RS_CLICK, sizeof(CClickMsg))
    {
        m_widgetId = widgetId;
    }
};

class CTownUpdateMsg : public CNetMsg {
public:
    int m_gamePos;  // +0x14
    TTownType m_town;  // +0x18

    DC_ADDRESS(0x147f58, 0x38)
    DC_LOC(744, 5)
    CTownUpdateMsg(int gamePos, TTownType town)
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
    CNetPlayerInfo m_playerInfo;  // +0x14
    char m_version[20];           // +0x34

    DC_ADDRESS(0x147f90, 0xa8)
    DC_LOC(758, 5)
    CNewPlayerMsg(CNetPlayerInfo* pPlayerInfo, char* version)
        : CNetMsg(RS_NEW_PLAYER, sizeof(CNewPlayerMsg))
    {
        m_playerInfo = *pPlayerInfo;
        strncpy(m_version, version, sizeof(m_version));
    }
};

// Announce how many generated maps the host will send. The ordinary
// header opener also carries the game mode and version.
//
// Evidence: The name is inferred from t_map_list_update and receive_map_list.
// With vector::size_type it fits the Chinese 0x66a9c0 jump interval
// between TDebugBreak and the next mapcell function.
class t_random_map_list_msg : public CNetMsg {
public:
    unsigned int m_numMaps;  // +0x14

    t_random_map_list_msg(unsigned int numMaps)
        : CNetMsg(RS_RANDOM_MAP_HEADER_INFO_INIT,
                  sizeof(t_random_map_list_msg))
    {
        m_numMaps = numMaps;
    }
};

// A host sends only the header when generation begins.
//
// Evidence: The inferred name fits the Chinese constructor at 0x683e50
// after OnBeginGame.
class t_generating_map_message : public CNetMsg {
public:
    t_generating_map_message()
        : CNetMsg(RS_RANDOM_MAP_GENERATING, sizeof(t_generating_map_message))
    {
    }
};

VA(0x00577880, 0xC2)
MAC_ADDRESS(0x16e61c, 0xa4)
bool CGameHeaderInfoMsg::read(TAbstractFile* infile)
{
    m_randomMapList = read_char(infile) != 0;
    m_nbr = read_long(infile);
    return m_headerInfo.read(infile);
}

VA(0x00577950, 0xBE)
MAC_ADDRESS(0x16e6c0, 0x88)
OD_ADDRESS(0x669de0, 0x4a)
bool CGameHeaderInfoMsg::write(TAbstractFile* outfile)
{
    write_char(outfile, m_randomMapList);
    write_long(outfile, m_nbr);
    return m_headerInfo.write(outfile);
}

VA(0x00577A10, 0x1A)
MAC_ADDRESS(0x16e748, 0x38)
OD_ADDRESS(0x669e40, 0x2b)
bool CNewMapHeaderInfoMsg::read(TAbstractFile* infile)
{
    return !m_mapHeader.Load(infile, game::SavedGameVersion);
}

VA(0x00577A30, 0x18)
MAC_ADDRESS(0x16e780, 0x34)
OD_ADDRESS(0x669e80, 0x29)
bool CNewMapHeaderInfoMsg::write(TAbstractFile* outfile)
{
    return !m_mapHeader.Save(outfile);
}

// The selection and scenario panels cache these fixed prefixes of the
// victory, loss and duration text resources.
//
// Evidence: DC exports all three pairs.
DATA(0x0069fc28) TTextResource* VCDescriptions;
DATA(0x0069fb70) const char* VictoryText[14];
DATA(0x0069fbf4) TTextResource* LCDescriptions;
DATA(0x0069fc18) const char* LossText[4];
// CScenarioInfoDlg also reads TurnDurations.
DATA(0x0069fb14) const TTextResource* TurnDurationText;
DATA(0x0069fb44) const char* TurnDurations[11];
// Button and flag filenames use these eight letters without a terminator.
//
// Evidence: The scenario panel reads a separate string at 0x6831a8.
DATA(0x00641ae0) static const char g_playerColorLetters[kNumPlayers] = {
    'r', 'b', 'y', 'g', 'o', 'p', 't', 's'
};
// The last slider setting, zero minutes, means unlimited time.
DATA(0x00641ae8) static const unsigned long g_turnDurationMinutes[11] = {
    1, 2, 4, 6, 8, 10, 15, 20, 25, 30, 0
};

// Callbacks and network handlers need the current window while it is open.
//
// Evidence: All observed references are local to this file. The name
// and internal linkage are inferred and consistent with the data order.
DATA(0x0069fbe8) static TSingleSelectionWindow* g_scenarioSelectionWindow;

// A campaign selection forces unlimited turn duration after transfer.
DATA(0x0069fd90) bool campaignMode;

class CBadVersionMsg : public CNetMsg {
public:
    char m_version[20];   // +0x14
    // Evidence: The 0x50-byte copy and 0x78-byte message size agree on this bound.
    char m_errText[80];  // +0x28, format string for the local and remote versions

    DC_ADDRESS(0x148038, 0x54)
    DC_LOC(773, 6)
    CBadVersionMsg(const char* version, const char* errText)
        : CNetMsg(RS_BAD_VERSION, sizeof(CBadVersionMsg))
    {
        strncpy(m_version, version, sizeof(m_version));
        strncpy(m_errText, errText, sizeof(m_errText));
    }
};

VA(0x00577a50, 0x30)
DC_ADDRESS(0x12ff40, 0x62)
MAC_ADDRESS(0x16e7b4, 0x94)
OD_ADDRESS(0x669ec0, 0x64)
DC_LOC(821, 13)
bool InitializeVCDescriptions()
{
    VCDescriptions = ResourceManager::GetText(
        DATA_COMPGEN(0x006834ac, victoryConditionTextName, "vcdesc.txt"));
    if (!VCDescriptions)
        return false;
    for (int x = 0; x < 14; x++)
        VictoryText[x] = VCDescriptions->GetText(x);
    return true;
}

VA(0x00577a80, 0x30)
DC_ADDRESS(0x12ffa4, 0x62)
MAC_ADDRESS(0x16e848, 0x94)
OD_ADDRESS(0x669f40, 0x64)
DC_LOC(841, 13)
bool InitializeLCDescriptions()
{
    LCDescriptions = ResourceManager::GetText(
        DATA_COMPGEN(0x006834b8, lossConditionTextName, "lcdesc.txt"));
    if (!LCDescriptions)
        return false;
    for (int x = 0; x < 4; x++)
        LossText[x] = LCDescriptions->GetText(x);
    return true;
}

VA(0x00577ab0, 0x30)
DC_ADDRESS(0x130008, 0x62)
MAC_ADDRESS(0x16e8dc, 0x94)
OD_ADDRESS(0x669fc0, 0x64)
DC_LOC(867, 13)
bool InitializeTurnDurationText()
{
    TurnDurationText = ResourceManager::GetText(
        DATA_COMPGEN(0x006834c4, turnDurationTextName, "turndur.txt"));
    if (!TurnDurationText)
        return false;
    for (int x = 0; x < 11; x++)
        TurnDurations[x] = TurnDurationText->GetText(x);
    return true;
}

// In the save and load dialogs, compare filenames instead of map titles.
// The version column uses the same comparison to break ties.
//
// Evidence: Each class fits eight Chinese SoD algorithm jumps in the same private
// namespace. The constructors at 0x67b5a0..0x67b6a0 take bool arguments.
// The six non-const call operators at 0x689e10, 0x68a290, 0x68a610,
// 0x68a980, 0x68acd0 and 0x68b030 each take two const references.
// Complete expands the size comparison at every call.
namespace {

class f_victory_compare {
    bool m_direction;  // +0

public:
    f_victory_compare(bool dir) { m_direction = dir; }

    VA(0x00591cb0, 0x33)
    OD_ADDRESS(0x68acd0, 0x4e)
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b)
    {
        int typeA = a.m_header.m_victoryCondition.Type;
        int typeB = b.m_header.m_victoryCondition.Type;

        if (m_direction)
            return typeB < typeA;
        return typeA < typeB;
    }
};

class f_loss_compare {
    bool m_direction;  // +0

public:
    f_loss_compare(bool dir) { m_direction = dir; }

    VA(0x00592030, 0x33)
    OD_ADDRESS(0x68b030, 0x4e)
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b)
    {
        int typeA = a.m_header.m_lossCondition.Type;
        int typeB = b.m_header.m_lossCondition.Type;

        if (m_direction)
            return typeB < typeA;
        return typeA < typeB;
    }
};

class f_size_compare {
    bool m_direction;  // +0

public:
    f_size_compare(bool dir) { m_direction = dir; }

    // Evidence: Windows expands every size comparison, loading both operands before
    // choosing direction (0x592f3b).
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b)
    {
        int sizeA = a.m_header.Size;
        int sizeB = b.m_header.Size;
        if (m_direction)
            return sizeB < sizeA;
        return sizeA < sizeB;
    }
};

class f_number_compare {
    bool m_direction;  // +0

public:
    f_number_compare(bool dir) { m_direction = dir; }

    VA(0x00590e00, 0x4F)
    OD_ADDRESS(0x68a290, 0x68)
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b)
    {
        int rankA = a.m_header.numPlayers * 10 + a.m_header.maxNumHumanPlayers;
        int rankB = b.m_header.numPlayers * 10 + b.m_header.maxNumHumanPlayers;

        if (m_direction)
            return rankB < rankA;
        return rankA < rankB;
    }
};

// Prefix autosave filenames with a space so they sort first in ascending order.
//
// Evidence: Complete 0x5903b0 uses a separate 256-byte buffer for each name.
class f_alpha_compare {
protected:
    bool m_direction;  // +0
    bool m_byFileName;  // +1

public:
    f_alpha_compare(bool dir, bool byFileName)
    {
        m_direction = dir;
        m_byFileName = byFileName;
    }

    VA(0x005903b0, 0x13D)
    OD_ADDRESS(0x689e10, 0x134)
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b)
    {
        const char* sa = a.m_title;
        const char* sb = b.m_title;
        char nameA[256] = " ";
        char nameB[256] = " ";

        if (m_byFileName) {
            sa = a.m_setup.cFilename;
            sb = b.m_setup.cFilename;
            if (strnicmp(sa, DATA_COMPGEN(0x00683968, autosavePrefix,
                                           "AUTOSAVE."), 9) == 0) {
                strcat(nameA, sa);
                sa = nameA;
            }
            if (strnicmp(sb, DATA_COMPGEN(0x00683968, autosavePrefix,
                                           "AUTOSAVE."), 9) == 0) {
                strcat(nameB, sb);
                sb = nameB;
            }
        }

        if (m_direction)
            return stricmp(sb, sa) < 0;
        return stricmp(sa, sb) < 0;
    }
};

// Evidence: For equal versions, _Median, _Unguarded_partition and
// _Unguarded_insert call the name comparison with the address of the
// version predicate itself. This identifies f_alpha_compare as its base.
class f_version_compare : public f_alpha_compare {
public:
    f_version_compare(bool dir, bool byFileName)
        : f_alpha_compare(dir, byFileName)
    {
    }

    VA(0x00591190, 0x180)
    OD_ADDRESS(0x68a610, 0x62)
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

// Evidence: DC and Mac place all three callbacks before CNetPlayerHandler. VC6
// emits them when the selection window constructor takes their addresses.
VA(0x0057C7D0, 0x1B)
DC_ADDRESS(0x13035c, 0x1e)
MAC_ADDRESS(0x16ec50, 0x28)
OD_ADDRESS(0x6704a0, 0x1f)
DC_LOC(985, 3)
static void SliderChatWindow(int state, heroWindow* parent_window)
{
    g_scenarioSelectionWindow->OnChatWindowSlider(state);
}

VA(0x0057C7F0, 0x194)
DC_ADDRESS(0x13037c, 0x60)
MAC_ADDRESS(0x16ec78, 0x28)
OD_ADDRESS(0x6704d0, 0x1f)
DC_LOC(989, 3)
static void SliderDuration(int state, heroWindow* parent_window)
{
    g_scenarioSelectionWindow->OnDurationSlider(state);
}

VA(0x0057C990, 0x1C)
DC_ADDRESS(0x1303dc, 0x1e)
MAC_ADDRESS(0x16eca0, 0x28)
OD_ADDRESS(0x670500, 0x1f)
DC_LOC(994, 3)
static void SliderFileMenu(int state, heroWindow* parent_window)
{
    g_scenarioSelectionWindow->OnFileMenuSlider(state);
}

// Changing seats leaves the roster order alone. SetNextPlayer always
// resumes at the following roster index.
DC_ADDRESS(0x1303fc, 0xac)
MAC_ADDRESS(0x16ecc8, 0xd4)
DC_LOC(1005, 13)
CNetPlayerHandler::CNetPlayerHandler()
{
    m_playersCount = 0;
    m_playerPos = NO_PLAYER_SEAT;
    m_unused = -1;
    m_assignedPos = NO_PLAYER_SEAT;
    for (int i = 0; i < kNumPlayers; ++i) {
        m_humanPlayers[i].m_netPos = i;
        strcpy(m_computerPlayers[i].sName, (*GameText)[GENERAL_TEXT_DEFAULT_PLAYER_NAME]);
    }
}

VA(0x00577ae0, 0xd0)
DC_ADDRESS(0x1304a8, 0x15c)
MAC_ADDRESS(0x16ee14, 0x120)
DC_LOC(1020, 56)
bool CNetPlayerHandler::SetNextPlayer(int pos)
{
    CNetPlayerHandlerPlayer* pPlayer = GetPlayerInPos(pos);

    int start = GetUnassignedPlayerPos();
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

    for (int i = start; i < kNumPlayers; ++i) {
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

VA(0x00577bb0, 0x2f)
DC_ADDRESS(0x130604, 0x4e)
MAC_ADDRESS(0x16ef34, 0x38)
OD_ADDRESS(0x66a3b0, 0x50)
DC_LOC(1078, 9)
CNetPlayerHandlerPlayer* CNetPlayerHandler::GetPlayerInPos(int pos)
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (m_humanPlayers[i].m_playerPos == pos)
            return &m_humanPlayers[i];
    return NULL;
}

DC_ADDRESS(0x130654, 0x1a)
MAC_ADDRESS(0x16ef6c, 0x14)
DC_LOC(1089, 3)
CNetPlayerHandlerPlayer* CNetPlayerHandler::GetCompPlayerInPos(int pos)
{
    return &m_computerPlayers[pos];
}

VA(0x00577be0, 0xaf)
DC_ADDRESS(0x130670, 0xc8)
MAC_ADDRESS(0x16ef80, 0xd4)
OD_ADDRESS(0x66a450, 0xc6)
DC_LOC(1095, 27)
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
            m_humanPlayers[i].m_installLevel = pNetPlayer->m_installLevel;
            return true;
        }
    }
    return false;
}

VA(0x00577c90, 0x4d)
DC_ADDRESS(0x130738, 0x40)
MAC_ADDRESS(0x16f054, 0x60)
DC_LOC(1125, 10)
bool CNetPlayerHandler::DeletePlayer(unsigned long dpid)
{
    int netPos = GetNetPos(dpid);
    if (netPos == NO_NET_PLAYER)
        return false;

    m_humanPlayers[netPos].Clear();
    return true;
}

DC_ADDRESS(0x130778, 0x3c)
MAC_ADDRESS(0x16f0b4, 0x48)
DC_LOC(1138, 8)
int CNetPlayerHandler::GetGamePos(unsigned long dpid)
{
    int netPos = GetNetPos(dpid);
    if (netPos == NO_NET_PLAYER)
        return NO_PLAYER_SEAT;
    return m_humanPlayers[netPos].m_playerPos;
}

DC_ADDRESS(0x1307b4, 0x26)
MAC_ADDRESS(0x16f0fc, 0x34)
DC_LOC(1148, 6)
bool CNetPlayerHandler::PlayerExists(unsigned long dpid)
{
    if (GetNetPos(dpid) != NO_NET_PLAYER)
        return true;
    return false;
}

VA(0x00577ce0, 0x2e)
DC_ADDRESS(0x1307dc, 0x4c)
MAC_ADDRESS(0x16f130, 0x38)
OD_ADDRESS(0x66a680, 0x4f)
DC_LOC(1156, 9)
CNetPlayerHandlerPlayer* CNetPlayerHandler::GetPlayer(unsigned long dpid)
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (m_humanPlayers[i].dpid == dpid)
            return &m_humanPlayers[i];
    return NULL;
}

VA(0x00577d10, 0x5a)
DC_ADDRESS(0x130828, 0x70)
MAC_ADDRESS(0x16f168, 0xa4)
OD_ADDRESS(0x66a6f0, 0x6f)
DC_LOC(1167, 24)
bool CNetPlayerHandler::IsFaceTaken(int face, int exclude)
{
    CNetPlayerHandlerPlayer* pPlayer;
    for (int i = 0; i < kNumPlayers; ++i) {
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

DC_ADDRESS(0x130898, 0x40)
MAC_ADDRESS(0x16f20c, 0x34)
DC_LOC(1193, 9)
int CNetPlayerHandler::GetNetPos(unsigned long dpid)
{
    for (int i = 0; i < kNumPlayers; ++i)
        if (m_humanPlayers[i].dpid == dpid)
            return i;
    return NO_NET_PLAYER;
}

DC_ADDRESS(0x1308d8, 0x2c)
DC_LOC(1204, 8)
bool CNetPlayerHandler::SetComputer(int pos)
{
    CNetPlayerHandlerPlayer* pPlayer = GetPlayerInPos(pos);
    if (pPlayer)
        pPlayer->m_playerPos = NO_PLAYER_SEAT;
    return true;
}

DC_ADDRESS(0x130904, 0x64)
MAC_ADDRESS(0x16f240, 0x58)
DC_LOC(1214, 9)
int CNetPlayerHandler::GetUnassignedPlayerPos()
{
    for (int i = 0; i < kNumPlayers; ++i) {
        if (m_humanPlayers[i].IsHuman()
                && m_humanPlayers[i].m_playerPos == NO_PLAYER_SEAT)
            return i;
    }
    return NO_NET_PLAYER;
}

DC_ADDRESS(0x130968, 0x88)
MAC_ADDRESS(0x16f298, 0x68)
DC_LOC(1225, 19)
int CNetPlayerHandler::GetPlayerCount(bool assignedOnly)
{
    int count = 0;
    for (int i = 0; i < kNumPlayers; ++i) {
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
    unsigned long m_dpid;           // +0x04
    int m_nextHeader;               // +0x08, next row to send
    // Each pending request identifies both a list and a row.
    //
    // Evidence: DC queues integers. Windows stores each request by value
    // and releases the vector storage at 0x583ef0.
    std::vector<t_map_header_request> m_requests;
    unsigned long m_lastSendTime;  // +0x1c, batches at least 75 ms apart
    bool m_finished;  // +0x20, the manager deletes finished transfers in Tick

    DC_ADDRESS(0x14808c, 0x40)
    DC_LOC(1262, 8)
    CNewPlayerUpdateProc(unsigned long dpid)
    {
        m_dpid = dpid;
        m_nextHeader = 0;
        m_finished = false;
        m_lastSendTime = 0;
    }

    virtual void Go();       // slot 0, 0x5789f0
    virtual void Tick();     // slot 1, 0x578a90

    DC_ADDRESS(0x148338, 0x10)
    DC_LOC(1341, 3)
    bool IsFinished() { return m_finished; }

    void HeaderRequested(bool randomMapList, int headerNbr)
    {
        t_map_header_request req;
        req.m_randomMapList = randomMapList;
        req.m_number = headerNbr;
        m_requests.push_back(req);
    }

    DC_ADDRESS(0x148384, 0x24)
    DC_LOC(1355, 9)
    void HeaderConfirmed()
    {
        m_finished = true;
        Finish();
    }

protected:
    // No argument supplies the %d. The release logger ignores the format string.
    //
    // Evidence: Chinese 0x66ac50 passes only the format string.
    DC_ADDRESS(0x1483a8, 0x50)
    DC_LOC(1369, 4)
    void RequestConfirmation()
    {
        logFile.Log(DATA_COMPGEN(0x006834d0, requestingConfirmLog,
                        "Requesting confirmation: %d"));
        TransmitRemoteDataDPID(&CReqHeaderConfirmMsg(), m_dpid, false, true);
    }

    VA(0x00578010, 0x272)
    DC_ADDRESS(0x1483f8, 0xd0)
    OD_ADDRESS(0x66ace0, 0x146)
    DC_LOC(1375, 16)
    void HandleRequests()
    {
        int count = m_requests.size();
        GameSelectionHeadersStruct* row;
        if (count == 0)
            return;
        for (int i = 0; i < count; ++i) {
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

    virtual void Finish();   // slot 2, 0x5795a0
};

// The generated map list has its own count message and transfer sequence.
class t_map_list_update : public CNewPlayerUpdateProc {
public:
    VA(0x00589240, 0x2F)
    t_map_list_update(unsigned long dpid)
        : CNewPlayerUpdateProc(dpid)
    {
    }

    virtual void Go();       // slot 0, 0x577d70
    virtual void Tick();     // slot 1, 0x577de0
    virtual void Finish();   // slot 2, 0x578930
};

VA(0x00577d70, 0x6C)
MAC_ADDRESS(0x16f300, 0x68)
OD_ADDRESS(0x66a960, 0x44)
void t_map_list_update::Go()
{
    t_random_map_list_msg msg(
        g_scenarioSelectionWindow->m_randomMapHeaders.size());
    TransmitRemoteDataDPID(&msg, m_dpid, false, true);
}

// Send at most five filenames per interval and service any missing rows.
VA(0x00577DE0, 0x228)
MAC_ADDRESS(0x16f368, 0x49c)
OD_ADDRESS(0x66aa00, 0x14f)
void t_map_list_update::Tick()
{
    if (GameTime::ElapsedSince(m_lastSendTime) < 75)
        return;

    if (m_nextHeader < g_scenarioSelectionWindow->m_randomMapHeaders.size()) {
        for (int k = 0; k < 5; ++k) {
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

VA_COMPGEN(0x00578290, 0x1AB, IMPLICIT_DTOR, GameSelectionHeadersStruct)

VA_COMPGEN(0x00578440, 0x312, IMPLICIT_COPY_ASSIGN, GameSelectionHeadersStruct)
MAC_COMPGEN_ADDRESS(0x16f8b8, 0x2c0, IMPLICIT_COPY_ASSIGN, GameSelectionHeadersStruct)

VA_COMPGEN(0x00578760, 0x1CE, IMPLICIT_DTOR, CGameHeaderInfoMsg)

VA(0x00578930, 0xB2)
MAC_ADDRESS(0x16fe24, 0xf0)
OD_ADDRESS(0x66b400, 0x99)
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

VA(0x005789F0, 0x9E)
DC_ADDRESS(0x1480cc, 0x64)
MAC_ADDRESS(0x16ff14, 0xac)
OD_ADDRESS(0x66b580, 0x5a)
DC_LOC(1272, 8)
void CNewPlayerUpdateProc::Go()
{
    CGameHeaderInfoInitMsgEx initMsg(
        g_scenarioSelectionWindow->gameVersion,
        g_scenarioSelectionWindow->m_fileHeaders.size(),
        g_scenarioSelectionWindow->loadGameMode);
    TransmitRemoteDataDPID(&initMsg, m_dpid, false, true);
}

// Send up to five rows per batch. For a saved game send the full header.
// For a new game send filenames and supply missing headers on request.
//
// Evidence: DC keeps separate message variables in the two branches.
VA(0x00578A90, 0x370)
DC_ADDRESS(0x148130, 0x208)
MAC_ADDRESS(0x16ffc0, 0x68c)
OD_ADDRESS(0x66b6b0, 0x1e7)
DC_LOC(1282, 57)
void CNewPlayerUpdateProc::Tick()
{
    if (GameTime::ElapsedSince(m_lastSendTime) < 75)
        return;

    if (m_nextHeader < g_scenarioSelectionWindow->m_fileHeaders.size()) {
        for (int i = 0; i < 5; ++i) {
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

VA_COMPGEN(0x005792C0, 0x2D1, IMPLICIT_COPY_ASSIGN, t_save_game_header)
MAC_COMPGEN_ADDRESS(0x17064c, 0x2c8, IMPLICIT_COPY_ASSIGN, t_save_game_header)

// After the file list, synchronize the current panel, difficulty, seats
// and portraits. SendSetupInfo copies all eight generator settings.
VA(0x005795A0, 0x2CA)
DC_ADDRESS(0x1484c8, 0x1b0)
MAC_ADDRESS(0x170950, 0x240)
OD_ADDRESS(0x66b910, 0x1b4)
DC_LOC(1393, 34)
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

// Evidence: Chinese SoD emits the constructor at its first use in the window
// (0x670530) and the destructor with the window destructor (0x6796d0).
class CNewPlayerUpdateMan {
public:
    // Evidence: DC deletes each occupied slot through a CNewPlayerUpdateProc pointer.
    CNewPlayerUpdateProc* m_procs[kNumPlayers];

    VA(0x0057C9B0, 0x12)
    DC_ADDRESS(0x148678, 0x30)
    OD_ADDRESS(0x670530, 0x3d)
    DC_LOC(1435, 6)
    CNewPlayerUpdateMan()
    {
        for (int i = 0; i < kNumPlayers; ++i)
            m_procs[i] = NULL;
    }

    DC_ADDRESS(0x1486a8, 0x64)
    DC_LOC(1443, 7)
    ~CNewPlayerUpdateMan()
    {
        for (int i = 0; i < kNumPlayers; ++i) {
            if (m_procs[i])
                delete m_procs[i];
        }
    }

    VA(0x0058A280, 0x7B)
    DC_ADDRESS(0x14870c, 0x84)
    DC_LOC(1452, 12)
    void NewPlayer(unsigned long dpid)
    {
        int index = GetFirstAvailable();
        if (index == -1)
            return;
        m_procs[index] = new CNewPlayerUpdateProc(dpid);
        m_procs[index]->Go();
    }

    // A generated map list occupies one of the ordinary transfer slots.
    //
    // Evidence: The method name fits the Chinese 0x6805f0 jump interval.
    void send_map_list(unsigned long dpid)
    {
        int index = GetFirstAvailable();
        if (index == -1)
            return;
        m_procs[index] = new t_map_list_update(dpid);
        m_procs[index]->Go();
    }

    DC_ADDRESS(0x148790, 0xa8)
    DC_LOC(1466, 16)
    void Tick()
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

    VA(0x00589270, 0x3E)
    DC_ADDRESS(0x148838, 0x34)
    OD_ADDRESS(0x680ac0, 0x32)
    DC_LOC(1484, 6)
    void HeaderConfirmed(unsigned long dpid)
    {
        CNewPlayerUpdateProc* pProc = GetProc(dpid);
        if (pProc)
            pProc->HeaderConfirmed();
    }

    VA(0x005892b0, 0x1C1)
    DC_ADDRESS(0x14886c, 0x38)
    OD_ADDRESS(0x680960, 0x3a)
    DC_LOC(1492, 6)
    void HeaderRequested(unsigned long dpid, bool randomMapList, int number)
    {
        CNewPlayerUpdateProc* pProc = GetProc(dpid);
        if (pProc)
            pProc->HeaderRequested(randomMapList, number);
    }

    VA(0x00589480, 0x44)
    DC_ADDRESS(0x1488a4, 0x84)
    OD_ADDRESS(0x6818d0, 0x87)
    DC_LOC(1500, 10)
    void PlayerDropped(unsigned long dpid)
    {
        for (int i = 0; i < kNumPlayers; ++i) {
            if (m_procs[i] && m_procs[i]->m_dpid == dpid) {
                delete m_procs[i];
                m_procs[i] = NULL;
            }
        }
    }

    DC_ADDRESS(0x148928, 0x38)
    DC_LOC(1517, 11)
    bool IsSendingHeaders()
    {
        for (int i = 0; i < kNumPlayers; ++i)
            if (m_procs[i])
                return true;
        return false;
    }

protected:
    DC_ADDRESS(0x148960, 0x38)
    DC_LOC(1533, 9)
    int GetFirstAvailable()
    {
        for (int i = 0; i < kNumPlayers; ++i)
            if (m_procs[i] == NULL)
                return i;
        return -1;
    }

    DC_ADDRESS(0x148998, 0x56)
    MAC_ADDRESS(0x1809b0, 0x40)
    DC_LOC(1544, 10)
    CNewPlayerUpdateProc* GetProc(unsigned long dpid)
    {
        for (int i = 0; i < kNumPlayers; ++i)
            if (m_procs[i] && m_procs[i]->m_dpid == dpid)
                return m_procs[i];
        return NULL;
    }
};

// Only the chat slider overrides SetResolution and SetState. Both methods
// work directly on the inherited state and knob fields.
class CChatSlider : public slider {
public:

    DC_ADDRESS(0x148a48, 0x90)
    DC_LOC(1569, 4)
    CChatSlider(int x, int y, int w, int h, int id, int num,
                TSliderFunction func, EGraphics graf, int page)
        : slider(x, y, w, h, id, num, func, graf, page, false)
    {
    }

    VA(0x0057c9d0, 0x2A)
    DC_ADDRESS(0x148ad8, 0x44)
    MAC_ADDRESS(0x1866fc, 0x38)
    OD_ADDRESS(0x6705f0, 0x56)
    DC_LOC(1575, 12)
    virtual void SetResolution(int num)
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

    VA(0x0057ca00, 0x43)
    DC_ADDRESS(0x148b1c, 0x7c)
    MAC_ADDRESS(0x186734, 0x60)
    OD_ADDRESS(0x670660, 0x87)
    DC_LOC(1589, 12)
    virtual void SetState(int state)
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
        bool m_saved;  // +0x38

        DC_ADDRESS(0x148bec, 0x64)
        DC_LOC(1618, 5)
        CChatSave(int w, int h) : Bitmap16Bit(w, h)
        {
            m_saved = false;
        }

        DC_ADDRESS(0x148c50, 0x3c)
        DC_LOC(1625, 4)
        void Save(int x, int y)
        {
            m_saved = true;
            Grab(gpWindowManager->screenBitmap, x, y);
        }

        DC_ADDRESS(0x148c8c, 0x12)
        DC_LOC(1631, 3)
        bool IsSaved() { return m_saved; }
    };

    DC_ADDRESS(0x148ca0, 0xd8)
    DC_LOC(1664, 4)
    CChatWidget(int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight, const char* textString,
                const char* textFontName, font::TColor color, int textWidgetId,
                unsigned justify, int back_color, int textWidgetStyle)
        : textWidget(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight, textString, textFontName, color, textWidgetId,
                     justify, back_color, textWidgetStyle)
    {
        m_save = new CChatSave(textWidgetWidth, textWidgetHeight);
    }

    VA(0x0057cba0, 0x56)
    DC_ADDRESS(0x148d78, 0x7c)
    MAC_ADDRESS(0x1867f4, 0x80)
    OD_ADDRESS(0x670b70, 0x7e)
    DC_LOC(1670, 3)
    virtual ~CChatWidget()
    {
        delete m_save;
    }

    VA(0x0057ca90, 0xA9)
    DC_ADDRESS(0x148df4, 0x54)
    MAC_ADDRESS(0x186874, 0xfc)
    OD_ADDRESS(0x670910, 0x41)
    DC_LOC(1675, 8)
    virtual void Draw() const
    {
        if (!m_save->IsSaved())
            SaveBackground();
        else
            RestoreBackground();
        textWidget::Draw();
    }

    DC_ADDRESS(0x148e48, 0x50)
    DC_LOC(1685, 6)
    void SaveBackground() const
    {
        if (!m_save)
            return;
        m_save->Save(parentWindow->x + x,
                     parentWindow->y + y);
    }

    DC_ADDRESS(0x148e98, 0x74)
    DC_LOC(1693, 4)
    void RestoreBackground() const
    {
        m_save->Draw(0, 0, width, height,
                     gpWindowManager->screenBitmap,
                     parentWindow->x + x,
                     parentWindow->y + y, false);
    }

    CChatSave* m_save;  // +0x50
};

// The lobby chat editor filters keys without adding any data members.
class CSingleSelectionChatEdit : public CChatEdit {
public:

    DC_ADDRESS(0x148f98, 0xbc)
    DC_LOC(1741, 3)
    CSingleSelectionChatEdit(
        int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight,
        int textStringSize, char* textString, char* textFontName,
        int colorIndex, font::EJustify justification, char* backgroundIconName,
        int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType, int textInsetX,
        int textInsetY)
        : CChatEdit(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                    textStringSize, textString, textFontName, colorIndex, justification,
                    backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle,
                    iReadType, textInsetX, textInsetY)
    {
    }

    VA(0x0057CC00, 0xF5)
    DC_ADDRESS(0x149054, 0x2c)
    MAC_ADDRESS(0x186624, 0x2c)
    OD_ADDRESS(0x670cd0, 0x26)
    DC_LOC(1746, 4)
    virtual void SendChat(const char* sChat, int toWho)
    {
        g_scenarioSelectionWindow->SendChat(NET_BROADCAST_DPID, sChat);
    }

    VA(0x0057CD00, 0x85)
    DC_ADDRESS(0x149080, 0x50)
    MAC_ADDRESS(0x186650, 0x4c)
    OD_ADDRESS(0x670d00, 0x9e)
    DC_LOC(1752, 13)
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

    // Evidence: DC uses EJustify here. The base takes unsigned justification.
    DC_ADDRESS(0x149124, 0xbc)
    DC_LOC(1805, 3)
    CEnterNameEdit(
        int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight,
        int textStringSize, char* textString, char* textFontName,
        int colorIndex, font::EJustify justification, char* backgroundIconName,
        int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType, int textInsetX,
        int textInsetY)
        : textEntryWidget(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                          textStringSize, textString, textFontName, colorIndex, justification,
                          backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle,
                          iReadType, textInsetX, textInsetY)
    {
    }

    VA(0x0057cdc0, 0x11D)
    DC_ADDRESS(0x1491e0, 0x58)
    MAC_ADDRESS(0x1869d0, 0x88)
    OD_ADDRESS(0x670ee0, 0x3f)
    DC_LOC(1810, 8)
    virtual int OnKeyPress(message& msg)
    {
        if (GetCharPressed(msg) == KEYCODE_ENTER)
            return OnEnter();
        return textEntryWidget::OnKeyPress(msg);
    }

    // The edit ID identifies the seat to update after hiding the field.
    DC_ADDRESS(0x149238, 0x58)
    DC_LOC(1820, 8)
    int OnEnter()
    {
        int pos = id - TSingleSelectionWindow::PLAYER_NAME_EDIT_1;
        hide();
        g_scenarioSelectionWindow->OnNameChange(pos, GetText());
        return 1;
    }

    // Evidence: DC reads struct.h, TextWdgt.h, game.h and remote.h before the
    // window header. Including the window first swaps two reloads.
    VA(0x0057cee0, 0xFD)
    DC_ADDRESS(0x149290, 0x28)
    MAC_ADDRESS(0x186a58, 0x64)
    DC_LOC(1830, 5)
    virtual void OnKillFocus()
    {
        OnEnter();
        textEntryWidget::OnKillFocus();
    }
};

// Filter save filenames and clear the highlighted save when the name changes.
class CSaveGameEdit : public textEntryWidget {
public:

    DC_ADDRESS(0x14930c, 0xbc)
    DC_LOC(1887, 3)
    CSaveGameEdit(
        int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight,
        int textStringSize, char* textString, char* textFontName,
        int colorIndex, font::EJustify justification, char* backgroundIconName,
        int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType, int textInsetX,
        int textInsetY)
        : textEntryWidget(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                          textStringSize, textString, textFontName, colorIndex, justification,
                          backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle,
                          iReadType, textInsetX, textInsetY)
    {
    }

    // A shifted period falls through to the keys rejected unconditionally.
    //
    // Evidence: DC and Chinese 0x6710d0 retain both returns.
    VA(0x0057cfe0, 0xCF)
    DC_ADDRESS(0x1493c8, 0x14c)
    MAC_ADDRESS(0x186b1c, 0xec)
    OD_ADDRESS(0x6710d0, 0x112)
    DC_LOC(1892, 37)
    virtual bool IgnoreKey(message& msg)
    {
        switch (msg.codeX) {
        case KEYCODE_DELETE:
            if (HIWORD(GetKeyState(VK_CONTROL)))
                return true;
            break;
        case KEYCODE_PERIOD:
            if (!HIWORD(GetKeyState(VK_SHIFT)))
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
            if (HIWORD(GetKeyState(VK_SHIFT)))
                return true;
        }
        return false;
    }

    VA(0x0057d0b0, 0x50)
    DC_ADDRESS(0x149514, 0x7c)
    MAC_ADDRESS(0x186c08, 0x68)
    OD_ADDRESS(0x671230, 0x5f)
    DC_LOC(1931, 11)
    virtual int OnKeyPress(message& msg)
    {
        int ret = textEntryWidget::OnKeyPress(msg);
        if (stricmp(GetText(), lastSaveName) != 0
                && g_scenarioSelectionWindow->currentMap != -1)
            g_scenarioSelectionWindow->SetCurrentMap(-1, true);
        return ret;
    }
};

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
//
// Evidence: DC gives allies, enemies and the flag icons the base widget type and
// scopes the two labels together. The 100-byte tempName serves the
// handicap buttons, panels and flags. Windows indexes g_playerColorLetters
// for these filenames. Its row coordinates differ from the DC layout.
//
// FLAGGED FOR CLEANUP (accepted for 100%): The twenty direct GetText
// calls stand in for subscripts seen in Chinese SoD at 0x66bb80. VC6
// expands both forms. Subscripts reverse the address terms of the hero
// portrait load at +0x2ade, changing only +0x2ae0 from 3a to 17. A separate
// index also changes the player loop. See docs/vc6/regalloc.md.
VA(0x00579960, 0x2d63)
DC_ADDRESS(0x1309f0, 0x4d6c)
MAC_ADDRESS(0x170b90, 0x4a20)
DC_LOC(1953, 680)
TSingleSelectionWindow::TSingleSelectionWindow(int gameMode)
    : CAdvPopup(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
{
    int i;
    StartMouseThread();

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
        DATA_COMPGEN(0x00683688, selectionWindowIsHostLog,
                     "TSingleSelectionWindow::IsHost()=%d"),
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
        0, 0, 800, 600, BACKGROUND_ID, gText, widget::BITMAP_BORDER);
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

    tempBack = new bitmapBorder(3, 6, 575, 585, SCENARIO_BACKGROUND_ID,
                               "SCSelBck.pcx", widget::BITMAP_BORDER);
    tempBack->hide();
    Widgets.push_back(tempBack);

    Widgets.push_back(new textWidget(
        25, 23, 367, 23, NewLoadSaveText[saveGameMode ? 2 : (loadGameMode ? 1 : 0)],
        "medfont.fnt", font::HEADING_HIGHLIGHT, NEW_LOAD_SAVE_TEXT_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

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
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_RATING));
    Widgets.push_back(new textWidget(
        665, 435, 84, 19, gText, "smalfont.fnt", headerFont,
        RATING_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        414, 435, 90, 19, GameText->GetText(GENERAL_TEXT_SCENARIO_MAP_DIFFICULTY_LABEL), "smalfont.fnt",
        headerFont, MAP_SIZE_ID,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        422, 27, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_NAME_LABEL), "smalfont.fnt",
        headerFont, 100, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        422, 137, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_DESCRIPTION_LABEL), "smalfont.fnt",
        headerFont, SCENARIO_DESC_ID, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    m_descriptionWidget = new type_text_scroller(
        "", 422, 155, 319, 115, "smalfont.fnt",
        font::WHITE, slider::BLUE);
    Widgets.push_back(m_descriptionWidget);

    Widgets.push_back(new textWidget(
        422, 288, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_VICTORY_CONDITION_LABEL), "smalfont.fnt",
        headerFont, 100, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new textWidget(
        422, 344, 278, 18, GameText->GetText(GENERAL_TEXT_SCENARIO_LOSS_CONDITION_LABEL), "smalfont.fnt",
        headerFont, 100, font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    if (gbRemoteOn && !saveGameMode) {
        chatToggle = new textButton(
            622, 81, 128, 20, CHAT_DESC_ID, "gspbut2.def", "",
            "smalfont.fnt", 0, 1, false, KEYCODE_TAB, widget::BUTTON, font::WHITE);
        Widgets.push_back(chatToggle);
    }

    Widgets.push_back(new iconWidget(
        714, 28, 29, 23, WHICHMAP_ID, "scnrmpsz.def", 0, 0, false, 0,
        widget::ICON_WIDGET));
    {
        sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_ALLIES));
        widget* allies = new textWidget(
            414, 403, 44, 23, gText, "smalfont.fnt", font::WHITE, 100,
            font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET);
        Widgets.push_back(allies);
        sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_ENEMIES));
        widget* enemies = new textWidget(
            579, 403, 58, 23, gText, "smalfont.fnt", font::WHITE, ENEMY_TEXT_ID,
            font::VERT_CENTER_JUSTIFIED | font::RIGHT_JUSTIFIED, 0, widget::TEXT_WIDGET);
        Widgets.push_back(enemies);

        if (saveGameMode || (loadGameMode && !IsMultiPlayer())) {
            allies->hide();
            enemies->hide();
        }
    }

    for (i = 0; i < kNumPlayers; ++i) {
        widget* w = new iconWidget(
            460 + i * 15, 405, 15, 20, ALLY_FLAG1_ID + i, "itgflags.def",
            0, 0, false, 0, widget::ICON_WIDGET);
        w->hide();
        Widgets.push_back(w);

        w = new iconWidget(
            640 + i * 15, 405, 15, 20, ENEMY_FLAG1_ID + i, "itgflags.def",
            0, 0, false, 0, widget::ICON_WIDGET);
        w->hide();
        Widgets.push_back(w);
    }

    // Evidence: Chinese SoD 0x66cd78 also puts the hotspot in the else of an empty test.
    if (saveGameMode || (loadGameMode && !IsMultiPlayer())) {
    } else {
        Widgets.push_back(new CHotspotWidget(456, 402, 310, 25, FLAG_RCLICK_ID));
    }

    for (i = 0; i < g_scenarioListVisibleRows; ++i) {
        textWidget* tempText = new textWidget(
            57, 122 + i * 25, 314, 25, NULL,
            "smalfont.fnt", font::WHITE, SCENARIO_NAME_1_ID + i,
            font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
        tempText->hide();
        Widgets.push_back(tempText);
    }

    if (saveGameMode) {
        Widgets.push_back(new bitmapBorder(
            3, 520 - y, 399, 65, SAVE_GAME_STRIP, "gsstrip.pcx", widget::BITMAP_BORDER));
        strtok(lastSaveName,
               DATA_COMPGEN(0x006603ec, saveExtensionDot, "."));
        saveGameEdit = new CSaveGameEdit(
            35, 542, 342, 21, 61,
            lastSaveName,
            "smalfont.fnt", font::WHITE, font::VERT_CENTER_JUSTIFIED,
            NULL, 0, ENTRY_SCENARIO_NAME_1_ID, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
        Widgets.push_back(saveGameEdit);
    }

    Widgets.push_back(new button(
        161, 52, 44, 33, SMALL_FILTER_ID, "scsmbut.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        208, 52, 44, 33, MEDIUM_FILTER_ID, "scmdbut.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        255, 52, 44, 33, LARGE_FILTER_ID, "sclgbut.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        302, 52, 44, 33, EXTRALARGE_FILTER_ID, "scxlbut.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        349, 52, 44, 33, ALL_FILTER_ID, "scalbut.def", 0, 1, false, 0, widget::BUTTON));

    Widgets.push_back(new button(
        26, 92, 31, 28, SORT_NUMBER_ID, "scbutt1.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        58, 92, 32, 28, SORT_SIZE_ID, "scbutt2.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        91, 92, 32, 28, k_sort_version, "ScButCp.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        124, 92, 184, 33, SORT_ALPHA_ID, "scbutt3.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        309, 92, 32, 28, SORT_VICTORY_ID, "scbutt4.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        342, 92, 32, 28, SORT_LOSS_ID, "scbutt5.def", 0, 1, false, 0, widget::BUTTON));

    // Save mode leaves room below the slider for the filename editor.
    int sliderHeight = 480;
    if (saveGameMode)
        sliderHeight = 428;
    fileSlider = new slider(
        375, 92, 16, sliderHeight, SLIDER_FILEMENU_ID, 10, SliderFileMenu,
        slider::BLUE, g_scenarioListVisibleRows, false);
    fileSlider->hide();
    Widgets.push_back(fileSlider);

    char flagColors[] = "RBYGOPTS";
    char flagName[256];
    char tempName[100];
    widget* w;
    if ((!loadGameMode && !saveGameMode) || (loadGameMode && IsMultiPlayer())) {
        durationSlider = new slider(
            58, 557, 194, 16, SLIDER_DURATION_ID, 11, SliderDuration,
            slider::BLUE, 0, false);
        durationSlider->hide();
        Widgets.push_back(durationSlider);

        for (i = 0; i < kNumPlayers; ++i) {
            sprintf(flagName, "AOFLGB%c.DEF", flagColors[i]);
            Widgets.push_back(new button(
                14 - x, 130 - y + i * 50, 42, 50, HERO_POSITION_1_ID + i,
                flagName, 0, 1, false, 0, widget::BUTTON));

            Widgets.push_back(new textWidget(
                62, (133 + i * 50) + 18, 46, 24, GameText->GetText(GENERAL_TEXT_HUMAN),
                "tiny.fnt", font::WHITE, HUMAN_CPU1_ID + i,
                font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                0, widget::TEXT_WIDGET));

            sprintf(tempName, "adopb2%c.def", g_playerColorLetters[i]);
            if (IsMultiPlayer()) {
                w = new textButton(
                    110, (133 + i * 50) + 18, 50, 24, HANDICAP1_ID + i,
                    tempName, HandiText[0], "tiny.fnt",
                    0, 1, false, 0, widget::BUTTON, font::WHITE);
            } else {
                w = new button(
                    110, (133 + i * 50) + 18, 50, 24, HANDICAP1_ID + i,
                    tempName, 0, 1, false, 0, widget::BUTTON);
            }
            Widgets.push_back(w);

            Widgets.push_back(new button(
                164, (133 + i * 50), 11, 24, TOWN_LEFT1_ID + i,
                "adoplfa.def", 0, 1, false, 0, widget::BUTTON));
            Widgets.push_back(new button(
                225, (133 + i * 50), 11, 24, TOWN_RITE1_ID + i,
                "adoprta.def", 1, 0, false, 0, widget::BUTTON));
            Widgets.push_back(new button(
                240, (133 + i * 50), 11, 24, HERO_LEFT1_ID + i,
                "adoplfa.def", 0, 1, false, 0, widget::BUTTON));
            Widgets.push_back(new button(
                301, (133 + i * 50), 11, 24, HERO_RITE1_ID + i,
                "adoprta.def", 1, 0, false, 0, widget::BUTTON));
            Widgets.push_back(new button(
                316, (133 + i * 50), 11, 24, RES_LEFT1_ID + i,
                "adoplfa.def", 0, 1, false, 0, widget::BUTTON));
            Widgets.push_back(new button(
                377, (133 + i * 50), 11, 24, RES_RITE1_ID + i,
                "adoprta.def", 1, 0, false, 0, widget::BUTTON));

            Widgets.push_back(new textWidget(
                62, (133 + i * 50) - 3, 97, 17, GameText->GetText(GENERAL_TEXT_DEFAULT_PLAYER_NAME),
                "smalfont.fnt", font::PRIMARY, HERO_SETTING_1_ID + i,
                font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
            Widgets.push_back(new CHotspotWidget(
                252, (133 + i * 50) - 3, 48, 32, FACE_ID_1 + i));
            Widgets.push_back(new CHotspotWidget(
                176, (133 + i * 50) - 3, 48, 32, TOWN_ID_1 + i));
            Widgets.push_back(new CHotspotWidget(
                328, (133 + i * 50) - 3, 48, 32, BONUS_ID_1 + i));

            if (!IsMultiPlayer()) {
                CEnterNameEdit* edit = new CEnterNameEdit(
                    62, (133 + i * 50) - 3, 97, 17, 21, "",
                    "smalfont.fnt", font::PRIMARY, font::LEFT_JUSTIFIED,
                    NULL, 0, PLAYER_NAME_EDIT_1 + i, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
                edit->hide();
                edit->SetAutoDraw(true);
                Widgets.push_back(edit);
            }
        }

        Widgets.push_back(new textWidget(
            58, 90, 104, 36, GameText->GetText(GENERAL_TEXT_PLAYER_NAME_HANDICAP_HEADER),
            "smalfont.fnt", headerFont, PLAYER_HANDICAP_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        Widgets.push_back(new textWidget(
            163, 90, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_TOWN_HEADER),
            "smalfont.fnt", headerFont, m_townHeadingId,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        Widgets.push_back(new textWidget(
            239, 90, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_HERO_HEADER),
            "smalfont.fnt", headerFont, STARTING_HERO_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        Widgets.push_back(new textWidget(
            315, 90, 75, 36, GameText->GetText(GENERAL_TEXT_STARTING_BONUS_HEADER),
            "smalfont.fnt", headerFont, STARTING_BONUS_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
        Widgets.push_back(new textWidget(
            58, 534, 334, 20, GameText->GetText(GENERAL_TEXT_PLAYER_TURN_DURATION_HEADER),
            "smalfont.fnt", headerFont, TURN_DURATION_HEADER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    }

    if (gbRemoteOn && !saveGameMode) {
        chatWidget = new CChatWidget(
            416, 131, 315, 128, NULL,
            "smalfont.fnt", font::CHAT, CHAT_TEXT_ID,
            font::BOTTOM_JUSTIFIED, 0, widget::TEXT_WIDGET);
        chatSlider = new CChatSlider(
            733, 133, 16, 126, SLIDER_CHATWINDOW_ID, 0, SliderChatWindow,
            slider::BLUE, 0);
        chatSlider->SetResolution(0);
        chatSlider->SetState(0);
        chatMan.UpdateWidget(chatWidget, false, 5);
        chatMan.SetPosition(-1);

        chatEdit = new CSingleSelectionChatEdit(
            415, 259, 334, 16, 127, "",
            "smalfont.fnt", font::WHITE, font::LEFT_JUSTIFIED,
            "ircentry.pcx", 0, CHAT_ENTRY_ID, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
        bitmapBorder* chatBack = new bitmapBorder(
            412, 282, 340, 114, CHAT_PLUG_ID, "CHATPLUG.pcx", widget::BITMAP_BORDER);
        nameList1 = new textWidget(
            419, 287, 156, 103, NULL,
            "smalfont.fnt", font::PRIMARY, CHAT_PLAYER_ID,
            font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET);
        nameList2 = new textWidget(
            584, 287, 156, 103, NULL,
            "smalfont.fnt", font::PRIMARY, CHAT_PLAYER_ID,
            font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET);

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
                0, 1, false, KEYCODE_S, widget::BUTTON, font::WHITE));
        else
            Widgets.push_back(new textButton(
                414, 81, 200, 20, SCENARIO_OPTIONS_ID, "gspbutt.def",
                GameText->GetText(GENERAL_TEXT_SHOW_AVAILABLE_SCENARIOS), "smalfont.fnt",
                0, 1, false, KEYCODE_S, widget::BUTTON, font::WHITE));
        Widgets.push_back(new textButton(
            414, 509, 200, 20, ADVANCED_OPTIONS_ID, "gspbutt.def",
            GameText->GetText(GENERAL_TEXT_SHOW_ADVANCED_OPTIONS), "smalfont.fnt",
            0, 1, false, KEYCODE_A, widget::BUTTON, font::WHITE));
        if (g_installedGameContext == GAME_CONTEXT_AB
            || g_installedGameContext == GAME_CONTEXT_COMPLETE) {
            Widgets.push_back(new textButton(
                414, 105, 200, 20, SSW_RANDOM_MAP_OPTIONS, "gspbutt.def",
                GameText->GetText(GENERAL_TEXT_RANDOM_MAP_BUTTON), "smalfont.fnt",
                0, 1, false, KEYCODE_R, widget::BUTTON, font::WHITE));
        }
    }

    Widgets.push_back(new button(
        506, 456, 30, 46, EASY_ID, "gspbut3.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        538, 456, 30, 46, NORMAL_ID, "gspbut4.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        570, 456, 30, 46, HARD_ID, "gspbut5.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        602, 456, 30, 46, EXPERT_ID, "gspbut6.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        634, 456, 30, 46, IMPOSSIBLE_ID, "gspbut7.def", 0, 1, false, 0, widget::BUTTON));

    const char* t = "scnrbeg.def";
    int key = KEYCODE_B;
    if (loadGameMode) {
        t = "scnrlod.def";
        key = KEYCODE_L;
    } else if (saveGameMode) {
        t = "scnrsav.def";
        key = KEYCODE_S;
    }
    button* b = new button(
        414, 535, 166, 40, BEGIN_ID, t,
        0, 1, false, key, widget::BUTTON);
    if (loadGameMode)
        b->set_hotkey(KEYCODE_ENTER);
    Widgets.push_back(b);

    // A completed campaign scenario cannot return to the map.
    //
    // Evidence: Chinese SoD keeps distinct Back buttons on the two paths.
    if (gbInCampaign) {
        if (!gpGame->sCampaign.get_scenario().m_completed) {
            Widgets.push_back(new button(
                584, 535, 166, 40, BACK_ID, "scnrback.def",
                0, 1, false, KEYCODE_ESCAPE, widget::BUTTON));
        }
    } else {
        Widgets.push_back(new button(
            584, 535, 166, 40, BACK_ID, "scnrback.def",
            0, 1, false, KEYCODE_ESCAPE, widget::BUTTON));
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

    // The second loop clears any slots left before the random portrait.
    // The game now loads every portrait, so there are no slots to clear.
    //
    // Evidence: AB 2.1 loads 159 and clears four slots at 0x57a6a0..0x57a6c1.
    // Its table at 0x676d08 already contains all 163 names. Chinese SoD
    // uses 163 for both signed comparisons at 0x66f1f3 and 0x66f22f.
    const int portraitsToLoad = kNumHeroPortraits;
    for (i = 0; i < portraitsToLoad; ++i)
        HeroPix[i] = ResourceManager::GetBitmap816(
            akHeroTraits[i].m_small_portrait_name);
    for (; i < int(kNumHeroPortraits); ++i)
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

    SetHelpText(gSingleSelectionHelp + 4, HELP_START + 4, HELP_END + 1, false);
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
        for (int i = EASY_ID; i <= IMPOSSIBLE_ID; ++i)
            GetWidget(i)->enable(false);
    }
}

VA_COMPGEN(0x0057ca50, 0x21, SCALAR_DELETING_DTOR, CChatSlider)

VA_COMPGEN(0x0057ca80, 0x05, IMPLICIT_DTOR, CChatSlider)
MAC_COMPGEN_ADDRESS(0x18669c, 0x60, IMPLICIT_DTOR, CChatSlider)

VA_COMPGEN(0x0057cb40, 0x21, SCALAR_DELETING_DTOR, CChatSave)

VA_COMPGEN(0x0057cb70, 0x21, SCALAR_DELETING_DTOR, CChatWidget)

VA_COMPGEN(0x0057cd90, 0x21, SCALAR_DELETING_DTOR,
           CSingleSelectionChatEdit)
MAC_COMPGEN_ADDRESS(0x1865b8, 0x6c, SCALAR_DELETING_DTOR, CSingleSelectionChatEdit)

// Evidence: Windows shares the deleting wrapper. Mac emits a distinct destructor.
MAC_COMPGEN_ADDRESS(0x186abc, 0x60, IMPLICIT_DTOR, CSaveGameEdit)

// Evidence: Mac and Chinese 0x6713b0 retain this directory selector. Both char*
// and const char* fit the Chinese jump. The callers read the literals
// without changing them.
MAC_ADDRESS(0x175674, 0x48)
const char* TSingleSelectionWindow::get_file_directory() const
{
    if (m_randomMapMode)
        return DATA_COMPGEN(0x006836ac, randomMapsDir, "random_maps");
    if (loadGameMode || saveGameMode)
        return DATA_COMPGEN(0x00677d70, gamesDir, "games");
    return DATA_COMPGEN(0x006772d0, mapsDir, "maps");
}

// Evidence: Chinese 0x671410 keeps this wrapper after the getter.
void TSingleSelectionWindow::change_to_file_directory()
{
    chdir(get_file_directory());
}

VA_COMPGEN(0x0057d100, 0x21, SCALAR_DELETING_DTOR, CEnterNameEdit)
MAC_COMPGEN_ADDRESS(0x186970, 0x60, SCALAR_DELETING_DTOR, CEnterNameEdit)

// Build the random map controls in display order. Each option row uses
// the button setters to swap the disabled and highlighted frames.
VA(0x0057D170, 0x1DF7)
MAC_ADDRESS(0x1756bc, 0x1c50)
void TSingleSelectionWindow::create_random_map_widgets()
{
    m_mapSize = MAP_DIMENSION_MEDIUM;
    m_mapLevels = 2;
    m_humanPlayerCount = -1;
    m_humanTeamCount = -1;
    m_computerPlayerCount = 0;
    m_computerTeamCount = -1;
    m_waterContent = RMG_WATER_RANDOM;
    m_monsterStrength = -1;

    // Dead in retail (debug build only; SoD 3.1 /Od 0x671440, unconfirmed
    // in Complete): generate a map immediately from the current options.
    //
    // Evidence: The const_create_map arm in OnWidgetDeselect handles this.
    // No English SoD or Complete image has its adopb2b.def. The Chinese
    // build labels it "\xc9\xfa\xb3\xc9" ("generate").
#ifdef _DEBUG
    Widgets.push_back(new textButton(
        58, 46, 50, 24, const_create_map, "adopb2b.def", "Generate",
        "tiny.fnt", 0, 1, false, 0, widget::BUTTON, font::WHITE));
#endif
    Widgets.push_back(new textWidget(
        58, 82, 99, 31, (*GameText)[GENERAL_TEXT_MAP_SIZE], "smalfont.fnt",
        font::PRIMARY, const_map_size_label,
        font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));
    Widgets.push_back(new button(
        161, 81, 44, 33, const_small_map, "RanSizS.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        208, 81, 44, 33, const_medium_map, "RanSizM.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        255, 81, 44, 33, const_large_map, "RanSizL.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        302, 81, 44, 33, const_huge_map, "RanSizX.def", 0, 1, false, 0, widget::BUTTON));
    Widgets.push_back(new button(
        349, 81, 44, 33, const_map_levels, "RanUndr.def", 0, 1, false, 0, widget::BUTTON));

    Widgets.push_back(new textWidget(
        71, 133, 250, 16, (*GameText)[GENERAL_TEXT_HUMAN_OR_COMPUTER_PLAYERS], "smalfont.fnt",
        font::PRIMARY, const_human_positions_label,
        font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    m_humanPlayerButtons[0] = new button(
        70, 153, 30, 32, const_1_human, "RanNum1.def", 0, 1, false, 0, widget::BUTTON);
    m_humanPlayerButtons[1] = new button(
        102, 153, 30, 32, const_2_humans, "RanNum2.def", 0, 1, false, 0, widget::BUTTON);
    m_humanPlayerButtons[2] = new button(
        134, 153, 30, 32, const_3_humans, "RanNum3.def", 0, 1, false, 0, widget::BUTTON);
    m_humanPlayerButtons[3] = new button(
        166, 153, 30, 32, const_4_humans, "RanNum4.def", 0, 1, false, 0, widget::BUTTON);
    m_humanPlayerButtons[4] = new button(
        198, 153, 30, 32, const_5_humans, "RanNum5.def", 0, 1, false, 0, widget::BUTTON);
    m_humanPlayerButtons[5] = new button(
        230, 153, 30, 32, const_6_humans, "RanNum6.def", 0, 1, false, 0, widget::BUTTON);
    m_humanPlayerButtons[6] = new button(
        262, 153, 30, 32, const_7_humans, "RanNum7.def", 0, 1, false, 0, widget::BUTTON);
    m_humanPlayerButtons[7] = new button(
        294, 153, 30, 32, const_8_humans, "RanNum8.def", 0, 1, false, 0, widget::BUTTON);
    m_humanPlayerButtons[8] = new button(
        326, 153, 55, 32, const_random_humans, "RanRand.def", 0, 1, false, 0, widget::BUTTON);
    int i;
    for (i = 0; i < const_random_humans - const_1_human + 1; ++i) {
        m_humanPlayerButtons[i]->set_highlighted_frame(2);
        m_humanPlayerButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_humanPlayerButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 199, 250, 16, (*GameText)[GENERAL_TEXT_HUMAN_OR_COMPUTER_TEAMS], "smalfont.fnt",
        font::PRIMARY, const_human_teams_label, font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    m_humanTeamButtons[0] = new button(
        70, 219, 30, 32, const_no_human_teams, "RanNum0.def", 0, 1, false, 0, widget::BUTTON);
    m_humanTeamButtons[1] = new button(
        102, 219, 30, 24, const_1_human_team, "RanNum1.def", 0, 1, false, 0, widget::BUTTON);
    m_humanTeamButtons[2] = new button(
        134, 219, 30, 24, const_2_human_teams, "RanNum2.def", 0, 1, false, 0, widget::BUTTON);
    m_humanTeamButtons[3] = new button(
        166, 219, 30, 32, const_3_human_teams, "RanNum3.def", 0, 1, false, 0, widget::BUTTON);
    m_humanTeamButtons[4] = new button(
        198, 219, 30, 32, const_4_human_teams, "RanNum4.def", 0, 1, false, 0, widget::BUTTON);
    m_humanTeamButtons[5] = new button(
        230, 219, 30, 32, const_5_human_teams, "RanNum5.def", 0, 1, false, 0, widget::BUTTON);
    m_humanTeamButtons[6] = new button(
        262, 219, 30, 32, const_6_human_teams, "RanNum6.def", 0, 1, false, 0, widget::BUTTON);
    m_humanTeamButtons[7] = new button(
        294, 219, 30, 32, const_7_human_teams, "RanNum7.def", 0, 1, false, 0, widget::BUTTON);
    m_humanTeamButtons[8] = new button(
        326, 219, 55, 32, const_random_human_teams, "RanRand.def",
        0, 1, false, 0, widget::BUTTON);
    for (i = 0; i < const_random_human_teams - const_no_human_teams + 1; ++i) {
        m_humanTeamButtons[i]->set_highlighted_frame(2);
        m_humanTeamButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_humanTeamButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 265, 250, 16, (*GameText)[GENERAL_TEXT_COMPUTER_ONLY_PLAYERS], "smalfont.fnt",
        font::PRIMARY, const_computer_positions_label,
        font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    m_computerPlayerButtons[0] = new button(
        70, 285, 30, 32, const_no_computers, "RanNum0.def", 0, 1, false, 0, widget::BUTTON);
    m_computerPlayerButtons[1] = new button(
        102, 285, 30, 32, const_1_computer, "RanNum1.def", 0, 1, false, 0, widget::BUTTON);
    m_computerPlayerButtons[2] = new button(
        134, 285, 30, 32, const_2_computers, "RanNum2.def", 0, 1, false, 0, widget::BUTTON);
    m_computerPlayerButtons[3] = new button(
        166, 285, 30, 32, const_3_computers, "RanNum3.def", 0, 1, false, 0, widget::BUTTON);
    m_computerPlayerButtons[4] = new button(
        198, 285, 30, 32, const_4_computers, "RanNum4.def", 0, 1, false, 0, widget::BUTTON);
    m_computerPlayerButtons[5] = new button(
        230, 285, 30, 32, const_5_computers, "RanNum5.def", 0, 1, false, 0, widget::BUTTON);
    m_computerPlayerButtons[6] = new button(
        262, 285, 30, 32, const_6_computers, "RanNum6.def", 0, 1, false, 0, widget::BUTTON);
    m_computerPlayerButtons[7] = new button(
        294, 285, 30, 32, const_7_computers, "RanNum7.def", 0, 1, false, 0, widget::BUTTON);
    m_computerPlayerButtons[8] = new button(
        326, 285, 55, 32, const_random_computers, "RanRand.def",
        0, 1, false, 0, widget::BUTTON);
    for (i = 0; i < const_random_computers - const_no_computers + 1; ++i) {
        m_computerPlayerButtons[i]->set_highlighted_frame(2);
        m_computerPlayerButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_computerPlayerButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 331, 250, 16, (*GameText)[GENERAL_TEXT_COMPUTER_ONLY_TEAMS], "smalfont.fnt",
        font::PRIMARY, const_computer_teams_label,
        font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    m_computerTeamButtons[0] = new button(
        70, 351, 30, 32, const_no_computer_teams, "RanNum0.def",
        0, 1, false, 0, widget::BUTTON);
    m_computerTeamButtons[1] = new button(
        102, 351, 30, 32, const_1_computer_team, "RanNum1.def", 0, 1, false, 0, widget::BUTTON);
    m_computerTeamButtons[2] = new button(
        134, 351, 30, 32, const_2_computer_teams, "RanNum2.def",
        0, 1, false, 0, widget::BUTTON);
    m_computerTeamButtons[3] = new button(
        166, 351, 30, 32, const_3_computer_teams, "RanNum3.def",
        0, 1, false, 0, widget::BUTTON);
    m_computerTeamButtons[4] = new button(
        198, 351, 30, 32, const_4_computer_teams, "RanNum4.def",
        0, 1, false, 0, widget::BUTTON);
    m_computerTeamButtons[5] = new button(
        230, 351, 30, 32, const_5_computer_teams, "RanNum5.def",
        0, 1, false, 0, widget::BUTTON);
    m_computerTeamButtons[6] = new button(
        262, 351, 30, 32, const_6_computer_teams, "RanNum6.def",
        0, 1, false, 0, widget::BUTTON);
    m_computerTeamButtons[7] = new button(
        326, 351, 55, 32, const_random_computer_teams, "RanRand.def",
        0, 1, false, 0, widget::BUTTON);
    for (i = 0; i < const_random_computer_teams - const_no_computer_teams + 1; ++i) {
        m_computerTeamButtons[i]->set_highlighted_frame(2);
        m_computerTeamButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_computerTeamButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 398, 105, 16, (*GameText)[GENERAL_TEXT_WATER_CONTENT], "smalfont.fnt",
        font::PRIMARY, const_water_label, font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    m_waterContentButtons[0] = new button(
        70, 419, 83, 32, const_no_water, "RanNone.def", 0, 1, false, 0, widget::BUTTON);
    m_waterContentButtons[1] = new button(
        155, 419, 83, 32, const_normal_water, "RanNorm.def", 0, 1, false, 0, widget::BUTTON);
    m_waterContentButtons[2] = new button(
        240, 419, 83, 32, const_islands, "RanIsld.def", 0, 1, false, 0, widget::BUTTON);
    m_waterContentButtons[3] = new button(
        326, 419, 55, 32, const_random_water, "RanRand.def", 0, 1, false, 0, widget::BUTTON);
    for (i = 0; i < const_random_water - const_no_water + 1; ++i) {
        m_waterContentButtons[i]->set_highlighted_frame(2);
        m_waterContentButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_waterContentButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 465, 105, 16, (*GameText)[GENERAL_TEXT_MONSTER_STRENGTH], "smalfont.fnt",
        font::PRIMARY, const_monster_strength_label,
        font::LEFT_JUSTIFIED, 0, widget::TEXT_WIDGET));
    m_monsterStrengthButtons[0] = new button(
        70, 485, 83, 32, const_weak_monsters, "RanWeak.def", 0, 1, false, 0, widget::BUTTON);
    m_monsterStrengthButtons[1] = new button(
        155, 485, 83, 32, const_normal_monsters, "RanNorm.def", 0, 1, false, 0, widget::BUTTON);
    m_monsterStrengthButtons[2] = new button(
        240, 485, 83, 32, const_strong_monsters, "RanStrg.def", 0, 1, false, 0, widget::BUTTON);
    m_monsterStrengthButtons[3] = new button(
        326, 485, 55, 32, const_random_monsters, "RanRand.def", 0, 1, false, 0, widget::BUTTON);
    for (i = 0; i < const_random_monsters - const_weak_monsters + 1; ++i) {
        m_monsterStrengthButtons[i]->set_highlighted_frame(2);
        m_monsterStrengthButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_monsterStrengthButtons[i]);
    }

    Widgets.push_back(new button(
        57, 535, 337, 40, const_show_saved_random_maps, "RanShow.def",
        0, 1, false, 0, widget::BUTTON));
}

VA(0x0057ef70, 0x3B9)
MAC_ADDRESS(0x17730c, 0x480)
void TSingleSelectionWindow::updateRandomMapOptionWidgets()
{
    if (!m_inRandomMapOptions)
        return;
    int i;
    for (i = const_small_map; i <= const_huge_map; ++i)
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
    }
    if (m_mapLevels == 1)
        WidgetClearStatus(const_map_levels, widget::WIDGET_HIGHLIGHTED);
    else
        WidgetSetStatus(const_map_levels, widget::WIDGET_HIGHLIGHTED);
    for (i = const_1_human; i <= const_random_humans; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    int minHumanPlayerCount = m_humanPlayerCount;
    int maxHumanPlayerCount = m_humanPlayerCount;
    if (m_humanPlayerCount == -1) {
        minHumanPlayerCount = 1;
        maxHumanPlayerCount = kNumPlayers;
    }
    if (m_humanPlayerCount == -1)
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
    if (m_humanTeamCount == -1)
        WidgetSetStatus(const_random_human_teams, widget::WIDGET_HIGHLIGHTED);
    else {
        int humanTeams = min(maxHumanPlayerCount, m_humanTeamCount);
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
    int maxComputerPlayerCount = min(kNumPlayers - minHumanPlayerCount,
                                     m_computerPlayerCount);
    if (m_computerPlayerCount == -1) {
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
    if (m_computerTeamCount == -1)
        WidgetSetStatus(const_random_computer_teams, widget::WIDGET_HIGHLIGHTED);
    else {
        int computerTeams = min(maxComputerPlayerCount, m_computerTeamCount);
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
    if (m_monsterStrength == -1)
        WidgetSetStatus(const_random_monsters, widget::WIDGET_HIGHLIGHTED);
    else
        WidgetSetStatus(m_monsterStrength + const_weak_monsters,
                        widget::WIDGET_HIGHLIGHTED);
}

VA(0x0057F330, 0x3E3)
DC_ADDRESS(0x13575c, 0x348)
MAC_ADDRESS(0x17778c, 0x344)
DC_LOC(2635, 90)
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

            CAutoArray<CDPlayPlayer> playerArray;
            pDPlay->EnumPlayers(&playerArray, NULL, 0);
            CDPlayPlayer* curr;
            for (int i = 0; i < playerArray.GetCount(); ++i) {
                curr = playerArray.Get(i);
                TAutoArrayPtr<unsigned char> versionData(static_cast<unsigned char*>(
                    pDPlay->GetPlayerData(curr->GetId(), NULL, 0)));
                if (!versionData.get())
                    continue;
                t_install_level installLevel =
                    *reinterpret_cast<t_install_level*>(versionData.get());
                CNetPlayerInfo player(curr->GetName(), curr->GetId(), installLevel);
                add_new_player(&player);
            }
        }
    } else if (iMPNetProtocol == MP_HOTSEAT) {
        for (int i = 0; i < pHotSeatMan->playerCount; ++i) {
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

VA(0x0057F740, 0x3D5)
DC_ADDRESS(0x135aa4, 0x304)
MAC_ADDRESS(0x177c3c, 0x328)
DC_LOC(2727, 80)
void TSingleSelectionWindow::SetupNewGameMode()
{
    gpGame->sSetup.turnDuration = 10;
    durationIndex = 10;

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

            CAutoArray<CDPlayPlayer> playerArray;
            pDPlay->EnumPlayers(&playerArray, NULL, 0);
            CDPlayPlayer* curr;
            for (int i = 0; i < playerArray.GetCount(); ++i) {
                curr = playerArray.Get(i);
                TAutoArrayPtr<unsigned char> versionData(static_cast<unsigned char*>(
                    pDPlay->GetPlayerData(curr->GetId(), NULL, 0)));
                if (!versionData.get())
                    continue;
                t_install_level installLevel =
                    *reinterpret_cast<t_install_level*>(versionData.get());
                CNetPlayerInfo player(curr->GetName(), curr->GetId(), installLevel);
                add_new_player(&player);
            }
        }
    } else if (iMPNetProtocol == MP_HOTSEAT) {
        for (int i = 0; i < pHotSeatMan->playerCount; ++i) {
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

VA(0x0057FB20, 0x66)
DC_ADDRESS(0x135da8, 0xd8)
MAC_ADDRESS(0x177f64, 0x90)
OD_ADDRESS(0x674ca0, 0x70)
DC_LOC(2809, 10)
void TSingleSelectionWindow::ShowWidget(int id)
{
    widget* pWidget = GetWidget(id);
    if (!pWidget)
        return;
    pWidget->show();
    pWidget->enable(IsHost() || saveGameMode);
}

VA(0x0057FB90, 0x31C)
DC_ADDRESS(0x135e80, 0x84)
MAC_ADDRESS(0x177ff4, 0xf0)
DC_LOC(2821, 15)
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

VA(0x0057FEB0, 0x57A)
MAC_ADDRESS(0x1780e4, 0x5ec)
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

    GetWidget(SSW_RANDOM_MAP_BACKGROUND)->show();
    // Dead in retail (debug build only; SoD 3.1 /Od 0x674e40, unconfirmed
    // in Complete): show the button for immediate generation.
#ifdef _DEBUG
    GetWidget(const_create_map)->show();
#endif
    GetWidget(const_map_size_label)->show();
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
    GetWidget(const_computer_positions_label)->show();
    GetWidget(const_no_computers)->show();
    GetWidget(const_1_computer)->show();
    GetWidget(const_2_computers)->show();
    GetWidget(const_3_computers)->show();
    GetWidget(const_4_computers)->show();
    GetWidget(const_5_computers)->show();
    GetWidget(const_6_computers)->show();
    GetWidget(const_7_computers)->show();
    GetWidget(const_random_computers)->show();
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
//
// Evidence: Chinese 0x6754a0 and Mac 0x178800 select the three formats in separate
// branches. Bracing the branches changes the vector destructor expansion.
VA(0x00580430, 0x63B)
MAC_ADDRESS(0x1786d0, 0x4c4)
void TSingleSelectionWindow::set_random_header()
{
    gpGame->SetupOrigData();

    NewSMapHeader header;
    header.m_lossCondition.Type = eLCNone;
    header.m_victoryCondition.Type = eVCNone;
    header.HasTwoLayers = m_mapLevels > 1;
    header.iDifficulty = 1;
    header.IsPlayable = 1;
    if (m_commonInstallLevel == GAME_CONTEXT_SOD
            || m_commonInstallLevel == GAME_CONTEXT_COMPLETE)
        header.iVersion = MAP_FORMAT_SHADOW_OF_DEATH;
    else if (m_commonInstallLevel == GAME_CONTEXT_AB)
        header.iVersion = MAP_FORMAT_ARMAGEDDONS_BLADE;
    else
        header.iVersion = MAP_FORMAT_RESTORATION_OF_ERATHIA;
    header.minNumHumanPlayers = 1;
    if (m_humanPlayerCount == -1)
        header.maxNumHumanPlayers = kNumPlayers;
    else
        header.maxNumHumanPlayers = static_cast<unsigned char>(m_humanPlayerCount);
    if (m_humanPlayerCount == -1 || m_computerPlayerCount == -1)
        header.numPlayers = kNumPlayers;
    else
        header.numPlayers =
            static_cast<unsigned char>(m_humanPlayerCount + m_computerPlayerCount);

    int i;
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
        SendPlayerPositions(NET_BROADCAST_DPID);
}

VA(0x00580A70, 0x68B)
DC_ADDRESS(0x135f04, 0x484)
MAC_ADDRESS(0x178b94, 0x33c)
DC_LOC(2838, 93)
void TSingleSelectionWindow::SetupScenarioOptions(bool randomMaps)
{
    // Dead in retail (never used; SoD 3.1 /Od 0x6759f0, unconfirmed
    // in Complete): the game constructs this message before checking the
    // mode. Update now takes no arguments.
    //
    // Evidence: DC passes msg to Update.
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

    GetWidget(SCENARIO_BACKGROUND_ID)->show();
    GetWidget(NEW_LOAD_SAVE_TEXT_ID)->show();
    for (int i = 0; i < g_scenarioListVisibleRows; ++i)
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
    ShowWidget(ALL_FILTER_ID);
    ShowWidget(SORT_NUMBER_ID);
    ShowWidget(SORT_SIZE_ID);
    ShowWidget(k_sort_version);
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
            GetHeaders(m_fileHeaders);
        else
            gpGame->SetupOrigData();
        scenarioOptionsStarted = true;
        StopMouseThread();
    }
    inScenarioOptions = true;
}

// Maps and saved games use different codes for the expansion they need.
//
// Evidence: Chinese 0x676870 and 0x6768b0 return the required installation level.
inline t_install_level get_map_version_install_level(int mapVersion)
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

// Keep only active slots on screen and move all widgets for a player
// to the same row.
//
// Evidence: DC names i, nextColor and strNbr. Chinese 0x675de0 keeps
// separate widget pointers and chains the row assignments.
VA(0x00581100, 0x897)
DC_ADDRESS(0x136388, 0x86c)
MAC_ADDRESS(0x178ed0, 0x790)
DC_LOC(2933, 191)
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
    GetWidget(ADVANCED_BACKGROUND_ID)->show();
    GetWidget(PLAYER_HANDICAP_HEADER_ID)->show();
    GetWidget(TURN_DURATION_HEADER_ID)->show();
    GetWidget(m_townHeadingId)->show();
    GetWidget(STARTING_HERO_HEADER_ID)->show();
    GetWidget(STARTING_BONUS_HEADER_ID)->show();
    // Evidence: Both calls are present at Chinese 0x675de0+0x385 and +0x3a6.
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

    int nextColor = 0;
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
    for (int i = 0; i < kNumPlayers; ++i) {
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

        if (!IsMultiPlayer()) {
            handicapButton->send_message(widget::WIDGET_CLEAR_STATUS,
                                     widget::WIDGET_ACTIVE);
            nameEdit->hide();
        } else if (!IsHost()) {
            handicapButton->send_message(widget::WIDGET_CLEAR_STATUS,
                                     widget::WIDGET_ACTIVE);
        }
        if (loadGameMode)
            handicapButton->send_message(widget::WIDGET_CLEAR_STATUS,
                                     widget::WIDGET_ACTIVE);

        int strNbr = 0;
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
        SendPlayerPositions(NET_BROADCAST_DPID);
    }
    inAdvancedOptions = true;
}

VA(0x005819a0, 0x171)
DC_ADDRESS(0x136bf4, 0x2a0)
MAC_ADDRESS(0x179660, 0x1ac)
OD_ADDRESS(0x676930, 0x164)
DC_LOC(3126, 38)
void TSingleSelectionWindow::TurnOffScenarioOptions()
{
    GetWidget(SCENARIO_BACKGROUND_ID)->hide();
    GetWidget(NEW_LOAD_SAVE_TEXT_ID)->hide();
    for (int i = 0; i < g_scenarioListVisibleRows; ++i)
        GetWidget(i + SCENARIO_NAME_1_ID)->hide();
    fileSlider->hide();
    GetWidget(SMALL_FILTER_ID)->hide();
    GetWidget(MEDIUM_FILTER_ID)->hide();
    GetWidget(LARGE_FILTER_ID)->hide();
    GetWidget(EXTRALARGE_FILTER_ID)->hide();
    GetWidget(ALL_FILTER_ID)->hide();
    GetWidget(SORT_NUMBER_ID)->hide();
    GetWidget(SORT_SIZE_ID)->hide();
    GetWidget(k_sort_version)->hide();
    GetWidget(SORT_ALPHA_ID)->hide();
    GetWidget(SORT_VICTORY_ID)->hide();
    GetWidget(SORT_LOSS_ID)->hide();
    inScenarioOptions = false;
}

VA(0x00581b20, 0x253)
DC_ADDRESS(0x136e94, 0x368)
MAC_ADDRESS(0x17980c, 0x29c)
OD_ADDRESS(0x676af0, 0x286)
DC_LOC(3166, 51)
void TSingleSelectionWindow::TurnOffAdvancedOptions()
{
    if ((loadGameMode && !IsMultiPlayer()) || saveGameMode)
        return;
    if (!IsMultiPlayer())
        SetFocus(-1);
    GetWidget(ADVANCED_BACKGROUND_ID)->hide();
    durationSlider->hide();
    for (int i = 0; i < kNumPlayers; ++i) {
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

VA(0x00581D80, 0x550)
MAC_ADDRESS(0x179aa8, 0x5b4)
void TSingleSelectionWindow::turn_off_random_map()
{
    if (saveGameMode || (loadGameMode && !IsMultiPlayer()))
        return;

    GetWidget(SSW_RANDOM_MAP_BACKGROUND)->hide();
    // Dead in retail (debug build only; SoD 3.1 /Od 0x676e20, unconfirmed
    // in Complete): hide the button for immediate generation.
#ifdef _DEBUG
    GetWidget(const_create_map)->hide();
#endif
    GetWidget(const_map_size_label)->hide();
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

// Evidence: DC keeps nbr local to loading heroes and gamePos local to towns. The
// town branch uses TTownType. The bonus branch has a separate int of
// the same name and selects the sprite before looking up its text.
VA(0x005822d0, 0x868)
DC_ADDRESS(0x1371fc, 0xb2c)
MAC_ADDRESS(0x17a05c, 0x844)
DC_LOC(3219, 240)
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
        if (loadGameMode) {
            int nbr = id - FACE_ID_1;
            int heroId = gpGame->sSetup.startingHero[nbr];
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

            int displayFace = GetDisplayFace(id - FACE_ID_1);
            if (pPlayer->m_heroIndex == DEFAULT_HERO_INDEX
                    && displayFace == eHeroNone) {
                CBonusDlg dlg(!saveGameMode && !loadGameMode);
                dlg.CreateWin((*GameText)[GENERAL_TEXT_SCENARIO_RANDOM_HERO_CAPTION], randomHero,
                              (*GameText)[GENERAL_TEXT_SETUP_RANDOM],
                              (*GameText)[GENERAL_TEXT_SCENARIO_RANDOM_HERO_DESCRIPTION]);
                dlg.DoModal(false);
            } else {
                int heroNbr = GetHeroInPos(id - FACE_ID_1);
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
        CBonusDlg dlg(!saveGameMode && !loadGameMode);
        int sprite = 9;
        const char* header = "";
        const char* bonusEx = "";
        const char* desc = "";
        int bonus = NEW_MAP_BONUS_RANDOM;
        int townType = eTownCastle;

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
            if (townType == eTownConflux)
                sprite = eTownInferno;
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

        // An unknown town can leave the resource sprite unassigned.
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
        CTeamAlignmentDlg dlg(!saveGameMode && !loadGameMode);
        dlg.CreateWin();
        dlg.DoModal(false);
        DisplayChat();
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        break;
    }

    default:
        if (CHeroWindowEx::ProcessRightSelect(id)) {
            DisplayChat();
            DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            this->Update();
        }
        break;
    }

    return true;
}

DC_ADDRESS(0x137d28, 0x80)
MAC_ADDRESS(0x17a8a0, 0x74)
DC_LOC(3461, 11)
int TSingleSelectionWindow::GetFileSpecNbr()
{
    if (gpGame->is_tutorial) {
        if (loadGameMode || saveGameMode)
            return 4;
        return 3;
    }
    return (loadGameMode || saveGameMode) + campaignMode;
}

VA(0x00582B40, 0x345)
DC_ADDRESS(0x137da8, 0x916)
MAC_ADDRESS(0x17a914, 0x204)
DC_LOC(3475, 261)
void TSingleSelectionWindow::GetHeaders(
    std::vector<GameSelectionHeadersStruct>& headers)
{
    // Retail bug: the scan has no bound check before indexing this array.
    _finddata_t* mapNames = new _finddata_t[5000];
    int count = 0;
    long res;
    change_to_file_directory();
    res = _findfirst(fileSpec[GetFileSpecNbr()], &mapNames[count]);
    if (res != -1) {
        ++count;
        while (_findnext(res, &mapNames[count]) == 0)
            ++count;
        _findclose(res);
    }
    chdir(DATA_COMPGEN(0x006755a0, parentDirectory, ".."));

    headers.clear();
    GameSelectionHeadersStruct mapHeader;
    const char* pszDir = get_file_directory();
    for (int x = 0; x < count; ++x) {
        if (GetHeader(pszDir, mapNames[x].name, &mapHeader) == 0) {
            if (!IsMultiPlayer()
                    || mapHeader.m_header.maxNumHumanPlayers >= 2)
                headers.push_back(mapHeader);
        }
    }
    delete[] mapNames;
    setMapHeaders(&headers);
}

// Dead in retail (never read; SoD 3.1 /Od 0x678480, unconfirmed in Complete):
// HighlightFile overwrites the initial false value on both paths.
VA(0x00582E90, 0x2DB)
MAC_ADDRESS(0x17ab18, 0x170)
OD_ADDRESS(0x678480, 0x188)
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

VA(0x00583170, 0x40E)
DC_ADDRESS(0x1386c0, 0x9d0)
MAC_ADDRESS(0x17ac88, 0x428)
DC_LOC(3739, 130)
int TSingleSelectionWindow::GetHeader(const char* dir, const char* cFilename,
                                      GameSelectionHeadersStruct* pHeader)
{
    int gameFileProblem = 0;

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
    strncpy(pHeader->m_title, pHeader->m_header.Name.c_str(),
            sizeof(pHeader->m_title) - 1);
    strncpy(pHeader->m_description, pHeader->m_header.Description.c_str(),
            sizeof(pHeader->m_description) - 1);

    if (dir[0])
        chdir(dir);
#if defined(HOMM3_TARGET_MAC)
    MacFileAdapter file;
    if (file.open(static_cast<const MacDirectoryAdapter*>(
                      static_cast<const void*>(dir)),
                  cFilename, 0, 0, false) == 0) {
        file.getModificationDate(&pHeader->m_fileTime);
        file.close();
    }
#else
    HANDLE hFile = CreateFileA(
        cFilename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (hFile != INVALID_HANDLE_VALUE) {
        GetFileTime(hFile, NULL, NULL, &pHeader->m_fileTime);
        CloseHandle(hFile);
    }
#endif
    if (dir[0])
        chdir("..");

    if (loadGameMode || saveGameMode) {
        if (pHeader->m_saved.get_version() < SAVE_FORMAT_FIRST_AB
            && (pHeader->m_saved.get_version() < SAVE_FORMAT_FIRST_ROE
                || pHeader->m_saved.get_version() > SAVE_FORMAT_LAST_ROE)) {
            strcpy(pHeader->m_title, (*GameText)[GENERAL_TEXT_OLD_MAP_FORMAT_LABEL]);
            strcpy(pHeader->m_description, (*GameText)[GENERAL_TEXT_MAP_DATA_INVALID]);
        }
        if (gameFileProblem) {
            // Dead in retail (never reached; SoD 3.1 /Od 0x678926,
            // unconfirmed in Complete): nothing sets the problem flag.
            strcpy(pHeader->m_title, (*GameText)[GENERAL_TEXT_FILE_CORRUPTED]);
            strcpy(pHeader->m_description, (*GameText)[GENERAL_TEXT_MAP_DATA_INVALID]);
        } else if (strnicmp(pHeader->m_setup.cFilename, (*GameText)[GENERAL_TEXT_AUTOSAVE_NAME],
                      strlen((*GameText)[GENERAL_TEXT_AUTOSAVE_NAME])) == 0) {
            strcpy(pHeader->m_title, (*GameText)[GENERAL_TEXT_AUTOSAVE_NAME]);
        }
    } else {
        if (pHeader->m_header.iVersion != MAP_FORMAT_SHADOW_OF_DEATH
            && pHeader->m_header.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
            && pHeader->m_header.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE) {
            pHeader->m_header.m_lossCondition.Type = eLCNone;
            pHeader->m_header.m_victoryCondition.Type = eVCNone;
            pHeader->m_header.iDifficulty = 0;
            strcpy(pHeader->m_title, (*GameText)[GENERAL_TEXT_OLD_MAP_FORMAT_LABEL]);
            strcpy(pHeader->m_description, (*GameText)[GENERAL_TEXT_MAP_FORMAT_OUTDATED]);
        } else if (!pHeader->m_header.IsPlayable) {
            strcpy(pHeader->m_description, (*GameText)[GENERAL_TEXT_MAP_NOT_PLAYABLE]);
        }
    }
    return gameFileProblem;
}

// UpdateGameVars selects the current row. The same transfer installs
// the temporary row before and after random map generation.
//
// Evidence: Chinese 0x678bd0 takes a row by reference. UpdateGameVars takes no argument.
MAC_ADDRESS(0x17b0b0, 0x114)
void TSingleSelectionWindow::update_game_vars(
    GameSelectionHeadersStruct& header)
{
    gpGame->sSetup = header.m_setup;
    memcpy(gpGame->heroAllocInfo, header.m_heroAvailability,
           sizeof(header.m_heroAvailability));
    gpGame->sMapHeader.AssignData(&header.m_header, header.m_title,
                                 header.m_description);
    gpGame->sSetup.turnDuration = static_cast<signed char>(durationIndex);
    gpGame->sSetup.difficulty = static_cast<signed char>(lastDiff);
    m_descriptionWidget->set_text(header.m_description);
}

// Setting the description can run widget code. In load mode, resolve the
// selected row again before copying both player tables.
//
// Evidence: Complete reloads the selection at 0x583833 and 0x583839. Chinese SoD
// uses the two saved-header getters at 0x678ef0 and 0x678f20.
VA(0x00583580, 0x30C)
DC_ADDRESS(0x139090, 0x408)
MAC_ADDRESS(0x17b1c4, 0x140)
OD_ADDRESS(0x678d20, 0x16d)
DC_LOC(3871, 52)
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

    // Retail bug: the strict comparison admits an index equal to the size.
    if (SelectionHeaders.size() < static_cast<unsigned int>(currentMap))
        return;

    update_game_vars(SelectionHeaders[currentMap]);

    if (campaignMode)
        gpGame->sSetup.turnDuration = 10;

    if (loadGameMode) {
        GameSelectionHeadersStruct& loaded = SelectionHeaders[currentMap];
        memcpy(gpGame->playerDead, loaded.m_saved.get_player_dead(),
               sizeof(loaded.m_saved.m_playerDead));
        memcpy(g_wasHuman, loaded.m_saved.get_was_human(),
               sizeof(loaded.m_saved.m_wasHuman));
    }
}

VA(0x00583890, 0x2B0)
DC_ADDRESS(0x139498, 0x23e)
MAC_ADDRESS(0x17b304, 0x200)
DC_LOC(3927, 83)
void TSingleSelectionWindow::MakeHeroFilter()
{
    THeroClass heroClass1;
    THeroClass heroClass2;
    CNetPlayerHandlerPlayer* pPlayer;
    int i;
    TTownType town;
    THeroID hero_id;

    if (saveGameMode)
        return;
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
//
// Evidence: Dreamcast loads 130 regular portraits (0x1350d4) but visits
// only 129 here (0x1397fe). DC also sweeps the sprite cache after releasing
// saveHeader. Chinese SoD 0x679280 ends after the saveHeader block.
VA(0x00583b40, 0x37D)
MAC_ADDRESS(0x17b504, 0x3a8)
DC_ADDRESS(0x1396d8, 0x348)
DC_LOC(4012, 60)
TSingleSelectionWindow::~TSingleSelectionWindow()
{
    int i;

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
    // Evidence: The portrait loop uses a signed bound.
    for (i = 0; i < int(kNumHeroPortraits) + 1; ++i) {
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

// Evidence: The implicit destructor releases the request vector. DC retains
// both the deleting wrapper at 0x1489f0 and the destructor at 0x148a28.
VA_COMPGEN(0x00583EC0, 0x21, SCALAR_DELETING_DTOR, CNewPlayerUpdateProc)  // dc 0x1489f0

VA_COMPGEN(0x00583ef0, 0x26, IMPLICIT_DTOR, CNewPlayerUpdateProc)

// Saved games display the cached map title. Ordinary scenarios use the
// filename. GetMapName supplies the complementary text.
VA(0x00583f20, 0xEF)
DC_ADDRESS(0x139a20, 0xe6)
MAC_ADDRESS(0x17b964, 0xe8)
OD_ADDRESS(0x6797d0, 0xdc)
DC_LOC(4074, 23)
const char* TSingleSelectionWindow::GetFileName(int which)
{
    if (which == -1) {
        return gpGame->sMapHeader.Name.c_str();
    }
    if (loadGameMode != 0 || saveGameMode != 0) {
        const char* mapName;
        if (SelectionHeaders.size() > 0
                && SelectionHeaders.size() > static_cast<unsigned int>(which))
            mapName = SelectionHeaders[which].m_title;
        else
            mapName = (*GameText)[GENERAL_TEXT_EMPTY];
        if (strlen(mapName) == 0)
            mapName = (*GameText)[GENERAL_TEXT_UNNAMED];
        return mapName;
    }
    return SelectionHeaders[which].m_setup.cFilename;
}

VA(0x00584010, 0xDF)
DC_ADDRESS(0x139b08, 0x10a)
MAC_ADDRESS(0x17ba4c, 0x108)
DC_LOC(4099, 21)
const char* TSingleSelectionWindow::GetMapName(int which)
{
    if (m_randomMapSelected != 0)
        return (*GameText)[GENERAL_TEXT_RANDOM_MAP_SCENARIO_NAME];
    if (which == -1)
        return gpGame->sSetup.cFilename;
    if (loadGameMode || saveGameMode)
        return SelectionHeaders[which].m_setup.cFilename;
    const char* mapName;
    if (which >= 0
            && SelectionHeaders.size() > static_cast<unsigned int>(which))
        mapName = SelectionHeaders[which].m_title;
    else
        mapName = (*GameText)[GENERAL_TEXT_EMPTY];
    if (strlen(mapName) == 0)
        mapName = (*GameText)[GENERAL_TEXT_UNNAMED];
    return mapName;
}

// Evidence: DC and Chinese 0x679a20 both copy the description before choosing
// between a combined victory message and a second copy.
DC_ADDRESS(0x139c14, 0x90)
MAC_ADDRESS(0x17bb54, 0xd0)
DC_LOC(4122, 12)
void GetVCText(VictoryConditionStruct* vc, char* sText)
{
    strcpy(sText, VictoryText[vc->Type + 1]);
    if (vc->Type != eVCNone && vc->AllowNormalVictory)
        sprintf(sText,
                DATA_COMPGEN(0x006837b4, vcOrFormat, "%s %s %s"),
                VictoryText[vc->Type + 1],
                (*GameText)[GENERAL_TEXT_OR], VictoryText[0]);
    else
        strcpy(sText, VictoryText[vc->Type + 1]);
}

DC_ADDRESS(0x139ca4, 0x28)
MAC_ADDRESS(0x17bc24, 0x3c)
DC_LOC(4136, 3)
void GetLCText(LossConditionStruct* lc, char* sText)
{
    strcpy(sText, LossText[lc->Type + 1]);
}

VA(0x005840f0, 0x45C)
DC_ADDRESS(0x139ccc, 0x62a)
MAC_ADDRESS(0x17bc60, 0x44c)
OD_ADDRESS(0x679b20, 0x429)
DC_LOC(4141, 74)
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
        422, 45, 324, 30, font::HEADING_HIGHLIGHT, font::LEFT_JUSTIFIED, -1);
    if (currentMap != -1
            && (loadGameMode != 0 || saveGameMode != 0 || m_randomMapMode != 0)) {
#if defined(HOMM3_TARGET_MAC)
        char tempText[100];
        FileTime& sTime = m_fileHeaders[currentMap].m_fileTime;
        sprintf(tempText,
                DATA_COMPGEN(0x006837c0, saveDateFormat,
                             "%d/%d/%d - %d:%02d"),
                sTime.month, sTime.day, sTime.year, sTime.hour, sTime.minute);
#else
        _FILETIME time;
        _SYSTEMTIME sTime;
        char tempText[100];
        FileTimeToLocalFileTime(&m_fileHeaders[currentMap].m_fileTime,
                                &time);
        FileTimeToSystemTime(&time, &sTime);
        sprintf(tempText,
                DATA_COMPGEN(0x006837c0, saveDateFormat,
                             "%d/%d/%d - %d:%02d"),
                sTime.wMonth, sTime.wDay, sTime.wYear, sTime.wHour, sTime.wMinute);
#endif
        smallFont->DrawBoundedString(tempText,
            gpWindowManager->screenBitmap, 422, 27, 278, 18, font::WHITE, font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    }
    smallFont->DrawBoundedString(cDifficulty[mp->iDifficulty],
        gpWindowManager->screenBitmap, 414, 454, 89, 48, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    char sTemp[256];
    sprintf(sTemp, DATA_COMPGEN(0x006831e4, percentFormat, "%d%%"),
            difficultyRating[gpGame->sSetup.difficulty]);
    smallFont->DrawBoundedString(sTemp,
        gpWindowManager->screenBitmap, 666, 454, 83, 48, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    if (chatShowing == 0) {
        char lcText[256];
        char vcText[256];
        GetVCText(vc, vcText);
        GetLCText(lc, lcText);
        smallFont->DrawBoundedString(vcText,
            gpWindowManager->screenBitmap, 456, 305, 288, 32, font::WHITE, font::VERT_CENTER_JUSTIFIED, -1);
        smallFont->DrawBoundedString(lcText,
            gpWindowManager->screenBitmap, 456, 364, 288, 32, font::WHITE, font::VERT_CENTER_JUSTIFIED, -1);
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

VA(0x00584550, 0x698)
DC_ADDRESS(0x13a380, 0xd84)
MAC_ADDRESS(0x17c0ac, 0x7b4)
DC_LOC(4239, 179)
int TSingleSelectionWindow::Update()
{
    NewSMapHeader* mp = &gpGame->sMapHeader;
    // Dead in retail (never used; SoD 3.1 /Od 0x67a060, unconfirmed in
    // Complete): this pointer to the game setup goes unused.
    //
    // Evidence: DC also names the pointer setup.
    SGameSetupOptions* setup = &gpGame->sSetup;
    VictoryConditionStruct* vc;
    LossConditionStruct* lc;
    int i;
    char temp[100];

    if (!receivedMaps) {
        if (!IsHost()) {
            smallFont->DrawBoundedString(
                (*GameText)[GENERAL_TEXT_RECEIVING_MAP_HEADERS], gpWindowManager->screenBitmap,
                433, 46, 210, 23, font::WHITE, font::VERT_CENTER_JUSTIFIED, -1);
            gpWindowManager->UpdateScreen();
        }
        return 1;
    }
    DrawBasicMapInfo();
    if (inScenarioOptions) {
        int rows = g_scenarioListVisibleRows;
        if (SelectionHeaders.size() < static_cast<unsigned int>(g_scenarioListVisibleRows))
            rows = SelectionHeaders.size();
        smallFont->DrawBoundedString(
            (*GameText)[GENERAL_TEXT_MAP_SIZES], gpWindowManager->screenBitmap,
            25, 52, 132, 32, font::PRIMARY_HIGHLIGHT, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        for (i = 0; i < rows; ++i) {
            int textColor;
            int y = i * 25 + 122;
            if (currentMap == i + currentIndex)
                textColor = font::WHITE_HIGHLIGHT;
            else
                textColor = font::WHITE;
            if (SelectionHeaders.size() > static_cast<unsigned int>(i + currentIndex)) {
                mp = &SelectionHeaders[i + currentIndex].m_header;
                vc = &mp->m_victoryCondition;
                lc = &mp->m_lossCondition;
                int frame;
                switch (mp->iVersion) {
                case MAP_FORMAT_RESTORATION_OF_ERATHIA:
                    frame = 0;
                    break;
                case MAP_FORMAT_ARMAGEDDONS_BLADE:
                    frame = 1;
                    break;
                case MAP_FORMAT_SHADOW_OF_DEATH:
                    frame = 2;
                    break;
                default:
                    frame = -1;
                    break;
                }
                // SoD 3.1 (replaced in Complete): a saved campaign shows the
                // map format's icon; English SoD 3.2 and Complete show its
                // campaign's version icon.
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
                sprintf(temp,
                        DATA_COMPGEN(0x00679dc8, mapPlayersFormat,
                                     "%d/%d"),
                        mp->numPlayers,
                        SelectionHeaders[i + currentIndex].m_header.maxNumHumanPlayers);
                smallFont->DrawBoundedString(
                    temp, gpWindowManager->screenBitmap,
                    26, y, 30, 25, font::TColor(textColor), font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                strcpy(temp,
                       mp->Size == MAP_DIMENSION_SMALL
                           ? (*GameText)[GENERAL_TEXT_MAP_SIZE_SMALL_ABBREVIATION]
                       : mp->Size == MAP_DIMENSION_MEDIUM
                           ? (*GameText)[GENERAL_TEXT_MAP_SIZE_MEDIUM_ABBREVIATION]
                       : mp->Size == MAP_DIMENSION_LARGE
                           ? (*GameText)[GENERAL_TEXT_MAP_SIZE_LARGE_ABBREVIATION]
                           : (*GameText)[GENERAL_TEXT_MAP_SIZE_EXTRA_LARGE_ABBREVIATION]);
                smallFont->DrawBoundedString(
                    temp, gpWindowManager->screenBitmap,
                    59, y, 30, 25, font::TColor(textColor), font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                if (frame >= 0)
                    m_versionIcon->Draw(0, frame, 0, 0,
                        m_versionIcon->GetWidth(), m_versionIcon->GetHeight(),
                        gpWindowManager->screenBitmap, 91, y + 1, false, true);
                smallFont->DrawBoundedString(
                    GetMapName(i + currentIndex),
                    gpWindowManager->screenBitmap,
                    125, y, 184, 25, font::TColor(textColor), font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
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
            58, 24, 334, 25, font::HEADING_HIGHLIGHT, font::CENTER_JUSTIFIED, -1);
        smallFont->DrawBoundedString(
            (*GameText)[GENERAL_TEXT_ADVANCED_OPTIONS_HELP], gpWindowManager->screenBitmap,
            58, 48, 334, 34, font::WHITE, font::CENTER_JUSTIFIED, -1);
        smallFont->DrawBoundedString(
            TurnDurations[gpGame->sSetup.turnDuration],
            gpWindowManager->screenBitmap, 256, 556, 134, 18, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        int nextColor = 0;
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
            58, 24, 334, 25, font::HEADING_HIGHLIGHT, font::CENTER_JUSTIFIED, -1);
        smallFont->DrawBoundedString(
            (*GameText)[GENERAL_TEXT_RANDOM_MAP_SETUP_HELP], gpWindowManager->screenBitmap,
            58, 48, 334, 34, font::WHITE, font::CENTER_JUSTIFIED, -1);
        updateRandomMapOptionWidgets();
    }
    gpWindowManager->UpdateScreen();
    return 1;
}

VA(0x00584bf0, 0x50)
DC_ADDRESS(0x13b104, 0x74)
MAC_ADDRESS(0x17c860, 0x90)
OD_ADDRESS(0x67a980, 0x7e)
DC_LOC(4420, 24)
void TSingleSelectionWindow::DoModal(bool fade)
{
    if ((loadGameMode == 0 && saveGameMode == 0)
            || (loadGameMode != 0 && IsMultiPlayer()))
        durationSlider->SetState(11);
    gpWindowManager->DoDialogDraw(this,
        heroWindow::HeroWindowHandler, ::Update, 0);
}

// Assign the joining player to the first free human seat.
DC_ADDRESS(0x13b178, 0xb4)
MAC_ADDRESS(0x17c8f0, 0xc0)
DC_LOC(4446, 22)
bool TSingleSelectionWindow::SetNewPlayerSlot(unsigned long dpid)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayer(dpid);
    if (!player)
        return false;
    NewSMapHeader* mp = &gpGame->sMapHeader;
    for (int i = 0; i < kNumPlayers; ++i) {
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
//
// Evidence: DC and Mac 0x17cb6c..0x17cd14 keep the return inside each seat search.
// The host chooses the header before writing playerPos.
VA(0x00584C40, 0x40D)
DC_ADDRESS(0x13b22c, 0x4d8)
MAC_ADDRESS(0x17c9b0, 0x384)
DC_LOC(4470, 148)
void TSingleSelectionWindow::SetHumanSlot()
{
    NewSMapHeader* mp;
    int i;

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
            int i;
            for (i = 0; i < kNumPlayers; ++i) {
                if (g_wasHuman[i]
                        && mp->PlayerSlotAttributes[i].CanBeHuman) {
                    int iFreePlayer = netPlayerHandler.GetUnassignedPlayerPos();
                    if (iFreePlayer == NO_NET_PLAYER)
                        break;
                    netPlayerHandler.m_humanPlayers[iFreePlayer].m_playerPos = i;
                }
            }
            for (i = 0; i < kNumPlayers; ++i) {
                if (mp->PlayerSlotAttributes[i].CanBeHuman
                        && !netPlayerHandler.GetPlayerInPos(i)) {
                    int iFreePlayer = netPlayerHandler.GetUnassignedPlayerPos();
                    if (iFreePlayer == NO_NET_PLAYER)
                        break;
                    netPlayerHandler.m_humanPlayers[iFreePlayer].m_playerPos = i;
                }
            }
        } else {
            int i;
            for (i = 0; i < kNumPlayers; ++i) {
                if (mp->PlayerSlotAttributes[i].CanBeHuman) {
                    int iFreePlayer = netPlayerHandler.GetUnassignedPlayerPos();
                    if (iFreePlayer == NO_NET_PLAYER)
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
//
// Evidence: Chinese SoD keeps this method at 0x67b050.
DC_ADDRESS(0x13b704, 0x7c)
MAC_ADDRESS(0x17cd34, 0xb4)
DC_LOC(4621, 23)
void TSingleSelectionWindow::OnSortMaps(int how)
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
//
// Evidence: Windows 0x5850c5 calls the vector sort at 0x590070. Its threshold of
// sixteen and median partition identify the library algorithm. Chinese
// 0x67b160 uses clear, push_back and IsHost. DC sorts indices with qsort.
// Mac 0x17cea0 calls the adjacent-swap helper 0x17cde8 on a pointer array.
VA(0x00585050, 0x2A8)
DC_ADDRESS(0x13b780, 0x27a)
MAC_ADDRESS(0x17cea0, 0x338)
DC_LOC(4646, 56)
void TSingleSelectionWindow::SortMaps(int how, bool sendSortMsg,
                                      bool bUpdate)
{
    int x;
    std::vector<GameSelectionHeadersStruct>& src = get_header_list();
    currentIndex = 0;
    currentMap = 0;
    switch (how) {
    case SORT_MAPS_BY_NAME:
        std::sort(src.begin(), src.end(),
                  f_alpha_compare(sortDirection, saveGameMode || loadGameMode));
        break;
    case SORT_MAPS_BY_PLAYERS:
        std::sort(src.begin(), src.end(),
                  f_number_compare(sortDirection));
        break;
    case SORT_MAPS_BY_VERSION:
        std::sort(src.begin(), src.end(),
                  f_version_compare(sortDirection, saveGameMode || loadGameMode));
        break;
    case SORT_MAPS_BY_SIZE:
        std::sort(src.begin(), src.end(),
                  f_size_compare(sortDirection));
        break;
    case SORT_MAPS_BY_VICTORY:
        std::sort(src.begin(), src.end(),
                  f_victory_compare(sortDirection));
        break;
    case SORT_MAPS_BY_LOSS:
        std::sort(src.begin(), src.end(),
                  f_loss_compare(sortDirection));
        break;
    }
    SelectionHeaders.clear();
    for (x = 0; x < src.size(); ++x) {
        if (filterSize == 0 || filterSize == src[x].m_header.Size) {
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
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
    }
}

VA(0x00585300, 0x1FA)
DC_ADDRESS(0x13b9fc, 0x262)
MAC_ADDRESS(0x17d1d8, 0x240)
DC_LOC(4704, 67)
void TSingleSelectionWindow::UpdateAllyEnemyFlags(bool update)
{
    long enemy_count = 0;
    long ally_count = 0;

    if (saveGameMode || (loadGameMode && !IsMultiPlayer()))
        return;

    if (!flagBack->IsSaved())
        flagBack->Save(456, 402);
    else if (update)
        flagBack->Restore(false);

    int playerPos = 0;
    CNetPlayerHandlerPlayer* player;
    // Evidence: Chinese 0x67b6e0 tests save mode again after restoring the background.
    if (saveGameMode) {
        playerPos = gpGame->GetLocalPlayerGamePos();
    } else {
        player = GetThisPlayer();
        if (!player)
            return;
        playerPos = player->m_playerPos;
    }

    for (int i = 0; i < kNumPlayers; ++i) {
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

VA(0x00585500, 0x889)
DC_ADDRESS(0x13bc60, 0x7d2)
MAC_ADDRESS(0x17d418, 0x708)
DC_LOC(4773, 225)
void TSingleSelectionWindow::SetCurrentMap(int map, bool bUpdate)
{
    if (map >= static_cast<int>(SelectionHeaders.size()))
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
                   DATA_COMPGEN(0x006603ec, saveExtensionDot, "."));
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
        for (int i = 0; i < kNumPlayers; ++i) {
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
    } else {
        if (saveGameMode) {
            UpdateGameVars();
            msg.id = MESSAGE_WIDGET;
            msg.codeY = WHICHMAP_ID;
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
            m_descriptionWidget->set_text(gpGame->sMapHeader.Description.c_str());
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
                           != MAP_FORMAT_ARMAGEDDONS_BLADE)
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
            DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        } else {
            widget* temp = GetWidget(SCENARIO_BACKGROUND_ID);
            if (temp->status & widget::WIDGET_ACTIVE) {
                temp->Draw();
                GetWidget(NEW_LOAD_SAVE_TEXT_ID)->Draw();
                DrawWindow(false, SMALL_FILTER_ID, ALL_FILTER_ID);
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
        for (int i = 0; i < kNumPlayers; ++i) {
            CNetPlayerHandlerPlayer* player =
                netPlayerHandler.GetPlayerInPos(i);
            if (!player)
                player = netPlayerHandler.GetCompPlayerInPos(i);
            player->m_handicap = gpGame->sSetup.handicap[i];
            widget* w = GetWidget(HANDICAP1_ID + i);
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
        SendPlayerPositions(NET_BROADCAST_DPID);
    }
}

MAC_ADDRESS(0x17db20, 0x1c)
std::vector<GameSelectionHeadersStruct>& TSingleSelectionWindow::get_header_list()
{
    if (m_randomMapMode)
        return m_randomMapHeaders;
    return m_fileHeaders;
}

VA(0x00585d90, 0x2C5)
DC_ADDRESS(0x13c434, 0x262)
MAC_ADDRESS(0x17db3c, 0x258)
DC_LOC(5000, 62)
void TSingleSelectionWindow::SetFilter(int size)
{
    std::vector<GameSelectionHeadersStruct>& src = get_header_list();
    filterSize = size;
    currentIndex = 0;
    currentMap = 0;
    SelectionHeaders.clear();
    for (int x = 0; x < src.size(); ++x) {
        if (filterSize == 0 || filterSize == src[x].m_header.Size) {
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
    fileSlider->SetResolution(SelectionHeaders.size() - (g_scenarioListVisibleRows - 1));
    SetCurrentMap(SelectionHeaders.size() > 0 ? 0 : -1, false);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
    if (gbRemoteOn != 0 && IsHost()) {
        CSetFilterMsg msg(size);
        TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
    }
}

VA(0x00586060, 0x79)
DC_ADDRESS(0x13c698, 0x8c)
MAC_ADDRESS(0x17dd94, 0xec)
DC_LOC(5064, 19)
void TSingleSelectionWindow::SetDifficultyHiLite()
{
    message msg;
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

DC_ADDRESS(0x13c724, 0x78)
MAC_ADDRESS(0x17de80, 0x60)
DC_LOC(5085, 12)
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
// The human count cannot fall below the number already seated.
//
// Evidence: Chinese 0x67c8a0 destroys the path, progress bar and request before
// StopMouseThread. Mac 0x17df38 and 0x17e114 test IsHuman and retain
// the independent team limits.
VA(0x005860E0, 0x4CC)
MAC_ADDRESS(0x17dee0, 0x428)
OD_ADDRESS(0x67c8a0, 0x4a6)
bool TSingleSelectionWindow::make_random_map(const char* name)
{
    int humanPlayerCount = m_humanPlayerCount;
    int humanTeamCount = m_humanTeamCount;
    int computerPlayerCount = m_computerPlayerCount;
    int computerTeamCount = m_computerTeamCount;

    if (humanPlayerCount == -1) {
        int j;
        int seated = 0;
        for (j = 0; j < kNumPlayers; ++j) {
            CNetPlayerHandlerPlayer* p = netPlayerHandler.GetPlayerInPos(j);
            if (p && p->IsHuman())
                ++seated;
        }
        humanPlayerCount = rand() % (kNumPlayers + 1 - seated) + seated;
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
            computerPlayerCount = rand() % (kNumPlayers + 1 - humanPlayerCount);
        if (computerPlayerCount + humanPlayerCount > kNumPlayers)
            computerPlayerCount = kNumPlayers - humanPlayerCount;
        if (computerPlayerCount == 0)
            computerTeamCount = 0;
        if (computerTeamCount == -1)
            computerTeamCount = rand() % computerPlayerCount + 1;
        if (computerTeamCount == 0)
            computerTeamCount = computerPlayerCount;
        // Retail bug: the clamp uses the human count for computer teams.
        if (computerTeamCount > computerPlayerCount)
            computerTeamCount = humanPlayerCount;
    }

    int waterContent = m_waterContent;
    // Weak, Normal and Strong (0, 1, 2) adjust the generator's default
    // by -1, 0 and +1. Random (-1) becomes -2 until the draw.
    int monsterStrength = m_monsterStrength - 1;
    if (monsterStrength == -2)
        monsterStrength = rand() % 3 - 1;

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

        for (int i = 0; i < kNumPlayers; ++i) {
            CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
            if (!player)
                player = netPlayerHandler.GetCompPlayerInPos(i);
            if (player->IsHuman())
                request.set_human(i);
            request.set_town(i, player->m_townType);
        }

        std::string path(DATA_COMPGEN(0x006837d4, randomMapsPrefix,
                                      "random_maps\\"));
        path += name;

        result = request.make_map(path.c_str(), &progress);
        progress.increment(1);
    }

    StopMouseThread();
    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);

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
MAC_ADDRESS(0x17e308, 0x5c)
void TSingleSelectionWindow::update_random_map()
{
    updateRandomMapOptionWidgets();
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    this->Update();
}

// Cycle through the allowed towns, including Conflux. The random choice
// between Conflux and Castle is always available.
//
// Evidence: DC keeps both helpers in newgame.cpp. The Windows alignment
// mask includes Conflux. Both Chinese jumps accept unsigned, and the
// previous town helper also admits unsigned char.
DC_ADDRESS(0x1037f8, 0x14)
MAC_ADDRESS(0x17e364, 0x30)
DC_LOC(355, 8)  // newgame.cpp
TTownType pick_prev_alignment(unsigned legal_alignments, TTownType type)
{
    do {
        type = static_cast<TTownType>(type - 1) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
        if (type < eTownNeutral)
            type = eTownConflux;
    } while (type != eTownNeutral && !((1 << type) & legal_alignments));
    return type;
}

DC_ADDRESS(0x10380c, 0x16)
MAC_ADDRESS(0x17e394, 0x30)
DC_LOC(368, 8)  // newgame.cpp
TTownType pick_next_alignment(unsigned legal_alignments, TTownType type)
{
    do {
        type = static_cast<TTownType>(type + 1) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
        if (type >= kNumTownTypes)
            type = eTownNeutral;
    } while (type != eTownNeutral && !((1 << type) & legal_alignments));
    return type;
}

// RanShow.def opens the list of maps saved in random_maps.
MAC_ADDRESS(0x17e3c4, 0x60)
void TSingleSelectionWindow::show_saved_random_maps()
{
    SetupScenarioOptions(true);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    this->Update();
}

// Only the host acts on local clicks. IsHost also covers offline games.
//
// Evidence: Chinese 0x67d100 uses the player record for both town picks and steps
// the bonus index twice to skip an unavailable choice. DC reads codeY
// directly in each switch.
VA(0x005865b0, 0x13EA)
DC_ADDRESS(0x13c79c, 0x22d4)
MAC_ADDRESS(0x17e644, 0xd5c)
DC_LOC(5100, 831)
int TSingleSelectionWindow::OnWidgetDeselect(message& msg,
                                              bool& bExitFlag,
                                              bool remoteClick)
{
    int r;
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
        case const_show_saved_random_maps: {
            CClickMsg netMsg(msg.codeY);
            TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
            break;
        }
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
        int i = msg.codeY - TOWN_LEFT1_ID;
        CNetPlayerHandlerPlayer* pThisPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pThisPlayer)
            pThisPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pThisPlayer) {
            pThisPlayer->m_heroIndex = DEFAULT_HERO_INDEX;
            TTownType townType = GetDisplayTown(i);
            unsigned short legal = gpGame->sMapHeader.PlayerSlotAttributes[i].legal_alignments;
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
        int i = msg.codeY - TOWN_RITE1_ID;
        CNetPlayerHandlerPlayer* pThisPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (!pThisPlayer)
            pThisPlayer = netPlayerHandler.GetCompPlayerInPos(i);
        if (pThisPlayer) {
            pThisPlayer->m_heroIndex = DEFAULT_HERO_INDEX;
            TTownType townType = GetDisplayTown(i);
            unsigned short legal = gpGame->sMapHeader.PlayerSlotAttributes[i].legal_alignments;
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
            int clickPos = msg.codeY - HERO_LEFT1_ID;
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
            int clickPos = msg.codeY - HERO_RITE1_ID;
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
            static_cast<signed char>(msg.codeY - EASY_ID);
        lastDiff = gpGame->sSetup.difficulty;
        SetDifficultyHiLite();
        SendSetupInfo(NET_BROADCAST_DPID);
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
        setup_random_map();
        updateRandomMapOptionWidgets();
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
        break;

    case const_create_map: {
        if (make_random_map(getRandomMapName().c_str()))
            NormalDialog((*GameText)[GENERAL_TEXT_RANDOM_MAP_CREATED],
                         NORMAL_DIALOG_DEFAULT);
        break;
    }

    case const_small_map:
        m_mapSize = MAP_DIMENSION_SMALL;
        update_random_map();
        break;
    case const_medium_map:
        m_mapSize = MAP_DIMENSION_MEDIUM;
        update_random_map();
        break;
    case const_large_map:
        m_mapSize = MAP_DIMENSION_LARGE;
        update_random_map();
        break;
    case const_huge_map:
        m_mapSize = MAP_DIMENSION_EXTRA_LARGE;
        update_random_map();
        break;
    case const_map_levels:
        m_mapLevels = 3 - m_mapLevels;  // toggle between one level and two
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
        m_humanPlayerCount = -1;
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
        m_humanTeamCount = -1;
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
        m_computerPlayerCount = -1;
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
        m_computerTeamCount = -1;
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
        m_monsterStrength = -1;
        update_random_map();
        break;
    case const_show_saved_random_maps:
        show_saved_random_maps();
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
        if (IsHost() || remoteClick) {
            int i = msg.codeY - HANDICAP1_ID;
            CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
            if (!player)
                player = netPlayerHandler.GetCompPlayerInPos(i);
            if (player) {
                player->m_handicap =
                    static_cast<signed char>((player->m_handicap + 1) % 3);
                widget* w = GetWidget(msg.codeY);
                if (w) {
                    int saveStatus = w->status;
                    w->status |= widget::WIDGET_ACTIVE;
                    w->send_message(widget::WIDGET_SET_TEXT,
                                    int(HandiText[player->m_handicap]));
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
            if (GameTime::ElapsedSince(clickTime) < 400) {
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
        int i = msg.codeY - RES_LEFT1_ID;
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
        int i = msg.codeY - RES_RITE1_ID;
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
    case ALL_FILTER_ID:
        SetFilter(0);
        break;

    }
    return 0;
}

// Choose a free slot among fifteen filenames or reuse the oldest one.
//
// Evidence: Chinese 0x67e7e0 clears each timestamp inside the name loop. VC6
// coalesces these stores before the loop in both Complete and English
// SoD 3.1 (0x5880e7).
VA(0x005879A0, 0x219)
MAC_ADDRESS(0x17e424, 0x220)
static std::string getRandomMapName()
{
    _finddata_t fileinfo;

    chdir(DATA_COMPGEN(0x006836ac, randomMapsDir, "random_maps"));
    long findHandle = _findfirst(DATA_COMPGEN(0x00683494, mapFileSpec, "*.h3m"),
                                 &fileinfo);
    if (findHandle == -1) {
        chdir(DATA_COMPGEN(0x006755a0, parentDirectory, ".."));
        return DATA_COMPGEN(0x006837f8, firstRandomMapName,
                            "random_map_1.h3m");
    }

    const int numNames = 15;
    char names[numNames][30];
    int times[numNames];
    int i;
    for (i = 0; i < numNames; ++i) {
        sprintf(names[i],
                DATA_COMPGEN(0x006837e4, randomMapNameFormat,
                             "random_map_%i.h3m"),
                i + 1);
        times[i] = 0;
    }

    do {
        for (i = 0; i < numNames; ++i) {
            if (strcmpi(names[i], fileinfo.name) == 0) {
                times[i] = fileinfo.time_write;
                break;
            }
        }
    } while (_findnext(findHandle, &fileinfo) == 0);

    chdir(DATA_COMPGEN(0x006755a0, parentDirectory, ".."));
    _findclose(findHandle);

    int which = 0;
    int oldest = times[0];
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
VA(0x00587bc0, 0x138)
DC_ADDRESS(0x13ea70, 0x150)
MAC_ADDRESS(0x17f3a0, 0x130)
OD_ADDRESS(0x67ea90, 0x142)
DC_LOC(5933, 41)
int TSingleSelectionWindow::ExitDialog(message& msg)
{
    if (!loadGameMode && !saveGameMode) {
        if (gbRemoteOn)
            pDPlay->SetNetMsgHandler(NULL);
    }

    if (gbRemoteOn && !saveGameMode) {
        CNetPlayerHandlerPlayer* player;
        chatMan.ClearChat();
        logFile.Log(DATA_COMPGEN(0x0068385c, exitLobbyLog,
            "Starting multiplayer game!!! Or maybe exiting??"));
        for (int i = 0; i < kNumPlayers; ++i) {
            player = netPlayerHandler.GetPlayerInPos(i);
            if (player)
                logFile.Log(DATA_COMPGEN(0x00683840, exitLobbySeatLog,
                                "Player[%d]=[%s],dpid=[%d]"),
                            i, player->sName, player->dpid);
        }
        player = GetThisPlayer();
        if (player)
            logFile.Log(DATA_COMPGEN(0x00683828, exitLobbySelfLog,
                            "THis player is at [%d]"),
                        player->m_playerPos);
        else
            logFile.Log(DATA_COMPGEN(0x0068380c, exitLobbyNoSelfLog,
                            "This player was not found"));
    }

    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = msg.codeY;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

// Save mode uses the popup handler. In the lobby, service the transfer
// jobs and poll one network message before processing the local input.
VA(0x00587d00, 0x624)
DC_ADDRESS(0x13ebc0, 0xb86)
MAC_ADDRESS(0x17f4d0, 0x6a8)
DC_LOC(5976, 318)
int TSingleSelectionWindow::WindowHandler(message& msg)
{
    // Dead in retail (never read; confirmed in Complete): the mouse
    // handler uses a different static of the same name.
    //
    // Evidence: DC retains both declarations. Windows stores them consecutively.
    DATA(0x0068346c) static int lastIMHoverID = -1;

    bool bExitFlag = false;
    PollSound();

    if (loadGameMode && notifyNoSaved) {
        notifyNoSaved = false;
        NormalDialog((*GameText)[GENERAL_TEXT_NO_SAVED_GAMES], NORMAL_DIALOG_DEFAULT);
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
            case KEYCODE_DELETE:
                OnDeleteFile();
                break;
            case KEYCODE_UP:
                if (!inScenarioOptions)
                    break;
                if (currentMap != 0 && !saveGameMode) {
                    int newMap = currentMap - 1;
                    if (newMap < currentIndex) {
                        currentIndex = newMap;
                        fileSlider->SetState(currentIndex);
                    }
                    DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                               heroWindow::MAX_WIDGET_ID);
                    SetCurrentMap(newMap, true);
                }
                break;
            case KEYCODE_DOWN:
                if (!inScenarioOptions)
                    break;
                if (currentMap < SelectionHeaders.size() - 1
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
            case KEYCODE_PAGE_UP:
                if (inScenarioOptions) {
                    int currentMapOff = currentMap - currentIndex;
                    int nextIndex = currentIndex - (g_scenarioListVisibleRows - 1);
                    if (nextIndex < 0)
                        nextIndex = 0;
                    currentIndex = nextIndex;
                    fileSlider->SetState(currentIndex);
                    DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                               heroWindow::MAX_WIDGET_ID);
                    SetCurrentMap(currentIndex + currentMapOff, true);
                }
                break;
            case KEYCODE_PAGE_DOWN:
                if (inScenarioOptions) {
                    int currentMapOff = currentMap - currentIndex;
                    int nextIndex = currentIndex + g_scenarioListVisibleRows - 1;
                    if (SelectionHeaders.size() <= static_cast<unsigned int>(g_scenarioListVisibleRows))
                        break;
                    if (nextIndex > SelectionHeaders.size() - g_scenarioListVisibleRows)
                        nextIndex = SelectionHeaders.size() - g_scenarioListVisibleRows;
                    currentIndex = nextIndex;
                    fileSlider->SetState(currentIndex);
                    DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                               heroWindow::MAX_WIDGET_ID);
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
            DATA(0x00683470) static int lastIMHoverID = -1;
            int iHoverID = findWidget(msg.mouseX, msg.mouseY);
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
                    if (lastIMHoverID != -1) {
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
                    if (lastIMHoverID != -1) {
                        w = GetWidget(lastIMHoverID);
                        w->send_message(
                            widget::WIDGET_CLEAR_STATUS, widget::WIDGET_HIGHLIGHTED);
                        DrawHeroAdvancedOption(lastIMHoverID - HERO_POSITION_1_ID, true, -1);
                        lastIMHoverID = -1;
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

// Evidence: Chinese 0x67f5e0 keeps the ordinary definition after WindowHandler.
DC_ADDRESS(0x13f748, 0x28)
MAC_ADDRESS(0x17fb78, 0x2c)
DC_LOC(6296, 3)
int TSingleSelectionWindow::GetThisPlayerGamePos()
{
    return netPlayerHandler.GetGamePos(gsThisNetPlayerInfo.dpid);
}

VA(0x00588330, 0x462)
DC_ADDRESS(0x13f770, 0x602)
MAC_ADDRESS(0x17fba4, 0x44c)
DC_LOC(6301, 140)
void TSingleSelectionWindow::UpdatePlayerPositions(bool updateCurPlayer)
{
    giNumHumanPlayers = 0;
    int i;
    for (i = 0; i < kNumPlayers; ++i) {
        gpGame->player[i].isLocal = false;
        gpGame->player[i].isHuman = false;
    }

    if (IsMultiPlayer()) {
        CNetPlayerHandlerPlayer* pPlayer;
        for (int i = 0; i < kNumPlayers; ++i) {
            pPlayer = netPlayerHandler.GetPlayerInPos(i);
            if (!pPlayer)
                pPlayer = netPlayerHandler.GetCompPlayerInPos(i);
            if (pPlayer && pPlayer->IsHuman()) {
                // Evidence: Chinese 0x67f610 calls IsHuman at +0xcc and again at +0xdd.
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
                    static_cast<signed char>(pPlayer->m_startBonusIndex);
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
                // Evidence: Chinese 0x67f610 also rechecks the mode at +0x3ea.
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

VA(0x005887a0, 0x9ED)
DC_ADDRESS(0x13fd74, 0x6a0)
MAC_ADDRESS(0x17fff0, 0x7e0)
DC_LOC(6443, 204)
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
        if (gbNoCDRom) {
            RemoteCleanup();
            NormalDialog((*GameText)[GENERAL_TEXT_HOST_LEFT_GAME_CD_REQUIRED],
                         NORMAL_DIALOG_DEFAULT);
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
    }

    DestroyMsg(pNetMsg);
    return false;
}

VA_COMPGEN(0x00589200, 0x21, SCALAR_DELETING_DTOR, CHostWaitDlg)  // dc 0x147828

VA_COMPGEN(0x00589230, 0x5, IMPLICIT_DTOR, CHostWaitDlg)  // dc 0x147860
MAC_COMPGEN_ADDRESS(0x1807d0, 0x60, IMPLICIT_DTOR, CHostWaitDlg)

// The reply echoes the original time in a separate message type.
VA(0x005894D0, 0x40)
DC_ADDRESS(0x140414, 0x3c)
MAC_ADDRESS(0x180844, 0x5c)
DC_LOC(6649, 4)
void TSingleSelectionWindow::OnPingMsg(CNetMsg* pNetMsg)
{
    CPingMsg* pMsg = static_cast<CPingMsg*>(pNetMsg);
    TransmitRemoteDataDPID(
        &CPingResponseMsg(pMsg->m_pingTime, RS_SETUP_PING_RESPONSE),
        pMsg->m_dpidFrom, false, true);
}

VA(0x00589510, 0xA3)
DC_ADDRESS(0x140450, 0xb8)
MAC_ADDRESS(0x1808a0, 0x8c)
DC_LOC(6655, 7)
void TSingleSelectionWindow::OnPingResponseMsg(CNetMsg* pNetMsg, bool inPopup)
{
    char sTemp[0x100];
    CPingResponseMsg* pMsg = static_cast<CPingResponseMsg*>(pNetMsg);
    sprintf(sTemp, (*GameText)[GENERAL_TEXT_CHAT_PING_RESULT_FORMAT],
            GameTime::ElapsedSince(pMsg->m_pingTime));
    ReceiveChat(pMsg->m_dpidFrom, sTemp, inPopup);
}

DC_ADDRESS(0x140508, 0x46)
MAC_ADDRESS(0x18092c, 0x84)
DC_LOC(6664, 11)
bool TSingleSelectionWindow::OnMapHeaderRequestMsg(CNetMsg* pNetMsg)
{
    CMapHeaderRequestMsg* pMsg = static_cast<CMapHeaderRequestMsg*>(pNetMsg);
    pNewPlayerUpdateMan->HeaderRequested(pNetMsg->m_dpidFrom,
                                         pMsg->m_randomMapList, pMsg->m_nbr);
    logFile.Log(DATA_COMPGEN(0x0068388c, headerRequestedLog,
                    "Header requested [%d] [%d] [%d]"),
                 pNetMsg->m_dpidFrom, pMsg->m_randomMapList, pMsg->m_nbr);
    return true;
}

DC_ADDRESS(0x140550, 0x38)
MAC_ADDRESS(0x1809f0, 0x68)
DC_LOC(6677, 10)
bool TSingleSelectionWindow::OnHeaderConfirmMsg(CNetMsg* pNetMsg)
{
    pNewPlayerUpdateMan->HeaderConfirmed(pNetMsg->m_dpidFrom);
    logFile.Log(DATA_COMPGEN(0x006838c0, headerConfirmedLog,
                    "Header confirmed [%d]"), pNetMsg->m_dpidFrom);
    return true;
}

VA(0x005895C0, 0x14F)
DC_ADDRESS(0x140588, 0x82)
MAC_ADDRESS(0x180a58, 0x14c)
OD_ADDRESS(0x680b30, 0x11f)
DC_LOC(6689, 18)
bool TSingleSelectionWindow::CheckMissingHeaders(unsigned long dpidHost)
{
    bool missing = false;
    int i;
    for (i = 0; i < m_fileHeaders.size(); ++i) {
        if (m_fileHeaders[i].m_setup.bThisFileInitialized == 0) {
            CMapHeaderRequestMsg msg(false, i);
            TransmitRemoteDataDPID(&msg, dpidHost, false, true);
            logFile.Log(DATA_COMPGEN(0x006838d8, missingHeaderLog,
                            "Missing Header [%d]"),
                        i);
            missing = true;
        }
    }
    for (i = 0; i < m_randomMapHeaders.size(); ++i) {
        if (m_randomMapHeaders[i].m_setup.bThisFileInitialized == 0) {
            CMapHeaderRequestMsg msg(true, i);
            TransmitRemoteDataDPID(&msg, dpidHost, false, true);
            logFile.Log(DATA_COMPGEN(0x006838d8, missingHeaderLog,
                            "Missing Header [%d]"),
                        i);
            missing = true;
        }
    }
    return missing;
}

DC_ADDRESS(0x14060c, 0x56)
MAC_ADDRESS(0x180ba4, 0x80)
DC_LOC(6709, 11)
bool TSingleSelectionWindow::OnReqHeaderConfirmMsg(CNetMsg* pNetMsg)
{
    if (!CheckMissingHeaders(pNetMsg->m_dpidFrom)) {
        logFile.Log(DATA_COMPGEN(0x006838ac, noMissingHeadersLog,
                        "No Missing Headers"));
        TransmitRemoteDataDPID(&CHeaderConfirmMsg(), pNetMsg->m_dpidFrom,
                               false, true);
    }
    return true;
}

// Reuse a local map only when its timestamp matches. Otherwise request
// the header from the sender.
//
// Evidence: DC always returns success. Mac 0x180c48..0x180c64 joins both guard
// tests and the two transfer paths meet at 0x18125c. Separate returns
// change the Windows register saves.
VA(0x00589710, 0x40F)
DC_ADDRESS(0x140664, 0xa)
MAC_ADDRESS(0x180c24, 0x668)
DC_LOC(6723, 48)
bool TSingleSelectionWindow::OnMapFileNameMsg(CNetMsg* pNetMsg)
{
    CMapFileNameMsg* mapFileNameMsg = static_cast<CMapFileNameMsg*>(pNetMsg);
    if (m_fileHeaders.size() == 0 || !receivingMaps)
        return true;
#if defined(HOMM3_TARGET_MAC)
    // Evidence: Mac 0x180c68 opens through the fork adapter. The shared directory
    // getter still represents the native pointer cell as a pathname.
    MacFileAdapter file;
    if (file.open(static_cast<const MacDirectoryAdapter*>(
                      static_cast<const void*>(get_file_directory())),
                  mapFileNameMsg->m_mapFileName, 0, 0, false) == 0)
#else
    change_to_file_directory();
    if (access(mapFileNameMsg->m_mapFileName, 0) == 0)
#endif
    {
#if !defined(HOMM3_TARGET_MAC)
        chdir("..");
#endif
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
#if !defined(HOMM3_TARGET_MAC)
        chdir("..");
#endif
        CMapHeaderRequestMsg msg(mapFileNameMsg->m_randomMapList, mapFileNameMsg->m_nbr);
        TransmitRemoteDataDPID(&msg, mapFileNameMsg->m_dpidFrom, false, true);
    }
    return true;
}

// Evidence: Chinese 0x681020 and Mac retain this ordinary helper between handlers.
DC_ADDRESS(0x140670, 0x7c)
MAC_ADDRESS(0x18128c, 0x50)
DC_LOC(6773, 3)
void UpdateTurnDuration()
{
    g_turnDuration.SetDuration(
        g_turnDurationMinutes[gpGame->sSetup.turnDuration] * 60 * 1000);
}

// Preserve the month and week settings across loading the transferred save.
VA(0x00589b20, 0x13C)
DC_ADDRESS(0x1406ec, 0x1ac)
MAC_ADDRESS(0x1812dc, 0x168)
OD_ADDRESS(0x681070, 0x14f)
DC_LOC(6778, 56)
bool TSingleSelectionWindow::OnGameTransmitInitMsg(CNetMsg* pNetMsg)
{
    ShowProgressBar();
    CGameTransmitInitMsg* pMsg =
        static_cast<CGameTransmitInitMsg*>(pNetMsg);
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

    // Save an initial snapshot for later difference transfers.
    gpGame->LoadGame(gConfig.cCurRemoteReceive, 0, 1);
    gpGame->SaveGame(
        DATA_COMPGEN(0x00660410, remoteOriginalSaveName, "orig.dat"),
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

VA(0x00589C60, 0xCE)
DC_ADDRESS(0x140898, 0x13a)
MAC_ADDRESS(0x181444, 0x108)
OD_ADDRESS(0x681220, 0x12e)
DC_LOC(6837, 17)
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
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
    return true;
}

// SoD 3.1 (replaced in Complete): the 1.4/3.2/4.0 group is later; the
// Chinese build and English SoD 3.1 accept just 1.3 with 3.1.
VA(0x00589D30, 0x265)
DC_ADDRESS(0x1409d4, 0xa0)
MAC_ADDRESS(0x18154c, 0x148)
DC_LOC(6861, 21)
bool TSingleSelectionWindow::IsVersionCompatible(const char* otherVersion)
{
    if (stricmp(gameVersion,
                 DATA_COMPGEN(0x00683900, defaultRemoteVersion, "1.0"))
            < 0)
        return true;
    int cmp = stricmp(gameVersion, otherVersion);
    if (cmp == 0)
        return true;
    if (strcmp(gameVersion,
               DATA_COMPGEN(0x006838fc, versionComplete14, "1.4")) == 0
            || strcmp(gameVersion,
                      DATA_COMPGEN(0x006838f8, versionComplete32, "3.2"))
                == 0
            || strcmp(gameVersion,
                      DATA_COMPGEN(0x006838f4, versionComplete40, "4.0"))
                == 0) {
        if (strcmp(otherVersion, "1.4") == 0
                || strcmp(otherVersion, "3.2") == 0
                || strcmp(otherVersion, "4.0") == 0)
            return true;
    }
    if (strcmp(gameVersion,
               DATA_COMPGEN(0x006838f0, versionClassic13, "1.3")) == 0
            || strcmp(gameVersion,
                      DATA_COMPGEN(0x006838ec, versionClassic31, "3.1"))
                == 0) {
        if (strcmp(otherVersion, "1.3") == 0
                || strcmp(otherVersion, "3.1") == 0)
            return true;
    }
    return false;
}

// The host checks versions before adding the player and starting the
// header transfer. Only the advanced panel assigns a specific free seat.
//
// Evidence: Chinese 0x681490 constructs CBadVersionMsg inside the reply. Mac
// 0x1818a8 uses the broadcast DPID here. The other calls with a literal zero
// keep that value on Mac.
VA(0x00589FA0, 0x2D9)
DC_ADDRESS(0x140a74, 0x214)
MAC_ADDRESS(0x181694, 0x268)
DC_LOC(6884, 51)
bool TSingleSelectionWindow::OnNewPlayerMsg(CNetMsg* pNetMsg)
{
    CNewPlayerMsg* pMsg = static_cast<CNewPlayerMsg*>(pNetMsg);
    logFile.Log(DATA_COMPGEN(0x0068392c, onNewPlayerLog,
                             "OnNewPlayerMsg (%d)"),
                pMsg->m_playerInfo.dpid);
    if (IsHost()) {
        if (!IsVersionCompatible(pMsg->m_version)) {
            logFile.Log(
                DATA_COMPGEN(0x00683904, incompatibleVersionLog,
                             "New Player has incompatible version #%s"),
                pMsg->m_version);
            TransmitRemoteDataDPID(
                &CBadVersionMsg(gameVersion,
                    (*GameText)[GENERAL_TEXT_NETWORK_VERSION_MISMATCH_FORMAT]),
                pNetMsg->m_dpidFrom, false, true);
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
                DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                           heroWindow::MAX_WIDGET_ID);
                this->Update();
            }
        } else {
            SetHumanSlot();
        }
        SendPlayerPositions(NET_BROADCAST_DPID);
    }
#if defined(HOMM3_TARGET_MAC)
    MakeHeroFilter();
#endif
    chatMan.PlayerEnterMsg((*GameText)[GENERAL_TEXT_PLAYER_ENTERS_GAME_FORMAT],
                           pMsg->m_playerInfo.sName);
    DisplayChat();
    return true;
}

// Evidence: DC keeps a CNetPlayerInfo pointer while the player leaves the roster.
DC_ADDRESS(0x140c88, 0xc6)
MAC_ADDRESS(0x181910, 0x12c)
DC_LOC(6937, 29)
bool TSingleSelectionWindow::OnPlayerDroppedMsg(CNetMsg* pNetMsg)
{
    CNetPlayerInfo* pPlayer = netPlayerHandler.GetPlayer(pNetMsg->m_dpidFrom);
    remove_player(pNetMsg->m_dpidFrom);
    pNewPlayerUpdateMan->PlayerDropped(pNetMsg->m_dpidFrom);
    if (pPlayer)
        chatMan.PlayerDropMsg((*GameText)[GENERAL_TEXT_PLAYER_LEFT_GAME_FORMAT], pPlayer->sName);
    UpdateNameLists();
    DisplayChat();
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    this->Update();
    return true;
}

// The game ignores the receive result and resets the setup data.
//
// Evidence: Chinese 0x681980 and Mac 0x181a84 call receive and immediately enter
// SetupOrigData. Complete retains the message destructor at 0x58a300.
DC_ADDRESS(0x140d50, 0x22)
MAC_ADDRESS(0x181a3c, 0xac)
DC_LOC(6968, 10)
bool TSingleSelectionWindow::OnNewMapHeaderInfo(CNetMsg* pNetMsg)
{
    CNewMapHeaderInfoMsg pMsg;
    pMsg.receive(pNetMsg);
    gpGame->SetupOrigData();
    return true;
}

DC_ADDRESS(0x140d74, 0x48)
MAC_ADDRESS(0x181bac, 0xc4)
DC_LOC(6980, 8)
bool TSingleSelectionWindow::SendPlayerPositions(
    unsigned long dpidTo)
{
    CUpdatePlayerPosMsg msg(netPlayerHandler.m_humanPlayers,
                            netPlayerHandler.m_computerPlayers);
    TransmitRemoteDataDPID(&msg, dpidTo, true, true);
    return true;
}

// Send the selected mode and all eight random map options with the setup.
DC_ADDRESS(0x140ee4, 0x40)
MAC_ADDRESS(0x181c70, 0x110)
DC_LOC(7009, 6)
bool TSingleSelectionWindow::SendSetupInfo(
    unsigned long dpid)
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

VA_COMPGEN(0x0058A300, 0x13F, IMPLICIT_DTOR, CNewMapHeaderInfoMsg)

// Reject incompatible sender versions before starting the header transfer.
// The short message form has no version string, so it uses "1.0".
// Only the file rows need their received flags cleared before the transfer.
VA(0x0058A440, 0x33E)
DC_ADDRESS(0x140f24, 0x1f8)
MAC_ADDRESS(0x181d80, 0x14c)
OD_ADDRESS(0x681d00, 0x1da)
DC_LOC(7017, 58)
bool TSingleSelectionWindow::OnGameHeaderInfoInitMsg(CNetMsg* pNetMsg)
{
    CGameHeaderInfoInitMsgEx* pMsg =
        static_cast<CGameHeaderInfoInitMsgEx*>(pNetMsg);
    const char* hostVersion =
        DATA_COMPGEN(0x00683900, defaultRemoteVersion, "1.0");
    if (pMsg->m_size == sizeof(CGameHeaderInfoInitMsgEx))
        hostVersion = pMsg->m_version;
    if (!IsVersionCompatible(hostVersion)) {
        CBadVersionMsg badMsg(hostVersion, (*GameText)[GENERAL_TEXT_NETWORK_VERSION_MISMATCH_FORMAT]);
        OnBadVersionMsg(&badMsg);
        return false;
    }
    receivedMaps = false;
    receivingMaps = true;
    int count = pMsg->m_numMaps;
    loadGameMode = pMsg->m_loadGameMode;
    m_fileHeaders.clear();
    m_fileHeaders.resize(count);
    SelectionHeaders.clear();
    SelectionHeaders.resize(count);
    for (int i = 0; i < count; ++i)
        m_fileHeaders[i].m_setup.bThisFileInitialized = 0;
    return true;
}

VA(0x0058A780, 0x2BA)
MAC_ADDRESS(0x181ecc, 0x98)
OD_ADDRESS(0x681f50, 0x14d)
void TSingleSelectionWindow::receive_map_list(CNetMsg* netMsg)
{
    t_random_map_list_msg* msg =
        static_cast<t_random_map_list_msg*>(netMsg);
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

VA(0x0058AA40, 0x3AE)
DC_ADDRESS(0x14111c, 0x1e0)
MAC_ADDRESS(0x181f64, 0x590)
OD_ADDRESS(0x6820f0, 0x192)
DC_LOC(7077, 15)
bool TSingleSelectionWindow::OnGameHeaderInfoMsg(CNetMsg* pNetMsg)
{
    CGameHeaderInfoMsg pMsg;
    pMsg.receive(pNetMsg);
    logFile.Log(DATA_COMPGEN(0x00683940, recvGameHeaderLog,
                             "Rec'd game header [%d]"),
                pMsg.m_nbr);
    if (pMsg.m_randomMapList) {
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

DC_ADDRESS(0x1412fc, 0xc8)
MAC_ADDRESS(0x1824f4, 0xd0)
DC_LOC(7094, 22)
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
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    this->Update();
    return true;
}

DC_ADDRESS(0x1413c4, 0x4a)
MAC_ADDRESS(0x1825c4, 0x68)
DC_LOC(7118, 11)
bool TSingleSelectionWindow::OnScrollMsg(CNetMsg* pNetMsg)
{
    CScrollMsg* pMsg = static_cast<CScrollMsg*>(pNetMsg);
    currentIndex = pMsg->m_currentIndex;
    fileSlider->SetState(currentIndex);
    SetCurrentMap(pMsg->m_currentMap, true);
    return true;
}

VA(0x0058ADF0, 0x1A)
DC_ADDRESS(0x141410, 0x38)
MAC_ADDRESS(0x18262c, 0x40)
OD_ADDRESS(0x6824c0, 0x33)
DC_LOC(7131, 6)
bool TSingleSelectionWindow::IsHost()
{
    if (!gbRemoteOn)
        return true;
    return pDPlay->IsHost();
}

// Evidence: DC and Chinese 0x682500 preserve this empty callback.
DC_ADDRESS(0x141448, 0x8)
DC_LOC(7139, 2)
void TSingleSelectionWindow::OnNameSlider(int newIndex)
{
}

DC_ADDRESS(0x141450, 0x68)
MAC_ADDRESS(0x18266c, 0x38)
DC_LOC(7143, 4)
void TSingleSelectionWindow::OnChatWindowSlider(int newIndex)
{
    chatMan.SetPosition(newIndex);
    DisplayChat();
}

DC_ADDRESS(0x1414b8, 0x2a)
MAC_ADDRESS(0x1826a4, 0x2c)
DC_LOC(7149, 5)
void TSingleSelectionWindow::OnFileMenuSlider(int newIndex)
{
    currentIndex = newIndex;
    SetCurrentMap(currentMap, true);
}

DC_ADDRESS(0x1414e4, 0xc4)
MAC_ADDRESS(0x1826d0, 0xa0)
DC_LOC(7156, 20)
void TSingleSelectionWindow::OnDurationSlider(int newIndex)
{
    // Dead in retail (never used; SoD 3.1 /Od 0x6825b0, unconfirmed in
    // Complete): the redraw no longer takes a message.
    //
    // Evidence: Dreamcast passes msg to Update(message&).
    message msg;
    durationIndex = newIndex;
    gpGame->sSetup.turnDuration = static_cast<signed char>(durationIndex);
    if (gbRemoteOn && IsHost())
        SendSetupInfo(NET_BROADCAST_DPID);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
}

// A ping bypasses the local echo and guaranteed chat delivery.
DC_ADDRESS(0x1415a8, 0xf4)
MAC_ADDRESS(0x182770, 0x138)
DC_LOC(7178, 32)
void TSingleSelectionWindow::SendChat(
    unsigned long dpid, const char* cChat)
{
    if (stricmp(cChat,
                 (*GameText)[GENERAL_TEXT_CHAT_PING_COMMAND]) == 0) {
        TransmitRemoteDataDPID(&CPingMsg(GameTime::Get(), RS_SETUP_PING),
                               dpid, false, false);
        return;
    }

    chatMan.AddChat(DATA_COMPGEN(0x00682ab4, chatPlayerLineFormat, "%s: %s"),
                    gsThisNetPlayerInfo.sName, cChat);
    DisplayChat();
    CChatMsg msg(cChat);
    TransmitRemoteDataDPID(&msg, dpid, false, true);
}

VA(0x0058AE10, 0x63)
DC_ADDRESS(0x14169c, 0x56)
MAC_ADDRESS(0x1828a8, 0x74)
OD_ADDRESS(0x682740, 0x63)
DC_LOC(7212, 12)
void TSingleSelectionWindow::ReceiveChat(
    unsigned long dpid, char* cChat, bool inPopup)
{
    CNetPlayerInfo* pPlayer = netPlayerHandler.GetPlayer(dpid);
    if (!pPlayer)
        return;
    chatMan.AddChat(
            DATA_COMPGEN(0x00682ab4, chatPlayerLineFormat, "%s: %s"),
            pPlayer->sName, cChat);
    if (!inPopup)
        DisplayChat();
}

VA(0x0058AE80, 0x93)
DC_ADDRESS(0x1416f4, 0x12e)
MAC_ADDRESS(0x18291c, 0x104)
OD_ADDRESS(0x6827c0, 0x110)
DC_LOC(7226, 17)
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

VA(0x0058AF20, 0x182)
DC_ADDRESS(0x141824, 0x146)
MAC_ADDRESS(0x182a20, 0x118)
DC_LOC(7245, 51)
void TSingleSelectionWindow::GetHeroFace(int which, CNetPlayerHandlerPlayer* pPlayer)
{
    int currFace = pPlayer->m_heroIndex;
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

DC_ADDRESS(0x14196c, 0xa8)
MAC_ADDRESS(0x182b38, 0xdc)
DC_LOC(7298, 23)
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

// Hot-seat games always use the first human player in the roster.
// Network games identify the local player by DirectPlay ID.
//
// Evidence: DC puts the hot-seat return in its own scope and stores
// pPlayer only on the network path. Removing the scope changes the
// OnPingMsg call in HandleNetMsg.
DC_ADDRESS(0x141a14, 0x60)
MAC_ADDRESS(0x182c14, 0x44)
DC_LOC(7323, 12)
CNetPlayerHandlerPlayer* TSingleSelectionWindow::GetThisPlayer()
{
    CNetPlayerHandlerPlayer* pPlayer;
    if (iMPNetProtocol == MP_HOTSEAT) {
        return &netPlayerHandler.m_humanPlayers[0];
    }
    pPlayer = netPlayerHandler.GetPlayer(gsThisNetPlayerInfo.dpid);
    return pPlayer;
}

VA(0x0058B0B0, 0x67)
DC_ADDRESS(0x141a74, 0x7c)
MAC_ADDRESS(0x182c58, 0x94)
OD_ADDRESS(0x682c00, 0x70)
DC_LOC(7337, 17)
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

DC_ADDRESS(0x141af0, 0xa8)
MAC_ADDRESS(0x182cec, 0x8c)
DC_LOC(7356, 18)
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

VA(0x0058B120, 0x3E8)
DC_ADDRESS(0x141b98, 0x1c4)
MAC_ADDRESS(0x182d78, 0x218)
DC_LOC(7377, 38)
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
    for (int i = 0; i < kNumPlayers; ++i) {
        CNetPlayerHandlerPlayer* player = &netPlayerHandler.m_humanPlayers[i];
        if (player->IsHuman() && player->dpid != gsThisNetPlayerInfo.dpid)
            pNewPlayerUpdateMan->NewPlayer(player->dpid);
    }
    UpdateMainWindow();
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
    return true;
}

VA(0x0058B510, 0x10D)
DC_ADDRESS(0x141d5c, 0x13e)
MAC_ADDRESS(0x182f90, 0x140)
DC_LOC(7417, 36)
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
        sprintf(sOut, (*GameText)[GENERAL_TEXT_NEW_HOST_FORMAT], pPlayer->sName);
    else
        sprintf(sOut, (*GameText)[GENERAL_TEXT_NEW_HOST_FORMAT],
                DATA_COMPGEN(0x00683958, unknownHostName, "????????????"));
    chatMan.SystemMsg(sOut);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
}

VA(0x0058B620, 0x16F)
DC_ADDRESS(0x141e9c, 0x18c)
MAC_ADDRESS(0x1830d0, 0x154)
DC_LOC(7455, 55)
void TSingleSelectionWindow::OnNameClick(int pos)
{
    if (IsMultiPlayer())
        return;
    SetFocus(-1);
    CNetPlayerHandlerPlayer* player = GetThisPlayer();
    if (player->m_playerPos == pos) {
        textWidget* w = static_cast<textWidget*>(GetWidget(pos + PLAYER_NAME_EDIT_1));
        int colorPos = CalcPosition(pos);
        if (w) {
            Panels[pos]->Draw(w->x - 57, w->y - (128 + colorPos * 50),
                              w->width, w->height,
                              gpWindowManager->screenBitmap, 57,
                              128 + colorPos * 50, true);
            w->SetText(player->sName);
            w->show();
            w = static_cast<textWidget*>(GetWidget(pos + HERO_SETTING_1_ID));
            if (w)
                w->hide();
            w->SetText(player->sName);
            SetFocus(pos + PLAYER_NAME_EDIT_1);
        }
    }
}

// In multiplayer the host cycles the roster. A single player swaps
// seats through the setup array.
VA(0x0058B790, 0x2A3)
DC_ADDRESS(0x142028, 0x180)
MAC_ADDRESS(0x183224, 0x150)
DC_LOC(7512, 77)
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
                SendPlayerPositions(NET_BROADCAST_DPID);
                CheckFaces();
                SendPlayerFaces();
            }
        }
    } else {
        SetFocus(-1);
        CNetPlayerHandlerPlayer* player = GetThisPlayer();
        if (mp->PlayerSlotAttributes[pos].CanBeHuman) {
            if (player->m_playerPos == pos) {
                // Evidence: Chinese 0x68336f also leaves the same-seat arm empty.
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

// Merge human seats by network ID, then copy the entire computer roster.
// Defer redrawing the options until the header transfer is complete.
VA(0x0058BA40, 0x175)
DC_ADDRESS(0x1421a8, 0x38c)
MAC_ADDRESS(0x183374, 0x1c8)
DC_LOC(7591, 71)
void TSingleSelectionWindow::OnUpdatePlayerPosMsg(CNetMsg* pNetMsg)
{
    CUpdatePlayerPosMsg* pMsg = static_cast<CUpdatePlayerPosMsg*>(pNetMsg);
    int i;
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
                widget::WIDGET_SET_TEXT, int(HandiText[pPlayer->m_handicap]));
        }
    }
    if (!receivingMaps) {
        MakeHeroFilter();
        UpdateAllyEnemyFlags(false);
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
    }
}

VA(0x0058BBC0, 0xAC)
DC_ADDRESS(0x142534, 0xbc)
MAC_ADDRESS(0x18353c, 0x9c)
OD_ADDRESS(0x6836d0, 0x88)
DC_LOC(7665, 15)
void TSingleSelectionWindow::CheckFaces()
{
    CNetPlayerHandlerPlayer* pPlayer;
    for (int i = kNumPlayers - 1; i >= 0; --i) {
        pPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (pPlayer && pPlayer->m_heroIndex != DEFAULT_HERO_INDEX) {
            if (netPlayerHandler.IsFaceTaken(pPlayer->m_availableHeroes[pPlayer->m_heroIndex], i))
                GetHeroFace(1, pPlayer);
        }
    }
}

VA(0x0058BC70, 0x66)
DC_ADDRESS(0x1425f0, 0x84)
MAC_ADDRESS(0x1835d8, 0xc0)
OD_ADDRESS(0x683780, 0x82)
DC_LOC(7682, 14)
void TSingleSelectionWindow::SendPlayerFaces()
{
    CNetPlayerHandlerPlayer* pPlayer;
    for (int i = 1; i < kNumPlayers; ++i) {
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
VA(0x0058BCE0, 0x5AF)
DC_ADDRESS(0x142674, 0x1fc)
MAC_ADDRESS(0x183698, 0x51c)
DC_LOC(7698, 55)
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
        if (GetHeader(DATA_COMPGEN(0x006836ac, randomMapsDir, "random_maps"),
                      name.c_str(), &m_localHeader))
            return false;
        update_game_vars(m_localHeader);
    }

    if (!loadGameMode && gpGame->sMapHeader.iVersion != MAP_FORMAT_SHADOW_OF_DEATH
            && gpGame->sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
            && gpGame->sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE)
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

    gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);

    if (gbRemoteOn) {
        DPSESSIONDESC2* pSessionDesc = pDPlay->GetCurrSession();
        pSessionDesc->dwFlags |=
            DPSESSION_NEWPLAYERSDISABLED | DPSESSION_JOINDISABLED;
        pDPlay->UpdateSessionDesc(pSessionDesc);
        delete pSessionDesc;
    }

    ShowProgressBar();

    if (loadGameMode)
        return BeginSavedGame();
    return BeginNewGame();
}

VA(0x0058C290, 0x2D2)
DC_ADDRESS(0x142870, 0x176)
MAC_ADDRESS(0x183bb4, 0x1a8)
OD_ADDRESS(0x683e80, 0x18c)
DC_LOC(7756, 63)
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

    // Evidence: Chinese 0x683e80 repeats the single-player restore at +0xdb and +0x10a.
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
VA(0x0058C570, 0x3E7)
DC_ADDRESS(0x1429e8, 0x2b4)
MAC_ADDRESS(0x183d5c, 0x33c)
OD_ADDRESS(0x6840a0, 0x29a)
DC_LOC(7822, 65)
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
    int i;
    for (i = 0; i < kNumPlayers; ++i)
        playerHeroFaces[i] = eHeroNone;
    for (i = 0; i < kNumPlayers; ++i) {
        pPlayer = &netPlayerHandler.m_humanPlayers[i];
        if (pPlayer->m_playerPos != NO_PLAYER_SEAT
                && pPlayer->m_heroIndex != DEFAULT_HERO_INDEX)
            playerHeroFaces[pPlayer->m_playerPos] =
                pPlayer->m_availableHeroes[pPlayer->m_heroIndex];
    }
    gpGame->NewMap(gpGame->sSetup.m_path, gMapName, playerHeroFaces,
                   gameType);
    IncProgressBar(true);

    if (gbRemoteOn) {
        CNewMapHeaderInfoMsg mapHeaderMsg(&gpGame->sMapHeader);
        // Evidence: Chinese 0x6840a0 uses the int recipient overload. Mac 0x183f54
        // loads the broadcast DPID for its map header.
        int iReturn = mapHeaderMsg.transmit(0, false, true);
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

DC_ADDRESS(0x142c9c, 0x22)
MAC_ADDRESS(0x184098, 0x34)
DC_LOC(7889, 9)
bool TSingleSelectionWindow::IsMultiPlayer()
{
    if (gbRemoteOn)
        return true;
    if (iMPNetProtocol == MP_HOTSEAT)
        return true;
    return false;
}

VA(0x0058C960, 0x11C)
DC_ADDRESS(0x142cc0, 0x17c)
MAC_ADDRESS(0x1840cc, 0x128)
DC_LOC(7900, 33)
void TSingleSelectionWindow::UpdateNameLists()
{
    char sNames[256];
    int i;

    sNames[0] = 0;
    for (i = 0; i < 4; ++i) {
        if (netPlayerHandler.m_humanPlayers[i].IsHuman()) {
            char sTemp[256];
            sprintf(sTemp, "%s\n", netPlayerHandler.m_humanPlayers[i].sName);
            strcat(sNames, sTemp);
        }
    }
    nameList1->SetText(sNames);
    sNames[0] = 0;
    for (i = 4; i < kNumPlayers; ++i) {
        if (netPlayerHandler.m_humanPlayers[i].IsHuman()) {
            char sTemp[256];
            sprintf(sTemp, "%s\n", netPlayerHandler.m_humanPlayers[i].sName);
            strcat(sNames, sTemp);
        }
    }
    nameList2->SetText(sNames);
}

VA(0x0058ca80, 0x162)
DC_ADDRESS(0x142e3c, 0x170)
MAC_ADDRESS(0x1841f4, 0x190)
OD_ADDRESS(0x684690, 0x127)
DC_LOC(7935, 26)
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
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
    }
}

VA(0x0058cbf0, 0x152)
DC_ADDRESS(0x142fac, 0x11e)
MAC_ADDRESS(0x184384, 0x184)
OD_ADDRESS(0x684830, 0x113)
DC_LOC(7964, 24)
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
    SetFocus(-1);
    chatShowing = false;
    if (update) {
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        this->Update();
    }
}

DC_ADDRESS(0x1430cc, 0x6c)
MAC_ADDRESS(0x184508, 0x30)
DC_LOC(7990, 5)
void TSingleSelectionWindow::OnTownUpdateMsg(
        CNetMsg* pNetMsg, bool inPopup)
{
    CTownUpdateMsg* pMsg = static_cast<CTownUpdateMsg*>(pNetMsg);
    UpdateTown(pMsg->m_gamePos, pMsg->m_town, inPopup);
}

VA(0x0058CD50, 0x119)
DC_ADDRESS(0x143138, 0x84)
MAC_ADDRESS(0x184538, 0xac)
OD_ADDRESS(0x6849e0, 0x8b)
DC_LOC(7997, 19)
void TSingleSelectionWindow::UpdateTown(
        int pos, TTownType town, bool inPopup)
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

VA(0x0058CE70, 0x40)
DC_ADDRESS(0x1431bc, 0x58)
MAC_ADDRESS(0x1845e4, 0x6c)
OD_ADDRESS(0x684a90, 0x66)
DC_LOC(8018, 14)
bool TSingleSelectionWindow::HasMultipleTowns(int gamePos)
{
    NewSMapHeader* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
    if (slotAtt->HasRandomAlignment)
        return false;
    long alignmentCount = get_alignment_count(slotAtt->legal_alignments);
    if (alignmentCount > 1)
        return true;
    return false;
}

VA(0x0058CEB0, 0xF7)
DC_ADDRESS(0x143214, 0x116)
MAC_ADDRESS(0x184650, 0x14c)
OD_ADDRESS(0x684b10, 0x111)
DC_LOC(8034, 31)
bool TSingleSelectionWindow::CanChooseTown(int gamePos)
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

VA(0x0058CFB0, 0x129)
DC_ADDRESS(0x14332c, 0x116)
MAC_ADDRESS(0x18479c, 0x154)
OD_ADDRESS(0x684c70, 0x102)
DC_LOC(8067, 36)
bool TSingleSelectionWindow::CanChooseHero(int gamePos)
{
    if (loadGameMode)
        return false;
    CMapHeaderData* mp = &gpGame->sMapHeader;
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &mp->PlayerSlotAttributes[gamePos];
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

VA(0x0058D0E0, 0x10A)
DC_ADDRESS(0x143444, 0x104)
MAC_ADDRESS(0x1848f0, 0x12c)
OD_ADDRESS(0x684dc0, 0x144)
DC_LOC(8107, 34)
THeroID TSingleSelectionWindow::GetDisplayFace(int gamePos)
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

// Evidence: DC and Chinese 0x684f60 keep this helper separate from GetHeroName.
DC_ADDRESS(0x143548, 0xb0)
MAC_ADDRESS(0x184a1c, 0xc8)
DC_LOC(8143, 21)
THeroID TSingleSelectionWindow::GetHeroInPos(int gamePos)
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
//
// Evidence: Dreamcast falls back to pick_alignment when a multi-town
// seat has no committed town. Complete returns -1 in that case.
DC_ADDRESS(0x1435f8, 0xbc)
MAC_ADDRESS(0x184ae4, 0xb0)
DC_LOC(8166, 16)
TTownType TSingleSelectionWindow::GetDisplayTown(int gamePos)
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

// Evidence: Chinese 0x685100 and MakeHeroFilter share a const map lookup. The
// lower_bound at 0x688280 constructs its const_iterator directly.
// Complete merges the overloads at 0x58eb60.
VA(0x0058D1F0, 0x1E7)
DC_ADDRESS(0x1436b4, 0x15c)
MAC_ADDRESS(0x184b94, 0x200)
DC_LOC(8201, 27)
const char* TSingleSelectionWindow::GetHeroName(int gamePos)
{
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &gpGame->sMapHeader.PlayerSlotAttributes[gamePos];
    if (loadGameMode) {
        if (slotAtt->nonRandomHeroId != eHeroNone) {
            if (strlen(slotAtt->nonRandomHeroCustomName) > 0)
                return slotAtt->nonRandomHeroCustomName;
        }
        THeroID heroId = gpGame->sSetup.startingHero[gamePos];
        if (heroId == eHeroNone)
            return (*GameText)[GENERAL_TEXT_SETUP_NONE];
        const std::map<THeroID, CMapHeaderData::t_hero_customization>& setups =
            gpGame->sMapHeader.m_heroPlayerSetups;
        std::map<THeroID, CMapHeaderData::t_hero_customization>::const_iterator it = setups.find(heroId);
        if (it != setups.end()
                && !it->second.m_name.empty())
            return it->second.m_name.c_str();
        return gpGame->heroPool[heroId].name;
    }
    THeroID heroId = GetHeroInPos(gamePos);
    if (heroId == eHeroNone)
        return (*GameText)[GENERAL_TEXT_SETUP_NONE];
    if (slotAtt->nonRandomHeroId != eHeroNone) {
        if (strlen(slotAtt->nonRandomHeroCustomName) > 0)
            return slotAtt->nonRandomHeroCustomName;
    }
    if (slotAtt->nonRandomHeroId != eHeroNone && !slotAtt->GenerateHero
            && !slotAtt->hasRandomHero)
        heroId = slotAtt->nonRandomHeroId;
    const std::map<THeroID, CMapHeaderData::t_hero_customization>& setups =
        gpGame->sMapHeader.m_heroPlayerSetups;
    std::map<THeroID, CMapHeaderData::t_hero_customization>::const_iterator it = setups.find(heroId);
    if (it != setups.end()
            && !it->second.m_name.empty())
        return it->second.m_name.c_str();
    return gpGame->heroPool[heroId].name;
}

// Save the edited name as the default for network games and redraw its row.
//
// Evidence: DC reads the row and icon position from the window. Windows
// uses the supplied row and asks DrawHeroAdvancedOption for the position.
DC_ADDRESS(0x143810, 0xa8)
MAC_ADDRESS(0x184d94, 0xbc)
DC_LOC(8230, 24)
void TSingleSelectionWindow::OnNameChange(int gamePos, const char* newName)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(gamePos);
    SetFocus(-1);
    if (player) {
        strcpy(player->sName, newName);
        strcpy(gConfig.cNetName, newName);
        WritePrefs();
    }
    textWidget* w = static_cast<textWidget*>(GetWidget(gamePos + HERO_SETTING_1_ID));
    w->SetText(player->sName);
    DrawHeroAdvancedOption(gamePos, true, -1);
}

DC_ADDRESS(0x1438b8, 0x9a)
MAC_ADDRESS(0x184e50, 0xb0)
DC_LOC(8256, 15)
void TSingleSelectionWindow::UpdateNames()
{
    CNetPlayerHandlerPlayer* player;
    textWidget* name;
    for (int i = 0; i < kNumPlayers; ++i) {
        player = netPlayerHandler.GetPlayerInPos(i);
        name = static_cast<textWidget*>(GetWidget(i + HERO_SETTING_1_ID));
        if (!player)
            name->SetText((*GameText)[GENERAL_TEXT_DEFAULT_PLAYER_NAME]);
        else
            name->SetText(player->sName);
    }
}

VA(0x0058D3E0, 0x122)
DC_ADDRESS(0x143954, 0x128)
MAC_ADDRESS(0x184f00, 0xf0)
DC_LOC(8273, 21)
bool TSingleSelectionWindow::HighlightFile(char* filename)
{
    int len = strlen(filename);
    for (int i = 0; i < SelectionHeaders.size(); ++i) {
        if (strnicmp(filename, SelectionHeaders[i].m_setup.cFilename, len)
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
//
// Evidence: DC retains CalcPosition, GetDisplayTown and both hero predicates.
// Chinese 0x685680 tests for no hero before the face branch, draws the
// random case first and handles the Conflux resource frame separately.
VA(0x0058d510, 0xA40)
DC_ADDRESS(0x143a7c, 0x158a)
MAC_ADDRESS(0x184ff0, 0xccc)
DC_LOC(8297, 344)
void TSingleSelectionWindow::DrawHeroAdvancedOption(int playerPos,
                                                    bool update,
                                                    int position)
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
        int townType = gpGame->sSetup.alignment[playerPos];
        TownPix->Draw(0, townType * 2 + 2, 0, 0, TownPix->GetWidth(),
                        TownPix->GetHeight(), gpWindowManager->screenBitmap,
                        176, position * 50 + 130, false, true);
        tinyFont->DrawBoundedString(townManager::GetTownTypeName(townType),
            gpWindowManager->screenBitmap, 164, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        THeroID heroFace = GetDisplayFace(playerPos);
        if (heroFace != eHeroNone) {
            HeroPix[heroFace]->Draw(0, 0, HeroPix[0]->GetWidth(),
                HeroPix[0]->GetHeight(), gpWindowManager->screenBitmap,
                252, position * 50 + 130, false);
            const char* faceName = GetHeroName(playerPos);
            tinyFont->DrawBoundedString(faceName,
                gpWindowManager->screenBitmap, 240, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                -1);
        } else {
            noHero->Draw(0, 0, noHero->GetWidth(), noHero->GetHeight(),
                gpWindowManager->screenBitmap, 252, position * 50 + 130, false);
            tinyFont->DrawBoundedString((*GameText)[GENERAL_TEXT_SETUP_NONE],
                gpWindowManager->screenBitmap, 240, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                -1);
        }
        int sprite;
        int agr = gpGame->sSetup.startingBonus[playerPos];
        switch (agr) {
        case NEW_MAP_BONUS_ARTIFACT:
            sprite = 9;
            break;
        case NEW_MAP_BONUS_GOLD:
            sprite = 8;
            break;
        case NEW_MAP_BONUS_RESOURCE:
            if (townType == eTownConflux)
                sprite = 3;
            else
                sprite = townType;
            break;
        case NEW_MAP_BONUS_RANDOM:
            sprite = 10;
            break;
        }
        Resource->Draw(0, sprite, 0, 0, Resource->GetWidth(),
                         Resource->GetHeight(),
                         gpWindowManager->screenBitmap, 328, position * 50 + 130, false, true);
        if (agr == NEW_MAP_BONUS_RANDOM)
            tinyFont->DrawBoundedString((*GameText)[GENERAL_TEXT_SETUP_RANDOM],
                gpWindowManager->screenBitmap, 316, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                -1);
        else
            tinyFont->DrawBoundedString(AGRText[agr],
                gpWindowManager->screenBitmap, 316, position * 50 + 162, 71, 16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
                -1);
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
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        } else {
            TownPix->Draw(0, townType * 2 + 2, 0, 0, TownPix->GetWidth(),
                TownPix->GetHeight(), gpWindowManager->screenBitmap, 176,
                position * 50 + 130, false, true);
            tinyFont->DrawBoundedString(townManager::GetTownTypeName(townType),
                gpWindowManager->screenBitmap, 164, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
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
                    16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
            } else {
                noHero->Draw(0, 0, noHero->GetWidth(), noHero->GetHeight(),
                    gpWindowManager->screenBitmap, 252, position * 50 + 130, false);
                tinyFont->DrawBoundedString(
                    (*GameText)[GENERAL_TEXT_SETUP_NONE],
                    gpWindowManager->screenBitmap, 240, position * 50 + 162, 71,
                    16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
            }
        } else {
            const char* faceName = GetHeroName(playerPos);
            HeroPix[heroFace]->Draw(0, 0, HeroPix[0]->GetWidth(),
                HeroPix[0]->GetHeight(), gpWindowManager->screenBitmap,
                252, position * 50 + 130, false);
            tinyFont->DrawBoundedString(faceName,
                gpWindowManager->screenBitmap, 240, position * 50 + 162, 71, 16,
                font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
        }
        left = GetWidget(playerPos + RES_LEFT1_ID);
        rite = GetWidget(playerPos + RES_RITE1_ID);
        int sprite;
        int agr = pPlayer->m_startBonusIndex;
        switch (agr) {
        case NEW_MAP_BONUS_ARTIFACT:
            sprite = 9;
            break;
        case NEW_MAP_BONUS_GOLD:
            sprite = 8;
            break;
        case NEW_MAP_BONUS_RESOURCE:
            if (townType == eTownConflux) {
                sprite = 3;
                break;
            } else if (townType != eTownNeutral) {
                sprite = townType;
                break;
            } else {
                pPlayer->m_startBonusIndex = NEW_MAP_BONUS_RANDOM;
                agr = NEW_MAP_BONUS_RANDOM;
                sprite = 10;
                break;
            }
        case NEW_MAP_BONUS_RANDOM:
            sprite = 10;
            break;
        }
        if (agr == NEW_MAP_BONUS_RANDOM)
            tinyFont->DrawBoundedString((*GameText)[GENERAL_TEXT_SETUP_RANDOM],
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
DC_ADDRESS(0x145008, 0xa0)
MAC_ADDRESS(0x185cbc, 0x58)
DC_LOC(8643, 16)
int TSingleSelectionWindow::CalcPosition(int playerPos)
{
    int nextColor = 0;
    for (int i = 0; i < playerPos; ++i) {
        if (gpGame->sSetup.playerPos[i] < 0)
            continue;
        if (loadGameMode && gpGame->playerDead[i])
            continue;
        ++nextColor;
    }
    return nextColor;
}

VA(0x0058DF50, 0x57)
DC_ADDRESS(0x1450a8, 0x76)
MAC_ADDRESS(0x185d14, 0x98)
OD_ADDRESS(0x686600, 0x6d)
DC_LOC(8662, 11)
bool TSingleSelectionWindow::OnBadVersionMsg(CNetMsg* pNetMsg)
{
    RemoteCleanup();
    CBadVersionMsg* pMsg = static_cast<CBadVersionMsg*>(pNetMsg);
    sprintf(gText, pMsg->m_errText, gameVersion, pMsg->m_version);
    // 20000 is the x coordinate. The box would run off the screen,
    // so CalculateNormalDialogSize centers it.
    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, 20000, -1);
    return true;
}

VA(0x0058dfb0, 0x320)
DC_ADDRESS(0x145120, 0x6)
MAC_ADDRESS(0x185dac, 0x258)
DC_LOC(8675, 53)
void TSingleSelectionWindow::OnDeleteFile()
{
    if (SelectionHeaders.size() == 0 || (gbRemoteOn && !saveGameMode))
        return;
    if (!loadGameMode && !saveGameMode)
        return;
    char* fileName = SelectionHeaders[currentMap].m_setup.cFilename;
    sprintf(gText, (*GameText)[GENERAL_TEXT_DELETE_SAVE_PROMPT_FORMAT], fileName);
    NormalDialog(gText, NORMAL_DIALOG_YESNO);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
        return;
    chdir("games");
    DeleteFileA(fileName);
    chdir("..");
    int i;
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
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        SetCurrentMap(-1, true);
    }
}

// The modal callback still receives a message. The window Update ignores it.
VA(0x0058e2d0, 0xB)
DC_ADDRESS(0x145128, 0x22)
MAC_ADDRESS(0x186004, 0x24)
OD_ADDRESS(0x686940, 0x1b)
DC_LOC(8749, 3)
static int Update(message& msg)
{
    return g_scenarioSelectionWindow->Update();
}

DC_ADDRESS(0x14514c, 0x52)
MAC_ADDRESS(0x186028, 0x40)
DC_LOC(8758, 4)
CSingleSelectionNetMsgHandler::CSingleSelectionNetMsgHandler()
{
    m_wasCompressed = false;
}

VA_COMPGEN(0x0058e2e0, 0x21, SCALAR_DELETING_DTOR,
           CSingleSelectionNetMsgHandler)
MAC_COMPGEN_ADDRESS(0x1755b0, 0x60, SCALAR_DELETING_DTOR, CSingleSelectionNetMsgHandler)

// Peek before dispatch. The popup consumes only the messages it handles.
//
// Retail bug: A successful peek at a compressed packet leaks the decoded
// copy. Taking the packet decodes it again and frees only the second copy.
// If the packet stays queued, the cleanup test sees a false flag because
// GetRemoteData ignores the output argument.
//
// Evidence: Complete 0x58e315 passes the flag's address, but the wrapper
// at 0x554400 passes null. SoD 0x686a00 and 0x6380d9 agree. The default
// handler at 0x58e652 tests the flag, which remains false.
VA(0x0058e310, 0x21)
DC_ADDRESS(0x1451a0, 0x48)
MAC_ADDRESS(0x186068, 0x58)
OD_ADDRESS(0x686a00, 0x42)
DC_LOC(8764, 8)
CNetMsg* CSingleSelectionNetMsgHandler::CheckHandleNet(bool inPopup, bool* msgReceived)
{
    CNetMsg* pNetMsg = GetRemoteData(false, &m_wasCompressed);
    if (!pNetMsg)
        return NULL;
    return HandleNetMsg(pNetMsg);
}

VA(0x0058e340, 0x379)
DC_ADDRESS(0x1451e8, 0x204)
MAC_ADDRESS(0x1860c0, 0x164)
DC_LOC(8775, 61)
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

VA_COMPGEN(0x0057d130, 0x21, SCALAR_DELETING_DTOR, TSingleSelectionWindow)  // dc 0x1495e4

// Register the player before assigning a map seat. A lower common
// installation level may make the current map or Conflux unavailable.
//
// Evidence: Chinese 0x686cf0 retains add_new_player separately from SetNewPlayerSlot.
// Complete expands GetDisplayTown at +0x236 and UpdateTown at +0x278.
VA(0x0058e700, 0x2F9)
MAC_ADDRESS(0x186224, 0x1e8)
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
                    for (int i = 0; i < kNumPlayers; i++) {
                        if (gpGame->sSetup.playerPos[i] < 0)
                            continue;
                        CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
                        if (!player)
                            player = netPlayerHandler.GetCompPlayerInPos(i);
                        if (player && GetDisplayTown(i) == eTownConflux) {
                            player->m_townType = eTownNeutral;
                            // Evidence: Mac 0x1863d8 reloads the field for UpdateTown.
                            UpdateTown(i, player->m_townType, false);
                        }
                    }
                }
            }
        }
    }
}

// Evidence: Mac OnPlayerDroppedMsg calls this helper before updating the player lists.
MAC_ADDRESS(0x18640c, 0x3c)
void TSingleSelectionWindow::remove_player(unsigned long dpid)
{
    netPlayerHandler.DeletePlayer(dpid);
    m_commonInstallLevel = calc_max_common_install_level();
}

VA(0x0058ea00, 0x6E)
MAC_ADDRESS(0x186448, 0xe0)
t_install_level TSingleSelectionWindow::calc_max_common_install_level() const
{
    std::bitset<4> features = ~std::bitset<4>();
    for (int i = 0; i < kNumPlayers; ++i) {
        const CNetPlayerHandlerPlayer* player = &netPlayerHandler.m_humanPlayers[i];
        if (player->dpid)
            features &= g_gameContextFeatures[player->m_installLevel];
    }

    int level = GAME_CONTEXT_COMPLETE;
    for (;;) {
        if (features[level])
            break;
        level--;
    }
    return static_cast<t_install_level>(level);
}

VA_COMPGEN(0x0058fef0, 0x8D, VECTOR_COPY_CTOR, hero)

// Map list storage and the selection rows copied from it.
VA_COMPGEN(0x0058ea70, 0x3B, VECTOR_DTOR, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058eab0, 0x21, VECTOR_SIZE, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058ebb0, 0x21, VECTOR_CAPACITY, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058ebe0, 0x33C, VECTOR_INSERT, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058ef20, 0x152, VECTOR_ERASE, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058f080, 0x26, VECTOR_DESTROY, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058f0b0, 0x3E, VECTOR_UCOPY, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058f480, 0x2C3, STD_CONSTRUCT, GameSelectionHeadersStruct)

VA_COMPGEN(0x005904f0, 0x31B, IMPLICIT_COPY_CTOR, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058fc10, 0x222, IMPLICIT_COPY_CTOR, t_campaign_state)

VA_COMPGEN(0x0058fe40, 0x3B, VECTOR_UCOPY, t_scenario_state)

VA_COMPGEN(0x00593f50, 0x259, IMPLICIT_COPY_CTOR, t_save_game_header)

// Copy m_heroPlayerSetups with the surrounding NewSMapHeader.
VA_COMPGEN(0x0058ff80, 0x31, TREE_CTOR, t_hero_customization)

VA_COMPGEN(0x0058f750, 0x30A, IMPLICIT_COPY_ASSIGN, playerData)

VA_COMPGEN(0x00591650, 0x318, STD_COPY_BACKWARD, gameselectionheadersstruct)

// Evidence: The sort specializations below follow the cases in SortMaps.
// The column numbers sent on the network put size at 1 and players at 3.
VA_COMPGEN(0x00590070, 0x331, STD_SORT_0,
           gameselectionheadersstruct_f_alpha_compare)
VA_COMPGEN(0x00590ad0, 0x324, STD_SORT_0,
           gameselectionheadersstruct_f_number_compare)
VA_COMPGEN(0x00590e50, 0x331, STD_SORT_0,
           gameselectionheadersstruct_f_version_compare)
VA_COMPGEN(0x00591310, 0x335, STD_SORT_0,
           gameselectionheadersstruct_f_size_compare)
VA_COMPGEN(0x00591970, 0x332, STD_SORT_0,
           gameselectionheadersstruct_f_victory_compare)
VA_COMPGEN(0x00591cf0, 0x332, STD_SORT_0,
           gameselectionheadersstruct_f_loss_compare)

VA_COMPGEN(0x00592090, 0x14E, STD_SORT,
           gameselectionheadersstruct_f_alpha_compare)  // self-recursive
VA_COMPGEN(0x005921e0, 0x38C, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_f_alpha_compare)
VA_COMPGEN(0x00592570, 0x14E, STD_SORT,
           gameselectionheadersstruct_f_number_compare)  // self-recursive
VA_COMPGEN(0x005926c0, 0x2D6, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_f_number_compare)
VA_COMPGEN(0x005929a0, 0x14E, STD_SORT,
           gameselectionheadersstruct_f_version_compare)  // self-recursive
VA_COMPGEN(0x00592af0, 0x2C5, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_f_version_compare)
VA_COMPGEN(0x00592dc0, 0x14E, STD_SORT,
           gameselectionheadersstruct_f_size_compare)  // self-recursive
VA_COMPGEN(0x00592f10, 0x2B6, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_f_size_compare)
VA_COMPGEN(0x005931d0, 0x14E, STD_SORT,
           gameselectionheadersstruct_f_victory_compare)  // self-recursive
VA_COMPGEN(0x00593320, 0x2B8, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_f_victory_compare)
VA_COMPGEN(0x005935e0, 0x14E, STD_SORT,
           gameselectionheadersstruct_f_loss_compare)  // self-recursive
VA_COMPGEN(0x00593730, 0x2BB, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_f_loss_compare)

VA_COMPGEN(0x005939f0, 0x551, STD_MEDIAN,
           gameselectionheadersstruct_f_alpha_compare)
VA_COMPGEN(0x00594290, 0x87, VECTOR_COPY_CTOR, t_scenario_state)

VA_COMPGEN(0x00594320, 0x3B8, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_f_alpha_compare)
VA_COMPGEN(0x005946e0, 0x321, STD_MEDIAN,
           gameselectionheadersstruct_f_number_compare)
VA_COMPGEN(0x00594a10, 0x20E, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_f_number_compare)
VA_COMPGEN(0x00594c20, 0x2FD, STD_MEDIAN,
           gameselectionheadersstruct_f_version_compare)
VA_COMPGEN(0x00594f20, 0x21B, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_f_version_compare)
VA_COMPGEN(0x00595140, 0x2E0, STD_MEDIAN,
           gameselectionheadersstruct_f_size_compare)
VA_COMPGEN(0x00595420, 0x213, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_f_size_compare)
VA_COMPGEN(0x00595640, 0x2DC, STD_MEDIAN,
           gameselectionheadersstruct_f_victory_compare)
VA_COMPGEN(0x00595920, 0x201, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_f_victory_compare)
VA_COMPGEN(0x00595b30, 0x2DF, STD_MEDIAN,
           gameselectionheadersstruct_f_loss_compare)
VA_COMPGEN(0x00595e10, 0x204, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_f_loss_compare)

// Evidence: The four-bit AND assignment folds with the ten-bit terrain mask operation.
VA_COMPGEN(0x00515480, 0x14, BITSET_AND_ASSIGN, Bitset4)

VA_COMPGEN(0x0058eae0, 0xE, BITSET_FLIP, Bitset4)

VA_COMPGEN(0x0058eaf0, 0x15, BITSET_TIDY, Bitset4)

VA_COMPGEN(0x0058eb50, 0xF, TREE_CONST_END, t_hero_customization)

VA_COMPGEN(0x0058eb60, 0x4B, TREE_FIND, t_hero_customization)

VA_COMPGEN(0x0058f0f0, 0x17, TREE_LOWER_BOUND, t_hero_customization)

VA_COMPGEN(0x0058f110, 0x49, TREE_LBOUND, t_hero_customization)

VA_COMPGEN(0x0058f160, 0x313, STD_COPY, GameSelectionHeadersStruct)

VA_COMPGEN(0x004d2c90, 0x1B3, STD_COPY, type_artifact_vector)

VA_COMPGEN(0x0058eb10, 0x36, TREE_COPY_ASSIGN, t_hero_customization)

VA_COMPGEN(0x0058fa60, 0x1AA, IMPLICIT_COPY_CTOR, NewSMapHeader)

VA_COMPGEN(0x0058ffc0, 0xA8, TREE_INIT, t_hero_customization)

VA_COMPGEN(0x00590810, 0x2BD, IMPLICIT_COPY_CTOR, CMapHeaderData)

VA_COMPGEN(0x0058fe80, 0x66, VECTOR_COPY_CTOR, THeroID)

VA_COMPGEN(0x005941b0, 0x6C, VECTOR_COPY_CTOR, hero_vector)

VA_COMPGEN(0x00594220, 0x6C, VECTOR_COPY_CTOR, type_artifact_vector)

VA_COMPGEN(0x0045c1a0, 0x28, BITSET_TIDY, Bitset156)

// Evidence: TPlayerSlotAttributes::read expands the four-bit feature test. The
// copy retained for add_new_player calls _Xran, including the unreachable
// return path after the throw in the claimed extent.
VA_COMPGEN(0x004cf960, 0x34, BITSET_TEST, Bitset4)

VA_COMPGEN(0x004d1850, 0xCB, BITSET_XRAN, Bitset4)
