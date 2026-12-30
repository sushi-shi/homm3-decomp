#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>

#include "remote.h"

#include "advmgr.h"
#include "armygrp.h"
#include "csprite.h"
#include "cspriteframe.h"
#include "game.h"
#include "hdoptions.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "netgame.h"
#include "prefs.h"
#include "resourcemanager.h"
#include "sample.h"
#include "screengeometry.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "winmgr.h"

// GameMode holds the selected network protocol. The lobby can launch
// the game before a local player has joined a session.
u8 GameMode = MP_SINGLE;
CDPlayHeroes* pDPlay = NULL;
bool g_lobbyLaunched = false;
bool gbPlayerDrop = false;
bool g_weMoved = false;
i32 g_playerTurn = 0;

void StartMouseThread();
void StopMouseThread();

const i32 g_chatHistoryLines = 20;
const i32 g_chatLifetimeMs = 20000;

CChatManager chatMan(g_chatHistoryLines);

CLogFile logFile(
    "game.log");

CNetPlayerInfo gsThisNetPlayerInfo;
CTurnDuration g_turnDuration;

// Ignore another DirectPlay failure while reporting the first one.
// Both callers pass an error code, but this path queries the current
// DirectPlay error again.
void DPSD(i32 iDPErr, const char* cFile, i32 iLine)
{
    static bool __inside__ = false;

    if (__inside__)
        return;

    __inside__ = true;
    char cTemp[200];
    if (!pDPlay)
        strcpy(cTemp,
               "Initialization failed!");
    else
        pDPlay->GetErrorDesc(pDPlay->GetLastError(), cTemp);

    MessageBeep(0);
    MessageBeep(0);
    MessageBeep(0);
    sprintf(gText,
            "DirectPlay Error:\n\n'%s'\n\n  File:'%s'\n Line# %d",
            cTemp, cFile, iLine);
    ShutDown(gText);
    __inside__ = false;
}

i32 NetElapsedSince(u32 time)
{
    const i32 longestTime = 0x7fffffff;
    const i32 elapsed = GameTime::ElapsedSince(time);
    if (elapsed < 0 && gHDOptions.hdPlus)
        return longestTime;
    return elapsed;
}

i32 calc_crc_long(u8* buffer, i32 len)
{
    u32 seed = crc32(0, NULL, 0);
    seed = crc32(seed, buffer, len);
    return seed;
}

// The constructor leaves currMessageId untouched.
CDPlayHeroes::CDPlayHeroes()
{
    sLocalIPAddress[0] = 0;
    confirmId = 0;
    m_pNetMsgHandler = NULL;
}

CDPlayHeroes::~CDPlayHeroes()
{
    DestroyMsgQueue();
}

void CDPlayHeroes::DestroyMsgQueue()
{
    std::deque<CNetMsg*>::iterator it;
    while (!msgQueue.empty()) {
        it = msgQueue.begin();
        CNetMsg* netMsg = *it;
        DestroyMsg(netMsg);
        msgQueue.pop_front();
    }
}

bool CDPlayHeroes::SysMsgHost(DPMSG_GENERIC* pSysMsg,
                              DWORD toID)
{
    bool wasHost = IsHost();
    if (!CDPlay::SysMsgHost(pSysMsg, toID))
        return false;
    if (!wasHost)
        HandleHostXFer();
    return true;
}

bool CDPlayHeroes::SysMsgSessionLost(DPMSG_GENERIC* pSysMsg,
                                     DWORD toID)
{
    CSessionLostMsg sessionLost;
    QueueMsg(&sessionLost);
    return true;
}

bool CDPlayHeroes::SysMsgDestroyPlayerOrGroup(
    DPMSG_DESTROYPLAYERORGROUP* pSysMsg, DWORD toID)
{
    if (pSysMsg->dwPlayerType == DPPLAYERTYPE_PLAYER) {
        HandlePlayerDrop(pSysMsg->dpId);
        return true;
    }
    return CDPlay::SysMsgDestroyPlayerOrGroup(pSysMsg, toID);
}

bool CDPlayHeroes::SysMsgCreatePlayerOrGroup(
    DPMSG_CREATEPLAYERORGROUP* pSysMsg, DWORD toID)
{
    if (pSysMsg->dwPlayerType == DPPLAYERTYPE_PLAYER)
        HandleNewPlayer(pSysMsg->dpId, pSysMsg->dpnName.lpszShortNameA,
                        pSysMsg->lpData, pSysMsg->dwDataSize);
    return CDPlay::SysMsgCreatePlayerOrGroup(pSysMsg, toID);
}

// Drain the receive buffer until DirectPlay has no more messages.
// Ignore echoes from this player. DirectPlay handles its own events
// during Receive, leaving application messages for the game.
bool CDPlayHeroes::PollRemote()
{
    DWORD fromID;
    DWORD toID;

    while (1) {
        if (!Receive(&fromID, &toID, &dpMsg, DPRECEIVE_ALL)) {
            HRESULT err = GetLastError();
            switch (err) {
            case DPERR_NOMESSAGES:
                return true;
            default:
                char sErr[256];
                GetErrorDesc(GetLastError(), sErr);
                logFile.Log("DPlay Receive error [%s]", sErr);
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

bool gbFollowPlayerMode = true;

static const i32 g_playerActiveUpdateInterval = 600000;

// Respond to pings and drop notifications immediately, before
// queuing ordinary game messages.
bool CDPlayHeroes::HandleLowLevelMsg(CNetMsg* pNetMsg)
{
    switch (pNetMsg->m_subType) {
    case RS_PING:
        {
            CPingMsg* pingMsg = static_cast<CPingMsg*>(pNetMsg);
            CPingResponseMsg response(pingMsg->m_pingTime, RS_PING_RESPONSE);
            TransmitRemoteDataDPID(&response, pingMsg->m_dpidFrom, false, false);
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
            if (destroyMsg->m_dpid == gsThisNetPlayerInfo.dpid) {
                RemoteCleanup();
                NormalDialog((*GameText)[GENERAL_TEXT_CONNECTION_LOST],
                             NORMAL_DIALOG_DEFAULT);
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

// The caller can inspect a message without removing it. A compressed
// packet always decodes into a new buffer.
//
//     operation     queued packet       caller receives
//     peek          kept                borrowed pointer
//     peek, packed  kept                owned copy
//     take          removed             original packet
//     take, packed  removed and freed   owned copy
CNetMsg* CDPlayHeroes::GetRemoteData(bool removeFromQueue,
                                     bool* wasCompressed)
{
    if (wasCompressed)
        *wasCompressed = false;
    if (!gbRemoteOn)
        return NULL;
    if (msgQueue.empty())
        return NULL;

    std::deque<CNetMsg*>::iterator it;
    it = msgQueue.begin();
    CNetMsg* netMsg = *it;
    if (netMsg) {
        if (removeFromQueue)
            msgQueue.pop_front();

        if (netMsg->IsCompressed()) {
            CNetMsg* uncompressedMsg = UncompressMsg(netMsg);
            if (!uncompressedMsg) {
                // Retail bug: on a failed peek this frees the packet
                // while its pointer is still in the queue.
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

// All-player sends use the transport's broadcast ID. A directed send
// to an unoccupied slot reports success without sending.
bool CDPlayHeroes::TransmitRemoteData(CNetMsg* pMsg, i32 toWho,
                                      bool compressMsg, bool guaranteed)
{
    u32 dpidTo = NET_BROADCAST_DPID;
    if (toWho != NET_MESSAGE_RECIPIENT_ALL) {
        dpidTo = gpGame->player[toWho].dpid;
        if (!dpidTo)
            return true;
    }

    return TransmitRemoteDataDPID(
        pMsg, dpidTo, compressMsg, guaranteed);
}

// Compress the bytes after the fixed header. If the result would
// not save space, the sender still has the original packet.
CNetMsg* CDPlayHeroes::CompressMsg(CNetMsg* pNetMsg)
{
    u8* dest;
    u8* src;
    uLongf compressedSize =
        static_cast<uLongf>(pNetMsg->m_size * 1.2) + 12;
    dest = new u8[compressedSize];
    src = reinterpret_cast<u8*>(pNetMsg) + sizeof(CNetMsg);
    CNetMsg* compressedMsg = reinterpret_cast<CNetMsg*>(dest);
    *compressedMsg = *pNetMsg;
    dest += sizeof(CNetMsg);

    compressedSize -= sizeof(CNetMsg);
    i32 err = compress2(dest, &compressedSize, src,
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

CNetMsg* CDPlayHeroes::UncompressMsg(CNetMsg* pNetMsg)
{
    CNetMsg* result = NULL;
    u8* dest;
    u8* src;
    uLongf destSize = pNetMsg->m_UncompressedSize + sizeof(CNetMsg);
    dest = new u8[destSize];
    result = reinterpret_cast<CNetMsg*>(dest);
    *result = *pNetMsg;
    dest += sizeof(CNetMsg);
    destSize -= sizeof(CNetMsg);
    src = reinterpret_cast<u8*>(pNetMsg) + sizeof(CNetMsg);
    i32 err = uncompress(dest, &destSize, src,
                         pNetMsg->m_size - sizeof(CNetMsg));
    if (err != Z_OK) {
        DestroyMsg(result);
        return NULL;
    }
    result->m_size = destSize + sizeof(CNetMsg);
    return result;
}

// Stamp the sender before making the optional compressed copy.
bool CDPlayHeroes::TransmitRemoteDataDPID(CNetMsg* pMsg,
                                          u32 dpidTo,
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

// Retry up to five times after the first failed send. Accepting the
// retry prompt starts another batch. An invalid player is dropped and
// the send is considered handled.
bool CDPlayHeroes::SendIt(CNetMsg* pMsg, u32 dpidTo,
                          bool guaranteed)
{
    bool sent = false;

    i32 retries = 0;

    while (!sent && retries <= 5) {
        sent = Send(pMsg, pMsg->m_size, gsThisNetPlayerInfo.dpid,
                    dpidTo, guaranteed);
        if ((!sent
             && GetLastError() == DPERR_INVALIDPLAYER)
            || GetLastError() == DPERR_INVALIDPARAMS) {
            char sErr[256];
            GetErrorDesc(GetLastError(), sErr);
            logFile.Log("DPlay Send error [%s]",
                        sErr);
            logFile.Log("Sending to invalid player? [%d]",
                        dpidTo);
            if (GetLastError() == DPERR_INVALIDPLAYER) {
                DestroyPlayer(dpidTo);
                HandlePlayerDrop(dpidTo);
            }
            return true;
        }

        if (!sent) {
            char sErr[256];
            GetErrorDesc(GetLastError(), sErr);
            logFile.Log("DPlay Send error [%s]",
                        sErr);
            GameTime::Delay(200);
        }

        if (sent)
            return true;

        if (retries >= 5 && !sent) {
            NormalDialogTimeOut((*GameText)[GENERAL_TEXT_DIRECTPLAY_SEND_RETRY_PROMPT],
                                NORMAL_DIALOG_YESNO, DIALOG_TIMEOUT_MS);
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

void CDPlayHeroes::HandleHostXFer()
{
    CSetAsHostMsg setHost;
    QueueMsg(&setHost);
}

void CDPlayHeroes::HandlePlayerDrop(u32 dpid)
{
    logFile.Log("********Player dropped---->[%d]",
                dpid);
    CPlayerDropMsg drop(dpid);
    QueueMsg(&drop);
}

void CDPlayHeroes::HandleNewPlayer(u32, char*, void*, u32)
{
}

// The packet may be a temporary or part of the shared receive buffer.
// The queue owns a copy of the complete packet.
void CDPlayHeroes::QueueMsg(CNetMsg* pNetMsg)
{
    void* storage = new char[pNetMsg->m_size];
    memcpy(storage, pNetMsg, pNetMsg->m_size);
    CNetMsg* pNewMsg = static_cast<CNetMsg*>(storage);
    msgQueue.push_back(pNewMsg);
}

// Pass a pending popup message to the newly installed handler.
void CDPlayHeroes::SetNetMsgHandler(CNetMsgHandler* pNetMsgHandler)
{
    CNetMsgHandler* old = m_pNetMsgHandler;
    m_pNetMsgHandler = pNetMsgHandler;
    if (old && m_pNetMsgHandler)
        m_pNetMsgHandler->Copy(old);
}

CNetMsgHandler* CDPlayHeroes::GetNetMsgHandler()
{
    return m_pNetMsgHandler;
}

CChatManager::CChatManager(i32 maxChatLines)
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

CChatManager::~CChatManager()
{
    delete[] widgetText;
    delete[] msgArray;
}

void CChatManager::Init()
{
    g_chatSample = ResourceManager::GetSample(
        "chat.wav");
    g_playerDropSample = ResourceManager::GetSample(
        "playexit.wav");
    g_sysMsgSample = ResourceManager::GetSample(
        "sysmsg.wav");
    g_turnDurSample = ResourceManager::GetSample(
        "timeover.wav");
    g_playerEnterSample = ResourceManager::GetSample(
        "playcome.wav");
}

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

// Keep the view at the bottom if the newest line was visible.
// Otherwise keep its logical position as history advances.
//
//   Example with four messages in the 20-slot buffer
//
//      physical slot   18    19     0     1     2
//      logical row      0     1     2     3
//                       ^                 ^     ^
//                     currMsg          newest  next free
void CChatManager::AddChat(const char* cChatMsg, ...)
{
    char cOut[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(cOut, cChatMsg, args);
    va_end(args);

    const bool atNewestMessage = position == msgCount - 1;

    if (msgCount >= g_chatHistoryLines) {
        msgArray[currMsg].killTime = 0;
        currMsg = (currMsg + 1) % maxLines;
        --msgCount;
    }

    i32 msgNbr = GetNextFreeMsgNbr();
    // Retail bug: a line of 127 or more bytes can lack a terminator.
    // The constructor clears only the first byte of each text buffer.
    strncpy(msgArray[msgNbr].sText, cOut, CHAT_LINE_LIMIT);
#if HOMM3_FIX_BUGS
    msgArray[msgNbr].sText[CHAT_LINE_LIMIT] = '\0';
#endif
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

// In the last 59 seconds, suppress the text during a popup or while
// the adventure map is suspended. The warning sound still plays.
void __cdecl CChatManager::TurnDurationMsg(const char* cChatMsg, ...)
{
    char cOut[1024];
    char cOut2[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(cOut, cChatMsg, args);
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

    if (!g_turnDuration.IsClose(59000))
        canDisplay = true;
    if (canDisplay) {
        sprintf(
            cOut2,
            "%s%s",
            (*GameText)[GENERAL_TEXT_SYSTEM_CHAT_PREFIX],
            cOut);
        isSysMsg = true;
        AddChat(cOut2);
        isSysMsg = false;
    }

    PlayChatSound(g_turnDurSample);
}

void __cdecl CChatManager::SystemMsg(const char* cChatMsg, ...)
{
    char cOut[1024];
    char cOut2[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(cOut, cChatMsg, args);
    va_end(args);
    sprintf(
        cOut2,
        "%s%s",
        (*GameText)[GENERAL_TEXT_SYSTEM_CHAT_PREFIX],
        cOut);

    isSysMsg = true;
    AddChat(cOut2);
    isSysMsg = false;
    PlayChatSound(g_sysMsgSample);
}

void CChatManager::PlayerDropMsg(const char* cChatMsg, ...)
{
    char cOut[1024];
    char cOut2[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(cOut, cChatMsg, args);
    va_end(args);
    sprintf(
        cOut2,
        "%s%s",
        (*GameText)[GENERAL_TEXT_SYSTEM_CHAT_PREFIX],
        cOut);

    isSysMsg = true;
    AddChat(cOut2);
    PlayChatSound(g_playerDropSample);
    isSysMsg = false;
}

void __cdecl CChatManager::PlayerEnterMsg(const char* cChatMsg, ...)
{
    char cOut[1024];
    char cOut2[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(cOut, cChatMsg, args);
    va_end(args);
    sprintf(
        cOut2,
        "%s%s",
        (*GameText)[GENERAL_TEXT_SYSTEM_CHAT_PREFIX],
        cOut);

    isSysMsg = true;
    AddChat(cOut2);
    PlayChatSound(g_playerEnterSample);
    isSysMsg = false;
}

// Do not interrupt a chat sound already playing. Temporarily enable
// sound for the new alert, falling back to the ordinary chat sample.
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
    i32 soundWasEnabled = gpSoundManager->m_playSounds;
    gpSoundManager->m_playSounds = 1;
    m_chatMemSample = gpSoundManager->MemorySample(preferred);
    gpSoundManager->m_playSounds = soundWasEnabled;
}

void CChatManager::UpdateWidget(textWidget* widget, bool killOld, i32 numLines)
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

i32 CChatManager::GetNextFreeMsgNbr()
{
    return (currMsg + msgCount) % maxLines;
}

i32 CChatManager::GetNextMsgNbr(i32 msgNbr)
{
    return (msgNbr + 1) % maxLines;
}

bool CChatManager::HasOldChat()
{
    if (msgCount == 0)
        return false;
    return GameTime::ElapsedSince(msgArray[currMsg].killTime) > g_chatLifetimeMs;
}

// Remove at most one expired message per update. Extend the other
// expired chat lines by ten seconds, stopping at the first unexpired
// message or the newest line. System messages get no extra time.
void CChatManager::KillOldChat()
{
    chatKilled = false;
    if (msgCount == 0)
        return;
    u32 elapsed =
        GameTime::ElapsedSince(msgArray[currMsg].killTime);
    if (elapsed > g_chatLifetimeMs) {
        msgArray[currMsg].killTime = 0;
        currMsg = GetNextMsgNbr(currMsg);
        --msgCount;
        changed = true;
        chatKilled = true;

        i32 msgNbr = currMsg;
        i32 i = 0;
        while (i < msgCount - 1
               && GameTime::ElapsedSince(msgArray[msgNbr].killTime)
                      > g_chatLifetimeMs) {
            if (!msgArray[msgNbr].isSystem)
                msgArray[msgNbr].killTime += 10000;
            msgNbr = GetNextMsgNbr(msgNbr);
            i++;
        }
    }
    position = msgCount - 1;
}

// A new line starts aging when the widget first updates.
void CChatManager::UpdateNewChat()
{
    i32 msgNbr = currMsg;
    for (i32 i = 0; i < msgCount; ++i) {
        if (msgArray[msgNbr].killTime == 0)
            msgArray[msgNbr].killTime = GameTime::Get();
        msgNbr = GetNextMsgNbr(msgNbr);
    }
}

// A long message can wrap to several lines. Work backward from the
// selected message, then discard whole messages from the top until
// the text fits.
void CChatManager::UpdateWidgetText(i32 numLines, textWidget* widget)
{
    widgetText[0] = 0;
    if (msgCount == 0)
        return;
    if (position == -1)
        position = msgCount - 1;

    const i32 lastMsg = position;
    i32 firstMsg = lastMsg - numLines + 1;
    if (firstMsg < 0)
        firstMsg = 0;

    i32 msgNbr = (currMsg + firstMsg) % maxLines;
    i32 numLineArray[g_chatHistoryLines];
    i32 lineCount = 0;
    i32 totalLines = 0;
    for (i32 i = firstMsg; i <= lastMsg; i++) {
        numLineArray[lineCount] =
            widget->Font->LineLength(msgArray[msgNbr].sText, widget->width);
        msgNbr = GetNextMsgNbr(msgNbr);
        totalLines += numLineArray[lineCount];
        lineCount++;
    }

    i32 droppedLine = 0;
    while (totalLines > numLines) {
        totalLines -= numLineArray[droppedLine];
        firstMsg++;
        droppedLine++;
    }

    msgNbr = (currMsg + firstMsg) % maxLines;
    i32 msg = firstMsg;
    while (msg <= lastMsg) {
        strcat(widgetText, msgArray[msgNbr].sText);
        if (msg < lastMsg)
            strcat(widgetText, "\n");
        msg++;
        msgNbr = GetNextMsgNbr(msgNbr);
        if (msgNbr == currMsg)
            break;
    }
}

void CChatManager::PauseTimeOuts()
{
    pauseTime = GameTime::Get();
}

void CChatManager::ResumeTimeOuts()
{
    for (i32 i = 0; i < g_chatHistoryLines; i++) {
        if (msgArray[i].killTime > 0)
            msgArray[i].killTime += GameTime::ElapsedSince(pauseTime);
    }
    pauseTime = 0;
}

// Never called. Check whether the chat buffer contains any lines.
bool CChatManager::HasChat()
{
    if (msgCount > 0)
        return true;
    return false;
}

void CChatManager::ClearChat()
{
    msgCount = 0;
    changed = true;
    for (i32 i = 0; i < g_chatHistoryLines; i++)
        msgArray[i].killTime = 0;
}

// The requested size is not used. Both buffers take the size given to the
// constructor, which is the only caller and passes the same number. The
// global chat uses 20 lines.
void CChatManager::SetMaxLines(i32 maxChatLines)
{
    if (widgetText)
        delete[] widgetText;
    if (msgArray)
        delete[] msgArray;
#if HOMM3_FIX_BUGS
    // Each line needs one extra byte for a separator or the final NUL.
    widgetText = new char[maxLines * (CHAT_LINE_LIMIT + 1)];
#else
    widgetText = new char[maxLines * CHAT_LINE_LIMIT];
#endif
    msgArray = new CChatStr[maxLines];
    ClearChat();
}

void CChatManager::SetPosition(i32 newPos)
{
    if (newPos < 0)
        newPos = msgCount - 1;
    if (newPos >= msgCount)
        newPos = msgCount - 1;
    position = newPos;
    changed = true;
}

CChatEdit::CChatEdit(i32 textWidgetX, i32 textWidgetY, i32 textWidgetWidth, i32 textWidgetHeight, i32 textStringSize, const char* textString,
    const char* textFontName, i32 colorIndex, font::EJustify justification,
    const char* backgroundIconName, i32 backgroundFrame, i32 textWidgetId, i32 textWidgetStyle,
    i32 iReadType, i32 textInsetX, i32 textInsetY)
    : textEntryWidget(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight, textStringSize, textString, textFontName,
          colorIndex, justification, backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle,
          iReadType, textInsetX, textInsetY)
{
}

void CChatEdit::UpdateScreen()
{
    Draw();
    gpWindowManager->UpdateScreen(
        parentWindow->x + x, parentWindow->y + y, width, height);
}

i32 CChatEdit::OnKeyPress(message& msg)
{
    char key = GetCharPressed(msg);
    switch (key) {
        case KEYCODE_ENTER:
            return OnEnter(msg);
        case KEYCODE_ESCAPE:
            return OnEscape(msg);
        case KEYCODE_F1:
        case KEYCODE_F2:
        case KEYCODE_F3:
        case KEYCODE_F4:
        case KEYCODE_F5:
        case KEYCODE_F6:
        case KEYCODE_F7:
        case KEYCODE_F8:
            return OnFunctionKey(msg, key - KEYCODE_F1);
    }

    i32 result = textEntryWidget::OnKeyPress(msg);
    UpdateScreen();
    return result;
}

i32 CChatEdit::OnFunctionKey(message msg, i32 toWho)
{
    if (Text.length() > 0)
        SendChat(GetText(), toWho);
    SetupDisplayString(
        "", 0);
    UpdateScreen();
    return 1;
}

i32 CChatEdit::OnEnter(message msg)
{
    if (Text.length() > 0)
        SendChat(GetText(), NET_MESSAGE_RECIPIENT_ALL);
    SetupDisplayString(
        "", 0);
    UpdateScreen();
    return 1;
}

i32 CChatEdit::OnEscape(message msg)
{
    SetupDisplayString(
        "", 0);
    UpdateScreen();
    return 1;
}

bool CChatEdit::IsOpen()
{
    if (Text.length() > 0)
        return true;
    return false;
}

bool CChatEdit::IgnoreKey(message& msg)
{
    return false;
}

// A click gave a closed chat line the focus without opening it: it took
// the keys and typed none of them until Tab opened it. The HD edition
// ignores the click.
i32 CGameChatEdit::Main(message& msg)
{
    if (gHDOptions.active && msg.id == MESSAGE_LEFT_BUTTON_DOWN && !activated
        && !is_asleep()) {
        const i32 hitX = msg.codeX - parentWindow->x;
        const i32 hitY = msg.codeY - parentWindow->y;
        if (hitX >= x && hitY >= y && hitX < x + width && hitY < y + height)
            return MESSAGE_DISPATCH_CONSUME;
    }
    return CChatEdit::Main(msg);
}

// Retail bug: this wrapper ignores wasCompressed. A caller peeking
// at compressed data cannot tell that it received a separate copy.
CNetMsg* GetRemoteData(bool bRemoveFromBuffer,
                       bool* wasCompressed)
{
    return pDPlay->GetRemoteData(bRemoveFromBuffer, NULL);
}

bool InitRemote(eNetGameType iMPType, const char* sUserName)
{
    GameMode = static_cast<u8>(iMPType);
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

void RemoteCleanup()
{
    GameMode = MP_SINGLE;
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

i32 TransmitRemoteDataDPID(CNetMsg* pMsg, u32 dpidTo,
                           bool compressMsg, bool guaranteed)
{
    if (!gbRemoteOn || !pDPlay)
        return 0;
    return pDPlay->TransmitRemoteDataDPID(
        pMsg, dpidTo, compressMsg, guaranteed);
}

i32 TransmitRemoteData(CNetMsg* pMsg, i32 toWho,
                       bool compressMsg, bool guaranteed)
{
    if (!gbRemoteOn || !pDPlay)
        return 0;
    return pDPlay->TransmitRemoteData(
        pMsg, toWho, compressMsg, guaranteed);
}

// During a local human turn, broadcast an activity update after each
// ten-minute interval. Other turns reset the timer.
void PollRemote()
{
    static u32 lastActiveUpdate = 0;
    if (gbGameOver)
        return;

    if (gbRemoteOn && pDPlay) {
        if (gpCurPlayer && gpCurPlayer->IsLocalHuman()) {
            if (lastActiveUpdate == 0) {
                lastActiveUpdate = GameTime::Get();
            } else if (GameTime::ElapsedSince(lastActiveUpdate)
                       > g_playerActiveUpdateInterval) {
                lastActiveUpdate = GameTime::Get();
                CPlayerActiveMsg active;
                TransmitRemoteData(&active,
                                   NET_MESSAGE_RECIPIENT_ALL, false, false);
            }
        } else {
            lastActiveUpdate = 0;
        }

        pDPlay->PollRemote();
    }
}

// A whisper includes the recipient's name in the local echo. Only
// the whisper marker and the message text go over the network.
void SendChat(const char* cChat, i32 toWho)
{
    if (stricmp(cChat,
                 (*GameText)[GENERAL_TEXT_CHAT_PING_COMMAND]) == 0) {
        if (toWho == NET_MESSAGE_RECIPIENT_ALL) {
            chatMan.SystemMsg((*GameText)[GENERAL_TEXT_CHAT_PING_ALL]);
        } else {
            chatMan.SystemMsg((*GameText)[GENERAL_TEXT_CHAT_PING_PLAYER_FORMAT],
                gpGame->GetPlayerName(toWho));
        }

        CPingMsg ping(GameTime::Get(), RS_PING);
        TransmitRemoteData(&ping, toWho, false, false);
        return;
    }

    char sFullMsg[254];

    if (toWho != NET_MESSAGE_RECIPIENT_ALL) {
        playerData* recipient = &gpGame->player[toWho];
        const char* recipientName = recipient->cName;
        if (!recipient->IsHuman())
            recipientName = "???";

        chatMan.AddChat(
            "%s: (%s:%s) %s",
            gpGame->GetPlayerName(gpGame->GetLocalPlayerGamePos()),
            (*GameText)[GENERAL_TEXT_CHAT_WHISPER_TO_LINE_TAG],
            recipientName,
            cChat);
        sprintf(
            sFullMsg,
            "(%s) %s",
            (*GameText)[GENERAL_TEXT_CHAT_WHISPER_WIRE_TAG],
            cChat);
        cChat = sFullMsg;
    } else {
        chatMan.AddChat(
            "%s: %s",
            gpGame->GetPlayerName(gpGame->GetLocalPlayerGamePos()),
            cChat);
    }

    CChatMsg msg(cChat);
    TransmitRemoteData(&msg, toWho, false, false);
}

void ReceiveChat(char* cChat, i32 fromWho)
{
    chatMan.AddChat("%s: %s",
        gpGame->GetPlayerName(fromWho), cChat);
}

CAnimatedDlg::CAnimatedDlg()
    : CTextDialog(SAVEBACK | DROP_SHADOW)
{
    m_pSprite = NULL;
    m_spriteFrame = 0;
    m_lastTick = 0;
    m_palUpdated = false;
}

CAnimatedDlg::~CAnimatedDlg()
{
    if (m_pSprite)
        ResourceManager::Dispose(m_pSprite);
}

bool CAnimatedDlg::Setup(
    const char* cText, font* pFont, const char* sSprite, i32 seq)
{
    m_sSprite = sSprite;
    m_seq = seq;
    bool result = CTextDialog::Setup(cText, pFont);
    return result;
}

// Measure the union of the cropped frames in pixels. The first
// frame's cropped corner is (0,0). A later frame can start above
// or to the left of it.
//
//       minX     0                        spanWidth
//         |      |                            |
//   minY  +-------------------+               |
//         |   later frame     |               |
//      0  |      +------------+---------------+
//         |      |            |               |
//         +------+------------+  first frame  |
//                |                            |
//                +----------------------------+  spanHeight
//
// The dialog offsets the draw origin by -minY to fit the highest
// frame below the text. DrawSprite applies each crop displacement.
void CAnimatedDlg::CalcSpriteDimensions(
    CSprite* pSprite, i32& maxWidth, i32& maxHeight, i32& minY)
{
    i32 minX = 999;
    i32 spanWidth = 0;
    i32 spanHeight = 0;
    minY = 999;

    i32 numFrames = pSprite->GetNumFrames(m_seq);
    i32 s0x = pSprite->GetCroppedX(m_seq, 0);
    i32 s0y = pSprite->GetCroppedY(m_seq, 0);

    i32 sx;
    i32 sy;
    i32 sw;
    i32 sh;
    i32 dx;
    i32 dy;
    for (i32 i = 0; i < numFrames; ++i) {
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

void CAnimatedDlg::CalcDimensions(
    const char* cText, font* pFont, i32& winX, i32& winY,
    i32& winWidth, i32& winHeight)
{
    CTextDialog::CalcDimensions(
        cText, pFont, winX, winY, winWidth, winHeight);

    m_pSprite = ResourceManager::GetSprite(m_sSprite);
    i32 spW;
    i32 spH;
    i32 minY;
    CalcSpriteDimensions(m_pSprite, spW, spH, minY);

    if (spW > winWidth) {
        winWidth = spW + 40;
        winX = (gScreen.width - winWidth) / 2;
    }
    winHeight += 20;
    m_spriteX = (winWidth - spW) / 2;
    m_spriteY = winHeight - minY;
    winHeight = m_spriteY + spH + 20;
    winX = (gScreen.width - winWidth) / 2;
    winY = (gScreen.height - winHeight) / 2;
}

void CAnimatedDlg::DrawSprite()
{
    i32 s0x = m_pSprite->GetCroppedX(m_seq, 0);
    i32 s0y = m_pSprite->GetCroppedY(m_seq, 0);
    i32 sx = m_pSprite->GetCroppedX(m_seq, m_spriteFrame);
    i32 sy = m_pSprite->GetCroppedY(m_seq, m_spriteFrame);
    i32 sw = m_pSprite->GetCroppedWidth(m_seq, m_spriteFrame);
    i32 sh = m_pSprite->GetCroppedHeight(m_seq, m_spriteFrame);
    i32 dx = m_spriteX + x + (sx - s0x);
    i32 dy = m_spriteY + y + (sy - s0y);
    m_pSprite->DrawCreature(
        m_seq, m_spriteFrame, sx, sy, sw, sh,
        gpWindowManager->screenBitmap, dx, dy, false, 0);
}

i32 CAnimatedDlg::handle_message(message& msg)
{
    TickAnimation();
    return 0;
}

void CAnimatedDlg::TickAnimation()
{
    const i32 frameTime = 200;
    u32 currentTime = GameTime::Get();
    if (NetElapsedSince(m_lastTick) < frameTime)
        return;
    m_spriteFrame = (m_spriteFrame + 1) % m_pSprite->GetNumFrames(m_seq);
    m_lastTick = currentTime;
    DrawWindow(false);
    gpWindowManager->UpdateScreen(x, y, width, height);
}

// Apply the local player's colors once, then draw the window twice
// before adding the sprite.
void CAnimatedDlg::DrawWindow(bool update, i32 iLowID, i32 iHighIDtrue)
{
    if (!m_palUpdated) {
        playerData* thisPlayer = gpGame->GetLocalPlayer();
        if (thisPlayer) {
            for (i32 id = beginID; id <= endID; ++id)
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

// Wait for every human seat. Each guest repeats its ready message
// until the host announces that everyone is ready.
class CWaitForReadyPlayersDlg : public CAnimatedDlg {
public:
    u32 startTime;
    u32 lastMsg;
    CNetMsgHandlerPause m_netMsgHandler;

    CWaitForReadyPlayersDlg()
    {
        memset(playerReady, 0, sizeof(playerReady));
        playerReady[giThisGamePos] = 1;
        startTime = 0;
        lastMsg = 0;
    }

    // The walking animation uses the original eight towns' creatures.
    // Devil and Arch Devil are excluded from this sequence.
    void Wait()
    {
        startTime = GameTime::Get();
        SRand(startTime);

        i32 creature = SRandom(eCreaturePikeman, eCreatureChaosHydra);
        while (creature == eCreatureArchDevil || creature == eCreatureDevil)
            creature = SRandom(eCreaturePikeman, eCreatureChaosHydra);

        Setup((*GameText)[GENERAL_TEXT_WAIT_FOR_READY_PLAYERS], medFont,
              akCreatureTypeTraits[creature].m_sprite_name, cs_walk);
        DoModal(false);

        if (pDPlay->IsHost()) {
            CAllReadyToPlayMsg allReady;
            TransmitRemoteData(&allReady, NET_MESSAGE_RECIPIENT_ALL, false, true);
        }
    }

    virtual i32 handle_message(message& msg)
    {
        CAnimatedDlg::handle_message(msg);
        PollSound();

        const i32 announceInterval = 1000;
        const i32 readingDelay = 3000;
        if (NetElapsedSince(lastMsg) > announceInterval) {
            if (!pDPlay->IsHost()) {
                CReadyToPlayMsg ready;
                TransmitRemoteData(&ready,
                                   NET_MESSAGE_RECIPIENT_ALL, false, true);
                lastMsg = GameTime::Get();
            }
        }

        // Guests can announce readiness immediately, but the modal
        // leaves incoming messages queued for the first three seconds.
        if (NetElapsedSince(startTime) < readingDelay)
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
                    NormalDialog((*GameText)[GENERAL_TEXT_CONNECTION_LOST],
                                 NORMAL_DIALOG_DEFAULT);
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
                default:
                    // Other messages do not change the ready state.
                    break;
            }
        }
        return 0;
    }

    bool AllPlayersReady()
    {
        for (i32 i = 0; i < kNumPlayers; ++i) {
            if (gpGame->IsHuman(i) && !playerReady[i])
                return false;
        }
        return true;
    }

protected:
    u8 playerReady[kNumPlayers];

    i32 OnPlayerDrop(CNetMsg* pNetMsg, message& msg)
    {
        i32 gamePos = gpGame->GetGamePosFromDPID(pNetMsg->m_dpidFrom);
        if (gamePos != -1)
            gpGame->player[gamePos].ClearNetInfo();
        if (AllPlayersReady())
            return ExitDialog(msg);
        return 0;
    }
};

// With no other human players, skip the modal altogether.
void WaitForReadyToPlayMsg()
{
    CWaitForReadyPlayersDlg dlg;
    if (dlg.AllPlayersReady()) {
        return;
    }
    dlg.Wait();
}

bool CreateDPlayObject()
{
    if (pDPlay)
        return true;

    // Retail bug: if Init fails, the cached pointer makes a later
    // call report success until cleanup removes the object.
    pDPlay = new CDPlayHeroes;
    if (!pDPlay->Init())
        return false;

    pDPlay->SetGuid(GUID_Heroes3);
    logFile.Log("DPlay initialized");
    return true;
}

// The DirectPlay error dialog prints the source file and line.
#line 1862
bool InitConnection(char* IpAddressOrPhoneNbr,
                    _DPCOMPORTADDRESS* comportInfo)
{
    if (!CreateDPlayObject()) {
        DPSD(pDPlay->GetLastError(),
             __FILE__, __LINE__);
        return false;
    }

    CDPlayConnection* connection = NULL;
    switch (iMPNetProtocol) {
        case MP_TCP: {
            // DirectPlay includes the terminating NUL even for an empty address.
            char emptyAddress[] = "";
            connection = pDPlay->CreateTCPIPConnection(
                IpAddressOrPhoneNbr ? IpAddressOrPhoneNbr : emptyAddress,
                "TCP/IP Connection", NULL);
            break;
        }
        case MP_IPX:
            connection = pDPlay->CreateIPXConnection("IPX Connection", NULL);
            break;
        case MP_MODEM:
            connection = pDPlay->CreateModemConnection(
                "Modem Connection", IpAddressOrPhoneNbr, NULL);
            break;
        case MP_SERIAL:
            connection = pDPlay->CreateSerialConnection(
                "Serial Connection",
                comportInfo);
            break;
        case MP_SINGLE:
        case MP_HOTSEAT:
            break;
    }
    if (!connection) {
        DPSD(pDPlay->GetLastError(),
             __FILE__, __LINE__);
        return false;
    }

    if (!pDPlay->InitConnection(connection)) {
        delete connection;
        return false;
    }

    delete connection;
    return true;
}

void DestroyMsg(CNetMsg* pNetMsg)
{
    delete pNetMsg;
}

// Register the game with DirectPlay if it has no application key.
static const char cDPLAY_REGISTRY_KEY[] =
    "SOFTWARE\\Microsoft\\DirectPlay\\Applications\\Heroes of Might and Magic III";
static const char g_icdName[] = "Heroes3.icd";
static const char cEXECUTABLE_NAME[] = "Heroes3.exe";

bool TestIfLobbyLaunched()
{
    HKEY myKey;
    const char* appNameStart;
    char szAppName[256];
    char szFile[256];
    char szCmd[256];
    char executableName[256];

    if (gbMPlayer)
        return true;
    if (!CreateDPlayObject())
        return false;
    if (!pDPlay)
        return false;

    // With its preferences in the HD settings file the game leaves the
    // registry alone and does not register itself for lobby launching.
    if (!gHDOptions.PreferencesInSettingsFile()) {
        if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, cDPLAY_REGISTRY_KEY, 0, KEY_READ,
                         &myKey)
            == ERROR_SUCCESS) {
            RegCloseKey(myKey);
        } else {
            appNameStart = strrchr(cDPLAY_REGISTRY_KEY, '\\') + 1;
            strcpy(szAppName, appNameStart);
            strcpy(szFile, g_icdName);
            szCmd[0] = '\0';
            strcpy(executableName, cEXECUTABLE_NAME);

            pDPlay->RegisterApp(
                szAppName, szFile, szCmd, GUID_Heroes3,
                executableName[0] ? executableName : NULL);
        }
    }
    return pDPlay->TestLobbied();
}

// MPlayer hosts create a session that can migrate to another player.
// Guests try up to three times to find a session at the supplied IP
// address and join the first one they find.
bool HandleMPlayerLaunch()
{
    logFile.Log("Detected MPlayer launch.");

    giNumHumanPlayers = 1;
    iMPNetProtocol = MP_TCP;
    iMPBaseType = MP_BASE_NETWORK;

    if (gbMPlayerHost) {
        logFile.Log("We are the MPlayer host.");
        if (!InitConnection(NULL, NULL))
            return false;
        char sessionName[] = "MPlayer Session";
        if (!pDPlay->HostSession(sessionName,
                DPSESSION_MIGRATEHOST, kNumPlayers, NULL))
            return false;
    } else {
        logFile.Log("We are a MPlayer client. Host IP=%s",
                    gcTCPAddress);
        if (!InitConnection(gcTCPAddress, NULL))
            return false;

        bool connected = false;
        CAutoArray<CDPlaySession> sessions;
        for (i32 attempt = 0; attempt < 3; ++attempt) {
            if (pDPlay->EnumSessions(&sessions, 0, DPENUMSESSIONS_ALL)) {
                if (sessions.GetCount() > 0) {
                    CDPlaySession* session = sessions.Get(0);
                    if (!pDPlay->JoinSession(&session->guidInstance, NULL)) {
                        sessions.Destroy(true);
                        return false;
                    }
                    connected = true;
                    break;
                }
            }
            Sleep(1000);
        }
        sessions.Destroy(true);

        if (!connected) {
            NormalDialog((*GameText)[GENERAL_TEXT_HOST_CONNECT_FAILED],
                         NORMAL_DIALOG_DEFAULT);
            RemoteCleanup();
            return false;
        }
    }

    if (!InitRemote(MP_TCP, gConfig.cNetName))
        return false;

    t_install_level installLevel = g_installedGameContext;
    gsThisNetPlayerInfo.dpid = pDPlay->CreatePlayer(
        gConfig.cNetName, &installLevel, sizeof(installLevel), NULL);
    if (!gsThisNetPlayerInfo.dpid)
        return false;

    gsThisNetPlayerInfo.m_installLevel = installLevel;
    logFile.Log("Successful MPlayer connection.");
    strcpy(gsThisNetPlayerInfo.sName,
           gConfig.cNetName);
    return true;
}

// A DirectPlay lobby supplies the session settings and the player's
// short name. MPlayer handles the connection separately.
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

    logFile.Log("Getting connection settings...");
    DPLCONNECTION* connection =
        pDPlay->GetConnectionSettings(0, NULL);
    if (!connection)
        return false;

    if (connection->dwFlags & DPLCONNECTION_CREATESESSION) {
        connection->lpSessionDesc->dwFlags |=
            DPSESSION_MIGRATEHOST | DPSESSION_KEEPALIVE;
        logFile.Log("We are the host....");
    } else {
        logFile.Log("We are a guest....");
    }
    logFile.Log("CDPlayLobby::Connect - MaxPlayers: %d",
                connection->lpSessionDesc->dwMaxPlayers);
    logFile.Log("CDPlayLobby::Connect - CurrentPlayers: %d",
                connection->lpSessionDesc->dwCurrentPlayers);

    if (!pDPlay->SetConnectionSettings(0, connection)) {
        logFile.Log("Error setting connection settings!");
        delete connection;
        return false;
    }

    CHourGlass hourGlass(true);
    logFile.Log("Attempting connect...");
    if (!pDPlay->Connect()) {
        logFile.Log("Error connecting to lobby session!");
        char sDesc[256];
        pDPlay->GetErrorDesc(pDPlay->GetLastError(), sDesc);
        logFile.Log("Last error=[%s]", sDesc);
        delete connection;
        return false;
    }

    logFile.Log("Successful connect!");
#if HOMM3_FIX_BUGS
    const i32 nameLength = kMaxPlayerNameLength;
#else
    // Retail bug: the lobby copied one more character than the name
    // limit, then wrote the terminator past its field in gConfig.
    const i32 nameLength = kNetworkNameBytes;
#endif
    strncpy(gConfig.cNetName, connection->lpPlayerName->lpszShortNameA, nameLength);
    gConfig.cNetName[nameLength] = '\0';
    delete connection;
    logFile.Log("Username=[%s]",
                gConfig.cNetName);

    giNumHumanPlayers = 1;
    iMPNetProtocol = MP_TCP;
    iMPBaseType = MP_BASE_NETWORK;
    if (!InitRemote(MP_TCP, gConfig.cNetName))
        return false;
    t_install_level installLevel = g_installedGameContext;
    gsThisNetPlayerInfo.dpid = pDPlay->CreatePlayer(
        gConfig.cNetName, &installLevel, sizeof(installLevel), NULL);
    if (!gsThisNetPlayerInfo.dpid)
        return false;
    gsThisNetPlayerInfo.m_installLevel = installLevel;
    return true;
}

i32 GetPlayerPos(u32 dpid)
{
    for (i32 i = 0; i < kNumPlayers; ++i) {
        if (gpGame->player[i].dpid == dpid)
            return i;
    }
    return -1;
}

// Search backward around the player slots. At least one human remains.
i32 GetPriorPlayer(i32 gamePos)
{
    do {
        --gamePos;
        if (gamePos < 0)
            gamePos = kNumPlayers - 1;
    } while (!gpGame->IsHuman(gamePos));
    return gamePos;
}

bool IsValidHuman(
    CAutoArray<CDPlayPlayer>& playerArray, u32 dpid)
{
    for (u32 i = 0; i < playerArray.GetCount(); ++i) {
        CDPlayPlayer* player = playerArray.Get(i);
        if (player->GetId() == dpid)
            return true;
    }
    return false;
}

void UpdateCurrentPlayers()
{
    CAutoArray<CDPlayPlayer> playerArray;
    pDPlay->EnumPlayers(&playerArray, NULL, 0);

    for (i32 i = 0; i < kNumPlayers; ++i) {
        // Leave connected players alone. Revert all other slots to
        // computer control.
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
    playerArray.Destroy(true);
}

// If the player on turn drops out, the previous human has the last
// usable turn save. The host either reloads it or asks that player
// to restore it.
void HandlePlayerDrop(u32 dpid)
{
    i32 playerPos = GetPlayerPos(dpid);
    if (playerPos == -1)
        return;

    logFile.Log("Handling player drop [%d]",
                dpid);
    chatMan.PlayerDropMsg(
                  (*GameText)[GENERAL_TEXT_PLAYER_DROPPED_FORMAT],
                  gpGame->player[playerPos].cName);
    UpdateCurrentPlayers();

    if (g_playerTurn == playerPos
        && !gpGame->playerDead[playerPos]) {
        giCurPlayer = GetPriorPlayer(g_playerTurn);
        g_playerTurn = giCurPlayer;

        if (pDPlay->IsHost()) {
            if (giCurPlayer == gpGame->GetLocalPlayerGamePos()) {
                logFile.Log("Host [%d] was last player... time to recover...",
                            gsThisNetPlayerInfo.dpid);
                OnPlayerDropUpdateMsg(dpid);
            } else {
                logFile.Log("%d was last player... time to recover...",
                            dpid);
                CPlayerDropUpdateMsg msg(dpid);
                TransmitRemoteData(
                    &msg, g_playerTurn, false, true);
            }
        }
    }
}

// The -1 marker means there is no particular dropped ID to clear.
void HandleNewHost()
{
    logFile.Log("HandleNewHost");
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

// Try the local outgoing save first, then the last incoming save.
// Rebuild both the current and watched player from the local seat.
void OnPlayerDropUpdateMsg(u32 dpid)
{
    logFile.Log("OnPlayerDropUpdateMsg (%d)",
                dpid);

    gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
    CTextDialog dlg(heroWindow::SAVEBACK | heroWindow::DROP_SHADOW);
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

    i32 playerPos = gpGame->GetGamePosFromDPID(dpid);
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

void HandlePlayerDead(i32 deadGuy, bool showMsg)
{
    gpGame->playerDead[deadGuy] = 1;

    if (deadGuy == giThisGamePos) {
        RemoteCleanup();

        if (showMsg) {
            strcpy(gText, (*GameText)[GENERAL_TEXT_LOCAL_PLAYER_DEFEATED]);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }

        gbGameOver = 1;
        giEndSequence = 0;
    } else {
        if (!gbGoSolo && showMsg) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_PLAYER_DEFEATED_FORMAT],
                    gpGame->GetPlayerName(deadGuy));
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                         RES_COLOR, deadGuy, const_no_resource, -1,
                         NORMAL_DIALOG_NO_SPECIAL, PLAYER_DEFEATED_TIMEOUT_MS);
        }

        if (deadGuy == g_playerTurn) {
            giCurPlayer = GetNextHumanPlayer(deadGuy);
            gpCurPlayer = &gpGame->player[giCurPlayer];
            g_playerTurn = giCurPlayer;
        }
    }
}

void HandlePlayerWon(CNetMsg* pNetMsg)
{
    CPlayerWonMsg* message = static_cast<CPlayerWonMsg*>(pNetMsg);
    gpGame->sMapHeader.m_victoryCondition = message->m_victoryConditionStruct;

    i32 bGameWon;
    i32 bGameLost;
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

void HandlePlayerLost(CNetMsg* pNetMsg)
{
    CPlayerLostMsg* message = static_cast<CPlayerLostMsg*>(pNetMsg);
    i32 bGameWon;
    i32 bGameLost;
    bGameWon = 0;
    bGameLost = 0;
    DisplayLCWinLoss(message->m_lossConditionStruct,
                     bGameWon, bGameLost, true);
    if (bGameLost)
        giEndSequence = 0;
    if (bGameWon)
        giEndSequence = 1;
}

void HandleNormalWinMsg(CNetMsg* pNetMsg)
{
    CNormalWinMsg* message = static_cast<CNormalWinMsg*>(pNetMsg);
    gbGameOver = 1;

    if (gpGame->OnSameTeam(message->m_gamePos,
                           gpGame->GetLocalPlayerGamePos())) {
        NormalDialog((*GameText)[GENERAL_TEXT_TEAM_VICTORY], NORMAL_DIALOG_DEFAULT);
        giEndSequence = 1;
        bDefeatedAllPlayers = true;
    } else {
        NormalDialog((*GameText)[GENERAL_TEXT_TEAM_DEFEAT], NORMAL_DIALOG_DEFAULT);
        giEndSequence = 0;
    }
}

CLevelPickWaitDlg::CLevelPickWaitDlg()
{
    m_fromWho = -1;
    m_playerDropped = false;
}

void CLevelPickWaitDlg::WaitForLevels(i32 fromWho)
{
    m_fromWho = fromWho;
    SRand(GameTime::Get());

    i32 creature = SRandom(eCreaturePikeman, eCreatureChaosHydra);
    while (creature == eCreatureArchDevil || creature == eCreatureDevil)
        creature = SRandom(eCreaturePikeman, eCreatureChaosHydra);

    Setup((*GameText)[GENERAL_TEXT_WAIT_FOR_LEVEL_SELECTION], medFont,
          akCreatureTypeTraits[creature].m_sprite_name, cs_walk);
    DoModal(false);
}

i32 CLevelPickWaitDlg::handle_message(message& msg)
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
                NormalDialog((*GameText)[GENERAL_TEXT_CONNECTION_LOST],
                             NORMAL_DIALOG_DEFAULT);
                ShutDown(NULL);
                break;

            case RS_CHAT_MSG: {
                CChatMsg* chatMsg = static_cast<CChatMsg*>(netMsg);
                ReceiveChat(chatMsg->m_sMsg, chatMsg->m_from);
                break;
            }
            default:
                // Keep waiting for the remote level selection.
                break;
        }
    }
    return 0;
}

// Only a drop by the player choosing a skill closes this dialog.
// DoCombat uses the flag to finish the level check locally.
i32 CLevelPickWaitDlg::OnPlayerDrop(CNetMsg* pNetMsg, message& msg)
{
    CPlayerDropMsg* dropMsg = static_cast<CPlayerDropMsg*>(pNetMsg);
    i32 gamePos = gpGame->GetGamePosFromDPID(pNetMsg->m_dpidFrom);
    if (gamePos == m_fromWho) {
        m_playerDropped = true;
        HandlePlayerDrop(dropMsg->m_dpidFrom);
        return ExitDialog(msg);
    }
    HandlePlayerDrop(dropMsg->m_dpidFrom);
    return 0;
}

// Apply the complete secondary and primary skill arrays before
// replacing the number of learned secondary skills.
void CLevelPickWaitDlg::OnHeroLevelUpdate(CNetMsg* pNetMsg)
{
    CHeroLevelUpdateMsg* levelMsg =
        static_cast<CHeroLevelUpdateMsg*>(pNetMsg);
    hero* targetHero = gpGame->GetHero(levelMsg->m_hero);
    if (targetHero) {
        // Retail bug: The update omits SSOrder. If the defender learned
        // a new skill where this peer chose an upgrade, its order stays zero.
        memcpy(targetHero->SSLevel, levelMsg->m_ssLevel,
               sizeof(levelMsg->m_ssLevel));
        memcpy(targetHero->stats, levelMsg->m_stats,
               sizeof(levelMsg->m_stats));
        targetHero->numSSs = levelMsg->m_numSSs;
    }
}

CWaitForRemoteBattleDlg::CWaitForRemoteBattleDlg()
{
    m_playerPos = 0;
    m_combatInitMsgReceived = false;
}

// The battle wait shows a rightward attack. Unlike the two walking
// animations, it accepts both devils.
void CWaitForRemoteBattleDlg::Wait(i32 playerPos)
{
    m_playerPos = playerPos;
    i32 creature = SRandom(eCreaturePikeman, eCreatureChaosHydra);
    Setup((*GameText)[GENERAL_TEXT_WAIT_FOR_REMOTE_BATTLE], medFont,
          akCreatureTypeTraits[creature].m_sprite_name, cs_attack_r);
    DoModal(false);
}

i32 CWaitForRemoteBattleDlg::handle_message(message& msg)
{
    CAnimatedDlg::handle_message(msg);
    PollSound();

    CNetMsg* netMsg = GetRemoteData(true, NULL);
    if (netMsg) {
        // The combat message receiver manages its own input. For every
        // other message the guard releases the buffer on return.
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
                NormalDialog((*GameText)[GENERAL_TEXT_CONNECTION_LOST],
                             NORMAL_DIALOG_DEFAULT);
                ShutDown(NULL);
                break;

            case RS_COMBAT_INIT:
                m_combatInitMsg.receive(netMsg);
                m_combatInitMsgReceived = true;
                return ExitDialog(msg);

            case RS_CHAT_MSG: {
                CChatMsg* chatMsg = static_cast<CChatMsg*>(netMsg);
                ReceiveChat(chatMsg->m_sMsg, chatMsg->m_from);
                break;
            }
            default:
                // Keep waiting for the remote battle result.
                break;
        }
    }
    return 0;
}

// Remember the slot before HandlePlayerDrop clears the network ID.
i32 CWaitForRemoteBattleDlg::OnPlayerDrop(CNetMsg* pNetMsg, message& msg)
{
    i32 gamePos = gpGame->GetGamePosFromDPID(pNetMsg->m_dpidFrom);
    HandlePlayerDrop(pNetMsg->m_dpidFrom);
    if (gamePos == m_playerPos)
        return ExitDialog(msg);
    return 0;
}

CSaveScreen::CSaveScreen(i32 w, i32 h)
    : Bitmap16Bit(w, h)
{
    screenSaved = false;
    m_x = 0;
    m_y = 0;
}

void CSaveScreen::Save(i32 x, i32 y)
{
    m_x = x;
    m_y = y;
    screenSaved = true;
    Grab(gpWindowManager->screenBitmap, x, y);
}

void CSaveScreen::Restore(bool updateScreen)
{
    if (!screenSaved)
        return;
    Draw(0, 0, GetWidth(), GetHeight(), gpWindowManager->screenBitmap,
         m_x, m_y, false);
    if (updateScreen)
        gpWindowManager->UpdateScreen(m_x, m_y, GetWidth(), GetHeight());
}

bool CSaveScreen::IsSaved()
{
    return screenSaved;
}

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

CGameTransferSmack::~CGameTransferSmack()
{
    if (m_started)
        Stop();
    if (m_saveScreen)
        delete m_saveScreen;
}

void CGameTransferSmack::Setup(i32 x, i32 y, bool sending,
                               bool drawText)
{
    m_x = x;
    m_y = y;
    m_sending = sending;
    m_drawText = drawText;
}

void CGameTransferSmack::Start()
{
    m_started = true;
    SmackManager::OpenSmacker(VIDEO_ID_PROGRESS_BAR, m_x, m_y,
                              MOVIE_SIZE, MOVIE_SIZE, 0, false, false);
}

// The fraction selects a frame from 0 to 20. The displayed percentage
// is rounded separately. The map can use the animation without text.
void CGameTransferSmack::SetPercentage(float pct)
{
    i32 frame = static_cast<i32>(20.0f * pct);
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
            "\n%0.0f%%",
            pct * 100.0f);
    strcat(cText, sPct);

    if (m_drawText) {
        medFont->DrawBoundedString(
            cText, gpWindowManager->screenBitmap, m_x, m_y,
            MOVIE_SIZE, MOVIE_SIZE, font::PRIMARY,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    }
    gpWindowManager->UpdateScreen(m_x, m_y, MOVIE_SIZE, MOVIE_SIZE);
}

void CGameTransferSmack::DrawCurrentFrame()
{
    SmackManager::DrawCurrentSmackFrame();
}

void CGameTransferSmack::Stop()
{
    if (!m_started)
        return;
    SmackManager::CloseSmacker();
    m_started = false;
}

void CGameTransferSmack::SaveScreen()
{
    if (!m_saveScreen)
        m_saveScreen = new CSaveScreen(MOVIE_SIZE, MOVIE_SIZE);
    m_saveScreen->Save(m_x, m_y);
}

void CGameTransferSmack::RestoreScreen()
{
    if (m_saveScreen)
        m_saveScreen->Restore(true);
}

CGameTransferDlg::CGameTransferDlg(bool sending)
    : CTextDialog(SAVEBACK | DROP_SHADOW)
{
    m_sending = sending;
}

// Center a 160 by 160 pixel window. The progress movie starts
// 15 pixels inside it on both axes.
void CGameTransferDlg::CalcDimensions(const char* cText, font* pFont,
                                      i32& winX, i32& winY,
                                      i32& winWidth, i32& winHeight)
{
    winHeight = CGameTransferSmack::MOVIE_SIZE;
    winWidth = CGameTransferSmack::MOVIE_SIZE;
    winX = (gScreen.width - winWidth) / 2;
    winY = (gScreen.height - winHeight) / 2;
    smack.Setup(winX + 15, winY + 15, m_sending, true);
}

CNetMsgHandler::CNetMsgHandler()
{
    m_inPopup = false;
    m_pAbortPopupMsg = NULL;
}

CNetMsg* CNetMsgHandler::CheckHandleNet(bool inPopup,
                                        bool* msgReceived)
{
    if (msgReceived)
        *msgReceived = false;
    m_inPopup = inPopup;
    if (m_pAbortPopupMsg) {
        if (m_inPopup) {
            // The message stays pending. The original wrote the flag
            // even when the caller passed no flag.
            if (msgReceived)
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

// Detach a handler that is still registered at destruction.
CNetMsgHandler::~CNetMsgHandler()
{
    if (pDPlay && pDPlay->GetNetMsgHandler() == this)
        pDPlay->SetNetMsgHandler(NULL);
}

CNetMsg* CNetMsgHandler::GetAbortPopupMsg()
{
    return m_pAbortPopupMsg;
}

void CNetMsgHandler::SetAbortPopupMsg(CNetMsg* pNetMsg)
{
    m_pAbortPopupMsg = pNetMsg;
}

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
        NormalDialog((*GameText)[GENERAL_TEXT_CONNECTION_LOST], NORMAL_DIALOG_DEFAULT);
        ShutDown(NULL);
        break;
    default:
        // Discard other messages after the switch.
        break;
    }

    if (pNetMsg)
        DestroyMsg(pNetMsg);
    return NULL;
}

// Start sets the first warning delay when the clock is enabled.
CTurnDuration::CTurnDuration()
{
    m_lastWarned = 0;
    m_currDuration = 0;
    m_turnStartTime = 0;
    m_pauseTime = 0;
}

bool CTurnDuration::IsOn()
{
    if (m_currDuration == 0)
        return false;
    if (gbInCampaign)
        return false;
    return true;
}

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

// A warning schedules the next one using the time still available.
// For a four-minute turn with no pauses or polling delay, in seconds
//
//   elapsed    0        60                   180       230 ... 239   240
//   remaining  240     180                    60        10 ...   1     0
//              |--------|----------------------|---------|-------|-----|
//            start    first                one minute   every second  end
void CTurnDuration::CheckForWarning()
{
    if (!IsOn() || !m_nextWarning || !m_turnStartTime || !m_lastWarned)
        return;
    if (!gpCurPlayer || !gpCurPlayer->IsLocalHuman())
        return;
    if (m_pauseTime > 0)
        return;

    u32 currTime = GameTime::Get();
    if (GameTime::ElapsedSince(m_lastWarned) >= m_nextWarning) {
        i32 timeLeft = m_turnStartTime + m_currDuration - currTime;
        if (timeLeft < 0) {
            m_nextWarning = 0;
            return;
        }

        if (timeLeft > MS_PER_MINUTE) {
            float minutes = timeLeft / static_cast<float>(MS_PER_MINUTE);
            if (minutes >= 0.8 && minutes <= 1.2)
                chatMan.TurnDurationMsg((*GameText)[GENERAL_TEXT_TURN_ONE_MINUTE_REMAINING]);
            else
                chatMan.TurnDurationMsg((*GameText)[GENERAL_TEXT_TURN_MINUTES_REMAINING_FORMAT], minutes);
        } else {
            // A 29-second remainder is announced as the 30-second mark.
            i32 seconds = timeLeft / MS_PER_SECOND;
            if (seconds == 29)
                seconds = 30;
            if (seconds == 1)
                chatMan.TurnDurationMsg((*GameText)[GENERAL_TEXT_TURN_ONE_SECOND_REMAINING]);
            else
                chatMan.TurnDurationMsg((*GameText)[GENERAL_TEXT_TURN_SECONDS_REMAINING_FORMAT], seconds);
        }

        m_lastWarned = currTime;
        if (timeLeft > m_currDuration / 2 && m_currDuration / 2 > MS_PER_MINUTE)
            m_nextWarning = m_currDuration / 2;
        else if (timeLeft > MS_PER_MINUTE)
            m_nextWarning = m_turnStartTime + m_currDuration
                - MS_PER_MINUTE - currTime;
        else if (timeLeft > 10 * MS_PER_SECOND)
            m_nextWarning = m_turnStartTime + m_currDuration
                - 10 * MS_PER_SECOND - currTime;
        else if (timeLeft >= 2 * MS_PER_SECOND)
            m_nextWarning = MS_PER_SECOND;
        else
            m_nextWarning = 0;
    }
}

bool CTurnDuration::IsClose(u32 howClose)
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

void CTurnDuration::Clear()
{
    m_turnStartTime = 0;
    m_lastWarned = 0;
    m_nextWarning = 0;
}

void CTurnDuration::SetDuration(u32 ms)
{
    m_turnStartTime = 0;
    m_currDuration = ms;
}

void CTurnDuration::Start()
{
    if (!IsOn())
        return;
    m_turnStartTime = GameTime::Get();
    m_lastWarned = m_turnStartTime;
    m_nextWarning = 0;
    if (m_currDuration > MS_PER_MINUTE)
        m_nextWarning = m_currDuration / 4;
    else
        m_nextWarning = m_currDuration / 2;
}

void CTurnDuration::AddTime(u32 howMuch)
{
    m_turnStartTime += howMuch;
    m_lastWarned += howMuch;
}

void CTurnDuration::Pause()
{
    if (m_turnStartTime == 0)
        return;
    m_pauseTime = GameTime::Get();
}

void CTurnDuration::Resume()
{
    if (m_pauseTime == 0 || m_turnStartTime == 0)
        return;
    AddTime(GameTime::ElapsedSince(m_pauseTime));
    m_pauseTime = 0;
}

CNetMsgHandlerPause::CNetMsgHandlerPause()
{
    if (pDPlay) {
        m_pNetMsgHandlerSave = pDPlay->GetNetMsgHandler();
        pDPlay->SetNetMsgHandler(this);
    }
}

CNetMsgHandlerPause::~CNetMsgHandlerPause()
{
    if (pDPlay)
        pDPlay->SetNetMsgHandler(m_pNetMsgHandlerSave);
}

CHourGlass::CHourGlass(bool thread)
    : m_thread(thread)
{
    Start();
}

CHourGlass::~CHourGlass()
{
    Stop();
}

// Stop leaves the thread flag set. An explicit stop while recovering
// from a dropped player is followed by another at scope exit.
void CHourGlass::Stop()
{
    if (m_thread)
        StopMouseThread();
    else
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
}

void CHourGlass::Start()
{
    if (m_thread)
        StartMouseThread();
    else
        gpMouseManager->SetPointer(ADV_WAIT_POINTER, mouseManager::ADVENTURE_SET);
}

// Never called. No caller requests per-player send queue statistics.
bool GetQueueSize(i32 toWho, DWORD& numMsgs,
                  DWORD& queueSize)
{
    if (!pDPlay)
        return false;
    u32 dpidTo = DPID_ALLPLAYERS;
    if (toWho != NET_MESSAGE_RECIPIENT_ALL)
        dpidTo = gpGame->player[toWho].dpid;
    if (!pDPlay->GetSendQueueSize(gsThisNetPlayerInfo.dpid, dpidTo,
                                 numMsgs, queueSize))
        return false;
    return true;
}

template
bool CAutoArray<CDPlaySession>::Add(CDPlaySession* element);
