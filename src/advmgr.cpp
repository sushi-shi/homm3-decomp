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
#include "global.h"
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
DATA(0x0065f5f0) const char* g_flagIconNames[kNumPlayers] = { "af00.def", "af01.def", "af02.def", "af03.def", "af04.def", "af05.def", "af06.def", "af07.def" };
DATA(0x0065f610) const char* g_boatFlagIconNames[3][kNumPlayers] = {
    { "abf01l.def", "abf01g.def", "abf01r.def", "abf01d.def", "abf01b.def", "abf01p.def", "abf01w.def", "abf01k.def" },
    { "abf02l.def", "abf02g.def", "abf02r.def", "abf02d.def", "abf02b.def", "abf02p.def", "abf02w.def", "abf02k.def" },
    { "abf03l.def", "abf03g.def", "abf03r.def", "abf03d.def", "abf03b.def", "abf03p.def", "abf03w.def", "abf03k.def" }
};
DATA(0x0065f670) const char* g_boatIconNames[3] = { "ab01_.def", "ab02_.def", "ab03_.def" };
DATA(0x0065f67c) const char* g_boatFrothIconNames[3] = { "abm01_.def", "abm02_.def", "abm03_.def" };
// Dreamcast's advmgr.obj defines, right behind boatFrothFilenames and in this
// order, gbLastCheaterState, gbLastDebugState, iSandAnim, an unnamed -1,
// iCurHourGlassPhase and an unnamed 1 (dc 0x1b9430..0x1b9444), then the cloud
// table. Retail agrees on both sides: the four named ints close this object's
// .bss in that order (0x691678..0x691687, the explicit-zero tail in definition
// order), and the two unnamed values are .data 0x65f688 and 0x65f68c, between
// the froth names and the FPS frame counter. No code in retail or Dreamcast
// reads either unnamed value, and Dreamcast gives them no public name.
// Original DC name: gbLastCheaterState; StartLocalPlayerTurn shows the
// cheat-detected notice once.
DATA(0x00691678) int g_lastCheaterState = 0;
// Original DC name: gbLastDebugState; StartLocalPlayerTurn shows the
// debug-level notice once.
DATA(0x0069167c) int g_lastDebugState = 0;
// Original DC name: iSandAnim; GetTurnAIVars resets it beside iCurHourGlassPhase.
DATA(0x00691680) int g_sandAnim = 0;
DATA(0x0065f688) static int g_unnamed65f688 = -1;
// Dreamcast public `iCurHourGlassPhase`: the hourglass animation phase;
// game::NextPlayer and philAI write it.
DATA(0x00691684) int g_curHourGlassPhase = 0;
DATA(0x0065f68c) static int g_unnamed65f68c = 1;
DATA(0x0065f690) int g_completeDrawFpsFrame = -1;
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
// Original DC name: gbInViewWorld; ViewWorld owns its set/reset lifetime.
// An "adventure repaint suppressed" latch: DemobilizeCurrHero's draw gate,
// ViewPuzzle's closing redraw and updateRadar (its in-popup early return
// and its radar-icon frame select) read it.
DATA(0x006aac3c) int g_inViewWorld;
// Mac stores this file-local scalar in its TOC; every Windows reference is
// in ScreenScroll or CheckScreenScroll.
DATA(0x00691674) static unsigned long g_lastMapScrollTime;
DATA(0x00691240) unsigned long g_completeDrawFpsLastTime;
// Original DC name: gbGoSoloTest; the GoSolo combat-display gate.
// Original DC public ?gbGoSoloTest@@3_NA proves this replay flag bool.
DATA(0x00691208) bool g_goSoloTest;
DATA(0x0069ccd4) int g_aiHeroMoveActive;
// Original DC name: hWalkSample; StopCursor stops and clears this playback handle.
DATA(0x006968e0) ds_memsample* g_walkSample;
// Original DC name: newWalkSample; StopCursor clears the queued sample resource.
DATA(0x006968e4) sample* newWalkSample;
// Original DC name: gbGoSolo; StartLocalPlayerTurn and StartMP3 corroborate the retail uses.
// Original DC public ?gbGoSolo@@3_NA; Complete writers retain its 0/1 domain.
DATA(0x00691209) bool g_goSolo;
// Original DC name: giSoloPos; StartLocalPlayerTurn restores this player after GoSolo.
DATA(0x0069120c) int g_soloPos;
DATA(0x0069ccbc) unsigned char g_mapVisibilityBit;
DATA(0x00696a04) unsigned char g_completeDrawMessageBypass;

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
unsigned char InitializeCreatureGeneratorNames()
{
    g_creatureGenerator1Text = ResourceManager::GetText(
        DATA_COMPGEN(0x00660278, creatureGenerator1TextName, "crgen1.txt"));
    if (g_creatureGenerator1Text == NULL)
        return 0;
    int x;
    for (x = 0; x < 80; x++)
        g_creatureGenerator1RolloverNames[x] =
            g_creatureGenerator1Text->GetText(x);

    g_creatureGenerator4Text = ResourceManager::GetText(
        DATA_COMPGEN(0x0066026c, creatureGenerator4TextName, "crgen4.txt"));
    if (g_creatureGenerator4Text == NULL)
        return 0;
    for (x = 0; x < 2; x++)
        g_creatureGenerator4RolloverNames[x] =
            g_creatureGenerator4Text->GetText(x);
    return 1;
}

VA(0x00405d80, 0x30)
DC_ADDRESS(0x0057cc, 0x62)
MAC_ADDRESS(0x005ef4, 0xa0)
unsigned char InitializeExtraInfoText()
{
    g_extraInfoText = ResourceManager::GetText(
        DATA_COMPGEN(0x00660284, extraInfoTextName, "xtrainfo.txt"));
    if (g_extraInfoText == NULL)
        return 0;
    for (int x = 0; x < 28; x++)
        g_globalInfoFlagNames[x] = g_extraInfoText->GetText(x);
    return 1;
}

// Defined here: retail's static constructor 0x405db0 sits between
// InitializeExtraInfoText (0x405d80) and ExtraInfoUnion::get_black_box (0x405de0).
DATA(0x00691250) SLimitData g_advMapViewLimits(8, 8, 615, 551);

VA(0x00405de0, 0xD)
DC_ADDRESS(0x005864, 0x22)
MAC_ADDRESS(0x005f94, 0x2c)
BlackBoxData* ExtraInfoUnion::get_black_box() const
{
    return gpAdvManager->get_black_box(this);
}

VA(0x00405df0, 0x20)
DC_ADDRESS(0x005888, 0x34)
MAC_ADDRESS(0x005fc0, 0x24)
type_creature_bank& ExtraInfoUnion::get_creature_bank() const
{
    return gpGame->creature_banks[m_creatureBankInfo.index];
}

VA(0x00405e10, 0x1C)
DC_ADDRESS(0x0058bc, 0x34)
MAC_ADDRESS(0x005fe4, 0x20)
type_university* ExtraInfoUnion::get_university() const
{
    return &gpGame->university_pool[m_universityInfo.index];
}

VA(0x00405e30, 0x64B)
DC_ADDRESS(0x0058f0, 0x6d8)
MAC_ADDRESS(0x006004, 0x498)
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
        CGameTransmitInitMsg* msg =
            static_cast<CGameTransmitInitMsg*>(pNetMsg);
        if (gpGame->ReceiveSaveGame(msg->m_fileSize, msg->m_fullGameCRC,
                                    msg->m_from, 1, msg->m_isDiff)) {
            if (msg->m_thisPlayerDead)
                HandleRemoteDeadPlayerExit(msg->m_from, 1);
            gpAdvManager->LoadRemote(msg->m_makeOrig);
        }
        break;
    }
    case RS_CHAT_MSG: {
        CChatMsg* msg = static_cast<CChatMsg*>(pNetMsg);
        ReceiveChat(msg->m_sMsg, msg->m_from);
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
        CTurnUpdateMsg* msg = static_cast<CTurnUpdateMsg*>(pNetMsg);
        int pos = msg->m_gamePos;
        g_netLocalGamePos = pos;
        g_currentPlayer = &gpGame->player[pos];
        g_curPlayerBit = 1 << pos;
        if (!m_inPopup) {
            gpAdvManager->CurrentBottomView = advManager::BVTYPE_NONE;
            gpAdvManager->UpdBottomView(true, true, true);
        }
        if (g_currentPlayer->IsHuman()) {
            chatMan.SystemMsg(
                (*g_generalText)[GENERAL_TEXT_PLAYER_TURN_ITS_FORMAT],
                g_currentPlayer->cName);
            g_playerTurn = g_netLocalGamePos;
        }
        break;
    }
    case RS_PLAYER_DROPPED: {
        CPlayerDroppedMsg* msg = static_cast<CPlayerDroppedMsg*>(pNetMsg);
        if (m_inPopup
            && gpGame->GetGamePosFromDPID(msg->m_dpidFrom) == g_playerTurn) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        HandlePlayerDrop(msg->m_gamePos);
        break;
    }
    case RS_PLAYER_DROP_UPDATE: {
        if (m_inPopup) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        CPlayerDropUpdateMsg* msg =
            static_cast<CPlayerDropUpdateMsg*>(pNetMsg);
        OnPlayerDropUpdateMsg(msg->m_dpidDropped);
        break;
    }
    case RS_PLAYER_DEAD: {
        CPlayerDeadMsg* msg = static_cast<CPlayerDeadMsg*>(pNetMsg);
        HandlePlayerDead(msg->m_deadGuy, 1);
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
        CSetVisibilityMsg* msg = static_cast<CSetVisibilityMsg*>(pNetMsg);
        gpGame->SetVisibility(msg->m_point.x, msg->m_point.y,
                              msg->m_point.z, msg->m_playerPos,
                              msg->m_range, 0);
        gpAdvManager->UpdateRadar(true, true, false, false, false);
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
        break;
    }
    case RS_RESET_VISIBILITY: {
        // Original bug: the reset message is answered with SetVisibility
        // (Dreamcast and Mac agree), so a remote Cover of Darkness uncovers
        // its area for the visitor's team where the sender's own
        // ResetVisibility hid it from every other team.
        CResetVisibilityMsg* msg = static_cast<CResetVisibilityMsg*>(pNetMsg);
        gpGame->SetVisibility(msg->m_point.x, msg->m_point.y,
                              msg->m_point.z, msg->m_playerPos,
                              msg->m_range, 0);
        gpAdvManager->UpdateRadar(true, true, false, false, false);
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen(0, 0);
        break;
    }
    case RS_COMBAT_TYPE: {
        CCombatTypeMsg* msg = static_cast<CCombatTypeMsg*>(pNetMsg);
        gpGame->player[msg->m_from].quickCombat = msg->m_quick;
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
            (*g_generalText)[GENERAL_TEXT_ACTIVE_PLAYER_FORMAT],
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

VA_COMPGEN(0x00406480, 0x59F, IMPLICIT_COPY_ASSIGN, hero)

// E:\gamedcs\advmgr.cpp:651
// Original: CAdvMgrNetMsgHandler::HandleGiftRequestMsg; advmgr.cpp:651
// CGiftRequestMsg/greedyGuy/resource and the RS_GIFT_REQUEST call prove this
// identity.
VA(0x00406a20, 0x1C7)
DC_ADDRESS(0x005fc8, 0x204)
MAC_ADDRESS(0x00649c, 0x1ac)  // anchor-callee + message payload
void CAdvMgrNetMsgHandler::HandleGiftRequestMsg(CNetMsg* pNetMsg)
{
    // Before normalization: pMsg.
    CGiftRequestMsg* gift = static_cast<CGiftRequestMsg*>(pNetMsg);
    // Before normalization: msg.
    std::string text;
    if (gpGame->player[gift->m_greedyGuy].IsHuman()) {
        text = format_string(
            (*g_generalText)[GENERAL_TEXT_AI_SINGLE_RESOURCE_REQUEST_FORMAT],
            gpGame->player[gift->m_greedyGuy].cName,
            gResourceNames[gift->m_resource]);
    } else {
        text = format_string(
            (*g_generalText)[GENERAL_TEXT_AI_SINGLE_RESOURCE_REQUEST_FORMAT],
            gColors[gift->m_greedyGuy],
            gResourceNames[gift->m_resource]);
    }

    // Before normalization: list.
    std::vector<type_dialog_resource> resources;
    type_dialog_resource resource;
    resource.resource = gift->m_resource;
    resource.qualifier = 0;
    resources.push_back(resource);
    extended_dialog(text.c_str(), resources, -1, -1, 15000);
    resources.clear();
}

// E:\gamedcs\advmgr.cpp:677
// Original: CAdvMgrNetMsgHandler::HandleGiftMsg; advmgr.cpp:677
// DC700/705 call GetLocalPlayer/UpdateResourceDisplay after crediting the
// gift. CTownNetMsgHandler overrides this slot and calls the base body.
VA(0x00406bf0, 0x1FA)
DC_ADDRESS(0x0061cc, 0x25c)
MAC_ADDRESS(0x0066ac, 0x1e4)  // anchor-vtable + town forward
void CAdvMgrNetMsgHandler::HandleGiftMsg(CNetMsg* pNetMsg)
{
    // Before normalization: pMsg.
    CGiftMsg* gift = static_cast<CGiftMsg*>(pNetMsg);
    // Before normalization: msg.
    std::string text;
    if (gpGame->player[gift->m_niceGuy].IsHuman()) {
        text = format_string(
            (*g_generalText)[GENERAL_TEXT_AI_GIFT_RECEIVED_FORMAT],
            gpGame->player[gift->m_niceGuy].cName);
    } else {
        text = format_string(
            (*g_generalText)[GENERAL_TEXT_AI_GIFT_RECEIVED_FORMAT],
            gColors[gift->m_niceGuy]);
    }

    // Before normalization: list.
    std::vector<type_dialog_resource> resources;
    type_dialog_resource resource;
    resource.resource = gift->m_resource;
    resource.qualifier = gift->m_qty;
    resources.push_back(resource);
    extended_dialog(text.c_str(), resources, -1, -1, 15000);
    resources.clear();

    // Before normalization: player.
    playerData* localPlayer = gpGame->GetLocalPlayer();
    if (localPlayer) {
        localPlayer->resources[gift->m_resource] += gift->m_qty;
        gpAdvManager->advWindow->UpdateResourceDisplay(!IsInPopup(), true);
    }
}

// E:\gamedcs\advmgr.cpp:713
// Original: CAdvMgrNetMsgHandler::HandleTradeRequestMsg; advmgr.cpp:713
// DC716/717 assign the two heroes and DC719 calls HeroSwap on their table
// entries, without GetHero's -1 guard. Inlined in handleNetMsg's
// RS_TRADE_REQUEST arm.
DC_ADDRESS(0x006428, 0x2cc)
MAC_ADDRESS(0x006890, 0x794)
void CAdvMgrNetMsgHandler::HandleTradeRequestMsg(CNetMsg* pNetMsg)
{
    CTradeRequestMsg* pMsg = static_cast<CTradeRequestMsg*>(pNetMsg);
    gpGame->heroPool[pMsg->m_left.id] = pMsg->m_left;
    gpGame->heroPool[pMsg->m_right.id] = pMsg->m_right;
    gpAdvManager->HeroSwap(&gpGame->heroPool[pMsg->m_left.id],
                           &gpGame->heroPool[pMsg->m_right.id]);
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
    map_origin = type_point(0, 0, 0);
    radarIcons = NULL;
    scrollX = 0;
    scrollY = 0;
    animFrame = 0;
    animCtr = 0;
    flagFrame = 0;
    advCommand = -1;
    cursorVisible = 0;
    DebugShowFPS = 0;
    DebugViewAll = 0;
    bHeroMoving = 0;

    for (int i = 0; i < kNumTerrainTypes; i++) {
        groundTileset[i] = NULL;
        cursorSamples[i] = NULL;
    }
    int river;
    MEMSET(&riverTileset[1], 0, 4 * sizeof(riverTileset[0]), river);
    int road;
    MEMSET(&roadTileset[1], 0, 3 * sizeof(roadTileset[0]), road);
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
    MEMSET(flagIcons, 0, sizeof(flagIcons), flag);
    for (int boatType = 0; boatType < 3; boatType++) {
        int owner;
        MEMSET(boatFlagIcons[boatType], 0,
               sizeof(boatFlagIcons[boatType]), owner);
    }
    int looped;
    MEMSET(loopedSample, 0, sizeof(loopedSample), looped);
    radarIcons = NULL;
    advWindow = NULL;
    pRouteArray = NULL;
    bCurHeroMobile = 0;
    iShowMode = 0;
    bShowIt = 1;
    monAttackObjIndex = -1;
    monAttackSpriteIndex = -1;
    map = gpGame->GetWorldMapData();
    cursorFrameCount = 0;
    cursorTurning = 0;
    pNetMsgHandler = NULL;
}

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
    animCtrPaused = 0;

    if (advWindow == NULL) {
        advWindow = new TAdventureMapWindow();
        if (advWindow == NULL)
            MemError();
    }
    gpWindowManager->AddWindow(advWindow, 0, true);
    if (gpGame->GetNumMapLevels() < 2)
        advWindow->WidgetSetStatus(TAdventureMapWindow::ELEVATION_TOGGLE_ID,
                                     widget::WIDGET_DIMMED);

    // DC names the shared counters i/j. The cache itself is retail-only;
    // Mac counts it in its own register with unsigned compares (cmplwi on
    // both the 0x13 tick test and the 0x26 bound), so it has its own
    // unsigned counter (byte-neutral here).
    CachedGraphics.reserve(38);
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
            IncProgressBar(true);
    }
    IncProgressBar(true);

    monAttackSprites =
        ResourceManager::GetSprite(DATA_COMPGEN(0x00660318, monAttackSpriteName,
                               "avwattak.def"));
    for (i = 0; i < kNumTerrainTypes; i++)
        groundTileset[i] = ResourceManager::GetSprite(g_groundTilesetNames[i]);
    IncProgressBar(true);
    for (i = 1; i < 5; i++)
        riverTileset[i] = ResourceManager::GetSprite(g_riverTilesetNames[i]);
    IncProgressBar(true);
    for (i = 1; i < 4; i++)
        roadTileset[i] = ResourceManager::GetSprite(g_roadTilesetNames[i]);
    IncProgressBar(true);
    borderTileset =
        ResourceManager::GetSprite(DATA_COMPGEN(0x00660310, borderTilesetName, "edg.def"));
    arrowTileset =
        ResourceManager::GetSprite(DATA_COMPGEN(0x00660304, arrowTilesetName, "adag.def"));
    gemIcons[0] =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602f8, gemIconName0, "agemul.def"));
    gemIcons[1] =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602ec, gemIconName1, "agemur.def"));
    gemIcons[2] =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602e0, gemIconName2, "agemll.def"));
    gemIcons[3] =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602d4, gemIconName3, "agemlr.def"));
    starTileset =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602c8, starTilesetName, "tshrc.def"));
    cloudIcons =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602bc, cloudIconsName, "tshre.def"));
    IncProgressBar(true);
    for (i = 0; i < kNumHeroClasses; i++) {
        cursorIcons[i] = ResourceManager::GetSprite(g_cursorIconNames[i]);
        if (i == CURSOR_ICON_TICK)
            IncProgressBar(true);
    }
    IncProgressBar(true);
    for (i = 0; i < 3; i++) {
        boatIcons[i] = ResourceManager::GetSprite(g_boatIconNames[i]);
        boatFrothIcons[i] = ResourceManager::GetSprite(g_boatFrothIconNames[i]);
        for (j = 0; j < kNumPlayers; j++)
            boatFlagIcons[i][j] =
                ResourceManager::GetSprite(g_boatFlagIconNames[i][j]);
    }
    IncProgressBar(true);
    for (i = 0; i < kNumPlayers; i++)
        flagIcons[i] = ResourceManager::GetSprite(g_flagIconNames[i]);
    radarIcons =
        ResourceManager::GetSprite(DATA_COMPGEN(0x006602b0, radarIconsName, "radar.def"));

    for (i = 0; i < max_environment_sounds; i++)
        loopedSample[i] = NULL;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        soundArray[i].soundId = invalid_sound;
        soundArray[i].priority = 0x7f;
        touchedSounds = 0;
    }
    GetCursorSampleSet(gConfig.walkSpeed[1]);

    if (!g_currentPlayer->IsLocalHuman()) {
        gpGame->TurnOnAIMusic();
        SetNoDialogMenus(0);
    } else {
        SetNoDialogMenus(1);
    }
    glTimers[GLOBAL_ADVENTURE_ANIMATION_TIMER_SLOT] =
        GameTime::Get() + ADVENTURE_ANIMATION_INTERVAL;
    bShowIt = g_currentPlayer->IsLocalHuman();
    g_currentPlayer = &gpGame->player[g_netLocalGamePos];
    ShowProgressBar();
    gpWindowManager->FadeScreen(1, 4, 1);

    ForceNewHover();
    if (!g_currentPlayer->IsLocalHuman())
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
    RedrawAdvScreen(1, 0);

    if (gpGame->IsMultiplayer()) {
        gDefaultMenu = LoadMenuA(g_instance, MAKEINTRESOURCE(0x6e));
        gCombatMenu = LoadMenuA(g_instance, MAKEINTRESOURCE(0x70));
    } else if (gbCheatMenus != 0) {
        gDefaultMenu = LoadMenuA(g_instance, MAKEINTRESOURCE(0x6f));
        gCombatMenu = LoadMenuA(g_instance, MAKEINTRESOURCE(0x71));
    }
    KBChangeMenu(gDefaultMenu);

    if (iMPNetProtocol == MP_HOTSEAT) {
        gbBlackoutPlayer = 1;
        bShowIt = g_currentPlayer->IsLocalHuman();
        char sText[256];
        sprintf(sText, (*g_generalText)[GENERAL_TEXT_PLAYER_TURN_FORMAT], g_currentPlayer->GetName());
        gpWindowManager->isWaitingForFadeIn = 0;
        gpGame->WaitForPlayer(sText, g_netLocalGamePos);
        RedrawAdvScreen(1, 0);
        OverrideBottomView(BVTYPE_NEW_TURN, -1);
    }
    if (iMPNetProtocol != MP_HOTSEAT)
        gpWindowManager->FadeScreen(0, 4, 0);

    advWindow->UpdateResourceDisplay(true, true);
    status = STATUS_ACTIVE;
    priority = newPriority;
    id = 0x400;
    strcpy(cMgrName,
           DATA_COMPGEN(0x00660294, advManagerMgrName, "advManager"));
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    if (g_dPlay) {
        pNetMsgHandler = new CAdvMgrNetMsgHandler();
        g_dPlay->SetNetMsgHandler(pNetMsgHandler);
    }
    if (g_currentPlayer->heroes[0] != -1)
        SetHeroContext(g_currentPlayer->heroes[0], 0, false, true);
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
// Quirk: GetCursorSampleSet loads eleven samples (cursorSamples[10] is the
// flying sample), but this loop and DoSystemOptions' reload dispose only
// the first kNumTerrainTypes; the eleventh is never disposed.
VA(0x004077e0, 0x2D1)
DC_ADDRESS(0x0074ec, 0x450)
MAC_ADDRESS(0x007d0c, 0x3f4)  // anchor-vtable
void advManager::Close()
{
    int i;
    int j;
    ClearBottomView();
    if (g_townViewActive == 0) {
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
    for (i = 1; i < 5; i++) {
        ResourceManager::Dispose(riverTileset[i]);
        riverTileset[i] = NULL;
    }
    for (i = 1; i < 4; i++) {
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

// Original bug: the right edge is m_y + m_width, not m_x + m_width (the
// map widget's origin is (8, 8), so the test still holds).
VA(0x00407ac0, 0x44)
DC_ADDRESS(0x00793c, 0x74)
MAC_ADDRESS(0x008108, 0x78)
int advManager::InMapArea(int x, int y)
{
    const widget* map_widget = advWindow->MapWidget;
    return x >= map_widget->x && x < map_widget->y + map_widget->width
        && y >= map_widget->y && y < map_widget->y + map_widget->height;
}

// DC advmgr.cpp:1229..1237: GetCursorSampleSet.
// Inlined at both retail callers. The walkSpeed parameter is already unused
// in the DC body; its sample loop covers indices 0..10.
DC_ADDRESS(0x0079b0, 0x52)
MAC_ADDRESS(0x008180, 0x78)
void advManager::GetCursorSampleSet(int walkSpeed)
{
    for (int i = 0; i <= 10; i++) {
        sprintf(gText,
                DATA_COMPGEN(0x006602a0, cursorSampleFormat, "horse%02d.wav"),
                i);
        cursorSamples[i] = ResourceManager::GetSample(gText);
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
    return type_point(map_origin.x + lastHoverX,
                      map_origin.y + lastHoverY,
                      map_origin.z);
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
// first get_location construction's y/z bitfield inserts fold into one mask
// here (retail keeps the out-of-line xor/`and dh` form), get_target's load
// order, and the shipyard pair's scheduling. That last one is TU state: the
// former `while (1)` walk scored 99.22 with every other byte unchanged, and
// there a direct get_obscured_town (DC 1398) in place of the GetOccupiedTown
// wrapper flipped it back to 97.98.
// DC original public ?DoAdvCommand@advManager@@QAAPAVNewmapCell@@AAUtype_point@@@Z
// proves a type_point reference. Retail immediately accesses the supplied
// point address; all thirteen adventure callers forward a valid point.
VA(0x00407b80, 0xBF0)
DC_ADDRESS(0x007a8c, 0xbb8)
MAC_ADDRESS(0x008258, 0xa44)  // anchor-global
NewmapCell* advManager::DoAdvCommand(type_point& trigger_point)
{
    town* newTown;
    // Before normalization: curr.
    hero* currHero;
    // Before normalization: bSaveShowRoute.
    int savedShowRoute;
    NewmapCell* eventCell = NULL;
    message msg;
    trigger_point.x = -1;
    // DC 1262..1265 and Mac 0x82cc..0x82fc test the acting player's hero id
    // before GetCurrHero repeats its own -1 guard.
    if (g_currentPlayer->m_currHeroId == -1)
        currHero = NULL;
    else
        currHero = gpGame->GetCurrHero();

    switch (advCommand) {
    case ADV_COMMAND_MOVE_HERO:
        if (!currHero)
            break;
        currHero->targetX = last_map_hover.x;
        currHero->targetY = last_map_hover.y;
        currHero->targetZ = last_map_hover.z;
        /* FALLS THROUGH into ADV_COMMAND_WALK_ROUTE - retail's own */

    case ADV_COMMAND_WALK_ROUTE:
        if (!currHero)
            break;
        if (currHero->targetX == -1 || currHero->targetY == -1)
            break;

        {
            // DC 1286 nests get_location and GetCell in the terrain sample lookup.
            sample* sampleToPlay =
                cursorSamples[GetCell(currHero->get_location())->GroundSet];
            if (currHero->IsFlying(false))
                sampleToPlay = cursorSamples[10];
            sampleToPlay->memSample.memLooping = 0;
            g_walkSample = gpSoundManager->MemorySample(sampleToPlay);
        }

        SeedTo(currHero->get_target());

        gpSearchArray->BuildPath(
            currHero,
            (currHero->IsFlying(false) || currHero->CanWalkOnWater(false))
                ? currHero->currMobility
                : 0xea5f);

        currHero->IsSleeping = 0;
        advWindow->SetSleepImage(0);

        if (gpSearchArray->get_path_steps() > 0) {
            savedShowRoute = bShowRoute;
            MobilizeCurrHero(1, false, false);
            if (gConfig.ShowRoute || savedShowRoute) {
                ShowRoute(1, 0, 1);
            } else if (bShowRoute && advCommand != ADV_COMMAND_WALK_ROUTE) {
                HideRoute(1, 0, 1);
            }

            gpMouseManager->HidePointer();
            gpInputManager->Flush();

            // Before normalization: bBreak.
            unsigned char interrupted = 0;
            // Before normalization: bNoMove.
            int noMove;
            // Before normalization: bFoughtBattle.
            int foughtBattle;
            int i;
            for (i = gpSearchArray->get_path_steps() - 1; i >= 0; i--) {
                eventCell = MoveHero(gpSearchArray->get_step(i),
                                     i == 0, trigger_point, &noMove, false,
                                     &foughtBattle, false);
                advWindow->UpdateHeroLocator(-1, true, true);
                if (eventCell)
                    break;
                if (noMove || foughtBattle || gbHitEvent)
                    break;

                if (!currHero->IsFlying(true) && !currHero->CanWalkOnWater(true)) {
                    Process1WindowsMessage();
                    msg = gpInputManager->GetEvent();
                    while (msg.id) {
                        if (msg.id == MESSAGE_KEY_DOWN
                            || msg.id == MESSAGE_LEFT_BUTTON_DOWN
                            || msg.id == MESSAGE_RIGHT_BUTTON_DOWN
                            || msg.id == MESSAGE_WIDGET) {
                            interrupted = 1;
                            StopCursor(true);
                            break;
                        }
                        Process1WindowsMessage();
                        msg = gpInputManager->GetEvent();
                    }
                    if (interrupted)
                        break;
                }
            }
            Reseed(0, 0);
            if ((i <= 0 && currHero->mapX == currHero->targetX
                 && currHero->mapY == currHero->targetY)
                || (interrupted && !gConfig.ShowRoute) || eventCell) {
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
        newTown = currHero->get_obscured_town();  // DC 1398, Mac 0x8920 call it directly
        newTown->View(0);
        eventCell = NULL;
        break;

    case ADV_COMMAND_VIEW_TOWN:
        if (g_currentPlayer->IsLocalHuman())
            DemobilizeCurrHero(false, true);
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        {
            // Before normalization: localPlayer.
            playerData* viewingPlayer = gpGame->GetLocalPlayer();
            if (viewingPlayer && viewingPlayer->currTown != -1) {
                // Before normalization: currTown.
                town* viewedTown = gpGame->GetTown(viewingPlayer->currTown);
                // DC 1420 stores the town cell in eventCell before 1423 clears it.
                eventCell = GetCell(viewedTown->get_location());
                viewedTown->View(0);
                eventCell = NULL;
            }
        }
        break;

    case ADV_COMMAND_VIEW_HERO: {
        // Before normalization: localPlayer.
        playerData* viewingPlayer = gpGame->GetLocalPlayer();
        if (viewingPlayer && viewingPlayer->m_currHeroId != -1) {
            // Before normalization: currHero.
            hero* currentHero = gpGame->GetHero(viewingPlayer->m_currHeroId);
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            if (gbLowMemory)
                SetEnvironmentOrigin(type_point(-1, -1, 0), 1);
            TrimLoopingSounds(0);
            HeroView(viewingPlayer->m_currHeroId, 0, 0, 0);
            if (gbLowMemory)
                SetEnvironmentOrigin(get_map_center(), 1);
            if (gbRemoteOn && g_dPlay) {
                // Before normalization: pNetMsgHandler.
                CNetMsgHandler* handler = g_dPlay->GetNetMsgHandler();
                if (handler)
                    handler->SetInPopup(0);
            }
            RedrawAdvScreen(1, 0);
        }
        break;
    }

    case ADV_COMMAND_SELECT_HERO: {
        SetHeroContext(GetCell(get_mouse_map_point())->m_extraInfo, 0,
                       !g_currentPlayer->IsLocalHuman(), true);
        break;
    }

    case ADV_COMMAND_SELECT_TOWN: {
        SetTownContext(GetCell(get_mouse_map_point())->m_extraInfo,
                       !g_currentPlayer->IsLocalHuman(), true);
        break;
    }

    case ADV_COMMAND_SHIPYARD: {
        gpMouseManager->ShowPointer(false);
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        DoEventShipyard(GetCell(get_mouse_map_point()), get_mouse_map_point(),
                        g_currentPlayer->IsLocalHuman());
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

// DC advmgr.cpp:1568/1575/1625/1629 names ElapsedSince, get_map_center,
// IsPast and UpdateScreen in this order.
VA(0x004087b0, 0x487)
DC_ADDRESS(0x008644, 0x52a)
MAC_ADDRESS(0x008c9c, 0x4a8)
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
        // Row 202 of the general text, the turn-timer expiry notice. No
        // surviving symbol names the row.
        NormalDialogTimeOut((*g_generalText)[GENERAL_TEXT_TURN_TIME_EXPIRED],
                            NORMAL_DIALOG_DEFAULT, 15000, -1, -1,
                            -1, 0, -1, 0, -1, -1, 0);
        g_turnDuration.Clear();
        gpGame->NextPlayer();
        return 0;
    }

    if (pNetMsgHandler)
        pNetMsgHandler->CheckHandleNet(0, NULL);

    if ((!g_currentPlayer->IsHuman()
         || (g_goSolo && g_netLocalGamePos == g_soloPos))
        && (!gbRemoteOn
            || gpGame->IsLastHuman(gpGame->GetLocalPlayerGamePos())
            || (g_goSolo && g_netLocalGamePos == g_soloPos))) {
        if (g_goSolo && g_netLocalGamePos == g_soloPos) {
            g_currentPlayer->isHuman = 0;
            g_currentPlayer->isLocal = 0;
        }
        gpPhilAI->DoAI(g_netLocalGamePos);
        if (g_goSolo && g_netLocalGamePos == g_soloPos) {
            g_currentPlayer->isHuman = 1;
            g_currentPlayer->isLocal = 1;
            if (!gbRemoteOn)
                g_mapVisibilityBit = 0xff;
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
    int result;
    NewmapCell* eventCell;
    type_point triggerPoint;
    result = MESSAGE_DISPATCH_CONSUME;
    exitFlag = false;
    eventCell = NULL;

    if (msg.id != MESSAGE_NONE) {
        switch (msg.id) {
        case MESSAGE_KEY_DOWN:
            result = ProcessKeyPress(msg, exitFlag, triggerPoint,
                                     eventCell);
            break;

        case MESSAGE_MOUSE_MOVE:
            result = ProcessHover(msg.mouseX, msg.mouseY);
            break;

        case MESSAGE_WIDGET:
            switch (msg.codeX) {
            case widget::WIDGET_SELECT:
                result = ProcessSelect(msg, triggerPoint, eventCell);
                break;

            case widget::WIDGET_DESELECT:
                if (!(msg.qualifier & MESSAGE_MODIFIER_RIGHT))
                    result = ProcessDeSelect(msg, exitFlag, triggerPoint,
                                             eventCell);
                break;

            case widget::WIDGET_RIGHT_SELECT:
                if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
                    if (!advWindow->ProcessRightSelect(&msg))
                        result = ProcessSelect(msg, triggerPoint,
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
        DoEvent(eventCell, triggerPoint);

    if (gbGameOver || exitFlag) {
        msg.id = MESSAGE_EXECUTIVE;
        msg.codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return result;
}

bool SaveGame(bool bCampaignWinMode);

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
int advManager::ProcessKeyPress(const message& msg, bool& exitFlag, type_point& trigger_point, NewmapCell*& peventCell)
{
    int moveDir = -1;
    if (advWindow->chatEdit->focus)
        return 0;

    playerData* localPlayer = gpGame->GetLocalPlayer();
    bool waitingPlayer = !g_currentPlayer->IsLocalHuman();
    hero* currHero;
    if (localPlayer->m_currHeroId != -1)
        currHero = gpGame->GetHero(localPlayer->m_currHeroId);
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
            SetHeroContext(localPlayer->m_currHeroId, 0, false, true);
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
            moveDir = 0;
        }
        break;

    case KEYCODE_KP_9:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(1, 0);
        } else {
            moveDir = 1;
        }
        break;

    case KEYCODE_KP_6:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(2, 0);
        } else {
            moveDir = 2;
        }
        break;

    case KEYCODE_KP_3:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(3, 0);
        } else {
            moveDir = 3;
        }
        break;

    case KEYCODE_KP_2:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(4, 0);
        } else {
            moveDir = 4;
        }
        break;

    case KEYCODE_KP_1:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(5, 0);
        } else {
            moveDir = 5;
        }
        break;

    case KEYCODE_KP_4:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(6, 0);
        } else {
            moveDir = 6;
        }
        break;

    case KEYCODE_KP_7:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(7, 0);
        } else {
            moveDir = 7;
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
        // Rows 68/69/70 are the new-game, load-game and exit confirms;
        // their enum names describe those roles because no source symbol survives.
        NormalDialog((*g_generalText)[GENERAL_TEXT_RESTART_GAME_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        exitFlag = true;
        gGameCommand = SYSOPT_NEW_GAME;
        break;

    case KEYCODE_L:
        if (gpGame->IsMultiplayer())
            break;
        NormalDialog((*g_generalText)[GENERAL_TEXT_LOAD_GAME_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        exitFlag = true;
        gGameCommand = SYSOPT_LOAD_GAME;
        break;

    case KEYCODE_ESCAPE:
        VideoPause();
        NormalDialog((*g_generalText)[GENERAL_TEXT_QUIT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        VideoResume();
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        exitFlag = true;
        gGameCommand = SYSOPT_MAIN_MENU;
        break;

    case KEYCODE_S:
        SaveGame(false);
        break;

    case KEYCODE_I:
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        gpGame->ShowScenInfo();
        if (gpWindowManager->dialogReturn != SYSOPT_CAMPAIGN_BRIEF_RESTART)
            break;
        NormalDialog((*g_generalText)[GENERAL_TEXT_RESTART_GAME_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            break;
        gGameCommand = SYSOPT_RESTART;
        exitFlag = true;
        break;

    case KEYCODE_T: {
        int townId = localPlayer->NextTown();
        if (townId == -1)
            break;
        if (!waitingPlayer)
            HideRoute(1, 0, 1);
        SetTownContext(townId, waitingPlayer, true);
        break;
    }

    case KEYCODE_ENTER:
        if (localPlayer->currTown != -1) {
            advCommand = ADV_COMMAND_VIEW_TOWN;
            DoAdvCommand(trigger_point);
            break;
        }
        if (localPlayer->m_currHeroId == -1)
            break;
        if (bCurHeroMobile) {
            advCommand = ADV_COMMAND_VIEW_HERO;
            DoAdvCommand(trigger_point);
            break;
        }
        if (!waitingPlayer)
            HideRoute(1, 0, 1);
        SetHeroContext(localPlayer->m_currHeroId, 0, waitingPlayer, true);
        break;

    default:
        break;
    }
    if (moveDir >= 0 && !waitingPlayer
        && gpGame->GetCurrHeroId() != -1) {
        // DC1892 records a const pointer in this movement scope. Complete
        // also writes the path target, so its pointee must remain mutable.
        hero* const walker = gpGame->GetCurrHero();
        if (ValidMove(gpGame->GetCurrHero(), moveDir, 0, true)) {
            type_point walkTrigger;
            int noMove;
            int foughtBattle;

            HideRoute(1, 1, 1);

            gpMouseManager->HidePointer();
            walker->targetX = walker->mapX + normalDirTable[moveDir].m_x;
            walker->targetY = walker->mapY + normalDirTable[moveDir].m_y;
            walker->targetZ = walker->mapZ;

            peventCell = MoveHero(moveDir, true, walkTrigger, &noMove, false,
                                   &foughtBattle, false);
            advWindow->UpdateHeroLocator(-1, true, true);
            gpMouseManager->ShowPointer(true);
            gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);

            if (peventCell) {
                StopCursor(true);
                DoEvent(peventCell, walkTrigger);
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
// function always returns 1. DC line 1981 retains HideRoute(1, 0, 1) in
// the town arm, and DC advmgr.cpp:1939 proves the three reference
// parameters.
VA(0x004097e0, 0x290)
DC_ADDRESS(0x009330, 0x2e4)
MAC_ADDRESS(0x009a30, 0x23c)
int advManager::ProcessSelect(const message& msg, type_point& trigger_point, NewmapCell*& peventCell)
{
    playerData* localPlayer = gpGame->GetLocalPlayer();
    bool waitingPlayer = !g_currentPlayer->IsLocalHuman();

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
        int heroSlot = msg.codeY - TAdventureMapWindow::HERO_0_ID;
        if (heroSlot > TAdventureMapWindow::NUM_HERO_BUTTONS - 1)
            heroSlot = msg.codeY - TAdventureMapWindow::HERO_LOCATOR_0_ID;
        int heroId = localPlayer->heroes[advWindow->topHero + heroSlot];
        if (heroSlot < localPlayer->numHeroes) {
            if (heroId == localPlayer->m_currHeroId) {
                advCommand = ADV_COMMAND_VIEW_HERO;
                DoAdvCommand(trigger_point);
            } else {
                SetHeroContext(heroId, 0, waitingPlayer, true);
            }
        }
        break;
    }

    case TAdventureMapWindow::TOWN_0_ID:
    case TAdventureMapWindow::TOWN_1_ID:
    case TAdventureMapWindow::TOWN_2_ID:
    case TAdventureMapWindow::TOWN_3_ID:
    case TAdventureMapWindow::TOWN_4_ID: {
        int townSlot = msg.codeY - TAdventureMapWindow::TOWN_0_ID;
        int townId = localPlayer->towns[advWindow->topTown + townSlot];
        if (!waitingPlayer)
            HideRoute(1, 0, 1);
        if (townId == localPlayer->currTown) {
            advCommand = ADV_COMMAND_VIEW_TOWN;
            peventCell = DoAdvCommand(trigger_point);
        } else {
            SetTownContext(townId, waitingPlayer, true);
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
        NormalDialog(g_generalText->GetText(GENERAL_TEXT_STATUS_WINDOW_HELP),
                     NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
    }
    return 1;
}

// DC lines 2187/2234 retain HideRoute(1, 0, 1)/(1, 0, 0), and lines
// 2288..2294 retain OverrideBottomView; DC also names CheckDimNextHeroBut
// and get_map_center. DC advmgr.cpp:2152 proves all four reference
// parameters.
VA(0x00409a70, 0x641)
DC_ADDRESS(0x009a94, 0x6d4)
MAC_ADDRESS(0x009c6c, 0x5d4)
int advManager::ProcessDeSelect(const message& msg, bool& exitFlag, type_point& trigger_point, NewmapCell*& peventCell)
{
    playerData* localPlayer = gpGame->GetLocalPlayer();
    bool waitingPlayer = !g_currentPlayer->IsLocalHuman();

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
        hero* sleeper = gpGame->GetHero(localPlayer->m_currHeroId);
        if (sleeper) {
            sleeper->IsSleeping = !sleeper->IsSleeping;
            if (sleeper->IsSleeping) {
                if (!waitingPlayer)
                    HideRoute(1, 0, 1);
                SetHeroContext(localPlayer->NextHero(), 0, waitingPlayer, true);
                sleeper = gpGame->GetHero(localPlayer->m_currHeroId);
            }
            advWindow->SetSleepImage(sleeper->IsSleeping);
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
        if (gpWindowManager->dialogReturn == SYSOPT_CAMPAIGN_BRIEF_RESTART) {
            NormalDialog(g_generalText->GetText(GENERAL_TEXT_RESTART_GAME_PROMPT),
                         NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                gGameCommand = SYSOPT_RESTART;
                exitFlag = true;
            }
        }
        break;

    case TAdventureMapWindow::SYSTEM_OPTIONS_ID:
        exitFlag = DoSystemOptions();
        break;

    case TAdventureMapWindow::END_TURN_ID:
        if (!gpGame->is_tutorial && g_currentPlayer->HasMobileHero()
            && gConfig.MoveReminder) {
            // Row 56 is the "you still have heroes who can move" confirm;
            // its enum name describes that role.
            NormalDialog(g_generalText->GetText(GENERAL_TEXT_END_TURN_HEROES_CAN_MOVE_PROMPT),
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
        SetHeroContext(g_currentPlayer->NextHero(), 0, waitingPlayer, true);
        break;

    case TAdventureMapWindow::KINGDOM_OVERVIEW_ID: {
        if (gbLowMemory) {
            type_point invalidOrigin(-1, -1, 0);
            SetEnvironmentOrigin(invalidOrigin, 1);
        }
        TrimLoopingSounds(0);
        gpGame->Overview();

        int fadeOut = 1;
        if (giOverviewReturnAction == OVERVIEW_EXIT_TOWN) {
            DemobilizeCurrHero(false, true);
            gpMouseManager->ShowPointer(true);
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            gpGame->GetTown(giOverviewReturnActionExtra)->View(1);
            fadeOut = 0;
        } else if (gbLowMemory) {
            SetEnvironmentOrigin(get_map_center(), 1);
        }
        RedrawAdvScreen(1, 0);
        if (fadeOut)
            gpWindowManager->FadeScreen(0, 4, 0);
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
            RedrawAdvScreen(1, 0);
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

// DC lines 2373/2420 call UpdateScreen after each map repaint; lines
// 2410-2413 name the includes.h by-value max/min wrappers.
VA(0x0040a0c0, 0x50D)
DC_ADDRESS(0x00a168, 0x722)
MAC_ADDRESS(0x00a240, 0x59c)
void advManager::ProcessRadarSelect(const message* msg)
{
    if (msg->qualifier & MESSAGE_MODIFIER_RIGHT) {
        NormalDialog(g_generalText->GetText(GENERAL_TEXT_WORLD_MAP_HELP),
                     NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        return;
    }

    DemobilizeCurrHero(false, true);

    float radarScale;
    switch (MAP_HEIGHT) {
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
        (msg->mouseY - advWindow->RadarWidget->y) / radarScale);
    int mapX = static_cast<int>(
        (msg->mouseX - advWindow->RadarWidget->x) / radarScale);
    map_origin.x = mapX - HERO_VIEW_TILE_X;
    map_origin.y = mapY - HERO_VIEW_TILE_Y;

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

    message dragMsg;
    message event;
    do {
        Process1WindowsMessage();
        event = gpInputManager->GetEvent();
        dragMsg = event;
        while (event.id != MESSAGE_LEFT_BUTTON_UP) {
            if (!event.id)
                break;
            if (event.id == MESSAGE_MOUSE_MOVE)
                dragMsg = event;
            Process1WindowsMessage();
            event = gpInputManager->GetEvent();
        }

        if (dragMsg.id == MESSAGE_MOUSE_MOVE) {
            if (dragMsg.codeX < advWindow->RadarWidget->x)
                dragMsg.codeX = advWindow->RadarWidget->x;
            if (dragMsg.codeX >= advWindow->RadarWidget->x
                                    + advWindow->RadarWidget->width)
                dragMsg.codeX = advWindow->RadarWidget->x
                                + advWindow->RadarWidget->width - 1;
            if (dragMsg.codeY < advWindow->RadarWidget->y)
                dragMsg.codeY = advWindow->RadarWidget->y;
            // Quirk: the y clamp ends at m_width (the radar is square).
            if (dragMsg.codeY >= advWindow->RadarWidget->y
                                    + advWindow->RadarWidget->height)
                dragMsg.codeY = advWindow->RadarWidget->y
                                + advWindow->RadarWidget->width - 1;

            gpMouseManager->Main(dragMsg);

            int dragY = static_cast<int>(
                (dragMsg.codeY - advWindow->RadarWidget->y) / radarScale);
            int dragX = static_cast<int>(
                (dragMsg.codeX - advWindow->RadarWidget->x) / radarScale);
            dragX = max(dragX, 0);
            dragX = min(dragX, MAP_WIDTH - 1);
            dragY = max(dragY, 0);
            dragY = min(dragY, MAP_WIDTH - 1);  // MAP_WIDTH: maps are square
            map_origin.x = dragX - HERO_VIEW_TILE_X;
            map_origin.y = dragY - HERO_VIEW_TILE_Y;

            UpdateRadar(true, true, false, false, false);
            CompleteDraw(false);
            UpdateScreen(0, 0);
            dragMsg.id = 0;
        }
    } while (event.id != MESSAGE_LEFT_BUTTON_UP);
}

// E:\gamedcs\advmgr.cpp:2434
// DC proves const message&, type_point&, NewmapCell*&, the const pathCell*
// const local, and int object-dispatch locals. Line 2460 passes a named
// point snapshot to GetCell; later movement operations reread
// last_map_hover after opaque calls. DC 2534..2557 scopes the current-hero
// command and path handling as if/else; the later HERO/TOWN/SHIPYARD
// dispatch is an if-chain in source order.
VA(0x0040a5d0, 0x606)
DC_ADDRESS(0x00a88c, 0x6ae)
MAC_ADDRESS(0x00a7dc, 0x648)  // anchor-callee
void advManager::ProcessMapSelect(const message& msg, type_point& trigger_point, NewmapCell*& peventCell)
{
    int visibilityBit = 1 << gpGame->GetLocalPlayerGamePos();
    playerData* player = gpGame->GetLocalPlayer();

    type_point point = last_map_hover;
    if (!point.is_valid())
        return;

    lastHoverX = last_map_hover.x - map_origin.x;
    lastHoverY = last_map_hover.y - map_origin.y;

    unsigned char visible;
    if (GetMapExtra(point) & visibilityBit)
        visible = 1;
    else
        visible = 0;

    NewmapCell* cell = GetCell(point);

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        if (!visible) {
            QuickInfo(lastHoverX, lastHoverY, last_map_hover.z);
            return;
        }

        int objType;
        int objIndex;
        if (g_currentPlayer == player
            && lastHoverX == HERO_VIEW_TILE_X
            && lastHoverY == HERO_VIEW_TILE_Y
            && gpGame->GetCurrHeroId() != -1 && bCurHeroMobile) {
            objIndex = gpGame->GetCurrHeroId();
            objType = HERO;
        } else {
            objType = cell->type;
            objIndex = cell->m_extraInfo;
        }

        switch (objType) {
        case HERO:
            HeroQuickView(objIndex, lastHoverX * 32, lastHoverY * 32, true);
            return;
        case GARRISON:
            garrison_quick_view(objIndex, lastHoverX * 32, lastHoverY * 32);
            return;
        case TOWN:
            TownQuickView(objIndex, lastHoverX * 32, lastHoverY * 32, true);
            return;
        case MONSTER:
            MonsterQuickView(cell, lastHoverX, lastHoverY);
            return;
        default:
            QuickInfo(lastHoverX, lastHoverY, last_map_hover.z);
            return;
        }
    }

    if (!visible)
        return;

    hero* currHero = NULL;
    int heroMobile = 0;
    playerData* thisPlayer = gpGame->GetLocalPlayer();
    if (thisPlayer->m_currHeroId != -1) {
        currHero = gpGame->GetHero(thisPlayer->m_currHeroId);
        heroMobile = currHero->IsMobile();
    }
    if (currHero && currHero->mapZ == last_map_hover.z) {
        if (currHero->mapX == last_map_hover.x && currHero->mapY == last_map_hover.y) {
            advCommand = ADV_COMMAND_VIEW_HERO;
            DoAdvCommand(trigger_point);
        } else {
            const pathCell* const pathAt =
                gpSearchArray->get_cell(last_map_hover, false);
            if (g_currentPlayer->IsLocalHuman() && pathAt && pathAt->visited) {
                if (!heroMobile
                    || (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS)
                    || (gConfig.ShowRoute
                        && (currHero->targetX != last_map_hover.x
                            || currHero->targetY != last_map_hover.y))) {
                    currHero->targetX = last_map_hover.x;
                    currHero->targetY = last_map_hover.y;
                    currHero->targetZ = last_map_hover.z;
                    ShowRoute(1, 1, 1);
                    return;
                }
            }
            peventCell = DoAdvCommand(trigger_point);
        }
        return;
    }

    int myPos = gpGame->GetLocalPlayerGamePos();
    int clickedType = cell->type;
    int clickedIndex = cell->m_extraInfo;

    if (clickedType == HERO) {
        if (clickedIndex == gpGame->GetLocalPlayer()->m_currHeroId) {
            advCommand = ADV_COMMAND_VIEW_HERO;
            DoAdvCommand(trigger_point);
            return;
        }
        if (myPos != gpGame->GetHero(clickedIndex)->playerOwner)
            return;
        bool waitingPlayer = !g_currentPlayer->IsLocalHuman();
        SetHeroContext(clickedIndex, 0, waitingPlayer, true);
        return;
    }

    if (clickedType == TOWN) {
        if (clickedIndex == gpGame->GetLocalPlayer()->currTown) {
            advCommand = ADV_COMMAND_VIEW_TOWN;
            peventCell = DoAdvCommand(trigger_point);
            return;
        }
        if (clickedIndex == -1)
            return;
        town* clickedTown = gpGame->GetTown(clickedIndex);
        bool waitingPlayer = !g_currentPlayer->IsLocalHuman();
        if (gpGame->OnSameTeam(giCurWatchPlayer, clickedTown->playerOwner)
            || DebugViewAll)
            SetTownContext(clickedIndex, waitingPlayer, true);
        return;
    }

    if (clickedType == SHIPYARD)
        peventCell = DoAdvCommand(trigger_point);
}

// Original: advManager::ProcessMapSelect2; advmgr.cpp:2624
// The separate fallback selection interface is retained without a retail
// VA claim; DC line 2558 calls it after the current-hero DoAdvCommand
// assignment, an older-build call Complete does not make.
DC_ADDRESS(0x00af3c, 0x2ca)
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
    unsigned char visible = (GetMapExtra(point) & playerBit) != 0;
    NewmapCell* currCell = GetCell(point);
    int localPlayer = gpGame->GetLocalPlayerGamePos();
    int type = currCell->type;
    int tempId = currCell->m_extraInfo;
    if (type == HERO) {
        if (tempId == gpGame->GetLocalPlayer()->m_currHeroId) {
            advCommand = ADV_COMMAND_VIEW_HERO;
            DoAdvCommand(trigger_point);
        } else if (localPlayer == gpGame->GetHero(tempId)->playerOwner) {
            bool waiting = !g_currentPlayer->IsLocalHuman();
            SetHeroContext(tempId, 0, waiting, true);
        }
    }
    if (type == TOWN) {
        if (tempId == gpGame->GetLocalPlayer()->currTown) {
            advCommand = ADV_COMMAND_VIEW_TOWN;
            peventCell = DoAdvCommand(trigger_point);
        } else if (tempId != -1) {
            town* currentTown = gpGame->GetTown(tempId);
            bool waiting = !g_currentPlayer->IsLocalHuman();
            if (gpGame->OnSameTeam(giCurWatchPlayer, currentTown->playerOwner)
                || DebugViewAll)
                SetTownContext(tempId, waiting, true);
        }
    }
    if (type == SHIPYARD)
        peventCell = DoAdvCommand(trigger_point);
}

// Dreamcast records set_town_help, set_hero_help and set_pyramid_help as
// external (S_GPROC32) advmgr.obj procedures. Retail expands each at its
// call sites and /OPT:REF drops the unreferenced bodies.
DC_ADDRESS(0x00b208, 0x50)
MAC_ADDRESS(0x00ae24, 0x6c)
void set_town_help(char* buffer, const NewmapCell* cell)
{
    const town* mapTown = gpGame->GetTown(cell->m_extraInfo);
    const char* townTypeName = townManager::GetTownTypeName(cell->objectIndex);
    const char* townName = mapTown->m_name.c_str();
    sprintf(buffer, DATA_COMPGEN(
        0x0065f3d4, rolloverTownFormat, "%s, %s"),
        townName, townTypeName);
}

DC_ADDRESS(0x00b258, 0x60)
MAC_ADDRESS(0x00ae90, 0x98)
void set_hero_help(char* buffer, const NewmapCell* cell)
{
    hero* current_hero = gpGame->GetHero(cell->m_extraInfo);
    sprintf(buffer,
            g_generalText->GetText(GENERAL_TEXT_HERO_ROLLOVER_FORMAT),
            current_hero->name, current_hero->getClassName());
}

DC_ADDRESS(0x00b2b8, 0x104)
MAC_ADDRESS(0x00af28, 0xf0)
void set_pyramid_help(
    char* buffer, const NewmapCell* cell, const hero* current_hero,
    const char* separator)
{
    strcpy(buffer, gQuickViewText[PYRAMID]);
    if (cell->is_trigger && current_hero) {
        strcat(buffer, separator);
        if (cell->PlayerKnowsCell(current_hero->playerOwner))
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

DC_ADDRESS(0x00baac, 0x96)
MAC_ADDRESS(0x00b948, 0x100)
static void set_wagon_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WAGON]);
    if (cell->is_trigger) {
        strcat(buffer, separator);
        if (cell->PlayerKnowsCell(g_netLocalGamePos))
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        else
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    }
}

DC_ADDRESS(0x00bb44, 0xbc)
MAC_ADDRESS(0x00ba48, 0x100)
static void set_tomb_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WARRIOR_TOMB]);
    if (cell->is_trigger) {
        strcat(buffer, separator);
        if (cell->PlayerKnowsCell(g_netLocalGamePos))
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
static void set_water_wheel_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WATER_WHEEL]);
    if (cell->is_trigger && cell->PlayerKnowsCell(g_netLocalGamePos)) {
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
static void set_windmill_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WINDMILL]);
    if (cell->is_trigger && cell->PlayerKnowsCell(g_netLocalGamePos)) {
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
// those stores before get_trigger_cell; retain the constructor boundary
// instead of aggregate-initializing its implementation in both callers.
DC_ADDRESS(0x00beac, 0x1a)
MAC_ADDRESS(0x00bf14, 0x14)
type_cell_adjuster::type_cell_adjuster()
{
    obscuring_hero = NULL;
    obscuring_boat = NULL;
    mobile_hero = NULL;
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
    consolidatedArmy.Initialize();
    int i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (source->m_armies[i] != eCreatureNone)
            consolidatedArmy.Add(source->m_armies[i], source->numTroops[i], -1);
    }

    std::string result;
    result = g_generalText->GetText(GENERAL_TEXT_ARMY_HELP_PREFIX);
    result += " ";
    if (showFullList) {
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            if (consolidatedArmy.m_armies[i] == eCreatureNone)
                break;
            if (i > 0) {
                result += ", ";
                result += g_generalText->GetText(
                    GENERAL_TEXT_ARMY_ENTRY_SEPARATOR);
            }
            result += armyGroup::GetArmySizeName(
                consolidatedArmy.numTroops[i], 2);
            result += " ";
            result += GetArmyName(consolidatedArmy.m_armies[i], 2);
        }
    } else {
        int amount = consolidatedArmy.get_creature_total();
        const char* armyName;
        if (consolidatedArmy.m_armies[1] == eCreatureNone) {
            armyName = GetArmyName(consolidatedArmy.m_armies[0], 2);
        } else {
            armyName = g_generalText->GetText(GENERAL_TEXT_GENERIC_CREATURE_PLURAL);
        }
        result += armyGroup::GetArmySizeName(amount, 2);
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
    restore_cell();
}

// DC advmgr.cpp:3075/3077/3100 names GetCurrHeroId, GetCurrHero and GetBoat.
VA(0x0040afb0, 0x12F)
DC_ADDRESS(0x00bf1c, 0x11c)
MAC_ADDRESS(0x00bf7c, 0x158)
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
            obscuring_hero = gpGame->GetHero(trigger_cell->m_extraInfo);
            obscuring_hero->restore_cell();
        } else if (trigger_cell->type == BOAT) {
            obscuring_boat = gpGame->GetBoat(trigger_cell->m_extraInfo);
            obscuring_boat->restore_cell();
        }
    }
    return trigger_cell;
}

// DC advmgr.cpp:3111..3127 proves the ordinary helper and its three
// conditional restores; inlined in the destructor, get_trigger_cell and
// SetRolloverText.
DC_ADDRESS(0x00c038, 0x5c)
MAC_ADDRESS(0x00c0d4, 0x80)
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

VA(0x0040b0e0, 0x64)
DC_ADDRESS(0x00c094, 0xa6)
MAC_ADDRESS(0x00c154, 0x94)
void advManager::DrawRolloverText(char* text)
{
    union {
        char* m_pointer;
        int m_value;
    } extra;
    extra.m_pointer = text;
    advWindow->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  TAdventureMapWindow::ROLLOVER_ID,
                                  extra.m_value);
    advWindow->drawWindow(false, TAdventureMapWindow::ROLLOVER_ID,
                            TAdventureMapWindow::ROLLOVER_ID);

    widget* rollover = advWindow->RolloverWidget;
    gpWindowManager->UpdateScreen(advWindow->x + rollover->x,
                                  advWindow->y + rollover->y,
                                  rollover->width, rollover->height);
}

static void get_creature_bank_help_text(char* buffer, NewmapCell* cell,
    type_creature_bank_type type, long player_id, const char* separator,
    unsigned char show_full_list);
static void SetShrineHelpText(char* buffer, hero* current_hero, NewmapCell* cell,
    GlobalInfoFlags type, const char* separator_1, const char* separator_2);
static void SetTreeHelpText(char* buffer, hero* current_hero, NewmapCell* cell,
    const char* separator_1, const char* separator_2);
static void set_witch_hut_help_text(char* buffer, hero* current_hero,
    NewmapCell* cell, const char* separator_1, const char* separator_2);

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
//   gText here, and the mine arm is the separate getMineHelpText body the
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
void advManager::SetRolloverText(NewmapCell* testCell, int rx, int ry)
{
    if (advWindow->chatEdit->focus)
        return;

    int visited;
    playerData* player;
    int thisPlayer;
    hero* currHero = NULL;
    char tempText[500];
    int playerBit;
    int infolevel;

    thisPlayer = gpGame->GetLocalPlayerGamePos();
    player = gpGame->GetLocalPlayer();
    playerBit = 1 << thisPlayer;
    if (player->m_currHeroId != -1) {
        currHero = gpGame->GetHero(player->m_currHeroId);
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
        if (special != NOTHING)
            strcpy(gText, gQuickViewText[special]);
        else
            strcpy(gText, DATA_COMPGEN(
                0x00691210, rolloverEmptyText, ""));
        break;
    }
    case ARENA: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (currHero) {
                visited = (currHero->ArenaFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case BORDER_GATE:
    case BORDER_GUARD: {
        sprintf(gText, DATA_COMPGEN(
            0x00660344, rolloverBorderFormat, "%s %s"),
            g_borderColorNames[testCell->objectIndex],
            gQuickViewText[testCell->type]);
        break;
    }
    case BORDER_TENT: {
        sprintf(gText, DATA_COMPGEN(
            0x00660344, rolloverBorderFormat, "%s %s"),
            g_borderColorNames[testCell->objectIndex],
            gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            visited = (gpGame->GuardFlags[testCell->objectIndex] & playerBit);
            if (visited) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
            } else {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
            }
            strcat(gText, tempText);
        }
        break;
    }
    case BUOY: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(BuoyInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[BuoyInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_BUOY);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case CLOVER_FIELD: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(CloverFieldInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[CloverFieldInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_CLOVER_FIELD);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case CREATURE_BANK:
        get_creature_bank_help_text(gText, testCell,
            type_creature_bank_type(testCell->objectIndex), giCurWatchPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    case CREATURE_GENERATOR_1: {
        // DC3321/3342 records generator&.
        generator& mapGenerator = gpGame->generatorPool[testCell->m_extraInfo];
        int owner = mapGenerator.get_owner();
        // DC3324/3345 records int.
        int generatorType = mapGenerator.genType;
        if (owner != -1) {
            sprintf(gText, DATA_COMPGEN(
                0x0066033c, rolloverOwnedObjectFormat, "%s - %s"),
                g_creatureGenerator1RolloverNames[generatorType],
                gOwnedByColor[owner]);
        } else {
            strcpy(gText, g_creatureGenerator1RolloverNames[generatorType]);
        }
        break;
    }
    case CREATURE_GENERATOR_4: {
        // DC3321/3342 records generator&.
        generator& mapGenerator = gpGame->generatorPool[testCell->m_extraInfo];
        int owner = mapGenerator.get_owner();
        // DC3324/3345 records int.
        int generatorType = mapGenerator.genType;
        if (owner != -1) {
            sprintf(gText, DATA_COMPGEN(
                0x0066033c, rolloverOwnedObjectFormat, "%s - %s"),
                g_creatureGenerator4RolloverNames[generatorType],
                gOwnedByColor[owner]);
        } else {
            strcpy(gText, g_creatureGenerator4RolloverNames[generatorType]);
        }
        break;
    }
    case DEAD_GUY: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (currHero) {
                visited = (player->DeadGuyFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case DEFENSE_TOWER: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(DefenseTowerInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[DefenseTowerInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->DefenseTowerFlags
                    & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case DERELICT_SHIP:
        get_creature_bank_help_text(gText, testCell, const_derelict_bank,
            giCurWatchPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    case SEPULCHER:
        get_creature_bank_help_text(gText, testCell, const_sepulcher_bank,
            giCurWatchPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    case SHIPWRECK:
        get_creature_bank_help_text(gText, testCell, const_shipwreck_bank,
            giCurWatchPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    case DRAGON_CITY:
        get_creature_bank_help_text(gText, testCell, const_dragon_bank,
            giCurWatchPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    case QUEST_GUARD: {
        TQuestGuard& thisGuard =
            map->m_questGuardList[testCell->m_extraInfo];
        strcpy(gText,
               thisGuard.getRolloverText(giCurWatchPlayer).c_str());
        break;
    }
    case FAERIE_RING: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(FaerieRingInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[FaerieRingInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_FAERIE_RING);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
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
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            // DC3477 assigns infolevel from GetInfoFlag before DC3479's
            // independent PlayerKnowsCell test. VC6 may elide the unused
            // result, but the recorded query is real source work.
            infolevel = gpGame->GetInfoFlag(FountainOfFortuneInfo, thisPlayer);
            if (testCell->PlayerKnowsCell(giCurWatchPlayer)) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[FountainOfFortuneInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1)
                    + (currHero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1)
                    + (currHero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2)
                    + (currHero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case FOUNTAIN_OF_YOUTH: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(FountainOfYouthInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[FountainOfYouthInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case GARDEN_OF_REVELATION: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(GardenOfRevelationInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[GardenOfRevelationInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->GardenOfRevelationFlags
                    & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case HILL_FORT: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(HillFortInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[HillFortInfo]);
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
            infolevel = gpGame->GetInfoFlag(IdolOfFortuneInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[IdolOfFortuneInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_IDOL_MORALE)
                    + (currHero->flags & hero::HERO_FLAG_IDOL_LUCK);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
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
                visited = (player->LeanToFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case LIBRARY: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(LibraryInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[LibraryInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->LibraryFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case LIGHTHOUSE: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (gpGame->GetMine(testCell->m_extraInfo)->playerOwner != -1) {
                sprintf(tempText, DATA_COMPGEN(
                    0x00660334, rolloverOwnerSuffixFormat, " - %s"),
                    gOwnedByColor[
                        gpGame->GetMine(testCell->m_extraInfo)->playerOwner]);
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MAGIC_SCHOOL: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(MagicSchoolInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[MagicSchoolInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->MagicSchoolFlags
                    & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MAGIC_SPRING: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(MagicSpringInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[MagicSpringInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = player->MagicSpringFlags
                    & (1UL << testCell->m_skeletonInfo.m_id);
                if (visited && !testCell->MagicSpringIsFull()) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MAGIC_WELL: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(MagicWellInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[MagicWellInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_MAGIC_WELL);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MERC_CAMP: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(MercCampInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[MercCampInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->MercCampFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MERMAID: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(MermaidInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[MermaidInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_MERMAID);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MINE: {
        getMineHelpText(gText, testCell, thisPlayer, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), 0);
        break;
    }
    case MONSTER: {
        if (testCell->is_trigger) {
            // DC 3918 calls GetArmyName(type, 2); retail expands the same
            // bounds check and plural-name selection. Preserve that helper.
            const char* creatureName = GetArmyName(testCell->objectIndex, 2);
            // Mac d588..d594 reads the low twelve-bit monster quantity;
            // DC 3918 and retail retain its dword mask. Use the named view.
            sprintf(gText, DATA_COMPGEN(
                0x00660344, rolloverMonsterFormat, "%s %s"),
                armyGroup::GetArmySizeName(testCell->m_monsterInfo.qty, 1),
                creatureName);
        }
        break;
    }
    case MYSTICAL_GARDEN: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            visited = player->MysticalGardenFlags
                & (1UL << testCell->m_skeletonInfo.m_id);
            if (visited && !testCell->GardenIsFull()) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
            } else {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
            }
            strcat(gText, tempText);
        }
        break;
    }
    case OASIS: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(OasisInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[OasisInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_OASIS);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case OBELISK: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            visited = (gpGame->obeliskPool[testCell->m_extraInfo] & playerBit);
            if (visited) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
            } else {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
            }
            strcat(gText, tempText);
        }
        break;
    }
    case POWER_SCHOOL: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(PowerSchoolInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[PowerSchoolInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->PowerSchoolFlags
                    & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case PYRAMID:
        set_pyramid_help(gText, testCell, currHero, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case RALLY_FLAG: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(RallyFlagInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[RallyFlagInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_RALLY_FLAG);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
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
        const TSeerHut& thisHut = map->SeerHutList[testCell->m_extraInfo];
        strcpy(gText, thisHut.getRolloverText(thisPlayer).c_str());
        break;
    }
    case SHRINE1:
        SetShrineHelpText(gText, currHero, testCell, Shrine1Info,
                          DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case SHRINE2:
        SetShrineHelpText(gText, currHero, testCell, Shrine2Info,
                          DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case SHRINE3:
        SetShrineHelpText(gText, currHero, testCell, Shrine3Info,
                          DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case SIREN: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_SIRENS);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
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
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case TEMPLE: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(TempleInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[TempleInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_TEMPLE_SUNDAY)
                    + (currHero->flags & hero::HERO_FLAG_VISITED_TEMPLE);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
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
            infolevel = gpGame->GetInfoFlag(TrainingGroundsInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[TrainingGroundsInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->TrainingGroundFlags
                    & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case TREE_OF_KNOWLEDGE:
        SetTreeHelpText(gText, currHero, testCell, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case UNIVERSITY: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(UniversityInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[UniversityInfo]);
                strcat(gText, tempText);
            }
        }
        break;
    }
    case WAGON:
        set_wagon_help_text(gText, testCell, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case WAR_SCHOOL: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(WarSchoolInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[WarSchoolInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->WarSchoolFlags & (1UL << testCell->m_skeletonInfo.m_id));
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case WARRIOR_TOMB:
        set_tomb_help_text(gText, testCell, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case WATER_WHEEL:
        set_water_wheel_help_text(gText, testCell, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case WATERING_HOLE: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(WateringHoleInfo, thisPlayer);
            if (infolevel) {
                sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                        g_globalInfoFlagNames[WateringHoleInfo]);
                strcat(gText, tempText);
            }
            if (currHero) {
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_WATERING_HOLE);
                if (visited) {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                } else {
                    sprintf(tempText, DATA_COMPGEN(0x0066034c, rolloverVisitedFormat, " %s"),
                            g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case WINDMILL:
        set_windmill_help_text(gText, testCell, DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    case WITCH_HUT:
        set_witch_hut_help_text(gText, currHero, testCell,
                                DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "), DATA_COMPGEN(0x00660330, rolloverSpaceSeparator, " "));
        break;
    default: {
        if (testCell->type >= NOTHING && testCell->type < ADVENTURE_OBJECT_TRAIT_COUNT) {
            strcpy(gText, gQuickViewText[testCell->type]);
        } else {
            strcpy(gText, DATA_COMPGEN(
                0x00691210, rolloverEmptyText, ""));
        }
        break;
    }
    }

    // DC names the explicit restore before DrawRolloverText. Retail expands
    // it here and again at scope exit through ~type_cell_adjuster.
    adjuster.restore_cell();

    DrawRolloverText(gText);
}

// The help-text group: five bodies filed after SetRolloverText (the DC
// source puts them before it), all called from both SetRolloverText and
// QuickInfo. Only four of the DC's eleven survive as separate bodies;
// set_town_help, set_hero_help, set_pyramid_help and the four
// wagon/tomb/water_wheel/windmill builders are inlined. The fifth,
// getMineHelpText, is a Complete-only five-parameter sibling of the
// creature-bank builder (it also calls getArmyHelpText and
// armyGroup::HasCreatures).

// E:\gamedcs\advmgr.cpp:2762
// DC 2767/2773 access the unvisited/visited labels and DC 2771/2778 call
// ExtraInfoUnion::get_creature_bank.
VA(0x0040d3f0, 0x27C)
DC_ADDRESS(0x00b3bc, 0x3cc)
MAC_ADDRESS(0x00b2a8, 0x19c)  // anchor-callee
static void get_creature_bank_help_text(char* buffer, NewmapCell* cell, type_creature_bank_type type, long player_id, const char* separator, unsigned char show_full_list)
{
    strcpy(buffer, g_constCreatureBankTraits[type].m_name.c_str());
    strcat(buffer, separator);

    if (!cell->PlayerKnowsCell(player_id)) {
        strcat(buffer, g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
    } else {
        unsigned long testFlag = cell->m_extraInfo;
        if ((testFlag & 0x02000000)
            || !cell->get_creature_bank().guards.HasCreatures()) {
            strcat(buffer, g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
        } else if (show_full_list) {
            strcat(buffer,
                getArmyHelpText(&cell->get_creature_bank().guards, 1).c_str());
        } else {
            strcat(buffer, "(");
            strcat(buffer,
                getArmyHelpText(&cell->get_creature_bank().guards, 0).c_str());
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
    mine* currentMine = gpGame->GetMine(cell->m_extraInfo);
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
        strcat(buffer, DATA_COMPGEN(
            0x00660354, mineResourceOpen, "("));
        strcat(buffer, gResourceNames[mineType]);
        strcat(buffer, DATA_COMPGEN(
            0x00660350, mineResourceClose, ")"));
    }

    armyGroup* guards = &currentMine->m_guards;
    if (guards->HasCreatures()) {
        strcat(buffer, separator);
        strcat(buffer,
               getArmyHelpText(guards, showFullList).c_str());
    }
}

VA(0x0040d8d0, 0x229)
DC_ADDRESS(0x00b788, 0x1a8)
MAC_ADDRESS(0x00b5c8, 0x1c0)
static void SetShrineHelpText(char* buffer, hero* current_hero, NewmapCell* cell, GlobalInfoFlags type, const char* separator_1, const char* separator_2)
{
    gpGame->GetLocalPlayerGamePos();
    strcpy(buffer, gQuickViewText[cell->type]);
    if (!cell->is_trigger)
        return;

    unsigned char knowsShrineType =
        gpGame->GetInfoFlag(type, g_netLocalGamePos);
    if (cell->PlayerKnowsCell(g_netLocalGamePos)) {
        SpellID spell = cell->GetShrineSpell();
        strcat(buffer, separator_1);
        char temp[500];
        sprintf(temp, g_generalText->GetText(GENERAL_TEXT_SHRINE_SPELL_FORMAT),
                akSpellTraits[spell].m_name);
        strcat(buffer, temp);
        if (current_hero && current_hero->SpellIsAvailable(spell)) {
            strcat(buffer, separator_2);
            strcat(buffer,
                   g_generalText->GetText(GENERAL_TEXT_KNOWN_SHRINE_SPELL));
        }
    } else if (knowsShrineType) {
        strcat(buffer, separator_1);
        strcat(buffer, g_globalInfoFlagNames[type]);
    }
}

VA(0x0040db00, 0x1BD)
DC_ADDRESS(0x00b930, 0x17c)
MAC_ADDRESS(0x00b788, 0x1c0)
static void SetTreeHelpText(char* buffer, hero* current_hero, NewmapCell* cell, const char* separator_1, const char* separator_2)
{
    strcpy(buffer, gQuickViewText[TREE_OF_KNOWLEDGE]);
    if (!cell->is_trigger)
        return;

    unsigned char visited =
        gpGame->GetInfoFlag(TreeOfKnowledgeInfo, g_netLocalGamePos);
    int infolevel = visited;
    if (cell->PlayerKnowsCell(g_netLocalGamePos)) {
        strcat(buffer, separator_1);
        int price = cell->GetTreePrice();
        strcat(buffer, const_wise_tree_price_text[price]);
    } else if (infolevel) {
        strcat(buffer, separator_1);
        strcat(buffer, g_globalInfoFlagNames[TreeOfKnowledgeInfo]);
    }

    if (current_hero) {
        unsigned char heroVisited =
            (current_hero->TreeOfKnowledgeFlags
             & (1UL << (static_cast<unsigned char>(cell->m_extraInfo)
                        & 0x1f))) != 0;
        strcat(buffer, separator_2);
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
static void set_witch_hut_help_text(char* buffer, hero* current_hero, NewmapCell* cell, const char* separator_1, const char* separator_2)
{
    strcpy(buffer, gQuickViewText[WITCH_HUT]);
    if (!cell->is_trigger)
        return;

    if ((cell->m_extraInfo & WitchHutNoSkillMask) == WitchHutNoSkillMask)
        return;

    if (cell->PlayerKnowsCell(g_netLocalGamePos)) {
        int skill = cell->get_witch_skill();
        strcat(buffer, separator_1);
        char tempText[50];
        sprintf(tempText,
                g_generalText->GetText(GENERAL_TEXT_WITCH_SKILL_FORMAT),
                akSSkillTraits[skill].m_name);
        strcat(buffer, tempText);
        if (current_hero
            && current_hero->get_secondary_skill(TSecondarySkill(skill))) {
            strcat(buffer, separator_2);
            strcat(buffer, g_generalText->GetText(
                GENERAL_TEXT_HERO_KNOWS_WITCH_SKILL));
        }
    } else if (gpGame->GetInfoFlag(WitchHutInfo, g_netLocalGamePos)) {
        strcat(buffer, separator_1);
        strcat(buffer, g_globalInfoFlagNames[WitchHutInfo]);
    }
}

// E:\gamedcs\advmgr.cpp:4385
// DC records mouseManager::GetFrame in the scroll-zone fallback. An
// outside-range frame resets the pointer.
VA(0x0040deb0, 0x3CF)
DC_ADDRESS(0x00ed7c, 0x4c0)
MAC_ADDRESS(0x00e09c, 0x368)  // anchor-callee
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
            && (thisPlayer->m_currHeroId == -1
                || gpGame->GetHero(thisPlayer->m_currHeroId)->mapZ
                    == map_origin.z)) {
            NewmapCell* currCell = GetCell(get_mouse_map_point());

            // rx/ry, NOT mouseX/mouseY: the /32 cell coordinates, exactly as
            // ProcessHover does.
            SetRolloverText(currCell, rx, ry);
            switch (currCell->type) {
            case TOWN: {
                class town* town = gpGame->GetTown(currCell->m_extraInfo);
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
                class hero* hero = gpGame->GetHero(currCell->m_extraInfo);
                if (gpGame->IsLocalHuman(hero->playerOwner)
                    && hero->playerOwner == g_netLocalGamePos) {
                    gpMouseManager->SetPointer(
                        ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
                    advCommand = thisPlayer->m_currHeroId == -1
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

// DC advmgr.cpp:4514..4524 proves the private member get_garrison_cursor.
// ProcessHover's retail GARRISON arm expands it and its nested get_normal_cursor.
// The retained get_normal_cursor call is in ANCHOR_POINT. The current candidate
// also retains the TOWN/default join call (+0x7e3); retail expands that site.
DC_ADDRESS(0x00f23c, 0x84)
MAC_ADDRESS(0x00e404, 0xd4)
type_adventure_cursor advManager::get_garrison_cursor(NewmapCell* currCell)
{
    if (currCell->is_trigger) {
        garrison& mapGarrison = *gpGame->GetGarrison(currCell->m_extraInfo);
        if (!gpGame->OnSameTeam(mapGarrison.playerOwner, g_netLocalGamePos)
            && mapGarrison.garrisonArmy.HasCreatures())
            return ADV_SWORD_POINTER;
    }
    return get_normal_cursor(currCell);
}

VA(0x0040e280, 0xD3)
DC_ADDRESS(0x00f2c0, 0xe8)
MAC_ADDRESS(0x00e4d8, 0x110)
type_adventure_cursor advManager::get_normal_cursor(NewmapCell* currCell)
{
    if ((GetMapExtra(last_map_hover) & MAP_EXTRA_MONSTER)
        && (!currCell->is_trigger
            || !akAdvObjectTypeTraits[currCell->type].m_blocksLanding)) {
        return ADV_SWORD_POINTER;
    }

    if (cursorType == BOAT) {
        if (currCell->is_trigger && currCell->GroundSet == eTerrainWater)
            return ADV_BOAT_EVENT_POINTER;
        return ADV_BOAT_POINTER;
    }

    if (currCell->is_trigger) {
        if (currCell->GroundSet != eTerrainWater)
            return ADV_EVENT_POINTER;
        // Both DC line 4548 and Mac recheck the trigger here.
        if (currCell->type == SHIPWRECK && currCell->is_trigger)
            return ADV_EVENT_POINTER;
    }
    return ADV_WALK_POINTER;
}

// E:\gamedcs\advmgr.cpp:4556
// Visibility uses the acting-player mask (retail 0x69ccc4, DC giCurPlayerBit),
// not the separately owned viewing-player mask at 0x69ccbc.
// Native source reads the current-hero id at each use; a cached local breaks
// retail's shared DWORD tests. Keep GetHero for the level guard (DC line 4595)
// and GetCurrHero/get_location for the current-hero branch (4642/4645).
// GetCell(last_map_hover) owns the parameter copy and second validity check.
//
// The no-hero/current-hero split is if/else. Cursor exits remain at their
// source sites: VC6 merges them into retail's shared tails. The same-hover
// path returns without calling the window's ProcessHover. The off-map tail
// uses OR between both frame bounds and !MouseInScrollZone.
//
// The path block keeps turns, mouseOffset and the cursor enum ahead of its
// visited guard. Turn scaling follows advCommand=1; the unvisited branch sets
// the arrow explicitly. Preserve BOAT/ANCHOR/MONSTER/HERO/GARRISON/TOWN source
// arm order and the canonical get_normal_cursor/get_garrison_cursor calls.
// The two SHIPYARD arms own distinct ExtraInfoUnion cellExtra locals
// (DC 0xf752/0xf8c4; Mac 0xe948/0xebbc), with the signed owner read after
// get_trigger_cell/get_map_extraInfo. The path cell is const in the native locals.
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
int advManager::ProcessHover(int mouseX, int mouseY)
{
    if (!g_currentPlayer->IsLocalHuman())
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
                || !(GetMapExtra(last_map_hover) & g_curPlayerBit)) {
                gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                return 1;
            }

            NewmapCell* currCell = GetCell(last_map_hover);
            SetRolloverText(currCell, rx, ry);

            if (g_currentPlayer->m_currHeroId != -1
                && gpGame->GetHero(g_currentPlayer->m_currHeroId)->mapZ
                   != last_map_hover.z) {
                gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
                return 1;
            }

            town* currentTown;
            if (g_currentPlayer->m_currHeroId == -1) {
                if (currCell->type == TOWN) {
                    currentTown = gpGame->GetTown(
                        currCell->get_trigger_cell()->get_map_extraInfo());
                    if (gpGame->OnSameTeam(currentTown->playerOwner, g_netLocalGamePos)
                        || DebugViewAll) {
                        gpMouseManager->SetPointer(ADV_TOWN_INFO_POINTER,
                                                   mouseManager::ADVENTURE_SET);
                        advCommand = ADV_COMMAND_VIEW_TOWN;
                        return 1;
                    }
                }

                if (currCell->type == HERO
                    && gpGame->GetHero(currCell->m_extraInfo)->playerOwner == g_netLocalGamePos) {
                    gpMouseManager->SetPointer(ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
                    advCommand = ADV_COMMAND_VIEW_HERO;
                    return 1;
                }

                if (currCell->type == SHIPYARD) {
                    ExtraInfoUnion cellExtra;
                    cellExtra.m_extraInfo =
                        currCell->get_trigger_cell()->get_map_extraInfo();
                    if (gpGame->OnSameTeam(cellExtra.m_shipyardInfo.owner,
                                           g_netLocalGamePos)) {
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

                if (currCell->m_flags0011 & 0x100) {
                    if (currCell->type == TOWN) {
                        currentTown = gpGame->GetTown(
                            currCell->get_trigger_cell()->get_map_extraInfo());
                        if (gpGame->OnSameTeam(currentTown->playerOwner, g_netLocalGamePos)
                            || DebugViewAll) {
                            gpMouseManager->SetPointer(ADV_TOWN_INFO_POINTER,
                                                       mouseManager::ADVENTURE_SET);
                            advCommand = ADV_COMMAND_SELECT_TOWN;
                            return 1;
                        }
                    } else if (currCell->type == SHIPYARD) {
                        ExtraInfoUnion cellExtra;
                        cellExtra.m_extraInfo =
                            currCell->get_trigger_cell()->get_map_extraInfo();
                        if (gpGame->OnSameTeam(cellExtra.m_shipyardInfo.owner,
                                               g_netLocalGamePos)) {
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
                // DC locals path_cell/new_cursor retain const cell access and the
                // cursor enum. Apply turn offsets only when selecting the frame.
                const pathCell* path_cell = gpSearchArray->get_cell(last_map_hover, false);
                int turns;
                int mouseOffset = 0;
                type_adventure_cursor new_cursor;
                if (path_cell->visited) {
                    if (path_cell->cost <= currHero->currMobility) {
                        turns = 0;
                    } else {
                        turns = (path_cell->cost - currHero->currMobility - 1)
                                 / currHero->maxMobility + 1;
                        if (turns > 3)
                            turns = 3;
                    }

                    advCommand = ADV_COMMAND_MOVE_HERO;
                    mouseOffset = turns * 6;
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
                        hero* mapHero = gpGame->GetHero(currCell->m_extraInfo);
                        if (!gpGame->OnSameTeam(mapHero->playerOwner, g_netLocalGamePos)) {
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
                        currentTown = gpGame->GetTown(currCell->m_extraInfo);
                        if (currCell->is_trigger
                            && !gpGame->OnSameTeam(currentTown->playerOwner, g_netLocalGamePos)
                            && currentTown->HasGarrison())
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
                    mouseOffset = turns;
                gpMouseManager->SetPointer(mouseOffset + new_cursor,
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

VA(0x0040ec80, 0xA)
DC_ADDRESS(0x00fd6c, 0x16)
MAC_ADDRESS(0x00f07c, 0xc)
void advManager::Reseed(int targetX, int targetY)
{
    seedingValid = 0;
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
int advManager::ProcessSearch(int x, int y, int z)
{
    hero* currHero;
    SAMPLE2 digSample;
    int player;
    NewmapCell* currCell;

    currHero = gpGame->GetCurrHero();

    if (currHero->currMobility != currHero->maxMobility) {
        if (!g_currentPlayer->IsHuman()) {
            type_point invalidPoint(-1, -1, -1);
            g_currentPlayer->puzzle_guess = invalidPoint;
            return 1;
        }
        NormalDialog((*g_generalText)[GENERAL_TEXT_SEARCH_NEEDS_FULL_MOVE],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (currHero->get_number_in_backpack(true)
            == HERO_BACKPACK_CAPACITY) {
        if (!g_currentPlayer->IsHuman()) {
            type_point invalidPoint(-1, -1, -1);
            g_currentPlayer->puzzle_guess = invalidPoint;
            return 1;
        }
        NormalDialog((*g_generalText)[GENERAL_TEXT_SEARCH_BACKPACK_FULL],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    MobilizeCurrHero(0, false, false);

    if (x == -1) {
        x = currHero->mapX;
        y = currHero->mapY;
        z = currHero->mapZ;
    }

    currCell = GetCell(type_point(x, y, z));

    if (!g_currentPlayer->IsHuman() && !currCell->is_diggable()) {
        type_point invalidPoint(-1, -1, -1);
        g_currentPlayer->puzzle_guess = invalidPoint;
        return 1;
    }

    if (currCell->GroundSet == eTerrainWater) {
        NormalDialog((*g_generalText)[GENERAL_TEXT_SEARCH_WATER],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (!currCell->is_diggable()) {
        NormalDialog((*g_generalText)[GENERAL_TEXT_SEARCH_NOT_DIGGABLE],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (g_currentPlayer->IsHuman())
        digSample = LoadPlaySample(DATA_COMPGEN(
            0x00660378, processSearchDigSample, "DIGSOUND.82M"));

    gpGame->InsertObject(x, y, z, TERRAIN_HOLE, -1, -1);

    if (gpGame->ultimateX == x
        && gpGame->ultimateY == y
        && gpGame->ultimateZ == z
        && gpGame->ultimateValid) {
        if (currHero->get_number_in_backpack(true)
                >= HERO_BACKPACK_CAPACITY) {
            if (g_currentPlayer->IsHuman())
                NormalDialog(
                    (*g_generalText)[GENERAL_TEXT_SEARCH_BACKPACK_FULL_FOUND],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            type_artifact grail;
            grail.type = eArtifactHolyGrail;

            if (g_currentPlayer->IsHuman()) {
                iWhichPlayerFoundGrail = g_netLocalGamePos;
                // Mac uses channel 2 here; Windows retail passes 3.
                launch_sample(DATA_COMPGEN(
                                  0x00660360, processSearchGrailSample,
                                  "UltimateArtifact.wav"),
                              -1, 3);
                sprintf(gText,
                        DATA_COMPGEN(0x00660358,
                                     processSearchFoundFormat, "%s%s"),
                        (*g_generalText)[GENERAL_TEXT_SEARCH_FOUND_PREFIX],
                        akArtifactTraits[eArtifactHolyGrail].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);

                NormalDialog(type_artifact(eArtifactHolyGrail)
                                 .get_description().c_str(),
                             NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                             -1, 0, -1, 0);
                gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
            }

            currHero->GiveArtifact(grail, 1, 1);
            gpGame->ultimateValid = 0;
        }
    } else if (g_currentPlayer->IsHuman()) {
        NormalDialog((*g_generalText)[GENERAL_TEXT_SEARCH_NOTHING_FOUND],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }

    if (g_currentPlayer->IsHuman())
        WaitEndSample(digSample, -1);

    for (player = 0; player < kNumPlayers; player++) {
        if (!gpGame->playerDead[player])
            ComputeUALoc(player);
    }

    currHero->currMobility = 0;
    UpdBottomView(true, true, true);

    CheckDimHero();

    Reseed(0, 0);
    return 1;
}

// Original: USMsg, advmgr.cpp:4978. DC's adjacent initializer at 0x104f8
// calls message::message; retail CRT 0x40f240 clears this object's eight
// fields through that same constructor. No other retail references survive.
DATA(0x00691648) message g_updateScreenMessage;

VA(0x0040f270, 0x7D)
DC_ADDRESS(0x010520, 0x120)
MAC_ADDRESS(0x00f6f0, 0xb8)  // MAC_ABSTRACTION_FROM(tokens1:e97a1d8db3b7,94.0217): GameTime::Elapsed restores the signed predicate and delta Mac expands at 0xf72c/0xf758; the inline boundary grows the CW frame by 16 bytes.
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

VA(0x0040f2f0, 0xF8)
DC_ADDRESS(0x010640, 0x148)
MAC_ADDRESS(0x00f7a8, 0x1a0)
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

VA(0x0040f3f0, 0x47D)
DC_ADDRESS(0x010788, 0x514)
MAC_ADDRESS(0x00f948, 0x5e0)
void advManager::CompleteDraw(int start_x, int start_y, int z, bool bForceDraw, bool bUpdateBottomView)
{
    PollSound();

    if (!bForceDraw && !bShowIt && !gbRemoteOn)
        return;

    if (gbRemoteOn) {
        CNetMsgHandler* messageHandler =
            g_dPlay->GetNetMsgHandler();
        if (messageHandler && messageHandler->IsInPopup()
            && !g_completeDrawMessageBypass && !gbDrawingPuzzle)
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

VA(0x0040f870, 0x43)
DC_ADDRESS(0x010c9c, 0x56)
MAC_ADDRESS(0x00ff28, 0x4c)
void advManager::CompleteDraw(bool bForceDraw)
{
    CompleteDraw(map_origin.x, map_origin.y, map_origin.z,
                 bForceDraw, true);
}

VA(0x0040f8c0, 0x265)
DC_ADDRESS(0x010cf4, 0x3cc)
MAC_ADDRESS(0x00ff74, 0x31c)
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
        if (!(GetMapExtra(srcX, srcY - 1, z) & g_mapVisibilityBit))
            iLookup = 1;
        if (!(GetMapExtra(srcX + 1, srcY, z) & g_mapVisibilityBit))
            iLookup |= 2;
        if (!(GetMapExtra(srcX, srcY + 1, z) & g_mapVisibilityBit))
            iLookup |= 4;
        if (!(GetMapExtra(srcX - 1, srcY, z) & g_mapVisibilityBit))
            iLookup |= 8;
        if (!(GetMapExtra(srcX + 1, srcY - 1, z) & g_mapVisibilityBit))
            iLookup |= 0x10;
        if (!(GetMapExtra(srcX + 1, srcY + 1, z) & g_mapVisibilityBit))
            iLookup |= 0x20;
        if (!(GetMapExtra(srcX - 1, srcY + 1, z) & g_mapVisibilityBit))
            iLookup |= 0x40;
        if (!(GetMapExtra(srcX - 1, srcY - 1, z) & g_mapVisibilityBit))
            iLookup |= 0x80;
    } else {
        if (!(iLookup & 1)
            && !(GetMapExtra(srcX, srcY - 1, z) & g_mapVisibilityBit))
            iLookup |= 1;
        if (!(iLookup & 2)
            && !(GetMapExtra(srcX + 1, srcY, z) & g_mapVisibilityBit))
            iLookup |= 2;
        if (!(iLookup & 4)
            && !(GetMapExtra(srcX, srcY + 1, z) & g_mapVisibilityBit))
            iLookup |= 4;
        if (!(iLookup & 8)
            && !(GetMapExtra(srcX - 1, srcY, z) & g_mapVisibilityBit))
            iLookup |= 8;
        if (!(iLookup & 0x10)
            && !(GetMapExtra(srcX + 1, srcY - 1, z) & g_mapVisibilityBit))
            iLookup |= 0x10;
        if (!(iLookup & 0x20)
            && !(GetMapExtra(srcX + 1, srcY + 1, z) & g_mapVisibilityBit))
            iLookup |= 0x20;
        if (!(iLookup & 0x40)
            && !(GetMapExtra(srcX - 1, srcY + 1, z) & g_mapVisibilityBit))
            iLookup |= 0x40;
        if (!(iLookup & 0x80)
            && !(GetMapExtra(srcX - 1, srcY - 1, z) & g_mapVisibilityBit))
            iLookup |= 0x80;
    }

    return g_cloudType[iLookup];
}

VA(0x0040fb30, 0x167)
DC_ADDRESS(0x0110c0, 0x176)
MAC_ADDRESS(0x010290, 0x13c)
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
                    && tempCell->m_extraInfo != ~0UL) {
                    parts[partNum].IsValid = true;
                    parts[partNum].X = cx;
                    parts[partNum].Y = cy;
                    parts[partNum].id = tempCell->m_extraInfo;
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
int GetFlaggedObjectOwner(NewmapCell* thisCell)
{
    TAdventureObjectType type = thisCell->type;
    int extraInfo = thisCell->m_extraInfo;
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
// the object draw spells (width - cellX - 1). DC Game.h:973/974/979 proves
// getHero's early null-return scope. HeroCellY and HeroCellX are the
// Dreamcast local names, here and in the shadow twin: Y holds the part's
// column (part % 3) and X its row.
VA(0x0040fe30, 0x484)
DC_ADDRESS(0x011424, 0x534)
MAC_ADDRESS(0x01056c, 0x560)
void advManager::DrawHeroPart(int part, TDrawParts& heroParts, int baseX,
                              int baseY, int tilex, int tiley, int tilew,
                              int tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.id);

    int heroCellY = part % 3;
    int heroCellX = part / 3;

    if (currHero->flags & hero::HERO_FLAG_IN_BOAT) {
        boat* currBoat = gpGame->GetHeroBoat(currHero->id, true);
        NewmapCell* heroCell = GetCell(currHero->get_location());

        if (!heroCell->IsBeachBorder) {
            boatFrothIcons[currBoat->type]->DrawHero(
                currHero->GetStandSequence(),
                animCtr
                    % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
                tilex + (3 - heroCellY - 1) * 32,
                tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
                gpWindowManager->screenBitmap, baseX, baseY + 8,
                currHero->GetHflip());
        }

        boatFlagIcons[currBoat->type][currBoat->playerOwner]->DrawHero(
            currHero->GetStandSequence(),
            animCtr % boatFlagIcons[currBoat->type][currBoat->playerOwner]
                                ->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());

        boatIcons[currBoat->type]->DrawHero(
            currHero->GetStandSequence(),
            animCtr
                % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());
    } else if (currHero->playerOwner >= 0 && currHero->playerOwner < kNumPlayers) {
        flagIcons[currHero->playerOwner]->DrawHero(
            currHero->GetStandSequence(),
            animCtr % flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());

        cursorIcons[currHero->hero_class]->DrawHero(
            currHero->GetStandSequence(),
            animCtr
                % cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());
    }
}

VA(0x004102c0, 0x494)
DC_ADDRESS(0x011958, 0x54c)
MAC_ADDRESS(0x010acc, 0x57c)
void advManager::DrawHeroPartShadow(int part, TDrawParts& heroParts,
                                    int baseX, int baseY, int tilex,
                                    int tiley, int tilew, int tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.id);

    int heroCellY = part % 3;
    int heroCellX = part / 3;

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
                tilex + (3 - heroCellY - 1) * 32,
                tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
                gpWindowManager->screenBitmap, baseX, baseY + 8,
                currHero->GetHflip());
        }

        boatFlagIcons[currBoat->type][currBoat->playerOwner]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr % boatFlagIcons[currBoat->type][currBoat->playerOwner]
                                ->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());

        boatIcons[currBoat->type]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr
                % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());
    } else if (currHero->playerOwner >= 0 && currHero->playerOwner < kNumPlayers) {
        flagIcons[currHero->playerOwner]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr % flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());

        cursorIcons[currHero->hero_class]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr
                % cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            tilex + (3 - heroCellY - 1) * 32,
            tiley + (2 - heroCellX - 1) * 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currHero->GetHflip());
    }
}

// DC advmgr.cpp:5881/5894 and 5918/5931 call boat::GetHflip.
VA(0x00410760, 0x24F)
DC_ADDRESS(0x011ea4, 0x248)
MAC_ADDRESS(0x011048, 0x2a8)
void advManager::DrawBoatPart(int part, TDrawParts& boatParts, int baseX,
                              int baseY, int tilex, int tiley, int tilew,
                              int tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    int boatCellY = part % 3;
    int boatCellX = part / 3;
    if (!GetCell(currBoat->get_location())->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHero(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (2 - boatCellY) * 32,
            tiley - boatCellX * 32 + 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHero(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        tilex + (2 - boatCellY) * 32,
        tiley - boatCellX * 32 + 32, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + 8,
        currBoat->GetHflip());
}

VA(0x004109b0, 0x24F)
DC_ADDRESS(0x0120ec, 0x248)
MAC_ADDRESS(0x0112f0, 0x2a8)
void advManager::DrawBoatPartShadow(int part, TDrawParts& boatParts,
                                    int baseX, int baseY, int tilex,
                                    int tiley, int tilew, int tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    int boatCellY = part % 3;
    int boatCellX = part / 3;
    if (!GetCell(currBoat->get_location())->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHeroShadow(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            tilex + (2 - boatCellY) * 32,
            tiley - boatCellX * 32 + 32, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHeroShadow(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        tilex + (2 - boatCellY) * 32,
        tiley - boatCellX * 32 + 32, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + 8,
        currBoat->GetHflip());
}

// E:\gamedcs\advmgr.cpp:5941
// DC 6010 and Mac 0x11770..0x117bc use the signed TObjectCell nibble
// members in _getBitPos; each draw arm reads them again. DC 5957/5958
// and 5965/5966 preserve the clipping updates. DC has no cell/map receiver
// aliases; Mac reloads map at 0x118a0/0x11928. DC 6006/6007 index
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
    unsigned char foundHero = ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    unsigned char foundBoat = ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    if (thisCell->ObjectCellList.size() > 0) {
        // DC records int row; DC 0x12522, Mac 0x11df8 and retail all
        // compare the layer bound unsigned.
        for (int row = 0; row <= static_cast<unsigned>(OBJECT_DRAW_LAYER_LAST); ++row) {
            for (int numObj = 0; numObj < thisCell->ObjectCellList.size();
                 ++numObj) {
                NewmapCell::TObjectCell* objCell = &thisCell->ObjectCellList[numObj];
                if (objCell->m_layer == row) {
                    CObjectType* objType = &map->ObjectTypes[
                        map->Objects[objCell->m_objectIndex].TypeID];
                    CSprite* sprite = map->Sprites[
                        map->Objects[objCell->m_objectIndex].TypeID];
                    if (objType->PlacementMask[CObjectType::_getBitPos(
                            objCell->m_cellX, objCell->m_cellY)]
                        && !objType->IsUnderlay) {
                        if (gbDrawingPuzzle) {
                            switch (objType->Type) {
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
                                    (animCtr + map->Objects[objCell->m_objectIndex].frameOffset)
                                        % sprite->GetNumFrames(0),
                                    tilex + (objType->Width - objCell->m_cellX - 1) * 32,
                                    tiley + (objType->Height - objCell->m_cellY - 1) * 32,
                                    tilew, tileh, gpWindowManager->screenBitmap,
                                    baseX, baseY + 8, false);
                                break;
                            }
                        } else if (hasFlag(objType->Type)) {
                            // DC line 6067 and Mac's call to 0+0x103cc retain
                            // hasFlag here; VC6 expands it without changing bytes.
                            CObject* obj = &map->Objects[objCell->m_objectIndex];
                            int triggerX;
                            int triggerY;
                            obj->FindTrigger(triggerX, triggerY);
                            NewmapCell* triggerCell =
                                GetCell(type_point(triggerX, triggerY, z));
                            int owner = GetFlaggedObjectOwner(triggerCell);

                            sprite->DrawAdvObjWithFlag(
                                (animCtr + map->Objects[objCell->m_objectIndex].frameOffset)
                                    % sprite->GetNumFrames(0),
                                tilex + (objType->Width - objCell->m_cellX - 1) * 32,
                                tiley + (objType->Height - objCell->m_cellY - 1) * 32,
                                tilew, tileh, gpWindowManager->screenBitmap,
                                baseX, baseY + 8,
                                g_systemPalette->Palette[64 + owner], false);
                        } else if (objCell->m_objectIndex == monAttackObjIndex) {
                            sprite = monAttackSprites;
                            sprite->DrawAdvObj(
                                monAttackSpriteIndex * 2 + monAttackFlip,
                                tilex + (objType->Width - objCell->m_cellX - 1) * 32,
                                tiley + (objType->Height - objCell->m_cellY - 1) * 32,
                                tilew, tileh, gpWindowManager->screenBitmap,
                                baseX, baseY + 8, false);
                        } else {
                            sprite->DrawAdvObj(
                                (animCtr + map->Objects[objCell->m_objectIndex].frameOffset)
                                    % sprite->GetNumFrames(0),
                                tilex + (objType->Width - objCell->m_cellX - 1) * 32,
                                tiley + (objType->Height - objCell->m_cellY - 1) * 32,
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

// E:\gamedcs\advmgr.cpp:6239
// DC 6299 decodes TObjectCell's signed nibble members, used again at the
// three draw sites. DC locals retain ThisCell/ObjCell/ObjType/SprPtr. DC
// 6255..6264 preserves the clipping deltas, and 6412/6413 names the
// partLow/partHigh bounds of the final hero/boat part loop.
VA(0x00411590, 0x5E4)
DC_ADDRESS(0x012fcc, 0x8c4)
MAC_ADDRESS(0x011fa0, 0x680)  // anchor-callee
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
        ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    unsigned char foundBoat =
        ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    for (int numObj = 0; numObj < thisCell->ObjectCellList.size(); ++numObj) {
        NewmapCell::TObjectCell* objCell = &thisCell->ObjectCellList[numObj];
        CObjectType* objType = &map->ObjectTypes[
            map->Objects[objCell->m_objectIndex].TypeID];
        CSprite* sprite = map->Sprites[
            map->Objects[objCell->m_objectIndex].TypeID];

        if (!objType->ShadowMask[CObjectType::_getBitPos(
                objCell->m_cellX, objCell->m_cellY)] || objType->IsUnderlay)
            continue;

        if (gbDrawingPuzzle) {
            switch (objType->Type) {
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
                         + map->Objects[objCell->m_objectIndex]
                               .frameOffset)
                        % sprite->GetNumFrames(0);
            sprite->DrawAdvObjShadow(
                frame,
                tilex + (objType->Width - objCell->m_cellX - 1) * 32,
                tiley + (objType->Height - objCell->m_cellY - 1) * 32,
                tilew, tileh, gpWindowManager->screenBitmap,
                baseX, baseY + 8, false);
        } else {
            if (objCell->m_objectIndex == monAttackObjIndex) {
                monAttackSprites->DrawAdvObjShadow(
                    monAttackSpriteIndex * 2 + monAttackFlip,
                    tilex + (objType->Width - objCell->m_cellX - 1) * 32,
                    tiley + (objType->Height - objCell->m_cellY - 1) * 32,
                    tilew, tileh, gpWindowManager->screenBitmap,
                    baseX, baseY + 8, false);
            } else {
                int frame = (animCtr
                             + map->Objects[objCell->m_objectIndex]
                                   .frameOffset)
                            % sprite->GetNumFrames(0);
                sprite->DrawAdvObjShadow(
                    frame,
                    tilex + (objType->Width - objCell->m_cellX - 1) * 32,
                    tiley + (objType->Height - objCell->m_cellY - 1) * 32,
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

// DC bitfields 0x3e18..0x3e1b name the river/road flips at positions
// 2..5. The native DrawTile callers extract those four one-bit fields.
VA(0x00411b80, 0x1D7)
DC_ADDRESS(0x013890, 0x1d4)
MAC_ADDRESS(0x012620, 0x1cc)  // MAC_ABSTRACTION_FROM(tokens1:aa6d92caff70,53.6957): named river-flip bitfields replace the shift/mask reads; masked shape rises from 84 to 112 of 115 retail instructions, leaving CW register numbering.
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

    riverTileset[thisCell->RiverSet]->DrawTile(
        thisCell->RiverIndex, tilex, tiley, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + 8,
        thisCell->RiverFlippedHorizontal,
        thisCell->RiverFlippedVertical);
}

VA(0x00411d60, 0x1EC)
DC_ADDRESS(0x013a64, 0x204)
MAC_ADDRESS(0x0127ec, 0x1d8)  // MAC_ABSTRACTION_FROM(tokens1:9e801879380c,50.2119): named road-flip bitfields replace the shift/mask reads; masked shape rises from 84 to 94 of 118 retail instructions, leaving CW register numbering.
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

VA(0x00411f50, 0x15F)
DC_ADDRESS(0x013c68, 0x1c0)
MAC_ADDRESS(0x0129c4, 0x19c)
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

    arrowTileset->DrawTileShadow(arrow - 1, tilex, tiley, tilew, tileh,
                                 gpWindowManager->screenBitmap, baseX,
                                 baseY + 8, false, false);
}

VA(0x004120b0, 0x162)
DC_ADDRESS(0x013e28, 0x19e)
MAC_ADDRESS(0x012b60, 0x198)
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

    arrowTileset->DrawTile(arrow - 1, tilex, tiley, tilew, tileh,
                           gpWindowManager->screenBitmap, baseX, baseY + 8,
                           false, false);
}

// Dreamcast advmgr.cpp:6708 calls GetCell for the temporary map point and
// discards the cell. DC's `unsigned char bCloudFlip` is a lowered bool.
VA(0x00412220, 0x248)
DC_ADDRESS(0x013fc8, 0x316)
MAC_ADDRESS(0x012cf8, 0x2d0)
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

    if (!gbAllBlack
        && (GetMapExtra(srcX, srcY, z) & g_mapVisibilityBit))
        return;

    do {
        int lookup;
        if (gbAllBlack)
            break;

        lookup = GetCloudLookup(srcX, srcY, z);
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
        cloudIcons->DrawShroudTile(
            lookup - 1, tilex, tiley, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8, hflip, false);
        return;
    } while (0);

    int frame = ((srcX * 85 ^ srcY * 85) / 64) & 3;
    starTileset->DrawShroudTile(
        frame, tilex, tiley, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + 8, false, false);
}

// E:\gamedcs\advmgr.cpp:6805
// DC lines 6862/6871 retain hasFlag and GetCell. Points are
// default-constructed and then assigned at both call sites. DC 6884/6896
// read the signed TObjectCell nibble members at the two draw sites; DC
// 6821/6822 and 6829/6830 give the clipping updates.
VA(0x00412470, 0x482)
DC_ADDRESS(0x0142e0, 0x4e4)
MAC_ADDRESS(0x012fc8, 0x40c)  // linkorder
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

    if (thisCell->ObjectCellList.size() > 0) {
        for (int numObj = 0; numObj < thisCell->ObjectCellList.size();
             ++numObj) {
            CSprite* sprite;
            NewmapCell::TObjectCell* objCell;
            CObjectType* objType;
            objCell = &thisCell->ObjectCellList[numObj];
            objType = &map->ObjectTypes[
                map->Objects[objCell->m_objectIndex].TypeID];
            sprite = map->Sprites[
                map->Objects[objCell->m_objectIndex].TypeID];
            if (!objType->IsUnderlay)
                continue;

            // DC line 6862 retains the canonical hasFlag boundary.
            if (hasFlag(objType->Type)) {
                NewmapCell* triggerCell;
                int triggerY;
                int triggerX;
                CObject* obj;
                int owner;
                obj = &map->Objects[objCell->m_objectIndex];
                obj->FindTrigger(triggerX, triggerY);
                type_point triggerPoint;
                triggerPoint = type_point(triggerX, triggerY, z);
                // DC line 6871 retains the ordinary GetCell helper.
                triggerCell = GetCell(triggerPoint);
                owner = GetFlaggedObjectOwner(triggerCell);
                int frame = (animCtr
                             + map->Objects[objCell->m_objectIndex]
                                   .frameOffset)
                            % sprite->GetNumFrames(0);

                sprite->DrawAdvObjWithFlag(
                    frame,
                    tilex + (objType->Width - objCell->m_cellX - 1) * 32,
                    tiley + (objType->Height - objCell->m_cellY - 1) * 32,
                    tilew, tileh, gpWindowManager->screenBitmap,
                    baseX, baseY + 8,
                    g_systemPalette->Palette[64 + owner], false);
            } else {
                int frame = (animCtr
                             + map->Objects[objCell->m_objectIndex]
                                   .frameOffset)
                            % sprite->GetNumFrames(0);

                sprite->DrawAdvObj(
                    frame,
                    tilex + (objType->Width - objCell->m_cellX - 1) * 32,
                    tiley + (objType->Height - objCell->m_cellY - 1) * 32,
                    tilew, tileh, gpWindowManager->screenBitmap,
                    baseX, baseY + 8, false);
            }
        }
    }
}

VA(0x00412900, 0x2CB)
DC_ADDRESS(0x0147c4, 0x342)
MAC_ADDRESS(0x0133d4, 0x324)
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

    if (srcX >= 0 && srcY >= 0 && srcX < MAP_WIDTH
        && srcY < MAP_HEIGHT) {
        groundTileset[thisCell->GroundSet]->DrawTile(
            thisCell->GroundIndex, tilex, tiley, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + 8,
            thisCell->m_flags0011 & 1,
            (thisCell->m_flags0011 >> 1) & 1);
        return;
    }

    int frame = -1;
    if (srcX == -1) {
        if (srcY == -1)
            frame = 16;
        else if (srcY == MAP_HEIGHT)
            frame = 19;
        else if (srcY >= 0 && srcY < MAP_HEIGHT)
            frame = 32 + (srcY & 3);
    } else if (srcX == MAP_WIDTH) {
        if (srcY == -1)
            frame = 17;
        else if (srcY == MAP_HEIGHT)
            frame = 18;
        else if (srcY >= 0 && srcY < MAP_HEIGHT)
            frame = 24 + (srcY & 3);
    } else if (srcY == -1) {
        if (srcX >= 0 && srcX < MAP_WIDTH)
            frame = 20 + (srcX & 3);
    } else if (srcY == MAP_HEIGHT) {
        // Original bug: srcX is bounded by MAP_HEIGHT (harmless: maps are
        // square).
        if (srcX >= 0 && srcX < MAP_HEIGHT)
            frame = 28 + (srcX & 3);
    }

    if (frame == -1)
        frame = (srcX + 16) % 4 + 4 * ((srcY + 16) % 4);

    borderTileset->DrawTile(
        frame, tilex, tiley, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + 8, false, false);
}

// Original: advManager::GetCell; advmgr.cpp:7019
DC_ADDRESS(0x014b08, 0x88)
MAC_ADDRESS(0x0136f8, 0x78)
NewmapCell* advManager::GetCell(int x, int y, int z)
{
    if (x < 0 || y < 0 || z < 0 || x >= MAP_WIDTH || y >= MAP_HEIGHT)
        return map->cell(0, 0, 0);
    return map->cell(x, y, z);
}

VA(0x00412bd0, 0x6C)
DC_ADDRESS(0x014b90, 0x5a)
MAC_ADDRESS(0x013770, 0xbc)
NewmapCell* advManager::GetCell(type_point point)
{
    // DC advmgr.cpp:7028/7029 preserve both NewfullMap overloads.
    if (!point.is_valid())
        return map->cell(0, 0, 0);
    return map->cell(point);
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
void advManager::UpdateRadar(type_point origin, bool updateFlag,
                             bool bPartialUpdate, bool view_mines,
                             bool view_heros, bool view_towns)
{
    unsigned short color = 0;
    int radar_x = advWindow->RadarWidget->x;
    int radar_y = advWindow->RadarWidget->y;
    int radar_w = advWindow->RadarWidget->width;
    int radar_h = advWindow->RadarWidget->height;

    if (gbRemoteOn && !g_currentPlayer->IsLocalHuman()) {
        CNetMsgHandler* pNetMsgHandler = g_dPlay->GetNetMsgHandler();
        if (pNetMsgHandler && pNetMsgHandler->IsInPopup() && !g_completeDrawMessageBypass
            && !g_inViewWorld)
            return;
    }

    int ulX = 0;
    int ulY = 0;
    int brX = MAP_WIDTH - 1;
    int brY = MAP_HEIGHT - 1;
    playerData* player = gpGame->GetLocalPlayer();

    if (!g_currentPlayer->IsHuman() && bHeroLogoShowing == 0
        && (!gbRemoteOn || g_goSolo))
        gpGame->ShowHeroesLogo();

    if (!gbRemoteOn && !g_currentPlayer->IsHuman()
        && !g_goSolo)
        return;
    if (bHeroLogoShowing && !g_currentPlayer->IsHuman())
        return;
    bHeroLogoShowing = 0;

    // DC advmgr.cpp:7085 and Mac 0x139cc..0x139fc recover this nullable
    // GetHero lookup; the helper owns the -1 sentinel check. DC's int
    // playerBit matches the full-width retail mask test; cell_union survives in
    // Mac's shipyard store/owner-byte load at 0x13fc0..0x13fcc. Recovering
    // both locals together improves the match. DC7041 keeps color at
    // function scope; 7046..7049 read the four widget fields separately.
    int current_hero_x = -1;
    int current_hero_y = -1;
    const hero* current_hero = gpGame->GetHero(player->m_currHeroId);
    if (current_hero && current_hero->mapZ == origin.z) {
        current_hero_x = current_hero->mapX;
        current_hero_y = current_hero->mapY;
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

    // Dreamcast records `int playerBit` (sp+0xe8, initialized at line 7120
    // after the origin switch). Retail zero-extends the byte global into EBX,
    // homes it as a dword at [ebp-0x44] and tests it against the masked
    // GetMapExtra word (`and eax,0xffff / test ecx,eax`). An unsigned char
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
                    color = g_systemPalette->Palette[64 + current_hero->playerOwner];
                } else if (currCell->type == HERO
                           && currCell->is_trigger) {
                    color = g_systemPalette->Palette[64 +
                        gpGame->heroAllocInfo[currCell->m_extraInfo]];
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
                                color = g_systemPalette->Palette[64 + owner];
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
                                color = g_systemPalette->Palette[64 + owner];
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
                                color = g_systemPalette->Palette[64 + owner];
                            }
                        }
                        break;
                    case GARRISON:
                        if (!currCell->Passable || currCell->is_trigger) {
                            NewmapCell* trigger_cell = currCell->get_trigger_cell();
                            if (trigger_cell) {
                                // DC 7301 indexes the garrison vector here
                                // rather than calling its GetGarrison inline.
                                int owner = gpGame->garrisonPool[
                                    trigger_cell->get_map_extraInfo()].playerOwner;
                                color = g_systemPalette->Palette[64 + owner];
                            }
                        }
                        break;
                    case SHIPYARD:
                        if (!currCell->Passable || currCell->is_trigger) {
                            NewmapCell* trigger_cell = currCell->get_trigger_cell();
                            if (trigger_cell) {
                                unsigned long temp = trigger_cell->get_map_extraInfo();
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
    if (g_inViewWorld) {
        switch (MAP_HEIGHT) {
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

    // Retail and Mac 0x142e8..0x144cc convert the floating conditional
    // result after its arms join, including the zero source-offset arm.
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

VA(0x00413790, 0x27)
DC_ADDRESS(0x015f7c, 0x5e)
MAC_ADDRESS(0x0145a0, 0x48)
void advManager::UpdateRadar(bool updateFlag, bool bPartialUpdate,
                             bool view_mines, bool view_heroes, bool view_towns)
{
    UpdateRadar(map_origin, updateFlag, bPartialUpdate, view_mines,
                view_heroes, view_towns);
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
// (98.04 -> 98.21; SetRolloverText 97.89 -> 98.14).
// The inline wall remains: a padding probe shows root cb 7510..7720 makes
// every retained call agree (zCell only on getCell's invalid branch, both
// assign _Eos and the diggable append expand, the quest _Tidy expands) and
// scores 94.58; the missing ~500 tuples (or ~11 fewer depth-1 sites after
// getCell) are not recovered. Rejected: GetMine-free lighthouse vector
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
// set_windmill_help_text's visited/unvisited line is a ternary again (2026-11-28):
// QuickInfo 98.21 -> 98.96 and SetRolloverText 98.14 -> 98.86. Base now builds
// one shared strcat tail where retail keeps two copies; the open residual is
// amount in ebx (base reuses the dead cell register) where retail takes eax,
// which moves the visited load and loses the WAGON/PYRAMID/WARRIOR_TOMB tail
// merges (about 25 instructions; the epilogue is one byte later in base).
// Failed probes at that state (QuickInfo CUR): WATER_WHEEL ternary 98.13 alone
// and 95.11 with the WINDMILL ternary; WAGON, WARRIOR_TOMB and PYRAMID ternaries
// 95.11, 95.11 and 94.97; WATER_WHEEL inverted if/else 98.35; WINDMILL inverted
// if/else 98.74; WINDMILL inline amount 98.90 (folds to test dword [ebx]) or
// 98.22 as if/else; WINDMILL get_windmill_amount 98.15 as if/else. Byte-flat at
// 98.96: amount as int, unsigned char, a split load and shift, a nested guard,
// unsigned short gold, and the get_wheel_gold accessor.
VA(0x004137c0, 0x25A0)
DC_ADDRESS(0x015fdc, 0x2c50)
MAC_ADDRESS(0x0145e8, 0x1fe0)  // linkorder
void advManager::QuickInfo(int cellX, int cellY, int z)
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

    player = gpGame->GetLocalPlayer();
    playerId = gpGame->GetLocalPlayerGamePos();
    playerBit = 1 << playerId;
    // DC7552/7554 and Mac1465c retain this caller guard before GetHero.
    if (player->m_currHeroId != -1) {
        currHero = gpGame->GetHero(player->m_currHeroId);
    } else {
        currHero = NULL;
    }

    testCell = NULL;
    testFlag = 0;
    // DC7564 calls the canonical three-coordinate point constructor.
    type_point mapPoint(map_origin.x + cellX,
                        map_origin.y + cellY, z);

    if (!mapPoint.is_valid()) {
        strcpy(gText, g_generalText->GetText(GENERAL_TEXT_MAP_BORDER));
    } else {
        // DC names GetCell here; its ordinary retained body owns the
        // validity branch and canonical map indexing.
        testCell = GetCell(mapPoint);

        if (!(GetMapExtra(mapPoint) & playerBit)) {
            strcpy(gText, g_generalText->GetText(GENERAL_TEXT_QUICK_INFO_SHROUDED));
        } else {
            type_cell_adjuster adjuster;
            testCell = adjuster.get_trigger_cell(testCell, cellX, cellY);

            // Every DC sprintf loads its own format literal (0x1ba31c and
            // 0x1ba324 in ARENA alone), so the formats and separators are
            // written at each call; retail pools the equal strings. LEAN_TO
            // alone hangs its visit line off a leading SPACE (0x0066034c,
            // after the "%s %s" border format at 0x00660344): the rollover's
            // format, where every other arm here starts a new paragraph.
            //
            // Retail quirk: the four per-player visit masks (DEAD_GUY,
            // LEAN_TO, MAGIC_SPRING, MYSTICAL_GARDEN) are read from
            // g_currentPlayer here, where SetRolloverText reads the local
            // player's; `player` serves only the current-hero lookup.

            // Known-object text precedes per-hero visited text. Both stay
            // inside the trigger guard. VC6 reuses the z parameter's stack
            // slot for several locals; the source retains their real names.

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
                        g_generalText->GetText(GENERAL_TEXT_QUICK_INFO_DIGGABLE);
                }
                strcpy(gText, result.c_str());
                break;
            }
            case ARENA: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (currHero) {
                        visited = currHero->ArenaFlags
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
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case BORDER_GUARD:
            case BORDER_GATE: {
                sprintf(gText, DATA_COMPGEN(
                    0x00660344, rolloverBorderFormat, "%s %s"),
                    g_borderColorNames[testCell->objectIndex],
                    gQuickViewText[testCell->type]);
                break;
            }
            case BORDER_TENT: {
                sprintf(gText, DATA_COMPGEN(
                    0x00660344, rolloverBorderFormat, "%s %s"),
                    g_borderColorNames[testCell->objectIndex],
                    gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    visited = gpGame->GuardFlags[
                        testCell->objectIndex] & playerBit;
                    if (visited) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                    } else {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                    }
                    strcat(gText, tempText);
                }
                break;
            }
            case BUOY: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(BuoyInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[BuoyInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = currHero->flags & hero::HERO_FLAG_VISITED_BUOY;
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case CLOVER_FIELD: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(CloverFieldInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[CloverFieldInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_CLOVER_FIELD);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case CREATURE_BANK:
                get_creature_bank_help_text(
                    gText, testCell, type_creature_bank_type(testCell->objectIndex), giCurWatchPlayer,
                    DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), 1);
                break;
            case CREATURE_GENERATOR_1: {
                int owner = gpGame->generatorPool[testCell->m_extraInfo].get_owner();
                int type = gpGame->generatorPool[testCell->m_extraInfo].genType;
                if (owner != -1) {
                    sprintf(gText, DATA_COMPGEN(
                        0x006603b4, quickInfoOwnedObjectFormat,
                        "%s\n\n%s"),
                        g_creatureGenerator1RolloverNames[type],
                        gOwnedByColor[owner]);
                } else {
                    strcpy(gText,
                        g_creatureGenerator1RolloverNames[type]);
                }
                break;
            }
            case CREATURE_GENERATOR_4: {
                int owner = gpGame->generatorPool[testCell->m_extraInfo].get_owner();
                int type = gpGame->generatorPool[testCell->m_extraInfo].genType;
                if (owner != -1) {
                    sprintf(gText, DATA_COMPGEN(
                        0x006603b4, quickInfoOwnedObjectFormat,
                        "%s\n\n%s"),
                        g_creatureGenerator4RolloverNames[type],
                        gOwnedByColor[owner]);
                } else {
                    strcpy(gText,
                        g_creatureGenerator4RolloverNames[type]);
                }
                break;
            }
            case DEAD_GUY: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (currHero) {
                        visited = (g_currentPlayer->DeadGuyFlags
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
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case DEFENSE_TOWER: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(DefenseTowerInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[DefenseTowerInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->DefenseTowerFlags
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
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case DERELICT_SHIP:
                get_creature_bank_help_text(
                    gText, testCell, const_derelict_bank,
                    giCurWatchPlayer, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"), 1);
                break;
            case SEPULCHER:
                get_creature_bank_help_text(
                    gText, testCell, const_sepulcher_bank,
                    giCurWatchPlayer, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"), 1);
                break;
            case SHIPWRECK:
                get_creature_bank_help_text(
                    gText, testCell, const_shipwreck_bank,
                    giCurWatchPlayer, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"), 1);
                break;
            case DRAGON_CITY:
                get_creature_bank_help_text(
                    gText, testCell, const_dragon_bank,
                    giCurWatchPlayer, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"), 1);
                break;
            case QUEST_GUARD: {
                TQuestGuard& thisGuard =
                    map->m_questGuardList[testCell->m_extraInfo];
                strcpy(gText,
                       thisGuard.getQuickInfoText(giCurWatchPlayer).c_str());
                break;
            }
            case FAERIE_RING: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(FaerieRingInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[FaerieRingInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_FAERIE_RING);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case FOUNTAIN_OF_FORTUNE: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    // DC7890 queries this before the independent 7892 test.
                    infolevel = gpGame->GetInfoFlag(FountainOfFortuneInfo, playerId);
                    if (testCell->PlayerKnowsCell(giCurWatchPlayer)) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                            g_globalInfoFlagNames[FountainOfFortuneInfo]);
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
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case FOUNTAIN_OF_YOUTH: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(FountainOfYouthInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[FountainOfYouthInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case GARDEN_OF_REVELATION: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(GardenOfRevelationInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[GardenOfRevelationInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->GardenOfRevelationFlags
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
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case HILL_FORT: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(HillFortInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[HillFortInfo]);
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
                    infolevel = gpGame->GetInfoFlag(IdolOfFortuneInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[IdolOfFortuneInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags
                                   & hero::HERO_FLAG_IDOL_MORALE)
                            + (currHero->flags & hero::HERO_FLAG_IDOL_LUCK);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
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
                        visited = g_currentPlayer->LeanToFlags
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
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case LIBRARY: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(LibraryInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[LibraryInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->LibraryFlags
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
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case LIGHTHOUSE: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    // DC8106/8108 index the mine twice, with no owner local.
                    if (gpGame->GetMine(testCell->m_extraInfo)->playerOwner
                        != -1) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                gOwnedByColor[gpGame->GetMine(
                                    testCell->m_extraInfo)->playerOwner]);
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MAGIC_SCHOOL: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(MagicSchoolInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[MagicSchoolInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->MagicSchoolFlags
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
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MAGIC_SPRING: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(MagicSpringInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[MagicSpringInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = g_currentPlayer->MagicSpringFlags
                            & (1UL << testCell->m_skeletonInfo.m_id);
                        if (visited && !testCell->MagicSpringIsFull()) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MAGIC_WELL: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(MagicWellInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[MagicWellInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_MAGIC_WELL);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MERC_CAMP: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(MercCampInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[MercCampInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->MercCampFlags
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
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MERMAID: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(MermaidInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[MermaidInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_MERMAID);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MINE: {
                getMineHelpText(gText, testCell, playerId, DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), 1);
                break;
            }
            case MYSTICAL_GARDEN: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    visited = g_currentPlayer->MysticalGardenFlags
                        & (1UL << testCell->GetItemId());
                    if (visited && !testCell->GardenIsFull()) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                    } else {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                    }
                    strcat(gText, tempText);
                }
                break;
            }
            case OASIS: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(OasisInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[OasisInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_OASIS);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case OBELISK: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    visited = gpGame->obeliskPool[testCell->m_extraInfo]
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
                    strcat(gText, tempText);
                }
                break;
            }
            case POWER_SCHOOL: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(PowerSchoolInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[PowerSchoolInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->PowerSchoolFlags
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
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case PYRAMID:
                set_pyramid_help(gText, testCell, currHero, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case RALLY_FLAG: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(RallyFlagInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[RallyFlagInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_RALLY_FLAG);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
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
                const TSeerHut& thisHut = map->SeerHutList[testCell->m_extraInfo];
                strcpy(gText,
                       thisHut.getQuickInfoText(playerId).c_str());
                break;
            }
            case SHRINE1:
                SetShrineHelpText(gText, currHero, testCell, Shrine1Info,
                                  DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case SHRINE2:
                SetShrineHelpText(gText, currHero, testCell, Shrine2Info,
                                  DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case SHRINE3:
                SetShrineHelpText(gText, currHero, testCell, Shrine3Info,
                                  DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case SIREN: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_SIRENS);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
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
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case TEMPLE: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(TempleInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[TempleInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags
                                   & hero::HERO_FLAG_VISITED_TEMPLE)
                            + (currHero->flags
                               & hero::HERO_FLAG_TEMPLE_SUNDAY);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case TRAINING_GROUNDS: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(TrainingGroundsInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[TrainingGroundsInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->TrainingGroundFlags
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
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case TREE_OF_KNOWLEDGE:
                SetTreeHelpText(gText, currHero, testCell,
                                DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case UNIVERSITY: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(UniversityInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[UniversityInfo]);
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case WAGON:
                set_wagon_help_text(gText, testCell, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case WAR_SCHOOL: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(WarSchoolInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[WarSchoolInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->WarSchoolFlags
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
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case WARRIOR_TOMB:
                set_tomb_help_text(gText, testCell, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case WATER_WHEEL:
                set_water_wheel_help_text(gText, testCell, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case WATERING_HOLE: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(WateringHoleInfo, playerId);
                    if (infolevel) {
                        sprintf(tempText,
                                DATA_COMPGEN(0x006603c0, quickInfoKnownFormat, "\n%s"),
                                g_globalInfoFlagNames[WateringHoleInfo]);
                        strcat(gText, tempText);
                    }
                    if (currHero) {
                        visited = (currHero->flags & hero::HERO_FLAG_VISITED_WATERING_HOLE);
                        if (visited) {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_VISITED_OBJECT));
                        } else {
                            sprintf(tempText,
                                    DATA_COMPGEN(0x006603c4, quickInfoVisitFormat, "\n\n%s"),
                                    g_generalText->GetText(GENERAL_TEXT_UNVISITED_OBJECT));
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case WINDMILL:
                set_windmill_help_text(gText, testCell, DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            case WITCH_HUT:
                set_witch_hut_help_text(gText, currHero, testCell,
                                        DATA_COMPGEN(0x006603bc, quickInfoNewLine, "\n"), DATA_COMPGEN(0x006603b0, quickInfoSeparator, "\n\n"));
                break;
            default: {
                strcpy(gText, gQuickViewText[testCell->type]);
                break;
            }
            }

        }
    }

    if (giDebugLevel > 0) {
        // 100, NOT 128, by the same frame reading: retail bases it at
        // [ebp-0x2bc] and uses [ebp-0x258] above it, so 0x2bc-0x258 = 0x64
        // = 100 is its size. Byte-flat; the frame carries the evidence.
        char debugText[100];
        sprintf(debugText, DATA_COMPGEN(
            0x00660394, quickInfoCoordinateFormat,
            "\n\nX: %3d - Y: %3d - Z: %3d"),
            mapPoint.x, mapPoint.y, mapPoint.z);
        strcat(gText, debugText);
    }

    get_quickview_size(gText, &width, &height);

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

    NormalDialog(gText, NORMAL_DIALOG_POPUP, x, y, -1, 0, -1, 0, -1, 0, -1,
                 0);
}

// Original: advManager::ClearBottomView; advmgr.cpp:8816
DC_ADDRESS(0x018c2c, 0x58)
MAC_ADDRESS(0x0165c8, 0x38)
void advManager::ClearBottomView()
{
    advWindow->ClearBottomView();
    CurrentBottomView = BVTYPE_NONE;
}

VA(0x00415d60, 0x78)
DC_ADDRESS(0x018c84, 0xb4)
MAC_ADDRESS(0x016600, 0xb0)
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

// Dreamcast advmgr.cpp:8875/8919/8921 calls GameTime::IsPast and Game.h
// GetCurrHeroId/GetCurrTownId.
// ?UpdBottomView@advManager@@QAAX_N00@Z gives three bool parameters, but
// retail normalizes `update` before draw_bottom_view (a bool update is five
// bytes shorter), so Complete's third parameter stays a byte.
VA(0x00415de0, 0x140)
DC_ADDRESS(0x018d38, 0x210)
MAC_ADDRESS(0x0166b0, 0x1b4)
void advManager::UpdBottomView(bool force_update, bool bDrawWindow, unsigned char bUpdate)
{
    if (BottomViewOverride == BVTYPE_HOLD)
        return;

    unsigned long deadline = BottomViewOverrideEndTime;
    if (GameTime::IsPast(deadline))
        BottomViewOverride = BVTYPE_NONE;

    int changed = 0;
    if (BottomViewOverride != BVTYPE_NONE) {
        switch (BottomViewOverride) {
        case BVTYPE_NEW_TURN:
            changed = UpdBottomViewNewTurn(force_update);
            break;
        case BVTYPE_KINGDOM:
            changed = UpdBottomViewKingdom(force_update);
            break;
        case BVTYPE_RESOURCE_MESSAGE:
            changed = UpdBottomViewResMsg(force_update);
            break;
        case BVTYPE_MESSAGE:
            changed = UpdBottomViewMessage(force_update);
            break;
        case BVTYPE_HERO:
            changed = UpdBottomViewHero(force_update);
            break;
        case BVTYPE_TOWN:
            changed = UpdBottomViewTown(force_update);
            break;
        }
    } else if (g_currentPlayer->IsLocalHuman() && !gbAllBlack) {
        if (gpGame->GetCurrHeroId() != -1)
            changed = UpdBottomViewHero(force_update);
        else if (gpGame->GetCurrTownId() != -1)
            changed = UpdBottomViewTown(force_update);
        else
            changed = UpdBottomViewNewTurn(force_update);
    } else {
        changed = UpdBottomViewEnemyTurn(force_update);
    }

    if (changed && bDrawWindow)
        advWindow->draw_bottom_view(bUpdate != 0);
}

// The bottom-view update family calls advManager::ClearBottomView, inlined
// here.
VA(0x00415f20, 0x87)
DC_ADDRESS(0x018f48, 0x7c)
MAC_ADDRESS(0x016864, 0x88)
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

VA(0x00415fb0, 0xB0)
DC_ADDRESS(0x018fc4, 0xd4)
MAC_ADDRESS(0x0168ec, 0xa4)
bool advManager::UpdBottomViewNewTurn(bool force_update)
{
    if (!force_update && CurrentBottomView == BVTYPE_NEW_TURN) {
        advWindow->animate_bottom_view(0);
        return false;
    }

    ClearBottomView();
    CurrentBottomView = BVTYPE_NEW_TURN;
    advWindow->set_bottom_view(new TBottomViewNewTurn(advWindow));
    advWindow->UpdateResourceDisplay(true, true);
    return true;
}

// E:\gamedcs\advmgr.cpp:8968
// DC source row 8972 calls OverrideBottomView(this, 6, -1).
VA(0x00416060, 0xF7)
DC_ADDRESS(0x019098, 0x62)
MAC_ADDRESS(0x016990, 0x8c)  // anchor-global
void advManager::BVResMsg(const char* cMsg, int iResType, int iResQty)
{
    BottomViewResource = iResType;
    BottomViewResourceQty = iResQty;
    BottomViewText = cMsg;
    OverrideBottomView(BVTYPE_RESOURCE_MESSAGE, -1);
    gpAdvManager->UpdBottomView(true, true, true);
    advWindow->UpdateResourceDisplay(true, true);
}

VA(0x00416160, 0xAF)
DC_ADDRESS(0x0190fc, 0x96)
MAC_ADDRESS(0x016a1c, 0x94)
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

// E:\gamedcs\advmgr.cpp:8994
VA(0x00416210, 0xD7)
DC_ADDRESS(0x019194, 0x3c)
MAC_ADDRESS(0x016ab0, 0x74)  // anchor-global
void advManager::BVMessage(const char* cMsg)
{
    BottomViewText = cMsg;
    OverrideBottomView(BVTYPE_MESSAGE, -1);
    gpAdvManager->UpdBottomView(true, true, true);
}

VA(0x004162f0, 0xA1)
DC_ADDRESS(0x0191d0, 0xaa)
MAC_ADDRESS(0x016b24, 0x8c)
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

VA(0x004163a0, 0xA6)
DC_ADDRESS(0x01927c, 0x8e)
MAC_ADDRESS(0x016bb0, 0x98)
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

VA(0x00416450, 0x9A)
DC_ADDRESS(0x01930c, 0x7c)
MAC_ADDRESS(0x016c48, 0x88)
bool advManager::UpdBottomViewHero(bool force_update)
{
    if (!force_update && CurrentBottomView == BVTYPE_HERO)
        return false;

    ClearBottomView();
    CurrentBottomView = BVTYPE_HERO;
    advWindow->set_bottom_view(new TBottomViewHero(advWindow));
    return true;
}

VA(0x004164f0, 0x9A)
DC_ADDRESS(0x019388, 0x98)
MAC_ADDRESS(0x016cd0, 0x88)
bool advManager::UpdBottomViewTown(bool force_update)
{
    if (!force_update && CurrentBottomView == BVTYPE_TOWN)
        return false;

    ClearBottomView();
    CurrentBottomView = BVTYPE_TOWN;
    advWindow->set_bottom_view(new TBottomViewTown(advWindow));
    return true;
}

// E:\gamedcs\advmgr.cpp:9063
// DC carries this free helper out of line; inlined into every quick-view
// caller. Native get_identify_level records TSkillMastery result, const
// playerData&, long i and hero* const this_hero.
DC_ADDRESS(0x019420, 0x9c)
MAC_ADDRESS(0x016d58, 0xcc)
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

// Dreamcast advmgr.cpp:9088 calls Hero.h get_location before
// get_identify_level.
// Original DC public HeroQuickView@advManager@@QAAXHHH_N@Z proves
// displayDropShadow is bool.
VA(0x00416590, 0x210)
DC_ADDRESS(0x0194bc, 0x1b8)
MAC_ADDRESS(0x016e24, 0x1e8)
void advManager::HeroQuickView(int heroId, int x, int y,
                               bool display_drop_shadow)
{
    hero* theHero = gpGame->GetHero(heroId);
    type_point heroPoint = theHero->get_location();

    TSkillMastery identifyLevel = get_identify_level(heroPoint);

    TQuickHeroWindow::TViewLevel level;
    if (gpGame->OnSameTeam(theHero->playerOwner, gpGame->GetLocalPlayerGamePos())
        || identifyLevel >= eMasteryAdvanced || DebugViewAll)
        level = TQuickHeroWindow::ViewAll;
    else
        level = TQuickHeroWindow::ViewSome;

    TQuickHeroWindow window(theHero, level);
    window.x = limit(window.width / 2, x,
                     WINDOW_SCREEN_WIDTH - 1 - window.width / 2)
               - window.width / 2;
    window.y = limit(window.height / 2, y,
                     WINDOW_SCREEN_HEIGHT - 1 - window.height / 2)
               - window.height / 2;
    if (!display_drop_shadow)
        window.type &= ~heroWindow::DROP_SHADOW;
    window.QuickWindowWait();
}

// castle.obj's building-name reader, declared file locally (the
// AI_approximate_strength precedent).
const char* GetBuildingName(int townType, int buildingId);

// E:\gamedcs\advmgr.cpp:9115
// DC 9120/9121 name GetTown and get_location; 9171 names
// HasBuilding(building, false), followed by is_legal_building. DC locals
// include enemy_player (reference), this_hero, shared long i, msg, iPlayer,
// infowin and view_level. The town is const, selecting the const getArmy
// overload (DC and Mac use the mutable twin). DC 9192/9193 place first = 1
// before calculate_production.
// Original DC public TownQuickView@advManager@@QAAXHHH_N@Z likewise
// proves displayDropShadow is bool.
VA(0x004167a0, 0x7DB)
DC_ADDRESS(0x019674, 0x668)
MAC_ADDRESS(0x01700c, 0x638)  // anchor-callee
void advManager::TownQuickView(int townId, int x, int y,
                               bool display_drop_shadow)
{
    if (townId == -1)
        return;

    int player = gpGame->GetLocalPlayerGamePos();
    const town* const thisTown = gpGame->GetTown(townId);
    TSkillMastery identifyLevel = get_identify_level(thisTown->get_location());

    if (DebugViewAll && thisTown->playerOwner != g_netLocalGamePos) {
        std::string msg;
        playerData& enemyPlayer = gpGame->player[thisTown->playerOwner];
        unsigned char first = 1;

        msg = thisTown->m_name;
        msg += "\n\n";
        if (thisTown->garrisonHero >= 0) {
            const hero* thisHero = gpGame->GetHero(thisTown->garrisonHero);
            msg += thisHero->name;
            first = 0;
        }

        long i;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (thisTown->get_army().m_armies[i] != eCreatureNone) {
                if (!first)
                    msg += ", ";
                first = 0;
                msg += format_string(
                    "%i %s", thisTown->get_army().numTroops[i],
                    GetArmyName(thisTown->get_army().m_armies[i],
                                thisTown->get_army().numTroops[i]));
            }
        }

        if (!first)
            msg += "\n\n";
        first = 1;
        for (i = 0; i < MAX_BUILDING_TYPE; i++) {
            type_building_id building = type_building_id(i);
            if (thisTown->HasBuilding(building, false)
                    && thisTown->is_legal_building(building)) {
                if (!first)
                    msg += ", ";
                first = 0;
                msg += GetBuildingName(thisTown->townType, building);
            }
        }

        msg += "\n\n";
        for (i = 0; i < NUM_RESOURCES; i++) {
            if (i > 0)
                msg += ", ";
            msg += format_string(
                "%i %s", enemyPlayer.resources[i], gResourceNames[i]);
        }

        msg += "\n\nIncome:\n";
        first = 1;
        gpGame->calculate_production();
        for (i = 0; i < NUM_RESOURCES; i++) {
            if (enemyPlayer.ai.turnProductionResource[i] > 0) {
                if (!first)
                    msg += ", ";
                first = 0;
                msg += format_string(
                    "%i %s", enemyPlayer.ai.turnProductionResource[i],
                    gResourceNames[i]);
            }
        }

        NormalDialog(msg.c_str(), NORMAL_DIALOG_POPUP, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        return;
    }

    TQuickTownWindow::TViewLevel viewLevel;
    if (gpGame->OnSameTeam(thisTown->playerOwner, player)
        || identifyLevel == eMasteryExpert)
        viewLevel = TQuickTownWindow::ViewAll;
    else if (gpGame->GetNumThievesGuilds(player) >= 2)
        viewLevel = TQuickTownWindow::ViewArmySizes;
    else
        viewLevel = gpGame->GetNumThievesGuilds(player) >= 1
                    ? TQuickTownWindow::ViewArmyTypes
                    : TQuickTownWindow::ViewNone;

    TQuickTownWindow infoWin(thisTown, viewLevel);
    infoWin.x = limit(infoWin.width / 2, x,
                     WINDOW_SCREEN_WIDTH - 1 - infoWin.width / 2)
               - infoWin.width / 2;
    infoWin.y = limit(infoWin.height / 2, y,
                     WINDOW_SCREEN_HEIGHT - 1 - infoWin.height / 2)
               - infoWin.height / 2;
    if (!display_drop_shadow)
        infoWin.type &= ~heroWindow::DROP_SHADOW;
    infoWin.QuickWindowWait();
}

// E:\gamedcs\advmgr.cpp:9243
// DC garrison_quick_view calls game::GetGarrison (its inline accessor).
// DC lines 9253/9257 assign Expert to identifyLevel for friendly/debug
// viewers, then test it separately; lines 9263/9267/9271 assign each view
// level in its own branch.
VA(0x00416f80, 0x1CD)
DC_ADDRESS(0x019cdc, 0x1a4)
MAC_ADDRESS(0x017644, 0x16c)  // anchor-callee
void advManager::garrison_quick_view(int id, int x, int y)
{
    if (id == -1)
        return;

    garrison* const thisGarrison = gpGame->GetGarrison(id);
    type_point point(thisGarrison->mapX, thisGarrison->mapY,
                     thisGarrison->mapZ);

    TSkillMastery identifyLevel = TSkillMastery(get_identify_level(point));

    TQuickTownWindow::TViewLevel level;
    if (gpGame->OnSameTeam(thisGarrison->playerOwner, giCurWatchPlayer)
        || DebugViewAll)
        identifyLevel = eMasteryExpert;
    if (identifyLevel == eMasteryExpert)
        level = TQuickTownWindow::ViewAll;
    else if (gpGame->GetNumThievesGuilds(giCurWatchPlayer) >= 2)
        level = TQuickTownWindow::ViewArmySizes;
    else if (gpGame->GetNumThievesGuilds(giCurWatchPlayer) >= 1)
        level = TQuickTownWindow::ViewArmyTypes;
    else
        level = TQuickTownWindow::ViewNone;

    TQuickTownWindow window(thisGarrison, level);
    window.center(x, y);
    window.QuickWindowWait();
}

// The strength appraisal, declared file-locally (the events.cpp/townmgr.cpp
// precedent for ai_combat.obj's address).
long AI_approximate_strength(const hero* current_hero);

VA(0x00417150, 0x2C9)
DC_ADDRESS(0x019e80, 0x3b0)
MAC_ADDRESS(0x0177b0, 0x388)
void advManager::MonsterQuickView(const NewmapCell* cell, int cellx, int celly)
{
    const int count = cell->m_extraInfo & 0xfff;
    TCreatureType type;
    type = TCreatureType(cell->objectIndex);

    playerData* localPlayer = gpGame->GetLocalPlayer();
    gpGame->GetLocalPlayerGamePos();

    TQuickCreatureWindow* window;
    bool showDetails = false;
    hero* const currHero = gpGame->GetHero(localPlayer->m_currHeroId);
    if (currHero) {
        bool inIdentifyRange;
        {
            type_point point(map_origin.x + cellx, map_origin.y + celly,
                             map_origin.z);
            inIdentifyRange = currHero->IsInIdentifyRange(point);
        }
        if ((inIdentifyRange
             && currHero->getIdentifyLevel() != eMasteryInvalid)
            || DebugViewAll) {
            int like = get_like_modifier(currHero, type);
            const int diplomacy = currHero->get_secondary_skill(eSecSkillDiplomacy);
            const float strengthRatio =
                static_cast<float>(AI_approximate_strength(currHero))
                / static_cast<float>(akCreatureTypeTraits[type].AI_value
                                     * count);
            int force = get_force_modifier(strengthRatio);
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
    window->x = limit(window->width / 2, cellx * 32,
                      WINDOW_SCREEN_WIDTH - 1 - window->width / 2)
                - window->width / 2;
    window->y = limit(window->height / 2, celly * 32,
                      WINDOW_SCREEN_HEIGHT - 1 - window->height / 2)
                - window->height / 2;
    window->QuickWindowWait();
    if (window)
        delete window;
}

VA(0x00417420, 0x146)
DC_ADDRESS(0x01a230, 0x180)
MAC_ADDRESS(0x017b38, 0x18c)
void advManager::RedrawAdvScreen(unsigned char bUpdate, unsigned char bForceSaveBorder)
{
    const int playerId = gpGame->GetLocalPlayerGamePos();
    Bitmap816* const bmp = ResourceManager::GetBitmap816("AdvMap.pcx");

    if (bmp) {
        SetPlayerPaletteColors(bmp->GetPalette().m_colors.m_data, playerId);
        bmp->Draw(0, 0, bmp->GetWidth(), bmp->GetHeight(),
                  gpWindowManager->screenBitmap, 0, 0, false);
        bmp->dispose();
        bHeroLogoShowing = 0;
    }

    advWindow->UpdateButtons(false, false);
    advWindow->UpdateHeroLocators(-1, false, false);
    advWindow->UpdateTownLocators(-1, false, false);
    advWindow->UpdateQuestLogButton(false);
    UpdBottomView(true, false, false);
    advWindow->UpdateResourceDisplay(true, false);
    advWindow->drawWindow(false, heroWindow::MIN_WIDGET_ID,
                            heroWindow::MAX_WIDGET_ID);
    advWindow->HighlightLocators(false);
    CompleteDraw(false);
    UpdateRadar(false, true, false, false, false);

    if (bUpdate)
        gpWindowManager->UpdateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                      WINDOW_SCREEN_HEIGHT);
}

// Original DC public names prove bool context flags: DeactivateCurrTown/Hero
// use QAAX_N@Z, DemobilizeCurrHero uses QAAX_N0@Z, and MobilizeCurrHero/
// SetTownContext use QAAXH_N0@Z.
VA(0x00417570, 0x2A)
DC_ADDRESS(0x01a3b0, 0x3e)
MAC_ADDRESS(0x017cc4, 0x54)
void advManager::DeactivateCurrTown(bool waitingPlayer)
{
    if (waitingPlayer)
        gpGame->GetLocalPlayer()->currTown = -1;
    else
        g_currentPlayer->currTown = -1;
}

VA(0x004175a0, 0x3A)
DC_ADDRESS(0x01a3f0, 0x50)
MAC_ADDRESS(0x017d18, 0x60)
void advManager::DeactivateCurrHero(bool waitingPlayer)
{
    DemobilizeCurrHero(waitingPlayer, false);
    if (waitingPlayer)
        gpGame->GetLocalPlayer()->m_currHeroId = -1;
    else
        g_currentPlayer->m_currHeroId = -1;
}

VA(0x004175e0, 0x9D)
DC_ADDRESS(0x01a440, 0xde)
MAC_ADDRESS(0x017d78, 0xe0)
void advManager::MobilizeCurrHero(int bInMove, bool waitingPlayer, bool draw_changes)
{
    playerData* player = g_currentPlayer;

    if (waitingPlayer)
        player = gpGame->GetLocalPlayer();
    else if (bCurHeroMobile)
        return;

    if (player->m_currHeroId == -1) {
        int hID = player->NextHero();
        int tID = player->NextTown();

        if (hID != -1)
            SetHeroContext(hID, bInMove, waitingPlayer, draw_changes);
        else if (tID != -1)
            SetTownContext(tID, waitingPlayer, draw_changes);
    } else {
        SetHeroContext(player->m_currHeroId, bInMove, waitingPlayer,
                       draw_changes);
    }
}

// Dreamcast lines 9455/9461/9470 name curr and cell and preserve the
// GetCurrHero, get_location and updateScreen helper boundaries.
// DC 9435..9450 are four separate guard returns, not one conjunction.
VA(0x00417680, 0x1AF)
DC_ADDRESS(0x01a520, 0x13c)
MAC_ADDRESS(0x017e58, 0x14c)
void advManager::DemobilizeCurrHero(bool waitingPlayer,
                                    bool draw_changes)
{
    if (waitingPlayer)
        return;
    if (!g_currentPlayer)
        return;
    if (gpGame->GetCurrHeroId() == -1)
        return;
    if (!bCurHeroMobile)
        return;

    bCurHeroMobile = 0;
    hero* curr = gpGame->GetCurrHero();
    StopCursor(true);
    curr->obscure_cell();

    type_point point = curr->get_location();
    NewmapCell* cell = GetCell(point);

    curr->facing = cursorDirection;
    cursorVisible = 0;

    if (!g_inViewWorld && draw_changes && bShowIt) {
        CompleteDraw(false);
        UpdateScreen(0, 0);
    }
}

// E:\gamedcs\advmgr.cpp:9476
// Makes a town the adventure view's subject: drop any mobile hero, clear
// the current-hero slot, centre the radar on the town and repoint the
// locator strip, the spell/sleep buttons and the ambient music at it.
// RedrawAdvScreen is reached through the gpAdvManager global, not `this`.
// DC lines 9477/9513/9528/9530 retain DeactivateCurrHero,
// HideRoute(0, 0, 1), get_map_center and town::get_location.
// Windows inlines DeactivateCurrHero.
VA(0x00417830, 0x2EB)
DC_ADDRESS(0x01a65c, 0x21a)
MAC_ADDRESS(0x017fa4, 0x27c)  // anchor-global
void advManager::SetTownContext(int townId, bool waitingPlayer, bool update)
{
    DeactivateCurrHero(waitingPlayer);

    playerData* player = g_currentPlayer;
    if (waitingPlayer)
        player = gpGame->GetLocalPlayer();
    player->currTown = townId;

    town* currTown = gpGame->GetTown(player->currTown);
    map_origin.x = currTown->mapX - HERO_VIEW_TILE_X;
    map_origin.y = currTown->mapY - HERO_VIEW_TILE_Y;
    map_origin.z = currTown->mapZ;

    advWindow->SetElevationToggleImage(map_origin.z);

    int townSlot = 0;
    int i;
    for (i = 0; i < player->numTowns; i++) {
        if (player->towns[i] == townId)
            townSlot = i;
    }

    if (waitingPlayer || g_currentPlayer->IsLocalHuman()) {
        advWindow->UpdateTownLocators(townSlot, true, false);
        advWindow->UpdateHeroLocators(-1, true, false);
        advWindow->UpdateSpellButton(NULL);
        advWindow->UpdateSleepButton(NULL);
    }

    HideRoute(0, 0, 1);

    gpAdvManager->RedrawAdvScreen(update, 0);

    type_point point = get_map_center();
    SetEnvironmentOrigin(point, 1);

    point = currTown->get_location();

    int ground = GetCell(point)->GroundSet;
    if (ground != lastTerrain) {
        lastTerrain = ground;
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[ground]);
    }

    gpInputManager->ForceMouseMove();
    lastHoverX = 0;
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
void advManager::SetHeroContext(int heroId, int bInMove, bool waitingPlayer, bool draw_changes)
{
    if (heroId == -1)
        return;

    // DC advmgr.cpp:9548/9551 retain these helpers in this order.
    DeactivateCurrTown(waitingPlayer);
    if (!waitingPlayer && draw_changes)
        HideRoute(0, 0, 1);
    DeactivateCurrHero(waitingPlayer);

    playerData* player = g_currentPlayer;
    if (waitingPlayer)
        player = gpGame->GetLocalPlayer();
    else
        bCurHeroMobile = 1;

    player->m_currHeroId = heroId;

    // DC 9570 reloads the selected player's current hero id after storing
    // it, then passes that member to GetHero.
    hero* curr = gpGame->GetHero(player->m_currHeroId);
    NewmapCell* cell = GetCell(curr->get_location());

    if (!waitingPlayer) {
        cursorType = (curr->flags & hero::HERO_FLAG_IN_BOAT)
                           ? BOAT
                           : HERO;
        cursorDirection = curr->facing;
        cursorSequence = curr->GetStandSequence();
        cursorFrameCount = 0;
        if (gbRemoteOn && !g_followPlayerMode && !g_completeDrawMessageBypass) {
            if (g_currentPlayer->IsHuman()) {
                if (!g_currentPlayer->IsLocalHuman())
                    return;
            } else if (!g_goSolo) {
                if (!gpGame->IsLastHuman(gpGame->GetLocalPlayerGamePos()))
                    return;
            }
        }
        curr->restore_cell();
    }

    unsigned char screenRedrawn = 0;
    if ((player->IsLocalHuman() || !gConfig.BlackoutComputer)
        && MapExtraPosAndAdjacentsSet(curr->mapX, curr->mapY, curr->mapZ,
                                      g_mapVisibilityBit)) {
        if (draw_changes)
            bShowIt = 1;
        if (!waitingPlayer && draw_changes)
            cursorVisible = 1;
        map_origin.x = curr->mapX - HERO_VIEW_TILE_X;
        map_origin.y = curr->mapY - HERO_VIEW_TILE_Y;
        map_origin.z = curr->mapZ;
        if (advWindow->SetElevationToggleImage(map_origin.z))
            gpAdvManager->RedrawAdvScreen(0, 0);
    }

    int found = player->FindHero(heroId);
    if (found == -1)
        found = 0;

    if (waitingPlayer
        || (draw_changes && g_currentPlayer->IsLocalHuman()
            && !g_completeDrawMessageBypass)) {
        advWindow->UpdateHeroLocators(found, draw_changes, false);
        advWindow->UpdateTownLocators(-1, draw_changes, false);
        advWindow->UpdateSpellButton(curr);
        advWindow->SetSleepImage(curr->IsSleeping);
        advWindow->UpdateSleepButton(curr);
        advWindow->UpdateResourceDisplay(true, false);
        advWindow->drawWindow(false, heroWindow::MIN_WIDGET_ID,
                                heroWindow::MAX_WIDGET_ID);
    }

    if (draw_changes && !bInMove
        && (status == STATUS_ACTIVE || g_currentPlayer->IsLocalHuman())) {
        Reseed(0, 0);
        if (curr->targetX >= 0) {
            type_point routeTarget = curr->get_target();
            SeedTo(routeTarget);
        }
        ShowRoute(0, 0, 1);
    }

    if (player->IsLocalHuman() && draw_changes && !g_completeDrawMessageBypass)
        UpdBottomView(true, true, false);

    if (g_currentPlayer->IsLocalHuman())
        cursorVisible = 1;

    if (draw_changes && bShowIt) {
        UpdateRadar(false, true, false, false, false);
        CompleteDraw(false);
        gpWindowManager->UpdateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                      WINDOW_SCREEN_HEIGHT);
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

// Original DC public SaveGame@@YA_N_N@Z proves the bool result and mode.
VA(0x00418160, 0x270)
DC_ADDRESS(0x01ae38, 0x32a)
MAC_ADDRESS(0x0187b4, 0x288)
bool SaveGame(bool bCampaignWinMode)
{
    bool result = false;
    int humanCount = 0;
    if (!bCampaignWinMode) {
        gpAdvManager->DisableButtons();
        for (int i = 0; i < kNumPlayers; i++) {
            if (!gpGame->playerDead[i] && gpGame->IsHuman(i))
                humanCount++;
        }
    }
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    if (gbInCampaign)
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

    if (!bCampaignWinMode)
        gpAdvManager->RedrawAdvScreen(1, 0);

    if (strlen(g_saveGameName) != 0) {
        strcat(g_saveGameName, g_saveGameSuffix);
        bFreshSave = 1;
        int oldPos = g_netLocalGamePos;
        if (gbRemoteOn) {
            int pos = gpGame->GetLocalPlayerGamePos();
            g_netLocalGamePos = pos;
            g_currentPlayer = &gpGame->player[pos];
            g_curPlayerBit = 1 << pos;
        }
        CHourGlass hourGlass(true);
        result = gpGame->SaveGame(g_saveGameName, gpGame->is_tutorial,
                                  bCampaignWinMode, true, false);
        hourGlass.Stop();
        if (gbRemoteOn) {
            g_netLocalGamePos = oldPos;
            g_currentPlayer = &gpGame->player[oldPos];
            g_curPlayerBit = 1 << oldPos;
        }
        if (result) {
            strtok(g_saveGameName,
                   DATA_COMPGEN(0x006603ec, saveExtensionDot, "."));
            char text[100];
            sprintf(text, g_generalText->GetText(GENERAL_TEXT_GAME_SAVED_FORMAT), g_saveGameName);
            NormalDialog(text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
    }

    if (!bCampaignWinMode)
        gpAdvManager->EnableButtons();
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

// The looping-sound resource names, one per e_looping_sound_id row, read
// by CheckLoadSample's lazy loader (name provisional, role byte-proven).
DATA(0x0065f794) const char* g_loopingSoundNames[max_environment_sounds] = { "LoopAnim.wav", "LoopArch.wav", "LoopAren.wav", "LoopBehe.wav", "LoopBird.wav", "LoopBuoy.wav", "LoopCamp.wav", "LoopCave.wav", "LoopDead.wav", "LoopDevl.wav", "LoopDog.wav", "LoopDrag.wav", "LoopFact.wav", "LoopFall.wav", "LoopFire.wav", "LoopFlag.wav", "LoopFoun.wav", "LoopGemP.wav", "LoopGrem.wav", "LoopGrif.wav", "LoopHarp.wav", "LoopHors.wav", "LoopHydr.wav", "LoopLear.wav", "LoopLumb.wav", "LoopMagi.wav", "LoopMark.wav", "LoopMerc.wav", "LoopMill.wav", "LoopMine.wav", "LoopMon1.wav", "LoopMon2.wav", "LoopMonk.wav", "LoopMons.wav", "LoopOrc.wav", "LoopPega.wav", "LoopPike.wav", "LoopSanc.wav", "LoopShrin.wav", "LoopStar.wav", "LoopSulf.wav", "LoopSwar.wav", "LoopSwor.wav", "LoopTita.wav", "LoopUnic.wav", "LoopVolc.wav", "Loopair.wav", "loopcrys.wav", "loopcurs.wav", "loopden.wav", "loopdwar.wav", "loopeart.wav", "loopelf.wav", "loopfaer.wav", "loopgard.wav", "loopgate.wav", "loopgobl.wav", "looplepr.wav", "loopmant.wav", "loopmedu.wav", "loopnaga.wav", "loopogre.wav", "loopsire.wav", "loopskel.wav", "looptav.wav", "loopvent.wav", "loopwind.wav", "loopwhir.wav", "loopwolf.wav", "loopocea.wav" };

// Original: advManager::CheckLoadSample; advmgr.cpp:9929
DC_ADDRESS(0x01b520, 0x88)
MAC_ADDRESS(0x018ccc, 0x6c)
void advManager::CheckLoadSample(e_looping_sound_id id_num)
{
    if (id_num <= invalid_sound || id_num >= max_environment_sounds)
        return;
    if (!loopedSample[id_num]) {
        TrimLoopingSounds(4);
        loopedSample[id_num] = ResourceManager::GetSample(g_loopingSoundNames[id_num]);
    }
}

// E:\gamedcs\advmgr.cpp:9945
// The DC line table proves two source shapes: the MINE arm declares `type`
// and `abandoned` from two separate `mines[extraInfo]` expressions, and the
// non-trigger tail is a switch on object type with a nested switch on
// special terrain. GARRISON and CREATURE_GENERATOR_4 are two-value
// if-chains. The switch keeps source case order and separate equal-valued
// returns (eCreatureSwordsman keeps its own arm although the default
// returns the same sound).
VA(0x00418620, 0x5E4)
DC_ADDRESS(0x01b5a8, 0x866)
MAC_ADDRESS(0x018d38, 0x55c)  // anchor-global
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
            int type = gpGame->GetMine(thisCell->m_extraInfo)->type;
            unsigned char abandoned =
                gpGame->GetMine(thisCell->m_extraInfo)->is_abandoned;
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
            switch (g_creatureGenerator1Types[thisCell->objectIndex]) {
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

VA(0x00418c10, 0x1B1)
DC_ADDRESS(0x01be10, 0x24a)
MAC_ADDRESS(0x019294, 0x1ec)
void advManager::InsertSound(int x, int y, int z, int soundPriority,
                             int soundsType)
{
    if (x < 0 || y < 0 || z < 0 || x >= MAP_WIDTH || y >= MAP_HEIGHT)
        return;

    e_looping_sound_id idNum = GetSoundId(x, y, z);
    if (idNum == invalid_sound)
        return;

    // Quirk: m_touchedSounds is a 32-bit mask, but sound ids run to
    // max_environment_sounds (70); x86 masks the shift count, so ids 32 and
    // up alias lower bits.
    int i;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (soundArray[i].soundId == idNum) {
            if (soundArray[i].priority > soundPriority) {
                soundArray[i].priority = soundPriority;
                touchedSounds |= 1 << soundArray[i].soundId;
            }
            return;
        }
    }

    if (soundsType == 1)
        return;

    int best = -1;
    int bestPriority = soundPriority;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (soundArray[i].priority > bestPriority) {
            bestPriority = soundArray[i].priority;
            best = i;
        }
    }
    if (best == -1)
        return;

    if (soundArray[best].soundId != invalid_sound)
        gpSoundManager->StopSample(
            loopedSample[soundArray[best].soundId]->memSample.memHSample);

    soundArray[best].soundId = idNum;
    soundArray[best].priority = soundPriority;

    CheckLoadSample(idNum);

    loopedSample[idNum]->memSample.memVolume = g_soundVolumes[soundPriority];
    loopedSample[idNum]->memSample.memLooping = 0;
    loopedSample[idNum]->memSample.memCindex = 3;
    gpSoundManager->MemorySample(loopedSample[idNum]);
    touchedSounds ^= 1 << soundArray[best].soundId;
}

VA(0x00418dd0, 0x4DF)
DC_ADDRESS(0x01c05c, 0x426)
MAC_ADDRESS(0x019480, 0x3c8)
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

    if (!g_currentPlayer->IsLocalHuman())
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

VA(0x00419300, 0x14C)
DC_ADDRESS(0x01c484, 0xfc)
MAC_ADDRESS(0x019848, 0x110)
void advManager::HideRoute(int bUpdateScreen, int bRemoveTarget,
                           int bChangeButton)
{
    if (!g_currentPlayer->IsLocalHuman()
        && (!giDebugLevel || !g_aiHeroMoveActive))
        return;

    if (bChangeButton) {
        gpWindowManager->BroadcastMessage(
            MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
            TAdventureMapWindow::MOVE_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
    }

    if (bRemoveTarget) {
        int heroId = gpGame->GetCurrHeroId();
        if (heroId != -1) {
            hero* currentHero = gpGame->GetCurrHero();
            currentHero->targetX = -1;
            currentHero->targetY = -1;
        }
    }

    if (!bShowRoute)
        return;
    bShowRoute = 0;
    if (!bUpdateScreen)
        return;

    CompleteDraw(false);
    this->UpdateScreen(0, 0);
}

// Original: advManager::CheckDimHero; advmgr.cpp:10558
// Inlined in DoAdvCommand, ProcessKeyPress and ProcessSearch, adding
// hero-locator and next-hero-button refreshes after the shared ShowRoute
// call; both refreshes go through the gpAdvManager global.
DC_ADDRESS(0x01c580, 0x6c)
MAC_ADDRESS(0x019958, 0xc8)
void advManager::CheckDimHero()
{
    if (!g_currentPlayer->IsLocalHuman() || gpGame->GetCurrHeroId() == -1)
        return;
    if (!gpGame->GetCurrHero()->IsMobile()) {
        ShowRoute(1, 0, 0);
        gpAdvManager->advWindow->UpdateHeroLocators(-1, true, true);
        gpAdvManager->CheckDimNextHeroBut();
    }
}

VA(0x00419450, 0x43)
DC_ADDRESS(0x01c5ec, 0x5e)
MAC_ADDRESS(0x019a20, 0x78)
void advManager::CheckDimNextHeroBut()
{
    if (g_currentPlayer->IsLocalHuman() && g_currentPlayer->HasMobileHero())
        advWindow->WidgetClearStatus(
            TAdventureMapWindow::NEXT_HERO_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
    else
        advWindow->WidgetSetStatus(
            TAdventureMapWindow::NEXT_HERO_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
}

// Dreamcast advmgr.cpp:10586 calls game::GetCurrHero.
VA(0x004194a0, 0xC7)
DC_ADDRESS(0x01c64c, 0x104)
MAC_ADDRESS(0x019a98, 0x148)  // MAC_ABSTRACTION_FROM(tokens1:3f7c4740d528,52.3256): canonical game::GetCurrHeroId replaces the direct current-player read; same loads, but the inline boundary grows the CW frame by 16 bytes.
void advManager::SeedTo(type_point target)
{
    if (!g_currentPlayer->IsLocalHuman())
        return;

    int heroId = gpGame->GetCurrHeroId();
    if (heroId == -1)
        return;

    hero* currentHero = gpGame->GetCurrHero();
    type_point start = currentHero->get_location();

    if (!seedingValid) {
        gpSearchArray->SeedPosition(currentHero, start, target,
                                    PATH_UNLIMITED_MOBILITY,
                                    cursorType == BOAT,
                                    const_normal_search,
                                    currentHero->currMobility, 0);
    } else {
        if (fullySeeded)
            return;
        gpSearchArray->SeedPosition(currentHero, start, target,
                                    PATH_UNLIMITED_MOBILITY,
                                    cursorType == BOAT,
                                    const_normal_search,
                                    currentHero->currMobility, 1);
    }
}

VA(0x00419570, 0x49)
DC_ADDRESS(0x01c750, 0x92)
MAC_ADDRESS(0x019be0, 0x68)
void advManager::ForceNewHover()
{
    if (g_currentPlayer->IsLocalHuman()) {
        int x;
        int y;
        gpMouseManager->MouseCoords(x, y);
        lastHoverX = -1;
        ProcessHover(x, y);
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
void advManager::ScreenScroll(int iDir, int bChangeMouse)
{
    gConfig.WindowScrollSpeed =
        limit(0, gConfig.WindowScrollSpeed, 2);

    int scrollInc = g_scrollSpeedInc[gConfig.WindowScrollSpeed];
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
        // Dreamcast and Mac retain these three helper calls.
        UpdateRadar(true, true, false, false, false);
        CompleteDraw(false);
        UpdateScreen(0, 0);
    }
}

// The DC also emits MouseInScrollZone (dc 0x1ccf8); its canonical member
// definition follows this routine. Dreamcast advmgr.cpp:10747 calls
// mouseManager::GetFrame twice.
VA(0x00419820, 0x169)
DC_ADDRESS(0x01cb08, 0x1f0)
MAC_ADDRESS(0x019e50, 0x1a0)
void advManager::CheckScreenScroll()
{
    const int noScrollDirection = 100;
    int dir = noScrollDirection;
    int x;
    int y;
    gpMouseManager->MouseCoords(x, y);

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
        unsigned long now = GameTime::Get();
        if (now - g_lastMapScrollTime < 70)
            return;
        g_lastMapScrollTime += 70;
        if (now - g_lastMapScrollTime >= 70)
            g_lastMapScrollTime = now - 70;

        int origX = map_origin.x;
        int origY = map_origin.y;
        ScreenScroll(dir, 1);
        if (gpMouseManager->GetFrame() >= ADV_SCROLL_POINTER
            && gpMouseManager->GetFrame() <= ADV_SCROLL_NORTHWEST
            && origX == map_origin.x && origY == map_origin.y)
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    } else {
        g_lastMapScrollTime = GameTime::Get();
    }
}

// DC advmgr.cpp:10756 records MouseInScrollZone as an ordinary public member.
// Inlined in ProcessHover.
DC_ADDRESS(0x01ccf8, 0x6e)
MAC_ADDRESS(0x019ff0, 0x84)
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

// Dreamcast advmgr.cpp:10782/10785/10830/10836 calls GetCurrTownId,
// GetCurrTown, get_map_center and Reseed.
VA(0x00419990, 0x2E3)
DC_ADDRESS(0x01cd68, 0x352)
MAC_ADDRESS(0x01a074, 0x2d4)
void advManager::SetInitialMapOrigin()
{
    lastHoverX = lastHoverY = 0;

    if (g_currentPlayer->IsLocalHuman() && gpGame->GetCurrTownId() != -1) {
        town* startTown = gpGame->GetCurrTown();
        map_origin.x = startTown->mapX - HERO_VIEW_TILE_X;
        map_origin.y = startTown->mapY - HERO_VIEW_TILE_Y;
        map_origin.z = startTown->mapZ;
    } else if (g_currentPlayer->IsLocalHuman()) {
        MobilizeCurrHero(0, false, false);
    } else {
        // Both arms above already took the local-human case, so this
        // always selects the local player.
        playerData* player = g_currentPlayer->IsLocalHuman()
                                 ? g_currentPlayer
                                 : gpGame->GetLocalPlayer();
        if (player->numHeroes > 0) {
            // The hero pool is indexed directly, without getHero's -1 guard.
            hero* startHero = &gpGame->heroPool[player->heroes[0]];
            map_origin.x = startHero->mapX - HERO_VIEW_TILE_X;
            map_origin.y = startHero->mapY - HERO_VIEW_TILE_Y;
            map_origin.z = startHero->mapZ;
        } else if (player->numTowns > 0) {
            // The town pool is indexed without a guard too.
            town* startTown = &gpGame->townPool[player->towns[0]];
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

    type_point center = get_map_center();

    lastTerrain = GetCell(center)->GroundSet;
    gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
    SetEnvironmentOrigin(center, 1);
    Reseed(0, 0);

    CheckDimNextHeroBut();
}

VA(0x00419c80, 0x171)
DC_ADDRESS(0x01d0bc, 0x250)
MAC_ADDRESS(0x01a348, 0x170)
void PopupPlayerTurnInfo()
{
    if (IsIconic(hwndApp))
        ShowWindow(hwndApp, SW_RESTORE);

    gpSoundManager->StopMP3();
    SetForegroundWindow(hwndApp);
    gpMouseManager->SetPointer(0, mouseManager::DEFAULT_SET);

    if (!g_currentPlayer->IsLocalHuman())
        gpAdvManager->OverrideBottomView(advManager::BVTYPE_NONE, -1);

    gpSoundManager->m_playSounds = 1;
    SAMPLE2 sample2 = LoadPlaySample("SysMsg.wav");

    if (!g_goSolo) {
        char text[256];
        const char* format =
            g_generalText->GetText(GENERAL_TEXT_PLAYER_TURN_FORMAT);
        sprintf(text, format, gpGame->GetLocalPlayer()->GetName());

        int dialogReturn;
        do {
            NormalDialogTimeOut(text, NORMAL_DIALOG_DEFAULT, 15000, -1, -1,
                                RES_COLOR, gpGame->GetLocalPlayerGamePos(),
                                -1, 0, -1, -1, 0);
            dialogReturn = gpWindowManager->dialogReturn;
            if (dialogReturn == DIALOG_RETURN_TIMEOUT) {
                if (IsIconic(hwndApp))
                    ShowWindow(hwndApp, SW_RESTORE);
                SetForegroundWindow(hwndApp);
                Sleep(500);
                // Windows replays the notification after a timed-out dialog
                // (Mac has only the initial LoadPlaySample call).
                sample2 = LoadPlaySample("SysMsg.wav");
            }
        } while (dialogReturn == DIALOG_RETURN_TIMEOUT
                 && !g_turnDuration.IsExpired());

        ClearMemSample(sample2);
    }
}

// DC advmgr.cpp:10965 calls ForceNewHover; inlined here.
VA(0x00419e00, 0x300)
DC_ADDRESS(0x01d30c, 0x3e0)
MAC_ADDRESS(0x01a4b8, 0x39c)
void advManager::StartLocalPlayerTurn()
{
    if (gpGame->playerDead[g_netLocalGamePos])
        ComputeAdvNetControl();

    if (g_currentPlayer->IsLocalHuman()) {
        if (g_goSolo) {
            g_goSolo = false;
            NormalDialogTimeOut(g_generalText->GetText(GENERAL_TEXT_PRESS_ESC_TO_CANCEL_SOLO_MODE),
                                NORMAL_DIALOG_YESNO, 2000, -1, -1,
                                -1, 0, -1, 0, -1, -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
                gpGame->player[g_soloPos].isHuman = 1;
                gpGame->player[g_soloPos].isLocal = 1;
                g_goSolo = false;
                g_mapVisibilityBit = 1 << g_soloPos;
            } else {
                g_goSolo = true;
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
        g_weMoved = 1;
    }

    if ((gpGame->day != 1
         || (gpGame->week == 1 && gpGame->month == 1))
        && gbRemoteOn && g_currentPlayer->IsLocalHuman()) {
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
    if (gpGame->bIsCheater && !g_lastCheaterState) {
        g_lastCheaterState = 1;
        sprintf(gText, DATA_COMPGEN(0x0066040c, turnPopupLineFormat, "%s\n"),
                g_generalText->GetText(GENERAL_TEXT_CHEAT_DETECTED));
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
    }
    if (giDebugLevel > 0 && !g_lastDebugState) {
        g_lastDebugState = 1;
        sprintf(gText, "%s\n", g_generalText->GetText(GENERAL_TEXT_DEBUG_LEVEL_DETECTED));
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
    }
}

VA(0x0041a100, 0xD9)
DC_ADDRESS(0x01d6ec, 0x118)
MAC_ADDRESS(0x01a854, 0xcc)
void advManager::LoadRemote(unsigned char makeOrig)
{
    g_turnDuration.Clear();
    CHourGlass hourGlass(true);

    int monthType = giMonthType;
    int monthTypeExtra = giMonthTypeExtra;
    WeekType weekType = giWeekType;
    int weekTypeExtra = giWeekTypeExtra;

    gpGame->LoadGame(gConfig.cCurRemoteReceive, 0, 1);
    if (makeOrig)
        gpGame->SaveGame("orig.dat", false, false, false, true);

    giMonthType = monthType;
    giMonthTypeExtra = monthTypeExtra;
    giWeekType = weekType;
    giWeekTypeExtra = weekTypeExtra;

    hourGlass.Stop();
    StartLocalPlayerTurn();
}

VA(0x0041a1e0, 0xF1)
DC_ADDRESS(0x01d804, 0x1dc)
MAC_ADDRESS(0x01a920, 0x378)
void advManager::TrimLoopingSounds(int iMaxSoundsAllowed)
{
    if (giHighMemBuffer > 0)
        iMaxSoundsAllowed += giHighMemBuffer / 100;

    if (MAP_WIDTH != ADVENTURE_XLARGE_MAP_WIDTH)
        ++iMaxSoundsAllowed;

    if (iMaxSoundsAllowed >= max_environment_sounds)
        return;

    int soundsFound = 0;
    char saveSounds[max_environment_sounds];
    memset(saveSounds, 0, sizeof(saveSounds));

    int i;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; ++i) {
        int soundId = soundArray[i].soundId;
        if (soundId >= 0 && soundId < max_environment_sounds)
            ++saveSounds[soundId];
    }

    for (i = 0; i < max_environment_sounds; ++i) {
        if (saveSounds[i])
            ++soundsFound;
    }

    if (soundsFound < iMaxSoundsAllowed) {
        for (i = 0; i < max_environment_sounds; ++i) {
            if (!saveSounds[i] && loopedSample[i]) {
                ++soundsFound;
                ++saveSounds[i];
                if (soundsFound >= iMaxSoundsAllowed)
                    break;
            }
        }
    }

    for (i = 0; i < max_environment_sounds; ++i) {
        if (loopedSample[i] && !saveSounds[i]) {
            loopedSample[i]->dispose();
            loopedSample[i] = NULL;
        }
    }
}

VA(0x0041a2e0, 0xBC)
DC_ADDRESS(0x01d9e0, 0x11a)
MAC_ADDRESS(0x01ac98, 0x11c)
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

VA(0x0041a3a0, 0xBC)
DC_ADDRESS(0x01dafc, 0x128)
MAC_ADDRESS(0x01adb4, 0x11c)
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

// Original DC ?FindAdjacentMonster@advManager@@QAA_NUtype_point@@AAU2@0@Z
// proves the bool result and the type_point& result parameter.
VA(0x0041a460, 0x1FB)
DC_ADDRESS(0x01dc24, 0x1be)
MAC_ADDRESS(0x01aed0, 0x300)
bool advManager::FindAdjacentMonster(type_point point, type_point& result, type_point excluded)
{
    RECT rect;
    int x;
    int y;
    NewmapCell* mapCell;

    // dc 0x1dc24 rows 11130-11133: max, max, min, min - the includes.h
    // wrappers again, with the bound leading in every call.
    rect.left = max(0, point.x - 1);
    rect.top = max(0, point.y - 1);
    rect.right = min(MAP_WIDTH, point.x + 2);
    rect.bottom = min(MAP_HEIGHT, point.y + 2);

    mapCell = map->cell(point.x, point.y, point.z);
    unsigned char centerIsWater = mapCell->GroundSet == eTerrainWater;
    if (mapCell->cell_is_trigger()
        && !akAdvObjectTypeTraits[mapCell->get_map_object()].m_enterableFromNorth)
        rect.top = point.y;

    for (x = rect.left; x < rect.right; ++x) {
        for (y = rect.top; y < rect.bottom; ++y) {
            mapCell = map->cell(x, y, point.z);
            if (mapCell->type == MONSTER && mapCell->is_trigger
                && (mapCell->GroundSet == eTerrainWater) == centerIsWater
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
VA(0x0041a660, 0xEB)
DC_ADDRESS(0x01dde4, 0x196)
MAC_ADDRESS(0x01b1d0, 0x160)
void ComputeAdvNetControl()
{
    if (!gbRemoteOn) {
        gbThisNetGotAdventureControl = 1;
        return;
    }

    int iLastHuman = -1;
    int i;
    if (gpGame->playerDead[g_netLocalGamePos]) {
        i = (g_netLocalGamePos + 1) % kNumPlayers;
        while (i != g_netLocalGamePos) {
            if (!gpGame->playerDead[i] && gpGame->IsHuman(i)) {
                gbThisNetGotAdventureControl = gpGame->IsLocalHuman(i);
                return;
            }
            i = (i + 1) % kNumPlayers;
        }
    }

    i = (g_netLocalGamePos + 1) % kNumPlayers;
    while (i != g_netLocalGamePos) {
        i = (i + 1) % kNumPlayers;
        if (!gpGame->playerDead[i] && gpGame->IsHuman(i))
            iLastHuman = i;
    }
    gbThisNetGotAdventureControl = gpGame->IsLocalHuman(iLastHuman);
}

VA(0x0041a750, 0x97)
DC_ADDRESS(0x01df7c, 0xec)
MAC_ADDRESS(0x01b330, 0xd8)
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
void advManager::ViewPuzzle()
{
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    DemobilizeCurrHero(false, true);
    int pos = gpGame->GetLocalPlayerGamePos();
    gpGame->SetupPuzzlePieces(pos, 0);
    TPuzzleWindow puzzle(gpGame->get_alignment(pos));
    SAMPLE2 sample2 = LoadPlaySample("Obelisk.wav");
    puzzle.UpdatePuzzle(1);
    DrawAdventureMapGems();
    gpWindowManager->UpdateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                  WINDOW_SCREEN_HEIGHT);

    if (gpGame->numObelisks > 0) {
        gpWindowManager->SaveFizzleSourceX(8, 8, 592, 544);
        type_point centre = gpGame->get_puzzle_origin();
        PuzzleDraw(centre.x, centre.y, centre.z,
                   gpGame->ultimateX, gpGame->ultimateY);
        gpWindowManager->screenBitmap->Colorize(8, 8, 592, 544, 0.625f,
                                                0.0f);
        int revealed = puzzle.UpdatePuzzle(0);
        DrawAdventureMapGems();
        if (revealed != TPuzzleWindow::PUZZLE_PIECE_COUNT)
            gpWindowManager->FizzleForwardX(8, 8, 592, 544, 220);
        else
            gpWindowManager->ReleaseFizzleSource();
    }

    puzzle.doModal(false);
    ClearMemSample(sample2);

    if (!g_inViewWorld) {
        RedrawAdvScreen(1, 0);
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
        SetEnvironmentOrigin(get_map_center(), 1);
    }
}

// Original: advManager::PuzzleDraw; advmgr.cpp:11287
// Inlined in ViewPuzzle, with desktop viewport offsets.
DC_ADDRESS(0x01e360, 0xe8)
MAC_ADDRESS(0x01b6b8, 0xe0)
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

VA(0x0041ab00, 0xF8)
DC_ADDRESS(0x01e448, 0x150)
MAC_ADDRESS(0x01b798, 0x12c)
void advManager::DoAdventureOptions()
{
    TrimLoopingSounds(4);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    unsigned char bSaveMobile = bCurHeroMobile;
    DemobilizeCurrHero(false, true);

    {
        TAdventureOptionsWindow adventure_options_window;
        adventure_options_window.doModal(false);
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

// Original public ?DoSystemOptions@advManager@@QAA_NXZ proves bool.
VA(0x0041ac00, 0x1AC)
DC_ADDRESS(0x01e5e8, 0x284)
MAC_ADDRESS(0x01b8c4, 0x1f0)
bool advManager::DoSystemOptions()
{
    int result = -1;
    TrimLoopingSounds(4);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    unsigned char saveMobile = bCurHeroMobile;
    int walkSpeed = gConfig.walkSpeed[1];
    DemobilizeCurrHero(false, true);

    {
        TSystemOptionsWindow systemOptionsWindow;
        systemOptionsWindow.DoModal();
    }

    switch (gpWindowManager->dialogReturn) {
    case SYSOPT_RESTART:
        result = gpWindowManager->dialogReturn;
        NormalDialog(g_generalText->GetText(GENERAL_TEXT_RESTART_GAME_PROMPT),
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0,
                     -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            result = -1;
        break;
    case SYSOPT_LOAD_GAME:
    case SYSOPT_QUIT:
    case SYSOPT_MAIN_MENU:
        result = gpWindowManager->dialogReturn;
        break;
    case SYSOPT_SAVE_GAME:
        SaveGame(false);
        break;
    }

    if (saveMobile)
        MobilizeCurrHero(0, false, true);

    if (gConfig.walkSpeed[1] != walkSpeed) {
        int i;
        for (i = 0; i < kNumTerrainTypes; i++)
            cursorSamples[i]->dispose();
        GetCursorSampleSet(gConfig.walkSpeed[1]);
    }

    // Retail repeats the remobilization; the first call normally leaves the
    // hero mobile, which makes this one return at once.
    if (saveMobile)
        MobilizeCurrHero(0, false, true);

    if (result != -1) {
        gGameCommand = result;
        return true;
    }
    return false;
}

VA(0x0041adb0, 0x25F)
DC_ADDRESS(0x01e86c, 0x30c)
MAC_ADDRESS(0x01bab4, 0x244)
int advManager::MoreTreesNear(type_point point)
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
    rect.top = max(point.y - radius, 0);
    rect.bottom = min(point.y + radius + 1, MAP_HEIGHT);
    rect.left = max(point.x - radius, 0);
    rect.right = min(point.x + radius + 1, MAP_WIDTH);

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
unsigned short advManager::GetRouteArray(int x, int y, int z)
{
    return pRouteArray[(z * MAP_HEIGHT + y) * MAP_WIDTH + x];
}

VA(0x0041b010, 0x27)
DC_ADDRESS(0x01ebb8, 0x3c)
MAC_ADDRESS(0x01bd2c, 0x34)
unsigned short* advManager::GetRouteArrayPtr(int x, int y, int z)
{
    return &pRouteArray[(z * MAP_HEIGHT + y) * MAP_WIDTH + x];
}

VA(0x0041b040, 0x9A)
DC_ADDRESS(0x01ebf4, 0x8c)
MAC_ADDRESS(0x01bd60, 0xa0)
CAdvPopup::CAdvPopup(int winX, int winY, int winWidth, int winHeight,
                     unsigned winType)
    : CHeroWindowEx(winX, winY, winWidth, winHeight, winType)
{
    exitId = MESSAGE_WIDGET;
    exitCodeX = widget::WIDGET_END_DIALOG;
    exitCommand = DIALOG_RETURN_CANCEL;
    m_savedPlayerState = 0;

    if (gbRemoteOn) {
        CNetMsgHandler* netMsgHandler = g_dPlay->GetNetMsgHandler();
        if (netMsgHandler) {
            if (netMsgHandler->IsInPopup())
                m_savedPlayerState = 1;
            netMsgHandler->SetInPopup(1);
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
    if (gbRemoteOn) {
        CNetMsgHandler* netMsgHandler = g_dPlay->GetNetMsgHandler();
        if (netMsgHandler)
            netMsgHandler->SetInPopup(m_savedPlayerState);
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
    gpWindowManager->dialogReturn = exitCommand;
    msg.id = exitId;
    msg.codeX = exitCodeX;
    msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

// E:\gamedcs\advmgr.cpp:11539
// Dreamcast proves the local inventory and statement order; Complete gates
// the network pump on gbRemoteOn: base handler, expired-turn exit,
// CheckHandleNet, abort-message exit.
VA(0x0041b1c0, 0x87)
DC_ADDRESS(0x01ecb4, 0xf4)
MAC_ADDRESS(0x01bf2c, 0x108)  // CAdvPopup vtable 0x63a6a8 slot 9
int CAdvPopup::windowHandler(message& msg)
{
    int ret = CHeroWindowEx::windowHandler(msg);
    if (ret)
        return ret;

    if (g_turnDuration.IsExpired())
        return exitDialog(msg);

    if (gbRemoteOn) {
        bool msgReceived = false;
        CNetMsgHandler* pNetMsgHandler = g_dPlay->GetNetMsgHandler();
        if (pNetMsgHandler)
            pNetMsgHandler->CheckHandleNet(1, &msgReceived);
        if (msgReceived) {
            if (pNetMsgHandler->GetAbortPopupMsg()) {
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
