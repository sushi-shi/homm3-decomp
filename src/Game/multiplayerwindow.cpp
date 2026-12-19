#include "va.h"

#include <direct.h>

#include "multiplayerwindow.h"

#include "border.h"
#include "button.h"
#include "csprite.h"

#include "gametypewindow.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "netgame.h"
#include "playercount.h"
#include "prefs.h"
#include "remote.h"
#include "resourcemanager.h"
#include "slider.h"
#include "soundmgr.h"
#include "text.h"
#include "terrain.h"
#include "textresource.h"
#include "videogamestate.h"
#include "winmgr.h"

// The player name edit and the slider callback both use the active window.
DATA(0x0069ca28) static TMultiPlayerWindow* g_multiplayerWindow;

// Evidence: Dreamcast also defines pHotSeatMan in multiplayerwindow.cpp.
DATA(0x0069ca50) CHotSeatMan* pHotSeatMan = NULL;

// Dead in retail (never called; SoD 3.1 /Od 0x5be2c0, unconfirmed in
// Complete): use the rollover for both help strings if only one is given.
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

// This field supplies the local player name for hosting and joining.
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

    // Let the window handle Enter. Other edits can change which buttons
    // are available.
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

// HostSession packs two names into one DirectPlay string.
//
//     session name | FA | host player name | 00       (bytes in hex)
//
// Without a separator the whole string names the session.
DC_ADDRESS(0x101f34, 0xe0)
DC_LOC(174, 35)
inline bool CHeroSessions::GetSessionInfo(unsigned long index, char* sessName,
                                          char* userName, int& numPlayers,
                                          eSessionStatus& status)
{
    CDPlaySession* pSession = Get(index);
    if (!pSession)
        return false;

    char sTemp[2];
    sTemp[0] = static_cast<char>(0xfa);
    sTemp[1] = 0;
    char* split = strstr(pSession->sessionName, sTemp);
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

// Hosts always allow migration. Keep-alive can be turned off separately.
DATA(0x00681628) bool gbKeepAlive = true;

// Both dialogs link the edit fields into a ring. The two-field dialog
// uses the same neighbor in either direction. Hot seat wraps from the
// last name back to the first.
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

    DC_ADDRESS(0x1020b4, 0x6)
    DC_LOC(269, 2)
    void SetNextEdit(CMPEdit* pNextEdit) { m_nextEdit = pNextEdit; }

    DC_ADDRESS(0x1020bc, 0x6)
    DC_LOC(274, 2)
    void SetPrevEdit(CMPEdit* pPrevEdit) { m_prevEdit = pPrevEdit; }

    // Up and Shift+Tab move to the previous field. Down, Tab and
    // Enter advance to the next one. An inactive neighbor leaves the
    // focus where it is.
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
            || msg.codeX == KEYCODE_UP) {
            OnPrevEdit();
            return 1;
        }

        if (msg.codeX == KEYCODE_TAB || msg.codeX == KEYCODE_ENTER
            || msg.codeX == KEYCODE_DOWN) {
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

    VA(0x00511cd0, 0x62)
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
    virtual int OnKeyPress(message& msg);
};

// Edit each hot-seat player's name directly in its row.
//
// Evidence: Complete creates CHotSeatEdit with both CMPEdit links and
// the 0x640210 vtable. Dreamcast constructs textWidget here and opens
// an on-screen keyboard to change the name.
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

// Host and Search prompt for a name or address and an optional password.
// Join fills the first field with the session name and disables it.
//
// Evidence: CMPInputEdit calls UpdateOK through slot 14. This extra
// virtual belongs to CMPInputDlg alone.
class CMPInputDlg : public CHeroWindowEx {
public:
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

    VA(0x00510060, 0x6F7)
    DC_ADDRESS(0x1022f4, 0x424)
    OD_ADDRESS(0x5c1280, 0x526)
    DC_LOC(418, 45)
    CMPInputDlg(int maxChars1, int maxChars2)
        : CHeroWindowEx((SCREEN_WIDTH - 232) / 2,
                        (SCREEN_HEIGHT - 212) / 2, 232, 212,
                        SAVEBACK | DROP_SHADOW)
    {
        // Dead in retail (never read; SoD 3.1 /Od 0x5c1280, unconfirmed in
        // Complete): a zeroed local.
        int unused = 0;

        Widgets.reserve(6);
        Widgets.push_back(new bitmapBorder(0, 0, width, height, BACKGROUND_ID,
                                           "MuDialog.pcx", widget::BITMAP_BORDER));

        field1 = new CMPInputEdit(17, 66, 198, 23, maxChars1, "", "smalfont.fnt",
                                  font::WHITE, font::LEFT_JUSTIFIED, NULL, 0, FIELD1_ID, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
        field2 = new CMPInputEdit(17, 115, 198, 23, maxChars2, "", "smalfont.fnt",
                                  font::WHITE, font::LEFT_JUSTIFIED, NULL, 0, FIELD2_ID, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
        field1->SetNextEdit(field2);
        field2->SetNextEdit(field1);
        field1->SetPrevEdit(field2);
        field2->SetPrevEdit(field1);

        header1 = new textWidget(17, 43, 198, 18, "", "smalfont.fnt", font::WHITE,
                                 -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
        header2 = new textWidget(17, 92, 198, 18, "", "smalfont.fnt", font::WHITE,
                                 -1, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);

        Widgets.push_back(field1);
        Widgets.push_back(field2);
        Widgets.push_back(header1);
        Widgets.push_back(header2);
        Widgets.push_back(new button(26, 143, 64, 32, OKAY_ID, "mubchck.def", 0, 1,
                                     false, KEYCODE_ENTER, widget::BUTTON));
        Widgets.push_back(new button(142, 143, 64, 32, BACK_ID, "mubcanc.def", 0, 1,
                                     false, KEYCODE_ESCAPE, widget::BUTTON));

        rollover = new textWidget(8, 186, 216, 18, NULL, "smalfont.fnt", font::PRIMARY,
                                  ROLLOVER_ID, font::CENTER_JUSTIFIED, 32, widget::TEXT_WIDGET);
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

    // The second field is optional. Only an editable first field needs text.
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

// Hot seat accepts any two or more names. Empty slots are skipped
// when OnOK builds the player list.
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
    CHotSeatEdit* edit[kNumPlayers];  // +0x50
    textWidget* m_rollover;  // +0x70
    THelpText gHotSeatHelp[20];

    VA(0x00511e20, 0x5A1)
    DC_ADDRESS(0x1028c4, 0x364)
    DC_LOC(629, 69)
    CHotSeatDlg()
        : CHeroWindowEx((SCREEN_WIDTH - 363) / 2,
                        (SCREEN_HEIGHT - 407) / 2, 363, 407,
                        SAVEBACK | DROP_SHADOW)
    {
        int i = 0;
        Widgets.reserve(19);
        Widgets.push_back(new bitmapBorder(0, 0, width, height, BACKGROUND_ID,
                                           "muhotsea.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new textWidget(0, 30, width, 150,
                                         (*GameText)[GENERAL_TEXT_HOTSEAT_NAME_PROMPT], "bigfont.fnt",
                                         font::WHITE, HEADER_ID,
                                         font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

        int sy = 178;
        for (i = 0; i < kNumPlayers; i++) {
            edit[i] = new CHotSeatEdit(277 - x, sy - y, 281, 18,
                                       CHotSeatMan::PLAYER_NAME_SIZE, "",
                                       "smalfont.fnt", font::WHITE, font::LEFT_JUSTIFIED, NULL, 0,
                                       EDIT_0 + i, widget::TEXT_ENTRY_WIDGET, 0, 7, 5);
            edit[i]->set_help_text(gMPHelp[1].Rollover, gMPHelp[1].RightClick, false);
            Widgets.push_back(edit[i]);
            sy += 30;
        }

        for (i = 0; i < kNumPlayers - 1; i++)
            edit[i]->SetNextEdit(edit[i + 1]);
        for (i = 1; i < kNumPlayers; i++)
            edit[i]->SetPrevEdit(edit[i - 1]);
        edit[0]->SetPrevEdit(edit[kNumPlayers - 1]);
        edit[kNumPlayers - 1]->SetNextEdit(edit[0]);

        Widgets.push_back(new button(95, 338, 64, 32, OKAY_ID, "mubchck.def", 0, 1,
                                     false, KEYCODE_ENTER, widget::BUTTON));
        Widgets.push_back(new button(205, 338, 64, 32, BACK_ID, "mubcanc.def", 0, 1,
                                     false, KEYCODE_ESCAPE, widget::BUTTON));

        m_rollover = new textWidget(10, 382, width - 20, 18, NULL, "smalfont.fnt",
                                    font::PRIMARY, ROLLOVER_ID,
                                    font::CENTER_JUSTIFIED, 32, widget::TEXT_WIDGET);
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

    // The edit redraws the dialog after UpdateOK changes the button state.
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

MAC_COMPGEN_ADDRESS(0x21d0b8, 0x6c, IMPLICIT_DTOR, CHotSeatEdit)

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

// Only names beginning with RMT qualify as temporary saves.
//
// Evidence: Dreamcast builds the same path but omits the deletion.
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

// The right column changes with the transport. Y is in pixels from
// the top of the window. No-CD mode omits Host and Hot Seat.
//
//      Y    main menu       IPX / TCP       modem / direct
//     78    Hot Seat        Host            Host
//    135    IPX             Join            Join
//    192    TCP             Search (TCP)
//    249    Modem
//    306    Direct
//    363    Online
//    424    Back            Back            Back
//
// Evidence: Windows registers the player edit before both headers.
// Dreamcast adds the headers first.
VA(0x0050e050, 0xCFC)
DC_ADDRESS(0x0ffb70, 0x898)
MAC_ADDRESS(0x219ee8, 0xc3c)
OD_ADDRESS(0x5be6a0, 0xc6c)
DC_LOC(889, 112)
TMultiPlayerWindow::TMultiPlayerWindow()
    : CHeroWindowEx(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0)
{
    x = 173;
    y = 55;
    width = 454;
    height = 490;
    type = DROP_SHADOW;
    g_multiplayerWindow = this;
    hostJoinScreen = false;

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new bitmapBorder(0, 0, 454, 490, BACKGROUND_ID, "mupopup.pcx", widget::BITMAP_BORDER));

    hotSeat = NULL;
    if (!gbNoCDRom)
        hotSeat = new button(373, 78, 64, 48, HOT_SEAT_ID, "muBhot.def", 0, 1, false, 0, widget::BUTTON);

    ipx = new button(373, 135, 64, 48, IPX_ID, "muBipx.def", 0, 1, false, 0, widget::BUTTON);
    tcp = new button(373, 192, 64, 48, TCP_ID, "muBtcp.def", 0, 1, false, 0, widget::BUTTON);
    modem = new button(373, 249, 64, 48, MODEM_ID, "muBmodm.def", 0, 1, false, 0, widget::BUTTON);
    direct = new button(373, 306, 64, 48, DIRECT_ID, "muBdrct.def", 0, 1, false, 0, widget::BUTTON);
    online = new button(373, 363, 64, 48, ONLINE_ID, "mubonl.def", 0, 1, false, 0, widget::BUTTON);

    host = NULL;
    if (!gbNoCDRom)
        host = new button(373, 78, 64, 48, HOST_ID, "muBhost.def", 0, 1, false, 0, widget::BUTTON);

    join = new button(373, 135, 64, 48, JOIN_ID, "muBjoin.def", 0, 1, false, 0, widget::BUTTON);
    search = new button(373, 192, 64, 48, SEARCH_ID, "muBsrch.def", 0, 1, false, 0, widget::BUTTON);
    cancel = new button(373, 424, 64, 48, BACK_ID, "muBcanc.def", 0, 1, false,
                        KEYCODE_ESCAPE, widget::BUTTON);

    sessNameHeader = new textWidget(216 - x, 146 - y, 127, 18,
                                    (*GameText)[GENERAL_TEXT_SESSION_NAME], "smalfont.fnt",
                                    font::PRIMARY, SESS_NAME_HEADER_ID,
                                    font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
    userNameHeader = new textWidget(346 - x, 146 - y, 127, 18,
                                    (*GameText)[GENERAL_TEXT_USER_NAME], "smalfont.fnt",
                                    font::PRIMARY, USER_NAME_HEADER_ID,
                                    font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
    playerName = new CMultiPlayerWindowEdit(19, 436, 334, 18,
                                            sizeof(gConfig.cNetName),
                                            gConfig.cNetName, "smalfont.fnt",
                                            font::WHITE, font::LEFT_JUSTIFIED, NULL, 0, PLAYER_NAME_ID, widget::TEXT_ENTRY_WIDGET, 0,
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
                                    font::CENTER_JUSTIFIED, 32, widget::TEXT_WIDGET);
    Widgets.push_back(RolloverWidget);

    gameSlider = new slider(337, 81, 16, 330, SLIDER_ID, 10, SliderGames,
                              slider::BLUE, 0, false);
    Widgets.push_back(gameSlider);

    for (int i = 0; i < 12; i++)
        Widgets.push_back(new textWidget(
            18, 112 + i * 25, 317, 22, NULL, "smalfont.fnt", font::PRIMARY,
            GAMENAME_1_ID + i, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET));

    splash = new bitmapBorder(16, 77, 338, 335, HERO_SPLASH_ID, "mumap.pcx", widget::BITMAP_BORDER);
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

MAC_COMPGEN_ADDRESS(0x21cfe4, 0x60, IMPLICIT_DTOR, CMultiPlayerWindowEdit)

VA_COMPGEN(0x0050ede0, 0x21, SCALAR_DELETING_DTOR, CHeroSessions)

VA_COMPGEN(0x00558350, 0x54, IMPLICIT_DTOR, CHeroSessions)

VA_COMPGEN(0x0050edb0, 0x21, SCALAR_DELETING_DTOR, TMultiPlayerWindow)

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

// The row widgets receive clicks. Draw the contents at these
// X offsets from the window. Each row begins 25 pixels below the last.
//
//    18    43                173              304     337
//    +-----+-----------------+----------------+-------+----+
//    |icon | session name    | host name      | count | ^  |  y = 112
//    +-----+-----------------+----------------+-------+    |
//    |     |                 |                |       |    |  y = 137
//    .     .                 .                .       .    .
//    |     |                 |                |       | v  |  y = 387
//    +-----+-----------------+----------------+-------+----+
VA(0x0050f0f0, 0x3E6)
DC_ADDRESS(0x1005fc, 0x3a6)
MAC_ADDRESS(0x21ace4, 0x184)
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

// Back returns to transport selection from a session screen. At the
// main menu it exits multiplayer.
VA(0x0050f4e0, 0x458)
DC_ADDRESS(0x1009a4, 0x276)
MAC_ADDRESS(0x21ae68, 0x2e0)  // anchor-vtable 0x6400a0 slot 12 (OnWidgetDeselect)
DC_LOC(1192, 141)
int TMultiPlayerWindow::OnWidgetDeselect(int id, bool& bExitFlag)
{
    int game = 0;
    // Dead in retail (never read; SoD 3.1 /Od 0x5c0553, unconfirmed in Complete):
    // A flag is cleared beside the game index.
    bool unused = false;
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

VA(0x0050f940, 0xC5)
DC_ADDRESS(0x100c1c, 0x28)
MAC_ADDRESS(0x21b148, 0x44)
OD_ADDRESS(0x5c0950, 0x2e)
DC_LOC(1336, 5)
int TMultiPlayerWindow::WindowHandler(message& msg)
{
    PollSound();
    CheckSessions();

    return CHeroWindowEx::WindowHandler(msg);
}

DC_ADDRESS(0x100c44, 0x5a)
DC_LOC(1344, 13)
void TMultiPlayerWindow::RefreshSessions()
{
    pSessions->Destroy();
    pDPlay->EnumSessions(
        pSessions, sessionRefreshTimeout,
        DPENUMSESSIONS_ALL | DPENUMSESSIONS_ASYNC
            | DPENUMSESSIONS_PASSWORDREQUIRED);
    // Retail bug: 13 sessions need two starting positions to show
    // rows 1 to 12 and then rows 2 to 13. This supplies just one.
    // The slider clamps its state on refresh without updating currentIndex.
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

    if (!pDPlay->HostSession(sFullName, flags, kNumPlayers,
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

// Restart the timeout after the browser finishes drawing the results.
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
    // Complete): the host sets four serial port fields, leaving parity
    // untouched. InitRemote receives NULL for the port settings.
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
    // Complete): the guest sets the port speed to 57600 baud, but
    // InitRemote still receives NULL. The first call to EnumSessions
    // overwrites the initial value of enumFailed.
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

// Retail bug: WSAStartup has no matching WSACleanup here. Failures in
// bind, ioctlsocket or gethostname also leave the socket open.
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

    // Retail bug: a failed name lookup leaves host null here.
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

    // Retail bug: Back hides this widget. Returning to TCP finds the
    // hidden widget and skips both displaying and refreshing the address.
    if (GetIPAddress(sIPAddress)) {
        if (!GetWidget(IP_ADDRESS)) {
            textWidget* ipWidget = new textWidget(
                0, 16, width, 50, NULL, "bigfont.fnt", font::PRIMARY,
                IP_ADDRESS, font::CENTER_JUSTIFIED, 0, widget::TEXT_WIDGET);
            char sOut[256];
            Widgets.push_back(ipWidget);
            AddWidget(ipWidget, -1);
            sprintf(sOut, (*GameText)[GENERAL_TEXT_IP_ADDRESS_FORMAT], sIPAddress);
            ipWidget->SetText(sOut);
        }
    }

    RefreshSessions();
    return true;
}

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

// Search connects to a specific TCP address and waits up to five seconds
// for sessions. A failed search or join resets the connection for browsing.
VA(0x00511660, 0x666)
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

    // Retail bug: Search prompts for a password, then tries the first
    // session without passing the password to DirectPlay.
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

// Modem and direct connections offer the same Host and Join actions.
//
// Evidence: Mac offers AppleTalk in place of IPX and omits modem and
// serial. Its AppleTalk screen uses this pair of controls.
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
// Complete): checks for Windows NT.
DC_ADDRESS(0x101cfc, 0x5c)
OD_ADDRESS(0x5c3dc0, 0x4b)
DC_LOC(2061, 15)
bool TMultiPlayerWindow::IsNT()
{
    OSVERSIONINFOA vInfo;
    vInfo.dwOSVersionInfoSize = sizeof(vInfo);
    BOOL gotVersion = GetVersionExA(&vInfo);
    if (gotVersion && vInfo.dwPlatformId == VER_PLATFORM_WIN32_NT)
        return true;
    return false;
}

VA_COMPGEN(0x00512540, 0x21, SCALAR_DELETING_DTOR, CHotSeatDlg)

template
VA(0x00512570, 0x53)
void CAutoArray<CDPlaySession>::Destroy(bool deleteData);

template
VA(0x005125d0, 0x3A)
bool CAutoArray<CDPlaySession>::Delete(unsigned long elementNbr);

template
VA(0x00512610, 0x5B)
bool CAutoArray<CDPlaySession>::Insert(
    unsigned long nextElementNbr, CDPlaySession* element);

VA_COMPGEN(0x00512670, 0x6C, SCALAR_DELETING_DTOR, CAutoArray)
