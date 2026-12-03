#ifndef HOMM3_REMOTE_H
#define HOMM3_REMOTE_H

#include "va.h"

#include <deque>

#include "dxplay.h"
#include "inputmgr.h"
#include "textntry.h"
#include "window.h"

class CNetMsg;
class CNetMsgHandler;
class textWidget;
class sample;
class ds_memsample;

// DC's nested char[21][8] type gives this class its complete 0xac-byte
// layout. Retail OnOK independently proves the same 21-byte stride and the
// eight-player bound while inlining the constructor and AddPlayer.
class CHotSeatMan {
public:
    enum {
        MAX_PLAYERS = 8,
        PLAYER_NAME_SIZE = 21
    };
    int playerCount;
    char names[MAX_PLAYERS][PLAYER_NAME_SIZE];

    DC_ADDRESS(0x101da8, 0x1c)
    CHotSeatMan() { Clear(); }

    DC_ADDRESS(0x101dc4, 0x6)
    void Clear() { playerCount = 0; }

    DC_ADDRESS(0x101dcc, 0x34)
    void AddPlayer(const char* sName)
    {
        if (playerCount < MAX_PLAYERS) {
            strcpy(names[playerCount], sName);
            ++playerCount;
        }
    }

    // E:\gamedcs\remote.h:207. The DC build retains this tiny accessor call;
    // inlined in the hot-seat loop.
    DC_ADDRESS(0x147478, 0x28)
    char* GetName(int player)
    {
        if (player >= playerCount)
            return NULL;
        return names[player];
    }
};
SIZE(CHotSeatMan, 0xac);

extern CHotSeatMan* g_hotSeatMan;

// DC publishes this exact 351-byte record and the cdecl varargs Log
// signature.  Retail's global at 0x69d648 and its pushed-this call sites
// prove the PC identity independently.
class CLogFile {
public:

    // E:\gamedcs\remote.h:224
    DC_ADDRESS(0x11f7b4, 0x1c)
    CLogFile(char* sLogFileName)
    {
        strcpy(m_logFileName, sLogFileName);
    }

    // Original: CLogFile::InitLogFile; remote.h:235
    // Both release builds keep the logging hooks empty; they share the
    // no-argument return body.
    DC_ADDRESS(0x0e709c, 0x4)
    void InitLogFile() {}

    // Original: CLogFile::Log; remote.h:249
    DC_ADDRESS(0x070ac4, 0x4)
    MAC_ADDRESS(0x082798, 0x1c)
    void Log(char* format, ...) {}

protected:
    char m_logFileName[351];
};
SIZE(CLogFile, 351);

extern CLogFile logFile;

// DC proves the CDPlayLobby base and names m_pNetMsgHandler. Retail proves the
// pointer at +0xf0: its Dinkumware deque widens the derived state by eight
// bytes relative to DC's +0xe8 layout. The singleton lives at 0x69d808.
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
    // Native public: ?GetRemoteData@CDPlayHeroes@@QAAPAVCNetMsg@@_NPA_N@Z.
    CNetMsg* GetRemoteData(bool removeFromQueue, bool* wasCompressed);
    bool TransmitRemoteData(CNetMsg* pMsg, int toWho,
                            bool compressMsg, bool guaranteed);
    bool TransmitRemoteDataDPID(CNetMsg* pMsg, unsigned long dpidTo,
                                bool compressMsg, bool guaranteed);
    // DC remote.cpp:578. The free transmit wrappers stamp
    // their sender fields and optional compression, then call this retrying
    // DirectPlay sender with the final message buffer.
    bool SendIt(CNetMsg* pMsg, unsigned long dpidTo, bool guaranteed);
    void SetNetMsgHandler(CNetMsgHandler* pNetMsgHandler);
    CNetMsgHandler* GetNetMsgHandler();
    void HandlePlayerDrop(unsigned long dpid);
    void HandleHostXFer();
    void HandleNewPlayer(unsigned long dpid, char* name, void* data, unsigned long size);

protected:
    void QueueMsg(CNetMsg* pNetMsg);
    CNetMsg* CompressMsg(CNetMsg* pNetMsg);
    CNetMsg* UncompressMsg(CNetMsg* pNetMsg);
    bool HandleLowLevelMsg(CNetMsg* pNetMsg);

public:
    friend int TransmitRemoteDataDPID(CNetMsg*, unsigned long,
                                      bool, bool);
    friend int TransmitRemoteData(CNetMsg*, int,
                                  bool, bool);
    CDPlayMsg dpMsg;  // +0x60
    std::deque<CNetMsg*> msgQueue;  // +0x68..+0x97
    char sLocalIPAddress[80];  // +0x98..+0xe7
    unsigned long confirmId;  // +0xe8
    unsigned long currMessageId;  // +0xec

protected:
    CNetMsgHandler* m_pNetMsgHandler;  // +0xf0
};
SIZE(CDPlayHeroes, 0xf4);

extern CDPlayHeroes* g_dPlay;
extern bool g_lobbyLaunched;
extern bool gbMPlayer;
extern bool gbMPlayerHost;
extern char gcTCPAddress[21];

extern "C" const GUID guidHeroes3;

// Retail's chat methods independently prove every offset used here; the
// Dreamcast CodeView field list supplies the source names and the 0x88-byte
// nested record extent.
class CChatManager {
public:
    CChatManager(int maxChatLines);
    ~CChatManager();
    class CChatStr {
    public:
        char m_text[128];
        unsigned long m_killTime;
        unsigned char m_isSystem;
    // Dreamcast ends the 0x88-byte chat record with isSystem at +0x84.
    // The final three bytes align the record; retail uses the same stride.
        char m_paddingAfterIsSystem[3];

        // Mac's array-construction callback clears bytes +0/+0x84 and
        // the deadline at +0x80; its descriptor is at data +0x8918.
        DC_ADDRESS(0x11f7d0, 0xe)
        MAC_ADDRESS(0x212118, 0x14)
        CChatStr()
        {
            m_text[0] = 0;
            m_killTime = 0;
            m_isSystem = 0;
        }
    };
    void Init();
    void ShutDown();
    // CodeView defines these as variadic members (remote.cpp:857..990).
    // On x86 cdecl passes this before format on the stack; retail's caller
    // cleanup and [ebp+8]/[ebp+0xc]/[ebp+0x10] layout preserve that member ABI.
    void __cdecl AddChat(const char* cChatMsg, ...);
    void __cdecl PlayerDropMsg(const char* cChatMsg, ...);
    void __cdecl TurnDurationMsg(const char* cChatMsg, ...);
    void __cdecl SystemMsg(const char* cChatMsg, ...);
    void __cdecl PlayerEnterMsg(const char* cChatMsg, ...);

protected:
    CChatStr* msgArray;  // +0x00
    int currMsg;  // +0x04
    int msgCount;  // +0x08
    char* widgetText;  // +0x0c
    unsigned long pauseTime;  // +0x10
    unsigned char changed;  // +0x14

public:
    // Dreamcast places changed at +0x14 and lastWidget at +0x18,
    // matching retail. These three bytes align the pointer.
    char m_paddingBeforeLastWidget[3];

protected:
    textWidget* lastWidget;  // +0x18
    int maxLines;  // +0x1c
    int position;  // +0x20
    unsigned char chatKilled;  // +0x24

public:
    // Retail retains chatKilled at +0x24 and adds the sample handle
    // at +0x28. Three bytes align that pointer; DC has no such handle.
    char m_paddingBeforeChatMemSample[3];
    // Retail PC adds the live Miles handle that AddChat/TurnDurationMsg
    // reuse. The DC record lacks it: isSysMsg moves from +0x25 to
    // +0x2c, and the five resource pointers move by eight bytes.
    ds_memsample* m_chatMemSample;  // +0x28

protected:
    unsigned char isSysMsg;  // +0x2c

public:
    // The PC isSysMsg byte moves to +0x2c after the new handle.
    // The sample pointer at +0x30 requires these three alignment bytes.
    char m_paddingBeforeChatSample[3];

    void UpdateWidget(textWidget* widget, bool killOld, int numLines);
    void PauseTimeOuts();
    void ResumeTimeOuts();
    void ClearChat();

    // DC remote.h:320-321; inlined in the lobby slider.
    DC_ADDRESS(0x1474a0, 0xc)
    int GetCount() { return msgCount; }

    DC_ADDRESS(0x1474ac, 0xc)
    int GetPosition() { return position; }
    void SetPosition(int newPos);
    void SetMaxLines(int maxChatLines);

    DC_ADDRESS(0x087620, 0x20)
    bool ChatChanged() { return changed || chatKilled; }
    unsigned char HasOldChat();
    unsigned char HasChat();

protected:
    sample* g_chatSample;  // +0x30
    sample* g_playerDropSample;  // +0x34
    sample* g_sysMsgSample;  // +0x38
    sample* g_turnDurSample;  // +0x3c
    sample* g_playerEnterSample;  // +0x40
    void playChatSample(sample* preferred);
    // remote.cpp:1060/1065, DC 0x11c71c/0x11c738; the publics prove
    // protected access. AddChat calls the first canonical helper, while
    // KillOldChat calls the second. Retail expands these source calls.
    int GetNextFreeMsgNbr();
    int GetNextMsgNbr(int msgNbr);
    void KillOldChat();
    void UpdateNewChat();
    void UpdateWidgetText(int numLines, textWidget* widget);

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
static const unsigned long NET_BROADCAST_DPID = 0;
#endif

// Retail vtable 0x640e30. Slots 0..18 are textEntryWidget's exact prefix;
// Dreamcast supplies the seven introduced method names at slots 19..24 and
// proves that this class adds no data (its 0x70-byte extent equals retail's
// textEntryWidget extent). The retail bodies independently confirm the base
// tail offsets: IsOpen reads cursorIndex at +0x58 and the edit actions use
// Text at +0x30.
// Original DC constructor publics use H (int) for colorIndex, while the
// following justification is W4EJustify. Preserve that connected interface.
class CChatEdit : public textEntryWidget {
public:
    CChatEdit(int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight, int textStringSize, char* textString,
              char* textFontName, int colorIndex,
              font::EJustify justification,
              char* backgroundIconName, int backgroundFrame, int textWidgetId, int textWidgetStyle,
              int iReadType, int textInsetX, int textInsetY);
    virtual int onKeyPress(message* msg);  // slot 15
    virtual unsigned char ignoreKey(message* msg);  // slot 16
    virtual void updateScreen();  // slot 19
    virtual int OnEnter(message msg);  // slot 20
    virtual int onEscape(message msg);  // slot 21
    virtual int OnFunctionKey(message msg, int toWho);  // slot 22
    virtual bool IsOpen();  // slot 23
    virtual void sendChat(const char* text, int toWho) = 0;  // slot 24
};

// Dreamcast remote.h proves this intermediate class. Retail constructors for
// both surviving derived editors expand its forwarding ctor into a direct
// CChatEdit call followed by the +0x70 clear.
class CGameChatEdit : public CChatEdit {
public:
    CGameChatEdit(int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight, int textStringSize, char* textString,
                  char* textFontName, int colorIndex,
                  font::EJustify justification, char* backgroundIconName,
                  int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType,
                  int textInsetX, int textInsetY);
    virtual int onKeyPress(message* msg);
    virtual int onEscape(message msg);
    virtual void SendChatCleanup();
    virtual void Activate();
    unsigned char activated;
    char m_paddingAfterActivated[3];
};

// E:\gamedcs\remote.h:441
DC_ADDRESS(0x003028, 0xa0)
inline CGameChatEdit::CGameChatEdit(
    int textWidgetX, int textWidgetY, int textWidgetWidth, int textWidgetHeight, int textStringSize, char* textString, char* textFontName,
    int colorIndex, font::EJustify justification, char* backgroundIconName,
    int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType, int textInsetX,
    int textInsetY)
    : CChatEdit(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight, textStringSize, textString, textFontName, colorIndex, justification,
                backgroundIconName, backgroundFrame, textWidgetId, textWidgetStyle, iReadType,
                textInsetX, textInsetY)
{
    activated = 0;
}

// E:\gamedcs\remote.h:446
VA(0x004021f0, 0x42)
DC_ADDRESS(0x0030c8, 0x48)
MAC_ADDRESS(0x003f8c, 0x74)
inline int CGameChatEdit::onKeyPress(message* msg)
{
    if (activated)
        return CChatEdit::onKeyPress(msg);

    if (GetCharPressed(msg) == KEYCODE_TAB) {
        Activate();
        return 1;
    }
    return 0;
}

// E:\gamedcs\remote.h:460
VA(0x00402240, 0x3C)
DC_ADDRESS(0x003110, 0x68)
MAC_ADDRESS(0x004000, 0xd4)
inline int CGameChatEdit::onEscape(message msg)
{
    activated = 0;
    parentWindow->SetFocus(-1);
    setFocus(false);
    return CChatEdit::onEscape(msg);
}

// E:\gamedcs\remote.h:471
VA(0x00402280, 0x23)
DC_ADDRESS(0x003178, 0x34)
MAC_ADDRESS(0x0040d4, 0x68)
inline void CGameChatEdit::SendChatCleanup()
{
    parentWindow->SetFocus(-1);
    setFocus(false);
    activated = 0;
    draw();
}

// E:\gamedcs\remote.h:479
VA(0x004022b0, 0x2B)
DC_ADDRESS(0x0031ac, 0x40)
MAC_ADDRESS(0x00413c, 0x78)
inline void CGameChatEdit::Activate()
{
    activated = 1;
    setFocus(true);
    parentWindow->SetFocus(id);
    draw();
    updateScreen();
}

// Retail's complete method family proves five unsigned-long lanes at
// +0/+4/+8/+c/+10; Dreamcast CodeView supplies their source names.
class CTurnDuration {
public:
    CTurnDuration();
    void AddTime(unsigned long howMuch);
    // Original IsOn/IsExpired/IsClose publics encode _N bool returns;
    // byte primitive records describe the lowered representation.
    bool IsOn();
    bool IsExpired();
    bool IsClose(unsigned long howClose);
    void Start();
    void Clear();
    void SetDuration(unsigned long ms);
    void CheckForWarning();
    void Pause();
    void Resume();
    friend void __cdecl CChatManager::TurnDurationMsg(const char* cChatMsg, ...);

protected:
    unsigned long m_lastWarned;
    unsigned long m_turnStartTime;
    unsigned long m_currDuration;
    unsigned long m_nextWarning;
    unsigned long m_pauseTime;
};
SIZE(CTurnDuration, 0x14);

extern CTurnDuration g_turnDuration;

// Written together by advManager::StartLocalPlayerTurn (the acting
// player's game position and an armed byte) and read back by
// CAdvMgrNetMsgHandler::HandleNetMsg.
extern unsigned char g_weMoved;

// Retail's constructor/destructor pair stores and tests only this byte;
// Dreamcast supplies the class and member names.
class CHourGlass {
public:
    // Native constructor public: QAA@_N@Z (DC file 0x610863).
    CHourGlass(bool thread);
    ~CHourGlass();
    void Start();
    void Stop();

protected:
    unsigned char m_thread;
};
SIZE(CHourGlass, 1);

void DestroyMsg(CNetMsg* pNetMsg);

// remote.h:537 in DC. This four-byte owner exists solely to release a
// dequeued message on every return arm of the owning dispatcher.
// Its ctor and dtor are header inline in the original and retail expands
// both into their command/remote callers.
class CMessageKill {
public:

    DC_ADDRESS(0x070ac8, 0x6)
    CMessageKill(CNetMsg* pNetMsg) : m_pNetMsg(pNetMsg) {}

    VA(0x00474680, 0xC)
    DC_ADDRESS(0x070ad0, 0x1c)
    MAC_ADDRESS(0x0827b4, 0x5c)  // exact selected header COMDAT
    ~CMessageKill()
    {
        if (m_pNetMsg)
            DestroyMsg(m_pNetMsg);
    }

    DC_ADDRESS(0x070aec, 0x4)
    void SetMessage(CNetMsg* pNetMsg) { m_pNetMsg = pNetMsg; }

protected:
    CNetMsg* m_pNetMsg;
};
SIZE(CMessageKill, 0x4);

// Retail inlines these accessors in the adventure-popup constructor and proves
// m_inPopup at +4. Dreamcast supplies the names, the abort pointer at +8, and
// the polymorphic class identity.
class CNetMsgHandler {
public:
    CNetMsgHandler();
    virtual ~CNetMsgHandler();  // slot 0
    virtual CNetMsg* CheckHandleNet(bool inPopup,
                                    bool* msgReceived);  // slot 1

    // ?IsInPopup@CNetMsgHandler@@QAA_NXZ, ?SetInPopup@CNetMsgHandler@@QAAX_N@Z
    // and ?CheckHandleNet@CNetMsgHandler@@UAAPAVCNetMsg@@_NPA_N@Z prove the
    // bool flag, parameter and out-parameter.
    DC_ADDRESS(0x0201e8, 0x10)
    bool IsInPopup() { return m_inPopup; }

    // E:\gamedcs\remote.h:629
    VA(0x00557900, 0x4)
    DC_ADDRESS(0x0201f8, 0xc)
    MAC_ADDRESS(0x2155ec, 0x8)
    virtual CNetMsg* GetAbortPopupMsg()
    {
        return m_pAbortPopupMsg;
    }

    VA(0x00555150, 0x1C)  // anchor-vtable (slot 2 call of 0x640f14)
    DC_ADDRESS(0x11f7e0, 0x2c)
    void Copy(CNetMsgHandler* pOtherNetMsgHandler)
    {
        m_inPopup = pOtherNetMsgHandler->IsInPopup();
        m_pAbortPopupMsg = pOtherNetMsgHandler->GetAbortPopupMsg();
    }
    void SetAbortPopupMsg(CNetMsg* pNetMsg);

    DC_ADDRESS(0x020204, 0x16)
    void SetInPopup(bool b) { m_inPopup = b; }

protected:
    // A pure virtual may still have an out-of-line definition: the vtable
    // keeps _purecall in slot 3, while two direct base-qualified dispatcher
    // calls land on that definition.

    // PROTECTED, not private: CAdvMgrNetMsgHandler::HandleNetMsg's defer
    // arms store the abort message directly at nine sites rather than
    // through SetAbortPopupMsg.
    bool m_inPopup;  // +0x04
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg) = 0;  // slot 3
    char m_paddingBeforeAbortPopupMsg[3];
    CNetMsg* m_pAbortPopupMsg;  // +0x08
};
SIZE(CNetMsgHandler, 0x0c);

// CNetMsgHandlerPause - the scoped handler that parks whatever handler the
// network singleton is carrying, installs itself for the life of a modal
// dialog (remotedlg.h's three dialogs embed one) or a combat
// (combatManager::netMsgHandlerPause owns one), and puts the old one back. Sixteen
// bytes: CNetMsgHandler's twelve plus the saved handler pointer.

// The vtable is CNetMsgHandler's four slots, so the class introduces
// nothing: the scalar deleting destructor, the CheckHandleNet override, the
// inherited GetAbortPopupMsg, and the HandleNetMsg override. Both overrides
// return zero - the pause semantics are to swallow everything - and both are
// header-origin COMDATs, emitted beside CNetMsgHandler::Copy.
class CNetMsgHandlerPause : public CNetMsgHandler {
public:
    CNetMsgHandler* m_pNetMsgHandlerSave;  // +0x0c
    CNetMsgHandlerPause();
    virtual ~CNetMsgHandlerPause();

    // E:\gamedcs\remote.h:658
    VA(0x00555170, 0x5)
    DC_ADDRESS(0x11f80c, 0x4)
    MAC_ADDRESS(0x215e1c, 0x8)
    virtual CNetMsg* CheckHandleNet(bool inPopup,
                                                 bool* msgReceived)
    {
        return NULL;
    }

    // E:\gamedcs\remote.h:659
    VA(0x00555180, 0x5)
    DC_ADDRESS(0x11f810, 0x4)
    MAC_ADDRESS(0x215e24, 0x8)
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg)
    {
        return NULL;
    }
};
SIZE(CNetMsgHandlerPause, 0x10);

// Adventure-map network dispatch. Retail's gift handler reads the inherited
// m_inPopup byte through IsInPopup; the DC roster supplies the class and
// method names but no additional data members.
class CAdvMgrNetMsgHandler : public CNetMsgHandler {
protected:
    virtual CNetMsg* HandleNetMsg(CNetMsg* pNetMsg);
    void HandleGiftRequestMsg(CNetMsg* pNetMsg);
    virtual void HandleGiftMsg(CNetMsg* pNetMsg);
    void HandleTradeRequestMsg(CNetMsg* pNetMsg);
};
SIZE(CAdvMgrNetMsgHandler, 0x0c);

void HandlePlayerDrop(unsigned long dpid);
void OnPlayerDropUpdateMsg(unsigned long dpid);
void HandlePlayerDead(int deadGuy, unsigned char showMsg);
void HandlePlayerWon(CNetMsg* pNetMsg);
void HandlePlayerLost(CNetMsg* pNetMsg);
void HandleNormalWinMsg(CNetMsg* pNetMsg);

unsigned char GetQueueSize(int toWho, unsigned long& numMsgs, unsigned long& queueSize);
void ReceiveChat(char* cChat, int fromWho);

int TransmitRemoteData(CNetMsg* pMsg, int toWho,
                       bool compressMsg, bool guaranteed);
int TransmitRemoteDataDPID(CNetMsg* pMsg, unsigned long dpidTo,
                           bool compressMsg, bool guaranteed);
// Native public: ?GetRemoteData@@YAPAVCNetMsg@@_NPA_N@Z.
CNetMsg* GetRemoteData(bool bRemoveFromBuffer, bool* wasCompressed);
unsigned long calc_crc_long(const unsigned char* buf, unsigned len);
// DC remote.cpp:1411, dc 0x11ce68; retail ReceiveSaveGame keeps this
// cleanup boundary out of line on both fatal in-game receive paths.
// Retail .bss 0x699510, Dreamcast's giEndSequence, in kb.obj's
// name-ordered run (kb.cpp owns the definition). The kb.obj adjudicator
// sets it beside gbGameOver on every terminal path; remote.cpp reads it.
extern int giEndSequence;
void RemoteCleanup();
void PollRemote();
void SendChat(const char* cChat, int toWho);
unsigned char LobbyLaunchConnect();
// Dreamcast names this network-launch state directly; retail oldmain tests
// it only while handling the missing-CD startup result.
extern int giTCPHostStatus;
bool TestIfLobbyLaunched();
// Dreamcast publishes the owning remote.obj buffer and Complete's tutorial
// setup copies its selected filename here before loading the map header.
extern char gMapName[256];

extern int iMPBaseType;

#endif  /* HOMM3_REMOTE_H */
