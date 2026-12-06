#include "prefs.h"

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
#include "multiplayerwindow_globals.h"
#include "netgame.h"
#include "netplayer.h"
#include "remote.h"
#include "resourcemanager.h"
#include "slider.h"
#include "soundmgr.h"
#include "text.h"
#include "terrain.h"
#include "textresource.h"
#include "winfile.h"
#include "winmgr.h"

static TMultiPlayerWindow* g_multiPlayerWindow;

// The hot-seat manager is this object's. remote.cpp and the rest reach it
// through remote.h.
CHotSeatMan* pHotSeatMan = NULL;

bool InitRemote(eNetGameType netGameType, const char* sUserName);
bool InitConnection(char* address, _DPCOMPORTADDRESS* comportInfo);

void AddHelp(THelpText* pHelpText, const char* rollover, const char* RightClick)
{
    pHelpText->Rollover = rollover;
    pHelpText->RightClick = RightClick ? RightClick : rollover;
}

// CMultiPlayerWindowEdit - the text-entry widget the session-host name field
// uses. Derives textEntryWidget, forwarding all sixteen constructor arguments.
class CMultiPlayerWindowEdit : public textEntryWidget {
public:

    CMultiPlayerWindowEdit(int textWidgetX, int textWidgetY, int w, int h, int textSize,
                           char* text, char* fontName,
                           font::TColor color, unsigned justification,
                           char* backgroundIcon, int backgroundFrame,
                           int textWidgetId, int textWidgetStyle, int readType, int insetX,
                           int insetY)
        : textEntryWidget(textWidgetX, textWidgetY, w, h, textSize, text, fontName, color,
                          justification, backgroundIcon, backgroundFrame, textWidgetId,
                          textWidgetStyle, readType, insetX, insetY)
    {
    }
    virtual int OnKeyPress(message* msg);
};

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

// The constructor uses gMultiSelectionHelp from row one, and rows 22/24 for
// the slider and cancel button. InitializeHelpText fills the 25-row table.

bool gbKeepAlive = true;

// Dialog help comes from gMPHelp, populated by InitializeHelpText: row
// 1 edit, 2 OK, 3 Back, 4 name, 5 password, 6 label, and 7 search
// address. These are table entries, not separate globals.

// CMPEdit owns the focus-ring links and navigation slots shared by the
// multiplayer and hot-seat edits. Different constructor expansion in
// CMPInputDlg and CHotSeatDlg does not establish different base classes.
class CMPEdit : public textEntryWidget {
private:
    CMPEdit* m_nextEdit;
    CMPEdit* m_prevEdit;

public:
    CMPEdit(int textWidgetX, int textWidgetY, int w, int h, int textSize, char* text,
            char* fontName, font::TColor color, unsigned justification,
            char* backgroundIcon, int backgroundFrame, int textWidgetId,
            int textWidgetStyle, int readType, int insetX, int insetY);

    void SetNextEdit(CMPEdit* pNextEdit) { m_nextEdit = pNextEdit; }

    void SetPrevEdit(CMPEdit* pPrevEdit) { m_prevEdit = pPrevEdit; }
    virtual void SetFocus(bool state);
    virtual int OnKeyPress(message* msg);
    virtual void OnNextEdit();
    virtual void OnPrevEdit();
};

class CMPInputEdit : public CMPEdit {
public:

    CMPInputEdit(int textWidgetX, int textWidgetY, int w, int h, int textSize, char* text,
                 char* fontName, font::TColor color,
                 unsigned justification, char* backgroundIcon,
                 int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType,
                 int insetX, int insetY)
        : CMPEdit(textWidgetX, textWidgetY, w, h, textSize, text, fontName, color, justification,
                  backgroundIcon, backgroundFrame, textWidgetId, textWidgetStyle, iReadType, insetX,
                  insetY)
    {
    }
    virtual int OnKeyPress(message* msg);
};

// This dialog-specific edit stays with the private CMPEdit hierarchy.
class CHotSeatEdit : public CMPEdit {
public:
    CHotSeatEdit(int textWidgetX, int textWidgetY, int w, int h, int textSize, char* text,
                 char* fontName, font::TColor color,
                 unsigned justification, char* backgroundIcon,
                 int backgroundFrame, int textWidgetId, int textWidgetStyle, int readType,
                 int insetX, int insetY)
        : CMPEdit(textWidgetX, textWidgetY, w, h, textSize, text, fontName, color,
                  justification, backgroundIcon, backgroundFrame, textWidgetId,
                  textWidgetStyle, readType, insetX, insetY)
    {
    }
    virtual void OnKillFocus();
    virtual int OnKeyPress(message* msg);
};

// CMPInputDlg - a CHeroWindowEx text-entry dialog (host name / password).
class CMPInputDlg : public CHeroWindowEx {
public:
    enum {
        BACKGROUND_ID = 500,
        FIELD1_ID = 501,
        FIELD2_ID = 502,
        HEADER1_ID = 503,
        HEADER2_ID = 504,
        OKAY_ID = 505,
        BACK_ID = 506,
        ROLLOVER_ID = 507
    };

    CMPInputEdit* field1;
    CMPInputEdit* field2;
    textWidget* header1;
    textWidget* header2;
    textWidget* rollover;

    inline CMPInputDlg(int maxChars1, int maxChars2);
    virtual ~CMPInputDlg();
    virtual int OnWidgetDeselect(int id, bool& bExitFlag);
    virtual textWidget* GetRolloverWidget();
    bool OnOK();
    virtual void UpdateOK();
    inline void DisableOK();
};

inline CMPInputDlg::CMPInputDlg(int maxChars1, int maxChars2)
    : CHeroWindowEx(284, 194, 232, 212,
                    SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(6);
    Widgets.push_back(new bitmapBorder(0, 0, width, height, BACKGROUND_ID,
                                       "MuDialog.pcx", 0x800));

    field1 = new CMPInputEdit(17, 66, 198, 23, maxChars1, "", "smalfont.fnt",
                              font::WHITE, 0, NULL, 0, FIELD1_ID, 0x100, 0, 7, 5);
    field2 = new CMPInputEdit(17, 115, 198, 23, maxChars2, "", "smalfont.fnt",
                              font::WHITE, 0, NULL, 0, FIELD2_ID, 0x100, 0, 7, 5);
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
                                 false, 28, 2));
    Widgets.push_back(new button(142, 143, 64, 32, BACK_ID, "mubcanc.def", 0, 1,
                                 false, 1, 2));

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

inline bool CMPInputDlg::OnOK()
{
    if (field1->status & widget::WIDGET_ACTIVE) {
        if (!strlen(field1->GetText()))
            return false;
    }
    return true;
}

inline void CMPInputDlg::DisableOK()
{
    GetWidget(OKAY_ID)->enable(false);
}

void CHotSeatDlg::OnKillFocus(int id)
{
    UpdateOK();
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

int CHotSeatDlg::GetPlayerCount()
{
    int players = 0;
    for (int i = 0; i < kNumPlayers; ++i) {
        if (strlen(edit[i]->GetText()))
            ++players;
    }
    return players;
}

void CHotSeatDlg::UpdateOK()
{
    GetWidget(OKAY_ID)->enable(GetPlayerCount() > 1);
}

void DeleteTempSaveGame(const char* filename)
{
    char cBuf[450];
    if (!strnicmp(filename, "RMT", 3)) {
        sprintf(cBuf, "%s%s", ".\\DATA\\", filename);
        DeleteFileA(cBuf);
    }
}

// Construction initializes its CAutoArray base; there are no additional
// members.
CHeroSessions::CHeroSessions()
{
}

static void SliderGames(int state, heroWindow* parent_window);

// The same focus/navigation/base-key helper as CHotSeatEdit, before
// updating the dialog.
int CMPInputEdit::OnKeyPress(message* msg)
{
    int handled = CMPEdit::OnKeyPress(msg);

    static_cast<CMPInputDlg*>(parentWindow)->UpdateOK();
    return handled;
}

void CHotSeatEdit::OnKillFocus()
{
    textEntryWidget::OnKillFocus();
    static_cast<CHotSeatDlg*>(parentWindow)->OnKillFocus(id);
}

// CHotSeatEdit and CMPInputEdit share CMPEdit's ring layout and inherited navigation slots.
int CHotSeatEdit::OnKeyPress(message* msg)
{
    int handled = CMPEdit::OnKeyPress(msg);

    static_cast<CHotSeatDlg*>(parentWindow)->UpdateOK();
    static_cast<CHotSeatDlg*>(parentWindow)->DrawWindow(
        true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    return handled;
}

// Complete registers the player edit before the two headers.
TMultiPlayerWindow::TMultiPlayerWindow()
    : CHeroWindowEx(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    x = 173;
    y = 55;
    width = 454;
    height = 490;
    type = DROP_SHADOW;
    g_multiPlayerWindow = this;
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
    cancel = new button(373, 424, 64, 48, BACK_ID, "muBcanc.def", 0, 1, false, 1, 2);

    sessNameHeader = new textWidget(216 - x, 146 - y, 127, 18,
                                    GameText->GetText(GENERAL_TEXT_SESSION_NAME), "smalfont.fnt",
                                    font::PRIMARY, SESS_NAME_HEADER_ID,
                                    font::CENTER_JUSTIFIED, 0, 8);
    userNameHeader = new textWidget(346 - x, 146 - y, 127, 18,
                                    GameText->GetText(GENERAL_TEXT_USER_NAME), "smalfont.fnt",
                                    font::PRIMARY, USER_NAME_HEADER_ID,
                                    font::CENTER_JUSTIFIED, 0, 8);
    playerName = new CMultiPlayerWindowEdit(19, 436, 334, 18, 21,
                                            gConfig.cNetName, "smalfont.fnt",
                                            font::WHITE, 0, NULL, 0, PLAYER_NAME_ID, 0x100, 0,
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

int CMultiPlayerWindowEdit::OnKeyPress(message* msg)
{
    if (GetCharPressed(msg) == KEYCODE_ENTER)
        return 0;

    int result = textEntryWidget::OnKeyPress(msg);
    if (!result)
        return 0;
    g_multiPlayerWindow->Update();
    return result;
}

// The slider's callback. Both builds use the global window, store its
// index, redraw, then call update; the parent is unused.
static void SliderGames(int state, heroWindow* parent_window)
{
    g_multiPlayerWindow->currentIndex = state;
    g_multiPlayerWindow->DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    g_multiPlayerWindow->Update();
}

TMultiPlayerWindow::~TMultiPlayerWindow()
{
    g_multiPlayerWindow = NULL;
    GameState->dispose();
    delete_widgets();
    pSessions->Destroy();
    delete pSessions;
}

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

void TMultiPlayerWindow::Update()
{
    char userBuf[256];
    char nameBuf[256];
    char countBuf[100];

    int gx = x;
    int gy = y;
    int numPlayers;
    CHeroSessions::eSessionStatus status;
    unsigned long count = pSessions->GetCount();
    int shown = 0;
    bool haveName = false;

    const char* pn = playerName->GetText();
    bool anySelected = false;
    if (pn && strlen(pn))
        haveName = true;

    if (!showSplash) {
        if (count > 0) {
            DrawWindow(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            if (count >= 12)
                count = 12;
            for (int row = 0; row < count; ++row) {
                if (!pSessions->GetSessionInfo(
                        row + currentIndex, nameBuf, userBuf, numPlayers,
                        status))
                    return;

                int isSelected = currentGame == row + currentIndex;
                if (status != CHeroSessions::closed) {
                    if (isSelected)
                        anySelected = true;
                    shown++;
                }

                int rowY = gy + 0x70 + row * 0x19;
                GameState->Draw(0, status, 0, 0,
                                g_multiPlayerWindow->GameState->GetWidth(),
                                g_multiPlayerWindow->GameState->GetHeight(),
                                gpWindowManager->screenBitmap, gx + 0x12,
                                rowY, false, true);
                int fontColor = isSelected ? font::WHITE_HIGHLIGHT
                                           : font::PRIMARY;
                smallFont->DrawBoundedString(
                    nameBuf, gpWindowManager->screenBitmap, gx + 0x2b, rowY,
                    0x80, 0x16, font::TColor(fontColor),
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                smallFont->DrawBoundedString(
                    userBuf, gpWindowManager->screenBitmap, gx + 0xad, rowY,
                    0x80, 0x16, font::TColor(fontColor),
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                sprintf(countBuf, "%d", numPlayers);
                smallFont->DrawBoundedString(
                    countBuf, gpWindowManager->screenBitmap, gx + 0x130,
                    rowY, 0x1e, 0x16, font::TColor(fontColor),
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
            }

            if (shown > 0 && haveName && anySelected)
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

// The second timer read follows the complete refresh operation.
void TMultiPlayerWindow::CheckSessions()
{
    if (sessTimer
        && GameTime::ElapsedSince(sessTimer) > sessionRefreshTimeout) {
        RefreshSessions();
        sessTimer = GameTime::Get();
    }
}

bool TMultiPlayerWindow::OnModemHost()
{
    if (!InitRemote(iMPNetProtocol, NULL, NULL)) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_MODEM_CONNECTION_INITIALIZATION_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    iMPExtendedType = 1;
    iMPBaseType = 1;
    ShowCursor(1);
    if (!HostSession(GameText->GetText(GENERAL_TEXT_MODEM_SESSION), NULL)) {
        ShowCursor(0);
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        RemoteCleanup();
        return false;
    }
    ShowCursor(0);
    return true;
}

inline bool TMultiPlayerWindow::OnIPX()
{
    iMPNetProtocol = MP_IPX;
    if (::InitRemote(MP_IPX, playerName->GetText()) &&
        InitConnection(NULL, NULL)) {
        DPCAPS caps;
        pDPlay->GetCaps(&caps, true);
        sessionRefreshTimeout = caps.dwTimeout + 100;
        if (iMPNetProtocol == MP_TCP)
            sessionRefreshTimeout = 1000;

        if (host)
            host->show();
        join->show();
        join->enable(false);
        RefreshSessions();
        return true;
    }

    NormalDialog(
        GameText->GetText(GENERAL_TEXT_IPX_CONNECTION_INITIALIZATION_ERROR),
        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    return false;
}

inline bool TMultiPlayerWindow::OnModem()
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

int TMultiPlayerWindow::OnWidgetDeselect(int id, bool& bExitFlag)
{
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
    case GAMENAME_12_ID: {
        int game = currentIndex + id - GAMENAME_1_ID;
        if (game < pSessions->GetCount()) {
            currentGame = game;
            Update();
        }
        break;
    }

    case SLIDER_ID:
    case ROLLOVER_ID:
        break;
    }

    return 1;
}

int TMultiPlayerWindow::WindowHandler(message& msg)
{
    PollSound();
    CheckSessions();

    return CHeroWindowEx::WindowHandler(msg);
}

bool TMultiPlayerWindow::JoinSession(CDPlaySession* pSession, const char* password)
{
    if (!pDPlay->JoinSession(&pSession->guidInstance,
                             const_cast<char*>(password)))
        return false;

    int version = g_installedGameContext;
    gsThisNetPlayerInfo.dpid = pDPlay->CreatePlayer(
        gConfig.cNetName, &version, sizeof(version), NULL);
    strcpy(gsThisNetPlayerInfo.sName, gConfig.cNetName);
    gsThisNetPlayerInfo.m_version = version;

    if (pDPlay->GetLastError())
        return false;

    sessTimer = 0;
    return true;
}

bool TMultiPlayerWindow::HostSession(const char* sessName, const char* password)
{
    char sFullName[256];
    sprintf(sFullName,
            "%s%c%s",
            sessName, 0xfa, gConfig.cNetName);

    unsigned long flags = DPSESSION_MIGRATEHOST;
    if (gbKeepAlive)
        flags |= DPSESSION_KEEPALIVE;
    if (iMPNetProtocol != MP_TCP)
        flags |= DPSESSION_DIRECTPLAYPROTOCOL;

    if (!pDPlay->HostSession(sFullName, flags, 8,
                             const_cast<char*>(password)))
        return false;

    int version = g_installedGameContext;
    gsThisNetPlayerInfo.dpid = pDPlay->CreatePlayer(
        gConfig.cNetName, &version, sizeof(version), NULL);
    if (!gsThisNetPlayerInfo.dpid)
        return false;

    strcpy(gsThisNetPlayerInfo.sName, gConfig.cNetName);
    gsThisNetPlayerInfo.m_version = version;

    if (iMPNetProtocol == MP_TCP)
        pDPlay->GetIPAddress(gsThisNetPlayerInfo.dpid, localIPAddress);

    return true;
}

bool TMultiPlayerWindow::InitRemote(eNetGameType netGameType, const char* sExtra, _DPCOMPORTADDRESS* comportInfo)
{
    DPCAPS dpCaps;

    iMPNetProtocol = netGameType;
    if (!::InitRemote(netGameType, playerName->GetText()))
        return false;
    if (!InitConnection(const_cast<char*>(sExtra), comportInfo))
        return false;

    pDPlay->GetCaps(&dpCaps, true);
    sessionRefreshTimeout = dpCaps.dwTimeout + 100;
    if (iMPNetProtocol == MP_TCP)
        sessionRefreshTimeout = 1000;
    return true;
}

inline bool TMultiPlayerWindow::OnDirect()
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

bool TMultiPlayerWindow::OnDirectHost()
{
    if (!InitRemote(MP_SERIAL, NULL, NULL)) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_SERIAL_CONNECTION_INITIALIZATION_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    iMPExtendedType = 1;
    iMPBaseType = 1;
    ShowCursor(1);

    if (!HostSession(GameText->GetText(GENERAL_TEXT_SERIAL_SESSION), NULL)) {
        ShowCursor(0);
        if (pDPlay->GetLastError() != DPERR_USERCANCEL)
            NormalDialog(
                GameText->GetText(GENERAL_TEXT_SERIAL_CONNECTION_HOST_ERROR),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        gpWindowManager->dialogReturn = DIALOG_RETURN_CANCEL;
        RemoteCleanup();
        return false;
    }

    ShowCursor(0);
    return true;
}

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
    sessDlg.field1->SetText(GameText->GetText(GENERAL_TEXT_MY_GAME));
    sessDlg.header1->SetText(gMPHelp[6].Rollover);
    sessDlg.header2->SetText(GameText->GetText(GENERAL_TEXT_PASSWORD));
    sessDlg.field1->set_help_text(gMPHelp[4].Rollover, NULL, false);
    sessDlg.field2->set_help_text(gMPHelp[5].Rollover, NULL, false);
    sessDlg.DoModal(false);

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
        return false;

    const char* password = sessDlg.field2->GetText();
    if (!strlen(password))
        password = NULL;
    if (!HostSession(sessDlg.field1->GetText(), password))
        return false;
    return true;
}

CMPEdit::CMPEdit(int textWidgetX, int textWidgetY, int w, int h, int textSize, char* text,
                 char* fontName, font::TColor color,
                 unsigned justification, char* backgroundIcon,
                 int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType,
                 int insetX, int insetY)
    : textEntryWidget(textWidgetX, textWidgetY, w, h, textSize, text, fontName, color, justification,
                      backgroundIcon, backgroundFrame, textWidgetId, textWidgetStyle, iReadType,
                      insetX, insetY)
{
    m_nextEdit = NULL;
    m_prevEdit = NULL;
}

int CMPEdit::OnKeyPress(message* msg)
{
    if (!focus)
        return 0;

    if ((HIWORD(GetKeyState(VK_SHIFT)) && msg->codeX == KEYCODE_TAB)
        || msg->codeX == KEYCODE_KP_8) {
        OnPrevEdit();
        return 1;
    }

    if (msg->codeX == KEYCODE_TAB || msg->codeX == KEYCODE_ENTER
        || msg->codeX == KEYCODE_KP_2) {
        OnNextEdit();
        return 1;
    }

    return textEntryWidget::OnKeyPress(msg);
}

void CMPEdit::OnNextEdit()
{
    if (m_nextEdit && (m_nextEdit->status & widget::WIDGET_ACTIVE))
        parentWindow->SetFocus(m_nextEdit->id);
}

void CMPEdit::OnPrevEdit()
{
    if (m_prevEdit && (m_prevEdit->status & widget::WIDGET_ACTIVE))
        parentWindow->SetFocus(m_prevEdit->id);
}

void CMPEdit::SetFocus(bool state)
{
    textEntryWidget::SetFocus(state);
}

CMPInputDlg::~CMPInputDlg()
{
    delete_widgets();
}

int CMPInputDlg::OnWidgetDeselect(int id, bool& bExitFlag)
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

textWidget* CMPInputDlg::GetRolloverWidget()
{
    return rollover;
}

void CMPInputDlg::UpdateOK()
{
    if (field1->status & widget::WIDGET_ACTIVE) {
        if (!strlen(field1->GetText()))
            GetWidget(OKAY_ID)->enable(false);
        else
            GetWidget(OKAY_ID)->enable(true);
        DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    }
}

bool TMultiPlayerWindow::OnModemJoin()
{
    if (!InitRemote(MP_MODEM, NULL, NULL)) {
        if (pDPlay->GetLastError() != DPERR_USERCANCEL)
            NormalDialog(
                GameText->GetText(GENERAL_TEXT_MODEM_CONNECTION_INITIALIZATION_ERROR),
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
                GameText->GetText(GENERAL_TEXT_NETWORK_NO_SESSIONS_FOUND),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    ShowCursor(0);
    CDPlaySession* session = pSessions->Get(0);
    Sleep(1000);
    if (!JoinSession(session, NULL)) {
        if (pDPlay->GetLastError() != DPERR_USERCANCEL)
            NormalDialog(
                GameText->GetText(GENERAL_TEXT_SESSION_CONNECTION_ERROR),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }
    return true;
}

bool TMultiPlayerWindow::OnDirectJoin()
{
    if (!InitRemote(MP_SERIAL, NULL, NULL)) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_SERIAL_CONNECTION_INITIALIZATION_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    pSessions->Destroy();
    ShowCursor(1);
    for (int retry = 0; retry < 2; ++retry) {
        bool enumFailed = !pDPlay->EnumSessions(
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
            Sleep(500);
    }

    if (!pSessions->GetCount()) {
        ShowCursor(0);
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_NETWORK_GAME_NOT_FOUND),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        RemoteCleanup();
        iMPNetProtocol = MP_SERIAL;
        return false;
    }

    ShowCursor(0);
    CDPlaySession* session = pSessions->Get(0);
    if (!JoinSession(session, NULL)) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_SESSION_CONNECTION_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
    iMPExtendedType = 2;
    iMPBaseType = 1;
    gbWaitForRemoteReceive = 1;
    strcpy(gConfig.cNetName, playerName->GetText());

    char userName[256];
    char sessName[256];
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
        dlg.header2->SetText(GameText->GetText(GENERAL_TEXT_PASSWORD));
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

    const char* errorText = GameText->GetText(GENERAL_TEXT_SESSION_CONNECTION_ERROR);
    if (pDPlay->GetLastError() == DPERR_INVALIDPASSWORD)
        errorText = GameText->GetText(GENERAL_TEXT_INVALID_PASSWORD);
    NormalDialog(errorText, NORMAL_DIALOG_DEFAULT, -1, -1,
                 -1, 0, -1, 0, -1, 0, -1, 0);
    return false;
}

bool GetIPAddress(char* sIPAddress)
{
    WSADATA wsaData;
    char hostName[256];
    sockaddr_in address;

    if (WSAStartup(MAKEWORD(1, 1), &wsaData))
        return false;

    SOCKET socketHandle = socket(AF_INET, SOCK_DGRAM, 0);
    if (socketHandle == INVALID_SOCKET)
        return false;

    address.sin_family = AF_INET;
    address.sin_port = htons(2000);
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(socketHandle, reinterpret_cast<const sockaddr*>(&address), sizeof(address))
        == SOCKET_ERROR)
        return false;
    u_long nonBlocking = 1;
    if (ioctlsocket(socketHandle, FIONBIO, &nonBlocking) == SOCKET_ERROR)
        return false;
    if (gethostname(hostName, 255) == SOCKET_ERROR)
        return false;

    // Retail bug: the failure returns above leave the socket open and
    // WinSock started, and gethostbyname's result is used unchecked.
    hostent* host = gethostbyname(hostName);
    in_addr internetAddress;
    memcpy(&internetAddress, host->h_addr_list[0], sizeof(internetAddress));
    strcpy(sIPAddress, inet_ntoa(internetAddress));
    closesocket(socketHandle);
    return true;
}

bool TMultiPlayerWindow::OnTCP()
{
    char sIPAddress[80];

    if (!InitRemote(MP_TCP, NULL, NULL)) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_TCP_IP_CONNECTION_INITIALIZATION_ERROR),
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
            char addressText[256];
            textWidget* ipWidget = new textWidget(
                0, 16, width, 50, NULL, "bigfont.fnt", font::PRIMARY,
                IP_ADDRESS, font::CENTER_JUSTIFIED, 0, 8);
            Widgets.push_back(ipWidget);
            AddWidget(ipWidget, -1);
            sprintf(addressText, GameText->GetText(GENERAL_TEXT_IP_ADDRESS_FORMAT), sIPAddress);
            ipWidget->SetText(addressText);
        }
    }

    RefreshSessions();
    return true;
}

bool TMultiPlayerWindow::OnSearch()
{
    CMPInputDlg searchDlg(20, 20);
    searchDlg.header1->SetText(GameText->GetText(GENERAL_TEXT_NETWORK_HOST_ADDRESS_PROMPT));
    searchDlg.header2->SetText(GameText->GetText(GENERAL_TEXT_PASSWORD_OPTIONAL));
    searchDlg.field1->set_help_text(gMPHelp[7].Rollover, NULL, false);
    searchDlg.field2->set_help_text(gMPHelp[5].Rollover, NULL, false);
    searchDlg.DisableOK();
    searchDlg.DoModal(false);

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
        return false;

    RemoteCleanup();
    if (!InitRemote(MP_TCP, searchDlg.field1->GetText(), NULL)) {
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_TCP_IP_CONNECTION_INITIALIZATION_ERROR),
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
            GameText->GetText(GENERAL_TEXT_IP_ADDRESS_WAS_NOT_FOUND),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        RemoteCleanup();
        InitRemote(MP_TCP, NULL, NULL);
        return false;
    }

    CDPlaySession* session = pSessions->Get(0);
    if (!JoinSession(session, NULL)) {
        long lastError = pDPlay->GetLastError();
        NormalDialog(
            GameText->GetText(GENERAL_TEXT_SESSION_CONNECTION_ERROR),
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

bool TMultiPlayerWindow::OnHotSeat()
{
    CHotSeatDlg dlg;
    dlg.DoModal(false);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
        return false;
    iMPNetProtocol = MP_HOTSEAT;
    return true;
}

// The ordinary platform query uses the PC ANSI OSVERSIONINFO representation.
bool TMultiPlayerWindow::IsNT()
{
    OSVERSIONINFOA versionInfo;
    versionInfo.dwOSVersionInfoSize = sizeof(versionInfo);
    if (GetVersionExA(&versionInfo)) {
        if (versionInfo.dwPlatformId == VER_PLATFORM_WIN32_NT)
            return true;
    }
    return false;
}

CHotSeatDlg::CHotSeatDlg()
    : CHeroWindowEx(218, 96, 363, 407,
                    SAVEBACK | DROP_SHADOW)
{
    Widgets.reserve(19);
    Widgets.push_back(new bitmapBorder(0, 0, width, height, BACKGROUND_ID,
                                       "muhotsea.pcx", 0x800));
    Widgets.push_back(new textWidget(0, 30, width, 150,
                                     GameText->GetText(GENERAL_TEXT_HOTSEAT_NAME_PROMPT), "bigfont.fnt",
                                     font::WHITE, HEADER_ID,
                                     font::CENTER_JUSTIFIED, 0, 8));

    int sy = 178;
    for (int i = 0; i < kNumPlayers; i++) {
        edit[i] = new CHotSeatEdit(277 - x, sy - y, 281, 18, 21, "",
                                   "smalfont.fnt", font::WHITE, 0, NULL, 0,
                                   FIRST_EDIT_ID + i, 0x100, 0, 7, 5);
        edit[i]->set_help_text(gMPHelp[1].Rollover, gMPHelp[1].RightClick, false);
        Widgets.push_back(edit[i]);
        sy += 30;
    }

    int j;
    for (j = 0; j < kNumPlayers - 1; j++)
        edit[j]->SetNextEdit(edit[j + 1]);
    for (j = 1; j < kNumPlayers; j++)
        edit[j]->SetPrevEdit(edit[j - 1]);
    edit[0]->SetPrevEdit(edit[7]);
    edit[7]->SetNextEdit(edit[0]);

    Widgets.push_back(new button(95, 338, 64, 32, OKAY_ID, "mubchck.def", 0, 1,
                                 false, 28, 2));
    Widgets.push_back(new button(205, 338, 64, 32, BACK_ID, "mubcanc.def", 0, 1,
                                 false, 1, 2));

    m_rollover = new textWidget(10, 382, width - 20, 18, NULL, "smalfont.fnt",
                                font::PRIMARY, ROLLOVER_ID,
                                font::CENTER_JUSTIFIED, 32, 8);
    Widgets.push_back(m_rollover);

    AddWidgetsToMessageStream();
    edit[0]->SetText(g_multiPlayerWindow->playerName->GetText());
    SetFocus(edit[0]->id);
    for (j = 0; j < kNumPlayers; j++)
        edit[j]->SetAutoDraw(true);
    widget* w = GetWidget(OKAY_ID);
    w->set_help_text(gMPHelp[2].Rollover, NULL, false);
    w->enable(false);
    w = GetWidget(BACK_ID);
    w->set_help_text(gMPHelp[3].Rollover, NULL, false);
}

CHotSeatDlg::~CHotSeatDlg()
{
    delete_widgets();
}

int CHotSeatDlg::OnWidgetDeselect(int id, bool& bExitFlag)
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

bool CHotSeatDlg::OnOK()
{
    pHotSeatMan = new CHotSeatMan;

    for (int i = 0; i < kNumPlayers; ++i) {
        if (strlen(edit[i]->GetText()))
            pHotSeatMan->AddPlayer(edit[i]->GetText());
    }

    return true;
}

textWidget* CHotSeatDlg::GetRolloverWidget()
{
    return m_rollover;
}

template
void CAutoArray<CDPlaySession>::Destroy(unsigned char deleteData);

template
bool CAutoArray<CDPlaySession>::Delete(unsigned long elementNbr);

template
bool CAutoArray<CDPlaySession>::Insert(
    unsigned long nextElementNbr, CDPlaySession* element);
