// The DC roster identifies source interfaces; retained retail addresses
// are corroborated with bodies, calls and vtables. Several DC helpers have
// no standalone retail body because VC6 expands their calls. Their canonical
// definitions remain in this TU and are included in the source inventory.
// Platform/interface retirements are recorded by exact identity in dc_only.tsv.
#include "text.h"
#include "va.h"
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
#include "creature_bank.h"
#include "creaturegenerator4.h"
#include "creaturetype.h"
#include "csprite.h"
#include "exec.h"
#include "findpath.h"
#include "game.h"
#include "herospec.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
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

// DC name: suffix (char[20] in the Dreamcast build). Retail saveGame passes
// 0x691268 to sprintf/strcat, and this TU's verified terrain-mask initializers
// write independent objects at 0x691270, 0x691274 and 0x691278, so the retail
// slot ends eight bytes in. The observed suffixes need five bytes; the
// remaining three could be buffer storage or alignment padding.
DATA(0x00691268) char g_saveGameSuffix[8];

// Retail initial data; dimensions follow the typed table consumers.
DATA(0x0065f694) unsigned char g_cloudType[256] = {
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

DATA(0x00660388) char g_completeDrawFpsFormat[] = "FPS: %10.2f";
// Original DC name: giForceSwitchMusic; StartLocalPlayerTurn timestamps the music switch.
DATA(0x00699544) unsigned long g_forceSwitchMusic;
// Original DC name: giViewWorldScaleFloat; ViewWorld selects the floating tile scale.
DATA(0x0068c6b8) float g_viewWorldScaleFloat = 11.84f;
DATA(0x0067f574) unsigned char g_colorCyclingEnabled = 1;

// Retail table initializers, in the layouts used by their named consumers.
DATA(0x00678288) int g_mineCharacteristics[NUM_RESOURCES] = { 2, 1, 2, 1, 1, 1, 1000 };
DATA(0x006782ac) signed char g_routeArrowFrames[8][8] = {
    { 8, 0, 0, 0, 8, 16, 16, 16 },
    { 17, 9, 1, 1, 1, 9, 17, 17 },
    { 18, 18, 10, 2, 2, 2, 10, 18 },
    { 19, 19, 19, 11, 3, 3, 3, 11 },
    { 12, 20, 20, 20, 12, 4, 4, 4 },
    { 5, 13, 21, 21, 21, 13, 5, 5 },
    { 6, 6, 14, 22, 22, 22, 14, 6 },
    { 7, 7, 7, 15, 23, 23, 23, 15 }
};

// The 28 xtrainfo.txt entries include the Witch Hut and Tree of Knowledge
// known-state strings (slots 12 and 18); all views share this storage.
DATA(0x0069127c) const char* g_globalInfoFlagNames[28];
DATA(0x006914fc) const char* g_creatureGenerator1RolloverNames[80];
DATA(0x00691354) const char* g_creatureGenerator4RolloverNames[2];
DATA(0x0069136c) int g_completeDrawFpsTimes[COMPLETE_DRAW_FPS_FRAME_COUNT];
// completeDraw formats "FPS:%10.2f" here. The next verified datum bounds
// its zero-filled slot to 100 bytes, with a 97..100-byte array extent.
DATA(0x006912ec) char g_completeDrawFpsText[100];

// Retail scalar state; startup initial values come from the pinned image.
// Original DC name: gGameCommand. The exit-command latch: processKeyPress's
// N, L, ESC and I arms, processDeSelect's adventure-options arm and
// doSystemOptions store the command the front end reads once the adventure
// loop ends.
DATA(0x006976d8) int g_gameCommand;
// Original DC name: gbInViewWorld; ViewWorld owns its set/reset lifetime.
// An "adventure repaint suppressed" latch: demobilizeCurrHero's draw gate,
// viewPuzzle's closing redraw and updateRadar (its in-popup early return
// and its radar-icon frame select) read it.
DATA(0x006aac3c) int g_inViewWorld;
// Mac stores this file-local scalar in its TOC; every Windows reference is
// in ScreenScroll or CheckScreenScroll.
DATA(0x00691674) static unsigned long g_lastMapScrollTime;
DATA(0x0065f690) int g_completeDrawFpsFrame = -1;
// Original DC names: giDeferObjDrawX, giDeferObjDrawY (int, -1 in both
// builds). Dreamcast orders giDebugBuildingToBuild, giTerrainToMusicTrack,
// these two, fTradingPostEfficency at the same offsets as retail's
// 0x67832c..0x678344; no Windows code reads them.
DATA(0x0067833c) int g_deferObjDrawX = -1;
DATA(0x00678340) int g_deferObjDrawY = -1;
DATA(0x00691240) unsigned long g_completeDrawFpsLastTime;
// Original DC name: gbGoSoloTest; the GoSolo combat-display gate.
// Original DC public ?gbGoSoloTest@@3_NA proves this replay flag bool.
DATA(0x00691208) bool g_goSoloTest;
DATA(0x00699540) int g_adventureCombatActive;
// Original DC name: giDebugLevel; InterpretCommandLine and StartLocalPlayerTurn.
DATA(0x006989c8) int g_debugLevel;
DATA(0x0069ccd4) int g_aiHeroMoveActive;
// Original DC name: hWalkSample; StopCursor stops and clears this playback handle.
DATA(0x006968e0) ds_memsample* g_walkSample;
// Original DC name: newWalkSample; StopCursor clears the queued sample resource.
DATA(0x006968e4) sample* g_newWalkSample;
DATA(0x0069777c) int g_heroMoveTriggeredEvent;
// Original DC name: gbLowMemory; ProcessDeselect drops/restores environment sounds around overview.
DATA(0x00699560) int g_lowMemory;
// Original DC name: gbDrawingPuzzle; PuzzleDraw brackets CompleteDraw with this flag.
DATA(0x006989f4) int g_drawingPuzzle;
// Original DC name: gbBlackoutPlayer; command-line initialization and hotseat handoff.
DATA(0x006993dc) int g_blackoutPlayer;
// Original DC name: gbGoSolo; StartLocalPlayerTurn and StartMP3 corroborate the retail uses.
// Original DC public ?gbGoSolo@@3_NA; Complete writers retain its 0/1 domain.
DATA(0x00691209) bool g_goSolo;
// Original DC name: giSoloPos; StartLocalPlayerTurn restores this player after GoSolo.
DATA(0x0069120c) int g_soloPos;
// Original DC name: gbLastCheaterState; StartLocalPlayerTurn shows the
// cheat-detected notice once.
DATA(0x00691678) int g_lastCheaterState;
// Original DC name: gbLastDebugState; StartLocalPlayerTurn shows the
// debug-level notice once.
DATA(0x0069167c) int g_lastDebugState;
DATA(0x0069ccbc) unsigned char g_mapVisibilityBit;
DATA(0x00699538) int g_completeDrawAllCells;
DATA(0x006989c0) int g_completeDrawEnabled;
DATA(0x00696a04) unsigned char g_completeDrawMessageBypass;

// Adventure-turn ownership for this machine. Dreamcast publishes the
// original name; retail fixes the dword at 0x697788 through this routine and
// every remote-turn consumer.
DATA(0x00697788) int g_thisNetGotAdventureControl;

// includes.h:134 supplies the shared limit calls below.

// The three text resources this compiland keeps alive for the rollover
// tables below. Every reference to all three in the whole image is one of
// the four stores in the two readers that follow (config/retail-reloc-
// evidence.tsv). Dreamcast publishes them as external globals of advmgr.obj:
// CreatureGenerator_1_Names, CreatureGenerator_4_Names and ExtraInfoText
// (`?ExtraInfoText@@3PBVTTextResource@@B`).
DATA(0x00691350) TTextResource* g_creatureGenerator1Text;
DATA(0x0069163c) TTextResource* g_creatureGenerator4Text;
DATA(0x00691368) TTextResource* g_extraInfoText;

// COMDAT pairing: basic_string<char>::_Eos, 20 B against this compiland's
// single 20-byte COMDAT.
#if 0  // @carcass: Dinkumware instantiations emitted by this compiland

VA(0x00404a70, 0x14)  // COMDAT pairing (unique 20 B in this obj)
void std::basic_string<char>::_Eos(unsigned n)
{
    // @stub
}

#endif  // @carcass

VA(0x00405d20, 0x60)
DC_ADDRESS(0x005714, 0xb6)
MAC_ADDRESS(0x005e04, 0xe8)
unsigned char initializeCreatureGeneratorNames()
{
    g_creatureGenerator1Text = ResourceManager::GetText(
        DATA_COMPGEN(0x00660278, creatureGenerator1TextName, "crgen1.txt"));
    if (g_creatureGenerator1Text == NULL)
        return 0;
    int i;
    for (i = 0; i < 80; i++)
        g_creatureGenerator1RolloverNames[i] =
            g_creatureGenerator1Text->GetText(i);

    g_creatureGenerator4Text = ResourceManager::GetText(
        DATA_COMPGEN(0x0066026c, creatureGenerator4TextName, "crgen4.txt"));
    if (g_creatureGenerator4Text == NULL)
        return 0;
    for (i = 0; i < 2; i++)
        g_creatureGenerator4RolloverNames[i] =
            g_creatureGenerator4Text->GetText(i);
    return 1;
}

VA(0x00405d80, 0x30)
DC_ADDRESS(0x0057cc, 0x62)
MAC_ADDRESS(0x005ef4, 0xa0)
unsigned char initializeExtraInfoText()
{
    g_extraInfoText = ResourceManager::GetText(
        DATA_COMPGEN(0x00660284, extraInfoTextName, "xtrainfo.txt"));
    if (g_extraInfoText == NULL)
        return 0;
    for (int i = 0; i < 28; i++)
        g_globalInfoFlagNames[i] = g_extraInfoText->GetText(i);
    return 1;
}

// Defined here: retail's static constructor 0x405db0 sits between
// initializeExtraInfoText (0x405d80) and ExtraInfoUnion::getBlackBox (0x405de0).
DATA(0x00691250) SLimitData g_advMapViewLimits(8, 8, 615, 551);

VA(0x00405de0, 0xD)
DC_ADDRESS(0x005864, 0x22)
MAC_ADDRESS(0x005f94, 0x2c)
BlackBoxData* ExtraInfoUnion::getBlackBox() const
{
    return g_advManager->getBlackBox(this);
}

VA(0x00405df0, 0x20)
DC_ADDRESS(0x005888, 0x34)
MAC_ADDRESS(0x005fc0, 0x24)
type_creature_bank& ExtraInfoUnion::getCreatureBank() const
{
    return g_game->m_creatureBanks[m_creatureBankInfo.m_index];
}

VA(0x00405e10, 0x1C)
DC_ADDRESS(0x0058bc, 0x34)
MAC_ADDRESS(0x005fe4, 0x20)
type_university* ExtraInfoUnion::getUniversity() const
{
    return &g_game->m_universities[m_universityInfo.m_index];
}

VA(0x00405e30, 0x64B)
DC_ADDRESS(0x0058f0, 0x6d8)
MAC_ADDRESS(0x006004, 0x498)
CNetMsg* CAdvMgrNetMsgHandler::handleNetMsg(CNetMsg* netMsg)
{
    if (netMsg->m_subType >= RS_MAP_CHANGE_START
        && netMsg->m_subType <= RS_MAP_CHANGE_END) {
        g_advManager->processMapChangeNew(
            static_cast<CMapChange*>(netMsg));
        destroyMsg(netMsg);
        return NULL;
    }

    switch (netMsg->m_subType) {
    case RS_GAME_TRANSMIT_INIT: {
        if (m_inPopup) {
            m_abortPopupMsg = netMsg;
            return NULL;
        }
        CGameTransmitInitMsg* msg =
            static_cast<CGameTransmitInitMsg*>(netMsg);
        if (g_game->receiveSaveGame(msg->m_fileSize, msg->m_fullGameCrc,
                                    msg->m_from, 1, msg->m_isDiff)) {
            if (msg->m_thisPlayerDead)
                handleRemoteDeadPlayerExit(msg->m_from, 1);
            g_advManager->loadRemote(msg->m_makeOrig);
        }
        break;
    }
    case RS_CHAT_MSG: {
        CChatMsg* msg = static_cast<CChatMsg*>(netMsg);
        receiveChat(msg->m_text, msg->m_from);
        break;
    }
    case RS_COMBAT_INIT:
        if (m_inPopup) {
            m_abortPopupMsg = netMsg;
            return NULL;
        }
        g_advManager->doNetCombat(netMsg);
        break;
    case RS_TURN_UPDATE: {
        CTurnUpdateMsg* msg = static_cast<CTurnUpdateMsg*>(netMsg);
        int pos = msg->m_gamePos;
        g_netLocalGamePos = pos;
        g_currentPlayer = &g_game->m_players[pos];
        g_curPlayerBit = 1 << pos;
        if (!m_inPopup) {
            g_advManager->m_bottomViewType = advManager::BOTTOM_VIEW_DEFAULT;
            g_advManager->updBottomView(true, true, true);
        }
        if (g_currentPlayer->isHuman()) {
            g_chatMan.systemMsg(
                (*g_generalText)[GENERAL_TEXT_PLAYER_TURN_ITS_FORMAT],
                g_currentPlayer->m_name);
            g_playerTurn = g_netLocalGamePos;
        }
        break;
    }
    case RS_PLAYER_DROPPED: {
        CPlayerDroppedMsg* msg = static_cast<CPlayerDroppedMsg*>(netMsg);
        if (m_inPopup
            && g_game->getGamePosFromDPID(msg->m_dpidFrom) == g_playerTurn) {
            m_abortPopupMsg = netMsg;
            return NULL;
        }
        handlePlayerDrop(msg->m_gamePos);
        break;
    }
    case RS_PLAYER_DROP_UPDATE: {
        if (m_inPopup) {
            m_abortPopupMsg = netMsg;
            return NULL;
        }
        CPlayerDropUpdateMsg* msg =
            static_cast<CPlayerDropUpdateMsg*>(netMsg);
        onPlayerDropUpdateMsg(msg->m_dpidDropped);
        break;
    }
    case RS_PLAYER_DEAD: {
        CPlayerDeadMsg* msg = static_cast<CPlayerDeadMsg*>(netMsg);
        handlePlayerDead(msg->m_gamePos, 1);
        break;
    }
    case RS_PLAYER_WON:
        if (m_inPopup) {
            m_abortPopupMsg = netMsg;
            return NULL;
        }
        handlePlayerWon(netMsg);
        break;
    case RS_PLAYER_LOST:
        if (m_inPopup) {
            m_abortPopupMsg = netMsg;
            return NULL;
        }
        handlePlayerLost(netMsg);
        break;
    case RS_SET_VISIBILITY: {
        CSetVisibilityMsg* msg = static_cast<CSetVisibilityMsg*>(netMsg);
        g_game->setVisibility(msg->m_point.m_x, msg->m_point.m_y,
                              msg->m_point.m_z, msg->m_playerPos,
                              msg->m_range, 0);
        g_advManager->updateRadar(true, true, false, false, false);
        g_advManager->completeDraw(false);
        g_advManager->updateScreen(0, 0);
        break;
    }
    case RS_RESET_VISIBILITY: {
        // Original bug: the reset message is answered with setVisibility
        // (Dreamcast and Mac agree), so a remote Cover of Darkness uncovers
        // its area for the visitor's team where the sender's own
        // resetVisibility hid it from every other team.
        CResetVisibilityMsg* msg = static_cast<CResetVisibilityMsg*>(netMsg);
        g_game->setVisibility(msg->m_point.m_x, msg->m_point.m_y,
                              msg->m_point.m_z, msg->m_playerPos,
                              msg->m_range, 0);
        g_advManager->updateRadar(true, true, false, false, false);
        g_advManager->completeDraw(false);
        g_advManager->updateScreen(0, 0);
        break;
    }
    case RS_COMBAT_TYPE: {
        CCombatTypeMsg* msg = static_cast<CCombatTypeMsg*>(netMsg);
        g_game->m_players[msg->m_from].m_quickCombat = msg->m_quick;
        break;
    }
    case RS_TRADE_REQUEST: {
        if (m_inPopup) {
            m_abortPopupMsg = netMsg;
            return NULL;
        }
        handleTradeRequestMsg(netMsg);
        break;
    }
    case RS_PLAYER_ACTIVE:
        g_chatMan.systemMsg(
            (*g_generalText)[GENERAL_TEXT_ACTIVE_PLAYER_FORMAT],
            g_game->getPlayerName(g_game->getLocalPlayerGamePos()));
        break;
    case RS_GIFT:
        handleGiftMsg(netMsg);
        break;
    case RS_GIFT_REQUEST:
        handleGiftRequestMsg(netMsg);
        break;
    case RS_SESSION_LOST:
        if (m_inPopup) {
            m_abortPopupMsg = netMsg;
            return NULL;
        }
        netMsg = CNetMsgHandler::handleNetMsg(netMsg);
        break;
    case RS_NORMAL_WIN:
        if (m_inPopup) {
            m_abortPopupMsg = netMsg;
            return NULL;
        }
        handleNormalWinMsg(netMsg);
        break;
    default:
        netMsg = CNetMsgHandler::handleNetMsg(netMsg);
        break;
    }

    if (netMsg)
        destroyMsg(netMsg);
    return NULL;
}

VA_COMPGEN(0x00406480, 0x59F, IMPLICIT_COPY_ASSIGN, hero)

// E:\gamedcs\advmgr.cpp:651
// Original: CAdvMgrNetMsgHandler::HandleGiftRequestMsg; advmgr.cpp:651
// CGiftRequestMsg/greedyGuy/resource and the RS_GIFT_REQUEST call prove this
// identity.
VA(0x00406a20, 0x1C7)
DC_ADDRESS(0x005fc8, 0x204)
MAC_ADDRESS(0x00649c, 0x1ac)  // anchor-callee + message payload
void CAdvMgrNetMsgHandler::handleGiftRequestMsg(CNetMsg* netMsg)
{
    // Before normalization: pMsg.
    CGiftRequestMsg* gift = static_cast<CGiftRequestMsg*>(netMsg);
    // Before normalization: msg.
    std::string text;
    if (g_game->m_players[gift->m_greedyGuy].isHuman()) {
        text = formatString(
            (*g_generalText)[GENERAL_TEXT_AI_SINGLE_RESOURCE_REQUEST_FORMAT],
            g_game->m_players[gift->m_greedyGuy].m_name,
            g_resourceNames[gift->m_resource]);
    } else {
        text = formatString(
            (*g_generalText)[GENERAL_TEXT_AI_SINGLE_RESOURCE_REQUEST_FORMAT],
            g_colors[gift->m_greedyGuy],
            g_resourceNames[gift->m_resource]);
    }

    // Before normalization: list.
    std::vector<type_dialog_resource> resources;
    type_dialog_resource resource;
    resource.m_resource = gift->m_resource;
    resource.m_qualifier = 0;
    resources.push_back(resource);
    extendedDialog(text.c_str(), resources, -1, -1, 15000);
    resources.clear();
}

// E:\gamedcs\advmgr.cpp:677
// Original: CAdvMgrNetMsgHandler::HandleGiftMsg; advmgr.cpp:677
// DC700/705 call GetLocalPlayer/UpdateResourceDisplay after crediting the
// gift. CTownNetMsgHandler overrides this slot and calls the base body.
VA(0x00406bf0, 0x1FA)
DC_ADDRESS(0x0061cc, 0x25c)
MAC_ADDRESS(0x0066ac, 0x1e4)  // anchor-vtable + town forward
void CAdvMgrNetMsgHandler::handleGiftMsg(CNetMsg* netMsg)
{
    // Before normalization: pMsg.
    CGiftMsg* gift = static_cast<CGiftMsg*>(netMsg);
    // Before normalization: msg.
    std::string text;
    if (g_game->m_players[gift->m_niceGuy].isHuman()) {
        text = formatString(
            (*g_generalText)[GENERAL_TEXT_AI_GIFT_RECEIVED_FORMAT],
            g_game->m_players[gift->m_niceGuy].m_name);
    } else {
        text = formatString(
            (*g_generalText)[GENERAL_TEXT_AI_GIFT_RECEIVED_FORMAT],
            g_colors[gift->m_niceGuy]);
    }

    // Before normalization: list.
    std::vector<type_dialog_resource> resources;
    type_dialog_resource resource;
    resource.m_resource = gift->m_resource;
    resource.m_qualifier = gift->m_qty;
    resources.push_back(resource);
    extendedDialog(text.c_str(), resources, -1, -1, 15000);
    resources.clear();

    // Before normalization: player.
    playerData* localPlayer = g_game->getLocalPlayer();
    if (localPlayer) {
        localPlayer->m_resources[gift->m_resource] += gift->m_qty;
        g_advManager->m_advWindow->updateResourceDisplay(!isInPopup(), true);
    }
}

// E:\gamedcs\advmgr.cpp:713
// Original: CAdvMgrNetMsgHandler::HandleTradeRequestMsg; advmgr.cpp:713
// DC716/717 assign the two heroes and DC719 calls HeroSwap on their table
// entries, without GetHero's -1 guard. Inlined in handleNetMsg's
// RS_TRADE_REQUEST arm.
DC_ADDRESS(0x006428, 0x2cc)
MAC_ADDRESS(0x006890, 0x794)
void CAdvMgrNetMsgHandler::handleTradeRequestMsg(CNetMsg* netMsg)
{
    CTradeRequestMsg* msg = static_cast<CTradeRequestMsg*>(netMsg);
    g_game->m_heroes[msg->m_left.m_id] = msg->m_left;
    g_game->m_heroes[msg->m_right.m_id] = msg->m_right;
    g_advManager->heroSwap(&g_game->m_heroes[msg->m_left.m_id],
                           &g_game->m_heroes[msg->m_right.m_id]);
}

// E:\gamedcs\advmgr.cpp:734
// The adventure manager's big zero fill, in retail's own statement
// grouping: the ground tileset and hero sample rows share one counted loop,
// the river and road rows are counted loops starting at index 1 (slot 0 is
// the never-loaded "none" entry), the boat and froth rows share a second
// counted loop, and the flag, boat-flag and looped-sample fills are counted
// loops too; cursorIcons is the one memset. radarIcons is nulled twice -
// both stores are retail's. radarOrigin is a body assignment from a
// type_point(0,0,0) temporary, not an init-list item.
VA(0x00406df0, 0x1DF)
DC_ADDRESS(0x0066f4, 0x430)
MAC_ADDRESS(0x007024, 0x3a8)  // anchor-global
advManager::advManager()
{
    m_radarOrigin = type_point(0, 0, 0);
    m_radarIcons = NULL;
    m_scrollX = 0;
    m_scrollY = 0;
    m_animFrame = 0;
    m_animCtr = 0;
    m_flagFrame = 0;
    m_advCommand = -1;
    m_drawCursor = 0;
    m_debugShowFps = 0;
    m_debugViewAll = 0;
    m_heroMoving = 0;

    for (int i = 0; i < kNumTerrainTypes; i++) {
        m_groundTileset[i] = NULL;
        cursorSamples[i] = NULL;
    }
    int river;
    MEMSET(&m_riverTileset[1], 0, 4 * sizeof(m_riverTileset[0]), river);
    int road;
    MEMSET(&m_roadTileset[1], 0, 3 * sizeof(m_roadTileset[0]), road);
    m_borderTileset = NULL;
    m_arrowTileset = NULL;
    m_gemIcons[0] = NULL;
    m_gemIcons[1] = NULL;
    m_gemIcons[2] = NULL;
    m_gemIcons[3] = NULL;
    m_starTileset = NULL;
    m_cloudIcons = NULL;
    memset(m_cursorIcons, 0, sizeof(m_cursorIcons));
    for (int boat = 0; boat < 3; boat++) {
        m_boatIcons[boat] = NULL;
        m_boatFrothIcons[boat] = NULL;
    }
    int flag;
    MEMSET(m_flagIcons, 0, sizeof(m_flagIcons), flag);
    for (int boatType = 0; boatType < 3; boatType++) {
        int owner;
        MEMSET(m_boatFlagIcons[boatType], 0,
               sizeof(m_boatFlagIcons[boatType]), owner);
    }
    int looped;
    MEMSET(m_loopedSample, 0, sizeof(m_loopedSample), looped);
    m_radarIcons = NULL;
    m_advWindow = NULL;
    m_routeArray = NULL;
    m_curHeroMobile = 0;
    m_showMode = 0;
    g_completeDrawEnabled = 1;
    monAttackObjIndex = -1;
    monAttackSpriteIndex = -1;
    m_fullMap = g_game->getWorldMapData();
    m_cursorFrameCount = 0;
    m_cursorTurning = 0;
    m_netMsgHandler = NULL;
}

// The adventure manager's resource-name tables, retail .data local to
// this TU, with the values read from the verified image (2026-08-20). In
// the 38-entry cached-graphics list, entry 26 repeats entry 8's pskill.def.
DATA(0x0065f4c4) const char* g_advCachedGraphicNames[38] = { "diboxbck.pcx", "dialgbox.def", "iokay.def", "icancel.def", "resource.def", "artifact.def", "spells.def", "crest58.def", "pskill.def", "twcrport.def", "secskill.def", "imrlb.def", "ilckb.def", "heroqvbk.pcx", "ilck22.def", "imrl22.def", "cprsmall.def", "townqvbk.pcx", "itpt.def", "itmtl.def", "itmcl.def", "CrStkPu.pcx", "iViewCr.def", "iViewCr2.def", "resour82.def", "spellScr.def", "pskill.def", "secsk82.def", "imrl82.def", "ilck82.def", "HALLCSTL.def", "HALLRAMP.def", "HALLtowr.def", "HALLINFR.def", "HALLNECR.def", "HALLDUNG.def", "HALLSTRN.def", "HALLFORT.def" };
DATA(0x0065f55c) const char* g_groundTilesetNames[kNumTerrainTypes] = { "dirttl.def", "sandtl.def", "grastl.def", "snowtl.def", "swmptl.def", "rougtl.def", "subbtl.def", "lavatl.def", "watrtl.def", "rocktl.def" };
// River and road tilesets are indexed by type; type 0 (none) names "".
// Retail stores the empty-string pointer at 0x65f584 and 0x65f598 and the
// loaders walk from entry 1 (0x65f588..0x65f598, 0x65f59c..0x65f5a8).
DATA(0x0065f584) const char* g_riverTilesetNames[5] = { "", "clrrvr.def", "icyrvr.def", "mudrvr.def", "lavrvr.def" };
DATA(0x0065f598) const char* g_roadTilesetNames[4] = { "", "dirtrd.def", "gravrd.def", "cobbrd.def" };
DATA(0x0065f5a8) const char* g_cursorIconNames[kNumHeroClasses] = { "ah00_.def", "ah01_.def", "ah02_.def", "ah03_.def", "ah04_.def", "ah05_.def", "ah06_.def", "ah07_.def", "ah08_.def", "ah09_.def", "ah10_.def", "ah11_.def", "ah12_.def", "ah13_.def", "ah14_.def", "ah15_.def", "ah16_.def", "ah17_.def" };
DATA(0x0065f5f0) const char* g_flagIconNames[NUM_PLAYERS] = { "af00.def", "af01.def", "af02.def", "af03.def", "af04.def", "af05.def", "af06.def", "af07.def" };
DATA(0x0065f610) const char* g_boatFlagIconNames[3][NUM_PLAYERS] = {
    { "abf01l.def", "abf01g.def", "abf01r.def", "abf01d.def", "abf01b.def", "abf01p.def", "abf01w.def", "abf01k.def" },
    { "abf02l.def", "abf02g.def", "abf02r.def", "abf02d.def", "abf02b.def", "abf02p.def", "abf02w.def", "abf02k.def" },
    { "abf03l.def", "abf03g.def", "abf03r.def", "abf03d.def", "abf03b.def", "abf03p.def", "abf03w.def", "abf03k.def" }
};
DATA(0x0065f670) const char* g_boatIconNames[3] = { "ab01_.def", "ab02_.def", "ab03_.def" };
DATA(0x0065f67c) const char* g_boatFrothIconNames[3] = { "abm01_.def", "abm02_.def", "abm03_.def" };

// E:\gamedcs\advmgr.cpp:837
// Source facts this body keeps: the GetNumMapLevels, GetCursorSampleSet,
// OverrideBottomView and TTextResource::operator[] calls give the natural
// push_back expansions without inline-depth pins (the bottom-view calls are
// load-bearing), and the DC 962..965 sound-pointer clearing loop, not a
// memset, gives the store scheduling. Retail keeps both cache arms' appended
// pointer in [ebp-0x10], shared with the allocation temporaries, and the
// cache counter in [ebp-0x14]; passing the pointer by value to
// advManager::cacheGraphic reproduces that slot. Direct push_back calls or
// arm-scoped resource* locals give each arm its own slot, and one
// loop-scoped pointer assigned in both arms is worse still. The two
// insert-call name differences are resource*/widget* pointer-vector ICF
// aliases.
//
// The adventure screen setup. Retail's grouping is preserved: the route
// array and the map window are allocated lazily with MemError guards,
// the cached-graphics list reverses each name and picks GetSprite for
// .def rows ("fed" after _strrev) with the push_back duplicated per arm,
// the tileset batches are separated by IncProgressBar ticks (index 19 of
// the cached list, index 9 of the cursor list get mid-batch ticks), the
// sound slots write touchedSounds = 0 INSIDE the four-step loop, and the
// hotseat (MP_HOTSEAT) turn banner runs between the two same-condition
// ifs - retail re-tests iMPNetProtocol rather than folding the arms.
VA(0x00406fd0, 0x7D6)
DC_ADDRESS(0x006b24, 0x9c8)
MAC_ADDRESS(0x0074c0, 0x84c)  // anchor-vtable
int advManager::open(int newPriority)
{
    int i;
    int j;

    m_bottomViewType = BOTTOM_VIEW_DEFAULT;
    m_heroLogoShowing = 0;
    g_completeDrawEnabled = 0;

    if (m_routeArray == NULL) {
        m_routeArray = new unsigned short[(g_game->getNumMapLevels())
                                        * g_mapHeight * g_mapWidth];
        memset(m_routeArray, 0,
               (g_game->getNumMapLevels()) * g_mapHeight * g_mapWidth
                   * sizeof(unsigned short));
        if (m_routeArray == NULL)
            memError();
    }

    m_showRoute = 0;
    m_fullySeeded = 0;
    m_seedingValid = 0;
    m_animCtrPaused = 0;

    if (m_advWindow == NULL) {
        m_advWindow = new TAdventureMapWindow();
        if (m_advWindow == NULL)
            memError();
    }
    g_windowManager->addWindow(m_advWindow, 0, true);
    if (g_game->getNumMapLevels() < 2)
        m_advWindow->widgetSetStatus(TAdventureMapWindow::ELEVATION_TOGGLE_ID,
                                     widget::WIDGET_DIMMED);

    // DC names the shared counters i/j. The cache itself is retail-only;
    // Mac counts it in its own register with unsigned compares (cmplwi on
    // both the 0x13 tick test and the 0x26 bound), so it has its own
    // unsigned counter (byte-neutral here).
    m_cachedGraphics.reserve(38);
    for (unsigned int cacheIndex = 0;
         cacheIndex < sizeof(g_advCachedGraphicNames) / sizeof(g_advCachedGraphicNames[0]);
         cacheIndex++) {
        char reversed[16];
        strcpy(reversed, g_advCachedGraphicNames[cacheIndex]);
        strrev(reversed);
        if (strnicmp(reversed,
                      DATA_COMPGEN(0x00660328, defExtensionReversed, "fed"),
                      3) == 0) {
            cacheGraphic(ResourceManager::GetSprite(g_advCachedGraphicNames[cacheIndex]));
        } else {
            cacheGraphic(ResourceManager::GetBitmap816(g_advCachedGraphicNames[cacheIndex]));
        }
        if (cacheIndex == CACHED_GRAPHIC_TICK)
            incProgressBar(true);
    }
    incProgressBar(true);

    monAttackSprites =
        ResourceManager::GetSprite(DATA_COMPGEN(0x00660318, monAttackSpriteName,
                               "avwattak.def"));
    for (i = 0; i < kNumTerrainTypes; i++)
        m_groundTileset[i] = ResourceManager::GetSprite(g_groundTilesetNames[i]);
    incProgressBar(true);
    for (i = 1; i < 5; i++)
        m_riverTileset[i] = ResourceManager::GetSprite(g_riverTilesetNames[i]);
    incProgressBar(true);
    for (i = 1; i < 4; i++)
        m_roadTileset[i] = ResourceManager::GetSprite(g_roadTilesetNames[i]);
    incProgressBar(true);
    m_borderTileset =
        ResourceManager::GetSprite(DATA_COMPGEN(0x00660310, borderTilesetName, "edg.def"));
    m_arrowTileset =
        ResourceManager::GetSprite(DATA_COMPGEN(0x00660304, arrowTilesetName, "adag.def"));
    m_gemIcons[0] =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602f8, gemIconName0, "agemul.def"));
    m_gemIcons[1] =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602ec, gemIconName1, "agemur.def"));
    m_gemIcons[2] =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602e0, gemIconName2, "agemll.def"));
    m_gemIcons[3] =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602d4, gemIconName3, "agemlr.def"));
    m_starTileset =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602c8, starTilesetName, "tshrc.def"));
    m_cloudIcons =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602bc, cloudIconsName, "tshre.def"));
    incProgressBar(true);
    for (i = 0; i < kNumHeroClasses; i++) {
        m_cursorIcons[i] = ResourceManager::GetSprite(g_cursorIconNames[i]);
        if (i == CURSOR_ICON_TICK)
            incProgressBar(true);
    }
    incProgressBar(true);
    for (i = 0; i < 3; i++) {
        m_boatIcons[i] = ResourceManager::GetSprite(g_boatIconNames[i]);
        m_boatFrothIcons[i] = ResourceManager::GetSprite(g_boatFrothIconNames[i]);
        for (j = 0; j < NUM_PLAYERS; j++)
            m_boatFlagIcons[i][j] =
                ResourceManager::GetSprite(g_boatFlagIconNames[i][j]);
    }
    incProgressBar(true);
    for (i = 0; i < NUM_PLAYERS; i++)
        m_flagIcons[i] = ResourceManager::GetSprite(g_flagIconNames[i]);
    m_radarIcons =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602b0, radarIconsName, "radar.def"));

    for (i = 0; i < max_environment_sounds; i++)
        m_loopedSample[i] = NULL;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        m_soundArray[i].m_soundId = invalid_sound;
        m_soundArray[i].m_priority = 0x7f;
        m_touchedSounds = 0;
    }
    getCursorSampleSet(g_config.m_walkSpeed[1]);

    if (!g_currentPlayer->isLocalHuman()) {
        g_game->turnOnAIMusic();
        setNoDialogMenus(0);
    } else {
        setNoDialogMenus(1);
    }
    g_timers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] =
        GameTime::get() + ADVENTURE_ANIMATION_INTERVAL;
    g_completeDrawEnabled = g_currentPlayer->isLocalHuman();
    g_currentPlayer = &g_game->m_players[g_netLocalGamePos];
    showProgressBar();
    g_windowManager->fadeScreen(1, 4, 1);

    forceNewHover();
    if (!g_currentPlayer->isLocalHuman())
        g_game->showComputerScreen();

    if (g_mpNetProtocol == MP_HOTSEAT) {
        g_blackoutPlayer = 1;
        g_completeDrawEnabled = 1;
    }
    m_bottomViewType = BOTTOM_VIEW_DEFAULT;
    overrideBottomView(BOTTOM_VIEW_DEFAULT, -1);
    g_soundManager->adjustSoundVolumes();
    g_game->resetAllPlayerVisibility();
    setInitialMapOrigin();
    redrawAdvScreen(1, 0);

    if (g_game->isMultiplayer()) {
        g_dfltMenu = LoadMenuA(g_instance, MAKEINTRESOURCE(0x6e));
        g_gameMenu = LoadMenuA(g_instance, MAKEINTRESOURCE(0x70));
    } else if (g_cheatMenus != 0) {
        g_dfltMenu = LoadMenuA(g_instance, MAKEINTRESOURCE(0x6f));
        g_gameMenu = LoadMenuA(g_instance, MAKEINTRESOURCE(0x71));
    }
    kbChangeMenu(g_dfltMenu);

    if (g_mpNetProtocol == MP_HOTSEAT) {
        g_blackoutPlayer = 1;
        g_completeDrawEnabled = g_currentPlayer->isLocalHuman();
        char sText[256];
        sprintf(sText, (*g_generalText)[GENERAL_TEXT_PLAYER_TURN_FORMAT], g_currentPlayer->getName());
        g_windowManager->m_isWaitingForFadeIn = 0;
        g_game->waitForPlayer(sText, g_netLocalGamePos);
        redrawAdvScreen(1, 0);
        overrideBottomView(BOTTOM_VIEW_1, -1);
    }
    if (g_mpNetProtocol != MP_HOTSEAT)
        g_windowManager->fadeScreen(0, 4, 0);

    m_advWindow->updateResourceDisplay(true, true);
    m_status = STATUS_ACTIVE;
    m_priority = newPriority;
    m_id = 0x400;
    strcpy(m_mgrName,
           DATA_COMPGEN(0x00660294, advManagerMgrName, "advManager"));
    g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    if (g_dPlay) {
        m_netMsgHandler = new CAdvMgrNetMsgHandler();
        g_dPlay->setNetMsgHandler(m_netMsgHandler);
    }
    if (g_currentPlayer->m_heroes[0] != -1)
        setHeroContext(g_currentPlayer->m_heroes[0], 0, false, true);
    return 0;
}

// advManager's vtable has exactly three slots (Open, Close and Main,
// matching Dreamcast); the following five-slot table belongs to
// CAdvMgrNetMsgHandler, whose slot 0 is this deleting destructor.
VA_COMPGEN(0x004077b0, 0x21, SCALAR_DELETING_DTOR,
           CAdvMgrNetMsgHandler)

VA_COMPGEN(0x0057d160, 0x05, IMPLICIT_DTOR, CAdvMgrNetMsgHandler)

// E:\gamedcs\advmgr.cpp:1092
// The sprite teardown, gated on the town-nesting depth. The river and road
// tilesets start at index 1 (slot 0 is never loaded), the ground tileset
// and the hero sample run share one counted loop, and the four gem icons
// are four statements rather than a loop. DC records two signed int
// indices, i and j, reused across the cleanup loops. DC lines 1109..1192
// use ResourceManager::Dispose for the sprite and resource pointers; the
// two sample loops use the virtual call.
// Quirk: getCursorSampleSet loads eleven samples (cursorSamples[10] is the
// flying sample), but this loop and doSystemOptions' reload dispose only
// the first kNumTerrainTypes; the eleventh is never disposed.
VA(0x004077e0, 0x2D1)
DC_ADDRESS(0x0074ec, 0x450)
MAC_ADDRESS(0x007d0c, 0x3f4)  // anchor-vtable
void advManager::close()
{
    int i;
    int j;
    clearBottomView();
    if (g_townViewActive == 0) {
        g_soundManager->switchAmbientMusic(-1);
        g_soundManager->stopAllSamples(1);
    } else {
        g_soundManager->stopAllSamples(0);
    }

    if (g_adventureGraphicsPreserveMode <= 0) {
        ResourceManager::Dispose(m_radarIcons);
        m_radarIcons = NULL;
        ResourceManager::Dispose(m_cloudIcons);
        m_cloudIcons = NULL;
        for (i = 0; i < kNumHeroClasses; i++) {
            ResourceManager::Dispose(m_cursorIcons[i]);
            m_cursorIcons[i] = NULL;
        }
        for (i = 0; i < m_cachedGraphics.size(); i++)
            ResourceManager::Dispose(m_cachedGraphics[i]);
        m_cachedGraphics.clear();
        ResourceManager::Dispose(monAttackSprites);
        monAttackSprites = NULL;
        for (i = 0; i < 3; i++) {
            ResourceManager::Dispose(m_boatIcons[i]);
            m_boatIcons[i] = NULL;
            ResourceManager::Dispose(m_boatFrothIcons[i]);
            m_boatFrothIcons[i] = NULL;
            for (j = 0; j < NUM_PLAYERS; j++) {
                ResourceManager::Dispose(m_boatFlagIcons[i][j]);
                m_boatFlagIcons[i][j] = NULL;
            }
        }
        for (i = 0; i < NUM_PLAYERS; i++) {
            ResourceManager::Dispose(m_flagIcons[i]);
            m_flagIcons[i] = NULL;
        }
    }

    for (i = 0; i < max_environment_sounds; i++) {
        if (m_loopedSample[i]) {
            m_loopedSample[i]->dispose();
            m_loopedSample[i] = NULL;
        }
    }
    for (i = 1; i < 5; i++) {
        ResourceManager::Dispose(m_riverTileset[i]);
        m_riverTileset[i] = NULL;
    }
    for (i = 1; i < 4; i++) {
        ResourceManager::Dispose(m_roadTileset[i]);
        m_roadTileset[i] = NULL;
    }
    ResourceManager::Dispose(m_borderTileset);
    m_borderTileset = NULL;
    ResourceManager::Dispose(m_arrowTileset);
    m_arrowTileset = NULL;
    ResourceManager::Dispose(m_gemIcons[0]);
    ResourceManager::Dispose(m_gemIcons[1]);
    ResourceManager::Dispose(m_gemIcons[2]);
    ResourceManager::Dispose(m_gemIcons[3]);
    m_gemIcons[0] = NULL;
    m_gemIcons[1] = NULL;
    m_gemIcons[2] = NULL;
    m_gemIcons[3] = NULL;
    for (i = 0; i < kNumTerrainTypes; i++) {
        ResourceManager::Dispose(m_groundTileset[i]);
        m_groundTileset[i] = NULL;
        cursorSamples[i]->dispose();
        cursorSamples[i] = NULL;
    }

    g_windowManager->removeWindow(m_advWindow);
    delete m_advWindow;
    m_advWindow = NULL;
    if (m_routeArray)
        delete[] m_routeArray;
    m_routeArray = NULL;
    m_status = 0;
    if (m_netMsgHandler) {
        delete m_netMsgHandler;
        m_netMsgHandler = NULL;
    }
}

// Original bug: the right edge is m_y + m_width, not m_x + m_width (the
// map widget's origin is (8, 8), so the test still holds).
VA(0x00407ac0, 0x44)
DC_ADDRESS(0x00793c, 0x74)
MAC_ADDRESS(0x008108, 0x78)
int advManager::inMapArea(int x, int y)
{
    const widget* mapWidget = m_advWindow->m_mapWidget;
    return x >= mapWidget->m_x && x < mapWidget->m_y + mapWidget->m_width
        && y >= mapWidget->m_y && y < mapWidget->m_y + mapWidget->m_height;
}

// DC advmgr.cpp:1229..1237: GetCursorSampleSet.
// Inlined at both retail callers. The walkSpeed parameter is already unused
// in the DC body; its sample loop covers indices 0..10.
DC_ADDRESS(0x0079b0, 0x52)
MAC_ADDRESS(0x008180, 0x78)
void advManager::getCursorSampleSet(int walkSpeed)
{
    for (int i = 0; i <= 10; i++) {
        sprintf(g_text,
                DATA_COMPGEN(0x006602a0, cursorSampleFormat, "horse%02d.wav"),
                i);
        cursorSamples[i] = ResourceManager::GetSample(g_text);
    }
}

// E:\gamedcs\advmgr.cpp:1245. This is the mouse-relative point, not
// get_map_center: DC adds the mouse offsets, while the header version adds
// fixed viewport offsets. Inlined at DoAdvCommand's four call sites.
VA(0x00407b10, 0x6F)
DC_ADDRESS(0x007a04, 0x88)
MAC_ADDRESS(0x0081f8, 0x60)  // field loads + four cross-TU call sites
type_point advManager::get_mouse_map_point() const
{
    return type_point(m_radarOrigin.m_x + m_lastHoverX,
                      m_radarOrigin.m_y + m_lastHoverY,
                      m_radarOrigin.m_z);
}

// E:\gamedcs\advmgr.cpp:1253
// TAdventureMapWindow::SetSleepImage takes an int here (retail 0x403cc0 is
// `ret 4`); the DC's zero-parameter spelling does not transfer.
//
// The DC line table and lexical records recover the function-scope event,
// message, current-hero and saved-route lifetimes, the shared route-loop
// scope for bBreak/bNoMove/bFoughtBattle/i, and the single-statement helper
// groups for BuildPath, the selector arms and DoEventShipyard, with the
// named GetCurrHero/GetCell/GetTarget/Reseed boundaries. The source-fact
// audit is clean apart from the two intentionally shadowed localPlayer
// records.
//
// DC 1302 opens a braced `get_path_steps() > 0` block (depth 3 -> 5) that
// runs to the scope close before 1393's break, so the route walk's
// bBreak/bNoMove/bFoughtBattle/i live inside it rather than after an early
// break. That restores retail's 0x80 frame and the getCell argument's
// shared temporary slot. DC 1320/1360 are a `for` over the path steps
// (decrement block ahead of the `i >= 0` test); VC6 now emits retail's
// back edge from that loop. DC 1282 tests both path targets in one
// condition, 1286..1292 sit in their own block, 1437/1443 pass temporaries
// to SetEnvironmentOrigin, and 1410/1411 and 1431 guard the town and hero
// views with one braced condition each (byte-neutral). DC 1262..1265 and
// Mac 0x82cc..0x82fc test the player's hero id ahead of GetCurrHero, and DC
// 1420 stores the town cell in eventCell (97.87 -> 97.98). Residual: the
// first getLocation construction's y/z bitfield inserts fold into one mask
// here (retail keeps the out-of-line xor/`and dh` form), getTarget's load
// order, and the shipyard pair's scheduling. That last one is TU state: the
// former `while (1)` walk scored 99.22 with every other byte unchanged, and
// there a direct getObscuredTown (DC 1398) in place of the getOccupiedTown
// wrapper flipped it back to 97.98.
// DC original public ?DoAdvCommand@advManager@@QAAPAVNewmapCell@@AAUtype_point@@@Z
// proves a type_point reference. Retail immediately accesses the supplied
// point address; all thirteen adventure callers forward a valid point.
VA(0x00407b80, 0xBF0)
DC_ADDRESS(0x007a8c, 0xbb8)
MAC_ADDRESS(0x008258, 0xa44)  // anchor-global
NewmapCell* advManager::doAdvCommand(type_point& triggerPoint)
{
    town* newTown;
    // Before normalization: curr.
    hero* currHero;
    // Before normalization: bSaveShowRoute.
    int savedShowRoute;
    NewmapCell* eventCell = NULL;
    message msg;
    triggerPoint.m_x = -1;
    // DC 1262..1265 and Mac 0x82cc..0x82fc test the acting player's hero id
    // before GetCurrHero repeats its own -1 guard.
    if (g_currentPlayer->m_currHeroId == -1)
        currHero = NULL;
    else
        currHero = g_game->getCurrHero();

    switch (m_advCommand) {
    case ADV_COMMAND_MOVE_HERO:
        if (!currHero)
            break;
        currHero->m_pathTargetX = m_lastMapHover.m_x;
        currHero->m_pathTargetY = m_lastMapHover.m_y;
        currHero->m_pathTargetZ = m_lastMapHover.m_z;
        /* FALLS THROUGH into ADV_COMMAND_WALK_ROUTE - retail's own */

    case ADV_COMMAND_WALK_ROUTE:
        if (!currHero)
            break;
        if (currHero->m_pathTargetX == -1 || currHero->m_pathTargetY == -1)
            break;

        {
            // DC 1286 nests getLocation and GetCell in the terrain sample lookup.
            sample* sampleToPlay =
                cursorSamples[getCell(currHero->getLocation())->m_groundSet];
            if (currHero->isFlying(false))
                sampleToPlay = cursorSamples[10];
            sampleToPlay->memSample.memLooping = 0;
            g_walkSample = g_soundManager->memorySample(sampleToPlay);
        }

        seedTo(currHero->getTarget());

        g_searchArray->buildPath(
            currHero,
            (currHero->isFlying(false) || currHero->canWalkOnWater(false))
                ? currHero->m_movePoints
                : 0xea5f);

        currHero->m_isSleeping = 0;
        m_advWindow->setSleepImage(0);

        if (g_searchArray->getPathSteps() > 0) {
            savedShowRoute = m_showRoute;
            mobilizeCurrHero(1, false, false);
            if (g_config.m_showRoute || savedShowRoute) {
                showRoute(1, 0, 1);
            } else if (m_showRoute && m_advCommand != ADV_COMMAND_WALK_ROUTE) {
                hideRoute(1, 0, 1);
            }

            g_mouseManager->hidePointer();
            g_inputManager->flush();

            // Before normalization: bBreak.
            unsigned char interrupted = 0;
            // Before normalization: bNoMove.
            int noMove;
            // Before normalization: bFoughtBattle.
            int foughtBattle;
            int i;
            for (i = g_searchArray->getPathSteps() - 1; i >= 0; i--) {
                eventCell = moveHero(g_searchArray->getStep(i),
                                     i == 0, triggerPoint, &noMove, false,
                                     &foughtBattle, false);
                m_advWindow->updateHeroLocator(-1, true, true);
                if (eventCell)
                    break;
                if (noMove || foughtBattle || g_heroMoveTriggeredEvent)
                    break;

                if (!currHero->isFlying(true) && !currHero->canWalkOnWater(true)) {
                    process1WindowsMessage();
                    msg = g_inputManager->getEvent();
                    while (msg.m_id) {
                        if (msg.m_id == MESSAGE_KEY_DOWN
                            || msg.m_id == MESSAGE_LEFT_BUTTON_DOWN
                            || msg.m_id == MESSAGE_RIGHT_BUTTON_DOWN
                            || msg.m_id == MESSAGE_WIDGET) {
                            interrupted = 1;
                            stopCursor(true);
                            break;
                        }
                        process1WindowsMessage();
                        msg = g_inputManager->getEvent();
                    }
                    if (interrupted)
                        break;
                }
            }
            reseed(0, 0);
            if ((i <= 0 && currHero->m_x == currHero->m_pathTargetX
                 && currHero->m_y == currHero->m_pathTargetY)
                || (interrupted && !g_config.m_showRoute) || eventCell) {
                hideRoute(0, 1, 1);
            } else if (m_advCommand == ADV_COMMAND_WALK_ROUTE || g_config.m_showRoute) {
                showRoute(0, 1, 1);
            }

            stopCursor(true);

            if (eventCell) {
                doEvent(eventCell, triggerPoint);
                triggerPoint.m_x = -1;
                eventCell = NULL;
                reseed(0, 0);
            }

            forceNewHover();
            g_mouseManager->showPointer(true);
            g_soundManager->switchAmbientMusic(g_terrainMusicIds[m_lastTerrain]);

            checkDimHero();
        }
        break;

    case ADV_COMMAND_VIEW_OBSCURED_TOWN:
        demobilizeCurrHero(false, true);
        g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        newTown = currHero->getObscuredTown();  // DC 1398, Mac 0x8920 call it directly
        newTown->view(0);
        eventCell = NULL;
        break;

    case ADV_COMMAND_VIEW_TOWN:
        if (g_currentPlayer->isLocalHuman())
            demobilizeCurrHero(false, true);
        g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        {
            // Before normalization: localPlayer.
            playerData* viewingPlayer = g_game->getLocalPlayer();
            if (viewingPlayer && viewingPlayer->m_currTownId != -1) {
                // Before normalization: currTown.
                town* viewedTown = g_game->getTown(viewingPlayer->m_currTownId);
                // DC 1420 stores the town cell in eventCell before 1423 clears it.
                eventCell = getCell(viewedTown->getLocation());
                viewedTown->view(0);
                eventCell = NULL;
            }
        }
        break;

    case ADV_COMMAND_VIEW_HERO: {
        // Before normalization: localPlayer.
        playerData* viewingPlayer = g_game->getLocalPlayer();
        if (viewingPlayer && viewingPlayer->m_currHeroId != -1) {
            // Before normalization: currHero.
            hero* currentHero = g_game->getHero(viewingPlayer->m_currHeroId);
            g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            if (g_lowMemory)
                setEnvironmentOrigin(type_point(-1, -1, 0), 1);
            trimLoopingSounds(0);
            heroView(viewingPlayer->m_currHeroId, 0, 0, 0);
            if (g_lowMemory)
                setEnvironmentOrigin(getMapCenter(), 1);
            if (g_remoteOn && g_dPlay) {
                // Before normalization: pNetMsgHandler.
                CNetMsgHandler* handler = g_dPlay->getNetMsgHandler();
                if (handler)
                    handler->setInPopup(0);
            }
            redrawAdvScreen(1, 0);
        }
        break;
    }

    case ADV_COMMAND_SELECT_HERO: {
        setHeroContext(getCell(get_mouse_map_point())->m_extraInfo, 0,
                       !g_currentPlayer->isLocalHuman(), true);
        break;
    }

    case ADV_COMMAND_SELECT_TOWN: {
        setTownContext(getCell(get_mouse_map_point())->m_extraInfo,
                       !g_currentPlayer->isLocalHuman(), true);
        break;
    }

    case ADV_COMMAND_SHIPYARD: {
        g_mouseManager->showPointer(false);
        g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        doEventShipyard(getCell(get_mouse_map_point()), get_mouse_map_point(),
                        g_currentPlayer->isLocalHuman());
        updateRadar(true, true, false, false, false);
        completeDraw(false);
        this->updateScreen(0, 0);
        g_soundManager->switchAmbientMusic(g_terrainMusicIds[m_lastTerrain]);
        break;
    }
    }

    m_advCommand = ADV_COMMAND_NONE;
    m_lastHoverX = m_lastHoverY = -1;
    return eventCell;
}

// DC advmgr.cpp:1568/1575/1625/1629 names ElapsedSince, get_map_center,
// IsPast and UpdateScreen in this order.
VA(0x004087b0, 0x487)
DC_ADDRESS(0x008644, 0x52a)
MAC_ADDRESS(0x008c9c, 0x4a8)
int advManager::main(message& msg)
{
    if (m_status == STATUS_SUSPENDED)
        return 0;

    if (g_gameOver) {
        msg.m_id = MESSAGE_EXECUTIVE;
        msg.m_codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
        return MESSAGE_DISPATCH_FORWARD;
    }

    if (g_turnDuration.isExpired()) {
        // Row 202 of the general text, the turn-timer expiry notice. No
        // surviving symbol names the row.
        normalDialogTimeOut((*g_generalText)[GENERAL_TEXT_TURN_TIME_EXPIRED],
                            NORMAL_DIALOG_DEFAULT, 15000, -1, -1,
                            -1, 0, -1, 0, -1, -1, 0);
        g_turnDuration.clear();
        g_game->nextPlayer();
        return 0;
    }

    if (m_netMsgHandler)
        m_netMsgHandler->checkHandleNet(0, NULL);

    if ((!g_currentPlayer->isHuman()
         || (g_goSolo && g_netLocalGamePos == g_soloPos))
        && (!g_remoteOn
            || g_game->isLastHuman(g_game->getLocalPlayerGamePos())
            || (g_goSolo && g_netLocalGamePos == g_soloPos))) {
        if (g_goSolo && g_netLocalGamePos == g_soloPos) {
            g_currentPlayer->m_isHuman = 0;
            g_currentPlayer->m_isLocal = 0;
        }
        g_philAI->doAI(g_netLocalGamePos);
        if (g_goSolo && g_netLocalGamePos == g_soloPos) {
            g_currentPlayer->m_isHuman = 1;
            g_currentPlayer->m_isLocal = 1;
            if (!g_remoteOn)
                g_mapVisibilityBit = 0xff;
        }
        g_game->nextPlayer();
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (g_foregroundApp)
        checkScreenScroll();

    if (!g_noSound && g_config.m_musicVolume) {
        unsigned long ambientStamp = g_forceSwitchMusic;
        if (ambientStamp && GameTime::elapsedSince(ambientStamp) > 6000) {
            g_forceSwitchMusic = 0;
            g_soundManager->switchAmbientMusic(g_terrainMusicIds[m_lastTerrain]);

            setEnvironmentOrigin(getMapCenter(), 1);
        }
    }

    bool exitFlag;
    int result;
    NewmapCell* eventCell;
    type_point triggerPoint;
    result = MESSAGE_DISPATCH_CONSUME;
    exitFlag = false;
    eventCell = NULL;

    if (msg.m_id != MESSAGE_NONE) {
        switch (msg.m_id) {
        case MESSAGE_KEY_DOWN:
            result = processKeyPress(msg, exitFlag, triggerPoint,
                                     eventCell);
            break;

        case MESSAGE_MOUSE_MOVE:
            result = processHover(msg.m_mouseX, msg.m_mouseY);
            break;

        case MESSAGE_WIDGET:
            switch (msg.m_codeX) {
            case widget::WIDGET_SELECT:
                result = processSelect(msg, triggerPoint, eventCell);
                break;

            case widget::WIDGET_DESELECT:
                if (!(msg.m_qualifier & MESSAGE_MODIFIER_RIGHT))
                    result = processDeSelect(msg, exitFlag, triggerPoint,
                                             eventCell);
                break;

            case widget::WIDGET_RIGHT_SELECT:
                if (msg.m_qualifier & MESSAGE_MODIFIER_RIGHT) {
                    if (!m_advWindow->processRightSelect(&msg))
                        result = processSelect(msg, triggerPoint,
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
            g_timers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT];
        if (GameTime::isPast(lastFrame)) {
            m_cursorFrameCount = 0;
            completeDraw(false);
            updateScreen(1, 0);
        }
    }

    if (eventCell)
        doEvent(eventCell, triggerPoint);

    if (g_gameOver || exitFlag) {
        msg.m_id = MESSAGE_EXECUTIVE;
        msg.m_codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return result;
}

bool saveGame(bool campaignWinMode);

// E:\gamedcs\advmgr.cpp:1688
// Original publics prove const message& and bool& exitFlag. The direction
// initializer precedes the chat-focus guard (DC1690/1692). The arms follow
// source order, including the clockwise keypad directions: DC1711..1764
// places those arms before the other commands, then DC1890..1928 places
// movement after the switch, guarded by moveDir; scrolling and direction
// assignment join before the keypad break (DC1718..1722), and other command
// arms also break to the final guard.
// DC1898 constructs walkTrigger inside ValidMove's successful arm before
// HideRoute. SPACE is Complete-only.
VA(0x00408c40, 0xB9D)
DC_ADDRESS(0x008b70, 0x7c0)
MAC_ADDRESS(0x009144, 0x8ec)  // anchor-callee
int advManager::processKeyPress(const message& msg, bool& exitFlag, type_point& triggerPoint, NewmapCell*& peventCell)
{
    int moveDir = -1;
    if (m_advWindow->m_chatEdit->m_hasFocus)
        return 0;

    playerData* localPlayer = g_game->getLocalPlayer();
    bool waitingPlayer = !g_currentPlayer->isLocalHuman();
    hero* currHero;
    if (localPlayer->m_currHeroId != -1)
        currHero = g_game->getHero(localPlayer->m_currHeroId);
    else
        currHero = NULL;

    switch (msg.m_codeX) {
    case KEYCODE_SPACE: {
        if (!currHero)
            break;
        if (waitingPlayer)
            break;

        if (!m_curHeroMobile) {
            hideRoute(1, 0, 1);
            setHeroContext(localPlayer->m_currHeroId, 0, false, true);
        }

        type_point heroPoint = currHero->getLocation();

        NewmapCell* standingOn = getCell(heroPoint);
        if (!standingOn->m_isTrigger)
            break;
        if (standingOn->m_type == ANCHOR_POINT)
            break;

        doEvent(standingOn, currHero->getLocation());
        break;
    }

    case KEYCODE_KP_8:
        if (msg.m_qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            screenScroll(0, 0);
        } else {
            moveDir = 0;
        }
        break;

    case KEYCODE_KP_9:
        if (msg.m_qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            screenScroll(1, 0);
        } else {
            moveDir = 1;
        }
        break;

    case KEYCODE_KP_6:
        if (msg.m_qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            screenScroll(2, 0);
        } else {
            moveDir = 2;
        }
        break;

    case KEYCODE_KP_3:
        if (msg.m_qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            screenScroll(3, 0);
        } else {
            moveDir = 3;
        }
        break;

    case KEYCODE_KP_2:
        if (msg.m_qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            screenScroll(4, 0);
        } else {
            moveDir = 4;
        }
        break;

    case KEYCODE_KP_1:
        if (msg.m_qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            screenScroll(5, 0);
        } else {
            moveDir = 5;
        }
        break;

    case KEYCODE_KP_4:
        if (msg.m_qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            screenScroll(6, 0);
        } else {
            moveDir = 6;
        }
        break;

    case KEYCODE_KP_7:
        if (msg.m_qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            screenScroll(7, 0);
        } else {
            moveDir = 7;
        }
        break;

    case KEYCODE_D:
        if (waitingPlayer)
            break;
        if (!g_game->getCurrHero())
            break;
        processSearch(-1, -1, -1);
        break;

    case KEYCODE_P:
        viewPuzzle();
        break;

    case KEYCODE_V:
        viewWorld(0, eMasteryNone);
        break;

    case KEYCODE_N:
        if (g_game->isMultiplayer())
            break;
        // Rows 68/69/70 are the new-game, load-game and exit confirms;
        // their enum names describe those roles because no source symbol survives.
        normalDialog((*g_generalText)[GENERAL_TEXT_RESTART_GAME_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (g_windowManager->m_dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        exitFlag = true;
        g_gameCommand = SYSOPT_COMMAND_101;
        break;

    case KEYCODE_L:
        if (g_game->isMultiplayer())
            break;
        normalDialog((*g_generalText)[GENERAL_TEXT_LOAD_GAME_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (g_windowManager->m_dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        exitFlag = true;
        g_gameCommand = SYSOPT_COMMAND_102;
        break;

    case KEYCODE_ESCAPE:
        videoPause();
        normalDialog((*g_generalText)[GENERAL_TEXT_QUIT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        videoResume();
        if (g_windowManager->m_dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        exitFlag = true;
        g_gameCommand = SYSOPT_COMMAND_108;
        break;

    case KEYCODE_S:
        saveGame(false);
        break;

    case KEYCODE_I:
        g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        g_game->showScenInfo();
        if (g_windowManager->m_dialogReturn != SYSOPT_COMMAND_111)
            break;
        normalDialog((*g_generalText)[GENERAL_TEXT_RESTART_GAME_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (g_windowManager->m_dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        g_gameCommand = SYSOPT_QUIT;
        exitFlag = true;
        break;

    case KEYCODE_T: {
        int townId = localPlayer->nextTown();
        if (townId == -1)
            break;
        if (!waitingPlayer)
            hideRoute(1, 0, 1);
        setTownContext(townId, waitingPlayer, true);
        break;
    }

    case KEYCODE_ENTER:
        if (localPlayer->m_currTownId != -1) {
            m_advCommand = ADV_COMMAND_VIEW_TOWN;
            doAdvCommand(triggerPoint);
            break;
        }
        if (localPlayer->m_currHeroId == -1)
            break;
        if (m_curHeroMobile) {
            m_advCommand = ADV_COMMAND_VIEW_HERO;
            doAdvCommand(triggerPoint);
            break;
        }
        if (!waitingPlayer)
            hideRoute(1, 0, 1);
        setHeroContext(localPlayer->m_currHeroId, 0, waitingPlayer, true);
        break;

    default:
        break;
    }
    if (moveDir >= 0 && !waitingPlayer
        && g_game->getCurrHeroId() != -1) {
        // DC1892 records a const pointer in this movement scope. Complete
        // also writes the path target, so its pointee must remain mutable.
        hero* const walker = g_game->getCurrHero();
        if (validMove(g_game->getCurrHero(), moveDir, 0, true)) {
            type_point walkTrigger;
            int noMove;
            int foughtBattle;

            hideRoute(1, 1, 1);

            g_mouseManager->hidePointer();
            walker->m_pathTargetX = walker->m_x + g_normalDirTable[moveDir].m_x;
            walker->m_pathTargetY = walker->m_y + g_normalDirTable[moveDir].m_y;
            walker->m_pathTargetZ = walker->m_z;

            peventCell = moveHero(moveDir, true, walkTrigger, &noMove, false,
                                   &foughtBattle, false);
            m_advWindow->updateHeroLocator(-1, true, true);
            g_mouseManager->showPointer(true);
            g_soundManager->switchAmbientMusic(g_terrainMusicIds[m_lastTerrain]);

            if (peventCell) {
                stopCursor(true);
                doEvent(peventCell, walkTrigger);
                peventCell = NULL;
            }
            reseed(0, 0);

            forceNewHover();
            updBottomView(true, true, true);

            checkDimHero();
        }
    }
    return 1;
}

// The tail runs on EVERY path, including the ones that dispatched: a
// right-click (MESSAGE_MODIFIER_RIGHT in the qualifier) on any id in the
// help band pops the general-text row through kb's NormalDialog. The
// function always returns 1. DC line 1981 retains HideRoute(1, 0, 1) in
// the town arm, and DC advmgr.cpp:1939 proves the three reference
// parameters.
VA(0x004097e0, 0x290)
DC_ADDRESS(0x009330, 0x2e4)
MAC_ADDRESS(0x009a30, 0x23c)
int advManager::processSelect(const message& msg, type_point& triggerPoint, NewmapCell*& peventCell)
{
    playerData* localPlayer = g_game->getLocalPlayer();
    bool waitingPlayer = !g_currentPlayer->isLocalHuman();

    switch (msg.m_codeY) {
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
        int heroSlot = msg.m_codeY - TAdventureMapWindow::HERO_0_ID;
        if (heroSlot > TAdventureMapWindow::NUM_HERO_BUTTONS - 1)
            heroSlot = msg.m_codeY - TAdventureMapWindow::HERO_LOCATOR_0_ID;
        int heroId = localPlayer->m_heroes[m_advWindow->m_topHero + heroSlot];
        if (heroSlot < localPlayer->m_numHeroes) {
            if (heroId == localPlayer->m_currHeroId) {
                m_advCommand = ADV_COMMAND_VIEW_HERO;
                doAdvCommand(triggerPoint);
            } else {
                setHeroContext(heroId, 0, waitingPlayer, true);
            }
        }
        break;
    }

    case TAdventureMapWindow::TOWN_0_ID:
    case TAdventureMapWindow::TOWN_1_ID:
    case TAdventureMapWindow::TOWN_2_ID:
    case TAdventureMapWindow::TOWN_3_ID:
    case TAdventureMapWindow::TOWN_4_ID: {
        int townSlot = msg.m_codeY - TAdventureMapWindow::TOWN_0_ID;
        int townId = localPlayer->m_townIds[m_advWindow->m_topTown + townSlot];
        if (!waitingPlayer)
            hideRoute(1, 0, 1);
        if (townId == localPlayer->m_currTownId) {
            m_advCommand = ADV_COMMAND_VIEW_TOWN;
            peventCell = doAdvCommand(triggerPoint);
        } else {
            setTownContext(townId, waitingPlayer, true);
        }
        break;
    }

    case TAdventureMapWindow::MAP_ID:
    case TAdventureMapWindow::CHAT_TEXT_ID:
        processMapSelect(msg, triggerPoint, peventCell);
        break;

    case TAdventureMapWindow::RADAR_ID:
        processRadarSelect(&msg);
        break;

    default:
        break;
    }

    if ((msg.m_qualifier & MESSAGE_MODIFIER_RIGHT)
        && msg.m_codeY >= ADV_HELP_ID_FIRST && msg.m_codeY <= ADV_HELP_ID_LAST) {
        // Row 110 is the only help string the whole adventure-button band
        // answers with; its enum name describes that role.
        normalDialog(g_generalText->GetText(GENERAL_TEXT_STATUS_WINDOW_HELP),
                     NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
    }
    return 1;
}

// DC lines 2187/2234 retain hideRoute(1, 0, 1)/(1, 0, 0), and lines
// 2288..2294 retain overrideBottomView; DC also names CheckDimNextHeroBut
// and get_map_center. DC advmgr.cpp:2152 proves all four reference
// parameters.
VA(0x00409a70, 0x641)
DC_ADDRESS(0x009a94, 0x6d4)
MAC_ADDRESS(0x009c6c, 0x5d4)
int advManager::processDeSelect(const message& msg, bool& exitFlag, type_point& triggerPoint, NewmapCell*& peventCell)
{
    playerData* localPlayer = g_game->getLocalPlayer();
    bool waitingPlayer = !g_currentPlayer->isLocalHuman();

    switch (msg.m_codeY) {
    case TAdventureMapWindow::QUEST_LOG_ID:
        doQuestLog(g_game->getLocalPlayerGamePos());
        break;

    case TAdventureMapWindow::HERO_UP_ID:
        m_advWindow->doHeroKnob(true);
        break;

    case TAdventureMapWindow::HERO_DOWN_ID:
        m_advWindow->doHeroKnob(false);
        break;

    case TAdventureMapWindow::TOWN_UP_ID:
        m_advWindow->doTownKnob(true);
        break;

    case TAdventureMapWindow::TOWN_DOWN_ID:
        m_advWindow->doTownKnob(false);
        break;

    case TAdventureMapWindow::SLEEP_ID: {
        hero* sleeper = g_game->getHero(localPlayer->m_currHeroId);
        if (sleeper) {
            sleeper->m_isSleeping = !sleeper->m_isSleeping;
            if (sleeper->m_isSleeping) {
                if (!waitingPlayer)
                    hideRoute(1, 0, 1);
                setHeroContext(localPlayer->nextHero(), 0, waitingPlayer, true);
                sleeper = g_game->getHero(localPlayer->m_currHeroId);
            }
            m_advWindow->setSleepImage(sleeper->m_isSleeping);
            checkDimNextHeroBut();
        }
        break;
    }

    case TAdventureMapWindow::MOVE_ID:
        m_advCommand = ADV_COMMAND_WALK_ROUTE;
        peventCell = doAdvCommand(triggerPoint);
        break;

    case TAdventureMapWindow::ADVENTURE_OPTIONS_ID:
        doAdventureOptions();
        if (g_windowManager->m_dialogReturn == SYSOPT_COMMAND_111) {
            normalDialog(g_generalText->GetText(GENERAL_TEXT_RESTART_GAME_PROMPT),
                         NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
            if (g_windowManager->m_dialogReturn == DIALOG_RETURN_ACCEPT) {
                g_gameCommand = SYSOPT_QUIT;
                exitFlag = true;
            }
        }
        break;

    case TAdventureMapWindow::SYSTEM_OPTIONS_ID:
        exitFlag = doSystemOptions();
        break;

    case TAdventureMapWindow::END_TURN_ID:
        if (!g_game->m_isTutorial && g_currentPlayer->hasMobileHero()
            && g_config.m_moveReminder) {
            // Row 56 is the "you still have heroes who can move" confirm;
            // its enum name describes that role.
            normalDialog(g_generalText->GetText(GENERAL_TEXT_END_TURN_HEROES_CAN_MOVE_PROMPT),
                         NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
            if (g_windowManager->m_dialogReturn == DIALOG_RETURN_ACCEPT)
                g_game->nextPlayer();
        } else {
            g_game->nextPlayer();
        }
        break;

    case TAdventureMapWindow::NEXT_HERO_ID:
        if (!waitingPlayer)
            hideRoute(1, 0, 0);
        setHeroContext(g_currentPlayer->nextHero(), 0, waitingPlayer, true);
        break;

    case TAdventureMapWindow::KINGDOM_OVERVIEW_ID: {
        if (g_lowMemory) {
            type_point invalidOrigin(-1, -1, 0);
            setEnvironmentOrigin(invalidOrigin, 1);
        }
        trimLoopingSounds(0);
        g_game->overview();

        int fadeOut = 1;
        if (g_overviewReturnAction == OVERVIEW_EXIT_TOWN) {
            demobilizeCurrHero(false, true);
            g_mouseManager->showPointer(true);
            g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            g_game->getTown(g_overviewReturnActionExtra)->view(1);
            fadeOut = 0;
        } else if (g_lowMemory) {
            setEnvironmentOrigin(getMapCenter(), 1);
        }
        redrawAdvScreen(1, 0);
        if (fadeOut)
            g_windowManager->fadeScreen(0, 4, 0);
        break;
    }

    case TAdventureMapWindow::CAST_SPELL_ID:
        checkCastSpell();
        break;

    case TAdventureMapWindow::ELEVATION_TOGGLE_ID:
        if (g_game->getNumMapLevels() > 1) {
            demobilizeCurrHero(false, true);
            m_radarOrigin.m_z = 1 - m_radarOrigin.m_z;
            m_advWindow->setElevationToggleImage(m_radarOrigin.m_z);
            redrawAdvScreen(1, 0);
        }
        break;

    default:
        break;
    }

    if (msg.m_codeY >= ADV_HELP_ID_FIRST && msg.m_codeY <= ADV_HELP_ID_LAST) {
        if (m_bottomViewOverride == BOTTOM_VIEW_2) {
            overrideBottomView(BOTTOM_VIEW_1, -1);
        } else if (m_bottomViewOverride != BOTTOM_VIEW_DEFAULT) {
            overrideBottomView(BOTTOM_VIEW_DEFAULT, -1);
        } else if (m_bottomViewType == BOTTOM_VIEW_2) {
            overrideBottomView(BOTTOM_VIEW_1, -1);
        } else {
            overrideBottomView(BOTTOM_VIEW_2, -1);
        }
        updBottomView(true, true, true);
    }
    return 1;
}

// DC lines 2373/2420 call UpdateScreen after each map repaint; lines
// 2410-2413 name the includes.h by-value max/min wrappers.
VA(0x0040a0c0, 0x50D)
DC_ADDRESS(0x00a168, 0x722)
MAC_ADDRESS(0x00a240, 0x59c)
void advManager::processRadarSelect(const message* msg)
{
    if (msg->m_qualifier & MESSAGE_MODIFIER_RIGHT) {
        normalDialog(g_generalText->GetText(GENERAL_TEXT_WORLD_MAP_HELP),
                     NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        return;
    }

    demobilizeCurrHero(false, true);

    float radarScale;
    switch (g_mapHeight) {
    case MAP_DIMENSION_SMALL:
        radarScale = 4.0f;
        break;
    case MAP_DIMENSION_MEDIUM:
        radarScale = 2.0f;
        break;
    case MAP_DIMENSION_LARGE:
        radarScale = 1.3333f;
        break;
    default:
        radarScale = 1.0f;
        break;
    }

    int mapY = static_cast<int>(
        (msg->m_mouseY - m_advWindow->m_radarWidget->m_y) / radarScale);
    int mapX = static_cast<int>(
        (msg->m_mouseX - m_advWindow->m_radarWidget->m_x) / radarScale);
    m_radarOrigin.m_x = mapX - HERO_VIEW_TILE_X;
    m_radarOrigin.m_y = mapY - HERO_VIEW_TILE_Y;

    if (m_radarOrigin.m_x < -HERO_VIEW_TILE_X)
        m_radarOrigin.m_x = -HERO_VIEW_TILE_X;
    if (m_radarOrigin.m_y < -HERO_VIEW_TILE_Y)
        m_radarOrigin.m_y = -HERO_VIEW_TILE_Y;
    if (m_radarOrigin.m_x > g_mapWidth - 10)
        m_radarOrigin.m_x = g_mapWidth - 10;
    if (m_radarOrigin.m_y > g_mapHeight - 9)
        m_radarOrigin.m_y = g_mapHeight - 9;

    updateRadar(true, true, false, false, false);
    completeDraw(false);
    updateScreen(0, 0);

    message dragMsg;
    message event;
    do {
        process1WindowsMessage();
        event = g_inputManager->getEvent();
        dragMsg = event;
        while (event.m_id != MESSAGE_LEFT_BUTTON_UP) {
            if (!event.m_id)
                break;
            if (event.m_id == MESSAGE_MOUSE_MOVE)
                dragMsg = event;
            process1WindowsMessage();
            event = g_inputManager->getEvent();
        }

        if (dragMsg.m_id == MESSAGE_MOUSE_MOVE) {
            if (dragMsg.m_codeX < m_advWindow->m_radarWidget->m_x)
                dragMsg.m_codeX = m_advWindow->m_radarWidget->m_x;
            if (dragMsg.m_codeX >= m_advWindow->m_radarWidget->m_x
                                    + m_advWindow->m_radarWidget->m_width)
                dragMsg.m_codeX = m_advWindow->m_radarWidget->m_x
                                + m_advWindow->m_radarWidget->m_width - 1;
            if (dragMsg.m_codeY < m_advWindow->m_radarWidget->m_y)
                dragMsg.m_codeY = m_advWindow->m_radarWidget->m_y;
            // Quirk: the y clamp ends at m_width (the radar is square).
            if (dragMsg.m_codeY >= m_advWindow->m_radarWidget->m_y
                                    + m_advWindow->m_radarWidget->m_height)
                dragMsg.m_codeY = m_advWindow->m_radarWidget->m_y
                                + m_advWindow->m_radarWidget->m_width - 1;

            g_mouseManager->main(dragMsg);

            int dragY = static_cast<int>(
                (dragMsg.m_codeY - m_advWindow->m_radarWidget->m_y) / radarScale);
            int dragX = static_cast<int>(
                (dragMsg.m_codeX - m_advWindow->m_radarWidget->m_x) / radarScale);
            dragX = max(dragX, 0);
            dragX = min(dragX, g_mapWidth - 1);
            dragY = max(dragY, 0);
            dragY = min(dragY, g_mapWidth - 1);  // g_mapWidth: maps are square
            m_radarOrigin.m_x = dragX - HERO_VIEW_TILE_X;
            m_radarOrigin.m_y = dragY - HERO_VIEW_TILE_Y;

            updateRadar(true, true, false, false, false);
            completeDraw(false);
            updateScreen(0, 0);
            dragMsg.m_id = 0;
        }
    } while (event.m_id != MESSAGE_LEFT_BUTTON_UP);
}

// E:\gamedcs\advmgr.cpp:2434
// DC proves const message&, type_point&, NewmapCell*&, the const pathCell*
// const local, and int object-dispatch locals. Line 2460 passes a named
// point snapshot to GetCell; later movement operations reread
// m_lastMapHover after opaque calls. DC 2534..2557 scopes the current-hero
// command and path handling as if/else; the later HERO/TOWN/SHIPYARD
// dispatch is an if-chain in source order.
VA(0x0040a5d0, 0x606)
DC_ADDRESS(0x00a88c, 0x6ae)
MAC_ADDRESS(0x00a7dc, 0x648)  // anchor-callee
void advManager::processMapSelect(const message& msg, type_point& triggerPoint, NewmapCell*& peventCell)
{
    int visibilityBit = 1 << g_game->getLocalPlayerGamePos();
    playerData* player = g_game->getLocalPlayer();

    type_point point = m_lastMapHover;
    if (!point.isValid())
        return;

    m_lastHoverX = m_lastMapHover.m_x - m_radarOrigin.m_x;
    m_lastHoverY = m_lastMapHover.m_y - m_radarOrigin.m_y;

    unsigned char visible;
    if (getMapExtra(point) & visibilityBit)
        visible = 1;
    else
        visible = 0;

    NewmapCell* cell = getCell(point);

    if (msg.m_qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (!visible) {
            quickInfo(m_lastHoverX, m_lastHoverY, m_lastMapHover.m_z);
            return;
        }

        int objType;
        int objIndex;
        if (g_currentPlayer == player
            && m_lastHoverX == HERO_VIEW_TILE_X
            && m_lastHoverY == HERO_VIEW_TILE_Y
            && g_game->getCurrHeroId() != -1 && m_curHeroMobile) {
            objIndex = g_game->getCurrHeroId();
            objType = HERO;
        } else {
            objType = cell->m_type;
            objIndex = cell->m_extraInfo;
        }

        switch (objType) {
        case HERO:
            heroQuickView(objIndex, m_lastHoverX * 32, m_lastHoverY * 32, true);
            return;
        case GARRISON:
            garrisonQuickView(objIndex, m_lastHoverX * 32, m_lastHoverY * 32);
            return;
        case TOWN:
            townQuickView(objIndex, m_lastHoverX * 32, m_lastHoverY * 32, true);
            return;
        case MONSTER:
            monsterQuickView(cell, m_lastHoverX, m_lastHoverY);
            return;
        default:
            quickInfo(m_lastHoverX, m_lastHoverY, m_lastMapHover.m_z);
            return;
        }
    }

    if (!visible)
        return;

    hero* currHero = NULL;
    int heroMobile = 0;
    playerData* thisPlayer = g_game->getLocalPlayer();
    if (thisPlayer->m_currHeroId != -1) {
        currHero = g_game->getHero(thisPlayer->m_currHeroId);
        heroMobile = currHero->isMobile();
    }
    if (currHero && currHero->m_z == m_lastMapHover.m_z) {
        if (currHero->m_x == m_lastMapHover.m_x && currHero->m_y == m_lastMapHover.m_y) {
            m_advCommand = ADV_COMMAND_VIEW_HERO;
            doAdvCommand(triggerPoint);
        } else {
            const pathCell* const pathAt =
                g_searchArray->getCell(m_lastMapHover, false);
            if (g_currentPlayer->isLocalHuman() && pathAt && pathAt->m_visited) {
                if (!heroMobile
                    || (msg.m_qualifier & MESSAGE_MODIFIER_CONTROL_KEYS)
                    || (g_config.m_showRoute
                        && (currHero->m_pathTargetX != m_lastMapHover.m_x
                            || currHero->m_pathTargetY != m_lastMapHover.m_y))) {
                    currHero->m_pathTargetX = m_lastMapHover.m_x;
                    currHero->m_pathTargetY = m_lastMapHover.m_y;
                    currHero->m_pathTargetZ = m_lastMapHover.m_z;
                    showRoute(1, 1, 1);
                    return;
                }
            }
            peventCell = doAdvCommand(triggerPoint);
        }
        return;
    }

    int myPos = g_game->getLocalPlayerGamePos();
    int clickedType = cell->m_type;
    int clickedIndex = cell->m_extraInfo;

    if (clickedType == HERO) {
        if (clickedIndex == g_game->getLocalPlayer()->m_currHeroId) {
            m_advCommand = ADV_COMMAND_VIEW_HERO;
            doAdvCommand(triggerPoint);
            return;
        }
        if (myPos != g_game->getHero(clickedIndex)->m_owner)
            return;
        bool waitingPlayer = !g_currentPlayer->isLocalHuman();
        setHeroContext(clickedIndex, 0, waitingPlayer, true);
        return;
    }

    if (clickedType == TOWN) {
        if (clickedIndex == g_game->getLocalPlayer()->m_currTownId) {
            m_advCommand = ADV_COMMAND_VIEW_TOWN;
            peventCell = doAdvCommand(triggerPoint);
            return;
        }
        if (clickedIndex == -1)
            return;
        town* clickedTown = g_game->getTown(clickedIndex);
        bool waitingPlayer = !g_currentPlayer->isLocalHuman();
        if (g_game->onSameTeam(g_curWatchPlayer, clickedTown->m_owner)
            || m_debugViewAll)
            setTownContext(clickedIndex, waitingPlayer, true);
        return;
    }

    if (clickedType == SHIPYARD)
        peventCell = doAdvCommand(triggerPoint);
}

// Original: advManager::ProcessMapSelect2; advmgr.cpp:2624
// The separate fallback selection interface is retained without a retail
// VA claim; DC line 2558 calls it after the current-hero DoAdvCommand
// assignment, an older-build call Complete does not make.
DC_ADDRESS(0x00af3c, 0x2ca)
void advManager::processMapSelect2(const message& msg, type_point& triggerPoint,
                                   NewmapCell*& eventCell)
{
    int playerBit = 1 << g_game->getLocalPlayerGamePos();
    playerData* player = g_game->getLocalPlayer();
    type_point point = m_lastMapHover;
    if (!point.isValid())
        return;
    m_lastHoverX = m_lastMapHover.m_x - m_radarOrigin.m_x;
    m_lastHoverY = m_lastMapHover.m_y - m_radarOrigin.m_y;
    unsigned char visible = (getMapExtra(point) & playerBit) != 0;
    NewmapCell* currCell = getCell(point);
    int localPlayer = g_game->getLocalPlayerGamePos();
    int type = currCell->m_type;
    int id = currCell->m_extraInfo;
    if (type == HERO) {
        if (id == g_game->getLocalPlayer()->m_currHeroId) {
            m_advCommand = ADV_COMMAND_VIEW_HERO;
            doAdvCommand(triggerPoint);
        } else if (localPlayer == g_game->getHero(id)->m_owner) {
            bool waiting = !g_currentPlayer->isLocalHuman();
            setHeroContext(id, 0, waiting, true);
        }
    }
    if (type == TOWN) {
        if (id == g_game->getLocalPlayer()->m_currTownId) {
            m_advCommand = ADV_COMMAND_VIEW_TOWN;
            eventCell = doAdvCommand(triggerPoint);
        } else if (id != -1) {
            town* currentTown = g_game->getTown(id);
            bool waiting = !g_currentPlayer->isLocalHuman();
            if (g_game->onSameTeam(g_curWatchPlayer, currentTown->m_owner)
                || m_debugViewAll)
                setTownContext(id, waiting, true);
        }
    }
    if (type == SHIPYARD)
        eventCell = doAdvCommand(triggerPoint);
}

// Dreamcast records set_town_help, set_hero_help and set_pyramid_help as
// external (S_GPROC32) advmgr.obj procedures. Retail expands each at its
// call sites and /OPT:REF drops the unreferenced bodies.
DC_ADDRESS(0x00b208, 0x50)
MAC_ADDRESS(0x00ae24, 0x6c)
void setTownHelp(char* buffer, const NewmapCell* cell)
{
    const town* mapTown = g_game->getTown(cell->m_extraInfo);
    const char* townTypeName = townManager::getTownTypeName(cell->m_objectIndex);
    const char* townName = mapTown->m_name.c_str();
    sprintf(buffer, DATA_COMPGEN(
        0x0065f3d4, rolloverTownFormat, "%s, %s"),
        townName, townTypeName);
}

DC_ADDRESS(0x00b258, 0x60)
MAC_ADDRESS(0x00ae90, 0x98)
void setHeroHelp(char* buffer, const NewmapCell* cell)
{
    hero* mapHero = g_game->getHero(cell->m_extraInfo);
    sprintf(buffer,
            g_generalText->GetText(GENERAL_TEXT_HERO_ROLLOVER_FORMAT),
            mapHero->m_name, mapHero->getClassName());
}

DC_ADDRESS(0x00b2b8, 0x104)
MAC_ADDRESS(0x00af28, 0xf0)
void setPyramidHelp(
    char* buffer, const NewmapCell* cell, const hero* currentHero,
    const char* separator)
{
    strcpy(buffer, g_quickViewText[PYRAMID]);
    if (cell->m_isTrigger && currentHero) {
        strcat(buffer, separator);
        if (cell->playerKnowsCell(currentHero->m_owner))
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

DC_ADDRESS(0x00baac, 0x96)
MAC_ADDRESS(0x00b948, 0x100)
static void setWagonHelpText(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, g_quickViewText[WAGON]);
    if (cell->m_isTrigger) {
        strcat(buffer, separator);
        if (cell->playerKnowsCell(g_netLocalGamePos))
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

DC_ADDRESS(0x00bb44, 0xbc)
MAC_ADDRESS(0x00ba48, 0x100)
static void setTombHelpText(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, g_quickViewText[WARRIOR_TOMB]);
    if (cell->m_isTrigger) {
        strcat(buffer, separator);
        if (cell->playerKnowsCell(g_netLocalGamePos))
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

// Both callers' copies look like a ternary: SetRolloverText's arm
// (+0x1ca4, 0xb6 B) and QuickInfo's (+0x1f73, the same 0xb6) each hoist
// `gpGeneralText->m_texts` OUT of the branch - `mov eax,[gpGeneralText] /
// shl edx,2 / mov eax,[eax+0x20] / test dx,dx` - which only a common
// subexpression across the two GetText arms produces; the if/else spelling
// duplicates the load into each arm. Failed probe: on its own the ternary
// scored better (2026-09-06: SetRolloverText 96.0784 -> 96.8953, QuickInfo
// 95.0826 -> 95.8819), but with the WINDMILL ternary below it lowers both
// (2026-11-28: QuickInfo 95.11, SetRolloverText 95.55), so the if/else is
// kept.
DC_ADDRESS(0x00bc00, 0xac)
MAC_ADDRESS(0x00bb48, 0x114)
static void setWaterWheelHelpText(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, g_quickViewText[WATER_WHEEL]);
    if (cell->m_isTrigger && cell->playerKnowsCell(g_netLocalGamePos)) {
        strcat(buffer, separator);
        short gold = (cell->m_extraInfo & 0x1f) * 500;
        if (gold == 0)
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

// Retail's WINDMILL keeps TWO complete strcat expansions (+0x1e8a, 0xf4 B),
// each loading gpGeneralText itself and into a DIFFERENT register (ecx then
// eax), which reads as if/else rather than a ternary.  The ternary spelling
// measures best here with WATER_WHEEL as if/else (2026-11-28): QuickInfo
// 98.21 -> 98.96 and SetRolloverText 98.14 -> 98.86 against the if/else that
// commit 2bb943d19 introduced.  Base still reuses the dead cell register (ebx)
// for amount where retail takes eax, so its visited load lands in eax (retail
// ecx) and the WAGON/PYRAMID/WARRIOR_TOMB tails into these copies do not merge:
// that register choice is the open residual.
DC_ADDRESS(0x00bcac, 0xd8)
MAC_ADDRESS(0x00bc5c, 0x114)
static void setWindmillHelpText(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, g_quickViewText[WINDMILL]);
    if (cell->m_isTrigger && cell->playerKnowsCell(g_netLocalGamePos)) {
        strcat(buffer, separator);
        unsigned long amount = cell->m_extraInfo >> 13;
        strcat(buffer,
               (amount & 0xf) == 0
                   ? g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT)
                   : g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

// DC advmgr.cpp:3054..3058 gives this ordinary constructor and its three
// zero stores in member order. Retail's SetRolloverText/QuickInfo expand
// those stores before getTriggerCell; retain the constructor boundary
// instead of aggregate-initializing its implementation in both callers.
DC_ADDRESS(0x00beac, 0x1a)
MAC_ADDRESS(0x00bf14, 0x14)
type_cell_adjuster::type_cell_adjuster()
{
    m_obscuringHero = NULL;
    m_obscuringBoat = NULL;
    m_mobileHero = NULL;
}

// Retail-reconstructed. The body consolidates repeated creature
// slots before choosing either a detailed seven-slot list or one approximate
// size/name pair. The detailed form stops at the first empty consolidated
// slot. Its caller set is the creature-bank help group and QuickInfo; no
// Dreamcast standalone copy survives, so the name is role-derived. The
// prefix assigns rather than appends (result is empty there, so the two
// are the same).
VA(0x0040abe0, 0x37D)
MAC_ADDRESS(0x00b018, 0x290)
std::string getArmyHelpText(const armyGroup* source,
                              unsigned char showFullList)
{
    armyGroup consolidatedArmy;
    consolidatedArmy.initialize();
    int i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (source->m_armies[i] != CREATURE_NONE)
            consolidatedArmy.add(source->m_armies[i], source->m_numTroops[i], -1);
    }

    std::string result;
    result = g_generalText->GetText(GENERAL_TEXT_ARMY_HELP_PREFIX);
    result += " ";
    if (showFullList) {
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            if (consolidatedArmy.m_armies[i] == CREATURE_NONE)
                break;
            if (i > 0) {
                result += ", ";
                result += g_generalText->GetText(
                    GENERAL_TEXT_ARMY_ENTRY_SEPARATOR);
            }
            result += armyGroup::getArmySizeName(
                consolidatedArmy.m_numTroops[i], 2);
            result += " ";
            result += getArmyName(consolidatedArmy.m_armies[i], 2);
        }
    } else {
        int amount = consolidatedArmy.getCreatureTotal();
        const char* armyName;
        if (consolidatedArmy.m_armies[1] == CREATURE_NONE) {
            armyName = getArmyName(consolidatedArmy.m_armies[0], 2);
        } else {
            armyName = g_generalText->GetText(GENERAL_TEXT_GENERIC_CREATURE_PLURAL);
        }
        result += armyGroup::getArmySizeName(amount, 2);
        result += " ";
        result += armyName;
    }
    return result;
}

VA(0x0040af60, 0x4A)
DC_ADDRESS(0x00bec8, 0x54)
MAC_ADDRESS(0x00bf28, 0x54)
type_cell_adjuster::~type_cell_adjuster()
{
    restoreCell();
}

// DC advmgr.cpp:3075/3077/3100 names GetCurrHeroId, GetCurrHero and GetBoat.
VA(0x0040afb0, 0x12F)
DC_ADDRESS(0x00bf1c, 0x11c)
MAC_ADDRESS(0x00bf7c, 0x158)
NewmapCell* type_cell_adjuster::getTriggerCell(NewmapCell* mapCell, int x, int y)
{
    restoreCell();

    if (x == advManager::HERO_VIEW_TILE_X && y == advManager::HERO_VIEW_TILE_Y
            && g_game->getCurrHeroId() != -1) {
        m_mobileHero = g_game->getCurrHero();
        if (m_mobileHero && !m_mobileHero->isOnMap()) {
            m_mobileHero->obscureCell();
            return mapCell;
        }
        m_mobileHero = NULL;
    }

    NewmapCell* triggerCell = mapCell->getTriggerCell();
    if (!triggerCell || triggerCell == mapCell)
        return mapCell;

    if (triggerCell->m_type != mapCell->m_type) {
        if (triggerCell->m_type == HERO) {
            m_obscuringHero = g_game->getHero(triggerCell->m_extraInfo);
            m_obscuringHero->restoreCell();
        } else if (triggerCell->m_type == BOAT) {
            m_obscuringBoat = g_game->getBoat(triggerCell->m_extraInfo);
            m_obscuringBoat->restoreCell();
        }
    }
    return triggerCell;
}

// DC advmgr.cpp:3111..3127 proves the ordinary helper and its three
// conditional restores; inlined in the destructor, getTriggerCell and
// setRolloverText.
DC_ADDRESS(0x00c038, 0x5c)
MAC_ADDRESS(0x00c0d4, 0x80)
void type_cell_adjuster::restoreCell()
{
    if (m_obscuringHero) {
        m_obscuringHero->obscureCell();
        m_obscuringHero = NULL;
    }
    if (m_obscuringBoat) {
        m_obscuringBoat->obscureCell();
        m_obscuringBoat = NULL;
    }
    if (m_mobileHero) {
        m_mobileHero->restoreCell();
        m_mobileHero = NULL;
    }
}

VA(0x0040b0e0, 0x64)
DC_ADDRESS(0x00c094, 0xa6)
MAC_ADDRESS(0x00c154, 0x94)
void advManager::drawRolloverText(char* text)
{
    union {
        char* m_pointer;
        int m_value;
    } extra;
    extra.m_pointer = text;
    m_advWindow->broadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  TAdventureMapWindow::ROLLOVER_TEXT_ID,
                                  extra.m_value);
    m_advWindow->drawWindow(false, TAdventureMapWindow::ROLLOVER_TEXT_ID,
                            TAdventureMapWindow::ROLLOVER_TEXT_ID);

    widget* rollover = m_advWindow->m_rolloverTextWidget;
    g_windowManager->updateScreen(m_advWindow->m_x + rollover->m_x,
                                  m_advWindow->m_y + rollover->m_y,
                                  rollover->m_width, rollover->m_height);
}

static void getCreatureBankHelpText(char* buffer, NewmapCell* cell,
    type_creature_bank_type type, long playerId, const char* separator,
    unsigned char showFullList);
static void setShrineHelpText(char* buffer, hero* currentHero, NewmapCell* cell,
    GlobalInfoFlags type, const char* separator1, const char* separator2);
static void setTreeHelpText(char* buffer, hero* currentHero, NewmapCell* cell,
    const char* separator1, const char* separator2);
static void setWitchHutHelpText(char* buffer, hero* currentHero,
    NewmapCell* cell, const char* separator1, const char* separator2);

// E:\gamedcs\advmgr.cpp:3146
// Source facts this body keeps:
// - Dreamcast CodeView's function-scope roster is visited, player,
//   iThisPlayer (thisPlayer), currHero, tempText[500], adjuster, playerbit
//   and infolevel. Per-case arena/dead-guy/lean-to/garden bit temporaries
//   would be invented: each arm's shift feeds the shared visited carrier,
//   and HILL_FORT and UNIVERSITY use the separate infolevel carrier. The
//   block names `thisHut` (CodeView 0x2664) for the SEER arm's SeerHutList
//   row, addressed once through that reference. The DC's `cTemp` buffers
//   and its `abandoned`/`guarded` pair do not transfer: Complete writes
//   g_text here, and the mine arm is the separate getMineHelpText body the
//   DC had inlined. DC `this_generator`/`type` are `mapGenerator`/
//   `generatorType`.
// - The explicit type_cell_adjuster restore at the foot of the body is a
//   statement, not a scope exit (see that site).
// - The thirteen visit-id shifts read the five-bit id field directly, as
//   Dreamcast's unoptimized SetRolloverText (advmgr.cpp:3199 onward) does:
//   it makes no GetItemId call and masks the loaded dword with 31. Retail
//   loads the dword at eleven sites (`mov ecx,[ebx] / and ecx,0x1f`, arena
//   at 0x40b286) and shares it with the full bit at the spring and garden
//   (0x40c08d, 0x40c3ce). Mac 0xc340/0xc344 sign-extends the id at every
//   site, which the direct read does not explain.
// - DC line 3160 guards the GetHero call with `curHero != -1` and line 3166
//   assigns the null hero; VC6 folds the accessor's own test into that guard.
// - SIREN/STABLES keep the whole visited-text operation inside the trigger/
//   hero guard: Mac 0xda80/0xda88 and 0xdb08/0xdb10 exit to 0xe068; retail
//   0x40c8a4/0x40c8af and 0x40c8f5/0x40c900 exit to 0x40d13b. Guarding
//   only the assignment would read an uninitialized visited on those exits.
// - visited keeps the raw visit mask and the spring/garden fullness is
//   tested in the condition: Complete retains the mask rather than a
//   normalized Boolean.
// - Dreamcast's listing fixes the statement shapes: currHero starts null
//   (line 3152), testCell itself receives get_trigger_cell's result (3171),
//   every guarded statement and case group is braced (line gaps and scope
//   depths, 3193..3213 for the arena), the trigger and hero tests nest, and
//   35 arms index gQuickViewText with testCell->type. VC6 folds that index
//   back to each arm's constant, but the reads count toward the root's
//   inline size: at cb 6179 the quest guard's string destructor kept its
//   _Tidy call (depth-2 budget 140 against 152), and retail's decisions need
//   cb 6669 or more; the root is at cb 6722. The helper-call arms (creature
//   banks, hero, pyramid, shrines, town, tree, wagon, tomb, wheel, windmill,
//   witch hut) have no case block: their call and break sit at the switch's
//   own depth (3316, 3420..3435, 3592 ...). Each sprintf and helper loads
//   its own format or separator literal (0x1ba104, 0x1ba108 ... in the
//   listing), so there are no shared format locals.
// - Both objects carry the switch's two tables inside the function
//   (retail's dword arm table at +0x20d8 and its 216-entry byte index table
//   at +0x21c4). Sorting the 59 arm addresses gives retail's source order of
//   the cases, and it is this file's, case for case; the arm indices follow
//   ascending case value on both sides. The difference is per-arm size.
//
// Residual (the call streams agree; the rest is branch joins). Per arm, as
// read from the tables at 96.95%: OBELISK -0x30, SIREN -0x11 and STABLES -5
// (one cross-jump knot: retail keeps OBELISK's visited sprintf in the arm,
// this build merges it into STABLES's copy); FOUNTAIN_OF_FORTUNE -0x18;
// WINDMILL -30 with WAGON/WARRIOR_TOMB/WATER_WHEEL +7/+6/+7 (those three
// cross-jump into WINDMILL's two blocks, and retail's entry points include
// the gpGeneralText load); PYRAMID +0x11 (the same knot through
// set_pyramid_help); MAGIC_SPRING and MYSTICAL_GARDEN -6 each (retail tests
// the second guard as a one-bit field, `shr ebx,0xa / test bl,1`, which VC6
// folds back to `test bh,4` from a shift spelling); NOTHING +6 (retail keeps
// the special-terrain strcpy inline and shares the empty-string one); and
// three small ones. QuickInfo shares the PYRAMID, WAGON, WARRIOR_TOMB,
// WATER_WHEEL and WINDMILL rows (the same inlined helpers). In branch
// count, this build has 184 conditionals before RET against retail's 188:
// three are the retail-inlined QUEST_GUARD temporary destructor (retail
// keeps the returned string in a dedicated [ebp-0x4c] EH local; this build
// uses the outgoing [ebp-0x240] area and calls _Tidy), the fourth retail's
// separate OBELISK visit test.
//
// Failed probes (each lower or byte-flat): reversing the special-terrain
// condition; binding the QUEST_GUARD string through a const reference (it
// canonicalizes to the rejected named-string object); a one-call inline
// helper around the QuestGuard copy; the real size() VERIFY (byte-flat);
// OBELISK spelled longhand, testing `obeliskFlags[...] & playerBit`
// directly (it buys retail's separate test, 184 -> 185 branches, but costs
// the arm's own shape); normalising that carrier to `(... & playerBit) !=
// 0`; naming LIGHTHOUSE's twice-read mine owner in the DC's `owner` local
// (retail re-reads it); moving the type_cell_adjuster declaration to the
// DC's slot order (between tempText and playerbit); reading the visit ids
// through the short accessor (it narrows each load to a byte).
VA(0x0040b150, 0x229C)
DC_ADDRESS(0x00c13c, 0x2c40)
MAC_ADDRESS(0x00c1e8, 0x1eb4)  // anchor-global
void advManager::setRolloverText(NewmapCell* testCell, int rx, int ry)
{
    if (m_advWindow->m_chatEdit->m_hasFocus)
        return;

    int visited;
    playerData* player;
    int thisPlayer;
    hero* currHero = NULL;
    char tempText[500];
    int playerBit;
    int infolevel;

    thisPlayer = g_game->getLocalPlayerGamePos();
    player = g_game->getLocalPlayer();
    playerBit = 1 << thisPlayer;
    if (player->m_currHeroId != -1) {
        currHero = g_game->getHero(player->m_currHeroId);
    } else {
        currHero = NULL;
    }

    type_cell_adjuster adjuster;
    testCell = adjuster.getTriggerCell(testCell, rx, ry);

    switch (testCell->m_type) {
    case NOTHING:
    case ANCHOR_POINT:
    case EVENT:
    case HOLY_GRAIL: {
        TAdventureObjectType special = testCell->getSpecialTerrain();
        if (special != NOTHING)
            strcpy(g_text, g_quickViewText[special]);
        else
            strcpy(g_text, DATA_COMPGEN(
                0x00691210, rolloverEmptyText, ""));
        break;
    }
    case ARENA: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            if (currHero) {
                visited = (currHero->m_arenaFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case BORDER_GATE:
    case BORDER_GUARD: {
        sprintf(g_text, DATA_COMPGEN(
            0x00660344, rolloverBorderFormat, "%s %s"),
            g_borderColorNames[testCell->m_objectIndex],
            g_quickViewText[testCell->m_type]);
        break;
    }
    case BORDER_TENT: {
        sprintf(g_text, DATA_COMPGEN(
            0x00660344, rolloverBorderFormat, "%s %s"),
            g_borderColorNames[testCell->m_objectIndex],
            g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            visited = (g_game->m_borderTentVisitFlags[testCell->m_objectIndex] & playerBit);
            if (visited) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
            } else {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
            }
            strcat(g_text, tempText);
        }
        break;
    }
    case BUOY: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(BuoyInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[BuoyInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_BUOY);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case CLOVER_FIELD: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(CloverFieldInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[CloverFieldInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_CLOVER_FIELD);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case CREATURE_BANK:
        getCreatureBankHelpText(g_text, testCell,
            type_creature_bank_type(testCell->m_objectIndex), g_curWatchPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    case CREATURE_GENERATOR_1: {
        // DC3321/3342 records generator&.
        generator& mapGenerator = g_game->m_generators[testCell->m_extraInfo];
        int owner = mapGenerator.getOwner();
        // DC3324/3345 records int.
        int generatorType = mapGenerator.m_genType;
        if (owner != -1) {
            sprintf(g_text, DATA_COMPGEN(
                0x0066033c, rolloverOwnedObjectFormat, "%s - %s"),
                g_creatureGenerator1RolloverNames[generatorType],
                g_ownedByColor[owner]);
        } else {
            strcpy(g_text, g_creatureGenerator1RolloverNames[generatorType]);
        }
        break;
    }
    case CREATURE_GENERATOR_4: {
        // DC3321/3342 records generator&.
        generator& mapGenerator = g_game->m_generators[testCell->m_extraInfo];
        int owner = mapGenerator.getOwner();
        // DC3324/3345 records int.
        int generatorType = mapGenerator.m_genType;
        if (owner != -1) {
            sprintf(g_text, DATA_COMPGEN(
                0x0066033c, rolloverOwnedObjectFormat, "%s - %s"),
                g_creatureGenerator4RolloverNames[generatorType],
                g_ownedByColor[owner]);
        } else {
            strcpy(g_text, g_creatureGenerator4RolloverNames[generatorType]);
        }
        break;
    }
    case DEAD_GUY: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            if (currHero) {
                visited = (player->m_deadGuyFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case DEFENSE_TOWER: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(DefenseTowerInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[DefenseTowerInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_defenseTowerFlags
                    & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case DERELICT_SHIP:
        getCreatureBankHelpText(g_text, testCell, CREATURE_BANK_DERELICT,
            g_curWatchPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    case SEPULCHER:
        getCreatureBankHelpText(g_text, testCell, CREATURE_BANK_SEPULCHER,
            g_curWatchPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    case SHIPWRECK:
        getCreatureBankHelpText(g_text, testCell, CREATURE_BANK_SHIPWRECK,
            g_curWatchPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    case DRAGON_CITY:
        getCreatureBankHelpText(g_text, testCell, CREATURE_BANK_DRAGON,
            g_curWatchPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    case QUEST_GUARD: {
        TQuestGuard& thisGuard =
            m_fullMap->m_questGuardList[testCell->m_extraInfo];
        strcpy(g_text,
               thisGuard.getRolloverText(g_curWatchPlayer).c_str());
        break;
    }
    case FAERIE_RING: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(FaerieRingInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[FaerieRingInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_FAERIE_RING);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    // DC3491 (ce94..cec4) adds four masked flag terms. Retail+0x8b1
    // likewise has four ANDs and three ADDs. Preserve the sum and DC's
    // operand order; both tested orders emit identical bytes under VC6.
    // The six-state query/sum family reproduced four objects. The sum
    // scores 96.1491% versus 96.2649% for the flattened mask because the
    // visited-format tail merges differently. The lower score is not
    // contrary source evidence. DC3477's separate GetInfoFlag assignment
    // below is byte-flat but remains present in the compiler input.
    case FOUNTAIN_OF_FORTUNE: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            // DC3477 assigns infolevel from GetInfoFlag before DC3479's
            // independent PlayerKnowsCell test. VC6 may elide the unused
            // result, but the recorded query is real source work.
            infolevel = g_game->getInfoFlag(FountainOfFortuneInfo, thisPlayer);
            if (testCell->playerKnowsCell(g_curWatchPlayer)) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[FountainOfFortuneInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1)
                    + (currHero->m_flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1)
                    + (currHero->m_flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2)
                    + (currHero->m_flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case FOUNTAIN_OF_YOUTH: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(FountainOfYouthInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[FountainOfYouthInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case GARDEN_OF_REVELATION: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(GardenOfRevelationInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[GardenOfRevelationInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_gardenOfRevelationFlags
                    & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case HILL_FORT: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(HillFortInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[HillFortInfo]);
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case HERO:
        setHeroHelp(g_text, testCell);
        break;
    case IDOL_OF_FORTUNE: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(IdolOfFortuneInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[IdolOfFortuneInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = ((currHero->m_flags
                    & 0x02000000UL) + (currHero->m_flags & 0x10UL));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case LEAN_TO: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            if (currHero) {
                visited = (player->m_leanToFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case LIBRARY: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(LibraryInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[LibraryInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_libraryFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case LIGHTHOUSE: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            if (g_game->getMine(testCell->m_extraInfo)->m_playerOwner != -1) {
                sprintf(tempText, DATA_COMPGEN(
                    0x00660334, rolloverOwnerSuffixFormat, " - %s"),
                    g_ownedByColor[
                        g_game->getMine(testCell->m_extraInfo)->m_playerOwner]);
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case MAGIC_SCHOOL: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(MagicSchoolInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[MagicSchoolInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_magicSchoolFlags
                    & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case MAGIC_SPRING: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(MagicSpringInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[MagicSpringInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = player->m_magicSpringFlags
                    & (1UL << testCell->m_skeletonInfo.m_id);
                if (visited && !testCell->magicSpringIsFull()) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case MAGIC_WELL: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(MagicWellInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[MagicWellInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_MAGIC_WELL);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case MERC_CAMP: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(MercCampInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[MercCampInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_mercCampFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case MERMAID: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(MermaidInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[MermaidInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_MERMAID);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case MINE: {
        getMineHelpText(g_text, testCell, thisPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    }
    case MONSTER: {
        if (testCell->m_isTrigger) {
            // DC 3918 calls GetArmyName(type, 2); retail expands the same
            // bounds check and plural-name selection. Preserve that helper.
            const char* creatureName = getArmyName(testCell->m_objectIndex, 2);
            // Mac d588..d594 reads the low twelve-bit monster quantity;
            // DC 3918 and retail retain its dword mask. Use the named view.
            sprintf(g_text, DATA_COMPGEN(
                0x00660344, rolloverMonsterFormat, "%s %s"),
                armyGroup::getArmySizeName(testCell->m_monsterInfo.m_qty, 1),
                creatureName);
        }
        break;
    }
    case MYSTICAL_GARDEN: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            visited = player->m_mysticalGardenFlags
                & (1UL << testCell->m_skeletonInfo.m_id);
            if (visited && !testCell->gardenIsFull()) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
            } else {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
            }
            strcat(g_text, tempText);
        }
        break;
    }
    case OASIS: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(OasisInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[OasisInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_OASIS);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case OBELISK: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            visited = (g_game->m_obeliskFlags[testCell->m_extraInfo] & playerBit);
            if (visited) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
            } else {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
            }
            strcat(g_text, tempText);
        }
        break;
    }
    case POWER_SCHOOL: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(PowerSchoolInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[PowerSchoolInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_powerSchoolFlags
                    & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case PYRAMID:
        setPyramidHelp(g_text, testCell, currHero, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case RALLY_FLAG: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(RallyFlagInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[RallyFlagInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_RALLY_FLAG);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case RESOURCE: {
        strcpy(g_text, g_resourceNames[testCell->m_objectIndex]);
        break;
    }
    case SEER: {
        const TSeerHut& thisHut = m_fullMap->m_seerHutList[testCell->m_extraInfo];
        strcpy(g_text, thisHut.getRolloverText(thisPlayer).c_str());
        break;
    }
    case SHRINE1:
        setShrineHelpText(g_text, currHero, testCell, Shrine1Info,
                          DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case SHRINE2:
        setShrineHelpText(g_text, currHero, testCell, Shrine2Info,
                          DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case SHRINE3:
        setShrineHelpText(g_text, currHero, testCell, Shrine3Info,
                          DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case SIREN: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_SIRENS);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case STABLES: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_STABLES);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case TEMPLE: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(TempleInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[TempleInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = ((currHero->m_flags
                    & 0x04000000UL) + (currHero->m_flags & 0x100UL));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case TOWN:
        setTownHelp(g_text, testCell);
        break;
    case TRAINING_GROUNDS: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(TrainingGroundsInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[TrainingGroundsInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_trainingGroundsFlags
                    & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case TREE_OF_KNOWLEDGE:
        setTreeHelpText(g_text, currHero, testCell, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case UNIVERSITY: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(UniversityInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[UniversityInfo]);
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case WAGON:
        setWagonHelpText(g_text, testCell, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case WAR_SCHOOL: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(WarSchoolInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[WarSchoolInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_warSchoolFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case WARRIOR_TOMB:
        setTombHelpText(g_text, testCell, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case WATER_WHEEL:
        setWaterWheelHelpText(g_text, testCell, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case WATERING_HOLE: {
        strcpy(g_text, g_quickViewText[testCell->m_type]);
        if (testCell->m_isTrigger) {
            infolevel = g_game->getInfoFlag(WateringHoleInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[WateringHoleInfo]);
                strcat(g_text, tempText);
            }
            if (currHero) {
                visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_WATERING_HOLE);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(g_text, tempText);
            }
        }
        break;
    }
    case WINDMILL:
        setWindmillHelpText(g_text, testCell, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case WITCH_HUT:
        setWitchHutHelpText(g_text, currHero, testCell,
                                DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    default: {
        if (testCell->m_type >= NOTHING && testCell->m_type < ADVENTURE_OBJECT_TRAIT_COUNT) {
            strcpy(g_text, g_quickViewText[testCell->m_type]);
        } else {
            strcpy(g_text, DATA_COMPGEN(
                0x00691210, rolloverEmptyText, ""));
        }
        break;
    }
    }

    // DC names the explicit restore before DrawRolloverText. Retail expands
    // it here and again at scope exit through ~type_cell_adjuster.
    adjuster.restoreCell();

    drawRolloverText(g_text);
}

// The help-text group: five bodies filed after SetRolloverText (the DC
// source puts them before it), all called from both SetRolloverText and
// QuickInfo. Only four of the DC's eleven survive as separate bodies;
// set_town_help, set_hero_help, set_pyramid_help and the four
// wagon/tomb/water_wheel/windmill builders are inlined. The fifth,
// getMineHelpText, is a Complete-only five-parameter sibling of the
// creature-bank builder (it also calls getArmyHelpText and
// armyGroup::hasCreatures).

// E:\gamedcs\advmgr.cpp:2762
// DC 2767/2773 access the unvisited/visited labels and DC 2771/2778 call
// ExtraInfoUnion::getCreatureBank.
VA(0x0040d3f0, 0x27C)
DC_ADDRESS(0x00b3bc, 0x3cc)
MAC_ADDRESS(0x00b2a8, 0x19c)  // anchor-callee
static void getCreatureBankHelpText(char* buffer, NewmapCell* cell, type_creature_bank_type type, long playerId, const char* separator, unsigned char showFullList)
{
    strcpy(buffer, g_constCreatureBankTraits[type].m_name.c_str());
    strcat(buffer, separator);

    if (!cell->playerKnowsCell(playerId)) {
        strcat(buffer, g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    } else {
        unsigned long testFlag = cell->m_extraInfo;
        if ((testFlag & 0x02000000)
            || !cell->getCreatureBank().m_guards.hasCreatures()) {
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        } else if (showFullList) {
            strcat(buffer,
                getArmyHelpText(&cell->getCreatureBank().m_guards, 1).c_str());
        } else {
            strcat(buffer, "(");
            strcat(buffer,
                getArmyHelpText(&cell->getCreatureBank().m_guards, 0).c_str());
            strcat(buffer, ")");
        }
    }
}

// Retail callers fix this five-parameter ABI and the mine-help role.
VA(0x0040d670, 0x253)
MAC_ADDRESS(0x00b444, 0x184)
void getMineHelpText(char* buffer, NewmapCell* cell, long playerId,
                       const char* separator, unsigned char showFullList)
{
    mine* currentMine = g_game->getMine(cell->m_extraInfo);
    int owner = currentMine->m_playerOwner;
    int mineType = currentMine->m_type;
    if (currentMine->m_isAbandoned)
        strcpy(buffer, g_mineDescriptions[7]);
    else
        strcpy(buffer, g_mineDescriptions[mineType]);

    if (owner != -1) {
        strcat(buffer, separator);
        strcat(buffer, g_ownedByColor[owner]);
    }

    if (g_game->onSameTeam(owner, playerId)) {
        strcat(buffer, separator);
        strcat(buffer, DATA_COMPGEN(
            0x00660354, mineResourceOpen, "("));
        strcat(buffer, g_resourceNames[mineType]);
        strcat(buffer, DATA_COMPGEN(
            0x00660350, mineResourceClose, ")"));
    }

    armyGroup* guards = &currentMine->m_guards;
    if (guards->hasCreatures()) {
        strcat(buffer, separator);
        strcat(buffer,
               getArmyHelpText(guards, showFullList).c_str());
    }
}

VA(0x0040d8d0, 0x229)
DC_ADDRESS(0x00b788, 0x1a8)
MAC_ADDRESS(0x00b5c8, 0x1c0)
static void setShrineHelpText(char* buffer, hero* currentHero, NewmapCell* cell, GlobalInfoFlags type, const char* separator1, const char* separator2)
{
    g_game->getLocalPlayerGamePos();
    strcpy(buffer, g_quickViewText[cell->m_type]);
    if (!cell->m_isTrigger)
        return;

    unsigned char knowsShrineType =
        g_game->getInfoFlag(type, g_netLocalGamePos);
    if (cell->playerKnowsCell(g_netLocalGamePos)) {
        SpellID spell = cell->getShrineSpell();
        strcat(buffer, separator1);
        char temp[500];
        sprintf(temp, g_generalText->GetText(GENERAL_TEXT_SHRINE_SPELL_FORMAT),
                akSpellTraits[spell].m_name);
        strcat(buffer, temp);
        if (currentHero && currentHero->spellIsAvailable(spell)) {
            strcat(buffer, separator2);
            strcat(buffer,
                   g_generalText->GetText(GENERAL_TEXT_KNOWN_SHRINE_SPELL));
        }
    } else if (knowsShrineType) {
        strcat(buffer, separator1);
        strcat(buffer, g_globalInfoFlagNames[type]);
    }
}

VA(0x0040db00, 0x1BD)
DC_ADDRESS(0x00b930, 0x17c)
MAC_ADDRESS(0x00b788, 0x1c0)
static void setTreeHelpText(char* buffer, hero* currentHero, NewmapCell* cell, const char* separator1, const char* separator2)
{
    strcpy(buffer, g_quickViewText[TREE_OF_KNOWLEDGE]);
    if (!cell->m_isTrigger)
        return;

    unsigned char visited =
        g_game->getInfoFlag(TreeOfKnowledgeInfo, g_netLocalGamePos);
    int infolevel = visited;
    if (cell->playerKnowsCell(g_netLocalGamePos)) {
        strcat(buffer, separator1);
        int price = cell->getTreePrice();
        strcat(buffer, g_constWiseTreePriceText[price]);
    } else if (infolevel) {
        strcat(buffer, separator1);
        strcat(buffer, g_globalInfoFlagNames[TreeOfKnowledgeInfo]);
    }

    if (currentHero) {
        unsigned char heroVisited =
            (currentHero->m_treeOfKnowledgeFlags
             & (1UL << (static_cast<unsigned char>(cell->m_extraInfo)
                        & 0x1f))) != 0;
        strcat(buffer, separator2);
        if (heroVisited)
            strcat(buffer,
                   g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer,
                   g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

VA(0x0040dcc0, 0x1E4)
DC_ADDRESS(0x00bd84, 0x128)
MAC_ADDRESS(0x00bd70, 0x1a4)
static void setWitchHutHelpText(char* buffer, hero* currentHero, NewmapCell* cell, const char* separator1, const char* separator2)
{
    strcpy(buffer, g_quickViewText[WITCH_HUT]);
    if (!cell->m_isTrigger)
        return;

    if ((cell->m_extraInfo & WitchHutNoSkillMask) == WitchHutNoSkillMask)
        return;

    if (cell->playerKnowsCell(g_netLocalGamePos)) {
        int skill = cell->getWitchSkill();
        strcat(buffer, separator1);
        char tempText[50];
        sprintf(tempText,
                g_generalText->GetText(GENERAL_TEXT_WITCH_SKILL_FORMAT),
                akSSkillTraits[skill].m_name);
        strcat(buffer, tempText);
        if (currentHero
            && currentHero->getSecondarySkill(TSecondarySkill(skill))) {
            strcat(buffer, separator2);
            strcat(buffer, g_generalText->GetText(
                GENERAL_TEXT_HERO_KNOWS_WITCH_SKILL));
        }
    } else if (g_game->getInfoFlag(WitchHutInfo, g_netLocalGamePos)) {
        strcat(buffer, separator1);
        strcat(buffer, g_globalInfoFlagNames[WitchHutInfo]);
    }
}

// E:\gamedcs\advmgr.cpp:4385
// DC records mouseManager::GetFrame in the scroll-zone fallback. An
// outside-range frame resets the pointer.
VA(0x0040deb0, 0x3CF)
DC_ADDRESS(0x00ed7c, 0x4c0)
MAC_ADDRESS(0x00e09c, 0x368)  // anchor-callee
int advManager::processWaitingHover(int mouseX, int mouseY)
{
    if (inMapArea(mouseX, mouseY)) {
        int rx = mouseX / 32;
        int ry = mouseY / 32;
        m_advCommand = ADV_COMMAND_NONE;
        m_lastHoverX = rx;
        m_lastHoverY = ry;
        m_lastMapHover.m_x = m_radarOrigin.m_x + rx;
        m_lastMapHover.m_y = m_radarOrigin.m_y + ry;
        m_lastMapHover.m_z = m_radarOrigin.m_z;

        int thisPlayerBit = 1 << g_game->getLocalPlayerGamePos();
        playerData* thisPlayer = g_game->getLocalPlayer();
        if (m_lastMapHover.isValid()
            && (getMapExtra(m_lastMapHover) & thisPlayerBit)
            && (thisPlayer->m_currHeroId == -1
                || g_game->getHero(thisPlayer->m_currHeroId)->m_z
                    == m_radarOrigin.m_z)) {
            NewmapCell* currCell = getCell(get_mouse_map_point());

            // rx/ry, NOT mouseX/mouseY: the /32 cell coordinates, exactly as
            // ProcessHover does.
            setRolloverText(currCell, rx, ry);
            switch (currCell->m_type) {
            case TOWN: {
                class town* town = g_game->getTown(currCell->m_extraInfo);
                if (g_game->isLocalHuman(town->m_owner)) {
                    m_advCommand = thisPlayer->m_currTownId == -1
                        ? ADV_COMMAND_SELECT_TOWN
                        : ADV_COMMAND_VIEW_TOWN;
                    g_mouseManager->setPointer(
                        ADV_TOWN_INFO_POINTER, mouseManager::ADVENTURE_SET);
                    return 1;
                }
                break;
            }
            case HERO: {
                class hero* hero = g_game->getHero(currCell->m_extraInfo);
                if (g_game->isLocalHuman(hero->m_owner)
                    && hero->m_owner == g_netLocalGamePos) {
                    g_mouseManager->setPointer(
                        ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
                    m_advCommand = thisPlayer->m_currHeroId == -1
                        ? ADV_COMMAND_SELECT_HERO
                        : ADV_COMMAND_VIEW_HERO;
                    return 1;
                }
                break;
            }
            }
        } else {
            g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            return 1;
        }

        g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        return 1;
    }

    if (g_mouseManager->getFrame() < HOVER_SCROLL_POINTER_FIRST
        || g_mouseManager->getFrame() > HOVER_SCROLL_POINTER_LAST
        || !mouseInScrollZone())
        g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    m_advWindow->processHover(mouseX, mouseY);
    return 1;
}

// DC advmgr.cpp:4514..4524 proves the private member get_garrison_cursor.
// ProcessHover's retail GARRISON arm expands it and its nested getNormalCursor.
// The retained getNormalCursor call is in ANCHOR_POINT. The current candidate
// also retains the TOWN/default join call (+0x7e3); retail expands that site.
DC_ADDRESS(0x00f23c, 0x84)
MAC_ADDRESS(0x00e404, 0xd4)
type_adventure_cursor advManager::getGarrisonCursor(NewmapCell* currCell)
{
    if (currCell->m_isTrigger) {
        garrison& mapGarrison = *g_game->getGarrison(currCell->m_extraInfo);
        if (!g_game->onSameTeam(mapGarrison.m_playerOwner, g_netLocalGamePos)
            && mapGarrison.m_garrisonArmy.hasCreatures())
            return ADV_SWORD_POINTER;
    }
    return getNormalCursor(currCell);
}

VA(0x0040e280, 0xD3)
DC_ADDRESS(0x00f2c0, 0xe8)
MAC_ADDRESS(0x00e4d8, 0x110)
type_adventure_cursor advManager::getNormalCursor(NewmapCell* currCell)
{
    if ((getMapExtra(m_lastMapHover) & MAP_EXTRA_MONSTER)
        && (!currCell->m_isTrigger
            || !akAdvObjectTypeTraits[currCell->m_type].m_blocksLanding)) {
        return ADV_SWORD_POINTER;
    }

    if (m_cursorType == BOAT) {
        if (currCell->m_isTrigger && currCell->m_groundSet == eTerrainWater)
            return ADV_BOAT_EVENT_POINTER;
        return ADV_BOAT_POINTER;
    }

    if (currCell->m_isTrigger) {
        if (currCell->m_groundSet != eTerrainWater)
            return ADV_EVENT_POINTER;
        // Both DC line 4548 and Mac recheck the trigger here.
        if (currCell->m_type == SHIPWRECK && currCell->m_isTrigger)
            return ADV_EVENT_POINTER;
    }
    return ADV_WALK_POINTER;
}

// E:\gamedcs\advmgr.cpp:4556
// Visibility uses the acting-player mask (retail 0x69ccc4, DC giCurPlayerBit),
// not the separately owned viewing-player mask at 0x69ccbc.
// Native source reads the current-hero id at each use; a cached local breaks
// retail's shared DWORD tests. Keep GetHero for the level guard (DC line 4595)
// and GetCurrHero/getLocation for the current-hero branch (4642/4645).
// GetCell(m_lastMapHover) owns the parameter copy and second validity check.
//
// The no-hero/current-hero split is if/else. Cursor exits remain at their
// source sites: VC6 merges them into retail's shared tails. The same-hover
// path returns without calling the window's ProcessHover. The off-map tail
// uses OR between both frame bounds and !MouseInScrollZone.
//
// The path block keeps turns, mouseOffset and the cursor enum ahead of its
// visited guard. Turn scaling follows advCommand=1; the unvisited branch sets
// the arrow explicitly. Preserve BOAT/ANCHOR/MONSTER/HERO/GARRISON/TOWN source
// arm order and the canonical getNormalCursor/getGarrisonCursor calls.
// The two SHIPYARD arms own distinct ExtraInfoUnion cellExtra locals
// (DC 0xf752/0xf8c4; Mac 0xe948/0xebbc), with the signed owner read after
// getTriggerCell/getMapExtraInfo. The path cell is const in the native locals.
//
// DC/Mac shape (2026-10-06): DC ProcessHover and Mac 0xe5e8 write the hover
// reset, both clear_path+SetPointer exits and the off-map frame/scroll tail
// in place; the former beginMapHover/clearRejectedHoverPath/
// processOutsideMapHover helpers had no native counterpart and are gone.
// DC 4595/4601 read gpCurPlayer->currHeroId directly (no GetCurrHeroId),
// 4696/4708 test the hero's boat flag in two separate guards (no inBoat
// local), and 4771 tests !OnSameTeam first in the HERO cursor arm.
// DC 4618 tests HERO and the hero's owner in one condition. DC has a single
// town local (cTown) for the no-hero, visible-cell and TOWN cursor arms. The boat
// event cursor's turn offset is stored in mouseOffset before SetPointer.
// path_cell and new_cursor are the DC local spellings.
VA(0x0040e360, 0x918)
DC_ADDRESS(0x00f3a8, 0x9c4)
MAC_ADDRESS(0x00e5e8, 0xa94)  // anchor-callee
int advManager::processHover(int mouseX, int mouseY)
{
    if (!g_currentPlayer->isLocalHuman())
        return processWaitingHover(mouseX, mouseY);

    if (inMapArea(mouseX, mouseY)) {
        int rx = mouseX / 32;
        int ry = mouseY / 32;
        if (m_lastHoverX != rx || m_lastHoverY != ry) {
            m_advCommand = ADV_COMMAND_NONE;
            m_lastHoverX = rx;
            m_lastHoverY = ry;
            m_lastMapHover.m_x = m_radarOrigin.m_x + rx;
            m_lastMapHover.m_y = m_radarOrigin.m_y + ry;
            m_lastMapHover.m_z = m_radarOrigin.m_z;

            if (!m_lastMapHover.isValid()
                || !(getMapExtra(m_lastMapHover) & g_curPlayerBit)) {
                g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                return 1;
            }

            NewmapCell* currCell = getCell(m_lastMapHover);
            setRolloverText(currCell, rx, ry);

            if (g_currentPlayer->m_currHeroId != -1
                && g_game->getHero(g_currentPlayer->m_currHeroId)->m_z
                   != m_lastMapHover.m_z) {
                g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                return 1;
            }

            town* currentTown;
            if (g_currentPlayer->m_currHeroId == -1) {
                if (currCell->m_type == TOWN) {
                    currentTown = g_game->getTown(
                        currCell->getTriggerCell()->getMapExtraInfo());
                    if (g_game->onSameTeam(currentTown->m_owner, g_netLocalGamePos)
                        || m_debugViewAll) {
                        g_mouseManager->setPointer(ADV_TOWN_INFO_POINTER,
                                                   mouseManager::ADVENTURE_SET);
                        m_advCommand = ADV_COMMAND_VIEW_TOWN;
                        return 1;
                    }
                }

                if (currCell->m_type == HERO
                    && g_game->getHero(currCell->m_extraInfo)->m_owner == g_netLocalGamePos) {
                    g_mouseManager->setPointer(ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
                    m_advCommand = ADV_COMMAND_VIEW_HERO;
                    return 1;
                }

                if (currCell->m_type == SHIPYARD) {
                    ExtraInfoUnion cellExtra;
                    cellExtra.m_extraInfo =
                        currCell->getTriggerCell()->getMapExtraInfo();
                    if (g_game->onSameTeam(cellExtra.m_shipyardInfo.owner,
                                           g_netLocalGamePos)) {
                        g_mouseManager->setPointer(ADV_BOAT_POINTER, mouseManager::ADVENTURE_SET);
                        m_advCommand = ADV_COMMAND_SHIPYARD;
                        return 1;
                    }
                }

                g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                return 1;
            } else {
                hero* currHero = g_game->getCurrHero();
                if (currHero->getLocation() == m_lastMapHover) {
                    g_mouseManager->setPointer(ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
                    m_advCommand = ADV_COMMAND_VIEW_HERO;
                    return 1;
                }

                if (currCell->m_flags0011 & 0x100) {
                    if (currCell->m_type == TOWN) {
                        currentTown = g_game->getTown(
                            currCell->getTriggerCell()->getMapExtraInfo());
                        if (g_game->onSameTeam(currentTown->m_owner, g_netLocalGamePos)
                            || m_debugViewAll) {
                            g_mouseManager->setPointer(ADV_TOWN_INFO_POINTER,
                                                       mouseManager::ADVENTURE_SET);
                            m_advCommand = ADV_COMMAND_SELECT_TOWN;
                            return 1;
                        }
                    } else if (currCell->m_type == SHIPYARD) {
                        ExtraInfoUnion cellExtra;
                        cellExtra.m_extraInfo =
                            currCell->getTriggerCell()->getMapExtraInfo();
                        if (g_game->onSameTeam(cellExtra.m_shipyardInfo.owner,
                                               g_netLocalGamePos)) {
                            g_mouseManager->setPointer(ADV_BOAT_POINTER, mouseManager::ADVENTURE_SET);
                            m_advCommand = ADV_COMMAND_SHIPYARD;
                            return 1;
                        }
                    }

                    g_searchArray->clearPath();
                    g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                    return 1;
                }

                if (!(currHero->m_flags & hero::HERO_FLAG_IN_BOAT)
                    && currCell->m_groundSet == eTerrainWater
                    && (currCell->m_type != HERO || !currCell->m_isTrigger)
                    && (currCell->m_type != BOAT || !currCell->m_isTrigger)
                    && (currCell->m_type != SHIPWRECK || !currCell->m_isTrigger)) {
                    g_searchArray->clearPath();
                    g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                    return 1;
                }

                if ((currHero->m_flags & hero::HERO_FLAG_IN_BOAT)
                    && currCell->m_groundSet != eTerrainWater
                    && currCell->m_type != ANCHOR_POINT) {
                    g_searchArray->clearPath();
                    g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                    return 1;
                }

                seedTo(m_lastMapHover);
                // DC locals path_cell/new_cursor retain const cell access and the
                // cursor enum. Apply turn offsets only when selecting the frame.
                const pathCell* path_cell = g_searchArray->getCell(m_lastMapHover, false);
                int turns;
                int mouseOffset = 0;
                type_adventure_cursor new_cursor;
                if (path_cell->m_visited) {
                    if (path_cell->m_cost <= currHero->m_movePoints) {
                        turns = 0;
                    } else {
                        turns = (path_cell->m_cost - currHero->m_movePoints - 1)
                                 / currHero->m_maxMovePoints + 1;
                        if (turns > 3)
                            turns = 3;
                    }

                    m_advCommand = ADV_COMMAND_MOVE_HERO;
                    mouseOffset = turns * 6;
                    switch (currCell->m_type) {
                    case BOAT:
                        if (m_cursorType != BOAT) {
                            new_cursor = ADV_BOAT_POINTER;
                            m_advCommand = ADV_COMMAND_MOVE_HERO;
                        } else {
                            new_cursor = ADV_ARROW_POINTER;
                            m_advCommand = ADV_COMMAND_NONE;
                        }
                        break;
                    case ANCHOR_POINT:
                        if (m_cursorType == BOAT)
                            new_cursor = ADV_ANCHOR_POINTER;
                        else
                            new_cursor = getNormalCursor(currCell);
                        break;
                    case MONSTER:
                        new_cursor = ADV_SWORD_POINTER;
                        break;
                    case HERO: {
                        hero* mapHero = g_game->getHero(currCell->m_extraInfo);
                        if (!g_game->onSameTeam(mapHero->m_owner, g_netLocalGamePos)) {
                            new_cursor = ADV_SWORD_POINTER;
                        } else {
                            new_cursor = ADV_EXCHANGE_POINTER;
                            m_advCommand = ADV_COMMAND_MOVE_HERO;
                        }
                        break;
                    }
                    case GARRISON:
                        new_cursor = getGarrisonCursor(currCell);
                        break;
                    case TOWN: {
                        currentTown = g_game->getTown(currCell->m_extraInfo);
                        if (currCell->m_isTrigger
                            && !g_game->onSameTeam(currentTown->m_owner, g_netLocalGamePos)
                            && currentTown->hasGarrison())
                            new_cursor = ADV_SWORD_POINTER;
                        else
                            new_cursor = getNormalCursor(currCell);
                        break;
                    }
                    default:
                        new_cursor = getNormalCursor(currCell);
                        break;
                    }
                } else {
                    new_cursor = ADV_ARROW_POINTER;
                }

                if (m_cursorType == BOAT
                    && new_cursor == ADV_BOAT_EVENT_POINTER)
                    mouseOffset = turns;
                g_mouseManager->setPointer(mouseOffset + new_cursor,
                                           mouseManager::ADVENTURE_SET);
                return 1;
            }
        }
    } else {
        if (g_mouseManager->getFrame() < HOVER_SCROLL_POINTER_FIRST
            || g_mouseManager->getFrame() > HOVER_SCROLL_POINTER_LAST
            || !mouseInScrollZone())
            g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        m_advWindow->processHover(mouseX, mouseY);
    }
    return 1;
}

VA(0x0040ec80, 0xA)
DC_ADDRESS(0x00fd6c, 0x16)
MAC_ADDRESS(0x00f07c, 0xc)
void advManager::reseed(int targetX, int targetY)
{
    m_seedingValid = 0;
}

// E:\gamedcs\advmgr.cpp:4840
// The complete dig command: movement/backpack gates, map-cell eligibility,
// Grail award, sound/dialog split, every player's puzzle refresh and the
// post-action route/button cleanup.
// DC line 4878 constructs the point argument and calls GetCell on the same
// row; DC line 4965 calls Reseed(0, 0). DC 4936 constructs type_artifact(2)
// and describes it on one row, so the description is an unnamed temporary.
// DC 4924/4926 default-construct the award record inside its arm and then
// assign the Grail id. The ambient-music switch (DC 4937) belongs to the
// human-only arm.
VA(0x0040ec90, 0x5AD)
DC_ADDRESS(0x00fd84, 0x772)
MAC_ADDRESS(0x00f088, 0x668)  // anchor-callee
int advManager::processSearch(int x, int y, int z)
{
    hero* currHero;
    SAMPLE2 digSample;
    int player;
    NewmapCell* currCell;

    currHero = g_game->getCurrHero();

    if (currHero->m_movePoints != currHero->m_maxMovePoints) {
        if (!g_currentPlayer->isHuman()) {
            type_point invalidPoint(-1, -1, -1);
            g_currentPlayer->m_puzzleGuess = invalidPoint;
            return 1;
        }
        normalDialog((*g_generalText)[GENERAL_TEXT_SEARCH_NEEDS_FULL_MOVE],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (currHero->getNumberInBackpack(true)
            == HERO_BACKPACK_CAPACITY) {
        if (!g_currentPlayer->isHuman()) {
            type_point invalidPoint(-1, -1, -1);
            g_currentPlayer->m_puzzleGuess = invalidPoint;
            return 1;
        }
        normalDialog((*g_generalText)[GENERAL_TEXT_SEARCH_BACKPACK_FULL],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    mobilizeCurrHero(0, false, false);

    if (x == -1) {
        x = currHero->m_x;
        y = currHero->m_y;
        z = currHero->m_z;
    }

    currCell = getCell(type_point(x, y, z));

    if (!g_currentPlayer->isHuman() && !currCell->isDiggable()) {
        type_point invalidPoint(-1, -1, -1);
        g_currentPlayer->m_puzzleGuess = invalidPoint;
        return 1;
    }

    if (currCell->m_groundSet == eTerrainWater) {
        normalDialog((*g_generalText)[GENERAL_TEXT_SEARCH_WATER],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (!currCell->isDiggable()) {
        normalDialog((*g_generalText)[GENERAL_TEXT_SEARCH_NOT_DIGGABLE],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (g_currentPlayer->isHuman())
        digSample = loadPlaySample(DATA_COMPGEN(
            0x00660378, processSearchDigSample, "DIGSOUND.82M"));

    g_game->insertObject(x, y, z, TERRAIN_HOLE, -1, -1);

    if (g_game->m_ultimateArtifactX == x
        && g_game->m_ultimateArtifactY == y
        && g_game->m_ultimateArtifactZ == z
        && g_game->m_ultimateArtifactPresent) {
        if (currHero->getNumberInBackpack(true)
                >= HERO_BACKPACK_CAPACITY) {
            if (g_currentPlayer->isHuman())
                normalDialog(
                    (*g_generalText)[GENERAL_TEXT_SEARCH_BACKPACK_FULL_FOUND],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            type_artifact grail;
            grail.m_artifactId = ARTIFACT_HOLY_GRAIL;

            if (g_currentPlayer->isHuman()) {
                g_grailOwner = g_netLocalGamePos;
                // Mac uses channel 2 here; Windows retail passes 3.
                launchSample(DATA_COMPGEN(
                                  0x00660360, processSearchGrailSample,
                                  "UltimateArtifact.wav"),
                              -1, 3);
                sprintf(g_text,
                        DATA_COMPGEN(0x00660358,
                                     processSearchFoundFormat, "%s%s"),
                        (*g_generalText)[GENERAL_TEXT_SEARCH_FOUND_PREFIX],
                        akArtifactTraits[ARTIFACT_HOLY_GRAIL].m_name);
                normalDialog(g_text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);

                normalDialog(type_artifact(ARTIFACT_HOLY_GRAIL)
                                 .getDescription().c_str(),
                             NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                             -1, 0, -1, 0);
                g_soundManager->switchAmbientMusic(g_terrainMusicIds[m_lastTerrain]);
            }

            currHero->giveArtifact(grail, 1, 1);
            g_game->m_ultimateArtifactPresent = 0;
        }
    } else if (g_currentPlayer->isHuman()) {
        normalDialog((*g_generalText)[GENERAL_TEXT_SEARCH_NOTHING_FOUND],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }

    if (g_currentPlayer->isHuman())
        waitEndSample(digSample, -1);

    for (player = 0; player < NUM_PLAYERS; player++) {
        if (!g_game->m_playerDisabled[player])
            computeUALoc(player);
    }

    currHero->m_movePoints = 0;
    updBottomView(true, true, true);

    checkDimHero();

    reseed(0, 0);
    return 1;
}

// Original: USMsg, advmgr.cpp:4978. DC's adjacent initializer at 0x104f8
// calls message::message; retail CRT 0x40f240 clears this object's eight
// fields through that same constructor. No other retail references survive.
DATA(0x00691648) message g_updateScreenMessage;

VA(0x0040f270, 0x7D)
DC_ADDRESS(0x010520, 0x120)
MAC_ADDRESS(0x00f6f0, 0xb8)  // MAC_ABSTRACTION_FROM(tokens1:e97a1d8db3b7,94.0217): GameTime::elapsed restores the signed predicate and delta Mac expands at 0xf72c/0xf758; the inline boundary grows the CW frame by 16 bytes.
void advManager::updateScreen(int allowIntermediateMouse, int forceDraw)
{
    g_windowManager->updateScreen(ADVENTURE_SCREEN_X, ADVENTURE_SCREEN_Y,
                                  ADVENTURE_SCREEN_WIDTH,
                                  ADVENTURE_SCREEN_HEIGHT);

    unsigned long curTime = GameTime::get();
    if (GameTime::elapsed(
            curTime, g_timers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]) >= 0
        && !m_animCtrPaused) {
        ++m_animCtr;
        unsigned long elapsedTime = GameTime::elapsed(
            curTime, g_timers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT]);
        g_timers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] +=
            max(ADVENTURE_ANIMATION_INTERVAL, elapsedTime);
    }
    process1WindowsMessage();
}

VA(0x0040f2f0, 0xF8)
DC_ADDRESS(0x010640, 0x148)
MAC_ADDRESS(0x00f7a8, 0x1a0)
void advManager::drawAdventureMapGems()
{
    int player = g_game->getLocalPlayerGamePos();
    m_gemIcons[0]->Draw(0, player, 0, 0, 46, 46,
                      g_windowManager->m_screenBitmap, 6, 6, false, true);
    m_gemIcons[1]->Draw(0, player, 0, 0, 46, 46,
                      g_windowManager->m_screenBitmap, 556, 6, false, true);
    m_gemIcons[2]->Draw(0, player, 0, 0, 46, 46,
                      g_windowManager->m_screenBitmap, 6, 508, false, true);
    m_gemIcons[3]->Draw(0, player, 0, 0, 46, 46,
                      g_windowManager->m_screenBitmap, 556, 508, false, true);
}

VA(0x0040f3f0, 0x47D)
DC_ADDRESS(0x010788, 0x514)
MAC_ADDRESS(0x00f948, 0x5e0)
void advManager::completeDraw(int startX, int startY, int z, bool forceDraw, bool updateBottomView)
{
    pollSound();

    if (!forceDraw && !g_completeDrawEnabled && !g_remoteOn)
        return;

    if (g_remoteOn) {
        CNetMsgHandler* messageHandler =
            g_dPlay->getNetMsgHandler();
        if (messageHandler && messageHandler->isInPopup()
            && !g_completeDrawMessageBypass && !g_drawingPuzzle)
            return;
    }

    if (g_completeDrawAllCells) {
        startY = 0;
        startX = 0;
    }

    m_cursorDrawn = 0;

    int drawheight = COMPLETE_DRAW_LAST_Y;
    int drawwidth = COMPLETE_DRAW_LAST_X;
    int x;
    int y;

    for (y = -1; y <= drawheight; ++y) {
        for (x = -1; x <= drawwidth; ++x)
            drawGround(startX + x, startY + y, z, x, y);
    }

    if (!g_drawingPuzzle) {
        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                drawRiver(startX + x, startY + y, z, x, y);
        }

        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                drawRoad(startX + x, startY + y, z, x, y);
        }

        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                drawUnderlay(startX + x, startY + y, z, x, y);
        }
    }

    for (y = -1; y <= drawheight; ++y) {
        for (x = -1; x <= drawwidth; ++x)
            drawAdvObjShadow(startX + x, startY + y, z, x, y);
    }

    if (m_showRoute && !g_drawingPuzzle) {
        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                drawArrowShadow(startX + x, startY + y, z, x, y);
        }
    }

    for (y = -1; y <= drawheight; ++y) {
        for (x = -1; x <= drawwidth; ++x)
            drawAdvObj(startX + x, startY + y, z, x, y);
    }

    if (m_showRoute && !g_drawingPuzzle) {
        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                drawArrow(startX + x, startY + y, z, x, y);
        }
    }

    if (g_game->getCurrHeroId() == -1)
        m_drawCursor = false;
    if (m_drawCursor)
        drawCursorAlpha();

    if (!g_drawingPuzzle) {
        for (y = -1; y <= drawheight; ++y) {
            for (x = -1; x <= drawwidth; ++x)
                drawShroud(startX + x, startY + y, z, x, y);
        }
    }

    drawAdventureMapGems();

    if (m_debugShowFps) {
        if (g_completeDrawFpsFrame >= 0) {
            unsigned long currentTime = GameTime::get();
            g_completeDrawFpsTimes[g_completeDrawFpsFrame] =
                currentTime - g_completeDrawFpsLastTime;
            int elapsedTime = 0;
            for (int frame = 0; frame < COMPLETE_DRAW_FPS_FRAME_COUNT;
                 ++frame)
                elapsedTime += g_completeDrawFpsTimes[frame];
            sprintf(g_completeDrawFpsText, g_completeDrawFpsFormat,
                    100.0 / (elapsedTime * 0.001));
            g_completeDrawFpsLastTime = currentTime;
        } else {
            g_completeDrawFpsLastTime = GameTime::get();
        }

        g_completeDrawFpsFrame = (g_completeDrawFpsFrame + 1)
                                % COMPLETE_DRAW_FPS_FRAME_COUNT;
        g_chatMan.clearChat();
        g_chatMan.addChat(g_completeDrawFpsText);
    }

    pollSound();

    if (!g_drawingPuzzle) {
        g_chatMan.updateWidget(m_advWindow->m_chatTextWidget, true, 20);
        m_advWindow->drawChatText(false);
    }

    if (updateBottomView)
        updBottomView(false, true, true);
}

VA(0x0040f870, 0x43)
DC_ADDRESS(0x010c9c, 0x56)
MAC_ADDRESS(0x00ff28, 0x4c)
void advManager::completeDraw(bool forceDraw)
{
    completeDraw(m_radarOrigin.m_x, m_radarOrigin.m_y, m_radarOrigin.m_z,
                 forceDraw, true);
}

VA(0x0040f8c0, 0x265)
DC_ADDRESS(0x010cf4, 0x3cc)
MAC_ADDRESS(0x00ff74, 0x31c)
int advManager::getCloudLookup(int srcX, int srcY, int z)
{
    int lookup = 0;

    if (srcX < 1)
        lookup = 0xc8;
    else if (srcX >= g_mapWidth - 1)
        lookup = 0x32;

    if (srcY < 1)
        lookup |= 0x91;
    else if (srcY >= g_mapHeight - 1)
        lookup |= 0x64;

    if (!lookup) {
        if (!(getMapExtra(srcX, srcY - 1, z) & g_mapVisibilityBit))
            lookup = 1;
        if (!(getMapExtra(srcX + 1, srcY, z) & g_mapVisibilityBit))
            lookup |= 2;
        if (!(getMapExtra(srcX, srcY + 1, z) & g_mapVisibilityBit))
            lookup |= 4;
        if (!(getMapExtra(srcX - 1, srcY, z) & g_mapVisibilityBit))
            lookup |= 8;
        if (!(getMapExtra(srcX + 1, srcY - 1, z) & g_mapVisibilityBit))
            lookup |= 0x10;
        if (!(getMapExtra(srcX + 1, srcY + 1, z) & g_mapVisibilityBit))
            lookup |= 0x20;
        if (!(getMapExtra(srcX - 1, srcY + 1, z) & g_mapVisibilityBit))
            lookup |= 0x40;
        if (!(getMapExtra(srcX - 1, srcY - 1, z) & g_mapVisibilityBit))
            lookup |= 0x80;
    } else {
        if (!(lookup & 1)
            && !(getMapExtra(srcX, srcY - 1, z) & g_mapVisibilityBit))
            lookup |= 1;
        if (!(lookup & 2)
            && !(getMapExtra(srcX + 1, srcY, z) & g_mapVisibilityBit))
            lookup |= 2;
        if (!(lookup & 4)
            && !(getMapExtra(srcX, srcY + 1, z) & g_mapVisibilityBit))
            lookup |= 4;
        if (!(lookup & 8)
            && !(getMapExtra(srcX - 1, srcY, z) & g_mapVisibilityBit))
            lookup |= 8;
        if (!(lookup & 0x10)
            && !(getMapExtra(srcX + 1, srcY - 1, z) & g_mapVisibilityBit))
            lookup |= 0x10;
        if (!(lookup & 0x20)
            && !(getMapExtra(srcX + 1, srcY + 1, z) & g_mapVisibilityBit))
            lookup |= 0x20;
        if (!(lookup & 0x40)
            && !(getMapExtra(srcX - 1, srcY + 1, z) & g_mapVisibilityBit))
            lookup |= 0x40;
        if (!(lookup & 0x80)
            && !(getMapExtra(srcX - 1, srcY - 1, z) & g_mapVisibilityBit))
            lookup |= 0x80;
    }

    return g_cloudType[lookup];
}

VA(0x0040fb30, 0x167)
DC_ADDRESS(0x0110c0, 0x176)
MAC_ADDRESS(0x010290, 0x13c)
bool advManager::scanForHeroOrBoat(int srcX, int srcY, int z,
                                   unsigned short type,
                                   TDrawParts (&parts)[6])
{
    if (g_drawingPuzzle)
        return false;

    int partNum = 0;
    bool found = false;
    for (int cy = 0; cy < 2; ++cy) {
        for (int cx = -1; cx < 2; ++cx) {
            if (srcX + cx >= 0 && srcY + cy >= 0
                && srcX + cx < g_mapWidth && srcY + cy < g_mapHeight) {
                NewmapCell* tempCell =
                    getCell(type_point(srcX + cx, srcY + cy, z));
                if (tempCell->m_type == type && tempCell->m_isTrigger
                    && tempCell->m_extraInfo != ~0UL) {
                    parts[partNum].m_isValid = true;
                    parts[partNum].m_x = cx;
                    parts[partNum].m_y = cy;
                    parts[partNum].m_id = tempCell->m_extraInfo;
                    found = true;
                }
            }
            ++partNum;
        }
    }
    return found;
}

VA(0x0040fca0, 0x7A)
DC_ADDRESS(0x011238, 0x64)
MAC_ADDRESS(0x0103cc, 0x70)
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

// DC advmgr.cpp:5641 calls game::GetHero.
VA(0x0040fd20, 0x10E)
DC_ADDRESS(0x01129c, 0x188)
MAC_ADDRESS(0x01043c, 0x130)
int getFlaggedObjectOwner(NewmapCell* thisCell)
{
    TAdventureObjectType type = thisCell->m_type;
    int extraInfo = thisCell->m_extraInfo;
    int owner = -1;

    if (type == HERO) {
        hero* thisHero = g_game->getHero(extraInfo);
        type = thisHero->getObscuredType();
        extraInfo = thisHero->getObscuredExtraInfo();
    }

    switch (type) {
    case RANDOM_TOWN:
    case TOWN:
        owner = g_game->m_towns[extraInfo].m_owner;
        break;
    case LIGHTHOUSE:
    case MINE:
        owner = g_game->getMine(extraInfo)->m_playerOwner;
        break;
    case GARRISON:
        owner = g_game->getGarrison(extraInfo)->m_playerOwner;
        break;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        owner = g_game->m_generators[extraInfo].getOwner();
        break;
    case SHIPYARD:
        owner = extraInfo << 24 >> 24;
        break;
    }

    return owner;
}

// The tile offsets keep the 3x2 hero footprint's (size - cell - 1) form, as
// the object draw spells (width - cellX - 1). DC Game.h:973/974/979 proves
// getHero's early null-return scope. HeroCellY and HeroCellX are the
// Dreamcast local names, here and in the shadow twin: Y holds the part's
// column (part % 3) and X its row.
VA(0x0040fe30, 0x484)
DC_ADDRESS(0x011424, 0x534)
MAC_ADDRESS(0x01056c, 0x560)
void advManager::drawHeroPart(int part, TDrawParts& heroParts, int baseX,
                              int baseY, int tilex, int tiley, int tilew,
                              int tileh)
{
    hero* currHero = g_game->getHero(heroParts.m_id);

    int heroCellY = part % 3;
    int heroCellX = part / 3;

    if (currHero->m_flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = g_game->getHeroBoat(currHero->m_id, true);
        NewmapCell* heroCell = getCell(currHero->getLocation());

        if (!heroCell->m_isBeachBorder) {
            m_boatFrothIcons[currBoat->m_type]->DrawHero(
                currHero->getStandSequence(),
                m_animCtr
                    % m_boatFrothIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
                tilex + (3 - heroCellY - 1) * 32,
                tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
                g_windowManager->m_screenBitmap, baseX, baseY + 8,
                currHero->getHflip());
        }

        m_boatFlagIcons[currBoat->m_type][currBoat->m_playerOwner]->DrawHero(
            currHero->getStandSequence(),
            m_animCtr % m_boatFlagIcons[currBoat->m_type][currBoat->m_playerOwner]
                                ->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8,
            currHero->getHflip());

        m_boatIcons[currBoat->m_type]->DrawHero(
            currHero->getStandSequence(),
            m_animCtr
                % m_boatIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8,
            currHero->getHflip());
    } else if (currHero->m_owner >= 0 && currHero->m_owner < NUM_PLAYERS) {
        m_flagIcons[currHero->m_owner]->DrawHero(
            currHero->getStandSequence(),
            m_animCtr % m_flagIcons[currHero->m_owner]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8,
            currHero->getHflip());

        m_cursorIcons[currHero->m_heroClass]->DrawHero(
            currHero->getStandSequence(),
            m_animCtr
                % m_cursorIcons[currHero->m_heroClass]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8,
            currHero->getHflip());
    }
}

VA(0x004102c0, 0x494)
DC_ADDRESS(0x011958, 0x54c)
MAC_ADDRESS(0x010acc, 0x57c)
void advManager::drawHeroPartShadow(int part, TDrawParts& heroParts,
                                    int baseX, int baseY, int tilex,
                                    int tiley, int tilew, int tileh)
{
    hero* currHero = g_game->getHero(heroParts.m_id);

    int heroCellY = part % 3;
    int heroCellX = part / 3;

    if (currHero->m_flags & hero::HERO_FLAG_IN_BOAT) {
        if (currHero->m_owner < 0 || currHero->m_owner >= NUM_PLAYERS)
            return;

        boat* currBoat = g_game->getHeroBoat(currHero->m_id, true);
        NewmapCell* heroCell = getCell(currHero->getLocation());

        if (!heroCell->m_isBeachBorder) {
            m_boatFrothIcons[currBoat->m_type]->DrawHeroShadow(
                currHero->getStandSequence(),
                m_animCtr
                    % m_boatFrothIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
                tilex + (3 - heroCellY - 1) * 32,
                tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
                g_windowManager->m_screenBitmap, baseX, baseY + 8,
                currHero->getHflip());
        }

        m_boatFlagIcons[currBoat->m_type][currBoat->m_playerOwner]->DrawHeroShadow(
            currHero->getStandSequence(),
            m_animCtr % m_boatFlagIcons[currBoat->m_type][currBoat->m_playerOwner]
                                ->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8,
            currHero->getHflip());

        m_boatIcons[currBoat->m_type]->DrawHeroShadow(
            currHero->getStandSequence(),
            m_animCtr
                % m_boatIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8,
            currHero->getHflip());
    } else if (currHero->m_owner >= 0 && currHero->m_owner < NUM_PLAYERS) {
        m_flagIcons[currHero->m_owner]->DrawHeroShadow(
            currHero->getStandSequence(),
            m_animCtr % m_flagIcons[currHero->m_owner]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8,
            currHero->getHflip());

        m_cursorIcons[currHero->m_heroClass]->DrawHeroShadow(
            currHero->getStandSequence(),
            m_animCtr
                % m_cursorIcons[currHero->m_heroClass]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8,
            currHero->getHflip());
    }
}

// DC advmgr.cpp:5881/5894 and 5918/5931 call boat::GetHflip.
VA(0x00410760, 0x24F)
DC_ADDRESS(0x011ea4, 0x248)
MAC_ADDRESS(0x011048, 0x2a8)
void advManager::drawBoatPart(int part, TDrawParts& boatParts, int baseX,
                              int baseY, int tilex, int tiley, int tilew,
                              int tileh)
{
    boat* currBoat = g_game->getBoat(boatParts.m_id);
    int boatCellY = part % 3;
    int boatCellX = part / 3;
    if (!getCell(currBoat->getLocation())->m_isBeachBorder) {
        m_boatFrothIcons[currBoat->m_type]->DrawHero(
            currBoat->getStandSequence(),
            m_animCtr
                % m_boatFrothIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
            tilex + (2 - boatCellY) * 32,
            tiley - boatCellX * 32 + 32, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8,
            currBoat->getHflip());
    }

    m_boatIcons[currBoat->m_type]->DrawHero(
        currBoat->getStandSequence(),
        m_animCtr % m_boatIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
        tilex + (2 - boatCellY) * 32,
        tiley - boatCellX * 32 + 32, tilew, tileh,
        g_windowManager->m_screenBitmap, baseX, baseY + 8,
        currBoat->getHflip());
}

VA(0x004109b0, 0x24F)
DC_ADDRESS(0x0120ec, 0x248)
MAC_ADDRESS(0x0112f0, 0x2a8)
void advManager::drawBoatPartShadow(int part, TDrawParts& boatParts,
                                    int baseX, int baseY, int tilex,
                                    int tiley, int tilew, int tileh)
{
    boat* currBoat = g_game->getBoat(boatParts.m_id);
    int boatCellY = part % 3;
    int boatCellX = part / 3;
    if (!getCell(currBoat->getLocation())->m_isBeachBorder) {
        m_boatFrothIcons[currBoat->m_type]->DrawHeroShadow(
            currBoat->getStandSequence(),
            m_animCtr
                % m_boatFrothIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
            tilex + (2 - boatCellY) * 32,
            tiley - boatCellX * 32 + 32, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8,
            currBoat->getHflip());
    }

    m_boatIcons[currBoat->m_type]->DrawHeroShadow(
        currBoat->getStandSequence(),
        m_animCtr % m_boatIcons[currBoat->m_type]->GetNumFrames(hs_stand_n),
        tilex + (2 - boatCellY) * 32,
        tiley - boatCellX * 32 + 32, tilew, tileh,
        g_windowManager->m_screenBitmap, baseX, baseY + 8,
        currBoat->getHflip());
}

// E:\gamedcs\advmgr.cpp:5941
// DC 6010 and Mac 0x11770..0x117bc use the signed TObjectCell nibble
// members in _getBitPos; each draw arm reads them again. DC 5957/5958
// and 5965/5966 preserve the clipping updates. DC has no cell/map receiver
// aliases; Mac reloads m_fullMap at 0x118a0/0x11928. DC 6006/6007 index
// the initial object lookups separately; Obj is assigned inside the flag
// arm at 6069 before FindTrigger at 6074, matching Mac 0x11920..0x1193c.
// foundHero/foundBoat are byte-sized. Keep the canonical helper calls.
// DC 5955..5979 clips in place (each update braced) and DC 6012/6015 tests
// the puzzle object types in place; Mac retail calls neither former
// project helper, so both operations stay in this body (byte-flat).
// DC scope depths (6004 -> 6006 opens two scopes, 6010 -> 6012 three, one
// 15-scope close at 6118) nest the layer, draw-cell and puzzle tests as
// ifs rather than continues; the puzzle draw and its break (6063/6064) sit
// inside the case list, each draw is one statement (no frame local), and
// 6093 re-points SprPtr at monAttackSprites before the 6102 draw, which
// lets the flag arm share the loop tail.
VA(0x00410c00, 0x98E)
DC_ADDRESS(0x012334, 0xc98)
MAC_ADDRESS(0x011598, 0xa08)  // anchor-callee
void advManager::drawAdvObj(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= g_mapWidth || srcY >= g_mapHeight)
        return;

    NewmapCell* thisCell = getCell(srcX, srcY, z);

    int baseX = m_scrollX + destX * 32;
    int baseY = m_scrollY + destY * 32;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < 8) {
        tilex += 8 - baseX;
        tilew -= 8 - baseX;
        baseX = 8;
    }
    if (baseY < 0) {
        tiley -= baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > 600) {
        tilew = 600 - baseX;
    }
    if (baseY + tileh > 544) {
        tileh = 544 - baseY;
    }
    if (tilew <= 0 || tileh <= 0)
        return;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    unsigned char foundHero = scanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    unsigned char foundBoat = scanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    if (thisCell->m_objects.size() > 0) {
        // DC records int row; DC 0x12522, Mac 0x11df8 and retail all
        // compare the layer bound unsigned.
        for (int row = 0; row <= static_cast<unsigned>(OBJECT_DRAW_LAYER_LAST); ++row) {
            for (int numObj = 0; numObj < thisCell->m_objects.size();
                 ++numObj) {
                NewmapCell::TObjectCell* objCell = &thisCell->m_objects[numObj];
                if (objCell->m_layer == row) {
                    CObjectType* objType = &m_fullMap->m_objectTypes[
                        m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];
                    CSprite* sprite = m_fullMap->m_sprites[
                        m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];
                    if (objType->m_drawCells[CObjectType::_getBitPos(
                            objCell->m_cellX, objCell->m_cellY)]
                        && !objType->m_isUnderlay) {
                        if (g_drawingPuzzle) {
                            switch (objType->m_objectType) {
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
                                sprite->DrawAdvObj(
                                    (m_animCtr + m_fullMap->m_objects[objCell->m_objectIndex].m_animationOffset)
                                        % sprite->GetNumFrames(0),
                                    tilex + (objType->m_width - objCell->m_cellX - 1) * 32,
                                    tiley + (objType->m_height - objCell->m_cellY - 1) * 32,
                                    tilew, tileh, g_windowManager->m_screenBitmap,
                                    baseX, baseY + 8, false);
                                break;
                            }
                        } else if (hasFlag(objType->m_objectType)) {
                            // DC line 6067 and Mac's call to 0+0x103cc retain
                            // hasFlag here; VC6 expands it without changing bytes.
                            CObject* obj = &m_fullMap->m_objects[objCell->m_objectIndex];
                            int triggerX;
                            int triggerY;
                            obj->findTrigger(triggerX, triggerY);
                            NewmapCell* triggerCell =
                                getCell(type_point(triggerX, triggerY, z));
                            int owner = getFlaggedObjectOwner(triggerCell);

                            sprite->DrawAdvObjWithFlag(
                                (m_animCtr + m_fullMap->m_objects[objCell->m_objectIndex].m_animationOffset)
                                    % sprite->GetNumFrames(0),
                                tilex + (objType->m_width - objCell->m_cellX - 1) * 32,
                                tiley + (objType->m_height - objCell->m_cellY - 1) * 32,
                                tilew, tileh, g_windowManager->m_screenBitmap,
                                baseX, baseY + 8,
                                g_systemPalette->Palette[64 + owner], false);
                        } else if (objCell->m_objectIndex == monAttackObjIndex) {
                            sprite = monAttackSprites;
                            sprite->DrawAdvObj(
                                monAttackSpriteIndex * 2 + monAttackFlip,
                                tilex + (objType->m_width - objCell->m_cellX - 1) * 32,
                                tiley + (objType->m_height - objCell->m_cellY - 1) * 32,
                                tilew, tileh, g_windowManager->m_screenBitmap,
                                baseX, baseY + 8, false);
                        } else {
                            sprite->DrawAdvObj(
                                (m_animCtr + m_fullMap->m_objects[objCell->m_objectIndex].m_animationOffset)
                                    % sprite->GetNumFrames(0),
                                tilex + (objType->m_width - objCell->m_cellX - 1) * 32,
                                tiley + (objType->m_height - objCell->m_cellY - 1) * 32,
                                tilew, tileh, g_windowManager->m_screenBitmap,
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
                    if (heroParts[part].m_isValid)
                        drawHeroPart(part, heroParts[part], baseX, baseY,
                                     tilex, tiley, tilew, tileh);
                    if (boatParts[part].m_isValid)
                        drawBoatPart(part, boatParts[part], baseX, baseY,
                                     tilex, tiley, tilew, tileh);
                }
            }

            if (row == OBJECT_DRAW_LAYER_HERO_BACK
                && destY == CURSOR_DEST_Y0 && m_drawCursor && !g_drawingPuzzle) {
                if (destX == CURSOR_DEST_X0)
                    drawCursor(0, 0);
                else if (destX == CURSOR_DEST_X1)
                    drawCursor(1, 0);
                else if (destX == CURSOR_DEST_X2)
                    drawCursor(2, 0);
            } else if (row == OBJECT_DRAW_LAYER_HERO_FRONT
                       && destY == CURSOR_DEST_Y1
                       && m_drawCursor && !g_drawingPuzzle) {
                if (destX == CURSOR_DEST_X0)
                    drawCursor(0, 1);
                else if (destX == CURSOR_DEST_X1)
                    drawCursor(1, 1);
                else if (destX == CURSOR_DEST_X2)
                    drawCursor(2, 1);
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
            if (heroParts[part].m_isValid)
                drawHeroPart(part, heroParts[part], baseX, baseY,
                             tilex, tiley, tilew, tileh);
            if (boatParts[part].m_isValid)
                drawBoatPart(part, boatParts[part], baseX, baseY,
                             tilex, tiley, tilew, tileh);
        }
    }

    if (destY == CURSOR_DEST_Y0) {
        if (m_drawCursor && !g_drawingPuzzle) {
            if (destX == CURSOR_DEST_X0)
                drawCursor(0, 0);
            else if (destX == CURSOR_DEST_X1)
                drawCursor(1, 0);
            else if (destX == CURSOR_DEST_X2)
                drawCursor(2, 0);
        }
    } else if (destY == CURSOR_DEST_Y1) {
        if (m_drawCursor && !g_drawingPuzzle) {
            if (destX == CURSOR_DEST_X0)
                drawCursor(0, 1);
            else if (destX == CURSOR_DEST_X1)
                drawCursor(1, 1);
            else if (destX == CURSOR_DEST_X2)
                drawCursor(2, 1);
        }
    }
}

// E:\gamedcs\advmgr.cpp:6239
// DC 6299 decodes TObjectCell's signed nibble members, used again at the
// three draw sites. DC locals retain ThisCell/ObjCell/ObjType/SprPtr. DC
// 6255..6264 preserves the clipping deltas, and 6412/6413 names the
// partLow/partHigh bounds of the final hero/boat part loop.
VA(0x00411590, 0x5E4)
DC_ADDRESS(0x012fcc, 0x8c4)
MAC_ADDRESS(0x011fa0, 0x680)  // anchor-callee
void advManager::drawAdvObjShadow(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= g_mapWidth || srcY >= g_mapHeight)
        return;

    NewmapCell* thisCell = getCell(type_point(srcX, srcY, z));

    int baseX = m_scrollX + destX * 32;
    int baseY = m_scrollY + destY * 32;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < 8) {
        tilex += 8 - baseX;
        tilew -= 8 - baseX;
        baseX = 8;
    }
    if (baseY < 0) {
        tiley -= baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > 600)
        tilew = 600 - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    TDrawParts heroParts[6];
    TDrawParts boatParts[6];
    unsigned char foundHero =
        scanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    unsigned char foundBoat =
        scanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    for (int numObj = 0; numObj < thisCell->m_objects.size(); ++numObj) {
        NewmapCell::TObjectCell* objCell = &thisCell->m_objects[numObj];
        CObjectType* objType = &m_fullMap->m_objectTypes[
            m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];
        CSprite* sprite = m_fullMap->m_sprites[
            m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];

        if (!objType->m_shadowCells[CObjectType::_getBitPos(
                objCell->m_cellX, objCell->m_cellY)] || objType->m_isUnderlay)
            continue;

        if (g_drawingPuzzle) {
            switch (objType->m_objectType) {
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
            int frame = (m_animCtr
                         + m_fullMap->m_objects[objCell->m_objectIndex]
                               .m_animationOffset)
                        % sprite->GetNumFrames(0);
            sprite->DrawAdvObjShadow(
                frame,
                tilex + (objType->m_width - objCell->m_cellX - 1) * 32,
                tiley + (objType->m_height - objCell->m_cellY - 1) * 32,
                tilew, tileh, g_windowManager->m_screenBitmap,
                baseX, baseY + 8, false);
        } else {
            if (objCell->m_objectIndex == monAttackObjIndex) {
                monAttackSprites->DrawAdvObjShadow(
                    monAttackSpriteIndex * 2 + monAttackFlip,
                    tilex + (objType->m_width - objCell->m_cellX - 1) * 32,
                    tiley + (objType->m_height - objCell->m_cellY - 1) * 32,
                    tilew, tileh, g_windowManager->m_screenBitmap,
                    baseX, baseY + 8, false);
            } else {
                int frame = (m_animCtr
                             + m_fullMap->m_objects[objCell->m_objectIndex]
                                   .m_animationOffset)
                            % sprite->GetNumFrames(0);
                sprite->DrawAdvObjShadow(
                    frame,
                    tilex + (objType->m_width - objCell->m_cellX - 1) * 32,
                    tiley + (objType->m_height - objCell->m_cellY - 1) * 32,
                    tilew, tileh, g_windowManager->m_screenBitmap,
                    baseX, baseY + 8, false);
            }
        }
    }

    if (destY == CURSOR_DEST_Y0) {
        if (m_drawCursor && !g_drawingPuzzle) {
            if (destX == CURSOR_DEST_X0)
                drawCursorShadow(0, 0);
            else if (destX == CURSOR_DEST_X1)
                drawCursorShadow(1, 0);
            else if (destX == CURSOR_DEST_X2)
                drawCursorShadow(2, 0);
        }
    } else if (destY == CURSOR_DEST_Y1) {
        if (m_drawCursor && !g_drawingPuzzle) {
            if (destX == CURSOR_DEST_X0)
                drawCursorShadow(0, 1);
            else if (destX == CURSOR_DEST_X1)
                drawCursorShadow(1, 1);
            else if (destX == CURSOR_DEST_X2)
                drawCursorShadow(2, 1);
        }
    }

    if (foundHero || foundBoat) {
        int part;
        int partLow = 0;
        int partHigh = 5;
        for (part = partLow; part <= partHigh; ++part) {
            if (heroParts[part].m_isValid)
                drawHeroPartShadow(part, heroParts[part], baseX, baseY,
                                   tilex, tiley, tilew, tileh);
            if (boatParts[part].m_isValid)
                drawBoatPartShadow(part, boatParts[part], baseX, baseY,
                                   tilex, tiley, tilew, tileh);
        }
    }
}

// DC bitfields 0x3e18..0x3e1b name the river/road flips at positions
// 2..5. The native DrawTile callers extract those four one-bit fields.
VA(0x00411b80, 0x1D7)
DC_ADDRESS(0x013890, 0x1d4)
MAC_ADDRESS(0x012620, 0x1cc)  // MAC_ABSTRACTION_FROM(tokens1:aa6d92caff70,53.6957): named river-flip bitfields replace the shift/mask reads; masked shape rises from 84 to 112 of 115 retail instructions, leaving CW register numbering.
void advManager::drawRiver(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= g_mapWidth || srcY >= g_mapHeight)
        return;

    NewmapCell* thisCell = getCell(type_point(srcX, srcY, z));
    if (!thisCell->m_riverSet)
        return;

    int baseX = m_scrollX + destX * 32;
    int baseY = m_scrollY + destY * 32;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < 8) {
        tilex = 8 - baseX;
        tilew = baseX + 24;
        baseX = 8;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > 600)
        tilew = 600 - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    m_riverTileset[thisCell->m_riverSet]->DrawTile(
        thisCell->m_riverIndex, tilex, tiley, tilew, tileh,
        g_windowManager->m_screenBitmap, baseX, baseY + 8,
        thisCell->m_riverFlippedHorizontal,
        thisCell->m_riverFlippedVertical);
}

VA(0x00411d60, 0x1EC)
DC_ADDRESS(0x013a64, 0x204)
MAC_ADDRESS(0x0127ec, 0x1d8)  // MAC_ABSTRACTION_FROM(tokens1:9e801879380c,50.2119): named road-flip bitfields replace the shift/mask reads; masked shape rises from 84 to 94 of 118 retail instructions, leaving CW register numbering.
void advManager::drawRoad(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= g_mapWidth || srcY >= g_mapHeight)
        return;

    NewmapCell* thisCell = getCell(type_point(srcX, srcY, z));
    if (!thisCell->m_roadSet)
        return;

    int baseX = m_scrollX + destX * 32;
    int baseY = m_scrollY + destY * 32 + 16;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < 8) {
        tilex = 8 - baseX;
        tilew = baseX + 24;
        baseX = 8;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > 600)
        tilew = 600 - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (srcY == g_mapHeight - 1)
        tileh -= 16;
    if (tilew <= 0 || tileh <= 0)
        return;

    m_roadTileset[thisCell->m_roadSet]->DrawTile(
        thisCell->m_roadIndex, tilex, tiley, tilew, tileh,
        g_windowManager->m_screenBitmap, baseX, baseY + 8,
        thisCell->m_roadFlippedHorizontal,
        thisCell->m_roadFlippedVertical);
}

VA(0x00411f50, 0x15F)
DC_ADDRESS(0x013c68, 0x1c0)
MAC_ADDRESS(0x0129c4, 0x19c)
void advManager::drawArrowShadow(int srcX, int srcY, int z, int destX,
                                 int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= g_mapWidth || srcY >= g_mapHeight)
        return;

    int arrow = getRouteArray(srcX, srcY, z);
    if (!arrow)
        return;

    int baseX = m_scrollX + destX * 32;
    int baseY = m_scrollY + destY * 32;

    type_point point;
    point = type_point(srcX, srcY, z);
    getCell(point);

    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < 8) {
        tilex = 8 - baseX;
        tilew = baseX + 24;
        baseX = 8;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > 600)
        tilew = 600 - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    m_arrowTileset->DrawTileShadow(arrow - 1, tilex, tiley, tilew, tileh,
                                 g_windowManager->m_screenBitmap, baseX,
                                 baseY + 8, false, false);
}

VA(0x004120b0, 0x162)
DC_ADDRESS(0x013e28, 0x19e)
MAC_ADDRESS(0x012b60, 0x198)
void advManager::drawArrow(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= g_mapWidth || srcY >= g_mapHeight)
        return;

    int arrow = getRouteArray(srcX, srcY, z);
    if (!arrow)
        return;

    type_point point;
    point = type_point(srcX, srcY, z);
    getCell(point);

    int baseX = m_scrollX + destX * 32;
    int baseY = m_scrollY + destY * 32;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < 8) {
        tilex = 8 - baseX;
        tilew = baseX + 24;
        baseX = 8;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > 600)
        tilew = 600 - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    m_arrowTileset->DrawTile(arrow - 1, tilex, tiley, tilew, tileh,
                           g_windowManager->m_screenBitmap, baseX, baseY + 8,
                           false, false);
}

// Dreamcast advmgr.cpp:6708 calls GetCell for the temporary map point and
// discards the cell. DC's `unsigned char bCloudFlip` is a lowered bool.
VA(0x00412220, 0x248)
DC_ADDRESS(0x013fc8, 0x316)
MAC_ADDRESS(0x012cf8, 0x2d0)
void advManager::drawShroud(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= g_mapWidth)
        return;
    if (srcY >= g_mapHeight && !g_completeDrawAllCells)
        return;

    type_point point;
    point = type_point(srcX, srcY, z);
    getCell(point);

    int baseX = m_scrollX + destX * 32;
    int baseY = m_scrollY + destY * 32;
    bool hflip = false;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < 8) {
        tilex = 8 - baseX;
        tilew = baseX + 24;
        baseX = 8;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > 600)
        tilew = 600 - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    if (!g_completeDrawAllCells
        && (getMapExtra(srcX, srcY, z) & g_mapVisibilityBit))
        return;

    do {
        int lookup;
        if (g_completeDrawAllCells)
            break;

        lookup = getCloudLookup(srcX, srcY, z);
        if (!lookup)
            break;
        if (lookup >= CLOUD_DRAW_FLIPPED_OFFSET) {
            hflip = true;
            lookup -= CLOUD_DRAW_FLIPPED_OFFSET;
        }
        if ((lookup == CLOUD_DRAW_FRAME_1 || lookup == CLOUD_DRAW_FRAME_5)
            && (srcX & 1))
            ++lookup;
        if (lookup == CLOUD_DRAW_FRAME_3 && (srcY & 1))
            lookup = CLOUD_DRAW_FRAME_4;
        m_cloudIcons->DrawShroudTile(
            lookup - 1, tilex, tiley, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8, hflip, false);
        return;
    } while (0);

    int frame = ((srcX * 85 ^ srcY * 85) / 64) & 3;
    m_starTileset->DrawShroudTile(
        frame, tilex, tiley, tilew, tileh,
        g_windowManager->m_screenBitmap, baseX, baseY + 8, false, false);
}

// E:\gamedcs\advmgr.cpp:6805
// DC lines 6862/6871 retain hasFlag and GetCell. Points are
// default-constructed and then assigned at both call sites. DC 6884/6896
// read the signed TObjectCell nibble members at the two draw sites; DC
// 6821/6822 and 6829/6830 give the clipping updates.
VA(0x00412470, 0x482)
DC_ADDRESS(0x0142e0, 0x4e4)
MAC_ADDRESS(0x012fc8, 0x40c)  // linkorder
void advManager::drawUnderlay(int srcX, int srcY, int z, int destX, int destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= g_mapWidth || srcY >= g_mapHeight)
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
    thisCell = getCell(point);

    baseX = m_scrollX + destX * 32;
    baseY = m_scrollY + destY * 32;
    tilex = 0;
    tiley = 0;
    tilew = 32;
    tileh = 32;

    if (baseX < 8) {
        tilex += 8 - baseX;
        tilew -= 8 - baseX;
        baseX = 8;
    }
    if (baseY < 0) {
        tiley -= baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > 600)
        tilew = 600 - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    if (thisCell->m_objects.size() > 0) {
        for (int numObj = 0; numObj < thisCell->m_objects.size();
             ++numObj) {
            CSprite* sprite;
            NewmapCell::TObjectCell* objCell;
            CObjectType* objType;
            objCell = &thisCell->m_objects[numObj];
            objType = &m_fullMap->m_objectTypes[
                m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];
            sprite = m_fullMap->m_sprites[
                m_fullMap->m_objects[objCell->m_objectIndex].m_typeIndex];
            if (!objType->m_isUnderlay)
                continue;

            // DC line 6862 retains the canonical hasFlag boundary.
            if (hasFlag(objType->m_objectType)) {
                NewmapCell* triggerCell;
                int triggerY;
                int triggerX;
                CObject* obj;
                int owner;
                obj = &m_fullMap->m_objects[objCell->m_objectIndex];
                obj->findTrigger(triggerX, triggerY);
                type_point triggerPoint;
                triggerPoint = type_point(triggerX, triggerY, z);
                // DC line 6871 retains the ordinary GetCell helper.
                triggerCell = getCell(triggerPoint);
                owner = getFlaggedObjectOwner(triggerCell);
                int frame = (m_animCtr
                             + m_fullMap->m_objects[objCell->m_objectIndex]
                                   .m_animationOffset)
                            % sprite->GetNumFrames(0);

                sprite->DrawAdvObjWithFlag(
                    frame,
                    tilex + (objType->m_width - objCell->m_cellX - 1) * 32,
                    tiley + (objType->m_height - objCell->m_cellY - 1) * 32,
                    tilew, tileh, g_windowManager->m_screenBitmap,
                    baseX, baseY + 8,
                    g_systemPalette->Palette[64 + owner], false);
            } else {
                int frame = (m_animCtr
                             + m_fullMap->m_objects[objCell->m_objectIndex]
                                   .m_animationOffset)
                            % sprite->GetNumFrames(0);

                sprite->DrawAdvObj(
                    frame,
                    tilex + (objType->m_width - objCell->m_cellX - 1) * 32,
                    tiley + (objType->m_height - objCell->m_cellY - 1) * 32,
                    tilew, tileh, g_windowManager->m_screenBitmap,
                    baseX, baseY + 8, false);
            }
        }
    }
}

VA(0x00412900, 0x2CB)
DC_ADDRESS(0x0147c4, 0x342)
MAC_ADDRESS(0x0133d4, 0x324)
void advManager::drawGround(int srcX, int srcY, int z, int destX, int destY)
{
    NewmapCell* thisCell = getCell(
        type_point(srcX, srcY, z));

    int baseX = m_scrollX + destX * 32;
    int baseY = m_scrollY + destY * 32;
    int tilex = 0;
    int tiley = 0;
    int tilew = 32;
    int tileh = 32;

    if (baseX < 8) {
        tilex = 8 - baseX;
        tilew = baseX + 24;
        baseX = 8;
    }
    if (baseY < 0) {
        tiley = -baseY;
        tileh = baseY + 32;
        baseY = 0;
    }
    if (baseX + tilew > 600)
        tilew = 600 - baseX;
    if (baseY + tileh > 544)
        tileh = 544 - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    if (srcX >= 0 && srcY >= 0 && srcX < g_mapWidth
        && srcY < g_mapHeight) {
        m_groundTileset[thisCell->m_groundSet]->DrawTile(
            thisCell->m_groundIndex, tilex, tiley, tilew, tileh,
            g_windowManager->m_screenBitmap, baseX, baseY + 8,
            thisCell->m_flags0011 & 1,
            (thisCell->m_flags0011 >> 1) & 1);
        return;
    }

    int frame = -1;
    if (srcX == -1) {
        if (srcY == -1)
            frame = 16;
        else if (srcY == g_mapHeight)
            frame = 19;
        else if (srcY >= 0 && srcY < g_mapHeight)
            frame = 32 + (srcY & 3);
    } else if (srcX == g_mapWidth) {
        if (srcY == -1)
            frame = 17;
        else if (srcY == g_mapHeight)
            frame = 18;
        else if (srcY >= 0 && srcY < g_mapHeight)
            frame = 24 + (srcY & 3);
    } else if (srcY == -1) {
        if (srcX >= 0 && srcX < g_mapWidth)
            frame = 20 + (srcX & 3);
    } else if (srcY == g_mapHeight) {
        // Original bug: srcX is bounded by g_mapHeight (harmless: maps are
        // square).
        if (srcX >= 0 && srcX < g_mapHeight)
            frame = 28 + (srcX & 3);
    }

    if (frame == -1)
        frame = (srcX + 16) % 4 + 4 * ((srcY + 16) % 4);

    m_borderTileset->DrawTile(
        frame, tilex, tiley, tilew, tileh,
        g_windowManager->m_screenBitmap, baseX, baseY + 8, false, false);
}

// Original: advManager::GetCell; advmgr.cpp:7019
DC_ADDRESS(0x014b08, 0x88)
MAC_ADDRESS(0x0136f8, 0x78)
NewmapCell* advManager::getCell(int x, int y, int z)
{
    if (x < 0 || y < 0 || z < 0 || x >= g_mapWidth || y >= g_mapHeight)
        return m_fullMap->cell(0, 0, 0);
    return m_fullMap->cell(x, y, z);
}

VA(0x00412bd0, 0x6C)
DC_ADDRESS(0x014b90, 0x5a)
MAC_ADDRESS(0x013770, 0xbc)
NewmapCell* advManager::getCell(type_point point)
{
    // DC advmgr.cpp:7028/7029 preserve both NewfullMap overloads.
    if (!point.isValid())
        return m_fullMap->cell(0, 0, 0);
    return m_fullMap->cell(point);
}

// E:\gamedcs\advmgr.cpp:7037
// The three switches the decode describes are all `switch (MAP_HEIGHT)`
// with FOUR real labels - 36, 72, 108, 144 - and a default. What made them
// look like 108-arm monsters is VC6's dense byte-index form: a 109-byte
// map over MAP_HEIGHT-36 in front of a five-entry jump table, which is
// what it emits for a sparse switch over a bounded range. Both index
// tables were decoded out of the image (0x4135e4 and 0x413714) and agree
// exactly: 36->arm0, 72->arm1, 108->arm2, 144->arm3, everything else
// ->arm4. The per-cell colour switch at 0x413654/0x413670 decodes the same
// way - SIX bodies over 28 real labels, and every one of the 28 lands on a
// TAdventureObjectType enumerator this tree already carries.
//
// Retail's own inconsistency, transcribed rather than tidied: the row
// advance uses the LIVE screenBitmap->Pitch while the writes inside a
// pixel block use a hardcoded 0x640-byte stride.
// Original UpdateRadar publics encode _N for all five display flags in
// both overloads. DC 0x15edc and Mac 0x14534..0x14564 retain the bitmap
// DrawInterface boundary at the final marker blit.
VA(0x00412c40, 0xB41)
DC_ADDRESS(0x014bec, 0x1390)
MAC_ADDRESS(0x01382c, 0xd74)  // linkorder
void advManager::updateRadar(type_point origin, bool updateFlag,
                             bool bPartialUpdate, bool view_mines,
                             bool view_heros, bool view_towns)
{
    unsigned short color = 0;
    int radar_x = m_advWindow->m_radarWidget->m_x;
    int radar_y = m_advWindow->m_radarWidget->m_y;
    int radar_w = m_advWindow->m_radarWidget->m_width;
    int radar_h = m_advWindow->m_radarWidget->m_height;

    if (g_remoteOn && !g_currentPlayer->isLocalHuman()) {
        CNetMsgHandler* pNetMsgHandler = g_dPlay->getNetMsgHandler();
        if (pNetMsgHandler && pNetMsgHandler->isInPopup() && !g_completeDrawMessageBypass
            && !g_inViewWorld)
            return;
    }

    int ulX = 0;
    int ulY = 0;
    int brX = g_mapWidth - 1;
    int brY = g_mapHeight - 1;
    playerData* player = g_game->getLocalPlayer();

    if (!g_currentPlayer->isHuman() && m_heroLogoShowing == 0
        && (!g_remoteOn || g_goSolo))
        g_game->showHeroesLogo();

    if (!g_remoteOn && !g_currentPlayer->isHuman()
        && !g_goSolo)
        return;
    if (m_heroLogoShowing && !g_currentPlayer->isHuman())
        return;
    m_heroLogoShowing = 0;

    // DC advmgr.cpp:7085 and Mac 0x139cc..0x139fc recover this nullable
    // GetHero lookup; the helper owns the -1 sentinel check. DC's int
    // playerBit matches the full-width retail mask test; cell_union survives in
    // Mac's shipyard store/owner-byte load at 0x13fc0..0x13fcc. Recovering
    // both locals together improves the match. DC7041 keeps color at
    // function scope; 7046..7049 read the four widget fields separately.
    int current_hero_x = -1;
    int current_hero_y = -1;
    const hero* current_hero = g_game->getHero(player->m_currHeroId);
    if (current_hero && current_hero->m_z == origin.m_z) {
        current_hero_x = current_hero->m_x;
        current_hero_y = current_hero->m_y;
    }

    int xTwoThirds = 0;
    int yTwoThirds = 0;
    unsigned short* radarRowStart;
    unsigned short* curRadar;
    // DC7059..7062 bounds the full map; 7097..7117 derives the pixel
    // origin, horizontal offset and large-map phases from those bounds.
    // Mac 13a5c..13b20 folds the zero upper-left bounds but retains the
    // offset into each row. DC keeps both drawing pointers and the cell at
    // function scope, with z and visibility local to each row.
    int xOffset;
    NewmapCell* currCell;
    int x;
    switch (g_mapHeight) {
    case MAP_DIMENSION_SMALL:
        radarRowStart = g_windowManager->m_screenBitmap->GetMap(
            radar_x, radar_y + ulY / 4);
        xOffset = ulX / 4;
        break;
    case MAP_DIMENSION_MEDIUM:
        radarRowStart = g_windowManager->m_screenBitmap->GetMap(
            radar_x, radar_y + ulY / 2);
        xOffset = ulX / 2;
        break;
    case MAP_DIMENSION_LARGE:
        radarRowStart = g_windowManager->m_screenBitmap->GetMap(
            radar_x, radar_y + (ulY * 4 + 2) / 3);
        xOffset = (ulX * 4 + 2) / 3;
        xTwoThirds = ulX % 3;
        yTwoThirds = ulY % 3;
        break;
    default:
        radarRowStart = g_windowManager->m_screenBitmap->GetMap(
            radar_x, radar_y + ulY);
        xOffset = ulX;
        break;
    }

    // Dreamcast records `int playerBit` (sp+0xe8, initialized at line 7120
    // after the origin switch). Retail zero-extends the byte global into EBX,
    // homes it as a dword at [ebp-0x44] and tests it against the masked
    // getMapExtra word (`and eax,0xffff / test ecx,eax`). An unsigned char
    // local scores higher (98.96 against 97.62) but keeps a byte home at
    // [ebp-1] and a byte test, and shifts every other frame slot by four.
    // With the int local the frame agrees slot for slot; what remains is one
    // scratch choice at the hero's z compare (ours DX, evicting the cached
    // zero that retail keeps in EDX for the two-thirds stores, retail CX).
    // Flat or worse: the two-thirds declarations in either order, on one
    // line, chained, or ahead of the hero lookup (96.22..97.13), and the z
    // compare's operand order.
    int playerBit = g_mapVisibilityBit;
    for (int y = ulY; y <= brY; y++) {
        curRadar = radarRowStart + xOffset;
        // DC's row pointer is unsigned short*, advanced by the byte pitch
        // (Bitmap16.h:151); convert to bytes for that stride.
        switch (g_mapHeight) {
        case MAP_DIMENSION_SMALL:
            radarRowStart = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(radarRowStart))
                + 4 * g_windowManager->m_screenBitmap->GetPitch()));
            break;
        case MAP_DIMENSION_MEDIUM:
            radarRowStart = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(radarRowStart))
                + 2 * g_windowManager->m_screenBitmap->GetPitch()));
            break;
        case MAP_DIMENSION_LARGE:
            radarRowStart = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(radarRowStart))
                + g_windowManager->m_screenBitmap->GetPitch()));
            if (++yTwoThirds > 2)
                yTwoThirds = 0;
            if (yTwoThirds == 0) {
                radarRowStart = static_cast<unsigned short*>(static_cast<void*>(
                    static_cast<unsigned char*>(static_cast<void*>(radarRowStart))
                    + g_windowManager->m_screenBitmap->GetPitch()));
            }
            break;
        case MAP_DIMENSION_EXTRA_LARGE:
            radarRowStart = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(radarRowStart))
                + g_windowManager->m_screenBitmap->GetPitch()));
            break;
        }
        int z = origin.m_z;
        bool visible;

        for (x = ulX; x <= brX; x++) {
            currCell = m_fullMap->cell(x, y, z);

            visible =
                !g_completeDrawAllCells
                && (playerBit & getMapExtra(x, y, z)) && x >= 0
                && y >= 0 && x < g_mapWidth && y < g_mapHeight;
            if (view_mines && currCell->m_type == MINE)
                visible = true;
            if (view_heros && currCell->m_type == HERO)
                visible = true;

            if (!(view_towns && currCell->m_type == TOWN) && !visible) {
                color = 0;
            } else {
                color = m_groundTileset[currCell->m_groundSet]->GetPaletteColor(8);
                if (x == current_hero_x && y == current_hero_y) {
                    color = g_systemPalette->Palette[64 + current_hero->m_owner];
                } else if (currCell->m_type == HERO
                           && currCell->m_isTrigger) {
                    color = g_systemPalette->Palette[64 +
                        g_game->m_heroAvailability[currCell->m_extraInfo]];
                } else {
                    switch (currCell->getMapObject()) {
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
                        if (!currCell->m_passable)
                            color = m_groundTileset[currCell->m_groundSet]
                                         ->GetPaletteColor(9);
                        break;
                    case TOWN:
                        if (!currCell->m_passable || currCell->m_isTrigger) {
                            NewmapCell* trigger_cell = currCell->getTriggerCell();
                            if (trigger_cell) {
                                int owner = g_game->m_towns[
                                    trigger_cell->getMapExtraInfo()].m_owner;
                                color = g_systemPalette->Palette[64 + owner];
                            }
                        }
                        break;
                    case LIGHTHOUSE:
                    case MINE:
                        if (!currCell->m_passable || currCell->m_isTrigger) {
                            NewmapCell* trigger_cell = currCell->getTriggerCell();
                            if (trigger_cell) {
                                int owner = g_game->getMine(
                                    trigger_cell->getMapExtraInfo())->m_playerOwner;
                                color = g_systemPalette->Palette[64 + owner];
                            }
                        }
                        break;
                    case CREATURE_GENERATOR_1:
                    case CREATURE_GENERATOR_4:
                        if (!currCell->m_passable || currCell->m_isTrigger) {
                            NewmapCell* trigger_cell = currCell->getTriggerCell();
                            if (trigger_cell) {
                                int owner = g_game->m_generators[
                                    trigger_cell->getMapExtraInfo()].getOwner();
                                color = g_systemPalette->Palette[64 + owner];
                            }
                        }
                        break;
                    case GARRISON:
                        if (!currCell->m_passable || currCell->m_isTrigger) {
                            NewmapCell* trigger_cell = currCell->getTriggerCell();
                            if (trigger_cell) {
                                // DC 7301 indexes the garrison vector here
                                // rather than calling its GetGarrison inline.
                                int owner = g_game->m_garrisons[
                                    trigger_cell->getMapExtraInfo()].m_playerOwner;
                                color = g_systemPalette->Palette[64 + owner];
                            }
                        }
                        break;
                    case SHIPYARD:
                        if (!currCell->m_passable || currCell->m_isTrigger) {
                            NewmapCell* trigger_cell = currCell->getTriggerCell();
                            if (trigger_cell) {
                                unsigned long temp = trigger_cell->getMapExtraInfo();
                                ExtraInfoUnion cell_union;
                                cell_union.m_extraInfo = temp;
                                int owner = cell_union.m_shipyardInfo.owner;
                                color = g_systemPalette->Palette[64 + owner];
                            }
                        }
                        break;
                    }
                }
            }

            // The write side of the 4/3 stretch. The 0x640 stride is
            // retail's own hardcode; the row advance above uses the live
            // Pitch instead. DC7369..7400 and Mac 0x140a4..0x14108 retain
            // all four large-map write/advance arms.
            switch (g_mapHeight) {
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
    if (g_inViewWorld) {
        switch (g_mapHeight) {
        case MAP_DIMENSION_SMALL:
            fMultiplier = 4.0f;
            if (g_viewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FULL)
                frame = 13;
            else
                bSkipMarkerDraw = 1;
            break;
        case MAP_DIMENSION_MEDIUM:
            fMultiplier = 2.0f;
            if (g_viewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FULL)
                frame = 11;
            else if (g_viewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_MID)
                frame = 12;
            else if (g_viewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FAR)
                bSkipMarkerDraw = 1;
            break;
        case MAP_DIMENSION_LARGE:
            fMultiplier = 1.33f;
            if (g_viewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FULL)
                frame = 10;
            else if (g_viewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_MID)
                frame = 9;
            else if (g_viewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FAR)
                frame = 10;
            break;
        default:
            fMultiplier = 1.0f;
            if (g_viewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FULL)
                frame = 5;
            else if (g_viewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_MID)
                frame = 6;
            else if (g_viewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FAR)
                frame = 7;
            break;
        }
    } else {
        switch (g_mapHeight) {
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

    // Retail and Mac 0x142e8..0x144cc convert the floating conditional
    // result after its arms join, including the zero source-offset arm.
    int spr_x = origin.m_x < 0 ? -fMultiplier * origin.m_x : 0;
    int spr_y = origin.m_y < 0 ? -fMultiplier * origin.m_y : 0;

    CSprite* icons = m_radarIcons;
    int spr_w = icons->GetWidth() - spr_x;
    int spr_h = icons->GetHeight() - spr_y;

    int scr_x = origin.m_x < 0 ? radar_x : radar_x + origin.m_x * fMultiplier;
    int scr_y = origin.m_y < 0 ? radar_y : radar_y + origin.m_y * fMultiplier;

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
                             g_windowManager->m_screenBitmap, scr_x, scr_y,
                             false);

    if (updateFlag)
        g_windowManager->updateScreen(radar_x, radar_y, radar_w, radar_h);
}

VA(0x00413790, 0x27)
DC_ADDRESS(0x015f7c, 0x5e)
MAC_ADDRESS(0x0145a0, 0x48)
void advManager::updateRadar(bool updateFlag, bool partialUpdate,
                             bool viewMines, bool viewHeroes, bool viewTowns)
{
    updateRadar(m_radarOrigin, updateFlag, partialUpdate, viewMines,
                viewHeroes, viewTowns);
}

// E:\gamedcs\advmgr.cpp:7543.
// Retail owns the 216-byte case index at 0x415c88 and the 57-entry jump
// table at 0x415ba4. DC supplies the source interfaces, local types and
// statement groups. Its observed 7543..8813 span has 525 recorded rows;
// the 746 unrecorded lines do not identify missing source text or recover
// a total function line count.

// Generator owner/type initialization separately
// evaluates the vector subscript (DC7739/7740 and 7757/7758), unlike the
// named references in SetRolloverText. DC7890's meaningful fountain query
// remains even where release removes it; the later cell-knowledge test is
// independent. Its four masked terms accumulate into visited, as do the
// two temple terms and the lean-to result. Nested trigger/hero guards keep
// the separate DC source stages in ARENA, DEAD_GUY, LEAN_TO, SIREN and STABLES.

// Object names use the cell's type, not manually specialized case constants:
// DC7612 (0x1646c), 7644 (0x165b4), 7886 (0x16e00), 8184 (0x17804) and the
// other object-name loads all read cell+28 before indexing gQuickViewText.
// Restoring the 32 subscripts is byte-flat on the selected parent, but
// changes some alternative formatting results through natural compiler state.

// Failed controls: direct ARENA mask accumulation on the final parent
// changes natural inlining and falls to 91.7578. The garden expression and
// temple operand order are byte-flat; eight states produce two objects.
// Earlier copied-point scope, non-const alias and forced out-of-line GetCell
// probes do not justify erasing the canonical GetCell call. Likewise,
// flipping GetHero's own branch order loses exact consumers; its ordinary
// retained definition and this source call remain. Discarded string empty()
// and size() probes were byte-flat and are not retained as VERIFY statements.
// Binding the seer return to an extra named value/reference was also worse.

// Complete calls the exact mine/shrine/tree/witch helpers and the distinct
// quick-info quest/seer builders 0x572e40/0x5743e0. DC's older in-caller mine
// and seer operations do not replace those retail-proven calls. The current
// retail quest temporary's destructor expands. With all thirteen native ID
// accessors restored, our cleanup retains a nested _Tidy call (91.77%).
// Keep those calls while recovering the lifetime/inliner context.
// Other differences include GetHero arm layout, the nested cell/zCell
// decision, and switch-tail scheduling. Compare named sites, not totals.
// DC8332 names GetItemId for the garden's visit bit, the function's only
// call to it; Dreamcast's unoptimized QuickInfo reads the five-bit id field
// directly at the other twelve visit shifts. Retail agrees site for site:
// the garden alone narrows the load to a byte (0x414d66, `mov cl,[ebx]`),
// eleven sites load the dword, and the spring shares one dword load between
// the id and its full bit (0x414a7f). Mac 0x15ab4..0x15acc sign-extends
// the id at every site, which the direct read does not explain.
// Twelve fewer accessor expansions also move the inline budget: at getCell
// the depth-2 budget is 118 (root cb 7079, 118 sites remaining), which
// expands zCell under cell(0,0,0) and refuses it under cell(point). Retail
// does the reverse, so its budget there is 115..117: one to three more
// depth-1 sites after getCell, or a root cb below 7047.
// DC records text lookups throughout the quick-info arms. Preserve the
// Complete getText helper at those sites while checking retail call shape.
// The one call-count delta (80 vs 79) is WATERING_HOLE's visited/unvisited
// sprintf pair: retail cross-jumps the visited arm into the unvisited arm's
// call (+0x210c jmp +0x212a) while every other visit pair keeps two calls.
// A ternary argument there gives 93.32 and at ARENA 95.64 (it only removes
// a call retail keeps); both rejected, the if/else pairs stay (2026-09-29).
// Every guarded statement and case group is braced. The braces cost the
// front end 236 units (cb 6736 -> 6972) without code, which lets both string
// appends expand as retail (+0x29f: _Xlen/_Grow/_Eos inline): 91.77 -> 93.13.
// DC's per-call format literals, its three initial dead stores and the
// double-indexed lighthouse mine are adopted (byte-flat at 93.13). The
// quest guard is named through a reference like the seer's thisHut: the
// Dreamcast build has no quest guards to list a local for, and retail
// computes the guard's address before it loads the watching player
// (0x4141a2, then 0x4141a8), which the unnamed element expression does not
// (98.04 -> 98.21; setRolloverText 97.89 -> 98.14).
// The inline wall remains: a padding probe shows root cb 7510..7720 makes
// every retained call agree (zCell only on getCell's invalid branch, both
// assign _Eos and the diggable append expand, the quest _Tidy expands) and
// scores 94.58; the missing ~500 tuples (or ~11 fewer depth-1 sites after
// getCell) are not recovered. Rejected: getMine-free lighthouse vector
// indexing (flat). That window predates the direct id reads; the spring
// through the accessor adds the one site that lands in it (94.71 then) but
// narrows the spring's load, which retail does not.
// DC7618 is one arena statement, visited = arenaFlags & (1 << id), with the
// test at 7620. Under the accessor model the joined statement measured
// 90.53 against 93.13 split through testFlag; under direct reads it is
// 97.07 against 93.37. testFlag keeps only DC7563's dead zero store. The arena's two
// sprintf blocks are what the other visit arms cross-jump into.
// The helper-call arms have no case block in Dreamcast (7733, 7833..7848,
// 8005, 8437, 8505..8517, 8639, 8678, 8716, 8721, 8758, 8763 sit at the
// switch's depth) and the creature bank passes objectIndex without a local.
// That is 34 cb units: root cb 7027, depth-2 budget 117 at getCell, and
// zCell now stays a call under cell(0, 0, 0) and expands under cell(point)
// as in retail (98.04%).
//
// setWindmillHelpText's visited/unvisited line is a ternary again (2026-11-28):
// QuickInfo 98.21 -> 98.96 and SetRolloverText 98.14 -> 98.86. Base now builds
// one shared strcat tail where retail keeps two copies; the open residual is
// amount in ebx (base reuses the dead cell register) where retail takes eax,
// which moves the visited load and loses the WAGON/PYRAMID/WARRIOR_TOMB tail
// merges (about 25 instructions; the epilogue is one byte later in base).
// Failed probes at that state (QuickInfo CUR): WATER_WHEEL ternary 98.13 alone
// and 95.11 with the WINDMILL ternary; WAGON, WARRIOR_TOMB and PYRAMID ternaries
// 95.11, 95.11 and 94.97; WATER_WHEEL inverted if/else 98.35; WINDMILL inverted
// if/else 98.74; WINDMILL inline amount 98.90 (folds to test dword [ebx]) or
// 98.22 as if/else; WINDMILL getWindmillAmount 98.15 as if/else. Byte-flat at
// 98.96: amount as int, unsigned char, a split load and shift, a nested guard,
// unsigned short gold, and the getWheelGold accessor.
VA(0x004137c0, 0x25A0)
DC_ADDRESS(0x015fdc, 0x2c50)
MAC_ADDRESS(0x0145e8, 0x1fe0)  // linkorder
void advManager::quickInfo(int cellX, int cellY, int z)
{
    // DC records tempText[500]. Retail bases it at [ebp-0x238] with
    // separate dwords beginning at [ebp-0x44], exactly 500 bytes later.
    // The shared display locals retain the DC declaration order and types.
    unsigned long testFlag;
    int width;
    int visited;
    NewmapCell* testCell;
    playerData* player;
    long x;
    hero* currHero;
    long y;
    int playerId;
    char tempText[500];
    int playerBit;
    int height;
    int infolevel;

    // DC7545, 7561 and 7563 record these initial stores; release drops
    // them because every path assigns the locals again.
    currHero = NULL;

    player = g_game->getLocalPlayer();
    playerId = g_game->getLocalPlayerGamePos();
    playerBit = 1 << playerId;
    // DC7552/7554 and Mac1465c retain this caller guard before GetHero.
    if (player->m_currHeroId != -1) {
        currHero = g_game->getHero(player->m_currHeroId);
    } else {
        currHero = NULL;
    }

    testCell = NULL;
    testFlag = 0;
    // DC7564 calls the canonical three-coordinate point constructor.
    type_point mapPoint(m_radarOrigin.m_x + cellX,
                        m_radarOrigin.m_y + cellY, z);

    if (!mapPoint.isValid()) {
        strcpy(g_text, g_generalText->GetText(GENERAL_TEXT_MAP_BORDER));
    } else {
        // DC names GetCell here; its ordinary retained body owns the
        // validity branch and canonical map indexing.
        testCell = getCell(mapPoint);

        if (!(getMapExtra(mapPoint) & playerBit)) {
            strcpy(g_text, g_generalText->GetText(GENERAL_TEXT_QUICK_INFO_SHROUDED));
        } else {
            type_cell_adjuster adjuster;
            testCell = adjuster.getTriggerCell(testCell, cellX, cellY);

            // Every DC sprintf loads its own format literal (0x1ba31c and
            // 0x1ba324 in ARENA alone), so the formats and separators are
            // written at each call; retail pools the equal strings. LEAN_TO
            // alone hangs its visit line off a leading SPACE (0x0066034c,
            // after the "%s %s" border format at 0x00660344): the rollover's
            // format, where every other arm here starts a new paragraph.
            //
            // Retail quirk: the four per-player visit masks (DEAD_GUY,
            // LEAN_TO, MAGIC_SPRING, MYSTICAL_GARDEN) are read from
            // g_currentPlayer here, where setRolloverText reads the local
            // player's; `player` serves only the current-hero lookup.

            // Known-object text precedes per-hero visited text. Both stay
            // inside the trigger guard. VC6 reuses the z parameter's stack
            // slot for several locals; the source retains their real names.

            switch (testCell->m_type) {
            case NOTHING:
            case ANCHOR_POINT:
            case EVENT:
            case HOLY_GRAIL: {
                std::string result;
                TAdventureObjectType special =
                    testCell->getSpecialTerrain();
                if (special == NOTHING)
                    result = g_terrainNames[testCell->m_groundSet];
                else
                    result =
                        g_quickViewText[special];

                if (testCell->isDiggable()) {
                    result += '\n';
                    result +=
                        g_generalText->GetText(GENERAL_TEXT_QUICK_INFO_DIGGABLE);
                }
                strcpy(g_text, result.c_str());
                break;
            }
            case ARENA: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    if (currHero) {
                        visited = currHero->m_arenaFlags
                            & (1UL << testCell->m_skeletonInfo.m_id);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case BORDER_GUARD:
            case BORDER_GATE: {
                sprintf(g_text, DATA_COMPGEN(
                    0x00660344, rolloverBorderFormat, "%s %s"),
                    g_borderColorNames[testCell->m_objectIndex],
                    g_quickViewText[testCell->m_type]);
                break;
            }
            case BORDER_TENT: {
                sprintf(g_text, DATA_COMPGEN(
                    0x00660344, rolloverBorderFormat, "%s %s"),
                    g_borderColorNames[testCell->m_objectIndex],
                    g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    visited = g_game->m_borderTentVisitFlags[
                        testCell->m_objectIndex] & playerBit;
                    if (visited) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                    } else {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                    }
                    strcat(g_text, tempText);
                }
                break;
            }
            case BUOY: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(BuoyInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[BuoyInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = currHero->m_flags & hero::HERO_FLAG_VISITED_BUOY;
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case CLOVER_FIELD: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(CloverFieldInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[CloverFieldInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_CLOVER_FIELD);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case CREATURE_BANK:
                getCreatureBankHelpText(
                    g_text, testCell, type_creature_bank_type(testCell->m_objectIndex), g_curWatchPlayer,
                    DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), 1);
                break;
            case CREATURE_GENERATOR_1: {
                int owner = g_game->m_generators[testCell->m_extraInfo].getOwner();
                int type = g_game->m_generators[testCell->m_extraInfo].m_genType;
                if (owner != -1) {
                    sprintf(g_text, DATA_COMPGEN(
                        0x006603b4, quickInfoOwnedObjectFormat,
                        "%s\n\n%s"),
                        g_creatureGenerator1RolloverNames[type],
                        g_ownedByColor[owner]);
                } else {
                    strcpy(g_text,
                        g_creatureGenerator1RolloverNames[type]);
                }
                break;
            }
            case CREATURE_GENERATOR_4: {
                int owner = g_game->m_generators[testCell->m_extraInfo].getOwner();
                int type = g_game->m_generators[testCell->m_extraInfo].m_genType;
                if (owner != -1) {
                    sprintf(g_text, DATA_COMPGEN(
                        0x006603b4, quickInfoOwnedObjectFormat,
                        "%s\n\n%s"),
                        g_creatureGenerator4RolloverNames[type],
                        g_ownedByColor[owner]);
                } else {
                    strcpy(g_text,
                        g_creatureGenerator4RolloverNames[type]);
                }
                break;
            }
            case DEAD_GUY: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    if (currHero) {
                        visited = (g_currentPlayer->m_deadGuyFlags
                            & (1UL << testCell->m_skeletonInfo.m_id));
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case DEFENSE_TOWER: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(DefenseTowerInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[DefenseTowerInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_defenseTowerFlags
                            & (1UL << testCell->m_skeletonInfo.m_id));
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case DERELICT_SHIP:
                getCreatureBankHelpText(
                    g_text, testCell, CREATURE_BANK_DERELICT,
                    g_curWatchPlayer, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"), 1);
                break;
            case SEPULCHER:
                getCreatureBankHelpText(
                    g_text, testCell, CREATURE_BANK_SEPULCHER,
                    g_curWatchPlayer, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"), 1);
                break;
            case SHIPWRECK:
                getCreatureBankHelpText(
                    g_text, testCell, CREATURE_BANK_SHIPWRECK,
                    g_curWatchPlayer, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"), 1);
                break;
            case DRAGON_CITY:
                getCreatureBankHelpText(
                    g_text, testCell, CREATURE_BANK_DRAGON,
                    g_curWatchPlayer, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"), 1);
                break;
            case QUEST_GUARD: {
                TQuestGuard& thisGuard =
                    m_fullMap->m_questGuardList[testCell->m_extraInfo];
                strcpy(g_text,
                       thisGuard.getQuickInfoText(g_curWatchPlayer).c_str());
                break;
            }
            case FAERIE_RING: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(FaerieRingInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[FaerieRingInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_FAERIE_RING);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case FOUNTAIN_OF_FORTUNE: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    // DC7890 queries this before the independent 7892 test.
                    infolevel = g_game->getInfoFlag(FountainOfFortuneInfo, playerId);
                    if (testCell->playerKnowsCell(g_curWatchPlayer)) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                            g_globalInfoFlagNames[FountainOfFortuneInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited =
                            (currHero->m_flags & 0x20UL)
                            + (currHero->m_flags & 0x08000000UL)
                            + (currHero->m_flags & 0x10000000UL)
                            + (currHero->m_flags & 0x20000000UL);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case FOUNTAIN_OF_YOUTH: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(FountainOfYouthInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[FountainOfYouthInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case GARDEN_OF_REVELATION: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(GardenOfRevelationInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[GardenOfRevelationInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_gardenOfRevelationFlags
                            & (1UL << testCell->m_skeletonInfo.m_id));
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case HILL_FORT: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(HillFortInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[HillFortInfo]);
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case HERO:
                setHeroHelp(g_text, testCell);
                break;
            case IDOL_OF_FORTUNE: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(IdolOfFortuneInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[IdolOfFortuneInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = ((currHero->m_flags
                            & 0x02000000UL) + (currHero->m_flags & 0x10UL));
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case LEAN_TO: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    if (currHero) {
                        visited = g_currentPlayer->m_leanToFlags
                            & (1UL << testCell->m_skeletonInfo.m_id);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x0066034c, quickInfoLeanToFormat, " %s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x0066034c, quickInfoLeanToFormat, " %s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case LIBRARY: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(LibraryInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[LibraryInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_libraryFlags
                            & (1UL << testCell->m_skeletonInfo.m_id));
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case LIGHTHOUSE: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    // DC8106/8108 index the mine twice, with no owner local.
                    if (g_game->getMine(testCell->m_extraInfo)->m_playerOwner
                        != -1) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_ownedByColor[g_game->getMine(
                                    testCell->m_extraInfo)->m_playerOwner]);
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case MAGIC_SCHOOL: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(MagicSchoolInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[MagicSchoolInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_magicSchoolFlags
                            & (1UL << testCell->m_skeletonInfo.m_id));
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case MAGIC_SPRING: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(MagicSpringInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[MagicSpringInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = g_currentPlayer->m_magicSpringFlags
                            & (1UL << testCell->m_skeletonInfo.m_id);
                        if (visited && !testCell->magicSpringIsFull()) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case MAGIC_WELL: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(MagicWellInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[MagicWellInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_MAGIC_WELL);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case MERC_CAMP: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(MercCampInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[MercCampInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_mercCampFlags
                            & (1UL << testCell->m_skeletonInfo.m_id));
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case MERMAID: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(MermaidInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[MermaidInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_MERMAID);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case MINE: {
                getMineHelpText(g_text, testCell, playerId, DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), 1);
                break;
            }
            case MYSTICAL_GARDEN: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    visited = g_currentPlayer->m_mysticalGardenFlags
                        & (1UL << testCell->getItemId());
                    if (visited && !testCell->gardenIsFull()) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                    } else {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                    }
                    strcat(g_text, tempText);
                }
                break;
            }
            case OASIS: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(OasisInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[OasisInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_OASIS);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case OBELISK: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    visited = g_game->m_obeliskFlags[testCell->m_extraInfo]
                        & playerBit;
                    if (visited) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                    } else {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                    }
                    strcat(g_text, tempText);
                }
                break;
            }
            case POWER_SCHOOL: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(PowerSchoolInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[PowerSchoolInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_powerSchoolFlags
                            & (1UL << testCell->m_skeletonInfo.m_id));
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case PYRAMID:
                setPyramidHelp(g_text, testCell, currHero, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case RALLY_FLAG: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(RallyFlagInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[RallyFlagInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_RALLY_FLAG);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case RESOURCE: {
                strcpy(g_text, g_resourceNames[testCell->m_objectIndex]);
                break;
            }
            case SEER: {
                const TSeerHut& thisHut = m_fullMap->m_seerHutList[testCell->m_extraInfo];
                strcpy(g_text,
                       thisHut.getQuickInfoText(playerId).c_str());
                break;
            }
            case SHRINE1:
                setShrineHelpText(g_text, currHero, testCell, Shrine1Info,
                                  DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case SHRINE2:
                setShrineHelpText(g_text, currHero, testCell, Shrine2Info,
                                  DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case SHRINE3:
                setShrineHelpText(g_text, currHero, testCell, Shrine3Info,
                                  DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case SIREN: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    if (currHero) {
                        visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_SIRENS);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case STABLES: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    if (currHero) {
                        visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_STABLES);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case TEMPLE: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(TempleInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[TempleInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = ((currHero->m_flags
                            & 0x100UL) + (currHero->m_flags & 0x04000000UL));
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case TRAINING_GROUNDS: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(TrainingGroundsInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[TrainingGroundsInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_trainingGroundsFlags
                            & (1UL << testCell->m_skeletonInfo.m_id));
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case TREE_OF_KNOWLEDGE:
                setTreeHelpText(g_text, currHero, testCell,
                                DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case UNIVERSITY: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(UniversityInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[UniversityInfo]);
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case WAGON:
                setWagonHelpText(g_text, testCell, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case WAR_SCHOOL: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(WarSchoolInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[WarSchoolInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_warSchoolFlags
                            & (1UL << testCell->m_skeletonInfo.m_id));
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case WARRIOR_TOMB:
                setTombHelpText(g_text, testCell, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case WATER_WHEEL:
                setWaterWheelHelpText(g_text, testCell, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case WATERING_HOLE: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                if (testCell->m_isTrigger) {
                    infolevel = g_game->getInfoFlag(WateringHoleInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[WateringHoleInfo]);
                        strcat(g_text, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->m_flags & hero::HERO_FLAG_VISITED_WATERING_HOLE);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(g_text, tempText);
                    }
                }
                break;
            }
            case WINDMILL:
                setWindmillHelpText(g_text, testCell, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case WITCH_HUT:
                setWitchHutHelpText(g_text, currHero, testCell,
                                        DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            default: {
                strcpy(g_text, g_quickViewText[testCell->m_type]);
                break;
            }
            }

        }
    }

    if (g_debugLevel > 0) {
        // 100, NOT 128, by the same frame reading: retail bases it at
        // [ebp-0x2bc] and uses [ebp-0x258] above it, so 0x2bc-0x258 = 0x64
        // = 100 is its size. Byte-flat; the frame carries the evidence.
        char debugText[100];
        sprintf(debugText, DATA_COMPGEN(
            0x00660394, quickInfoCoordinateFormat,
            "\n\nX: %3d - Y: %3d - Z: %3d"),
            mapPoint.m_x, mapPoint.m_y, mapPoint.m_z);
        strcat(g_text, debugText);
    }

    getQuickviewSize(g_text, &width, &height);

    x = cellX * 32;
    y = cellY * 32;
    if (x < 8)
        x = 8;
    if (y < 8)
        y = 8;
    if (x + width > 600) {
        x = 600 - width;
    }
    if (y + height > 552) {
        y = 552 - height;
    }

    normalDialog(g_text, 4, x, y, -1, 0, -1, 0, -1, 0, -1, 0);
}

// Original: advManager::ClearBottomView; advmgr.cpp:8816
DC_ADDRESS(0x018c2c, 0x58)
MAC_ADDRESS(0x0165c8, 0x38)
void advManager::clearBottomView()
{
    m_advWindow->clearBottomView();
    m_bottomViewType = BOTTOM_VIEW_DEFAULT;
}

VA(0x00415d60, 0x78)
DC_ADDRESS(0x018c84, 0xb4)
MAC_ADDRESS(0x016600, 0xb0)
void advManager::overrideBottomView(advManager::EBottomViewType view, int time)
{
    m_bottomViewOverride = view;
    if (view != BOTTOM_VIEW_DEFAULT && view != BOTTOM_VIEW_8) {
        if (time < 0) {
            switch (view) {
            case BOTTOM_VIEW_6:
                time = 5000;
                break;
            case BOTTOM_VIEW_1:
                time = 3000;
                break;
            case BOTTOM_VIEW_2:
                time = 3000;
                break;
            case BOTTOM_VIEW_3:
                time = 3000;
                break;
            case BOTTOM_VIEW_4:
                time = 3000;
                break;
            case BOTTOM_VIEW_5:
                break;
            }
        }
        m_bottomViewDeadline = GameTime::get() + time;
    }
}

// Dreamcast advmgr.cpp:8875/8919/8921 calls GameTime::IsPast and Game.h
// GetCurrHeroId/GetCurrTownId.
// ?UpdBottomView@advManager@@QAAX_N00@Z gives three bool parameters, but
// retail normalizes `update` before draw_bottom_view (a bool update is five
// bytes shorter), so Complete's third parameter stays a byte.
VA(0x00415de0, 0x140)
DC_ADDRESS(0x018d38, 0x210)
MAC_ADDRESS(0x0166b0, 0x1b4)
void advManager::updBottomView(bool forceUpdate, bool drawWindow, unsigned char update)
{
    if (m_bottomViewOverride == BOTTOM_VIEW_8)
        return;

    unsigned long deadline = m_bottomViewDeadline;
    if (GameTime::isPast(deadline))
        m_bottomViewOverride = BOTTOM_VIEW_DEFAULT;

    int changed = 0;
    if (m_bottomViewOverride != BOTTOM_VIEW_DEFAULT) {
        switch (m_bottomViewOverride) {
        case BOTTOM_VIEW_1:
            changed = updBottomViewNewTurn(forceUpdate);
            break;
        case BOTTOM_VIEW_2:
            changed = updBottomViewKingdom(forceUpdate);
            break;
        case BOTTOM_VIEW_6:
            changed = updBottomViewResMsg(forceUpdate);
            break;
        case BOTTOM_VIEW_7:
            changed = updBottomViewMessage(forceUpdate);
            break;
        case BOTTOM_VIEW_3:
            changed = updBottomViewHero(forceUpdate);
            break;
        case BOTTOM_VIEW_4:
            changed = updBottomViewTown(forceUpdate);
            break;
        }
    } else if (g_currentPlayer->isLocalHuman() && !g_completeDrawAllCells) {
        if (g_game->getCurrHeroId() != -1)
            changed = updBottomViewHero(forceUpdate);
        else if (g_game->getCurrTownId() != -1)
            changed = updBottomViewTown(forceUpdate);
        else
            changed = updBottomViewNewTurn(forceUpdate);
    } else {
        changed = updBottomViewEnemyTurn(forceUpdate);
    }

    if (changed && drawWindow)
        m_advWindow->drawBottomView(update != 0);
}

// The bottom-view update family calls advManager::ClearBottomView, inlined
// here.
VA(0x00415f20, 0x87)
DC_ADDRESS(0x018f48, 0x7c)
MAC_ADDRESS(0x016864, 0x88)
bool advManager::updBottomViewEnemyTurn(bool forceUpdate)
{
    bool changed = false;

    if (m_bottomViewType != BOTTOM_VIEW_5) {
        changed = true;
        clearBottomView();
        m_bottomViewType = BOTTOM_VIEW_5;
        m_advWindow->setBottomView(new TBottomViewEnemyTurn(m_advWindow));
    }

    return changed;
}

VA(0x00415fb0, 0xB0)
DC_ADDRESS(0x018fc4, 0xd4)
MAC_ADDRESS(0x0168ec, 0xa4)
bool advManager::updBottomViewNewTurn(bool forceUpdate)
{
    if (!forceUpdate && m_bottomViewType == BOTTOM_VIEW_1) {
        m_advWindow->animateBottomView(0);
        return false;
    }

    clearBottomView();
    m_bottomViewType = BOTTOM_VIEW_1;
    m_advWindow->setBottomView(new TBottomViewNewTurn(m_advWindow));
    m_advWindow->updateResourceDisplay(true, true);
    return true;
}

// E:\gamedcs\advmgr.cpp:8968
// DC source row 8972 calls OverrideBottomView(this, 6, -1).
VA(0x00416060, 0xF7)
DC_ADDRESS(0x019098, 0x62)
MAC_ADDRESS(0x016990, 0x8c)  // anchor-global
void advManager::bvResMsg(const char* msg, int resType, int resQty)
{
    m_bottomViewResourceType = resType;
    m_bottomViewResourceQuantity = resQty;
    m_bottomViewMessage = msg;
    overrideBottomView(BOTTOM_VIEW_6, -1);
    g_advManager->updBottomView(true, true, true);
    m_advWindow->updateResourceDisplay(true, true);
}

VA(0x00416160, 0xAF)
DC_ADDRESS(0x0190fc, 0x96)
MAC_ADDRESS(0x016a1c, 0x94)
bool advManager::updBottomViewResMsg(bool forceUpdate)
{
    if (!forceUpdate && m_bottomViewType == BOTTOM_VIEW_6)
        return false;

    clearBottomView();
    m_bottomViewType = BOTTOM_VIEW_6;
    m_advWindow->setBottomView(new TBottomViewResourceMessage(
        m_advWindow, m_bottomViewResourceType, m_bottomViewResourceQuantity,
        &m_bottomViewMessage));
    return true;
}

// E:\gamedcs\advmgr.cpp:8994
VA(0x00416210, 0xD7)
DC_ADDRESS(0x019194, 0x3c)
MAC_ADDRESS(0x016ab0, 0x74)  // anchor-global
void advManager::bvMessage(const char* msg)
{
    m_bottomViewMessage = msg;
    overrideBottomView(BOTTOM_VIEW_7, -1);
    g_advManager->updBottomView(true, true, true);
}

VA(0x004162f0, 0xA1)
DC_ADDRESS(0x0191d0, 0xaa)
MAC_ADDRESS(0x016b24, 0x8c)
bool advManager::updBottomViewMessage(bool forceUpdate)
{
    if (!forceUpdate && m_bottomViewType == BOTTOM_VIEW_7)
        return false;

    clearBottomView();
    m_bottomViewType = BOTTOM_VIEW_7;
    m_advWindow->setBottomView(
        new TBottomViewMessage(m_advWindow, &m_bottomViewMessage));
    return true;
}

VA(0x004163a0, 0xA6)
DC_ADDRESS(0x01927c, 0x8e)
MAC_ADDRESS(0x016bb0, 0x98)
bool advManager::updBottomViewKingdom(bool forceUpdate)
{
    if (!forceUpdate && m_bottomViewType == BOTTOM_VIEW_2)
        return false;

    clearBottomView();
    m_bottomViewType = BOTTOM_VIEW_2;
    m_advWindow->setBottomView(new TBottomViewKingdom(m_advWindow));
    m_advWindow->updateResourceDisplay(true, true);
    return true;
}

VA(0x00416450, 0x9A)
DC_ADDRESS(0x01930c, 0x7c)
MAC_ADDRESS(0x016c48, 0x88)
bool advManager::updBottomViewHero(bool forceUpdate)
{
    if (!forceUpdate && m_bottomViewType == BOTTOM_VIEW_3)
        return false;

    clearBottomView();
    m_bottomViewType = BOTTOM_VIEW_3;
    m_advWindow->setBottomView(new TBottomViewHero(m_advWindow));
    return true;
}

VA(0x004164f0, 0x9A)
DC_ADDRESS(0x019388, 0x98)
MAC_ADDRESS(0x016cd0, 0x88)
bool advManager::updBottomViewTown(bool forceUpdate)
{
    if (!forceUpdate && m_bottomViewType == BOTTOM_VIEW_4)
        return false;

    clearBottomView();
    m_bottomViewType = BOTTOM_VIEW_4;
    m_advWindow->setBottomView(new TBottomViewTown(m_advWindow));
    return true;
}

// E:\gamedcs\advmgr.cpp:9063
// DC carries this free helper out of line; inlined into every quick-view
// caller. Native get_identify_level records TSkillMastery result, const
// playerData&, long i and hero* const this_hero.
DC_ADDRESS(0x019420, 0x9c)
MAC_ADDRESS(0x016d58, 0xcc)
static TSkillMastery getIdentifyLevel(type_point point)
{
    TSkillMastery result = eMasteryInvalid;
    const playerData& player = g_game->m_players[g_curWatchPlayer];

    for (long i = 0; i < player.m_numHeroes; i++) {
        hero* const thisHero = g_game->getHero(player.m_heroes[i]);
        if (thisHero->getIdentifyLevel() > result
            && thisHero->isInIdentifyRange(point))
            result = thisHero->getIdentifyLevel();
    }
    return result;
}

// Dreamcast advmgr.cpp:9088 calls Hero.h get_location before
// get_identify_level.
// Original DC public HeroQuickView@advManager@@QAAXHHH_N@Z proves
// displayDropShadow is bool.
VA(0x00416590, 0x210)
DC_ADDRESS(0x0194bc, 0x1b8)
MAC_ADDRESS(0x016e24, 0x1e8)
void advManager::heroQuickView(int heroId, int x, int y,
                               bool displayDropShadow)
{
    hero* theHero = g_game->getHero(heroId);
    type_point heroPoint = theHero->getLocation();

    TSkillMastery identifyLevel = getIdentifyLevel(heroPoint);

    TQuickHeroWindow::TViewLevel level;
    if (g_game->onSameTeam(theHero->m_owner, g_game->getLocalPlayerGamePos())
        || identifyLevel >= eMasteryAdvanced || m_debugViewAll)
        level = TQuickHeroWindow::ViewAll;
    else
        level = TQuickHeroWindow::ViewSome;

    TQuickHeroWindow window(theHero, level);
    window.m_x = limit(window.m_width / 2, x,
                     WINDOW_SCREEN_WIDTH - 1 - window.m_width / 2)
               - window.m_width / 2;
    window.m_y = limit(window.m_height / 2, y,
                     WINDOW_SCREEN_HEIGHT - 1 - window.m_height / 2)
               - window.m_height / 2;
    if (!displayDropShadow)
        window.m_type &= ~WINDOW_FLAG_SHADOWED;
    window.quickWindowWait();
}

// castle.obj's building-name reader, declared file locally (the
// AI_approximate_strength precedent).
const char* getBuildingName(int townType, int buildingId);

// E:\gamedcs\advmgr.cpp:9115
// DC 9120/9121 name GetTown and get_location; 9171 names
// HasBuilding(building, false), followed by is_legal_building. DC locals
// include enemy_player (reference), this_hero, shared long i, msg, iPlayer,
// infowin and view_level. The town is const, selecting the const getArmy
// overload (DC and Mac use the mutable twin). DC 9192/9193 place first = 1
// before calculateProduction.
// Original DC public TownQuickView@advManager@@QAAXHHH_N@Z likewise
// proves displayDropShadow is bool.
VA(0x004167a0, 0x7DB)
DC_ADDRESS(0x019674, 0x668)
MAC_ADDRESS(0x01700c, 0x638)  // anchor-callee
void advManager::townQuickView(int townId, int x, int y,
                               bool displayDropShadow)
{
    if (townId == -1)
        return;

    int player = g_game->getLocalPlayerGamePos();
    const town* const thisTown = g_game->getTown(townId);
    TSkillMastery identifyLevel = getIdentifyLevel(thisTown->getLocation());

    if (m_debugViewAll && thisTown->m_owner != g_netLocalGamePos) {
        std::string msg;
        playerData& enemyPlayer = g_game->m_players[thisTown->m_owner];
        unsigned char first = 1;

        msg = thisTown->m_name;
        msg += "\n\n";
        if (thisTown->m_garrisonHeroId >= 0) {
            const hero* thisHero = g_game->getHero(thisTown->m_garrisonHeroId);
            msg += thisHero->m_name;
            first = 0;
        }

        long i;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (thisTown->getArmy().m_armies[i] != CREATURE_NONE) {
                if (!first)
                    msg += ", ";
                first = 0;
                msg += formatString(
                    "%i %s", thisTown->getArmy().m_numTroops[i],
                    getArmyName(thisTown->getArmy().m_armies[i],
                                thisTown->getArmy().m_numTroops[i]));
            }
        }

        if (!first)
            msg += "\n\n";
        first = 1;
        for (i = 0; i < MAX_BUILDING_TYPE; i++) {
            type_building_id building = type_building_id(i);
            if (thisTown->hasBuilding(building, false)
                    && thisTown->isLegalBuilding(building)) {
                if (!first)
                    msg += ", ";
                first = 0;
                msg += getBuildingName(thisTown->m_type, building);
            }
        }

        msg += "\n\n";
        for (i = 0; i < NUM_RESOURCES; i++) {
            if (i > 0)
                msg += ", ";
            msg += formatString(
                "%i %s", enemyPlayer.m_resources[i], g_resourceNames[i]);
        }

        msg += "\n\nIncome:\n";
        first = 1;
        g_game->calculateProduction();
        for (i = 0; i < NUM_RESOURCES; i++) {
            if (enemyPlayer.m_ai.m_turnProductionResource[i] > 0) {
                if (!first)
                    msg += ", ";
                first = 0;
                msg += formatString(
                    "%i %s", enemyPlayer.m_ai.m_turnProductionResource[i],
                    g_resourceNames[i]);
            }
        }

        normalDialog(msg.c_str(), NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        return;
    }

    TQuickTownWindow::TViewLevel viewLevel;
    if (g_game->onSameTeam(thisTown->m_owner, player)
        || identifyLevel == eMasteryExpert)
        viewLevel = TQuickTownWindow::ViewAll;
    else if (g_game->getNumThievesGuilds(player) >= 2)
        viewLevel = TQuickTownWindow::ViewArmySizes;
    else
        viewLevel = g_game->getNumThievesGuilds(player) >= 1
                    ? TQuickTownWindow::ViewArmyTypes
                    : TQuickTownWindow::ViewNone;

    TQuickTownWindow infoWin(thisTown, viewLevel);
    infoWin.m_x = limit(infoWin.m_width / 2, x,
                     WINDOW_SCREEN_WIDTH - 1 - infoWin.m_width / 2)
               - infoWin.m_width / 2;
    infoWin.m_y = limit(infoWin.m_height / 2, y,
                     WINDOW_SCREEN_HEIGHT - 1 - infoWin.m_height / 2)
               - infoWin.m_height / 2;
    if (!displayDropShadow)
        infoWin.m_type &= ~WINDOW_FLAG_SHADOWED;
    infoWin.quickWindowWait();
}

// E:\gamedcs\advmgr.cpp:9243
// DC garrison_quick_view calls game::GetGarrison (its inline accessor).
// DC lines 9253/9257 assign Expert to identifyLevel for friendly/debug
// viewers, then test it separately; lines 9263/9267/9271 assign each view
// level in its own branch.
VA(0x00416f80, 0x1CD)
DC_ADDRESS(0x019cdc, 0x1a4)
MAC_ADDRESS(0x017644, 0x16c)  // anchor-callee
void advManager::garrisonQuickView(int id, int x, int y)
{
    if (id == -1)
        return;

    garrison* const thisGarrison = g_game->getGarrison(id);
    type_point point(thisGarrison->m_mapX, thisGarrison->m_mapY,
                     thisGarrison->m_mapZ);

    TSkillMastery identifyLevel = TSkillMastery(getIdentifyLevel(point));

    TQuickTownWindow::TViewLevel level;
    if (g_game->onSameTeam(thisGarrison->m_playerOwner, g_curWatchPlayer)
        || m_debugViewAll)
        identifyLevel = eMasteryExpert;
    if (identifyLevel == eMasteryExpert)
        level = TQuickTownWindow::ViewAll;
    else if (g_game->getNumThievesGuilds(g_curWatchPlayer) >= 2)
        level = TQuickTownWindow::ViewArmySizes;
    else if (g_game->getNumThievesGuilds(g_curWatchPlayer) >= 1)
        level = TQuickTownWindow::ViewArmyTypes;
    else
        level = TQuickTownWindow::ViewNone;

    TQuickTownWindow window(thisGarrison, level);
    window.center(x, y);
    window.quickWindowWait();
}

// The strength appraisal, declared file-locally (the events.cpp/townmgr.cpp
// precedent for ai_combat.obj's address).
long aiApproximateStrength(const hero* currentHero);

VA(0x00417150, 0x2C9)
DC_ADDRESS(0x019e80, 0x3b0)
MAC_ADDRESS(0x0177b0, 0x388)
void advManager::monsterQuickView(const NewmapCell* cell, int cellx, int celly)
{
    const int count = cell->m_extraInfo & 0xfff;
    TCreatureType type;
    type = TCreatureType(cell->m_objectIndex);

    playerData* localPlayer = g_game->getLocalPlayer();
    g_game->getLocalPlayerGamePos();

    TQuickCreatureWindow* window;
    bool showDetails = false;
    hero* const currHero = g_game->getHero(localPlayer->m_currHeroId);
    if (currHero) {
        bool inIdentifyRange;
        {
            type_point point(m_radarOrigin.m_x + cellx, m_radarOrigin.m_y + celly,
                             m_radarOrigin.m_z);
            inIdentifyRange = currHero->isInIdentifyRange(point);
        }
        if ((inIdentifyRange
             && currHero->getIdentifyLevel() != eMasteryInvalid)
            || m_debugViewAll) {
            int like = getLikeModifier(currHero, type);
            const int diplomacy = currHero->getSecondarySkill(eSecSkillDiplomacy);
            const float strengthRatio =
                static_cast<float>(aiApproximateStrength(currHero))
                / static_cast<float>(akCreatureTypeTraits[type].AI_value
                                     * count);
            int force = getForceModifier(strengthRatio);
            TQuickCreatureWindow::TDisposition disposition =
                static_cast<TQuickCreatureWindow::TDisposition>(
                    static_cast<long>(cell->m_extraInfo << 15) >> 27);

            TQuickCreatureWindow::TDisposition mood;
            if (disposition > force + diplomacy + like)
                mood = TQuickCreatureWindow::Attack;
            else if (disposition <= diplomacy + like + 1)
                mood = TQuickCreatureWindow::Join;
            else if (disposition <= like + 2 * diplomacy + 1)
                mood = TQuickCreatureWindow::JoinPrice;
            else if ((cell->m_extraInfo & 0x20000)
                     || disposition == force + diplomacy + like)
                mood = TQuickCreatureWindow::Attack;
            else
                mood = TQuickCreatureWindow::Flee;

            int cost = akCreatureTypeTraits[type].cost[GOLD] * count;
            window = new TQuickCreatureWindow(
                TQuickCreatureWindow::ViewAll, type, count, mood, cost);
            showDetails = true;
        }
    }
    if (!showDetails) {
        window = new TQuickCreatureWindow(TQuickCreatureWindow::ViewNone, type,
                                          count, TQuickCreatureWindow::Flee, 0);
    }
    window->m_x = limit(window->m_width / 2, cellx * 32,
                      WINDOW_SCREEN_WIDTH - 1 - window->m_width / 2)
                - window->m_width / 2;
    window->m_y = limit(window->m_height / 2, celly * 32,
                      WINDOW_SCREEN_HEIGHT - 1 - window->m_height / 2)
                - window->m_height / 2;
    window->quickWindowWait();
    if (window)
        delete window;
}

VA(0x00417420, 0x146)
DC_ADDRESS(0x01a230, 0x180)
MAC_ADDRESS(0x017b38, 0x18c)
void advManager::redrawAdvScreen(unsigned char update, unsigned char forceSaveBorder)
{
    const int playerId = g_game->getLocalPlayerGamePos();
    Bitmap816* const bmp = ResourceManager::GetBitmap816("AdvMap.pcx");

    if (bmp) {
        setPlayerPaletteColors(bmp->GetPalette().m_colors.m_data, playerId);
        bmp->Draw(0, 0, bmp->GetWidth(), bmp->GetHeight(),
                  g_windowManager->m_screenBitmap, 0, 0, false);
        bmp->dispose();
        m_heroLogoShowing = 0;
    }

    m_advWindow->updateButtons(false, false);
    m_advWindow->updateHeroLocators(-1, false, false);
    m_advWindow->updateTownLocators(-1, false, false);
    m_advWindow->updateQuestLogButton(false);
    updBottomView(true, false, false);
    m_advWindow->updateResourceDisplay(true, false);
    m_advWindow->drawWindow(false, WINDOW_ALL_WIDGETS_LOW,
                            WINDOW_ALL_WIDGETS_HIGH);
    m_advWindow->highlightLocators(false);
    completeDraw(false);
    updateRadar(false, true, false, false, false);

    if (update)
        g_windowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                      WINDOW_SCREEN_HEIGHT);
}

// Original DC public names prove bool context flags: DeactivateCurrTown/Hero
// use QAAX_N@Z, DemobilizeCurrHero uses QAAX_N0@Z, and MobilizeCurrHero/
// SetTownContext use QAAXH_N0@Z.
VA(0x00417570, 0x2A)
DC_ADDRESS(0x01a3b0, 0x3e)
MAC_ADDRESS(0x017cc4, 0x54)
void advManager::deactivateCurrTown(bool waitingPlayer)
{
    if (waitingPlayer)
        g_game->getLocalPlayer()->m_currTownId = -1;
    else
        g_currentPlayer->m_currTownId = -1;
}

VA(0x004175a0, 0x3A)
DC_ADDRESS(0x01a3f0, 0x50)
MAC_ADDRESS(0x017d18, 0x60)
void advManager::deactivateCurrHero(bool waitingPlayer)
{
    demobilizeCurrHero(waitingPlayer, false);
    if (waitingPlayer)
        g_game->getLocalPlayer()->m_currHeroId = -1;
    else
        g_currentPlayer->m_currHeroId = -1;
}

VA(0x004175e0, 0x9D)
DC_ADDRESS(0x01a440, 0xde)
MAC_ADDRESS(0x017d78, 0xe0)
void advManager::mobilizeCurrHero(int inMove, bool waitingPlayer, bool drawChanges)
{
    playerData* player = g_currentPlayer;

    if (waitingPlayer)
        player = g_game->getLocalPlayer();
    else if (m_curHeroMobile)
        return;

    if (player->m_currHeroId == -1) {
        int heroId = player->nextHero();
        int tID = player->nextTown();

        if (heroId != -1)
            setHeroContext(heroId, inMove, waitingPlayer, drawChanges);
        else if (tID != -1)
            setTownContext(tID, waitingPlayer, drawChanges);
    } else {
        setHeroContext(player->m_currHeroId, inMove, waitingPlayer,
                       drawChanges);
    }
}

// Dreamcast lines 9455/9461/9470 name curr and cell and preserve the
// getCurrHero, getLocation and updateScreen helper boundaries.
// DC 9435..9450 are four separate guard returns, not one conjunction.
VA(0x00417680, 0x1AF)
DC_ADDRESS(0x01a520, 0x13c)
MAC_ADDRESS(0x017e58, 0x14c)
void advManager::demobilizeCurrHero(bool waitingPlayer,
                                    bool drawChanges)
{
    if (waitingPlayer)
        return;
    if (!g_currentPlayer)
        return;
    if (g_game->getCurrHeroId() == -1)
        return;
    if (!m_curHeroMobile)
        return;

    m_curHeroMobile = 0;
    hero* curr = g_game->getCurrHero();
    stopCursor(true);
    curr->obscureCell();

    type_point point = curr->getLocation();
    NewmapCell* cell = getCell(point);

    curr->m_facing = m_cursorDirection;
    m_drawCursor = 0;

    if (!g_inViewWorld && drawChanges && g_completeDrawEnabled) {
        completeDraw(false);
        updateScreen(0, 0);
    }
}

// E:\gamedcs\advmgr.cpp:9476
// Makes a town the adventure view's subject: drop any mobile hero, clear
// the current-hero slot, centre the radar on the town and repoint the
// locator strip, the spell/sleep buttons and the ambient music at it.
// RedrawAdvScreen is reached through the g_advManager global, not `this`.
// DC lines 9477/9513/9528/9530 retain DeactivateCurrHero,
// HideRoute(0, 0, 1), get_map_center and town::get_location.
// Windows inlines DeactivateCurrHero.
VA(0x00417830, 0x2EB)
DC_ADDRESS(0x01a65c, 0x21a)
MAC_ADDRESS(0x017fa4, 0x27c)  // anchor-global
void advManager::setTownContext(int townId, bool waitingPlayer, bool update)
{
    deactivateCurrHero(waitingPlayer);

    playerData* player = g_currentPlayer;
    if (waitingPlayer)
        player = g_game->getLocalPlayer();
    player->m_currTownId = townId;

    town* currTown = g_game->getTown(player->m_currTownId);
    m_radarOrigin.m_x = currTown->m_mapX - HERO_VIEW_TILE_X;
    m_radarOrigin.m_y = currTown->m_mapY - HERO_VIEW_TILE_Y;
    m_radarOrigin.m_z = currTown->m_mapZ;

    m_advWindow->setElevationToggleImage(m_radarOrigin.m_z);

    int townSlot = 0;
    int i;
    for (i = 0; i < player->m_numTowns; i++) {
        if (player->m_townIds[i] == townId)
            townSlot = i;
    }

    if (waitingPlayer || g_currentPlayer->isLocalHuman()) {
        m_advWindow->updateTownLocators(townSlot, true, false);
        m_advWindow->updateHeroLocators(-1, true, false);
        m_advWindow->updateSpellButton(NULL);
        m_advWindow->updateSleepButton(NULL);
    }

    hideRoute(0, 0, 1);

    g_advManager->redrawAdvScreen(update, 0);

    type_point point = getMapCenter();
    setEnvironmentOrigin(point, 1);

    point = currTown->getLocation();

    int ground = getCell(point)->m_groundSet;
    if (ground != m_lastTerrain) {
        m_lastTerrain = ground;
        g_soundManager->switchAmbientMusic(g_terrainMusicIds[ground]);
    }

    g_inputManager->forceMouseMove();
    m_lastHoverX = 0;
}

// E:\gamedcs\advmgr.cpp:9544
// Makes a hero the acting one: drops the old town and hero selection,
// recentres the view on the new hero, refreshes the whole button strip and
// reseeds his route. Its callers (the select and key handlers, DoAdvCommand
// and MobilizeCurrHero) fix the parameter roles.
// MapExtraPosAndAdjacentsSet is inlined for the visibility probe around the
// hero. DC 9571 nests get_location and GetCell.
// Dreamcast proves the named hero::get_target boundary before SeedTo; DC
// lines 9648/9671 also retain Reseed(0, 0) and get_map_center.
// Original DC SetHeroContext@@QAAXHH_N0@Z proves two integer parameters
// followed by two bool flags; keep the same boolean domain through its helpers.
VA(0x00417b20, 0x63E)
DC_ADDRESS(0x01a878, 0x5c0)
MAC_ADDRESS(0x018220, 0x594)  // anchor-global
void advManager::setHeroContext(int heroId, int inMove, bool waitingPlayer, bool drawChanges)
{
    if (heroId == -1)
        return;

    // DC advmgr.cpp:9548/9551 retain these helpers in this order.
    deactivateCurrTown(waitingPlayer);
    if (!waitingPlayer && drawChanges)
        hideRoute(0, 0, 1);
    deactivateCurrHero(waitingPlayer);

    playerData* player = g_currentPlayer;
    if (waitingPlayer)
        player = g_game->getLocalPlayer();
    else
        m_curHeroMobile = 1;

    player->m_currHeroId = heroId;

    // DC 9570 reloads the selected player's current hero id after storing
    // it, then passes that member to GetHero.
    hero* curr = g_game->getHero(player->m_currHeroId);
    NewmapCell* cell = getCell(curr->getLocation());

    if (!waitingPlayer) {
        m_cursorType = (curr->m_flags & hero::HERO_FLAG_IN_BOAT)
                           ? BOAT
                           : HERO;
        m_cursorDirection = curr->m_facing;
        m_cursorSequence = curr->getStandSequence();
        m_cursorFrameCount = 0;
        if (g_remoteOn && !g_followPlayerMode && !g_completeDrawMessageBypass) {
            if (g_currentPlayer->isHuman()) {
                if (!g_currentPlayer->isLocalHuman())
                    return;
            } else if (!g_goSolo) {
                if (!g_game->isLastHuman(g_game->getLocalPlayerGamePos()))
                    return;
            }
        }
        curr->restoreCell();
    }

    unsigned char screenRedrawn = 0;
    if ((player->isLocalHuman() || !g_config.m_blackoutComputer)
        && mapExtraPosAndAdjacentsSet(curr->m_x, curr->m_y, curr->m_z,
                                      g_mapVisibilityBit)) {
        if (drawChanges)
            g_completeDrawEnabled = 1;
        if (!waitingPlayer && drawChanges)
            m_drawCursor = 1;
        m_radarOrigin.m_x = curr->m_x - HERO_VIEW_TILE_X;
        m_radarOrigin.m_y = curr->m_y - HERO_VIEW_TILE_Y;
        m_radarOrigin.m_z = curr->m_z;
        if (m_advWindow->setElevationToggleImage(m_radarOrigin.m_z))
            g_advManager->redrawAdvScreen(0, 0);
    }

    int found = player->findHero(heroId);
    if (found == -1)
        found = 0;

    if (waitingPlayer
        || (drawChanges && g_currentPlayer->isLocalHuman()
            && !g_completeDrawMessageBypass)) {
        m_advWindow->updateHeroLocators(found, drawChanges, false);
        m_advWindow->updateTownLocators(-1, drawChanges, false);
        m_advWindow->updateSpellButton(curr);
        m_advWindow->setSleepImage(curr->m_isSleeping);
        m_advWindow->updateSleepButton(curr);
        m_advWindow->updateResourceDisplay(true, false);
        m_advWindow->drawWindow(false, WINDOW_ALL_WIDGETS_LOW,
                                WINDOW_ALL_WIDGETS_HIGH);
    }

    if (drawChanges && !inMove
        && (m_status == STATUS_ACTIVE || g_currentPlayer->isLocalHuman())) {
        reseed(0, 0);
        if (curr->m_pathTargetX >= 0) {
            type_point routeTarget = curr->getTarget();
            seedTo(routeTarget);
        }
        showRoute(0, 0, 1);
    }

    if (player->isLocalHuman() && drawChanges && !g_completeDrawMessageBypass)
        updBottomView(true, true, false);

    if (g_currentPlayer->isLocalHuman())
        m_drawCursor = 1;

    if (drawChanges && g_completeDrawEnabled) {
        updateRadar(false, true, false, false, false);
        completeDraw(false);
        g_windowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                      WINDOW_SCREEN_HEIGHT);
    }

    type_point viewCentre = getMapCenter();
    setEnvironmentOrigin(viewCentre, 1);

    if (cell->m_groundSet != m_lastTerrain && drawChanges) {
        m_lastTerrain = cell->m_groundSet;
        g_soundManager->switchAmbientMusic(g_terrainMusicIds[m_lastTerrain]);
    }

    if (!m_heroMoving && drawChanges) {
        g_inputManager->forceMouseMove();
        m_lastHoverX = 0;
    }
}

// Original DC public SaveGame@@YA_N_N@Z proves the bool result and mode.
VA(0x00418160, 0x270)
DC_ADDRESS(0x01ae38, 0x32a)
MAC_ADDRESS(0x0187b4, 0x288)
bool saveGame(bool campaignWinMode)
{
    bool result = false;
    int humanCount = 0;
    if (!campaignWinMode) {
        g_advManager->disableButtons();
        for (int i = 0; i < NUM_PLAYERS; i++) {
            if (!g_game->m_playerDisabled[i] && g_game->isHuman(i))
                humanCount++;
        }
    }
    g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    if (g_inCampaign)
        sprintf(g_saveGameSuffix,
                DATA_COMPGEN(0x006603f8, campaignSaveExtension, ".CGM"));
    else
        sprintf(g_saveGameSuffix,
                DATA_COMPGEN(0x006603f0, saveExtensionFormat, ".GM%d"),
                humanCount);

    {
        TSingleSelectionWindow selection(SINGLE_SELECTION_SAVE_GAME);
        selection.doModal(false);
    }

    if (!campaignWinMode)
        g_advManager->redrawAdvScreen(1, 0);

    if (strlen(g_saveGameName) != 0) {
        strcat(g_saveGameName, g_saveGameSuffix);
        g_saveGameRequested = 1;
        int oldPos = g_netLocalGamePos;
        if (g_remoteOn) {
            int pos = g_game->getLocalPlayerGamePos();
            g_netLocalGamePos = pos;
            g_currentPlayer = &g_game->m_players[pos];
            g_curPlayerBit = 1 << pos;
        }
        CHourGlass hourGlass(true);
        result = g_game->saveGame(g_saveGameName, g_game->m_isTutorial,
                                  campaignWinMode, true, false);
        hourGlass.stop();
        if (g_remoteOn) {
            g_netLocalGamePos = oldPos;
            g_currentPlayer = &g_game->m_players[oldPos];
            g_curPlayerBit = 1 << oldPos;
        }
        if (result) {
            strtok(g_saveGameName,
                   DATA_COMPGEN(0x006603ec, saveExtensionDot, "."));
            char text[100];
            sprintf(text, g_generalText->GetText(GENERAL_TEXT_GAME_SAVED_FORMAT), g_saveGameName);
            normalDialog(text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
    }

    if (!campaignWinMode)
        g_advManager->enableButtons();
    return result;
}

// Per-priority playback volume for the adventure ambience. The row is
// retail .rdata local to this TU (name provisional; the akScrollSpeedInc
// pattern). It sits HERE, ahead of SetEnvironmentOrigin, because that is
// the first of its two readers in retail's source order (advmgr.cpp:9785
// against InsertSound's 10372) - it cannot have been declared any later.
DATA(0x0063a64c) static const int g_soundVolumes[8] = { 32, 28, 20, 10,
                                                        3,  2,  1,  0 };

VA(0x004183d0, 0x245)
DC_ADDRESS(0x01b164, 0x3ba)
MAC_ADDRESS(0x018a3c, 0x290)
void advManager::setEnvironmentOrigin(type_point point, int reset)
{
    const int maxRange = 4;
    if (!g_soundManager->m_playSounds)
        return;

    int i;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (m_soundArray[i].m_soundId != invalid_sound) {
            if (reset) {
                g_soundManager->stopSample(
                    m_loopedSample[m_soundArray[i].m_soundId]->memSample.memHSample);
                m_soundArray[i].m_soundId = invalid_sound;
                m_soundArray[i].m_priority = 0x7f;
            } else {
                m_soundArray[i].m_priority = 0x7f;
            }
        }
    }

    if (point.m_x == -1)
        return;

    if (!g_config.m_soundVolume)
        return;

    m_touchedSounds = 0;

    int soundsType;
    for (soundsType = 1; soundsType <= 2; soundsType++) {
        insertSound(point.m_x, point.m_y, point.m_z, 0, soundsType);

        for (int priority = 0; priority < maxRange; ++priority) {
            for (i = 0; i < 2 * priority; ++i) {
                insertSound(point.m_x - priority + i, point.m_y - priority,
                            point.m_z, priority, soundsType);
                insertSound(point.m_x + priority, point.m_y - priority + i,
                            point.m_z, priority, soundsType);
                insertSound(point.m_x + priority - i, point.m_y + priority,
                            point.m_z, priority, soundsType);
                insertSound(point.m_x - priority, point.m_y + priority - i,
                            point.m_z, priority, soundsType);
            }
        }
    }

    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (m_soundArray[i].m_soundId != invalid_sound
            && m_soundArray[i].m_priority > 5) {
            g_soundManager->stopSample(
                m_loopedSample[m_soundArray[i].m_soundId]->memSample.memHSample);
            m_soundArray[i].m_soundId = invalid_sound;
        }
        if (m_soundArray[i].m_soundId != invalid_sound
            && (m_touchedSounds & (1 << m_soundArray[i].m_soundId))) {
            g_soundManager->modifySample(
                m_loopedSample[m_soundArray[i].m_soundId]->memSample.memHSample, 100,
                g_soundVolumes[m_soundArray[i].m_priority]);
        }
    }
}

// The looping-sound resource names, one per e_looping_sound_id row, read
// by checkLoadSample's lazy loader (name provisional, role byte-proven).
DATA(0x0065f794) const char* g_loopingSoundNames[max_environment_sounds] = { "LoopAnim.wav", "LoopArch.wav", "LoopAren.wav", "LoopBehe.wav", "LoopBird.wav", "LoopBuoy.wav", "LoopCamp.wav", "LoopCave.wav", "LoopDead.wav", "LoopDevl.wav", "LoopDog.wav", "LoopDrag.wav", "LoopFact.wav", "LoopFall.wav", "LoopFire.wav", "LoopFlag.wav", "LoopFoun.wav", "LoopGemP.wav", "LoopGrem.wav", "LoopGrif.wav", "LoopHarp.wav", "LoopHors.wav", "LoopHydr.wav", "LoopLear.wav", "LoopLumb.wav", "LoopMagi.wav", "LoopMark.wav", "LoopMerc.wav", "LoopMill.wav", "LoopMine.wav", "LoopMon1.wav", "LoopMon2.wav", "LoopMonk.wav", "LoopMons.wav", "LoopOrc.wav", "LoopPega.wav", "LoopPike.wav", "LoopSanc.wav", "LoopShrin.wav", "LoopStar.wav", "LoopSulf.wav", "LoopSwar.wav", "LoopSwor.wav", "LoopTita.wav", "LoopUnic.wav", "LoopVolc.wav", "Loopair.wav", "loopcrys.wav", "loopcurs.wav", "loopden.wav", "loopdwar.wav", "loopeart.wav", "loopelf.wav", "loopfaer.wav", "loopgard.wav", "loopgate.wav", "loopgobl.wav", "looplepr.wav", "loopmant.wav", "loopmedu.wav", "loopnaga.wav", "loopogre.wav", "loopsire.wav", "loopskel.wav", "looptav.wav", "loopvent.wav", "loopwind.wav", "loopwhir.wav", "loopwolf.wav", "loopocea.wav" };

// Original: advManager::CheckLoadSample; advmgr.cpp:9929
DC_ADDRESS(0x01b520, 0x88)
MAC_ADDRESS(0x018ccc, 0x6c)
void advManager::checkLoadSample(e_looping_sound_id idNum)
{
    if (idNum <= invalid_sound || idNum >= max_environment_sounds)
        return;
    if (!m_loopedSample[idNum]) {
        trimLoopingSounds(4);
        m_loopedSample[idNum] = ResourceManager::GetSample(g_loopingSoundNames[idNum]);
    }
}

// E:\gamedcs\advmgr.cpp:9945
// The DC line table proves two source shapes: the MINE arm declares `type`
// and `abandoned` from two separate `mines[extraInfo]` expressions, and the
// non-trigger tail is a switch on object type with a nested switch on
// special terrain. GARRISON and CREATURE_GENERATOR_4 are two-value
// if-chains. The switch keeps source case order and separate equal-valued
// returns (CREATURE_SWORDSMAN keeps its own arm although the default
// returns the same sound).
VA(0x00418620, 0x5E4)
DC_ADDRESS(0x01b5a8, 0x866)
MAC_ADDRESS(0x018d38, 0x55c)  // anchor-global
e_looping_sound_id advManager::getSoundId(int x, int y, int z)
{
    NewmapCell* thisCell = m_fullMap->cell(x, y, z);

    if (thisCell->m_groundSet == eTerrainWater && thisCell->m_groundIndex < 21)
        return shore_sound;

    if (thisCell->m_isTrigger) {
        switch (thisCell->m_type) {
        case CREATURE_BANK:
            switch (thisCell->m_objectIndex) {
            case CREATURE_BANK_CYCLOPS: return cyclops_bank_sound;
            case CREATURE_BANK_DWARF: return dwarf_bank_sound;
            case CREATURE_BANK_GRIFFIN: return griffin_bank_sound;
            case CREATURE_BANK_IMP: return imp_bank_sound;
            case CREATURE_BANK_MEDUSA: return medusa_bank_sound;
            case CREATURE_BANK_NAGA: return naga_bank_sound;
            case CREATURE_BANK_DRAGONFLY: return dragonfly_bank_sound;
            default: return invalid_sound;
            }
        case MINE: {
            int type = g_game->getMine(thisCell->m_extraInfo)->m_type;
            unsigned char abandoned =
                g_game->getMine(thisCell->m_extraInfo)->m_isAbandoned;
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
            if (thisCell->m_objectIndex == GARRISON_NORMAL)
                return garrison_sound;
            if (thisCell->m_objectIndex == GARRISON_ANTI_MAGIC)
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
            switch (g_creatureGenerator1Types[thisCell->m_objectIndex]) {
            case CREATURE_BASILISK: return basilisk_generator_sound;
            case CREATURE_BEHEMOTH: return behemoth_generator_sound;
            case CREATURE_BEHOLDER: return beholder_generator_sound;
            case CREATURE_BLACK_KNIGHT: return black_knight_generator_sound;
            case CREATURE_BONE_DRAGON: return bone_dragon_generator_sound;
            case CREATURE_CAVALIER: return cavalier_generator_sound;
            case CREATURE_CENTAUR: return centaur_generator_sound;
            case CREATURE_AIR_ELEMENTAL: return air_elemental_generator_sound;
            case CREATURE_ANGEL: return angel_generator_sound;
            case CREATURE_CYCLOPS: return cyclops_generator_sound;
            case CREATURE_DEVIL: return devil_generator_sound;
            case CREATURE_SERPENT_FLY: return dragonfly_generator_sound;
            case CREATURE_DWARF: return dwarf_generator_sound;
            case CREATURE_EARTH_ELEMENTAL: return earth_elemental_generator_sound;
            case CREATURE_EFREETI: return efreet_generator_sound;
            case CREATURE_WOOD_ELF: return elf_generator_sound;
            case CREATURE_FIRE_ELEMENTAL: return fire_elemental_generator_sound;
            case CREATURE_STONE_GARGOYLE: return gargoyle_generator_sound;
            case CREATURE_GENIE: return genie_generator_sound;
            case CREATURE_WOLF_RIDER: return wolf_rider_generator_sound;
            case CREATURE_GNOLL: return gnoll_generator_sound;
            case CREATURE_GOBLIN: return goblin_generator_sound;
            case CREATURE_GOG: return gog_generator_sound;
            case CREATURE_GORGON: return gorgon_generator_sound;
            case CREATURE_GREEN_DRAGON: return green_dragon_generator_sound;
            case CREATURE_GRIFFIN: return griffin_generator_sound;
            case CREATURE_HARPY: return harpy_generator_sound;
            case CREATURE_HELL_HOUND: return hell_hound_generator_sound;
            case CREATURE_HYDRA: return hydra_generator_sound;
            case CREATURE_IMP: return imp_generator_sound;
            case CREATURE_LIZARDMAN: return lizardman_generator_sound;
            case CREATURE_MAGE: return mage_generator_sound;
            case CREATURE_MANTICORE: return manticore_generator_sound;
            case CREATURE_MEDUSA: return medusa_generator_sound;
            case CREATURE_MINOTAUR: return minotaur_generator_sound;
            case CREATURE_MONK: return monk_generator_sound;
            case CREATURE_NAGA_SENTINEL: return naga_generator_sound;
            case CREATURE_DEMON: return demon_generator_sound;
            case CREATURE_OGRE: return ogre_generator_sound;
            case CREATURE_ORC: return orc_generator_sound;
            case CREATURE_PIT_FIEND: return pit_fiend_generator_sound;
            case CREATURE_RED_DRAGON: return red_dragon_generator_sound;
            case CREATURE_ROC: return roc_generator_sound;
            case CREATURE_GREMLIN: return gremlin_generator_sound;
            case CREATURE_GIANT: return titan_generator_sound;
            case CREATURE_DENDROID_GUARD: return treefolk_generator_sound;
            case CREATURE_TROGLODYTE: return troglodyte_generator_sound;
            case CREATURE_WATER_ELEMENTAL: return water_elemental_generator_sound;
            case CREATURE_WIGHT: return wight_generator_sound;
            case CREATURE_WYVERN: return wyvern_generator_sound;
            case CREATURE_PEGASUS: return pegasus_generator_sound;
            case CREATURE_UNICORN: return unicorn_generator_sound;
            case CREATURE_LICH: return lich_generator_sound;
            case CREATURE_VAMPIRE: return vampire_generator_sound;
            case CREATURE_SKELETON: return skeleton_generator_sound;
            case CREATURE_WALKING_DEAD: return zombie_generator_sound;
            case CREATURE_PIKEMAN: return pikeman_generator_sound;
            case CREATURE_ARCHER: return crossbowman_generator_sound;
            case CREATURE_SWORDSMAN: return swordsman_generator_sound;
            default: return swordsman_generator_sound;
            }
        case CREATURE_GENERATOR_4:
            if (thisCell->m_objectIndex == CREATURE_GENERATOR_4_ELEMENTAL_CONFLUX)
                return elemental_conflux_sound;
            if (thisCell->m_objectIndex == CREATURE_GENERATOR_4_GOLEM_FACTORY)
                return golem_factory_sound;
            break;
        default:
            return invalid_sound;
        }
    } else {
        switch (thisCell->m_type) {
        case NOTHING:
            switch (thisCell->getSpecialTerrain()) {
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

VA(0x00418c10, 0x1B1)
DC_ADDRESS(0x01be10, 0x24a)
MAC_ADDRESS(0x019294, 0x1ec)
void advManager::insertSound(int x, int y, int z, int soundPriority,
                             int soundsType)
{
    if (x < 0 || y < 0 || z < 0 || x >= g_mapWidth || y >= g_mapHeight)
        return;

    e_looping_sound_id idNum = getSoundId(x, y, z);
    if (idNum == invalid_sound)
        return;

    // Quirk: m_touchedSounds is a 32-bit mask, but sound ids run to
    // max_environment_sounds (70); x86 masks the shift count, so ids 32 and
    // up alias lower bits.
    int i;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (m_soundArray[i].m_soundId == idNum) {
            if (m_soundArray[i].m_priority > soundPriority) {
                m_soundArray[i].m_priority = soundPriority;
                m_touchedSounds |= 1 << m_soundArray[i].m_soundId;
            }
            return;
        }
    }

    if (soundsType == 1)
        return;

    int best = -1;
    int bestPriority = soundPriority;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (m_soundArray[i].m_priority > bestPriority) {
            bestPriority = m_soundArray[i].m_priority;
            best = i;
        }
    }
    if (best == -1)
        return;

    if (m_soundArray[best].m_soundId != invalid_sound)
        g_soundManager->stopSample(
            m_loopedSample[m_soundArray[best].m_soundId]->memSample.memHSample);

    m_soundArray[best].m_soundId = idNum;
    m_soundArray[best].m_priority = soundPriority;

    checkLoadSample(idNum);

    m_loopedSample[idNum]->memSample.memVolume = g_soundVolumes[soundPriority];
    m_loopedSample[idNum]->memSample.memLooping = 0;
    m_loopedSample[idNum]->memSample.memCindex = 3;
    g_soundManager->memorySample(m_loopedSample[idNum]);
    m_touchedSounds ^= 1 << m_soundArray[best].m_soundId;
}

VA(0x00418dd0, 0x4DF)
DC_ADDRESS(0x01c05c, 0x426)
MAC_ADDRESS(0x019480, 0x3c8)
void advManager::showRoute(int updateScreen, int reseed, int changeButton)
{
    int steps;
    hero* curr;
    int moveAvail = 0;
    int testMobility;
    int i;
    TTerrainType nativeTerrain;
    type_point point;
    unsigned short* routeArrayPtr;
    int dir;
    int nextDir;
    int widgetStatus;

    if (!g_currentPlayer->isLocalHuman())
        return;
    if (g_game->getCurrHeroId() == -1) {
        hideRoute(updateScreen, 0, 1);
        return;
    }
    curr = g_game->getCurrHero();
    if (curr->m_pathTargetX == -1) {
        hideRoute(updateScreen, 1, 1);
        return;
    }

    seedTo(curr->getTarget());
    steps = g_searchArray->buildPath(curr, 59999);
    if (g_searchArray->getPathSteps() > 0 && steps > 0) {
        memset(m_routeArray, 0,
               g_game->getNumMapLevels() * g_mapWidth * g_mapHeight
                   * sizeof(unsigned short));
        m_showRoute = 1;
        testMobility = curr->m_movePoints;
        point = curr->getLocation();
        nativeTerrain = curr->m_army.getNativeTerrain();

        for (i = g_searchArray->getPathSteps() - 1; i >= 0; i--) {
            dir = g_searchArray->getStep(i);
            testMobility -= getTerrainCost(curr, point, dir, testMobility);
            point.m_x += g_normalDirTable[dir].m_x;
            point.m_y += g_normalDirTable[dir].m_y;
            if (i == 0) {
                routeArrayPtr = getRouteArrayPtr(point.m_x, point.m_y, point.m_z);
                *routeArrayPtr = 1;
            } else {
                nextDir = g_searchArray->getStep(i - 1);
                routeArrayPtr = getRouteArrayPtr(point.m_x, point.m_y, point.m_z);
                *routeArrayPtr = g_routeArrowFrames[nextDir][dir] + 2;
            }
            if (testMobility < 0) {
                routeArrayPtr = getRouteArrayPtr(point.m_x, point.m_y, point.m_z);
                *routeArrayPtr += 0x19;
            } else {
                moveAvail = 1;
            }
        }
        if (changeButton) {
            widgetStatus = moveAvail ? widget::WIDGET_CLEAR_STATUS
                                     : widget::WIDGET_SET_STATUS;
            g_windowManager->broadcastMessage(
                MESSAGE_WIDGET, widgetStatus, TAdventureMapWindow::MOVE_ID,
                widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
        }
    } else {
        hideRoute(updateScreen, 1, 1);
    }
    if (updateScreen) {
        completeDraw(false);
        this->updateScreen(0, 0);
    }
}

VA(0x00419300, 0x14C)
DC_ADDRESS(0x01c484, 0xfc)
MAC_ADDRESS(0x019848, 0x110)
void advManager::hideRoute(int updateScreen, int removeTarget,
                           int changeButton)
{
    if (!g_currentPlayer->isLocalHuman()
        && (!g_debugLevel || !g_aiHeroMoveActive))
        return;

    if (changeButton) {
        g_windowManager->broadcastMessage(
            MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
            TAdventureMapWindow::MOVE_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
    }

    if (removeTarget) {
        int heroId = g_game->getCurrHeroId();
        if (heroId != -1) {
            hero* currentHero = g_game->getCurrHero();
            currentHero->m_pathTargetX = -1;
            currentHero->m_pathTargetY = -1;
        }
    }

    if (!m_showRoute)
        return;
    m_showRoute = 0;
    if (!updateScreen)
        return;

    completeDraw(false);
    this->updateScreen(0, 0);
}

// Original: advManager::CheckDimHero; advmgr.cpp:10558
// Inlined in DoAdvCommand, ProcessKeyPress and ProcessSearch, adding
// hero-locator and next-hero-button refreshes after the shared ShowRoute
// call; both refreshes go through the gpAdvManager global.
DC_ADDRESS(0x01c580, 0x6c)
MAC_ADDRESS(0x019958, 0xc8)
void advManager::checkDimHero()
{
    if (!g_currentPlayer->isLocalHuman() || g_game->getCurrHeroId() == -1)
        return;
    if (!g_game->getCurrHero()->isMobile()) {
        showRoute(1, 0, 0);
        g_advManager->m_advWindow->updateHeroLocators(-1, true, true);
        g_advManager->checkDimNextHeroBut();
    }
}

VA(0x00419450, 0x43)
DC_ADDRESS(0x01c5ec, 0x5e)
MAC_ADDRESS(0x019a20, 0x78)
void advManager::checkDimNextHeroBut()
{
    if (g_currentPlayer->isLocalHuman() && g_currentPlayer->hasMobileHero())
        m_advWindow->widgetClearStatus(
            TAdventureMapWindow::NEXT_HERO_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
    else
        m_advWindow->widgetSetStatus(
            TAdventureMapWindow::NEXT_HERO_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
}

// Dreamcast advmgr.cpp:10586 calls game::GetCurrHero.
VA(0x004194a0, 0xC7)
DC_ADDRESS(0x01c64c, 0x104)
MAC_ADDRESS(0x019a98, 0x148)  // MAC_ABSTRACTION_FROM(tokens1:3f7c4740d528,52.3256): canonical game::getCurrHeroId replaces the direct current-player read; same loads, but the inline boundary grows the CW frame by 16 bytes.
void advManager::seedTo(type_point target)
{
    if (!g_currentPlayer->isLocalHuman())
        return;

    int heroId = g_game->getCurrHeroId();
    if (heroId == -1)
        return;

    hero* currentHero = g_game->getCurrHero();
    type_point start = currentHero->getLocation();

    if (!m_seedingValid) {
        g_searchArray->seedPosition(currentHero, start, target, 59999,
                                    m_cursorType == BOAT,
                                    const_normal_search,
                                    currentHero->m_movePoints, 0);
    } else {
        if (m_fullySeeded)
            return;
        g_searchArray->seedPosition(currentHero, start, target, 59999,
                                    m_cursorType == BOAT,
                                    const_normal_search,
                                    currentHero->m_movePoints, 1);
    }
}

VA(0x00419570, 0x49)
DC_ADDRESS(0x01c750, 0x92)
MAC_ADDRESS(0x019be0, 0x68)
void advManager::forceNewHover()
{
    if (g_currentPlayer->isLocalHuman()) {
        int x;
        int y;
        g_mouseManager->mouseCoords(x, y);
        m_lastHoverX = -1;
        processHover(x, y);
    }
}

// The per-speed scroll step. Dreamcast advmgr.obj publishes the static
// (S_LDATA32 akScrollSpeedInc); retail's ScreenScroll indexes the same
// three-int row.
DATA(0x0063a66c) static const int g_scrollSpeedInc[3] = { 1, 2, 3 };

// E:\gamedcs\advmgr.cpp:10624
VA(0x004195c0, 0x258)
DC_ADDRESS(0x01c7e4, 0x324)
MAC_ADDRESS(0x019c48, 0x208)  // anchor-callee
void advManager::screenScroll(int dir, int changeMouse)
{
    g_config.m_windowScrollSpeed =
        limit(0, g_config.m_windowScrollSpeed, 2);

    int inc = g_scrollSpeedInc[g_config.m_windowScrollSpeed];
    int x = m_radarOrigin.m_x;
    int y = m_radarOrigin.m_y;
    g_lastMapScrollTime = GameTime::get();

    switch (dir) {
    case ADV_SCROLL_NORTH - ADV_SCROLL_POINTER:
        y -= inc;
        break;
    case ADV_SCROLL_NORTHEAST - ADV_SCROLL_POINTER:
        x += inc;
        y -= inc;
        break;
    case ADV_SCROLL_EAST - ADV_SCROLL_POINTER:
        x += inc;
        break;
    case ADV_SCROLL_SOUTHEAST - ADV_SCROLL_POINTER:
        x += inc;
        y += inc;
        break;
    case ADV_SCROLL_SOUTH - ADV_SCROLL_POINTER:
        y += inc;
        break;
    case ADV_SCROLL_SOUTHWEST - ADV_SCROLL_POINTER:
        x -= inc;
        y += inc;
        break;
    case ADV_SCROLL_WEST - ADV_SCROLL_POINTER:
        x -= inc;
        break;
    case ADV_SCROLL_NORTHWEST - ADV_SCROLL_POINTER:
        x -= inc;
        y -= inc;
        break;
    }

    if (changeMouse)
        g_mouseManager->setPointer(dir + ADV_SCROLL_POINTER,
                                   mouseManager::ADVENTURE_SET);

    if (x < -HERO_VIEW_TILE_X)
        x = -HERO_VIEW_TILE_X;
    if (x > g_mapWidth - 10)
        x = g_mapWidth - 10;
    if (y < -HERO_VIEW_TILE_Y)
        y = -HERO_VIEW_TILE_Y;
    if (y > g_mapHeight - 9)
        y = g_mapHeight - 9;

    if (x != m_radarOrigin.m_x || y != m_radarOrigin.m_y) {
        demobilizeCurrHero(false, false);
        m_radarOrigin.m_x = x;
        m_radarOrigin.m_y = y;
        // Dreamcast and Mac retain these three helper calls.
        updateRadar(true, true, false, false, false);
        completeDraw(false);
        updateScreen(0, 0);
    }
}

// The DC also emits MouseInScrollZone (dc 0x1ccf8); its canonical member
// definition follows this routine. Dreamcast advmgr.cpp:10747 calls
// mouseManager::GetFrame twice.
VA(0x00419820, 0x169)
DC_ADDRESS(0x01cb08, 0x1f0)
MAC_ADDRESS(0x019e50, 0x1a0)
void advManager::checkScreenScroll()
{
    const int noScrollDirection = 100;
    int dir = noScrollDirection;
    int x;
    int y;
    g_mouseManager->mouseCoords(x, y);

    if (x >= 0 && x < WINDOW_SCREEN_WIDTH && y >= 0
        && y < WINDOW_SCREEN_HEIGHT) {
        if (x < HOVER_SCROLL_MARGIN) {
            if (y < HOVER_SCROLL_MARGIN)
                dir = ADV_SCROLL_NORTHWEST - ADV_SCROLL_POINTER;
            else if (y > HOVER_SCROLL_BOTTOM)
                dir = ADV_SCROLL_SOUTHWEST - ADV_SCROLL_POINTER;
            else
                dir = ADV_SCROLL_WEST - ADV_SCROLL_POINTER;
        } else if (x > HOVER_SCROLL_RIGHT) {
            if (y < HOVER_SCROLL_MARGIN)
                dir = ADV_SCROLL_NORTHEAST - ADV_SCROLL_POINTER;
            else if (y > HOVER_SCROLL_BOTTOM)
                dir = ADV_SCROLL_SOUTHEAST - ADV_SCROLL_POINTER;
            else
                dir = ADV_SCROLL_EAST - ADV_SCROLL_POINTER;
        } else if (y < HOVER_SCROLL_MARGIN) {
            dir = ADV_SCROLL_NORTH - ADV_SCROLL_POINTER;
        } else if (y > HOVER_SCROLL_BOTTOM) {
            dir = ADV_SCROLL_SOUTH - ADV_SCROLL_POINTER;
        }
    }
    if (dir != noScrollDirection) {
        unsigned long now = GameTime::get();
        if (now - g_lastMapScrollTime < 70)
            return;
        g_lastMapScrollTime += 70;
        if (now - g_lastMapScrollTime >= 70)
            g_lastMapScrollTime = now - 70;

        int origX = m_radarOrigin.m_x;
        int origY = m_radarOrigin.m_y;
        screenScroll(dir, 1);
        if (g_mouseManager->getFrame() >= ADV_SCROLL_POINTER
            && g_mouseManager->getFrame() <= ADV_SCROLL_NORTHWEST
            && origX == m_radarOrigin.m_x && origY == m_radarOrigin.m_y)
            g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    } else {
        g_lastMapScrollTime = GameTime::get();
    }
}

// DC advmgr.cpp:10756 records MouseInScrollZone as an ordinary public member.
// Inlined in ProcessHover.
DC_ADDRESS(0x01ccf8, 0x6e)
MAC_ADDRESS(0x019ff0, 0x84)
int advManager::mouseInScrollZone()
{
    int rx;
    int ry;
    g_mouseManager->mouseCoords(rx, ry);
    if (rx < 0 || rx >= WINDOW_SCREEN_WIDTH || ry < 0
        || ry >= WINDOW_SCREEN_HEIGHT)
        return 0;
    if (rx >= advManager::HOVER_SCROLL_MARGIN && rx <= advManager::HOVER_SCROLL_RIGHT
        && ry >= advManager::HOVER_SCROLL_MARGIN && ry <= advManager::HOVER_SCROLL_BOTTOM)
        return 0;
    return 1;
}

// Dreamcast advmgr.cpp:10782/10785/10830/10836 calls GetCurrTownId,
// GetCurrTown, get_map_center and Reseed.
VA(0x00419990, 0x2E3)
DC_ADDRESS(0x01cd68, 0x352)
MAC_ADDRESS(0x01a074, 0x2d4)
void advManager::setInitialMapOrigin()
{
    m_lastHoverX = m_lastHoverY = 0;

    if (g_currentPlayer->isLocalHuman() && g_game->getCurrTownId() != -1) {
        town* startTown = g_game->getCurrTown();
        m_radarOrigin.m_x = startTown->m_mapX - HERO_VIEW_TILE_X;
        m_radarOrigin.m_y = startTown->m_mapY - HERO_VIEW_TILE_Y;
        m_radarOrigin.m_z = startTown->m_mapZ;
    } else if (g_currentPlayer->isLocalHuman()) {
        mobilizeCurrHero(0, false, false);
    } else {
        // Both arms above already took the local-human case, so this
        // always selects the local player.
        playerData* player = g_currentPlayer->isLocalHuman()
                                 ? g_currentPlayer
                                 : g_game->getLocalPlayer();
        if (player->m_numHeroes > 0) {
            // The hero pool is indexed directly, without getHero's -1 guard.
            hero* startHero = &g_game->m_heroes[player->m_heroes[0]];
            m_radarOrigin.m_x = startHero->m_x - HERO_VIEW_TILE_X;
            m_radarOrigin.m_y = startHero->m_y - HERO_VIEW_TILE_Y;
            m_radarOrigin.m_z = startHero->m_z;
        } else if (player->m_numTowns > 0) {
            // The town pool is indexed without a guard too.
            town* startTown = &g_game->m_towns[player->m_townIds[0]];
            m_radarOrigin.m_x = startTown->m_mapX - HERO_VIEW_TILE_X;
            m_radarOrigin.m_y = startTown->m_mapY - HERO_VIEW_TILE_Y;
            m_radarOrigin.m_z = startTown->m_mapZ;
        } else {
            m_radarOrigin.m_x = 0;
            m_radarOrigin.m_y = 0;
            m_radarOrigin.m_z = 0;
        }
    }

    m_advWindow->setElevationToggleImage(m_radarOrigin.m_z);

    type_point center = getMapCenter();

    m_lastTerrain = getCell(center)->m_groundSet;
    g_soundManager->switchAmbientMusic(g_terrainMusicIds[m_lastTerrain]);
    setEnvironmentOrigin(center, 1);
    reseed(0, 0);

    checkDimNextHeroBut();
}

VA(0x00419c80, 0x171)
DC_ADDRESS(0x01d0bc, 0x250)
MAC_ADDRESS(0x01a348, 0x170)
void popupPlayerTurnInfo()
{
    if (IsIconic(g_hwndApp))
        ShowWindow(g_hwndApp, SW_RESTORE);

    g_soundManager->stopMP3();
    SetForegroundWindow(g_hwndApp);
    g_mouseManager->setPointer(0, mouseManager::DEFAULT_SET);

    if (!g_currentPlayer->isLocalHuman())
        g_advManager->overrideBottomView(advManager::BOTTOM_VIEW_DEFAULT, -1);

    g_soundManager->m_playSounds = 1;
    SAMPLE2 sample2 = loadPlaySample("SysMsg.wav");

    if (!g_goSolo) {
        char text[256];
        const char* format =
            g_generalText->GetText(GENERAL_TEXT_PLAYER_TURN_FORMAT);
        sprintf(text, format, g_game->getLocalPlayer()->getName());

        int dialogReturn;
        do {
            normalDialogTimeOut(text, NORMAL_DIALOG_DEFAULT, 15000, -1, -1,
                                RES_COLOR, g_game->getLocalPlayerGamePos(),
                                -1, 0, -1, -1, 0);
            dialogReturn = g_windowManager->m_dialogReturn;
            if (dialogReturn == DIALOG_RETURN_TIMEOUT) {
                if (IsIconic(g_hwndApp))
                    ShowWindow(g_hwndApp, SW_RESTORE);
                SetForegroundWindow(g_hwndApp);
                Sleep(500);
                // Windows replays the notification after a timed-out dialog
                // (Mac has only the initial loadPlaySample call).
                sample2 = loadPlaySample("SysMsg.wav");
            }
        } while (dialogReturn == DIALOG_RETURN_TIMEOUT
                 && !g_turnDuration.isExpired());

        clearMemSample(sample2);
    }
}

// DC advmgr.cpp:10965 calls ForceNewHover; inlined here.
VA(0x00419e00, 0x300)
DC_ADDRESS(0x01d30c, 0x3e0)
MAC_ADDRESS(0x01a4b8, 0x39c)
void advManager::startLocalPlayerTurn()
{
    if (g_game->m_playerDisabled[g_netLocalGamePos])
        computeAdvNetControl();

    if (g_currentPlayer->isLocalHuman()) {
        if (g_goSolo) {
            g_goSolo = false;
            normalDialogTimeOut(g_generalText->GetText(GENERAL_TEXT_PRESS_ESC_TO_CANCEL_SOLO_MODE),
                                NORMAL_DIALOG_YESNO, 2000, -1, -1,
                                -1, 0, -1, 0, -1, -1, 0);
            if (g_windowManager->m_dialogReturn == DIALOG_RETURN_DECLINE) {
                g_game->m_players[g_soloPos].m_isHuman = 1;
                g_game->m_players[g_soloPos].m_isLocal = 1;
                g_goSolo = false;
                g_mapVisibilityBit = 1 << g_soloPos;
            } else {
                g_goSolo = true;
            }
        }

        g_game->cancelComputerScreen();
        g_thisNetGotAdventureControl = 1;
        g_soundManager->m_playSounds = 0;

        CTurnUpdateMsg msg(g_game->getLocalPlayerGamePos());
        transmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        g_turnDuration.start();
        popupPlayerTurnInfo();
        g_playerTurn = g_game->getLocalPlayerGamePos();
        g_weMoved = 1;
    }

    if ((g_game->m_day != 1
         || (g_game->m_week == 1 && g_game->m_month == 1))
        && g_remoteOn && g_currentPlayer->isLocalHuman()) {
        g_soundManager->m_playSounds = 1;
        startAITheme();
        g_soundManager->m_playSounds = 0;
        g_forceSwitchMusic = GameTime::get();
    }
    g_game->doNewTurn();

    m_advWindow->updateHeroLocators(-1, true, true);
    m_advWindow->updateTownLocators(-1, true, true);
    m_advWindow->updateResourceDisplay(true, true);

    g_advManager->forceNewHover();

    g_soundManager->m_playSounds = 1;
    if (g_game->m_isCheater && !g_lastCheaterState) {
        g_lastCheaterState = 1;
        sprintf(g_text, DATA_COMPGEN(0x0066040c, turnPopupLineFormat, "%s\n"),
                g_generalText->GetText(GENERAL_TEXT_CHEAT_DETECTED));
        normalDialog(g_text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
    }
    if (g_debugLevel > 0 && !g_lastDebugState) {
        g_lastDebugState = 1;
        sprintf(g_text, "%s\n", g_generalText->GetText(GENERAL_TEXT_DEBUG_LEVEL_DETECTED));
        normalDialog(g_text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
    }
}

VA(0x0041a100, 0xD9)
DC_ADDRESS(0x01d6ec, 0x118)
MAC_ADDRESS(0x01a854, 0xcc)
void advManager::loadRemote(unsigned char makeOrig)
{
    g_turnDuration.clear();
    CHourGlass hourGlass(true);

    int monthType = g_monthType;
    int monthTypeExtra = g_monthTypeExtra;
    WeekType weekType = g_weekType;
    int weekTypeExtra = g_weekTypeExtra;

    g_game->loadGame(g_config.m_rcFile, 0, 1);
    if (makeOrig)
        g_game->saveGame("orig.dat", false, false, false, true);

    g_monthType = monthType;
    g_monthTypeExtra = monthTypeExtra;
    g_weekType = weekType;
    g_weekTypeExtra = weekTypeExtra;

    hourGlass.stop();
    startLocalPlayerTurn();
}

VA(0x0041a1e0, 0xF1)
DC_ADDRESS(0x01d804, 0x1dc)
MAC_ADDRESS(0x01a920, 0x378)
void advManager::trimLoopingSounds(int maxSoundsAllowed)
{
    if (g_highMemBuffer > 0)
        maxSoundsAllowed += g_highMemBuffer / 100;

    if (g_mapWidth != ADVENTURE_XLARGE_MAP_WIDTH)
        ++maxSoundsAllowed;

    if (maxSoundsAllowed >= max_environment_sounds)
        return;

    int soundsFound = 0;
    char saveSounds[max_environment_sounds];
    memset(saveSounds, 0, sizeof(saveSounds));

    int i;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; ++i) {
        int soundId = m_soundArray[i].m_soundId;
        if (soundId >= 0 && soundId < max_environment_sounds)
            ++saveSounds[soundId];
    }

    for (i = 0; i < max_environment_sounds; ++i) {
        if (saveSounds[i])
            ++soundsFound;
    }

    if (soundsFound < maxSoundsAllowed) {
        for (i = 0; i < max_environment_sounds; ++i) {
            if (!saveSounds[i] && m_loopedSample[i]) {
                ++soundsFound;
                ++saveSounds[i];
                if (soundsFound >= maxSoundsAllowed)
                    break;
            }
        }
    }

    for (i = 0; i < max_environment_sounds; ++i) {
        if (m_loopedSample[i] && !saveSounds[i]) {
            m_loopedSample[i]->dispose();
            m_loopedSample[i] = NULL;
        }
    }
}

VA(0x0041a2e0, 0xBC)
DC_ADDRESS(0x01d9e0, 0x11a)
MAC_ADDRESS(0x01ac98, 0x11c)
void advManager::disableButtons()
{
    if (g_advManager->m_status != baseManager::STATUS_ACTIVE)
        return;
    m_advWindow->widgetClearStatus(TAdventureMapWindow::KINGDOM_OVERVIEW_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::ELEVATION_TOGGLE_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::QUEST_LOG_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::SLEEP_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::MOVE_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::CAST_SPELL_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::ADVENTURE_OPTIONS_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::SYSTEM_OPTIONS_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::NEXT_HERO_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::END_TURN_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::HERO_UP_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::HERO_DOWN_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::TOWN_UP_ID,
                                 widget::WIDGET_ACTIVE);
    m_advWindow->widgetClearStatus(TAdventureMapWindow::TOWN_DOWN_ID,
                                 widget::WIDGET_ACTIVE);
}

VA(0x0041a3a0, 0xBC)
DC_ADDRESS(0x01dafc, 0x128)
MAC_ADDRESS(0x01adb4, 0x11c)
void advManager::enableButtons()
{
    if (g_advManager->m_status != baseManager::STATUS_ACTIVE)
        return;
    m_advWindow->widgetSetStatus(TAdventureMapWindow::KINGDOM_OVERVIEW_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::ELEVATION_TOGGLE_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::QUEST_LOG_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::SLEEP_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::MOVE_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::CAST_SPELL_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::ADVENTURE_OPTIONS_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::SYSTEM_OPTIONS_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::NEXT_HERO_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::END_TURN_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::HERO_UP_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::HERO_DOWN_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::TOWN_UP_ID,
                               widget::WIDGET_ACTIVE);
    m_advWindow->widgetSetStatus(TAdventureMapWindow::TOWN_DOWN_ID,
                               widget::WIDGET_ACTIVE);
}

// Original DC ?FindAdjacentMonster@advManager@@QAA_NUtype_point@@AAU2@0@Z
// proves the bool result and the type_point& result parameter.
VA(0x0041a460, 0x1FB)
DC_ADDRESS(0x01dc24, 0x1be)
MAC_ADDRESS(0x01aed0, 0x300)
bool advManager::findAdjacentMonster(type_point point, type_point& result, type_point excluded)
{
    RECT rect;
    int x;
    int y;
    NewmapCell* mapCell;

    // dc 0x1dc24 rows 11130-11133: max, max, min, min - the includes.h
    // wrappers again, with the bound leading in every call.
    rect.left = max(0, point.m_x - 1);
    rect.top = max(0, point.m_y - 1);
    rect.right = min(g_mapWidth, point.m_x + 2);
    rect.bottom = min(g_mapHeight, point.m_y + 2);

    mapCell = m_fullMap->cell(point.m_x, point.m_y, point.m_z);
    unsigned char centerIsWater = mapCell->m_groundSet == eTerrainWater;
    if (mapCell->cellIsTrigger()
        && !akAdvObjectTypeTraits[mapCell->getMapObject()].m_enterableFromNorth)
        rect.top = point.m_y;

    for (x = rect.left; x < rect.right; ++x) {
        for (y = rect.top; y < rect.bottom; ++y) {
            mapCell = m_fullMap->cell(x, y, point.m_z);
            if (mapCell->m_type == MONSTER && mapCell->m_isTrigger
                && (mapCell->m_groundSet == eTerrainWater) == centerIsWater
                && (x != excluded.m_x || y != excluded.m_y
                    || point.m_z != excluded.m_z)) {
                result.m_x = x;
                result.m_y = y;
                result.m_z = point.m_z;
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
VA(0x0041a660, 0xEB)
DC_ADDRESS(0x01dde4, 0x196)
MAC_ADDRESS(0x01b1d0, 0x160)
void computeAdvNetControl()
{
    if (!g_remoteOn) {
        g_thisNetGotAdventureControl = 1;
        return;
    }

    int lastHuman = -1;
    int player;
    if (g_game->m_playerDisabled[g_netLocalGamePos]) {
        player = (g_netLocalGamePos + 1) % NUM_PLAYERS;
        while (player != g_netLocalGamePos) {
            if (!g_game->m_playerDisabled[player] && g_game->isHuman(player)) {
                g_thisNetGotAdventureControl = g_game->isLocalHuman(player);
                return;
            }
            player = (player + 1) % NUM_PLAYERS;
        }
    }

    player = (g_netLocalGamePos + 1) % NUM_PLAYERS;
    while (player != g_netLocalGamePos) {
        player = (player + 1) % NUM_PLAYERS;
        if (!g_game->m_playerDisabled[player] && g_game->isHuman(player))
            lastHuman = player;
    }
    g_thisNetGotAdventureControl = g_game->isLocalHuman(lastHuman);
}

VA(0x0041a750, 0x97)
DC_ADDRESS(0x01df7c, 0xec)
MAC_ADDRESS(0x01b330, 0xd8)
int mapExtraPosAndAdjacentsSet(int x, int y, int z, unsigned char bit)
{
    if (getMapExtra(x, y, z) & bit)
        return 1;

    for (int testX = x - 1; testX <= x + 1; ++testX) {
        if (testX >= 0 && testX < g_mapWidth) {
            for (int testY = y - 1; testY <= y + 1; ++testY) {
                if (testY >= 0 && testY < g_mapHeight
                    && (getMapExtra(testX, testY, z) & bit))
                    return 1;
            }
        }
    }
    return 0;
}

// E:\gamedcs\advmgr.cpp:11220
// The obelisk puzzle viewer. The puzzle art is picked by the local
// player's ALIGNMENT (setup.alignment[pos], the faction), the grail
// X-mark is the arrow tileset's frame 0 centred on the ultimate-
// artifact cell over a CompleteDraw of the puzzle origin, colorized
// to 0.625 hue and fizzled forward over 220ms unless every piece is
// already revealed (PUZZLE_PIECE_COUNT).
// PuzzleDraw keeps the Bitmap16Bit-taking DrawTile wrapper recorded by DC
// at 0x1e398; both helpers are inlined here. DC advmgr.cpp:11281 calls
// get_map_center at the closing recenter step.
VA(0x0041a7f0, 0x307)
DC_ADDRESS(0x01e068, 0x2f8)
MAC_ADDRESS(0x01b408, 0x2b0)  // anchor-callee
void advManager::viewPuzzle()
{
    g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    demobilizeCurrHero(false, true);
    int pos = g_game->getLocalPlayerGamePos();
    g_game->setupPuzzlePieces(pos, 0);
    TPuzzleWindow puzzle(g_game->getPlayerAlignment(pos));
    SAMPLE2 sample2 = loadPlaySample("Obelisk.wav");
    puzzle.updatePuzzle(1);
    drawAdventureMapGems();
    g_windowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                  WINDOW_SCREEN_HEIGHT);

    if (g_game->m_numObelisks > 0) {
        g_windowManager->saveFizzleSourceX(8, 8, 592, 544);
        type_point centre = g_game->getPuzzleOrigin();
        puzzleDraw(centre.m_x, centre.m_y, centre.m_z,
                   g_game->m_ultimateArtifactX, g_game->m_ultimateArtifactY);
        g_windowManager->m_screenBitmap->Colorize(8, 8, 592, 544, 0.625f,
                                                0.0f);
        int revealed = puzzle.updatePuzzle(0);
        drawAdventureMapGems();
        if (revealed != TPuzzleWindow::PUZZLE_PIECE_COUNT)
            g_windowManager->fizzleForwardX(8, 8, 592, 544, 220);
        else
            g_windowManager->releaseFizzleSource();
    }

    puzzle.doModal(false);
    clearMemSample(sample2);

    if (!g_inViewWorld) {
        redrawAdvScreen(1, 0);
        g_soundManager->switchAmbientMusic(g_terrainMusicIds[m_lastTerrain]);
        setEnvironmentOrigin(getMapCenter(), 1);
    }
}

// Original: advManager::PuzzleDraw; advmgr.cpp:11287
// Inlined in ViewPuzzle, with desktop viewport offsets.
DC_ADDRESS(0x01e360, 0xe8)
MAC_ADDRESS(0x01b6b8, 0xe0)
void advManager::puzzleDraw(int startX, int startY, int z, int ultX, int ultY)
{
    g_drawingPuzzle = 1;
    completeDraw(startX, startY, z, false, false);
    g_drawingPuzzle = 0;
    m_arrowTileset->DrawTile(
        0, 0, 0, 32, 32, g_windowManager->m_screenBitmap,
        (ultX - startX) * 32 + (32 - m_arrowTileset->GetWidth()) / 2,
        (ultY - startY) * 32 + (32 - m_arrowTileset->GetHeight()) / 2,
        false, false);
}

VA(0x0041ab00, 0xF8)
DC_ADDRESS(0x01e448, 0x150)
MAC_ADDRESS(0x01b798, 0x12c)
void advManager::doAdventureOptions()
{
    trimLoopingSounds(4);
    g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    unsigned char saveMobile = m_curHeroMobile;
    demobilizeCurrHero(false, true);

    {
        TAdventureOptionsWindow adventureOptionsWindow;
        adventureOptionsWindow.doModal(false);
    }

    switch (g_windowManager->m_dialogReturn) {
    case TAdventureOptionsWindow::VIEW_WORLD_ID:
        viewWorld(0, eMasteryNone);
        break;
    case TAdventureOptionsWindow::VIEW_PUZZLE_ID:
        viewPuzzle();
        break;
    case TAdventureOptionsWindow::REPLAY_ID:
        g_game->playRecordedEvents();
        break;
    case TAdventureOptionsWindow::VIEW_SCENARIO_ID:
        g_game->showScenInfo();
        break;
    case TAdventureOptionsWindow::DIG_ID:
        processSearch(-1, -1, -1);
        break;
    }

    if (saveMobile)
        mobilizeCurrHero(0, false, true);
}

// Original public ?DoSystemOptions@advManager@@QAA_NXZ proves bool.
VA(0x0041ac00, 0x1AC)
DC_ADDRESS(0x01e5e8, 0x284)
MAC_ADDRESS(0x01b8c4, 0x1f0)
bool advManager::doSystemOptions()
{
    int result = -1;
    trimLoopingSounds(4);
    g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    unsigned char saveMobile = m_curHeroMobile;
    int walkSpeed = g_config.m_walkSpeed[1];
    demobilizeCurrHero(false, true);

    {
        TSystemOptionsWindow systemOptionsWindow;
        systemOptionsWindow.doModal();
    }

    switch (g_windowManager->m_dialogReturn) {
    case SYSOPT_QUIT:
        result = g_windowManager->m_dialogReturn;
        normalDialog(g_generalText->GetText(GENERAL_TEXT_RESTART_GAME_PROMPT),
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (g_windowManager->m_dialogReturn != DIALOG_RETURN_ACCEPT)
            result = -1;
        break;
    case SYSOPT_COMMAND_102:
    case SYSOPT_COMMAND_105:
    case SYSOPT_COMMAND_108:
        result = g_windowManager->m_dialogReturn;
        break;
    case SYSOPT_SAVE_GAME:
        saveGame(false);
        break;
    }

    if (saveMobile)
        mobilizeCurrHero(0, false, true);

    if (g_config.m_walkSpeed[1] != walkSpeed) {
        int i;
        for (i = 0; i < kNumTerrainTypes; i++)
            cursorSamples[i]->dispose();
        getCursorSampleSet(g_config.m_walkSpeed[1]);
    }

    // Retail repeats the remobilization; the first call normally leaves the
    // hero mobile, which makes this one return at once.
    if (saveMobile)
        mobilizeCurrHero(0, false, true);

    if (result != -1) {
        g_gameCommand = result;
        return true;
    }
    return false;
}

VA(0x0041adb0, 0x25F)
DC_ADDRESS(0x01e86c, 0x30c)
MAC_ADDRESS(0x01bab4, 0x244)
int advManager::moreTreesNear(type_point point)
{
    RECT rect;
    const int radius = 3;
    int trees = 0;
    int mountains = 0;
    int dead = 0;
    type_point pt;

    // dc 0x1e86c rows 11452-11455 name the callees outright: `max` and
    // `min`, the includes.h by-value int wrappers, not the const-ref
    // cppMin/cppMax selectors.
    rect.top = max(point.m_y - radius, 0);
    rect.bottom = min(point.m_y + radius + 1, g_mapHeight);
    rect.left = max(point.m_x - radius, 0);
    rect.right = min(point.m_x + radius + 1, g_mapWidth);

    pt.m_z = point.m_z;
    for (pt.m_y = rect.top; pt.m_y < rect.bottom; pt.m_y++) {
        for (pt.m_x = rect.left; pt.m_x < rect.right; pt.m_x++) {
            NewmapCell* cell = getCell(pt);
            switch (cell->m_type) {
            case TERRAIN_BRUSH:
            case TERRAIN_BUSH:
            case TERRAIN_OAK_TREE:
            case TERRAIN_PINE_TREE:
            case TERRAIN_TREE:
            case TERRAIN_WILLOW_TREE:
            case TERRAIN_YUCCA_TREE:
                trees++;
                break;
            case TERRAIN_HILL:
            case TERRAIN_MOUND:
            case TERRAIN_MOUNTAIN:
            case TERRAIN_OUTCROPPING:
            case TERRAIN_VOLCANIC_VENT:
            case TERRAIN_VOLCANO:
                mountains++;
                break;
            case TERRAIN_DEAD_VEGETATION:
                dead++;
                break;
            }
        }
    }

    if (dead > trees && dead > mountains)
        return 0;
    if (mountains > trees && mountains > dead)
        return 1;
    return 2;
}

// Original: advManager::GetRouteArray; advmgr.cpp:11501
DC_ADDRESS(0x01eb78, 0x40)
MAC_ADDRESS(0x01bcf8, 0x34)
unsigned short advManager::getRouteArray(int x, int y, int z)
{
    return m_routeArray[(z * g_mapHeight + y) * g_mapWidth + x];
}

VA(0x0041b010, 0x27)
DC_ADDRESS(0x01ebb8, 0x3c)
MAC_ADDRESS(0x01bd2c, 0x34)
unsigned short* advManager::getRouteArrayPtr(int x, int y, int z)
{
    return &m_routeArray[(z * g_mapHeight + y) * g_mapWidth + x];
}

VA(0x0041b040, 0x9A)
DC_ADDRESS(0x01ebf4, 0x8c)
MAC_ADDRESS(0x01bd60, 0xa0)
CAdvPopup::CAdvPopup(int winX, int winY, int winWidth, int winHeight,
                     unsigned winType)
    : CHeroWindowEx(winX, winY, winWidth, winHeight, winType)
{
    m_exitId = MESSAGE_WIDGET;
    m_exitCodeX = widget::WIDGET_END_DIALOG;
    m_exitCommand = DIALOG_RETURN_CANCEL;
    m_savedPlayerState = 0;

    if (g_remoteOn) {
        CNetMsgHandler* netMsgHandler = g_dPlay->getNetMsgHandler();
        if (netMsgHandler) {
            if (netMsgHandler->isInPopup())
                m_savedPlayerState = 1;
            netMsgHandler->setInPopup(1);
        }
    }
}

VA_COMPGEN(0x0041b0e0, 0x21, SCALAR_DELETING_DTOR, CAdvPopup)

VA_COMPGEN(0x0041b110, 0x5, IMPLICIT_DTOR, CHeroWindowEx)

// CodeView marks this procedure compiler-generated (compgenx): only the
// CHeroWindowEx base teardown runs there.
VA(0x0041b120, 0x67)
DC_ADDRESS(0x0034c8, 0x18)
MAC_ADDRESS(0x01be60, 0x9c)
CAdvPopup::~CAdvPopup()
{
    if (g_remoteOn) {
        CNetMsgHandler* netMsgHandler = g_dPlay->getNetMsgHandler();
        if (netMsgHandler)
            netMsgHandler->setInPopup(m_savedPlayerState);
    }
}

// E:\gamedcs\advmgr.cpp:11528
// Publish the saved result, rewrite the message from this object's three
// command fields, and forward it to the executive.
VA(0x0041b190, 0x2D)
DC_ADDRESS(0x01ec80, 0x32)
MAC_ADDRESS(0x01befc, 0x30)  // CAdvPopup vtable 0x63a6a8 slot 14
int CAdvPopup::exitDialog(message& msg)
{
    g_windowManager->m_dialogReturn = m_exitCommand;
    msg.m_id = m_exitId;
    msg.m_codeX = m_exitCodeX;
    msg.m_codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

// E:\gamedcs\advmgr.cpp:11539
// Dreamcast proves the local inventory and statement order; Complete gates
// the network pump on g_remoteOn: base handler, expired-turn exit,
// CheckHandleNet, abort-message exit.
VA(0x0041b1c0, 0x87)
DC_ADDRESS(0x01ecb4, 0xf4)
MAC_ADDRESS(0x01bf2c, 0x108)  // CAdvPopup vtable 0x63a6a8 slot 9
int CAdvPopup::windowHandler(message& msg)
{
    int ret = CHeroWindowEx::windowHandler(msg);
    if (ret)
        return ret;

    if (g_turnDuration.isExpired())
        return exitDialog(msg);

    if (g_remoteOn) {
        bool msgReceived = false;
        CNetMsgHandler* netMsgHandler = g_dPlay->getNetMsgHandler();
        if (netMsgHandler)
            netMsgHandler->checkHandleNet(1, &msgReceived);
        if (msgReceived) {
            if (netMsgHandler->getAbortPopupMsg()) {
                return exitDialog(msg);
            }
        }
    }
    return 0;
}

VA_COMPGEN(0x0041b410, 0xCB, BITSET_XRAN, bitset48)

// COMDAT pairing: append on the char instantiation.
VA_COMPGEN(0x0041b250, 0xE6, BASIC_STRING_APPEND_STR, char)

// COMDAT pairing: append on the char instantiation.
VA_COMPGEN(0x0041b340, 0xC2, BASIC_STRING_APPEND_PTR, char)

// <string>'s pointer/count assignment is shared with SendChat, the hero
// assignment and getArmyHelpText. basic_string<char>::_Tidy is game-emitted,
// not LIBCPMT's: game objects precede the libraries on the link line, so
// their copy is the one every LIBCPMT caller reaches.
VA_COMPGEN(0x004040F0, 0x4B, BASIC_STRING_TIDY, char)

VA_COMPGEN(0x00404150, 0xA1, BASIC_STRING_ASSIGN_PTR_SIZE, char)

// COMDAT pairing: _Grow on the char instantiation.
VA_COMPGEN(0x00404a90, 0x122, BASIC_STRING_GROW, char)

VA_COMPGEN(0x0041bc00, 0xD, LOGIC_ERROR_WHAT, char)
