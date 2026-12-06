#include "text.h"

#include "combatcontrolsubwindow.h"

#include "border.h"
#include "button.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "game.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "terrain.h"
#include "textresource.h"
#include "textwdgt.h"
#include "widget.h"
#include "window.h"
#include "winmgr.h"

// The combat sub-window family's help-text table. The eleven-row extent is
// a floor rather than a measured end.

// It is an 800x44 strip at (0, 556) with a ten-slot reserve, a
// bitmapBorder over the caller's sprite and SEVEN buttons -
// 'icm001.def'..'icm007.def', all 48x36 on row 5, ids 0x7d1..0x7d4 then
// 0x7d8..0x7da. The four-id gap is real: 0x7d5/0x7d6/0x7d7 belong to
// TCombatControlSubWindow's rollover strip and its two log arrows, which is
// why these are seven literal ids and not one incrementing local.

// rolloverWidget is nulled here, in the body, which makes the member the
// base's rather than TCombatControlSubWindow's.

// The tail dims 0x7d4 through the PARENT window rather than through this
// sub-window, and only when both sides are AI.
type_combat_sub_window::type_combat_sub_window(
    heroWindow* parent, const char* background_sprite_name)
    : TSubWindow(0, 556, 800, 44, parent)
{
    m_rolloverWidget = NULL;
    Widgets.reserve(10);

    bitmapBorder* background = new bitmapBorder(0, 0, 800, 44, 0x7d0,
        background_sprite_name, 0x800);
    int gamePos = gpCombatManager->iPlayer[gpCombatManager->currControl];
    if (gamePos >= 0)
        background->SetPlayerPaletteColors(gamePos);
    else
        background->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(background);

    // The hotkeys are scancodes: S, R, O, A, C, W, then D and SPACE.
    button* b = new button(54, 5, 48, 36,
        TCombatWindow::COMBAT_LEFT_COMMAND_0_ID, "icm001.def",
        0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[0].Rollover,
        gCombatWindowHelp[0].RightClick, true);
    b->set_hotkey(KEYCODE_S);
    Widgets.push_back(b);

    b = new button(105, 5, 48, 36,

        TCombatWindow::COMBAT_LEFT_COMMAND_1_ID, "icm002.def", 0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[1].Rollover,
        gCombatWindowHelp[1].RightClick, true);
    b->set_hotkey(KEYCODE_R);
    Widgets.push_back(b);

    b = new button(3, 5, 48, 36,

        TCombatWindow::COMBAT_LEFT_COMMAND_2_ID, "icm003.def", 0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[2].Rollover,
        gCombatWindowHelp[2].RightClick, true);
    b->set_hotkey(KEYCODE_O);
    Widgets.push_back(b);

    b = new button(156, 5, 48, 36,

        TCombatWindow::COMBAT_LEFT_COMMAND_3_ID, "icm004.def", 0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[3].Rollover,
        gCombatWindowHelp[3].RightClick, true);
    b->set_hotkey(KEYCODE_A);
    Widgets.push_back(b);

    b = new button(645, 5, 48, 36,

        TCombatWindow::COMBAT_RIGHT_COMMAND_0_ID, "icm005.def", 0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[6].Rollover,
        gCombatWindowHelp[6].RightClick, true);
    b->set_hotkey(KEYCODE_C);
    Widgets.push_back(b);

    b = new button(696, 5, 48, 36,

        TCombatWindow::COMBAT_RIGHT_COMMAND_1_ID, "icm006.def", 0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[7].Rollover,
        gCombatWindowHelp[7].RightClick, true);
    b->set_hotkey(KEYCODE_W);
    Widgets.push_back(b);

    b = new button(747, 5, 48, 36,

        TCombatWindow::COMBAT_RIGHT_COMMAND_2_ID, "icm007.def", 0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[8].Rollover,
        gCombatWindowHelp[8].RightClick, true);
    b->set_hotkey(KEYCODE_D);
    b->set_hotkey(KEYCODE_SPACE);
    Widgets.push_back(b);

    for (widget** it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
    }

    if (gpCombatManager->IsHuman[0] && gpCombatManager->IsHuman[1])
        parent->WidgetSetStatus(TCombatWindow::COMBAT_LEFT_COMMAND_3_ID,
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

// The combat control bar: the rollover strip and the two message-log arrows.
// Same family shape as the placement bar below - with three differences
//   * the tail loop pushes unconditionally and only guards AddWidget, where
//     the placement bar's loop wraps both calls in one `if`;
//   * the two arrows' handlers are address-taken only.

void type_combat_sub_window::set_rollover(const char*)
{
}

void type_combat_sub_window::set_rollover_buttons(long, long)
{
}

TCombatControlSubWindow::TCombatControlSubWindow(heroWindow* parent)
    : type_combat_sub_window(parent, "cbar.pcx")
{
    std::vector<widget*> new_widgets;

    m_rolloverWidget = new bitmapBackedTextWidget(214, 7, 400, 32, "",
        "smalfont.fnt", "cRollovr.pcx", font::PRIMARY,
        TCombatWindow::COMBAT_ROLLOVER_ID,
        font::CENTER_JUSTIFIED, 8);
    m_rolloverWidget->set_help_text(gCombatWindowHelp[4].Rollover,
        gCombatWindowHelp[4].RightClick, true);
    new_widgets.push_back(m_rolloverWidget);

    m_logScrollUpButton = new type_func_button(624, 5, 18, 17,
        TCombatWindow::COMBAT_LOG_SCROLL_UP_ID,
        "ComSlide.def", TCombatWindow::scroll_up, 0, 1);
    m_logScrollUpButton->set_help_text(gCombatWindowHelp[5].Rollover,
        gCombatWindowHelp[5].RightClick, true);
    m_logScrollUpButton->set_disabled_frame(1);
    m_logScrollUpButton->set_hotkey(KEYCODE_KP_8);
    new_widgets.push_back(m_logScrollUpButton);

    m_logScrollDownButton = new type_func_button(624, 24, 18, 17,
        TCombatWindow::COMBAT_LOG_SCROLL_DOWN_ID,
        "ComSlide.def", TCombatWindow::scroll_down, 2, 3);
    m_logScrollDownButton->set_help_text(gCombatWindowHelp[5].Rollover,
        gCombatWindowHelp[5].RightClick, true);
    m_logScrollDownButton->set_hotkey(KEYCODE_KP_2);
    m_logScrollDownButton->set_disabled_frame(3);
    new_widgets.push_back(m_logScrollDownButton);

    for (widget** it = new_widgets.begin(); it != new_widgets.end(); ++it) {
        Widgets.push_back(*it);
        if (*it)
            AddWidget(*it, -1);
    }

    m_logScrollUpButton->send_message(widget::WIDGET_SET_STATUS,
        widget::WIDGET_DIMMED);
    m_logScrollDownButton->send_message(widget::WIDGET_SET_STATUS,
        widget::WIDGET_DIMMED);
}

TCombatControlSubWindow::~TCombatControlSubWindow()
{
}

void TCombatControlSubWindow::set_rollover_buttons(long, long)
{
}

void TCombatControlSubWindow::set_rollover(const char* new_text)
{
    m_rolloverWidget->SetText(new_text);
    m_rolloverWidget->send_message(widget::WIDGET_DRAW, 0);
    m_rolloverWidget->force_update();
}

void type_combat_sub_window::DisableAllButtons()
{
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_LEFT_COMMAND_0_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_LEFT_COMMAND_1_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_LEFT_COMMAND_2_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_LEFT_COMMAND_3_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_RIGHT_COMMAND_0_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_RIGHT_COMMAND_1_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_RIGHT_COMMAND_2_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                             heroWindow::MAX_WIDGET_ID);
    gpWindowManager->UpdateScreen(X, Y, Width, Height);
}

void TCombatControlSubWindow::DisableAllButtons()
{
    type_combat_sub_window::DisableAllButtons();
}

// The battlefield-placement bar: two buttons over the family base, the
// smallest of the family's constructors.
TCombatPlacementSubWindow::TCombatPlacementSubWindow(heroWindow* parent)
    : type_combat_sub_window(parent, "CoPlacbr.pcx")
{
    std::vector<widget*> buttons;

    // The two ids are TCombatWindow's placement commands. The hotkeys are
    // the SPACE and ENTER scancodes.
    widget* new_widget = new button(213, 4, 198, 36,
        TCombatWindow::COMBAT_PLACEMENT_COMMAND_0_ID, "ICM011.def",
        0, 1, false, 0x39, 2);
    new_widget->set_help_text(gCombatWindowHelp[9].Rollover,
        gCombatWindowHelp[9].RightClick, true);
    buttons.push_back(new_widget);

    new_widget = new button(419, 4, 198, 36,

        TCombatWindow::COMBAT_PLACEMENT_COMMAND_1_ID, "ICM012.def",
        0, 1, false, 0x1c, 2);
    new_widget->set_help_text(gCombatWindowHelp[10].Rollover,
        gCombatWindowHelp[10].RightClick, true);
    buttons.push_back(new_widget);

    for (widget** it = buttons.begin(); it != buttons.end(); ++it) {
        widget* w = *it;
        if (w) {
            Widgets.push_back(w);
            AddWidget(w, -1);
        }
    }
}

TCombatPlacementSubWindow::~TCombatPlacementSubWindow()
{
}

void TCombatPlacementSubWindow::DisableAllButtons()
{
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_PLACEMENT_COMMAND_0_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    ParentWindow->WidgetSetStatus(TCombatWindow::COMBAT_PLACEMENT_COMMAND_1_ID,
                                    widget::WIDGET_DIMMED_NODRAW);
    type_combat_sub_window::DisableAllButtons();
}

TCombatHeroSubWindow::TCombatHeroSubWindow(
    int x, int y, int w, int h, heroWindow* parent)
    : TSubWindow(x, y, w, h, parent)
{
    Widgets.reserve(12);

    m_backgroundWidget = new bitmapBorder(
        0, 0, 78, 202, 0x834, "CHrPop.pcx", 0x800);
    Widgets.push_back(m_backgroundWidget);
    m_portrait = new bitmapBorder(10, 6, 58, 64, 0x835, NULL, 0x800);
    Widgets.push_back(m_portrait);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_ATTACK_ABBREVIATION]);
    Widgets.push_back(new textWidget(
        9, 75, 60, 12, gText, "tiny.fnt", font::WHITE,
        0x836, font::LEFT_JUSTIFIED, 0, 8));
    m_attackText = new textWidget(
        9, 75, 60, 12, NULL, "tiny.fnt", font::WHITE,
        0x837, font::RIGHT_JUSTIFIED, 0, 8);
    Widgets.push_back(m_attackText);

    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_DEFENSE_ABBREVIATION));
    Widgets.push_back(new textWidget(
        9, 87, 60, 12, gText, "tiny.fnt", font::WHITE,
        0x838, font::LEFT_JUSTIFIED, 0, 8));
    m_defenseText = new textWidget(
        9, 87, 60, 12, NULL, "tiny.fnt", font::WHITE,
        0x839, font::RIGHT_JUSTIFIED, 0, 8);
    Widgets.push_back(m_defenseText);

    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_POWER_ABBREVIATION));
    Widgets.push_back(new textWidget(
        9, 99, 60, 12, gText, "tiny.fnt", font::WHITE,
        0x83a, font::LEFT_JUSTIFIED, 0, 8));
    m_powerText = new textWidget(
        9, 99, 60, 12, NULL, "tiny.fnt", font::WHITE,
        0x83b, font::RIGHT_JUSTIFIED, 0, 8);
    Widgets.push_back(m_powerText);

    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_KNOWLEDGE_ABBREVIATION));
    Widgets.push_back(new textWidget(
        9, 111, 60, 12, gText, "tiny.fnt", font::WHITE,
        0x83c, font::LEFT_JUSTIFIED, 0, 8));
    m_knowledgeText = new textWidget(
        9, 111, 60, 12, NULL, "tiny.fnt", font::WHITE,
        0x83d, font::RIGHT_JUSTIFIED, 0, 8);
    Widgets.push_back(m_knowledgeText);

    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_MORALE));
    Widgets.push_back(new textWidget(
        9, 131, 60, 12, gText, "tiny.fnt", font::PRIMARY,
        0x83e, font::LEFT_JUSTIFIED, 0, 8));
    m_moraleIcon = new iconWidget(
        47, 131, 22, 12, 0x83f, "imrls.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(m_moraleIcon);

    sprintf(gText, "%s:", GameText->GetText(GENERAL_TEXT_LUCK));
    Widgets.push_back(new textWidget(
        9, 143, 60, 12, gText, "tiny.fnt", font::PRIMARY,
        0x840, font::LEFT_JUSTIFIED, 0, 8));
    m_luckIcon = new iconWidget(
        47, 143, 22, 12, 0x841, "ilcks.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(m_luckIcon);

    m_manaText = new textWidget(
        7, 165, 64, 30, NULL, "tiny.fnt", font::WHITE,
        0x842, font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(m_manaText);

    for (std::vector<widget*>::iterator current = Widgets.begin();
         current != Widgets.end(); ++current) {
        widget* w = *current;
        if (w)
            w->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        AddWidget(w, -1);
    }

    m_shown = false;
}

// TCombatHeroSubWindow's own destructor deletes each widget but does NOT
// hand it to parentWindow->RemoveWidget first; it derives straight from
// TSubWindow.

TCombatHeroSubWindow::~TCombatHeroSubWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

void TCombatHeroSubWindow::Update(const hero& info, const hero* otherHero,
                                  bool on_cursed_ground)
{
    char buffer[64];
    hero& mutableInfo = const_cast<hero&>(info);

    m_backgroundWidget->SetPlayerPaletteColors(info.playerOwner);
    m_portrait->SetImage(akHeroTraits[info.portrait].m_large_portrait_name);

    sprintf(buffer, "%d", info.GetPrimarySkill(0));
    m_attackText->SetText(buffer);
    sprintf(buffer, "%d", info.GetPrimarySkill(1));
    m_defenseText->SetText(buffer);
    sprintf(buffer, "%d", info.GetPrimarySkill(2));
    m_powerText->SetText(buffer);
    sprintf(buffer, "%d", info.GetPrimarySkill(3));
    m_knowledgeText->SetText(buffer);

    m_moraleIcon->SetIconFrame(
        mutableInfo.GetMorale(otherHero, on_cursed_ground, true) + 3);
    m_luckIcon->SetIconFrame(
        mutableInfo.GetLuck(otherHero, on_cursed_ground, true) + 3);

    sprintf(buffer, "%s\n%d/%d", (*GameText)[GENERAL_TEXT_SPELL_POINTS_LABEL], info.mana,
            mutableInfo.GetMaxMana());
    m_manaText->SetText(buffer);
}

void TCombatHeroSubWindow::Show()
{
    if (!m_shown) {
        SaveBackground();
        for (std::vector<widget*>::iterator current = Widgets.begin();
             current != Widgets.end(); ++current) {
            if (*current)
                (*current)->status |= widget::WIDGET_ACTIVE |
                                      widget::WIDGET_DRAWN;
        }
        Draw(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        gpWindowManager->UpdateScreen(
            X + ParentWindow->x, Y + ParentWindow->y, Width + 1, Height);
        m_shown = true;
    }
}

void TCombatHeroSubWindow::UnShow()
{
    if (m_shown) {
        for (std::vector<widget*>::iterator current = Widgets.begin();
             current != Widgets.end(); ++current) {
            if (*current)
                (*current)->status &= ~(widget::WIDGET_ACTIVE |
                                        widget::WIDGET_DRAWN);
        }
        RestoreBackground();
        m_shown = false;
    }
}

// Its destructor is TCombatHeroSubWindow's delete-only loop over Widgets;
// both classes carry a one-slot table holding nothing but the destructor.

TCombatCreatureSubWindow::TCombatCreatureSubWindow(
    int x, int y, int w, int h, heroWindow* parent, int view_level)
    : TSubWindow(x, y, w, h, parent), m_viewLevel(view_level)
{
    Widgets.reserve(11);

    if (view_level == 1) {
        m_backgroundWidget = new bitmapBorder(
            0, 0, 78, 288, 0x898, "CCrPop.pcx", 0x800);
        Widgets.push_back(m_backgroundWidget);
        m_creatureIcon = new iconWidget(
            10, 6, 58, 64, 0x899, "TwCrPort.def", 0, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN);
        Widgets.push_back(m_creatureIcon);

        const char* attackName = (*GameText)[GENERAL_TEXT_ATTACK_ABBREVIATION];
        sprintf(gText, "%s:", attackName);
        Widgets.push_back(new textWidget(
            9, 75, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x89a, font::LEFT_JUSTIFIED, 0, 8));
        m_attackText = new textWidget(
            9, 75, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x89b, font::RIGHT_JUSTIFIED, 0, 8);
        Widgets.push_back(m_attackText);

        const char* defenseName = GameText->GetText(GENERAL_TEXT_DEFENSE_ABBREVIATION);
        sprintf(gText, "%s:", defenseName);
        Widgets.push_back(new textWidget(
            9, 87, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x89c, font::LEFT_JUSTIFIED, 0, 8));
        m_defenseText = new textWidget(
            9, 87, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x89d, font::RIGHT_JUSTIFIED, 0, 8);
        Widgets.push_back(m_defenseText);

        const char* damageName = GameText->GetText(GENERAL_TEXT_DAMAGE_ABBREVIATION);
        sprintf(gText, "%s:", damageName);
        Widgets.push_back(new textWidget(
            9, 99, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x89e, font::LEFT_JUSTIFIED, 0, 8));
        m_damageText = new textWidget(
            9, 99, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x89f, font::RIGHT_JUSTIFIED, 0, 8);
        Widgets.push_back(m_damageText);

        const char* speedName = GameText->GetText(GENERAL_TEXT_HEALTH_LABEL);
        sprintf(gText, "%s:", speedName);
        Widgets.push_back(new textWidget(
            9, 111, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x8a0, font::LEFT_JUSTIFIED, 0, 8));
        m_speedText = new textWidget(
            9, 111, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x8a1, font::RIGHT_JUSTIFIED, 0, 8);
        Widgets.push_back(m_speedText);

        const char* moraleName = GameText->GetText(GENERAL_TEXT_MORALE);
        sprintf(gText, "%s:", moraleName);
        Widgets.push_back(new textWidget(
            9, 131, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x8a2, font::LEFT_JUSTIFIED, 0, 8));
        m_moraleIcon = new iconWidget(
            47, 131, 22, 12, 0x8a3, "imrls.def", 0, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN);
        Widgets.push_back(m_moraleIcon);

        const char* luckName = GameText->GetText(GENERAL_TEXT_LUCK);
        sprintf(gText, "%s:", luckName);
        Widgets.push_back(new textWidget(
            9, 143, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x8a4, font::LEFT_JUSTIFIED, 0, 8));
        m_luckIcon = new iconWidget(
            47, 143, 22, 12, 0x8a5, "ilcks.def", 0, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN);
        Widgets.push_back(m_luckIcon);

        m_countText = new textWidget(
            10, 8, 58, 64, NULL, "Verd10B.fnt", font::WHITE,
            0x8a6, font::RIGHT_JUSTIFIED | font::BOTTOM_JUSTIFIED, 0, 8);
        Widgets.push_back(m_countText);

        int spellY = 169;
        for (int i = 0; i < 3; ++i) {
            m_spellIcons[i] = new iconWidget(
                15, spellY, 48, 36, 0x8a7 + i, "spellint.def",
                0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
            Widgets.push_back(m_spellIcons[i]);
            spellY += 38;
        }
        m_spellText = new textWidget(
            15, 169, 48, 36, "", "tiny.fnt", font::PRIMARY,
            0x8aa, font::CENTER_JUSTIFIED, 0, 8);
    } else {
        m_backgroundWidget = new bitmapBorder(
            0, 0, 78, 126, 0x898, "SpellInf.pcx", 0x800);
        Widgets.push_back(m_backgroundWidget);

        int spellY = 7;
        for (int i = 0; i < 3; ++i) {
            m_spellIcons[i] = new iconWidget(
                15, spellY, 48, 36, 0x8a7 + i, "spellint.def",
                0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
            Widgets.push_back(m_spellIcons[i]);
            spellY += 38;
        }
        m_spellText = new textWidget(
            15, 7, 48, 36, "", "tiny.fnt", font::PRIMARY,
            0x8aa, font::CENTER_JUSTIFIED, 0, 8);
    }

    Widgets.push_back(m_spellText);
    for (std::vector<widget*>::iterator current = Widgets.begin();
         current != Widgets.end(); ++current) {
        widget* w = *current;
        if (w)
            w->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        AddWidget(w, -1);
    }
    m_shown = false;
}

TCombatCreatureSubWindow::~TCombatCreatureSubWindow()
{
    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            delete *it;
    }
}

void TCombatCreatureSubWindow::Update(const army& info, const hero* owner)
{
    char buffer[64];

    m_backgroundWidget->SetPlayerPaletteColors(
        owner != NULL ? owner->playerOwner : gpGame->GetLocalPlayerGamePos());

    if (m_viewLevel == 1) {
        m_creatureIcon->SetIconFrame(info.armyType + 2);
        const TCreatureTypeTraits& normal_traits =
            akCreatureTypeTraits[info.armyType];

        bool canShoot = info.can_shoot(NULL);
        long attack = info.get_adjusted_attack(NULL, canShoot);
        int defense = info.get_adjusted_defense(NULL, true);
        if (canShoot)
            attack = max(attack, info.get_adjusted_attack(NULL, false));

        sprintf(buffer, "%d(%d)", normal_traits.attackSkill, attack);
        m_attackText->SetText(buffer);
        sprintf(buffer, "%d(%d)", normal_traits.defenseSkill, defense);
        m_defenseText->SetText(buffer);

        if (info.sMonInfo.damageLowBound != info.sMonInfo.damageHighBound) {
            sprintf(buffer, "%d-%d", info.sMonInfo.damageLowBound,
                    info.sMonInfo.damageHighBound);
        } else {
            sprintf(buffer, "%d", info.sMonInfo.damageLowBound);
        }
        m_damageText->SetText(buffer);

        sprintf(buffer, "%d", info.sMonInfo.hitPoints);
        m_speedText->SetText(buffer);

        m_moraleIcon->SetIconFrame(info.GetMorale(true) + 3);
        m_luckIcon->SetIconFrame(info.GetLuck(true) + 3);

        int count = info.numTroopsToShowOverride;
        if (count == -1)
            count = info.numTroops;
        sprintf(buffer, "%d", count);
        m_countText->SetText(buffer);
    }

    unsigned int spell = max(
        0, static_cast<int>(info.SpellInfluenceQueue.size()) - 3);
    for (int icon = 0; icon < 3; ++icon) {
        if (spell < info.SpellInfluenceQueue.size()) {
            m_spellIcons[icon]->SetIconFrame(info.SpellInfluenceQueue[spell] + 1);
        } else {
            m_spellIcons[icon]->SetIconFrame(0);
        }
        ++spell;
    }

    if (info.SpellInfluenceQueue.size() == 0)
        m_spellText->SetText((*GameText)[GENERAL_TEXT_NO_ACTIVE_SPELLS]);
    else
        m_spellText->SetText("");
}

void TCombatCreatureSubWindow::Show()
{
    if (!m_shown) {
        SaveBackground();
        for (std::vector<widget*>::iterator current = Widgets.begin();
             current != Widgets.end(); ++current) {
            if (*current)
                (*current)->status |= widget::WIDGET_ACTIVE |
                                      widget::WIDGET_DRAWN;
        }
        Draw(false, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        gpCombatManager->UpdateCombatArea(
            X + ParentWindow->x, Y + ParentWindow->y, Width, Height);
        m_shown = true;
    }
}

void TCombatCreatureSubWindow::UnShow()
{
    if (m_shown) {
        for (std::vector<widget*>::iterator current = Widgets.begin();
             current != Widgets.end(); ++current) {
            if (*current)
                (*current)->status &= ~(widget::WIDGET_ACTIVE |
                                        widget::WIDGET_DRAWN);
        }
        RestoreBackground();
        m_shown = false;
    }
}
