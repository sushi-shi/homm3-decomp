#include "era.h"
#include "era_creatures.h"
#include "era_repairs.h"
#include "era_troops.h"

#include "terrain.h"
#include "game.h"
#include "sacrifice_window.h"

#include "artifactpicture.h"
#include "border.h"
#include "button.h"
#include "creaturetype.h"
#include "hdoptions.h"
#include "iconwdgt.h"
#include "inputmgr.h"
#include "kb.h"
#include "message.h"
#include "misc.h"
#include "mousemgr.h"
#include "resourcemanager.h"
#include "sample.h"
#include "screengeometry.h"
#include "slider.h"
#include "soundmgr.h"
#include "spellbookwindow.h"
#include "textresource.h"
#include "textwdgt.h"
#include "viewarmywindow.h"
#include "winmgr.h"

// Experience depends on the artifact class and the hero's bonus.
// Special artifacts have no matching case and contribute zero.
void type_artifact_offering::set(const type_artifact& arg, TArtifactSlot slot,
                                 const hero* this_hero)
{
    i32 artifactClass =
        akArtifactTraits[arg.type].m_class;
    type = arg.type;
    spell = arg.spell;
    source = slot;
    value = 0;

    switch (artifactClass) {
    case ArtifactClassTreasure:
        value = 1000;
        break;
    case ArtifactClassMinor:
        value = 1500;
        break;
    case ArtifactClassMajor:
        value = 3000;
        break;
    case ArtifactClassRelic:
        value = 6000;
    }
    value *= this_hero->GetExperienceBonusFactor();
}

struct type_doll_slot_definition : public type_icon_definition {
    TArtifactSlot slot;
};

// The doll passes the original equipment slot back to the altar.
class type_doll_slot_widget : public iconWidget {
public:
    TArtifactSlot m_slot;

    type_doll_slot_widget(const type_doll_slot_definition& def, i32 _id);

    virtual bool handle_click(bool down_click, bool right_click);
};

type_doll_slot_widget::type_doll_slot_widget(
    const type_doll_slot_definition& def, i32 _id)
    : iconWidget(def.m_x, def.m_y, def.m_width, def.m_height, _id, def.m_image)
{
    m_slot = def.slot;
}

bool type_doll_slot_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        type_sacrifice_window* window = static_cast<type_sacrifice_window*>(parentWindow);
        if (right_click || !window->offer_from_doll(m_slot))
            window->artifact_click(m_slot, right_click);
        return true;
    }
    return false;
}

class type_backpack_slot_widget : public iconWidget {
public:
    i32 m_slot;

    type_backpack_slot_widget(const type_icon_definition& def,
                              i32 _slot, i32 _id);

    virtual bool handle_click(bool down_click, bool right_click);
};

type_backpack_slot_widget::type_backpack_slot_widget(
    const type_icon_definition& def, i32 _slot, i32 _id)
    : iconWidget(def.m_x, def.m_y, def.m_width, def.m_height, _id, def.m_image)
{
    m_slot = _slot;
}

bool type_backpack_slot_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        type_sacrifice_window* window = static_cast<type_sacrifice_window*>(parentWindow);
        if (right_click || !window->offer_from_backpack(m_slot))
            window->backpack_click(m_slot, right_click);
        return true;
    }
    return false;
}

class type_artifact_offering_widget : public iconWidget {
public:
    i32 m_itemNumber;

    type_artifact_offering_widget(i32 new_x, i32 new_y, i32 new_width, i32 new_height,
                                  i32 new_item_number, i32 new_id,
                                  const char* image);

    virtual bool handle_click(bool down_click, bool right_click);
};

type_artifact_offering_widget::type_artifact_offering_widget(
    i32 new_x, i32 new_y, i32 new_width, i32 new_height, i32 new_item_number,
    i32 new_id, const char* image)
    : iconWidget(new_x, new_y, new_width, new_height, new_id, image)
{
    m_itemNumber = new_item_number;
}

bool type_artifact_offering_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        type_sacrifice_window* window = static_cast<type_sacrifice_window*>(parentWindow);
        if (right_click || !window->take_offering_back(m_itemNumber))
            window->offering_click(m_itemNumber, right_click);
        return true;
    }
    return false;
}

// The left pane allows a creature preview while troops would
// remain in the army. The right pane allows it while any are
// offered to the altar.
class type_army_slot_widget : public iconWidget {
public:
    i32 m_slot;
    bool m_leftPane;

    type_army_slot_widget(i32 new_x, i32 new_y, i32 new_w, i32 new_h,
                          i32 new_slot, i32 new_id, const char* image,
                          bool _left_pane);

    virtual bool handle_click(bool down_click, bool right_click);
};

type_army_slot_widget::type_army_slot_widget(
    i32 new_x, i32 new_y, i32 new_w, i32 new_h, i32 new_slot,
    i32 new_id, const char* image, bool _left_pane)
    : iconWidget(new_x, new_y, new_w, new_h, new_id, image)
{
    m_slot = new_slot;
    m_leftPane = _left_pane;
}

bool type_army_slot_widget::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        type_sacrifice_window* window = static_cast<type_sacrifice_window*>(parentWindow);
        window->creature_click(m_slot, right_click, m_leftPane);
        return true;
    }
    return false;
}

// Good heroes can offer artifacts and evil heroes can offer creatures.
// Neutral heroes can offer either and start with artifacts.
type_sacrifice_window::type_sacrifice_window(hero* new_hero, i32 cur_player)
    : CAdvPopup(0, 0, LAYOUT_WIDTH, LAYOUT_HEIGHT, NORMAL)
{
    current_hero = new_hero;
    x = 100;
    y = 2;
    width = 600;
    height = 593;
    type = SAVEBACK | DROP_SHADOW;

    i32 widget_id = const_base_widget_id;
    widget* new_widget;
    Widgets.reserve(150);
    create_artifact_widgets(widget_id, cur_player);
    create_creature_widgets(widget_id, cur_player);

    Widgets.push_back(new textWidget(
        24, 414, 104, 50,
        (*GameText)[GENERAL_TEXT_SACRIFICE_NEXT_LEVEL],
        "smalfont.fnt", font::HEADING, widget_id++, font::CENTER_JUSTIFIED));

    experience_widget = new textWidget(
        44, 468, 66, 16, "0", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(experience_widget);

    Widgets.push_back(new textWidget(
        24, 492, 104, 42,
        (*GameText)[GENERAL_TEXT_SACRIFICE_TOTAL_EXPERIENCE],
        "smalfont.fnt", font::HEADING, widget_id++, font::CENTER_JUSTIFIED));

    experience_total_widget = new textWidget(
        41, 536, 66, 16, "0", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(experience_total_widget);

    sacrifice_button = new type_func_button(
        269, 520, 64, 32, widget_id++, "AltSacr.def", sacrifice);
    Widgets.push_back(sacrifice_button);

    type_func_button* exitButton = new type_func_button(
        515, 520, DIALOG_BUTTON_WIDTH, DIALOG_BUTTON_HEIGHT,
        widget_id++, "iOkay.def", exit_click);
    new_widget = exitButton;
    exitButton->set_hotkey(KEYCODE_ENTER);
    // The HD edition's Escape leaves too.
    if (gHDOptions.active)
        exitButton->set_hotkey(KEYCODE_ESCAPE);
    new_widget->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_EXIT_BUTTON].Rollover, NULL, true);
    Widgets.push_back(new_widget);

    rollover_widget = new textWidget(
        8, 567, 584, 18, "", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(rollover_widget);

    TTownType townType = akHeroClassTraits[current_hero->hero_class].m_townType;
    can_sacrifice_artifacts =
        !(townType > eTownTower && townType < eTownStronghold);
    can_sacrifice_creatures = townType > eTownTower;
    total_experience = 0;

    for (std::vector<widget*>::iterator it = Widgets.begin(); it != Widgets.end(); ++it) {
        if (*it)
            AddWidget(*it, APPEND_PRIORITY);
        else
            MemError();
    }
}

// The altar holds 22 offerings. Each icon is 44 pixels square with
// its experience label below it. Coordinates are relative to the window.
//
//   y (px)           offering index           first x (px)
//      50        [ 0] [ 1] [ 2] [ 3] [ 4]        314
//     120        [ 5] [ 6] [ 7] [ 8] [ 9]        314
//     190        [10] [11] [12] [13] [14]        314
//     260        [15] [16] [17] [18] [19]        314
//     330               [20] [21]                395
//
// Adjacent icons in a row start 54 pixels apart.
void type_sacrifice_window::create_artifact_widgets(
    i32& widget_id, i32 cur_player)
{
    // Shadow of Death adds the last miscellaneous slot.
    static const POINT slot_definitions[kNumArtifactSlots] = {
        {143, 18}, {202, 230}, {143, 68}, {17, 57}, {196, 172},
        {143, 119}, {65, 57}, {244, 172}, {149, 283}, {17, 131},
        {33, 181}, {49, 232}, {65, 283}, {198, 18}, {244, 18},
        {244, 64}, {244, 110}, {244, 299}, {15, 283}
    };
    const i32 offeringRows = 5;
    static const POINT row_start[offeringRows] = {
        {314, 50}, {314, 120}, {314, 190}, {314, 260}, {395, 330}
    };
    static const i32 row_size[offeringRows] = {5, 5, 5, 5, 2};
    artifact_widgets.reserve(80);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 600, 593, widget_id++,
        gpGame->iGameType >= GAME_TYPE_SOD ? "AltrArt2.pcx" : "AltarArt.pcx",
        widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(cur_player);
    Widgets.push_back(backgroundBorder);
    artifact_widgets.push_back(backgroundBorder);

    i32 i;
    iconWidget* icon_widget;
    type_doll_slot_definition def;
    def.m_width = ARTIFACT_ICON_SIZE;
    def.m_height = ARTIFACT_ICON_SIZE;
    def.m_image = "artifact.def";
    i32 count = gpGame->iGameType >= GAME_TYPE_SOD
        ? kNumArtifactSlots : kNumRoEArtifactSlots;
    for (i = 0; i < count; ++i) {
        def.m_x = slot_definitions[i].x;
        def.m_y = slot_definitions[i].y;
        def.slot = static_cast<TArtifactSlot>(i);

        icon_widget = new iconWidget(
            def.m_x, def.m_y, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
            widget_id++, "artifact.def");
        Widgets.push_back(icon_widget);
        slot_back_widgets.push_back(icon_widget);

        icon_widget = new type_doll_slot_widget(def, widget_id++);
        Widgets.push_back(icon_widget);
        slot_widgets.push_back(icon_widget);
        artifact_widgets.push_back(icon_widget);
    }

    def.m_x = 43;
    def.m_y = 352;
    i32 j;
    for (j = 0; j < 5; ++j) {
        icon_widget = new type_backpack_slot_widget(def, j, widget_id++);
        def.m_x += ARTIFACT_ICON_SIZE;
        Widgets.push_back(icon_widget);
        backpack_widgets.push_back(icon_widget);
        artifact_widgets.push_back(icon_widget);
    }

    left_backpack_button = new type_func_button(
        20, 352, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT,
        widget_id++, "hsbtns3.def", scroll_backpack_left);
    Widgets.push_back(left_backpack_button);
    artifact_widgets.push_back(left_backpack_button);

    right_backpack_button = new type_func_button(
        264, 352, BACKPACK_ARROW_WIDTH, BACKPACK_ARROW_HEIGHT,
        widget_id++, "hsbtns5.def", scroll_backpack_right);
    Widgets.push_back(right_backpack_button);
    artifact_widgets.push_back(right_backpack_button);

    i32 itemX;
    i32 item_y;
    i32 text_x;
    i32 text_y;
    i32 column;
    i32 rowCount;
    i32 item_count = 0;
    textWidget* text_widget;
    type_artifact_offering artifact_offering;
    artifact_offering.type = eArtifactNone;
    for (j = 0; j < offeringRows; ++j) {
        itemX = row_start[j].x;
        item_y = row_start[j].y;
        text_x = itemX - 2;
        text_y = item_y + 47;
        rowCount = row_size[j];
        for (column = 0; column < rowCount; ++column) {
            text_widget = new textWidget(
                text_x, text_y, 48, 16, "",
                "smalfont.fnt", font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED);
            Widgets.push_back(text_widget);
            artifact_widgets.push_back(text_widget);
            artifact_value_widgets.push_back(text_widget);

            icon_widget = new type_artifact_offering_widget(
                itemX, item_y, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE, item_count++,
                widget_id++, "artifact.def");
            Widgets.push_back(icon_widget);
            artifact_widgets.push_back(icon_widget);
            artifact_offering_widgets.push_back(icon_widget);
            artifact_offerings.push_back(artifact_offering);

            text_x += 54;
            itemX += 54;
        }
    }

    current_artifact_value = new textWidget(
        269, 492, 66, 16,
        "0",
        "smalfont.fnt", font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(current_artifact_value);
    artifact_widgets.push_back(current_artifact_value);

    current_artifact_widget = new iconWidget(
        279, 440, ARTIFACT_ICON_SIZE, ARTIFACT_ICON_SIZE,
        widget_id++, "artifact.def");
    current_artifact_widget->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_ARTIFACT].Rollover, NULL, true);
    Widgets.push_back(current_artifact_widget);
    artifact_widgets.push_back(current_artifact_widget);

    empty_backpack_button = new type_func_button(
        146, 520, 64, 32, widget_id++, "AltEmBk.def", empty_backpack);
    empty_backpack_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_EMPTY_BACKPACK].Rollover, NULL, true);
    Widgets.push_back(empty_backpack_button);
    artifact_widgets.push_back(empty_backpack_button);

    all_artifacts_button = new type_func_button(
        392, 520, 64, 32, widget_id++, "AltFill.def", all_artifacts);
    all_artifacts_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_ALL_ARTIFACTS].Rollover, NULL, true);
    Widgets.push_back(all_artifacts_button);
    artifact_widgets.push_back(all_artifacts_button);

    creatures_button = new type_func_button(
        515, 421, 64, 32, widget_id++, "AltSacC.def", sacrifice_creatures);
    creatures_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_SACRIFICE_CREATURES_BUTTON].Rollover,
        NULL, true);
    Widgets.push_back(creatures_button);
    artifact_widgets.push_back(creatures_button);

    text_widget = new textWidget(
        317, 23, 256, 18,
        (*GameText)[GENERAL_TEXT_SACRIFICE_ARTIFACTS_TITLE],
        "smalfont.fnt", font::HEADING, widget_id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(text_widget);
    artifact_widgets.push_back(text_widget);

    text_widget = new textWidget(
        159, 415, 283, 18,
        (*GameText)[GENERAL_TEXT_SACRIFICE_ARTIFACTS_INSTRUCTIONS],
        "smalfont.fnt", font::HEADING, widget_id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(text_widget);
    artifact_widgets.push_back(text_widget);
}

// The two panes and the skeleton transformer use the same positions.
// Slot numbers count across each row. Coordinates are in window pixels.
//
//         hero's army        offering             y
//     x    45 128 211      334 417 500
//         [0] [1] [2]      [0] [1] [2]          109
//         [3] [4] [5]      [3] [4] [5]          207
//             [6]              [6]              305
//
// The altar adds a pair of portraits below the grid at y=421.
// Both refer to the current stack, using -1 and -2 as slot numbers.
void type_sacrifice_window::create_creature_widgets(
    i32& widget_id, i32 cur_player)
{
    static POINT const_creature_sources[2] = {
        {45, 109}, {128, 305}
    };
    static POINT const_source_sizes[2] = {
        {3, 2}, {1, 1}
    };
    static POINT const_creature_offerings[2] = {
        {334, 109}, {417, 305}
    };
    textWidget* currentTextWidget;
    std::string buffer;
    creature_widgets.reserve(60);

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 600, 593, widget_id++, "AltarMon.pcx", widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(cur_player);
    Widgets.push_back(backgroundBorder);
    creature_widgets.push_back(backgroundBorder);

    buffer = format_string(
        (*GameText)[GENERAL_TEXT_HERO_CREATURES_FORMAT],
        current_hero->get_name());

    currentTextWidget = new textWidget(
        28, 21, 256, 18, buffer.c_str(), "smalfont.fnt",
        font::HEADING, widget_id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(currentTextWidget);
    creature_widgets.push_back(currentTextWidget);

    creature_name_widget = new textWidget(
        29, 56, 256, 42, "", "medfont.fnt",
        font::HEADING, widget_id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(creature_name_widget);
    creature_widgets.push_back(creature_name_widget);

    currentTextWidget = new textWidget(
        317, 21, 256, 18,
        (*GameText)[GENERAL_TEXT_SACRIFICE_ALTAR_TITLE],
        "smalfont.fnt", font::HEADING, widget_id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(currentTextWidget);
    creature_widgets.push_back(currentTextWidget);

    currentTextWidget = new textWidget(
        318, 56, 256, 42,
        (*GameText)[GENERAL_TEXT_SACRIFICE_CREATURES_INSTRUCTIONS],
        "smalfont.fnt", font::HEADING, widget_id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(currentTextWidget);
    creature_widgets.push_back(currentTextWidget);

    i32 defIndex;
    i32 i;
    i32 itemNumber = 0;
    i32 count;
    textWidget* new_text_widgets[armyGroup::ARMY_GROUP_SLOT_COUNT];
    iconWidget* new_icon_widgets[armyGroup::ARMY_GROUP_SLOT_COUNT];
    iconWidget* selection_frames[armyGroup::ARMY_GROUP_SLOT_COUNT];

    for (defIndex = 0; defIndex < 2; ++defIndex) {
        count = create_creature_icons(
            const_creature_sources[defIndex].x,
            const_creature_sources[defIndex].y,
            const_source_sizes[defIndex].x,
            const_source_sizes[defIndex].y, itemNumber, widget_id,
            new_icon_widgets, selection_frames, new_text_widgets, true);
        for (i = 0; i < count; ++i) {
            creature_offerings[itemNumber + i].m_sourceIconWidget =
                new_icon_widgets[i];
            creature_offerings[itemNumber + i].m_creatureCountText =
                new_text_widgets[i];
            creature_offerings[itemNumber + i].m_sourceSelectionFrame =
                selection_frames[i];
        }
        itemNumber += count;
    }

    itemNumber = 0;
    for (defIndex = 0; defIndex < 2; ++defIndex) {
        count = create_creature_icons(
            const_creature_offerings[defIndex].x,
            const_creature_offerings[defIndex].y,
            const_source_sizes[defIndex].x,
            const_source_sizes[defIndex].y, itemNumber, widget_id,
            new_icon_widgets, selection_frames, new_text_widgets, false);
        for (i = 0; i < count; ++i) {
            creature_offerings[itemNumber + i].m_offeringIconWidget = new_icon_widgets[i];
            creature_offerings[itemNumber + i].m_experienceText = new_text_widgets[i];
            creature_offerings[itemNumber + i].m_offeringSelectionFrame = selection_frames[i];
        }
        itemNumber += count;
    }

    current_creature.m_creatureCountText = new textWidget(
        145, 493, 66, 16, "", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED);
    current_creature.m_creatureCountText->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_CREATURE_AMOUNT].Rollover,
        NULL, true);
    Widgets.push_back(current_creature.m_creatureCountText);
    creature_widgets.push_back(current_creature.m_creatureCountText);

    current_creature.m_sourceIconWidget = new type_army_slot_widget(
        149, 421, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, -1, widget_id++, "Twcrport.def", true);
    current_creature.m_sourceIconWidget->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_SOURCE_CREATURE].Rollover,
        NULL, true);
    Widgets.push_back(current_creature.m_sourceIconWidget);
    creature_widgets.push_back(current_creature.m_sourceIconWidget);
    current_creature.m_sourceSelectionFrame = NULL;

    current_creature.m_experienceText = new textWidget(
        391, 493, 66, 16, "", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED);
    current_creature.m_experienceText->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_OFFERING_AMOUNT].Rollover,
        NULL, true);
    Widgets.push_back(current_creature.m_experienceText);
    creature_widgets.push_back(current_creature.m_experienceText);

    current_creature.m_offeringIconWidget = new type_army_slot_widget(
        395, 421, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, -2, widget_id++, "TwCrPort.def", false);
    current_creature.m_offeringIconWidget->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CURRENT_OFFERING_CREATURE].Rollover,
        NULL, true);
    Widgets.push_back(current_creature.m_offeringIconWidget);
    creature_widgets.push_back(current_creature.m_offeringIconWidget);
    current_creature.m_offeringSelectionFrame = NULL;

    creature_slider = new slider(
        230, 479, 138, SLIDER_FRAME_SIZE, widget_id++, 1, creature_slider_change,
        slider::BROWN);
    creature_slider->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_CREATURE_SLIDER].Rollover, NULL, true);
    Widgets.push_back(creature_slider);
    creature_widgets.push_back(creature_slider);

    max_creatures_button = new type_func_button(
        146, 520, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT,
        widget_id++, "IrcBtns.def", max_creatures);
    max_creatures_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_MAX_CREATURES].Rollover, NULL, true);
    Widgets.push_back(max_creatures_button);
    creature_widgets.push_back(max_creatures_button);

    all_creatures_button = new type_func_button(
        392, 520, 64, 32, widget_id++, "AltArmy.def", all_creatures);
    all_creatures_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_ALL_CREATURES].Rollover, NULL, true);
    Widgets.push_back(all_creatures_button);
    creature_widgets.push_back(all_creatures_button);

    artifacts_button = new type_func_button(
        515, 421, 54, 32, widget_id++, "AltArt.def", sacrifice_artifacts);
    artifacts_button->set_help_text(
        gSacrificeWindowHelp[
            SACRIFICE_HELP_SACRIFICE_ARTIFACTS_BUTTON].Rollover,
        NULL, true);
    Widgets.push_back(artifacts_button);
    creature_widgets.push_back(artifacts_button);
}

i32 type_sacrifice_window::create_creature_icons(
    i32 icon_x, i32 icon_y, i32 columns, i32 rows, i32 item_number,
    i32& widget_id, iconWidget** icon_widgets,
    iconWidget** selection_widgets, textWidget** text_widgets,
    bool left_pane)
{
    i32 textX;
    i32 text_y;
    i32 row;
    i32 column;
    i32 count = 0;
    textX = icon_x - 4;
    text_y = icon_y + 68;

    for (row = 0; row < rows; ++row) {
        for (column = 0; column < columns; ++column) {
            text_widgets[count] = new textWidget(
                textX, text_y, 66, 16, "",
                "smalfont.fnt", font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED);
            text_widgets[count]->set_help_text(
                gSacrificeWindowHelp[SACRIFICE_HELP_CREATURE_SLOT].Rollover,
                NULL, true);
            Widgets.push_back(text_widgets[count]);
            creature_widgets.push_back(text_widgets[count]);

            icon_widgets[count] = new type_army_slot_widget(
                icon_x, icon_y, STACK_ICON_WIDTH, STACK_ICON_HEIGHT,
                item_number + count, widget_id++,
                "twcrport.def", left_pane);
            Widgets.push_back(icon_widgets[count]);
            creature_widgets.push_back(icon_widgets[count]);

            selection_widgets[count] = new type_army_slot_widget(
                icon_x, icon_y, STACK_ICON_WIDTH, STACK_ICON_HEIGHT,
                item_number + count, widget_id++,
                "TwCrPort.def", left_pane);
            Widgets.push_back(selection_widgets[count]);
            creature_widgets.push_back(selection_widgets[count]);
            selection_widgets[count]->SetIconFrame(
                CREATURE_PORTRAIT_SELECTION_FRAME);

            ++count;
            textX += 83;
            icon_x += 83;
        }
        textX -= columns * 83;
        icon_x -= columns * 83;
        text_y += 98;
        icon_y += 98;
    }
    return count;
}

type_sacrifice_window::~type_sacrifice_window()
{
    delete_widgets();
}

static std::string convert_with_commas(i32 value)
{
    i32 position;
    i32 digits = 0;
    std::string result;
    result = format_string(
        "%d", value);

    position = result.length();
    while (position--) {
        if (++digits == 4) {
            result.insert(result.begin() + position + 1, ',');
            digits = 1;
        }
    }
    return result;
}

void type_sacrifice_window::update_experience()
{
    std::string result;
    result = convert_with_commas(
        hero::GetExperience(current_hero->Level + 1)
        - current_hero->experience);
    experience_widget->SetText(result.c_str());

    result = convert_with_commas(total_experience);
    experience_total_widget->SetText(result.c_str());
    sacrifice_button->enable(total_experience > 0);
}

static void update_artifact_widget(iconWidget* slot_widget, type_artifact artifact)
{
    if (artifact.type == eArtifactNone) {
        slot_widget->set_visible(false);
        slot_widget->set_help_text(NULL, NULL, true);
    } else {
        SetArtifactIcon(*slot_widget, artifact);
        slot_widget->set_visible(true);
        slot_widget->set_help_text(
            akArtifactTraits[artifact.type].m_name, NULL, true);
    }
}

static void update_offering(iconWidget* artifact_widget,
                           textWidget* value_widget,
                           const type_artifact_offering& offering)
{
    update_artifact_widget(artifact_widget, offering);

    if (offering.type == eArtifactNone) {
        artifact_widget->set_help_text(
            gSacrificeWindowHelp[SACRIFICE_HELP_EMPTY_ARTIFACT_OFFERING].Rollover,
            NULL, true);
        value_widget->set_visible(false);
        value_widget->set_help_text(NULL, NULL, true);
    } else {
        value_widget->SetText(convert_with_commas(offering.value).c_str());
        value_widget->set_visible(true);
        value_widget->set_help_text(
            gSacrificeWindowHelp[SACRIFICE_HELP_ARTIFACT_OFFERING_VALUE].Rollover,
            NULL, true);
    }
}

void type_sacrifice_window::update_slot(TArtifactSlot slot)
{
    type_artifact artifact = current_hero->get_artifact(slot);

    if (holding_artifact.type != eArtifactNone
        && current_hero->canReplaceArtifactInSlot(
               holding_artifact.type, slot)) {
        update_artifact_widget(slot_back_widgets[slot], artifact);

        slot_widgets[slot]->set_visible(true);
        SetArtifactIcon(*slot_widgets[slot],
                        TArtifact(ARTIFACT_HIGHLIGHT_FRAME));
        slot_widgets[slot]->set_help_text(
            slot_back_widgets[slot]->get_help_text(), NULL, true);
    } else {
        slot_back_widgets[slot]->set_visible(false);
        update_artifact_widget(slot_widgets[slot], artifact);
    }

    if (artifact.type == eArtifactNone) {
        slot_widgets[slot]->set_help_text(
            akArtifactSlotTraits[slot].m_name, NULL, true);
    }
}

void type_sacrifice_window::update_all_slots()
{
    i32 slot;
    i32 slotCount = gpGame->iGameType >= GAME_TYPE_SOD
        ? kNumArtifactSlots : kNumRoEArtifactSlots;
    for (slot = 0; slot < slotCount; ++slot) {
        update_slot(TArtifactSlot(slot));
    }
}

void type_sacrifice_window::set_artifact_mode()
{
    u32 i;
    for (i = 0; i < creature_widgets.size(); ++i)
        creature_widgets[i]->hide();
    for (i = 0; i < artifact_widgets.size(); ++i)
        artifact_widgets[i]->show();

    holding_artifact.type = eArtifactNone;
    update_all_slots();

    for (i = 0; i < artifact_offering_widgets.size(); ++i)
        update_artifact_offering(i);

    update_backpack();

    update_offering(current_artifact_widget, current_artifact_value,
                    holding_artifact);
    sacrificing_artifacts = true;
    empty_backpack_button->enable(
        current_hero->get_number_in_backpack(true) > 0);
    sacrifice_button->enable(false);
    sacrifice_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_SACRIFICE_ARTIFACTS].Rollover,
        NULL, true);
    // Retail bug: get_equipped_artifacts(true) always returns zero.
    // An empty backpack disables All Artifacts even with gear equipped.
    all_artifacts_button->enable(
        current_hero->get_number_in_backpack(true) > 0
        || current_hero->get_equipped_artifacts(true) > 0);
    // WoG lets every hero give both, whatever the alignment.
    creatures_button->enable(can_sacrifice_creatures || Era::plugins());
    update_experience();
}

// Each full 40 points of AI value earns five experience points
// before the hero's bonus.
static i32 sacrifice_value(TCreatureType creature)
{
    return akCreatureTypeTraits[creature].AI_value / 40 * 5;
}

// The grid shows the entire stack on the left. The slider shows
// just the selected amount there and has no frames to highlight.
void type_sacrifice_window::update_creature_offering(
    type_creature_offering& creature)
{
    TCreatureType creatureType;
    i32 available;
    if (creature.m_group < 0) {
        creatureType = eCreatureNone;
        available = 0;
        creature.m_amount = 0;
    } else {
        creatureType = current_hero->heroArmy.armies[creature.m_group];
        available = current_hero->heroArmy.numTroops[creature.m_group];
    }

    if (creatureType == eCreatureNone) {
        creature.m_sourceIconWidget->set_visible(false);
        creature.m_creatureCountText->set_visible(false);
        creature.m_offeringIconWidget->set_visible(false);
        creature.m_experienceText->set_visible(false);
    } else {
        i32 total_hits = static_cast<i32>(
            static_cast<float>(creature.m_amount * sacrifice_value(creatureType))
            * current_hero->GetExperienceBonusFactor());
        std::string result;

        creature.m_sourceIconWidget->SetIconFrame(
            creatureType + CREATURE_PORTRAIT_FIRST_FRAME);
        creature.m_sourceIconWidget->set_visible(true);
        if (!creature.m_sourceSelectionFrame) {
            result = convert_with_commas(creature.m_amount);
        } else {
            result = convert_with_commas(available);
        }
        creature.m_creatureCountText->SetText(result.c_str());
        creature.m_creatureCountText->set_visible(true);

        creature.m_offeringIconWidget->SetIconFrame(
            creatureType + CREATURE_PORTRAIT_FIRST_FRAME);
        creature.m_offeringIconWidget->set_visible(creature.m_amount > 0);
        result = convert_with_commas(total_hits);
        result = format_string(
            (*GameText)[GENERAL_TEXT_SACRIFICE_EXPERIENCE_FORMAT],
            result.c_str());
        creature.m_experienceText->SetText(result.c_str());
        creature.m_experienceText->set_visible(creature.m_amount > 0);
    }

    if (!creature.m_sourceSelectionFrame)
        return;

    if (creatureType == eCreatureNone) {
        creature.m_sourceSelectionFrame->set_help_text(NULL, NULL, true);
        creature.m_offeringSelectionFrame->set_help_text(NULL, NULL, true);
        return;
    }

    std::string help_text;
    help_text = format_string(
        (*GameText)[GENERAL_TEXT_SACRIFICE_SELECT_FORMAT],
        GetArmyName(creatureType));
    creature.m_sourceSelectionFrame->set_help_text(help_text.c_str(), NULL, true);
    creature.m_offeringSelectionFrame->set_help_text(help_text.c_str(), NULL, true);
}

void type_sacrifice_window::set_creature_mode()
{
    i32 i;
    for (i = 0; i < artifact_widgets.size(); ++i)
        artifact_widgets[i]->hide();
    for (i = 0; i < creature_widgets.size(); ++i)
        creature_widgets[i]->show();

    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        creature_offerings[i].m_amount = 0;
        creature_offerings[i].m_group = i;
        update_creature_offering(creature_offerings[i]);
        creature_offerings[i].m_sourceSelectionFrame->set_visible(false);
        creature_offerings[i].m_offeringSelectionFrame->set_visible(false);
    }

    current_creature.m_group = -1;
    update_creature_offering(current_creature);
    sacrificing_artifacts = false;
    max_creatures_button->enable(false);
    creature_slider->enable(false);
    sacrifice_button->enable(false);
    sacrifice_button->set_help_text(
        gSacrificeWindowHelp[SACRIFICE_HELP_SACRIFICE_CREATURES].Rollover,
        NULL, true);
    creature_name_widget->set_visible(false);
    all_creatures_button->enable(
        current_hero->heroArmy.get_creature_total() > 1);
    artifacts_button->enable(can_sacrifice_artifacts || Era::plugins());
    update_experience();
}

// Picking up an item from the hero adds it to the offering immediately.
// Moving an item from the altar to the cursor leaves the total alone.
void type_sacrifice_window::pick_up_artifact(
    type_artifact artifact, TArtifactSlot slot, bool new_artifact)
{
    holding_artifact.set(artifact, slot, current_hero);
    if (new_artifact) {
        total_experience += holding_artifact.value;
        update_experience();
    }
    update_offering(current_artifact_widget, current_artifact_value,
                    holding_artifact);
    SetArtifactPointer(holding_artifact);
    update_all_slots();
    DrawWindow(true);
}

// Returning an item to the hero subtracts its value. Dropping it
// on the altar keeps its value in the total.
void type_sacrifice_window::put_down_artifact(
    bool change_experience)
{
    if (change_experience) {
        total_experience -= holding_artifact.value;
        update_experience();
    }
    holding_artifact.type = eArtifactNone;
    update_offering(current_artifact_widget, current_artifact_value,
                    holding_artifact);
    gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER,
                               mouseManager::DEFAULT_SET);
    update_all_slots();
    DrawWindow(true);
}

void type_sacrifice_window::artifact_click(
    TArtifactSlot slot, bool right_click)
{
    type_artifact old_artifact = current_hero->get_artifact(slot);

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type == eArtifactNone)
            return;

        if (right_click) {
            current_hero->ViewArtifact(old_artifact, right_click);
            return;
        }

        if (old_artifact.type == eArtifactSpellbook) {
            TSpellbookWindow spell_book_window(
                *current_hero, NULL, TSpellbookWindow::eContextNeither,
                current_hero->get_location_special_terrain());
            spell_book_window.DoModal(false);
            return;
        }

        if (old_artifact.type == eArtifactCatapult) {
            NormalDialog((*GameText)[GENERAL_TEXT_SACRIFICE_CANNOT_SACRIFICE_ARTIFACT],
                         NORMAL_DIALOG_DEFAULT);
            return;
        }

        current_hero->remove_artifact(slot);
        update_slot(slot);
        pick_up_artifact(old_artifact, slot, true);
        return;
    }

    if (!right_click) {
        if (current_hero->canReplaceArtifactInSlot(
                holding_artifact.type, slot)) {
            if (old_artifact.type != eArtifactNone)
                current_hero->remove_artifact(slot);
            current_hero->equip_artifact(holding_artifact, slot);
            update_slot(slot);
            put_down_artifact(true);
            if (old_artifact.type != eArtifactNone)
                pick_up_artifact(old_artifact, slot, true);
        }
    }
}

void type_sacrifice_window::update_backpack()
{
    for (u32 i = 0; i < backpack_widgets.size(); ++i) {
        update_artifact_widget(backpack_widgets[i],
                               current_hero->get_backpack(i));
    }

    bool scrollBackpack =
        current_hero->get_last_backpack_index() + 1
        > backpack_widgets.size();
    left_backpack_button->enable(scrollBackpack);
    right_backpack_button->enable(scrollBackpack);
}

void type_sacrifice_window::backpack_click(
    i32 slot, bool right_click)
{
    type_artifact old_artifact = current_hero->get_backpack(slot);

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type == eArtifactNone)
            return;
        if (right_click) {
            current_hero->ViewArtifact(
                old_artifact, right_click);
            return;
        }
        current_hero->remove_backpack_artifact(slot);
        update_backpack();
        pick_up_artifact(old_artifact, kNumArtifactSlots, true);
    } else if (!right_click) {
        if (!current_hero->add_to_backpack(holding_artifact, slot)) {
            NormalDialog(
                current_hero
                    ->get_backpack_error(
                        holding_artifact.type)
                    .c_str(),
                NORMAL_DIALOG_DEFAULT);
        } else {
            update_backpack();
            put_down_artifact(true);
        }
    }
}

void type_sacrifice_window::update_artifact_offering(i32 slot)
{
    update_offering(artifact_offering_widgets[slot],
                    artifact_value_widgets[slot],
                    artifact_offerings[slot]);
}

void type_sacrifice_window::offering_click(
    i32 slot, bool right_click)
{
    type_artifact_offering old_artifact = artifact_offerings[slot];

    if (holding_artifact.type == eArtifactNone) {
        if (old_artifact.type == eArtifactNone)
            return;
        if (right_click) {
            current_hero->ViewArtifact(
                old_artifact, right_click);
            return;
        }
        artifact_offerings[slot].type = eArtifactNone;
        update_artifact_offering(slot);
        pick_up_artifact(old_artifact, old_artifact.source, false);
    } else if (!right_click) {
        artifact_offerings[slot] = holding_artifact;
        update_artifact_offering(slot);
        put_down_artifact(false);
        if (old_artifact.type != eArtifactNone)
            pick_up_artifact(old_artifact, old_artifact.source, false);
    }
}

bool type_sacrifice_window::takes_quick_move(const type_artifact& artifact) const
{
    return gHDOptions.active && KeyHeld(platform::keyControl)
        && holding_artifact.type == eArtifactNone
        && artifact.type != eArtifactNone;
}

i32 type_sacrifice_window::find_free_offering() const
{
    for (u32 i = 0; i < artifact_offerings.size(); ++i) {
        if (artifact_offerings[i].type == eArtifactNone)
            return i;
    }
    return NO_FREE_OFFERING;
}

bool type_sacrifice_window::offer_from_doll(TArtifactSlot slot)
{
    if (!takes_quick_move(current_hero->get_artifact(slot)))
        return false;
    const i32 place = find_free_offering();
    if (place < 0
        || (slot >= eArtifactSlotWarMachine1 && slot <= eArtifactSlotSpellbook))
        return true;
    artifact_click(slot, false);
    offering_click(place, false);
    button::PlayClickSound();
    return true;
}

bool type_sacrifice_window::offer_from_backpack(i32 slot)
{
    if (!takes_quick_move(current_hero->get_backpack(slot)))
        return false;
    const i32 place = find_free_offering();
    if (place < 0)
        return true;
    backpack_click(slot, false);
    offering_click(place, false);
    button::PlayClickSound();
    return true;
}

bool type_sacrifice_window::take_offering_back(i32 slot)
{
    if (!takes_quick_move(artifact_offerings[slot]))
        return false;
    if (current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
        return true;
    offering_click(slot, false);
    backpack_click(hero::FIRST_BACKPACK_PLACE, false);
    button::PlayClickSound();
    return true;
}

i32 type_sacrifice_window::scroll_backpack_left(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[
                SACRIFICE_HELP_SCROLL_BACKPACK_LEFT].RightClick,
            NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->current_hero->rotate_backpack_left();
        window->update_backpack();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

i32 type_sacrifice_window::scroll_backpack_right(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[
                SACRIFICE_HELP_SCROLL_BACKPACK_RIGHT].RightClick,
            NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->current_hero->rotate_backpack_right();
        window->update_backpack();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

// Fill the first free offering slot. The caller removes the artifact
// from the hero only after this succeeds.
bool type_sacrifice_window::add_artifact(
    type_artifact artifact, TArtifactSlot source)
{
    const i32 i = find_free_offering();
    if (i < 0)
        return false;

    artifact_offerings[i].set(artifact, source, current_hero);
    total_experience += artifact_offerings[i].value;
    update_artifact_offering(i);
    return true;
}

// Removing an item can change the backpack order. Start at the
// beginning each time and stop when the altar fills.
void type_sacrifice_window::empty_backpack()
{
    i32 i;
    type_artifact artifact;
    while (current_hero->get_number_in_backpack(true) > 0) {
        for (i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
            artifact = current_hero->get_backpack(i);
            if (artifact.type != eArtifactNone)
                break;
        }
        if (!add_artifact(artifact, kNumArtifactSlots))
            break;
        current_hero->remove_backpack_artifact(i);
    }
    update_backpack();
}

i32 type_sacrifice_window::empty_backpack(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(gSacrificeWindowHelp[SACRIFICE_HELP_EMPTY_BACKPACK].RightClick,
                     NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->empty_backpack();
        window->update_experience();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

// Retail bug: All Artifacts checks slots 0 through 15, then the
// backpack. It skips the fifth miscellaneous slot added in Shadow
// of Death along with the catapult and spellbook. The HD edition offers
// the fifth miscellaneous slot too, before the others.
i32 type_sacrifice_window::all_artifacts(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(gSacrificeWindowHelp[SACRIFICE_HELP_ALL_ARTIFACTS].RightClick,
                     NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        i32 slot;
        type_artifact artifact;
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        if (gHDOptions.active && gpGame->iGameType >= GAME_TYPE_SOD) {
            artifact = window->current_hero->get_artifact(eArtifactSlotMisc5);
            if (artifact.type != eArtifactNone
                && window->add_artifact(artifact, eArtifactSlotMisc5)) {
                window->current_hero->remove_artifact(eArtifactSlotMisc5);
                window->update_slot(eArtifactSlotMisc5);
            }
        }
        for (slot = 0; slot < eArtifactSlotWarMachine4; ++slot) {
            artifact = window->current_hero->get_artifact(TArtifactSlot(slot));
            if (artifact.type != eArtifactNone) {
                if (!window->add_artifact(artifact, TArtifactSlot(slot)))
                    break;
                window->current_hero->remove_artifact(TArtifactSlot(slot));
                window->update_slot(TArtifactSlot(slot));
            }
        }
        window->empty_backpack();
        window->update_experience();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

// Both modes use the same right-click explanation in HELP.TXT.
// The rollover text differs between artifacts and creatures.
i32 type_sacrifice_window::sacrifice(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[
                SACRIFICE_HELP_SACRIFICE_ARTIFACTS].RightClick,
            NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        i32 i;
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        if (window->sacrificing_artifacts) {
            for (i = 0;
                 i < window->artifact_offerings.size(); ++i) {
                window->artifact_offerings[i].type = eArtifactNone;
                window->update_artifact_offering(i);
            }
            if (window->holding_artifact.type != eArtifactNone)
                window->put_down_artifact(false);
        } else {
            armyGroup* army = &window->current_hero->heroArmy;
            for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
                type_creature_offering& offering = window->creature_offerings[i];
                army->numTroops[i] -= offering.m_amount;
                if (army->numTroops[i] <= 0)
                    army->Dismiss(i);
                offering.m_amount = 0;
                window->update_creature_offering(offering);
                offering.m_sourceSelectionFrame->set_visible(false);
                offering.m_offeringSelectionFrame->set_visible(false);
            }
            window->current_creature.m_group = -1;
            window->update_creature_offering(window->current_creature);
            window->creature_name_widget->set_visible(false);
            window->all_creatures_button->enable(
                army->get_creature_total() > 1);
            window->creature_slider->SetResolution(1);
            window->creature_slider->SetState(0);
            window->creature_slider->enable(false);
            window->max_creatures_button->enable(false);
        }

        window->DrawWindow(true);
        window->current_hero->GiveExperience(
            window->total_experience);
        window->total_experience = 0;
        window->update_experience();
        // A new level's window can open the hero screen (HD edition),
        // where the artifacts and the army change.
        if (gHDOptions.active)
            window->show_hero_again();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

void type_sacrifice_window::show_hero_again()
{
    if (sacrificing_artifacts) {
        update_all_slots();
        update_backpack();
        return;
    }
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        update_creature_offering(creature_offerings[i]);
    all_creatures_button->enable(
        current_hero->heroArmy.get_creature_total() > 1);
}

i32 type_sacrifice_window::sacrifice_creatures(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[
                SACRIFICE_HELP_SACRIFICE_CREATURES_BUTTON].RightClick,
            NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->clear();
        window->set_creature_mode();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

// Try to put equipment back before using backpack space. An item
// from the backpack goes there first. Both paths try any legal
// equipment slot if the backpack is full.
void type_sacrifice_window::return_artifact(
    const type_artifact_offering& artifact)
{
    if (artifact.source < kNumArtifactSlots) {
        if (current_hero->equip_artifact(artifact, artifact.source))
            return;
        if (current_hero->equip_artifact(artifact, eArtifactSlotAny))
            return;
    }
    if (current_hero->add_to_backpack(artifact))
        return;
    current_hero->equip_artifact(artifact, eArtifactSlotAny);
}

void type_sacrifice_window::clear()
{
    for (u32 i = 0; i < artifact_offerings.size(); ++i) {
        if (artifact_offerings[i].type != eArtifactNone) {
            return_artifact(artifact_offerings[i]);
            artifact_offerings[i].type = eArtifactNone;
        }
    }

    if (holding_artifact.type != eArtifactNone) {
        return_artifact(holding_artifact);
        holding_artifact.type = eArtifactNone;
    }
    total_experience = 0;
}

i32 type_sacrifice_window::exit_click(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(gSacrificeWindowHelp[SACRIFICE_HELP_EXIT_BUTTON].RightClick,
                     NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->clear();
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = 0;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

void type_sacrifice_window::set_creature_sacrifice(i32 slot, i32 new_amount)
{
    if (creature_offerings[slot].m_amount == new_amount)
        return;

    TCreatureType type = current_hero->heroArmy.armies[slot];
    i32 old_value = sacrifice_value(type);
    // Round each stack's old and new awards down separately, so
    // changing the amount in small steps gives the same total.
    i32 oldExperience = static_cast<i32>(
        static_cast<float>(creature_offerings[slot].m_amount * old_value)
        * current_hero->GetExperienceBonusFactor());
    i32 newExperience = static_cast<i32>(
        static_cast<float>(new_amount * old_value) * current_hero->GetExperienceBonusFactor());
    total_experience += newExperience - oldExperience;

    creature_offerings[slot].m_amount = new_amount;
    update_creature_offering(creature_offerings[slot]);
    if (current_creature.m_group == slot) {
        current_creature.m_amount = new_amount;
        update_creature_offering(current_creature);
    }
}

// Keep one troop if every other stack is already fully offered.
i32 type_sacrifice_window::get_max_amount(i32 slot) const
{
    i32 other;
    i32 amount = current_hero->heroArmy.numTroops[slot];
    if (amount <= 0)
        return 0;

    for (other = 0; other < armyGroup::ARMY_GROUP_SLOT_COUNT; ++other) {
        if (other != slot
            && creature_offerings[other].m_amount
                < current_hero->heroArmy.numTroops[other])
            break;
    }
    if (other == armyGroup::ARMY_GROUP_SLOT_COUNT)
        --amount;
    return amount;
}

i32 type_sacrifice_window::all_creatures(message& msg)
{
    i32 slot;
    i32 amount;

    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(gSacrificeWindowHelp[SACRIFICE_HELP_ALL_CREATURES].RightClick,
                     NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        // Work backwards so the lowest occupied slot keeps one troop
        // when starting with an empty altar.
        slot = armyGroup::ARMY_GROUP_SLOT_COUNT;
        while (slot--) {
            amount = window->get_max_amount(slot);
            window->set_creature_sacrifice(slot, amount);
        }
        // Retail bug: All keeps the slider limit from the last click.
        // Select the first of two full stacks, then choose All. Max
        // can still offer the last troop that All left behind.
        amount = window->creature_slider->get_maximum();
        window->creature_slider->SetState(amount);
        window->update_experience();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

i32 type_sacrifice_window::max_creatures(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(gSacrificeWindowHelp[SACRIFICE_HELP_MAX_CREATURES].RightClick,
                     NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        i32 maximum = window->creature_slider->get_maximum();
        window->creature_slider->SetState(maximum);
        creature_slider_change(maximum, window);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

i32 type_sacrifice_window::sacrifice_artifacts(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT) {
        NormalDialog(
            gSacrificeWindowHelp[
                SACRIFICE_HELP_SACRIFICE_ARTIFACTS_BUTTON].RightClick,
            NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_sacrifice_window* window =
            static_cast<type_sacrifice_window*>(msg.window);
        window->clear();
        window->set_artifact_mode();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

void type_sacrifice_window::creature_click(
    i32 slot, bool right_click, bool left_pane)
{
    if (right_click || slot == current_creature.m_group || slot < 0) {
        if (slot < 0)
            slot = current_creature.m_group;
        if (slot < 0) {
            if (!right_click)
                return;
            NormalDialog((*GameText)[GENERAL_TEXT_SACRIFICE_EMPTY_CREATURE],
                         NORMAL_DIALOG_POPUP);
            return;
        }

        TCreatureType creatureType = current_hero->heroArmy.armies[slot];
        i32 amount = creature_offerings[slot].m_amount;
        if (left_pane)
            amount = current_hero->heroArmy.numTroops[slot] - amount;
        if (creatureType != eCreatureNone && amount > 0) {
            TViewArmyWindow view_army_window(
                creatureType, VIEW_ARMY_X, VIEW_CREATURE_Y,
                static_cast<u8>(!right_click));
            view_army_window.CenterWindow();
            if (right_click)
                view_army_window.QuickView();
            else
                view_army_window.DoModal();
        }
    } else {
        if (current_creature.m_group >= 0) {
            creature_offerings[current_creature.m_group].m_offeringSelectionFrame->set_visible(false);
            creature_offerings[current_creature.m_group].m_sourceSelectionFrame->set_visible(false);
        }

        current_creature.m_group = slot;
        current_creature.m_amount = creature_offerings[slot].m_amount;
        update_creature_offering(current_creature);
        update_creature_offering(creature_offerings[slot]);

        if (current_hero->heroArmy.armies[slot] == eCreatureNone) {
            creature_name_widget->set_visible(false);
        } else {
            std::string buffer;
            buffer = format_string(
                (*GameText)[GENERAL_TEXT_SACRIFICE_CREATURE_FORMAT],
                GetArmyName(current_hero->heroArmy.armies[slot]));
            creature_name_widget->SetText(buffer.c_str());
            creature_name_widget->set_visible(true);
            creature_offerings[slot].m_offeringSelectionFrame->set_visible(true);
            creature_offerings[slot].m_sourceSelectionFrame->set_visible(true);
        }

        i32 maximum = get_max_amount(slot);
        creature_slider->SetResolution(maximum + 1);
        creature_slider->SetState(current_creature.m_amount);
        creature_slider->enable(maximum > 0);
        max_creatures_button->enable(maximum > 0);
        DrawWindow(true);
    }
}

void type_sacrifice_window::creature_slider_change(
    i32 state, heroWindow* parent_window)
{
    type_sacrifice_window* window =
        static_cast<type_sacrifice_window*>(parent_window);
    i32 slot = window->current_creature.m_group;
    window->set_creature_sacrifice(slot, state);
    window->update_experience();
    window->DrawWindow(true);
}

void type_sacrifice_window::DoModal(bool fadeIn)
{
    if (can_sacrifice_artifacts)
        set_artifact_mode();
    else
        set_creature_mode();
    heroWindow::DoModal(fadeIn);
}

void type_sacrifice_window::handle_widget_hover(widget* current_widget)
{
    const char* helpText = current_widget->get_help_text();
    if (!helpText)
        rollover_widget->SetText("");
    else
        rollover_widget->SetText(helpText);
    DrawWindow(true);
}

i32 type_sacrifice_window::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    // The wheel turns the backpack strip as its arrows do (HD edition).
    if (msg.id == MESSAGE_MOUSE_WHEEL && gHDOptions.active
        && (kHDArtifactMerchantExtensions & HD_MERCHANT_WHEEL)) {
        if (sacrificing_artifacts
            && current_hero->get_number_in_backpack(true)
                > i32(backpack_widgets.size())) {
            const bool left = msg.codeX > 0;
            msg.codeX = widget::WIDGET_DESELECT;
            msg.qualifier = 0;
            if (left)
                scroll_backpack_left(msg);
            else
                scroll_backpack_right(msg);
        }
        return MESSAGE_DISPATCH_CONSUME;
    }
    if (msg.id == MESSAGE_MOUSE_MOVE)
        return gpWindowManager->ConvertToHover(msg);
    return 0;
}

// Retail bug: a turn timeout or a network abort returns only the
// artifact on the cursor. The other items already on the altar
// are lost. The normal exit button calls clear() to return them all.
i32 type_sacrifice_window::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = 0;
    msg.codeY = widget::WIDGET_END_DIALOG;
    msg.codeX = widget::WIDGET_END_DIALOG;

    if (holding_artifact.type != eArtifactNone) {
        return_artifact(holding_artifact);
        holding_artifact.type = eArtifactNone;
    }
    return MESSAGE_DISPATCH_FORWARD;
}

// Each transformer slot remembers its pane and its position in that army.
class type_transformer_slot : public iconWidget {
public:
    i32 m_group;
    i32 m_slot;

    type_transformer_slot(i32 new_x, i32 new_y, i32 new_w, i32 new_h,
                          i32 new_group, i32 new_slot, i32 new_id,
                          const char* image);

    virtual bool handle_click(bool down_click, bool right_click);
};

type_transformer_slot::type_transformer_slot(
    i32 new_x, i32 new_y, i32 new_w, i32 new_h, i32 new_group,
    i32 new_slot, i32 new_id, const char* image)
    : iconWidget(new_x, new_y, new_w, new_h, new_id, image)
{
    m_slot = new_slot;
    m_group = new_group;
}

bool type_transformer_slot::handle_click(
    bool down_click, bool right_click)
{
    if (down_click) {
        type_skeleton_window* window = static_cast<type_skeleton_window*>(parentWindow);
        window->creature_click(m_group, m_slot, right_click);
        return true;
    }
    return false;
}

// Green, Gold, Red, Black, Azure, Crystal, Faerie and Rust Dragons
// and both Hydras become Bone Dragons. The rest become
// Skeletons. A Bone Dragon can therefore be transformed again.
static const TCreatureType
    g_skeletonTransformerTargets[kNumCreatureTypes] = {
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureBoneDragon, eCreatureBoneDragon, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureBoneDragon, eCreatureBoneDragon, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureBoneDragon, eCreatureBoneDragon, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureBoneDragon, eCreatureBoneDragon, eCreatureBoneDragon,
    eCreatureBoneDragon, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton,
    eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton, eCreatureSkeleton
};

static TCreatureType transformation(TCreatureType type)
{
    if (type < kNumCreatureTypes)
        return g_skeletonTransformerTargets[type];
    // WoG's own table (0x7C3D00), as "skeleton transformer fix.bin" leaves it.
    switch (type) {
    case eCreatureDiamondDragon:
    case eCreatureDarknessDragon:
    case eCreatureHellHydra:
    case eCreatureGorynych:
        return eCreatureBoneDragon;
    case eCreatureGhost:
    case eCreatureEmissaryOfWar:
    case eCreatureEmissaryOfPeace:
    case eCreatureEmissaryOfMana:
    case eCreatureEmissaryOfLore:
        return type;
    default:
        return Era::addedUnit(type) ? eCreatureSkeleton : type;
    }
}

// Each army has two rows of three slots and one centered slot.
// See the altar's create_creature_widgets for the shared layout.
type_skeleton_window::type_skeleton_window(armyGroup* new_army)
    : CAdvPopup(gScreen.originX + 100, gScreen.originY + 67, 600, 485,
                SAVEBACK | DROP_SHADOW),
      m_shelter(selected_creatures, true)
{
    i32 widget_id = 100;
    selected_creatures.Initialize();
    armies[0] = new_army;
    armies[1] = &selected_creatures;
    selected_group = -1;
    selected_index = -1;

    bitmapBorder* backgroundBorder = new bitmapBorder(
        0, 0, 600, 485, widget_id++, "SkTrnBk.pcx", widget::BITMAP_BORDER);
    backgroundBorder->SetPlayerPaletteColors(
        gpGame->GetLocalPlayerGamePos());
    Widgets.push_back(backgroundBorder);

    Widgets.push_back(new textWidget(
        25, 21, 257, 18,
        (*GameText)[GENERAL_TEXT_SACRIFICE_TRANSFORMER_SOURCE_TITLE],
        "smalfont.fnt", font::HEADING, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        320, 21, 257, 18,
        (*GameText)[GENERAL_TEXT_SACRIFICE_TRANSFORMER_DESTINATION_TITLE],
        "smalfont.fnt", font::HEADING, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        25, 55, 257, 42,
        (*GameText)[GENERAL_TEXT_SACRIFICE_TRANSFORMER_SOURCE_DESCRIPTION],
        "medfont.fnt", font::HEADING, NO_WIDGET_ID, font::CENTER_JUSTIFIED));
    Widgets.push_back(new textWidget(
        320, 55, 257, 42,
        (*GameText)[GENERAL_TEXT_SACRIFICE_TRANSFORMER_DESTINATION_DESCRIPTION],
        "medfont.fnt", font::HEADING, NO_WIDGET_ID, font::CENTER_JUSTIFIED));

    create_creature_icons(
        45, 109, 3, 2, 0, 0, widget_id,
        army_widget[0], select_border[0], army_label[0]);
    create_creature_icons(
        128, 305, 1, 1, 0, 6, widget_id,
        &army_widget[0][6], &select_border[0][6], &army_label[0][6]);
    create_creature_icons(
        334, 109, 3, 2, 1, 0, widget_id,
        army_widget[1], select_border[1], army_label[1]);
    create_creature_icons(
        417, 305, 1, 1, 1, 6, widget_id,
        &army_widget[1][6], &select_border[1][6], &army_label[1][6]);

    all_creatures_button = new type_func_button(
        146, 416, 64, 32, widget_id++, "AltArmy.def", all_creatures);
    all_creatures_button->set_help_text(
        gTransformerWindowHelp[TRANSFORMER_HELP_ALL_CREATURES].Rollover,
        NULL, true);
    Widgets.push_back(all_creatures_button);

    sacrifice_button = new type_func_button(
        269, 416, 64, 32, widget_id++, "AltSacr.def", sacrifice);
    sacrifice_button->set_help_text(
        gTransformerWindowHelp[TRANSFORMER_HELP_SACRIFICE].Rollover,
        NULL, true);
    sacrifice_button->enable(false);
    Widgets.push_back(sacrifice_button);

    type_func_button* exitButton = new type_func_button(
        392, 416, DIALOG_BUTTON_WIDTH, TALL_BUTTON_HEIGHT,
        widget_id++, Era::plugins() ? "iCN6432.def" : "iCancel.def", exit_click);
    // The HD edition gives the transformer its keys: Enter (and Space)
    // transforms, Escape leaves.
    if (gHDOptions.active) {
        sacrifice_button->set_hotkey(KEYCODE_ENTER);
        if (gHDOptions.spaceAsEnter)
            sacrifice_button->set_hotkey(KEYCODE_SPACE);
        exitButton->set_hotkey(KEYCODE_ESCAPE);
    }
    exitButton->set_help_text(
        gTransformerWindowHelp[TRANSFORMER_HELP_EXIT].Rollover, NULL, true);
    Widgets.push_back(exitButton);

    rollover_widget = new textWidget(
        8, 459, 585, 19, "", "smalfont.fnt",
        font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED);
    Widgets.push_back(rollover_widget);

    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        update(0, i);
    AddWidgetsToMessageStream();
}

type_skeleton_window::~type_skeleton_window()
{
    for (u32 i = 0; i < death_samples.size(); i++) {
        gpSoundManager->StopSample(death_samples[i]->memSample.memHSample);
        ResourceManager::Dispose(static_cast<resource*>(death_samples[i]));
    }
    delete_widgets();
}

// Never called.
// creature_click refreshes both slots and clears the hover state
// between hiding the border and clearing the selection.
void type_skeleton_window::unselect()
{
    if (selected_group < 0)
        return;
    select_border[selected_group][selected_index]->set_visible(false);
    selected_group = -1;
    selected_index = -1;
}

// Transformation is available if any stack on the right would change.
void type_skeleton_window::update_buttons()
{
    i32 i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (armies[1]->armies[i] != eCreatureNone
            && armies[1]->armies[i] != transformation(armies[1]->armies[i]))
            break;
    }
    sacrifice_button->enable(i < armyGroup::ARMY_GROUP_SLOT_COUNT);
    all_creatures_button->enable(armies[0]->HasCreatures());
}

void type_skeleton_window::update(i32 group, i32 index)
{
    TCreatureType type = armies[group]->armies[index];
    if (type == eCreatureNone) {
        army_widget[group][index]->set_visible(false);
        army_label[group][index]->set_visible(false);
        select_border[group][index]->set_help_text(NULL, NULL, true);
        army_widget[group][index]->set_help_text(NULL, NULL, true);
        army_label[group][index]->set_help_text(NULL, NULL, true);
        return;
    }

    std::string result;
    const char* name = GetArmyName(
        type, armies[group]->numTroops[index]);

    army_widget[group][index]->SetIconFrame(
        type + CREATURE_PORTRAIT_FIRST_FRAME);
    result = format_string(
        "%d",
        armies[group]->numTroops[index]);
    army_label[group][index]->SetText(result.c_str());
    army_widget[group][index]->set_visible(true);
    army_label[group][index]->set_visible(true);

    if (group == 0) {
        result = format_string(
            (*GameText)[GENERAL_TEXT_SACRIFICE_SELECT_FORMAT], name);
    } else {
        if (transformation(type) != type) {
            result = format_string(
                (*GameText)[GENERAL_TEXT_SACRIFICE_TRANSFORM_CREATURE_FORMAT],
                name, GetArmyName(
                    transformation(type), armies[group]->numTroops[index]));
        } else if (armies[group]->numTroops[index] == 1) {
            result = format_string(
                (*GameText)[GENERAL_TEXT_SACRIFICE_ALREADY_TRANSFORMED_ONE_FORMAT],
                name);
        } else {
            result = format_string(
                (*GameText)[GENERAL_TEXT_SACRIFICE_ALREADY_TRANSFORMED_MANY_FORMAT],
                name);
        }
    }

    army_widget[group][index]->set_help_text(result.c_str(), NULL, true);
    select_border[group][index]->set_help_text(result.c_str(), NULL, true);
    result = format_string(
        "%d %s",
        armies[group]->numTroops[index], name);
    army_label[group][index]->set_help_text(result.c_str(), NULL, true);
}

// A stack moved with Ctrl takes the same slot across, or the first empty
// one, and never joins a stack there. With no empty slot nothing moves.
bool type_skeleton_window::quick_creature_click(i32 side, i32 slot)
{
    if (!gHDOptions.active)
        return false;
    const bool move = KeyHeld(platform::keyControl);
    if (!move && !KeyHeld(platform::keyAlt))
        return false;

    armyGroup& army = *armies[side];
    if (move) {
        armyGroup& other = *armies[1 - side];
        const i32 target = other.armies[slot] == eCreatureNone
            ? slot : other.GetFirstEmptySlot();
        if (target < 0)
            return true;
        if (army.armies[slot] != eCreatureNone) {
            // The stack takes along what rules keep with it.
            if (Era::plugins()) {
                army.Combine(slot, other, target);
            } else {
                other.armies[target] = army.armies[slot];
                other.numTroops[target] = army.numTroops[slot];
                army.Dismiss(slot);
            }
            button::PlayClickSound();
        }
    } else {
        army.Combine(slot);
    }

    selected_group = NO_GROUP;
    selected_index = NO_ARMY_SLOT;
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        select_border[LEFT_GROUP][i]->set_visible(false);
        select_border[RIGHT_GROUP][i]->set_visible(false);
        update(LEFT_GROUP, i);
        update(RIGHT_GROUP, i);
    }
    update_buttons();
    widget::clear_hover_widget();
    DrawWindow(true);
    return true;
}

void type_skeleton_window::creature_click(
    i32 side, i32 slot, bool right_click)
{
    if (quick_creature_click(side, slot))
        return;

    TCreatureType type = armies[side]->armies[slot];

    if (right_click
        || (slot == selected_index && side == selected_group)) {
        if (type != eCreatureNone) {
            TViewArmyWindow view_army_window(
                type, VIEW_ARMY_X, VIEW_CREATURE_Y,
                static_cast<u8>(!right_click));
            view_army_window.CenterWindow();
            if (right_click)
                view_army_window.QuickView();
            else
                view_army_window.DoModal();
        }
    } else if (selected_group < 0) {
        selected_group = side;
        selected_index = slot;
        select_border[side][slot]->set_visible(true);
        select_border[side][slot]->Draw();
        DrawWindow(true);
    } else {
        if (Era::plugins()) {
            if (type != eCreatureNone && type == armies[selected_group]->armies[selected_index])
                armies[selected_group]->Combine(selected_index, *armies[side], slot);
            else
                armies[selected_group]->Swap(selected_index, armies[side], slot);
        } else if (type
            == armies[selected_group]->armies[selected_index]) {
            armies[side]->Add(
                type,
                armies[selected_group]->numTroops[selected_index], slot);
            armies[selected_group]->Dismiss(selected_index);
        } else {
            i32 troops = armies[side]->numTroops[slot];
            armies[side]->armies[slot] =
                armies[selected_group]->armies[selected_index];
            armies[side]->numTroops[slot] =
                armies[selected_group]->numTroops[selected_index];
            armies[selected_group]->armies[selected_index] = type;
            armies[selected_group]->numTroops[selected_index] = troops;
        }
        select_border[selected_group][selected_index]->set_visible(false);
        update(side, slot);
        update(selected_group, selected_index);

        widget::clear_hover_widget();
        selected_group = -1;
        selected_index = -1;

        update_buttons();
        DrawWindow(true);
    }
}

i32 type_skeleton_window::WindowHandler(message& msg)
{
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;
    if (msg.id == MESSAGE_MOUSE_MOVE)
        return gpWindowManager->ConvertToHover(msg);
    return 0;
}

// Retail bug: a turn timeout or network abort bypasses exit_click,
// so stacks in the transformer never move back to the caller's army.
i32 type_skeleton_window::ExitDialog(message& msg)
{
    msg.id = MESSAGE_WIDGET;
    gpWindowManager->dialogReturn = 0;
    msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
    return MESSAGE_DISPATCH_FORWARD;
}

void type_skeleton_window::handle_widget_hover(widget* current_widget)
{
    const char* helpText = current_widget->get_help_text();
    if (!helpText)
        rollover_widget->SetText("");
    else
        rollover_widget->SetText(helpText);
    DrawWindow(true);
}

void type_skeleton_window::create_creature_icons(
    i32 icon_x, i32 icon_y, i32 columns, i32 rows,
    i32 group_number, i32 item_number, i32& widget_id,
    iconWidget** icon_widgets, iconWidget** selection_widgets,
    textWidget** text_widgets)
{
    i32 textX;
    i32 text_y;
    i32 row;
    i32 column;
    i32 count = 0;
    textX = icon_x - 5;
    text_y = icon_y + 68;

    for (row = 0; row < rows; ++row) {
        for (column = 0; column < columns; ++column) {
            text_widgets[count] = new textWidget(
                textX, text_y, 66, 16, "",
                "smalfont.fnt", font::PRIMARY, widget_id++, font::CENTER_JUSTIFIED);
            Widgets.push_back(text_widgets[count]);

            icon_widgets[count] = new type_transformer_slot(
                icon_x, icon_y, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, group_number,
                item_number + count,
                widget_id++, "twcrport.def");
            Widgets.push_back(icon_widgets[count]);

            selection_widgets[count] = new type_transformer_slot(
                icon_x, icon_y, STACK_ICON_WIDTH, STACK_ICON_HEIGHT, group_number,
                item_number + count,
                widget_id++, "TwCrPort.def");
            Widgets.push_back(selection_widgets[count]);
            selection_widgets[count]->SetIconFrame(
                CREATURE_PORTRAIT_SELECTION_FRAME);
            selection_widgets[count]->set_visible(false);

            ++count;
            textX += 83;
            icon_x += 83;
        }
        textX -= columns * 83;
        icon_x -= columns * 83;
        text_y += 98;
        icon_y += 98;
    }
}

// Keep a stack in the same slot if possible. Otherwise let Add
// choose a destination.
static void move_all_armies(armyGroup* source, armyGroup* dest)
{
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (source->armies[i] == eCreatureNone)
            continue;
        i32 destIndex = i;
        if (dest->armies[i] != eCreatureNone)
            destIndex = -1;
        // The stack takes along what rules keep with it.
        if (Era::plugins() && source->Combine(i, *dest, destIndex))
            continue;
        dest->Add(source->armies[i], source->numTroops[i], destIndex);
        source->Dismiss(i);
    }
}

i32 type_skeleton_window::all_creatures(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT
        && (msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        NormalDialog(gTransformerWindowHelp[TRANSFORMER_HELP_ALL_CREATURES].RightClick,
                     NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        i32 i;
        type_skeleton_window* window =
            static_cast<type_skeleton_window*>(msg.window);
        move_all_armies(window->armies[0], window->armies[1]);
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            window->update(0, i);
            window->update(1, i);
        }
        window->update_buttons();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}

i32 type_skeleton_window::exit_click(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT
        && (msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        NormalDialog(gTransformerWindowHelp[TRANSFORMER_HELP_EXIT].RightClick,
                     NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        type_skeleton_window* window =
            static_cast<type_skeleton_window*>(msg.window);
        move_all_armies(window->armies[1], window->armies[0]);
        msg.id = MESSAGE_WIDGET;
        gpWindowManager->dialogReturn = 0;
        msg.codeY = widget::WIDGET_END_DIALOG;
        msg.codeX = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return 0;
}

i32 type_skeleton_window::sacrifice(message& msg)
{
    if (msg.codeX == widget::WIDGET_RIGHT_SELECT
        && (msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        NormalDialog(gTransformerWindowHelp[TRANSFORMER_HELP_SACRIFICE].RightClick,
                     NORMAL_DIALOG_POPUP);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.codeX == widget::WIDGET_DESELECT
        && !(msg.qualifier & MESSAGE_MODIFIER_RIGHT)) {
        i32 i;
        type_skeleton_window* window =
            static_cast<type_skeleton_window*>(msg.window);
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            TCreatureType creatureType = window->armies[1]->armies[i];
            if (creatureType == eCreatureNone)
                continue;
            if (creatureType == transformation(creatureType))
                continue;

            sprintf(gText,
                    "%skill.82M",
                    akCreatureTypeTraits[creatureType].cSamplePrefix);
            sample* new_sample = ResourceManager::GetSample(gText);
            window->death_samples.push_back(new_sample);
            gpSoundManager->MemorySample(new_sample);
            Era::Troops::transform(*window->armies[1], i, transformation(creatureType));
            window->update(1, i);
        }
        window->update_buttons();
        window->DrawWindow(true);
        return MESSAGE_DISPATCH_CONSUME;
    }
    return 0;
}
