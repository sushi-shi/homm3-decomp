#include "va.h"

#include <direct.h>

#include "multiplayerwindow.h"

#include "border.h"
#include "button.h"
#include "csprite.h"
#include "dplaycaps.h"
#include "gametypewindow.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "netgame.h"
#include "prefs.h"
#include "remote.h"
#include "resourcemanager.h"
#include "slider.h"
#include "soundmgr.h"
#include "text.h"
#include "terrain.h"
#include "textresource.h"
#include "winfile.h"
#include "winmgr.h"

// Retail scalar state; startup initial values come from the pinned image.
// Name fits retail's .bss order; no native spelling.
DATA(0x0069ca28) static TMultiPlayerWindow* g_multiplayerWindow;

// The hot-seat manager is this object's: retail holds it directly behind
// multiplayerwindow's walk-ordered .bss (an explicit zero,
// docs/vc6/data-layout.md), and Dreamcast's multiplayerwindow.cpp defines it
// in its .data. remote.cpp and the rest reach it through remote.h.
DATA(0x0069ca50) CHotSeatMan* pHotSeatMan = NULL;

bool InitRemote(eNetGameType iMPType, const char* sUserName);
bool InitConnection(char* IpAddressOrPhoneNbr, _DPCOMPORTADDRESS* comportInfo);

// Dead in retail (never called; SoD 3.1 /Od 0x5be2c0, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
DC_ADDRESS(0x0ffaac, 0x12)
OD_ADDRESS(0x5be2c0, 0x32)
DC_LOC(94, 8)
void AddHelp(THelpText* pHelpText, const char* rollover, const char* RightClick)
{
    pHelpText->Rollover = rollover;
    if (RightClick == NULL)
        pHelpText->RightClick = rollover;
    else
        pHelpText->RightClick = RightClick;
}

// CMultiPlayerWindowEdit - the text-entry widget the session-host name field
// uses. Derives textEntryWidget, forwarding all sixteen constructor arguments;
// its only addition is the slot-15 key-handler override that gives it a
// distinct vtable (retail 0x640054, stored by the TMultiPlayerWindow
// constructor).
class CMultiPlayerWindowEdit : public textEntryWidget {
public:

    DC_ADDRESS(0x101e00, 0x98)
    DC_LOC(141, 2)
    CMultiPlayerWindowEdit(int textWidgetX, int textWidgetY,
        int textWidgetWidth, int textWidgetHeight, int textStringSize,
        char* textString, char* textFontName, int colorIndex,
        font::EJustify justification, char* backgroundIconName,
        int backgroundFrame, int textWidgetId, int textWidgetStyle,
        int iReadType, int textInsetX, int textInsetY)
        : textEntryWidget(textWidgetX, textWidgetY, textWidgetWidth,
              textWidgetHeight, textStringSize, textString, textFontName,
              colorIndex, justification, backgroundIconName, backgroundFrame,
              textWidgetId, textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
    }
    // Slot 15. Defined in the class, as the dialog edits below are.
    //
    // Evidence: Dreamcast has the constructor on lines 141..142 and this
    // body from line 145, one blank line and the declarator apart. SoD 3.1
    // /Od emits it between the constructor (0x5bf660) and the deleting
    // destructor (0x5bf760), where a class's in-class virtuals go (compare
    // CMPEdit, 0x5c19e0..0x5c1b70); Complete has it behind the window's
    // constructor, between GetRolloverWidget and the deleting destructors
    // (0x50ed50, 0x50ed60, 0x50edb0).
    VA(0x0050ed60, 0x43)
    DC_ADDRESS(0x101e98, 0x50)
    MAC_ADDRESS(0x21d044, 0x74)
    OD_ADDRESS(0x5bf6f0, 0x55)
    DC_LOC(145, 12)
    virtual int OnKeyPress(message& msg)
    {
        if (GetCharPressed(msg) == KEYCODE_ENTER)
            return 0;

        int result = textEntryWidget::OnKeyPress(msg);
        if (!result)
            return result;
        g_multiplayerWindow->Update();
        return result;
    }
};

DC_ADDRESS(0x101f34, 0xe0)
DC_LOC(174, 35)
inline bool CHeroSessions::GetSessionInfo(unsigned long index, char* sessName,
                                          char* userName, int& numPlayers,
                                          eSessionStatus& status)
{
    CDPlaySession* pSession = Get(index);
    if (!pSession)
        return false;

    char separator[2];
    separator[0] = static_cast<char>(0xfa);
    separator[1] = 0;
    char* split = strstr(pSession->sessionName, separator);
    int nameLength = strlen(pSession->sessionName);
    if (split)
        nameLength = split - pSession->sessionName;
    strncpy(sessName, pSession->sessionName, nameLength);
    sessName[nameLength] = 0;
    if (split)
        strcpy(userName, &pSession->sessionName[nameLength + 1]);
    else
        userName[0] = 0;

    numPlayers = pSession->playerCount;
    status = open;
    if (pSession->IsJoinDisabled())
        status = closed;
    else if (pSession->IsPasswordProtected())
        status = password;
    return true;
}

// --- Retail-located TMultiPlayerWindow / CMPInputDlg / CHotSeatDlg cores ---
// Located by class vtable slots (0x6400a0 TMultiPlayerWindow, 0x6400f4
// CMPInputDlg, 0x6401d8 CHotSeatDlg) read from the retail image, plus the
// scalar-deleting-dtor->~dtor call edges. Retail lays these out in an order
// that does NOT follow the Dreamcast emission order (the reference block above
// keeps DC order), so they claim their retail RVAs in a dedicated ascending
// block. The constructor uses gMultiSelectionHelp from row one (0x6a6578),
// and rows 22/24 for the slider and cancel button. InitializeHelpText
// fills the canonical 25-row table at 0x6a6570.

// The sole retail read at 0x50fade promotes the DirectPlay session from the
// mandatory migrate-host flag to migrate-host|keep-alive.
DATA(0x00681628) bool gbKeepAlive = true;

// Dialog help comes from gMPHelp, populated by InitializeHelpText at
// 0x6a7750: row 1 edit, 2 OK, 3 Back, 4 name, 5 password, 6 label,
// and 7 search address. These are table entries, not separate globals.

// CMPEdit owns the focus-ring links and navigation slots shared by the
// multiplayer and hot-seat edits. Retail tables 0x640184/0x640130/0x640210
// share SetFocus (0x510890), OnNextEdit (0x510850), and OnPrevEdit (0x510870).
// The high-score edit uses the same three addresses. Defining the methods
// in the class, in DC line order, lets LINK fold them with CHighScoreEdit.
// DC CHotSeatEdit::OnKeyPress calls CMPEdit::OnKeyPress directly at line 861.
// Different constructor expansion in CMPInputDlg and CHotSeatDlg does not
// establish different base classes; keep the common base and its real calls.
class CMPEdit : public textEntryWidget {
private:
    CMPEdit* m_nextEdit;   // +0x70
    CMPEdit* m_prevEdit;   // +0x74

public:
    VA(0x00510760, 0x62)
    DC_ADDRESS(0x102014, 0xa0)
    OD_ADDRESS(0x5c19e0, 0x7d)
    DC_LOC(263, 4)
    CMPEdit(int textWidgetX, int textWidgetY,
        int textWidgetWidth, int textWidgetHeight, int textStringSize,
        char* textString, char* textFontName, int colorIndex,
        font::EJustify justification, char* backgroundIconName,
        int backgroundFrame, int textWidgetId, int textWidgetStyle,
        int iReadType, int textInsetX, int textInsetY)
        : textEntryWidget(textWidgetX, textWidgetY, textWidgetWidth,
              textWidgetHeight, textStringSize, textString, textFontName,
              colorIndex, justification, backgroundIconName, backgroundFrame,
              textWidgetId, textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
        m_nextEdit = NULL;
        m_prevEdit = NULL;
    }

    // DC 0x1020b8 stores the argument at this+0x70.
    DC_ADDRESS(0x1020b4, 0x6)
    DC_LOC(269, 2)
    void SetNextEdit(CMPEdit* pNextEdit) { m_nextEdit = pNextEdit; }

    // DC 0x1020c0 stores the argument at this+0x74.
    DC_ADDRESS(0x1020bc, 0x6)
    DC_LOC(274, 2)
    void SetPrevEdit(CMPEdit* pPrevEdit) { m_prevEdit = pPrevEdit; }

    // Mac 0x21cecc, slot 15 of the RTTI-named CMPEdit vtable, is this handler
    // with Mac key codes: up arrow (0x7e) moves to the previous edit without a
    // shift test; tab, return and down arrow (0x30, 0x24, 0x7d) move to the next.
    VA(0x005107d0, 0x73)
    DC_ADDRESS(0x1020c4, 0x98)
    MAC_ADDRESS(0x21cecc, 0x88)
    OD_ADDRESS(0x5be350, 0xc2)
    DC_LOC(279, 27)
    virtual int OnKeyPress(message& msg)
    {
        if (!focus)
            return 0;

        short shiftState = GetKeyState(VK_SHIFT);
        bool shift = false;
        if (HIWORD(shiftState))
            shift = true;

        if ((shift && msg.codeX == KEYCODE_TAB)
            || msg.codeX == KEYCODE_KP_8) {
            OnPrevEdit();
            return 1;
        }

        if (msg.codeX == KEYCODE_TAB || msg.codeX == KEYCODE_ENTER
            || msg.codeX == KEYCODE_KP_2) {
            OnNextEdit();
            return 1;
        }

        int result = textEntryWidget::OnKeyPress(msg);
        return result;
    }

    VA(0x00510850, 0x1B)
    DC_ADDRESS(0x10215c, 0x28)
    MAC_ADDRESS(0x219b98, 0x40)
    DC_LOC(309, 11)
    virtual void OnNextEdit()
    {
        if (!m_nextEdit)
            return;
        if (m_nextEdit->status & widget::WIDGET_ACTIVE)
            parentWindow->SetFocus(m_nextEdit->id);
    }

    VA(0x00510870, 0x1B)
    DC_ADDRESS(0x102184, 0x28)
    MAC_ADDRESS(0x219bd8, 0x40)
    DC_LOC(322, 11)
    virtual void OnPrevEdit()
    {
        if (!m_prevEdit)
            return;
        if (m_prevEdit->status & widget::WIDGET_ACTIVE)
            parentWindow->SetFocus(m_prevEdit->id);
    }

    VA(0x00510890, 0x10)
    DC_ADDRESS(0x1021ac, 0x18)
    MAC_ADDRESS(0x21cf54, 0x20)
    DC_LOC(335, 5)
    virtual void SetFocus(bool state)
    {
        textEntryWidget::SetFocus(state);
    }
};

class CMPInputEdit : public CMPEdit {
public:

    VA(0x00511cd0, 0x62)  // exact body + selected-COMDAT ownership
    DC_ADDRESS(0x102210, 0x98)
    OD_ADDRESS(0x5c1950, 0x69)
    DC_LOC(383, 2)
    CMPInputEdit(int textWidgetX, int textWidgetY,
        int textWidgetWidth, int textWidgetHeight, int textStringSize,
        char* textString, char* textFontName, int colorIndex,
        font::EJustify justification, char* backgroundIconName,
        int backgroundFrame, int textWidgetId, int textWidgetStyle,
        int iReadType, int textInsetX, int textInsetY)
        : CMPEdit(textWidgetX, textWidgetY, textWidgetWidth,
              textWidgetHeight, textStringSize, textString, textFontName,
              colorIndex, justification, backgroundIconName, backgroundFrame,
              textWidgetId, textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
    }
    virtual int OnKeyPress(message& msg);         // slot 15, retail 0x50de50
};

// This dialog-specific edit stays with the private CMPEdit hierarchy.
// Its retained CodeView procedures are OnKillFocus and OnKeyPress below;
// constructor source-line evidence is unavailable. DC CHotSeatDlg instead
// constructs textWidget labels at dc 0x1029d8/0x102a10 (line 648). Complete
// constructs 0x78-byte edit controls at 0x511fbb, installs vtable 0x640210
// at 0x51201f and initializes their focus links at +0x70/+0x74. The added
// constructor forwards the canonical CMPEdit interface in this local class.
class CHotSeatEdit : public CMPEdit {
public:
    CHotSeatEdit(int textWidgetX, int textWidgetY,
        int textWidgetWidth, int textWidgetHeight, int textStringSize,
        char* textString, char* textFontName, int colorIndex,
        font::EJustify justification, char* backgroundIconName,
        int backgroundFrame, int textWidgetId, int textWidgetStyle,
        int readType, int textInsetX, int textInsetY)
        : CMPEdit(textWidgetX, textWidgetY, textWidgetWidth,
              textWidgetHeight, textStringSize, textString, textFontName,
              colorIndex, justification, backgroundIconName, backgroundFrame,
              textWidgetId, textWidgetStyle, readType, textInsetX, textInsetY)
    {
    }
    virtual void OnKillFocus();
    virtual int OnKeyPress(message& msg);
};

// CMPInputDlg - a CHeroWindowEx text-entry dialog (host name / password).
// DC field list 0x4493 (base CHeroWindowEx @0, DC size 0x60) lays out
// field1@0x4c, field2@0x50 (CMPInputEdit*), header1@0x54, header2@0x58,
// rollover@0x5c (textWidget*). Retail's CHeroWindowEx is four bytes wider,
// so every member shifts +4: the getter at 0x510970 reads rollover@0x60 and
// OnWidgetDeselect reads field1@0x50 (status@0x16 & WIDGET_ACTIVE, Text@0x30).
// The vtable 0x6400f4 is FIFTEEN slots, not fourteen: it runs 0x2400f4 to
// 0x24012f and CMPInputEdit's own table starts at 0x240130, so slot 14 is
// real and holds 0x510980 - UpdateOK. That is the one place this dialog
// diverges from CHotSeatDlg's roster (whose table stops at slot 13), and
// CMPInputEdit::OnKeyPress 0x50de50 calls it through `[edx+0x38]` rather
// than inlining it, which is the other half of the same proof.
// DisableOK/OnOK stay non-virtual. field1/field2 are DC CMPInputEdit* but
// reached only as textWidget here.
class CMPInputDlg : public CHeroWindowEx {
public:
    // CodeView CMPInputDlg field list 0x4493 owns this nested enum:
    // type 0x4483 / enumerators 0x4482 preserve these widget IDs and values.
    enum {
        FIRST_WIDGET = 500,
        BACKGROUND_ID = 500,
        FIELD1_ID = 501,
        FIELD2_ID = 502,
        HEADER1_ID = 503,
        HEADER2_ID = 504,
        OKAY_ID = 505,
        BACK_ID = 506,
        ROLLOVER_ID = 507,
        LAST_WIDGET = 506
    };

    CMPInputEdit* field1;  // +0x50
    CMPInputEdit* field2;  // +0x54
    textWidget* header1;   // +0x58
    textWidget* header2;   // +0x5c
    textWidget* rollover;  // +0x60

    // Dreamcast places this class's methods in one run from line 418
    // through 523. The constructor expands in OnSearch and remains a
    // call in OnHost and OnJoin. The deleting destructor follows UpdateOK.
    VA(0x00510060, 0x6F7)
    DC_ADDRESS(0x1022f4, 0x424)
    OD_ADDRESS(0x5c1280, 0x526)
    DC_LOC(418, 45)
    CMPInputDlg(int maxChars1, int maxChars2)
        : CHeroWindowEx(284, 194, 232, 212,
                        SAVEBACK | DROP_SHADOW)
    {
        // Dead in retail (never read; SoD 3.1 /Od 0x5c1280, unconfirmed in
        // Complete): a first local zeroed here that nothing reads (name not
        // recovered).
        int unused = 0;

        Widgets.reserve(6);
        Widgets.push_back(new bitmapBorder(0, 0, width, height, BACKGROUND_ID,
                                           "MuDialog.pcx", 0x800));

        field1 = new CMPInputEdit(17, 66, 198, 23, maxChars1, "", "smalfont.fnt",
                                  font::WHITE, font::LEFT_JUSTIFIED, NULL, 0, FIELD1_ID, 0x100, 0, 7, 5);
        field2 = new CMPInputEdit(17, 115, 198, 23, maxChars2, "", "smalfont.fnt",
                                  font::WHITE, font::LEFT_JUSTIFIED, NULL, 0, FIELD2_ID, 0x100, 0, 7, 5);
        field1->SetNextEdit(field2);
        field2->SetNextEdit(field1);
        field1->SetPrevEdit(field2);
        field2->SetPrevEdit(field1);

        header1 = new textWidget(17, 43, 198, 18, "", "smalfont.fnt", font::WHITE,
                                 -1, font::CENTER_JUSTIFIED, 0, 8);
        header2 = new textWidget(17, 92, 198, 18, "", "smalfont.fnt", font::WHITE,
                                 -1, font::CENTER_JUSTIFIED, 0, 8);

        Widgets.push_back(field1);
        Widgets.push_back(field2);
        Widgets.push_back(header1);
        Widgets.push_back(header2);
        Widgets.push_back(new button(26, 143, 64, 32, OKAY_ID, "mubchck.def", 0, 1,
                                     false, KEYCODE_ENTER, 2));
        Widgets.push_back(new button(142, 143, 64, 32, BACK_ID, "mubcanc.def", 0, 1,
                                     false, KEYCODE_ESCAPE, 2));

        rollover = new textWidget(8, 186, 216, 18, NULL, "smalfont.fnt", font::PRIMARY,
                                  ROLLOVER_ID, font::CENTER_JUSTIFIED, 32, 8);
        Widgets.push_back(rollover);

        AddWidgetsToMessageStream();
        SetFocus(field1->id);
        field1->SetAutoDraw(true);
        field2->SetAutoDraw(true);
        GetWidget(OKAY_ID)->set_help_text(gMPHelp[2].Rollover, NULL, false);
        GetWidget(BACK_ID)->set_help_text(gMPHelp[3].Rollover, NULL, false);
    }

    VA(0x005108a0, 0x4E)
    DC_ADDRESS(0x102718, 0x44)
    MAC_ADDRESS(0x21c320, 0x78)
    OD_ADDRESS(0x5c1c70, 0x59)
    DC_LOC(465, 3)
    virtual ~CMPInputDlg()
    {
        delete_widgets();
    }

    VA(0x005108f0, 0x72)
    DC_ADDRESS(0x10275c, 0x58)
    MAC_ADDRESS(0x21ce04, 0xc0)
    OD_ADDRESS(0x5c1ce0, 0x78)
    DC_LOC(470, 20)
    virtual int OnWidgetDeselect(int id, bool& bExitFlag)
    {
        switch (id) {
        case OKAY_ID:
            if (OnOK()) {
                bExitFlag = true;
                gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
                return 1;
            }
            break;

        case BACK_ID:
            bExitFlag = true;
            gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
            return 1;
        }

        return 0;
    }

    // DC keeps this source helper out of line and OnWidgetDeselect calls it;
    // Complete inlines it (the active-field/empty-text guard).
    DC_ADDRESS(0x1027b4, 0x38)
    DC_LOC(493, 10)
    bool OnOK()
    {
        if (field1->status & widget::WIDGET_ACTIVE) {
            if (!strlen(field1->GetText()))
                return false;
        }
        return true;
    }

    VA(0x00510970, 0x4)
    DC_ADDRESS(0x1027ec, 0x6)
    MAC_ADDRESS(0x21cec4, 0x8)
    DC_LOC(505, 1)
    virtual textWidget* GetRolloverWidget()
    {
        return rollover;
    }

    VA(0x00510980, 0x5D)
    DC_ADDRESS(0x1027f4, 0x78)
    MAC_ADDRESS(0x219ae0, 0xb8)
    OD_ADDRESS(0x5c1e00, 0x8f)
    DC_LOC(508, 11)
    virtual void UpdateOK()
    {
        if (field1->status & widget::WIDGET_ACTIVE) {
            if (!strlen(field1->GetText()))
                GetWidget(OKAY_ID)->enable(false);
            else
                GetWidget(OKAY_ID)->enable(true);
            DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        }
    }

    DC_ADDRESS(0x10286c, 0x24)
    DC_LOC(521, 3)
    void DisableOK()
    {
        GetWidget(OKAY_ID)->enable(false);
    }
};
SIZE(CMPInputDlg, 0x64);

// The same focus/navigation/base-key helper as CHotSeatEdit, before
// updating the dialog.
VA(0x0050de50, 0x8F)
DC_ADDRESS(0x0ffac0, 0x2c)
MAC_ADDRESS(0x219a1c, 0xc4)
OD_ADDRESS(0x5be300, 0x38)
DC_LOC(527, 6)
int CMPInputEdit::OnKeyPress(message& msg)
{
    int handled = CMPEdit::OnKeyPress(msg);

    static_cast<CMPInputDlg*>(parentWindow)->UpdateOK();
    return handled;
}

// DC groups the dialog methods in this source, from the constructor
// through the rollover getter and the keyboard override. SoD 3.1 emits
// them after OnHotSeat (0x5c3120), leaving the deleting wrapper last,
// as in Complete (0x512540).
//
// DC derives CHotSeatDlg from CHeroWindowEx and places its `edit` run at
// +0x4c, followed by m_rollover at +0x6c. Retail's independently proven
// CHeroWindowEx is four bytes wider, and the retail getter at 0x512530 reads
// m_rollover at +0x70, proving the corresponding repack. DC identifies the
// edit run as textWidget*[8]; retail OnOK corroborates its +0x50 start, four-
// byte stride, and textWidget::Text access.
class CHotSeatDlg : public CHeroWindowEx {
public:
    enum {
        BACKGROUND_ID = 500,
        FIRST_WIDGET = 501,
        CHECK_0 = 501,
        CHECK_1 = 502,
        CHECK_2 = 503,
        CHECK_3 = 504,
        CHECK_4 = 505,
        CHECK_5 = 506,
        CHECK_6 = 507,
        CHECK_7 = 508,
        EDIT_0 = 509,
        EDIT_1 = 510,
        EDIT_2 = 511,
        EDIT_3 = 512,
        EDIT_4 = 513,
        EDIT_5 = 514,
        EDIT_6 = 515,
        EDIT_7 = 516,
        HEADER_ID = 517,
        ROLLOVER_ID = 518,
        OKAY_ID = 519,
        BACK_ID = 520,
        LAST_WIDGET = 520
    };
    CHotSeatEdit* edit[8];  // +0x50
    textWidget* m_rollover;  // +0x70
    THelpText gHotSeatHelp[20];

    // DC CHotSeatDlg::WindowHandler (786) invokes VRKeyboard for player-name
    // edits; Complete inherits CHeroWindowEx::WindowHandler and CHotSeatEdit
    // handles native keys.

    // Mac inlines this constructor inside OnHotSeat.
    VA(0x00511e20, 0x5A1)
    DC_ADDRESS(0x1028c4, 0x364)
    DC_LOC(629, 69)
    CHotSeatDlg()
        : CHeroWindowEx(218, 96, 363, 407,
                        SAVEBACK | DROP_SHADOW)
    {
        int i = 0;
        Widgets.reserve(19);
        Widgets.push_back(new bitmapBorder(0, 0, width, height, BACKGROUND_ID,
                                           "muhotsea.pcx", 0x800));
        // DC multiplayerwindow.cpp:637 looks up this text through its indexer.
        Widgets.push_back(new textWidget(0, 30, width, 150,
                                         (*GameText)[GENERAL_TEXT_HOTSEAT_NAME_PROMPT], "bigfont.fnt",
                                         font::WHITE, HEADER_ID,
                                         font::CENTER_JUSTIFIED, 0, 8));

        int sy = 178;
        for (i = 0; i < kNumPlayers; i++) {
            edit[i] = new CHotSeatEdit(277 - x, sy - y, 281, 18, 21, "",
                                       "smalfont.fnt", font::WHITE, font::LEFT_JUSTIFIED, NULL, 0,
                                       EDIT_0 + i, 0x100, 0, 7, 5);
            edit[i]->set_help_text(gMPHelp[1].Rollover, gMPHelp[1].RightClick, false);
            Widgets.push_back(edit[i]);
            sy += 30;
        }

        for (i = 0; i < kNumPlayers - 1; i++)
            edit[i]->SetNextEdit(edit[i + 1]);
        for (i = 1; i < kNumPlayers; i++)
            edit[i]->SetPrevEdit(edit[i - 1]);
        edit[0]->SetPrevEdit(edit[7]);
        edit[7]->SetNextEdit(edit[0]);

        Widgets.push_back(new button(95, 338, 64, 32, OKAY_ID, "mubchck.def", 0, 1,
                                     false, KEYCODE_ENTER, 2));
        Widgets.push_back(new button(205, 338, 64, 32, BACK_ID, "mubcanc.def", 0, 1,
                                     false, KEYCODE_ESCAPE, 2));

        m_rollover = new textWidget(10, 382, width - 20, 18, NULL, "smalfont.fnt",
                                    font::PRIMARY, ROLLOVER_ID,
                                    font::CENTER_JUSTIFIED, 32, 8);
        Widgets.push_back(m_rollover);

        AddWidgetsToMessageStream();
        edit[0]->SetText(g_multiplayerWindow->playerName->GetText());
        SetFocus(edit[0]->id);
        for (i = 0; i < kNumPlayers; i++)
            edit[i]->SetAutoDraw(true);
        widget* w = GetWidget(OKAY_ID);
        w->set_help_text(gMPHelp[2].Rollover, NULL, false);
        w->enable(false);
        w = GetWidget(BACK_ID);
        w->set_help_text(gMPHelp[3].Rollover, NULL, false);
    }

    VA(0x005123d0, 0x4E)
    DC_ADDRESS(0x102c28, 0x44)
    MAC_ADDRESS(0x21cc6c, 0x78)
    OD_ADDRESS(0x5c3950, 0x59)
    DC_LOC(700, 4)
    virtual ~CHotSeatDlg()
    {
        delete_widgets();
    }

    VA(0x00512420, 0x4D)
    DC_ADDRESS(0x102c6c, 0x5c)
    MAC_ADDRESS(0x21cce4, 0x10c)
    OD_ADDRESS(0x5c39c0, 0x71)
    DC_LOC(707, 18)
    virtual int OnWidgetDeselect(int id, bool& bExitFlag)
    {
        switch (id) {
        case OKAY_ID:
            if (OnOK()) {
                bExitFlag = true;
                gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
            }
            break;

        case BACK_ID:
            bExitFlag = true;
            gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
            return 1;
        }

        return 0;
    }

    // These helpers expand in the two CHotSeatEdit overrides. They are
    // non-virtual. The 14 slots at 0x6401d8 end at CHotSeatEdit's table.
    // DC proves that UpdateOK only updates widget 519; OnKillFocus performs the
    // full-window redraw.
    DC_ADDRESS(0x102cc8, 0x30)
    DC_LOC(729, 6)
    void OnKillFocus(int id)
    {
        // Dead in retail (never read; SoD 3.1 /Od 0x5be49c, unconfirmed in
        // Complete): the index of the edit that lost the focus.
        int index = id - EDIT_0;
        UpdateOK();
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }

    DC_ADDRESS(0x102cf8, 0x54)
    MAC_ADDRESS(0x219cb8, 0x70)
    DC_LOC(737, 10)
    int GetPlayerCount()
    {
        int players = 0;
        for (int i = 0; i < kNumPlayers; ++i) {
            if (strlen(edit[i]->GetText()) > 0)
                ++players;
        }
        return players;
    }

    DC_ADDRESS(0x102d4c, 0x3c)
    DC_LOC(750, 4)
    void UpdateOK()
    {
        int count = GetPlayerCount();
        GetWidget(OKAY_ID)->enable(count > 1);
    }

    VA(0x00512470, 0xB2)
    DC_ADDRESS(0x102d88, 0x94)
    OD_ADDRESS(0x5c3a50, 0xcc)
    DC_LOC(756, 21)
    bool OnOK()
    {
        pHotSeatMan = new CHotSeatMan;

        for (int i = 0; i < kNumPlayers; ++i) {
            if (strlen(edit[i]->GetText()) > 0)
                pHotSeatMan->AddPlayer(edit[i]->GetText());
        }

        return true;
    }

    VA(0x00512530, 0x4)
    DC_ADDRESS(0x102e1c, 0x6)
    MAC_ADDRESS(0x21cdfc, 0x8)
    DC_LOC(780, 2)
    virtual textWidget* GetRolloverWidget()
    {
        return m_rollover;
    }
};
SIZE(CHotSeatDlg, 0x114);

static void SliderGames(int state, heroWindow* parent_window);

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x21d124, 0x6c, IMPLICIT_DTOR, CMPInputEdit)

VA(0x0050dee0, 0x7F)
DC_ADDRESS(0x0ffaec, 0x20)
MAC_ADDRESS(0x219c18, 0xa0)
OD_ADDRESS(0x5be450, 0x2e)
DC_LOC(854, 4)
void CHotSeatEdit::OnKillFocus()
{
    textEntryWidget::OnKillFocus();
    static_cast<CHotSeatDlg*>(parentWindow)->OnKillFocus(id);
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x21d0b8, 0x6c, IMPLICIT_DTOR, CHotSeatEdit)

// CHotSeatEdit and CMPInputEdit share CMPEdit's ring layout and inherited
// navigation slots. Preserve the qualified base call instead of casting between unrelated class copies.
VA(0x0050df60, 0xEE)
DC_ADDRESS(0x0ffb0c, 0x32)
MAC_ADDRESS(0x219d28, 0x12c)
OD_ADDRESS(0x5be5c0, 0x4f)
DC_LOC(860, 8)
int CHotSeatEdit::OnKeyPress(message& msg)
{
    int handled = CMPEdit::OnKeyPress(msg);

    static_cast<CHotSeatDlg*>(parentWindow)->UpdateOK();
    static_cast<CHotSeatDlg*>(parentWindow)->DrawWindow(
        true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    return handled;
}

// DC builds the same RMT path but elides deletion; Complete calls DeleteFileA.
// DC spells the comparison strnicmp, as does Windows.
DC_ADDRESS(0x0ffb40, 0x30)
MAC_ADDRESS(0x219e54, 0x94)
DC_LOC(872, 9)
void DeleteTempSaveGame(const char* filename)
{
    char cBuf[450];
    if (!strnicmp(filename, "RMT", 3)) {
        sprintf(cBuf, "%s%s", ".\\DATA\\", filename);
        DeleteFileA(cBuf);
    }
}

// DC's derived member types make each push_back convert through a widget*
// temporary, and DC 938..940 guards the host button's push like the
// hot-seat one. Complete registers the player edit before the two headers
// (the older DC run is header-first).
// DC multiplayerwindow.cpp:926/927 looks up the session and user headers
// through the text indexer.
VA(0x0050e050, 0xCFC)
DC_ADDRESS(0x0ffb70, 0x898)
MAC_ADDRESS(0x219ee8, 0xc3c)  // anchor-vtable 0x6400a0 + CHeroWindowEx base + DeleteFileA + 800x600 dims
OD_ADDRESS(0x5be6a0, 0xc6c)
DC_LOC(889, 112)
TMultiPlayerWindow::TMultiPlayerWindow()
    : CHeroWindowEx(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    x = 173;
    y = 55;
    width = 454;
    height = 490;
    type = DROP_SHADOW;
    g_multiplayerWindow = this;
    hostJoinScreen = false;

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new bitmapBorder(0, 0, 454, 490, BACKGROUND_ID, "mupopup.pcx", 0x800));

    hotSeat = NULL;
    if (!gbNoCDRom)
        hotSeat = new button(373, 78, 64, 48, HOT_SEAT_ID, "muBhot.def", 0, 1, false, 0, 2);

    ipx = new button(373, 135, 64, 48, IPX_ID, "muBipx.def", 0, 1, false, 0, 2);
    tcp = new button(373, 192, 64, 48, TCP_ID, "muBtcp.def", 0, 1, false, 0, 2);
    modem = new button(373, 249, 64, 48, MODEM_ID, "muBmodm.def", 0, 1, false, 0, 2);
    direct = new button(373, 306, 64, 48, DIRECT_ID, "muBdrct.def", 0, 1, false, 0, 2);
    online = new button(373, 363, 64, 48, ONLINE_ID, "mubonl.def", 0, 1, false, 0, 2);

    host = NULL;
    if (!gbNoCDRom)
        host = new button(373, 78, 64, 48, HOST_ID, "muBhost.def", 0, 1, false, 0, 2);

    join = new button(373, 135, 64, 48, JOIN_ID, "muBjoin.def", 0, 1, false, 0, 2);
    search = new button(373, 192, 64, 48, SEARCH_ID, "muBsrch.def", 0, 1, false, 0, 2);
    cancel = new button(373, 424, 64, 48, BACK_ID, "muBcanc.def", 0, 1, false,
                        KEYCODE_ESCAPE, 2);

    sessNameHeader = new textWidget(216 - x, 146 - y, 127, 18,
                                    (*GameText)[GENERAL_TEXT_SESSION_NAME], "smalfont.fnt",
                                    font::PRIMARY, SESS_NAME_HEADER_ID,
                                    font::CENTER_JUSTIFIED, 0, 8);
    userNameHeader = new textWidget(346 - x, 146 - y, 127, 18,
                                    (*GameText)[GENERAL_TEXT_USER_NAME], "smalfont.fnt",
                                    font::PRIMARY, USER_NAME_HEADER_ID,
                                    font::CENTER_JUSTIFIED, 0, 8);
    playerName = new CMultiPlayerWindowEdit(19, 436, 334, 18, 21,
                                            gConfig.cNetName, "smalfont.fnt",
                                            font::WHITE, font::LEFT_JUSTIFIED, NULL, 0, PLAYER_NAME_ID, 0x100, 0,
                                            7, 5);

    if (hotSeat)
        Widgets.push_back(hotSeat);
    Widgets.push_back(ipx);
    Widgets.push_back(tcp);
    Widgets.push_back(modem);
    Widgets.push_back(direct);
    Widgets.push_back(online);
    if (host)
        Widgets.push_back(host);
    Widgets.push_back(join);
    Widgets.push_back(search);
    Widgets.push_back(cancel);
    Widgets.push_back(playerName);
    Widgets.push_back(sessNameHeader);
    Widgets.push_back(userNameHeader);

    RolloverWidget = new textWidget(8, 465, 438, 18, NULL, "smalfont.fnt",
                                    font::PRIMARY, ROLLOVER_ID,
                                    font::CENTER_JUSTIFIED, 32, 8);
    Widgets.push_back(RolloverWidget);

    gameSlider = new slider(337, 81, 16, 330, SLIDER_ID, 10, SliderGames,
                              slider::BLUE, 0, false);
    Widgets.push_back(gameSlider);

    // DC line 956 retains 112 + i * 25.
    for (int i = 0; i < 12; i++)
        Widgets.push_back(new textWidget(
            18, 112 + i * 25, 317, 22, NULL, "smalfont.fnt", font::PRIMARY,
            GAMENAME_1_ID + i, font::CENTER_JUSTIFIED, 0, 8));

    splash = new bitmapBorder(16, 77, 338, 335, HERO_SPLASH_ID, "mumap.pcx", 0x800);
    Widgets.push_back(splash);

    AddWidgetsToMessageStream();
    SetFocus(playerName->id);
    gameSlider->SetResolution(0);

    pSessions = new CHeroSessions;
    sessTimer = 0;
    localIPAddress[0] = 0;
    sessionRefreshTimeout = 0;
    GameState = ResourceManager::GetSprite("muGstat.def");
    inSessionList = false;
    currentIndex = 0;
    currentGame = 0;

    SetHelpText(gMultiSelectionHelp + 1, ONLINE_ID, GAMENAME_1_ID, false);
    gameSlider->set_help_text(gMultiSelectionHelp[22].Rollover,
                              gMultiSelectionHelp[22].RightClick, false);
    cancel->set_help_text(gMultiSelectionHelp[24].Rollover,
                          gMultiSelectionHelp[24].RightClick, false);

    DeleteTempSaveGame(gConfig.cCurRemoteSend);

    GoMainMenu();
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x21cfe4, 0x60, IMPLICIT_DTOR, CMultiPlayerWindowEdit)

VA_COMPGEN(0x0050ede0, 0x21, SCALAR_DELETING_DTOR, CHeroSessions)

VA_COMPGEN(0x00558350, 0x54, IMPLICIT_DTOR, CHeroSessions)

VA_COMPGEN(0x0050edb0, 0x21, SCALAR_DELETING_DTOR, TMultiPlayerWindow)

// CHeroSessions declares no constructor; the compiler's own initializes the
// CAutoArray base for the window constructor's `new CHeroSessions`.
//
// Evidence: Dreamcast attributes CHeroSessions::CHeroSessions (dc 0x102fcc)
// to multiplayerwindow.cpp:1000, the closing line of the window's
// constructor (889..1000), as it does every implicit member. SoD 3.1 /Od
// emits it (0x5bf830) behind the window's deleting destructor, ahead of
// SliderGames.

// The slider's callback. Both builds use the global window, store its
// index, redraw, then call update; the parent is unused.
VA(0x0050ee10, 0x2a)
DC_ADDRESS(0x100408, 0x28)
MAC_ADDRESS(0x21ab24, 0x54)
OD_ADDRESS(0x5bf8e0, 0x43)
DC_LOC(1005, 5)
static void SliderGames(int state, heroWindow* parent_window)
{
    g_multiplayerWindow->currentIndex = state;
    g_multiplayerWindow->DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    g_multiplayerWindow->Update();
}

VA(0x0050ee40, 0xAB)
DC_ADDRESS(0x100430, 0x68)
MAC_ADDRESS(0x21ab78, 0x94)
OD_ADDRESS(0x5bf940, 0xac)
DC_LOC(1012, 10)
TMultiPlayerWindow::~TMultiPlayerWindow()
{
    g_multiplayerWindow = NULL;
    ResourceManager::Dispose(GameState);
    delete_widgets();
    pSessions->Destroy();
    delete pSessions;
}

VA(0x0050eef0, 0xC9)
DC_ADDRESS(0x100498, 0x84)
OD_ADDRESS(0x5bfa20, 0xe1)
DC_LOC(1025, 21)
void TMultiPlayerWindow::GoSessionList()
{
    inSessionList = true;
    showSplash = false;
    splash->hide();
    if (hotSeat)
        hotSeat->hide();
    ipx->hide();
    tcp->hide();
    modem->hide();
    direct->hide();
    if (host)
        host->show();
    join->show();
    search->hide();
    online->hide();
    userNameHeader->show();
    sessNameHeader->show();
}

VA(0x0050efc0, 0x12B)
DC_ADDRESS(0x10051c, 0xe0)
MAC_ADDRESS(0x21ac0c, 0xd8)
OD_ADDRESS(0x5bfb40, 0x11d)
DC_LOC(1049, 31)
void TMultiPlayerWindow::GoMainMenu()
{
    inSessionList = false;
    showSplash = true;
    sessTimer = 0;
    hostJoinScreen = false;
    splash->show();
    if (hotSeat)
        hotSeat->show();
    ipx->show();
    tcp->show();
    modem->show();
    direct->show();
    if (host)
        host->hide();
    join->hide();
    search->hide();
    online->show();
    userNameHeader->hide();
    sessNameHeader->hide();
    widget* w = GetWidget(IP_ADDRESS);
    if (w)
        w->hide();
    pSessions->Destroy();
}

VA(0x0050f0f0, 0x3E6)
DC_ADDRESS(0x1005fc, 0x3a6)
MAC_ADDRESS(0x21ace4, 0x184)  // anchor-callee: sole big drawing method (font::DrawBoundedString x3, CSprite::Draw, session-name strncpy/sprintf), size 0.99x DC
DC_LOC(1083, 107)
void TMultiPlayerWindow::Update()
{
    char temp[100];
    int gx = x;
    int gy = y;
    unsigned long count = pSessions->GetCount();
    CHeroSessions::eSessionStatus status;
    int numPlayers;
    int isSelected;
    char sessName[256];
    char userName[256];
    int numOpen = 0;
    bool haveName = false;

    const char* pn = playerName->GetText();
    bool selOpen = false;
    if (pn && strlen(pn) > 0)
        haveName = true;

    if (!showSplash) {
        if (count > 0) {
            DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            if (count >= 12)
                count = 12;
            for (int row = 0; row < count; ++row) {
                if (!pSessions->GetSessionInfo(
                        currentIndex + row, sessName, userName, numPlayers,
                        status))
                    return;

                isSelected = currentGame == row + currentIndex;
                if (status != CHeroSessions::closed) {
                    if (isSelected)
                        selOpen = true;
                    numOpen++;
                }

                GameState->Draw(0, status, 0, 0,
                                g_multiplayerWindow->GameState->GetWidth(),
                                g_multiplayerWindow->GameState->GetHeight(),
                                gpWindowManager->screenBitmap, gx + 18,
                                row * 25 + gy + 112, false, true);
                smallFont->DrawBoundedString(
                    sessName, gpWindowManager->screenBitmap, gx + 43,
                    row * 25 + gy + 112, 128, 22,
                    isSelected ? font::WHITE_HIGHLIGHT : font::PRIMARY,
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                smallFont->DrawBoundedString(
                    userName, gpWindowManager->screenBitmap, gx + 173,
                    row * 25 + gy + 112, 128, 22,
                    isSelected ? font::WHITE_HIGHLIGHT : font::PRIMARY,
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                sprintf(temp, "%d", numPlayers);
                smallFont->DrawBoundedString(
                    temp, gpWindowManager->screenBitmap, gx + 304,
                    row * 25 + gy + 112, 30, 22,
                    isSelected ? font::WHITE_HIGHLIGHT : font::PRIMARY,
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
            }

            if (numOpen > 0 && haveName && selOpen)
                join->enable(true);
            else
                join->enable(false);
            if (host) {
                host->enable(haveName);
                host->Draw();
            }
            join->Draw();
        } else {
            if (hostJoinScreen)
                join->enable(haveName);
            else
                join->enable(false);
            if (host)
                host->enable(haveName);
            DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        }
    } else {
        if (hostJoinScreen) {
            if (host)
                host->enable(haveName);
            join->enable(haveName);
        } else {
            if (hotSeat)
                hotSeat->enable(haveName);
            ipx->enable(haveName);
            tcp->enable(haveName);
            modem->enable(haveName);
            direct->enable(haveName);
        }
        DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }

    gpWindowManager->UpdateScreen(x, y, width, height);
}

// DC 1197..1297 fixes every arm's shape: CANCEL tests inSessionList
// positively, HOST nests its cancel test and host/join-screen test under the
// failed OnHost with the success flag in the else arm, and every arm leaves
// through break to the single return.
VA(0x0050f4e0, 0x458)
DC_ADDRESS(0x1009a4, 0x276)
MAC_ADDRESS(0x21ae68, 0x2e0)  // anchor-vtable 0x6400a0 slot 12 (OnWidgetDeselect)
DC_LOC(1192, 141)
int TMultiPlayerWindow::OnWidgetDeselect(int id, bool& bExitFlag)
{
    int game = 0;
    // Dead in retail (never read; SoD 3.1 /Od 0x5c0553, unconfirmed in
    // Complete): a cleared flag beside the game index. Name inferred.
    bool handled = false;
    switch (id) {
    case BACK_ID:
        if (inSessionList) {
            RemoteCleanup();
            GoMainMenu();
            DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            Update();
        } else {
            bExitFlag = true;
            gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
            RemoteCleanup();
        }
        break;

    case IPX_ID:
        GoSessionList();
        if (!OnIPX()) {
            bExitFlag = true;
            gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
            RemoteCleanup();
        }
        break;

    case TCP_ID:
        GoSessionList();
        if (!OnTCP()) {
            RemoteCleanup();
            bExitFlag = true;
            gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        }
        break;

    case MODEM_ID:
        GoSessionList();
        if (!OnModem()) {
            RemoteCleanup();
            bExitFlag = true;
            gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        }
        break;

    case DIRECT_ID:
        GoSessionList();
        if (!OnDirect()) {
            RemoteCleanup();
            bExitFlag = true;
            gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        }
        break;

    case ONLINE_ID:
        chdir("online");
        ShellExecuteA(hwndApp, "open", "autorun.exe", NULL, NULL, SW_SHOWNORMAL);
        ShutDown(NULL);
        break;

    case HOST_ID:
        if (!OnHost()) {
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL) {
                gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
                RemoteCleanup();
                bExitFlag = true;
            } else {
                if (hostJoinScreen) {
                    RemoteCleanup();
                    GoMainMenu();
                    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                    Update();
                }
            }
        } else {
            bExitFlag = true;
        }
        break;

    case JOIN_ID:
        if (OnJoin()) {
            bExitFlag = true;
        } else {
            if (hostJoinScreen) {
                RemoteCleanup();
                GoMainMenu();
                DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
                Update();
            }
        }
        break;

    case SEARCH_ID:
        if (OnSearch()) {
            bExitFlag = true;
        }
        break;

    case HOT_SEAT_ID:
        if (OnHotSeat()) {
            bExitFlag = true;
        }
        break;

    case GAMENAME_1_ID:
    case GAMENAME_2_ID:
    case GAMENAME_3_ID:
    case GAMENAME_4_ID:
    case GAMENAME_5_ID:
    case GAMENAME_6_ID:
    case GAMENAME_7_ID:
    case GAMENAME_8_ID:
    case GAMENAME_9_ID:
    case GAMENAME_10_ID:
    case GAMENAME_11_ID:
    case GAMENAME_12_ID:
        game = currentIndex + id - GAMENAME_1_ID;
        if (game < pSessions->GetCount()) {
            currentGame = game;
            Update();
        }
        break;

    case SLIDER_ID:
    case ROLLOVER_ID:
        break;
    }

    return 1;
}

// VC6 expands CheckSessions and RefreshSessions here even though their
// definitions follow WindowHandler in Dreamcast and SoD 3.1.
VA(0x0050f940, 0xC5)
DC_ADDRESS(0x100c1c, 0x28)
MAC_ADDRESS(0x21b148, 0x44)  // anchor-vtable 0x6400a0 slot 9 (WindowHandler); ret 4 = (this,message*)->int.
OD_ADDRESS(0x5c0950, 0x2e)
DC_LOC(1336, 5)
int TMultiPlayerWindow::WindowHandler(message& msg)
{
    PollSound();
    CheckSessions();

    return CHeroWindowEx::WindowHandler(msg);
}

// Expanded in OnTCP and the timed window handler.
DC_ADDRESS(0x100c44, 0x5a)
DC_LOC(1344, 13)
void TMultiPlayerWindow::RefreshSessions()
{
    pSessions->Destroy();
    pDPlay->EnumSessions(
        pSessions, sessionRefreshTimeout,
        DPENUMSESSIONS_ALL | DPENUMSESSIONS_ASYNC
            | DPENUMSESSIONS_PASSWORDREQUIRED);
    sessTimer = GameTime::Get();
    gameSlider->UpdateResolution(
        pSessions->GetCount() - 12);
    Update();
}

VA(0x0050fa10, 0x9F)
DC_ADDRESS(0x100ca0, 0x6a)
OD_ADDRESS(0x5c0a30, 0xa5)
DC_LOC(1359, 16)
bool TMultiPlayerWindow::JoinSession(CDPlaySession* pSession, const char* password)
{
    if (!pDPlay->JoinSession(&pSession->guidInstance,
                             const_cast<char*>(password)))
        return false;

    t_install_level installLevel = g_installedGameContext;
    gsThisNetPlayerInfo.dpid = pDPlay->CreatePlayer(
        gConfig.cNetName, &installLevel, sizeof(installLevel), NULL);
    strcpy(gsThisNetPlayerInfo.sName, gConfig.cNetName);
    gsThisNetPlayerInfo.m_installLevel = installLevel;

    if (pDPlay->GetLastError())
        return false;

    sessTimer = 0;
    return true;
}

// Mac calls InitRemote, then its Mac transport setup; Windows hosts through
// DirectPlay in this method.
VA(0x0050fab0, 0x106)
DC_ADDRESS(0x100d0c, 0x10a)
MAC_ADDRESS(0x21b18c, 0x7c)
DC_LOC(1378, 39)
bool TMultiPlayerWindow::HostSession(const char* sessName, const char* password)
{
    char sFullName[256];
    sprintf(sFullName,
            DATA_COMPGEN(0x006816e4, multiplayerSessionNameFormat, "%s%c%s"),
            sessName, 0xfa, gConfig.cNetName);

    unsigned long flags = 0;
    flags = DPSESSION_MIGRATEHOST;
    if (gbKeepAlive)
        flags |= DPSESSION_KEEPALIVE;
    if (iMPNetProtocol != MP_TCP)
        flags |= DPSESSION_DIRECTPLAYPROTOCOL;

    if (!pDPlay->HostSession(sFullName, flags, 8,
                             const_cast<char*>(password)))
        return false;

    t_install_level installLevel = g_installedGameContext;
    gsThisNetPlayerInfo.dpid = pDPlay->CreatePlayer(
        gConfig.cNetName, &installLevel, sizeof(installLevel), NULL);
    if (!gsThisNetPlayerInfo.dpid)
        return false;

    strcpy(gsThisNetPlayerInfo.sName, gConfig.cNetName);
    gsThisNetPlayerInfo.m_installLevel = installLevel;

    if (iMPNetProtocol == MP_TCP)
        pDPlay->GetIPAddress(gsThisNetPlayerInfo.dpid, localIPAddress);

    return true;
}

VA(0x0050fbc0, 0x86)
DC_ADDRESS(0x100e18, 0x7a)
DC_LOC(1420, 25)
bool TMultiPlayerWindow::InitRemote(eNetGameType netGameType, const char* sExtra, _DPCOMPORTADDRESS* comportInfo)
{
    DPCAPS dpCaps;

    iMPNetProtocol = netGameType;
    if (!::InitRemote(iMPNetProtocol, playerName->GetText()))
        return false;
    if (!InitConnection(const_cast<char*>(sExtra), comportInfo))
        return false;

    pDPlay->GetCaps(&dpCaps, true);
    sessionRefreshTimeout = dpCaps.dwTimeout + 100;
    if (iMPNetProtocol == MP_TCP)
        sessionRefreshTimeout = 1000;
    return true;
}

// The second timer read follows the complete refresh operation.
DC_ADDRESS(0x100e94, 0x3a)
DC_LOC(1449, 10)
void TMultiPlayerWindow::CheckSessions()
{
    if (!sessTimer)
        return;
    if (GameTime::ElapsedSince(sessTimer) > sessionRefreshTimeout) {
        RefreshSessions();
        sessTimer = GameTime::Get();
    }
}

// Complete inlines this body into OnHost; the nested member InitRemote call
// stays out of line.
DC_ADDRESS(0x100ed0, 0xc2)
DC_LOC(1461, 31)
bool TMultiPlayerWindow::OnModemHost()
{
    if (!InitRemote(MP_MODEM, NULL, NULL)) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_MODEM_CONNECTION_INITIALIZATION_ERROR],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    iMPExtendedType = 1;
    iMPBaseType = 1;
    ShowCursor(1);
    if (!HostSession((*GameText)[GENERAL_TEXT_MODEM_SESSION], NULL)) {
        ShowCursor(0);
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        RemoteCleanup();
        return false;
    }
    ShowCursor(0);
    return true;
}

VA(0x0050fc50, 0x14F)
DC_ADDRESS(0x100f94, 0xc4)
OD_ADDRESS(0x5c0ee0, 0x124)
DC_LOC(1495, 42)
bool TMultiPlayerWindow::OnDirectHost()
{
    // Dead in retail (never read; SoD 3.1 /Od 0x5c0ee0, unconfirmed in
    // Complete): four of a DPCOMPORTADDRESS's five fields filled (never the
    // parity) while InitRemote is passed NULL.
    DPCOMPORTADDRESS comportInfo;
    comportInfo.dwComPort = 1;
    comportInfo.dwBaudRate = CBR_19200;
    comportInfo.dwStopBits = 1;
    comportInfo.dwFlowControl = DPCPA_DTRFLOW;

    if (!InitRemote(MP_SERIAL, NULL, NULL)) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_SERIAL_CONNECTION_INITIALIZATION_ERROR],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    iMPExtendedType = 1;
    iMPBaseType = 1;
    ShowCursor(1);

    if (!HostSession((*GameText)[GENERAL_TEXT_SERIAL_SESSION], NULL)) {
        ShowCursor(0);
        if (pDPlay->GetLastError() != DPERR_USERCANCEL)
            NormalDialog(
                (*GameText)[GENERAL_TEXT_SERIAL_CONNECTION_HOST_ERROR],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        RemoteCleanup();
        return false;
    }

    ShowCursor(0);
    return true;
}

VA(0x0050fda0, 0x2B7)
DC_ADDRESS(0x101058, 0x15e)
MAC_ADDRESS(0x21b208, 0x4fc)
DC_LOC(1540, 41)
bool TMultiPlayerWindow::OnHost()
{
    if (iMPNetProtocol == MP_MODEM)
        return OnModemHost();

    if (iMPNetProtocol == MP_SERIAL)
        return OnDirectHost();

    iMPExtendedType = 1;
    iMPBaseType = 1;
    strcpy(gConfig.cNetName, playerName->GetText());

    CMPInputDlg sessDlg(20, 20);
    sessDlg.field1->SetText((*GameText)[GENERAL_TEXT_MY_GAME]);
    sessDlg.header1->SetText(gMPHelp[6].Rollover);
    sessDlg.header2->SetText((*GameText)[GENERAL_TEXT_PASSWORD]);
    sessDlg.field1->set_help_text(gMPHelp[4].Rollover, NULL, false);
    sessDlg.field2->set_help_text(gMPHelp[5].Rollover, NULL, false);
    sessDlg.DoModal(false);

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
        return false;

    const char* password = NULL;
    password = sessDlg.field2->GetText();
    if (!strlen(password))
        password = NULL;
    if (!HostSession(sessDlg.field1->GetText(), password))
        return false;
    return true;
}

// Mac-only body: the implicit destructor CodeWarrior emits, with the delete
// flag, for slot 0 of this class's RTTI-named Mac vtable. Windows has no
// separate body: its slot 0 shares another class's deleting wrapper.
MAC_COMPGEN_ADDRESS(0x21b77c, 0x60, IMPLICIT_DTOR, CMPEdit)

VA_COMPGEN(0x005109e0, 0x21, SCALAR_DELETING_DTOR, CMPInputDlg)

VA(0x00510a10, 0x298)
DC_ADDRESS(0x1011b8, 0x1bc)
OD_ADDRESS(0x5c1f10, 0x1f3)
DC_LOC(1588, 71)
bool TMultiPlayerWindow::OnModemJoin()
{
    if (!InitRemote(MP_MODEM, NULL, NULL)) {
        if (pDPlay->GetLastError() != DPERR_USERCANCEL)
            NormalDialog(
                (*GameText)[GENERAL_TEXT_MODEM_CONNECTION_INITIALIZATION_ERROR],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    ShowCursor(1);
    pSessions->Destroy();
    for (int retry = 0; retry < 3; ++retry) {
        pDPlay->EnumSessions(
            pSessions, 0,
            DPENUMSESSIONS_ALL | DPENUMSESSIONS_PASSWORDREQUIRED);
        if (pDPlay->GetLastError() == DPERR_USERCANCEL)
            break;
        if (!retry)
            gpWindowManager->UpdateScreen();
        if (pSessions->GetCount() > 0)
            break;
    }

    if (!pSessions->GetCount()) {
        ShowCursor(0);
        if (pDPlay->GetLastError() != DPERR_USERCANCEL)
            NormalDialog(
                (*GameText)[GENERAL_TEXT_NETWORK_NO_SESSIONS_FOUND],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    ShowCursor(0);
    CDPlaySession* session = pSessions->Get(0);
    ::Sleep(1000);
    if (!JoinSession(session, NULL)) {
        if (pDPlay->GetLastError() != DPERR_USERCANCEL)
            NormalDialog(
                (*GameText)[GENERAL_TEXT_SESSION_CONNECTION_ERROR],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }
    return true;
}

VA(0x00510cb0, 0x282)
DC_ADDRESS(0x101374, 0x19c)
OD_ADDRESS(0x5c2180, 0x215)
DC_LOC(1665, 73)
bool TMultiPlayerWindow::OnDirectJoin()
{
    // Dead in retail (never read; SoD 3.1 /Od 0x5c2180, unconfirmed in
    // Complete): the unused port settings, as in OnDirectHost but at 57600
    // baud, and enumFailed cleared ahead of the retry loop that always assigns
    // it.
    DPCOMPORTADDRESS comportInfo;
    comportInfo.dwComPort = 1;
    comportInfo.dwBaudRate = CBR_57600;
    comportInfo.dwStopBits = 1;
    comportInfo.dwFlowControl = DPCPA_DTRFLOW;

    if (!InitRemote(MP_SERIAL, NULL, NULL)) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_SERIAL_CONNECTION_INITIALIZATION_ERROR],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    pSessions->Destroy();
    ShowCursor(1);
    bool enumFailed = false;
    for (int retry = 0; retry < 2; ++retry) {
        enumFailed = !pDPlay->EnumSessions(
            pSessions, sessionRefreshTimeout,
            DPENUMSESSIONS_ALL | DPENUMSESSIONS_PASSWORDREQUIRED);
        if (pDPlay->GetLastError() == DPERR_USERCANCEL)
            break;
        if (enumFailed)
            break;
        if (!retry)
            gpWindowManager->UpdateScreen();
        if (pSessions->GetCount() > 0)
            break;
        if (!retry)
            ::Sleep(500);
    }

    if (!pSessions->GetCount()) {
        ShowCursor(0);
        NormalDialog(
            (*GameText)[GENERAL_TEXT_NETWORK_GAME_NOT_FOUND],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        RemoteCleanup();
        iMPNetProtocol = MP_SERIAL;
        return false;
    }

    ShowCursor(0);
    CDPlaySession* session = pSessions->Get(0);
    if (!JoinSession(session, NULL)) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_SESSION_CONNECTION_ERROR],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }
    return true;
}

VA(0x00510f40, 0x380)
DC_ADDRESS(0x101510, 0x26e)
MAC_ADDRESS(0x21c398, 0x50)
OD_ADDRESS(0x5c2420, 0x31e)
DC_LOC(1744, 75)
bool TMultiPlayerWindow::OnJoin()
{
    if (iMPNetProtocol == MP_MODEM)
        return OnModemJoin();
    if (iMPNetProtocol == MP_SERIAL)
        return OnDirectJoin();

    gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
    iMPExtendedType = 2;
    iMPBaseType = 1;
    gbWaitForRemoteReceive = 1;
    strcpy(gConfig.cNetName, playerName->GetText());

    char sessName[256];
    char userName[256];
    int numPlayers;
    CHeroSessions::eSessionStatus status;
    if (!pSessions->GetSessionInfo(static_cast<unsigned long>(currentGame),
                                   sessName, userName,
                                   numPlayers, status))
        return false;

    CDPlaySession* session = pSessions->Get(currentGame);
    if (!session)
        return false;

    const char* password = NULL;
    CMPInputDlg dlg(20, 20);
    if (session->IsPasswordProtected()) {
        dlg.header1->SetText(gMPHelp[6].Rollover);
        dlg.header2->SetText((*GameText)[GENERAL_TEXT_PASSWORD]);
        dlg.field1->enable(false);
        dlg.field1->SetText(sessName);
        dlg.DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        dlg.SetFocus(dlg.field2->id);
        dlg.field1->set_help_text(gMPHelp[6].Rollover, NULL, false);
        dlg.field2->set_help_text(gMPHelp[5].Rollover, NULL, false);
        dlg.DoModal(false);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
            return false;
        password = dlg.field2->GetText();
    }

    if (JoinSession(session, password))
        return true;

    const char* errorText = (*GameText)[GENERAL_TEXT_SESSION_CONNECTION_ERROR];
    if (pDPlay->GetLastError() == DPERR_INVALIDPASSWORD)
        errorText = (*GameText)[GENERAL_TEXT_INVALID_PASSWORD];
    NormalDialog(errorText, NORMAL_DIALOG_DEFAULT, -1, -1,
                 -1, 0, -1, 0, -1, 0, -1, 0);
    return false;
}

VA(0x005112e0, 0x101)
DC_ADDRESS(0x101780, 0x4)
MAC_ADDRESS(0x21c3e8, 0xc0)
DC_LOC(1822, 58)  // DC stub
bool GetIPAddress(char* sIPAddress)
{
    WORD versionRequested;
    int result;
    SOCKET socketHandle = INVALID_SOCKET;
    sockaddr_in address;
    in_addr internetAddress;
    WSADATA wsaData;

    versionRequested = MAKEWORD(1, 1);
    result = WSAStartup(versionRequested, &wsaData);
    if (result != 0)
        return false;

    socketHandle = socket(AF_INET, SOCK_DGRAM, 0);
    if (socketHandle == INVALID_SOCKET)
        return false;

    address.sin_family = AF_INET;
    address.sin_port = htons(2000);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    result = bind(socketHandle, reinterpret_cast<const sockaddr*>(&address),
        sizeof(address));
    if (result == SOCKET_ERROR)
        return false;
    u_long nonBlocking = 1;
    result = ioctlsocket(socketHandle, FIONBIO, &nonBlocking);
    if (result == SOCKET_ERROR)
        return false;
    char hostName[256];
    result = gethostname(hostName, 255);
    if (result == SOCKET_ERROR)
        return false;

    // Retail bug: the failure returns above leave the socket open and
    // WinSock started, and gethostbyname's result is used unchecked.
    hostent* host = gethostbyname(hostName);
    internetAddress = *reinterpret_cast<in_addr*>(host->h_addr_list[0]);
    strcpy(sIPAddress, inet_ntoa(internetAddress));
    closesocket(socketHandle);
    return true;
}

VA(0x005113f0, 0x263)
DC_ADDRESS(0x101784, 0x166)
MAC_ADDRESS(0x21c4a8, 0x1d4)
DC_LOC(1884, 37)
bool TMultiPlayerWindow::OnTCP()
{
    char sIPAddress[80];

    if (!InitRemote(MP_TCP, NULL, NULL)) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_TCP_IP_CONNECTION_INITIALIZATION_ERROR],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    if (host)
        host->show();
    join->show();
    search->show();
    search->enable(true);
    join->enable(false);

    if (GetIPAddress(sIPAddress)) {
        if (!GetWidget(IP_ADDRESS)) {
            textWidget* ipWidget = new textWidget(
                0, 16, width, 50, NULL, "bigfont.fnt", font::PRIMARY,
                IP_ADDRESS, font::CENTER_JUSTIFIED, 0, 8);
            char addressText[256];
            Widgets.push_back(ipWidget);
            AddWidget(ipWidget, -1);
            sprintf(addressText, (*GameText)[GENERAL_TEXT_IP_ADDRESS_FORMAT], sIPAddress);
            ipWidget->SetText(addressText);
        }
    }

    RefreshSessions();
    return true;
}

// Complete expands this helper, OnModem and OnDirect in OnWidgetDeselect's
// arms; the IPX arm's session setup there is the member InitRemote this
// helper calls.
//
// Evidence: Dreamcast keeps all three out of line at lines 1924, 2025 and
// 2043, and SoD 3.1 /Od emits them as ordinary functions in that order
// (0x5c2c00 behind OnTCP, 0x5c3c80 and 0x5c3d20 behind OnHotSeat and its
// dialog).
DC_ADDRESS(0x1018ec, 0x7e)
DC_LOC(1924, 16)
bool TMultiPlayerWindow::OnIPX()
{
    if (!InitRemote(MP_IPX, NULL, NULL)) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_IPX_CONNECTION_INITIALIZATION_ERROR],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    if (host)
        host->show();
    join->show();
    join->enable(false);
    RefreshSessions();
    return true;
}

// DC lines 1947/1948 look up the two headers through the text indexer.
// Complete expands CMPInputDlg's constructor at this site, asks for a TCP
// address, tears down the browser's current DirectPlay connection, and runs
// one bounded session enumeration. The four failure dialogs are pinned by
// their folded general-text indices (459, 463, 456, then GetErrorDesc), and
// the Dreamcast xref graph independently records exactly four NormalDialog
// calls plus JoinSession, InitRemote, CAutoArray::Destroy and CHourGlass.
// Retail expands the first two ~CMPInputDlg sites and retains the three
// late destructor calls. A byte-identity-gated C2 trace reproduces those
// decisions (caller cb 574, budget 1148). The missing late call sites in a
// mismatching build come from merged cleanup paths, not over-inlining.
VA(0x00511660, 0x666)  // caller slot + complete TCP search flow
DC_ADDRESS(0x10196c, 0x294)
OD_ADDRESS(0x5c2ce0, 0x32d)
DC_LOC(1944, 58)
bool TMultiPlayerWindow::OnSearch()
{
    CMPInputDlg searchDlg(20, 20);
    searchDlg.header1->SetText((*GameText)[GENERAL_TEXT_NETWORK_HOST_ADDRESS_PROMPT]);
    searchDlg.header2->SetText((*GameText)[GENERAL_TEXT_PASSWORD_OPTIONAL]);
    searchDlg.field1->set_help_text(gMPHelp[7].Rollover, NULL, false);
    searchDlg.field2->set_help_text(gMPHelp[5].Rollover, NULL, false);
    searchDlg.DisableOK();
    searchDlg.DoModal(false);

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
        return false;

    RemoteCleanup();
    if (!InitRemote(MP_TCP, searchDlg.field1->GetText(), NULL)) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_TCP_IP_CONNECTION_INITIALIZATION_ERROR],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    CHourGlass hourGlass(true);
    pSessions->Destroy();
    pDPlay->EnumSessions(
        pSessions, 5000,
        DPENUMSESSIONS_ALL | DPENUMSESSIONS_PASSWORDREQUIRED);

    if (!pSessions->GetCount()) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_IP_ADDRESS_WAS_NOT_FOUND],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        RemoteCleanup();
        InitRemote(MP_TCP, NULL, NULL);
        return false;
    }

    // The session is a named local, as in the sibling join flows: the SoD
    // 3.1 /Od body (0x5c2ce0) stores Get's result before it stages
    // JoinSession's arguments.
    CDPlaySession* session = pSessions->Get(0);
    if (!JoinSession(session, NULL)) {
        long lastError = pDPlay->GetLastError();
        NormalDialog(
            (*GameText)[GENERAL_TEXT_SESSION_CONNECTION_ERROR],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        char sErr[256];
        pDPlay->GetErrorDesc(lastError, sErr);
        NormalDialog(sErr, NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
        RemoteCleanup();
        InitRemote(MP_TCP, NULL, NULL);
        return false;
    }
    return true;
}

VA(0x00511d40, 0xD1)
DC_ADDRESS(0x101c00, 0x4a)
MAC_ADDRESS(0x21c710, 0x55c)
OD_ADDRESS(0x5c3120, 0xac)
DC_LOC(2009, 11)
bool TMultiPlayerWindow::OnHotSeat()
{
    CHotSeatDlg dlg;
    dlg.DoModal(false);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
        return false;
    iMPNetProtocol = MP_HOTSEAT;
    return true;
}

// Mac uses the same host and join controls for AppleTalk. Its
// OnWidgetDeselect jump table (section 1, 0x5b138) sends button 103
// to the call at 0x21af3c. The callee at 0x21c67c sets protocol 1.
// Buttons 105 and 106, modem and serial here, both take the default
// path at 0x21b128 there. The Mac sprites are muBapl.def and muBtcp.def.
DC_ADDRESS(0x101c4c, 0x56)
DC_LOC(2025, 15)
bool TMultiPlayerWindow::OnModem()
{
    iMPNetProtocol = MP_MODEM;
    hostJoinScreen = true;
    splash->show();
    if (host)
        host->show();
    join->show();
    join->enable(true);
    Update();
    return true;
}

DC_ADDRESS(0x101ca4, 0x56)
DC_LOC(2043, 15)
bool TMultiPlayerWindow::OnDirect()
{
    iMPNetProtocol = MP_SERIAL;
    hostJoinScreen = true;
    splash->show();
    if (host)
        host->show();
    join->show();
    join->enable(true);
    Update();
    return true;
}

// Dead in retail (never called; SoD 3.1 /Od 0x5c3dc0, unconfirmed in
// Complete): nothing calls it, so the linker drops its body.
// The ordinary platform query uses the PC ANSI OSVERSIONINFO representation.
DC_ADDRESS(0x101cfc, 0x5c)
OD_ADDRESS(0x5c3dc0, 0x4b)
DC_LOC(2061, 15)
bool TMultiPlayerWindow::IsNT()
{
    OSVERSIONINFOA versionInfo;
    versionInfo.dwOSVersionInfoSize = sizeof(versionInfo);
    BOOL gotVersion = GetVersionExA(&versionInfo);
    if (gotVersion && versionInfo.dwPlatformId == VER_PLATFORM_WIN32_NT)
        return true;
    return false;
}

VA_COMPGEN(0x00512540, 0x21, SCALAR_DELETING_DTOR, CHotSeatDlg)

// E:\gamedcs\array.h:51. DC emits this CDPlaySession specialization from
// dxplay.obj, while Complete's selected COMDAT physically occupies the
// multiplayerwindow.obj band and is called by OnSearch. The active template
// definition is in array.h.
template
VA(0x00512570, 0x53)  // exact selected COMDAT
void CAutoArray<CDPlaySession>::Destroy(bool deleteData);

// E:\gamedcs\array.h:113,127. These selected CAutoArray<CDPlaySession>
// COMDATs physically occupy multiplayerwindow.obj and DC records the same
// specialization in this module. Their definitions are in array.h.
template
VA(0x005125d0, 0x3A)  // exact selected COMDAT
bool CAutoArray<CDPlaySession>::Delete(unsigned long elementNbr);

template
VA(0x00512610, 0x5B)  // exact selected COMDAT
bool CAutoArray<CDPlaySession>::Insert(
    unsigned long nextElementNbr, CDPlaySession* element);

VA_COMPGEN(0x00512670, 0x6C, SCALAR_DELETING_DTOR, CAutoArray)
