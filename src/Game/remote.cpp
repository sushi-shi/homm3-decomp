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
// with a zero, in this order.

unsigned char GameMode = 0;
CDPlayHeroes* pDPlay = NULL;
bool g_lobbyLaunched = false;
bool gbPlayerDrop = false;
bool g_weMoved = false;

// They stay file-local declarations because this is the only remote consumer
// and widening the shared header would perturb its TUs.
void StartMouseThread();
void StopMouseThread();

CChatManager chatMan(20);

CLogFile logFile(
    "game.log");

CNetPlayerInfo gsThisNetPlayerInfo;
CTurnDuration g_turnDuration;

void DPSD(int iDPErr, char* cFile, int iLine)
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

int calc_crc_long(unsigned char* buf, int len)
{
    unsigned long seed = crc32(0, NULL, 0);
    return crc32(seed, buf, len);
}

// The two named records and offsets come from the DC class field list.
// currMessageId is deliberately not initialized.
CDPlayHeroes::CDPlayHeroes()
{
    sLocalIPAddress[0] = 0;
    confirmId = 0;
    m_pNetMsgHandler = NULL;
}

// CDPlayLobby declares its real virtual destructor.
void CDPlayHeroes::DestroyMsgQueue()
{
    while (!msgQueue.empty()) {
        CNetMsg* netMsg = msgQueue.front();
        DestroyMsg(netMsg);
        msgQueue.pop_front();
    }
}

CDPlayHeroes::~CDPlayHeroes()
{
    DestroyMsgQueue();
}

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

bool CDPlayHeroes::SysMsgSessionLost(DPMSG_GENERIC* pSysMsg,
                                     unsigned long toID)
{
    CSessionLostMsg msg;
    QueueMsg(&msg);
    return true;
}

bool CDPlayHeroes::SysMsgDestroyPlayerOrGroup(
    DPMSG_DESTROYPLAYERORGROUP* pSysMsg, unsigned long toID)
{
    if (pSysMsg->dwPlayerType == DPLAY_PLAYER_TYPE_PLAYER) {
        HandlePlayerDrop(pSysMsg->dpId);
        return true;
    }
    return CDPlay::SysMsgDestroyPlayerOrGroup(pSysMsg, toID);
}

bool CDPlayHeroes::SysMsgCreatePlayerOrGroup(
    DPMSG_CREATEPLAYERORGROUP* pSysMsg, unsigned long toID)
{
    if (pSysMsg->dwPlayerType == DPLAY_PLAYER_TYPE_PLAYER)
        HandleNewPlayer(pSysMsg->dpId, pSysMsg->dpnName.lpszShortNameA,
                        pSysMsg->lpData, pSysMsg->dwDataSize);
    return CDPlay::SysMsgCreatePlayerOrGroup(pSysMsg, toID);
}

bool CDPlayHeroes::PollRemote()
{
    unsigned long fromID;
    unsigned long toID;

    while (1) {
        if (!Receive(&fromID, &toID, &dpMsg, DPRECEIVE_ALL)) {
            switch (GetLastError()) {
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
        if (!fromID)
            continue;
        CNetMsg* netMsg =
            static_cast<CNetMsg*>(static_cast<void*>(dpMsg.pData));
        if (HandleLowLevelMsg(netMsg))
            continue;
        QueueMsg(netMsg);
    }
}

bool gbFollowPlayerMode = true;

static const long g_playerActiveUpdateInterval = 600000;

bool CDPlayHeroes::HandleLowLevelMsg(CNetMsg* pNetMsg)
{
    switch (pNetMsg->m_subType) {
    case RS_PING:
        {
            TransmitRemoteDataDPID(
                &CPingResponseMsg(
                    static_cast<CPingMsg*>(pNetMsg)->m_pingTime, RS_PING_RESPONSE),
                pNetMsg->m_dpidFrom, false, false);
        }
        break;

    case RS_PING_RESPONSE:
        {
            char sTemp[256];
            sprintf(sTemp,
                    GameText->GetText(GENERAL_TEXT_CHAT_PING_RESULT_FORMAT),
                    GameTime::ElapsedSince(
                        static_cast<CPingMsg*>(pNetMsg)->m_pingTime));
            ReceiveChat(sTemp, pNetMsg->m_from);
        }
        break;

    case RS_DESTROY_PLAYER:
        {
            unsigned long dpid =
                static_cast<CDestroyPlayerMsg*>(pNetMsg)->m_dpid;
            if (dpid == gsThisNetPlayerInfo.dpid) {
                RemoteCleanup();
                NormalDialog(
                    GameText->GetText(GENERAL_TEXT_REMOTE_SESSION_DESTROYED),
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                ShutDown(NULL);
            }
            else {
                HandlePlayerDrop(dpid);
            }
        }
        break;

    default:
        return false;
    }

    return true;
}

CNetMsg* CDPlayHeroes::GetRemoteData(bool removeFromQueue,
                                     bool* wasCompressed)
{
    if (wasCompressed)
        *wasCompressed = false;
    if (!gbRemoteOn)
        return NULL;
    if (msgQueue.empty())
        return NULL;

    CNetMsg* netMsg = msgQueue.front();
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
CNetMsg* CDPlayHeroes::CompressMsg(CNetMsg* pNetMsg)
{
    unsigned long compressedSize =
        static_cast<unsigned long>(pNetMsg->m_size * 1.2) + 12;
    void* storage = new char[compressedSize];
    CNetMsg* compressedMsg = static_cast<CNetMsg*>(storage);
    memcpy(compressedMsg, pNetMsg, sizeof(CNetMsg));

    compressedSize -= sizeof(CNetMsg);
    if (compress2(
            static_cast<unsigned char*>(storage) + sizeof(CNetMsg),
            &compressedSize,
            static_cast<const unsigned char*>(
                static_cast<const void*>(pNetMsg)) + sizeof(CNetMsg),
            pNetMsg->m_size - sizeof(CNetMsg), 6)) {
        DestroyMsg(compressedMsg);
        return NULL;
    }

    compressedMsg->m_size = compressedSize + sizeof(CNetMsg);
    unsigned long originalSize = pNetMsg->m_size;
    compressedMsg->m_UncompressedSize = originalSize;
    if (compressedMsg->m_size >= originalSize) {
        DestroyMsg(compressedMsg);
        return NULL;
    }
    return compressedMsg;
}

// Header copy, zlib call and cleanup.
CNetMsg* CDPlayHeroes::UncompressMsg(CNetMsg* pNetMsg)
{
    unsigned long destSize = pNetMsg->m_UncompressedSize + sizeof(CNetMsg);
    CNetMsg* result = reinterpret_cast<CNetMsg*>(new char[destSize]);
    *result = *pNetMsg;
    destSize -= sizeof(CNetMsg);
    if (uncompress(static_cast<unsigned char*>(static_cast<void*>(result)) + sizeof(CNetMsg),
                   &destSize,
                   static_cast<const unsigned char*>(static_cast<const void*>(pNetMsg)) + sizeof(CNetMsg),
                   pNetMsg->m_size - sizeof(CNetMsg))) {
        DestroyMsg(result);
        return NULL;
    }
    result->m_size = destSize + sizeof(CNetMsg);
    return result;
}

bool CDPlayHeroes::TransmitRemoteDataDPID(CNetMsg* pMsg,
                                          unsigned long dpidTo,
                                          bool compressMsg, bool guaranteed)
{
    pMsg->m_from = giThisGamePos;
    CNetMsg* compressedMsg = NULL;
    pMsg->m_dpidFrom = gsThisNetPlayerInfo.dpid;
    if (compressMsg) {
        compressedMsg = this->CompressMsg(pMsg);
        if (compressedMsg)
            pMsg = compressedMsg;
    }

    bool result = SendIt(pMsg, dpidTo, guaranteed);
    if (compressedMsg) {
        DestroyMsg(compressedMsg);
    }
    return result;
}

bool CDPlayHeroes::SendIt(CNetMsg* pMsg, unsigned long dpidTo,
                          bool guaranteed)
{
    bool sent = false;

    int retries = 0;

    while (!sent && retries <= 5) {
        sent = Send(pMsg, pMsg->m_size, gsThisNetPlayerInfo.dpid,
                    dpidTo, guaranteed);
        if ((!sent
             && GetLastError() == DPERR_INVALIDPLAYER)
            || GetLastError() == DPERR_INVALIDPARAMS) {
            char errorDescription[256];
            GetErrorDesc(GetLastError(), errorDescription);
            logFile.Log("DPlay Send error [%s]",
                        errorDescription);
            logFile.Log("Sending to invalid player? [%d]",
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
            logFile.Log("DPlay Send error [%s]",
                        errorDescription);
            GameTime::Delay(200);
        }

        if (sent)
            return true;

        if (retries >= 5 && !sent) {
            NormalDialogTimeOut(
                GameText->GetText(GENERAL_TEXT_DIRECTPLAY_SEND_RETRY_PROMPT),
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

void CDPlayHeroes::HandleHostXFer()
{
    CSetAsHostMsg msg;
    QueueMsg(&msg);
}

void CDPlayHeroes::HandleNewPlayer(unsigned long, char*, void*, unsigned long)
{
}

// Both builds construct a player-drop message and queue it.
void CDPlayHeroes::HandlePlayerDrop(unsigned long dpid)
{
    logFile.Log("********Player dropped---->[%d]",
                dpid);
    CPlayerDropMsg msg(dpid);
    QueueMsg(&msg);
}

void CDPlayHeroes::QueueMsg(CNetMsg* pNetMsg)
{
    void* storage = new char[pNetMsg->m_size];
    memcpy(storage, pNetMsg, pNetMsg->m_size);
    CNetMsg* pNewMsg = static_cast<CNetMsg*>(storage);
    msgQueue.push_back(pNewMsg);
}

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

// chatMan is constructed with 20 lines.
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
        g_chatSample->dispose();
        g_playerDropSample->dispose();
        g_sysMsgSample->dispose();
        g_turnDurSample->dispose();
        g_playerEnterSample->dispose();
    }
}

void CChatManager::AddChat(const char* cChatMsg, ...)
{
    char chatText[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(chatText, cChatMsg, args);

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
        playChatSample(NULL);
    }
}

// The display guard is IsClose(59000) with the adventure-suspended and
// popup checks; the sound tail prefers timeover.wav and falls back to
// chat.wav.
void __cdecl CChatManager::TurnDurationMsg(const char* cChatMsg, ...)
{
    char chatText[1024];
    char finalText[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(chatText, cChatMsg, args);

    bool canDisplay = true;
    if (gpAdvManager
        && gpAdvManager->status == baseManager::STATUS_SUSPENDED)
        canDisplay = false;

    if (pDPlay) {
        CNetMsgHandler* handler = pDPlay->GetNetMsgHandler();
        if (handler && handler->IsInPopup())
            canDisplay = false;
    }

    if (!g_turnDuration.IsClose(59000) || canDisplay) {
        sprintf(
            finalText,
            "%s%s",
            (*GameText)[GENERAL_TEXT_TURN_DURATION_PREFIX],
            chatText);
        isSysMsg = true;
        AddChat(finalText);
        isSysMsg = false;
    }

    playChatSample(g_turnDurSample);
}

void __cdecl CChatManager::SystemMsg(const char* cChatMsg, ...)
{
    char chatText[1024];
    char finalText[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(chatText, cChatMsg, args);
    sprintf(
        finalText,
        "%s%s",
        GameText->GetText(GENERAL_TEXT_TURN_DURATION_PREFIX),
        chatText);

    isSysMsg = true;
    AddChat(finalText);
    isSysMsg = false;
    playChatSample(g_sysMsgSample);
}

void CChatManager::PlayerDropMsg(const char* cChatMsg, ...)
{
    char chatText[1024];
    char finalText[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(chatText, cChatMsg, args);
    sprintf(
        finalText,
        "%s%s",
        GameText->GetText(GENERAL_TEXT_TURN_DURATION_PREFIX),
        chatText);

    isSysMsg = true;
    AddChat(finalText);
    playChatSample(g_playerDropSample);
    isSysMsg = false;
}

void __cdecl CChatManager::PlayerEnterMsg(const char* cChatMsg, ...)
{
    char chatText[1024];
    char finalText[1024];
    va_list args;
    va_start(args, cChatMsg);
    vsprintf(chatText, cChatMsg, args);
    sprintf(
        finalText,
        "%s%s",
        GameText->GetText(GENERAL_TEXT_TURN_DURATION_PREFIX),
        chatText);

    isSysMsg = true;
    AddChat(finalText);
    playChatSample(g_playerEnterSample);
    isSysMsg = false;
}

void CChatManager::playChatSample(sample* preferred)
{
    if (m_chatMemSample
        && gpSoundManager->getSampleInfo(
            m_chatMemSample, soundManager::SAMPLE_INFO_PLAYING))
        return;
    if (!preferred)
        preferred = g_chatSample;
    if (preferred) {
        int soundWasEnabled = gpSoundManager->m_playSounds;
        gpSoundManager->m_playSounds = 1;
        m_chatMemSample = gpSoundManager->MemorySample(preferred);
        gpSoundManager->m_playSounds = soundWasEnabled;
    }
}

void CChatManager::UpdateWidget(textWidget* widget, bool killOld, int numLines)
{
    if (pauseTime == 0) {
        UpdateNewChat();
        if (killOld)
            KillOldChat();
    }
    if (changed || widget != lastWidget) {
        lastWidget = widget;
        UpdateWidgetText(numLines, widget);
        widget->SetText(widgetText);
        changed = false;
    }
}

int CChatManager::GetNextFreeMsgNbr()
{
    return (currMsg + msgCount) % maxLines;
}

int CChatManager::GetNextMsgNbr(int msgNbr)
{
    return (msgNbr + 1) % maxLines;
}

bool CChatManager::HasOldChat()
{
    if (msgCount == 0)
        return false;
    unsigned long killTime = msgArray[currMsg].killTime;
    return GameTime::ElapsedSince(killTime) > 20000;
}

void CChatManager::KillOldChat()
{
    chatKilled = false;
    if (msgCount != 0) {
        GameTime::Get();
        unsigned long killTime = msgArray[currMsg].killTime;
        if (static_cast<unsigned long>(GameTime::ElapsedSince(killTime))
                > 20000) {
            msgArray[currMsg].killTime = 0;
            currMsg = GetNextMsgNbr(currMsg);
            --msgCount;
            changed = true;
            chatKilled = true;

            int msgNbr = currMsg;
            int i = 0;
            while (i < msgCount - 1) {
                unsigned long nextKillTime = msgArray[msgNbr].killTime;
                long elapsed = GameTime::ElapsedSince(nextKillTime);
                if (elapsed <= 20000)
                    break;
                if (!msgArray[msgNbr].isSystem)
                    msgArray[msgNbr].killTime += 10000;
                msgNbr = GetNextMsgNbr(msgNbr);
                i++;
            }
        }
        position = msgCount - 1;
    }
}

void CChatManager::UpdateNewChat()
{
    int msgNbr = currMsg;
    for (int i = 0; i < msgCount; ++i) {
        if (msgArray[msgNbr].killTime == 0)
            msgArray[msgNbr].killTime = GameTime::Get();
        msgNbr = GetNextMsgNbr(msgNbr);
    }
}

void CChatManager::UpdateWidgetText(int numLines, textWidget* widget)
{
    int numLineArray[20];

    widgetText[0] = 0;
    if (msgCount == 0)
        return;
    if (position == -1)
        position = msgCount - 1;

    int lastMsg = position;
    int firstMsg = position - numLines + 1;
    if (firstMsg < 0)
        firstMsg = 0;

    int msgNbr = (firstMsg + currMsg) % maxLines;
    int totalLines = 0;
    int lineNbr = 0;
    int i;
    for (i = firstMsg; i <= lastMsg; i++) {
        numLineArray[lineNbr] =
            widget->Font->LineLength(msgArray[msgNbr].sText, widget->width);
        msgNbr = GetNextMsgNbr(msgNbr);
        totalLines += numLineArray[lineNbr];
        lineNbr++;
    }

    lineNbr = 0;
    while (totalLines > numLines) {
        totalLines -= numLineArray[lineNbr];
        firstMsg++;
        lineNbr++;
    }

    msgNbr = (firstMsg + currMsg) % maxLines;
    for (i = firstMsg; i <= lastMsg;) {
        strcat(widgetText, msgArray[msgNbr].sText);
        if (i < lastMsg)
            strcat(widgetText, "\n");
        i++;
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
    for (int i = 0; i < 20; i++) {
        if (msgArray[i].killTime > 0)
            msgArray[i].killTime += GameTime::ElapsedSince(pauseTime);
    }
    pauseTime = 0;
}

bool CChatManager::HasChat()
{
    return msgCount > 0;
}

void CChatManager::ClearChat()
{
    msgCount = 0;
    changed = true;
    for (int i = 0; i < 20; i++)
        msgArray[i].killTime = 0;
}

// Retail bug: the new size is never stored; both arrays are sized from the
// current maxLines (the constructor sets it first, so chatMan's 20 holds).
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

void CChatManager::SetPosition(int newPos)
{
    if (newPos < 0)
        newPos = msgCount - 1;
    if (newPos >= msgCount)
        newPos = msgCount - 1;
    position = newPos;
    changed = true;
}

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

void CChatEdit::UpdateScreen()
{
    Draw();
    gpWindowManager->UpdateScreen(
        x + parentWindow->x, y + parentWindow->y, width, height);
}

int CChatEdit::OnKeyPress(message* msg)
{
    int key = GetCharPressed(msg);
    switch (key) {
        case KEYCODE_ENTER:
            return OnEnter(*msg);
        case KEYCODE_ESCAPE:
            return OnEscape(*msg);
        case KEYCODE_F1:
        case KEYCODE_F2:
        case KEYCODE_F3:
        case KEYCODE_F4:
        case KEYCODE_F5:
        case KEYCODE_F6:
        case KEYCODE_F7:
        case KEYCODE_F8:
            return OnFunctionKey(*msg, key - KEYCODE_F1);
    }

    int result = textEntryWidget::OnKeyPress(msg);
    UpdateScreen();
    return result;
}

int CChatEdit::OnFunctionKey(message msg, int toWho)
{
    if (Text.size() > 0)
        SendChat(GetText(), toWho);
    SetupDisplayString(
        "", 0);
    UpdateScreen();
    return 1;
}

int CChatEdit::OnEnter(message msg)
{
    if (Text.size() > 0)
        SendChat(GetText(), NET_MESSAGE_RECIPIENT_ALL);
    SetupDisplayString(
        "", 0);
    UpdateScreen();
    return 1;
}

int CChatEdit::OnEscape(message msg)
{
    SetupDisplayString(
        "", 0);
    UpdateScreen();
    return 1;
}

bool CChatEdit::IsOpen()
{
    if (Text.size() > 0)
        return true;
    return false;
}

bool CChatEdit::IgnoreKey(message* msg)
{
    return false;
}

CNetMsg* GetRemoteData(bool bRemoveFromBuffer,
                       bool* wasCompressed)
{
    return pDPlay->GetRemoteData(bRemoveFromBuffer, NULL);
}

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

void RemoteCleanup()
{
    GameMode = 0;
    iMPNetProtocol = MP_SINGLE;
    chatMan.ClearChat();

    if (gbRemoteOn) {
        if (pDPlay) {
            if (gsThisNetPlayerInfo.dpid)
                pDPlay->DestroyPlayer(gsThisNetPlayerInfo.dpid);
            pDPlay->CloseSession();
            delete pDPlay;
            pDPlay = NULL;
        }

        gbRemoteOn = 0;
        CNetPlayerInfo playerInfo;
        gsThisNetPlayerInfo = playerInfo;
    }
}

int TransmitRemoteDataDPID(CNetMsg* pMsg, unsigned long dpidTo,
                           bool compressMsg, bool guaranteed)
{
    if (gbRemoteOn && pDPlay)
        return pDPlay->TransmitRemoteDataDPID(
            pMsg, dpidTo, compressMsg, guaranteed);
    return 0;
}

int TransmitRemoteData(CNetMsg* pMsg, int toWho,
                       bool compressMsg, bool guaranteed)
{
    if (gbRemoteOn && pDPlay)
        return pDPlay->TransmitRemoteData(
            pMsg, toWho, compressMsg, guaranteed);
    return 0;
}

void PollRemote()
{
    static unsigned long lastActiveUpdate = 0;
    if (gbGameOver || !gbRemoteOn || !pDPlay)
        return;

    if (gpCurPlayer && gpCurPlayer->IsLocalHuman()) {
        if (lastActiveUpdate == 0) {
            lastActiveUpdate = GameTime::Get();
        } else if (GameTime::ElapsedSince(lastActiveUpdate)
                   > g_playerActiveUpdateInterval) {
            lastActiveUpdate = GameTime::Get();
            CPlayerActiveMsg msg;
            TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, false);
        }
    } else {
        lastActiveUpdate = 0;
    }

    pDPlay->PollRemote();
}

void SendChat(const char* cChat, int toWho)
{
    if (stricmp(cChat,
                 GameText->GetText(GENERAL_TEXT_CHAT_PING_COMMAND)) == 0) {
        if (toWho == NET_MESSAGE_RECIPIENT_ALL) {
            chatMan.SystemMsg(GameText->GetText(GENERAL_TEXT_CHAT_PING_ALL));
        } else {
            chatMan.SystemMsg(GameText->GetText(GENERAL_TEXT_CHAT_PING_PLAYER_FORMAT),
                gpGame->GetPlayerName(toWho));
        }

        CPingMsg msg(GameTime::Get(), RS_PING);
        TransmitRemoteData(&msg, toWho, false, false);
        return;
    }

    char transformedChat[256];
    const char* outgoingChat = cChat;

    if (toWho != NET_MESSAGE_RECIPIENT_ALL) {
        playerData* recipient = &gpGame->player[toWho];
        char* recipientName = recipient->cName;
        if (!recipient->IsHuman())
            recipientName = "???";

        chatMan.AddChat(
            "%s: (%s:%s) %s",
            gpGame->GetPlayerName(gpGame->GetLocalPlayerGamePos()),
            GameText->GetText(GENERAL_TEXT_CHAT_WHISPER_TO_LINE_TAG),
            recipientName,
            cChat);
        sprintf(
            transformedChat,
            "(%s) %s",
            GameText->GetText(GENERAL_TEXT_CHAT_WHISPER_WIRE_TAG),
            cChat);
        outgoingChat = transformedChat;
    } else {
        chatMan.AddChat(
            "%s: %s",
            gpGame->GetPlayerName(gpGame->GetLocalPlayerGamePos()),
            cChat);
    }

    CChatMsg msg(outgoingChat);
    TransmitRemoteData(&msg, toWho, false, false);
}

void ReceiveChat(char* cChat, int fromWho)
{
    chatMan.AddChat("%s: %s",
        gpGame->GetPlayerName(fromWho), cChat);
}

CAnimatedDlg::CAnimatedDlg()
    : CTextDialog(0x12)
{
    m_pSprite = NULL;
    m_spriteFrame = 0;
    m_lastTick = 0;
    m_palUpdated = false;
}

CAnimatedDlg::~CAnimatedDlg()
{
    if (m_pSprite)
        m_pSprite->dispose();
}

bool CAnimatedDlg::Setup(
    const char* cText, font* pFont, const char* sSprite, int seq)
{
    m_sSprite = sSprite;
    m_seq = seq;
    return CTextDialog::Setup(cText, pFont);
}

void CAnimatedDlg::CalcSpriteDimensions(
    CSprite* pSprite, int& maxWidth, int& maxHeight, int& minY)
{
    minY = 999;
    int minX = 999;
    int spanWidth = 0;
    int spanHeight = 0;

    int numFrames = pSprite->GetNumFrames(m_seq);
    int s0x = pSprite->GetCroppedX(m_seq, 0);
    int s0y = pSprite->GetCroppedY(m_seq, 0);

    for (int i = 0; i < numFrames; ++i) {
        int frameHeight = pSprite->GetCroppedHeight(m_seq, i);
        int sw = pSprite->GetCroppedWidth(m_seq, i);
        int sx = pSprite->GetCroppedX(m_seq, i) - s0x;
        int sy = pSprite->GetCroppedY(m_seq, i) - s0y;
        if (sx < minX)
            minX = sx;
        if (sy < minY)
            minY = sy;
        if (sx + sw > spanWidth)
            spanWidth = sx + sw;
        if (sy + frameHeight > spanHeight)
            spanHeight = sy + frameHeight;
    }

    maxWidth = spanWidth - minX;
    maxHeight = spanHeight - minY;
}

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

void CAnimatedDlg::DrawSprite()
{
    int s0x = m_pSprite->GetCroppedX(m_seq, m_spriteFrame);
    int s0y = m_pSprite->GetCroppedY(m_seq, m_spriteFrame);
    int sw = m_pSprite->GetCroppedWidth(m_seq, m_spriteFrame);
    int sh = m_pSprite->GetCroppedHeight(m_seq, m_spriteFrame);
    int dx = x + m_spriteX + s0x - m_pSprite->GetCroppedX(m_seq, 0);
    int dy = y + m_spriteY + s0y - m_pSprite->GetCroppedY(m_seq, 0);
    m_pSprite->DrawCreature(
        m_seq, m_spriteFrame, s0x, s0y, sw, sh,
        gpWindowManager->screenBitmap, dx, dy, false, 0);
}

int CAnimatedDlg::handle_message(message& msg)
{
    TickAnimation();
    return 0;
}

void CAnimatedDlg::TickAnimation()
{
    unsigned long currentTime = GameTime::Get();
    unsigned long lastTick = m_lastTick;
    if (GameTime::ElapsedSince(lastTick) >= 200) {
        m_spriteFrame = (m_spriteFrame + 1)
                      % m_pSprite->GetNumFrames(m_seq);
        m_lastTick = currentTime;
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        gpWindowManager->UpdateScreen(x, y, width, height);
    }
}

void CAnimatedDlg::DrawWindow(bool update, int iLowID, int iHighIDtrue)
{
    if (!m_palUpdated) {
        if (gpGame->GetLocalPlayer()) {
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

class CWaitForReadyPlayersDlg : public CAnimatedDlg {
public:
    unsigned long startTime;
    unsigned long lastMsg;
    CNetMsgHandlerPause m_netMsgHandler;

    // Clear/mark playerReady first, then clear the timestamps.
    CWaitForReadyPlayersDlg()
    {
        memset(playerReady, 0, sizeof(playerReady));
        playerReady[giThisGamePos] = 1;
        startTime = 0;
        lastMsg = 0;
    }

    void Wait()
    {
        startTime = GameTime::Get();
        SRand(startTime);

        int creature = SRandom(0, 111);
        while (creature == eCreatureArchDevil || creature == eCreatureDevil)
            creature = SRandom(0, 111);

        Setup(GameText->GetText(GENERAL_TEXT_WAIT_FOR_READY_PLAYERS), medFont,
              akCreatureTypeTraits[creature].m_sprite_name, 0);
        DoModal(false);

        if (pDPlay->IsHost()) {
            CAllReadyToPlayMsg msg;
            TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        }
    }

    virtual int handle_message(message& msg)
    {
        CAnimatedDlg::handle_message(msg);
        PollSound();

        if (GameTime::ElapsedSince(lastMsg) > 1000) {
            if (!pDPlay->IsHost()) {
                CReadyToPlayMsg readyMsg;
                TransmitRemoteData(&readyMsg, NET_MESSAGE_RECIPIENT_ALL,
                                   false, true);
                lastMsg = GameTime::Get();
            }
        }

        if (GameTime::ElapsedSince(startTime) >= 3000) {
            CNetMsg* netMsg = GetRemoteData(true, NULL);
            if (netMsg) {
                CMessageKill killMsg(netMsg);
                switch (netMsg->m_subType) {
                    case RS_PLAYER_DROPPED:
                        return OnPlayerDrop(netMsg, msg);

                    case RS_SET_AS_HOST:
                        chatMan.SystemMsg(GameText->GetText(GENERAL_TEXT_LOCAL_PLAYER_IS_HOST));
                        break;

                    case RS_SESSION_LOST:
                        NormalDialog(
                            GameText->GetText(GENERAL_TEXT_REMOTE_SESSION_DESTROYED),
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

                    case RS_CHAT_MSG:
                        ReceiveChat(static_cast<CChatMsg*>(netMsg)->m_sMsg,
                                    netMsg->m_from);
                        break;
                }
            }
        }
        return 0;
    }

    bool AllPlayersReady()
    {
        for (int i = 0; i < kNumPlayers; ++i) {
            if (gpGame->IsHuman(i) && !playerReady[i])
                return false;
        }
        return true;
    }

protected:
    unsigned char playerReady[kNumPlayers];

    // forget the dropped player's DirectPlay
    // identity and close only once every remaining human has checked in.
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

// The readiness fast path avoids opening the modal at all.

// The derived destructor stays implicit.
void WaitForReadyToPlayMsg()
{
    CWaitForReadyPlayersDlg dlg;
    if (dlg.AllPlayersReady()) {
        return;
    }
    dlg.Wait();
}

// Implicit destructor called by ??_G above.

bool CreateDPlayObject()
{
    if (pDPlay)
        return true;

    pDPlay = new CDPlayHeroes;
    if (!pDPlay->Init())
        return false;

    pDPlay->SetGuid(GUID_Heroes3);
    logFile.Log("DPlay initialized");
    return true;
}

bool InitConnection(char* IpAddressOrPhoneNbr,
                    _DPCOMPORTADDRESS* comportInfo)
{
    if (!CreateDPlayObject()) {
        DPSD(pDPlay->GetLastError(),
             "C:\\Dev\\Heroes 3 Exp 2\\Game\\Remote.cpp",
             1867);
        return false;
    }

    CDPlayConnection* connection = NULL;
    switch (iMPNetProtocol) {
        case MP_TCP:
            if (IpAddressOrPhoneNbr)
                connection = pDPlay->CreateTCPIPConnection(
                    IpAddressOrPhoneNbr,
                    "TCP/IP Connection",
                    NULL);
            else
                connection = pDPlay->CreateTCPIPConnection(
                    "",
                    "TCP/IP Connection",
                    NULL);
            break;

        case MP_IPX:
            connection = pDPlay->CreateIPXConnection(
                "IPX Connection",
                NULL);
            break;

        case MP_MODEM:
            connection = pDPlay->CreateModemConnection(
                "Modem Connection",
                IpAddressOrPhoneNbr,
                NULL);
            break;

        case MP_SERIAL:
            connection = pDPlay->CreateSerialConnection(
                "Serial Connection",
                comportInfo);
            break;
    }

    if (!connection) {
        DPSD(pDPlay->GetLastError(),
             "C:\\Dev\\Heroes 3 Exp 2\\Game\\Remote.cpp",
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

void DestroyMsg(CNetMsg* pNetMsg)
{
    delete pNetMsg;
}

static const char cDPLAY_REGISTRY_KEY[] =
    "SOFTWARE\\Microsoft\\DirectPlay\\Applications\\Heroes of Might and Magic III";
static const char g_icdName[] = "Heroes3.icd";
static const char cEXECUTABLE_NAME[] = "Heroes3.exe";

bool TestIfLobbyLaunched()
{
    HKEY key;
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

    const char* registryKey = cDPLAY_REGISTRY_KEY;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, registryKey, 0, KEY_READ, &key)
        == ERROR_SUCCESS) {
        RegCloseKey(key);
        return pDPlay->TestLobbied();
    }

    const char* appNameStart = strrchr(registryKey, '\\');
    ++appNameStart;
    strcpy(szAppName, appNameStart);
    strcpy(fileName, g_icdName);
    commandLine[0] = 0;
    strcpy(executableName, cEXECUTABLE_NAME);

    pDPlay->RegisterApp(
        szAppName, fileName, commandLine, GUID_Heroes3,
        executableName[0] ? executableName : NULL);
    return pDPlay->TestLobbied();
}

// The client explicitly clears its enumerated session pointers before
// leaving the loop, so the automatic CAutoArray destructor only matters
// on the two failure exits.
bool HandleMPlayerLaunch()
{
    logFile.Log("Detected MPlayer launch.");

    giNumHumanPlayers = 1;
    iMPBaseType = 1;
    iMPNetProtocol = MP_TCP;

    if (gbMPlayerHost) {
        logFile.Log("We are the MPlayer host.");
        if (!InitConnection(
                "", NULL))
            return false;
        if (!pDPlay->HostSession(
                "MPlayer Session",
                4, 8, NULL))
            return false;
    } else {
        logFile.Log("We are a MPlayer client. Host IP=%s",
                    gcTCPAddress);
        if (!InitConnection(gcTCPAddress, NULL))
            return false;

        bool connected = false;
        CAutoArray<CDPlaySession> sessions;
        for (int attempt = 0; attempt < 3; ++attempt) {
            if (pDPlay->EnumSessions(&sessions, 0, 2)
                && sessions.GetCount() > 0) {
                if (!pDPlay->JoinSession(
                        &sessions.Get(0)->guidInstance, NULL)) {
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
            NormalDialog(GameText->GetText(GENERAL_TEXT_RECONNECT_FAILED),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
            RemoteCleanup();
            return false;
        }
    }

    InitRemote(MP_TCP, gConfig.cNetName);

    int version = g_installedGameContext;
    gsThisNetPlayerInfo.dpid = pDPlay->CreatePlayer(
        gConfig.cNetName, &version, sizeof(version), NULL);
    if (!gsThisNetPlayerInfo.dpid)
        return false;

    gsThisNetPlayerInfo.m_version = version;
    logFile.Log("Successful MPlayer connection.");
    strcpy(gsThisNetPlayerInfo.sName,
           gConfig.cNetName);
    return true;
}

bool LobbyLaunchConnect()
{
    strcpy(gMapName, gpGame->sSetup.cFilename);
    gpGame->sMapHeader.Get(
        gpGame->sSetup.m_path, gpGame->sSetup.cFilename, 0);

    if (gbMPlayer) {
        if (HandleMPlayerLaunch())
            return true;
        RemoteCleanup();
        return false;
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
        char description[256];
        pDPlay->GetErrorDesc(pDPlay->GetLastError(), description);
        logFile.Log("Last error=[%s]", description);
        delete connection;
        return false;
    }

    logFile.Log("Successful connect!");
    strncpy(gConfig.cNetName,
            connection->lpPlayerName->lpszShortNameA, 21);
    delete connection;
    // Retail bug: the name field is char[21], so this terminator lands on
    // the byte after it in gConfig.
    gConfig.cNetName[21] = 0;
    logFile.Log("Username=[%s]",
                gConfig.cNetName);

    iMPNetProtocol = MP_TCP;
    giNumHumanPlayers = 1;
    iMPBaseType = 1;
    InitRemote(MP_TCP, gConfig.cNetName);
    int version = g_installedGameContext;
    gsThisNetPlayerInfo.dpid = pDPlay->CreatePlayer(
        gConfig.cNetName, &version, sizeof(version), NULL);
    if (!gsThisNetPlayerInfo.dpid)
        return false;
    gsThisNetPlayerInfo.m_version = version;
    return true;
}

int GetPlayerPos(unsigned long dpid)
{
    for (int i = 0; i < kNumPlayers; ++i) {
        if (gpGame->player[i].dpid == dpid)
            return i;
    }
    return -1;
}

int GetPriorPlayer(int gamePos)
{
    do {
        --gamePos;
        if (gamePos < 0)
            gamePos = kNumPlayers - 1;
    } while (!gpGame->IsHuman(gamePos));
    return gamePos;
}

inline bool IsValidHuman(
    CAutoArray<CDPlayPlayer>& playerArray, unsigned long dpid)
{
    for (unsigned long i = 0; i < playerArray.GetCount(); ++i) {
        if (playerArray.Get(i)->GetId() == dpid)
            return true;
    }
    return false;
}

void UpdateCurrentPlayers()
{
    CAutoArray<CDPlayPlayer> playerArray;
    pDPlay->EnumPlayers(&playerArray, NULL, 0);

    for (int i = 0; i < kNumPlayers; ++i) {
        if (gpGame->player[i].dpid
            && IsValidHuman(playerArray, gpGame->player[i].dpid))
            continue;

        gpGame->player[i].dpid = 0;
        gpGame->player[i].isHuman = false;
        gpGame->player[i].isLocal = false;
        strcpy(gpGame->player[i].cName,
               GameText->GetText(GENERAL_TEXT_DEFAULT_PLAYER_NAME));
    }

    giNumHumanPlayers = playerArray.GetCount();
    playerArray.Destroy(1);
}

void HandlePlayerDrop(unsigned long dpid)
{
    int playerPos = GetPlayerPos(dpid);
    if (playerPos == -1)
        return;

    logFile.Log("Handling player drop [%d]",
                dpid);
    chatMan.PlayerDropMsg(
                  GameText->GetText(GENERAL_TEXT_PLAYER_DROPPED_FORMAT),
                  gpGame->player[playerPos].cName);
    UpdateCurrentPlayers();

    if (g_playerTurn == playerPos
        && !gpGame->playerDead[playerPos]) {
        int priorPlayer = GetPriorPlayer(g_playerTurn);
        giCurPlayer = priorPlayer;
        g_playerTurn = priorPlayer;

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
    chatMan.SystemMsg(GameText->GetText(GENERAL_TEXT_LOCAL_PLAYER_IS_HOST));
}

void OnPlayerDropUpdateMsg(unsigned long dpid)
{
    logFile.Log("OnPlayerDropUpdateMsg (%d)",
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

void HandlePlayerDead(int deadGuy, bool showMsg)
{
    gpGame->playerDead[deadGuy] = 1;

    if (deadGuy == giThisGamePos) {
        RemoteCleanup();

        if (showMsg) {
            strcpy(gText, GameText->GetText(GENERAL_TEXT_LOCAL_PLAYER_DEFEATED));
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }

        giEndSequence = 0;
        gbGameOver = 1;
    } else {
        if (!gbGoSolo && showMsg) {
            sprintf(gText, GameText->GetText(GENERAL_TEXT_PLAYER_DEFEATED_FORMAT),
                    gpGame->GetPlayerName(deadGuy));
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_COLOR, deadGuy, -1, -1, -1, 5000, -1, 0);
        }

        if (deadGuy == g_playerTurn) {
            int nextPlayer = GetNextHumanPlayer(deadGuy);
            gpCurPlayer = &gpGame->player[nextPlayer];
            giCurPlayer = nextPlayer;
            g_playerTurn = nextPlayer;
        }
    }
}

void HandlePlayerWon(CNetMsg* pNetMsg)
{
    CPlayerWonMsg* message = static_cast<CPlayerWonMsg*>(pNetMsg);
    gpGame->sMapHeader.m_victoryCondition = message->m_victoryConditionStruct;

    int bGameLost;
    int bGameWon;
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
    int bGameLost;
    int bGameWon;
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
    int localPlayer = gpGame->GetLocalPlayerGamePos();

    if (gpGame->OnSameTeam(message->m_gamePos, localPlayer)) {
        NormalDialog(GameText->GetText(GENERAL_TEXT_TEAM_VICTORY),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        giEndSequence = 1;
        bDefeatedAllPlayers = true;
    } else {
        NormalDialog(GameText->GetText(GENERAL_TEXT_TEAM_DEFEAT),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        giEndSequence = 0;
    }
}

CLevelPickWaitDlg::CLevelPickWaitDlg()
{
    m_fromWho = -1;
    m_playerDropped = false;
}

void CLevelPickWaitDlg::WaitForLevels(int fromWho)
{
    m_fromWho = fromWho;
    SRand(GameTime::Get());

    int creature = SRandom(0, 111);
    while (creature == eCreatureArchDevil || creature == eCreatureDevil)
        creature = SRandom(0, 111);

    Setup(GameText->GetText(GENERAL_TEXT_WAIT_FOR_LEVEL_SELECTION), medFont,
          akCreatureTypeTraits[creature].m_sprite_name, 0);
    DoModal(false);
}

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
                    GameText->GetText(GENERAL_TEXT_REMOTE_SESSION_DESTROYED),
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                ShutDown(NULL);
                break;

            case RS_CHAT_MSG:
                ReceiveChat(static_cast<CChatMsg*>(netMsg)->m_sMsg,
                            netMsg->m_from);
                break;
        }
    }
    return 0;
}

// A drop from the player whose level choice is pending marks the modal and
// closes it; every other drop is still handed to the global handler.
int CLevelPickWaitDlg::OnPlayerDrop(CNetMsg* pNetMsg, message& msg)
{
    int gamePos = gpGame->GetGamePosFromDPID(pNetMsg->m_dpidFrom);
    if (gamePos == m_fromWho) {
        m_playerDropped = true;
        HandlePlayerDrop(pNetMsg->m_dpidFrom);
        return ExitDialog(msg);
    }
    HandlePlayerDrop(pNetMsg->m_dpidFrom);
    return 0;
}

// The incoming level-update packet restores the raw four-byte skill band,
// rather than the clamped gameplay accessor.
void hero::setPrimarySkills(const signed char* newStats)
{
    memcpy(stats, newStats, sizeof(stats));
}

void CLevelPickWaitDlg::OnHeroLevelUpdate(CNetMsg* pNetMsg)
{
    CHeroLevelUpdateMsg* levelMsg =
        static_cast<CHeroLevelUpdateMsg*>(pNetMsg);
    hero* targetHero = gpGame->GetHero(levelMsg->m_hero);
    if (targetHero) {
        memcpy(targetHero->SSLevel, levelMsg->m_ssLevel,
               sizeof(levelMsg->m_ssLevel));
        targetHero->setPrimarySkills(levelMsg->m_stats);
        targetHero->numSSs = levelMsg->m_numSSs;
    }
}

CWaitForRemoteBattleDlg::CWaitForRemoteBattleDlg()
{
    m_playerPos = 0;
    m_combatInitMsgReceived = false;
}

void CWaitForRemoteBattleDlg::Wait(int playerPos)
{
    m_playerPos = playerPos;
    int creature = SRandom(0, 111);
    Setup(GameText->GetText(GENERAL_TEXT_WAIT_FOR_REMOTE_BATTLE), medFont,
          akCreatureTypeTraits[creature].m_sprite_name, 12);
    DoModal(false);
}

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
                chatMan.SystemMsg(GameText->GetText(GENERAL_TEXT_LOCAL_PLAYER_IS_HOST));
                break;

            case RS_SESSION_LOST:
                NormalDialog(
                    GameText->GetText(GENERAL_TEXT_REMOTE_SESSION_DESTROYED),
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                ShutDown(NULL);
                break;

            case RS_COMBAT_INIT:
                m_combatInitMsg.readMessage(netMsg);
                m_combatInitMsgReceived = true;
                return ExitDialog(msg);

            case RS_CHAT_MSG:
                ReceiveChat(static_cast<CChatMsg*>(netMsg)->m_sMsg,
                            netMsg->m_from);
                break;
        }
    }
    return 0;
}

// It resolves and processes every dropped DPID, but closes this modal only
// when the dropped player is the combat peer it is waiting for.
int CWaitForRemoteBattleDlg::OnPlayerDrop(CNetMsg* pNetMsg, message& msg)
{
    int gamePos = gpGame->GetGamePosFromDPID(pNetMsg->m_dpidFrom);
    HandlePlayerDrop(pNetMsg->m_dpidFrom);
    if (gamePos == m_playerPos)
        return ExitDialog(msg);
    return 0;
}

CSaveScreen::CSaveScreen(int w, int h)
    : Bitmap16Bit(w, h)
{
    screenSaved = false;
    m_x = 0;
    m_y = 0;
}

void CSaveScreen::Save(int x, int y)
{
    m_x = x;
    m_y = y;
    screenSaved = true;
    Grab(gpWindowManager->screenBitmap, x, y);
}

void CSaveScreen::Restore(bool updateScreen)
{
    if (screenSaved) {
        Draw(0, 0, GetWidth(), GetHeight(), gpWindowManager->screenBitmap,
             m_x, m_y, false);
        if (updateScreen)
            gpWindowManager->UpdateScreen(m_x, m_y, GetWidth(), GetHeight());
    }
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
    delete m_saveScreen;
}

void CGameTransferSmack::Setup(int x, int y, bool sending,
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
    openSmackerVideo(VIDEO_ID_PROGRESS_BAR, m_x, m_y, 160, 160, 0, false,
                     false);
}

void CGameTransferSmack::SetPercentage(float pct)
{
    m_lastFrame = static_cast<int>(pct * 20.0f);
    SmackManager::gotoSmackerFrame(m_lastFrame);
    DrawCurrentFrame();

    char cText[256];
    char sPct[256];
    if (m_sending)
        strcpy(cText, GameText->GetText(GENERAL_TEXT_SENDING_GAME));
    else
        strcpy(cText, GameText->GetText(GENERAL_TEXT_RECEIVING_GAME));
    sprintf(sPct,
            "\n%0.0f%%",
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

inline void CGameTransferSmack::DrawCurrentFrame()
{
    SmackManager::drawSmackerFrame();
}

void CGameTransferSmack::Stop()
{
    if (m_started) {
        SmackManager::CloseSmacker();
        m_started = false;
    }
}

void CGameTransferSmack::SaveScreen()
{
    if (!m_saveScreen)
        m_saveScreen = new CSaveScreen(160, 160);
    m_saveScreen->Save(m_x, m_y);
}

void CGameTransferSmack::RestoreScreen()
{
    if (m_saveScreen)
        m_saveScreen->Restore(true);
}

CGameTransferDlg::CGameTransferDlg(bool sending)
    : CTextDialog(0x12)
{
    m_sending = sending;
}

void CGameTransferDlg::CalcDimensions(const char* cText, font* pFont,
                                      int& winX, int& winY,
                                      int& winWidth, int& winHeight)
{
    winHeight = 160;
    winWidth = 160;
    winX = 320;
    winY = (WINDOW_SCREEN_HEIGHT - winHeight) / 2;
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
        if (inPopup) {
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

CNetMsgHandler::~CNetMsgHandler()
{
    if (pDPlay && pDPlay->GetNetMsgHandler() == this)
        pDPlay->SetNetMsgHandler(NULL);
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
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_REMOTE_SESSION_DESTROYED),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        ShutDown(NULL);
        break;
    }

    if (pNetMsg)
        DestroyMsg(pNetMsg);
    return NULL;
}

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
    if ((!gpCurPlayer || gpCurPlayer->IsLocalHuman())
            && IsOn()
            && m_pauseTime <= 0) {
        if (m_turnStartTime > 0
                && GameTime::ElapsedSince(m_turnStartTime) > m_currDuration)
            return true;
    }
    return false;
}

void CTurnDuration::CheckForWarning()
{
    if (!IsOn())
        return;
    if (m_nextWarning == 0)
        return;
    if (m_turnStartTime == 0)
        return;
    if (m_lastWarned == 0)
        return;
    if (gpCurPlayer == NULL)
        return;
    if (!gpCurPlayer->IsLocalHuman())
        return;
    if (m_pauseTime > 0)
        return;

    unsigned long currTime = GameTime::Get();
    unsigned long lastWarned = m_lastWarned;
    if (GameTime::ElapsedSince(lastWarned) < m_nextWarning)
        return;

    long timeLeft = m_turnStartTime - currTime + m_currDuration;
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
        // A 29-second remainder is announced as the 30-second mark. The
        // bound is a named local rather than an enumerator: a new type in
        // remote.h changes its includers (include-set).
        const int roundUpSeconds = 29;
        int seconds = timeLeft / 1000;
        if (seconds == roundUpSeconds)
            seconds = 30;
        if (seconds == 1)
            chatMan.TurnDurationMsg((*GameText)[GENERAL_TEXT_TURN_ONE_SECOND_REMAINING]);
        else
            chatMan.TurnDurationMsg((*GameText)[GENERAL_TEXT_TURN_SECONDS_REMAINING_FORMAT], seconds);
    }

    m_lastWarned = currTime;
    if (timeLeft > m_currDuration / 2 && ((m_currDuration >> 1) << 1) > 120000)
        m_nextWarning = m_currDuration / 2;
    else if (timeLeft > 60000)
        m_nextWarning = m_turnStartTime - currTime + m_currDuration - 60000;
    else if (timeLeft > 10000)
        m_nextWarning = m_turnStartTime - currTime + m_currDuration - 10000;
    else if (timeLeft >= 2000)
        m_nextWarning = 1000;
    else
        m_nextWarning = 0;
}

bool CTurnDuration::IsClose(unsigned long howClose)
{
    if (!IsOn())
        return false;
    if (m_turnStartTime == 0)
        return false;
    if (m_pauseTime != 0)
        return false;
    if (GameTime::Get() + howClose <= m_turnStartTime + m_currDuration)
        return false;
    return true;
}

void CTurnDuration::Clear()
{
    m_nextWarning = m_lastWarned = m_turnStartTime = 0;
}

void CTurnDuration::SetDuration(unsigned long ms)
{
    m_turnStartTime = 0;
    m_currDuration = ms;
}

void CTurnDuration::Start()
{
    if (IsOn()) {
        m_lastWarned = m_turnStartTime = GameTime::Get();
        m_nextWarning = 0;
        if (m_currDuration > 60000)
            m_nextWarning = m_currDuration / 4;
        else
            m_nextWarning = m_currDuration / 2;
    }
}

void CTurnDuration::AddTime(unsigned long howMuch)
{
    m_turnStartTime += howMuch;
    m_lastWarned += howMuch;
}

void CTurnDuration::Pause()
{
    if (m_turnStartTime != 0)
        m_pauseTime = GameTime::Get();
}

void CTurnDuration::Resume()
{
    if (m_pauseTime != 0 && m_turnStartTime != 0) {
        AddTime(GameTime::ElapsedSince(m_pauseTime));
        m_pauseTime = 0;
    }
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

// Each arm ends in a mouse-thread call when the guard was built with a
// worker thread, and in a direct pointer store when it was not. Stop
// deliberately leaves m_thread armed, so an explicit Stop and the later
// destructor both stop the thread.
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

// Both vtables point to this Add in slot 1.
template
bool CAutoArray<CDPlaySession>::Add(CDPlaySession* element);
