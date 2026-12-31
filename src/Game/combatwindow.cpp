#include "era.h"
#include "era_attack_choice.h"
#include "era_repairs.h"
#include "text.h"
#include "era_battle_bars.h"
#include "era_rounds.h"

#include "combatwindow.h"

#include <algorithm>

#include "bitmap16.h"
#include "bitmap816.h"
#include "button.h"
#include "dialogbox.h"
#include "border.h"
#include "canvas.h"
#include "cmbtmgr.h"
#include "combatoptionswindow.h"
#include "combatcontrolsubwindow.h"
#include "font.h"
#include "customcampaign.h"
#include "game.h"
#include "hdoptions.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "remote.h"
#include "resourcemanager.h"
#include "screengeometry.h"
#include "subwindow.h"
#include "terrain.h"
#include "textntry.h"
#include "textresource.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "widget.h"
#include "winmgr.h"
#include "netgame.h"

// The chat callbacks use this window while it is open.
static TCombatWindow* g_combatWindow = NULL;

// A recognized command replaces the outgoing text and marks the game.
void CheckCombatCheatCode(std::string& chatString)
{
    if (!Era::cheatCodes())
        return;
    // Combat keeps its own copies of the encoded commands.
    static const char bluePillCode[] = "ajpoyhrcvyy";
    static const char redPillCode[] = "ajperqcvyy";
    static const char allSpellsCode[] = "ajpgurervfabfcbba";
    hero* currentHero =
        gpCombatManager->Heroes[gpCombatManager->currControl];
    i32 spell;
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
        i32 textWidgetX, i32 textWidgetY,
        i32 textWidgetWidth, i32 textWidgetHeight,
        i32 textStringSize, const char* textString, const char* textFontName,
        i32 colorIndex, font::EJustify justification,
        const char* backgroundIconName, i32 backgroundFrame,
        i32 textWidgetId, i32 textWidgetStyle, i32 iReadType,
        i32 textInsetX, i32 textInsetY)
        : CGameChatEdit(textWidgetX, textWidgetY, textWidgetWidth, textWidgetHeight,
                        textStringSize, textString, textFontName, colorIndex,
                        justification, backgroundIconName, backgroundFrame,
                        textWidgetId, textWidgetStyle, iReadType, textInsetX, textInsetY)
    {
    }

    virtual i32 OnKeyPress(message& msg)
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

    virtual void SendChat(const char* sChat, i32 toWho)
    {
        std::string chatString(sChat);
        CheckCombatCheatCode(chatString);

        activated = false;
        ::SendChat(chatString.c_str(), toWho);
        parentWindow->SetFocus(NO_WIDGET_ID);
        SetFocus(false);

        g_combatWindow->OnChatActivate(false);
    }

    virtual i32 OnEscape(message msg)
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
static u32 CombatWindowType()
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

namespace {
// One of the HD edition's pictures is in its data folder (the .pcx, or the
// .bmp standing for it).
bool HasHDPicture(const char* name)
{
    std::string bmpName = name;
    const u32 extensionLength = 3;
    bmpName.replace(bmpName.size() - extensionLength, extensionLength, "bmp");
    return ResourceManager::FindOverrideFile(name)
        || ResourceManager::FindOverrideFile(bmpName.c_str());
}

// The HD panels need their bars; without them the game's own bar is used.
bool HasPanelPictures(const char* controlBar, const char* placementBar)
{
    return HasHDPicture(controlBar) && HasHDPicture(placementBar);
}

// The hero and creature panels. On the battlefield they stand at its left
// and right edges. Beside the battle window they stand a gap away from it,
// the hero panels at its top and the creature panels a little lower than
// on the battlefield.
enum ESidePanelLayout {
    SIDE_PANEL_EDGE = 1,
    SIDE_PANEL_GAP = 6,
    HERO_PANEL_Y = 135,
    HERO_PANEL_BESIDE_Y = -4,
    VERBOSE_PANEL_Y = 267,
    COMPACT_PANEL_Y = 429,
    CREATURE_PANEL_BESIDE_DROP = 4
};

// A screen wide enough for a panel on each side of the battle window
// has the HD edition put the hero and creature panels there, at the
// top and beside the window, kept on the screen. ERA's bars (S, Q) come
// between the window and the panels (era_battle_bars.h).
//
//   +---+   +------------------------------+   +---+
//   | H | S |          battlefield         | Q | H |
//   |   | S |                              | Q |   |
//   | C | S |                              | Q | C |
//   +---+   +------------------------------+   +---+
struct TSidePanelPlaces {
    i32 left;
    i32 right;
    i32 heroY;
    // How much lower the creature panels stand than on the battlefield.
    i32 drop;
};

TSidePanelPlaces SidePanelPlaces()
{
    const bool beside = TCombatWindow::HeroPanelsBeside();
    const i32 panelWidth = TCombatHeroSubWindow::PANEL_WIDTH;
    const i32 rightEdge = LAYOUT_WIDTH - SIDE_PANEL_EDGE;
    TSidePanelPlaces places = {
        SIDE_PANEL_EDGE, rightEdge - panelWidth, HERO_PANEL_Y, 0
    };
    if (beside) {
        places.left = SIDE_PANEL_EDGE - (panelWidth + SIDE_PANEL_GAP);
        places.right = rightEdge + SIDE_PANEL_GAP;
        places.heroY = max(-gScreen.battleY, i32(HERO_PANEL_BESIDE_Y));
        places.drop = CREATURE_PANEL_BESIDE_DROP;
    }
    Era::battleInfoPositions(places.left, places.right);
    places.left = max(places.left, -gScreen.battleX);
    places.right = min(places.right, LAYOUT_WIDTH - panelWidth + gScreen.battleX);
    return places;
}
}

ECombatPanelLayout TCombatWindow::ChooseLayout()
{
    if (!gHDOptions.active)
        return COMBAT_PANEL_ORIGINAL;
    if (HDCombatScreenExtensions(gScreen.height) & HD_COMBAT_QUEUE) {
        if (gHDOptions.battleQueue && HasPanelPictures("hdq_cbar.pcx", "hdq_copl.pcx"))
            return COMBAT_PANEL_QUEUE;
        if (HasPanelPictures("hd3_cbar.pcx", "hd3_copl.pcx"))
            return COMBAT_PANEL_STATUS_LINE;
    }
    if (kHDFixCosmetic && HasPanelPictures("hd_cbar.pcx", "hd_copla.pcx"))
        return COMBAT_PANEL_TIDY;
    return COMBAT_PANEL_ORIGINAL;
}

// Set before the battle opens. The status line's window stands 11 pixels
// above the centred canvas; the queue's taller window is centred.
void TCombatWindow::PlaceBattleWindow(ECombatPanelLayout layout)
{
    gScreen.battleHeight = WindowHeight(layout);
    if (layout == COMBAT_PANEL_QUEUE)
        gScreen.battleY = (gScreen.height - kHDFullExtensionsHeight) / 2
            + (kHDFullExtensionsHeight - (COMBAT_AREA_HEIGHT + QUEUE_PANEL_HEIGHT)) / 2;
    else if (layout == COMBAT_PANEL_STATUS_LINE)
        gScreen.battleY = gScreen.originY
            - (COMBAT_AREA_HEIGHT + STATUS_LINE_PANEL_HEIGHT - LAYOUT_HEIGHT) / 2;
    else
        gScreen.battleY = gScreen.originY;
}

i32 TCombatWindow::WindowHeight(ECombatPanelLayout layout)
{
    return COMBAT_AREA_HEIGHT + CombatPanelHeight(layout);
}

TCombatWindow::TCombatWindow(bool do_placement)
    : heroWindow(gScreen.battleX, gScreen.battleY, LAYOUT_WIDTH,
                 gScreen.battleHeight, CombatWindowType()),
      m_layout(ChooseLayout()),
      m_hadPlacement(do_placement),
      m_queueHovered(false),
      m_statusLine(NULL),
      m_messageArea(NULL)
{
    g_combatWindow = this;
    m_chatWidget = NULL;
    m_chatEdit = NULL;

    Widgets.reserve(5);
    Widgets.push_back(new border(
        0, 0, LAYOUT_WIDTH, COMBAT_AREA_HEIGHT, COMBAT_FIELD_ID, widget::BORDER));

    m_chatWidget = new textWidget(
        75, 100, 520, 440, NULL,
        "medfont.fnt",
        font::CHAT, COMBAT_CHAT_TEXT_ID, font::BOTTOM_JUSTIFIED);
    // PlaceChatEdit gives it its place in the panel's layout.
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
    PlaceChatEdit();

    if (do_placement) {
        m_controlSubWindow = new TCombatPlacementSubWindow(this, m_layout);
        WidgetSetStatus(COMBAT_CAST_SPELL_ID, widget::WIDGET_DIMMED);
        WidgetSetStatus(COMBAT_WAIT_ID, widget::WIDGET_DIMMED);
        WidgetSetStatus(COMBAT_DEFEND_ID, widget::WIDGET_DIMMED);
    } else {
        m_controlSubWindow = new TCombatControlSubWindow(this, m_layout);
    }
    // After the panel, so that its message area takes the clicks there.
    PlaceStatusLine();

    const TSidePanelPlaces places = SidePanelPlaces();
    const i32 panelWidth = TCombatHeroSubWindow::PANEL_WIDTH;
    m_heroSubWindows[COMBAT_ATTACKER] =
        new TCombatHeroSubWindow(places.left, places.heroY, panelWidth,
                                 TCombatHeroSubWindow::PANEL_HEIGHT, this);
    m_heroSubWindows[COMBAT_DEFENDER] =
        new TCombatHeroSubWindow(places.right, places.heroY, panelWidth,
                                 TCombatHeroSubWindow::PANEL_HEIGHT, this,
                                 HeroPanelsBeside() && HasHDPicture("CHrPo2.pcx")
                                     ? "CHrPo2.pcx" : "CHrPop.pcx");
    createCreaturePanels();

    m_recentMessageLines = 0;
    m_combatMessageStart = 0;
}

void TCombatWindow::createCreaturePanels()
{
    const TSidePanelPlaces places = SidePanelPlaces();
    const i32 panelWidth = TCombatHeroSubWindow::PANEL_WIDTH;
    m_creatureSubWindows[VERBOSE_LEFT] =
        new TCombatCreatureSubWindow(
            places.left, VERBOSE_PANEL_Y + places.drop, panelWidth,
            TCombatCreatureSubWindow::VERBOSE_PANEL_HEIGHT, this,
            TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE);
    m_creatureSubWindows[VERBOSE_RIGHT] =
        new TCombatCreatureSubWindow(
            places.right, VERBOSE_PANEL_Y + places.drop, panelWidth,
            TCombatCreatureSubWindow::VERBOSE_PANEL_HEIGHT, this,
            TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE);
    m_creatureSubWindows[COMPACT_LEFT] =
        new TCombatCreatureSubWindow(
            places.left, COMPACT_PANEL_Y + places.drop, panelWidth,
            TCombatCreatureSubWindow::COMPACT_PANEL_HEIGHT, this,
            TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT);
    m_creatureSubWindows[COMPACT_RIGHT] =
        new TCombatCreatureSubWindow(
            places.right, COMPACT_PANEL_Y + places.drop, panelWidth,
            TCombatCreatureSubWindow::COMPACT_PANEL_HEIGHT, this,
            TCombatOptionsWindow::CREATURE_INFO_LEVEL_COMPACT);
}

void TCombatWindow::resetCreaturePanels()
{
    for (i32 i = CREATURE_PANEL_COUNT; i > 0; --i) {
        TCombatCreatureSubWindow* panel = m_creatureSubWindows[i - 1];
        panel->detach();
        delete panel;
    }
    createCreaturePanels();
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

    for (u32 i = 0; i < m_combatMessages.size(); ++i)
        delete m_combatMessages[i];

    delete m_heroSubWindows[COMBAT_ATTACKER];
    delete m_heroSubWindows[COMBAT_DEFENDER];
    delete m_creatureSubWindows[VERBOSE_LEFT];
    delete m_creatureSubWindows[VERBOSE_RIGHT];
    delete m_creatureSubWindows[COMPACT_LEFT];
    delete m_creatureSubWindows[COMPACT_RIGHT];

    delete m_statusLine;
    delete m_messageArea;
    g_combatWindow = NULL;
}

// Both scroll arrows share help row 5.
i32 TCombatWindow::convertID2HelpID(i32 id)
{
    if (id < 0)
        return -1;

    i32 helpID;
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
    case TCombatControlSubWindow::COMBAT_LOG_AREA_ID:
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
    // At 0x47265C WoG calls ChooseMonAttack. GEM's ChooseAttack restores
    // the branch to help row 8 without changing the rollover or hotkeys.
    if (msg.codeY == COMBAT_DEFEND_ID && Era::plugins() && !Era::attackButton()) {
        Era::chooseAttackOrder(*gpCombatManager);
        return true;
    }
    i32 helpID = convertID2HelpID(msg.codeY);
    if (helpID < 0 && msg.codeY != COMBAT_ATTACK_CHOICE_ID)
        return false;

    i32 width;
    i32 height;
    const char* text = helpID < 0 ? Era::attackChoiceText(true) : gCombatWindowHelp[helpID].RightClick;
    get_quickview_size(text, &width, &height);
    i32 x = (gScreen.width - width) / 2;
    i32 y = (gScreen.height - height) / 2;
    NormalDialog(text, NORMAL_DIALOG_POPUP, x, y);
    return true;
}

const i32 g_visibleLogLines = 2;
const i32 g_messageHoldMs = 3000;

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

    // The HD layouts put the help on the status line. Without help it
    // repeats the last logged message.
    if (m_statusLine) {
        if (newText && *newText)
            SetStatusText(newText);
        else
            SetStatusText(m_combatLog.empty() ? "" : m_combatLog.back().c_str());
        return;
    }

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

void TCombatWindow::show_messages(i32 start)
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

void TCombatWindow::scroll_rollover(i32 delta)
{
    if (!m_controlSubWindow)
        return;
    i32 start = m_combatMessageStart;
    i32 last = m_combatMessages.size() - g_visibleLogLines;
    start += delta;
    if (start > last)
        start = last;
    if (start < 0)
        start = 0;
    show_messages(start);
}

i32 TCombatWindow::scroll_up(message& msg)
{
    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        TCombatWindow* window = static_cast<TCombatWindow*>(msg.window);
        window->scroll_rollover(-1);
        return 1;
    }
    return 0;
}

i32 TCombatWindow::scroll_down(message& msg)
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
    // A quick battle has no window: the battle calls this through its
    // empty window pointer, so nothing here may be read before this test.
    if (gpCombatManager->IsQuickCombat())
        return;

    // The HD layouts show passing messages on the status line at once,
    // and keep each logged message on one line for the log window; with
    // the queue, the status line shows it too.
    if (m_statusLine) {
        if (!keep) {
            SetStatusText(new_text);
            return;
        }
        if (!new_text || !*new_text)
            return;
        std::string line(new_text);
        std::replace(line.begin(), line.end(), '\n', ' ');
        m_combatLog.push_back(line);
        if (m_layout == COMBAT_PANEL_QUEUE)
            SetStatusText(line.c_str());
    }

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
    size_t split = cTemp.find('\n');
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
    m_controlSubWindow = new TCombatControlSubWindow(this, m_layout);
    PlaceStatusLine();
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

// In the queue layout the chat line covers the status line, and the queue
// is hidden while the player types.
void TCombatWindow::OnChatActivate(bool active)
{
    const bool queueLayout = m_layout == COMBAT_PANEL_QUEUE;
    TCombatControlSubWindow* panel = queueLayout && !gpCombatManager->InPlacementPhase
        ? static_cast<TCombatControlSubWindow*>(m_controlSubWindow) : NULL;
    if (!active) {
        if (queueLayout && m_statusLine)
            m_statusLine->show();
        for (u32 cell = 0; panel && cell < panel->m_queueCells.size(); cell++)
            panel->m_queueCells[cell]->show();
        if (m_controlSubWindow) {
            if (m_controlSubWindow->m_rolloverWidget && !queueLayout) {
                m_controlSubWindow->m_rolloverWidget->show();
            }
            m_controlSubWindow->Draw(true,
                heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        }
        if (queueLayout && m_statusLine)
            SetStatusText("");
    } else {
        if (queueLayout && m_statusLine)
            m_statusLine->hide();
        for (u32 cell = 0; panel && cell < panel->m_queueCells.size(); cell++)
            panel->m_queueCells[cell]->hide();
        if (panel)
            m_controlSubWindow->Draw(true,
                heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        if (m_controlSubWindow && m_controlSubWindow->m_rolloverWidget) {
            m_controlSubWindow->m_rolloverWidget->hide();
            // The chat's field is six pixels narrower than the log. Retail
            // bug: the original leaves the end of the log beside it.
            m_controlSubWindow->Draw(true,
                heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        }
    }
}

// The 44-pixel panels: none. Status line layout: across the panel's foot,
// under the two-line message area. Queue layout: in the panel, under the
// queue, where the panel's own message area (hidden) also sits.
//
// Over the message area lies a button that opens the combat log. It is
// left out of the tactics phase, whose buttons stand in the area's place,
// except in the queue layout, where the status line has room of its own.
void TCombatWindow::PlaceStatusLine()
{
    if (m_statusLine) {
        RemoveWidget(m_statusLine);
        delete m_statusLine;
        m_statusLine = NULL;
    }
    if (m_messageArea) {
        RemoveWidget(m_messageArea);
        delete m_messageArea;
        m_messageArea = NULL;
    }
    if (m_layout == COMBAT_PANEL_STATUS_LINE)
        m_statusLine = new bitmapBackedTextWidget(
            FRAMED_SCREEN_STATUS_X, LAYOUT_HEIGHT, FRAMED_SCREEN_STATUS_WIDTH,
            STATUS_BAR_HEIGHT, "", "smalfont.fnt", "hd_tstat.pcx", font::PRIMARY,
            COMBAT_STATUS_LINE_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
            widget::TEXT_WIDGET);
    else if (m_layout == COMBAT_PANEL_QUEUE)
        m_statusLine = new bitmapBackedTextWidget(
            QUEUE_STATUS_X, COMBAT_AREA_HEIGHT + QUEUE_STATUS_Y, QUEUE_STATUS_WIDTH,
            QUEUE_STATUS_HEIGHT, "", "smalfont.fnt", "hdq_bsta.pcx", font::PRIMARY,
            COMBAT_STATUS_LINE_ID, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED,
            widget::TEXT_WIDGET);
    if (m_layout == COMBAT_PANEL_QUEUE) {
        m_messageArea = new border(QUEUE_STATUS_X, COMBAT_AREA_HEIGHT + QUEUE_STATUS_Y,
                                   QUEUE_STATUS_WIDTH, QUEUE_STATUS_HEIGHT,
                                   TCombatControlSubWindow::COMBAT_LOG_AREA_ID, widget::BORDER);
    } else if (HasCombatLog() && m_controlSubWindow && m_controlSubWindow->m_rolloverWidget) {
        const widget* messages = m_controlSubWindow->m_rolloverWidget;
        m_messageArea = new border(messages->x, messages->y, messages->width, messages->height,
                                   TCombatControlSubWindow::COMBAT_LOG_AREA_ID, widget::BORDER);
        m_messageArea->set_help_text(
            gCombatWindowHelp[COMBAT_HELP_ROLLOVER].Rollover,
            gCombatWindowHelp[COMBAT_HELP_ROLLOVER].RightClick, true);
    }
    // The last widget added takes the clicks where widgets overlap.
    if (m_statusLine)
        AddWidget(m_statusLine, APPEND_PRIORITY);
    if (m_messageArea)
        AddWidget(m_messageArea, APPEND_PRIORITY);
}

void TCombatWindow::SetStatusText(const char* text)
{
    if (!m_statusLine)
        return;
    m_statusLine->SetText(text ? text : "");
    if (m_statusLine->status & widget::WIDGET_DRAWN) {
        m_statusLine->Draw();
        m_statusLine->force_update();
    }
}

bool TCombatWindow::HasCombatLog() const
{
    return m_statusLine != NULL || (gHDOptions.active && gHDOptions.hiRezCore);
}

bool TCombatWindow::WheelScrollsMessages() const
{
    return gHDOptions.active && gHDOptions.hiRezCore
        && !(HDCombatScreenExtensions(gScreen.height) & HD_COMBAT_QUEUE);
}

namespace {
// The log window's scroller, from the window's opening to its first
// message.
type_text_scroller* g_combatLogScroller = NULL;

i32 CombatLogHandler(message& msg)
{
    if (g_combatLogScroller) {
        // The lines follow the bar to the end. A text that fits has hidden
        // its bar; here the bar stays in sight, dimmed.
        slider* bar = g_combatLogScroller->m_textSlider;
        g_combatLogScroller = NULL;
        bar->show();
        bar->on_state_change();
    }
    if (msg.id == MESSAGE_WIDGET && msg.codeX == widget::WIDGET_DESELECT
        && msg.codeY == DIALOG_RETURN_CANCEL) {
        gpWindowManager->dialogReturn = msg.codeY;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
}

// Every message of the battle, newest last, in a 640 x 464 window in the
// player's colours. The 44-pixel panels show the lines the panel itself
// has shown.
//
//    32,32 +-----------------------------+---+ CombaLog.pcx 576 x 355
//          | the messages, scrolled to   | ^ |
//          | the end                     | # | the bar, dimmed when all
//          |                             | v | the messages fit
//          +-----------------------------+---+
//                    [ cancel ]  287,402
void TCombatWindow::ShowCombatLog()
{
    if (!HasCombatLog())
        return;
    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);

    std::string text;
    if (m_statusLine) {
        for (u32 i = 0; i < m_combatLog.size(); i++) {
            text += m_combatLog[i];
            text += '\n';
        }
    } else {
        for (u32 line = 0; line < m_combatMessages.size(); line++) {
            text += *m_combatMessages[line];
            text += '\n';
        }
    }

    const i32 width = 640;
    const i32 height = 464;
    const i32 pictureMargin = 32;
    const i32 closeX = (width - DIALOG_BUTTON_WIDTH) / 2;
    const i32 closeY = 403;
    // The game's dialog box would round the height up to 512.
    TDialogBox log(heroWindow::SAVEBACK | heroWindow::DROP_SHADOW);
    log.x = CenteredPopupX(width);
    log.y = CenteredPopupY(height);
    log.width = width;
    log.height = height;
    AddDialogBoxFrame(log, POPUP_FRAME_FIRST_ID, gpGame->GetLocalPlayerGamePos());

    std::vector<widget*> widgets;
    widgets.push_back(new bitmapBorder(pictureMargin, pictureMargin, width - 2 * pictureMargin,
                                       355, NO_WIDGET_ID, "CombaLog.pcx",
                                       widget::BITMAP_BORDER));
    type_text_scroller* scroller = new type_text_scroller(
        text.c_str(), 38, 34, 567, 350, "medfont.fnt", font::PRIMARY, slider::BROWN);
    widgets.push_back(scroller);
    widgets.push_back(new bitmapBorder(closeX - 1, closeY - 1, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT,
                                       NO_WIDGET_ID, "Box64x30.pcx",
                                       widget::BITMAP_BORDER));
    button* close = new button(closeX, closeY, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
                               DIALOG_RETURN_CANCEL, "iCancel.def", button::eButtonNormal,
                               button::eButtonSelected, false, KEYCODE_ENTER);
    close->set_hotkey(KEYCODE_ESCAPE);
    widgets.push_back(close);
    for (u32 added = 0; added < widgets.size(); added++)
        log.AddWidget(widgets[added], APPEND_PRIORITY);
    slider* bar = scroller->m_textSlider;
    bar->SetState(bar->get_maximum());
    bar->enable(bar->get_maximum() > 0);

    g_combatLogScroller = scroller;
    gpWindowManager->DoDialog(&log, CombatLogHandler);
    g_combatLogScroller = NULL;
    // Closing the window has taken the widgets off it.
    for (u32 made = 0; made < widgets.size(); made++)
        delete widgets[made];
    gpCombatManager->ResetMouse();
}

void TCombatWindow::DrawWindow(bool update, i32 low, i32 high)
{
    heroWindow::DrawWindow(update, low, high);
    DrawChatEdit(update);
}

// The chat line takes the place of the messages: the two-line area of
// the original panel, narrower next to the choice of the attack, or the
// status line of the queue layout.
void TCombatWindow::PlaceChatEdit()
{
    const bool statusLine = m_layout == COMBAT_PANEL_QUEUE;
    const bool choice = Era::attackButton();
    const i32 textMargin = 3;
    m_chatEdit->x = statusLine ? QUEUE_STATUS_X : choice ? CLOSE_CHAT_X : MESSAGE_AREA_X;
    m_chatEdit->y = COMBAT_AREA_HEIGHT + (statusLine ? QUEUE_STATUS_Y : MESSAGE_AREA_Y);
    m_chatEdit->width = statusLine ? QUEUE_STATUS_WIDTH
        : choice ? CLOSE_MESSAGE_AREA_WIDTH : MESSAGE_AREA_WIDTH;
    m_chatEdit->height = statusLine ? QUEUE_STATUS_HEIGHT : MESSAGE_AREA_HEIGHT;
    m_chatEdit->textX = m_chatEdit->x + textMargin;
    m_chatEdit->textY = m_chatEdit->y;
    m_chatEdit->textWidth = m_chatEdit->width - 2 * textMargin;
    m_chatEdit->textHeight = m_chatEdit->height;
    ResourceManager::Dispose(m_chatEdit->textBack);
    m_chatEdit->textBack = ResourceManager::GetBitmap816(
        statusLine ? "hdq_bsta.pcx" : "cRollovr.pcx");
}

bool TCombatWindow::CanShowBattleQueue() const
{
    return gHDOptions.active
        && (HDCombatScreenExtensions(gScreen.height) & HD_COMBAT_QUEUE)
        && HasPanelPictures("hdq_cbar.pcx", "hdq_copl.pcx");
}

void TCombatWindow::UpdateBattleQueue()
{
    if (!m_controlSubWindow || gpCombatManager->InPlacementPhase)
        return;
    // The first round is turn 0 unless a tactics phase counted it.
    // The rules count the rounds themselves.
    const i32 currentRound = Era::plugins() ? Era::roundNow() + 1
        : gpCombatManager->turn_number + (m_hadPlacement ? 0 : 1);
    static_cast<TCombatControlSubWindow*>(m_controlSubWindow)->ShowTurnOrder(currentRound);
    m_queueHovered = false;
}

// The panel is made again in the other layout, and the window grows or
// shrinks with it where it stands. ERA's own bar of the turns comes and
// goes in its stead, and the panels at the right make room for it.
void TCombatWindow::SetBattleQueueShown(bool shown)
{
    if (!CanShowBattleQueue())
        return;
    gHDOptions.SetBattleQueue(shown);
    const ECombatPanelLayout layout = ChooseLayout();
    if (layout == m_layout)
        return;

    Era::closeBattleBars();
    m_layout = layout;
    m_queueHovered = false;
    delete m_controlSubWindow;
    m_controlSubWindow = NULL;
    if (gpCombatManager->InPlacementPhase)
        m_controlSubWindow = new TCombatPlacementSubWindow(this, m_layout);
    else
        m_controlSubWindow = new TCombatControlSubWindow(this, m_layout);
    PlaceChatEdit();
    PlaceStatusLine();
    gScreen.battleHeight = WindowHeight(layout);
    SetHeight(gScreen.battleHeight);
    gpCombatManager->bBackgroundDrawn = false;
    gpCombatManager->DrawFrame();
    Era::showAttackChoice(*gpCombatManager);
    gpCombatManager->SetControlButtons();
    UpdateBattleQueue();

    const TSidePanelPlaces places = SidePanelPlaces();
    m_heroSubWindows[COMBAT_DEFENDER]->MoveTo(places.right);
    m_creatureSubWindows[VERBOSE_RIGHT]->MoveTo(places.right);
    m_creatureSubWindows[COMPACT_RIGHT]->MoveTo(places.right);
    Era::openBattleBars(*gpCombatManager);
}

// Pointing at a stack's cell highlights the stack on the battlefield;
// pointing at a stack on the battlefield frames its first cell. A right
// click on a cell shows the stack's details.
bool TCombatWindow::HandleQueueMessage(message& msg)
{
    TCombatControlSubWindow* panel = m_layout == COMBAT_PANEL_QUEUE
        && !gpCombatManager->InPlacementPhase
        ? static_cast<TCombatControlSubWindow*>(m_controlSubWindow) : NULL;
    if (!panel || panel->m_queueCells.empty() || gpCombatManager->IsQuickCombat())
        return false;

    const i32 pointerX = msg.mouseX - x;
    const i32 pointerY = msg.mouseY - y;
    const i32 cell = panel->QueueCellAt(pointerX, pointerY);
    army* stack = cell >= 0 ? panel->m_queueCells[cell]->GetStack() : NULL;

    if (msg.id == MESSAGE_RIGHT_BUTTON_DOWN && stack) {
        if (stack->gridIndex >= 0 && stack->gridIndex < COMBAT_GRID_CELLS)
            gpCombatManager->ViewArmy(stack, true);
        return true;
    }
    if (msg.id != MESSAGE_MOUSE_MOVE)
        return false;

    if (cell >= 0) {
        m_queueHovered = stack != NULL;
        panel->FrameQueueCell(cell);
        if (stack)
            gpCombatManager->CheckChangeHighlighter(stack->gridIndex);
        return false;
    }
    // Leaving the queue off the battlefield ends the highlight.
    if (m_queueHovered && !gpCombatManager->InCombatArea(pointerX, pointerY))
        gpCombatManager->TurnOffHighlighter(true);
    m_queueHovered = false;
    const i32 hex = gpCombatManager->GetGridIndex(pointerX, pointerY);
    army* fieldStack = NULL;
    if (gpCombatManager->ValidHex(hex) && gpCombatManager->cell[hex].HasArmy())
        fieldStack = gpCombatManager->cell[hex].get_army();
    panel->FrameQueueStack(fieldStack);
    return false;
}

army* TCombatWindow::QueueStackAt(i32 windowX, i32 windowY) const
{
    if (m_layout != COMBAT_PANEL_QUEUE || gpCombatManager->InPlacementPhase
        || !m_controlSubWindow)
        return NULL;
    const TCombatControlSubWindow* panel
        = static_cast<const TCombatControlSubWindow*>(m_controlSubWindow);
    const i32 cell = panel->QueueCellAt(windowX, windowY);
    return cell >= 0 ? panel->m_queueCells[cell]->GetStack() : NULL;
}

bool TCombatWindow::HeroPanelsBeside()
{
    return gHDOptions.active
        && gScreen.width >= LAYOUT_WIDTH + 2 * TCombatHeroSubWindow::PANEL_WIDTH;
}

// Not in quick combat or the tutorial, nor with the creature information
// switched off in the combat options.
bool TCombatWindow::HeroPanelsAlways() const
{
    return HeroPanelsBeside() && gHDOptions.battleHeroInfoAlways
        && gConfig.iCombatViewArmy != TCombatOptionsWindow::CREATURE_INFO_LEVEL_NONE
        && !gpCombatManager->IsQuickCombat() && !gpGame->is_tutorial;
}

void TCombatWindow::ShowHeroPanels()
{
    if (!HeroPanelsAlways())
        return;
    for (i32 side = 0; side < combatManager::NUM_SIDES; side++) {
        const hero* shown = gpCombatManager->Heroes[side];
        if (!shown)
            continue;
        TCombatHeroSubWindow* panel = m_heroSubWindows[side];
        panel->Update(*shown, gpCombatManager->Heroes[opposite_combat_side(ECombatSide(side))],
                      gpCombatManager->m_magicTerrain == MAGIC_TERRAIN_CURSED_GROUND);
        if (panel->IsShown()) {
            panel->Draw(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
            gpWindowManager->UpdateScreen(panel->X + x, panel->Y + y, panel->Width + 1,
                                          panel->Height);
        } else {
            panel->Show();
        }
    }
}

void TCombatWindow::SetHeroPanelsAlways(bool always)
{
    if (!HeroPanelsBeside())
        return;
    gHDOptions.SetBattleHeroInfoAlways(always);
    if (always) {
        ShowHeroPanels();
        return;
    }
    m_heroSubWindows[COMBAT_ATTACKER]->UnShow();
    m_heroSubWindows[COMBAT_DEFENDER]->UnShow();
}
