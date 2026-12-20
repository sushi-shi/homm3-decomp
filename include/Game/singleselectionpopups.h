#ifndef HOMM3_SINGLESELECTIONPOPUPS_H
#define HOMM3_SINGLESELECTIONPOPUPS_H

#include "playercount.h"
#include "va.h"

#include "dialogbox.h"
#include "kbwin.h"
#include "message.h"
#include "remote.h"
#include "town_type.h"
#include "widget.h"
#include "winmgr.h"

class CSprite;
class Bitmap816;

// Right-click popups for a bonus, hero, town or team list.
// Releasing the button closes the popup. A network abort can
// close it first while the player is still holding the button.
class CSingleSelPopup : public TDialogBox {
public:
    bool m_gameMode;

    CSingleSelPopup(int type, bool newGameMode)
        : TDialogBox(type)
    {
        m_gameMode = newGameMode;
    }

    // Keep the widget for destruction and register it for display.
    void Add(widget* w)
    {
        Widgets.push_back(w);
        AddWidget(w, APPEND_PRIORITY);
    }

    virtual int handle_message(message& msg)
    {
        switch (msg.id) {
        case MESSAGE_RIGHT_BUTTON_UP:
            return ExitDialog(msg);
        }
        if (gbRemoteOn && pDPlay) {
            CNetMsgHandler* handler = pDPlay->GetNetMsgHandler();
            if (handler) {
                handler->CheckHandleNet(true, NULL);
                if (handler->GetAbortPopupMsg()) {
                    return ExitDialog(msg);
                }
            }
        }
        return heroWindow::handle_message(msg);
    }

    // Save the original codeY before forwarding the close message.
    int ExitDialog(message& msg)
    {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
};

// A hit target over artwork drawn by the parent window.
class CHotspotWidget : public widget {
public:
    CHotspotWidget(int xPos, int yPos, int w, int h, int widgetId);
    virtual int Main(message& msg);

    virtual void zBufferDraw(unsigned short* zBuffer, int id) const {}

    virtual void Draw() const {}
};

class CBonusDlg : public CSingleSelPopup {
public:
    CBonusDlg(bool newGameMode);
    bool CreateWin(const char* title, CSprite* sprite, int frame,
                   const char* botTitle, const char* description);
    bool CreateWin(const char* title, Bitmap816* pImage,
                   const char* botTitle, const char* description);
};

class CHeroDlg : public CSingleSelPopup {
public:
    CHeroDlg(bool newGameMode);
    bool CreateWin(Bitmap816* heroPick, const char* heroName,
                   CSprite* specialtyIcon, int frame,
                   const char* specialtyName, const char* desc);
};

class CTownDlg : public CSingleSelPopup {
public:
    CTownDlg(bool newGameMode);
    bool CreateWin(CSprite* town, int frame, TTownType townType);
};

// Teams are numbered by the first active player on each team.
// Each mask uses the original player colors as bit positions.
class CTeamAlignmentDlg : public CSingleSelPopup {
public:
    int teams[kNumPlayers];
    int teamCount;

    CTeamAlignmentDlg(bool newGameMode);
    bool CreateWin();

protected:
    void GetTeams();
    int CountNumPlayers(int teamNbr);
};

#endif
