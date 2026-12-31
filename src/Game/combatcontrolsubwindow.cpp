#include "text.h"

#include "combatcontrolsubwindow.h"

#include "advmgr.h"
#include "bitmap16.h"
#include "bitmap816.h"
#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
#include "era_specialist.h"
#include "combatoptionswindow.h"
#include "combatwindow.h"
#include "csprite.h"
#include "game.h"
#include "hdoptions.h"
#include "hdtext.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "resourcemanager.h"
#include "scalers.h"
#include "screengeometry.h"
#include "slider.h"
#include "terrain.h"
#include "town.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "window.h"
#include "wingraph.h"
#include "era_buttons.h"
#include "winmgr.h"
#include "era.h"
#include "era_repairs.h"
#include "era_attack_choice.h"
#include "era_battle_panel.h"
#include "era_frame.h"
#include "era_turns.h"

i32 CombatPanelHeight(ECombatPanelLayout layout)
{
    switch (layout) {
    case COMBAT_PANEL_STATUS_LINE:
        return STATUS_LINE_PANEL_HEIGHT;
    case COMBAT_PANEL_QUEUE:
        return QUEUE_PANEL_HEIGHT;
    default:
        return LAYOUT_HEIGHT - COMBAT_AREA_HEIGHT;
    }
}

namespace {
// The bars' buttons: those of the original panel, and the narrower and
// taller ones of the queue layout. The placement bar's two are wider.
enum {
    COMMAND_COUNT = 7,
    PANEL_BUTTON_WIDTH = 48,
    PANEL_BUTTON_HEIGHT = 36,
    // GEM's buttons, with the choice of the attack between them.
    CLOSE_BUTTON_WIDTH = 44,
    QUEUE_BUTTON_WIDTH = 46,
    QUEUE_BUTTON_HEIGHT = 38,
    PLACEMENT_BUTTON_Y = 4,
    PLACEMENT_BUTTON_WIDTH = 198,
    QUEUE_PLACEMENT_BUTTON_HEIGHT = 48
};

// The seven commands of both bars, in the order they are made: where each
// sits in the original, status line, queue and tidy layouts, panel
// relative, and its column next to the choice of the attack.
struct TPanelButton {
    i32 id;
    i32 help;
    i32 hotkey;
    i32 x[COMBAT_PANEL_LAYOUT_COUNT];
    i32 y[COMBAT_PANEL_LAYOUT_COUNT];
    i32 closeX;
};

const TPanelButton kPanelButtons[COMMAND_COUNT] = {
    { TCombatWindow::COMBAT_SURRENDER_ID, COMBAT_HELP_SURRENDER, KEYCODE_S,
      { 54, 55, 4, 55 }, { 5, 4, 4, 4 }, 51 },
    { TCombatWindow::COMBAT_RETREAT_ID, COMBAT_HELP_RETREAT, KEYCODE_R,
      { 105, 106, 51, 106 }, { 5, 4, 4, 4 }, 98 },
    { TCombatWindow::COMBAT_OPTIONS_ID, COMBAT_HELP_OPTIONS, KEYCODE_O,
      { 3, 4, 4, 4 }, { 5, 4, 43, 4 }, 4 },
    { TCombatWindow::COMBAT_AUTO_COMBAT_ID, COMBAT_HELP_AUTO_COMBAT, KEYCODE_A,
      { 156, 157, 51, 157 }, { 5, 4, 43, 4 }, 145 },
    { TCombatWindow::COMBAT_CAST_SPELL_ID, COMBAT_HELP_CAST_SPELL, KEYCODE_C,
      { 645, 646, 752, 646 }, { 5, 4, 4, 4 }, 611 },
    { TCombatWindow::COMBAT_WAIT_ID, COMBAT_HELP_WAIT, KEYCODE_W,
      { 696, 697, 705, 697 }, { 5, 4, 43, 4 }, 705 },
    { TCombatWindow::COMBAT_DEFEND_ID, COMBAT_HELP_DEFEND, KEYCODE_D,
      { 747, 748, 752, 748 }, { 5, 4, 43, 4 }, 752 }
};

// The HD bars have everything a pixel further right and up.
i32 PanelShift(ECombatPanelLayout layout)
{
    return layout == COMBAT_PANEL_ORIGINAL ? 0 : 1;
}
}

// Rows 0..3 and 6..8 of gCombatWindowHelp serve both control bars.
// The combat log uses rows 4 and 5, and the placement buttons use 9 and 10.
// Two human players disable Auto Combat through the parent window.
type_combat_sub_window::type_combat_sub_window(
    heroWindow* parent, const char* background_sprite_name,
    ECombatPanelLayout layout)
    : TSubWindow(0, COMBAT_AREA_HEIGHT, LAYOUT_WIDTH,
                 CombatPanelHeight(layout), parent),
      m_layout(layout)
{
    m_rolloverWidget = NULL;
    Widgets.reserve(10);

    bitmapBorder* background = new bitmapBorder(
        0, 0, LAYOUT_WIDTH, CombatPanelHeight(layout),
        TCombatWindow::COMBAT_CONTROL_BACKGROUND_ID,
        background_sprite_name, widget::BITMAP_BORDER);
    if (gpCombatManager->iPlayer[gpCombatManager->currControl] >= 0)
        background->SetPlayerPaletteColors(
            gpCombatManager->iPlayer[gpCombatManager->currControl]);
    else
        background->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(background);

    // The HD layouts draw the original buttons a pixel further right and
    // up, or the narrower ones of the queue layout in two columns.
    //
    // GEM moves the buttons together for the choice of the attack, which
    // comes before Defend (ChooseAttack, 0x46B664). During deployment that
    // button remains visible but has no action; with the queue it takes
    // the place of the last cell, and the wide buttons of the tactics
    // phase leave it no room.
    const bool queueLayout = layout == COMBAT_PANEL_QUEUE;
    const i32 shift = PanelShift(layout);
    const bool choice = Era::attackButton()
        && !(queueLayout && gpCombatManager->InPlacementPhase);
    for (i32 i = 0; i < COMMAND_COUNT; i++) {
        const TPanelButton& place = kPanelButtons[i];
        char spriteName[16];
        char narrowName[16];
        button* b;
        if (choice && place.id == TCombatWindow::COMBAT_DEFEND_ID) {
            button* icon = new button(
                queueLayout ? 661 : 658 + shift, queueLayout ? 10 : 4 - shift,
                CLOSE_BUTTON_WIDTH, PANEL_BUTTON_HEIGHT, TCombatWindow::COMBAT_ATTACK_CHOICE_ID,
                Era::attackChoiceIcon(), button::eButtonNormal, button::eButtonSelected, false,
                KEYCODE_ALT);
            icon->set_help_text(Era::attackChoiceText(false), Era::attackChoiceText(true), true);
            Widgets.push_back(icon);
        }
        sprintf(narrowName, "icm00%dq.def", i + 1);
        sprintf(spriteName, "icm00%d.def", i + 1);
        if (queueLayout)
            b = new button(place.x[layout], place.y[layout], QUEUE_BUTTON_WIDTH,
                           QUEUE_BUTTON_HEIGHT, place.id, HDQueueButton(i).c_str());
        else if (choice)
            b = new button(place.closeX + shift, place.y[layout], CLOSE_BUTTON_WIDTH,
                           PANEL_BUTTON_HEIGHT, place.id,
                           Era::battleButton(spriteName, narrowName));
        else
            b = new button(place.x[layout], place.y[layout], PANEL_BUTTON_WIDTH,
                           PANEL_BUTTON_HEIGHT, place.id, spriteName);
        b->set_help_text(
            gCombatWindowHelp[place.help].Rollover,
            gCombatWindowHelp[place.help].RightClick, true);
        b->set_hotkey(place.hotkey);
        if (place.id == TCombatWindow::COMBAT_DEFEND_ID)
            b->set_hotkey(KEYCODE_SPACE);
        Widgets.push_back(b);
    }

    Era::addButtons(Era::BattleScreen, Widgets, Width, Height);
    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }

    if (gpCombatManager->IsHuman[COMBAT_ATTACKER]
        && gpCombatManager->IsHuman[COMBAT_DEFENDER])
        parent->WidgetSetStatus(TCombatWindow::COMBAT_AUTO_COMBAT_ID,
                                widget::WIDGET_DIMMED_NODRAW);
}

type_combat_sub_window::~type_combat_sub_window()
{
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        widget* item = *it;
        if (item) {
            ParentWindow->RemoveWidget(item);
            delete item;
        }
    }
}

void type_combat_sub_window::set_rollover(const char*)
{
}

void type_combat_sub_window::set_rollover_buttons(i32, i32)
{
}

void type_combat_sub_window::DisableAllButtons()
{
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_SURRENDER_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_RETREAT_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_OPTIONS_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_AUTO_COMBAT_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_CAST_SPELL_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_WAIT_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_DEFEND_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->DrawWindow(false);
    // The control bar and, on a taller battle window, what lies below it.
    gpWindowManager->UpdateScreen(ParentWindow->x + X, ParentWindow->y + Y, Width,
                                  ParentWindow->height - Y);
}

namespace {
const char* const kControlBarPicture[COMBAT_PANEL_LAYOUT_COUNT] = {
    "cbar.pcx", "hd3_cbar.pcx", "hdq_cbar.pcx", "hd_cbar.pcx"
};
const char* const kPlacementBarPicture[COMBAT_PANEL_LAYOUT_COUNT] = {
    "CoPlacbr.pcx", "hd3_copl.pcx", "hdq_copl.pcx", "hd_copla.pcx"
};

// The queue's cells, panel relative.
const i32 QUEUE_CELL_X = 101;
const i32 QUEUE_CELL_Y = 1;
const i32 QUEUE_CELL_STEP = 40;

// The two arrows of the message area, panel relative.
enum {
    LOG_ARROW_X = 624,
    LOG_UP_ARROW_Y = 5,
    LOG_DOWN_ARROW_Y = 24,
    LOG_ARROW_WIDTH = 18,
    LOG_ARROW_HEIGHT = 17
};
}

// Keep even null entries in Widgets, but register only live widgets.
// The placement bar skips null entries in both lists.
//
// In the queue layout the two-line message area gives way to the queue:
// the messages share the status line, and the scroll arrows are hidden.
// The queue is left out where nobody watches the turns: in quick combat,
// while the computer fights a battle on its own and after the battle.
// Both arrows and the message area of the other HD layouts stand a pixel
// further right and up than the original's.
TCombatControlSubWindow::TCombatControlSubWindow(heroWindow* parent,
                                                 ECombatPanelLayout layout)
    : type_combat_sub_window(parent, kControlBarPicture[layout], layout)
{
    std::vector<widget*> new_widgets;
    const i32 shift = PanelShift(layout);
    const bool choice = Era::attackButton();
    const i32 arrowX = (choice ? 590 : i32(LOG_ARROW_X)) + shift;

    if (layout == COMBAT_PANEL_QUEUE)
        m_rolloverWidget = new bitmapBackedTextWidget(
            QUEUE_STATUS_X, QUEUE_STATUS_Y, QUEUE_STATUS_WIDTH, QUEUE_STATUS_HEIGHT, "",
            "smalfont.fnt", "hdq_bsta.pcx", font::PRIMARY,
            TCombatWindow::COMBAT_ROLLOVER_ID,
            font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, widget::TEXT_WIDGET);
    else
        m_rolloverWidget = new bitmapBackedTextWidget(
            (choice ? 194 : i32(MESSAGE_AREA_X)) + shift, MESSAGE_AREA_Y - shift,
            choice ? i32(CLOSE_MESSAGE_AREA_WIDTH) : i32(MESSAGE_AREA_WIDTH),
            MESSAGE_AREA_HEIGHT, "",
            "smalfont.fnt", "cRollovr.pcx", font::PRIMARY,
            TCombatWindow::COMBAT_ROLLOVER_ID,
            font::CENTER_JUSTIFIED, widget::TEXT_WIDGET);
    m_rolloverWidget->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_ROLLOVER].Rollover,
        gCombatWindowHelp[COMBAT_HELP_ROLLOVER].RightClick, true);
    new_widgets.push_back(m_rolloverWidget);

    m_logScrollUpButton = new type_func_button(
        arrowX, LOG_UP_ARROW_Y - shift, LOG_ARROW_WIDTH, LOG_ARROW_HEIGHT,
        TCombatWindow::COMBAT_LOG_SCROLL_UP_ID,
        "ComSlide.def", TCombatWindow::scroll_up);
    m_logScrollUpButton->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].Rollover,
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].RightClick, true);
    m_logScrollUpButton->set_disabled_frame(SLIDER_DECREASE_PRESSED);
    m_logScrollUpButton->set_hotkey(KEYCODE_UP);
    new_widgets.push_back(m_logScrollUpButton);

    m_logScrollDownButton = new type_func_button(
        arrowX, LOG_DOWN_ARROW_Y - shift, LOG_ARROW_WIDTH, LOG_ARROW_HEIGHT,
        TCombatWindow::COMBAT_LOG_SCROLL_DOWN_ID,
        "ComSlide.def", TCombatWindow::scroll_down,
        SLIDER_INCREASE_FRAME, SLIDER_INCREASE_PRESSED);
    m_logScrollDownButton->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].Rollover,
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].RightClick, true);
    m_logScrollDownButton->set_hotkey(KEYCODE_DOWN);
    m_logScrollDownButton->set_disabled_frame(SLIDER_INCREASE_PRESSED);
    new_widgets.push_back(m_logScrollDownButton);

    if (layout == COMBAT_PANEL_QUEUE) {
        // Above the Wait button.
        button* log = new button(705, 4, QUEUE_BUTTON_WIDTH, QUEUE_BUTTON_HEIGHT,
                                 COMBAT_LOG_ID, "icm00Lq.def");
        new_widgets.push_back(log);
    }

    if (layout == COMBAT_PANEL_QUEUE && !gpCombatManager->CombatIsOver()
        && !gpCombatManager->IsQuickCombat() && !gbGoSolo) {
        // The choice of the attack stands where the last cell would.
        const i32 cells = choice ? QUEUE_CELL_COUNT - 1 : i32(QUEUE_CELL_COUNT);
        for (i32 cell = 0; cell < cells; cell++) {
            TBattleQueueCell* queueCell = new TBattleQueueCell(
                QUEUE_CELL_X + cell * QUEUE_CELL_STEP, QUEUE_CELL_Y,
                FIRST_QUEUE_CELL_ID + cell, &m_queuePortraits);
            m_queueCells.push_back(queueCell);
            new_widgets.push_back(queueCell);
        }
    }

    for (std::vector<widget*>::iterator it = new_widgets.begin(); it != new_widgets.end(); ++it) {
        Widgets.push_back(*it);
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }

    m_logScrollUpButton->send_message(widget::WIDGET_SET_STATUS,
        widget::WIDGET_DIMMED);
    m_logScrollDownButton->send_message(widget::WIDGET_SET_STATUS,
        widget::WIDGET_DIMMED);
    if (layout == COMBAT_PANEL_QUEUE) {
        m_rolloverWidget->hide();
        m_logScrollUpButton->hide();
        m_logScrollDownButton->hide();
    }
}

TCombatControlSubWindow::~TCombatControlSubWindow()
{
}

void TCombatControlSubWindow::set_rollover_buttons(i32, i32)
{
}

void TCombatControlSubWindow::set_rollover(const char* new_text)
{
    m_rolloverWidget->SetText(new_text);
    m_rolloverWidget->send_message(widget::WIDGET_DRAW, 0);
    m_rolloverWidget->force_update();
}

void TCombatControlSubWindow::DisableAllButtons()
{
    type_combat_sub_window::DisableAllButtons();
}

// Stacks of a side are shown in their player's colour: the hero's owner,
// or the owner of the defended town.
void TCombatControlSubWindow::ShowTurnOrder(i32 currentRound)
{
    if (m_queueCells.empty())
        return;

    std::vector<combatManager::TPredictedTurn> turns;
    gpCombatManager->PredictTurnOrder(turns, m_queueCells.size());

    u32 turn = 0;
    i32 shownRound = combatManager::TPredictedTurn::THIS_ROUND;
    for (u32 cell = 0; cell < m_queueCells.size(); cell++) {
        TBattleQueueCell* queueCell = m_queueCells[cell];
        if (turn >= turns.size()) {
            queueCell->ShowNothing();
        } else if (turns[turn].roundsAhead != shownRound) {
            shownRound = turns[turn].roundsAhead;
            queueCell->ShowRound(currentRound + shownRound);
        } else {
            army* stack = turns[turn].stack;
            const i32 player = gpCombatManager->iPlayer[stack->group];
            queueCell->ShowStack(stack, player < kNumPlayers ? player : NO_PLAYER);
            turn++;
        }
    }

    for (u32 i = 0; i < m_queueCells.size(); i++) {
        if (m_queueCells[i]->status & widget::WIDGET_DRAWN) {
            m_queueCells[i]->Draw();
            m_queueCells[i]->force_update();
        }
    }
}

i32 TCombatControlSubWindow::QueueCellAt(i32 x, i32 y) const
{
    for (u32 cell = 0; cell < m_queueCells.size(); cell++) {
        const TBattleQueueCell* queueCell = m_queueCells[cell];
        if (x >= queueCell->x && x < queueCell->x + queueCell->width
            && y >= queueCell->y && y < queueCell->y + queueCell->height)
            return cell;
    }
    return NO_QUEUE_CELL;
}

// The first cell is the stack whose turn it is.
void TCombatControlSubWindow::FrameQueueCell(i32 framed)
{
    const army* current = gpCombatManager->get_current_army();
    for (i32 cell = 0; cell < static_cast<i32>(m_queueCells.size()); cell++) {
        TBattleQueueCell* queueCell = m_queueCells[cell];
        TBattleQueueCell::EFrame frame = TBattleQueueCell::FRAME_PLAIN;
        if (cell == framed && queueCell->GetStack())
            frame = queueCell->GetStack() == current
                ? TBattleQueueCell::FRAME_CURRENT : TBattleQueueCell::FRAME_OTHER;
        if (frame == queueCell->GetFrame())
            continue;
        queueCell->SetFrame(frame);
        if (queueCell->status & widget::WIDGET_DRAWN) {
            queueCell->Draw();
            queueCell->force_update();
        }
    }
}

void TCombatControlSubWindow::FrameQueueStack(const army* stack)
{
    i32 framed = NO_QUEUE_CELL;
    for (i32 cell = 0; stack && cell < static_cast<i32>(m_queueCells.size()); cell++) {
        if (m_queueCells[cell]->GetStack() == stack) {
            framed = cell;
            break;
        }
    }
    FrameQueueCell(framed);
}

namespace {
const double PORTRAIT_SHARPENING = 0.14;
// A town has two portraits: before and after something was built today.
const i32 PORTRAITS_PER_TOWN = 2;

// A frame of one of the game's portrait sets at the queue's size, or NULL
// when the set has no such frame.
Bitmap16Bit* MakeQueuePortrait(const char* spriteName, i32 frame)
{
    CSprite* sprite = ResourceManager::GetSprite(spriteName);
    if (!sprite)
        return NULL;
    Bitmap16Bit* portrait = NULL;
    if (frame >= 0 && frame < sprite->GetNumFrames()) {
        const i32 width = sprite->GetWidth();
        const i32 height = sprite->GetHeight();
        Bitmap16Bit full(width, height);
        full.FillRect(0, 0, width, height, kBlackPixel);
        sprite->Draw(CSprite::FIRST_SEQUENCE, frame, 0, 0, width, height, &full, 0, 0,
                     false, true);

        std::vector<u32> from(width * height);
        std::vector<u32> to(TQueuePortraits::WIDTH * TQueuePortraits::HEIGHT);
        TPixelPlane source = { &from[0], width, height, width };
        TPixelPlane target = {
            &to[0], TQueuePortraits::WIDTH, TQueuePortraits::HEIGHT, TQueuePortraits::WIDTH
        };
        i32 x;
        i32 y;
        for (y = 0; y < height; y++) {
            for (x = 0; x < width; x++)
                source.Row(y)[x] = full.GetColor(x, y);
        }
        ReduceSoftly(source, target, !TrueColorScreen());
        SharpenInside(target, PORTRAIT_SHARPENING, !TrueColorScreen());
        portrait = new Bitmap16Bit(target.width, target.height);
        for (y = 0; y < target.height; y++) {
            for (x = 0; x < target.width; x++)
                portrait->SetColor(x, y, target.Row(y)[x]);
        }
    }
    ResourceManager::Dispose(sprite);
    return portrait;
}
}

TQueuePortraits::TQueuePortraits()
    : m_town(NULL)
{
}

TQueuePortraits::~TQueuePortraits()
{
    for (u32 creature = 0; creature < m_creatures.size(); creature++)
        delete m_creatures[creature];
    delete m_town;
}

const Bitmap16Bit* TQueuePortraits::Get(i32 creature)
{
    if (creature == eCreatureArrowTower) {
        const town* besieged = gpCombatManager->combatTown;
        if (!m_town && besieged)
            m_town = MakeQueuePortrait("itpt.def", besieged->townType * PORTRAITS_PER_TOWN);
        return m_town;
    }
    if (creature < 0)
        return NULL;
    if (static_cast<u32>(creature) >= m_creatures.size())
        m_creatures.resize(creature + 1, NULL);
    if (!m_creatures[creature])
        m_creatures[creature] = MakeQueuePortrait(
            "TwCrPort.def", creature + CREATURE_PORTRAIT_FIRST_FRAME);
    return m_creatures[creature];
}

TBattleQueueCell::TBattleQueueCell(i32 x, i32 y, i32 id, TQueuePortraits* portraits)
{
    initialize(x, y, WIDTH, HEIGHT, id, widget::BORDER);
    m_stack = NULL;
    m_type = eCreatureNone;
    m_count = 0;
    m_player = NO_PLAYER;
    m_round = NO_ROUND;
    m_frame = FRAME_PLAIN;
    m_background = ResourceManager::GetBitmap816("hdq_roun.pcx");
    m_ownerStrip = ResourceManager::GetBitmap816("hdq_colr.pcx");
    m_neutralStrip = ResourceManager::GetBitmap816("hdq_gray.pcx");
    m_frames[FRAME_PLAIN] = ResourceManager::GetBitmap816("hdq_frm0.pcx");
    m_frames[FRAME_CURRENT] = ResourceManager::GetBitmap816("hdq_sel1.pcx");
    m_frames[FRAME_OTHER] = ResourceManager::GetBitmap816("hdq_sel2.pcx");
    m_portraits = portraits;
}

TBattleQueueCell::~TBattleQueueCell()
{
    ResourceManager::Dispose(m_background);
    ResourceManager::Dispose(m_ownerStrip);
    ResourceManager::Dispose(m_neutralStrip);
    for (i32 frame = 0; frame < FRAME_COUNT; frame++)
        ResourceManager::Dispose(m_frames[frame]);
}

void TBattleQueueCell::ShowStack(army* stack, i32 player)
{
    m_stack = stack;
    m_type = stack->armyType;
    m_count = stack->numTroops;
    m_player = player;
    m_round = NO_ROUND;
    m_frame = FRAME_PLAIN;
}

void TBattleQueueCell::ShowRound(i32 round)
{
    m_stack = NULL;
    m_round = round;
    m_frame = FRAME_PLAIN;
}

void TBattleQueueCell::ShowNothing()
{
    m_stack = NULL;
    m_round = NO_ROUND;
    m_frame = FRAME_PLAIN;
}

//   +--------------------------------------+  38 x 54, the frame on top
//   | +----------------------------------+ |
//   | | portrait, or the round's number  | |  background 36 x 50 at 1, 2,
//   | | and the word "round"             | |  portrait 37 x 39 over it
//   | +----------------------------------+ |
//   | count on the owner's colour, 38 x 13 |  at 0, 40
//   +--------------------------------------+
//
// A tower shows a count of one: it shoots as one archer.
void TBattleQueueCell::Draw() const
{
    Bitmap16Bit* screen = gpWindowManager->screenBitmap;
    const i32 left = parentWindow->x + x;
    const i32 top = parentWindow->y + y;
    const i32 insideX = 1;
    const i32 insideY = 2;
    const i32 stripY = 40;
    const i32 countMargin = 2;
    if (!m_stack && m_round == NO_ROUND)
        return;

    m_background->Draw(0, 0, m_background->GetWidth(), m_background->GetHeight(),
                       screen, left + insideX, top + insideY, true);
    if (m_stack) {
        const Bitmap16Bit* portrait = m_portraits->Get(m_type);
        if (portrait)
            portrait->Draw(0, 0, portrait->GetWidth(), portrait->GetHeight(),
                           screen, left + insideX, top + insideY, false);
        Bitmap816* strip = m_neutralStrip;
        if (m_player >= 0) {
            strip = m_ownerStrip;
            ::SetPlayerPaletteColors(strip->GetPalette(), m_player);
        }
        strip->Draw(0, 0, strip->GetWidth(), strip->GetHeight(), screen,
                    left, top + stripY, true);
        char count[16];
        if (Era::plugins())
            Era::turnCount(m_type == eCreatureArrowTower ? 1 : m_count, count);
        else
            sprintf(count, "%d", m_type == eCreatureArrowTower ? 1 : m_count);
        tinyFont->DrawBoundedString(count, screen, left - countMargin, top + stripY - 1,
                                    WIDTH + 2 * countMargin, 16, font::PRIMARY,
                                    font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    } else {
        char number[16];
        sprintf(number, "%d", m_round);
        medFont->DrawBoundedString(number, screen, left, top + 1, WIDTH, 38,
                                   font::PRIMARY_HIGHLIGHT,
                                   font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
        smallFont->DrawBoundedString(HDText("BQ_round", "round"), screen,
                                     left + 1, top + 27, WIDTH, 26,
                                     font::PRIMARY_HIGHLIGHT,
                                     font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    }
    const Bitmap816* frame = m_stack ? m_frames[m_frame] : m_frames[FRAME_PLAIN];
    frame->Draw(0, 0, WIDTH, HEIGHT, screen, left, top, true);
}

// The queue layout's bar has room for the wider buttons of the tactics
// phase.
TCombatPlacementSubWindow::TCombatPlacementSubWindow(heroWindow* parent,
                                                     ECombatPanelLayout layout)
    : type_combat_sub_window(parent, kPlacementBarPicture[layout], layout)
{
    std::vector<widget*> new_widgets;
    const bool queueLayout = layout == COMBAT_PANEL_QUEUE;

    // Ending placement uses the same number as DIALOG_RETURN_OK.
    const bool choice = Era::attackButton();
    widget* new_widget = queueLayout
        ? new button(QUEUE_STATUS_X, PLACEMENT_BUTTON_Y, 296, QUEUE_PLACEMENT_BUTTON_HEIGHT,
            TCombatWindow::COMBAT_PLACEMENT_NEXT_ID, "icm011qe.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_SPACE)
        : new button(choice ? 192 : 213, PLACEMENT_BUTTON_Y, PLACEMENT_BUTTON_WIDTH, PANEL_BUTTON_HEIGHT,
            TCombatWindow::COMBAT_PLACEMENT_NEXT_ID, "ICM011.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_SPACE);
    new_widget->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_PLACEMENT_NEXT].Rollover,
        gCombatWindowHelp[COMBAT_HELP_PLACEMENT_NEXT].RightClick, true);
    new_widgets.push_back(new_widget);

    new_widget = queueLayout
        ? new button(402, PLACEMENT_BUTTON_Y, 295, QUEUE_PLACEMENT_BUTTON_HEIGHT,
            TCombatWindow::COMBAT_END_PLACEMENT_ID, "icm012qe.def",
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER)
        : new button(choice ? 398 : 419, PLACEMENT_BUTTON_Y,
            choice ? 188 : i32(PLACEMENT_BUTTON_WIDTH), PANEL_BUTTON_HEIGHT,
            TCombatWindow::COMBAT_END_PLACEMENT_ID, Era::battleButton("ICM012.def", "icm012Q.def"),
            button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER);
    new_widget->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_END_PLACEMENT].Rollover,
        gCombatWindowHelp[COMBAT_HELP_END_PLACEMENT].RightClick, true);
    new_widgets.push_back(new_widget);

    for (std::vector<widget*>::iterator it = new_widgets.begin(); it != new_widgets.end(); ++it) {
        widget* w = *it;
        if (w) {
            Widgets.push_back(w);
            AddWidget(w, APPEND_PRIORITY);
        }
    }
}

TCombatPlacementSubWindow::~TCombatPlacementSubWindow()
{
}

void TCombatPlacementSubWindow::DisableAllButtons()
{
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_PLACEMENT_NEXT_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_END_PLACEMENT_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    type_combat_sub_window::DisableAllButtons();
}

TCombatHeroSubWindow::TCombatHeroSubWindow(
    i32 x, i32 y, i32 w, i32 h, heroWindow* parent, const char* background)
    : TSubWindow(x, y, w, h, parent)
{
    Widgets.reserve(12);

    m_backgroundWidget = new bitmapBorder(
        0, 0, PANEL_WIDTH, PANEL_HEIGHT, BACKGROUND_ID, background, widget::BITMAP_BORDER);
    Widgets.push_back(m_backgroundWidget);
    m_portrait = new bitmapBorder(
        10, 6, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
        0x835, NULL, widget::BITMAP_BORDER);
    Widgets.push_back(m_portrait);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_ATTACK_ABBREVIATION]);
    Widgets.push_back(new textWidget(
        9, 75, 60, 12, gText, "tiny.fnt", font::WHITE,
        0x836, font::LEFT_JUSTIFIED));
    m_attackText = new textWidget(
        9, 75, 60, 12, NULL, "tiny.fnt", font::WHITE,
        0x837, font::RIGHT_JUSTIFIED);
    Widgets.push_back(m_attackText);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_DEFENSE_ABBREVIATION]);
    Widgets.push_back(new textWidget(
        9, 87, 60, 12, gText, "tiny.fnt", font::WHITE,
        0x838, font::LEFT_JUSTIFIED));
    m_defenseText = new textWidget(
        9, 87, 60, 12, NULL, "tiny.fnt", font::WHITE,
        0x839, font::RIGHT_JUSTIFIED);
    Widgets.push_back(m_defenseText);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_POWER_ABBREVIATION]);
    Widgets.push_back(new textWidget(
        9, 99, 60, 12, gText, "tiny.fnt", font::WHITE,
        0x83a, font::LEFT_JUSTIFIED));
    m_powerText = new textWidget(
        9, 99, 60, 12, NULL, "tiny.fnt", font::WHITE,
        0x83b, font::RIGHT_JUSTIFIED);
    Widgets.push_back(m_powerText);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_KNOWLEDGE_ABBREVIATION]);
    Widgets.push_back(new textWidget(
        9, 111, 60, 12, gText, "tiny.fnt", font::WHITE,
        0x83c, font::LEFT_JUSTIFIED));
    m_knowledgeText = new textWidget(
        9, 111, 60, 12, NULL, "tiny.fnt", font::WHITE,
        0x83d, font::RIGHT_JUSTIFIED);
    Widgets.push_back(m_knowledgeText);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_MORALE]);
    Widgets.push_back(new textWidget(
        9, 131, 60, 12, gText, "tiny.fnt", font::PRIMARY,
        0x83e, font::LEFT_JUSTIFIED));
    m_moraleIcon = new iconWidget(
        47, 131, 22, 12, 0x83f, "imrls.def");
    Widgets.push_back(m_moraleIcon);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_LUCK]);
    Widgets.push_back(new textWidget(
        9, 143, 60, 12, gText, "tiny.fnt", font::PRIMARY,
        0x840, font::LEFT_JUSTIFIED));
    m_luckIcon = new iconWidget(
        47, 143, 22, 12, 0x841, "ilcks.def");
    Widgets.push_back(m_luckIcon);

    m_manaText = new textWidget(
        7, 165, 64, 30, NULL, "tiny.fnt", font::WHITE,
        0x842, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED);
    Widgets.push_back(m_manaText);

    for (std::vector<widget*>::iterator current = Widgets.begin();
         current != Widgets.end(); ++current) {
        widget* w = *current;
        if (w)
            w->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        AddWidget(w, APPEND_PRIORITY);
    }

    m_shown = false;
}

// The hero and creature panels delete their widgets without calling RemoveWidget.

TCombatHeroSubWindow::~TCombatHeroSubWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        widget* w = *it;
        if (w)
            delete w;
    }
}

void TCombatHeroSubWindow::Update(const hero& info, const hero* otherHero,
                                  bool on_cursed_ground)
{
    char buffer[64];

    m_backgroundWidget->SetPlayerPaletteColors(info.playerOwner);
    m_portrait->SetImage(akHeroTraits[info.portrait].m_large_portrait_name);

    sprintf(buffer, "%d", info.GetPrimarySkill(ePriSkillAttack));
    m_attackText->SetText(buffer);
    sprintf(buffer, "%d", info.GetPrimarySkill(ePriSkillDefense));
    m_defenseText->SetText(buffer);
    sprintf(buffer, "%d", info.GetPrimarySkill(ePriSkillPower));
    m_powerText->SetText(buffer);
    sprintf(buffer, "%d", info.GetPrimarySkill(ePriSkillKnowledge));
    m_knowledgeText->SetText(buffer);

    m_moraleIcon->SetIconFrame(
        info.GetMorale(otherHero, on_cursed_ground, true)
        + MORALE_LUCK_NEUTRAL_FRAME);
    m_luckIcon->SetIconFrame(
        info.GetLuck(otherHero, on_cursed_ground, true)
        + MORALE_LUCK_NEUTRAL_FRAME);

    sprintf(buffer, "%s\n%d/%d", (*GameText)[GENERAL_TEXT_SPELL_POINTS_LABEL], info.mana,
            info.GetMaxMana());
    m_manaText->SetText(buffer);
}

void TCombatHeroSubWindow::Show()
{
    if (m_shown)
        return;
    SaveBackground();
    for (std::vector<widget*>::iterator current = Widgets.begin();
         current != Widgets.end(); ++current) {
        widget* w = *current;
        if (w)
            w->status |= widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
    }
    Draw(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    updateScreen(1);
    m_shown = true;
}

void TCombatHeroSubWindow::UnShow()
{
    if (!m_shown)
        return;
    // The HD edition can keep both heroes' panels up all battle.
    if (gpCombatManager->mainWindow && gpCombatManager->mainWindow->HeroPanelsAlways())
        return;
    for (std::vector<widget*>::iterator current = Widgets.begin();
         current != Widgets.end(); ++current) {
        widget* w = *current;
        if (w)
            w->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    }
    m_shown = false;
    // Retail bug: the original puts back what it saved: stacks, shades and
    // chat as they were when the panel appeared. Beside the battle window
    // nothing changes behind a panel, and what it saved is right.
    if (!TCombatWindow::HeroPanelsBeside()) {
        Bitmap16Bit scene(gScreen.width, gScreen.height);
        gpCombatManager->ComposeScene(&scene);
        ReplaceBackground(scene);
    }
    RestoreBackground();
}

// Each layout has its own spell icon origins and spacing. Both finish with
// a text overlay for the case where no spells are active.
TCombatCreatureSubWindow::TCombatCreatureSubWindow(
    i32 x, i32 y, i32 w, i32 h, heroWindow* parent, i32 view_level)
    : TSubWindow(x, Era::panelTop(y, view_level == TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE), w,
                 Era::panelHeight(h, view_level == TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE), parent),
      m_viewLevel(view_level)
{
    Widgets.reserve(11);

    if (view_level == TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE) {
        m_backgroundWidget = new bitmapBorder(
            0, 0, 78, 288, 0x898, "CCrPop.pcx", widget::BITMAP_BORDER);
        Widgets.push_back(m_backgroundWidget);
        m_creatureIcon = new iconWidget(
            10, 6, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, 0x899, "TwCrPort.def");
        Widgets.push_back(m_creatureIcon);

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_ATTACK_ABBREVIATION]);
        Widgets.push_back(new textWidget(
            9, 75, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x89a, font::LEFT_JUSTIFIED));
        m_attackText = new textWidget(
            9, 75, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x89b, font::RIGHT_JUSTIFIED);
        Widgets.push_back(m_attackText);

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_DEFENSE_ABBREVIATION]);
        Widgets.push_back(new textWidget(
            9, 87, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x89c, font::LEFT_JUSTIFIED));
        m_defenseText = new textWidget(
            9, 87, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x89d, font::RIGHT_JUSTIFIED);
        Widgets.push_back(m_defenseText);

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_DAMAGE_ABBREVIATION]);
        Widgets.push_back(new textWidget(
            9, 99, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x89e, font::LEFT_JUSTIFIED));
        m_damageText = new textWidget(
            9, 99, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x89f, font::RIGHT_JUSTIFIED);
        Widgets.push_back(m_damageText);

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_HEALTH_LABEL]);
        Widgets.push_back(new textWidget(
            9, 111, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x8a0, font::LEFT_JUSTIFIED));
        m_healthText = new textWidget(
            9, 111, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x8a1, font::RIGHT_JUSTIFIED);
        Widgets.push_back(m_healthText);

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_MORALE]);
        Widgets.push_back(new textWidget(
            9, 131, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x8a2, font::LEFT_JUSTIFIED));
        m_moraleIcon = new iconWidget(
            47, 131, 22, 12, 0x8a3, "imrls.def");
        Widgets.push_back(m_moraleIcon);

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_LUCK]);
        Widgets.push_back(new textWidget(
            9, 143, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x8a4, font::LEFT_JUSTIFIED));
        m_luckIcon = new iconWidget(
            47, 143, 22, 12, 0x8a5, "ilcks.def");
        Widgets.push_back(m_luckIcon);

        m_countText = new textWidget(
            10, 8, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, NULL, "Verd10B.fnt", font::WHITE,
            0x8a6, font::RIGHT_JUSTIFIED | font::BOTTOM_JUSTIFIED);
        Widgets.push_back(m_countText);

        i32 spellX = 15;
        i32 spellY = 169;
        i32 spellWidth = ACTIVE_SPELL_ICON_WIDTH;
        i32 spellHeight = ACTIVE_SPELL_ICON_HEIGHT;
        i32 spellSpacing = 38;
        for (i32 i = 0; i < SPELL_ICON_COUNT; ++i) {
            m_spellIcons[i] = new iconWidget(
                spellX, spellY, spellWidth, spellHeight, 0x8a7 + i,
                "spellint.def", ACTIVE_SPELL_EMPTY_FRAME);
            Widgets.push_back(m_spellIcons[i]);
            spellY += spellSpacing;
        }
        m_spellText = new textWidget(
            15, 169, spellWidth, spellHeight, "", "tiny.fnt", font::PRIMARY,
            0x8aa, font::CENTER_JUSTIFIED);
    } else {
        m_backgroundWidget = new bitmapBorder(
            0, 0, 78, 126, 0x898, "SpellInf.pcx", widget::BITMAP_BORDER);
        Widgets.push_back(m_backgroundWidget);

        i32 spellX = 15;
        i32 spellY = 7;
        i32 spellWidth = ACTIVE_SPELL_ICON_WIDTH;
        i32 spellHeight = ACTIVE_SPELL_ICON_HEIGHT;
        i32 spellSpacing = 38;
        for (i32 i = 0; i < SPELL_ICON_COUNT; ++i) {
            m_spellIcons[i] = new iconWidget(
                spellX, spellY, spellWidth, spellHeight, 0x8a7 + i,
                "spellint.def", ACTIVE_SPELL_EMPTY_FRAME);
            Widgets.push_back(m_spellIcons[i]);
            spellY += spellSpacing;
        }
        m_spellText = new textWidget(
            15, 7, spellWidth, spellHeight, "", "tiny.fnt", font::PRIMARY,
            0x8aa, font::CENTER_JUSTIFIED);
    }

    Widgets.push_back(m_spellText);
    m_parts = Era::extendPanel(Widgets, view_level == TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE);
    for (std::vector<widget*>::iterator current = Widgets.begin();
         current != Widgets.end(); ++current) {
        widget* w = *current;
        if (w)
            w->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        AddWidget(w, APPEND_PRIORITY);
    }
    m_shown = false;
}

// While the parent is still open its input list refers to all the
// widgets, including those hidden by the extra spell slots.
void TCombatCreatureSubWindow::detach()
{
    UnShow();
    for (i32 i = Widgets.size(); i > 0; --i)
        RemoveWidget(Widgets[i - 1]);
}

TCombatCreatureSubWindow::~TCombatCreatureSubWindow()
{
    Era::releasePanel(m_parts);
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        widget* w = *it;
        if (w)
            delete w;
    }
}

void TCombatCreatureSubWindow::Update(const army& info, const hero* owner)
{
    i32 gamePos;
    char buffer[64];

    if (owner != NULL)
        gamePos = owner->playerOwner;
    else
        gamePos = gpGame->GetLocalPlayerGamePos();
    m_backgroundWidget->SetPlayerPaletteColors(gamePos);

    if (m_viewLevel == TCombatOptionsWindow::CREATURE_INFO_LEVEL_VERBOSE) {
        m_creatureIcon->SetIconFrame(info.armyType + CREATURE_PORTRAIT_FIRST_FRAME);
        const TCreatureTypeTraits& normal_traits =
            akCreatureTypeTraits[info.armyType];

        bool canShoot = info.can_shoot(NULL);
        i32 attack = info.get_adjusted_attack(NULL, canShoot);
        i32 defense = info.get_adjusted_defense(NULL, true);
        if (canShoot)
            attack = max(attack, info.get_adjusted_attack(NULL, false));

        sprintf(buffer, "%d(%d)", normal_traits.attackSkill, attack);
        m_attackText->SetText(buffer);
        sprintf(buffer, "%d(%d)", normal_traits.defenseSkill, defense);
        m_defenseText->SetText(buffer);

        // Retail bug: A Ballista's damage is shown without the hero's Attack
        // skill, which multiplies the real damage and the figure in the
        // creature window.
        if (info.sMonInfo.damageLowBound != info.sMonInfo.damageHighBound) {
            sprintf(buffer, "%d-%d", info.sMonInfo.damageLowBound,
                    info.sMonInfo.damageHighBound);
        } else {
            sprintf(buffer, "%d", info.sMonInfo.damageLowBound);
        }
        m_damageText->SetText(buffer);

        sprintf(buffer, "%d", info.sMonInfo.hitPoints);
        m_healthText->SetText(buffer);

        m_moraleIcon->SetIconFrame(info.GetMorale(true) + MORALE_LUCK_NEUTRAL_FRAME);
        m_luckIcon->SetIconFrame(info.GetLuck(true) + MORALE_LUCK_NEUTRAL_FRAME);

        Era::countText(buffer,
                info.numTroopsToShowOverride != army::NO_TROOP_COUNT_OVERRIDE
                    ? info.numTroopsToShowOverride
                    : info.numTroops);
        m_countText->SetText(buffer);
    }

    u32 spell = max(
        0, static_cast<i32>(info.SpellInfluenceQueue.size()) - SPELL_ICON_COUNT);
    for (i32 icon = 0; icon < SPELL_ICON_COUNT; ++icon) {
        if (spell < info.SpellInfluenceQueue.size()) {
            m_spellIcons[icon]->SetIconFrame(
                info.SpellInfluenceQueue[spell] + ACTIVE_SPELL_FIRST_FRAME);
        } else {
            m_spellIcons[icon]->SetIconFrame(ACTIVE_SPELL_EMPTY_FRAME);
        }
        ++spell;
    }

    if (info.SpellInfluenceQueue.size() == 0)
        m_spellText->SetText((*GameText)[GENERAL_TEXT_NO_ACTIVE_SPELLS]);
    else
        m_spellText->SetText("");
    Era::fillPanel(m_parts, info, owner);
}

void TCombatCreatureSubWindow::Show()
{
    if (m_shown)
        return;
    SaveBackground();
    for (std::vector<widget*>::iterator current = Widgets.begin();
         current != Widgets.end(); ++current) {
        widget* w = *current;
        if (w)
            w->status |= widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
    }
    Era::showPanel(m_parts);
    Draw(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    updateScreen(0);
    m_shown = true;
}

void TCombatCreatureSubWindow::UnShow()
{
    if (!m_shown)
        return;
    for (std::vector<widget*>::iterator current = Widgets.begin();
         current != Widgets.end(); ++current) {
        widget* w = *current;
        if (w)
            w->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    }
    m_shown = false;
    // Retail bug: the original puts back what it saved: stacks, shades and
    // chat as they were when the panel appeared. Beside the battle window
    // nothing changes behind a panel, and what it saved is right.
    if (!TCombatWindow::HeroPanelsBeside()) {
        Bitmap16Bit scene(gScreen.width, gScreen.height);
        gpCombatManager->ComposeScene(&scene);
        ReplaceBackground(scene);
    }
    RestoreBackground();
}
