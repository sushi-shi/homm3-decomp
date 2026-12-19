#ifndef HOMM3_MULTIPLAYERWINDOW_H
#define HOMM3_MULTIPLAYERWINDOW_H

#include "va.h"

#include <string.h>
#include "platform.h"

#include "dxplay.h"

#include "netgame.h"
#include "textntry.h"
#include "textwdgt.h"
#include "window.h"

struct _DPCOMPORTADDRESS;

// Host sets 1, Join sets 2, and the game resets this to 10 during setup.
extern int iMPExtendedType;
extern int gbWaitForRemoteReceive;
// The /K debug switch disables DirectPlay keep-alive when hosting.
extern bool gbKeepAlive;

class bitmapBorder;
class button;
class slider;

class CSprite;

class CHeroSessions : public CAutoArray<CDPlaySession> {
public:
    enum eSessionStatus {
        closed,
        open,
        password
    };
    bool GetSessionInfo(unsigned long index, char* sessName, char* userName,
                        int& numPlayers, eSessionStatus& status);
};
SIZE(CHeroSessions, 0x14);

// Transport selection and the session browser share one window.
// currentIndex is the first visible row and currentGame is the selected
// session's index in the full list.
//
// Evidence: the Windows base adds four bytes to each Dreamcast offset.
// InitRemote writes sessionRefreshTimeout at +0x68. WindowHandler reads
// sessTimer at +0x64. The last member is the rollover at +0xfc.
class TMultiPlayerWindow : public CHeroWindowEx {
public:
    CSprite* GameState;  // +0x50
    bool inSessionList;  // +0x54
    bool showSplash;  // +0x55
    int currentGame;  // +0x58
    int currentIndex;  // +0x5c
    CHeroSessions* pSessions;  // +0x60
    unsigned long sessTimer;  // +0x64
    unsigned long sessionRefreshTimeout;  // +0x68
    char localIPAddress[80];  // +0x6c
    textEntryWidget* playerName;  // +0xbc
    bool hostJoinScreen;  // +0xc0
    bitmapBorder* splash;  // +0xc4

    TMultiPlayerWindow();
    virtual ~TMultiPlayerWindow();
    bool InitRemote(eNetGameType netGameType, const char* sExtra,
                             _DPCOMPORTADDRESS* comportInfo);
    bool JoinSession(CDPlaySession* pSession, const char* password);
    bool HostSession(const char* sessName, const char* password);
    void RefreshSessions();
    void CheckSessions();
    bool OnJoin();
    bool OnHost();
    bool OnIPX();
    bool OnTCP();
    bool OnSearch();
    bool OnHotSeat();
    bool OnModem();
    bool OnDirect();
    bool OnModemJoin();
    bool OnModemHost();
    bool OnDirectHost();
    bool OnDirectJoin();
    void Update();
    void GoSessionList();
    void GoMainMenu();
    // Dreamcast declares ClearButtons. No body or callers are known.
    void ClearButtons();
    virtual int WindowHandler(message& msg);
    virtual int OnWidgetDeselect(int id, bool& bExitFlag);

    VA(0x0050ed50, 0x7)
    DC_ADDRESS(0x101da0, 0x8)
    MAC_ADDRESS(0x21cfdc, 0x8)
    DC_LOC(91, 1)
    virtual textWidget* GetRolloverWidget()
    {
        return RolloverWidget;
    }
    bool IsNT();

private:
    button* hotSeat;  // +0xc8
    button* ipx;  // +0xcc
    button* tcp;  // +0xd0
    button* modem;  // +0xd4
    button* direct;  // +0xd8
    button* online;  // +0xdc
    button* host;  // +0xe0
    button* join;  // +0xe4
    button* search;  // +0xe8
    button* cancel;  // +0xec
    slider* gameSlider;  // +0xf0
    textWidget* sessNameHeader;  // +0xf4
    textWidget* userNameHeader;  // +0xf8
public:
    enum EOtherWidgetIDs {
        BACKGROUND_ID = 100,
        ONLINE_ID = 101,
        HOT_SEAT_ID = 102,
        IPX_ID = 103,
        TCP_ID = 104,
        MODEM_ID = 105,
        DIRECT_ID = 106,
        HOST_ID = 107,
        JOIN_ID = 108,
        SEARCH_ID = 109,
        GAMENAME_1_ID = 110,
        GAMENAME_2_ID = 111,
        GAMENAME_3_ID = 112,
        GAMENAME_4_ID = 113,
        GAMENAME_5_ID = 114,
        GAMENAME_6_ID = 115,
        GAMENAME_7_ID = 116,
        GAMENAME_8_ID = 117,
        GAMENAME_9_ID = 118,
        GAMENAME_10_ID = 119,
        GAMENAME_11_ID = 120,
        GAMENAME_12_ID = 121,
        SLIDER_ID = 122,
        ROLLOVER_ID = 123,
        BACK_ID = 124,
        PLAYER_NAME_ID = 125,
        IP_ADDRESS = 126,
        SESS_NAME_HEADER_ID = 127,
        USER_NAME_HEADER_ID = 128,
        HERO_SPLASH_ID = 129
    };
    enum { NWIDGETS = 77 };

private:
    textWidget* RolloverWidget;  // +0xfc
};
SIZE(TMultiPlayerWindow, 0x100);

#endif  /* HOMM3_MULTIPLAYERWINDOW_H */
