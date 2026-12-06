#include "text.h"

#include "combatwindow.h"

#include "bitmap16.h"
#include "border.h"
#include "cmbtmgr.h"
#include "combatcontrolsubwindow.h"
#include "combatwindowchatedit.h"
#include "font.h"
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

// The constructor publishes itself here for the chat edit callbacks and the
// destructor clears the slot.
static TCombatWindow* g_combatWindow;

void CheckCombatCheatCode(std::string& chatString)
{
    static const char bluePillCode[] = "ajpoyhrcvyy";
    static const char redPillCode[] = "ajperqcvyy";
    static const char allSpellsCode[] = "ajpgurervfabfcbba";
    hero* currentHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    bool recognized = false;
    TCheatCode code(chatString.c_str());

    if (code.compare(bluePillCode)) {
        recognized = true;
        gpCombatManager->cheatKillSide(gpCombatManager->currControl);
    } else if (code.compare(redPillCode)) {
        recognized = true;
        gpCombatManager->cheatKillSide(1 - gpCombatManager->currControl);
    } else if (code.compare(allSpellsCode)
               && currentHero) {
        recognized = true;
        currentHero->mana = 999;
        if (!currentHero->IsWieldingArtifact(eArtifactSpellbook)) {
            currentHero->GiveArtifact(type_artifact(eArtifactSpellbook), 1, true);
        }
        for (int spell = 0; spell < kNumSpells; spell++) {
            currentHero->AddSpell(spell);
        }
    }

    if (recognized) {
        chatString = GameText->GetText(GENERAL_TEXT_CHEATER);
        markGameAsCheated();
    }
}

CCombatChatEdit::CCombatChatEdit(
    int textWidgetX, int textWidgetY, int w, int h, int textSize, char* text, char* fontName,
    font::TColor color, font::EJustify justification, char* backgroundIcon,
    int backgroundFrame, int textWidgetId, int textWidgetStyle, int iReadType, int insetX,
    int insetY)
    : CGameChatEdit(textWidgetX, textWidgetY, w, h, textSize, text, fontName, color, justification,
                backgroundIcon, backgroundFrame, textWidgetId, textWidgetStyle, iReadType,
                insetX, insetY)
{
}

TCombatWindow::TCombatWindow(bool do_placement)
    : heroWindow(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT,
                 BACKDROP)
{
    g_combatWindow = this;
    m_chatWidget = NULL;
    m_chatEdit = NULL;

    Widgets.reserve(3);
    Widgets.push_back(new border(0, 0, WINDOW_SCREEN_WIDTH, 556, 0, 1));

    m_chatWidget = new textWidget(
        75, 100, 520, 440, NULL,
        "medfont.fnt",
        font::CHAT, 1, font::BOTTOM_JUSTIFIED, 0, 8);
    m_chatEdit = new CCombatChatEdit(
        214, 563, 400, 32, 127,
        "",
        "smalfont.fnt",
        font::WHITE, font::LEFT_JUSTIFIED,
        "cRollovr.pcx",
        0, 2, 0x100, textEntryWidget::READ_TYPE_INSET, 3, 0);
    Widgets.push_back(m_chatEdit);
    Widgets.push_back(m_chatWidget);

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }

    if (do_placement) {
        m_controlSubWindow = new TCombatPlacementSubWindow(this);
        WidgetSetStatus(COMBAT_RIGHT_COMMAND_0_ID, widget::WIDGET_DIMMED);
        WidgetSetStatus(COMBAT_RIGHT_COMMAND_1_ID, widget::WIDGET_DIMMED);
        WidgetSetStatus(COMBAT_RIGHT_COMMAND_2_ID, widget::WIDGET_DIMMED);
    } else {
        m_controlSubWindow = new TCombatControlSubWindow(this);
    }

    m_heroSubWindows[0] = new TCombatHeroSubWindow(1, 135, 78, 202, this);
    m_heroSubWindows[1] = new TCombatHeroSubWindow(721, 135, 78, 202, this);
    m_creatureSubWindows[0] =
        new TCombatCreatureSubWindow(1, 267, 78, 288, this, 1);
    m_creatureSubWindows[1] =
        new TCombatCreatureSubWindow(721, 267, 78, 288, this, 1);
    m_creatureSubWindows[2] =
        new TCombatCreatureSubWindow(1, 429, 78, 126, this, 2);
    m_creatureSubWindows[3] =
        new TCombatCreatureSubWindow(721, 429, 78, 126, this, 2);

    m_combatMessageCount = 0;
    m_combatMessageStart = 0;
}

int CCombatChatEdit::OnKeyPress(message* msg)
{
    if (activated)
        return CChatEdit::OnKeyPress(msg);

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

void CCombatChatEdit::SendChat(const char* sChat, int toWho)
{
    std::string chatString(sChat);
    if (!gpGame->IsMultiplayer()) {
        CheckCombatCheatCode(chatString);
    }

    activated = false;
    ::SendChat(chatString.c_str(), toWho);
    parentWindow->SetFocus(-1);
    SetFocus(false);

    g_combatWindow->OnChatActivate(false);
}

int CCombatChatEdit::OnEscape(message msg)
{
    activated = false;
    parentWindow->SetFocus(-1);
    SetFocus(false);
    Draw();

    g_combatWindow->OnChatActivate(false);
    return 1;
}

void CCombatChatEdit::UpdateScreen()
{
    if (activated) {
        Draw();
        gpWindowManager->UpdateScreen(
            x + parentWindow->x, y + parentWindow->y, width, height);
    }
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

    delete m_heroSubWindows[0];
    delete m_heroSubWindows[1];
    delete m_creatureSubWindows[0];
    delete m_creatureSubWindows[1];
    delete m_creatureSubWindows[2];
    delete m_creatureSubWindows[3];

    g_combatWindow = NULL;
}

// The two scroll arrows deliberately share help row 5.
inline int TCombatWindow::convertID2HelpID(int id)
{
    if (id < 0)
        return -1;

    switch (id) {
    case COMBAT_LEFT_COMMAND_0_ID: return 0;
    case COMBAT_LEFT_COMMAND_1_ID: return 1;
    case COMBAT_LEFT_COMMAND_2_ID: return 2;
    case COMBAT_LEFT_COMMAND_3_ID: return 3;
    case COMBAT_ROLLOVER_ID: return 4;
    case COMBAT_LOG_SCROLL_UP_ID:
    case COMBAT_LOG_SCROLL_DOWN_ID: return 5;
    case COMBAT_RIGHT_COMMAND_0_ID: return 6;
    case COMBAT_RIGHT_COMMAND_1_ID: return 7;
    case COMBAT_RIGHT_COMMAND_2_ID: return 8;
    case COMBAT_PLACEMENT_COMMAND_0_ID: return 9;
    case COMBAT_PLACEMENT_COMMAND_1_ID: return 10;
    default: return -1;
    }
}

bool TCombatWindow::ProcessRightSelect(const message& msg)
{
    int helpID = convertID2HelpID(msg.codeY);
    if (helpID < 0)
        return false;

    const char* text = gCombatWindowHelp[helpID].RightClick;
    int width;
    int height;
    get_quickview_size(text, &width, &height);
    NormalDialog(text, NORMAL_DIALOG_POPUP, (WINDOW_SCREEN_WIDTH - width) / 2,
        (WINDOW_SCREEN_HEIGHT - height) / 2,
        -1, 0, -1, 0, -1, 0, -1, 0);
    return true;
}

inline void TCombatWindow::set_rollover(const char* new_text)
{
    if (m_controlSubWindow && !m_chatEdit->focus)
        m_controlSubWindow->set_rollover(new_text);
}

void TCombatWindow::handle_widget_hover(widget* current_widget)
{
    const char* newText = current_widget->get_help_text();
    if (m_combatMessageCount > 0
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
    if (m_combatMessageCount
        && GameTime::ElapsedSince(m_combatMessageTime) >= 3000) {
        m_combatMessageCount = 0;
        combat_message(
            "", false, false);
    }
}

void TCombatWindow::show_messages(long start)
{
    if (start < m_combatMessages.size()) {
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
}

void TCombatWindow::scroll_rollover(long delta)
{
    if (m_controlSubWindow) {
        long start = m_combatMessageStart;
        long last = m_combatMessages.size() - 2;
        start += delta;
        if (start > last)
            start = last;
        if (start < 0)
            start = 0;
        show_messages(start);
    }
}

int TCombatWindow::scroll_up(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        static_cast<TCombatWindow*>(msg.window)->scroll_rollover(-1);
        return 1;
    }
    return 0;
}

int TCombatWindow::scroll_down(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        static_cast<TCombatWindow*>(msg.window)->scroll_rollover(1);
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
        if (m_combatMessageCount > 0
                && GameTime::ElapsedSince(m_combatMessageTime) < 3000
                && !priority)
            return;
        set_rollover(new_text);
        return;
    }

    std::string cTemp(new_text);
    unsigned int split = cTemp.find('\n');
    m_combatMessageTime = GameTime::Get();
    m_combatMessageCount++;

    if (split == std::string::npos) {
        m_combatMessages.push_back(new std::string(cTemp));
    } else {
        cTemp[split] = ' ';
        if (smallFont->LineLength(
                cTemp.c_str(), m_controlSubWindow->m_rolloverWidget->width) < 2) {
            m_combatMessages.push_back(new std::string(cTemp));
        } else {
            m_combatMessageCount++;
            m_combatMessages.push_back(new std::string(cTemp.substr(0, split)));
            m_combatMessages.push_back(new std::string(
                cTemp.substr(split + 1, std::string::npos)));
        }
    }

    if (m_combatMessageCount > 2)
        m_combatMessageCount = 2;
    if (!m_controlSubWindow)
        return;
    show_messages(m_combatMessages.size() - m_combatMessageCount);
}

void TCombatWindow::EndPlacementPhase()
{
    if (m_controlSubWindow) {
        delete m_controlSubWindow;
        m_controlSubWindow = NULL;
    }
    m_controlSubWindow = new TCombatControlSubWindow(this);
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    gpWindowManager->UpdateScreen();
}

void TCombatWindow::DrawChatText(bool update)
{
    if (m_chatWidget) {
        chatMan.UpdateWidget(m_chatWidget, true, 20);
        m_chatWidget->Draw();
        if (update) {
            gpWindowManager->UpdateScreen(
                m_chatWidget->x, m_chatWidget->y,
                m_chatWidget->width, m_chatWidget->height);
        }
    }
}

void TCombatWindow::DrawChatEdit(bool update)
{
    if (m_chatEdit && m_chatEdit->focus) {
        m_chatEdit->Draw();
        if (update) {
            gpWindowManager->UpdateScreen(
                m_chatEdit->x, m_chatEdit->y,
                m_chatEdit->width, m_chatEdit->height);
        }
    }
}

void TCombatWindow::DrawWindow(bool update, int low, int high)
{
    heroWindow::DrawWindow(update, low, high);
    DrawChatEdit(update);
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
