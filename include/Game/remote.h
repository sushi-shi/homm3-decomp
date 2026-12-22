#ifndef HOMM3_REMOTE_H
#define HOMM3_REMOTE_H

#include <deque>

#include "bitmap16.h"
#include "dialogbox.h"
#include "dxplay.h"
#include "inputmgr.h"
#include "playercount.h"
#include "struct.h"
#include "textntry.h"
#include "netmsg.h"

class CNetMsgHandler;
class textWidget;
class sample;
struct _SAMPLE;  // Miles HSAMPLE (Mss.h)

// The setup window collects up to eight names in hot-seat turn order.
// Each name has room for twenty characters and a terminator.
class CHotSeatMan {
public:
    enum {
        PLAYER_NAME_SIZE = kMaxPlayerNameLength + 1
    };
    int playerCount;
    char names[kNumPlayers][PLAYER_NAME_SIZE];

    CHotSeatMan() { Clear(); }

    void Clear() { playerCount = 0; }

    void AddPlayer(const char* sName)
    {
        if (playerCount >= kNumPlayers)
            return;
        strcpy(names[playerCount], sName);
        ++playerCount;
    }

    char* GetName(int player)
    {
        if (player >= playerCount)
            return NULL;
        return names[player];
    }
};

extern CHotSeatMan* pHotSeatMan;

// The release builds remember the log filename but leave both logging
// hooks empty.
class CLogFile {
public:
    CLogFile(const char* sLogFileName)
    {
        strcpy(m_logFileName, sLogFileName);
    }

    void SetLogFileName(const char* sLogFileName);

    void InitLogFile() {}

    void Log(const char* format, ...) {}

protected:
    char m_logFileName[351];
};

extern CLogFile logFile;

// DirectPlay delivers system events and player messages through the
// same receive loop. Messages that need game logic wait in msgQueue.
class CDPlayHeroes : public CDPlayLobby {
public:
    CDPlayMsg dpMsg;
    std::deque<CNetMsg*> msgQueue;
    char sLocalIPAddress[80];
    unsigned long confirmId;
    unsigned long currMessageId;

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
    // A peek leaves the queued packet in place. If it is compressed,
    // the returned message is a separate allocation.
    CNetMsg* GetRemoteData(bool removeFromQueue, bool* wasCompressed);
    bool TransmitRemoteData(CNetMsg* pMsg, int toWho,
                            bool compressMsg, bool guaranteed);
    bool TransmitRemoteDataDPID(CNetMsg* pMsg, unsigned long dpidTo,
                                bool compressMsg, bool guaranteed);
    bool SendIt(CNetMsg* pMsg, unsigned long dpidTo, bool guaranteed);
    void SetNetMsgHandler(CNetMsgHandler* pNetMsgHandler);
    CNetMsgHandler* GetNetMsgHandler();
    void HandlePlayerDrop(unsigned long dpid);

protected:
    CNetMsgHandler* m_pNetMsgHandler;

    void HandleHostXFer();
    void HandleNewPlayer(unsigned long dpid, char* name, void* data, unsigned long size);

    void QueueMsg(CNetMsg* pNetMsg);
    bool IsValidMsg(CNetMsg* pNetMsg);
    bool IsMessageQueued(CNetMsg* pNetMsg);
    CNetMsg* CompressMsg(CNetMsg* pNetMsg);
    CNetMsg* UncompressMsg(CNetMsg* pNetMsg);
    bool HandleLowLevelMsg(CNetMsg* pNetMsg);
};

extern CDPlayHeroes* pDPlay;
extern CNetPlayerInfo gsThisNetPlayerInfo;
extern bool g_lobbyLaunched;
extern bool gbMPlayer;
extern bool gbMPlayerHost;
extern char gcTCPAddress[21];

extern "C" const GUID GUID_Heroes3;

// Chat history uses a circular array. position counts from the oldest
// message while currMsg is that message's physical slot.
class CChatManager {
public:
    class CChatStr {
    public:
        char sText[CHAT_LINE_LIMIT + 1];
        unsigned long killTime;
        bool isSystem;
        CChatStr()
        {
            sText[0] = 0;
            killTime = 0;
            isSystem = false;
        }
    };

    CChatManager(int maxChatLines);
    ~CChatManager();
    void Init();
    void ShutDown();
    void __cdecl AddChat(const char* cChatMsg, ...);
    void __cdecl SystemMsg(const char* cChatMsg, ...);
    void __cdecl TurnDurationMsg(const char* cChatMsg, ...);
    void __cdecl PlayerDropMsg(const char* cChatMsg, ...);
    void __cdecl PlayerEnterMsg(const char* cChatMsg, ...);
    void PlayChatSound(sample* preferred);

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
    // The sample handle prevents two chat sounds playing at once.
    _SAMPLE* m_chatMemSample;
    bool isSysMsg;

    sample* g_chatSample;
    sample* g_playerDropSample;
    sample* g_sysMsgSample;
    sample* g_turnDurSample;
    sample* g_playerEnterSample;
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

static const unsigned long NET_BROADCAST_DPID = DPID_ALLPLAYERS;

// Enter broadcasts. F1 through F8 send to individual player slots.
// Subclasses supply the sender and can reject keys before editing.
class CChatEdit : public textEntryWidget {
public:
    CChatEdit(int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight, int textStringSize, const char* textString,
              const char* textFontName, int colorIndex,
              font::EJustify justification,
              const char* backgroundIconName, int backgroundFrame, int textWidgetId, int textWidgetStyle,
              int iReadType, int textInsetX, int textInsetY);
    virtual void UpdateScreen();
    virtual int OnKeyPress(message& msg);
    virtual int OnEnter(message msg);
    virtual int OnEscape(message msg);
    virtual int OnFunctionKey(message msg, int toWho);
    virtual bool IsOpen();
    virtual void SendChat(const char* text, int toWho) = 0;
    virtual bool IgnoreKey(message& msg);
};

// In-game chat takes focus on Tab and releases it on Escape or send.
class CGameChatEdit : public CChatEdit {
public:
    CGameChatEdit(
        int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight,
        int textStringSize, const char* textString, const char* textFontName,
        int colorIndex, font::EJustify justification, const char* backgroundIconName,
        int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType, int textInsetX,
        int textInsetY)
        : CChatEdit(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                    textStringSize, textString, textFontName, colorIndex, justification,
                    backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle, iReadType,
                    textInsetX, textInsetY)
    {
        activated = false;
    }

    virtual int OnKeyPress(message& msg)
    {
        if (activated)
            return CChatEdit::OnKeyPress(msg);

        if (GetCharPressed(msg) == KEYCODE_TAB) {
            Activate();
            return 1;
        }
        return 0;
    }

    virtual int OnEscape(message msg)
    {
        activated = false;
        parentWindow->SetFocus(NO_WIDGET_ID);
        SetFocus(false);
        return CChatEdit::OnEscape(msg);
    }

    virtual void SendChatCleanup()
    {
        parentWindow->SetFocus(NO_WIDGET_ID);
        SetFocus(false);
        activated = false;
        Draw();
    }

    virtual void Activate()
    {
        activated = true;
        SetFocus(true);
        parentWindow->SetFocus(id);
        Draw();
        UpdateScreen();
    }

protected:
    bool activated;
};

// The turn clock keeps times and intervals in milliseconds. A paused
// clock resumes by moving both the turn start and the last warning.
class CTurnDuration {
public:
    enum { MS_PER_SECOND = 1000, MS_PER_MINUTE = 60 * MS_PER_SECOND };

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
    unsigned long m_lastWarned;
    unsigned long m_turnStartTime;
    unsigned long m_currDuration;
    unsigned long m_nextWarning;
    unsigned long m_pauseTime;

    void AddTime(unsigned long howMuch);
};

extern CTurnDuration g_turnDuration;

// InitRemote clears this flag. If a player drops after the local
// turn starts, advance to the next player. Otherwise start the
// local turn.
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

// A dispatcher owns the dequeued message until it returns or hands the
// message to another handler. SetMessage(NULL) releases that ownership.
class CMessageKill {
public:
    CMessageKill();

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

// A message that needs the adventure map can wait for an open popup
// to close. Copy carries that pending message across a handler change.
class CNetMsgHandler {
public:
    CNetMsgHandler();
    virtual ~CNetMsgHandler();
    virtual CNetMsg* CheckHandleNet(bool inPopup,
                                    bool* msgReceived);

    bool IsInPopup() { return m_inPopup; }

    virtual CNetMsg* GetAbortPopupMsg();

    void Copy(CNetMsgHandler* pOtherNetMsgHandler)
    {
        m_inPopup = pOtherNetMsgHandler->IsInPopup();
        m_pAbortPopupMsg = pOtherNetMsgHandler->GetAbortPopupMsg();
    }
    void SetAbortPopupMsg(CNetMsg* pNetMsg);

    void SetInPopup(bool b) { m_inPopup = b; }

protected:
    // Derived handlers defer a message by storing its pointer here.
    bool m_inPopup;
    CNetMsg* m_pAbortPopupMsg;
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg) = 0;
};

// While combat or a wait dialog handles messages directly, leave the
// queue alone. On exit restore the previous handler and its popup state.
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

class CAdvMgrNetMsgHandler : public CNetMsgHandler {
public:
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg);
protected:
    void HandleGiftRequestMsg(CNetMsg* pNetMsg);
    virtual void HandleGiftMsg(CNetMsg* pNetMsg);
    void HandleTradeRequestMsg(CNetMsg* pNetMsg);
};

// The waiting dialogs add animation to the text dialog.
class CAnimatedDlg : public CTextDialog {
public:
    CAnimatedDlg();
    virtual ~CAnimatedDlg();
    using CTextDialog::Setup;
    virtual bool Setup(const char* cText, font* pFont,
                       const char* sSprite, int seq);
    virtual void CalcDimensions(const char* cText, font* pFont,
                                int& winX, int& winY,
                                int& winWidth, int& winHeight);
    virtual int handle_message(message& msg);
    virtual void DrawWindow(bool update, int iLowID = MIN_WIDGET_ID,
                            int iHighIDtrue = MAX_WIDGET_ID);
    void TickAnimation();
    void DrawSprite();

protected:
    unsigned long m_lastTick;
    int m_spriteX;
    int m_spriteY;
    int m_spriteFrame;
    int m_seq;
    const char* m_sSprite;
    bool m_palUpdated;
    CSprite* m_pSprite;

    void CalcSpriteDimensions(CSprite* pSprite, int& maxWidth,
                              int& maxHeight, int& minY);
};

class CLevelPickWaitDlg : public CAnimatedDlg {
public:
    int m_fromWho;
    CNetMsgHandlerPause m_netMsgHandler;
    // On a drop, DoCombat resumes the level check locally.
    bool m_playerDropped;
    CLevelPickWaitDlg();
    void WaitForLevels(int fromWho);
    virtual int handle_message(message& msg);

protected:
    int OnPlayerDrop(CNetMsg* pNetMsg, message& msg);
    void OnHeroLevelUpdate(CNetMsg* pNetMsg);
};

class CWaitForRemoteBattleDlg : public CAnimatedDlg {
public:
    int m_playerPos;
    // The desktop game receives the combat data into the dialog itself.
    CCombatInitMsg* m_pCombatInitMsg;
    CCombatInitMsg m_combatInitMsg;
    CNetMsgHandlerPause m_netMsgHandler;
    bool m_combatInitMsgReceived;

    CWaitForRemoteBattleDlg();
    void Wait(int playerPos);
    virtual int handle_message(message& msg);

protected:
    int OnPlayerDrop(CNetMsg* pNetMsg, message& msg);
};

// The saved rectangle can be restored repeatedly between draws.
class CSaveScreen : public Bitmap16Bit {
public:
    CSaveScreen(int w, int h);
    void Save(int x, int y);
    void Restore(bool updateScreen);
    bool IsSaved();

protected:
    bool screenSaved;
    int m_x;
    int m_y;
};

// The transfer animation can run over the map or inside the dialog.
class CGameTransferSmack {
public:
    // The map uses a fixed origin. The dialog positions the movie itself.
    enum {
        MAP_X = 622,
        MAP_Y = 403,
        MOVIE_SIZE = 160
    };

    CGameTransferSmack();
    ~CGameTransferSmack();
    void Setup(int x, int y, bool sending, bool drawText);
    void Start();
    void SetPercentage(float pct);
    void Stop();
    void SaveScreen();
    void RestoreScreen();

protected:
    int m_x;
    int m_y;
    int m_lastFrame;
    bool m_started;
    bool m_sending;
    bool m_drawText;
    CSaveScreen* m_saveScreen;
    void DrawCurrentFrame();
};

class CGameTransferDlg : public CTextDialog {
public:
    CGameTransferSmack smack;
    CGameTransferDlg(bool sending);
    virtual void CalcDimensions(const char* cText, font* pFont,
                                int& winX, int& winY,
                                int& winWidth, int& winHeight);

protected:
    bool m_sending;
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
int calc_crc_long(unsigned char* buffer, int len);
// Milliseconds since a moment of the clock, for the waits of a network
// game. The original took the signed difference, so a moment ahead of the
// clock (a start of 0 after 24.8 days without a reboot, or a clock set
// back) never counted as passed and the waits stopped animating and
// sending. With HD+ such a moment counts as long past.
long NetElapsedSince(unsigned long time);
// The outcome selects the end sequence after a remote win or loss.
extern int giEndSequence;
void RemoteCleanup();
void PollRemote();
void SendChat(const char* cChat, int toWho);
bool LobbyLaunchConnect();
extern int giTCPHostStatus;
bool TestIfLobbyLaunched();

extern int iMPBaseType;

#endif
