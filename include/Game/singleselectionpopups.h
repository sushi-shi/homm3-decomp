#ifndef HOMM3_SINGLESELECTIONPOPUPS_H
#define HOMM3_SINGLESELECTIONPOPUPS_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
#include "playercount.h"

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

    CSingleSelPopup(i32 type, bool newGameMode)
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

    virtual i32 handle_message(message& msg)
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
    i32 ExitDialog(message& msg)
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
    CHotspotWidget(i32 xPos, i32 yPos, i32 w, i32 h, i32 widgetId);
    virtual i32 Main(message& msg);

    virtual void zBufferDraw(u16* zBuffer, i32 id) const {}

    virtual void Draw() const {}
};

class CBonusDlg : public CSingleSelPopup {
public:
    CBonusDlg(bool newGameMode);
    bool CreateWin(utf8::View title, CSprite* sprite, i32 frame,
                   utf8::View botTitle, utf8::View description);
    bool CreateWin(utf8::View title, Bitmap816* pImage,
                   utf8::View botTitle, utf8::View description);
};

class CHeroDlg : public CSingleSelPopup {
public:
    CHeroDlg(bool newGameMode);
    bool CreateWin(Bitmap816* heroPick, utf8::View heroName,
                   CSprite* specialtyIcon, i32 frame,
                   utf8::View specialtyName, utf8::View desc);
};

class CTownDlg : public CSingleSelPopup {
public:
    CTownDlg(bool newGameMode);
    bool CreateWin(CSprite* town, i32 frame, TTownType townType);
};

// Teams are numbered by the first active player on each team.
// Each mask uses the original player colors as bit positions.
class CTeamAlignmentDlg : public CSingleSelPopup {
public:
    i32 teams[kNumPlayers];
    i32 teamCount;

    CTeamAlignmentDlg(bool newGameMode);
    bool CreateWin();

protected:
    void GetTeams();
    i32 CountNumPlayers(i32 teamNbr);
};

#endif
