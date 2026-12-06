#ifndef HOMM3_REMOTE_H
#define HOMM3_REMOTE_H

#include <deque>

#include "dxplay.h"
#include "inputmgr.h"
#include "playercount.h"
#include "textntry.h"
#include "window.h"

class CNetMsg;
class CNetMsgHandler;
class textWidget;
class sample;
class ds_memsample;

class CHotSeatMan {
public:
    enum {
        PLAYER_NAME_SIZE = 21
    };
    int playerCount;
    char names[kNumPlayers][PLAYER_NAME_SIZE];

    CHotSeatMan() { Clear(); }

    void Clear() { playerCount = 0; }

    void AddPlayer(const char* sName)
    {
        if (playerCount < kNumPlayers) {
            strcpy(names[playerCount], sName);
            ++playerCount;
        }
    }

    char* GetName(int player)
    {
        if (player >= playerCount)
            return NULL;
        return names[player];
    }
};

extern CHotSeatMan* pHotSeatMan;

class CLogFile {
public:
    CLogFile(char* sLogFileName)
    {
        strcpy(m_logFileName, sLogFileName);
    }

    void SetLogFileName(char* sLogFileName);

    // Both release builds keep the logging hooks empty; they share the
    // no-argument return body.
    void InitLogFile() {}

    void Log(char* format, ...) {}

protected:
    char m_logFileName[351];
};

extern CLogFile logFile;

class CDPlayHeroes : public CDPlayLobby {
public:
    CDPlayHeroes();
    virtual ~CDPlayHeroes();
    void DestroyMsgQueue();
    virtual bool SysMsgHost(DPMSG_GENERIC* pSysMsg, unsigned long toID);
    virtual bool SysMsgSessionLost(DPMSG_GENERIC* pSysMsg, unsigned long toID);
    virtual bool SysMsgDestroyPlayerOrGroup(
        DPMSG_DESTROYPLAYERORGROUP* pSysMsg, unsigned long toID);
    virtual bool SysMsgCreatePlayerOrGroup(
        DPMSG_CREATEPLAYERORGROUP* pSysMsg, unsigned long toID);
    bool PollRemote();
    // Reached from the free GetRemoteData wrapper (with a literal 0) and
    // from CNetMsgHandler::CheckHandleNet (with the literal pair (1, 0)).
    CNetMsg* GetRemoteData(bool removeFromQueue, bool* wasCompressed);
    bool TransmitRemoteData(CNetMsg* pMsg, int toWho,
                            bool compressMsg, bool guaranteed);
    bool TransmitRemoteDataDPID(CNetMsg* pMsg, unsigned long dpidTo,
                                bool compressMsg, bool guaranteed);
    // The free transmit wrappers stamp their sender fields and optional
    // compression, then call this retrying DirectPlay sender with the final
    // message buffer.
    bool SendIt(CNetMsg* pMsg, unsigned long dpidTo, bool guaranteed);
    void SetNetMsgHandler(CNetMsgHandler* pNetMsgHandler);
    CNetMsgHandler* GetNetMsgHandler();
    void HandlePlayerDrop(unsigned long dpid);

protected:
    void HandleHostXFer();
    void HandleNewPlayer(unsigned long dpid, char* name, void* data, unsigned long size);

    void QueueMsg(CNetMsg* pNetMsg);
    bool IsValidMsg(CNetMsg* pNetMsg);
    bool IsMessageQueued(CNetMsg* pNetMsg);
    CNetMsg* CompressMsg(CNetMsg* pNetMsg);
    CNetMsg* UncompressMsg(CNetMsg* pNetMsg);
    bool HandleLowLevelMsg(CNetMsg* pNetMsg);

public:
    friend int TransmitRemoteDataDPID(CNetMsg*, unsigned long,
                                      bool, bool);
    friend int TransmitRemoteData(CNetMsg*, int,
                                  bool, bool);
    CDPlayMsg dpMsg;
    std::deque<CNetMsg*> msgQueue;
    char sLocalIPAddress[80];
    unsigned long confirmId;
    unsigned long currMessageId;

protected:
    CNetMsgHandler* m_pNetMsgHandler;
};

extern CDPlayHeroes* pDPlay;
extern bool g_lobbyLaunched;
extern bool gbMPlayer;
extern bool gbMPlayerHost;
extern char gcTCPAddress[21];

extern "C" const GUID GUID_Heroes3;

class CChatManager {
public:
    CChatManager(int maxChatLines);
    ~CChatManager();
    class CChatStr {
    public:
        char sText[128];
        unsigned long killTime;
        bool isSystem;

        CChatStr()
        {
            sText[0] = 0;
            killTime = 0;
            isSystem = false;
        }
    };
    void Init();
    void ShutDown();
    void __cdecl AddChat(const char* cChatMsg, ...);
    void __cdecl PlayerDropMsg(const char* cChatMsg, ...);
    void __cdecl TurnDurationMsg(const char* cChatMsg, ...);
    void __cdecl SystemMsg(const char* cChatMsg, ...);
    void __cdecl PlayerEnterMsg(const char* cChatMsg, ...);

protected:
    CChatStr* msgArray;
    int currMsg;
    int msgCount;
    char* widgetText;
    unsigned long pauseTime;
    bool changed;

    textWidget* lastWidget;
    int maxLines;
    int position;
    bool chatKilled;

public:
    ds_memsample* m_chatMemSample;

    void UpdateWidget(textWidget* widget, bool killOld, int numLines);
    void PauseTimeOuts();
    void ResumeTimeOuts();
    bool HasChat();
    void ClearChat();

    int GetCount() { return msgCount; }

    int GetPosition() { return position; }
    void SetPosition(int newPos);
    void SetMaxLines(int maxChatLines);

    bool ChatChanged() { return changed || chatKilled; }
    bool HasOldChat();

protected:
    bool isSysMsg;

    sample* g_chatSample;
    sample* g_playerDropSample;
    sample* g_sysMsgSample;
    sample* g_turnDurSample;
    sample* g_playerEnterSample;
    void playChatSample(sample* preferred);
    int GetNextFreeMsgNbr();
    int GetNextMsgNbr(int msgNbr);
    void KillOldChat();
    void UpdateWidgetText(int numLines, textWidget* widget);
    void UpdateNewChat();
};

extern CChatManager chatMan;

enum ENetMessageRecipient {
    NET_MESSAGE_RECIPIENT_ALL = 0x7f
};

static const unsigned long NET_BROADCAST_DPID = 0;

// Slots 0..18 are textEntryWidget's exact prefix.
class CChatEdit : public textEntryWidget {
public:
    CChatEdit(int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight, int textStringSize, char* textString,
              char* textFontName, int colorIndex,
              font::EJustify justification,
              char* backgroundIconName, int backgroundFrame, int textWidgetId, int textWidgetStyle,
              int iReadType, int textInsetX, int textInsetY);
    virtual int OnKeyPress(message* msg);
    virtual bool IgnoreKey(message* msg);
    virtual void UpdateScreen();
    virtual int OnEnter(message msg);
    virtual int OnEscape(message msg);
    virtual int OnFunctionKey(message msg, int toWho);
    virtual bool IsOpen();
    virtual void SendChat(const char* text, int toWho) = 0;
};

class CGameChatEdit : public CChatEdit {
public:
    CGameChatEdit(int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight, int textStringSize, char* textString,
                  char* textFontName, int colorIndex,
                  font::EJustify justification, char* backgroundIconName,
                  int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType,
                  int textInsetX, int textInsetY);
    virtual int OnKeyPress(message* msg);
    virtual int OnEscape(message msg);
    virtual void SendChatCleanup();
    virtual void Activate();

protected:
    bool activated;
};

inline CGameChatEdit::CGameChatEdit(
    int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight, int textStringSize, char* textString, char* textFontName,
    int colorIndex, font::EJustify justification, char* backgroundIconName,
    int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType, int textInsetX,
    int textInsetY)
    : CChatEdit(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight, textStringSize, textString, textFontName, colorIndex, justification,
                backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle, iReadType,
                textInsetX, textInsetY)
{
    activated = false;
}

inline int CGameChatEdit::OnKeyPress(message* msg)
{
    if (activated)
        return CChatEdit::OnKeyPress(msg);

    if (GetCharPressed(msg) == KEYCODE_TAB) {
        Activate();
        return 1;
    }
    return 0;
}

inline int CGameChatEdit::OnEscape(message msg)
{
    activated = false;
    parentWindow->SetFocus(-1);
    SetFocus(false);
    return CChatEdit::OnEscape(msg);
}

inline void CGameChatEdit::SendChatCleanup()
{
    parentWindow->SetFocus(-1);
    SetFocus(false);
    activated = false;
    Draw();
}

inline void CGameChatEdit::Activate()
{
    activated = true;
    SetFocus(true);
    parentWindow->SetFocus(id);
    Draw();
    UpdateScreen();
}

class CTurnDuration {
public:
    CTurnDuration();

    bool IsOn();
    bool IsExpired();
    bool IsClose(unsigned long howClose);
    void Start();
    void Clear();
    void SetDuration(unsigned long ms);
    void CheckForWarning();
    void Pause();
    void Resume();

protected:
    void AddTime(unsigned long howMuch);

public:
    friend void __cdecl CChatManager::TurnDurationMsg(const char* cChatMsg, ...);

protected:
    unsigned long m_lastWarned;
    unsigned long m_turnStartTime;
    unsigned long m_currDuration;
    unsigned long m_nextWarning;
    unsigned long m_pauseTime;
};

extern CTurnDuration g_turnDuration;

// Written together by advManager::StartLocalPlayerTurn (the acting
// player's game position and an armed byte) and read back by
// CAdvMgrNetMsgHandler::HandleNetMsg.
extern bool g_weMoved;

class CHourGlass {
public:
    CHourGlass(bool thread);
    ~CHourGlass();
    void Start();
    void Stop();

protected:
    bool m_thread;
};

void DestroyMsg(CNetMsg* pNetMsg);

// This four-byte owner exists solely to release a dequeued message on
// every return arm of the owning dispatcher.
class CMessageKill {
public:
    CMessageKill(CNetMsg* pNetMsg) : m_pNetMsg(pNetMsg) {}

    ~CMessageKill()
    {
        if (m_pNetMsg)
            DestroyMsg(m_pNetMsg);
    }

    void SetMessage(CNetMsg* pNetMsg) { m_pNetMsg = pNetMsg; }

protected:
    CNetMsg* m_pNetMsg;
};

class CNetMsgHandler {
public:
    CNetMsgHandler();
    virtual ~CNetMsgHandler();
    virtual CNetMsg* CheckHandleNet(bool inPopup,
                                    bool* msgReceived);

    bool IsInPopup() { return m_inPopup; }

    virtual CNetMsg* GetAbortPopupMsg()
    {
        return m_pAbortPopupMsg;
    }

    void Copy(CNetMsgHandler* pOtherNetMsgHandler)
    {
        m_inPopup = pOtherNetMsgHandler->IsInPopup();
        m_pAbortPopupMsg = pOtherNetMsgHandler->GetAbortPopupMsg();
    }
    void SetAbortPopupMsg(CNetMsg* pNetMsg);

    void SetInPopup(bool b) { m_inPopup = b; }

protected:

    // PROTECTED, not private: CAdvMgrNetMsgHandler::HandleNetMsg's defer
    // arms store the abort message directly at nine sites rather than
    // through SetAbortPopupMsg.
    bool m_inPopup;
    CNetMsg* m_pAbortPopupMsg;
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg) = 0;
};

// CNetMsgHandlerPause - the scoped handler that parks whatever handler the
// network singleton is carrying, installs itself for the life of a modal
// dialog (remotedlg.h's three dialogs embed one) or a combat
// (combatManager::netMsgHandlerPause owns one), and puts the old one back. Sixteen
// bytes: CNetMsgHandler's twelve plus the saved handler pointer.

class CNetMsgHandlerPause : public CNetMsgHandler {
public:
    CNetMsgHandler* m_pNetMsgHandlerSave;
    CNetMsgHandlerPause();
    virtual ~CNetMsgHandlerPause();

    virtual CNetMsg* CheckHandleNet(bool inPopup,
                                                 bool* msgReceived)
    {
        return NULL;
    }

    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg)
    {
        return NULL;
    }
};

// Adventure-map network dispatch.
class CAdvMgrNetMsgHandler : public CNetMsgHandler {
protected:
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg);
    void HandleGiftRequestMsg(CNetMsg* pNetMsg);
    virtual void HandleGiftMsg(CNetMsg* pNetMsg);
    void HandleTradeRequestMsg(CNetMsg* pNetMsg);
};

void HandlePlayerDrop(unsigned long dpid);
void OnPlayerDropUpdateMsg(unsigned long dpid);
void HandlePlayerDead(int deadGuy, bool showMsg);
void HandlePlayerWon(CNetMsg* pNetMsg);
void HandlePlayerLost(CNetMsg* pNetMsg);
void HandleNormalWinMsg(CNetMsg* pNetMsg);

bool GetQueueSize(int toWho, unsigned long& numMsgs, unsigned long& queueSize);
void ReceiveChat(char* cChat, int fromWho);

int TransmitRemoteData(CNetMsg* pMsg, int toWho,
                       bool compressMsg, bool guaranteed);
int TransmitRemoteDataDPID(CNetMsg* pMsg, unsigned long dpidTo,
                           bool compressMsg, bool guaranteed);
CNetMsg* GetRemoteData(bool bRemoveFromBuffer, bool* wasCompressed);
int calc_crc_long(unsigned char* buf, int len);
extern int giEndSequence;
void RemoteCleanup();
void PollRemote();
void SendChat(const char* cChat, int toWho);
bool LobbyLaunchConnect();
extern int giTCPHostStatus;
bool TestIfLobbyLaunched();
extern char gMapName[256];

extern int iMPBaseType;

#endif
