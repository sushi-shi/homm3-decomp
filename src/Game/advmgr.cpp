#include "era_dwelling_types.h"
#include "era.h"
#include "era_hooks.h"
#include "era_sounds.h"
#include "era_system_options.h"
#include "era_map_drag.h"
#include "era_before_battle.h"
#include "era_creature_bank.h"
#include "era_object_sounds.h"
#include "era_career.h"
#include "era_repairs.h"
#include "era_enhancement.h"
#include "era_mixed.h"
#include "era_gear.h"
#include "era_factions.h"
#include "era_calendar.h"
#include "era_magic.h"
#include "era_landmarks.h"
#include "era_map_names.h"
#include "era_maps.h"
#include "era_input.h"
#include "era_trainer.h"
#include "era_quest_log.h"
#include "era_sites.h"
#include "era_fate.h"
#include "era_wog_text.h"
#include "era_town_marks.h"
#include "era_troops.h"
#include "terrain.h"
#include "text.h"
#include "objnames.h"
#include "includes.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

#include "objecttype.h"
#include "advmgr.h"
#include "adventuremapwindow.h"
#include "mousemgr.h"
#include "bitmap16.h"
#include "csprite.h"
#include "mapcell.h"
#include "hero.h"
#include "town.h"
#include "castle.h"
#include "creaturetype.h"
#include "game.h"
#include "findpath.h"
#include "hdoptions.h"
#include "bitmap816.h"
#include "netmsg.h"
#include "remote.h"
#include "redrawcheck.h"
#include "seerhut.h"
#include "townmgr.h"
#include "tradpost.h"
#include "philai.h"

#include "adventureoptionswindow.h"
#include "advmgr_objects.h"
#include "ai_player.h"
#include "ai_combat.h"
#include "bottomviewsubwindow.h"
#include "button.h"
#include "campaignbrief.h"
#include "creature_bank.h"
#include "creaturegenerator.h"
#include "cursor.h"
#include "exec.h"
#include "global.h"
#include "herospec.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "mainmenu.h"
#include "misc.h"
#include "netgame.h"
#include "prefs.h"
#include "puzzlewindow.h"
#include "questlogwindow.h"
#include "quickherowindow.h"
#include "quickinfowindow.h"
#include "quicktownwindow.h"
#include "recruit.h"
#include "resourcemanager.h"
#include "sample.h"
#include "singleselectionwindow.h"
#include "soundmgr.h"
#include "systemoptionswindow.h"
#include "text_compare.h"
#include "textntry.h"
#include "university_window.h"
#include "viewwrld.h"
#include "widget.h"
#include "window.h"
#include "wingraph.h"
#include "winmgr.h"
#include "messages.h"
#include "Platform/Clock.h"
#include "canvas.h"
#include "armyshortcuts.h"
#include "hdtext.h"
#include "truecolor.h"

// SaveGame appends .CGM or .GM followed by the number of human players.
char suffix[8];

// The graphics cache lists pskill.def twice.
const char* CachedResourceFilenames[] = { "diboxbck.pcx", "dialgbox.def", "iokay.def", "icancel.def", "resource.def", "artifact.def", "spells.def", "crest58.def", "pskill.def", "twcrport.def", "secskill.def", "imrlb.def", "ilckb.def", "heroqvbk.pcx", "ilck22.def", "imrl22.def", "cprsmall.def", "townqvbk.pcx", "itpt.def", "itmtl.def", "itmcl.def", "CrStkPu.pcx", "iViewCr.def", "iViewCr2.def", "resour82.def", "spellScr.def", "pskill.def", "secsk82.def", "imrl82.def", "ilck82.def", "HALLCSTL.def", "HALLRAMP.def", "HALLtowr.def", "HALLINFR.def", "HALLNECR.def", "HALLDUNG.def", "HALLSTRN.def", "HALLFORT.def" };
const char* TerrainFilenames[kNumTerrainTypes] = { "dirttl.def", "sandtl.def", "grastl.def", "snowtl.def", "swmptl.def", "rougtl.def", "subbtl.def", "lavatl.def", "watrtl.def", "rocktl.def" };
// River and road index zero means no overlay.
const char* RiverFilenames[kNumRiverTypes] = { "", "clrrvr.def", "icyrvr.def", "mudrvr.def", "lavrvr.def" };
const char* RoadFilenames[kNumRoadTypes] = { "", "dirtrd.def", "gravrd.def", "cobbrd.def" };
const char* cursorFilenames[kNumHeroClasses] = { "ah00_.def", "ah01_.def", "ah02_.def", "ah03_.def", "ah04_.def", "ah05_.def", "ah06_.def", "ah07_.def", "ah08_.def", "ah09_.def", "ah10_.def", "ah11_.def", "ah12_.def", "ah13_.def", "ah14_.def", "ah15_.def", "ah16_.def", "ah17_.def" };
const char* flagFilenames[kNumPlayers] = { "af00.def", "af01.def", "af02.def", "af03.def", "af04.def", "af05.def", "af06.def", "af07.def" };
// Boat flags are grouped by boat type, then player color.
const char* boatflagFilenames[BOAT_TYPE_COUNT][kNumPlayers] = {
    { "abf01l.def", "abf01g.def", "abf01r.def", "abf01d.def", "abf01b.def", "abf01p.def", "abf01w.def", "abf01k.def" },
    { "abf02l.def", "abf02g.def", "abf02r.def", "abf02d.def", "abf02b.def", "abf02p.def", "abf02w.def", "abf02k.def" },
    { "abf03l.def", "abf03g.def", "abf03r.def", "abf03d.def", "abf03b.def", "abf03p.def", "abf03w.def", "abf03k.def" }
};
const char* boatIconFilenames[BOAT_TYPE_COUNT] = { "ab01_.def", "ab02_.def", "ab03_.def" };
const char* boatFrothFilenames[BOAT_TYPE_COUNT] = { "abm01_.def", "abm02_.def", "abm03_.def" };
static u32 iLastScrollTime = 0;
// Show the cheat and debug notices only once.
i32 gbLastCheaterState = 0;
i32 gbLastDebugState = 0;
i32 iSandAnim = 0;
i32 iCurHourGlassPhase = 0;
// The first frame starts the timer. Subsequent frames fill a rolling sample.
enum ECompleteDrawFps {
    COMPLETE_DRAW_FPS_FRAME_COUNT = 100
};
static i32 g_completeDrawFpsFrame = -1;

// Each neighbor contributes one bit to the shroud sprite index.
//
// All 256 entries follow three rules:
//   - a corner bit counts only when both edge bits beside it are set;
//     otherwise the entry is the one without that corner, which leaves
//     47 shapes.
//   - a shape and its left-right mirror name the same frame of
//     tshre.def; one of the pair adds 100, which DrawShroud draws
//     flipped. A shape that is its own mirror has one unflipped frame.
//   - the one exception to the first rule: an L of two edges and the
//     corner between them, with both corners at the ends of the L also
//     set, takes the frame two further on (14 and 15 instead of 12 and
//     13), in all four turns. These are the eight entries 0x76, 0xb3,
//     0xd9, 0xec, 0xf3, 0xf6, 0xf9 and 0xfc.
// Entry 0xff, every neighbor unseen, is 0: DrawShroud draws a star tile.
static u8 giCloudType[256] = {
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

// The Witch Hut and Tree of Knowledge use rows 12 and 18 of xtrainfo.txt
// when the player already knows what they offer.
const char* gExtraInfoText[WateringHoleInfo + 1];
const char* gCreatureGenerator1Names[ERA_CREATURE_GENERATOR_1_TYPE_COUNT];
const char* gCreatureGenerator4Names[CREATURE_GENERATOR_4_TYPE_COUNT];

// The frame rate is calculated over the last 100 frames.
static i32 g_completeDrawFrameTicks[COMPLETE_DRAW_FPS_FRAME_COUNT];
static char g_frameRateText[100];
static u32 g_lastFrameTicks;

// Unused.
// Two unused vertical limits and the console menu pointer.
class TAdvMenu;
i32 iThisMaxY;
i32 iThisMinY;
TAdvMenu* advMenu;

// Keep these resources alive while their strings are in use.
TTextResource* CreatureGenerator_1_Names;
TTextResource* CreatureGenerator_4_Names;
const TTextResource* ExtraInfoText;

bool InitializeCreatureGeneratorNames()
{
    CreatureGenerator_1_Names = ResourceManager::GetText(
        "crgen1.txt");
    if (CreatureGenerator_1_Names == NULL)
        return false;
    i32 x;
    for (x = 0; x < CREATURE_GENERATOR_1_TYPE_COUNT; x++)
        gCreatureGenerator1Names[x] =
            CreatureGenerator_1_Names->GetText(x);

    static const char* expansion[21]={
        "Portal of Splendor", "Dragon Peaks", "Storm Temple", "Unholy Palace", "Spectral Vault",
        "Cave of Darkness", "Behemoth Tomb", "Chaos Pool", "Spirit Pyre", "Rock Covered Position",
        "Snow Covered Position", "Vast Cavern", "Dream Horse-shoe", "Natural Calamity", "Lost Friary",
        "Snowman", "Sylvan Homestead", "Enchanted Tower", "Howling Hollow", "Hellfire Rift", "Dragon Graveyard"
    };
    // WoG's own file has a row for each of them.
    for (x=0; x<21; ++x)
        gCreatureGenerator1Names[CREATURE_GENERATOR_1_TYPE_COUNT+x]=
            CreatureGenerator_1_Names->GetNumberOfStrings()>CREATURE_GENERATOR_1_TYPE_COUNT+x ?
                CreatureGenerator_1_Names->GetText(CREATURE_GENERATOR_1_TYPE_COUNT+x) : expansion[x];

    CreatureGenerator_4_Names = ResourceManager::GetText(
        "crgen4.txt");
    if (CreatureGenerator_4_Names == NULL)
        return false;
    for (x = 0; x < CREATURE_GENERATOR_4_TYPE_COUNT; x++)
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
    for (i32 x = BuoyInfo; x < WateringHoleInfo + 1; x++)
        gExtraInfoText[x] = ExtraInfoText->GetText(x);
    return true;
}

// Spell effects clip to the view's full columns starting at x = 8. Their
// inclusive right edge, 615 on the 800 x 600 screen, lies beyond the
// visible map's last pixel at 599.
SLimitData advManager::mapLimits()
{
    return SLimitData(ADVENTURE_VIEW_LEFT, ADVENTURE_VIEW_TOP,
                      ADVENTURE_VIEW_LEFT + gScreen.MapUpdateWidth() - 1,
                      gScreen.mapViewBottom - 1);
}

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
        if (!gpGame->ReceiveSaveGame(pMsg->m_fileSize, pMsg->m_fullGameCRC,
                                     pMsg->m_from, true, pMsg->m_isDiff))
            break;
        if (pMsg->m_thisPlayerDead)
            HandleRemoteDeadPlayerExit(pMsg->m_from, true);
        gpAdvManager->LoadRemote(pMsg->m_makeOrig);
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
        giCurPlayer = pMsg->m_gamePos;
        gpCurPlayer = &gpGame->player[giCurPlayer];
        giCurPlayerBit = 1 << giCurPlayer;
        if (!m_inPopup) {
            gpAdvManager->CurrentBottomView = advManager::BVTYPE_NONE;
            gpAdvManager->UpdBottomView(true, true, true);
        }
        if (gpCurPlayer->IsHuman()) {
            chatMan.SystemMsg(
                (*GameText)[GENERAL_TEXT_PLAYER_TURN_ITS_FORMAT],
                gpCurPlayer->get_shown_name());
            g_playerTurn = giCurPlayer;
        }
        break;
    }
    case RS_PLAYER_DROPPED: {
        CPlayerDropMsg* pMsg = static_cast<CPlayerDropMsg*>(pNetMsg);
        if (m_inPopup) {
            i32 playerPos = gpGame->GetGamePosFromDPID(pMsg->m_dpidFrom);
            if (playerPos == g_playerTurn) {
                m_pAbortPopupMsg = pNetMsg;
                return NULL;
            }
        }
        HandlePlayerDrop(pMsg->m_dpid);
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
        gpAdvManager->UpdateScreen();
        break;
    }
    case RS_RESET_VISIBILITY: {
        // Retail bug: receiving Cover of Darkness reveals the area to
        // the visitor's team. The sender hides it from other teams.
        CResetVisibilityMsg* pMsg = static_cast<CResetVisibilityMsg*>(pNetMsg);
        gpGame->SetVisibility(pMsg->m_point.x, pMsg->m_point.y,
                              pMsg->m_point.z, pMsg->m_playerPos,
                              pMsg->m_range, false);
        gpAdvManager->UpdateRadar(true, true, false, false, false);
        gpAdvManager->CompleteDraw(false);
        gpAdvManager->UpdateScreen();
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
            (*GameText)[GENERAL_TEXT_SINGLE_RESOURCE_REQUEST_FORMAT],
            gpGame->player[pMsg->m_greedyGuy].get_shown_name(),
            gResourceNames[pMsg->m_resource]);
    } else {
        msg = format_string(
            (*GameText)[GENERAL_TEXT_SINGLE_RESOURCE_REQUEST_FORMAT],
            gColors[pMsg->m_greedyGuy],
            gResourceNames[pMsg->m_resource]);
    }

    std::vector<type_dialog_resource> list;
    type_dialog_resource resource;
    resource.resource = EGameResource(pMsg->m_resource);
    resource.qualifier = 0;
    list.push_back(resource);
    extended_dialog(msg.c_str(), list, DIALOG_CENTER, DIALOG_CENTER, DIALOG_TIMEOUT_MS);
    list.clear();
}

void CAdvMgrNetMsgHandler::HandleGiftMsg(CNetMsg* pNetMsg)
{
    CGiftMsg* pMsg = static_cast<CGiftMsg*>(pNetMsg);
    std::string msg;
    if (gpGame->player[pMsg->m_niceGuy].IsHuman()) {
        msg = format_string(
            (*GameText)[GENERAL_TEXT_GIFT_RECEIVED_FORMAT],
            gpGame->player[pMsg->m_niceGuy].get_shown_name());
    } else {
        msg = format_string(
            (*GameText)[GENERAL_TEXT_GIFT_RECEIVED_FORMAT],
            gColors[pMsg->m_niceGuy]);
    }

    std::vector<type_dialog_resource> list;
    type_dialog_resource resource;
    resource.resource = EGameResource(pMsg->m_resource);
    resource.qualifier = pMsg->m_qty;
    list.push_back(resource);
    extended_dialog(msg.c_str(), list, DIALOG_CENTER, DIALOG_CENTER, DIALOG_TIMEOUT_MS);
    list.clear();

    playerData* player = gpGame->GetLocalPlayer();
    if (player) {
        player->resources[pMsg->m_resource] += pMsg->m_qty;
        gpAdvManager->advWindow->UpdateResourceDisplay(!m_inPopup, true);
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

// Slot zero means no river or road. Only the other slots hold sprites.
advManager::advManager()
    : loopedSample(max_environment_sounds, static_cast<sample*>(NULL))
{
    i32 i;
    i32 j;

    radarIcons = NULL;
    map_origin = type_point(0, 0, 0);
    last_map_hover = NO_MAP_LOCATION;
    scrollX = 0;
    scrollY = 0;
    m_mapDrag.active = false;
    m_spaceReleased = false;
    m_spaceTaken = false;
    m_drawMapGrid = false;
    m_bottomArmySlot = NO_ARMY_SLOT;
    m_mapChecked = false;
    animFrame = 0;
    animCtr = 0;
    flagFrame = 0;
    advCommand = ADV_COMMAND_NONE;
    cursorVisible = false;
    DebugShowFPS = false;
    DebugViewAll = false;
    // No terrain yet, so the first terrain the map shows starts its music.
    // The original left this unset, and a leftover value equal to the first
    // terrain kept that terrain silent.
    lastTerrain = eTerrainNone;
    bHeroMoving = false;

    for (i = 0; i < kNumTerrainTypes; i++) {
        groundTileset[i] = NULL;
        cursorSamples[i] = NULL;
    }
    for (i = 1; i < kNumRiverTypes; i++)
        riverTileset[i] = NULL;
    for (i = 1; i < kNumRoadTypes; i++)
        roadTileset[i] = NULL;
    borderTileset = NULL;
    arrowTileset = NULL;
    gemIcons[0] = NULL;
    gemIcons[1] = NULL;
    gemIcons[2] = NULL;
    gemIcons[3] = NULL;
    starTileset = NULL;
    cloudIcons = NULL;
    for (i = 0; i < kNumHeroClasses; i++)
        cursorIcons[i] = NULL;
    for (i = 0; i < BOAT_TYPE_COUNT; i++) {
        boatIcons[i] = NULL;
        boatFrothIcons[i] = NULL;
    }
    for (i = 0; i < kNumPlayers; i++)
        flagIcons[i] = NULL;
    for (i = 0; i < BOAT_TYPE_COUNT; i++) {
        for (j = 0; j < kNumPlayers; j++)
            boatFlagIcons[i][j] = NULL;
    }
    // Redundant.
    // radarIcons was already cleared above.
    radarIcons = NULL;
    radarFrameRow = NULL;
    radarFrameColumn = NULL;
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

// Reversing the extension distinguishes DEF sprites from bitmaps.
// Both share the same list of cached graphics.
i32 advManager::Open(i32 newPriority)
{
    i32 i;

    CurrentBottomView = BVTYPE_NONE;
    bHeroLogoShowing = 0;
    bShowIt = 0;

    if (pRouteArray == NULL) {
        pRouteArray = new u16[MAP_HEIGHT * MAP_WIDTH
                                        * gpGame->GetNumMapLevels()];
        // Retail bug: the route buffer is cleared before the allocation check.
        memset(pRouteArray, 0,
               MAP_HEIGHT * MAP_WIDTH * gpGame->GetNumMapLevels()
                   * sizeof(u16));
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

    const u32 numCachedResources =
        sizeof(CachedResourceFilenames) / sizeof(CachedResourceFilenames[0]);
    CachedGraphics.reserve(numCachedResources);
    for (i = 0; i < numCachedResources; i++) {
        char reversed[16];
        strcpy(reversed, CachedResourceFilenames[i]);
        std::reverse(reversed, reversed + strlen(reversed));
        if (compareIgnoringCase(reversed, "fed", 3) == 0) {
            CSprite* sprite = ResourceManager::GetSprite(CachedResourceFilenames[i]);
            CachedGraphics.push_back(sprite);
        } else {
            Bitmap816* bitmap = ResourceManager::GetBitmap816(CachedResourceFilenames[i]);
            CachedGraphics.push_back(bitmap);
        }
        if (i == numCachedResources / 2)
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
    const i32 numCursorIcons = sizeof(cursorFilenames) / sizeof(cursorFilenames[0]);
    for (i = 0; i < numCursorIcons; i++) {
        cursorIcons[i] = ResourceManager::GetSprite(cursorFilenames[i]);
        if (i == numCursorIcons / 2)
            IncProgressBar(true);
    }
    IncProgressBar(true);
    for (i = 0; i < BOAT_TYPE_COUNT; i++) {
        boatIcons[i] = ResourceManager::GetSprite(boatIconFilenames[i]);
        boatFrothIcons[i] = ResourceManager::GetSprite(boatFrothFilenames[i]);
        for (i32 j = 0; j < kNumPlayers; j++)
            boatFlagIcons[i][j] =
                ResourceManager::GetSprite(boatflagFilenames[i][j]);
    }
    IncProgressBar(true);
    for (i = 0; i < kNumPlayers; i++)
        flagIcons[i] = ResourceManager::GetSprite(flagFilenames[i]);
    radarIcons =
        ResourceManager::GetSprite("radar.def");
    if (HasInterfaceArt("radar_h.pcx") && HasInterfaceArt("radar_v.pcx")) {
        radarFrameRow = ResourceManager::GetBitmap816("radar_h.pcx");
        radarFrameColumn = ResourceManager::GetBitmap816("radar_v.pcx");
    }

    loopedSample.assign(Era::loopSoundCount(), static_cast<sample*>(NULL));
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        soundArray[i].soundId = invalid_sound;
        soundArray[i].priority = SOUND_PRIORITY_UNSET;
        touchedSounds = 0;
    }
    GetCursorSampleSet(gConfig.walkSpeed[1]);

    if (!gpCurPlayer->IsLocalHuman()) {
        gpGame->TurnOnAIMusic();
        SetNoDialogMenus(0);
    } else {
        SetNoDialogMenus(1);
    }
    glTimers[GLOBAL_ANIMATION_TIMER_SLOT] =
        GameTime::Get() + ADVENTURE_ANIMATION_INTERVAL;
    bShowIt = gpCurPlayer->IsLocalHuman();

    // Redundant. No operation reads that state before the original player is
    // restored.
    i32 iSavePlayer = giCurPlayer;
    i32 bSaveShowIt = bShowIt;

    giCurPlayer = giCurWatchPlayer;
    gpCurPlayer = &gpGame->player[giCurPlayer];
    bShowIt = 1;

    giCurPlayer = iSavePlayer;
    bShowIt = bSaveShowIt;
    gpCurPlayer = &gpGame->player[giCurPlayer];
    ShowProgressBar();
    // The map fades in from the loading screen on every screen size.
    gpWindowManager->FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, true,
                                FADE_ON_ANY_SCREEN);

    ForceNewHover();
    if (!gpCurPlayer->IsLocalHuman())
        gpGame->ShowComputerScreen();

    if (iMPNetProtocol == MP_HOTSEAT) {
        gbBlackoutPlayer = 1;
        bShowIt = 1;
    }
    CurrentBottomView = BVTYPE_NONE;
    OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
    gpSoundManager->AdjustSoundVolumes();
    gpGame->ResetAllPlayerVisibility();
    SetInitialMapOrigin();
    RedrawAdvScreen();

    // The Chinese debug build keeps the menus selected by InitVars.
#ifndef _DEBUG
    if (gpGame->IsMultiplayer()) {
        gDefaultMenu = platform::loadMenu(MENU_ADVENTURE);
        gCombatMenu = platform::loadMenu(MENU_COMBAT);
    } else if (gbCheatMenus != 0) {
        gDefaultMenu = platform::loadMenu(MENU_ADVENTURE_CHEATS);
        gCombatMenu = platform::loadMenu(MENU_COMBAT_CHEATS);
    }
#endif
    KBChangeMenu(gDefaultMenu);

    if (iMPNetProtocol == MP_HOTSEAT) {
        gbBlackoutPlayer = 1;
        bShowIt = gpCurPlayer->IsLocalHuman();
        char sText[256];
        sprintf(sText, (*GameText)[GENERAL_TEXT_PLAYER_TURN_FORMAT], gpCurPlayer->GetName());
        gpWindowManager->isWaitingForFadeIn = false;
        // Retail bug: this stops the music of the map, and nothing starts
        // it again here. The first player's first turn stays silent until
        // the hero moves or a window is closed.
        gpGame->WaitForPlayer(sText, giCurPlayer);
        RedrawAdvScreen();
        OverrideBottomView(BVTYPE_NEW_TURN, BOTTOM_VIEW_DEFAULT_TIME);
    }
    if (iMPNetProtocol != MP_HOTSEAT)
        gpWindowManager->FadeScreen(FADE_FROM_BLACK, DEFAULT_FADE_SPEED,
                                    false, FADE_ON_ANY_SCREEN);

    advWindow->UpdateResourceDisplay(true, true);
    id = 0x400;
    priority = newPriority;
    status = STATUS_ACTIVE;
    strcpy(cMgrName,
           "advManager");
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    if (pDPlay) {
        pNetMsgHandler = new CAdvMgrNetMsgHandler();
        pDPlay->SetNetMsgHandler(pNetMsgHandler);
    }
    // The HD edition selects only a hero in the list. The game trusts the
    // first slot alone, which can still name a hero the player no longer
    // has, for example in another player's stale copy of the list.
    if (gpCurPlayer && gpCurPlayer->heroes[0] != eHeroNone
        && (!gHDOptions.active || gpCurPlayer->numHeroes > 0))
        SetHeroContext(gpCurPlayer->heroes[0]);
    // With HD+ the debug menu's View All ends with the game it was chosen
    // in. The original keeps it for every later game.
    if (gHDOptions.hdPlus)
        DebugViewAll = false;
    return 0;
}

// With enough free memory the game keeps the cached graphics.
//
// Retail bug: closing the map and changing system options both release
// only the terrain sounds. The flying sample at index 10 stays loaded.
void advManager::Close()
{
    i32 i;
    ClearBottomView();
    if (bEnteringTown == 0) {
        gpSoundManager->SwitchAmbientMusic(AMBIENT_MUSIC_NONE);
        gpSoundManager->StopAllSamples(STOP_MUSIC_TOO);
    } else {
        gpSoundManager->StopAllSamples(KEEP_MUSIC);
    }

    if (gAdvDisposeLevel <= ADV_RELEASE_GRAPHICS) {
        ResourceManager::Dispose(radarIcons);
        radarIcons = NULL;
        ResourceManager::Dispose(radarFrameRow);
        radarFrameRow = NULL;
        ResourceManager::Dispose(radarFrameColumn);
        radarFrameColumn = NULL;
        ResourceManager::Dispose(cloudIcons);
        cloudIcons = NULL;
        const i32 numCursorIcons = sizeof(cursorIcons) / sizeof(cursorIcons[0]);
        for (i = 0; i < numCursorIcons; i++) {
            ResourceManager::Dispose(cursorIcons[i]);
            cursorIcons[i] = NULL;
        }
        Era::releaseMapHeroes();
        for (i = 0; i < CachedGraphics.size(); i++)
            ResourceManager::Dispose(CachedGraphics[i]);
        CachedGraphics.clear();
        monAttackSprites->Dispose();
        monAttackSprites = NULL;
        for (i = 0; i < BOAT_TYPE_COUNT; i++) {
            ResourceManager::Dispose(boatIcons[i]);
            boatIcons[i] = NULL;
            ResourceManager::Dispose(boatFrothIcons[i]);
            boatFrothIcons[i] = NULL;
            for (i32 j = 0; j < kNumPlayers; j++) {
                ResourceManager::Dispose(boatFlagIcons[i][j]);
                boatFlagIcons[i][j] = NULL;
            }
        }
        for (i = 0; i < kNumPlayers; i++) {
            ResourceManager::Dispose(flagIcons[i]);
            flagIcons[i] = NULL;
        }
    }

    for (i = 0; i < i32(loopedSample.size()); i++) {
        if (loopedSample[i]) {
            ResourceManager::Dispose(loopedSample[i]);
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
        ResourceManager::Dispose(cursorSamples[i]);
        cursorSamples[i] = NULL;
    }

    gpWindowManager->RemoveWindow(advWindow);
    delete advWindow;
    advWindow = NULL;
    if (pRouteArray)
        delete[] pRouteArray;
    pRouteArray = NULL;
    status = STATUS_INACTIVE;
    if (pNetMsgHandler) {
        delete pNetMsgHandler;
        pNetMsgHandler = NULL;
    }
}

// Retail bug: the right edge uses the widget's y coordinate. This works
// because the map starts at (8, 8).
i32 advManager::InMapArea(i32 x, i32 y)
{
    const widget* map_widget = advWindow->MapWidget;
    return x >= map_widget->x && x < map_widget->y + map_widget->width
        && y >= map_widget->y && y < map_widget->y + map_widget->height;
}

// horse00.wav through horse09.wav follow terrain order. Flying uses horse10.wav.
void advManager::GetCursorSampleSet(i32 walkSpeed)
{
    for (i32 i = 0; i <= CURSOR_FLIGHT_SAMPLE; i++) {
        sprintf(gText,
                "horse%02d.wav",
                i);
        cursorSamples[i] = ResourceManager::GetSample(gText);
    }
}

type_point advManager::get_mouse_map_point() const
{
    return type_point(map_origin.x + lastHoverX,
                      map_origin.y + lastHoverY,
                      map_origin.z);
}

// Move and Walk Route share the path walker. Move sets a new target.
NewmapCell* advManager::DoAdvCommand(type_point& trigger_point)
{
    hero* curr;
    town* newTown;
    NewmapCell* eventCell = NULL;
    message msg;
    i32 bSaveShowRoute;
    trigger_point.x = -1;
    if (gpCurPlayer->currHero == eHeroNone)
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
        if (curr->targetX == NO_HERO_TARGET || curr->targetY == NO_HERO_TARGET)
            break;

        // Retail bug: the sound starts before the route is known. With Fly or
        // Water Walk and too few points for one step the route is empty, and
        // nothing stops the looping sound.
        {
            sample* sample_to_play =
                cursorSamples[GetCell(curr->get_location())->GroundSet];
            if (curr->IsFlying(false))
                sample_to_play = cursorSamples[CURSOR_FLIGHT_SAMPLE];
            sample_to_play->memSample.memLooping = MILES_LOOP_FOREVER;
            hWalkSample = gpSoundManager->MemorySample(sample_to_play);
        }

        SeedTo(curr->get_target());

        gpSearchArray->BuildPath(
            curr,
            (curr->IsFlying(false) || curr->CanWalkOnWater(false))
                ? curr->currMobility
                : PATH_UNLIMITED_MOBILITY);

        curr->IsSleeping = 0;
        advWindow->SetSleepImage(0);

        if (gpSearchArray->get_path_steps() > 0) {
            bSaveShowRoute = bShowRoute;
            MobilizeCurrHero(DURING_HERO_MOVE, false, false);
            if (gConfig.ShowRoute || bSaveShowRoute) {
                ShowRoute(1, 0, 1);
            } else if (bShowRoute && advCommand != ADV_COMMAND_WALK_ROUTE) {
                HideRoute(1, 0, 1);
            }

            TBattleSaver::WalkOrdered();
            gpMouseManager->HidePointer();
            gpInputManager->Flush();

            i32 i;
            i32 bNoMove;
            i32 bFoughtBattle;
            bool bBreak = false;
            Era::Walk walk;
            for (i = gpSearchArray->get_path_steps() - 1; i >= 0; i--) {
                eventCell = MoveHero(gpSearchArray->get_map_step(i),
                                     i == 0, trigger_point, &bNoMove, false,
                                     &bFoughtBattle, false);
                advWindow->UpdateHeroLocator(CURRENT_HERO_LOCATOR);
                if (eventCell)
                    break;
                if (bNoMove || bFoughtBattle || gbHitEvent)
                    break;

                // Retail bug: a flight broken off here skips the checks of a
                // last step. The hero can stop on the entrance of a mine
                // without taking it, or beside a monster without a fight.
                if (!curr->IsFlying(true) && !curr->CanWalkOnWater(true)) {
                    // Between two steps at 60 frames a second there is no
                    // time to wait for input.
                    TNoIdleWait awake(gHDOptions.higherFps != HIGHER_FPS_OFF);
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
            Reseed();
            if ((i <= 0 && curr->mapX == curr->targetX && curr->mapY == curr->targetY)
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
                Reseed();
            }

            ForceNewHover();
            gpMouseManager->ShowPointer(true);
            gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);

            CheckDimHero();
        }
        break;

    case ADV_COMMAND_VIEW_OBSCURED_TOWN:
        DemobilizeCurrHero();
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        newTown = curr->get_obscured_town();
        newTown->View(0);
        eventCell = NULL;
        break;

    case ADV_COMMAND_VIEW_TOWN:
        if (gpCurPlayer->IsLocalHuman())
            DemobilizeCurrHero();
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        {
            playerData* localPlayer = gpGame->GetLocalPlayer();
            if (localPlayer && localPlayer->currTown != NO_TOWN_ID) {
                town* currTown = gpGame->GetTown(localPlayer->currTown);
                // Never read.
                // The town view clears the result before anyone reads it.
                eventCell = GetCell(currTown->get_location());
                currTown->View(0);
                eventCell = NULL;
            }
        }
        break;

    case ADV_COMMAND_VIEW_HERO: {
        playerData* localPlayer = gpGame->GetLocalPlayer();
        if (localPlayer && localPlayer->currHero != eHeroNone) {
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            if (gbLowMemory)
                SetEnvironmentOrigin(type_point(-1, -1, 0), 1);
            TrimLoopingSounds(0);
            HeroView(localPlayer->currHero, 0, 0, false);
            Era::refreshRoute();
            if (gbLowMemory)
                SetEnvironmentOrigin(get_map_center(), 1);
            if (gbRemoteOn && pDPlay) {
                CNetMsgHandler* pNetMsgHandler = pDPlay->GetNetMsgHandler();
                if (pNetMsgHandler)
                    pNetMsgHandler->SetInPopup(false);
            }
            RedrawAdvScreen();
        }
        break;
    }

    case ADV_COMMAND_SELECT_HERO: {
        SetHeroContext(GetCell(get_mouse_map_point())->GetHeroId(),
                       BETWEEN_HERO_MOVES, !gpCurPlayer->IsLocalHuman());
        break;
    }

    case ADV_COMMAND_SELECT_TOWN: {
        SetTownContext(GetCell(get_mouse_map_point())->extraInfo,
                       !gpCurPlayer->IsLocalHuman());
        break;
    }

    case ADV_COMMAND_SHIPYARD: {
        gpMouseManager->ShowPointer(false);
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        // Retail bug: the old route search is kept, and there the berth is
        // still empty water. The hero cannot board the new boat until
        // something else starts a new search.
        DoEventShipyard(GetCell(get_mouse_map_point()), get_mouse_map_point(),
                        gpCurPlayer->IsLocalHuman());
        UpdateRadar(true, true, false, false, false);
        CompleteDraw(false);
        UpdateScreen();
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
        break;
    }
    }

    advCommand = ADV_COMMAND_NONE;
    lastHoverX = lastHoverY = -1;
    return eventCell;
}

i32 advManager::Main(message& msg)
{
    if (status == STATUS_SUSPENDED)
        return 0;

    if (gHDOptions.active && HandleMapPointer(msg))
        return 0;

    // HD: Space acts when released.
    if (gHDOptions.active && msg.id == MESSAGE_KEY_UP
        && msg.codeX == KEYCODE_SPACE
        && (HDAdventureScreenExtensions(gScreen.height)
            & (HD_ADVENTURE_CONTROLS | HD_ADVENTURE_TALL_PANEL))) {
        m_spaceReleased = true;
        msg.id = MESSAGE_KEY_DOWN;
        const i32 result = Main(msg);
        m_spaceReleased = false;
        return result;
    }

    if (gbGameOver) {
        msg.id = MESSAGE_EXECUTIVE;
        msg.codeX = EXECUTIVE_COMMAND_TERMINATE_LOOP;
        return MESSAGE_DISPATCH_FORWARD;
    }

    if (g_turnDuration.IsExpired()) {
        NormalDialogTimeOut((*GameText)[GENERAL_TEXT_TURN_TIME_EXPIRED],
                            NORMAL_DIALOG_DEFAULT, DIALOG_TIMEOUT_MS);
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
                giCurWatchPlayerBit = ALL_PLAYERS_MASK;
        }
        gpGame->NextPlayer();
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (gpCurPlayer->IsLocalHuman())
        Era::tellFailures();

    if (Era::mapHints() && advWindow && advWindow->chatEdit &&
        map && Era::changePathHint(msg, advWindow->chatEdit->focus, last_map_hover))
        SetRolloverText(GetCell(last_map_hover), lastHoverX, lastHoverY);

    // ERA's MainWndProc (Triggers.pas) drops keys claimed by a script
    // before they reach the map. At a screen edge, TrainerX's F6 must
    // therefore scroll only on release (trainer.erm 4421).
    bool quickLoad = false;
    if ((msg.id == MESSAGE_KEY_DOWN || msg.id == MESSAGE_KEY_UP) &&
        !advWindow->chatEdit->focus && gpCurPlayer) {
        // For the rules HD's Space is still the release that it was. Where
        // a rule took the press, the release does nothing.
        message key = msg;
        if (m_spaceReleased)
            key.id = MESSAGE_KEY_UP;
        const bool pressTaken = m_spaceReleased && m_spaceTaken;
        const bool taken = Era::screenInput(Era::AdventureScreen, key, gpGame->GetCurrHero(),
                                            &last_map_hover, &quickLoad);
        if (key.codeX == KEYCODE_SPACE)
            m_spaceTaken = taken && key.id == MESSAGE_KEY_DOWN;
        if (pressTaken || (taken && !quickLoad))
            return MESSAGE_DISPATCH_CONSUME;
    }

    Era::dragMap(msg);
    if (gbForegroundApp && !Era::draggingMap()) {
        // Quest dialog.era hooks the call at 0x40883A. An edge scroll
        // applies to the new view on the same turn through Main.
        Era::showChosenQuest();
        CheckScreenScroll();
    }

    if (!gbNoSound && gConfig.musicOn && giForceSwitchMusic
        && GameTime::ElapsedSince(giForceSwitchMusic) > 6000) {
        giForceSwitchMusic = 0;
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);

        SetEnvironmentOrigin(get_map_center(), 1);
    }

    i32 iReturn = MESSAGE_DISPATCH_CONSUME;
    bool exitFlag = false;
    NewmapCell* eventCell = NULL;
    type_point trigger_point;

    if (msg.id != MESSAGE_NONE) {
        if (quickLoad || (msg.id == MESSAGE_WIDGET && !advWindow->chatEdit->focus && gpCurPlayer &&
            Era::screenInput(Era::AdventureScreen, msg, gpGame->GetCurrHero(), &last_map_hover, &quickLoad))) {
            if (!quickLoad)
                return MESSAGE_DISPATCH_CONSUME;
            exitFlag=true;
            gGameCommand=TMainMenu::LOAD_GAME_ID;
        } else switch (msg.id) {
        case MESSAGE_WIDGET:
            switch (msg.codeX) {
            case widget::WIDGET_DESELECT:
                if (!(msg.qualifier & MESSAGE_MODIFIER_RIGHT))
                    iReturn = ProcessDeSelect(msg, exitFlag, trigger_point,
                                             eventCell);
                break;

            case widget::WIDGET_SELECT:
                if (gpCurPlayer->IsLocalHuman() && gpGame->GetCurrHeroId() >= 0)
                    Era::noteStride(gpGame->GetCurrHero());
                iReturn = ProcessSelect(msg, trigger_point, eventCell);
                break;

            case widget::WIDGET_RIGHT_SELECT:
                if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
                    // The movement and mana bars.
                    if (advWindow->HeroSlotOf(msg.codeY, true) >= 0 &&
                        advWindow->HeroSlotOf(msg.codeY) < 0 &&
                        Era::itemPopup(Era::AdventureScreen, msg.codeY, NULL))
                        return MESSAGE_DISPATCH_CONSUME;
                    if (!advWindow->ProcessRightSelect(msg))
                        iReturn = ProcessSelect(msg, trigger_point,
                                               eventCell);
                }
                break;
            }
            break;

        case MESSAGE_MOUSE_MOVE:
            iReturn = ProcessHover(msg.mouseX, msg.mouseY);
            break;

        case MESSAGE_MOUSE_WHEEL:
            ScrollListsWithWheel(msg);
            break;

        case MESSAGE_KEY_DOWN:
            // HD: Escape does not offer to leave a network game.
            if (gHDOptions.active && gbRemoteOn
                && msg.codeX == KEYCODE_ESCAPE)
                break;
            iReturn = ProcessKeyPress(msg, exitFlag, trigger_point,
                                     eventCell);
            if (gHDOptions.active)
                ProcessHDKey(msg, iReturn != 0);
            break;
        }
    } else {
        if (GameTime::IsPast(glTimers[GLOBAL_ANIMATION_TIMER_SLOT])) {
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

// Debug only.
// Log each hero's location on the surface.
#ifdef _DEBUG
// Never called.
void LogHeroLocations()
{
    type_point point;
    point.z = 0;
    NewmapCell* cell;
    for (i32 x = 0; x < MAP_WIDTH; x++) {
        for (i32 y = 0; y < MAP_HEIGHT; y++) {
            point.x = x;
            point.y = y;
            cell = gpGame->get_cell(point);
            if (cell->type == HERO)
                logFile.Log("Hero found at [%d,%d,%d]", point.x, point.y,
                            point.z);
        }
    }
}
#endif

bool SaveGame(bool bCampaignWinMode);

// The keypad selects a direction. With Ctrl held it scrolls the map.
// Otherwise the movement check follows the switch.
i32 advManager::ProcessKeyPress(const message& msg, bool& exitFlag, type_point& trigger_point, NewmapCell*& peventCell)
{
    EMapDirection iMoveDir = MAP_DIRECTION_NONE;
    if (advWindow->chatEdit->focus)
        return 0;

    playerData* player = gpGame->GetLocalPlayer();
    bool waitingPlayer = !gpCurPlayer->IsLocalHuman();
    hero* currHero;
    if (player->currHero != eHeroNone)
        currHero = gpGame->GetHero(player->currHero);
    else
        currHero = NULL;

    switch (msg.codeX) {
    case KEYCODE_SPACE:
        // HD: Space visits when it is released, so a held key does not
        // repeat (advManager::Main turns the release into this press).
        if (gHDOptions.active && !m_spaceReleased)
            break;
        if (currHero && !waitingPlayer) {
            if (Era::blockVisit(*currHero))
                break;
            if (!bCurHeroMobile) {
                HideRoute(1, 0, 1);
                SetHeroContext(player->currHero,
                               BETWEEN_HERO_MOVES, waitingPlayer);
            }

            NewmapCell* standingOn = GetCell(currHero->get_location());
            if (standingOn->is_trigger && standingOn->type != ANCHOR_POINT)
                DoEvent(standingOn, currHero->get_location());
        }
        break;

    case KEYCODE_UP:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(MAP_DIRECTION_NORTH, 0);
        } else {
            iMoveDir = MAP_DIRECTION_NORTH;
        }
        break;

    case KEYCODE_KP_9:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(MAP_DIRECTION_NORTHEAST, 0);
        } else {
            iMoveDir = MAP_DIRECTION_NORTHEAST;
        }
        break;

    case KEYCODE_RIGHT:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(MAP_DIRECTION_EAST, 0);
        } else {
            iMoveDir = MAP_DIRECTION_EAST;
        }
        break;

    case KEYCODE_KP_3:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(MAP_DIRECTION_SOUTHEAST, 0);
        } else {
            iMoveDir = MAP_DIRECTION_SOUTHEAST;
        }
        break;

    case KEYCODE_DOWN:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(MAP_DIRECTION_SOUTH, 0);
        } else {
            iMoveDir = MAP_DIRECTION_SOUTH;
        }
        break;

    case KEYCODE_KP_1:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(MAP_DIRECTION_SOUTHWEST, 0);
        } else {
            iMoveDir = MAP_DIRECTION_SOUTHWEST;
        }
        break;

    case KEYCODE_LEFT:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(MAP_DIRECTION_WEST, 0);
        } else {
            iMoveDir = MAP_DIRECTION_WEST;
        }
        break;

    case KEYCODE_KP_7:
        if (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS) {
            ScreenScroll(MAP_DIRECTION_NORTHWEST, 0);
        } else {
            iMoveDir = MAP_DIRECTION_NORTHWEST;
        }
        break;

    case KEYCODE_D:
        if (!waitingPlayer && gpGame->GetCurrHero())
            ProcessSearch(-1, -1, -1);
        break;

    case KEYCODE_P:
        ViewPuzzle();
        break;

    case KEYCODE_V:
        ViewWorld(0, eMasteryNone);
        break;

    case KEYCODE_N:
        if (!gpGame->IsMultiplayer()) {
            NormalDialog((*GameText)[GENERAL_TEXT_RESTART_GAME_PROMPT], NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                exitFlag = true;
                gGameCommand = TMainMenu::NEW_GAME_ID;
            }
        }
        break;

    case KEYCODE_L:
        if (!gpGame->IsMultiplayer()) {
            NormalDialog((*GameText)[GENERAL_TEXT_LOAD_GAME_PROMPT], NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                exitFlag = true;
                gGameCommand = TMainMenu::LOAD_GAME_ID;
            }
        }
        break;

    case KEYCODE_ESCAPE:
        VideoPause();
        NormalDialog((*GameText)[GENERAL_TEXT_QUIT_PROMPT], NORMAL_DIALOG_YESNO);
        VideoResume();
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
            exitFlag = true;
            gGameCommand = TMainMenu::MAIN_MENU_ID;
        }
        break;

    case KEYCODE_S:
        SaveGame(false);
        break;

    case KEYCODE_I:
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        gpGame->ShowScenInfo();
        if (gpWindowManager->dialogReturn == TCampaignBrief::RESTART_ID) {
            NormalDialog((*GameText)[GENERAL_TEXT_RESTART_GAME_PROMPT], NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                break;
            gGameCommand = TMainMenu::RESTART_ID;
            exitFlag = true;
        }
        break;

    case KEYCODE_T: {
        i32 townId = player->NextTown();
        if (townId != NO_TOWN_ID) {
            if (!waitingPlayer)
                HideRoute(1, 0, 1);
            SetTownContext(townId, waitingPlayer);
        }
        break;
    }

    case KEYCODE_ENTER:
        if (player->currTown != NO_TOWN_ID) {
            advCommand = ADV_COMMAND_VIEW_TOWN;
            DoAdvCommand(trigger_point);
        } else if (player->currHero != eHeroNone) {
            if (bCurHeroMobile) {
                advCommand = ADV_COMMAND_VIEW_HERO;
                DoAdvCommand(trigger_point);
            } else {
                if (!waitingPlayer)
                    HideRoute(1, 0, 1);
                SetHeroContext(player->currHero,
                               BETWEEN_HERO_MOVES, waitingPlayer);
            }
        }
        break;

    default:
        break;
    }
    if (iMoveDir != MAP_DIRECTION_NONE && !waitingPlayer
        && gpGame->GetCurrHeroId() != eHeroNone) {
        hero* const curr_hero = gpGame->GetCurrHero();
        if (ValidMove(gpGame->GetCurrHero(), iMoveDir, 0, true)) {
            i32 bNoMove;
            i32 bFoughtBattle;
            type_point trigger_point;
            Era::Walk walk;

            HideRoute(1, 1, 1);

            gpMouseManager->HidePointer();
            curr_hero->targetX = curr_hero->mapX + normalDirTable[iMoveDir].m_x;
            curr_hero->targetY = curr_hero->mapY + normalDirTable[iMoveDir].m_y;
            curr_hero->targetZ = curr_hero->mapZ;

            // Retail bug: a step onto another terrain ends with the looping
            // sound of that terrain. Without an event nothing stops it here.
            peventCell = MoveHero(iMoveDir, true, trigger_point, &bNoMove, false,
                                   &bFoughtBattle, false);
            advWindow->UpdateHeroLocator(CURRENT_HERO_LOCATOR);
            gpMouseManager->ShowPointer(true);
            gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);

            // "game bug fixes extended.dll" (0x408FF2): the hero stands still after
            // each step that a key asks for.
            if (Era::plugins())
                StopCursor(true);
            if (peventCell) {
                StopCursor(true);
                DoEvent(peventCell, trigger_point);
                peventCell = NULL;
            }
            Reseed();

            ForceNewHover();
            UpdBottomView(true, true, true);

            CheckDimHero();
        }
    }
    return 1;
}

// Two entries of a hero or town list trade places.
template <class T>
static void swap_list_entries(T* list, i32 first, i32 second)
{
    const T kept = list[first];
    list[first] = list[second];
    list[second] = kept;
}

// Two rows of the hero or town list trade places. A rule can have put the
// list in an order of its own, apart from the player's array.
static void swap_list_rows(playerData& player, bool towns, i32 first, i32 second)
{
    if (!Era::plugins()) {
        if (towns)
            swap_list_entries(player.towns, first, second);
        else
            swap_list_entries(player.heroes, first, second);
        return;
    }
    const i32 one = towns ? Era::listedTown(&player, first)
                          : i32(Era::listedHero(&player, first));
    const i32 other = towns ? Era::listedTown(&player, second)
                            : i32(Era::listedHero(&player, second));
    Era::moveLocator(player.color, towns, one, second + 1);
    Era::moveLocator(player.color, towns, other, first + 1);
}

// Bottom view widgets share their right-click help.
i32 advManager::ProcessSelect(const message& msg, type_point& trigger_point, NewmapCell*& peventCell)
{
    playerData* thisPlayer = gpGame->GetLocalPlayer();
    bool waitingPlayer = !gpCurPlayer->IsLocalHuman();

    // HD: the status panel's army; a click anywhere else drops the mark.
    const bool onPanel = msg.codeY >= BOTTOM_VIEW_ID_FIRST
        && msg.codeY <= BOTTOM_VIEW_ID_LAST;
    if (gHDOptions.active && onPanel
        && ClickBottomArmy(msg, (msg.qualifier & MESSAGE_MODIFIER_RIGHT) != 0))
        return MESSAGE_DISPATCH_CONSUME;
    if (gHDOptions.active && !onPanel && m_bottomArmySlot >= 0)
        MarkBottomArmySlot(NO_ARMY_SLOT);

    const i32 heroSlot = advWindow->HeroSlotOf(msg.codeY);
    const i32 townSlot = advWindow->TownSlotOf(msg.codeY);
    const i32 noEntry = -1;
    const i32 firstEntry = 0;
    if (heroSlot >= 0) {
        const i32 pos = advWindow->topHero + heroSlot;
        const THeroID hero_id = Era::listedHero(thisPlayer, pos);
        if (pos >= thisPlayer->numHeroes) {
            // An empty row.
        } else if (gHDOptions.active && KeyHeld(platform::keyAlt)) {
            // HD: Alt and a click trade places with the first hero.
            swap_list_rows(*thisPlayer, false, pos, firstEntry);
            RedrawAdvScreen(true, false);
        } else if (hero_id == thisPlayer->currHero) {
            advCommand = ADV_COMMAND_VIEW_HERO;
            DoAdvCommand(trigger_point);
        } else {
            SetHeroContext(hero_id, BETWEEN_HERO_MOVES, waitingPlayer);
        }
    } else if (townSlot >= 0) {
        const i32 pos = advWindow->topTown + townSlot;
        const i32 town_id = Era::listedTown(thisPlayer, pos);
        // HD: Left Shift moves a town up the list, Left Ctrl down, Alt
        // trades places with the first town.
        i32 other = noEntry;
        if (gHDOptions.active && KeyHeld(platform::keyLeftShift))
            other = pos > 0 ? pos - 1 : pos;
        else if (gHDOptions.active && KeyHeld(platform::keyControl))
            other = pos + 1 < thisPlayer->numTowns ? pos + 1 : pos;
        else if (gHDOptions.active && KeyHeld(platform::keyAlt))
            other = firstEntry;
        if (pos >= thisPlayer->numTowns) {
            // An empty row.
        } else if (other >= 0) {
            if (other != pos) {
                swap_list_rows(*thisPlayer, true, pos, other);
                RedrawAdvScreen(true, false);
            }
        } else {
            if (!waitingPlayer)
                HideRoute(true, false, true);
            if (town_id == thisPlayer->currTown) {
                advCommand = ADV_COMMAND_VIEW_TOWN;
                peventCell = DoAdvCommand(trigger_point);
            } else {
                SetTownContext(town_id, waitingPlayer);
            }
        }
    }

    switch (msg.codeY) {
    case TAdventureMapWindow::MAP_ID:
    case TAdventureMapWindow::CHAT_TEXT_ID:
        ProcessMapSelect(msg, trigger_point, peventCell);
        break;

    case TAdventureMapWindow::RADAR_ID:
        ProcessRadarSelect(msg);
        break;

    default:
        break;
    }

    if ((msg.qualifier & MESSAGE_MODIFIER_RIGHT)
        && msg.codeY >= BOTTOM_VIEW_ID_FIRST && msg.codeY <= BOTTOM_VIEW_ID_LAST) {
        NormalDialog((*GameText)[GENERAL_TEXT_STATUS_WINDOW_HELP], NORMAL_DIALOG_POPUP);
    }
    return 1;
}

i32 advManager::ProcessDeSelect(const message& msg, bool& exitFlag, type_point& trigger_point, NewmapCell*& peventCell)
{
    playerData* player = gpGame->GetLocalPlayer();
    bool waitingPlayer = !gpCurPlayer->IsLocalHuman();

    // HD: a release on the status panel's army does not change the panel.
    if (gHDOptions.active && msg.codeY >= BOTTOM_VIEW_ID_FIRST
        && msg.codeY <= BOTTOM_VIEW_ID_LAST) {
        hero* owner;
        if (BottomPanelArmy(owner)
            && BottomArmySlotAt(msg.mouseX, msg.mouseY) >= 0)
            return MESSAGE_DISPATCH_CONSUME;
    }

    switch (msg.codeY) {
    // The taller panel's buttons do what the Adventure Options window's
    // do; the replay and Dig wait for the player's own turn.
    case TAdventureMapWindow::VIEW_WORLD_BUTTON_ID:
        ViewWorld(VIEW_WORLD_NO_SPELL, eMasteryNone);
        break;
    case TAdventureMapWindow::REPLAY_BUTTON_ID:
        if (!waitingPlayer)
            gpGame->play_recorded_events();
        break;
    case TAdventureMapWindow::PUZZLE_BUTTON_ID:
        ViewPuzzle();
        break;
    case TAdventureMapWindow::DIG_BUTTON_ID:
        if (!waitingPlayer && gpGame->GetCurrHero())
            ProcessSearch(SEARCH_AT_HERO, SEARCH_AT_HERO, SEARCH_AT_HERO);
        break;
    case TAdventureMapWindow::SCENARIO_INFO_BUTTON_ID:
        gpGame->ShowScenInfo();
        if (gpWindowManager->dialogReturn == TCampaignBrief::RESTART_ID) {
            NormalDialog((*GameText)[GENERAL_TEXT_RESTART_GAME_PROMPT],
                         NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                break;
            gGameCommand = TMainMenu::RESTART_ID;
            exitFlag = true;
        }
        break;

    case TAdventureMapWindow::QUEST_LOG_ID:
        DoQuestLog(gpGame->GetLocalPlayerGamePos());
        // The HD edition's log may have moved the view to a quest.
        if (gHDOptions.active)
            RedrawAdvScreen(true, false);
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
                SetHeroContext(player->NextHero(),
                               BETWEEN_HERO_MOVES, waitingPlayer);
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
            NormalDialog((*GameText)[GENERAL_TEXT_RESTART_GAME_PROMPT], NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                break;
            gGameCommand = TMainMenu::RESTART_ID;
            exitFlag = true;
        }
        break;

    case TAdventureMapWindow::SYSTEM_OPTIONS_ID:
        exitFlag = DoSystemOptions();
        break;

    case TAdventureMapWindow::END_TURN_ID: {
        const bool clicked = Era::takeEndTurnClick();
        if (!gpGame->is_tutorial && gpGame->player[InformedPlayer()].HasMobileHero()
            && gConfig.MoveReminder) {
            NormalDialog((*GameText)[GENERAL_TEXT_END_TURN_HEROES_CAN_MOVE_PROMPT],
                         NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                break;
        }
        gpGame->NextPlayer(clicked);
        break;
    }

    case TAdventureMapWindow::NEXT_HERO_ID:
        if (!waitingPlayer)
            HideRoute(1, 0, 0);
        SetHeroContext(gpGame->player[InformedPlayer()].NextHero(),
                       BETWEEN_HERO_MOVES, waitingPlayer);
        break;

    case TAdventureMapWindow::KINGDOM_OVERVIEW_ID: {
        if (gbLowMemory)
            SetEnvironmentOrigin(type_point(-1, -1, 0), 1);
        TrimLoopingSounds(0);
        gpGame->Overview();

        i32 bFadeIn = 1;
        if (giOverviewReturnAction == OVERVIEW_EXIT_TOWN) {
            DemobilizeCurrHero();
            gpMouseManager->ShowPointer(true);
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            gpGame->GetTown(giOverviewReturnActionExtra)->View(1);
            bFadeIn = 0;
        } else {
            Era::refreshRoute();
            if (gbLowMemory)
                SetEnvironmentOrigin(get_map_center(), true);
        }
        RedrawAdvScreen();
        if (bFadeIn)
            gpWindowManager->FadeScreen(
                FADE_FROM_BLACK, DEFAULT_FADE_SPEED, false);
        break;
    }

    case TAdventureMapWindow::CAST_SPELL_ID:
        CheckCastSpell();
        break;

    case TAdventureMapWindow::ELEVATION_TOGGLE_ID:
        if (gpGame->GetNumMapLevels() > 1) {
            DemobilizeCurrHero();
            map_origin.z = 1 - map_origin.z;
            advWindow->SetElevationToggleImage(map_origin.z);
            RedrawAdvScreen();
        }
        break;

    default:
        break;
    }

    if (msg.codeY >= BOTTOM_VIEW_ID_FIRST && msg.codeY <= BOTTOM_VIEW_ID_LAST) {
        if (BottomViewOverride == BVTYPE_KINGDOM) {
            OverrideBottomView(BVTYPE_NEW_TURN, BOTTOM_VIEW_DEFAULT_TIME);
        } else if (BottomViewOverride != BVTYPE_NONE) {
            OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
        } else if (CurrentBottomView == BVTYPE_KINGDOM) {
            OverrideBottomView(BVTYPE_NEW_TURN, BOTTOM_VIEW_DEFAULT_TIME);
        } else {
            OverrideBottomView(BVTYPE_KINGDOM, BOTTOM_VIEW_DEFAULT_TIME);
        }
        UpdBottomView(true, true, true);
    }
    return 1;
}

bool HasHDRadar()
{
    return gScreen.highResolutionLayout || TrueColorScreen();
}

// On a large map a little less than 4/3. A little more, which the HD mod gets
// from its division, gives every fourth pixel the tile before its own.
float RadarPixelsPerTile()
{
    switch (MAP_HEIGHT) {
    case MAP_DIMENSION_SMALL:
        return 4.0f;
    case MAP_DIMENSION_MEDIUM:
        return 2.0f;
    case MAP_DIMENSION_LARGE:
        return 1.3333f;
    default:
        return 1.0f;
    }
}

void advManager::ProcessRadarSelect(const message& msg)
{
    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        NormalDialog((*GameText)[GENERAL_TEXT_WORLD_MAP_HELP], NORMAL_DIALOG_POPUP);
        return;
    }

    DemobilizeCurrHero();

    float fRadarDivisor = RadarPixelsPerTile();
    if (Era::hugeMap())
        fRadarDivisor = Era::radarDivisor(advWindow->RadarWidget->width, MAP_HEIGHT);

    i32 rx = static_cast<i32>(
        (msg.mouseX - advWindow->RadarWidget->x) / fRadarDivisor);
    i32 ry = static_cast<i32>(
        (msg.mouseY - advWindow->RadarWidget->y) / fRadarDivisor);
    map_origin.x = rx - gScreen.heroColumn;
    map_origin.y = ry - gScreen.heroRow;

    // The center tile can reach either edge of the map.
    if (map_origin.x < -gScreen.heroColumn)
        map_origin.x = -gScreen.heroColumn;
    if (map_origin.y < -gScreen.heroRow)
        map_origin.y = -gScreen.heroRow;
    if (map_origin.x > MAP_WIDTH - 1 - gScreen.heroColumn)
        map_origin.x = MAP_WIDTH - 1 - gScreen.heroColumn;
    if (map_origin.y > MAP_HEIGHT - 1 - gScreen.heroRow)
        map_origin.y = MAP_HEIGHT - 1 - gScreen.heroRow;

    UpdateRadar(true, true, false, false, false);
    CompleteDraw(false);
    UpdateScreen();

    message rMsg;
    message rSaveMsg;
    rMsg.id = MESSAGE_NONE;
    while (rMsg.id != MESSAGE_LEFT_BUTTON_UP) {
        Process1WindowsMessage();
        rMsg = gpInputManager->GetEvent();
        rSaveMsg = rMsg;
        while (rMsg.id != MESSAGE_LEFT_BUTTON_UP && rMsg.id) {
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
            // Retail bug: the vertical clamp uses the width. The radar is square.
            if (rSaveMsg.codeY >= advWindow->RadarWidget->y
                                    + advWindow->RadarWidget->height)
                rSaveMsg.codeY = advWindow->RadarWidget->y
                                + advWindow->RadarWidget->width - 1;

            gpMouseManager->Main(rSaveMsg);

            rx = static_cast<i32>(
                (rSaveMsg.codeX - advWindow->RadarWidget->x) / fRadarDivisor);
            ry = static_cast<i32>(
                (rSaveMsg.codeY - advWindow->RadarWidget->y) / fRadarDivisor);
            rx = max(rx, 0);
            rx = min(rx, MAP_WIDTH - 1);
            ry = max(ry, 0);
            ry = min(ry, MAP_WIDTH - 1);  // MAP_WIDTH: maps are square
            map_origin.x = rx - gScreen.heroColumn;
            map_origin.y = ry - gScreen.heroRow;

            UpdateRadar(true, true, false, false, false);
            CompleteDraw(false);
            UpdateScreen();
            rSaveMsg.id = MESSAGE_NONE;
        }
    }
}

// Use a snapshot for the initial lookup. Later operations can change the
// hovered tile.
void advManager::ProcessMapSelect(const message& msg, type_point& trigger_point, NewmapCell*& peventCell)
{
    i32 playerBit = 1 << gpGame->GetLocalPlayerGamePos();
    playerData* player = gpGame->GetLocalPlayer();

    type_point point = last_map_hover;
    if (!point.is_valid())
        return;

    lastHoverX = last_map_hover.x - map_origin.x;
    lastHoverY = last_map_hover.y - map_origin.y;

    // Object popups, including Mysticism and stock information, share the
    // local viewer's explored area. No object callback runs under the shroud.
    if (!(GetMapExtra(point) & playerBit)) {
        if (msg.qualifier & MESSAGE_MODIFIER_RIGHT)
            QuickInfo(lastHoverX, lastHoverY, point.z);
        return;
    }

    NewmapCell* currCell = GetCell(point);
    if (Era::hiddenVisitor(currCell,gpGame->GetLocalPlayerGamePos()))
        return;

    if (msg.qualifier & MESSAGE_MODIFIER_RIGHT) {
        // The adventure map's border keeps only the right button in the
        // message. Both 54 wog:22 and mix - main:163 check the held keys.
        const i32 keys = msg.qualifier | (gpInputManager ? gpInputManager->GetCurrQuals() : 0);
        const bool modified = (keys & (MESSAGE_MODIFIER_SHIFT_KEYS | MESSAGE_MODIFIER_CONTROL_KEYS |
                                       MESSAGE_MODIFIER_ALT)) != 0;
        const bool showCurrentHero = gpCurPlayer == player
            && lastHoverX == gScreen.heroColumn
            && lastHoverY == gScreen.heroRow
            && gpGame->GetCurrHeroId() != eHeroNone && bCurHeroMobile;
        switch (showCurrentHero ? HERO : currCell->type) {
        case HERO:
        {
            const THeroID target = showCurrentHero ? gpGame->GetCurrHeroId() : currCell->GetHeroId();
            HeroQuickView(target, lastHoverX * ADV_TILE_SIZE,
                          lastHoverY * ADV_TILE_SIZE, true);
            break;
        }
        case GARRISON:
            garrison_quick_view(currCell->extraInfo, lastHoverX * ADV_TILE_SIZE,
                                lastHoverY * ADV_TILE_SIZE);
            break;
        case TOWN:
            TownQuickView(currCell->extraInfo, lastHoverX * ADV_TILE_SIZE,
                          lastHoverY * ADV_TILE_SIZE, true);
            break;
        case MONSTER:
            if (modified || !Era::described(currCell, point,
                    player->currHero == eHeroNone ? NULL : gpGame->GetHero(player->currHero),
                    gpGame->GetLocalPlayerGamePos()))
                MonsterQuickView(currCell, lastHoverX, lastHoverY);
            break;
        default:
            QuickInfo(lastHoverX, lastHoverY, last_map_hover.z);
            break;
        }
    } else {
        hero* curr = NULL;
        i32 bIsMobile = 0;
        playerData* thisPlayer = gpGame->GetLocalPlayer();
        if (thisPlayer->currHero != eHeroNone) {
            curr = gpGame->GetHero(thisPlayer->currHero);
            bIsMobile = curr->IsMobile();
        }
        if (curr && curr->mapZ == last_map_hover.z) {
            if (curr->mapX == last_map_hover.x && curr->mapY == last_map_hover.y) {
                advCommand = ADV_COMMAND_VIEW_HERO;
                DoAdvCommand(trigger_point);
            } else {
                const pathCell* const pc =
                    gpSearchArray->get_cell(last_map_hover, false);
                const bool canPreview = gpCurPlayer->IsLocalHuman() && pc && pc->visited;
                if (canPreview
                    && (!bIsMobile
                        || (msg.qualifier & MESSAGE_MODIFIER_CONTROL_KEYS)
                        || (gConfig.ShowRoute
                            && (curr->targetX != last_map_hover.x
                                || curr->targetY != last_map_hover.y)))) {
                    curr->targetX = last_map_hover.x;
                    curr->targetY = last_map_hover.y;
                    curr->targetZ = last_map_hover.z;
                    ShowRoute(1, 1, 1);
                } else {
                    peventCell = DoAdvCommand(trigger_point);
                }
            }
        } else {
            const i32 localPlayer = gpGame->GetLocalPlayerGamePos();
            const TAdventureObjectType type = currCell->type;
            if (type == HERO) {
                const THeroID heroId = currCell->GetHeroId();
                if (heroId == gpGame->GetLocalPlayer()->currHero) {
                    advCommand = ADV_COMMAND_VIEW_HERO;
                    DoAdvCommand(trigger_point);
                } else if (localPlayer == gpGame->GetHero(heroId)->playerOwner) {
                    bool waiting = !gpCurPlayer->IsLocalHuman();
                    SetHeroContext(heroId,
                                   BETWEEN_HERO_MOVES, waiting);
                }
            }

            if (type == TOWN) {
                const i32 townId = currCell->extraInfo;
                if (townId == gpGame->GetLocalPlayer()->currTown) {
                    advCommand = ADV_COMMAND_VIEW_TOWN;
                    peventCell = DoAdvCommand(trigger_point);
                } else if (townId != NO_TOWN_ID) {
                    town* current_town = gpGame->GetTown(townId);
                    bool waiting = !gpCurPlayer->IsLocalHuman();
                    if (gpGame->OnSameTeam(giCurWatchPlayer, current_town->playerOwner)
                        || DebugViewAll)
                        SetTownContext(townId, waiting);
                }
            }

            if (type == SHIPYARD)
                peventCell = DoAdvCommand(trigger_point);
        }
    }
}

void set_town_help(char* buffer, const NewmapCell* cell)
{
    town* current_town = gpGame->GetTown(cell->extraInfo);
    sprintf(buffer, "%s, %s",
        current_town->get_name(),
        townManager::GetTownTypeName(TTownType(cell->objectIndex)));
}

void set_hero_help(char* buffer, const NewmapCell* cell)
{
    if (Era::hiddenVisitor(cell,gpGame->GetLocalPlayerGamePos())) {
        *buffer = 0;
        return;
    }
    hero* current_hero = gpGame->GetHero(cell->GetHeroId());
    sprintf(buffer,
            (*GameText)[GENERAL_TEXT_HERO_ROLLOVER_FORMAT],
            current_hero->get_name(), current_hero->get_class_name());
}

void set_pyramid_help(
    char* buffer, const NewmapCell* cell, const hero* current_hero,
    const char* separator)
{
    const char* name = Era::plugins() && cell->type == PYRAMID && !cell->objectIndex
        ? Era::wogText(Era::Wog::PyramidName) : "";
    strcpy(buffer, *name ? name : gQuickViewText[PYRAMID]);
    if (!cell->is_trigger)
        return;
    if (!current_hero)
        return;
    strcat(buffer, separator);
    if (cell->PlayerKnowsCell(current_hero->playerOwner))
        strcat(buffer, (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
    else
        strcat(buffer, (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
}

// Combine stacks of the same creature before describing the army.
std::string getArmyHelpText(const armyGroup* source,
                              bool showFullList)
{
    armyGroup consolidatedArmy;
    consolidatedArmy.Initialize();
    i32 i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (source->armies[i] != eCreatureNone)
            consolidatedArmy.Add(source->armies[i], source->numTroops[i]);
    }

    std::string result;
    result = (*GameText)[GENERAL_TEXT_ARMY_HELP_PREFIX];
    result += " ";
    if (showFullList) {
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            if (consolidatedArmy.armies[i] == eCreatureNone)
                break;
            if (i > 0) {
                result += ", ";
                result += (*GameText)[
                    GENERAL_TEXT_ARMY_ENTRY_SEPARATOR];
            }
            result += armyGroup::GetArmySizeName(
                consolidatedArmy.numTroops[i], ARMY_SIZE_GUARD);
            result += " ";
            result += GetArmyName(consolidatedArmy.armies[i]);
        }
    } else {
        i32 amount = consolidatedArmy.get_creature_total();
        const char* armyName;
        if (consolidatedArmy.armies[1] == eCreatureNone) {
            armyName = GetArmyName(consolidatedArmy.armies[0]);
        } else {
            armyName = (*GameText)[GENERAL_TEXT_GENERIC_CREATURE_PLURAL];
        }
        result += armyGroup::GetArmySizeName(amount, ARMY_SIZE_GUARD);
        result += " ";
        result += armyName;
    }
    return result;
}

// A name in a mod language file need not fit the map's shared hover buffer.
static void copyMapHint(char (&buffer)[sizeof(gText)], const std::string& value)
{
    size_t count = value.size();
    if (count >= sizeof(buffer))
        count = sizeof(buffer) - 1;
    memcpy(buffer, value.c_str(), count);
    buffer[count] = 0;
}

static void dwellingHint(const NewmapCell* cell, const char* separator)
{
    generator& home = gpGame->generatorPool[cell->extraInfo];
    std::string text = Era::dwellingName(cell->type, home.genType);
    const i32 owner = home.get_owner();
    if (owner != NO_PLAYER) {
        text += separator;
        text += gOwnedByColor[owner];
    }
    copyMapHint(gText, text);
}

static void get_creature_bank_help_text(char (&buffer)[sizeof(gText)], NewmapCell* cell,
    i32 type, i32 player_id, const char* separator, bool show_full_list)
{
    std::string text = Era::bankTraits(type).m_name;
    text += separator;
    if (!cell->PlayerKnowsCell(player_id))
        text += (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT];
    else if (cell->creature_bank_info.empty || !cell->get_creature_bank().guards.HasCreatures())
        text += (*GameText)[GENERAL_TEXT_VISITED_OBJECT];
    else if (show_full_list)
        text += getArmyHelpText(&cell->get_creature_bank().guards, true);
    else {
        text += "(";
        text += getArmyHelpText(&cell->get_creature_bank().guards, false);
        text += ")";
    }
    copyMapHint(buffer, text);
}

static void getMineHelpText(char* buffer, NewmapCell* cell, i32 playerId,
    const char* separator, bool showFullList)
{
    mine* currentMine = &gpGame->minePool[cell->extraInfo];
    i32 owner = currentMine->playerOwner;
    i32 mineType = currentMine->type;
    u8 abandoned = currentMine->is_abandoned;
    if (abandoned && (owner == NO_PLAYER || !Era::reassignedMines()))
        strcpy(buffer, gMineDescriptions[ABANDONED]);
    else
        strcpy(buffer, gMineDescriptions[mineType]);

    // A name on the map (0x0040D635 and 0x0040D77F) tells neither the owner nor the guards.
    const bool brief = Era::namingMap();
    if (owner != NO_PLAYER && !brief) {
        strcat(buffer, separator);
        strcat(buffer, gOwnedByColor[owner]);
    }

    if (gpGame->OnSameTeam(owner, playerId)) {
        strcat(buffer, separator);
        strcat(buffer, "(");
        strcat(buffer, gResourceNames[mineType]);
        strcat(buffer, ")");
    }

    if (currentMine->m_guards.HasCreatures() && !brief) {
        strcat(buffer, separator);
        strcat(buffer,
               getArmyHelpText(&currentMine->m_guards, showFullList).c_str());
    }
}

i32 InformedPlayer()
{
    return gHDOptions.hdPlus ? giCurWatchPlayer : giCurPlayer;
}

static void SetShrineHelpText(char* buffer, hero* current_hero, NewmapCell* cell, GlobalInfoFlags type, const char* separator_1, const char* separator_2)
{
    char tempText[500];
    bool knows_shrine_type;
    SpellID spell;

    const i32 player = Era::mapInfoPlayer();
    strcpy(buffer, Era::kindName(cell));
    if (cell->is_trigger) {
        knows_shrine_type = gpGame->GetInfoFlag(type, player);
        if (cell->PlayerKnowsCell(player)) {
            spell = cell->GetShrineSpell();
            strcat(buffer, separator_1);
            sprintf(tempText, (*GameText)[GENERAL_TEXT_SHRINE_SPELL_FORMAT],
                    akSpellTraits[spell].m_name);
            strcat(buffer, tempText);
            // "game bug fixes extended.dll" (0x40D97C) goes by the book, not by tomes.
            if (current_hero && (Era::plugins() ? current_hero->is_in_spellbook(spell)
                                                : current_hero->SpellIsAvailable(spell))) {
                strcat(buffer, separator_2);
                strcat(buffer,
                       (*GameText)[GENERAL_TEXT_KNOWN_SHRINE_SPELL]);
            }
        } else if (knows_shrine_type) {
            strcat(buffer, separator_1);
            strcat(buffer, Era::shrineHint(cell, gExtraInfoText[type]));
        }
    }
}

static void SetTreeHelpText(char* buffer, hero* current_hero, NewmapCell* cell, const char* separator_1, const char* separator_2)
{
    const i32 player = Era::mapInfoPlayer();
    strcpy(buffer, gQuickViewText[TREE_OF_KNOWLEDGE]);
    if (cell->is_trigger) {
        i32 infolevel =
            gpGame->GetInfoFlag(TreeOfKnowledgeInfo, player);
        if (cell->PlayerKnowsCell(player)) {
            strcat(buffer, separator_1);
            strcat(buffer, const_wise_tree_price_text[cell->GetTreePrice()]);
        } else if (infolevel) {
            strcat(buffer, separator_1);
            strcat(buffer, gExtraInfoText[TreeOfKnowledgeInfo]);
        }

        if (current_hero) {
            bool visited = (current_hero->TreeOfKnowledgeFlags
                            & (1 << cell->GetItemId())) != 0;
            strcat(buffer, separator_2);
            if (visited)
                strcat(buffer,
                       (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
            else
                strcat(buffer,
                       (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
        }
    }
}

static void set_wagon_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WAGON]);
    if (cell->is_trigger) {
        strcat(buffer, separator);
        if (cell->PlayerKnowsCell(InformedPlayer()))
            strcat(buffer, (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
        else
            strcat(buffer, (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
    }
}

static void set_tomb_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WARRIOR_TOMB]);
    if (cell->is_trigger) {
        strcat(buffer, separator);
        if (cell->PlayerKnowsCell(InformedPlayer()))
            strcat(buffer, (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
        else
            strcat(buffer, (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
    }
}

static void set_water_wheel_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WATER_WHEEL]);
    if (cell->is_trigger && cell->PlayerKnowsCell(InformedPlayer())) {
        strcat(buffer, separator);
        if (cell->get_wheel_gold() == 0)
            strcat(buffer, (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
        else
            strcat(buffer, (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
    }
}

static void set_windmill_help_text(
    char* buffer, NewmapCell* cell, const char* separator)
{
    strcpy(buffer, gQuickViewText[WINDMILL]);
    if (cell->is_trigger && cell->PlayerKnowsCell(InformedPlayer())) {
        strcat(buffer, separator);
        if (cell->get_windmill_amount() == 0)
            strcat(buffer, (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
        else
            strcat(buffer, (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
    }
}

static void set_witch_hut_help_text(char* buffer, hero* current_hero, NewmapCell* cell, const char* separator_1, const char* separator_2)
{
    char tempText[50];
    TSecondarySkill skill;

    const i32 player = Era::mapInfoPlayer();
    strcpy(buffer, gQuickViewText[WITCH_HUT]);
    if (cell->is_trigger && cell->get_witch_skill() != eSecSkillNone) {
        if (cell->PlayerKnowsCell(player)) {
            skill = cell->get_witch_skill();
            strcat(buffer, separator_1);
            sprintf(tempText,
                    (*GameText)[GENERAL_TEXT_WITCH_SKILL_FORMAT],
                    akSSkillTraits[skill].m_name);
            strcat(buffer, tempText);
            if (current_hero && current_hero->SSLevel[skill]) {
                strcat(buffer, separator_2);
                strcat(buffer, (*GameText)[
                    GENERAL_TEXT_HERO_KNOWS_WITCH_SKILL]);
            }
        } else if (gpGame->GetInfoFlag(WitchHutInfo, player)) {
            strcat(buffer, separator_1);
            strcat(buffer, gExtraInfoText[WitchHutInfo]);
        }
    }
}

type_cell_adjuster::type_cell_adjuster()
{
    obscuring_hero = NULL;
    obscuring_boat = NULL;
    mobile_hero = NULL;
}

type_cell_adjuster::~type_cell_adjuster()
{
    restore_cell();
}

bool type_cell_adjuster::place_mobile_hero()
{
    if (gpGame->GetCurrHeroId() == eHeroNone)
        return false;
    hero* current = gpGame->GetCurrHero();
    if (!current || current->is_on_map())
        return false;
    mobile_hero = current;
    mobile_hero->obscure_cell();
    return true;
}

NewmapCell* type_cell_adjuster::get_trigger_cell(NewmapCell* map_cell, i32 x, i32 y)
{
    restore_cell();

    if (x == gScreen.heroColumn && y == gScreen.heroRow && place_mobile_hero())
        return map_cell;

    NewmapCell* trigger_cell = map_cell->get_trigger_cell();
    if (!trigger_cell || trigger_cell == map_cell)
        return map_cell;

    if (trigger_cell->type != map_cell->type) {
        if (trigger_cell->type == HERO) {
            obscuring_hero = gpGame->GetHero(trigger_cell->GetHeroId());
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

void advManager::DrawRolloverText(const char* text)
{
    advWindow->BroadcastMessage(MESSAGE_WIDGET, widget::WIDGET_SET_TEXT,
                                  TAdventureMapWindow::ROLLOVER_ID,
                                  reinterpret_cast<intptr_t>(text));
    advWindow->DrawWindow(false, TAdventureMapWindow::ROLLOVER_ID,
                            TAdventureMapWindow::ROLLOVER_ID);

    gpWindowManager->UpdateScreen(
        advWindow->RolloverWidget->x + advWindow->x,
        advWindow->RolloverWidget->y + advWindow->y,
        advWindow->RolloverWidget->width,
        advWindow->RolloverWidget->height);
}

// "University (Archery, Diplomacy, Logistics, Navigation)" with the
// format's title and separators.
static void university_skills_text(char* text, const char* format,
                                   const type_university* university)
{
    sprintf(text, format, (*GameText)[GENERAL_TEXT_UNIVERSITY],
            akSSkillTraits[university->skills[0]].m_name,
            akSSkillTraits[university->skills[1]].m_name,
            akSSkillTraits[university->skills[2]].m_name,
            akSSkillTraits[university->skills[3]].m_name);
}

// The object under the cursor may be hidden by a boat or a hero.
// Resolve its trigger before choosing the text and put the map back
// before drawing it. A moving hero at the center gets its own text.
void advManager::SetRolloverText(NewmapCell* testCell, i32 rx, i32 ry)
{
    if (advWindow->chatEdit->focus)
        return;
    if (!Era::pathHint(*this))
        WriteRollover(testCell, rx, ry, type_point(map_origin.x+rx, map_origin.y+ry, map_origin.z));
    DrawRolloverText(gText);
}

void advManager::WriteRollover(NewmapCell* testCell, i32 rx, i32 ry, const type_point& where)
{
    char tempText[500];
    hero* currHero = NULL;
    i32 infolevel;
    i32 visited;
    i32 iThisPlayer;
    playerData* player;
    i32 playerbit;

    iThisPlayer = gpGame->GetLocalPlayerGamePos();
    player = gpGame->GetLocalPlayer();
    playerbit = 1 << iThisPlayer;
    if (player->currHero != eHeroNone) {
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
                visited = (currHero->ArenaFlags & (1U << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                        (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
            } else {
                sprintf(tempText, " %s",
                        (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case CREATURE_BANK:
        get_creature_bank_help_text(gText, testCell,
            testCell->objectIndex, giCurWatchPlayer, " ", false);
        break;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        dwellingHint(testCell, " - ");
        break;
    case DEAD_GUY: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (currHero) {
                visited = (player->DeadGuyFlags & (1U << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                    & (1U << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
        type_quest_guard& thisGuard =
            map->m_questGuardList[testCell->extraInfo];
        strcpy(gText,
               thisGuard.get_rollover_text(giCurWatchPlayer).c_str());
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case FOUNTAIN_OF_FORTUNE: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            // Never read.
            // Only knowledge of this particular fountain affects the text.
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                    & (1U << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
        if (!gText[0])
            return;
        Era::addSteps(gText, sizeof(gText), testCell->GetHeroId());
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
                visited = (currHero->flags & hero::HERO_FLAG_IDOL_LUCK)
                    + (currHero->flags & hero::HERO_FLAG_IDOL_MORALE);
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                visited = (player->LeanToFlags & (1U << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                visited = (currHero->LibraryFlags & (1U << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case LIGHTHOUSE: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            if (gpGame->minePool[testCell->extraInfo].playerOwner != NO_PLAYER) {
                sprintf(tempText, " - %s",
                    gOwnedByColor[
                        gpGame->minePool[testCell->extraInfo].playerOwner]);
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
                    & (1U << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                    & (1U << testCell->item_id.id);
                if (visited && !testCell->MagicSpringIsFull()) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                visited = (currHero->MercCampFlags & (1U << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
            // In ERA a hero with Visions reads the exact number.
            if (Era::plugins() && currHero && currHero->get_identify_level() > eMasteryInvalid
                && currHero->IsInIdentifyRange(where))
                sprintf(gText, "%s: %d", GetArmyName(testCell->GetCreatureType()),
                    testCell->monster_info.qty);
            else {
                const char* size = armyGroup::GetArmySizeName(testCell->monster_info.qty, ARMY_SIZE_MONSTER);
                const char* name = GetArmyName(testCell->GetCreatureType());
                if (Era::namingMap())
                    copyMapHint(gText, Era::mapHint(Era::MonsterHint, size, name));
                else
                    sprintf(gText, "%s %s", size, name);
            }
        }
        break;
    }
    case MYSTICAL_GARDEN: {
        strcpy(gText, gQuickViewText[testCell->type]);
        if (testCell->is_trigger) {
            visited = player->MysticalGardenFlags
                & (1U << testCell->item_id.id);
            if (visited && !testCell->GardenIsFull()) {
                sprintf(tempText, " %s",
                        (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
            } else {
                sprintf(tempText, " %s",
                        (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                        (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
            } else {
                sprintf(tempText, " %s",
                        (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                    & (1U << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case MARKET_OF_TIME:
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
                }
                strcat(gText, tempText);
            }
        }
        break;
    }
    case RESOURCE: {
        strcpy(gText, Era::isMithrilPile(testCell) ? "Mithril" : gResourceNames[testCell->objectIndex]);
        break;
    }
    case SEER: {
        const TSeerHut& thisHut = map->SeerHutList[testCell->extraInfo];
        strcpy(gText, thisHut.get_rollover_text(iThisPlayer).c_str());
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                visited = (currHero->flags & hero::HERO_FLAG_VISITED_TEMPLE)
                    + (currHero->flags & hero::HERO_FLAG_TEMPLE_SUNDAY);
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                    & (1U << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
        strcpy(gText, Era::kindName(testCell));
        if (testCell->is_trigger) {
            infolevel = gpGame->GetInfoFlag(UniversityInfo, iThisPlayer);
            if (infolevel && UniversityKnown(testCell->get_university(),
                                             iThisPlayer)) {
                university_skills_text(gText, "%s (%s, %s, %s, %s)",
                                       testCell->get_university());
            } else if (infolevel) {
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
                visited = (currHero->WarSchoolFlags & (1U << testCell->item_id.id));
                if (visited) {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                } else {
                    sprintf(tempText, " %s",
                            (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
    case ARTIFACT:
        // HD names the artifact that lies there.
        if (ShowsAdventureHints())
            sprintf(gText, "%s (%s)", gQuickViewText[ARTIFACT],
                    akArtifactTraits[testCell->GetArtifactIndex()].m_name);
        else
            strcpy(gText, Era::hintName(testCell));
        break;
    default: {
        if (testCell->type >= NOTHING && testCell->type < ADVENTURE_OBJECT_TRAIT_COUNT) {
            strcpy(gText, Era::hintName(testCell));
        } else {
            strcpy(gText, "");
        }
        break;
    }
    }

    Era::siteHint(testCell, iThisPlayer, false);
    Era::looking(testCell, where, currHero, iThisPlayer, false, gText, sizeof(gText));
    adjuster.restore_cell();
    Era::tileHint(where.x,where.y,where.z);
}

i32 advManager::ProcessWaitingHover(i32 mouseX, i32 mouseY)
{
    NewmapCell* currCell;

    if (InMapArea(mouseX, mouseY)) {
        i32 rx = Era::hoverColumn(mouseX);
        i32 ry = Era::hoverRow(mouseY);
        advCommand = ADV_COMMAND_NONE;
        lastHoverX = rx;
        lastHoverY = ry;
        last_map_hover.x = map_origin.x + rx;
        last_map_hover.y = map_origin.y + ry;
        last_map_hover.z = map_origin.z;

        i32 thisPlayerBit = 1 << gpGame->GetLocalPlayerGamePos();
        playerData* thisPlayer = gpGame->GetLocalPlayer();
        if (!(last_map_hover.is_valid()
              && (GetMapExtra(last_map_hover) & thisPlayerBit)
              && (thisPlayer->currHero == eHeroNone
                  || gpGame->GetHero(thisPlayer->currHero)->mapZ
                      == map_origin.z))) {
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            return 1;
        }

        currCell = GetCell(get_mouse_map_point());

        SetRolloverText(currCell, rx, ry);
        class town* town = NULL;
        class hero* hero = NULL;
        switch (currCell->type) {
        case TOWN:
            town = gpGame->GetTown(currCell->extraInfo);
            if (gpGame->IsLocalHuman(town->playerOwner)) {
                if (thisPlayer->currTown == NO_TOWN_ID)
                    advCommand = ADV_COMMAND_SELECT_TOWN;
                else
                    advCommand = ADV_COMMAND_VIEW_TOWN;
                gpMouseManager->SetPointer(
                    ADV_TOWN_INFO_POINTER, mouseManager::ADVENTURE_SET);
                return 1;
            }
            break;
        case HERO:
            hero = gpGame->GetHero(currCell->GetHeroId());
            if (gpGame->IsLocalHuman(hero->playerOwner)
                && hero->playerOwner == giCurPlayer) {
                gpMouseManager->SetPointer(
                    ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
                if (thisPlayer->currHero == eHeroNone)
                    advCommand = ADV_COMMAND_SELECT_HERO;
                else
                    advCommand = ADV_COMMAND_VIEW_HERO;
                return 1;
            }
            break;
        default:
            // Only towns and heroes have an inspection cursor while waiting.
            break;
        }

        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        return 1;

        // Unreachable.
        // The switch supersedes this older hover handling, which always opened
        // a local town or hero even when the player had no selection.
        if (currCell->type == TOWN
            && gpGame->IsLocalHuman(gpGame->GetTown(currCell->extraInfo)->playerOwner)) {
            gpMouseManager->SetPointer(ADV_TOWN_INFO_POINTER, mouseManager::ADVENTURE_SET);
            advCommand = ADV_COMMAND_VIEW_TOWN;
            return 1;
        } else if (currCell->type == HERO
                   && gpGame->IsLocalHuman(gpGame->GetHero(currCell->GetHeroId())->playerOwner)) {
            gpMouseManager->SetPointer(ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
            advCommand = ADV_COMMAND_VIEW_HERO;
            return 1;
        } else {
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
            return 1;
        }
    } else {
        if (gpMouseManager->GetFrame() < ADV_SCROLL_POINTER
            || gpMouseManager->GetFrame() > ADV_SCROLL_NORTHWEST
            || !MouseInScrollZone())
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

        advWindow->ProcessHover(mouseX, mouseY);
    }
    return 1;
}

type_adventure_cursor advManager::get_garrison_cursor(NewmapCell* currCell)
{
    if (currCell->is_trigger) {
        const garrison* this_garrison = gpGame->GetGarrison(currCell->extraInfo);
        if (!gpGame->OnSameTeam(this_garrison->playerOwner, giCurPlayer)
            && this_garrison->garrisonArmy.HasCreatures())
            return ADV_SWORD_POINTER;
    }
    return get_normal_cursor(currCell);
}

type_adventure_cursor advManager::get_normal_cursor(NewmapCell* currCell)
{
    if (Era::fightAhead())
        return ADV_SWORD_POINTER;
    if ((GetMapExtra(last_map_hover) & MAP_EXTRA_MONSTER)
        && (!currCell->is_trigger
            || !akAdvObjectTypeTraits[currCell->type].m_stopOnTrigger))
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

// Visibility follows the acting player. Recompute the cursor only
// on entering a different tile. Each extra day of travel advances
// the cursor six frames, except for the boat event cursor.
i32 advManager::ProcessHover(i32 mouseX, i32 mouseY)
{
    if (Era::dragOver(mouseX, mouseY))
        return 1;
    if (!gpCurPlayer->IsLocalHuman())
        return ProcessWaitingHover(mouseX, mouseY);

    if (!InMapArea(mouseX, mouseY)) {
        if (gpMouseManager->GetFrame() < ADV_SCROLL_POINTER
            || gpMouseManager->GetFrame() > ADV_SCROLL_NORTHWEST
            || !MouseInScrollZone())
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        advWindow->ProcessHover(mouseX, mouseY);
        return 1;
    }

    const i32 rx = Era::hoverColumn(mouseX);
    const i32 ry = Era::hoverRow(mouseY);
    if (lastHoverX == rx && lastHoverY == ry)
        return 1;

    advCommand = ADV_COMMAND_NONE;
    lastHoverX = rx;
    lastHoverY = ry;
    last_map_hover.x = map_origin.x + rx;
    last_map_hover.y = map_origin.y + ry;
    last_map_hover.z = map_origin.z;
    if (!last_map_hover.is_valid() || !(GetMapExtra(last_map_hover) & giCurPlayerBit)) {
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        return 1;
    }

    NewmapCell* currCell = GetCell(last_map_hover);
    SetRolloverText(currCell, rx, ry);

    hero* currHero = gpGame->GetCurrHero();
    if (Era::hiddenVisitor(currCell,giCurPlayer) || (currHero && currHero->mapZ != last_map_hover.z)) {
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        return 1;
    }
    if (currHero && last_map_hover == currHero->get_location()) {
        gpMouseManager->SetPointer(ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
        advCommand = ADV_COMMAND_VIEW_HERO;
        return 1;
    }

    // Without a mover, or over a blocked part of an object, inspect
    // the object at its trigger instead of planning a route.
    if (!currHero || currCell->IsBlocked) {
        if (currCell->type == TOWN) {
            town* target = gpGame->GetTown(currCell->get_trigger_cell()->get_map_extraInfo());
            if (gpGame->OnSameTeam(target->playerOwner, giCurPlayer) || DebugViewAll) {
                gpMouseManager->SetPointer(ADV_TOWN_INFO_POINTER, mouseManager::ADVENTURE_SET);
                advCommand = currHero ? ADV_COMMAND_SELECT_TOWN : ADV_COMMAND_VIEW_TOWN;
                return 1;
            }
        } else if (!currHero && currCell->type == HERO
                   && gpGame->GetHero(currCell->GetHeroId())->playerOwner == giCurPlayer) {
            gpMouseManager->SetPointer(ADV_HERO_INFO_POINTER, mouseManager::ADVENTURE_SET);
            advCommand = ADV_COMMAND_VIEW_HERO;
            return 1;
        } else if (currCell->type == SHIPYARD) {
            ExtraInfoUnion cellExtra;
            cellExtra.extraInfo = currCell->get_trigger_cell()->get_map_extraInfo();
            if (gpGame->OnSameTeam(cellExtra.shipyard_info.owner, giCurPlayer)) {
                gpMouseManager->SetPointer(ADV_BOAT_POINTER, mouseManager::ADVENTURE_SET);
                advCommand = ADV_COMMAND_SHIPYARD;
                return 1;
            }
        }

        if (currHero)
            gpSearchArray->clear_path();
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        return 1;
    }

    const bool sailing = (currHero->flags & hero::HERO_FLAG_IN_BOAT) != 0;
    const bool water = currCell->GroundSet == eTerrainWater;
    if ((!sailing && water && !currCell->isWaterTargetOnFoot())
        || (sailing && !water && currCell->type != ANCHOR_POINT)) {
        gpSearchArray->clear_path();
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        return 1;
    }

    SeedTo(last_map_hover);
    const pathCell* path = gpSearchArray->get_cell(last_map_hover, false);
    if (!path->visited) {
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        return 1;
    }

    enum { lastTurnShown = 3 };
    i32 turns = 0;
    if (path->cost > currHero->currMobility) {
        // Retail bug: the points left over at the end of each day are lost but
        // not counted here, so the pointer can show a day too few.
        turns = (path->cost - currHero->currMobility - 1) / currHero->maxMobility + 1;
        if (turns > lastTurnShown)
            turns = lastTurnShown;
    }

    advCommand = ADV_COMMAND_MOVE_HERO;
    type_adventure_cursor cursor;
    switch (currCell->type) {
    case BOAT:
        if (cursorType == BOAT) {
            cursor = ADV_ARROW_POINTER;
            advCommand = ADV_COMMAND_NONE;
        } else {
            cursor = ADV_BOAT_POINTER;
        }
        break;
    case ANCHOR_POINT:
        cursor = cursorType == BOAT ? ADV_ANCHOR_POINTER : get_normal_cursor(currCell);
        break;
    case MONSTER:
        cursor = ADV_SWORD_POINTER;
        break;
    case HERO:
        cursor = gpGame->OnSameTeam(gpGame->GetHero(currCell->GetHeroId())->playerOwner,
                                    giCurPlayer) ? ADV_EXCHANGE_POINTER : ADV_SWORD_POINTER;
        break;
    case GARRISON:
        cursor = get_garrison_cursor(currCell);
        break;
    case TOWN: {
        town* target = gpGame->GetTown(currCell->extraInfo);
        if (currCell->is_trigger && !gpGame->OnSameTeam(target->playerOwner, giCurPlayer)
            && target->HasGarrison())
            cursor = ADV_SWORD_POINTER;
        else
            cursor = get_normal_cursor(currCell);
        break;
    }
    default:
        cursor = get_normal_cursor(currCell);
        break;
    }

    // Each extra day selects another bank of six cursors. Boat events
    // have four consecutive frames of their own.
    const i32 offset = cursorType == BOAT && cursor == ADV_BOAT_EVENT_POINTER
        ? turns : turns * ADV_MULTI_TURN_OFFSET;
    gpMouseManager->SetPointer(cursor + offset, mouseManager::ADVENTURE_SET);
    return 1;
}

void advManager::Reseed(i32 targetX, i32 targetY)
{
    seedingValid = 0;
}

// After a dig, update the puzzle map for every surviving player.
i32 advManager::ProcessSearch(i32 x, i32 y, i32 z)
{
    SAMPLE2 sample2;
    i32 i;
    NewmapCell* tempCell;
    hero* curr;

    curr = gpGame->GetCurrHero();

    // HD: the player is asked first, when the hero could dig at all.
    if (gHDOptions.active && gpCurPlayer == gpGame->GetLocalPlayer()
        && !gbGoSolo) {
        if (!curr)
            return 1;
        if (curr->currMobility == curr->maxMobility) {
            NormalDialog(HDText("WantDigAsk",
                                "Are you sure you want to dig here?"),
                         NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return 1;
        }
    }

    if (curr->currMobility != curr->maxMobility) {
        if (!gpCurPlayer->IsHuman())
            gpCurPlayer->puzzle_guess = NO_MAP_LOCATION;
        else
            NormalDialog((*GameText)[GENERAL_TEXT_SEARCH_NEEDS_FULL_MOVE],
                         NORMAL_DIALOG_DEFAULT);
        return 1;
    }

    if (curr->get_number_in_backpack(true)
            == HERO_BACKPACK_CAPACITY) {
        if (!gpCurPlayer->IsHuman())
            gpCurPlayer->puzzle_guess = NO_MAP_LOCATION;
        else
            NormalDialog((*GameText)[GENERAL_TEXT_SEARCH_BACKPACK_FULL],
                         NORMAL_DIALOG_DEFAULT);
        return 1;
    }

    MobilizeCurrHero(BETWEEN_HERO_MOVES, false, false);

    if (x == -1) {
        x = curr->mapX;
        y = curr->mapY;
        z = curr->mapZ;
    }

    tempCell = GetCell(type_point(x, y, z));

    if (!gpCurPlayer->IsHuman() && !tempCell->is_diggable()) {
        gpCurPlayer->puzzle_guess = NO_MAP_LOCATION;
        return 1;
    }

    if (tempCell->GroundSet == eTerrainWater) {
        NormalDialog((*GameText)[GENERAL_TEXT_SEARCH_WATER], NORMAL_DIALOG_DEFAULT);
        return 1;
    }

    if (!tempCell->is_diggable()) {
        NormalDialog((*GameText)[GENERAL_TEXT_SEARCH_NOT_DIGGABLE], NORMAL_DIALOG_DEFAULT);
        return 1;
    }

    if (gpCurPlayer->IsHuman())
        sample2 = LoadPlaySample("DIGSOUND.82M");

    // Retail bug: the hole is neither recorded nor sent. A replay shows it
    // from the start. Waiting network players do not see it until the next
    // saved game arrives.
    gpGame->InsertObject(x, y, z, TERRAIN_HOLE, -1, -1);

    if (gpGame->ultimateX == x
        && gpGame->ultimateY == y
        && gpGame->ultimateZ == z
        && gpGame->ultimateValid) {
        if (curr->get_number_in_backpack(true)
                >= HERO_BACKPACK_CAPACITY) {
            if (gpCurPlayer->IsHuman())
                NormalDialog((*GameText)[GENERAL_TEXT_SEARCH_CANNOT_CARRY_GRAIL],
                             NORMAL_DIALOG_DEFAULT);
        } else {
            type_artifact artifact;
            artifact.type = eArtifactHolyGrail;

            if (gpCurPlayer->IsHuman()) {
                iWhichPlayerFoundGrail = giCurPlayer;
                launch_sample("UltimateArtifact.wav");
                sprintf(gText,
                        "%s%s",
                        (*GameText)[GENERAL_TEXT_SEARCH_FOUND_PREFIX],
                        akArtifactTraits[eArtifactHolyGrail].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT);

                NormalDialog(type_artifact(eArtifactHolyGrail)
                                 .get_description().c_str(),
                             NORMAL_DIALOG_DEFAULT);
                gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
            }

            curr->GiveArtifact(artifact);
            gpGame->ultimateValid = 0;
        }
    } else if (gpCurPlayer->IsHuman()) {
        NormalDialog((*GameText)[GENERAL_TEXT_SEARCH_NOTHING_FOUND], NORMAL_DIALOG_DEFAULT);
    }

    if (gpCurPlayer->IsHuman())
        WaitEndSample(sample2);

    for (i = 0; i < kNumPlayers; i++) {
        if (!gpGame->playerDead[i])
            ComputeUALoc(i);
    }

    curr->currMobility = 0;
    UpdBottomView(true, true, true);

    CheckDimHero();

    Reseed();
    return 1;
}

// Never read. This message is
// constructed at startup.
message USMsg;

static void advanceAnimation(advManager& map)
{
    u32 curTime = GameTime::Get();
    if (static_cast<i32>(
            curTime - glTimers[GLOBAL_ANIMATION_TIMER_SLOT]) >= 0
        && !map.animCtrPaused) {
        ++map.animCtr;
        u32 elapsedTime =
            curTime - glTimers[GLOBAL_ANIMATION_TIMER_SLOT];
        glTimers[GLOBAL_ANIMATION_TIMER_SLOT] +=
            max(advManager::ADVENTURE_ANIMATION_INTERVAL, elapsedTime);
    }
}

void advManager::UpdateScreen(i32 bAllowIntermediateMouse, i32 bForceDraw)
{
    gpWindowManager->UpdateScreen(ADVENTURE_SCREEN_X, ADVENTURE_SCREEN_Y,
                                  gScreen.MapUpdateWidth(),
                                  gScreen.MapViewHeight());
    advanceAnimation(*this);
    Process1WindowsMessage();
}

bool gbShowSpellReach = false;

// The width of the lines drawn on the map view and on the radar.
enum { MAP_LINE_WIDTH = 1 };

// Darken a rectangle of the map view, clipped to the view.
static void DarkenInView(i32 x, i32 y, i32 w, i32 h)
{
    const i32 left = max(x, static_cast<i32>(ADVENTURE_VIEW_LEFT));
    const i32 top = max(y, static_cast<i32>(ADVENTURE_VIEW_TOP));
    const i32 right = min(x + w, gScreen.mapViewRight);
    const i32 bottom = min(y + h, gScreen.mapViewBottom);
    if (right > left && bottom > top)
        gpWindowManager->screenBitmap->Darken(left, top, right - left,
                                              bottom - top);
}

// Dimension Door and Scuttle Boat reach the 19 x 18 cells round the hero
// that the 800 x 600 view shows. On a larger screen the rest of the view
// is dimmed twice, the reach's edges and the hero's own cell once more.
//
//   8 +--------------------------------------+
//     |//////////////////////////////////////|
//     |////+==========================+//////|
//     |////|   19 x 18 cells          |//////|
//     |////|          [hero]          |//////|
//     |////+==========================+//////|
//     |//////////////////////////////////////|
//     +--------------------------------------+ mapViewBottom
void advManager::DrawSpellReach()
{
    if (gScreen.stretchX == 0 && gScreen.stretchY == 0)
        return;
    const i32 reachLeft =
        (gScreen.heroColumn - DIMENSION_DOOR_REACH_X) * ADV_TILE_SIZE;
    const i32 reachTop = (gScreen.heroRow - DIMENSION_DOOR_REACH_Y)
        * ADV_TILE_SIZE + ADVENTURE_VIEW_TOP;
    const i32 reachRight =
        reachLeft + DIMENSION_DOOR_COLUMNS * ADV_TILE_SIZE;
    const i32 reachBottom =
        reachTop + DIMENSION_DOOR_ROWS * ADV_TILE_SIZE;
    const i32 viewWidth = gScreen.mapViewRight;
    const i32 viewHeight = gScreen.mapViewBottom;
    const i32 timesDimmed = 2;
    for (i32 pass = 0; pass < timesDimmed; ++pass) {
        DarkenInView(0, 0, viewWidth, reachTop + MAP_LINE_WIDTH);
        DarkenInView(0, reachBottom, viewWidth, viewHeight - reachBottom);
        DarkenInView(0, reachTop + MAP_LINE_WIDTH, reachLeft + MAP_LINE_WIDTH,
                     reachBottom - reachTop - MAP_LINE_WIDTH);
        DarkenInView(reachRight, reachTop + MAP_LINE_WIDTH,
                     viewWidth - reachRight,
                     reachBottom - reachTop - MAP_LINE_WIDTH);
    }
    DarkenInView(reachLeft, reachTop, reachRight - reachLeft, MAP_LINE_WIDTH);
    DarkenInView(reachLeft, reachBottom, reachRight - reachLeft, MAP_LINE_WIDTH);
    DarkenInView(reachLeft, reachTop, MAP_LINE_WIDTH, reachBottom - reachTop);
    DarkenInView(reachRight, reachTop, MAP_LINE_WIDTH, reachBottom - reachTop);
    DarkenInView(gScreen.heroColumn * ADV_TILE_SIZE,
                 gScreen.heroRow * ADV_TILE_SIZE + ADVENTURE_VIEW_TOP,
                 ADV_TILE_SIZE, ADV_TILE_SIZE);
}

// ScrollMap (0x100120D0) refreshes just the interior of the frame. It advances
// the same animation timer without dispatching another message mid-gesture.
void Era::updateDragScreen()
{
    gpWindowManager->UpdateScreen(ADVENTURE_VIEW_LEFT, ADVENTURE_VIEW_TOP,
                                  gScreen.MapViewWidth(), gScreen.MapViewHeight());
    advanceAnimation(*gpAdvManager);
}

void advManager::DrawAdventureMapGems()
{
    // The right and the lower gems on the 800 x 600 screen.
    const i32 rightGemX = 556;
    const i32 lowerGemY = 508;
    i32 pos = gpGame->GetLocalPlayerGamePos();
    gemIcons[0]->Draw(0, pos, 0, 0, 46, 46,
                      gpWindowManager->screenBitmap, 6, 6, false, true);
    gemIcons[1]->Draw(0, pos, 0, 0, 46, 46,
                      gpWindowManager->screenBitmap,
                      gScreen.stretchX + rightGemX, 6, false, true);
    gemIcons[2]->Draw(0, pos, 0, 0, 46, 46,
                      gpWindowManager->screenBitmap,
                      6, gScreen.stretchY + lowerGemY, false, true);
    gemIcons[3]->Draw(0, pos, 0, 0, 46, 46,
                      gpWindowManager->screenBitmap,
                      gScreen.stretchX + rightGemX, gScreen.stretchY + lowerGemY,
                      false, true);
}

// What ERA's tools and the names of objects add over a finished cell.
// TrainerX Native.era 0x1000241D inserts its hook at 0x40F5D7 before
// AdventureMapHints so the names lie above the tint.
static void DrawMapNotes(const Era::TrainerOverlay& trainer, i32 srcX, i32 srcY,
                         i32 z, i32 destX, i32 destY)
{
    const i32 left = destX * ADV_TILE_SIZE + gpAdvManager->scrollX;
    const i32 top = destY * ADV_TILE_SIZE + gpAdvManager->scrollY;
    trainer.showMapFlags(srcX, srcY, left, top + ADVENTURE_VIEW_TOP);
    Era::drawNames(srcX, srcY, z, left, top);
}

// The map's layers are drawn from the tile before the view's first, 0. A
// road is drawn half a cell below its own; HD starts a row higher, for a
// view the drag leaves part of a cell down.
enum { FIRST_DRAWN_ROAD_ROW = -2, FIRST_DRAWN_TILE = -1 };

void advManager::CompleteDraw(i32 start_x, i32 start_y, i32 z, bool bForceDraw, bool bUpdateBottomView)
{
    PollSound();

    // With the high-resolution layout the map is drawn only while the
    // adventure window is on top, or for the puzzle or a spell's reach:
    // the timers that redraw it would otherwise draw over the windows
    // above it, which no longer cover the whole map on a larger screen.
    if (gScreen.highResolutionLayout && gpWindowManager->GetTopWindow() != advWindow
        && !gbDrawingPuzzle && !gbShowSpellReach)
        return;

    // A hidden draw, as of a computer player's move, also ends the
    // player's own display of the spell reach.
    if (!bForceDraw && !bShowIt && !gbRemoteOn) {
        gbShowSpellReach = false;
        return;
    }

    if (gbRemoteOn) {
        CNetMsgHandler* pNetMsgHandler =
            pDPlay->GetNetMsgHandler();
        if (pNetMsgHandler && pNetMsgHandler->IsInPopup()
            && !gbInReplay && !gbDrawingPuzzle)
            return;
    }

    if (gbAllBlack)
        start_x = start_y = 0;

    gpMouseManager->Disable();
    cursorDrawn = 0;
    redraw_check::mapDrawn();

    i32 x;
    i32 y;
    // Draw one extra tile on each edge for scrolling.
    i32 drawwidth = gScreen.mapColumns;
    i32 drawheight = gScreen.mapRows;

    if (gHDOptions.active && !gbDrawingPuzzle) {
        DrawMapInHDOrder(start_x, start_y, z, drawwidth, drawheight);
    } else {
        for (y = FIRST_DRAWN_TILE; y <= drawheight; ++y) {
            for (x = FIRST_DRAWN_TILE; x <= drawwidth; ++x)
                DrawGround(start_x + x, start_y + y, z, x, y);
        }

        // GEM's "draw soils.bin" (0x40F45A) lays rivers and roads over the
        // patches of other ground.
        const bool soils = Era::mapPictures();
        if (soils && !gbDrawingPuzzle) {
            for (y = FIRST_DRAWN_TILE; y <= drawheight; ++y) {
                for (x = FIRST_DRAWN_TILE; x <= drawwidth; ++x)
                    DrawUnderlay(start_x + x, start_y + y, z, x, y);
            }
        }

        if (!gbDrawingPuzzle) {
            for (y = FIRST_DRAWN_TILE; y <= drawheight; ++y) {
                for (x = FIRST_DRAWN_TILE; x <= drawwidth; ++x)
                    DrawRiver(start_x + x, start_y + y, z, x, y);
            }

            for (y = FIRST_DRAWN_TILE; y <= drawheight; ++y) {
                for (x = FIRST_DRAWN_TILE; x <= drawwidth; ++x)
                    DrawRoad(start_x + x, start_y + y, z, x, y);
            }

            for (y = FIRST_DRAWN_TILE; y <= drawheight && !soils; ++y) {
                for (x = FIRST_DRAWN_TILE; x <= drawwidth; ++x)
                    DrawUnderlay(start_x + x, start_y + y, z, x, y);
            }
        }

        for (y = FIRST_DRAWN_TILE; y <= drawheight; ++y) {
            for (x = FIRST_DRAWN_TILE; x <= drawwidth; ++x)
                DrawAdvObjShadow(start_x + x, start_y + y, z, x, y);
        }

        if (bShowRoute && !gbDrawingPuzzle) {
            for (y = FIRST_DRAWN_TILE; y <= drawheight; ++y) {
                for (x = FIRST_DRAWN_TILE; x <= drawwidth; ++x)
                    DrawArrowShadow(start_x + x, start_y + y, z, x, y);
            }
        }

        for (y = FIRST_DRAWN_TILE; y <= drawheight; ++y) {
            for (x = FIRST_DRAWN_TILE; x <= drawwidth; ++x)
                DrawAdvObj(start_x + x, start_y + y, z, x, y);
        }

        if (bShowRoute && !gbDrawingPuzzle) {
            for (y = FIRST_DRAWN_TILE; y <= drawheight; ++y) {
                for (x = FIRST_DRAWN_TILE; x <= drawwidth; ++x)
                    DrawArrow(start_x + x, start_y + y, z, x, y);
            }
        }

        if (gpCurPlayer->currHero == eHeroNone)
            cursorVisible = false;
        if (cursorVisible)
            DrawCursorAlpha();

        if (!gbDrawingPuzzle) {
            Era::beginNames();
            const Era::TrainerOverlay trainer(z);
            for (y = FIRST_DRAWN_TILE; y <= drawheight; ++y) {
                for (x = FIRST_DRAWN_TILE; x <= drawwidth; ++x) {
                    DrawShroud(start_x + x, start_y + y, z, x, y);
                    DrawMapNotes(trainer, start_x + x, start_y + y, z, x, y);
                }
            }
        }
    }

    DrawAdventureMapGems();
    if (gbShowSpellReach)
        DrawSpellReach();

    if (DebugShowFPS || (gHDOptions.active && gHDOptions.adventureMapShowFps)) {
        const i32 frameCount = COMPLETE_DRAW_FPS_FRAME_COUNT;
        if (g_completeDrawFpsFrame >= 0) {
            u32 currentTime = GameTime::Get();
            g_completeDrawFrameTicks[g_completeDrawFpsFrame] =
                GameTime::Elapsed(currentTime, g_lastFrameTicks);
            i32 elapsedTime = 0;
            for (i32 frame = 0; frame < frameCount; frame++)
                elapsedTime += g_completeDrawFrameTicks[frame];
            sprintf(g_frameRateText, "FPS: %10.2f",
                    frameCount / (elapsedTime * 0.001));
            g_lastFrameTicks = currentTime;
        } else {
            g_lastFrameTicks = GameTime::Get();
        }

        g_completeDrawFpsFrame = (g_completeDrawFpsFrame + 1) % frameCount;
        chatMan.ClearChat();
        chatMan.AddChat(g_frameRateText);
    }

    PollSound();

    if (!gbDrawingPuzzle) {
        chatMan.UpdateWidget(advWindow->ChatTextWidget, true, 20);
        advWindow->DrawChatText(false);
    }

    gpMouseManager->Enable();

    if (bUpdateBottomView)
        UpdBottomView(false, true, true);
}

void advManager::CompleteDraw(bool bForceDraw)
{
    CompleteDraw(map_origin.x, map_origin.y, map_origin.z,
                 bForceDraw, true);
}

// The cells of the view from firstRow down, each with all the draws.
void advManager::DrawCells(const std::vector<TCellDraw>& draws, i32 startX, i32 startY,
                           i32 z, i32 columns, i32 firstRow, i32 lastRow)
{
    for (i32 y = firstRow; y <= lastRow; ++y) {
        for (i32 x = FIRST_DRAWN_TILE; x <= columns; ++x) {
            for (size_t i = 0; i < draws.size(); ++i)
                (this->*draws[i])(startX + x, startY + y, z, x, y);
        }
    }
}

// The ground of a cell, for the pass that draws only the map or only the
// border round it.
void advManager::DrawMapGround(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    if (type_point(srcX, srcY, z).is_valid())
        DrawGround(srcX, srcY, z, destX, destY);
}

void advManager::DrawBorderGround(i32 srcX, i32 srcY, i32 z, i32 destX,
                                  i32 destY)
{
    if (!type_point(srcX, srcY, z).is_valid())
        DrawGround(srcX, srcY, z, destX, destY);
}

// The HD edition's order of the layers. Two have another place than in the
// original draw. The grid comes before the underlays, so mines and
// dwellings cover it, and the border round the map comes last: it hides the
// grid, the lower half of the roads on the map's last row, and what of a
// walking hero is past the map's edge.
//
//   original   border+map  river  road  underlay  objects  hero  shroud
//   here       map  river  road  grid  underlay  objects  hero  shroud  border
//
// GEM's "draw soils.bin" (0x40F45A) lays rivers and roads over the patches of
// other ground: its underlays come right after the ground.
void advManager::DrawMapInHDOrder(i32 startX, i32 startY, i32 z, i32 columns,
                                  i32 rows)
{
    const bool soils = Era::mapPictures();
    if (soils) {
        DrawCells({ &advManager::DrawMapGround }, startX, startY, z, columns,
                  FIRST_DRAWN_TILE, rows);
        DrawCells({ &advManager::DrawUnderlay }, startX, startY, z, columns,
                  FIRST_DRAWN_TILE, rows);
        DrawCells({ &advManager::DrawRiver }, startX, startY, z, columns,
                  FIRST_DRAWN_TILE, rows);
    } else {
        DrawCells({ &advManager::DrawMapGround, &advManager::DrawRiver },
                  startX, startY, z, columns, FIRST_DRAWN_TILE, rows);
    }
    DrawCells({ &advManager::DrawRoad }, startX, startY, z, columns,
              FIRST_DRAWN_ROAD_ROW, rows);
    if (m_drawMapGrid)
        DrawMapGrid();

    std::vector<TCellDraw> objects;
    if (!soils)
        objects.push_back(&advManager::DrawUnderlay);
    objects.push_back(&advManager::DrawAdvObjShadow);
    if (bShowRoute)
        objects.push_back(&advManager::DrawArrowShadow);
    objects.push_back(&advManager::DrawAdvObj);
    if (bShowRoute)
        objects.push_back(&advManager::DrawArrow);
    DrawCells(objects, startX, startY, z, columns, FIRST_DRAWN_TILE, rows);

    if (gpCurPlayer->currHero == eHeroNone)
        cursorVisible = false;
    if (cursorVisible)
        DrawCursorAlpha();

    DrawCells({ &advManager::DrawShroud }, startX, startY, z, columns,
              FIRST_DRAWN_TILE, rows);
    DrawCells({ &advManager::DrawBorderGround }, startX, startY, z, columns,
              FIRST_DRAWN_TILE, rows);

    Era::beginNames();
    const Era::TrainerOverlay trainer(z);
    for (i32 y = FIRST_DRAWN_TILE; y <= rows; ++y) {
        for (i32 x = FIRST_DRAWN_TILE; x <= columns; ++x)
            DrawMapNotes(trainer, startX + x, startY + y, z, x, y);
    }
}

// A darkened line along every cell border of the view, following the
// part-cell offset of a dragged map.
//
//   8 +--+--+--+--+   lines every 32 pixels from the view's corner
//     |  |  |  |  |
//     +--+--+--+--+
void advManager::DrawMapGrid()
{
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    const i32 viewWidth = gScreen.MapViewWidth();
    const i32 viewHeight = gScreen.MapViewHeight();
    i32 i;
    for (i = ADVENTURE_VIEW_TOP; i < gScreen.mapViewBottom + ADV_TILE_SIZE;
         i += ADV_TILE_SIZE) {
        const i32 y = i + scrollY;
        if (y > ADVENTURE_VIEW_TOP && y <= gScreen.mapViewBottom)
            screen->Darken(ADVENTURE_VIEW_LEFT, y, viewWidth, MAP_LINE_WIDTH);
    }
    for (i = 0; i < gScreen.mapViewRight + (ADV_TILE_SIZE - ADVENTURE_VIEW_LEFT);
         i += ADV_TILE_SIZE) {
        const i32 x = i + scrollX;
        if (x > ADVENTURE_VIEW_LEFT && x <= gScreen.mapViewRight)
            screen->Darken(x, ADVENTURE_VIEW_TOP, MAP_LINE_WIDTH, viewHeight);
    }
}

i32 advManager::GetCloudLookup(i32 srcX, i32 srcY, i32 z)
{
    // Each unseen neighbor sets its bit. Off-map cells count as unseen.
    //
    //   80 01 10     Along the west edge, start with
    //   08  . 02     80 | 08 | 40 = c8 (hex).
    //   40 04 20
    i32 iLookup = 0;

    if (srcX < 1)
        iLookup |= 0xc8;
    else if (srcX >= MAP_WIDTH - 1)
        iLookup |= 0x32;

    if (srcY < 1)
        iLookup |= 0x91;
    else if (srcY >= MAP_HEIGHT - 1)
        iLookup |= 0x64;

    if (!iLookup) {
        if (!(GetMapExtra(srcX, srcY - 1, z) & giCurWatchPlayerBit))
            iLookup |= 1;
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

    return giCloudType[iLookup];
}

bool advManager::ScanForHeroOrBoat(i32 srcX, i32 srcY, i32 z,
                                   TAdventureObjectType type,
                                   TDrawParts (&parts)[HERO_BOAT_PARTS])
{
    if (gbDrawingPuzzle)
        return false;

    NewmapCell* tempCell;
    bool found = false;
    i32 partNum = 0;
    for (i32 cy = 0; cy < HERO_BOAT_ROWS; ++cy) {
        for (i32 cx = -1; cx < HERO_BOAT_COLUMNS - 1; ++cx) {
            if (srcX + cx >= 0 && srcY + cy >= 0
                && srcX + cx < MAP_WIDTH && srcY + cy < MAP_HEIGHT) {
                tempCell = GetCell(type_point(srcX + cx, srcY + cy, z));
                if (tempCell->type == type && tempCell->is_trigger
                    && tempCell->extraInfo != ~0U
                    && !Era::hiddenVisitor(tempCell,giCurWatchPlayer)) {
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

bool hasFlag(i32 objType)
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

i32 GetFlaggedObjectOwner(NewmapCell* thisCell)
{
    i32 owner = NO_PLAYER;
    TAdventureObjectType type = thisCell->type;
    i32 extraInfo = thisCell->extraInfo;

    if (type == HERO) {
        hero* thisHero = gpGame->GetHero(thisCell->GetHeroId());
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
        owner = gpGame->minePool[extraInfo].playerOwner;
        break;
    case GARRISON:
        owner = gpGame->garrisonPool[extraInfo].playerOwner;
        break;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        owner = gpGame->generatorPool[extraInfo].get_owner();
        break;
    case SHIPYARD: {
        ExtraInfoUnion data;
        data.extraInfo = extraInfo;
        owner = data.shipyard_info.owner;
        break;
    }
    default:
        // Other objects have no flag owner.
        break;
    }

    return owner;
}

// For each possible hero or boat position, draw the piece that reaches
// the current tile. HeroCellY holds the column and HeroCellX the row.
//
//    ScanForHeroOrBoat          Source sprite (32 pixels per cell)
//       -1  0 +1                +---+---+---+
//   y    0 [1] 2                | 5 | 4 | 3 |
//   y+1  3  4  5                +---+---+---+
//                               | 2 | 1 | 0 |
//   [1] = current tile          +---+---+---+
void advManager::DrawHeroPart(i32 part, TDrawParts& heroParts, i32 baseX,
                              i32 baseY, i32 tilex, i32 tiley, i32 tilew,
                              i32 tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.GetHeroId());

    i32 HeroCellY = part % HERO_BOAT_COLUMNS;
    i32 HeroCellX = part / HERO_BOAT_COLUMNS;

    boat* currBoat = currHero->get_boat();
    if (currBoat) {
        if (!GetCell(currHero->get_location())->IsBeachBorder) {
            boatFrothIcons[currBoat->type]->DrawHero(
                currHero->GetStandSequence(),
                animCtr
                    % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
                HERO_BOAT_SOURCE_X(tilex, HeroCellY),
                HERO_BOAT_SOURCE_Y(tiley, HeroCellX),
                tilew, tileh,
                gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
                currHero->GetHflip());
        }

        boatFlagIcons[currBoat->type][currBoat->playerOwner]->DrawHero(
            currHero->GetStandSequence(),
            animCtr % boatFlagIcons[currBoat->type][currBoat->playerOwner]
                                ->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, HeroCellY),
            HERO_BOAT_SOURCE_Y(tiley, HeroCellX),
            tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            currHero->GetHflip());

        boatIcons[currBoat->type]->DrawHero(
            currHero->GetStandSequence(),
            animCtr
                % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, HeroCellY),
            HERO_BOAT_SOURCE_Y(tiley, HeroCellX),
            tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            currHero->GetHflip());
    } else {
        if (currHero->playerOwner < 0 || currHero->playerOwner >= kNumPlayers)
            return;
        flagIcons[currHero->playerOwner]->DrawHero(
            currHero->GetStandSequence(),
            animCtr % flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, HeroCellY),
            HERO_BOAT_SOURCE_Y(tiley, HeroCellX),
            tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            currHero->GetHflip());

        Era::mapHero(*currHero, cursorIcons[currHero->hero_class])->DrawHero(
            currHero->GetStandSequence(),
            animCtr
                % cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, HeroCellY),
            HERO_BOAT_SOURCE_Y(tiley, HeroCellX),
            tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            currHero->GetHflip());
    }
}

void advManager::DrawHeroPartShadow(i32 part, TDrawParts& heroParts,
                                    i32 baseX, i32 baseY, i32 tilex,
                                    i32 tiley, i32 tilew, i32 tileh)
{
    hero* currHero = gpGame->GetHero(heroParts.GetHeroId());

    i32 HeroCellY = part % HERO_BOAT_COLUMNS;
    i32 HeroCellX = part / HERO_BOAT_COLUMNS;

    boat* currBoat = currHero->get_boat();
    if (currBoat) {
        if (currHero->playerOwner < 0 || currHero->playerOwner >= kNumPlayers)
            return;

        if (!GetCell(currHero->get_location())->IsBeachBorder) {
            boatFrothIcons[currBoat->type]->DrawHeroShadow(
                currHero->GetStandSequence(),
                animCtr
                    % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
                HERO_BOAT_SOURCE_X(tilex, HeroCellY),
                HERO_BOAT_SOURCE_Y(tiley, HeroCellX),
                tilew, tileh,
                gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
                currHero->GetHflip());
        }

        boatFlagIcons[currBoat->type][currBoat->playerOwner]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr % boatFlagIcons[currBoat->type][currBoat->playerOwner]
                                ->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, HeroCellY),
            HERO_BOAT_SOURCE_Y(tiley, HeroCellX),
            tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            currHero->GetHflip());

        boatIcons[currBoat->type]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr
                % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, HeroCellY),
            HERO_BOAT_SOURCE_Y(tiley, HeroCellX),
            tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            currHero->GetHflip());
    } else {
        if (currHero->playerOwner < 0 || currHero->playerOwner >= kNumPlayers)
            return;
        flagIcons[currHero->playerOwner]->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr % flagIcons[currHero->playerOwner]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, HeroCellY),
            HERO_BOAT_SOURCE_Y(tiley, HeroCellX),
            tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            currHero->GetHflip());

        Era::mapHero(*currHero, cursorIcons[currHero->hero_class])->DrawHeroShadow(
            currHero->GetStandSequence(),
            animCtr
                % cursorIcons[currHero->hero_class]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, HeroCellY),
            HERO_BOAT_SOURCE_Y(tiley, HeroCellX),
            tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            currHero->GetHflip());
    }
}

void advManager::DrawBoatPart(i32 part, TDrawParts& boatParts, i32 baseX,
                              i32 baseY, i32 tilex, i32 tiley, i32 tilew,
                              i32 tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    i32 BoatCellY = part % HERO_BOAT_COLUMNS;
    i32 BoatCellX = part / HERO_BOAT_COLUMNS;
    if (!GetCell(currBoat->get_location())->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHero(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, BoatCellY),
            HERO_BOAT_SOURCE_Y(tiley, BoatCellX),
            tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHero(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        HERO_BOAT_SOURCE_X(tilex, BoatCellY),
        HERO_BOAT_SOURCE_Y(tiley, BoatCellX),
        tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
        currBoat->GetHflip());
}

void advManager::DrawBoatPartShadow(i32 part, TDrawParts& boatParts,
                                    i32 baseX, i32 baseY, i32 tilex,
                                    i32 tiley, i32 tilew, i32 tileh)
{
    boat* currBoat = gpGame->GetBoat(boatParts.id);
    i32 BoatCellY = part % HERO_BOAT_COLUMNS;
    i32 BoatCellX = part / HERO_BOAT_COLUMNS;
    if (!GetCell(currBoat->get_location())->IsBeachBorder) {
        boatFrothIcons[currBoat->type]->DrawHeroShadow(
            currBoat->GetStandSequence(),
            animCtr
                % boatFrothIcons[currBoat->type]->GetNumFrames(hs_stand_n),
            HERO_BOAT_SOURCE_X(tilex, BoatCellY),
            HERO_BOAT_SOURCE_Y(tiley, BoatCellX),
            tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            currBoat->GetHflip());
    }

    boatIcons[currBoat->type]->DrawHeroShadow(
        currBoat->GetStandSequence(),
        animCtr % boatIcons[currBoat->type]->GetNumFrames(hs_stand_n),
        HERO_BOAT_SOURCE_X(tilex, BoatCellY),
        HERO_BOAT_SOURCE_Y(tiley, BoatCellX),
        tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
        currBoat->GetHflip());
}

// The puzzle reveals the same terrain features in the object and shadow passes.
static bool isPuzzleScenery(TAdventureObjectType type)
{
    switch (type) {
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
        return true;
    default:
        return false;
    }
}

static CObjectType* drawingType(NewfullMap* map, const NewmapCell::TObjectCell& part)
{
    CObjectType* shape = &map->ObjectTypes[map->Objects[part.ObjectIndex].TypeID];
    return shape->Type == MINE && Era::reassignedMines() ? Era::mineImage(shape) : shape;
}

// Paint objects in height order. Draw heroes and boats between the
// layers they intersect. The puzzle map shows only terrain features.
//
// Never read.
// Both scan results start out false.
void advManager::DrawAdvObj(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;
    NewmapCell* thisCell;
    i32 tilex;
    i32 tiley;
    i32 tilew;
    i32 tileh;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    thisCell = GetCell(srcX, srcY, z);
    baseX = destX * ADV_TILE_SIZE + scrollX;
    baseY = destY * ADV_TILE_SIZE + scrollY;
    tilex = 0;
    tiley = 0;
    tilew = ADV_TILE_SIZE;
    tileh = ADV_TILE_SIZE;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += -baseX + ADVENTURE_VIEW_LEFT;
        tilew -= -baseX + ADVENTURE_VIEW_LEFT;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley += -baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > gScreen.mapViewRight) {
        tilew = gScreen.mapViewRight - baseX;
    }
    if (baseY + tileh > gScreen.MapViewHeight()) {
        tileh = gScreen.MapViewHeight() - baseY;
    }
    if (tilew <= 0 || tileh <= 0)
        return;

    TDrawParts heroParts[HERO_BOAT_PARTS];
    TDrawParts boatParts[HERO_BOAT_PARTS];
    bool foundHero = false;
    bool foundBoat = false;
    foundHero = ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    foundBoat = ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    if (thisCell->ObjectCellList.size() > 0) {
        for (i32 row = 0; row <= static_cast<u32>(OBJECT_DRAW_LAYER_LAST); ++row) {
            for (i32 numObj = 0; numObj < thisCell->ObjectCellList.size();
                 ++numObj) {
                NewmapCell::TObjectCell* ObjCell = &thisCell->ObjectCellList[numObj];
                if (ObjCell->Height == row) {
                    CObjectType* ObjType = drawingType(map, *ObjCell);
                    CSprite* SprPtr = map->Sprites[
                        map->Objects[ObjCell->ObjectIndex].TypeID];
                    if (ObjType->PlacementMask[CObjectType::_getBitPos(
                            ObjCell->CellX, ObjCell->CellY)]
                        && !ObjType->IsUnderlay) {
                        if (gbDrawingPuzzle) {
                            if (isPuzzleScenery(ObjType->Type)) {
                                SprPtr->DrawAdvObj(
                                    (map->Objects[ObjCell->ObjectIndex].frameOffset + animCtr)
                                        % SprPtr->GetNumFrames(),
                                    tilex + (ObjType->Width - ObjCell->CellX - 1)
                                        * ADV_TILE_SIZE,
                                    tiley + (ObjType->Height - ObjCell->CellY - 1)
                                        * ADV_TILE_SIZE,
                                    tilew, tileh, gpWindowManager->screenBitmap,
                                    baseX, baseY + ADVENTURE_SCREEN_Y, false);
                            }
                        } else if (Era::flaggedSite(ObjType->Type)) {
                            SprPtr->DrawAdvObjWithFlag(
                                (map->Objects[ObjCell->ObjectIndex].frameOffset + animCtr)
                                    % SprPtr->GetNumFrames(),
                                tilex + (ObjType->Width - ObjCell->CellX - 1)
                                    * ADV_TILE_SIZE,
                                tiley + (ObjType->Height - ObjCell->CellY - 1)
                                    * ADV_TILE_SIZE,
                                tilew, tileh, gpWindowManager->screenBitmap,
                                baseX, baseY + ADVENTURE_SCREEN_Y,
                                gGamePalette->Palette[ADV_PLAYER_COLOR_BASE
                                    + Era::siteHolder(ObjCell->ObjectIndex)], false);
                        } else if (hasFlag(ObjType->Type)) {
                            CObject* Obj = &map->Objects[ObjCell->ObjectIndex];
                            i32 triggerX;
                            i32 triggerY;
                            Obj->FindTrigger(triggerX, triggerY);
                            NewmapCell* triggerCell =
                                GetCell(type_point(triggerX, triggerY, z));
                            i32 owner = GetFlaggedObjectOwner(triggerCell);

                            SprPtr->DrawAdvObjWithFlag(
                                (map->Objects[ObjCell->ObjectIndex].frameOffset + animCtr)
                                    % SprPtr->GetNumFrames(),
                                tilex + (ObjType->Width - ObjCell->CellX - 1)
                                    * ADV_TILE_SIZE,
                                tiley + (ObjType->Height - ObjCell->CellY - 1)
                                    * ADV_TILE_SIZE,
                                tilew, tileh, gpWindowManager->screenBitmap,
                                baseX, baseY + ADVENTURE_SCREEN_Y,
                                gGamePalette->Palette[ADV_PLAYER_COLOR_BASE + owner], false);
                        } else if (ObjCell->ObjectIndex == monAttackObjIndex) {
                            SprPtr = monAttackSprites;
                            SprPtr->DrawAdvObj(
                                monAttackSpriteIndex * 2 + monAttackFlip,
                                tilex + (ObjType->Width - ObjCell->CellX - 1)
                                    * ADV_TILE_SIZE,
                                tiley + (ObjType->Height - ObjCell->CellY - 1)
                                    * ADV_TILE_SIZE,
                                tilew, tileh, gpWindowManager->screenBitmap,
                                baseX, baseY + ADVENTURE_SCREEN_Y, false);
                        } else {
                            SprPtr->DrawAdvObj(
                                (map->Objects[ObjCell->ObjectIndex].frameOffset + animCtr)
                                    % SprPtr->GetNumFrames(),
                                tilex + (ObjType->Width - ObjCell->CellX - 1)
                                    * ADV_TILE_SIZE,
                                tiley + (ObjType->Height - ObjCell->CellY - 1)
                                    * ADV_TILE_SIZE,
                                tilew, tileh, gpWindowManager->screenBitmap,
                                baseX, baseY + ADVENTURE_SCREEN_Y, false);
                        }
                    }
                }
            }

            if (foundHero || foundBoat) {
                i32 partLow;
                i32 partHigh;
                i32 part;
                if (row == OBJECT_DRAW_LAYER_HERO_FRONT) {
                    partLow = 0;
                    partHigh = HERO_BOAT_COLUMNS - 1;
                } else if (row == OBJECT_DRAW_LAYER_HERO_BACK) {
                    partLow = HERO_BOAT_COLUMNS;
                    partHigh = HERO_BOAT_PARTS - 1;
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
                && destY == gScreen.heroRow - 1 && cursorVisible && !gbDrawingPuzzle) {
                if (destX == gScreen.heroColumn - 1)
                    DrawCursor(0, 0);
                if (destX == gScreen.heroColumn)
                    DrawCursor(1, 0);
                if (destX == gScreen.heroColumn + 1)
                    DrawCursor(2, 0);
            }
            if (row == OBJECT_DRAW_LAYER_HERO_FRONT
                && destY == gScreen.heroRow
                && cursorVisible && !gbDrawingPuzzle) {
                if (destX == gScreen.heroColumn - 1)
                    DrawCursor(0, 1);
                if (destX == gScreen.heroColumn)
                    DrawCursor(1, 1);
                if (destX == gScreen.heroColumn + 1)
                    DrawCursor(2, 1);
            }
        }
        return;
    }

    if (foundHero || foundBoat) {
        i32 partLow;
        i32 partHigh;
        i32 part;

        partLow = 0;
        partHigh = HERO_BOAT_PARTS - 1;
        for (part = partLow; part <= partHigh; ++part) {
            if (heroParts[part].IsValid)
                DrawHeroPart(part, heroParts[part], baseX, baseY,
                             tilex, tiley, tilew, tileh);
            if (boatParts[part].IsValid)
                DrawBoatPart(part, boatParts[part], baseX, baseY,
                             tilex, tiley, tilew, tileh);
        }
    }

    if (destY == gScreen.heroRow - 1) {
        if (cursorVisible && !gbDrawingPuzzle) {
            if (destX == gScreen.heroColumn - 1)
                DrawCursor(0, 0);
            if (destX == gScreen.heroColumn)
                DrawCursor(1, 0);
            if (destX == gScreen.heroColumn + 1)
                DrawCursor(2, 0);
        }
    }
    // Retail bug: the selected hero is drawn last. The hero's lower half
    // covers the top of another hero or ship standing on the tile below.
    if (destY == gScreen.heroRow) {
        if (cursorVisible && !gbDrawingPuzzle) {
            if (destX == gScreen.heroColumn - 1)
                DrawCursor(0, 1);
            if (destX == gScreen.heroColumn)
                DrawCursor(1, 1);
            if (destX == gScreen.heroColumn + 1)
                DrawCursor(2, 1);
        }
    }
}

// Never read.
// Both scan results start out false.
void advManager::DrawAdvObjShadow(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;
    NewmapCell* thisCell;
    i32 tilex;
    i32 tiley;
    i32 tilew;
    i32 tileh;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    thisCell = GetCell(type_point(srcX, srcY, z));
    baseX = destX * ADV_TILE_SIZE + scrollX;
    baseY = destY * ADV_TILE_SIZE + scrollY;
    tilex = 0;
    tiley = 0;
    tilew = ADV_TILE_SIZE;
    tileh = ADV_TILE_SIZE;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += -baseX + ADVENTURE_VIEW_LEFT;
        tilew -= -baseX + ADVENTURE_VIEW_LEFT;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley += -baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > gScreen.mapViewRight)
        tilew = gScreen.mapViewRight - baseX;
    if (baseY + tileh > gScreen.MapViewHeight())
        tileh = gScreen.MapViewHeight() - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    TDrawParts heroParts[HERO_BOAT_PARTS];
    TDrawParts boatParts[HERO_BOAT_PARTS];
    bool foundHero = false;
    bool foundBoat = false;
    foundHero = ScanForHeroOrBoat(srcX, srcY, z, HERO, heroParts);
    foundBoat = ScanForHeroOrBoat(srcX, srcY, z, BOAT, boatParts);

    for (i32 numObj = 0; numObj < thisCell->ObjectCellList.size(); ++numObj) {
        NewmapCell::TObjectCell* ObjCell = &thisCell->ObjectCellList[numObj];
        CObjectType* ObjType = drawingType(map, *ObjCell);
        CSprite* SprPtr = map->Sprites[
            map->Objects[ObjCell->ObjectIndex].TypeID];

        if (ObjType->ShadowMask[CObjectType::_getBitPos(
                ObjCell->CellX, ObjCell->CellY)]
                // "game bug fixes extended.dll" (0x41175B): flat objects throw them too.
                && (!ObjType->IsUnderlay || Era::plugins())) {
            if (gbDrawingPuzzle) {
                if (isPuzzleScenery(ObjType->Type)) {
                    SprPtr->DrawAdvObjShadow(
                        (map->Objects[ObjCell->ObjectIndex].frameOffset
                         + animCtr)
                            % SprPtr->GetNumFrames(),
                        tilex + (ObjType->Width - ObjCell->CellX - 1) * ADV_TILE_SIZE,
                        tiley + (ObjType->Height - ObjCell->CellY - 1) * ADV_TILE_SIZE,
                        tilew, tileh, gpWindowManager->screenBitmap,
                        baseX, baseY + ADVENTURE_SCREEN_Y, false);
                }
            } else {
                if (ObjCell->ObjectIndex == monAttackObjIndex) {
                    SprPtr = monAttackSprites;
                    SprPtr->DrawAdvObjShadow(
                        monAttackSpriteIndex * 2 + monAttackFlip,
                        tilex + (ObjType->Width - ObjCell->CellX - 1) * ADV_TILE_SIZE,
                        tiley + (ObjType->Height - ObjCell->CellY - 1) * ADV_TILE_SIZE,
                        tilew, tileh, gpWindowManager->screenBitmap,
                        baseX, baseY + ADVENTURE_SCREEN_Y, false);
                } else {
                    SprPtr->DrawAdvObjShadow(
                        (map->Objects[ObjCell->ObjectIndex].frameOffset
                         + animCtr)
                            % SprPtr->GetNumFrames(),
                        tilex + (ObjType->Width - ObjCell->CellX - 1) * ADV_TILE_SIZE,
                        tiley + (ObjType->Height - ObjCell->CellY - 1) * ADV_TILE_SIZE,
                        tilew, tileh, gpWindowManager->screenBitmap,
                        baseX, baseY + ADVENTURE_SCREEN_Y, false);
                }
            }
        }
    }

    if (destY == gScreen.heroRow - 1 && cursorVisible && !gbDrawingPuzzle) {
        if (destX == gScreen.heroColumn - 1)
            DrawCursorShadow(0, 0);
        if (destX == gScreen.heroColumn)
            DrawCursorShadow(1, 0);
        if (destX == gScreen.heroColumn + 1)
            DrawCursorShadow(2, 0);
    }
    if (destY == gScreen.heroRow && cursorVisible && !gbDrawingPuzzle) {
        if (destX == gScreen.heroColumn - 1)
            DrawCursorShadow(0, 1);
        if (destX == gScreen.heroColumn)
            DrawCursorShadow(1, 1);
        if (destX == gScreen.heroColumn + 1)
            DrawCursorShadow(2, 1);
    }

    if (foundHero || foundBoat) {
        i32 partLow = 0;
        i32 partHigh = HERO_BOAT_PARTS - 1;
        i32 part;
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

void advManager::DrawRiver(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;
    NewmapCell* thisCell;
    i32 tilex;
    i32 tiley;
    i32 tilew;
    i32 tileh;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    thisCell = GetCell(type_point(srcX, srcY, z));
    if (!thisCell->RiverSet)
        return;

    baseX = destX * ADV_TILE_SIZE + scrollX;
    baseY = destY * ADV_TILE_SIZE + scrollY;
    tilex = 0;
    tiley = 0;
    tilew = ADV_TILE_SIZE;
    tileh = ADV_TILE_SIZE;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += -baseX + ADVENTURE_VIEW_LEFT;
        tilew -= -baseX + ADVENTURE_VIEW_LEFT;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley += -baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > gScreen.mapViewRight)
        tilew = gScreen.mapViewRight - baseX;
    if (baseY + tileh > gScreen.MapViewHeight())
        tileh = gScreen.MapViewHeight() - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    riverTileset[thisCell->RiverSet]->DrawTile(
        thisCell->RiverIndex, tilex, tiley, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
        thisCell->RiverFlippedHorizontal,
        thisCell->RiverFlippedVertical);
}

// Roads sit half a tile below their terrain. Clip the last row to the map.
void advManager::DrawRoad(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;
    NewmapCell* thisCell;
    i32 tilex;
    i32 tiley;
    i32 tilew;
    i32 tileh;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    thisCell = GetCell(type_point(srcX, srcY, z));
    if (!thisCell->RoadSet)
        return;

    baseX = destX * ADV_TILE_SIZE + scrollX;
    // Roads join the centers of adjacent tiles. Start half a tile
    // down and clip that half again at the southern edge.
    baseY = destY * ADV_TILE_SIZE + scrollY + ADV_TILE_SIZE / 2;
    tilex = 0;
    tiley = 0;
    tilew = ADV_TILE_SIZE;
    tileh = ADV_TILE_SIZE;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += -baseX + ADVENTURE_VIEW_LEFT;
        tilew -= -baseX + ADVENTURE_VIEW_LEFT;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley += -baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > gScreen.mapViewRight)
        tilew = gScreen.mapViewRight - baseX;
    if (baseY + tileh > gScreen.MapViewHeight())
        tileh = gScreen.MapViewHeight() - baseY;
    // The lower half of a last-row road would hang below the map; HD's
    // view can show what lies there, so it draws the road whole.
    if (srcY == MAP_HEIGHT - 1 && !gHDOptions.active)
        tileh -= ADV_TILE_SIZE / 2;
    if (tilew <= 0 || tileh <= 0)
        return;

    roadTileset[thisCell->RoadSet]->DrawTile(
        thisCell->RoadIndex, tilex, tiley, tilew, tileh,
        gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
        thisCell->RoadFlippedHorizontal,
        thisCell->RoadFlippedVertical);
}

void advManager::DrawArrowShadow(i32 srcX, i32 srcY, i32 z, i32 destX,
                                 i32 destY)
{
    i32 arrow;
    i32 baseX;
    i32 baseY;
    i32 tilex;
    i32 tiley;
    i32 tilew;
    i32 tileh;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    arrow = GetRouteArray(srcX, srcY, z);
    if (!arrow)
        return;

    baseX = destX * ADV_TILE_SIZE + scrollX;
    baseY = destY * ADV_TILE_SIZE + scrollY;
    tilex = 0;
    tiley = 0;
    tilew = ADV_TILE_SIZE;
    tileh = ADV_TILE_SIZE;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += -baseX + ADVENTURE_VIEW_LEFT;
        tilew -= -baseX + ADVENTURE_VIEW_LEFT;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley += -baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > gScreen.mapViewRight)
        tilew = gScreen.mapViewRight - baseX;
    if (baseY + tileh > gScreen.MapViewHeight())
        tileh = gScreen.MapViewHeight() - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    arrowTileset->DrawTileShadow(arrow - 1, tilex, tiley, tilew, tileh,
                                 gpWindowManager->screenBitmap, baseX,
                                 baseY + ADVENTURE_SCREEN_Y, false, false);
}

void advManager::DrawArrow(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 arrow;
    i32 baseX;
    i32 baseY;
    i32 tilex;
    i32 tiley;
    i32 tilew;
    i32 tileh;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    arrow = GetRouteArray(srcX, srcY, z);
    if (!arrow)
        return;

    baseX = destX * ADV_TILE_SIZE + scrollX;
    baseY = destY * ADV_TILE_SIZE + scrollY;
    tilex = 0;
    tiley = 0;
    tilew = ADV_TILE_SIZE;
    tileh = ADV_TILE_SIZE;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += -baseX + ADVENTURE_VIEW_LEFT;
        tilew -= -baseX + ADVENTURE_VIEW_LEFT;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley += -baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > gScreen.mapViewRight)
        tilew = gScreen.mapViewRight - baseX;
    if (baseY + tileh > gScreen.MapViewHeight())
        tileh = gScreen.MapViewHeight() - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    arrowTileset->DrawTile(arrow - 1, tilex, tiley, tilew, tileh,
                           gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
                           false, false);
}

void advManager::DrawShroud(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH
        || (srcY >= MAP_HEIGHT && !gbAllBlack))
        return;

    i32 baseX;
    i32 baseY;
    i32 iCloudType = 0;
    bool bCloudCover = false;
    bool bCloudFlip = false;

    baseX = destX * ADV_TILE_SIZE + scrollX;
    baseY = destY * ADV_TILE_SIZE + scrollY;
    i32 tilex = 0;
    i32 tiley = 0;
    i32 tilew = ADV_TILE_SIZE;
    i32 tileh = ADV_TILE_SIZE;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += -baseX + ADVENTURE_VIEW_LEFT;
        tilew -= -baseX + ADVENTURE_VIEW_LEFT;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley += -baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > gScreen.mapViewRight)
        tilew = gScreen.mapViewRight - baseX;
    if (baseY + tileh > gScreen.MapViewHeight())
        tileh = gScreen.MapViewHeight() - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    if (gbAllBlack || !(GetMapExtra(srcX, srcY, z) & giCurWatchPlayerBit)) {
        bCloudCover = true;
        if (gbAllBlack)
            iCloudType = 0;
        else
            iCloudType = GetCloudLookup(srcX, srcY, z);
        if (iCloudType == 0) {
            // The adventure map and View World pick the same star tile
            // at a given location. Multiplying 0..3 by 85 gives 00,
            // 55, AA, FF in hex. Take bits 6 and 7 of the XOR.
            //
            //      x   0  1  2  3
            //    y 0   0  1  2  3
            //      1   1  0  3  2
            //      2   2  3  0  1
            //      3   3  2  1  0
            //
            // Past the fourth tile the table does not simply repeat:
            // x = 7, y = 0 gives 1.
            i32 tile_id = ((srcX * 85 ^ srcY * 85) / 64) & 3;
            starTileset->DrawShroudTile(
                tile_id, tilex, tiley, tilew, tileh,
                gpWindowManager->screenBitmap, baseX,
                baseY + ADVENTURE_SCREEN_Y, false, false);
            return;
        }
        if (iCloudType >= CLOUD_DRAW_FLIPPED_OFFSET) {
            bCloudFlip = true;
            iCloudType -= CLOUD_DRAW_FLIPPED_OFFSET;
        }
        if ((iCloudType == CLOUD_DRAW_FRAME_1 || iCloudType == CLOUD_DRAW_FRAME_5)
            && (srcX & 1))
            ++iCloudType;
        if (iCloudType == CLOUD_DRAW_FRAME_3 && (srcY & 1))
            ++iCloudType;
    } else {
        bCloudCover = false;
    }
    if (bCloudCover)
        cloudIcons->DrawShroudTile(
            iCloudType - 1, tilex, tiley, tilew, tileh,
            gpWindowManager->screenBitmap, baseX,
            baseY + ADVENTURE_SCREEN_Y, bCloudFlip, false);
}

void advManager::DrawUnderlay(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT)
        return;

    i32 baseX;
    i32 baseY;
    NewmapCell* thisCell;
    i32 tilex;
    i32 tiley;
    i32 tilew;
    i32 tileh;

    thisCell = GetCell(type_point(srcX, srcY, z));

    baseX = destX * ADV_TILE_SIZE + scrollX;
    baseY = destY * ADV_TILE_SIZE + scrollY;
    tilex = 0;
    tiley = 0;
    tilew = ADV_TILE_SIZE;
    tileh = ADV_TILE_SIZE;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += -baseX + ADVENTURE_VIEW_LEFT;
        tilew -= -baseX + ADVENTURE_VIEW_LEFT;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley += -baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > gScreen.mapViewRight)
        tilew = gScreen.mapViewRight - baseX;
    if (baseY + tileh > gScreen.MapViewHeight())
        tileh = gScreen.MapViewHeight() - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    if (thisCell->ObjectCellList.size() > 0) {
        for (i32 numObj = 0; numObj < thisCell->ObjectCellList.size();
             ++numObj) {
            NewmapCell::TObjectCell* ObjCell;
            CObjectType* ObjType;
            CSprite* SprPtr;
            ObjCell = &thisCell->ObjectCellList[numObj];
            ObjType = drawingType(map, *ObjCell);
            SprPtr = map->Sprites[
                map->Objects[ObjCell->ObjectIndex].TypeID];
            if (ObjType->IsUnderlay) {
                if (hasFlag(ObjType->Type)) {
                    CObject* Obj;
                    i32 triggerX;
                    i32 triggerY;
                    NewmapCell* triggerCell;
                    i32 owner;
                    Obj = &map->Objects[ObjCell->ObjectIndex];
                    Obj->FindTrigger(triggerX, triggerY);
                    triggerCell = GetCell(type_point(triggerX, triggerY, z));
                    owner = GetFlaggedObjectOwner(triggerCell);
                    SprPtr->DrawAdvObjWithFlag(
                        (map->Objects[ObjCell->ObjectIndex].frameOffset + animCtr)
                            % SprPtr->GetNumFrames(),
                        tilex + (ObjType->Width - ObjCell->CellX - 1) * ADV_TILE_SIZE,
                        tiley + (ObjType->Height - ObjCell->CellY - 1) * ADV_TILE_SIZE,
                        tilew, tileh, gpWindowManager->screenBitmap,
                        baseX, baseY + ADVENTURE_SCREEN_Y,
                        gGamePalette->Palette[ADV_PLAYER_COLOR_BASE + owner], false);
                } else {
                    SprPtr->DrawAdvObj(
                        (map->Objects[ObjCell->ObjectIndex].frameOffset + animCtr)
                            % SprPtr->GetNumFrames(),
                        tilex + (ObjType->Width - ObjCell->CellX - 1) * ADV_TILE_SIZE,
                        tiley + (ObjType->Height - ObjCell->CellY - 1) * ADV_TILE_SIZE,
                        tilew, tileh, gpWindowManager->screenBitmap,
                        baseX, baseY + ADVENTURE_SCREEN_Y, false);
                }
            }
        }
    }
}

// edg.def has a repeating 4 by 4 background and a one-tile frame.
// The corners have fixed frames. Each edge cycles through four.
//
//      16   20 21 22 23 ...   17      Background frames
//      32 +-----------------+ 24         0  1  2  3
//      33 |                 | 25         4  5  6  7
//      34 |       map       | 26         8  9 10 11
//      35 |                 | 27        12 13 14 15
//      .. +-----------------+ ..
//      19   28 29 30 31 ...   18
//
// Adding 16 keeps negative view coordinates positive before % 4.
void advManager::DrawGround(i32 srcX, i32 srcY, i32 z, i32 destX, i32 destY)
{
    i32 baseX;
    i32 baseY;
    NewmapCell* thisCell;
    i32 tilex;
    i32 tiley;
    i32 tilew;
    i32 tileh;
    i32 iTile;

    thisCell = GetCell(type_point(srcX, srcY, z));
    baseX = destX * ADV_TILE_SIZE + scrollX;
    baseY = destY * ADV_TILE_SIZE + scrollY;
    tilex = 0;
    tiley = 0;
    tilew = ADV_TILE_SIZE;
    tileh = ADV_TILE_SIZE;

    if (baseX < ADVENTURE_VIEW_LEFT) {
        tilex += -baseX + ADVENTURE_VIEW_LEFT;
        tilew -= -baseX + ADVENTURE_VIEW_LEFT;
        baseX = ADVENTURE_VIEW_LEFT;
    }
    if (baseY < 0) {
        tiley += -baseY;
        tileh -= -baseY;
        baseY = 0;
    }
    if (baseX + tilew > gScreen.mapViewRight)
        tilew = gScreen.mapViewRight - baseX;
    if (baseY + tileh > gScreen.MapViewHeight())
        tileh = gScreen.MapViewHeight() - baseY;
    if (tilew <= 0 || tileh <= 0)
        return;

    if (srcX < 0 || srcY < 0 || srcX >= MAP_WIDTH || srcY >= MAP_HEIGHT) {
        iTile = -1;
        if (srcX == -1) {
            if (srcY == -1)
                iTile = 16;
            else if (srcY == MAP_HEIGHT)
                iTile = 19;
            else if (srcY >= 0 && srcY < MAP_HEIGHT)
                iTile = ((srcY + 16) & 3) + 32;
        } else if (srcX == MAP_WIDTH) {
            if (srcY == -1)
                iTile = 17;
            else if (srcY == MAP_HEIGHT)
                iTile = 18;
            else if (srcY >= 0 && srcY < MAP_HEIGHT)
                iTile = ((srcY + 16) & 3) + 24;
        } else if (srcY == -1) {
            if (srcX >= 0 && srcX < MAP_WIDTH)
                iTile = ((srcX + 16) & 3) + 20;
        } else if (srcY == MAP_HEIGHT) {
            // Retail bug: the bottom edge uses the height as its x limit.
            // All maps are square.
            if (srcX >= 0 && srcX < MAP_HEIGHT)
                iTile = ((srcX + 16) & 3) + 28;
        }

        // Farther out a 4 x 4 block of tiles repeats. The offset keeps
        // the operands positive: the view reaches at most one cell more
        // than the hero's view cell past the map's edge. The original
        // view's offset keeps the block in step with the map; the
        // high-resolution layout adds that reach, so the block shifts
        // with the view's size.
        if (iTile == -1) {
            const i32 blockSize = 4;
            const i32 originalOffset = 16;
            const i32 pastHeroCell = 2;
            const i32 offsetX = gScreen.highResolutionLayout
                ? gScreen.heroColumn + pastHeroCell : originalOffset;
            const i32 offsetY = gScreen.highResolutionLayout
                ? gScreen.heroRow + pastHeroCell : originalOffset;
            iTile = (srcX + offsetX) % blockSize
                + ((srcY + offsetY) % blockSize) * blockSize;
        }

        borderTileset->DrawTile(
            iTile, tilex, tiley, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            false, false);
    } else {
        groundTileset[thisCell->GroundSet]->DrawTile(
            thisCell->GroundIndex, tilex, tiley, tilew, tileh,
            gpWindowManager->screenBitmap, baseX, baseY + ADVENTURE_SCREEN_Y,
            thisCell->GroundFlippedHorizontal,
            thisCell->GroundFlippedVertical);
    }
}

NewmapCell* advManager::GetCell(i32 x, i32 y, i32 z)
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

// The entry of a terrain's palette that colours blocked scenery on the radar.
enum { RADAR_SCENERY_COLOR = 9 };

// The radar's pixels, 16-bit or 32-bit (truecolor.h). Its colours are
// 16-bit and widened for a 32-bit screen.
static inline void PutRadarPixel(u16* pixel, i32 offset,
                                 u16 color)
{
    if (TrueColorScreen())
        reinterpret_cast<TPixel32*>(pixel)[offset] = Pixel32FromRGB565(color);
    else
        pixel[offset] = color;
}

static inline u16* NextRadarPixel(u16* pixel, i32 count)
{
    return reinterpret_cast<u16*>(
        reinterpret_cast<u8*>(pixel) + count * ScreenPixelSize());
}

// The radar fits every map into 144 pixels. On a large map, three
// tiles span four pixels. The extra pixel goes to the first column
// of each group and the last row; the HD edition doubles the first
// row, too.
//
//   map size          36   72   108   144
//   pixels per tile    4    2   4/3     1
//
//   On a large map, tiles a..i of a 3 x 3 group fill 4 x 4 pixels:
//
//     original         HD edition
//
//     a a b c          a a b c
//     d d e f          a a b c
//     g g h i          d d e f
//     g g h i          g g h i
//
//   On ERA's maps above 144, several tiles share a pixel (era_maps.h).
void advManager::UpdateRadar(type_point origin, bool updateFlag,
                             bool bPartialUpdate, bool view_mines,
                             bool view_heros, bool view_towns)
{
    i32 x, y;
    i32 xTwoThirds, yTwoThirds;
    i32 ulX, ulY, brX, brY;
    u16 color = 0;
    i32 siteHolder = NO_PLAYER;
    u16* radarRowStart;
    u16* curRadar;
    // Rows of the screen bitmap, in pixels.
    const i32 rowPixels = gpWindowManager->screenBitmap->GetPitch()
                        / ScreenPixelSize();
    NewmapCell* currCell;
    i32 xOffset;
    i32 radar_x = advWindow->RadarWidget->x;
    i32 radar_y = advWindow->RadarWidget->y;
    i32 radar_w = advWindow->RadarWidget->width;
    i32 radar_h = advWindow->RadarWidget->height;

    // Retail bug: a change that arrives while a window is open is skipped
    // here and not made up for. After the quest log is closed, the minimap
    // keeps its old state until something else redraws it.
    if (gbRemoteOn && !gpCurPlayer->IsLocalHuman()) {
        CNetMsgHandler* pNetMsgHandler = pDPlay->GetNetMsgHandler();
        if (pNetMsgHandler && pNetMsgHandler->IsInPopup() && !gbInReplay
            && !gbInViewWorld)
            return;
    }

    ulX = 0;
    ulY = 0;
    brX = MAP_WIDTH - 1;
    brY = MAP_HEIGHT - 1;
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

    i32 current_hero_x = -1;
    i32 current_hero_y = -1;
    const hero* current_hero = gpGame->GetHero(player->currHero);
    if (current_hero && current_hero->mapZ == origin.z) {
        current_hero_x = current_hero->mapX;
        current_hero_y = current_hero->mapY;
    }

    xTwoThirds = yTwoThirds = 0;
    // yTwoThirds is one ahead while a row is drawn.
    const bool hdRadar = HasHDRadar();
    const i32 doubledRow = hdRadar ? 1 : 0;
    const bool largeMap = Era::hugeMap();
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

    i32 playerBit = giCurWatchPlayerBit;
    for (y = ulY; y <= brY; y++) {
        curRadar = NextRadarPixel(radarRowStart, xOffset);
        // Pitch counts bytes, while each radar pixel is a word.
        switch (MAP_HEIGHT) {
        case MAP_DIMENSION_SMALL:
            radarRowStart = reinterpret_cast<u16*>(
                reinterpret_cast<u8*>(radarRowStart)
                + 4 * gpWindowManager->screenBitmap->GetPitch());
            break;
        case MAP_DIMENSION_MEDIUM:
            radarRowStart = reinterpret_cast<u16*>(
                reinterpret_cast<u8*>(radarRowStart)
                + 2 * gpWindowManager->screenBitmap->GetPitch());
            break;
        case MAP_DIMENSION_LARGE:
            radarRowStart = reinterpret_cast<u16*>(
                reinterpret_cast<u8*>(radarRowStart)
                + gpWindowManager->screenBitmap->GetPitch());
            if (++yTwoThirds > 2)
                yTwoThirds = 0;
            if (yTwoThirds == doubledRow) {
                radarRowStart = reinterpret_cast<u16*>(
                    reinterpret_cast<u8*>(radarRowStart)
                    + gpWindowManager->screenBitmap->GetPitch());
            }
            break;
        case MAP_DIMENSION_EXTRA_LARGE:
            radarRowStart = reinterpret_cast<u16*>(
                reinterpret_cast<u8*>(radarRowStart)
                + gpWindowManager->screenBitmap->GetPitch());
            break;
        }
        i32 z = origin.z;
        bool visible;

        for (x = ulX; x <= brX; x++) {
            currCell = map->cell(x, y, z);

            visible =
                !gbAllBlack
                && (GetMapExtra(x, y, z) & playerBit) && x >= 0
                && y >= 0 && x < MAP_WIDTH && y < MAP_HEIGHT;
            if (view_mines && currCell->type == MINE)
                visible = true;
            const bool showHero = currCell->type == HERO && !Era::hiddenVisitor(currCell,giCurWatchPlayer);
            if (view_heros && showHero)
                visible = true;
            if (view_towns && currCell->type == TOWN)
                visible = true;

            if (!visible) {
                color = 0;
            } else {
                // Terrain uses palette entry 8. Blocked scenery uses 9.
                color = groundTileset[currCell->GroundSet]->GetPaletteColor(8);
                if (x == current_hero_x && y == current_hero_y) {
                    color = gGamePalette->Palette[
                        ADV_PLAYER_COLOR_BASE + current_hero->playerOwner];
                } else if (showHero && currCell->is_trigger) {
                    i32 owner = gpGame->heroAllocInfo[currCell->extraInfo];
                    color = gGamePalette->Palette[ADV_PLAYER_COLOR_BASE + owner];
                } else if (Era::siteCovers(currCell, siteHolder)) {
                    color = gGamePalette->Palette[ADV_PLAYER_COLOR_BASE + siteHolder];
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
                    case TERRAIN_ROCK:
                    case TERRAIN_ROCK_2:
                    case TERRAIN_REEF:
                    case TERRAIN_REEF_2:
                        // The original leaves these out, so rocks and reefs
                        // look like open ground. The HD edition shows them.
                        if (hdRadar && !currCell->Passable)
                            color = groundTileset[currCell->GroundSet]
                                         ->GetPaletteColor(RADAR_SCENERY_COLOR);
                        break;
                    case TOWN: {
                        if (currCell->Passable && !currCell->is_trigger)
                            break;
                        NewmapCell* trigger_cell = currCell->get_trigger_cell();
                        if (!trigger_cell)
                            break;
                        i32 owner = gpGame->townPool[
                            trigger_cell->get_map_extraInfo()].playerOwner;
                        color = gGamePalette->Palette[ADV_PLAYER_COLOR_BASE + owner];
                        break;
                    }
                    case LIGHTHOUSE:
                    case MINE: {
                        if (currCell->Passable && !currCell->is_trigger)
                            break;
                        NewmapCell* trigger_cell = currCell->get_trigger_cell();
                        if (!trigger_cell)
                            break;
                        i32 owner = gpGame->minePool[
                            trigger_cell->get_map_extraInfo()].playerOwner;
                        color = gGamePalette->Palette[ADV_PLAYER_COLOR_BASE + owner];
                        break;
                    }
                    case CREATURE_GENERATOR_1:
                    case CREATURE_GENERATOR_4: {
                        if (currCell->Passable && !currCell->is_trigger)
                            break;
                        NewmapCell* trigger_cell = currCell->get_trigger_cell();
                        if (!trigger_cell)
                            break;
                        i32 generator_id = trigger_cell->get_map_extraInfo();
                        generator* this_generator =
                            &gpGame->generatorPool[generator_id];
                        i32 owner = this_generator->get_owner();
                        color = gGamePalette->Palette[ADV_PLAYER_COLOR_BASE + owner];
                        break;
                    }
                    case GARRISON: {
                        if (currCell->Passable && !currCell->is_trigger)
                            break;
                        NewmapCell* trigger_cell = currCell->get_trigger_cell();
                        if (!trigger_cell)
                            break;
                        i32 owner = gpGame->garrisonPool[
                            trigger_cell->get_map_extraInfo()].playerOwner;
                        color = gGamePalette->Palette[ADV_PLAYER_COLOR_BASE + owner];
                        break;
                    }
                    case SHIPYARD: {
                        if (currCell->Passable && !currCell->is_trigger)
                            break;
                        NewmapCell* trigger_cell = currCell->get_trigger_cell();
                        if (!trigger_cell)
                            break;
                        u32 temp = trigger_cell->get_map_extraInfo();
                        ExtraInfoUnion cell_union;
                        cell_union.extraInfo = temp;
                        i32 owner = cell_union.shipyard_info.owner;
                        color = gGamePalette->Palette[ADV_PLAYER_COLOR_BASE + owner];
                        break;
                    }
                    default:
                        // Keep the ground tile's radar color.
                        break;
                    }
                }
            }

            // The last tile of a pixel stays.
            if (largeMap) {
                PutRadarPixel(gpWindowManager->screenBitmap->GetMap(
                                  radar_x + Era::radarPixel(x, radar_w, MAP_WIDTH),
                                  radar_y + Era::radarPixel(y, radar_h, MAP_HEIGHT)),
                              0, color);
                continue;
            }

            // A map cell covers a block of radar pixels; its rows are
            // a pitch apart, as the radar's rows are.
            switch (MAP_HEIGHT) {
            case MAP_DIMENSION_SMALL:
                PutRadarPixel(curRadar, 0, color);
                PutRadarPixel(curRadar, 1, color);
                PutRadarPixel(curRadar, 2, color);
                PutRadarPixel(curRadar, 3, color);
                PutRadarPixel(curRadar, rowPixels, color);
                PutRadarPixel(curRadar, rowPixels + 1, color);
                PutRadarPixel(curRadar, rowPixels + 2, color);
                PutRadarPixel(curRadar, rowPixels + 3, color);
                PutRadarPixel(curRadar, 2 * rowPixels, color);
                PutRadarPixel(curRadar, 2 * rowPixels + 1, color);
                PutRadarPixel(curRadar, 2 * rowPixels + 2, color);
                PutRadarPixel(curRadar, 2 * rowPixels + 3, color);
                PutRadarPixel(curRadar, 3 * rowPixels, color);
                PutRadarPixel(curRadar, 3 * rowPixels + 1, color);
                PutRadarPixel(curRadar, 3 * rowPixels + 2, color);
                PutRadarPixel(curRadar, 3 * rowPixels + 3, color);
                curRadar = NextRadarPixel(curRadar, 4);
                break;
            case MAP_DIMENSION_MEDIUM:
                PutRadarPixel(curRadar, 0, color);
                PutRadarPixel(curRadar, 1, color);
                PutRadarPixel(curRadar, rowPixels, color);
                PutRadarPixel(curRadar, rowPixels + 1, color);
                curRadar = NextRadarPixel(curRadar, 2);
                break;
            case MAP_DIMENSION_LARGE:
                if (xTwoThirds) {
                    if (yTwoThirds != doubledRow) {
                        PutRadarPixel(curRadar, 0, color);
                        curRadar = NextRadarPixel(curRadar, 1);
                    } else {
                        PutRadarPixel(curRadar, 0, color);
                        PutRadarPixel(curRadar, rowPixels, color);
                        curRadar = NextRadarPixel(curRadar, 1);
                    }
                } else {
                    if (yTwoThirds != doubledRow) {
                        PutRadarPixel(curRadar, 0, color);
                        PutRadarPixel(curRadar, 1, color);
                        curRadar = NextRadarPixel(curRadar, 2);
                    } else {
                        PutRadarPixel(curRadar, 0, color);
                        PutRadarPixel(curRadar, 1, color);
                        PutRadarPixel(curRadar, rowPixels, color);
                        PutRadarPixel(curRadar, rowPixels + 1, color);
                        curRadar = NextRadarPixel(curRadar, 2);
                    }
                }
                if (++xTwoThirds > 2)
                    xTwoThirds = 0;
                break;
            case MAP_DIMENSION_EXTRA_LARGE:
                PutRadarPixel(curRadar, 0, color);
                curRadar = NextRadarPixel(curRadar, 1);
                break;
            }
        }
    }

    // Retail bug: a large map uses frame 10 at both full and far zoom.
    // Frame 8 is never selected.
    i32 frame = -1;
    float fMultiplier;
    i32 bSkipMarkerDraw = 0;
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
    // ERA brings a sprite with seven sizes of maps for each scale ("XXL.era" 0x10001FB0):
    //
    //     0 | 1 ... 7 | 8 ... 14 | 15 ... 21 | 22 ... 28
    //         map       view of the world: full, middle, far
    //
    // A frame without pixels stands for a map that is in view as a whole.
    enum { RadarFullView = 7, RadarMiddleView = 14, RadarFarView = 21, RadarFrames = 29 };
    if (radarIcons->GetNumFrames(0) == RadarFrames && MAP_HEIGHT % MAP_DIMENSION_SMALL == 0
        && MAP_HEIGHT <= MAP_DIMENSION_GIANT) {
        frame = MAP_HEIGHT / MAP_DIMENSION_SMALL;
        if (gbInViewWorld)
            frame += giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_FULL ? RadarFullView
                     : giViewWorldScaleFloat == VIEW_WORLD_TILE_SCALE_MID ? RadarMiddleView : RadarFarView;
        bSkipMarkerDraw = !radarIcons->GetCroppedWidth(0, frame) || !radarIcons->GetCroppedHeight(0, frame);
    }

    if (largeMap)
        fMultiplier = Era::radarScale(radar_w, MAP_HEIGHT);

    // Clip the view marker when the origin is outside the map.
    i32 spr_x = origin.x < 0 ? origin.x * (-fMultiplier) : 0;
    i32 spr_y = origin.y < 0 ? origin.y * (-fMultiplier) : 0;

    i32 spr_w = radarIcons->GetWidth() - spr_x;
    i32 spr_h = radarIcons->GetHeight() - spr_y;

    i32 scr_x = origin.x < 0 ? radar_x : origin.x * fMultiplier + radar_x;
    i32 scr_y = origin.y < 0 ? radar_y : origin.y * fMultiplier + radar_y;

    if (scr_x + radarIcons->GetWidth() > radar_x + radar_w)
        spr_w -= scr_x + radarIcons->GetWidth() - (radar_x + radar_w);
    if (scr_y + radarIcons->GetHeight() > radar_y + radar_h)
        spr_h -= scr_y + radarIcons->GetHeight() - (radar_y + radar_h);
    if (spr_w < 0)
        spr_w = 0;
    if (spr_h < 0)
        spr_h = 0;

    // The high-resolution layout and the 32-bit modes frame what the view
    // really shows, with the interface's lines.
    const bool hasOwnFrame = radarFrameRow && radarFrameColumn
        && hdRadar;
    if (hasOwnFrame || gScreen.stretchX != 0 || gScreen.stretchY != 0)
        DrawRadarViewFrame(origin, radar_x, radar_y, radar_w, radar_h);
    else if (!bSkipMarkerDraw)
        radarIcons->DrawInterface(frame, spr_x, spr_y, spr_w, spr_h,
                                  gpWindowManager->screenBitmap, scr_x, scr_y,
                                  false);

    if (updateFlag)
        gpWindowManager->UpdateScreen(radar_x, radar_y, radar_w, radar_h);
}

// The radar's fixed marker frames fit only the 800 x 600 view. A larger
// screen outlines the part of the map its view shows instead, sized from
// the screen and the zoom. A frame that would be twice the radar's size
// or more is not drawn. Outside View World the outline is laid out at
// full size and then cut to the radar, so an edge past the radar is
// missing. Its sides are the interface's dashed lines, which start at the
// frame's left and top edges:
//
//     (left, top)  row ->
//          + - - - - - - +
//   column |             |
//     |    |             |
//     v    + - - - - - - +
//
// Without them the sides are white.
void advManager::DrawRadarViewFrame(type_point origin, i32 radar_x,
                                    i32 radar_y, i32 radar_w, i32 radar_h)
{
    const i32 radarSize = ADVENTURE_RADAR_SIZE;
    const i32 maxFrame = 2 * radarSize;
    const i32 tile = gbInViewWorld ? static_cast<i32>(giViewWorldScaleFloat)
                                   : ADV_TILE_SIZE;
    // The view in cells, partly visible ones included: the screen without
    // the panel and the bar, which begin past the view's frame.
    const i32 panelWidth = LAYOUT_WIDTH - ADVENTURE_SCREEN_WIDTH;
    const i32 barHeight =
        LAYOUT_HEIGHT - ADVENTURE_VIEW_BOTTOM - TScreenGeometry::MAP_VIEW_FRAME;
    const float viewColumns = static_cast<float>(gScreen.width - panelWidth) / tile;
    const float viewRows = static_cast<float>(gScreen.height - barHeight) / tile;
    i32 frameW = static_cast<i32>(
        viewColumns * double(radarSize) / MAP_WIDTH + 0.5);
    i32 frameH = static_cast<i32>(
        viewRows * double(radarSize) / MAP_HEIGHT + 0.5);
    if (frameW >= maxFrame && frameH >= maxFrame)
        return;
    frameW = min(frameW, maxFrame);
    frameH = min(frameH, maxFrame);

    i32 left = radar_x + origin.x * radarSize / MAP_WIDTH;
    i32 top = radar_y + origin.y * radarSize / MAP_HEIGHT;
    i32 right = left + frameW - 1;
    i32 bottom = top + frameH - 1;
    const i32 radarRight = radar_x + radar_w - 1;
    const i32 radarBottom = radar_y + radar_h - 1;
    if (gbInViewWorld) {
        left = max(left, radar_x);
        top = max(top, radar_y);
        right = min(right, radarRight);
        bottom = min(bottom, radarBottom);
    }

    const u16 white = static_cast<u16>(
        Bitmap16Bit::red_mask | Bitmap16Bit::green_mask
        | Bitmap16Bit::blue_mask);
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    const i32 x0 = max(left, radar_x);
    const i32 x1 = min(right, radarRight);
    const i32 y0 = max(top, radar_y);
    const i32 y1 = min(bottom, radarBottom);
    if (x0 > x1 || y0 > y1)
        return;
    if (radarFrameRow && radarFrameRow->GetWidth() >= frameW
        && radarFrameColumn && radarFrameColumn->GetHeight() >= frameH) {
        if (top >= radar_y)
            radarFrameRow->Draw(x0 - left, 0, x1 - x0 + 1, MAP_LINE_WIDTH, screen,
                                x0, top, true);
        if (bottom <= radarBottom)
            radarFrameRow->Draw(x0 - left, 0, x1 - x0 + 1, MAP_LINE_WIDTH, screen,
                                x0, bottom, true);
        if (left >= radar_x)
            radarFrameColumn->Draw(0, y0 - top, MAP_LINE_WIDTH, y1 - y0 + 1, screen,
                                   left, y0, true);
        if (right <= radarRight)
            radarFrameColumn->Draw(0, y0 - top, MAP_LINE_WIDTH, y1 - y0 + 1, screen,
                                   right, y0, true);
        return;
    }
    // Each side is a frame one pixel thick, which keeps the white also
    // with 32-bit screen pixels.
    if (top >= radar_y)
        screen->FrameRect(x0, top, x1 - x0 + 1, MAP_LINE_WIDTH, white);
    if (bottom <= radarBottom)
        screen->FrameRect(x0, bottom, x1 - x0 + 1, MAP_LINE_WIDTH, white);
    if (left >= radar_x)
        screen->FrameRect(left, y0, MAP_LINE_WIDTH, y1 - y0 + 1, white);
    if (right <= radarRight)
        screen->FrameRect(right, y0, MAP_LINE_WIDTH, y1 - y0 + 1, white);
}

void advManager::UpdateRadar(bool updateFlag, bool bPartialUpdate,
                             bool view_mines, bool view_heroes, bool view_towns)
{
    UpdateRadar(map_origin, updateFlag, bPartialUpdate, view_mines,
                view_heroes, view_towns);
}

// Right-click information follows the trigger cell just like rollover
// text. The four player visit masks here belong to the acting player.
// Rollover text uses the local player instead.
void advManager::QuickInfo(i32 cellX, i32 cellY, i32 z)
{
    // HD shows a visible artifact's picture and name. It stands for the
    // description of ERA's "artifactInfo"; with a key held or without that
    // setting the rules are asked for the text below.
    if (ShowsAdventureHints()
        && (!Era::plugins()
            || (Era::artifactInfo() && !gpInputManager->GetCurrQuals()))) {
        const type_point point(map_origin.x + cellX, map_origin.y + cellY, z);
        if (point.is_valid() && (GetMapExtra(point) & giCurWatchPlayerBit)
            && GetCell(point)->type == ARTIFACT) {
            TQuickArtifactWindow artifactWindow(
                GetCell(point)->GetArtifactIndex(), cellX, cellY);
            artifactWindow.QuickWindowWait();
            return;
        }
    }

    char tempText[500];
    i32 infolevel;
    i32 visited;
    playerData* player = gpGame->GetLocalPlayer();
    const i32 iPlayer = gpGame->GetLocalPlayerGamePos();
    const i32 playerBit = 1 << iPlayer;
    hero* currHero = gpGame->GetHero(player->currHero);

    type_point map_point(map_origin.x + cellX,
                        map_origin.y + cellY, z);

    if (!map_point.is_valid()) {
        strcpy(gText, (*GameText)[GENERAL_TEXT_MAP_BORDER]);
    } else {
        NewmapCell* testCell = GetCell(map_point);

        if (!(GetMapExtra(map_point) & playerBit)) {
            strcpy(gText, (*GameText)[GENERAL_TEXT_QUICK_INFO_SHROUDED]);
        } else {
            type_cell_adjuster adjuster;
            testCell = adjuster.get_trigger_cell(testCell, cellX, cellY);
            if (testCell->type == ARTIFACT && Era::artifactInfo() && !gpInputManager->GetCurrQuals()) {
                i32 id = testCell->GetArtifactIndex();
                if (id >= 0 && id < kNumArtifacts && akArtifactTraits[id].m_description) {
                    NormalDialog(akArtifactTraits[id].m_description, NORMAL_DIALOG_POPUP,
                                 DIALOG_CENTER, DIALOG_CENTER, RES_ARTIFACT, id, const_no_resource, 0,
                                 NORMAL_DIALOG_NO_SPECIAL, 0, const_no_resource, 0);
                    return;
                }
            }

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
                        (*GameText)[GENERAL_TEXT_QUICK_INFO_DIGGABLE];
                }
                strcpy(gText, result.c_str());
                break;
            }
            case ARENA: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (currHero) {
                        visited = currHero->ArenaFlags
                            & (1U << testCell->item_id.id);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                                (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                    } else {
                        sprintf(tempText,
                                "\n\n%s",
                                (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case CREATURE_BANK:
                get_creature_bank_help_text(
                    gText, testCell, testCell->objectIndex, giCurWatchPlayer,
                    Era::bankSeparator(), true);
                break;
            case CREATURE_GENERATOR_1:
            case CREATURE_GENERATOR_4:
                dwellingHint(testCell, "\n\n");
                break;
            case DEAD_GUY: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (currHero) {
                        visited = (gpGame->player[InformedPlayer()].DeadGuyFlags
                            & (1U << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            & (1U << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                type_quest_guard& thisGuard =
                    map->m_questGuardList[testCell->extraInfo];
                strcpy(gText,
                       thisGuard.get_right_click_text(giCurWatchPlayer).c_str());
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case FOUNTAIN_OF_FORTUNE: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    // Never read.
                    // Only knowledge of this particular fountain affects the text.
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            & (1U << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                        visited = (currHero->flags & hero::HERO_FLAG_IDOL_LUCK)
                            + (currHero->flags
                               & hero::HERO_FLAG_IDOL_MORALE);
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                        visited = gpGame->player[InformedPlayer()].LeanToFlags
                            & (1U << testCell->item_id.id);
                        if (visited) {
                            sprintf(tempText,
                                    " %s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    " %s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            & (1U << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case LIGHTHOUSE: {
                strcpy(gText, gQuickViewText[testCell->type]);
                if (testCell->is_trigger) {
                    if (gpGame->minePool[testCell->extraInfo].playerOwner
                        != NO_PLAYER) {
                        sprintf(tempText,
                                "\n\n%s",
                                gOwnedByColor[gpGame->minePool[
                                    testCell->extraInfo].playerOwner]);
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
                            & (1U << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                        visited = gpGame->player[InformedPlayer()].MagicSpringFlags
                            & (1U << testCell->item_id.id);
                        if (visited && !testCell->MagicSpringIsFull()) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            & (1U << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                    visited = gpGame->player[InformedPlayer()].MysticalGardenFlags
                        & (1U << testCell->GetItemId());
                    if (visited && !testCell->GardenIsFull()) {
                        sprintf(tempText,
                                "\n\n%s",
                                (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                    } else {
                        sprintf(tempText,
                                "\n\n%s",
                                (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                                (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                    } else {
                        sprintf(tempText,
                                "\n\n%s",
                                (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            & (1U << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case MARKET_OF_TIME:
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
                        }
                        strcat(gText, tempText);
                    }
                }
                break;
            }
            case RESOURCE: {
                strcpy(gText, Era::isMithrilPile(testCell) ? "Mithril" : gResourceNames[testCell->objectIndex]);
                break;
            }
            case SEER: {
                const TSeerHut& thisHut = map->SeerHutList[testCell->extraInfo];
                strcpy(gText,
                       thisHut.get_right_click_text(iPlayer).c_str());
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                            & (1U << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                strcpy(gText, Era::kindName(testCell));
                if (testCell->is_trigger) {
                    infolevel = gpGame->GetInfoFlag(UniversityInfo, iPlayer);
                    if (infolevel && UniversityKnown(testCell->get_university(),
                                                     iPlayer)) {
                        university_skills_text(gText, "{%s}\n\n%s, %s, %s, %s",
                                               testCell->get_university());
                    } else if (infolevel) {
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
                            & (1U << testCell->item_id.id));
                        if (visited) {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                                    (*GameText)[GENERAL_TEXT_VISITED_OBJECT]);
                        } else {
                            sprintf(tempText,
                                    "\n\n%s",
                                    (*GameText)[GENERAL_TEXT_UNVISITED_OBJECT]);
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
                strcpy(gText, Era::hintName(testCell));
                break;
            }
            }
            Era::siteHint(testCell, iPlayer, true);
            const Era::Glance shown =
                Era::looking(testCell, map_point, currHero, iPlayer, true, gText, sizeof(gText));
            if (shown.kinds[0] >= 0) {
                NormalDialog(gText, NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER, shown.kinds[0], shown.numbers[0],
                             shown.kinds[1], shown.numbers[1], shown.kinds[2], shown.numbers[2],
                             shown.kinds[3], shown.numbers[3]);
                return;
            }
        }
    }

    if (giDebugLevel > 0) {
        char debugText[100];
        sprintf(debugText, "\n\nX: %3d - Y: %3d - Z: %3d",
            map_point.x, map_point.y, map_point.z);
        strncat(gText, debugText, sizeof(gText) - 1 - strlen(gText));
    }

    i32 width;
    i32 height;
    get_quickview_size(gText, &width, &height);

    i32 x = cellX * ADV_TILE_SIZE;
    i32 y = cellY * ADV_TILE_SIZE;
    if (x < ADVENTURE_VIEW_LEFT)
        x = ADVENTURE_VIEW_LEFT;
    if (y < ADVENTURE_VIEW_TOP)
        y = ADVENTURE_VIEW_TOP;
    if (x + width > gScreen.mapViewRight) {
        x = gScreen.mapViewRight - width;
    }
    if (y + height > gScreen.mapViewBottom) {
        y = gScreen.mapViewBottom - height;
    }

    NormalDialog(gText, NORMAL_DIALOG_POPUP, x, y);
}

void advManager::ClearBottomView()
{
    advWindow->ClearBottomView();
    CurrentBottomView = BVTYPE_NONE;
}

// Never read.
// The local copies of the delay constants.
void advManager::OverrideBottomView(advManager::EBottomViewType view, i32 time)
{
    const i32 MSG_TIME = 5000;
    const i32 NEWTURN_TIME = 3000;
    const i32 KINGDOM_TIME = 3000;
    const i32 HERO_TIME = 3000;
    const i32 TOWN_TIME = 3000;
    BottomViewOverride = view;
    if (view != BVTYPE_NONE && view != BVTYPE_HOLD) {
        if (time < 0) {
            switch (view) {
            case BVTYPE_NEW_TURN:
                time = NEWTURN_TIME;
                break;
            case BVTYPE_RESOURCE_MESSAGE:
                time = MSG_TIME;
                break;
            case BVTYPE_KINGDOM:
                time = KINGDOM_TIME;
                break;
            case BVTYPE_HERO:
                time = HERO_TIME;
                break;
            case BVTYPE_TOWN:
                time = TOWN_TIME;
                break;
            case BVTYPE_OBJECT_MESSAGE:
                time = OBJECT_MESSAGE_TIME;
                break;
            case BVTYPE_NONE:
            case BVTYPE_HOLD:
            case BVTYPE_MESSAGE:
            case BVTYPE_ENEMY_TURN:
                break;
            }
        }
        BottomViewOverrideEndTime = GameTime::Get() + time;
    }
}

void advManager::UpdBottomView(bool force_update, bool bDrawWindow, bool bUpdate)
{
    i32 bChanged = 0;

    // A town or battle can give resources while the map is asleep. The
    // suspended window must not consume the pending message (0x415D4D).
    if (Era::plugins() && gpExec && gpExec->currentManager && gpExec->currentManager != gpAdvManager)
        return;
    if (BottomViewOverride == BVTYPE_HOLD)
        return;

    if (GameTime::IsPast(BottomViewOverrideEndTime))
        BottomViewOverride = BVTYPE_NONE;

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
        case BVTYPE_OBJECT_MESSAGE:
            bChanged = UpdBottomViewObjectMessage(force_update);
            break;
        case BVTYPE_HERO:
            bChanged = UpdBottomViewHero(force_update);
            break;
        case BVTYPE_TOWN:
            bChanged = UpdBottomViewTown(force_update);
            break;
        case BVTYPE_NONE:
        case BVTYPE_HOLD:
        case BVTYPE_ENEMY_TURN:
            // Enemy turns update only through the automatic view below.
            break;
        }
    } else if (!gpCurPlayer->IsLocalHuman() || gbAllBlack) {
        bChanged = UpdBottomViewEnemyTurn(force_update);
    } else if (gpGame->GetCurrHeroId() != eHeroNone) {
        bChanged = UpdBottomViewHero(force_update);
    } else if (gpGame->GetCurrTownId() != NO_TOWN_ID) {
        bChanged = UpdBottomViewTown(force_update);
    } else {
        bChanged = UpdBottomViewNewTurn(force_update);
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

#if HOMM3_FIX_BUGS
    // Building the panel again while it is up is silent. It can still be up
    // from an earlier turn, or have been built while sounds were off.
    static i32 announcedPlayer = NO_PLAYER;
    static i32 announcedTurn = 0;
    const i32 turn = gpGame->get_current_turn();
    const bool playSound = CurrentBottomView != BVTYPE_NEW_TURN
        || announcedPlayer != giCurPlayer || announcedTurn != turn;
    if (gpSoundManager->m_playSounds) {
        announcedPlayer = giCurPlayer;
        announcedTurn = turn;
    }
#endif
    ClearBottomView();
    CurrentBottomView = BVTYPE_NEW_TURN;
#if HOMM3_FIX_BUGS
    advWindow->set_bottom_view(new TBottomViewNewTurn(advWindow, playSound));
#else
    advWindow->set_bottom_view(new TBottomViewNewTurn(advWindow));
#endif
    advWindow->UpdateResourceDisplay(true, true);
    return true;
}

void advManager::BVResMsg(const char* cMsg, i32 iResType, i32 iResQty)
{
    BottomViewResource = iResType;
    BottomViewResourceQty = iResQty;
    BottomViewText = cMsg;
    OverrideBottomView(BVTYPE_RESOURCE_MESSAGE, BOTTOM_VIEW_DEFAULT_TIME);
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
        BottomViewText));
    return true;
}

void advManager::BVMessage(const char* cMsg)
{
    BottomViewText = cMsg;
    OverrideBottomView(BVTYPE_MESSAGE, BOTTOM_VIEW_DEFAULT_TIME);
    gpAdvManager->UpdBottomView(true, true, true);
}

bool advManager::UpdBottomViewMessage(bool force_update)
{
    if (!force_update && CurrentBottomView == BVTYPE_MESSAGE)
        return false;

    ClearBottomView();
    CurrentBottomView = BVTYPE_MESSAGE;
    advWindow->set_bottom_view(new TBottomViewMessage(advWindow, BottomViewText));
    return true;
}

TObjectPanelMessage::TObjectPanelMessage()
    : layout(LAYOUT_TEXT)
{
    for (i32 i = 0; i < ICON_COUNT; ++i)
        icons[i].set(const_no_resource, 0);
}

TObjectPanelMessage::TObjectPanelMessage(ELayout layout_, const char* text_,
                                         i32 resource1, i32 qualifier1,
                                         i32 resource2, i32 qualifier2)
    : layout(layout_), text(text_)
{
    icons[0].set(EGameResource(resource1), qualifier1);
    icons[1].set(EGameResource(resource2), qualifier2);
}

std::string TObjectPanelMessage::FirstLine(const char* text)
{
    return std::string(text, strcspn(text, "\r\n"));
}

bool advManager::ObjectMessagesInPanel()
{
    return gHDOptions.active && gHDOptions.skipMapMessages;
}

bool advManager::ShowsAdventureHints()
{
    return gHDOptions.active
        && (HDAdventureScreenExtensions(gScreen.height) & HD_ADVENTURE_HINTS) != 0;
}

void advManager::NoteUniversityVisit(const type_university* university,
                                     i32 player)
{
    if (!gHDOptions.active || !gHDOptions.hdPlus || player < 0
        || player >= kNumPlayers)
        return;
    const size_t index = university - &gpGame->university_pool[0];
    if (m_universityVisits.size() <= index)
        m_universityVisits.resize(index + 1, 0);
    const i32 team = gpGame->GetTeam(player);
    for (i32 i = 0; i < kNumPlayers; ++i) {
        if (gpGame->sMapHeader.teamInfo[i] == team)
            m_universityVisits[index] |= 1 << i;
    }
}

bool advManager::UniversityKnown(const type_university* university,
                                 i32 player) const
{
    if (!gHDOptions.active || !gHDOptions.hdPlus)
        return false;
    const size_t index = university - &gpGame->university_pool[0];
    return index < m_universityVisits.size()
        && (m_universityVisits[index] & (1 << player)) != 0;
}

void advManager::ForgetUniversityVisits()
{
    m_universityVisits.clear();
}

void advManager::ObjectMessage(const char* text,
                               i32 resource1, i32 qualifier1,
                               i32 resource2, i32 qualifier2,
                               const TObjectPanelMessage* panel)
{
    if (!ObjectMessagesInPanel()) {
        NormalDialog(text, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                     resource1, qualifier1, resource2, qualifier2);
        return;
    }
    if (panel) {
        ShowObjectPanel(*panel);
    } else if (resource1 == const_no_resource) {
        ShowObjectPanel(TObjectPanelMessage(TObjectPanelMessage::LAYOUT_TEXT,
                                            text));
    } else {
        ShowObjectPanel(TObjectPanelMessage(
            TObjectPanelMessage::LAYOUT_ICONS,
            TObjectPanelMessage::FirstLine(text).c_str(),
            resource1, qualifier1, resource2, qualifier2));
    }
}

// The pointer comes back as it would with the dialog the panel replaces.
void advManager::ShowObjectPanel(const TObjectPanelMessage& message)
{
    gpMouseManager->ShowPointer(true);
    BottomViewObjectMessage = message;
    OverrideBottomView(BVTYPE_OBJECT_MESSAGE, BOTTOM_VIEW_DEFAULT_TIME);
    UpdBottomView(true, true, true);
}

bool advManager::UpdBottomViewObjectMessage(bool force_update)
{
    if (!force_update && CurrentBottomView == BVTYPE_OBJECT_MESSAGE)
        return false;

    ClearBottomView();
    CurrentBottomView = BVTYPE_OBJECT_MESSAGE;
    advWindow->set_bottom_view(
        new TBottomViewObjectMessage(advWindow, BottomViewObjectMessage));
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

// Use the best identify spell in range among the viewing player's heroes.
static TSkillMastery get_identify_level(type_point point)
{
    const playerData& player = gpGame->player[giCurWatchPlayer];
    i32 i;
    TSkillMastery result = eMasteryInvalid;

    for (i = 0; i < player.numHeroes; i++) {
        hero* const this_hero = gpGame->GetHero(player.heroes[i]);
        if (this_hero->get_identify_level() <= result)
            continue;
        if (this_hero->IsInIdentifyRange(point))
            result = this_hero->get_identify_level();
    }
    return result;
}

void advManager::HeroQuickView(THeroID heroId, i32 x, i32 y,
                               bool display_drop_shadow)
{
    hero* thisHero = gpGame->GetHero(heroId);
    if (Era::hiddenByCover(thisHero,gpGame->GetLocalPlayerGamePos()))
        return;
    TSkillMastery identify_level =
        get_identify_level(thisHero->get_location());
    TQuickHeroWindow::TViewLevel view_level;

    if (gpGame->OnSameTeam(thisHero->playerOwner, gpGame->GetLocalPlayerGamePos())
        || identify_level >= eMasteryAdvanced || DebugViewAll)
        view_level = TQuickHeroWindow::ViewAll;
    else
        view_level = TQuickHeroWindow::ViewSome;

    TQuickHeroWindow infowin(thisHero, view_level);
    infowin.x = limit(infowin.width / 2, x,
                     gScreen.width - infowin.width / 2 - 1)
               - infowin.width / 2;
    infowin.y = limit(infowin.height / 2, y,
                     gScreen.height - infowin.height / 2 - 1)
               - infowin.height / 2;
    if (!display_drop_shadow)
        infowin.type &= ~heroWindow::DROP_SHADOW;
    infowin.QuickWindowWait();
}

// Allies and expert identification reveal the whole town. Otherwise
// one thieves' guild reveals troop types and two reveal stack sizes.
void advManager::TownQuickView(i32 townId, i32 x, i32 y,
                               bool display_drop_shadow)
{
    if (townId == NO_TOWN_ID)
        return;

    i32 iPlayer = gpGame->GetLocalPlayerGamePos();
    town* const thisTown = gpGame->GetTown(townId);
    TSkillMastery identify_level = get_identify_level(thisTown->get_location());
    TQuickTownWindow::TViewLevel view_level;

    if (DebugViewAll && thisTown->playerOwner != giCurPlayer) {
        std::string msg;
        i32 i;
        bool first = true;
        playerData& enemy_player = gpGame->player[thisTown->playerOwner];
        type_building_id building;

        msg = thisTown->get_name();
        msg += "\n\n";
        if (thisTown->garrisonHero >= 0) {
            const hero* this_hero = gpGame->GetHero(thisTown->garrisonHero);
            msg += this_hero->get_name();
            first = false;
        }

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
        for (building = MAGE_GUILD_ID; building < MAX_BUILDING_TYPE;
             building = type_building_id(building + 1)) {
            if (thisTown->HasBuilding(building, false)
                && thisTown->is_legal_building(building)) {
                if (!first)
                    msg += ", ";
                first = false;
                msg += GetBuildingName(thisTown->GetTownType(), building);
            }
        }

        msg += "\n\n";
        for (i = 0; i < NUM_RESOURCES; i++) {
            if (i > 0)
                msg += ", ";
            msg += format_string(
                "%i %s", enemy_player.resources[i], gResourceNames[i]);
        }

        msg += language::Tr("town.view.income");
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

        NormalDialog(msg.c_str(), NORMAL_DIALOG_POPUP);
        return;
    }

    if (gpGame->OnSameTeam(thisTown->playerOwner, iPlayer)
        || identify_level == eMasteryExpert)
        view_level = TQuickTownWindow::ViewAll;
    else if (gpGame->GetNumThievesGuilds(iPlayer) >= 2)
        view_level = TQuickTownWindow::ViewArmySizes;
    // WoG (0x416E01) always shows the kinds of the troops.
    else if (gpGame->GetNumThievesGuilds(iPlayer) >= 1 || Era::plugins())
        view_level = TQuickTownWindow::ViewArmyTypes;
    else
        view_level = TQuickTownWindow::ViewNone;

    TQuickTownWindow infowin(thisTown, view_level);
    infowin.x = limit(infowin.width / 2, x,
                     gScreen.width - infowin.width / 2 - 1)
               - infowin.width / 2;
    infowin.y = limit(infowin.height / 2, y,
                     gScreen.height - infowin.height / 2 - 1)
               - infowin.height / 2;
    if (!display_drop_shadow)
        infowin.type &= ~heroWindow::DROP_SHADOW;
    infowin.QuickWindowWait();
}

void advManager::garrison_quick_view(i32 id, i32 x, i32 y)
{
    if (id == -1)
        return;

    garrison* const this_garrison = gpGame->GetGarrison(id);
    type_point location(this_garrison->mapX, this_garrison->mapY,
                     this_garrison->mapZ);

    TSkillMastery identify_level = get_identify_level(location);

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

void advManager::MonsterQuickView(const NewmapCell* cell, i32 cellx, i32 celly)
{
    TCreatureType id = cell->GetCreatureType();
    i32 count = cell->monster_info.qty;

    playerData* player = gpGame->GetLocalPlayer();
    hero* const currHero = gpGame->GetHero(player->currHero);
    const type_point point(map_origin.x + cellx, map_origin.y + celly, map_origin.z);
    const bool is_in_identify_range = currHero && currHero->IsInIdentifyRange(point);
    TQuickCreatureWindow* infowin;
    if (currHero
        && ((is_in_identify_range
             && currHero->get_identify_level() != eMasteryInvalid)
            || DebugViewAll)) {
        const i32 like_modifier = get_like_modifier(currHero, id);
        const i32 strength = AI_approximate_strength(currHero);
        const Era::JoinPreview offer = Era::previewJoin(currHero, *cell, point);
        const i32 diplomacy = offer.diplomacy;
        armyGroup band;
        const bool saved = Era::bandRoster(*cell, point, band);
        if (saved)
            count = band.get_creature_total();
        const i32 opposing = saved ? max(1, Era::bandValue(band, false)) :
                                     count * akCreatureTypeTraits[id].AI_value;
        const float fStrengthRatio = static_cast<float>(strength) / opposing;
        const i32 force_modifier = get_force_modifier(fStrengthRatio);
        const i32 creature_join_value = offer.disposition;

        const bool mayJoin = Era::acceptsFollowers(currHero, false);
        TQuickCreatureWindow::TDisposition disposition;
        if (creature_join_value > force_modifier + diplomacy + like_modifier)
            disposition = TQuickCreatureWindow::Attack;
        else if (mayJoin && creature_join_value <= diplomacy + like_modifier + 1 &&
                 offer.free)
            disposition = TQuickCreatureWindow::Join;
        else if (mayJoin && creature_join_value <= like_modifier + 2 * diplomacy + 1)
            disposition = TQuickCreatureWindow::JoinPrice;
        else if (offer.neverFlee
                 || creature_join_value == force_modifier + diplomacy + like_modifier)
            disposition = TQuickCreatureWindow::Attack;
        else
            disposition = TQuickCreatureWindow::Flee;
        disposition = TQuickCreatureWindow::TDisposition(
            Era::bandStance(*cell, point, currHero, disposition));

        i32 cost = saved ? Era::bandValue(band, true) : akCreatureTypeTraits[id].cost[GOLD] * count;
        infowin = new TQuickCreatureWindow(
            TQuickCreatureWindow::ViewAll, id, count, disposition, cost);
    } else {
        infowin = new TQuickCreatureWindow(TQuickCreatureWindow::ViewNone, id,
                                          count, TQuickCreatureWindow::Flee, 0);
    }
    // The high-resolution layout keeps the creature popup 8 pixels away
    // from the screen's right and bottom edges.
    const i32 edgeMargin = gScreen.highResolutionLayout ? 8 : 1;
    infowin->x = limit(infowin->width / 2, cellx * ADV_TILE_SIZE,
                      gScreen.width - infowin->width / 2 - edgeMargin)
                - infowin->width / 2;
    infowin->y = limit(infowin->height / 2, celly * ADV_TILE_SIZE,
                      gScreen.height - infowin->height / 2 - edgeMargin)
                - infowin->height / 2;
    infowin->QuickWindowWait();
    delete infowin;
}

// Fill a destination band with copies of a source rectangle side by side,
// the last one cut to fit.
static void TileBitmap(const Bitmap816* bmp, i32 sx, i32 sy, i32 sw, i32 sh,
                       i32 dx, i32 dy, i32 dw, i32 dh)
{
    for (i32 y = 0; y < dh; y += sh) {
        for (i32 x = 0; x < dw; x += sw) {
            bmp->Draw(sx, sy, min(sw, dw - x), min(sh, dh - y),
                      gpWindowManager->screenBitmap, dx + x, dy + y, false);
        }
    }
}

// Copies of a picture from (x, y) to the right, or down, as long as the
// next copy would start before the limit; the last one may pass it.
static void RepeatAcross(const Bitmap816* piece, i32 x, i32 y, i32 limit,
                         bool transparent)
{
    for (;;) {
        piece->Draw(0, 0, piece->GetWidth(), piece->GetHeight(),
                    gpWindowManager->screenBitmap, x, y, transparent);
        if (x + piece->GetWidth() >= limit)
            break;
        x += piece->GetWidth();
    }
}

static void RepeatDown(const Bitmap816* piece, i32 x, i32 y, i32 limit)
{
    for (;;) {
        piece->Draw(0, 0, piece->GetWidth(), piece->GetHeight(),
                    gpWindowManager->screenBitmap, x, y, false);
        if (y + piece->GetHeight() >= limit)
            break;
        y += piece->GetHeight();
    }
}

// The frame from the high-resolution interface's own pieces, built for
// any screen size (a taller right-hand panel has its own picture), in
// the local player's colours. False, with nothing drawn, when the
// player's copy lacks a piece.
//
//     lu  u u u u u u u u u u u u     ru   ru: the right-hand panel
//     l                               ..   with the frame's top-right
//     l        map view               ..   corner, 245 wide
//     l                               r fill rr
//     ld  fill + d d d d d  rd        date
//
// The three bottom pieces leave a slot for the status bar in the
// transparent colour. The fill under them shows where the bar, one pixel
// narrower than the slot at each end, does not cover it.
static bool DrawInterfaceAdventureFrame()
{
    enum EPiece {
        PIECE_LU, PIECE_U, PIECE_L, PIECE_FILL, PIECE_D, PIECE_R,
        PIECE_RR, PIECE_RU, PIECE_LD, PIECE_DATE, PIECE_RD, PIECE_COUNT
    };
    const char* const names[PIECE_COUNT] = {
        "advmap_lu.bmp", "advmap_u.bmp", "advmap_l.bmp", "advmap_fill.bmp",
        "advmap_d.bmp", "advmap_r.bmp", "advmap_rr.bmp",
        gScreen.panelExtraHeight ? "advmap_ru_v2.bmp" : "advmap_ru.bmp",
        "advmap_ld.bmp",
        gScreen.roomForLobbyButton ? "advmap_date2.bmp" : "advmap_date.bmp",
        "advmap_rd.bmp"
    };
    // The date box's left edge and the bottom-right corner piece's right
    // edge, from the screen's right edge.
    const i32 bottomFillEnd = 198;
    const i32 cornerRight = 193;
    const i32 panelPieceLeft = 200;

    Bitmap816* p[PIECE_COUNT];
    bool complete = true;
    i32 i;
    for (i = 0; i < PIECE_COUNT; ++i) {
        p[i] = GetInterfaceArt(names[i]);
        complete = complete && p[i];
    }
    if (complete) {
        const i32 player = gpGame->GetLocalPlayerGamePos();
        for (i = 0; i < PIECE_COUNT; ++i)
            SetPlayerPaletteColors(p[i]->GetPalette(), player);
        const i32 W = gScreen.width;
        const i32 H = gScreen.height;
        const i32 panelBottom = p[PIECE_RU]->GetHeight();
        p[PIECE_LU]->Draw(0, 0, p[PIECE_LU]->GetWidth(), p[PIECE_LU]->GetHeight(),
                          gpWindowManager->screenBitmap, 0, 0, false);
        RepeatAcross(p[PIECE_U], p[PIECE_LU]->GetWidth(), 0,
                     W - p[PIECE_RU]->GetWidth(), false);
        RepeatDown(p[PIECE_L], 0, p[PIECE_LU]->GetHeight(),
                   H - p[PIECE_LD]->GetHeight());
        RepeatAcross(p[PIECE_FILL], 0, H - p[PIECE_D]->GetHeight(),
                     W - bottomFillEnd, false);
        RepeatAcross(p[PIECE_D], p[PIECE_LD]->GetWidth(),
                     H - p[PIECE_D]->GetHeight(), W - p[PIECE_DATE]->GetWidth(),
                     true);
        RepeatDown(p[PIECE_FILL], W - p[PIECE_DATE]->GetWidth(), panelBottom, H);
        RepeatDown(p[PIECE_RR], W - p[PIECE_RR]->GetWidth(), panelBottom, H);
        RepeatDown(p[PIECE_R], W - panelPieceLeft, panelBottom, H);
        // Its left edge is transparent beside the map and the status bar.
        p[PIECE_RU]->Draw(0, 0, p[PIECE_RU]->GetWidth(), panelBottom,
                          gpWindowManager->screenBitmap,
                          W - p[PIECE_RU]->GetWidth(), 0, true);
        p[PIECE_LD]->Draw(0, 0, p[PIECE_LD]->GetWidth(), p[PIECE_LD]->GetHeight(),
                          gpWindowManager->screenBitmap, 0,
                          H - p[PIECE_LD]->GetHeight(), true);
        p[PIECE_DATE]->Draw(0, 0, p[PIECE_DATE]->GetWidth(),
                            p[PIECE_DATE]->GetHeight(),
                            gpWindowManager->screenBitmap,
                            W - p[PIECE_DATE]->GetWidth(),
                            H - p[PIECE_DATE]->GetHeight(), false);
        p[PIECE_RD]->Draw(0, 0, p[PIECE_RD]->GetWidth(), p[PIECE_RD]->GetHeight(),
                          gpWindowManager->screenBitmap,
                          W - cornerRight - p[PIECE_RD]->GetWidth(),
                          H - p[PIECE_RD]->GetHeight(), true);
    }
    for (i = 0; i < PIECE_COUNT; ++i)
        delete p[i];
    return complete;
}

// The frame is drawn for 800 x 600. On a larger screen its parts are
// anchored like the widgets (TAdventureMapWindow::FitToScreen), and the
// frame strips and the bar are repeated to fill the space between them.
//
//     0  8                600       800
//   0 +--+------------------+---------+     S = stretchX, T = stretchY
//     |  | top strip ->     | panel   |     panel at x S + 600
//     |  |                  | 600..800|
//     |  |                  |         |
// 552 +--+------------------+  - - - -|     bar at y T + 552,
//     |  bar ->             | date    |     date at S + 600, T + 575
// 600 +---------------------+---------+
static void DrawAdventureFrame(const Bitmap816* bmp)
{
    const i32 S = gScreen.stretchX;
    const i32 T = gScreen.stretchY;
    if (gScreen.highResolutionLayout && DrawInterfaceAdventureFrame())
        return;
    if (S == 0 && T == 0) {
        bmp->Draw(0, 0, bmp->GetWidth(), bmp->GetHeight(),
                  gpWindowManager->screenBitmap, 0, 0, false);
        return;
    }
    const i32 panelLeft = ADVENTURE_VIEW_RIGHT;
    const i32 barTop = ADVENTURE_VIEW_BOTTOM;
    const i32 dateTop = 575;
    const i32 frame = TScreenGeometry::MAP_VIEW_FRAME;
    // The left and top frame, and the corner they meet in.
    bmp->Draw(0, 0, panelLeft, barTop, gpWindowManager->screenBitmap, 0, 0,
              false);
    TileBitmap(bmp, frame, 0, panelLeft - frame, frame,
               panelLeft, 0, S, frame);
    TileBitmap(bmp, 0, frame, frame, barTop - frame,
               0, barTop, frame, T);
    // The panel, and below it the texture of the dialogs down to the bar,
    // between the panel's own edges. A taller panel shows the last rows of
    // its lists and buttons twice, and its lower part that much further down.
    const i32 panelWidth = LAYOUT_WIDTH - panelLeft;
    const i32 extra = gScreen.panelExtraHeight;
    const i32 listsBottom = TAdventureMapWindow::PANEL_LISTS_BOTTOM;
    if (!extra) {
        bmp->Draw(panelLeft, 0, panelWidth, dateTop,
                  gpWindowManager->screenBitmap, S + panelLeft, 0, false);
    } else {
        bmp->Draw(panelLeft, 0, panelWidth, listsBottom,
                  gpWindowManager->screenBitmap, S + panelLeft, 0, false);
        bmp->Draw(panelLeft, listsBottom - extra, panelWidth, extra,
                  gpWindowManager->screenBitmap, S + panelLeft, listsBottom,
                  false);
        bmp->Draw(panelLeft, listsBottom, panelWidth, dateTop - listsBottom,
                  gpWindowManager->screenBitmap, S + panelLeft,
                  listsBottom + extra, false);
    }
    if (T > extra) {
        const i32 fillTop = dateTop + extra;
        const i32 fillHeight = T - extra;
        // Rows of the panel's lowest band with nothing but its edges.
        const i32 plainTop = barTop + 3;
        const i32 plainHeight = 3;
        const i32 edge = 6;
        Bitmap816* const texture = ResourceManager::GetBitmap816("diboxbck.pcx");
        if (texture) {
            TileBitmap(texture, 0, 0, texture->GetWidth(), texture->GetHeight(),
                       S + panelLeft, fillTop, panelWidth, fillHeight);
            ResourceManager::Dispose(texture);
        }
        TileBitmap(bmp, panelLeft, plainTop, edge, plainHeight,
                   S + panelLeft, fillTop, edge, fillHeight);
        TileBitmap(bmp, LAYOUT_WIDTH - edge, plainTop, edge, plainHeight,
                   S + LAYOUT_WIDTH - edge, fillTop, edge, fillHeight);
    }
    // The bottom bar, widened, and the date box at its right end.
    bmp->Draw(0, barTop, panelLeft, LAYOUT_HEIGHT - barTop,
              gpWindowManager->screenBitmap, 0, T + barTop, false);
    TileBitmap(bmp, frame, barTop, panelLeft - frame, LAYOUT_HEIGHT - barTop,
               panelLeft, T + barTop, S, LAYOUT_HEIGHT - barTop);
    bmp->Draw(panelLeft, dateTop, LAYOUT_WIDTH - panelLeft,
              LAYOUT_HEIGHT - dateTop, gpWindowManager->screenBitmap,
              S + panelLeft, T + dateTop, false);
}

void advManager::RedrawAdvScreen(bool bUpdate, bool bForceSaveBorder)
{
    const i32 player_id = gpGame->GetLocalPlayerGamePos();
    Bitmap816* const bmp = ResourceManager::GetBitmap816("AdvMap.pcx");

    if (bmp) {
        SetPlayerPaletteColors(bmp->GetPalette(), player_id);
        DrawAdventureFrame(bmp);
        ResourceManager::Dispose(bmp);
        bHeroLogoShowing = 0;
    }

    advWindow->UpdateButtons(false, false);
    advWindow->UpdateHeroLocators(KEEP_LOCATOR_TOP, false, false);
    advWindow->UpdateTownLocators(KEEP_LOCATOR_TOP, false, false);
    advWindow->UpdateQuestLogButton(false);
    UpdBottomView(true, false, false);
    advWindow->UpdateResourceDisplay(true, false);
    advWindow->DrawWindow(false);
    advWindow->HighlightLocators(false);
    Era::markMapTowns(*advWindow, true, false);
    CompleteDraw(false);
    UpdateRadar(false, true, false, false, false);

    if (bUpdate)
        gpWindowManager->UpdateScreen();
}

void advManager::DeactivateCurrTown(bool waitingPlayer)
{
    if (waitingPlayer)
        gpGame->GetLocalPlayer()->currTown = NO_TOWN_ID;
    else
        gpCurPlayer->currTown = NO_TOWN_ID;
}

void advManager::DeactivateCurrHero(bool waitingPlayer)
{
    DemobilizeCurrHero(waitingPlayer, false);
    if (waitingPlayer)
        gpGame->GetLocalPlayer()->currHero = eHeroNone;
    else
        gpCurPlayer->currHero = eHeroNone;
}

void advManager::MobilizeCurrHero(i32 bInMove, bool waitingPlayer, bool draw_changes)
{
    playerData* player = gpCurPlayer;

    if (waitingPlayer)
        player = gpGame->GetLocalPlayer();
    else if (bCurHeroMobile)
        return;

    if (player->currHero == eHeroNone) {
        THeroID hID = player->NextHero();
        i32 tID = player->NextTown();

        if (hID != eHeroNone)
            SetHeroContext(hID, bInMove, waitingPlayer, draw_changes);
        else if (tID != NO_TOWN_ID)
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
    if (gpCurPlayer->currHero == eHeroNone)
        return;
    if (!bCurHeroMobile)
        return;

    bCurHeroMobile = false;
    hero* curr = gpGame->GetCurrHero();
    StopCursor(true);
    curr->obscure_cell();

    curr->facing = cursorDirection;
    cursorVisible = false;

    if (!gbInViewWorld && draw_changes && bShowIt) {
        CompleteDraw(false);
        UpdateScreen();
    }
}

// Center the map on the selected town and switch the ambient music.
void advManager::SetTownContext(i32 townId, bool waitingPlayer, bool update)
{
    Era::straightenMap();
    DeactivateCurrHero(waitingPlayer);

    playerData* player = gpCurPlayer;
    if (waitingPlayer)
        player = gpGame->GetLocalPlayer();
    player->currTown = townId;

    town* curr = gpGame->GetTown(player->currTown);
    map_origin.x = curr->mapX - gScreen.heroColumn;
    map_origin.y = curr->mapY - gScreen.heroRow;
    map_origin.z = curr->mapZ;

    advWindow->SetElevationToggleImage(map_origin.z);

    i32 found = Era::locatorRow(player, true, townId);
    if (found < 0)
        found = 0;

    if (waitingPlayer || gpCurPlayer->IsLocalHuman()) {
        advWindow->UpdateTownLocators(found, true, false);
        advWindow->UpdateHeroLocators(KEEP_LOCATOR_TOP, true, false);
        advWindow->UpdateSpellButton(NULL);
        advWindow->UpdateSleepButton(NULL);
    }

    HideRoute(0, 0, 1);

    gpAdvManager->RedrawAdvScreen(update);

    SetEnvironmentOrigin(get_map_center(), 1);

    found = GetCell(curr->get_location())->GroundSet;
    if (found != lastTerrain) {
        lastTerrain = found;
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
    }

    gpInputManager->ForceMouseMove();
    lastHoverX = 0;
}

// Activate the hero and restore the object under the moving figure.
// A waiting player can change the selection without moving the hero.
void advManager::SetHeroContext(THeroID heroId, i32 bInMove, bool waitingPlayer, bool draw_changes)
{
    // A dragged view comes back to whole cells.
    if (MapDragEnabled()) {
        scrollX = 0;
        scrollY = 0;
    }
    if (heroId == eHeroNone)
        return;

    Era::straightenMap();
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

    if ((player->IsLocalHuman() || !gConfig.BlackoutComputer)
        && MapExtraPosAndAdjacentsSet(curr->mapX, curr->mapY, curr->mapZ,
                                      giCurWatchPlayerBit)) {
        if (draw_changes)
            bShowIt = 1;
        if (!waitingPlayer && draw_changes)
            cursorVisible = true;
        map_origin.x = curr->mapX - gScreen.heroColumn;
        map_origin.y = curr->mapY - gScreen.heroRow;
        map_origin.z = curr->mapZ;
        // Retail bug: in a hot seat replay the opponent is the current
        // player here. When a hero of theirs is on the other level, this
        // shows you their heroes, towns, resources and army.
        if (advWindow->SetElevationToggleImage(map_origin.z))
            gpAdvManager->RedrawAdvScreen(false);
    }

    i32 found = Era::locatorRow(player, false, heroId);
    if (found == -1)
        found = 0;

    if (waitingPlayer
        || (draw_changes && gpCurPlayer->IsLocalHuman()
            && !gbInReplay)) {
        advWindow->UpdateHeroLocators(found, draw_changes, false);
        advWindow->UpdateTownLocators(KEEP_LOCATOR_TOP, draw_changes, false);
        advWindow->UpdateSpellButton(curr);
        advWindow->SetSleepImage(curr->IsSleeping);
        advWindow->UpdateSleepButton(curr);
        advWindow->UpdateResourceDisplay(true, false);
        advWindow->DrawWindow(false);
    }

    if (draw_changes && !bInMove
        && (status == STATUS_ACTIVE || gpCurPlayer->IsLocalHuman())) {
        Reseed();
        if (curr->targetX >= 0)
            SeedTo(curr->get_target());
        ShowRoute(0, 0, !bInMove);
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

    SetEnvironmentOrigin(get_map_center(), 1);

    found = cell->GroundSet;
    if (found != lastTerrain && draw_changes) {
        lastTerrain = found;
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
    i32 i;
    i32 iHumans = 0;
    if (!bCampaignWinMode) {
        gpAdvManager->DisableButtons();
        for (i = 0; i < kNumPlayers; i++) {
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
        single_selection_window.ProposeHotSeatSaveName();
        single_selection_window.DoModal(false);
    }

    if (!bCampaignWinMode)
        gpAdvManager->RedrawAdvScreen();

    if (strlen(saved_game_filename) > 0) {
        strcat(saved_game_filename, suffix);
        bFreshSave = 1;
        i32 curPlayerSave = giCurPlayer;
        if (gbRemoteOn) {
            giCurPlayer = gpGame->GetLocalPlayerGamePos();
            gpCurPlayer = &gpGame->player[giCurPlayer];
            giCurPlayerBit = 1 << giCurPlayer;
        }
        CHourGlass hourGlass(true);
        bReturn = gpGame->SaveGame(saved_game_filename, gpGame->is_tutorial,
                                  bCampaignWinMode, true, false,
                                  saved_game_folder);
        hourGlass.Stop();
        if (gbRemoteOn) {
            giCurPlayer = curPlayerSave;
            gpCurPlayer = &gpGame->player[giCurPlayer];
            giCurPlayerBit = 1 << giCurPlayer;
        }
        if (bReturn) {
            strtok(saved_game_filename,
                   ".");
            char tempText[100];
            sprintf(tempText, (*GameText)[GENERAL_TEXT_GAME_SAVED_FORMAT], saved_game_filename);
            NormalDialog(tempText, NORMAL_DIALOG_DEFAULT);
        }
    }

    if (!bCampaignWinMode)
        gpAdvManager->EnableButtons();
    return bReturn;
}

// Volume falls off with distance from the center of the map view.
static const i32 g_soundVolumes[8] = { 32, 28, 20, 10,
                                                        3,  2,  1,  0 };

void advManager::SetEnvironmentOrigin(type_point point, i32 reset)
{
    const i32 MAX_RANGE = 4;
    if (!gpSoundManager->m_playSounds)
        return;

    i32 i;
    i32 pri;
    i32 soundsType;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (soundArray[i].soundId != invalid_sound) {
            if (reset) {
                gpSoundManager->StopSample(
                    loopedSample[soundArray[i].soundId]->memSample.memHSample);
                soundArray[i].soundId = invalid_sound;
                soundArray[i].priority = SOUND_PRIORITY_UNSET;
            } else {
                soundArray[i].priority = SOUND_PRIORITY_UNSET;
            }
        }
    }

    if (point.x == -1)
        return;

    if (gConfig.soundOn) {
        touchedSounds = 0;

        // Refresh playing sounds before new ones compete for their slots.
        for (soundsType = REFRESH_ACTIVE_SOUNDS; soundsType <= ADD_NEW_SOUNDS;
             soundsType++) {
            InsertSound(point.x, point.y, point.z, 0, soundsType);

            for (pri = 0; pri < MAX_RANGE; ++pri) {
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
                && (touchedSounds & (1u << (soundArray[i].soundId & 31)))) {
                gpSoundManager->ModifySample(
                    loopedSample[soundArray[i].soundId]->memSample.memHSample,
                    SAMPLE_MODIFY_RESTORE_VOLUME,
                    g_soundVolumes[soundArray[i].priority]);
            }
        }
    }
}

const char* const LoopingSampleNames[max_environment_sounds] = { "LoopAnim.wav", "LoopArch.wav", "LoopAren.wav", "LoopBehe.wav", "LoopBird.wav", "LoopBuoy.wav", "LoopCamp.wav", "LoopCave.wav", "LoopDead.wav", "LoopDevl.wav", "LoopDog.wav", "LoopDrag.wav", "LoopFact.wav", "LoopFall.wav", "LoopFire.wav", "LoopFlag.wav", "LoopFoun.wav", "LoopGemP.wav", "LoopGrem.wav", "LoopGrif.wav", "LoopHarp.wav", "LoopHors.wav", "LoopHydr.wav", "LoopLear.wav", "LoopLumb.wav", "LoopMagi.wav", "LoopMark.wav", "LoopMerc.wav", "LoopMill.wav", "LoopMine.wav", "LoopMon1.wav", "LoopMon2.wav", "LoopMonk.wav", "LoopMons.wav", "LoopOrc.wav", "LoopPega.wav", "LoopPike.wav", "LoopSanc.wav", "LoopShrin.wav", "LoopStar.wav", "LoopSulf.wav", "LoopSwar.wav", "LoopSwor.wav", "LoopTita.wav", "LoopUnic.wav", "LoopVolc.wav", "Loopair.wav", "loopcrys.wav", "loopcurs.wav", "loopden.wav", "loopdwar.wav", "loopeart.wav", "loopelf.wav", "loopfaer.wav", "loopgard.wav", "loopgate.wav", "loopgobl.wav", "looplepr.wav", "loopmant.wav", "loopmedu.wav", "loopnaga.wav", "loopogre.wav", "loopsire.wav", "loopskel.wav", "looptav.wav", "loopvent.wav", "loopwind.wav", "loopwhir.wav", "loopwolf.wav", "loopocea.wav",
    "LOOPBEHD.wav", "LOOPMANS.wav", "LOOPBASI.wav", "REDTWRLO.wav", "BLCKTWRL.wav", "IVORTWLO.wav",
    "LOOPCMTR.wav", "LOOPEXSH.wav", "LOOPPICK.wav",
    "WRHSWOOD.wav", "WRHSMERC.wav", "WRHSOREM.wav", "WRHSSULF.wav", "WRHSCRST.wav", "WRHSGEMS.wav", "WRHSGOLD.wav" };

bool advManager::CheckLoadSample(i32 id_num)
{
    if (id_num <= invalid_sound || id_num >= i32(loopedSample.size()))
        return false;
    if (!loopedSample[id_num]) {
        const char* name = Era::loopSoundName(id_num);
        if (!name)
            return false;
        TrimLoopingSounds(DEFAULT_SOUND_CACHE_LIMIT);
        loopedSample[id_num] = ResourceManager::GetSample(name);
    }
    return loopedSample[id_num] != NULL;
}

// Shore tiles take precedence over object sounds. Most sounds come
// from the object's trigger. Special terrain and volcanoes are exceptions.
i32 advManager::GetSoundId(i32 x, i32 y, i32 z)
{
    NewmapCell* thisCell = map->cell(x, y, z);

    if (thisCell->GroundSet == eTerrainWater
        && thisCell->GroundIndex < WATER_BASE_FRAME)
        return shore_sound;

    if (thisCell->is_trigger) {
        i32 own;
        if (Era::loopSound(thisCell, own))
            return own;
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
            }
            break;
        case MINE: {
            i32 type = gpGame->minePool[thisCell->extraInfo].type;
            u8 abandoned =
                gpGame->minePool[thisCell->extraInfo].is_abandoned;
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
            }
            break;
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
        case CREATURE_GENERATOR_1: {
            const TCreatureType* creatures = Era::dwellingCreatures(CREATURE_GENERATOR_1, thisCell->objectIndex);
            if (!creatures)
                return invalid_sound;
            switch (creatures[0]) {
            case eCreatureBasilisk: return basilisk_generator_sound;
            case eCreatureYoungBehemoth: return behemoth_generator_sound;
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
            case eCreatureEfreet: return efreet_generator_sound;
            case eCreatureWoodElf: return elf_generator_sound;
            case eCreatureFireElemental: return fire_elemental_generator_sound;
            case eCreatureStoneGargoyle: return gargoyle_generator_sound;
            case eCreatureGenie: return genie_generator_sound;
            case eCreatureGoblinWolfRider: return wolf_rider_generator_sound;
            case eCreatureGnoll: return gnoll_generator_sound;
            case eCreatureGoblin: return goblin_generator_sound;
            case eCreatureGog: return gog_generator_sound;
            case eCreatureCopperGorgon: return gorgon_generator_sound;
            case eCreatureGreenDragon: return green_dragon_generator_sound;
            case eCreatureGriffin: return griffin_generator_sound;
            case eCreatureHarpy: return harpy_generator_sound;
            case eCreatureHellHound: return hell_hound_generator_sound;
            case eCreatureHydra: return hydra_generator_sound;
            case eCreatureImp: return imp_generator_sound;
            case eCreaturePrimitiveLizardman: return lizardman_generator_sound;
            case eCreatureMage: return mage_generator_sound;
            case eCreatureManticore: return manticore_generator_sound;
            case eCreatureMedusa: return medusa_generator_sound;
            case eCreatureMinotaur: return minotaur_generator_sound;
            case eCreatureMonk: return monk_generator_sound;
            case eCreatureNagaSentinel: return naga_generator_sound;
            case eCreatureSingleHornedDemon: return demon_generator_sound;
            case eCreatureOgre: return ogre_generator_sound;
            case eCreatureOrc: return orc_generator_sound;
            case eCreaturePitFiend: return pit_fiend_generator_sound;
            case eCreatureRedDragon: return red_dragon_generator_sound;
            case eCreatureRoc: return roc_generator_sound;
            case eCreatureApprenticeGremlin: return gremlin_generator_sound;
            case eCreatureLesserTitan: return titan_generator_sound;
            case eCreatureTreefolk: return treefolk_generator_sound;
            case eCreatureTroglodyte: return troglodyte_generator_sound;
            case eCreatureWaterElemental: return water_elemental_generator_sound;
            case eCreatureWight: return wight_generator_sound;
            case eCreatureWyvern: return wyvern_generator_sound;
            case eCreaturePegasus: return pegasus_generator_sound;
            case eCreatureUnicorn: return unicorn_generator_sound;
            case eCreatureLich: return lich_generator_sound;
            case eCreatureVampire: return vampire_generator_sound;
            case eCreatureSkeleton: return skeleton_generator_sound;
            case eCreatureZombie: return zombie_generator_sound;
            case eCreaturePikeman: return pikeman_generator_sound;
            case eCreatureLightCrossbowman: return crossbowman_generator_sound;
            case eCreatureSwordsman: return swordsman_generator_sound;
            default: return swordsman_generator_sound;
            }
        }
        case CREATURE_GENERATOR_4:
            if (thisCell->objectIndex == CREATURE_GENERATOR_4_ELEMENTAL_CONFLUX)
                return elemental_conflux_sound;
            if (thisCell->objectIndex == CREATURE_GENERATOR_4_GOLEM_FACTORY)
                return golem_factory_sound;
            break;
        default:
            // Other triggers have no looping sound.
            break;
        }
    } else {
        if (thisCell->type == NOTHING) {
            const TAdventureObjectType terrain = thisCell->get_special_terrain();
            if (terrain == CURSED_GROUND)
                return cursed_ground_sound;
            if (terrain == MAGIC_PLAINS)
                return magic_plains_sound;
        } else if (thisCell->type == TERRAIN_VOLCANO) {
            return volcano_sound;
        }
    }
    return invalid_sound;
}

void advManager::InsertSound(i32 x, i32 y, i32 z, i32 soundPriority,
                             i32 soundsType)
{
    if (x < 0 || y < 0 || z < 0 || x >= MAP_WIDTH || y >= MAP_HEIGHT)
        return;
    if (InBattleMusic() || Era::mapSoundsOff())
        return;

    const i32 soundId = GetSoundId(x, y, z);
    if (soundId == invalid_sound)
        return;

    // Retail bug: touchedSounds has 32 bits for 70 sound IDs. On x86
    // two IDs that differ by 32 set the same bit.
    i32 i;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (soundArray[i].soundId == soundId) {
            if (soundArray[i].priority > soundPriority) {
                soundArray[i].priority = soundPriority;
                touchedSounds |= 1u << (soundArray[i].soundId & 31);
            }
            return;
        }
    }

    if (soundsType == REFRESH_ACTIVE_SOUNDS)
        return;

    i32 iWorstPriority = soundPriority;
    i32 iWorstPriorityPos = -1;
    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; i++) {
        if (soundArray[i].priority > iWorstPriority) {
            iWorstPriority = soundArray[i].priority;
            iWorstPriorityPos = i;
        }
    }
    if (iWorstPriorityPos != -1) {
        if (soundArray[iWorstPriorityPos].soundId != invalid_sound)
            gpSoundManager->StopSample(
                loopedSample[soundArray[iWorstPriorityPos].soundId]->memSample.memHSample);

        soundArray[iWorstPriorityPos].soundId = soundId;
        soundArray[iWorstPriorityPos].priority = soundPriority;

        if (!CheckLoadSample(soundId)) {
            soundArray[iWorstPriorityPos].soundId = invalid_sound;
            soundArray[iWorstPriorityPos].priority = SOUND_PRIORITY_UNSET;
            return;
        }

        loopedSample[soundId]->memSample.memVolume =
            g_soundVolumes[soundPriority];
        loopedSample[soundId]->memSample.memLooping = MILES_LOOP_FOREVER;
        loopedSample[soundId]->memSample.memCindex = SOUND_CHANNEL_EFFECTS;
        gpSoundManager->MemorySample(loopedSample[soundId]);
        touchedSounds ^= 1u << (soundArray[iWorstPriorityPos].soundId & 31);
    }
}

// Follow the path from the hero to the destination. Arrows beyond
// today's movement allowance use the second set of frames.
void advManager::ShowRoute(i32 bUpdateScreen, i32 bReseed, i32 bChangeButton)
{
    i32 bMoveAvail = 0;

    if (!gpCurPlayer->IsLocalHuman())
        return;
    // 0x418D8D, 0x418E1D and 0x419153. ERA honors the button flag
    // when clearing the route too, including a failed path search.
    const i32 dimButton = !Era::plugins() || bChangeButton;
    if (gpCurPlayer->currHero == eHeroNone) {
        HideRoute(bUpdateScreen, false, dimButton);
        return;
    }
    hero* curr = gpGame->GetCurrHero();
    if (curr->targetX == NO_HERO_TARGET) {
        HideRoute(bUpdateScreen, true, dimButton);
        return;
    }

    SeedTo(curr->get_target());
    i32 steps = gpSearchArray->BuildPath(curr, PATH_UNLIMITED_MOBILITY);
    if (gpSearchArray->get_path_steps() > 0 && steps > 0) {
        memset(pRouteArray, 0,
               MAP_WIDTH * MAP_HEIGHT * gpGame->GetNumMapLevels()
                   * sizeof(u16));
        bShowRoute = 1;
        i32 testMobility = curr->currMobility;
        type_point point = curr->get_location();
        i32 i;
        for (i = gpSearchArray->get_path_steps() - 1; i >= 0; i--) {
            const EMapDirection dir = gpSearchArray->get_map_step(i);
            testMobility -= GetTerrainCost(curr, point, dir, testMobility);
            point.x += normalDirTable[dir].m_x;
            point.y += normalDirTable[dir].m_y;
            u16* RouteArrayPtr;
            if (i == 0) {
                RouteArrayPtr = GetRouteArrayPtr(point.x, point.y, point.z);
                *RouteArrayPtr = 1;
            } else {
                const EMapDirection nextDir = gpSearchArray->get_map_step(i - 1);
                RouteArrayPtr = GetRouteArrayPtr(point.x, point.y, point.z);
                *RouteArrayPtr = gbArrow[nextDir][dir] + 2;
            }
            if (testMobility < 0) {
                RouteArrayPtr = GetRouteArrayPtr(point.x, point.y, point.z);
                // Skip a destination and the left, straight and right arrows.
                *RouteArrayPtr += 1 + 3 * MAP_DIRECTION_COUNT;
                // The Game Enhancement Mod has other arrows from the third day on (0x4190D9).
                if (Era::plugins() && testMobility + curr->maxMobility < 0
                    && arrowTileset->GetNumFrames(0) >= 3 * (1 + 3 * MAP_DIRECTION_COUNT))
                    *RouteArrayPtr += 1 + 3 * MAP_DIRECTION_COUNT;
            } else {
                bMoveAvail = 1;
            }
        }
        if (bChangeButton) {
            i32 wStat = bMoveAvail ? widget::WIDGET_CLEAR_STATUS
                                     : widget::WIDGET_SET_STATUS;
            gpWindowManager->BroadcastMessage(
                MESSAGE_WIDGET, wStat, TAdventureMapWindow::MOVE_ID,
                widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);
        }
    } else
        HideRoute(bUpdateScreen, true, dimButton);
    if (bUpdateScreen) {
        CompleteDraw(false);
        UpdateScreen();
    }
}

void advManager::HideRoute(i32 bUpdateScreen, i32 bRemoveTarget,
                           i32 bChangeButton)
{
    // Retail bug: during the turn of a computer or a network player, and in
    // its replay, nothing is hidden. The arrows of your own route stay on
    // the map.
    if (!gpCurPlayer->IsLocalHuman()
        && (!giDebugLevel || !giShowComputerRoute))
        return;

    if (bChangeButton)
        gpWindowManager->BroadcastMessage(
            MESSAGE_WIDGET, widget::WIDGET_SET_STATUS,
            TAdventureMapWindow::MOVE_ID,
            widget::WIDGET_UPDATE | widget::WIDGET_DIMMED);

    if (bRemoveTarget) {
        if (gpCurPlayer->currHero != eHeroNone) {
            hero* curr = gpGame->GetCurrHero();
            curr->targetX = NO_HERO_TARGET;
            curr->targetY = NO_HERO_TARGET;
        }
    }

    if (!bShowRoute)
        return;
    bShowRoute = 0;
    if (bUpdateScreen) {
        CompleteDraw(false);
        UpdateScreen();
    }
}

void advManager::CheckDimHero()
{
    if (!gpCurPlayer->IsLocalHuman() || gpGame->GetCurrHeroId() == eHeroNone)
        return;
    if (!gpGame->GetCurrHero()->IsMobile()) {
        ShowRoute(1, 0, 0);
        gpAdvManager->advWindow->UpdateHeroLocators();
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

// Continue an incomplete search or seed a fresh path from this hero.
void advManager::SeedTo(type_point target)
{
    if (!gpCurPlayer->IsLocalHuman())
        return;

    if (gpCurPlayer->currHero == eHeroNone)
        return;

    hero* currHero = gpGame->GetCurrHero();
    type_point start(currHero->mapX, currHero->mapY, currHero->mapZ);

    if (!seedingValid) {
        gpSearchArray->SeedPosition(currHero, start, target,
                                    PATH_UNLIMITED_MOBILITY,
                                    cursorType == BOAT,
                                    const_normal_search,
                                    currHero->currMobility, false);
    } else if (!fullySeeded) {
        gpSearchArray->SeedPosition(currHero, start, target,
                                    PATH_UNLIMITED_MOBILITY,
                                    cursorType == BOAT,
                                    const_normal_search,
                                    currHero->currMobility, true);
    }
}

void advManager::ForceNewHover()
{
    if (!gpCurPlayer->IsLocalHuman())
        return;
    i32 x;
    i32 y;
    gpMouseManager->MouseCoords(x, y);
    lastHoverX = -1;
    ProcessHover(x, y);
}

void advManager::ScreenScroll(EMapDirection iDir, i32 bChangeMouse)
{
    static const i32 akScrollSpeedInc[SCROLL_SPEED_COUNT] = {
        1, 2, 3
    };
    gConfig.WindowScrollSpeed =
        limit(SCROLL_SPEED_SLOW, gConfig.WindowScrollSpeed, SCROLL_SPEED_FAST);

    i32 scrollInc = akScrollSpeedInc[gConfig.WindowScrollSpeed];
    i32 newMapOriginX = map_origin.x;
    i32 newMapOriginY = map_origin.y;
    iLastScrollTime = GameTime::Get();

    if (iDir >= MAP_DIRECTION_NORTH && iDir < MAP_DIRECTION_COUNT) {
        const tilePoint& step = normalDirTable[iDir];
        newMapOriginX += step.m_x * scrollInc;
        newMapOriginY += step.m_y * scrollInc;
    }

    if (bChangeMouse)
        gpMouseManager->SetPointer(iDir + ADV_SCROLL_POINTER,
                                   mouseManager::ADVENTURE_SET);

    if (newMapOriginX < -gScreen.heroColumn)
        newMapOriginX = -gScreen.heroColumn;
    if (newMapOriginX > MAP_WIDTH - 1 - gScreen.heroColumn)
        newMapOriginX = MAP_WIDTH - 1 - gScreen.heroColumn;
    if (newMapOriginY < -gScreen.heroRow)
        newMapOriginY = -gScreen.heroRow;
    if (newMapOriginY > MAP_HEIGHT - 1 - gScreen.heroRow)
        newMapOriginY = MAP_HEIGHT - 1 - gScreen.heroRow;

    if (newMapOriginX != map_origin.x || newMapOriginY != map_origin.y) {
        DemobilizeCurrHero(false, false);
        const i32 oldMapOriginX = map_origin.x;
        const i32 oldMapOriginY = map_origin.y;
        map_origin.x = newMapOriginX;
        map_origin.y = newMapOriginY;
        UpdateRadar(true, true, false, false, false);
        TNoIdleWait awake(gHDOptions.higherFps != HIGHER_FPS_OFF);
        if (SmoothMovementIsOn())
            GlideView(oldMapOriginX, oldMapOriginY);
        CompleteDraw(false);
        UpdateScreen();
    }
}

// A glide covers 5/21 of its distance in each frame of 1/60 second, so
// that the fifth would pass the end and four are drawn, in the 70 ms
// between two scrolls at the screen's edge.
enum { VIEW_GLIDE_PARTS = 21, VIEW_GLIDE_STEP = 5 };

// One axis of a glide with `left` of its parts still to go. The view's
// edge stands between two cells: origin is the farther one on the way,
// and the offset, 0 to 31 pixels, moves the picture back from there.
//
//     from                  edge        from + distance
//      |--------|--------|---v----|--------|
//                            +-------------+  still to go
//                            +----+           offset
static void GlideAxis(i32 from, i32 distance, i32 left, i32& origin,
                      i32& offset)
{
    const i32 direction = distance > 0 ? 1 : -1;
    const i32 cells = abs(distance);
    const i32 remaining = cells * left;
    origin = from
        + direction * (((cells + 1) * VIEW_GLIDE_PARTS - remaining) / VIEW_GLIDE_PARTS);
    offset = direction * ((remaining * ADV_TILE_SIZE / VIEW_GLIDE_PARTS) % ADV_TILE_SIZE);
}

// The caller has set the new origin and draws the last picture, with the
// view on its cells: an axis that did not scroll loses the offset of a
// dragged map there.
void advManager::GlideView(i32 fromX, i32 fromY)
{
    const u32 startTime = iLastScrollTime;
    const i32 distanceX = map_origin.x - fromX;
    const i32 distanceY = map_origin.y - fromY;
    for (i32 frame = 1; frame * VIEW_GLIDE_STEP < VIEW_GLIDE_PARTS; ++frame) {
        const i32 left = VIEW_GLIDE_PARTS - frame * VIEW_GLIDE_STEP;
        i32 viewX = map_origin.x;
        i32 viewY = map_origin.y;
        if (distanceX != 0)
            GlideAxis(fromX, distanceX, left, viewX, scrollX);
        if (distanceY != 0)
            GlideAxis(fromY, distanceY, left, viewY, scrollY);
        CompleteDraw(viewX, viewY, map_origin.z, false, true);
        gpWindowManager->UpdateScreen(ADVENTURE_SCREEN_X, ADVENTURE_SCREEN_Y,
                                      gScreen.MapUpdateWidth(),
                                      gScreen.MapViewHeight());
        GameTime::DelayTil(startTime + SmoothFrameTime(frame));
    }
    scrollX = 0;
    scrollY = 0;
}

void advManager::CheckScreenScroll()
{
    const u32 scrollIntervalMs = 70;
    i32 rx;
    i32 ry;
    EMapDirection direction = MAP_DIRECTION_NONE;

    // The pointer at the screen's edge does not scroll while it drags the
    // map, nor ever with that drag setting.
    if (MapDragEnabled()) {
        if (gHDOptions.dragMap == DRAG_MAP_NO_EDGE_SCROLL)
            return;
        if (m_mapDrag.active && (ButtonHeld(platform::buttonRight) || ButtonHeld(platform::buttonMiddle)))
            return;
    }

    gpMouseManager->MouseCoords(rx, ry);

    const i32 scrollRight = gScreen.width - HOVER_SCROLL_MARGIN;
    const i32 scrollBottom = gScreen.height - HOVER_SCROLL_MARGIN;
    if (rx >= 0 && rx < gScreen.width && ry >= 0
        && ry < gScreen.height) {
        if (rx < HOVER_SCROLL_MARGIN) {
            if (ry < HOVER_SCROLL_MARGIN)
                direction = MAP_DIRECTION_NORTHWEST;
            else if (ry > scrollBottom)
                direction = MAP_DIRECTION_SOUTHWEST;
            else
                direction = MAP_DIRECTION_WEST;
        } else if (rx > scrollRight) {
            if (ry < HOVER_SCROLL_MARGIN)
                direction = MAP_DIRECTION_NORTHEAST;
            else if (ry > scrollBottom)
                direction = MAP_DIRECTION_SOUTHEAST;
            else
                direction = MAP_DIRECTION_EAST;
        } else if (ry < HOVER_SCROLL_MARGIN) {
            direction = MAP_DIRECTION_NORTH;
        } else if (ry > scrollBottom) {
            direction = MAP_DIRECTION_SOUTH;
        }
    }
    if (direction != MAP_DIRECTION_NONE) {
        u32 curTime = GameTime::Get();
        if (curTime - iLastScrollTime >= scrollIntervalMs) {
            iLastScrollTime += scrollIntervalMs;
            if (curTime - iLastScrollTime >= scrollIntervalMs)
                iLastScrollTime = curTime - scrollIntervalMs;

            i32 oldMapOriginX = map_origin.x;
            i32 oldMapOriginY = map_origin.y;
            ScreenScroll(direction, 1);
            if (gpMouseManager->GetFrame() >= ADV_SCROLL_POINTER
                && gpMouseManager->GetFrame() <= ADV_SCROLL_NORTHWEST
                && oldMapOriginX == map_origin.x
                && oldMapOriginY == map_origin.y)
                gpMouseManager->SetPointer(ADV_ARROW_POINTER,
                                           mouseManager::ADVENTURE_SET);
        }
    } else {
        iLastScrollTime = GameTime::Get();
    }
}

bool advManager::MapDragEnabled()
{
    return gHDOptions.active && gHDOptions.dragMap != DRAG_MAP_OFF;
}

// The map view, edges included.
bool advManager::InMapView(i32 x, i32 y)
{
    return x >= ADVENTURE_VIEW_LEFT && x <= gScreen.mapViewRight
        && y >= ADVENTURE_VIEW_TOP && y <= gScreen.mapViewBottom;
}

// With the drag setting on, a press of the right or middle button in the
// map view starts a drag;
// its release ends it, and a middle click (the pointer within 6 pixels
// of the press) opens the quick menu. While the drag lasts the map
// follows the pointer. The pointer's place on the map view counts the
// part-cell offset, so hovering and clicking find the cell drawn under
// it. True when the message needs no more handling here.
bool advManager::HandleMapPointer(message& msg)
{
    const i32 menuClickDistance = 7;
    // Without the drag, a middle release anywhere opens the quick menu.
    if (!MapDragEnabled()) {
        if (msg.id == MESSAGE_MIDDLE_BUTTON_UP)
            QuickMenu(msg.mouseX, msg.mouseY);
        return msg.id == MESSAGE_MIDDLE_BUTTON_DOWN
            || msg.id == MESSAGE_MIDDLE_BUTTON_UP
            || msg.id == MESSAGE_RIGHT_BUTTON_NOTICE;
    }
    const bool pressed = msg.id == MESSAGE_MIDDLE_BUTTON_DOWN
        || (msg.id == MESSAGE_RIGHT_BUTTON_NOTICE && msg.codeX != RIGHT_BUTTON_NOTICE_UP);
    const bool released = msg.id == MESSAGE_MIDDLE_BUTTON_UP
        || (msg.id == MESSAGE_RIGHT_BUTTON_NOTICE && msg.codeX == RIGHT_BUTTON_NOTICE_UP);
    if (pressed) {
        if (InMapView(msg.mouseX, msg.mouseY))
            BeginMapDrag(msg.mouseX, msg.mouseY,
                         msg.id == MESSAGE_MIDDLE_BUTTON_DOWN);
        return true;
    }
    if (released) {
        if (m_mapDrag.active && msg.id == MESSAGE_MIDDLE_BUTTON_UP
            && m_mapDrag.middleButton
            && abs(msg.mouseX - m_mapDrag.pressX) < menuClickDistance
            && abs(msg.mouseY - m_mapDrag.pressY) < menuClickDistance)
            QuickMenu(msg.mouseX, msg.mouseY);
        if (m_mapDrag.active)
            EndMapDrag();
        return true;
    }

    if (msg.id == MESSAGE_MOUSE_MOVE && m_mapDrag.active) {
        // A release that a popup took ends the drag too.
        if (ButtonHeld(platform::buttonRight) || ButtonHeld(platform::buttonMiddle))
            DragMapTo(msg.mouseX, msg.mouseY);
        else
            EndMapDrag();
    }

    if ((msg.id == MESSAGE_MOUSE_MOVE || msg.id == MESSAGE_WIDGET)
        && InMapView(msg.mouseX, msg.mouseY)) {
        msg.mouseX -= scrollX;
        msg.mouseY -= scrollY;
    }
    return false;
}

// The selected hero is stamped back on its cell, so it moves with the
// map instead of staying at the view's centre.
void advManager::BeginMapDrag(i32 x, i32 y, bool middleButton)
{
    m_mapDrag.active = true;
    m_mapDrag.middleButton = middleButton;
    m_mapDrag.pressX = x;
    m_mapDrag.pressY = y;
    m_mapDrag.anchorX = x - scrollX;
    m_mapDrag.anchorY = y - scrollY;
    m_mapDrag.originX = map_origin.x;
    m_mapDrag.originY = map_origin.y;
    ArmPointerDrag(x, y);
    DemobilizeCurrHero(false, true);
    m_mapDrag.lastDrawTime = GameTime::Get() - MAP_DRAG_DRAW_INTERVAL - 1;
}

// The cell under the anchor stays under the pointer: whole cells move
// the view's origin, the rest becomes the part-cell offset.
void advManager::DragMapTo(i32 x, i32 y)
{
    const i32 dx = m_mapDrag.anchorX - x;
    const i32 dy = m_mapDrag.anchorY - y;
    scrollX = -(dx % ADV_TILE_SIZE);
    scrollY = -(dy % ADV_TILE_SIZE);
    map_origin.x = m_mapDrag.originX + dx / ADV_TILE_SIZE;
    map_origin.y = m_mapDrag.originY + dy / ADV_TILE_SIZE;
    ClampDraggedView();
    StampLocalHero();
    DrawDraggedMap();
}

void advManager::EndMapDrag()
{
    m_mapDrag.active = false;
    StampLocalHero();
    DrawDraggedMap();
}

// The view's centre cell can reach every cell of the map but no further;
// at a limit the part-cell offset goes.
void advManager::ClampDraggedView()
{
    const i32 left = map_origin.x * ADV_TILE_SIZE - scrollX;
    const i32 top = map_origin.y * ADV_TILE_SIZE - scrollY;
    if (left <= -gScreen.heroColumn * ADV_TILE_SIZE) {
        map_origin.x = -gScreen.heroColumn;
        scrollX = 0;
    }
    if (left >= (MAP_WIDTH - gScreen.heroColumn - 1) * ADV_TILE_SIZE) {
        map_origin.x = MAP_WIDTH - gScreen.heroColumn - 1;
        scrollX = 0;
    }
    if (top <= -gScreen.heroRow * ADV_TILE_SIZE) {
        map_origin.y = -gScreen.heroRow;
        scrollY = 0;
    }
    if (top >= (MAP_HEIGHT - gScreen.heroRow - 1) * ADV_TILE_SIZE) {
        map_origin.y = MAP_HEIGHT - gScreen.heroRow - 1;
        scrollY = 0;
    }
}

// The local player's selected hero, which another player's turn does
// not stop, stands on its cell again without stopping or turning.
void advManager::StampLocalHero()
{
    const playerData* player = gpGame->GetLocalPlayer();
    if (player->currHero == eHeroNone || !bCurHeroMobile)
        return;
    bCurHeroMobile = false;
    gpGame->GetHero(player->currHero)->obscure_cell();
    cursorVisible = false;
}

// The HD edition's keys on the adventure map.
void advManager::ProcessHDKey(const message& msg, bool keyTaken)
{
    i32 x;
    i32 y;
    gpMouseManager->MouseCoords(x, y);
    // The status bar is worked out again for whatever the pointer is on.
    advWindow->ForgetHover();
    gpInputManager->Push(MESSAGE_MOUSE_MOVE, 0, 0, x, y);
    if (!keyTaken)
        return;

    playerData* player = gpGame->GetLocalPlayer();
    switch (msg.codeX) {
    case KEYCODE_R:
        gbShowSpellReach = !gbShowSpellReach;
        break;
    case KEYCODE_G:
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                                   mouseManager::DEFAULT_SET);
        OpenKingdomThievesGuild();
        break;
    case KEYCODE_B:
        if (player == gpCurPlayer) {
            gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                                       mouseManager::DEFAULT_SET);
            DoKingdomMarketplace(NULL);
            RedrawAdvScreen(true, false);
        }
        break;
    case KEYCODE_F5:
        QuickMenu(x, y);
        break;
    }

    // 1 to 9 put on artifact suits 1 to 9, 0 the outfit worn before; with
    // Left Shift held, artifacts the suit does not use stay worn.
    if (kHDArtifactSuits && msg.codeX >= KEYCODE_1 && msg.codeX <= KEYCODE_0
        && player == gpCurPlayer && player->currHero != eHeroNone
        && !KeyHeld(platform::keyControl)) {
        gpGame->GetHero(player->currHero)->PutOnSuit(msg.codeX - KEYCODE_1,
                                                     KeyHeld(platform::keyLeftShift));
        UpdBottomViewHero(true);
        advWindow->draw_bottom_view(true);
        button::PlayClickSound();
    }
}

// The army the status panel shows: the local player's selected hero's,
// or on the player's turn the selected town's when the player owns it
// (owner is then the town's garrison hero, if any). NULL otherwise.
armyGroup* advManager::BottomPanelArmy(hero*& owner)
{
    owner = NULL;
    playerData* player = gpGame->GetLocalPlayer();
    if (player != gpCurPlayer || !gpCurPlayer->IsLocalHuman())
        return NULL;
    if (CurrentBottomView == BVTYPE_HERO && player->currHero != eHeroNone) {
        owner = gpGame->GetHero(player->currHero);
        return &owner->heroArmy;
    }
    if (CurrentBottomView == BVTYPE_TOWN && player->currTown != NO_TOWN_ID) {
        town* place = gpGame->GetTown(player->currTown);
        if (place->playerOwner != gpGame->GetLocalPlayerGamePos())
            return NULL;
        if (place->garrisonHero != eHeroNone)
            owner = gpGame->GetHero(place->garrisonHero);
        return &place->get_army();
    }
    return NULL;
}

// The army slot under a screen point of the status panel, or NO_ARMY_SLOT.
//
//   +------------------+
//   |   0     1     2  |  each slot: from 1 left of its icon to 34
//   | 3    4     5   6 |  right, from 7 above to 39 below
//   +------------------+
i32 advManager::BottomArmySlotAt(i32 x, i32 y) const
{
    const i32 leftOfIcon = 1;
    const i32 rightOfIcon = 34;
    const i32 aboveIcon = 7;
    const i32 belowIcon = 39;
    const i32 panelX = gScreen.stretchX + type_bottom_view_window::BOTTOM_VIEW_X;
    const i32 panelY = type_bottom_view_window::BOTTOM_VIEW_Y + gScreen.panelExtraHeight;
    for (i32 slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        i32 slotX;
        i32 slotY;
        type_bottom_view_window::ArmySlotPosition(slot, slotX, slotY);
        slotX += panelX;
        slotY += panelY;
        if (x >= slotX - leftOfIcon && x <= slotX + rightOfIcon
            && y >= slotY - aboveIcon && y <= slotY + belowIcon)
            return slot;
    }
    return NO_ARMY_SLOT;
}

void advManager::MarkBottomArmySlot(i32 slot)
{
    m_bottomArmySlot = slot;
    UpdBottomView(true, true, true);
}

// HD: a click on the panel's army. With a slot marked, Shift and a
// click on an empty slot or one of the same creature splits; the
// modifier keys of the army shortcuts act on the clicked stack; else the
// first click marks a stack, a second on it shows the creature, on
// another of its kind merges and on any other swaps. A right click
// shows the creature. True when the click was the panel army's.
bool advManager::ClickBottomArmy(const message& msg, bool rightClick)
{
    hero* owner;
    armyGroup* army = BottomPanelArmy(owner);
    const i32 slot = army ? BottomArmySlotAt(msg.mouseX, msg.mouseY) : NO_ARMY_SLOT;
    if (slot < 0) {
        if (m_bottomArmySlot >= 0)
            MarkBottomArmySlot(NO_ARMY_SLOT);
        return false;
    }

    // Where the creature's window opens, left of the panel.
    const i32 armyFromRight = 514;
    const i32 armyPopupY = 289;
    const i32 armyDialogY = 243;
    const i32 armyX = gScreen.width - armyFromRight;
    if (rightClick) {
        if (army->armies[slot] != eCreatureNone)
            gpGame->ViewArmy(*army, slot, owner, NULL, armyX, armyPopupY, false, true);
        return true;
    }

    const i32 marked = m_bottomArmySlot;
    if (marked >= 0 && marked != slot && (msg.qualifier & MESSAGE_MODIFIER_SHIFT_KEYS)
        && (army->armies[slot] == eCreatureNone
            || army->armies[slot] == army->armies[marked])) {
        m_bottomArmySlot = NO_ARMY_SLOT;
        army->SplitArmy(marked, army, slot, false, false);
        UpdBottomView(true, true, true);
        return true;
    }

    if (ArmyShortcutClick(msg.qualifier, army, slot, NULL, owner != NULL, NO_ARMY_SLOT)) {
        m_bottomArmySlot = NO_ARMY_SLOT;
        if (owner && CurrentBottomView == BVTYPE_HERO)
            RecomputeHeroMovement(owner);
        UpdBottomView(true, true, true);
        return true;
    }

    if (marked < 0) {
        if (army->armies[slot] != eCreatureNone)
            MarkBottomArmySlot(slot);
        return true;
    }
    m_bottomArmySlot = NO_ARMY_SLOT;
    if (marked == slot) {
        TCreatureType before[armyGroup::ARMY_GROUP_SLOT_COUNT];
        i32 i;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
            before[i] = army->armies[i];
        gpGame->ViewArmy(*army, slot, owner, NULL, armyX, armyDialogY,
                         owner ? owner->heroArmy.GetNumArmies() > 1 : true,
                         false);
        bool changed = false;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            if (before[i] != army->armies[i])
                changed = true;
        }
        if (changed && owner)
            RecomputeHeroMovement(owner);
        RedrawAdvScreen(true, false);
        return true;
    }
    if (army->armies[slot] == army->armies[marked])
        army->Combine(marked, *army, slot);
    else if (Era::Troops::swap(*army, marked, *army, slot)) {
        std::swap(army->armies[slot], army->armies[marked]);
        std::swap(army->numTroops[slot], army->numTroops[marked]);
    }
    UpdBottomView(true, true, true);
    return true;
}

// HD works a hero's day's movement out again when the panel changes its
// army, and redraws the route.
void advManager::RecomputeHeroMovement(hero* owner)
{
    Reseed();
    owner->maxMobility = owner->GetMobility();
    ShowRoute(true, false, true);
}

void advManager::ScrollListsWithWheel(const message& msg)
{
    // The lists with their arrows, a pixel or two wider on each side; the
    // columns are counted from the screen's right edge. The two arrows
    // together are as high as one row.
    const i32 townListLeft = 54;
    const i32 heroListLeft = 192;
    const i32 heroListRight = 126;
    const i32 width = gScreen.width;
    const i32 top = 194;
    const i32 townBottom = (advWindow->TownSlots() + 1)
        * TAdventureMapWindow::TALL_PANEL_STEP + (top + 1);
    if (msg.codeX == 0 || msg.mouseY <= top || msg.mouseY > townBottom)
        return;
    const bool up = msg.codeX > 0;
    if (msg.mouseX >= width - townListLeft)
        advWindow->DoTownKnob(up);
    else if (msg.mouseX >= width - heroListLeft && msg.mouseX <= width - heroListRight
             && advWindow->HeroSlots() <= TAdventureMapWindow::NUM_HERO_BUTTONS)
        advWindow->DoHeroKnob(up);
}

void advManager::QuickMenu(i32 x, i32 y)
{
    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);
    {
        TQuickMenuWindow menu(x, y);
        menu.DoModal(false);
    }
    const i32 chosen = gpWindowManager->dialogReturn;
    RedrawAdvScreen(true, false);
    switch (chosen) {
    case TQuickMenuWindow::MARKETPLACE_ID:
        // The marketplace of the player's towns, on the player's turn.
        if (giCurPlayer == gpGame->GetLocalPlayerGamePos()
            && DoKingdomMarketplace(NULL))
            RedrawAdvScreen(true, false);
        break;
    case TQuickMenuWindow::THIEVES_GUILD_ID:
        OpenKingdomThievesGuild();
        break;
    case TQuickMenuWindow::SPELL_REACH_ID:
        gbShowSpellReach = !gbShowSpellReach;
        break;
    case TQuickMenuWindow::MAP_GRID_ID:
        m_drawMapGrid = !m_drawMapGrid;
        break;
    case TQuickMenuWindow::REPLAY_OWN_TURN_ID:
        gpGame->play_recorded_events(true);
        break;
    }
}

// At most one redraw every MAP_DRAG_DRAW_INTERVAL milliseconds.
void advManager::DrawDraggedMap()
{
    if (GameTime::ElapsedSince(m_mapDrag.lastDrawTime) <= MAP_DRAG_DRAW_INTERVAL)
        return;
    m_mapDrag.lastDrawTime = GameTime::Get();
    UpdateRadar(true, true, false, false, false);
    CompleteDraw(false);
    UpdateScreen();
}

i32 advManager::MouseInScrollZone()
{
    i32 rx;
    i32 ry;
    gpMouseManager->MouseCoords(rx, ry);
    if (rx < 0 || rx >= gScreen.width || ry < 0 || ry >= gScreen.height)
        return 0;
    if (rx < HOVER_SCROLL_MARGIN
        || rx > gScreen.width - HOVER_SCROLL_MARGIN
        || ry < HOVER_SCROLL_MARGIN
        || ry > gScreen.height - HOVER_SCROLL_MARGIN)
        return 1;
    return 0;
}

void advManager::SetInitialMapOrigin()
{
    lastHoverX = lastHoverY = 0;

    if (gpCurPlayer->IsLocalHuman() && gpGame->GetCurrTownId() != NO_TOWN_ID) {
        town* curr = gpGame->GetCurrTown();
        map_origin.x = curr->mapX - gScreen.heroColumn;
        map_origin.y = curr->mapY - gScreen.heroRow;
        map_origin.z = curr->mapZ;
    } else if (gpCurPlayer->IsLocalHuman()) {
        MobilizeCurrHero(BETWEEN_HERO_MOVES, false, false);
    } else {
        // Unreachable.
        // The assignment of gpCurPlayer to usePlayer. The preceding
        // branches already cover local human players.
        playerData* usePlayer;
        if (gpCurPlayer->IsLocalHuman())
            usePlayer = gpCurPlayer;
        else
            usePlayer = gpGame->GetLocalPlayer();
        if (usePlayer->numHeroes > 0) {
            hero* currHero = &gpGame->heroPool[usePlayer->heroes[0]];
            map_origin.x = currHero->mapX - gScreen.heroColumn;
            map_origin.y = currHero->mapY - gScreen.heroRow;
            map_origin.z = currHero->mapZ;
        } else if (usePlayer->numTowns > 0) {
            town* currTown = &gpGame->townPool[usePlayer->towns[0]];
            map_origin.x = currTown->mapX - gScreen.heroColumn;
            map_origin.y = currTown->mapY - gScreen.heroRow;
            map_origin.z = currTown->mapZ;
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
    Reseed();

    CheckDimNextHeroBut();
}

void PopupPlayerTurnInfo()
{
    if (platform::isMinimized())
        platform::restoreWindow();

    gpSoundManager->StopMP3();
    platform::raiseWindow();
    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);

    if (gpCurPlayer->IsLocalHuman()) {
    } else {
        gpAdvManager->OverrideBottomView(
            advManager::BVTYPE_NONE, advManager::BOTTOM_VIEW_LONG_TIME);
    }

    gpSoundManager->m_playSounds = 1;
    SAMPLE2 sample2 = LoadPlaySample("SysMsg.wav");

    if (!gbGoSolo) {
        char cText[256];
        sprintf(cText, (*GameText)[GENERAL_TEXT_PLAYER_TURN_FORMAT],
                gpGame->GetLocalPlayer()->GetName());

        while (true) {
            NormalDialogTimeOut(cText, NORMAL_DIALOG_DEFAULT, DIALOG_TIMEOUT_MS,
                                DIALOG_CENTER, DIALOG_CENTER, RES_COLOR,
                                gpGame->GetLocalPlayerGamePos());
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_TIMEOUT)
                break;
            if (platform::isMinimized())
                platform::restoreWindow();
            platform::raiseWindow();
            platform::sleep(500);
            // Replay the notification after a timed-out dialog.
            sample2 = LoadPlaySample("SysMsg.wav");
            if (g_turnDuration.IsExpired())
                break;
        }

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
            // The last step of a computer's hero is drawn, but not shown yet.
            // Retail bug: the original opens the dialog without it.
            gpWindowManager->UpdateScreen();
            NormalDialogTimeOut((*GameText)[GENERAL_TEXT_PRESS_ESC_TO_CANCEL_SOLO_MODE],
                                NORMAL_DIALOG_YESNO, 2000);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
                gpGame->player[giSoloPos].isHuman = true;
                gpGame->player[giSoloPos].isLocal = true;
                giCurWatchPlayerBit = 1 << giSoloPos;
                gbGoSolo = false;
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

    if ((gpGame->day != DAY_OF_WEEK_MONDAY
         || (gpGame->week == 1 && gpGame->month == 1))
        && gbRemoteOn && gpCurPlayer->IsLocalHuman()) {
        gpSoundManager->m_playSounds = 1;
        StartAITheme();
        gpSoundManager->m_playSounds = 0;
        giForceSwitchMusic = GameTime::Get();
    }
    gpGame->DoNewTurn();

    advWindow->UpdateHeroLocators();
    advWindow->UpdateTownLocators();
    advWindow->UpdateResourceDisplay(true, true);

    gpAdvManager->ForceNewHover();

    gpSoundManager->m_playSounds = 1;
    if (gpGame->bIsCheater && !gbLastCheaterState) {
        gbLastCheaterState = 1;
        sprintf(gText, "%s\n",
                (*GameText)[GENERAL_TEXT_CHEAT_DETECTED]);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
    }
    if (giDebugLevel > 0 && !gbLastDebugState) {
        gbLastDebugState = 1;
        sprintf(gText, "%s\n", (*GameText)[GENERAL_TEXT_DEBUG_LEVEL_DETECTED]);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
    }
}

void advManager::LoadRemote(bool makeOrig)
{
    g_turnDuration.Clear();
    CHourGlass hourGlass(true);

    i32 iMonthType = giMonthType;
    i32 iMonthTypeExtra = giMonthTypeExtra;
    type_week_type iWeekType = giWeekType;
    i32 iWeekTypeExtra = giWeekTypeExtra;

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

void advManager::TrimLoopingSounds(i32 iMaxSoundsAllowed)
{
    if (giHighMemBuffer > 0)
        iMaxSoundsAllowed += giHighMemBuffer / 100;

    if (MAP_WIDTH != MAP_DIMENSION_EXTRA_LARGE)
        ++iMaxSoundsAllowed;

    const i32 count = i32(loopedSample.size());
    if (iMaxSoundsAllowed >= count)
        return;

    std::vector<i8> bSaveSounds(count, 0);
    i32 i;
    i32 iSoundsFound = 0;

    for (i = 0; i < ADVENTURE_ACTIVE_SOUND_COUNT; ++i) {
        if (soundArray[i].soundId >= 0
            && soundArray[i].soundId < count)
            ++bSaveSounds[soundArray[i].soundId];
    }

    for (i = 0; i < count; ++i) {
        if (bSaveSounds[i])
            ++iSoundsFound;
    }

    if (iSoundsFound < iMaxSoundsAllowed) {
        for (i = 0; i < count; ++i) {
            if (!bSaveSounds[i] && loopedSample[i]) {
                ++bSaveSounds[i];
                ++iSoundsFound;
                if (iSoundsFound >= iMaxSoundsAllowed)
                    break;
            }
        }
    }

    for (i = 0; i < count; ++i) {
        if (loopedSample[i] && !bSaveSounds[i]) {
            ResourceManager::Dispose(loopedSample[i]);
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

// A monster stack on the point or one of its eight neighbors guards
// it, unless one of the two lies on water and the other on land. The
// search runs down each column, left to right, and skips the stack at
// excluded. An entrance that cannot be entered from the row above is
// not guarded from that row. SetupAdjacentMons marks every guarded
// square with MAP_EXTRA_MONSTER.
//
//   search order       entrance closed from above
//     1  4  7            .  .  .
//     2 [5] 8            1 [3] 5
//     3  6  9            2  4  6        [ ] the point
bool advManager::FindAdjacentMonster(type_point point, type_point& result, type_point excluded)
{
    RECT rect;
    i32 x;
    i32 y;
    NewmapCell* map_cell;

    rect.left = max(0, point.x - 1);
    rect.top = max(0, point.y - 1);
    rect.right = min(MAP_WIDTH, point.x + 2);
    rect.bottom = min(MAP_HEIGHT, point.y + 2);

    map_cell = map->cell(point);
    bool centerIsWater = map_cell->GroundSet == eTerrainWater;
    if (map_cell->cell_is_trigger()) {
        TAdventureObjectType objectType = map_cell->get_map_object();
        if (!akAdvObjectTypeTraits[objectType].m_approachFromAnyDirection)
            rect.top = point.y;
    }

    for (x = rect.left; x < rect.right; ++x) {
        for (y = rect.top; y < rect.bottom; ++y) {
            map_cell = map->cell(x, y, point.z);
            if (map_cell->type == MONSTER && map_cell->is_trigger) {
                if ((map_cell->GroundSet == eTerrainWater) != centerIsWater)
                    continue;
                if (x != excluded.x || y != excluded.y
                    || point.z != excluded.z) {
                    result.x = x;
                    result.y = y;
                    result.z = point.z;
                    return true;
                }
            }
        }
    }
    return false;
}

// If the acting player is out, give control to the next surviving human.
// The second scan advances before testing, so it skips the next seat
// and examines the acting player last.
void ComputeAdvNetControl()
{
    if (!gbRemoteOn) {
        gbThisNetGotAdventureControl = 1;
        return;
    }

    i32 i;
    i32 iLastHuman = NO_PLAYER;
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

    // Retail bug: i advances before the first test, so the next player is
    // skipped. The current player is tested last instead.
#if HOMM3_FIX_BUGS
    i = giCurPlayer;
    do {
        i = (i + 1) % kNumPlayers;
        if (!gpGame->playerDead[i] && gpGame->IsHuman(i))
            iLastHuman = i;
    } while (i != giCurPlayer);
#else
    i = (giCurPlayer + 1) % kNumPlayers;
    while (i != giCurPlayer) {
        i = (i + 1) % kNumPlayers;
        if (!gpGame->playerDead[i] && gpGame->IsHuman(i))
            iLastHuman = i;
    }
#endif
    gbThisNetGotAdventureControl = gpGame->IsLocalHuman(iLastHuman);
}

i32 MapExtraPosAndAdjacentsSet(i32 x, i32 y, i32 z, u8 bit)
{
    // HE:P can teleport a hero from off the map. A step at the edge can
    // also have a visible neighbor even when the center lies outside.
    if (z < 0 || z >= gpGame->GetNumMapLevels())
        return 0;
    if (x >= 0 && x < MAP_WIDTH && y >= 0 && y < MAP_HEIGHT && (GetMapExtra(x, y, z) & bit))
        return 1;

    for (i32 x2 = x - 1; x2 <= x + 1; ++x2) {
        if (x2 < 0 || x2 >= MAP_WIDTH)
            continue;
        for (i32 y2 = y - 1; y2 <= y + 1; ++y2) {
            if (y2 < 0 || y2 >= MAP_HEIGHT)
                continue;
            if (GetMapExtra(x2, y2, z) & bit)
                return 1;
        }
    }
    return 0;
}

// The local player's faction determines the puzzle art. Fade in the map
// only if at least one piece is missing.
void advManager::ViewPuzzle()
{
    if (MapDragEnabled()) {
        scrollX = 0;
        scrollY = 0;
    }
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    DemobilizeCurrHero();
    i32 iPlayer = gpGame->GetLocalPlayerGamePos();
    gpGame->SetupPuzzlePieces(iPlayer, 0);
    TPuzzleWindow puzzle_window(gpGame->get_alignment(iPlayer));
    SAMPLE2 sample2 = LoadPlaySample("Obelisk.wav");
    puzzle_window.UpdatePuzzle(1);
    // A puzzle dialog leaves the map's corners visible; their gems are
    // already drawn.
    if (!gScreen.highResolutionLayout)
        DrawAdventureMapGems();
    gpWindowManager->UpdateScreen();

    if (gpGame->numObelisks > 0) {
        // The puzzle's map area, on the screen.
        const i32 areaX = TPuzzleWindow::DialogX() + ADVENTURE_VIEW_LEFT;
        const i32 areaY = TPuzzleWindow::DialogY() + ADVENTURE_VIEW_TOP;
        gpWindowManager->SaveFizzleSourceX(
            areaX, areaY, ADVENTURE_VIEW_WIDTH, ADVENTURE_VIEW_HEIGHT);
        // The search frame round the Grail is the same on every screen;
        // the dialog's position moves the map under it to match.
        type_point origin = gpGame->get_puzzle_origin();
        origin.x -= TPuzzleWindow::DialogX() / ADV_TILE_SIZE;
        origin.y -= TPuzzleWindow::DialogY() / ADV_TILE_SIZE;
        PuzzleDraw(origin.x, origin.y, origin.z,
                   gpGame->ultimateX, gpGame->ultimateY);
        // Without saturation the map turns grey, whatever the hue.
        const float hue = 0.625f;
        const float saturation = 0.0f;
        gpWindowManager->screenBitmap->Colorize(
            areaX, areaY, ADVENTURE_VIEW_WIDTH, ADVENTURE_VIEW_HEIGHT,
            hue, saturation);
        i32 piecesNotFound = puzzle_window.UpdatePuzzle(0);
        DrawAdventureMapGems();
        // The high-resolution layout reveals the pieces three times faster.
        const i32 originalRevealTime = 220;
        const i32 revealTime = gScreen.highResolutionLayout
            ? originalRevealTime / 3 : originalRevealTime;
        if (piecesNotFound != TPuzzleWindow::PUZZLE_PIECE_COUNT)
            gpWindowManager->FizzleForwardX(
                areaX, areaY, ADVENTURE_VIEW_WIDTH, ADVENTURE_VIEW_HEIGHT,
                revealTime);
        else
            gpWindowManager->ReleaseFizzleSource();
    }

    puzzle_window.DoModal(false);
    ClearMemSample(sample2);

    if (!gbInViewWorld) {
        RedrawAdvScreen();
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
        SetEnvironmentOrigin(get_map_center(), 1);
    }
}

// Mark the Grail's location with the first route arrow frame.
void advManager::PuzzleDraw(i32 startX, i32 startY, i32 z, i32 ultX, i32 ultY)
{
    // The view draws everything; a puzzle dialog keeps only the part
    // under it, so the map round the dialog stays as it was.
    Bitmap16Bit* around = NULL;
    if (gScreen.highResolutionLayout) {
        around = new Bitmap16Bit(gScreen.width, gScreen.height);
        around->Grab(gpWindowManager->screenBitmap, 0, 0);
    }
    gbDrawingPuzzle = 1;
    CompleteDraw(startX, startY, z, false, false);
    gbDrawingPuzzle = 0;
    if (around) {
        const i32 dialogX = TPuzzleWindow::DialogX();
        const i32 dialogY = TPuzzleWindow::DialogY();
        Bitmap16Bit dialog(LAYOUT_WIDTH, TPuzzleWindow::DIALOG_HEIGHT);
        dialog.Grab(gpWindowManager->screenBitmap, dialogX, dialogY);
        around->Draw(0, 0, gScreen.width, gScreen.height,
                     gpWindowManager->screenBitmap, 0, 0, false);
        dialog.Draw(0, 0, LAYOUT_WIDTH, TPuzzleWindow::DIALOG_HEIGHT,
                    gpWindowManager->screenBitmap, dialogX, dialogY, false);
        delete around;
    }
    arrowTileset->DrawTile(
        0, 0, 0, ADV_TILE_SIZE, ADV_TILE_SIZE, gpWindowManager->screenBitmap,
        (ultX - startX) * ADV_TILE_SIZE
            + (ADV_TILE_SIZE - arrowTileset->GetWidth()) / 2,
        (ultY - startY) * ADV_TILE_SIZE
            + (ADV_TILE_SIZE - arrowTileset->GetHeight()) / 2,
        false, false);
}

void advManager::DoAdventureOptions()
{
    TrimLoopingSounds(DEFAULT_SOUND_CACHE_LIMIT);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    bool bSaveMobile = bCurHeroMobile;
    DemobilizeCurrHero();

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
    // Digging needs a selected hero, as with the D key. The original dug
    // with the missing hero.
    case TAdventureOptionsWindow::DIG_ID:
        if (gpGame->GetCurrHero())
            ProcessSearch(SEARCH_AT_HERO, SEARCH_AT_HERO, SEARCH_AT_HERO);
        break;
    }

    if (bSaveMobile)
        MobilizeCurrHero();
}

bool advManager::DoSystemOptions()
{
    i32 returnCommand = NO_GAME_COMMAND;
    TrimLoopingSounds(DEFAULT_SOUND_CACHE_LIMIT);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    i32 oldWalkSpeed = gConfig.walkSpeed[1];
    bool bSaveMobile = bCurHeroMobile;
    DemobilizeCurrHero();

    bool languageChanged = false;
    if (Era::plugins()) {
        gpWindowManager->dialogReturn = Era::systemOptions(Era::FromMap);
    } else {
        TSystemOptionsWindow system_options_window;
        system_options_window.DoModal();
        languageChanged = system_options_window.LanguageChanged();
    }
    // The window restored the screen it covered. Draw it in the new language.
    if (languageChanged)
        RedrawAdvScreen();

    switch (gpWindowManager->dialogReturn) {
    case TMainMenu::RESTART_ID:
        returnCommand = gpWindowManager->dialogReturn;
        // After a newly generated random map HD+ asks whether to play the
        // same map again or a new one, in place of the question.
        if (RandomMapRestartOffered()) {
            if (!AskRandomMapRestart())
                returnCommand = NO_GAME_COMMAND;
            break;
        }
        NormalDialog((*GameText)[GENERAL_TEXT_RESTART_GAME_PROMPT], NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
            returnCommand = NO_GAME_COMMAND;
            break;
        }
        break;
    case TMainMenu::MAIN_MENU_ID:
        returnCommand = gpWindowManager->dialogReturn;
        break;
    case TMainMenu::LOAD_GAME_ID:
        returnCommand = gpWindowManager->dialogReturn;
        break;
    case TMainMenu::QUIT_ID:
        returnCommand = gpWindowManager->dialogReturn;
        break;
    case TMainMenu::SAVE_GAME_ID:
        SaveGame(false);
        break;
    }

    if (bSaveMobile)
        MobilizeCurrHero();

    if (gConfig.walkSpeed[1] != oldWalkSpeed) {
        i32 i;
        for (i = 0; i < kNumTerrainTypes; i++)
            ResourceManager::Dispose(cursorSamples[i]);
        GetCursorSampleSet(gConfig.walkSpeed[1]);
    }

    // The game tries again after reloading the movement sounds.
    // MobilizeCurrHero normally returns at once the second time.
    if (bSaveMobile)
        MobilizeCurrHero();

    if (returnCommand != NO_GAME_COMMAND) {
        gGameCommand = returnCommand;
        return true;
    }
    return false;
}

i32 advManager::MoreTreesNear(type_point point)
{
    const i32 RADIUS = 3;
    i32 numTrees = 0;
    i32 numMountains = 0;
    i32 numDeadTrees = 0;
    RECT rect;

    // Ties favor trees.
    rect.top = max(point.y - RADIUS, 0);
    rect.bottom = min(point.y + RADIUS + 1, MAP_HEIGHT);
    rect.left = max(point.x - RADIUS, 0);
    rect.right = min(point.x + RADIUS + 1, MAP_WIDTH);

    type_point pt;
    pt.z = point.z;
    for (pt.y = rect.top; pt.y < rect.bottom; pt.y++) {
        for (pt.x = rect.left; pt.x < rect.right; pt.x++) {
            switch (GetCell(pt)->type) {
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
            default:
                // Only tree and brush types contribute to the count.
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

u16 advManager::GetRouteArray(i32 x, i32 y, i32 z)
{
    return pRouteArray[x + y * MAP_WIDTH + z * MAP_WIDTH * MAP_HEIGHT];
}

u16* advManager::GetRouteArrayPtr(i32 x, i32 y, i32 z)
{
    return &pRouteArray[x + y * MAP_WIDTH + z * MAP_WIDTH * MAP_HEIGHT];
}

CAdvPopup::CAdvPopup(i32 winX, i32 winY, i32 winWidth, i32 winHeight,
                     u32 winType)
    : CHeroWindowEx(winX, winY, winWidth, winHeight, winType)
{
    exitId = MESSAGE_WIDGET;
    exitCodeX = widget::WIDGET_END_DIALOG;
    exitCommand = DIALOG_RETURN_CANCEL;
    m_wasInPopup = false;

    if (gbRemoteOn) {
        CNetMsgHandler* netMsgHandler = pDPlay->GetNetMsgHandler();
        if (netMsgHandler) {
            if (netMsgHandler->IsInPopup())
                m_wasInPopup = true;
            netMsgHandler->SetInPopup(true);
        }
    }
}

// Restore the previous popup state even if another popup is still open.
CAdvPopup::~CAdvPopup()
{
    if (gbRemoteOn) {
        CNetMsgHandler* netMsgHandler = pDPlay->GetNetMsgHandler();
        if (netMsgHandler)
            netMsgHandler->SetInPopup(m_wasInPopup);
    }
}

i32 CAdvPopup::ExitDialog(message& msg)
{
    gpWindowManager->dialogReturn = exitCommand;
    msg.id = exitId;
    msg.codeX = exitCodeX;
    msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

i32 CAdvPopup::WindowHandler(message& msg)
{
    i32 ret = CHeroWindowEx::WindowHandler(msg);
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

// LINK takes the string helpers used by the runtime from the game objects.
