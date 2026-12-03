#include "text.h"
#include "va.h"

#include <stdio.h>
#include "platform.h"

#include "university_window.h"

#include "border.h"
#include "button.h"
#include "game.h"
#include "hero.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "misc.h"
#include "sskilltraits.h"
#include "terrain.h"
#include "textresource.h"
#include "widget.h"
#include "winmgr.h"

// DC's two source-private POINT[4] globals retain their names in CodeView.
// Retail preserves the same interleaved x/y tables immediately before this
// TU's vtables; both arrays are read by the constructor's four-skill loop.
DATA(0x00643b60) static const POINT g_topBarPositions[4] = {
    {26, 212}, {130, 212}, {234, 212}, {338, 212}
};
DATA(0x00643b80) static const POINT g_buttonPositions[4] = {
    {54, 234}, {158, 234}, {261, 234}, {365, 234}
};

// InitializeHelpText fills four gUniversityWindowHelp rows. Buttons consume
// rows 0/1; the skill description uses row 2's right-click format.

// E:\gamedcs\university_window.cpp:50. The two-store latch setter, inlined
// at its one call site in skill_click. Original public
// ?set_skill@type_university_skill_button@@QAAXW4TSecondarySkill@@_N@Z
// proves the Boolean click parameter.
DC_ADDRESS(0x18fad8, 0xa)
void type_university_skill_button::set_skill(TSecondarySkill new_skill,
                                             bool new_click)
{
    m_skill = new_skill;
    m_click = new_click;
}

// E:\gamedcs\university_window.cpp:65. Inlined at both allocations in the
// window constructor: iconWidget base construction, derived vtable, then
// skill/click stores.
DC_ADDRESS(0x18e6ac, 0x7c)
MAC_ADDRESS(0x1fa678, 0x70)
type_university_skill_button::type_university_skill_button(
    long _x, long _y, long _width, long _height, long new_id,
    const char* _image, TSecondarySkill new_skill)
    : iconWidget(_x, _y, _width, _height, new_id, _image,
                 new_skill * 3, 0, false, 0, ICON_STYLE_PLAIN)
{
    m_skill = new_skill;
    m_click = 0;
}

// E:\gamedcs\university_window.cpp:75
// The public UAA_N_N0 signature preserves native Boolean click values.
VA(0x005ef490, 0x6A)
DC_ADDRESS(0x18e728, 0x66)
MAC_ADDRESS(0x1fa6e8, 0xb4)  // vtable slot 13 + skill_click call
bool type_university_skill_button::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        if (right_click) {
            NormalDialog(akSSkillTraits[m_skill].m_levelNames[0],
                         NORMAL_DIALOG_POPUP,
                         -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return true;
        }

        if (m_click)
            return true;

        static_cast<type_university_window*>(parentWindow)->skill_click(m_skill);
        return true;
    }

    return false;
}

// DC 124/133/236 use TTextResource::operator[] for all four text lookups.
// E:\gamedcs\university_window.cpp:102. DC records widget* new_widget; the
// typed background/exit/cancel locals below are inferred, not recovered
// local names. DC 147 rereads university->skills for the skill-button
// constructor. DC 199..201 keeps the second background in new_widget and
// calls push_back twice; unlike 187/188, 247/248 and 255/256, there is no
// back() call at this site. Complete adds the townUniversity image arm.
VA(0x005ef500, 0x1252)
DC_ADDRESS(0x18e790, 0xb68)
MAC_ADDRESS(0x1fa79c, 0x1e68)  // Univers1.pcx + two call-site modes
type_university_window::type_university_window(
    hero* newHero, const type_university* university,
    unsigned char townUniversity)
    : CAdvPopup(0, 0, WINDOW_SCREEN_WIDTH, WINDOW_SCREEN_HEIGHT, 0)
{
    long widgetId = 100;

    current_hero = newHero;
    x = 135;
    y = 206;
    width = 465;
    height = 388;
    type = SAVEBACK | DROP_SHADOW;

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 465, 388, widgetId++, "univers1.pcx", 0x800);
    backgroundBorder->SetPlayerPaletteColors(
        gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);
    selection_widgets.push_back(backgroundBorder);

    widget* newWidget = new textWidget(
        21, 16, 422, 20, g_generalText->GetText(GENERAL_TEXT_UNIVERSITY), "medfont.fnt",
        font::HEADING, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(newWidget);
    selection_widgets.push_back(newWidget);

    if (townUniversity) {
        newWidget = new iconWidget(
            157, 41, 150, 70, widgetId++, "hallelem.def", 21,
            0, false, 0, iconWidget::ICON_STYLE_PLAIN);
    } else {
        newWidget = new bitmapBorder(
            175, 36, 114, 80, widgetId++, "univbldg.pcx", 0x800);
    }
    Widgets.push_back(newWidget);
    selection_widgets.push_back(newWidget);

    newWidget = new textWidget(
        27, 129, 410, 70, g_generalText->GetText(GENERAL_TEXT_UNIVERSITY_INTRODUCTION), "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(newWidget);
    selection_widgets.push_back(newWidget);

    for (int i = 0; i < 4; ++i) {
        skills[i].m_skill = university->skills[i];

        skills[i].m_button = new type_university_skill_button(
            g_buttonPositions[i].x, g_buttonPositions[i].y, 44, 44,
            widgetId++, "SecSkill.def", university->skills[i]);
        Widgets.push_back(skills[i].m_button);
        selection_widgets.push_back(skills[i].m_button);

        skills[i].m_topBar = new iconWidget(
            g_topBarPositions[i].x, g_topBarPositions[i].y, 100, 18,
            widgetId++, "Univcolr.def", 0, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN);
        Widgets.push_back(skills[i].m_topBar);
        selection_widgets.push_back(skills[i].m_topBar);

        skills[i].m_bottomBar = new iconWidget(
            g_topBarPositions[i].x, g_topBarPositions[i].y + 70, 100, 18,
            widgetId++, "Univcolr.def", 0, 0, false, 0,
            iconWidget::ICON_STYLE_PLAIN);
        Widgets.push_back(skills[i].m_bottomBar);
        selection_widgets.push_back(skills[i].m_bottomBar);

        skills[i].m_textWidget = new textWidget(
            skills[i].m_topBar->x, skills[i].m_topBar->y,
            skills[i].m_topBar->width, skills[i].m_topBar->height,
            akSSkillTraits[skills[i].m_skill].m_name, "smalfont.fnt",
            font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8);
        Widgets.push_back(skills[i].m_textWidget);
        selection_widgets.push_back(skills[i].m_textWidget);

        newWidget = new textWidget(
            skills[i].m_bottomBar->x, skills[i].m_bottomBar->y,
            skills[i].m_bottomBar->width, skills[i].m_bottomBar->height,
            gSecondarySkillLevels[0], "smalfont.fnt",
            font::PRIMARY, -1, font::CENTER_JUSTIFIED, 0, 8);
        Widgets.push_back(newWidget);
        selection_widgets.push_back(newWidget);
    }

    Widgets.push_back(new bitmapBorder(
        199, 312, 66, 32, -1, "box64x30.pcx", 0x800));
    selection_widgets.push_back(Widgets.back());

    type_func_button* exitButton = new type_func_button(
        200, 313, 64, 30, widgetId++, "iOkay.def",
        exit_click, 0, 1);
    exitButton->set_hotkey(KEYCODE_ESCAPE);
    exitButton->set_hotkey(KEYCODE_ENTER);
    exitButton->set_help_text(gUniversityWindowHelp[1].Rollover, NULL, true);
    Widgets.push_back(exitButton);
    selection_widgets.push_back(exitButton);

    newWidget = new bitmapBorder(
        0, 0, 465, 388, widgetId++, "univers2.pcx", 0x800);
    Widgets.push_back(newWidget);
    purchase_widgets.push_back(newWidget);

    selected_skill.m_topBar = NULL;
    selected_skill.m_textWidget = new textWidget(
        179, 27, 100, 16, "", "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(selected_skill.m_textWidget);
    purchase_widgets.push_back(selected_skill.m_textWidget);

    selected_skill.m_button = new type_university_skill_button(
        210, 50, 44, 44, widgetId++, "SecSkill.def", kNumSecSkills);
    Widgets.push_back(selected_skill.m_button);
    purchase_widgets.push_back(selected_skill.m_button);
    selected_skill.m_bottomBar = NULL;

    newWidget = new textWidget(
        179, 97, 100, 16, gSecondarySkillLevels[0], "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(newWidget);
    purchase_widgets.push_back(newWidget);

    purchase_text_widget = new textWidget(
        28, 133, 409, 67, "", "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(purchase_text_widget);
    purchase_widgets.push_back(purchase_text_widget);

    iconWidget* resourceIcon = new iconWidget(
        216, 208, 32, 32, widgetId++, "resource.def", 0,
        0, false, 0, iconWidget::ICON_STYLE_PLAIN);
    resourceIcon->SetIconFrame(6);
    resourceIcon->set_help_text(
        g_generalText->GetText(GENERAL_TEXT_VIEW_WORLD_GOLD), g_generalText->GetText(GENERAL_TEXT_RESOURCES_HELP), true);
    Widgets.push_back(resourceIcon);
    purchase_widgets.push_back(resourceIcon);

    sprintf(gText, "%d", TUITION);
    newWidget = new textWidget(
        196, 259, 69, 17, gText, "smalfont.fnt", font::PRIMARY,
        widgetId++, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(newWidget);
    purchase_widgets.push_back(newWidget);

    Widgets.push_back(new bitmapBorder(
        147, 299, 66, 34, -1, "box64x32.pcx", 0x800));
    purchase_widgets.push_back(Widgets.back());

    purchase_button = new type_func_button(
        148, 300, 64, 32, widgetId++, "iBuy30.def",
        purchase_click, 0, 1);
    Widgets.push_back(purchase_button);
    purchase_widgets.push_back(purchase_button);

    Widgets.push_back(new bitmapBorder(
        251, 299, 66, 34, -1, "box64x32.pcx", 0x800));
    purchase_widgets.push_back(Widgets.back());

    type_func_button* cancelButton = new type_func_button(
        252, 300, 64, 32, widgetId++, "iCancel.def",
        cancel_click, 0, 1);
    cancelButton->set_help_text(gUniversityWindowHelp[0].Rollover, NULL, true);
    cancelButton->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(cancelButton);
    purchase_widgets.push_back(cancelButton);

    rollover_widget = new textWidget(
        8, 362, 448, 18, "", "smalfont.fnt",
        font::PRIMARY, widgetId, font::CENTER_JUSTIFIED, 0, 8);
    Widgets.push_back(rollover_widget);

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, -1);
        else
            MemError();
    }
}

// Dreamcast preserves this helper as a separate source function; inlined
// into DoModal and cancel_click.
DC_ADDRESS(0x18f428, 0xe0)
MAC_ADDRESS(0x1fc830, 0xe4)
void type_university_window::set_selection_mode()
{
    int i;
    for (i = 0; i < purchase_widgets.size(); ++i)
        purchase_widgets[i]->hide();
    for (i = 0; i < selection_widgets.size(); ++i)
        selection_widgets[i]->show();

    for (i = 0; i < 4; ++i)
        update_skill_button(skills[i]);
    selected_skill.m_skill = eSecSkillNone;
}

VA_COMPGEN(0x005f0760, 0x21, SCALAR_DELETING_DTOR, type_university_window)

VA_COMPGEN(0x005ef460, 0x21, SCALAR_DELETING_DTOR, type_university_skill_button)

VA(0x005f0790, 0x284)
DC_ADDRESS(0x18f2f8, 0x130)
MAC_ADDRESS(0x1fc604, 0x22c)
void type_university_window::update_skill_button(type_university_skill& skill)
{
    std::string text;

    if (current_hero->get_secondary_skill(skill.m_skill) > 0) {
        text = g_generalText->GetText(GENERAL_TEXT_HERO_ALREADY_KNOWS_THIS_SKILL);
        skill.m_topBar->SetIconFrame(0);
        skill.m_bottomBar->SetIconFrame(0);
    } else if (akHeroClassTraits[current_hero->hero_class]
                   .m_gainSecondarySkillChance[skill.m_skill] == 0) {
        text = g_generalText->GetText(GENERAL_TEXT_HERO_CANNOT_LEARN_THIS_SKILL);
        skill.m_topBar->SetIconFrame(2);
        skill.m_bottomBar->SetIconFrame(2);
    } else if (current_hero->numSSs == MAX_SECONDARY_SKILLS) {
        text = g_generalText->GetText(GENERAL_TEXT_HERO_CANNOT_LEARN_ANY_MORE_SKILLS);
        skill.m_topBar->SetIconFrame(2);
        skill.m_bottomBar->SetIconFrame(2);
    } else {
        text = format_string(g_generalText->GetText(GENERAL_TEXT_UNIVERSITY_COST_FORMAT), gSecondarySkillLevels[0],
                             akSSkillTraits[skill.m_skill].m_name, TUITION);
        if (skill.m_topBar)
            skill.m_topBar->SetIconFrame(1);
        if (skill.m_bottomBar)
            skill.m_bottomBar->SetIconFrame(1);
    }
    skill.m_button->SetIconFrame((skill.m_skill + 1) * 3);
    skill.m_button->set_help_text(text.c_str(), NULL, true);
}

VA(0x005f0a20, 0x92)
DC_ADDRESS(0x18f508, 0x22)
MAC_ADDRESS(0x1fc914, 0x44)

void type_university_window::DoModal(bool bFade)
{
    set_selection_mode();
    heroWindow::DoModal(bFade);
}

VA(0x005f0ac0, 0x2F2)
DC_ADDRESS(0x18f52c, 0x2b6)
MAC_ADDRESS(0x1fc958, 0x39c)
void type_university_window::skill_click(TSecondarySkill skill)
{
    std::string helpText;
    unsigned int i;

    if (current_hero->get_secondary_skill(skill) > 0) {
        NormalDialog(g_generalText->GetText(GENERAL_TEXT_HERO_ALREADY_KNOWS_THIS_SKILL), NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (akHeroClassTraits[current_hero->hero_class]
            .m_gainSecondarySkillChance[skill] == 0) {
        NormalDialog(g_generalText->GetText(GENERAL_TEXT_HERO_CANNOT_LEARN_THIS_SKILL), NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (current_hero->numSSs == MAX_SECONDARY_SKILLS) {
        NormalDialog(g_generalText->GetText(GENERAL_TEXT_HERO_CANNOT_LEARN_ANY_MORE_SKILLS), NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    for (i = 0; i < selection_widgets.size(); i++)
        selection_widgets[i]->hide();
    for (i = 0; i < purchase_widgets.size(); i++)
        purchase_widgets[i]->show();

    std::string newText;
    const char* skillName = akSSkillTraits[skill].m_name;

    newText = format_string(g_generalText->GetText(GENERAL_TEXT_UNIVERSITY_TUITION_FORMAT), gSecondarySkillLevels[0],
                             skillName, TUITION);
    selected_skill.m_skill = skill;
    selected_skill.m_button->set_skill(skill, true);
    selected_skill.m_textWidget->SetText(skillName);
    purchase_text_widget->SetText(newText.c_str());
    newText = format_string(g_generalText->GetText(GENERAL_TEXT_PURCHASE_FORMAT), skillName);
    purchase_button->set_help_text(newText.c_str(), NULL, true);
    update_skill_button(selected_skill);
    purchase_button->enable(
        current_hero->get_player()->resources[GOLD] >= TUITION);
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

// E:\gamedcs\university_window.cpp:404
// DC 405/407/408/411 proves the base-handler result guard followed by
// ConvertToHover for mouse movement. It shares
// type_skeleton_window::WindowHandler's body; inheriting CAdvPopup's handler
// would lose this derived hover step.
DC_ADDRESS(0x18f7e4, 0x84)
MAC_ADDRESS(0x1fccf4, 0x5c)
int type_university_window::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    if (msg.id == MESSAGE_MOUSE_MOVE)
        return gpWindowManager->ConvertToHover(msg);
    return 0;
}

// heroWindow slot 4: reads widget::RollOver and sets it on the rollover
// text widget before a whole-window redraw.
VA(0x005f0dc0, 0x38)
DC_ADDRESS(0x18f868, 0x48)
MAC_ADDRESS(0x1fcd50, 0x8c)
void type_university_window::handle_widget_hover(widget* current_widget)
{
    // DC 420 obtains the help pointer once before the 422..425 arms.
    const char* helpText = current_widget->get_help_text();
    if (!helpText)
        rollover_widget->SetText("");
    else
        rollover_widget->SetText(helpText);
    DrawWindow(true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
}

VA(0x005f0e00, 0xE4)
DC_ADDRESS(0x18f8b0, 0x6c)
MAC_ADDRESS(0x1fcddc, 0xcc)
int type_university_window::cancel_click(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(gUniversityWindowHelp[0].RightClick, NORMAL_DIALOG_POPUP,
                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_university_window* window =
            static_cast<type_university_window*>(msg.window);
        window->set_selection_mode();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return 1;
    }
    return 0;
}

VA(0x005f0ef0, 0x65)
DC_ADDRESS(0x18f91c, 0x5e)
MAC_ADDRESS(0x1fcea8, 0xb4)
int type_university_window::exit_click(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(gUniversityWindowHelp[1].RightClick, NORMAL_DIALOG_POPUP,
                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = 0;
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

// The purchase button's handler: right-select formats the selected skill's
// Basic description and opens the canonical skill dialog; a plain deselect
// pays the tuition, teaches one level, restores the two widget
// groups, refreshes all four offer rows and clears the selection.

// Dreamcast CodeView records the branch-local `result` string and the shared
// set_selection_mode helper.
// E:\gamedcs\university_window.cpp:479
VA(0x005f0f60, 0x21D)
DC_ADDRESS(0x18f97c, 0x128)
MAC_ADDRESS(0x1fcf5c, 0x164)  // constructor callback xref + selected-skill tail
int type_university_window::purchase_click(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        // DC 482 constructs result before the window/skill reads at 484/486.
        std::string result;
        type_university_window* window =
            static_cast<type_university_window*>(msg.window);
        int skill = window->selected_skill.m_skill;
        const char* skillName = akSSkillTraits[skill].m_name;
        result = format_string(
            gUniversityWindowHelp[2].RightClick, gSecondarySkillLevels[0],
            skillName, TUITION);
        NormalDialog(result.c_str(), NORMAL_DIALOG_POPUP, -1, -1,
                     RES_SECONDARY_SKILL, skill * 3 + 3, -1, 0, -1, 0, -1, 0);
        return 1;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_university_window* window =
            static_cast<type_university_window*>(msg.window);
        playerData* player = window->current_hero->get_player();
        player->resources[GOLD] -= TUITION;
        window->current_hero->GiveSS(window->selected_skill.m_skill, 1);
        window->set_selection_mode();
        window->DrawWindow(
            true, heroWindow::MIN_WIDGET_ID, heroWindow::MAX_WIDGET_ID);
        return 1;
    }
    return 0;
}

// E:\gamedcs\university_window.cpp:515
VA(0x005f1180, 0x2D)
DC_ADDRESS(0x18faa4, 0x34)
MAC_ADDRESS(0x1fd0c0, 0x2c)  // link order + vtable slot 14
int type_university_window::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = 0;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}
