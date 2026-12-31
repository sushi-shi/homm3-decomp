#include "text.h"

#include "combatcontrolsubwindow.h"

#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
#include "era_specialist.h"
#include "combatoptionswindow.h"
#include "combatwindow.h"
#include "game.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "slider.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "window.h"
#include "era_buttons.h"
#include "winmgr.h"
#include "era.h"
#include "era_repairs.h"
#include "era_attack_choice.h"
#include "era_battle_panel.h"
#include "era_frame.h"

// Rows 0..3 and 6..8 of gCombatWindowHelp serve both control bars.
// The combat log uses rows 4 and 5, and the placement buttons use 9 and 10.
// Two human players disable Auto Combat through the parent window.
type_combat_sub_window::type_combat_sub_window(
    heroWindow* parent, const char* background_sprite_name)
    : TSubWindow(0, COMBAT_AREA_HEIGHT, SCREEN_WIDTH,
                 SCREEN_HEIGHT - COMBAT_AREA_HEIGHT, parent)
{
    m_rolloverWidget = NULL;
    Widgets.reserve(10);

    bitmapBorder* background = new bitmapBorder(
        0, 0, SCREEN_WIDTH, SCREEN_HEIGHT - COMBAT_AREA_HEIGHT,
        TCombatWindow::COMBAT_CONTROL_BACKGROUND_ID,
        background_sprite_name, widget::BITMAP_BORDER);
    if (gpCombatManager->iPlayer[gpCombatManager->currControl] >= 0)
        background->SetPlayerPaletteColors(
            gpCombatManager->iPlayer[gpCombatManager->currControl]);
    else
        background->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(background);

    // GEM moves the buttons together for the choice of the attack.
    const bool choice = Era::attackButton();
    button* b = new button(choice ? 51 : 54, 5, choice ? 44 : 48, 36,
        TCombatWindow::COMBAT_SURRENDER_ID, Era::battleButton("icm001.def", "icm001q.def"));
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_SURRENDER].Rollover,
        gCombatWindowHelp[COMBAT_HELP_SURRENDER].RightClick, true);
    b->set_hotkey(KEYCODE_S);
    Widgets.push_back(b);

    b = new button(choice ? 98 : 105, 5, choice ? 44 : 48, 36,
        TCombatWindow::COMBAT_RETREAT_ID, Era::battleButton("icm002.def", "icm002q.def"));
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_RETREAT].Rollover,
        gCombatWindowHelp[COMBAT_HELP_RETREAT].RightClick, true);
    b->set_hotkey(KEYCODE_R);
    Widgets.push_back(b);

    b = new button(choice ? 4 : 3, 5, choice ? 44 : 48, 36,
        TCombatWindow::COMBAT_OPTIONS_ID, Era::battleButton("icm003.def", "icm003q.def"));
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_OPTIONS].Rollover,
        gCombatWindowHelp[COMBAT_HELP_OPTIONS].RightClick, true);
    b->set_hotkey(KEYCODE_O);
    Widgets.push_back(b);

    b = new button(choice ? 145 : 156, 5, choice ? 44 : 48, 36,
        TCombatWindow::COMBAT_AUTO_COMBAT_ID, Era::battleButton("icm004.def", "icm004q.def"));
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_AUTO_COMBAT].Rollover,
        gCombatWindowHelp[COMBAT_HELP_AUTO_COMBAT].RightClick, true);
    b->set_hotkey(KEYCODE_A);
    Widgets.push_back(b);

    b = new button(choice ? 611 : 645, 5, choice ? 44 : 48, 36,
        TCombatWindow::COMBAT_CAST_SPELL_ID, Era::battleButton("icm005.def", "icm005q.def"));
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_CAST_SPELL].Rollover,
        gCombatWindowHelp[COMBAT_HELP_CAST_SPELL].RightClick, true);
    b->set_hotkey(KEYCODE_C);
    Widgets.push_back(b);

    b = new button(choice ? 705 : 696, 5, choice ? 44 : 48, 36,
        TCombatWindow::COMBAT_WAIT_ID, Era::battleButton("icm006.def", "icm006q.def"));
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_WAIT].Rollover,
        gCombatWindowHelp[COMBAT_HELP_WAIT].RightClick, true);
    b->set_hotkey(KEYCODE_W);
    Widgets.push_back(b);

    // ChooseAttack inserts this before Defend in the common bar (0x46B664).
    // During deployment the button remains visible but has no action.
    if (choice) {
        button* icon = new button(658, 4, 44, 36, TCombatWindow::COMBAT_ATTACK_CHOICE_ID,
            Era::attackChoiceIcon(), button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ALT);
        icon->set_help_text(Era::attackChoiceText(false), Era::attackChoiceText(true), true);
        Widgets.push_back(icon);
    }

    b = new button(choice ? 752 : 747, 5, choice ? 44 : 48, 36,
        TCombatWindow::COMBAT_DEFEND_ID, Era::battleButton("icm007.def", "icm007q.def"));
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_DEFEND].Rollover,
        gCombatWindowHelp[COMBAT_HELP_DEFEND].RightClick, true);
    b->set_hotkey(KEYCODE_D);
    b->set_hotkey(KEYCODE_SPACE);
    Widgets.push_back(b);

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
    gpWindowManager->UpdateScreen(X, Y, Width, Height);
}

// Keep even null entries in Widgets, but register only live widgets.
// The placement bar skips null entries in both lists.
TCombatControlSubWindow::TCombatControlSubWindow(heroWindow* parent)
    : type_combat_sub_window(parent, "cbar.pcx")
{
    std::vector<widget*> new_widgets;

    m_rolloverWidget = new bitmapBackedTextWidget(Era::attackButton() ? 194 : 214, 7, Era::attackButton() ? 390 : 400, 32, "",
        "smalfont.fnt", "cRollovr.pcx", font::PRIMARY,
        TCombatWindow::COMBAT_ROLLOVER_ID,
        font::CENTER_JUSTIFIED, widget::TEXT_WIDGET);
    m_rolloverWidget->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_ROLLOVER].Rollover,
        gCombatWindowHelp[COMBAT_HELP_ROLLOVER].RightClick, true);
    new_widgets.push_back(m_rolloverWidget);

    m_logScrollUpButton = new type_func_button(Era::attackButton() ? 590 : 624, 5, 18, 17,
        TCombatWindow::COMBAT_LOG_SCROLL_UP_ID,
        "ComSlide.def", TCombatWindow::scroll_up);
    m_logScrollUpButton->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].Rollover,
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].RightClick, true);
    m_logScrollUpButton->set_disabled_frame(SLIDER_DECREASE_PRESSED);
    m_logScrollUpButton->set_hotkey(KEYCODE_UP);
    new_widgets.push_back(m_logScrollUpButton);

    m_logScrollDownButton = new type_func_button(Era::attackButton() ? 590 : 624, 24, 18, 17,
        TCombatWindow::COMBAT_LOG_SCROLL_DOWN_ID,
        "ComSlide.def", TCombatWindow::scroll_down,
        SLIDER_INCREASE_FRAME, SLIDER_INCREASE_PRESSED);
    m_logScrollDownButton->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].Rollover,
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].RightClick, true);
    m_logScrollDownButton->set_hotkey(KEYCODE_DOWN);
    m_logScrollDownButton->set_disabled_frame(SLIDER_INCREASE_PRESSED);
    new_widgets.push_back(m_logScrollDownButton);

    for (std::vector<widget*>::iterator it = new_widgets.begin(); it != new_widgets.end(); ++it) {
        Widgets.push_back(*it);
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }

    m_logScrollUpButton->send_message(widget::WIDGET_SET_STATUS,
        widget::WIDGET_DIMMED);
    m_logScrollDownButton->send_message(widget::WIDGET_SET_STATUS,
        widget::WIDGET_DIMMED);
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

TCombatPlacementSubWindow::TCombatPlacementSubWindow(heroWindow* parent)
    : type_combat_sub_window(parent, "CoPlacbr.pcx")
{
    std::vector<widget*> new_widgets;

    // Ending placement uses the same number as DIALOG_RETURN_OK.
    widget* new_widget = new button(Era::attackButton() ? 192 : 213, 4, 198, 36,
        TCombatWindow::COMBAT_PLACEMENT_NEXT_ID, "ICM011.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_SPACE);
    new_widget->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_PLACEMENT_NEXT].Rollover,
        gCombatWindowHelp[COMBAT_HELP_PLACEMENT_NEXT].RightClick, true);
    new_widgets.push_back(new_widget);

    new_widget = new button(Era::attackButton() ? 398 : 419, 4, Era::attackButton() ? 188 : 198, 36,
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
    i32 x, i32 y, i32 w, i32 h, heroWindow* parent)
    : TSubWindow(x, y, w, h, parent)
{
    Widgets.reserve(12);

    m_backgroundWidget = new bitmapBorder(
        0, 0, 78, 202, 0x834, "CHrPop.pcx", widget::BITMAP_BORDER);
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
    for (std::vector<widget*>::iterator current = Widgets.begin();
         current != Widgets.end(); ++current) {
        widget* w = *current;
        if (w)
            w->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    }
    m_shown = false;
    // Retail bug: the original puts back what it saved: stacks, shades and
    // chat as they were when the panel appeared.
    Bitmap16Bit scene(SCREEN_WIDTH, SCREEN_HEIGHT);
    gpCombatManager->ComposeScene(&scene);
    ReplaceBackground(scene);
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
    // chat as they were when the panel appeared.
    Bitmap16Bit scene(SCREEN_WIDTH, SCREEN_HEIGHT);
    gpCombatManager->ComposeScene(&scene);
    ReplaceBackground(scene);
    RestoreBackground();
}
