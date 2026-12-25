#ifndef HOMM3_REMOTE_H
#define HOMM3_REMOTE_H

#include "va.h"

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

    DC_ADDRESS(0x101da8, 0x1c)
    DC_LOC(186, 4)
    CHotSeatMan() { Clear(); }

    DC_ADDRESS(0x101dc4, 0x6)
    DC_LOC(192, 2)
    void Clear() { playerCount = 0; }

    DC_ADDRESS(0x101dcc, 0x34)
    DC_LOC(197, 8)
    void AddPlayer(const char* sName)
    {
        if (playerCount >= kNumPlayers)
            return;
        strcpy(names[playerCount], sName);
        ++playerCount;
    }

    DC_ADDRESS(0x147478, 0x28)
    DC_LOC(207, 6)
    char* GetName(int player)
    {
        if (player >= playerCount)
            return NULL;
        return names[player];
    }
};
SIZE(CHotSeatMan, 0xac);

extern CHotSeatMan* pHotSeatMan;

// The release builds remember the log filename but leave both logging
// hooks empty.
class CLogFile {
public:
    DC_ADDRESS(0x11f7b4, 0x1c)
    DC_LOC(224, 4)
    CLogFile(char* sLogFileName)
    {
        strcpy(m_logFileName, sLogFileName);
    }

    // Evidence: Dreamcast declares this setter. No body is known.
    void SetLogFileName(char* sLogFileName);

    DC_ADDRESS(0x0e709c, 0x4)
    DC_LOC(235, 11)  // DC stub
    void InitLogFile() {}

    DC_ADDRESS(0x070ac4, 0x4)
    MAC_ADDRESS(0x082798, 0x1c)
    DC_LOC(249, 25)  // DC stub
    void Log(char* format, ...) {}

protected:
    char m_logFileName[351];
};
SIZE(CLogFile, 351);

extern CLogFile logFile;

// DirectPlay delivers system events and player messages through the
// same receive loop. Messages that need game logic wait in msgQueue.
//
// Evidence: the Windows deque is eight bytes larger than Dreamcast's.
// The handler pointer follows the message IDs at +0xf0 in Windows.
class CDPlayHeroes : public CDPlayLobby {
public:
    CDPlayMsg dpMsg;  // +0x60
    std::deque<CNetMsg*> msgQueue;  // +0x68..+0x97
    char sLocalIPAddress[80];  // +0x98..+0xe7
    unsigned long confirmId;  // +0xe8
    unsigned long currMessageId;  // +0xec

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
    CNetMsgHandler* m_pNetMsgHandler;  // +0xf0

    void HandleHostXFer();
    void HandleNewPlayer(unsigned long dpid, char* name, void* data, unsigned long size);

    void QueueMsg(CNetMsg* pNetMsg);
    // Evidence: Dreamcast declares both checks. No bodies are known.
    bool IsValidMsg(CNetMsg* pNetMsg);
    bool IsMessageQueued(CNetMsg* pNetMsg);
    CNetMsg* CompressMsg(CNetMsg* pNetMsg);
    CNetMsg* UncompressMsg(CNetMsg* pNetMsg);
    bool HandleLowLevelMsg(CNetMsg* pNetMsg);
};
SIZE(CDPlayHeroes, 0xf4);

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
        DC_ADDRESS(0x11f7d0, 0xe)
        MAC_ADDRESS(0x212118, 0x14)
        DC_LOC(291, 6)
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

    DC_ADDRESS(0x1474a0, 0xc)
    DC_LOC(320, 1)
    int GetCount() { return msgCount; }

    DC_ADDRESS(0x1474ac, 0xc)
    DC_LOC(321, 1)
    int GetPosition() { return position; }
    void SetPosition(int newPos);
    void SetMaxLines(int maxChatLines);

    DC_ADDRESS(0x087620, 0x20)
    DC_LOC(326, 1)
    bool ChatChanged() { return changed || chatKilled; }
    bool HasOldChat();

protected:
    CChatStr* msgArray;  // +0x00
    int currMsg;  // +0x04
    int msgCount;  // +0x08
    char* widgetText;  // +0x0c
    unsigned long pauseTime;  // +0x10
    bool changed;  // +0x14

    textWidget* lastWidget;  // +0x18
    int maxLines;  // +0x1c
    int position;  // +0x20
    bool chatKilled;  // +0x24
    // The sample handle prevents two chat sounds playing at once.
    //
    // Evidence: Windows and Mac use this extra handle at +0x28.
    // Dreamcast places isSysMsg directly after chatKilled.
    _SAMPLE* m_chatMemSample;  // +0x28
    bool isSysMsg;  // +0x2c

    sample* g_chatSample;  // +0x30
    sample* g_playerDropSample;  // +0x34
    sample* g_sysMsgSample;  // +0x38
    sample* g_turnDurSample;  // +0x3c
    sample* g_playerEnterSample;  // +0x40
    int GetNextFreeMsgNbr();
    int GetNextMsgNbr(int msgNbr);
    void KillOldChat();
    void UpdateWidgetText(int numLines, textWidget* widget);
    void UpdateNewChat();

};
SIZE(CChatManager::CChatStr, 0x88);
SIZE(CChatManager, 0x44);

extern CChatManager chatMan;

enum ENetMessageRecipient {
    NET_MESSAGE_RECIPIENT_ALL = 0x7f
};

// DirectPlay's DPID_ALLPLAYERS is zero; the Mac network build uses -1.
#if defined(HOMM3_TARGET_MAC)
static const unsigned long NET_BROADCAST_DPID = 0xffffffffUL;
#else
static const unsigned long NET_BROADCAST_DPID = DPID_ALLPLAYERS;
#endif

// Enter broadcasts. F1 through F8 send to individual player slots.
// Subclasses supply the sender and can reject keys before editing.
//
// Evidence: the six added virtuals occupy slots 19 through 24.
// Dreamcast gives int for the color and font::EJustify for alignment.
class CChatEdit : public textEntryWidget {
public:
    CChatEdit(int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight, int textStringSize, char* textString,
              char* textFontName, int colorIndex,
              font::EJustify justification,
              char* backgroundIconName, int backgroundFrame, int textWidgetId, int textWidgetStyle,
              int iReadType, int textInsetX, int textInsetY);
    virtual void UpdateScreen();  // slot 19
    virtual int OnKeyPress(message& msg);  // slot 15
    virtual int OnEnter(message msg);  // slot 20
    virtual int OnEscape(message msg);  // slot 21
    virtual int OnFunctionKey(message msg, int toWho);  // slot 22
    virtual bool IsOpen();  // slot 23
    virtual void SendChat(const char* text, int toWho) = 0;  // slot 24
    virtual bool IgnoreKey(message& msg);  // slot 16
};

// In-game chat takes focus on Tab and releases it on Escape or send.
class CGameChatEdit : public CChatEdit {
public:
    DC_ADDRESS(0x003028, 0xa0)
    DC_LOC(441, 3)
    CGameChatEdit(
        int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight,
        int textStringSize, char* textString, char* textFontName,
        int colorIndex, font::EJustify justification, char* backgroundIconName,
        int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType, int textInsetX,
        int textInsetY)
        : CChatEdit(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                    textStringSize, textString, textFontName, colorIndex, justification,
                    backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle, iReadType,
                    textInsetX, textInsetY)
    {
        activated = false;
    }

    VA(0x004021f0, 0x42)
    DC_ADDRESS(0x0030c8, 0x48)
    MAC_ADDRESS(0x003f8c, 0x74)
    DC_LOC(446, 8)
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

    VA(0x00402240, 0x3C)
    DC_ADDRESS(0x003110, 0x68)
    MAC_ADDRESS(0x004000, 0xd4)
    DC_LOC(460, 8)
    virtual int OnEscape(message msg)
    {
        activated = false;
        parentWindow->SetFocus(NO_WIDGET_ID);
        SetFocus(false);
        return CChatEdit::OnEscape(msg);
    }

    VA(0x00402280, 0x23)
    DC_ADDRESS(0x003178, 0x34)
    MAC_ADDRESS(0x0040d4, 0x68)
    DC_LOC(471, 6)
    virtual void SendChatCleanup()
    {
        parentWindow->SetFocus(NO_WIDGET_ID);
        SetFocus(false);
        activated = false;
        Draw();
    }

    VA(0x004022b0, 0x2B)
    DC_ADDRESS(0x0031ac, 0x40)
    MAC_ADDRESS(0x00413c, 0x78)
    DC_LOC(479, 11)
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
SIZE(CTurnDuration, 0x14);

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
SIZE(CHourGlass, 1);

void DestroyMsg(CNetMsg* pNetMsg);

// A dispatcher owns the dequeued message until it returns or hands the
// message to another handler. SetMessage(NULL) releases that ownership.
class CMessageKill {
public:
    // Evidence: Dreamcast declares this overload. No known caller uses it.
    CMessageKill();

    DC_ADDRESS(0x070ac8, 0x6)
    DC_LOC(537, 4)
    CMessageKill(CNetMsg* pNetMsg) : m_pNetMsg(pNetMsg) {}

    VA(0x00474680, 0xC)
    DC_ADDRESS(0x070ad0, 0x1c)
    MAC_ADDRESS(0x0827b4, 0x5c)
    DC_LOC(548, 4)
    ~CMessageKill()
    {
        if (m_pNetMsg)
            DestroyMsg(m_pNetMsg);
    }

    DC_ADDRESS(0x070aec, 0x4)
    DC_LOC(554, 2)  // DC stub
    void SetMessage(CNetMsg* pNetMsg) { m_pNetMsg = pNetMsg; }

protected:
    CNetMsg* m_pNetMsg;
};
SIZE(CMessageKill, 0x4);

// A message that needs the adventure map can wait for an open popup
// to close. Copy carries that pending message across a handler change.
class CNetMsgHandler {
public:
    CNetMsgHandler();
    virtual ~CNetMsgHandler();  // slot 0
    virtual CNetMsg* CheckHandleNet(bool inPopup,
                                    bool* msgReceived);  // slot 1

    DC_ADDRESS(0x0201e8, 0x10)
    DC_LOC(628, 1)
    bool IsInPopup() { return m_inPopup; }

    virtual CNetMsg* GetAbortPopupMsg();

    VA(0x00555150, 0x1C)
    DC_ADDRESS(0x11f7e0, 0x2c)
    DC_LOC(632, 4)
    void Copy(CNetMsgHandler* pOtherNetMsgHandler)
    {
        m_inPopup = pOtherNetMsgHandler->IsInPopup();
        m_pAbortPopupMsg = pOtherNetMsgHandler->GetAbortPopupMsg();
    }
    void SetAbortPopupMsg(CNetMsg* pNetMsg);

    DC_ADDRESS(0x020204, 0x16)
    DC_LOC(638, 1)
    void SetInPopup(bool b) { m_inPopup = b; }

protected:
    // Derived handlers defer a message by storing its pointer here.
    bool m_inPopup;  // +0x04
    CNetMsg* m_pAbortPopupMsg;  // +0x08
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg) = 0;  // slot 3
};
SIZE(CNetMsgHandler, 0x0c);

// While combat or a wait dialog handles messages directly, leave the
// queue alone. On exit restore the previous handler and its popup state.
class CNetMsgHandlerPause : public CNetMsgHandler {
public:
    CNetMsgHandler* m_pNetMsgHandlerSave;  // +0x0c
    CNetMsgHandlerPause();
    virtual ~CNetMsgHandlerPause();

    VA(0x00555170, 0x5)
    DC_ADDRESS(0x11f80c, 0x4)
    MAC_ADDRESS(0x215e1c, 0x8)
    DC_LOC(658, 1)  // DC stub
    virtual CNetMsg* CheckHandleNet(bool inPopup,
                                    bool* msgReceived)
    {
        return NULL;
    }

    VA(0x00555180, 0x5)
    DC_ADDRESS(0x11f810, 0x4)
    MAC_ADDRESS(0x215e24, 0x8)
    DC_LOC(659, 1)  // DC stub
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg)
    {
        return NULL;
    }
};
SIZE(CNetMsgHandlerPause, 0x10);

class CAdvMgrNetMsgHandler : public CNetMsgHandler {
public:
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg);
protected:
    void HandleGiftRequestMsg(CNetMsg* pNetMsg);
    virtual void HandleGiftMsg(CNetMsg* pNetMsg);
    void HandleTradeRequestMsg(CNetMsg* pNetMsg);
};
SIZE(CAdvMgrNetMsgHandler, 0x0c);

// The waiting dialogs add animation to the text dialog.
//
// Evidence: Dreamcast lists these classes in remote.h. The Windows
// text dialog widens the base by eight bytes, moving m_lastTick to
// +0x58. The unusual iHighIDtrue spelling survives at DC 0x11d5dc.
class CAnimatedDlg : public CTextDialog {
public:
    CAnimatedDlg();
    virtual ~CAnimatedDlg();
    virtual bool Setup(const char* cText, font* pFont,
                       const char* sSprite, int seq);  // slot 13
    virtual void CalcDimensions(const char* cText, font* pFont,
                                int& winX, int& winY,
                                int& winWidth, int& winHeight);  // slot 12
    virtual int handle_message(message& msg);  // slot 3
    virtual void DrawWindow(bool update, int iLowID = MIN_WIDGET_ID,
                            int iHighIDtrue = MAX_WIDGET_ID);  // slot 5
    void TickAnimation();
    void DrawSprite();

protected:
    unsigned long m_lastTick;  // +0x58
    int m_spriteX;  // +0x5c
    int m_spriteY;  // +0x60
    int m_spriteFrame;  // +0x64
    int m_seq;  // +0x68
    const char* m_sSprite;  // +0x6c
    bool m_palUpdated;  // +0x70
    CSprite* m_pSprite;  // +0x74

    void CalcSpriteDimensions(CSprite* pSprite, int& maxWidth,
                              int& maxHeight, int& minY);
};
SIZE(CAnimatedDlg, 0x78);

class CLevelPickWaitDlg : public CAnimatedDlg {
public:
    int m_fromWho;  // +0x78
    CNetMsgHandlerPause m_netMsgHandler;  // +0x7c
    // On a drop, DoCombat resumes the level check locally.
    bool m_playerDropped;  // +0x8c
    CLevelPickWaitDlg();
    void WaitForLevels(int fromWho);
    virtual int handle_message(message& msg);  // slot 3

protected:
    int OnPlayerDrop(CNetMsg* pNetMsg, message& msg);
    void OnHeroLevelUpdate(CNetMsg* pNetMsg);
};
SIZE(CLevelPickWaitDlg, 0x90);

class CWaitForRemoteBattleDlg : public CAnimatedDlg {
public:
    int m_playerPos;  // +0x78
    // The desktop game receives the combat data into the dialog itself.
    //
    // Evidence: Dreamcast has the pointer alone. The Windows constructor
    // starts the by-value message at +0x80 and leaves the pointer alone.
    CCombatInitMsg* m_pCombatInitMsg;
    CCombatInitMsg m_combatInitMsg;  // +0x80
    CNetMsgHandlerPause m_netMsgHandler;  // +0xbc0
    bool m_combatInitMsgReceived;  // +0xbd0

    CWaitForRemoteBattleDlg();
    void Wait(int playerPos);
    virtual int handle_message(message& msg);  // slot 3

protected:
    int OnPlayerDrop(CNetMsg* pNetMsg, message& msg);
};
SIZE(CWaitForRemoteBattleDlg, 0xbd8);

// The saved rectangle can be restored repeatedly between draws.
class CSaveScreen : public Bitmap16Bit {
public:
    CSaveScreen(int w, int h);
    void Save(int x, int y);
    void Restore(bool updateScreen);
    bool IsSaved();

protected:
    bool screenSaved;  // +0x38
    int m_x;  // +0x3c
    int m_y;  // +0x40
};
SIZE(CSaveScreen, 0x44);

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
    int m_x;  // +0x00
    int m_y;  // +0x04
    int m_lastFrame;  // +0x08
    bool m_started;  // +0x0c
    bool m_sending;  // +0x0d
    bool m_drawText;  // +0x0e
    CSaveScreen* m_saveScreen;  // +0x10
    void DrawCurrentFrame();
};
SIZE(CGameTransferSmack, 0x14);

class CGameTransferDlg : public CTextDialog {
public:
    CGameTransferSmack smack;  // +0x58
    CGameTransferDlg(bool sending);
    virtual void CalcDimensions(const char* cText, font* pFont,
                                int& winX, int& winY,
                                int& winWidth, int& winHeight);  // slot 12

protected:
    bool m_sending;  // +0x6c
};
SIZE(CGameTransferDlg, 0x70);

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
// The outcome selects the end sequence after a remote win or loss.
extern int giEndSequence;
void RemoteCleanup();
void PollRemote();
void SendChat(const char* cChat, int toWho);
bool LobbyLaunchConnect();
extern int giTCPHostStatus;
bool TestIfLobbyLaunched();

extern int iMPBaseType;

#endif  /* HOMM3_REMOTE_H */
