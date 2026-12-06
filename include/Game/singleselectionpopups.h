#ifndef HOMM3_SINGLESELECTIONPOPUPS_H
#define HOMM3_SINGLESELECTIONPOPUPS_H

#include "playercount.h"

#include "dialogbox.h"
#include "kbwin.h"
#include "includes.h"
#include "message.h"
#include "remote.h"
#include "rmg.h"
#include "town_type.h"
#include "widget.h"
#include "winmgr.h"

class CSprite;

class CSprite;
class Bitmap816;

class CSpriteWidget : public widget {
public:
    CSprite* m_sprite;
    int m_frame;

    CSpriteWidget(int xPos, int yPos, CSprite* pSprite, int spriteFrame);
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
};

// A widget wrapping a Bitmap816.
class CBitmapWidget : public widget {
public:
    Bitmap816* m_image;

    CBitmapWidget(int xPos, int yPos, Bitmap816* pImage);
    virtual int Main(message& msg);
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const;
    virtual void Draw() const;
};

class CNetMsgHandler;

// The shared base of the four single-selection dialogs. Adds one byte,
// gameMode - the first byte past the 0x54-byte TDialogBox base.
class CSingleSelPopup : public TDialogBox {
public:
    bool m_gameMode;

    CSingleSelPopup(int type, bool newGameMode)
        : TDialogBox(type)
    {
        m_gameMode = newGameMode;
    }

    // Push the widget onto the window's vector and register it with priority
    // -1.
    void Add(widget* w)
    {
        Widgets.push_back(w);
        AddWidget(w, -1);
    }

    virtual int handle_message(message& msg)
    {
        if (msg.id != MESSAGE_RIGHT_BUTTON_UP) {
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
        return ExitDialog(msg);
    }

    int ExitDialog(message& msg)
    {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return 2;
    }
};

// A bare rectangular click target. The deleting dtor tail-jumps to ~widget.
class CHotspotWidget : public widget {
public:
    CHotspotWidget(int xPos, int yPos, int w, int h, int widgetId);
    virtual int Main(message& msg);

    virtual void zBufferDraw(unsigned short* zBuffer, int id) const {}

    virtual void Draw() const {}
};

// The four dialogs. None adds storage except CTeamAlignmentDlg (its team
// table below). None of the three declares a destructor.
class CBonusDlg : public CSingleSelPopup {
public:
    CBonusDlg(bool newGameMode);
    bool CreateWin(const char* title, CSprite* sprite, int frame, const char* botTitle, const char* description);
    bool CreateWin(const char* title, Bitmap816* pImage, const char* botTitle, const char* description);
};

class CHeroDlg : public CSingleSelPopup {
public:
    CHeroDlg(bool newGameMode);
    bool CreateWin(Bitmap816* heroPick, const char* heroName, CSprite* specialtyIcon, int frame, const char* specialtyName, const char* desc);
};

class CTownDlg : public CSingleSelPopup {
public:
    CTownDlg(bool newGameMode);
    bool CreateWin(CSprite* town, int frame, TTownType townType);
};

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

class type_map_creation_bar : public type_progress_bar {
public:
    std::vector<widget*> m_widgets;
    heroWindow* m_window;
    CSprite* m_barSprite;
    // The last permille-ish position Draw painted, cached so a repaint at an
    // unchanged position costs nothing.
    int m_drawnPosition;

    type_map_creation_bar(int totalSteps);
    virtual ~type_map_creation_bar();
    virtual void setTotal(int totalSteps);

    virtual void advance(int amount)
    {
        m_done = min(m_done + amount, m_steps);
        updateProgressBar();
    }
    void updateProgressBar();
};
// The known fields fill 0x28 bytes.

#endif
