#include "va.h"

#include <string.h>
#include <zlib.h>

#include "remote.h"

#include "advmgr.h"
#include "armygrp.h"
#include "crt_stdio.h"
#include "csprite.h"
#include "cspriteframe.h"
#include "game.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "netgame.h"
#include "netplayer.h"
#include "prefs.h"
#include "remotedlg.h"
#include "resourcemanager.h"
#include "sample.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "winmgr.h"

// GameMode, pDPlay, g_lobbyLaunched, gbPlayerDrop, g_weMoved and the two
// local statics DPSD::__inside__ and PollRemote::lastActiveUpdate are defined
// with a zero, in this order: retail lays them out behind remote's
// walk-ordered .bss (0x69d804..0x69d81b, docs/vc6/data-layout.md), and
// Dreamcast's remote.cpp keeps GameMode, pDPlay, g_lobbyLaunched,
// gbPlayerDrop and lastActiveUpdate in its .data in the same order.

// The PC layout is crossed from the HD build through whole-function operand
// correspondence; the names and types are the Dreamcast CodeView globals.
// The network game type: InitRemote stores iMPType here and RemoteCleanup
// clears it. (The player-drop recovery byte is gbPlayerDrop below.)
DATA(0x0069d804) unsigned char GameMode = 0;
// DC names the network singleton pDPlay; retail's remote/front-end call
// graph locates the pointer at 0x69d808.
DATA(0x0069d808) CDPlayHeroes* pDPlay = NULL;
// Retail oldmain stores the TestIfLobbyLaunched result directly here;
// main-menu host handling agrees.
DATA(0x0069d80c) bool g_lobbyLaunched = false;
DATA(0x0069d80d) bool gbPlayerDrop = false;
DATA(0x0069d80e) bool g_weMoved = false;
// StartLocalPlayerTurn and the remote turn handoff. Dreamcast's remote.obj
// holds it as a zero in .data behind g_weMoved, as retail's zero run does.
DATA(0x0069d810) int g_playerTurn = 0;

// remote.cpp's CHourGlass wrapper expands these two singleselectionwindow
// helpers at each use. They stay file-local declarations because this is the
// only remote consumer and widening the shared header would perturb its TUs.
void StartMouseThread();
void StopMouseThread();

// Definition order from retail's initializer table (0x5521c0, 0x552260,
// 0x552290, 0x5522b0, all ahead of calc_crc_long): chat manager, log file,
// this player's info, turn duration.
DATA(0x0069d7b0) CChatManager chatMan(20);

DATA(0x0069d648) CLogFile logFile(
    DATA_COMPGEN(0x00682a3c, remoteGameLogName, "game.log"));

VA_COMPGEN(0x00552260, 0x2A, STATIC_CTOR, logFile)

DATA(0x0069d608) CNetPlayerInfo gsThisNetPlayerInfo;
DATA(0x0069d630) CTurnDuration g_turnDuration;

// Dreamcast retains this as an out-of-line
// helper; inlined at both call sites in InitConnection (three beeps, a
// 200-byte local error buffer and a recursion guard).
DC_ADDRESS(0x11b8c4, 0x7a)
DC_LOC(102, 20)
void DPSD(int iDPErr, char* cFile, int iLine)
{
    DATA(0x0069d814)
    static bool __inside__ = false;

    if (__inside__)
        return;

    __inside__ = true;
    char cTemp[200];
    if (!pDPlay)
        strcpy(cTemp,
               DATA_COMPGEN(0x0067f5fc, remoteInitializationFailed,
                            "Initialization failed!"));
    else
        pDPlay->GetErrorDesc(pDPlay->GetLastError(), cTemp);

    MessageBeep(0);
    MessageBeep(0);
    MessageBeep(0);
    sprintf(gText,
            DATA_COMPGEN(0x00682a48, remoteDirectPlayError,
                         "DirectPlay Error:\n\n'%s'\n\n  File:'%s'\n Line# %d"),
            cTemp, cFile, iLine);
    ShutDown(gText);
    __inside__ = false;
}

VA(0x005522d0, 0x1E)
DC_ADDRESS(0x11b940, 0x2a)
MAC_ADDRESS(0x210260, 0x50)  // Mac and retail both call crc32 twice.
OD_ADDRESS(0x635900, 0x33)
DC_LOC(129, 6)
int calc_crc_long(unsigned char* buf, int len)
{
    unsigned long seed = crc32(0, NULL, 0);
    seed = crc32(seed, buf, len);
    return seed;
}

VA_COMPGEN(0x005522f0, 0x21, SCALAR_DELETING_DTOR, CDPlayHeroes)

// E:\gamedcs\remote.cpp:146,1841 - inlined at CreateDPlayObject's sole
// construction site. The two named records and offsets come from the DC
// class field list; the PC tail sits at +0x98/+0xe8/+0xec/+0xf0 after the
// wider VC6 deque. currMessageId is deliberately not initialized.
DC_ADDRESS(0x11b96c, 0xcc)
DC_LOC(146, 7)
CDPlayHeroes::CDPlayHeroes()
{
    sLocalIPAddress[0] = 0;
    confirmId = 0;
    m_pNetMsgHandler = NULL;
}

VA(0x00552320, 0x205)
DC_ADDRESS(0x11ba38, 0x46)
MAC_ADDRESS(0x210770, 0xa4)
OD_ADDRESS(0x635a50, 0x77)
DC_LOC(155, 3)
CDPlayHeroes::~CDPlayHeroes()
{
    DestroyMsgQueue();
}

// E:\gamedcs\remote.cpp:155,160 - DestroyMsgQueue is inlined into the
// destructor: the first deque walk deletes every queued message, then the
// member deque destructor, CDPlayMsg cleanup, and the lobby-base destructor
// run in declaration order. CDPlayLobby declares its real virtual
// destructor.
DC_ADDRESS(0x11ba80, 0x58)
MAC_ADDRESS(0x210814, 0x80)
DC_LOC(160, 15)
void CDPlayHeroes::DestroyMsgQueue()
{
    std::deque<CNetMsg*>::iterator first;
    while (!msgQueue.empty()) {
        first = msgQueue.begin();
        CNetMsg* netMsg = *first;
        DestroyMsg(netMsg);
        msgQueue.pop_front();
    }
}

VA(0x00552530, 0x20E)
DC_ADDRESS(0x11bad8, 0x48)
OD_ADDRESS(0x635b90, 0x5a)
DC_LOC(179, 10)
bool CDPlayHeroes::SysMsgHost(DPMSG_GENERIC* pSysMsg,
                              unsigned long toID)
{
    bool wasHost = IsHost();
    if (!CDPlay::SysMsgHost(pSysMsg, toID))
        return false;
    if (!wasHost)
        HandleHostXFer();
    return true;
}

VA(0x00552740, 0x1DE)
DC_ADDRESS(0x11bb20, 0x20)
OD_ADDRESS(0x635c00, 0x28)
DC_LOC(192, 9)
bool CDPlayHeroes::SysMsgSessionLost(DPMSG_GENERIC* pSysMsg,
                                     unsigned long toID)
{
    QueueMsg(&CSessionLostMsg());
    return true;
}

// DC207 calls HandlePlayerDrop for a player,
// then returns true; other object kinds go through the base dispatcher.
VA(0x00552920, 0x216)  // anchor-string(playerDroppedLog) + dc-order-map
DC_ADDRESS(0x11bb40, 0x20)
OD_ADDRESS(0x635c70, 0x41)
DC_LOC(204, 5)
bool CDPlayHeroes::SysMsgDestroyPlayerOrGroup(
    DPMSG_DESTROYPLAYERORGROUP* pSysMsg, unsigned long toID)
{
    if (pSysMsg->dwPlayerType == DPLAY_PLAYER_TYPE_PLAYER) {
        HandlePlayerDrop(pSysMsg->dpId);
        return true;
    }
    return CDPlay::SysMsgDestroyPlayerOrGroup(pSysMsg, toID);
}

// DC216 hands a created player's DPID, short name and data block to the
// empty HandleNewPlayer hook before forwarding to the base dispatcher.
VA(0x00552b40, 0x14)
DC_ADDRESS(0x11bb60, 0x3a)
OD_ADDRESS(0x635cd0, 0x52)
DC_LOC(214, 5)
bool CDPlayHeroes::SysMsgCreatePlayerOrGroup(
    DPMSG_CREATEPLAYERORGROUP* pSysMsg, unsigned long toID)
{
    if (pSysMsg->dwPlayerType == DPLAY_PLAYER_TYPE_PLAYER)
        HandleNewPlayer(pSysMsg->dpId, pSysMsg->dpnName.lpszShortNameA,
                        pSysMsg->lpData, pSysMsg->dwDataSize);
    return CDPlay::SysMsgCreatePlayerOrGroup(pSysMsg, toID);
}

// Mac polls its native receive buffer here and calls the same low-level
// dispatcher and queue helper; Windows uses DirectPlay receive/error state.
// DC remote.cpp:232 and :243 read the error through CDPlay::GetLastError.
// The no-message and logging paths both return inside the receive loop.
VA(0x00552b60, 0x24B)
DC_ADDRESS(0x11bb9c, 0xec)
MAC_ADDRESS(0x210944, 0xa0)
OD_ADDRESS(0x635d40, 0xfd)
DC_LOC(222, 79)
bool CDPlayHeroes::PollRemote()
{
    unsigned long fromID;
    unsigned long toID;

    while (1) {
        if (!Receive(&fromID, &toID, &dpMsg, DPRECEIVE_ALL)) {
            long err = GetLastError();
            switch (err) {
            case DPERR_NOMESSAGES:
                return true;
            default:
                char sErr[256];
                GetErrorDesc(GetLastError(), sErr);
                logFile.Log(DATA_COMPGEN(0x00682a98, dplayReceiveErrorLog,
                                        "DPlay Receive error [%s]"), sErr);
                return false;
            }
        }
        if (fromID == gsThisNetPlayerInfo.dpid)
            continue;
        if (fromID) {
            CNetMsg* netMsg =
                static_cast<CNetMsg*>(static_cast<void*>(dpMsg.pData));
            if (!HandleLowLevelMsg(netMsg))
                QueueMsg(netMsg);
        }
    }
}

// Dreamcast publishes gcTCPAddress as char[21]; retail's client launch arm
// passes this exact cell both to the log formatter and InitConnection.

DATA(0x00682a38) bool gbFollowPlayerMode = true;

static const long g_playerActiveUpdateInterval = 600000;

// DC remote.cpp:318/331 names text lookups at the ping reply and
// destroyed-session messages.
VA(0x00552db0, 0x28F)
DC_ADDRESS(0x11bc88, 0xd2)
MAC_ADDRESS(0x2109e4, 0x1a0)
OD_ADDRESS(0x635e80, 0x14e)
DC_LOC(304, 43)
bool CDPlayHeroes::HandleLowLevelMsg(CNetMsg* pNetMsg)
{
    switch (pNetMsg->m_subType) {
    case RS_PING:
        {
            CPingMsg* pingMsg = static_cast<CPingMsg*>(pNetMsg);
#if defined(HOMM3_TARGET_MAC)
            // Mac retains a diagnostic call here; the Windows snapshot has
            // neither the call nor its string (docs/vc6/variadic-members.md).
            logFile.Log("Recieved RS_PING from %d", pNetMsg->m_dpidFrom);
#endif
            TransmitRemoteDataDPID(
                &CPingResponseMsg(pingMsg->m_pingTime, RS_PING_RESPONSE),
                pingMsg->m_dpidFrom, false, false);
        }
        break;

    case RS_PING_RESPONSE:
        {
            char sTemp[256];
            CPingMsg* pingMsg = static_cast<CPingMsg*>(pNetMsg);
            sprintf(sTemp,
                    (*GameText)[GENERAL_TEXT_CHAT_PING_RESULT_FORMAT],
                    GameTime::ElapsedSince(pingMsg->m_pingTime));
            ReceiveChat(sTemp, pingMsg->m_from);
        }
        break;

    case RS_DESTROY_PLAYER:
        {
            CDestroyPlayerMsg* destroyMsg =
                static_cast<CDestroyPlayerMsg*>(pNetMsg);
#if defined(HOMM3_TARGET_MAC)
            // Same logging snapshot difference at Mac 0x210adc; both the call
            // and the RS_DESTROY_PLAYER format string are absent on Windows.
            logFile.Log("Recieved RS_DESTROY_PLAYER from %d [kill %d]",
                          pNetMsg->m_dpidFrom, destroyMsg->m_dpid);
#endif
            if (destroyMsg->m_dpid == gsThisNetPlayerInfo.dpid) {
                RemoteCleanup();
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_CONNECTION_LOST],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                ShutDown(NULL);
            }
            else {
                HandlePlayerDrop(destroyMsg->m_dpid);
            }
        }
        break;

    default:
        return false;
    }

    return true;
}

// IsCompressed and UncompressMsg are inlined; the result is assigned before
// setting wasCompressed.
VA(0x00553040, 0x1D1)
DC_ADDRESS(0x11bd5c, 0xf4)
MAC_ADDRESS(0x210b84, 0x14c)  // anchor-caller(the free GetRemoteData wrapper, CheckHandleNet) + dc-order-map
OD_ADDRESS(0x636070, 0x109)
DC_LOC(350, 54)
CNetMsg* CDPlayHeroes::GetRemoteData(bool removeFromQueue,
                                     bool* wasCompressed)
{
    if (wasCompressed)
        *wasCompressed = false;
    if (!gbRemoteOn)
        return NULL;
    if (msgQueue.empty())
        return NULL;

    std::deque<CNetMsg*>::iterator first;
    first = msgQueue.begin();
    CNetMsg* netMsg = *first;
    if (netMsg) {
        if (removeFromQueue)
            msgQueue.pop_front();

        if (netMsg->IsCompressed()) {
            CNetMsg* uncompressedMsg = UncompressMsg(netMsg);
            if (!uncompressedMsg) {
                DestroyMsg(netMsg);
                return NULL;
            }
            if (removeFromQueue)
                DestroyMsg(netMsg);
            netMsg = uncompressedMsg;
            if (wasCompressed)
                *wasCompressed = true;
        }
    }
    return netMsg;
}

VA(0x00553220, 0x89)
DC_ADDRESS(0x11be50, 0x44)
MAC_ADDRESS(0x210cd0, 0x58)
OD_ADDRESS(0x636200, 0x5d)
DC_LOC(407, 13)
bool CDPlayHeroes::TransmitRemoteData(CNetMsg* pMsg, int toWho,
                                      bool compressMsg, bool guaranteed)
{
    unsigned long dpidTo = 0;
    if (toWho != NET_MESSAGE_RECIPIENT_ALL) {
        dpidTo = gpGame->player[toWho].dpid;
        if (!dpidTo)
            return true;
    }

    return TransmitRemoteDataDPID(
        pMsg, dpidTo, compressMsg, guaranteed);
}

// Both failed-compression exits destroy the message.
VA(0x005532b0, 0xB9)
DC_ADDRESS(0x11be94, 0xaa)
MAC_ADDRESS(0x210d28, 0x100)
OD_ADDRESS(0x636280, 0xe9)
DC_LOC(425, 32)
CNetMsg* CDPlayHeroes::CompressMsg(CNetMsg* pNetMsg)
{
    unsigned char* dest;
    unsigned char* src;
    unsigned long compressedSize =
        static_cast<unsigned long>(pNetMsg->m_size * 1.2) + 12;
    dest = new unsigned char[compressedSize];
    src = reinterpret_cast<unsigned char*>(pNetMsg) + sizeof(CNetMsg);
    CNetMsg* compressedMsg = reinterpret_cast<CNetMsg*>(dest);
    *compressedMsg = *pNetMsg;
    dest += sizeof(CNetMsg);

    compressedSize -= sizeof(CNetMsg);
    int err = compress2(dest, &compressedSize, src,
                        pNetMsg->m_size - sizeof(CNetMsg), 6);
    if (err != Z_OK) {
        DestroyMsg(compressedMsg);
        return NULL;
    }

    compressedMsg->m_size = compressedSize + sizeof(CNetMsg);
    compressedMsg->m_UncompressedSize = pNetMsg->m_size;
    if (compressedMsg->m_size >= compressedMsg->m_UncompressedSize) {
        DestroyMsg(compressedMsg);
        return NULL;
    }
    return compressedMsg;
}

// Inlined in GetRemoteData: header copy, zlib call and cleanup.
DC_ADDRESS(0x11bf40, 0xac)
MAC_ADDRESS(0x210e28, 0xbc)
DC_LOC(463, 30)
CNetMsg* CDPlayHeroes::UncompressMsg(CNetMsg* pNetMsg)
{
    CNetMsg* result = NULL;
    unsigned char* dest;
    unsigned char* src;
    unsigned long destSize = pNetMsg->m_UncompressedSize + sizeof(CNetMsg);
    dest = new unsigned char[destSize];
    result = reinterpret_cast<CNetMsg*>(dest);
    *result = *pNetMsg;
    dest += sizeof(CNetMsg);
    destSize -= sizeof(CNetMsg);
    src = reinterpret_cast<unsigned char*>(pNetMsg) + sizeof(CNetMsg);
    int err = uncompress(dest, &destSize, src,
                         pNetMsg->m_size - sizeof(CNetMsg));
    if (err != Z_OK) {
        DestroyMsg(result);
        return NULL;
    }
    result->m_size = destSize + sizeof(CNetMsg);
    return result;
}

// DC 509..514 scope the packet choice inside the compression guard, and
// 569/571 brace the DestroyMsg release; one SendIt join.
VA(0x00553370, 0x5C)
DC_ADDRESS(0x11bfec, 0x60)
MAC_ADDRESS(0x210ee4, 0xb4)
OD_ADDRESS(0x636490, 0x8a)
DC_LOC(496, 79)
bool CDPlayHeroes::TransmitRemoteDataDPID(CNetMsg* pMsg,
                                          unsigned long dpidTo,
                                          bool compressMsg, bool guaranteed)
{
    pMsg->m_from = giThisGamePos;
    pMsg->m_dpidFrom = gsThisNetPlayerInfo.dpid;
    CNetMsg* compressedMsg = NULL;
    if (compressMsg) {
        compressedMsg = this->CompressMsg(pMsg);
        if (compressedMsg)
            pMsg = compressedMsg;
    }

    bool result = false;
    result = SendIt(pMsg, dpidTo, guaranteed);
    if (compressedMsg) {
        DestroyMsg(compressedMsg);
    }
    return result;
}

// DC 579/581 initialize the send result and the
// retry counter, and 584 tests both in the loop header; its two sErr locals
// are block-scoped per error arm. DC then tests the result three times: the
// logging arm, an early success return (615/616) and the retry-limit dialog
// (`retries >= 5 && !sent`). Send returns unsigned char. Mac sends once;
// Windows has the DirectPlay retry and error-dialog flow.
VA(0x005533d0, 0x1AB)
DC_ADDRESS(0x11c04c, 0x18a)
MAC_ADDRESS(0x210f98, 0x74)  // anchor-strings + virtual-slots + dc-order-map
OD_ADDRESS(0x636540, 0x1ef)
DC_LOC(578, 74)
bool CDPlayHeroes::SendIt(CNetMsg* pMsg, unsigned long dpidTo,
                          bool guaranteed)
{
    bool sent = false;

    int retries = 0;
    // Dead in retail (never read; SoD 3.1 /Od 0x636540, unconfirmed in
    // Complete): a third local zeroed here and never read (name not
    // recovered).
    int unused = 0;

    while (!sent && retries <= 5) {
        sent = Send(pMsg, pMsg->m_size, gsThisNetPlayerInfo.dpid,
                    dpidTo, guaranteed);
        if ((!sent
             && GetLastError() == DPERR_INVALIDPLAYER)
            || GetLastError() == DPERR_INVALIDPARAMS) {
            char errorDescription[256];
            GetErrorDesc(GetLastError(), errorDescription);
            logFile.Log(DATA_COMPGEN(0x00682adc, dplaySendErrorLog,
                                    "DPlay Send error [%s]"),
                        errorDescription);
            logFile.Log(DATA_COMPGEN(0x00682abc, invalidSendPlayerLog,
                                    "Sending to invalid player? [%d]"),
                        dpidTo);
            if (GetLastError() == DPERR_INVALIDPLAYER) {
                DestroyPlayer(dpidTo);
                HandlePlayerDrop(dpidTo);
            }
            return true;
        }

        if (!sent) {
            char errorDescription[256];
            GetErrorDesc(GetLastError(), errorDescription);
            logFile.Log(DATA_COMPGEN(0x00682adc, dplaySendErrorLog,
                                    "DPlay Send error [%s]"),
                        errorDescription);
            GameTime::Delay(200);
        }

        if (sent)
            return true;

        if (retries >= 5 && !sent) {
            NormalDialogTimeOut(
                (*GameText)[GENERAL_TEXT_DIRECTPLAY_SEND_RETRY_PROMPT],
                NORMAL_DIALOG_YESNO, 15000, -1, -1, -1, 0, -1, 0, -1, -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                retries = -1;
            } else {
                ShutDown(NULL);
                return false;
            }
        }
        retries++;
    }
    return false;
}

DC_ADDRESS(0x11c1d8, 0x1e)
DC_LOC(685, 3)
void CDPlayHeroes::HandleHostXFer()
{
    QueueMsg(&CSetAsHostMsg());
}

// Both builds construct a player-drop message and queue it; Mac uses the
// native network identity passed from its transport layer.
VA(0x00553580, 0x1F0)
DC_ADDRESS(0x11c1f8, 0x30)
MAC_ADDRESS(0x21100c, 0x7c)
OD_ADDRESS(0x636810, 0x40)
DC_LOC(690, 5)
void CDPlayHeroes::HandlePlayerDrop(unsigned long dpid)
{
    logFile.Log(DATA_COMPGEN(0x00682a78, playerDroppedLog,
                            "********Player dropped---->[%d]"),
                dpid);
    QueueMsg(&CPlayerDropMsg(dpid));
}

DC_ADDRESS(0x11c228, 0x4)
DC_LOC(697, 3)  // DC stub
void CDPlayHeroes::HandleNewPlayer(unsigned long, char*, void*, unsigned long)
{
}

// Inlined into both member drop paths. DC 707
// stores the copied buffer into its CNetMsg* local before 709 queues it.
DC_ADDRESS(0x11c22c, 0x3a)
MAC_ADDRESS(0x211088, 0x64)
DC_LOC(702, 9)
void CDPlayHeroes::QueueMsg(CNetMsg* pNetMsg)
{
    void* storage = new char[pNetMsg->m_size];
    memcpy(storage, pNetMsg, pNetMsg->m_size);
    CNetMsg* pNewMsg = static_cast<CNetMsg*>(storage);
    msgQueue.push_back(pNewMsg);
}

// DC788 records both guard tests together, followed by Copy at 789.
VA(0x00553770, 0x30)
DC_ADDRESS(0x11c268, 0x28)
MAC_ADDRESS(0x2110ec, 0x60)
OD_ADDRESS(0x636940, 0x51)
DC_LOC(783, 8)
void CDPlayHeroes::SetNetMsgHandler(CNetMsgHandler* pNetMsgHandler)
{
    CNetMsgHandler* old = m_pNetMsgHandler;
    m_pNetMsgHandler = pNetMsgHandler;
    if (old && m_pNetMsgHandler)
        m_pNetMsgHandler->Copy(old);
}

VA(0x005537a0, 0x7)
DC_ADDRESS(0x11c290, 0x6)
MAC_ADDRESS(0x21114c, 0x8)
OD_ADDRESS(0x636a00, 0x1c)
DC_LOC(793, 2)
CNetMsgHandler* CDPlayHeroes::GetNetMsgHandler()
{
    return m_pNetMsgHandler;
}

// chatMan is constructed with 20 lines; Complete adds the Miles handle at
// +0x28 between isSysMsg and the five sample stores.
DC_ADDRESS(0x11c298, 0x7c)
MAC_ADDRESS(0x2113a0, 0x7c)
DC_LOC(804, 23)
CChatManager::CChatManager(int maxChatLines)
{
    currMsg = 0;
    pauseTime = 0;
    changed = true;
    lastWidget = NULL;
    maxLines = maxChatLines;
    widgetText = NULL;
    msgArray = NULL;
    position = -1;
    chatKilled = false;
    isSysMsg = false;
    m_chatMemSample = NULL;
    g_chatSample = NULL;
    g_playerDropSample = NULL;
    g_sysMsgSample = NULL;
    g_turnDurSample = NULL;
    g_playerEnterSample = NULL;
    SetMaxLines(maxChatLines);
}

// Retail's registered cleanup 0x552240 deletes these two arrays in order.
DC_ADDRESS(0x11c314, 0x1c)
DC_LOC(829, 4)
CChatManager::~CChatManager()
{
    delete[] widgetText;
    delete[] msgArray;
}

VA(0x005537b0, 0x46)
DC_ADDRESS(0x11c330, 0x42)
MAC_ADDRESS(0x211484, 0x64)
OD_ADDRESS(0x636b70, 0x72)
DC_LOC(835, 7)
void CChatManager::Init()
{
    g_chatSample = ResourceManager::GetSample(
        DATA_COMPGEN(0x00682b30, chatSampleName, "chat.wav"));
    g_playerDropSample = ResourceManager::GetSample(
        DATA_COMPGEN(0x00682b20, playerDropSampleName, "playexit.wav"));
    g_sysMsgSample = ResourceManager::GetSample(
        DATA_COMPGEN(0x00682b14, systemMessageSampleName, "sysmsg.wav"));
    g_turnDurSample = ResourceManager::GetSample(
        DATA_COMPGEN(0x00682b04, turnDurationSampleName, "timeover.wav"));
    g_playerEnterSample = ResourceManager::GetSample(
        DATA_COMPGEN(0x00682af4, playerEnterSampleName, "playcome.wav"));
}

VA(0x00553800, 0x31)
DC_ADDRESS(0x11c374, 0x34)
MAC_ADDRESS(0x2114e8, 0x9c)
OD_ADDRESS(0x636c00, 0x67)
DC_LOC(844, 10)
void CChatManager::ShutDown()
{
    if (g_chatSample) {
        ResourceManager::Dispose(g_chatSample);
        ResourceManager::Dispose(g_playerDropSample);
        ResourceManager::Dispose(g_sysMsgSample);
        ResourceManager::Dispose(g_turnDurSample);
        ResourceManager::Dispose(g_playerEnterSample);
    }
}

VA(0x00553840, 0x11B)
DC_ADDRESS(0x11c3a8, 0x104)
MAC_ADDRESS(0x211584, 0x148)
OD_ADDRESS(0x636c80, 0x161)
DC_LOC(857, 45)
void CChatManager::AddChat(const char* cChatMsg, ...)
{
    char chatText[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(chatText, cChatMsg, args);
    va_end(args);

    bool atNewestMessage = false;
    if (position == msgCount - 1)
        atNewestMessage = true;

    if (msgCount >= 20) {
        msgArray[currMsg].killTime = 0;
        currMsg = (currMsg + 1) % maxLines;
        --msgCount;
    }

    int msgNbr = GetNextFreeMsgNbr();
    strncpy(msgArray[msgNbr].sText, chatText, 127);
    msgArray[msgNbr].killTime = 0;
    msgArray[msgNbr].isSystem = isSysMsg;
    ++msgCount;
    if (atNewestMessage)
        position = msgCount - 1;
    changed = true;

    if (!isSysMsg) {
        PlayChatSound(NULL);
    }
}

// Variadic member ownership follows DC. The display guard is IsClose(59000)
// with the adventure-suspended and popup checks; the sound tail prefers
// timeover.wav and falls back to chat.wav.
VA(0x00553960, 0x136)
DC_ADDRESS(0x11c4ac, 0xaa)
MAC_ADDRESS(0x2116cc, 0x120)  // anchor-callees + arity/order-map
OD_ADDRESS(0x636e40, 0x129)
DC_LOC(904, 41)
void __cdecl CChatManager::TurnDurationMsg(const char* cChatMsg, ...)
{
    char chatText[1024];
    char finalText[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(chatText, cChatMsg, args);
    va_end(args);

    bool canDisplay = true;
    if (gpAdvManager
        && gpAdvManager->status == baseManager::STATUS_SUSPENDED)
        canDisplay = false;

    if (pDPlay) {
        CNetMsgHandler* handler = pDPlay->GetNetMsgHandler();
        if (handler && handler->IsInPopup())
            canDisplay = false;
    }

    // DC line 918 calls CTurnDuration::IsClose.
    if (!g_turnDuration.IsClose(59000))
        canDisplay = true;
    if (canDisplay) {
        sprintf(
            finalText,
            DATA_COMPGEN(0x00660358, systemChatLineFormat, "%s%s"),
            (*GameText)[GENERAL_TEXT_SYSTEM_CHAT_PREFIX],
            chatText);
        isSysMsg = true;
        AddChat(finalText);
        isSysMsg = false;
    }

    PlayChatSound(g_turnDurSample);
}

VA(0x00553aa0, 0xC0)
DC_ADDRESS(0x11c558, 0x64)
MAC_ADDRESS(0x2117ec, 0xa4)
OD_ADDRESS(0x636fc0, 0x99)
DC_LOC(947, 19)
void __cdecl CChatManager::SystemMsg(const char* cChatMsg, ...)
{
    char chatText[1024];
    char finalText[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(chatText, cChatMsg, args);
    va_end(args);
    sprintf(
        finalText,
        DATA_COMPGEN(0x00660358, systemChatLineFormat, "%s%s"),
        (*GameText)[GENERAL_TEXT_SYSTEM_CHAT_PREFIX],
        chatText);

    isSysMsg = true;
    AddChat(finalText);
    isSysMsg = false;
    PlayChatSound(g_sysMsgSample);
}

VA(0x00553b60, 0xCA)
DC_ADDRESS(0x11c5bc, 0x9c)
MAC_ADDRESS(0x211890, 0xa4)
OD_ADDRESS(0x637080, 0x99)
DC_LOC(968, 20)
void CChatManager::PlayerDropMsg(const char* cChatMsg, ...)
{
    char chatText[1024];
    char finalText[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(chatText, cChatMsg, args);
    va_end(args);
    sprintf(
        finalText,
        DATA_COMPGEN(0x00660358, systemChatLineFormat, "%s%s"),
        (*GameText)[GENERAL_TEXT_SYSTEM_CHAT_PREFIX],
        chatText);

    isSysMsg = true;
    AddChat(finalText);
    PlayChatSound(g_playerDropSample);
    isSysMsg = false;
}

VA(0x00553c30, 0xCA)
DC_ADDRESS(0x11c658, 0x64)
MAC_ADDRESS(0x211934, 0xa4)
OD_ADDRESS(0x637140, 0x99)
DC_LOC(990, 20)
void __cdecl CChatManager::PlayerEnterMsg(const char* cChatMsg, ...)
{
    char chatText[1024];
    char finalText[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(chatText, cChatMsg, args);
    va_end(args);
    sprintf(
        finalText,
        DATA_COMPGEN(0x00660358, systemChatLineFormat, "%s%s"),
        (*GameText)[GENERAL_TEXT_SYSTEM_CHAT_PREFIX],
        chatText);

    isSysMsg = true;
    AddChat(finalText);
    PlayChatSound(g_playerEnterSample);
    isSysMsg = false;
}

// Mac retains one method called by all five chat formatters; Windows
// inlines its sound-state and fallback sequence at those call sites. The HD
// Android port names it CChatManager::PlayChatSound(sample*), with the same
// five callers and the MemorySample/DigitalReport calls.
MAC_ADDRESS(0x2119d8, 0xa0)
void CChatManager::PlayChatSound(sample* preferred)
{
    if (m_chatMemSample
        && gpSoundManager->DigitalReport(
            m_chatMemSample, soundManager::SAMPLE_INFO_PLAYING))
        return;
    if (!preferred)
        preferred = g_chatSample;
    if (!preferred)
        return;
    int soundWasEnabled = gpSoundManager->m_playSounds;
    gpSoundManager->m_playSounds = 1;
    m_chatMemSample = gpSoundManager->MemorySample(preferred);
    gpSoundManager->m_playSounds = soundWasEnabled;
}

VA(0x00553d00, 0xA1)
DC_ADDRESS(0x11c6bc, 0x5e)
MAC_ADDRESS(0x211a78, 0xbc)
OD_ADDRESS(0x6372c0, 0x86)
DC_LOC(1033, 25)
void CChatManager::UpdateWidget(textWidget* widget, bool killOld, int numLines)
{
    if (pauseTime == 0) {
        UpdateNewChat();
        if (killOld)
            KillOldChat();
    }
    if (!changed && widget == lastWidget)
        return;
    lastWidget = widget;
    UpdateWidgetText(numLines, widget);
    widget->SetText(widgetText);
    changed = false;
}

// E:\gamedcs\remote.cpp:1060/1065. DC records these named source helpers;
// AddChat uses the first, and the second is inlined at both KillOldChat
// call sites.
DC_ADDRESS(0x11c71c, 0x1a)
MAC_ADDRESS(0x211b34, 0x20)
DC_LOC(1060, 2)
int CChatManager::GetNextFreeMsgNbr()
{
    return (currMsg + msgCount) % maxLines;
}

// Inlined at both KillOldChat call sites.
DC_ADDRESS(0x11c738, 0x1a)
MAC_ADDRESS(0x211b54, 0x18)
DC_LOC(1065, 2)
int CChatManager::GetNextMsgNbr(int msgNbr)
{
    return (msgNbr + 1) % maxLines;
}

VA(0x00553db0, 0x33)
DC_ADDRESS(0x11c754, 0x5c)
MAC_ADDRESS(0x211b6c, 0x6c)
OD_ADDRESS(0x6373e0, 0x56)
DC_LOC(1070, 7)
bool CChatManager::HasOldChat()
{
    if (msgCount == 0)
        return false;
    // Dead in retail (never read; SoD 3.1 /Od 0x6373e0, unconfirmed in
    // Complete): the current message's index copied into a local nothing reads
    // (name ours).
    int msgNbr = currMsg;
    return GameTime::ElapsedSince(msgArray[currMsg].killTime) > 20000;
}

VA(0x00553df0, 0xE4)
DC_ADDRESS(0x11c7b0, 0xcc)
MAC_ADDRESS(0x211bd8, 0x11c)
OD_ADDRESS(0x637450, 0x16d)
DC_LOC(1080, 33)
void CChatManager::KillOldChat()
{
    chatKilled = false;
    if (msgCount == 0)
        return;
    // Dead in retail (never read; SoD 3.1 /Od 0x637450, unconfirmed in
    // Complete): the current time kept in a local nothing reads.
    unsigned long currTime = GameTime::Get();
    unsigned long elapsed =
        GameTime::ElapsedSince(msgArray[currMsg].killTime);
    if (elapsed > 20000) {
        msgArray[currMsg].killTime = 0;
        currMsg = GetNextMsgNbr(currMsg);
        --msgCount;
        changed = true;
        chatKilled = true;

        int msgNbr = currMsg;
        int i = 0;
        while (i < msgCount - 1
               && GameTime::ElapsedSince(msgArray[msgNbr].killTime) > 20000) {
            if (!msgArray[msgNbr].isSystem)
                msgArray[msgNbr].killTime += 10000;
            msgNbr = GetNextMsgNbr(msgNbr);
            i++;
        }
    }
    position = msgCount - 1;
}

DC_ADDRESS(0x11c87c, 0x52)
MAC_ADDRESS(0x211cf4, 0x90)
DC_LOC(1115, 10)
void CChatManager::UpdateNewChat()
{
    int msgNbr = currMsg;
    for (int i = 0; i < msgCount; ++i) {
        if (msgArray[msgNbr].killTime == 0)
            msgArray[msgNbr].killTime = GameTime::Get();
        msgNbr = GetNextMsgNbr(msgNbr);
    }
}

VA(0x00553ee0, 0x163)
DC_ADDRESS(0x11c8d0, 0x12a)
MAC_ADDRESS(0x211d84, 0x16c)
OD_ADDRESS(0x6376c0, 0x1c5)
DC_LOC(1128, 65)
void CChatManager::UpdateWidgetText(int numLines, textWidget* widget)
{
    widgetText[0] = 0;
    if (msgCount == 0)
        return;
    if (position == -1)
        position = msgCount - 1;

    // Dead in retail (never read; SoD 3.1 /Od 0x6376c0, unconfirmed in
    // Complete): firstMsg zeroed ahead of its first value, and a counter
    // zeroed beside totalLines that nothing touches again (name not
    // recovered).
    int lastMsg = msgCount - (msgCount - position);
    int firstMsg = 0;
    firstMsg = lastMsg - numLines + 1;
    if (firstMsg < 0)
        firstMsg = 0;

    int msgNbr = (currMsg + firstMsg) % maxLines;
    int unused = 0;
    int numLineArray[20];
    int lineNbr = 0;
    int totalLines = 0;
    for (int i = firstMsg; i <= lastMsg; i++) {
        numLineArray[lineNbr] =
            widget->Font->LineLength(msgArray[msgNbr].sText, widget->width);
        msgNbr = GetNextMsgNbr(msgNbr);
        totalLines += numLineArray[lineNbr];
        lineNbr++;
    }

    int droppedLine = 0;
    while (totalLines > numLines) {
        totalLines -= numLineArray[droppedLine];
        firstMsg++;
        droppedLine++;
    }

    msgNbr = (currMsg + firstMsg) % maxLines;
    int msg = firstMsg;
    while (msg <= lastMsg) {
        strcat(widgetText, msgArray[msgNbr].sText);
        if (msg < lastMsg)
            strcat(widgetText, DATA_COMPGEN(0x006603bc, chatLineBreak, "\n"));
        msg++;
        msgNbr = GetNextMsgNbr(msgNbr);
        if (msgNbr == currMsg)
            break;
    }
}

VA(0x00554050, 0xD)
DC_ADDRESS(0x11c9fc, 0x18)
MAC_ADDRESS(0x211ef0, 0x30)
OD_ADDRESS(0x637900, 0x1e)
DC_LOC(1195, 3)
void CChatManager::PauseTimeOuts()
{
    pauseTime = GameTime::Get();
}

VA(0x00554060, 0x4B)
DC_ADDRESS(0x11ca14, 0x4c)
MAC_ADDRESS(0x211f20, 0x78)
OD_ADDRESS(0x637930, 0x8a)
DC_LOC(1200, 11)
void CChatManager::ResumeTimeOuts()
{
    for (int i = 0; i < 20; i++) {
        if (msgArray[i].killTime > 0)
            msgArray[i].killTime += GameTime::ElapsedSince(pauseTime);
    }
    pauseTime = 0;
}

// Dead in retail (never called; SoD 3.1 /Od 0x6379e0, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
DC_ADDRESS(0x11ca60, 0x10)
OD_ADDRESS(0x6379e0, 0x22)
DC_LOC(1213, 3)
bool CChatManager::HasChat()
{
    if (msgCount > 0)
        return true;
    return false;
}

VA(0x005540b0, 0x20)
DC_ADDRESS(0x11ca70, 0x4c)
MAC_ADDRESS(0x211f98, 0xc0)
OD_ADDRESS(0x637a10, 0x57)
DC_LOC(1221, 7)
void CChatManager::ClearChat()
{
    msgCount = 0;
    changed = true;
    for (int i = 0; i < 20; i++)
        msgArray[i].killTime = 0;
}

// Retail bug: the new size is never stored; both arrays are sized from the
// current maxLines (the constructor sets it first, so chatMan's 20 holds).
VA(0x005540d0, 0x9C)
DC_ADDRESS(0x11cabc, 0x68)
MAC_ADDRESS(0x212058, 0xc0)
OD_ADDRESS(0x637a80, 0xfa)
DC_LOC(1231, 12)
void CChatManager::SetMaxLines(int maxChatLines)
{
    if (widgetText)
        delete[] widgetText;
    if (msgArray)
        delete[] msgArray;
    widgetText = new char[maxLines * 127];
    msgArray = new CChatStr[maxLines];
    ClearChat();
}

VA(0x00554170, 0x23)
DC_ADDRESS(0x11cb24, 0x22)
MAC_ADDRESS(0x21212c, 0x30)
OD_ADDRESS(0x637c00, 0x4e)
DC_LOC(1245, 9)
void CChatManager::SetPosition(int newPos)
{
    if (newPos < 0)
        newPos = msgCount - 1;
    if (newPos >= msgCount)
        newPos = msgCount - 1;
    position = newPos;
    changed = true;
}

VA(0x005541a0, 0x5A)
DC_ADDRESS(0x11cb48, 0xac)
MAC_ADDRESS(0x21215c, 0x84)
OD_ADDRESS(0x637c70, 0x69)
DC_LOC(1293, 2)
CChatEdit::CChatEdit(int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight, int textStringSize, char* textString,
    char* textFontName, int colorIndex, font::EJustify justification,
    char* backgroundIconName, int backgroundFrame, int textWidgetId, int textWidgetStyle,
    int iReadType, int textInsetX, int textInsetY)
    : textEntryWidget(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight, textStringSize, textString, textFontName,
          static_cast<font::TColor>(colorIndex),
          justification, backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle,
          iReadType, textInsetX, textInsetY)
{
}

VA(0x00554200, 0x36)
DC_ADDRESS(0x11cbf4, 0x38)
MAC_ADDRESS(0x2121e0, 0x68)
OD_ADDRESS(0x637d50, 0x5f)
DC_LOC(1297, 4)
void CChatEdit::UpdateScreen()
{
    Draw();
    gpWindowManager->UpdateScreen(
        parentWindow->x + x, parentWindow->y + y, width, height);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x002080, 0x60, IMPLICIT_DTOR, CChatEdit)

VA(0x00554240, 0xEA)
DC_ADDRESS(0x11cc2c, 0xe6)
MAC_ADDRESS(0x212248, 0x59c)
OD_ADDRESS(0x637dd0, 0x117)
DC_LOC(1303, 25)
int CChatEdit::OnKeyPress(message& msg)
{
    char key = GetCharPressed(msg);
    switch (key) {
        case KEYCODE_ENTER:
            return OnEnter(msg);
        case KEYCODE_ESCAPE:
            return OnEscape(msg);
#if defined(HOMM3_TARGET_MAC)
        case KEYCODE_F1:
            return OnFunctionKey(msg, 0);
        case KEYCODE_F2:
            return OnFunctionKey(msg, 1);
        case KEYCODE_F3:
            return OnFunctionKey(msg, 2);
        case KEYCODE_F4:
            return OnFunctionKey(msg, 3);
        case KEYCODE_F5:
            return OnFunctionKey(msg, 4);
        case KEYCODE_F6:
            return OnFunctionKey(msg, 5);
        case KEYCODE_F7:
            return OnFunctionKey(msg, 6);
        case KEYCODE_F8:
            return OnFunctionKey(msg, 7);
#else
        // Windows and Dreamcast's contiguous F-key scan codes permit one
        // recipient computation; Classic Mac's native codes above are sparse.
        case KEYCODE_F1:
        case KEYCODE_F2:
        case KEYCODE_F3:
        case KEYCODE_F4:
        case KEYCODE_F5:
        case KEYCODE_F6:
        case KEYCODE_F7:
        case KEYCODE_F8:
            return OnFunctionKey(msg, key - KEYCODE_F1);
#endif
    }

    int result = textEntryWidget::OnKeyPress(msg);
    UpdateScreen();
    return result;
}

VA(0x00554330, 0x44)
DC_ADDRESS(0x11cd14, 0x50)
MAC_ADDRESS(0x2127e4, 0x7c)
OD_ADDRESS(0x637f30, 0x5b)
DC_LOC(1331, 11)
int CChatEdit::OnFunctionKey(message msg, int toWho)
{
    if (Text.size() > 0)
        SendChat(GetText(), toWho);
    SetupDisplayString(
        DATA_COMPGEN(0x00691210, chatEditEmptyText, ""), 0);
    UpdateScreen();
    return 1;
}

VA(0x00554380, 0x3E)
DC_ADDRESS(0x11cd64, 0x4a)
MAC_ADDRESS(0x212860, 0x7c)
OD_ADDRESS(0x637fb0, 0x59)
DC_LOC(1345, 11)
int CChatEdit::OnEnter(message msg)
{
    if (Text.size() > 0)
        SendChat(GetText(), NET_MESSAGE_RECIPIENT_ALL);
    SetupDisplayString(
        DATA_COMPGEN(0x00691210, chatEditEmptyText, ""), 0);
    UpdateScreen();
    return 1;
}

VA(0x005543c0, 0x1F)
DC_ADDRESS(0x11cdb0, 0x2a)
MAC_ADDRESS(0x2128dc, 0x4c)
OD_ADDRESS(0x638020, 0x34)
DC_LOC(1359, 5)
int CChatEdit::OnEscape(message msg)
{
    SetupDisplayString(
        DATA_COMPGEN(0x00691210, chatEditEmptyText, ""), 0);
    UpdateScreen();
    return 1;
}

VA(0x005543e0, 0x9)
DC_ADDRESS(0x11cddc, 0x1a)
MAC_ADDRESS(0x212928, 0x1c)
OD_ADDRESS(0x638070, 0x28)
DC_LOC(1367, 3)
bool CChatEdit::IsOpen()
{
    if (Text.size() > 0)
        return true;
    return false;
}

VA(0x005543f0, 0x5)
DC_ADDRESS(0x11cdf8, 0x4)
MAC_ADDRESS(0x212944, 0x8)
DC_LOC(1375, 2)  // DC stub
bool CChatEdit::IgnoreKey(message& msg)
{
    return false;
}

VA(0x00554400, 0xF)
DC_ADDRESS(0x11cdfc, 0x18)
MAC_ADDRESS(0x21294c, 0x30)
OD_ADDRESS(0x6380d0, 0x21)
DC_LOC(1384, 2)
CNetMsg* GetRemoteData(bool bRemoveFromBuffer,
                       bool* wasCompressed)
{
    return pDPlay->GetRemoteData(bRemoveFromBuffer, NULL);
}

VA(0x00554410, 0x93)
DC_ADDRESS(0x11ce14, 0x54)
MAC_ADDRESS(0x21297c, 0xd4)
OD_ADDRESS(0x638100, 0x70)
DC_LOC(1390, 18)
bool InitRemote(eNetGameType iMPType, const char* sUserName)
{
    GameMode = static_cast<unsigned char>(iMPType);
    gbFollowPlayerMode = false;
    g_weMoved = false;

    gsThisNetPlayerInfo = CNetPlayerInfo();

    strcpy(gConfig.cNetName, sUserName);
    strcpy(gsThisNetPlayerInfo.sName,
           gConfig.cNetName);
    WritePrefs();
    gbRemoteOn = 1;
    return true;
}

VA(0x005544b0, 0xAA)
DC_ADDRESS(0x11ce68, 0xcc)
MAC_ADDRESS(0x212a50, 0x138)
OD_ADDRESS(0x638190, 0xc8)
DC_LOC(1411, 25)
void RemoteCleanup()
{
    GameMode = 0;
    iMPNetProtocol = MP_SINGLE;
    chatMan.ClearChat();

    if (!gbRemoteOn)
        return;

    if (pDPlay) {
        if (gsThisNetPlayerInfo.dpid)
            pDPlay->DestroyPlayer(gsThisNetPlayerInfo.dpid);
        pDPlay->CloseSession();
        delete pDPlay;
        pDPlay = NULL;
    }

    gbRemoteOn = 0;
    gsThisNetPlayerInfo = CNetPlayerInfo();
}

VA(0x00554560, 0x82)
DC_ADDRESS(0x11cf34, 0x30)
MAC_ADDRESS(0x212b88, 0x68)
OD_ADDRESS(0x638290, 0x46)
DC_LOC(1438, 3)
int TransmitRemoteDataDPID(CNetMsg* pMsg, unsigned long dpidTo,
                           bool compressMsg, bool guaranteed)
{
    if (!gbRemoteOn || !pDPlay)
        return 0;
    return pDPlay->TransmitRemoteDataDPID(
        pMsg, dpidTo, compressMsg, guaranteed);
}

VA(0x005545f0, 0xBA)
DC_ADDRESS(0x11cf64, 0x30)
MAC_ADDRESS(0x212bf0, 0x68)
OD_ADDRESS(0x6382f0, 0x46)
DC_LOC(1446, 3)
int TransmitRemoteData(CNetMsg* pMsg, int toWho,
                       bool compressMsg, bool guaranteed)
{
    if (!gbRemoteOn || !pDPlay)
        return 0;
    return pDPlay->TransmitRemoteData(
        pMsg, toWho, compressMsg, guaranteed);
}

VA(0x005546b0, 0x103)
DC_ADDRESS(0x11cf94, 0x8a)
MAC_ADDRESS(0x212c58, 0x118)
OD_ADDRESS(0x638350, 0xb3)
DC_LOC(1454, 25)
void PollRemote()
{
    // Dreamcast's local static.
    DATA(0x0069d818) static unsigned long lastActiveUpdate = 0;
    if (gbGameOver)
        return;

    if (gbRemoteOn && pDPlay) {
        if (gpCurPlayer && gpCurPlayer->IsLocalHuman()) {
            if (lastActiveUpdate == 0) {
                lastActiveUpdate = GameTime::Get();
            } else if (GameTime::ElapsedSince(lastActiveUpdate)
                       > g_playerActiveUpdateInterval) {
                lastActiveUpdate = GameTime::Get();
                TransmitRemoteData(&CPlayerActiveMsg(),
                                   NET_MESSAGE_RECIPIENT_ALL, false, false);
            }
        } else {
            lastActiveUpdate = 0;
        }

        pDPlay->PollRemote();
    }
}

VA(0x005547c0, 0x25A)
DC_ADDRESS(0x11d020, 0x1a6)
MAC_ADDRESS(0x212d70, 0x220)
OD_ADDRESS(0x638460, 0x1ce)
DC_LOC(1490, 37)
void SendChat(const char* cChat, int toWho)
{
    if (stricmp(cChat,
                 (*GameText)[GENERAL_TEXT_CHAT_PING_COMMAND]) == 0) {
        if (toWho == NET_MESSAGE_RECIPIENT_ALL) {
            chatMan.SystemMsg((*GameText)[GENERAL_TEXT_CHAT_PING_ALL]);
        } else {
            chatMan.SystemMsg((*GameText)[GENERAL_TEXT_CHAT_PING_PLAYER_FORMAT],
                gpGame->GetPlayerName(toWho));
        }

        TransmitRemoteData(&CPingMsg(GameTime::Get(), RS_PING), toWho, false,
                           false);
        return;
    }

    char transformedChat[256];

    if (toWho != NET_MESSAGE_RECIPIENT_ALL) {
        playerData* recipient = &gpGame->player[toWho];
        char* recipientName = recipient->cName;
        if (!recipient->IsHuman())
            recipientName = DATA_COMPGEN(
                0x00682b54, chatUnknownRecipient, "???");

        chatMan.AddChat(
            DATA_COMPGEN(0x00682b44, chatWhisperLineFormat,
                         "%s: (%s:%s) %s"),
            gpGame->GetPlayerName(gpGame->GetLocalPlayerGamePos()),
            (*GameText)[GENERAL_TEXT_CHAT_WHISPER_TO_LINE_TAG],
            recipientName,
            cChat);
        sprintf(
            transformedChat,
            DATA_COMPGEN(0x00682b3c, chatWhisperWireFormat, "(%s) %s"),
            (*GameText)[GENERAL_TEXT_CHAT_WHISPER_WIRE_TAG],
            cChat);
        cChat = transformedChat;
    } else {
        chatMan.AddChat(
            DATA_COMPGEN(0x00682ab4, chatPlayerLineFormat, "%s: %s"),
            gpGame->GetPlayerName(gpGame->GetLocalPlayerGamePos()),
            cChat);
    }

    CChatMsg msg(cChat);
    TransmitRemoteData(&msg, toWho, false, false);
}

VA(0x00554a20, 0x21)
DC_ADDRESS(0x11d1c8, 0x22)
MAC_ADDRESS(0x212f90, 0x48)
OD_ADDRESS(0x638780, 0x36)
DC_LOC(1529, 3)
void ReceiveChat(char* cChat, int fromWho)
{
    chatMan.AddChat(DATA_COMPGEN(0x00682ab4, chatPlayerLineFormat, "%s: %s"),
        gpGame->GetPlayerName(fromWho), cChat);
}

VA(0x00554a50, 0x22)
DC_ADDRESS(0x11d1ec, 0x64)
MAC_ADDRESS(0x212fd8, 0x50)
OD_ADDRESS(0x6387d0, 0x4e)
DC_LOC(1539, 6)
CAnimatedDlg::CAnimatedDlg()
    : CTextDialog(0x12)
{
    m_pSprite = NULL;
    m_spriteFrame = 0;
    m_lastTick = 0;
    m_palUpdated = false;
}

VA_COMPGEN(0x00554a80, 0x21, SCALAR_DELETING_DTOR, CAnimatedDlg)
MAC_COMPGEN_ADDRESS(0x213028, 0x8c, SCALAR_DELETING_DTOR, CAnimatedDlg)

// WaitForReadyToPlayMsg calls this destructor out of line.
VA(0x00554ab0, 0x55)
DC_ADDRESS(0x11d250, 0x40)
OD_ADDRESS(0x638890, 0x69)
DC_LOC(1547, 4)
CAnimatedDlg::~CAnimatedDlg()
{
    if (m_pSprite)
        ResourceManager::Dispose(m_pSprite);
}

VA(0x00554b10, 0x20)
DC_ADDRESS(0x11d290, 0x20)
MAC_ADDRESS(0x2130b4, 0x28)
OD_ADDRESS(0x638920, 0x3d)
DC_LOC(1553, 7)
bool CAnimatedDlg::Setup(
    const char* cText, font* pFont, const char* sSprite, int seq)
{
    m_sSprite = sSprite;
    m_seq = seq;
    bool result = CTextDialog::Setup(cText, pFont);
    return result;
}

VA(0x00554b30, 0xF5)
DC_ADDRESS(0x11d2b0, 0xe2)
MAC_ADDRESS(0x2130dc, 0x10c)
OD_ADDRESS(0x638970, 0x15a)
DC_LOC(1563, 41)
void CAnimatedDlg::CalcSpriteDimensions(
    CSprite* pSprite, int& maxWidth, int& maxHeight, int& minY)
{
    int minX = 999;
    int spanWidth = 0;
    int spanHeight = 0;
    minY = 999;

    int numFrames = pSprite->GetNumFrames(m_seq);
    int s0x = pSprite->GetCroppedX(m_seq, 0);
    int s0y = pSprite->GetCroppedY(m_seq, 0);

    int sx;
    int sy;
    int sw;
    int sh;
    int dx;
    int dy;
    for (int i = 0; i < numFrames; ++i) {
        sx = pSprite->GetCroppedX(m_seq, i);
        sy = pSprite->GetCroppedY(m_seq, i);
        sw = pSprite->GetCroppedWidth(m_seq, i);
        sh = pSprite->GetCroppedHeight(m_seq, i);
        dx = sx - s0x;
        dy = sy - s0y;
        if (dx < minX)
            minX = dx;
        if (dy < minY)
            minY = dy;
        if (dx + sw > spanWidth)
            spanWidth = dx + sw;
        if (dy + sh > spanHeight)
            spanHeight = dy + sh;
    }

    maxWidth = spanWidth - minX;
    maxHeight = spanHeight - minY;
}

VA(0x00554c30, 0xB8)
DC_ADDRESS(0x11d394, 0xfc)
MAC_ADDRESS(0x2131e8, 0xfc)
OD_ADDRESS(0x638b20, 0xfa)
DC_LOC(1606, 25)
void CAnimatedDlg::CalcDimensions(
    const char* cText, font* pFont, int& winX, int& winY,
    int& winWidth, int& winHeight)
{
    CTextDialog::CalcDimensions(
        cText, pFont, winX, winY, winWidth, winHeight);

    m_pSprite = ResourceManager::GetSprite(m_sSprite);
    int spW;
    int spH;
    int minY;
    CalcSpriteDimensions(m_pSprite, spW, spH, minY);

    if (spW > winWidth) {
        winWidth = spW + 40;
        winX = (WINDOW_SCREEN_WIDTH - winWidth) / 2;
    }
    winHeight += 20;
    m_spriteX = (winWidth - spW) / 2;
    m_spriteY = winHeight - minY;
    winHeight = m_spriteY + spH + 20;
    winX = (WINDOW_SCREEN_WIDTH - winWidth) / 2;
    winY = (WINDOW_SCREEN_HEIGHT - winHeight) / 2;
}

VA(0x00554cf0, 0x94)
DC_ADDRESS(0x11d490, 0xc8)
MAC_ADDRESS(0x2132e4, 0xd8)
OD_ADDRESS(0x638c60, 0x11d)
DC_LOC(1634, 15)
void CAnimatedDlg::DrawSprite()
{
    int s0x = m_pSprite->GetCroppedX(m_seq, 0);
    int s0y = m_pSprite->GetCroppedY(m_seq, 0);
    int sx = m_pSprite->GetCroppedX(m_seq, m_spriteFrame);
    int sy = m_pSprite->GetCroppedY(m_seq, m_spriteFrame);
    int sw = m_pSprite->GetCroppedWidth(m_seq, m_spriteFrame);
    int sh = m_pSprite->GetCroppedHeight(m_seq, m_spriteFrame);
    int dx = m_spriteX + x + (sx - s0x);
    int dy = m_spriteY + y + (sy - s0y);
    m_pSprite->DrawCreature(
        m_seq, m_spriteFrame, sx, sy, sw, sh,
        gpWindowManager->screenBitmap, dx, dy, false, 0);
}

VA(0x00554d90, 0x80)
DC_ADDRESS(0x11d558, 0x12)
MAC_ADDRESS(0x2133bc, 0x24)
OD_ADDRESS(0x638dd0, 0x1f)
DC_LOC(1651, 4)
int CAnimatedDlg::handle_message(message& msg)
{
    TickAnimation();
    return 0;
}

VA(0x00554e10, 0x7C)
DC_ADDRESS(0x11d56c, 0x70)
MAC_ADDRESS(0x2133e0, 0xf0)
OD_ADDRESS(0x638e00, 0xa2)
DC_LOC(1658, 13)
void CAnimatedDlg::TickAnimation()
{
    unsigned long currentTime = GameTime::Get();
    if (GameTime::ElapsedSince(m_lastTick) < 200)
        return;
    m_spriteFrame = (m_spriteFrame + 1) % m_pSprite->GetNumFrames(m_seq);
    m_lastTick = currentTime;
    DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    gpWindowManager->UpdateScreen(x, y, width, height);
}

VA(0x00554e90, 0x7D)
DC_ADDRESS(0x11d5dc, 0xec)
MAC_ADDRESS(0x2134d0, 0xc4)
OD_ADDRESS(0x638ed0, 0xac)
DC_LOC(1673, 24)
void CAnimatedDlg::DrawWindow(bool update, int iLowID, int iHighIDtrue)
{
    if (!m_palUpdated) {
        playerData* localPlayer = gpGame->GetLocalPlayer();
        if (localPlayer) {
            for (int id = beginID; id <= endID; ++id)
                BroadcastMessage(
                    MESSAGE_WIDGET, widget::WIDGET_SET_PLAYER_PALETTE_COLORS,
                    id, gpGame->GetLocalPlayerGamePos());
        }
        m_palUpdated = true;
    }

    heroWindow::DrawWindow(update, iLowID, iHighIDtrue);
    heroWindow::DrawWindow(update, iLowID, iHighIDtrue);
    DrawSprite();
}

// DC's CWaitForReadyPlayersDlg is 0x90 over its 0x70 CAnimatedDlg.  Retail
// widens only that base by eight bytes, giving this 0x98-byte translation:
// startTime/lastMsg move to +0x78/+0x7c, the already proven 0x10-byte pause
// handler occupies +0x80, and the eight player-ready bytes begin at +0x90.
// Retail's fourteen-slot vtable at 0x640ecc overrides the deleting destructor
// and the message handler in slots 0 and 3. DC remote.cpp:1708..1820 owns
// the member bodies and the implicit destructor at the end of the class.
class CWaitForReadyPlayersDlg : public CAnimatedDlg {
public:
    unsigned long startTime;  // +0x78
    unsigned long lastMsg;  // +0x7c
    CNetMsgHandlerPause m_netMsgHandler;  // +0x80

    // Clear/mark playerReady first, then clear the
    // timestamps; Dreamcast gives the member identities.
    DC_ADDRESS(0x11f8b0, 0x78)
    DC_LOC(1708, 8)
    CWaitForReadyPlayersDlg()
    {
        memset(playerReady, 0, sizeof(playerReady));
        playerReady[giThisGamePos] = 1;
        startTime = 0;
        lastMsg = 0;
    }

    // DC1729/1734 preserve the text subscript and TransmitRemoteData wrappers.
    DC_ADDRESS(0x11f928, 0xc8)
    DC_LOC(1718, 18)
    void Wait()
    {
        startTime = GameTime::Get();
        SRand(startTime);

        int creature = SRandom(0, 111);
        while (creature == eCreatureArchDevil || creature == eCreatureDevil)
            creature = SRandom(0, 111);

        Setup((*GameText)[GENERAL_TEXT_WAIT_FOR_READY_PLAYERS], medFont,
              akCreatureTypeTraits[creature].m_sprite_name, 0);
        DoModal(false);

        if (pDPlay->IsHost())
            TransmitRemoteData(&CAllReadyToPlayMsg(),
                               NET_MESSAGE_RECIPIENT_ALL, false, true);
    }

    VA(0x00555190, 0x319)
    DC_ADDRESS(0x11f9f0, 0x200)
    MAC_ADDRESS(0x215e2c, 0x2e4)
    OD_ADDRESS(0x639270, 0x2b4)
    DC_LOC(1738, 57)
    virtual int handle_message(message& msg)
    {
        CAnimatedDlg::handle_message(msg);
        PollSound();

        if (GameTime::ElapsedSince(lastMsg) > 1000) {
            if (!pDPlay->IsHost()) {
                TransmitRemoteData(&CReadyToPlayMsg(),
                                   NET_MESSAGE_RECIPIENT_ALL, false, true);
                lastMsg = GameTime::Get();
            }
        }

        if (GameTime::ElapsedSince(startTime) < 3000)
            return 0;

        CNetMsg* netMsg = GetRemoteData(true, NULL);
        if (netMsg) {
            CMessageKill killMsg(netMsg);
            switch (netMsg->m_subType) {
                case RS_PLAYER_DROPPED:
                    return OnPlayerDrop(netMsg, msg);

                case RS_SET_AS_HOST:
                    chatMan.SystemMsg((*GameText)[GENERAL_TEXT_LOCAL_PLAYER_IS_HOST]);
                    break;

                case RS_SESSION_LOST:
                    NormalDialog(
                        (*GameText)[GENERAL_TEXT_CONNECTION_LOST],
                        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1,
                        0);
                    ShutDown(NULL);
                    break;

                case RS_READY_TO_PLAY:
                    playerReady[netMsg->m_from] = 1;
                    if (AllPlayersReady() && pDPlay->IsHost())
                        return ExitDialog(msg);
                    break;

                case RS_ALL_READY_TO_PLAY:
                    return ExitDialog(msg);

                case RS_CHAT_MSG: {
                    CChatMsg* chatMsg = static_cast<CChatMsg*>(netMsg);
                    ReceiveChat(chatMsg->m_sMsg, chatMsg->m_from);
                    break;
                }
            }
        }
        return 0;
    }

    DC_ADDRESS(0x11fbf0, 0x4c)
    MAC_ADDRESS(0x216110, 0x7c)
    DC_LOC(1798, 8)
    bool AllPlayersReady()
    {
        for (int i = 0; i < kNumPlayers; ++i) {
            if (gpGame->IsHuman(i) && !playerReady[i])
                return false;
        }
        return true;
    }

protected:
    unsigned char playerReady[kNumPlayers];  // +0x90

    // forget the dropped player's DirectPlay
    // identity and close only once every remaining human has checked in.
    DC_ADDRESS(0x11fc3c, 0x70)
    DC_LOC(1813, 8)
    int OnPlayerDrop(CNetMsg* pNetMsg, message& msg)
    {
        int gamePos = gpGame->GetGamePosFromDPID(pNetMsg->m_dpidFrom);
        if (gamePos != -1)
            gpGame->player[gamePos].ClearNetInfo();
        if (AllPlayersReady())
            return ExitDialog(msg);
        return 0;
    }
};
SIZE(CWaitForReadyPlayersDlg, 0x98);

// E:\gamedcs\remote.cpp:1829 - the readiness fast path avoids opening the
// modal at all; constructor, AllPlayersReady, Wait and the destructor chain
// are inlined.

// The derived destructor stays implicit (DC compgenx). DC's palette flag is
// T_UCHAR.
VA(0x00554f10, 0x23A)
DC_ADDRESS(0x11d6c8, 0x40)
MAC_ADDRESS(0x213594, 0x1ec)  // anchor-vtable + dc-order-map
OD_ADDRESS(0x638fb0, 0x89)
DC_LOC(1829, 8)
void WaitForReadyToPlayMsg()
{
    CWaitForReadyPlayersDlg dlg;
    if (dlg.AllPlayersReady()) {
        return;
    }
    dlg.Wait();
}

// E:\gamedcs\remote.cpp:1820 - CWaitForReadyPlayersDlg's compiler-generated
// deleting destructor; DC marks the following implicit destructor compgenx.
VA_COMPGEN(0x005554b0, 0x21, SCALAR_DELETING_DTOR,
           CWaitForReadyPlayersDlg)

// E:\gamedcs\remote.cpp:1820 - implicit destructor called by ??_G above.
VA_COMPGEN(0x005554e0, 0xC9, IMPLICIT_DTOR, CWaitForReadyPlayersDlg)
MAC_COMPGEN_ADDRESS(0x213780, 0x6c, IMPLICIT_DTOR, CWaitForReadyPlayersDlg)

VA(0x005555b0, 0x126)
DC_ADDRESS(0x11d708, 0x68)
OD_ADDRESS(0x6397e0, 0xef)
DC_LOC(1841, 14)
bool CreateDPlayObject()
{
    if (pDPlay)
        return true;

    pDPlay = new CDPlayHeroes;
    if (!pDPlay->Init())
        return false;

    pDPlay->SetGuid(GUID_Heroes3);
    logFile.Log(DATA_COMPGEN(0x00682b58, remoteDPlayInitialized,
                             "DPlay initialized"));
    return true;
}

VA(0x005556e0, 0x224)
DC_ADDRESS(0x11d770, 0x17c)
DC_LOC(1858, 47)
bool InitConnection(char* IpAddressOrPhoneNbr,
                    _DPCOMPORTADDRESS* comportInfo)
{
    if (!CreateDPlayObject()) {
        DPSD(pDPlay->GetLastError(),
             DATA_COMPGEN(0x00682bb8, remoteSourceFile,
                          "C:\\Dev\\Heroes 3 Exp 2\\Game\\Remote.cpp"),
             1867);
        return false;
    }

    CDPlayConnection* connection = NULL;
    switch (iMPNetProtocol) {
        case MP_TCP:
            if (IpAddressOrPhoneNbr)
                connection = pDPlay->CreateTCPIPConnection(
                    IpAddressOrPhoneNbr,
                    DATA_COMPGEN(0x00682ba4, remoteTCPIPConnection,
                                 "TCP/IP Connection"),
                    NULL);
            else
                connection = pDPlay->CreateTCPIPConnection(
                    "",
                    DATA_COMPGEN(0x00682ba4, remoteTCPIPConnection,
                                 "TCP/IP Connection"),
                    NULL);
            break;

        case MP_IPX:
            connection = pDPlay->CreateIPXConnection(
                DATA_COMPGEN(0x00682b94, remoteIPXConnection,
                             "IPX Connection"),
                NULL);
            break;

        case MP_MODEM:
            connection = pDPlay->CreateModemConnection(
                DATA_COMPGEN(0x00682b80, remoteModemConnection,
                             "Modem Connection"),
                IpAddressOrPhoneNbr,
                NULL);
            break;

        case MP_SERIAL:
            connection = pDPlay->CreateSerialConnection(
                DATA_COMPGEN(0x00682b6c, remoteSerialConnection,
                             "Serial Connection"),
                comportInfo);
            break;
    }

    if (!connection) {
        DPSD(pDPlay->GetLastError(),
             DATA_COMPGEN(0x00682bb8, remoteSourceFile,
                          "C:\\Dev\\Heroes 3 Exp 2\\Game\\Remote.cpp"),
             1898);
        return false;
    }

    if (!pDPlay->InitConnection(connection)) {
        delete connection;
        return false;
    }

    delete connection;
    return true;
}

VA(0x00555910, 0x08)
DC_ADDRESS(0x11d8ec, 0x12)
MAC_ADDRESS(0x21393c, 0x20)
OD_ADDRESS(0x639b30, 0x22)
DC_LOC(1908, 5)
void DestroyMsg(CNetMsg* pNetMsg)
{
    delete pNetMsg;
}

// DC remote.obj keeps file-static const arrays cDPLAY_REGISTRY_KEY
// (const wchar_t[73] on CE) and cEXECUTABLE_NAME (const char[12]); retail
// holds the registry key, the Windows-only .icd name and the executable
// name as consecutive .rdata arrays at 0x640ca0/0x640cec/0x640cf8.
DATA(0x00640ca0) static const char cDPLAY_REGISTRY_KEY[] =
    "SOFTWARE\\Microsoft\\DirectPlay\\Applications\\Heroes of Might and Magic III";
DATA(0x00640cec) static const char g_icdName[] = "Heroes3.icd";
DATA(0x00640cf8) static const char cEXECUTABLE_NAME[] = "Heroes3.exe";

VA(0x00555920, 0x171)
DC_ADDRESS(0x11d900, 0xac)
OD_ADDRESS(0x639b60, 0x13e)
DC_LOC(1916, 41)
bool TestIfLobbyLaunched()
{
    HKEY key;
    const char* appNameStart;
    char szAppName[256];
    char fileName[256];
    char commandLine[256];
    char executableName[256];

    if (gbMPlayer)
        return true;
    if (!CreateDPlayObject())
        return false;
    if (!pDPlay)
        return false;

    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, cDPLAY_REGISTRY_KEY, 0, KEY_READ,
                     &key)
        == ERROR_SUCCESS) {
        RegCloseKey(key);
    } else {
        appNameStart = strrchr(cDPLAY_REGISTRY_KEY, '\\') + 1;
        strcpy(szAppName, appNameStart);
        strcpy(fileName, g_icdName);
        commandLine[0] = 0;
        strcpy(executableName, cEXECUTABLE_NAME);

        pDPlay->RegisterApp(
            szAppName, fileName, commandLine, GUID_Heroes3,
            executableName[0] ? executableName : NULL);
    }
    return pDPlay->TestLobbied();
}

// the PC path adds the MPlayer host/client
// bootstrap around the same DC function. The client explicitly clears its
// enumerated session pointers before leaving the loop, so the automatic
// CAutoArray destructor only matters on the two failure exits.
// SoD 3.1 /Od 0x639cf0 form: the protocol is set before the base type, the
// first session is held in a local and InitRemote's result is tested (its
// constant true folds away once retail inlines it).
VA(0x00555aa0, 0x443)  // anchor-IAT/vtable/data + dc-xref/order-map
DC_ADDRESS(0x11d9ac, 0x210)
OD_ADDRESS(0x639cf0, 0x2c5)
DC_LOC(1960, 82)
bool HandleMPlayerLaunch()
{
    logFile.Log(DATA_COMPGEN(0x00682c50, remoteMPlayerDetected,
                            "Detected MPlayer launch."));

    giNumHumanPlayers = 1;
    iMPNetProtocol = MP_TCP;
    iMPBaseType = 1;

    if (gbMPlayerHost) {
        logFile.Log(DATA_COMPGEN(0x00682c34, remoteMPlayerHost,
                                "We are the MPlayer host."));
        if (!InitConnection(
                DATA_COMPGEN(0x00691210, remoteMPlayerEmptyAddress, ""), NULL))
            return false;
        if (!pDPlay->HostSession(
                DATA_COMPGEN(0x00682c24, remoteMPlayerSession,
                             "MPlayer Session"),
                4, 8, NULL))
            return false;
    } else {
        logFile.Log(DATA_COMPGEN(0x00682c00, remoteMPlayerClient,
                                "We are a MPlayer client. Host IP=%s"),
                    gcTCPAddress);
        if (!InitConnection(gcTCPAddress, NULL))
            return false;

        bool connected = false;
        CAutoArray<CDPlaySession> sessions;
        for (int attempt = 0; attempt < 3; ++attempt) {
            if (pDPlay->EnumSessions(&sessions, 0, 2)
                && sessions.GetCount() > 0) {
                CDPlaySession* session = sessions.Get(0);
                if (!pDPlay->JoinSession(&session->guidInstance, NULL)) {
                    sessions.Destroy(1);
                    return false;
                }
                connected = true;
                break;
            }
            Sleep(1000);
        }
        sessions.Destroy(1);

        if (!connected) {
            NormalDialog((*GameText)[GENERAL_TEXT_HOST_CONNECT_FAILED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
            RemoteCleanup();
            return false;
        }
    }

    if (!InitRemote(MP_TCP, gConfig.cNetName))
        return false;

    int version = g_installedGameContext;
    gsThisNetPlayerInfo.dpid = pDPlay->CreatePlayer(
        gConfig.cNetName, &version, sizeof(version), NULL);
    if (!gsThisNetPlayerInfo.dpid)
        return false;

    gsThisNetPlayerInfo.m_version = version;
    logFile.Log(DATA_COMPGEN(0x00682be0, remoteMPlayerConnected,
                            "Successful MPlayer connection."));
    strcpy(gsThisNetPlayerInfo.sName,
           gConfig.cNetName);
    return true;
}

// SoD 3.1 /Od 0x63a070 form: InitRemote's result is tested (false leaves
// through the hourglass's destructor); retail inlines InitRemote, whose
// constant true folds the test away.
VA(0x00555ef0, 0x3E4)
DC_ADDRESS(0x11dbbc, 0x22c)
OD_ADDRESS(0x63a070, 0x3ae)
DC_LOC(2045, 99)
bool LobbyLaunchConnect()
{
    strcpy(gMapName, gpGame->sSetup.cFilename);
    gpGame->sMapHeader.Get(
        gpGame->sSetup.m_path, gpGame->sSetup.cFilename, 0);

    if (gbMPlayer) {
        if (!HandleMPlayerLaunch()) {
            RemoteCleanup();
            return false;
        }
        return true;
    }

    logFile.Log(DATA_COMPGEN(0x00682d7c, lobbyGettingSettings,
                            "Getting connection settings..."));
    DPLCONNECTION* connection =
        pDPlay->GetConnectionSettings(0, NULL);
    if (!connection)
        return false;

    // Dead in retail (never read; SoD 3.1 /Od 0x63a070, unconfirmed in
    // Complete): a host flag set in the create-session arm, and the connection
    // pointer cleared after its delete below; nothing reads either (flag name
    // ours).
    bool isHost = false;
    if (connection->dwFlags & DPLCONNECTION_CREATESESSION) {
        connection->lpSessionDesc->dwFlags |=
            DPSESSION_MIGRATEHOST | DPSESSION_KEEPALIVE;
        logFile.Log(DATA_COMPGEN(0x00682d68, lobbyIsHost,
                                "We are the host...."));
        isHost = true;
    } else {
        logFile.Log(DATA_COMPGEN(0x00682d54, lobbyIsGuest,
                                "We are a guest...."));
    }
    logFile.Log(DATA_COMPGEN(0x00682d2c, lobbyMaxPlayers,
                            "CDPlayLobby::Connect - MaxPlayers: %d"),
                connection->lpSessionDesc->dwMaxPlayers);
    logFile.Log(DATA_COMPGEN(0x00682d00, lobbyCurrentPlayers,
                            "CDPlayLobby::Connect - CurrentPlayers: %d"),
                connection->lpSessionDesc->dwCurrentPlayers);

    if (!pDPlay->SetConnectionSettings(0, connection)) {
        logFile.Log(DATA_COMPGEN(0x00682cdc, lobbySetSettingsError,
                                "Error setting connection settings!"));
        delete connection;
        return false;
    }

    CHourGlass hourGlass(true);
    logFile.Log(DATA_COMPGEN(0x00682cc4, lobbyAttemptingConnect,
                            "Attempting connect..."));
    if (!pDPlay->Connect()) {
        logFile.Log(DATA_COMPGEN(0x00682ca0, lobbyConnectError,
                                "Error connecting to lobby session!"));
        char description[256];
        pDPlay->GetErrorDesc(pDPlay->GetLastError(), description);
        logFile.Log(DATA_COMPGEN(0x00682c90, lobbyLastError,
                                "Last error=[%s]"), description);
        delete connection;
        return false;
    }

    logFile.Log(DATA_COMPGEN(0x00682c7c, lobbyConnected,
                            "Successful connect!"));
    strncpy(gConfig.cNetName,
            connection->lpPlayerName->lpszShortNameA, 21);
    delete connection;
    connection = NULL;
    // Retail bug: the name field is char[21], so this terminator lands on
    // the byte after it in gConfig.
    gConfig.cNetName[21] = 0;
    logFile.Log(DATA_COMPGEN(0x00682c6c, lobbyUserName,
                            "Username=[%s]"),
                gConfig.cNetName);

    giNumHumanPlayers = 1;
    iMPNetProtocol = MP_TCP;
    iMPBaseType = 1;
    if (!InitRemote(MP_TCP, gConfig.cNetName))
        return false;
    int version = g_installedGameContext;
    gsThisNetPlayerInfo.dpid = pDPlay->CreatePlayer(
        gConfig.cNetName, &version, sizeof(version), NULL);
    if (!gsThisNetPlayerInfo.dpid)
        return false;
    gsThisNetPlayerInfo.m_version = version;
    return true;
}

// Inlined in HandlePlayerDrop, which consumes
// -1 as its not-found sentinel.
DC_ADDRESS(0x11dde8, 0xb4)
MAC_ADDRESS(0x213ba4, 0xec)
DC_LOC(2150, 8)
int GetPlayerPos(unsigned long dpid)
{
    for (int i = 0; i < kNumPlayers; ++i) {
        if (gpGame->player[i].dpid == dpid)
            return i;
    }
    return -1;
}

// Inlined in both HandleNewHost paths: wrap at
// zero and ask game::IsHuman until the prior human seat is found.
DC_ADDRESS(0x11de9c, 0x2c)
MAC_ADDRESS(0x213c90, 0x58)
DC_LOC(2161, 10)
int GetPriorPlayer(int gamePos)
{
    do {
        --gamePos;
        if (gamePos < 0)
            gamePos = kNumPlayers - 1;
    } while (!gpGame->IsHuman(gamePos));
    return gamePos;
}

// DC supplies this source boundary and the
// CDPlayPlayer member names; inlined into UpdateCurrentPlayers.
DC_ADDRESS(0x11dec8, 0x48)
MAC_ADDRESS(0x213ce8, 0x94)
DC_LOC(2174, 10)
inline bool IsValidHuman(
    CAutoArray<CDPlayPlayer>& playerArray, unsigned long dpid)
{
    for (unsigned long i = 0; i < playerArray.GetCount(); ++i) {
        CDPlayPlayer* player = playerArray.Get(i);
        if (player->GetId() == dpid)
            return true;
    }
    return false;
}

VA(0x005562e0, 0x14E)
DC_ADDRESS(0x11df10, 0x10c)
MAC_ADDRESS(0x213d7c, 0x168)
OD_ADDRESS(0x63a670, 0x15c)
DC_LOC(2187, 24)
void UpdateCurrentPlayers()
{
    CAutoArray<CDPlayPlayer> playerArray;
    pDPlay->EnumPlayers(&playerArray, NULL, 0);

    for (int i = 0; i < kNumPlayers; ++i) {
        // The valid arm is empty: SoD 3.1 /Od 0x63a717 leaves it with a jump
        // to the end of the loop body, not to the increment a continue
        // takes.
        if (gpGame->player[i].dpid
            && IsValidHuman(playerArray, gpGame->player[i].dpid)) {
        } else {
            gpGame->player[i].dpid = 0;
            gpGame->player[i].isHuman = false;
            gpGame->player[i].isLocal = false;
            strcpy(gpGame->player[i].cName,
                   (*GameText)[GENERAL_TEXT_DEFAULT_PLAYER_NAME]);
        }
    }

    giNumHumanPlayers = playerArray.GetCount();
    playerArray.Destroy(1);
}

VA(0x00556430, 0x1A1)
DC_ADDRESS(0x11e01c, 0xd6)
MAC_ADDRESS(0x213ee4, 0x178)
OD_ADDRESS(0x63a830, 0x157)
DC_LOC(2227, 51)
void HandlePlayerDrop(unsigned long dpid)
{
    int playerPos = GetPlayerPos(dpid);
    if (playerPos == -1)
        return;

    logFile.Log(DATA_COMPGEN(0x00682df8, handlingPlayerDropLog,
                            "Handling player drop [%d]"),
                dpid);
    chatMan.PlayerDropMsg(
                  (*GameText)[GENERAL_TEXT_PLAYER_DROPPED_FORMAT],
                  gpGame->player[playerPos].cName);
    UpdateCurrentPlayers();

    if (g_playerTurn == playerPos
        && !gpGame->playerDead[playerPos]) {
        giCurPlayer = GetPriorPlayer(g_playerTurn);
        // Dead in retail (never read; SoD 3.1 /Od 0x63a830, unconfirmed in
        // Complete): the dropped player's turn slot saved in a local nothing
        // reads (name ours).
        int droppedTurn = g_playerTurn;
        g_playerTurn = giCurPlayer;

        if (pDPlay->IsHost()) {
            if (giCurPlayer == gpGame->GetLocalPlayerGamePos()) {
                logFile.Log(DATA_COMPGEN(
                                0x00682dc8, hostWasLastPlayerLog,
                                "Host [%d] was last player... time to recover..."),
                            gsThisNetPlayerInfo.dpid);
                OnPlayerDropUpdateMsg(dpid);
            } else {
                logFile.Log(DATA_COMPGEN(
                                0x00682d9c, playerWasLastPlayerLog,
                                "%d was last player... time to recover..."),
                            dpid);
                CPlayerDropUpdateMsg msg(dpid);
                TransmitRemoteData(
                    &msg, g_playerTurn, false, true);
            }
        }
    }
}

// DC publishes this free-function boundary and
// both call edges; inlined into CLevelPickWaitDlg's dispatcher and
// CNetMsgHandler::HandleNetMsg.
DC_ADDRESS(0x11e0f4, 0xd8)
MAC_ADDRESS(0x21405c, 0xe0)
DC_LOC(2289, 21)
void HandleNewHost()
{
    logFile.Log(DATA_COMPGEN(0x00682e14, handleNewHostLog,
                            "HandleNewHost"));
    if (!gpGame->IsHuman(g_playerTurn)) {
        giCurPlayer = GetPriorPlayer(giCurPlayer);
        if (giCurPlayer == gpGame->GetLocalPlayerGamePos()) {
            OnPlayerDropUpdateMsg(-1);
        } else {
            CPlayerDropUpdateMsg msg(-1);
            TransmitRemoteData(
                &msg, giCurPlayer, false, true);
        }
    }
    chatMan.SystemMsg((*GameText)[GENERAL_TEXT_LOCAL_PLAYER_IS_HOST]);
}

// Dreamcast supplies the public boundary and
// local CTextDialog/CHourGlass types. DC 2352..2359 store the seat globals
// directly from the two local-seat queries, with the turn copy after the
// seat bit.
VA(0x005565e0, 0x19E)
DC_ADDRESS(0x11e1cc, 0x1d0)
MAC_ADDRESS(0x21413c, 0x1d4)  // anchor-string + callgraph + dc-order-map
OD_ADDRESS(0x63ab00, 0x1da)
DC_LOC(2317, 55)
void OnPlayerDropUpdateMsg(unsigned long dpid)
{
    logFile.Log(DATA_COMPGEN(0x00682e24, playerDropUpdateLog,
                            "OnPlayerDropUpdateMsg (%d)"),
                dpid);

    gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
    CTextDialog dlg(0x12);
    dlg.Setup((*GameText)[GENERAL_TEXT_PLAYER_DROP_RELOAD],
              medFont);
    dlg.Open(0, true);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    CHourGlass hourGlass(true);
    if (!gpGame->LoadGame(gConfig.cCurRemoteSend, 0, 0)) {
        gpGame->LoadGame(gConfig.cCurRemoteReceive, 0, 0);
    }

    dlg.Close(true);
    hourGlass.Stop();
    UpdateCurrentPlayers();

    int playerPos = gpGame->GetGamePosFromDPID(dpid);
    if (playerPos != -1) {
        gpGame->player[playerPos].ClearNetInfo();
    }

    giCurPlayer = gpGame->GetLocalPlayerGamePos();
    gpCurPlayer = &gpGame->player[giCurPlayer];
    giCurPlayerBit = 1 << giCurPlayer;

    g_playerTurn = giCurPlayer;

    giCurWatchPlayer = gpGame->GetLocalPlayerGamePos();
    giCurWatchPlayerBit = 1 << giCurWatchPlayer;

    if (g_weMoved) {
        gbPlayerDrop = true;
        gpGame->NextPlayer();
    } else {
        gpAdvManager->StartLocalPlayerTurn();
    }
}

VA(0x00556780, 0x1C0)
DC_ADDRESS(0x11e39c, 0xf6)
MAC_ADDRESS(0x214310, 0x1ac)
OD_ADDRESS(0x63ad50, 0x142)
DC_LOC(2375, 38)
void HandlePlayerDead(int deadGuy, bool showMsg)
{
    gpGame->playerDead[deadGuy] = 1;

    if (deadGuy == giThisGamePos) {
        RemoteCleanup();

        if (showMsg) {
            strcpy(gText, (*GameText)[GENERAL_TEXT_LOCAL_PLAYER_DEFEATED]);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }

        gbGameOver = 1;
        giEndSequence = 0;
    } else {
        if (!gbGoSolo && showMsg) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_PLAYER_DEFEATED_FORMAT],
                    gpGame->GetPlayerName(deadGuy));
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_COLOR, deadGuy, -1, -1, -1, 5000, -1, 0);
        }

        if (deadGuy == g_playerTurn) {
            giCurPlayer = GetNextHumanPlayer(deadGuy);
            gpCurPlayer = &gpGame->player[giCurPlayer];
            g_playerTurn = giCurPlayer;
        }
    }
}

VA(0x00556940, 0x5E)
DC_ADDRESS(0x11e494, 0x6a)
MAC_ADDRESS(0x2144bc, 0xb8)
OD_ADDRESS(0x63aef0, 0x80)
DC_LOC(2419, 19)
void HandlePlayerWon(CNetMsg* pNetMsg)
{
    CPlayerWonMsg* message = static_cast<CPlayerWonMsg*>(pNetMsg);
    gpGame->sMapHeader.m_victoryCondition = message->m_victoryConditionStruct;

    int bGameWon;
    int bGameLost;
    bGameWon = 0;
    bGameLost = 0;
    gbGameOver = 1;
    DisplayVCWinLoss(message->m_victoryConditionStruct,
                     bGameWon, bGameLost, true);
    if (bGameLost)
        giEndSequence = 0;
    if (bGameWon)
        giEndSequence = 1;
}

VA(0x005569a0, 0x4B)
DC_ADDRESS(0x11e500, 0x98)
MAC_ADDRESS(0x214574, 0x74)
OD_ADDRESS(0x63af90, 0x5d)
DC_LOC(2441, 14)
void HandlePlayerLost(CNetMsg* pNetMsg)
{
    CPlayerLostMsg* message = static_cast<CPlayerLostMsg*>(pNetMsg);
    int bGameWon;
    int bGameLost;
    bGameWon = 0;
    bGameLost = 0;
    DisplayLCWinLoss(message->m_lossConditionStruct,
                     bGameWon, bGameLost, true);
    if (bGameLost)
        giEndSequence = 0;
    if (bGameWon)
        giEndSequence = 1;
}

VA(0x005569f0, 0xB4)
DC_ADDRESS(0x11e598, 0x96)
MAC_ADDRESS(0x2145e8, 0x160)
OD_ADDRESS(0x63b010, 0xc2)
DC_LOC(2458, 17)
void HandleNormalWinMsg(CNetMsg* pNetMsg)
{
    CNormalWinMsg* message = static_cast<CNormalWinMsg*>(pNetMsg);
    gbGameOver = 1;

    if (gpGame->OnSameTeam(message->m_gamePos,
                           gpGame->GetLocalPlayerGamePos())) {
        NormalDialog((*GameText)[GENERAL_TEXT_TEAM_VICTORY],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        giEndSequence = 1;
        bDefeatedAllPlayers = true;
    } else {
        NormalDialog((*GameText)[GENERAL_TEXT_TEAM_DEFEAT],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        giEndSequence = 0;
    }
}

VA(0x00556ab0, 0xB6)
DC_ADDRESS(0x11e630, 0x74)
MAC_ADDRESS(0x214748, 0x58)
OD_ADDRESS(0x63b110, 0x73)
DC_LOC(2479, 4)
CLevelPickWaitDlg::CLevelPickWaitDlg()
{
    m_fromWho = -1;
    m_playerDropped = false;
}

VA(0x00556ba0, 0x72)
DC_ADDRESS(0x11e6a4, 0x74)
MAC_ADDRESS(0x2147a0, 0xd4)
OD_ADDRESS(0x63b1f0, 0x9a)
DC_LOC(2485, 16)
void CLevelPickWaitDlg::WaitForLevels(int fromWho)
{
    m_fromWho = fromWho;
    SRand(GameTime::Get());

    int creature = SRandom(0, 111);
    while (creature == eCreatureArchDevil || creature == eCreatureDevil)
        creature = SRandom(0, 111);

    Setup((*GameText)[GENERAL_TEXT_WAIT_FOR_LEVEL_SELECTION], medFont,
          akCreatureTypeTraits[creature].m_sprite_name, 0);
    DoModal(false);
}

VA_COMPGEN(0x00556b70, 0x21, SCALAR_DELETING_DTOR, CLevelPickWaitDlg)

VA(0x00556c20, 0x2F5)
DC_ADDRESS(0x11e718, 0x130)
MAC_ADDRESS(0x214874, 0x178)
OD_ADDRESS(0x63b2b0, 0x1ca)
DC_LOC(2503, 39)
int CLevelPickWaitDlg::handle_message(message& msg)
{
    CAnimatedDlg::handle_message(msg);
    PollSound();

    CNetMsg* netMsg = GetRemoteData(true, NULL);
    if (netMsg) {
        CMessageKill msgKill(netMsg);
        switch (netMsg->m_subType) {
            case RS_HERO_LEVEL_UPDATE:
                OnHeroLevelUpdate(netMsg);
                return ExitDialog(msg);

            case RS_PLAYER_DROPPED:
                return OnPlayerDrop(netMsg, msg);

            case RS_SET_AS_HOST:
                HandleNewHost();
                break;

            case RS_SESSION_LOST:
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_CONNECTION_LOST],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                ShutDown(NULL);
                break;

            case RS_CHAT_MSG: {
                CChatMsg* chatMsg = static_cast<CChatMsg*>(netMsg);
                ReceiveChat(chatMsg->m_sMsg, chatMsg->m_from);
                break;
            }
        }
    }
    return 0;
}

// Inlined into the dispatcher. A drop from the
// player whose level choice is pending marks the
// modal and closes it; every other drop is still handed to the global handler.
DC_ADDRESS(0x11e848, 0x4c)
MAC_ADDRESS(0x2149ec, 0x88)
DC_LOC(2546, 18)
int CLevelPickWaitDlg::OnPlayerDrop(CNetMsg* pNetMsg, message& msg)
{
    CNetMsg* dropMsg = pNetMsg;
    int gamePos = gpGame->GetGamePosFromDPID(pNetMsg->m_dpidFrom);
    if (gamePos == m_fromWho) {
        m_playerDropped = true;
        HandlePlayerDrop(dropMsg->m_dpidFrom);
        return ExitDialog(msg);
    }
    HandlePlayerDrop(dropMsg->m_dpidFrom);
    return 0;
}

// DC names the message fields: the 28
// secondary-skill levels and four primary stats are copied into the selected
// hero before replacing the secondary-skill count.
DC_ADDRESS(0x11e894, 0x4a)
MAC_ADDRESS(0x214a74, 0x8c)
DC_LOC(2567, 17)
void CLevelPickWaitDlg::OnHeroLevelUpdate(CNetMsg* pNetMsg)
{
    CHeroLevelUpdateMsg* levelMsg =
        static_cast<CHeroLevelUpdateMsg*>(pNetMsg);
    hero* targetHero = gpGame->GetHero(levelMsg->m_hero);
    if (targetHero) {
        memcpy(targetHero->SSLevel, levelMsg->m_ssLevel,
               sizeof(levelMsg->m_ssLevel));
        memcpy(targetHero->stats, levelMsg->m_stats,
               sizeof(levelMsg->m_stats));
        targetHero->numSSs = levelMsg->m_numSSs;
    }
}

VA(0x00556f20, 0x13C)
DC_ADDRESS(0x11e8e0, 0x68)
MAC_ADDRESS(0x214b00, 0x104)
OD_ADDRESS(0x63b620, 0x88)
DC_LOC(2592, 4)
CWaitForRemoteBattleDlg::CWaitForRemoteBattleDlg()
{
    m_playerPos = 0;
    m_combatInitMsgReceived = false;
}

// E:\gamedcs\remote.cpp:2595 - the generated deleting wrapper; the ordinary
// destructor is events.obj's.
VA_COMPGEN(0x00557060, 0x21, SCALAR_DELETING_DTOR,
           CWaitForRemoteBattleDlg)

VA(0x00557090, 0x5C)
DC_ADDRESS(0x11e948, 0x56)
MAC_ADDRESS(0x214c04, 0xac)
OD_ADDRESS(0x63b720, 0x6f)
DC_LOC(2600, 11)
void CWaitForRemoteBattleDlg::Wait(int playerPos)
{
    m_playerPos = playerPos;
    int creature = SRandom(0, 111);
    Setup((*GameText)[GENERAL_TEXT_WAIT_FOR_REMOTE_BATTLE], medFont,
          akCreatureTypeTraits[creature].m_sprite_name, 12);
    DoModal(false);
}

VA(0x005570f0, 0x1E9)
DC_ADDRESS(0x11e9a0, 0x158)
MAC_ADDRESS(0x214cb0, 0x1b8)
OD_ADDRESS(0x63b7b0, 0x20c)
DC_LOC(2613, 44)
int CWaitForRemoteBattleDlg::handle_message(message& msg)
{
    CAnimatedDlg::handle_message(msg);
    PollSound();

    CNetMsg* netMsg = GetRemoteData(true, NULL);
    if (netMsg) {
        CMessageKill killMsg(NULL);
        if (netMsg->m_subType != RS_COMBAT_INIT)
            killMsg.SetMessage(netMsg);

        switch (netMsg->m_subType) {
            case RS_PLAYER_DROPPED:
                return OnPlayerDrop(netMsg, msg);

            case RS_SET_AS_HOST:
                chatMan.SystemMsg((*GameText)[GENERAL_TEXT_LOCAL_PLAYER_IS_HOST]);
                break;

            case RS_SESSION_LOST:
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_CONNECTION_LOST],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                ShutDown(NULL);
                break;

            case RS_COMBAT_INIT:
                m_combatInitMsg.readMessage(netMsg);
                m_combatInitMsgReceived = true;
                return ExitDialog(msg);

            case RS_CHAT_MSG: {
                CChatMsg* chatMsg = static_cast<CChatMsg*>(netMsg);
                ReceiveChat(chatMsg->m_sMsg, chatMsg->m_from);
                break;
            }
        }
    }
    return 0;
}

// Inlined into the dispatcher: it resolves and
// processes every dropped DPID, but closes this modal only when the dropped
// player is the combat peer it is waiting for.
DC_ADDRESS(0x11eaf8, 0x46)
MAC_ADDRESS(0x214e68, 0x84)
DC_LOC(2660, 7)
int CWaitForRemoteBattleDlg::OnPlayerDrop(CNetMsg* pNetMsg, message& msg)
{
    int gamePos = gpGame->GetGamePosFromDPID(pNetMsg->m_dpidFrom);
    HandlePlayerDrop(pNetMsg->m_dpidFrom);
    if (gamePos == m_playerPos)
        return ExitDialog(msg);
    return 0;
}

VA(0x005572e0, 0x2D)
DC_ADDRESS(0x11eb40, 0x5c)
MAC_ADDRESS(0x214eec, 0x48)
OD_ADDRESS(0x63bab0, 0x4c)
DC_LOC(2673, 5)
CSaveScreen::CSaveScreen(int w, int h)
    : Bitmap16Bit(w, h)
{
    screenSaved = false;
    m_x = 0;
    m_y = 0;
}

VA_COMPGEN(0x00557310, 0x21, SCALAR_DELETING_DTOR, CSaveScreen)

VA_COMPGEN(0x00557340, 0x05, IMPLICIT_DTOR, CSaveScreen)
MAC_COMPGEN_ADDRESS(0x17b904, 0x60, IMPLICIT_DTOR, CSaveScreen)

VA(0x00557350, 0x3A)
DC_ADDRESS(0x11eb9c, 0x2c)
MAC_ADDRESS(0x214f34, 0x54)
OD_ADDRESS(0x63bb90, 0x48)
DC_LOC(2680, 7)
void CSaveScreen::Save(int x, int y)
{
    m_x = x;
    m_y = y;
    screenSaved = true;
    Grab(gpWindowManager->screenBitmap, x, y);
}

VA(0x00557390, 0x69)
DC_ADDRESS(0x11ebc8, 0x92)
MAC_ADDRESS(0x214f88, 0xb8)
OD_ADDRESS(0x63bbf0, 0x92)
DC_LOC(2689, 10)
void CSaveScreen::Restore(bool updateScreen)
{
    if (!screenSaved)
        return;
    Draw(0, 0, GetWidth(), GetHeight(), gpWindowManager->screenBitmap,
         m_x, m_y, false);
    if (updateScreen)
        gpWindowManager->UpdateScreen(m_x, m_y, GetWidth(), GetHeight());
}

VA(0x00557400, 0x4)
DC_ADDRESS(0x11ec5c, 0x8)
MAC_ADDRESS(0x215040, 0x8)
DC_LOC(2701, 2)
bool CSaveScreen::IsSaved()
{
    return screenSaved;
}

VA(0x00557410, 0x1E)
DC_ADDRESS(0x11ec64, 0x22)
MAC_ADDRESS(0x215048, 0x2c)
OD_ADDRESS(0x63bcd0, 0x52)
DC_LOC(2713, 9)
CGameTransferSmack::CGameTransferSmack()
{
    m_x = 0;
    m_y = 0;
    m_lastFrame = -1;
    m_started = false;
    m_saveScreen = NULL;
    m_sending = false;
    m_drawText = true;
}

VA(0x00557430, 0x22)
DC_ADDRESS(0x11ec88, 0x32)
MAC_ADDRESS(0x215074, 0x84)
OD_ADDRESS(0x63bd40, 0x5d)
DC_LOC(2724, 7)
CGameTransferSmack::~CGameTransferSmack()
{
    if (m_started)
        Stop();
    if (m_saveScreen)
        delete m_saveScreen;
}

VA(0x00557460, 0x1E)
DC_ADDRESS(0x11ecbc, 0x1c)
MAC_ADDRESS(0x2150f8, 0x14)
OD_ADDRESS(0x63bdc0, 0x38)
DC_LOC(2733, 6)
void CGameTransferSmack::Setup(int x, int y, bool sending,
                               bool drawText)
{
    m_x = x;
    m_y = y;
    m_sending = sending;
    m_drawText = drawText;
}

VA(0x00557480, 0x25)
DC_ADDRESS(0x11ecd8, 0xc)
MAC_ADDRESS(0x21510c, 0x4c)
OD_ADDRESS(0x63be10, 0x41)
DC_LOC(2741, 4)
void CGameTransferSmack::Start()
{
    m_started = true;
    SmackManager::OpenSmacker(VIDEO_ID_PROGRESS_BAR, m_x, m_y, 160, 160, 0, false,
                     false);
}

// DrawCurrentFrame is defined in remote.cpp:2784 in DC. Mac additionally
// clamps NaN progress to zero; Windows proceeds directly to the frame
// calculation.
VA(0x005574b0, 0x12D)
DC_ADDRESS(0x11ece4, 0x102)
MAC_ADDRESS(0x215158, 0x160)
OD_ADDRESS(0x63be70, 0x12e)
DC_LOC(2747, 35)
void CGameTransferSmack::SetPercentage(float pct)
{
    int frame = static_cast<int>(20.0f * pct);
    m_lastFrame = frame;
    SmackManager::SetSmackFrame(frame);
    DrawCurrentFrame();

    char cText[256];
    char sPct[256];
    if (m_sending)
        strcpy(cText, (*GameText)[GENERAL_TEXT_SENDING_GAME]);
    else
        strcpy(cText, (*GameText)[GENERAL_TEXT_RECEIVING_GAME]);
    sprintf(sPct,
            DATA_COMPGEN(0x00682e40, transferPercentageFormat, "\n%0.0f%%"),
            pct * 100.0f);
    strcat(cText, sPct);

    if (m_drawText) {
        medFont->DrawBoundedString(
            cText, gpWindowManager->screenBitmap, m_x, m_y, 160, 160,
            font::PRIMARY,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
    }
    gpWindowManager->UpdateScreen(m_x, m_y, 160, 160);
}

// DC retains an empty body on the console; the Windows helper draws the
// video frame.
DC_ADDRESS(0x11ede8, 0x4)
MAC_ADDRESS(0x2152b8, 0x24)
DC_LOC(2784, 3)  // DC stub
inline void CGameTransferSmack::DrawCurrentFrame()
{
    SmackManager::DrawCurrentSmackFrame();
}

VA(0x005575e0, 0x15)
DC_ADDRESS(0x11edec, 0x18)
MAC_ADDRESS(0x2152dc, 0x40)
OD_ADDRESS(0x63c010, 0x2d)
DC_LOC(2789, 8)
void CGameTransferSmack::Stop()
{
    if (!m_started)
        return;
    SmackManager::CloseSmacker();
    m_started = false;
}

VA(0x00557600, 0xAB)
DC_ADDRESS(0x11ee04, 0x38)
MAC_ADDRESS(0x21531c, 0x70)
OD_ADDRESS(0x63c050, 0xa1)
DC_LOC(2799, 6)
void CGameTransferSmack::SaveScreen()
{
    if (!m_saveScreen)
        m_saveScreen = new CSaveScreen(160, 160);
    m_saveScreen->Save(m_x, m_y);
}

VA(0x005576b0, 0x61)
DC_ADDRESS(0x11ee3c, 0x16)
MAC_ADDRESS(0x21538c, 0x30)
OD_ADDRESS(0x63c120, 0x29)
DC_LOC(2807, 6)
void CGameTransferSmack::RestoreScreen()
{
    if (m_saveScreen)
        m_saveScreen->Restore(true);
}

VA(0x00557720, 0x3C)
DC_ADDRESS(0x11ee54, 0x84)
MAC_ADDRESS(0x2153bc, 0x54)
OD_ADDRESS(0x63c160, 0x6c)
DC_LOC(2816, 3)
CGameTransferDlg::CGameTransferDlg(bool sending)
    : CTextDialog(0x12)
{
    m_sending = sending;
}

VA_COMPGEN(0x00557760, 0x21, SCALAR_DELETING_DTOR, CGameTransferDlg)

VA(0x00557790, 0x51)
DC_ADDRESS(0x11eed8, 0x5c)
MAC_ADDRESS(0x215410, 0x74)
OD_ADDRESS(0x63c240, 0x75)
DC_LOC(2821, 10)
void CGameTransferDlg::CalcDimensions(const char* cText, font* pFont,
                                      int& winX, int& winY,
                                      int& winWidth, int& winHeight)
{
    winHeight = 160;
    winWidth = 160;
    winX = (WINDOW_SCREEN_WIDTH - winWidth) / 2;
    winY = (WINDOW_SCREEN_HEIGHT - winHeight) / 2;
    smack.Setup(winX + 15, winY + 15, m_sending, true);
}

// E:\gamedcs\remote.cpp:1293
VA(0x005577f0, 0x11)
DC_ADDRESS(0x11ef34, 0x2a)
MAC_ADDRESS(0x215484, 0x18)
OD_ADDRESS(0x63c2e0, 0x30)
DC_LOC(2834, 4)
CNetMsgHandler::CNetMsgHandler()
{
    m_inPopup = false;
    m_pAbortPopupMsg = NULL;
}

// CNetMsgHandler's scalar deleting destructor, with the small destructor
// below inlined.
VA_COMPGEN(0x00557810, 0x45, SCALAR_DELETING_DTOR, CNetMsgHandler)
MAC_COMPGEN_ADDRESS(0x215568, 0x84, SCALAR_DELETING_DTOR, CNetMsgHandler)

VA(0x00557860, 0x70)
DC_ADDRESS(0x11ef60, 0x6c)
MAC_ADDRESS(0x21549c, 0xcc)
OD_ADDRESS(0x63c370, 0xa1)
DC_LOC(2840, 32)
CNetMsg* CNetMsgHandler::CheckHandleNet(bool inPopup,
                                        bool* msgReceived)
{
    if (msgReceived)
        *msgReceived = false;
    m_inPopup = inPopup;
    if (m_pAbortPopupMsg) {
        if (m_inPopup) {
            // Retail bug: the only unguarded msgReceived store.
            *msgReceived = true;
            return NULL;
        }
        CNetMsg* abortMsg = m_pAbortPopupMsg;
        m_pAbortPopupMsg = NULL;
        return HandleNetMsg(abortMsg);
    }
    CNetMsg* netMsg = GetRemoteData(true, NULL);
    if (netMsg == NULL)
        return NULL;
    if (msgReceived)
        *msgReceived = true;
    return HandleNetMsg(netMsg);
}

VA(0x005578d0, 0x30)  // anchor-vtable: slot 0 chain of 0x640f14; Complete-only
OD_ADDRESS(0x63c440, 0x42)
CNetMsgHandler::~CNetMsgHandler()
{
    if (pDPlay && pDPlay->GetNetMsgHandler() == this)
        pDPlay->SetNetMsgHandler(NULL);
}

// Out of line here, between the destructor and SetAbortPopupMsg, where
// retail (0x557900), SoD 3.1's /Od object (0x63c4a0) and Mac (0x2155ec)
// all have it; Dreamcast's older remote.h defined it in the class (line
// 629). Retail's body is its own fold group with the out-of-line
// t_start_spell_bonus/t_start_artifact_bonus::get_bonus_frame: an in-class
// definition would fold into the inline vector<widget*>::end (0x4e64f0),
// as LINK never folds an out-of-line COMDAT with an inline one.
VA(0x00557900, 0x4)
DC_ADDRESS(0x0201f8, 0xc)
MAC_ADDRESS(0x2155ec, 0x8)
DC_LOC(629, 1)  // remote.h
CNetMsg* CNetMsgHandler::GetAbortPopupMsg()
{
    return m_pAbortPopupMsg;
}

VA(0x00557910, 0xD)
DC_ADDRESS(0x11efcc, 0x4)
MAC_ADDRESS(0x2155f4, 0x8)
DC_LOC(2875, 4)  // DC stub
void CNetMsgHandler::SetAbortPopupMsg(CNetMsg* pNetMsg)
{
    m_pAbortPopupMsg = pNetMsg;
}

VA(0x00557920, 0x157)
DC_ADDRESS(0x11efd0, 0x8e)
MAC_ADDRESS(0x2155fc, 0xd0)
OD_ADDRESS(0x63c4f0, 0x9f)
DC_LOC(2882, 22)
CNetMsg* CNetMsgHandler::HandleNetMsg(CNetMsg* pNetMsg)
{
    switch (pNetMsg->m_subType) {
    case RS_SET_AS_HOST:
        if (m_inPopup) {
            m_pAbortPopupMsg = pNetMsg;
            return NULL;
        }
        HandleNewHost();
        break;

    case RS_SESSION_LOST:
        NormalDialog(
            (*GameText)[GENERAL_TEXT_CONNECTION_LOST],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        ShutDown(NULL);
        break;
    }

    if (pNetMsg)
        DestroyMsg(pNetMsg);
    return NULL;
}

// Retail initializer 0x5522b0 leaves nextWarning untouched, as does DC.
DC_ADDRESS(0x11f060, 0xe)
MAC_ADDRESS(0x2156cc, 0x18)
DC_LOC(2912, 6)
CTurnDuration::CTurnDuration()
{
    m_lastWarned = 0;
    m_currDuration = 0;
    m_turnStartTime = 0;
    m_pauseTime = 0;
}

VA(0x00557a80, 0x15)
DC_ADDRESS(0x11f070, 0x1e)
MAC_ADDRESS(0x2156e4, 0x28)
OD_ADDRESS(0x63c610, 0x32)
DC_LOC(2920, 6)
bool CTurnDuration::IsOn()
{
    // DC remote.cpp:2921/2922 and 2925 retain two separate early-outs.
    if (m_currDuration == 0)
        return false;
    if (gbInCampaign)
        return false;
    return true;
}

VA(0x00557aa0, 0x4D)
DC_ADDRESS(0x11f090, 0x78)
MAC_ADDRESS(0x21570c, 0xac)
OD_ADDRESS(0x63c650, 0x7c)
DC_LOC(2931, 13)
bool CTurnDuration::IsExpired()
{
    if (gpCurPlayer && !gpCurPlayer->IsLocalHuman())
        return false;
    if (!IsOn())
        return false;
    if (m_pauseTime > 0)
        return false;
    if (m_turnStartTime > 0
            && GameTime::ElapsedSince(m_turnStartTime) > m_currDuration)
        return true;
    return false;
}

// DC lines 2951 and 2964 call IsOn and GameTime::ElapsedSince.
// Three spellings look odd and are retail's:
// `((m_currDuration >> 1) << 1) > 120000` rather than
// `(m_currDuration / 2) * 2`; m_lastWarned is read into a local between the
// two GameTime::Get() calls; and the last arm assigns 1000 in the THEN arm
// and 0 in the ELSE. The two Get() calls really are two calls.
VA(0x00557af0, 0x208)
DC_ADDRESS(0x11f108, 0x1f4)
MAC_ADDRESS(0x2157b8, 0x284)  // anchor-global
OD_ADDRESS(0x63c6f0, 0x23f)
DC_LOC(2950, 68)
void CTurnDuration::CheckForWarning()
{
    if (!IsOn() || !m_nextWarning || !m_turnStartTime || !m_lastWarned)
        return;
    if (!gpCurPlayer || !gpCurPlayer->IsLocalHuman())
        return;
    if (m_pauseTime > 0)
        return;

    unsigned long currTime = GameTime::Get();
    if (GameTime::ElapsedSince(m_lastWarned) >= m_nextWarning) {
        long timeLeft = m_turnStartTime + m_currDuration - currTime;
        if (timeLeft < 0) {
            m_nextWarning = 0;
            return;
        }

        if (timeLeft > 60000) {
            float minutes = timeLeft / 60000.0f;
            if (minutes >= 0.8 && minutes <= 1.2)
                chatMan.TurnDurationMsg((*GameText)[GENERAL_TEXT_TURN_ONE_MINUTE_REMAINING]);
            else
                chatMan.TurnDurationMsg((*GameText)[GENERAL_TEXT_TURN_MINUTES_REMAINING_FORMAT], minutes);
        } else {
            // A 29-second remainder is announced as the 30-second mark.
            int seconds = timeLeft / 1000;
            if (seconds == 29)
                seconds = 30;
            if (seconds == 1)
                chatMan.TurnDurationMsg((*GameText)[GENERAL_TEXT_TURN_ONE_SECOND_REMAINING]);
            else
                chatMan.TurnDurationMsg((*GameText)[GENERAL_TEXT_TURN_SECONDS_REMAINING_FORMAT], seconds);
        }

        m_lastWarned = currTime;
        if (timeLeft > m_currDuration / 2 && m_currDuration / 2 > 60000)
            m_nextWarning = m_currDuration / 2;
        else if (timeLeft > 60000)
            m_nextWarning = m_turnStartTime + m_currDuration - 60000 - currTime;
        else if (timeLeft > 10000)
            m_nextWarning = m_turnStartTime + m_currDuration - 10000 - currTime;
        else if (timeLeft >= 2000)
            m_nextWarning = 1000;
        else
            m_nextWarning = 0;
    }
}

VA(0x00557d00, 0x55)
DC_ADDRESS(0x11f2fc, 0xa0)
MAC_ADDRESS(0x215a3c, 0x9c)
OD_ADDRESS(0x63c9c0, 0x62)
DC_LOC(3020, 12)
bool CTurnDuration::IsClose(unsigned long howClose)
{
    if (!IsOn())
        return false;
    if (m_turnStartTime == 0)
        return false;
    if (m_pauseTime != 0)
        return false;
    if (GameTime::Get() + howClose > m_turnStartTime + m_currDuration)
        return true;
    return false;
}

VA(0x00557d60, 0xB)
DC_ADDRESS(0x11f39c, 0xa)
MAC_ADDRESS(0x215ad8, 0x14)
OD_ADDRESS(0x63ca40, 0x30)
DC_LOC(3037, 4)
void CTurnDuration::Clear()
{
    m_turnStartTime = 0;
    m_lastWarned = 0;
    m_nextWarning = 0;
}

VA(0x00557d70, 0x14)
DC_ADDRESS(0x11f3a8, 0x8)
MAC_ADDRESS(0x215aec, 0x10)
OD_ADDRESS(0x63ca80, 0x28)
DC_LOC(3044, 3)
void CTurnDuration::SetDuration(unsigned long ms)
{
    m_turnStartTime = 0;
    m_currDuration = ms;
}

VA(0x00557d90, 0x3D)
DC_ADDRESS(0x11f3b0, 0x3a)
MAC_ADDRESS(0x215afc, 0x6c)
OD_ADDRESS(0x63cac0, 0x71)
DC_LOC(3050, 18)
void CTurnDuration::Start()
{
    if (!IsOn())
        return;
    m_turnStartTime = GameTime::Get();
    m_lastWarned = m_turnStartTime;
    m_nextWarning = 0;
    if (m_currDuration > 60000)
        m_nextWarning = m_currDuration / 4;
    else
        m_nextWarning = m_currDuration / 2;
}

DC_ADDRESS(0x11f3ec, 0xe)
MAC_ADDRESS(0x215b68, 0x1c)
DC_LOC(3070, 3)
void CTurnDuration::AddTime(unsigned long howMuch)
{
    m_turnStartTime += howMuch;
    m_lastWarned += howMuch;
}

VA(0x00557dd0, 0x14)
DC_ADDRESS(0x11f3fc, 0x1e)
MAC_ADDRESS(0x215b84, 0x3c)
OD_ADDRESS(0x63cb90, 0x29)
DC_LOC(3076, 6)
void CTurnDuration::Pause()
{
    if (m_turnStartTime == 0)
        return;
    m_pauseTime = GameTime::Get();
}

VA(0x00557df0, 0x31)
DC_ADDRESS(0x11f41c, 0x2c)
MAC_ADDRESS(0x215bc0, 0x68)
OD_ADDRESS(0x63cbd0, 0x49)
DC_LOC(3084, 7)
void CTurnDuration::Resume()
{
    if (m_pauseTime == 0 || m_turnStartTime == 0)
        return;
    AddTime(GameTime::ElapsedSince(m_pauseTime));
    m_pauseTime = 0;
}

VA(0x00557e30, 0x7A)
DC_ADDRESS(0x11f448, 0x50)
MAC_ADDRESS(0x215c28, 0x6c)
OD_ADDRESS(0x63cc30, 0x7d)
DC_LOC(3095, 8)
CNetMsgHandlerPause::CNetMsgHandlerPause()
{
    if (pDPlay) {
        m_pNetMsgHandlerSave = pDPlay->GetNetMsgHandler();
        pDPlay->SetNetMsgHandler(this);
    }
}

VA_COMPGEN(0x00557eb0, 0x21, SCALAR_DELETING_DTOR, CNetMsgHandlerPause)
MAC_COMPGEN_ADDRESS(0x215c94, 0x78, SCALAR_DELETING_DTOR, CNetMsgHandlerPause)

// CAutoArray<CDPlayPlayer>'s two out-of-line destructors; remote.obj emits
// both the CDPlaySession and the CDPlayPlayer instantiation of each, so the
// claims name the instantiation. The element is settled by the vftable both
// bodies store (0x640f24, distinct from CDPlaySession's 0x6400d8 only in its
// deleting destructor); `CAutoArray<CDPlayPlayer> playerArray` at
// remote.cpp:2568 is the local whose teardown reaches it. The sibling row
// at 0x558350 is ~CHeroSessions in multiplayerwindow.cpp.
VA_COMPGEN(0x005583b0, 0x54, CLASS_DTOR, CDPlayPlayer_CAutoArray)

VA_COMPGEN(0x00558490, 0x6C, SCALAR_DELETING_DTOR, CDPlayPlayer_CAutoArray)

// deque<CNetMsg*>'s back-block allocator, the half of the pair army.obj's
// int deque needed the freeing side of.
VA_COMPGEN(0x00558500, 0x142, DEQUE_BUYBACK, CNetMsg)

VA(0x00557ee0, 0x91)
DC_ADDRESS(0x11f498, 0x38)
OD_ADDRESS(0x63cd60, 0x6c)
DC_LOC(3105, 6)
CNetMsgHandlerPause::~CNetMsgHandlerPause()
{
    if (pDPlay)
        pDPlay->SetNetMsgHandler(m_pNetMsgHandlerSave);
}

VA(0x00557f80, 0x31)
DC_ADDRESS(0x11f4d0, 0x16)
MAC_ADDRESS(0x215d0c, 0x34)
OD_ADDRESS(0x63cdf0, 0x28)
DC_LOC(3114, 4)
CHourGlass::CHourGlass(bool thread)
    : m_thread(thread)
{
    Start();
}

VA(0x00557fc0, 0x1A)
DC_ADDRESS(0x11f4e8, 0x10)
MAC_ADDRESS(0x215d40, 0x54)
OD_ADDRESS(0x63ce30, 0x1b)
DC_LOC(3120, 3)
CHourGlass::~CHourGlass()
{
    Stop();
}

// Start and Stop are inlined into their
// one caller each (the constructor and the destructor claimed above).
// Each arm ends in a mouse-thread call when the guard was built with a
// worker thread, and in a direct pointer store when it was not. Stop
// deliberately leaves m_thread armed, so an explicit Stop and the later
// destructor both stop the thread.
DC_ADDRESS(0x11f4f8, 0x2a)
MAC_ADDRESS(0x215d94, 0x44)
DC_LOC(3125, 7)
void CHourGlass::Stop()
{
    if (m_thread)
        StopMouseThread();
    else
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
}

DC_ADDRESS(0x11f524, 0x2a)
MAC_ADDRESS(0x215dd8, 0x44)
DC_LOC(3134, 6)
void CHourGlass::Start()
{
    if (m_thread)
        StartMouseThread();
    else
        gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
}

DC_ADDRESS(0x11f550, 0x94)
DC_LOC(3142, 13)
bool GetQueueSize(int toWho, unsigned long& numMsgs,
                  unsigned long& queueSize)
{
    if (!pDPlay)
        return false;
    unsigned long dpidTo = 0;
    if (toWho != NET_MESSAGE_RECIPIENT_ALL)
        dpidTo = gpGame->player[toWho].dpid;
    if (!pDPlay->GetSendQueueSize(gsThisNetPlayerInfo.dpid, dpidTo,
                                 numMsgs, queueSize))
        return false;
    return true;
}

// The 160-byte destructor releases this object's deque of message pointers.
VA_COMPGEN(0x00557fe0, 0xA0, DEQUE_DTOR, CNetMsg_ptr)

// Both vtables (0x6400d8 and 0x640f24) point to this Add in slot 1.
// The session and player specializations have identical bytes and relocations;
// the comparison target uses the session specialization as its representative.
template
VA(0x00558410, 0x7C)  // COMDAT pairing (ICF-folded CAutoArray<T>::Add)
bool CAutoArray<CDPlaySession>::Add(CDPlaySession* element);

// E:\gamedcs\remote.cpp:3125
// COMDAT pairing: deque<CNetMsg*>::push_back and its map-growth helper
// _Growmap. This object is the only one that instantiates the message queue.
VA_COMPGEN(0x00558080, 0x2CF, DEQUE_PUSH_BACK, CNetMsg_ptr)

VA_COMPGEN(0x00558650, 0x10, DEQUE_CONST_ITERATOR_CTOR, CNetMsg_ptr)

VA_COMPGEN(0x00558660, 0x6D, DEQUE_GROWMAP, CNetMsg_ptr)

VA_COMPGEN(0x005586d0, 0x24, DEQUE_CONST_ITERATOR_CTOR_NODE, CNetMsg_ptr)
