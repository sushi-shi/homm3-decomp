#include "era.h"
#include "era_skills.h"
#include "text.h"
#include "Platform/Rect.h"

#include <stdio.h>
#include "platform.h"

#include "university_window.h"

#include "border.h"
#include "button.h"
#include "game.h"
#include "hero.h"
#include "hdoptions.h"
#include "iconwdgt.h"
#include "kb.h"
#include "message.h"
#include "misc.h"
#include "screengeometry.h"
#include "sskilltraits.h"
#include "terrain.h"
#include "textresource.h"
#include "widget.h"
#include "winmgr.h"
#include "era_window.h"

inline void type_university_skill_button::set_skill(
    TSecondarySkill new_skill, bool new_click)
{
    m_skill = new_skill;
    m_click = new_click;
}

type_university_skill_button::type_university_skill_button(
    i32 _x, i32 _y, i32 _width, i32 _height, i32 new_id,
    const char* _image, TSecondarySkill new_skill)
    : iconWidget(_x, _y, _width, _height, new_id, _image,
                 new_skill * kNumMasteries, 0, false, 0, ICON_WIDGET)
{
    m_skill = new_skill;
    m_click = false;
}

bool type_university_skill_button::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        if (right_click) {
            NormalDialog(akSSkillTraits[m_skill].m_levelDescriptions[0],
                         NORMAL_DIALOG_POPUP);
            return true;
        }

        if (m_click)
            return true;

        type_university_window* window =
            static_cast<type_university_window*>(parentWindow);
        window->skill_click(m_skill);
        return true;
    }

    return false;
}

// Both pages share the rollover line. The other widgets belong to the
// skill selection page or the purchase page.
type_university_window::type_university_window(
    hero* new_hero, const type_university* university,
    bool townUniversity, const char* name)
    : CAdvPopup(0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT, NORMAL)
{
    static const POINT top_bar_positions[UNIVERSITY_SKILL_COUNT] = {
        {26, 212}, {130, 212}, {234, 212}, {338, 212}
    };
    static const POINT button_positions[UNIVERSITY_SKILL_COUNT] = {
        {54, 234}, {158, 234}, {261, 234}, {365, 234}
    };
    i32 widgetId = 100;
    widget* new_widget;
    bitmapBorder* backgroundBorder;
    iconWidget* resourceIcon;

    current_hero = new_hero;
    // Retail bug: the window is not in the middle. For its size that would
    // be 167, 106.
    x = gScreen.originX + 135;
    y = gScreen.originY + 206;
    width = 465;
    height = 388;
    type = SAVEBACK | DROP_SHADOW;

    backgroundBorder = new bitmapBorder(
        0, 0, 465, 388, widgetId++, "univers1.pcx", widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(
        gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);
    selection_widgets.push_back(backgroundBorder);

    new_widget = new textWidget(
        21, 16, 422, 20, name ? name : (*GameText)[GENERAL_TEXT_UNIVERSITY], "medfont.fnt",
        font::HEADING, widgetId++, font::CENTER_JUSTIFIED);
    Widgets.push_back(new_widget);
    selection_widgets.push_back(new_widget);

    if (townUniversity) {
        new_widget = new iconWidget(
            157, 41, 150, 70, widgetId++, "hallelem.def", 21);
    } else {
        new_widget = new bitmapBorder(
            175, 36, 114, 80, widgetId++, "univbldg.pcx", widget::BITMAP_BORDER);
    }
    Widgets.push_back(new_widget);
    selection_widgets.push_back(new_widget);

    new_widget = new textWidget(
        27, 129, 410, 70, (*GameText)[GENERAL_TEXT_UNIVERSITY_INTRODUCTION], "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED);
    Widgets.push_back(new_widget);
    selection_widgets.push_back(new_widget);

    for (i32 i = 0; i < UNIVERSITY_SKILL_COUNT; ++i) {
        skills[i].m_skill = university->skills[i];

        skills[i].m_button = new type_university_skill_button(
            button_positions[i].x, button_positions[i].y,
            SECONDARY_SKILL_ICON_SIZE, SECONDARY_SKILL_ICON_SIZE,
            widgetId++, "SecSkill.def", university->skills[i]);
        Widgets.push_back(skills[i].m_button);
        selection_widgets.push_back(skills[i].m_button);

        skills[i].m_topBar = new iconWidget(
            top_bar_positions[i].x, top_bar_positions[i].y, 100, 18,
            widgetId++, "Univcolr.def");
        Widgets.push_back(skills[i].m_topBar);
        selection_widgets.push_back(skills[i].m_topBar);

        skills[i].m_bottomBar = new iconWidget(
            top_bar_positions[i].x, top_bar_positions[i].y + 70, 100, 18,
            widgetId++, "Univcolr.def");
        Widgets.push_back(skills[i].m_bottomBar);
        selection_widgets.push_back(skills[i].m_bottomBar);

        skills[i].m_textWidget = new textWidget(
            skills[i].m_topBar->x, skills[i].m_topBar->y,
            skills[i].m_topBar->width, skills[i].m_topBar->height,
            akSSkillTraits[skills[i].m_skill].m_name, "smalfont.fnt",
            font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED);
        Widgets.push_back(skills[i].m_textWidget);
        selection_widgets.push_back(skills[i].m_textWidget);

        new_widget = new textWidget(
            skills[i].m_bottomBar->x, skills[i].m_bottomBar->y,
            skills[i].m_bottomBar->width, skills[i].m_bottomBar->height,
            gSecondarySkillLevels[0], "smalfont.fnt",
            font::PRIMARY, NO_WIDGET_ID, font::CENTER_JUSTIFIED);
        Widgets.push_back(new_widget);
        selection_widgets.push_back(new_widget);
    }

    Widgets.push_back(new bitmapBorder(
        199, 312, BUTTON_BOX_WIDTH, BUTTON_BOX_HEIGHT,
        NO_WIDGET_ID, "box64x30.pcx", widget::BITMAP_BORDER));
    selection_widgets.push_back(Widgets.back());

    type_func_button* button = new type_func_button(
        200, 313, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
        widgetId++, "iOkay.def", exit_click);
    button->set_hotkey(KEYCODE_ESCAPE);
    button->set_hotkey(KEYCODE_ENTER);
    button->set_help_text(gUniversityWindowHelp[1].Rollover, NULL, true);
    Widgets.push_back(button);
    selection_widgets.push_back(button);

    // The HD edition draws the purchase page in the player's colour like
    // the first page; the original leaves it in the default colours.
    backgroundBorder = new bitmapBorder(
        0, 0, 465, 388, widgetId++, "univers2.pcx", widget::BITMAP_BORDER);
    if (gHDOptions.active)
        backgroundBorder->SetPlayerPaletteColors(
            gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);
    purchase_widgets.push_back(backgroundBorder);

    selected_skill.m_topBar = NULL;
    selected_skill.m_textWidget = new textWidget(
        179, 27, 100, 16, "", "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED);
    Widgets.push_back(selected_skill.m_textWidget);
    purchase_widgets.push_back(selected_skill.m_textWidget);

    selected_skill.m_button = new type_university_skill_button(
        210, 50, SECONDARY_SKILL_ICON_SIZE, SECONDARY_SKILL_ICON_SIZE,
        widgetId++, "SecSkill.def", kNumSecSkills);
    Widgets.push_back(selected_skill.m_button);
    purchase_widgets.push_back(selected_skill.m_button);
    selected_skill.m_bottomBar = NULL;

    new_widget = new textWidget(
        179, 97, 100, 16, gSecondarySkillLevels[0], "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED);
    Widgets.push_back(new_widget);
    purchase_widgets.push_back(new_widget);

    purchase_text_widget = new textWidget(
        28, 133, 409, 67, "", "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED);
    Widgets.push_back(purchase_text_widget);
    purchase_widgets.push_back(purchase_text_widget);

    resourceIcon = new iconWidget(
        216, 208, RESOURCE_ICON_SIZE, RESOURCE_ICON_SIZE,
        widgetId++, "resource.def");
    resourceIcon->SetIconFrame(GOLD);
    resourceIcon->set_help_text(
        (*GameText)[GENERAL_TEXT_VIEW_WORLD_GOLD], (*GameText)[GENERAL_TEXT_RESOURCES_HELP], true);
    Widgets.push_back(resourceIcon);
    purchase_widgets.push_back(resourceIcon);

    sprintf(gText, "%d", TUITION);
    new_widget = new textWidget(
        196, 259, 69, 17, gText, "smalfont.fnt", font::PRIMARY,
        widgetId++, font::CENTER_JUSTIFIED);
    Widgets.push_back(new_widget);
    purchase_widgets.push_back(new_widget);

    // Learn and Cancel are 64 x 30 buttons. The original uses the
    // 64 x 32 frame, leaving a gap under each button; the HD edition uses
    // the 64 x 30 frame of the first page's OK.
    const i32 purchaseBoxHeight =
        gHDOptions.active ? BUTTON_BOX_HEIGHT : TALL_BUTTON_BOX_HEIGHT;
    const char* purchaseBoxPicture =
        gHDOptions.active ? "box64x30.pcx" : "box64x32.pcx";
    Widgets.push_back(new bitmapBorder(
        147, 299, BUTTON_BOX_WIDTH, purchaseBoxHeight,
        NO_WIDGET_ID, purchaseBoxPicture, widget::BITMAP_BORDER));
    purchase_widgets.push_back(Widgets.back());

    // In the HD edition Enter presses Learn, as it presses OK on the first
    // page.
    purchase_button = new type_func_button(
        148, 300, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT,
        widgetId++, "iBuy30.def", purchase_click);
    if (gHDOptions.active)
        purchase_button->set_hotkey(KEYCODE_ENTER);
    if (gHDOptions.active && gHDOptions.spaceAsEnter)
        purchase_button->set_hotkey(KEYCODE_SPACE);
    Widgets.push_back(purchase_button);
    purchase_widgets.push_back(purchase_button);

    Widgets.push_back(new bitmapBorder(
        251, 299, BUTTON_BOX_WIDTH, purchaseBoxHeight,
        NO_WIDGET_ID, purchaseBoxPicture, widget::BITMAP_BORDER));
    purchase_widgets.push_back(Widgets.back());

    button = new type_func_button(
        252, 300, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT,
        widgetId++, "iCancel.def", cancel_click);
    button->set_help_text(gUniversityWindowHelp[0].Rollover, NULL, true);
    button->set_hotkey(KEYCODE_ESCAPE);
    Widgets.push_back(button);
    purchase_widgets.push_back(button);

    rollover_widget = new textWidget(
        8, 362, 448, 18, "", "smalfont.fnt",
        font::PRIMARY, widgetId++, font::CENTER_JUSTIFIED);
    Widgets.push_back(rollover_widget);

    for (std::vector<widget*>::iterator it = Widgets.begin();
         it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

bool type_university_window::atSkillLimit(const hero& student)
{
    if (!Era::plugins())
        return student.numSSs == Era::maxSkills();
    return student.numSSs >= Era::maxSkills() || Era::learnedSkills(&student) >= Era::maxSkills();
}

bool type_university_window::buySkill(hero& student, TSecondarySkill skill, i32 payer)
{
    if (!Era::plugins()) {
        student.get_player()->resources[GOLD] -= TUITION;
        return student.GiveSS(skill, 1) != 0;
    }
    // Recheck the lesson when Buy is pressed. A crossover or a different
    // page can have more learned skills than the hero screen can display.
    if (u32(payer) >= kNumPlayers || student.playerOwner != payer ||
        u32(skill) >= kNumSecSkills || u32(student.hero_class) >= kNumHeroClasses ||
        student.SSLevel[skill] || !akHeroClassTraits[student.hero_class].m_gainSecondarySkillChance[skill] ||
        atSkillLimit(student))
        return false;
    i32& gold = student.get_player()->resources[GOLD];
    if (gold < TUITION || !student.GiveSS(skill, 1))
        return false;
    gold -= TUITION;
    return true;
}

void type_university_window::update_skill_button(type_university_skill& skill)
{
    std::string help_text;

    if (current_hero->SSLevel[skill.m_skill] > eMasteryNone) {
        help_text = (*GameText)[GENERAL_TEXT_HERO_ALREADY_KNOWS_THIS_SKILL];
        skill.m_topBar->SetIconFrame(SKILL_BAR_KNOWN);
        skill.m_bottomBar->SetIconFrame(SKILL_BAR_KNOWN);
    } else if (akHeroClassTraits[current_hero->hero_class]
                   .m_gainSecondarySkillChance[skill.m_skill] == 0) {
        help_text = (*GameText)[GENERAL_TEXT_HERO_CANNOT_LEARN_THIS_SKILL];
        skill.m_topBar->SetIconFrame(SKILL_BAR_UNAVAILABLE);
        skill.m_bottomBar->SetIconFrame(SKILL_BAR_UNAVAILABLE);
    } else if (atSkillLimit(*current_hero)) {
        help_text = (*GameText)[GENERAL_TEXT_HERO_CANNOT_LEARN_ANY_MORE_SKILLS];
        skill.m_topBar->SetIconFrame(SKILL_BAR_UNAVAILABLE);
        skill.m_bottomBar->SetIconFrame(SKILL_BAR_UNAVAILABLE);
    } else {
        help_text = format_string((*GameText)[GENERAL_TEXT_UNIVERSITY_COST_FORMAT], gSecondarySkillLevels[0],
                             akSSkillTraits[skill.m_skill].m_name, TUITION);
        if (skill.m_topBar)
            skill.m_topBar->SetIconFrame(SKILL_BAR_AVAILABLE);
        if (skill.m_bottomBar)
            skill.m_bottomBar->SetIconFrame(SKILL_BAR_AVAILABLE);
    }
    skill.m_button->SetIconFrame((skill.m_skill + 1) * kNumMasteries);
    skill.m_button->set_help_text(help_text.c_str(), NULL, true);
}

void type_university_window::set_selection_mode()
{
    i32 i;
    for (i = 0; i < purchase_widgets.size(); ++i)
        purchase_widgets[i]->hide();
    for (i = 0; i < selection_widgets.size(); ++i)
        selection_widgets[i]->show();

    for (i = 0; i < UNIVERSITY_SKILL_COUNT; ++i)
        update_skill_button(skills[i]);
    selected_skill.m_skill = eSecSkillNone;
}

void type_university_window::DoModal(bool bFade)
{
    set_selection_mode();
    heroWindow::DoModal(bFade);
}

void type_university_window::QuickView()
{
    set_selection_mode();
    i32 left, top;
    Era::placeAtMouse(width, height, left, top);
    CenterWindow(left, top);
    gpWindowManager->DoQuickView(this);
}

void type_university_window::skill_click(TSecondarySkill skill)
{
    // Never read.
    // The purchase button takes its help text from new_text below.
    std::string help_text;
    u32 i;

    if (current_hero->SSLevel[skill] > eMasteryNone) {
        NormalDialog((*GameText)[GENERAL_TEXT_HERO_ALREADY_KNOWS_THIS_SKILL],
                     NORMAL_DIALOG_DEFAULT);
        return;
    }
    if (akHeroClassTraits[current_hero->hero_class]
            .m_gainSecondarySkillChance[skill] == 0) {
        NormalDialog((*GameText)[GENERAL_TEXT_HERO_CANNOT_LEARN_THIS_SKILL],
                     NORMAL_DIALOG_DEFAULT);
        return;
    }
    if (atSkillLimit(*current_hero)) {
        NormalDialog((*GameText)[GENERAL_TEXT_HERO_CANNOT_LEARN_ANY_MORE_SKILLS],
                     NORMAL_DIALOG_DEFAULT);
        return;
    }

    for (i = 0; i < selection_widgets.size(); i++)
        selection_widgets[i]->hide();
    for (i = 0; i < purchase_widgets.size(); i++)
        purchase_widgets[i]->show();

    std::string new_text;
    const char* skillName = akSSkillTraits[skill].m_name;

    new_text = format_string((*GameText)[GENERAL_TEXT_UNIVERSITY_TUITION_FORMAT], gSecondarySkillLevels[0],
                             skillName, TUITION);
    selected_skill.m_skill = skill;
    selected_skill.m_button->set_skill(skill, true);
    selected_skill.m_textWidget->SetText(skillName);
    purchase_text_widget->SetText(new_text.c_str());
    new_text = format_string((*GameText)[GENERAL_TEXT_PURCHASE_FORMAT], skillName);
    purchase_button->set_help_text(new_text.c_str(), NULL, true);
    update_skill_button(selected_skill);
    purchase_button->enable(
        current_hero->get_player()->resources[GOLD] >= TUITION);
    DrawWindow(true);
}

i32 type_university_window::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    // Keys 1 to 4 choose the skills as a click on their icons does (HD
    // edition), on the purchase page too.
    if (msg.id == MESSAGE_KEY_DOWN && gHDOptions.active
        && msg.codeX >= KEYCODE_1
        && msg.codeX < KEYCODE_1 + UNIVERSITY_SKILL_COUNT) {
        skills[msg.codeX - KEYCODE_1].m_button->handle_click(true, false);
        return MESSAGE_DISPATCH_CONSUME;
    }
    if (msg.id == MESSAGE_MOUSE_MOVE)
        return gpWindowManager->ConvertToHover(msg);
    return 0;
}

void type_university_window::handle_widget_hover(widget* current_widget)
{
    const char* helpText = current_widget->get_help_text();
    if (!helpText)
        rollover_widget->SetText("");
    else
        rollover_widget->SetText(helpText);
    DrawWindow(true);
}

i32 type_university_window::cancel_click(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(gUniversityWindowHelp[0].RightClick, NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_university_window* window =
            static_cast<type_university_window*>(msg.window);
        window->set_selection_mode();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

i32 type_university_window::exit_click(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(gUniversityWindowHelp[1].RightClick, NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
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

i32 type_university_window::purchase_click(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        std::string result;
        type_university_window* window =
            static_cast<type_university_window*>(msg.window);
        i32 skill = window->selected_skill.m_skill;
        const char* skillName = akSSkillTraits[skill].m_name;
        result = format_string(
            gUniversityWindowHelp[2].RightClick, gSecondarySkillLevels[0],
            skillName, TUITION);
        NormalDialog(result.c_str(), NORMAL_DIALOG_POPUP, DIALOG_CENTER, DIALOG_CENTER,
                     RES_SECONDARY_SKILL, (skill + 1) * kNumMasteries);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_university_window* window =
            static_cast<type_university_window*>(msg.window);
        buySkill(*window->current_hero, window->selected_skill.m_skill, giCurPlayer);
        window->set_selection_mode();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

i32 type_university_window::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = 0;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}
