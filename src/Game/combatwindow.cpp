#include "text.h"

#include "combatwindow.h"

#include "bitmap16.h"
#include "border.h"
#include "cmbtmgr.h"
#include "combatoptionswindow.h"
#include "combatcontrolsubwindow.h"
#include "font.h"
#include "customcampaign.h"
#include "game.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "remote.h"
#include "subwindow.h"
#include "terrain.h"
#include "textntry.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"
#include "netgame.h"
#include "screengeometry.h"

// The chat callbacks use this window while it is open.
static TCombatWindow* g_combatWindow = NULL;

// A recognized command replaces the outgoing text and marks the game.
void CheckCombatCheatCode(std::string& chatString)
{
    // Combat keeps its own copies of the encoded commands.
    static const char bluePillCode[] = "ajpoyhrcvyy";
    static const char redPillCode[] = "ajperqcvyy";
    static const char allSpellsCode[] = "ajpgurervfabfcbba";
    hero* currentHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    int spell;
    bool recognized = false;
    TCheatCode code(chatString.c_str());

    if (code.compare(bluePillCode)) {
        recognized = true;
        gpCombatManager->kill_side(gpCombatManager->currControl);
    } else if (code.compare(redPillCode)) {
        recognized = true;
        gpCombatManager->kill_side(opposite_combat_side(gpCombatManager->currControl));
    } else if (code.compare(allSpellsCode)
               && currentHero) {
        recognized = true;
        currentHero->mana = CHEAT_SPELL_POINTS;
        if (!currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
            currentHero->GiveArtifact(type_artifact(eArtifactSpellbook));
        }
        for (spell = 0; spell < kNumSpells; spell++) {
            currentHero->AddSpell(spell);
        }
    }

    if (recognized) {
        chatString = (*GameText)[GENERAL_TEXT_CHEATER];
        gpGame->bIsCheater = 1;
        if (gbInCampaign)
            gpGame->sCampaign.set_cheated(true);
    }
}

class CCombatChatEdit : public CGameChatEdit {
public:
    CCombatChatEdit(
        int textWidgetX, int textWidgetY,
        int textWidgetWidth, int textWidgetHeight,
        int textStringSize, const char* textString, const char* textFontName,
        int colorIndex, font::EJustify justification,
        const char* backgroundIconName, int backgroundFrame,
        int textWidgetId, int textWidgetStyle, int iReadType,
        int textInsetX, int textInsetY)
        : CGameChatEdit(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                        textStringSize, textString, textFontName, colorIndex,
                        justification, backgroundIconName, backgroundFrame,
                        textWidgetId, textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
    }

    virtual int OnKeyPress(message& msg)
    {
        if (activated)
            return CGameChatEdit::OnKeyPress(msg);

        if (GetCharPressed(msg) == KEYCODE_TAB) {
            g_combatWindow->OnChatActivate(true);
            activated = true;
            SetFocus(true);
            parentWindow->SetFocus(id);
            Draw();
            gpWindowManager->UpdateScreen(
                x + parentWindow->x, y + parentWindow->y, width, height);
            return 1;
        }
        return 0;
    }

    virtual void SendChat(const char* sChat, int toWho)
    {
        std::string chatString(sChat);
        if (!gpGame->IsMultiplayer()) {
            CheckCombatCheatCode(chatString);
        }

        activated = false;
        ::SendChat(chatString.c_str(), toWho);
        parentWindow->SetFocus(NO_WIDGET_ID);
        SetFocus(false);

        g_combatWindow->OnChatActivate(false);
    }

    virtual int OnEscape(message msg)
    {
        activated = false;
        parentWindow->SetFocus(NO_WIDGET_ID);
        SetFocus(false);
        Draw();

        g_combatWindow->OnChatActivate(false);
        return 1;
    }

    virtual void UpdateScreen()
    {
        if (activated) {
            Draw();
            gpWindowManager->UpdateScreen(
                parentWindow->x + x, parentWindow->y + y, width, height);
        }
    }
};

// On a larger screen the battle window is framed and casts a shadow over
// the darkened adventure map when there is room for frames, else the
// backdrop fills the space round it. A hot-seat battle always hides the
// map behind the backdrop. The screen behind is kept and put back when
// the battle ends.
static unsigned CombatWindowType()
{
    if (!gScreen.highResolutionLayout)
        return heroWindow::BACKDROP;
    if (iMPNetProtocol == MP_HOTSEAT) {
        return heroWindow::BACKDROP | heroWindow::SAVEBACK
            | heroWindow::SCREEN_BACKDROP | heroWindow::FRAMED;
    }
    if (gScreen.HasRoomForFrames()) {
        return heroWindow::BACKDROP | heroWindow::SAVEBACK
            | heroWindow::DIM_SCREEN | heroWindow::FRAMED
            | heroWindow::DROP_SHADOW;
    }
    return heroWindow::BACKDROP | heroWindow::SAVEBACK
        | heroWindow::SCREEN_BACKDROP;
}

// The status bar picture under the control bar of a taller battle
// window. It is 19 rows high; a band of its top rows fills the rest.
static const char kCombatStatusBarPicture[] = "TStatBar.pcx";
static const int kCombatStatusBarHeight = 19;

TCombatWindow::TCombatWindow(bool do_placement)
    : heroWindow(gScreen.battleX, gScreen.battleY, LAYOUT_WIDTH,
                 gScreen.battleHeight, CombatWindowType())
{
    g_combatWindow = this;
    m_chatWidget = NULL;
    m_chatEdit = NULL;

    Widgets.reserve(5);
    Widgets.push_back(new border(
        0, 0, LAYOUT_WIDTH, COMBAT_AREA_HEIGHT, COMBAT_FIELD_ID, widget::BORDER));
    // A taller window has a status line below the control bar. Its
    // background is the game's status bar; the line's text widget, with
    // the id COMBAT_STATUS_LINE_ID, belongs on top of it.
    const int statusHeight = height - LAYOUT_HEIGHT;
    if (statusHeight > 0) {
        const int bandHeight = statusHeight - kCombatStatusBarHeight;
        if (bandHeight > 0) {
            Widgets.push_back(new bitmapBorder(
                0, LAYOUT_HEIGHT, LAYOUT_WIDTH,
                min(bandHeight, kCombatStatusBarHeight),
                COMBAT_STATUS_BACKGROUND_ID, kCombatStatusBarPicture,
                widget::BITMAP_BORDER));
        }
        Widgets.push_back(new bitmapBorder(
            0, height - min(statusHeight, kCombatStatusBarHeight), LAYOUT_WIDTH,
            min(statusHeight, kCombatStatusBarHeight),
            COMBAT_STATUS_BACKGROUND_ID, kCombatStatusBarPicture,
            widget::BITMAP_BORDER));
    }

    m_chatWidget = new textWidget(
        75, 100, 520, 440, NULL,
        "medfont.fnt",
        font::CHAT, COMBAT_CHAT_TEXT_ID, font::BOTTOM_JUSTIFIED);
    m_chatEdit = new CCombatChatEdit(
        214, 563, 400, 32, CHAT_LINE_LIMIT,
        "",
        "smalfont.fnt",
        font::WHITE, font::LEFT_JUSTIFIED,
        "cRollovr.pcx",
        0, 2, widget::TEXT_ENTRY_WIDGET, textEntryWidget::READ_TYPE_INSET, 3, 0);
    Widgets.push_back(m_chatEdit);
    Widgets.push_back(m_chatWidget);

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }

    if (do_placement) {
        m_controlSubWindow = new TCombatPlacementSubWindow(this);
        WidgetSetStatus(COMBAT_CAST_SPELL_ID, widget::WIDGET_DIMMED);
        WidgetSetStatus(COMBAT_WAIT_ID, widget::WIDGET_DIMMED);
        WidgetSetStatus(COMBAT_DEFEND_ID, widget::WIDGET_DIMMED);
    } else {
        m_controlSubWindow = new TCombatControlSubWindow(this);
    }

    m_heroSubWindows[COMBAT_ATTACKER] =
        new TCombatHeroSubWindow(1, 135, 78, 202, this);
    m_heroSubWindows[COMBAT_DEFENDER] =
        new TCombatHeroSubWindow(721, 135, 78, 202, this);
    m_creatureSubWindows[VERBOSE_LEFT] =
        new TCombatCreatureSubWindow(
            1, 267, 78, 288, this, TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE);
    m_creatureSubWindows[VERBOSE_RIGHT] =
        new TCombatCreatureSubWindow(
            721, 267, 78, 288, this, TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE);
    m_creatureSubWindows[COMPACT_LEFT] =
        new TCombatCreatureSubWindow(
            1, 429, 78, 126, this, TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT);
    m_creatureSubWindows[COMPACT_RIGHT] =
        new TCombatCreatureSubWindow(
            721, 429, 78, 126, this, TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT);

    m_recentMessageLines = 0;
    m_combatMessageStart = 0;
}

void TCombatWindow::Close(bool update)
{
    if (m_controlSubWindow) {
        delete m_controlSubWindow;
        m_controlSubWindow = NULL;
    }
    heroWindow::Close(update);
}

TCombatWindow::~TCombatWindow()
{
    if (m_controlSubWindow)
        delete m_controlSubWindow;

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it)
        delete *it;

    for (unsigned int i = 0; i < m_combatMessages.size(); ++i)
        delete m_combatMessages[i];

    delete m_heroSubWindows[COMBAT_ATTACKER];
    delete m_heroSubWindows[COMBAT_DEFENDER];
    delete m_creatureSubWindows[VERBOSE_LEFT];
    delete m_creatureSubWindows[VERBOSE_RIGHT];
    delete m_creatureSubWindows[COMPACT_LEFT];
    delete m_creatureSubWindows[COMPACT_RIGHT];

    g_combatWindow = NULL;
}

// Both scroll arrows share help row 5.
int TCombatWindow::convertID2HelpID(int id)
{
    if (id < 0)
        return -1;

    int helpID;
    switch (id) {
    case COMBAT_SURRENDER_ID:
        helpID = COMBAT_HELP_SURRENDER;
        break;
    case COMBAT_RETREAT_ID:
        helpID = COMBAT_HELP_RETREAT;
        break;
    case COMBAT_OPTIONS_ID:
        helpID = COMBAT_HELP_OPTIONS;
        break;
    case COMBAT_AUTO_COMBAT_ID:
        helpID = COMBAT_HELP_AUTO_COMBAT;
        break;
    case COMBAT_ROLLOVER_ID:
        helpID = COMBAT_HELP_ROLLOVER;
        break;
    case COMBAT_LOG_SCROLL_UP_ID:
        helpID = COMBAT_HELP_LOG_SCROLL;
        break;
    case COMBAT_LOG_SCROLL_DOWN_ID:
        helpID = COMBAT_HELP_LOG_SCROLL;
        break;
    case COMBAT_CAST_SPELL_ID:
        helpID = COMBAT_HELP_CAST_SPELL;
        break;
    case COMBAT_WAIT_ID:
        helpID = COMBAT_HELP_WAIT;
        break;
    case COMBAT_DEFEND_ID:
        helpID = COMBAT_HELP_DEFEND;
        break;
    case COMBAT_PLACEMENT_NEXT_ID:
        helpID = COMBAT_HELP_PLACEMENT_NEXT;
        break;
    case COMBAT_END_PLACEMENT_ID:
        helpID = COMBAT_HELP_END_PLACEMENT;
        break;
    default:
        helpID = -1;
        break;
    }
    return helpID;
}

bool TCombatWindow::ProcessRightSelect(const message& msg)
{
    int helpID = convertID2HelpID(msg.codeY);
    if (helpID < 0)
        return false;

    int width;
    int height;
    const char* text = gCombatWindowHelp[helpID].RightClick;
    get_quickview_size(text, &width, &height);
    int x = (gScreen.width - width) / 2;
    int y = (gScreen.height - height) / 2;
    NormalDialog(text, NORMAL_DIALOG_POPUP, x, y);
    return true;
}

const int g_visibleLogLines = 2;
const int g_messageHoldMs = 3000;

// Keep the combat log hidden while the chat field has focus.
void TCombatWindow::set_rollover(const char* new_text)
{
    if (!m_controlSubWindow)
        return;
    if (m_chatEdit->focus)
        return;
    m_controlSubWindow->set_rollover(new_text);
}

void TCombatWindow::handle_widget_hover(widget* current_widget)
{
    const char* newText = current_widget->get_help_text();
    if (m_recentMessageLines > 0
        && (!newText || current_widget->id == COMBAT_LOG_SCROLL_UP_ID
            || current_widget->id == COMBAT_LOG_SCROLL_DOWN_ID))
        return;

    if (!newText)
        set_rollover("");
    else
        set_rollover(newText);
}

void TCombatWindow::ClearCombatMessages()
{
    if (!m_recentMessageLines)
        return;
    if (GameTime::ElapsedSince(m_combatMessageTime) < g_messageHoldMs)
        return;
    m_recentMessageLines = 0;
    combat_message(
        "", false, false);
}

void TCombatWindow::show_messages(long start)
{
    if (start >= m_combatMessages.size())
        return;
    std::string result;
    m_combatMessageStart = start;
    result = *m_combatMessages[start];
    if (start + 1 < m_combatMessages.size()) {
        result += '\n';
        result += *m_combatMessages[start + 1];
    }
    if (m_controlSubWindow)
        m_controlSubWindow->set_rollover_buttons(
            start, m_combatMessages.size());
    set_rollover(result.c_str());
    m_combatMessageTime = GameTime::Get();
}

void TCombatWindow::scroll_rollover(long delta)
{
    if (!m_controlSubWindow)
        return;
    long start = m_combatMessageStart;
    long last = m_combatMessages.size() - g_visibleLogLines;
    start += delta;
    if (start > last)
        start = last;
    if (start < 0)
        start = 0;
    show_messages(start);
}

int TCombatWindow::scroll_up(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TCombatWindow* window = static_cast<TCombatWindow*>(msg.window);
        window->scroll_rollover(-1);
        return 1;
    }
    return 0;
}

int TCombatWindow::scroll_down(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TCombatWindow* window = static_cast<TCombatWindow*>(msg.window);
        window->scroll_rollover(1);
        return 1;
    }
    return 0;
}

void TCombatWindow::combat_message(const char* new_text,
                                   bool keep, bool priority)
{
    if (gpCombatManager->IsQuickCombat())
        return;
    if (!m_controlSubWindow->m_rolloverWidget)
        return;
    if (!gpCombatManager->bCombatShowIt)
        return;
    if (gpCombatManager->bBattleOver)
        return;

    if (!keep) {
        if (m_recentMessageLines > 0
                && GameTime::ElapsedSince(m_combatMessageTime) < g_messageHoldMs
                && !priority)
            return;
        set_rollover(new_text);
        return;
    }

    std::string cTemp(new_text);
    unsigned int split = cTemp.find('\n');
    m_combatMessageTime = GameTime::Get();
    m_recentMessageLines++;

    if (split == std::string::npos) {
        m_combatMessages.push_back(new std::string(cTemp));
    } else {
        cTemp[split] = ' ';
        if (smallFont->LineLength(
                cTemp.c_str(), m_controlSubWindow->m_rolloverWidget->width) < 2) {
            m_combatMessages.push_back(new std::string(cTemp));
        } else {
            m_recentMessageLines++;
            m_combatMessages.push_back(new std::string(cTemp.substr(0, split)));
            m_combatMessages.push_back(new std::string(
                cTemp.substr(split + 1, std::string::npos)));
        }
    }

    if (m_recentMessageLines > g_visibleLogLines)
        m_recentMessageLines = g_visibleLogLines;
    if (!m_controlSubWindow)
        return;
    show_messages(m_combatMessages.size() - m_recentMessageLines);
}

void TCombatWindow::EndPlacementPhase()
{
    if (m_controlSubWindow) {
        delete m_controlSubWindow;
        m_controlSubWindow = NULL;
    }
    m_controlSubWindow = new TCombatControlSubWindow(this);
    DrawWindow(true);
    gpWindowManager->UpdateScreen();
}

void TCombatWindow::DrawChatText(bool update)
{
    if (!m_chatWidget)
        return;
    chatMan.UpdateWidget(m_chatWidget, true, 20);
    m_chatWidget->Draw();
    if (update) {
        gpWindowManager->UpdateScreen(
            x + m_chatWidget->x, y + m_chatWidget->y,
            m_chatWidget->width, m_chatWidget->height);
    }
}

void TCombatWindow::DrawChatEdit(bool update)
{
    if (!m_chatEdit)
        return;
    if (m_chatEdit->focus) {
        m_chatEdit->Draw();
        if (update) {
            gpWindowManager->UpdateScreen(
                x + m_chatEdit->x, y + m_chatEdit->y,
                m_chatEdit->width, m_chatEdit->height);
        }
    }
}

void TCombatWindow::OnChatActivate(bool active)
{
    if (!active) {
        if (m_controlSubWindow) {
            if (m_controlSubWindow->m_rolloverWidget) {
                m_controlSubWindow->m_rolloverWidget->show();
            }
            m_controlSubWindow->Draw(true,
                heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        }
    } else {
        if (m_controlSubWindow && m_controlSubWindow->m_rolloverWidget) {
            m_controlSubWindow->m_rolloverWidget->hide();
        }
    }
}

void TCombatWindow::DrawWindow(bool update, int low, int high)
{
    heroWindow::DrawWindow(update, low, high);
    DrawChatEdit(update);
}
