#include "va.h"
#include "terrain.h"
#include "struct.h"
#include "textwdgt.h"
#include "gamecontext.h"
#include "game.h"
#include "remote.h"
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
#include "dxplay.h"
#include "font.h"
#include "gametypewindow.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "netgame.h"
#include "netmsg.h"
#include "newgame.h"
#include "ownership.h"
#include "progress_bar.h"
#include "remotedlg.h"
#include "prefs.h"
#include "resourcemanager.h"
#include "savegame.h"
#include "scenarioinfo.h"
#include "singleselectionpopups.h"
#include "slider.h"
#include "textresource.h"
#include "townmgr.h"
#include "soundmgr.h"
#include "text.h"
#include "textntry.h"
#include "textscroller.h"
#include "u2dvers.h"
#include "winmgr.h"

// Mutable path buffer passed to strcpy, strcat and strtok. The next
// buffer starts 260 bytes later; alignment leaves a 257..260-byte bound.
// The 260-byte declaration is the path-buffer hypothesis, not extent proof.
DATA(0x00683238) static char g_mapFileName[260] = "Arrogance.h3m";

// Mutable path buffer passed to strcpy, strcat and strtok. Its 260-byte
// slot leaves a 253..260-byte bound if the next object opens an 8-aligned
// contribution. The zero tail does not distinguish storage from padding.
DATA(0x0068333c) static char g_newGameFileName[260] = "NEWGAME.gm1";

// Initial contents recovered from the pinned Complete image.
DATA(0x0069fc2c) char saved_game_filename[351];

// The five per-difficulty score ratings DrawBasicMapInfo formats as
// "%d%%" - .data (non-const in retail), values read from the image.
// DC publishes difficultyRating as unsigned long elements. All five
// weights match the array read by scenarioinfo.obj's rating label.
DATA(0x00683440) unsigned long difficultyRating[5] = {
    80, 100, 130, 160, 200
};
// Dreamcast names the selected row's difficulty mirror `lastDiff`.
DATA(0x00683454) int lastDiff = 1;
// The disk-list pattern table selected by GetFileSpecNbr. The declaration
// order explains the reverse literal run at 0x683474..0x683494. Dreamcast
// publishes it as the external global fileSpec (`?fileSpec@@3PAPAGA`).
DATA(0x00683458) const char* fileSpec[5] = {
    DATA_COMPGEN(0x00683494, mapFileSpec, "*.h3m"),
    DATA_COMPGEN(0x0068348c, savedGameFileSpec, "*.gm?"),
    DATA_COMPGEN(0x00683484, campaignGameFileSpec, "*.cgm"),
    DATA_COMPGEN(0x0068347c, tutorialMapFileSpec, "*.tut"),
    DATA_COMPGEN(0x00683474, tutorialGameFileSpec, "*.tgm")
};

// The free game-selection message pump (retail dialogDrawFunction, dc
// 0x145128), passed by address to DoDialogDraw alongside HeroWindowHandler.
// message& (not message*) so it binds the int(*)(message&) TDialogHandler.
static int Update(message& msg);

// DC keeps GetResourceBonusCaption and GetResourceBonusDescription in this
// TU at lines 164/187; ProcessRightSelect inlines both.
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

// ============================================================================
// type_map_creation_bar - the modal progress bar around the generator run.
// ============================================================================

// The modal progress bar retail raises around the generator run.  Vtable
// 0x641b14 names three of its four bodies outright (0x577090 scalar deleting
// destructor, 0x577300 SetTotal, 0x577320 Advance); the constructor 0x576f00
// and the repaint 0x577180 reach the rest.  Ordinal name.
// Mac RTTI names this class type_map_creation_bar (type_info of vtable data+0x4f340); formerly TRandomMapProgress.
class type_map_creation_bar : public type_progress_bar {
public:
    std::vector<widget*> m_widgets;   // +0x0c
    heroWindow* m_window;             // +0x1c
    CSprite* m_barSprite;             // +0x20
    // The last permille-ish position Draw painted, cached so a repaint at an
    // unchanged position costs nothing.  Retail compares the fresh
    // `done * 256 / total` against it and returns when they agree.
    int m_drawnPosition;              // +0x24

    type_map_creation_bar(int totalSteps);
    virtual ~type_map_creation_bar();
    virtual void setTotal(int totalSteps);

    virtual void advance(int amount);
    // Descriptive name inferred from the retained progress-bar repaint body.
    void updateProgressBar();  // retail 0x577180
};
// The known fields fill 0x28 bytes. This extent reproduces the caller's
// 0xa0 frame and progress receiver at ebp-0x5c (retail 0x5862ef); the
// former speculative tail word enlarged both by four bytes. All retained
// methods remain byte-identical without it.
SIZE(type_map_creation_bar, 0x28);

// Retail (0x576f00..0x577311) and Mac (0x16d654..0x16dba7) place
// the methods between GetResourceBonusDescription and SavedGameExists.
// Only GenerateRandomMap constructs this window. Keeping the class here
// also leaves the popup header independent of the map generator.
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
        font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8);
    m_widgets.push_back(captionWidget);

    for (unsigned int i = 0; i < m_widgets.size(); i++)
        m_window->AddWidget(m_widgets[i], -1);
    gpWindowManager->AddWindow(m_window, -1, true);
    updateProgressBar();
    gpWindowManager->UpdateScreen();
}

// Slot 0 of the progress vtable.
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
void type_map_creation_bar::updateProgressBar()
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

// The base's SetTotal override.
VA(0x00577300, 0x12)
MAC_ADDRESS(0x16db84, 0x24)
OD_ADDRESS(0x669440, 0x26)
void type_map_creation_bar::setTotal(int totalSteps)
{
    m_steps = totalSteps;
    updateProgressBar();
}

// The vtable body and GenerateRandomMap's inlined final step share this
// operation; this Complete-only class has no Dreamcast source-location
// evidence. Defined behind setTotal, as Mac (0x16dba8 behind 0x16db84) and
// retail (0x577320 behind 0x577300) have it; an in-class body came out
// behind the constructor.
VA(0x00577320, 0x31)
MAC_ADDRESS(0x16dba8, 0x58)
OD_ADDRESS(0x669470, 0x3c)
void type_map_creation_bar::advance(int amount)
{
    m_done = min(m_done + amount, m_steps);
    updateProgressBar();
}

// DC retains the tempText[100] declaration and SaveValid's call at line249,
// but its platform body returns false at line226. Complete's desktop check,
// inlined in SaveValid, formats the extension, enters games, opens
// read-only, restores the parent directory, then closes a found file.
DC_ADDRESS(0x12f84c, 0x20)
MAC_ADDRESS(0x16dc00, 0x84)
DC_LOC(209, 19)
bool SavedGameExists(char* filename)
{
    char tempText[100];
    sprintf(tempText, "%s%s", filename, suffix);
    chdir("games");
    // _open/_close, not the OLDNAMES aliases: retail's LIBCMT pulls open.obj
    // and close.obj behind fullpath/fprintf, where this object names them.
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
        NormalDialog(
            (*GameText)[GENERAL_TEXT_INSUFFICIENT_SAVE_DISK_SPACE],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }
    memset(tempText, 0, sizeof(tempText));
    strcpy(tempText, filename);
    strtok(tempText, ".");
    if (strlen(tempText) != 0) {
        gpWindowManager->dialogReturn = DIALOG_RETURN_ACCEPT;
        if (SavedGameExists(tempText)) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_OVERWRITE_SAVE_PROMPT_FORMAT], tempText);
            NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
            strcpy(saved_game_filename, tempText);
            strcpy(g_newGameFileName, tempText);
            strcat(g_newGameFileName, suffix);
            exitFlag = true;
        }
    }
    return exitFlag;
}

// E:\gamedcs\singleselectionwindow.cpp:268
// Dreamcast publishes this original helper boundary.  Complete retains it
// at 0x577530 and passes its first two game pointers in ECX/EDX under /Gr.
DATA(0x0069fb0c) int saveCurPlayer;
// singleselectionwindow.obj's in Dreamcast and in retail's .bss.
DATA(0x0069fb24) THeroID playerHeroFaces[8];
DATA(0x0069fbf8) int ArtifactGoldResource[kNumPlayers];
// Dreamcast's global `?tew@@3PAPAVtextEntryWidget@@A`. No Complete
// instruction reads it, but VC6 keeps an unreferenced global's cell: retail
// holds 64 unreferenced bytes between VictoryText and the scenario window
// pointer, where the walk puts `tew`, so Complete's array has 16 entries.
DATA(0x0069fba8) textEntryWidget* tew[16];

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

// notifyNoSaved, g_wasHuman, g_scenarioListVisibleRows, hMouseThread and
// hEndMouseThreadEvent are defined with a zero, in this order: retail lays
// them out behind singleselectionwindow's walk-ordered .bss (0x69fda0..
// 0x69fdd3, docs/vc6/data-layout.md), and Dreamcast's
// singleselectionwindow.cpp keeps notifyNoSaved, hMouseThread and
// hEndMouseThreadEvent in its .data in the same order.

// The one-shot empty-save-list notice: WindowHandler tests and clears it
// before showing general-text row 686. Dreamcast's notifyNoSaved is bool;
// Complete keeps a byte, since a bool drops setMapHeaders, WindowHandler and
// OnSetAsHostMsg from 100% (to 99.98/99.98/99.99%).
DATA(0x0069fda0) unsigned char notifyNoSaved = 0;
// The eight-seat table SetHumanSlot consults in network load mode before
// the plain unassigned fill.
// DC publishes g_wasHuman as an int array (segment 3, offset 0x1704c).
// game::Load also restores this table from SavedGameHeader::m_humanPlayer;
// its 0x4bcda0+0x1bf copy rules out the former file-static declaration.
DATA(0x0069fda4) int g_wasHuman[kNumPlayers] = {0};
// Temporary game snapshot made by the retail campaign-brief constructor;
// UpdateGameVars hands it back to BackupGameHeaders when the load-game row
// has no current file. Dreamcast's singleselectionwindow.obj holds
// saveHeader as a zero in .data between g_wasHuman and hMouseThread, and
// retail's zero run holds it there too.
DATA(0x0069fdc4) game* saveHeader = NULL;
// Descriptive name: list population, scrolling and slider resolution use
// this row count (18 normally, 16 in the alternate layout).
DATA(0x0069fdc8) static int g_scenarioListVisibleRows = 0;

// Dreamcast names both globals in this TU. Retail independently fixes their
// addresses through every CreateEvent/_beginthreadex and stop-path reference.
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

// Out of line at SetupScenarioOptions, inlined in GenerateRandomMap.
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

// DC preserves this source helper; Complete inlines it into the selection
// window constructor.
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

// Original HasNonRandomHero is DC S_LPROC32. Complete internal linkage
// follows its same-TU ownership; retail does not independently distinguish it.
// DC 383..386 names the mp and slotAtt locals; retail ProcessRightSelect's
// expansion indexes gpGame afresh for each of these helpers. Not inline:
// Dreamcast's ProcessRightSelect calls both out of line, where its compiler
// expands inline leaves of this size.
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

// Original HasRandomHero is DC S_LPROC32, with the same ownership inference.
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

// Mac retains these row serializers; both CGameHeaderInfoMsg wrappers inline
// them.
MAC_ADDRESS(0x16e420, 0x100)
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
    return !m_saved.Save(outfile);
}

// E:\gamedcs\singleselectionwindow.cpp:429
// The host-wait animated dialog. CAnimatedDlg base is 0x78; handle_message
// proves the two tail fields (the polled message pointer at +0x78, the awaited
// dpid at +0x7c). Its vtable 0x241cf8 replaces CAnimatedDlg slot 0 (the ??_G)
// and slot 3 (handle_message).
class CHostWaitDlg : public CAnimatedDlg {
public:

    DC_ADDRESS(0x14767c, 0x60)
    DC_LOC(429, 6)
    CHostWaitDlg()
    {
        m_pNetMsg = NULL;
        m_waitForDPID = 0;
    }

    // DC Wait (0x1476dc, source line 437) takes only the dpid and reads
    // general text 534 after randomizing the creature. Complete's two
    // expansions fetch their text BEFORE storing forWho and calling
    // GameTime/SRand/SRandom: 731 at 0x588ea1, 534 at 0x588f67. The launch message
    // therefore widens this shared member with a caller-evaluated text
    // argument; a fixed DC 534 body would show the wrong launch text.
    // Setup and DoModal remain virtual through this canonical body.
    // DC 442/445, Mac and SoD 3.1 /Od (0x680440) call SRandom before and
    // inside a while loop.
    void Wait(unsigned long forWho, const char* text)
    {
        m_waitForDPID = forWho;
        SRand(GameTime::Get());
        int creature = SRandom(0, 111);
        while (creature == eCreatureArchDevil || creature == eCreatureDevil)
            creature = SRandom(0, 111);
        Setup(text, medFont,
              akCreatureTypeTraits[creature].m_sprite_name, 0);
        DoModal(false);
    }

    // Defined in the class, as Dreamcast's line table has it (ctor 429, Wait
    // 437, handle_message 454, the class's end 465): retail emits it
    // (0x5891b0) behind HandleNetMsg, the first function to need the vtable,
    // and ahead of the deleting destructor (0x589200); an out-of-line
    // definition behind HandleNetMsg would follow the destructors.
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

// Dreamcast places the lobby message constructors together at lines
// 473 through 758. SoD emits the small constructors with their callers.
// The end, scroll and filter messages follow t_map_list_update::Finish
// at 0x66b4c0, 0x66b4f0 and 0x66b540. The first derived field follows
// the 0x14-byte CNetMsg header.

// E:\gamedcs\singleselectionwindow.cpp:473
// DC names this source-level launch message and its constructor. Complete
// expands the base-only constructor at BeginSavedGame: subtype 0x415, size
// 0x14, and no payload beyond CNetMsg.
class CLaunchingGameMsg : public CNetMsg {
public:

    DC_ADDRESS(0x14787c, 0x28)
    DC_LOC(473, 4)
    CLaunchingGameMsg()
        : CNetMsg(RS_LAUNCHING_GAME, sizeof(CLaunchingGameMsg))
    {
    }
};

// E:\gamedcs\singleselectionwindow.cpp:487
// DC's original 1024 header-transfer opener. CodeView proves the base
// CGameHeaderInfoInitMsg(numMaps, loadGameMode, msgSize) boundary and the
// derived CGameHeaderInfoInitMsgEx(version, numMaps, loadGameMode) boundary;
// Complete retail expands both into CNewPlayerUpdateProc::Go. The receiver
// independently proves the resulting count/mode/version layout and 0x30
// extent. Keep these source boundaries even though VC6 /Ob2 erases them.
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

// E:\gamedcs\singleselectionwindow.cpp:505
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

// The re-requested-row reply (subtype RS_GAME_HEADER_INFO through the
// t_complex_net_message subtype ctor 0x512c50): one full list row plus the
// random-map-list flag and row number. Retail widens DC's (headerNbr, pHeader) ctor
// with the list-select flag and adds the unique 0x641b20 read/write vtable.
// HandleRequests expands the construction - base ctor and the header's member
// assign (the 0x578440 COMDAT) stay calls, while default construction and the
// flag/number stores inline.
class CGameHeaderInfoMsg : public t_complex_net_message {
public:
    unsigned char m_randomMapList;                 // +0x18
    int m_nbr;                         // +0x1c
    GameSelectionHeadersStruct m_headerInfo;  // +0x20

    CGameHeaderInfoMsg() {}

    // SoD 3.1 emits this at 0x66ae80 after HandleRequests. Its member
    // assignment at 0x66b070 follows the destructor. A later
    // definition delays that assignment past Tick in Complete.
    VA(0x00579060, 0x251)  // DC header-row constructor + Complete list flag
    DC_ADDRESS(0x147940, 0x18c)
    OD_ADDRESS(0x66ae80, 0x87)
    DC_LOC(520, 5)
    CGameHeaderInfoMsg(
        unsigned char flag, int number, GameSelectionHeadersStruct* pHeader)
        : t_complex_net_message(RS_GAME_HEADER_INFO)
    {
        m_randomMapList = flag;
        m_nbr = number;
        m_headerInfo = *pHeader;
    }

    virtual bool read(TAbstractFile* infile);
    virtual bool write(TAbstractFile* outfile) const;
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
    // The window's RandomMapOptions, as flat fields: an array or a nested
    // RandomMapOptions here lowers CNewPlayerUpdateProc::Finish (which
    // inlines SendSetupInfo) from 100% to 87%.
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

    // SetCurrentMap's host-broadcast site expands it (the
    // CMapHeaderRequestMsg pattern); the higher-offset store lands
    // first there, as in that ctor.
    DC_ADDRESS(0x147bf0, 0x38)
    DC_LOC(557, 5)
    CScrollMsg(int map, int index)
        : CNetMsg(RS_SCROLL, sizeof(CScrollMsg))
    {
        m_currentMap = map;
        m_currentIndex = index;
    }
};

// Dreamcast's new-map announcement carries one NewSMapHeader. Complete wraps
// the same payload in t_complex_net_message so the header is serialized via
// its unique 0x641d30 read/write vtable. The +0x18 member placement is fixed
// independently by both retail virtual bodies and their construction sites.
class CNewMapHeaderInfoMsg : public t_complex_net_message {
public:
    NewSMapHeader m_mapHeader;  // +0x18

    // Complete's receive arm constructs the complex-message base and header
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
    virtual bool write(TAbstractFile* outfile) const;
};

// E:\gamedcs\singleselectionwindow.cpp:587
// The per-row header broadcast Tick streams (subtype 0x406, 0x84 B);
// retail's inline expansion fixes every field offset. DC's ctor takes
// (nbr, fileName, townType, fileTime); retail reads them all from the
// header row plus the list-select flag. The filename parameter is char*
// in DC procedure 0x147c78; preserving that mutability is byte-flat in both Ticks.
class CMapFileNameMsg : public CNetMsg {
public:
    unsigned char m_randomMapList;         // +0x14
    int m_nbr;                 // +0x18
    char m_mapFileName[0x40];        // +0x1c
    TTownType m_townType[8];     // +0x5c; original m_townType is TTownType[8]
    FileTime m_fileTime;          // +0x7c

    // Complete adds the random-map-list flag at +0x14 before the DC payload.
    DC_ADDRESS(0x147c78, 0x74)
    DC_LOC(587, 10)
    CMapFileNameMsg(unsigned char flag, int number, char* fileName,
                    TTownType* townTypes, FileTime fileTime)
        : CNetMsg(RS_MAP_FILE_NAME, sizeof(CMapFileNameMsg))
    {
        m_randomMapList = flag;
        m_nbr = number;
        strncpy(m_mapFileName, fileName, 0x3c);
        m_fileTime = fileTime;
        memcpy(m_townType, townTypes, sizeof(m_townType));
    }
};

// E:\gamedcs\singleselectionwindow.cpp:605
class CMapHeaderRequestMsg : public CNetMsg {
public:
    unsigned char m_randomMapList;  // +0x14
    int m_nbr;          // +0x18

    // Retail widened the DC (nbr) ctor with the list-select flag; number is
    // stored before flag.
    DC_ADDRESS(0x147cec, 0x30)
    DC_LOC(605, 4)
    CMapHeaderRequestMsg(unsigned char flag, int number)
        : CNetMsg(RS_MAP_HEADER_REQUEST, sizeof(CMapHeaderRequestMsg))
    {
        m_nbr = number;
        m_randomMapList = flag;
    }
};

// E:\gamedcs\singleselectionwindow.cpp:616
class CReqHeaderConfirmMsg : public CNetMsg {
public:

    DC_ADDRESS(0x147d1c, 0x28)
    DC_LOC(616, 3)
    CReqHeaderConfirmMsg()
        : CNetMsg(RS_REQ_HEADER_CONFIRM, sizeof(CReqHeaderConfirmMsg))
    {
    }
};

// E:\gamedcs\singleselectionwindow.cpp:626
class CHeaderConfirmMsg : public CNetMsg {
public:

    DC_ADDRESS(0x147d44, 0x28)
    DC_LOC(626, 3)
    CHeaderConfirmMsg()
        : CNetMsg(RS_HEADER_CONFIRM, sizeof(CHeaderConfirmMsg))
    {
    }
};

// E:\gamedcs\singleselectionwindow.cpp:638
class CSortMapsMsg : public CNetMsg {
public:
    int m_how;        // +0x14
    int m_direction;  // +0x18

    // Inlined at SortMaps's host-broadcast site.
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

    // SetFilter expands this ctor at its host-broadcast site.
    DC_ADDRESS(0x147da4, 0x30)
    DC_LOC(651, 4)
    CSetFilterMsg(int size)
        : CNetMsg(RS_SET_FILTER, sizeof(CSetFilterMsg))
    {
        m_filterSize = size;
    }
};

// E:\gamedcs\singleselectionwindow.cpp:663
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

// E:\gamedcs\singleselectionwindow.cpp:676
class CRequestHeroFaceReplyMsg : public CNetMsg {
public:
    int m_pos;   // +0x14
    int m_heroFace;  // +0x18

    VA(0x0058e6c0, 0x31)  // retained retail body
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

// E:\gamedcs\singleselectionwindow.cpp:690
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

// E:\gamedcs\singleselectionwindow.cpp:703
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

// E:\gamedcs\singleselectionwindow.cpp:717
// The full-roster broadcast (DC ctor takes both player arrays); the
// receiver reads the human records at +0x14 and the computer block at
// +0x3f4.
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

// E:\gamedcs\singleselectionwindow.cpp:744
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

// The join announcement: the joining player's full CNetPlayerInfo
// record plus a version string tail. OnNewPlayerMsg reads the record
// at +0x14, the name at +0x18 and gates on the version at +0x34; the
// sender's dpid rides the CNetMsg field_04 slot.
class CNewPlayerMsg : public CNetMsg {
public:
    CNetPlayerInfo m_playerInfo;  // +0x14 (dpid/sName/version int)
    char m_version[20];           // +0x34

    // Inlined into SetupNewGameMode;
    // its CNetPlayerInfo member's default constructor stays out of line.
    DC_ADDRESS(0x147f90, 0xa8)
    DC_LOC(758, 5)
    CNewPlayerMsg(CNetPlayerInfo* pPlayerInfo, char* version)
        : CNetMsg(RS_NEW_PLAYER, sizeof(CNewPlayerMsg))
    {
        m_playerInfo = *pPlayerInfo;
        strncpy(m_version, version, sizeof(m_version));
    }
};

// Complete's retail-only 1083 opener for the random-map header list. It is the compact
// count-only sibling of DC's original 1024 message above.
class CRandomMapHeaderInfoInitMsg : public CNetMsg {
public:
    unsigned long m_numMaps;  // +0x14

    CRandomMapHeaderInfoInitMsg(unsigned long numMaps)
        : CNetMsg(RS_RANDOM_MAP_HEADER_INFO_INIT,
                  sizeof(CRandomMapHeaderInfoInitMsg))
    {
        m_numMaps = numMaps;
    }
};

// The host's notice that it is generating a random map: a bare 1082 header.
// The /Od SoD 3.1 game keeps its constructor behind OnBeginGame (0x683e50),
// the only user.
class CRandomMapGeneratingMsg : public CNetMsg {
public:
    CRandomMapGeneratingMsg()
        : CNetMsg(RS_RANDOM_MAP_GENERATING, sizeof(CRandomMapGeneratingMsg))
    {
    }
};

VA(0x00577880, 0xC2)
MAC_ADDRESS(0x16e61c, 0xa4)
bool CGameHeaderInfoMsg::read(TAbstractFile* infile)
{
    m_randomMapList = readValue<char>(infile) != 0;
    m_nbr = readValue<int>(infile);
    return m_headerInfo.read(infile);
}

VA(0x00577950, 0xBE)
MAC_ADDRESS(0x16e6c0, 0x88)
OD_ADDRESS(0x669de0, 0x4a)
bool CGameHeaderInfoMsg::write(TAbstractFile* outfile) const
{
    writeValue<char>(outfile, m_randomMapList);
    writeValue<int>(outfile, m_nbr);
    return const_cast<GameSelectionHeadersStruct&>(m_headerInfo).write(outfile);
}

VA(0x00577A10, 0x1A)
MAC_ADDRESS(0x16e748, 0x38)
OD_ADDRESS(0x669e40, 0x2b)
bool CNewMapHeaderInfoMsg::read(TAbstractFile* infile)
{
    return !m_mapHeader.Load(infile, 42);
}

VA(0x00577A30, 0x18)
MAC_ADDRESS(0x16e780, 0x34)
OD_ADDRESS(0x669e80, 0x29)
bool CNewMapHeaderInfoMsg::write(TAbstractFile* outfile) const
{
    return !const_cast<NewSMapHeader&>(m_mapHeader).Save(outfile);
}

// The three game-selection description tables: each caches a fixed-count
// prefix of a text resource into a flat char*[] the info panels index. The
// copy loop mirrors events.obj's InitializeArtifactEventText - the induction
// variable runs the byte offset from 4 and stores through (array - 4), and
// retail reloads Text._First every iteration because the store could alias
// it. Array base = store displacement + 4 (the events precedent).
// Dreamcast publishes the four as external globals VCDescriptions,
// VictoryText, LCDescriptions and LossText, and the duration resource as
// TurnDurationText; its pointer is also const there, which
// InitializeTurnDurationText's store rules out here.
DATA(0x0069fc28) TTextResource* VCDescriptions;
DATA(0x0069fb70) const char* VictoryText[14];
DATA(0x0069fbf4) TTextResource* LCDescriptions;
DATA(0x0069fc18) const char* LossText[4];
// External linkage is retail-proven: scenarioinfo.obj reads the same table
// while constructing CScenarioInfoDlg.
DATA(0x0069fb14) const TTextResource* TurnDurationText;
DATA(0x0069fb44) const char* TurnDurations[11];
// Player colour letters for the per-slot "adopb2%c.def" buttons and the
// constructor's panel/flag loaders. Retail keeps these eight bytes without a
// terminator in .rdata at 0x641ae0 and indexes them from the constructor; the
// pooled "rbygopts" literal at 0x6831a8 is a separate object read by
// scenarioinfo.obj.
DATA(0x00641ae0) static const char g_playerColorLetters[kNumPlayers] = {
    'r', 'b', 'y', 'g', 'o', 'p', 't', 's'
};
// Eleven rows, one per TurnDurations entry: the last, unlimited, is 0
// minutes. Retail holds that zero at 0x641b10, ending this object's own
// .rdata ahead of type_map_creation_bar's vtable (0x641b14).
DATA(0x00641ae8) static const int g_turnDurationMinutes[11] = {
    1, 2, 4, 6, 8, 10, 15, 20, 25, 30, 0
};

// The live TSingleSelectionWindow (set for the dialog's lifetime; every
// widget callback and net handler reaches the window through it). All 35
// retail references sit inside this TU's span, so the cell is file-static.
// Descriptive name from the constructor and the callbacks; original unknown.
// Name fits retail's .bss order; no native spelling.
DATA(0x0069fbe8) static TSingleSelectionWindow* g_scenarioSelectionWindow;

// DC's `campaignMode` byte survives as this Complete cell.  The
// selected campaign row forces the unlimited (10) duration after transfer.
DATA(0x0069fd90) bool campaignMode;

// E:\gamedcs\singleselectionwindow.cpp:773
class CBadVersionMsg : public CNetMsg {
public:
    char m_version[20];   // +0x14
    // Extent 80 byte-proven by OnGameHeaderInfoInitMsg's reply: the
    // strncpy bound 0x50 AND the inlined ctor's 0x78 size dword agree.
    char m_errText[80];   // +0x28, format string

    // Both source builds construct the header, then copy the two bounded
    // strings (20/80 bytes).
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

// Dreamcast puts its qsort comparisons between the description loaders
// and slider callbacks (lines 890..948). Complete uses six std::sort
// predicates. SortMaps passes saveGameMode || loadMode for the name and
// version comparisons. The class names are provisional.
//
// SoD 3.1 emits each operator after its _Unguarded_insert at 0x689e10,
// 0x68a290, 0x68a610, 0x68a980, 0x68acd0 and 0x68b030. Complete keeps
// five operators in template order and expands the size comparison
// at every call.

struct TSortMapsByVictory {
    unsigned char m_direction;  // +0
    TSortMapsByVictory(unsigned char dir) { m_direction = dir; }

    VA(0x00591cb0, 0x33)
    OD_ADDRESS(0x68acd0, 0x4e)
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const
    {
        int typeA = a.m_header.m_victoryCondition.Type;
        int typeB = b.m_header.m_victoryCondition.Type;

        if (m_direction)
            return typeB < typeA;
        return typeA < typeB;
    }
};

struct TSortMapsByLoss {
    unsigned char m_direction;  // +0
    TSortMapsByLoss(unsigned char dir) { m_direction = dir; }

    VA(0x00592030, 0x33)
    OD_ADDRESS(0x68b030, 0x4e)
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const
    {
        int typeA = a.m_header.m_lossCondition.Type;
        int typeB = b.m_header.m_lossCondition.Type;

        if (m_direction)
            return typeB < typeA;
        return typeA < typeB;
    }
};

struct TSortMapsBySize {
    unsigned char m_direction;  // +0
    TSortMapsBySize(unsigned char dir) { m_direction = dir; }

    // BY_SIZE has NO out-of-line row: retail expands `header.Size` (+0x18) at
    // every site, including the two inside _Sort_0 BY_SIZE (0x591310).
    // Retail loads both size operands before selecting direction (0x592f3b).
    // Named values preserve that source evaluation order and close the three
    // size-sort algorithms without changing their library bodies.
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const
    {
        int sizeA = a.m_header.Size;
        int sizeB = b.m_header.Size;
        if (m_direction)
            return sizeB < sizeA;
        return sizeA < sizeB;
    }
};

struct TSortMapsByPlayers {
    unsigned char m_direction;  // +0
    TSortMapsByPlayers(unsigned char dir) { m_direction = dir; }

    VA(0x00590e00, 0x4F)
    OD_ADDRESS(0x68a290, 0x68)
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const
    {
        int rankA = a.m_header.numPlayers * 10 + a.m_header.maxNumHumanPlayers;
        int rankB = b.m_header.numPlayers * 10 + b.m_header.maxNumHumanPlayers;

        if (m_direction)
            return rankB < rankA;
        return rankA < rankB;
    }
};

// Give autosaves a leading space so they sort first.
//
// The two concatenation targets at 0x5903b0 are [ebp-0x104] for a
// and [ebp-0x204] for b.
// VC6 schedules the second member store first in SortMaps (0x5850b4).
// Assigning byFileName first in the source leaves both loads late.
struct TSortMapsByName {
    unsigned char m_direction;  // +0
    // Kept a byte (with `byFileName`): as bool the by-name
    // _Unguarded_partition drops.
    unsigned char m_byFileName;  // +1
    TSortMapsByName(unsigned char dir, unsigned char byFileName)
    {
        m_direction = dir;
        m_byFileName = byFileName;
    }

    VA(0x005903b0, 0x13D)
    OD_ADDRESS(0x689e10, 0x134)
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const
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

// For equal versions, _Median, _Unguarded_partition and _Unguarded_insert
// call the name comparison with the address of the version predicate
// itself. This identifies TSortMapsByName as the base class.
struct TSortMapsByVersion : public TSortMapsByName {
    TSortMapsByVersion(unsigned char dir, unsigned char byFileName)
        : TSortMapsByName(dir, byFileName)
    {
    }

    VA(0x00591190, 0x180)
    OD_ADDRESS(0x68a610, 0x62)
    bool operator()(const GameSelectionHeadersStruct& a,
                    const GameSelectionHeadersStruct& b) const
    {
        if (a.m_header.iVersion == b.m_header.iVersion)
            return TSortMapsByName::operator()(a, b);

        if (m_direction)
            return b.m_header.iVersion < a.m_header.iVersion;
        return a.m_header.iVersion < b.m_header.iVersion;
    }
};

// The three slider callbacks sit here in Dreamcast (lines 985..994, ahead
// of CNetPlayerHandler) and Mac. VC6 defers each file-static body until
// the window constructor takes its address, so retail links them behind
// that constructor's first inline callees (0x57c7d0..0x57c990).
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

// Dreamcast: the two seat-array constructions, the four seat counters and
// the human-seat colour / computer-seat name loop. DC1014 stores at
// this+i*120+112 (humanPlayers[i].m_color); DC1015 copies into the second
// array. Inlined in the window constructor.
DC_ADDRESS(0x1303fc, 0xac)
MAC_ADDRESS(0x16ecc8, 0xd4)
DC_LOC(1005, 13)
CNetPlayerHandler::CNetPlayerHandler()
{
    m_playersCount = 0;
    m_playerPos = -1;
    m_unused = -1;
    m_assignedPos = -1;
    for (int i = 0; i < kNumPlayers; ++i) {
        m_humanPlayers[i].m_color = i;
        strcpy(m_computerPlayers[i].sName, (*GameText)[GENERAL_TEXT_DEFAULT_PLAYER_NAME]);
    }
}

// Native SetNextPlayer public: QAA_NH@Z (DC file 0x5edf0f).
VA(0x00577ae0, 0xd0)
DC_ADDRESS(0x1304a8, 0x15c)
MAC_ADDRESS(0x16ee14, 0x120)
DC_LOC(1020, 56)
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

    for (int i = start; i < kNumPlayers; ++i) {
        if (m_humanPlayers[i].IsHuman()) {
            m_assignedPos = m_humanPlayers[i].m_playerPos;
            m_humanPlayers[i].m_playerPos = pos;
            m_humanPlayers[i].m_heroIndex = -1;
            m_humanPlayers[i].m_townType = -1;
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

// DC GetCompPlayerInPos; OnUpdatePlayerPosMsg calls it at DC source line
// 7644.
DC_ADDRESS(0x130654, 0x1a)
MAC_ADDRESS(0x16ef6c, 0x14)
DC_LOC(1089, 3)
CNetPlayerHandlerPlayer* CNetPlayerHandler::GetCompPlayerInPos(int pos)
{
    return &m_computerPlayers[pos];
}

// Native AddNewPlayer public: QAA_NPAVCNetPlayerInfo@@@Z (DC file 0x5f1277).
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
            m_humanPlayers[i].m_version = pNetPlayer->m_version;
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
    if (netPos == -1)
        return false;

    m_humanPlayers[netPos].Clear();
    return true;
}

// DC GetGamePos: the netPos local, an early `return -1` on the not-found
// arm and the playerPos load as the fall-through.
DC_ADDRESS(0x130778, 0x3c)
MAC_ADDRESS(0x16f0b4, 0x48)
DC_LOC(1138, 8)
int CNetPlayerHandler::GetGamePos(unsigned long dpid)
{
    int netPos = GetNetPos(dpid);
    if (netPos == -1)
        return -1;
    return m_humanPlayers[netPos].m_playerPos;
}

// AddNewPlayer calls this helper at DC1104; inlined in retail.
// Native PlayerExists public: QAA_NK@Z (DC file 0x5f186b).
DC_ADDRESS(0x1307b4, 0x26)
MAC_ADDRESS(0x16f0fc, 0x34)
DC_LOC(1148, 6)
bool CNetPlayerHandler::PlayerExists(unsigned long dpid)
{
    if (GetNetPos(dpid) != -1)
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
        if (pPlayer && pPlayer->m_heroIndex != -1) {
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
    return -1;
}

// DC1205 obtains the human in this seat and DC1208 unassigns it.
// Native SetComputer public: QAA_NH@Z (DC file 0x615eaf).
DC_ADDRESS(0x1308d8, 0x2c)
DC_LOC(1204, 8)
bool CNetPlayerHandler::SetComputer(int pos)
{
    CNetPlayerHandlerPlayer* pPlayer = GetPlayerInPos(pos);
    if (pPlayer)
        pPlayer->m_playerPos = -1;
    return true;
}

DC_ADDRESS(0x130904, 0x64)
MAC_ADDRESS(0x16f240, 0x58)
DC_LOC(1214, 9)
int CNetPlayerHandler::GetUnassignedPlayerPos()
{
    for (int i = 0; i < kNumPlayers; ++i) {
        if (m_humanPlayers[i].IsHuman() && m_humanPlayers[i].m_playerPos == -1)
            return i;
    }
    return -1;
}

// DC1226..1242 records count/i, IsHuman and the optional assigned-seat test.
DC_ADDRESS(0x130968, 0x88)
MAC_ADDRESS(0x16f298, 0x68)
DC_LOC(1225, 19)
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

class CNewPlayerUpdateProc {
public:
    unsigned long m_dpid;           // +0x04
    int m_nextHeader;               // +0x08, next row to send
    // Complete widens DC's CAutoArray<int> requests to an eight-byte pair.
    // The vector occupies +0x0c..+0x1b; 0x583ef0 releases and clears its
    // pointer triple at +0x10/+0x14/+0x18. Preserve the native container.
    std::vector<SHeaderRequest> m_requests;
    unsigned long m_lastSendTime;   // +0x1c, Tick's 75-tick throttle
    bool m_finished;                // +0x20, Tick-loop delete gate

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

    // Dreamcast line 1346 queues an allocated integer. Complete queues
    // a flag and number by value. SoD emits both header helpers directly
    // after their manager callers at 0x6809b0 and 0x680b00.
    void HeaderRequested(unsigned char flag, int number)
    {
        SHeaderRequest req;
        req.m_randomMapList = flag;
        req.m_number = number;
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
            msg.sendToDPID(m_dpid, true, true);
        }
        m_requests.clear();
    }

    virtual void Finish();   // slot 2, 0x5795a0
};

// Complete's derived map-list implementation for the added 1083
// random-map header protocol. Its separate vtable and constructor are
// retail-only.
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
MAC_ADDRESS(0x16f300, 0x68)  // anchor-vtable t_map_list_update vtbl 0x641d38 slot0; Complete-only 0x43b header-count msg from the +0x1044/+0x1048 pair
OD_ADDRESS(0x66a960, 0x44)
void t_map_list_update::Go()
{
    CRandomMapHeaderInfoInitMsg msg(
        g_scenarioSelectionWindow->m_randomMapHeaders.size());
    TransmitRemoteDataDPID(&msg, m_dpid, false, true);
}

// Stream up to five header rows per throttle window at the joining
// player. Complete adds this random-map header override; the Dreamcast base
// Tick (singleselectionwindow.cpp:1283..1337) supplies the elapsed helper,
// one initial count guard, bounded loop and request/confirmation boundaries.
VA(0x00577DE0, 0x228)
MAC_ADDRESS(0x16f368, 0x49c)  // anchor-vtable vtbl 0x641d38 slot1 - the slot WindowHandler's inlined Man::Tick dispatches; Complete-only override shaped from the Dreamcast base Tick at 0x148130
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
                1, m_nextHeader, header.m_setup.cFilename,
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

VA_COMPGEN(0x00578290, 0x1AB, IMPLICIT_DTOR, GameSelectionHeadersStruct)  // anchor-callee _Destroy 0x58f080 + ~vector 0x58ea70 loop over it per element; EH-framed teardown of the +0x700 SavedGameHeader-shaped tail, dc-none (compiler-generated)

VA_COMPGEN(0x00578440, 0x312, IMPLICIT_COPY_ASSIGN, GameSelectionHeadersStruct)
MAC_COMPGEN_ADDRESS(0x16f8b8, 0x2c0, IMPLICIT_COPY_ASSIGN, GameSelectionHeadersStruct)  // anchor-callee SortMaps' erase move-loop calls it per element (thiscall, one stack arg); memberwise head copies the version/isPlayable/difficulty/numPlayers run, dc-none (compiler-generated)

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
        g_scenarioSelectionWindow->loadMode);
    TransmitRemoteDataDPID(&initMsg, m_dpid, false, true);
}

// The original 1024 header stream. Dreamcast CodeView proves the i local,
// the two block-scoped msg locals, ElapsedSince throttle, conditional
// CGameHeaderInfoMsg/CMapFileNameMsg constructors, request-drain helper and
// confirmation helper. The header row is bound once, as in the
// t_map_list_update override.
VA(0x00578A90, 0x370)
DC_ADDRESS(0x148130, 0x208)
MAC_ADDRESS(0x16ffc0, 0x68c)  // anchor-vtable CNewPlayerUpdateProc vtbl 0x641d44 slot1
OD_ADDRESS(0x66b6b0, 0x1e7)
DC_LOC(1282, 57)
void CNewPlayerUpdateProc::Tick()
{
    if (GameTime::ElapsedSince(m_lastSendTime) < 75)
        return;

    if (m_nextHeader < g_scenarioSelectionWindow->m_fileHeaders.size()) {
        for (int i = 0; i < 5; ++i) {
            if (g_scenarioSelectionWindow->loadMode) {
                CGameHeaderInfoMsg msg(
                    0, m_nextHeader,
                    &g_scenarioSelectionWindow->m_fileHeaders[m_nextHeader]);
                msg.sendToDPID(m_dpid, true, true);
            } else {
                GameSelectionHeadersStruct& header =
                    g_scenarioSelectionWindow->m_fileHeaders[m_nextHeader];
                CMapFileNameMsg msg(
                    0, m_nextHeader, header.m_setup.cFilename,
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

VA_COMPGEN(0x005792C0, 0x2D1, IMPLICIT_COPY_ASSIGN, SavedGameHeader)
MAC_COMPGEN_ADDRESS(0x17064c, 0x2c8, IMPLICIT_COPY_ASSIGN, SavedGameHeader)

// SoD 3.1 keeps the constructor between SliderFileMenu and CChatSlider
// (0x670530). The destructor first appears with the selection window
// destructor at 0x6796d0, immediately ahead of the two procedure
// destructors. Defining it and Tick outside the class emits the
// procedure destructor before Finish in Complete.
class CNewPlayerUpdateMan {
public:
    // Dreamcast's destructor calls CNewPlayerUpdateProc's scalar deleting
    // destructor, fixing the source element type. Complete's retail-only
    // t_map_list_update still converts to this immediate base.
    CNewPlayerUpdateProc* m_procs[kNumPlayers];

    VA(0x0057C9B0, 0x12)
    DC_ADDRESS(0x148678, 0x30)
    OD_ADDRESS(0x670530, 0x3d)
    DC_LOC(1435, 6)
    CNewPlayerUpdateMan()
    {
        int i;
        MEMSET(m_procs, 0, sizeof(m_procs), i);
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

    // Provisional Complete-only transfer owner, inferred from HandleNetMsg's
    // retained t_map_list_update ctor and the NewPlayer slot protocol.
    void requestRandomMapHeaders(unsigned long dpid)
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
    void HeaderRequested(unsigned long dpid, unsigned char flag, int number)
    {
        CNewPlayerUpdateProc* pProc = GetProc(dpid);
        if (pProc)
            pProc->HeaderRequested(flag, number);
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

    DC_ADDRESS(0x148960, 0x38)
    DC_LOC(1533, 9)
    int GetFirstAvailable()
    {
        for (int i = 0; i < kNumPlayers; ++i)
            if (m_procs[i] == NULL)
                return i;
        return -1;
    }

protected:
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

// E:\gamedcs\singleselectionwindow.cpp:1569
// The chat slider (only chatSlider is one; the file and duration sliders
// are plain `slider`s). DC gives it a `slider` base and a
// SetResolution/SetState override pair (slots 13/14 of the 0x241b8c vtable).
// Both bodies read the slider base fields retail's slider.obj proves
// (numStates +0x48, currentState +0x3c, oldState +0x38, knobPos +0x40,
// knobRange +0x44). CChatSlider introduces no field either body reaches.
class CChatSlider : public slider {
public:

    DC_ADDRESS(0x148a48, 0x90)
    DC_LOC(1569, 4)
    CChatSlider(int x, int y, int w, int h, int id, int num,
                TSliderFunction func, EGraphics graphics, int page)
        : slider(x, y, w, h, id, num, func, graphics, page, false)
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

// E:\gamedcs\singleselectionwindow.cpp:1618
// The chat text widget. It snapshots the screen region under itself into a
// CChatSave (Bitmap16Bit + a saved flag at +0x38, the CTextEntrySave shape)
// so Draw restores the background before repainting. m_save at +0x50; vtable
// 0x241bdc overrides slot 4 (Draw vs the textWidget base).
class CChatWidget : public textWidget {
public:
    class CChatSave : public Bitmap16Bit {
    public:
        bool m_saved;  // +0x38

        // DC1618 constructs the base; DC1621 assigns the flag in the body.
        DC_ADDRESS(0x148bec, 0x64)
        DC_LOC(1618, 5)
        CChatSave(int w, int h) : Bitmap16Bit(w, h)
        {
            m_saved = false;
        }

        // singleselectionwindow.cpp:1625. DC1626 sets the
        // flag before DC1627 calls Bitmap16Bit's bitmap overload.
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

    // DC1676..1681 calls IsSaved, SaveBackground/RestoreBackground, then
    // textWidget::Draw.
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

    // singleselectionwindow.cpp:1685. DC1686/1687 is the
    // null-return guard; DC1689 calls the nested Save with parent offsets.
    DC_ADDRESS(0x148e48, 0x50)
    DC_LOC(1685, 6)
    void SaveBackground() const
    {
        if (!m_save)
            return;
        m_save->Save(parentWindow->x + x,
                     parentWindow->y + y);
    }

    // singleselectionwindow.cpp:1693. DC1695 calls the bitmap-object Draw
    // overload.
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

// E:\gamedcs\singleselectionwindow.cpp:1741
// The lobby chat-entry subtype. Dreamcast proves the class and its IgnoreKey
// override; retail's constructor call proves it has no additional fields.
class CSingleSelectionChatEdit : public CChatEdit {
public:

    DC_ADDRESS(0x148f98, 0xbc)
    DC_LOC(1741, 3)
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
        case KEYCODE_KP_8:
        case KEYCODE_KP_9:
        case KEYCODE_KP_2:
        case KEYCODE_KP_3:
            return true;
        default:
            return false;
        }
    }
};

// E:\gamedcs\singleselectionwindow.cpp:1805
// The lobby player-name editor (one per name row, widget ids 353..360).
// vtable 0x241c14 overrides slot 11 (OnKillFocus) and slot 15 (OnKeyPress);
// both bodies expand the ordinary commit helper OnEnter, which DC keeps
// out of line (dc 0x149238).
class CEnterNameEdit : public textEntryWidget {
public:

    // DC1805's public proves EJustify here; the base independently takes
    // unsigned justification. Preserve that ordinary enum conversion.
    DC_ADDRESS(0x149124, 0xbc)
    DC_LOC(1805, 3)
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

    // With the player update helpers in their classes, defining the
    // sort operators separately at the end of the file changes four bytes
    // here. Keeping the operators in the local functors recovers them.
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

    // Both overrides expand this name-commit helper.
    // The committed name lands in three places: the lobby slot record, the
    // persisted prefs nickname, and the row's read-only name text widget
    // (id pos+345). player->sName on the not-found path is address arithmetic
    // only, exactly as retail compiles it.
    DC_ADDRESS(0x149238, 0x58)
    DC_LOC(1820, 8)
    int OnEnter()
    {
        int pos;
        pos = id - TSingleSelectionWindow::PLAYER_NAME_EDIT_1;
        hide();
        g_scenarioSelectionWindow->OnNameChange(pos, GetText());
        return 1;
    }

    // Dreamcast reads struct.h, TextWdgt.h, game.h and remote.h before
    // SingleSelectionWindow.h. Reading the window first swaps the two
    // reloads here.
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

// E:\gamedcs\singleselectionwindow.cpp:1887
// The save-filename editor. vtable 0x241c60 overrides slot 15 (OnKeyPress)
// and slot 16 (IgnoreKey).
class CSaveGameEdit : public textEntryWidget {
public:

    DC_ADDRESS(0x14930c, 0xbc)
    DC_LOC(1887, 3)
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

    // A shifted period falls through to the keys rejected unconditionally.
    // Dreamcast lines 1901-1913 and SoD 0x6710d0 retain both returns.
    VA(0x0057cfe0, 0xCF)
    DC_ADDRESS(0x1493c8, 0x14c)
    MAC_ADDRESS(0x186b1c, 0xec)
    OD_ADDRESS(0x6710d0, 0x112)
    DC_LOC(1892, 37)
    virtual bool IgnoreKey(message& msg)
    {
        switch (msg.codeX) {
        case KEYCODE_KP_DECIMAL:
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
        case KEYCODE_KP_8:
        case KEYCODE_KP_9:
        case KEYCODE_KP_2:
        case KEYCODE_KP_3:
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
        if (stricmp(GetText(), g_newGameFileName) != 0
                && g_scenarioSelectionWindow->currentMap != -1)
            g_scenarioSelectionWindow->SetCurrentMap(-1, true);
        return ret;
    }
};

// DC and Mac show no accessor calls in either body. SendSetupInfo copies
// the flag and the eight random-map options into the message one field at
// a time; memcpy (rep movsd) or passing them through the CNewSetupInfoMsg
// constructor do not match.
VA(0x005795A0, 0x2CA)
DC_ADDRESS(0x1484c8, 0x1b0)
MAC_ADDRESS(0x170950, 0x240)  // anchor-vtable CNewPlayerUpdateProc vtbl 0x641d44 slot2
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
        CClickMsg clickMsg(129);
        TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
    } else {
        if (g_scenarioSelectionWindow->inScenarioOptions) {
            CClickMsg clickMsg(128);
            TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
        } else if (g_scenarioSelectionWindow->m_inRandomMapOptions) {
            CClickMsg clickMsg(130);
            TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
        }
    }

    CClickMsg clickMsg(gpGame->sSetup.difficulty + 107);
    TransmitRemoteDataDPID(&clickMsg, m_dpid, false, true);
    g_scenarioSelectionWindow->SendPlayerPositions(m_dpid);
    g_scenarioSelectionWindow->CheckFaces();
    g_scenarioSelectionWindow->SendPlayerFaces();
}

// DC's allies/enemies and generic flag widget are widget*, not pointers to
// their allocated subclasses. Retail and DC2055 require a boolean backdrop
// choice, not Random(0,50). DC2187/2383/2404/2405 and retail pass null
// initial text to the scenario rows, chat and name lists; DC2201/retail use
// vertical save-name centering. DC2600/2601 supplies the bonus-before-face
// loop order; raw NB11 places allies/enemies and the begin/back-button
// locals in their own phases. DC and retail reuse tempName[100] for the
// handicap, panel and flag filenames (retail's 0x314 frame). The option rows
// index their coordinates directly (base 133, explicit subtract 3); that PC
// expression is inferred, DC uses other coordinates. The chat block follows,
// not nests in, the options block: retail's options test jumps to the chat
// test on the save-mode exit and past it only on the threaded load or
// non-network exit. The panel/flag loaders index g_playerColorLetters
// (relocations to 0x641ae0), not the pooled "rbygopts" literal.
// Byte-flat and kept as they are: the DC local spellings w/tempText/t, DC's
// headerFont local, in- or out-of-class header sound-service definitions.
// Rejected: DC-ordered function-scope declarations (96.07%).
// FLAGGED (kept for 100%): the twenty text lookups call GetText. The /Od
// SoD 3.1 body calls operator[] at all twenty, but with operator[] (its
// GetText forwarder nested) the player Init loop and the hero-portrait load
// take the other SIB order (99.9948%); any ten or more GetText sites restore
// retail. Exact at ce6b7776a with GetText, lost when 2cd606bc8 changed them.
// 2026-12-11 (lane OG2): with operator[] at all twenty, `vc6 states` finds
// no state: every inline decision is already retail's (root cb 9229), and
// rotate, color, handles (any shift) and addr leave 99.99. The two residues
// are operand orders: the Init loop's `[eax + esi + d]` (retail esi first)
// and the portrait load's `[edi + edx + d]` (retail edx first).
VA(0x00579960, 0x2d63)
DC_ADDRESS(0x1309f0, 0x4d6c)
MAC_ADDRESS(0x170b90, 0x4a20)  // anchor-callee CAdvPopup base ctor + embedded header/player/net-handler construction; tail proven by the retail preload/setup call run at +0x2a56..+0x2d45;
DC_LOC(1953, 680)
TSingleSelectionWindow::TSingleSelectionWindow(int gameMode)
    : CAdvPopup(0, 0, 800, 600, 0)
{
    int i;
    StartMouseThread();

    campaignMode = (gpWindowManager->dialogReturn
                        == SINGLE_SELECTION_LAUNCHED_FROM_CAMPAIGN
                    || gbInCampaign != 0);
    g_scenarioSelectionWindow = this;
    saveGameMode = false;
    loadMode = false;
    m_randomMapMode = false;
    g_scenarioListVisibleRows = 18;

    m_commonGameContext = g_installedGameContext;
    m_townHeadingId = STARTING_TOWN_HEADER_ID;
    if (g_installedGameContext == GAME_CONTEXT_AB
        || g_installedGameContext == GAME_CONTEXT_COMPLETE)
        m_townHeadingId = SSW_AB_STARTING_TOWN_HEADER;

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
        DATA_COMPGEN(0x00683688, selectionWindowIsHostLog,
                     "TSingleSelectionWindow::IsHost()=%d"),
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
    // DC2033: the named heading color precedes GetGameVersion.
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

    Widgets.reserve(111);

    sprintf(gText, "gamselb%d.pcx", Random(1, 100) < 51);
    // Complete's separate 16-bit backdrop has no recorded DC local name.
    bitmapBorder16* backdrop = new bitmapBorder16(
        0, 0, 800, 600, 100, gText, 0x800);
    Widgets.push_back(backdrop);
    backdrop->borderBitmap16->Draw(0, 0, backdrop->borderBitmap16->GetWidth(),
        backdrop->borderBitmap16->GetHeight(), gpWindowManager->screenBitmap,
        backdrop->x + x, backdrop->y + y, false);

    // DC2072..2095 reuses bitmapBorder* tempBack for drawn AND hidden
    // backgrounds. Its stored owner is distinct from the handicap widget w.
    bitmapBorder* tempBack = new bitmapBorder(
        396, 6, 370, 585, 100, "GSelPop1.pcx", 0x800);
    // DC2073 names push_back; retain the canonical append rather than the
    // earlier insert(end(), ...) spelling chosen only for its inline depth.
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
    // DC2126..2143: the two team headings share this lexical phase.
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

    // SoD 3.1 /Od 0x66cd78: the hotspot is the else arm of an empty test.
    if (saveGameMode || (loadMode && !IsMultiPlayer())) {
    } else {
        Widgets.push_back(new CHotspotWidget(456, 402, 310, 25, FLAG_RCLICK_ID));
    }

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
               DATA_COMPGEN(0x006603ec, saveExtensionDot, "."));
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

    // Retail loads 480 unconditionally and overwrites it under saveGameMode
    // (`mov esi,0x1e0 / test al,al / je / mov esi,0x1ac`); the ternary
    // spelling folds the pair branchlessly and loses the je.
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
    if ((!loadMode && !saveGameMode) || (loadMode && IsMultiPlayer())) {
        durationSlider = new slider(
            58, 557, 194, 16, SLIDER_DURATION_ID, 11, SliderDuration,
            slider::BLUE, 0, false);
        durationSlider->hide();
        Widgets.push_back(durationSlider);

        for (i = 0; i < kNumPlayers; ++i) {
            sprintf(flagName, "AOFLGB%c.DEF", flagColors[i]);
            Widgets.push_back(new button(
                14 - x, 130 - y + i * 50, 42, 50, 263 + i,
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
                "smalfont.fnt", font::PRIMARY, HERO_SETTING_1_ID + i,
                font::CENTER_JUSTIFIED, 0, 8));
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
                    NULL, 0, PLAYER_NAME_EDIT_1 + i, 0x100, 0, 7, 5);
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

        chatEdit = new CSingleSelectionChatEdit(
            415, 259, 334, 16, 127, "",
            "smalfont.fnt", font::WHITE, font::LEFT_JUSTIFIED,
            "ircentry.pcx", 0, CHAT_ENTRY_ID, 0x100, 0, 7, 5);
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

    // DC2445..2490: resource/key selection and both navigation buttons.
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
    // Retail proves both the GetCurrentScenario boundary and this duplicated
    // button-construction source family. Keep the header accessor inline:
    // this large caller naturally retains the call and emits its exact COMDAT.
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
    for (; i < randomPortrait; ++i)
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

    SetHelpText(gSingleSelectionHelp + 4, 104, HELP_END + 1, false);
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

VA_COMPGEN(0x0057ca50, 0x21, SCALAR_DELETING_DTOR, CChatSlider)

VA_COMPGEN(0x0057ca80, 0x05, IMPLICIT_DTOR, CChatSlider)
MAC_COMPGEN_ADDRESS(0x18669c, 0x60, IMPLICIT_DTOR, CChatSlider)

VA_COMPGEN(0x0057cb40, 0x21, SCALAR_DELETING_DTOR, CChatSave)

VA_COMPGEN(0x0057cb70, 0x21, SCALAR_DELETING_DTOR, CChatWidget)

// Slot zero of the lobby chat editor's vtable; Dreamcast's wrapper calls the
// empty derived destructor then operator delete (dc 0x1490d0).
VA_COMPGEN(0x0057cd90, 0x21, SCALAR_DELETING_DTOR,
           CSingleSelectionChatEdit)
MAC_COMPGEN_ADDRESS(0x1865b8, 0x6c, SCALAR_DELETING_DTOR, CSingleSelectionChatEdit)

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x186abc, 0x60, IMPLICIT_DTOR, CSaveGameEdit)

// Mac retains this helper as guarded returns; retail inlines it in
// GetHeaders and OnMapFileNameMsg. Defined behind CSaveGameEdit::OnKeyPress,
// where the /Od SoD 3.1 game has it (0x6713b0): its body, which /OPT:REF
// drops, emits "random_maps" there, and retail's literal stands between
// the IsHost trace and the random-map option names (0x6836ac).
MAC_ADDRESS(0x175674, 0x48)
char* TSingleSelectionWindow::getHeaderDirectory()
{
    if (m_randomMapMode)
        return const_cast<char*>(DATA_COMPGEN(0x006836ac, randomMapsDir, "random_maps"));
    if (loadMode || saveGameMode)
        return const_cast<char*>(DATA_COMPGEN(0x00677d70, gamesDir, "games"));
    return const_cast<char*>(DATA_COMPGEN(0x006772d0, mapsDir, "maps"));
}

// The /Od SoD 3.1 game keeps this body behind getHeaderDirectory (0x671410),
// called by GetHeaders and OnMapFileNameMsg; retail expands it in both.
void TSingleSelectionWindow::changeToHeaderDirectory()
{
    chdir(getHeaderDirectory());
}

VA_COMPGEN(0x0057d100, 0x21, SCALAR_DELETING_DTOR, CEnterNameEdit)
MAC_COMPGEN_ADDRESS(0x186970, 0x60, SCALAR_DELETING_DTOR, CEnterNameEdit)

// Complete-only random-map option widgets; these desktop helpers retain
// provisional semantic names. The one-statement Widgets.push_back(new ...)
// form is the Dreamcast constructor's own (lines 2087-2105);
// set_disabled_frame is button's public setter (Dreamcast button record
// 0x2474 declares every data member private).
VA(0x0057D170, 0x1DF7)
MAC_ADDRESS(0x1756bc, 0x1c50)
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

    // Dead in retail (debug build only; SoD 3.1 /Od 0x671440, unconfirmed
    // in Complete): a button that generates a map from the options at once
    // (OnWidgetDeselect's SSW_GENERATE_RANDOM_MAP arm). No English SoD or
    // Complete image has its adopb2b.def; the Chinese build labels it
    // "\xc9\xfa\xb3\xc9" ("generate").
#ifdef _DEBUG
    Widgets.push_back(new textButton(
        58, 46, 50, 24, SSW_GENERATE_RANDOM_MAP, "adopb2b.def", "Generate",
        "tiny.fnt", 0, 1, false, 0, 2, font::WHITE));
#endif
    Widgets.push_back(new textWidget(
        58, 82, 99, 31, (*GameText)[GENERAL_TEXT_MAP_SIZE], "smalfont.fnt",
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
        71, 133, 250, 16, (*GameText)[GENERAL_TEXT_HUMAN_OR_COMPUTER_PLAYERS], "smalfont.fnt",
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
    for (i = 0; i < SSW_RANDOM_MAP_HUMANS_ANY - SSW_RANDOM_MAP_HUMANS_FIRST + 1; ++i) {
        m_humanPlayerButtons[i]->setHighlightFrame(2);
        m_humanPlayerButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_humanPlayerButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 199, 250, 16, (*GameText)[GENERAL_TEXT_HUMAN_OR_COMPUTER_TEAMS], "smalfont.fnt",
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
    for (i = 0; i < SSW_RANDOM_MAP_HUMAN_TEAMS_ANY - SSW_RANDOM_MAP_HUMAN_TEAMS_FIRST + 1; ++i) {
        m_humanTeamButtons[i]->setHighlightFrame(2);
        m_humanTeamButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_humanTeamButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 265, 250, 16, (*GameText)[GENERAL_TEXT_COMPUTER_ONLY_PLAYERS], "smalfont.fnt",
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
    for (i = 0; i < SSW_RANDOM_MAP_COMPUTERS_ANY - SSW_RANDOM_MAP_COMPUTERS_FIRST + 1; ++i) {
        m_computerPlayerButtons[i]->setHighlightFrame(2);
        m_computerPlayerButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_computerPlayerButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 331, 250, 16, (*GameText)[GENERAL_TEXT_COMPUTER_ONLY_TEAMS], "smalfont.fnt",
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
    for (i = 0; i < SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY - SSW_RANDOM_MAP_COMPUTER_TEAMS_FIRST + 1; ++i) {
        m_computerTeamButtons[i]->setHighlightFrame(2);
        m_computerTeamButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_computerTeamButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 398, 105, 16, (*GameText)[GENERAL_TEXT_WATER_CONTENT], "smalfont.fnt",
        font::PRIMARY, SSW_RANDOM_MAP_WATER_LABEL, font::LEFT_JUSTIFIED, 0, 8));
    m_waterContentButtons[0] = new button(
        70, 419, 83, 32, SSW_RANDOM_MAP_WATER_FIRST, "RanNone.def", 0, 1, false, 0, 2);
    m_waterContentButtons[1] = new button(
        155, 419, 83, 32, SSW_RANDOM_MAP_WATER_NORMAL, "RanNorm.def", 0, 1, false, 0, 2);
    m_waterContentButtons[2] = new button(
        240, 419, 83, 32, SSW_RANDOM_MAP_WATER_ISLANDS, "RanIsld.def", 0, 1, false, 0, 2);
    m_waterContentButtons[3] = new button(
        326, 419, 55, 32, SSW_RANDOM_MAP_WATER_LAST, "RanRand.def", 0, 1, false, 0, 2);
    for (i = 0; i < SSW_RANDOM_MAP_WATER_LAST - SSW_RANDOM_MAP_WATER_FIRST + 1; ++i) {
        m_waterContentButtons[i]->setHighlightFrame(2);
        m_waterContentButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_waterContentButtons[i]);
    }

    Widgets.push_back(new textWidget(
        71, 465, 105, 16, (*GameText)[GENERAL_TEXT_MONSTER_STRENGTH], "smalfont.fnt",
        font::PRIMARY, SSW_RANDOM_MAP_MONSTERS_LABEL, font::LEFT_JUSTIFIED, 0, 8));
    m_monsterStrengthButtons[0] = new button(
        70, 485, 83, 32, SSW_RANDOM_MAP_MONSTERS_FIRST, "RanWeak.def", 0, 1, false, 0, 2);
    m_monsterStrengthButtons[1] = new button(
        155, 485, 83, 32, SSW_RANDOM_MAP_MONSTERS_NORMAL, "RanNorm.def", 0, 1, false, 0, 2);
    m_monsterStrengthButtons[2] = new button(
        240, 485, 83, 32, SSW_RANDOM_MAP_MONSTERS_LAST, "RanStrg.def", 0, 1, false, 0, 2);
    m_monsterStrengthButtons[3] = new button(
        326, 485, 55, 32, SSW_RANDOM_MAP_MONSTERS_ANY, "RanRand.def", 0, 1, false, 0, 2);
    for (i = 0; i < SSW_RANDOM_MAP_MONSTERS_ANY - SSW_RANDOM_MAP_MONSTERS_FIRST + 1; ++i) {
        m_monsterStrengthButtons[i]->setHighlightFrame(2);
        m_monsterStrengthButtons[i]->set_disabled_frame(1);
        Widgets.push_back(m_monsterStrengthButtons[i]);
    }

    Widgets.push_back(new button(
        57, 535, 337, 40, SSW_SHOW_RANDOM_MAPS, "RanShow.def", 0, 1, false, 0, 2));
}

VA(0x0057ef70, 0x3B9)
MAC_ADDRESS(0x17730c, 0x480)
void TSingleSelectionWindow::updateRandomMapOptionWidgets()
{
    if (!m_inRandomMapOptions)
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
    if (m_randomMapOptions.m_humanTeamCount == -1)
        WidgetSetStatus(SSW_RANDOM_MAP_HUMAN_TEAMS_ANY, widget::WIDGET_HIGHLIGHTED);
    else {
        int selectedFilter = min(maxHumanPlayerCount, m_randomMapOptions.m_humanTeamCount);
        WidgetSetStatus(selectedFilter + 0x129, widget::WIDGET_HIGHLIGHTED);
    }
    for (i = 0x133; i <= 0x13b; ++i)
        WidgetClearStatus(i, widget::WIDGET_HIGHLIGHTED);
    for (i = 0x134; i <= 0x13b - minHumanPlayerCount; ++i)
        WidgetClearStatus(i, widget::WIDGET_DIMMED_NODRAW);
    for (; i <= SSW_RANDOM_MAP_COMPUTERS_LAST; ++i)
        WidgetSetStatus(i, widget::WIDGET_DIMMED_NODRAW);
    int maxComputerPlayerCount = min(kNumPlayers - minHumanPlayerCount,
                                     m_randomMapOptions.m_computerPlayerCount);
    if (m_randomMapOptions.m_computerPlayerCount == -1) {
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
    if (m_randomMapOptions.m_computerTeamCount == -1)
        WidgetSetStatus(SSW_RANDOM_MAP_COMPUTER_TEAMS_ANY, widget::WIDGET_HIGHLIGHTED);
    else {
        int computerTeams = min(maxComputerPlayerCount,
                                m_randomMapOptions.m_computerTeamCount);
        WidgetSetStatus(computerTeams + 0x13d, widget::WIDGET_HIGHLIGHTED);
    }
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
                CNetPlayerInfo player(curr->GetName(), curr->GetId(), *version);
                SetNewPlayerSlot(&player);
            }
        }
    } else if (iMPNetProtocol == MP_HOTSEAT) {
        for (int i = 0; i < pHotSeatMan->playerCount; ++i) {
            CNetPlayerInfo player(pHotSeatMan->GetName(i), i + 1,
                                  g_installedGameContext);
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

// CNetPlayerInfo owns its retained constructor VA in struct.h.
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
                CNetPlayerInfo player(curr->GetName(), curr->GetId(), *version);
                SetNewPlayerSlot(&player);
            }
        }
    } else if (iMPNetProtocol == MP_HOTSEAT) {
        for (int i = 0; i < pHotSeatMan->playerCount; ++i) {
            CNetPlayerInfo player(pHotSeatMan->GetName(i), i + 1,
                                  g_installedGameContext);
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
    if (static_cast<const std::bitset<4>&>(
            g_gameContextFeatures[g_installedGameContext])[1])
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

VA(0x0057FEB0, 0x57A)
MAC_ADDRESS(0x1780e4, 0x5ec)  // Complete-only random-map option control builder
void TSingleSelectionWindow::toggleRandomMapOptions()
{
    if (loadMode || saveGameMode)
        return;

    if (m_inRandomMapOptions) {
        hideRandomMapOptions();
        return;
    }

    TurnOffScenarioOptions();
    TurnOffAdvancedOptions();

    GetWidget(SSW_RANDOM_MAP_BACKGROUND)->show();
    // Dead in retail (debug build only; SoD 3.1 /Od 0x674e40, unconfirmed
    // in Complete): the generate button createRandomMapOptionWidgets makes.
#ifdef _DEBUG
    GetWidget(SSW_GENERATE_RANDOM_MAP)->show();
#endif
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
    m_inRandomMapOptions = true;
    if (!m_randomMapSelected) {
        m_randomMapSelected = true;
        rebuildRandomMapPlayerSetup();
    }
}

// Synthesize a random-map header from the eight random-map option slots and install it
// as the window's own selection row. The map-format version follows the
// running game context (RoE 14, AB 21, SoD 28), the seat table is filled
// from the two player-count options, and the header/setup transfer into
// gpGame repeats UpdateGameVars' field_37F arm verbatim (retail duplicates
// those statements rather than sharing the guarded body). The tail resets
// every seat's hero/town choice, redraws, and mirrors the new positions to
// the other machines through SendPlayerPositions. Mac 0x178a08/0x178a30
// address the member directly; avoid an inferred cached local-header reference.
// This restores Windows's local-header frame and destructor frontier (97.69%).
// Retail keeps the header's ~vector<THeroID> as a call, and the inline replay
// fits only root cb 753..758. Two `for (int ...)` loops gave 764: each
// declaration-initializer costs three tuples more than an assignment to a
// function-scope index. One `int i` shared by both loops, as MakeHeroFilter
// and its neighbours declare theirs, gives 758 and every retail byte (100%;
// separate function-scope i and j do too, a second loop reusing a
// for-scoped i does not). Mac 0x178800..0x178834 stores the version in
// three arms, but an if / else if / else here is 90.63%: retail needs the
// 21/14 ternary, as English SoD 3.0, 3.1 and 3.2 have (0x580b89, 0x580ca9,
// 0x580869).
// SoD 3.1 (replaced in Complete): the Chinese /Od body (0x6754a0) stores
// the version in three if/else arms.
VA(0x00580430, 0x63B)
MAC_ADDRESS(0x1786d0, 0x4c4)  // Complete-only random-map player/setup rebuild
void TSingleSelectionWindow::rebuildRandomMapPlayerSetup()
{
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
        netPlayerHandler.m_humanPlayers[i].m_townType = -1;
        netPlayerHandler.m_computerPlayers[i].m_heroIndex = -1;
        netPlayerHandler.m_computerPlayers[i].m_townType = -1;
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

VA(0x00580A70, 0x68B)
DC_ADDRESS(0x135f04, 0x484)
MAC_ADDRESS(0x178b94, 0x33c)
DC_LOC(2838, 93)
void TSingleSelectionWindow::SetupScenarioOptions(bool randomMaps)
{
    // DC 2839 constructs msg at procedure scope (DC local sp+0x4c) for
    // Update(msg); Complete's Update takes none, but the unused local stays
    // in the source (dropping it changes the retail bytes).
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
        if (m_randomMapMode) {
            if (m_randomMapHeaders.size() == 0) {
                if (!gbRemoteOn || IsHost()) {
                    GetHeaders(&m_randomMapHeaders);
                } else {
                    CNetMsg msg(RS_RANDOM_MAP_HEADERS_REQUEST, sizeof(CNetMsg));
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

// The game-version class a saved game or a map format needs, the index
// into g_gameContextFeatures. SoD 3.1 /Od retains both as cdecl bodies
// (0x6768b0 for the saved game, 0x676870 for the map format) behind
// SetupAdvancedOptions, their first caller; OnBeginGame and SetNewPlayerSlot
// call them too.
inline int savedGameVersionClass(int gameVersion)
{
    if (gameVersion == GAME_VERSION_SOD)
        return 2;
    else if (gameVersion == GAME_VERSION_AB)
        return 1;
    else
        return 0;
}

inline int mapVersionClass(int mapVersion)
{
    if (mapVersion > MAP_FORMAT_ARMAGEDDONS_BLADE)
        return 2;
    else if (mapVersion > MAP_FORMAT_RESTORATION_OF_ERATHIA)
        return 1;
    else
        return 0;
}

// Raw NB11 places the main-loop i and nextColor at procedure scope, in that
// order; the other i belongs to the nested mapChanged reset loop. It also
// opens a dedicated lexical block around the four hero/bonus arrow pointers and
// closes it after their y assignments. Both facts are source shape even though
// they are byte-flat. All 101 retail blocks
// and all 56 symbolic branches agree. Initializing the outer i at declaration
// was tested as a separate lowering and rejected at 96.1750%.
// 2026-09-07: naming the two Complete-only compatibility-message pointers
// symmetrically fixes both hidden string-return-buffer schedules and raises
// 99.3846 -> 99.8030 (14 instruction rows remain). Naming only the first falls
// to 99.11, so the paired lifetimes are load-bearing. Moving the ten main-loop
// widget declarations into the loop, or moving the adjacent `i, nextColor`
// pair below those declarations, is byte-flat; retain their current scope.
// All 24 declaration orders of the four arrow pointers in their DC block are
// byte-flat. DC line 3042 stores all four y values in the order bonusPrev,
// heroPrev, bonusNext, heroNext (retail agrees); one chained assignment
// with bonusPrev rightmost would also explain the single line and is
// byte-identical here. The widget-pointer names are invented (DC records
// only i, nextColor and strNbr) and follow the constructor's widget roles. Naming the duration IsHost result and declaring
// compatibilityMessage before gameType symmetrically are byte-flat.
// Direct ordinary text indexing restores the retail branch-local table loads;
// caching the table across both message arms had lowered Windows to 97.24%.
// Both authored message lifetimes remain; Mac retains the same 74 ordered
// call sites (exact references remain incomplete).
VA(0x00581100, 0x897)
DC_ADDRESS(0x136388, 0x86c)
MAC_ADDRESS(0x178ed0, 0x790)  // anchor-callee OnWidgetDeselect 0x5865b0 calls it (site 0x586d43) - the DC edge; size 1.02x
DC_LOC(2933, 191)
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
            int gameVersionClass =
                savedGameVersionClass(m_currentHeader->m_saved.getGameVersion());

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
            if (m_commonGameContext < mapVersionClass(gpGame->sMapHeader.iVersion)) {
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
        nameText = GetWidget(i + HERO_SETTING_1_ID);
        flagButton = GetWidget(i + 263);
        heroDetail = GetWidget(i + FACE_ID_1);
        townDetail = GetWidget(i + TOWN_ID_1);
        bonusDetail = GetWidget(i + BONUS_ID_1);
        if (!IsMultiPlayer())
            nameEdit = static_cast<textEntryWidget*>(GetWidget(i + PLAYER_NAME_EDIT_1));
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

VA(0x00581b20, 0x253)
DC_ADDRESS(0x136e94, 0x368)
MAC_ADDRESS(0x17980c, 0x29c)
OD_ADDRESS(0x676af0, 0x286)
DC_LOC(3166, 51)
void TSingleSelectionWindow::TurnOffAdvancedOptions()
{
    if ((loadMode && !IsMultiPlayer()) || saveGameMode)
        return;
    if (!IsMultiPlayer())
        SetFocus(-1);
    GetWidget(ADVANCED_BACKGROUND_ID)->hide();
    durationSlider->hide();
    for (int i = 0; i < kNumPlayers; ++i) {
        GetWidget(i + 199)->hide();
        GetWidget(i + 207)->hide();
        GetWidget(i + HERO_SETTING_1_ID)->hide();
        GetWidget(i + 263)->hide();
        if (!IsMultiPlayer())
            GetWidget(i + PLAYER_NAME_EDIT_1)->hide();
        GetWidget(i + 215)->hide();
        GetWidget(i + 223)->hide();
        GetWidget(i + 231)->hide();
        GetWidget(i + 239)->hide();
        GetWidget(i + 247)->hide();
        GetWidget(i + 255)->hide();
        GetWidget(i + FACE_ID_1)->hide();
        GetWidget(i + TOWN_ID_1)->hide();
        GetWidget(i + BONUS_ID_1)->hide();
    }
    GetWidget(PLAYER_HANDICAP_HEADER_ID)->hide();
    GetWidget(TURN_DURATION_HEADER_ID)->hide();
    GetWidget(m_townHeadingId)->hide();
    GetWidget(STARTING_HERO_HEADER_ID)->hide();
    GetWidget(STARTING_BONUS_HEADER_ID)->hide();
    netPlayerHandler.m_playerPos = -1;
    inAdvancedOptions = false;
}

// Complete-only random-map pane teardown; the source name is provisional.
// SetupAdvancedOptions calls it after TurnOffScenarioOptions, and the
// constructor calls it too; Dreamcast has no random-map panel state.
VA(0x00581D80, 0x550)
MAC_ADDRESS(0x179aa8, 0x5b4)  // anchor-callee SetupAdvancedOptions + ctor; Complete-only random-map pane
void TSingleSelectionWindow::hideRandomMapOptions()
{
    if (saveGameMode || (loadMode && !IsMultiPlayer()))
        return;

    GetWidget(SSW_RANDOM_MAP_BACKGROUND)->hide();
    // Dead in retail (debug build only; SoD 3.1 /Od 0x676e20, unconfirmed
    // in Complete): the generate button.
#ifdef _DEBUG
    GetWidget(SSW_GENERATE_RANDOM_MAP)->hide();
#endif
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
    m_inRandomMapOptions = false;
}

// DC has no function-scope position: nbr is local to the hero load path
// (3236), gamePos to the town arm (3316), and the hero-player and bonus paths
// spell `id - first` at each use. DC 3414..3417 tests sprite == -1 after the
// bonus switch, which retail's threaded constant-sprite arms confirm.
// DC 3391/3396/3402/3408 store each bonus arm's sprite before its texts,
// including the artifact arm's explicit 9 (retail `mov edx,9` there); with
// the helpers' DC mp/slotAtt locals (retail re-indexes gpGame per helper)
// and DC's TTownType townType this is byte-exact (95.02 -> 100%).
VA(0x005822d0, 0x868)
DC_ADDRESS(0x1371fc, 0xb2c)
MAC_ADDRESS(0x17a05c, 0x844)  // anchor-vtable TSingleSelectionWindow vtbl 0x241cac slot11 (ProcessRightSelect override; cf sibling THeroScreenWindow slot11 ProcessRightSelect@CHeroWindowEx)
DC_LOC(3219, 240)
bool TSingleSelectionWindow::ProcessRightSelect(int id)
{
    // File rows consume right clicks without opening a popup. Dreamcast's
    // first two source rows prove this guard precedes the detail dispatch.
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
                              (*GameText)[GENERAL_TEXT_SETUP_RANDOM],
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
                          (*GameText)[GENERAL_TEXT_SETUP_RANDOM],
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
        int townType = eTownCastle;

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
            if (sprite == eTownConflux)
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

        // DC 3414..3417 tests the selected sprite after the bonus switch.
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

DC_ADDRESS(0x137d28, 0x80)
MAC_ADDRESS(0x17a8a0, 0x74)
DC_LOC(3461, 11)
int TSingleSelectionWindow::GetFileSpecNbr()
{
    if (gpGame->is_tutorial) {
        if (loadMode || saveGameMode)
            return 4;
        return 3;
    }
    return (loadMode || saveGameMode) + campaignMode;
}

VA(0x00582B40, 0x345)
DC_ADDRESS(0x137da8, 0x916)
MAC_ADDRESS(0x17a914, 0x204)  // anchor-global dir ternary m_randomMapMode/64/65 over "random_maps"(0x6836ac)/"maps"(0x6772d0)/"games"(0x677d70) + _chdir - the directory-scan opener; order-map GetHeaders..MakeHeroFilter onto 0x582b40..0x583890 (GetFileSpecNbr excluded by arity below), size 0.36x
DC_LOC(3475, 261)
void TSingleSelectionWindow::GetHeaders(
    std::vector<GameSelectionHeadersStruct>* headers)
{
    _finddata_t* mapNames = new _finddata_t[5000];
    int count = 0;
    long res;
    changeToHeaderDirectory();
    res = _findfirst(fileSpec[GetFileSpecNbr()], &mapNames[count]);
    if (res != -1) {
        ++count;
        while (_findnext(res, &mapNames[count]) == 0)
            ++count;
        _findclose(res);
    }
    chdir(DATA_COMPGEN(0x006755a0, parentDirectory, ".."));

    headers->clear();
    GameSelectionHeadersStruct mapHeader;
    char* pszDir = getHeaderDirectory();
    for (int x = 0; x < count; ++x) {
        if (GetHeader(pszDir, mapNames[x].name, &mapHeader) == 0) {
            if (!IsMultiPlayer()
                    || mapHeader.m_header.maxNumHumanPlayers >= 2)
                headers->push_back(mapHeader);
        }
    }
    delete[] mapNames;
    setMapHeaders(headers);
}

// Dead in retail (never read; SoD 3.1 /Od 0x678480, unconfirmed in Complete):
// the found flag cleared ahead of the lookup that sets it.
VA(0x00582E90, 0x2DB)
MAC_ADDRESS(0x17ab18, 0x170)
OD_ADDRESS(0x678480, 0x188)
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

    if (SelectionHeaders.size() > 0) {
        fileSlider->SetResolution(
            SelectionHeaders.size() - g_scenarioListVisibleRows + 1);
        b = false;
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

VA(0x00583170, 0x40E)
DC_ADDRESS(0x1386c0, 0x9d0)
MAC_ADDRESS(0x17ac88, 0x428)
DC_LOC(3739, 130)
int TSingleSelectionWindow::GetHeader(char* dir, char* cFilename, GameSelectionHeadersStruct* pHeader)
{
    int gameFileProblem = 0;

    strcpy(gpGame->sSetup.m_path, dir);
    strcpy(gpGame->sSetup.cFilename, cFilename);
    gpGame->sSetup.bThisFileInitialized = 0;

    if (!saveGameMode)
        gpGame->SetupOrigData();

    if (loadMode || saveGameMode) {
        if (pHeader->m_saved.Load(NULL))
            return 1;
        pHeader->m_header = pHeader->m_saved.getMapHeader();
        pHeader->m_setup = pHeader->m_saved.getMapSetup();
    } else {
        gpGame->InitNewGame(1, 0, NULL, NULL);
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

    if (loadMode || saveGameMode) {
        if (pHeader->m_saved.getVersion() < 25
            && (pHeader->m_saved.getVersion() < 16
                || pHeader->m_saved.getVersion() > 18)) {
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

// Retail preserves the selected description through AssignData and SetText,
// then reloads currentMap and SelectionHeaders at 0x583833/0x583839 for the
// saved-player flags. A reference retained across SetText keeps the old row
// instead; the final block must resolve its own selection. Repeating every
// indexed read earlier also discards the description's proved lifetime and
// is not retained (55.0450% with the old pins; 49.0856% without them).
// Load-mode tail: retail and Mac 0x17b2c8 index the row once for both
// copies (retail keeps the row in a register across the first copy's stores
// while it reloads gpGame; Mac holds it in r30 across the memcpy call), so
// the block resolves one `loaded` row; its two copies are written here, as
// DC 3916/3917 write them in UpdateGameVars itself (no Game.h inline rows).
// The old per-copy index (79.95%) contradicts that single evaluation, and a
// SavedGameHeader::restorePlayerFlags helper (85.24%) had no native support
// and addressed the m_saved subobject instead of the row; both are retired.
// Residual: retail refuses both random-arm string assigns and the selected
// arm's _Eos. By the traced budgets (floor 1000, cb 274) retail has four
// depth-1 candidates from the second applyHeaderToGame on where this has
// two; rebuildRandomMapPlayerSetup's retail decisions rule out extra sites
// inside applyHeaderToGame. The load-mode release check supplies the two
// missing sites (see the note on UpdateGameVars).
// The bounds, from the traced budgets: the first expansion's nested budget
// must stay below 133 (seven root candidates from it on) and the second's in
// 133..178 (four from it on), so both extra candidates are free (cb <= 40)
// and follow the second call. Mac 0x17b1fc passes this before
// &m_localHeader, so the random arm has no pointer local; with that the Mac
// body agrees in all 80 instructions and shows no further call in the tail
// (CodeWarrior expands such wrappers without a trace). Brace or declaration
// corrections cannot stand in for them: the caller is below the 1000 floor,
// and the costs of applyHeaderToGame (122) and AssignData (64) are fixed by
// rebuildRandomMapPlayerSetup's exact decisions (67 refuses the first assign
// there, 134 accepts the second).

// E:\gamedcs\singleselectionwindow.cpp:3871
// Inlined in rebuildRandomMapPlayerSetup, both UpdateGameVars arms and
// OnBeginGame.
MAC_ADDRESS(0x17b0b0, 0x114)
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
// has run widget code and copies the saved header's dead and human player
// tables through SavedGameHeader's two getters, as the unoptimized SoD 3.1
// body (0x678d20) calls them (0x678ef0, 0x678f20, emitted behind this, their
// first caller). Their two inline sites are the root candidates the
// selected arm's residual needs (a release check of the row's bound once
// stood in for them). The selected arm passes the row straight to
// applyHeaderToGame, with no reference local, as that body does. Dreamcast's
// braced block runs from `if (loadMode)` (3914) to the first copy (3916).
VA(0x00583580, 0x30C)
DC_ADDRESS(0x139090, 0x408)
MAC_ADDRESS(0x17b1c4, 0x140)  // anchor-global copies the selected header's planes into gpGame (+0x1f6a0 header band, +0x4df18 setup band) off the SelectionHeaders row - the DC UpdateGameVars body shape; size 0.76x
OD_ADDRESS(0x678d20, 0x16d)
DC_LOC(3871, 52)
void TSingleSelectionWindow::UpdateGameVars()
{
    if (SelectionHeaders.size() == 0)
        return;

    // Complete's setup-local header has no Dreamcast counterpart.  Retail
    // duplicates the complete transfer here and returns before the original
    // currentMap path rather than sharing a lowered tail.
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

    // Complete's x86 guard is the strict size < index spelling (cmp/jb),
    // unlike the conventional >= form; DC independently proves the guard.
    if (SelectionHeaders.size() < static_cast<unsigned int>(currentMap))
        return;

    applyHeaderToGame(&SelectionHeaders[currentMap]);

    if (campaignMode)
        gpGame->sSetup.turnDuration = 10;

    // Retail inlines less of applyHeaderToGame than this model: both random-
    // arm string assigns and the selected arm's _Eos stay calls. Spelling
    // AssignData's base copy as `CMapHeaderData::operator=(*data)` raises this
    // to 82.86% (selected arm exact) but perturbs string COMDATs in TUs that
    // never call AssignData (seerhut, adventuremapwindow), so it is rejected.
    if (loadMode) {
        // SetText can run widget code; retail resolves this row afterwards.
        GameSelectionHeadersStruct& loaded = SelectionHeaders[currentMap];
        memcpy(gpGame->playerDead, loaded.m_saved.getDeadPlayers(),
               sizeof(loaded.m_saved.m_deadPlayer));
        memcpy(g_wasHuman, loaded.m_saved.getHumanPlayers(),
               sizeof(loaded.m_saved.m_humanPlayer));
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
            heroClass1 = eClassPlanesWalker;
            heroClass2 = eClassElementalist;
            break;
        case eTownCastle:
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
            const std::map<int, CMapHeaderData::type_map_hero_info>& setups =
                gpGame->sMapHeader.m_heroPlayerSetups;
            std::map<int, CMapHeaderData::type_map_hero_info>::const_iterator it = setups.find(hero_id);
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

// Dreamcast lines 4013..4071 recover the ownership phases and named helper
// boundaries; Complete adds the 164-entry hero bank, three random plates,
// the VersionIcon, and the saveHeader/game teardown below.
VA(0x00583b40, 0x37D)
MAC_ADDRESS(0x17b504, 0x3a8)
DC_ADDRESS(0x1396d8, 0x348)
DC_LOC(4012, 60)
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
    for (i = 0; i < kNumHeroPortraits + 1; ++i) {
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
         it != Widgets.end(); ++it)
        delete *it;

    if (saveGameMode) {
        BackupGameHeaders(gpGame, saveHeader);
        delete saveHeader;
        saveHeader = NULL;
    }

    // Dreamcast line 4069 is `if (!saveGameMode) del_Spr_from_Cache();`, its
    // sprite-cache sweep. No Windows build has the sweep: the /Od SoD 3.1
    // game has neither the function nor a call, and its destructor
    // (0x679280) ends at the saveHeader block. An `if` whose statement is
    // empty compiles to nothing at /Od and still counts here: with it the
    // member destructors are expanded as in retail (100%), without it they
    // are not (96.94%). So the statement stood in the Windows source with
    // the sweep compiled away; how that was spelled is not known.
    if (!saveGameMode)
        ;
}

// E:\gamedcs\singleselectionwindow.cpp:1553.
// CodeView owns both the scalar deleting wrapper (dc 0x1489f0) and the
// ordinary destructor (dc 0x148a28) in CNewPlayerUpdateProc; the destructor
// is implicit (it destroys only m_requests and resets no vptr).
VA_COMPGEN(0x00583EC0, 0x21, SCALAR_DELETING_DTOR, CNewPlayerUpdateProc)  // dc 0x1489f0

VA_COMPGEN(0x00583ef0, 0x26, IMPLICIT_DTOR, CNewPlayerUpdateProc)  // anchor-callee: 0x583ec6 and PlayerDropped 0x5894a3, dc 0x148a28

// Dreamcast singleselectionwindow.cpp:4075 -> 4077 is a braced return (scope
// depth 1 -> 3); 4080 opens a braced load/save block holding the title
// if/else (4084..4087, depth 4 -> 5), the unnamed test (4089/4090) and its
// own return (4092, depth 3); the scenario filename return follows on 4095.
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
    if (loadMode != 0 || saveGameMode != 0) {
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
    if (loadMode || saveGameMode)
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

// DC4123 copies the description before the conditional second write; DC4127
// calls operator[] for the "or" word. Inlined in DrawBasicMapInfo. The /Od
// SoD 3.1 body (0x679a20) reads vc->Type at each use.
DC_ADDRESS(0x139c14, 0x90)
MAC_ADDRESS(0x17bb54, 0xd0)
DC_LOC(4122, 12)
void GetVCText(VictoryConditionStruct* vc, char* sText)
{
    strcpy(sText, VictoryText[vc->Type + 1]);
    if (vc->Type != -1 && vc->AllowNormalVictory)
        sprintf(sText,
                DATA_COMPGEN(0x006837b4, vcOrFormat, "%s %s %s"),
                VictoryText[vc->Type + 1],
                (*GameText)[GENERAL_TEXT_OR], VictoryText[0]);
    else
        strcpy(sText, VictoryText[vc->Type + 1]);
}

// DC4137 copies the indexed loss description.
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
        (loadMode == 0 && saveGameMode == 0) ? GetMapName(currentMap)
                                             : GetFileName(currentMap),
        gpWindowManager->screenBitmap,
        422, 45, 324, 30, font::HEADING_HIGHLIGHT, font::LEFT_JUSTIFIED, -1);
    if (currentMap != -1
            && (loadMode != 0 || saveGameMode != 0 || m_randomMapMode != 0)) {
#if defined(HOMM3_TARGET_MAC)
        char dateBuf[100];
        FileTime& sTime = m_fileHeaders[currentMap].m_fileTime;
        sprintf(dateBuf,
                DATA_COMPGEN(0x006837c0, saveDateFormat,
                             "%d/%d/%d - %d:%02d"),
                sTime.month, sTime.day, sTime.year, sTime.hour, sTime.minute);
#else
        _FILETIME time;
        _SYSTEMTIME sTime;
        char dateBuf[100];
        FileTimeToLocalFileTime(&m_fileHeaders[currentMap].m_fileTime,
                                &time);
        FileTimeToSystemTime(&time, &sTime);
        sprintf(dateBuf,
                DATA_COMPGEN(0x006837c0, saveDateFormat,
                             "%d/%d/%d - %d:%02d"),
                sTime.wMonth, sTime.wDay, sTime.wYear, sTime.wHour, sTime.wMinute);
#endif
        smallFont->DrawBoundedString(dateBuf,
            gpWindowManager->screenBitmap, 422, 27, 278, 18, font::WHITE, font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    }
    smallFont->DrawBoundedString(cDifficulty[mp->iDifficulty],
        gpWindowManager->screenBitmap, 414, 454, 89, 48, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    char ratingBuf[256];
    sprintf(ratingBuf, DATA_COMPGEN(0x006831e4, percentFormat, "%d%%"),
            difficultyRating[gpGame->sSetup.difficulty]);
    smallFont->DrawBoundedString(ratingBuf,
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
}

VA(0x00584550, 0x698)
DC_ADDRESS(0x13a380, 0xd84)
MAC_ADDRESS(0x17c0ac, 0x7b4)  // anchor-callee OnGameTransmitInitMsg (0x589b20) calls it no-arg after DrawWindow; owns the '%d/%d' literal; also tailed by SliderDuration 0x57c7f0 + WindowHandler, size 0.49x
DC_LOC(4239, 179)
int TSingleSelectionWindow::Update()
{
    if (receivedMaps == 0) {
        if (IsHost())
            return 1;
        smallFont->DrawBoundedString(
            (*GameText)[GENERAL_TEXT_RECEIVING_MAP_HEADERS], gpWindowManager->screenBitmap,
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
                (*GameText)[GENERAL_TEXT_MAP_SIZES], gpWindowManager->screenBitmap,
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
                            DATA_COMPGEN(0x00679dc8, mapPlayersFormat,
                                         "%d/%d"),
                            hdr->m_header.numPlayers, hdr->m_header.maxNumHumanPlayers);
                    smallFont->DrawBoundedString(
                        text, gpWindowManager->screenBitmap,
                        26, rowY - 1, 30, 25, font::TColor(nextColor), font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                    const char* sizeText;
                    if (hdr->m_header.Size == MAP_DIMENSION_SMALL)
                        sizeText = (*GameText)[GENERAL_TEXT_MAP_SIZE_SMALL_ABBREVIATION];
                    else if (hdr->m_header.Size == MAP_DIMENSION_MEDIUM)
                        sizeText = (*GameText)[GENERAL_TEXT_MAP_SIZE_MEDIUM_ABBREVIATION];
                    else if (hdr->m_header.Size == MAP_DIMENSION_LARGE)
                        sizeText = (*GameText)[GENERAL_TEXT_MAP_SIZE_LARGE_ABBREVIATION];
                    else
                        sizeText = (*GameText)[GENERAL_TEXT_MAP_SIZE_EXTRA_LARGE_ABBREVIATION];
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
                (*GameText)[GENERAL_TEXT_ADVANCED_OPTIONS], gpWindowManager->screenBitmap,
                58, 24, 334, 25, font::HEADING_HIGHLIGHT, font::CENTER_JUSTIFIED, -1);
            smallFont->DrawBoundedString(
                (*GameText)[GENERAL_TEXT_ADVANCED_OPTIONS_HELP], gpWindowManager->screenBitmap,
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
        if (m_inRandomMapOptions) {
            bigFont->DrawBoundedString(
                (*GameText)[GENERAL_TEXT_RANDOM_MAP_SETUP], gpWindowManager->screenBitmap,
                58, 24, 334, 25, font::HEADING_HIGHLIGHT, font::CENTER_JUSTIFIED, -1);
            smallFont->DrawBoundedString(
                (*GameText)[GENERAL_TEXT_RANDOM_MAP_SETUP_HELP], gpWindowManager->screenBitmap,
                58, 48, 334, 34, font::WHITE, font::CENTER_JUSTIFIED, -1);
            updateRandomMapOptionWidgets();
        }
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
    // DC4425 calls the ordinary IsMultiPlayer helper.
    if ((loadMode == 0 && saveGameMode == 0)
            || (loadMode != 0 && IsMultiPlayer()))
        durationSlider->SetState(11);
    gpWindowManager->DoDialogDraw(this,
        heroWindow::HeroWindowHandler, ::Update, 0);
}

// Mac retains this seat assignment; the newer helper name is unknown.
// Inlined in the advanced-options arm.
MAC_ADDRESS(0x17c8f0, 0xc0)
bool TSingleSelectionWindow::assignPlayerToOpenHumanSlot(unsigned long dpid)
{
    CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayer(dpid);
    if (!player)
        return false;
    NewSMapHeader* mp = &gpGame->sMapHeader;
    for (int pos = 0; pos < kNumPlayers; ++pos) {
        if (!netPlayerHandler.GetPlayerInPos(pos)
                && mp->PlayerSlotAttributes[pos].CanBeHuman) {
            if (loadMode && gpGame->playerDead[pos])
                continue;
            player->m_playerPos = pos;
            return true;
        }
    }
    return false;
}

// DC SetHumanSlot: refresh the game vars, clear every seat and the
// disabled slots' CanBeHuman, then re-seat. Multiplayer fills seats
// from the unassigned pool (g_wasHuman, the saved
// game's human-seat table at 0x69fda4, first in load mode); single-player
// walks the attribute rungs -
// first human-only slot (converting the rest to computer-only and
// seeding townIndex from the row's alignment), else first human
// slot, else the first enabled slot with its CanBeComputer dropped.
// MATCHING (2026-09-04): 91.0411% with GetThisPlayer in its DC asm shape
// (early return in the then-arm, pPlayer only on the GetPlayer path - see
// the helper's own note). The 2026-09-01 if/else-assign reading of that
// helper scored 76.1644 here and cost UpdateAllyEnemyFlags/ExitDialog their
// exact rows; it was a misreading of the DC line table, not a source fact.
// ASSERT/TRACE audit: DC has no leading zero-emission line here, and the tested
// carrier doses were byte-flat. No release-VERIFY carrier is evidenced.
// All six orders of the three recorded entry locals emit identical VC6
// bytes; the residual begins in expanded player-lookup branches.
// 2026-11-22: the multiplayer fill loops use `break` on a full pool and the
// multiplayer arm ends in an else-less tail, so retail's loop-exit epilogue
// copies appear (72 -> 54 differing rows). The first host arm reads the
// alignment through one `(random ? local : selected).m_setup` ternary (94.44 ->
// 96.75). 2026-11-24: DC 4547/4575/4592 and Mac 0x17cb6c..0x17cd14 keep each
// single-player rung's seat body inside its loop, returning from there (no
// post-loop `x < 8` test; 98.38), and Mac forms the selected header before
// the playerPos store, as retail does: naming that header pointer first
// reaches 100%. Flat: guard order, `!= 0`, nested IsHost/size ifs,
// unconditional inner IsMultiPlayer, function-scope player; worse: per-arm
// stores, GetThisPlayer reshapes, player-first guard.
VA(0x00584C40, 0x40D)
DC_ADDRESS(0x13b22c, 0x4d8)
MAC_ADDRESS(0x17c9b0, 0x384)  // anchor-callee OnNewPlayerMsg 0x589fa0 + SetCurrentMap call it no-arg; head calls UpdateGameVars 0x583580; body is DC SetHumanSlot's seat walk verbatim, size 0.84x
DC_LOC(4470, 148)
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
        player = GetThisPlayer();
        if (player)
            player->m_playerPos = -1;
    }
}

// Dreamcast preserves this helper; Complete inlines it into the six sort
// button arms: active header transfers suppress sorting, a repeated column
// flips direction, and a new column resets it before sorting and reselection.
DC_ADDRESS(0x13b704, 0x7c)
MAC_ADDRESS(0x17cd34, 0xb4)
DC_LOC(4621, 23)
inline void TSingleSelectionWindow::OnSortMaps(int how)
{
    if (pNewPlayerUpdateMan && pNewPlayerUpdateMan->IsSendingHeaders())
        return;
    if (sortWhich == how)
        sortDirection = sortDirection ^ 1;
    else {
        sortDirection = 0;
        sortWhich = how;
    }
    SortMaps(how, true, true);
    SetCurrentMap(0, true);
}

// Sort the source list (m_randomMapHeaders in random-map mode,
// m_fileHeaders otherwise) by the picked column, refill SelectionHeaders through the
// size filter, broadcast the pick when hosting, and redraw. The sorts
// are std::sort over the module-local per-column functors; the
// refill is the vector erase/insert pair whose element operator= and
// _Destroy retail keeps out of line.
// DC 4678 names IsHost; restoring that call together with push_back
// removes the append pin and raises 91.6682% to 92.68%. push_back alone
// gives 90.68%: it over-expands clear's _Destroy. The name/version
// predicate constructor's member-order assignments then put the shared zero
// in retail's ESI and make this byte-exact (92.73 -> 100%). Resetting the
// indices before getSourceHeaders (90.24%), erase(begin, end) for clear
// (86.21%) and one hoisted byFileName flag (73.14%) are worse; a vector
// reference, mem-initializers and unbraced cases are byte-identical.
// DC uses qsort and an index array; Complete's vector/functor details
// therefore require retail evidence.
// DC's message junk belongs to the older Update(message&) interface;
// Complete calls the no-argument Update, so no unused message is invented.
// Mac 0x17cea0 instead sorts a temporary pointer array with the adjacent-swap
// helper 0x17cde8. Windows 0x5850c5 calls 0x590070 on the record vector;
// its 16-element threshold and median/partition path prove Dinkumware sort.
// This source-call difference remains unresolved; the Mac helper is not MSL.
// Native SortMaps public: QAAXH_N0@Z (DC file 0x5c7ecb).
VA(0x00585050, 0x2A8)
DC_ADDRESS(0x13b780, 0x27a)
MAC_ADDRESS(0x17cea0, 0x338)  // anchor-callee HandleNetMsg's RS_SORT_MAPS arm calls it (how, 1, 1) - the DC 3-arg signature; size 1.07x
DC_LOC(4646, 56)
void TSingleSelectionWindow::SortMaps(int how, bool sendSortMsg,
                                      bool bUpdate)
{
    int x;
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
    for (x = 0; x < src->size(); ++x) {
        if (filterSize == 0 || filterSize == (*src)[x].m_header.Size) {
            SelectionHeaders.push_back((*src)[x]);
        }
    }
    if (gbRemoteOn != 0 && IsHost() && sendSortMsg != 0) {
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

    if (saveGameMode || (loadMode && !IsMultiPlayer()))
        return;

    if (!flagBack->IsSaved())
        flagBack->Save(456, 402);
    else if (update)
        flagBack->Restore(false);

    int playerPos = 0;
    CNetPlayerHandlerPlayer* player;
    if (saveGameMode) {
        playerPos = gpGame->GetLocalPlayerGamePos();
    } else {
        player = GetThisPlayer();
        if (!player)
            return;
        playerPos = player->m_playerPos;
    }

    for (int i = 0; i < kNumPlayers; ++i) {
        GetWidget(i + 120)->hide();
        GetWidget(i + 112)->hide();

        if (gpGame->sSetup.playerPos[i] < 0)
            continue;

        if (gpGame->OnSameTeam(i, playerPos)) {
            GetWidget(ally_count + 112)->show();
            GetWidget(ally_count + 112)->send_message(
                widget::WIDGET_SET_ICON_FRAME, i);
            ++ally_count;
        } else {
            GetWidget(enemy_count + 120)->show();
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

VA(0x00585500, 0x889)
DC_ADDRESS(0x13bc60, 0x7d2)
MAC_ADDRESS(0x17d418, 0x708)
DC_LOC(4773, 225)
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
                   DATA_COMPGEN(0x006603ec, saveExtensionDot, "."));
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
            netPlayerHandler.m_humanPlayers[i].m_townType = -1;
            netPlayerHandler.m_computerPlayers[i].m_heroIndex = -1;
            netPlayerHandler.m_computerPlayers[i].m_townType = -1;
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

MAC_ADDRESS(0x17db20, 0x1c)
std::vector<GameSelectionHeadersStruct>* TSingleSelectionWindow::getSourceHeaders()
{
    if (m_randomMapMode)
        return &m_randomMapHeaders;
    return &m_fileHeaders;
}

VA(0x00585d90, 0x2C5)
DC_ADDRESS(0x13c434, 0x262)
MAC_ADDRESS(0x17db3c, 0x258)
DC_LOC(5000, 62)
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

// Inlined in HandleNetMsg.
DC_ADDRESS(0x13c724, 0x78)
MAC_ADDRESS(0x17de80, 0x60)
DC_LOC(5085, 12)
bool TSingleSelectionWindow::OnClickMsg(CNetMsg* pNetMsg)
{
    CClickMsg* pMsg = static_cast<CClickMsg*>(pNetMsg);
    message msg;
    bool bExitFlag;
    msg.codeY = pMsg->m_widgetId;
    OnWidgetDeselect(&msg, &bExitFlag, true);
    return true;
}

// Generates a map after resolving any random option rungs. Its single
// const-char* argument and return byte are fixed by both retained callers.
// Every "random" rung (-1) is rolled here first, clamped against the seat
// count, and the resolved values plus the eight seats' town picks go into
// the request record. The mouse thread runs for the duration and the modal
// progress bar advances one step; the generator's result code selects one of
// three general-text failure dialogs.

// Retail expands StopMouseThread here while keeping a call in
// SetupScenarioOptions. Preserve the shared helper and both source calls.
// Fixed here: the request/progress/path locals live in their OWN BLOCK,
// which retail proves by destroying them once before StopMouseThread rather
// than per switch arm - worth 80.8024 -> 91.9718 on the brace alone.
// Mac 0:0x17df38 and 0:0x17e114 expand isHuman's byte result;
// its team bounds are independent checks, not else-if arms.
VA(0x005860E0, 0x4CC)
MAC_ADDRESS(0x17dee0, 0x428)
OD_ADDRESS(0x67c8a0, 0x4a6)
bool TSingleSelectionWindow::generateRandomMap(const char* name)
{
    int humanPlayerCount = m_randomMapOptions.m_humanPlayerCount;
    int humanTeamCount = m_randomMapOptions.m_humanTeamCount;
    int computerPlayerCount = m_randomMapOptions.m_computerPlayerCount;
    int computerTeamCount = m_randomMapOptions.m_computerTeamCount;

    if (humanPlayerCount == -1) {
        int j;
        int seated = 0;
        for (j = 0; j < kNumPlayers; ++j) {
            CNetPlayerHandlerPlayer* p = netPlayerHandler.GetPlayerInPos(j);
            if (p && p->IsHuman())
                ++seated;
        }
        humanPlayerCount = rand() % (9 - seated) + seated;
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
    else if (m_commonGameContext == GAME_CONTEXT_AB)
        mapVersion = RMG_MAP_ARMAGEDDONS_BLADE;
    else
        mapVersion = RMG_MAP_RESTORATION_OF_ERATHIA;
    int result;

    gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
    StartMouseThread();

    {
        TRandomMapRequest request(m_randomMapOptions.m_mapSize, m_randomMapOptions.m_mapSize,
                                  m_randomMapOptions.m_mapLevels);
        type_map_creation_bar progress(1);

        request.setHumanPlayers(humanPlayerCount, humanTeamCount);
        request.setComputerPlayers(computerPlayerCount, computerTeamCount);
        request.setWaterContent(static_cast<ERmgWaterContent>(waterContent));
        request.setMonsterStrength(monsterStrength);
        request.setMapVersion(mapVersion);

        for (int i = 0; i < kNumPlayers; ++i) {
            CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
            if (!player)
                player = netPlayerHandler.GetCompPlayerInPos(i);
            if (player->IsHuman())
                request.setHumanSeat(i);
            request.setTownChoice(i, static_cast<TTownType>(player->m_townType));
        }

        std::string path(DATA_COMPGEN(0x006837d4, randomMapsPrefix,
                                      "random_maps\\"));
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
            (*GameText)[GENERAL_TEXT_RANDOM_MAP_FILE_CREATE_ERROR],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case RANDOM_MAP_WRITE_FAILED:
        NormalDialog(
            (*GameText)[GENERAL_TEXT_RANDOM_MAP_FILE_WRITE_ERROR],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case RANDOM_MAP_GENERATION_FAILED:
        NormalDialog(
            (*GameText)[GENERAL_TEXT_RANDOM_MAP_GENERATION_FAILED],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    }
    return false;
}

// Mac retains this three-call helper; Windows inlines it in the random-map option arms.
MAC_ADDRESS(0x17e308, 0x5c)
void TSingleSelectionWindow::refreshRandomMapOptionWidgets()
{
    updateRandomMapOptionWidgets();
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    this->Update();
}

// Dreamcast kept these ordinary helpers in newgame.cpp; Windows inlines both
// in OnWidgetDeselect. Complete uses the nine-town alignment mask for both.
DC_ADDRESS(0x1037f8, 0x14)
MAC_ADDRESS(0x17e364, 0x30)
DC_LOC(355, 8)  // newgame.cpp
TTownType pick_prev_alignment(int legal_alignments, TTownType type)
{
    do {
        type = static_cast<TTownType>(type - 1) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
        if (type < -1)
            type = eTownConflux;
    } while (type != eTownNeutral && !((1 << type) & legal_alignments));
    return type;
}

DC_ADDRESS(0x10380c, 0x16)
MAC_ADDRESS(0x17e394, 0x30)
DC_LOC(368, 8)  // newgame.cpp
TTownType pick_next_alignment(int legal_alignments, TTownType type)
{
    do {
        type = static_cast<TTownType>(type + 1) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
        if (type >= eTownConflux + 1)
            type = static_cast<TTownType>(-1) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
    } while (type != eTownNeutral && !((1 << type) & legal_alignments));
    return type;
}

// Inlined in the random-maps arm; Mac retains it.
MAC_ADDRESS(0x17e3c4, 0x60)
void TSingleSelectionWindow::toggleGeneratedMapList()
{
    SetupScenarioOptions(true);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    this->Update();
}

// The arms are in source order, not numeric selector order (Dreamcast's
// line table); msg->codeY is read directly because Dreamcast has no
// cached-id local.

// The first switch also broadcasts the computer-row label (306).
VA(0x005865b0, 0x13EA)
DC_ADDRESS(0x13c79c, 0x22d4)
MAC_ADDRESS(0x17e644, 0xd5c)  // anchor-callee WindowHandler's id==0x200/codeX==13 arm calls it (msg, &redraw, 0) - the DC signature exactly; size 0.57x
DC_LOC(5100, 831)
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
            pThisPlayer->m_townType = townType;
            CTownUpdateMsg netMsg(i, townType);
            TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
            UpdateTown(i,
                       static_cast<TTownType>(pThisPlayer->m_townType) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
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
            pThisPlayer->m_townType = townType;
            CTownUpdateMsg netMsg(i, townType);
            TransmitRemoteDataDPID(&netMsg, NET_BROADCAST_DPID, false, true);
            UpdateTown(i,
                       static_cast<TTownType>(pThisPlayer->m_townType) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */,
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

// Complete-only: no Dreamcast procedure is present for this helper. It
// enumerates random_maps/*.h3m and returns the generated filename: it builds
// the fifteen canonical slot names, stamps each existing file's write time
// into the matching slot (absent slots keep their zero), and returns the slot
// with the smallest stamp - i.e. the free slot if there is one, otherwise the
// oldest.
VA(0x005879A0, 0x219)
MAC_ADDRESS(0x17e424, 0x220)
std::string getRandomMapName()
{
    char names[15][30];
    int times[15];
    _finddata_t fileinfo;
    int i;

    chdir(DATA_COMPGEN(0x006836ac, randomMapsDir, "random_maps"));
    long findHandle = _findfirst(DATA_COMPGEN(0x00683494, mapFileSpec, "*.h3m"),
                            &fileinfo);
    if (findHandle == -1) {
        chdir(DATA_COMPGEN(0x006755a0, parentDirectory, ".."));
        return DATA_COMPGEN(0x006837f8, firstRandomMapName,
                            "random_map_1.h3m");
    }

    char* name = names[0];
    i = 0;
    memset(times, 0, sizeof(times));
    for (; i < 15; ++i, name += 30)
        sprintf(name,
                DATA_COMPGEN(0x006837e4, randomMapNameFormat,
                             "random_map_%i.h3m"),
                i + 1);

    do {
        for (int j = 0; j < 15; ++j) {
            if (strcmpi(names[j], fileinfo.name) == 0) {
                times[j] = fileinfo.time_write;
                break;
            }
        }
    } while (_findnext(findHandle, &fileinfo) == 0);

    chdir(DATA_COMPGEN(0x006755a0, parentDirectory, ".."));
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

// On the way out of a network lobby: detach the net-message handler,
// clear the chat pane, and dump the final seat map into the network
// log (CLogFile::Log is empty in retail). The tail rewrites the message into
// the shared end-dialog command exactly as the tradpost handlers do.
VA(0x00587bc0, 0x138)
DC_ADDRESS(0x13ea70, 0x150)
MAC_ADDRESS(0x17f3a0, 0x130)  // anchor-vtable vtbl 0x241cac slot14 (ExitDialog override; cf sibling THeroScreenWindow slot14 ExitDialog); label "starting_multiplayer_game"
OD_ADDRESS(0x67ea90, 0x142)
DC_LOC(5933, 41)
int TSingleSelectionWindow::ExitDialog(message& msg)
{
    if (!loadMode && !saveGameMode) {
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
    return 2;
}

// The lobby pump: poll the sound engine, pop the one-shot multiplayer
// notice, run the base handler (the CAdvPopup one in save mode, the
// CHeroWindowEx one otherwise), tick the header-transfer jobs, drain the
// network queue, then dispatch the local message - the key arms page the
// file list, the 0x200 arm forwards widget deselects, and the mouse arm
// tracks the hero-face hover highlight through lastIMHoverID.
VA(0x00587d00, 0x624)
DC_ADDRESS(0x13ebc0, 0xb86)
MAC_ADDRESS(0x17f4d0, 0x6a8)  // anchor-vtable vtbl 0x241cac slot9 (WindowHandler override; cf sibling THeroScreenWindow slot9 WindowHandler) + fingerprint w2.43
DC_LOC(5976, 318)
int TSingleSelectionWindow::WindowHandler(message& msg)
{
    // Dreamcast retains this unused outer local and shadows it in the mouse-move arm.
    DATA(0x0068346c) static int lastIMHoverID = -1;

    bool bExitFlag = false;
    PollSound();

    if (loadMode && notifyNoSaved) {
        notifyNoSaved = 0;
        NormalDialog((*GameText)[GENERAL_TEXT_NO_SAVED_GAMES],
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
            DATA(0x00683470) static int lastIMHoverID = -1;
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

// Like GetThisPlayer above: inlined at every caller.
DC_ADDRESS(0x13f748, 0x28)
MAC_ADDRESS(0x17fb78, 0x2c)
DC_LOC(6296, 3)
inline int TSingleSelectionWindow::GetThisPlayerGamePos()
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
            if (!loadMode) {
                gpGame->sSetup.startingBonus[i] =
                    static_cast<signed char>(pPlayer->m_startBonusIndex);
                gpGame->sSetup.startingHero[i] = -1;
                if (pPlayer->m_townType != -1)
                    gpGame->sSetup.alignment[i] = TTownType(pPlayer->m_townType);
                else if (pPlayer->IsHuman())
                    gpGame->sSetup.alignment[i] =
                        m_currentHeader->m_setup.alignment[i];
                else if (gpGame->sSetup.playerPos[i] >= 0)
                    gpGame->sSetup.alignment[i] = pick_alignment(
                        gpGame->sMapHeader.PlayerSlotAttributes[i]
                            .legal_alignments, false);
                if (!loadMode)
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
            pNewPlayerUpdateMan->requestRandomMapHeaders(pNetMsg->m_dpidFrom);
        break;
    case RS_GAME_TRANSMIT_INIT: {
        receivedMaps = true;
        if (GetThisPlayer() && GetThisPlayer()->m_playerPos == -1) {
            DestroyMsg(pNetMsg);
            RemoteCleanup();
            cancel = true;
            NormalDialog(
                (*GameText)[GENERAL_TEXT_HOST_LAUNCHED_WITHOUT_PLAYER],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return true;
        }
        if (OnGameTransmitInitMsg(pNetMsg)) {
            DestroyMsg(pNetMsg);
            return true;
        }
    }
        // fall through - a failed transfer is a lost session
    case RS_SESSION_LOST:
        NormalDialog(
            (*GameText)[GENERAL_TEXT_CONNECTION_LOST],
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
                (*GameText)[GENERAL_TEXT_HOST_LEFT_GAME_CD_REQUIRED],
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
    case RS_RANDOM_MAP_HEADER_INFO_INIT:
        onRandomMapHeaderInfoInitMsg(pNetMsg);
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

// singleselectionwindow.cpp:6649.
// DC6651 constructs CPingResponseMsg, the distinct response class with the
// same payload as CPingMsg.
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

// singleselectionwindow.cpp:6655. DC's typed pMsg is CPingResponseMsg*, and
// DC6659 calls TTextResource::operator[].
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

// Inlined in HandleNetMsg.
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

// Inlined in HandleNetMsg.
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
            CMapHeaderRequestMsg msg(0, i);
            TransmitRemoteDataDPID(&msg, dpidHost, false, true);
            logFile.Log(DATA_COMPGEN(0x006838d8, missingHeaderLog,
                            "Missing Header [%d]"),
                        i);
            missing = true;
        }
    }
    for (i = 0; i < m_randomMapHeaders.size(); ++i) {
        if (m_randomMapHeaders[i].m_setup.bThisFileInitialized == 0) {
            CMapHeaderRequestMsg msg(1, i);
            TransmitRemoteDataDPID(&msg, dpidHost, false, true);
            logFile.Log(DATA_COMPGEN(0x006838d8, missingHeaderLog,
                            "Missing Header [%d]"),
                        i);
            missing = true;
        }
    }
    return missing;
}

// Inlined in HandleNetMsg.
DC_ADDRESS(0x14060c, 0x56)
MAC_ADDRESS(0x180ba4, 0x80)
DC_LOC(6709, 11)
bool TSingleSelectionWindow::OnReqHeaderConfirmMsg(CNetMsg* pNetMsg)
{
    if (!CheckMissingHeaders(pNetMsg->m_dpidFrom)) {
        logFile.Log(DATA_COMPGEN(0x006838ac, noMissingHeadersLog,
                        "No Missing Headers"));
        // DC 6715 constructs and sends the temporary in one expression.
        TransmitRemoteDataDPID(&CHeaderConfirmMsg(), pNetMsg->m_dpidFrom,
                               false, true);
    }
    return true;
}

// DC's body is a ten-byte return-1 stub (6723, 6769, 6770), so the
// Windows transfer path is reconstructed from retail, not missing DC text.
// Windows reuses the request-message slot across both failure arms. The
// shared transfer body now compiles for Mac using its evidenced fork adapter
// and fourteen-byte DateTimeRec; Windows keeps its eight-byte FILETIME.
// The native comparison currently retains SGameSetupOptions assignments
// that retail expands, and splits the file-adapter destructor over two exits.
// Those helper/lifetime frontiers remain explicit; no exact Mac claim is made.
// Two release VERIFYs on the received row index once stood before `sel =
// temp`; the stub DC body offers no line evidence for them, and their five
// size() expansions (cb 42 each) starved the root budget so both request
// constructors and the temp destructor stayed calls (85.86%). Without them
// the third assignment is still refused (budget 238 < cb 257) and the tail
// expands as retail does (90.52%). Assigning the selection row directly,
// like the transfer and header rows, instead of through a `sel` reference
// gives 91.19%; getHeaderDirectory's guarded returns raise it to 96.68%,
// where the call sequence agrees with retail. Retail's early exits share a
// final epilogue that never saw EBX, while both access arms restore it on
// their own way out: one `||` guard (Mac 0x180c48..0x180c64 tests both
// before one `return 1`) plus a single trailing `return 1` after the arms
// (Mac joins both arms at 0x18125c before its one result) gives that
// shrink-wrapped save (99.97%). That left one commuted
// `lea edx, [eax + edi]` in the third byte-copy loop of the m_fileHeaders row
// assignment; reading the sender through the typed `mapFileNameMsg` at the
// two request sends, like every other field, instead of through the
// untyped parameter closes it (100%; either site alone does too).
// Controls: two guarded returns with the shared tail duplicate
// the epilogue inline (92.17%); the `||` guard with returns in each arm,
// a positive wrapping guard with or without arm returns, empty(), `true`
// returns and hoisting the message cast keep EBX in the prologue (96.6x%).
VA(0x00589710, 0x40F)
DC_ADDRESS(0x140664, 0xa)
MAC_ADDRESS(0x180c24, 0x668)  // anchor-callee HandleNetMsg's RS_MAP_FILE_NAME arm forwards the msg
DC_LOC(6723, 48)
bool TSingleSelectionWindow::OnMapFileNameMsg(CNetMsg* pNetMsg)
{
    CMapFileNameMsg* mapFileNameMsg = static_cast<CMapFileNameMsg*>(pNetMsg);
    if (m_fileHeaders.size() == 0 || !receivingMaps)
        return true;
#if defined(HOMM3_TARGET_MAC)
    // Mac 0:0x180c68..0x180c98 opens through the native fork adapter.
    // Native getHeaderDirectory returns an eight-byte directory adapter;
    // its shared pathname declaration still needs the native pointer-cell
    // model. Preserve the pointer value at this platform boundary.
    MacFileAdapter file;
    if (file.open(static_cast<const MacDirectoryAdapter*>(
                      static_cast<const void*>(getHeaderDirectory())),
                  mapFileNameMsg->m_mapFileName, 0, 0, false) == 0)
#else
    changeToHeaderDirectory();
    if (_access(mapFileNameMsg->m_mapFileName, 0) == 0)
#endif
    {
#if !defined(HOMM3_TARGET_MAC)
        chdir("..");
#endif
        GameSelectionHeadersStruct mapHeader;
        GetHeader(getHeaderDirectory(),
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

// inlined at all three known call
// sites.
DC_ADDRESS(0x140670, 0x7c)
MAC_ADDRESS(0x18128c, 0x50)
DC_LOC(6773, 3)
inline void UpdateTurnDuration()
{
    g_turnDuration.SetDuration(
        g_turnDurationMinutes[gpGame->sSetup.turnDuration] * 60 * 1000);
}

// The extra month type is saved and restored before the month type.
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

    // Loads the received RMT%sRC.BIN file named in the preferences, then
    // saves the original-game snapshot as orig.dat, as
    // advManager::LoadRemote does.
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
    CNewSetupInfoMsg* msg = static_cast<CNewSetupInfoMsg*>(pNetMsg);
    gpGame->sSetup = msg->m_gameSetupOptions;
    m_randomMapSelected = msg->m_randomMapSelected;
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

// SoD 3.1 (replaced in Complete): the 1.4/3.2/4.0 group is later; the
// Chinese /Od body (0x6813a0) and English SoD 3.1 (strings 3.1, 1.3, 1.0
// only) accept just 1.3 with 3.1.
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
    int compare = stricmp(gameVersion, otherVersion);
    if (compare == 0)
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

// A player joins the lobby: log the dpid, version-gate them (host
// side only - a non-host client under video pause skips straight to
// the roster merge) with a CBadVersionMsg reply on failure, seat the
// newcomer, keep chat fresh, start their header-transfer job, place
// them on the advanced pane (first free human-legal seat) or re-seat
// the main pane, then broadcast the full roster and announce them in
// chat. The /Od SoD 3.1 body sends the reply as a temporary built inside
// the TransmitRemoteDataDPID call (its arguments are pushed first); that
// form costs HandleNetMsg, which expands this, 100 -> 96.57.
VA(0x00589FA0, 0x2D9)
DC_ADDRESS(0x140a74, 0x214)
MAC_ADDRESS(0x181694, 0x268)  // anchor-callee RS_NEW_PLAYER arm; owns the 'OnNewPlayerMsg %d' log line, size 1.37x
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
#if defined(HOMM3_TARGET_MAC)
    MakeHeroFilter();
#endif
    chatMan.PlayerEnterMsg((*GameText)[GENERAL_TEXT_PLAYER_ENTERS_GAME_FORMAT],
                   pMsg->m_playerInfo.sName);
    DisplayChat();
    return true;
}

// DC HandleNetMsg calls this ordinary bool helper; its pPlayer local is
// CNetPlayerInfo*, not the derived handler record. Inlined in HandleNetMsg.
DC_ADDRESS(0x140c88, 0xc6)
MAC_ADDRESS(0x181910, 0x12c)
DC_LOC(6937, 29)
bool TSingleSelectionWindow::OnPlayerDroppedMsg(CNetMsg* pNetMsg)
{
    CNetPlayerInfo* pPlayer = netPlayerHandler.GetPlayer(pNetMsg->m_dpidFrom);
    removePlayer(pNetMsg->m_dpidFrom);
    pNewPlayerUpdateMan->PlayerDropped(pNetMsg->m_dpidFrom);
    if (pPlayer)
        chatMan.PlayerDropMsg((*GameText)[GENERAL_TEXT_PLAYER_LEFT_GAME_FORMAT], pPlayer->sName);
    UpdateNameLists();
    DisplayChat();
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    this->Update();
    return true;
}

// Both Mac and SoD 3.1 (0x681980) put this between OnPlayerDroppedMsg
// and SendPlayerPositions. Complete adds the serialized receiver and
// emits its destructor at 0x58a300. The receive result is ignored.
DC_ADDRESS(0x140d50, 0x22)
MAC_ADDRESS(0x181a3c, 0xac)
DC_LOC(6968, 10)
bool TSingleSelectionWindow::OnNewMapHeaderInfo(CNetMsg* pNetMsg)
{
    CNewMapHeaderInfoMsg pMsg;
    pMsg.readMessage(pNetMsg);
    gpGame->SetupOrigData();
    return true;
}

// DC keeps these helpers out of line; inlined at the advanced-options call
// sites.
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

// DC keeps this source helper out of line; Complete's larger setup message
// adds the window's mode byte and eight random-map option dwords. Inlined in Finish.
DC_ADDRESS(0x140ee4, 0x40)
MAC_ADDRESS(0x181c70, 0x110)
DC_LOC(7009, 6)
bool TSingleSelectionWindow::SendSetupInfo(
    unsigned long dpid)
{
    CNewSetupInfoMsg msg(&gpGame->sSetup);
    msg.m_randomMapSelected = m_randomMapSelected;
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

VA_COMPGEN(0x0058A300, 0x13F, IMPLICIT_DTOR, CNewMapHeaderInfoMsg)

// Reject incompatible sender versions before starting the header transfer.
// The short message form has no version string, so it uses "1.0".
// Starting a transfer resizes both header lists and clears their received flags.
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
    loadMode = pMsg->m_loadGameMode;
    m_fileHeaders.clear();
    m_fileHeaders.resize(count);
    SelectionHeaders.clear();
    SelectionHeaders.resize(count);
    for (int i = 0; i < count; ++i)
        m_fileHeaders[i].m_setup.bThisFileInitialized = 0;
    return true;
}

VA(0x0058A780, 0x2BA)
MAC_ADDRESS(0x181ecc, 0x98)  // anchor-callee the 1083 arm's single call
OD_ADDRESS(0x681f50, 0x14d)
void TSingleSelectionWindow::onRandomMapHeaderInfoInitMsg(CNetMsg* netMsg)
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

VA(0x0058AA40, 0x3AE)
DC_ADDRESS(0x14111c, 0x1e0)
MAC_ADDRESS(0x181f64, 0x590)
OD_ADDRESS(0x6820f0, 0x192)
DC_LOC(7077, 15)
bool TSingleSelectionWindow::OnGameHeaderInfoMsg(CNetMsg* pNetMsg)
{
    CGameHeaderInfoMsg pMsg;
    pMsg.readMessage(pNetMsg);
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

// Inlined in HandleNetMsg.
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

// Inlined in HandleNetMsg.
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

// DC's body only returns; the original callback performs no operation.
DC_ADDRESS(0x141448, 0x8)
DC_LOC(7139, 2)
void TSingleSelectionWindow::OnNameSlider(int newIndex)
{
}

// Dreamcast retains this member boundary; inlined in the chat slider wrapper
// below.
DC_ADDRESS(0x141450, 0x68)
MAC_ADDRESS(0x18266c, 0x38)
DC_LOC(7143, 4)
inline void TSingleSelectionWindow::OnChatWindowSlider(int newIndex)
{
    chatMan.SetPosition(newIndex);
    DisplayChat();
}

// Dreamcast retains this member boundary; inlined in the file-slider
// callback below.
DC_ADDRESS(0x1414b8, 0x2a)
MAC_ADDRESS(0x1826a4, 0x2c)
DC_LOC(7149, 5)
inline void TSingleSelectionWindow::OnFileMenuSlider(int newIndex)
{
    currentIndex = newIndex;
    SetCurrentMap(currentMap, true);
}

// Inlined into SliderDuration: a host setup broadcast followed by the
// full-window redraw and duration-clock refresh.
DC_ADDRESS(0x1414e4, 0xc4)
MAC_ADDRESS(0x1826d0, 0xa0)
DC_LOC(7156, 20)
inline void TSingleSelectionWindow::OnDurationSlider(int newIndex)
{
    // Dead in retail (never used; SoD 3.1 /Od 0x6825b0, unconfirmed in
    // Complete): the message Dreamcast's Update(message&) took.
    message msg;
    durationIndex = newIndex;
    gpGame->sSetup.turnDuration = static_cast<signed char>(durationIndex);
    if (gbRemoteOn && IsHost())
        SendSetupInfo(0);
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    Update();
}

// Dreamcast retains this source helper; inlined into
// CSingleSelectionChatEdit::SendChat: the setup-ping special case, the local
// player's formatted chat line, the repaint, and the final guaranteed chat
// broadcast.
DC_ADDRESS(0x1415a8, 0xf4)
MAC_ADDRESS(0x182770, 0x138)
DC_LOC(7178, 32)
inline void TSingleSelectionWindow::SendChat(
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
            else if (currFace == -1)
                currFace = pPlayer->m_availableHeroesCount - 1;
            else {
                currFace = -1;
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
            else if (currFace == -1)
                currFace = 0;
            else {
                currFace = -1;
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
    // DC 7299/7300, 7306/7307 and 7310/7311 are three early returns.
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

// DC line 7324..7333 proves the pPlayer local and the early return on the
// then-arm (only the GetPlayer path stores pPlayer).
DC_ADDRESS(0x141a14, 0x60)
MAC_ADDRESS(0x182c14, 0x44)
DC_LOC(7323, 12)
CNetPlayerHandlerPlayer* TSingleSelectionWindow::GetThisPlayer()
{
    CNetPlayerHandlerPlayer* pPlayer;
    if (iMPNetProtocol == MP_HOTSEAT)
        return &netPlayerHandler.m_humanPlayers[0];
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
    // DC 7364/7365 returns before the assignment, rather than nesting it.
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
    notifyNoSaved = 0;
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
    // DC line 7408 names this helper; inlined here.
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
    sortDirection = 1;
    sortWhich = 0;
    TurnOffScenarioOptions();
    TurnOffAdvancedOptions();
    char text[0x100];
    CNewHostMsg* pMsg = static_cast<CNewHostMsg*>(pNetMsg);
    TurnChatOn(true);
    CNetPlayerHandlerPlayer* pPlayer = netPlayerHandler.GetPlayer(pMsg->m_dpidHost);
    if (pPlayer)
        sprintf(text, (*GameText)[GENERAL_TEXT_NEW_HOST_FORMAT], pPlayer->sName);
    else
        sprintf(text, (*GameText)[GENERAL_TEXT_NEW_HOST_FORMAT],
                DATA_COMPGEN(0x00683958, unknownHostName, "????????????"));
    chatMan.SystemMsg(text);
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

// DC proves the IsHost/IsMultiPlayer split, setup/header/player locals and
// the helper sequence; the local seat exchange uses the PC setup.playerPos
// byte array.
VA(0x0058B790, 0x2A3)
DC_ADDRESS(0x142028, 0x180)
MAC_ADDRESS(0x183224, 0x150)  // shared helper sequence + Complete seat data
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
                SendPlayerPositions(0);
                CheckFaces();
                SendPlayerFaces();
            }
        }
    } else {
        SetFocus(-1);
        CNetPlayerHandlerPlayer* player = GetThisPlayer();
        if (mp->PlayerSlotAttributes[pos].CanBeHuman) {
            if (player->m_playerPos == pos) {
                // Evidence: the arm is empty in SoD 3.1 /Od (0x68336f); its
                // Dreamcast lines 7545..7567 emit nothing.
            } else {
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
                player->m_townType = -1;
                MakeHeroFilter();
            }
        }
    }
    UpdateAllyEnemyFlags(true);
}

// The host's authoritative roster lands: clear every seat, merge each
// live human record (creating seats for newcomers), take the computer
// block wholesale, then retitle the handicap labels and redraw.
VA(0x0058BA40, 0x175)
DC_ADDRESS(0x1421a8, 0x38c)
MAC_ADDRESS(0x183374, 0x1c8)
DC_LOC(7591, 71)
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

VA(0x0058BBC0, 0xAC)
DC_ADDRESS(0x142534, 0xbc)
MAC_ADDRESS(0x18353c, 0x9c)
OD_ADDRESS(0x6836d0, 0x88)
DC_LOC(7665, 15)
void TSingleSelectionWindow::CheckFaces()
{
    // DC 7673 gates the player; 7675 separately tests the occupied face.
    CNetPlayerHandlerPlayer* pPlayer;
    for (int i = 7; i >= 0; --i) {
        pPlayer = netPlayerHandler.GetPlayerInPos(i);
        if (pPlayer && pPlayer->m_heroIndex != -1) {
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
        if (pPlayer->IsHuman() && pPlayer->m_playerPos != -1) {
            CRequestHeroFaceReplyMsg msg(pPlayer->m_playerPos,
                                         pPlayer->m_heroIndex);
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
        }
    }
}

// The begin-button gate. Complete prefixes DC's body with the random-map
// arm: generate the picked slot, read its header back into the window's own
// row and push it into gpGame exactly as UpdateGameVars' field_37F arm does.
// Then the five refusals - map format against the running game context (one
// test for a save, one comparison for a scenario), the disabled begin
// button, an empty list, the local seat having no position, and fewer than
// two seated players in a network game - before the pointer/session/progress
// preamble hands off to BeginSavedGame or BeginNewGame.

VA(0x0058BCE0, 0x5AF)
DC_ADDRESS(0x142674, 0x1fc)
MAC_ADDRESS(0x183698, 0x51c)  // begin-button caller and DC source shape
DC_LOC(7698, 55)
bool TSingleSelectionWindow::OnBeginGame()
{
    if (m_randomMapSelected) {
        std::string name = getRandomMapName();
        if (gbRemoteOn) {
            CRandomMapGeneratingMsg msg;
            TransmitRemoteDataDPID(&msg, NET_BROADCAST_DPID, false, true);
        }
        if (!generateRandomMap(name.c_str()))
            return false;
        if (GetHeader(DATA_COMPGEN(0x006836ac, randomMapsDir, "random_maps"),
                      const_cast<char*>(name.c_str()), &m_localHeader))
            return false;
        applyHeaderToGame(&m_localHeader);
    }

    if (!loadMode && gpGame->sMapHeader.iVersion != MAP_FORMAT_SHADOW_OF_DEATH
            && gpGame->sMapHeader.iVersion != MAP_FORMAT_RESTORATION_OF_ERATHIA
            && gpGame->sMapHeader.iVersion != MAP_FORMAT_ARMAGEDDONS_BLADE)
        return false;

    if (loadMode) {
        int gameVersionClass =
            savedGameVersionClass(m_currentHeader->m_saved.getGameVersion());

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
        if (m_commonGameContext < mapVersionClass(gpGame->sMapHeader.iVersion)) {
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
VA(0x0058C570, 0x3E7)
DC_ADDRESS(0x1429e8, 0x2b4)
MAC_ADDRESS(0x183d5c, 0x33c)
OD_ADDRESS(0x6840a0, 0x29a)
DC_LOC(7822, 65)
bool TSingleSelectionWindow::BeginNewGame()
{
    int gameVersionClass;
    if (m_commonGameContext == GAME_CONTEXT_SOD
            || m_commonGameContext == GAME_CONTEXT_COMPLETE)
        gameVersionClass = GAME_VERSION_SOD;
    else if (m_commonGameContext == GAME_CONTEXT_AB)
        gameVersionClass = GAME_VERSION_AB;
    else
        gameVersionClass = GAME_VERSION_ROE;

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
        if (pPlayer->m_playerPos != -1 && pPlayer->m_heroIndex != -1)
            playerHeroFaces[pPlayer->m_playerPos] =
                THeroID(pPlayer->m_availableHeroes[pPlayer->m_heroIndex]);
    }
    gpGame->NewMap(gpGame->sSetup.m_path, gMapName, playerHeroFaces,
                   gameVersionClass);
    IncProgressBar(true);

    if (gbRemoteOn) {
        CNewMapHeaderInfoMsg mapHeaderMsg(&gpGame->sMapHeader);
        // The player-recipient overload with toWho=0 (Mac uses the DPID
        // overload).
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
            char line[256];
            sprintf(line, "%s\n", netPlayerHandler.m_humanPlayers[i].sName);
            strcat(sNames, line);
        }
    }
    nameList1->SetText(sNames);
    sNames[0] = 0;
    for (i = 4; i < kNumPlayers; ++i) {
        if (netPlayerHandler.m_humanPlayers[i].IsHuman()) {
            char line[256];
            sprintf(line, "%s\n", netPlayerHandler.m_humanPlayers[i].sName);
            strcat(sNames, line);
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
        pPlayer->m_heroIndex = -1;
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
    long alignmentCount = get_alignment_count(
        static_cast<unsigned short>(slotAtt->legal_alignments));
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

// The /Od SoD 3.1 body returns the random-hero test without a local
// (0x684c70); that form is 98.44 here.
VA(0x0058CFB0, 0x129)
DC_ADDRESS(0x14332c, 0x116)
MAC_ADDRESS(0x18479c, 0x154)
OD_ADDRESS(0x684c70, 0x102)
DC_LOC(8067, 36)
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
    if (slotAtt->hasRandomHero)
        return true;
    return false;
}

VA(0x0058D0E0, 0x10A)
DC_ADDRESS(0x143444, 0x104)
MAC_ADDRESS(0x1848f0, 0x12c)
OD_ADDRESS(0x684dc0, 0x144)
DC_LOC(8107, 34)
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
        // nonRandomHeroId in the same position. Retail.
        heroId = slotAtt->nonRandomHeroCustomPortrait;
    }
    const std::map<int, CMapHeaderData::type_map_hero_info>& setups =
        gpGame->sMapHeader.m_heroPlayerSetups;
    std::map<int, CMapHeaderData::type_map_hero_info>::const_iterator it = setups.find(heroId);
    if (it != setups.end() && it->second.m_portrait != -1)
        heroId = it->second.m_portrait;
    return heroId;
}

// Dreamcast preserves this helper boundary; Complete inlines it in
// getHeroName. DC's early-return order: generated/random hero first, then
// the fixed hero and finally the selected available hero (lines
// 8151..8162).
DC_ADDRESS(0x143548, 0xb0)
MAC_ADDRESS(0x184a1c, 0xc8)
DC_LOC(8143, 21)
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

// The selected seat's town. Dreamcast falls back to pick_alignment when a
// multi-town slot has no committed town; Complete returns -1 instead.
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
        return static_cast<TTownType>(player->m_townType) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;
    return pick_alignment(
        static_cast<unsigned short>(slotAtt->legal_alignments), true);
}

// SoD 3.1 (replaced in Complete): the /Od body (0x685100) searches the
// setups through a const map, calling the const find; Complete calls the
// non-const _Tree::find (0x58eb60, from 0x58d27b and 0x58d38a).
VA(0x0058D1F0, 0x1E7)
DC_ADDRESS(0x1436b4, 0x15c)
MAC_ADDRESS(0x184b94, 0x200)
DC_LOC(8201, 27)
const char* TSingleSelectionWindow::GetHeroName(int gamePos)
{
    CMapHeaderData::TPlayerSlotAttributes* slotAtt =
        &gpGame->sMapHeader.PlayerSlotAttributes[gamePos];
    if (loadMode) {
        if (slotAtt->nonRandomHeroId != eHeroNone) {
            if (strlen(slotAtt->nonRandomHeroCustomName) > 0)
                return slotAtt->nonRandomHeroCustomName;
        }
        int heroId = gpGame->sSetup.startingHero[gamePos];
        if (heroId == eHeroNone)
            return (*GameText)[GENERAL_TEXT_SETUP_NONE];
        std::map<int, CMapHeaderData::type_map_hero_info>& setups =
            gpGame->sMapHeader.m_heroPlayerSetups;
        std::map<int, CMapHeaderData::type_map_hero_info>::iterator it = setups.find(heroId);
        if (it != setups.end()
                && !it->second.m_name.empty())
            return it->second.m_name.c_str();
        return gpGame->heroPool[heroId].name;
    }
    int heroId = GetHeroInPos(gamePos);
    if (heroId == eHeroNone)
        return (*GameText)[GENERAL_TEXT_SETUP_NONE];
    if (slotAtt->nonRandomHeroId != eHeroNone) {
        if (strlen(slotAtt->nonRandomHeroCustomName) > 0)
            return slotAtt->nonRandomHeroCustomName;
    }
    if (slotAtt->nonRandomHeroId != eHeroNone && !slotAtt->GenerateHero
            && !slotAtt->hasRandomHero)
        heroId = slotAtt->nonRandomHeroId;
    std::map<int, CMapHeaderData::type_map_hero_info>& setups =
        gpGame->sMapHeader.m_heroPlayerSetups;
    std::map<int, CMapHeaderData::type_map_hero_info>::iterator it = setups.find(heroId);
    if (it != setups.end()
            && !it->second.m_name.empty())
        return it->second.m_name.c_str();
    return gpGame->heroPool[heroId].name;
}

// Inlined in both CEnterNameEdit overrides. DC line 8231 overrides gamePos
// from a platform-specific field and line 8252 reads a stored icon
// position; Complete keeps the supplied row and passes -1 to
// DrawHeroAdvancedOption.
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

// singleselectionwindow.cpp:8256. Update calls it at DC4340.
// Each row resolves its seated player and name widget, then chooses the
// computer label or player name.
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

// DC 8299/8434 recover CalcPosition/GetDisplayTown; 8504/8511 name
// HasRandomHero/HasNonRandomHero, and 8603/8631 name
// IsHost/IsHuman/IsMultiPlayer. Complete's GetDisplayTown keeps -1 for an
// uncommitted multi-town seat. The resource-bonus arm selects by townType and
// breaks rather than falling through into the random case.
VA(0x0058d510, 0xA40)
DC_ADDRESS(0x143a7c, 0x158a)
MAC_ADDRESS(0x184ff0, 0xccc)  // anchor-callee both CEnterNameEdit overrides call it (pos, 1, -1) after the name commit, matching DC OnNameChange->DrawHeroAdvancedOption; also called from WindowHandler per DC edge; size 0.48x
DC_LOC(8297, 344)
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
            tinyFont->DrawBoundedString((*GameText)[GENERAL_TEXT_SETUP_NONE],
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
            sprite = townType == eTownConflux ? 3 : townType;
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
                    (*GameText)[GENERAL_TEXT_SETUP_NONE],
                    gpWindowManager->screenBitmap, 240, position * 50 + 162, 71,
                    16, font::WHITE, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
            } else {
                randomHero->Draw(0, 0, randomHero->GetWidth(),
                    randomHero->GetHeight(),
                    gpWindowManager->screenBitmap, 252, position * 50 + 130, false);
                tinyFont->DrawBoundedString(
                    (*GameText)[GENERAL_TEXT_SETUP_RANDOM],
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
            if (townType == eTownConflux)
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
    widget* w = GetWidget(playerPos + HERO_SETTING_1_ID);
    w->show();
    w->Draw();
    if (!IsMultiPlayer())
        GetWidget(playerPos + PLAYER_NAME_EDIT_1)->Draw();
    if (update)
        gpWindowManager->UpdateScreen(13, position * 50 + 127, 382, 54);
}

// DC keeps this source helper separate (i/nextColor locals and the two
// ordered eligibility tests); Complete inlines it into OnNameClick. The
// first byte is setup.playerPos; the second PC-only veto is the game's
// dead-player flag in load mode (loadMode && gpGame->playerDead[i]).
DC_ADDRESS(0x145008, 0xa0)
MAC_ADDRESS(0x185cbc, 0x58)
DC_LOC(8643, 16)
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
    NormalDialog(gText, NORMAL_DIALOG_DEFAULT, 20000, -1, -1, 0, -1, 0, -1, 0,
                 -1, 0);
    return true;
}

VA(0x0058dfb0, 0x320)
DC_ADDRESS(0x145120, 0x6)
MAC_ADDRESS(0x185dac, 0x258)
DC_LOC(8675, 53)
void TSingleSelectionWindow::OnDeleteFile()
{
    if (SelectionHeaders.size() == 0)
        return;
    if (gbRemoteOn && !saveGameMode)
        return;
    if (!loadMode && !saveGameMode)
        return;
    char* fileName = SelectionHeaders[currentMap].m_setup.cFilename;
    sprintf(gText, (*GameText)[GENERAL_TEXT_DELETE_SAVE_PROMPT_FORMAT], fileName);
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
    fileSlider->SetResolution(SelectionHeaders.size() - (g_scenarioListVisibleRows - 1));
    if (SelectionHeaders.size() != 0) {
        SortMaps(SORT_MAPS_BY_VERSION, true, true);
        SetCurrentMap(0, true);
    } else {
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        SetCurrentMap(-1, true);
    }
}

// DoModal's update callback: forwards to TSingleSelectionWindow::Update. The
// DC message& parameter survives in the callback interface but is unused.
VA(0x0058e2d0, 0xB)
DC_ADDRESS(0x145128, 0x22)
MAC_ADDRESS(0x186004, 0x24)  // anchor-address-take DoModal + tail target
OD_ADDRESS(0x686940, 0x1b)
DC_LOC(8749, 3)
static int Update(message& msg)
{
    return g_scenarioSelectionWindow->Update();
}

DC_ADDRESS(0x14514c, 0x52)
MAC_ADDRESS(0x186028, 0x40)
DC_LOC(8758, 4)
inline CSingleSelectionNetMsgHandler::CSingleSelectionNetMsgHandler()
{
    m_wasCompressed = false;
}

// Slot zero of the CSingleSelectionNetMsgHandler vtable: the implicit
// destructor wrapper. Dreamcast proves the derived class/vtable and base
// construction (dc 0x14514c).
VA_COMPGEN(0x0058e2e0, 0x21, SCALAR_DELETING_DTOR,
           CSingleSelectionNetMsgHandler)
MAC_COMPGEN_ADDRESS(0x1755b0, 0x60, SCALAR_DELETING_DTOR, CSingleSelectionNetMsgHandler)

// COMDAT pairing: CRequestHeroFaceReplyMsg's two-argument constructor
// (message id 0x40c), the out-of-line copy of the header inline.
// Canonical inline body and VA are above in this module.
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
    CNetMsg* pMsg;
    switch (pNetMsg->m_subType) {
    case RS_REQUEST_HERO_FACE:
        g_scenarioSelectionWindow->OnRequestHeroFaceMsg(pNetMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_TOWN_UPDATE:
        g_scenarioSelectionWindow->OnTownUpdateMsg(pNetMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_SETAGR:
        g_scenarioSelectionWindow->OnSetAGRMsg(pNetMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_REQUEST_HERO_FACE_REPLY:
        g_scenarioSelectionWindow->OnRequestHeroFaceReplyMsg(pNetMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_CHAT_MSG:
        g_scenarioSelectionWindow->ReceiveChat(
            pNetMsg->m_dpidFrom, static_cast<CChatMsg*>(pNetMsg)->m_sMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_SETUP_PING:
        g_scenarioSelectionWindow->OnPingMsg(pNetMsg);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    case RS_SETUP_PING_RESPONSE:
        g_scenarioSelectionWindow->OnPingResponseMsg(pNetMsg, true);
        pMsg = GetRemoteData(true, NULL);
        DestroyMsg(pMsg);
        return NULL;
    default:
        if (m_wasCompressed)
            DestroyMsg(pNetMsg);
        return NULL;
    }
}

VA_COMPGEN(0x0057d130, 0x21, SCALAR_DELETING_DTOR, TSingleSelectionWindow)  // dc 0x1495e4

// Retail 0x58e700, the seat-assignment entry the nine OnNewPlayerMsg /
// OnUpdatePlayerPosMsg sites reach. Complete-only in this shape: DC's
// SetNewPlayerSlot takes a dpid and returns a byte, retail's takes the
// CNetPlayerInfo record and returns nothing (no exit sets a result).

// It seats the player, recomputes the shared game-context level through
// getCommonGameContext's feature-bitset intersection, and when that
// level MOVES it rebuilds the random-map setup, re-gates the advanced pane
// against the new level, and - when the level drops to zero - walks the
// eight map slots and clears every seat still holding the ninth (Conflux)
// alignment. The inner GetPlayerInPos scan is expanded THREE times, once
// per use, each with its computer-bank fallback.
// 2026-09-06: GetDisplayTown(pos) and UpdateTown(pos, eTownNeutral, 0)
// restore the shared source boundaries (68.8219 -> 98.89). Dreamcast names
// both helpers: GetDisplayTown at 8166 includes HasMultipleTowns; UpdateTown
// at 7997 calls GetCompPlayerInPos, MakeHeroFilter, CheckFaces and the row
// redraw. Complete +0x236 repeats the HasRandomAlignment test because the
// GetDisplayTown -> HasMultipleTowns boundary survives optimization. The
// reset at +0x278 is UpdateTown expanded with CheckFaces still called.
// Flattening both helpers was 68.8219; restoring only GetDisplayTown is
// 71.87 and retains HasMultipleTowns while expanding CheckFaces. Both real
// source calls are needed to recover retail's natural nested decisions.
// Residual (98.89%): the instruction sequence before +0x2cc agrees aside
// from branch displacements and folded symbols. After UpdateTown the
// candidate emits `mov ebx,esi; jmp` instead of joining retail's common
// `mov ebx,[ebp-4]` loop tail. Nested seat guards vs continues and a positive
// level-change scope vs the early return are byte-flat controls. Restoring
// UpdateTown's GetCompPlayerInPos call is also byte-flat, including its
// independently exact retained body. Folding each `required` expression
// into the bitset subscript reaches 100%; if/else assignment and one shared
// `required` are flat at 98.89%; bitset::test() adds the range check
// (92.17%). Mac computes the 2/1/0 index, then calls bitset<4>::test.
VA(0x0058e700, 0x2F9)
DC_ADDRESS(0x13b178, 0xb4)
MAC_ADDRESS(0x186224, 0x1e8)  // header-declared identity + anchor-callee AddNewPlayer/TurnOffAdvancedOptions, retail-only
DC_LOC(4446, 22)
void TSingleSelectionWindow::SetNewPlayerSlot(CNetPlayerInfo* playerInfo)
{
    netPlayerHandler.AddNewPlayer(playerInfo);

    int level = getCommonGameContext();
    if (level != m_commonGameContext) {
        m_commonGameContext = level;
        if (m_randomMapSelected)
            rebuildRandomMapPlayerSetup();
        if (inAdvancedOptions) {
            if (loadMode) {
                int savedGameVersion =
                    savedGameVersionClass(m_currentHeader->m_saved.getGameVersion());
                if (!static_cast<const std::bitset<4>&>(
                        g_gameContextFeatures[m_commonGameContext])[savedGameVersion])
                    TurnOffAdvancedOptions();
            } else {
                if (!m_randomMapSelected) {
                    int mapVersion = mapVersionClass(gpGame->sMapHeader.iVersion);
                    if (!static_cast<const std::bitset<4>&>(
                            g_gameContextFeatures[m_commonGameContext])[mapVersion])
                        TurnOffAdvancedOptions();
                }
                if (inAdvancedOptions && m_commonGameContext == 0) {
                    for (int i = 0; i < kNumPlayers; i++) {
                        if (gpGame->sSetup.playerPos[i] < 0)
                            continue;
                        CNetPlayerHandlerPlayer* player = netPlayerHandler.GetPlayerInPos(i);
                        if (!player)
                            player = netPlayerHandler.GetCompPlayerInPos(i);
                        if (player && GetDisplayTown(i) == eTownConflux) {
                            player->m_townType = eTownNeutral;
                            // Mac 0:0x1863d8 passes the stored town, not a literal.
                            UpdateTown(i, H3_ENUM_DECODE(TTownType, player->m_townType), false);
                        }
                    }
                }
            }
        }
    }
}

// Mac retains this helper; its OnPlayerDroppedMsg calls it.
MAC_ADDRESS(0x18640c, 0x3c)
void TSingleSelectionWindow::removePlayer(unsigned long dpid)
{
    netPlayerHandler.DeletePlayer(dpid);
    m_commonGameContext = getCommonGameContext();
}

VA(0x0058ea00, 0x6E)
MAC_ADDRESS(0x186448, 0xe0)
int TSingleSelectionWindow::getCommonGameContext()
{
    std::bitset<4> features = ~std::bitset<4>();
    for (int i = 0; i < kNumPlayers; ++i) {
        CNetPlayerHandlerPlayer* player = &netPlayerHandler.m_humanPlayers[i];
        if (player->dpid)
            features &= g_gameContextFeatures[player->m_version];
    }

    int level = 3;
    for (;;) {
        if (features[level])
            break;
        level--;
    }
    return level;
}

// ---------------------------------------------------------------------------
VA_COMPGEN(0x0058fef0, 0x8D, VECTOR_COPY_CTOR, hero)

// ---------------------------------------------------------------------------
// The vector<GameSelectionHeadersStruct> machinery behind m_fileHeaders /
// m_randomMapHeaders / SelectionHeaders.
VA_COMPGEN(0x0058ea70, 0x3B, VECTOR_DTOR, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058eab0, 0x21, VECTOR_SIZE, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058ebb0, 0x21, VECTOR_CAPACITY, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058ebe0, 0x33C, VECTOR_INSERT, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058ef20, 0x152, VECTOR_ERASE, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058f080, 0x26, VECTOR_DESTROY, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058f0b0, 0x3E, VECTOR_UCOPY, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058f480, 0x2C3, STD_CONSTRUCT, GameSelectionHeadersStruct)

VA_COMPGEN(0x005904f0, 0x31B, IMPLICIT_COPY_CTOR, GameSelectionHeadersStruct)

VA_COMPGEN(0x0058fc10, 0x222, IMPLICIT_COPY_CTOR, SCampaign)

VA_COMPGEN(0x0058fe40, 0x3B, VECTOR_UCOPY, CampaignScenarioInfo)

VA_COMPGEN(0x00593f50, 0x259, IMPLICIT_COPY_CTOR, SavedGameHeader)

// The _Tree copy ctor NewSMapHeader's own copy calls for heroPlayerSetups.
VA_COMPGEN(0x0058ff80, 0x31, TREE_CTOR, type_map_hero_info)

VA_COMPGEN(0x0058f750, 0x30A, IMPLICIT_COPY_ASSIGN, playerData)

VA_COMPGEN(0x00591650, 0x318, STD_COPY_BACKWARD, gameselectionheadersstruct)

// ---------------------------------------------------------------------------
// SortMaps' six std::sort instantiations, one family per SortMaps arm
// (BY_NAME, BY_PLAYERS, BY_VERSION, BY_SIZE, BY_VICTORY, BY_LOSS): _Sort_0,
// _Sort, _Median, _Unguarded_partition and _Unguarded_insert, beside the
// functors' operator()s.

VA_COMPGEN(0x00590070, 0x331, STD_SORT_0,
           gameselectionheadersstruct_tsortmapsbyname)  // SortMaps arm 0
VA_COMPGEN(0x00590ad0, 0x324, STD_SORT_0,
           gameselectionheadersstruct_tsortmapsbyplayers)  // SortMaps arm 1
VA_COMPGEN(0x00590e50, 0x331, STD_SORT_0,
           gameselectionheadersstruct_tsortmapsbyversion)  // SortMaps arm 2
VA_COMPGEN(0x00591310, 0x335, STD_SORT_0,
           gameselectionheadersstruct_tsortmapsbysize)  // SortMaps arm 3
VA_COMPGEN(0x00591970, 0x332, STD_SORT_0,
           gameselectionheadersstruct_tsortmapsbyvictory)  // SortMaps arm 4
VA_COMPGEN(0x00591cf0, 0x332, STD_SORT_0,
           gameselectionheadersstruct_tsortmapsbyloss)  // SortMaps arm 5

VA_COMPGEN(0x00592090, 0x14E, STD_SORT,
           gameselectionheadersstruct_tsortmapsbyname)  // self-recursive
VA_COMPGEN(0x005921e0, 0x38C, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_tsortmapsbyname)
VA_COMPGEN(0x00592570, 0x14E, STD_SORT,
           gameselectionheadersstruct_tsortmapsbyplayers)  // self-recursive
VA_COMPGEN(0x005926c0, 0x2D6, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_tsortmapsbyplayers)
VA_COMPGEN(0x005929a0, 0x14E, STD_SORT,
           gameselectionheadersstruct_tsortmapsbyversion)  // self-recursive
VA_COMPGEN(0x00592af0, 0x2C5, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_tsortmapsbyversion)
VA_COMPGEN(0x00592dc0, 0x14E, STD_SORT,
           gameselectionheadersstruct_tsortmapsbysize)  // self-recursive
VA_COMPGEN(0x00592f10, 0x2B6, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_tsortmapsbysize)
VA_COMPGEN(0x005931d0, 0x14E, STD_SORT,
           gameselectionheadersstruct_tsortmapsbyvictory)  // self-recursive
VA_COMPGEN(0x00593320, 0x2B8, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_tsortmapsbyvictory)
VA_COMPGEN(0x005935e0, 0x14E, STD_SORT,
           gameselectionheadersstruct_tsortmapsbyloss)  // self-recursive
VA_COMPGEN(0x00593730, 0x2BB, STD_UNGUARDED_INSERT,
           gameselectionheadersstruct_tsortmapsbyloss)

VA_COMPGEN(0x005939f0, 0x551, STD_MEDIAN,
           gameselectionheadersstruct_tsortmapsbyname)  // 1st call in _Sort
VA_COMPGEN(0x00594290, 0x87, VECTOR_COPY_CTOR, CampaignScenarioInfo)

VA_COMPGEN(0x00594320, 0x3B8, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_tsortmapsbyname)  // 2nd call in _Sort
VA_COMPGEN(0x005946e0, 0x321, STD_MEDIAN,
           gameselectionheadersstruct_tsortmapsbyplayers)
VA_COMPGEN(0x00594a10, 0x20E, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_tsortmapsbyplayers)
VA_COMPGEN(0x00594c20, 0x2FD, STD_MEDIAN,
           gameselectionheadersstruct_tsortmapsbyversion)
VA_COMPGEN(0x00594f20, 0x21B, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_tsortmapsbyversion)
VA_COMPGEN(0x00595140, 0x2E0, STD_MEDIAN,
           gameselectionheadersstruct_tsortmapsbysize)
VA_COMPGEN(0x00595420, 0x213, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_tsortmapsbysize)
VA_COMPGEN(0x00595640, 0x2DC, STD_MEDIAN,
           gameselectionheadersstruct_tsortmapsbyvictory)
VA_COMPGEN(0x00595920, 0x201, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_tsortmapsbyvictory)
VA_COMPGEN(0x00595b30, 0x2DF, STD_MEDIAN,
           gameselectionheadersstruct_tsortmapsbyloss)
VA_COMPGEN(0x00595e10, 0x204, STD_UNGUARDED_PARTITION,
           gameselectionheadersstruct_tsortmapsbyloss)

//   0x515480  20 B  bitset<4>::operator&=      - ICF-shared with bitset<10>
//   0x58eae0  14 B  bitset<4>::flip()          - the only 4-bit bitset here
//   0x58eaf0  21 B  bitset<4>::_Tidy(unsigned long)
//   0x58eb60  75 B  _Tree<int,type_map_hero_info>::find
//   0x58f0f0  23 B  _Tree<...>::lower_bound
//   0x58f110  73 B  _Tree<...>::_Lbound
VA_COMPGEN(0x00515480, 0x14, BITSET_AND_ASSIGN, Bitset4)

VA_COMPGEN(0x0058eae0, 0xE, BITSET_FLIP, Bitset4)

VA_COMPGEN(0x0058eaf0, 0x15, BITSET_TIDY, Bitset4)

VA_COMPGEN(0x0058eb50, 0xF, TREE_CONST_END, type_map_hero_info)

VA_COMPGEN(0x0058eb60, 0x4B, TREE_FIND, type_map_hero_info)

VA_COMPGEN(0x0058f0f0, 0x17, TREE_LOWER_BOUND, type_map_hero_info)

VA_COMPGEN(0x0058f110, 0x49, TREE_LBOUND, type_map_hero_info)

VA_COMPGEN(0x0058f160, 0x313, STD_COPY, GameSelectionHeadersStruct)

VA_COMPGEN(0x004d2c90, 0x1B3, STD_COPY, type_artifact_vector)

VA_COMPGEN(0x0058eb10, 0x36, TREE_COPY_ASSIGN, type_map_hero_info)

VA_COMPGEN(0x0058fa60, 0x1AA, IMPLICIT_COPY_CTOR, NewSMapHeader)

VA_COMPGEN(0x0058ffc0, 0xA8, TREE_INIT, type_map_hero_info)

VA_COMPGEN(0x00590810, 0x2BD, IMPLICIT_COPY_CTOR, CMapHeaderData)

VA_COMPGEN(0x0058fe80, 0x66, VECTOR_COPY_CTOR, THeroID)

VA_COMPGEN(0x005941b0, 0x6C, VECTOR_COPY_CTOR, hero_vector)

VA_COMPGEN(0x00594220, 0x6C, VECTOR_COPY_CTOR, type_artifact_vector)

VA_COMPGEN(0x0045c1a0, 0x28, BITSET_TIDY, Bitset156)

// Retail readMapPlayerSlot and SetNewPlayerSlot (0x58e700) share the
// four-bit feature test at 0x4cf960. The game TU expands it; this consumer
// retains the native 52-byte body and its call to _Xran at 0x4d1850.
// The same throw helper is called by SetupAdvancedOptions, OnBeginGame
// and getCommonGameContext. Keep the unreachable post-throw epilogue within
// the admitted extent.
// These are the canonical <bitset> bodies, with no forced instantiation.
VA_COMPGEN(0x004cf960, 0x34, BITSET_TEST, Bitset4)

VA_COMPGEN(0x004d1850, 0xCB, BITSET_XRAN, Bitset4)
