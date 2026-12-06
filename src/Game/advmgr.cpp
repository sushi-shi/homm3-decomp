#include "text.h"
#include "objnames.h"
#include "includes.h"
#include "homm3_limit.h"

#include <stdio.h>
#include <string.h>

#include "advmgr.h"
#include "philai.h"

#include "adventureoptionswindow.h"
#include "advmgr_objects.h"
#include "ai.h"
#include "ai_player.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "bottomviewsubwindow.h"
#include "button.h"
#include "campaignbrief.h"
#include "creature_bank.h"
#include "creaturegenerator4.h"
#include "creaturetype.h"
#include "csprite.h"
#include "exec.h"
#include "findpath.h"
#include "game.h"
#include "global.h"
#include "herospec.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mainmenu.h"
#include "misc.h"
#include "mousemgr.h"
#include "netgame.h"
#include "prefs.h"
#include "puzzlewindow.h"
#include "questlogwindow.h"
#include "quickherowindow.h"
#include "quickinfowindow.h"
#include "quicktownwindow.h"
#include "recruit.h"
#include "remote.h"
#include "resourcemanager.h"
#include "sample.h"
#include "singleselectionwindow.h"
#include "soundmgr.h"
#include "systemoptionswindow.h"
#include "terrain.h"
#include "textntry.h"
#include "townmgr.h"
#include "university_window.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"

char suffix[8];

// In the 38-entry cached-graphics list, entry 26 repeats entry 8's
// pskill.def. Complete appends two hero classes to cursorFilenames.
const char* CachedResourceFilenames[38] = { "diboxbck.pcx", "dialgbox.def", "iokay.def", "icancel.def", "resource.def", "artifact.def", "spells.def", "crest58.def", "pskill.def", "twcrport.def", "secskill.def", "imrlb.def", "ilckb.def", "heroqvbk.pcx", "ilck22.def", "imrl22.def", "cprsmall.def", "townqvbk.pcx", "itpt.def", "itmtl.def", "itmcl.def", "CrStkPu.pcx", "iViewCr.def", "iViewCr2.def", "resour82.def", "spellScr.def", "pskill.def", "secsk82.def", "imrl82.def", "ilck82.def", "HALLCSTL.def", "HALLRAMP.def", "HALLtowr.def", "HALLINFR.def", "HALLNECR.def", "HALLDUNG.def", "HALLSTRN.def", "HALLFORT.def" };
const char* TerrainFilenames[kNumTerrainTypes] = { "dirttl.def", "sandtl.def", "grastl.def", "snowtl.def", "swmptl.def", "rougtl.def", "subbtl.def", "lavatl.def", "watrtl.def", "rocktl.def" };
// River and road tilesets are indexed by type; type 0 (none) names "".
const char* RiverFilenames[kNumRiverTypes] = { "", "clrrvr.def", "icyrvr.def", "mudrvr.def", "lavrvr.def" };
const char* RoadFilenames[kNumRoadTypes] = { "", "dirtrd.def", "gravrd.def", "cobbrd.def" };
const char* cursorFilenames[kNumHeroClasses] = { "ah00_.def", "ah01_.def", "ah02_.def", "ah03_.def", "ah04_.def", "ah05_.def", "ah06_.def", "ah07_.def", "ah08_.def", "ah09_.def", "ah10_.def", "ah11_.def", "ah12_.def", "ah13_.def", "ah14_.def", "ah15_.def", "ah16_.def", "ah17_.def" };
const char* flagFilenames[kNumPlayers] = { "af00.def", "af01.def", "af02.def", "af03.def", "af04.def", "af05.def", "af06.def", "af07.def" };
const char* boatflagFilenames[3][kNumPlayers] = {
    { "abf01l.def", "abf01g.def", "abf01r.def", "abf01d.def", "abf01b.def", "abf01p.def", "abf01w.def", "abf01k.def" },
    { "abf02l.def", "abf02g.def", "abf02r.def", "abf02d.def", "abf02b.def", "abf02p.def", "abf02w.def", "abf02k.def" },
    { "abf03l.def", "abf03g.def", "abf03r.def", "abf03d.def", "abf03b.def", "abf03p.def", "abf03w.def", "abf03k.def" }
};
const char* boatIconFilenames[3] = { "ab01_.def", "ab02_.def", "ab03_.def" };
const char* boatFrothFilenames[3] = { "abm01_.def", "abm02_.def", "abm03_.def" };
int gbLastCheaterState = 0;
// StartLocalPlayerTurn shows the
// debug-level notice once.
int gbLastDebugState = 0;
// GetTurnAIVars resets it beside iCurHourGlassPhase.
int iSandAnim = 0;
static int g_unnamed65f688 = -1;
// The hourglass animation phase; game::NextPlayer and philAI write it.
int iCurHourGlassPhase = 0;
static int g_unnamed65f68c = 1;
int g_completeDrawFpsFrame = -1;
unsigned char g_cloudType[256] = {
    11, 7, 8, 129, 9, 10, 128, 33,
    108, 29, 30, 32, 28, 133, 34, 22,
    11, 7, 8, 113, 9, 10, 128, 126,
    108, 29, 30, 131, 28, 133, 34, 120,
    11, 7, 8, 129, 9, 10, 112, 127,
    108, 29, 30, 32, 28, 133, 125, 121,
    11, 7, 8, 113, 9, 10, 112, 103,
    108, 29, 30, 131, 28, 133, 125, 117,
    11, 7, 8, 129, 9, 10, 128, 33,
    108, 29, 30, 32, 12, 27, 25, 21,
    11, 7, 8, 113, 9, 10, 128, 126,
    108, 29, 30, 131, 12, 27, 25, 118,
    11, 7, 8, 129, 9, 10, 112, 127,
    108, 29, 30, 32, 12, 27, 1, 19,
    11, 7, 8, 113, 9, 10, 114, 103,
    108, 29, 30, 131, 12, 27, 1, 116,
    11, 7, 8, 129, 9, 10, 128, 33,
    108, 13, 30, 31, 28, 26, 34, 20,
    11, 7, 8, 113, 9, 10, 128, 126,
    108, 13, 30, 5, 28, 26, 34, 24,
    11, 7, 8, 129, 9, 10, 112, 127,
    108, 13, 30, 31, 28, 26, 125, 18,
    11, 7, 8, 115, 9, 10, 112, 103,
    108, 13, 30, 5, 28, 26, 125, 123,
    11, 7, 8, 129, 9, 10, 128, 33,
    108, 13, 30, 31, 12, 3, 25, 17,
    11, 7, 8, 113, 9, 10, 128, 126,
    108, 15, 30, 5, 12, 3, 25, 23,
    11, 7, 8, 129, 9, 10, 112, 127,
    108, 13, 30, 31, 14, 3, 1, 16,
    11, 7, 8, 115, 9, 10, 114, 103,
    108, 15, 30, 5, 14, 3, 1, 0
};

// The 28 xtrainfo.txt entries include the Witch Hut and Tree of Knowledge
// known-state strings (slots 12 and 18); all views share this storage.
const char* gExtraInfoText[28];
const char* gCreatureGenerator1Names[80];
const char* gCreatureGenerator4Names[2];
int g_completeDrawFpsTimes[COMPLETE_DRAW_FPS_FRAME_COUNT];
// completeDraw formats "FPS:%10.2f" here. The next verified datum bounds
// its zero-filled slot to 100 bytes, with a 97..100-byte array extent.
char g_completeDrawFpsText[100];

// ViewWorld owns its set/reset lifetime. An "adventure repaint suppressed"
// latch: DemobilizeCurrHero's draw gate, ViewPuzzle's closing redraw and
// updateRadar (its in-popup early return and its radar-icon frame select)
// read it.
int gbInViewWorld;
static unsigned long g_lastMapScrollTime;
unsigned long g_completeDrawFpsLastTime;
// The GoSolo combat-display gate.
bool gbGoSoloTest;
int giShowComputerRoute;
// StopCursor stops and clears this playback handle.
ds_memsample* hWalkSample;
// StopCursor clears the queued sample resource.
sample* newWalkSample;
bool gbGoSolo;
// StartLocalPlayerTurn restores this player after GoSolo.
int giSoloPos;
bool gbInReplay;

// Every reference to all three in the whole image is one of the four stores in
// the two readers that follow. ExtraInfoText's pointer is also const there,
// which InitializeExtraInfoText's store rules out here.
TTextResource* CreatureGenerator_1_Names;
TTextResource* CreatureGenerator_4_Names;
const TTextResource* ExtraInfoText;

bool InitializeCreatureGeneratorNames()
{
    CreatureGenerator_1_Names = ResourceManager::GetText(
        "crgen1.txt");
    if (CreatureGenerator_1_Names == NULL)
        return false;
    int x;
    for (x = 0; x < 80; x++)
        gCreatureGenerator1Names[x] =
            CreatureGenerator_1_Names->GetText(x);

    CreatureGenerator_4_Names = ResourceManager::GetText(
        "crgen4.txt");
    if (CreatureGenerator_4_Names == NULL)
        return false;
    for (x = 0; x < 2; x++)
        gCreatureGenerator4Names[x] =
            CreatureGenerator_4_Names->GetText(x);
    return true;
}

bool InitializeExtraInfoText()
{
    ExtraInfoText = ResourceManager::GetText(
        "xtrainfo.txt");
    if (ExtraInfoText == NULL)
        return false;
    for (int x = 0; x < 28; x++)
        gExtraInfoText[x] = ExtraInfoText->GetText(x);
    return true;
}

// SummonBoat and SkuttleBoat clip against it.
const SLimitData advManager::mapLimits(8, 8, 615, 551);

BlackBoxData* ExtraInfoUnion::get_black_box() const
{
    return gpAdvManager->get_black_box(this);
}

type_creature_bank& ExtraInfoUnion::get_creature_bank() const
{
    return gpGame->creature_banks[creature_bank_info.index];
}

type_university* ExtraInfoUnion::get_university() const
{
    return &gpGame->university_pool[university_info.index];
}

CNetMsg* CAdvMgrNetMsgHandler::HandleNetMsg(CNetMsg* pNetMsg)
{
    if (pNetMsg->m_subType >= RS_MAP_CHANGE_START
        && pNetMsg->m_subType <= RS_MAP_CHANGE_END) {
        gpAdvManager->ProcessMapChangeNew(
            static_cast<CMapChange*>(pNetMsg));
        DestroyMsg(pNetMsg);
        return NULL;
    }

    switch (pNetMsg->m_subType) {
    case RS_GAME_TRANSMIT_INIT: {
        if (m_inPopup) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        CGameTransmitInitMsg* pMsg =
            static_cast<CGameTransmitInitMsg*>(pNetMsg);
        if (gpGame->ReceiveSaveGame(pMsg->m_fileSize, pMsg->m_fullGameCRC,
                                    pMsg->m_from, true, pMsg->m_isDiff)) {
            if (pMsg->m_thisPlayerDead)
                HandleRemoteDeadPlayerExit(pMsg->m_from, true);
            gpAdvManager->LoadRemote(pMsg->m_makeOrig);
        }
        break;
    }
    case RS_CHAT_MSG: {
        CChatMsg* pMsg = static_cast<CChatMsg*>(pNetMsg);
        ReceiveChat(pMsg->m_sMsg, pMsg->m_from);
        break;
    }
    case RS_COMBAT_INIT:
        if (m_inPopup) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        gpAdvManager->DoNetCombat(pNetMsg);
        break;
    case RS_TURN_UPDATE: {
        CTurnUpdateMsg* pMsg = static_cast<CTurnUpdateMsg*>(pNetMsg);
        int playerPos = pMsg->m_gamePos;
        giCurPlayer = playerPos;
        gpCurPlayer = &gpGame->player[playerPos];
        giCurPlayerBit = 1 << playerPos;
        if (!m_inPopup) {
            gpAdvManager->CurrentBottomView = advManager::BVTYPE_NONE;
            gpAdvManager->UpdBottomView(true, true, true);
        }
        if (gpCurPlayer->IsHuman()) {
            chatMan.SystemMsg(
                (*GameText)[GENERAL_TEXT_PLAYER_TURN_ITS_FORMAT],
                gpCurPlayer->cName);
            g_playerTurn = giCurPlayer;
        }
        break;
    }
    case RS_PLAYER_DROPPED: {
        CPlayerDroppedMsg* pMsg = static_cast<CPlayerDroppedMsg*>(pNetMsg);
        if (m_inPopup
            && gpGame->GetGamePosFromDPID(pMsg->m_dpidFrom) == g_playerTurn) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        HandlePlayerDrop(pMsg->m_gamePos);
        break;
    }
    case RS_PLAYER_DROP_UPDATE: {
        if (m_inPopup) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        CPlayerDropUpdateMsg* pMsg =
            static_cast<CPlayerDropUpdateMsg*>(pNetMsg);
        OnPlayerDropUpdateMsg(pMsg->m_dpidDropped);
        break;
    }
    case RS_PLAYER_DEAD: {
        CPlayerDeadMsg* pMsg = static_cast<CPlayerDeadMsg*>(pNetMsg);
        HandlePlayerDead(pMsg->m_deadGuy, true);
        break;
    }
    case RS_PLAYER_WON:
        if (m_inPopup) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        HandlePlayerWon(pNetMsg);
        break;
    case RS_PLAYER_LOST:
        if (m_inPopup) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        HandlePlayerLost(pNetMsg);
        break;
    case RS_SET_VISIBILITY: {
        CSetVisibilityMsg* pMsg = static_cast<CSetVisibilityMsg*>(pNetMsg);
        gpGame->SetVisibility(pMsg->m_point.x, pMsg->m_point.y,
                              pMsg->m_point.z, pMsg->m_playerPos,
                              pMsg->m_range, false);
        gpAdvManager->UpdateRadar(true, true, false, false, false);
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
        break;
    }
    case RS_RESET_VISIBILITY: {
        // Retail bug: the reset message is answered with SetVisibility, so
        // a remote Cover of Darkness uncovers its area for the visitor's
        // team where the sender's own ResetVisibility hid it from every
        // other team.
        CResetVisibilityMsg* pMsg = static_cast<CResetVisibilityMsg*>(pNetMsg);
        gpGame->SetVisibility(pMsg->m_point.x, pMsg->m_point.y,
                              pMsg->m_point.z, pMsg->m_playerPos,
                              pMsg->m_range, false);
        gpAdvManager->UpdateRadar(true, true, false, false, false);
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
        break;
    }
    case RS_COMBAT_TYPE: {
        CCombatTypeMsg* pMsg = static_cast<CCombatTypeMsg*>(pNetMsg);
        gpGame->player[pMsg->m_from].quickCombat = pMsg->m_quick;
        break;
    }
    case RS_TRADE_REQUEST: {
        if (m_inPopup) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        HandleTradeRequestMsg(pNetMsg);
        break;
    }
    case RS_PLAYER_ACTIVE:
        chatMan.SystemMsg(
            (*GameText)[GENERAL_TEXT_ACTIVE_PLAYER_FORMAT],
            gpGame->GetPlayerName(gpGame->GetLocalPlayerGamePos()));
        break;
    case RS_GIFT:
        HandleGiftMsg(pNetMsg);
        break;
    case RS_GIFT_REQUEST:
        HandleGiftRequestMsg(pNetMsg);
        break;
    case RS_SESSION_LOST:
        if (m_inPopup) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        pNetMsg = CNetMsgHandler::HandleNetMsg(pNetMsg);
        break;
    case RS_NORMAL_WIN:
        if (m_inPopup) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        HandleNormalWinMsg(pNetMsg);
        break;
    default:
        pNetMsg = CNetMsgHandler::HandleNetMsg(pNetMsg);
        break;
    }

    if (pNetMsg)
        DestroyMsg(pNetMsg);
    return NULL;
}

void CAdvMgrNetMsgHandler::HandleGiftRequestMsg(CNetMsg* pNetMsg)
{
    CGiftRequestMsg* pMsg = static_cast<CGiftRequestMsg*>(pNetMsg);
    std::string msg;
    if (gpGame->player[pMsg->m_greedyGuy].IsHuman()) {
        msg = format_string(
            (*GameText)[GENERAL_TEXT_AI_SINGLE_RESOURCE_REQUEST_FORMAT],
            gpGame->player[pMsg->m_greedyGuy].cName,
            gResourceNames[pMsg->m_resource]);
    } else {
        msg = format_string(
            (*GameText)[GENERAL_TEXT_AI_SINGLE_RESOURCE_REQUEST_FORMAT],
            gColors[pMsg->m_greedyGuy],
            gResourceNames[pMsg->m_resource]);
    }

    std::vector<type_dialog_resource> list;
    type_dialog_resource resource;
    resource.resource = pMsg->m_resource;
    resource.qualifier = 0;
    list.push_back(resource);
    extended_dialog(msg.c_str(), list, -1, -1, 15000);
    list.clear();
}

// CTownNetMsgHandler overrides this slot and calls the base body.
void CAdvMgrNetMsgHandler::HandleGiftMsg(CNetMsg* pNetMsg)
{
    CGiftMsg* pMsg = static_cast<CGiftMsg*>(pNetMsg);
    std::string msg;
    if (gpGame->player[pMsg->m_niceGuy].IsHuman()) {
        msg = format_string(
            (*GameText)[GENERAL_TEXT_AI_GIFT_RECEIVED_FORMAT],
            gpGame->player[pMsg->m_niceGuy].cName);
    } else {
        msg = format_string(
            (*GameText)[GENERAL_TEXT_AI_GIFT_RECEIVED_FORMAT],
            gColors[pMsg->m_niceGuy]);
    }

    std::vector<type_dialog_resource> list;
    type_dialog_resource resource;
    resource.resource = pMsg->m_resource;
    resource.qualifier = pMsg->m_qty;
    list.push_back(resource);
    extended_dialog(msg.c_str(), list, -1, -1, 15000);
    list.clear();

    playerData* player = gpGame->GetLocalPlayer();
    if (player) {
        player->resources[pMsg->m_resource] += pMsg->m_qty;
        gpAdvManager->advWindow->UpdateResourceDisplay(!IsInPopup(), true);
    }
}

void CAdvMgrNetMsgHandler::HandleTradeRequestMsg(CNetMsg* pNetMsg)
{
    CTradeRequestMsg* pMsg = static_cast<CTradeRequestMsg*>(pNetMsg);
    gpGame->heroPool[pMsg->m_left.id] = pMsg->m_left;
    gpGame->heroPool[pMsg->m_right.id] = pMsg->m_right;
    gpAdvManager->HeroSwap(&gpGame->heroPool[pMsg->m_left.id],
                           &gpGame->heroPool[pMsg->m_right.id]);
}

// The adventure manager's big zero fill; cursorIcons is the one memset.
// radarIcons is nulled twice.
advManager::advManager()
{
    map_origin = type_point(0, 0, 0);
    radarIcons = NULL;
    scrollX = 0;
    scrollY = 0;
    animFrame = 0;
    animCtr = 0;
    flagFrame = 0;
    advCommand = -1;
    cursorVisible = false;
    DebugShowFPS = false;
    DebugViewAll = false;
    bHeroMoving = false;

    for (int i = 0; i < kNumTerrainTypes; i++) {
        groundTileset[i] = NULL;
        cursorSamples[i] = NULL;
    }
    int river;
    for (river = 0; river < static_cast<int>(((kNumRiverTypes - 1) * sizeof(riverTileset[0])) / sizeof((&riverTileset[1])[0])); ++river)
        (&riverTileset[1])[river] = 0;
    int road;
    for (road = 0; road < static_cast<int>(((kNumRoadTypes - 1) * sizeof(roadTileset[0])) / sizeof((&roadTileset[1])[0])); ++road)
        (&roadTileset[1])[road] = 0;
    borderTileset = NULL;
    arrowTileset = NULL;
    gemIcons[0] = NULL;
    gemIcons[1] = NULL;
    gemIcons[2] = NULL;
    gemIcons[3] = NULL;
    starTileset = NULL;
    cloudIcons = NULL;
    memset(cursorIcons, 0, sizeof(cursorIcons));
    for (int boat = 0; boat < 3; boat++) {
        boatIcons[boat] = NULL;
        boatFrothIcons[boat] = NULL;
    }
    int flag;
    for (flag = 0; flag < static_cast<int>(sizeof(flagIcons) / sizeof(flagIcons[0])); ++flag)
        flagIcons[flag] = 0;
    for (int boatType = 0; boatType < 3; boatType++) {
        int owner;
        for (owner = 0; owner < static_cast<int>(sizeof(boatFlagIcons[boatType]) / sizeof(boatFlagIcons[boatType][0])); ++owner)
            boatFlagIcons[boatType][owner] = 0;
    }
    int looped;
    for (looped = 0; looped < static_cast<int>(sizeof(loopedSample) / sizeof(loopedSample[0])); ++looped)
        loopedSample[looped] = 0;
    radarIcons = NULL;
    advWindow = NULL;
    pRouteArray = NULL;
    bCurHeroMobile = false;
    iShowMode = 0;
    bShowIt = 1;
    monAttackObjIndex = -1;
    monAttackSpriteIndex = -1;
    map = gpGame->GetWorldMapData();
    cursorFrameCount = 0;
    cursorTurning = 0;
    pNetMsgHandler = NULL;
}

// Source facts this body keeps. Direct push_back calls or arm-scoped
// resource* locals give each arm its own slot.
//
// The adventure screen setup. The route array and the map window are
// allocated lazily with MemError guards, the cached-graphics list reverses
// each name and picks GetSprite for .def rows ("fed" after _strrev) with the
// push_back duplicated per arm, the tileset batches are separated by
// IncProgressBar ticks (index 19 of the cached list, index 9 of the cursor
// list get mid-batch ticks), the sound slots write touchedSounds = 0 INSIDE
// the four-step loop, and the hotseat (MP_HOTSEAT) turn banner runs between
// the two same-condition ifs.
int advManager::Open(int newPriority)
{
    int i;
    int j;

    CurrentBottomView = BVTYPE_NONE;
    bHeroLogoShowing = 0;
    bShowIt = 0;

    if (pRouteArray == NULL) {
        pRouteArray = new unsigned short[(gpGame->GetNumMapLevels())
                                        * MAP_HEIGHT * MAP_WIDTH];
        memset(pRouteArray, 0,
               (gpGame->GetNumMapLevels()) * MAP_HEIGHT * MAP_WIDTH
                   * sizeof(unsigned short));
        if (pRouteArray == NULL)
            MemError();
    }

    bShowRoute = 0;
    fullySeeded = 0;
    seedingValid = 0;
    animCtrPaused = false;

    if (advWindow == NULL) {
        advWindow = new TAdventureMapWindow();
        if (advWindow == NULL)
            MemError();
    }
    gpWindowManager->AddWindow(advWindow, 0, true);
    if (gpGame->GetNumMapLevels() < 2)
        advWindow->WidgetSetStatus(TAdventureMapWindow::ELEVATION_TOGGLE_ID,
                                     widget::WIDGET_DIMMED);

    CachedGraphics.reserve(38);
    for (unsigned int cacheIndex = 0;
         cacheIndex < sizeof(CachedResourceFilenames) / sizeof(CachedResourceFilenames[0]);
         cacheIndex++) {
        char reversed[16];
        strcpy(reversed, CachedResourceFilenames[cacheIndex]);
        strrev(reversed);
        if (strnicmp(reversed,
                      "fed",
                      3) == 0) {
            cacheGraphic(ResourceManager::GetSprite(CachedResourceFilenames[cacheIndex]));
        } else {
            cacheGraphic(ResourceManager::GetBitmap816(CachedResourceFilenames[cacheIndex]));
        }
        if (cacheIndex == CACHED_GRAPHIC_TICK)
            IncProgressBar(true);
    }
    IncProgressBar(true);

    monAttackSprites =
        ResourceManager::GetSprite("avwattak.def");
    for (i = 0; i < kNumTerrainTypes; i++)
        groundTileset[i] = ResourceManager::GetSprite(TerrainFilenames[i]);
    IncProgressBar(true);
    for (i = 1; i < kNumRiverTypes; i++)
        riverTileset[i] = ResourceManager::GetSprite(RiverFilenames[i]);
    IncProgressBar(true);
    for (i = 1; i < kNumRoadTypes; i++)
        roadTileset[i] = ResourceManager::GetSprite(RoadFilenames[i]);
    IncProgressBar(true);
    borderTileset =
        ResourceManager::GetSprite("edg.def");
    arrowTileset =
        ResourceManager::GetSprite("adag.def");
    gemIcons[0] =
        ResourceManager::GetSprite("agemul.def");
    gemIcons[1] =
        ResourceManager::GetSprite("agemur.def");
    gemIcons[2] =
        ResourceManager::GetSprite("agemll.def");
    gemIcons[3] =
        ResourceManager::GetSprite("agemlr.def");
    starTileset =
        ResourceManager::GetSprite("tshrc.def");
    cloudIcons =
        ResourceManager::GetSprite("tshre.def");
    IncProgressBar(true);
    for (i = 0; i < kNumHeroClasses; i++) {
        cursorIcons[i] = ResourceManager::GetSprite(cursorFilenames[i]);
        if (i == CURSOR_ICON_TICK)
            IncProgressBar(true);
    }
    IncProgressBar(true);
    for (i = 0; i < 3; i++) {
        boatIcons[i] = ResourceManager::GetSprite(boatIconFilenames[i]);
        boatFrothIcons[i] = ResourceManager::GetSprite(boatFrothFilenames[i]);
        for (j = 0; j < kNumPlayers; j++)
            boatFlagIcons[i][j] =
                ResourceManager::GetSprite(boatflagFilenames[i][j]);
    }
    IncProgressBar(true);
    for (i = 0; i < kNumPlayers; i++)
        flagIcons[i] = ResourceManager::GetSprite(flagFilenames[i]);
    radarIcons =
        ResourceManager::GetSprite("radar.def");

    for (i = 0; i < max_environment_sounds; i++)
        loopedSample[i] = NULL;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        soundArray[i].soundId = invalid_sound;
        soundArray[i].priority = 0x7f;
        touchedSounds = 0;
    }
    GetCursorSampleSet(gConfig.walkSpeed[1]);

    if (!gpCurPlayer->IsLocalHuman()) {
        gpGame->TurnOnAIMusic();
        SetNoDialogMenus(0);
    } else {
        SetNoDialogMenus(1);
    }
    glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] =
        GameTime::Get() + ADVENTURE_ANIMATION_INTERVAL;
    bShowIt = gpCurPlayer->IsLocalHuman();
    gpCurPlayer = &gpGame->player[giCurPlayer];
    ShowProgressBar();
    gpWindowManager->FadeScreen(1, 4, true);

    ForceNewHover();
    if (!gpCurPlayer->IsLocalHuman())
        gpGame->ShowComputerScreen();

    if (iMPNetProtocol == MP_HOTSEAT) {
        gbBlackoutPlayer = 1;
        bShowIt = 1;
    }
    CurrentBottomView = BVTYPE_NONE;
    OverrideBottomView(BVTYPE_NONE, -1);
    gpSoundManager->AdjustSoundVolumes();
    gpGame->ResetAllPlayerVisibility();
    SetInitialMapOrigin();
    RedrawAdvScreen(true, false);

    if (gpGame->IsMultiplayer()) {
        gDefaultMenu = LoadMenuA(hInstApp, MAKEINTRESOURCE(0x6e));
        gCombatMenu = LoadMenuA(hInstApp, MAKEINTRESOURCE(0x70));
    } else if (gbCheatMenus != 0) {
        gDefaultMenu = LoadMenuA(hInstApp, MAKEINTRESOURCE(0x6f));
        gCombatMenu = LoadMenuA(hInstApp, MAKEINTRESOURCE(0x71));
    }
    KBChangeMenu(gDefaultMenu);

    if (iMPNetProtocol == MP_HOTSEAT) {
        gbBlackoutPlayer = 1;
        bShowIt = gpCurPlayer->IsLocalHuman();
        char sText[256];
        sprintf(sText, (*GameText)[GENERAL_TEXT_PLAYER_TURN_FORMAT], gpCurPlayer->GetName());
        gpWindowManager->isWaitingForFadeIn = false;
        gpGame->WaitForPlayer(sText, giCurPlayer);
        RedrawAdvScreen(true, false);
        OverrideBottomView(BVTYPE_NEW_TURN, -1);
    }
    if (iMPNetProtocol != MP_HOTSEAT)
        gpWindowManager->FadeScreen(0, 4, false);

    advWindow->UpdateResourceDisplay(true, true);
    status = STATUS_ACTIVE;
    priority = newPriority;
    id = 0x400;
    strcpy(cMgrName,
           "advManager");
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    if (pDPlay) {
        pNetMsgHandler = new CAdvMgrNetMsgHandler();
        pDPlay->SetNetMsgHandler(pNetMsgHandler);
    }
    if (gpCurPlayer->heroes[0] != eHeroNone)
        SetHeroContext(gpCurPlayer->heroes[0], 0, false, true);
    return 0;
}

// The sprite teardown, gated on the town-nesting depth. The river and road
// tilesets start at index 1 (slot 0 is never loaded), the ground tileset
// and the hero sample run share one counted loop, and the four gem icons
// are four statements rather than a loop. Quirk: GetCursorSampleSet loads
// eleven samples (cursorSamples[10] is the flying sample), but this loop
// and DoSystemOptions' reload dispose only the first kNumTerrainTypes; the
// eleventh is never disposed.
void advManager::Close()
{
    int i;
    int j;
    ClearBottomView();
    if (bEnteringTown == 0) {
        gpSoundManager->SwitchAmbientMusic(-1);
        gpSoundManager->StopAllSamples(1);
    } else {
        gpSoundManager->StopAllSamples(0);
    }

    if (gAdvDisposeLevel <= 0) {
        ResourceManager::Dispose(radarIcons);
        radarIcons = NULL;
        ResourceManager::Dispose(cloudIcons);
        cloudIcons = NULL;
        for (i = 0; i < kNumHeroClasses; i++) {
            ResourceManager::Dispose(cursorIcons[i]);
            cursorIcons[i] = NULL;
        }
        for (i = 0; i < CachedGraphics.size(); i++)
            ResourceManager::Dispose(CachedGraphics[i]);
        CachedGraphics.clear();
        ResourceManager::Dispose(monAttackSprites);
        monAttackSprites = NULL;
        for (i = 0; i < 3; i++) {
            ResourceManager::Dispose(boatIcons[i]);
            boatIcons[i] = NULL;
            ResourceManager::Dispose(boatFrothIcons[i]);
            boatFrothIcons[i] = NULL;
            for (j = 0; j < kNumPlayers; j++) {
                ResourceManager::Dispose(boatFlagIcons[i][j]);
                boatFlagIcons[i][j] = NULL;
            }
        }
        for (i = 0; i < kNumPlayers; i++) {
            ResourceManager::Dispose(flagIcons[i]);
            flagIcons[i] = NULL;
        }
    }

    for (i = 0; i < max_environment_sounds; i++) {
        if (loopedSample[i]) {
            loopedSample[i]->dispose();
            loopedSample[i] = NULL;
        }
    }
    for (i = 1; i < kNumRiverTypes; i++) {
        ResourceManager::Dispose(riverTileset[i]);
        riverTileset[i] = NULL;
    }
    for (i = 1; i < kNumRoadTypes; i++) {
        ResourceManager::Dispose(roadTileset[i]);
        roadTileset[i] = NULL;
    }
    ResourceManager::Dispose(borderTileset);
    borderTileset = NULL;
    ResourceManager::Dispose(arrowTileset);
    arrowTileset = NULL;
    ResourceManager::Dispose(gemIcons[0]);
    ResourceManager::Dispose(gemIcons[1]);
    ResourceManager::Dispose(gemIcons[2]);
    ResourceManager::Dispose(gemIcons[3]);
    gemIcons[0] = NULL;
    gemIcons[1] = NULL;
    gemIcons[2] = NULL;
    gemIcons[3] = NULL;
    for (i = 0; i < kNumTerrainTypes; i++) {
        ResourceManager::Dispose(groundTileset[i]);
        groundTileset[i] = NULL;
        cursorSamples[i]->dispose();
        cursorSamples[i] = NULL;
    }

    gpWindowManager->RemoveWindow(advWindow);
    delete advWindow;
    advWindow = NULL;
    if (pRouteArray)
        delete[] pRouteArray;
    pRouteArray = NULL;
    status = 0;
    if (pNetMsgHandler) {
        delete pNetMsgHandler;
        pNetMsgHandler = NULL;
    }
}

// Retail bug: the right edge is m_y + m_width, not m_x + m_width (the
// map widget's origin is (8, 8), so the test still holds).
int advManager::InMapArea(int x, int y)
{
    const widget* map_widget = advWindow->MapWidget;
    return x >= map_widget->x && x < map_widget->y + map_widget->width
        && y >= map_widget->y && y < map_widget->y + map_widget->height;
}

void advManager::GetCursorSampleSet(int walkSpeed)
{
    for (int i = 0; i <= 10; i++) {
        sprintf(gText,
                "horse%02d.wav",
                i);
        cursorSamples[i] = ResourceManager::GetSample(gText);
    }
}

// This is the mouse-relative point, not get_map_center.
type_point advManager::get_mouse_map_point() const
{
    return type_point(map_origin.x + lastHoverX,
                      map_origin.y + lastHoverY,
                      map_origin.z);
}

// TAdventureMapWindow::SetSleepImage takes an int here.
//
// The source-fact audit is clean apart from the two intentionally shadowed
// localPlayer records.
NewmapCell* advManager::DoAdvCommand(type_point& trigger_point)
{
    town* newTown;
    hero* curr;
    int bSaveShowRoute;
    NewmapCell* eventCell = NULL;
    message msg;
    trigger_point.x = -1;
    if (gpCurPlayer->currHero == -1)
        curr = NULL;
    else
        curr = gpGame->GetCurrHero();

    switch (advCommand) {
    case ADV_COMMAND_MOVE_HERO:
        if (!curr)
            break;
        curr->targetX = last_map_hover.x;
        curr->targetY = last_map_hover.y;
        curr->targetZ = last_map_hover.z;
        // fall through

    case ADV_COMMAND_WALK_ROUTE:
        if (!curr)
            break;
        if (curr->targetX == -1 || curr->targetY == -1)
            break;

        {
            sample* sample_to_play =
                cursorSamples[GetCell(curr->get_location())->GroundSet];
            if (curr->IsFlying(false))
                sample_to_play = cursorSamples[10];
            sample_to_play->memSample.memLooping = 0;
            hWalkSample = gpSoundManager->MemorySample(sample_to_play);
        }

        SeedTo(curr->get_target());

        gpSearchArray->BuildPath(
            curr,
            (curr->IsFlying(false) || curr->CanWalkOnWater(false))
                ? curr->currMobility
                : 0xea5f);

        curr->IsSleeping = 0;
        advWindow->SetSleepImage(0);

        if (gpSearchArray->get_path_steps() > 0) {
            bSaveShowRoute = bShowRoute;
            MobilizeCurrHero(1, false, false);
            if (gConfig.ShowRoute || bSaveShowRoute) {
                ShowRoute(1, 0, 1);
            } else if (bShowRoute && advCommand != ADV_COMMAND_WALK_ROUTE) {
                HideRoute(1, 0, 1);
            }

            gpMouseManager->HidePointer();
            gpInputManager->Flush();

            bool bBreak = false;
            int bNoMove;
            int bFoughtBattle;
            int i;
            for (i = gpSearchArray->get_path_steps() - 1; i >= 0; i--) {
                eventCell = MoveHero(gpSearchArray->get_step(i),
                                     i == 0, trigger_point, &bNoMove, false,
                                     &bFoughtBattle, false);
                advWindow->UpdateHeroLocator(-1, true, true);
                if (eventCell)
                    break;
                if (bNoMove || bFoughtBattle || gbHitEvent)
                    break;

                if (!curr->IsFlying(true) && !curr->CanWalkOnWater(true)) {
                    Process1WindowsMessage();
                    msg = gpInputManager->GetEvent();
                    while (msg.id) {
                        if (msg.id == MESSAGE_KEY_DOWN
                            || msg.id == MESSAGE_LEFT_BUTTON_DOWN
                            || msg.id == MESSAGE_RIGHT_BUTTON_DOWN
                            || msg.id == MESSAGE_WIDGET) {
                            bBreak = true;
                            StopCursor(true);
                            break;
                        }
                        Process1WindowsMessage();
                        msg = gpInputManager->GetEvent();
                    }
                    if (bBreak)
                        break;
                }
            }
            Reseed(0, 0);
            if ((i <= 0 && curr->mapX == curr->targetX
                 && curr->mapY == curr->targetY)
                || (bBreak && !gConfig.ShowRoute) || eventCell) {
                HideRoute(0, 1, 1);
            } else if (advCommand == ADV_COMMAND_WALK_ROUTE || gConfig.ShowRoute) {
                ShowRoute(0, 1, 1);
            }

            StopCursor(true);

            if (eventCell) {
                DoEvent(eventCell, trigger_point);
                trigger_point.x = -1;
                eventCell = NULL;
                Reseed(0, 0);
            }

            ForceNewHover();
            gpMouseManager->ShowPointer(true);
            gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);

            CheckDimHero();
        }
        break;

    case ADV_COMMAND_VIEW_OBSCURED_TOWN:
        DemobilizeCurrHero(false, true);
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        newTown = curr->get_obscured_town();
        newTown->View(0);
        eventCell = NULL;
        break;

    case ADV_COMMAND_VIEW_TOWN:
        if (gpCurPlayer->IsLocalHuman())
            DemobilizeCurrHero(false, true);
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        {
            playerData* localPlayer = gpGame->GetLocalPlayer();
            if (localPlayer && localPlayer->currTown != -1) {
                town* currTown = gpGame->GetTown(localPlayer->currTown);
                eventCell = GetCell(currTown->get_location());
                currTown->View(0);
                eventCell = NULL;
            }
        }
        break;

    case ADV_COMMAND_VIEW_HERO: {
        playerData* localPlayer = gpGame->GetLocalPlayer();
        if (localPlayer && localPlayer->currHero != -1) {
            hero* currHero = gpGame->GetHero(localPlayer->currHero);
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            if (gbLowMemory)
                SetEnvironmentOrigin(type_point(-1, -1, 0), 1);
            TrimLoopingSounds(0);
            HeroView(localPlayer->currHero, 0, 0, false);
            if (gbLowMemory)
                SetEnvironmentOrigin(get_map_center(), 1);
            if (gbRemoteOn && pDPlay) {
                CNetMsgHandler* pNetMsgHandler = pDPlay->GetNetMsgHandler();
                if (pNetMsgHandler)
                    pNetMsgHandler->SetInPopup(false);
            }
            RedrawAdvScreen(true, false);
        }
        break;
    }

    case ADV_COMMAND_SELECT_HERO: {
        SetHeroContext(GetCell(get_mouse_map_point())->extraInfo, 0,
                       !gpCurPlayer->IsLocalHuman(), true);
        break;
    }

    case ADV_COMMAND_SELECT_TOWN: {
        SetTownContext(GetCell(get_mouse_map_point())->extraInfo,
                       !gpCurPlayer->IsLocalHuman(), true);
        break;
    }

    case ADV_COMMAND_SHIPYARD: {
        gpMouseManager->ShowPointer(false);
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        DoEventShipyard(GetCell(get_mouse_map_point()), get_mouse_map_point(),
                        gpCurPlayer->IsLocalHuman());
        UpdateRadar(true, true, false, false, false);
        CompleteDraw(false);
        this->UpdateScreen(0, 0);
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
        break;
    }
    }

    advCommand = ADV_COMMAND_NONE;
    lastHoverX = lastHoverY = -1;
    return eventCell;
}

int advManager::Main(message& msg)
{
    if (status == STATUS_SUSPENDED)
        return 0;

    if (gbGameOver) {
        msg.id = MESSAGE_EXECUTIVE;
        msg.codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
        return MESSAGE_DISPATCH_FORWARD;
    }

    if (g_turnDuration.IsExpired()) {
        // Row 202 of the general text, the turn-timer expiry notice.
        NormalDialogTimeOut((*GameText)[GENERAL_TEXT_TURN_TIME_EXPIRED],
                            NORMAL_DIALOG_DEFAULT, 15000, -1, -1,
                            -1, 0, -1, 0, -1, -1, 0);
        g_turnDuration.Clear();
        gpGame->NextPlayer();
        return 0;
    }

    if (pNetMsgHandler)
        pNetMsgHandler->CheckHandleNet(false, NULL);

    if ((!gpCurPlayer->IsHuman()
         || (gbGoSolo && giCurPlayer == giSoloPos))
        && (!gbRemoteOn
            || gpGame->IsLastHuman(gpGame->GetLocalPlayerGamePos())
            || (gbGoSolo && giCurPlayer == giSoloPos))) {
        if (gbGoSolo && giCurPlayer == giSoloPos) {
            gpCurPlayer->isHuman = false;
            gpCurPlayer->isLocal = false;
        }
        gpPhilAI->DoAI(giCurPlayer);
        if (gbGoSolo && giCurPlayer == giSoloPos) {
            gpCurPlayer->isHuman = true;
            gpCurPlayer->isLocal = true;
            if (!gbRemoteOn)
                giCurWatchPlayerBit = 0xff;
        }
        gpGame->NextPlayer();
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (gbForegroundApp)
        CheckScreenScroll();

    if (!gbNoSound && gConfig.musicOn) {
        unsigned long ambientStamp = giForceSwitchMusic;
        if (ambientStamp && GameTime::ElapsedSince(ambientStamp) > 6000) {
            giForceSwitchMusic = 0;
            gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);

            SetEnvironmentOrigin(get_map_center(), 1);
        }
    }

    bool exitFlag;
    int iReturn;
    NewmapCell* eventCell;
    type_point trigger_point;
    iReturn = MESSAGE_DISPATCH_CONSUME;
    exitFlag = false;
    eventCell = NULL;

    if (msg.id != MESSAGE_NONE) {
        switch (msg.id) {
        case MESSAGE_KEY_DOWN:
            iReturn = ProcessKeyPress(msg, exitFlag, trigger_point,
                                     eventCell);
            break;

        case MESSAGE_MOUSE_MOVE:
            iReturn = ProcessHover(msg.mouseX, msg.mouseY);
            break;

        case MESSAGE_WIDGET:
            switch (msg.codeX) {
            case widget::WIDGET_SELECT:
                iReturn = ProcessSelect(msg, trigger_point, eventCell);
                break;

            case widget::WIDGET_DESELECT:
                if (!(msg.qualifier & MESSAGE_MODIFIER_RIGHT))
                    iReturn = ProcessDeSelect(msg, exitFlag, trigger_point,
                                             eventCell);
                break;

            case widget::WIDGET_RIGHT_SELECT:
                if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
                    if (!advWindow->ProcessRightSelect(&msg))
                        iReturn = ProcessSelect(msg, trigger_point,
                                               eventCell);
                }
                break;

            default:
                break;
            }
            break;

        default:
            break;
        }
    } else {
        unsigned long lastFrame =
            glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT];
        if (GameTime::IsPast(lastFrame)) {
            cursorFrameCount = 0;
            CompleteDraw(false);
            UpdateScreen(1, 0);
        }
    }

    if (eventCell)
        DoEvent(eventCell, trigger_point);

    if (gbGameOver || exitFlag) {
        msg.id = MESSAGE_EXECUTIVE;
        msg.codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return iReturn;
}

bool SaveGame(bool bCampaignWinMode);

// The direction initializer precedes the chat-focus guard.
int advManager::ProcessKeyPress(const message& msg, bool& exitFlag, type_point& trigger_point, NewmapCell*& peventCell)
{
    int iMoveDir = -1;
    if (advWindow->chatEdit->focus)
        return 0;

    playerData* player = gpGame->GetLocalPlayer();
    bool waitingPlayer = !gpCurPlayer->IsLocalHuman();
    hero* currHero;
    if (player->currHero != -1)
        currHero = gpGame->GetHero(player->currHero);
    else
        currHero = NULL;

    switch (msg.codeX) {
    case KEYCODE_SPACE: {
        if (!currHero)
            break;
        if (waitingPlayer)
            break;

        if (!bCurHeroMobile) {
            HideRoute(1, 0, 1);
            SetHeroContext(player->currHero, 0, false, true);
        }

        type_point heroPoint = currHero->get_location();

        NewmapCell* standingOn = GetCell(heroPoint);
        if (!standingOn->is_trigger)
            break;
        if (standingOn->type == ANCHOR_POINT)
            break;

        DoEvent(standingOn, currHero->get_location());
        break;
    }

    case KEYCODE_KP_8:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(0, 0);
        } else {
            iMoveDir = 0;
        }
        break;

    case KEYCODE_KP_9:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(1, 0);
        } else {
            iMoveDir = 1;
        }
        break;

    case KEYCODE_KP_6:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(2, 0);
        } else {
            iMoveDir = 2;
        }
        break;

    case KEYCODE_KP_3:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(3, 0);
        } else {
            iMoveDir = 3;
        }
        break;

    case KEYCODE_KP_2:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(4, 0);
        } else {
            iMoveDir = 4;
        }
        break;

    case KEYCODE_KP_1:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(5, 0);
        } else {
            iMoveDir = 5;
        }
        break;

    case KEYCODE_KP_4:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(6, 0);
        } else {
            iMoveDir = 6;
        }
        break;

    case KEYCODE_KP_7:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(7, 0);
        } else {
            iMoveDir = 7;
        }
        break;

    case KEYCODE_D:
        if (waitingPlayer)
            break;
        if (!gpGame->GetCurrHero())
            break;
        ProcessSearch(-1, -1, -1);
        break;

    case KEYCODE_P:
        ViewPuzzle();
        break;

    case KEYCODE_V:
        ViewWorld(0, eMasteryNone);
        break;

    case KEYCODE_N:
        if (gpGame->IsMultiplayer())
            break;
        // Rows 68/69/70 are the new-game, load-game and exit confirms.
        NormalDialog((*GameText)[GENERAL_TEXT_RESTART_GAME_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        exitFlag = true;
        gGameCommand = TMainMenu::NEW_GAME_ID;
        break;

    case KEYCODE_L:
        if (gpGame->IsMultiplayer())
            break;
        NormalDialog((*GameText)[GENERAL_TEXT_LOAD_GAME_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        exitFlag = true;
        gGameCommand = TMainMenu::LOAD_GAME_ID;
        break;

    case KEYCODE_ESCAPE:
        VideoPause();
        NormalDialog((*GameText)[GENERAL_TEXT_QUIT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        VideoResume();
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        exitFlag = true;
        gGameCommand = TMainMenu::MAIN_MENU_ID;
        break;

    case KEYCODE_S:
        SaveGame(false);
        break;

    case KEYCODE_I:
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        gpGame->ShowScenInfo();
        if (gpWindowManager->dialogReturn != TCampaignBrief::RESTART_ID)
            break;
        NormalDialog((*GameText)[GENERAL_TEXT_RESTART_GAME_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        gGameCommand = TMainMenu::RESTART_ID;
        exitFlag = true;
        break;

    case KEYCODE_T: {
        int townId = player->NextTown();
        if (townId == -1)
            break;
        if (!waitingPlayer)
            HideRoute(1, 0, 1);
        SetTownContext(townId, waitingPlayer, true);
        break;
    }

    case KEYCODE_ENTER:
        if (player->currTown != -1) {
            advCommand = ADV_COMMAND_VIEW_TOWN;
            DoAdvCommand(trigger_point);
            break;
        }
        if (player->currHero == -1)
            break;
        if (bCurHeroMobile) {
            advCommand = ADV_COMMAND_VIEW_HERO;
            DoAdvCommand(trigger_point);
            break;
        }
        if (!waitingPlayer)
            HideRoute(1, 0, 1);
        SetHeroContext(player->currHero, 0, waitingPlayer, true);
        break;

    default:
        break;
    }
    if (iMoveDir >= 0 && !waitingPlayer
        && gpGame->GetCurrHeroId() != -1) {
        hero* const walker = gpGame->GetCurrHero();
        if (ValidMove(gpGame->GetCurrHero(), iMoveDir, 0, true)) {
            type_point trigger_point;
            int bNoMove;
            int bFoughtBattle;

            HideRoute(1, 1, 1);

            gpMouseManager->HidePointer();
            walker->targetX = walker->mapX + normalDirTable[iMoveDir].m_x;
            walker->targetY = walker->mapY + normalDirTable[iMoveDir].m_y;
            walker->targetZ = walker->mapZ;

            peventCell = MoveHero(iMoveDir, true, trigger_point, &bNoMove, false,
                                   &bFoughtBattle, false);
            advWindow->UpdateHeroLocator(-1, true, true);
            gpMouseManager->ShowPointer(true);
            gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);

            if (peventCell) {
                StopCursor(true);
                DoEvent(peventCell, trigger_point);
                peventCell = NULL;
            }
            Reseed(0, 0);

            ForceNewHover();
            UpdBottomView(true, true, true);

            CheckDimHero();
        }
    }
    return 1;
}

// The tail runs on EVERY path, including the ones that dispatched: a
// right-click (MESSAGE_MODIFIER_RIGHT in the qualifier) on any id in the
// help band pops the general-text row through kb's NormalDialog. The
// function always returns 1.
int advManager::ProcessSelect(const message& msg, type_point& trigger_point, NewmapCell*& peventCell)
{
    playerData* thisPlayer = gpGame->GetLocalPlayer();
    bool waitingPlayer = !gpCurPlayer->IsLocalHuman();

    switch (msg.codeY) {
    case TAdventureMapWindow::HERO_0_ID:
    case TAdventureMapWindow::HERO_1_ID:
    case TAdventureMapWindow::HERO_2_ID:
    case TAdventureMapWindow::HERO_3_ID:
    case TAdventureMapWindow::HERO_4_ID:
    case TAdventureMapWindow::HERO_LOCATOR_0_ID:
    case TAdventureMapWindow::HERO_LOCATOR_1_ID:
    case TAdventureMapWindow::HERO_LOCATOR_2_ID:
    case TAdventureMapWindow::HERO_LOCATOR_3_ID:
    case TAdventureMapWindow::HERO_LOCATOR_4_ID: {
        int pos = msg.codeY - TAdventureMapWindow::HERO_0_ID;
        if (pos > TAdventureMapWindow::NUM_HERO_BUTTONS - 1)
            pos = msg.codeY - TAdventureMapWindow::HERO_LOCATOR_0_ID;
        int hero_id = thisPlayer->heroes[advWindow->topHero + pos];
        if (pos < thisPlayer->numHeroes) {
            if (hero_id == thisPlayer->currHero) {
                advCommand = ADV_COMMAND_VIEW_HERO;
                DoAdvCommand(trigger_point);
            } else {
                SetHeroContext(hero_id, 0, waitingPlayer, true);
            }
        }
        break;
    }

    case TAdventureMapWindow::TOWN_0_ID:
    case TAdventureMapWindow::TOWN_1_ID:
    case TAdventureMapWindow::TOWN_2_ID:
    case TAdventureMapWindow::TOWN_3_ID:
    case TAdventureMapWindow::TOWN_4_ID: {
        int pos = msg.codeY - TAdventureMapWindow::TOWN_0_ID;
        int town_id = thisPlayer->towns[advWindow->topTown + pos];
        if (!waitingPlayer)
            HideRoute(1, 0, 1);
        if (town_id == thisPlayer->currTown) {
            advCommand = ADV_COMMAND_VIEW_TOWN;
            peventCell = DoAdvCommand(trigger_point);
        } else {
            SetTownContext(town_id, waitingPlayer, true);
        }
        break;
    }

    case TAdventureMapWindow::MAP_ID:
    case TAdventureMapWindow::CHAT_TEXT_ID:
        ProcessMapSelect(msg, trigger_point, peventCell);
        break;

    case TAdventureMapWindow::RADAR_ID:
        ProcessRadarSelect(&msg);
        break;

    default:
        break;
    }

    if ((msg.qualifier & MESSAGE_MODIFIER_RIGHT)
        && msg.codeY >= ADV_HELP_ID_FIRST && msg.codeY <= ADV_HELP_ID_LAST) {
        // Row 110 is the only help string the whole adventure-button band
        // answers with; its enum name describes that role.
        NormalDialog(GameText->GetText(GENERAL_TEXT_STATUS_WINDOW_HELP),
                     NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
    }
    return 1;
}

int advManager::ProcessDeSelect(const message& msg, bool& exitFlag, type_point& trigger_point, NewmapCell*& peventCell)
{
    playerData* player = gpGame->GetLocalPlayer();
    bool waitingPlayer = !gpCurPlayer->IsLocalHuman();

    switch (msg.codeY) {
    case TAdventureMapWindow::QUEST_LOG_ID:
        DoQuestLog(gpGame->GetLocalPlayerGamePos());
        break;

    case TAdventureMapWindow::HERO_UP_ID:
        advWindow->DoHeroKnob(true);
        break;

    case TAdventureMapWindow::HERO_DOWN_ID:
        advWindow->DoHeroKnob(false);
        break;

    case TAdventureMapWindow::TOWN_UP_ID:
        advWindow->DoTownKnob(true);
        break;

    case TAdventureMapWindow::TOWN_DOWN_ID:
        advWindow->DoTownKnob(false);
        break;

    case TAdventureMapWindow::SLEEP_ID: {
        hero* curr_hero = gpGame->GetHero(player->currHero);
        if (curr_hero) {
            curr_hero->IsSleeping = !curr_hero->IsSleeping;
            if (curr_hero->IsSleeping) {
                if (!waitingPlayer)
                    HideRoute(1, 0, 1);
                SetHeroContext(player->NextHero(), 0, waitingPlayer, true);
                curr_hero = gpGame->GetHero(player->currHero);
            }
            advWindow->SetSleepImage(curr_hero->IsSleeping);
            CheckDimNextHeroBut();
        }
        break;
    }

    case TAdventureMapWindow::MOVE_ID:
        advCommand = ADV_COMMAND_WALK_ROUTE;
        peventCell = DoAdvCommand(trigger_point);
        break;

    case TAdventureMapWindow::ADVENTURE_OPTIONS_ID:
        DoAdventureOptions();
        if (gpWindowManager->dialogReturn == TCampaignBrief::RESTART_ID) {
            NormalDialog(GameText->GetText(GENERAL_TEXT_RESTART_GAME_PROMPT),
                         NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                gGameCommand = TMainMenu::RESTART_ID;
                exitFlag = true;
            }
        }
        break;

    case TAdventureMapWindow::SYSTEM_OPTIONS_ID:
        exitFlag = DoSystemOptions();
        break;

    case TAdventureMapWindow::END_TURN_ID:
        if (!gpGame->is_tutorial && gpCurPlayer->HasMobileHero()
            && gConfig.MoveReminder) {
            // Row 56 is the "you still have heroes who can move" confirm;
            // its enum name describes that role.
            NormalDialog(GameText->GetText(GENERAL_TEXT_END_TURN_HEROES_CAN_MOVE_PROMPT),
                         NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT)
                gpGame->NextPlayer();
        } else {
            gpGame->NextPlayer();
        }
        break;

    case TAdventureMapWindow::NEXT_HERO_ID:
        if (!waitingPlayer)
            HideRoute(1, 0, 0);
        SetHeroContext(gpCurPlayer->NextHero(), 0, waitingPlayer, true);
        break;

    case TAdventureMapWindow::KINGDOM_OVERVIEW_ID: {
        if (gbLowMemory) {
            type_point invalidOrigin(-1, -1, 0);
            SetEnvironmentOrigin(invalidOrigin, 1);
        }
        TrimLoopingSounds(0);
        gpGame->Overview();

        int bFadeIn = 1;
        if (giOverviewReturnAction == OVERVIEW_EXIT_TOWN) {
            DemobilizeCurrHero(false, true);
            gpMouseManager->ShowPointer(true);
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            gpGame->GetTown(giOverviewReturnActionExtra)->View(1);
            bFadeIn = 0;
        } else if (gbLowMemory) {
            SetEnvironmentOrigin(get_map_center(), 1);
        }
        RedrawAdvScreen(true, false);
        if (bFadeIn)
            gpWindowManager->FadeScreen(0, 4, false);
        break;
    }

    case TAdventureMapWindow::CAST_SPELL_ID:
        CheckCastSpell();
        break;

    case TAdventureMapWindow::ELEVATION_TOGGLE_ID:
        if (gpGame->GetNumMapLevels() > 1) {
            DemobilizeCurrHero(false, true);
            map_origin.z = 1 - map_origin.z;
            advWindow->SetElevationToggleImage(map_origin.z);
            RedrawAdvScreen(true, false);
        }
        break;

    default:
        break;
    }

    if (msg.codeY >= ADV_HELP_ID_FIRST && msg.codeY <= ADV_HELP_ID_LAST) {
        if (BottomViewOverride == BVTYPE_KINGDOM) {
            OverrideBottomView(BVTYPE_NEW_TURN, -1);
        } else if (BottomViewOverride != BVTYPE_NONE) {
            OverrideBottomView(BVTYPE_NONE, -1);
        } else if (CurrentBottomView == BVTYPE_KINGDOM) {
            OverrideBottomView(BVTYPE_NEW_TURN, -1);
        } else {
            OverrideBottomView(BVTYPE_KINGDOM, -1);
        }
        UpdBottomView(true, true, true);
    }
    return 1;
}

void advManager::ProcessRadarSelect(const message* msg)
{
    if (msg->qualifier & MESSAGE_MODIFIER_RIGHT) {
        NormalDialog(GameText->GetText(GENERAL_TEXT_WORLD_MAP_HELP),
                     NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        return;
    }

    DemobilizeCurrHero(false, true);

    float fRadarDivisor;
    switch (MAP_HEIGHT) {
    case MAP_DIMENSION_SMALL:
        fRadarDivisor = 4.0f;
        break;
    case MAP_DIMENSION_MEDIUM:
        fRadarDivisor = 2.0f;
        break;
    case MAP_DIMENSION_LARGE:
        fRadarDivisor = 1.3333f;
        break;
    default:
        fRadarDivisor = 1.0f;
        break;
    }

    int ry = static_cast<int>(
        (msg->mouseY - advWindow->RadarWidget->y) / fRadarDivisor);
    int rx = static_cast<int>(
        (msg->mouseX - advWindow->RadarWidget->x) / fRadarDivisor);
    map_origin.x = rx - HERO_VIEW_TILE_X;
    map_origin.y = ry - HERO_VIEW_TILE_Y;

    if (map_origin.x < -HERO_VIEW_TILE_X)
        map_origin.x = -HERO_VIEW_TILE_X;
    if (map_origin.y < -HERO_VIEW_TILE_Y)
        map_origin.y = -HERO_VIEW_TILE_Y;
    if (map_origin.x > MAP_WIDTH - 10)
        map_origin.x = MAP_WIDTH - 10;
    if (map_origin.y > MAP_HEIGHT - 9)
        map_origin.y = MAP_HEIGHT - 9;

    UpdateRadar(true, true, false, false, false);
    CompleteDraw(false);
    UpdateScreen(0, 0);

    message rSaveMsg;
    message rMsg;
    do {
        Process1WindowsMessage();
        rMsg = gpInputManager->GetEvent();
        rSaveMsg = rMsg;
        while (rMsg.id != MESSAGE_LEFT_BUTTON_UP) {
            if (!rMsg.id)
                break;
            if (rMsg.id == MESSAGE_MOUSE_MOVE)
                rSaveMsg = rMsg;
            Process1WindowsMessage();
            rMsg = gpInputManager->GetEvent();
        }

        if (rSaveMsg.id == MESSAGE_MOUSE_MOVE) {
            if (rSaveMsg.codeX < advWindow->RadarWidget->x)
                rSaveMsg.codeX = advWindow->RadarWidget->x;
            if (rSaveMsg.codeX >= advWindow->RadarWidget->x
                                    + advWindow->RadarWidget->width)
                rSaveMsg.codeX = advWindow->RadarWidget->x
                                + advWindow->RadarWidget->width - 1;
            if (rSaveMsg.codeY < advWindow->RadarWidget->y)
                rSaveMsg.codeY = advWindow->RadarWidget->y;
            // Quirk: the y clamp ends at m_width (the radar is square).
            if (rSaveMsg.codeY >= advWindow->RadarWidget->y
                                    + advWindow->RadarWidget->height)
                rSaveMsg.codeY = advWindow->RadarWidget->y
                                + advWindow->RadarWidget->width - 1;

            gpMouseManager->Main(rSaveMsg);

            int dragY = static_cast<int>(
                (rSaveMsg.codeY - advWindow->RadarWidget->y) / fRadarDivisor);
            int dragX = static_cast<int>(
                (rSaveMsg.codeX - advWindow->RadarWidget->x) / fRadarDivisor);
            dragX = max(dragX, 0);
            dragX = min(dragX, MAP_WIDTH - 1);
            dragY = max(dragY, 0);
            dragY = min(dragY, MAP_WIDTH - 1);  // MAP_WIDTH: maps are square
            map_origin.x = dragX - HERO_VIEW_TILE_X;
            map_origin.y = dragY - HERO_VIEW_TILE_Y;

            UpdateRadar(true, true, false, false, false);
            CompleteDraw(false);
            UpdateScreen(0, 0);
            rSaveMsg.id = 0;
        }
    } while (rMsg.id != MESSAGE_LEFT_BUTTON_UP);
}

void advManager::ProcessMapSelect(const message& msg, type_point& trigger_point, NewmapCell*& peventCell)
{
    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();
    playerData* player = gpGame->GetLocalPlayer();

    type_point point = last_map_hover;
    if (!point.is_valid())
        return;

    lastHoverX = last_map_hover.x - map_origin.x;
    lastHoverY = last_map_hover.y - map_origin.y;

    bool bVisible;
    if (GetMapExtra(point) & playerBit)
        bVisible = true;
    else
        bVisible = false;

    NewmapCell* currCell = GetCell(point);

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (!bVisible) {
            QuickInfo(lastHoverX, lastHoverY, last_map_hover.z);
            return;
        }

        int temp;
        int tempId;
        if (gpCurPlayer == player
            && lastHoverX == HERO_VIEW_TILE_X
            && lastHoverY == HERO_VIEW_TILE_Y
            && gpGame->GetCurrHeroId() != -1 && bCurHeroMobile) {
            tempId = gpGame->GetCurrHeroId();
            temp = HERO;
        } else {
            temp = currCell->type;
            tempId = currCell->extraInfo;
        }

        switch (temp) {
        case HERO:
            HeroQuickView(tempId, lastHoverX * 32, lastHoverY * 32, true);
            return;
        case GARRISON:
            garrison_quick_view(tempId, lastHoverX * 32, lastHoverY * 32);
            return;
        case TOWN:
            TownQuickView(tempId, lastHoverX * 32, lastHoverY * 32, true);
            return;
        case MONSTER:
            MonsterQuickView(currCell, lastHoverX, lastHoverY);
            return;
        default:
            QuickInfo(lastHoverX, lastHoverY, last_map_hover.z);
            return;
        }
    }

    if (!bVisible)
        return;

    hero* curr = NULL;
    int bIsMobile = 0;
    playerData* thisPlayer = gpGame->GetLocalPlayer();
    if (thisPlayer->currHero != -1) {
        curr = gpGame->GetHero(thisPlayer->currHero);
        bIsMobile = curr->IsMobile();
    }
    if (curr && curr->mapZ == last_map_hover.z) {
        if (curr->mapX == last_map_hover.x && curr->mapY == last_map_hover.y) {
            advCommand = ADV_COMMAND_VIEW_HERO;
            DoAdvCommand(trigger_point);
        } else {
            const pathCell* const pathAt =
                gpSearchArray->get_cell(last_map_hover, false);
            if (gpCurPlayer->IsLocalHuman() && pathAt && pathAt->visited) {
                if (!bIsMobile
                    || (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS)
                    || (gConfig.ShowRoute
                        && (curr->targetX != last_map_hover.x
                            || curr->targetY != last_map_hover.y))) {
                    curr->targetX = last_map_hover.x;
                    curr->targetY = last_map_hover.y;
                    curr->targetZ = last_map_hover.z;
                    ShowRoute(1, 1, 1);
                    return;
                }
            }
            peventCell = DoAdvCommand(trigger_point);
        }
        return;
    }

    int localPlayer = gpGame->GetLocalPlayerGamePos();
    int temp = currCell->type;
    int tempId = currCell->extraInfo;

    if (temp == HERO) {
        if (tempId == gpGame->GetLocalPlayer()->currHero) {
            advCommand = ADV_COMMAND_VIEW_HERO;
            DoAdvCommand(trigger_point);
            return;
        }
        if (localPlayer != gpGame->GetHero(tempId)->playerOwner)
            return;
        bool waiting = !gpCurPlayer->IsLocalHuman();
        SetHeroContext(tempId, 0, waiting, true);
        return;
    }

    if (temp == TOWN) {
        if (tempId == gpGame->GetLocalPlayer()->currTown) {
            advCommand = ADV_COMMAND_VIEW_TOWN;
            peventCell = DoAdvCommand(trigger_point);
            return;
        }
        if (tempId == -1)
            return;
        town* current_town = gpGame->GetTown(tempId);
        bool waiting = !gpCurPlayer->IsLocalHuman();
        if (gpGame->OnSameTeam(giCurWatchPlayer, current_town->playerOwner)
            || DebugViewAll)
            SetTownContext(tempId, waiting, true);
        return;
    }

    if (temp == SHIPYARD)
        peventCell = DoAdvCommand(trigger_point);
}

void advManager::ProcessMapSelect2(const message& msg, type_point& trigger_point,
                                   NewmapCell*& peventCell)
{
    int playerBit = 1 << gpGame->GetLocalPlayerGamePos();
    playerData* player = gpGame->GetLocalPlayer();
    type_point point = last_map_hover;
    if (!point.is_valid())
        return;
    lastHoverX = last_map_hover.x - map_origin.x;
    lastHoverY = last_map_hover.y - map_origin.y;
    bool bVisible = (GetMapExtra(point) & playerBit) != 0;
    NewmapCell* currCell = GetCell(point);
    int localPlayer = gpGame->GetLocalPlayerGamePos();
    int type = currCell->type;
    int tempId = currCell->extraInfo;
    if (type == HERO) {
        if (tempId == gpGame->GetLocalPlayer()->currHero) {
            advCommand = ADV_COMMAND_VIEW_HERO;
            DoAdvCommand(trigger_point);
        } else if (localPlayer == gpGame->GetHero(tempId)->playerOwner) {
            bool waiting = !gpCurPlayer->IsLocalHuman();
            SetHeroContext(tempId, 0, waiting, true);
        }
    }
    if (type == TOWN) {
        if (tempId == gpGame->GetLocalPlayer()->currTown) {
            advCommand = ADV_COMMAND_VIEW_TOWN;
            peventCell = DoAdvCommand(trigger_point);
        } else if (tempId != -1) {
            town* current_town = gpGame->GetTown(tempId);
            bool waiting = !gpCurPlayer->IsLocalHuman();
            if (gpGame->OnSameTeam(giCurWatchPlayer, current_town->playerOwner)
                || DebugViewAll)
                SetTownContext(tempId, waiting, true);
        }
    }
    if (type == SHIPYARD)
        peventCell = DoAdvCommand(trigger_point);
}

void set_town_help(char* buffer, const NewmapCell* cell)
{
    const town* mapTown = gpGame->GetTown(cell->extraInfo);
    const char* townTypeName = townManager::GetTownTypeName(cell->objectIndex);
    const char* townName = mapTown->cName.c_str();
    sprintf(buffer, "%s, %s",
        townName, townTypeName);
}

void set_hero_help(char* buffer, const NewmapCell* cell)
{
    hero* current_hero = gpGame->GetHero(cell->extraInfo);
    sprintf(buffer,
            GameText->GetText(GENERAL_TEXT_HERO_ROLLOVER_FORMAT),
            current_hero->name, current_hero->getClassName());
}

void set_pyramid_help(
    char* buffer, const NewmapCell* cell, const hero* current_hero,
    const char* separator)
{
    strcpy(buffer, gQuickViewText[PYRAMID]);
    if (cell->is_trigger && current_hero) {
        strcat(buffer, separator);
        if (cell->PlayerKnowsCell(current_hero->playerOwner))
            strcat(buffer, GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer, GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

static void set_wagon_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WAGON]);
    if (cell->is_trigger) {
        strcat(buffer, separator);
        if (cell->PlayerKnowsCell(giCurPlayer))
            strcat(buffer, GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer, GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

static void set_tomb_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WARRIOR_TOMB]);
    if (cell->is_trigger) {
        strcat(buffer, separator);
        if (cell->PlayerKnowsCell(giCurPlayer))
            strcat(buffer, GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer, GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

// Both callers' copies look like a ternary: SetRolloverText's arm and
// QuickInfo's each hoist `gpGeneralText->m_texts` OUT of the branch.
static void set_water_wheel_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WATER_WHEEL]);
    if (cell->is_trigger && cell->PlayerKnowsCell(giCurPlayer)) {
        strcat(buffer, separator);
        if (cell->get_wheel_gold() == 0)
            strcat(buffer, GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer, GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

static void set_windmill_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WINDMILL]);
    if (cell->is_trigger && cell->PlayerKnowsCell(giCurPlayer)) {
        strcat(buffer, separator);
        if (cell->get_windmill_amount() == 0)
            strcat(buffer, GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer, GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

type_cell_adjuster::type_cell_adjuster()
{
    obscuring_hero = NULL;
    obscuring_boat = NULL;
    mobile_hero = NULL;
}

// The body consolidates repeated creature slots before choosing either a
// detailed seven-slot list or one approximate size/name pair. The detailed
// form stops at the first empty consolidated slot. Its caller set is the
// creature-bank help group and QuickInfo. The prefix assigns rather than
// appends (result is empty there, so the two are the same).
std::string getArmyHelpText(const armyGroup* source,
                              bool showFullList)
{
    armyGroup consolidatedArmy;
    consolidatedArmy.Initialize();
    int i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (source->armies[i] != eCreatureNone)
            consolidatedArmy.Add(source->armies[i], source->numTroops[i], -1);
    }

    std::string result;
    result = GameText->GetText(GENERAL_TEXT_ARMY_HELP_PREFIX);
    result += " ";
    if (showFullList) {
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            if (consolidatedArmy.armies[i] == eCreatureNone)
                break;
            if (i > 0) {
                result += ", ";
                result += GameText->GetText(
                    GENERAL_TEXT_ARMY_ENTRY_SEPARATOR);
            }
            result += armyGroup::GetArmySizeName(
                consolidatedArmy.numTroops[i], 2);
            result += " ";
            result += GetArmyName(consolidatedArmy.armies[i], 2);
        }
    } else {
        int amount = consolidatedArmy.get_creature_total();
        const char* armyName;
        if (consolidatedArmy.armies[1] == eCreatureNone) {
            armyName = GetArmyName(consolidatedArmy.armies[0], 2);
        } else {
            armyName = GameText->GetText(GENERAL_TEXT_GENERIC_CREATURE_PLURAL);
        }
        result += armyGroup::GetArmySizeName(amount, 2);
        result += " ";
        result += armyName;
    }
    return result;
}

type_cell_adjuster::~type_cell_adjuster()
{
    restore_cell();
}

NewmapCell* type_cell_adjuster::get_trigger_cell(NewmapCell* map_cell, int x, int y)
{
    restore_cell();

    if (x == advManager::HERO_VIEW_TILE_X && y == advManager::HERO_VIEW_TILE_Y
            && gpGame->GetCurrHeroId() != -1) {
        mobile_hero = gpGame->GetCurrHero();
        if (mobile_hero && !mobile_hero->is_on_map()) {
            mobile_hero->obscure_cell();
            return map_cell;
        }
        mobile_hero = NULL;
    }

    NewmapCell* trigger_cell = map_cell->get_trigger_cell();
    if (!trigger_cell || trigger_cell == map_cell)
        return map_cell;

    if (trigger_cell->type != map_cell->type) {
        if (trigger_cell->type == HERO) {
            obscuring_hero = gpGame->GetHero(trigger_cell->extraInfo);
            obscuring_hero->restore_cell();
        } else if (trigger_cell->type == BOAT) {
            obscuring_boat = gpGame->GetBoat(trigger_cell->extraInfo);
            obscuring_boat->restore_cell();
        }
    }
    return trigger_cell;
}

void type_cell_adjuster::restore_cell()
{
    if (obscuring_hero) {
        obscuring_hero->obscure_cell();
        obscuring_hero = NULL;
    }
    if (obscuring_boat) {
        obscuring_boat->obscure_cell();
        obscuring_boat = NULL;
    }
    if (mobile_hero) {
        mobile_hero->restore_cell();
        mobile_hero = NULL;
    }
}

void advManager::DrawRolloverText(char* text)
{
    advWindow->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  TAdventureMapWindow::ROLLOVER_ID,
                                  reinterpret_cast<int>(text));
    advWindow->DrawWindow(false, TAdventureMapWindow::ROLLOVER_ID,
                            TAdventureMapWindow::ROLLOVER_ID);

    widget* rollover = advWindow->RolloverWidget;
    gpWindowManager->UpdateScreen(advWindow->x + rollover->x,
                                  advWindow->y + rollover->y,
                                  rollover->width, rollover->height);
}

static void get_creature_bank_help_text(char* buffer, NewmapCell* cell,
    type_creature_bank_type type, long player_id, const char* separator,
    bool show_full_list);
static void SetShrineHelpText(char* buffer, hero* current_hero, NewmapCell* cell,
    GlobalInfoFlags type, const char* separator_1, const char* separator_2);
static void SetTreeHelpText(char* buffer, hero* current_hero, NewmapCell* cell,
    const char* separator_1, const char* separator_2);
static void set_witch_hut_help_text(char* buffer, hero* current_hero,
    NewmapCell* cell, const char* separator_1, const char* separator_2);

// Source facts this body keeps:
// - The block names `thisHut` for the SEER arm's SeerHutList row, addressed once through that reference.
// - The explicit type_cell_adjuster restore at the foot of the body is a
//   statement, not a scope exit (see that site).
// - The thirteen visit-id shifts read the five-bit id field directly.
// - SIREN/STABLES keep the whole visited-text operation inside the trigger/ hero guard. Guarding only the
//   assignment would read an uninitialized visited on those exits.
// - visited keeps the raw visit mask and the spring/garden fullness is tested in the condition.
// - The helper-call arms (creature banks, hero, pyramid, shrines, town, tree, wagon, tomb, wheel, windmill,
//   witch hut) have no case block: their call and break sit at the switch's own depth. Each sprintf and helper
//   loads its own format or separator literal, so there are no shared format locals.
// - Both objects carry the switch's two tables inside the function. The difference is per-arm size.
//
// WINDMILL and its WAGON/WARRIOR_TOMB/WATER_WHEEL tails, PYRAMID and NOTHING.
void advManager::SetRolloverText(NewmapCell* testCell, int rx, int ry)
{
    if (advWindow->chatEdit->focus)
        return;

    int visited;
    playerData* player;
    int iThisPlayer;
    hero* currHero = NULL;
    char tempText[500];
    int playerbit;
    int infolevel;

    iThisPlayer = gpGame->GetLocalPlayerGamePos();
    player = gpGame->GetLocalPlayer();
    playerbit = 1 << iThisPlayer;
    if (player->currHero != -1) {
        currHero = gpGame->GetHero(player->currHero);
    } else {
        currHero = NULL;
    }

    type_cell_adjuster adjuster;
    testCell = adjuster.get_trigger_cell(testCell, rx, ry);

    switch (testCell->type) {
    case NOTHING:
    case ANCHOR_POINT:
    case EVENT:
    case HOLY_GRAIL: {
        TAdventureObjectType special = testCell->get_special_terrain();
        if (special == NOTHING) {
            strcpy(gText, "");
        } else {
            strcpy(gText, gQuickViewText[special]);
        }
        break;
    }
    case ARENA: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (currHero) {
                visited = (currHero->ArenaFlags & (1UL << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case BORDER_GATE:
    case BORDER_GUARD: {
        sprintf(gText, "%s %s",
            gBorderGuardColors[testCell->objectIndex],
            gQuickViewText[testCell->type]);
        break;
    }
    case BORDER_TENT: {
        sprintf(gText, "%s %s",
            gBorderGuardColors[testCell->objectIndex],
            gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            visited = (gpGame->GuardFlags[testCell->objectIndex] & playerbit);
            if (visited) {
                sprintf(tempText, " %s",
                        GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
            } else {
                sprintf(tempText, " %s",
                        GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
            }
            strcat(gText, tempText);
        }
        break;
    }
    case BUOY: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(BuoyInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[BuoyInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_BUOY);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case CLOVER_FIELD: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(CloverFieldInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[CloverFieldInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_CLOVER_FIELD);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case CREATURE_BANK:
        get_creature_bank_help_text(gText, testCell,
            type_creature_bank_type(testCell->objectIndex), giCurWatchPlayer, " ", false);
        break;
    case CREATURE_GENERATOR_1: {
        generator& this_generator = gpGame->generatorPool[testCell->extraInfo];
        int owner = this_generator.get_owner();
        int generatorType = this_generator.genType;
        if (owner != -1) {
            sprintf(gText, "%s - %s",
                gCreatureGenerator1Names[generatorType],
                gOwnedByColor[owner]);
        } else {
            strcpy(gText, gCreatureGenerator1Names[generatorType]);
        }
        break;
    }
    case CREATURE_GENERATOR_4: {
        generator& this_generator = gpGame->generatorPool[testCell->extraInfo];
        int owner = this_generator.get_owner();
        int generatorType = this_generator.genType;
        if (owner != -1) {
            sprintf(gText, "%s - %s",
                gCreatureGenerator4Names[generatorType],
                gOwnedByColor[owner]);
        } else {
            strcpy(gText, gCreatureGenerator4Names[generatorType]);
        }
        break;
    }
    case DEAD_GUY: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (currHero) {
                visited = (player->DeadGuyFlags & (1UL << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case DEFENSE_TOWER: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(DefenseTowerInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[DefenseTowerInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->DefenseTowerFlags
                    & (1UL << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case DERELICT_SHIP:
        get_creature_bank_help_text(gText, testCell, const_derelict_bank,
            giCurWatchPlayer, " ", false);
        break;
    case SEPULCHER:
        get_creature_bank_help_text(gText, testCell, const_sepulcher_bank,
            giCurWatchPlayer, " ", false);
        break;
    case SHIPWRECK:
        get_creature_bank_help_text(gText, testCell, const_shipwreck_bank,
            giCurWatchPlayer, " ", false);
        break;
    case DRAGON_CITY:
        get_creature_bank_help_text(gText, testCell, const_dragon_bank,
            giCurWatchPlayer, " ", false);
        break;
    case QUEST_GUARD: {
        TQuestGuard& thisGuard =
            map->m_questGuardList[testCell->extraInfo];
        strcpy(gText,
               thisGuard.getRolloverText(giCurWatchPlayer).c_str());
        break;
    }
    case FAERIE_RING: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(FaerieRingInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[FaerieRingInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_FAERIE_RING);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case FOUNTAIN_OF_FORTUNE: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(FountainOfFortuneInfo, iThisPlayer);
            if (testCell->PlayerKnowsCell(giCurWatchPlayer)) {
                sprintf(tempText, " %s",
                        gExtraInfoText[FountainOfFortuneInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1)
                    + (currHero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1)
                    + (currHero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2)
                    + (currHero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case FOUNTAIN_OF_YOUTH: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(FountainOfYouthInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[FountainOfYouthInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case GARDEN_OF_REVELATION: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(GardenOfRevelationInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[GardenOfRevelationInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->GardenOfRevelationFlags
                    & (1UL << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case HILL_FORT: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(HillFortInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[HillFortInfo]);
                strcat(gText, tempText);
            }
        }
        break;
    }
    case HERO:
        set_hero_help(gText, testCell);
        break;
    case IDOL_OF_FORTUNE: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(IdolOfFortuneInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[IdolOfFortuneInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_IDOL_MORALE)
                    + (currHero->flags & hero::HERO_FLAG_IDOL_LUCK);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case LEAN_TO: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (currHero) {
                visited = (player->LeanToFlags & (1UL << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case LIBRARY: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(LibraryInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[LibraryInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->LibraryFlags & (1UL << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case LIGHTHOUSE: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (gpGame->GetMine(testCell->extraInfo)->playerOwner != -1) {
                sprintf(tempText, " - %s",
                    gOwnedByColor[
                        gpGame->GetMine(testCell->extraInfo)->playerOwner]);
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MAGIC_SCHOOL: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(MagicSchoolInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[MagicSchoolInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->MagicSchoolFlags
                    & (1UL << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MAGIC_SPRING: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(MagicSpringInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[MagicSpringInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = player->MagicSpringFlags
                    & (1UL << testCell->item_id.id);
                if (visited && !testCell->MagicSpringIsFull()) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MAGIC_WELL: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(MagicWellInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[MagicWellInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_MAGIC_WELL);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MERC_CAMP: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(MercCampInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[MercCampInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->MercCampFlags & (1UL << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MERMAID: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(MermaidInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[MermaidInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_MERMAID);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MINE: {
        getMineHelpText(gText, testCell, iThisPlayer, " ", false);
        break;
    }
    case MONSTER: {
        if (testCell->is_trigger) {
            const char* creatureName = GetArmyName(testCell->objectIndex, 2);
            // Use the named view.
            sprintf(gText, "%s %s",
                armyGroup::GetArmySizeName(testCell->monster_info.qty, 1),
                creatureName);
        }
        break;
    }
    case MYSTICAL_GARDEN: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            visited = player->MysticalGardenFlags
                & (1UL << testCell->item_id.id);
            if (visited && !testCell->GardenIsFull()) {
                sprintf(tempText, " %s",
                        GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
            } else {
                sprintf(tempText, " %s",
                        GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
            }
            strcat(gText, tempText);
        }
        break;
    }
    case OASIS: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(OasisInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[OasisInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_OASIS);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case OBELISK: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            visited = (gpGame->obeliskPool[testCell->extraInfo] & playerbit);
            if (visited) {
                sprintf(tempText, " %s",
                        GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
            } else {
                sprintf(tempText, " %s",
                        GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
            }
            strcat(gText, tempText);
        }
        break;
    }
    case POWER_SCHOOL: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(PowerSchoolInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[PowerSchoolInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->PowerSchoolFlags
                    & (1UL << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case PYRAMID:
        set_pyramid_help(gText, testCell, currHero, " ");
        break;
    case RALLY_FLAG: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(RallyFlagInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[RallyFlagInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_RALLY_FLAG);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case RESOURCE: {
        strcpy(gText, gResourceNames[testCell->objectIndex]);
        break;
    }
    case SEER: {
        const TSeerHut& thisHut = map->SeerHutList[testCell->extraInfo];
        strcpy(gText, thisHut.getRolloverText(iThisPlayer).c_str());
        break;
    }
    case SHRINE1:
        SetShrineHelpText(gText, currHero, testCell, Shrine1Info,
                          " ", " ");
        break;
    case SHRINE2:
        SetShrineHelpText(gText, currHero, testCell, Shrine2Info,
                          " ", " ");
        break;
    case SHRINE3:
        SetShrineHelpText(gText, currHero, testCell, Shrine3Info,
                          " ", " ");
        break;
    case SIREN: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_SIRENS);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case STABLES: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_STABLES);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case TEMPLE: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(TempleInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[TempleInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_TEMPLE_SUNDAY)
                    + (currHero->flags & hero::HERO_FLAG_VISITED_TEMPLE);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case TOWN:
        set_town_help(gText, testCell);
        break;
    case TRAINING_GROUNDS: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(TrainingGroundsInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[TrainingGroundsInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->TrainingGroundFlags
                    & (1UL << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case TREE_OF_KNOWLEDGE:
        SetTreeHelpText(gText, currHero, testCell, " ", " ");
        break;
    case UNIVERSITY: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(UniversityInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[UniversityInfo]);
                strcat(gText, tempText);
            }
        }
        break;
    }
    case WAGON:
        set_wagon_help_text(gText, testCell, " ");
        break;
    case WAR_SCHOOL: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(WarSchoolInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[WarSchoolInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->WarSchoolFlags & (1UL << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case WARRIOR_TOMB:
        set_tomb_help_text(gText, testCell, " ");
        break;
    case WATER_WHEEL:
        set_water_wheel_help_text(gText, testCell, " ");
        break;
    case WATERING_HOLE: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(WateringHoleInfo, iThisPlayer);
            if (infolevel) {
                sprintf(tempText, " %s",
                        gExtraInfoText[WateringHoleInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_WATERING_HOLE);
                if (visited) {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, " %s",
                            GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case WINDMILL:
        set_windmill_help_text(gText, testCell, " ");
        break;
    case WITCH_HUT:
        set_witch_hut_help_text(gText, currHero, testCell,
                                " ", " ");
        break;
    default: {
        if (testCell->type >= NOTHING && testCell->type < ADVENTURE_OBJECT_TRAIT_COUNT) {
            strcpy(gText, gQuickViewText[testCell->type]);
        } else {
            strcpy(gText, "");
        }
        break;
    }
    }

    adjuster.restore_cell();

    DrawRolloverText(gText);
}

// The help-text group: five bodies filed after SetRolloverText, all
// called from both SetRolloverText and QuickInfo.

static void get_creature_bank_help_text(char* buffer, NewmapCell* cell, type_creature_bank_type type, long player_id, const char* separator, bool show_full_list)
{
    strcpy(buffer, const_creature_bank_traits[type].m_name.c_str());
    strcat(buffer, separator);

    if (!cell->PlayerKnowsCell(player_id)) {
        strcat(buffer, GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    } else {
        unsigned long testFlag = cell->extraInfo;
        if ((testFlag & 0x02000000)
            || !cell->get_creature_bank().guards.HasCreatures()) {
            strcat(buffer, GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        } else if (show_full_list) {
            strcat(buffer,
                getArmyHelpText(&cell->get_creature_bank().guards, true).c_str());
        } else {
            strcat(buffer, "(");
            strcat(buffer,
                getArmyHelpText(&cell->get_creature_bank().guards, false).c_str());
            strcat(buffer, ")");
        }
    }
}

void getMineHelpText(char* buffer, NewmapCell* cell, long playerId,
                       const char* separator, bool showFullList)
{
    mine* currentMine = gpGame->GetMine(cell->extraInfo);
    int owner = currentMine->playerOwner;
    int mineType = currentMine->type;
    if (currentMine->is_abandoned)
        strcpy(buffer, gMineDescriptions[7]);
    else
        strcpy(buffer, gMineDescriptions[mineType]);

    if (owner != -1) {
        strcat(buffer, separator);
        strcat(buffer, gOwnedByColor[owner]);
    }

    if (gpGame->OnSameTeam(owner, playerId)) {
        strcat(buffer, separator);
        strcat(buffer, "(");
        strcat(buffer, gResourceNames[mineType]);
        strcat(buffer, ")");
    }

    armyGroup* guards = &currentMine->m_guards;
    if (guards->HasCreatures()) {
        strcat(buffer, separator);
        strcat(buffer,
               getArmyHelpText(guards, showFullList).c_str());
    }
}

static void SetShrineHelpText(char* buffer, hero* current_hero, NewmapCell* cell, GlobalInfoFlags type, const char* separator_1, const char* separator_2)
{
    gpGame->GetLocalPlayerGamePos();
    strcpy(buffer, gQuickViewText[cell->type]);
    if (!cell->is_trigger)
        return;

    bool knows_shrine_type =
        gpGame->GetInfoFlag(type, giCurPlayer);
    if (cell->PlayerKnowsCell(giCurPlayer)) {
        SpellID spell = cell->GetShrineSpell();
        strcat(buffer, separator_1);
        char tempText[500];
        sprintf(tempText, GameText->GetText(GENERAL_TEXT_SHRINE_SPELL_FORMAT),
                akSpellTraits[spell].m_name);
        strcat(buffer, tempText);
        if (current_hero && current_hero->SpellIsAvailable(spell)) {
            strcat(buffer, separator_2);
            strcat(buffer,
                   GameText->GetText(GENERAL_TEXT_KNOWN_SHRINE_SPELL));
        }
    } else if (knows_shrine_type) {
        strcat(buffer, separator_1);
        strcat(buffer, gExtraInfoText[type]);
    }
}

static void SetTreeHelpText(char* buffer, hero* current_hero, NewmapCell* cell, const char* separator_1, const char* separator_2)
{
    strcpy(buffer, gQuickViewText[TREE_OF_KNOWLEDGE]);
    if (!cell->is_trigger)
        return;

    unsigned char visited =
        gpGame->GetInfoFlag(TreeOfKnowledgeInfo, giCurPlayer);
    int infolevel = visited;
    if (cell->PlayerKnowsCell(giCurPlayer)) {
        strcat(buffer, separator_1);
        int price = cell->GetTreePrice();
        strcat(buffer, const_wise_tree_price_text[price]);
    } else if (infolevel) {
        strcat(buffer, separator_1);
        strcat(buffer, gExtraInfoText[TreeOfKnowledgeInfo]);
    }

    if (current_hero) {
        bool heroVisited =
            (current_hero->TreeOfKnowledgeFlags
             & (1UL << (static_cast<unsigned char>(cell->extraInfo)
                        & 0x1f))) != 0;
        strcat(buffer, separator_2);
        if (heroVisited)
            strcat(buffer,
                   GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer,
                   GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

static void set_witch_hut_help_text(char* buffer, hero* current_hero, NewmapCell* cell, const char* separator_1, const char* separator_2)
{
    strcpy(buffer, gQuickViewText[WITCH_HUT]);
    if (!cell->is_trigger)
        return;

    if ((cell->extraInfo & WitchHutNoSkillMask) == WitchHutNoSkillMask)
        return;

    if (cell->PlayerKnowsCell(giCurPlayer)) {
        int skill = cell->get_witch_skill();
        strcat(buffer, separator_1);
        char tempText[50];
        sprintf(tempText,
                GameText->GetText(GENERAL_TEXT_WITCH_SKILL_FORMAT),
                akSSkillTraits[skill].m_name);
        strcat(buffer, tempText);
        if (current_hero
            && current_hero->get_secondary_skill(TSecondarySkill(skill))) {
            strcat(buffer, separator_2);
            strcat(buffer, GameText->GetText(
                GENERAL_TEXT_HERO_KNOWS_WITCH_SKILL));
        }
    } else if (gpGame->GetInfoFlag(WitchHutInfo, giCurPlayer)) {
        strcat(buffer, separator_1);
        strcat(buffer, gExtraInfoText[WitchHutInfo]);
    }
}

// An outside-range frame resets the pointer.
int advManager::ProcessWaitingHover(int mouseX, int mouseY)
{
    if (InMapArea(mouseX, mouseY)) {
        int rx = mouseX / 32;
        int ry = mouseY / 32;
        advCommand = ADV_COMMAND_NONE;
        lastHoverX = rx;
        lastHoverY = ry;
        last_map_hover.x = map_origin.x + rx;
        last_map_hover.y = map_origin.y + ry;
        last_map_hover.z = map_origin.z;

        int thisPlayerBit = 1 << gpGame->GetLocalPlayerGamePos();
        playerData* thisPlayer = gpGame->GetLocalPlayer();
        if (last_map_hover.is_valid()
            && (GetMapExtra(last_map_hover) & thisPlayerBit)
            && (thisPlayer->currHero == -1
                || gpGame->GetHero(thisPlayer->currHero)->mapZ
                    == map_origin.z)) {
            NewmapCell* currCell = GetCell(get_mouse_map_point());

            // rx/ry, NOT mouseX/mouseY: the /32 cell coordinates, exactly as
            // ProcessHover does.
            SetRolloverText(currCell, rx, ry);
            switch (currCell->type) {
            case TOWN: {
                class town* town = gpGame->GetTown(currCell->extraInfo);
                if (gpGame->IsLocalHuman(town->playerOwner)) {
                    advCommand = thisPlayer->currTown == -1
                        ? ADV_COMMAND_SELECT_TOWN
                        : ADV_COMMAND_VIEW_TOWN;
                    gpMouseManager->SetPointer(
                        ADV_TOWN_INFO_POINTER, mouseManager::ADVENTURE_SET);
                    return 1;
                }
                break;
            }
            case HERO: {
                class hero* hero = gpGame->GetHero(currCell->extraInfo);
                if (gpGame->IsLocalHuman(hero->playerOwner)
                    && hero->playerOwner == giCurPlayer) {
                    gpMouseManager->SetPointer(
                        ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
                    advCommand = thisPlayer->currHero == -1
                        ? ADV_COMMAND_SELECT_HERO
                        : ADV_COMMAND_VIEW_HERO;
                    return 1;
                }
                break;
            }
            }
        } else {
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            return 1;
        }

        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        return 1;
    }

    if (gpMouseManager->GetFrame() < HOVER_SCROLL_POINTER_FIRST
        || gpMouseManager->GetFrame() > HOVER_SCROLL_POINTER_LAST
        || !MouseInScrollZone())
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    advWindow->ProcessHover(mouseX, mouseY);
    return 1;
}

type_adventure_cursor advManager::get_garrison_cursor(NewmapCell* currCell)
{
    if (currCell->is_trigger) {
        garrison& mapGarrison = *gpGame->GetGarrison(currCell->extraInfo);
        if (!gpGame->OnSameTeam(mapGarrison.playerOwner, giCurPlayer)
            && mapGarrison.garrisonArmy.HasCreatures())
            return ADV_SWORD_POINTER;
    }
    return get_normal_cursor(currCell);
}

type_adventure_cursor advManager::get_normal_cursor(NewmapCell* currCell)
{
    if ((GetMapExtra(last_map_hover) & MAP_EXTRA_MONSTER)
        && (!currCell->is_trigger
            || !akAdvObjectTypeTraits[currCell->type].m_blocksLanding))
        return ADV_SWORD_POINTER;

    if (cursorType == BOAT) {
        if (currCell->is_trigger && currCell->GroundSet == eTerrainWater)
            return ADV_BOAT_EVENT_POINTER;
        return ADV_BOAT_POINTER;
    }

    if (currCell->is_trigger) {
        if (currCell->GroundSet != eTerrainWater)
            return ADV_EVENT_POINTER;
        if (currCell->type == SHIPWRECK && currCell->is_trigger)
            return ADV_EVENT_POINTER;
    }
    return ADV_WALK_POINTER;
}

// Visibility uses the acting-player mask, not the separately owned viewing-player
// mask. GetCell(last_map_hover) owns the parameter copy and second validity check.
//
// The no-hero/current-hero split is if/else. Cursor exits remain at their source
// sites. The same-hover path returns without calling the window's ProcessHover.
// The off-map tail uses OR between both frame bounds and !MouseInScrollZone.
//
// The path block keeps turns, iMouseOffset and the cursor enum ahead of its
// visited guard. Turn scaling follows advCommand=1; the unvisited branch sets the
// arrow explicitly. The two SHIPYARD arms own distinct ExtraInfoUnion cellExtra
// locals, with the signed owner read after get_trigger_cell/get_map_extraInfo. The
// path cell is const in the locals.
int advManager::ProcessHover(int mouseX, int mouseY)
{
    if (!gpCurPlayer->IsLocalHuman())
        return ProcessWaitingHover(mouseX, mouseY);

    if (InMapArea(mouseX, mouseY)) {
        int rx = mouseX / 32;
        int ry = mouseY / 32;
        if (lastHoverX != rx || lastHoverY != ry) {
            advCommand = ADV_COMMAND_NONE;
            lastHoverX = rx;
            lastHoverY = ry;
            last_map_hover.x = map_origin.x + rx;
            last_map_hover.y = map_origin.y + ry;
            last_map_hover.z = map_origin.z;

            if (!last_map_hover.is_valid()
                || !(GetMapExtra(last_map_hover) & giCurPlayerBit)) {
                gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                return 1;
            }

            NewmapCell* currCell = GetCell(last_map_hover);
            SetRolloverText(currCell, rx, ry);

            if (gpCurPlayer->currHero != -1
                && gpGame->GetHero(gpCurPlayer->currHero)->mapZ
                   != last_map_hover.z) {
                gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                return 1;
            }

            town* cTown;
            if (gpCurPlayer->currHero == -1) {
                if (currCell->type == TOWN) {
                    cTown = gpGame->GetTown(
                        currCell->get_trigger_cell()->get_map_extraInfo());
                    if (gpGame->OnSameTeam(cTown->playerOwner, giCurPlayer)
                        || DebugViewAll) {
                        gpMouseManager->SetPointer(ADV_TOWN_INFO_POINTER,
                                                   mouseManager::ADVENTURE_SET);
                        advCommand = ADV_COMMAND_VIEW_TOWN;
                        return 1;
                    }
                }

                if (currCell->type == HERO
                    && gpGame->GetHero(currCell->extraInfo)->playerOwner == giCurPlayer) {
                    gpMouseManager->SetPointer(ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
                    advCommand = ADV_COMMAND_VIEW_HERO;
                    return 1;
                }

                if (currCell->type == SHIPYARD) {
                    ExtraInfoUnion cellExtra;
                    cellExtra.extraInfo =
                        currCell->get_trigger_cell()->get_map_extraInfo();
                    if (gpGame->OnSameTeam(cellExtra.shipyard_info.owner,
                                           giCurPlayer)) {
                        gpMouseManager->SetPointer(ADV_BOAT_POINTER, mouseManager::ADVENTURE_SET);
                        advCommand = ADV_COMMAND_SHIPYARD;
                        return 1;
                    }
                }

                gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                return 1;
            } else {
                hero* currHero = gpGame->GetCurrHero();
                if (currHero->get_location() == last_map_hover) {
                    gpMouseManager->SetPointer(ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
                    advCommand = ADV_COMMAND_VIEW_HERO;
                    return 1;
                }

                if (currCell->IsBlocked) {
                    if (currCell->type == TOWN) {
                        cTown = gpGame->GetTown(
                            currCell->get_trigger_cell()->get_map_extraInfo());
                        if (gpGame->OnSameTeam(cTown->playerOwner, giCurPlayer)
                            || DebugViewAll) {
                            gpMouseManager->SetPointer(ADV_TOWN_INFO_POINTER,
                                                       mouseManager::ADVENTURE_SET);
                            advCommand = ADV_COMMAND_SELECT_TOWN;
                            return 1;
                        }
                    } else if (currCell->type == SHIPYARD) {
                        ExtraInfoUnion cellExtra;
                        cellExtra.extraInfo =
                            currCell->get_trigger_cell()->get_map_extraInfo();
                        if (gpGame->OnSameTeam(cellExtra.shipyard_info.owner,
                                               giCurPlayer)) {
                            gpMouseManager->SetPointer(ADV_BOAT_POINTER, mouseManager::ADVENTURE_SET);
                            advCommand = ADV_COMMAND_SHIPYARD;
                            return 1;
                        }
                    }

                    gpSearchArray->clear_path();
                    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                    return 1;
                }

                if (!(currHero->flags & hero::HERO_FLAG_IN_BOAT)
                    && currCell->GroundSet == eTerrainWater
                    && (currCell->type != HERO || !currCell->is_trigger)
                    && (currCell->type != BOAT || !currCell->is_trigger)
                    && (currCell->type != SHIPWRECK || !currCell->is_trigger)) {
                    gpSearchArray->clear_path();
                    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                    return 1;
                }

                if ((currHero->flags & hero::HERO_FLAG_IN_BOAT)
                    && currCell->GroundSet != eTerrainWater
                    && currCell->type != ANCHOR_POINT) {
                    gpSearchArray->clear_path();
                    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                    return 1;
                }

                SeedTo(last_map_hover);
                // Apply turn offsets only when selecting the frame.
                const pathCell* path_cell = gpSearchArray->get_cell(last_map_hover, false);
                int iTurns;
                int iMouseOffset = 0;
                type_adventure_cursor new_cursor;
                if (path_cell->visited) {
                    if (path_cell->cost <= currHero->currMobility) {
                        iTurns = 0;
                    } else {
                        iTurns = (path_cell->cost - currHero->currMobility - 1)
                                 / currHero->maxMobility + 1;
                        if (iTurns > 3)
                            iTurns = 3;
                    }

                    advCommand = ADV_COMMAND_MOVE_HERO;
                    iMouseOffset = iTurns * 6;
                    switch (currCell->type) {
                    case BOAT:
                        if (cursorType != BOAT) {
                            new_cursor = ADV_BOAT_POINTER;
                            advCommand = ADV_COMMAND_MOVE_HERO;
                        } else {
                            new_cursor = ADV_ARROW_POINTER;
                            advCommand = ADV_COMMAND_NONE;
                        }
                        break;
                    case ANCHOR_POINT:
                        if (cursorType == BOAT)
                            new_cursor = ADV_ANCHOR_POINTER;
                        else
                            new_cursor = get_normal_cursor(currCell);
                        break;
                    case MONSTER:
                        new_cursor = ADV_SWORD_POINTER;
                        break;
                    case HERO: {
                        hero* mapHero = gpGame->GetHero(currCell->extraInfo);
                        if (!gpGame->OnSameTeam(mapHero->playerOwner, giCurPlayer)) {
                            new_cursor = ADV_SWORD_POINTER;
                        } else {
                            new_cursor = ADV_EXCHANGE_POINTER;
                            advCommand = ADV_COMMAND_MOVE_HERO;
                        }
                        break;
                    }
                    case GARRISON:
                        new_cursor = get_garrison_cursor(currCell);
                        break;
                    case TOWN: {
                        cTown = gpGame->GetTown(currCell->extraInfo);
                        if (currCell->is_trigger
                            && !gpGame->OnSameTeam(cTown->playerOwner, giCurPlayer)
                            && cTown->HasGarrison())
                            new_cursor = ADV_SWORD_POINTER;
                        else
                            new_cursor = get_normal_cursor(currCell);
                        break;
                    }
                    default:
                        new_cursor = get_normal_cursor(currCell);
                        break;
                    }
                } else {
                    new_cursor = ADV_ARROW_POINTER;
                }

                if (cursorType == BOAT
                    && new_cursor == ADV_BOAT_EVENT_POINTER)
                    iMouseOffset = iTurns;
                gpMouseManager->SetPointer(iMouseOffset + new_cursor,
                                           mouseManager::ADVENTURE_SET);
                return 1;
            }
        }
    } else {
        if (gpMouseManager->GetFrame() < HOVER_SCROLL_POINTER_FIRST
            || gpMouseManager->GetFrame() > HOVER_SCROLL_POINTER_LAST
            || !MouseInScrollZone())
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        advWindow->ProcessHover(mouseX, mouseY);
    }
    return 1;
}

void advManager::Reseed(int targetX, int targetY)
{
    seedingValid = 0;
}

// The complete dig command: movement/backpack gates, map-cell eligibility,
// Grail award, sound/dialog split, every player's puzzle refresh and the
// post-action route/button cleanup.
int advManager::ProcessSearch(int x, int y, int z)
{
    hero* curr;
    SAMPLE2 sample2;
    int i;
    NewmapCell* tempCell;

    curr = gpGame->GetCurrHero();

    if (curr->currMobility != curr->maxMobility) {
        if (!gpCurPlayer->IsHuman()) {
            type_point invalidPoint(-1, -1, -1);
            gpCurPlayer->puzzle_guess = invalidPoint;
            return 1;
        }
        NormalDialog((*GameText)[GENERAL_TEXT_SEARCH_NEEDS_FULL_MOVE],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (curr->get_number_in_backpack(true)
            == HERO_BACKPACK_CAPACITY) {
        if (!gpCurPlayer->IsHuman()) {
            type_point invalidPoint(-1, -1, -1);
            gpCurPlayer->puzzle_guess = invalidPoint;
            return 1;
        }
        NormalDialog((*GameText)[GENERAL_TEXT_SEARCH_BACKPACK_FULL],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    MobilizeCurrHero(0, false, false);

    if (x == -1) {
        x = curr->mapX;
        y = curr->mapY;
        z = curr->mapZ;
    }

    tempCell = GetCell(type_point(x, y, z));

    if (!gpCurPlayer->IsHuman() && !tempCell->is_diggable()) {
        type_point invalidPoint(-1, -1, -1);
        gpCurPlayer->puzzle_guess = invalidPoint;
        return 1;
    }

    if (tempCell->GroundSet == eTerrainWater) {
        NormalDialog((*GameText)[GENERAL_TEXT_SEARCH_WATER],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (!tempCell->is_diggable()) {
        NormalDialog((*GameText)[GENERAL_TEXT_SEARCH_NOT_DIGGABLE],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (gpCurPlayer->IsHuman())
        sample2 = LoadPlaySample("DIGSOUND.82M");

    gpGame->InsertObject(x, y, z, TERRAIN_HOLE, -1, -1);

    if (gpGame->ultimateX == x
        && gpGame->ultimateY == y
        && gpGame->ultimateZ == z
        && gpGame->ultimateValid) {
        if (curr->get_number_in_backpack(true)
                >= HERO_BACKPACK_CAPACITY) {
            if (gpCurPlayer->IsHuman())
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_SEARCH_BACKPACK_FULL_FOUND],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            type_artifact artifact;
            artifact.type = eArtifactHolyGrail;

            if (gpCurPlayer->IsHuman()) {
                iWhichPlayerFoundGrail = giCurPlayer;
                launch_sample("UltimateArtifact.wav",
                              -1, 3);
                sprintf(gText,
                        "%s%s",
                        (*GameText)[GENERAL_TEXT_SEARCH_FOUND_PREFIX],
                        akArtifactTraits[eArtifactHolyGrail].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);

                NormalDialog(type_artifact(eArtifactHolyGrail)
                                 .get_description().c_str(),
                             NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                             -1, 0, -1, 0);
                gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
            }

            curr->GiveArtifact(artifact, 1, true);
            gpGame->ultimateValid = 0;
        }
    } else if (gpCurPlayer->IsHuman()) {
        NormalDialog((*GameText)[GENERAL_TEXT_SEARCH_NOTHING_FOUND],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }

    if (gpCurPlayer->IsHuman())
        WaitEndSample(sample2, -1);

    for (i = 0; i < kNumPlayers; i++) {
        if (!gpGame->playerDead[i])
            ComputeUALoc(i);
    }

    curr->currMobility = 0;
    UpdBottomView(true, true, true);

    CheckDimHero();

    Reseed(0, 0);
    return 1;
}

message USMsg;

void advManager::UpdateScreen(int bAllowIntermediateMouse, int bForceDraw)
{
    gpWindowManager->UpdateScreen(ADVENTURE_SCREEN_X, ADVENTURE_SCREEN_Y,
                                  ADVENTURE_SCREEN_WIDTH,
                                  ADVENTURE_SCREEN_HEIGHT);

    unsigned long curTime = GameTime::Get();
    if (GameTime::Elapsed(
            curTime, glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]) >= 0
        && !animCtrPaused) {
        ++animCtr;
        unsigned long elapsedTime = GameTime::Elapsed(
            curTime, glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]);
        glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] +=
            max(ADVENTURE_ANIMATION_INTERVAL, elapsedTime);
    }
    Process1WindowsMessage();
}

void advManager::DrawAdventureMapGems()
{
    int pos = gpGame->GetLocalPlayerGamePos();
    gemIcons[0]->Draw(0, pos, 0, 0, 46, 46,
                      gpWindowManager->screenBitmap, 6, 6, false, true);
    gemIcons[1]->Draw(0, pos, 0, 0, 46, 46,
                      gpWindowManager->screenBitmap, 556, 6, false, true);
    gemIcons[2]->Draw(0, pos, 0, 0, 46, 46,
                      gpWindowManager->screenBitmap, 6, 508, false, true);
    gemIcons[3]->Draw(0, pos, 0, 0, 46, 46,
                      gpWindowManager->screenBitmap, 556, 508, false, true);
}

void advManager::CompleteDraw(int start_x, int start_y, int z, bool bForceDraw, bool bUpdateBottomView)
{
    PollSound();

    if (!bForceDraw && !bShowIt && !gbRemoteOn)
        return;

    if (gbRemoteOn) {
        CNetMsgHandler* pNetMsgHandler =
            pDPlay->GetNetMsgHandler();
        if (pNetMsgHandler && pNetMsgHandler->IsInPopup()
            && !gbInReplay && !gbDrawingPuzzle)
            return;
    }

    if (gbAllBlack) {
        start_y = 0;
        start_x = 0;
    }

    cursorDrawn = 0;

    int drawheight = COMPLETE_DRAW_LAST_Y;
    int drawwidth = COMPLETE_DRAW_LAST_X;
    int x;
    int y;

    for (y = -1; y <= drawheight; ++y) {
        for (x = -1; x <= drawwidth; ++x)
            DrawGround(start_x + x, start_y + y, z, x, y);
    }

    if (!gbDrawingPuzzle) {
        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                DrawRiver(start_x + x, start_y + y, z, x, y);
        }

        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                DrawRoad(start_x + x, start_y + y, z, x, y);
        }

        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                DrawUnderlay(start_x + x, start_y + y, z, x, y);
        }
    }

    for (y = -1; y <= drawheight; ++y) {
        for (x = -1; x <= drawwidth; ++x)
            DrawAdvObjShadow(start_x + x, start_y + y, z, x, y);
    }

    if (bShowRoute && !gbDrawingPuzzle) {
        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                DrawArrowShadow(start_x + x, start_y + y, z, x, y);
        }
    }

    for (y = -1; y <= drawheight; ++y) {
        for (x = -1; x <= drawwidth; ++x)
            DrawAdvObj(start_x + x, start_y + y, z, x, y);
    }

    if (bShowRoute && !gbDrawingPuzzle) {
        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                DrawArrow(start_x + x, start_y + y, z, x, y);
        }
    }

    if (gpGame->GetCurrHeroId() == -1)
        cursorVisible = false;
    if (cursorVisible)
        DrawCursorAlpha();

    if (!gbDrawingPuzzle) {
        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                DrawShroud(start_x + x, start_y + y, z, x, y);
        }
    }

    DrawAdventureMapGems();

    if (DebugShowFPS) {
        if (g_completeDrawFpsFrame >= 0) {
            unsigned long currentTime = GameTime::Get();
            g_completeDrawFpsTimes[g_completeDrawFpsFrame] =
                currentTime - g_completeDrawFpsLastTime;
            int elapsedTime = 0;
            for (int frame = 0; frame < COMPLETE_DRAW_FPS_FRAME_COUNT;
                 ++frame)
                elapsedTime += g_completeDrawFpsTimes[frame];
            sprintf(g_completeDrawFpsText, "FPS: %10.2f",
                    100.0 / (elapsedTime * 0.001));
            g_completeDrawFpsLastTime = currentTime;
        } else {
            g_completeDrawFpsLastTime = GameTime::Get();
        }

        g_completeDrawFpsFrame = (g_completeDrawFpsFrame + 1)
                                % COMPLETE_DRAW_FPS_FRAME_COUNT;
        chatMan.ClearChat();
        chatMan.AddChat(g_completeDrawFpsText);
    }

    PollSound();

    if (!gbDrawingPuzzle) {
        chatMan.UpdateWidget(advWindow->ChatTextWidget, true, 20);
        advWindow->DrawChatText(false);
    }

    if (bUpdateBottomView)
        UpdBottomView(false, true, true);
}

void advManager::CompleteDraw(bool bForceDraw)
{
    CompleteDraw(map_origin.x, map_origin.y, map_origin.z,
                 bForceDraw, true);
}

int advManager::GetCloudLookup(int srcX, int srcY, int z)
{
    int iLookup = 0;

    if (srcX < 1)
        iLookup = 0xc8;
    else if (srcX >= MAP_WIDTH - 1)
        iLookup = 0x32;

    if (srcY < 1)
        iLookup |= 0x91;
    else if (srcY >= MAP_HEIGHT - 1)
        iLookup |= 0x64;

    if (!iLookup) {
        if (!(GetMapExtra(srcX, srcY - 1, z) & giCurWatchPlayerBit))
            iLookup = 1;
        if (!(GetMapExtra(srcX + 1, srcY, z) & giCurWatchPlayerBit))
            iLookup |= 2;
        if (!(GetMapExtra(srcX, srcY + 1, z) & giCurWatchPlayerBit))
            iLookup |= 4;
        if (!(GetMapExtra(srcX - 1, srcY, z) & giCurWatchPlayerBit))
            iLookup |= 8;
        if (!(GetMapExtra(srcX + 1, srcY - 1, z) & giCurWatchPlayerBit))
            iLookup |= 0x10;
        if (!(GetMapExtra(srcX + 1, srcY + 1, z) & giCurWatchPlayerBit))
            iLookup |= 0x20;
        if (!(GetMapExtra(srcX - 1, srcY + 1, z) & giCurWatchPlayerBit))
            iLookup |= 0x40;
        if (!(GetMapExtra(srcX - 1, srcY - 1, z) & giCurWatchPlayerBit))
            iLookup |= 0x80;
    } else {
        if (!(iLookup & 1)
            && !(GetMapExtra(srcX, srcY - 1, z) & giCurWatchPlayerBit))
            iLookup |= 1;
        if (!(iLookup & 2)
            && !(GetMapExtra(srcX + 1, srcY, z) & giCurWatchPlayerBit))
            iLookup |= 2;
        if (!(iLookup & 4)
            && !(GetMapExtra(srcX, srcY + 1, z) & giCurWatchPlayerBit))
            iLookup |= 4;
        if (!(iLookup & 8)
            && !(GetMapExtra(srcX - 1, srcY, z) & giCurWatchPlayerBit))
            iLookup |= 8;
        if (!(iLookup & 0x10)
            && !(GetMapExtra(srcX + 1, srcY - 1, z) & giCurWatchPlayerBit))
            iLookup |= 0x10;
        if (!(iLookup & 0x20)
            && !(GetMapExtra(srcX + 1, srcY + 1, z) & giCurWatchPlayerBit))
            iLookup |= 0x20;
        if (!(iLookup & 0x40)
            && !(GetMapExtra(srcX - 1, srcY + 1, z) & giCurWatchPlayerBit))
            iLookup |= 0x40;
        if (!(iLookup & 0x80)
            && !(GetMapExtra(srcX - 1, srcY - 1, z) & giCurWatchPlayerBit))
            iLookup |= 0x80;
    }

    return g_cloudType[iLookup];
}

bool advManager::ScanForHeroOrBoat(int srcX, int srcY, int z,
                                   unsigned short type,
                                   TDrawParts (&parts)[6])
{
    if (gbDrawingPuzzle)
        return false;

    int partNum = 0;
    bool found = false;
    for (int cy = 0; cy < 2; ++cy) {
        for (int cx = -1; cx < 2; ++cx) {
            if (srcX + cx >= 0 && srcY + cy >= 0
                && srcX + cx < MAP_WIDTH && srcY + cy < MAP_HEIGHT) {
                NewmapCell* tempCell =
                    GetCell(type_point(srcX + cx, srcY + cy, z));
                if (tempCell->type == type && tempCell->is_trigger
                    && tempCell->extraInfo != ~0UL) {
                    parts[partNum].IsValid = true;
                    parts[partNum].X = cx;
                    parts[partNum].Y = cy;
                    parts[partNum].id = tempCell->extraInfo;
                    found = true;
                }
            }
            ++partNum;
        }
    }
    return found;
}

bool hasFlag(int objType)
{
    switch (objType) {
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
    case GARRISON:
    case LIGHTHOUSE:
    case MINE:
    case RANDOM_TOWN:
    case SHIPYARD:
    case TOWN:
        return true;
    default:
        return false;
    }
}

int GetFlaggedObjectOwner(NewmapCell* thisCell)
{
    TAdventureObjectType type = thisCell->type;
    int extraInfo = thisCell->extraInfo;
    int owner = -1;

    if (type == HERO) {
        hero* thisHero = gpGame->GetHero(extraInfo);
        type = thisHero->get_obscured_type();
        extraInfo = thisHero->get_obscured_extra_info();
    }

    switch (type) {
    case RANDOM_TOWN:
    case TOWN:
        owner = gpGame->townPool[extraInfo].playerOwner;
        break;
    case LIGHTHOUSE:
    case MINE:
        owner = gpGame->GetMine(extraInfo)->playerOwner;
        break;
    case GARRISON:
        owner = gpGame->GetGarrison(extraInfo)->playerOwner;
        break;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        owner = gpGame->generatorPool[extraInfo].get_owner();
        break;
    case SHIPYARD:
        owner = extraInfo << 24 >> 24;
        break;
    }

    return owner;
}

// The tile offsets keep the 3x2 hero footprint's (size - cell - 1) form, as
// the object draw spells (width - cellX - 1).
void advManager::DrawHeroPart(int part, TDrawParts& heroParts, int baseX,
                              int baseY, int tilex, int tiley, int tilew,
                              int tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.id);

    int HeroCellY = part % 3;
    int HeroCellX = part / 3;

    if (currHero->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->GetHeroBoat(currHero->id, true);
        NewmapCell* heroCell = GetCell(currHero->get_location());

        if (!heroCell->IsBeachBorder) {
            boatFrothIcons[currBoat->type]->DrawHero(
                currHero->GetStandSequence(),
                animCtr
                    % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
                tilex + (3 - HeroCellY - 1) * 32,
                tiley + (2 - HeroCellX - 1) * 32, tilew, tileh,
                gpWindowManager->screenBitmap, baseX, baseY + 8,
                currHero->GetHflip());
        }

        boatFlagIcons[currBoat->type][currBoat->playerOwner]->DrawHero(
            currHero->GetStandSequence(),
            animCtr % boatFlagIcons[currBoat->type][currBoat->playerOwner]
                                ->GetNumFrames(hs_stand_n),
            tilex + (3 - HeroCellY - 1) * 32,
            tiley + (2 - HeroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());

        boatIcons[currBoat->type]->DrawHero(
            currHero->GetStandSequence(),
            animCtr
                % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (3 - HeroCellY - 1) * 32,
            tiley + (2 - HeroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());
    } else if (currHero->playerOwner >= 0 && currHero->playerOwner < kNumPlayers) {
        flagIcons[currHero->playerOwner]->DrawHero(
            currHero->GetStandSequence(),
            animCtr % flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            tilex + (3 - HeroCellY - 1) * 32,
            tiley + (2 - HeroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());

        cursorIcons[currHero->hero_class]->DrawHero(
            currHero->GetStandSequence(),
            animCtr
                % cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            tilex + (3 - HeroCellY - 1) * 32,
            tiley + (2 - HeroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());
    }
}

void advManager::DrawHeroPartShadow(int part, TDrawParts& heroParts,
                                    int baseX, int baseY, int tilex,
                                    int tiley, int tilew, int tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.id);

    int HeroCellY = part % 3;
    int HeroCellX = part / 3;

    if (currHero->flags & hero::HERO_FLAG_IN_BOAT) {
        if (currHero->playerOwner < 0 || currHero->playerOwner >= kNumPlayers)
            return;

        boat* currBoat = gpGame->GetHeroBoat(currHero->id, true);
        NewmapCell* heroCell = GetCell(currHero->get_location());

        if (!heroCell->IsBeachBorder) {
            boatFrothIcons[currBoat->type]->DrawHeroShadow(
                currHero->GetStandSequence(),
                animCtr
                    % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
                tilex + (3 - HeroCellY - 1) * 32,
                tiley + (2 - HeroCellX - 1) * 32, tilew, tileh,
                gpWindowManager->screenBitmap, baseX, baseY + 8,
                currHero->GetHflip());
        }

        boatFlagIcons[currBoat->type][currBoat->playerOwner]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr % boatFlagIcons[currBoat->type][currBoat->playerOwner]
                                ->GetNumFrames(hs_stand_n),
            tilex + (3 - HeroCellY - 1) * 32,
            tiley + (2 - HeroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());

        boatIcons[currBoat->type]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr
                % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (3 - HeroCellY - 1) * 32,
            tiley + (2 - HeroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());
    } else if (currHero->playerOwner >= 0 && currHero->playerOwner < kNumPlayers) {
        flagIcons[currHero->playerOwner]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr % flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            tilex + (3 - HeroCellY - 1) * 32,
            tiley + (2 - HeroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());

        cursorIcons[currHero->hero_class]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr
                % cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            tilex + (3 - HeroCellY - 1) * 32,
            tiley + (2 - HeroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());
    }
}

void advManager::DrawBoatPart(int part, TDrawParts& boatParts, int baseX,
                              int baseY, int tilex, int tiley, int tilew,
                              int tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    int BoatCellY = part % 3;
    int BoatCellX = part / 3;
    if (!GetCell(currBoat->get_location())->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHero(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (2 - BoatCellY) * 32,
            tiley - BoatCellX * 32 + 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHero(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        tilex + (2 - BoatCellY) * 32,
        tiley - BoatCellX * 32 + 32, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + 8,
        currBoat->GetHflip());
}

void advManager::DrawBoatPartShadow(int part, TDrawParts& boatParts,
                                    int baseX, int baseY, int tilex,
                                    int tiley, int tilew, int tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    int BoatCellY = part % 3;
    int BoatCellX = part / 3;
    if (!GetCell(currBoat->get_location())->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHeroShadow(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (2 - BoatCellY) * 32,
            tiley - BoatCellX * 32 + 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHeroShadow(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        tilex + (2 - BoatCellY) * 32,
        tiley - BoatCellX * 32 + 32, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + 8,
        currBoat->GetHflip());
}

void advManager::DrawAdvObj(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(srcX, srcY, z);

    int baseX = scrollX + destX * 32;
    int baseY = scrollY + destY * 32;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += ADVENTURE_VIEW_LEFT - baseX;
        tilew -= ADVENTURE_VIEW_LEFT - baseX;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley -= baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > ADVENTURE_VIEW_RIGHT) {
        tilew = ADVENTURE_VIEW_RIGHT - baseX;
    }
    if (baseY + tileh > 544) {
        tileh = 544 - baseY;
    }
    if (tilew <= 0 || tileh <= 0)
        return;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    bool foundHero = ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    bool foundBoat = ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    if (thisCell->ObjectCellList.size() > 0) {
        for (int row = 0; row <= static_cast<unsigned>(OBJECT_DRAW_LAYER_LAST); ++row) {
            for (int numObj = 0; numObj < thisCell->ObjectCellList.size();
                 ++numObj) {
                NewmapCell::TObjectCell* ObjCell = &thisCell->ObjectCellList[numObj];
                if (ObjCell->Height == row) {
                    CObjectType* ObjType = &map->ObjectTypes[
                        map->Objects[ObjCell->ObjectIndex].TypeID];
                    CSprite* SprPtr = map->Sprites[
                        map->Objects[ObjCell->ObjectIndex].TypeID];
                    if (ObjType->PlacementMask[CObjectType::_getBitPos(
                            ObjCell->CellX, ObjCell->CellY)]
                        && !ObjType->IsUnderlay) {
                        if (gbDrawingPuzzle) {
                            switch (ObjType->Type) {
                            case TERRAIN_BRUSH:
                            case TERRAIN_BUSH:
                            case TERRAIN_CACTUS:
                            case TERRAIN_CANYON:
                            case TERRAIN_CRATER:
                            case TERRAIN_DEAD_VEGETATION:
                            case TERRAIN_FLOWER:
                            case TERRAIN_FROZEN_LAKE:
                            case TERRAIN_HEDGE:
                            case TERRAIN_HILL:
                            case TERRAIN_KELP:
                            case TERRAIN_LAKE:
                            case TERRAIN_LAVA_FLOW:
                            case TERRAIN_LAVA_LAKE:
                            case TERRAIN_MUSHROOM:
                            case TERRAIN_LOG:
                            case TERRAIN_MANDRAKE:
                            case TERRAIN_MOSS:
                            case TERRAIN_MOUND:
                            case TERRAIN_MOUNTAIN:
                            case TERRAIN_OAK_TREE:
                            case TERRAIN_OUTCROPPING:
                            case TERRAIN_PINE_TREE:
                            case TERRAIN_PLANT:
                            case TERRAIN_ROCK:
                            case TERRAIN_SAND_DUNE:
                            case TERRAIN_SAND_PIT:
                            case TERRAIN_SHRUB:
                            case TERRAIN_SKULL:
                            case TERRAIN_STALAGMITE:
                            case TERRAIN_STUMP:
                            case TERRAIN_TAR_PIT:
                            case TERRAIN_TREE:
                            case TERRAIN_VINE:
                            case TERRAIN_VOLCANIC_VENT:
                            case TERRAIN_VOLCANO:
                            case TERRAIN_WILLOW_TREE:
                            case TERRAIN_YUCCA_TREE:
                            case TERRAIN_REEF:
                                SprPtr->DrawAdvObj(
                                    (animCtr + map->Objects[ObjCell->ObjectIndex].frameOffset)
                                        % SprPtr->GetNumFrames(0),
                                    tilex + (ObjType->Width - ObjCell->CellX - 1) * 32,
                                    tiley + (ObjType->Height - ObjCell->CellY - 1) * 32,
                                    tilew, tileh, gpWindowManager->screenBitmap,
                                    baseX, baseY + 8, false);
                                break;
                            }
                        } else if (hasFlag(ObjType->Type)) {
                            CObject* Obj = &map->Objects[ObjCell->ObjectIndex];
                            int triggerX;
                            int triggerY;
                            Obj->FindTrigger(triggerX, triggerY);
                            NewmapCell* triggerCell =
                                GetCell(type_point(triggerX, triggerY, z));
                            int owner = GetFlaggedObjectOwner(triggerCell);

                            SprPtr->DrawAdvObjWithFlag(
                                (animCtr + map->Objects[ObjCell->ObjectIndex].frameOffset)
                                    % SprPtr->GetNumFrames(0),
                                tilex + (ObjType->Width - ObjCell->CellX - 1) * 32,
                                tiley + (ObjType->Height - ObjCell->CellY - 1) * 32,
                                tilew, tileh, gpWindowManager->screenBitmap,
                                baseX, baseY + 8,
                                gGamePalette->Palette[64 + owner], false);
                        } else if (ObjCell->ObjectIndex == monAttackObjIndex) {
                            SprPtr = monAttackSprites;
                            SprPtr->DrawAdvObj(
                                monAttackSpriteIndex * 2 + monAttackFlip,
                                tilex + (ObjType->Width - ObjCell->CellX - 1) * 32,
                                tiley + (ObjType->Height - ObjCell->CellY - 1) * 32,
                                tilew, tileh, gpWindowManager->screenBitmap,
                                baseX, baseY + 8, false);
                        } else {
                            SprPtr->DrawAdvObj(
                                (animCtr + map->Objects[ObjCell->ObjectIndex].frameOffset)
                                    % SprPtr->GetNumFrames(0),
                                tilex + (ObjType->Width - ObjCell->CellX - 1) * 32,
                                tiley + (ObjType->Height - ObjCell->CellY - 1) * 32,
                                tilew, tileh, gpWindowManager->screenBitmap,
                                baseX, baseY + 8, false);
                        }
                    }
                }
            }

            if (foundHero || foundBoat) {
                int part;
                int partHigh;
                int partLow;
                if (row == OBJECT_DRAW_LAYER_HERO_FRONT) {
                    partLow = 0;
                    partHigh = 2;
                } else if (row == OBJECT_DRAW_LAYER_HERO_BACK) {
                    partLow = 3;
                    partHigh = 5;
                } else {
                    continue;
                }
                for (part = partLow; part <= partHigh; ++part) {
                    if (heroParts[part].IsValid)
                        DrawHeroPart(part, heroParts[part], baseX, baseY,
                                     tilex, tiley, tilew, tileh);
                    if (boatParts[part].IsValid)
                        DrawBoatPart(part, boatParts[part], baseX, baseY,
                                     tilex, tiley, tilew, tileh);
                }
            }

            if (row == OBJECT_DRAW_LAYER_HERO_BACK
                && destY == CURSOR_DEST_Y0 && cursorVisible && !gbDrawingPuzzle) {
                if (destX == CURSOR_DEST_X0)
                    DrawCursor(0, 0);
                else if (destX == CURSOR_DEST_X1)
                    DrawCursor(1, 0);
                else if (destX == CURSOR_DEST_X2)
                    DrawCursor(2, 0);
            } else if (row == OBJECT_DRAW_LAYER_HERO_FRONT
                       && destY == CURSOR_DEST_Y1
                       && cursorVisible && !gbDrawingPuzzle) {
                if (destX == CURSOR_DEST_X0)
                    DrawCursor(0, 1);
                else if (destX == CURSOR_DEST_X1)
                    DrawCursor(1, 1);
                else if (destX == CURSOR_DEST_X2)
                    DrawCursor(2, 1);
            }
        }
        return;
    }

    if (foundHero || foundBoat) {
        int part;
        int partHigh;
        int partLow;

        partLow = 0;
        partHigh = 5;
        for (part = partLow; part <= partHigh; ++part) {
            if (heroParts[part].IsValid)
                DrawHeroPart(part, heroParts[part], baseX, baseY,
                             tilex, tiley, tilew, tileh);
            if (boatParts[part].IsValid)
                DrawBoatPart(part, boatParts[part], baseX, baseY,
                             tilex, tiley, tilew, tileh);
        }
    }

    if (destY == CURSOR_DEST_Y0) {
        if (cursorVisible && !gbDrawingPuzzle) {
            if (destX == CURSOR_DEST_X0)
                DrawCursor(0, 0);
            else if (destX == CURSOR_DEST_X1)
                DrawCursor(1, 0);
            else if (destX == CURSOR_DEST_X2)
                DrawCursor(2, 0);
        }
    } else if (destY == CURSOR_DEST_Y1) {
        if (cursorVisible && !gbDrawingPuzzle) {
            if (destX == CURSOR_DEST_X0)
                DrawCursor(0, 1);
            else if (destX == CURSOR_DEST_X1)
                DrawCursor(1, 1);
            else if (destX == CURSOR_DEST_X2)
                DrawCursor(2, 1);
        }
    }
}

void advManager::DrawAdvObjShadow(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));

    int baseX = scrollX + destX * 32;
    int baseY = scrollY + destY * 32;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += ADVENTURE_VIEW_LEFT - baseX;
        tilew -= ADVENTURE_VIEW_LEFT - baseX;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley -= baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > ADVENTURE_VIEW_RIGHT)
        tilew = ADVENTURE_VIEW_RIGHT - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    bool foundHero =
        ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    bool foundBoat =
        ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    for (int numObj = 0; numObj < thisCell->ObjectCellList.size(); ++numObj) {
        NewmapCell::TObjectCell* ObjCell = &thisCell->ObjectCellList[numObj];
        CObjectType* ObjType = &map->ObjectTypes[
            map->Objects[ObjCell->ObjectIndex].TypeID];
        CSprite* SprPtr = map->Sprites[
            map->Objects[ObjCell->ObjectIndex].TypeID];

        if (!ObjType->ShadowMask[CObjectType::_getBitPos(
                ObjCell->CellX, ObjCell->CellY)] || ObjType->IsUnderlay)
            continue;

        if (gbDrawingPuzzle) {
            switch (ObjType->Type) {
            case TERRAIN_BRUSH:
            case TERRAIN_BUSH:
            case TERRAIN_CACTUS:
            case TERRAIN_CANYON:
            case TERRAIN_CRATER:
            case TERRAIN_DEAD_VEGETATION:
            case TERRAIN_FLOWER:
            case TERRAIN_FROZEN_LAKE:
            case TERRAIN_HEDGE:
            case TERRAIN_HILL:
            case TERRAIN_KELP:
            case TERRAIN_LAKE:
            case TERRAIN_LAVA_FLOW:
            case TERRAIN_LAVA_LAKE:
            case TERRAIN_MUSHROOM:
            case TERRAIN_LOG:
            case TERRAIN_MANDRAKE:
            case TERRAIN_MOSS:
            case TERRAIN_MOUND:
            case TERRAIN_MOUNTAIN:
            case TERRAIN_OAK_TREE:
            case TERRAIN_OUTCROPPING:
            case TERRAIN_PINE_TREE:
            case TERRAIN_PLANT:
            case TERRAIN_ROCK:
            case TERRAIN_SAND_DUNE:
            case TERRAIN_SAND_PIT:
            case TERRAIN_SHRUB:
            case TERRAIN_SKULL:
            case TERRAIN_STALAGMITE:
            case TERRAIN_STUMP:
            case TERRAIN_TAR_PIT:
            case TERRAIN_TREE:
            case TERRAIN_VINE:
            case TERRAIN_VOLCANIC_VENT:
            case TERRAIN_VOLCANO:
            case TERRAIN_WILLOW_TREE:
            case TERRAIN_YUCCA_TREE:
            case TERRAIN_REEF:
                break;
            default:
                continue;
            }
            int frame = (animCtr
                         + map->Objects[ObjCell->ObjectIndex]
                               .frameOffset)
                        % SprPtr->GetNumFrames(0);
            SprPtr->DrawAdvObjShadow(
                frame,
                tilex + (ObjType->Width - ObjCell->CellX - 1) * 32,
                tiley + (ObjType->Height - ObjCell->CellY - 1) * 32,
                tilew, tileh, gpWindowManager->screenBitmap,
                baseX, baseY + 8, false);
        } else {
            if (ObjCell->ObjectIndex == monAttackObjIndex) {
                monAttackSprites->DrawAdvObjShadow(
                    monAttackSpriteIndex * 2 + monAttackFlip,
                    tilex + (ObjType->Width - ObjCell->CellX - 1) * 32,
                    tiley + (ObjType->Height - ObjCell->CellY - 1) * 32,
                    tilew, tileh, gpWindowManager->screenBitmap,
                    baseX, baseY + 8, false);
            } else {
                int frame = (animCtr
                             + map->Objects[ObjCell->ObjectIndex]
                                   .frameOffset)
                            % SprPtr->GetNumFrames(0);
                SprPtr->DrawAdvObjShadow(
                    frame,
                    tilex + (ObjType->Width - ObjCell->CellX - 1) * 32,
                    tiley + (ObjType->Height - ObjCell->CellY - 1) * 32,
                    tilew, tileh, gpWindowManager->screenBitmap,
                    baseX, baseY + 8, false);
            }
        }
    }

    if (destY == CURSOR_DEST_Y0) {
        if (cursorVisible && !gbDrawingPuzzle) {
            if (destX == CURSOR_DEST_X0)
                DrawCursorShadow(0, 0);
            else if (destX == CURSOR_DEST_X1)
                DrawCursorShadow(1, 0);
            else if (destX == CURSOR_DEST_X2)
                DrawCursorShadow(2, 0);
        }
    } else if (destY == CURSOR_DEST_Y1) {
        if (cursorVisible && !gbDrawingPuzzle) {
            if (destX == CURSOR_DEST_X0)
                DrawCursorShadow(0, 1);
            else if (destX == CURSOR_DEST_X1)
                DrawCursorShadow(1, 1);
            else if (destX == CURSOR_DEST_X2)
                DrawCursorShadow(2, 1);
        }
    }

    if (foundHero || foundBoat) {
        int part;
        int partLow = 0;
        int partHigh = 5;
        for (part = partLow; part <= partHigh; ++part) {
            if (heroParts[part].IsValid)
                DrawHeroPartShadow(part, heroParts[part], baseX, baseY,
                                   tilex, tiley, tilew, tileh);
            if (boatParts[part].IsValid)
                DrawBoatPartShadow(part, boatParts[part], baseX, baseY,
                                   tilex, tiley, tilew, tileh);
        }
    }
}

// The DrawTile callers extract those four one-bit fields.
void advManager::DrawRiver(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));
    if (!thisCell->RiverSet)
        return;

    int baseX = scrollX + destX * 32;
    int baseY = scrollY + destY * 32;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex = ADVENTURE_VIEW_LEFT - baseX;
        tilew = baseX + 24;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > ADVENTURE_VIEW_RIGHT)
        tilew = ADVENTURE_VIEW_RIGHT - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    riverTileset[thisCell->RiverSet]->DrawTile(
        thisCell->RiverIndex, tilex, tiley, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + 8,
        thisCell->RiverFlippedHorizontal,
        thisCell->RiverFlippedVertical);
}

void advManager::DrawRoad(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    NewmapCell* thisCell = GetCell(type_point(srcX, srcY, z));
    if (!thisCell->RoadSet)
        return;

    int baseX = scrollX + destX * 32;
    int baseY = scrollY + destY * 32 + 16;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex = ADVENTURE_VIEW_LEFT - baseX;
        tilew = baseX + 24;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > ADVENTURE_VIEW_RIGHT)
        tilew = ADVENTURE_VIEW_RIGHT - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (srcY == MAP_HEIGHT - 1)
        tileh -= 16;
    if (tilew <= 0 || tileh <= 0)
        return;

    roadTileset[thisCell->RoadSet]->DrawTile(
        thisCell->RoadIndex, tilex, tiley, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + 8,
        thisCell->RoadFlippedHorizontal,
        thisCell->RoadFlippedVertical);
}

void advManager::DrawArrowShadow(int srcX, int srcY, int z, int destX,
                                 int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    int arrow = GetRouteArray(srcX, srcY, z);
    if (!arrow)
        return;

    int baseX = scrollX + destX * 32;
    int baseY = scrollY + destY * 32;

    type_point point;
    point = type_point(srcX, srcY, z);
    GetCell(point);

    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex = ADVENTURE_VIEW_LEFT - baseX;
        tilew = baseX + 24;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > ADVENTURE_VIEW_RIGHT)
        tilew = ADVENTURE_VIEW_RIGHT - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    arrowTileset->DrawTileShadow(arrow - 1, tilex, tiley, tilew, tileh,
                                 gpWindowManager->screenBitmap, baseX,
                                 baseY + 8, false, false);
}

void advManager::DrawArrow(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    int arrow = GetRouteArray(srcX, srcY, z);
    if (!arrow)
        return;

    type_point point;
    point = type_point(srcX, srcY, z);
    GetCell(point);

    int baseX = scrollX + destX * 32;
    int baseY = scrollY + destY * 32;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex = ADVENTURE_VIEW_LEFT - baseX;
        tilew = baseX + 24;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > ADVENTURE_VIEW_RIGHT)
        tilew = ADVENTURE_VIEW_RIGHT - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    arrowTileset->DrawTile(arrow - 1, tilex, tiley, tilew, tileh,
                           gpWindowManager->screenBitmap, baseX, baseY + 8,
                           false, false);
}

void advManager::DrawShroud(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH)
        return;
    if (srcY >= MAP_HEIGHT && !gbAllBlack)
        return;

    type_point point;
    point = type_point(srcX, srcY, z);
    GetCell(point);

    int baseX = scrollX + destX * 32;
    int baseY = scrollY + destY * 32;
    bool bCloudFlip = false;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex = ADVENTURE_VIEW_LEFT - baseX;
        tilew = baseX + 24;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > ADVENTURE_VIEW_RIGHT)
        tilew = ADVENTURE_VIEW_RIGHT - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    if (!gbAllBlack
        && (GetMapExtra(srcX, srcY, z) & giCurWatchPlayerBit))
        return;

    do {
        int iCloudType;
        if (gbAllBlack)
            break;

        iCloudType = GetCloudLookup(srcX, srcY, z);
        if (!iCloudType)
            break;
        if (iCloudType >= CLOUD_DRAW_FLIPPED_OFFSET) {
            bCloudFlip = true;
            iCloudType -= CLOUD_DRAW_FLIPPED_OFFSET;
        }
        if ((iCloudType == CLOUD_DRAW_FRAME_1 || iCloudType == CLOUD_DRAW_FRAME_5)
            && (srcX & 1))
            ++iCloudType;
        if (iCloudType == CLOUD_DRAW_FRAME_3 && (srcY & 1))
            iCloudType = CLOUD_DRAW_FRAME_4;
        cloudIcons->DrawShroudTile(
            iCloudType - 1, tilex, tiley, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8, bCloudFlip, false);
        return;
    } while (0);

    int tile_id = ((srcX * 85 ^ srcY * 85) / 64) & 3;
    starTileset->DrawShroudTile(
        tile_id, tilex, tiley, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + 8, false, false);
}

// Points are default-constructed and then assigned at both call sites.
void advManager::DrawUnderlay(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    int tilew;
    int tileh;
    int tilex;
    int tiley;
    int baseX;
    int baseY;
    NewmapCell* thisCell;

    type_point point;
    point = type_point(srcX, srcY, z);
    thisCell = GetCell(point);

    baseX = scrollX + destX * 32;
    baseY = scrollY + destY * 32;
    tilex = 0;
    tiley = 0;
    tilew = 32;
    tileh = 32;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += ADVENTURE_VIEW_LEFT - baseX;
        tilew -= ADVENTURE_VIEW_LEFT - baseX;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley -= baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > ADVENTURE_VIEW_RIGHT)
        tilew = ADVENTURE_VIEW_RIGHT - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    if (thisCell->ObjectCellList.size() > 0) {
        for (int numObj = 0; numObj < thisCell->ObjectCellList.size();
             ++numObj) {
            CSprite* SprPtr;
            NewmapCell::TObjectCell* ObjCell;
            CObjectType* ObjType;
            ObjCell = &thisCell->ObjectCellList[numObj];
            ObjType = &map->ObjectTypes[
                map->Objects[ObjCell->ObjectIndex].TypeID];
            SprPtr = map->Sprites[
                map->Objects[ObjCell->ObjectIndex].TypeID];
            if (!ObjType->IsUnderlay)
                continue;

            if (hasFlag(ObjType->Type)) {
                NewmapCell* triggerCell;
                int triggerY;
                int triggerX;
                CObject* Obj;
                int owner;
                Obj = &map->Objects[ObjCell->ObjectIndex];
                Obj->FindTrigger(triggerX, triggerY);
                type_point triggerPoint;
                triggerPoint = type_point(triggerX, triggerY, z);
                triggerCell = GetCell(triggerPoint);
                owner = GetFlaggedObjectOwner(triggerCell);
                int frame = (animCtr
                             + map->Objects[ObjCell->ObjectIndex]
                                   .frameOffset)
                            % SprPtr->GetNumFrames(0);

                SprPtr->DrawAdvObjWithFlag(
                    frame,
                    tilex + (ObjType->Width - ObjCell->CellX - 1) * 32,
                    tiley + (ObjType->Height - ObjCell->CellY - 1) * 32,
                    tilew, tileh, gpWindowManager->screenBitmap,
                    baseX, baseY + 8,
                    gGamePalette->Palette[64 + owner], false);
            } else {
                int frame = (animCtr
                             + map->Objects[ObjCell->ObjectIndex]
                                   .frameOffset)
                            % SprPtr->GetNumFrames(0);

                SprPtr->DrawAdvObj(
                    frame,
                    tilex + (ObjType->Width - ObjCell->CellX - 1) * 32,
                    tiley + (ObjType->Height - ObjCell->CellY - 1) * 32,
                    tilew, tileh, gpWindowManager->screenBitmap,
                    baseX, baseY + 8, false);
            }
        }
    }
}

void advManager::DrawGround(int srcX, int srcY, int z, int destX, int destY)
{
    NewmapCell* thisCell = GetCell(
        type_point(srcX, srcY, z));

    int baseX = scrollX + destX * 32;
    int baseY = scrollY + destY * 32;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex = ADVENTURE_VIEW_LEFT - baseX;
        tilew = baseX + 24;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > ADVENTURE_VIEW_RIGHT)
        tilew = ADVENTURE_VIEW_RIGHT - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    if (srcX >= 0 && srcY >= 0 && srcX < MAP_WIDTH
        && srcY < MAP_HEIGHT) {
        groundTileset[thisCell->GroundSet]->DrawTile(
            thisCell->GroundIndex, tilex, tiley, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            thisCell->GroundFlippedHorizontal,
            thisCell->GroundFlippedVertical);
        return;
    }

    int iTile = -1;
    if (srcX == -1) {
        if (srcY == -1)
            iTile = 16;
        else if (srcY == MAP_HEIGHT)
            iTile = 19;
        else if (srcY >= 0 && srcY < MAP_HEIGHT)
            iTile = 32 + (srcY & 3);
    } else if (srcX == MAP_WIDTH) {
        if (srcY == -1)
            iTile = 17;
        else if (srcY == MAP_HEIGHT)
            iTile = 18;
        else if (srcY >= 0 && srcY < MAP_HEIGHT)
            iTile = 24 + (srcY & 3);
    } else if (srcY == -1) {
        if (srcX >= 0 && srcX < MAP_WIDTH)
            iTile = 20 + (srcX & 3);
    } else if (srcY == MAP_HEIGHT) {
        // Retail bug: srcX is bounded by MAP_HEIGHT (harmless: maps are
        // square).
        if (srcX >= 0 && srcX < MAP_HEIGHT)
            iTile = 28 + (srcX & 3);
    }

    if (iTile == -1)
        iTile = (srcX + 16) % 4 + 4 * ((srcY + 16) % 4);

    borderTileset->DrawTile(
        iTile, tilex, tiley, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + 8, false, false);
}

NewmapCell* advManager::GetCell(int x, int y, int z)
{
    if (x < 0 || y < 0 || z < 0 || x >= MAP_WIDTH || y >= MAP_HEIGHT)
        return map->cell(0, 0, 0);
    return map->cell(x, y, z);
}

NewmapCell* advManager::GetCell(type_point point)
{
    if (!point.is_valid())
        return map->cell(0, 0, 0);
    return map->cell(point);
}

// The three switches the decode describes are all `switch (MAP_HEIGHT)`
// with FOUR real labels - 36, 72, 108, 144 - and a default. The per-cell
// colour switch decodes the same way - SIX bodies over 28 real labels, and
// every one of the 28 lands on a TAdventureObjectType enumerator this tree
// already carries.
void advManager::UpdateRadar(type_point origin, bool updateFlag,
                             bool bPartialUpdate, bool view_mines,
                             bool view_heros, bool view_towns)
{
    unsigned short color = 0;
    int radar_x = advWindow->RadarWidget->x;
    int radar_y = advWindow->RadarWidget->y;
    int radar_w = advWindow->RadarWidget->width;
    int radar_h = advWindow->RadarWidget->height;

    if (gbRemoteOn && !gpCurPlayer->IsLocalHuman()) {
        CNetMsgHandler* pNetMsgHandler = pDPlay->GetNetMsgHandler();
        if (pNetMsgHandler && pNetMsgHandler->IsInPopup() && !gbInReplay
            && !gbInViewWorld)
            return;
    }

    int ulX = 0;
    int ulY = 0;
    int brX = MAP_WIDTH - 1;
    int brY = MAP_HEIGHT - 1;
    playerData* player = gpGame->GetLocalPlayer();

    if (!gpCurPlayer->IsHuman() && bHeroLogoShowing == 0
        && (!gbRemoteOn || gbGoSolo))
        gpGame->ShowHeroesLogo();

    if (!gbRemoteOn && !gpCurPlayer->IsHuman()
        && !gbGoSolo)
        return;
    if (bHeroLogoShowing && !gpCurPlayer->IsHuman())
        return;
    bHeroLogoShowing = 0;

    int current_hero_x = -1;
    int current_hero_y = -1;
    const hero* current_hero = gpGame->GetHero(player->currHero);
    if (current_hero && current_hero->mapZ == origin.z) {
        current_hero_x = current_hero->mapX;
        current_hero_y = current_hero->mapY;
    }

    int xTwoThirds = 0;
    int yTwoThirds = 0;
    unsigned short* radarRowStart;
    unsigned short* curRadar;
    int xOffset;
    NewmapCell* currCell;
    int x;
    switch (MAP_HEIGHT) {
    case MAP_DIMENSION_SMALL:
        radarRowStart = gpWindowManager->screenBitmap->GetMap(
            radar_x, radar_y + ulY / 4);
        xOffset = ulX / 4;
        break;
    case MAP_DIMENSION_MEDIUM:
        radarRowStart = gpWindowManager->screenBitmap->GetMap(
            radar_x, radar_y + ulY / 2);
        xOffset = ulX / 2;
        break;
    case MAP_DIMENSION_LARGE:
        radarRowStart = gpWindowManager->screenBitmap->GetMap(
            radar_x, radar_y + (ulY * 4 + 2) / 3);
        xOffset = (ulX * 4 + 2) / 3;
        xTwoThirds = ulX % 3;
        yTwoThirds = ulY % 3;
        break;
    default:
        radarRowStart = gpWindowManager->screenBitmap->GetMap(
            radar_x, radar_y + ulY);
        xOffset = ulX;
        break;
    }

    int playerBit = giCurWatchPlayerBit;
    for (int y = ulY; y <= brY; y++) {
        curRadar = radarRowStart + xOffset;
        switch (MAP_HEIGHT) {
        case MAP_DIMENSION_SMALL:
            radarRowStart = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(radarRowStart))
                + 4 * gpWindowManager->screenBitmap->GetPitch()));
            break;
        case MAP_DIMENSION_MEDIUM:
            radarRowStart = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(radarRowStart))
                + 2 * gpWindowManager->screenBitmap->GetPitch()));
            break;
        case MAP_DIMENSION_LARGE:
            radarRowStart = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(radarRowStart))
                + gpWindowManager->screenBitmap->GetPitch()));
            if (++yTwoThirds > 2)
                yTwoThirds = 0;
            if (yTwoThirds == 0) {
                radarRowStart = static_cast<unsigned short*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(radarRowStart))
                    + gpWindowManager->screenBitmap->GetPitch()));
            }
            break;
        case MAP_DIMENSION_EXTRA_LARGE:
            radarRowStart = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(radarRowStart))
                + gpWindowManager->screenBitmap->GetPitch()));
            break;
        }
        int z = origin.z;
        bool visible;

        for (x = ulX; x <= brX; x++) {
            currCell = map->cell(x, y, z);

            visible =
                !gbAllBlack
                && (playerBit & GetMapExtra(x, y, z)) && x >= 0
                && y >= 0 && x < MAP_WIDTH && y < MAP_HEIGHT;
            if (view_mines && currCell->type == MINE)
                visible = true;
            if (view_heros && currCell->type == HERO)
                visible = true;

            if (!(view_towns && currCell->type == TOWN) && !visible) {
                color = 0;
            } else {
                color = groundTileset[currCell->GroundSet]->GetPaletteColor(8);
                if (x == current_hero_x && y == current_hero_y) {
                    color = gGamePalette->Palette[64 + current_hero->playerOwner];
                } else if (currCell->type == HERO
                           && currCell->is_trigger) {
                    color = gGamePalette->Palette[64 +
                        gpGame->heroAllocInfo[currCell->extraInfo]];
                } else {
                    switch (currCell->get_map_object()) {
                    case TERRAIN_CACTUS:
                    case TERRAIN_CRATER:
                    case TERRAIN_DEAD_VEGETATION:
                    case TERRAIN_FROZEN_LAKE:
                    case TERRAIN_HILL:
                    case TERRAIN_LAKE:
                    case TERRAIN_LAVA_LAKE:
                    case TERRAIN_MANDRAKE:
                    case TERRAIN_MOUND:
                    case TERRAIN_MOUNTAIN:
                    case TERRAIN_OAK_TREE:
                    case TERRAIN_PINE_TREE:
                    case TERRAIN_SAND_DUNE:
                    case TERRAIN_SAND_PIT:
                    case TERRAIN_STALAGMITE:
                    case TERRAIN_STUMP:
                    case TERRAIN_TAR_PIT:
                    case TERRAIN_TREE:
                    case TERRAIN_VOLCANO:
                    case TERRAIN_WILLOW_TREE:
                    case TERRAIN_YUCCA_TREE:
                        if (!currCell->Passable)
                            color = groundTileset[currCell->GroundSet]
                                         ->GetPaletteColor(9);
                        break;
                    case TOWN:
                        if (!currCell->Passable || currCell->is_trigger) {
                            NewmapCell* trigger_cell = currCell->get_trigger_cell();
                            if (trigger_cell) {
                                int owner = gpGame->townPool[
                                    trigger_cell->get_map_extraInfo()].playerOwner;
                                color = gGamePalette->Palette[64 + owner];
                            }
                        }
                        break;
                    case LIGHTHOUSE:
                    case MINE:
                        if (!currCell->Passable || currCell->is_trigger) {
                            NewmapCell* trigger_cell = currCell->get_trigger_cell();
                            if (trigger_cell) {
                                int owner = gpGame->GetMine(
                                    trigger_cell->get_map_extraInfo())->playerOwner;
                                color = gGamePalette->Palette[64 + owner];
                            }
                        }
                        break;
                    case CREATURE_GENERATOR_1:
                    case CREATURE_GENERATOR_4:
                        if (!currCell->Passable || currCell->is_trigger) {
                            NewmapCell* trigger_cell = currCell->get_trigger_cell();
                            if (trigger_cell) {
                                int owner = gpGame->generatorPool[
                                    trigger_cell->get_map_extraInfo()].get_owner();
                                color = gGamePalette->Palette[64 + owner];
                            }
                        }
                        break;
                    case GARRISON:
                        if (!currCell->Passable || currCell->is_trigger) {
                            NewmapCell* trigger_cell = currCell->get_trigger_cell();
                            if (trigger_cell) {
                                int owner = gpGame->garrisonPool[
                                    trigger_cell->get_map_extraInfo()].playerOwner;
                                color = gGamePalette->Palette[64 + owner];
                            }
                        }
                        break;
                    case SHIPYARD:
                        if (!currCell->Passable || currCell->is_trigger) {
                            NewmapCell* trigger_cell = currCell->get_trigger_cell();
                            if (trigger_cell) {
                                unsigned long temp = trigger_cell->get_map_extraInfo();
                                ExtraInfoUnion cell_union;
                                cell_union.extraInfo = temp;
                                int owner = cell_union.shipyard_info.owner;
                                color = gGamePalette->Palette[64 + owner];
                            }
                        }
                        break;
                    }
                }
            }

            // The write side of the 4/3 stretch.
            switch (MAP_HEIGHT) {
            case MAP_DIMENSION_SMALL:
                curRadar[0] = color;
                curRadar[1] = color;
                curRadar[2] = color;
                curRadar[3] = color;
                curRadar[0x320] = color;
                curRadar[0x321] = color;
                curRadar[0x322] = color;
                curRadar[0x323] = color;
                curRadar[0x640] = color;
                curRadar[0x641] = color;
                curRadar[0x642] = color;
                curRadar[0x643] = color;
                curRadar[0x960] = color;
                curRadar[0x961] = color;
                curRadar[0x962] = color;
                curRadar[0x963] = color;
                curRadar += 4;
                break;
            case MAP_DIMENSION_MEDIUM:
                curRadar[0] = color;
                curRadar[1] = color;
                curRadar[0x320] = color;
                curRadar[0x321] = color;
                curRadar += 2;
                break;
            case MAP_DIMENSION_LARGE:
                if (xTwoThirds) {
                    if (yTwoThirds) {
                        curRadar[0] = color;
                        curRadar += 1;
                    } else {
                        curRadar[0] = color;
                        curRadar[0x320] = color;
                        curRadar += 1;
                    }
                } else {
                    if (yTwoThirds) {
                        curRadar[0] = color;
                        curRadar[1] = color;
                        curRadar += 2;
                    } else {
                        curRadar[0] = color;
                        curRadar[1] = color;
                        curRadar[0x320] = color;
                        curRadar[0x321] = color;
                        curRadar += 2;
                    }
                }
                if (++xTwoThirds > 2)
                    xTwoThirds = 0;
                break;
            case MAP_DIMENSION_EXTRA_LARGE:
                curRadar[0] = color;
                curRadar += 1;
                break;
            }
        }
    }

    // Radar-icon frame and the origin-to-screen scale. Retail quirk: in the
    // view-world arm a large map selects frame 10 at both the full and the
    // far scale, and no arm selects frame 8.
    int frame = -1;
    int bSkipMarkerDraw = 0;
    float fMultiplier;
    if (gbInViewWorld) {
        switch (MAP_HEIGHT) {
        case MAP_DIMENSION_SMALL:
            fMultiplier = 4.0f;
            if (giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FULL)
                frame = 13;
            else
                bSkipMarkerDraw = 1;
            break;
        case MAP_DIMENSION_MEDIUM:
            fMultiplier = 2.0f;
            if (giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FULL)
                frame = 11;
            else if (giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_MID)
                frame = 12;
            else if (giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FAR)
                bSkipMarkerDraw = 1;
            break;
        case MAP_DIMENSION_LARGE:
            fMultiplier = 1.33f;
            if (giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FULL)
                frame = 10;
            else if (giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_MID)
                frame = 9;
            else if (giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FAR)
                frame = 10;
            break;
        default:
            fMultiplier = 1.0f;
            if (giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FULL)
                frame = 5;
            else if (giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_MID)
                frame = 6;
            else if (giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FAR)
                frame = 7;
            break;
        }
    } else {
        switch (MAP_HEIGHT) {
        case MAP_DIMENSION_SMALL:
            frame = 4;
            fMultiplier = 4.0f;
            break;
        case MAP_DIMENSION_MEDIUM:
            frame = 3;
            fMultiplier = 2.0f;
            break;
        case MAP_DIMENSION_LARGE:
            frame = 2;
            fMultiplier = 1.33f;
            break;
        default:
            frame = 1;
            fMultiplier = 1.0f;
            break;
        }
    }

    int spr_x = origin.x < 0 ? -fMultiplier * origin.x : 0;
    int spr_y = origin.y < 0 ? -fMultiplier * origin.y : 0;

    CSprite* icons = radarIcons;
    int spr_w = icons->GetWidth() - spr_x;
    int spr_h = icons->GetHeight() - spr_y;

    int scr_x = origin.x < 0 ? radar_x : radar_x + origin.x * fMultiplier;
    int scr_y = origin.y < 0 ? radar_y : radar_y + origin.y * fMultiplier;

    if (icons->GetWidth() + scr_x > radar_x + radar_w)
        spr_w += radar_w - icons->GetWidth() - scr_x + radar_x;
    if (icons->GetHeight() + scr_y > radar_y + radar_h)
        spr_h += radar_h - icons->GetHeight() - scr_y + radar_y;
    if (spr_w < 0)
        spr_w = 0;
    if (spr_h < 0)
        spr_h = 0;

    if (!bSkipMarkerDraw)
        icons->DrawInterface(frame, spr_x, spr_y, spr_w, spr_h,
                             gpWindowManager->screenBitmap, scr_x, scr_y,
                             false);

    if (updateFlag)
        gpWindowManager->UpdateScreen(radar_x, radar_y, radar_w, radar_h);
}

void advManager::UpdateRadar(bool updateFlag, bool bPartialUpdate,
                             bool view_mines, bool view_heroes, bool view_towns)
{
    UpdateRadar(map_origin, updateFlag, bPartialUpdate, view_mines,
                view_heroes, view_towns);
}

// Generator owner/type initialization separately evaluates the vector
// subscript, unlike the named references in SetRolloverText. Its four masked
// terms accumulate into visited, as do the two temple terms and the lean-to
// result.

// Object names use the cell's type, not manually specialized case constants.

void advManager::QuickInfo(int cellX, int cellY, int z)
{
    unsigned long testFlag;
    int width;
    int visited;
    NewmapCell* testCell;
    playerData* player;
    long x;
    hero* currHero;
    long y;
    int iPlayer;
    char tempText[500];
    int playerBit;
    int height;
    int infolevel;

    currHero = NULL;

    player = gpGame->GetLocalPlayer();
    iPlayer = gpGame->GetLocalPlayerGamePos();
    playerBit = 1 << iPlayer;
    if (player->currHero != -1) {
        currHero = gpGame->GetHero(player->currHero);
    } else {
        currHero = NULL;
    }

    testCell = NULL;
    testFlag = 0;
    type_point map_point(map_origin.x + cellX,
                        map_origin.y + cellY, z);

    if (!map_point.is_valid()) {
        strcpy(gText, GameText->GetText(GENERAL_TEXT_MAP_BORDER));
    } else {
        testCell = GetCell(map_point);

        if (!(GetMapExtra(map_point) & playerBit)) {
            strcpy(gText, GameText->GetText(GENERAL_TEXT_QUICK_INFO_SHROUDED));
        } else {
            type_cell_adjuster adjuster;
            testCell = adjuster.get_trigger_cell(testCell, cellX, cellY);

            // LEAN_TO alone hangs its visit line off a leading SPACE: the
            // rollover's format, where every other arm here starts a new
            // paragraph.
            //
            // Retail quirk: the four per-player visit masks (DEAD_GUY,
            // LEAN_TO, MAGIC_SPRING, MYSTICAL_GARDEN) are read from
            // gpCurPlayer here, where SetRolloverText reads the local
            // player's; `player` serves only the current-hero lookup.

            // Known-object text precedes per-hero visited text. Both stay
            // inside the trigger guard.

            switch (testCell->type) {
            case NOTHING:
            case ANCHOR_POINT:
            case EVENT:
            case HOLY_GRAIL: {
                std::string result;
                TAdventureObjectType special =
                    testCell->get_special_terrain();
                if (special == NOTHING)
                    result = gTerrainNames[testCell->GroundSet];
                else
                    result =
                        gQuickViewText[special];

                if (testCell->is_diggable()) {
                    result += '\n';
                    result +=
                        GameText->GetText(GENERAL_TEXT_QUICK_INFO_DIGGABLE);
                }
                strcpy(gText, result.c_str());
                break;
            }
            case ARENA: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (currHero) {
                        visited = currHero->ArenaFlags
                            & (1UL << testCell->item_id.id);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case BORDER_GUARD:
            case BORDER_GATE: {
                sprintf(gText, "%s %s",
                    gBorderGuardColors[testCell->objectIndex],
                    gQuickViewText[testCell->type]);
                break;
            }
            case BORDER_TENT: {
                sprintf(gText, "%s %s",
                    gBorderGuardColors[testCell->objectIndex],
                    gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    visited = gpGame->GuardFlags[
                        testCell->objectIndex] & playerBit;
                    if (visited) {
                        sprintf(tempText,
                                "\n\n%s",
                                GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                    } else {
                        sprintf(tempText,
                                "\n\n%s",
                                GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                    }
                    strcat(gText, tempText);
                }
                break;
            }
            case BUOY: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(BuoyInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[BuoyInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = currHero->flags & hero::HERO_FLAG_VISITED_BUOY;
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case CLOVER_FIELD: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(CloverFieldInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[CloverFieldInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_CLOVER_FIELD);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case CREATURE_BANK:
                get_creature_bank_help_text(
                    gText, testCell, type_creature_bank_type(testCell->objectIndex), giCurWatchPlayer,
                    "\n", true);
                break;
            case CREATURE_GENERATOR_1: {
                int owner = gpGame->generatorPool[testCell->extraInfo].get_owner();
                int type = gpGame->generatorPool[testCell->extraInfo].genType;
                if (owner != -1) {
                    sprintf(gText, "%s\n\n%s",
                        gCreatureGenerator1Names[type],
                        gOwnedByColor[owner]);
                } else {
                    strcpy(gText,
                        gCreatureGenerator1Names[type]);
                }
                break;
            }
            case CREATURE_GENERATOR_4: {
                int owner = gpGame->generatorPool[testCell->extraInfo].get_owner();
                int type = gpGame->generatorPool[testCell->extraInfo].genType;
                if (owner != -1) {
                    sprintf(gText, "%s\n\n%s",
                        gCreatureGenerator4Names[type],
                        gOwnedByColor[owner]);
                } else {
                    strcpy(gText,
                        gCreatureGenerator4Names[type]);
                }
                break;
            }
            case DEAD_GUY: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (currHero) {
                        visited = (gpCurPlayer->DeadGuyFlags
                            & (1UL << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case DEFENSE_TOWER: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(DefenseTowerInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[DefenseTowerInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->DefenseTowerFlags
                            & (1UL << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case DERELICT_SHIP:
                get_creature_bank_help_text(
                    gText, testCell, const_derelict_bank,
                    giCurWatchPlayer, "\n\n", true);
                break;
            case SEPULCHER:
                get_creature_bank_help_text(
                    gText, testCell, const_sepulcher_bank,
                    giCurWatchPlayer, "\n\n", true);
                break;
            case SHIPWRECK:
                get_creature_bank_help_text(
                    gText, testCell, const_shipwreck_bank,
                    giCurWatchPlayer, "\n\n", true);
                break;
            case DRAGON_CITY:
                get_creature_bank_help_text(
                    gText, testCell, const_dragon_bank,
                    giCurWatchPlayer, "\n\n", true);
                break;
            case QUEST_GUARD: {
                TQuestGuard& thisGuard =
                    map->m_questGuardList[testCell->extraInfo];
                strcpy(gText,
                       thisGuard.getQuickInfoText(giCurWatchPlayer).c_str());
                break;
            }
            case FAERIE_RING: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(FaerieRingInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[FaerieRingInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_FAERIE_RING);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case FOUNTAIN_OF_FORTUNE: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(FountainOfFortuneInfo, iPlayer);
                    if (testCell->PlayerKnowsCell(giCurWatchPlayer)) {
                        sprintf(tempText,
                                "\n%s",
                            gExtraInfoText[FountainOfFortuneInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited =
                            (currHero->flags
                             & hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1)
                            + (currHero->flags
                               & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1)
                            + (currHero->flags
                               & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2)
                            + (currHero->flags
                               & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case FOUNTAIN_OF_YOUTH: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(FountainOfYouthInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[FountainOfYouthInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case GARDEN_OF_REVELATION: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(GardenOfRevelationInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[GardenOfRevelationInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->GardenOfRevelationFlags
                            & (1UL << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case HILL_FORT: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(HillFortInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[HillFortInfo]);
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case HERO:
                set_hero_help(gText, testCell);
                break;
            case IDOL_OF_FORTUNE: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(IdolOfFortuneInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[IdolOfFortuneInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags
                                   & hero::HERO_FLAG_IDOL_MORALE)
                            + (currHero->flags & hero::HERO_FLAG_IDOL_LUCK);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case LEAN_TO: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (currHero) {
                        visited = gpCurPlayer->LeanToFlags
                            & (1UL << testCell->item_id.id);
                        if (visited) {
                            sprintf(tempText,
                                    " %s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    " %s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case LIBRARY: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(LibraryInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[LibraryInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->LibraryFlags
                            & (1UL << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case LIGHTHOUSE: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (gpGame->GetMine(testCell->extraInfo)->playerOwner
                        != -1) {
                        sprintf(tempText,
                                "\n\n%s",
                                gOwnedByColor[gpGame->GetMine(
                                    testCell->extraInfo)->playerOwner]);
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MAGIC_SCHOOL: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(MagicSchoolInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[MagicSchoolInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->MagicSchoolFlags
                            & (1UL << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MAGIC_SPRING: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(MagicSpringInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[MagicSpringInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = gpCurPlayer->MagicSpringFlags
                            & (1UL << testCell->item_id.id);
                        if (visited && !testCell->MagicSpringIsFull()) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MAGIC_WELL: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(MagicWellInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[MagicWellInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_MAGIC_WELL);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MERC_CAMP: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(MercCampInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[MercCampInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->MercCampFlags
                            & (1UL << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MERMAID: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(MermaidInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[MermaidInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_MERMAID);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MINE: {
                getMineHelpText(gText, testCell, iPlayer, "\n", true);
                break;
            }
            case MYSTICAL_GARDEN: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    visited = gpCurPlayer->MysticalGardenFlags
                        & (1UL << testCell->GetItemId());
                    if (visited && !testCell->GardenIsFull()) {
                        sprintf(tempText,
                                "\n\n%s",
                                GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                    } else {
                        sprintf(tempText,
                                "\n\n%s",
                                GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                    }
                    strcat(gText, tempText);
                }
                break;
            }
            case OASIS: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(OasisInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[OasisInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_OASIS);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case OBELISK: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    visited = gpGame->obeliskPool[testCell->extraInfo]
                        & playerBit;
                    if (visited) {
                        sprintf(tempText,
                                "\n\n%s",
                                GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                    } else {
                        sprintf(tempText,
                                "\n\n%s",
                                GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                    }
                    strcat(gText, tempText);
                }
                break;
            }
            case POWER_SCHOOL: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(PowerSchoolInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[PowerSchoolInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->PowerSchoolFlags
                            & (1UL << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case PYRAMID:
                set_pyramid_help(gText, testCell, currHero, "\n\n");
                break;
            case RALLY_FLAG: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(RallyFlagInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[RallyFlagInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_RALLY_FLAG);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case RESOURCE: {
                strcpy(gText, gResourceNames[testCell->objectIndex]);
                break;
            }
            case SEER: {
                const TSeerHut& thisHut = map->SeerHutList[testCell->extraInfo];
                strcpy(gText,
                       thisHut.getQuickInfoText(iPlayer).c_str());
                break;
            }
            case SHRINE1:
                SetShrineHelpText(gText, currHero, testCell, Shrine1Info,
                                  "\n", "\n\n");
                break;
            case SHRINE2:
                SetShrineHelpText(gText, currHero, testCell, Shrine2Info,
                                  "\n", "\n\n");
                break;
            case SHRINE3:
                SetShrineHelpText(gText, currHero, testCell, Shrine3Info,
                                  "\n", "\n\n");
                break;
            case SIREN: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_SIRENS);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case STABLES: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_STABLES);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case TEMPLE: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(TempleInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[TempleInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags
                                   & hero::HERO_FLAG_VISITED_TEMPLE)
                            + (currHero->flags
                               & hero::HERO_FLAG_TEMPLE_SUNDAY);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case TRAINING_GROUNDS: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(TrainingGroundsInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[TrainingGroundsInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->TrainingGroundFlags
                            & (1UL << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case TREE_OF_KNOWLEDGE:
                SetTreeHelpText(gText, currHero, testCell,
                                "\n", "\n\n");
                break;
            case UNIVERSITY: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(UniversityInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[UniversityInfo]);
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case WAGON:
                set_wagon_help_text(gText, testCell, "\n\n");
                break;
            case WAR_SCHOOL: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(WarSchoolInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[WarSchoolInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->WarSchoolFlags
                            & (1UL << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case WARRIOR_TOMB:
                set_tomb_help_text(gText, testCell, "\n\n");
                break;
            case WATER_WHEEL:
                set_water_wheel_help_text(gText, testCell, "\n\n");
                break;
            case WATERING_HOLE: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(WateringHoleInfo, iPlayer);
                    if (infolevel) {
                        sprintf(tempText,
                                "\n%s",
                                gExtraInfoText[WateringHoleInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_WATERING_HOLE);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    GameText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case WINDMILL:
                set_windmill_help_text(gText, testCell, "\n\n");
                break;
            case WITCH_HUT:
                set_witch_hut_help_text(gText, currHero, testCell,
                                        "\n", "\n\n");
                break;
            default: {
                strcpy(gText, gQuickViewText[testCell->type]);
                break;
            }
            }
        }
    }

    if (giDebugLevel > 0) {
        // 100, NOT 128, by the same frame reading.
        char debugText[100];
        sprintf(debugText, "\n\nX: %3d - Y: %3d - Z: %3d",
            map_point.x, map_point.y, map_point.z);
        strcat(gText, debugText);
    }

    get_quickview_size(gText, &width, &height);

    x = cellX * 32;
    y = cellY * 32;
    if (x < ADVENTURE_VIEW_LEFT)
        x = ADVENTURE_VIEW_LEFT;
    if (y < ADVENTURE_VIEW_TOP)
        y = ADVENTURE_VIEW_TOP;
    if (x + width > ADVENTURE_VIEW_RIGHT) {
        x = ADVENTURE_VIEW_RIGHT - width;
    }
    if (y + height > ADVENTURE_VIEW_BOTTOM) {
        y = ADVENTURE_VIEW_BOTTOM - height;
    }

    NormalDialog(gText, NORMAL_DIALOG_POPUP, x, y, -1, 0, -1, 0, -1, 0, -1,
                 0);
}

void advManager::ClearBottomView()
{
    advWindow->ClearBottomView();
    CurrentBottomView = BVTYPE_NONE;
}

void advManager::OverrideBottomView(advManager::EBottomViewType view, int time)
{
    BottomViewOverride = view;
    if (view != BVTYPE_NONE && view != BVTYPE_HOLD) {
        if (time < 0) {
            switch (view) {
            case BVTYPE_RESOURCE_MESSAGE:
                time = 5000;
                break;
            case BVTYPE_NEW_TURN:
                time = 3000;
                break;
            case BVTYPE_KINGDOM:
                time = 3000;
                break;
            case BVTYPE_HERO:
                time = 3000;
                break;
            case BVTYPE_TOWN:
                time = 3000;
                break;
            case BVTYPE_ENEMY_TURN:
                break;
            }
        }
        BottomViewOverrideEndTime = GameTime::Get() + time;
    }
}

void advManager::UpdBottomView(bool force_update, bool bDrawWindow, bool bUpdate)
{
    if (BottomViewOverride == BVTYPE_HOLD)
        return;

    unsigned long deadline = BottomViewOverrideEndTime;
    if (GameTime::IsPast(deadline))
        BottomViewOverride = BVTYPE_NONE;

    int bChanged = 0;
    if (BottomViewOverride != BVTYPE_NONE) {
        switch (BottomViewOverride) {
        case BVTYPE_NEW_TURN:
            bChanged = UpdBottomViewNewTurn(force_update);
            break;
        case BVTYPE_KINGDOM:
            bChanged = UpdBottomViewKingdom(force_update);
            break;
        case BVTYPE_RESOURCE_MESSAGE:
            bChanged = UpdBottomViewResMsg(force_update);
            break;
        case BVTYPE_MESSAGE:
            bChanged = UpdBottomViewMessage(force_update);
            break;
        case BVTYPE_HERO:
            bChanged = UpdBottomViewHero(force_update);
            break;
        case BVTYPE_TOWN:
            bChanged = UpdBottomViewTown(force_update);
            break;
        }
    } else if (gpCurPlayer->IsLocalHuman() && !gbAllBlack) {
        if (gpGame->GetCurrHeroId() != -1)
            bChanged = UpdBottomViewHero(force_update);
        else if (gpGame->GetCurrTownId() != -1)
            bChanged = UpdBottomViewTown(force_update);
        else
            bChanged = UpdBottomViewNewTurn(force_update);
    } else {
        bChanged = UpdBottomViewEnemyTurn(force_update);
    }

    if (bChanged && bDrawWindow)
        advWindow->draw_bottom_view(bUpdate != 0);
}

bool advManager::UpdBottomViewEnemyTurn(bool force_update)
{
    bool bChanged = false;

    if (CurrentBottomView != BVTYPE_ENEMY_TURN) {
        bChanged = true;
        ClearBottomView();
        CurrentBottomView = BVTYPE_ENEMY_TURN;
        advWindow->set_bottom_view(new TBottomViewEnemyTurn(advWindow));
    }

    return bChanged;
}

bool advManager::UpdBottomViewNewTurn(bool force_update)
{
    if (!force_update && CurrentBottomView == BVTYPE_NEW_TURN) {
        advWindow->animate_bottom_view(false);
        return false;
    }

    ClearBottomView();
    CurrentBottomView = BVTYPE_NEW_TURN;
    advWindow->set_bottom_view(new TBottomViewNewTurn(advWindow));
    advWindow->UpdateResourceDisplay(true, true);
    return true;
}

void advManager::BVResMsg(const char* cMsg, int iResType, int iResQty)
{
    BottomViewResource = iResType;
    BottomViewResourceQty = iResQty;
    BottomViewText = cMsg;
    OverrideBottomView(BVTYPE_RESOURCE_MESSAGE, -1);
    gpAdvManager->UpdBottomView(true, true, true);
    advWindow->UpdateResourceDisplay(true, true);
}

bool advManager::UpdBottomViewResMsg(bool force_update)
{
    if (!force_update && CurrentBottomView == BVTYPE_RESOURCE_MESSAGE)
        return false;

    ClearBottomView();
    CurrentBottomView = BVTYPE_RESOURCE_MESSAGE;
    advWindow->set_bottom_view(new TBottomViewResourceMessage(
        advWindow, BottomViewResource, BottomViewResourceQty,
        &BottomViewText));
    return true;
}

void advManager::BVMessage(const char* cMsg)
{
    BottomViewText = cMsg;
    OverrideBottomView(BVTYPE_MESSAGE, -1);
    gpAdvManager->UpdBottomView(true, true, true);
}

bool advManager::UpdBottomViewMessage(bool force_update)
{
    if (!force_update && CurrentBottomView == BVTYPE_MESSAGE)
        return false;

    ClearBottomView();
    CurrentBottomView = BVTYPE_MESSAGE;
    advWindow->set_bottom_view(
        new TBottomViewMessage(advWindow, &BottomViewText));
    return true;
}

bool advManager::UpdBottomViewKingdom(bool force_update)
{
    if (!force_update && CurrentBottomView == BVTYPE_KINGDOM)
        return false;

    ClearBottomView();
    CurrentBottomView = BVTYPE_KINGDOM;
    advWindow->set_bottom_view(new TBottomViewKingdom(advWindow));
    advWindow->UpdateResourceDisplay(true, true);
    return true;
}

bool advManager::UpdBottomViewHero(bool force_update)
{
    if (!force_update && CurrentBottomView == BVTYPE_HERO)
        return false;

    ClearBottomView();
    CurrentBottomView = BVTYPE_HERO;
    advWindow->set_bottom_view(new TBottomViewHero(advWindow));
    return true;
}

bool advManager::UpdBottomViewTown(bool force_update)
{
    if (!force_update && CurrentBottomView == BVTYPE_TOWN)
        return false;

    ClearBottomView();
    CurrentBottomView = BVTYPE_TOWN;
    advWindow->set_bottom_view(new TBottomViewTown(advWindow));
    return true;
}

// Native get_identify_level records TSkillMastery result, const
// playerData&, long i and hero* const this_hero.
static TSkillMastery get_identify_level(type_point point)
{
    TSkillMastery result = eMasteryInvalid;
    const playerData& player = gpGame->player[giCurWatchPlayer];

    for (long i = 0; i < player.numHeroes; i++) {
        hero* const this_hero = gpGame->GetHero(player.heroes[i]);
        if (this_hero->getIdentifyLevel() > result
            && this_hero->IsInIdentifyRange(point))
            result = this_hero->getIdentifyLevel();
    }
    return result;
}

void advManager::HeroQuickView(int heroId, int x, int y,
                               bool display_drop_shadow)
{
    hero* thisHero = gpGame->GetHero(heroId);
    type_point heroPoint = thisHero->get_location();

    TSkillMastery identify_level = get_identify_level(heroPoint);

    TQuickHeroWindow::TViewLevel view_level;
    if (gpGame->OnSameTeam(thisHero->playerOwner, gpGame->GetLocalPlayerGamePos())
        || identify_level >= eMasteryAdvanced || DebugViewAll)
        view_level = TQuickHeroWindow::ViewAll;
    else
        view_level = TQuickHeroWindow::ViewSome;

    TQuickHeroWindow infowin(thisHero, view_level);
    infowin.x = limit(infowin.width / 2, x,
                     WINDOW_SCREEN_WIDTH - 1 - infowin.width / 2)
               - infowin.width / 2;
    infowin.y = limit(infowin.height / 2, y,
                     WINDOW_SCREEN_HEIGHT - 1 - infowin.height / 2)
               - infowin.height / 2;
    if (!display_drop_shadow)
        infowin.type &= ~heroWindow::DROP_SHADOW;
    infowin.QuickWindowWait();
}

const char* GetBuildingName(int townType, int buildingId);

void advManager::TownQuickView(int townId, int x, int y,
                               bool display_drop_shadow)
{
    if (townId == -1)
        return;

    int iPlayer = gpGame->GetLocalPlayerGamePos();
    town* const thisTown = gpGame->GetTown(townId);
    TSkillMastery identify_level = get_identify_level(thisTown->get_location());

    if (DebugViewAll && thisTown->playerOwner != giCurPlayer) {
        std::string msg;
        playerData& enemy_player = gpGame->player[thisTown->playerOwner];
        bool first = true;

        msg = thisTown->cName;
        msg += "\n\n";
        if (thisTown->garrisonHero >= 0) {
            const hero* this_hero = gpGame->GetHero(thisTown->garrisonHero);
            msg += this_hero->name;
            first = false;
        }

        long i;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (thisTown->get_army().armies[i] != eCreatureNone) {
                if (!first)
                    msg += ", ";
                first = false;
                msg += format_string(
                    "%i %s", thisTown->get_army().numTroops[i],
                    GetArmyName(thisTown->get_army().armies[i],
                                thisTown->get_army().numTroops[i]));
            }
        }

        if (!first)
            msg += "\n\n";
        first = true;
        for (i = 0; i < MAX_BUILDING_TYPE; i++) {
            type_building_id building = type_building_id(i);
            if (thisTown->HasBuilding(building, false)
                    && thisTown->is_legal_building(building)) {
                if (!first)
                    msg += ", ";
                first = false;
                msg += GetBuildingName(thisTown->townType, building);
            }
        }

        msg += "\n\n";
        for (i = 0; i < NUM_RESOURCES; i++) {
            if (i > 0)
                msg += ", ";
            msg += format_string(
                "%i %s", enemy_player.resources[i], gResourceNames[i]);
        }

        msg += "\n\nIncome:\n";
        first = true;
        gpGame->calculate_production();
        for (i = 0; i < NUM_RESOURCES; i++) {
            if (enemy_player.ai.turnProductionResource[i] > 0) {
                if (!first)
                    msg += ", ";
                first = false;
                msg += format_string(
                    "%i %s", enemy_player.ai.turnProductionResource[i],
                    gResourceNames[i]);
            }
        }

        NormalDialog(msg.c_str(), NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        return;
    }

    TQuickTownWindow::TViewLevel view_level;
    if (gpGame->OnSameTeam(thisTown->playerOwner, iPlayer)
        || identify_level == eMasteryExpert)
        view_level = TQuickTownWindow::ViewAll;
    else if (gpGame->GetNumThievesGuilds(iPlayer) >= 2)
        view_level = TQuickTownWindow::ViewArmySizes;
    else
        view_level = gpGame->GetNumThievesGuilds(iPlayer) >= 1
                    ? TQuickTownWindow::ViewArmyTypes
                    : TQuickTownWindow::ViewNone;

    TQuickTownWindow infowin(thisTown, view_level);
    infowin.x = limit(infowin.width / 2, x,
                     WINDOW_SCREEN_WIDTH - 1 - infowin.width / 2)
               - infowin.width / 2;
    infowin.y = limit(infowin.height / 2, y,
                     WINDOW_SCREEN_HEIGHT - 1 - infowin.height / 2)
               - infowin.height / 2;
    if (!display_drop_shadow)
        infowin.type &= ~heroWindow::DROP_SHADOW;
    infowin.QuickWindowWait();
}

void advManager::garrison_quick_view(int id, int x, int y)
{
    if (id == -1)
        return;

    garrison* const this_garrison = gpGame->GetGarrison(id);
    type_point location(this_garrison->mapX, this_garrison->mapY,
                     this_garrison->mapZ);

    TSkillMastery identify_level = TSkillMastery(get_identify_level(location));

    TQuickTownWindow::TViewLevel view_level;
    if (gpGame->OnSameTeam(this_garrison->playerOwner, giCurWatchPlayer)
        || DebugViewAll)
        identify_level = eMasteryExpert;
    if (identify_level == eMasteryExpert)
        view_level = TQuickTownWindow::ViewAll;
    else if (gpGame->GetNumThievesGuilds(giCurWatchPlayer) >= 2)
        view_level = TQuickTownWindow::ViewArmySizes;
    else if (gpGame->GetNumThievesGuilds(giCurWatchPlayer) >= 1)
        view_level = TQuickTownWindow::ViewArmyTypes;
    else
        view_level = TQuickTownWindow::ViewNone;

    TQuickTownWindow garrison_window(this_garrison, view_level);
    garrison_window.center(x, y);
    garrison_window.QuickWindowWait();
}

// The strength appraisal, declared file-locally.
long AI_approximate_strength(const hero* current_hero);

void advManager::MonsterQuickView(const NewmapCell* cell, int cellx, int celly)
{
    const int count = cell->extraInfo & 0xfff;
    TCreatureType id;
    id = TCreatureType(cell->objectIndex);

    playerData* player = gpGame->GetLocalPlayer();
    gpGame->GetLocalPlayerGamePos();

    TQuickCreatureWindow* infowin;
    bool showDetails = false;
    hero* const currHero = gpGame->GetHero(player->currHero);
    if (currHero) {
        // The cell position is a temporary argument. A named point lives to
        // the end of the block and keeps its own stack home.
        bool is_in_identify_range = currHero->IsInIdentifyRange(
            type_point(map_origin.x + cellx, map_origin.y + celly,
                       map_origin.z));
        if ((is_in_identify_range
             && currHero->getIdentifyLevel() != eMasteryInvalid)
            || DebugViewAll) {
            int like_modifier = get_like_modifier(currHero, id);
            const int diplomacy = currHero->get_secondary_skill(eSecSkillDiplomacy);
            const float fStrengthRatio =
                static_cast<float>(AI_approximate_strength(currHero))
                / static_cast<float>(akCreatureTypeTraits[id].AI_value
                                     * count);
            int force_modifier = get_force_modifier(fStrengthRatio);
            TQuickCreatureWindow::TDisposition disposition =
                static_cast<TQuickCreatureWindow::TDisposition>(
                    static_cast<long>(cell->extraInfo << 15) >> 27);

            TQuickCreatureWindow::TDisposition mood;
            if (disposition > force_modifier + diplomacy + like_modifier)
                mood = TQuickCreatureWindow::Attack;
            else if (disposition <= diplomacy + like_modifier + 1)
                mood = TQuickCreatureWindow::Join;
            else if (disposition <= like_modifier + 2 * diplomacy + 1)
                mood = TQuickCreatureWindow::JoinPrice;
            else if ((cell->extraInfo & 0x20000)
                     || disposition == force_modifier + diplomacy + like_modifier)
                mood = TQuickCreatureWindow::Attack;
            else
                mood = TQuickCreatureWindow::Flee;

            int cost = akCreatureTypeTraits[id].cost[GOLD] * count;
            infowin = new TQuickCreatureWindow(
                TQuickCreatureWindow::ViewAll, id, count, mood, cost);
            showDetails = true;
        }
    }
    if (!showDetails) {
        infowin = new TQuickCreatureWindow(TQuickCreatureWindow::ViewNone, id,
                                          count, TQuickCreatureWindow::Flee, 0);
    }
    infowin->x = limit(infowin->width / 2, cellx * 32,
                      WINDOW_SCREEN_WIDTH - 1 - infowin->width / 2)
                - infowin->width / 2;
    infowin->y = limit(infowin->height / 2, celly * 32,
                      WINDOW_SCREEN_HEIGHT - 1 - infowin->height / 2)
                - infowin->height / 2;
    infowin->QuickWindowWait();
    if (infowin)
        delete infowin;
}

void advManager::RedrawAdvScreen(bool bUpdate, bool bForceSaveBorder)
{
    const int player_id = gpGame->GetLocalPlayerGamePos();
    Bitmap816* const bmp = ResourceManager::GetBitmap816("AdvMap.pcx");

    if (bmp) {
        SetPlayerPaletteColors(bmp->GetPalette().Palette, player_id);
        bmp->Draw(0, 0, bmp->GetWidth(), bmp->GetHeight(),
                  gpWindowManager->screenBitmap, 0, 0, false);
        ResourceManager::Dispose(bmp);
        bHeroLogoShowing = 0;
    }

    advWindow->UpdateButtons(false, false);
    advWindow->UpdateHeroLocators(-1, false, false);
    advWindow->UpdateTownLocators(-1, false, false);
    advWindow->UpdateQuestLogButton(false);
    UpdBottomView(true, false, false);
    advWindow->UpdateResourceDisplay(true, false);
    advWindow->DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                            heroWindow::MAX_WIDGET_ID);
    advWindow->HighlightLocators(false);
    CompleteDraw(false);
    UpdateRadar(false, true, false, false, false);

    if (bUpdate)
        gpWindowManager->UpdateScreen();
}

void advManager::DeactivateCurrTown(bool waitingPlayer)
{
    if (waitingPlayer)
        gpGame->GetLocalPlayer()->currTown = -1;
    else
        gpCurPlayer->currTown = -1;
}

void advManager::DeactivateCurrHero(bool waitingPlayer)
{
    DemobilizeCurrHero(waitingPlayer, false);
    if (waitingPlayer)
        gpGame->GetLocalPlayer()->currHero = -1;
    else
        gpCurPlayer->currHero = -1;
}

void advManager::MobilizeCurrHero(int bInMove, bool waitingPlayer, bool draw_changes)
{
    playerData* player = gpCurPlayer;

    if (waitingPlayer)
        player = gpGame->GetLocalPlayer();
    else if (bCurHeroMobile)
        return;

    if (player->currHero == -1) {
        int hID = player->NextHero();
        int tID = player->NextTown();

        if (hID != -1)
            SetHeroContext(hID, bInMove, waitingPlayer, draw_changes);
        else if (tID != -1)
            SetTownContext(tID, waitingPlayer, draw_changes);
    } else {
        SetHeroContext(player->currHero, bInMove, waitingPlayer,
                       draw_changes);
    }
}

void advManager::DemobilizeCurrHero(bool waitingPlayer,
                                    bool draw_changes)
{
    if (waitingPlayer)
        return;
    if (!gpCurPlayer)
        return;
    if (gpGame->GetCurrHeroId() == -1)
        return;
    if (!bCurHeroMobile)
        return;

    bCurHeroMobile = false;
    hero* curr = gpGame->GetCurrHero();
    StopCursor(true);
    curr->obscure_cell();

    type_point point = curr->get_location();
    NewmapCell* cell = GetCell(point);

    curr->facing = cursorDirection;
    cursorVisible = false;

    if (!gbInViewWorld && draw_changes && bShowIt) {
        CompleteDraw(false);
        UpdateScreen(0, 0);
    }
}

// Makes a town the adventure view's subject: drop any mobile hero, clear
// the current-hero slot, centre the radar on the town and repoint the
// locator strip, the spell/sleep buttons and the ambient music at it.
// RedrawAdvScreen is reached through the gpAdvManager global, not `this`.
void advManager::SetTownContext(int townId, bool waitingPlayer, bool update)
{
    DeactivateCurrHero(waitingPlayer);

    playerData* player = gpCurPlayer;
    if (waitingPlayer)
        player = gpGame->GetLocalPlayer();
    player->currTown = townId;

    town* curr = gpGame->GetTown(player->currTown);
    map_origin.x = curr->mapX - HERO_VIEW_TILE_X;
    map_origin.y = curr->mapY - HERO_VIEW_TILE_Y;
    map_origin.z = curr->mapZ;

    advWindow->SetElevationToggleImage(map_origin.z);

    int found = 0;
    int i;
    for (i = 0; i < player->numTowns; i++) {
        if (player->towns[i] == townId)
            found = i;
    }

    if (waitingPlayer || gpCurPlayer->IsLocalHuman()) {
        advWindow->UpdateTownLocators(found, true, false);
        advWindow->UpdateHeroLocators(-1, true, false);
        advWindow->UpdateSpellButton(NULL);
        advWindow->UpdateSleepButton(NULL);
    }

    HideRoute(0, 0, 1);

    gpAdvManager->RedrawAdvScreen(update, false);

    type_point point = get_map_center();
    SetEnvironmentOrigin(point, 1);

    point = curr->get_location();

    int ground = GetCell(point)->GroundSet;
    if (ground != lastTerrain) {
        lastTerrain = ground;
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[ground]);
    }

    gpInputManager->ForceMouseMove();
    lastHoverX = 0;
}

// Makes a hero the acting one: drops the old town and hero selection,
// recentres the view on the new hero, refreshes the whole button strip and
// reseeds his route. Its callers (the select and key handlers, DoAdvCommand
// and MobilizeCurrHero) fix the parameter roles.
void advManager::SetHeroContext(int heroId, int bInMove, bool waitingPlayer, bool draw_changes)
{
    if (heroId == -1)
        return;

    DeactivateCurrTown(waitingPlayer);
    if (!waitingPlayer && draw_changes)
        HideRoute(0, 0, 1);
    DeactivateCurrHero(waitingPlayer);

    playerData* player = gpCurPlayer;
    if (waitingPlayer)
        player = gpGame->GetLocalPlayer();
    else
        bCurHeroMobile = true;

    player->currHero = heroId;

    hero* curr = gpGame->GetHero(player->currHero);
    NewmapCell* cell = GetCell(curr->get_location());

    if (!waitingPlayer) {
        cursorType = (curr->flags & hero::HERO_FLAG_IN_BOAT)
                           ? BOAT
                           : HERO;
        cursorDirection = curr->facing;
        cursorSequence = curr->GetStandSequence();
        cursorFrameCount = 0;
        if (gbRemoteOn && !gbFollowPlayerMode && !gbInReplay) {
            if (gpCurPlayer->IsHuman()) {
                if (!gpCurPlayer->IsLocalHuman())
                    return;
            } else if (!gbGoSolo) {
                if (!gpGame->IsLastHuman(gpGame->GetLocalPlayerGamePos()))
                    return;
            }
        }
        curr->restore_cell();
    }

    unsigned char screen_redrawn = 0;
    if ((player->IsLocalHuman() || !gConfig.BlackoutComputer)
        && MapExtraPosAndAdjacentsSet(curr->mapX, curr->mapY, curr->mapZ,
                                      giCurWatchPlayerBit)) {
        if (draw_changes)
            bShowIt = 1;
        if (!waitingPlayer && draw_changes)
            cursorVisible = true;
        map_origin.x = curr->mapX - HERO_VIEW_TILE_X;
        map_origin.y = curr->mapY - HERO_VIEW_TILE_Y;
        map_origin.z = curr->mapZ;
        if (advWindow->SetElevationToggleImage(map_origin.z))
            gpAdvManager->RedrawAdvScreen(false, false);
    }

    int found = player->FindHero(heroId);
    if (found == -1)
        found = 0;

    if (waitingPlayer
        || (draw_changes && gpCurPlayer->IsLocalHuman()
            && !gbInReplay)) {
        advWindow->UpdateHeroLocators(found, draw_changes, false);
        advWindow->UpdateTownLocators(-1, draw_changes, false);
        advWindow->UpdateSpellButton(curr);
        advWindow->SetSleepImage(curr->IsSleeping);
        advWindow->UpdateSleepButton(curr);
        advWindow->UpdateResourceDisplay(true, false);
        advWindow->DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                                heroWindow::MAX_WIDGET_ID);
    }

    if (draw_changes && !bInMove
        && (status == STATUS_ACTIVE || gpCurPlayer->IsLocalHuman())) {
        Reseed(0, 0);
        if (curr->targetX >= 0) {
            type_point routeTarget = curr->get_target();
            SeedTo(routeTarget);
        }
        ShowRoute(0, 0, 1);
    }

    if (player->IsLocalHuman() && draw_changes && !gbInReplay)
        UpdBottomView(true, true, false);

    if (gpCurPlayer->IsLocalHuman())
        cursorVisible = true;

    if (draw_changes && bShowIt) {
        UpdateRadar(false, true, false, false, false);
        CompleteDraw(false);
        gpWindowManager->UpdateScreen();
    }

    type_point viewCentre = get_map_center();
    SetEnvironmentOrigin(viewCentre, 1);

    if (cell->GroundSet != lastTerrain && draw_changes) {
        lastTerrain = cell->GroundSet;
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
    }

    if (!bHeroMoving && draw_changes) {
        gpInputManager->ForceMouseMove();
        lastHoverX = 0;
    }
}

bool SaveGame(bool bCampaignWinMode)
{
    bool bReturn = false;
    int iHumans = 0;
    if (!bCampaignWinMode) {
        gpAdvManager->DisableButtons();
        for (int i = 0; i < kNumPlayers; i++) {
            if (!gpGame->playerDead[i] && gpGame->IsHuman(i))
                iHumans++;
        }
    }
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    if (gbInCampaign)
        sprintf(suffix,
                ".CGM");
    else
        sprintf(suffix,
                ".GM%d",
                iHumans);

    {
        TSingleSelectionWindow single_selection_window(SINGLE_SELECTION_SAVE_GAME);
        single_selection_window.DoModal(false);
    }

    if (!bCampaignWinMode)
        gpAdvManager->RedrawAdvScreen(true, false);

    if (strlen(saved_game_filename) != 0) {
        strcat(saved_game_filename, suffix);
        bFreshSave = 1;
        int curPlayerSave = giCurPlayer;
        if (gbRemoteOn) {
            int pos = gpGame->GetLocalPlayerGamePos();
            giCurPlayer = pos;
            gpCurPlayer = &gpGame->player[pos];
            giCurPlayerBit = 1 << pos;
        }
        CHourGlass hourGlass(true);
        bReturn = gpGame->SaveGame(saved_game_filename, gpGame->is_tutorial,
                                  bCampaignWinMode, true, false);
        hourGlass.Stop();
        if (gbRemoteOn) {
            giCurPlayer = curPlayerSave;
            gpCurPlayer = &gpGame->player[curPlayerSave];
            giCurPlayerBit = 1 << curPlayerSave;
        }
        if (bReturn) {
            strtok(saved_game_filename,
                   ".");
            char tempText[100];
            sprintf(tempText, GameText->GetText(GENERAL_TEXT_GAME_SAVED_FORMAT), saved_game_filename);
            NormalDialog(tempText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
    }

    if (!bCampaignWinMode)
        gpAdvManager->EnableButtons();
    return bReturn;
}

// Per-priority playback volume for the adventure ambience.
static const int g_soundVolumes[8] = { 32, 28, 20, 10,
                                                        3,  2,  1,  0 };

void advManager::SetEnvironmentOrigin(type_point point, int reset)
{
    const int MAX_RANGE = 4;
    if (!gpSoundManager->m_playSounds)
        return;

    int i;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (soundArray[i].soundId != invalid_sound) {
            if (reset) {
                gpSoundManager->StopSample(
                    loopedSample[soundArray[i].soundId]->memSample.memHSample);
                soundArray[i].soundId = invalid_sound;
                soundArray[i].priority = 0x7f;
            } else {
                soundArray[i].priority = 0x7f;
            }
        }
    }

    if (point.x == -1)
        return;

    if (!gConfig.soundOn)
        return;

    touchedSounds = 0;

    int soundsType;
    for (soundsType = 1; soundsType <= 2; soundsType++) {
        InsertSound(point.x, point.y, point.z, 0, soundsType);

        for (int pri = 0; pri < MAX_RANGE; ++pri) {
            for (i = 0; i < 2 * pri; ++i) {
                InsertSound(point.x - pri + i, point.y - pri,
                            point.z, pri, soundsType);
                InsertSound(point.x + pri, point.y - pri + i,
                            point.z, pri, soundsType);
                InsertSound(point.x + pri - i, point.y + pri,
                            point.z, pri, soundsType);
                InsertSound(point.x - pri, point.y + pri - i,
                            point.z, pri, soundsType);
            }
        }
    }

    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (soundArray[i].soundId != invalid_sound
            && soundArray[i].priority > 5) {
            gpSoundManager->StopSample(
                loopedSample[soundArray[i].soundId]->memSample.memHSample);
            soundArray[i].soundId = invalid_sound;
        }
        if (soundArray[i].soundId != invalid_sound
            && (touchedSounds & (1 << soundArray[i].soundId))) {
            gpSoundManager->ModifySample(
                loopedSample[soundArray[i].soundId]->memSample.memHSample, 100,
                g_soundVolumes[soundArray[i].priority]);
        }
    }
}

// The looping-sound resource names, one per e_looping_sound_id row, read by
// CheckLoadSample's lazy loader.
const char* LoopingSampleNames[max_environment_sounds] = { "LoopAnim.wav", "LoopArch.wav", "LoopAren.wav", "LoopBehe.wav", "LoopBird.wav", "LoopBuoy.wav", "LoopCamp.wav", "LoopCave.wav", "LoopDead.wav", "LoopDevl.wav", "LoopDog.wav", "LoopDrag.wav", "LoopFact.wav", "LoopFall.wav", "LoopFire.wav", "LoopFlag.wav", "LoopFoun.wav", "LoopGemP.wav", "LoopGrem.wav", "LoopGrif.wav", "LoopHarp.wav", "LoopHors.wav", "LoopHydr.wav", "LoopLear.wav", "LoopLumb.wav", "LoopMagi.wav", "LoopMark.wav", "LoopMerc.wav", "LoopMill.wav", "LoopMine.wav", "LoopMon1.wav", "LoopMon2.wav", "LoopMonk.wav", "LoopMons.wav", "LoopOrc.wav", "LoopPega.wav", "LoopPike.wav", "LoopSanc.wav", "LoopShrin.wav", "LoopStar.wav", "LoopSulf.wav", "LoopSwar.wav", "LoopSwor.wav", "LoopTita.wav", "LoopUnic.wav", "LoopVolc.wav", "Loopair.wav", "loopcrys.wav", "loopcurs.wav", "loopden.wav", "loopdwar.wav", "loopeart.wav", "loopelf.wav", "loopfaer.wav", "loopgard.wav", "loopgate.wav", "loopgobl.wav", "looplepr.wav", "loopmant.wav", "loopmedu.wav", "loopnaga.wav", "loopogre.wav", "loopsire.wav", "loopskel.wav", "looptav.wav", "loopvent.wav", "loopwind.wav", "loopwhir.wav", "loopwolf.wav", "loopocea.wav" };

void advManager::CheckLoadSample(e_looping_sound_id id_num)
{
    if (id_num <= invalid_sound || id_num >= max_environment_sounds)
        return;
    if (!loopedSample[id_num]) {
        TrimLoopingSounds(4);
        loopedSample[id_num] = ResourceManager::GetSample(LoopingSampleNames[id_num]);
    }
}

// GARRISON and CREATURE_GENERATOR_4 are two-value if-chains. The switch
// keeps source case order and separate equal-valued returns
// (eCreatureSwordsman keeps its own arm although the default returns the
// same sound).
e_looping_sound_id advManager::GetSoundId(int x, int y, int z)
{
    NewmapCell* thisCell = map->cell(x, y, z);

    if (thisCell->GroundSet == eTerrainWater && thisCell->GroundIndex < 21)
        return shore_sound;

    if (thisCell->is_trigger) {
        switch (thisCell->type) {
        case CREATURE_BANK:
            switch (thisCell->objectIndex) {
            case const_cyclops_bank: return cyclops_bank_sound;
            case const_dwarf_bank: return dwarf_bank_sound;
            case const_griffin_bank: return griffin_bank_sound;
            case const_imp_bank: return imp_bank_sound;
            case const_medusa_bank: return medusa_bank_sound;
            case const_naga_bank: return naga_bank_sound;
            case const_dragonfly_bank: return dragonfly_bank_sound;
            default: return invalid_sound;
            }
        case MINE: {
            int type = gpGame->GetMine(thisCell->extraInfo)->type;
            unsigned char abandoned =
                gpGame->GetMine(thisCell->extraInfo)->is_abandoned;
            if (abandoned)
                return abandoned_mine_sound;
            switch (type) {
            case WOOD: return wood_mine_sound;
            case MERCURY: return mercury_mine_sound;
            case ORE: return ore_mine_sound;
            case SULFUR: return sulfur_mine_sound;
            case CRYSTAL: return crystal_mine_sound;
            case GEMS: return gem_mine_sound;
            case GOLD: return gold_mine_sound;
            default: return invalid_sound;
            }
        }
        case GARRISON:
            if (thisCell->objectIndex == GARRISON_NORMAL)
                return garrison_sound;
            if (thisCell->objectIndex == GARRISON_ANTI_MAGIC)
                return anti_magic_garrison_sound;
            break;
        case WINDMILL:
            return windmill_sound;
        case WHIRLPOOL:
            return whirlpool_sound;
        case THIEVES_DEN:
            return thieves_guild_sound;
        case GARDEN_OF_REVELATION:
            return garden_of_revelation_sound;
        case ARENA:
            return arena_sound;
        case SIREN:
            return siren_sound;
        case BUOY:
            return buoy_sound;
        case CAMPFIRE:
            return campfire_sound;
        case UNDERGROUND_GATE:
            return underground_gate_sound;
        case SEPULCHER:
            return sepulcher_sound;
        case DRAGON_CITY:
            return dragon_city_sound;
        case WAR_MACHINE_FACTORY:
            return siege_weapon_factory_sound;
        case FOUNTAIN_OF_YOUTH:
            return fountain_of_youth_sound;
        case PILLAR_OF_FIRE:
            return pillar_of_fire_sound;
        case RALLY_FLAG:
            return rally_flag_sound;
        case FOUNTAIN_OF_FORTUNE:
            return fountain_of_fortune_sound;
        case MAGIC_SPRING:
            return magic_spring_sound;
        case STABLES:
            return stables_sound;
        case TRAINING_GROUNDS:
            return training_grounds_sound;
        case SHIPYARD:
            return shipyard_sound;
        case MYSTICAL_GARDEN:
            return mystical_garden_sound;
        case MAGIC_SCHOOL:
            return magic_school_sound;
        case FAERIE_RING:
            return faerie_ring_sound;
        case BLACK_MARKET:
            return black_market_sound;
        case TRADING_POST:
            return trading_post_sound;
        case TAVERN:
            return tavern_sound;
        case MERC_CAMP:
            return merc_camp_sound;
        case REFUGEE_CAMP:
            return refugee_camp_sound;
        case WATER_WHEEL:
            return water_wheel_sound;
        case LITH_ONEWAY_ENTRANCE:
        case LITH_ONEWAY_EXIT:
            return lith_one_way_sound;
        case LITH_TWOWAY:
            return lith_two_way_sound;
        case SANCTUARY:
            return sanctuary_sound;
        case TEMPLE:
            return temple_sound;
        case SHRINE1:
        case SHRINE2:
        case SHRINE3:
            return shrine_sound;
        case POWER_SCHOOL:
            return star_axis_sound;
        case WAR_SCHOOL:
            return war_school_sound;
        case DEFENSE_TOWER:
            return defense_tower_sound;
        case HILL_FORT:
            return hill_fort_sound;
        case CREATURE_GENERATOR_1:
            switch (gCreatureGenerator1Types[thisCell->objectIndex]) {
            case eCreatureBasilisk: return basilisk_generator_sound;
            case eCreatureBehemoth: return behemoth_generator_sound;
            case eCreatureBeholder: return beholder_generator_sound;
            case eCreatureBlackKnight: return black_knight_generator_sound;
            case eCreatureBoneDragon: return bone_dragon_generator_sound;
            case eCreatureCavalier: return cavalier_generator_sound;
            case eCreatureCentaur: return centaur_generator_sound;
            case eCreatureAirElemental: return air_elemental_generator_sound;
            case eCreatureAngel: return angel_generator_sound;
            case eCreatureCyclops: return cyclops_generator_sound;
            case eCreatureDevil: return devil_generator_sound;
            case eCreatureSerpentFly: return dragonfly_generator_sound;
            case eCreatureDwarf: return dwarf_generator_sound;
            case eCreatureEarthElemental: return earth_elemental_generator_sound;
            case eCreatureEfreeti: return efreet_generator_sound;
            case eCreatureWoodElf: return elf_generator_sound;
            case eCreatureFireElemental: return fire_elemental_generator_sound;
            case eCreatureStoneGargoyle: return gargoyle_generator_sound;
            case eCreatureGenie: return genie_generator_sound;
            case eCreatureWolfRider: return wolf_rider_generator_sound;
            case eCreatureGnoll: return gnoll_generator_sound;
            case eCreatureGoblin: return goblin_generator_sound;
            case eCreatureGog: return gog_generator_sound;
            case eCreatureGorgon: return gorgon_generator_sound;
            case eCreatureGreenDragon: return green_dragon_generator_sound;
            case eCreatureGriffin: return griffin_generator_sound;
            case eCreatureHarpy: return harpy_generator_sound;
            case eCreatureHellHound: return hell_hound_generator_sound;
            case eCreatureHydra: return hydra_generator_sound;
            case eCreatureImp: return imp_generator_sound;
            case eCreatureLizardman: return lizardman_generator_sound;
            case eCreatureMage: return mage_generator_sound;
            case eCreatureManticore: return manticore_generator_sound;
            case eCreatureMedusa: return medusa_generator_sound;
            case eCreatureMinotaur: return minotaur_generator_sound;
            case eCreatureMonk: return monk_generator_sound;
            case eCreatureNagaSentinel: return naga_generator_sound;
            case eCreatureDemon: return demon_generator_sound;
            case eCreatureOgre: return ogre_generator_sound;
            case eCreatureOrc: return orc_generator_sound;
            case eCreaturePitFiend: return pit_fiend_generator_sound;
            case eCreatureRedDragon: return red_dragon_generator_sound;
            case eCreatureRoc: return roc_generator_sound;
            case eCreatureGremlin: return gremlin_generator_sound;
            case eCreatureGiant: return titan_generator_sound;
            case eCreatureDendroidGuard: return treefolk_generator_sound;
            case eCreatureTroglodyte: return troglodyte_generator_sound;
            case eCreatureWaterElemental: return water_elemental_generator_sound;
            case eCreatureWight: return wight_generator_sound;
            case eCreatureWyvern: return wyvern_generator_sound;
            case eCreaturePegasus: return pegasus_generator_sound;
            case eCreatureUnicorn: return unicorn_generator_sound;
            case eCreatureLich: return lich_generator_sound;
            case eCreatureVampire: return vampire_generator_sound;
            case eCreatureSkeleton: return skeleton_generator_sound;
            case eCreatureWalkingDead: return zombie_generator_sound;
            case eCreaturePikeman: return pikeman_generator_sound;
            case eCreatureArcher: return crossbowman_generator_sound;
            case eCreatureSwordsman: return swordsman_generator_sound;
            default: return swordsman_generator_sound;
            }
        case CREATURE_GENERATOR_4:
            if (thisCell->objectIndex == CREATURE_GENERATOR_4_ELEMENTAL_CONFLUX)
                return elemental_conflux_sound;
            if (thisCell->objectIndex == CREATURE_GENERATOR_4_GOLEM_FACTORY)
                return golem_factory_sound;
            break;
        default:
            return invalid_sound;
        }
    } else {
        switch (thisCell->type) {
        case NOTHING:
            switch (thisCell->get_special_terrain()) {
            case CURSED_GROUND:
                return cursed_ground_sound;
            case MAGIC_PLAINS:
                return magic_plains_sound;
            }
            break;
        case TERRAIN_VOLCANO:
            return volcano_sound;
        }
    }
    return invalid_sound;
}

void advManager::InsertSound(int x, int y, int z, int soundPriority,
                             int soundsType)
{
    if (x < 0 || y < 0 || z < 0 || x >= MAP_WIDTH || y >= MAP_HEIGHT)
        return;

    e_looping_sound_id soundId = GetSoundId(x, y, z);
    if (soundId == invalid_sound)
        return;

    // Quirk: m_touchedSounds is a 32-bit mask, but sound ids run to
    // max_environment_sounds (70); x86 masks the shift count, so ids 32 and
    // up alias lower bits.
    int i;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (soundArray[i].soundId == soundId) {
            if (soundArray[i].priority > soundPriority) {
                soundArray[i].priority = soundPriority;
                touchedSounds |= 1 << soundArray[i].soundId;
            }
            return;
        }
    }

    if (soundsType == 1)
        return;

    int iWorstPriorityPos = -1;
    int iWorstPriority = soundPriority;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (soundArray[i].priority > iWorstPriority) {
            iWorstPriority = soundArray[i].priority;
            iWorstPriorityPos = i;
        }
    }
    if (iWorstPriorityPos == -1)
        return;

    if (soundArray[iWorstPriorityPos].soundId != invalid_sound)
        gpSoundManager->StopSample(
            loopedSample[soundArray[iWorstPriorityPos].soundId]->memSample.memHSample);

    soundArray[iWorstPriorityPos].soundId = soundId;
    soundArray[iWorstPriorityPos].priority = soundPriority;

    CheckLoadSample(soundId);

    loopedSample[soundId]->memSample.memVolume = g_soundVolumes[soundPriority];
    loopedSample[soundId]->memSample.memLooping = 0;
    loopedSample[soundId]->memSample.memCindex = 3;
    gpSoundManager->MemorySample(loopedSample[soundId]);
    touchedSounds ^= 1 << soundArray[iWorstPriorityPos].soundId;
}

void advManager::ShowRoute(int bUpdateScreen, int bReseed, int bChangeButton)
{
    int steps;
    hero* curr;
    int bMoveAvail = 0;
    int testMobility;
    int i;
    TTerrainType native_terrain;
    type_point point;
    unsigned short* RouteArrayPtr;
    int dir;
    int nextDir;
    int wStat;

    if (!gpCurPlayer->IsLocalHuman())
        return;
    if (gpGame->GetCurrHeroId() == -1) {
        HideRoute(bUpdateScreen, 0, 1);
        return;
    }
    curr = gpGame->GetCurrHero();
    if (curr->targetX == -1) {
        HideRoute(bUpdateScreen, 1, 1);
        return;
    }

    SeedTo(curr->get_target());
    steps = gpSearchArray->BuildPath(curr, 59999);
    if (gpSearchArray->get_path_steps() > 0 && steps > 0) {
        memset(pRouteArray, 0,
               gpGame->GetNumMapLevels() * MAP_WIDTH * MAP_HEIGHT
                   * sizeof(unsigned short));
        bShowRoute = 1;
        testMobility = curr->currMobility;
        point = curr->get_location();
        native_terrain = curr->heroArmy.GetNativeTerrain();

        for (i = gpSearchArray->get_path_steps() - 1; i >= 0; i--) {
            dir = gpSearchArray->get_step(i);
            testMobility -= GetTerrainCost(curr, point, dir, testMobility);
            point.x += normalDirTable[dir].m_x;
            point.y += normalDirTable[dir].m_y;
            if (i == 0) {
                RouteArrayPtr = GetRouteArrayPtr(point.x, point.y, point.z);
                *RouteArrayPtr = 1;
            } else {
                nextDir = gpSearchArray->get_step(i - 1);
                RouteArrayPtr = GetRouteArrayPtr(point.x, point.y, point.z);
                *RouteArrayPtr = gbArrow[nextDir][dir] + 2;
            }
            if (testMobility < 0) {
                RouteArrayPtr = GetRouteArrayPtr(point.x, point.y, point.z);
                *RouteArrayPtr += 0x19;
            } else {
                bMoveAvail = 1;
            }
        }
        if (bChangeButton) {
            wStat = bMoveAvail ? widget::WIDGET_CLEAR_STATUS
                                     : widget::WIDGET_SET_STATUS;
            gpWindowManager->BroadcastMessage(
                MESSAGE_WIDGET, wStat, TAdventureMapWindow::MOVE_ID,
                widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
        }
    } else {
        HideRoute(bUpdateScreen, 1, 1);
    }
    if (bUpdateScreen) {
        CompleteDraw(false);
        this->UpdateScreen(0, 0);
    }
}

void advManager::HideRoute(int bUpdateScreen, int bRemoveTarget,
                           int bChangeButton)
{
    if (!gpCurPlayer->IsLocalHuman()
        && (!giDebugLevel || !giShowComputerRoute))
        return;

    if (bChangeButton)
        gpWindowManager->BroadcastMessage(
            MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
            TAdventureMapWindow::MOVE_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);

    if (bRemoveTarget) {
        int heroId = gpGame->GetCurrHeroId();
        if (heroId != -1) {
            hero* curr = gpGame->GetCurrHero();
            curr->targetX = -1;
            curr->targetY = -1;
        }
    }

    if (!bShowRoute)
        return;
    bShowRoute = 0;
    if (bUpdateScreen) {
        CompleteDraw(false);
        this->UpdateScreen(0, 0);
    }
}

void advManager::CheckDimHero()
{
    if (!gpCurPlayer->IsLocalHuman() || gpGame->GetCurrHeroId() == -1)
        return;
    if (!gpGame->GetCurrHero()->IsMobile()) {
        ShowRoute(1, 0, 0);
        gpAdvManager->advWindow->UpdateHeroLocators(-1, true, true);
        gpAdvManager->CheckDimNextHeroBut();
    }
}

void advManager::CheckDimNextHeroBut()
{
    if (gpCurPlayer->IsLocalHuman() && gpCurPlayer->HasMobileHero())
        advWindow->WidgetClearStatus(
            TAdventureMapWindow::NEXT_HERO_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
    else
        advWindow->WidgetSetStatus(
            TAdventureMapWindow::NEXT_HERO_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
}

void advManager::SeedTo(type_point target)
{
    if (!gpCurPlayer->IsLocalHuman())
        return;

    int heroId = gpGame->GetCurrHeroId();
    if (heroId == -1)
        return;

    hero* currHero = gpGame->GetCurrHero();
    type_point start = currHero->get_location();

    if (!seedingValid) {
        gpSearchArray->SeedPosition(currHero, start, target,
                                    PATH_UNLIMITED_MOBILITY,
                                    cursorType == BOAT,
                                    const_normal_search,
                                    currHero->currMobility, false);
    } else {
        if (fullySeeded)
            return;
        gpSearchArray->SeedPosition(currHero, start, target,
                                    PATH_UNLIMITED_MOBILITY,
                                    cursorType == BOAT,
                                    const_normal_search,
                                    currHero->currMobility, true);
    }
}

void advManager::ForceNewHover()
{
    if (gpCurPlayer->IsLocalHuman()) {
        int x;
        int y;
        gpMouseManager->MouseCoords(x, y);
        lastHoverX = -1;
        ProcessHover(x, y);
    }
}

void advManager::ScreenScroll(int iDir, int bChangeMouse)
{
    // The per-speed scroll step.
    static const int akScrollSpeedInc[3] = { 1, 2, 3 };
    gConfig.WindowScrollSpeed =
        limit(0, gConfig.WindowScrollSpeed, 2);

    int scrollInc = akScrollSpeedInc[gConfig.WindowScrollSpeed];
    int newMapOriginX = map_origin.x;
    int newMapOriginY = map_origin.y;
    g_lastMapScrollTime = GameTime::Get();

    switch (iDir) {
    case ADV_SCROLL_NORTH - ADV_SCROLL_POINTER:
        newMapOriginY -= scrollInc;
        break;
    case ADV_SCROLL_NORTHEAST - ADV_SCROLL_POINTER:
        newMapOriginX += scrollInc;
        newMapOriginY -= scrollInc;
        break;
    case ADV_SCROLL_EAST - ADV_SCROLL_POINTER:
        newMapOriginX += scrollInc;
        break;
    case ADV_SCROLL_SOUTHEAST - ADV_SCROLL_POINTER:
        newMapOriginX += scrollInc;
        newMapOriginY += scrollInc;
        break;
    case ADV_SCROLL_SOUTH - ADV_SCROLL_POINTER:
        newMapOriginY += scrollInc;
        break;
    case ADV_SCROLL_SOUTHWEST - ADV_SCROLL_POINTER:
        newMapOriginX -= scrollInc;
        newMapOriginY += scrollInc;
        break;
    case ADV_SCROLL_WEST - ADV_SCROLL_POINTER:
        newMapOriginX -= scrollInc;
        break;
    case ADV_SCROLL_NORTHWEST - ADV_SCROLL_POINTER:
        newMapOriginX -= scrollInc;
        newMapOriginY -= scrollInc;
        break;
    }

    if (bChangeMouse)
        gpMouseManager->SetPointer(iDir + ADV_SCROLL_POINTER,
                                   mouseManager::ADVENTURE_SET);

    if (newMapOriginX < -HERO_VIEW_TILE_X)
        newMapOriginX = -HERO_VIEW_TILE_X;
    if (newMapOriginX > MAP_WIDTH - 10)
        newMapOriginX = MAP_WIDTH - 10;
    if (newMapOriginY < -HERO_VIEW_TILE_Y)
        newMapOriginY = -HERO_VIEW_TILE_Y;
    if (newMapOriginY > MAP_HEIGHT - 9)
        newMapOriginY = MAP_HEIGHT - 9;

    if (newMapOriginX != map_origin.x || newMapOriginY != map_origin.y) {
        DemobilizeCurrHero(false, false);
        map_origin.x = newMapOriginX;
        map_origin.y = newMapOriginY;
        UpdateRadar(true, true, false, false, false);
        CompleteDraw(false);
        UpdateScreen(0, 0);
    }
}

void advManager::CheckScreenScroll()
{
    const int noScrollDirection = 100;
    int direction = noScrollDirection;
    int rx;
    int ry;
    gpMouseManager->MouseCoords(rx, ry);

    if (rx >= 0 && rx < WINDOW_SCREEN_WIDTH && ry >= 0
        && ry < WINDOW_SCREEN_HEIGHT) {
        if (rx < HOVER_SCROLL_MARGIN) {
            if (ry < HOVER_SCROLL_MARGIN)
                direction = ADV_SCROLL_NORTHWEST - ADV_SCROLL_POINTER;
            else if (ry > HOVER_SCROLL_BOTTOM)
                direction = ADV_SCROLL_SOUTHWEST - ADV_SCROLL_POINTER;
            else
                direction = ADV_SCROLL_WEST - ADV_SCROLL_POINTER;
        } else if (rx > HOVER_SCROLL_RIGHT) {
            if (ry < HOVER_SCROLL_MARGIN)
                direction = ADV_SCROLL_NORTHEAST - ADV_SCROLL_POINTER;
            else if (ry > HOVER_SCROLL_BOTTOM)
                direction = ADV_SCROLL_SOUTHEAST - ADV_SCROLL_POINTER;
            else
                direction = ADV_SCROLL_EAST - ADV_SCROLL_POINTER;
        } else if (ry < HOVER_SCROLL_MARGIN) {
            direction = ADV_SCROLL_NORTH - ADV_SCROLL_POINTER;
        } else if (ry > HOVER_SCROLL_BOTTOM) {
            direction = ADV_SCROLL_SOUTH - ADV_SCROLL_POINTER;
        }
    }
    if (direction != noScrollDirection) {
        unsigned long curTime = GameTime::Get();
        if (curTime - g_lastMapScrollTime < 70)
            return;
        g_lastMapScrollTime += 70;
        if (curTime - g_lastMapScrollTime >= 70)
            g_lastMapScrollTime = curTime - 70;

        int oldMapOriginX = map_origin.x;
        int oldMapOriginY = map_origin.y;
        ScreenScroll(direction, 1);
        if (gpMouseManager->GetFrame() >= ADV_SCROLL_POINTER
            && gpMouseManager->GetFrame() <= ADV_SCROLL_NORTHWEST
            && oldMapOriginX == map_origin.x && oldMapOriginY == map_origin.y)
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    } else {
        g_lastMapScrollTime = GameTime::Get();
    }
}

int advManager::MouseInScrollZone()
{
    int rx;
    int ry;
    gpMouseManager->MouseCoords(rx, ry);
    if (rx < 0 || rx >= WINDOW_SCREEN_WIDTH || ry < 0
        || ry >= WINDOW_SCREEN_HEIGHT)
        return 0;
    if (rx >= advManager::HOVER_SCROLL_MARGIN && rx <= advManager::HOVER_SCROLL_RIGHT
        && ry >= advManager::HOVER_SCROLL_MARGIN && ry <= advManager::HOVER_SCROLL_BOTTOM)
        return 0;
    return 1;
}

void advManager::SetInitialMapOrigin()
{
    lastHoverX = lastHoverY = 0;

    if (gpCurPlayer->IsLocalHuman() && gpGame->GetCurrTownId() != -1) {
        town* startTown = gpGame->GetCurrTown();
        map_origin.x = startTown->mapX - HERO_VIEW_TILE_X;
        map_origin.y = startTown->mapY - HERO_VIEW_TILE_Y;
        map_origin.z = startTown->mapZ;
    } else if (gpCurPlayer->IsLocalHuman()) {
        MobilizeCurrHero(0, false, false);
    } else {
        // Both arms above already took the local-human case, so this
        // always selects the local player.
        playerData* usePlayer = gpCurPlayer->IsLocalHuman()
                                 ? gpCurPlayer
                                 : gpGame->GetLocalPlayer();
        if (usePlayer->numHeroes > 0) {
            // The hero pool is indexed directly, without getHero's -1 guard.
            hero* currHero = &gpGame->heroPool[usePlayer->heroes[0]];
            map_origin.x = currHero->mapX - HERO_VIEW_TILE_X;
            map_origin.y = currHero->mapY - HERO_VIEW_TILE_Y;
            map_origin.z = currHero->mapZ;
        } else if (usePlayer->numTowns > 0) {
            // The town pool is indexed without a guard too.
            town* startTown = &gpGame->townPool[usePlayer->towns[0]];
            map_origin.x = startTown->mapX - HERO_VIEW_TILE_X;
            map_origin.y = startTown->mapY - HERO_VIEW_TILE_Y;
            map_origin.z = startTown->mapZ;
        } else {
            map_origin.x = 0;
            map_origin.y = 0;
            map_origin.z = 0;
        }
    }

    advWindow->SetElevationToggleImage(map_origin.z);

    type_point point = get_map_center();

    lastTerrain = GetCell(point)->GroundSet;
    gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
    SetEnvironmentOrigin(point, 1);
    Reseed(0, 0);

    CheckDimNextHeroBut();
}

void PopupPlayerTurnInfo()
{
    if (IsIconic(hwndApp))
        ShowWindow(hwndApp, SW_RESTORE);

    gpSoundManager->StopMP3();
    SetForegroundWindow(hwndApp);
    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);

    if (!gpCurPlayer->IsLocalHuman())
        gpAdvManager->OverrideBottomView(advManager::BVTYPE_NONE, -1);

    gpSoundManager->m_playSounds = 1;
    SAMPLE2 sample2 = LoadPlaySample("SysMsg.wav");

    if (!gbGoSolo) {
        char cText[256];
        const char* format =
            GameText->GetText(GENERAL_TEXT_PLAYER_TURN_FORMAT);
        sprintf(cText, format, gpGame->GetLocalPlayer()->GetName());

        int dialogReturn;
        do {
            NormalDialogTimeOut(cText, NORMAL_DIALOG_DEFAULT, 15000, -1, -1,
                                RES_COLOR, gpGame->GetLocalPlayerGamePos(),
                                -1, 0, -1, -1, 0);
            dialogReturn = gpWindowManager->dialogReturn;
            if (dialogReturn == DIALOG_RETURN_TIMEOUT) {
                if (IsIconic(hwndApp))
                    ShowWindow(hwndApp, SW_RESTORE);
                SetForegroundWindow(hwndApp);
                Sleep(500);
                // Windows replays the notification after a timed-out
                // dialog.
                sample2 = LoadPlaySample("SysMsg.wav");
            }
        } while (dialogReturn == DIALOG_RETURN_TIMEOUT
                 && !g_turnDuration.IsExpired());

        ClearMemSample(sample2);
    }
}

void advManager::StartLocalPlayerTurn()
{
    if (gpGame->playerDead[giCurPlayer])
        ComputeAdvNetControl();

    if (gpCurPlayer->IsLocalHuman()) {
        if (gbGoSolo) {
            gbGoSolo = false;
            NormalDialogTimeOut(GameText->GetText(GENERAL_TEXT_PRESS_ESC_TO_CANCEL_SOLO_MODE),
                                NORMAL_DIALOG_YESNO, 2000, -1, -1,
                                -1, 0, -1, 0, -1, -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
                gpGame->player[giSoloPos].isHuman = true;
                gpGame->player[giSoloPos].isLocal = true;
                gbGoSolo = false;
                giCurWatchPlayerBit = 1 << giSoloPos;
            } else {
                gbGoSolo = true;
            }
        }

        gpGame->CancelComputerScreen();
        gbThisNetGotAdventureControl = 1;
        gpSoundManager->m_playSounds = 0;

        CTurnUpdateMsg msg(gpGame->GetLocalPlayerGamePos());
        TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        g_turnDuration.Start();
        PopupPlayerTurnInfo();
        g_playerTurn = gpGame->GetLocalPlayerGamePos();
        g_weMoved = true;
    }

    if ((gpGame->day != 1
         || (gpGame->week == 1 && gpGame->month == 1))
        && gbRemoteOn && gpCurPlayer->IsLocalHuman()) {
        gpSoundManager->m_playSounds = 1;
        StartAITheme();
        gpSoundManager->m_playSounds = 0;
        giForceSwitchMusic = GameTime::Get();
    }
    gpGame->DoNewTurn();

    advWindow->UpdateHeroLocators(-1, true, true);
    advWindow->UpdateTownLocators(-1, true, true);
    advWindow->UpdateResourceDisplay(true, true);

    gpAdvManager->ForceNewHover();

    gpSoundManager->m_playSounds = 1;
    if (gpGame->bIsCheater && !gbLastCheaterState) {
        gbLastCheaterState = 1;
        sprintf(gText, "%s\n",
                GameText->GetText(GENERAL_TEXT_CHEAT_DETECTED));
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
    }
    if (giDebugLevel > 0 && !gbLastDebugState) {
        gbLastDebugState = 1;
        sprintf(gText, "%s\n", GameText->GetText(GENERAL_TEXT_DEBUG_LEVEL_DETECTED));
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
    }
}

void advManager::LoadRemote(bool makeOrig)
{
    g_turnDuration.Clear();
    CHourGlass hourGlass(true);

    int iMonthType = giMonthType;
    int iMonthTypeExtra = giMonthTypeExtra;
    type_week_type iWeekType = giWeekType;
    int iWeekTypeExtra = giWeekTypeExtra;

    gpGame->LoadGame(gConfig.cCurRemoteReceive, 0, 1);
    if (makeOrig)
        gpGame->SaveGame("orig.dat", false, false, false, true);

    giMonthType = iMonthType;
    giMonthTypeExtra = iMonthTypeExtra;
    giWeekType = iWeekType;
    giWeekTypeExtra = iWeekTypeExtra;

    hourGlass.Stop();
    StartLocalPlayerTurn();
}

void advManager::TrimLoopingSounds(int iMaxSoundsAllowed)
{
    if (giHighMemBuffer > 0)
        iMaxSoundsAllowed += giHighMemBuffer / 100;

    if (MAP_WIDTH != ADVENTURE_XLARGE_MAP_WIDTH)
        ++iMaxSoundsAllowed;

    if (iMaxSoundsAllowed >= max_environment_sounds)
        return;

    int iSoundsFound = 0;
    signed char bSaveSounds[max_environment_sounds];
    memset(bSaveSounds, 0, sizeof(bSaveSounds));

    int i;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; ++i) {
        int soundId = soundArray[i].soundId;
        if (soundId >= 0 && soundId < max_environment_sounds)
            ++bSaveSounds[soundId];
    }

    for (i = 0; i < max_environment_sounds; ++i) {
        if (bSaveSounds[i])
            ++iSoundsFound;
    }

    if (iSoundsFound < iMaxSoundsAllowed) {
        for (i = 0; i < max_environment_sounds; ++i) {
            if (!bSaveSounds[i] && loopedSample[i]) {
                ++iSoundsFound;
                ++bSaveSounds[i];
                if (iSoundsFound >= iMaxSoundsAllowed)
                    break;
            }
        }
    }

    for (i = 0; i < max_environment_sounds; ++i) {
        if (loopedSample[i] && !bSaveSounds[i]) {
            loopedSample[i]->dispose();
            loopedSample[i] = NULL;
        }
    }
}

void advManager::DisableButtons()
{
    if (gpAdvManager->status != baseManager::STATUS_ACTIVE)
        return;
    advWindow->WidgetClearStatus(TAdventureMapWindow::KINGDOM_OVERVIEW_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::ELEVATION_TOGGLE_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::QUEST_LOG_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::SLEEP_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::MOVE_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::CAST_SPELL_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::ADVENTURE_OPTIONS_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::SYSTEM_OPTIONS_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::NEXT_HERO_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::END_TURN_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::HERO_UP_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::HERO_DOWN_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::TOWN_UP_ID,
                                 widget::WIDGET_ACTIVE);
    advWindow->WidgetClearStatus(TAdventureMapWindow::TOWN_DOWN_ID,
                                 widget::WIDGET_ACTIVE);
}

void advManager::EnableButtons()
{
    if (gpAdvManager->status != baseManager::STATUS_ACTIVE)
        return;
    advWindow->WidgetSetStatus(TAdventureMapWindow::KINGDOM_OVERVIEW_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::ELEVATION_TOGGLE_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::QUEST_LOG_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::SLEEP_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::MOVE_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::CAST_SPELL_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::ADVENTURE_OPTIONS_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::SYSTEM_OPTIONS_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::NEXT_HERO_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::END_TURN_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::HERO_UP_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::HERO_DOWN_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::TOWN_UP_ID,
                               widget::WIDGET_ACTIVE);
    advWindow->WidgetSetStatus(TAdventureMapWindow::TOWN_DOWN_ID,
                               widget::WIDGET_ACTIVE);
}

bool advManager::FindAdjacentMonster(type_point point, type_point& result, type_point excluded)
{
    RECT rect;
    int x;
    int y;
    NewmapCell* map_cell;

    // Max, max, min, min - the includes.h wrappers again, with the
    // bound leading in every call.
    rect.left = max(0, point.x - 1);
    rect.top = max(0, point.y - 1);
    rect.right = min(MAP_WIDTH, point.x + 2);
    rect.bottom = min(MAP_HEIGHT, point.y + 2);

    map_cell = map->cell(point.x, point.y, point.z);
    bool centerIsWater = map_cell->GroundSet == eTerrainWater;
    if (map_cell->cell_is_trigger()
        && !akAdvObjectTypeTraits[map_cell->get_map_object()].m_enterableFromNorth)
        rect.top = point.y;

    for (x = rect.left; x < rect.right; ++x) {
        for (y = rect.top; y < rect.bottom; ++y) {
            map_cell = map->cell(x, y, point.z);
            if (map_cell->type == MONSTER && map_cell->is_trigger
                && (map_cell->GroundSet == eTerrainWater) == centerIsWater
                && (x != excluded.x || y != excluded.y
                    || point.z != excluded.z)) {
                result.x = x;
                result.y = y;
                result.z = point.z;
                return true;
            }
        }
    }
    return false;
}

// Quirk: the first walk tests a seat and then advances; the second
// advances first, so it never examines the seat after the local one and
// examines the local seat last. An enabled local human is therefore always
// the second walk's result.
void ComputeAdvNetControl()
{
    if (!gbRemoteOn) {
        gbThisNetGotAdventureControl = 1;
        return;
    }

    int iLastHuman = -1;
    int i;
    if (gpGame->playerDead[giCurPlayer]) {
        i = (giCurPlayer + 1) % kNumPlayers;
        while (i != giCurPlayer) {
            if (!gpGame->playerDead[i] && gpGame->IsHuman(i)) {
                gbThisNetGotAdventureControl = gpGame->IsLocalHuman(i);
                return;
            }
            i = (i + 1) % kNumPlayers;
        }
    }

    i = (giCurPlayer + 1) % kNumPlayers;
    while (i != giCurPlayer) {
        i = (i + 1) % kNumPlayers;
        if (!gpGame->playerDead[i] && gpGame->IsHuman(i))
            iLastHuman = i;
    }
    gbThisNetGotAdventureControl = gpGame->IsLocalHuman(iLastHuman);
}

int MapExtraPosAndAdjacentsSet(int x, int y, int z, unsigned char bit)
{
    if (GetMapExtra(x, y, z) & bit)
        return 1;

    for (int x2 = x - 1; x2 <= x + 1; ++x2) {
        if (x2 >= 0 && x2 < MAP_WIDTH) {
            for (int y2 = y - 1; y2 <= y + 1; ++y2) {
                if (y2 >= 0 && y2 < MAP_HEIGHT
                    && (GetMapExtra(x2, y2, z) & bit))
                    return 1;
            }
        }
    }
    return 0;
}

// The obelisk puzzle viewer.
void advManager::ViewPuzzle()
{
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    DemobilizeCurrHero(false, true);
    int pos = gpGame->GetLocalPlayerGamePos();
    gpGame->SetupPuzzlePieces(pos, 0);
    TPuzzleWindow puzzle_window(gpGame->get_alignment(pos));
    SAMPLE2 sample2 = LoadPlaySample("Obelisk.wav");
    puzzle_window.UpdatePuzzle(1);
    DrawAdventureMapGems();
    gpWindowManager->UpdateScreen();

    if (gpGame->numObelisks > 0) {
        gpWindowManager->SaveFizzleSourceX(8, 8, 592, 544);
        type_point origin = gpGame->get_puzzle_origin();
        PuzzleDraw(origin.x, origin.y, origin.z,
                   gpGame->ultimateX, gpGame->ultimateY);
        gpWindowManager->screenBitmap->Colorize(8, 8, 592, 544, 0.625f,
                                                0.0f);
        int revealed = puzzle_window.UpdatePuzzle(0);
        DrawAdventureMapGems();
        if (revealed != TPuzzleWindow::PUZZLE_PIECE_COUNT)
            gpWindowManager->FizzleForwardX(8, 8, 592, 544, 220);
        else
            gpWindowManager->ReleaseFizzleSource();
    }

    puzzle_window.DoModal(false);
    ClearMemSample(sample2);

    if (!gbInViewWorld) {
        RedrawAdvScreen(true, false);
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
        SetEnvironmentOrigin(get_map_center(), 1);
    }
}

void advManager::PuzzleDraw(int startX, int startY, int z, int ultX, int ultY)
{
    gbDrawingPuzzle = 1;
    CompleteDraw(startX, startY, z, false, false);
    gbDrawingPuzzle = 0;
    arrowTileset->DrawTile(
        0, 0, 0, 32, 32, gpWindowManager->screenBitmap,
        (ultX - startX) * 32 + (32 - arrowTileset->GetWidth()) / 2,
        (ultY - startY) * 32 + (32 - arrowTileset->GetHeight()) / 2,
        false, false);
}

void advManager::DoAdventureOptions()
{
    TrimLoopingSounds(4);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    bool bSaveMobile = bCurHeroMobile;
    DemobilizeCurrHero(false, true);

    {
        TAdventureOptionsWindow adventure_options_window;
        adventure_options_window.DoModal(false);
    }

    switch (gpWindowManager->dialogReturn) {
    case TAdventureOptionsWindow::VIEW_WORLD_ID:
        ViewWorld(0, eMasteryNone);
        break;
    case TAdventureOptionsWindow::VIEW_PUZZLE_ID:
        ViewPuzzle();
        break;
    case TAdventureOptionsWindow::REPLAY_ID:
        gpGame->play_recorded_events();
        break;
    case TAdventureOptionsWindow::VIEW_SCENARIO_ID:
        gpGame->ShowScenInfo();
        break;
    case TAdventureOptionsWindow::DIG_ID:
        ProcessSearch(-1, -1, -1);
        break;
    }

    if (bSaveMobile)
        MobilizeCurrHero(0, false, true);
}

bool advManager::DoSystemOptions()
{
    int returnCommand = -1;
    TrimLoopingSounds(4);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    bool bSaveMobile = bCurHeroMobile;
    int oldWalkSpeed = gConfig.walkSpeed[1];
    DemobilizeCurrHero(false, true);

    {
        TSystemOptionsWindow system_options_window;
        system_options_window.DoModal();
    }

    switch (gpWindowManager->dialogReturn) {
    case TMainMenu::RESTART_ID:
        returnCommand = gpWindowManager->dialogReturn;
        NormalDialog(GameText->GetText(GENERAL_TEXT_RESTART_GAME_PROMPT),
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            returnCommand = -1;
        break;
    case TMainMenu::LOAD_GAME_ID:
    case TMainMenu::QUIT_ID:
    case TMainMenu::MAIN_MENU_ID:
        returnCommand = gpWindowManager->dialogReturn;
        break;
    case TMainMenu::SAVE_GAME_ID:
        SaveGame(false);
        break;
    }

    if (bSaveMobile)
        MobilizeCurrHero(0, false, true);

    if (gConfig.walkSpeed[1] != oldWalkSpeed) {
        int i;
        for (i = 0; i < kNumTerrainTypes; i++)
            cursorSamples[i]->dispose();
        GetCursorSampleSet(gConfig.walkSpeed[1]);
    }

    if (bSaveMobile)
        MobilizeCurrHero(0, false, true);

    if (returnCommand != -1) {
        gGameCommand = returnCommand;
        return true;
    }
    return false;
}

int advManager::MoreTreesNear(type_point point)
{
    RECT rect;
    const int RADIUS = 3;
    int numTrees = 0;
    int numMountains = 0;
    int numDeadTrees = 0;
    type_point pt;

    rect.top = max(point.y - RADIUS, 0);
    rect.bottom = min(point.y + RADIUS + 1, MAP_HEIGHT);
    rect.left = max(point.x - RADIUS, 0);
    rect.right = min(point.x + RADIUS + 1, MAP_WIDTH);

    pt.z = point.z;
    for (pt.y = rect.top; pt.y < rect.bottom; pt.y++) {
        for (pt.x = rect.left; pt.x < rect.right; pt.x++) {
            NewmapCell* cell = GetCell(pt);
            switch (cell->type) {
            case TERRAIN_BRUSH:
            case TERRAIN_BUSH:
            case TERRAIN_OAK_TREE:
            case TERRAIN_PINE_TREE:
            case TERRAIN_TREE:
            case TERRAIN_WILLOW_TREE:
            case TERRAIN_YUCCA_TREE:
                numTrees++;
                break;
            case TERRAIN_HILL:
            case TERRAIN_MOUND:
            case TERRAIN_MOUNTAIN:
            case TERRAIN_OUTCROPPING:
            case TERRAIN_VOLCANIC_VENT:
            case TERRAIN_VOLCANO:
                numMountains++;
                break;
            case TERRAIN_DEAD_VEGETATION:
                numDeadTrees++;
                break;
            }
        }
    }

    if (numDeadTrees > numTrees && numDeadTrees > numMountains)
        return 0;
    if (numMountains > numTrees && numMountains > numDeadTrees)
        return 1;
    return 2;
}

unsigned short advManager::GetRouteArray(int x, int y, int z)
{
    return pRouteArray[(z * MAP_HEIGHT + y) * MAP_WIDTH + x];
}

unsigned short* advManager::GetRouteArrayPtr(int x, int y, int z)
{
    return &pRouteArray[(z * MAP_HEIGHT + y) * MAP_WIDTH + x];
}

CAdvPopup::CAdvPopup(int winX, int winY, int winWidth, int winHeight,
                     unsigned winType)
    : CHeroWindowEx(winX, winY, winWidth, winHeight, winType)
{
    exitId = MESSAGE_WIDGET;
    exitCodeX = widget::WIDGET_END_DIALOG;
    exitCommand = DIALOG_RETURN_CANCEL;
    m_savedPlayerState = false;

    if (gbRemoteOn) {
        CNetMsgHandler* netMsgHandler = pDPlay->GetNetMsgHandler();
        if (netMsgHandler) {
            if (netMsgHandler->IsInPopup())
                m_savedPlayerState = true;
            netMsgHandler->SetInPopup(true);
        }
    }
}

CAdvPopup::~CAdvPopup()
{
    if (gbRemoteOn) {
        CNetMsgHandler* netMsgHandler = pDPlay->GetNetMsgHandler();
        if (netMsgHandler)
            netMsgHandler->SetInPopup(m_savedPlayerState);
    }
}

// Publish the saved result, rewrite the message from this object's three
// command fields, and forward it to the executive.
int CAdvPopup::ExitDialog(message& msg)
{
    gpWindowManager->dialogReturn = exitCommand;
    msg.id = exitId;
    msg.codeX = exitCodeX;
    msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

int CAdvPopup::WindowHandler(message& msg)
{
    int ret = CHeroWindowEx::WindowHandler(msg);
    if (ret)
        return ret;

    if (g_turnDuration.IsExpired())
        return ExitDialog(msg);

    if (gbRemoteOn) {
        bool msgReceived = false;
        CNetMsgHandler* pNetMsgHandler = pDPlay->GetNetMsgHandler();
        if (pNetMsgHandler)
            pNetMsgHandler->CheckHandleNet(true, &msgReceived);
        if (msgReceived) {
            if (pNetMsgHandler->GetAbortPopupMsg()) {
                return ExitDialog(msg);
            }
        }
    }
    return 0;
}

// <string>'s pointer/count assignment is shared with SendChat, the hero
// assignment and getArmyHelpText. basic_string<char>::_Tidy is game-emitted,
// not LIBCPMT's: game objects precede the libraries on the link line, so
// their copy is the one every LIBCPMT caller reaches.
