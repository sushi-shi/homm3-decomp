#include "era.h"
#include "era_wallpaper.h"

#include "multiplayerwindow.h"
#include "hdoptions.h"

#include "border.h"
#include "button.h"
#include "charset.h"
#include "csprite.h"

#include "gametypewindow.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "language.h"
#include "netgame.h"
#include "playercount.h"
#include "prefs.h"
#include "remote.h"
#include "resourcemanager.h"
#include "slider.h"
#include "soundmgr.h"
#include "text.h"
#include "terrain.h"
#include "text_compare.h"
#include "textresource.h"
#include "videogamestate.h"
#include "winmgr.h"
#include "Platform/Clock.h"
#include "Platform/Folder.h"
#include "Platform/Input.h"
#include "Platform/Notice.h"
#include "screengeometry.h"

// The player name edit and the slider callback both use the active window.
static TMultiPlayerWindow* g_multiplayerWindow;

CHotSeatMan* pHotSeatMan = NULL;

// Never called. Use the rollover for both help strings if only one is given.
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

    CMultiPlayerWindowEdit(i32 textWidgetX, i32 textWidgetY,
        i32 textWidgetWidth, i32 textWidgetHeight, i32 textStringSize,
        const char* textString, const char* textFontName, i32 colorIndex,
        font::EJustify justification, const char* backgroundIconName,
        i32 backgroundFrame, i32 textWidgetId, i32 textWidgetStyle,
        i32 iReadType, i32 textInsetX, i32 textInsetY)
        : textEntryWidget(textWidgetX, textWidgetY, textWidgetWidth,
              textWidgetHeight, textStringSize, textString, textFontName,
              colorIndex, justification, backgroundIconName, backgroundFrame,
              textWidgetId, textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
    }

    // Let the window handle Enter. Other edits can change which buttons
    // are available.
    virtual i32 OnKeyPress(message& msg)
    {
        if (GetCharPressed(msg) == KEYCODE_ENTER)
            return 0;

        i32 result = textEntryWidget::OnKeyPress(msg);
        if (!result)
            return result;
        g_multiplayerWindow->Update();
        return result;
    }
};

// HostSession packs two names into one string.
//
//     session name | FA | host player name | 00       (bytes in hex)
static const i32 SESSION_NAME_SEPARATOR = 0xfa;

// The frames of the icon before a session's name.
enum eSessionStatus {
    SESSION_CLOSED,
    SESSION_OPEN,
    SESSION_PASSWORD
};

static eSessionStatus GetSessionStatus(const platform::NetworkSession& session)
{
    if (!session.open)
        return SESSION_CLOSED;
    return session.hasPassword ? SESSION_PASSWORD : SESSION_OPEN;
}

// Without a separator the whole string names the session.
static void GetSessionNames(const platform::NetworkSession& session,
                            char* sessName, char* userName)
{
    strcpy(sessName, session.name);
    userName[0] = 0;
    char* split = strchr(sessName, SESSION_NAME_SEPARATOR);
    if (split) {
        *split = 0;
        strcpy(userName, split + 1);
    }
}

// Both dialogs link the edit fields into a ring. The two-field dialog
// uses the same neighbor in either direction. Hot seat wraps from the
// last name back to the first.
class CMPEdit : public textEntryWidget {
private:
    CMPEdit* m_nextEdit;
    CMPEdit* m_prevEdit;

public:
    CMPEdit(i32 textWidgetX, i32 textWidgetY,
        i32 textWidgetWidth, i32 textWidgetHeight, i32 textStringSize,
        const char* textString, const char* textFontName, i32 colorIndex,
        font::EJustify justification, const char* backgroundIconName,
        i32 backgroundFrame, i32 textWidgetId, i32 textWidgetStyle,
        i32 iReadType, i32 textInsetX, i32 textInsetY)
        : textEntryWidget(textWidgetX, textWidgetY, textWidgetWidth,
              textWidgetHeight, textStringSize, textString, textFontName,
              colorIndex, justification, backgroundIconName, backgroundFrame,
              textWidgetId, textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
        m_nextEdit = NULL;
        m_prevEdit = NULL;
    }

    void SetNextEdit(CMPEdit* pNextEdit) { m_nextEdit = pNextEdit; }

    void SetPrevEdit(CMPEdit* pPrevEdit) { m_prevEdit = pPrevEdit; }

    // Up and Shift+Tab move to the previous field. Down, Tab and
    // Enter advance to the next one. An inactive neighbor leaves the
    // focus where it is.
    virtual i32 OnKeyPress(message& msg)
    {
        if (!focus)
            return 0;

        bool shift = platform::isModifierDown(platform::modifierShift);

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

        i32 result = textEntryWidget::OnKeyPress(msg);
        return result;
    }

    virtual void OnNextEdit()
    {
        if (!m_nextEdit)
            return;
        if (m_nextEdit->status & widget::WIDGET_ACTIVE)
            parentWindow->SetFocus(m_nextEdit->id);
    }

    virtual void OnPrevEdit()
    {
        if (!m_prevEdit)
            return;
        if (m_prevEdit->status & widget::WIDGET_ACTIVE)
            parentWindow->SetFocus(m_prevEdit->id);
    }

    virtual void SetFocus(bool state)
    {
        textEntryWidget::SetFocus(state);
    }
};

class CMPInputEdit : public CMPEdit {
public:

    CMPInputEdit(i32 textWidgetX, i32 textWidgetY,
        i32 textWidgetWidth, i32 textWidgetHeight, i32 textStringSize,
        const char* textString, const char* textFontName, i32 colorIndex,
        font::EJustify justification, const char* backgroundIconName,
        i32 backgroundFrame, i32 textWidgetId, i32 textWidgetStyle,
        i32 iReadType, i32 textInsetX, i32 textInsetY)
        : CMPEdit(textWidgetX, textWidgetY, textWidgetWidth,
              textWidgetHeight, textStringSize, textString, textFontName,
              colorIndex, justification, backgroundIconName, backgroundFrame,
              textWidgetId, textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
    }
    virtual i32 OnKeyPress(message& msg);
};

// Edit each hot-seat player's name directly in its row.
class CHotSeatEdit : public CMPEdit {
public:
    CHotSeatEdit(i32 textWidgetX, i32 textWidgetY,
        i32 textWidgetWidth, i32 textWidgetHeight, i32 textStringSize,
        const char* textString, const char* textFontName, i32 colorIndex,
        font::EJustify justification, const char* backgroundIconName,
        i32 backgroundFrame, i32 textWidgetId, i32 textWidgetStyle,
        i32 readType, i32 textInsetX, i32 textInsetY)
        : CMPEdit(textWidgetX, textWidgetY, textWidgetWidth,
              textWidgetHeight, textStringSize, textString, textFontName,
              colorIndex, justification, backgroundIconName, backgroundFrame,
              textWidgetId, textWidgetStyle, readType, textInsetX, textInsetY)
    {
    }
    virtual void OnKillFocus();
    virtual i32 OnKeyPress(message& msg);
};

// Host and Search prompt for a name or address and an optional password.
// Join fills the first field with the session name and disables it.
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
    enum { WINDOW_WIDTH = 232, WINDOW_HEIGHT = 212 };

    CMPInputEdit* field1;
    CMPInputEdit* field2;
    textWidget* header1;
    textWidget* header2;
    textWidget* rollover;

    CMPInputDlg(i32 maxChars1, i32 maxChars2)
        : CHeroWindowEx(gScreen.originX + (LAYOUT_WIDTH - WINDOW_WIDTH) / 2,
                        gScreen.originY + (LAYOUT_HEIGHT - WINDOW_HEIGHT) / 2,
                        WINDOW_WIDTH, WINDOW_HEIGHT, SAVEBACK | DROP_SHADOW)
    {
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
                                 NO_WIDGET_ID, font::CENTER_JUSTIFIED);
        header2 = new textWidget(17, 92, 198, 18, "", "smalfont.fnt", font::WHITE,
                                 NO_WIDGET_ID, font::CENTER_JUSTIFIED);

        Widgets.push_back(field1);
        Widgets.push_back(field2);
        Widgets.push_back(header1);
        Widgets.push_back(header2);
        Widgets.push_back(new button(
            26, 143, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, OKAY_ID, "mubchck.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER));
        Widgets.push_back(new button(
            142, 143, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, BACK_ID, "mubcanc.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE));

        rollover = new textWidget(8, 186, 216, 18, NULL, "smalfont.fnt", font::PRIMARY,
                                  ROLLOVER_ID, font::CENTER_JUSTIFIED, 32);
        Widgets.push_back(rollover);

        AddWidgetsToMessageStream();
        SetFocus(field1->id);
        field1->SetAutoDraw(true);
        field2->SetAutoDraw(true);
        GetWidget(OKAY_ID)->set_help_text(gMPHelp[2].Rollover, NULL, false);
        GetWidget(BACK_ID)->set_help_text(gMPHelp[3].Rollover, NULL, false);
    }

    virtual ~CMPInputDlg()
    {
        delete_widgets();
    }

    virtual i32 OnWidgetDeselect(i32 id, bool& bExitFlag)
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
    bool OnOK()
    {
        if (field1->status & widget::WIDGET_ACTIVE) {
            if (!strlen(field1->GetText()))
                return false;
        }
        return true;
    }

    virtual textWidget* GetRolloverWidget()
    {
        return rollover;
    }

    virtual void UpdateOK()
    {
        if (field1->status & widget::WIDGET_ACTIVE) {
            if (!strlen(field1->GetText()))
                GetWidget(OKAY_ID)->enable(false);
            else
                GetWidget(OKAY_ID)->enable(true);
            DrawWindow(true);
        }
    }

    void DisableOK()
    {
        GetWidget(OKAY_ID)->enable(false);
    }
};

i32 CMPInputEdit::OnKeyPress(message& msg)
{
    i32 handled = CMPEdit::OnKeyPress(msg);

    static_cast<CMPInputDlg*>(parentWindow)->UpdateOK();
    return handled;
}

std::string CHotSeatMan::DefaultName(const char* name, i32 player)
{
    // The suffix shares the 20-byte field. Reserve its two bytes only
    // when generating default names. Manual names use the entire field.
    return std::string(name, CharacterSet::fit(name, kMaxPlayerNameLength - 2))
        + (player == 0 ? " 1" : " 2");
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
    enum { WINDOW_WIDTH = 363, WINDOW_HEIGHT = 407 };
    CHotSeatEdit* edit[kNumPlayers];
    textWidget* m_rollover;
    THelpText gHotSeatHelp[20];

    CHotSeatDlg()
        : CHeroWindowEx(gScreen.originX + (LAYOUT_WIDTH - WINDOW_WIDTH) / 2,
                        gScreen.originY + (LAYOUT_HEIGHT - WINDOW_HEIGHT) / 2,
                        WINDOW_WIDTH, WINDOW_HEIGHT, SAVEBACK | DROP_SHADOW)
    {
        i32 i = 0;
        Widgets.reserve(19);
        Widgets.push_back(new bitmapBorder(0, 0, width, height, BACKGROUND_ID,
                                           "muhotsea.pcx", widget::BITMAP_BORDER));
        Widgets.push_back(new textWidget(0, 30, width, 150,
                                         (*GameText)[GENERAL_TEXT_HOTSEAT_NAME_PROMPT], "bigfont.fnt",
                                         font::WHITE, HEADER_ID, font::CENTER_JUSTIFIED));

        i32 sy = 178;
        for (i = 0; i < kNumPlayers; i++) {
            edit[i] = new CHotSeatEdit(gScreen.originX + 277 - x,
                                       gScreen.originY + sy - y, 281, 18,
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

        Widgets.push_back(new button(
            95, 338, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, OKAY_ID, "mubchck.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER));
        Widgets.push_back(new button(
            205, 338, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT, BACK_ID, "mubcanc.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE));

        m_rollover = new textWidget(10, 382, width - 20, 18, NULL, "smalfont.fnt",
                                    font::PRIMARY, ROLLOVER_ID,
                                    font::CENTER_JUSTIFIED, 32);
        Widgets.push_back(m_rollover);

        AddWidgetsToMessageStream();
        const char* name = g_multiplayerWindow->playerName->GetText();
        const bool named = gHDOptions.active || Era::installed();
        edit[0]->SetText(name);
        // The HD edition proposes a second player, so that OK is ready at
        // once. ERA names two players after the first one.
        if (gHDOptions.active) {
            edit[1]->SetText(language::Tr("hd.second_player_name"));
        } else if (named) {
            for (i = 0; i < 2; ++i)
                edit[i]->SetText(CHotSeatMan::DefaultName(name, i).c_str());
        }
        SetFocus(edit[0]->id);
        for (i = 0; i < kNumPlayers; i++)
            edit[i]->SetAutoDraw(true);
        widget* w = GetWidget(OKAY_ID);
        w->set_help_text(gMPHelp[2].Rollover, NULL, false);
        w->enable(named);
        w = GetWidget(BACK_ID);
        w->set_help_text(gMPHelp[3].Rollover, NULL, false);
    }

    virtual ~CHotSeatDlg()
    {
        delete_widgets();
    }

    virtual i32 OnWidgetDeselect(i32 id, bool& bExitFlag)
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
    void OnKillFocus(i32)
    {
        UpdateOK();
        DrawWindow(true);
    }

    i32 GetPlayerCount()
    {
        i32 players = 0;
        for (i32 i = 0; i < kNumPlayers; ++i) {
            if (strlen(edit[i]->GetText()) > 0)
                ++players;
        }
        return players;
    }

    void UpdateOK()
    {
        i32 count = GetPlayerCount();
        GetWidget(OKAY_ID)->enable(count > 1);
    }

    bool OnOK()
    {
        pHotSeatMan = new CHotSeatMan;

        for (i32 i = 0; i < kNumPlayers; ++i) {
            if (strlen(edit[i]->GetText()) > 0)
                pHotSeatMan->AddPlayer(edit[i]->GetText());
        }

        return true;
    }

    virtual textWidget* GetRolloverWidget()
    {
        return m_rollover;
    }
};

static void SliderGames(i32 state, heroWindow* parent_window);

void CHotSeatEdit::OnKillFocus()
{
    textEntryWidget::OnKillFocus();
    static_cast<CHotSeatDlg*>(parentWindow)->OnKillFocus(id);
}

// In the HD edition Enter in a name presses OK instead of moving to the
// next name: the box leaves it to the dialog.
i32 CHotSeatEdit::OnKeyPress(message& msg)
{
    i32 handled;
    if (gHDOptions.active && msg.codeX == KEYCODE_ENTER)
        handled = textEntryWidget::OnKeyPress(msg);
    else
        handled = CMPEdit::OnKeyPress(msg);

    static_cast<CHotSeatDlg*>(parentWindow)->UpdateOK();
    static_cast<CHotSeatDlg*>(parentWindow)->DrawWindow(true);
    return handled;
}

// Only names beginning with RMT qualify as temporary saves.
void DeleteTempSaveGame(const char* filename)
{
    char cBuf[450];
    if (!compareIgnoringCase(filename, "RMT", 3)) {
        sprintf(cBuf, "%s%s", ".\\DATA\\", filename);
        platform::deleteFile(cBuf);
    }
}

const i32 g_sessionRows = TMultiPlayerWindow::GAMENAME_12_ID
    - TMultiPlayerWindow::GAMENAME_1_ID + 1;

// The right column changes with the transport. Y is in pixels from
// the top of the window.
//
//      Y    main menu       IPX / TCP       modem / direct
//     78    Hot Seat        Host            Host
//    135    IPX             Join            Join
//    192    TCP             Search (TCP)
//    249    Modem
//    306    Direct
//    363    Online
//    424    Back            Back            Back
TMultiPlayerWindow::TMultiPlayerWindow()
    : CHeroWindowEx(0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT, NORMAL)
{
    x = gScreen.originX + 173;
    y = gScreen.originY + 55;
    width = 454;
    height = 490;
    type = DROP_SHADOW;
    g_multiplayerWindow = this;
    hostJoinScreen = false;

    Widgets.reserve(NWIDGETS);

    Widgets.push_back(new bitmapBorder(0, 0, 454, 490, BACKGROUND_ID, "mupopup.pcx", widget::BITMAP_BORDER));

    hotSeat = new button(373, 78, 64, 48, HOT_SEAT_ID, "muBhot.def");

    ipx = new button(373, 135, 64, 48, IPX_ID, "muBipx.def");
    tcp = new button(373, 192, 64, 48, TCP_ID, "muBtcp.def");
    modem = new button(373, 249, 64, 48, MODEM_ID, "muBmodm.def");
    direct = new button(373, 306, 64, 48, DIRECT_ID, "muBdrct.def");
    online = new button(373, 363, 64, 48, ONLINE_ID, "mubonl.def");

    host = new button(373, 78, 64, 48, HOST_ID, "muBhost.def");

    join = new button(373, 135, 64, 48, JOIN_ID, "muBjoin.def");
    search = new button(373, 192, 64, 48, SEARCH_ID, "muBsrch.def");
    // Back keeps the full 48-pixel hit area of this column even though
    // the same button image in the player dialogs is only 32 pixels tall.
    cancel = new button(373, 424, 64, 48, BACK_ID, "muBcanc.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ESCAPE);

    // The headers of the list's two columns.
    const i32 headerY = 146;
    const i32 headerWidth = 127;
    const i32 headerHeight = 18;
    sessNameHeader = new textWidget(gScreen.originX + 216 - x,
                                    gScreen.originY + headerY - y, headerWidth, headerHeight,
                                    (*GameText)[GENERAL_TEXT_SESSION_NAME], "smalfont.fnt",
                                    font::PRIMARY, SESS_NAME_HEADER_ID, font::CENTER_JUSTIFIED);
    userNameHeader = new textWidget(gScreen.originX + 346 - x,
                                    gScreen.originY + headerY - y, headerWidth, headerHeight,
                                    (*GameText)[GENERAL_TEXT_USER_NAME], "smalfont.fnt",
                                    font::PRIMARY, USER_NAME_HEADER_ID, font::CENTER_JUSTIFIED);
    playerName = new CMultiPlayerWindowEdit(19, 436, 334, 18,
                                            kNetworkNameBytes,
                                            gConfig.cNetName, "smalfont.fnt",
                                            font::WHITE, font::LEFT_JUSTIFIED, NULL, 0, PLAYER_NAME_ID, widget::TEXT_ENTRY_WIDGET, 0,
                                            7, 5);

    Widgets.push_back(hotSeat);
    Widgets.push_back(ipx);
    Widgets.push_back(tcp);
    Widgets.push_back(modem);
    Widgets.push_back(direct);
    Widgets.push_back(online);
    Widgets.push_back(host);
    Widgets.push_back(join);
    Widgets.push_back(search);
    Widgets.push_back(cancel);
    Widgets.push_back(playerName);
    Widgets.push_back(sessNameHeader);
    Widgets.push_back(userNameHeader);

    RolloverWidget = new textWidget(8, 465, 438, 18, NULL, "smalfont.fnt",
                                    font::PRIMARY, ROLLOVER_ID,
                                    font::CENTER_JUSTIFIED, 32);
    Widgets.push_back(RolloverWidget);

    gameSlider = new slider(337, 81, SLIDER_FRAME_SIZE, 330, SLIDER_ID, 10, SliderGames,
                              slider::BLUE);
    Widgets.push_back(gameSlider);

    for (i32 i = 0; i < g_sessionRows; i++)
        Widgets.push_back(new textWidget(
            18, 112 + i * 25, 317, 22, NULL, "smalfont.fnt", font::PRIMARY,
            GAMENAME_1_ID + i, font::CENTER_JUSTIFIED));

    splash = new bitmapBorder(16, 77, 338, 335, HERO_SPLASH_ID, Era::menuPicture("mumap.pcx"), widget::BITMAP_BORDER);
    Widgets.push_back(splash);

    AddWidgetsToMessageStream();
    SetFocus(playerName->id);
    gameSlider->SetResolution(0);

    sessTimer = 0;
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

static void SliderGames(i32 state, heroWindow* parent_window)
{
    g_multiplayerWindow->currentIndex = state;
    g_multiplayerWindow->DrawWindow(false);
    g_multiplayerWindow->Update();
}

TMultiPlayerWindow::~TMultiPlayerWindow()
{
    g_multiplayerWindow = NULL;
    ResourceManager::Dispose(GameState);
    delete_widgets();
}

void TMultiPlayerWindow::GoSessionList()
{
    inSessionList = true;
    showSplash = false;
    splash->hide();
    hotSeat->hide();
    ipx->hide();
    tcp->hide();
    modem->hide();
    direct->hide();
    host->show();
    join->show();
    search->hide();
    online->hide();
    userNameHeader->show();
    sessNameHeader->show();
}

void TMultiPlayerWindow::GoMainMenu()
{
    inSessionList = false;
    showSplash = true;
    sessTimer = 0;
    hostJoinScreen = false;
    splash->show();
    hotSeat->show();
    ipx->show();
    tcp->show();
    modem->show();
    direct->show();
    host->hide();
    join->hide();
    search->hide();
    online->show();
    userNameHeader->hide();
    sessNameHeader->hide();
    widget* w = GetWidget(IP_ADDRESS);
    if (w)
        w->hide();
    sessions.clear();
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
void TMultiPlayerWindow::Update()
{
    char temp[100];
    i32 gx = x;
    i32 gy = y;
    i32 count = sessions.size();
    i32 isSelected;
    char sessName[256];
    char userName[256];
    i32 numOpen = 0;
    bool haveName = false;

    const char* pn = playerName->GetText();
    bool selOpen = false;
    if (pn && strlen(pn) > 0)
        haveName = true;

    if (!showSplash) {
        if (count > 0) {
            DrawWindow(false);
            if (count >= g_sessionRows)
                count = g_sessionRows;
            for (i32 row = 0; row < count; ++row) {
                if (currentIndex + row >= sessions.size())
                    return;
                const platform::NetworkSession& session = sessions[currentIndex + row];
                const eSessionStatus status = GetSessionStatus(session);
                GetSessionNames(session, sessName, userName);

                isSelected = currentGame == row + currentIndex;
                if (status != SESSION_CLOSED) {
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
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
                smallFont->DrawBoundedString(
                    userName, gpWindowManager->screenBitmap, gx + 173,
                    row * 25 + gy + 112, 128, 22,
                    isSelected ? font::WHITE_HIGHLIGHT : font::PRIMARY,
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
                sprintf(temp, "%d", session.playerCount);
                smallFont->DrawBoundedString(
                    temp, gpWindowManager->screenBitmap, gx + 304,
                    row * 25 + gy + 112, 30, 22,
                    isSelected ? font::WHITE_HIGHLIGHT : font::PRIMARY,
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
            }

            if (numOpen > 0 && haveName && selOpen)
                join->enable(true);
            else
                join->enable(false);
            host->enable(haveName);
            host->Draw();
            join->Draw();
        } else {
            if (hostJoinScreen)
                join->enable(haveName);
            else
                join->enable(false);
            host->enable(haveName);
            DrawWindow(false);
        }
    } else {
        if (hostJoinScreen) {
            host->enable(haveName);
            join->enable(haveName);
        } else {
            hotSeat->enable(haveName);
            ipx->enable(haveName);
            tcp->enable(haveName);
            modem->enable(haveName);
            direct->enable(haveName);
        }
        DrawWindow(false);
    }

    gpWindowManager->UpdateScreen(x, y, width, height);
}

// Back returns to transport selection from a session screen. At the
// main menu it exits multiplayer.
i32 TMultiPlayerWindow::OnWidgetDeselect(i32 id, bool& bExitFlag)
{
    i32 game = 0;
    switch (id) {
    case BACK_ID:
        if (inSessionList) {
            RemoteCleanup();
            GoMainMenu();
            DrawWindow(true);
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
        platform::changeFolder("online");
        platform::openProgram("autorun.exe");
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
                    DrawWindow(true);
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
                DrawWindow(true);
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
        if (game < sessions.size()) {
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

i32 TMultiPlayerWindow::WindowHandler(message& msg)
{
    PollSound();
    CheckSessions();

    return CHeroWindowEx::WindowHandler(msg);
}

// The list is read again this often, in milliseconds.
static const u32 g_sessionRefreshTime = 1000;

void TMultiPlayerWindow::RefreshSessions()
{
    sessions = platform::findSessions(0);
    // Retail bug: 13 sessions need two starting positions to show
    // rows 1 to 12 and then rows 2 to 13. This supplies just one.
    // The slider clamps its state on refresh without updating currentIndex.
    sessTimer = GameTime::Get();
    gameSlider->UpdateResolution(
        static_cast<i32>(sessions.size()) - g_sessionRows);
    Update();
}

static platform::NetworkPlayer LocalPlayer()
{
    platform::NetworkPlayer player;
    player.id = 0;
    strcpy(player.name, gConfig.cNetName);
    player.installLevel = g_installedGameContext;
    return player;
}

static void SetLocalPlayer(const platform::NetworkPlayer& player)
{
    gsThisNetPlayerInfo.dpid = player.id;
    strcpy(gsThisNetPlayerInfo.sName, player.name);
    gsThisNetPlayerInfo.m_installLevel = g_installedGameContext;
}

platform::JoinResult TMultiPlayerWindow::JoinSession(
    const platform::NetworkSession& session, const char* password)
{
    platform::NetworkPlayer player = LocalPlayer();
    const platform::JoinResult result = platform::joinSession(session.id, password, &player);
    if (result == platform::joinSucceeded) {
        SetLocalPlayer(player);
        sessTimer = 0;
    }
    return result;
}

bool TMultiPlayerWindow::HostSession(const char* sessName, const char* password)
{
    char sFullName[256];
    sprintf(sFullName,
            "%s%c%s",
            sessName, SESSION_NAME_SEPARATOR, gConfig.cNetName);

    platform::NetworkPlayer player = LocalPlayer();
    if (!platform::hostSession(sFullName, password, kNumPlayers, &player))
        return false;
    SetLocalPlayer(player);
    return true;
}

bool TMultiPlayerWindow::InitRemote(eNetGameType netGameType, const char* address)
{
    iMPNetProtocol = netGameType;
    ::InitRemote(iMPNetProtocol, playerName->GetText());
    return InitConnection(address);
}

// Restart the timeout after the browser finishes drawing the results.
void TMultiPlayerWindow::CheckSessions()
{
    if (!sessTimer)
        return;
    if (GameTime::ElapsedSince(sessTimer) > g_sessionRefreshTime) {
        RefreshSessions();
        sessTimer = GameTime::Get();
    }
}

bool TMultiPlayerWindow::OnModemHost()
{
    if (!InitRemote(MP_MODEM, NULL)) {
        NormalDialog((*GameText)[GENERAL_TEXT_MODEM_CONNECTION_INITIALIZATION_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }

    iMPExtendedType = MP_EXTENDED_HOST;
    iMPBaseType = MP_BASE_NETWORK;
    platform::showSystemPointer(true);
    if (!HostSession((*GameText)[GENERAL_TEXT_MODEM_SESSION], NULL)) {
        platform::showSystemPointer(false);
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        RemoteCleanup();
        return false;
    }
    platform::showSystemPointer(false);
    return true;
}

bool TMultiPlayerWindow::OnDirectHost()
{
    if (!InitRemote(MP_SERIAL, NULL)) {
        NormalDialog((*GameText)[GENERAL_TEXT_SERIAL_CONNECTION_INITIALIZATION_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }

    iMPExtendedType = MP_EXTENDED_HOST;
    iMPBaseType = MP_BASE_NETWORK;
    platform::showSystemPointer(true);

    if (!HostSession((*GameText)[GENERAL_TEXT_SERIAL_SESSION], NULL)) {
        platform::showSystemPointer(false);
        NormalDialog((*GameText)[GENERAL_TEXT_SERIAL_CONNECTION_HOST_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        RemoteCleanup();
        return false;
    }

    platform::showSystemPointer(false);
    return true;
}

bool TMultiPlayerWindow::OnHost()
{
    if (iMPNetProtocol == MP_MODEM)
        return OnModemHost();

    if (iMPNetProtocol == MP_SERIAL)
        return OnDirectHost();

    iMPExtendedType = MP_EXTENDED_HOST;
    iMPBaseType = MP_BASE_NETWORK;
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

bool TMultiPlayerWindow::OnModemJoin()
{
    if (!InitRemote(MP_MODEM, NULL)) {
        NormalDialog((*GameText)[GENERAL_TEXT_MODEM_CONNECTION_INITIALIZATION_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }

    platform::showSystemPointer(true);
    sessions.clear();
    for (i32 retry = 0; retry < 3 && sessions.empty(); ++retry) {
        sessions = platform::findSessions(g_sessionRefreshTime);
        if (!retry)
            gpWindowManager->UpdateScreen();
    }
    platform::showSystemPointer(false);

    if (sessions.empty()) {
        NormalDialog((*GameText)[GENERAL_TEXT_NETWORK_NO_SESSIONS_FOUND],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }

    platform::sleep(1000);
    if (JoinSession(sessions[0], NULL) != platform::joinSucceeded) {
        NormalDialog((*GameText)[GENERAL_TEXT_SESSION_CONNECTION_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }
    return true;
}

bool TMultiPlayerWindow::OnDirectJoin()
{
    if (!InitRemote(MP_SERIAL, NULL)) {
        NormalDialog((*GameText)[GENERAL_TEXT_SERIAL_CONNECTION_INITIALIZATION_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }

    platform::showSystemPointer(true);
    sessions = platform::findSessions(g_sessionRefreshTime);
    gpWindowManager->UpdateScreen();
    if (sessions.empty()) {
        platform::sleep(500);
        sessions = platform::findSessions(g_sessionRefreshTime);
    }
    platform::showSystemPointer(false);

    if (sessions.empty()) {
        NormalDialog((*GameText)[GENERAL_TEXT_NETWORK_GAME_NOT_FOUND],
                     NORMAL_DIALOG_DEFAULT);
        RemoteCleanup();
        iMPNetProtocol = MP_SERIAL;
        return false;
    }

    if (JoinSession(sessions[0], NULL) != platform::joinSucceeded) {
        NormalDialog((*GameText)[GENERAL_TEXT_SESSION_CONNECTION_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }
    return true;
}

bool TMultiPlayerWindow::OnJoin()
{
    if (iMPNetProtocol == MP_MODEM)
        return OnModemJoin();
    if (iMPNetProtocol == MP_SERIAL)
        return OnDirectJoin();

    gpWindowManager->dialogReturn = DIALOG_RETURN_OK;
    iMPExtendedType = MP_EXTENDED_JOIN;
    iMPBaseType = MP_BASE_NETWORK;
    gbWaitForRemoteReceive = 1;
    strcpy(gConfig.cNetName, playerName->GetText());

    if (currentGame >= sessions.size())
        return false;
    // The list can change while the player types the password.
    const platform::NetworkSession session = sessions[currentGame];

    const char* password = NULL;
    CMPInputDlg dlg(20, 20);
    if (session.hasPassword) {
        char sessName[256];
        char userName[256];
        GetSessionNames(session, sessName, userName);
        dlg.header1->SetText(gMPHelp[6].Rollover);
        dlg.header2->SetText((*GameText)[GENERAL_TEXT_PASSWORD]);
        dlg.field1->enable(false);
        dlg.field1->SetText(sessName);
        dlg.DrawWindow(true);
        dlg.SetFocus(dlg.field2->id);
        dlg.field1->set_help_text(gMPHelp[6].Rollover, NULL, false);
        dlg.field2->set_help_text(gMPHelp[5].Rollover, NULL, false);
        dlg.DoModal(false);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
            return false;
        password = dlg.field2->GetText();
    }

    switch (JoinSession(session, password)) {
    case platform::joinSucceeded:
        return true;
    case platform::joinWrongPassword:
        NormalDialog((*GameText)[GENERAL_TEXT_INVALID_PASSWORD], NORMAL_DIALOG_DEFAULT);
        break;
    case platform::joinFailed:
        NormalDialog((*GameText)[GENERAL_TEXT_SESSION_CONNECTION_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        break;
    }
    return false;
}

bool TMultiPlayerWindow::OnTCP()
{
    char sIPAddress[80];

    if (!InitRemote(MP_TCP, NULL)) {
        NormalDialog((*GameText)[GENERAL_TEXT_TCP_IP_CONNECTION_INITIALIZATION_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }

    host->show();
    join->show();
    search->show();
    search->enable(true);
    join->enable(false);

    // Retail bug: Back hides this widget. Returning to TCP finds the
    // hidden widget and skips both displaying and refreshing the address.
    if (platform::ownAddress(sIPAddress, sizeof(sIPAddress))) {
        if (!GetWidget(IP_ADDRESS)) {
            textWidget* ipWidget = new textWidget(
                0, 16, width, 50, NULL, "bigfont.fnt", font::PRIMARY,
                IP_ADDRESS, font::CENTER_JUSTIFIED);
            char sOut[256];
            Widgets.push_back(ipWidget);
            AddWidget(ipWidget, APPEND_PRIORITY);
            sprintf(sOut, (*GameText)[GENERAL_TEXT_IP_ADDRESS_FORMAT], sIPAddress);
            ipWidget->SetText(sOut);
        }
    }

    RefreshSessions();
    return true;
}

bool TMultiPlayerWindow::OnIPX()
{
    if (!InitRemote(MP_IPX, NULL)) {
        NormalDialog((*GameText)[GENERAL_TEXT_IPX_CONNECTION_INITIALIZATION_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }

    host->show();
    join->show();
    join->enable(false);
    RefreshSessions();
    return true;
}

// Search connects to a specific TCP address and waits up to five seconds
// for sessions. A failed search or join resets the connection for browsing.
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
    if (!InitRemote(MP_TCP, searchDlg.field1->GetText())) {
        NormalDialog((*GameText)[GENERAL_TEXT_TCP_IP_CONNECTION_INITIALIZATION_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        return false;
    }

    CHourGlass hourGlass(true);
    sessions = platform::findSessions(5000);

    if (sessions.empty()) {
        NormalDialog((*GameText)[GENERAL_TEXT_IP_ADDRESS_WAS_NOT_FOUND],
                     NORMAL_DIALOG_DEFAULT);
        RemoteCleanup();
        InitRemote(MP_TCP, NULL);
        return false;
    }

    // Retail bug: Search prompts for a password, then tries the first
    // session without it.
    const platform::JoinResult result = JoinSession(sessions[0], NULL);
    if (result != platform::joinSucceeded) {
        NormalDialog((*GameText)[GENERAL_TEXT_SESSION_CONNECTION_ERROR],
                     NORMAL_DIALOG_DEFAULT);
        if (result == platform::joinWrongPassword)
            NormalDialog((*GameText)[GENERAL_TEXT_INVALID_PASSWORD], NORMAL_DIALOG_DEFAULT);
        RemoteCleanup();
        InitRemote(MP_TCP, NULL);
        return false;
    }
    return true;
}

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
bool TMultiPlayerWindow::OnModem()
{
    iMPNetProtocol = MP_MODEM;
    hostJoinScreen = true;
    splash->show();
    host->show();
    join->show();
    join->enable(true);
    Update();
    return true;
}

bool TMultiPlayerWindow::OnDirect()
{
    iMPNetProtocol = MP_SERIAL;
    hostJoinScreen = true;
    splash->show();
    host->show();
    join->show();
    join->enable(true);
    Update();
    return true;
}
