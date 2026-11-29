#include "prefs.h"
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

// Retail scalar state; startup initial values come from the pinned image.
DATA(0x0069ca28) TMultiPlayerWindow* g_multiPlayerWindow;

unsigned char initRemote(eNetGameType netGameType, const char* userName);
unsigned char initConnection(char* address, _DPCOMPORTADDRESS* comportInfo);

// Original: AddHelp; multiplayerwindow.cpp:94
DC_ADDRESS(0x0ffaac, 0x12)
void addHelp(THelpText* helpText, const char* rollover, const char* rightClick)
{
    helpText->m_text = rollover;
    helpText->m_rclick = rightClick ? rightClick : rollover;
}

// CMultiPlayerWindowEdit - the text-entry widget the session-host name field
// uses. Derives textEntryWidget, forwarding all sixteen constructor arguments;
// its only addition is the slot-15 key-handler override that gives it a
// distinct vtable (retail 0x640054, stored by the TMultiPlayerWindow
// constructor).
class CMultiPlayerWindowEdit : public textEntryWidget {
public:

    // E:\gamedcs\multiplayerwindow.cpp:141
    DC_ADDRESS(0x101e00, 0x98)
    CMultiPlayerWindowEdit(int x, int y, int w, int h, int textSize,
                           const char* text, const char* fontName,
                           font::TColor color, unsigned justification,
                           const char* backgroundIcon, int backgroundFrame,
                           int id, int style, int readType, int insetX,
                           int insetY)
        : textEntryWidget(x, y, w, h, textSize, text, fontName, color,
                          justification, backgroundIcon, backgroundFrame, id,
                          style, readType, insetX, insetY)
    {
    }
    virtual int onKeyPress(message* msg);  // slot 15, retail 0x50ed60
};

// E:\gamedcs\multiplayerwindow.cpp:174
DC_ADDRESS(0x101f34, 0xe0)
inline bool CHeroSessions::getSessionInfo(unsigned long index, char* sessName,
                                          char* userName, int& numPlayers,
                                          eSessionStatus& status)
{
    CDPlaySession* session = get(index);
    if (!session)
        return false;

    char separator[2];
    separator[0] = static_cast<char>(0xfa);
    separator[1] = 0;
    char* split = strstr(session->m_sessionName, separator);
    int nameLength = strlen(session->m_sessionName);
    if (split)
        nameLength = split - session->m_sessionName;
    strncpy(sessName, session->m_sessionName, nameLength);
    sessName[nameLength] = 0;
    if (split)
        strcpy(userName, &session->m_sessionName[nameLength + 1]);
    else
        userName[0] = 0;

    numPlayers = session->m_playerCount;
    status = open;
    if (session->IsJoinDisabled())
        status = closed;
    else if (session->IsPasswordProtected())
        status = password;
    return true;
}

// --- Retail-located TMultiPlayerWindow / CMPInputDlg / CHotSeatDlg cores ---
// Located by class vtable slots (0x6400a0 TMultiPlayerWindow, 0x6400f4
// CMPInputDlg, 0x6401d8 CHotSeatDlg) read from the retail image, plus the
// scalar-deleting-dtor->~dtor call edges. Retail lays these out in an order
// that does NOT follow the Dreamcast emission order (the reference block above
// keeps DC order), so they claim their retail RVAs in a dedicated ascending
// block. The constructor uses g_multiSelectionHelp from row one (0x6a6578),
// and rows 22/24 for the slider and cancel button. initializeHelpText
// fills the canonical 25-row table at 0x6a6570.

// Armed by all three retail host paths before they create a DirectPlay
// session. DC DoNewGame/DoLoadGame identifies iMPExtendedType.
// Original DC name: iMPExtendedType; DoNewGame / DoLoadGame.
DATA(0x0069927c) int g_mpExtendedType;

// Armed beside the two known multiplayer start flags by Complete's generic
// join path. Its only other retail writes are in the adjacent host flows.
// Original DC name: gbWaitForRemoteReceive; DoNewGame / DoLoadGame.
DATA(0x00699288) int g_waitForRemoteReceive;

const long g_dplayErrorUserCancel = DPERR_USERCANCEL;

// The sole retail read at 0x50fade promotes the DirectPlay session from the
// mandatory migrate-host flag to migrate-host|keep-alive. Dreamcast original:
// gbKeepAlive, an external bool of multiplayerwindow.obj (`?gbKeepAlive@@3_NA`).
DATA(0x00681628) unsigned char g_sessionKeepAlive = 1;

// Dialog help comes from g_mpHelp, populated by initializeHelpText at
// 0x6a7750: row 1 edit, 2 OK, 3 Back, 4 name, 5 password, 6 label,
// and 7 search address. These are table entries, not separate globals.

// CMPEdit owns the focus-ring links and navigation slots shared by the
// multiplayer and hot-seat edits. Retail tables 0x640184/0x640130/0x640210
// share SetFocus (0x510890), OnNextEdit (0x510850), and OnPrevEdit (0x510870).
// DC CHotSeatEdit::OnKeyPress calls CMPEdit::OnKeyPress directly at line 861.
// Different constructor expansion in CMPInputDlg and CHotSeatDlg does not
// establish different base classes; keep the common base and its real calls.
class CMPEdit : public textEntryWidget {
private:
    CMPEdit* m_nextEdit;   // +0x70
    CMPEdit* m_prevEdit;   // +0x74

public:
    CMPEdit(int x, int y, int w, int h, int textSize, const char* text,
            const char* fontName, font::TColor color, unsigned justification,
            const char* backgroundIcon, int backgroundFrame, int id,
            int style, int readType, int insetX, int insetY);

    // DC 0x1020b8 stores the argument at this+0x70.
    // E:\gamedcs\multiplayerwindow.cpp:269
    DC_ADDRESS(0x1020b4, 0x6)
    void setNextEdit(CMPEdit* nextEdit) { m_nextEdit = nextEdit; }

    // DC 0x1020c0 stores the argument at this+0x74.
    // E:\gamedcs\multiplayerwindow.cpp:274
    DC_ADDRESS(0x1020bc, 0x6)
    void setPrevEdit(CMPEdit* prevEdit) { m_prevEdit = prevEdit; }
    virtual void setFocus(bool state);
    virtual int onKeyPress(message* msg);
    virtual void onNextEdit();
    virtual void onPrevEdit();                   // slot 20, retail 0x510870
};

class CMPInputEdit : public CMPEdit {
public:

    // E:\gamedcs\multiplayerwindow.cpp:383
    VA(0x00511cd0, 0x62)  // exact body + selected-COMDAT ownership
    DC_ADDRESS(0x102210, 0x98)
    CMPInputEdit(int x, int y, int w, int h, int textSize, const char* text,
                 const char* fontName, font::TColor color,
                 unsigned justification, const char* backgroundIcon,
                 int backgroundFrame, int id, int style, int readType,
                 int insetX, int insetY)
        : CMPEdit(x, y, w, h, textSize, text, fontName, color, justification,
                  backgroundIcon, backgroundFrame, id, style, readType, insetX,
                  insetY)
    {
    }
    virtual int onKeyPress(message* msg);         // slot 15, retail 0x50de50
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
    CHotSeatEdit(int x, int y, int w, int h, int textSize, const char* text,
                 const char* fontName, font::TColor color,
                 unsigned justification, const char* backgroundIcon,
                 int backgroundFrame, int id, int style, int readType,
                 int insetX, int insetY)
        : CMPEdit(x, y, w, h, textSize, text, fontName, color,
                  justification, backgroundIcon, backgroundFrame, id,
                  style, readType, insetX, insetY)
    {
    }
    virtual void onKillFocus();
    virtual int onKeyPress(message* msg);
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
        BACKGROUND_ID = 500,
        FIELD1_ID = 501,
        FIELD2_ID = 502,
        HEADER1_ID = 503,
        HEADER2_ID = 504,
        OKAY_ID = 505,
        BACK_ID = 506,
        ROLLOVER_ID = 507
    };

    CMPInputEdit* m_field1;  // +0x50
    CMPInputEdit* m_field2;  // +0x54
    textWidget* m_header1;   // +0x58
    textWidget* m_header2;   // +0x5c
    textWidget* m_rollover;  // +0x60

    // DC OnHost/OnJoin retain calls to this source constructor, while
    // Complete expands it only in OnSearch. Standard inline gives VC6 those
    // three natural decisions; the prior forced-inline reconstruction required
    // artificial caller pins.
    inline CMPInputDlg(int maxChars1, int maxChars2);
    virtual ~CMPInputDlg();
    virtual int onWidgetDeselect(int id, bool& exitFlag);
    virtual textWidget* getRolloverWidget();
    unsigned char onOK();
    virtual void updateOK();  // slot 14, retail 0x510980
    inline void disableOK();
};
SIZE(CMPInputDlg, 0x64);

VA(0x00510060, 0x6F7)
DC_ADDRESS(0x1022f4, 0x424)
inline CMPInputDlg::CMPInputDlg(int maxChars1, int maxChars2)
    : CHeroWindowEx(284, 194, 232, 212,
                    WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    m_widgets.reserve(6);
    m_widgets.push_back(new bitmapBorder(0, 0, m_width, m_height, BACKGROUND_ID,
                                       "MuDialog.pcx", 0x800));

    m_field1 = new CMPInputEdit(17, 66, 198, 23, maxChars1, "", "smalfont.fnt",
                              font::WHITE, 0, NULL, 0, FIELD1_ID, 0x100, 0, 7, 5);
    m_field2 = new CMPInputEdit(17, 115, 198, 23, maxChars2, "", "smalfont.fnt",
                              font::WHITE, 0, NULL, 0, FIELD2_ID, 0x100, 0, 7, 5);
    m_field1->setNextEdit(m_field2);
    m_field2->setNextEdit(m_field1);
    m_field1->setPrevEdit(m_field2);
    m_field2->setPrevEdit(m_field1);

    m_header1 = new textWidget(17, 43, 198, 18, "", "smalfont.fnt", font::WHITE,
                             -1, font::CENTER_JUSTIFIED, 0, 8);
    m_header2 = new textWidget(17, 92, 198, 18, "", "smalfont.fnt", font::WHITE,
                             -1, font::CENTER_JUSTIFIED, 0, 8);

    m_widgets.push_back(m_field1);
    m_widgets.push_back(m_field2);
    m_widgets.push_back(m_header1);
    m_widgets.push_back(m_header2);
    m_widgets.push_back(new button(26, 143, 64, 32, OKAY_ID, "mubchck.def", 0, 1,
                                 false, 28, 2));
    m_widgets.push_back(new button(142, 143, 64, 32, BACK_ID, "mubcanc.def", 0, 1,
                                 false, 1, 2));

    m_rollover = new textWidget(8, 186, 216, 18, NULL, "smalfont.fnt", font::PRIMARY,
                              ROLLOVER_ID, font::CENTER_JUSTIFIED, 32, 8);
    m_widgets.push_back(m_rollover);

    addWidgetsToMessageStream();
    setFocus(m_field1->m_id);
    m_field1->setAutoDraw(1);
    m_field2->setAutoDraw(1);
    getWidget(OKAY_ID)->setHelpText(g_mpHelp[2].m_text, NULL, false);
    getWidget(BACK_ID)->setHelpText(g_mpHelp[3].m_text, NULL, false);
}

// DC keeps this source helper out of line and OnWidgetDeselect calls it;
// Complete inlines it (the active-field/empty-text guard).
DC_ADDRESS(0x1027b4, 0x38)
inline unsigned char CMPInputDlg::onOK()
{
    if (m_field1->m_status & widget::WIDGET_ACTIVE) {
        if (!strlen(m_field1->getText()))
            return 0;
    }
    return 1;
}

// E:\gamedcs\multiplayerwindow.cpp:521
DC_ADDRESS(0x10286c, 0x24)
inline void CMPInputDlg::disableOK()
{
    getWidget(OKAY_ID)->enable(0);
}

// The CHotSeatDlg helpers DC keeps out of line (GetPlayerCount,
// UpdateOK, OnKillFocus), inlined into CHotSeatEdit's two overrides below.
// DC proves that UpdateOK only updates widget 519; OnKillFocus performs the
// full-window redraw.
// E:\gamedcs\multiplayerwindow.cpp:729
DC_ADDRESS(0x102cc8, 0x30)
void CHotSeatDlg::onKillFocus(int id)
{
    updateOK();
    drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
}

DC_ADDRESS(0x102cf8, 0x54)
MAC_ADDRESS(0x219cb8, 0x70)
int CHotSeatDlg::getPlayerCount()
{
    int players = 0;
    for (int i = 0; i < 8; ++i) {
        if (strlen(m_edit[i]->getText()))
            ++players;
    }
    return players;
}

DC_ADDRESS(0x102d4c, 0x3c)
void CHotSeatDlg::updateOK()
{
    getWidget(OKAY_ID)->enable(getPlayerCount() > 1);
}

// Original: DeleteTempSaveGame; multiplayerwindow.cpp:872
// DC builds the same RMT path but elides deletion; Complete calls DeleteFileA.
// DC spells the comparison strnicmp, as does Windows.
DC_ADDRESS(0x0ffb40, 0x30)
MAC_ADDRESS(0x219e54, 0x94)
void deleteTempSaveGame(const char* filename)
{
    char buffer[450];
    if (!strnicmp(filename, "RMT", 3)) {
        sprintf(buffer, "%s%s", ".\\DATA\\", filename);
        DeleteFileA(buffer);
    }
}

// Original: CHeroSessions::CHeroSessions; multiplayerwindow.cpp:1000,
// Construction initializes its CAutoArray base; there are no
// additional members. Inlined at new CHeroSessions.
DC_ADDRESS(0x102fcc, 0x3c)
CHeroSessions::CHeroSessions()
{
}

static void sliderGames(int state, heroWindow* parentWindow);

// The same focus/navigation/base-key helper as CHotSeatEdit, before
// updating the dialog.
VA(0x0050de50, 0x8F)
DC_ADDRESS(0x0ffac0, 0x2c)
MAC_ADDRESS(0x219a1c, 0xc4)
int CMPInputEdit::onKeyPress(message* msg)
{
    int handled = CMPEdit::onKeyPress(msg);

    static_cast<CMPInputDlg*>(m_parentWindow)->updateOK();
    return handled;
}

VA(0x0050dee0, 0x7F)
DC_ADDRESS(0x0ffaec, 0x20)
MAC_ADDRESS(0x219c18, 0xa0)
void CHotSeatEdit::onKillFocus()
{
    textEntryWidget::onKillFocus();
    static_cast<CHotSeatDlg*>(m_parentWindow)->onKillFocus(m_id);
}

// CHotSeatEdit and CMPInputEdit share CMPEdit's ring layout and inherited
// navigation slots. Preserve the qualified base call instead of casting between unrelated class copies.
VA(0x0050df60, 0xEE)
DC_ADDRESS(0x0ffb0c, 0x32)
MAC_ADDRESS(0x219d28, 0x12c)
int CHotSeatEdit::onKeyPress(message* msg)
{
    int handled = CMPEdit::onKeyPress(msg);

    static_cast<CHotSeatDlg*>(m_parentWindow)->updateOK();
    static_cast<CHotSeatDlg*>(m_parentWindow)->drawWindow(
        true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    return handled;
}

// DC's derived member types make each push_back convert through a widget*
// temporary, and DC 938..940 guards the host button's push like the
// hot-seat one. Complete registers the player edit before the two headers
// (the older DC run is header-first).
// DC multiplayerwindow.cpp:926/927 looks up the session and user headers;
// Complete keeps its getText helper.
VA(0x0050e050, 0xCFC)
DC_ADDRESS(0x0ffb70, 0x898)
MAC_ADDRESS(0x219ee8, 0xc3c)  // anchor-vtable 0x6400a0 + CHeroWindowEx base + DeleteFileA + 800x600 dims
TMultiPlayerWindow::TMultiPlayerWindow()
    : CHeroWindowEx(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    m_x = 173;
    m_y = 55;
    m_width = 454;
    m_height = 490;
    m_type = WINDOW_FLAG_SHADOWED;
    g_multiPlayerWindow = this;
    m_hostJoinScreen = 0;

    m_widgets.reserve(NWIDGETS);

    m_widgets.push_back(new bitmapBorder(0, 0, 454, 490, BACKGROUND_ID, "mupopup.pcx", 0x800));

    m_hotSeat = NULL;
    if (!g_noCdRom)
        m_hotSeat = new button(373, 78, 64, 48, HOT_SEAT_ID, "muBhot.def", 0, 1, false, 0, 2);

    m_ipx = new button(373, 135, 64, 48, IPX_ID, "muBipx.def", 0, 1, false, 0, 2);
    m_tcp = new button(373, 192, 64, 48, TCP_ID, "muBtcp.def", 0, 1, false, 0, 2);
    m_modem = new button(373, 249, 64, 48, MODEM_ID, "muBmodm.def", 0, 1, false, 0, 2);
    m_direct = new button(373, 306, 64, 48, DIRECT_ID, "muBdrct.def", 0, 1, false, 0, 2);
    m_online = new button(373, 363, 64, 48, ONLINE_ID, "mubonl.def", 0, 1, false, 0, 2);

    m_host = NULL;
    if (!g_noCdRom)
        m_host = new button(373, 78, 64, 48, HOST_ID, "muBhost.def", 0, 1, false, 0, 2);

    m_join = new button(373, 135, 64, 48, JOIN_ID, "muBjoin.def", 0, 1, false, 0, 2);
    m_search = new button(373, 192, 64, 48, SEARCH_ID, "muBsrch.def", 0, 1, false, 0, 2);
    m_cancel = new button(373, 424, 64, 48, BACK_ID, "muBcanc.def", 0, 1, false, 1, 2);

    m_sessNameHeader = new textWidget(216 - m_x, 146 - m_y, 127, 18,
                                    g_generalText->GetText(GENERAL_TEXT_SESSION_NAME), "smalfont.fnt",
                                    font::PRIMARY, SESS_NAME_HEADER_ID,
                                    font::CENTER_JUSTIFIED, 0, 8);
    m_userNameHeader = new textWidget(346 - m_x, 146 - m_y, 127, 18,
                                    g_generalText->GetText(GENERAL_TEXT_USER_NAME), "smalfont.fnt",
                                    font::PRIMARY, USER_NAME_HEADER_ID,
                                    font::CENTER_JUSTIFIED, 0, 8);
    m_playerName = new CMultiPlayerWindowEdit(19, 436, 334, 18, 21,
                                            g_config.m_networkDefaultName, "smalfont.fnt",
                                            font::WHITE, 0, NULL, 0, PLAYER_NAME_ID, 0x100, 0,
                                            7, 5);

    if (m_hotSeat)
        m_widgets.push_back(m_hotSeat);
    m_widgets.push_back(m_ipx);
    m_widgets.push_back(m_tcp);
    m_widgets.push_back(m_modem);
    m_widgets.push_back(m_direct);
    m_widgets.push_back(m_online);
    if (m_host)
        m_widgets.push_back(m_host);
    m_widgets.push_back(m_join);
    m_widgets.push_back(m_search);
    m_widgets.push_back(m_cancel);
    m_widgets.push_back(m_playerName);
    m_widgets.push_back(m_sessNameHeader);
    m_widgets.push_back(m_userNameHeader);

    m_rolloverWidget = new textWidget(8, 465, 438, 18, NULL, "smalfont.fnt",
                                    font::PRIMARY, ROLLOVER_ID,
                                    font::CENTER_JUSTIFIED, 32, 8);
    m_widgets.push_back(m_rolloverWidget);

    m_gameSlider = new slider(337, 81, 16, 330, SLIDER_ID, 10, sliderGames,
                              slider::BLUE, 0, false);
    m_widgets.push_back(m_gameSlider);

    // DC line 956 retains 112 + i * 25.
    for (int i = 0; i < 12; i++)
        m_widgets.push_back(new textWidget(
            18, 112 + i * 25, 317, 22, NULL, "smalfont.fnt", font::PRIMARY,
            GAMENAME_1_ID + i, font::CENTER_JUSTIFIED, 0, 8));

    m_splash = new bitmapBorder(16, 77, 338, 335, HERO_SPLASH_ID, "mumap.pcx", 0x800);
    m_widgets.push_back(m_splash);

    addWidgetsToMessageStream();
    setFocus(m_playerName->m_id);
    m_gameSlider->setResolution(0);

    m_sessions = new CHeroSessions;
    m_sessTimer = 0;
    m_localIpAddress[0] = 0;
    m_sessionRefreshTimeout = 0;
    m_gameState = ResourceManager::GetSprite("muGstat.def");
    m_inSessionList = 0;
    m_currentIndex = 0;
    m_currentGame = 0;

    setHelpText(g_multiSelectionHelp + 1, ONLINE_ID, GAMENAME_1_ID, false);
    m_gameSlider->setHelpText(g_multiSelectionHelp[22].m_text,
                              g_multiSelectionHelp[22].m_rclick, false);
    m_cancel->setHelpText(g_multiSelectionHelp[24].m_text,
                          g_multiSelectionHelp[24].m_rclick, false);

    deleteTempSaveGame(g_config.m_scFile);

    goMainMenu();
}

VA(0x0050ed60, 0x43)
DC_ADDRESS(0x101e98, 0x50)
MAC_ADDRESS(0x21d044, 0x74)
int CMultiPlayerWindowEdit::onKeyPress(message* msg)
{
    if (getCharPressed(msg) == KEYCODE_ENTER)
        return 0;

    int result = textEntryWidget::onKeyPress(msg);
    if (!result)
        return 0;
    g_multiPlayerWindow->update();
    return result;
}

VA_COMPGEN(0x0050ede0, 0x21, SCALAR_DELETING_DTOR, CHeroSessions)

VA_COMPGEN(0x00558350, 0x54, IMPLICIT_DTOR, CHeroSessions)

VA_COMPGEN(0x0050edb0, 0x21, SCALAR_DELETING_DTOR, TMultiPlayerWindow)

// E:\gamedcs\multiplayerwindow.cpp:1005
// The slider's callback. Both builds use the global window, store its
// index, redraw, then call update; the parent is unused.
VA(0x0050ee10, 0x2a)
DC_ADDRESS(0x100408, 0x28)
MAC_ADDRESS(0x21ab24, 0x54)
static void sliderGames(int state, heroWindow* parentWindow)
{
    g_multiPlayerWindow->m_currentIndex = state;
    g_multiPlayerWindow->drawWindow(false, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    g_multiPlayerWindow->update();
}

VA(0x0050ee40, 0xAB)
DC_ADDRESS(0x100430, 0x68)
MAC_ADDRESS(0x21ab78, 0x94)
TMultiPlayerWindow::~TMultiPlayerWindow()
{
    g_multiPlayerWindow = NULL;
    m_gameState->dispose();
    deleteWidgets();
    m_sessions->destroy();
    delete m_sessions;
}

VA(0x0050eef0, 0xC9)
DC_ADDRESS(0x100498, 0x84)
void TMultiPlayerWindow::goSessionList()
{
    m_inSessionList = 1;
    m_showSplash = 0;
    m_splash->hide();
    if (m_hotSeat)
        m_hotSeat->hide();
    m_ipx->hide();
    m_tcp->hide();
    m_modem->hide();
    m_direct->hide();
    if (m_host)
        m_host->show();
    m_join->show();
    m_search->hide();
    m_online->hide();
    m_userNameHeader->show();
    m_sessNameHeader->show();
}

VA(0x0050efc0, 0x12B)
DC_ADDRESS(0x10051c, 0xe0)
MAC_ADDRESS(0x21ac0c, 0xd8)
void TMultiPlayerWindow::goMainMenu()
{
    m_inSessionList = 0;
    m_showSplash = 1;
    m_sessTimer = 0;
    m_hostJoinScreen = 0;
    m_splash->show();
    if (m_hotSeat)
        m_hotSeat->show();
    m_ipx->show();
    m_tcp->show();
    m_modem->show();
    m_direct->show();
    if (m_host)
        m_host->hide();
    m_join->hide();
    m_search->hide();
    m_online->show();
    m_userNameHeader->hide();
    m_sessNameHeader->hide();
    widget* w = getWidget(IP_ADDRESS);
    if (w)
        w->hide();
    m_sessions->destroy();
}

VA(0x0050f0f0, 0x3E6)
DC_ADDRESS(0x1005fc, 0x3a6)
MAC_ADDRESS(0x21ace4, 0x184)  // anchor-callee: sole big drawing method (font::DrawBoundedString x3, CSprite::Draw, session-name strncpy/sprintf), size 0.99x DC
void TMultiPlayerWindow::update()
{
    char userBuf[256];
    char nameBuf[256];
    char countBuf[100];

    int wx = m_x;
    int wy = m_y;
    int numPlayers;
    CHeroSessions::eSessionStatus status;
    unsigned long count = m_sessions->getCount();
    int shown = 0;
    unsigned char haveName = 0;

    const char* pn = m_playerName->getText();
    unsigned char anySelected = 0;
    if (pn && strlen(pn))
        haveName = 1;

    if (!m_showSplash) {
        if (count > 0) {
            drawWindow(false, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
            if (count >= 12)
                count = 12;
            for (int row = 0; row < count; ++row) {
                if (!m_sessions->getSessionInfo(
                        row + m_currentIndex, nameBuf, userBuf, numPlayers,
                        status))
                    return;

                int isSelected = m_currentGame == row + m_currentIndex;
                if (status != CHeroSessions::closed) {
                    if (isSelected)
                        anySelected = 1;
                    shown++;
                }

                // DC line 1125 computes the row coordinate.
                int rowY = wy + 0x70 + row * 0x19;
                m_gameState->Draw(0, status, 0, 0,
                                g_multiPlayerWindow->m_gameState->GetWidth(),
                                g_multiPlayerWindow->m_gameState->GetHeight(),
                                g_windowManager->m_screenBitmap, wx + 0x12,
                                rowY, false, true);
                int fontColor = isSelected ? font::WHITE_HIGHLIGHT
                                           : font::PRIMARY;
                g_smallFont->DrawBoundedString(
                    nameBuf, g_windowManager->m_screenBitmap, wx + 0x2b, rowY,
                    0x80, 0x16, font::TColor(fontColor),
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                g_smallFont->DrawBoundedString(
                    userBuf, g_windowManager->m_screenBitmap, wx + 0xad, rowY,
                    0x80, 0x16, font::TColor(fontColor),
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
                sprintf(countBuf, "%d", numPlayers);
                g_smallFont->DrawBoundedString(
                    countBuf, g_windowManager->m_screenBitmap, wx + 0x130,
                    rowY, 0x1e, 0x16, font::TColor(fontColor),
                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, -1);
            }

            if (shown > 0 && haveName && anySelected)
                m_join->enable(1);
            else
                m_join->enable(0);
            if (m_host) {
                m_host->enable(haveName);
                m_host->draw();
            }
            m_join->draw();
        } else {
            if (m_hostJoinScreen)
                m_join->enable(haveName);
            else
                m_join->enable(0);
            if (m_host)
                m_host->enable(haveName);
            drawWindow(false, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        }
    } else {
        if (m_hostJoinScreen) {
            if (m_host)
                m_host->enable(haveName);
            m_join->enable(haveName);
        } else {
            if (m_hotSeat)
                m_hotSeat->enable(haveName);
            m_ipx->enable(haveName);
            m_tcp->enable(haveName);
            m_modem->enable(haveName);
            m_direct->enable(haveName);
        }
        drawWindow(false, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    }

    g_windowManager->updateScreen(m_x, m_y, m_width, m_height);
}

// Original: TMultiPlayerWindow::RefreshSessions; multiplayerwindow.cpp:1344,
// Expanded in onTCP and the timed window handler.
DC_ADDRESS(0x100c44, 0x5a)
void TMultiPlayerWindow::RefreshSessions()
{
    m_sessions->destroy();
    g_dPlay->EnumSessions(
        m_sessions, m_sessionRefreshTimeout,
        DPENUMSESSIONS_ALL | DPENUMSESSIONS_ASYNC
            | DPENUMSESSIONS_PASSWORDREQUIRED);
    m_sessTimer = GameTime::get();
    m_gameSlider->updateResolution(
        m_sessions->getCount() - 12);
    update();
}

// Original: TMultiPlayerWindow::CheckSessions; multiplayerwindow.cpp:1449,
// The second timer read follows the complete refresh operation.
DC_ADDRESS(0x100e94, 0x3a)
void TMultiPlayerWindow::CheckSessions()
{
    if (m_sessTimer
        && GameTime::elapsedSince(m_sessTimer) > m_sessionRefreshTimeout) {
        RefreshSessions();
        m_sessTimer = GameTime::get();
    }
}

// E:\gamedcs\multiplayerwindow.cpp:1461
// Complete inlines this body into OnHost; the nested member InitRemote call
// stays out of line.
DC_ADDRESS(0x100ed0, 0xc2)
bool TMultiPlayerWindow::onModemHost()
{
    if (!initRemote(g_mpNetProtocol, NULL, NULL)) {
        normalDialog(
            g_generalText->GetText(GENERAL_TEXT_MODEM_CONNECTION_INITIALIZATION_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    g_mpExtendedType = 1;
    g_mpBaseType = 1;
    ShowCursor(1);
    if (!hostSession(g_generalText->GetText(GENERAL_TEXT_MODEM_SESSION), NULL)) {
        ShowCursor(0);
        g_windowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
        remoteCleanup();
        return false;
    }
    ShowCursor(0);
    return true;
}

// DC retains these three member helpers and OnWidgetDeselect calls them.
// Complete inlines them into the corresponding case arms, including
// Complete's expanded IPX session setup and the later widget-status API.
DC_ADDRESS(0x1018ec, 0x7e)
inline bool TMultiPlayerWindow::onIPX()
{
    g_mpNetProtocol = MP_IPX;
    if (::initRemote(MP_IPX, m_playerName->getText()) &&
        initConnection(NULL, NULL)) {
        DPCAPS caps;
        g_dPlay->GetCaps(&caps, true);
        m_sessionRefreshTimeout = caps.dwTimeout + 100;
        if (g_mpNetProtocol == MP_TCP)
            m_sessionRefreshTimeout = 1000;

        if (m_host)
            m_host->show();
        m_join->show();
        m_join->enable(0);
        RefreshSessions();
        return true;
    }

    normalDialog(
        g_generalText->GetText(GENERAL_TEXT_IPX_CONNECTION_INITIALIZATION_ERROR),
        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    return false;
}

DC_ADDRESS(0x101c4c, 0x56)
MAC_ADDRESS(0x21c67c, 0x94)
inline bool TMultiPlayerWindow::onModem()
{
    g_mpNetProtocol = MP_MODEM;
    m_hostJoinScreen = 1;
    m_splash->show();
    if (m_host)
        m_host->show();
    m_join->show();
    m_join->enable(1);
    update();
    return true;
}

// DC 1197..1297 fixes every arm's shape: CANCEL tests m_inSessionList
// positively, HOST nests its cancel test and host/join-screen test under the
// failed OnHost with the success flag in the else arm, and every arm leaves
// through break to the single return.
VA(0x0050f4e0, 0x458)
DC_ADDRESS(0x1009a4, 0x276)
MAC_ADDRESS(0x21ae68, 0x2e0)  // anchor-vtable 0x6400a0 slot 12 (OnWidgetDeselect)
int TMultiPlayerWindow::onWidgetDeselect(int id, bool& exitFlag)
{
    switch (id) {
    case BACK_ID:
        if (m_inSessionList) {
            remoteCleanup();
            goMainMenu();
            drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
            update();
        } else {
            exitFlag = true;
            g_windowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
            remoteCleanup();
        }
        break;

    case IPX_ID:
        goSessionList();
        if (!onIPX()) {
            exitFlag = true;
            g_windowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
            remoteCleanup();
        }
        break;

    case TCP_ID:
        goSessionList();
        if (!onTCP()) {
            remoteCleanup();
            exitFlag = true;
            g_windowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
        }
        break;

    case MODEM_ID:
        goSessionList();
        if (!onModem()) {
            remoteCleanup();
            exitFlag = true;
            g_windowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
        }
        break;

    case DIRECT_ID:
        goSessionList();
        if (!onDirect()) {
            remoteCleanup();
            exitFlag = true;
            g_windowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
        }
        break;

    case ONLINE_ID:
        chdir("online");
        ShellExecuteA(g_hwndApp, "open", "autorun.exe", NULL, NULL, SW_SHOWNORMAL);
        shutDown(NULL);
        break;

    case HOST_ID:
        if (!onHost()) {
            if (g_windowManager->m_dialogReturn != DIALOG_RETURN_CANCEL) {
                g_windowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
                remoteCleanup();
                exitFlag = true;
            } else {
                if (m_hostJoinScreen) {
                    remoteCleanup();
                    goMainMenu();
                    drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
                    update();
                }
            }
        } else {
            exitFlag = true;
        }
        break;

    case JOIN_ID:
        if (onJoin()) {
            exitFlag = true;
        } else {
            if (m_hostJoinScreen) {
                remoteCleanup();
                goMainMenu();
                drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
                update();
            }
        }
        break;

    case SEARCH_ID:
        if (OnSearch()) {
            exitFlag = true;
        }
        break;

    case HOT_SEAT_ID:
        if (onHotSeat()) {
            exitFlag = true;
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
        int game = m_currentIndex + id - GAMENAME_1_ID;
        if (game < m_sessions->getCount()) {
            m_currentGame = game;
            update();
        }
        break;
    }

    case SLIDER_ID:
    case ROLLOVER_ID:
        break;
    }

    return 1;
}

VA(0x0050f940, 0xC5)
DC_ADDRESS(0x100c1c, 0x28)
MAC_ADDRESS(0x21b148, 0x44)  // anchor-vtable 0x6400a0 slot 9 (WindowHandler); ret 4 = (this,message*)->int.
                      // Inlines the timer-gated session refresh (PollSound +
                      // GameTime::Get) DC keeps in RefreshSessions/CheckSessions.
int TMultiPlayerWindow::windowHandler(message& msg)
{
    pollSound();
    CheckSessions();

    return CHeroWindowEx::windowHandler(msg);
}

VA(0x0050fa10, 0x9F)
DC_ADDRESS(0x100ca0, 0x6a)
bool TMultiPlayerWindow::joinSession(CDPlaySession* session, const char* password)
{
    if (!g_dPlay->JoinSession(&session->m_guidInstance,
                             const_cast<char*>(password)))
        return false;

    int version = g_videoGameState;
    g_thisNetPlayerInfo.m_dpid = g_dPlay->createPlayer(
        g_config.m_networkDefaultName, &version, sizeof(version), NULL);
    strcpy(g_thisNetPlayerInfo.m_name, g_config.m_networkDefaultName);
    g_thisNetPlayerInfo.m_version = version;

    if (g_dPlay->getLastError())
        return false;

    m_sessTimer = 0;
    return true;
}

// Mac calls initRemote, then its Mac transport setup; Windows hosts through
// DirectPlay in this method.
VA(0x0050fab0, 0x106)
DC_ADDRESS(0x100d0c, 0x10a)
MAC_ADDRESS(0x21b18c, 0x7c)
bool TMultiPlayerWindow::hostSession(const char* sessName, const char* password)
{
    char fullName[256];
    sprintf(fullName,
            DATA_COMPGEN(0x006816e4, multiplayerSessionNameFormat, "%s%c%s"),
            sessName, 0xfa, g_config.m_networkDefaultName);

    unsigned long flags = DPSESSION_MIGRATEHOST;
    if (g_sessionKeepAlive)
        flags |= DPSESSION_KEEPALIVE;
    if (g_mpNetProtocol != MP_TCP)
        flags |= DPSESSION_DIRECTPLAYPROTOCOL;

    if (!g_dPlay->HostSession(fullName, flags, 8,
                             const_cast<char*>(password)))
        return false;

    int version = g_videoGameState;
    g_thisNetPlayerInfo.m_dpid = g_dPlay->createPlayer(
        g_config.m_networkDefaultName, &version, sizeof(version), NULL);
    if (!g_thisNetPlayerInfo.m_dpid)
        return false;

    strcpy(g_thisNetPlayerInfo.m_name, g_config.m_networkDefaultName);
    g_thisNetPlayerInfo.m_version = version;

    if (g_mpNetProtocol == MP_TCP)
        g_dPlay->GetIPAddress(g_thisNetPlayerInfo.m_dpid, m_localIpAddress);

    return true;
}

VA(0x0050fbc0, 0x86)
DC_ADDRESS(0x100e18, 0x7a)
bool TMultiPlayerWindow::initRemote(eNetGameType netGameType, const char* extra, _DPCOMPORTADDRESS* comportInfo)
{
    DPCAPS dpCaps;

    g_mpNetProtocol = netGameType;
    if (!::initRemote(netGameType, m_playerName->getText()))
        return false;
    if (!initConnection(const_cast<char*>(extra), comportInfo))
        return false;

    g_dPlay->GetCaps(&dpCaps, true);
    m_sessionRefreshTimeout = dpCaps.dwTimeout + 100;
    if (g_mpNetProtocol == MP_TCP)
        m_sessionRefreshTimeout = 1000;
    return true;
}

// E:\gamedcs\multiplayerwindow.cpp:2043
DC_ADDRESS(0x101ca4, 0x56)
inline bool TMultiPlayerWindow::onDirect()
{
    g_mpNetProtocol = MP_SERIAL;
    m_hostJoinScreen = 1;
    m_splash->show();
    if (m_host)
        m_host->show();
    m_join->show();
    m_join->enable(1);
    update();
    return true;
}

VA(0x0050fc50, 0x14F)
DC_ADDRESS(0x100f94, 0xc4)
bool TMultiPlayerWindow::onDirectHost()
{
    if (!initRemote(MP_SERIAL, NULL, NULL)) {
        normalDialog(
            g_generalText->GetText(GENERAL_TEXT_SERIAL_CONNECTION_INITIALIZATION_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    g_mpExtendedType = 1;
    g_mpBaseType = 1;
    ShowCursor(1);

    if (!hostSession(g_generalText->GetText(GENERAL_TEXT_SERIAL_SESSION), NULL)) {
        ShowCursor(0);
        if (g_dPlay->getLastError() != g_dplayErrorUserCancel)
            normalDialog(
                g_generalText->GetText(GENERAL_TEXT_SERIAL_CONNECTION_HOST_ERROR),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        g_windowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
        remoteCleanup();
        return false;
    }

    ShowCursor(0);
    return true;
}

VA(0x0050fda0, 0x2B7)
DC_ADDRESS(0x101058, 0x15e)
MAC_ADDRESS(0x21b208, 0x4fc)
bool TMultiPlayerWindow::onHost()
{
    if (g_mpNetProtocol == MP_MODEM)
        return onModemHost();

    if (g_mpNetProtocol == MP_SERIAL)
        return onDirectHost();

    g_mpExtendedType = 1;
    g_mpBaseType = 1;
    strcpy(g_config.m_networkDefaultName, m_playerName->getText());

    CMPInputDlg sessDlg(20, 20);
    sessDlg.m_field1->setText(g_generalText->GetText(GENERAL_TEXT_MY_GAME));
    sessDlg.m_header1->setText(g_mpHelp[6].m_text);
    sessDlg.m_header2->setText(g_generalText->GetText(GENERAL_TEXT_PASSWORD));
    sessDlg.m_field1->setHelpText(g_mpHelp[4].m_text, NULL, false);
    sessDlg.m_field2->setHelpText(g_mpHelp[5].m_text, NULL, false);
    sessDlg.doModal(false);

    if (g_windowManager->m_dialogReturn == DIALOG_RETURN_CANCEL)
        return false;

    const char* password = sessDlg.m_field2->getText();
    if (!strlen(password))
        password = NULL;
    if (!hostSession(sessDlg.m_field1->getText(), password))
        return false;
    return true;
}

VA(0x00510760, 0x62)
DC_ADDRESS(0x102014, 0xa0)
CMPEdit::CMPEdit(int x, int y, int w, int h, int textSize, const char* text,
                 const char* fontName, font::TColor color,
                 unsigned justification, const char* backgroundIcon,
                 int backgroundFrame, int id, int style, int readType,
                 int insetX, int insetY)
    : textEntryWidget(x, y, w, h, textSize, text, fontName, color, justification,
                      backgroundIcon, backgroundFrame, id, style, readType,
                      insetX, insetY)
{
    m_nextEdit = NULL;
    m_prevEdit = NULL;
}

VA(0x005107d0, 0x73)
DC_ADDRESS(0x1020c4, 0x98)
int CMPEdit::onKeyPress(message* msg)
{
    if (!m_hasFocus)
        return 0;

    if ((HIWORD(GetKeyState(VK_SHIFT)) && msg->m_codeX == KEYCODE_TAB)
        || msg->m_codeX == KEYCODE_KP_8) {
        onPrevEdit();
        return 1;
    }

    if (msg->m_codeX == KEYCODE_TAB || msg->m_codeX == KEYCODE_ENTER
        || msg->m_codeX == KEYCODE_KP_2) {
        onNextEdit();
        return 1;
    }

    return textEntryWidget::onKeyPress(msg);
}

VA(0x00510850, 0x1B)
DC_ADDRESS(0x10215c, 0x28)
MAC_ADDRESS(0x219b98, 0x40)  // ; m_nextEdit/status/id + parent SetFocus
void CMPEdit::onNextEdit()
{
    if (m_nextEdit && (m_nextEdit->m_status & widget::WIDGET_ACTIVE))
        m_parentWindow->setFocus(m_nextEdit->m_id);
}

VA(0x00510870, 0x1B)
DC_ADDRESS(0x102184, 0x28)
MAC_ADDRESS(0x219bd8, 0x40)  // ; m_prevEdit/status/id + parent SetFocus
void CMPEdit::onPrevEdit()
{
    if (m_prevEdit && (m_prevEdit->m_status & widget::WIDGET_ACTIVE))
        m_parentWindow->setFocus(m_prevEdit->m_id);
}

VA(0x00510890, 0x10)
DC_ADDRESS(0x1021ac, 0x18)
MAC_ADDRESS(0x21cf54, 0x20)
void CMPEdit::setFocus(bool state)
{
    textEntryWidget::setFocus(state);
}

VA(0x005108a0, 0x4E)
DC_ADDRESS(0x102718, 0x44)
MAC_ADDRESS(0x21c320, 0x78)
CMPInputDlg::~CMPInputDlg()
{
    deleteWidgets();
}

VA(0x005108f0, 0x72)
DC_ADDRESS(0x10275c, 0x58)
MAC_ADDRESS(0x21ce04, 0xc0)
int CMPInputDlg::onWidgetDeselect(int id, bool& exitFlag)
{
    switch (id) {
    case OKAY_ID:
        if (onOK()) {
            exitFlag = true;
            g_windowManager->m_dialogReturn = DIALOG_RETURN_OK;
            return 1;
        }
        break;

    case BACK_ID:
        exitFlag = true;
        g_windowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
        return 1;
    }

    return 0;
}

VA(0x00510970, 0x4)
DC_ADDRESS(0x1027ec, 0x6)
MAC_ADDRESS(0x21cec4, 0x8)
textWidget* CMPInputDlg::getRolloverWidget()
{
    return m_rollover;
}

VA(0x00510980, 0x5D)
DC_ADDRESS(0x1027f4, 0x78)
MAC_ADDRESS(0x219ae0, 0xb8)
void CMPInputDlg::updateOK()
{
    if (m_field1->m_status & widget::WIDGET_ACTIVE) {
        if (!strlen(m_field1->getText()))
            getWidget(OKAY_ID)->enable(0);
        else
            getWidget(OKAY_ID)->enable(1);
        drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
    }
}

VA_COMPGEN(0x005109e0, 0x21, SCALAR_DELETING_DTOR, CMPInputDlg)

VA(0x00510a10, 0x298)
DC_ADDRESS(0x1011b8, 0x1bc)
bool TMultiPlayerWindow::onModemJoin()
{
    if (!initRemote(MP_MODEM, NULL, NULL)) {
        if (g_dPlay->getLastError() != g_dplayErrorUserCancel)
            normalDialog(
                g_generalText->GetText(GENERAL_TEXT_MODEM_CONNECTION_INITIALIZATION_ERROR),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    ShowCursor(1);
    m_sessions->destroy();
    for (int retry = 0; retry < 3; ++retry) {
        g_dPlay->EnumSessions(
            m_sessions, 0,
            DPENUMSESSIONS_ALL | DPENUMSESSIONS_PASSWORDREQUIRED);
        if (g_dPlay->getLastError() == g_dplayErrorUserCancel)
            break;
        if (!retry)
            g_windowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                          WINDOW_SCREEN_HEIGHT);
        if (m_sessions->getCount() > 0)
            break;
    }

    if (!m_sessions->getCount()) {
        ShowCursor(0);
        if (g_dPlay->getLastError() != g_dplayErrorUserCancel)
            normalDialog(
                g_generalText->GetText(GENERAL_TEXT_NETWORK_NO_SESSIONS_FOUND),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    ShowCursor(0);
    CDPlaySession* session = m_sessions->get(0);
    Sleep(1000);
    if (!joinSession(session, NULL)) {
        if (g_dPlay->getLastError() != g_dplayErrorUserCancel)
            normalDialog(
                g_generalText->GetText(GENERAL_TEXT_SESSION_CONNECTION_ERROR),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }
    return true;
}

VA(0x00510cb0, 0x282)
DC_ADDRESS(0x101374, 0x19c)
bool TMultiPlayerWindow::onDirectJoin()
{
    if (!initRemote(MP_SERIAL, NULL, NULL)) {
        normalDialog(
            g_generalText->GetText(GENERAL_TEXT_SERIAL_CONNECTION_INITIALIZATION_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    m_sessions->destroy();
    ShowCursor(1);
    for (int retry = 0; retry < 2; ++retry) {
        unsigned char enumFailed = !g_dPlay->EnumSessions(
            m_sessions, m_sessionRefreshTimeout,
            DPENUMSESSIONS_ALL | DPENUMSESSIONS_PASSWORDREQUIRED);
        if (g_dPlay->getLastError() == g_dplayErrorUserCancel)
            break;
        if (enumFailed)
            break;
        if (!retry)
            g_windowManager->updateScreen(0, 0, WINDOW_SCREEN_WIDTH,
                                          WINDOW_SCREEN_HEIGHT);
        if (m_sessions->getCount() > 0)
            break;
        if (!retry)
            Sleep(500);
    }

    if (!m_sessions->getCount()) {
        ShowCursor(0);
        normalDialog(
            g_generalText->GetText(GENERAL_TEXT_NETWORK_GAME_NOT_FOUND),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        remoteCleanup();
        g_mpNetProtocol = MP_SERIAL;
        return false;
    }

    ShowCursor(0);
    CDPlaySession* session = m_sessions->get(0);
    if (!joinSession(session, NULL)) {
        normalDialog(
            g_generalText->GetText(GENERAL_TEXT_SESSION_CONNECTION_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }
    return true;
}

VA(0x00510f40, 0x380)
DC_ADDRESS(0x101510, 0x26e)
MAC_ADDRESS(0x21c398, 0x50)
bool TMultiPlayerWindow::onJoin()
{
    if (g_mpNetProtocol == MP_MODEM)
        return onModemJoin();
    if (g_mpNetProtocol == MP_SERIAL)
        return onDirectJoin();

    g_windowManager->m_dialogReturn = DIALOG_RETURN_OK;
    g_mpExtendedType = 2;
    g_mpBaseType = 1;
    g_waitForRemoteReceive = 1;
    strcpy(g_config.m_networkDefaultName, m_playerName->getText());

    char userName[256];
    char sessName[256];
    int numPlayers;
    CHeroSessions::eSessionStatus status;
    if (!m_sessions->getSessionInfo(static_cast<unsigned long>(m_currentGame),
                                   sessName, userName,
                                   numPlayers, status))
        return false;

    CDPlaySession* session = m_sessions->get(m_currentGame);
    if (!session)
        return false;

    const char* password = NULL;
    CMPInputDlg dlg(20, 20);
    if (session->IsPasswordProtected()) {
        dlg.m_header1->setText(g_mpHelp[6].m_text);
        dlg.m_header2->setText(g_generalText->GetText(GENERAL_TEXT_PASSWORD));
        dlg.m_field1->enable(0);
        dlg.m_field1->setText(sessName);
        dlg.drawWindow(true, WINDOW_ALL_WIDGETS_LOW, WINDOW_ALL_WIDGETS_HIGH);
        dlg.setFocus(dlg.m_field2->m_id);
        dlg.m_field1->setHelpText(g_mpHelp[6].m_text, NULL, false);
        dlg.m_field2->setHelpText(g_mpHelp[5].m_text, NULL, false);
        dlg.doModal(false);
        if (g_windowManager->m_dialogReturn == DIALOG_RETURN_CANCEL)
            return false;
        password = dlg.m_field2->getText();
    }

    if (joinSession(session, password))
        return true;

    const char* errorText = g_generalText->GetText(GENERAL_TEXT_SESSION_CONNECTION_ERROR);
    if (g_dPlay->getLastError() == DPERR_INVALIDPASSWORD)
        errorText = g_generalText->GetText(GENERAL_TEXT_INVALID_PASSWORD);
    normalDialog(errorText, NORMAL_DIALOG_DEFAULT, -1, -1,
                 -1, 0, -1, 0, -1, 0, -1, 0);
    return false;
}

VA(0x005112e0, 0x101)
DC_ADDRESS(0x101780, 0x4)
MAC_ADDRESS(0x21c3e8, 0xc0)
unsigned char getIPAddress(char* ipAddress)
{
    WSADATA wsaData;
    char hostName[256];
    TIPv4SocketAddress address;

    if (WSAStartup(MAKEWORD(1, 1), &wsaData))
        return 0;

    SOCKET socketHandle = socket(AF_INET, SOCK_DGRAM, 0);
    if (socketHandle == INVALID_SOCKET)
        return 0;

    address.m_internet.sin_family = AF_INET;
    address.m_internet.sin_port = htons(2000);
    address.m_internet.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(socketHandle, &address.m_generic, sizeof(address.m_internet))
        == SOCKET_ERROR)
        return 0;
    u_long nonBlocking = 1;
    if (ioctlsocket(socketHandle, FIONBIO, &nonBlocking) == SOCKET_ERROR)
        return 0;
    if (gethostname(hostName, 255) == SOCKET_ERROR)
        return 0;

    // Original bug: the failure returns above leave the socket open and
    // WinSock started, and gethostbyname's result is used unchecked.
    hostent* host = gethostbyname(hostName);
    in_addr internetAddress;
    memcpy(&internetAddress, host->h_addr_list[0], sizeof(internetAddress));
    strcpy(ipAddress, inet_ntoa(internetAddress));
    closesocket(socketHandle);
    return 1;
}

VA(0x005113f0, 0x263)
DC_ADDRESS(0x101784, 0x166)
MAC_ADDRESS(0x21c4a8, 0x1d4)
bool TMultiPlayerWindow::onTCP()
{
    char ipAddress[80];

    if (!initRemote(MP_TCP, NULL, NULL)) {
        normalDialog(
            g_generalText->GetText(GENERAL_TEXT_TCP_IP_CONNECTION_INITIALIZATION_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    if (m_host)
        m_host->show();
    m_join->show();
    m_search->show();
    m_search->enable(1);
    m_join->enable(0);

    if (getIPAddress(ipAddress)) {
        if (!getWidget(IP_ADDRESS)) {
            char addressText[256];
            textWidget* ipWidget = new textWidget(
                0, 16, m_width, 50, NULL, "bigfont.fnt", font::PRIMARY,
                IP_ADDRESS, font::CENTER_JUSTIFIED, 0, 8);
            m_widgets.push_back(ipWidget);
            addWidget(ipWidget, -1);
            sprintf(addressText, g_generalText->GetText(GENERAL_TEXT_IP_ADDRESS_FORMAT), ipAddress);
            ipWidget->setText(addressText);
        }
    }

    m_sessions->destroy();
    g_dPlay->EnumSessions(
        m_sessions, m_sessionRefreshTimeout,
        DPENUMSESSIONS_ALL | DPENUMSESSIONS_ASYNC
            | DPENUMSESSIONS_PASSWORDREQUIRED);
    m_sessTimer = GameTime::get();
    m_gameSlider->updateResolution(
        m_sessions->getCount() - 12);
    update();
    return true;
}

// E:\gamedcs\multiplayerwindow.cpp:1944
// DC lines 1947/1948 look up the two headers; keep Complete's getText calls.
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
// Native OnSearch public QAA_NXZ (DC file 0x5aceb7); protocol and
// session helpers likewise return bool, including forwarded Host/Join arms.
bool TMultiPlayerWindow::OnSearch()
{
    CMPInputDlg searchDlg(20, 20);
    searchDlg.m_header1->setText(g_generalText->GetText(GENERAL_TEXT_NETWORK_HOST_ADDRESS_PROMPT));
    searchDlg.m_header2->setText(g_generalText->GetText(GENERAL_TEXT_PASSWORD_OPTIONAL));
    searchDlg.m_field1->setHelpText(g_mpHelp[7].m_text, NULL, false);
    searchDlg.m_field2->setHelpText(g_mpHelp[5].m_text, NULL, false);
    searchDlg.disableOK();
    searchDlg.doModal(false);

    if (g_windowManager->m_dialogReturn == DIALOG_RETURN_CANCEL)
        return false;

    remoteCleanup();
    if (!initRemote(MP_TCP, searchDlg.m_field1->getText(), NULL)) {
        normalDialog(
            g_generalText->GetText(GENERAL_TEXT_TCP_IP_CONNECTION_INITIALIZATION_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return false;
    }

    CHourGlass hourGlass(true);
    m_sessions->destroy();
    g_dPlay->EnumSessions(
        m_sessions, 5000,
        DPENUMSESSIONS_ALL | DPENUMSESSIONS_PASSWORDREQUIRED);

    if (!m_sessions->getCount()) {
        normalDialog(
            g_generalText->GetText(GENERAL_TEXT_IP_ADDRESS_WAS_NOT_FOUND),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        remoteCleanup();
        initRemote(MP_TCP, NULL, NULL);
        return false;
    }

    // Retail finishes Get before staging JoinSession's password argument.
    // The named session (also used by the sibling join flows) restores that
    // order and all four cleanup exits: nested Get scored 89.8072%, this 100%.
    // Keep the negative guard and the error snapshot before the first dialog.
    CDPlaySession* session = m_sessions->get(0);
    if (!joinSession(session, NULL)) {
        long lastError = g_dPlay->getLastError();
        normalDialog(
            g_generalText->GetText(GENERAL_TEXT_SESSION_CONNECTION_ERROR),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        // Original DC local name: sErr.
        char sErr[256];
        g_dPlay->getErrorDesc(lastError, sErr);
        normalDialog(sErr, NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
        remoteCleanup();
        initRemote(MP_TCP, NULL, NULL);
        return false;
    }
    return true;
}

VA(0x00511d40, 0xD1)
DC_ADDRESS(0x101c00, 0x4a)
MAC_ADDRESS(0x21c710, 0x55c)
bool TMultiPlayerWindow::onHotSeat()
{
    CHotSeatDlg dlg;
    dlg.doModal(false);
    if (g_windowManager->m_dialogReturn == DIALOG_RETURN_CANCEL)
        return false;
    g_mpNetProtocol = MP_HOTSEAT;
    return true;
}

// Original: TMultiPlayerWindow::IsNT; multiplayerwindow.cpp:2061
// The ordinary platform query uses the PC ANSI OSVERSIONINFO representation.
DC_ADDRESS(0x101cfc, 0x5c)
unsigned char TMultiPlayerWindow::IsNT()
{
    OSVERSIONINFOA versionInfo;
    versionInfo.dwOSVersionInfoSize = sizeof(versionInfo);
    if (GetVersionExA(&versionInfo)) {
        if (versionInfo.dwPlatformId == VER_PLATFORM_WIN32_NT)
            return 1;
    }
    return 0;
}

// DC CHotSeatDlg::WindowHandler (786) invokes VRKeyboard for player-name
// edits; Complete inherits CHeroWindowEx::windowHandler and CHotSeatEdit
// handles native keys.

// Mac inlines this constructor inside onHotSeat.
VA(0x00511e20, 0x5A1)
DC_ADDRESS(0x1028c4, 0x364)
CHotSeatDlg::CHotSeatDlg()
    : CHeroWindowEx(218, 96, 363, 407,
                    WINDOW_FLAG_SAVE_BACKGROUND | WINDOW_FLAG_SHADOWED)
{
    m_widgets.reserve(19);
    m_widgets.push_back(new bitmapBorder(0, 0, m_width, m_height, BACKGROUND_ID,
                                       "muhotsea.pcx", 0x800));
    // DC multiplayerwindow.cpp:637 looks up this text through its indexer.
    // Complete keeps the existing getText helper.
    m_widgets.push_back(new textWidget(0, 30, m_width, 150,
                                     g_generalText->GetText(GENERAL_TEXT_HOTSEAT_NAME_PROMPT), "bigfont.fnt",
                                     font::WHITE, HEADER_ID,
                                     font::CENTER_JUSTIFIED, 0, 8));

    int sy = 178;
    for (int i = 0; i < 8; i++) {
        m_edit[i] = new CHotSeatEdit(277 - m_x, sy - m_y, 281, 18, 21, "",
                                   "smalfont.fnt", font::WHITE, 0, NULL, 0,
                                   FIRST_EDIT_ID + i, 0x100, 0, 7, 5);
        m_edit[i]->setHelpText(g_mpHelp[1].m_text, g_mpHelp[1].m_rclick, false);
        m_widgets.push_back(m_edit[i]);
        sy += 30;
    }

    int j;
    for (j = 0; j < 7; j++)
        m_edit[j]->setNextEdit(m_edit[j + 1]);
    for (j = 1; j < 8; j++)
        m_edit[j]->setPrevEdit(m_edit[j - 1]);
    m_edit[0]->setPrevEdit(m_edit[7]);
    m_edit[7]->setNextEdit(m_edit[0]);

    m_widgets.push_back(new button(95, 338, 64, 32, OKAY_ID, "mubchck.def", 0, 1,
                                 false, 28, 2));
    m_widgets.push_back(new button(205, 338, 64, 32, BACK_ID, "mubcanc.def", 0, 1,
                                 false, 1, 2));

    m_rollover = new textWidget(10, 382, m_width - 20, 18, NULL, "smalfont.fnt",
                                font::PRIMARY, ROLLOVER_ID,
                                font::CENTER_JUSTIFIED, 32, 8);
    m_widgets.push_back(m_rollover);

    addWidgetsToMessageStream();
    m_edit[0]->setText(g_multiPlayerWindow->m_playerName->getText());
    setFocus(m_edit[0]->m_id);
    for (j = 0; j < 8; j++)
        m_edit[j]->setAutoDraw(1);
    widget* w = getWidget(OKAY_ID);
    w->setHelpText(g_mpHelp[2].m_text, NULL, false);
    w->enable(0);
    w = getWidget(BACK_ID);
    w->setHelpText(g_mpHelp[3].m_text, NULL, false);
}

VA(0x005123d0, 0x4E)
DC_ADDRESS(0x102c28, 0x44)
MAC_ADDRESS(0x21cc6c, 0x78)
CHotSeatDlg::~CHotSeatDlg()
{
    deleteWidgets();
}

VA(0x00512420, 0x4D)
DC_ADDRESS(0x102c6c, 0x5c)
MAC_ADDRESS(0x21cce4, 0x10c)
int CHotSeatDlg::onWidgetDeselect(int id, bool& exitFlag)
{
    switch (id) {
    case OKAY_ID:
        if (onOK()) {
            exitFlag = true;
            g_windowManager->m_dialogReturn = DIALOG_RETURN_OK;
        }
        break;

    case BACK_ID:
        exitFlag = true;
        g_windowManager->m_dialogReturn = DIALOG_RETURN_CANCEL;
        return 1;
    }

    return 0;
}

VA(0x00512470, 0xB2)
DC_ADDRESS(0x102d88, 0x94)
unsigned char CHotSeatDlg::onOK()
{
    g_hotSeatMan = new CHotSeatMan;

    for (int i = 0; i < 8; ++i) {
        if (strlen(m_edit[i]->getText()))
            g_hotSeatMan->addPlayer(m_edit[i]->getText());
    }

    return 1;
}

VA(0x00512530, 0x4)
DC_ADDRESS(0x102e1c, 0x6)
MAC_ADDRESS(0x21cdfc, 0x8)
textWidget* CHotSeatDlg::getRolloverWidget()
{
    return m_rollover;
}

VA_COMPGEN(0x00512540, 0x21, SCALAR_DELETING_DTOR, CHotSeatDlg)

// E:\gamedcs\array.h:51. DC emits this CDPlaySession specialization from
// dxplay.obj, while Complete's selected COMDAT physically occupies the
// multiplayerwindow.obj band and is called by OnSearch. The active template
// definition remains in multiplayerwindow.h.
#if 0  // @carcass: claim-only - definition lives in multiplayerwindow.h

VA(0x00512570, 0x53)  // exact selected COMDAT
void CAutoArray<CDPlaySession>::destroy(unsigned char deleteData)
{
    // @stub
}
#endif  // @carcass

// E:\gamedcs\array.h:113,127. These selected CAutoArray<CDPlaySession>
// COMDATs physically occupy multiplayerwindow.obj and DC records the same
// specialization in this module. Their active definitions remain in
// multiplayerwindow.h so the surrounding template instantiation keeps its
// source shape; these disabled declarators only assign the retail homes.
#if 0  // @carcass: claim-only - definitions live in multiplayerwindow.h

VA(0x005125d0, 0x3A)  // exact selected COMDAT
unsigned char CAutoArray<CDPlaySession>::deleteElement(unsigned long elementNbr)
{
    // @stub
}

VA(0x00512610, 0x5B)  // exact selected COMDAT
unsigned char CAutoArray<CDPlaySession>::insert(
    unsigned long nextElementNbr, CDPlaySession* element)
{
    // @stub
}
#endif  // @carcass

VA_COMPGEN(0x00512670, 0x6C, SCALAR_DELETING_DTOR, CAutoArray)
