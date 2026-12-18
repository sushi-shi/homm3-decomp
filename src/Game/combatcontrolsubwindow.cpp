#include "text.h"
#include "va.h"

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

// The combat sub-window family's help-text table. Eleven rows, each
// referenced from exactly one of this compiland's three constructors: the
// base takes rows 0..3 and 6..8, TCombatControlSubWindow rows 4 and 5,
// TCombatPlacementSubWindow rows 9 and 10. The eleven-row extent is a floor
// rather than a measured end.

// It is an 800x44 strip at (0, 556) with a ten-slot reserve, a
// bitmapBorder over the caller's sprite and SEVEN buttons -
// 'icm001.def'..'icm007.def', all 48x36 on row 5, ids 0x7d1..0x7d4 then
// 0x7d8..0x7da. The four-id gap is real: 0x7d5/0x7d6/0x7d7 belong to
// TCombatControlSubWindow's rollover strip and its two log arrows, which is
// why these are seven literal ids and not one incrementing local.

// rolloverWidget is nulled here, in the body (after the vptr store), which
// makes the member the base's rather than TCombatControlSubWindow's.

// The tail dims 0x7d4 through the PARENT window rather than through this
// sub-window, and only when both sides are human.
VA(0x0046b610, 0x570)
DC_ADDRESS(0x064a84, 0x468)
MAC_ADDRESS(0x07765c, 0x894)
DC_LOC(44, 73)
type_combat_sub_window::type_combat_sub_window(
    heroWindow* parent, const char* background_sprite_name)
    : TSubWindow(0, 556, 800, 44, parent)
{
    m_rolloverWidget = NULL;
    Widgets.reserve(10);

    bitmapBorder* background = new bitmapBorder(0, 0, 800, 44, 0x7d0,
        background_sprite_name, 0x800);
    if (gpCombatManager->iPlayer[gpCombatManager->currControl] >= 0)
        background->SetPlayerPaletteColors(
            gpCombatManager->iPlayer[gpCombatManager->currControl]);
    else
        background->SetPlayerPaletteColors(gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(background);

    // The hotkeys are scancodes: S, R, O, A, C, W, then D and SPACE.
    button* b = new button(54, 5, 48, 36,
        TCombatWindow::COMBAT_SURRENDER_ID, "icm001.def",
        0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[0].Rollover,
        gCombatWindowHelp[0].RightClick, true);
    b->set_hotkey(KEYCODE_S);
    Widgets.push_back(b);

    b = new button(105, 5, 48, 36,

        TCombatWindow::COMBAT_RETREAT_ID, "icm002.def", 0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[1].Rollover,
        gCombatWindowHelp[1].RightClick, true);
    b->set_hotkey(KEYCODE_R);
    Widgets.push_back(b);

    b = new button(3, 5, 48, 36,

        TCombatWindow::COMBAT_OPTIONS_ID, "icm003.def", 0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[2].Rollover,
        gCombatWindowHelp[2].RightClick, true);
    b->set_hotkey(KEYCODE_O);
    Widgets.push_back(b);

    b = new button(156, 5, 48, 36,

        TCombatWindow::COMBAT_AUTO_COMBAT_ID, "icm004.def", 0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[3].Rollover,
        gCombatWindowHelp[3].RightClick, true);
    b->set_hotkey(KEYCODE_A);
    Widgets.push_back(b);

    b = new button(645, 5, 48, 36,

        TCombatWindow::COMBAT_CAST_SPELL_ID, "icm005.def", 0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[6].Rollover,
        gCombatWindowHelp[6].RightClick, true);
    b->set_hotkey(KEYCODE_C);
    Widgets.push_back(b);

    b = new button(696, 5, 48, 36,

        TCombatWindow::COMBAT_WAIT_ID, "icm006.def", 0, 1, false, 0, 2);
    b->set_help_text(gCombatWindowHelp[7].Rollover,
        gCombatWindowHelp[7].RightClick, true);
    b->set_hotkey(KEYCODE_W);
    Widgets.push_back(b);

    b = new button(747, 5, 48, 36,

        TCombatWindow::COMBAT_DEFEND_ID, "icm007.def", 0, 1, false, 0, 2);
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

// DC136/140 and their retained publics prove these empty virtual methods;
// keep the bodies and original long arguments (JJ).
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
    ParentWindow->DrawWindow(false, heroWindow::MIN_WIDGET_ID,
                             heroWindow::MAX_WIDGET_ID);
    gpWindowManager->UpdateScreen(X, Y, Width, Height);
}

// The combat control bar: the rollover strip and the two message-log
// arrows. Same family shape as the placement bar below - an out-of-line
// base call, a LOCAL vector<widget*> that the tail loop drains into the
// inherited Widgets, and a bare operator delete for the local's storage -
// with three differences:
//   * the tail loop pushes unconditionally and only guards AddWidget, where
//     the placement bar's loop wraps both calls in one `if`;
//   * rolloverWidget is the base's member at +0x34, a
//     bitmapBackedTextWidget*, pushed through a widget* conversion;
//   * the two arrows' handlers are address-taken only (combatwindow.obj,
//     under their Dreamcast-attested static TCombatWindow names).
// DC191 names set_disabled_frame and DC199 calls it again: both arrows use the
// canonical setter. Original vector local new_widgets.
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

VA_COMPGEN(0x0046bea0, 0x21, SCALAR_DELETING_DTOR, TCombatControlSubWindow)

VA(0x0046bed0, 0x78)
DC_ADDRESS(0x065244, 0x2c)
MAC_ADDRESS(0x07851c, 0x60)
OD_ADDRESS(0x4c1340, 0x24)
DC_LOC(222, 2)
TCombatControlSubWindow::~TCombatControlSubWindow()
{
}

// DC227..246 retains an empty derived override with the same JJ ABI.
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

// Dreamcast line 271 and SoD 3.1 at 0x4c13ff call the base method.
// Complete inlines that call and folds both copies at 0x46bf90,
// between this class's set_rollover and the placement constructor.
DC_ADDRESS(0x065298, 0x10)
MAC_ADDRESS(0x0785dc, 0x20)
DC_LOC(261, 12)
void TCombatControlSubWindow::DisableAllButtons()
{
    type_combat_sub_window::DisableAllButtons();
}

// The battlefield-placement bar: two buttons over the family base, the
// smallest of the family's constructors. The base is an out-of-line call
// with (parent, "CoPlacbr.pcx").
VA(0x0046c050, 0x18C)
DC_ADDRESS(0x0652a8, 0x1a4)
MAC_ADDRESS(0x0785fc, 0x2d8)
OD_ADDRESS(0x4c1420, 0x1cc)
DC_LOC(282, 27)
TCombatPlacementSubWindow::TCombatPlacementSubWindow(heroWindow* parent)
    : type_combat_sub_window(parent, "CoPlacbr.pcx")
{
    std::vector<widget*> new_widgets;

    // The two ids are TCombatWindow's placement commands. 0x7802 equals
    // winmgr.h's DIALOG_RETURN_OK, but nothing here proves this id is that
    // domain. The hotkeys are the SPACE and ENTER scancodes.
    widget* new_widget = new button(213, 4, 198, 36,
        TCombatWindow::COMBAT_PLACEMENT_NEXT_ID, "ICM011.def",
        0, 1, false, 0x39, 2);
    new_widget->set_help_text(gCombatWindowHelp[9].Rollover,
        gCombatWindowHelp[9].RightClick, true);
    new_widgets.push_back(new_widget);

    new_widget = new button(419, 4, 198, 36,

        TCombatWindow::COMBAT_END_PLACEMENT_ID, "ICM012.def",
        0, 1, false, 0x1c, 2);
    new_widget->set_help_text(gCombatWindowHelp[10].Rollover,
        gCombatWindowHelp[10].RightClick, true);
    new_widgets.push_back(new_widget);

    for (widget** it = new_widgets.begin(); it != new_widgets.end(); ++it) {
        widget* w = *it;
        if (w) {
            Widgets.push_back(w);
            AddWidget(w, -1);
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

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_DEFENSE_ABBREVIATION]);
    Widgets.push_back(new textWidget(
        9, 87, 60, 12, gText, "tiny.fnt", font::WHITE,
        0x838, font::LEFT_JUSTIFIED, 0, 8));
    m_defenseText = new textWidget(
        9, 87, 60, 12, NULL, "tiny.fnt", font::WHITE,
        0x839, font::RIGHT_JUSTIFIED, 0, 8);
    Widgets.push_back(m_defenseText);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_POWER_ABBREVIATION]);
    Widgets.push_back(new textWidget(
        9, 99, 60, 12, gText, "tiny.fnt", font::WHITE,
        0x83a, font::LEFT_JUSTIFIED, 0, 8));
    m_powerText = new textWidget(
        9, 99, 60, 12, NULL, "tiny.fnt", font::WHITE,
        0x83b, font::RIGHT_JUSTIFIED, 0, 8);
    Widgets.push_back(m_powerText);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_KNOWLEDGE_ABBREVIATION]);
    Widgets.push_back(new textWidget(
        9, 111, 60, 12, gText, "tiny.fnt", font::WHITE,
        0x83c, font::LEFT_JUSTIFIED, 0, 8));
    m_knowledgeText = new textWidget(
        9, 111, 60, 12, NULL, "tiny.fnt", font::WHITE,
        0x83d, font::RIGHT_JUSTIFIED, 0, 8);
    Widgets.push_back(m_knowledgeText);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_MORALE]);
    Widgets.push_back(new textWidget(
        9, 131, 60, 12, gText, "tiny.fnt", font::PRIMARY,
        0x83e, font::LEFT_JUSTIFIED, 0, 8));
    m_moraleIcon = new iconWidget(
        47, 131, 22, 12, 0x83f, "imrls.def", 0, 0, false, 0,
        iconWidget::ICON_STYLE_PLAIN);
    Widgets.push_back(m_moraleIcon);

    sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_LUCK]);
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
        info.GetMorale(otherHero, on_cursed_ground, true) + 3);
    m_luckIcon->SetIconFrame(
        info.GetLuck(otherHero, on_cursed_ground, true) + 3);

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

// The compiland's last class: constructor, scalar deleting destructor,
// destructor, Update, Show and UnShow in DC roster order (562, 655, 666,
// 688, 773, 820). Its destructor is TCombatHeroSubWindow's delete-only loop
// over Widgets; both classes carry a one-slot table holding nothing but the
// destructor.

// The DC lexical map proves the two view-level arms and their common
// spellText append; Complete adds the compact-stat labels and the
// three-iteration standing-spell loops. Each caption lookup is the format
// call's own argument, and the spell icons' origin, size and spacing are
// locals of each arm. DC-separated member assignments stay apart from
// push_back.
//
// Evidence: SoD 0x4c2800 pushes operator[]'s result directly at all six
// captions and stores 15, y, 48, 36 and 38 at [ebp-0x14] to [ebp-0x24]
// (0x4c3126) and [ebp-0x2c] to [ebp-0x3c] (0x4c331f).
VA(0x0046ceb0, 0xCD1)
DC_ADDRESS(0x065dbc, 0x824)
MAC_ADDRESS(0x079b2c, 0x10ec)  // roster order + vtable 0x63d444 + CCrPop/SpellInf
DC_LOC(562, 94)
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

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_ATTACK_ABBREVIATION]);
        Widgets.push_back(new textWidget(
            9, 75, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x89a, font::LEFT_JUSTIFIED, 0, 8));
        m_attackText = new textWidget(
            9, 75, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x89b, font::RIGHT_JUSTIFIED, 0, 8);
        Widgets.push_back(m_attackText);

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_DEFENSE_ABBREVIATION]);
        Widgets.push_back(new textWidget(
            9, 87, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x89c, font::LEFT_JUSTIFIED, 0, 8));
        m_defenseText = new textWidget(
            9, 87, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x89d, font::RIGHT_JUSTIFIED, 0, 8);
        Widgets.push_back(m_defenseText);

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_DAMAGE_ABBREVIATION]);
        Widgets.push_back(new textWidget(
            9, 99, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x89e, font::LEFT_JUSTIFIED, 0, 8));
        m_damageText = new textWidget(
            9, 99, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x89f, font::RIGHT_JUSTIFIED, 0, 8);
        Widgets.push_back(m_damageText);

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_HEALTH_LABEL]);
        Widgets.push_back(new textWidget(
            9, 111, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x8a0, font::LEFT_JUSTIFIED, 0, 8));
        m_healthText = new textWidget(
            9, 111, 60, 12, NULL, "tiny.fnt", font::WHITE,
            0x8a1, font::RIGHT_JUSTIFIED, 0, 8);
        Widgets.push_back(m_healthText);

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_MORALE]);
        Widgets.push_back(new textWidget(
            9, 131, 60, 12, gText, "tiny.fnt", font::WHITE,
            0x8a2, font::LEFT_JUSTIFIED, 0, 8));
        m_moraleIcon = new iconWidget(
            47, 131, 22, 12, 0x8a3, "imrls.def", 0, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN);
        Widgets.push_back(m_moraleIcon);

        sprintf(gText, "%s:", (*GameText)[GENERAL_TEXT_LUCK]);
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

        int spellX = 15;
        int spellY = 169;
        int spellWidth = 48;
        int spellHeight = 36;
        int spellSpacing = 38;
        for (int i = 0; i < 3; ++i) {
            m_spellIcons[i] = new iconWidget(
                spellX, spellY, spellWidth, spellHeight, 0x8a7 + i,
                "spellint.def",
                0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
            Widgets.push_back(m_spellIcons[i]);
            spellY += spellSpacing;
        }
        m_spellText = new textWidget(
            15, 169, 48, 36, "", "tiny.fnt", font::PRIMARY,
            0x8aa, font::CENTER_JUSTIFIED, 0, 8);
    } else {
        m_backgroundWidget = new bitmapBorder(
            0, 0, 78, 126, 0x898, "SpellInf.pcx", 0x800);
        Widgets.push_back(m_backgroundWidget);

        int spellX = 15;
        int spellY = 7;
        int spellWidth = 48;
        int spellHeight = 36;
        int spellSpacing = 38;
        for (int i = 0; i < 3; ++i) {
            m_spellIcons[i] = new iconWidget(
                spellX, spellY, spellWidth, spellHeight, 0x8a7 + i,
                "spellint.def",
                0, 0, false, 0, iconWidget::ICON_STYLE_PLAIN);
            Widgets.push_back(m_spellIcons[i]);
            spellY += spellSpacing;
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

    if (m_viewLevel == 1) {
        m_creatureIcon->SetIconFrame(info.armyType + 2);
        const TCreatureTypeTraits& normal_traits =
            akCreatureTypeTraits[info.armyType];

        bool canShoot = info.can_shoot(NULL);
        long attack = info.get_adjusted_attack(NULL, canShoot);
        int defense = info.get_adjusted_defense(NULL, true);
        if (canShoot)
            attack = max(attack, info.get_adjusted_attack(NULL, false));
        // Dead in retail (never read; SoD 3.1 /Od 0x4c3a79, unconfirmed in
        // Complete): the stack's own attack and a zero beside it.
        int stackAttack = info.sMonInfo.attackSkill;
        int attackBonus = 0;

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
        m_healthText->SetText(buffer);

        m_moraleIcon->SetIconFrame(info.GetMorale(true) + 3);
        m_luckIcon->SetIconFrame(info.GetLuck(true) + 3);

        sprintf(buffer, "%d",
                info.numTroopsToShowOverride != -1
                    ? info.numTroopsToShowOverride
                    : info.numTroops);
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
    // SoD presents the rectangle through the window manager (0x4c3e9c);
    // DC 0x6695c goes through the four-coordinate combat facade.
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
