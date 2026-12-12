#ifndef HOMM3_SINGLESELECTIONPOPUPS_H
#define HOMM3_SINGLESELECTIONPOPUPS_H

#include "playercount.h"
#include "va.h"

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
class Bitmap816;
class CNetMsgHandler;

// The shared base of the four single-selection dialogs. Never directly
// instantiated (no own retail vtable): its ctor, Add and ExitDialog are all
// inlined into the derived dialogs, and only handle_message (slot 3 of every
// derived vtable, 0x575430) survives out of line. Adds one byte, gameMode,
// at +0x54 - the first byte past the 0x54-byte TDialogBox base.
class CSingleSelPopup : public TDialogBox {
public:
    bool m_gameMode;

    DC_ADDRESS(0x12eeac, 0x48)
    DC_LOC(34, 3)
    CSingleSelPopup(int type, bool newGameMode)
        : TDialogBox(type)
    {
        m_gameMode = newGameMode;
    }

    // Inlined into every CreateWin: push the widget onto the window's vector
    // and register it with priority -1.
    DC_ADDRESS(0x12eef4, 0x34)
    DC_LOC(39, 4)
    void Add(widget* w)
    {
        Widgets.push_back(w);
        AddWidget(w, -1);
    }

    VA(0x00575430, 0x8f)
    DC_ADDRESS(0x12ef28, 0x98)
    MAC_ADDRESS(0x160ca4, 0x68)
    DC_LOC(45, 27)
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

    // Inlined at both handle_message exits with this message rewrite.
    DC_ADDRESS(0x12efc0, 0x1c)
    DC_LOC(75, 5)
    int ExitDialog(message& msg)
    {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return 2;
    }

};

// A bare rectangular click target. Retail's 0x575220 ctor calls
// ??0widget@@QAE@XZ (the default base ctor) and writes x/y/width/height/id
// straight into the widget base (DC's trailing `focus` byte is not a retail
// parameter: `ret 0x14` is five dwords). Vtable 0x6419a4; zBufferDraw/Draw
// are folded shared empties (0x404140 / 0x404df0); their canonical
// source bodies remain here. The deleting dtor tail-jumps to ~widget.
class CHotspotWidget : public widget {
public:
    CHotspotWidget(int xPos, int yPos, int w, int h, int widgetId);
    virtual int Main(message& msg);  // slot 2

    DC_ADDRESS(0x12f010, 0x4)
    DC_LOC(120, 1)  // DC stub
    virtual void zBufferDraw(unsigned short* zBuffer, int id) const {}

    DC_ADDRESS(0x12f014, 0x4)
    DC_LOC(121, 1)  // DC stub
    virtual void Draw() const {}
};

// The four dialogs. Each ctor pushes 0x12 through TDialogBox, stores its own
// vtable and the gameMode byte (the inlined CSingleSelPopup ctor). None adds
// storage except CTeamAlignmentDlg (its team table below).
// None of the three declares a destructor: scenarioinfo.obj's
// ProcessRightSelect destroys all four dialogs with a direct
// `call ??1TDialogBox` (0x48fe90), which is what the 5-byte IMPLICIT_DTOR
// representative at 0x576530 inlines to.  An explicit empty body inserts a
// vptr store and emits an out-of-line ??1C*Dlg the caller would have to call
// instead - the same rule the CTeamAlignmentDlg claim already records.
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
    CTownDlg(bool newGameMode);        // retail 0x575e10
    bool CreateWin(CSprite* town, int frame, TTownType townType);
};

// The team-alignment picker adds a team-mask table at +0x58 and a count at
// +0x78, byte-proven by GetTeams (rep stosd over [+0x58..+0x78], count at
// [+0x78]).
class CTeamAlignmentDlg : public CSingleSelPopup {
public:
    int teams[kNumPlayers];
    int teamCount;

    CTeamAlignmentDlg(bool newGameMode);  // retail 0x5764d0
    bool CreateWin();

protected:
    void GetTeams();
    int CountNumPlayers(int teamNbr);
};

// The modal progress bar retail raises around the generator run.  Vtable
// 0x641b14 names three of its four bodies outright (0x577090 scalar deleting
// destructor, 0x577300 SetTotal, 0x577320 Advance); the constructor 0x576f00
// and the repaint 0x577180 reach the rest.  Ordinal name.
// Mac RTTI names this class type_map_creation_bar (type_info of vtable data+0x4f340); formerly TRandomMapProgress.
class type_map_creation_bar : public type_progress_bar {
public:
    std::vector<widget*> m_widgets;   // +0x0c
    heroWindow* m_window;             // +0x1c
    CSprite* m_barSprite;             // +0x20
    // The last permille-ish position Draw painted, cached so a repaint at an
    // unchanged position costs nothing.  Retail compares the fresh
    // `done * 256 / total` against it and returns when they agree.
    int m_drawnPosition;              // +0x24

    type_map_creation_bar(int totalSteps);
    virtual ~type_map_creation_bar();
    virtual void setTotal(int totalSteps);

    // The vtable body and GenerateRandomMap's inlined final step share this
    // operation; this Complete-only class has no Dreamcast source-location
    // evidence.
    VA(0x00577320, 0x31)
    MAC_ADDRESS(0x16dba8, 0x58)
    virtual void advance(int amount)
    {
        m_done = min(m_done + amount, m_steps);
        updateProgressBar();
    }
    // Descriptive name inferred from the retained progress-bar repaint body.
    void updateProgressBar();  // retail 0x577180
};
// The known fields fill 0x28 bytes. This extent reproduces the caller's
// 0xa0 frame and progress receiver at ebp-0x5c (retail 0x5862ef); the
// former speculative tail word enlarged both by four bytes. All retained
// methods remain byte-identical without it.
SIZE(type_map_creation_bar, 0x28);

#endif  /* HOMM3_SINGLESELECTIONPOPUPS_H */
