#include "text.h"
#include "va.h"

#include "combatcontrolsubwindow.h"

#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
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
#include "winmgr.h"

// Rows 0..3 and 6..8 of gCombatWindowHelp serve both control bars.
// The combat log uses rows 4 and 5, and the placement buttons use 9 and 10.
// Two human players disable Auto Combat through the parent window.
VA(0x0046b610, 0x570)
DC_ADDRESS(0x064a84, 0x468)
MAC_ADDRESS(0x07765c, 0x894)
DC_LOC(44, 73)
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

    button* b = new button(54, 5, 48, 36,
        TCombatWindow::COMBAT_SURRENDER_ID, "icm001.def");
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_SURRENDER].Rollover,
        gCombatWindowHelp[COMBAT_HELP_SURRENDER].RightClick, true);
    b->set_hotkey(KEYCODE_S);
    Widgets.push_back(b);

    b = new button(105, 5, 48, 36,
        TCombatWindow::COMBAT_RETREAT_ID, "icm002.def");
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_RETREAT].Rollover,
        gCombatWindowHelp[COMBAT_HELP_RETREAT].RightClick, true);
    b->set_hotkey(KEYCODE_R);
    Widgets.push_back(b);

    b = new button(3, 5, 48, 36,
        TCombatWindow::COMBAT_OPTIONS_ID, "icm003.def");
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_OPTIONS].Rollover,
        gCombatWindowHelp[COMBAT_HELP_OPTIONS].RightClick, true);
    b->set_hotkey(KEYCODE_O);
    Widgets.push_back(b);

    b = new button(156, 5, 48, 36,
        TCombatWindow::COMBAT_AUTO_COMBAT_ID, "icm004.def");
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_AUTO_COMBAT].Rollover,
        gCombatWindowHelp[COMBAT_HELP_AUTO_COMBAT].RightClick, true);
    b->set_hotkey(KEYCODE_A);
    Widgets.push_back(b);

    b = new button(645, 5, 48, 36,
        TCombatWindow::COMBAT_CAST_SPELL_ID, "icm005.def");
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_CAST_SPELL].Rollover,
        gCombatWindowHelp[COMBAT_HELP_CAST_SPELL].RightClick, true);
    b->set_hotkey(KEYCODE_C);
    Widgets.push_back(b);

    b = new button(696, 5, 48, 36,
        TCombatWindow::COMBAT_WAIT_ID, "icm006.def");
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_WAIT].Rollover,
        gCombatWindowHelp[COMBAT_HELP_WAIT].RightClick, true);
    b->set_hotkey(KEYCODE_W);
    Widgets.push_back(b);

    b = new button(747, 5, 48, 36,
        TCombatWindow::COMBAT_DEFEND_ID, "icm007.def");
    b->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_DEFEND].Rollover,
        gCombatWindowHelp[COMBAT_HELP_DEFEND].RightClick, true);
    b->set_hotkey(KEYCODE_D);
    b->set_hotkey(KEYCODE_SPACE);
    Widgets.push_back(b);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }

    if (gpCombatManager->IsHuman[COMBAT_ATTACKER]
        && gpCombatManager->IsHuman[COMBAT_DEFENDER])
        parent->WidgetSetStatus(TCombatWindow::COMBAT_AUTO_COMBAT_ID,
                                widget::WIDGET_DIMMED_NODRAW);
}

VA_COMPGEN(0x0046bb80, 0x21, SCALAR_DELETING_DTOR, type_combat_sub_window)

VA(0x0046bbb0, 0x78)
DC_ADDRESS(0x064eec, 0x74)
MAC_ADDRESS(0x077ef0, 0xcc)
OD_ADDRESS(0x4c0cd0, 0xc3)
DC_LOC(122, 11)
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

// Evidence: Dreamcast retains both empty bodies. The two scroll
// arguments are long.
DC_ADDRESS(0x064f60, 0x4)
DC_LOC(136, 2)  // DC stub
void type_combat_sub_window::set_rollover(const char*)
{
}

DC_ADDRESS(0x064f64, 0x4)
DC_LOC(140, 2)  // DC stub
void type_combat_sub_window::set_rollover_buttons(long, long)
{
}

VA(0x0046bf90, 0xB2)
DC_ADDRESS(0x064f68, 0x64)
MAC_ADDRESS(0x077fc4, 0xdc)
OD_ADDRESS(0x4c0e10, 0xea)
DC_LOC(148, 21)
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
VA(0x0046bc30, 0x26D)
DC_ADDRESS(0x064fcc, 0x278)
MAC_ADDRESS(0x0780a0, 0x3f8)
OD_ADDRESS(0x4c0f40, 0x2c7)
DC_LOC(177, 38)
TCombatControlSubWindow::TCombatControlSubWindow(heroWindow* parent)
    : type_combat_sub_window(parent, "cbar.pcx")
{
    std::vector<widget*> new_widgets;

    m_rolloverWidget = new bitmapBackedTextWidget(214, 7, 400, 32, "",
        "smalfont.fnt", "cRollovr.pcx", font::PRIMARY,
        TCombatWindow::COMBAT_ROLLOVER_ID,
        font::CENTER_JUSTIFIED, widget::TEXT_WIDGET);
    m_rolloverWidget->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_ROLLOVER].Rollover,
        gCombatWindowHelp[COMBAT_HELP_ROLLOVER].RightClick, true);
    new_widgets.push_back(m_rolloverWidget);

    m_logScrollUpButton = new type_func_button(624, 5, 18, 17,
        TCombatWindow::COMBAT_LOG_SCROLL_UP_ID,
        "ComSlide.def", TCombatWindow::scroll_up);
    m_logScrollUpButton->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].Rollover,
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].RightClick, true);
    m_logScrollUpButton->set_disabled_frame(SLIDER_DECREASE_PRESSED);
    m_logScrollUpButton->set_hotkey(KEYCODE_UP);
    new_widgets.push_back(m_logScrollUpButton);

    m_logScrollDownButton = new type_func_button(624, 24, 18, 17,
        TCombatWindow::COMBAT_LOG_SCROLL_DOWN_ID,
        "ComSlide.def", TCombatWindow::scroll_down,
        SLIDER_INCREASE_FRAME, SLIDER_INCREASE_PRESSED);
    m_logScrollDownButton->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].Rollover,
        gCombatWindowHelp[COMBAT_HELP_LOG_SCROLL].RightClick, true);
    m_logScrollDownButton->set_hotkey(KEYCODE_DOWN);
    m_logScrollDownButton->set_disabled_frame(SLIDER_INCREASE_PRESSED);
    new_widgets.push_back(m_logScrollDownButton);

    for (widget** it = new_widgets.begin(); it != new_widgets.end(); ++it) {
        Widgets.push_back(*it);
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
    }

    m_logScrollUpButton->send_message(widget::WIDGET_SET_STATUS,
        widget::WIDGET_DIMMED);
    m_logScrollDownButton->send_message(widget::WIDGET_SET_STATUS,
        widget::WIDGET_DIMMED);
}

VA_COMPGEN(0x0046bea0, 0x21, SCALAR_DELETING_DTOR, TCombatControlSubWindow)

VA(0x0046bed0, 0x78)
DC_ADDRESS(0x065244, 0x2c)
MAC_ADDRESS(0x07851c, 0x60)
OD_ADDRESS(0x4c1340, 0x24)
DC_LOC(222, 2)
TCombatControlSubWindow::~TCombatControlSubWindow()
{
}

DC_ADDRESS(0x065270, 0x4)
DC_LOC(227, 20)  // DC stub
void TCombatControlSubWindow::set_rollover_buttons(long, long)
{
}

VA(0x0046bf50, 0x32)
DC_ADDRESS(0x065274, 0x24)
MAC_ADDRESS(0x078580, 0x5c)  // vtable 0x63d420 slot 1 + rollover widget at +0x34
OD_ADDRESS(0x4c1390, 0x44)
DC_LOC(249, 5)
void TCombatControlSubWindow::set_rollover(const char* new_text)
{
    m_rolloverWidget->SetText(new_text);
    m_rolloverWidget->send_message(widget::WIDGET_DRAW, 0);
    m_rolloverWidget->force_update();
}

// SoD 3.1 calls the base at 0x4c13ff. Complete folds both bodies at 0x46bf90.
DC_ADDRESS(0x065298, 0x10)
MAC_ADDRESS(0x0785dc, 0x20)
DC_LOC(261, 12)
void TCombatControlSubWindow::DisableAllButtons()
{
    type_combat_sub_window::DisableAllButtons();
}

VA(0x0046c050, 0x18C)
DC_ADDRESS(0x0652a8, 0x1a4)
MAC_ADDRESS(0x0785fc, 0x2d8)
OD_ADDRESS(0x4c1420, 0x1cc)
DC_LOC(282, 27)
TCombatPlacementSubWindow::TCombatPlacementSubWindow(heroWindow* parent)
    : type_combat_sub_window(parent, "CoPlacbr.pcx")
{
    std::vector<widget*> new_widgets;

    // Ending placement uses the same number as DIALOG_RETURN_OK.
    widget* new_widget = new button(213, 4, 198, 36,
        TCombatWindow::COMBAT_PLACEMENT_NEXT_ID, "ICM011.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_SPACE);
    new_widget->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_PLACEMENT_NEXT].Rollover,
        gCombatWindowHelp[COMBAT_HELP_PLACEMENT_NEXT].RightClick, true);
    new_widgets.push_back(new_widget);

    new_widget = new button(419, 4, 198, 36,
        TCombatWindow::COMBAT_END_PLACEMENT_ID, "ICM012.def",
        button::eButtonNormal, button::eButtonSelected, false, KEYCODE_ENTER);
    new_widget->set_help_text(
        gCombatWindowHelp[COMBAT_HELP_END_PLACEMENT].Rollover,
        gCombatWindowHelp[COMBAT_HELP_END_PLACEMENT].RightClick, true);
    new_widgets.push_back(new_widget);

    for (widget** it = new_widgets.begin(); it != new_widgets.end(); ++it) {
        widget* w = *it;
        if (w) {
            Widgets.push_back(w);
            AddWidget(w, APPEND_PRIORITY);
        }
    }
}

VA_COMPGEN(0x0046c1e0, 0x21, SCALAR_DELETING_DTOR, TCombatPlacementSubWindow)

VA(0x0046c210, 0x78)
DC_ADDRESS(0x06544c, 0x2c)
MAC_ADDRESS(0x0788d4, 0x60)
OD_ADDRESS(0x4c16b0, 0x24)
DC_LOC(317, 2)
TCombatPlacementSubWindow::~TCombatPlacementSubWindow()
{
}

VA(0x0046c290, 0xD6)
DC_ADDRESS(0x065478, 0x28)
MAC_ADDRESS(0x078934, 0x50)
OD_ADDRESS(0x4c16e0, 0x45)
DC_LOC(327, 8)
void TCombatPlacementSubWindow::DisableAllButtons()
{
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_PLACEMENT_NEXT_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_END_PLACEMENT_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    type_combat_sub_window::DisableAllButtons();
}

VA(0x0046c370, 0x7FC)
DC_ADDRESS(0x0654a0, 0x638)
MAC_ADDRESS(0x078984, 0xd0c)
OD_ADDRESS(0x4c1740, 0x936)
DC_LOC(343, 54)
TCombatHeroSubWindow::TCombatHeroSubWindow(
    int x, int y, int w, int h, heroWindow* parent)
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
VA_COMPGEN(0x0046cb70, 0x21, SCALAR_DELETING_DTOR, TCombatHeroSubWindow)

VA(0x0046cba0, 0x6B)
DC_ADDRESS(0x065ad8, 0x68)
MAC_ADDRESS(0x079690, 0xb0)
DC_LOC(407, 11)
TCombatHeroSubWindow::~TCombatHeroSubWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        widget* w = *it;
        if (w)
            delete w;
    }
}

VA(0x0046cc10, 0x1D7)
DC_ADDRESS(0x065b40, 0x144)
MAC_ADDRESS(0x079740, 0x29c)
DC_LOC(428, 31)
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

VA(0x0046cdf0, 0x74)
DC_ADDRESS(0x065c84, 0x74)
MAC_ADDRESS(0x0799dc, 0xd0)
DC_LOC(472, 39)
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
    // DC refreshes the whole combat area; Complete posts this
    // subwindow rectangle with width + 1.
    gpWindowManager->UpdateScreen(
        X + ParentWindow->x, Y + ParentWindow->y, Width + 1, Height);
    m_shown = true;
}

VA(0x0046ce70, 0x3A)
DC_ADDRESS(0x065cf8, 0xc4)
MAC_ADDRESS(0x079aac, 0x80)
DC_LOC(523, 25)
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
    RestoreBackground();
    m_shown = false;
}

// Each layout has its own spell icon origins and spacing. Both finish with
// a text overlay for the case where no spells are active.
//
// Evidence: SoD 3.1 passes each caption lookup straight to sprintf at 0x4c2800.
// The two sets of icon dimensions and positions are stored at 0x4c3126
// and 0x4c331f.
VA(0x0046ceb0, 0xCD1)
DC_ADDRESS(0x065dbc, 0x824)
MAC_ADDRESS(0x079b2c, 0x10ec)  // roster order + vtable 0x63d444 + CCrPop/SpellInf
DC_LOC(562, 94)
TCombatCreatureSubWindow::TCombatCreatureSubWindow(
    int x, int y, int w, int h, heroWindow* parent, int view_level)
    : TSubWindow(x, y, w, h, parent), m_viewLevel(view_level)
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

        int spellX = 15;
        int spellY = 169;
        int spellWidth = ACTIVE_SPELL_ICON_WIDTH;
        int spellHeight = ACTIVE_SPELL_ICON_HEIGHT;
        int spellSpacing = 38;
        for (int i = 0; i < SPELL_ICON_COUNT; ++i) {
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

        int spellX = 15;
        int spellY = 7;
        int spellWidth = ACTIVE_SPELL_ICON_WIDTH;
        int spellHeight = ACTIVE_SPELL_ICON_HEIGHT;
        int spellSpacing = 38;
        for (int i = 0; i < SPELL_ICON_COUNT; ++i) {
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
    for (std::vector<widget*>::iterator current = Widgets.begin();
         current != Widgets.end(); ++current) {
        widget* w = *current;
        if (w)
            w->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        AddWidget(w, APPEND_PRIORITY);
    }
    m_shown = false;
}

VA_COMPGEN(0x0046db90, 0x21, SCALAR_DELETING_DTOR, TCombatCreatureSubWindow)

VA(0x0046dbc0, 0x6B)
DC_ADDRESS(0x0665e0, 0x68)
MAC_ADDRESS(0x07ac18, 0xb0)
DC_LOC(666, 11)
TCombatCreatureSubWindow::~TCombatCreatureSubWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        widget* w = *it;
        if (w)
            delete w;
    }
}

VA(0x0046dc30, 0x2C2)
DC_ADDRESS(0x066648, 0x2a0)
MAC_ADDRESS(0x07acc8, 0x3b4)  // roster order + "%d(%d)" pair + the three spell icons
DC_LOC(688, 74)
void TCombatCreatureSubWindow::Update(const army& info, const hero* owner)
{
    int gamePos;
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
        long attack = info.get_adjusted_attack(NULL, canShoot);
        int defense = info.get_adjusted_defense(NULL, true);
        if (canShoot)
            attack = max(attack, info.get_adjusted_attack(NULL, false));
        // Dead in retail (never read; SoD 3.1 /Od 0x4c3a79, unconfirmed in Complete):
        // The base attack and a second integer cleared beside it.
        int stackAttack = info.sMonInfo.attackSkill;
        int unused = 0;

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

        sprintf(buffer, "%d",
                info.numTroopsToShowOverride != army::NO_TROOP_COUNT_OVERRIDE
                    ? info.numTroopsToShowOverride
                    : info.numTroops);
        m_countText->SetText(buffer);
    }

    unsigned int spell = max(
        0, static_cast<int>(info.SpellInfluenceQueue.size()) - SPELL_ICON_COUNT);
    for (int icon = 0; icon < SPELL_ICON_COUNT; ++icon) {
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
}

VA(0x0046df00, 0x73)
DC_ADDRESS(0x0668e8, 0x88)
MAC_ADDRESS(0x07b07c, 0xcc)
DC_LOC(773, 35)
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
    Draw(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
    // SoD 3.1 calls the window manager at 0x4c3e9c. Dreamcast calls
    // the combat manager at 0x6695c.
    gpWindowManager->UpdateScreen(
        X + ParentWindow->x, Y + ParentWindow->y, Width, Height);
    m_shown = true;
}

VA(0x0046df80, 0x3A)
DC_ADDRESS(0x066970, 0x84)
MAC_ADDRESS(0x07b148, 0x80)
DC_LOC(820, 26)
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
    RestoreBackground();
    m_shown = false;
}

VA_COMPGEN(0x0046a650, 0x26, VECTOR_DTOR, widget)

VA_COMPGEN(0x004491c0, 0x69, DEQUE_CONST_ITERATOR_ADD, SpellID)
