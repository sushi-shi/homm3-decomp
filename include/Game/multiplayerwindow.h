#ifndef HOMM3_MULTIPLAYERWINDOW_H
#define HOMM3_MULTIPLAYERWINDOW_H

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

// Transport selection and the session browser share one window.
// currentIndex is the first visible row and currentGame is the selected
// session's index in the full list.
class TMultiPlayerWindow : public CHeroWindowEx {
public:
    CSprite* GameState;
    bool inSessionList;
    bool showSplash;
    int currentGame;
    int currentIndex;
    CHeroSessions* pSessions;
    unsigned long sessTimer;
    unsigned long sessionRefreshTimeout;
    char localIPAddress[80];
    textEntryWidget* playerName;
    bool hostJoinScreen;
    bitmapBorder* splash;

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
    void ClearButtons();
    virtual int WindowHandler(message& msg);
    virtual int OnWidgetDeselect(int id, bool& bExitFlag);

    virtual textWidget* GetRolloverWidget()
    {
        return RolloverWidget;
    }
#ifdef _WIN32
    bool IsNT();
#endif

private:
    button* hotSeat;
    button* ipx;
    button* tcp;
    button* modem;
    button* direct;
    button* online;
    button* host;
    button* join;
    button* search;
    button* cancel;
    slider* gameSlider;
    textWidget* sessNameHeader;
    textWidget* userNameHeader;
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
    textWidget* RolloverWidget;
};

#endif
